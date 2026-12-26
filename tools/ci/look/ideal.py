"""The cards of the drawing diff from "Microsoft Print to PDF", with two engines, as
lines of the log: ideal.py OLD NEW OUT."""
import base64
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import drawing_diff  # noqa: E402

old, new, out = [os.path.abspath(x) for x in sys.argv[1:4]]
for name, engine in (('before', old), ('after', new)):
    folder = os.path.join(out, name)
    pages = drawing_diff.run_and_read_printed(engine, folder, 200, 'Microsoft Print to PDF')
    print('%s: %d pages' % (name, len(pages)))
    for file in ('log.txt', 'printed-ideal.pdf', 'printed.pdf'):
        with open(os.path.join(folder, file), 'rb') as f:
            data = f.read()
        print('%s/%s: %d bytes' % (name, file, len(data)))
        text = base64.b64encode(data).decode()
        for i in range(0, len(text), 8000):
            print('FILE pages-%s/%s %d %s' % (name, file, i // 8000, text[i:i + 8000]))
        sys.stdout.flush()
