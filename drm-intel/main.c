/*
 * drm-intel -- Support des GPU Intel (i915) pour GNU Hurd x86_64.
 *
 * Serveur translator qui claim le contrôleur d'affichage Intel
 * (vendor 0x8086, classe 0x03xx) via le pci-arbiter, mappe ses BARs
 * (MMIO + aperture framebuffer) et expose /dev/drm/card0 :
 *   - ioctls DRM de base (VERSION, GET_UNIQUE, GET_CAP,
 *     SET_CLIENT_CAP, MODE_GETRESOURCES) via device get/set_status,
 *   - ioctls fbdev de base (FBIOGET_VSCREENINFO/FSCREENINFO),
 *   - accès framebuffer en read/write,
 *   - device_map du framebuffer (vm_region_create_proxy).
 *
 * Copyright (C) 2026 Free Software Foundation, Inc.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2, or (at your option)
 * any later version.
 */

#include <argp.h>
#include <errno.h>
#include <error.h>
#include <fcntl.h>
#include <mach.h>
#include <mach/mach4.h>
#include <pciaccess.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <version.h>

#include "libmachdev/machdev.h"
#include "libmachdev/mach_device.h"
#include "libshouldbeinlibc/wire.h"

/* ---- Identifiants PCI du GPU Intel ---- */
#define INTEL_VENDOR_ID		0x8086
#define PCI_CLASS_DISPLAY	0x03	/* classe de base : display */
#define PCI_CLASS_SHIFT		16

/* Registres de config PCI utiles */
#define PCI_CONFIG_VENDOR_ID	0x00
#define PCI_CONFIG_DEVICE_ID	0x02
#define PCI_CONFIG_CLASS_REV	0x08
#define PCI_COMMAND		0x04
#define PCI_COMMAND_MEM		0x02
#define PCI_COMMAND_BUSMASTER	0x04

/* ---- Ioctls DRM (sous-ensemble uapi Linux, 'd' = 0x64) ---- */
#define DRM_IOCTL_BASE		'd'

struct drm_version
{
  int version_major;
  int version_minor;
  int version_patchlevel;
  unsigned long name_len;
  char *name;
  unsigned long date_len;
  char *date;
  unsigned long desc_len;
  char *desc;
};

struct drm_unique
{
  unsigned long unique_len;
  char *unique;
};

struct drm_get_cap
{
  unsigned long long capability;
  unsigned long long value;
};

struct drm_set_client_cap
{
  unsigned long long capability;
  unsigned long long value;
};

struct drm_mode_card_res
{
  unsigned long long fb_id_ptr;
  unsigned long long crtc_id_ptr;
  unsigned long long connector_id_ptr;
  unsigned long long encoder_id_ptr;
  unsigned int count_fbs;
  unsigned int count_crtcs;
  unsigned int count_connectors;
  unsigned int count_encoders;
  unsigned int min_width, max_width;
  unsigned int min_height, max_height;
};

#define DRM_IOCTL_VERSION	_IOWR (DRM_IOCTL_BASE, 0x00, struct drm_version)
#define DRM_IOCTL_GET_UNIQUE	_IOWR (DRM_IOCTL_BASE, 0x01, struct drm_unique)
#define DRM_IOCTL_GET_CAP	_IOWR (DRM_IOCTL_BASE, 0x0c, struct drm_get_cap)
#define DRM_IOCTL_SET_CLIENT_CAP _IOW (DRM_IOCTL_BASE, 0x0d, struct drm_set_client_cap)
#define DRM_IOCTL_MODE_GETRESOURCES _IOWR (DRM_IOCTL_BASE, 0xa0, struct drm_mode_card_res)

#define DRM_CAP_DUMB_BUFFER	0x1

/* ---- Ioctls fbdev (compat /dev/fb0) ---- */
struct fb_bitfield
{
  unsigned int offset;
  unsigned int length;
  unsigned int msb_right;
};

struct fb_var_screeninfo
{
  unsigned int xres, yres;
  unsigned int xres_virtual, yres_virtual;
  unsigned int xoffset, yoffset;
  unsigned int bits_per_pixel;
  unsigned int grayscale;
  struct fb_bitfield red, green, blue, transp;
  unsigned int activate;
  unsigned int height, width;
  unsigned int accel_flags;
  unsigned int pixclock, left_margin, right_margin;
  unsigned int upper_margin, lower_margin;
  unsigned int hsync_len, vsync_len;
  unsigned int sync, vmode;
  unsigned int rotate;
};

struct fb_fix_screeninfo
{
  char id[16];
  unsigned long smem_start;
  unsigned int smem_len;
  unsigned int type;
  unsigned int type_aux;
  unsigned int visual;
  unsigned short xpanstep, ypanstep, ywrapstep;
  unsigned int line_length;
  unsigned long mmio_start;
  unsigned int mmio_len;
  unsigned int accel;
  unsigned short capabilities;
  unsigned short reserved[2];
};

#define FBIOGET_VSCREENINFO	0x4600
#define FBIOGET_FSCREENINFO	0x4602

/* ---- État global du GPU ---- */
struct intel_gpu
{
  struct pci_device *pci_dev;
  uint16_t devid;
  void *mmio;			/* BAR0 : registres MMIO i915 */
  vm_size_t mmio_size;
  void *fb;			/* BAR2 : aperture (framebuffer) */
  vm_size_t fb_size;
  char unique[64];		/* "pci:DDDD:BB:DD.F" */
  struct pci_device *claimed;
};

static struct intel_gpu gpu;
static pthread_once_t gpu_init_once = PTHREAD_ONCE_INIT;

mach_port_t bootstrap_resume_task = MACH_PORT_NULL;

/* ---- Initialisation matérielle : scan PCI, claim, mapping des BARs ---- */

static void
intel_gpu_hw_init (void)
{
  struct pci_device *dev;
  int err;
  uint16_t vendor;
  uint32_t class_rev;
  int found = 0;

  err = pci_system_init ();
  if (err)
    {
      fprintf (stderr, "drm-intel: pci_system_init failed: %s\n", strerror (err));
      return;
    }

  /* Cherche le premier contrôleur d'affichage Intel.  */
  {
    struct pci_id_match match;
    struct pci_device_iterator *iter;

    memset (&match, 0, sizeof match);
    match.vendor_id = INTEL_VENDOR_ID;
    match.device_id = PCI_MATCH_ANY;
    match.subvendor_id = PCI_MATCH_ANY;
    match.subdevice_id = PCI_MATCH_ANY;
    match.device_class = PCI_CLASS_DISPLAY << 8;	/* 0x030000 */
    match.device_class_mask = 0xff0000;

    iter = pci_id_match_iterator_create (&match);
    if (iter)
      while ((dev = pci_device_next (iter)) != NULL)
	{
	  pci_device_cfg_read_u16 (dev, &vendor, PCI_CONFIG_VENDOR_ID);
	  pci_device_cfg_read_u32 (dev, &class_rev, PCI_CONFIG_CLASS_REV);
	  pci_device_cfg_read_u16 (dev, &gpu.devid, PCI_CONFIG_DEVICE_ID);
	  gpu.pci_dev = dev;
	  found = 1;
	  break;
	}
    if (iter)
      pci_iterator_destroy (iter);
  }

  if (!found)
    {
      fprintf (stderr, "drm-intel: aucun GPU Intel (8086:03xx) trouvé\n");
      return;
    }

  /* Active la mémoire + bus master sur le device.  */
  pci_device_cfg_write_u16 (dev, PCI_COMMAND_MEM | PCI_COMMAND_BUSMASTER,
			     PCI_COMMAND);

  snprintf (gpu.unique, sizeof gpu.unique, "pci:%04x:%02x:%02x.%x",
	    dev->domain, dev->bus, dev->dev, dev->func);

  /* Mappe les BARs.  BAR0 = registres MMIO, BAR2 = aperture GTT/FB.  */
  if (dev->regions[0].is_IO == 0 && dev->regions[0].base_addr != 0)
    {
      gpu.mmio_size = dev->regions[0].size;
      err = pci_device_map_range (dev, dev->regions[0].base_addr,
				  gpu.mmio_size,
				  PCI_DEV_MAP_FLAG_WRITABLE, &gpu.mmio);
      if (err)
	fprintf (stderr, "drm-intel: map BAR0 (MMIO) failed: %s\n", strerror (err));
    }

  if (dev->regions[2].is_IO == 0 && dev->regions[2].base_addr != 0)
    {
      gpu.fb_size = dev->regions[2].size;
      /* L'aperture fait souvent 256 Mio ; on mappe ce qui est demandé.  */
      err = pci_device_map_range (dev, dev->regions[2].base_addr,
				  gpu.fb_size,
				  PCI_DEV_MAP_FLAG_WRITABLE, &gpu.fb);
      if (err)
	{
	  fprintf (stderr, "drm-intel: map BAR2 (aperture) failed: %s\n",
		   strerror (err));
	  gpu.fb = NULL;
	  gpu.fb_size = 0;
	}
    }

  fprintf (stderr, "drm-intel: GPU Intel trouvé: %s devid=0x%04x "
	   "MMIO=%p+%#lx FB=%p+%#lx\n",
	   gpu.unique, gpu.devid, gpu.mmio, (unsigned long) gpu.mmio_size,
	   gpu.fb, (unsigned long) gpu.fb_size);
}

/* ---- Opérations du device char /dev/drm/card0 ---- */

static io_return_t
intel_open (mach_port_t memobj, mach_msg_type_name_t memobj_name,
	    dev_mode_t mode, const char *name, device_t *dev,
	    mach_msg_type_name_t *dev_type)
{
  *dev_type = MACH_MSG_TYPE_COPY_SEND;
  *dev = MACH_PORT_NULL;
  return machdev_create_device_port (sizeof (struct mach_device), dev);
}

static io_return_t
intel_close (void *obj)
{
  return 0;
}

static io_return_t
intel_read (void *obj, mach_port_t reply, mach_msg_type_name_t reply_type,
	    dev_mode_t mode, recnum_t recnum, int amount,
	    io_buf_ptr_t *data, unsigned *len)
{
  if (!gpu.fb || recnum >= gpu.fb_size)
    return D_INVALID_OPERATION;
  if (recnum + amount > gpu.fb_size)
    amount = gpu.fb_size - recnum;
  *data = (io_buf_ptr_t) malloc (amount);
  if (!*data)
    return D_NO_MEMORY;
  memcpy (*data, (char *) gpu.fb + recnum, amount);
  *len = amount;
  return 0;
}

static io_return_t
intel_write (void *obj, mach_port_t reply, mach_msg_type_name_t reply_type,
	     dev_mode_t mode, recnum_t recnum, io_buf_ptr_t data,
	     unsigned len, int *amount)
{
  if (!gpu.fb || recnum >= gpu.fb_size)
    return D_INVALID_OPERATION;
  if (recnum + len > gpu.fb_size)
    len = gpu.fb_size - recnum;
  memcpy ((char *) gpu.fb + recnum, data, len);
  *amount = len;
  return 0;
}

static io_return_t
intel_get_status (void *obj, dev_flavor_t flavor, dev_status_t status,
		  mach_msg_type_number_t *len)
{
  switch (flavor)
    {
    case DRM_IOCTL_VERSION:
      {
	struct drm_version *v = (struct drm_version *) status;
	static const char name[] = "i915";
	static const char date[] = __DATE__;
	static const char desc[] = "Intel GPU (Hurd drm-intel)";
	v->version_major = 1;
	v->version_minor = 6;
	v->version_patchlevel = 0;
	v->name_len = sizeof name;
	v->name = (char *) name;
	v->date_len = sizeof date;
	v->date = (char *) date;
	v->desc_len = sizeof desc;
	v->desc = (char *) desc;
	*len = sizeof *v;
	return 0;
      }
    case DRM_IOCTL_GET_UNIQUE:
      {
	struct drm_unique *u = (struct drm_unique *) status;
	u->unique_len = strlen (gpu.unique) + 1;
	u->unique = gpu.unique;
	*len = sizeof *u;
	return 0;
      }
    case DRM_IOCTL_GET_CAP:
      {
	struct drm_get_cap *c = (struct drm_get_cap *) status;
	if (c->capability == DRM_CAP_DUMB_BUFFER)
	  c->value = 1;
	else
	  c->value = 0;
	*len = sizeof *c;
	return 0;
      }
    case DRM_IOCTL_MODE_GETRESOURCES:
      {
	struct drm_mode_card_res *r = (struct drm_mode_card_res *) status;
	/* Pas de KMS : on reporte une ressource vide mais des bornes cohérentes.  */
	memset (r, 0, sizeof *r);
	r->min_width = 640;  r->max_width = 4096;
	r->min_height = 480; r->max_height = 4096;
	*len = sizeof *r;
	return 0;
      }
    case FBIOGET_VSCREENINFO:
      {
	struct fb_var_screeninfo *v = (struct fb_var_screeninfo *) status;
	memset (v, 0, sizeof *v);
	v->xres = 1024; v->yres = 768;
	v->xres_virtual = 1024; v->yres_virtual = 768;
	v->bits_per_pixel = 32;
	v->red.offset = 16;   v->red.length = 8;
	v->green.offset = 8;  v->green.length = 8;
	v->blue.offset = 0;   v->blue.length = 8;
	*len = sizeof *v;
	return 0;
      }
    case FBIOGET_FSCREENINFO:
      {
	struct fb_fix_screeninfo *f = (struct fb_fix_screeninfo *) status;
	memset (f, 0, sizeof *f);
	strcpy (f->id, "intelfb");
	f->smem_start = (unsigned long) gpu.fb;
	f->smem_len = gpu.fb_size;
	f->type = 0; /* FB_TYPE_PACKED_PIXELS */
	f->visual = 2; /* FB_VISUAL_TRUECOLOR */
	f->line_length = 1024 * 4;
	*len = sizeof *f;
	return 0;
      }
    default:
      return D_INVALID_OPERATION;
    }
}

static io_return_t
intel_set_status (void *obj, dev_flavor_t flavor, dev_status_t status,
		  mach_msg_type_number_t len)
{
  switch (flavor)
    {
    case DRM_IOCTL_SET_CLIENT_CAP:
      /* On accepte toutes les client caps (DUMB_BUFFER etc.).  */
      return 0;
    default:
      return D_INVALID_OPERATION;
    }
}

/* device_map : expose le framebuffer (aperture BAR2) au client.  */
static io_return_t
intel_map (void *obj, vm_prot_t prot, vm_offset_t offset, vm_size_t size,
	   mach_port_t *pager, boolean_t unmap)
{
  kern_return_t kr;

  if (!gpu.fb || offset >= gpu.fb_size)
    return D_INVALID_OPERATION;
  if (offset + size > gpu.fb_size)
    size = gpu.fb_size - offset;

  kr = vm_region_create_proxy (mach_task_self (),
			       (vm_address_t) gpu.fb + offset,
			       prot, size, pager);
  if (kr != KERN_SUCCESS)
    return D_INVALID_OPERATION;
  return 0;
}

static struct machdev_device_emulation_ops intel_emul_ops = {
  .init = NULL,
  .reference = NULL,
  .dealloc = NULL,
  .dev_to_port = NULL,
  .open = intel_open,
  .close = intel_close,
  .write = intel_write,
  .write_inband = NULL,
  .read = intel_read,
  .read_inband = NULL,
  .set_status = intel_set_status,
  .get_status = intel_get_status,
  .set_filter = NULL,
  .map = intel_map,
  .no_senders = NULL,
  .write_trap = NULL,
  .writev_trap = NULL,
  .sync = NULL,
};

/* ---- Démarrage du serveur (pattern machdev_trivfs, cf. rumpdisk) ---- */

static const struct argp_option options[] = {
  {"host-priv-port",   'h', "PORT", 0, "Host private port PORT"},
  {"device-master-port", 'd', "PORT", 0, "Device master port PORT"},
  {"next-task",        'N', "TASK", 0, "Next bootstrap task TASK"},
  {0}
};

static error_t
parse_opt (int key, char *arg, struct argp_state *state)
{
  struct { int host_priv; int dev_master; int next_task; } *values = state->hook;
  switch (key)
    {
    case 'h': values->host_priv = atoi (arg); break;
    case 'd': values->dev_master = atoi (arg); break;
    case 'N': values->next_task = atoi (arg); break;
    case ARGP_KEY_INIT:
      state->child_inputs[0] = state->input;
      values = malloc (sizeof *values);
      if (!values) return ENOMEM;
      state->hook = values;
      memset (values, 0, sizeof *values);
      break;
    case ARGP_KEY_SUCCESS:
      _hurd_host_priv = values->host_priv;
      _hurd_device_master = values->dev_master;
      bootstrap_resume_task = values->next_task;
      break;
    default:
      return ARGP_ERR_UNKNOWN;
    }
  return 0;
}

static struct argp_child empty_argp_children[] = {{0}};
static struct argp drm_intel_argp = {options, parse_opt, 0, 0, empty_argp_children};

static int __thread wired = 0;

static int
drm_intel_demuxer (mach_msg_header_t *inp, mach_msg_header_t *outp)
{
  pthread_once (&gpu_init_once, intel_gpu_hw_init);
  if (!wired)
    {
      mach_port_t self = mach_thread_self ();
      thread_wire (_hurd_host_priv, self, TRUE);
      mach_port_deallocate (mach_task_self (), self);
      wired = 1;
    }
  return machdev_demuxer (inp, outp);
}

static void *
drm_intel_server_loop (void *arg)
{
  pthread_setname_np (pthread_self (), "drm-intel");
  do
    {
      ports_manage_port_operations_multithread (machdev_device_bucket,
						drm_intel_demuxer,
						1000 * 60 * 2,
						1000 * 60 * 10,
						0);
    }
  while (1);
  return NULL;
}

int
main (int argc, char **argv)
{
  mach_port_t bootstrap = MACH_PORT_NULL;
  error_t err;
  pthread_t t;

  err = argp_parse (&drm_intel_argp, argc, argv, 0, 0, NULL);
  if (err)
    error (1, err, "Missing parameters for bootstrap");

  machdev_trivfs_init (argc, argv, bootstrap_resume_task,
		       "drm-intel", "/dev/drm/card0", &bootstrap);

  err = wire_task_self ();
  if (err)
    error (1, err, "cannot lock all memory");

  machdev_register (&intel_emul_ops);
  machdev_device_init ();

  err = pthread_create (&t, NULL, drm_intel_server_loop, NULL);
  if (err)
    return err;
  pthread_detach (t);

  machdev_trivfs_server_startup (bootstrap);
  machdev_trivfs_server_loop (NULL);
  return 0;
}
