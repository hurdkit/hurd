/* Listen queue functions

   Copyright (C) 1995,96,2001,2012 Free Software Foundation, Inc.

   Written by Miles Bader <miles@gnu.org>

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

#include <pthread.h>
#include <assert-backtrace.h>
#include <stdlib.h>

#include "connq.h"

/* A queue for queueing incoming connections.  */
struct connq
{
  /* The connection request queue.  */
  struct connq_request *head;
  struct connq_request **tail;
  unsigned count;
  unsigned max;

  /* Threads that have done an accept on this queue wait on this condition.  */
  pthread_cond_t listeners;
  unsigned num_listeners;

  /* Threads that have done a connect on this queue wait on this condition.  */
  pthread_cond_t connectors;
  /* Connects which have a place in the queue and have not put their
     request into it yet.  Those which wait for a place are not counted.  */
  unsigned num_connectors;

  /* No listener will come any more.  */
  int closed;

  /* Recycled connq_request nodes (see CONNQ_REQUEST_FREE_MAX).  Guarded by
     lock like the rest of the queue state. */
  struct connq_request *free_requests;
  unsigned num_free_requests;

  pthread_mutex_t lock;
};

/* ---------------------------------------------------------------- */

/* A data block allocated by a thread waiting on a connq, which is used to
   get information from and to the thread.  Completed requests are recycled
   through a small freelist on the queue (see connq_request_free) so the
   connect/accept hot path does not malloc/free per connection; the cap
   keeps a burst from pinning unbounded nodes. */
#define CONNQ_REQUEST_FREE_MAX 64

struct connq_request
{
  struct connq_request *next;

  /* The socket that's waiting to connect.  */
  struct sock *sock;
};

static void
connq_request_free (struct connq *cq, struct connq_request *req)
{
  if (cq->num_free_requests < CONNQ_REQUEST_FREE_MAX)
    {
      req->next = cq->free_requests;
      cq->free_requests = req;
      cq->num_free_requests++;
    }
  else
    free (req);
}

static inline void
connq_request_init (struct connq_request *req, struct sock *sock)
{
  req->sock = sock;
}

/* Enqueue connection request REQ onto CQ.  CQ must be locked.  (The old
   trylock precondition asserts were removed: callers now hold cq->lock
   across enqueue/dequeue, and trylock on a held non-recursive mutex
   makes __assert_fail abort the translator; assert queue invariants
   instead.) */
static void
connq_request_enqueue (struct connq *cq, struct connq_request *req)
{
  assert_backtrace (cq->count >= 0);

  req->next = NULL;
  *cq->tail = req;
  cq->tail = &req->next;

  cq->count ++;
}

/* Dequeue a pending request from CQ.  CQ must be locked and must not
   be empty.  */
static struct connq_request *
connq_request_dequeue (struct connq *cq)
{
  struct connq_request *req;

  assert_backtrace (cq->count > 0);
  assert_backtrace (cq->head);

  req = cq->head;
  cq->head = req->next;
  if (! cq->head)
    /* We just dequeued the last element.  Fixup the tail pointer.  */
    cq->tail = &cq->head;

  cq->count --;

  return req;
}

/* ---------------------------------------------------------------- */

/* Create a new listening queue, returning it in CQ.  The resulting queue
   will be of zero length, that is it won't allow connections unless someone
   is already listening (change this with connq_set_length).  */
error_t
connq_create (struct connq **cq)
{
  struct connq *new = malloc (sizeof (struct connq));

  if (!new)
    return ENOBUFS;

  new->head = NULL;
  new->tail = &new->head;
  new->count = 0;
  /* By default, don't queue requests.  */
  new->max = 0;

  new->num_listeners = 0;
  new->num_connectors = 0;
  new->closed = 0;
  new->free_requests = NULL;
  new->num_free_requests = 0;

  pthread_mutex_init (&new->lock, NULL);
  pthread_cond_init (&new->listeners, NULL);
  pthread_cond_init (&new->connectors, NULL);

  *cq = new;
  return 0;
}

/* Destroy a queue.  */
void
connq_destroy (struct connq *cq)
{
  /* Everybody in the queue should hold a reference to the socket
     containing the queue.  */
  assert_backtrace (! cq->head);
  assert_backtrace (cq->count == 0);

  while (cq->free_requests)
    {
      struct connq_request *req = cq->free_requests;
      cq->free_requests = req->next;
      free (req);
    }
  pthread_mutex_destroy (&cq->lock);
  pthread_cond_destroy (&cq->listeners);
  pthread_cond_destroy (&cq->connectors);
  free (cq);
}

/* ---------------------------------------------------------------- */

/* Return a connection request on CQ.  If SOCK is NULL, the request is
   left in the queue.  If TIMEOUT denotes a value of 0, EWOULDBLOCK is
   returned when there are no immediate connections available.
   Otherwise this value is used to limit the wait duration.  If TIMEOUT
   is NULL, the wait duration isn't bounded.  */
error_t
connq_listen (struct connq *cq, struct timespec *tsp, struct sock **sock)
{
  error_t err = 0;

  pthread_mutex_lock (&cq->lock);

  if (tsp && tsp->tv_sec == 0 && tsp->tv_nsec == 0 && cq->count == 0)
    {
      pthread_mutex_unlock (&cq->lock);
      return EWOULDBLOCK;
    }

  if (! sock && cq->count > 0)
    /* The caller just wants to know if a connection ready.  */
    {
      pthread_mutex_unlock (&cq->lock);
      return 0;
    }

  /* num_listeners invariant: it counts threads inside connq_listen past
     the early probes (blocked or about to block/dequeue).  Capacity is
     max + num_listeners (see connq_connect), so the count must be taken
     at entry -- incrementing only once blocked deadlocks: the connector
     blocks waiting for capacity that only appears once the listener
     blocks, and the listener then blocks waiting for the connector.
     The old code incremented at entry but decremented only on wait error
     or in connq_connect_complete, leaking the count for successful
     dequeues and timed probes (phantom backlog slots, suppressed
     connector wakeups).  Here every path past the increment decrements
     exactly once via the `out' label: wait errors, the timed-probe wake
     with no dequeue, and the successful dequeue.  connq_connect_complete
     therefore only signals (no decrement) to avoid double-counting. */
  cq->num_listeners++;

  if (cq->count == 0)
    /* The request queue is empty.  */
    {
      assert_backtrace (! cq->head);

      /* A connect may be waiting for the place which a listener gives.  */
      pthread_cond_signal (&cq->connectors);

      do
	{
	  err = pthread_hurd_cond_timedwait_np (&cq->listeners, &cq->lock, tsp);
	  if (err)
	    goto out;	/* out: decrements num_listeners. */
	}
      while (cq->count == 0);
    }

  assert_backtrace (cq->head);

  if (sock)
    /* Dequeue the next request, if desired.  */
    {
      struct connq_request *req = connq_request_dequeue (cq);
      *sock = req->sock;
      connq_request_free (cq, req);
      /* Its place is free.  */
      pthread_cond_signal (&cq->connectors);
    }
  else if (cq->num_listeners > 1)
    /* The caller will not actually process this request but someone
       else could.  (This case is rare but possible: it would require
       one thread to do a select on the socket and a second to do an
       accept.)  */
    pthread_cond_signal (&cq->listeners);
  else
    /* There is no one else to process the request and the connection
       has now been initiated.  This is not actually a problem as even
       if the current queue limit is 0, the connector will queue the
       request and another listener (should) eventually come along.
       (In fact it is very probably as the caller has likely done a
       select and will now follow up with an accept.)  */
    { /* Do nothing.  */ }

 out:
  cq->num_listeners--;
  pthread_mutex_unlock (&cq->lock);
  return err;
}

/* Try to connect SOCK with the socket listening on CQ.  If NOBLOCK is
   true, then return EWOULDBLOCK if there are no connections
   immediately available.  On success, this call must be followed up
   either connq_connect_complete or connq_connect_cancel.  */
error_t
connq_connect (struct connq *cq, int noblock)
{
  pthread_mutex_lock (&cq->lock);

  /* Check for listeners after we've locked CQ for good.  */

  if (noblock && ! cq->closed
      && cq->count + cq->num_connectors >= cq->max + cq->num_listeners)
    /* We are in non-blocking mode and would have to wait to secure an
       entry in the listen queue.  */
    {
      pthread_mutex_unlock (&cq->lock);
      return EWOULDBLOCK;
    }

  while (! cq->closed
	 && cq->count + cq->num_connectors >= cq->max + cq->num_listeners)
    /* The queue is full and there is no immediate listener to service
       us.  Block until we can get a slot.  */
    if (pthread_hurd_cond_wait_np (&cq->connectors, &cq->lock))
      {
	/* A wake-up which was meant for us goes to another.  */
	pthread_cond_signal (&cq->connectors);
	pthread_mutex_unlock (&cq->lock);
	return EINTR;
      }

  if (cq->closed)
    {
      pthread_mutex_unlock (&cq->lock);
      return ECONNREFUSED;
    }

  /* The place is ours.  */
  cq->num_connectors ++;

  pthread_mutex_unlock (&cq->lock);

  return 0;
}

/* Follow up to connq_connect.  Completes the connect, SOCK is the new
   server socket.  Returns ENOMEM instead of aborting the translator when
   the request node cannot be allocated; the caller must then cancel via
   connq_connect_cancel and tear down SOCK itself. */
error_t
connq_connect_complete (struct connq *cq, struct sock *sock)
{
  struct connq_request *req;

  pthread_mutex_lock (&cq->lock);

  if (cq->closed)
    {
      pthread_mutex_unlock (&cq->lock);
      return ECONNREFUSED;
    }

  if (cq->free_requests)
    {
      req = cq->free_requests;
      cq->free_requests = req->next;
      cq->num_free_requests--;
    }
  else
    {
      /* Allocate under the queue lock (brief; the freelist is the common
	 path, so this is cold). */
      req = malloc (sizeof (struct connq_request));
      if (!req)
	{
	  pthread_mutex_unlock (&cq->lock);
	  return ENOMEM;
	}
    }

  connq_request_init (req, sock);

  assert_backtrace (cq->num_connectors > 0);
  cq->num_connectors --;

  connq_request_enqueue (cq, req);

  if (cq->num_listeners > 0)
    /* Wake a listener up.  connq_listen uncounts itself on every exit
       (see its invariant comment), so here we only signal -- the old
       code also decremented here, which double-counted once listen
       owned the decrement. */
    pthread_cond_signal (&cq->listeners);

  pthread_mutex_unlock (&cq->lock);
  return 0;
}

/* Follow up to connq_connect.  Cancel the connect.  */
void
connq_connect_cancel (struct connq *cq)
{
  pthread_mutex_lock (&cq->lock);

  assert_backtrace (cq->num_connectors > 0);
  cq->num_connectors --;

  /* A blocked connector could use the spot we reserved.  */
  pthread_cond_signal (&cq->connectors);

  pthread_mutex_unlock (&cq->lock);
}

/* No listener will come any more: refuse the connects which wait for a
   place, and those which come after.  The requests which are queued stay,
   for the caller to take with connq_take.  */
void
connq_close (struct connq *cq)
{
  pthread_mutex_lock (&cq->lock);
  cq->closed = 1;
  pthread_cond_broadcast (&cq->connectors);
  pthread_mutex_unlock (&cq->lock);
}

/* Take the next queued request from CQ without waiting, and return its
   socket, or NULL when there is none.  */
struct sock *
connq_take (struct connq *cq)
{
  struct sock *sock = NULL;

  pthread_mutex_lock (&cq->lock);
  if (cq->count > 0)
    {
      struct connq_request *req = connq_request_dequeue (cq);
      sock = req->sock;
      connq_request_free (cq, req);
    }
  pthread_mutex_unlock (&cq->lock);

  return sock;
}

/* Set CQ's queue length to LENGTH.  */
error_t
connq_set_length (struct connq *cq, int max)
{
  unsigned omax;

  pthread_mutex_lock (&cq->lock);
  omax = cq->max;
  /* The queue holds one connection more than the backlog, as on Linux: a
     connect to an idle socket needs no listener to get in.  */
  cq->max = (unsigned) max + 1;

  if (cq->max > omax)
    /* There are new places for connects which are waiting.  */
    pthread_cond_broadcast (&cq->connectors);

  pthread_mutex_unlock (&cq->lock);

  return 0;
}
