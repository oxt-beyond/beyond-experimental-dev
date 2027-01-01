#!/bin/bash
# What the compilers of three Macs say to the files that are changed, without the engine's build
cd "$(dirname "$0")/.."; sw_vers -productVersion; xcrun --show-sdk-version
W="-Wall -Wextra -Wno-unused-parameter -Wshadow -Wnewline-eof -Wunreachable-code -Wmissing-braces -Wparentheses -Wconversion -Wno-sign-conversion -Wno-implicit-float-conversion -Wno-shorten-64-to-32 -Wno-implicit-int-conversion -Wno-four-char-constants -Wno-missing-field-initializers -Werror=uninitialized -Werror=return-type -Werror=missing-declarations -Werror=unused-variable"; for f in engine/src/mac-av-player.mm; do echo "the changed file: $(md5 -q $f)"; done
I="-Iengine/src -Iengine/include -Iengine/rsrc -Ilibfoundation/include -Ilibgraphics/include -Ilibcore/include -Ilibscript/include -Ilibexternal/include"
for m in 10.15 11.0; do for f in engine/src/mac-av-player.mm engine/src/mac-abort.mm; do echo "=== $f, $m"
clang++ -fsyntax-only -x objective-c++ -std=c++17 -fno-objc-arc -fno-exceptions -fno-rtti -fvisibility=hidden -mmacosx-version-min=$m -DTARGET_PLATFORM_MACOS_X -D_MACOSX -D_RELEASE -DNDEBUG -DMODE_STANDALONE $W $I $f 2>&1 | grep -E "(error|warning):|generated" | sort | uniq -c | sort -rn | head -40; done; done
clang++ -std=c++17 -fobjc-arc -Wall -Wextra -Wno-deprecated-declarations tools/ci/mac-film.mm -o /tmp/film -framework AVFoundation -framework CoreMedia -framework CoreVideo -framework Foundation && echo "the film maker is made"
echo "=== end"
