# GNOME on GNU Hurd

Porting order (minimal stack first; do **not** port dbus-glib, use
GDBus from GIO instead):

1. **glib-2.0 / gio-2.0** -- foundation (GObject, GMainLoop, GDBus).
   Watch for missing `eventfd`, `inotify`, `accept4`: glib has pipe /
   poll fallbacks, verify with `AC_CHECK_FUNCS`.
2. **dbus-1** -- see `dbus/README.md` for the Hurd-specific issues
   (credentials via auth ports, no abstract sockets, no systemd
   activation: process-launch activation only).
3. **gdk-pixbuf, pango, cairo, atk** -- GTK prerequisites.
4. **gtk+-3.0** -- prefer the broadway backend, or a native backend on
   top of `console-client/` + `libcons/`, since there is no X11/Wayland
   on riscv64 yet.
5. **D-Bus services** -- polkit, upower, udisks2, gvfs (system bus).
6. **gnome-session / gnome-shell (mutter)** -- final, heaviest step.

This directory is added to `other-subdirs` when configure is run with
`--enable-gnome` and `gtk+-3.0` is found (`HAVE_GTK=yes`).

## Verifiable milestones

1. A Hurd-native client can talk to the system bus (`gdbus call ...`).
2. `gtk3-demo` renders via broadway.
3. `gnome-session` starts.
