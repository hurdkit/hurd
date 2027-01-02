# Copyright (C) 1992, 1993, 1994, 1995, 1996, 2012 Free Software Foundation,
# Inc.
#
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

dir := proc
makemode := server

target = proc
SRCS = wait.c hash.c host.c info.c main.c mgt.c pgrp.c msg.c \
       cpu-types.c stubs.c dead-name.c msg-limit.c

MIGSFLAGS = -imacros $(srcdir)/mig-mutate.h

MIGSTUBS = processServer.o task_notifyServer.o \
	ourmsgUser.o limitedmsgUser.o proc_excUser.o proc_excServer.o
OBJS = $(SRCS:.c=.o) $(MIGSTUBS)
HURDLIBS = ihash ports shouldbeinlibc
LDLIBS = -lpthread

# proc wires what is mapped when it starts, with every page of the initial
# stack that exec allocates.  GNU ld records -z stack-size in
# PT_GNU_STACK p_memsz, which exec honors as the initial stack size.
INITIAL_STACK_SIZE = 1048576
proc-LDFLAGS = -Wl,-z,stack-size=$(INITIAL_STACK_SIZE)

include ../Makeconf

vpath msg-limit.c $(top_srcdir)/libps

mutated_ourmsg_U.h: ourmsg_U.h
	sed -e 's/_msg_user_/_ourmsg_user_/' < $< > $@

# The stubs call __mach_msg; msg_limit_mach_msg destroys the rights which a
# timed out send gave back.
ourmsgUser.o limitedmsgUser.o: CPPFLAGS += -D__mach_msg=msg_limit_mach_msg -include $(top_srcdir)/libps/msg-limit.h
