<img src="assets/umami-icon-v3.png" alt="Umami icon: an orange parcel with a noodle bowl on its teal label" width="144" height="144">

# umami

`umami` is a native Haiku package-repository publisher. It turns trusted `.hpkg` files into the standard repository layout understood by the Repositories preference, HaikuDepot and `pkgman`.

The project is currently at **v0.21**. Use `url` to get the Pantry address and `publish` to add or update a package.

## Why the pivot?

Haiku already provides package discovery, installation, dependency resolution, updates and removal. A repository publisher is the missing piece: once Umami produces `repo.info`, the binary `repo` index, `repo.sha256` and the `packages/` directory, users add one URL and use HaikuDepot normally.

An application does not need public source code or its own GitHub repository. A valid HPKG is enough.

## Build and test

Build and test on Haiku with a C++17 compiler:

```sh
make
make test
```

The executable is written to `build/umami`. Repository generation runs on Haiku and uses `package`, `package_repo` and `sha256sum`.

## Install on Haiku

From the source directory, run:

```sh
make install
umami --version
```

This builds Umami and installs it in `~/config/non-packaged/bin`, which Haiku searches on its default `PATH`. You can then run `umami` from any directory. Use `PREFIX` or `BINDIR` to override the location, or `DESTDIR` to stage an installation.

## Add Umami Pantry to Haiku

On x86_64 Haiku, run `umami url` and paste the address into **Repositories**.
Then open HaikuDepot to browse and install apps. After a new package is
published, choose **Refresh repositories** to reload the package list.

## Publish a package to Umami Pantry

On Haiku, run `umami publish` or `umami pub` to pick an HPKG with [Hum](https://github.com/sikosis/hum). If Hum is unavailable, Umami prompts for the path. You can also pass the path directly:

```sh
umami publish ~/Downloads/myapp-1.0-1-x86_64.hpkg
```

Umami fetches the current Pantry into a temporary checkout, validates the package, builds and checks the repository, then asks before committing and pushing to GitHub. A package with the same embedded name and a different version replaces the previous revision after confirmation. If that package version and architecture are already present, Umami reports it and leaves Pantry unchanged. Bump the package version or revision to publish a new build. Use `-y` to approve the final prompt when scripting.

Publishing uses your normal Git identity and GitHub credentials with write access to `sikosis/umami-pantry`. Pantry accepts x86_64 and `any` packages. The embedded vendor must match Pantry's `Sikosis` vendor and the filename must match the embedded name, version and architecture. If Git rejects the push because Pantry changed while you were working, rerun the command to use the updated repository.

## Commands

```text
umami publish [package.hpkg]
umami pub [package.hpkg]
umami url
```

Use `-v` to print each external command.

The legacy Cookbook commands are disabled. Their source remains in the checkout. Use HaikuDepot or `pkgman` to browse and manage installed apps.

## Umami Kitchen

The dashboard under `sites/umami-kitchen` audits Pantry HPKG assets against the published native repository. It reports packages waiting to be imported, the health of the three repository control files, and the URL users should add to Haiku.

See [DESIGN.md](DESIGN.md) for the repository format, migration strategy and verification rules.
