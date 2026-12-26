# x86_64-gnu build evidence

Native-target build of the GNU Hurd (x86_64-gnu) alongside the riscv64 port,
to show the portability fixes (`#ifdef __GNU__` guards) do not regress the
existing x86_64 target.

Configure:

```
../configure --host=x86_64-gnu --build=x86_64-linux-gnu --without-parted
make -j
```

Logs: `build*.log` (0 compilation errors; only final executable links fail
because a glibc-hurd sysroot is not installed on the build host — same
external limitation as the riscv64 build).
