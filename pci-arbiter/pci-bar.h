/*
   Copyright (C) 2026 Free Software Foundation, Inc.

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
   along with the GNU Hurd.  If not, see <http://www.gnu.org/licenses/>.
*/

/* Sizing of base address registers on behalf of clients */

#ifndef PCI_BAR_H
#define PCI_BAR_H

#include <errno.h>
#include <stdint.h>
#include <sys/types.h>
#include <pciaccess.h>

/* The six base address registers and the expansion ROM's.  */
#define PCI_BAR_REGS 7

struct pci_bar_sizing;
struct pcifs_dirent;

/* The client which stands for all users of the config file: netfs does not
   say which of them a read or a write comes from.  */
#define PCI_BARS_FILE_CLIENT NULL

/* What the arbiter knows of a function's base address registers.  */
struct pci_bars
{
  /* Configuration space offset of each register, 0 if there is none.  */
  uint8_t offset[PCI_BAR_REGS];

  /* What the register reads after all ones were written to it.  */
  uint32_t mask[PCI_BAR_REGS];

  /* Bit I is set once mask[I] has been asked for.  */
  uint8_t known;

  /* Clients which are sizing registers just now.  */
  struct pci_bar_sizing *sizing;
};

/* Find the registers of E's function.  If BOOTING, no driver uses it yet:
   also ask each now what it answers to all ones.  Otherwise a register is
   asked when a client first sizes it.  */
error_t pci_bars_init (struct pcifs_dirent *e, int booting);

/* Read and write E's configuration space for CLIENT.  A write of all ones to
   a base address register does not reach the device; CLIENT then reads the
   size mask from that register until it writes it again.  The caller holds
   the configuration space lock.  */
error_t pci_bars_read (struct pcifs_dirent *e, const void *client, off_t reg,
		       void *data, size_t len, pciaddr_t *actual);
error_t pci_bars_write (struct pcifs_dirent *e, const void *client, off_t reg,
			const void *data, size_t len, pciaddr_t *actual);

/* CLIENT is gone.  The caller holds the configuration space lock.  */
void pci_bars_forget (struct pcifs_dirent *e, const void *client);

#endif /* PCI_BAR_H */
