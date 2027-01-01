/* Write-behind throttling for io_write calls.
   Copyright (C) 2026 Free Software Foundation, Inc.

   This program is free software; you can redistribute it and/or
   modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation; either version 2, or (at
   your option) any later version.

   This program is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
   GNU General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with this program; if not, write to the Free Software
   Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA. */

/* A program writes at the speed of memory.  The periodic sync copies every
   dirty page at once without flushing, so a slow disk falls far behind and
   both the dirty pages and their copies accumulate.  With that much dirty
   memory the machine runs out of free memory and loses pages.  */

#include "priv.h"

#include <unistd.h>
#include <hurd/pager.h>

/* Limit of unsynced file-write data before writers write back: an eighth
   of physical memory, at least 16 MiB.  */
#define WB_LIMIT_DIVISOR 8

static uint64_t wb_gen = 1;
static uint64_t wb_sum = 0;

void
_diskfs_write_behind_begin_sync (void)
{
  __atomic_add_fetch (&wb_gen, 1, __ATOMIC_SEQ_CST);
  __atomic_store_n (&wb_sum, 0, __ATOMIC_SEQ_CST);
}

static loff_t
diskfs_write_behind_limit (void)
{
  static loff_t limit = 0;

  if (limit == 0)
    {
      long pages = sysconf (_SC_PHYS_PAGES);
      long pagesize = sysconf (_SC_PAGESIZE);
      loff_t phys = 0;

      if (pages > 0 && pagesize > 0
	  && (uint64_t) pages < (UINT64_C (1) << 62) / (uint64_t) pagesize)
	phys = (loff_t) pages * pagesize;
      limit = phys / WB_LIMIT_DIVISOR;
      if (limit < DISKFS_WB_PIECE_SIZE)
	limit = DISKFS_WB_PIECE_SIZE;
    }
  return limit;
}

/* Sync [SSTART, SEND) of NP's file map in steps of DISKFS_WB_SYNC_STEP,
   waiting for each step.  NP's lock is held; if RELEASE, not during the
   waits.  The error of a write-back is kept by the pager for the next
   fsync.  */
static void
sync_range (struct node *np, loff_t sstart, loff_t send, int release)
{
  mach_port_t memobj;
  struct pager *pager;
  loff_t off;
  vm_offset_t page_mask;

  if (sstart >= send)
    return;

  /* Without a pager nothing of the file is in memory unwritten; asking for
     the file map would create one (in tmpfs an object).  */
  if (diskfs_get_filemap_pager_struct (np) == NULL)
    return;

  memobj = diskfs_get_filemap (np, VM_PROT_READ);
  if (memobj == MACH_PORT_NULL)
    return;

  /* The right keeps this one.  */
  pager = diskfs_get_filemap_pager_struct (np);
  if (pager == NULL)
    {
      mach_port_deallocate (mach_task_self (), memobj);
      return;
    }

  page_mask = vm_page_size - 1;
  sstart &= ~((loff_t) page_mask);
  send = (send + page_mask) & ~((loff_t) page_mask);

  if (release)
    pthread_mutex_unlock (&np->lock);

  for (off = sstart; off < send; off += DISKFS_WB_SYNC_STEP)
    {
      loff_t step = DISKFS_WB_SYNC_STEP;

      if (off + step > send)
	step = send - off;
      (void) pager_sync_some (pager, (vm_address_t) off, (vm_size_t) step, 1);
    }

  if (release)
    pthread_mutex_lock (&np->lock);

  mach_port_deallocate (mach_task_self (), memobj);
}

/* Take BYTES off the global sum (never below zero) while GEN is current.  */
static void
sub_sum (uint64_t bytes, uint64_t gen)
{
  uint64_t cur = __atomic_load_n (&wb_sum, __ATOMIC_SEQ_CST);

  while (1)
    {
      uint64_t nxt;

      if (__atomic_load_n (&wb_gen, __ATOMIC_SEQ_CST) != gen)
	return;
      nxt = cur < bytes ? 0 : cur - bytes;
      if (__atomic_compare_exchange_n (&wb_sum, &cur, nxt, 0,
				       __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST))
	return;
    }
}

/* Count [START, START + LEN) as written to NP, whose lock is held.  */
void
_diskfs_write_behind_count (struct node *np, loff_t start, loff_t len)
{
  uint64_t gen = __atomic_load_n (&wb_gen, __ATOMIC_SEQ_CST);

  if (len <= 0)
    return;

  if (np->wb_gen != gen)
    {
      np->wb_start = start;
      np->wb_end = start + len;
      np->wb_bytes = len;
      np->wb_gen = gen;
    }
  else
    {
      if (start < np->wb_start)
	np->wb_start = start;
      if (start + len > np->wb_end)
	np->wb_end = start + len;
      np->wb_bytes += (uint64_t) len;
    }

  __atomic_add_fetch (&wb_sum, (uint64_t) len, __ATOMIC_SEQ_CST);
}

/* While more than the limit was written since the last sync, write back
   the oldest part of what was written to NP and wait for it.  NP's lock is
   held.  If RELEASE, it is released during the waits, so that others can
   use the file; the caller must not rely on anything it read before.  */
void
_diskfs_write_behind (struct node *np, int release)
{
  uint64_t limit = diskfs_write_behind_limit ();

  while (1)
    {
      uint64_t gen = __atomic_load_n (&wb_gen, __ATOMIC_SEQ_CST);
      /* Nothing else takes the shares of files which are no longer written
	 to off the sum when the periodic sync is off, so count only the
	 file's own share then.  */
      uint64_t sum = diskfs_sync_interval == 0
	? np->wb_bytes : __atomic_load_n (&wb_sum, __ATOMIC_SEQ_CST);
      uint64_t take_bytes;
      loff_t span, span_take, sstart, send;

      if (np->wb_gen != gen || np->wb_bytes == 0 || sum <= limit)
	break;
      span = np->wb_end - np->wb_start;
      if (span <= 0)
	break;

      /* Write back at least 16 MiB at a time, at most this file's share.  */
      take_bytes = sum - limit;
      if (take_bytes < (uint64_t) DISKFS_WB_PIECE_SIZE)
	take_bytes = (uint64_t) DISKFS_WB_PIECE_SIZE;
      if (take_bytes > np->wb_bytes)
	take_bytes = np->wb_bytes;

      /* [wb_start, wb_end) may be mostly clean under random writes, so
	 take the share off in proportion to the length of the piece.
	 Sequential writing gives span_take == take_bytes.  */
      if (span == (loff_t) np->wb_bytes)
	span_take = (loff_t) take_bytes;
      else
	{
	  /* In pages, for the product to fit.  */
	  uint64_t pages = span / vm_page_size + 1;
	  uint64_t written = np->wb_bytes / vm_page_size + 1;
	  uint64_t take = take_bytes / vm_page_size + 1;

	  span_take = (loff_t) ((pages / written * take
				 + pages % written * take / written)
				* vm_page_size);
	}
      if (span_take <= 0)
	span_take = 1;

      sstart = np->wb_start;
      send = sstart + span_take;
      if (send > np->wb_end)
	send = np->wb_end;

      np->wb_start = send;
      np->wb_bytes -= take_bytes;
      sub_sum (take_bytes, gen);

      sync_range (np, sstart, send, release);
    }
}
