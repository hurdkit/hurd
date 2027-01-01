/* A store of a regular file must not bypass the file system's page cache.

   Copyright (C) 2026 Free Software Foundation, Inc.

   This file is part of the GNU Hurd.

   The GNU Hurd is free software; you can redistribute it and/or modify it
   under the terms of the GNU General Public License as published by the
   Free Software Foundation; either version 2, or (at your option) any
   later version.

   The GNU Hurd is distributed in the hope that it will be useful, but
   WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   General Public License for more details.

   You should have received a copy of the GNU General Public License along
   with this program; if not, write to the Free Software Foundation, 675
   Mass Ave, Cambridge, MA 02139, USA.  */

/* rawstore DIRECTORY.  DIRECTORY must be on an ext2 file system.  A file is
   written, then opened as a store with STORE_NO_RAW.  What is written
   through the store must be seen by reading the file at once, and what is
   written through the file must be seen by the store at once.

   Exit status 1 on failure, 2 if the test could not begin.  */

#include <errno.h>
#include <error.h>
#include <fcntl.h>
#include <hurd.h>
#include <hurd/store.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define SIZE (64 * 1024)
#define PIECE 4096

int
main (int argc, char **argv)
{
  static char before[SIZE], after[SIZE], changed[PIECE], got[SIZE];
  struct store *store;
  error_t err;
  size_t amount, len;
  void *buf;
  int fd, i;

  if (argc != 2)
    error (2, 0, "usage: rawstore DIRECTORY");
  if (chdir (argv[1]) < 0)
    error (2, errno, "%s", argv[1]);

  for (i = 0; i < SIZE; i++)
    {
      before[i] = (char) (i * 31 + i / 512 + 7);
      after[i] = before[i] ^ 0x5a;
    }
  for (i = 0; i < PIECE; i++)
    changed[i] = (char) (i * 17 + 3);

  unlink ("rawstore");
  fd = open ("rawstore", O_RDWR | O_CREAT | O_EXCL, 0600);
  if (fd < 0)
    error (2, errno, "rawstore");
  if (write (fd, before, SIZE) != SIZE)
    error (2, errno, "write");

  err = store_open ("rawstore", STORE_NO_RAW, 0, &store);
  if (err)
    error (2, err, "store_open");
  if (store->class == &store_device_class)
    {
      printf ("the store is the raw device, not the file: WRONG\n");
      return 1;
    }

  amount = 0;
  err = store_write (store, 0, after, SIZE, &amount);
  if (err || amount != SIZE)
    error (2, err ?: EIO, "store_write");
  if (pread (fd, got, SIZE, 0) != SIZE || memcmp (got, after, SIZE) != 0)
    {
      printf ("the file does not read what was written through the store: WRONG\n");
      return 1;
    }

  if (pwrite (fd, changed, PIECE, PIECE) != PIECE)
    error (2, errno, "pwrite");
  buf = got;
  len = sizeof got;
  err = store_read (store, PIECE / store->block_size, PIECE, &buf, &len);
  if (err || len != PIECE || memcmp (buf, changed, PIECE) != 0)
    {
      printf ("the store does not read what was written through the file: WRONG\n");
      return 1;
    }

  store_free (store);
  close (fd);
  unlink ("rawstore");
  printf ("the store and the file agree: right\n");
  return 0;
}
