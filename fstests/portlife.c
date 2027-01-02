/* Test the life of the ports of libports.

   Copyright (C) 2026 Free Software Foundation, Inc.

   This file is part of the GNU Hurd.

   The GNU Hurd is free software; you can redistribute it and/or
   modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation; either version 2, or (at
   your option) any later version.

   The GNU Hurd is distributed in the hope that it will be useful, but
   WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with the GNU Hurd.  If not, see <https://www.gnu.org/licenses/>.  */

/* A server thread answers each request with the number of the object that
   the port stands for.  Objects are made, asked and dropped, in several
   ways, and the clean routine of each must run exactly once.  In one case
   the last sender of a port goes, and there is a new one before the server
   looks at the notification.

   The last case drops the only send right while the request is on its way,
   and then makes another object of the same size.  The request must be
   answered by its own object or not at all.  A libports which holds the
   thread that receives a message with the id HELD_ID, before that thread
   looks the port up, widens the window for this.

   Before that, objects are dropped while a request to another one blocks.
   They must not wait for it.  */

#include <errno.h>
#include <error.h>
#include <hurd.h>
#include <hurd/ports.h>
#include <mach.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define REQUEST_ID 987700
#define HELD_ID 987701
#define BLOCK_ID 987702

#define ROUNDS 100
#define RENEWED_ROUNDS 4
#define HELD_ROUNDS 3
#define OBJECTS 1000
/* Numbers start here, so that none of them looks like success.  */
#define BASE 1000

/* How long an answer may take, in milliseconds.  */
#define LIMIT 5000
#define CLEAN_LIMIT 60000

struct object
{
  struct port_info pi;
  int number;
  /* Too big for the caches of malloc which are per thread.  */
  char room[3000];
};

static struct port_bucket *bucket;
static struct port_class *class;
/* 1 while a request with the id BLOCK_ID is served, which lasts until this
   is 2.  */
static int blocked;
static int made;
static int cleaned[OBJECTS];
static int failed;

/* The next notification for the port of this object waits in the server
   until the test lets it go on.  */
static struct object *renewing;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t changed = PTHREAD_COND_INITIALIZER;
static enum { IDLE, HELD, GO, HANDLED } stage;

static void
clean (void *p)
{
  struct object *o = p;

  __atomic_add_fetch (&cleaned[o->number - BASE], 1, __ATOMIC_RELAXED);
}

static void
set_stage (int new)
{
  pthread_mutex_lock (&lock);
  stage = new;
  pthread_cond_broadcast (&changed);
  pthread_mutex_unlock (&lock);
}

static void
wait_stage (int which)
{
  pthread_mutex_lock (&lock);
  while (stage != which)
    pthread_cond_wait (&changed, &lock);
  pthread_mutex_unlock (&lock);
}

static int
notify (mach_msg_header_t *in, mach_msg_header_t *out)
{
  struct object *o = (struct object *) in->msgh_protected_payload;
  int ok;

  if (! __atomic_compare_exchange_n (&renewing, &o, NULL, 0, __ATOMIC_SEQ_CST,
				     __ATOMIC_SEQ_CST))
    return ports_notify_server (in, out);

  set_stage (HELD);
  wait_stage (GO);
  ok = ports_notify_server (in, out);
  set_stage (HANDLED);
  return ok;
}

static int
demuxer (mach_msg_header_t *in, mach_msg_header_t *out)
{
  mig_reply_header_t *reply = (mig_reply_header_t *) out;
  struct object *o;

  if (in->msgh_id != REQUEST_ID && in->msgh_id != HELD_ID
      && in->msgh_id != BLOCK_ID)
    return notify (in, out);

  if (in->msgh_id == BLOCK_ID)
    {
      __atomic_store_n (&blocked, 1, __ATOMIC_RELEASE);
      while (__atomic_load_n (&blocked, __ATOMIC_ACQUIRE) != 2)
	usleep (10 * 1000);
    }

  o = ports_lookup_payload (bucket, in->msgh_protected_payload, class);
  if (o)
    {
      reply->RetCode = o->number;
      ports_port_deref (o);
    }
  else
    reply->RetCode = EOPNOTSUPP;
  return 1;
}

static void *
serve (void *arg)
{
  ports_manage_port_operations_multithread (bucket, demuxer, 0, 0, 0);
  return 0;
}

static void
check (error_t err, const char *what)
{
  if (err)
    error (2, err, "%s", what);
}

static void
result (const char *name, int ok)
{
  printf ("%s: %s\n", ok ? "pass" : "FAIL", name);
  failed |= ! ok;
}

/* A new object, with one reference for the caller.  */
static struct object *
make (void)
{
  struct object *o;

  check (ports_create_port (class, bucket, sizeof *o, &o),
	 "ports_create_port");
  o->number = BASE + made++;
  return o;
}

static mach_port_t
right (struct object *o)
{
  mach_port_t port = ports_get_send_right (o);

  if (port == MACH_PORT_NULL)
    error (2, errno, "ports_get_send_right");
  return port;
}

static void
release (mach_port_t port)
{
  check (mach_port_deallocate (mach_task_self (), port),
	 "mach_port_deallocate");
}

/* Send a request to PORT, and return the reply port for its answer.  */
static mach_port_t
send_request (mach_port_t port, int id)
{
  mach_port_t reply = mach_reply_port ();
  mach_msg_header_t msg;

  memset (&msg, 0, sizeof msg);
  msg.msgh_bits = MACH_MSGH_BITS (MACH_MSG_TYPE_COPY_SEND,
				  MACH_MSG_TYPE_MAKE_SEND_ONCE);
  msg.msgh_size = sizeof msg;
  msg.msgh_remote_port = port;
  msg.msgh_local_port = reply;
  msg.msgh_id = id;
  check (mach_msg (&msg, MACH_SEND_MSG, sizeof msg, 0, MACH_PORT_NULL,
		   MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL), "send");
  return reply;
}

/* The answer which comes to REPLY, or -1.  */
static int
answer (mach_port_t reply)
{
  struct
  {
    mig_reply_header_t reply;
    char trailer[64];
  } msg;
  error_t err;

  err = mach_msg (&msg.reply.Head, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0,
		  sizeof msg, reply, LIMIT, MACH_PORT_NULL);
  mach_port_mod_refs (mach_task_self (), reply, MACH_PORT_RIGHT_RECEIVE, -1);
  return err ? -1 : msg.reply.RetCode;
}

static int
ask (mach_port_t port)
{
  return answer (send_request (port, REQUEST_ID));
}

/* A port which loses its last send right.  */
static int
plain (int i)
{
  struct object *o = make ();
  int number = o->number, ok;
  mach_port_t port = right (o);

  ports_port_deref (o);
  ok = ask (port) == number;
  release (port);
  return ok;
}

static int
destroyed (int i)
{
  struct object *o = make ();
  mach_port_t port = right (o);
  int ok = ask (port) == o->number;

  check (ports_destroy_right (o), "ports_destroy_right");
  ports_port_deref (o);
  release (port);
  return ok;
}

static int
claimed (int i)
{
  struct object *o = make ();
  mach_port_t port = right (o), receive;
  int ok = ask (port) == o->number;

  receive = ports_claim_right (o);
  check (mach_port_mod_refs (mach_task_self (), receive,
			     MACH_PORT_RIGHT_RECEIVE, -1), "destroy");
  release (port);
  ports_port_deref (o);
  return ok;
}

static int
reallocated (int i)
{
  struct object *o = make ();
  mach_port_t old = right (o), new;
  int number = o->number;
  int ok = ask (old) == number;

  ports_reallocate_port (o);
  new = right (o);
  release (old);
  ports_port_deref (o);
  ok &= ask (new) == number;
  release (new);
  return ok;
}

/* The receive right of FROM goes to TO, which in every other round has
   senders of its own.  */
static int
transferred (int i)
{
  struct object *to = make (), *from = make ();
  int number = to->number;
  mach_port_t port = right (from), old = MACH_PORT_NULL;
  int ok = ask (port) == from->number;

  if (i % 2)
    old = right (to);
  check (ports_transfer_right (to, from), "ports_transfer_right");
  ports_port_deref (from);
  ports_port_deref (to);
  ok &= ask (port) == number;
  release (port);
  if (old != MACH_PORT_NULL)
    release (old);
  return ok;
}

static void
insert (mach_port_t receive)
{
  check (mach_port_insert_right (mach_task_self (), receive, receive,
				 MACH_MSG_TYPE_MAKE_SEND), "insert");
}

/* In every other round the right has a sender when it is imported.  */
static int
imported (int i)
{
  struct object *o;
  mach_port_t receive, port;
  int number = BASE + made++, ok;

  check (mach_port_allocate (mach_task_self (), MACH_PORT_RIGHT_RECEIVE,
			     &receive), "mach_port_allocate");
  if (i % 2)
    insert (receive);
  check (ports_import_port (class, bucket, receive, sizeof *o, &o),
	 "ports_import_port");
  o->number = number;
  port = i % 2 ? receive : right (o);
  ports_port_deref (o);
  ok = ask (port) == number;
  release (port);
  return ok;
}

/* The port gets a new sender after the last one has gone and before the
   server looks at the notification.  In every other round it is imported, and
   the kernel has not counted its sender: that is so for a right which comes
   in a message.  */
static int
renewed (int i)
{
  struct object *o;
  mach_port_t port;
  int number, waited, ok;

  if (i % 2)
    {
      check (mach_port_allocate (mach_task_self (), MACH_PORT_RIGHT_RECEIVE,
				 &port), "mach_port_allocate");
      insert (port);
      check (mach_port_set_mscount (mach_task_self (), port, 0),
	     "mach_port_set_mscount");
      check (ports_import_port (class, bucket, port, sizeof *o, &o),
	     "ports_import_port");
      o->number = BASE + made++;
    }
  else
    {
      o = make ();
      port = right (o);
    }
  number = o->number;

  set_stage (IDLE);
  __atomic_store_n (&renewing, o, __ATOMIC_SEQ_CST);
  release (port);
  wait_stage (HELD);
  if (i % 2)
    insert (port);
  else
    port = right (o);
  ports_port_deref (o);
  set_stage (GO);
  wait_stage (HANDLED);

  ok = ask (port) == number;
  release (port);
  for (waited = 0; waited < LIMIT && ! cleaned[number - BASE]; waited += 10)
    usleep (10 * 1000);
  if (! cleaned[number - BASE])
    printf ("object %d is still there\n", number);
  return ok && cleaned[number - BASE];
}

/* The number of the objects from FIRST on whose clean routine has not run.  */
static int
unclean (int first)
{
  int i, n = 0;

  for (i = first; i < made; i++)
    n += ! __atomic_load_n (&cleaned[i], __ATOMIC_RELAXED);
  return n;
}

/* Wait until the clean routines of all objects from FIRST on have run.  The
   reference of a destroyed port is dropped when every thread of the server has
   been idle once, which takes some seconds.  */
static int
wait_clean (int first)
{
  int waited;

  for (waited = 0; unclean (first) && waited < CLEAN_LIMIT; waited += 10)
    usleep (10 * 1000);
  return ! unclean (first);
}

static int
beside_blocked (void)
{
  struct object *o = make ();
  int number = o->number, first = made, i, waited, ok;
  mach_port_t port = right (o), reply = send_request (port, BLOCK_ID);

  for (waited = 0; ! __atomic_load_n (&blocked, __ATOMIC_ACQUIRE)
		   && waited < LIMIT; waited += 10)
    usleep (10 * 1000);
  ok = waited < LIMIT;
  for (i = 0; i < ROUNDS; i++)
    ok &= destroyed (i);
  if (! wait_clean (first))
    {
      printf ("%d of %d clean routines have not run while a request blocks\n",
	      unclean (first), ROUNDS);
      ok = 0;
    }
  __atomic_store_n (&blocked, 2, __ATOMIC_RELEASE);
  ok &= answer (reply) == number;
  release (port);
  ports_port_deref (o);
  return ok;
}

static int
held (void)
{
  /* The spacers keep the freed block of the first object in one piece.  */
  void *before = malloc (64);
  struct object *o = make ();
  void *after = malloc (64);
  struct object *other;
  int number = o->number, got, ok;
  mach_port_t port = right (o), reply;

  ports_port_deref (o);
  reply = send_request (port, HELD_ID);
  usleep (100 * 1000);
  release (port);
  usleep (200 * 1000);
  other = make ();
  got = answer (reply);
  ok = got == number || got == EOPNOTSUPP;
  if (! ok)
    printf ("the request to object %d was answered with %d, the other object "
	    "is %d\n", number, got, other->number);
  ports_port_deref (other);
  free (before);
  free (after);
  return ok;
}

int
main (void)
{
  static const struct
  {
    const char *name;
    int (*run) (int);
  } cases[] = {
    { "a port which loses its senders", plain },
    { "ports_destroy_right", destroyed },
    { "ports_claim_right", claimed },
    { "ports_reallocate_port", reallocated },
    { "ports_transfer_right", transferred },
    { "ports_import_port", imported },
  };
  pthread_t thread;
  int i, c, wrong;

  setvbuf (stdout, NULL, _IOLBF, 0);
  bucket = ports_create_bucket ();
  class = ports_create_class (clean, 0);
  if (! bucket || ! class)
    error (2, errno, "no bucket or class");
  errno = pthread_create (&thread, NULL, serve, NULL);
  if (errno)
    error (2, errno, "pthread_create");

  for (c = 0; c < sizeof cases / sizeof cases[0]; c++)
    {
      for (wrong = 0, i = 0; i < ROUNDS; i++)
	wrong += ! cases[c].run (i);
      if (wrong)
	printf ("%d of %d requests not answered as expected\n", wrong, ROUNDS);
      result (cases[c].name, ! wrong);
    }

  for (wrong = 0, i = 0; i < RENEWED_ROUNDS; i++)
    wrong += ! renewed (i);
  result ("a new sender before the notification about the last one", ! wrong);

  result ("ports_destroy_right while a request blocks", beside_blocked ());

  for (wrong = 0, i = 0; i < HELD_ROUNDS; i++)
    wrong += ! held ();
  result ("a request and the end of its port at the same time", ! wrong);

  wait_clean (0);
  usleep (200 * 1000);
  for (wrong = 0, i = 0; i < made; i++)
    wrong += cleaned[i] != 1;
  if (wrong)
    printf ("%d of %d clean routines did not run exactly once\n", wrong, made);
  result ("every clean routine runs once", ! wrong);

  return failed;
}
