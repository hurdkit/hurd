/* Check that fsync returns the error of a write which nobody waited for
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
   along with the GNU Hurd.  If not, see <http://www.gnu.org/licenses/>.  */

/* A file's pages are often written back without anybody waiting for it: by
   the filesystem's periodic sync, or by the kernel when memory is short.
   If that fails, the next fsync has to say so, although it finds nothing
   left to write itself.

   The filesystem must be one whose disk cannot take the data.  A sparse
   image on a filesystem which is too small will do:

     dd if=/dev/zero of=small bs=1M count=8 && mke2fs -F -o hurd small
     settrans -a -c /small /hurd/ext2fs `pwd`/small
     truncate -s 64M /small/image && mke2fs -F -o hurd /small/image
     settrans -a -c /mnt /hurd/ext2fs /small/image
     lostwrite /mnt/file 32

   With "good" as a third argument the disk is large enough, and no fsync
   may fail.

   Usage: lostwrite FILE MIB [good]  */

#include <errno.h>
#include <error.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <hurd.h>
#include <hurd/fd.h>
#include <hurd/fs.h>

#define SIZE (1024 * 1024)

/* How long the writes may take which nobody waits for.  */
#define SECONDS 20

int
main (int argc, char **argv)
{
  if (argc < 3 || argc > 4 || (argc == 4 && strcmp (argv[3], "good")))
    error (2, 0, "Usage: %s FILE MIB [good]", argv[0]);

  int mib = atoi (argv[2]), good = argc == 4;
  char *buf = malloc (SIZE);
  int fd = open (argv[1], O_WRONLY | O_CREAT | O_TRUNC, 0644);

  if (!buf || fd < 0)
    error (2, errno, "%s", argv[1]);

  memset (buf, 0x5a, SIZE);
  for (int i = 0; i < mib; i++)
    if (write (fd, buf, SIZE) != SIZE)
      error (2, errno, "%s: write", argv[1]);

  /* Start writing the pages back, without waiting for it.  */
  error_t err = HURD_DPORT_USE (fd, file_sync (port, 0, 0));
  if (err)
    error (2, err, "%s: file_sync", argv[1]);
  sleep (SECONDS);

  err = fsync (fd) ? errno : 0;
  printf ("first fsync: %s\n", err ? strerror (err) : "no error");
  if (good ? err != 0 : err != EIO && err != ENOSPC)
    error (1, 0, "FAIL: %s", good ? "an error without a reason"
	   : "the data is not on the disk, and fsync does not say it");

  /* It is said once.  */
  err = fsync (fd) ? errno : 0;
  printf ("second fsync: %s\n", err ? strerror (err) : "no error");
  if (err)
    error (1, 0, "FAIL: the same error a second time");

  puts ("PASS");
  return 0;
}
