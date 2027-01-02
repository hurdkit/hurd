/* fatgrow.c - make files of a FAT file system longer and shorter.

   Copyright (C) 2027 Free Software Foundation, Inc.

   This program is free software; you can redistribute it and/or
   modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation; either version 2, or (at
   your option) any later version.

   This program is distributed in the hope that it will be useful, but
   WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with this program; if not, write to the Free Software
   Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111, USA.  */

/* Usage: fatgrow DIR [after]

   DIR is a directory of a small mounted FAT file system with nothing on it
   that is needed.  The test fills the disk and empties it again, cuts files
   and lets them grow, leaves gaps in them, and lets several files grow at
   the same time.  A file must read as zeros where nothing was written, and
   not as what another file had there.  With `after' it looks again at the
   files which a first run has left; the file system was mounted once more
   in between.  Exit status 0 when all is as expected.  */

#define _GNU_SOURCE 1
#define _FILE_OFFSET_BITS 64

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/wait.h>
#include <unistd.h>

static const char *dir;
static off_t cluster;
static off_t page;
static int failures;

static void
fail (const char *format, ...)
{
  va_list ap;
  char line[400];

  va_start (ap, format);
  vsnprintf (line, sizeof line, format, ap);
  va_end (ap);
  failures++;
  printf ("fatgrow: %s\n", line);
  fflush (stdout);
}

/* The server has not answered for a minute.  */
static void
no_answer (int signal)
{
  static const char text[] = "fatgrow: the file system does not answer\n";

  (void) signal;
  if (write (1, text, sizeof text - 1) < 0)
    _exit (4);
  _exit (3);
}

/* The byte at offset I of a file with pattern SEED; it is never zero.  */
static unsigned char
pattern (int seed, off_t i)
{
  return 1 + (seed * 31 + i * 7 + i / 251) % 255;
}

static const char *
name (const char *file)
{
  static char buf[1024];

  snprintf (buf, sizeof buf, "%s/%s", dir, file);
  return buf;
}

static int
open_file (const char *file, int flags)
{
  int fd = open (name (file), flags, 0666);

  if (fd < 0)
    fail ("open %s: %s", file, strerror (errno));
  return fd;
}

/* Write the bytes from START to END of pattern SEED to FD.  Return 0 or
   the error.  */
static int
put (int fd, off_t start, off_t end, int seed)
{
  static unsigned char buf[65536];

  while (start < end)
    {
      size_t n = end - start < sizeof buf ? end - start : sizeof buf;
      ssize_t w;
      size_t i;

      for (i = 0; i < n; i++)
	buf[i] = pattern (seed, start + i);
      w = pwrite (fd, buf, n, start);
      if (w < 0)
	return errno;
      if (w == 0)
	return ENOSPC;
      start += w;
    }
  return 0;
}

/* Check that the bytes from START to END of FD have pattern SEED, or are
   zeros when SEED is 0.  */
static void
look (int fd, const char *what, off_t start, off_t end, int seed)
{
  static unsigned char buf[65536];

  while (start < end)
    {
      size_t n = end - start < sizeof buf ? end - start : sizeof buf;
      ssize_t r = pread (fd, buf, n, start);
      ssize_t i;

      if (r <= 0)
	{
	  fail ("%s: read at %lld: %s", what, (long long) start,
		r < 0 ? strerror (errno) : "end of file");
	  return;
	}
      for (i = 0; i < r; i++)
	{
	  unsigned char want = seed ? pattern (seed, start + i) : 0;

	  if (buf[i] != want)
	    {
	      fail ("%s: byte %lld is %#x instead of %#x", what,
		    (long long) start + i, buf[i], want);
	      return;
	    }
	}
      start += r;
    }
}

static void
cut (int fd, const char *what, off_t size)
{
  struct stat st;

  if (ftruncate (fd, size) < 0)
    fail ("%s: ftruncate to %lld: %s", what, (long long) size,
	  strerror (errno));
  else if (fstat (fd, &st) < 0)
    fail ("%s: fstat: %s", what, strerror (errno));
  else if (st.st_size != size)
    fail ("%s: the size is %lld after ftruncate to %lld", what,
	  (long long) st.st_size, (long long) size);
}

static void
write_all (int fd, const char *what, off_t start, off_t end, int seed)
{
  int err = put (fd, start, end, seed);

  if (err)
    fail ("%s: write from %lld to %lld: %s", what, (long long) start,
	  (long long) end, strerror (err));
}

static off_t
free_bytes (void)
{
  struct statvfs st;

  if (statvfs (dir, &st) < 0)
    {
      fail ("statvfs: %s", strerror (errno));
      return 0;
    }
  return (off_t) st.f_bfree * st.f_frsize;
}

/* The server gives the clusters of a removed file back when it has heard that
   nobody has the file open any more, and that can be a moment after close has
   returned.  Wait for WANT free bytes, and return how many there are then.  */
static off_t
wait_free_bytes (off_t want)
{
  off_t now;
  int i;

  for (i = 0; (now = free_bytes ()) != want && i < 100; i++)
    usleep (100000);
  return now;
}

/* A directory needs a cluster for itself.  When there is none, mkdir must
   fail and leave nothing behind.  */
static void
mkdir_when_full (void)
{
  signal (SIGALRM, no_answer);
  alarm (60);
  if (mkdir (name ("nodir"), 0777) == 0)
    fail ("fill: a directory could be made on a full disk");
  else if (errno != ENOSPC)
    fail ("fill: mkdir on a full disk: %s", strerror (errno));
  if (access (name ("nodir"), F_OK) == 0)
    fail ("fill: the directory which could not be made is there");
  alarm (0);
}

/* Fill the disk, look at the file, and remove it.  Afterwards every free
   cluster holds bytes of a file that is gone.  */
static void
fill (void)
{
  off_t before = free_bytes (), size = 0, chunk, after;
  int fd = open_file ("fill", O_RDWR | O_CREAT | O_TRUNC);
  int err = 0;

  if (fd < 0)
    return;
  for (chunk = 65536; chunk >= 512; chunk /= 2)
    {
      while ((err = put (fd, size, size + chunk, 1)) == 0)
	size += chunk;
      if (err != ENOSPC)
	fail ("fill: write at %lld: %s", (long long) size, strerror (err));
    }
  /* A write that fails may have written a part.  */
  if (ftruncate (fd, size) < 0)
    fail ("fill: ftruncate: %s", strerror (errno));
  if (free_bytes () != 0)
    fail ("fill: %lld bytes are free on a full disk",
	  (long long) free_bytes ());
  if (size < before)
    fail ("fill: only %lld of %lld bytes were to be had", (long long) size,
	  (long long) before);
  mkdir_when_full ();
  look (fd, "fill", 0, size, 1);
  if (fsync (fd) < 0)
    fail ("fill: fsync: %s", strerror (errno));
  look (fd, "fill after fsync", 0, size, 1);
  close (fd);
  if (unlink (name ("fill")) < 0)
    fail ("fill: unlink: %s", strerror (errno));
  after = wait_free_bytes (before);
  if (after != before)
    fail ("fill: %lld bytes free before, %lld after", (long long) before,
	  (long long) after);
  if (mkdir (name ("nodir"), 0777) < 0 || rmdir (name ("nodir")) < 0)
    fail ("fill: mkdir and rmdir afterwards: %s", strerror (errno));
}

/* The server keeps the numbers of a file's clusters in tables of 1024.  Cut
   a file with more than one table in several places and let it grow.  */
static void
tables (void)
{
  const off_t c = cluster, a = 1030 * c + 5, b = 1024 * c, d = 3 * c + 100;
  int fd;

  if (free_bytes () < 1300 * c)
    {
      printf ("fatgrow: the disk is too small for a file of 1100 clusters\n");
      return;
    }
  fd = open_file ("tables", O_RDWR | O_CREAT | O_TRUNC);
  if (fd < 0)
    return;

  write_all (fd, "tables", 0, 1100 * c, 2);
  cut (fd, "tables, second table", a);
  write_all (fd, "tables, second table", a, a + 100 * c, 3);
  look (fd, "tables, second table, old part", 0, a, 2);
  look (fd, "tables, second table, new part", a, a + 100 * c, 3);

  cut (fd, "tables, end of the first", b);
  write_all (fd, "tables, end of the first", b, b + 30 * c, 4);
  look (fd, "tables, end of the first, old part", 0, b, 2);
  look (fd, "tables, end of the first, new part", b, b + 30 * c, 4);

  cut (fd, "tables, first table", d);
  write_all (fd, "tables, first table", d + 50, d + 2 * c, 5);
  look (fd, "tables, first table, old part", 0, d, 2);
  look (fd, "tables, first table, gap", d, d + 50, 0);
  look (fd, "tables, first table, new part", d + 50, d + 2 * c, 5);
  close (fd);
}

static void
look_tables (void)
{
  const off_t c = cluster, d = 3 * c + 100;
  int fd = open (name ("tables"), O_RDONLY);

  if (fd < 0)
    return;
  look (fd, "tables, old part", 0, d, 2);
  look (fd, "tables, gap", d, d + 50, 0);
  look (fd, "tables, new part", d + 50, d + 2 * c, 5);
  close (fd);
}

/* What a file had behind the place where it was cut must not come back, and
   neither must what was on the disk where it grows.  */
static void
gaps (void)
{
  int fd = open_file ("again", O_RDWR | O_CREAT | O_TRUNC);

  if (fd >= 0)
    {
      write_all (fd, "again", 0, 5 * page, 6);
      if (fsync (fd) < 0)
	fail ("again: fsync: %s", strerror (errno));
      cut (fd, "again", 100);
      write_all (fd, "again", 4 * page + 10, 4 * page + 11, 7);
      look (fd, "again, old part", 0, 100, 6);
      look (fd, "again, gap", 100, 4 * page + 10, 0);
      look (fd, "again, new part", 4 * page + 10, 4 * page + 11, 7);
      close (fd);
    }

  fd = open_file ("gap", O_RDWR | O_CREAT | O_TRUNC);
  if (fd >= 0)
    {
      write_all (fd, "gap", 100000, 100001, 8);
      look (fd, "gap", 0, 100000, 0);
      look (fd, "gap, the byte behind it", 100000, 100001, 8);
      /* A gap in the last cluster, where nothing has to be allocated.  */
      write_all (fd, "gap", 100031, 100033, 8);
      look (fd, "gap, second", 100001, 100031, 0);
      close (fd);
    }

  fd = open_file ("longer", O_RDWR | O_CREAT | O_TRUNC);
  if (fd >= 0)
    {
      write_all (fd, "longer", 0, 10, 9);
      cut (fd, "longer", 150000);
      look (fd, "longer, old part", 0, 10, 9);
      look (fd, "longer, new part", 10, 150000, 0);
      close (fd);
    }

  /* This one nobody reads before the file system goes away.  */
  fd = open_file ("unread", O_RDWR | O_CREAT | O_TRUNC);
  if (fd >= 0)
    {
      cut (fd, "unread", 60000);
      close (fd);
    }
}

static void
look_gaps (void)
{
  int fd = open_file ("again", O_RDONLY);

  if (fd >= 0)
    {
      look (fd, "again, old part", 0, 100, 6);
      look (fd, "again, gap", 100, 4 * page + 10, 0);
      look (fd, "again, new part", 4 * page + 10, 4 * page + 11, 7);
      close (fd);
    }
  fd = open_file ("gap", O_RDONLY);
  if (fd >= 0)
    {
      look (fd, "gap", 0, 100000, 0);
      look (fd, "gap, the byte behind it", 100000, 100001, 8);
      look (fd, "gap, second", 100001, 100031, 0);
      look (fd, "gap, the end", 100031, 100033, 8);
      close (fd);
    }
  fd = open_file ("longer", O_RDONLY);
  if (fd >= 0)
    {
      look (fd, "longer, old part", 0, 10, 9);
      look (fd, "longer, new part", 10, 150000, 0);
      close (fd);
    }
  fd = open_file ("unread", O_RDONLY);
  if (fd >= 0)
    {
      look (fd, "unread", 0, 60000, 0);
      close (fd);
    }
}

static void
check_blocks (int fd, const char *what, off_t want)
{
  struct stat st;

  if (fstat (fd, &st) < 0)
    fail ("%s: fstat: %s", what, strerror (errno));
  else if ((off_t) st.st_blocks * 512 != want)
    fail ("%s: %lld bytes of the disk are used, and not %lld", what,
	  (long long) st.st_blocks * 512, (long long) want);
}

static void
sizes (void)
{
  int fd = open_file ("sizes", O_RDWR | O_CREAT | O_TRUNC);

  if (fd < 0)
    return;
  check_blocks (fd, "an empty file", 0);
  write_all (fd, "sizes", 0, 1, 10);
  check_blocks (fd, "a file with one byte", cluster);
  write_all (fd, "sizes", 1, cluster + 1, 10);
  check_blocks (fd, "a file with a byte more than a cluster", 2 * cluster);
  cut (fd, "sizes", 1);
  check_blocks (fd, "a file cut to one byte", cluster);

  /* A directory entry has 32 bits for the size.  */
  if (ftruncate (fd, (off_t) 5 << 30) == 0)
    fail ("a file could be made 5 GB long");
  else if (errno != EFBIG)
    fail ("ftruncate to 5 GB: %s", strerror (errno));
  look (fd, "sizes", 0, 1, 10);
  cut (fd, "sizes", 0);
  check_blocks (fd, "a file cut to nothing", 0);
  close (fd);
}

/* Let several files grow cluster by cluster and be cut at the same time.
   Their clusters are neighbours in the FAT.  */
static void
together (void)
{
  enum { PROCESSES = 4, ROUNDS = 12 };
  off_t clusters = free_bytes () / cluster / (2 * PROCESSES);
  int i;

  if (clusters > 200)
    clusters = 200;
  fflush (stdout);
  for (i = 0; i < PROCESSES; i++)
    {
      pid_t pid = fork ();

      if (pid < 0)
	fail ("fork: %s", strerror (errno));
      else if (pid == 0)
	{
	  char file[13];
	  int fd, round;

	  failures = 0;
	  snprintf (file, sizeof file, "both%d", i);
	  fd = open_file (file, O_RDWR | O_CREAT | O_TRUNC);
	  for (round = 0; fd >= 0 && round < ROUNDS && !failures; round++)
	    {
	      int seed = 20 + i * ROUNDS + round;
	      off_t half = clusters / 2 * cluster, k;

	      cut (fd, file, 0);
	      for (k = 0; k < clusters && !failures; k++)
		write_all (fd, file, k * cluster, (k + 1) * cluster, seed);
	      look (fd, file, 0, clusters * cluster, seed);
	      cut (fd, file, half + 7);
	      for (k = clusters / 2 + 1; k < clusters && !failures; k++)
		write_all (fd, file, k * cluster, (k + 1) * cluster, seed);
	      look (fd, file, 0, half + 7, seed);
	      look (fd, file, half + 7, half + cluster, 0);
	      look (fd, file, half + cluster, clusters * cluster, seed);
	    }
	  fflush (stdout);
	  _exit (failures != 0);
	}
    }
  for (i = 0; i < PROCESSES; i++)
    {
      int status;

      if (wait (&status) < 0)
	fail ("wait: %s", strerror (errno));
      else if (status != 0)
	fail ("a process which wrote together with others ended with"
	      " status %#x", status);
    }
}

int
main (int argc, char **argv)
{
  struct statvfs st;
  int after = argc == 3 && strcmp (argv[2], "after") == 0;

  if (argc != 2 && !after)
    {
      fprintf (stderr, "usage: fatgrow DIR [after]\n");
      return 2;
    }
  dir = argv[1];
  page = getpagesize ();
  if (statvfs (dir, &st) < 0)
    {
      fprintf (stderr, "fatgrow: %s: %s\n", dir, strerror (errno));
      return 2;
    }
  cluster = st.f_frsize;
  if (free_bytes () > (off_t) 1 << 30)
    {
      fprintf (stderr, "fatgrow: %s has more than 1 GB free, and this test"
	       " fills the disk\n", dir);
      return 2;
    }
  printf ("fatgrow: %lld bytes in a cluster, %lld clusters free%s\n",
	  (long long) cluster, (long long) st.f_bfree, after ? " (after)" : "");

  if (!after)
    {
      fill ();
      tables ();
      gaps ();
      sizes ();
      together ();
    }
  else
    {
      look_tables ();
      look_gaps ();
    }

  if (failures)
    {
      printf ("fatgrow: %d failures in %s\n", failures, dir);
      return 1;
    }
  printf ("fatgrow: ok\n");
  return 0;
}
