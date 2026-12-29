---
icon: lucide/shield
---

# Security Policy

The repository's [SECURITY.md](https://github.com/fabianwimberger/linux-cachyos-deb/blob/main/SECURITY.md)
is the authoritative policy. Only the latest release on `main` is actively
supported with security updates.

Report a vulnerability privately as described there, not in a public issue.
The policy lists the contact address, response timeline and credit process.

## Package trust

The apt repository is signed with the project's repository key; compare the
fingerprint shown in [Installation](../getting-started/install.md) before
trusting it. Upstream source tarballs are GPG-verified against keys in `keys/`
and checked against the SHA-256 pinned in `kernel.env`, including during
release builds.
