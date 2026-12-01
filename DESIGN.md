# Umami Native Repository Publisher: Design Document

Nov 19, 2026 · @Sikosis

## Overview

Umami is a C++17 command-line publisher for native Haiku package repositories. It validates `.hpkg` files, organises them into Haiku's standard repository layout, generates the binary HPKR index with Haiku's `package_repo` tool, and verifies the result before it is uploaded to static hosting.

Users add the published base URL once in the **Repositories** preference. HaikuDepot and `pkgman` then provide discovery, installation, dependency resolution, updates and removal. Umami does not duplicate those package-management responsibilities.

The earlier release-catalogue installer is disabled. Its source remains in the checkout and is excluded from the build.

## Goals

- Publish a standards-compliant native Haiku repository from existing `.hpkg` files.
- Treat package metadata embedded in each HPKG as the package catalogue.
- Reject wrong architectures and non-canonical package filenames before publication.
- Generate and verify `repo`, `repo.info` and `repo.sha256` using Haiku's tools.
- Keep source code optional: a trusted prebuilt HPKG is sufficient.
- Make the result hostable by any HTTPS static file service.
- Give the Umami Kitchen dashboard a repository-centric audit view.

## Non-goals

- Replacing HaikuDepot, `pkgman`, packagefs or the Repositories preference.
- Reimplementing the HPKR binary format.
- Building repository indexes on macOS. Publishing commands run on Haiku.
- Providing Haiku Depot Server's screenshots, ratings and localisation service.

## Published layout

The URL entered in Repositories points directly at an architecture-specific `current` directory:

```text
https://packages.example.com/umami/r1beta6/x86_64/current/
├── repo.info
├── repo
├── repo.sha256
└── packages/
    ├── fatcat-0.17-1-x86_64.hpkg
    ├── getback-1.0.0-1-x86_64.hpkg
    └── hum-0.4-1-x86_64.hpkg
```

Haiku downloads `repo.info` when the repository is added, checks `repo.sha256` during refresh, downloads `repo` when the index changes, and obtains packages from `packages/<canonical-filename>`.

Each architecture has its own base URL and repository identifier. Architecture-independent packages marked `any` may be included in an architecture-specific repository.

## Repository information

`repo.info` is plain text and is also embedded into the generated HPKR index:

```text
name Umami
vendor "Sikosis"
summary "Applications published through Umami"
priority 1
baseurl https://packages.example.com/umami/r1beta6/x86_64/current
identifier tag:sikosis.com,2026:repositories/umami/r1beta6/x86_64
architecture x86_64
```

The identifier is permanent and must be shared by mirrors of the same repository. The base URL must use HTTPS. Umami reads the existing Pantry metadata during publication.

## CLI

### Get the Pantry URL

`umami url` prints the x86_64 Pantry URL for adding in Haiku's Repositories
preferences. The native package manager owns the configuration and cache.

### Publish to Umami Pantry

`umami publish [package.hpkg]` (alias `umami pub`) uses Hum's file picker or a terminal prompt when no path is supplied. It clones Pantry's current `main` into a temporary checkout, validates and adds the HPKG, replaces an existing package with the same embedded name when its filename differs, and rebuilds and verifies the index. The final prompt identifies the addition or replacement before Git commits and pushes the repository directory. A regular Git push rejects concurrent changes to the remote branch, and the temporary checkout is discarded when the command finishes.

## Repository operations inside publish

Umami uses `package list -i` to read the package name, version, architecture and vendor. It requires the canonical filename `<name>-<version>-<architecture>.hpkg`, accepts the repository architecture or `any`, checks that the vendor matches `repo.info`, refuses to overwrite an existing package, and copies through a temporary file.

Umami re-inspects every package and then runs:

```text
package_repo create <directory>/repo.info <package files...>
sha256sum <directory>/repo
package_repo list -f <directory>/repo
```

The checksum is written atomically to `repo.sha256`. The source HPKG files are never modified.

When replacing a package, Umami removes the previous file from the temporary checkout before rebuilding. It checks `repo.info`, all package metadata and filenames, the repository architecture, the binary index, and its checksum before offering to push.

## Publication workflow

1. Build or obtain a trusted HPKG.
2. Run `umami publish` on Haiku and confirm the push after validation.
3. Use `umami url` to get the address for Repositories.
4. Refresh HaikuDepot and install normally.

Static hosting is deliberately separate from index generation. GitHub Pages, object storage or a conventional web server can serve the result provided the canonical paths are retained and package files are not transformed.

## Umami Kitchen

The dashboard is an operational view, not a package manager. It compares Pantry release assets with the published repository tree and reports:

- HPKG assets waiting to be imported;
- packages already present under `packages/`;
- whether `repo.info`, `repo` and `repo.sha256` are online;
- the repository URL to add on Haiku;
- the exact Haiku commands required for the next publication.

The binary repository index remains generated on Haiku. The browser never attempts to manufacture HPKR data.

## Legacy catalogue migration

The v1 Cookbook catalogue, recipes and local installed-state tracking were available through v0.18. As of v0.19, their source is retained but the executable uses the native repository workflow.

Migration is package-led:

- a Pantry HPKG moves into the repository's `packages/` directory;
- its embedded `.PackageInfo` replaces the Cookbook recipe as the source of package metadata;
- native repository refresh replaces provider release discovery;
- Haiku's installed package database replaces Umami's installed-state file.

Recipes may later be retained only as build instructions for projects that do not already produce an HPKG.

## Safety and trust

- Only HTTPS repository URLs are generated.
- External tools are launched with argument arrays, never through a shell.
- Package and repository filenames are not expanded by a shell.
- Existing package files and `repo.info` are not overwritten implicitly.
- The published checksum protects repository-index transfer integrity.
- Package trust still depends on the repository operator. Repository signing is outside the current Haiku repository format used here.

## Next stages

1. Verify v0.13 on Haiku with GetBack and a second package.
2. Publish the first `x86_64/current` tree from the Pantry.
3. Add the URL through Repositories and confirm HaikuDepot install, update and removal.
4. Verify publishing and index validation on Haiku.
5. Add additional architecture trees only when packages exist for them.
6. Remove the archived Cookbook source after the transition.
