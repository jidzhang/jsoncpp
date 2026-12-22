#!/bin/sh
set -eu

# POSIX [ ... ] and no xargs -r (GNU-only): works under sh (dash), bash, and BSD.
if [ "$#" -eq 0 ]; then
  set -- -i
elif [ "$#" -eq 1 ] && [ "$1" = "--check" ]; then
  set -- --dry-run --Werror
else
  echo "usage: $0 [--check]" >&2
  exit 2
fi

find src include \( -name '*.cpp' -o -name '*.h' \) -print0 |
  xargs -0 clang-format "$@"
