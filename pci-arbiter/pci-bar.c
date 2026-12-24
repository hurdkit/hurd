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

/* Sizing of base address registers on behalf of clients.

   The size of a region is found by writing all ones to its base address
   register, reading it back and restoring it.  Meanwhile the region is not
   where its driver left it: reads of it give nothing and writes to it are
   lost without a fault.  A client of the arbiter sizes the registers of
   devices it does not drive (netdde sizes those of every device when it
   starts), and each step is an RPC of its own, so the device's driver runs in
   between.  A disk driver then loses the write which starts a command, sees
   no command outstanding and reports a read which never happened as done.

   So the arbiter asks each register for its size once and answers later
   sizing from that record.  The arbiter which boots the system asks them all
   before drivers run.  One started later cannot tell which devices are in
   use, and asks a register only when a client first does, which moves the
   register as the client's own write would have.  */

#include "pcifs.h"
#include "pci-bar.h"

#include <endian.h>
#include <stdlib.h>
#include <string.h>

#define PCI_HEADER_TYPE_REG 0x0e
#define PCI_HEADER_TYPE_MASK 0x7f
#define PCI_HEADER_DEVICE 0
#define PCI_HEADER_BRIDGE 1

/* The index of the expansion ROM's register, its enable bit and the bits of
   it which hold the address.  */
#define ROM_REG 6
#define ROM_ENABLE 1u
#define ROM_ADDRESS_MASK 0xfffff800u

struct pci_bar_sizing
{
  struct pci_bar_sizing *next;
  const void *client;

  /* Bit I is set while the client sizes register I.  */
  uint8_t held;

  /* What it wrote there.  */
  uint32_t written[PCI_BAR_REGS];
};

/* Return the index of the base address register at REG, or -1.  */
static int
bar_index (const struct pci_bars *bars, off_t reg)
{
  int i;

  for (i = 0; i < PCI_BAR_REGS; i++)
    if (bars->offset[i] && bars->offset[i] == reg)
      return i;

  return -1;
}

/* Return nonzero if writing VALUE to register I asks for its size.  */
static int
is_sizing (int i, uint32_t value)
{
  if (i == ROM_REG)
    /* The enable bit and the reserved ones are written either way.  */
    return (value & ROM_ADDRESS_MASK) == ROM_ADDRESS_MASK;

  return value == 0xffffffff;
}

static struct pci_bar_sizing **
find_sizing (struct pci_bars *bars, const void *client)
{
  struct pci_bar_sizing **s;

  for (s = &bars->sizing; *s; s = &(*s)->next)
    if ((*s)->client == client)
      break;

  return s;
}

/* Write all ones to register I of E's function, keep what it answers and put
   the register back.  */
static error_t
learn_mask (struct pcifs_dirent *e, int i)
{
  struct pci_bars *bars = &e->bars;
  uint32_t ones = i == ROM_REG ? ~ROM_ENABLE : 0xffffffff;
  uint32_t old, mask;
  error_t err;

  err = pci_device_cfg_read_u32 (e->device, &old, bars->offset[i]);
  if (err)
    return err;
  err = pci_device_cfg_write_u32 (e->device, ones, bars->offset[i]);
  if (err)
    return err;
  err = pci_device_cfg_read_u32 (e->device, &mask, bars->offset[i]);
  /* Restore the register whether or not the read worked.  */
  if (pci_device_cfg_write_u32 (e->device, old, bars->offset[i]) && !err)
    err = EIO;
  if (err)
    return err;

  bars->mask[i] = mask;
  bars->known |= 1 << i;
  return 0;
}

error_t
pci_bars_init (struct pcifs_dirent *e, int booting)
{
  static const uint8_t device_regs[PCI_BAR_REGS] =
    { 0x10, 0x14, 0x18, 0x1c, 0x20, 0x24, 0x30 };
  static const uint8_t bridge_regs[PCI_BAR_REGS] =
    { 0x10, 0x14, 0, 0, 0, 0, 0x38 };
  struct pci_bars *bars = &e->bars;
  const uint8_t *regs;
  uint8_t header;
  error_t err;
  int i;

  err = pci_device_cfg_read_u8 (e->device, &header, PCI_HEADER_TYPE_REG);
  if (err)
    return err;

  switch (header & PCI_HEADER_TYPE_MASK)
    {
    case PCI_HEADER_DEVICE:
      regs = device_regs;
      break;
    case PCI_HEADER_BRIDGE:
      regs = bridge_regs;
      break;
    default:
      return 0;
    }

  memcpy (bars->offset, regs, sizeof bars->offset);

  if (booting)
    for (i = 0; i < PCI_BAR_REGS; i++)
      if (bars->offset[i])
	{
	  err = learn_mask (e, i);
	  if (err)
	    return err;
	}

  return 0;
}

error_t
pci_bars_read (struct pcifs_dirent *e, const void *client, off_t reg,
	       void *data, size_t len, pciaddr_t *actual)
{
  struct pci_bars *bars = &e->bars;
  struct pci_bar_sizing *s;
  error_t err;
  int i, b;

  err = pci_device_cfg_read (e->device, data, reg, len, actual);
  if (err)
    return err;

  s = *find_sizing (bars, client);
  if (!s)
    return 0;

  for (i = 0; i < PCI_BAR_REGS; i++)
    {
      uint32_t value;

      if (!(s->held & (1 << i)))
	continue;

      value = bars->mask[i];
      if (i == ROM_REG)
	value = (value & ~ROM_ENABLE) | (s->written[i] & ROM_ENABLE);
      value = htole32 (value);

      for (b = 0; b < 4; b++)
	{
	  off_t at = bars->offset[i] + b;

	  if (at >= reg && at < reg + (off_t) *actual)
	    ((char *) data)[at - reg] = ((const char *) &value)[b];
	}
    }

  return 0;
}

error_t
pci_bars_write (struct pcifs_dirent *e, const void *client, off_t reg,
		const void *data, size_t len, pciaddr_t *actual)
{
  struct pci_bars *bars = &e->bars;
  size_t done = 0;
  error_t err;

  *actual = 0;

  while (done < len)
    {
      off_t at = reg + done;
      size_t chunk = 4 - (at & 3);
      pciaddr_t n = 0;
      int i;

      if (chunk > len - done)
	chunk = len - done;

      /* Sizes are asked for and registers are moved by whole registers.  */
      i = chunk == 4 ? bar_index (bars, at) : -1;
      if (i >= 0)
	{
	  struct pci_bar_sizing **s = find_sizing (bars, client);
	  uint32_t value;

	  memcpy (&value, (const char *) data + done, 4);
	  value = le32toh (value);

	  /* If the register cannot be asked, the write is passed on.  */
	  if (is_sizing (i, value)
	      && ((bars->known & (1 << i)) || !learn_mask (e, i)))
	    {
	      if (!*s)
		{
		  *s = calloc (1, sizeof **s);
		  if (!*s)
		    return ENOMEM;
		  (*s)->client = client;
		}
	      (*s)->held |= 1 << i;
	      (*s)->written[i] = value;
	      *actual += 4;
	      done += 4;
	      continue;
	    }

	  if (*s && ((*s)->held & (1 << i)))
	    {
	      uint32_t now;

	      (*s)->held &= ~(1 << i);
	      if (!(*s)->held)
		{
		  struct pci_bar_sizing *gone = *s;

		  *s = gone->next;
		  free (gone);
		}

	      /* This restores the register, which was never changed.  */
	      err = pci_device_cfg_read_u32 (e->device, &now, at);
	      if (err)
		return err;
	      if (now == value)
		{
		  *actual += 4;
		  done += 4;
		  continue;
		}
	    }
	}

      err = pci_device_cfg_write (e->device, (const char *) data + done, at,
				  chunk, &n);
      if (err)
	return err;
      *actual += n;
      done += chunk;
      if (n < chunk)
	break;
    }

  return 0;
}

void
pci_bars_forget (struct pcifs_dirent *e, const void *client)
{
  struct pci_bar_sizing **s = find_sizing (&e->bars, client);
  struct pci_bar_sizing *gone = *s;

  if (gone)
    {
      *s = gone->next;
      free (gone);
    }
}
