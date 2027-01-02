/* Test that `..' leads to the parent of a directory.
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
   along with this program; see the file COPYING.  If not, write to the Free
   Software Foundation, 675 Mass Ave, Cambridge, MA 02139, USA.  */

/* parent DIRECTORY [SECONDS].  A file system can remember the parent of a
   directory, and a new directory can get the number of one which was removed.
   Look at `..' of directories which come, go and move in DIRECTORY, the last
   two parts for SECONDS each.

   Exit status 1 if something failed, 2 if the test could not begin.  */

#include <dirent.h>
#include <errno.h>
#include <error.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static ino_t
number (const char *name)
{
  struct stat st;

  if (stat (name, &st) < 0)
    error (1, errno, "%s", name);
  return st.st_ino;
}

static void
make (const char *name)
{
  if (mkdir (name, 0700) < 0)
    error (1, errno, "mkdir %s", name);
}

static void
clear (const char *name)
{
  if (rmdir (name) < 0)
    error (1, errno, "rmdir %s", name);
}

static int
report (const char *part, int wrong, int of)
{
  if (wrong)
    printf ("%s: %d of %d are WRONG\n", part, wrong, of);
  else
    printf ("%s: right\n", part);
  return wrong != 0;
}

/* The directories made in one round take the places of those which the round
   before has removed.  */
static int
new_ones (void)
{
  static const char *const names[] = { "a", "a/b", "c", "c/d", "c/d/e", "f" };
  static const char *const parent[] = { ".", "a", ".", "c", "c/d", "." };
  const int n = sizeof names / sizeof names[0];
  int round, i, wrong = 0;
  char dotdot[16];

  for (round = 0; round < 100; round++)
    {
      int first = round % 2 ? 2 : 0;	/* begin with "a" or with "c" */

      for (i = 0; i < n; i++)
	make (names[(first + i) % n]);
      for (i = 0; i < n; i++)
	{
	  struct stat st;

	  sprintf (dotdot, "%s/..", names[i]);
	  if (stat (dotdot, &st) < 0 || st.st_ino != number (parent[i]))
	    wrong++;
	}
      for (i = n; i-- > 0;)
	clear (names[i]);
    }
  return report ("parent of a new directory", wrong, round * n);
}

/* A directory is removed and its parent too, but it is still open.  */
static int
removed (void)
{
  int round, i, wrong = 0;
  char name[8];

  for (round = 0; round < 100; round++)
    {
      struct dirent *entry;
      struct stat st;
      ino_t old;
      DIR *dir;
      int fd;

      make ("a");
      make ("a/b");
      old = number ("a");
      fd = open ("a/b", O_RDONLY | O_DIRECTORY);
      if (fd < 0)
	error (1, errno, "a/b");
      clear ("a/b");
      clear ("a");
      for (i = 0; i < 10; i++)
	{
	  sprintf (name, "%d", i);
	  close (creat (name, 0600));
	}

      /* Some systems keep the parent for this.  */
      if (fstatat (fd, "..", &st, 0) == 0 ? st.st_ino != old : errno != ENOENT)
	wrong++;
      dir = fdopendir (fd);
      if (dir == NULL)
	{
	  /* Some do not show it any more.  */
	  if (errno != ENOENT)
	    error (1, errno, "fdopendir");
	  close (fd);
	}
      else
	{
	  while ((entry = readdir (dir)) != NULL)
	    if (strcmp (entry->d_name, ".") && strcmp (entry->d_name, ".."))
	      wrong++;
	  closedir (dir);
	}
      for (i = 0; i < 10; i++)
	{
	  sprintf (name, "%d", i);
	  unlink (name);
	}
    }
  return report ("parent of a removed directory", wrong, round);
}

/* A wrong answer.  */
struct answer
{
  int opened;			/* 0 if a/b or c/b could not be opened */
  int error;
  ino_t number;
};

static void
tell (int out, int opened, int error, ino_t number)
{
  struct answer answer = { opened, error, number };

  write (out, &answer, sizeof answer);
}

/* Look at `..' of a/b or c/b until killed.  It must be A or C if these are
   not 0, a directory otherwise.  Write each wrong answer to OUT.  */
static void
watch (int out, ino_t a, ino_t c)
{
  struct stat st;

  for (;;)
    {
      int fd = open ("a/b", O_RDONLY | O_DIRECTORY);

      if (fd < 0)
	fd = open ("c/b", O_RDONLY | O_DIRECTORY);
      if (fd < 0)
	{
	  if (errno != ENOENT)
	    tell (out, 0, errno, 0);
	  continue;
	}
      while (fstatat (fd, "..", &st, 0) == 0)
	if (a ? st.st_ino != a && st.st_ino != c : !S_ISDIR (st.st_mode))
	  tell (out, 1, 0, st.st_ino);
      if (a || errno != ENOENT)
	tell (out, 1, errno, 0);
      close (fd);
    }
}

/* Begin to watch in two processes, and return where to read the result.  */
static int
begin (pid_t pid[2], ino_t a, ino_t c)
{
  int i, p[2];

  if (pipe (p) < 0)
    error (2, errno, "pipe");
  /* A full pipe must not stop them.  */
  fcntl (p[1], F_SETFL, O_NONBLOCK);
  for (i = 0; i < 2; i++)
    {
      pid[i] = fork ();
      if (pid[i] < 0)
	error (2, errno, "fork");
      if (pid[i] == 0)
	watch (p[1], a, c);
    }
  close (p[1]);
  return p[0];
}

static int
end (const char *part, pid_t pid[2], int in, int rounds)
{
  struct answer answer, first;
  int i, wrong = 0;

  for (i = 0; i < 2; i++)
    {
      kill (pid[i], SIGKILL);
      waitpid (pid[i], NULL, 0);
    }
  while (read (in, &answer, sizeof answer) == sizeof answer)
    if (wrong++ == 0)
      first = answer;
  close (in);
  if (wrong)
    printf ("%s: %d answers in %d rounds are WRONG, the first: %s, %s,"
	    " number %llu\n", part, wrong, rounds,
	    first.opened ? "`..'" : "open",
	    first.error ? strerror (first.error) : "no error",
	    (unsigned long long) first.number);
  else
    printf ("%s: right\n", part);
  return wrong != 0;
}

static int
moved (int seconds)
{
  time_t start = time (NULL);
  pid_t pid[2];
  int in, failed, rounds = 0;

  make ("a");
  make ("c");
  make ("a/b");
  in = begin (pid, number ("a"), number ("c"));
  while (time (NULL) - start < seconds)
    {
      if (rename ("a/b", "c/b") < 0 || rename ("c/b", "a/b") < 0)
	error (1, errno, "rename");
      make ("e");
      clear ("e");
      rounds++;
    }
  failed = end ("parent while a directory is moved", pid, in, rounds);
  clear ("a/b");
  clear ("c");
  clear ("a");
  return failed;
}

static int
going (int seconds)
{
  time_t start = time (NULL);
  pid_t pid[2];
  int in, rounds = 0;

  in = begin (pid, 0, 0);
  while (time (NULL) - start < seconds)
    {
      make ("a");
      make ("a/b");
      if (rounds % 2)
	usleep (rounds % 200);
      clear ("a/b");
      clear ("a");
      close (creat ("f", 0600));
      close (creat ("g", 0600));
      unlink ("f");
      unlink ("g");
      rounds++;
    }
  return end ("parent while both are removed", pid, in, rounds);
}

int
main (int argc, char **argv)
{
  int seconds = argc == 3 ? atoi (argv[2]) : 10;
  int failed;

  if (argc < 2 || argc > 3 || seconds <= 0)
    error (2, 0, "usage: parent DIRECTORY [SECONDS]");
#ifdef SIGLOST
  /* The file system may go away.  Then the calls fail.  */
  signal (SIGLOST, SIG_IGN);
#endif
  setvbuf (stdout, NULL, _IOLBF, 0);
  if (chdir (argv[1]) < 0)
    error (2, errno, "%s", argv[1]);

  failed = new_ones ();
  failed |= removed ();
  failed |= moved (seconds);
  failed |= going (seconds);
  return failed;
}
