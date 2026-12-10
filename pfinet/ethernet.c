/*
   Copyright (C) 1995, 1996, 1998, 1999, 2000, 2002, 2007
     Free Software Foundation, Inc.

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

/* Do not include glue-include/linux/errno.h */
#define _HACK_ERRNO_H
#include "pfinet.h"

#include <device/device.h>
#include <device/net_status.h>
#include <netinet/in.h>
#include <string.h>
#include <error.h>
#include <fcntl.h>
#include <unistd.h>

#include <linux/netdevice.h>
#include <linux/etherdevice.h>
#include <linux/if_arp.h>
#include <time.h>

/* Async TX queue bound, tied to the stack send-buffer accounting by
   spec: queued bytes must not exceed what the stack already charges
   sockets via SK_WMEM_MAX (linux-src/include/linux/skbuff.h), so the
   queue can never hold more than the sndbuf accounting permits. The
   charge itself (skb_set_owner_w / sock_wfree) stays with the stack;
   this bound is a second, hard cap for ownerless frames (ARP, ICMP),
   which carry no wmem charge. */
#define ETHER_TX_QUEUE_MAX_BYTES SK_WMEM_MAX

/* device_write latency histogram buckets in microseconds, per the
   pfinet performance plan Stage 0 instrumentation item: <10, <50,
   <200, else. Index 3 is the >=200us (else) bucket. */
#define ETHER_TX_HIST_BUCKETS 4

/* Histogram sampling stride: each gettimeofday is a Mach RPC on this
   libc, so clocking every frame taxes the TX thread's critical path
   (gdb samples during SSH TX caught it in host_get_time64). One
   sample per ETHER_TX_HIST_STRIDE frames keeps the bucket ratios
   meaningful at ~1/64 of the clock cost; histogram counts are
   samples, not frames. */
#define ETHER_TX_HIST_STRIDE 64

struct port_class *etherreadclass;

struct ether_device
{
  struct ether_device *next;
  device_t ether_port;
  struct port_info *readpt;
  mach_port_t readptname;
  struct device dev;

  /* Async TX queue (Stage 1). ethernet_xmit runs under global_lock in
     the old stack and must never block on the synchronous device_write
     RPC, so it only enqueues here; the TX thread performs the RPC and
     frees the skb. Invariants:
       - FIFO single consumer preserves frame order.
       - Queued skbs are owned by the queue/TX thread; hard_start_xmit
         returning 0 means "taken" (dev_queue_xmit frees only on
         nonzero, and the qdisc stub installed by dev_init_scheduler
         has no enqueue hook, so this path is the only caller).
       - Lock ordering: queue lock is a leaf. The TX thread takes no
         global_lock; enqueue takes queue lock under global_lock but
         never the reverse, so no queue->global ordering exists. */
  pthread_mutex_t tx_lock;
  pthread_cond_t tx_cond;
  struct sk_buff *tx_head;
  struct sk_buff *tx_tail;
  unsigned long tx_queued_bytes;
  int tx_closing;
  pthread_t tx_thread;
  int tx_thread_started;

  /* Stage 0 counters. RX counters are written only by the single
     demuxer thread; TX counters only by the single TX thread (plus
     enqueue-side increments under tx_lock). Unsigned long, read
     racily by the stats printer: a torn value only skews a bench
     printout, never control flow. */
  unsigned long cnt_rx_frames;
  unsigned long cnt_rx_bytes;
  unsigned long cnt_rx_alloc_fail;
  unsigned long cnt_tx_enqueued;
  unsigned long cnt_tx_bytes;
  unsigned long cnt_tx_queue_drop;
  unsigned long cnt_tx_reopen;
  unsigned long tx_hist[ETHER_TX_HIST_BUCKETS];
  unsigned long tx_hist_stride_count;
};

/* Linked list of all ethernet devices.  */
struct ether_device *ether_dev;

struct enet_statistics retbuf;


/* Mach doesn't provide this.  DAMN. */
struct enet_statistics *
ethernet_get_stats (struct device *dev)
{
  return &retbuf;
}

int
ethernet_stop (struct device *dev)
{
  return 0;
}

void
ethernet_set_multi (struct device *dev)
{
}

static filter_t ether_filter[] =
{
#ifdef NETF_IN
  /* We have to tell the packet filtering code that we're interested in
     incoming packets.  */
  NETF_IN, /* Header.  */
#endif
  NETF_PUSHLIT | NETF_NOP,
  1
};
static int ether_filter_len = sizeof (ether_filter) / sizeof (short);

static struct bpf_insn bpf_ether_filter[] =
{
    {NETF_IN|NETF_BPF, 0, 0, 0},		/* Header. */
    {BPF_LD|BPF_H|BPF_ABS, 0, 0, 12},		/* Load Ethernet type */
    {BPF_JMP|BPF_JEQ|BPF_K, 2, 0, 0x0806},	/* Accept ARP */
    {BPF_JMP|BPF_JEQ|BPF_K, 1, 0, 0x0800},	/* Accept IPv4 */
    {BPF_JMP|BPF_JEQ|BPF_K, 0, 1, 0x86DD},	/* Accept IPv6 */
    {BPF_RET|BPF_K, 0, 0, 1500},		/* And return 1500 bytes */
    {BPF_RET|BPF_K, 0, 0, 0},			/* Or discard it all */
};
static int bpf_ether_filter_len = sizeof (bpf_ether_filter) / (sizeof (short));

static struct port_bucket *etherport_bucket;


static void *
ethernet_thread (void *arg)
{
  pthread_setname_np (pthread_self (), "ethernet");

  ports_manage_port_operations_one_thread (etherport_bucket,
					   ethernet_demuxer,
					   0);
  return NULL;
}

/* Microseconds from two gettimeofday samples. Wall-clock steps (NTP)
   can skew a single sample; the histogram only needs an order of
   magnitude split for the RPC-vs-CPU verdict, so no monotonic clock
   is required here. */
static unsigned long
ether_elapsed_us (struct timeval *start, struct timeval *end)
{
  long sec = (long) end->tv_sec - (long) start->tv_sec;
  long usec = (long) end->tv_usec - (long) start->tv_usec;
  long total = sec * 1000000L + usec;
  return total < 0 ? 0 : (unsigned long) total;
}

static void
ether_tx_hist_add (struct ether_device *edev, unsigned long us)
{
  int bucket = us < 10 ? 0 : us < 50 ? 1 : us < 200 ? 2 : 3;
  edev->tx_hist[bucket]++;
}

/* Print Stage 0 counters. Called on close (the only lifecycle hook
   the glue has); printk here is printf (glue kernel.h), so this
   goes to pfinet's log. Deliberately not called from
   ethernet_get_stats: that runs in stack context under global_lock
   when /proc/net/dev is formatted, and a printf there would nest
   the stdio lock inside global_lock for no benefit. */
static void
ethernet_print_stats (struct ether_device *edev)
{
  char buf[512];
  int len, fd;

  printk ("pfinet eth stats dev=%s rx=%lu rx_bytes=%lu rx_alloc_fail=%lu "
	  "rx_backlog_drop=%u "
	  "tx_enq=%lu tx_bytes=%lu tx_qdrop=%lu tx_reopen=%lu tx_dropped=%lu "
	  "wakeup=%lu hist=[%lu %lu %lu %lu]\n",
	  edev->dev.name ? edev->dev.name : "?",
	  edev->cnt_rx_frames, edev->cnt_rx_bytes, edev->cnt_rx_alloc_fail,
	  (unsigned) atomic_read (&netdev_rx_dropped),
	  edev->cnt_tx_enqueued, edev->cnt_tx_bytes,
	  edev->cnt_tx_queue_drop,
	  edev->cnt_tx_reopen, retbuf.tx_dropped,
	  net_bh_wakeups,
	  edev->tx_hist[0], edev->tx_hist[1], edev->tx_hist[2],
	  edev->tx_hist[3]);

  /* Same counters to a guest-readable file. printk above is printf
     and pfinet's stdio does not reach the serial log in image boots
     (verified: heartbeat on stdout and stderr both invisible), and
     /proc/net/dev does not exist on this guest, so the file is the
     only live readout channel for bench runs. Rewritten (not
     appended) each dump; readers get the latest snapshot. */
  len = snprintf (buf, sizeof buf,
		  "dev=%s rx=%lu rx_bytes=%lu rx_alloc_fail=%lu "
		  "rx_backlog_drop=%u "
		  "tx_enq=%lu tx_bytes=%lu tx_qdrop=%lu tx_reopen=%lu "
		  "tx_dropped=%lu wakeup=%lu hist=[%lu %lu %lu %lu]\n",
		  edev->dev.name ? edev->dev.name : "?",
		  edev->cnt_rx_frames, edev->cnt_rx_bytes, edev->cnt_rx_alloc_fail,
		  (unsigned) atomic_read (&netdev_rx_dropped),
		  edev->cnt_tx_enqueued, edev->cnt_tx_bytes,
		  edev->cnt_tx_queue_drop,
		  edev->cnt_tx_reopen, retbuf.tx_dropped,
		  net_bh_wakeups,
		  edev->tx_hist[0], edev->tx_hist[1], edev->tx_hist[2],
		  edev->tx_hist[3]);
  if (len <= 0)
    return;
  fd = open ("/tmp/pfinet-stats", O_WRONLY | O_CREAT | O_TRUNC, 0644);
  if (fd < 0)
    return;
  if (write (fd, buf, len) < 0)
    ;
  close (fd);
}

int
ethernet_demuxer (mach_msg_header_t *inp,
		  mach_msg_header_t *outp)
{
  struct net_rcv_msg *msg = (struct net_rcv_msg *) inp;
  struct sk_buff *skb;
  int datalen;
  struct ether_device *edev;
  struct device *dev = 0;
  mach_port_t local_port;

  if (inp->msgh_id != NET_RCV_MSG_ID)
    return 0;

  if (MACH_MSGH_BITS_LOCAL (inp->msgh_bits) ==
      MACH_MSG_TYPE_PROTECTED_PAYLOAD)
    {
      struct port_info *pi = ports_lookup_payload (NULL,
						   inp->msgh_protected_payload,
						   NULL);
      if (pi)
	{
	  local_port = pi->port_right;
	  ports_port_deref (pi);
	}
      else
	local_port = MACH_PORT_NULL;
    }
  else
    local_port = inp->msgh_local_port;

  for (edev = ether_dev; edev; edev = edev->next)
    if (local_port == edev->readptname)
      {
	dev = &edev->dev;
	break;
      }

  if (! dev)
    {
      if (inp->msgh_remote_port != MACH_PORT_NULL)
	mach_port_deallocate (mach_task_self (), inp->msgh_remote_port);
      return 1;
    }

  datalen = ETH_HLEN
    + msg->packet_type.msgt_number - sizeof (struct packet_header);

  /* edev is the matched device here (loop breaks on match); without
     the break it runs to NULL and these counters fault. */
  edev->cnt_rx_frames++;
  edev->cnt_rx_bytes += datalen;

  pthread_mutex_lock (&net_bh_lock);
  skb = alloc_skb (NET_IP_ALIGN + datalen, GFP_ATOMIC);
  if (!skb)
    {
      /* alloc_skb failure was previously a NULL deref below; count
	 and drop instead, matching netif_rx's drop accounting. The
	 Mach message is consumed either way (caller returns 1). */
      edev->cnt_rx_alloc_fail++;
      pthread_mutex_unlock (&net_bh_lock);
      return 1;
    }
  skb_reserve(skb, NET_IP_ALIGN);
  skb_put (skb, datalen);
  skb->dev = dev;

  /* Copy the two parts of the frame into the buffer. */
  memcpy (skb->data, msg->header, ETH_HLEN);
  memcpy (skb->data + ETH_HLEN,
	  msg->packet + sizeof (struct packet_header),
	  datalen - ETH_HLEN);

  /* Drop it on the queue. */
  skb->protocol = eth_type_trans (skb, dev);
  netif_rx (skb);
  pthread_mutex_unlock (&net_bh_lock);

  return 1;
}


void
ethernet_initialize (void)
{
  pthread_t thread;
  error_t err;
  etherport_bucket = ports_create_bucket ();
  if (!etherport_bucket)
    perror ("ports_create_bucket");

  etherreadclass = ports_create_class (0, 0);
  if (!etherreadclass)
    perror ("ports_create_class");

  err = pthread_create (&thread, NULL, ethernet_thread, NULL);
  if (!err)
    pthread_detach (thread);
  else
    {
      errno = err;
      perror ("pthread_create");
    }
}

/* Forward: TX thread loop and starter are defined with
   ethernet_xmit below; ethernet_open (next) starts the thread. */
static void *ethernet_tx_thread (void *arg);
static void ethernet_tx_start (struct ether_device *edev);

/* Install the receive filter on EDEV's device port.  Some
   userspace device servers implement net_set_filter for BPF
   only and reject the legacy pushlit filter, while Mach kernel
   device masters accept BPF too; old kernel drivers that know
   only the legacy filter exist, so fall back to it only when BPF
   is refused.  On double failure the reported error is the
   legacy attempt's, matching the pre-patch fatal report.  */
static void
ethernet_set_filter (struct ether_device *edev, const char *name)
{
  error_t err;

  err = device_set_filter (edev->ether_port, ports_get_right (edev->readpt),
			   MACH_MSG_TYPE_MAKE_SEND, 0,
			   (filter_array_t) bpf_ether_filter, bpf_ether_filter_len);
  if (err)
    {
      err = device_set_filter (edev->ether_port, ports_get_right (edev->readpt),
			       MACH_MSG_TYPE_MAKE_SEND, 0,
			       ether_filter, ether_filter_len);
      if (err)
	error (2, err, "device_set_filter on %s", name);
    }
}

int
ethernet_open (struct device *dev)
{
  error_t err;
  device_t master_device;
  struct ether_device *edev = (struct ether_device *) dev->priv;

  assert_backtrace (edev->ether_port == MACH_PORT_NULL);

  err = ports_create_port (etherreadclass, etherport_bucket,
			   sizeof (struct port_info), &edev->readpt);
  assert_perror_backtrace (err);
  edev->readptname = ports_get_right (edev->readpt);
  err = mach_port_insert_right (mach_task_self (), edev->readptname,
				edev->readptname, MACH_MSG_TYPE_MAKE_SEND);
  if (err)
    error (2, err, "mach_port_insert_right");

  mach_port_set_qlimit (mach_task_self (), edev->readptname, MACH_PORT_QLIMIT_MAX);

  master_device = file_name_lookup (dev->name, O_READ | O_WRITE, 0);
  if (master_device != MACH_PORT_NULL)
    {
      /* The device name here is the path of a device file.  */
      err = device_open (master_device, D_WRITE | D_READ, "eth", &edev->ether_port);
      mach_port_deallocate (mach_task_self (), master_device);
      if (err)
	error (2, err, "device_open on %s", dev->name);

      ethernet_set_filter (edev, dev->name);
    }
  else
    {
      /* No, perhaps a Mach device?  */
      int file_errno = errno;
      err = get_privileged_ports (0, &master_device);
      if (err)
	{
	  error (0, file_errno, "file_name_lookup %s", dev->name);
	  error (2, err, "and cannot get device master port");
	}
      err = device_open (master_device, D_WRITE | D_READ, dev->name, &edev->ether_port);
      mach_port_deallocate (mach_task_self (), master_device);
      if (err)
	{
	  error (0, file_errno, "file_name_lookup %s", dev->name);
	  error (2, err, "device_open(%s)", dev->name);
	}

      ethernet_set_filter (edev, dev->name);
    }

  /* Every open leaves exactly one TX consumer running. On the
     TX thread's own reopen this is a no-op (already started). */
  ethernet_tx_start (edev);

  return 0;
}

/* Detach every queued skb and return the list head. Caller must
   hold tx_lock. Freeing is NOT done here: dev_kfree_skb's destructor
   (sock_wfree -> write_space -> wake_up of a thread blocked in
   interruptible_sleep_on_timeout on global_lock) is only correct
   under global_lock -- see the TX loop free site. Callers free the
   returned list after dropping tx_lock, under global_lock. */
static struct sk_buff *
ethernet_tx_take_all_locked (struct ether_device *edev)
{
  struct sk_buff *skb = edev->tx_head;
  edev->tx_head = edev->tx_tail = NULL;
  edev->tx_queued_bytes = 0;
  return skb;
}

/* Free a detached skb chain under global_lock. */
static void
ethernet_tx_free_list (struct sk_buff *skb)
{
  pthread_mutex_lock (&global_lock);
  while (skb)
    {
      struct sk_buff *next = skb->next;
      skb->next = skb->prev = NULL;
      skb->list = NULL;
      dev_kfree_skb (skb);
      skb = next;
    }
  pthread_mutex_unlock (&global_lock);
}

/* Destroy only the Mach ports (read port + device port). Extracted
   from ethernet_close so the TX thread's reopen path can cycle the
   device port without stopping itself: the TX thread is the sole
   consumer of the queue and the sole user of ether_port for writes,
   so reopening in place keeps exactly one consumer throughout.
   Stopping the thread from within itself (the earlier design) left
   either zero consumers (old thread exited, none restarted) or two
   (old thread still draining while a replacement started), both of
   which break FIFO order and strand queued frames. */
static void
ethernet_ports_close (struct ether_device *edev)
{
  mach_port_deallocate (mach_task_self (), edev->readptname);
  edev->readptname = MACH_PORT_NULL;
  ports_destroy_right (edev->readpt);
  edev->readpt = NULL;
  device_close (edev->ether_port);
  mach_port_deallocate (mach_task_self (), edev->ether_port);
  edev->ether_port = MACH_PORT_NULL;
}

/* Stop and join the TX thread, freeing any skbs still queued.
   External callers only (ethernet_close on shutdown, never the TX
   thread itself, which reopens in place via ethernet_ports_close).
   Lock discipline: tx_lock is held only for flag/queue manipulation,
   never across join; the thread flushes the queue itself on exit. */
static void
ethernet_tx_stop (struct ether_device *edev)
{
  pthread_t tid;

  pthread_mutex_lock (&edev->tx_lock);
  if (!edev->tx_thread_started)
    {
      pthread_mutex_unlock (&edev->tx_lock);
      return;
    }
  edev->tx_closing = 1;
  tid = edev->tx_thread;
  pthread_cond_broadcast (&edev->tx_cond);
  pthread_mutex_unlock (&edev->tx_lock);

  pthread_join (tid, NULL);

  /* Leave tx_closing set: enqueue must keep dropping until a new
     consumer starts (ethernet_tx_start clears it), otherwise frames
     queue here with nobody to drain them after close. */
  pthread_mutex_lock (&edev->tx_lock);
  edev->tx_thread_started = 0;
  pthread_mutex_unlock (&edev->tx_lock);
}

int
ethernet_close (struct device *dev)
{
  struct ether_device *edev = (struct ether_device *) dev->priv;

  /* TX thread first: it must not touch ether_port after the port
     below is destroyed. Joined here, never detached. */
  ethernet_tx_stop (edev);

  ethernet_print_stats (edev);

  ethernet_ports_close (edev);

  return 0;
}

/* Perform one device_write for SKB on EDEV, with the reopen-on-death
   retry preserved verbatim from the old synchronous path. Runs only
   on the TX thread, which holds no global_lock and calls no stack
   entry points, so the 1s sleep here no longer stalls every socket.
   SKB is freed by the caller (TX loop). */
static void
ethernet_tx_write_one (struct ether_device *edev, struct sk_buff *skb)
{
  error_t err;
  int count;
  unsigned tried = 0;

  do
    {
      struct timeval t0, t1;
      int sample_hist = 0;
      tried++;
      /* Sampled histogram: see ETHER_TX_HIST_STRIDE. The stride
	 counter is TX-thread-local like the other TX counters. */
      if (++edev->tx_hist_stride_count >= ETHER_TX_HIST_STRIDE)
	{
	  edev->tx_hist_stride_count = 0;
	  sample_hist = 1;
	  gettimeofday (&t0, NULL);
	}
      err = device_write (edev->ether_port, D_NOWAIT, 0, (io_buf_ptr_t) skb->data, skb->len, &count);
      if (sample_hist)
	{
	  gettimeofday (&t1, NULL);
	  ether_tx_hist_add (edev, ether_elapsed_us (&t0, &t1));
	}
      if (err == EMACH_SEND_INVALID_DEST || err == EMIG_SERVER_DIED)
	{
	  /* Device probably just died, wait a bit (to let driver restart) and try to reopen it.  */

	  if (tried == 2)
	    /* Too many tries, abort */
	    break;

	  sleep (1);
	  edev->cnt_tx_reopen++;
	  /* Reopen in place: this thread stays the sole queue consumer,
	     so FIFO order and ether_port ownership survive the cycle.
	     ethernet_open must not restart the TX thread here (it sees
	     tx_thread_started already set and does nothing). */
	  ethernet_ports_close (edev);
	  ethernet_open (&edev->dev);
	}
      else if (err)
	{
	  /* The driver did not take the frame: its transmit queue is
	     full (the write does not wait), or the device reported an
	     error.  An Ethernet may lose frames, and the protocols above
	     send again what matters.  */
	  retbuf.tx_dropped++;
	  break;
	}
      else
	assert_backtrace (count == skb->len);
    }
  while (err);
}

/* Written frames pending free. Freeing runs under global_lock (see
   the free site below), so batching N frames into one lock hold
   amortizes acquisition cost; the batch bound also caps how long a
   writer blocked on sndbuf waits for its write_space wakeup. */
#define ETHER_TX_FREE_BATCH 32

/* TX thread loop: dequeue FIFO, write, free. Single consumer keeps
   wire order identical to the old synchronous path. On closing,
   frees whatever remains queued (frames in flight are lost; TCP
   retransmit is the recovery, as with queue-full drops) and exits
   so an external ethernet_close can join it. */
static void *
ethernet_tx_thread (void *arg)
{
  struct ether_device *edev = arg;
  /* Local dequeue counter for the periodic stats dump. Keyed here
     (single-threaded) rather than on cnt_tx_enqueued (written by RPC
     threads): the enqueue counter advances in bursts between two
     TX-loop checks and can jump over the dump multiples entirely. */
  unsigned long tx_done = 0;
  /* Chain (via skb->next) of written skbs awaiting the batched
     free; TX-thread-local like tx_done. */
  struct sk_buff *pending_head = NULL, *pending_tail = NULL;
  unsigned pending_count = 0;

  pthread_setname_np (pthread_self (), "ethernet-tx");

  pthread_mutex_lock (&edev->tx_lock);
  for (;;)
    {
      struct sk_buff *skb;

      while (!edev->tx_head && !edev->tx_closing)
	pthread_cond_wait (&edev->tx_cond, &edev->tx_lock);

      if (edev->tx_closing)
	{
	  struct sk_buff *dead = ethernet_tx_take_all_locked (edev);
	  pthread_mutex_unlock (&edev->tx_lock);
	  ethernet_tx_free_list (dead);
	  ethernet_tx_free_list (pending_head);
	  return NULL;
	}

      skb = edev->tx_head;
      edev->tx_head = skb->next;
      if (!edev->tx_head)
	edev->tx_tail = NULL;
      edev->tx_queued_bytes -= skb->len;
      skb->next = skb->prev = NULL;
      skb->list = NULL;
      pthread_mutex_unlock (&edev->tx_lock);

      ethernet_tx_write_one (edev, skb);
      /* Defer the free into the pending batch (see
	 ETHER_TX_FREE_BATCH). The free must run under global_lock,
	 even though the write above runs without it: the destructor
	 chain (sock_wfree -> tcp_write_space ->
	 wake_up_interruptible) wakes threads blocked in
	 interruptible_sleep_on_timeout(pthread_hurd_cond_timedwait_np
	 on global_lock), which save/restore the GLOBAL
	 current_contents around the wait. Waking them without
	 global_lock held races other threads' become_task writes to
	 current_contents and livelocks (verified by discriminator
	 variants: leak and no-destructor frees are stable, unlocked
	 destructor free wedges within the first TCP frames). The
	 batch flush below takes global_lock once for the whole chain
	 via ethernet_tx_free_list; no other lock is held there
	 (tx_lock was dropped above), so global_lock is a leaf. */
      if (pending_tail)
	pending_tail->next = skb;
      else
	pending_head = skb;
      pending_tail = skb;
      pending_count++;
      if (pending_count >= ETHER_TX_FREE_BATCH)
	{
	  ethernet_tx_free_list (pending_head);
	  pending_head = pending_tail = NULL;
	  pending_count = 0;
	}

      /* Periodic stats dump for bench readout (see print_stats).
	 Keyed on the local dequeue counter so it fires exactly every
	 8192 frames under load without a timer thread; open/write/
	 close is noise next to the per-frame RPC. */
      if ((++tx_done & 8191) == 0)
	ethernet_print_stats (edev);

      pthread_mutex_lock (&edev->tx_lock);
      /* Queue drained: flush any partial batch now so blocked
	 writers get their write_space wakeup promptly instead of
	 waiting for the next batch to fill. tx_lock is dropped
	 before the flush (global_lock stays a leaf). */
      if (!edev->tx_head && pending_head)
	{
	  struct sk_buff *batch = pending_head;

	  pending_head = pending_tail = NULL;
	  pending_count = 0;
	  pthread_mutex_unlock (&edev->tx_lock);
	  ethernet_tx_free_list (batch);
	  pthread_mutex_lock (&edev->tx_lock);
	}
    }
  return NULL;
}

/* Start the TX thread if not running. Called from ethernet_open so
   every open (initial setup and TX-thread reopen alike) leaves
   exactly one consumer; the reopen path finds it already started
   and skips. The queue lock/cond are explicitly initialized in
   setup_ethernet_device: PTHREAD_MUTEX_INITIALIZER is not all-zero
   on this libc (__type is __PTHREAD_MUTEX_TIMED), so the calloc
   there does not by itself create a valid mutex. */
static void
ethernet_tx_start (struct ether_device *edev)
{
  pthread_mutex_lock (&edev->tx_lock);
  if (!edev->tx_thread_started)
    {
      error_t err;
      /* Clear a stale closing flag from a previous ethernet_close so
	 the new consumer (below) and enqueue agree the queue is live. */
      edev->tx_closing = 0;
      err = pthread_create (&edev->tx_thread, NULL,
				    ethernet_tx_thread, edev);
      if (!err)
	edev->tx_thread_started = 1;
      else
	{
	  errno = err;
	  perror ("pthread_create ethernet-tx");
	}
    }
  pthread_mutex_unlock (&edev->tx_lock);
}

/* Enqueue-only hard_start_xmit. Runs under global_lock (called from
   dev_queue_xmit in stack context); must never block on the device
   RPC or sleep. Ownership of SKB transfers to the TX thread on
   success (return 0 == taken, which dev_queue_xmit requires). On a
   full queue or during closing, frees the skb itself and counts the
   drop exactly where the old synchronous path did. */
int
ethernet_xmit (struct sk_buff *skb, struct device *dev)
{
  struct ether_device *edev = (struct ether_device *) dev->priv;
  int queued = 0;

  pthread_mutex_lock (&edev->tx_lock);
  if (!edev->tx_closing
      && edev->tx_queued_bytes + skb->len <= ETHER_TX_QUEUE_MAX_BYTES)
    {
      skb->next = skb->prev = NULL;
      skb->list = NULL;
      if (edev->tx_tail)
	{
	  edev->tx_tail->next = skb;
	  skb->prev = edev->tx_tail;
	}
      else
	edev->tx_head = skb;
      edev->tx_tail = skb;
      edev->tx_queued_bytes += skb->len;
      edev->cnt_tx_enqueued++;
      edev->cnt_tx_bytes += skb->len;
      queued = 1;
      pthread_cond_signal (&edev->tx_cond);
    }
  pthread_mutex_unlock (&edev->tx_lock);

  if (!queued)
    {
      /* Queue full or device closing. Same accounting as the old
	 write-failure drop; the protocol above retransmits. Freeing
	 here (under global_lock, stack context) runs the destructor
	 as it always did. */
      edev->cnt_tx_queue_drop++;
      retbuf.tx_dropped++;
      dev_kfree_skb (skb);
    }
  return 0;
}

/* Set device flags (e.g. promiscuous) */
static int
ethernet_change_flags (struct device *dev, short flags)
{
  error_t err = 0;
#ifdef NET_FLAGS
  int status = flags;
  struct ether_device *edev = (struct ether_device *) dev->priv;
  err = device_set_status (edev->ether_port, NET_FLAGS, &status, 1);
  if (err == D_INVALID_OPERATION)
    /* Not supported, ignore.  */
    err = 0;
#endif
  return err;
}

void
setup_ethernet_device (char *name, struct device **device)
{
  struct net_status netstat;
  mach_msg_type_number_t count;
  int net_address[2];
  error_t err;
  struct ether_device *edev;
  struct device *dev;

  edev = calloc (1, sizeof (struct ether_device));
  if (!edev)
    error (2, errno, "%s", name);
  edev->next = ether_dev;
  ether_dev = edev;

  /* Explicit init, not calloc-zero: PTHREAD_MUTEX_INITIALIZER sets
     __type to __PTHREAD_MUTEX_TIMED, which zeroed memory lacks. */
  pthread_mutex_init (&edev->tx_lock, NULL);
  pthread_cond_init (&edev->tx_cond, NULL);

  *device = dev = &edev->dev;

  dev->name = strdup (name);
  if (!dev->name)
    error (2, errno, "%s", name);
  /* Functions.  These ones are the true "hardware layer" in Linux.  */
  dev->open = 0;		/* We set up before calling dev_open.  */
  dev->stop = ethernet_stop;
  dev->hard_start_xmit = ethernet_xmit;
  dev->get_stats = ethernet_get_stats;
  dev->set_multicast_list = ethernet_set_multi;

  /* These are the ones set by drivers/net/net_init.c::ether_setup.  */
  dev->hard_header = eth_header;
  dev->rebuild_header = eth_rebuild_header;
  dev->hard_header_cache = eth_header_cache;
  dev->header_cache_update = eth_header_cache_update;
  dev->hard_header_parse = eth_header_parse;
  /* We can't do these two (and we never try anyway).  */
  /* dev->change_mtu = eth_change_mtu; */
  /* dev->set_mac_address = eth_mac_addr; */

  /* Some more fields */
  dev->priv = edev;         /* For reverse lookup.  */
  dev->type = ARPHRD_ETHER;
  dev->hard_header_len = ETH_HLEN;
  dev->addr_len = ETH_ALEN;
  memset (dev->broadcast, 0xff, ETH_ALEN);
  dev->flags = IFF_BROADCAST | IFF_MULTICAST;

  /* FIXME: Receive all multicast to fix IPv6, until we implement
     ethernet_set_multi.  */
  dev->flags |= IFF_ALLMULTI;

  dev->change_flags = ethernet_change_flags;

  dev_init_buffers (dev);

  ethernet_open (dev);

  /* Fetch hardware information */
  count = NET_STATUS_COUNT;
  err = device_get_status (edev->ether_port, NET_STATUS,
			   (dev_status_t) &netstat, &count);
  if (err)
    error (2, err, "%s: Cannot get device status", name);
  dev->mtu = netstat.max_packet_size - dev->hard_header_len;
  assert_backtrace (netstat.header_format == HDR_ETHERNET);
  assert_backtrace (netstat.header_size == ETH_HLEN);
  assert_backtrace (netstat.address_size == ETH_ALEN);

  count = 2;
  assert_backtrace (count * sizeof (int) >= ETH_ALEN);
  err = device_get_status (edev->ether_port, NET_ADDRESS, net_address, &count);
  if (err)
    error (2, err, "%s: Cannot get hardware Ethernet address", name);
  net_address[0] = ntohl (net_address[0]);
  net_address[1] = ntohl (net_address[1]);
  memcpy (dev->dev_addr, net_address, ETH_ALEN);

  /* That should be enough.  */

  /* This call adds the device to the `dev_base' chain,
     initializes its `ifindex' member (which matters!),
     and tells the protocol stacks about the device.  */
  err = - register_netdevice (dev);
  assert_perror_backtrace (err);
}
