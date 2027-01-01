#!/bin/bash
# The older calls for speech, certificates, text and the order of windows beside those of today, the tests by themselves,
# and what the released engine's panels give for keys
cd "$(dirname "$0")/.."; sw_vers -productVersion; xcrun --show-sdk-version; W=/tmp/w; mkdir -p $W/shots
echo "=== build"
C="clang++ -g -std=c++17 -mmacosx-version-min=11.0 -fno-objc-arc -w -D_MACOSX"
($C -Iprobe -Irevspeech/src -Ilibexternal/include -c probe/calls.mm -o $W/calls.o && $C -Ilibexternal/include -c libexternal/src/osxsupport.cpp -o $W/now.o && $C $W/calls.o $W/now.o -framework Cocoa -framework Carbon -framework Security -o $W/calls) &
G=libcpptest/googletest/googletest; FW="-framework Cocoa -framework Carbon -framework AudioToolbox -framework CoreAudio -framework CoreImage -framework DiskArbitration"
$C -iquote engine/src -I$G/include -I$G engine/test/test_mac_appkit.mm engine/test/test_mac_files.cpp engine/src/dskmacfiles.cpp $G/src/gtest-all.cc $G/src/gtest_main.cc $FW -o $W/tests &
mkdir -p /tmp/released; gh release download --repo SethMorrowSoftware/OpenXTalk-Beyond --pattern '*-mac-universal-binaries.tar.xz' --dir /tmp/released && tar -xJf /tmp/released/*.tar.xz -C /tmp/released
wait
sec() { echo "=== $1"; ${P:-$W/calls} $1 2>$W/$1.err & p=$!; (sleep ${2:-150}; kill -9 $p 2>/dev/null) 2>/dev/null & k=$!; wait $p; echo "ended with $?"; kill $k 2>/dev/null; grep -v "^$" $W/$1.err | sort | uniq -c | sort -rn | head -6 | cut -c1-300; }
sec fixed 240; sec speech 240; sec certificates 60; sec text 120; sec windows 120
echo "=== the text of externals"; python3 tools/ci/tests/test_external_text.py 2>&1 | tail -60 | cut -c1-400
echo "=== the same, with the function of before"; cp libexternal/src/osxsupport.cpp $W/now.cpp
sed -e 's/int p_length)$/int p_length, int *r_length)/' -e 's/^	return d;$/	if (r_length != NULL) *r_length = p_length; return d;/' probe/osxsupport-release.cpp > libexternal/src/osxsupport.cpp; python3 tools/ci/tests/test_external_text.py 2>&1 | grep -E "^(FAIL|ERROR|OK|Ran|FAILED)|AddressSanitizer:" | cut -c1-200; cp $W/now.cpp libexternal/src/osxsupport.cpp
E=$(find /tmp/released -name Standalone-Community -type f | head -1); echo "$E"
for p in keys types rest; do echo "=== $p"; python3 probe/keys.py "$E" $p 2>&1 | cut -c1-400 & k=$!; (sleep 900; kill -9 $k 2>/dev/null) 2>/dev/null & s=$!; wait $k; kill $s 2>/dev/null; done
echo "=== tests"; $W/tests 2>&1 | grep -v "^\[ RUN\|^\[       OK" | tail -60
echo "=== end"
