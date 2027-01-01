#!/bin/bash
# The players' check in the engine of the last trial on three Macs, and which thread has no pool for its objects
cd "$(dirname "$0")/.."; sw_vers -productVersion
lim() { perl -e 'alarm shift; exec @ARGV' "$@"; }
N=$PWD/_build/mac/Release/Standalone-Community.app/Contents/MacOS/Standalone-Community; ls -la "$N"; md5 -q "$N"
echo "=== the new engine, without any waiting"; time lim 700 python3 tools/ci/mac_player_check.py --engine "$N"; echo "ended with $?"
echo "=== objects without a pool"; OBJC_DEBUG_MISSING_POOLS=YES lim 60 "$N" -ui probe/hello.livecodescript
echo "=== and where"
cat > /tmp/commands <<'C'
settings set target.env-vars OBJC_DEBUG_MISSING_POOLS=YES
breakpoint set -n objc_autoreleaseNoPool
run
bt 14
c
bt 14
c
bt 14
c
bt 14
kill
quit
C
sudo DevToolsSecurity -enable; lim 240 sudo lldb -b -s /tmp/commands -- "$N" -ui probe/hello.livecodescript 2>&1 | cut -c1-220 | tail -90
echo "=== end"
