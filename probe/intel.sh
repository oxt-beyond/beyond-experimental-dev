#!/bin/bash
# The players on a Mac with an Intel processor: what fails there, each time or now and then, and with the release too?
cd "$(dirname "$0")/.."; sw_vers -productVersion; uname -m; sysctl -n hw.ncpu; W=/tmp/w; mkdir -p $W/release
lim() { perl -e 'alarm shift; exec @ARGV' "$@"; }
N=$PWD/_build/mac/Release/Standalone-Community.app/Contents/MacOS/Standalone-Community; ls -la "$N"
for i in 1 2 3 4; do echo "=== the changed engine, $i"; s=$(date +%s); lim 400 python3 tools/ci/mac_player_check.py --engine "$N" --log $W/players-$i.txt; echo "exit $? after $(( $(date +%s) - s )) s"; done
for f in $W/players-*.txt; do echo "=== $f"; tail -c 6000 "$f"; done
for t in $(gh release list --repo SethMorrowSoftware/beyond-experimental --exclude-drafts --limit 30 --json tagName --jq '.[].tagName' | grep -E '^v[0-9]'); do gh release download "$t" --repo SethMorrowSoftware/beyond-experimental --pattern '*-mac-universal-binaries.tar.xz' --dir $W/release && { echo "release $t"; break; }; done
tar -xJf $W/release/*-mac-universal-binaries.tar.xz -C $W/release; R=$W/release/Release/Standalone-Community.app/Contents/MacOS/Standalone-Community
echo "=== the release"; lim 400 python3 tools/ci/mac_player_check.py --engine "$R"; echo "exit $?"
echo "=== numbers, the release"; lim 60 "$R" -ui probe/numbers.livecodescript; echo "=== numbers, the changed engine"; lim 60 "$N" -ui probe/numbers.livecodescript
echo "=== end"
