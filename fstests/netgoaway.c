/* netgoaway.c - a libnetfs file system that cannot be synced, and the test
   that it can be ended.

   Copyright (C) 2026 Free Software Foundation, Inc.

   This program is free software; you can redistribute it and/or
   modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation; either version 2, or (at
   your option) any later version.

   This program is distributed in the hope that it will be useful, but
   WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with this program; if not, write to the Free Software
   Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111, USA.  */

/* Started with --serve it is a file system (libnetfs) with a directory and
   one file, "file", whose netfs_attempt_syncfs returns EIO.

   Started without arguments it puts itself on a node, NODE (settrans -ac
   NODE argv[0] --serve; argv[0] must be an absolute path, there is no
   /proc/self/exe on the Hurd), and checks, each in a child process that is
   killed after 10 seconds, so that the test always ends:

     - settrans -g NODE fails with "Input/output error";
     - afterwards a new open of NODE/file works and reads the file;
     - settrans -gfS NODE and settrans -gf NODE each end the file system,
       each after a fresh start.

   Exit status 0 if all this is so, 1 if not.  */

#define _GNU_SOURCE 1

#include <hurd/netfs.h>
#include <version.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <error.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/types.h>

/* ---------------------------------------------------------------- */
/* The file system served with --serve.  */

char *netfs_server_name = "netgoaway";
char *netfs_server_version = HURD_VERSION;
int netfs_maxsymlinks = 16;

static const char file_data[] = "netgoaway: the file\n";

struct netnode
{
  int unused;
};

static struct node *root_node;
static struct node *file_node;

error_t
netfs_validate_stat (struct node *np, struct iouser *cred)
{
  return 0;
}

error_t
netfs_attempt_sync (struct iouser *cred, struct node *np, int wait)
{
  return 0;
}

/* The point of the whole file system.  */
error_t
netfs_attempt_syncfs (struct iouser *cred, int wait)
{
  return EIO;
}

error_t
netfs_attempt_lookup (struct iouser *user, struct node *dir,
		      const char *name, struct node **np)
{
  error_t err = 0;

  *np = 0;

  if (dir != root_node)
    err = ENOTDIR;
  else if (strcmp (name, "file") == 0)
    {
      *np = file_node;
      netfs_nref (file_node);
      pthread_mutex_lock (&file_node->lock);
    }
  else if (*name == '\0' || strcmp (name, ".") == 0
	   || strcmp (name, "..") == 0)
    /* The directory itself.  It is locked already; leave it so.  */
    {
      *np = dir;
      netfs_nref (dir);
      return 0;
    }
  else
    err = ENOENT;

  pthread_mutex_unlock (&dir->lock);
  return err;
}

error_t
netfs_check_open_permissions (struct iouser *user, struct node *np,
			      int flags, int newnode)
{
  return 0;
}

error_t
netfs_report_access (struct iouser *cred, struct node *np, int *types)
{
  *types = O_READ;
  return 0;
}

error_t
netfs_attempt_read (struct iouser *cred, struct node *np, loff_t offset,
		    size_t *len, void *data)
{
  size_t avail = sizeof file_data - 1;

  if (np != file_node)
    return EISDIR;

  if (offset >= (loff_t) avail)
    *len = 0;
  else
    {
      size_t n = *len;
      if (n > avail - (size_t) offset)
	n = avail - (size_t) offset;
      memcpy (data, file_data + (size_t) offset, n);
      *len = n;
    }
  return 0;
}

error_t
netfs_attempt_write (struct iouser *cred, struct node *np, loff_t offset,
		     size_t *len, const void *data)
{
  *len = 0;
  return EOPNOTSUPP;
}

/* Stubs.  */

error_t
netfs_attempt_chown (struct iouser *cred, struct node *np, uid_t uid,
		     uid_t gid)
{
  return EOPNOTSUPP;
}

error_t
netfs_attempt_chauthor (struct iouser *cred, struct node *np, uid_t author)
{
  return EOPNOTSUPP;
}

error_t
netfs_attempt_chmod (struct iouser *cred, struct node *np, mode_t mode)
{
  return EOPNOTSUPP;
}

error_t
netfs_attempt_mksymlink (struct iouser *cred, struct node *np,
			 const char *name)
{
  return EOPNOTSUPP;
}

error_t
netfs_attempt_mkdev (struct iouser *cred, struct node *np, mode_t type,
		     dev_t indexes)
{
  return EOPNOTSUPP;
}

error_t
netfs_set_translator (struct iouser *cred, struct node *np, const char *argz,
		      mach_msg_type_number_t argzlen)
{
  return EOPNOTSUPP;
}

error_t
netfs_get_translator (struct node *node, char **argz,
		      mach_msg_type_number_t *argz_len)
{
  return EOPNOTSUPP;
}

error_t
netfs_attempt_chflags (struct iouser *cred, struct node *np, int flags)
{
  return EOPNOTSUPP;
}

error_t
netfs_attempt_utimes (struct iouser *cred, struct node *np,
		      struct timespec *atime, struct timespec *mtime)
{
  return EOPNOTSUPP;
}

error_t
netfs_attempt_set_size (struct iouser *cred, struct node *np, loff_t size)
{
  return EOPNOTSUPP;
}

error_t
netfs_attempt_statfs (struct iouser *cred, struct node *np,
		      fsys_statfsbuf_t *st)
{
  return EOPNOTSUPP;
}

error_t
netfs_attempt_unlink (struct iouser *user, struct node *dir,
		      const char *name)
{
  return EOPNOTSUPP;
}

error_t
netfs_attempt_rename (struct iouser *user, struct node *fromdir,
		      const char *fromname, struct node *todir,
		      const char *toname, int excl)
{
  return EOPNOTSUPP;
}

error_t
netfs_attempt_mkdir (struct iouser *user, struct node *dir,
		     const char *name, mode_t mode)
{
  return EOPNOTSUPP;
}

error_t
netfs_attempt_rmdir (struct iouser *user, struct node *dir,
		     const char *name)
{
  return EOPNOTSUPP;
}

error_t
netfs_attempt_link (struct iouser *user, struct node *dir, struct node *file,
		    const char *name, int excl)
{
  return EOPNOTSUPP;
}

error_t
netfs_attempt_mkfile (struct iouser *user, struct node *dir, mode_t mode,
		      struct node **np)
{
  *np = 0;
  pthread_mutex_unlock (&dir->lock);
  return EOPNOTSUPP;
}

error_t
netfs_attempt_create_file (struct iouser *user, struct node *dir,
			   const char *name, mode_t mode, struct node **np)
{
  *np = 0;
  pthread_mutex_unlock (&dir->lock);
  return EOPNOTSUPP;
}

error_t
netfs_attempt_readlink (struct iouser *user, struct node *np, char *buf)
{
  return EOPNOTSUPP;
}

error_t
netfs_get_dirents (struct iouser *cred, struct node *dir, int entry,
		   int nentries, char **data,
		   mach_msg_type_number_t *datacnt, vm_size_t bufsize,
		   int *amt)
{
  return EOPNOTSUPP;
}

struct iouser *
netfs_make_user (uid_t *uids, int nuids, uid_t *gids, int ngids)
{
  return 0;
}

void
netfs_node_norefs (struct node *np)
{
  return;
}

/* Run as the file system.  */
static int
serve (void)
{
  mach_port_t bootstrap;

  task_get_bootstrap_port (mach_task_self (), &bootstrap);
  netfs_init ();

  root_node = netfs_make_node_alloc (sizeof (struct netnode));
  if (! root_node)
    error (1, ENOMEM, "root node");
  root_node->nn_stat.st_fstype = FSTYPE_MISC;
  root_node->nn_stat.st_fsid = getpid ();
  root_node->nn_stat.st_ino = 2;
  root_node->nn_stat.st_mode = S_IFDIR | 0555;
  root_node->nn_stat.st_nlink = 2;
  root_node->nn_stat.st_uid = getuid ();
  root_node->nn_stat.st_gid = getgid ();
  root_node->nn_stat.st_author = getuid ();

  file_node = netfs_make_node_alloc (sizeof (struct netnode));
  if (! file_node)
    error (1, ENOMEM, "file node");
  file_node->nn_stat.st_fstype = FSTYPE_MISC;
  file_node->nn_stat.st_fsid = getpid ();
  file_node->nn_stat.st_ino = 3;
  file_node->nn_stat.st_mode = S_IFREG | 0444;
  file_node->nn_stat.st_nlink = 1;
  file_node->nn_stat.st_uid = getuid ();
  file_node->nn_stat.st_gid = getgid ();
  file_node->nn_stat.st_author = getuid ();
  file_node->nn_stat.st_size = sizeof file_data - 1;
  file_node->nn_stat.st_blocks = 1;
  file_node->nn_stat.st_blksize = 4096;

  netfs_root_node = root_node;
  netfs_root_node->nn_translated = 0;

  netfs_startup (bootstrap, 0);
  netfs_server_loop ();

  return 0;
}

/* ---------------------------------------------------------------- */
/* The test.  */

#define LIMIT 10		/* seconds a child may take */

/* Wait for the child P for at most LIMIT seconds; kill it after that.
   Return its exit status, 128 + signal, or 124 when it was killed for
   running out of time.  */
static int
wait_limit (pid_t p)
{
  int st;
  int tenths = 0;

  for (;;)
    {
      pid_t r = waitpid (p, &st, WNOHANG);
      if (r == p)
	{
	  if (WIFSIGNALED (st))
	    return 128 + WTERMSIG (st);
	  return WEXITSTATUS (st);
	}
      if (r < 0)
	return 127;
      if (tenths >= LIMIT * 10)
	{
	  kill (p, SIGKILL);
	  waitpid (p, &st, 0);
	  return 124;
	}
      usleep (100000);
      tenths++;
    }
}

/* Run ARGV, with its output in ERRFILE; return its exit status as from
   wait_limit.  */
static int
run (const char *errfile, const char *const argv[])
{
  pid_t p = fork ();

  if (p < 0)
    {
      perror ("fork");
      return 127;
    }
  if (p == 0)
    {
      int fd = open (errfile, O_WRONLY | O_CREAT | O_TRUNC, 0600);
      if (fd >= 0)
	{
	  dup2 (fd, 1);
	  dup2 (fd, 2);
	  close (fd);
	}
      execvp (argv[0], (char *const *) argv);
      perror (argv[0]);
      _exit (127);
    }
  return wait_limit (p);
}

/* Does opening PATH and reading the file work?  In a child, killed after
   LIMIT seconds.  Return 0 if it does.  */
static int
read_file (const char *path)
{
  pid_t p = fork ();

  if (p < 0)
    {
      perror ("fork");
      return 127;
    }
  if (p == 0)
    {
      char buf[sizeof file_data];
      int fd = open (path, O_RDONLY);
      ssize_t n;

      if (fd < 0)
	_exit (2);
      n = read (fd, buf, sizeof buf);
      close (fd);
      if (n != sizeof file_data - 1)
	_exit (3);
      if (memcmp (buf, file_data, n) != 0)
	_exit (4);
      _exit (0);
    }
  return wait_limit (p);
}

/* Does the error text in ERRFILE contain ERRSTR?  */
static int
errfile_has (const char *errfile, const char *errstr)
{
  char buf[4096];
  ssize_t n;
  int fd = open (errfile, O_RDONLY);

  if (fd < 0)
    return 0;
  n = read (fd, buf, sizeof buf - 1);
  close (fd);
  if (n < 0)
    return 0;
  buf[n] = '\0';
  return strstr (buf, errstr) != 0;
}

static int
test (const char *self)
{
  static const char node[] = "netgoaway.node";
  char path[sizeof node + 6];
  char errfile[] = "netgoaway.err";
  int rc;
  int bad = 0;

  snprintf (path, sizeof path, "%s/file", node);

  if (self[0] != '/')
    {
      fprintf (stderr, "netgoaway: argv[0] is not an absolute path: %s\n",
	       self);
      return 1;
    }

  /* Start with a clean node.  */
  {
    const char *av[] = { "settrans", "-gaf", node, 0 };
    run (errfile, av);
  }
  unlink (node);

  /* Put the file system on the node.  */
  {
    const char *av[] = { "settrans", "-ac", node, self, "--serve", 0 };
    rc = run (errfile, av);
    if (rc != 0)
      {
	fprintf (stderr, "netgoaway: settrans -ac %s: rc %d: %s\n",
		 node, rc, errfile);
	return 1;
      }
  }

  rc = read_file (path);
  if (rc != 0)
    {
      fprintf (stderr, "netgoaway: initial open of %s failed: rc %d\n",
	       path, rc);
      return 1;
    }

  /* settrans -g NODE must fail with Input/output error.  */
  {
    const char *av[] = { "settrans", "-g", node, 0 };
    rc = run (errfile, av);
    if (rc == 0)
      {
	fprintf (stderr, "netgoaway: settrans -g %s succeeded\n", node);
	bad = 1;
      }
    else if (rc == 124)
      {
	fprintf (stderr, "netgoaway: settrans -g %s hung\n", node);
	bad = 1;
      }
    else if (! errfile_has (errfile, "Input/output error"))
      {
	fprintf (stderr, "netgoaway: settrans -g %s: rc %d, not"
		 " Input/output error\n", node, rc);
	bad = 1;
      }
  }

  /* Afterwards a new open of the file must work.  */
  rc = read_file (path);
  if (rc != 0)
    {
      fprintf (stderr, "netgoaway: open of %s after settrans -g failed:"
	       " rc %d\n", path, rc);
      bad = 1;
    }

  /* settrans -gfS NODE must end it.  */
  {
    const char *av[] = { "settrans", "-gfS", node, 0 };
    rc = run (errfile, av);
    if (rc != 0)
      {
	fprintf (stderr, "netgoaway: settrans -gfS %s: rc %d\n", node, rc);
	bad = 1;
      }
  }
  rc = read_file (path);
  if (rc == 0)
    {
      fprintf (stderr, "netgoaway: %s still read after settrans -gfS\n",
	       path);
      bad = 1;
    }

  /* A fresh file system, this time ended with settrans -gf NODE.  */
  {
    const char *av[] = { "settrans", "-ac", node, self, "--serve", 0 };
    rc = run (errfile, av);
    if (rc != 0)
      {
	fprintf (stderr, "netgoaway: second settrans -ac %s: rc %d\n",
		 node, rc);
	return 1;
      }
  }
  rc = read_file (path);
  if (rc != 0)
    {
      fprintf (stderr, "netgoaway: open of %s in second file system"
	       " failed: rc %d\n", path, rc);
      return 1;
    }
  {
    const char *av[] = { "settrans", "-gf", node, 0 };
    rc = run (errfile, av);
    if (rc != 0)
      {
	fprintf (stderr, "netgoaway: settrans -gf %s: rc %d\n", node, rc);
	bad = 1;
      }
  }
  rc = read_file (path);
  if (rc == 0)
    {
      fprintf (stderr, "netgoaway: %s still read after settrans -gf\n",
	       path);
      bad = 1;
    }

  /* Leave nothing behind.  */
  {
    const char *av[] = { "settrans", "-gaf", node, 0 };
    run (errfile, av);
  }
  unlink (node);

  if (bad)
    return 1;
  printf ("netgoaway: all checks passed\n");
  return 0;
}

int
main (int argc, char **argv)
{
  if (argc > 1 && strcmp (argv[1], "--serve") == 0)
    return serve ();

  return test (argv[0]);
}
