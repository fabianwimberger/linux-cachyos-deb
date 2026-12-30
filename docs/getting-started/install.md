---
icon: lucide/download
---

# Installation

For Ubuntu 26.04 on amd64. The packages come from a signed `apt` repository attached to [GitHub Releases](https://github.com/fabianwimberger/linux-cachyos-deb/releases). Read [Safety](../guide/safety.md) first.

## Choose a flavor

| Your CPU | Flavor | Package |
|---|---|---|
| AMD Zen 4 or Zen 5 | `znver4` | `linux-cachyos-znver4` |
| Other CPU with AVX-512, such as Skylake-X or Ice Lake-SP | `x64v4` | `linux-cachyos-x64v4` |
| AVX2 without AVX-512: Haswell or newer, Zen 1 to Zen 3 | `x64v3` | `linux-cachyos-x64v3` |

All three share the CachyOS patch set and the Ubuntu base config. They differ in the CPU they are compiled for. The package checks `/proc/cpuinfo` and refuses to install on a CPU that lacks a required flag.

??? info "Exact CPU requirements"

    | Flavor | Needs |
    |---|---|
    | `x64v3` | AVX2, BMI2, FMA, MOVBE, ABM, F16C, XSAVE |
    | `x64v4` | The `x64v3` flags plus AVX-512 F, BW, CD, DQ, VL |
    | `znver4` | AuthenticAMD, the `x64v4` flags plus AVX-512 VNNI, BF16, VBMI2, VBMI, GFNI, VAES, VPCLMULQDQ. Built for Zen 4 (family 19h) and Zen 5 (family 1Ah) |

## 1. Trust the repository key

```bash
curl -fsSL https://github.com/fabianwimberger/linux-cachyos-deb/releases/latest/download/linux-cachyos-deb-archive-keyring.gpg \
  | sudo tee /usr/share/keyrings/linux-cachyos-deb.gpg > /dev/null
gpg --show-keys /usr/share/keyrings/linux-cachyos-deb.gpg
```

!!! warning "Compare the fingerprint before you go on"

    It must read `8378 F57B 00D6 FA1F 4129  89C7 501F 5C5D F11B 0753`. If it differs, delete the key file and stop.

## 2. Add the repository

```bash
echo "deb [signed-by=/usr/share/keyrings/linux-cachyos-deb.gpg] \
https://github.com/fabianwimberger/linux-cachyos-deb/releases/latest/download ./" \
  | sudo tee /etc/apt/sources.list.d/linux-cachyos-deb.list
sudo apt update
```

## 3. Install the kernel

=== "x64v4"

    ```bash
    sudo apt install linux-cachyos-x64v4
    ```

=== "x64v3"

    ```bash
    sudo apt install linux-cachyos-x64v3
    ```

=== "znver4"

    ```bash
    sudo apt install linux-cachyos-znver4
    ```

This pulls in the matching `linux-image-*` and `linux-headers-*` packages. Ubuntu's kernel stays installed.

## 4. Keep Ubuntu's kernel as the default

GRUB normally starts the kernel with the highest version, which can be the new one. Set Ubuntu's kernel as the default for the test, so that a restart returns to it.

List the installed versions:

```bash
ls /boot/vmlinuz-*
```

In `/etc/default/grub`, set the default to Ubuntu's kernel, using its version:

```bash
GRUB_DEFAULT="Advanced options for Ubuntu>Ubuntu, with Linux <ubuntu-version>-generic"
```

Then run `sudo update-grub`.

## 5. Boot the new kernel once

`grub-reboot` picks an entry for the next boot only. If the kernel hangs, switch the machine off and on: it starts the default again.

=== "x64v4"

    ```bash
    sudo grub-reboot "Advanced options for Ubuntu>Ubuntu, with Linux <version>-cachyos-x64v4"
    sudo reboot
    ```

=== "x64v3"

    ```bash
    sudo grub-reboot "Advanced options for Ubuntu>Ubuntu, with Linux <version>-cachyos-x64v3"
    sudo reboot
    ```

=== "znver4"

    ```bash
    sudo grub-reboot "Advanced options for Ubuntu>Ubuntu, with Linux <version>-cachyos-znver4"
    sudo reboot
    ```

Then check:

```bash
uname -r        # ends in -cachyos-<flavor>
sudo aa-status  # AppArmor
dkms status -k "$(uname -r)"  # only if you use out-of-tree modules
```

## 6. Make it the default

Only after it behaves: set `GRUB_DEFAULT=0` again (the highest version) and run `sudo update-grub`.

```mermaid
flowchart TB
  I([apt install]):::ext --> G{CPU guard}
  G -->|wrong CPU| X[Install refused]
  G -->|ok| D[Ubuntu kernel<br/>stays default]
  D --> O[One-shot boot<br/>grub-reboot]
  O --> W{Works?}
  W -->|no| F[Power cycle<br/>Ubuntu kernel]
  W -->|yes| K([CachyOS kernel<br/>as default]):::out
  classDef ext stroke:#868d86,stroke-dasharray:4 3
  classDef out fill:#45a06266,stroke:#45a062
```

## Updating

Updates arrive through `apt` when the project releases a new version, following upstream's point releases.

## Removing

Boot Ubuntu's kernel first. Removing `linux-cachyos-<flavor>` alone leaves the kernel installed, so name its image and headers too.

=== "x64v4"

    ```bash
    sudo apt remove linux-cachyos-x64v4 'linux-image-*-cachyos-x64v4' 'linux-headers-*-cachyos-x64v4'
    ```

=== "x64v3"

    ```bash
    sudo apt remove linux-cachyos-x64v3 'linux-image-*-cachyos-x64v3' 'linux-headers-*-cachyos-x64v3'
    ```

=== "znver4"

    ```bash
    sudo apt remove linux-cachyos-znver4 'linux-image-*-cachyos-znver4' 'linux-headers-*-cachyos-znver4'
    ```
