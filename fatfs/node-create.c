/* node-create.c - Making new files.
   Copyright (C) 1992,93,94,96,98,2001, 2003 Free Software Foundation
   Modified for fatfs by Marco Gerards.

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


/* This file was copied from libdiskfs and changed for fatfs. The
   libdiskfs version created the "." and ".." links. After creating
   those the directory was created and the "." and ".." were linked
   in. In normally it is sane to do this, but this is impossible for
   fatfs because fatfs doesn't support hardlinks. For fatfs the "."
   and".." directory entries are created after creating the
   directory.  */


#include "fatfs.h"

/* This enables SysV style group behaviour.  New nodes inherit the GID
   of the user creating them unless the SGID bit is set of the parent
   directory.  libdiskfs has an option for it; here all nodes have the same
   group.  */
int _diskfs_no_inherit_dir_group;

/* Create a new node. Give it MODE; if that includes IFDIR, also
   initialize `.' and `..' in the new directory.  Return the node in NPP.
   CRED identifies the user responsible for the call.  If NAME is nonzero,
   then link the new node into DIR with name NAME; DS is the result of a
   prior diskfs_lookup for creation (and DIR has been held locked since).
   DIR must always be provided as at least a hint for disk allocation
   strategies.  */
error_t
diskfs_create_node (struct node *dir,
		    const char *name,
		    mode_t mode,
		    struct node **newnode,
		    struct protid *cred,
		    struct dirstat *ds)
{
  struct node *np;
  error_t err;

  if (diskfs_check_readonly ())
    {
      if (name)
	/* The lookup for creation left a directory mapping in DS; without
	   dropping it the mapping keeps the directory's pager alive as
	   writable and later blocks remounting the filesystem read-only.  */
	diskfs_drop_dirstat (dir, ds);
      *newnode = NULL;
      return EROFS;
    }

  /* Make the node */
  err = diskfs_alloc_node (dir, mode, newnode);
  if (err)
    {
      if (name)
	diskfs_drop_dirstat (dir, ds);
      *newnode = NULL;
      return err;
    }

  np = *newnode;

  /* A FAT has no place for the owner, the group and the permissions of a
     file.  So a new one has what it will have when it is read from the disk
     later, whoever makes it.  */
  np->dn_stat.st_uid = fs_uid;
  np->dn_stat.st_gid = fs_gid;
  np->dn_stat.st_mode = S_ISDIR (mode) ? S_IFDIR | 0777 : S_IFREG | 0666;

  np->dn_stat.st_rdev = 0;
  np->dn_stat.st_nlink = !!name;
  np->dn_stat.st_blocks = 0;
  np->dn_stat.st_size = 0;
  np->dn_stat.st_flags = 0;
  np->dn_set_atime = 1;
  np->dn_set_mtime = 1;
  np->dn_set_ctime = 1;

  diskfs_node_update (np, 1);

  if (name)
    {
      err = diskfs_direnter (dir, name, np, ds, cred);
      if (err)
	{
	  np->dn_stat.st_nlink = 0;
	  np->dn_set_ctime = 1;
	  diskfs_nput (np);
	  *newnode = NULL;
	  return err;
	}

      /* For fatfs the "." and ".." directory entries should be
	 created after the directory was created and not before the
	 directory was created.  */
      if (S_ISDIR (mode))
	{
	  err = diskfs_init_dir (np, dir, cred);
	  if (err)
	    {
	      struct dirstat *ds = alloca (diskfs_dirstat_size);
	      struct node *entered;

	      /* Take the entry away again.  The lookup locks the node that it
		 finds, and that is NP.  Nobody else can find it meanwhile,
		 for DIR is locked.  */
	      np->dn_stat.st_nlink = 0;
	      pthread_mutex_unlock (&np->lock);

	      if (diskfs_lookup (dir, name, REMOVE, &entered, ds, cred))
		diskfs_drop_dirstat (dir, ds);
	      else
		{
		  diskfs_dirremove (dir, entered, name, ds);
		  diskfs_nput (entered);
		}

	      diskfs_nrele (np);
	      *newnode = NULL;
	      return err;
	    }
	}

      diskfs_node_update (np, 1);
    }
  if (err)
    *newnode = NULL;
    
  return err;
}
