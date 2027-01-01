#!/bin/bash
# What has to be known soon: what Return does in the colour panel of the engine
cd "$(dirname "$0")/.."; sw_vers -productVersion; W=/tmp/w; mkdir -p $W/shots
C="clang++ -g -std=c++17 -mmacosx-version-min=11.0 -fno-objc-arc -w -D_MACOSX"
mkdir -p $W/Front.app/Contents
printf '<?xml version="1.0" encoding="UTF-8"?><plist version="1.0"><dict><key>CFBundleExecutable</key><string>Front</string><key>CFBundleIdentifier</key><string>org.openxtalk.front</string><key>CFBundlePackageType</key><string>APPL</string><key>CFBundleName</key><string>Front</string></dict></plist>' > $W/Front.app/Contents/Info.plist
mkdir -p /tmp/released; gh release download --repo SethMorrowSoftware/OpenXTalk-Beyond --pattern '*-mac-universal-binaries.tar.xz' --dir /tmp/released && tar -xJf /tmp/released/*.tar.xz -C /tmp/released
E=$(find /tmp/released -name Standalone-Community -type f | head -1)
echo "=== Return in the colour panel of the released engine"; $C -dynamiclib probe/spy.mm -framework Cocoa -o $W/spy.dylib; printf '#!/bin/bash\nexport DYLD_INSERT_LIBRARIES=%s SPY=%s\nexec "%s" "$@"\n' $W/spy.dylib $W/spy.txt "$E" > $W/engine; chmod +x $W/engine
perl -e 'alarm shift; exec @ARGV' 400 python3 probe/keys.py $W/engine colour 2>&1 | cut -c1-400; echo "--- what the spy saw"; cut -c1-600 $W/spy.txt | head -400
echo "=== and in the same panel of a small program"; A=$W/Colour.app/Contents; mkdir -p $A/MacOS; $C probe/colour.mm -framework Cocoa -o $A/MacOS/Colour
sed -e 's/Front/Colour/g; s/openxtalk.front/openxtalk.colour/' $W/Front.app/Contents/Info.plist > $A/Info.plist; rm -f $W/spy.txt
SPY=$W/spy.txt DYLD_INSERT_LIBRARIES=$W/spy.dylib $A/MacOS/Colour 0 0 5 > $W/colour.txt 2>&1 & P=$!; for i in $(seq 1 40); do grep -q ^started $W/colour.txt && break; sleep 0.1; done; osascript -e "tell application \"System Events\" to set frontmost of (first process whose unix id is $P) to true" > /dev/null
for i in $(seq 1 60); do grep -q ^ready $W/colour.txt && break; sleep 0.25; done; osascript -e 'tell application "System Events" to key code 36'; wait $P; cut -c1-600 $W/spy.txt | head -100; cat $W/colour.txt | cut -c1-400
echo "=== end"
