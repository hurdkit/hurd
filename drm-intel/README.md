# drm-intel — Support des GPU Intel sur GNU Hurd x86_64

Serveur translator `drm-intel` qui apporte un premier support des GPU
Intel (i915, vendor `0x8086`, classe PCI `0x03`) sur GNU Hurd x86_64 :

- **Claim du device** via le `pci-arbiter` (`/servers/bus/pci`), en
  utilisant libpciaccess. Aucun pilote i915 n'existant dans gnumach,
  il n'y a pas de conflit de claim avec le noyau.
- **Mapping des BARs** : BAR0 (registres MMIO i915) et BAR2 (aperture
  GTT = framebuffer).
- **Node `/dev/drm/card0`** (char device, libmachdev) :
  - ioctls DRM de base via `device_get/set_status` :
    `DRM_IOCTL_VERSION`, `DRM_IOCTL_GET_UNIQUE`, `DRM_IOCTL_GET_CAP`
    (`DRM_CAP_DUMB_BUFFER`), `DRM_IOCTL_SET_CLIENT_CAP`,
    `DRM_IOCTL_MODE_GETRESOURCES` (ressources vides, pas de KMS) ;
  - ioctls fbdev `FBIOGET_VSCREENINFO` / `FBIOGET_FSCREENINFO` ;
  - `read`/`write` sur le framebuffer (aperture BAR2) ;
  - `device_map` du framebuffer via `vm_region_create_proxy`.

## Limites actuelles

Pas de KMS (kernel mode-setting) : gnumach ne pilote pas l'i915, donc
pas de changement de mode, pas de glamor/DRI3. Le framebuffer exposé est
celui configuré par le BIOS (VESA/VGA). C'est suffisant pour un rendu
2D (console-client, Xorg `fbdev`/`modesetting` en shadowfb).

## Compilation

Le répertoire est pris en charge automatiquement par le build (glob
`*/Makefile`). Depuis un arbre de build x86_64 :

```sh
mkdir -p build-x86_64 && cd build-x86_64
../configure --host=x86_64-linux-gnu --build=x86_64-linux-gnu
make -C drm-intel
```

## Utilisation sur Hurd x86_64

```sh
mkdir -p /dev/drm
settrans -a /dev/drm/card0 /hurd/drm-intel
# test :
cat /dev/drm/card0 | head -c 64 | xxd   # read framebuffer
```
