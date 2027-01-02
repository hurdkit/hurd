/* A core dump of a process which is its own pager.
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

/* ownpager.  This program is the parent of a process which is the pager of
   an object of its own, maps that object and touches nothing of it, and then
   crashes.  The process has a child which waits for a page of that object;
   it must go on once the pager is ended.  The parent must get the status of
   the pager within 90 seconds.

   Run with CRASHSERVER naming a crash server with --dump-core, as
   fstests/coredump.c is run.  Exit status 1 when a case failed.  */

#include <errno.h>
#include <fcntl.h>
#include <hurd.h>
#include <mach.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

#define LIMIT 900		/* 100 ms steps: 90 seconds.  */
#define STEP 100000

#define STATUS_WENT 1		/* the waiter's page fault has come back */

static int waiter_fd = -1;

static int
terminate_pid (pid_t pid)
{
  task_t task;
  error_t err = proc_pid2task (getproc (), pid, &task);

  if (err)
    return err;
  err = task_terminate (task);
  mach_port_deallocate (mach_task_self (), task);
  return err;
}

static void
drain_status (int fd, unsigned int *seen)
{
  char buf[16];
  ssize_t n;

  while ((n = read (fd, buf, sizeof buf)) > 0)
    for (ssize_t i = 0; i < n; i++)
      if (buf[i] == 'W')
	*seen |= STATUS_WENT;
}

static void
waiter_went (int signal, siginfo_t *info, void *context)
{
  char c = 'W';

  (void) signal;
  (void) info;
  (void) context;
  (void) write (waiter_fd, &c, 1);
  _exit (0);
}

/* The child which is its own pager.  STATUS_FD is the pipe to its parent;
   READY_R and READY_W connect it with its own child.  */
static void __attribute__ ((noreturn))
pager_child (int ready_r, int ready_w, int status_fd)
{
  mach_port_t object;
  vm_address_t region = 0;
  vm_size_t page = getpagesize ();
  error_t err;
  pid_t waiter;

  err = mach_port_allocate (mach_task_self (), MACH_PORT_RIGHT_RECEIVE,
			    &object);
  if (err)
    _exit (10);
  err = mach_port_insert_right (mach_task_self (), object, object,
				MACH_MSG_TYPE_MAKE_SEND);
  if (err)
    _exit (11);
  err = vm_map (mach_task_self (), &region, page, 0, TRUE, object, 0, FALSE,
		VM_PROT_READ | VM_PROT_WRITE, VM_PROT_ALL, VM_INHERIT_SHARE);
  if (err)
    _exit (12);

  waiter = fork ();
  if (waiter < 0)
    _exit (13);
  if (waiter == 0)
    {
      struct sigaction sa;
      char b = 1;

      close (ready_r);
      waiter_fd = status_fd;
      memset (&sa, 0, sizeof sa);
      sa.sa_sigaction = waiter_went;
      sa.sa_flags = SA_SIGINFO;
      sigemptyset (&sa.sa_mask);
      if (sigaction (SIGBUS, &sa, NULL)
	  || sigaction (SIGSEGV, &sa, NULL))
	_exit (20);
      if (write (ready_w, &b, 1) != 1)
	_exit (21);
      close (ready_w);
      *(volatile char *) region = 1;
      _exit (22);
    }

  close (ready_w);
  {
    char b;
    if (read (ready_r, &b, 1) != 1)
      _exit (14);
  }
  close (ready_r);
  raise (SIGSEGV);
  _exit (16);
}

int
main (int argc, char **argv)
{
  int p2m[2], w2p[2];
  int left = LIMIT;
  unsigned int seen = 0;
  pid_t pager;
  int pstatus = 0, p_ended = 0, failed = 0;
  struct rlimit corelimit = { RLIM_INFINITY, RLIM_INFINITY };

  (void) argc;
  (void) argv;
  setvbuf (stdout, NULL, _IOLBF, 0);
  if (setrlimit (RLIMIT_CORE, &corelimit))
    perror ("setrlimit RLIMIT_CORE");
  signal (SIGSEGV, SIG_DFL);
  setenv ("COREFILE", "ownpager.core", 1);
  unlink ("ownpager.core");

  if (pipe (p2m) || pipe (w2p))
    {
      perror ("pipe");
      return 2;
    }
  if (fcntl (p2m[0], F_SETFL, O_NONBLOCK))
    {
      perror ("fcntl");
      return 2;
    }

  pager = fork ();
  if (pager < 0)
    {
      perror ("fork");
      return 2;
    }
  if (pager == 0)
    {
      close (p2m[0]);
      pager_child (w2p[0], w2p[1], p2m[1]);
    }

  close (p2m[1]);
  close (w2p[0]);
  close (w2p[1]);

  while (left > 0 && !(p_ended && (seen & STATUS_WENT)))
    {
      if (! p_ended)
	{
	  pid_t got = waitpid (pager, &pstatus, WNOHANG);
	  if (got == pager)
	    p_ended = 1;
	  else if (got < 0 && errno == ECHILD)
	    p_ended = 1;
	}
      drain_status (p2m[0], &seen);
      if (p_ended && (seen & STATUS_WENT))
	break;
      usleep (STEP);
      left--;
    }

  if (! p_ended)
    {
      printf ("the parent did not get the status of the pager in 90 seconds: FAIL\n");
      failed = 1;
      terminate_pid (pager);
    }
  else if (! WIFSIGNALED (pstatus) || WTERMSIG (pstatus) != SIGSEGV)
    {
      printf ("the pager's status %#x is not SIGSEGV: FAIL\n", pstatus);
      failed = 1;
    }
  else
    printf ("the parent got the status of the pager: %s\n",
	    WCOREDUMP (pstatus) ? "SIGSEGV, core" : "SIGSEGV");

  if (! (seen & STATUS_WENT))
    {
      printf ("the program which waited for a page of the object did not go on: FAIL\n");
      failed = 1;
    }
  else
    printf ("the program which waited for a page of the object went on\n");

  return failed;
}
