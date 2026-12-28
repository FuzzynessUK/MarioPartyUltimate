#!/usr/bin/env bash
# Puts Mario Party Ultimate's changes (patches/*.patch) into the projects it builds on (the submodules). Once, after
#   git -c core.longpaths=true submodule update --init --recursive
set -euo pipefail
cd "$(dirname "$0")"; root="$PWD"
while read -r dir name; do
    if git -C "$dir" apply --reverse --check "$root/patches/$name.patch" 2>/dev/null; then echo "$name: there already"; continue; fi
    git -C "$dir" apply --whitespace=nowarn "$root/patches/$name.patch"; echo "$name: done"
done < patches/list.txt
