/*
   Copyright (C) 2001, 2014-2019 Free Software Foundation

   Written by Neal H Walfield <neal@cs.uml.edu>

   This file is part of the GNU Hurd.

   The GNU Hurd is free software; you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 2, or (at your option)
   any later version.

   The GNU Hurd is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
   GNU General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with the GNU Hurd.  If not, see <http://www.gnu.org/licenses/>.  */

#include "fshelp.h"
#include "rlock.h"

#include <assert.h>
#include <stdlib.h>
#include <stdint.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/types.h>
#include <hurd.h>
#include <hurd/process.h>

static inline long overlap (loff_t start, loff_t len, struct rlock_list *l)
{
  return ((len == 0 && l->len == 0)
	  || (len == 0 && l->start + l->len > start)
	  || (l->len == 0 && start + len > l->start)
	  || (l->start + l->len > start && start + len > l->start));
}

error_t
fshelp_rlock_tweak (struct rlock_box *box, pthread_mutex_t *mutex,
		    struct rlock_peropen *po, int open_mode,
		    loff_t obj_size, loff_t cur_pointer, int cmd,
		    struct flock64 *lock, mach_port_t rendezvous)
{
  inline void
  link_lock (struct rlock_list *l, loff_t start, loff_t len, int type,
	     int pid)
    {
      rlock_list_init (po, l);
      l->start = start;
      l->len = len;
      l->type = type;
      l->pid = pid;

      list_link (po, po->locks, l);
      list_link (node, &box->locks, l);
    }

  inline struct rlock_list *
  gen_lock (loff_t start, loff_t len, int type, int pid)
    {
      struct rlock_list *l = malloc (sizeof (struct rlock_list));
      if (! l)
        return NULL;

      link_lock (l, start, len, type, pid);
      return l;
    }

  inline struct rlock_list *
  rele_lock (struct rlock_list *l, int wake_waiters)
    {
      struct rlock_list *next = l->po.next;
      list_unlink (po, l);
      list_unlink (node, l);

      if (wake_waiters && l->waiting)
	pthread_cond_broadcast (&l->wait);

      pthread_cond_destroy(&l->wait);
      free (l);
      return next;
    }

  error_t
  unlock_region (loff_t start, loff_t len)
    {
      struct rlock_list *l = *po->locks;

      while (l)
	{
	  if (l->len != 0 && l->start + l->len <= start)
	    /* We start after the locked region ends.  */
	    {
	    }
	  else if (len != 0 && start + len <= l->start)
	    /* We end before this region starts.  Since we are sorted,
	       we are done.  */
	    {
	      return 0;
	    }
	  else if (start <= l->start
		   && (len == 0
		       || (l->len != 0
			   && l->start + l->len <= start + len)))
	    /* We wrap the locked region; consume it.  */
	    {
	      l = rele_lock (l, 1);
	      continue;
	    }
	  else if (start <= l->start
		   && (l->len == 0
		       || (l->start < start + len)))
	    /* The locked region is having its head unlocked.  */
	    {
	      assert (len != 0);
	      assert (l->len == 0 || start + len < l->start + l->len);

	      if (l->len != 0)
		l->len -= start + len - l->start;
	      l->start = start + len;

	      if (l->waiting)
		{
		  l->waiting = 0;
		  pthread_cond_broadcast (&l->wait);
		}
	    }
	  else if (l->start < start
		   && ((start < l->start + l->len
		        && (len == 0 || l->start + l->len <= start + len))
		       || (len == 0 && l->len == 0)))
	    /* The locked region needs its tail unlocked.  */
	    {
	      assert (len == 0
		      || (l->len != 0 && l->start + l->len <= start + len));

	      l->len = start - l->start;

	      if (l->waiting)
		{
		  l->waiting = 0;
		  pthread_cond_broadcast (&l->wait);
		}
	    }
	  else if (l->start < start
		   && (l->len == 0
		       || (len != 0
			   && start + len < l->start + l->len)))
	    /* The locked region wraps us (absolutely); crave out the
	       middle.  */
	    {
	      struct rlock_list *upper_half;

	      assert (len != 0);

	      upper_half = gen_lock (start + len,
				     l->len
				       ? l->start + l->len - (start + len)
				       : 0,
				     l->type, l->pid);
	      if (! upper_half)
		return ENOMEM;

	      l->len = start - l->start;

	      /* What a waiter wants may be free now, or belong to the
		 upper half.  */
	      if (l->waiting)
		{
		  l->waiting = 0;
		  pthread_cond_broadcast (&l->wait);
		}

	      return 0;
	    }
	  else if (start < l->start
		   && len != 0
		   && start + len <= l->start)
	    /* The locked region starts after our end.  */
	    {
	      return 0;
	    }
	  else
	    assert (! "Impossible!");

	  l = l->po.next;
	}

      return 0;
    }

  inline struct rlock_list *
  find_conflict (loff_t start, loff_t len, int type)
    {
      struct rlock_list *l;

      for (l = box->locks; l; l = l->node.next)
	{
	  if (po->locks == l->po_id)
	    continue;

	  if ((l->type == F_WRLCK || type == F_WRLCK)
	      && overlap (start, len, l))
	    return l;
	}

      return NULL;
    }

  /* Give the region the lock TYPE, whatever this open file held on it: a
     lock which it already had there is replaced, also by a weaker one (POSIX).
     Locks of the same type which overlap or touch the region become one with
     it; of those of the other type, what lies in the region goes, and their
     waiters look again.  A LEN of 0 reaches to the end of the file, however
     far that is.  Nothing changes when ENOMEM is returned.  */
  inline error_t
  merge_in (loff_t start, loff_t len, int type, int pid)
    {
      struct rlock_list *l, *next, *own, *rest;
      /* The first byte after the region, 0 when it has no end.  */
      loff_t end = len ? start + len : 0;

      /* The lock for the region, and what remains above it of a lock which
	 reaches beyond both its ends.  */
      own = malloc (sizeof *own);
      rest = malloc (sizeof *rest);
      if (! own || ! rest)
	{
	  free (own);
	  free (rest);
	  return ENOMEM;
	}

      for (l = *po->locks; l; l = next)
	{
	  loff_t l_end = l->len ? l->start + l->len : 0;

	  next = l->po.next;

	  if (l_end && l_end < start)
	    continue;
	  if (end && l->start > end)
	    /* The list is sorted: no later one reaches the region.  */
	    break;

	  if (l->type == type)
	    {
	      if (l->start < start)
		start = l->start;
	      if (end && (! l_end || l_end > end))
		end = l_end;
	      rele_lock (l, 1);
	    }
	  else if ((! l_end || l_end > start) && (! end || l->start < end))
	    {
	      int below = l->start < start;
	      int above = end && (! l_end || l_end > end);

	      if (! below && ! above)
		{
		  rele_lock (l, 1);
		  continue;
		}

	      if (below && above)
		{
		  link_lock (rest, end, l_end ? l_end - end : 0, l->type,
			     l->pid);
		  rest = NULL;
		}

	      if (below)
		l->len = start - l->start;
	      else
		{
		  l->len = l_end ? l_end - end : 0;
		  l->start = end;
		}

	      if (l->waiting)
		{
		  l->waiting = 0;
		  pthread_cond_broadcast (&l->wait);
		}
	    }
	}

      link_lock (own, start, end ? end - start : 0, type, pid);
      free (rest);
      return 0;
    }

  struct rlock_list *e;
  loff_t start;
  loff_t len;

  if (rendezvous != MACH_PORT_NULL)
    return EOPNOTSUPP;

  if (cmd != F_GETLK64
      && cmd != F_SETLK64
      && cmd != F_SETLKW64)
    return EOPNOTSUPP;

  if (lock->l_type != F_UNLCK
      && lock->l_type != F_RDLCK
      && lock->l_type != F_WRLCK)
    return EINVAL;

  if (lock->l_type == F_UNLCK)
    {
      if (cmd == F_SETLKW64)
        /* If we are unlocking a region, map F_SETLKW64 to F_SETLK64.  */
        cmd = F_SETLK64;
      else if (cmd == F_GETLK64)
	/* Impossible!  */
	return EINVAL;
    }

  /* From POSIX-1003.1: A request for an exclusive lock shall fail if
     the file descriptor was not opened with write access. */
  if ((cmd == F_SETLK64 || cmd == F_SETLKW64 )
      && lock->l_type == F_WRLCK && !(open_mode & O_WRITE))
    return EBADF;

  switch (lock->l_whence)
    {
    case SEEK_SET:
      start = lock->l_start;
      break;

    case SEEK_CUR:
      start = cur_pointer + lock->l_start;
      break;

    case SEEK_END:
      start = obj_size + lock->l_start;
      break;

    default:
      return EINVAL;
    }

  if (start < 0)
    return EINVAL;

  len = lock->l_len;
  if (len < 0)
    return EINVAL;

  /* Reject a range whose end overflows: every comparison below computes
     START + LEN in signed 64-bit arithmetic, and a wrapped end would
     corrupt the sorted-list invariants (e.g. F_UNLCK silently failing
     to remove the lock).  */
  if (len != 0 && start > INT64_MAX - len)
    return EOVERFLOW;

  if (cmd == F_SETLK64 && lock->l_type == F_UNLCK)
    return unlock_region (start, len);

retry:
  e = find_conflict (start, len, lock->l_type);

  if (cmd == F_GETLK64)
    {
      if (e)
	{
	  lock->l_type = e->type;
	  lock->l_start = e->start;
	  lock->l_whence = SEEK_SET;
	  lock->l_len = e->len;
	  /* The pid the caller told when it set the lock; -1 when it told
	     none (flock, or a C library which does not send one).  */
	  lock->l_pid = e->pid;
	  return 0;
	}
      else
	{
	  lock->l_type = F_UNLCK;
	  return 0;
	}
    }
  else
    {
      assert (cmd == F_SETLK64 || cmd == F_SETLKW64);

      if (! e)
	return merge_in (start, len, lock->l_type,
			 lock->l_pid > 0 ? lock->l_pid : -1);
      else
        {
	  if (cmd == F_SETLKW64)
	    {
	      e->waiting = 1;
	      if (pthread_hurd_cond_wait_np (&e->wait, mutex))
	        return EINTR;
	      goto retry;
	    }
	  else
	    return EAGAIN;
	}
    }
}
