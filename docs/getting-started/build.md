---
icon: lucide/hammer
---

# Build from source

Building runs in an `ubuntu:26.04` container. The host needs Docker, `make`, `curl`, `gpg`, `gpgv`, `patch` and at least 60 GB free disk per flavor.

## Steps

```bash
git clone https://github.com/fabianwimberger/linux-cachyos-deb.git
cd linux-cachyos-deb
make image       # build container (ubuntu:26.04, clang from the archive)
make preflight   # host tools, builder image, keys and disk (1)!
make fetch       # download + GPG-verify the CachyOS source tarball
make config      # generate .config (x64v4 by default)
make build       # compile the kernel
make package     # .debs + CPU guard + metapackage
```

1.  On Btrfs it also requires `work/` to be nodatacow, or sets the attribute itself.

Or, after `make image`, in one command:

=== "One flavor"

    ```bash
    make all FLAVOR=x64v3
    ```

=== "All flavors and the repo"

    ```bash
    make everything
    ```

Outputs go to `out/<flavor>/`; the compiler log is `work/<flavor>/build.log`.

## Targets

| Target | What it does |
|---|---|
| `make image` | Builds `linux-cachyos-deb:<UBUNTU_SERIES>` from `docker/` |
| `make fetch` | Downloads the pinned tarball and signature, verifies both, applies `patches/` |
| `make config` | Generates `work/<flavor>/.config` from the Ubuntu base config plus `config/fragments/` |
| `make build` | Builds the kernel and `.debs` with ThinLTO and, when present, the AutoFDO profile |
| `make package` | Adds the CPU guard and Secure Boot hook, builds the metapackage |
| `make repo` | Builds the flat apt repository index in `repo/` |
| `make sign` | Signs `repo/` with the configured GPG key |
| `make everything` | Fetches and builds every flavor, then builds and signs the repo |
| `make profile-release` | Records, gates and uploads a new AutoFDO profile; see [AutoFDO profiling](../guide/profiling.md) |
| `make bench` / `make bench-compare` | Runs or compares benchmarks; see [Benchmarks](../guide/benchmarks.md) |

Overrides such as `make config FLAVOR=x64v3` and `make build JOBS=8` change
the flavor or parallelism. Defaults come from `kernel.env`; see
[Configuration](configuration.md).

## Updating for a new upstream release

Following a new upstream release is a `kernel.env` edit and one build per
flavor:

```bash
make bump TAG=cachyos-<version>-<n>   # pins the hash, resets PKGREL, updates SOURCE-OFFER.md, runs check-release.sh
make fetch                  # verifies hash and signature
bash scripts/gen-cachy-extras.sh   # refresh the upstream driver list
git diff config/            # review it, and config/parity-review.txt
make clean
make everything
```

A release is an annotated tag on `main` — `vX.Y.Z`, or `vX.Y.Z-N` when `PKGREL`
is above 1. Its subject becomes the release title and its body the notes. The
release workflow checks the tag, source offer and source links against
`kernel.env` and adds the matching source links to the notes.
