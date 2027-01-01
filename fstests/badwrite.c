/* badwrite: give servers data which cannot be read.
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

/* badwrite [CASE]...
   badwrite system [CASE]...

   A program maps 64 KiB of an empty file and gives that memory to write,
   to sendmsg and to a terminal: the memory cannot be read.  Linux answers
   EFAULT.  A server must answer an error, or take some of the bytes before
   the first one which cannot be read, and it must go on serving afterwards:
   what the other end reads is "hello" and nothing else, not an end of file,
   not an empty datagram, not half of the bad data.  A control message is
   sent before the bad data: the receiver must not get the descriptor of
   it alone.

   A fault like this could end the server which meets it, so every case
   runs against a server of its own: an ext2fs on an image in its own
   directory, and below that directory servers/socket/1 and /2 with a
   pflocal and a pfinet, into which the test chroots for the cases which
   use them.  The cases random and storeio start the translator of that
   name on a new node; the tun case writes to the tunnel device of the
   private pfinet.  The cases tty and null use a terminal and /dev/null of
   the system.

   With "system" the cases run against the servers of the system as they
   are: the file case in the current directory.  Run as the superuser.

   Cases: file null pipe stream dgram seqpack fifo tcp udp control addr tty
   random storeio tun
   Exit status 1 if a case failed.  */

#include <arpa/inet.h>
#include <errno.h>
#include <error.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/uio.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>
#include <hurd.h>
#include <hurd/fd.h>
#include <hurd/socket.h>

#define PAGE 4096
#define BIG (64 * 1024)
#define LIMIT 20		/* seconds a case may take */
#define SNDBUF (128 * 1024)	/* room for a datagram of 64 KiB and more */

static char *unread_map;	/* BIG bytes of an empty file: none readable */
static char *page_map;		/* BIG bytes of a one-page file */
static char page_fill[PAGE];	/* what that page holds */
static const char *current = "badwrite";	/* the case being run */
static int trace;		/* say when a case starts */
static int sys_mode;		/* run against the servers of the system */
static char dir[] = "/tmp/badwrite-XXXXXX";
static char volpath[sizeof dir + 16];	/* the private ext2fs, in the chroot */
static char imgpath[sizeof dir + 16];	/* the image of it */
static char sock1[sizeof dir + 32];	/* servers/socket/1, a pflocal */
static char sock2[sizeof dir + 32];	/* servers/socket/2, a pfinet */

/* The data given to a server: how much of it can be read, and where it
   starts.  PAGE_BASED chooses page_map instead of unread_map.  */
struct probe
{
  const char *name;
  int page_based;
  size_t off;
  size_t len;
  size_t readable;
};

static const struct probe probes[] = {
  { "4096 unreadable", 0, 0, 4096, 0 },
  { "4096 unreadable, not aligned", 0, 1, 4096, 0 },
  { "65536 unreadable", 0, 0, 65536, 0 },
  { "65536 unreadable, not aligned", 0, 1, 65536, 0 },
  { "65536, first page readable", 1, 0, 65536, 4096 },
  { "65536, first page readable, not aligned", 1, 1, 65536, 4095 },
  { "4096, first page readable, not aligned", 1, 1, 4096, 4095 },
};
#define NPROBES (sizeof probes / sizeof probes[0])

static const char *
probe_data (const struct probe *p)
{
  return (p->page_based ? page_map : unread_map) + p->off;
}

/* A case failed: say why, with the name of the case before it.  */
static int
wrong (const char *fmt, ...)
{
  va_list ap;

  printf ("%s: ", current);
  va_start (ap, fmt);
  vprintf (fmt, ap);
  va_end (ap);
  printf (": FAIL\n");
  fflush (stdout);
  return -1;
}

/* Read exactly LEN bytes and compare them with WANT.  RECORD is true for a
   socket which keeps message boundaries: one read is one message, and it
   must be exactly LEN bytes long. */
static int
read_exact (int fd, const void *want, size_t len, int record, const char *what)
{
  static char got[80 * 1024];
  size_t have = 0, i;
  ssize_t n;

  while (have < len)
    {
      n = read (fd, got + have, record ? sizeof got : len - have);
      if (n < 0)
	return wrong ("%s: read: %s", what, strerror (errno));
      if (n == 0)
	return wrong ("%s: end of file where %zu bytes were expected", what, len);
      have += n;
      if (record)
	break;
    }
  if (have != len)
    return wrong ("%s: %zu bytes came where %zu were expected", what, have, len);
  if (memcmp (got, want, len) != 0)
    {
      for (i = 0; i < len && got[i] == ((const char *) want)[i]; i++)
	;
      return wrong ("%s: the bytes differ at %zu: %#x where %#x was expected",
		  what, i, (unsigned char) got[i],
		  (unsigned char) ((const char *) want)[i]);
    }
  return 0;
}

/* Does a write of N bytes of PROBE look like the right answer: an error,
   or some of the bytes before the first one which cannot be read.  */
static int
right_answer (ssize_t n, const struct probe *p)
{
  if (n < 0)
    return 1;
  return n > 0 && (size_t) n <= p->readable;
}

/* Write the data of PROBE to WFD; then the other end must read "hello"
   after a good write and nothing else: the readable part of the bad data
   first, if the write said it took that much.  RECORD is for a socket
   which keeps message boundaries.  */
static int
one_probe (int wfd, int rfd, const struct probe *p, int record)
{
  ssize_t n;

  errno = 0;
  n = write (wfd, probe_data (p), p->len);
  if (! right_answer (n, p))
    return wrong ("%s: write gives %zd%s%s, of %zu bytes of which %zu can "
		"be read", p->name, n, n < 0 ? ", " : "",
		n < 0 ? strerror (errno) : "", p->len, p->readable);
  printf ("%s: %zd; ", p->name, n);

  if (n > 0 && read_exact (rfd, page_fill, n, record, p->name))
    return -1;

  {
    ssize_t w = write (wfd, "hello", 5);

    if (w != 5)
      return wrong ("%s: then a good write gives %zd: %s", p->name, w, strerror (errno));
  }
  if (read_exact (rfd, "hello", 5, record, p->name))
    return -1;
  printf ("hello\n");
  return 0;
}

/* Make a pair of descriptors: FD[1] writes and FD[0] reads.  */
typedef int (*pairmaker) (int fd[2]);

/* Run all the probes which give at most LIMIT bytes over a pair which
   MAKE makes, then check that a new pair still works.  RECORD is true for
   a socket which keeps message boundaries.  */
static int
pair_case (pairmaker make, int record, size_t limit)
{
  int fd[2], i;

  if (make (fd))
    return wrong ("cannot be made: %s", strerror (errno));
  for (i = 0; i < NPROBES; i++)
    if (probes[i].len <= limit && one_probe (fd[1], fd[0], &probes[i], record))
      return -1;
  close (fd[0]);
  close (fd[1]);

  if (make (fd))
    return wrong ("a new pair cannot be made: %s", strerror (errno));
  {
    ssize_t w = write (fd[1], "hello", 5);

    if (w != 5)
      return wrong ("a new pair: write gives %zd: %s", w, strerror (errno));
  }
  if (read_exact (fd[0], "hello", 5, record, "a new pair"))
    return -1;
  close (fd[0]);
  close (fd[1]);
  return 0;
}

static int
make_pipe (int fd[2])
{
  return pipe (fd);
}

static int
make_stream (int fd[2])
{
  return socketpair (AF_LOCAL, SOCK_STREAM, 0, fd);
}

static int
make_dgram (int fd[2])
{
  int size = SNDBUF;

  if (socketpair (AF_LOCAL, SOCK_DGRAM, 0, fd))
    return -1;
  if (setsockopt (fd[1], SOL_SOCKET, SO_SNDBUF, &size, sizeof size))
    return -1;
  return 0;
}

static int
make_seqpack (int fd[2])
{
  int size = SNDBUF;

  if (socketpair (AF_LOCAL, SOCK_SEQPACKET, 0, fd))
    return -1;
  if (setsockopt (fd[1], SOL_SOCKET, SO_SNDBUF, &size, sizeof size))
    return -1;
  return 0;
}

static int
make_fifo (int fd[2])
{
  unlink ("bw.fifo");
  if (mkfifo ("bw.fifo", 0600))
    return -1;
  fd[0] = open ("bw.fifo", O_RDWR);
  fd[1] = open ("bw.fifo", O_WRONLY);
  if (fd[0] < 0 || fd[1] < 0)
    return -1;
  return 0;
}

static int
make_tcp (int fd[2])
{
  struct sockaddr_in a = { .sin_family = AF_INET,
			   .sin_addr.s_addr = htonl (INADDR_LOOPBACK) };
  socklen_t l = sizeof a;
  int s = socket (AF_INET, SOCK_STREAM, 0);

  if (s < 0)
    return -1;
  if (bind (s, (struct sockaddr *) &a, l)
      || getsockname (s, (struct sockaddr *) &a, &l) || listen (s, 1))
    return -1;
  fd[1] = socket (AF_INET, SOCK_STREAM, 0);
  if (fd[1] < 0 || connect (fd[1], (struct sockaddr *) &a, l))
    return -1;
  fd[0] = accept (s, 0, 0);
  close (s);
  return fd[0] < 0 ? -1 : 0;
}

static int
make_udp (int fd[2])
{
  struct sockaddr_in a = { .sin_family = AF_INET,
			   .sin_addr.s_addr = htonl (INADDR_LOOPBACK) };
  socklen_t l = sizeof a;
  int s = socket (AF_INET, SOCK_DGRAM, 0);

  if (s < 0)
    return -1;
  if (bind (s, (struct sockaddr *) &a, l) || getsockname (s, (struct sockaddr *) &a, &l))
    return -1;
  fd[1] = socket (AF_INET, SOCK_DGRAM, 0);
  if (fd[1] < 0 || connect (fd[1], (struct sockaddr *) &a, l))
    return -1;
  fd[0] = s;
  return 0;
}

static int
make_tty (int fd[2])
{
  struct termios t;
  char *name;

  fd[0] = posix_openpt (O_RDWR | O_NOCTTY);
  if (fd[0] < 0)
    return -1;
  if (grantpt (fd[0]) || unlockpt (fd[0]))
    return -1;
  name = ptsname (fd[0]);
  if (name == NULL)
    return -1;
  fd[1] = open (name, O_RDWR | O_NOCTTY);
  if (fd[1] < 0)
    return -1;
  /* No line buffering and no echo: bytes pass both ways at once.  */
  if (tcgetattr (fd[1], &t) == 0)
    {
      cfmakeraw (&t);
      tcsetattr (fd[1], TCSANOW, &t);
    }
  return 0;
}

/* A pipe, a stream socket, a datagram socket, a record socket, a fifo, a
   TCP socket, a UDP socket.  The datagram cases write only what a datagram
   can hold: the 4096-byte probes; the rest is for a stream.  */
static int
case_pipe (void)
{
  return pair_case (make_pipe, 0, BIG);
}

static int
case_stream (void)
{
  return pair_case (make_stream, 0, BIG);
}

static int
case_dgram (void)
{
  return pair_case (make_dgram, 1, BIG);
}

static int
case_seqpack (void)
{
  return pair_case (make_seqpack, 1, BIG);
}

static int
case_fifo (void)
{
  int r = pair_case (make_fifo, 0, BIG);
  unlink ("bw.fifo");
  return r;
}

static int
case_tcp (void)
{
  return pair_case (make_tcp, 0, BIG);
}

static int
case_udp (void)
{
  return pair_case (make_udp, 1, PAGE);
}

/* The terminal: what is written to the slave goes through
   trivfs_S_io_write into the output queue, which the master reads; what is
   written to the master goes through pty_io_write into the input queue,
   which the slave reads.  Both have to take the data from the client.  */

/* A write to the slave whose later piece cannot be read keeps what it
   took in the output queue and counts it.  A reader which was already
   waiting at the master must wake up and get exactly those bytes: the
   write counts them, so the terminal has to start its output.  */
static int
tty_waiting_reader (int fd[2])
{
  const struct probe *p = &probes[4];	/* 65536, first page readable */
  struct { ssize_t len; int same; } r;
  struct pollfd pf;
  int ready[2], back[2];
  pid_t pid;
  ssize_t n;
  char c;

  if (pipe (ready) || pipe (back))
    return wrong ("pipe: %s", strerror (errno));
  pid = fork ();
  if (pid < 0)
    error (2, errno, "fork");
  if (pid == 0)
    {
      static char buf[PAGE + 16];

      c = 'x';
      write (ready[1], &c, 1);
      r.len = read (fd[0], buf, sizeof buf);
      r.same = r.len <= 0 || memcmp (buf, page_fill,
				     r.len <= (ssize_t) PAGE ? r.len : PAGE) == 0;
      _exit (write (back[1], &r, sizeof r) == sizeof r ? 0 : 1);
    }
  if (read (ready[0], &c, 1) != 1)
    return wrong ("the reader did not come to wait");
  usleep (100000);		/* it is in read at the master now */

  errno = 0;
  n = write (fd[1], probe_data (p), p->len);
  if (! right_answer (n, p))
    {
      kill (pid, SIGKILL);
      waitpid (pid, NULL, 0);
      return wrong ("%s: write gives %zd%s%s, of %zu bytes of which %zu can "
		    "be read", p->name, n, n < 0 ? ", " : "",
		    n < 0 ? strerror (errno) : "", p->len, p->readable);
    }
  printf ("%s, a reader waiting: %zd; ", p->name, n);

  if (n <= 0)
    {
      kill (pid, SIGKILL);
      waitpid (pid, NULL, 0);
      printf ("Error\n");
      return 0;
    }

  pf.fd = back[0];
  pf.events = POLLIN;
  pf.revents = 0;
  if (poll (&pf, 1, 5000) <= 0)
    {
      kill (pid, SIGKILL);
      waitpid (pid, NULL, 0);
      return wrong ("%s: the reader at the master got nothing in 5 s though "
		    "the write counted %zd bytes", p->name, n);
    }
  if (read (back[0], &r, sizeof r) != sizeof r)
    return wrong ("%s: the reader said nothing", p->name);
  if (r.len != n || ! r.same)
    return wrong ("%s: the reader got %zd bytes%s where the write counted "
		  "%zd", p->name, r.len, r.same ? "" : " (other than the "
		  "data)", n);
  if (waitpid (pid, NULL, 0) != pid)
    error (2, errno, "waitpid");
  printf ("the reader got them\n");
  return 0;
}

static int
case_tty (void)
{
  int fd[2], i;

  if (make_tty (fd))
    return wrong ("cannot be made: %s", strerror (errno));
  for (i = 0; i < NPROBES; i++)
    if (one_probe (fd[1], fd[0], &probes[i], 0))
      return -1;
  for (i = 0; i < NPROBES; i++)
    if (one_probe (fd[0], fd[1], &probes[i], 0))
      return -1;
  if (tty_waiting_reader (fd))
    return -1;
  close (fd[0]);
  close (fd[1]);
  return 0;
}

static int
case_null (void)
{
  int fd = open ("/dev/null", O_RDWR);
  ssize_t n;

  if (fd < 0)
    return wrong ("/dev/null: %s", strerror (errno));
  n = write (fd, probe_data (&probes[2]), probes[2].len);
  if (n != (ssize_t) probes[2].len)
    return wrong ("65536 to /dev/null gives %zd%s%s", n, n < 0 ? ", " : "",
		n < 0 ? strerror (errno) : "");
  close (fd);
  return 0;
}

/* The file system: what a refused write leaves of the file, and that the
   same descriptor and a new one still work.  Each probe gets a new file: the
   server knows nothing about its pages yet.  */
static int
case_file (void)
{
  char path[sizeof dir + 32];
  int fd, i;

  snprintf (path, sizeof path, "%s/bw.file", sys_mode ? "." : "/vol");

  for (i = 0; i < NPROBES; i++)
    {
      const struct probe *p = &probes[i];
      struct stat st;
      ssize_t n;

      fd = open (path, O_RDWR | O_CREAT | O_EXCL, 0600);
      if (fd < 0)
	return wrong ("%s: %s", path, strerror (errno));

      n = write (fd, probe_data (p), p->len);
      if (! right_answer (n, p))
	return wrong ("%s: write gives %zd%s%s, of %zu bytes of which %zu can "
		    "be read", p->name, n, n < 0 ? ", " : "",
		    n < 0 ? strerror (errno) : "", p->len, p->readable);

      if (fstat (fd, &st) != 0)
	return wrong ("%s: %s", path, strerror (errno));
      /* The file system makes the file longer before it copies the data, and
	 leaves it so.  Linux does not.  Say it, do not judge it here.  */
      printf ("%s: %zd, size %lld; ", p->name, n, (long long) st.st_size);

      if (n > 0)
	{
	  if (lseek (fd, 0, SEEK_SET) != 0)
	    return wrong ("%s: %s", path, strerror (errno));
	  if (read_exact (fd, page_fill, n, 0, p->name))
	    return -1;
	}

      /* The same descriptor still works.  */
      if (lseek (fd, 0, SEEK_SET) != 0)
	return wrong ("%s: %s", path, strerror (errno));
      n = write (fd, "hello", 5);
      if (n != 5)
	return wrong ("%s: then a good write gives %zd: %s", p->name, n,
		    strerror (errno));
      if (lseek (fd, 0, SEEK_SET) != 0)
	return wrong ("%s: %s", path, strerror (errno));
      if (read_exact (fd, "hello", 5, 0, p->name))
	return -1;
      printf ("hello\n");

      /* And a new descriptor on the same file.  */
      {
	int fd2 = open (path, O_RDWR);

	if (fd2 < 0)
	  return wrong ("%s: a new descriptor: %s", path, strerror (errno));
	n = write (fd2, "hello", 5);
	if (n != 5 || lseek (fd2, 0, SEEK_SET) != 0)
	  return wrong ("%s: a new descriptor: write gives %zd: %s", path, n,
		      strerror (errno));
	if (read_exact (fd2, "hello", 5, 0, "a new descriptor"))
	  return -1;
	close (fd2);
      }
      close (fd);
      if (unlink (path) != 0)
	return wrong ("unlink %s: %s", path, strerror (errno));
    }
  return 0;
}

/* A message with a descriptor and data which cannot be read.  The
   receiver must not get the descriptor, or an empty message of it,
   alone.  */
static int
control_probe (int wfd, int rfd, const struct probe *p, int pass)
{
  union { char space[CMSG_SPACE (sizeof (int))]; struct cmsghdr align; } u;
  struct iovec iov = { (void *) probe_data (p), p->len };
  struct msghdr m = { 0, 0, &iov, 1, &u, sizeof u, 0 };
  struct cmsghdr *c;
  ssize_t n;

  memset (&u, 0, sizeof u);
  c = CMSG_FIRSTHDR (&m);
  c->cmsg_level = SOL_SOCKET;
  c->cmsg_type = SCM_RIGHTS;
  c->cmsg_len = CMSG_LEN (sizeof (int));
  memcpy (CMSG_DATA (c), &pass, sizeof (int));

  errno = 0;
  n = sendmsg (wfd, &m, 0);
  if (! right_answer (n, p))
    return wrong ("%s: sendmsg with a descriptor gives %zd%s%s, of %zu bytes "
		"of which %zu can be read", p->name, n, n < 0 ? ", " : "",
		n < 0 ? strerror (errno) : "", p->len, p->readable);
  printf ("%s: %zd; ", p->name, n);

  if (n > 0)
    {
      /* It took that much: the receiver gets those bytes and the descriptor,
	 but not one without the other.  */
      static char buf[80 * 1024];
      struct cmsghdr *rc;
      struct iovec riov = { buf, sizeof buf };
      struct msghdr rm = { 0, 0, &riov, 1, &u, sizeof u, 0 };
      ssize_t sent = n;

      memset (&u, 0, sizeof u);
      n = recvmsg (rfd, &rm, 0);
      rc = n >= 0 ? CMSG_FIRSTHDR (&rm) : 0;
      if (n != sent || rc == 0)
	return wrong ("%s: the receiver gets %zd bytes and %s descriptor, not "
		      "%zd and one", p->name, n, rc ? "a" : "no", sent);
    }
  else
    {
      /* Nothing of it may be there: no message, no descriptor.  */
      char c2;
      struct iovec riov = { &c2, 1 };
      struct msghdr rm = { 0, 0, &riov, 1, &u, sizeof u, 0 };

      memset (&u, 0, sizeof u);
      errno = 0;
      n = recvmsg (rfd, &rm, MSG_DONTWAIT);
      if (n != -1 || errno != EAGAIN)
	return wrong ("%s: the receiver gets %zd%s%s where there should be "
		    "nothing", p->name, n, n < 0 ? ", " : "",
		    n < 0 ? strerror (errno) : "");
    }

  /* The same socket still carries a good message without control.  */
  {
    ssize_t w = write (wfd, "hello", 5);

    if (w != 5)
      return wrong ("%s: then a good write gives %zd: %s", p->name, w,
		  strerror (errno));
  }
  {
    static char buf[80 * 1024];
    struct cmsghdr *rc;
    struct iovec riov = { buf, sizeof buf };
    struct msghdr rm = { 0, 0, &riov, 1, &u, sizeof u, 0 };

    memset (&u, 0, sizeof u);
    n = recvmsg (rfd, &rm, 0);
    rc = n >= 0 ? CMSG_FIRSTHDR (&rm) : 0;
    if (n != 5 || memcmp (buf, "hello", 5) != 0 || rc != 0)
      return wrong ("%s: then the receiver gets %zd%s%s%s", p->name, n,
		  rc ? " and a descriptor" : "", n >= 0 ? "" : ", ",
		  n >= 0 ? "" : strerror (errno));
  }
  printf ("hello\n");
  return 0;
}

static int
control_case (pairmaker make)
{
  int fd[2], pass, i;

  pass = open ("bw.ctl", O_RDWR | O_CREAT | O_TRUNC, 0600);
  if (pass < 0)
    return wrong ("bw.ctl: %s", strerror (errno));
  if (make (fd))
    return wrong ("cannot be made: %s", strerror (errno));
  for (i = 0; i < NPROBES; i++)
    if (control_probe (fd[1], fd[0], &probes[i], pass))
      return -1;
  close (fd[0]);
  close (fd[1]);
  close (pass);
  unlink ("bw.ctl");
  return 0;
}

static int
case_control (void)
{
  if (control_case (make_stream))
    return -1;
  return control_case (make_dgram);
}

/* A socket address in memory which cannot be read, given to the network
   server as bind and connect give theirs.  The answer must be an error, and
   the server must go on serving.  */
static int
case_addr (void)
{
  struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = 0,
			   .sin_addr.s_addr = htonl (INADDR_LOOPBACK) };
  mach_port_t aport;
  int s, i;
  error_t err;

  s = socket (AF_INET, SOCK_DGRAM, 0);
  if (s < 0)
    return wrong ("socket: %s", strerror (errno));

  for (i = 0; i < NPROBES; i++)
    {
      const struct probe *p = &probes[i];

      /* A small address goes in the message itself, and the copy of it is
	 made in the client's side before the server sees any.  */
      if (p->len <= 2048)
	continue;

      err = HURD_DPORT_USE (s, __socket_create_address (port, AF_INET,
							probe_data (p), p->len,
							&aport));
      if (err == 0)
	{
	  mach_port_deallocate (mach_task_self (), aport);
	  return wrong ("%s: an address port is made of it", p->name);
	}
      printf ("%s: error %s (%d)\n", p->name, strerror (err), (int) err);
    }

  err = HURD_DPORT_USE (s, __socket_create_address (port, AF_INET,
						    (char *) &a, sizeof a,
						    &aport));
  if (err)
    return wrong ("a good address: error %d", err);
  mach_port_deallocate (mach_task_self (), aport);
  close (s);
  printf ("a good address\n");
  return 0;
}

/* Run ARGV and wait for it; return its status.  */
static int
run (char *const argv[])
{
  pid_t pid = fork ();
  int status;

  if (pid < 0)
    error (2, errno, "fork");
  if (pid == 0)
    {
      execvp (argv[0], argv);
      _exit (127);
    }
  if (waitpid (pid, &status, 0) != pid)
    error (2, errno, "waitpid");
  return ! WIFEXITED (status) || WEXITSTATUS (status) != 0;
}

/* Start SERVER, whose arguments end with a null pointer, on a new node; give
   it the probes of at most MOST bytes at OFFSET, and after each of them a
   good write.  READS says what can be read then: -1 nothing, 0 something, 1
   what was written.  */
static int
translator_case (char *const server[], size_t most, off_t offset, int reads)
{
  char node[sizeof dir + 32], *argv[8] = { "settrans", "-ac", node };
  char *gone[] = { "settrans", "-fg", node, NULL };
  int fd, i;
  const char *name = strrchr (server[0], '/');

  /* Each server gets a node of its own: the node of a case which is killed
     at the limit would still have its translator, and the settrans of the
     next case on it would wait for it.  */
  name = name ? name + 1 : server[0];
  snprintf (node, sizeof node, "%s/bw.node.%s", sys_mode ? "." : dir, name);
  for (i = 0; server[i]; i++)
    argv[3 + i] = server[i];
  argv[3 + i] = NULL;
  if (run (argv))
    return wrong ("%s cannot be started", server[0]);
  fd = open (node, reads < 0 ? O_WRONLY : O_RDWR);
  if (fd < 0)
    return wrong ("%s: %s", node, strerror (errno));

  for (i = 0; i < NPROBES; i++)
    {
      const struct probe *p = &probes[i];
      char got[5];
      char *was = NULL;
      ssize_t n;

      if (p->len > most)
	continue;
      if (reads && p->readable > 0)
	{
	  /* What the store holds before the write, to compare with what it
	     holds after.  */
	  was = malloc (p->readable);
	  if (was == NULL)
	    error (2, errno, "malloc");
	  if (pread (fd, was, p->readable, offset) != (ssize_t) p->readable)
	    return wrong ("%s: the store does not give %zu bytes back",
			  p->name, p->readable);
	}
      errno = 0;
      n = pwrite (fd, probe_data (p), p->len, offset);
      if (! right_answer (n, p))
	return wrong ("%s: write gives %zd%s%s, of %zu bytes of which %zu can "
		      "be read", p->name, n, n < 0 ? ", " : "",
		      n < 0 ? strerror (errno) : "", p->len, p->readable);
      printf ("%s: %zd; ", p->name, n);

      if (reads && p->readable > 0)
	{
	  /* The count and what the store holds must fit: the bytes the
	     write counted are the data, and what it did not count is what
	     was there before.  */
	  size_t count = n > 0 ? (size_t) n : 0;
	  char *now = malloc (p->readable);

	  if (now == NULL)
	    error (2, errno, "malloc");
	  if (pread (fd, now, p->readable, offset) != (ssize_t) p->readable)
	    return wrong ("%s: the store does not give %zu bytes back",
			  p->name, p->readable);
	  if (count > 0 && memcmp (now, probe_data (p), count) != 0)
	    return wrong ("%s: %zu bytes counted but the store does not hold "
			  "them", p->name, count);
	  if (memcmp (now + count, was + count, p->readable - count) != 0)
	    return wrong ("%s: the write gives %zd but the store holds other "
			  "bytes than before after the %zu counted",
			  p->name, n, count);
	  free (now);
	  free (was);
	}

      n = pwrite (fd, "hello", 5, offset);
      if (n != 5)
	return wrong ("%s: then a good write gives %zd: %s", p->name, n,
		      strerror (errno));
      if (reads >= 0)
	{
	  n = pread (fd, got, 5, offset);
	  if (n != 5)
	    return wrong ("%s: then a read gives %zd: %s", p->name, n,
			  strerror (errno));
	  if (reads && memcmp (got, "hello", 5) != 0)
	    return wrong ("%s: then a read gives something else", p->name);
	}
      printf ("hello\n");
    }
  close (fd);
  if (run (gone) || unlink (node) != 0)
    return wrong ("%s: cannot be taken away", node);
  return 0;
}

static int
case_random (void)
{
  char *server[] = { "/hurd/random", NULL };

  return translator_case (server, BIG, 0, 0);
}

/* The memory of a process as a store.  Its blocks are pages, and storeio
   keeps a block of which only a part is written in a buffer.  */
static int
case_storeio (void)
{
  char *server[] = { "/hurd/storeio", "-T", "task", NULL, NULL };
  char *pages, number[16];
  pid_t pid;
  int r;

  pages = mmap (0, 2 * PAGE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON,
		-1, 0);
  if (pages == MAP_FAILED)
    return wrong ("mmap: %s", strerror (errno));
  memset (pages, 'B', 2 * PAGE);
  pid = fork ();
  if (pid < 0)
    return wrong ("fork: %s", strerror (errno));
  if (pid == 0)
    for (;;)
      pause ();
  snprintf (number, sizeof number, "%d", (int) pid);
  server[3] = number;
  r = translator_case (server, PAGE, (uintptr_t) pages + 10, 1);
  kill (pid, SIGKILL);
  waitpid (pid, NULL, 0);
  return r;
}

static void
read_pid (const char *path, char *out, size_t size)
{
  int fd = open (path, O_RDONLY);
  ssize_t n = fd < 0 ? -1 : read (fd, out, size - 1);

  if (fd >= 0)
    close (fd);
  out[n < 0 ? 0 : n] = 0;
}

/* The tunnel device of the private pfinet: a write becomes a packet.  The
   server takes the client's data into the skb.  */
static int
case_tun (void)
{
  char path[sizeof dir + 16], pfile[sizeof dir + 16], before[32], after[32];
  int fd, i;

  if (sys_mode)
    {
      printf ("tun: the system's pfinet has no tunnel device\n");
      return 0;
    }
  snprintf (path, sizeof path, "%s/tun0", dir);
  snprintf (pfile, sizeof pfile, "%s/pfinet.pid", dir);
  read_pid (pfile, before, sizeof before);
  fd = open (path, O_RDWR);
  if (fd < 0)
    return wrong ("%s: %s", path, strerror (errno));

  for (i = 0; i < NPROBES; i++)
    {
      const struct probe *p = &probes[i];
      ssize_t n;

      errno = 0;
      n = write (fd, probe_data (p), p->len);
      if (! right_answer (n, p))
	return wrong ("%s: write gives %zd%s%s, of %zu bytes of which %zu "
		      "can be read", p->name, n, n < 0 ? ", " : "",
		      n < 0 ? strerror (errno) : "", p->len, p->readable);
      printf ("%s: %zd; ", p->name, n);

      n = write (fd, "hello", 5);
      if (n != 5)
	return wrong ("%s: then a good write gives %zd: %s", p->name, n,
		      strerror (errno));
      printf ("hello\n");
    }
  close (fd);

  read_pid (pfile, after, sizeof after);
  if (strcmp (before, after) != 0)
    return wrong ("the pfinet is not the same process: %s, then %s",
		  before, after);
  return 0;
}

/* The cases, in the order they run.  PRIVATE_CASE says that the case runs
   in the chroot, against the private servers.  */
static const struct
{
  const char *name;
  int (*fn) (void);
  int private_case;
} cases[] = {
  { "file", case_file, 1 },
  { "pipe", case_pipe, 1 },
  { "stream", case_stream, 1 },
  { "dgram", case_dgram, 1 },
  { "seqpack", case_seqpack, 1 },
  { "fifo", case_fifo, 1 },
  { "tcp", case_tcp, 1 },
  { "udp", case_udp, 1 },
  { "control", case_control, 1 },
  { "addr", case_addr, 1 },
  { "tty", case_tty, 0 },
  { "null", case_null, 0 },
  { "random", case_random, 0 },
  { "storeio", case_storeio, 0 },
  { "tun", case_tun, 0 },
};
#define NCASES (sizeof cases / sizeof cases[0])

static int nsel;
static char **sel;

static int
wanted (const char *name)
{
  int i;

  if (nsel == 0)
    return 1;
  for (i = 0; i < nsel; i++)
    if (! strcmp (sel[i], name))
      return 1;
  return 0;
}

/* Run a case in a child with LIMIT seconds.  Returns 0 if it ended with
   status 0.  */
static int
run_case (const char *name, int (*fn) (void))
{
  pid_t pid = fork ();
  int status, i;

  if (pid < 0)
    error (2, errno, "fork");
  if (pid == 0)
    {
      current = name;
      _exit (fn ());
    }
  if (trace)
    printf ("%s: starts (pid %d)\n", name, (int) pid);
  for (i = 0; i < LIMIT * 10; i++)
    {
      pid_t r = waitpid (pid, &status, WNOHANG);
      if (r == pid)
	{
	  if (WIFEXITED (status) && WEXITSTATUS (status) == 0)
	    {
	      printf ("%s: ok\n", name);
	      return 0;
	    }
	  if (WIFSIGNALED (status))
	    printf ("%s: died of signal %d: FAIL\n", name, WTERMSIG (status));
	  else
	    printf ("%s: FAIL (exit %d)\n", name, WEXITSTATUS (status));
	  return 1;
	}
      usleep (100000);
    }
  kill (pid, SIGKILL);
  waitpid (pid, &status, 0);
  printf ("%s: no end in %d s: FAIL\n", name, LIMIT);
  return 1;
}

/* The two mappings the probes come from: an empty file, and a file of one
   page.  */
static void
make_bad_files (void)
{
  char path[sizeof dir + 32];
  int fd;

  snprintf (path, sizeof path, "%s/unread", sys_mode ? "." : dir);
  fd = open (path, O_RDWR | O_CREAT | O_TRUNC, 0600);
  if (fd < 0)
    error (2, errno, "%s", path);
  unread_map = mmap (0, BIG, PROT_READ, MAP_SHARED, fd, 0);
  if (unread_map == MAP_FAILED)
    error (2, errno, "mmap %s", path);
  close (fd);

  memset (page_fill, 'A', sizeof page_fill);
  snprintf (path, sizeof path, "%s/onepage", sys_mode ? "." : dir);
  fd = open (path, O_RDWR | O_CREAT | O_TRUNC, 0600);
  if (fd < 0 || write (fd, page_fill, sizeof page_fill) != sizeof page_fill)
    error (2, errno, "%s", path);
  page_map = mmap (0, BIG, PROT_READ, MAP_SHARED, fd, 0);
  if (page_map == MAP_FAILED)
    error (2, errno, "mmap %s", path);
  close (fd);
}

/* The private world: a directory with an ext2fs of its own and, below
   servers/socket, a pflocal and a pfinet.  */
static void
setup_private (void)
{
  char path[sizeof dir + 40];
  char pidfile[sizeof dir + 40];
  int fd;

  if (mkdtemp (dir) == NULL)
    error (2, errno, "mkdtemp");

  snprintf (imgpath, sizeof imgpath, "%s/vol.img", dir);
  fd = open (imgpath, O_RDWR | O_CREAT | O_TRUNC, 0600);
  if (fd < 0 || ftruncate (fd, 8 * 1024 * 1024) != 0)
    error (2, errno, "%s", imgpath);
  close (fd);
  {
    char *argv[] = { "mke2fs", "-q", "-o", "hurd", imgpath, NULL };

    if (run (argv))
      error (2, 0, "mke2fs %s failed", imgpath);
  }
  snprintf (volpath, sizeof volpath, "%s/vol", dir);
  if (mkdir (volpath, 0755) != 0)
    error (2, errno, "%s", volpath);
  {
    char *argv[] = { "settrans", "-a", volpath, "/hurd/ext2fs", imgpath, NULL };

    if (run (argv))
      error (2, 0, "settrans %s failed", volpath);
  }

  snprintf (path, sizeof path, "%s/servers", dir);
  if (mkdir (path, 0755) != 0)
    error (2, errno, "%s", path);
  snprintf (path, sizeof path, "%s/servers/socket", dir);
  if (mkdir (path, 0755) != 0)
    error (2, errno, "%s", path);
  snprintf (sock1, sizeof sock1, "%s/servers/socket/1", dir);
  snprintf (sock2, sizeof sock2, "%s/servers/socket/2", dir);
  fd = open (sock1, O_CREAT | O_RDWR, 0600);
  if (fd < 0)
    error (2, errno, "%s", sock1);
  close (fd);
  fd = open (sock2, O_CREAT | O_RDWR, 0600);
  if (fd < 0)
    error (2, errno, "%s", sock2);
  close (fd);

  /* The socket servers now, and left so that a lookup, or a socket call
     which finds its server gone, starts another one.  */
  snprintf (pidfile, sizeof pidfile, "%s/pflocal.pid", dir);
  {
    char *argv[] = { "settrans", "-a", "-F", pidfile, sock1,
		     "/hurd/pflocal", NULL };
    char *keep[] = { "settrans", "-k", sock1, "/hurd/pflocal", NULL };

    if (run (argv))
      error (2, 0, "/hurd/pflocal cannot be started");
    if (run (keep))
      error (2, 0, "/hurd/pflocal: cannot be left");
  }
  snprintf (pidfile, sizeof pidfile, "%s/pfinet.pid", dir);
  {
    /* This pfinet has a tunnel device too: its node is tun0 in the
       directory, and the tun case writes to it.  */
    char tun[sizeof dir + 16];
    snprintf (tun, sizeof tun, "%s/tun0", dir);
    char *argv[] = { "settrans", "-a", "-F", pidfile, sock2,
		     "/hurd/pfinet", "-i", tun, NULL };
    char *keep[] = { "settrans", "-k", sock2, "/hurd/pfinet", "-i", tun, NULL };

    if (run (argv))
      error (2, 0, "/hurd/pfinet cannot be started");
    if (run (keep))
      error (2, 0, "/hurd/pfinet: cannot be left");
  }
}

/* Take the translators away and the directory; one on a node in there goes
   with its node.  A translator which has died of a fault does not go away;
   that must not hold the test, so what takes it away runs in a child with a
   limit.  */
static void
cleanup_private (void)
{
  char *where[] = { volpath, sock1, sock2 };
  pid_t pid = fork ();
  int status, i;

  if (pid < 0)
    error (2, errno, "fork");
  if (pid == 0)
    {
      unsigned j;

      for (j = 0; j < sizeof where / sizeof where[0]; j++)
	if (access (where[j], F_OK) == 0)
	  {
	    char *go[] = { "settrans", "-fg", where[j], NULL };

	    run (go);
	  }
      {
	char *rm[] = { "rm", "-rf", dir, NULL };

	run (rm);
      }
      _exit (0);
    }
  for (i = 0; i < 100; i++)
    {
      if (waitpid (pid, &status, WNOHANG) == pid)
	return;
      usleep (50000);
    }
  kill (pid, SIGKILL);
  waitpid (pid, &status, 0);
}

int
main (int argc, char **argv)
{
  int i, failed = 0, first = 1, inside = 0;
  pid_t pid;
  int status;

  setvbuf (stdout, NULL, _IONBF, 0);
  signal (SIGPIPE, SIG_IGN);

  if (argc > 1 && ! strcmp (argv[1], "system"))
    {
      sys_mode = 1;
      first = 2;
    }
  if (argc > first && ! strcmp (argv[first], "-v"))
    {
      trace = 1;
      first++;
    }
  nsel = argc - first;
  sel = argv + first;
  for (i = 0; i < nsel; i++)
    {
      int j, found = 0;

      for (j = 0; j < (int) NCASES; j++)
	found |= ! strcmp (sel[i], cases[j].name);
      if (! found)
	error (2, 0, "no such case: %s", sel[i]);
    }

  if (geteuid () != 0)
    error (2, 0, "the superuser has to run this");

  if (! sys_mode)
    setup_private ();
  make_bad_files ();

  for (i = 0; i < (int) NCASES; i++)
    if (wanted (cases[i].name))
      {
	if (! sys_mode && cases[i].private_case)
	  inside = 1;
      }

  if (sys_mode || ! inside)
    {
      for (i = 0; i < (int) NCASES; i++)
	if (wanted (cases[i].name)
	    && (sys_mode || ! cases[i].private_case))
	  failed += run_case (cases[i].name, cases[i].fn);
    }
  else
    {
      /* The cases which use the private servers run in a child which
	 chroots into the directory they live in; the others run here.  */
      pid = fork ();
      if (pid < 0)
	error (2, errno, "fork");
      if (pid == 0)
	{
	  int bad_in = 0;

	  if (chroot (dir) != 0 || chdir ("/") != 0)
	    error (2, errno, "chroot %s", dir);
	  for (i = 0; i < (int) NCASES; i++)
	    if (cases[i].private_case && wanted (cases[i].name))
	      bad_in += run_case (cases[i].name, cases[i].fn);
	  _exit (bad_in != 0);
	}
      if (waitpid (pid, &status, 0) != pid)
	error (2, errno, "waitpid");
      if (! (WIFEXITED (status) && WEXITSTATUS (status) == 0))
	failed++;

      for (i = 0; i < (int) NCASES; i++)
	if (! cases[i].private_case && wanted (cases[i].name))
	  failed += run_case (cases[i].name, cases[i].fn);
    }

  if (! sys_mode)
    cleanup_private ();
  else
    {
      unlink ("unread");
      unlink ("onepage");
    }

  return failed != 0;
}
