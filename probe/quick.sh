#!/bin/bash
# The players' check in the newest release, with and without half a second for each film, and the film maker
cd "$(dirname "$0")/.."; sw_vers -productVersion; W=/tmp/w; mkdir -p $W/release; df -h / | tail -1
lim() { perl -e 'alarm shift; exec @ARGV' "$@"; }
for t in $(gh release list --repo SethMorrowSoftware/beyond-experimental --exclude-drafts --limit 30 --json tagName --jq '.[].tagName' | grep -E '^v[0-9]'); do gh release download "$t" --repo SethMorrowSoftware/beyond-experimental --pattern '*-mac-universal-binaries.tar.xz' --dir $W/release && { echo "release $t"; break; }; done
tar -xJf $W/release/*-mac-universal-binaries.tar.xz -C $W/release; R=$W/release/Release/Standalone-Community.app/Contents/MacOS/Standalone-Community
N=_build/mac/Release/Standalone-Community.app/Contents/MacOS/Standalone-Community; ls -la $R $N
echo "=== the release, with half a second"; time lim 600 python3 probe/players2.py "$R" wait; echo "ended with $?"; pkill -f Standalone-Community
echo "=== the release"; time lim 600 python3 probe/players2.py "$R"; echo "ended with $?"; pkill -f Standalone-Community
[ -x "$N" ] && { echo "=== the last trial's engine"; time lim 600 python3 probe/players2.py "$N"; echo "ended with $?"; }
echo "=== end"
