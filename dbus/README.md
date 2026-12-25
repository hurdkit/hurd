# D-Bus on GNU Hurd

This directory holds the Hurd-native glue for running D-Bus (and hence
GNOME) on the Hurd.

## Design

* **No dedicated translator.** The system bus is a plain `dbus-daemon`
  process listening on a filesystem socket
  (`/run/dbus/system_bus_socket`, see `_HURD_DBUS_SYSTEM_BUS_SOCKET` in
  `hurd/paths.h`).  Filesystem Unix sockets are served by the existing
  `pflocal` translator on `/servers/socket/1`.
* **No abstract sockets.** Hurd's pflocal only supports path-based
  sockets.  Always use `unix:path=...` addresses; the tests of
  dbus/glib that use `unix:abstract=...` must be skipped on Hurd.
* **Credentials.** Linux `SO_PEERCRED`/`SCM_CREDENTIALS` do not exist on
  Hurd.  pflocal passes the sender's *auth port* via `SCM_RIGHTS`; the
  dbus-daemon port must resolve it through the `auth` server
  (`auth_getuid`).  This is the well-known Debian GNU/Hurd dbus patch
  and is **blocking**: without it the bus rejects every EXTERNAL
  connection.
* **System bus startup.** `daemons/runsystem.hurd.sh.in` starts
  `dbus-daemon --system` right after pflocal, with `/run` on tmpfs.
* **Session bus.** `hurd-dbus-session` (built here) launches a session
  bus on a filesystem socket and prints `DBUS_SESSION_BUS_ADDRESS`.

## Build

The `dbus` subdirectory is added to `prog-subdirs` when configure is run
with `--enable-gnome` and `dbus-1` is found by pkg-config
(`HAVE_LIBDBUS=yes` in `config.make`).
