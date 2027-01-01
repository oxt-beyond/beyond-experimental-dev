#!/bin/bash
# What players do with a film on a Mac: the newest release and the engine with the changes
cd "$(dirname "$0")/.."; sw_vers -productVersion; W=/tmp/w; mkdir -p $W/films $W/release; df -h / | tail -1
clang++ -std=c++17 -fobjc-arc -Wall -Wno-deprecated-declarations tools/ci/mac-film.mm -o $W/film -framework AVFoundation -framework CoreMedia -framework CoreVideo -framework Foundation || exit 1
lim() { perl -e 'alarm shift; exec @ARGV' "$@"; }
for f in 'film sound pictures' 'sound sound' 'silent pictures'; do set -- $f; n=$1; shift; lim 130 $W/film $W/films/$n.mov 3 "$@"; echo "$n: $?"; done; ls -la $W/films
echo "no film" > $W/films/text.mov
python3 - <<'PY'
import math, struct, wave
w = wave.open('/tmp/w/films/noise.wav', 'wb'); w.setnchannels(2); w.setsampwidth(2); w.setframerate(44100)
w.writeframes(b''.join(struct.pack('<hh', *(2 * [int(3000 * math.sin(i * 2 * math.pi * 440 / 44100))])) for i in range(3 * 44100))); w.close()
PY
for f in film sound silent; do mdls -name kMDItemDurationSeconds -name kMDItemCodecs $W/films/$f.mov | tr '\n' ' '; afinfo $W/films/$f.mov 2>/dev/null | grep -i "data format\|duration"; done; system_profiler SPAudioDataType | head -30
for t in $(gh release list --repo SethMorrowSoftware/beyond-experimental --exclude-drafts --limit 30 --json tagName --jq '.[].tagName' | grep -E '^v[0-9]'); do gh release download "$t" --repo SethMorrowSoftware/beyond-experimental --pattern '*-mac-universal-binaries.tar.xz' --dir $W/release && { echo "release $t"; break; }; done
tar -xJf $W/release/*-mac-universal-binaries.tar.xz -C $W/release; R=$W/release/Release/Standalone-Community.app/Contents/MacOS/Standalone-Community
N=_build/mac/Release/Standalone-Community.app/Contents/MacOS/Standalone-Community; ls -la $R $N
for e in "$R" "$N"; do [ -x "$e" ] || continue; echo "=== $e"; lim 400 python3 probe/players.py "$e" $W/films; echo "ended with $?"; pkill -f Standalone-Community; done
ls -t ~/Library/Logs/DiagnosticReports 2>/dev/null | head -5; for f in $(ls -t ~/Library/Logs/DiagnosticReports/Standalone* 2>/dev/null | head -3); do python3 - "$f" <<'PY'
import json, sys
head, _, body = open(sys.argv[1]).read().partition('\n'); d = json.loads(body); print('---', sys.argv[1], d.get('exception'), d.get('termination', {}).get('indicator'), d.get('asi'))
im = d['usedImages']
for n, th in enumerate(d['threads']):
    if th.get('triggered') or n == 0: print('thread', n, th.get('name') or th.get('queue') or ''); [print('   ', im[x['imageIndex']].get('name'), x.get('symbol', hex(x['imageOffset'])), x.get('sourceLine', '')) for x in th['frames'][:22]]
PY
done
echo "=== end"
