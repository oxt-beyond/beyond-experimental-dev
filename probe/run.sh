#!/bin/bash
# The save panel, what the old call does inside, who comes to the front, and the tests by themselves
cd "$(dirname "$0")/.."; sw_vers -productVersion; xcrun --show-sdk-version; W=/tmp/w; mkdir -p $W/shots
echo "=== build"
clang++ -g -std=c++17 -mmacosx-version-min=11.0 -fno-objc-arc -w -D_MACOSX probe/saves.mm -framework Cocoa -framework Carbon -o $W/saves &

G=libcpptest/googletest/googletest; FW="-framework Cocoa -framework Carbon -framework AudioToolbox -framework CoreAudio -framework CoreImage -framework DiskArbitration"
clang++ -std=c++17 -mmacosx-version-min=11.0 -fno-objc-arc -w -D_MACOSX -iquote engine/src -I$G/include -I$G engine/test/test_mac_appkit.mm engine/test/test_mac_files.cpp engine/src/dskmacfiles.cpp $G/src/gtest-all.cc $G/src/gtest_main.cc $FW -o $W/tests &
wait
echo "=== tests"; $W/tests 2>&1 | grep -v "^\[ RUN\|^\[       OK" | tail -60
sec() { echo "=== $1"; ${P:-$W/saves} $1 2>$W/$1.err & p=$!; (sleep ${2:-150}; kill -9 $p 2>/dev/null) 2>/dev/null & k=$!; wait $p; echo "ended with $?"; kill $k 2>/dev/null; grep -v "^$" $W/$1.err | sort | uniq -c | sort -rn | head -6 | cut -c1-300; }
# (seeks, sheetsmore and aliases have been answered)
sec calls 60
echo "=== inside"; lldb -b -o 'b main' -o 'run none' -o 'command script import probe/dis.py' $W/saves 2>&1 | grep -v "^(lldb)" | head -3000
sec folders 420; sec names 560
echo "=== pictures"; for h in 1 3 4 5 6 7; do cmp $W/shots/save0.png $W/shots/save$h.png && echo "save$h: the same picture as the old one"; done
for f in $W/shots/save0 $W/shots/save1 $W/shots/save3 $W/shots/save6; do sips -Z 700 $f.png --out $f.s.png > /dev/null && { echo "PNG $(basename $f)"; base64 -i $f.s.png | fold -w 4000; echo "GNP"; }; done
sec fronts 120
echo "=== starts"; A=$W/Starts.app/Contents; mkdir -p $A/MacOS; cp $W/saves $A/MacOS/Starts
printf '<?xml version="1.0" encoding="UTF-8"?><plist version="1.0"><dict><key>CFBundleExecutable</key><string>Starts</string><key>CFBundleIdentifier</key><string>org.example.starts</string><key>CFBundleName</key><string>Starts</string><key>CFBundlePackageType</key><string>APPL</string></dict></plist>' > $A/Info.plist
open -a TextEdit $W/text.txt; sleep 2
for n in 1 2; do for h in 3 0 1 2; do for b in script click; do if [ $b = script ]; then osascript -e 'tell application "TextEdit" to activate'; else $W/saves click; fi; sleep 1.5; echo "  by a $b:"; ($A/MacOS/Starts start $h & p=$!; (sleep 15; kill -9 $p 2>/dev/null) & k=$!; wait $p; kill $k) 2>/dev/null; done; done; done
killall TextEdit; echo "=== end"
