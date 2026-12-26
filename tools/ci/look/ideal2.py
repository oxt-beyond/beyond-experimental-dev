"""ideal2.py OLD NEW OUT FONT: pages of ideal2.livecodescript, in more than one order."""
import os
import subprocess
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import drawing_diff  # noqa: E402
import windows_print_check  # noqa: E402

old, new, out, font = [os.path.abspath(x) for x in sys.argv[1:5]]
sys.stdout.reconfigure(encoding='utf-8', errors='replace')
script = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'ideal2.livecodescript').replace('\\', '/')
for number, jobs in enumerate(('ideal', 'plain,ideal', 'ideal,ideal', 'ideal,plain,ideal')):
    for name, engine in (('before', old), ('after', new)):
        folder = os.path.join(out, '%s-%d' % (name, number))
        os.makedirs(folder, exist_ok=True)
        try:
            subprocess.run([engine, script], env=dict(os.environ, LOOK_OUT=folder.replace('\\', '/'), LOOK_JOBS=jobs,
                                                      LOOK_FONT=font.replace('\\', '/')), timeout=60)
        except subprocess.TimeoutExpired:
            print('it did not end')
        log = os.path.join(folder, 'log.txt')
        print('== %s, %s: %s' % (name, jobs, open(log).read().replace('\n', '; ') if os.path.exists(log) else 'no log'))
        for i, job in enumerate(jobs.split(',')):
            pdf = os.path.join(folder, '%d-%s.pdf' % (i + 1, job))
            drawing_diff.wait_for_file(pdf, 20)
            try:
                with open(pdf, 'rb') as f:
                    _, pages = windows_print_check.read_pages(f.read())
            except OSError as e:
                print('   ', e)
                continue
            for y in sorted({round(x[3], 1) for x in pages[0]['letters']}):
                here = sorted((x[1], x[0], x[4]) for x in pages[0]['letters'] if round(x[3], 1) == y)
                print('    %d %-5s y %6.1f: %s  sizes %s' % (i + 1, job, y, ' '.join('%s@%.2f' % (ascii(x[1])[1:-1], x[0]) for x in here),
                                                              sorted({round(x[2], 2) for x in here})))
