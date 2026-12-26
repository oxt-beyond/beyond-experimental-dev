"""For one run only: a PDF as notices of at most 4000 characters, ten for
each call: pack-temporary.py FILE START. The streams are taken out of their
Flate form first, so that xz makes them small."""
import base64
import lzma
import re
import struct
import sys
import zlib

data = open(sys.argv[1], 'rb').read()
start = int(sys.argv[2])
out, at = [], 0
for m in re.finditer(rb'/Filter\s*/FlateDecode.{0,400}?>>\s*stream\r?\n', data, re.S):
    if m.end() < at:
        continue
    end = data.find(b'endstream', m.end())
    raw = data[m.end():end]
    d = zlib.decompressobj()
    try:
        plain = d.decompress(raw) + d.flush()
    except zlib.error:
        continue
    out.append((0, data[at:m.end()]))
    out.append((1, plain))
    out.append((0, d.unused_data))
    at = end
out.append((0, data[at:]))
packed = b''.join(struct.pack('<BI', k, len(b)) + b for k, b in out)
text = base64.b64encode(lzma.compress(packed, preset=9 | lzma.PRESET_EXTREME)).decode()
parts = [text[i:i + 4000] for i in range(0, len(text), 4000)]
for i in range(start, min(start + 10, len(parts))):
    print('::notice title=pdf %d of %d::%s' % (i + 1, len(parts), parts[i]))
