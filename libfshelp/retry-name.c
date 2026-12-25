/* Extend the name with which a lookup goes on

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
   along with this program.  If not, see <https://www.gnu.org/licenses/>.  */

#include <errno.h>
#include <string.h>

#include "fshelp.h"

error_t
fshelp_extend_retry_name (char *retry_name, const char *sep, const char *rest)
{
  size_t len = strlen (retry_name);
  size_t seplen = strlen (sep), restlen = strlen (rest);

  if (restlen >= sizeof (string_t)
      || len + seplen + restlen >= sizeof (string_t))
    return ENAMETOOLONG;

  memcpy (retry_name + len, sep, seplen);
  memcpy (retry_name + len + seplen, rest, restlen + 1);
  return 0;
}
