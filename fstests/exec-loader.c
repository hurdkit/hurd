/* A fixed-address program started directly and through its own loader.
   Copyright (C) 2027 Free Software Foundation, Inc.

   This file is part of the GNU Hurd.

   The GNU Hurd is free software; you can redistribute it and/or modify it
   under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 2, or (at your option)
   any later version.

   The GNU Hurd is distributed in the hope that it will be useful, but
   WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   General Public License for more details.

   You should have received a copy of the GNU General Public License along
   with this program; if not, see <http://www.gnu.org/licenses/>.  */

/* exec-loader [LOADER] starts this program, linked at a fixed address and
   with a 32 MB array, directly and through its loader.  With no argument
   the loader is the program's PT_INTERP.  In both cases the stack must not
   lie in the program's address range.  Exit status 1 when a case failed.  */

#include <elf.h>
#include <errno.h>
#include <fcntl.h>
#include <link.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

/* The program has to cover the loader's stack when the loader is loaded
   too low: 32 MB is more than the 16 MB stack.  */
static unsigned char big[32 << 20];

/* Return the program's address range and, if INTERP is not null, its
   PT_INTERP path (malloc'd).  */
static int
elf_info (const char *path, uintptr_t *start, uintptr_t *end, char **interp)
{
  ElfW(Ehdr) ehdr;
  ElfW(Phdr) *phdr;
  size_t size;
  int fd = open (path, O_RDONLY);
  int ok = 0;
  unsigned int i;

  if (fd < 0)
    {
      perror (path);
      return 0;
    }
  if (pread (fd, &ehdr, sizeof ehdr, 0) != sizeof ehdr
      || memcmp (ehdr.e_ident, ELFMAG, SELFMAG) != 0
      || ehdr.e_phentsize != sizeof (ElfW(Phdr)))
    {
      fprintf (stderr, "%s: not an ELF file\n", path);
      close (fd);
      return 0;
    }
  if (ehdr.e_type != ET_EXEC)
    {
      fprintf (stderr, "%s: not linked at a fixed address\n", path);
      close (fd);
      return 0;
    }
  size = ehdr.e_phnum * sizeof (ElfW(Phdr));
  phdr = malloc (size);
  if (phdr == NULL
      || pread (fd, phdr, size, ehdr.e_phoff) != (ssize_t) size)
    {
      perror (path);
      free (phdr);
      close (fd);
      return 0;
    }

  *start = (uintptr_t) -1;
  *end = 0;
  for (i = 0; i < ehdr.e_phnum; i++)
    {
      if (phdr[i].p_type == PT_LOAD)
	{
	  uintptr_t a = phdr[i].p_vaddr;
	  uintptr_t b = phdr[i].p_vaddr + phdr[i].p_memsz;
	  if (a < *start)
	    *start = a;
	  if (b > *end)
	    *end = b;
	}
      else if (phdr[i].p_type == PT_INTERP && interp != NULL)
	{
	  *interp = malloc (phdr[i].p_filesz + 1);
	  if (*interp == NULL)
	    break;
	  if (pread (fd, *interp, phdr[i].p_filesz,
		     phdr[i].p_offset) != (ssize_t) phdr[i].p_filesz)
	    {
	      free (*interp);
	      *interp = NULL;
	      break;
	    }
	  (*interp)[phdr[i].p_filesz] = '\0';
	}
    }
  ok = *end > *start;
  free (phdr);
  close (fd);
  return ok;
}

/* Check the stack of this process against the program's own range.  */
static int
check (const char *path, int through_loader)
{
  uintptr_t start, end;
  char local;
  uintptr_t stack = (uintptr_t) &local;
  int bad;

  if (!elf_info (path, &start, &end, NULL))
    return 1;
  bad = stack >= start && stack < end;
  printf ("%s: program %p..%p, stack %p, array %p..%p: %s\n",
	  through_loader ? "through loader" : "direct",
	  (void *) start, (void *) end, (void *) stack,
	  (void *) big, (void *) (big + sizeof big), bad ? "FAIL" : "ok");
  fflush (stdout);
  return bad;
}

static int
run (char *const argv[])
{
  pid_t pid = fork ();
  int status;

  if (pid < 0)
    {
      perror ("fork");
      return 1;
    }
  if (pid == 0)
    {
      execv (argv[0], argv);
      perror (argv[0]);
      _exit (127);
    }
  if (waitpid (pid, &status, 0) < 0)
    {
      perror ("waitpid");
      return 1;
    }
  if (WIFEXITED (status) && WEXITSTATUS (status) == 0)
    return 0;
  if (WIFSIGNALED (status))
    printf ("%s: killed by signal %d\n", argv[0], WTERMSIG (status));
  else
    printf ("%s: exited with status %#x\n", argv[0], status);
  fflush (stdout);
  return 1;
}

int
main (int argc, char **argv)
{
  const char *self = argv[0];
  char *interp = NULL;
  char *dir = NULL;
  char *loader = NULL;
  const char *slash;
  int failed = 0;

  if (argc > 1 && strcmp (argv[1], "--child") == 0)
    return check (argc > 3 ? argv[3] : argv[0],
		  argc > 2 && strcmp (argv[2], "loader") == 0);

  big[0] = 1;
  big[sizeof big - 1] = 1;

  if (argc > 1)
    loader = argv[1];
  else
    {
      uintptr_t start, end;
      if (!elf_info (self, &start, &end, &interp) || interp == NULL)
	{
	  printf ("no PT_INTERP in %s: FAIL\n", self);
	  return 1;
	}
      loader = interp;
    }

  slash = strrchr (loader, '/');
  if (slash != NULL)
    {
      dir = malloc (slash - loader + 1);
      if (dir != NULL)
	{
	  memcpy (dir, loader, slash - loader);
	  dir[slash - loader] = '\0';
	}
    }

  {
    char *args[] = { (char *) self, "--child", "direct", (char *) self, NULL };
    failed |= run (args);
  }

  {
    char *args[8];
    int n = 0;
    args[n++] = loader;
    if (dir != NULL && dir[0] != '\0')
      {
	args[n++] = "--library-path";
	args[n++] = dir;
      }
    args[n++] = (char *) self;
    args[n++] = "--child";
    args[n++] = "loader";
    args[n++] = (char *) self;
    args[n] = NULL;
    failed |= run (args);
  }

  free (dir);
  free (interp);
  return failed;
}
