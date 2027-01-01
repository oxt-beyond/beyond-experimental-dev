#!/bin/bash
# Which of the tests' fonts a Mac takes, and what numbers below 0 are for bitAnd with Apple silicon
cd "$(dirname "$0")/.."; sw_vers -productVersion; W=/tmp/w; mkdir -p $W/release $W/fonts
lim() { perl -e 'alarm shift; exec @ARGV' "$@"; }
clang++ -fobjc-arc -O1 probe/fonts.mm -framework Foundation -framework CoreText -framework CoreGraphics -o $W/fonts-probe && { python3 probe/font-variants.py $W/fonts; echo "=== the tests' fonts"; $W/fonts-probe tests/lcs-input-files/fonts/*.ttf; echo "=== with one thing changed"; $W/fonts-probe $W/fonts/*.ttf; }
for t in $(gh release list --repo SethMorrowSoftware/beyond-experimental --exclude-drafts --limit 30 --json tagName --jq '.[].tagName' | grep -E '^v[0-9]'); do gh release download "$t" --repo SethMorrowSoftware/beyond-experimental --pattern '*-mac-universal-binaries.tar.xz' --dir $W/release && { echo "release $t"; break; }; done
tar -xJf $W/release/*-mac-universal-binaries.tar.xz -C $W/release; R=$W/release/Release/Standalone-Community.app/Contents/MacOS/Standalone-Community
N=$PWD/_build/mac/Release/Standalone-Community.app/Contents/MacOS/Standalone-Community
echo "=== numbers, the release"; lim 60 "$R" -ui probe/numbers.livecodescript; echo "=== the same under Rosetta"; lim 60 arch -x86_64 "$R" -ui probe/numbers.livecodescript; echo "=== numbers, the changed engine"; lim 60 "$N" -ui probe/numbers.livecodescript
echo "=== end"
