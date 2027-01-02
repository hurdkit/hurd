/* A file system whose store does not work any more.

   The store of an ext2 file system is a file on another ext2 file system
   (store), and the file system (d) is mounted from a file in it.  The
   server of the outer file system is made to end, so the store of d
   fails: its flush does not go through.

   Before that the file system is synced once (syncfs of a file in it):
   it is marked not clean on disk there, as a file system mounted for a
   while is.  Then another file is written, whose data never reached the
   store, so that the sync of a goaway has to try to write it, and that
   fails.

   Then, each in a file system of its own:

     settrans -g d   must fail, and d must still answer;
     settrans -gfS d must end it (nothing is written, not marked clean);
     settrans -gf d  must end it (the error of the sync does not keep it
                     alive; the file system is not marked clean).

   For the two ways with FORCE the last check is e2fsck -fn on the image
   of the inner file system: it says that it was not cleanly unmounted, or
   that its journal needs recovery.

   Each way runs with and without a journal.  Everything stays in the
   current directory.

   Exit status 0 if everything is so, 1 if not.  */

#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

/* The data written into the file system.  */
static const char data[] = "goaway: the data of the file\n";

/* Run ARGV; return its exit status, or 128 + the signal.  */
static int
run (const char *const argv[])
{
  pid_t p = fork ();
  int st;
  ssize_t n;

  if (p < 0)
    {
      perror ("fork");
      return 127;
    }
  if (p == 0)
    {
      execvp (argv[0], (char *const *) argv);
      perror (argv[0]);
      _exit (127);
    }
  do
    n = waitpid (p, &st, 0);
  while (n < 0 && errno == EINTR);
  if (n < 0)
    {
      perror ("waitpid");
      return 127;
    }
  if (WIFSIGNALED (st))
    return 128 + WTERMSIG (st);
  return WEXITSTATUS (st);
}

/* Run ARGV, collecting its output into OUT (of OUTSZ bytes, always
   terminated); return its exit status.  */
static int
run_out (char *out, size_t outsz, const char *const argv[])
{
  int fds[2];
  pid_t p;
  int st;
  ssize_t n;
  size_t used = 0;

  out[0] = '\0';
  if (pipe (fds))
    {
      perror ("pipe");
      return 127;
    }
  p = fork ();
  if (p < 0)
    {
      perror ("fork");
      return 127;
    }
  if (p == 0)
    {
      close (fds[0]);
      dup2 (fds[1], STDOUT_FILENO);
      dup2 (fds[1], STDERR_FILENO);
      close (fds[1]);
      execvp (argv[0], (char *const *) argv);
      perror (argv[0]);
      _exit (127);
    }
  close (fds[1]);
  while (used + 1 < outsz
	 && (n = read (fds[0], out + used, outsz - 1 - used)) != 0)
    if (n < 0)
      {
	if (errno == EINTR)
	  continue;
	break;
      }
    else
      used += n;
  out[used] = '\0';
  close (fds[0]);
  if (waitpid (p, &st, 0) < 0)
    {
      perror ("waitpid");
      return 127;
    }
  if (WIFSIGNALED (st))
    return 128 + WTERMSIG (st);
  return WEXITSTATUS (st);
}

/* Make a sparse file NAME of SIZE bytes.  */
static int
make_file (const char *name, off_t size)
{
  int fd = open (name, O_CREAT | O_TRUNC | O_RDWR, 0600);
  int e;

  if (fd < 0)
    return errno;
  e = ftruncate (fd, size) ? errno : 0;
  close (fd);
  return e;
}

/* One case: a file system with a journal if JOURNALED, ended in way WAY:
   0 without FORCE (settrans -g d), 1 with NOSYNC (settrans -gfS d), 2
   with FORCE (settrans -gf d).  Returns 0 if all is as it must.  */
static int
one (int n, int journaled, int way)
{
  char sub[32], cwd[4096];
  char absouter[4200], absdisk[4200];
  char out[4096];
  char ro[64], roj[128];
  const char *flag = way == 0 ? "-g" : way == 1 ? "-gfS" : "-gf";
  struct stat st;
  int rc;
  int fd;

  snprintf (sub, sizeof sub, "s%d", n);
  if (mkdir (sub, 0777) && errno != EEXIST)
    {
      perror (sub);
      return 1;
    }
  if (chdir (sub))
    {
      perror (sub);
      return 1;
    }
  if (!getcwd (cwd, sizeof cwd))
    {
      perror ("getcwd");
      return 1;
    }
  printf ("%s file system, settrans %s d: ",
	  journaled ? "journal" : "no journal", flag);
  fflush (stdout);

#define FAIL(...) do { printf (__VA_ARGS__); printf ("\n"); chdir (".."); return 1; } while (0)
#define NEED(cond, msg) do { if (!(cond)) FAIL ("%s", msg); } while (0)

  snprintf (ro, sizeof ro, "root_owner=%u:%u", (unsigned) getuid (), (unsigned) getgid ());
  snprintf (roj, sizeof roj, "lazy_journal_init=1,%s", ro);
  NEED (make_file ("outer", (off_t) 128 << 20) == 0, "cannot make outer");
  {
    const char *const a[] = { "mke2fs", "-q", "-F", "-o", "hurd", "-b", "4096",
			      "-E", ro, "outer", NULL };
    rc = run (a);
    NEED (rc == 0, "mke2fs outer failed");
  }
  snprintf (absouter, sizeof absouter, "%s/outer", cwd);
  {
    const char *const a[] = { "settrans", "-ac", "store", "/hurd/ext2fs",
			      absouter, NULL };
    rc = run (a);
    NEED (rc == 0, "cannot mount store");
  }

  NEED (make_file ("store/disk", (off_t) 96 << 20) == 0, "cannot make disk");
  {
    const char *const with_journal[] = { "mke2fs", "-q", "-F", "-j", "-o", "hurd",
					 "-b", "4096", "-E", roj,
					 "store/disk", NULL };
    const char *const without_journal[] = { "mke2fs", "-q", "-F", "-o", "hurd",
					    "-b", "4096", "-E", ro, "store/disk", NULL };
    rc = run (journaled ? with_journal : without_journal);
    NEED (rc == 0, "mke2fs disk failed");
  }
  snprintf (absdisk, sizeof absdisk, "%s/store/disk", cwd);
  {
    const char *const a[] = { "settrans", "-ac", "d", "/hurd/ext2fs",
			      absdisk, NULL };
    rc = run (a);
    NEED (rc == 0, "cannot mount d");
  }

  if (mkdir ("d/tmp", 0777))
    FAIL ("cannot make d/tmp: %s", strerror (errno));

  /* A file, then a sync of the file system: it is marked not clean on
     disk now, as a file system mounted for a while is.  */
  fd = open ("d/tmp/f", O_CREAT | O_TRUNC | O_WRONLY, 0600);
  NEED (fd >= 0, "cannot make d/tmp/f");
  NEED (write (fd, data, sizeof data - 1) == (ssize_t) sizeof data - 1,
	"cannot write d/tmp/f");
  NEED (syncfs (fd) == 0, "syncfs d/tmp/f failed");
  close (fd);

  /* Data that never reached the store: the sync of a goaway has to try
     to write it, and that fails.  */
  fd = open ("d/tmp/g", O_CREAT | O_TRUNC | O_WRONLY, 0600);
  NEED (fd >= 0, "cannot make d/tmp/g");
  NEED (write (fd, data, sizeof data - 1) == (ssize_t) sizeof data - 1,
	"cannot write d/tmp/g");
  close (fd);

  /* The server of the store goes, its own data written out first (FORCE,
     because d still uses the store file), so what d wrote stays on the
     image and the store of d fails from now on.  */
  {
    const char *const a[] = { "settrans", "-gaf", "store", NULL };
    rc = run (a);
    NEED (rc == 0, "settrans -gaf store failed");
  }

  if (way == 0)
    {
      /* Without FORCE the goaway must fail and the file system must
	 answer.  */
      const char *const a[] = { "settrans", "-g", "d", NULL };
      rc = run (a);
      if (rc == 0)
	FAIL ("settrans -g d succeeded");
      if (stat ("d/tmp/f", &st))
	FAIL ("d does not answer after settrans -g: %s", strerror (errno));

      printf ("ok\n");
      chdir ("..");
      return 0;
    }

  /* With FORCE it must end the file system.  */
  {
    const char *const a[] = { "settrans", flag, "d", NULL };
    rc = run (a);
    if (rc != 0)
      FAIL ("settrans %s d failed (status %d)", flag, rc);
  }
  if (!stat ("d/tmp/f", &st))
    FAIL ("d still answers after settrans %s d", flag);

  /* What e2fsck finds on the image of d: the store is dead, put the outer
     file system back first.  */
  {
    const char *const a[] = { "settrans", "-gaf", "store", NULL };
    (void) run (a);
  }
  {
    const char *const a[] = { "e2fsck", "-fy", "outer", NULL };
    rc = run (a);
    if (rc != 0 && rc != 1)
      FAIL ("e2fsck -fy outer gave %d", rc);
  }
  {
    const char *const a[] = { "settrans", "-ac", "store", "/hurd/ext2fs",
			      absouter, NULL };
    rc = run (a);
    NEED (rc == 0, "cannot mount store again");
  }
  {
    /* e2fsck -fn cannot replay a journal (it changes nothing); it says
       that it skips the journal recovery instead.  Without a journal, an
       unclean file system is an error.  */
    const char *const a[] = { "e2fsck", "-fn", "store/disk", NULL };
    rc = run_out (out, sizeof out, a);
    if (rc == 0 && !strstr (out, "journal recovery"))
      FAIL ("e2fsck -fn finds the image clean: %.200s", out);
    printf ("[e2fsck -fn %d] ", rc);
  }
  {
    const char *const a[] = { "settrans", "-ga", "store", NULL };
    rc = run (a);
    if (rc != 0)
      FAIL ("settrans -ga store after e2fsck failed");
  }

  printf ("ok\n");
  chdir ("..");
  return 0;
#undef FAIL
#undef NEED
}

int
main (int argc, char **argv)
{
  int failed = 0;
  int n = 0;
  int j, way;

  (void) argc;
  (void) argv;
  setvbuf (stdout, NULL, _IOLBF, 0);
  alarm (1200);

  for (j = 1; j >= 0; j--)
    for (way = 0; way < 3; way++)
      failed += one (n++, j, way);

  printf ("goaway: %s\n", failed ? "failed" : "ok");
  return failed ? 1 : 0;
}
