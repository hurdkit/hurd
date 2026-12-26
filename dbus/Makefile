# D-Bus integration for the GNU Hurd.
#
#   Copyright (C) 2026 Free Software Foundation, Inc.
#
#   This program is free software; you can redistribute it and/or
#   modify it under the terms of the GNU General Public License as
#   published by the Free Software Foundation; either version 2, or (at
#   your option) any later version.

dir := dbus
makemode := server

# Hurd-native helper that brings up a session bus over pflocal.
target = hurd-dbus-session

SRCS = hurd-dbus-session.c
OBJS = $(SRCS:.c=.o)
HURDLIBS = shouldbeinlibc
LDLIBS = -lpthread

include ../Makeconf
