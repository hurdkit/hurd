/* Generic one-way pipes

   Copyright (C) 1995, 1998 Free Software Foundation, Inc.

   Written by Miles Bader <miles@gnu.ai.mit.edu>

   This program is free software; you can redistribute it and/or
   modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation; either version 2, or (at
   your option) any later version.

   This program is distributed in the hope that it will be useful, but
   WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with this program; if not, write to the Free Software
   Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA. */

#include <string.h>		/* For memset() */
#include <assert-backtrace.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <sys/time.h>

#include <mach/time_value.h>
#include <mach/mach_host.h>
#include <maptime.h>

#include <hurd/hurd_types.h>

#include "pipe.h"

/* Per-message read_time/write_time stamps.  The original code called
   host_get_time() (a Mach RPC) on every successful send/recv piece.
   The mapped-time page gives lockless in-process wall time (the same
   mechanism libdiskfs/libnetfs/eth-multiplexer use for stat times):
   maptime_read() is a few volatile loads, no RPC, no cache freshness
   problem after idle gaps.  Mapping is lazy (pthread_once) via
   /dev/time with Mach-device fallback; if both fail, fall back to
   host_get_time() so timestamps still work without /dev/time. */
static volatile struct mapped_time_value *pipe_mtime;
static pthread_once_t pipe_mtime_once = PTHREAD_ONCE_INIT;

static void
pipe_mtime_init (void)
{
  if (maptime_map (0, NULL, &pipe_mtime))
    maptime_map (1, NULL, &pipe_mtime);
}

static inline void
pipe_timestamp (time_value_t *stamp)
{
  pthread_once (&pipe_mtime_once, pipe_mtime_init);
  if (pipe_mtime)
    {
      struct timeval tv;
      maptime_read (pipe_mtime, &tv);
      stamp->seconds = tv.tv_sec;
      stamp->microseconds = tv.tv_usec;
    }
  else
    host_get_time (mach_host_self (), stamp);
}


/* ---------------------------------------------------------------- */

#define pipe_is_connless(p) ((p)->class->flags & PIPE_CLASS_CONNECTIONLESS)

/* Creates a new pipe of class CLASS and returns it in RESULT.  */
error_t
pipe_create (struct pipe_class *class, struct pipe **pipe)
{
  struct pipe *new = malloc (sizeof (struct pipe));
  error_t err;

  if (new == NULL)
    return ENOMEM;

  new->readers = 0;
  new->writers = 0;
  new->flags = 0;
  new->class = class;
  new->write_limit = 16*1024;
  new->write_atomic = 4*1024;

  memset (&new->read_time, 0, sizeof(new->read_time));
  memset (&new->write_time, 0, sizeof(new->write_time));

  pthread_cond_init (&new->pending_reads, NULL);
  pthread_cond_init (&new->pending_read_selects, NULL);
  pthread_cond_init (&new->pending_writes, NULL);
  pthread_cond_init (&new->pending_write_selects, NULL);
  new->pending_selects = NULL;
  pthread_mutex_init (&new->lock, NULL);

  err = pq_create (&new->queue);
  if (err)
    {
      struct pipe tmp = *new;
      /* pq_create failed: no queue exists yet, so free the struct and
	 sync objects directly instead of via pipe_free (which would
	 dereference the queue). */
      pthread_cond_destroy (&tmp.pending_reads);
      pthread_cond_destroy (&tmp.pending_read_selects);
      pthread_cond_destroy (&tmp.pending_writes);
      pthread_cond_destroy (&tmp.pending_write_selects);
      pthread_mutex_destroy (&tmp.lock);
      free (new);
      return err;
    }

  if (! pipe_is_connless (new))
    new->flags |= PIPE_BROKEN;

  *pipe = new;
  return 0;
}

/* Free PIPE and any resources it holds.  The caller must guarantee no
   thread is waiting on PIPE's condition variables (the reader/writer
   refcounts hitting zero is the normal proof).  PIPE may still be
   locked (_pipe_no_readers/_pipe_no_writers call here with it held);
   destroying a locked mutex is undefined, so unlock first.  Unlocking
   is safe: refcounts are zero, so no new user can appear. */
void
pipe_free (struct pipe *pipe)
{
  pq_free (pipe->queue);
  pthread_mutex_unlock (&pipe->lock);
  pthread_cond_destroy (&pipe->pending_reads);
  pthread_cond_destroy (&pipe->pending_read_selects);
  pthread_cond_destroy (&pipe->pending_writes);
  pthread_cond_destroy (&pipe->pending_write_selects);
  pthread_mutex_destroy (&pipe->lock);
  free (pipe);
}

static void
pipe_add_select_cond (struct pipe *pipe, struct pipe_select_cond *cond)
{
  struct pipe_select_cond *first, *last;

  first = pipe->pending_selects;

  if (first == NULL)
    {
      cond->next = cond;
      cond->prev = cond;
      pipe->pending_selects = cond;
      return;
    }

  last = first->prev;
  cond->next = first;
  cond->prev = last;
  first->prev = cond;
  last->next = cond;
}

static void
pipe_remove_select_cond (struct pipe *pipe, struct pipe_select_cond *cond)
{
  cond->prev->next = cond->next;
  cond->next->prev = cond->prev;

  if (pipe->pending_selects == cond)
    {
      if (cond->next == cond)
	pipe->pending_selects = NULL;
      else
        pipe->pending_selects = cond->next;
    }
}

/* Wake every thread in pipe_pair_select which waits for PIPE.  PIPE should be
   locked, which also keeps the entries: they are on the threads' stacks.  */
static void
pipe_select_cond_broadcast (struct pipe *pipe)
{
  struct pipe_select_cond *cond = pipe->pending_selects;

  if (cond == NULL)
    return;

  do
    {
      struct pipe_select_waiter *waiter = cond->waiter;

      pthread_mutex_lock (&waiter->lock);
      waiter->woken = 1;
      pthread_cond_signal (&waiter->cond);
      pthread_mutex_unlock (&waiter->lock);
      cond = cond->next;
    }
  while (cond != pipe->pending_selects);
}

/* Take any actions necessary when PIPE acquires its first writer.  */
void _pipe_first_writer (struct pipe *pipe)
{
  if (pipe->readers > 0)
    pipe->flags &= ~PIPE_BROKEN;
}

/* Take any actions necessary when PIPE acquires its first reader.  */
void _pipe_first_reader (struct pipe *pipe)
{
  if (pipe->writers > 0)
    pipe->flags &= ~PIPE_BROKEN;
}

/* Take any actions necessary when PIPE's last reader has gone away.  PIPE
   should be locked.  */
void _pipe_no_readers (struct pipe *pipe)
{
  if (pipe->writers == 0)
    pipe_free (pipe);
  else
    {
      /* When there is no reader, we have to break pipe even for
         connection-less pipes.  */
      pipe->flags |= PIPE_BROKEN;
      if (pipe->writers)
	/* Wake up writers for the bad news... */
	{
	  pthread_cond_broadcast (&pipe->pending_writes);
	  pthread_cond_broadcast (&pipe->pending_write_selects);
	  pipe_select_cond_broadcast (pipe);
	}
      pthread_mutex_unlock (&pipe->lock);
    }
}

/* Take any actions necessary when PIPE's last writer has gone away.  PIPE
   should be locked.  */
void _pipe_no_writers (struct pipe *pipe)
{
  if (pipe->readers == 0)
    pipe_free (pipe);
  else
    {
      if (! pipe_is_connless (pipe))
	{
	  pipe->flags |= PIPE_BROKEN;
	  if (pipe->readers)
	    /* Wake up readers for the bad news... */
	    {
	      pthread_cond_broadcast (&pipe->pending_reads);
	      pthread_cond_broadcast (&pipe->pending_read_selects);
	      pipe_select_cond_broadcast (pipe);
	    }
	}
      pthread_mutex_unlock (&pipe->lock);
    }
}

/* Take any actions necessary when PIPE's writer can proceed.
   PIPE should be locked on entry and is left locked. */
void _pipe_wake_writers (struct pipe *pipe)
{
  /* Wake plain writers first, without the unlock/relock dance the old
     code did: the unlock existed so woken writers could grab the lock
     before the select wakeups below, but it also let arbitrary state
     change in between and cost two extra lock acquisitions under the
     caller's lock.  pthread_cond_broadcast while holding the lock is
     correct -- waiters re-acquire when the caller unlocks (pipe_recv and
     the SO_SNDBUF/SO_RCVBUF paths all unlock right after this).

     The select broadcasts must be unconditional now that
     pipe_select_writable waits on pending_write_selects: gating them on
     remaining space loses the wakeup when a reader drains only part of
     the queue (pipe still at limit, space freed but not below the
     threshold the gate tested) and the selector never re-tests.  A
     spurious select wakeup just re-blocks, which is cheaper than a
     lost one. */
  pthread_cond_broadcast (&pipe->pending_writes);
  pthread_cond_broadcast (&pipe->pending_write_selects);
  pipe_select_cond_broadcast (pipe);
}

/* Return which of SELECT_TYPE is possible now, SELECT_READ on RPIPE and
   SELECT_WRITE on WPIPE.  Neither pipe should be locked.  */
static int
pipe_pair_ready (struct pipe *rpipe, struct pipe *wpipe, int select_type,
		 int data_only)
{
  int ready = 0;

  if (select_type & SELECT_READ)
    {
      pthread_mutex_lock (&rpipe->lock);
      if (pipe_wait_readable (rpipe, 1, data_only) != EWOULDBLOCK)
	ready |= SELECT_READ;
      pthread_mutex_unlock (&rpipe->lock);
    }

  if (select_type & SELECT_WRITE)
    {
      pthread_mutex_lock (&wpipe->lock);
      if (pipe_wait_writable (wpipe, 1) != EWOULDBLOCK)
	ready |= SELECT_WRITE;
      pthread_mutex_unlock (&wpipe->lock);
    }

  return ready;
}

/* Return when either RPIPE is available for reading (if SELECT_READ is set
   in *SELECT_TYPE), or WPIPE is available for writing (if select_write is
   set in *SELECT_TYPE).  *SELECT_TYPE is modified to reflect which (or both)
   is now available.  DATA_ONLY should be true if only data packets should be
   waited for on RPIPE.  Neither RPIPE or WPIPE should be locked when calling
   this function (unlike most pipe functions).  */
error_t
pipe_pair_select (struct pipe *rpipe, struct pipe *wpipe,
		  struct timespec *tsp, int *select_type, int data_only)
{
  error_t err = 0;

  *select_type &= SELECT_READ | SELECT_WRITE;

  if (*select_type == SELECT_READ)
    {
      pthread_mutex_lock (&rpipe->lock);
      err = pipe_select_readable (rpipe, tsp, data_only);
      pthread_mutex_unlock (&rpipe->lock);
    }
  else if (*select_type == SELECT_WRITE)
    {
      pthread_mutex_lock (&wpipe->lock);
      err = pipe_select_writable (wpipe, tsp);
      pthread_mutex_unlock (&wpipe->lock);
    }
  else
    /* Both, or neither: that waits until TSP.  */
    {
      struct pipe_select_waiter waiter;
      struct pipe_select_cond rcond = { .waiter = &waiter };
      struct pipe_select_cond wcond = { .waiter = &waiter };
      int ready;

      pthread_mutex_init (&waiter.lock, NULL);
      pthread_cond_init (&waiter.cond, NULL);
      waiter.woken = 0;

      if (*select_type)
	{
	  pthread_mutex_lock (&rpipe->lock);
	  pipe_add_select_cond (rpipe, &rcond);
	  pthread_mutex_unlock (&rpipe->lock);
	  pthread_mutex_lock (&wpipe->lock);
	  pipe_add_select_cond (wpipe, &wcond);
	  pthread_mutex_unlock (&wpipe->lock);
	}

      /* A change which comes after the look at the pipes, but before the
	 wait, has set WAITER.woken.  */
      while (! (ready = pipe_pair_ready (rpipe, wpipe, *select_type,
					 data_only))
	     && ! err)
	{
	  pthread_mutex_lock (&waiter.lock);
	  while (! waiter.woken && ! err)
	    err = pthread_hurd_cond_timedwait_np (&waiter.cond, &waiter.lock,
						  tsp);
	  waiter.woken = 0;
	  pthread_mutex_unlock (&waiter.lock);
	}

      if (ready)
	err = 0;

      if (*select_type)
	{
	  pthread_mutex_lock (&rpipe->lock);
	  pipe_remove_select_cond (rpipe, &rcond);
	  pthread_mutex_unlock (&rpipe->lock);
	  pthread_mutex_lock (&wpipe->lock);
	  pipe_remove_select_cond (wpipe, &wcond);
	  pthread_mutex_unlock (&wpipe->lock);
	}

      pthread_cond_destroy (&waiter.cond);
      pthread_mutex_destroy (&waiter.lock);
      *select_type = ready;
    }

  if (err == ETIMEDOUT)
    {
      err = 0;
      *select_type = 0;
    }

  return err;
}

/* The number of datagrams without data which a pipe holds.  */
#define PIPE_EMPTY_MAX	16

/* Block until another datagram without data can be queued in PIPE.  They need
   no room, so its limit does not keep their number down, but each of them
   takes some of our memory.  If NOBLOCK is true, then EWOULDBLOCK is returned
   instead of blocking.  */
static error_t
pipe_wait_empty (struct pipe *pipe, int noblock)
{
  while (1)
    {
      struct packet *packet;
      int empty = 0;

      if (pipe->flags & PIPE_BROKEN)
	return EPIPE;
      for (packet = pipe->queue->head; packet; packet = packet->next)
	if (packet->type == PACKET_TYPE_DATA && packet_readable (packet) == 0)
	  empty++;
      if (empty < PIPE_EMPTY_MAX)
	return 0;
      if (noblock)
	return EWOULDBLOCK;
      if (pthread_hurd_cond_wait_np (&pipe->pending_writes, &pipe->lock))
	return EINTR;
    }
}

/* Writes up to LEN bytes of DATA, to PIPE, which should be locked, and
   returns the amount written in AMOUNT.  If present, the information in
   CONTROL & PORTS is written in a preceding control packet.  If an error is
   returned, nothing is done.  */
error_t
pipe_send (struct pipe *pipe, int noblock, void *source,
	   const char *data, size_t data_len,
	   const char *control, size_t control_len,
	   const mach_port_t *ports, size_t num_ports,
	   size_t *amount)
{
  int stream = pipe->class->sock_type == SOCK_STREAM;
  error_t err;
  size_t done;
  struct packet *control_packet = NULL;

  if (stream && data_len == 0)
    /* Nothing to do.  Control data alone would look like the end of the
       stream to a reader, so it is dropped, as other systems do.  */
    {
      while (num_ports-- > 0)
	mach_port_deallocate (mach_task_self (), *ports++);
      *amount = 0;
      return 0;
    }

  if (! stream && data_len > pipe->write_limit)
    return EMSGSIZE;

  /* A datagram goes as a whole, and so does a small write.  Wait for all of
     the room before anything is queued: PIPE is unlocked meanwhile, and
     nobody may see control data whose data is still to come.  */
  if (data_len == 0)
    err = pipe_wait_empty (pipe, noblock);
  else
    err = pipe_wait_writable_amount (pipe, noblock,
				     ! stream || data_len <= pipe_atomic (pipe)
				     ? data_len : 1);
  if (err)
    return err;

  if (control_len > 0 || num_ports > 0)
    /* Write a control packet.  */
    {
      /* Note that we don't record the source address in control packets, as
	 it's recorded in the following data packet anyway, and this prevents
	 it from being dealloc'd twice; this depends on the fact that we
	 always write a data packet.  */
      control_packet = pq_queue (pipe->queue, PACKET_TYPE_CONTROL, NULL);

      if (control_packet == NULL)
	err = ENOBUFS;
      else
	{
	  err = packet_write (control_packet, control, control_len, NULL);
	  if (!err)
	    err = packet_set_ports (control_packet, ports, num_ports);
	  if (err)
	    {
	      /* Nothing is sent, so the control packet must go again: a
		 reader which does not want control data dequeues packets
		 one by one and would find it, and its buffer would be
		 pinned until it is drained.  It is the tail (nothing else
		 has been queued since), and what ports it may hold stay
		 with the request, which releases them. */
	      assert_backtrace (pipe->queue->tail == control_packet);
	      if (pipe->queue->tail == control_packet)
		pq_drop_tail (pipe->queue);
	      control_packet = NULL;
	    }
	}

      if (err)
	return err;
    }

  done = 0;
  while (1)
    {
      size_t piece = data_len - done, partial_amount;

      if (stream && piece > pipe_room (pipe))
	/* Can't write it all, split.  */
	piece = pipe_room (pipe);

      err = (*pipe->class->write)(pipe->queue, source, data + done, piece,
				  &partial_amount);

      if (!err)
	{
	  done += partial_amount;
	  if (done < data_len)
	    /* We are not supposed to record source in a split case, otherwise
               we would record it several times and get spurious reference
               releases.  */
	    assert_backtrace (!source);

	  pipe_timestamp (&pipe->write_time);

	  /* And wakeup anyone that might be interested in it.  Broadcast
	     under the lock (no unlock/relock window): waiters re-acquire
	     when the final pipe_release_* unlocks, which is imminent on
	     the noblock path and on each blocking-loop iteration.  The old
	     unlock/relock let state change between wake and recheck and
	     cost two lock acquisitions per piece.  The select broadcasts
	     stay unconditional for the pq_next/dequeue reason documented
	     in _pipe_wake_writers: a gated wakeup can be lost when the
	     queue transitions through readable-but-not-yet-visible states
	     during control-packet skipping. */
	  pthread_cond_broadcast (&pipe->pending_reads);
	  pthread_cond_broadcast (&pipe->pending_read_selects);
	  pipe_select_cond_broadcast (pipe);
	}

      if (err || noblock || done == data_len)
	break;

      /* No room, wait for people to consume enough.  */
      err = pipe_wait_writable_amount (pipe, 0, 1);
      if (err)
	break;
    }

  if (done || ! err)
    {
      /* We have done some of it, we have to report it even in case of
	 errors. */
      /* We leave PIPE locked here, assuming the caller will soon unlock
	 it and allow others access.  */
      *amount = done;
      return 0;
    }

  /* Nothing of the data went, so the control packet must go too: a reader
     must not see a descriptor or other control data of a request which
     failed.  Its ports stay with the request.  */
  if (control_packet)
    {
      assert_backtrace (pipe->queue->tail == control_packet);
      if (pipe->queue->tail == control_packet)
	pq_drop_tail (pipe->queue);
    }

  return err;
}

/* Reads up to AMOUNT bytes from PIPE, which should be locked, into DATA, and
   returns the amount read in DATA_LEN.  If NOBLOCK is true, EWOULDBLOCK is
   returned instead of block when no data is immediately available.  If an
   error is returned, nothing is done.  If source isn't NULL, the address of
   the socket from which the data was sent is returned in it; this may be
   NULL if it wasn't specified by the sender (which is usually the case with
   connection-oriented protcols).

   If there is control data waiting (before any data), then the behavior
   depends on whether this is an `ordinary read' (when CONTROL and PORTS are
   both NULL), in which case any control data is skipped, or a `msg read', in
   which case the contents of the first control packet is returned (in
   CONTROL and PORTS), as well as the first data packet following that (if
   the control packet is followed by another control packet or no packet in
   this case, a zero length data buffer is returned; the user should be
   careful to distinguish this case from EOF (when no control or ports data
   is returned either).  */
error_t
pipe_recv (struct pipe *pipe, int noblock, unsigned *flags, void **source,
	   char **data, size_t *data_len, size_t amount,
	   char **control, size_t *control_len,
	   mach_port_t **ports, size_t *num_ports)
{
  error_t err;
  struct packet *packet;
  struct pq *pq = pipe->queue;
  /* True if the user isn't asking for any `control' data.  */
  int data_only = (control == NULL && ports == NULL);

  /* Nothing to do.  */
  if (amount == 0)
    {
      *data_len = 0;
      if (control_len)
	*control_len = 0;
      if (num_ports)
	*num_ports = 0;
      return 0;
    }

  err = pipe_wait_readable (pipe, noblock, data_only);
  if (err)
    return err;

  packet = pq_head (pq, PACKET_TYPE_ANY, 0);

  if (data_only)
    /* The user doesn't want to know about control info, so skip any...  */
    while (packet && packet->type == PACKET_TYPE_CONTROL)
      packet = pq_next (pq, PACKET_TYPE_ANY, 0);
  else if (packet && packet->type == PACKET_TYPE_CONTROL)
    /* Read this control packet first, before looking for a data packet. */
    {
      if (control != NULL)
	packet_read (packet, control, control_len, packet_readable (packet));
      if (ports != NULL)
	/* Copy out the port rights being sent.  */
	packet_read_ports (packet, ports, num_ports);

      packet = pq_next (pq, PACKET_TYPE_DATA, NULL);
      assert_backtrace (packet);		/* pipe_write always writes a data packet.  */
    }
  else
    /* No control data... */
    {
      if (control_len)
	*control_len = 0;
      if (num_ports)
	*num_ports = 0;
    }

  if (!err)
    {
      if (packet)
	/* Read some data (PACKET must be a data packet at this point).  */
	{
	  int dq = 1;	/* True if we should dequeue this packet.  */

	  if (source)
	    packet_read_source (packet, source);

	  err = (*pipe->class->read)(packet, &dq, flags,
				     data, data_len, amount);
	  if (dq)
	    pq_dequeue (pq);
	}
      else
	/* Return EOF.  */
	*data_len = 0;
    }

  if (!err && packet)
    {
      pipe_timestamp (&pipe->read_time);

      /* And wakeup anyone that might be interested in it.  */
      _pipe_wake_writers (pipe);
    }

  return err;
}
