/* Wrapper for diskfs_lookup_hard
   Copyright (C) 1996, 1997, 1998, 1999 Free Software Foundation, Inc.
   Written by Michael I. Bushnell, p/BSG.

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
   Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111, USA. */

#include <libdiskfs/diskfs.h>
#include <string.h>
#include <errno.h>
#include <hurd/sigpreempt.h>
#include <signal.h>

/* Check that NAME can safely identify one directory entry.  Hurd clients may
   preserve trailing slashes in the final component, so ignore those here.
   The special names "." and ".." must be rejected before a lookup because
   diskfs_lookup strips the trailing slash and would otherwise resolve them
   to the directory's own entries.  */
error_t
diskfs_validate_name (const char *name)
{
  size_t length;

  if (!name)
    return EINVAL;

  length = strlen (name);
  while (length > 0 && name[length - 1] == '/')
    length--;

  if (length == 0
      || memchr (name, '/', length) != NULL
      || (length == 1 && name[0] == '.')
      || (length == 2 && name[0] == '.' && name[1] == '.'))
    return EINVAL;

  return 0;
}

/* Return true if NAME, ignoring trailing slashes, is one of the special
   directory entries "." or "..".  These names must be rejected before a
   lookup, because diskfs_lookup resolves them to the directory's own
   entries instead of the entry the caller named.  */
int
diskfs_name_is_dot_or_dotdot (const char *name)
{
  size_t length;

  if (!name)
    return 0;

  length = strlen (name);
  while (length > 0 && name[length - 1] == '/')
    length--;

  return (length == 1 && name[0] == '.')
         || (length == 2 && name[0] == '.' && name[1] == '.');
}

/* Lookup in directory DP (which is locked) the name NAME.  TYPE will
   either be LOOKUP, CREATE, RENAME, or REMOVE.  CRED identifies the
   user making the call.

   NAME will have leading and trailing slashes stripped.  It is an
   error if there are internal slashes.  NAME will be modified in
   place if there are slashes in it; it is therefore an error to
   specify a constant NAME which contains slashes.

   If the name is found, return zero, and (if NP is nonzero) set *NP
   to point to the node for it, locked.  If the name is not found,
   return ENOENT, and (if NP is nonzero) set *NP to zero.  If NP is
   zero, then the node found must not be locked, even transitorily.
   Lookups for REMOVE and RENAME (which must often check permissions
   on the node being found) will always set NP.

   If DS is nonzero then:
     For LOOKUP: set *DS to be ignored by diskfs_drop_dirstat.
     For CREATE: on success, set *DS to be ignored by diskfs_drop_dirstat.
                 on failure, set *DS for a future call to diskfs_direnter.
     For RENAME: on success, set *DS for a future call to diskfs_dirrewrite.
                 on failure, set *DS for a future call to diskfs_direnter.
     For REMOVE: on success, set *DS for a future call to diskfs_dirremove.
                 on failure, set *DS to be ignored by diskfs_drop_dirstat.
   The caller of this function guarantees that if DS is nonzero, then
   either the appropriate call listed above or diskfs_drop_dirstat will
   be called with DS before the directory DP is unlocked, and guarantees
   that no lookup calls will be made on this directory between this
   lookup and the use (or descruction) of *DS.

   If you use the library's versions of diskfs_rename_dir,
   diskfs_clear_directory, and diskfs_init_dir, then lookups for `..'
   might have the flag SPEC_DOTDOT or'd in.  This has the following special
   meaning:
   For LOOKUP: DP should be unlocked and its reference dropped before
               returning.
   For RENAME and REMOVE: The node being found (*NP) is already held
               locked, so don't lock it or add a reference to it.
   (SPEC_DOTDOT will not be given with CREATE.)

   Return ENOTDIR if DP is not a directory.
   Return EACCES if CRED isn't allowed to search DP.
   Return EACCES if completing the operation will require writing
   the directory and diskfs_checkdirmod won't allow the modification.
   Return ENOENT if NAME isn't in the directory.
   Return EAGAIN if NAME refers to the `..' of this filesystem's root.
   Return EIO if appropriate.

   This function is a wrapper for diskfs_lookup_hard.  */
error_t
diskfs_lookup (struct node *dp, char *name, lookup_flags_t l_flags,
	       struct node **np, struct dirstat *ds, struct protid *cred)
{
  error_t err;
  struct node *cached;

  if ((l_flags & ~SPEC_DOTDOT) == REMOVE
      || (l_flags & ~SPEC_DOTDOT) == RENAME)
    assert_backtrace (np);
  /* SPEC_DOTDOT|LOOKUP consumes DP, so its result must be taken;
     with np == NULL the cache-hit branch below would release the
     cached node and then unlock DP a second time.  The only caller
     (checkpath) always passes a result pointer.  */
  if ((l_flags & ~SPEC_DOTDOT) == LOOKUP && (l_flags & SPEC_DOTDOT))
    assert_backtrace (np);

  if (!S_ISDIR (dp->dn_stat.st_mode))
    {
      if (ds)
	diskfs_null_dirstat (ds);
      return ENOTDIR;
    }

  /* Strip leading and trailing slashes. */
  while (*name == '/')
    name++;

  if (name[0] == '\0')
    {
      if (ds)
	diskfs_null_dirstat (ds);
      return EINVAL;
    }
  else
    {
      char *p = strchr (name, '/');
      if (p != 0)
	{
	  *p = '\0';
	  do
	    ++p;
	  while (*p == '/');
	  if (*p != '\0')
	    {
	      if (ds)
		diskfs_null_dirstat (ds);
	      return EINVAL;
	    }
	}
    }


  err = fshelp_access (&dp->dn_stat, S_IEXEC, cred->user);
  if (err)
    {
      if (ds)
	diskfs_null_dirstat (ds);
      return err;
    }

  if (dp == cred->po->shadow_root
      && name[0] == '.' && name[1] == '.' && name[2] == '\0')
    /* Ran into the root.  */
    {
      if (ds)
	diskfs_null_dirstat (ds);
      return EAGAIN;
    }

  if ((l_flags & ~SPEC_DOTDOT) == LOOKUP)
    /* Check the cache first.  Compare through the flag mask: a plain
       equality test against LOOKUP misses LOOKUP|SPEC_DOTDOT (the ".."
       resolution in dir-renamed.c), which then falls through to a
       directory scan that can return a stale answer under churn. */
    cached = diskfs_check_lookup_cache (dp, name);
  else
    cached = 0;

  if (cached == (struct node *)-1)
    /* Negative lookup cached.  */
    {
      if (np)
	*np = 0;
      return ENOENT;
    }
  else if (cached)
    {
      if ((l_flags & SPEC_DOTDOT)
	  && (l_flags & ~SPEC_DOTDOT) == LOOKUP)
	{
	  /* .. lookup contract: consume DP (unlock, drop ref)
	     only on success and return the parent locked.
	     checkpath drops DP itself on error, exactly as a
	     hard error return leaves it, so a self-parent (a
	     corrupt cached .. naming DP itself) must fail with
	     DP still locked and referenced, not consumed.  */
	  if (cached == dp)
	    {
	      if (np)
		*np = 0;
	      if (ds)
		diskfs_null_dirstat (ds);
	      return EAGAIN;
	    }
	  if (np)
	    *np = cached;
	  else
	    diskfs_nput (cached);
	  pthread_mutex_unlock (&dp->lock);
	  diskfs_nrele (dp);
	  if (ds)
	    diskfs_null_dirstat (ds);
	  return 0;
	}
      if (np)
	*np = cached;	/* Return what we found.  */
      else
	/* Ick, the user doesn't want the result, we have to drop our
	   reference.  */
	if (cached == dp)
	  diskfs_nrele (cached);
	else
	  diskfs_nput (cached);

      if (ds)
	diskfs_null_dirstat (ds);
    }
  else
    {
      /* The hard scan dereferences a fresh filemap of the
	 directory with no preemptor of its own: a fault there
	 (mapping torn down or pagein failure under churn)
	 must fail the lookup with EIO, not kill the
	 translator under the node lock.  On a caught fault,
	 drop the dirstat outside the catching code: hard
	 exits that already unmapped reset it themselves, and
	 drop ignores a reset dirstat, but a fault before that
	 leaves the scan's mapping saved in ds, which drop
	 unmaps.  herr is seeded (see direnter) so a
	 hurd_catch_signal that returns operate's result
	 cannot turn a real hard error into EIO.  */
      error_t herr = EIO;
      int caught = 0;
      int completed = 0;
      error_t operate (struct hurd_signal_preemptor *pe)
	{
	  (void) pe;
	  herr = diskfs_lookup_hard (dp, name, l_flags, np, ds, cred);
	  completed = 1;
	  return herr;
	}
      sigset_t mask;
      sigemptyset (&mask);
      sigaddset (&mask, SIGSEGV);
      sigaddset (&mask, SIGBUS);
      err = hurd_catch_signal (mask, 0, ~0UL, &operate, SIG_ERR);
      /* err alone cannot tell a fault from a hard error:
	 under catch semantics it is the fault's code, under
	 operate semantics it is herr itself.  completed can:
	 it is set only when hard returned, so !completed with
	 err set is a caught fault (herr still at its seed). */
      if (!completed && err)
	caught = 1;
      if (caught)
	{
	  if (ds)
	    diskfs_drop_dirstat (dp, ds);
	  /* Leave DP locked and referenced, exactly as a hard
	     error return does: checkpath drops it on error and
	     only a successful SPEC_DOTDOT|LOOKUP consumes it.
	     *NP is cleared: hard zeroed it on entry, but a
	     fault mid-dance can leave it unset yet with the
	     local node reference held, which the caller cannot
	     see to release; that leak, like the mapping leak
	     above, is preferable to dying.  */
	  if (np)
	    *np = 0;
	  return EIO;
	}
      err = herr;
      if (err && err != ENOENT)
	return err;

      if ((l_flags & ~SPEC_DOTDOT) == RENAME
	  || ((l_flags & ~SPEC_DOTDOT) == CREATE && err == ENOENT)
	  || ((l_flags & ~SPEC_DOTDOT) == REMOVE && err != ENOENT))
	{
	  error_t err2;

	  if (diskfs_name_max > 0 && strlen (name) > diskfs_name_max)
	    err2 = ENAMETOOLONG;
	  else
	    err2 = fshelp_checkdirmod (&dp->dn_stat,
				       (err || !np) ? 0 : &(*np)->dn_stat,
				       cred->user);
	  if (err2)
	    {
	      if (np && !err)
		{
		  /* RENAME|SPEC_DOTDOT and REMOVE|SPEC_DOTDOT return a
		     node already locked and referenced by the caller;
		     only ordinary lookups own a reference here.  */
		  if (!(l_flags & SPEC_DOTDOT))
		    {
		      if (*np == dp)
			diskfs_nrele (*np);
		      else
			diskfs_nput (*np);
		    }
		  *np = 0;
		}
	      return err2;
	    }
	}

      /* With SPEC_DOTDOT DP is released now.  */
      if ((l_flags == LOOKUP || l_flags == CREATE) && !err && np)
	diskfs_enter_lookup_cache (dp, *np, name);
      else if ((l_flags & ~SPEC_DOTDOT) == LOOKUP && err == ENOENT)
	diskfs_enter_lookup_cache (dp, 0, name);
    }

  return err;
}
