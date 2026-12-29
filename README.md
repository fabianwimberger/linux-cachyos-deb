# linux-cachyos-deb

[![CI](https://github.com/fabianwimberger/linux-cachyos-deb/actions/workflows/ci.yml/badge.svg)](https://github.com/fabianwimberger/linux-cachyos-deb/actions/workflows/ci.yml)
[![License: GPL-2.0](https://img.shields.io/badge/License-GPL--2.0-blue.svg)](LICENSE)

CachyOS kernels, packaged for Ubuntu — the CachyOS patch set and tuned build on
top of Ubuntu's kernel config, installed alongside the stock kernel from a
signed apt repository. See the
[documentation](https://fabianwimberger.github.io/linux-cachyos-deb/) for
installation, safety, configuration, benchmarks and profiling.

## Install

```bash
# trust the repository key
curl -fsSL https://github.com/fabianwimberger/linux-cachyos-deb/releases/latest/download/linux-cachyos-deb-archive-keyring.gpg \
  | sudo tee /usr/share/keyrings/linux-cachyos-deb.gpg > /dev/null

# compare the fingerprint before trusting it: 8378 F57B 00D6 FA1F 4129  89C7 501F 5C5D F11B 0753
gpg --show-keys /usr/share/keyrings/linux-cachyos-deb.gpg

# add the flat repo
echo "deb [signed-by=/usr/share/keyrings/linux-cachyos-deb.gpg] \
https://github.com/fabianwimberger/linux-cachyos-deb/releases/latest/download ./" \
  | sudo tee /etc/apt/sources.list.d/linux-cachyos-deb.list

sudo apt update
sudo apt install linux-cachyos-x64v4   # or -x64v3, or -znver4 on fresh AMD
```

Ubuntu's kernel stays installed; pick either in GRUB. See
[Installation](https://fabianwimberger.github.io/linux-cachyos-deb/getting-started/install/)
for flavors and CPU requirements, and
[Safety](https://fabianwimberger.github.io/linux-cachyos-deb/guide/safety/)
before installing.

## Build

```bash
make image       # build container (ubuntu:26.04, clang from the archive)
make fetch       # download + GPG-verify the CachyOS source tarball
make config      # generate .config (x64v4 by default)
make build       # compile the kernel
make package     # .debs + CPU guard + metapackage
make everything  # all flavors from kernel.env, plus the apt repo
```

See [Build from source](https://fabianwimberger.github.io/linux-cachyos-deb/getting-started/build/)
and [Configuration](https://fabianwimberger.github.io/linux-cachyos-deb/getting-started/configuration/).

## Benchmarks

Bare metal, AMD Ryzen AI 9 365 on Ubuntu 26.04 against stock
`7.0.0-48-generic`: scheduler-, VM- and IPC-heavy loads gain, futex loses, and
userspace control stays flat. Full results in
[Benchmarks](https://fabianwimberger.github.io/linux-cachyos-deb/guide/benchmarks/).

## License

GPL-2.0. Not affiliated with CachyOS or Canonical. See
[Source and license](https://fabianwimberger.github.io/linux-cachyos-deb/project/source/),
[SOURCE-OFFER.md](SOURCE-OFFER.md), [Security](SECURITY.md) and
[Contributing](CONTRIBUTING.md).
