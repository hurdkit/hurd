/* Check whom a local socket names as its peer.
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

#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <err.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifndef SO_PEERCRED
/* The C library does not define it yet.  */
# define SO_PEERCRED 0x1022
struct ucred
{
  pid_t pid;
  uid_t uid;
  gid_t gid;
};
#endif

#define CHECK(expr) do { if ((expr) < 0) err (1, #expr); } while (0)

/* Exercise every endpoint even when the server lacks the option.  */
static int missing;

static void
check (int fd, pid_t pid, uid_t uid, gid_t gid)
{
  struct ucred c;
  socklen_t len = sizeof c;
  if (getsockopt (fd, SOL_SOCKET, SO_PEERCRED, &c, &len) < 0)
    {
      if (errno != ENOPROTOOPT)
	err (1, "getsockopt");
      warn ("getsockopt for uid %u gid %u", uid, gid);
      len = sizeof c.pid + 1;
      if (getsockopt (fd, SOL_SOCKET, SO_PEERCRED, &c, &len) != -1
	  || errno != ENOPROTOOPT)
	errx (1, "inconsistent short reply");
      ++missing;
      return;
    }
#ifdef __GNU__
  pid = 0;
#endif
  if (len != sizeof c)
    errx (1, "wrong credential length %u", (unsigned) len);
  if (c.pid != pid || c.uid != uid || c.gid != gid)
    errx (1, "got %d/%u/%u, expected %d/%u/%u",
	  c.pid, c.uid, c.gid, pid, uid, gid);

  unsigned char buf[sizeof c];
  memset (buf, 0xa5, sizeof buf);
  len = sizeof c.pid + 1;
  CHECK (getsockopt (fd, SOL_SOCKET, SO_PEERCRED, buf, &len));
  if (len != sizeof c.pid + 1 || memcmp (buf, &c, len) || buf[len] != 0xa5)
    errx (1, "incorrect short credential reply");
  if (setsockopt (fd, SOL_SOCKET, SO_PEERCRED, &c, sizeof c) != -1
      || errno != ENOPROTOOPT)
    errx (1, "SO_PEERCRED should be read-only");
}

static void
pair (int type)
{
  int fd[2];
  CHECK (socketpair (AF_UNIX, type, 0, fd));
  check (fd[0], getpid (), geteuid (), getegid ());
  check (fd[1], getpid (), geteuid (), getegid ());
  CHECK (close (fd[0]));
  check (fd[1], getpid (), geteuid (), getegid ());
  CHECK (close (fd[1]));
}

/* Send FD, or receive one if FD is negative.  */
static int
transfer (int channel, int fd)
{
  union { struct cmsghdr align; char data[CMSG_SPACE (sizeof fd)]; } u = {0};
  char byte = 0;
  struct iovec iov = { &byte, 1 };
  struct msghdr msg = { .msg_iov = &iov, .msg_iovlen = 1,
			.msg_control = u.data, .msg_controllen = sizeof u.data };
  struct cmsghdr *h;
  if (fd >= 0)
    {
      h = CMSG_FIRSTHDR (&msg);
      h->cmsg_level = SOL_SOCKET;
      h->cmsg_type = SCM_RIGHTS;
      h->cmsg_len = CMSG_LEN (sizeof fd);
      memcpy (CMSG_DATA (h), &fd, sizeof fd);
      if (sendmsg (channel, &msg, 0) != 1)
	err (1, "sendmsg");
    }
  else
    {
      if (recvmsg (channel, &msg, 0) != 1)
	err (1, "recvmsg");
      h = CMSG_FIRSTHDR (&msg);
      if (!h || h->cmsg_level != SOL_SOCKET || h->cmsg_type != SCM_RIGHTS
	  || h->cmsg_len != CMSG_LEN (sizeof fd) || msg.msg_flags & MSG_CTRUNC)
	errx (1, "missing descriptor");
      memcpy (&fd, CMSG_DATA (h), sizeof fd);
    }
  return fd;
}

static int
stream (void)
{
  int fd = socket (AF_UNIX, SOCK_STREAM, 0);
  CHECK (fd);
  return fd;
}

enum when { BEFORE_DROP, AFTER_DROP, PASSED, DROP_AFTER_CONNECT };

static void
connection (int listener, struct sockaddr_un *addr, enum when how)
{
  int channel[2];
  CHECK (socketpair (AF_UNIX, SOCK_STREAM, 0, channel));
  pid_t parent = getpid ();
  gid_t group = getegid ();
  pid_t child = fork ();
  CHECK (child);
  if (!child)
    {
      CHECK (close (listener));
      CHECK (close (channel[0]));
      int fd = how == BEFORE_DROP || how == DROP_AFTER_CONNECT ? stream () : -1;
      if (how != DROP_AFTER_CONNECT)
	{
	  CHECK (setgid (1001));
	  CHECK (setuid (1000));
	}
      if (how == AFTER_DROP)
	fd = stream ();
      if (how == PASSED)
	fd = transfer (channel[1], -1);
      CHECK (connect (fd, (struct sockaddr *) addr, sizeof *addr));
      if (how == DROP_AFTER_CONNECT)
	{
	  CHECK (setgid (1001));
	  CHECK (setuid (1000));
	}
      missing = 0;
      check (fd, parent, 1002, group);
      _exit (missing ? 2 : 0);
    }
  CHECK (close (channel[1]));
  if (how == PASSED)
    CHECK (close (transfer (channel[0], stream ())));
  CHECK (close (channel[0]));

  /* The client has changed identity and closed its end before we ask.  */
  int status;
  CHECK (waitpid (child, &status, 0));
  if (!WIFEXITED (status) || (WEXITSTATUS (status) && WEXITSTATUS (status) != 2))
    errx (1, "client failed in case %d", how);
  if (WEXITSTATUS (status) == 2)
    ++missing;
  int fd = accept (listener, NULL, NULL);
  CHECK (fd);
  if (how == DROP_AFTER_CONNECT)
    check (fd, child, 0, group);
  else
    check (fd, child, 1000, 1001);
  CHECK (close (fd));
  printf ("connection %d checked\n", how);
}

int
main (void)
{
  int fd = socket (AF_UNIX, SOCK_DGRAM, 0);
  CHECK (fd);
  check (fd, 0, -1, -1);
  CHECK (close (fd));
  pair (SOCK_STREAM);
  pair (SOCK_DGRAM);
  int listener = stream ();
  check (listener, 0, -1, -1);
  char dir[] = "/tmp/peercred-XXXXXX";
  if (!mkdtemp (dir))
    err (1, "mkdtemp");
  CHECK (chmod (dir, 0755));
  struct sockaddr_un addr = { .sun_family = AF_UNIX };
  snprintf (addr.sun_path, sizeof addr.sun_path, "%s/s", dir);
  umask (0);
  CHECK (bind (listener, (struct sockaddr *) &addr, sizeof addr));
  uid_t owner = geteuid ();
  if (owner == 0)
    CHECK (seteuid (1002));
  CHECK (listen (listener, 4));
  if (owner == 0)
    CHECK (seteuid (0));
  check (listener, getpid (), owner == 0 ? 1002 : owner, getegid ());
  if (geteuid () != 0)
    puts ("SKIP changing identity requires root");
  else
    for (enum when how = BEFORE_DROP; how <= DROP_AFTER_CONNECT; ++how)
      connection (listener, &addr, how);
  CHECK (close (listener));
  if (missing)
    errx (1, "SO_PEERCRED missing on %d checks", missing);
  puts ("peer credentials passed");
  return 0;
}
