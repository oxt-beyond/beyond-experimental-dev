#!/usr/bin/env python3
"""When an engine asks Windows for the default printer (temporary).

  python tools/ci/look/start.py NAME=ENGINE ...

For Windows' own printer and for one with another driver: how long each engine takes until
its script runs, and what of the printer's driver is in its process then, and after the
script has asked for the printerName.
"""
import csv
import io
import os
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import windows_print_check as wpc  # noqa: E402


def modules(pid):
    said = subprocess.run(['tasklist', '/m', '/fo', 'csv', '/fi', 'PID eq %d' % pid], stdout=subprocess.PIPE).stdout
    rows = list(csv.reader(io.StringIO(said.decode('mbcs', 'replace'))))
    return {x.strip().lower() for row in rows[1:] for x in row[-1].split(',')}


def wait_for(path, proc, seconds=90):
    end = time.time() + seconds
    while not os.path.isfile(path) or not os.path.getsize(path):
        if proc.poll() is not None or time.time() > end:
            return False
        time.sleep(0.02)
    return True


def start(name, engine):
    with tempfile.TemporaryDirectory() as out:
        begun = time.time()
        proc = subprocess.Popen([engine, os.path.join(HERE, 'start.livecodescript')], cwd=out,
                                env=dict(os.environ, OXT_LOOK_OUT=out.replace('\\', '/')))
        try:
            if not wait_for(os.path.join(out, 'started.txt'), proc):
                print('%s did not start' % name)
                return
            took = os.path.getmtime(os.path.join(out, 'started.txt')) - begun
            time.sleep(1)
            before = modules(proc.pid)
            open(os.path.join(out, 'go on'), 'w').close()
            if not wait_for(os.path.join(out, 'asked.txt'), proc):
                print('%s did not say its printer' % name)
                return
            time.sleep(0.5)
            after = modules(proc.pid)
            with open(os.path.join(out, 'asked.txt'), encoding='utf-8') as f:
                asked = f.read().split('\n')
            print('%s: its script runs after %.2f s; the printerName is %s, after %d ms' % (
                name, took, ascii(asked[2]), int(asked[1]) - int(asked[0])))
            print('  %d modules when it has started, %d after the printerName. New ones: %s' % (
                len(before), len(after), ', '.join(sorted(after - before)) or 'none'))
            print('  of printing, when it has started: %s' % (', '.join(sorted(
                x for x in before if any(y in x for y in ('print', 'spool', 'drv', 'unid', 'pscript', 'ps5', 'mxdw')))) or 'none'))
            open(os.path.join(out, 'end'), 'w').close()
            proc.wait(20)
        finally:
            if proc.poll() is None:
                proc.kill()
            proc.wait()
            sys.stdout.flush()


def main(args):
    engines = [x.split('=', 1) for x in args]
    was = wpc.default_printer()
    print('The default printer is %s' % ascii(was))
    wpc.add_printers()
    try:
        for printer in (was, wpc.POSTSCRIPT):
            wpc.default_printer(printer)
            print('\n===== the default printer is %s' % ascii(printer))
            for _ in range(2):
                for name, engine in engines:
                    start(name, os.path.abspath(engine))
    finally:
        wpc.default_printer(was)
        wpc.remove_printers()
    print('The default printer is %s again' % ascii(wpc.default_printer()))


if __name__ == '__main__':
    main(sys.argv[1:])
