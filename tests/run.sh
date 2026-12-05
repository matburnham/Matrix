#!/bin/sh
# Run the PC tests: sh tests/run.sh
set -e
cd "$(dirname "$0")"
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
for t in test_*.cpp; do
  g++ -std=c++17 -Wall -Wextra "$t" -o "$out/test"
  "$out/test"
done
