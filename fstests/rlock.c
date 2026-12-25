/* Record locks: a lock of an open file replaced by one of another type.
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
   with the GNU Hurd; see the file COPYING.  If not, write to the Free
   Software Foundation, 675 Mass Ave, Cambridge, MA 02139, USA.  */

/* rlock [CASE] runs one case or all of them.  One process sets the locks on
   one open file; every question is asked by another process with an open
   file of its own, so the answers do not depend on whether a lock belongs to
   the process or to the open file.  The file is made in the current
   directory.  Exit status 1 when a case failed.  */

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/wait.h>
#include <unistd.h>

#define NAME "rlock.file"

static int bad;

static int
opened (void)
{
  int fd = open (NAME, O_RDWR | O_CREAT, 0600);

  if (fd < 0)
    {
      perror (NAME);
      _exit (2);
    }
  return fd;
}

static int
lock (int fd, int cmd, int type, off_t start, off_t len)
{
  struct flock fl;

  memset (&fl, 0, sizeof fl);
  fl.l_type = type;
  fl.l_whence = SEEK_SET;
  fl.l_start = start;
  fl.l_len = len;
  return fcntl (fd, cmd, &fl);
}

/* Sets a lock which must be granted.  */
static void
set (int fd, int type, off_t start, off_t len)
{
  if (lock (fd, F_SETLK, type, start, len))
    {
      perror ("F_SETLK");
      _exit (2);
    }
}

/* Whether another process gets a lock of TYPE on the region.  */
static int
granted (int type, off_t start, off_t len)
{
  int status;
  pid_t child = fork ();

  if (child == 0)
    _exit (lock (opened (), F_SETLK, type, start, len) == 0 ? 0 : 1);
  if (child < 0 || waitpid (child, &status, 0) != child
      || !WIFEXITED (status) || WEXITSTATUS (status) > 1)
    _exit (2);
  return WEXITSTATUS (status) == 0;
}

/* Another process asks for a read and for a write lock on the region, and
   gets what the lock HELD on all of it (F_UNLCK: none) lets it have.  */
static void
expect (int held, off_t start, off_t len)
{
  int read_it = granted (F_RDLCK, start, len);
  int write_it = granted (F_WRLCK, start, len);

  if (read_it != (held != F_WRLCK) || write_it != (held == F_UNLCK))
    {
      printf ("  bytes %ld, length %ld: a read lock is %s and a write lock"
	      " %s, with %s lock held\n", (long) start, (long) len,
	      read_it ? "granted" : "refused",
	      write_it ? "granted" : "refused",
	      held == F_WRLCK ? "a write" : held == F_RDLCK ? "a read" : "no");
      bad = 1;
    }
}

/* Another process waits for a read lock on the region, which a write lock is
   in the way of, and the write lock becomes a read lock on NEW_LEN bytes at
   NEW_START.  */
static void
wakes (int fd, off_t start, off_t len, off_t new_start, off_t new_len)
{
  int status;
  pid_t child = fork ();

  if (child == 0)
    {
      int own = opened ();

      alarm (5);
      _exit (lock (own, F_SETLKW, F_RDLCK, start, len) == 0 ? 0 : 1);
    }
  sleep (1);
  if (waitpid (child, &status, WNOHANG) == child)
    {
      printf ("  the reader did not wait\n");
      bad = 1;
      return;
    }
  set (fd, F_RDLCK, new_start, new_len);
  waitpid (child, &status, 0);
  if (!WIFEXITED (status) || WEXITSTATUS (status) != 0)
    {
      printf ("  the reader which waits for bytes %ld, length %ld is not"
	      " woken\n", (long) start, (long) len);
      bad = 1;
    }
}

/* The whole file.  */
static void
whole (int fd)
{
  set (fd, F_WRLCK, 0, 0);
  expect (F_WRLCK, 0, 0);
  set (fd, F_RDLCK, 0, 0);
  expect (F_RDLCK, 0, 0);
  set (fd, F_WRLCK, 0, 0);
  expect (F_WRLCK, 0, 0);
  set (fd, F_UNLCK, 0, 0);
  expect (F_UNLCK, 0, 0);
}

static void
waiter (int fd)
{
  set (fd, F_WRLCK, 0, 0);
  wakes (fd, 0, 0, 0, 0);
}

/* A part of a lock: at its start, in its middle, at its end.  */
static void
part (int fd, off_t at)
{
  off_t b;

  set (fd, F_WRLCK, 10, 30);
  set (fd, F_RDLCK, at, 10);
  for (b = 10; b < 40; b += 10)
    expect (b == at ? F_RDLCK : F_WRLCK, b, 10);
  expect (F_UNLCK, 0, 10);
  expect (F_UNLCK, 40, 0);
  set (fd, F_UNLCK, 0, 0);
  expect (F_UNLCK, 0, 0);
}

static void head (int fd) { part (fd, 10); }
static void middle (int fd) { part (fd, 20); }
static void tail (int fd) { part (fd, 30); }

static void
waiter_part (int fd)
{
  set (fd, F_WRLCK, 10, 30);
  wakes (fd, 20, 10, 20, 10);
  expect (F_WRLCK, 10, 10);
  expect (F_WRLCK, 30, 10);
}

/* A lock without an end, converted in its middle and then from a byte on.  */
static void
endless (int fd)
{
  set (fd, F_WRLCK, 10, 0);
  set (fd, F_RDLCK, 20, 10);
  expect (F_WRLCK, 10, 10);
  expect (F_RDLCK, 20, 10);
  expect (F_WRLCK, 30, 0);
  set (fd, F_RDLCK, 40, 0);
  expect (F_WRLCK, 30, 10);
  expect (F_RDLCK, 40, 0);
}

/* A read lock over a smaller write lock.  */
static void
around (int fd)
{
  set (fd, F_WRLCK, 20, 10);
  set (fd, F_RDLCK, 10, 30);
  expect (F_RDLCK, 10, 30);
  expect (F_RDLCK, 20, 10);
  expect (F_UNLCK, 40, 0);
}

/* A read lock over one end of a write lock.  */
static void
across_start (int fd)
{
  set (fd, F_WRLCK, 20, 20);
  set (fd, F_RDLCK, 10, 20);
  expect (F_RDLCK, 10, 20);
  expect (F_WRLCK, 30, 10);
}

static void
across_end (int fd)
{
  set (fd, F_WRLCK, 10, 20);
  set (fd, F_RDLCK, 20, 20);
  expect (F_WRLCK, 10, 10);
  expect (F_RDLCK, 20, 20);
}

/* A write lock over read locks still replaces them.  */
static void
upgrade (int fd)
{
  set (fd, F_RDLCK, 10, 10);
  set (fd, F_RDLCK, 30, 10);
  set (fd, F_WRLCK, 0, 50);
  expect (F_WRLCK, 0, 50);
  expect (F_UNLCK, 50, 0);
}

/* A request which ends below a lock without an end leaves that lock and the
   bytes between them alone.  */
static void
apart (int fd)
{
  set (fd, F_RDLCK, 90, 0);
  set (fd, F_WRLCK, 30, 30);
  expect (F_WRLCK, 30, 30);
  expect (F_UNLCK, 60, 30);
  expect (F_RDLCK, 90, 0);
  set (fd, F_UNLCK, 0, 0);
  set (fd, F_WRLCK, 110, 0);
  set (fd, F_RDLCK, 0, 10);
  expect (F_RDLCK, 0, 10);
  expect (F_UNLCK, 10, 100);
  expect (F_WRLCK, 110, 0);
}

/* Whether another process gets the flock OPERATION.  */
static int
flock_granted (int operation)
{
  int status;
  pid_t child = fork ();

  if (child == 0)
    _exit (flock (opened (), operation | LOCK_NB) == 0 ? 0 : 1);
  if (child < 0 || waitpid (child, &status, 0) != child
      || !WIFEXITED (status) || WEXITSTATUS (status) > 1)
    _exit (2);
  return WEXITSTATUS (status) == 0;
}

/* The same for flock: from an exclusive lock to a shared one.  */
static void
flocked (int fd)
{
  if (flock (fd, LOCK_EX))
    _exit (2);
  if (flock_granted (LOCK_SH))
    {
      printf ("  a shared lock is granted beside an exclusive one\n");
      bad = 1;
    }
  if (flock (fd, LOCK_SH))
    _exit (2);
  if (!flock_granted (LOCK_SH) || flock_granted (LOCK_EX))
    {
      printf ("  after the change to a shared lock: a shared one is %s and an"
	      " exclusive one %s\n",
	      flock_granted (LOCK_SH) ? "granted" : "refused",
	      flock_granted (LOCK_EX) ? "granted" : "refused");
      bad = 1;
    }
}

static const struct
{
  const char *name;
  void (*run) (int fd);
} cases[] =
  {
    { "whole", whole },
    { "waiter", waiter },
    { "head", head },
    { "middle", middle },
    { "tail", tail },
    { "waiter-part", waiter_part },
    { "endless", endless },
    { "around", around },
    { "across-start", across_start },
    { "across-end", across_end },
    { "upgrade", upgrade },
    { "apart", apart },
    { "flock", flocked },
  };

int
main (int argc, char **argv)
{
  int failed = 0;
  size_t i;

  setvbuf (stdout, NULL, _IOLBF, 0);
  for (i = 0; i < sizeof cases / sizeof *cases; i++)
    {
      int status;
      pid_t child;

      if (argc > 1 && strcmp (argv[1], cases[i].name) != 0)
	continue;
      unlink (NAME);
      fflush (stdout);
      child = fork ();
      if (child == 0)
	{
	  alarm (30);
	  cases[i].run (opened ());
	  _exit (bad);
	}
      if (child < 0 || waitpid (child, &status, 0) != child)
	return 2;
      if (WIFEXITED (status) && WEXITSTATUS (status) == 0)
	printf ("%-13s ok\n", cases[i].name);
      else
	{
	  printf ("%-13s FAIL\n", cases[i].name);
	  failed = 1;
	}
    }
  unlink (NAME);
  return failed;
}
