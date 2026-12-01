#!/bin/sh
set -eu

umami=$1
expected_url=https://raw.githubusercontent.com/sikosis/umami-pantry/main/repository/x86_64/current
test "$(PATH=/nonexistent "$umami" url)" = "$expected_url"

help=$("$umami" --help)
printf '%s\n' "$help" | grep -Fq 'alias: pub'
printf '%s\n' "$help" | grep -Fq 'Print the Umami Pantry repository URL'
if printf '%s\n' "$help" | grep -Eq '^  (repo|list)([[:space:]]|$)'; then
	echo 'Help unexpectedly lists a retired command' >&2
	exit 1
fi

if output=$("$umami" url extra 2>&1); then
	echo 'URL command unexpectedly accepted an argument' >&2
	exit 1
fi
printf '%s\n' "$output" | grep -Fq 'usage: umami url'

for retired in repo list; do
	if output=$("$umami" "$retired" 2>&1); then
		echo "Retired command $retired unexpectedly succeeded" >&2
		exit 1
	fi
	printf '%s\n' "$output" | grep -Fq "unknown command '$retired'"
done
