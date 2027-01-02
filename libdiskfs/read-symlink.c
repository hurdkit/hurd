/* Read the target of a symlink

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
   along with this program.  If not, see <https://www.gnu.org/licenses/>.  */

#include <string.h>

#include "priv.h"

error_t
_diskfs_read_symlink (struct node *np, char *target, struct protid *cred)
{
  size_t len = np->dn_stat.st_size;
  mach_msg_type_number_t amt = len;
  error_t err = EINVAL;

  if (diskfs_read_symlink_hook)
    err = (*diskfs_read_symlink_hook) (np, target);
  if (!diskfs_read_symlink_hook || err == EINVAL)
    err = diskfs_node_rdwr (np, target, 0, len, 0, cred, &amt);

  /* A disk can hold anything.  Nobody can make such a link, and an empty
     or cut off target would lead somewhere else than the link did.  */
  if (!err && (amt != len || memchr (target, '\0', len)))
    err = EIO;
  return err;
}
