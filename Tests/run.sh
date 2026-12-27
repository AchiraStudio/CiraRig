#!/bin/sh
# Builds and runs the engine-independent solver tests with any C++20 compiler.
set -e
cd "$(dirname "$0")"
out="$(mktemp -d)"
"${CXX:-c++}" -O2 -std=c++20 -Wall -Wextra -Werror -I ../Source/CiraRig/Public CoreTests.cpp -o "$out/tests"
"$out/tests"
