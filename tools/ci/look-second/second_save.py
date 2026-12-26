"""second_save.py REPO ENGINE OUT [JOBS]: is a stack that was read from a file saved as that file again?"""
import concurrent.futures
import difflib
import filecmp
import os
import re
import subprocess
import sys

repo, engine, out = sys.argv[1:4]
jobs = int(sys.argv[4]) if len(sys.argv) > 4 else 4
sys.path.insert(0, os.path.join(repo, 'tools', 'ci'))
import stack_compat as sc   # noqa

HERE = os.path.dirname(os.path.abspath(__file__))
SCRIPT = os.path.join(HERE, 'second-save.livecodescript')
FORMATS = 'default,2.4,2.7,5.5,7.0,8.0,8.1'
cmd = sc.command(sc.engine_in(engine))
os.makedirs(out, exist_ok=True)
stacks = [(p, os.path.join(repo, p)) for p in sc.repo_stacks(repo)]
made = os.path.join(out, 'made')
if not os.path.isdir(made):
    sc.make_stacks(cmd, made, 120)
stacks += [('made: ' + os.path.relpath(p, made), p) for p in sc.corpus_stacks(made)]


def one(number, name, path):
    folder = os.path.join(out, '%04d' % number)
    os.makedirs(folder, exist_ok=True)
    env = sc.environment(cmd, OXT_COMPAT_DUMPER=sc.DUMPER, OXT_FILE=path, OXT_FOLDER=folder, OXT_FORMATS=FORMATS)
    lines = []
    other = []
    try:
        p = subprocess.run(cmd + [SCRIPT], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, env=env, timeout=300,
                           cwd=folder)
        text = p.stdout.decode('utf-8', 'replace')
        said = sorted(set(re.sub(r'^SAID \S+ ', '', line) for line in text.splitlines() if line.startswith('SAID')))
        if 'DONE' not in text:
            lines.append('ended: ' + sc.ending(p))
        elif said:
            lines.append('said: ' + '; '.join(said)[:200])
    except subprocess.TimeoutExpired:
        lines.append('timed out')
    count = 0
    reads = 0
    for f in FORMATS.split(','):
        files = [os.path.join(folder, '%s-%d.livecode' % (f, n)) for n in (1, 2, 3)]
        for a, b in ((0, 1), (1, 2)):
            if os.path.isfile(files[a]) and os.path.isfile(files[b]):
                count += 1
                if not filecmp.cmp(files[a], files[b], shallow=False):
                    x, y = open(files[a], 'rb').read(), open(files[b], 'rb').read()
                    other.append('%s %d/%d (%d and %d bytes)' % (f, a + 1, b + 1, len(x), len(y)))
        texts = [os.path.join(folder, '%s-%d.txt' % (f, n)) for n in (1, 2, 3)]
        for a, b in ((0, 1), (1, 2)):
            if os.path.isfile(texts[a]) and os.path.isfile(texts[b]):
                reads += 1
                x, y = [open(texts[n], encoding='utf-8').read().split('\n') for n in (a, b)]
                if x != y:
                    lines.append('%s: what is read after save %d and %d differs:' % (f, a + 1, b + 1))
                    for line in list(difflib.unified_diff(x, y, lineterm='', n=0))[2:22]:
                        if not line.startswith('@@'):
                            lines.append('    ' + line[:200])
    subprocess.run(['rm', '-r', folder], check=False) if not lines else None
    return name, lines, count, reads, other


total = read = different = bytes_only = 0
with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
    for name, lines, count, reads, other in pool.map(lambda a: one(*a), [(i, n, p) for i, (n, p) in enumerate(stacks)]):
        total += count
        read += reads
        if any('differs' in line for line in lines):
            different += 1
        elif other:
            bytes_only += 1
        for line in lines:
            print('%s: %s' % (name, line))
print('%d stacks; %d pairs of files, %d of what is read from them; %d stacks read differently after another save, '
      '%d only have other bytes' % (len(stacks), total, read, different, bytes_only))
