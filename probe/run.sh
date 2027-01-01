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
sec() { echo "=== $1"; perl -e 'alarm shift; exec @ARGV' ${2:-150} $W/calls $1 2>$W/$1.err; echo "ended with $?"; grep -v "^$" $W/$1.err | sort | uniq -c | sort -rn | head -6 | cut -c1-300; }
sec fixed 240; sec speech 240; sec certificates 60; sec text 120; sec windows 120
echo "=== the text of externals"; python3 tools/ci/tests/test_external_text.py 2>&1 | tail -60 | cut -c1-400
echo "=== the same, with the function of before"; cp libexternal/src/osxsupport.cpp $W/now.cpp
sed -e 's/int p_length)$/int p_length, int *r_length)/' -e 's/^	return d;$/	if (r_length != NULL) *r_length = p_length; return d;/' probe/osxsupport-release.cpp > libexternal/src/osxsupport.cpp; python3 tools/ci/tests/test_external_text.py 2>&1 | grep -E "^(FAIL|ERROR|OK|Ran|FAILED)|AddressSanitizer:" | cut -c1-200; cp $W/now.cpp libexternal/src/osxsupport.cpp
E=$(find /tmp/released -name Standalone-Community -type f | head -1); N=$PWD/_build/mac/Release/Standalone-Community.app/Contents/MacOS/Standalone-Community; ls -la "$E" "$N"
lim() { perl -e 'alarm shift; exec @ARGV' "$@"; }
for p in keys types rest; do for e in old new; do [ $e = old ] && x=$E || x=$N; lim 900 python3 probe/keys.py "$x" $p > $W/$e-$p.txt 2>&1; done
echo "=== $p"; cut -c1-500 $W/old-$p.txt; echo "=== $p, and what is other with the new engine"; diff <(sed -E 's/ +\([0-9.]+ s\)$//' $W/old-$p.txt) <(sed -E 's/ +\([0-9.]+ s\)$//' $W/new-$p.txt) | cut -c1-500; done
for i in 1 2 3 4 5 6; do for e in old new; do [ $e = old ] && x=$E || x=$N; lim 120 python3 probe/keys.py "$x" range > $W/r.txt 2>&1; for l in 1 2; do echo "range $e, panel $l of run $i: $(sed -n ${l}p $W/r.txt | grep -q "for both" && echo "with the links" || echo "without them") $(sed -n ${l}p $W/r.txt | cut -c1-400 | md5)"; done; done; done
for e in old new old new; do [ $e = old ] && x=$E || x=$N; echo "=== the check, $e"; lim 900 python3 tools/ci/mac_panels_check.py --engine "$x" 2>&1 | cut -c1-500; done
echo "=== tests"; $W/tests 2>&1 | grep -v "^\[ RUN\|^\[       OK" | tail -60
echo "=== end"
