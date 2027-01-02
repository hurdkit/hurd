/* Delayed deallocation of port_info objects.

   Copyright (C) 2015 Free Software Foundation, Inc.

   Written by Justus Winter <4winter@informatik.uni-hamburg.de>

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
   along with the GNU Hurd.  If not, see <http://www.gnu.org/licenses/>.  */

#include <assert-backtrace.h>
#include <pthread.h>
#include "ports.h"
#include "port-head.h"

/*
 * A threadpool has a color indicating which threads belong to the old
 * generation.
 */
#define COLOR_BLACK	0
#define COLOR_WHITE	1
#define COLOR_INVALID	~0U

static inline int
valid_color (unsigned int c)
{
  return c == COLOR_BLACK || c == COLOR_WHITE;
}

static inline unsigned int
flip_color (unsigned int c)
{
  assert_backtrace (valid_color (c));
  return ! c;
}

/* Initialize the thread pool.  */
void
_ports_threadpool_init (struct ports_threadpool *pool)
{
  pthread_spin_init (&pool->lock, PTHREAD_PROCESS_PRIVATE);
  pool->color = COLOR_BLACK;
  pool->serving_threads = 0;
  pool->old_threads = 0;
  pool->old_objects = NULL;
  pool->young_threads = 0;
  pool->young_objects = NULL;
}

/* Turn all young objects and threads into old ones.  */
static inline void
flip_generations (struct ports_threadpool *pool)
{
  assert_backtrace (pool->old_threads == 0);
  assert_backtrace (pool->old_objects == NULL);
  pool->old_threads = pool->young_threads;
  pool->old_objects = pool->young_objects;
  pool->young_threads = 0;
  pool->young_objects = NULL;
  pool->color = flip_color (pool->color);
}

/* If no old thread is left, turn all young objects and threads into old ones
   and return the objects which were old, for drop_list.  */
static inline struct pi_list *
end_generation (struct ports_threadpool *pool)
{
  struct pi_list *free_list = NULL;

  if (pool->old_threads == 0)
    {
      free_list = pool->old_objects;
      pool->old_objects = NULL;
      flip_generations (pool);
    }
  return free_list;
}

/* Take THREAD out of its generation.  */
static inline void
leave_generation (struct ports_threadpool *pool, struct ports_thread *thread)
{
  assert_backtrace (valid_color (thread->color));
  if (thread->color == pool->color)
    pool->old_threads -= 1;
  else
    pool->young_threads -= 1;
  thread->color = COLOR_INVALID;
}

/* Called by a thread to join a thread pool.  */
void
_ports_thread_online (struct ports_threadpool *pool,
		      struct ports_thread *thread)
{
  pthread_spin_lock (&pool->lock);
  thread->color = flip_color (pool->color);
  pool->young_threads += 1;
  pthread_spin_unlock (&pool->lock);
}

struct pi_list
{
  struct pi_list *next;
  struct port_info *pi;
  int free_only;		/* PI has been deallocated but for its memory.  */
};

/* Drop the reference which was deferred for PI, or free its memory: no thread
   of the pool can hold a message for PI from before the deferral.  */
static void
drop (struct port_info *pi, int free_only)
{
  if (free_only)
    free (_ports_head (pi));
  else
    {
      /* The receive right was gone before the wait, so the memory need not
	 wait a second time.  */
      __atomic_store_n (&_ports_head (pi)->uncounted, PORTS_UNNAMED,
			__ATOMIC_RELEASE);
      ports_port_deref (pi);
    }
}

static void
drop_list (struct pi_list *p)
{
  while (p)
    {
      struct pi_list *old = p;
      p = p->next;
      drop (old->pi, old->free_only);
      free (old);
    }
}

/* Called by a thread that enters its quiescent period.  */
void
_ports_thread_quiescent (struct ports_threadpool *pool,
			 struct ports_thread *thread)
{
  struct pi_list *free_list;
  assert_backtrace (valid_color (thread->color));

  pthread_spin_lock (&pool->lock);
  if (thread->color == pool->color)
    {
      pool->old_threads -= 1;
      pool->young_threads += 1;
      thread->color = flip_color (thread->color);
    }
  free_list = end_generation (pool);
  pthread_spin_unlock (&pool->lock);

  drop_list (free_list);
}

/* Called by a thread which has looked up the payload of its message.  */
void
_ports_thread_serving (struct ports_threadpool *pool,
		       struct ports_thread *thread)
{
  pthread_spin_lock (&pool->lock);
  leave_generation (pool, thread);
  pool->serving_threads += 1;
  /* If this was the last old thread, the old objects are left to the next
     thread which has served its request, or has waited for one in vain.  This
     request need not wait for their clean routines.  */
  pthread_spin_unlock (&pool->lock);
}

/* Called by a thread which has served a request, before it receives again.  */
void
_ports_thread_served (struct ports_threadpool *pool,
		      struct ports_thread *thread)
{
  struct pi_list *free_list;
  assert_backtrace (! valid_color (thread->color));

  pthread_spin_lock (&pool->lock);
  pool->serving_threads -= 1;
  free_list = end_generation (pool);
  thread->color = flip_color (pool->color);
  pool->young_threads += 1;
  pthread_spin_unlock (&pool->lock);

  drop_list (free_list);
}

/* Called by a thread to leave a thread pool.  */
void
_ports_thread_offline (struct ports_threadpool *pool,
		       struct ports_thread *thread)
{
  struct pi_list *free_list;

  pthread_spin_lock (&pool->lock);
  leave_generation (pool, thread);
  free_list = end_generation (pool);
  pthread_spin_unlock (&pool->lock);

  drop_list (free_list);
}

static void
defer (struct port_info *pi, int free_only)
{
  struct ports_threadpool *pool = &pi->bucket->threadpool;

  struct pi_list *pl = malloc (sizeof *pl);
  if (pl == NULL)
    /* PI is never freed.  Memory which is dead already could carry the list
       node in its own head, at the price of a bigger head for every port.  */
    return;
  pl->pi = pi;
  pl->free_only = free_only;

  pthread_spin_lock (&pool->lock);
  if (pool->young_threads == 0 && pool->old_threads == 0
      && pool->serving_threads == 0)
    {
      /* No thread of the pool can hold a message, and none would ever drop
	 what is left here.  */
      pthread_spin_unlock (&pool->lock);
      free (pl);
      drop (pi, free_only);
      return;
    }
  pl->next = pool->young_objects;
  pool->young_objects = pl;
  if (pool->old_threads == 0 && pool->old_objects == NULL)
    flip_generations (pool);
  pthread_spin_unlock (&pool->lock);
}

/* Schedule an object for deallocation.  */
void
_ports_port_deref_deferred (struct port_info *pi)
{
  defer (pi, 0);
}

void
_ports_port_free_deferred (struct port_info *pi)
{
  defer (pi, 1);
}
