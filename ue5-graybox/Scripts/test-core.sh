#!/usr/bin/env bash
set -euo pipefail
project_dir="$(cd "$(dirname "$0")/.." && pwd)"
build_dir="$(mktemp -d)"
trap 'rm -rf "$build_dir"' EXIT
compiler="${CXX:-c++}"
flags=(-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2)
if [[ "${FEATHER_SANITIZE:-0}" == 1 ]]; then
  flags+=(-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer)
fi
"$compiler" --version | head -n 1
"$compiler" "${flags[@]}" -I"$project_dir/Source/Feather/Sim" "$project_dir"/Source/Feather/Sim/*.cpp "$project_dir"/Tests/*.cpp -o "$build_dir/core-tests"
"$build_dir/core-tests" "$project_dir/Content/Rules/Graybox.ini"
