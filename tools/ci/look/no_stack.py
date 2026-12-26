"""no_stack.py ENGINE: the part of the dark switch check (tools/ci/dark_switch_check.py) that starts an engine
without a stack, three times. Ends with 1 when the engine doesn't go on saying that it has none."""
import os
import shutil
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import dark_switch_check

engine = os.path.abspath(sys.argv[1])
work = tempfile.mkdtemp(prefix='oxt-no-stack-')
lines, problems = [], []


def check(name, what, ok, detail):
    lines.append('%s %s: %s (%s)' % ('PASS' if ok else 'FAIL', name, what, detail))
    if not ok:
        problems.append(lines[-1][5:])


w = dark_switch_check.Windows()
try:
    for i in range(3):
        dark_switch_check.without_a_stack(w, engine, work, 60, lines, problems, check)
finally:
    w.restore()
    shutil.rmtree(work, ignore_errors=True)
print('\n'.join(lines + ['PROBLEM ' + x for x in problems]))
sys.exit(1 if problems else 0)
