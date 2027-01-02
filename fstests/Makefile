# Copyright (C) 1993, 1994, 1995, 1996 Free Software Foundation, Inc.
# This file is part of the GNU Hurd.
# 
# The GNU Hurd is free software; you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation; either version 2, or (at your option)
# any later version.
#
# The GNU Hurd is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
# 
# You should have received a copy of the GNU General Public License
# along with the GNU Hurd; see the file COPYING.  If not, write to
# the Free Software Foundation, 675 Mass Ave, Cambridge, MA 02139, USA.

dir := fstests
makemode := utilities

# Each C file here is a test, except those which MIG makes, so a new one needs
# no change in this file unless it uses a library.  These two are only built
# when asked for.
extra = fdtests opendisk
SRCS = $(filter-out %User.c %Server.c, $(notdir $(wildcard $(srcdir)/*.c)))
targets = $(filter-out $(extra), $(SRCS:.c=))

# Several of them use threads.
LDLIBS = -lpthread

include ../Makeconf

$(SRCS:.c=): %: %.o

freshimage: ../libstore/libstore.a ../libshouldbeinlibc/libshouldbeinlibc.a
cancelearly: ../libfshelp/libfshelp.a ../libports/libports.a ../libihash/libihash.a ../libshouldbeinlibc/libshouldbeinlibc.a
machdevopen: ../libmachdev/libmachdev.a ../libtrivfs/libtrivfs.a ../libfshelp/libfshelp.a ../libiohelp/libiohelp.a ../libports/libports.a ../libihash/libihash.a ../libshouldbeinlibc/libshouldbeinlibc.a
pagercontrol: ../libpager/libpager.a ../libports/libports.a ../libihash/libihash.a ../libshouldbeinlibc/libshouldbeinlibc.a
portlife: ../libports/libports.a ../libihash/libihash.a ../libshouldbeinlibc/libshouldbeinlibc.a
pagergrow: memory_objectUser.o ../libpager/libpager.a ../libports/libports.a ../libihash/libihash.a ../libshouldbeinlibc/libshouldbeinlibc.a
libpager-libsubst = ../libpager/libpager.a
pagergrow.o: memory_object_U.h
nodeerr: ../libfshelp/libfshelp.a ../libports/libports.a ../libihash/libihash.a ../libshouldbeinlibc/libshouldbeinlibc.a
pagerref: memory_objectUser.o ../libpager/libpager.a ../libports/libports.a ../libihash/libihash.a ../libshouldbeinlibc/libshouldbeinlibc.a
pagerref-LDFLAGS = -Wl,--wrap=pthread_setcancelstate \
  -Wl,--wrap=_pager_S_memory_object_init \
  -Wl,--wrap=_pager_S_memory_object_data_request \
  -Wl,--wrap=_pager_S_memory_object_data_return
libpager-libsubst = ../libpager/libpager.a
pagerref.o: memory_object_U.h
memstore: memstore.o ../libstore/libstore.a ../libshouldbeinlibc/libshouldbeinlibc.a

netgoaway: ../libnetfs/libnetfs.a ../libfshelp/libfshelp.a ../libiohelp/libiohelp.a ../libports/libports.a ../libihash/libihash.a ../libshouldbeinlibc/libshouldbeinlibc.a
netgoaway-LDLIBS = -lpthread
authintr: auth_requestUser.o
authintr.o: auth_request_U.h
trivfserr: ../libtrivfs/libtrivfs.a ../libfshelp/libfshelp.a ../libiohelp/libiohelp.a ../libports/libports.a ../libihash/libihash.a ../libshouldbeinlibc/libshouldbeinlibc.a
# The linker can only change the calls of a static library.
libtrivfs-libsubst = ../libtrivfs/libtrivfs.a
trivfserr-LDFLAGS = $(foreach f, \
	mach_port_mod_refs mach_port_allocate mach_port_deallocate \
	mach_port_destroy ports_create_port iohelp_dup_iouser \
	iohelp_create_complex_iouser iohelp_reauth file_check_access \
	io_restrict_auth io_stat file_utimens file_utimes,-Wl,--wrap=$(f))
