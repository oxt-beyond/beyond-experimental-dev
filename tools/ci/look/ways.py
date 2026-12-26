#!/usr/bin/env python3
"""Temporary: in how many ways do engines print a card to a PDF?

  ways.py logs FOLDER CASE       the PDFs of a case that a run of the drawing diff left
  ways.py runs OUT N OLD NEW     runs each engine N times and tells the ways apart
"""
import base64
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import drawing_diff as dd


def show(name, path):
    with open(path, 'rb') as f:
        data = f.read()
    print('FILE %s %d %s' % (name, len(data), base64.b64encode(data).decode()))


def canon(path):
    with open(path, 'rb') as f:
        return repr(sorted(dd.read_pdf(f.read()).items()))


def drawing(path):
    with open(path, 'rb') as f:
        objects = dd.read_pdf(f.read())
    return b'\n'.join(body for n, (says, body) in sorted(objects.items())
                      if dd.pdf_part(objects, n).startswith('the drawing')).decode('latin-1')


def logs(folder, case):
    for root, _, files in sorted(os.walk(folder)):
        for name in sorted(files):
            if name in (case + '.pdf', case + '.old.pdf', case + '.new.pdf'):
                show(os.path.relpath(os.path.join(root, name), folder).replace(os.sep, '/'), os.path.join(root, name))


def runs(out, n, engines):
    made = []
    for i in range(n):
        for e, engine in enumerate(engines):
            name = '%s-%d' % ('old' if e == 0 else 'new', i + 1)
            run = dd.run_and_read(engine, os.path.join(out, name), 600)
            made.append((name, {case: canon(path) for case, path in run[3].items()}, run[3], run[0]))
    cases = sorted(set().union(*[m[1] for m in made]))
    varied = 0
    for case in cases:
        ways = []
        row = []
        for name, pdfs, paths, _ in made:
            if case not in pdfs:
                row.append('-')
                continue
            if pdfs[case] not in [w[0] for w in ways]:
                ways.append((pdfs[case], name, paths[case]))
            row.append('ABCDEFGHIJ'[[w[0] for w in ways].index(pdfs[case])])
        if len(ways) > 1:
            varied += 1
            print('WAYS %-34s old %s   new %s' % (case, ''.join(row[0::2]), ''.join(row[1::2])))
            for i, (_, name, path) in enumerate(ways):
                show('%s.%s' % (case, 'ABCDEFGHIJ'[i]), path)
    print('%d of %d cards in more than one way' % (varied, len(cases)))
    metrics = {}
    for name, _, _, m in made:
        for key, value in m.items():
            metrics.setdefault(key, {}).setdefault(value, []).append(name)
    for key, values in sorted(metrics.items()):
        if len(values) > 1:
            print('METRIC %s %s' % (' '.join(key), values))


def every(folder):
    """All PDFs of a run, as one packed file."""
    import io
    import tarfile
    data = io.BytesIO()
    with tarfile.open(fileobj=data, mode='w:xz') as tar:
        for name in sorted(os.listdir(folder)):
            if name.endswith('.pdf') or name.endswith('.txt'):
                tar.add(os.path.join(folder, name), name)
    print('FILE %s.tar.xz %d %s' % (os.path.basename(folder), len(data.getvalue()), base64.b64encode(data.getvalue()).decode()))


if sys.argv[1] == 'every':
    for folder in sys.argv[2:]:
        every(folder)
elif sys.argv[1] == 'logs':
    logs(sys.argv[2], sys.argv[3])
else:
    runs(sys.argv[2], int(sys.argv[3]), sys.argv[4:6])
