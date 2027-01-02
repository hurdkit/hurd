/* Open a terminal while another user closes it.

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
   along with this program; if not, write to the Free Software
   Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA. */

/* usage: termopen [SECONDS [TERMINAL]]

   When the last user of a terminal closes it, the terminal server first waits
   until all output has been written, and then ends the connection: whoever reads
   from the master of a pseudo terminal gets an error, and a device loses its
   carrier, so that writing to the terminal fails.  That must not happen if
   somebody else has opened the terminal meanwhile, or is about to, because they
   would have one that is as good as closed.

   First the terminal is opened while the last user's output still waits.  Then
   some threads open it again and again for SECONDS, and close it at once.  Each
   time it is open, reading from the master must say that there is nothing to
   read.  If TERMINAL is given, which is a terminal on a serial line, a character
   is written to it instead.  Nobody else may use that terminal.  */

#include <errno.h>
#include <error.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define THREADS 3

/* An open that takes so many seconds never ends.  */
#define PATIENCE 10

/* So many characters take half a second at 9600 bits a second.  */
#define OUTPUT 480

static const char *terminal;
static int master = -1;

static atomic_uint opened, closed_meanwhile;
static atomic_int last_error;
static atomic_bool stop;

static int
open_terminal (void)
{
  int fd = open (terminal, O_RDWR | O_NOCTTY);

  if (fd < 0)
    error (1, errno, "%s", terminal);
  return fd;
}

/* The terminal is open as FD.  Is it as good as closed?  */
static bool
is_closed (int fd)
{
  char c = '\r';
  ssize_t n = master >= 0 ? read (master, &c, 1) : write (fd, &c, 1);

  if (n > 0 || (n < 0 && errno == EAGAIN))
    return false;
  last_error = n ? errno : 0;
  return true;
}

static void *
use_terminal (void *arg)
{
  while (! stop)
    {
      int fd = open_terminal ();

      if (is_closed (fd))
	closed_meanwhile++;
      close (fd);
      opened++;
    }

  return 0;
}

/* Open the terminal while the output of the last user waits.  Is it still open
   when all has been written?  */
static bool
closed_late (void)
{
  char text[OUTPUT];
  int fd = open_terminal ();
  bool closed;

  memset (text, '\r', sizeof text);
  if (write (fd, text, sizeof text) != sizeof text)
    error (1, errno, "%s: write", terminal);
  close (fd);
  usleep (200000);

  fd = open_terminal ();
  if (master >= 0)
    while (read (master, text, sizeof text) > 0)
      ;
  sleep (3);
  closed = is_closed (fd);
  close (fd);
  return closed;
}

int
main (int argc, char **argv)
{
  int seconds = argc > 1 ? atoi (argv[1]) : 10;
  pthread_t threads[THREADS];
  unsigned int before = 0;
  int i, err, idle = 0;
  bool late;

  if (argc > 2)
    terminal = argv[2];
  else
    {
      /* An ordinary user may not be able to become the owner of the terminal,
	 and need not be.  */
      master = posix_openpt (O_RDWR | O_NOCTTY);
      if (master < 0 || ! (terminal = ptsname (master)))
	error (1, errno, "no pseudo terminal");
      grantpt (master);
      unlockpt (master);
      if (fcntl (master, F_SETFL, O_NONBLOCK))
	error (1, errno, "fcntl");
    }

  late = closed_late ();
  if (late)
    printf ("%s: closed when the last user's output had been written, although"
	    " it was open (%s): FAILED\n", terminal,
	    last_error ? strerror (last_error) : "end of the file");

  for (i = 0; i < THREADS; i++)
    {
      err = pthread_create (&threads[i], 0, use_terminal, 0);
      if (err)
	error (1, err, "pthread_create");
    }

  for (i = 0; i < seconds || idle; i++)
    {
      sleep (1);
      idle = opened == before ? idle + 1 : 0;
      before = opened;
      if (idle == PATIENCE)
	{
	  printf ("%s was opened %u times, and then nobody could open it"
		  " any more: FAILED\n", terminal, before);
	  return 1;
	}
    }
  stop = true;
  for (i = 0; i < THREADS; i++)
    pthread_join (threads[i], 0);

  printf ("%s was opened %u times, and %u times it was as good as closed",
	  terminal, opened, closed_meanwhile);
  if (closed_meanwhile)
    printf (" (%s): FAILED\n",
	    last_error ? strerror (last_error) : "end of the file");
  else
    printf ("\n");
  return late || closed_meanwhile;
}
