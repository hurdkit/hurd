/* fatwrite.c - make, write, read back, rename and remove files and
   directories on a FAT file system.

   Copyright (C) 2026 Free Software Foundation, Inc.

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

/* Usage: fatwrite DIR [after]

   DIR is the root directory of a mounted FAT file system with nothing
   on it.  The test makes files with names of 1 to 8 + 3 letters and
   directories there, writes into them, reads them back, renames them
   (onto an existing name and into another directory too) and removes
   them, and checks what it sees with stat and readdir each time.  Root
   also tries it as an ordinary user.  With `after' it looks again at
   what a first run has left; the file system was mounted once more in
   between.  Exit status 0 when all that is as expected.

   To begin with what another system has written, make the directories
   D, D/E, E and RDIR there before, and the file D/F with 400 bytes, of
   which byte I, counted from 0, is (6 + 7 * I) % 256.  */

#define _GNU_SOURCE 1

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/statfs.h>
#include <time.h>
#include <mach.h>
#include <hurd.h>
#include <hurd/fs.h>

static const char *dir;
static int failures;

static void
bad (const char *what, const char *name, int err)
{
  failures++;
  printf ("fatwrite: %s %s: %s\n", what, name, strerror (err));
  fflush (stdout);
}

static void
bad2 (const char *what, const char *name, const char *why)
{
  failures++;
  printf ("fatwrite: %s %s: %s\n", what, name, why);
  fflush (stdout);
}

static unsigned char
pattern (int seed, size_t i)
{
  return (unsigned char) ((seed * 31 + i * 7 + 1) & 0xff);
}

static char *
full (char *buf, size_t size, const char *name)
{
  if (*name == '\0')
    snprintf (buf, size, "%s", dir);
  else
    snprintf (buf, size, "%s/%s", dir, name);
  return buf;
}

/* Create NAME with LEN bytes of pattern SEED.  Return 0 or errno.  */
static int
create_file (const char *name, size_t len, int seed)
{
  char buf[1024];
  unsigned char data[4096];
  size_t done = 0;
  int fd, err;

  fd = open (full (buf, sizeof buf, name),
	     O_CREAT | O_EXCL | O_WRONLY, 0666);
  if (fd < 0)
    return errno;

  while (done < len)
    {
      size_t n = len - done;
      if (n > sizeof data)
	n = sizeof data;
      for (size_t i = 0; i < n; i++)
	data[i] = pattern (seed, done + i);
      err = write (fd, data, n);
      if (err < 0)
	{
	  err = errno;
	  close (fd);
	  return err;
	}
      if (err == 0)
	{
	  close (fd);
	  return ENOSPC;
	}
      done += err;
    }

  if (close (fd) < 0)
    return errno;
  return 0;
}

/* Check that NAME is a regular file of LEN bytes of pattern SEED.  */
static void
check_file (const char *name, size_t len, int seed)
{
  char buf[1024], data[4096];
  struct stat st;
  size_t done = 0;
  int fd;

  if (stat (full (buf, sizeof buf, name), &st) < 0)
    {
      bad ("stat of", name, errno);
      return;
    }
  if (!S_ISREG (st.st_mode))
    {
      bad2 ("stat of", name, "is not a regular file");
      return;
    }
  if ((size_t) st.st_size != len)
    {
      failures++;
      printf ("fatwrite: stat of %s: size %lld, wanted %zu\n",
	      name, (long long) st.st_size, len);
      return;
    }

  fd = open (buf, O_RDONLY);
  if (fd < 0)
    {
      bad ("open of", name, errno);
      return;
    }
  while (done < len)
    {
      size_t n = len - done;
      ssize_t got;
      if (n > sizeof data)
	n = sizeof data;
      got = read (fd, data, n);
      if (got < 0)
	{
	  bad ("read of", name, errno);
	  close (fd);
	  return;
	}
      if (got == 0)
	{
	  bad2 ("read of", name, "ended before the file did");
	  close (fd);
	  return;
	}
      for (ssize_t i = 0; i < got; i++)
	if ((unsigned char) data[i] != pattern (seed, done + i))
	  {
	    bad2 ("read of", name, "returns other bytes than were written");
	    close (fd);
	    return;
	  }
      done += got;
    }
  close (fd);
}

/* Is NAME in the listing of the directory PATH?  */
static int
listed (const char *path, const char *name)
{
  DIR *d;
  struct dirent *e;
  int found = 0;

  d = opendir (path ? path : dir);
  if (!d)
    {
      bad ("opendir of", path ? path : dir, errno);
      return 0;
    }
  while ((e = readdir (d)) != 0)
    if (strcmp (e->d_name, name) == 0)
      found = 1;
  closedir (d);
  return found;
}

static void
check_listed (const char *path, const char *name, int should)
{
  if (listed (path, name) != should)
    {
      failures++;
      printf ("fatwrite: %s is %sin the listing of %s\n",
	      name, should ? "not " : "", path ? path : dir);
      fflush (stdout);
    }
}

static void
check_absent (const char *name)
{
  char buf[1024];
  struct stat st;

  if (stat (full (buf, sizeof buf, name), &st) == 0)
    bad2 ("stat of", name, "succeeds, it should not exist");
  else if (errno != ENOENT)
    bad ("stat of", name, errno);
}

static void
check_is_dir (const char *name)
{
  char buf[1024];
  struct stat st;

  if (stat (full (buf, sizeof buf, name), &st) < 0)
    bad ("stat of", name, errno);
  else if (!S_ISDIR (st.st_mode))
    bad2 ("stat of", name, "is not a directory");
}

static void
check_nlink (const char *name, unsigned long want)
{
  char buf[1024];
  struct stat st;

  if (stat (full (buf, sizeof buf, name), &st) < 0)
    bad ("stat of", name, errno);
  else if (st.st_nlink != want)
    {
      failures++;
      printf ("fatwrite: stat of %s: %lu links, wanted %lu\n",
	      name, (unsigned long) st.st_nlink, want);
    }
}

static int
free_blocks (long long *blocks)
{
  struct statfs st;

  if (statfs (dir, &st) < 0)
    {
      bad ("statfs of", dir, errno);
      return -1;
    }
  *blocks = st.f_bfree;
  return 0;
}

/* The server gives the blocks of a removed file back when it has heard that
   nobody has the file open any more, and that can be a moment after close has
   returned.  Wait until the number of free blocks is WANT, or, where WANT is
   negative, until it stays as it is.  */
static int
settled_free_blocks (long long *blocks, long long want)
{
  long long last = -1;
  int i;

  for (i = 0; i < 100; i++)
    {
      if (free_blocks (blocks) < 0)
	return -1;
      if (*blocks == (want < 0 ? last : want))
	return 0;
      last = *blocks;
      usleep (100000);
    }
  return 0;
}

static void
check_same_node (const char *a, const char *b)
{
  char bufa[1024], bufb[1024];
  struct stat sa, sb;

  if (stat (full (bufa, sizeof bufa, a), &sa) < 0
      || stat (full (bufb, sizeof bufb, b), &sb) < 0)
    bad ("stat of", a, errno);
  else if (sa.st_ino != sb.st_ino)
    bad2 ("names", a, "and the second name are different nodes");
}

/* The server has not answered for a minute.  */
static void
no_answer (int signal)
{
  static const char text[] = "fatwrite: the file system does not answer\n";

  (void) signal;
  if (write (1, text, sizeof text - 1) < 0)
    _exit (4);
  _exit (3);
}

/* What an ordinary user does in DIR, when he may write there.  */
static void
be_other_user (void)
{
  char buf[1024];
  int err, fd;

  if (access (dir, W_OK) < 0)
    {
      printf ("fatwrite: an ordinary user may not write to %s\n", dir);
      return;
    }

  err = create_file ("user.txt", 100, 95);
  if (err)
    bad ("an ordinary user's create of", "user.txt", err);
  else
    {
      check_file ("user.txt", 100, 95);
      fd = open (full (buf, sizeof buf, "user.txt"), O_RDWR);
      if (fd < 0)
	bad ("an ordinary user's second open of", "user.txt", errno);
      else
	close (fd);
    }

  if (mkdir (full (buf, sizeof buf, "userdir"), 0700) < 0)
    bad ("an ordinary user's mkdir of", "userdir", errno);
  else if ((err = create_file ("userdir/x", 10, 96)) != 0)
    bad ("an ordinary user's create of", "userdir/x", err);
  else if (unlink (full (buf, sizeof buf, "userdir/x")) < 0
	   || rmdir (full (buf, sizeof buf, "userdir")) < 0)
    bad ("an ordinary user's removal of", "userdir", errno);
}

/* An ordinary user makes files, which belong to the owner of the file
   system like all the others.  Whether he can or not, the next sync must
   not wait for something that was left locked.  */
static void
check_other_user (void)
{
  char buf[1024];
  struct stat st, top;
  int status, fd;
  pid_t pid;

  if (geteuid () != 0)
    return;

  signal (SIGALRM, no_answer);
  alarm (60);
  fflush (stdout);
  pid = fork ();
  if (pid == 0)
    {
      failures = 0;
      if (setgid (65534) < 0 || setuid (65534) < 0)
	bad ("setuid for", "an ordinary user", errno);
      else
	be_other_user ();
      fflush (stdout);
      _exit (failures != 0);
    }
  if (pid < 0 || waitpid (pid, &status, 0) < 0)
    bad ("fork for", "an ordinary user", errno);
  else if (status != 0)
    failures++;

  fd = open (dir, O_RDONLY);
  if (fd < 0 || syncfs (fd) < 0)
    bad ("syncfs of", dir, errno);
  if (fd >= 0)
    close (fd);

  if (stat (full (buf, sizeof buf, "user.txt"), &st) == 0)
    {
      if (stat (dir, &top) < 0)
	bad ("stat of", dir, errno);
      else if (st.st_uid != top.st_uid || st.st_gid != top.st_gid)
	bad2 ("owner of", "user.txt", "is not the owner of the file system");
      if (unlink (full (buf, sizeof buf, "user.txt")) < 0)
	bad ("unlink of", "user.txt", errno);
    }
  alarm (0);
}

int
main (int argc, char **argv)
{
  static const char *names[] =
    {
      "a", "ab", "abc", "abcd", "abcde", "abcdef", "abcdefg", "abcdefgh",
      "x.txt", "xy.c", "abcdefgh.abc", "abcdefgh.txt", "1234.567",
      "A.TXT", "one.two", "z9.q",
    };
  static const int lens[] = { 0, 1, 17, 511, 512, 513, 4096, 4097, 5000 };
  char buf[1024], buf2[1024];
  int i, nnames = sizeof names / sizeof names[0];
  int nrounds = sizeof lens / sizeof lens[0];

  if (argc != 2 && !(argc == 3 && !strcmp (argv[2], "after")))
    {
      fprintf (stderr, "usage: fatwrite DIR [after]\n");
      return 2;
    }
  dir = argv[1];

  if (argc == 3)
    {
      /* After a remount: what was made before is still here, what was
	 removed is gone, and lookups of other places do not change
	 that.  */
      char buf[1024];
      struct stat st;
      int k;

      check_file ("D/F", 400, 91);
      check_absent ("D/E");
      check_file ("newroot.txt", 200, 93);
      check_is_dir ("D");
      check_nlink ("D", 2);
      for (k = 0; k < 300; k++)
	{
	  if (stat (full (buf, sizeof buf, "D/F"), &st) < 0)
	    {
	      bad ("stat of", "D/F", errno);
	      break;
	    }
	  if (stat (full (buf, sizeof buf, "D"), &st) < 0)
	    {
	      bad ("stat of", "D", errno);
	      break;
	    }
	  if (stat (full (buf, sizeof buf, "newroot.txt"), &st) < 0)
	    {
	      bad ("stat of", "newroot.txt", errno);
	      break;
	    }
	}
      check_file ("D/F", 400, 91);
      check_file ("newroot.txt", 200, 93);
      if (failures)
	{
	  printf ("fatwrite: %d failures in %s (after)\n", failures, dir);
	  return 1;
	}
      printf ("fatwrite: ok (after)\n");
      return 0;
    }

  /* These may be there already, written by another system.  */
  if (access (full (buf, sizeof buf, "D"), F_OK) < 0)
    {
      if (mkdir (buf, 0777) < 0
	  || mkdir (full (buf, sizeof buf, "D/E"), 0777) < 0
	  || mkdir (full (buf, sizeof buf, "E"), 0777) < 0
	  || mkdir (full (buf, sizeof buf, "RDIR"), 0777) < 0)
	bad ("mkdir of", buf, errno);
      if ((i = create_file ("D/F", 400, 91)) != 0)
	bad ("create of", "D/F", i);
    }

  check_file ("D/F", 400, 91);
  check_is_dir ("D/E");
  check_is_dir ("E");
  check_is_dir ("RDIR");
  check_nlink ("D", 3);
  check_nlink ("D/E", 2);
  check_nlink ("E", 2);
  check_nlink ("RDIR", 2);
  check_nlink (".", 5);

  /* Remove a directory that is in the root, then make a new
     file in the root.  The root's link count has to have counted its
     directories before.  */
  if (rmdir (full (buf, sizeof buf, "RDIR")) < 0)
    bad ("rmdir of", "RDIR", errno);
  else
    {
      check_absent ("RDIR");
      check_listed (0, "RDIR", 0);
      if ((i = create_file ("newroot.txt", 200, 93)) != 0)
	bad ("create of", "newroot.txt", i);
      else
	{
	  check_file ("newroot.txt", 200, 93);
	  check_listed (0, "newroot.txt", 1);
	}
    }

  /* Remove a directory below another one: its parent keeps
     its other files and its right link count.  Read one after many
     other lookups.  (The check after a remount is the "after" run.)  */
  if (rmdir (full (buf, sizeof buf, "D/E")) < 0)
    bad ("rmdir of", "D/E", errno);
  else
    {
      struct stat st;

      check_absent ("D/E");
      check_nlink ("D", 2);
      check_nlink ("E", 2);
      check_file ("D/F", 400, 91);
      for (i = 0; i < 200; i++)
	{
	  if (stat (full (buf, sizeof buf, "D/F"), &st) < 0)
	    {
	      bad ("stat of", "D/F", errno);
	      break;
	    }
	  if (stat (full (buf, sizeof buf, "D"), &st) < 0)
	    {
	      bad ("stat of", "D", errno);
	      break;
	    }
	  if (stat (full (buf, sizeof buf, "E"), &st) < 0)
	    {
	      bad ("stat of", "E", errno);
	      break;
	    }
	}
      check_file ("D/F", 400, 91);
      check_nlink ("D", 2);
    }

  /* Make and remove three levels of directories.  */
  if (mkdir (full (buf, sizeof buf, "L1"), 0777) < 0
      || mkdir (full (buf, sizeof buf, "L1/L2"), 0777) < 0
      || mkdir (full (buf, sizeof buf, "L1/L2/L3"), 0777) < 0)
    bad ("mkdir of", "L1/L2/L3", errno);
  else
    {
      check_is_dir ("L1/L2/L3");
      check_nlink ("L1", 3);
      check_nlink ("L1/L2", 3);
      if (rmdir (full (buf, sizeof buf, "L1/L2/L3")) < 0
	  || rmdir (full (buf, sizeof buf, "L1/L2")) < 0
	  || rmdir (full (buf, sizeof buf, "L1")) < 0)
	bad ("rmdir of", "L1/L2/L3", errno);
      else
	{
	  check_absent ("L1");
	  check_absent ("L1/L2");
	  check_absent ("L1/L2/L3");
	}
    }

  /* Files with names from one letter up to 8 + 3, empty and of sizes
     around the cluster sizes, written and read back.  */
  for (i = 0; i < nnames; i++)
    {
      size_t len = lens[i % nrounds];
      int seed = i + 1;
      int err = create_file (names[i], len, seed);

      if (err)
	{
	  bad ("create of", names[i], err);
	  continue;
	}
      check_file (names[i], len, seed);
      check_listed (0, names[i], 1);
    }

  /* A name that is there already is refused.  */
  {
    int err = create_file ("abcd", 3, 99);
    if (err != EEXIST)
      {
	failures++;
	printf ("fatwrite: create of abcd again: %s, wanted EEXIST\n",
		err ? strerror (err) : "no error");
      }
  }

  /* A name that does not fit 8 + 3 is refused.  */
  {
    static const char *longnames[] =
      { "abcdefghi", "abcdefgh.abcd", "abcdefghij.k", "toolongname.txt" };
    int h;
    for (h = 0; h < (int) (sizeof longnames / sizeof longnames[0]); h++)
      {
	int err = create_file (longnames[h], 0, 1);
	if (err == 0)
	  {
	    failures++;
	    printf ("fatwrite: create of %s succeeded, it does not fit\n",
		    longnames[h]);
	    unlink (full (buf, sizeof buf, longnames[h]));
	  }
	else if (err != ENAMETOOLONG && err != EINVAL)
	  bad ("create of long name", longnames[h], err);
      }
  }

  /* Directories, "." and "..", and a file inside.  */
  if (mkdir (full (buf, sizeof buf, "sub"), 0777) < 0)
    bad ("mkdir of", "sub", errno);
  else
    {
      check_is_dir ("sub");
      check_listed (0, "sub", 1);
      check_listed (full (buf, sizeof buf, "sub"), ".", 1);
      check_listed (buf, "..", 1);
      check_same_node ("sub/..", "");

      if ((i = create_file ("sub/in.txt", 2000, 23)) != 0)
	bad ("create of", "sub/in.txt", i);
      else
	{
	  check_file ("sub/in.txt", 2000, 23);
	  check_listed (full (buf, sizeof buf, "sub"), "in.txt", 1);
	}
      check_same_node ("sub/../a", "a");

      if (mkdir (full (buf, sizeof buf, "sub/deep"), 0777) < 0)
	bad ("mkdir of", "sub/deep", errno);
      else if ((i = create_file ("sub/deep/z", 3, 8)) != 0)
	bad ("create of", "sub/deep/z", i);
      else
	check_file ("sub/deep/z", 3, 8);
    }

  /* Rename to a new name, over an existing file, and into another
     directory.  */
  if (rename (full (buf, sizeof buf, "a"), full (buf2, sizeof buf2, "b")) < 0)
    bad ("rename of", "a to b", errno);
  else
    {
      check_absent ("a");
      check_listed (0, "a", 0);
      check_listed (0, "b", 1);
      check_file ("b", 0, 1);
    }

  if ((i = create_file ("target.txt", 300, 7)) != 0)
    bad ("create of", "target.txt", i);
  else if (rename (full (buf, sizeof buf, "b"),
		   full (buf2, sizeof buf2, "target.txt")) < 0)
    bad ("rename of", "b over target.txt", errno);
  else
    {
      check_absent ("b");
      check_listed (0, "b", 0);
      check_listed (0, "target.txt", 1);
      check_file ("target.txt", 0, 1);
    }

  if (rename (full (buf, sizeof buf, "sub/in.txt"),
	      full (buf2, sizeof buf2, "in2.txt")) < 0)
    bad ("rename of", "sub/in.txt to in2.txt", errno);
  else
    {
      check_absent ("sub/in.txt");
      check_file ("in2.txt", 2000, 23);
    }

  if (rename (full (buf, sizeof buf, "in2.txt"),
	      full (buf2, sizeof buf2, "sub/in3.txt")) < 0)
    bad ("rename of", "in2.txt to sub/in3.txt", errno);
  else
    {
      check_absent ("in2.txt");
      check_file ("sub/in3.txt", 2000, 23);
    }

  /* Rename a directory into another one; ".." has to follow.  */
  if (mkdir (full (buf, sizeof buf, "d1"), 0777) < 0
      || create_file ("d1/x.txt", 100, 31) != 0)
    bad ("create of", "d1/x.txt", errno ? errno : ENOSPC);
  else if (mkdir (full (buf, sizeof buf, "d2"), 0777) < 0)
    bad ("mkdir of", "d2", errno);
  else if (rename (full (buf, sizeof buf, "d1"),
		   full (buf2, sizeof buf2, "d2/d1")) < 0)
    bad ("rename of", "d1 to d2/d1", errno);
  else
    {
      check_absent ("d1");
      check_file ("d2/d1/x.txt", 100, 31);
      check_same_node ("d2/d1/..", "d2");
      if (rename (full (buf, sizeof buf, "d2/d1"),
		  full (buf2, sizeof buf2, "d2/d3")) < 0)
	bad ("rename of", "d2/d1 to d2/d3", errno);
      else
	{
	  check_absent ("d2/d1");
	  check_file ("d2/d3/x.txt", 100, 31);
	  check_same_node ("d2/d3/..", "d2");
	}
    }

  /* Unlink and rmdir.  */
  if (unlink (full (buf, sizeof buf, "target.txt")) < 0)
    bad ("unlink of", "target.txt", errno);
  else
    {
      check_absent ("target.txt");
      check_listed (0, "target.txt", 0);
    }

  if (unlink (full (buf, sizeof buf, "d2/d3/x.txt")) < 0
      || rmdir (full (buf, sizeof buf, "d2/d3")) < 0)
    bad ("rmdir of", "d2/d3", errno);
  else
    {
      check_absent ("d2/d3");
      check_listed (full (buf, sizeof buf, "d2"), "d3", 0);
    }

  /* Truncate a file and write on.  */
  if ((i = create_file ("big.txt", 9000, 41)) != 0)
    bad ("create of", "big.txt", i);
  else
    {
      check_file ("big.txt", 9000, 41);
      if (truncate (full (buf, sizeof buf, "big.txt"), 4000) < 0)
	bad ("truncate of", "big.txt", errno);
      else
	check_file ("big.txt", 4000, 41);

      {
	int fd = open (buf, O_WRONLY);
	if (fd < 0)
	  bad ("open of", "big.txt", errno);
	else
	  {
	    unsigned char data[2000];
	    ssize_t n;
	    for (size_t k = 0; k < sizeof data; k++)
	      data[k] = pattern (42, k);
	    n = pwrite (fd, data, sizeof data, 4000);
	    close (fd);
	    if (n != (ssize_t) sizeof data)
	      bad ("write to", "big.txt", errno);
	    else
	      {
		struct stat st;
		if (stat (buf, &st) < 0)
		  bad ("stat of", "big.txt", errno);
		else if (st.st_size != 6000)
		  {
		    failures++;
		    printf ("fatwrite: stat of big.txt: size %lld, wanted"
			    " 6000 after the write\n",
			    (long long) st.st_size);
		  }
	      }
	  }
      }
    }

  /* Enough names to grow a directory past its first cluster.  */
  if (mkdir (full (buf, sizeof buf, "many"), 0777) < 0)
    bad ("mkdir of", "many", errno);
  else
    {
      int k;
      char name[13];
      char sub[1024];

      snprintf (sub, sizeof sub, "%s/many", dir);
      for (k = 0; k < 40; k++)
	{
	  char rel[32];

	  snprintf (name, sizeof name, "f%02d.t", k);
	  snprintf (rel, sizeof rel, "many/%s", name);
	  i = create_file (rel, 1 + k % 5, k + 1);
	  if (i != 0)
	    bad ("create of", rel, i);
	  else
	    check_file (rel, 1 + k % 5, k + 1);
	}
      for (k = 0; k < 40; k++)
	{
	  snprintf (name, sizeof name, "f%02d.t", k);
	  check_listed (sub, name, 1);
	}
    }

  /* A file that is removed while open: a new file takes its slot,
     and writing more into the open descriptor must leave the new file
     alone.  */
  {
    unsigned char more[200];
    size_t k;
    int fd, err;
    ssize_t nw;

    if ((err = create_file ("gone.txt", 500, 51)) != 0)
      bad ("create of", "gone.txt", err);
    else if ((fd = open (full (buf, sizeof buf, "gone.txt"), O_RDWR)) < 0)
      bad ("open of", "gone.txt", errno);
    else if (unlink (full (buf, sizeof buf, "gone.txt")) < 0)
      {
	bad ("unlink of", "gone.txt", errno);
	close (fd);
      }
    else if ((err = create_file ("new.txt", 300, 61)) != 0)
      {
	bad ("create of", "new.txt", err);
	close (fd);
      }
    else
      {
	for (k = 0; k < sizeof more; k++)
	  more[k] = pattern (52, k);
	nw = pwrite (fd, more, sizeof more, 500);
	close (fd);
	if (nw != (ssize_t) sizeof more)
	  bad2 ("write to removed", "gone.txt", "short write");
	else
	  {
	    check_file ("new.txt", 300, 61);
	    check_absent ("gone.txt");
	    check_listed (0, "new.txt", 1);
	  }
      }
  }

  /* Move a file into another directory and append to it: it and the
     files of both directories keep their bytes.  */
  {
    unsigned char more[300], got[1400];
    size_t k;
    int fd, err;
    ssize_t nw, nr;

    if (mkdir (full (buf, sizeof buf, "mv1"), 0777) < 0
	|| mkdir (full (buf, sizeof buf, "mv2"), 0777) < 0)
      bad ("mkdir of", "mv1/mv2", errno);
    else if ((err = create_file ("mv1/f", 1000, 71)) != 0)
      bad ("create of", "mv1/f", err);
    else if ((err = create_file ("mv2/other", 200, 72)) != 0)
      bad ("create of", "mv2/other", err);
    else if (rename (full (buf, sizeof buf, "mv1/f"),
		     full (buf2, sizeof buf2, "mv2/f")) < 0)
      bad ("rename of", "mv1/f to mv2/f", errno);
    else
      {
	check_absent ("mv1/f");
	check_file ("mv2/f", 1000, 71);
	check_file ("mv2/other", 200, 72);
	fd = open (full (buf, sizeof buf, "mv2/f"), O_WRONLY | O_APPEND);
	if (fd < 0)
	  bad ("open of", "mv2/f", errno);
	else
	  {
	    for (k = 0; k < sizeof more; k++)
	      more[k] = pattern (73, k);
	    nw = write (fd, more, sizeof more);
	    close (fd);
	    if (nw != (ssize_t) sizeof more)
	      bad2 ("append to", "mv2/f", "short write");
	    else
	      {
		fd = open (full (buf, sizeof buf, "mv2/f"), O_RDONLY);
		if (fd < 0)
		  bad ("open of", "mv2/f", errno);
		else
		  {
		    nr = read (fd, got, sizeof got);
		    close (fd);
		    if (nr != 1300)
		      bad2 ("read of", "mv2/f", "wanted 1300 bytes");
		    else
		      {
			for (k = 0; k < 1000; k++)
			  if (got[k] != pattern (71, k))
			    break;
			if (k < 1000)
			  bad2 ("read of", "mv2/f after append",
				"old bytes changed");
			else
			  {
			    for (k = 0; k < 300; k++)
			      if ((unsigned char) got[1000 + k]
				  != pattern (73, k))
				break;
			    if (k < 300)
			      bad2 ("read of", "mv2/f after append",
				    "appended bytes wrong");
			  }
		      }
		  }
	      }
	  }
	check_file ("mv2/other", 200, 72);
	check_listed (full (buf, sizeof buf, "mv2"), "f", 1);
	check_listed (full (buf, sizeof buf, "mv1"), "f", 0);
      }
  }

  /* Move a file over an existing one: the old file is gone (the check
     outside the file system sees to its clusters).  */
  {
    int err;

    if (mkdir (full (buf, sizeof buf, "mo1"), 0777) < 0
	|| mkdir (full (buf, sizeof buf, "mo2"), 0777) < 0)
      bad ("mkdir of", "mo1/mo2", errno);
    else if ((err = create_file ("mo1/src", 700, 81)) != 0)
      bad ("create of", "mo1/src", err);
    else if ((err = create_file ("mo2/dst", 400, 82)) != 0)
      bad ("create of", "mo2/dst", err);
    else if (rename (full (buf, sizeof buf, "mo1/src"),
		     full (buf2, sizeof buf2, "mo2/dst")) < 0)
      bad ("rename of", "mo1/src over mo2/dst", errno);
    else
      {
	check_absent ("mo1/src");
	check_file ("mo2/dst", 700, 81);
	check_listed (full (buf, sizeof buf, "mo2"), "dst", 1);
      }
  }

  /* One process makes and removes files in a directory while another
     one lists it and reads what is in it.  With a lock on the
     directory taken in write_node, a lookup (directory lock, then
     nodecache_lock) and diskfs_try_dropping_softrefs (nodecache_lock,
     then diskfs_node_update -> write_node -> directory lock) wait for
     one another, and the file system stands still.  */
  {
    const int seconds = 60;
    char churn[1024], path[1200];
    pid_t pid;
    int status;
    time_t end;
    unsigned long n;
    int failed = 0;

    if (mkdir (full (buf, sizeof buf, "churn"), 0777) < 0)
      bad ("mkdir of", "churn", errno);
    else
      {
	end = time (NULL) + seconds;
	pid = fork ();
	if (pid < 0)
	  bad2 ("churn", "fork", strerror (errno));
	else if (pid == 0)
	  {
	    /* Make a file, or remove it when it is still there.  */
	    for (n = 0; time (NULL) < end; n++)
	      {
		char nm[16];

		snprintf (nm, sizeof nm, "k%06lu", n % 64);
		snprintf (path, sizeof path, "%s/churn/%s", dir, nm);
		int fd = open (path, O_CREAT | O_EXCL | O_WRONLY, 0600);
		if (fd >= 0)
		  {
		    write (fd, nm, strlen (nm));
		    close (fd);
		  }
		else if (errno == EEXIST)
		  unlink (path);
	      }
	    _exit (0);
	  }
	else
	  {
	    while (time (NULL) < end)
	      {
		DIR *d = opendir (full (churn, sizeof churn, "churn"));
		struct dirent *e;

		if (! d)
		  {
		    bad ("opendir of", "churn", errno);
		    break;
		  }
		while ((e = readdir (d)) != NULL)
		  {
		    char got[64];
		    ssize_t gotn;
		    size_t len;
		    int fd;

		    if (! strcmp (e->d_name, ".") || !strcmp (e->d_name, ".."))
		      continue;
		    snprintf (path, sizeof path, "%s/churn/%s", dir,
			      e->d_name);
		    fd = open (path, O_RDONLY);
		    if (fd < 0)
		      {
			if (errno != ENOENT)
			  {
			    failed++;
			    printf ("fatwrite: open of %s: %s\n", e->d_name,
				    strerror (errno));
			  }
			continue;
		      }
		    gotn = read (fd, got, sizeof got);
		    close (fd);
		    len = strlen (e->d_name);
		    if (gotn < 0)
		      {
			failed++;
			printf ("fatwrite: read of %s: %s\n", e->d_name,
				strerror (errno));
		      }
		    else if (gotn > (ssize_t) len
			     || (gotn > 0 && memcmp (got, e->d_name, gotn)))
		      {
			failed++;
			printf ("fatwrite: read of %s gives other bytes\n",
				e->d_name);
		      }
		  }
		closedir (d);
		if (failed)
		  break;
	      }
	    if (waitpid (pid, &status, 0) != pid || ! WIFEXITED (status))
	      bad2 ("churn", "waitpid", "the maker did not end");
	    if (failed)
	      bad2 ("churn", "listing", "failed");
	  }
      }
  }

  /* Renames: in the same directory, into another directory, over an
     existing file and directories.  Removed files give all clusters
     back: the free blocks are the same before and after.  */
  {
    long long before = 0, after = 0;
    int have_before = settled_free_blocks (&before, -1) == 0;
    int err;

    /* D/X -> D/Y */
    if ((err = create_file ("D/X", 1000, 71)) != 0)
      bad ("create of", "D/X", err);
    else if (rename (full (buf, sizeof buf, "D/X"),
		     full (buf2, sizeof buf2, "D/Y")) < 0)
      bad ("rename of", "D/X to D/Y", errno);
    else
      {
	check_absent ("D/X");
	check_file ("D/Y", 1000, 71);
	check_listed (full (buf, sizeof buf, "D"), "Y", 1);
	if (unlink (full (buf2, sizeof buf2, "D/Y")) < 0)
	  bad ("unlink of", "D/Y", errno);
	else
	  check_absent ("D/Y");
      }

    /* D/X -> E/X */
    if ((err = create_file ("D/X", 700, 72)) != 0)
      bad ("create of", "D/X", err);
    else if (rename (full (buf, sizeof buf, "D/X"),
		     full (buf2, sizeof buf2, "E/X")) < 0)
      bad ("rename of", "D/X to E/X", errno);
    else
      {
	check_absent ("D/X");
	check_file ("E/X", 700, 72);
	check_listed (full (buf, sizeof buf, "E"), "X", 1);
	if (unlink (full (buf2, sizeof buf2, "E/X")) < 0)
	  bad ("unlink of", "E/X", errno);
	else
	  check_absent ("E/X");
      }

    /* R1 over an existing R2 */
    if ((err = create_file ("R1", 700, 72)) != 0)
      bad ("create of", "R1", err);
    else if ((err = create_file ("R2", 300, 73)) != 0)
      bad ("create of", "R2", err);
    else if (rename (full (buf, sizeof buf, "R1"),
		     full (buf2, sizeof buf2, "R2")) < 0)
      bad ("rename of", "R1 over R2", errno);
    else
      {
	check_absent ("R1");
	check_file ("R2", 700, 72);
	check_listed (0, "R2", 1);
	if (unlink (full (buf, sizeof buf, "R2")) < 0)
	  bad ("unlink of", "R2", errno);
	else
	  check_absent ("R2");
      }

    /* Directory N1 -> N2 in the same directory */
    if (mkdir (full (buf, sizeof buf, "N1"), 0777) < 0
	|| (err = create_file ("N1/Z", 400, 74)) != 0)
      bad ("mkdir/create of", "N1/Z", errno ? errno : err);
    else if (rename (full (buf, sizeof buf, "N1"),
		     full (buf2, sizeof buf2, "N2")) < 0)
      bad ("rename of", "N1 to N2", errno);
    else
      {
	check_absent ("N1");
	check_file ("N2/Z", 400, 74);
	check_listed (full (buf, sizeof buf, "N2"), "Z", 1);
	unlink (full (buf2, sizeof buf2, "N2/Z"));
	rmdir (full (buf2, sizeof buf2, "N2"));
	check_absent ("N2");
      }

    /* Directory N3 -> E/N4, into another directory */
    if (mkdir (full (buf, sizeof buf, "N3"), 0777) < 0
	|| (err = create_file ("N3/Z", 500, 75)) != 0)
      bad ("mkdir/create of", "N3/Z", errno ? errno : err);
    else if (rename (full (buf, sizeof buf, "N3"),
		     full (buf2, sizeof buf2, "E/N4")) < 0)
      bad ("rename of", "N3 to E/N4", errno);
    else
      {
	check_absent ("N3");
	check_file ("E/N4/Z", 500, 75);
	check_listed (full (buf, sizeof buf, "E"), "N4", 1);
	unlink (full (buf2, sizeof buf2, "E/N4/Z"));
	rmdir (full (buf2, sizeof buf2, "E/N4"));
	check_absent ("E/N4");
      }

    /* Directory N5 over an empty directory N6 */
    if (mkdir (full (buf, sizeof buf, "N5"), 0777) < 0
	|| (err = create_file ("N5/Z", 300, 76)) != 0
	|| mkdir (full (buf, sizeof buf, "N6"), 0777) < 0)
      bad ("mkdir/create of", "N5/Z or N6", errno ? errno : err);
    else if (rename (full (buf, sizeof buf, "N5"),
		     full (buf2, sizeof buf2, "N6")) < 0)
      bad ("rename of", "N5 over N6", errno);
    else
      {
	check_absent ("N5");
	check_file ("N6/Z", 300, 76);
	check_is_dir ("N6");
	unlink (full (buf, sizeof buf, "N6/Z"));
	rmdir (full (buf, sizeof buf, "N6"));
	check_absent ("N6");
      }

    if (have_before && settled_free_blocks (&after, before) == 0
	&& after != before)
      bad2 ("free blocks", "after the renames", "differ from the start");
  }

  /* Hard links: a file cannot be linked (EMLINK), a file from
     dir_mkfile can be linked in once.  */
  {
    int err;
    file_t dport;
    mach_port_t fport;
    kern_return_t kr;

    if ((err = create_file ("H1", 100, 94)) != 0)
      bad ("create of", "H1", err);
    else if (link (full (buf, sizeof buf, "H1"),
		   full (buf2, sizeof buf2, "H2")) == 0)
      {
	bad2 ("link of", "H1", "succeeded");
	unlink (full (buf2, sizeof buf2, "H2"));
      }
    else if (errno != EMLINK)
      bad ("link of", "H1", errno);
    else
      {
	check_absent ("H2");
	check_file ("H1", 100, 94);
      }
    if (unlink (full (buf, sizeof buf, "H1")) < 0 && errno != ENOENT)
      bad ("unlink of", "H1", errno);

    dport = file_name_lookup (dir, O_READ, 0);
    if (dport == MACH_PORT_NULL)
      bad ("file_name_lookup of", dir, errno);
    else
      {
	fport = MACH_PORT_NULL;
	kr = dir_mkfile (dport, O_RDWR, 0666, &fport);
	if (kr != 0)
	  {
	    failures++;
	    printf ("fatwrite: dir_mkfile: %s\n", strerror (kr));
	  }
	else
	  {
	    kr = dir_link (dport, fport, "H3", 1);
	    if (kr != 0)
	      {
		failures++;
		printf ("fatwrite: dir_link of a file from dir_mkfile: %s\n",
			strerror (kr));
	      }
	    else
	      {
		check_file ("H3", 0, 0);
		kr = dir_link (dport, fport, "H4", 1);
		if (kr != EMLINK)
		  {
		    failures++;
		    printf ("fatwrite: second dir_link from dir_mkfile: %s\n",
			    strerror (kr));
		  }
		check_absent ("H4");
		if (unlink (full (buf, sizeof buf, "H3")) < 0)
		  bad ("unlink of", "H3", errno);
		else
		  check_absent ("H3");
	      }
	    mach_port_deallocate (mach_task_self (), fport);
	  }
	mach_port_deallocate (mach_task_self (), dport);
      }
  }

  check_other_user ();

  if (failures)
    {
      printf ("fatwrite: %d failures in %s\n", failures, dir);
      return 1;
    }
  printf ("fatwrite: ok\n");
  return 0;
}
