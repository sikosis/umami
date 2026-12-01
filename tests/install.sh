#!/bin/sh
set -eu

test_root=$(mktemp -d)
trap 'rm -rf "$test_root"' EXIT
fixture="$test_root/fixture"
printf '%s\n' '#!/bin/sh' 'printf "umami fixture\n"' > "$fixture"

test_home="$test_root/user home"
make -o "$fixture" TARGET="$fixture" HOME="$test_home" install
installed="$test_home/config/non-packaged/bin/umami"
test -x "$installed"
cmp "$fixture" "$installed"
test "$("$installed")" = "umami fixture"

make -o "$fixture" TARGET="$fixture" PREFIX=/custom DESTDIR="$test_root/stage" install
cmp "$fixture" "$test_root/stage/custom/bin/umami"

if make -o "$fixture" TARGET="$fixture" BINDIR="$fixture" install; then
	echo 'Installation into a regular file unexpectedly succeeded' >&2
	exit 1
fi
