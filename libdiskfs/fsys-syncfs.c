/* 
   Copyright (C) 1994, 1995, 1996 Free Software Foundation, Inc.
   Written by Michael I. Bushnell.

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
   along with this program; if not, write to the Free Software
   Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA. */

#include "priv.h"
#include "fsys_S.h"
#include <hurd/fsys.h>

struct args
{
  int wait;
  error_t err;
};

static error_t
helper (void *cookie, const char *name, mach_port_t control)
{
  struct args *args = cookie;
  (void) name;
  {
    error_t err = fsys_syncfs (control, args->wait, 1);

    if (err && !args->err)
      args->err = err;
  }
  return 0;
}

/* Implement fsys_syncfs as described in <hurd/fsys.defs>. */
kern_return_t
diskfs_S_fsys_syncfs (struct diskfs_control *pi,
		      mach_port_t reply,
		      mach_msg_type_name_t replytype,
		      int wait,
		      int children)
{
  struct args args = { wait, 0 };
  error_t err = 0;

  if (!pi)
    return EOPNOTSUPP;

  pthread_rwlock_rdlock (&diskfs_fsys_lock);

  if (children)
    err = fshelp_map_active_translators (helper, &args);

  if (err)
    goto out;

  if (diskfs_synchronous)
    wait = 1;
  
  err = args.err;
  if (! diskfs_readonly)
    {
      /* As in file_syncfs: our own sync and superblock always run,
	 even when a child translator failed, so a child returning
	 EOPNOTSUPP does not leave our free counts stale on disk.
	 clean=0 clears VALID_FS, the safe state on failure. */
      _diskfs_write_behind_begin_sync ();
      error_t serr = diskfs_sync_everything (wait);

      if (serr && !err)
	err = serr;

      error_t herr = diskfs_set_hypermetadata (wait, 0);
      if (herr && !err)
	err = herr;
    }

 out:
  pthread_rwlock_unlock (&diskfs_fsys_lock);
  return err;
}
