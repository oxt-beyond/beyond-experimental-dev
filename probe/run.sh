#!/bin/bash
# The older calls for speech, certificates, text and the order of windows beside those of today, the tests by themselves,
# and what the released engine's panels give for keys
cd "$(dirname "$0")/.."; sw_vers -productVersion; xcrun --show-sdk-version; W=/tmp/w; mkdir -p $W/shots
echo "=== build"
C="clang++ -g -std=c++17 -mmacosx-version-min=11.0 -fno-objc-arc -w -D_MACOSX"
($C -Iprobe -Irevspeech/src -Ilibexternal/include -c probe/calls.mm -o $W/calls.o && $C -Ilibexternal/include -c libexternal/src/osxsupport.cpp -o $W/now.o && $C $W/calls.o $W/now.o -framework Cocoa -framework Carbon -framework Security -o $W/calls) &
G=libcpptest/googletest/googletest; FW="-framework Cocoa -framework Carbon -framework AudioToolbox -framework CoreAudio -framework CoreImage -framework DiskArbitration"
$C -iquote engine/src -I$G/include -I$G engine/test/test_mac_appkit.mm engine/test/test_mac_files.cpp engine/src/dskmacfiles.cpp $G/src/gtest-all.cc $G/src/gtest_main.cc $FW -o $W/tests &
$C -fsanitize=address,undefined -iquote engine/src -I$G/include -I$G engine/test/test_mac_appkit.mm engine/test/test_mac_files.cpp engine/src/dskmacfiles.cpp $G/src/gtest-all.cc $G/src/gtest_main.cc $FW -o $W/tests-asan &
mkdir -p /tmp/released; gh release download --repo SethMorrowSoftware/OpenXTalk-Beyond --pattern '*-mac-universal-binaries.tar.xz' --dir /tmp/released && tar -xJf /tmp/released/*.tar.xz -C /tmp/released
wait
sec() { echo "=== $1"; perl -e 'alarm shift; exec @ARGV' ${2:-150} $W/calls $1 2>$W/$1.err; echo "ended with $?"; grep -v "^$" $W/$1.err | sort | uniq -c | sort -rn | head -6 | cut -c1-300; }
sec fixed 240; sec speech 240; sec certificates 60; sec text 120; sec windows 120
echo "=== to the front"; A=$W/Front.app/Contents; mkdir -p $A/MacOS; $C probe/front.mm -framework Cocoa -framework Carbon -o $A/MacOS/Front
printf '<?xml version="1.0" encoding="UTF-8"?><plist version="1.0"><dict><key>CFBundleExecutable</key><string>Front</string><key>CFBundleIdentifier</key><string>org.openxtalk.front</string><key>CFBundlePackageType</key><string>APPL</string><key>CFBundleName</key><string>Front</string></dict></plist>' > $A/Info.plist
echo x > $W/text.txt; open -a TextEdit $W/text.txt; sleep 4
for how in exec open open-g; do for late in 0 1; do for way in 0 1 2 1 2; do osascript -e 'tell application "TextEdit" to activate'; sleep 1; rm -f $W/front.txt
case $how in exec) $A/MacOS/Front $way $late $W/front.txt > /dev/null 2>&1 & ;; open) open -n $W/Front.app --args $way $late $W/front.txt ;; open-g) open -g -n $W/Front.app --args $way $late $W/front.txt ;; esac
for i in $(seq 1 40); do [ -s $W/front.txt ] && break; sleep 0.25; done; sleep 0.3; echo "$how, $([ $late = 1 ] && echo "with windows, behind TextEdit" || echo "at its start"), $(echo "nothing,SetFrontProcess,activateIgnoringOtherApps" | cut -d, -f$((way + 1))): $(cat $W/front.txt)"; done; done; done; killall TextEdit
echo "=== the text of externals"; python3 tools/ci/tests/test_external_text.py 2>&1 | tail -60 | cut -c1-400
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
echo "=== the same, with the function of before"; cp libexternal/src/osxsupport.cpp $W/now.cpp
sed -e 's/int p_length)$/int p_length, int *r_length)/' -e 's/^	return d;$/	if (r_length != NULL) *r_length = p_length; return d;/' probe/osxsupport-release.cpp > libexternal/src/osxsupport.cpp; python3 tools/ci/tests/test_external_text.py 2>&1 | grep -E "^(FAIL|ERROR|OK|Ran|FAILED)|AddressSanitizer:" | cut -c1-200; python3 $W/paths.py; cp $W/now.cpp libexternal/src/osxsupport.cpp
echo "=== Return in the colour panel"; A=$W/Colour.app/Contents; mkdir -p $A/MacOS; $C probe/colour.mm -framework Cocoa -o $A/MacOS/Colour
sed -e 's/Front/Colour/g; s/openxtk.front/openxtalk.colour/' $W/Front.app/Contents/Info.plist > $A/Info.plist
for way in 0 1 2 3 4 9; do echo "$way: $(echo "default button,key,both,default button once more,no first responder,,,,,default button of another panel" | cut -d, -f$((way + 1)))"; rm -f $W/colour.txt; $A/MacOS/Colour $way 6 $([ $way = 0 ] && echo tree) > $W/colour.txt 2>&1 & P=$!
for i in $(seq 1 60); do grep -q ^ready $W/colour.txt && break; sleep 0.25; done; [ $way = 0 ] && screencapture -x $W/shots/colour.png; osascript -e 'tell application "System Events" to key code 36'; wait $P; cut -c1-700 $W/colour.txt | head -150; done
sips -Z 900 $W/shots/colour.png > /dev/null 2>&1; echo "picture $(base64 < $W/shots/colour.png | tr -d "\n")"
E=$(find /tmp/released -name Standalone-Community -type f | head -1); N=$PWD/_build/mac/Release/Standalone-Community.app/Contents/MacOS/Standalone-Community; ls -la "$E" "$N"
lim() { perl -e 'alarm shift; exec @ARGV' "$@"; }
for p in keys types rest; do for e in old new; do [ $e = old ] && x=$E || x=$N; lim 900 python3 probe/keys.py "$x" $p > $W/$e-$p.txt 2>&1; done
echo "=== $p"; cut -c1-500 $W/old-$p.txt; echo "=== $p, and what is other with the new engine"; diff <(sed -E 's/ +\([0-9.]+ s\)$//' $W/old-$p.txt) <(sed -E 's/ +\([0-9.]+ s\)$//' $W/new-$p.txt) | cut -c1-500; done
for i in 1 2 3 4 5 6; do for e in old new; do [ $e = old ] && x=$E || x=$N; lim 120 python3 probe/keys.py "$x" range > $W/r.txt 2>&1; for l in 1 2; do echo "range $e, panel $l of run $i: $(sed -n ${l}p $W/r.txt | grep -q "for both" && echo "with the links" || echo "without them") $(sed -n ${l}p $W/r.txt | cut -c1-400 | md5)"; done; done; done
for e in old new old new; do [ $e = old ] && x=$E || x=$N; echo "=== the check, $e"; lim 900 python3 tools/ci/mac_panels_check.py --engine "$x" 2>&1 | cut -c1-500; done
for e in old new; do [ $e = old ] && x=$E || x=$N; echo "=== what stays of a panel, $e"; lim 600 python3 probe/leaks.py "$x" 2>&1 | cut -c1-300; done
echo "=== tests, with what they leak"; MallocStackLogging=1 leaks -quiet -atExit -- $W/tests > $W/leaks.txt 2>&1; grep -E "leaks for|ROOT LEAK|ROOT CYCLE|PASSED|FAILED|^STACK" $W/leaks.txt | cut -c1-220 | sort | uniq -c | sort -rn | head -40; grep -nE "^ *[0-9]+ .*tests +0x" $W/leaks.txt | sed -E 's/.*tests +0x[0-9a-f]+ //' | sort | uniq -c | sort -rn | head -40 | cut -c1-200
echo "=== tests, with the checkers of memory and of undefined behaviour"; $W/tests-asan 2>&1 | grep -v "^\[ RUN\|^\[       OK" | tail -60 | cut -c1-300
echo "=== tests"; $W/tests 2>&1 | grep -v "^\[ RUN\|^\[       OK" | tail -60
echo "=== end"
