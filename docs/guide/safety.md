---
icon: lucide/shield
---

# Safety

## Boot failure

Ubuntu's kernel is not removed or replaced; both stay in the GRUB menu (at boot, hold Shift or press Esc if it is hidden). GRUB's default is normally the highest version, which can be this kernel. [Installation](../getting-started/install.md#4-keep-ubuntus-kernel-as-the-default) keeps Ubuntu's kernel as default and tests the new one with a one-shot `grub-reboot`, so a power cycle returns to the old kernel.

To remove it, name the metapackage, image and headers, see [Removing](../getting-started/install.md#removing).

## CPU baseline

An x86-64-v4 kernel on a CPU without AVX-512 resets at boot before anything can
log why. The image's `preinst` reads `/proc/cpuinfo` and refuses to install if
the required flags are missing.

## Secure Boot

The kernel is signed at install time with the machine's own MOK — the key
Ubuntu already generates for DKMS. Disable Secure Boot, or enrol that MOK with
`mokutil`. Only Canonical can sign for the Ubuntu shim, so there's no
shim-signed chain here.

## AppArmor

CachyOS's `CONFIG_LSM` has no AppArmor, which on Ubuntu would leave snapd and
every `/etc/apparmor.d` profile unenforced silently. Ubuntu's config here puts
it back — `verify-config.sh` fails the build if it's missing. Check
`aa-status` after the first boot; Ubuntu's AppArmor carries Canonical patches
that upstream may not, so some profiles might not load.

## DKMS modules

Out-of-tree modules (nvidia, VirtualBox and others) rebuild through DKMS on install. That needs the matching `linux-headers` package, which the metapackage pulls in. These kernels are built with ThinLTO, so modules must be compiled by clang.

Check `dkms status -k <release>` after installing: a failed build shows up as missing hardware, not as an install error.

??? info "Builds with a non-distro `LLVM_VERSION`"

    DKMS calls the unsuffixed `clang` and `lld`. Point them at the kernel's version yourself, for example with `dpkg-divert`. The package only depends on `clang-N` and does not do this.

## ZFS

!!! warning "No ZFS"

    This kernel has no ZFS. Ubuntu's ZFS modules are not built, so a root-on-ZFS system cannot boot it and ZFS pools are inaccessible while it runs.

## Updates

Fixes arrive on upstream's point-release schedule, not Canonical's, and
there's no Livepatch. Rebuild against a new tag to get them.
