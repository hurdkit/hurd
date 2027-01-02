/* virt-inode.h - Public interface for the virtual inode management routines.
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

#ifndef VIRT_INODE_H
#define VIRT_INODE_H

#include <errno.h>
#include <dirent.h>

/* Define struct vi_key to match your needs, and vi_key_equal with it.
   It is passed by copy, so don't make it too huge.  */

struct vi_key
{
  ino_t dir_inode;
  int dir_offset;
};

typedef struct vi_key vi_key_t;

/* Return whether A and B are the same key.  This compares the members
   and not the bytes: with an ino_t of 64 bits the structure ends with
   padding, and that holds whatever was in the register or on the stack
   before.  */
static inline int
vi_key_equal (vi_key_t a, vi_key_t b)
{
  return a.dir_inode == b.dir_inode && a.dir_offset == b.dir_offset;
}

extern vi_key_t vi_zero_key;

typedef struct v_inode *inode_t;

/* Allocate a new inode number INODE for KEY and return it as well as
   the virtual inode V_INODE. Return 0 on success, otherwise an error
   value (ENOSPC).  */
error_t vi_new(vi_key_t key, ino_t *inode, inode_t *v_inode);

/* Get the key for virtual inode V_INODE. */
vi_key_t vi_key(inode_t v_inode);

/* Get the inode V_INODE belonging to inode number INODE.
   Returns 0 if this inode number is free.  */
inode_t vi_lookup(ino_t inode);

/* Get the inode number and virtual inode belonging to key KEY.
   Returns 0 on success and EINVAL if no inode is found for KEY and
   CREATE is false. Otherwise, if CREATE is true, allocate a new
   inode.  */
error_t vi_rlookup(vi_key_t key, ino_t *inode, inode_t *v_inode, int create);

/* Change the place of virtual inode INODE to KEY.  A node that is not
   entered anywhere yet (its first key is the magic key {0, 2}) gets
   KEY as its first key and *FIRST is set to 1.  A node that already
   has a place (a rename in progress) gets KEY as its second key, and
   *FIRST is set to 0.  */
error_t vi_enter(ino_t inode, vi_key_t key, int *first);

enum vi_leave_result
{
  /* No virtual inode has this place.  */
  VI_LEAVE_NONE = 0,
  /* The first place was removed and there was no second one: the key
     is now {0, 2}.  */
  VI_LEAVE_GONE,
  /* The second place was removed: the first key stays.  */
  VI_LEAVE_SECOND,
  /* The first place was removed and the second one became the first.
     *NEW_KEY receives it.  */
  VI_LEAVE_MOVED,
};

/* Take the place KEY from the virtual inode that has it.  *INODE
   receives its inode number (0 when there is none), NEW_KEY the new
   first key when the result is VI_LEAVE_MOVED.  */
enum vi_leave_result vi_leave(vi_key_t key, ino_t *inode,
			      vi_key_t *new_key);

/* Release virtual inode V_INODE, freeing the inode number.  Return
   the key.  */
vi_key_t vi_free(inode_t v_inode);

#endif
