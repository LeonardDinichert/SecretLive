#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
bundle="$PWD/build/secretlive.plugin"
codesign --verify --strict --all-architectures "$bundle"
architectures=$(lipo -archs "$bundle/Contents/MacOS/secretlive")
[[ "$architectures" == *arm64* && "$architectures" == *x86_64* ]]
mkdir -p build/packages
work=$(mktemp -d "${TMPDIR:-/tmp}/secretlive.XXXXXXXX")
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/SecretLive"
ditto --noextattr --norsrc "$bundle" "$work/SecretLive/secretlive.plugin"
cp LICENSE "$work/SecretLive/LICENSE"
cp docs/MAC-INSTALL.txt "$work/SecretLive/INSTALL.txt"
cp tests/fixture.html "$work/SecretLive/fixture.html"
ditto -c -k --keepParent --norsrc --noextattr "$work/SecretLive" build/packages/SecretLive-macOS.zip
ditto -x -k build/packages/SecretLive-macOS.zip "$work/verify"
codesign --verify --strict --all-architectures "$work/verify/SecretLive/secretlive.plugin"
cmp "$bundle/Contents/MacOS/secretlive" "$work/verify/SecretLive/secretlive.plugin/Contents/MacOS/secretlive"
cmp tests/fixture.html "$work/verify/SecretLive/fixture.html"
cmp LICENSE "$work/verify/SecretLive/LICENSE"
cmp docs/MAC-INSTALL.txt "$work/verify/SecretLive/INSTALL.txt"
shasum -a 256 build/packages/SecretLive-macOS.zip
