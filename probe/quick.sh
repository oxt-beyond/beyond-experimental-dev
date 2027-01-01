#!/bin/bash
# What has to be known soon: Return in the colour panel of the engine, as it is and when the view with the two buttons takes the keys
cd "$(dirname "$0")/.."; sw_vers -productVersion; W=/tmp/w; mkdir -p $W/shots
C="clang++ -g -std=c++17 -mmacosx-version-min=11.0 -fno-objc-arc -w -D_MACOSX"
mkdir -p /tmp/released; gh release download --repo SethMorrowSoftware/OpenXTalk-Beyond --pattern '*-mac-universal-binaries.tar.xz' --dir /tmp/released && tar -xJf /tmp/released/*.tar.xz -C /tmp/released
E=$(find /tmp/released -name Standalone-Community -type f | head -1); lim() { perl -e 'alarm shift; exec @ARGV' "$@"; }
$C -dynamiclib probe/spy.mm -framework Cocoa -o $W/spy.dylib
printf '#!/bin/bash\nexport DYLD_INSERT_LIBRARIES=%s SPY=%s\nexec "%s" "$@"\n' $W/spy.dylib $W/spy.txt "$E" > $W/engine; printf '#!/bin/bash\nexport FIX=1 DYLD_INSERT_LIBRARIES=%s SPY=%s\nexec "%s" "$@"\n' $W/spy.dylib $W/fix.txt "$E" > $W/engine-fix; chmod +x $W/engine $W/engine-fix
for x in "$E" $W/engine-fix; do echo "=== Escape after a colour panel, $x"; lim 200 python3 probe/keys.py "$x" escape 2>&1 | cut -c1-300; done
echo "=== end"
