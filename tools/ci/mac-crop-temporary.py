"""For a trial only: mac-crop-temporary.py FOLDER: the combo box of
pictures-temporary.livecodescript on a Mac, in grey, as notices."""
import base64
import lzma
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'oxt'))
sys.path.insert(0, HERE)
import lessons_check  # noqa: E402

PLACE = (136, 36, 264, 68)
out = b''
for name, times in (('card100', 1), ('card200', 2), ('card400', 4)):
    path = os.path.join(sys.argv[1], name + '.png')
    if not os.path.exists(path):
        print('::error::no ' + name)
        continue
    w, h, rgb = lessons_check.read_png(path)[:3]
    left, top, right, bottom = [v * times for v in PLACE]
    g = b''.join(bytes((299 * rgb[i] + 587 * rgb[i + 1] + 114 * rgb[i + 2]) // 1000
                       for i in range((y * w + left) * 3, (y * w + right) * 3, 3)) for y in range(top, bottom))
    title = name.encode()
    out += struct.pack('<BII', len(title), right - left, bottom - top) + title + g
text = base64.b64encode(lzma.compress(out, preset=9 | lzma.PRESET_EXTREME)).decode()
parts = [text[i:i + 4000] for i in range(0, len(text), 4000)]
for i, x in enumerate(parts[:10]):
    print('::notice title=sheet %d of %d::%s' % (i + 1, len(parts), x))
