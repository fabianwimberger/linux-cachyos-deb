---
icon: lucide/git-pull-request
---

# Contributing

Contributions are welcome. The repository files are authoritative:
[CONTRIBUTING.md](https://github.com/fabianwimberger/linux-cachyos-deb/blob/main/CONTRIBUTING.md)
covers bugs, features, branches and commit conventions, and
[CODE_OF_CONDUCT.md](https://github.com/fabianwimberger/linux-cachyos-deb/blob/main/CODE_OF_CONDUCT.md)
covers expected behavior and how to report incidents.

In short: fork, branch from `develop`, keep the change focused, and open the
pull request against `develop`. Make sure CI is green before requesting review.

## Local checks

Run from the repository root:

```bash
shellcheck -S warning -s bash scripts/*.sh
make image
make fetch
make config
```

For changes to build scripts, run the relevant build stages or `make
everything` before opening the pull request.

## Documentation site

The site is built with Zensical from `docs/` and configured in `zensical.toml`.
Build it locally with strict warnings as errors:

```bash
uvx --from zensical==0.1.8 zensical build --clean --strict
```

The [Documentation workflow](https://github.com/fabianwimberger/linux-cachyos-deb/blob/main/.github/workflows/docs.yml)
builds the site on pushes and pull requests, and deploys it to GitHub Pages
from `main`.

## License

By contributing, you agree that your contributions will be licensed under the
project's GPL-2.0 license.
