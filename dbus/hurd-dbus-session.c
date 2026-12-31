/* hurd-dbus-session.c -- bring up a D-Bus session bus on GNU Hurd.
 *
 * On Linux, dbus-launch/dbus-daemon --session rely on abstract Unix
 * sockets or $XDG_RUNTIME_DIR.  The Hurd has no abstract sockets; all
 * Unix-domain sockets are filesystem sockets served by the pflocal
 * translator on /servers/socket/1.  This helper therefore starts a
 * session bus bound to a filesystem path and prints the resulting
 * DBUS_SESSION_BUS_ADDRESS on stdout, ready to be exported by the
 * login shell.
 *
 *   Copyright (C) 2026 Free Software Foundation, Inc.
 *
 *   This program is free software; you can redistribute it and/or
 *   modify it under the terms of the GNU General Public License as
 *   published by the Free Software Foundation; either version 2, or (at
 *   your option) any later version.
 */

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>

#include <hurd/paths.h>

#ifndef _HURD_DBUS_SYSTEM_BUS_SOCKET
#define _HURD_DBUS_SYSTEM_BUS_SOCKET "/run/dbus/system_bus_socket"
#endif

/* Default session bus socket; lives on tmpfs mounted at /run.  */
#define SESSION_BUS_SOCKET "/run/dbus/session-bus"

int
main (int argc, char **argv)
{
  const char *socket = SESSION_BUS_SOCKET;
  const char *address;
  pid_t pid;

  if (argc > 1)
    socket = argv[1];

  /* Make sure /run/dbus exists (tmpfs).  */
  if (mkdir ("/run/dbus", 0755) < 0 && errno != EEXIST)
    {
      perror ("mkdir /run/dbus");
      return 1;
    }

  pid = fork ();
  if (pid < 0)
    {
      perror ("fork");
      return 1;
    }
  if (pid == 0)
    {
      /* Child: exec the session bus daemon on a filesystem socket.
	 dbus-daemon on Hurd must be built with the credentials patch
	 (peer credentials come from the sender's auth port passed by
	 pflocal via SCM_RIGHTS, not from SO_PEERCRED).  */
      execlp ("dbus-daemon", "dbus-daemon",
	      "--session", "--fork",
	      "--address=unix:path=", socket,
	      (char *) NULL);
      perror ("exec dbus-daemon");
      _exit (127);
    }

  /* Parent: report the address so the caller can export it.  */
  address = getenv ("DBUS_SESSION_BUS_ADDRESS");
  if (address)
    printf ("%s\n", address);
  else
    printf ("unix:path=%s\n", socket);
  return 0;
}
