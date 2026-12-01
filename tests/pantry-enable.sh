#!/bin/sh
set -eu

umami=$1
test_root=$(mktemp -d)
trap 'rm -rf "$test_root"' EXIT
export UMAMI_TEST_PKG_LOG="$test_root/log"
export UMAMI_TEST_PANTRY_URL=https://raw.githubusercontent.com/sikosis/umami-pantry/main/repository/x86_64/current
export PATH="$test_root:$PATH"

printf '%s\n' '#!/bin/sh' 'printf "%s\n" "${UMAMI_TEST_ARCH:-x86_64}"' > "$test_root/getarch"
printf '%s\n' '#!/bin/sh' 'printf "%s\n" "$*" >> "$UMAMI_TEST_PKG_LOG"' \
	'if [ "$1" = list-repos ]; then' \
	'	case ${UMAMI_TEST_MODE:-new} in' \
	'		existing) printf " [User] Umami\n\t\tbase-url:  %s/\n" "$UMAMI_TEST_PANTRY_URL" ;;' \
	'		conflict) printf "        Umami\n\t\tbase-url:  https://example.invalid/\n" ;;' \
	'	esac' \
	'fi' > "$test_root/pkgman"
chmod +x "$test_root/getarch" "$test_root/pkgman"

"$umami" repo enable
grep -Fx "add-repo $UMAMI_TEST_PANTRY_URL" "$UMAMI_TEST_PKG_LOG"

: > "$UMAMI_TEST_PKG_LOG"
UMAMI_TEST_MODE=existing "$umami" repo enable
test "$(cat "$UMAMI_TEST_PKG_LOG")" = "$(printf 'list-repos\nrefresh -- Umami')"

: > "$UMAMI_TEST_PKG_LOG"
if UMAMI_TEST_MODE=conflict "$umami" repo enable; then
	echo 'Enabling Pantry over a different repository unexpectedly succeeded' >&2
	exit 1
fi
test "$(cat "$UMAMI_TEST_PKG_LOG")" = list-repos

: > "$UMAMI_TEST_PKG_LOG"
if UMAMI_TEST_ARCH=x86_gcc2 "$umami" repo enable; then
	echo 'Enabling Pantry on an unsupported architecture unexpectedly succeeded' >&2
	exit 1
fi
test ! -s "$UMAMI_TEST_PKG_LOG"
