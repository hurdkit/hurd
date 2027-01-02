/* fat.c - Support for FAT filesystems.
   Copyright (C) 2002, 2003 Free Software Foundation, Inc.
   Written by Marcus Brinkmann.

   This file is part of the GNU Hurd.

   The GNU Hurd is free software; you can redistribute it and/or modify it
   under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 2, or (at your option)
   any later version.

   The GNU Hurd is distributed in the hope that it will be useful, but
   WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with this program; if not, write to the Free Software
   Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111, USA. */

#include <string.h>
#include <error.h>
#include <limits.h>
#include <errno.h>
#include <assert-backtrace.h>
#include <ctype.h>
#include <time.h>
#include <sys/mman.h>

#include <hurd/store.h>
#include <hurd/diskfs.h>

#include "fatfs.h"

/* Unprocessed superblock.  */
struct boot_sector *sblock;

/* Processed sblock info.  */
fat_t fat_type;
size_t bytes_per_sector;
size_t log2_bytes_per_sector;
size_t sectors_per_cluster;
size_t bytes_per_cluster;
unsigned int log2_bytes_per_cluster;
size_t sectors_per_fat;
size_t total_sectors;
size_t nr_of_root_dir_sectors;
size_t first_root_dir_byte;
size_t first_data_sector;
vm_offset_t first_data_byte;
size_t first_fat_sector;
cluster_t nr_of_clusters;

/* Hold this lock while converting times using gmtime.  */
pthread_spinlock_t epoch_to_time_lock = PTHREAD_SPINLOCK_INITIALIZER;

/* Hold this while changing the FAT, and while looking for a free cluster
   in it.  The entries of a FAT12 have 12 bits, so each one shares a byte
   with one of its neighbours, and that can be a cluster of another file.
   It is a mutex because a page of the FAT may have to be read from the
   disk meanwhile.  */
static pthread_mutex_t fat_lock = PTHREAD_MUTEX_INITIALIZER;

/* Where to look for the next free cluster. This is meant to avoid
   searching through a nearly full file system from the beginning at
   every request.  It would be better to use the field of the same
   name in the fs_info block. 2 is the first data cluster in any
   FAT.  */
cluster_t next_free_cluster = 2;

/* Number of free clusters in the FAT, for the FSInfo sector of FAT32.
   Counted from the FAT when the file system is mounted if the FSInfo
   block cannot be believed.  */
long fat_free_clusters;

/* Byte offset on the store of the FSInfo sector, FAT32 only.  */
size_t fat_fs_info_offset;

/* Whether the FSInfo sector had the three signatures it must have
   when the file system was mounted.  Only then can it be written.  */
static int fat_fs_info_valid;


/* Read the superblock.  */
void
fat_read_sblock (void)
{
  error_t err;
  size_t read = sizeof(struct boot_sector);

  sblock = malloc (read);
  if (!sblock)
    error (1, errno, "Failed to allocate memory for superblock.");

  err = store_read (store, 0, read, (void **) &sblock, &read);
  if (err)
    error (1, err, "Could not read superblock");

  if (read_word(sblock->id) != BOOT_SECTOR_ID)
    error (1, 0, "Could not find valid superblock");

  /* Parse some important bits of the superblock.  */

  bytes_per_sector = read_word (sblock->bytes_per_sector);
  switch (bytes_per_sector)
    {
    case 512:
      log2_bytes_per_sector = 9;
      break;
      
    case 1024:
      log2_bytes_per_sector = 10;
      break;
	
    case 2048:
      log2_bytes_per_sector = 11;
      break;
      
    case 4096:
      log2_bytes_per_sector = 12;
      break;
      
    default:
      error (1, 0, "Invalid number of bytes per sector");
    };

  sectors_per_cluster = sblock->sectors_per_cluster;
  if (sectors_per_cluster != 1 && sectors_per_cluster != 2
      && sectors_per_cluster != 4 && sectors_per_cluster != 8
      && sectors_per_cluster != 16 && sectors_per_cluster != 32
      && sectors_per_cluster != 64 && sectors_per_cluster != 128)
    error (1, 0, "Invalid number of sectors per cluster");

  bytes_per_cluster = sectors_per_cluster << log2_bytes_per_sector;
  switch (bytes_per_cluster)
    {
    case 512:
      log2_bytes_per_cluster = 9;
      break;
      
    case 1024:
      log2_bytes_per_cluster = 10;
      break;
      
    case 2048:
      log2_bytes_per_cluster = 11;
      break;
      
    case 4096:
      log2_bytes_per_cluster = 12;
      break;
      
    case 8192:
      log2_bytes_per_cluster = 13;
      break;
      
    case 16384:
      log2_bytes_per_cluster = 14;
      break;

    case 32768:
      log2_bytes_per_cluster = 15;
      break;
      
    default:
      error (1, 0, "Invalid number of bytes per cluster");
    };
  
  total_sectors = read_word (sblock->total_sectors_16)
    ?: read_dword (sblock->total_sectors_32);
  if (total_sectors * bytes_per_sector > store->size)
    error (1, 0, "Store is smaller then implied by metadata");
  if (total_sectors == 0)
    error (1, 0, "Number of total sectors is zero");

  if (bytes_per_sector & (store->block_size - 1))
    error (1, 0, "Block size of filesystem is not"
          " a multiple of the block size of the store");

  if (read_word (sblock->reserved_sectors) == 0)
    error (1, 0, "Number of reserved sectors is zero");
  if (sblock->nr_of_fat_tables == 0)
    error (1, 0, "Number of FATs is zero");

  sectors_per_fat = read_word (sblock->sectors_per_fat_16)
    ?: read_dword (sblock->compat.fat32.sectors_per_fat_32);
  if (sectors_per_fat == 0)
    error (1, 0, "Number of sectors per fat is zero");

  /* FAT32 has no region for the root directory: there it is a chain of
     clusters like any other directory.  */
  nr_of_root_dir_sectors = (read_word (sblock->nr_of_root_dirents)
			    * FAT_DIR_REC_LEN + bytes_per_sector - 1)
    / bytes_per_sector;

  first_root_dir_byte = (read_word (sblock->reserved_sectors)
    + (sblock->nr_of_fat_tables * sectors_per_fat)) << log2_bytes_per_sector;
  first_data_sector = (first_root_dir_byte >> log2_bytes_per_sector)
    + nr_of_root_dir_sectors;
  first_data_byte = first_data_sector << log2_bytes_per_sector;

  nr_of_clusters = (total_sectors - first_data_sector) / sectors_per_cluster;

  if (read_word (sblock->sectors_per_fat_16) == 0)
    /* Only FAT32 keeps the size of a FAT in the field of 32 bits.  A
       small one can have fewer clusters than a FAT32 should have, such as
       mkfs.fat -F 32 makes it for an EFI system partition.  */
    fat_type = FAT32;
  else if (nr_of_clusters < FAT12_MAX_NR_OF_CLUSTERS)
    fat_type = FAT12;
  else
    {
      if (nr_of_clusters < FAT16_MAX_NR_OF_CLUSTERS)
	fat_type = FAT16;
      else
	fat_type = FAT32;
    }
  
  if (fat_type == FAT32 && read_word (sblock->compat.fat32.fs_version) != 0)
    error (1, 0, "Incompatible file system version");

  first_fat_sector = 0;
  if (fat_type == FAT32 && read_word (sblock->compat.fat32.extension_flags) & 1<<7)
    {
      first_fat_sector = (read_word (sblock->compat.fat32.extension_flags) & 0x0f);
      if (first_fat_sector > sblock->nr_of_fat_tables)
	error (1, 0, "Active FAT table does not exist");
      first_fat_sector *= sectors_per_fat;
    }
  first_fat_sector += read_word (sblock->reserved_sectors);
  if (fat_type == FAT32)
    fat_fs_info_offset = ((size_t) read_word (sblock->compat.fat32.fs_info_sector)
			  << log2_bytes_per_sector);
}


/* Write NEXT_CLUSTER in the FAT at position CLUSTER.
   You must call this from inside diskfs_catch_exception, with FAT_LOCK
   held.  */
static void
write_next_cluster (cluster_t cluster, cluster_t next_cluster)
{
  loff_t fat_entry_offset;
  cluster_t data;
  cluster_t old_next;

  /* First data cluster is cluster 2.  */
  assert_backtrace (cluster >= 2 && cluster < nr_of_clusters + 2); 

  /* Keep the count of free clusters right as they are given away and
     made free again.  */
  fat_get_next_cluster (cluster, &old_next);
  if (old_next == FAT_FREE_CLUSTER && next_cluster != FAT_FREE_CLUSTER)
    fat_free_clusters--;
  else if (old_next != FAT_FREE_CLUSTER && next_cluster == FAT_FREE_CLUSTER)
    fat_free_clusters++;

  switch (fat_type)
    {
    case FAT12:
      if (next_cluster == FAT_BAD_CLUSTER)
	next_cluster = FAT12_BAD_CLUSTER;
      else if (next_cluster == FAT_EOC)
	next_cluster = FAT12_EOC;

      fat_entry_offset = (cluster * 3) / 2;
      data = read_word (fat_image + fat_entry_offset);
      if (cluster & 1)
	data = (data & 0xf) | ((next_cluster & 0xfff) << 4);
      else
	data = (data & 0xf000) | (next_cluster & 0xfff);

      write_word (fat_image + fat_entry_offset, data);
      break;

    case FAT16:
      if (next_cluster == FAT_BAD_CLUSTER)
	next_cluster = FAT16_BAD_CLUSTER;
      else if (next_cluster == FAT_EOC)
	next_cluster = FAT16_EOC;

      fat_entry_offset = cluster * 2;
      write_word (fat_image + fat_entry_offset, next_cluster);
      break;

    case FAT32:
    default:                             /* To silence gcc warning.  */
      if (next_cluster == FAT_BAD_CLUSTER)
	next_cluster = FAT32_BAD_CLUSTER;
      else if (next_cluster == FAT_EOC)
	next_cluster = FAT32_EOC;

      fat_entry_offset = cluster * 4;
      write_dword (fat_image + fat_entry_offset, next_cluster & 0x0fffffff);
    }
}

/* Write NEXT_CLUSTER in the FAT at position CLUSTER.  A page of the FAT
   which cannot be read or written does not keep FAT_LOCK held; the error
   is returned.  */
static error_t
fat_write_next_cluster (cluster_t cluster, cluster_t next_cluster)
{
  error_t err;

  pthread_mutex_lock (&fat_lock);
  err = diskfs_catch_exception ();
  if (err)
    {
      /* A page of the FAT could not be read.  */
      pthread_mutex_unlock (&fat_lock);
      return err;
    }
  write_next_cluster (cluster, next_cluster);
  diskfs_end_catch_exception ();
  pthread_mutex_unlock (&fat_lock);
  return err;
}

/* Read the FAT entry at position CLUSTER into NEXT_CLUSTER.
   You must call this from inside diskfs_catch_exception.
   Returns 0 (always succeeds).  */
error_t
fat_get_next_cluster(cluster_t cluster, cluster_t *next_cluster)
{
  loff_t fat_entry_offset;

  /* First data cluster is cluster 2.  */
  assert_backtrace (cluster >= 2 && cluster < nr_of_clusters + 2); 

  switch (fat_type)
    {
    case FAT12:
      fat_entry_offset = (cluster * 3) / 2;
      *next_cluster = read_word (fat_image + fat_entry_offset);
      if (cluster & 1)
	*next_cluster = *next_cluster >> 4;
      else
	*next_cluster &= 0xfff;

      if (*next_cluster == FAT12_BAD_CLUSTER)
	*next_cluster = FAT_BAD_CLUSTER;
      else if (*next_cluster >= FAT12_EOC)
	*next_cluster = FAT_EOC;
      break;

    case FAT16:
      fat_entry_offset = cluster * 2;
      *next_cluster = read_word (fat_image + fat_entry_offset);
      if (*next_cluster == FAT16_BAD_CLUSTER)
	*next_cluster = FAT_BAD_CLUSTER;
      else if (*next_cluster >= FAT16_EOC)
	*next_cluster = FAT_EOC;
      break;

    case FAT32:
    default:                             /* To silence gcc warning.  */
      fat_entry_offset = cluster * 4;
      *next_cluster = read_dword (fat_image + fat_entry_offset);
      *next_cluster &= 0x0fffffff;
      if (*next_cluster == FAT32_BAD_CLUSTER)
	*next_cluster = FAT_BAD_CLUSTER;
      else if (*next_cluster >= FAT32_EOC)
	*next_cluster = FAT_EOC;
    }

  return 0;
}

/* Allocate a new cluster, write CONTENT into the FAT at this new
   clusters position.  At success, 0 is returned and CLUSTER contains
   the cluster number allocated.  Otherwise, ENOSPC is returned if the
   filesystem is full, or the error of a page of the FAT which cannot be
   read; FAT_LOCK is free again in either case.  */
error_t
fat_allocate_cluster (cluster_t content, cluster_t *cluster)
{
  error_t err = 0;
  cluster_t old_next_free_cluster;
  int wrapped = 0;
  cluster_t found_cluster = FAT_FREE_CLUSTER;

  assert_backtrace (content != FAT_FREE_CLUSTER);

  pthread_mutex_lock (&fat_lock);
  old_next_free_cluster = next_free_cluster;

  err = diskfs_catch_exception ();
  if (err)
    {
      /* A page of the FAT could not be read.  The place the search
	 reached says nothing about the clusters before it.  */
      next_free_cluster = old_next_free_cluster;
      pthread_mutex_unlock (&fat_lock);
      return err;
    }

  /* Loop over all clusters, starting from next_free_cluster and
     wrapping if reaching the end of the FAT, until we either find an
     unallocated cluster, or we have to give up because all clusters
     are allocated.  */
  do
    {
      cluster_t next_free_content;

      fat_get_next_cluster (next_free_cluster, &next_free_content);

      if (next_free_content == FAT_FREE_CLUSTER)
	found_cluster = next_free_cluster;

      if (++next_free_cluster == nr_of_clusters + 2)
	{
	  next_free_cluster = 2;
	  wrapped = 1;
	}
    }
  while (found_cluster == FAT_FREE_CLUSTER
	 && !(wrapped && next_free_cluster == old_next_free_cluster));

  if (found_cluster != FAT_FREE_CLUSTER)
    {
      *cluster = found_cluster;
      write_next_cluster (found_cluster, content);
    }
  else 
    err = ENOSPC;

  diskfs_end_catch_exception ();
  pthread_mutex_unlock (&fat_lock);
  return err;
}

/* Extend the cluster chain to maximum size or new_last_cluster,
   whatever is less. If we reach the end of the file, and CREATE is
   true, allocate new blocks until there is either no space on the
   device or new_last_cluster are allocated.  (new_last_cluster: 0 is
   the first cluster of the file).  */
error_t
fat_extend_chain (struct node *node, cluster_t new_last_cluster, int create)
{
  error_t err = 0;
  struct disknode *dn = node->dn;
  struct cluster_chain *table;
  int offs;
  cluster_t left, prev_cluster, cluster;

  error_t allocate_new_table(struct cluster_chain **table)
    {
      struct cluster_chain *t;

      t = *table;
      *table = malloc (sizeof (struct cluster_chain));
      if (!*table)
	return ENOMEM;
      (*table)->next = 0;
      if (t)
	dn->last = t->next = *table;
      else
	dn->last = dn->first = *table;
      return 0;
    }
  
  pthread_spin_lock (&dn->chain_extension_lock);

  err = diskfs_catch_exception ();
  if (err)
    {
      /* A page of the FAT could not be read.  */
      pthread_spin_unlock (&dn->chain_extension_lock);
      return err;
    }

  /* If we already have what we need, or we have all clusters that are
     available without allocating new ones, go out.  */
  if (new_last_cluster < dn->length_of_chain
      || (!create && dn->chain_complete))
    {
      diskfs_end_catch_exception ();
      pthread_spin_unlock (&dn->chain_extension_lock);
      return 0;
    }

  left = new_last_cluster + 1 - dn->length_of_chain;

  table = dn->last;
  if (table)
    {
      offs = (dn->length_of_chain - 1) & (CLUSTERS_PER_TABLE - 1);
      prev_cluster = table->cluster[offs];
    }
  else
    {
      offs = CLUSTERS_PER_TABLE - 1;
      prev_cluster = FAT_FREE_CLUSTER;
    }

   while (left)
     {
       if (dn->chain_complete)
	 {
	   err = fat_allocate_cluster(FAT_EOC, &cluster);
	   if (err)
	     break;
	   if (prev_cluster)
	     {
	       err = fat_write_next_cluster(prev_cluster, cluster);
	       if (err)
		 {
		   fat_write_next_cluster (cluster, FAT_FREE_CLUSTER);
		   break;
		 }
	     }
	   else
	     /* XXX: Also write this to dirent structure!  */
	     dn->start_cluster = cluster;
	 }
       else
	 {
	   if (prev_cluster != FAT_FREE_CLUSTER)
	     err = fat_get_next_cluster(prev_cluster, &cluster);
	   else
	     cluster = dn->start_cluster;
	   if (cluster == FAT_EOC || cluster == FAT_FREE_CLUSTER)
	     {
	       dn->chain_complete = 1;
	       if (create)
		 continue;
	       else
		 break;
	     }
	 }
       prev_cluster = cluster;
       offs++;
       if (offs == CLUSTERS_PER_TABLE)
	 {
	   offs = 0;
	   err = allocate_new_table(&table);
	   if (err)
	     break;
	 }
       table->cluster[offs] = cluster;
       dn->length_of_chain++;
       left--;
     }

   if ((loff_t) dn->length_of_chain << log2_bytes_per_cluster
       > node->allocsize)
     node->allocsize = (loff_t) dn->length_of_chain << log2_bytes_per_cluster;

   diskfs_end_catch_exception ();
   pthread_spin_unlock (&dn->chain_extension_lock);
   return err;
}
   
/* Returns in DISK_CLUSTER the disk cluster corresponding to cluster
   CLUSTER in NODE.  If there is no such cluster yet, but CREATE is
   true, then it is created, otherwise EINVAL is returned.  */
error_t
fat_getcluster (struct node *node, cluster_t cluster, int create,
		cluster_t *disk_cluster)
{
  error_t err = 0;
  cluster_t chains_to_go = cluster >> LOG2_CLUSTERS_PER_TABLE;
  cluster_t offs = cluster & (CLUSTERS_PER_TABLE - 1);
  struct cluster_chain *chain;

  if (cluster >= node->dn->length_of_chain)
    {
      err = fat_extend_chain (node, cluster, create);
      if (err)
	return err;
      if (cluster >= node->dn->length_of_chain)
	{
	  assert_backtrace (!create);
	  return EINVAL;
	}
    }
  chain = node->dn->first;
  while (chains_to_go--)
    {
      assert_backtrace (chain);
      chain = chain->next;
    }
  assert_backtrace (chain);
  *disk_cluster = chain->cluster[offs];
  return 0;
}

/* Cut the cluster chain of NODE to CLUSTERS_TO_KEEP clusters and free the
   others.  The caller holds NODE's alloc_lock for writing.
   You must call this from inside diskfs_catch_exception.  */
error_t
fat_truncate_node (struct node *node, cluster_t clusters_to_keep)
{
  error_t err;
  struct disknode *dn = node->dn;
  struct cluster_chain *table, *cut;
  cluster_t pos, end;

  /* The root dir of a FAT12/16 fs is of fixed size, while the root
     dir of a FAT32 fs must never decease to exist.  */
  assert_backtrace (! (((fat_type == FAT12 || fat_type == FAT16) && node == diskfs_root_node)
	     || (fat_type == FAT32 && node == diskfs_root_node && clusters_to_keep == 0)));

  /* Expand the cluster chain, because we have to know the complete tail.  */
  err = fat_extend_chain (node, FAT_EOC, 0);
  if (err)
    return err;

  end = dn->length_of_chain;
  if (clusters_to_keep >= end)
    return 0;

  /* TABLE is the last table that stays, CUT the first one that goes.  */
  table = 0;
  cut = dn->first;
  for (pos = 0; pos < clusters_to_keep; pos += CLUSTERS_PER_TABLE)
    {
      table = cut;
      cut = cut->next;
    }

  /* Truncation happens here.  The node forgets the clusters before they
     become free, so that none is ever in two files.  */
  if (table)
    {
      cluster_t last = (clusters_to_keep - 1) & (CLUSTERS_PER_TABLE - 1);

      err = fat_write_next_cluster (table->cluster[last], FAT_EOC);
      table->next = 0;
    }
  else
    {
      /* Deallocate the complete file.  */
      dn->start_cluster = 0;
      dn->first = 0;
    }
  dn->last = table;
  dn->length_of_chain = clusters_to_keep;

  /* Purge dangling clusters. If we die here, scandisk will have to
     clean up the remains.  First the rest of the last table.  */
  for (pos = clusters_to_keep;
       !err && pos < end && (pos & (CLUSTERS_PER_TABLE - 1)) != 0; pos++)
    err = fat_write_next_cluster (table->cluster[pos & (CLUSTERS_PER_TABLE - 1)],
				  FAT_FREE_CLUSTER);

  /* Then the tables behind it, which are not used any more.  */
  while (cut)
    {
      struct cluster_chain *next = cut->next;
      cluster_t offs;

      for (offs = 0; !err && offs < CLUSTERS_PER_TABLE && pos < end;
	   offs++, pos++)
	err = fat_write_next_cluster (cut->cluster[offs], FAT_FREE_CLUSTER);
      free (cut);
      cut = next;
    }

  return err;
}


/* Count the number of free clusters in the FAT.  */
int
fat_get_freespace (void)
{
  int free_clusters = 0;
  cluster_t curr_cluster;
  cluster_t next_cluster;
  error_t err;

  err = diskfs_catch_exception ();
  if (!err)
    {
      /* First cluster is the 3rd entry in the FAT table.  */
      for (curr_cluster = 2; curr_cluster < nr_of_clusters + 2;
	   curr_cluster++)
	{
	  fat_get_next_cluster (curr_cluster, &next_cluster);
	  if (next_cluster == FAT_FREE_CLUSTER)
	    free_clusters++;
	}
      diskfs_end_catch_exception ();
    }

  return free_clusters;
}

/* Read the FSInfo sector of a FAT32 file system: the count of free
   clusters and where to start looking for a free one.  Called after
   the FAT has been mapped as fat_image.  A block whose signatures are
   not what they should be is not believed, and the count is made by
   walking the FAT.  */
void
fat_read_fs_info (void)
{
  struct fat_fs_info *info;
  char *alloc;
  void *buf;
  size_t read = sizeof (struct fat_fs_info);
  error_t err;

  if (fat_type != FAT32)
    return;

  alloc = malloc (read);
  if (! alloc)
    {
      fat_free_clusters = fat_get_freespace ();
      return;
    }

  buf = alloc;
  err = store_read (store, fat_fs_info_offset >> store->log2_block_size,
		    read, &buf, &read);
  info = buf;
  if (! err && read == sizeof (struct fat_fs_info)
      && read_dword (info->lead_signature) == FAT_FS_INFO_LEAD_SIGNATURE
      && read_dword (info->struct_signature) == FAT_FS_INFO_STRUCT_SIGNATURE
      && read_dword (info->trail_signature) == FAT_FS_INFO_TRAIL_SIGNAURE)
    {
      unsigned long free = read_dword (info->nr_of_free_clusters);
      unsigned long next = read_dword (info->next_free_cluster);

      fat_fs_info_valid = 1;
      if (free != FAT_FS_NR_OF_FREE_CLUSTERS_UNKNOWN
	  && free <= nr_of_clusters)
	fat_free_clusters = free;
      else
	fat_free_clusters = fat_get_freespace ();

      if (next >= 2 && next < nr_of_clusters + 2)
	next_free_cluster = next;
    }
  else
    fat_free_clusters = fat_get_freespace ();

  if (buf && buf != alloc)
    munmap (buf, round_page (sizeof (struct fat_fs_info)));
  free (alloc);
}

/* Write the FSInfo sector of a FAT32 file system with the count of
   free clusters and the next place to look for one.  Called after a
   page of the FAT has been written.  */
void
fat_write_fs_info (void)
{
  struct fat_fs_info info;
  size_t amount;
  error_t err;

  if (fat_type != FAT32 || !fat_fs_info_valid)
    return;

  memset (&info, 0, sizeof info);
  write_dword (info.lead_signature, FAT_FS_INFO_LEAD_SIGNATURE);
  write_dword (info.struct_signature, FAT_FS_INFO_STRUCT_SIGNATURE);
  write_dword (info.nr_of_free_clusters, fat_free_clusters);
  write_dword (info.next_free_cluster, next_free_cluster);
  write_dword (info.trail_signature, FAT_FS_INFO_TRAIL_SIGNAURE);

  err = store_write (store, fat_fs_info_offset >> store->log2_block_size,
		     (void *) &info, sizeof info, &amount);
  if (! err && amount != sizeof info)
    err = EIO;
  if (err)
    error (0, err, "Cannot write the FSInfo sector");
}


/* Is C allowed in a FAT short name?  Letters and digits are handled by
   the caller; these are the special characters DOS allows.  */
static int
fat_short_char (unsigned char c)
{
  switch (c)
    {
    case '$': case '%': case '\'': case '-': case '_': case '@':
    case '~': case '`': case '!': case '(': case ')': case '{':
    case '}': case '^': case '#': case '&':
      return 1;
    default:
      return 0;
    }
}

/* Turn the unix file name UN of length UL into the 11-byte FAT short
   name FN, and set *RESERVED to the value of the reserved byte: the
   lower-case flags Windows and Linux write there when the whole base
   or extension is in lower case.  A name that does not fit 8 + 3
   letters or has a character a short name cannot have is refused:
   ENAMETOOLONG or EINVAL.  */
error_t
fat_from_unix_filename (char *fn, const char *un, int ul,
			unsigned char *reserved)
{
  const char *dot = 0;
  int base_len, ext_len, i;
  int base_lower = 0, base_upper = 0, ext_lower = 0, ext_upper = 0;

  if (ul < 1)
    return EINVAL;

  for (i = 0; i < ul; i++)
    if (un[i] == '.')
      {
	if (dot)
	  return EINVAL;		/* More than one dot.  */
	dot = un + i;
      }

  if (dot)
    {
      base_len = dot - un;
      ext_len = ul - base_len - 1;
    }
  else
    {
      base_len = ul;
      ext_len = 0;
    }

  if (base_len < 1)
    return EINVAL;
  if (base_len > 8 || ext_len > 3)
    return ENAMETOOLONG;

  memset (fn, ' ', 11);

  for (i = 0; i < base_len; i++)
    {
      unsigned char c = un[i];

      if (c >= 'a' && c <= 'z')
	{
	  base_lower = 1;
	  c += 'A' - 'a';
	}
      else if (c >= 'A' && c <= 'Z')
	base_upper = 1;
      else if ((c < '0' || c > '9') && !fat_short_char (c))
	return EINVAL;
      fn[i] = c;
    }

  for (i = 0; i < ext_len; i++)
    {
      unsigned char c = un[base_len + 1 + i];

      if (c >= 'a' && c <= 'z')
	{
	  ext_lower = 1;
	  c += 'A' - 'a';
	}
      else if (c >= 'A' && c <= 'Z')
	ext_upper = 1;
      else if ((c < '0' || c > '9') && !fat_short_char (c))
	return EINVAL;
      fn[8 + i] = c;
    }

  *reserved = 0;
  if (base_lower && !base_upper)
    *reserved |= FAT_DIR_RESERVED_LOWER_BASE;
  if (ext_lower && !ext_upper)
    *reserved |= FAT_DIR_RESERVED_LOWER_EXT;

  return 0;
}

/* FILE must be a buffer with 13 characters.  RESERVED is the reserved
   byte of the directory entry: the lower-case flags.  */
void
fat_to_unix_filename (const char *name, unsigned char reserved, char *file)
{
  int npos;
  int fpos = 0;
  int ext = 0;

  for (npos = 0; npos < 11; npos++)
    {
      unsigned char c = name[npos];

      if (c == ' ')
	{
	  if (ext)
	    break;
	  file[fpos++] = '.';
	  ext = 1;
	  while (npos < 7 && name[npos+1] == ' ')
	    npos++;
	}
      else
	{
	  if (npos == 0 && c == FAT_DIR_NAME_REPLACE_DELETED)
	    c = FAT_DIR_NAME_DELETED;
	  if ((npos < 8 && (reserved & FAT_DIR_RESERVED_LOWER_BASE))
	      || (npos >= 8 && (reserved & FAT_DIR_RESERVED_LOWER_EXT)))
	    if (c >= 'A' && c <= 'Z')
	      c += 'a' - 'A';
	  file[fpos++] = c;
	  if (npos == 7)
	    {
	      file[fpos++] = '.';
	      ext = 1;
	    }
	}
    }
  if (ext && file[fpos-1] == '.')
    file[fpos-1] = '\0';
  else
    file[fpos] = '\0';
}

/* Return Epoch-based time from a MSDOS time/date pair.  */
void
fat_to_epoch (unsigned char *date, unsigned char *time, struct timespec *ts)
{
  struct tm tm;

  /* Date format:
     Bits 0-4: Day of month (1-31).
     Bits 5-8: Month of year (1-12).
     Bits 9-15: Count of years from 1980 (0-127).

     Time format:
     Bits 0-4: 2-second count (0-29).
     Bits 5-10: Minutes (0-59).
     Bits 11-15: Hours (0-23).
  */

  tm.tm_year = (read_word (date) >> 9) + 80;
  tm.tm_mon = ((read_word (date) & 0x1ff) >> 5) - 1;
  tm.tm_mday = read_word (date) & 0x1f;
  tm.tm_hour = (read_word (time) >> 11);
  tm.tm_min = (read_word (time) & 0x7ff) >> 5;
  tm.tm_sec = read_word (time) & 0x1f;
  tm.tm_isdst = 0;

  ts->tv_sec = timegm (&tm);
  ts->tv_nsec = 0;
}

/* Return MSDOS time/date pair from Epoch-based time.  */
void
fat_from_epoch (unsigned char *date, unsigned char *time, time_t *tp)
{
  struct tm *tm;

  pthread_spin_lock (&epoch_to_time_lock);
  tm = gmtime (tp);

  /* Date format:
     Bits 0-4: Day of month (1-31).
     Bits 5-8: Month of year (1-12).
     Bits 9-15: Count of years from 1980 (0-127).

     Time format:
     Bits 0-4: 2-second count (0-29).
     Bits 5-10: Minutes (0-59).
     Bits 11-15: Hours (0-23).
  */

  write_word(date, tm->tm_mday | ((tm->tm_mon + 1) << 5)
	     | ((tm->tm_year - 80) << 9));
  write_word(time, (tm->tm_hour << 11) | (tm->tm_min << 5)
	     | (tm->tm_sec >> 1));
  pthread_spin_unlock (&epoch_to_time_lock);
}
