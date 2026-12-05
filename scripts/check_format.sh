#!/usr/bin/env sh

set -u

if [ "$#" -eq 0 ]; then
    printf 'Usage: %s <directory> [directory...]\n' "$0" >&2
    exit 1
fi

status=0

for directory in "$@"; do
    if [ ! -d "$directory" ]; then
        printf 'Warning: directory not found: %s\n' "$directory" >&2
        status=1
        continue
    fi

    if ! find "$directory" -type f \
        \( -name '*.c' -o -name '*.h' \) \
        -exec clang-format --dry-run --Werror -- {} +; then
        status=1
    fi
done

exit "$status"