# linux-cachyos-deb

[![CI](https://github.com/fabianwimberger/linux-cachyos-deb/actions/workflows/ci.yml/badge.svg)](https://github.com/fabianwimberger/linux-cachyos-deb/actions/workflows/ci.yml)
[![License: GPL-2.0](https://img.shields.io/badge/License-GPL--2.0-blue.svg)](LICENSE)

The CachyOS kernel packaged for Ubuntu 26.04, installed next to the stock kernel from a signed apt repository.

**[Documentation](https://fabianwimberger.github.io/linux-cachyos-deb/)** · [Releases](https://github.com/fabianwimberger/linux-cachyos-deb/releases)

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/benchmarks-dark.svg">
    <img src="docs/assets/benchmarks-light.svg" width="480" alt="Chart of 24 benchmarks against the stock Ubuntu kernel: most gain, futex, two network tests and a few others lose">
  </picture>
</p>

> [!WARNING]
> A third-party kernel can fail to boot, and it has no ZFS. Test it with a [one-shot boot](https://fabianwimberger.github.io/linux-cachyos-deb/getting-started/install/) and read [Safety](https://fabianwimberger.github.io/linux-cachyos-deb/guide/safety/) first.

## Quick Start

```bash
curl -fsSL https://github.com/fabianwimberger/linux-cachyos-deb/releases/latest/download/linux-cachyos-deb-archive-keyring.gpg \
  | sudo tee /usr/share/keyrings/linux-cachyos-deb.gpg > /dev/null

# compare before trusting it: 8378 F57B 00D6 FA1F 4129  89C7 501F 5C5D F11B 0753
gpg --show-keys /usr/share/keyrings/linux-cachyos-deb.gpg

echo "deb [signed-by=/usr/share/keyrings/linux-cachyos-deb.gpg] \
https://github.com/fabianwimberger/linux-cachyos-deb/releases/latest/download ./" \
  | sudo tee /etc/apt/sources.list.d/linux-cachyos-deb.list

sudo apt update
sudo apt install linux-cachyos-x64v4   # or -x64v3, or -znver4 on AMD Zen 4/5
```

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/assets/install-dark.gif">
  <img src="docs/assets/install-light.gif" width="100%" alt="Ubuntu 26.04 terminal: linux-cachyos-znver4 is installed with apt, grub-reboot selects it for one boot, GRUB starts it and uname -r prints 7.4.0-cachyos-znver4">
</picture>

*Install and one-shot boot in a virtual machine, waiting times cut.*

To build the packages yourself (Docker, 60 GB free disk per flavor):

```bash
git clone https://github.com/fabianwimberger/linux-cachyos-deb.git
cd linux-cachyos-deb
make image
make all FLAVOR=x64v4
```

`make everything` builds all flavors and the apt repository instead.

## How It Works

```mermaid
flowchart LR
  S([CachyOS source]):::ext --> C[Configure<br/>Ubuntu base]
  C --> B[Build<br/>clang, ThinLTO]
  B --> P[Package<br/>CPU guard]
  P --> R[(apt repo<br/>signed)]:::store
  classDef default fill:#868d8614,stroke:#868d86
  classDef ext stroke:#868d86,stroke-dasharray:4 3
  classDef store fill:#45a06226,stroke:#45a062
```

The source tarball is verified before anything is built. A `v*` tag builds all flavors in CI and publishes the repository as release assets.

Independent project, not affiliated with CachyOS or Canonical.

## License

[GPL-2.0](LICENSE). See [Source and license](https://fabianwimberger.github.io/linux-cachyos-deb/project/source/), [SOURCE-OFFER.md](SOURCE-OFFER.md), [Security](SECURITY.md) and [Contributing](CONTRIBUTING.md).
