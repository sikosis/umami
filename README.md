# umami

`umami` is a native Haiku package-repository publisher. It turns trusted `.hpkg` files into the standard repository layout understood by the Repositories preference, HaikuDepot and `pkgman`.

The project is currently at **v0.17**. Use `publish` for Pantry and `repo` for repository management. Earlier catalogue commands remain available for compatibility.

## Why the pivot?

Haiku already provides package discovery, installation, dependency resolution, updates and removal. A repository publisher is the missing piece: once Umami produces `repo.info`, the binary `repo` index, `repo.sha256` and the `packages/` directory, users add one URL and use HaikuDepot normally.

An application does not need public source code or its own GitHub repository. A valid HPKG is enough.

## Build and test

Build and test on Haiku with a C++17 compiler:

```sh
make
make test
```

The executable is written to `build/umami`. Repository generation must not be run on macOS; it depends on Haiku's `package`, `package_repo`, `getarch` and `sha256sum` tools.

## Install on Haiku

From the source directory, run:

```sh
make install
umami --version
```

This builds Umami and installs it in `~/config/non-packaged/bin`, which Haiku searches on its default `PATH`. You can then run `umami` from any directory. Use `PREFIX` or `BINDIR` to override the location, or `DESTDIR` to stage an installation.

## Add Umami Pantry to Haiku

On x86_64 Haiku, run `umami repo enable` once to register Pantry in Repositories.
Open HaikuDepot to browse and install apps. Running the command again refreshes
Pantry. If HaikuDepot is already open, use its **Refresh repositories** command
to reload the package list.

## Publish a package to Umami Pantry

On Haiku, run `umami publish` to pick an HPKG with [Hum](https://github.com/sikosis/hum). If Hum is unavailable, Umami prompts for the path. You can also pass the path directly:

```sh
umami publish ~/Downloads/myapp-1.0-1-x86_64.hpkg
```

Umami fetches the current Pantry into a temporary checkout, validates the package, builds and checks the repository, then asks before committing and pushing to GitHub. A package with the same embedded name and a different version replaces the previous revision after confirmation. An existing filename is rejected. Use `-y` to approve the final prompt when scripting.

Publishing uses your normal Git identity and GitHub credentials with write access to `sikosis/umami-pantry`. Pantry accepts x86_64 and `any` packages. The embedded vendor must match Pantry's `Sikosis` vendor and the filename must match the embedded name, version and architecture. If Git rejects the push because Pantry changed while you were working, rerun the command to use the updated repository.

## Create a repository

Choose the directory which will become the hosted `current/` directory:

```sh
./build/umami repo init \
    ~/umami-repository/x86_64/current \
    https://packages.example.com/umami/r1beta6/x86_64/current \
    tag:sikosis.com,2026:repositories/umami/r1beta6/x86_64
```

This creates:

```text
current/
├── repo.info
└── packages/
```

Review `repo.info`, then add packages:

```sh
./build/umami repo add ~/umami-repository/x86_64/current getback-1.0.0-1-x86_64.hpkg
./build/umami repo add ~/umami-repository/x86_64/current fatcat-0.17-1-x86_64.hpkg
```

Umami reads the embedded HPKG metadata, checks the architecture and requires canonical package filenames. Existing packages are never silently replaced.

Generate and verify the repository:

```sh
./build/umami repo build ~/umami-repository/x86_64/current
./build/umami repo check ~/umami-repository/x86_64/current
```

The complete result is:

```text
current/
├── repo.info
├── repo
├── repo.sha256
└── packages/
    ├── fatcat-0.17-1-x86_64.hpkg
    └── getback-1.0.0-1-x86_64.hpkg
```

Upload that directory without changing the layout. On Haiku, add its base URL in **Repositories**, or use:

```sh
pkgman add-repo https://packages.example.com/umami/r1beta6/x86_64/current
```

HaikuDepot will then use the native repository.

## Commands

```text
umami publish [package.hpkg]
umami repo enable
umami repo init <directory> <base-url> <identifier>
umami repo add <directory> <package.hpkg>
umami repo remove <directory> <filename.hpkg>
umami repo build <directory>
umami repo check <directory>
```

Use `-v` to print each external command.

`umami repo publish` is also accepted for compatibility.

The earlier `list`, `info`, `install`, `remove`, `update`, `refresh` and `recipe` commands are retained temporarily as legacy catalogue commands. New publication work should use the native repository workflow.

## Umami Kitchen

The dashboard under `sites/umami-kitchen` audits Pantry HPKG assets against the published native repository. It reports packages waiting to be imported, the health of the three repository control files, and the URL users should add to Haiku.

See [DESIGN.md](DESIGN.md) for the repository format, migration strategy and verification rules.
