/* Local stream sockets: what shutdown of a half does with data already
   queued and with a writer which waits for room.
   Copyright (C) 2026 Free Software Foundation, Inc.
   This file is part of the GNU Hurd.

   The GNU Hurd is free software; you can redistribute it and/or modify it
   under the terms of the GNU General Public License as published by the
   Free Software Foundation; either version 2, or (at your option) any later
   version.

   The GNU Hurd is distributed in the hope that it will be useful, but
   WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   General Public License for more details.

   You should have received a copy of the GNU General Public License along
   with the GNU Hurd; see the file COPYING.  If not, write to the Free
   Software Foundation, 675 Mass Ave, Cambridge, MA 02139, USA.  */

/* localshutdown [CASE] runs one case or all of them.  Each case runs in a
   process of its own with a time limit and says what it expected and what
   came.  Exit status 1 when a case failed.  */

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

static void
fail (const char *fmt, ...)
{
  va_list ap;

  printf ("FAIL: ");
  va_start (ap, fmt);
  vprintf (fmt, ap);
  va_end (ap);
  printf ("\n");
  fflush (stdout);
  _exit (1);
}

static void
pair (int sv[2])
{
  if (socketpair (AF_UNIX, SOCK_STREAM, 0, sv) < 0)
    fail ("socketpair: expected 0, got -1 (%s)", strerror (errno));
  signal (SIGPIPE, SIG_IGN);
}

static void
write_is (int fd, const char *data, size_t len, const char *what)
{
  ssize_t n = write (fd, data, len);

  if (n != (ssize_t) len)
    fail ("%s: expected %zu bytes written, got %zd (%s)",
	  what, len, n, n < 0 ? strerror (errno) : "short");
}

static void
write_epipe (int fd, const char *what)
{
  ssize_t n;

  errno = 0;
  n = send (fd, "x", 1, MSG_NOSIGNAL);
  if (n != -1 || errno != EPIPE)
    fail ("%s: expected -1 EPIPE, got %zd errno %d (%s)",
	  what, n, errno, strerror (errno));
}

/* Read exactly LEN bytes, never more: a stream joins two writes of the peer
   into one read, so read in a loop until LEN bytes have come.  */
static void
read_is (int fd, const char *data, size_t len, const char *what)
{
  char buf[64];
  size_t got = 0;

  if (len > sizeof buf)
    fail ("test error: read_is length");
  while (got < len)
    {
      ssize_t n = read (fd, buf + got, len - got);
      if (n < 0)
	fail ("%s: expected %zu bytes, got %zu (%s)",
	      what, len, got, strerror (errno));
      if (n == 0)
	fail ("%s: expected %zu bytes, got %zu (end of file)",
	      what, len, got);
      got += n;
    }
  if (memcmp (buf, data, len) != 0)
    fail ("%s: expected \"%.*s\", got \"%.*s\"", what,
	  (int) len, data, (int) len, buf);
}

static void
read_eof (int fd, const char *what)
{
  char buf[16];
  ssize_t n;

  errno = 0;
  n = read (fd, buf, sizeof buf);
  if (n != 0)
    fail ("%s: expected 0 (end of file), got %zd (%s)",
	  what, n, n < 0 ? strerror (errno) : "data");
}

static void
readable_is (int fd, int want, const char *what)
{
  struct pollfd p = { .fd = fd, .events = POLLIN, .revents = 0 };
  int n = poll (&p, 1, 0);
  int got = n > 0 && (p.revents & POLLIN);

  if ((n < 0) || got != want)
    fail ("%s: expected poll readable %d, got n=%d revents=%#x (%s)",
	  what, want, n, p.revents, n < 0 ? strerror (errno) : "ok");
}

/* SHUT_RD: the data which had arrived is still read, then end of file; the
   peer's writes fail; the other direction still carries its queued data.  */
static int
case_rd (void)
{
  int sv[2];
  char buf[16];
  ssize_t n;

  pair (sv);
  write_is (sv[0], "aaaaaaaa", 8, "write A to B");
  write_is (sv[1], "bbbbbbbb", 8, "write B to A");
  readable_is (sv[1], 1, "B before shutdown");
  if (shutdown (sv[1], SHUT_RD) != 0)
    fail ("shutdown B SHUT_RD: expected 0, got -1 (%s)", strerror (errno));
  readable_is (sv[1], 1, "B after SHUT_RD with data");

  errno = 0;
  n = recv (sv[1], buf, sizeof buf, MSG_PEEK);
  if (n != 8 || memcmp (buf, "aaaaaaaa", 8) != 0)
    fail ("recv B MSG_PEEK after SHUT_RD: expected 8 bytes aaaaaaaa, got %zd (%s)",
	  n, n < 0 ? strerror (errno) : "short");
  read_is (sv[1], "aaaaaaaa", 8, "read B queued data");
  read_eof (sv[1], "read B after queued data");
  errno = 0;
  n = recv (sv[1], buf, sizeof buf, MSG_PEEK);
  if (n != 0)
    fail ("recv B MSG_PEEK at end: expected 0, got %zd (%s)",
	  n, n < 0 ? strerror (errno) : "data");
  readable_is (sv[1], 1, "B after empty queue");
  if (fcntl (sv[1], F_SETFL, O_NONBLOCK) < 0)
    fail ("fcntl B nonblock: %s", strerror (errno));
  read_eof (sv[1], "non-blocking read B after SHUT_RD");

  write_epipe (sv[0], "write A after B SHUT_RD");
  write_is (sv[1], "still", 5, "write B after its SHUT_RD");
  read_is (sv[0], "bbbbbbbb", 8, "read A queued data");
  read_is (sv[0], "still", 5, "read A later data");
  close (sv[0]);
  close (sv[1]);
  printf ("rd: queued data read then 0, MSG_PEEK and non-blocking agree, peer gets EPIPE, other way kept\n");
  return 0;
}

/* SHUT_WR: the peer reads what was queued then end of file; further writes
   fail; the read half still gets its data.  */
static int
case_wr (void)
{
  int sv[2];

  pair (sv);
  write_is (sv[0], "aaaaaaaa", 8, "write A to B");
  write_is (sv[1], "bbbbbbbb", 8, "write B to A");
  if (shutdown (sv[1], SHUT_WR) != 0)
    fail ("shutdown B SHUT_WR: expected 0, got -1 (%s)", strerror (errno));
  readable_is (sv[0], 1, "A before reading queued data");
  read_is (sv[0], "bbbbbbbb", 8, "read A queued data");
  readable_is (sv[0], 1, "A after data at end of file");
  read_eof (sv[0], "read A after queued data");
  write_epipe (sv[1], "write B after SHUT_WR");
  write_is (sv[0], "more", 4, "write A after B SHUT_WR");
  read_is (sv[1], "aaaaaaaa", 8, "read B queued data");
  read_is (sv[1], "more", 4, "read B later data");
  close (sv[0]);
  close (sv[1]);
  printf ("wr: queued data read then 0, writer gets EPIPE, read half kept\n");
  return 0;
}

/* SHUT_RDWR: both directions deliver what was queued then end of file, and
   both writers fail.  */
static int
case_rdwr (void)
{
  int sv[2];

  pair (sv);
  write_is (sv[0], "aaaaaaaa", 8, "write A to B");
  write_is (sv[1], "bbbbbbbb", 8, "write B to A");
  if (shutdown (sv[1], SHUT_RDWR) != 0)
    fail ("shutdown B SHUT_RDWR: expected 0, got -1 (%s)", strerror (errno));
  read_is (sv[1], "aaaaaaaa", 8, "read B queued data");
  read_eof (sv[1], "read B after queued data");
  read_is (sv[0], "bbbbbbbb", 8, "read A queued data");
  read_eof (sv[0], "read A after queued data");
  readable_is (sv[1], 1, "B after queue gone");
  readable_is (sv[0], 1, "A after queue gone");
  write_epipe (sv[0], "write A after SHUT_RDWR");
  write_epipe (sv[1], "write B after SHUT_RDWR");
  close (sv[0]);
  close (sv[1]);
  printf ("rdwr: queued data both ways then 0, both writers get EPIPE, both poll readable\n");
  return 0;
}

/* A writer blocked for room wakes with EPIPE when the other side shuts its
   read half.  */
static int
case_writer (void)
{
  int sv[2], st;
  char block[4096];
  ssize_t n;
  int total = 0;
  pid_t pid;

  pair (sv);
  memset (block, 'x', sizeof block);
  if (fcntl (sv[0], F_SETFL, O_NONBLOCK) < 0)
    fail ("fcntl A nonblock: %s", strerror (errno));
  while ((n = write (sv[0], block, sizeof block)) > 0)
    total += n;
  if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK)
    fail ("fill A: expected EAGAIN, got -1 errno %d (%s)", errno, strerror (errno));
  if (total == 0)
    fail ("fill A: expected some bytes queued, got 0");
  if (fcntl (sv[0], F_SETFL, 0) < 0)
    fail ("fcntl A blocking: %s", strerror (errno));

  pid = fork ();
  if (pid < 0)
    fail ("fork: %s", strerror (errno));
  if (pid == 0)
    {
      errno = 0;
      n = write (sv[0], "x", 1);
      if (n != -1 || errno != EPIPE)
	fail ("blocked writer: expected -1 EPIPE, got %zd errno %d (%s)",
	      n, errno, strerror (errno));
      _exit (0);
    }
  usleep (200000);
  if (waitpid (pid, &st, WNOHANG) != 0)
    fail ("blocked writer ended before shutdown (status %#x)", st);
  if (shutdown (sv[1], SHUT_RD) != 0)
    fail ("shutdown B SHUT_RD: expected 0, got -1 (%s)", strerror (errno));
  if (waitpid (pid, &st, 0) != pid)
    fail ("waiting for blocked writer: %s", strerror (errno));
  if (!WIFEXITED (st) || WEXITSTATUS (st) != 0)
    fail ("blocked writer did not wake with EPIPE (status %#x)", st);
  close (sv[0]);
  close (sv[1]);
  printf ("writer: %d bytes queued, blocked writer woke with EPIPE\n", total);
  return 0;
}

/* poll before data are sent, with data, after SHUT_RD, and after the data
   are gone.  */
static int
case_poll (void)
{
  int sv[2];

  pair (sv);
  readable_is (sv[1], 0, "B before any data");
  write_is (sv[0], "hello", 5, "write A to B");
  readable_is (sv[1], 1, "B with data");
  if (shutdown (sv[1], SHUT_RD) != 0)
    fail ("shutdown B SHUT_RD: expected 0, got -1 (%s)", strerror (errno));
  readable_is (sv[1], 1, "B with data after SHUT_RD");
  read_is (sv[1], "hello", 5, "read B data");
  readable_is (sv[1], 1, "B with empty queue after SHUT_RD");
  read_eof (sv[1], "read B at end");
  readable_is (sv[1], 1, "B after end of file read");
  close (sv[0]);
  close (sv[1]);
  printf ("poll: not readable before data, readable with data, after SHUT_RD and after data gone\n");
  return 0;
}

/* The same shutdown more than once, and SHUT_RDWR after SHUT_RD: the data
   still comes out and the reader is taken away only when the socket is
   freed.  */
static int
case_twice (void)
{
  int sv[2];

  pair (sv);
  write_is (sv[0], "aaaaaaaa", 8, "write A to B");
  if (shutdown (sv[1], SHUT_RD) != 0)
    fail ("first shutdown SHUT_RD: %s", strerror (errno));
  if (shutdown (sv[1], SHUT_RD) != 0)
    fail ("second shutdown SHUT_RD: %s", strerror (errno));
  if (shutdown (sv[1], SHUT_RDWR) != 0)
    fail ("shutdown SHUT_RDWR after SHUT_RD: %s", strerror (errno));
  read_is (sv[1], "aaaaaaaa", 8, "read B queued data after repeated shutdown");
  read_eof (sv[1], "read B after repeated shutdown");
  write_epipe (sv[0], "write A after repeated shutdown");
  write_epipe (sv[1], "write B after repeated shutdown");
  close (sv[0]);
  close (sv[1]);

  pair (sv);
  write_is (sv[0], "bbbbbbbb", 8, "write A to B again");
  write_is (sv[1], "cccccccc", 8, "write B to A again");
  if (shutdown (sv[1], SHUT_RDWR) != 0
      || shutdown (sv[1], SHUT_RDWR) != 0)
    fail ("twice SHUT_RDWR: %s", strerror (errno));
  read_is (sv[1], "bbbbbbbb", 8, "read B queued data after twice RDWR");
  read_eof (sv[1], "read B after twice RDWR");
  read_is (sv[0], "cccccccc", 8, "read A queued data after twice RDWR");
  read_eof (sv[0], "read A after twice RDWR");
  close (sv[0]);
  close (sv[1]);

  /* A fresh pair still works: the closed readers did not hurt the server.  */
  pair (sv);
  write_is (sv[0], "ok", 2, "write fresh pair");
  read_is (sv[1], "ok", 2, "read fresh pair");
  close (sv[0]);
  close (sv[1]);
  printf ("twice: repeated shutdown kept queued data, writer EPIPE, fresh pair works\n");
  return 0;
}

struct test_case
{
  const char *name;
  int (*fn) (void);
};

static const struct test_case cases[] =
{
  { "rd", case_rd },
  { "wr", case_wr },
  { "rdwr", case_rdwr },
  { "writer", case_writer },
  { "poll", case_poll },
  { "twice", case_twice },
  { NULL, NULL }
};

static void
on_alarm (int sig)
{
  (void) sig;
  _exit (124);
}

static int
run_case (const struct test_case *tc)
{
  pid_t pid;
  int st;

  fflush (stdout);
  pid = fork ();
  if (pid < 0)
    {
      printf ("case %s: fork failed: %s\n", tc->name, strerror (errno));
      return 0;
    }
  if (pid == 0)
    {
      struct sigaction act;

      memset (&act, 0, sizeof act);
      act.sa_handler = on_alarm;
      sigaction (SIGALRM, &act, 0);
      alarm (5);
      _exit (tc->fn ());
    }
  if (waitpid (pid, &st, 0) != pid)
    {
      printf ("case %s: wait failed: %s\n", tc->name, strerror (errno));
      return 0;
    }
  if (WIFSIGNALED (st))
    {
      printf ("case %s: killed by signal %d\n", tc->name, WTERMSIG (st));
      return 0;
    }
  if (!WIFEXITED (st) || WEXITSTATUS (st) != 0)
    {
      if (WIFEXITED (st) && WEXITSTATUS (st) == 124)
	printf ("case %s: did not end in 5 s\n", tc->name);
      else
	printf ("case %s: failed (exit %d)\n", tc->name,
		 WIFEXITED (st) ? WEXITSTATUS (st) : -1);
      return 0;
    }
  printf ("case %s: ok\n", tc->name);
  return 1;
}

int
main (int argc, char *argv[])
{
  int i, failed = 0, ran = 0;

  for (i = 0; cases[i].name; i++)
    {
      if (argc > 1 && strcmp (argv[1], cases[i].name) != 0)
	continue;
      ran++;
      if (!run_case (&cases[i]))
	failed++;
    }
  if (argc > 1 && ran == 0)
    {
      printf ("no such case: %s\n", argv[1]);
      return 2;
    }
  printf ("%d cases, %d failed\n", ran, failed);
  return failed ? 1 : 0;
}
