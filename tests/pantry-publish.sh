#!/bin/sh
set -eu

umami=$1
test_root=$(mktemp -d)
trap 'rm -rf "$test_root"' EXIT

remote="$test_root/pantry"
layout=repository/x86_64/current
export GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1
mkdir -p "$remote/$layout/packages" "$test_root/bin"
git -C "$remote" init -q -b main
git -C "$remote" config receive.denyCurrentBranch updateInstead

export GIT_AUTHOR_NAME='Umami Tests' GIT_AUTHOR_EMAIL='umami@example.invalid'
export GIT_COMMITTER_NAME="$GIT_AUTHOR_NAME" GIT_COMMITTER_EMAIL="$GIT_AUTHOR_EMAIL"
export GIT_CONFIG_COUNT=1
export GIT_CONFIG_KEY_0="url.file://$remote.insteadOf"
export GIT_CONFIG_VALUE_0=https://github.com/sikosis/umami-pantry.git

printf '%s\n' 'name Umami' 'vendor "Sikosis"' 'summary "Test repository"' \
	'baseurl https://example.invalid/current' 'identifier test-repository' \
	'architecture x86_64' > "$remote/$layout/repo.info"
touch "$remote/$layout/packages/.gitkeep"
git -C "$remote" add .
git -C "$remote" commit -qm 'Create test Pantry'

# Package metadata and repository commands are fixtures. The Git workflow is real.
printf '%s\n' '#!/bin/sh' 'test "$1" = list && test "$2" = -i && cat "$3"' \
	> "$test_root/bin/package"
printf '%s\n' '#!/bin/sh' 'case "$1" in' \
	'  create) printf "%s\n" "$3" > "${2%/*}/repo" ;;' \
	'  list) test "$2" = -f && test -s "$3" ;;' \
	'  *) exit 2 ;;' 'esac' > "$test_root/bin/package_repo"
chmod +x "$test_root/bin/package" "$test_root/bin/package_repo"
export PATH="$test_root/bin:$PATH"

make_package() {
	printf '%s\n' 'name: example' "version: $1" 'architecture: x86_64' "vendor: $2" \
		> "$test_root/example-$1-x86_64.hpkg"
}

make_package 1.0-1 'Haiku Project'
if "$umami" -y publish "$test_root/example-1.0-1-x86_64.hpkg" > "$test_root/log" 2>&1; then
	echo 'Publishing a package with the wrong vendor unexpectedly succeeded' >&2
	exit 1
fi
grep -q "has vendor 'Haiku Project'" "$test_root/log"

if "$umami" publish first.hpkg second.hpkg > "$test_root/log" 2>&1; then
	echo 'Publishing two package arguments unexpectedly succeeded' >&2
	exit 1
fi
grep -Fq 'usage: umami publish [package.hpkg]' "$test_root/log"

make_package 1.0-1 'sikosis'
printf 'n\n' | "$umami" publish "$test_root/example-1.0-1-x86_64.hpkg" > "$test_root/log"
grep -q 'Cancelled' "$test_root/log"
test ! -e "$remote/$layout/packages/example-1.0-1-x86_64.hpkg"

"$umami" -y publish "$test_root/example-1.0-1-x86_64.hpkg"
test -f "$remote/$layout/packages/example-1.0-1-x86_64.hpkg"

published_commit=$(git -C "$remote" rev-parse HEAD)
if "$umami" -y publish "$test_root/example-1.0-1-x86_64.hpkg" > "$test_root/log" 2>&1; then
	echo 'Publishing the same package version unexpectedly succeeded' >&2
	exit 1
fi
grep -Fq 'example 1.0-1 (x86_64) is already in the repository.' "$test_root/log"
grep -Fq 'bump the package version or revision' "$test_root/log"
if grep -Fq '/packages/' "$test_root/log"; then
	echo 'Duplicate package message unexpectedly exposed a package path' >&2
	exit 1
fi
test "$(git -C "$remote" rev-parse HEAD)" = "$published_commit"

make_package 1.0-2 'Sikosis'
if "$umami" -y repo publish "$test_root/example-1.0-2-x86_64.hpkg" > "$test_root/log" 2>&1; then
	echo 'Retired repo publish command unexpectedly succeeded' >&2
	exit 1
fi
grep -Fq "unknown command 'repo'" "$test_root/log"
"$umami" -y pub "$test_root/example-1.0-2-x86_64.hpkg"
test -f "$remote/$layout/packages/example-1.0-2-x86_64.hpkg"
test ! -e "$remote/$layout/packages/example-1.0-1-x86_64.hpkg"
test -s "$remote/$layout/repo"
test -s "$remote/$layout/repo.sha256"
echo 'Pantry publishing tests passed'
