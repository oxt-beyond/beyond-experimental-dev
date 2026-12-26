"""windows_print_check.py with an engine of before the changes: without the one job
that such an engine prints for ever, and with what its script has written."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import windows_print_check as wpc  # noqa: E402

sys.stdout.reconfigure(encoding='utf-8', errors='replace')
if '--old' in sys.argv:
    sys.argv.remove('--old')
    wpc.JOBS = tuple(x for x in wpc.JOBS if x['name'] != 'pages apart')
status = wpc.main(sys.argv[1:])
with open(os.path.join(sys.argv[sys.argv.index('--out') + 1], 'log.txt'), encoding='utf-8', errors='replace') as f:
    print(f.read())
sys.exit(status)
