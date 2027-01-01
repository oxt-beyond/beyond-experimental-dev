#!/bin/bash
# What has to be known soon: which path does not come back from UTF-8, and what Return does in the colour panel
cd "$(dirname "$0")/.."; sw_vers -productVersion; W=/tmp/w; mkdir -p $W/shots
C="clang++ -g -std=c++17 -mmacosx-version-min=11.0 -fno-objc-arc -w -D_MACOSX"
mkdir -p $W/Front.app/Contents
printf '<?xml version="1.0" encoding="UTF-8"?><plist version="1.0"><dict><key>CFBundleExecutable</key><string>Front</string><key>CFBundleIdentifier</key><string>org.openxtalk.front</string><key>CFBundlePackageType</key><string>APPL</string><key>CFBundleName</key><string>Front</string></dict></plist>' > $W/Front.app/Contents/Info.plist
echo "=== paths"
cat > $W/paths.py <<'PY'
import sys
sys.path.insert(0, 'tools/ci/tests')
import test_external_text as t
T = t.TextOfExternals
T.setUpClass()
paths = [bytes([c]) for c in range(1, 256)] + [bytes([c]) * n for n in (2, 3, 20, 700) for c in range(1, 256)] + [b'a%cb' % c for c in range(1, 256)] + [bytes(range(1, 256))]
made = T('test_paths').lines_of('path ' + ' '.join(str(c) for c in p) for p in paths)
wrong = 0
for got, back, p in zip(made[::2], made[1::2], paths):
    text = p.decode('mac_roman')
    at = next((i for i in range(max(len(p), len(back))) if p[i:i + 1] != back[i:i + 1]), None)
    if back != p or got.decode('utf-8', 'replace') != text:
        wrong += 1
        if wrong <= 60:
            print('%d of %s: %s%s comes back as %d of %s, other from %s on: %s' % (len(p), p[:3].hex(), got[:9].hex(), '' if got == text.encode() else ' (not %s)' % text.encode()[:9].hex(), len(back), back[:6].hex(), at, back[at or 0:(at or 0) + 8].hex()))
print('%d of %d paths are others' % (wrong, len(paths)))
PY
python3 $W/paths.py
echo "=== Return in the colour panel"; A=$W/Colour.app/Contents; mkdir -p $A/MacOS; $C probe/colour.mm -framework Cocoa -o $A/MacOS/Colour
sed -e 's/Front/Colour/g; s/openxtalk.front/openxtalk.colour/' $W/Front.app/Contents/Info.plist > $A/Info.plist
for field in 0 1; do for way in 0 1 2 3 4 5 6; do echo "$([ $field = 1 ] && echo "after a click into the field, " || echo "at once, ")$way: $(echo "as it is,no first responder at once,OK at first,all at first and it takes keys,no first responder when it gets the keys,all at first,no loop by itself" | cut -d, -f$((way + 1)))"; rm -f $W/colour.txt; $A/MacOS/Colour $way $field 5 > $W/colour.txt 2>&1 & P=$!
for i in $(seq 1 40); do grep -q ^started $W/colour.txt && break; sleep 0.1; done; osascript -e "tell application \"System Events\" to set frontmost of (first process whose unix id is $P) to true" > /dev/null
for i in $(seq 1 60); do grep -q ^ready $W/colour.txt && break; sleep 0.25; done; [ $way$field = 00 ] && screencapture -x $W/shots/colour.png; osascript -e 'tell application "System Events" to key code 36'; wait $P; grep -v "^started\|^ready\|sandbox_extension" $W/colour.txt | cut -c1-400; done; done
sips -Z 900 $W/shots/colour.png > /dev/null 2>&1; echo "picture $(base64 < $W/shots/colour.png | tr -d "\n")"
echo "=== end"
