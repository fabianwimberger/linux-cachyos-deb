# Changelog

All notable changes to this project are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/).
Versions follow the upstream kernel release, with a `-N` suffix when only the packaging changes.

## [v7.4.0-2] - 2026-12-23

CachyOS 7.4.0 revision 2, rebuilt for Ubuntu 26.04 across the x64v4, x64v3 and
znver4 flavors with a new extbinary AutoFDO profile recorded on this build
(3.35B samples, 5,734 functions, cold-symbol list, 7/7 core subsystems).
Disables Ubuntu-only runtime debug and sanitizer checks that upstream turns off
(`UBSAN`, `LATENCYTOP`, `X86_DEBUG_FPU`, `DEBUG_VFS`), adds reverse parity
reporting for Ubuntu-only options, tightens low-sample profiling phases, streams
build progress live in CI logs, and updates benchmarks against Ubuntu
`7.0.0-48-generic`.

## [v7.4.0] - 2026-12-21

CachyOS 7.4.0, rebuilt for Ubuntu 26.04 across the x64v4, x64v3 and znver4
flavors with a new extbinary AutoFDO profile recorded on this kernel (2.7B
samples, 5,972 functions, cold-symbol list, 7/7 core subsystems). Enables Rust
for the Rust-only Android Binder driver (`MODVERSIONS=n` under ThinLTO), skips
empty BTF on pure-Rust modules under pahole 1.31, invalidates
`rust/helpers/helpers.o` when the AutoFDO profile changes, drops the unused
`--load-function-from-symbol` flag from `llvm-profgen`, and refreshes
benchmarks against Ubuntu `7.0.0-48-generic`.

## [v7.3.10] - 2026-12-20

CachyOS 7.3.10, rebuilt for Ubuntu 26.04 across the x64v4, x64v3 and znver4
flavors with the pinned AutoFDO profile. The cachy-extras fragment now keeps
only symbols present in this kernel tree, and the AutoFDO profiling load and
gates cover more core kernel subsystems.

## [v7.3.9] - 2026-12-15

CachyOS 7.3.9, rebuilt for Ubuntu 26.04 across the x64v4, x64v3 and znver4
flavors with the pinned AutoFDO profile. Adds Peter Jung's rotated upstream
signing key.

## [v7.3.8] - 2026-12-06

CachyOS 7.3.8, rebuilt for Ubuntu 26.04 across the x64v4, x64v3 and znver4
flavors with the pinned AutoFDO profile.

## [v7.3.7] - 2026-12-01

CachyOS 7.3.7, rebuilt for Ubuntu 26.04 across the x64v4, x64v3 and znver4
flavors with the pinned AutoFDO profile.

## [v7.3.6] - 2026-11-23

CachyOS 7.3.6, rebuilt for Ubuntu 26.04 across the x64v4, x64v3 and znver4
flavors with the pinned AutoFDO profile.

## [v7.3.5] - 2026-11-17

CachyOS 7.3.5, rebuilt for Ubuntu 26.04 across the x64v4, x64v3 and znver4
flavors with the pinned AutoFDO profile.

## [v7.3.4] - 2026-11-11

CachyOS 7.3.4, rebuilt for Ubuntu 26.04 across the x64v4, x64v3 and znver4
flavors with a new AutoFDO profile recorded on this kernel.

## [v7.3.3] - 2026-11-07

CachyOS 7.3.3, rebuilt for Ubuntu 26.04 across the x64v4, x64v3 and znver4
flavors with the pinned AutoFDO profile. The configuration fragments are
unchanged; upstream dropped the Piece-Of-Cake idle selector and the applesmc
T2 driver (macsmc replaces it), so two generated fragment lines are now inert.

## [v7.3.1] - 2026-10-30

CachyOS 7.3.1, rebuilt for Ubuntu 26.04 across the x64v4, x64v3 and znver4
flavors with the pinned AutoFDO profile.

## [v7.3.0-2] - 2026-10-23

CachyOS 7.3.0 patch set -4, rebuilt for Ubuntu 26.04 across the x64v4, x64v3
and znver4 flavors. The configuration fragments are unchanged.

## [v7.3.0] - 2026-10-21

CachyOS 7.3.0, rebuilt for Ubuntu 26.04 across the x64v4, x64v3 and znver4
flavors with a new AutoFDO profile recorded on this kernel.

## [v7.2.11] - 2026-10-15

CachyOS 7.2.11, rebuilt for Ubuntu 26.04 across the x64v4, x64v3 and znver4 flavors with the pinned AutoFDO profile.

## [v7.2.10] - 2026-10-13

CachyOS 7.2.10, rebuilt for Ubuntu 26.04 across the x64v4, x64v3 and znver4 flavors with the pinned AutoFDO profile.

## [v7.2.9] - 2026-10-03

CachyOS 7.2.9, rebuilt for Ubuntu 26.04 across the x64v4, x64v3 and znver4 flavors with the pinned AutoFDO profile.

## [v7.2.8] - 2026-09-26

CachyOS 7.2.8, rebuilt for Ubuntu 26.04 across the x64v4, x64v3 and znver4 flavors with the pinned AutoFDO profile.

## [v7.2.7-2] - 2026-09-24

Rebuilds CachyOS 7.2.7 with a new AutoFDO profile, recorded on bare-metal Zen 5 under a much broader training load.

### Features

- New AutoFDO profile covering storage across several filesystems and LUKS, networking, WireGuard, containers, databases, a web server, ROCm compute, desktop, audio, video and a browser.
- Release builds apply only the profile pinned by hash in `kernel.env` and report how well it fits the kernel in the build summary.
- `make bench` and `make bench-compare` measure kernel-bound paths and compare two kernels; the README shows bare-metal results against Ubuntu's kernel.
- Profiling runs record detached from the ssh session and reject profiles dominated by one workload or far from the shipped one.

### Fixes

- Incremental builds pick up a changed AutoFDO profile instead of keeping the old one.

## [v7.2.7] - 2026-09-24

CachyOS 7.2.7.

## [v7.2.6] - 2026-09-16

CachyOS 7.2.6.

## [v7.2.5] - 2026-09-14

CachyOS 7.2.5.

## [v7.2.4] - 2026-09-11

CachyOS 7.2.4.

## [v7.2.3-1] - 2026-09-05

CachyOS 7.2.3.

### Fixes

- Apply the AutoFDO profile only when it is meant to be used.
- Reset `PKGREL` to 1 when the kernel version changes.

## [v7.2.2-5] - 2026-08-30

Packaging refresh of CachyOS 7.2.2.

### Features

- Add hardware benchmarking and harden the profiling pipeline.

## [v7.2.2] - 2026-08-28

CachyOS 7.2.2.

## [v7.2.0-1] - 2026-08-28

First release: CachyOS 7.2.0 packaged for Ubuntu.
