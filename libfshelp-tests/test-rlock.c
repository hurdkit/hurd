/* Test record lock downgrade and type changes.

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
   along with this program; if not, see <http://www.gnu.org/licenses/>.  */

#include "../libfshelp/fshelp.h"
#include "../libfshelp/rlock.h"

#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <hurd/process.h>

static struct rlock_box box;
static struct rlock_peropen peropens[2];

struct expected_lock
{
  loff_t start;
  loff_t len;
  int type;
};

static error_t
tweak (int po, loff_t start, loff_t len, int type, int cmd,
       struct flock64 *lock)
{
  struct flock64 l;

  if (! lock)
    lock = &l;
  lock->l_type = type;
  lock->l_whence = SEEK_SET;
  lock->l_start = start;
  lock->l_len = len;
  return fshelp_rlock_tweak (&box, NULL, &peropens[po], O_RDWR,
			     0, 0, cmd, lock, MACH_PORT_NULL);
}

static void
clear_locks (void)
{
  assert (tweak (0, 0, 0, F_UNLCK, F_SETLK64, NULL) == 0);
  assert (tweak (1, 0, 0, F_UNLCK, F_SETLK64, NULL) == 0);
}

static void
check_locks (int po, const struct expected_lock *expected, size_t count)
{
  struct rlock_list *l = *peropens[po].locks;
  size_t i;

  for (i = 0; i < count; i++)
    {
      assert (l);
      assert (l->start == expected[i].start);
      assert (l->len == expected[i].len);
      assert (l->type == expected[i].type);
      l = l->po.next;
    }
  assert (! l);
}

int
main (void)
{
  struct flock64 lock;

  assert (fshelp_rlock_init (&box) == 0);
  assert (fshelp_rlock_po_init (&peropens[0]) == 0);
  assert (fshelp_rlock_po_init (&peropens[1]) == 0);

  /* Downgrade an exclusive lock in place.  */
  assert (tweak (0, 0, 10, F_WRLCK, F_SETLK64, NULL) == 0);
  assert (tweak (0, 0, 10, F_RDLCK, F_SETLK64, NULL) == 0);
  check_locks (0, (struct expected_lock[]) { { 0, 10, F_RDLCK } }, 1);

  /* A downgrade must be visible to other users.  */
  lock = (struct flock64) { 0 };
  assert (tweak (1, 0, 10, F_WRLCK, F_GETLK64, &lock) == 0);
  assert (lock.l_type == F_RDLCK);
  assert (lock.l_start == 0 && lock.l_len == 10);
  assert (tweak (1, 0, 10, F_RDLCK, F_SETLK64, NULL) == 0);
  assert (tweak (1, 0, 10, F_WRLCK, F_SETLK64, NULL) == EAGAIN);
  clear_locks ();

  /* Downgrade an interior range of an exclusive lock.  */
  assert (tweak (0, 0, 10, F_WRLCK, F_SETLK64, NULL) == 0);
  assert (tweak (0, 3, 4, F_RDLCK, F_SETLK64, NULL) == 0);
  check_locks (0, (struct expected_lock[]) {
    { 0, 3, F_WRLCK }, { 3, 4, F_RDLCK }, { 7, 3, F_WRLCK }
  }, 3);
  clear_locks ();

  /* Downgrade a range that wraps an exclusive lock.  */
  assert (tweak (0, 2, 3, F_WRLCK, F_SETLK64, NULL) == 0);
  assert (tweak (0, 0, 10, F_RDLCK, F_SETLK64, NULL) == 0);
  check_locks (0, (struct expected_lock[]) { { 0, 10, F_RDLCK } }, 1);
  clear_locks ();

  /* Downgrade the tail and head of an exclusive lock.  */
  assert (tweak (0, 0, 10, F_WRLCK, F_SETLK64, NULL) == 0);
  assert (tweak (0, 5, 10, F_RDLCK, F_SETLK64, NULL) == 0);
  check_locks (0, (struct expected_lock[]) {
    { 0, 5, F_WRLCK }, { 5, 10, F_RDLCK }
  }, 2);
  clear_locks ();
  assert (tweak (0, 5, 10, F_WRLCK, F_SETLK64, NULL) == 0);
  assert (tweak (0, 0, 10, F_RDLCK, F_SETLK64, NULL) == 0);
  check_locks (0, (struct expected_lock[]) {
    { 0, 10, F_RDLCK }, { 10, 5, F_WRLCK }
  }, 2);
  clear_locks ();

  /* Downgrades involving locks that extend to EOF.  */
  assert (tweak (0, 5, 0, F_WRLCK, F_SETLK64, NULL) == 0);
  assert (tweak (0, 0, 10, F_RDLCK, F_SETLK64, NULL) == 0);
  check_locks (0, (struct expected_lock[]) {
    { 0, 10, F_RDLCK }, { 10, 0, F_WRLCK }
  }, 2);
  clear_locks ();
  assert (tweak (0, 5, 5, F_WRLCK, F_SETLK64, NULL) == 0);
  assert (tweak (0, 7, 0, F_RDLCK, F_SETLK64, NULL) == 0);
  check_locks (0, (struct expected_lock[]) {
    { 5, 2, F_WRLCK }, { 7, 0, F_RDLCK }
  }, 2);
  clear_locks ();

  /* A lock before an EOF lock with a gap does not bridge the gap.  */
  assert (tweak (0, 90, 0, F_WRLCK, F_SETLK64, NULL) == 0);
  assert (tweak (0, 10, 10, F_RDLCK, F_SETLK64, NULL) == 0);
  check_locks (0, (struct expected_lock[]) {
    { 10, 10, F_RDLCK }, { 90, 0, F_WRLCK }
  }, 2);
  clear_locks ();

  /* Upgrading still splits retained read locks.  */
  assert (tweak (0, 0, 10, F_RDLCK, F_SETLK64, NULL) == 0);
  assert (tweak (0, 3, 4, F_WRLCK, F_SETLK64, NULL) == 0);
  check_locks (0, (struct expected_lock[]) {
    { 0, 3, F_RDLCK }, { 3, 4, F_WRLCK }, { 7, 3, F_RDLCK }
  }, 3);
  clear_locks ();

  puts ("test-rlock: ok");
  return 0;
}
