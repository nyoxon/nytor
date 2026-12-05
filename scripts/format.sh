#! /usr/bin/env sh

set -u

if [ "$#" -eq 0 ]; then
    printf 'Usage: %s <directory> [directory...]\n' "$0" >&2
    exit 1
fi

for directory in "$@"; do
    if [ ! -d "$directory" ]; then
        printf 'Warning: directory not found: %s\n' "$directory" >&2
        continue
    fi

    find "$directory" -type f \
        \( -name '*.c' -o -name '*.h' \) \
        -exec clang-format -i -- {} +

    find "$directory" -type f \
        \( -name '*.c' -o -name '*.h' \) \
        -exec sed -i -e '$a\' {} +
done