/* Copy the data of a client before it is read.

   Copyright (C) 2027 Free Software Foundation, Inc.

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

#ifndef _CLIENT_DATA_H
#define _CLIENT_DATA_H

#include <errno.h>
#include <stdlib.h>
#include <hurd/sigpreempt.h>
#include <idvec.h>

/* An argument of an RPC which did not fit into the message is the client's
   memory, mapped into the server.  Reading it can fail (it can be a mapping
   past the end of a file, say), and a server which reads it in place dies
   of the fault.  */

/* Return a copy of the N elements of SIZE bytes at DATA, for the caller to
   free; NULL if N is 0.  On failure store ENOMEM or EFAULT into *ERR and
   return NULL.  Nothing is done if *ERR is already set, so that several
   copies can be made and checked together.  */
static inline void *
copy_client_data (const void *data, size_t n, size_t size, error_t *err)
{
  void *copy;

  if (*err || n == 0)
    return NULL;

  copy = reallocarray (NULL, n, size);
  if (! copy)
    *err = ENOMEM;
  else if (hurd_safe_copyin (copy, data, n * size))
    {
      free (copy);
      copy = NULL;
      *err = EFAULT;
    }
  return copy;
}

/* Like idvec_set_ids, for ids which are the client's memory.  */
static inline error_t
idvec_set_client_ids (struct idvec *idvec, const uid_t *ids, unsigned num)
{
  error_t err = 0;
  uid_t *copy = copy_client_data (ids, num, sizeof *ids, &err);

  if (! err)
    err = idvec_set_ids (idvec, copy, num);
  free (copy);
  return err;
}

#endif /* _CLIENT_DATA_H */
