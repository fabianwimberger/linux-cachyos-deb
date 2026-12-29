---
icon: lucide/scale
---

# Source and license

The kernel packages are GPL-2.0 binaries, and the complete corresponding source
for each release is public. [SOURCE-OFFER.md](https://github.com/fabianwimberger/linux-cachyos-deb/blob/main/SOURCE-OFFER.md)
is the authoritative statement of which inputs a release was built from and how
to rebuild it.

Each release pins the CachyOS source tarball URL and SHA-256 in `kernel.env`;
`make fetch` verifies the tarball signature against the keys in `keys/` and
checks that hash before anything is built. The repository at the release tag —
`patches/`, `config/`, `docker/`, `scripts/` and `kernel.env` — plus that
tarball is the corresponding source. The AutoFDO profile is an optimisation
input only and is not part of the source; see
[Source offer](https://github.com/fabianwimberger/linux-cachyos-deb/blob/main/SOURCE-OFFER.md)
for the rebuild details.

## License

The project is licensed under [GPL-2.0](https://github.com/fabianwimberger/linux-cachyos-deb/blob/main/LICENSE).
The packages derive from the Linux kernel, so the repository carries the
kernel's license. Not affiliated with CachyOS or Canonical.

## Attribution

The build redistributes upstream CachyOS work under GPL-2.0:

- Kernel source and the `cachy`/`cachy-extras` config fragments — [CachyOS/linux](https://github.com/CachyOS/linux)
- `patches/0001-dkms-clang.patch` — Eric Naim &lt;dnaim@cachyos.org&gt;
