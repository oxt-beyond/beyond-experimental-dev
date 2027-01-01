#!/bin/bash
# Objects that a thread of the engine releases where no pool is: once, or again and again? In which thread, and how much memory is it?
cd "$(dirname "$0")/.."; sw_vers -productVersion; W=/tmp/w; mkdir -p $W/release
lim() { perl -e 'alarm shift; exec @ARGV' "$@"; }
for t in $(gh release list --repo SethMorrowSoftware/beyond-experimental --exclude-drafts --limit 30 --json tagName --jq '.[].tagName' | grep -E '^v[0-9]'); do gh release download "$t" --repo SethMorrowSoftware/beyond-experimental --pattern '*-mac-universal-binaries.tar.xz' --dir $W/release && { echo "release $t"; break; }; done
tar -xJf $W/release/*-mac-universal-binaries.tar.xz -C $W/release; R=$W/release/Release/Standalone-Community.app/Contents/MacOS/Standalone-Community
N=$PWD/_build/mac/Release/Standalone-Community.app/Contents/MacOS/Standalone-Community
for e in "$R" "$N"; do echo "=== $e"; for s in 1 3 6; do OXT_WAIT=$s OBJC_DEBUG_MISSING_POOLS=YES lim 60 "$e" -ui probe/waits.livecodescript > /tmp/pools.txt 2>&1; echo "$s seconds: $(grep -c 'MISSING POOLS' /tmp/pools.txt) objects in $(grep 'MISSING POOLS' /tmp/pools.txt | grep -o '(0x[0-9a-f]*)' | sort -u | wc -l) threads"; done; done
echo "=== where"
cat > /tmp/where.py <<'P'
import lldb
seen = set()
def stop(frame, loc, extra):
    thread = frame.GetThread(); names = [(f.GetFunctionName() or '?') for f in thread]
    if any('release' in n.lower() and 'pool' in n.lower() or 'autorelease' in n.lower() for n in names[1:5]):
        key = tuple(names[4:12])
        if key not in seen and len(seen) < 6:
            seen.add(key); print('--- thread %s %s' % (thread.GetIndexID(), thread.GetName())); print('\n'.join('    ' + n[:170] for n in names[1:26]))
    return False
P
cat > /tmp/commands <<'C'
settings set target.env-vars OBJC_DEBUG_MISSING_POOLS=YES OXT_WAIT=2
command script import /tmp/where.py
breakpoint set -n objc_autoreleaseNoPool
breakpoint command add -F where.stop 1
run
quit
C
lim 300 sudo lldb -b -s /tmp/commands -- "$N" -ui probe/waits.livecodescript > /tmp/lldb.txt 2>&1; grep -v "MISSING POOLS" /tmp/lldb.txt | head -120
echo "=== memory of the release, idle"; OXT_WAIT=70 "$R" -ui probe/waits.livecodescript > /dev/null 2>&1 & p=$!; for i in 5 20 20 20; do sleep $i; echo "$(ps -o rss= -p $p) KB in use, $(heap -q $p 2>/dev/null | grep -i 'all zones' | head -1)"; done; wait
echo "=== memory of the changed engine, idle"; OXT_WAIT=70 "$N" -ui probe/waits.livecodescript > /dev/null 2>&1 & p=$!; for i in 5 20 20 20; do sleep $i; echo "$(ps -o rss= -p $p) KB in use, $(heap -q $p 2>/dev/null | grep -i 'all zones' | head -1)"; done; wait
echo "=== end"
