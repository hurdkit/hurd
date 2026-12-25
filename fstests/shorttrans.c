/* Set passive translator records of changing length on one node.
   Copyright (C) 2026 Free Software Foundation, Inc.

   This file is part of the GNU Hurd.

   The GNU Hurd is free software; you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 2, or (at your option)
   any later version.

   The GNU Hurd is distributed in the hope that it will be useful, but
   WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
   GNU General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with the GNU Hurd; see the file COPYING.  If not, write to
   the Free Software Foundation, 675 Mass Ave, Cambridge, MA 02139, USA.  */

/* A record which replaces a longer or a shorter one has to be read back as
   it was set.

   Usage: shorttrans [FILE].  FILE is made if it is not there, and is left
   without a record.  It has to be on the file system to be tested.  */

#define _GNU_SOURCE
#include <error.h>
#include <errno.h>
#include <fcntl.h>
#include <hurd.h>
#include <hurd/fs.h>
#include <hurd/fsys.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

/* The length of each record in turn; 0 removes it.  */
static const size_t lengths[] = { 300, 20, 80, 300, 20, 0, 50 };

int
main (int argc, char **argv)
{
  const char *name = argc > 1 ? argv[1] : "shorttrans-file";
  char record[512];
  size_t i, failures = 0;
  file_t node;

  node = file_name_lookup (name, O_CREAT | O_NOTRANS, 0644);
  if (node == MACH_PORT_NULL)
    error (1, errno, "%s", name);

  for (i = 0; i <= sizeof lengths / sizeof lengths[0]; i++)
    {
      /* One more turn at the end leaves the node without a record.  */
      size_t len = i < sizeof lengths / sizeof lengths[0] ? lengths[i] : 0;
      char *got = record + sizeof record / 2;
      mach_msg_type_number_t got_len = sizeof record / 2;
      error_t err;

      /* The name of a program and one argument of one letter repeated.  */
      memset (record, 'a' + i, len);
      if (len)
	{
	  memcpy (record, "/hurd/null", sizeof "/hurd/null");
	  record[len - 1] = '\0';
	}

      err = file_set_translator (node, FS_TRANS_SET, 0, 0, record, len,
				 MACH_PORT_NULL, MACH_MSG_TYPE_COPY_SEND);
      if (!err && len)
	{
	  char *data = got;

	  err = file_get_translator (node, &data, &got_len);
	  if (!err && (got_len != len || memcmp (data, record, len)))
	    err = EGRATUITOUS;
	  if (!err && data != got)
	    munmap (data, got_len);
	}

      printf ("record of %zu bytes: %s\n", len,
	      err ? strerror (err) : "ok");
      if (err)
	failures++;
    }

  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
