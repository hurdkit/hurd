/* Local stream sockets: what a server and its clients see.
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

/* connq [CASE] runs one case or all of them.  Each runs in a process of its
   own, with a time limit, and prints what it saw.  The sockets are made in
   the current directory.  Exit status 1 when a case failed.  */

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static struct sockaddr_un addr;

static int
listener (int backlog, int nonblock)
{
  int s;

  unlink (addr.sun_path);
  s = socket (AF_UNIX, SOCK_STREAM, 0);
  if (s < 0 || bind (s, (struct sockaddr *) &addr, sizeof addr)
      || listen (s, backlog)
      || (nonblock && fcntl (s, F_SETFL, O_NONBLOCK)))
    {
      perror ("listener");
      _exit (2);
    }
  return s;
}

/* A client which connects, then stays until the server closes its end.  */
static void
client (void)
{
  if (fork () == 0)
    {
      int t = socket (AF_UNIX, SOCK_STREAM, 0);
      char byte;

      if (connect (t, (struct sockaddr *) &addr, sizeof addr) == 0)
        (void) !read (t, &byte, 1);
      _exit (0);
    }
}

static void
interrupted (int sig)
{
}

static void
on_alarm (void)
{
  struct sigaction act;

  memset (&act, 0, sizeof act);
  act.sa_handler = interrupted;	/* Without SA_RESTART.  */
  sigaction (SIGALRM, &act, 0);
}

static double
now (void)
{
  struct timespec t;

  clock_gettime (CLOCK_MONOTONIC, &t);
  return t.tv_sec + t.tv_nsec / 1e9;
}

/* Accept up to WANTED clients with a blocking accept, 5 s for each.  */
static int
accept_blocking (int s, int wanted)
{
  int got;

  on_alarm ();
  for (got = 0; got < wanted; got++)
    {
      int t;

      alarm (5);
      t = accept (s, 0, 0);
      alarm (0);
      if (t < 0)
        break;
      close (t);
    }
  printf ("accepted %d of %d", got, wanted);
  return got == wanted;
}

/* The same with poll and a non-blocking accept, for 5 s altogether.  */
static int
accept_polling (int s, int wanted)
{
  int got = 0, again = 0, other = 0, last = 0;
  double end = now () + 5;

  while (got < wanted && now () < end)
    {
      struct pollfd p = { s, POLLIN, 0 };

      if (poll (&p, 1, 100) > 0)
        {
          int t = accept (s, 0, 0);

          if (t >= 0)
            {
              got++;
              close (t);
            }
          else if (errno == EAGAIN || errno == EWOULDBLOCK)
            again++;
          else
            {
              other++;
              last = errno;
            }
        }
    }
  printf ("accepted %d of %d; would block %d times, other errors %d",
          got, wanted, again, other);
  if (other)
    printf (" (%s, %#x)", strerror (last), last);
  /* After a poll which said ready, accept has a connection.  */
  return got == wanted && !again && !other;
}

static int
full_blocking (void)
{
  int s = listener (1, 0);

  for (int i = 0; i < 6; i++)
    client ();
  sleep (2);
  return accept_blocking (s, 6);
}

static int
full_polling (void)
{
  int s = listener (1, 1);

  for (int i = 0; i < 6; i++)
    client ();
  sleep (2);
  return accept_polling (s, 6);
}

static int
backlog0_blocking (void)
{
  int s = listener (0, 0);

  client ();
  sleep (1);
  return accept_blocking (s, 1);
}

static int
backlog0_polling (void)
{
  int s = listener (0, 1);

  client ();
  sleep (1);
  return accept_polling (s, 1);
}

static int
backlog0_three_polling (void)
{
  int s = listener (0, 1);

  for (int i = 0; i < 3; i++)
    client ();
  sleep (1);
  return accept_polling (s, 3);
}

/* A backlog of 5 and two dozen clients, which are all there
   before the server comes to accept.  */
static int
backlog5_blocking (void)
{
  int s = listener (5, 0);

  for (int i = 0; i < 24; i++)
    client ();
  sleep (1);
  return accept_blocking (s, 24);
}

static int
backlog5_polling (void)
{
  int s = listener (5, 1);

  for (int i = 0; i < 24; i++)
    client ();
  sleep (1);
  return accept_polling (s, 24);
}

/* A larger backlog lets waiting connects in, with nobody in accept.  */
static int
raised_backlog (void)
{
  int s = listener (0, 0), told[2], before, after;
  char bytes[8];

  if (pipe (told) || fcntl (told[0], F_SETFL, O_NONBLOCK))
    return 0;
  for (int i = 0; i < 4; i++)
    if (fork () == 0)
      {
        int t = socket (AF_UNIX, SOCK_STREAM, 0);
        char byte = 0;

        if (connect (t, (struct sockaddr *) &addr, sizeof addr) == 0
            && write (told[1], &byte, 1) == 1)
          (void) !read (t, &byte, 1);
        _exit (0);
      }
  sleep (1);
  before = read (told[0], bytes, sizeof bytes);
  if (before < 0)
    before = 0;
  if (listen (s, 5))
    return 0;
  sleep (1);
  after = read (told[0], bytes, sizeof bytes);
  if (after < 0)
    after = 0;
  printf ("%d connects were done, %d after listen (5)", before, before + after);
  return before + after == 4;
}

/* What connect says while nobody is in accept.  */
static int
backlog0_nobody_accepts (void)
{
  int got[2];

  listener (0, 0);
  for (int i = 0; i < 2; i++)
    {
      int t = socket (AF_UNIX, SOCK_STREAM, 0), err;

      fcntl (t, F_SETFL, O_NONBLOCK);
      err = connect (t, (struct sockaddr *) &addr, sizeof addr) ? errno : 0;
      got[i] = err;
      printf ("%sconnect %d: %s", i ? "; " : "", i + 1,
              err ? strerror (err) : "ok");
    }
  return !got[0] && got[1] == EAGAIN;
}

static int
empty_queue (void)
{
  int s = listener (4, 1);
  struct pollfd p = { s, POLLIN, 0 };
  int ready = poll (&p, 1, 0), t = accept (s, 0, 0), err = t < 0 ? errno : 0;
  int then = 0;

  printf ("nothing queued: ready %d, accept: %s; ", ready,
          err ? strerror (err) : "ok");
  t = socket (AF_UNIX, SOCK_STREAM, 0);
  if (connect (t, (struct sockaddr *) &addr, sizeof addr))
    printf ("connect: %s", strerror (errno));
  else
    printf ("after a connect: ready %d", then = poll (&p, 1, 0));
  return !ready && err == EAGAIN && then == 1;
}

/* One of the waiting connects is interrupted: the others still get in.  */
static int
interrupted_connect (void)
{
  int s = listener (0, 0);

  client ();
  sleep (1);
  if (fork () == 0)
    {
      int t = socket (AF_UNIX, SOCK_STREAM, 0);

      on_alarm ();
      alarm (2);
      _exit (connect (t, (struct sockaddr *) &addr, sizeof addr) ? 1 : 0);
    }
  sleep (1);
  client ();
  sleep (3);
  return accept_blocking (s, 2);
}

/* Many clients at once, again and again.  */
static int
storm (void)
{
  int s = listener (64, 1), got = 0, again = 0, other = 0, last = 0, done = 0;

  for (int c = 0; c < 16; c++)
    if (fork () == 0)
      {
        for (int i = 0; i < 200; i++)
          {
            int t = socket (AF_UNIX, SOCK_STREAM, 0);
            char byte;

            if (connect (t, (struct sockaddr *) &addr, sizeof addr) == 0)
              (void) !read (t, &byte, 1);
            close (t);
          }
        _exit (0);
      }
  while (done < 16)
    {
      struct pollfd p = { s, POLLIN, 0 };

      if (poll (&p, 1, 100) > 0)
        {
          int t = accept (s, 0, 0);

          if (t >= 0)
            {
              got++;
              close (t);
            }
          else if (errno == EAGAIN || errno == EWOULDBLOCK)
            again++;
          else
            {
              other++;
              last = errno;
            }
        }
      while (waitpid (-1, 0, WNOHANG) > 0)
        done++;
    }
  printf ("accepted %d; would block %d times, other errors %d", got, again,
          other);
  if (other)
    printf (" (%s, %#x)", strerror (last), last);
  return got == 3200 && !other;
}

/* Non-blocking accept called over and over, without asking select first,
   while 24 clients connect again and again, for 5 s.  All it may say is that
   it has a connection or would block.  */
static int
spin (int backlog)
{
  int s = listener (backlog, 1), got = 0, again = 0, timed_out = 0;
  int other = 0, last = 0;
  double end;

  for (int c = 0; c < 24; c++)
    if (fork () == 0)
      for (;;)
        {
          int t = socket (AF_UNIX, SOCK_STREAM, 0);
          char byte;

          if (connect (t, (struct sockaddr *) &addr, sizeof addr) == 0)
            (void) !read (t, &byte, 1);
          close (t);
        }
  for (end = now () + 5; now () < end; )
    {
      int t = accept (s, 0, 0);

      if (t >= 0)
        {
          got++;
          close (t);
        }
      else if (errno == EAGAIN || errno == EWOULDBLOCK)
        again++;
      else if (errno == ETIMEDOUT)
        timed_out++;
      else
        {
          other++;
          last = errno;
        }
    }
  printf ("accepted %d, would block %d, ETIMEDOUT %d, other errors %d", got,
          again, timed_out, other);
  if (other)
    printf (" (%s, %#x)", strerror (last), last);
  /* Clients which go on connecting have to go on being served.  */
  return got >= 100 && !timed_out && !other;
}

/* A backlog of 5.  */
static int
spin_full (void)
{
  return spin (5);
}

/* A queue which is never full.  */
static int
spin_roomy (void)
{
  return spin (128);
}

/* A server which holds a queue of five, with ten more clients waiting for a
   place, and then gives up without accepting: it closes its socket, or it
   exits.  Every client has to hear of it: a waiting connect fails, and one
   which was queued reads the end or an error.  */
static int
server_gone (int closes)
{
  int ready[2], leave[2], report[2];
  int refused = 0, ended = 0, odd = 0, got;
  char byte;
  double end;

  if (pipe (ready) || pipe (leave) || pipe (report))
    return 0;
  if (fork () == 0)
    {
      int s = listener (4, 0);

      (void) !write (ready[1], "", 1);
      (void) !read (leave[0], &byte, 1);
      if (closes)
        {
          close (s);
          sleep (30);
        }
      _exit (0);
    }
  /* The clients have no descriptor of the listening socket.  */
  (void) !read (ready[0], &byte, 1);
  for (int i = 0; i < 15; i++)
    if (fork () == 0)
      {
        int t = socket (AF_UNIX, SOCK_STREAM, 0);

        if (connect (t, (struct sockaddr *) &addr, sizeof addr))
          byte = errno == ECONNREFUSED ? 'r' : 'o';
        else
          {
            ssize_t n = read (t, &byte, 1);

            byte = n == 0 || (n < 0 && errno == ECONNRESET) ? 'z' : 'o';
          }
        (void) !write (report[1], &byte, 1);
        _exit (0);
      }
  sleep (2);
  (void) !write (leave[1], "", 1);
  fcntl (report[0], F_SETFL, O_NONBLOCK);
  for (end = now () + 5; refused + ended + odd < 15 && now () < end; )
    if ((got = read (report[0], &byte, 1)) == 1)
      {
        refused += byte == 'r';
        ended += byte == 'z';
        odd += byte == 'o';
      }
    else
      usleep (10000);
  printf ("15 clients: %d refused, %d ended, %d otherwise, %d hear nothing",
          refused, ended, odd, 15 - refused - ended - odd);
  return refused == 10 && ended == 5;
}

/* A server which is killed while it sits in accept, and clients which come
   afterwards.  Each has to hear of it.  */
static int
server_killed_in_accept (void)
{
  int report[2], refused = 0, ended = 0, odd = 0, got;
  pid_t server;
  char byte;
  double end;
  int s = listener (4, 0);

  server = fork ();
  if (server == 0)
    {
      accept (s, 0, 0);
      _exit (0);
    }
  close (s);
  sleep (1);
  kill (server, SIGKILL);
  waitpid (server, 0, 0);
  sleep (1);
  if (pipe (report))
    return 0;
  for (int i = 0; i < 8; i++)
    if (fork () == 0)
      {
        int t = socket (AF_UNIX, SOCK_STREAM, 0);

        if (connect (t, (struct sockaddr *) &addr, sizeof addr))
          byte = errno == ECONNREFUSED ? 'r' : 'o';
        else
          {
            ssize_t n = read (t, &byte, 1);

            byte = n == 0 || (n < 0 && errno == ECONNRESET) ? 'z' : 'o';
          }
        (void) !write (report[1], &byte, 1);
        _exit (0);
      }
  fcntl (report[0], F_SETFL, O_NONBLOCK);
  for (end = now () + 5; refused + ended + odd < 8 && now () < end; )
    if ((got = read (report[0], &byte, 1)) == 1)
      {
        refused += byte == 'r';
        ended += byte == 'z';
        odd += byte == 'o';
      }
    else
      usleep (10000);
  printf ("8 clients: %d refused, %d ended, %d otherwise, %d hear nothing",
          refused, ended, odd, 8 - refused - ended - odd);
  return refused + ended == 8;
}

/* A client which connects while the server closes its socket.  Whether the
   connect fails or not, it may not be told on a second try that it is
   connected when the first said that it was not.  The second try goes to
   another server: the first socket is gone, and a connect to it is refused
   before the client's socket is looked at.  This meets the moment only when
   connect takes long.  */
static int
closed_during_connect (void)
{
  int s = listener (4, 0), report[2], got;
  struct sockaddr_un other = addr;
  int s2 = socket (AF_UNIX, SOCK_STREAM, 0);
  char byte = 0;
  double end;

  strcpy (other.sun_path, "connq2.sock");
  unlink (other.sun_path);
  if (s2 < 0 || bind (s2, (struct sockaddr *) &other, sizeof other)
      || listen (s2, 4) || pipe (report))
    return 0;
  if (fork () == 0)
    {
      int t = socket (AF_UNIX, SOCK_STREAM, 0);

      close (s);
      close (s2);
      if (connect (t, (struct sockaddr *) &addr, sizeof addr))
        {
          int first = errno;

          if (connect (t, (struct sockaddr *) &other, sizeof other) == 0)
            byte = first == ECONNREFUSED ? 'r' : 'o';
          else
            byte = errno == EISCONN ? 'i' : 'o';
        }
      else
        {
          ssize_t n = read (t, &byte, 1);

          byte = n == 0 || (n < 0 && errno == ECONNRESET) ? 'z' : 'o';
        }
      (void) !write (report[1], &byte, 1);
      _exit (0);
    }
  usleep (500000);
  close (s);
  fcntl (report[0], F_SETFL, O_NONBLOCK);
  byte = 0;
  for (end = now () + 8; (got = read (report[0], &byte, 1)) != 1 && now () < end; )
    usleep (10000);
  if (got != 1)
    printf ("the client hears nothing");
  else
    printf ("the client: %s",
            byte == 'z' ? "connected, then the end of the stream"
            : byte == 'r' ? "refused, and connected elsewhere on a second try"
            : byte == 'i' ? "refused, then told that it is connected"
            : "something else");
  return got == 1 && (byte == 'z' || byte == 'r');
}

static int
listener_closed (void)
{
  return server_gone (1);
}

static int
server_exits (void)
{
  return server_gone (0);
}

static const struct
{
  const char *name;
  int (*run) (void);
} cases[] = {
  { "empty-queue", empty_queue },
  { "backlog0-nobody-accepts", backlog0_nobody_accepts },
  { "backlog0-blocking", backlog0_blocking },
  { "backlog0-polling", backlog0_polling },
  { "backlog0-three-polling", backlog0_three_polling },
  { "full-blocking", full_blocking },
  { "backlog5-blocking", backlog5_blocking },
  { "backlog5-polling", backlog5_polling },
  { "raised-backlog", raised_backlog },
  { "full-polling", full_polling },
  { "interrupted-connect", interrupted_connect },
  { "storm", storm },
  { "spin-full", spin_full },
  { "spin-roomy", spin_roomy },
  { "closed-during-connect", closed_during_connect },
  { "listener-closed", listener_closed },
  { "server-exits", server_exits },
  { "server-killed-in-accept", server_killed_in_accept },
};

int
main (int argc, char **argv)
{
  int failed = 0;

  setvbuf (stdout, 0, _IOLBF, 0);
  addr.sun_family = AF_UNIX;
  strcpy (addr.sun_path, "connq.sock");
  for (unsigned c = 0; c < sizeof cases / sizeof cases[0]; c++)
    {
      pid_t pid;
      int status, left = 1200;

      if (argc > 1 && strcmp (argv[1], cases[c].name))
        continue;
      printf ("%-24s ", cases[c].name);
      fflush (stdout);
      pid = fork ();
      if (pid == 0)
        {
          int ok;

          setpgid (0, 0);
          ok = cases[c].run ();
          printf (ok ? ": ok\n" : ": FAIL\n");
          fflush (stdout);
          _exit (!ok);
        }
      setpgid (pid, pid);
      while (waitpid (pid, &status, WNOHANG) == 0 && left > 0)
        {
          usleep (100000);
          left--;
        }
      /* The clients too.  */
      kill (-pid, SIGKILL);
      if (left == 0)
        {
          waitpid (pid, &status, 0);
          printf ("no end in 120 s: FAIL\n");
          failed = 1;
        }
      else if (!WIFEXITED (status) || WEXITSTATUS (status))
        failed = 1;
    }
  return failed;
}
