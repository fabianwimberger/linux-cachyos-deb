---
icon: lucide/sliders-horizontal
---

# Configuration

`kernel.env` is the one file to edit for a build.

| Variable | Default | Description |
|---|---|---|
| `CACHY_TAG` / `CACHY_SHA256` | latest upstream release | upstream release to build; hash pinned |
| `FLAVORS` | `x64v4 x64v3 znver4` | flavors built by `make everything` |
| `PKGREL` | `2` | Debian revision; bump when only the config changes, resets to 1 with a new kernel version |
| `LLVM_VERSION` | `distro` | `distro` = Ubuntu's clang, a number = apt.llvm.org release |
| `UBUNTU_SERIES` | `26.04` | Ubuntu the container/packages target |
| `UBUNTU_BASE_CONFIG` | `config/base/ubuntu-26.04-amd64.config` | Ubuntu config the build starts from |
| `MAINTAINER` | `linux-cachyos-deb <noreply@users.noreply.github.com>` | package Maintainer field |
| `AUTOFDO_PROFILE` | `profiles/vmlinux.afdo` | profile applied when present; absent = instrumented build |
| `AUTOFDO_PROFILE_SHA256` | pinned | profile release builds apply; `AUTOFDO_PROFILE_SHA256_<flavor>` overrides per flavor |
| `AUTOFDO_PROFILES_REPO` | this project's profiles repo | GitHub repo the profile is uploaded to and CI fetches from |
| `REPO_SIGN_KEY` | repo key fingerprint | gpg key `make sign` uses |

## AutoFDO

Release builds apply the pinned AutoFDO profile from the private profiles repo
named in `AUTOFDO_PROFILES_REPO`, using the `AUTOFDO_DEPLOY_KEY` secret, and
report in the job summary how much of it still matches the kernel. Without
that secret (for example on a fork) the build simply skips the profile.

To refresh the profile, set up an AMD Zen 3+ machine as described in
[AutoFDO profiling](../guide/profiling.md), install the flavor's kernel from
`work/<flavor>` on it, and run:

```bash
make profile-release HOST=<ssh-host> SECS=3600
```

That runs a mixed kernel-heavy load on the host, records it, and stops if core
load phases are missing, the profile is too thin or narrow in subsystem
coverage, or the hot functions drifted from the shipped profile. The run then
prints each phase's share of the samples, uploads the profile, and prints the
`AUTOFDO_PROFILE_SHA256` to pin.
