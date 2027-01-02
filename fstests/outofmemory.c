/* Use up all memory beside a process that changes its own.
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

/* outofmemory MEGABYTES [FILE].  Six processes, one after the other, take
   memory without end.  The kernel has to end each of them, and nobody else
   may lose anything: another process writes to MEGABYTES of memory all the
   time and checks what it has written before.  With FILE, which should be in
   a tmpfs, a new file of the same size is made first and compared at the end.

   There must be room for more than twice that.  With 1 GB of memory, with
   and without paging space:

     outofmemory 300
     settrans -ac /mnt /hurd/tmpfs 200M; outofmemory 150 /mnt/file

   Exit status 1 if something failed, 2 if the test could not begin.  */

#include <errno.h>
#include <error.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

/* How many processes take memory.  */
#define TAKERS 6

static size_t page_size;
static volatile sig_atomic_t stop;

static void
stop_now (int sig)
{
  stop = 1;
}

/* Take memory without end.  */
static void
take_memory (void)
{
  size_t i, size = 1 << 20;

  for (;;)
    {
      volatile char *p = malloc (size);

      if (p == NULL)
	_exit (0);
      for (i = 0; i < size; i += page_size)
	p[i] = 1;
    }
}

/* Write a new value to each of PAGES pages, again and again, and look whether
   the one before is still there.  Say so on FD after the first round, and end
   after SIGTERM.  */
static void
change_memory (size_t pages, int fd)
{
  size_t i, round, wrong = 0;
  volatile char *memory = malloc (pages * page_size);

  if (memory == NULL)
    error (2, errno, "malloc");
  signal (SIGTERM, stop_now);
  for (round = 0; !stop; round++)
    {
      for (i = 0; i < pages; i++)
	{
	  volatile size_t *word = (volatile size_t *) (memory + i * page_size);

	  if (round > 0 && *word != round * pages + i)
	    wrong++;
	  *word = (round + 1) * pages + i;
	}
      if (round == 0 && write (fd, "", 1) != 1)
	_exit (2);
    }
  printf ("wrote %zu times to %zu pages, %zu were wrong%s\n", round, pages,
	  wrong, wrong ? ": WRONG" : "");
  fflush (stdout);
  _exit (wrong != 0);
}

/* Write PAGES pages to the new file NAME, or compare what is there.  Return
   how many are wrong.  */
static size_t
use_file (const char *name, size_t pages, int compare)
{
  size_t i, wrong = 0;
  size_t *page = calloc (1, page_size);
  int fd = open (name, compare ? O_RDONLY : O_WRONLY | O_CREAT | O_EXCL, 0600);

  if (fd < 0 || page == NULL)
    error (2, errno, "%s", name);
  for (i = 0; i < pages; i++)
    if (compare)
      wrong += (read (fd, page, page_size) != (ssize_t) page_size
		|| page[0] != i + 1);
    else
      {
	page[0] = i + 1;
	if (write (fd, page, page_size) != (ssize_t) page_size)
	  error (2, errno, "%s", name);
      }
  close (fd);
  free (page);
  return wrong;
}

int
main (int argc, char **argv)
{
  size_t megabytes, pages, wrong;
  int k, fd[2], status, failed = 0;
  pid_t keeper, taker;
  char c;

  if (argc < 2 || argc > 3 || !(megabytes = atoi (argv[1])))
    error (2, 0, "usage: outofmemory MEGABYTES [FILE]");
  page_size = getpagesize ();
  pages = (megabytes << 20) / page_size;

  if (argc == 3)
    use_file (argv[2], pages, 0);
  if (pipe (fd) < 0)
    error (2, errno, "pipe");
  keeper = fork ();
  if (keeper < 0)
    error (2, errno, "fork");
  if (keeper == 0)
    change_memory (pages, fd[1]);
  close (fd[1]);
  if (read (fd[0], &c, 1) != 1)
    error (2, 0, "there is too little memory for the test itself");

  for (k = 1; k <= TAKERS; k++)
    {
      taker = fork ();
      if (taker < 0)
	error (1, errno, "fork");
      if (taker == 0)
	take_memory ();
      if (waitpid (taker, &status, 0) < 0
	  || !WIFSIGNALED (status) || WTERMSIG (status) != SIGKILL)
	{
	  printf ("process %d was not ended by the kernel: WRONG\n", k);
	  failed = 1;
	}
      if (waitpid (keeper, &status, WNOHANG) != 0)
	error (1, 0, "the process with less memory was ended: WRONG");
    }

  kill (keeper, SIGTERM);
  if (waitpid (keeper, &status, 0) < 0 || status != 0)
    failed = 1;
  if (argc == 3)
    {
      wrong = use_file (argv[2], pages, 1);
      printf ("%zu of %zu pages of the file are wrong%s\n", wrong, pages,
	      wrong ? ": WRONG" : "");
      failed |= wrong != 0;
      unlink (argv[2]);
    }
  printf ("%d processes used up the memory%s\n", TAKERS,
	  failed ? ": FAILED" : ", nothing was lost");
  return failed;
}
