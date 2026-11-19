# umami

`umami` is a native Haiku package-repository publisher. It turns trusted `.hpkg` files into the standard repository layout understood by the Repositories preference, HaikuDepot and `pkgman`.

The project is currently at **v0.13**. This release begins the migration away from Umami's parallel Cookbook installer. Existing catalogue commands remain available for compatibility, while the new `repo` commands are the primary workflow.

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
umami repo init <directory> <base-url> <identifier>
umami repo add <directory> <package.hpkg>
umami repo remove <directory> <filename.hpkg>
umami repo build <directory>
umami repo check <directory>
```

Use `-v` to print each external command.

The earlier `list`, `info`, `install`, `remove`, `update`, `refresh` and `recipe` commands are retained temporarily as legacy catalogue commands. New publication work should use the native repository workflow.

## Umami Kitchen

The dashboard under `sites/umami-kitchen` audits Pantry HPKG assets against the published native repository. It reports packages waiting to be imported, the health of the three repository control files, and the URL users should add to Haiku.

See [DESIGN.md](DESIGN.md) for the repository format, migration strategy and verification rules.
