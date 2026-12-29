---
icon: lucide/download
---

# Installation

The packages target Ubuntu 26.04 on amd64 and are published as a signed flat
`apt` repository attached to [GitHub Releases](https://github.com/fabianwimberger/linux-cachyos-deb/releases).
Read [Safety](../guide/safety.md) before installing.

## Flavors

All three flavors share the same CachyOS patch set and Ubuntu base config;
they differ in the CPU they are compiled and tuned for.

| Package | Baseline | CPU requirements |
|---|---|---|
| `linux-cachyos-x64v3` | x86-64-v3 | AVX2, BMI2, FMA, MOVBE, ABM, F16C, XSAVE. Haswell and Zen 1 onwards. |
| `linux-cachyos-x64v4` | x86-64-v4 | x64-v3 plus AVX-512 F/BW/CD/DQ/VL. Zen 4, Zen 5, Skylake-X, Ice Lake-SP. |
| `linux-cachyos-znver4` | AMD Zen 4 | AuthenticAMD Zen 4 (family 19h) or Zen 5 (family 1Ah), plus the flags x64-v4 needs and `-march=znver4` adds (AVX-512 VNNI, BF16, VBMI2, VBMI, GFNI, VAES, VPCLMULQDQ). |

The package's `preinst` checks `/proc/cpuinfo` and refuses to install when the
required flags are missing or, for `znver4`, when the CPU is not AMD.

## Add the apt repository

Trust the repository key, compare the fingerprint, then add the flat repo:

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
```

## Install and boot

```bash
sudo apt install linux-cachyos-x64v4   # or -x64v3, or -znver4 on fresh AMD
```

The metapackage pulls in the matching `linux-image-*` and `linux-headers-*`
packages. Ubuntu's kernel stays installed, and both kernels appear in the GRUB
menu. Test the new kernel with a one-shot boot, so a power cycle returns to the
old kernel with nothing to undo:

```bash
sudo grub-reboot "Advanced options for Ubuntu>Ubuntu, with Linux <release>-cachyos-<flavor>"
sudo reboot
```

Use the release and flavor you installed; `uname -r` on the new kernel prints
it. After the first boot, check `aa-status` for AppArmor and `dkms status -k
<release>` if you use out-of-tree modules. Only set the new kernel as the
default in GRUB after it behaves.

## Updating

Updates arrive through `apt` on upstream's point-release schedule. Remove a
kernel flavor with `sudo apt remove linux-cachyos-<flavor>`.
