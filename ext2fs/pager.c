/* Pager for ext2fs

   Copyright (C) 1994,95,96,97,98,99,2000,02 Free Software Foundation, Inc.

   Converted for ext2fs by Miles Bader <miles@gnu.org>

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

#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <error.h>
#include <inttypes.h>
#include <hurd/store.h>
#include <mach.h>
#include <mach/gnumach.h>
#include "ext2fs.h"
#include "journal.h"
#include "hurdkit_U.h"

/* XXX */
#include "../libpager/priv.h"
#include "libdiskfs/diskfs.h"

/* A ports bucket to hold disk pager ports.  */
struct port_bucket *disk_pager_bucket;

/* A ports bucket to hold file pager ports.  */
struct port_bucket *file_pager_bucket;

/* Stores a reference to the requests instance used by the file pager so its
   worker threads can be inhibited and resumed.  */
struct pager_requests *file_pager_requests;

/* Guards disknode->pager publication.  A mutex, not a spinlock:
   diskfs_get_filemap creates the pager (allocation, port creation)
   under it on first mapping, so holders can block; spinners would
   burn a CPU meanwhile.  All other sites are ref-and-release.

   Lock order: node_to_page_lock -> libports _ports_lock.  Both
   nesting sites go this way (create in diskfs_get_filemap,
   deref_weak in pager_dropweak, which can complete a deallocate);
   no path takes _ports_lock then node_to_page_lock.  Keep it that
   way: with both sides blocking mutexes, an inversion deadlocks
   where the old spinlock merely livelocked. */
pthread_mutex_t node_to_page_lock = PTHREAD_MUTEX_INITIALIZER;

static int disk_cache_initialized;


#ifdef DONT_CACHE_MEMORY_OBJECTS
#define MAY_CACHE 0
#else
#define MAY_CACHE 1
#endif

/* Pager transfer counters, off by default: each increment takes a
   spinlock on the pager hot path, and nothing reads the counters.
   Define EXT2FS_PAGER_STATS (e.g. CFLAGS=-DEXT2FS_PAGER_STATS) to
   enable them for debugging. */
#ifdef EXT2FS_PAGER_STATS
struct ext2fs_pager_stats
{
  pthread_spinlock_t lock;

  unsigned long disk_pageins;
  unsigned long disk_pageouts;

  unsigned long file_pageins;
  unsigned long file_pagein_reads; /* Device reads done by file pagein */
  unsigned long file_pagein_freed_bufs;	/* Discarded pages */
  unsigned long file_pagein_alloced_bufs; /* Allocated pages */

  unsigned long file_pageouts;

  unsigned long file_page_unlocks;
  unsigned long file_grows;
};

static struct ext2fs_pager_stats ext2s_pager_stats =
  { .lock = PTHREAD_SPINLOCK_INITIALIZER };

#define STAT_INC(field)							      \
do { pthread_spin_lock (&ext2s_pager_stats.lock);			      \
     ext2s_pager_stats.field++;						      \
     pthread_spin_unlock (&ext2s_pager_stats.lock); } while (0)

#else /* !EXT2FS_PAGER_STATS */
#define STAT_INC(field) do { } while (0)
#endif /* EXT2FS_PAGER_STATS */

#ifndef EXT2_BULK_MAX_BLOCKS
#define EXT2_BULK_MAX_BLOCKS 128
#endif  /* EXT2_BULK_MAX_BLOCKS */

static void
disk_cache_info_free_push (struct disk_cache_info *p);
static void disk_cache_info_deferred_promote (void);

#define FREE_PAGE_BUFS 24

/* Pool of single-page buffers for fragmented pageins/pageouts.  The
   pool is a stack of pages: handing out pops the head, freeing pushes
   the page back.  Pages are refilled an arena at a time; the arena
   allocation itself is kept in the stack, so a freed page is reused
   without an mmap/munmap pair (the old code unmapped every freed
   page, paying two VM ops per fragmented transfer and fragmenting
   each arena).  The next pointer lives in the first word of the page
   itself, which is dead while the page is pooled. */
static pthread_mutex_t free_page_bufs_lock = PTHREAD_MUTEX_INITIALIZER;
static void *free_page_bufs;

/* Returns a single page page-aligned buffer.  */
static void *
get_page_buf (void)
{
  void *buf;

  pthread_mutex_lock (&free_page_bufs_lock);
  buf = free_page_bufs;
  if (buf)
    free_page_bufs = *(void **) buf;
  pthread_mutex_unlock (&free_page_bufs_lock);

  if (buf)
    return buf;

  /* Refill: one arena, pushed as a stack, first page handed out. */
  buf = mmap (0, vm_page_size * FREE_PAGE_BUFS,
	      PROT_READ|PROT_WRITE, MAP_ANON, 0, 0);
  if (buf == MAP_FAILED)
    return 0;

  pthread_mutex_lock (&free_page_bufs_lock);
  for (int i = 1; i < FREE_PAGE_BUFS; i++)
    {
      void **slot = (void **) ((char *) buf + i * vm_page_size);
      *slot = free_page_bufs;
      free_page_bufs = slot;
    }
  pthread_mutex_unlock (&free_page_bufs_lock);

  return buf;
}

/* Frees a block returned by get_page_buf: back onto the pool stack,
   so it is reused without a VM round-trip. */
static inline void
free_page_buf (void *buf)
{
  if (!buf)
    return;
  pthread_mutex_lock (&free_page_bufs_lock);
  *(void **) buf = free_page_bufs;
  free_page_bufs = buf;
  pthread_mutex_unlock (&free_page_bufs_lock);
}

/* Find the location on disk of page OFFSET in NODE.  Return the disk block
   in BLOCK (if unallocated, then return 0).  If *LOCK is 0, then a reader
   lock is acquired on NODE's ALLOC_LOCK before doing anything, and left
   locked after the return -- even if an error is returned.  0 is returned
   on success otherwise an error code.  */
static error_t
find_block (struct node *node, vm_offset_t offset,
	    block_t *block, pthread_rwlock_t **lock)
{
  error_t err;

  if (!*lock)
    {
      *lock = &diskfs_node_disknode (node)->alloc_lock;
      pthread_rwlock_rdlock (*lock);
    }

  if (offset + block_size > node->allocsize)
    return EIO;

  err = ext2_getblk (node, offset >> log2_block_size, 0, block);
  if (err == EINVAL)
    /* Don't barf yet if the node is unallocated.  */
    {
      *block = 0;
      err = 0;
    }

  return err;
}

/* Read one page for the pager backing NODE at offset PAGE, into BUF.  This
   may need to read several filesystem blocks to satisfy one page, and tries
   to consolidate the i/o if possible.  */
static error_t
file_pager_read_page (struct node *node, vm_offset_t page,
		      void **buf, int *writelock)
{
  error_t err = 0;
  int offs = 0;
  int partial = 0;		/* A page truncated by the EOF.  */
  pthread_rwlock_t *lock = NULL;
  int left = vm_page_size;
  block_t pending_blocks = 0;
  int num_pending_blocks = 0;

  ext2_debug ("reading inode %llu page %lu[%u]",
	      node->cache_id, page, vm_page_size);

  /* Read the NUM_PENDING_BLOCKS blocks in PENDING_BLOCKS, into the buffer
     pointed to by BUF (allocating it if necessary) at offset OFFS.  OFFS in
     adjusted by the amount read, and NUM_PENDING_BLOCKS is zeroed.  Any read
     error is returned.  */
  error_t do_pending_reads (void)
    {
      if (num_pending_blocks > 0)
	{
	  size_t amount = num_pending_blocks << log2_block_size;
	  /* The buffer we try to read into; on the first read, we pass in a
	     size of zero, so that the read is guaranteed to allocate a new
	     buffer, otherwise, we try to read directly into the tail of the
	     buffer we've already got.  */
	  void *new_buf = *buf + offs;
	  size_t new_len = offs == 0 ? 0 : vm_page_size - offs;

	  STAT_INC (file_pagein_reads);

	  err = journal_store_read (pending_blocks, amount, &new_buf, &new_len);
	  if (err)
	    return err;
	  else if (amount != new_len)
	    return EIO;
	  if (new_buf != *buf + offs)
	    {
	      /* The read went into a different buffer than the one we
                 passed. */
	      if (offs == 0)
		/* First read, make the returned page be our buffer.  */
		*buf = new_buf;
	      else
		/* We've already got some buffer, so copy into it.  */
		{
		  memcpy (*buf + offs, new_buf, new_len);
		  free_page_buf (new_buf); /* Return NEW_BUF to our pool.  */
		  STAT_INC (file_pagein_freed_bufs);
		}
	    }

	  offs += new_len;
	  num_pending_blocks = 0;
	}

      return 0;
    }

  STAT_INC (file_pageins);

  *writelock = 0;

  if (page >= node->allocsize)
    {
      err = EIO;
      left = 0;
    }
  else if (page + left > node->allocsize)
    {
      left = node->allocsize - page;
      partial = 1;
    }

  while (left > 0)
    {
      block_t block;

      err = find_block (node, page, &block, &lock);
      if (err)
	break;

      if (block != pending_blocks + num_pending_blocks)
	{
	  err = do_pending_reads ();
	  if (err)
	    break;
	  pending_blocks = block;
	}

      if (block == 0)
	/* Reading unallocated block, just make a zero-filled one.  */
	{
	  *writelock = 1;
	  if (offs == 0)
	    /* No page allocated to read into yet.  */
	    {
	      *buf = get_page_buf ();
	      if (! *buf)
		break;
	      STAT_INC (file_pagein_alloced_bufs);
	    }
	  memset (*buf + offs, 0, block_size);
	  offs += block_size;
	}
      else
	num_pending_blocks++;

      page += block_size;
      left -= block_size;
    }

  if (!err && num_pending_blocks > 0)
    err = do_pending_reads();

  if (!err && partial && !*writelock)
    diskfs_node_disknode (node)->last_page_partially_writable = 1;

  if (lock)
    pthread_rwlock_unlock (lock);

  return err;
}

struct pending_blocks
{
  /* The block number of the first of the blocks.  */
  block_t block;
  /* How many blocks we have.  */
  off_t num;
  /* A (page-aligned) buffer pointing to the data we're dealing with.  */
  void *buf;
  /* And an offset into BUF.  */
  int offs;
  /* Whether BUF is a page of the disk cache rather than of a file.  */
  int disk_cache;
};

/* Write any pending blocks in PB.  If WROTE is non-NULL, store there
   the number of bytes the store actually accepted, so a failed run
   reports only its completed prefix.  */
static error_t
pending_blocks_write (struct pending_blocks *pb, size_t *wrote)
{
  if (wrote)
    *wrote = 0;

  if (pb->num > 0)
    {
      error_t err;
      size_t length = pb->num << log2_block_size;
      size_t amount = 0;

      ext2_debug ("writing block %u[%ld]", pb->block, pb->num);

      if (pb->offs > 0)
	/* Put what we're going to write into a page-aligned buffer.  */
	{
	  void *page_buf = get_page_buf ();
	  if (!page_buf)
	    return ENOMEM;
	  memcpy ((void *)page_buf, pb->buf + pb->offs, length);
	  err = journal_store_write (pb->block, length, page_buf, &amount,
				     pb->disk_cache);
	  free_page_buf (page_buf);
	}
      else
	err = journal_store_write (pb->block, length, pb->buf, &amount,
				   pb->disk_cache);

      if (amount > length)
	amount = length;
      if (wrote)
	*wrote = amount;
      if (err)
	return err;
      else if (amount != length)
	return EIO;

      pb->offs += length;
      pb->num = 0;
    }

  return 0;
}

static void
pending_blocks_init (struct pending_blocks *pb, void *buf, int disk_cache)
{
  pb->buf = buf;
  pb->disk_cache = disk_cache;
  pb->block = 0;
  pb->num = 0;
  pb->offs = 0;
}

/* Skip writing the next block in PB's buffer (writing out any previous
   blocks if necessary).  */
static error_t
pending_blocks_skip (struct pending_blocks *pb)
{
  error_t err = pending_blocks_write (pb, NULL);
  pb->offs += block_size;
  return err;
}

/* Add the disk block BLOCK to the list of destination disk blocks pending in
   PB.  */
static error_t
pending_blocks_add (struct pending_blocks *pb, block_t block)
{
  if (block != pb->block + pb->num)
    {
      error_t err = pending_blocks_write (pb, NULL);
      if (err)
	return err;
      pb->block = block;
    }
  pb->num++;
  return 0;
}

/* Bulk write across [offset, offset + length).  We coalesce strictly
   consecutive blocks into a single device write.  The run ends on the
   first non-consecutive block or when we hit the configured cap.
   Nothing is kept from one run to the next but the progress, as the lock
   is released between them: the file can be cut off then, and its blocks
   can belong to another file.
   We report partial progress via *written (page-aligned).  */
static error_t
file_pager_write_pages (struct node *node,
			vm_offset_t offset,
			vm_address_t buf,
			vm_size_t length,
			vm_size_t *written)
{
  error_t err = 0;
  vm_size_t done = 0;		/* bytes successfully issued to the store */
  pthread_rwlock_t *lock = &diskfs_node_disknode (node)->alloc_lock;
  const unsigned max_blocks = EXT2_BULK_MAX_BLOCKS;

  if (written)
    *written = 0;

  while (done < length)
    {
      pthread_rwlock_rdlock (lock);

      /* Recompute clipping against allocsize each iteration.  */
      vm_size_t left = length - done;
      if (offset + done >= node->allocsize)
	{
	  pthread_rwlock_unlock (lock);
	  break;
	}
      if (offset + done + left > node->allocsize)
	left = node->allocsize - (offset + done);
      if (left == 0)
	{
	  pthread_rwlock_unlock (lock);
	  break;
	}

      /* Build one run of strictly consecutive on-disk blocks.  */
      struct pending_blocks pb;
      vm_size_t built = 0;
      vm_size_t blocks_built = 0;
      block_t prev = 0;
      block_t blk = 0;
      int add_flushed = 0;

      pending_blocks_init (&pb, (void *) (buf + done), 0);

      while (blocks_built < max_blocks && built < left)
	{
	  error_t ferr =
	    find_block (node, offset + done + built, &blk, &lock);
	  if (ferr)
	    {
	      err = ferr;
	      break;
	    }

	  assert_backtrace (blk);

	  if (prev != 0 && blk != prev + 1)
	    /* Non-consecutive: the next outer run begins here.  */
	    break;

	  /* Extend the run by one block.  */
	  ferr = pending_blocks_add (&pb, blk);
	  if (ferr)
	    {
	      err = ferr;
	      add_flushed = 1;
	      break;
	    }

	  prev = blk;
	  built += block_size;
	  blocks_built++;
	}

      /* Flush exactly one coalesced run; even if the loop broke early,
         we may have a valid prefix to push.  If pending_blocks_add
         already tried and failed to flush on a discontinuity, do not
         retry the same blocks here.  */
      vm_size_t run_written = 0;
      if (!add_flushed)
	{
	  error_t werr = pending_blocks_write (&pb, &run_written);
	  if (!err)
	    err = werr;
	}

      pthread_rwlock_unlock (lock);
      /* Advance only by the bytes the store actually accepted.  A
	 failed bulk write must not report its pages as written.  */
      if (run_written > built)
	run_written = built;
      run_written -= run_written % vm_page_size;
      done += run_written;

      /* Stop on error. */
      if (err)
	break;
    }

  if (written)
    {
      vm_size_t w = done;
      if (w > length)
	w = length;
      /* libpager expects progress aligned to whole pages.  */
      w -= (w % vm_page_size);
      *written = w;
    }

  return err;
}

/* Strong override: only FILE_DATA uses bulk; others keep per-page path.  */
error_t
pager_write_pages (struct user_pager_info *pager,
                   vm_offset_t offset,
                   vm_address_t data,
                   vm_size_t length,
                   vm_size_t *written)
{
  /* libpager will just hand this off to the pager_write_page. */
  if (pager->type != FILE_DATA)
    return EOPNOTSUPP;

  return file_pager_write_pages (pager->node, offset, data, length, written);
}


/* Write one page for the pager backing NODE, at OFFSET, into BUF.  This
   may need to write several filesystem blocks to satisfy one page, and tries
   to consolidate the i/o if possible.  */
static error_t
file_pager_write_page (struct node *node, vm_offset_t offset, void *buf)
{
  error_t err = 0;
  struct pending_blocks pb;
  pthread_rwlock_t *lock = &diskfs_node_disknode (node)->alloc_lock;
  block_t block;
  int left = vm_page_size;

  pending_blocks_init (&pb, buf, 0);

  /* Holding diskfs_node_disknode (node)->alloc_lock effectively locks NODE->allocsize,
     at least for the cases we care about: pager_unlock_page,
     diskfs_grow and diskfs_truncate.  */
  pthread_rwlock_rdlock (&diskfs_node_disknode (node)->alloc_lock);

  if (offset >= node->allocsize)
    left = 0;
  else if (offset + left > node->allocsize)
    left = node->allocsize - offset;

  ext2_debug ("writing inode %d page %d[%d]", node->cache_id, offset, left);

  STAT_INC (file_pageouts);

  while (left > 0)
    {
      err = find_block (node, offset, &block, &lock);
      if (err)
	break;
      /* pager_unlock_page etc. have allocated it */
      assert_backtrace (block);
      err = pending_blocks_add (&pb, block);
      if (err)
	break;
      offset += block_size;
      left -= block_size;
    }

  if (!err)
    err = pending_blocks_write (&pb, NULL);

  pthread_rwlock_unlock (&diskfs_node_disknode (node)->alloc_lock);

  return err;
}

static error_t
disk_pager_read_page (vm_offset_t page, void **buf, int *writelock)
{
  error_t err;
  size_t length = vm_page_size, read = 0;
  store_offset_t offset = page, dev_end = store->size;
  int index = offset >> log2_block_size;

  pthread_mutex_lock (&disk_cache_lock);
  offset = ((store_offset_t) disk_cache_info[index].block << log2_block_size)
    + offset % block_size;
  disk_cache_info[index].flags |= DC_INCORE;
  disk_cache_info[index].flags &=~ DC_UNTOUCHED;
#ifdef DEBUG_DISK_CACHE
  disk_cache_info[index].last_read = disk_cache_info[index].block;
  disk_cache_info[index].last_read_xor
    = disk_cache_info[index].block ^ DISK_CACHE_LAST_READ_XOR;
#endif
  pthread_mutex_unlock (&disk_cache_lock);

  ext2_debug ("(%lld)", offset >> log2_block_size);

  if (offset + vm_page_size > dev_end)
    length = dev_end - offset;

  err = journal_store_read (offset >> log2_block_size, length, buf, &read);
  if (read != length)
    return EIO;

  if (!err && length != vm_page_size)
    memset ((void *)(*buf + length), 0, vm_page_size - length);

  *writelock = 0;

  return err;
}

static error_t
disk_pager_write_page (vm_offset_t page, void *buf)
{
  error_t err = 0;
  size_t length = vm_page_size, amount;
  store_offset_t offset = page, dev_end = store->size;
  int index = offset >> log2_block_size;

  pthread_mutex_lock (&disk_cache_lock);
  assert_backtrace (disk_cache_info[index].block != DC_NO_BLOCK);
  offset = ((store_offset_t) disk_cache_info[index].block << log2_block_size)
    + offset % block_size;
#ifdef DEBUG_DISK_CACHE			/* Not strictly needed.  */
  assert_backtrace ((disk_cache_info[index].last_read ^ DISK_CACHE_LAST_READ_XOR)
	  == disk_cache_info[index].last_read_xor);
  assert_backtrace (disk_cache_info[index].last_read
	  == disk_cache_info[index].block);
#endif
  pthread_mutex_unlock (&disk_cache_lock);

  if (offset + vm_page_size > dev_end)
    length = dev_end - offset;

  /* The kernel copies a page it only cleans (a sync) before it asks
     us to write it, and clears the original's dirty bit then.  An edit
     made between the copy and this callback therefore never reaches
     the copy, yet writing the copy home overwrites the edit: a deleted
     inode's dtime staged just before a sync is lost this way, while
     its bitmap bit is still cleared, so e2fsck reports a zero-dtime
     deleted inode.  The disk cache page is the live one, so when the
     kernel keeps its copy resident write that instead: it is at least
     as new as the delivered copy.  An evicting writeback delivers the
     page itself, and stays as it is.  With a journal, do not
     substitute: journal_store_write's hazard check decides per block
     whether the delivered copy may replace the transaction shadow,
     and feeding it live bytes would sweep an edit into a transaction
     that never reserved it.  (block_size == vm_page_size is enforced
     by disk_cache_init, so one slot is exactly this page.) */
  if (pager_write_keeps_page () && !ext2_journal)
    {
      /* Pin via disk_cache_block_ref_mapped: it returns NULL while
   the slot is being re-associated (DC_UNTOUCHED), so the
   ref/deref pairing below can never trip _disk_cache_block_deref's
   !DC_UNTOUCHED assert, and the returned pointer is by
   construction still this block's slot.  Without a pin the slot
   could be re-associated to another block across the copy. */
      char *live = disk_cache_block_ref_mapped (boffs_block (offset));

      if (live && live == (char *) disk_cache + (index << log2_block_size))
	{
	  vm_page_data_t live_copy;

	  /* Read without faulting: this worker would have to service
	     the data_request for its own evicted disk-cache page.  If
	     the page is unavailable, the delivered snapshot is newer
	     than any edit that could have faulted the page in.  */
	  if (vm_page_read_if_present (mach_task_self (),
				       (vm_address_t) live,
				       live_copy) == KERN_SUCCESS)
	    {
	      size_t live_len = length < vm_page_size ? length : vm_page_size;

	      if (memcmp (buf, live_copy, live_len) != 0)
		memcpy (buf, live_copy, live_len);
	    }
	}

      if (live)
	_disk_cache_block_deref (live);
    }

  ext2_debug ("writing disk page %lld[%zu]", offset, length);

  STAT_INC (disk_pageouts);

  if (modified_global_blocks)
    /* Be picky about which blocks in a page that we write.  */
    {
      struct pending_blocks pb;

      pending_blocks_init (&pb, buf, 1);

      while (length > 0 && !err)
	{
	  block_t block = boffs_block (offset);

	  /* We don't clear the block modified bit here because this paging
	     write request may not be the same one that actually set the bit,
	     and our copy of the page may be out of date; we have to leave
	     the bit on in case a paging write request corresponding to the
	     modification comes along later.  The bit is only actually ever
	     cleared if the block is allocated to a file, so this results in
	     excess writes of blocks from modified pages.  Unfortunately I
	     know of no way to get arount this given the current external
	     paging interface.  XXXX */
	  if (test_bit (block, modified_global_blocks))
	    /* This block may have been modified, so write it out.  */
	    err = pending_blocks_add (&pb, block);
	  else
	    /* Otherwise just skip it.  */
	    err = pending_blocks_skip (&pb);

	  offset += block_size;
	  length -= block_size;
	}

      if (!err)
	err = pending_blocks_write (&pb, NULL);
    }
  else
    {
      block_t start_block = offset >> log2_block_size;
      err = journal_store_write (start_block, length, buf, &amount, 1);
      if (!err && length != amount)
	err = EIO;
    }

  return err;
}

static void
disk_pager_notify_evict (vm_offset_t page)
{
  unsigned long index = page >> log2_block_size;

  ext2_debug ("(block %lu)", index);

  pthread_mutex_lock (&disk_cache_lock);
  disk_cache_info[index].flags &= ~DC_INCORE;
  if (disk_cache_info[index].ref_count == 0 &&
      !(disk_cache_info[index].flags & DC_DONT_REUSE))
    disk_cache_info_free_push (&disk_cache_info[index]);
  /* A deferred slot may just have become reusable. */
  disk_cache_info_deferred_promote ();
  pthread_mutex_unlock (&disk_cache_lock);
}

/* Satisfy a pager read request for either the disk pager or file pager
   PAGER, to the page at offset PAGE into BUF.  WRITELOCK should be set if
   the pager should make the page writeable.  */
error_t
pager_read_page (struct user_pager_info *pager, vm_offset_t page,
		 vm_address_t *buf, int *writelock)
{
  if (pager->type == DISK)
    return disk_pager_read_page (page, (void **)buf, writelock);
  else
    return file_pager_read_page (pager->node, page, (void **)buf, writelock);
}

/* When memory is short, the kernel has pages written back which nobody
   syncs.  If such a write fails, the data is gone, so the error is kept for
   the next fsync of the file and for the next sync of the filesystem.

   It is not known to which file a page of the disk pager belongs.  If one
   gets lost, the next fsync of every file in use returns an error, and the
   filesystem needs a check.  */
static pthread_mutex_t lost_write_lock = PTHREAD_MUTEX_INITIALIZER;
static error_t lost_write_error;	/* for the next sync, or 0 */
static unsigned lost_disk_writes;	/* of the disk pager, ever */

/* Set up the part of NODE which is about lost writes.  */
void
ext2_init_write_error (struct node *node)
{
  struct disknode *dn = diskfs_node_disknode (node);

  pthread_mutex_lock (&lost_write_lock);
  dn->write_error = 0;
  dn->disk_writes_seen = lost_disk_writes;
  pthread_mutex_unlock (&lost_write_lock);
}

/* None of NODE's pages matters any more.  */
void
ext2_forget_write_error (struct node *node)
{
  pthread_mutex_lock (&lost_write_lock);
  diskfs_node_disknode (node)->write_error = 0;
  pthread_mutex_unlock (&lost_write_lock);
}

/* Return the error of a write which NODE needed and which failed since the
   last call, or 0.  */
static error_t
take_node_write_error (struct node *node)
{
  struct disknode *dn = diskfs_node_disknode (node);

  pthread_mutex_lock (&lost_write_lock);
  error_t err = dn->write_error;
  if (!err && dn->disk_writes_seen != lost_disk_writes)
    err = EIO;
  dn->write_error = 0;
  dn->disk_writes_seen = lost_disk_writes;
  pthread_mutex_unlock (&lost_write_lock);

  return err;
}

/* The same for the whole filesystem.  */
static error_t
take_write_error (void)
{
  pthread_mutex_lock (&lost_write_lock);
  error_t err = lost_write_error;
  lost_write_error = 0;
  pthread_mutex_unlock (&lost_write_lock);

  return err;
}

/* Whether a write of the disk pager has ever failed.  */
int
ext2_lost_disk_writes (void)
{
  pthread_mutex_lock (&lost_write_lock);
  int lost = lost_disk_writes != 0;
  pthread_mutex_unlock (&lost_write_lock);

  return lost;
}

/* Satisfy a pager write request for either the disk pager or file pager
   PAGER, from the page at offset PAGE from BUF.  */
error_t
pager_write_page (struct user_pager_info *pager, vm_offset_t page,
		  vm_address_t buf)
{
  error_t err;

  if (pager->type == DISK)
    err = disk_pager_write_page (page, (void *)buf);
  else
    err = file_pager_write_page (pager->node, page, (void *)buf);

  if (err)
    {
      /* The store may return Mach errors, which mean nothing to a user.  */
      error_t kept = (err == ENOSPC || err == EDQUOT) ? err : EIO;

      pthread_mutex_lock (&lost_write_lock);
      if (pager->type == DISK)
	lost_disk_writes++;
      else if (!diskfs_node_disknode (pager->node)->write_error)
	diskfs_node_disknode (pager->node)->write_error = kept;
      if (!lost_write_error)
	lost_write_error = kept;
      pthread_mutex_unlock (&lost_write_lock);
    }

  return err;
}

void
pager_notify_evict (struct user_pager_info *pager, vm_offset_t page)
{
  if (pager->type == DISK)
    disk_pager_notify_evict (page);
}


/* Make page PAGE writable, at least up to ALLOCSIZE.  This function and
   diskfs_grow are the only places that blocks are actually added to the
   file.  */
error_t
pager_unlock_page (struct user_pager_info *pager, vm_offset_t page)
{
  if (pager->type == DISK)
    return 0;
  else
    {
      error_t err;
      volatile int partial_page;
      struct node *node = pager->node;
      struct disknode *dn = diskfs_node_disknode (node);

      /* Block allocation below dirties bitmaps, group descriptors and
	       indirect blocks.  Open one handle here so every block this page
	       needs lands in one transaction. Mark this
	       thread so that start never waits on a draining commit.  */
      journal_thread_set_pager (1);
      diskfs_transaction_t *txn = diskfs_journal_start_transaction ();

      pthread_rwlock_wrlock (&dn->alloc_lock);

      partial_page = (page + vm_page_size > node->allocsize);

      err = diskfs_catch_exception ();
      if (!err)
	{
	  block_t block = page >> log2_block_size;
	  int left = (partial_page ? node->allocsize - page : vm_page_size);

	  while (left > 0)
	    {
	      block_t disk_block;
	      err = ext2_getblk (node, block++, 1, &disk_block);
	      if (err)
		break;
	      left -= block_size;
	    }
	  diskfs_end_catch_exception ();
	}

      if (partial_page)
	/* If an error occurred, this page still isn't writable; otherwise,
	   since it's at the end of the file, it's now partially writable.  */
	dn->last_page_partially_writable = !err;
      else if (page + vm_page_size == node->allocsize)
	/* This makes the last page writable, which ends exactly at the end
	   of the file.  If any error occurred, the page still isn't
	   writable, and if not, then the whole thing is writable.  */
	dn->last_page_partially_writable = 0;

#ifdef EXT2FS_DEBUG
      if (dn->last_page_partially_writable)
	ext2_debug ("made page %u[%lu] in inode %d partially writable",
		    page, node->allocsize - page, node->cache_id);
      else
	ext2_debug ("made page %u[%u] in inode %d writable",
		    page, vm_page_size, node->cache_id);
#endif

      STAT_INC (file_page_unlocks);

      pthread_rwlock_unlock (&dn->alloc_lock);
      diskfs_journal_stop_transaction (txn);
      journal_thread_set_pager (0);

      if (err == ENOSPC)
	ext2_warning ("This filesystem is out of space.");
      else if (err)
	ext2_warning ("inode=%" PRIu64 ", page=0x%lx: %s",
		      node->cache_id, (unsigned long)page, strerror (err));

      return err;
    }
}

/* Grow the disk allocated to locked node NODE to be at least SIZE bytes, and
   set NODE->allocsize to the actual allocated size.  (If the allocated size
   is already SIZE bytes, do nothing.)  CRED identifies the user responsible
   for the call.  */
error_t
diskfs_grow (struct node *node, off_t size, struct protid *cred)
{
  diskfs_check_readonly ();
  assert_backtrace (!diskfs_readonly);

  if (size > node->allocsize)
    {
      error_t err = 0;
      off_t old_size;
      volatile off_t new_size;
      volatile block_t end_block;
      block_t new_end_block;
      struct disknode *dn = diskfs_node_disknode (node);

      pthread_rwlock_wrlock (&dn->alloc_lock);

      old_size = node->allocsize;
      new_size = round_block (size);

      /* The first unallocated blocks after the old and new ends of the
	 file, respectively.  */
      end_block = old_size >> log2_block_size;
      new_end_block = new_size >> log2_block_size;

      if (new_end_block > end_block)
	{
	  /* The first block of the first unallocate page after the old end
	     of the file.  If LAST_PAGE_PARTIALLY_WRITABLE is true, any
	     blocks between this and END_BLOCK were unallocated, but are
	     considered `unlocked' -- that is pager_unlock_page has been
	     called on the page they're in.  Since after this grow the pager
	     will expect them to be writable, we'd better allocate them.  */
	  block_t old_page_end_block =
	    round_page (old_size) >> log2_block_size;

	  ext2_debug ("growing inode %d to %lu bytes (from %lu)", node->cache_id,
		      new_size, old_size);

	  if (dn->last_page_partially_writable
	      && old_page_end_block > end_block)
	    {
	      volatile block_t writable_end =
		(old_page_end_block > new_end_block
		 ? new_end_block
		 : old_page_end_block);

	      ext2_debug ("extending writable page %u by %d blocks"
			  "; first new block = %u",
			  trunc_page (old_size),
			  writable_end - end_block,
			  end_block);

	      err = diskfs_catch_exception ();
	      if (! err)
		{
		  while (!err && end_block < writable_end)
		    {
		      block_t disk_block;
		      err = ext2_getblk (node, end_block++, 1, &disk_block);
		    }
		  diskfs_end_catch_exception ();
		}

	      if (! err)
		/* Reflect how much we allocated successfully.  */
		new_size = end_block << log2_block_size;
	      else
		/* See if it's still valid to say this.  */
		dn->last_page_partially_writable =
		  (old_page_end_block > end_block);
	    }
	}

      STAT_INC (file_grows);

      ext2_debug ("new size: %ld%s.", new_size,
		  dn->last_page_partially_writable
		  ? " (last page writable)": "");
      if (err)
	ext2_warning ("inode=%" PRIu64 ", target=%" PRIi64 ": %s",
		      node->cache_id, new_size, strerror (err));

      node->allocsize = new_size;

      pthread_rwlock_unlock (&dn->alloc_lock);

      return err;
    }
  else
    return 0;
}

/* This syncs a single file (NODE) to disk.  Wait for all I/O to complete
   if WAIT is set.  NODE->lock must be held.  Returns the first
   writeback error (pager sync or pokel sync), or 0. */
error_t
ext2_sync_node (struct node *node, int wait)
{
  struct pager *pager;
  diskfs_transaction_t *txn;
  error_t err = 0;

  /* File data is not journaled, so a file's pages are written back here.
     With a journal, a directory's blocks are: the commit makes its edits
     durable, and checkpointing or the next writeback takes them home.
     Syncing its pages would only send them to the journal again, to be
     intercepted and copied, after every edit.  */
  if (!ext2_journal || !S_ISDIR (node->dn_stat.st_mode))
    {
      pthread_mutex_lock (&node_to_page_lock);
      pager = diskfs_node_disknode (node)->pager;
      if (pager)
	ports_port_ref (pager);
      pthread_mutex_unlock (&node_to_page_lock);

      if (pager)
	{
	  err = pager_sync (pager, wait);
	  ports_port_deref (pager);
	}
    }

  if (ext2_journal)
    /* Indirect blocks and the inode are journaled too, so the same goes
       for them.  A caller that needs them durable commits its
       transaction.  The one that waits without committing,
       diskfs_truncate zeroing the end of the last block, needs only the
       data above on disk; waiting here would make the inode update force
       a commit.  */
    wait = 0;
  {
    error_t perr = pokel_sync_or_release
      (&diskfs_node_disknode (node)->indir_pokel, wait);

    if (perr && !err)
      err = perr;
  }

  /* Every caller holds a handle except diskfs_S_file_sync, which opens
     none around the writeback above (holding one there would stall every
     other start for as long as a commit waited for it) and holds no node
     lock here, so this start may wait.  For the others it nests.  */
  txn = diskfs_journal_start_transaction ();
  diskfs_node_update (node, wait);
  diskfs_journal_stop_transaction (txn);

  return err;
}

/* The same, but if WAIT is set, also return the error of a write which this
   file needed and which failed since the last such call. */
error_t
diskfs_file_update_error (struct node *node, int wait)
{
  error_t err = ext2_sync_node (node, wait);

  if (wait)
    {
      error_t lost = take_node_write_error (node);

      if (!err)
	err = lost;
    }

  return err;
}

/* Compatibility shim for the historical void entry point. */
void
diskfs_file_update (struct node *node, int wait)
{
  ext2_sync_node (node, wait);
}

/* Invalidate any pager data associated with NODE.  */
void
flush_node_pager (struct node *node)
{
  struct pager *pager;
  struct disknode *dn = diskfs_node_disknode (node);

  pthread_mutex_lock (&node_to_page_lock);
  pager = dn->pager;
  if (pager)
    ports_port_ref (pager);
  pthread_mutex_unlock (&node_to_page_lock);

  if (pager)
    {
      pager_flush (pager, 1);
      ports_port_deref (pager);
    }
}


/* Return in *OFFSET and *SIZE the minimum valid address the pager will
   accept and the size of the object.  */
inline error_t
pager_report_extent (struct user_pager_info *pager,
		     vm_address_t *offset, vm_size_t *size)
{
  assert_backtrace (pager->type == DISK || pager->type == FILE_DATA);

  *offset = 0;

  if (pager->type == DISK)
    *size = store->size;
  else
    *size = pager->node->allocsize;

  return 0;
}

/* This is called when a pager is being deallocated after all extant send
   rights have been destroyed.  */
void
pager_clear_user_data (struct user_pager_info *upi)
{
  if (upi->type == FILE_DATA)
    {
      struct pager *pager;

      pthread_mutex_lock (&node_to_page_lock);
      pager = diskfs_node_disknode (upi->node)->pager;
      assert_backtrace (!pager || pager_get_upi (pager) != upi);
      pthread_mutex_unlock (&node_to_page_lock);

      /* Dropping the last reference can write the node back, which starts
	 a journal transaction on this pager thread.  */
      journal_thread_set_pager (1);
      diskfs_nrele_light (upi->node);
      journal_thread_set_pager (0);
    }
}

/* Whether somebody holds a hard reference to PAGER.  */
static int
pager_in_use (struct pager *pager)
{
  struct port_info *pi = (struct port_info *) pager;

  return refcounts_hard_references (&pi->refcounts) != 0;
}

/* This will be called when the ports library wants to drop weak references.
   The pager library creates no weak references itself.  If the user doesn't
   either, then it's OK for this function to do nothing.  */
void
pager_dropweak (struct user_pager_info *upi)
{
  if (upi->type == FILE_DATA)
    {
      struct pager *pager;

      pthread_mutex_lock (&node_to_page_lock);
      pager = diskfs_node_disknode (upi->node)->pager;
      /* The last reference went before we got the lock, and
	 diskfs_get_filemap may have given the pager out again since.  Then
	 it has to stay the file's pager: the kernel can have pages of it
	 which are not on the disk yet, and a second pager would not know
	 of them.  When this new reference goes, we are called again.  */
      if (pager && pager_get_upi (pager) == upi
	  && ! pager_in_use (pager))
	{
	  diskfs_node_disknode (upi->node)->pager = NULL;
	  ports_port_deref_weak (pager);
	}
      pthread_mutex_unlock (&node_to_page_lock);
    }
}

/* Cached blocks from disk.  */
void *disk_cache;

/* DISK_CACHE size in bytes and blocks.  */
store_offset_t disk_cache_size;
int disk_cache_blocks;

/* block num --> pointer to in-memory block */
hurd_ihash_t disk_cache_bptr;
/* Cached blocks' info.  */
struct disk_cache_info *disk_cache_info;
/* Lock for these structures.  */
pthread_mutex_t disk_cache_lock;
/* Fired when a re-association is done.  */
pthread_cond_t disk_cache_reassociation;

/* Linked lists of potentially unused blocks: the reusable stack,
   and a deferred list for entries pop found temporarily unusable
   (still incore or still referenced).  Deferred entries return to
   the reusable stack when their last reference drops or their page
   is evicted; without the deferred list pop discarded them for
   good, leaking slots out of the cache until it starved. */
static struct disk_cache_info *disk_cache_info_free;
static struct disk_cache_info *disk_cache_info_deferred;
static int disk_cache_deferred_dirty;
static pthread_mutex_t disk_cache_info_free_lock;

/* Get a reusable entry.  Must be called with disk_cache_lock
   held, which also serializes the flags/ref_count checks below
   against deref and evict updates.

   Entries that turn out to be temporarily unusable (still incore:
   the kernel has not evicted the page yet, so the slot cannot be
   re-associated; or still referenced) are moved to the deferred
   list instead of being dropped, and come back when the condition
   clears (see disk_cache_info_deferred_promote).  DC_FIXED entries
   never legitimately reach the free list (push filters them), so
   one appearing here is returned to the deferred list as well; it
   simply never promotes. */
static struct disk_cache_info *
disk_cache_info_free_pop (void)
{
  struct disk_cache_info *p;

  for (;;)
    {
      pthread_mutex_lock (&disk_cache_info_free_lock);
      p = disk_cache_info_free;
      if (p)
	{
	  disk_cache_info_free = p->next;
	  p->next = NULL;
	}
      pthread_mutex_unlock (&disk_cache_info_free_lock);

      if (!p)
	return NULL;

      if (!(p->flags & DC_DONT_REUSE) && p->ref_count == 0)
	return p;

      /* Temporarily unusable: park it, do not lose it. */
      pthread_mutex_lock (&disk_cache_info_free_lock);
      p->next = disk_cache_info_deferred;
      disk_cache_info_deferred = p;
      p->flags |= DC_DEFERRED;
      disk_cache_deferred_dirty = 1;
      pthread_mutex_unlock (&disk_cache_info_free_lock);
    }
}

/* Sweep deferred entries that have become reusable onto the free
   stack.  Called with disk_cache_lock held (from deref and evict).

   The dirty flag makes the common path O(1): deref/evict already
   unlink+push the slot they touched (disk_cache_info_free_push), so
   this only has to handle entries that became reusable without a
   deref/evict of their own slot -- parked (and flagged dirty) by
   pop while they were, say, in core, then evicted or unreferenced
   through some other path.  With no park since the last sweep,
   nothing new can have become reusable, so skip the walk entirely;
   without the gate every deref would pay an O(deferred) scan for as
   long as pinned slots sit parked, which is exactly the churn case
   parking exists for.  Promoted entries clear DC_DEFERRED. */
static void
disk_cache_info_deferred_promote (void)
{
  pthread_mutex_lock (&disk_cache_info_free_lock);
  if (!disk_cache_deferred_dirty)
    {
      pthread_mutex_unlock (&disk_cache_info_free_lock);
      return;
    }
  struct disk_cache_info **link = &disk_cache_info_deferred;
  while (*link)
    {
      struct disk_cache_info *p = *link;
      if (!(p->flags & DC_DONT_REUSE) && p->ref_count == 0)
	{
	  *link = p->next;
	  p->flags &= ~DC_DEFERRED;
	  p->next = disk_cache_info_free;
	  disk_cache_info_free = p;
	}
      else
	link = &p->next;
    }
  disk_cache_deferred_dirty = 0;
  pthread_mutex_unlock (&disk_cache_info_free_lock);
}

/* Unlink P from the deferred list.  Called with
   disk_cache_info_free_lock held and P flagged DC_DEFERRED.  A slot
   must be on at most one list: deref/evict push a slot whose last
   reference just dropped, but the same slot may still sit on the
   deferred list (pop parked it while it was pinned).  Pushing it
   without unlinking first would put it on both lists, and promote
   would then follow a stale deferred link into a slot already
   re-associated. */
static void
disk_cache_info_deferred_remove (struct disk_cache_info *p)
{
  struct disk_cache_info **link = &disk_cache_info_deferred;
  while (*link)
    {
      if (*link == p)
	{
	  *link = p->next;
	  p->flags &= ~DC_DEFERRED;
	  /* The remover owns the entry now: clear its link so the
	     caller's free_push guard (!next) does not mistake the
	     stale deferred successor for membership and skip the
	     push, leaking the slot off both lists. */
	  p->next = NULL;
	  return;
	}
      link = &(*link)->next;
    }
  /* Flagged deferred but not found: membership is maintained under
     the same lock, so this is a bookkeeping bug, not a race. */
  assert_backtrace (0);
}

/* Add P to the list of potentially re-usable entries.  If P is on
   the deferred list it is unlinked first (which clears its link),
   then pushed unless already on the free list (next non-NULL).
   Callers hold disk_cache_lock, and next is only written under
   disk_cache_info_free_lock, so the test is stable.  The DC_DEFERRED
   bit keeps the common case (P was never parked) from walking the
   deferred list on every push. */
static void
disk_cache_info_free_push (struct disk_cache_info *p)
{
  pthread_mutex_lock (&disk_cache_info_free_lock);
  if (p->flags & DC_DEFERRED)
    disk_cache_info_deferred_remove (p);
  if (! p->next)
    {
      p->next = disk_cache_info_free;
      disk_cache_info_free = p;
    }
  pthread_mutex_unlock (&disk_cache_info_free_lock);
}

/* Finish mapping initialization. */
static void
disk_cache_init (void)
{
  if (block_size != vm_page_size)
    ext2_panic ("Block size %u != vm_page_size %lu",
		block_size, (unsigned long)vm_page_size);
  if (sizeof (vm_page_data_t) != vm_page_size)
    ext2_panic ("vm_page_data_t size %zu != vm_page_size %lu",
		sizeof (vm_page_data_t), (unsigned long)vm_page_size);

  pthread_mutex_init (&disk_cache_lock, NULL);
  pthread_cond_init (&disk_cache_reassociation, NULL);
  pthread_mutex_init (&disk_cache_info_free_lock, NULL);

  /* Allocate space for block num -> in-memory pointer mapping.  */
  if (hurd_ihash_create (&disk_cache_bptr, HURD_IHASH_NO_LOCP))
    ext2_panic ("Can't allocate memory for disk_pager_bptr");

  /* Allocate space for disk cache blocks' info.  */
  disk_cache_info = malloc ((sizeof *disk_cache_info) * disk_cache_blocks);
  if (!disk_cache_info)
    ext2_panic ("Cannot allocate space for disk cache info");

  /* Initialize disk_cache_info.  Start with the last entry so that
     the first ends up at the front of the free list.  This keeps the
     assertions at the end of this function happy.  */
  for (int i = disk_cache_blocks - 1; i >= 0; i--)
    {
      disk_cache_info[i].block = DC_NO_BLOCK;
      disk_cache_info[i].flags = 0;
      disk_cache_info[i].ref_count = 0;
      disk_cache_info[i].next = NULL;
      disk_cache_info_free_push (&disk_cache_info[i]);
#ifdef DEBUG_DISK_CACHE
      disk_cache_info[i].last_read = DC_NO_BLOCK;
      disk_cache_info[i].last_read_xor
	= DC_NO_BLOCK ^ DISK_CACHE_LAST_READ_XOR;
#endif
    }

  /* Map the superblock and the block group descriptors.  */
  block_t fixed_first = boffs_block (SBLOCK_OFFS);
  block_t fixed_last = fixed_first
    + (round_block ((sizeof *group_desc_image) * groups_count)
       >> log2_block_size);
  ext2_debug ("%u-%u\n", fixed_first, fixed_last);
  assert_backtrace (fixed_last - fixed_first + 1 <= (block_t)disk_cache_blocks + 3);
  for (block_t i = fixed_first; i <= fixed_last; i++)
    {
      disk_cache_block_ref (i);
      assert_backtrace (disk_cache_info[i-fixed_first].block == i);
      disk_cache_info[i-fixed_first].flags |= DC_FIXED;
    }
  disk_cache_initialized = 1;
}

/* Return unused in-core pages so their slots become reusable.
   Called with no locks held.  Order matters: pokes hold the only
   references keeping dirty metadata blocks out of the free list, so
   sync the pokel first.  Then hand back everything from the first
   non-fixed slot in one RPC (the old code paid one RPC per
   contiguous run, plus a touch-all sweep that faulted evicted pages
   back in just to learn they were gone; DC_INCORE tracking already
   says which slots are reusable, and the caller re-checks the free
   list after the evictions this provokes).

   Progress is not guaranteed: a lost eviction notification leaves a
   slot DC_INCORE for good, and the return fails while the pager is
   not NORMAL.  Retrying with no sleep would spin under global_lock,
   so failed returns sleep at once and repeated no-progress rounds
   count up in disk_cache_starve_rounds (reset on a successful pop)
   and sleep every few rounds. */
static int disk_cache_starve_rounds;
static void
disk_cache_return_unused (void)
{
  pthread_mutex_lock (&disk_cache_lock);
  int any_incore = 0;
  int fixed_end_index = group_desc_block_end;
  for (int index = 0; index < disk_cache_blocks; index++)
    {
      /* Slots below group_desc_block_end are the DC_FIXED
	 superblock/group-descriptor slots mapped by disk_cache_init;
	 the whole-cache return below must not include them.  */
      assert_backtrace ((index < fixed_end_index)
			== !!(disk_cache_info[index].flags & DC_FIXED));
      if ((disk_cache_info[index].flags & DC_INCORE)
	  && ! disk_cache_info[index].ref_count)
	{
	  any_incore = 1;
	  break;
	}
    }
  pthread_mutex_unlock (&disk_cache_lock);

  /* Release poke references first so dirty blocks join the free
     list; in the starving case this is the only way slots free up,
     so sync and give holders a moment before the caller retries. */
  pokel_sync_or_release (&global_pokel, 1);

  if (!any_incore)
    {
      ext2_debug ("ext2fs: disk cache is starving\n");
      sleep (1);
      return;
    }

  vm_offset_t fixed_end = (vm_offset_t) group_desc_block_end
    << log2_block_size;
  if (fixed_end >= disk_cache_size)
    {
      sleep (1);
      return;
    }

  error_t err = pager_return_some (diskfs_disk_pager, fixed_end,
				    disk_cache_size - fixed_end, 1);
  if (err)
    {
      ext2_debug ("ext2fs: disk cache return failed: %s\n",
		  strerror (err));
      sleep (1);
      return;
    }

  if (++disk_cache_starve_rounds >= 4)
    {
      disk_cache_starve_rounds = 0;
      sleep (1);
    }
}

/* If BLOCK is mapped, add a reference to it and return a pointer to
   it, and otherwise return NULL.  Never maps a block, or waits for one:
   safe where disk_cache_block_ref's reclaiming is not.  */
void *
disk_cache_block_ref_mapped (block_t block)
{
  void *ptr;

  pthread_mutex_lock (&disk_cache_lock);
  ptr = hurd_ihash_find (disk_cache_bptr, block);
  if (ptr)
    {
      int index = bptr_index (ptr);

      /* Being mapped to it right now: not yet.  */
      if (disk_cache_info[index].flags & DC_UNTOUCHED)
	ptr = NULL;
      else
	{
	  assert_backtrace (disk_cache_info[index].ref_count + 1
			    > disk_cache_info[index].ref_count);
	  disk_cache_info[index].ref_count++;
	}
    }
  pthread_mutex_unlock (&disk_cache_lock);
  return ptr;
}

/* Map block and return pointer to it.  */
void *
disk_cache_block_ref (block_t block)
{
  struct disk_cache_info *info;
  int index;
  void *bptr;
  hurd_ihash_locp_t slot;

  /* Trap trying to map superblock, block group descriptor table, or beyond the end */
  if (disk_cache_initialized)
    assert_backtrace (block >= group_desc_block_end
		   && block < store->size >> log2_block_size);

  ext2_debug ("(%u)", block);

retry_ref:
  pthread_mutex_lock (&disk_cache_lock);

  bptr = hurd_ihash_locp_find (disk_cache_bptr, block, &slot);
  if (bptr)
    /* Already mapped.  */
    {
      index = bptr_index (bptr);

      /* In process of re-associating?  */
      if (disk_cache_info[index].flags & DC_UNTOUCHED)
	{
	  /* Wait re-association to finish.  */
	  pthread_cond_wait (&disk_cache_reassociation, &disk_cache_lock);
	  pthread_mutex_unlock (&disk_cache_lock);

#if 0
	  printf ("Re-association -- wait finished.\n");
#endif

	  goto retry_ref;
	}

      /* Just increment reference and return.  */
      assert_backtrace (disk_cache_info[index].ref_count + 1
	      > disk_cache_info[index].ref_count);
      disk_cache_info[index].ref_count++;

      ext2_debug ("cached %u -> %d (ref_count = %hu, flags = %#hx, ptr = %p)",
		  disk_cache_info[index].block, index,
		  disk_cache_info[index].ref_count,
		  disk_cache_info[index].flags, bptr);

      pthread_mutex_unlock (&disk_cache_lock);

      return bptr;
    }

  /* Search for a block that is not in core and is not referenced.  */
  info = disk_cache_info_free_pop ();

  /* Is suitable place found?  */
  if (info == NULL)
    /* No place is found.  Try to release some blocks and try
       again.  */
    {
      ext2_debug ("flush %u -> %d", disk_cache_info[index].block, index);

      pthread_mutex_unlock (&disk_cache_lock);

      disk_cache_return_unused ();

      goto retry_ref;
    }

  /* Suitable place is found: starvation rounds are over. */
  disk_cache_starve_rounds = 0;
  index = info - disk_cache_info;

  /* Calculate pointer to data.  */
  bptr = (char *)disk_cache + (index << log2_block_size);
  ext2_debug ("map %u -> %d (%p)", block, index, bptr);

  /* This pager_return_some is used only to set PM_FORCEREAD for the
     page.  DC_UNTOUCHED is set so that we catch if someone has
     referenced the block while we didn't hold disk_cache_lock.  */
  disk_cache_info[index].flags |= DC_UNTOUCHED;

#if 0 /* XXX: Let's see if this is needed at all.  */

  pthread_mutex_unlock (&disk_cache_lock);
  pager_return_some (diskfs_disk_pager, bptr - disk_cache, vm_page_size, 1);
  pthread_mutex_lock (&disk_cache_lock);

  /* Has someone used our bptr?  Has someone mapped requested block
     while we have unlocked disk_cache_lock?  If so, environment has
     changed and we have to restart operation.  */
  if ((! (disk_cache_info[index].flags & DC_UNTOUCHED))
      || hurd_ihash_find (disk_cache_bptr, block))
    {
      pthread_mutex_unlock (&disk_cache_lock);
      goto retry_ref;
    }

#elif 0

  /* XXX: Use libpager internals.  */

  pthread_mutex_lock (&diskfs_disk_pager->interlock);
  int page = (bptr - disk_cache) / vm_page_size;
  assert_backtrace (page >= 0);
  int is_incore = (page < diskfs_disk_pager->pagemapsize
		   && (diskfs_disk_pager->pagemap[page] & PM_INCORE));
  pthread_mutex_unlock (&diskfs_disk_pager->interlock);
  if (is_incore)
    {
      pthread_mutex_unlock (&disk_cache_lock);
      printf ("INCORE\n");
      goto retry_ref;
    }

#endif

  /* Re-associate.  */

  /* New association.  */
  if (hurd_ihash_locp_add (disk_cache_bptr, slot, block, bptr))
    ext2_panic ("Couldn't hurd_ihash_locp_add new disk block");
  if (disk_cache_info[index].block != DC_NO_BLOCK)
    /* Remove old association.  */
    hurd_ihash_remove (disk_cache_bptr, disk_cache_info[index].block);
  assert_backtrace (! (disk_cache_info[index].flags & DC_DONT_REUSE & ~DC_UNTOUCHED));
  disk_cache_info[index].block = block;
  assert_backtrace (! disk_cache_info[index].ref_count);
  disk_cache_info[index].ref_count = 1;

  /* All data structures are set up.  */
  pthread_mutex_unlock (&disk_cache_lock);

  /* Try to read page.  */
  *(volatile char *) bptr;

  /* Check if it's actually read.  */
  pthread_mutex_lock (&disk_cache_lock);
  if (disk_cache_info[index].flags & DC_UNTOUCHED)
    /* It's not read.  */
    {
      /* Remove newly created association.  */
      hurd_ihash_remove (disk_cache_bptr, block);
      disk_cache_info[index].block = DC_NO_BLOCK;
      disk_cache_info[index].flags &=~ DC_UNTOUCHED;
      disk_cache_info[index].ref_count = 0;
      pthread_mutex_unlock (&disk_cache_lock);

      /* Prepare next time association of this page to succeed.  */
      pager_flush_some (diskfs_disk_pager, bptr - disk_cache,
			vm_page_size, 0);

#if 0
      printf ("Re-association failed.\n");
#endif

      goto retry_ref;
    }

  /* Re-association was successful.  */
  pthread_cond_broadcast (&disk_cache_reassociation);

  pthread_mutex_unlock (&disk_cache_lock);

  ext2_debug ("(%u) = %p", block, bptr);
  return bptr;
}

void
disk_cache_block_ref_ptr (void *ptr)
{
  int index;

  pthread_mutex_lock (&disk_cache_lock);
  index = bptr_index (ptr);
  assert_backtrace (disk_cache_info[index].ref_count >= 1);
  assert_backtrace (disk_cache_info[index].ref_count + 1
	  > disk_cache_info[index].ref_count);
  disk_cache_info[index].ref_count++;
  assert_backtrace (! (disk_cache_info[index].flags & DC_UNTOUCHED));
  ext2_debug ("(%p) (ref_count = %hu, flags = %#hx)",
	      ptr,
	      disk_cache_info[index].ref_count,
	      disk_cache_info[index].flags);
  pthread_mutex_unlock (&disk_cache_lock);
}

void
_disk_cache_block_deref (void *ptr)
{
  int index;

  assert_backtrace (disk_cache <= ptr && ptr <= disk_cache + disk_cache_size);

  pthread_mutex_lock (&disk_cache_lock);
  index = bptr_index (ptr);
  ext2_debug ("(%p) (ref_count = %hu, flags = %#hx)",
	      ptr,
	      disk_cache_info[index].ref_count - 1,
	      disk_cache_info[index].flags);
  assert_backtrace (! (disk_cache_info[index].flags & DC_UNTOUCHED));
  assert_backtrace (disk_cache_info[index].ref_count >= 1);
  disk_cache_info[index].ref_count--;
  if (disk_cache_info[index].ref_count == 0 &&
      !(disk_cache_info[index].flags & DC_DONT_REUSE))
    disk_cache_info_free_push (&disk_cache_info[index]);
  /* A deferred slot may just have become reusable. */
  disk_cache_info_deferred_promote ();
  pthread_mutex_unlock (&disk_cache_lock);
}

/* Not used.  */
int
disk_cache_block_is_ref (block_t block)
{
  int ref;
  void *ptr;

  pthread_mutex_lock (&disk_cache_lock);
  ptr = hurd_ihash_find (disk_cache_bptr, block);
  if (ptr == NULL)
    ref = 0;
  else				/* XXX: Should check for DC_UNTOUCHED too.  */
    ref = disk_cache_info[bptr_index (ptr)].ref_count;
  pthread_mutex_unlock (&disk_cache_lock);

  return ref;
}

/* Create the disk pager, and the file pager.  */
void
create_disk_pager (void)
{
  error_t err;

  /* The disk pager.  */
  struct user_pager_info *upi = malloc (sizeof (struct user_pager_info));
  if (!upi)
    ext2_panic ("can't create disk pager: %s", strerror (errno));
  upi->type = DISK;
  disk_pager_bucket = ports_create_bucket ();
  if (!disk_pager_bucket)
    ext2_panic ("can't create disk pager bucket: %s", strerror (errno));
  get_hypermetadata ();
  disk_cache_blocks = DISK_CACHE_BLOCKS;
  disk_cache_size = disk_cache_blocks << log2_block_size;
  diskfs_start_disk_pager (upi, disk_pager_bucket, MAY_CACHE, 1,
			   disk_cache_size, &disk_cache);
  disk_cache_init ();

  /* The file pager.  */
  file_pager_bucket = ports_create_bucket ();
  if (!file_pager_bucket)
    ext2_panic ("can't create file pager bucket: %s", strerror (errno));

  /* Start libpagers worker threads.  */
  err = pager_start_workers (file_pager_bucket, &file_pager_requests);
  if (err)
    ext2_panic ("can't create libpager worker threads: %s", strerror (err));
}

error_t
inhibit_ext2_pager (void)
{
  error_t err;

  /* The file pager can rely on the disk pager, so inhibit the file
     pager first.  */

  err = pager_inhibit_workers (file_pager_requests);
  if (err)
    return err;

  err = pager_inhibit_workers (diskfs_disk_pager_requests);
  /* We don't want only one pager disabled.  */
  if (err)
    pager_resume_workers (file_pager_requests);

  return err;
}

void
resume_ext2_pager (void)
{
  pager_resume_workers (diskfs_disk_pager_requests);
  pager_resume_workers (file_pager_requests);
}

/* Call this to create a FILE_DATA pager and return a send right.
   NODE must be locked.  */
mach_port_t
diskfs_get_filemap (struct node *node, vm_prot_t prot)
{
  struct pager *pager;
  mach_port_t right;

  assert_backtrace (S_ISDIR (node->dn_stat.st_mode)
	  || S_ISREG (node->dn_stat.st_mode)
	  || (S_ISLNK (node->dn_stat.st_mode)));

  pthread_mutex_lock (&node_to_page_lock);

  pager = diskfs_node_disknode (node)->pager;
  if (pager)
    {
      ports_port_ref (pager);
      pager_get_upi (pager)->max_prot |= prot;
    }
  else
    {
      struct user_pager_info *upi;
      pager = pager_create_alloc (sizeof *upi, file_pager_bucket,
                                  MAY_CACHE, MEMORY_OBJECT_COPY_DELAY, 0);
      if (pager == NULL)
        {
          pthread_mutex_unlock (&node_to_page_lock);
          return MACH_PORT_NULL;
        }

      upi = pager_get_upi (pager);
      upi->type = FILE_DATA;
      upi->node = node;
      upi->max_prot = prot;
      diskfs_nref_light (node);
      diskfs_node_disknode (node)->pager = pager;

      /* A weak reference for being part of the node.  */
      ports_port_ref_weak (pager);
    }

  pthread_mutex_unlock (&node_to_page_lock);

  if (prot & VM_PROT_WRITE)
    right = ports_get_send_right (pager);
  else
    right = pager_create_ro_port (pager);

  ports_port_deref (pager);

  assert_backtrace (MACH_PORT_VALID (right));

  return right;
}

/* Call this when we should turn off caching so that unused memory object
   ports get freed.  */
void
drop_pager_softrefs (struct node *node)
{
  struct pager *pager;

  pthread_mutex_lock (&node_to_page_lock);
  pager = diskfs_node_disknode (node)->pager;
  if (pager)
    ports_port_ref (pager);
  pthread_mutex_unlock (&node_to_page_lock);

  if (MAY_CACHE && pager)
    {
      /* As in diskfs_file_update, a directory's blocks are journaled.  A
	 sync would also write copies of its pages that the kernel keeps
	 and takes now, and a copy can reach the journal after a newer
	 edit went home and its transaction retired: the edit is undone
	 on disk.  Without caching, the kernel returns the dirty pages
	 when the object goes.  */
      if (!ext2_journal || !S_ISDIR (node->dn_stat.st_mode))
	pager_sync (pager, 0);
      pager_change_attributes (pager, 0, MEMORY_OBJECT_COPY_DELAY, 0);
    }
  if (pager)
    ports_port_deref (pager);
}

/* Call this when we should turn on caching because it's no longer
   important for unused memory object ports to get freed.  */
void
allow_pager_softrefs (struct node *node)
{
  struct pager *pager;

  pthread_mutex_lock (&node_to_page_lock);
  pager = diskfs_node_disknode (node)->pager;
  if (pager)
    ports_port_ref (pager);
  pthread_mutex_unlock (&node_to_page_lock);

  if (MAY_CACHE && pager)
    pager_change_attributes (pager, 1, MEMORY_OBJECT_COPY_DELAY, 0);
  if (pager)
    ports_port_deref (pager);
}

/* Call this to find out the struct pager * corresponding to the
   FILE_DATA pager of inode IP.  This should be used *only* as a subsequent
   argument to register_memory_fault_area, and will be deleted when
   the kernel interface is fixed.  NODE must be locked.  */
struct pager *
diskfs_get_filemap_pager_struct (struct node *node)
{
  /* This is safe because pager can't be cleared; there must be
     an active mapping for this to be called. */
  return diskfs_node_disknode (node)->pager;
}

/* Shutdown all the pagers (except the disk pager). */
void
diskfs_shutdown_pager (void)
{
  error_t shutdown_one (void *v_p)
    {
      struct pager *p = v_p;
      pager_shutdown (p);
      return 0;
    }


  /* As in diskfs_sync_everything, commit the inodes first.  */
  diskfs_transaction_t *txn = diskfs_journal_start_transaction ();
  write_all_disknodes ();
  diskfs_journal_commit_transaction (txn);

  ports_bucket_iterate (file_pager_bucket, shutdown_one);

  /* With a journal too: the commit's flush came before the file data.  */
  error_t err = store_sync (store);
  if (err && err != EOPNOTSUPP && err != D_INVALID_OPERATION)
    ext2_warning ("device flush failed: %s", strerror (err));

  /* Despite the name of this function, we never actually shutdown the disk
     pager, just make sure it's synced. */
}

/* Sync all the pagers.  Returns the first writeback or device
   flush error seen, or 0 if everything reached the backing store:
   callers that promise durability (syncfs, shutdown) must not
   report success over a page that never landed. */
error_t
diskfs_sync_everything (int wait)
{
  error_t first_err = 0;

  error_t sync_one (void *v_p)
    {
      struct pager *p = v_p;
      /* As in diskfs_file_update, a directory's blocks are journaled.  */
      if (!ext2_journal || !S_ISDIR (pager_get_upi (p)->node->dn_stat.st_mode))
	{
	  error_t err = pager_sync (p, wait);

	  if (err && !first_err)
	    first_err = err;
	}
      return 0;
    }

  /* Commit the inodes before syncing the file pagers.  File data is not
     journaled, and its blocks were allocated when the pages were
     unlocked, so the pager writes change no metadata.  Syncing them can
     take minutes for a large dirty file under memory pressure, and a
     commit waits for every open handle: holding one through the sync
     stalled every commit, and every RPC waiting for the next
     transaction, until it ended.  */
  diskfs_transaction_t *txn = diskfs_journal_start_transaction ();
  write_all_disknodes ();
  diskfs_journal_commit_transaction (txn);

  ports_bucket_iterate (file_pager_bucket, sync_one);

  /* Do things on the the disk pager.  */
  {
    error_t err = pokel_sync_or_release (&global_pokel, wait);

    if (err && !first_err)
      first_err = err;
  }
  /* With a journal too: the commit's flush came before the file data.  */
  if (wait)
    {
      error_t err = take_write_error ();
      if (err && !first_err)
	first_err = err;

      err = store_sync (store);
      if (err && err != EOPNOTSUPP && err != D_INVALID_OPERATION)
        {
          ext2_warning ("device flush failed: %s", strerror (err));
          if (!first_err)
            first_err = err;
        }
    }

  return first_err;
}

static void
disable_caching (void)
{
  error_t block_cache (void *arg)
    {
      struct pager *p = arg;

      pager_change_attributes (p, 0, MEMORY_OBJECT_COPY_DELAY, 1);
      return 0;
    }

  /* Loop through the pagers and turn off caching one by one,
     synchronously.  That should cause termination of each pager. */
  ports_bucket_iterate (disk_pager_bucket, block_cache);
  ports_bucket_iterate (file_pager_bucket, block_cache);
}

static void
enable_caching (void)
{
  error_t enable_cache (void *arg)
    {
      struct pager *p = arg;
      struct user_pager_info *upi = pager_get_upi (p);

      pager_change_attributes (p, 1, MEMORY_OBJECT_COPY_DELAY, 0);

      /* It's possible that we didn't have caching on before, because
	 the user here is the only reference to the underlying node
	 (actually, that's quite likely inside this particular
	 routine), and if that node has no links.  So dinkle the node
	 ref counting scheme here, which will cause caching to be
	 turned off, if that's really necessary.  */
      if (upi->type == FILE_DATA)
	{
	  /* For an unlinked file, the release writes the node back and
	     can drop it.  No lock is held here.  */
	  diskfs_transaction_t *txn = diskfs_journal_start_transaction ();
	  diskfs_nref (upi->node);
	  diskfs_nrele (upi->node);
	  diskfs_journal_stop_transaction (txn);
	}

      return 0;
    }

  ports_bucket_iterate (disk_pager_bucket, enable_cache);
  ports_bucket_iterate (file_pager_bucket, enable_cache);
}

/* Tell diskfs if there are pagers exported, and if none, then
   prevent any new ones from showing up.  */
int
diskfs_pager_users (void)
{
  int npagers = ports_count_bucket (file_pager_bucket);

  if (npagers == 0)
    return 0;

  if (MAY_CACHE)
    {
      disable_caching ();

      /* Give it a second; the kernel doesn't actually shutdown
	 immediately.  XXX */
      sleep (1);

      npagers = ports_count_bucket (file_pager_bucket);
      if (npagers == 0)
	return 0;

      /* Darn, there are actual honest users.  Turn caching back on,
	 and return failure. */
      enable_caching ();
    }

  ports_enable_bucket (file_pager_bucket);

  return 1;
}

/* Return the bitwise or of the maximum prot parameter (the second arg to
   diskfs_get_filemap) for all active user pagers. */
vm_prot_t
diskfs_max_user_pager_prot (void)
{
  vm_prot_t max_prot = 0;
  int npagers = ports_count_bucket (file_pager_bucket);

  if (npagers > 0)
    {
      error_t add_pager_max_prot (void *v_p)
	{
	  struct pager *p = v_p;
	  struct user_pager_info *upi = pager_get_upi (p);
	  max_prot |= upi->max_prot;
	  /* Stop iterating if MAX_PROT is as filled as it's going to get. */
	  return max_prot == (VM_PROT_READ|VM_PROT_WRITE|VM_PROT_EXECUTE);
	}

      disable_caching ();		/* Make any silly pagers go away. */

      /* Give it a second; the kernel doesn't actually shutdown
	 immediately.  XXX */
      sleep (1);

      ports_bucket_iterate (file_pager_bucket, add_pager_max_prot);

      enable_caching ();
    }

  ports_enable_bucket (file_pager_bucket);

  return max_prot;
}
