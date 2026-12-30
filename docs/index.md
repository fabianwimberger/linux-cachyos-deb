---
icon: lucide/house
hide:
  - navigation
  - toc
  - path
---

<div class="hero" markdown>
<div class="hero__text" markdown>

# The CachyOS kernel on Ubuntu

CachyOS ships its tuned kernel only for Arch. These packages bring it to Ubuntu 26.04 through `apt`, installed next to the stock kernel.

[Install](getting-started/install.md){ .md-button .md-button--primary }
[All benchmarks](guide/benchmarks.md){ .md-button }

</div>
<div class="hero__media">
<img class="only-light off-glb" style="max-width:480px;margin:0 auto" src="assets/benchmarks-light.svg" alt="Chart of 24 benchmarks against the stock Ubuntu kernel: most gain, futex, two network tests and a few others lose">
<img class="only-dark off-glb" style="max-width:480px;margin:0 auto" src="assets/benchmarks-dark.svg" alt="Chart of 24 benchmarks against the stock Ubuntu kernel: most gain, futex, two network tests and a few others lose">
</div>
</div>

<div class="grid cards" markdown>

-   :lucide-file-check: **Signed upstream source**

    ---

    The CachyOS tarball is checked against pinned GPG keys and a pinned SHA-256 before anything is built.

-   :lucide-settings: **Ubuntu base config**

    ---

    AppArmor, snapd, BTF and initramfs-tools keep working. The changes are a few fragment files.

-   :lucide-package: **Updates through apt**

    ---

    A signed repository, upgraded like any other package.

-   :lucide-shield: **CPU guard**

    ---

    The image refuses to install on a CPU below its baseline, or on a non-AMD CPU for `znver4`.

</div>

## Quick start

1. Add the signed repository and compare the key fingerprint.
2. Install the flavor for your CPU.
3. Boot it once. Keep it if it works.

<video class="only-light" src="assets/install-light.mp4" poster="assets/install-light-poster.webp" autoplay muted loop playsinline controls aria-label="Ubuntu 26.04 terminal: linux-cachyos-znver4 is installed with apt, grub-reboot selects it for one boot, GRUB starts it and uname -r prints 7.4.0-cachyos-znver4"></video>
<video class="only-dark" src="assets/install-dark.mp4" poster="assets/install-dark-poster.webp" autoplay muted loop playsinline controls aria-label="Ubuntu 26.04 terminal: linux-cachyos-znver4 is installed with apt, grub-reboot selects it for one boot, GRUB starts it and uname -r prints 7.4.0-cachyos-znver4"></video>

<p class="fine">Recorded in a virtual machine, waiting times cut.</p>

[Follow the installation steps](getting-started/install.md){ .md-button }

!!! warning "Read Safety before installing"

    ZFS is not built, and Secure Boot relies on the machine's existing MOK. See [Safety](guide/safety.md).

<p class="fine">GPL-2.0. Not affiliated with CachyOS or Canonical.</p>
