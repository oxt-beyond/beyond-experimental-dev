"""Temporary: how steady the PDFs of an old engine are with two versions of the
drawing diff's script, and what a new engine prints differently.

  drawing_look.py OLD NEW OUT [SCRIPT...]"""
import collections
import difflib
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import drawing_diff as d  # noqa: E402

sys.stdout.reconfigure(encoding='utf-8', errors='replace')
old, new, out = sys.argv[1:4]
seen = collections.Counter()


def drawing(path):
    objects = d.read_pdf(open(path, 'rb').read())
    return [body.decode('latin-1') for n, (_, body) in sorted(objects.items())
            if body is not None and d.pdf_part(objects, n).startswith('the drawing')]


def show(found, a, b, title, limit=40):
    print('== %s: %d difference(s)' % (title, len(found)), flush=True)
    for kind, case, text in found:
        print('  %s %s: %s' % (kind, case, text[:300]))
        if kind == 'pdf' and seen[case] < 3 and limit > 0:
            limit -= 1
            seen[case] += 1
            for x, y in zip(drawing(a[3][case]), drawing(b[3][case])):
                for line in list(difflib.unified_diff(x.split('\n'), y.split('\n'), lineterm='', n=2))[2:60]:
                    print('      ' + line[:200])


for script in sys.argv[4:]:
    seen.clear()
    d.SCRIPT = os.path.abspath(script)
    name = os.path.splitext(os.path.basename(script))[0]
    print('#### ' + script, flush=True)
    runs = []
    for i in range(6):
        runs.append(d.run_and_read(old, os.path.join(out, '%s-old-%d' % (name, i)), 300))
        if i:
            show(d.compare_runs(runs[0], runs[i]), runs[0], runs[i], '%s: run %d of the old engine against its first' % (name, i + 1))
    news = [d.run_and_read(new, os.path.join(out, '%s-new-%d' % (name, i)), 300) for i in range(2)]
    show(d.compare_runs(news[0], news[1]), news[0], news[1], '%s: the new engine twice' % name)
    seen.clear()
    show(d.compare_runs(runs[0], news[0]), runs[0], news[0], '%s: old and new' % name, 60)
