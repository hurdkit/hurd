/* Check that writing to a file does not get far ahead of the disk
   Copyright (C) 2026 Free Software Foundation, Inc.

   This file is part of the GNU Hurd.

   The GNU Hurd is free software; you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 2, or (at your option)
   any later version.

   The GNU Hurd is distributed in the hope that it will be useful, but
   WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
   GNU General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with the GNU Hurd; see the file COPYING.  If not, see
   <http://www.gnu.org/licenses/>.  */

/* A program writes to a file at the speed of memory.  The file system has
   to hold it back before much of the memory is full of data which is not
   on the disk yet.

   writebehind FILE writes a quarter as much as the machine has memory and
   then calls fsync.  If the writer was held back, about half of the data
   is on the disk by then.  If not, nearly all the time goes into fsync.
   This needs a disk which is much slower than memory, in QEMU for example
   throttling.bps-write=10000000, a file system which does not sync by
   itself (ext2fs --no-sync), and a machine with 256 MiB or more.

   writebehind FILE check reads the file and compares its contents.  Mount
   the file system again first, so that they come from the disk.  */

#include <errno.h>
#include <error.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define SMALL	4096
#define LARGE	65536

static uint64_t buf[LARGE / sizeof (uint64_t)];

static double
now (void)
{
  struct timespec ts;

  clock_gettime (CLOCK_MONOTONIC, &ts);
  return ts.tv_sec + ts.tv_nsec / 1e9;
}

/* The word which belongs at OFFSET of the file.  It is never zero.  */
static uint64_t
word (off_t offset)
{
  return offset + 1;
}

static void
check (const char *name)
{
  int fd = open (name, O_RDONLY);
  off_t offset = 0;
  ssize_t n;

  if (fd < 0)
    error (1, errno, "%s", name);
  while ((n = read (fd, buf, sizeof buf)) > 0)
    {
      for (size_t i = 0; i < n / sizeof *buf; i++)
	if (buf[i] != word (offset + i * sizeof *buf))
	  error (1, 0, "%s: wrong contents at %lld", name,
		 (long long) (offset + i * sizeof *buf));
      offset += n;
    }
  if (n < 0)
    error (1, errno, "%s", name);
  close (fd);
  printf ("%lld MiB read, all of it right\n", (long long) offset >> 20);
}

int
main (int argc, char **argv)
{
  if (argc == 3 && !strcmp (argv[2], "check"))
    {
      check (argv[1]);
      return 0;
    }
  if (argc != 2)
    error (2, 0, "Usage: %s FILE [check]", argv[0]);

  off_t size = (off_t) sysconf (_SC_PHYS_PAGES) * sysconf (_SC_PAGESIZE) / 4;
  size -= size % (2 * LARGE);

  int fd = open (argv[1], O_WRONLY | O_CREAT | O_TRUNC, 0644);
  if (fd < 0)
    error (1, errno, "%s", argv[1]);

  double start = now ();
  for (off_t offset = 0; offset < size; )
    {
      /* 64 KiB in one write and 64 KiB in sixteen, by turns.  */
      size_t len = offset / LARGE % 2 ? SMALL : LARGE;

      for (size_t i = 0; i < len / sizeof *buf; i++)
	buf[i] = word (offset + i * sizeof *buf);
      ssize_t n = write (fd, buf, len);
      if (n != (ssize_t) len)
	error (1, n < 0 ? errno : 0, "%s: write at %lld", argv[1],
	       (long long) offset);
      offset += len;
    }
  double written = now ();
  if (fsync (fd) < 0)
    error (1, errno, "%s: fsync", argv[1]);
  double synced = now ();
  close (fd);

  printf ("%lld MiB: writing took %.1f s, fsync %.1f s\n",
	  (long long) size >> 20, written - start, synced - written);
  if (synced - written > 3 * (written - start))
    error (1, 0, "hardly any of it was on the disk when the writing ended");
  return 0;
}
