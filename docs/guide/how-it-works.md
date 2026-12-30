---
icon: lucide/network
---

# How it works

The build takes the CachyOS source, applies the CachyOS settings on top of Ubuntu's own kernel config, and publishes `.deb` packages as an `apt` repository.

## From source to apt

```mermaid
flowchart TB
  S([CachyOS tarball]):::ext --> V[Verify and patch<br/>GPG, SHA-256]
  V --> C[Configure<br/>Ubuntu base + fragments]
  C --> B[Build<br/>clang, ThinLTO]
  A[(AutoFDO profile)]:::store --> B
  B --> P[Package<br/>guard, metapackage]
  P --> R[(Signed apt repo<br/>GitHub Releases)]:::store
  R --> U([apt on Ubuntu]):::out
  classDef ext stroke:#868d86,stroke-dasharray:4 3
  classDef store fill:#45a06226,stroke:#45a062
  classDef out fill:#45a06266,stroke:#45a062
```

**Verify and patch.** `make fetch` downloads the pinned tarball, checks its signature and SHA-256, and applies `patches/`.

**Configure.** `make config` starts from Ubuntu's generic config, applies `config/fragments/` and checks the result with `verify-config.sh`.

**Build.** clang builds the kernel with ThinLTO. Release builds add the pinned [AutoFDO profile](profiling.md).

**Package.** The image gets the CPU guard and a Secure Boot signing hook, and a `linux-cachyos-<flavor>` metapackage is built.

**Publish.** A `v*` tag runs the same steps in CI for every flavor, signs the repository and attaches it to a GitHub release, which is what `apt` reads.

All build steps run in an `ubuntu:26.04` container, once per flavor (`x64v3`, `x64v4`, `znver4`).

## Why Ubuntu's config

CachyOS ships its own patch set, ThinLTO, `-O3`, AutoFDO, full preemption and x86-64-v3, v4 and znver4 builds. Starting from Ubuntu's config keeps what Ubuntu expects: AppArmor, snapd, BTF, initramfs-tools and the standard module set. A plain repackage of the Arch build would not, because CachyOS's `CONFIG_LSM` has no AppArmor.
