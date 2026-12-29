---
icon: lucide/house
---

# linux-cachyos-deb

CachyOS kernels, packaged for Ubuntu.

CachyOS ships a tuned kernel — its own patch set, ThinLTO, `-O3`, AutoFDO,
full preemption, and x86-64-v3/v4/znver4 builds — but only for Arch. This makes
the same kernel installable on Ubuntu via `apt`, alongside the stock kernel,
without replacing or breaking it.

The config starts from Ubuntu's own generic kernel config and applies the
CachyOS profile on top. That keeps Ubuntu's assumptions intact: AppArmor,
snapd, BTF, initramfs-tools and the standard module set all still work. A
straight repackage of the Arch build wouldn't, because CachyOS's `CONFIG_LSM`
drops AppArmor.

!!! warning "Read Safety before installing"

    These packages install alongside Ubuntu's kernel; they never replace it.
    A CPU guard refuses unsupported hardware, ZFS is not built, and Secure
    Boot relies on the machine's existing MOK. See [Safety](guide/safety.md).

## Features

- **Signed upstream source** — the CachyOS tarball is GPG-verified against pinned keys and a pinned SHA-256 before anything is built.
- **Ubuntu base config** — starts from Ubuntu's own config, so the whole delta is a few greppable fragment files in `config/fragments/`.
- **Coexists with Ubuntu's kernel** — nothing is replaced; upgrades flow through `apt` like any other package.
- **CPU guard** — the image refuses to install on hardware below its baseline (or on non-AMD for znver4) rather than producing an unbootable system.

## Quick start

### Install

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

Ubuntu's kernel stays installed — pick either one in GRUB. Try the new kernel
once with `sudo grub-reboot "<entry>" && sudo reboot`, then set it as the
default if it behaves. See [Installation](getting-started/install.md) for
flavor requirements and [Safety](guide/safety.md) before installing.

### Build it yourself

```bash
make image       # build container (ubuntu:26.04, clang from the archive)
make fetch       # download + GPG-verify the CachyOS source tarball
make config      # generate .config (x64v4 by default)
make build       # compile the kernel
make package     # .debs + CPU guard + metapackage
make everything  # all flavors from kernel.env, plus the apt repo
```

`make config FLAVOR=x64v3`, `make build JOBS=8` etc. override the defaults.
See [Build from source](getting-started/build.md) and
[Configuration](getting-started/configuration.md).

## How it works

```mermaid
flowchart LR
    S[CachyOS tarball<br/>GPG + SHA-256 check] --> C[Ubuntu config<br/>+ CachyOS fragments]
    C --> B[Build<br/>clang, ThinLTO, AutoFDO]
    B --> P[.debs + CPU guard<br/>+ metapackage]
    P --> R[Signed flat apt repo<br/>on GitHub Releases]
```

Config, build, and packaging run in an `ubuntu:26.04` container, once per flavor
(`x64v3`, `x64v4`, `znver4`). A tag on `main` runs the same steps in CI and
publishes the repo as release assets, which is what `apt` reads.

## Documentation

- [Installation](getting-started/install.md)
- [Build from source](getting-started/build.md)
- [Configuration](getting-started/configuration.md)
- [Safety](guide/safety.md)
- [AutoFDO profiling](guide/profiling.md)
- [Benchmarks](guide/benchmarks.md)
- [Contributing](project/contributing.md)
- [Security](project/security.md)
- [Source and license](project/source.md)
