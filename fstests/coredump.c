/* Core files of programs with few and with many regions of memory, and of
   some whose memory cannot all be written or read.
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

/* coredump [REGIONS]... lets programs with so many regions crash, three at
   once (without arguments first with 10, then with 2000, then with 10
   again).  Each has to end within the time limit, with a core file which
   has all the regions.  Three, because the crash server serves only one of
   them on its main thread, which has a larger stack than the others.

   Then programs crash one by one: with a large region; with a file which is
   mapped beyond its end, where the core file gets a hole for the pages that
   nobody can read; and with more memory than there is room for.

   The crash server has to write core files, as "crash --dump-core" does;
   the variable CRASHSERVER can name another one than /servers/crash.  The
   files are made in the current directory.  Exit status 1 when a case
   failed.  */

#include <elf.h>
#include <fcntl.h>
#include <link.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define PROGRAMS 3

static char name[] = "coredump.core-0";
static const char one_name[] = "coredump.one";
static size_t page;

/* How many of the REGIONS pages at MEMORY are in the core file, each as a
   region of its own: those with an odd number with their contents, the
   others are read only and have none there.  */
static unsigned int
found (const char *memory, unsigned int regions)
{
  ElfW(Ehdr) hdr;
  ElfW(Phdr) ph;
  unsigned int good = 0, number;
  int fd = open (name, O_RDONLY);

  if (fd < 0 || pread (fd, &hdr, sizeof hdr, 0) != sizeof hdr)
    {
      printf (", no core file");
      hdr.e_phnum = 0;
    }
  for (unsigned int i = 0; i < hdr.e_phnum; i++)
    {
      if (pread (fd, &ph, sizeof ph, hdr.e_phoff + i * sizeof ph) != sizeof ph)
	break;
      number = (ph.p_vaddr - (ElfW(Addr)) memory) / page;
      if (ph.p_type != PT_LOAD || ph.p_vaddr < (ElfW(Addr)) memory
	  || number >= regions || ph.p_memsz != page)
	continue;
      if (number % 2 == 0)
	good += ph.p_flags == PF_R && ph.p_filesz == 0;
      else
	{
	  unsigned int word = 0;

	  good += (ph.p_flags == (PF_R | PF_W) && ph.p_filesz == page
		   && pread (fd, &word, sizeof word, ph.p_offset) == sizeof word
		   && word == number);
	}
    }
  if (fd >= 0)
    close (fd);
  return good;
}

/* How many of the pages at MEMORY are in the core file, in whatever regions,
   which may begin before them.  Each has to begin with its number, but HOLES
   pages from HOLE on have no contents there.  */
static unsigned int
found_pages (const char *memory, unsigned int pages, unsigned int hole,
	     unsigned int holes)
{
  ElfW(Ehdr) hdr;
  ElfW(Phdr) ph;
  unsigned int good = 0, number, word;
  int fd = open (one_name, O_RDONLY);

  if (fd < 0 || pread (fd, &hdr, sizeof hdr, 0) != sizeof hdr)
    {
      printf (", no core file");
      hdr.e_phnum = 0;
    }
  for (unsigned int i = 0; i < hdr.e_phnum; i++)
    {
      if (pread (fd, &ph, sizeof ph, hdr.e_phoff + i * sizeof ph) != sizeof ph)
	break;
      if (ph.p_type != PT_LOAD)
	continue;
      for (size_t at = 0; at < ph.p_filesz; at += page)
	{
	  number = (ph.p_vaddr + at - (ElfW(Addr)) memory) / page;
	  if (ph.p_vaddr + at >= (ElfW(Addr)) memory && number < pages
	      && pread (fd, &word, sizeof word, ph.p_offset + at) == sizeof word)
	    good += word == (number - hole < holes ? 0 : number);
	}
    }
  if (fd >= 0)
    close (fd);
  return good;
}

/* Let a program crash which has the same memory as this one, with the core
   file CORE.  Set *STATUS, and return whether it ended within 90 s.  */
static int
crash (const char *core, int *status)
{
  pid_t pid = fork ();

  if (pid == 0)
    {
      setenv ("COREFILE", core, 1);
      setrlimit (RLIMIT_CORE,
		 &(struct rlimit) { RLIM_INFINITY, RLIM_INFINITY });
      raise (SIGSEGV);
      _exit (0);
    }
  for (int left = 900; left > 0; left--)
    {
      if (waitpid (pid, status, WNOHANG) != 0)
	{
	  printf ("ended with status %#x", *status);
	  return WIFSIGNALED (*status) && WTERMSIG (*status) == SIGSEGV;
	}
      usleep (100000);
    }
  kill (pid, SIGKILL);
  waitpid (pid, status, 0);
  printf ("the program did not end in 90 s");
  return 0;
}

/* Memory which is one region.  If BEYOND is not 0, half of it is a file, mapped
   with so many pages more than the file has.  */
static int
run_one (const char *what, size_t bytes, unsigned int beyond)
{
  unsigned int pages = bytes / page, file = pages / 4, number, good;
  unsigned int hole = file + pages / 2 - beyond;
  char *memory = mmap (NULL, bytes, PROT_READ | PROT_WRITE,
		       MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  int status, ok, fd = -1;

  if (memory == MAP_FAILED)
    {
      perror ("mmap");
      return 0;
    }
  if (beyond > 0)
    {
      fd = open ("coredump.short", O_RDWR | O_CREAT | O_TRUNC, 0600);
      if (fd < 0 || unlink ("coredump.short")
	  || ftruncate (fd, (pages / 2 - beyond) * page)
	  || mmap (memory + file * page, pages / 2 * page,
		   PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, fd, 0)
	     == MAP_FAILED)
	{
	  perror ("coredump.short");
	  return 0;
	}
    }
  for (number = 0; number < pages; number++)
    if (number - hole >= beyond)
      *(unsigned int *) (memory + number * page) = number;

  printf ("%s: ", what);
  unlink (one_name);
  ok = crash (one_name, &status) && WCOREDUMP (status);
  good = found_pages (memory, pages, hole, beyond);
  ok &= good == pages;
  printf (", %u of %u pages in the core file: %s\n",
	  good, pages, ok ? "ok" : "FAIL");
  unlink (one_name);
  munmap (memory, bytes);
  if (fd >= 0)
    close (fd);
  return ok;
}

/* A file system which is too small for the core file.  Then there has to be
   none, and the parent must not be told that there is.  */
static int
run_no_room (void)
{
  static const char place[] = "coredump.small", core[] = "coredump.small/core";
  size_t bytes = 16ul * 1024 * 1024;
  struct stat st;
  char *memory;
  int status, ok, left;

  close (open (place, O_WRONLY | O_CREAT, 0600));
  memory = mmap (NULL, bytes, PROT_READ | PROT_WRITE,
		 MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  if (memory == MAP_FAILED
      || system ("settrans -a coredump.small /hurd/tmpfs 1M") != 0)
    {
      printf ("no tmpfs on coredump.small: FAIL\n");
      return 0;
    }
  memset (memory, 1, bytes);

  printf ("room for 1 MiB of 16: ");
  ok = crash (core, &status) && ! WCOREDUMP (status);
  left = stat (core, &st) == 0;
  printf (", %s core file: %s\n", left ? "a" : "no", ok && ! left ? "ok" : "FAIL");

  system ("settrans -afg coredump.small");
  unlink (place);
  munmap (memory, bytes);
  return ok && ! left;
}

static int
run (unsigned int regions)
{
  int status[PROGRAMS], ended[PROGRAMS] = { 0 }, left = 600, ok = 1, i;
  unsigned int number;
  pid_t pid[PROGRAMS];
  char *memory = mmap (NULL, regions * page, PROT_READ | PROT_WRITE,
		       MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);

  if (memory == MAP_FAILED)
    {
      perror ("mmap");
      return 0;
    }
  for (number = 0; number < regions; number++)
    {
      *(unsigned int *) (memory + number * page) = number;
      if (number % 2 == 0
	  && mprotect (memory + number * page, page, PROT_READ))
	{
	  perror ("mprotect");
	  return 0;
	}
    }

  for (i = 0; i < PROGRAMS; i++)
    {
      name[strlen (name) - 1] = '0' + i;
      unlink (name);
      pid[i] = fork ();
      if (pid[i] == 0)
	{
	  setenv ("COREFILE", name, 1);
	  setrlimit (RLIMIT_CORE,
		     &(struct rlimit) { RLIM_INFINITY, RLIM_INFINITY });
	  raise (SIGSEGV);
	  _exit (0);
	}
    }
  for (; left > 0; left--)
    {
      int running = 0;

      for (i = 0; i < PROGRAMS; i++)
	{
	  if (! ended[i])
	    ended[i] = waitpid (pid[i], &status[i], WNOHANG) != 0;
	  running += ! ended[i];
	}
      if (running == 0)
	break;
      usleep (100000);
    }

  for (i = 0; i < PROGRAMS; i++)
    {
      printf ("%5u regions: ", regions);
      name[strlen (name) - 1] = '0' + i;
      if (! ended[i])
	{
	  kill (pid[i], SIGKILL);
	  waitpid (pid[i], &status[i], 0);
	  printf ("the program did not end in 60 s: FAIL\n");
	  ok = 0;
	}
      else
	{
	  int right = WIFSIGNALED (status[i]) && WTERMSIG (status[i]) == SIGSEGV
	    && WCOREDUMP (status[i]);

	  printf ("ended with status %#x", status[i]);
	  number = found (memory, regions);
	  right &= number == regions;
	  printf (", %u in the core file: %s\n", number, right ? "ok" : "FAIL");
	  ok &= right;
	}
      unlink (name);
    }
  munmap (memory, regions * page);
  return ok;
}

int
main (int argc, char **argv)
{
  static const unsigned int regions[] = { 10, 2000, 10 };
  int i, failed = 0;

  page = getpagesize ();
  signal (SIGSEGV, SIG_DFL);
  for (i = 1; i < argc; i++)
    failed |= ! run (atoi (argv[i]));
  if (argc == 1)
    for (i = 0; i < 3; i++)
      failed |= ! run (regions[i]);
  failed |= ! run_one ("16 MiB region", 16ul * 1024 * 1024, 0);
  failed |= ! run_one ("file mapped beyond its end", 64 * page, 20);
  failed |= ! run_no_room ();
  return failed;
}
