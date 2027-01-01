#!/bin/bash
# What has to be known soon: how a program comes to the front with the older call and with today's; whether an alias without its file loses
# memory; and that the check of the panels sees the released engine's faults
cd "$(dirname "$0")/.."; sw_vers -productVersion; W=/tmp/w; mkdir -p $W/shots
C="clang++ -g -std=c++17 -mmacosx-version-min=11.0 -fno-objc-arc -w -D_MACOSX"; lim() { perl -e 'alarm shift; exec @ARGV' "$@"; }
echo "=== an alias without its file"; $C probe/alias.mm -framework Cocoa -o $W/alias && for take in 0 1; do echo "the error is $([ $take = 1 ] && echo taken || echo "not asked for")"; lim 60 leaks --atExit -- $W/alias $take 2>&1 | grep -i "data \|leaks for\|ROOT LEAK" | sort | uniq -c | head -8; done
echo "=== to the front"; A=$W/Front.app/Contents; mkdir -p $A/MacOS; $C probe/front.mm -framework Cocoa -framework Carbon -o $A/MacOS/Front || exit 1
printf '<?xml version="1.0" encoding="UTF-8"?><plist version="1.0"><dict><key>CFBundleExecutable</key><string>Front</string><key>CFBundleIdentifier</key><string>org.openxtalk.front</string><key>CFBundlePackageType</key><string>APPL</string><key>CFBundleName</key><string>Front</string></dict></plist>' > $A/Info.plist
echo x > $W/text.txt; open -a TextEdit $W/text.txt; sleep 4
for how in exec open open-g; do for late in 0 1; do for way in 0 1 2 1 2; do osascript -e 'tell application "TextEdit" to activate'; sleep 1; rm -f $W/front.txt
case $how in exec) $A/MacOS/Front $way $late $W/front.txt > /dev/null 2>&1 & ;; open) open -n $W/Front.app --args $way $late $W/front.txt ;; open-g) open -g -n $W/Front.app --args $way $late $W/front.txt ;; esac
for i in $(seq 1 40); do [ -s $W/front.txt ] && break; sleep 0.25; done; sleep 0.3; echo "$how, $([ $late = 1 ] && echo "with windows, behind TextEdit" || echo "at its start"), $(echo "nothing,SetFrontProcess,activateIgnoringOtherApps" | cut -d, -f$((way + 1))): $(cat $W/front.txt)"; done; done; done; killall TextEdit
echo "=== the released engine's panels"; mkdir -p /tmp/released && gh release download --repo SethMorrowSoftware/OpenXTalk-Beyond --pattern '*-mac-universal-binaries.tar.xz' --dir /tmp/released && tar -xJf /tmp/released/*.tar.xz -C /tmp/released
E=$(find /tmp/released -name Standalone-Community -type f | head -1); lim 600 python3 tools/ci/mac_panels_check.py --engine "$E" 2>&1 | tail -40 | cut -c1-300
echo "=== end"
