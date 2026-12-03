# Release process

Release tooling creates native Windows, Linux, Intel macOS, and Apple Silicon
macOS compiler packages. It is dry-run-first: building does not publish, and
publishing creates a normal GitHub release by default.

## Builder configuration

Create `.private/.secrets` with SSH commands for the remote builders:

```text
LINUX: ssh linux-builder
MAC: ssh mac-builder
```

Put the matching private key in `.private/.privkey`. Both paths are ignored by
Git. You may keep these files elsewhere and pass `--private-dir`, or set the
`EXBASIC_PRIVATE_DIR` environment variable. Host names and secret values are
not printed by the build helper.

The Windows lane requires GNU Make, GCC/G++, Go, Python, and Git for Windows.
The Linux host requires GNU Make, GCC/G++, Go, and Python 3. The macOS host
must be Apple Silicon with Xcode command-line tools, Go, Python 3, and Rosetta
2.

## Version updates

The repository version is always `X.Y.Z` and is updated explicitly before a
build is committed:

- `make version-patch` increments `Z` for each build, patch, or fix.
- `make version-feature` increments `Y` for a feature and resets `Z` to zero.
- `make version-major MAJOR=X` takes the new major version only from `MAJOR`
  and resets both `Y` and `Z` to zero.

These commands update `version.mk`. Ordinary rebuilds do not change it, so the
same source revision remains reproducible.

## Build and verify

Validate the local tools and private configuration without connecting:

```console
make dist-check
```

Build all platforms:

```console
make dist
```

Use `make dist-windows`, `make dist-linux`, or `make dist-mac` to run one lane.
The equivalent direct-script options are `--target windows`, `--target linux`,
and `--target mac`.
Compiler ZIP files and `SHA256SUMS.txt` are written to `DIST/`.
A successful full `make dist` removes older-version exBASIC release ZIPs from
that directory so its package set and checksum manifest describe the current
release. Single-lane targets do not remove older packages.

## Publish

Update the version with the appropriate Make target, add a matching section to
`CHANGELOG.md`, then inspect the publishing preflight:

```console
python scripts/publish_release.py
```

After committing the release changes, create or update and publish the GitHub
release:

```console
python scripts/publish_release.py --execute
```

Add `--draft-release` only when the release should remain private for review.
`--commit-all` is an explicit convenience for committing every current worktree
change as the release commit.
