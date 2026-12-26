#!/usr/bin/env python3
# Copyright (C) 2026 OXT-Beyond contributors.
#
# This file is part of OXT-Beyond.
#
# OXT-Beyond is free software; you can redistribute it and/or modify it under
# the terms of the GNU General Public License v3 as published by the Free
# Software Foundation.
#
# OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
# WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
# FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
# details.
#
# You should have received a copy of the GNU General Public License
# along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.

"""Check on Linux that a script prints to a printer, and that the print dialogs
start with what it has set and give it what is chosen in them.

  python3 tools/ci/linux_print_check.py --engine FILE [--log FILE]

--engine is a standalone engine: a build output's standalone-community, or a
package's Runtime/Linux/<arch>/Standalone. It runs on an Xvfb screen of its own.

The engine's own tests of printing to a printer, with stand-ins for lp and lpstat
(tests/lcs/core/printing/linux-printer.livecodescript), print only where there is
a screen: they run here, one after the other.

"answer printer" and "answer page setup" open GTK's own dialogs. The engine runs
tools/ci/linux-print-check.livecodescript, the one printer is GTK's "Print to
File", and this script answers each dialog three times with the keyboard: as it
is, with something changed, and with Cancel. Then

  * the dialogs start with what the script has set: the printer, the pages, the
    paper and its direction. They started with GTK's defaults, and gave those
    back to the script;
  * what is chosen in them is what the script has afterwards;
  * Cancel changes nothing;
  * the cards that are printed after that are in the file: those of the pages
    that were set.

Needs Xvfb, xdotool and openbox (a window manager, for the keyboard). Exit status
0 when every check passed, 1 otherwise.
"""

import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from grab_menu_check import read_lines, start_xvfb, x  # noqa: E402
from run_engine_tests import analyse_tap, lcs_tests, outcome_of, run_test_process  # noqa: E402

SCRIPT = os.path.join(HERE, 'linux-print-check.livecodescript')
TESTS = os.path.join(os.path.dirname(os.path.dirname(HERE)), 'tests')
PRINTER_TESTS = 'lcs/core/printing/linux-printer.livecodescript'
PDF_LIBRARY = 'revpdfprinter.so'
# The keys that answer each dialog, in the order that the script opens them:
# Print, All Pages and Print, Cancel, and Apply, Portrait and Apply, Cancel
KEYS = (['alt+p'], ['alt+a', 'alt+p'], ['Escape'], ['alt+a'], ['alt+o', 'alt+a'], ['Escape'])
# What the script has after each: the result, and the settings but for the file
ANSWERS = (
    ('the print dialog starts with the pages that the script has set', '[] 2-3|2|file:'),
    ('the pages chosen in it are what the script has', '[] all|2|file:'),
    ('Cancel in it changes nothing', '[Cancel] all|2|file:'),
    ('the page setup dialog starts with the paper that the script has set', '[] 595,842|landscape'),
    ('the direction chosen in it is what the script has', '[] 595,842|portrait'),
    ('Cancel in it changes nothing', '[Cancel] 595,842|portrait'))
# No printer of this computer: only "Print to File", in GTK 2 and in GTK 3
SETTINGS = (('.gtkrc-2.0', 'gtk-print-backends = "file"\n'),
            ('.config/gtk-3.0/settings.ini', '[Settings]\ngtk-print-backends=file\n'))


def log(msg=''):
    print(msg, flush=True)


def answers(lines):
    """What the ANSWER lines say, without the path of the file."""
    return [re.sub(r'\|file:.*', '|file:', line[len('ANSWER '):]) for line in lines if line.startswith('ANSWER ')]


def verdict(lines, pages):
    """The checks of what the script wrote, as (ok, what, detail). pages: how many
    there are in the file that was printed, or None without one."""
    results = []
    for i, (what, expected) in enumerate(ANSWERS):
        got = answers(lines)[i:i + 1]
        results.append((got == [expected], what, 'it is %s, not %s' % (got[0] if got else 'not answered', expected)))
    printed = [line for line in lines if line.startswith('PRINTED ')]
    results.append((bool(printed) and printed[0].startswith('PRINTED [] ') and pages == 2,
                    'two pages of the four are printed to the file', '%s, and %s pages' % (printed[:1], pages)))
    return results


def with_pdf_library(engine, work):
    """The engine, or a copy of it in work: with the library that it prints with
    beside it, where a standalone has it. (A package has it in Support.)"""
    folder = os.path.dirname(engine)
    if os.path.isfile(os.path.join(folder, PDF_LIBRARY)):
        return engine
    library = os.path.join(folder, 'Support', PDF_LIBRARY)
    if not os.path.isfile(library):
        raise RuntimeError('%s cannot print to a file: there is no %s beside it or in Support' % (engine, PDF_LIBRARY))
    copy = os.path.join(work, 'engine')
    os.makedirs(copy)
    for path in (engine, library):
        shutil.copy2(path, copy)
    return os.path.join(copy, os.path.basename(engine))


def printer_tests(engine, env):
    """The engine's tests of printing to a printer, as (ok, what, detail)."""
    path = os.path.join(TESTS, *PRINTER_TESTS.split('/'))
    results = []
    for test_file, name, ident in lcs_tests(os.path.dirname(path), None):
        if test_file != path:
            continue
        command = [engine, os.path.join(TESTS, '_testrunner.livecodescript'), 'invoke', path, name]
        text = run_test_process(command, TESTS, env, 60)[1]
        # (one that skips itself has printed nothing)
        results.append((outcome_of(analyse_tap(text)[0], text) == 'pass', ident,
                        ' | '.join(line for line in text.splitlines() if not line.startswith('ok - '))[-1000:]))
    return results


def answer(env, lines_file, proc):
    """Answers the dialogs of the script as they open."""
    for number, keys in enumerate(KEYS, 1):
        deadline = time.time() + 20
        window = ''
        while time.time() < deadline and proc.poll() is None and not window:
            opened = [line for line in read_lines(lines_file) if line.startswith('DIALOG ')]
            if len(opened) == number:
                window = x(['xdotool', 'search', '--onlyvisible', '--name', '^%s$' % opened[-1][len('DIALOG '):]], env)
            time.sleep(0.1)
        if not re.match(r'\d+$', window):
            return
        # (GTK looks for the printers when the dialog is there already)
        time.sleep(0.6)
        x(['xdotool', 'windowactivate', '--sync', window], env)
        for key in keys:
            x(['xdotool', 'key', key], env)
            time.sleep(0.2)
        while time.time() < deadline and proc.poll() is None and len(answers(read_lines(lines_file))) < number:
            time.sleep(0.1)


def run(engine):
    work = tempfile.mkdtemp(prefix='oxt-print-check-')
    lines_file = os.path.join(work, 'lines.txt')
    home = os.path.join(work, 'home')
    procs = []
    try:
        for path, text in SETTINGS:
            path = os.path.join(home, path)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, 'w', encoding='utf-8') as f:
                f.write(text)
        engine = with_pdf_library(engine, work)
        xvfb, display = start_xvfb()
        procs.append(xvfb)
        env = dict((name, os.environ[name]) for name in ('PATH', 'LD_LIBRARY_PATH') if name in os.environ)
        env.update(DISPLAY=display, HOME=home, LANG='C.UTF-8', OXT_LINUX_PRINT_CHECK_LOG=lines_file)
        procs.append(subprocess.Popen(['openbox'], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL))
        time.sleep(0.5)
        with open(os.path.join(work, 'stderr.txt'), 'wb') as err:
            proc = subprocess.Popen([engine, SCRIPT], env=env, cwd=work, stdout=subprocess.DEVNULL, stderr=err)
        procs.append(proc)
        answer(env, lines_file, proc)

        # (the engine writes READY after the last answer)
        deadline = time.time() + 5
        while time.time() < deadline and proc.poll() is None and 'READY' not in read_lines(lines_file):
            time.sleep(0.05)
        lines = read_lines(lines_file)
        pages = None
        for line in lines:
            m = re.match(r'PRINTED \[.*\] (/.*)$', line)
            if m and os.path.isfile(m.group(1)):
                with open(m.group(1), 'rb') as f:
                    pages = len(re.findall(rb'/Type */Page\b', f.read()))
        with open(os.path.join(work, 'stderr.txt'), encoding='utf-8', errors='replace') as f:
            said = f.read().strip().replace('\n', ' | ')
        return verdict(lines, pages) + [
            (proc.poll() is None and 'READY' in lines, 'the engine runs on after them',
             'its lines were %s (exit code %s), and it said: %s' % (lines, proc.poll(), said[-2000:]))
        ] + printer_tests(engine, env)
    except RuntimeError as e:
        return [(False, 'the run', str(e))]
    finally:
        for proc in reversed(procs):
            if proc.poll() is None:
                proc.kill()
                proc.wait()
        shutil.rmtree(work, ignore_errors=True)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--engine', required=True, help='the standalone engine to run')
    ap.add_argument('--log', help='write the results to this file too')
    args = ap.parse_args(argv)

    if not sys.platform.startswith('linux'):
        log('This check is for Linux only')
        return 0
    missing = [tool for tool in ('Xvfb', 'xdotool', 'openbox') if shutil.which(tool) is None]
    if missing:
        log('FAIL missing: %s' % ', '.join(missing))
        return 1
    results = run(os.path.abspath(args.engine))
    lines = ['%s %s%s' % ('PASS' if ok else 'FAIL', what, (': ' + detail) if detail and not ok else '')
             for ok, what, detail in results]
    failed = [r for r in results if not r[0]]
    lines.append('%d of %d checks passed' % (len(results) - len(failed), len(results)))
    text = '\n'.join(lines)
    log(text)
    if args.log:
        os.makedirs(os.path.dirname(os.path.abspath(args.log)), exist_ok=True)
        with open(args.log, 'w', encoding='utf-8') as f:
            f.write(text + '\n')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
