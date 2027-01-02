/* badcall: calls whose data the server cannot read.

   Copyright (C) 2027 Free Software Foundation, Inc.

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

/* badcall [ROW]...

   An argument which does not fit into the message is the client's memory,
   mapped into the server, and a mapping of an empty file cannot be read.
   Each row gives a call such data, which has to be answered with an error,
   and then good data through the same port, which only the same server
   can answer.  auth-ports gives auth more ports than fit on the stack.

   Most rows start a server of their own; restrict-pfinet, stream and the
   two getfile rows need root.  auth and auth-ports call the system's
   auth, and the system goes with it if it dies: they come last and need
   no privilege.  Without arguments all rows are run.  A row has a
   minute.  */

#include <errno.h>
#include <error.h>
#include <fcntl.h>
#include <hurd.h>
#include <hurd/auth.h>
#include <hurd/fs.h>
#include <hurd/fsys.h>
#include <hurd/io.h>
#include <hurd/socket.h>
#include <mach/mig_errors.h>
#include <mach/notify.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define SIZE (64 * 1024)	/* too long for a message */
#define NIDS (SIZE / sizeof (uid_t))
#define NPORTS 20000		/* too many for a stack of 64 KiB */

static char *unreadable;	/* SIZE bytes which cannot be read */
static const uid_t *badids;	/* the same memory as a list of ids */

/* Make the call CALL, named WHAT, and end the row unless it answers WANT.  */
#define EXPECT(what, want, call)		\
  (printf ("  %s: ", what), expect (call, want))

static void
expect (error_t err, error_t want)
{
  printf ("%s\n", err ? strerror (err) : "ok");
  if (err != want)
    error (1, 0, "expected: %s", want ? strerror (want) : "ok");
}

static void
need_root (void)
{
  if (geteuid ())
    {
      printf ("  skipped: needs root\n");
      exit (0);
    }
}

static int
run (char *const argv[])
{
  pid_t pid;
  int status;

  if (posix_spawnp (&pid, argv[0], NULL, NULL, argv, environ)
      || waitpid (pid, &status, 0) != pid)
    return -1;
  return status;
}

/* A port to NAME, opened with FLAGS.  */
static file_t
lookup (const char *name, int flags)
{
  file_t file = file_name_lookup (name, flags, 0600);

  if (file == MACH_PORT_NULL)
    error (1, errno, "%s", name);
  return file;
}

/* Start the translator PROG with the argument ARG on NODE, and open it
   with FLAGS.  */
static file_t
translator (const char *node, char *prog, char *arg, int flags)
{
  char *argv[] = { "settrans", "-ac", (char *) node, prog, arg, NULL };

  if (run (argv))
    error (1, 0, "cannot start %s", prog);
  return lookup (node, flags);
}

/* An ext2fs of our own on the directory NODE: a file in it, its control
   port, and its root if ROOT is not null.  */
static file_t
ext2fs (const char *node, fsys_t *control, file_t *root)
{
  char image[64], name[64];
  char *mke2fs[] = { "mke2fs", "-q", "-F", "-o", "hurd", "-E", "root_owner",
		     image, NULL };
  file_t dir;
  int fd;

  snprintf (image, sizeof image, "%s.img", node);
  fd = open (image, O_WRONLY | O_CREAT, 0600);
  if (fd < 0 || ftruncate (fd, 4 * 1024 * 1024) || close (fd))
    error (1, errno, "%s", image);
  if (run (mke2fs) || mkdir (node, 0700))
    error (1, 0, "cannot make a file system on %s", image);
  dir = translator (node, "/hurd/ext2fs", image, 0);
  errno = file_getcontrol (dir, control);
  if (errno)
    error (1, errno, "file_getcontrol");
  if (root)
    *root = dir;
  snprintf (name, sizeof name, "%s/f", node);
  return lookup (name, O_RDWR | O_CREAT);
}

static void
row_setopt (const char *node)
{
  file_t pflocal = translator (node, "/hurd/pflocal", NULL, 0);
  socket_t one, two;
  int size = 4096, i;

  EXPECT ("socket_create", 0, socket_create (pflocal, SOCK_STREAM, 0, &one));
  EXPECT ("socket_create", 0, socket_create (pflocal, SOCK_STREAM, 0, &two));
  EXPECT ("socket_connect2", 0, socket_connect2 (one, two));
  for (i = 0; i < 2; i++)
    {
      int option = i ? SO_SNDBUF : SO_RCVBUF;

      EXPECT ("unreadable value", EFAULT,
	      socket_setopt (one, SOL_SOCKET, option, unreadable, SIZE));
      EXPECT ("good value", 0,
	      socket_setopt (one, SOL_SOCKET, option, (char *) &size,
			     sizeof size));
    }
}

static void
row_translator (const char *node)
{
  fsys_t control;
  file_t file = ext2fs (node, &control, NULL);

  EXPECT ("unreadable translator", EFAULT,
	  file_set_translator (file, FS_TRANS_SET, 0, 0, unreadable, SIZE,
			       MACH_PORT_NULL, MACH_MSG_TYPE_COPY_SEND));
  EXPECT ("good translator", 0,
	  file_set_translator (file, FS_TRANS_SET, 0, 0, "/hurd/null",
			       sizeof "/hurd/null", MACH_PORT_NULL,
			       MACH_MSG_TYPE_COPY_SEND));
}

/* io_restrict_auth of PORT.  */
static void
restrict_auth (io_t port)
{
  mach_port_t new;
  uid_t id = getuid ();

  EXPECT ("unreadable ids", EFAULT,
	  io_restrict_auth (port, &new, badids, NIDS, NULL, 0));
  EXPECT ("good ids", 0, io_restrict_auth (port, &new, &id, 1, &id, 1));
}

static void
row_restrict (const char *node)
{
  fsys_t control;
  file_t file = ext2fs (node, &control, NULL), plain;
  uid_t id = 1000;

  restrict_auth (file);
  /* libiohelp reads the lists in another place when the port has no root
     id, as this one has not.  */
  EXPECT ("a plain port", 0,
	  io_restrict_auth (file, &plain, &id, 1, &id, 1));
  restrict_auth (plain);
}

static void
row_restrict_pfinet (const char *node)
{
  file_t pfinet;
  socket_t sock;

  need_root ();
  pfinet = translator (node, "/hurd/pfinet", NULL, 0);
  EXPECT ("socket_create", 0, socket_create (pfinet, SOCK_STREAM, 0, &sock));
  restrict_auth (sock);
}

static void
row_getroot (const char *node)
{
  fsys_t control;
  file_t root, port;
  uid_t id = getuid ();
  retry_type retry;
  string_t name;

  ext2fs (node, &control, &root);
  EXPECT ("unreadable ids", EFAULT,
	  fsys_getroot (control, root, MACH_MSG_TYPE_COPY_SEND, badids, NIDS,
			NULL, 0, O_READ, &retry, name, &port));
  EXPECT ("good ids", 0,
	  fsys_getroot (control, root, MACH_MSG_TYPE_COPY_SEND, &id, 1,
			&id, 1, O_READ, &retry, name, &port));
}

/* fsys_getfile with the handle out of line.  MIG puts so short a handle
   into the message itself, so the message is made here.  */
static error_t
getfile_out_of_line (fsys_t control, const char *handle, size_t len)
{
  union
  {
    struct
    {
      mach_msg_header_t head;
      mach_msg_type_long_t type[3];	/* no uids, no gids, the handle */
      const char *handle;
    } request;
    mig_reply_header_t reply;
    char room[128];
  } m = { 0 };
  mach_msg_header_t *head = &m.reply.Head;
  error_t err;
  int i;

  for (i = 0; i < 3; i++)
    {
      mach_msg_type_long_t *t = &m.request.type[i];

      t->msgtl_header.msgt_longform = TRUE;
      t->msgtl_header.msgt_inline = i < 2;
      t->msgtl_name = i < 2 ? MACH_MSG_TYPE_INTEGER_32 : MACH_MSG_TYPE_CHAR;
      t->msgtl_size = i < 2 ? 32 : 8;
      t->msgtl_number = i < 2 ? 0 : len;
    }
  m.request.handle = handle;
  head->msgh_bits = MACH_MSGH_BITS_COMPLEX
    | MACH_MSGH_BITS (MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE);
  head->msgh_remote_port = control;
  head->msgh_local_port = mach_reply_port ();
  head->msgh_id = 22003;	/* fsys_getfile */
  err = mach_msg (head, MACH_SEND_MSG | MACH_RCV_MSG, sizeof m.request,
		  sizeof m, head->msgh_local_port, MACH_MSG_TIMEOUT_NONE,
		  MACH_PORT_NULL);
  if (err)
    return err;
  return (head->msgh_id == MACH_NOTIFY_SEND_ONCE
	  ? MIG_SERVER_DIED : m.reply.RetCode);
}

/* An ext2fs of our own and the handle of a file in it.  */
static void
ext2fs_handle (const char *node, fsys_t *control, data_t *handle,
	       mach_msg_type_number_t *len)
{
  file_t file;

  need_root ();			/* for file_getfh */
  file = ext2fs (node, control, NULL);
  EXPECT ("file_getfh", 0, file_getfh (file, handle, len));
}

static void
row_getfile (const char *node)
{
  fsys_t control;
  file_t port;
  uid_t id = getuid ();
  data_t handle = NULL;
  mach_msg_type_number_t len = 0;

  ext2fs_handle (node, &control, &handle, &len);
  EXPECT ("unreadable ids", EFAULT,
	  fsys_getfile (control, badids, NIDS, NULL, 0, handle, len, &port));
  EXPECT ("good ids", 0,
	  fsys_getfile (control, &id, 1, &id, 1, handle, len, &port));
}

static void
row_getfile_handle (const char *node)
{
  fsys_t control;
  file_t port;
  uid_t id = getuid ();
  data_t handle = NULL;
  mach_msg_type_number_t len = 0;

  ext2fs_handle (node, &control, &handle, &len);
  EXPECT ("good handle out of line", 0,
	  getfile_out_of_line (control, handle, len));
  EXPECT ("unreadable handle", EFAULT,
	  getfile_out_of_line (control, unreadable, len));
  EXPECT ("good handle", 0,
	  fsys_getfile (control, &id, 1, &id, 1, handle, len, &port));
}

static void
row_options (const char *node)
{
  fsys_t control;

  ext2fs (node, &control, NULL);
  EXPECT ("unreadable options", EFAULT,
	  fsys_set_options (control, unreadable, SIZE, 0));
  EXPECT ("good options", 0,
	  fsys_set_options (control, "--sync=10", sizeof "--sync=10", 0));
}

static void
row_stream (const char *node)
{
  file_t stream;
  vm_size_t amount;

  need_root ();
  stream = translator (node, "/hurd/streamio", "time", O_RDWR);
  EXPECT ("unreadable data", EFAULT,
	  io_write (stream, unreadable, SIZE, -1, &amount));
  EXPECT ("good data", 0, io_write (stream, "hello", 5, -1, &amount));
}

static void
row_auth (const char *node)
{
  auth_t auth = getauth (), new;
  uid_t id = getuid (), gid = getgid ();

  EXPECT ("unreadable ids", EFAULT,
	  auth_makeauth (auth, NULL, MACH_MSG_TYPE_COPY_SEND, 0, badids, NIDS,
			 NULL, 0, NULL, 0, NULL, 0, &new));
  EXPECT ("good ids", 0,
	  auth_makeauth (auth, NULL, MACH_MSG_TYPE_COPY_SEND, 0, &id, 1,
			 NULL, 0, &gid, 1, NULL, 0, &new));
}

static void
row_auth_ports (const char *node)
{
  static mach_port_t ports[NPORTS];	/* all null */
  auth_t new;
  uid_t id = getuid ();

  EXPECT ("many null ports", 0,
	  auth_makeauth (getauth (), ports, MACH_MSG_TYPE_COPY_SEND, NPORTS,
			 &id, 1, NULL, 0, NULL, 0, NULL, 0, &new));
}

static const struct
{
  const char *name;
  void (*test) (const char *node);
} rows[] = {
  { "setopt", row_setopt },
  { "translator", row_translator },
  { "restrict", row_restrict },
  { "restrict-pfinet", row_restrict_pfinet },
  { "getroot", row_getroot },
  { "getfile", row_getfile },
  { "getfile-handle", row_getfile_handle },
  { "options", row_options },
  { "stream", row_stream },
  { "auth", row_auth },
  { "auth-ports", row_auth_ports },
};

static pid_t row_pid;

/* A row which hangs waits for a server which will not answer.  Only
   SIGKILL ends it at once: other signals wait for that server first.  */
static void
too_long (int sig)
{
  kill (row_pid, SIGKILL);
}

int
main (int argc, char **argv)
{
  char dir[] = "/tmp/badcall-XXXXXX";
  char node[48], image[64];
  int i, j, fd, status, failed = 0;
  pid_t pid;

  setvbuf (stdout, NULL, _IONBF, 0);
  if (! mkdtemp (dir))
    error (1, errno, "mkdtemp");
  snprintf (node, sizeof node, "%s/empty", dir);
  fd = open (node, O_RDWR | O_CREAT, 0600);
  unreadable = mmap (NULL, SIZE, PROT_READ, MAP_SHARED, fd, 0);
  if (fd < 0 || unreadable == MAP_FAILED || close (fd) || unlink (node))
    error (1, errno, "%s", node);
  badids = (const uid_t *) unreadable;
  signal (SIGALRM, too_long);

  for (i = 0; i < sizeof rows / sizeof rows[0]; i++)
    {
      char *clean[] = { "timeout", "-s", "KILL", "10", "settrans", "-fga",
			node, NULL };

      for (j = 1; j < argc && strcmp (argv[j], rows[i].name); j++)
	;
      if (argc > 1 && j == argc)
	continue;

      printf ("%s:\n", rows[i].name);
      snprintf (node, sizeof node, "%s/%s", dir, rows[i].name);
      pid = fork ();
      if (pid < 0)
	error (1, errno, "fork");
      if (pid == 0)
	{
	  rows[i].test (node);
	  exit (0);
	}
      row_pid = pid;
      alarm (60);
      if (waitpid (pid, &status, 0) != pid)
	error (1, errno, "waitpid");
      alarm (0);
      failed |= status != 0;
      printf ("%s: %s\n", rows[i].name, ! status ? "ok" : "FAIL");

      /* Take the row's own server away, which can be dead.  */
      if (file_name_lookup (node, O_NOTRANS, 0) != MACH_PORT_NULL)
	{
	  run (clean);
	  if (unlink (node))
	    rmdir (node);
	}
      snprintf (image, sizeof image, "%s.img", node);
      unlink (image);
    }

  rmdir (dir);
  return failed;
}
