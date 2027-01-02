/* libdiskfs implementation of fs.defs: file_set_translator
   Copyright (C) 1992,93,94,95,96,99,2001,02,13,14
     Free Software Foundation, Inc.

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
   Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA. */

#include "diskfs.h"
#include "priv.h"
#include "fs_S.h"
#include <sys/sysmacros.h>
#include <hurd/paths.h>
#include <hurd/fsys.h>
#include <client-data.h>

/* One try of file_set_translator; see diskfs_retry_enospc.  */
static error_t
try_set_translator (struct protid *cred,
		    int passive_flags,
		    int active_flags,
		    int killtrans_flags,
		    const_data_t passive,
		    mach_msg_type_number_t passivelen,
		    fsys_t active)
{
  struct node *np;
  error_t err;
  error_t ret_val;
  diskfs_transaction_t *txn;
  mach_port_t control = MACH_PORT_NULL;
  /* The active translator came from the request; its control port is the
     server's to keep only if the request succeeds.  */
  int active_set = 0;

  if (!cred)
    return EOPNOTSUPP;

  if (!(passive_flags & FS_TRANS_SET) && !(active_flags & FS_TRANS_SET))
    return 0;

  if ((passive_flags & FS_TRANS_SET) && diskfs_check_readonly ())
    return EROFS;

  if (passivelen && passive[passivelen - 1])
    return EINVAL;

  np = cred->po->np;

  txn = diskfs_journal_start_transaction ();
  pthread_mutex_lock (&np->lock);

  err = fshelp_isowner (&np->dn_stat, cred->user);
  if (err)
    goto fail;

  if ((active_flags & FS_TRANS_SET)
      && ! (active_flags & FS_TRANS_ORPHAN))
    {
      err = fshelp_fetch_control (&np->transbox, &control);
      if (err)
	goto fail;

      if ((control != MACH_PORT_NULL) && ((active_flags & FS_TRANS_EXCL) == 0))
	{
	  pthread_mutex_unlock (&np->lock);

	  /* The translator can take as long as it likes to answer, and a
	     commit waits for every open transaction: leave ours, which has
	     changed nothing yet.  */
	  diskfs_journal_stop_transaction (txn);
	  err = fsys_goaway (control, killtrans_flags);
	  mach_port_deallocate (mach_task_self (), control);
	  if (err && (err != MIG_SERVER_DIED)
	      && (err != MACH_SEND_INVALID_DEST))
	    return err;
	  err = 0;
	  txn = diskfs_journal_start_transaction ();
	  pthread_mutex_lock (&np->lock);
	}
      else if (control != MACH_PORT_NULL)
	mach_port_deallocate (mach_task_self (), control);
    }

  /* Handle exclusive passive bit *first*.  */
  if ((passive_flags & FS_TRANS_SET)
      && (passive_flags & FS_TRANS_EXCL)
      && (np->dn_stat.st_mode & S_IPTRANS))
    {
      err = EBUSY;
      goto fail;
    }

  if (active_flags & FS_TRANS_SET)
    {
      err = fshelp_set_active (&np->transbox, active,
				 active_flags & FS_TRANS_EXCL);
      if (err)
	goto fail;
      active_set = 1;
    }

  /* Set passive translator */
  if (passive_flags & FS_TRANS_SET)
    {
      if (!(passive_flags & FS_TRANS_FORCE))
	{
	  /* Handle the short-circuited translators */
	  mode_t newmode = 0;

	  if (diskfs_shortcut_symlink && !strcmp (passive, _HURD_SYMLINK))
	    newmode = S_IFLNK;
	  else if (diskfs_shortcut_chrdev && !(strcmp (passive, _HURD_CHRDEV)))
	    newmode = S_IFCHR;
	  else if (diskfs_shortcut_blkdev && !strcmp (passive, _HURD_BLKDEV))
	    newmode = S_IFBLK;
	  else if (diskfs_shortcut_fifo && !strcmp (passive, _HURD_FIFO))
	    newmode = S_IFIFO;
	  else if (diskfs_shortcut_ifsock && !strcmp (passive, _HURD_IFSOCK))
	    newmode = S_IFSOCK;

	  if (newmode)
	    {
	      if (S_ISDIR (np->dn_stat.st_mode))
		{
		  /* We can't allow this, because if the mode of the directory
		     changes, the links will be lost.  Perhaps it might be
		     allowed for empty directories, but that's too much of a
		     pain.  */
		  err = EISDIR;
		  goto fail;
		}
	      if (newmode == S_IFBLK || newmode == S_IFCHR)
		{
		  /* Find the device number from the arguments
		     of the translator. */
		  int major, minor;
		  const char *arg;

		  arg = passive + strlen (passive) + 1;
		  if (arg >= passive + passivelen)
		    {
		      err = EINVAL;
		      goto fail;
		    }
		  major = strtol (arg, 0, 0);

		  arg = arg + strlen (arg) + 1;
		  if (arg >= passive + passivelen)
		    {
		      err = EINVAL;
		      goto fail;
		    }
		  minor = strtol (arg, 0, 0);

		  err = diskfs_validate_rdev_change (np,
						       gnu_dev_makedev (major, minor));
		  if (err)
		    goto fail;
		  np->dn_stat.st_rdev = gnu_dev_makedev (major, minor);
		}

	      err = diskfs_truncate (np, 0);
	      if (err)
		goto fail;

	      err = diskfs_set_translator (np, NULL, 0, cred);
	      if (err)
		goto fail;

	      if (newmode == S_IFLNK)
		{
		  const char *arg = passive + strlen (passive) + 1;
		  if (arg >= passive + passivelen)
		    {
		      err = EINVAL;
		      goto fail;
		    }

		  if (diskfs_create_symlink_hook)
		    err = (*diskfs_create_symlink_hook)(np, arg);
		  if (!diskfs_create_symlink_hook || err == EINVAL)
		    /* Store the argument in the file as the
		       target of the link */
		    err = diskfs_node_rdwr (np, (char*) arg, 0, strlen (arg),
					      1, cred, 0);
		  if (err)
		    goto fail;
		}
	      newmode = (np->dn_stat.st_mode & ~S_IFMT) | newmode;
	      err = diskfs_validate_mode_change (np, newmode);
	      if (!err)
		{
		  np->dn_stat.st_mode = newmode;
		  diskfs_node_update (np, diskfs_synchronous);
		}
	      if (err)
		goto fail;
	      pthread_mutex_unlock (&np->lock);
	      diskfs_journal_end_transaction (txn, 1, diskfs_synchronous);
	      return 0;
	    }
	}
      err = diskfs_set_translator (np, passive, passivelen, cred);
      if (err)
	goto fail;
    }

  pthread_mutex_unlock (&np->lock);

  if (cred->po->path && active_flags & FS_TRANS_SET)
    ret_val = fshelp_set_active_translator (cred->pi.bucket->notify_port,
					    cred->po->path, &np->transbox);
  else
    ret_val = 0;

  if (ret_val)
    {
      /* The call failed after the active translator was stored, and the
	 message loop destroys the request with all its rights: the active
	 port too.  Take it out of the transbox if it is still there.  If
	 another request has replaced the translator meanwhile, that one
	 has given our right back already; the message loop must not give
	 it back a second time, so that case is success.  */
      pthread_mutex_lock (&np->lock);
      if (np->transbox.active == active)
	{
	  np->transbox.active = MACH_PORT_NULL;
	  pthread_mutex_unlock (&np->lock);
	}
      else
	{
	  pthread_mutex_unlock (&np->lock);
	  ret_val = 0;
	}
    }

  diskfs_journal_end_transaction (txn, 1, diskfs_synchronous);
  return ret_val;

 fail:
  /* The call fails, and the message loop destroys the message with all
     its rights.  The control port of the active translator stays with the
     request; the transbox must not keep its name.  */
  if (active_set)
    np->transbox.active = MACH_PORT_NULL;
  pthread_mutex_unlock (&np->lock);
  diskfs_journal_stop_transaction (txn);
  return err;
}

/* Implement file_set_translator as described in <hurd/fs.defs>. */
kern_return_t
diskfs_S_file_set_translator (struct protid *cred,
                              int passive_flags,
                              int active_flags,
                              int killtrans_flags,
                              const_data_t passive,
                              mach_msg_type_number_t passivelen,
                              fsys_t active)
{
  error_t err = 0;
  char *copy = copy_client_data (passive, passivelen, 1, &err);

  if (err)
    return err;
  if (copy)
    passive = copy;

  /* An active translator is set first, and a retry would set it again:
     only a passive one, such as a symlink, is tried again.  */
  if (active_flags & FS_TRANS_SET)
    err = try_set_translator (cred, passive_flags, active_flags,
			      killtrans_flags, passive, passivelen, active);
  else
    err = diskfs_retry_enospc (try_set_translator (cred, passive_flags,
						   active_flags,
						   killtrans_flags, passive,
						   passivelen, active));
  free (copy);
  return err;
}
