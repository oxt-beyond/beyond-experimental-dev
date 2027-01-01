#!/bin/bash
# What is seen of a button whose label is wider than it is, in each look, with the release and the changed engine
cd "$(dirname "$0")/.."; sw_vers -productVersion; W=/tmp/w; mkdir -p $W/release
lim() { perl -e 'alarm shift; exec @ARGV' "$@"; }
for t in $(gh release list --repo SethMorrowSoftware/beyond-experimental --exclude-drafts --limit 30 --json tagName --jq '.[].tagName' | grep -E '^v[0-9]'); do gh release download "$t" --repo SethMorrowSoftware/beyond-experimental --pattern '*-mac-universal-binaries.tar.xz' --dir $W/release && { echo "release $t"; break; }; done
tar -xJf $W/release/*-mac-universal-binaries.tar.xz -C $W/release; R=$W/release/Release/Standalone-Community.app/Contents/MacOS/Standalone-Community
N=$PWD/_build/mac/Release/Standalone-Community.app/Contents/MacOS/Standalone-Community
echo "=== the release"; lim 60 "$R" -ui probe/edge.livecodescript; echo "=== the changed engine"; lim 60 "$N" -ui probe/edge.livecodescript
echo "=== the release, with windows"; (lim 60 "$R" probe/edge.livecodescript) 2>/dev/null
echo "=== end"
