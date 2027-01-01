#!/bin/bash
# What the compilers of three Macs say to the files that are changed, without the engine's build
cd "$(dirname "$0")/.."; sw_vers -productVersion; xcrun --show-sdk-version
W="-Wall -Wextra -Wno-unused-parameter -Wshadow -Wnewline-eof -Wunreachable-code -Wmissing-braces -Wparentheses -Wconversion -Wno-sign-conversion -Wno-implicit-float-conversion -Wno-shorten-64-to-32 -Wno-implicit-int-conversion -Wno-four-char-constants -Wno-missing-field-initializers -Werror=uninitialized -Werror=return-type -Werror=missing-declarations -Werror=unused-variable"; for f in engine/src/mac-av-player.mm; do echo "the changed file: $(md5 -q $f)"; done
I="-Iengine/src -Iengine/include -Iengine/rsrc -Ilibfoundation/include -Ilibgraphics/include -Ilibcore/include -Ilibscript/include -Ilibexternal/include"
for m in 10.15 11.0; do for f in engine/src/mac-av-player.mm engine/src/mac-abort.mm; do echo "=== $f, $m"
clang++ -fsyntax-only -x objective-c++ -std=c++17 -fno-objc-arc -fno-exceptions -fno-rtti -fvisibility=hidden -mmacosx-version-min=$m -DTARGET_PLATFORM_MACOS_X -D_MACOSX -D_RELEASE -DNDEBUG -DMODE_STANDALONE $W $I $f 2>&1 | grep -E "(error|warning):|generated" | sort | uniq -c | sort -rn | head -40; done; done
clang++ -std=c++17 -fobjc-arc -Wall -Wextra -Wno-deprecated-declarations tools/ci/mac-film.mm -o /tmp/film -framework AVFoundation -framework CoreMedia -framework CoreVideo -framework Foundation && echo "the film maker is made"
# and a film with three tracks: what the file says of them, and what a player makes of them
/tmp/film /tmp/several.mov 3 sound pictures sound; echo "a film of three tracks: $?"
cat > /tmp/tracks.mm <<'M'
#import <AVFoundation/AVFoundation.h>
#import <Cocoa/Cocoa.h>
int main(int argc, char **argv) { @autoreleasepool {
	AVPlayerItem *item = [AVPlayerItem playerItemWithURL: [NSURL fileURLWithPath: [NSString stringWithUTF8String: argv[1]]]]; AVPlayer *player = [[AVPlayer alloc] init];
	[player replaceCurrentItemWithPlayerItem: item];
	for (int round = 0; round < 40; round++) {
		if (round < 3 || round == 39) { printf("status %ld, file", (long)item.status); for (AVAssetTrack *t in item.asset.tracks) printf(" %d %s%s", t.trackID, t.mediaType.UTF8String, t.enabled ? "+" : "-");
			printf(" | player"); for (AVPlayerItemTrack *t in item.tracks) printf(" %d %s%s", t.assetTrack.trackID, t.assetTrack.mediaType.UTF8String, t.enabled ? "+" : "-"); printf("\n"); }
		[[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: 0.05]]; } } }
M
clang++ -std=c++17 -fobjc-arc -Wno-deprecated-declarations /tmp/tracks.mm -o /tmp/tracks -framework AVFoundation -framework CoreMedia -framework Cocoa && for i in 1 2; do perl -e 'alarm shift; exec @ARGV' 60 /tmp/tracks /tmp/several.mov; done
