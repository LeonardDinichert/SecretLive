#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
if [[ -z "${OBS_HEADERS:-}" ]]; then
    if [[ ! -e build/obs-studio/libobs/obs-module.h ]]; then
        git clone --filter=blob:none --depth 1 --branch 31.0.2 --sparse https://github.com/obsproject/obs-studio.git build/obs-studio
        git -C build/obs-studio sparse-checkout set libobs
    fi
    OBS_HEADERS="$PWD/build/obs-studio/libobs"
fi
bundle=build/secretlive.plugin
mkdir -p "$bundle/Contents/MacOS" "$bundle/Contents/Resources"
cp scripts/Info.plist "$bundle/Contents/"
clang++ -arch arm64 -arch x86_64 -mmacosx-version-min=13.0 -std=c++17 -O2 \
    -Wall -Wextra -fvisibility=hidden -isystem "$OBS_HEADERS" \
    -bundle -undefined dynamic_lookup -framework ApplicationServices -framework Carbon \
    src/plugin.cpp src/macos.cpp -o "$bundle/Contents/MacOS/secretlive"
codesign --force --sign - "$bundle"
codesign --verify --strict "$bundle"
lipo -archs "$bundle/Contents/MacOS/secretlive"
echo "Built $bundle. Close OBS before copying to your plugins directory."
