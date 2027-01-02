/* Virtual Inode management routines
   Copyright (C) 2002 Free Software Foundation, Inc.
   Written by Marcus Brinkmann.

   This file is part of the GNU Hurd.

   The GNU Hurd is free software; you can redistribute it and/or modify it
   under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 2, or (at your option)
   any later version.

   The GNU Hurd is distributed in the hope that it will be useful, but
   WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with this program; if not, write to the Free Software
   Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111, USA. */

/* TODO: Improve NEW by keeping a bitmap of free inodes.
   TODO: Improve RLOOKUP by keeping an open hash for keys (need to change
   CHANGE and FREE, too).
   TODO: Improve FREE by keeping the highest inode in use and keep it
   up-to-date. When a table page can be freed, do so.  */

#include <stdlib.h>
#include <assert-backtrace.h>
#include <string.h>
#include <pthread.h>
#include "virt-inode.h"

/* Each virtual inode has one or two keys: its place in a directory,
   and, while a rename is under way, a second place (the new name is
   entered before the old name is removed; the link count is 2 then).
   Both keys must not be zero.  A zero second key is none.  */
struct v_inode
{
  vi_key_t key;
  vi_key_t key2;
};

vi_key_t vi_zero_key = {0, 0};

/* All inodes are stored in a table by their index number - 1.
   Decrementing by one is necessary because inode numbers start from 1,
   but our table is zero based.  */

#define LOG2_TABLE_PAGE_SIZE 10
#define TABLE_PAGE_SIZE (1 << LOG2_TABLE_PAGE_SIZE)

struct table_page
{
  struct table_page *next;

  struct v_inode vi[TABLE_PAGE_SIZE];
};

struct table_page *inode_table;

pthread_spinlock_t inode_table_lock = PTHREAD_SPINLOCK_INITIALIZER;

/* See vi_new and vi_rlookup.  */
error_t
_vi_new(vi_key_t key, ino_t *inode, inode_t *v_inode)
{
  struct table_page *table = inode_table;
  struct table_page *prev_table = 0;
  int page = 0;
  int offset = 0;

  while (table && !(vi_key_equal (table->vi[offset].key, vi_zero_key)
		    && vi_key_equal (table->vi[offset].key2, vi_zero_key)))
    {
      offset++;
      if (offset == TABLE_PAGE_SIZE)
	{
	  offset = 0;
	  page++;
	  prev_table = table;
	  table = table->next;
	}
    }

  if (table)
    {
      table->vi[offset].key = key;
      table->vi[offset].key2 = vi_zero_key;
      /* See above for rationale of increment. */
      *inode = (page << LOG2_TABLE_PAGE_SIZE) + offset + 1;
      *v_inode = &table->vi[offset];
    }
  else
    {
      struct table_page **pagep;

      if (prev_table)
	pagep = &prev_table->next;
      else
	pagep = &inode_table;
      *pagep = (struct table_page *) malloc (sizeof (struct table_page));
      if (!*pagep)
	{
	  return ENOSPC;
	}
      memset (*pagep, 0, sizeof (struct table_page));
      (*pagep)->vi[0].key = key;
      /* See above for rationale of increment. */
      *inode = (page << LOG2_TABLE_PAGE_SIZE) + 1;
      *v_inode = &(*pagep)->vi[0];
    }

  return 0;
}

/* Allocate a new inode number INODE for KEY and return it as well as
   the virtual inode V_INODE. Return 0 on success, otherwise an error
   value (ENOSPC).  */
error_t
vi_new(vi_key_t key, ino_t *inode, inode_t *v_inode)
{
  error_t err;

  assert_backtrace (!vi_key_equal (key, vi_zero_key));

  pthread_spin_lock (&inode_table_lock);
  err = _vi_new(key, inode, v_inode);
  pthread_spin_unlock (&inode_table_lock);

  return err;
}

/* Get the key for virtual inode V_INODE.  */
vi_key_t
vi_key(inode_t v_inode)
{
  return v_inode->key;
}

/* Get the inode V_INODE belonging to inode number INODE.
   Returns 0 if this inode number is free.  */
inode_t
vi_lookup(ino_t inode)
{
  struct table_page *table = inode_table;
  /* See above for rationale of decrement. */
  int page = (inode - 1) >> LOG2_TABLE_PAGE_SIZE;
  int offset = (inode - 1) & (TABLE_PAGE_SIZE - 1);
  inode_t v_inode = 0;

  pthread_spin_lock (&inode_table_lock);

  while (table && page > 0)
    {
      page--;
      table = table->next;
    }

  if (table)
    v_inode = &table->vi[offset];

  pthread_spin_unlock (&inode_table_lock);

  return v_inode;
}

/* Get the inode number and virtual inode belonging to key KEY.
   Returns 0 on success and EINVAL if no inode is found for KEY and
   CREATE is false. Otherwise, if CREATE is true, allocate new inode.  */
error_t
vi_rlookup(vi_key_t key, ino_t *inode, inode_t *v_inode, int create)
{
  error_t err = 0;
  struct table_page *table = inode_table;
  int page = 0;
  int offset = 0;

  assert_backtrace (!vi_key_equal (key, vi_zero_key));

  pthread_spin_lock (&inode_table_lock);

  while (table
	 && !vi_key_equal (table->vi[offset].key, key)
	 && !vi_key_equal (table->vi[offset].key2, key))
    {
      offset++;
      if (offset == TABLE_PAGE_SIZE)
	{
	  offset = 0;
	  page++;
	  table = table->next;
	}
    }

  if (table)
    {
      /* See above for rationale of increment. */
      *inode = (page << LOG2_TABLE_PAGE_SIZE) + offset + 1;
      *v_inode = &table->vi[offset];
    }
  else
    {
      if (create)
	err = _vi_new (key, inode, v_inode);
      else
	err = EINVAL;
    }

  pthread_spin_unlock (&inode_table_lock);

  return err;
}

/* The virtual inode with number INODE, or 0; the table lock must be
   held.  */
static struct v_inode *
vi_at (ino_t inode)
{
  struct table_page *table = inode_table;
  int page = (inode - 1) >> LOG2_TABLE_PAGE_SIZE;
  int offset = (inode - 1) & (TABLE_PAGE_SIZE - 1);

  while (table && page > 0)
    {
      page--;
      table = table->next;
    }
  return table ? &table->vi[offset] : 0;
}

/* A node that is not entered anywhere yet has the magic key {0, 2}.  */
static int
vi_unplaced (vi_key_t key)
{
  vi_key_t unplaced = { 0, 2 };

  return vi_key_equal (key, unplaced);
}

/* Put KEY into the virtual inode INODE: as its first key when it is
   not entered anywhere yet, otherwise as its second key (a rename in
   progress: the node has two places for a while).  */
error_t
vi_enter (ino_t inode, vi_key_t key, int *first)
{
  struct v_inode *v;
  error_t err = 0;

  assert_backtrace (!vi_key_equal (key, vi_zero_key));

  pthread_spin_lock (&inode_table_lock);
  v = vi_at (inode);
  if (v == 0)
    err = EINVAL;
  else if (vi_unplaced (v->key))
    {
      if (!vi_key_equal (v->key2, vi_zero_key))
	err = EINVAL;
      else
	{
	  v->key = key;
	  *first = 1;
	}
    }
  else
    {
      if (!vi_key_equal (v->key2, vi_zero_key))
	err = EINVAL;
      else
	{
	  v->key2 = key;
	  *first = 0;
	}
    }
  pthread_spin_unlock (&inode_table_lock);
  return err;
}

/* Take the place KEY away from the virtual inode that has it.  */
enum vi_leave_result
vi_leave (vi_key_t key, ino_t *inode, vi_key_t *new_key)
{
  struct table_page *table = inode_table;
  int page = 0;
  int offset = 0;
  enum vi_leave_result result = VI_LEAVE_NONE;

  *inode = 0;
  if (new_key)
    *new_key = vi_zero_key;

  assert_backtrace (!vi_key_equal (key, vi_zero_key));

  pthread_spin_lock (&inode_table_lock);

  while (table)
    {
      struct v_inode *v = &table->vi[offset];

      if (vi_key_equal (v->key, key))
	{
	  *inode = (page << LOG2_TABLE_PAGE_SIZE) + offset + 1;
	  if (!vi_key_equal (v->key2, vi_zero_key))
	    {
	      if (new_key)
		*new_key = v->key2;
	      v->key = v->key2;
	      v->key2 = vi_zero_key;
	      result = VI_LEAVE_MOVED;
	    }
	  else
	    {
	      vi_key_t gone = { 0, 2 };

	      v->key = gone;
	      result = VI_LEAVE_GONE;
	    }
	  break;
	}
      else if (vi_key_equal (v->key2, key))
	{
	  *inode = (page << LOG2_TABLE_PAGE_SIZE) + offset + 1;
	  v->key2 = vi_zero_key;
	  result = VI_LEAVE_SECOND;
	  break;
	}

      offset++;
      if (offset == TABLE_PAGE_SIZE)
	{
	  offset = 0;
	  page++;
	  table = table->next;
	}
    }

  pthread_spin_unlock (&inode_table_lock);
  return result;
}

/* Release virtual inode V_INODE, freeing the inode number.  Return
   the key.  */
vi_key_t vi_free(inode_t v_inode)
{
  vi_key_t key;
  pthread_spin_lock (&inode_table_lock);
  key = v_inode->key;
  v_inode->key = vi_zero_key;
  v_inode->key2 = vi_zero_key;
  pthread_spin_unlock (&inode_table_lock);
  return key;
}
