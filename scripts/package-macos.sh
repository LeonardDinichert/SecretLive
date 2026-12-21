#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
bundle="$PWD/build/secretlive.plugin"
codesign --verify --strict --all-architectures "$bundle"
architectures=$(lipo -archs "$bundle/Contents/MacOS/secretlive")
[[ "$architectures" == *arm64* && "$architectures" == *x86_64* ]]
mkdir -p build/packages
ditto -c -k --keepParent --norsrc --noextattr "$bundle" build/packages/SecretLive-macOS.zip
work=$(mktemp -d "${TMPDIR:-/tmp}/secretlive.XXXXXXXX")
trap 'rm -rf "$work"' EXIT
ditto -x -k build/packages/SecretLive-macOS.zip "$work"
codesign --verify --strict --all-architectures "$work/secretlive.plugin"
cmp "$bundle/Contents/MacOS/secretlive" "$work/secretlive.plugin/Contents/MacOS/secretlive"
shasum -a 256 build/packages/SecretLive-macOS.zip
