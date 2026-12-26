# Compilation croisée du Hurd pour riscv64

Guide complet pour recompiler GNU Hurd 0.9 en cross-compilation riscv64 depuis un hôte x86_64 Debian.

## Prérequis (hôte x86_64 Debian 13)

```bash
sudo apt-get update
sudo apt-get install -y \
  gcc-14-riscv64-linux-gnu \
  binutils-riscv64-linux-gnu \
  autoconf automake libtool pkg-config \
  bison flex gawk texinfo \
  git build-essential
```

### MIG cross-compilé pour riscv64

Le générateur d'interfaces Mach (MIG) doit être compilé pour la cible riscv64 :

```bash
# Compiler mig pour riscv64 (depuis les sources de mig)
# Le binaire resulting doit être installé comme /usr/local/bin/riscv64-gnu-mig
# Sur Debian, le package mig-for-riscv64 ou une compilation manuelle est nécessaire :
#
#   git clone https://github.com/gnu-mig/mig.git
#   cd mig
#   autoreconf -fi
#   mkdir build-riscv64 && cd build-riscv64
#   ../configure --host=riscv64-gnu --build=x86_64-linux-gnu \
#     CC=riscv64-linux-gnu-gcc
#   make -j$(nproc)
#   sudo cp mig /usr/local/bin/riscv64-gnu-mig
```

Vérification :
```bash
riscv64-gnu-mig --version
# ou
/usr/local/bin/riscv64-gnu-mig -version
```

## Compilation du Hurd

```bash
cd /path/to/hurd

# 1. Générer le script configure (si pas déjà fait)
autoreconf -fi

# 2. Créer le répertoire de build dédié
mkdir -p build-riscv64
cd build-riscv64

# 3. Configurer la cross-compilation
../configure \
  --host=riscv64-gnu \
  --build=x86_64-linux-gnu \
  CC=riscv64-linux-gnu-gcc \
  --without-parted \
  build_alias=x86_64-linux-gnu \
  host_alias=riscv64-gnu

# 4. Compiler
make -j$(nproc)
```

## Vérification

```bash
# Tous les binaires doivent être ELF RISC-V
file sutils/halt
# → ELF 64-bit LSB pie executable, UCB RISC-V, RVC, double-float ABI ...

file libstore/libstore.so.0.3
# → ELF 64-bit LSB shared object, UCB RISC-V ...

# Lister les binaires produits
find . -maxdepth 2 -type f -executable ! -name "*.sh" ! -name "config*"
```

## Paramètres de configuration résultants (config.make)

```
machine = riscv64
asm_syntax = riscv64
CC = riscv64-linux-gnu-gcc
LD = riscv64-gnu-ld
OBJCOPY = riscv64-gnu-objcopy
MIG = riscv64-gnu-mig
```

## Changements source pour le support riscv64

| Fichier | Changement |
|---|---|
| `config.guess` / `config.sub` | Mise à jour autoconf 2.72 avec support `riscv64:Linux:*:*` |
| `configure.ac` | Ajout `--enable-gnome` (détection dbus/glib/gtk) |
| `Makefile` | Sous-dirs `dbus/` et `gnome/` si libs disponibles |
| `hurd/paths.h` | Ajout `_HURD_DBUS_SYSTEM_BUS_SOCKET` |
| `daemons/runsystem.hurd.sh.in` | Démarrage du bus D-Bus système au boot |
| `libftpconn/unix.c` | Guard `sa_len` avec `#if defined(__GNU__)` |
| `ext2fs/dir.c`, `fatfs/dir.c`, `tmpfs/dir.c` | Guard `d_namlen` avec `#ifdef __GNU__` |
| `libdiskfs/`, `libpipe/`, `libpager/`, `libstore/`, `libbpf/`, `libshouldbeinlibc/`, `isofs/` | Fixes de portabilité (include manquants, types) |
| `dbus/` (nouveau) | `hurd-dbus-session.c` — session D-Bus pour le Hurd |
| `gnome/` (nouveau) | README intégration GNOME |

## Limites connues

- **GNU Mach n'a pas encore de port riscv64** — le microkernel gnumach ne compile pas nativement en riscv64 (seuls i386, x86_64, aarch64 sont supportés). Le Hurd compilé ici est prévu pour tourner sur Linux (sysdeps Linux) ou nécessite un port gnumach riscv64 à venir.
- Les binaires sont des exécutables **GNU/Linux riscv64** (interpréteur `/lib/ld-linux-riscv64-lp64d.so.1`), pas des binaires Mach natifs.

## Utilisation avec QEMU

Voir `mistral-vm-debian-hurd/qemu-riscv64-vm/README.md` pour lancer une VM riscv64 avec ces binaires.
