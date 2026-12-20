#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build/test
flags=(-std=c++17 -Wall -Wextra -pthread -g)
if [[ "${SANITIZE:-1}" == 1 ]]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
"${CXX:-c++}" "${flags[@]}" tests/core.cpp -o build/test/core
build/test/core
if [[ -n "${OBS_HEADERS:-}" ]]; then
    flags+=(-isystem "$OBS_HEADERS")
elif [[ -f build/obs-studio/libobs/obs-module.h ]]; then
    flags+=(-isystem build/obs-studio/libobs)
else
    flags+=($(pkg-config --cflags libobs))
fi
"${CXX:-c++}" "${flags[@]}" tests/host.cpp -o build/test/host
python3 tests/recordings.py build/test/host build/test
if [[ "$(uname)" == Darwin && -f build/secretlive.plugin/Contents/MacOS/secretlive ]]; then
    clang++ -std=c++17 -DLOAD_BUNDLE -isystem "${OBS_HEADERS:-build/obs-studio/libobs}" \
        -framework ApplicationServices -Wl,-export_dynamic tests/host.cpp -o build/test/loader
    build/test/loader build/secretlive.plugin/Contents/MacOS/secretlive
fi
