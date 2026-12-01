# Umami Native Repository Publisher: Design Document

Nov 19, 2026 · @Sikosis

## Overview

Umami is a C++17 command-line publisher for native Haiku package repositories. It validates `.hpkg` files, organises them into Haiku's standard repository layout, generates the binary HPKR index with Haiku's `package_repo` tool, and verifies the result before it is uploaded to static hosting.

Users add the published base URL once in the **Repositories** preference. HaikuDepot and `pkgman` then provide discovery, installation, dependency resolution, updates and removal. Umami does not duplicate those package-management responsibilities.

The earlier release-catalogue installer remains available temporarily for compatibility, but it is now a legacy path.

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

The identifier is permanent and must be shared by mirrors of the same repository. The base URL must use HTTPS. Umami generates a reviewable starting file and does not overwrite an existing one.

## CLI

### Enable Umami Pantry

`umami repo enable` registers the x86_64 Pantry URL using Haiku's `pkgman add-repo`.
If the URL is already registered, it refreshes only the Umami repository. The
native package manager owns the repository configuration and cache.

### Publish to Umami Pantry

`umami publish [package.hpkg]` uses Hum's file picker or a terminal prompt when no path is supplied. It clones Pantry's current `main` into a temporary checkout, validates and adds the HPKG, replaces an existing package with the same embedded name when its filename differs, and runs the normal build and check. The final prompt identifies the addition or replacement before Git commits and pushes the repository directory. A regular Git push rejects concurrent changes to the remote branch, and the temporary checkout is discarded when the command finishes. The original `umami repo publish` spelling is an alias.

### Initialise

```sh
umami repo init <directory> <base-url> <identifier>
```

Umami asks `getarch` for the target architecture, creates `packages/`, and writes `repo.info`. The operator may edit the name, vendor, summary and priority before publication.

### Add a package

```sh
umami repo add <directory> <package.hpkg>
```

Umami uses `package list -i` to read the package name, version, architecture and vendor. It requires the canonical filename `<name>-<version>-<architecture>.hpkg`, accepts the repository architecture or `any`, checks that the vendor matches `repo.info`, refuses to overwrite an existing package, and copies through a temporary file.

### Build the index

```sh
umami repo build <directory>
```

Umami re-inspects every package and then runs:

```text
package_repo create <directory>/repo.info <package files...>
sha256sum <directory>/repo
package_repo list -f <directory>/repo
```

The checksum is written atomically to `repo.sha256`. The source HPKG files are never modified.

Remove a package by its exact filename with `umami repo remove <directory> <filename.hpkg>`, then rebuild. Removal asks for confirmation unless `-y` is supplied.

### Check before upload

```sh
umami repo check <directory>
```

The check verifies `repo.info`, all package metadata and filenames, the repository architecture, the binary index, and its checksum. Upload should occur only after this command succeeds on Haiku.

## Publication workflow

1. Build or obtain a trusted HPKG.
2. Run `umami repo add` on Haiku.
3. Run `umami repo build`.
4. Run `umami repo check`.
5. Upload the complete `current/` directory without changing its relative paths.
6. Add its HTTPS URL in Repositories or with `pkgman add-repo`.
7. Refresh HaikuDepot and install normally.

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

The v1 Cookbook catalogue, recipes and local installed-state tracking remain readable in v0.13 so existing users are not stranded. They are deprecated as an installation path.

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
4. Automate upload after a successful `repo check`.
5. Add additional architecture trees only when packages exist for them.
6. Retire the legacy catalogue installer after a documented transition period.
