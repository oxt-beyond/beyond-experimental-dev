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

"""The drawing diff (tools/ci/drawing_diff.py) for the web engine: the same
cases, made by two web runtimes in the same headless browser, compared in
the same way and as strictly.

  python3 tools/ci/drawing_diff_web.py run --runtime DIR --engine FILE --out DIR
      Makes a web standalone of tools/ci/drawing-diff.livecodescript with
      the runtime (a folder as tools/ci/web_check.py takes: the engine's
      .js, .wasm and .html, the standalone template and the startup
      template), deployed by the desktop development engine FILE, and
      opens it in Chromium. The script has no folder there that this can
      read, so it writes every line and every picture to the page's
      console ("DRAWING ..." lines), and this writes them into DIR as the
      desktop run does: metrics.txt, one <case>.png per case, log.txt.
      Such a folder is one drawing_diff.py's "compare" reads.

  python3 tools/ci/drawing_diff_web.py check --old DIR --new DIR --engine FILE --out DIR [--changed FILE]
      Runs the old runtime twice and the new runtime once, and compares,
      as drawing_diff.py's "check" does, which says when the old runtime
      runs more often than that, and what --changed is: here, the cases
      whose pictures were changed on purpose.

The web engine draws with its own copies of the drawing libraries (it does
not use the machine's fonts or the browser's canvas text), and the pictures
are the engine's own snapshots, not screenshots of the page, so what is
compared is what the engine drew. The fonts are the repository's, carried
in the standalone (drawing-fonts/), and the cases in the engine's default
font use the runtime's own.

Exit status as drawing_diff.py's: 0 the same, 1 different, 2 could not be
made. Needs the Python package playwright with its Chromium, as
web_check.py does.
"""

import argparse
import base64
import os
import re
import shutil
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import drawing_diff  # noqa: E402
import web_check  # noqa: E402
from drawing_diff import BROKEN, SAME, NotARun, log  # noqa: E402

CASE_NAME = re.compile(r'^[A-Za-z0-9][A-Za-z0-9._-]*$')
TITLE = 'Drawing diff'


def font_files(repo=drawing_diff.REPO):
    """(path in standalone.zip, file) of the fonts the script loads: in
    drawing-fonts/ of the standalone's resources, numbered so that the
    script, which loads them in the order of their names, loads them in
    the order of drawing_diff.FONTS, as the desktop run does."""
    paths = drawing_diff.font_list(repo).split('\n')
    return [('boot/standalone/drawing-fonts/%02d-%s' % (n, os.path.basename(path)), path)
            for n, path in enumerate(paths, 1)]


class Collected:
    """What the page's console said: the lines of log.txt and metrics.txt
    and the pictures, as they came."""

    def __init__(self):
        self.log = []
        self.metrics = []
        self.pictures = {}      # case: bytes
        self.problems = []      # lines that could not be read
        self.other = []         # what else the console and the page said
        self.crash = None
        self.last = time.time()

    def line(self, text):
        self.last = time.time()
        # the engine wrote UTF-8 and the page's console shows each byte as
        # a character: back to the text, where that is what it is
        try:
            text = text.encode('latin-1').decode('utf-8')
        except (UnicodeEncodeError, UnicodeDecodeError):
            pass
        if not text.startswith('DRAWING '):
            self.other.append(text)
            return
        words = text.split(' ', 2)
        kind = words[1] if len(words) > 1 else ''
        rest = words[2] if len(words) > 2 else ''
        if kind == 'LOG':
            self.log.append(rest)
        elif kind == 'M':
            self.metrics.append('M ' + rest)
        elif kind == 'PNG':
            case, _, data = rest.partition(' ')
            if not CASE_NAME.match(case):
                self.problems.append('a picture with the name %r' % case[:80])
                return
            if case in self.pictures:
                self.problems.append('the picture %s came twice' % case)
                return
            try:
                picture = base64.b64decode(data, validate=True)
            except ValueError:
                self.problems.append('the picture %s is not base64' % case)
                return
            if not picture.startswith(b'\x89PNG\r\n\x1a\n'):
                self.problems.append('the picture %s is not a PNG' % case)
                return
            self.pictures[case] = picture
        else:
            self.problems.append('a line that is none of LOG, M and PNG: %r' % text[:80])

    def finished(self):
        return any(x.startswith('DONE') or x.startswith('ERROR') for x in self.log)

    def write(self, out):
        """The folder of a run, as the desktop run's (emptied first)."""
        if os.path.isdir(out):
            shutil.rmtree(out)
        os.makedirs(out)
        lines = list(self.log)
        # what the script did not say itself: read_run refuses a log with
        # an ERROR line
        lines += ['ERROR ' + x for x in self.problems]
        if self.crash:
            lines.append('ERROR the engine stopped: ' + self.crash)
        with open(os.path.join(out, 'log.txt'), 'w', encoding='utf-8', newline='\n') as f:
            f.write(''.join(x + '\n' for x in lines))
        with open(os.path.join(out, 'metrics.txt'), 'w', encoding='utf-8', newline='\n') as f:
            f.write(''.join(x + '\n' for x in self.metrics))
        for case, picture in self.pictures.items():
            with open(os.path.join(out, case + '.png'), 'wb') as f:
                f.write(picture)
        with open(os.path.join(out, 'engine-output.txt'), 'w', encoding='utf-8', newline='\n') as f:
            f.write(''.join(x + '\n' for x in self.other))


def open_page(url, collected, timeout):
    """Opens the page and follows it until the script says DONE or ERROR,
    the engine stops, or it has said nothing for timeout seconds. Returns
    whether it finished."""
    try:
        from playwright.sync_api import sync_playwright
    except ImportError:
        raise RuntimeError('the Python package playwright is missing (pip install playwright, then '
                           'python3 -m playwright install chromium)')
    with sync_playwright() as p:
        browser = p.chromium.launch()
        try:
            page = browser.new_context(viewport={'width': 800, 'height': 600}).new_page()

            def on_page_error(error):
                text = str(error)
                collected.other.append('page error: ' + text)
                if 'RuntimeError' in text or 'Aborted(' in text or 'unreachable' in text:
                    collected.crash = text

            page.on('console', lambda msg: collected.line(msg.text))
            page.on('pageerror', on_page_error)
            page.on('dialog', lambda dialog: dialog.accept())
            page.goto(url)
            while not collected.finished() and not collected.crash:
                if time.time() - collected.last > timeout:
                    return False
                page.wait_for_timeout(50)
            # the lines still on their way
            page.wait_for_timeout(200)
            return True
        finally:
            browser.close()


def run_runtime(runtime, engine, out, work, timeout=300):
    """Runs the script in the web runtime, its results into the folder out
    (emptied first). Returns whether the page finished."""
    runtime = os.path.abspath(runtime)
    engine = os.path.abspath(engine)
    if not os.path.isfile(engine):
        raise RuntimeError('no development engine at %s' % engine)
    if os.path.isdir(work):
        shutil.rmtree(work)
    os.makedirs(work)
    try:
        version, js, wasm, html = web_check.runtime_files(runtime)
        # the stack of web_tests.py's kind: the script in a stack without
        # controls, which is all this needs (the script makes its own)
        startup = web_check.deploy(engine, runtime, version, work, timeout, kind='tests',
                                   script=drawing_diff.SCRIPT)
        site = os.path.join(work, 'site')
        web_check.make_standalone(runtime, js, wasm, html, startup, site, files=font_files(), title=TITLE)
    except web_check.CheckError as e:
        raise RuntimeError(str(e))
    server = web_check.make_server(site)
    collected = Collected()
    try:
        url = 'http://127.0.0.1:%d/%s.html' % (server.server_address[1], web_check.STACK_NAME)
        finished = open_page(url, collected, timeout)
    finally:
        server.shutdown()
        server.server_close()
    collected.write(os.path.abspath(out))
    return finished


def run_and_read(runtime, engine, out, work, timeout):
    if not run_runtime(runtime, engine, out, work, timeout):
        raise NotARun('the page of %s said nothing for %d seconds and had not finished (see %s)' % (
            runtime, timeout, os.path.join(out, 'engine-output.txt')))
    run = drawing_diff.read_run(out)
    for line in run[2]:
        log('  ' + line)
    return run


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    sub = ap.add_subparsers(dest='command')
    sub.required = True
    p = sub.add_parser('run', help='run the cases in one web runtime')
    p.add_argument('--runtime', required=True, help='the web runtime folder')
    p = sub.add_parser('check', help='run two web runtimes and compare them')
    p.add_argument('--old', required=True, help='the web runtime folder before the change')
    p.add_argument('--new', required=True, help='the web runtime folder after it')
    p.add_argument('--changed', metavar='FILE', help='the cases that were changed on purpose, and why')
    for p in sub.choices.values():
        p.add_argument('--engine', required=True, help='the desktop development engine to deploy with')
        p.add_argument('--out', required=True, help='the folder for the results')
        p.add_argument('--timeout', type=int, default=300,
                       help='seconds the page may say nothing (default: %(default)s)')
    args = ap.parse_args(argv)
    out = os.path.abspath(args.out)
    work = os.path.join(out, 'work')

    try:
        if args.command == 'run':
            metrics, pictures = run_and_read(args.runtime, args.engine, os.path.join(out, 'run'),
                                             work, args.timeout)[:2]
            log('%d cases, %d measurements, in %s' % (len(pictures), len(metrics), os.path.join(out, 'run')))
            return SAME
        return drawing_diff.check_engines(
            lambda runtime, folder: run_and_read(runtime, args.engine, folder, work, args.timeout), args.old, args.new,
            out, 'the old web runtime', 'the new web runtime', 'Drawing diff (web)',
            changed=drawing_diff.read_changed(args.changed) if args.changed else ())
    except (NotARun, RuntimeError) as e:
        log('The drawing diff could not be made: %s' % e)
        if os.environ.get('GITHUB_ACTIONS') == 'true':
            print('::error title=Drawing diff (web)::%s' % str(e).replace('\n', ' '))
        return BROKEN


if __name__ == '__main__':
    sys.exit(main())
