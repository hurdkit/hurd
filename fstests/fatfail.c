/* fatfail.c - a FAT file system whose disk fails answers and goes on.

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
   Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA 02111-1307
   USA.  */

/* Usage: fatfail prep DIR OUTER
          fatfail DIR OUTER

   DIR is the root of a small FAT file system mounted for writing whose
   store is the file OUTER.  The image is mounted twice; the caller
   mounts it again between the two runs.

   fatfail prep DIR OUTER makes the image: a file a which takes every
   cluster of the first page of the FAT (its first cluster, the clusters
   4 to NEXT_PAGE_CLUSTER - 1 and the first cluster of the second page:
   a cluster whose FAT entry is in the second page), and a small file b.

   After the image is mounted again, fatfail DIR OUTER makes a file g,
   cuts OUTER short with ftruncate, so that the second page of the FAT
   lies behind the end of its store, and does two things:

     - it writes to g, which has to take a cluster: no cluster of the
       first page of the FAT is free, so the server looks for one in the
       second page.  The call must fail with EIO.
     - it truncates b, which frees its cluster, in the first page of the
       FAT.  It must work.

   A page of the FAT which cannot be read makes the signal handler jump
   out of the function which touched it.  The call which needed the page
   must answer with the error and leave no lock of the server held: the
   truncation of b must not wait for ever for the lock of the FAT, which
   the write to g would otherwise have left taken.

   The store of an image file is not asked again for its size, so the
   pages which were read before the cut stay in memory; the pages behind
   the end of the store fail.

   Every step has a time limit of its own; no answer in LIMIT seconds is
   a failure.

   Exit status 0 if all is as it must, 1 if not, 2 when the arguments or
   the file system do not have what the test needs.  */

#define _FILE_OFFSET_BITS 64

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#define LIMIT 20		/* seconds one step may take */
#define FAT_PAGE 4096		/* the page size of the server's FAT map */

static const char *dir;
static const char *outer;
static char path_a[1024];
static char path_b[1024];
static char path_g[1024];

static unsigned short
rd16 (const unsigned char *p)
{
  return p[0] | (p[1] << 8);
}

static unsigned long
rd32 (const unsigned char *p)
{
  return p[0] | (p[1] << 8) | ((unsigned long) p[2] << 16)
    | ((unsigned long) p[3] << 24);
}

/* What the test learned from the boot sector of the image: the first
   cluster whose FAT entry is in the second page of the FAT, the size of
   a cluster, and where the store is cut.  */
static unsigned long next_page_cluster;
static unsigned long cluster_size;
static off_t cut_bytes;

/* Read the boot sector of OUTER, and find there what the test needs.
   Returns 0, or 1 with a message.  */
static int
read_geometry (void)
{
  unsigned char boot[512];
  int fd = open (outer, O_RDONLY);
  unsigned long bps, spc, reserved, nfats, rootents, total, rootsecs, spf;
  unsigned long first_fat_sector;
  unsigned long clusters;
  unsigned long per_page;

  if (fd < 0)
    {
      printf ("fatfail: open %s: %s\n", outer, strerror (errno));
      return 1;
    }
  if (read (fd, boot, sizeof boot) != (ssize_t) sizeof boot)
    {
      printf ("fatfail: %s: no boot sector\n", outer);
      close (fd);
      return 1;
    }
  close (fd);

  bps = rd16 (boot + 11);
  spc = boot[13];
  cluster_size = bps * spc;
  reserved = rd16 (boot + 14);
  nfats = boot[16];
  rootents = rd16 (boot + 17);
  total = rd16 (boot + 19);
  if (total == 0)
    total = rd32 (boot + 32);
  spf = rd16 (boot + 22);
  first_fat_sector = reserved;
  if (spf == 0)
    /* FAT32.  */
    {
      spf = rd32 (boot + 36);
      per_page = FAT_PAGE / 4;
      if (rd16 (boot + 40) & (1 << 7))
	first_fat_sector += (rd16 (boot + 40) & 0x0f) * spf;
    }
  else
    {
      rootsecs = (rootents * 32 + bps - 1) / bps;
      clusters = (total - (reserved + nfats * spf + rootsecs)) / spc;
      per_page = clusters < 4084 ? FAT_PAGE * 2 / 3 : FAT_PAGE / 2;
    }

  if (cluster_size != 512 && cluster_size != 1024
      && cluster_size != 2048 && cluster_size != 4096)
    {
      printf ("fatfail: %s: cluster size %lu is not what the test knows\n",
	      outer, cluster_size);
      return 1;
    }
  if (cluster_size > FAT_PAGE)
    {
      printf ("fatfail: %s: clusters of %lu bytes are not what the test"
	      " knows\n", outer, cluster_size);
      return 1;
    }

  /* The entries of the clusters 0 to PER_PAGE - 1 are in the first page
     of the FAT; cluster PER_PAGE is the first whose entry is in the
     second.  The files a and b take the clusters 2 and 3, so PER_PAGE
     must be above both.  */
  next_page_cluster = per_page;
  if (next_page_cluster < 4)
    {
      printf ("fatfail: %s: only %lu clusters fit in a page of the FAT\n",
	      outer, next_page_cluster);
      return 1;
    }
  cut_bytes = first_fat_sector * bps + FAT_PAGE;
  return 0;
}

/* The clusters the first file has when prep is done: its last cluster is
   NEXT_PAGE_CLUSTER, the first whose entry is in the second page of the
   FAT.  The files a and b take the clusters 2 and 3; the growth of a
   starts at 4.  */
static unsigned long
a_clusters (void)
{
  return next_page_cluster - 2;
}

/* Create PATH in DIR with 10 bytes in it.  Returns its fd, or -1 after
   a message.  */
static int
make_file (const char *path)
{
  int fd = open (path, O_RDWR | O_CREAT | O_EXCL, 0644);

  if (fd < 0)
    {
      printf ("fatfail: create %s: %s\n", path, strerror (errno));
      return -1;
    }
  if (write (fd, "0123456789", 10) != 10)
    {
      printf ("fatfail: write %s: %s\n", path, strerror (errno));
      close (fd);
      return -1;
    }
  return fd;
}

/* Make the image (see above).  Returns 0, or 1 with a message.  */
static int
prep (void)
{
  int fd;
  off_t want;

  if (read_geometry ())
    return 1;

  fd = make_file (path_a);
  if (fd < 0)
    return 1;
  close (fd);
  fd = make_file (path_b);
  if (fd < 0)
    return 1;
  close (fd);

  /* a takes the clusters of the first page of the FAT and the first of
     the second.  */
  want = (off_t) a_clusters () * cluster_size;
  fd = open (path_a, O_RDWR);
  if (fd < 0)
    {
      printf ("fatfail: open %s: %s\n", path_a, strerror (errno));
      return 1;
    }
  if (ftruncate (fd, want) != 0)
    {
      printf ("fatfail: grow %s to %lu clusters: %s\n", path_a,
	      a_clusters (), strerror (errno));
      close (fd);
      return 1;
    }
  close (fd);

  printf ("fatfail: prep ok: a has %lu clusters\n", a_clusters ());
  return 0;
}

/* The time limit of one step.  */
static volatile sig_atomic_t timed_out;

static void
alarm_handler (int signo)
{
  (void) signo;
  timed_out = 1;
}

static void
arm_alarm (void)
{
  struct sigaction sa;

  memset (&sa, 0, sizeof sa);
  sa.sa_handler = alarm_handler;
  sigemptyset (&sa.sa_mask);
  sigaction (SIGALRM, &sa, 0);
  timed_out = 0;
  alarm (LIMIT);
}

/* Write one byte to the new file, which makes the file system look for a
   free cluster in the second page of the FAT.  */
static int
step_write_g (int fd)
{
  char one = 'g';

  if (pwrite (fd, &one, 1, 0) == 1)
    {
      printf ("fatfail: write to the new file: it worked, EIO wanted\n");
      return 1;
    }
  if (timed_out)
    {
      printf ("fatfail: write to the new file: no answer in %d seconds\n",
	      LIMIT);
      return 1;
    }
  if (errno != EIO)
    {
      printf ("fatfail: write to the new file: %s, EIO wanted\n",
	      strerror (errno));
      return 1;
    }
  return 0;
}

/* Truncate the small file, which frees its cluster, in the first page of
   the FAT.  */
static int
step_truncate_b (int fd)
{
  if (ftruncate (fd, 0) != 0)
    {
      if (timed_out)
	printf ("fatfail: truncate the second file: no answer in %d seconds\n",
		LIMIT);
      else
	printf ("fatfail: truncate the second file: %s\n", strerror (errno));
      return 1;
    }
  return 0;
}

int
main (int argc, char *argv[])
{
  int fd;
  int b_fd, g_fd;
  int r = 0;

  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc == 4 && strcmp (argv[1], "prep") == 0)
    {
      dir = argv[2];
      outer = argv[3];
      snprintf (path_a, sizeof path_a, "%s/a", dir);
      snprintf (path_b, sizeof path_b, "%s/b", dir);
      snprintf (path_g, sizeof path_g, "%s/g", dir);
      return prep ();
    }
  if (argc != 3)
    {
      fprintf (stderr, "usage: fatfail [prep] DIR OUTER\n");
      return 2;
    }
  dir = argv[1];
  outer = argv[2];
  snprintf (path_a, sizeof path_a, "%s/a", dir);
  snprintf (path_b, sizeof path_b, "%s/b", dir);
  snprintf (path_g, sizeof path_g, "%s/g", dir);

  if (read_geometry ())
    return 2;

  b_fd = open (path_b, O_RDWR);
  if (b_fd < 0)
    {
      printf ("fatfail: open %s: %s\n", path_b, strerror (errno));
      return 2;
    }
  g_fd = open (path_g, O_RDWR | O_CREAT | O_EXCL, 0644);
  if (g_fd < 0)
    {
      printf ("fatfail: create %s: %s\n", path_g, strerror (errno));
      return 2;
    }

  /* Cut the store short: the first page of the FAT stays, the second is
     behind its end.  */
  fd = open (outer, O_RDWR);
  if (fd < 0)
    {
      printf ("fatfail: open %s: %s\n", outer, strerror (errno));
      return 2;
    }
  if (ftruncate (fd, cut_bytes) != 0)
    {
      printf ("fatfail: cut %s to %lld: %s\n", outer, (long long) cut_bytes,
	      strerror (errno));
      return 2;
    }
  close (fd);

  arm_alarm ();
  r |= step_write_g (g_fd);
  alarm (0);
  if (!r)
    printf ("fatfail: write to the new file: ok (EIO)\n");

  arm_alarm ();
  r |= step_truncate_b (b_fd);
  alarm (0);
  if (!r)
    printf ("fatfail: truncate the second file: ok\n");

  if (r)
    {
      printf ("fatfail: failed\n");
      return 1;
    }
  printf ("fatfail: ok\n");
  return 0;
}
