#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
pkg-config --exists libobs gio-2.0 atspi-2
mkdir -p build/secretlive/bin/64bit build/secretlive/data
"${CXX:-c++}" -std=c++17 -Wall -Wextra -O2 -fPIC -fvisibility=hidden \
    -shared -pthread -Wl,-z,defs $(pkg-config --cflags libobs gio-2.0 atspi-2) \
    src/plugin.cpp src/linux.cpp -o build/secretlive/bin/64bit/secretlive.so \
    $(pkg-config --libs libobs gio-2.0)
echo "Built build/secretlive. Close OBS before copying to your plugins directory."
