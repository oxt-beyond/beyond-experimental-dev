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

"""Check on a Mac that a check box's and a radio button's label is level
with its box (micmac, openxtalk.org p=27436).

  python3 tools/ci/check_box_label_check.py --engine FILE [--out DIR]
      [--report-only] [--timeout SECONDS]

AppKit draws the box in the middle of the button (mac-theme-draw.mm); the engine
draws the label (OXTButton::placename, buttondraw.cpp). Mac labels are drawn 2
pixels above their centre, which suits a push button's bezel, and until
0.2.8-experimental.6 that took a check box's or radio button's label 2 to 3 pixels above
its box, at every text size (0.2.7 and 0.2.8 drew them the same, pixel for
pixel, on macOS 15 and 26). The engine, a standalone (Standalone-Community),
runs tools/ci/check-box-label-check.livecodescript, which makes the buttons
at text sizes 10 to 18 and two heights, and writes the rows of each box's
ink and its label's ink ("Label 13": capitals and digits, no descender).
The middle of the label must be within MAX_OFFSET pixels of the middle of
the box, for each check box and radio button. (A hilited one is left
out: made from script it is filled or bevelled up to its label, and its
box and label are where an unhilited one's are.) A push
button's rows are reported, not checked: its label keeps its 2 pixels.

Exit status 0 when every button passed (or with --report-only), 1
otherwise. The card's picture is written to --out as card.png.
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
SCRIPT = os.path.join(HERE, 'check-box-label-check.livecodescript')

# The label's middle may be this far from the box's (pixels). Level, the
# whole-pixel rows of the fixed engine give 0.5 to 1.5 (macOS 15, arm64);
# the old lift gave 2 to 3 at the same sizes (1.5 at size 18 in a
# button 18 pixels high, the one it let through).
MAX_OFFSET = 1.5

LINE = re.compile(r'^BTN (\S+) height=(\d+) box=(\d+),(\d+) label=(\d+),(\d+) ')


def log(msg=''):
    print(msg, flush=True)


def parse(text):
    """(name, box middle, label middle) for each button whose box and label
    were found; names whose were not"""
    found, missing = [], []
    for line in text.splitlines():
        if not line.startswith('BTN '):
            continue
        m = LINE.match(line)
        name = line.split()[1]
        if not m:
            missing.append(name)
            continue
        b0, b1, l0, l1 = (int(m.group(i)) for i in range(3, 7))
        found.append((name, (b0 + b1) / 2.0, (l0 + l1) / 2.0))
    return found, missing


def judge(text):
    """The failures: each a line of text"""
    failures = []
    found, missing = parse(text)
    for line in text.splitlines():
        if line.startswith('ERROR'):
            failures.append(line)
    if 'DONE' not in text.split():
        failures.append('the script did not finish')
    for name in missing:
        if '_standard_' not in name:
            failures.append('%s: no box or no label found' % name)
    checked = 0
    for name, box, label in found:
        if '_standard_' in name:
            continue
        checked += 1
        if abs(label - box) > MAX_OFFSET:
            failures.append('%s: the label\'s middle is %.1f pixels %s the box\'s'
                            % (name, abs(label - box), 'above' if label < box else 'below'))
    if checked == 0 and not failures:
        failures.append('no check box or radio button was measured')
    return failures


def run(engine, out, timeout):
    work = tempfile.mkdtemp(prefix='oxt-check-box-label-')
    env = dict(os.environ, OXT_CHECK_DIR=work)
    logfile = os.path.join(work, 'log.txt')
    proc = subprocess.Popen([engine, SCRIPT], cwd=work, env=env,
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    end = time.time() + timeout
    text = ''
    while time.time() < end:
        if os.path.exists(logfile):
            with open(logfile, encoding='utf-8', errors='replace') as f:
                text = f.read()
            if 'DONE' in text.split():
                break
        if proc.poll() is not None and 'DONE' not in text.split():
            time.sleep(1)
            if os.path.exists(logfile):
                with open(logfile, encoding='utf-8', errors='replace') as f:
                    text = f.read()
            break
        time.sleep(0.5)
    try:
        proc.wait(10)
    except subprocess.TimeoutExpired:
        proc.kill()
    if out:
        os.makedirs(out, exist_ok=True)
        for name in ('card.png', 'log.txt'):
            if os.path.exists(os.path.join(work, name)):
                shutil.copy(os.path.join(work, name), os.path.join(out, name))
    shutil.rmtree(work, ignore_errors=True)
    return text


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--engine', required=True, help='the standalone engine (its executable)')
    ap.add_argument('--out', help='a folder for card.png and log.txt')
    ap.add_argument('--report-only', action='store_true')
    ap.add_argument('--timeout', type=float, default=120)
    args = ap.parse_args()

    # The engine runs in a folder of its own, so a relative path is made whole
    text = run(os.path.abspath(args.engine), args.out, args.timeout)
    failures = judge(text)
    for line in text.splitlines():
        # the columns only where a button's box or label was not found
        log(line if ' box= ' in line or ' label= ' in line else line.split(' cols=')[0])
    for f in failures:
        if os.environ.get('GITHUB_ACTIONS') and not args.report_only:
            log('::error::check box labels: %s' % f)
        else:
            log('FAIL: %s' % f)
    if not failures:
        log('Every check box and radio button label is level with its box.')
    return 0 if (args.report_only or not failures) else 1


if __name__ == '__main__':
    sys.exit(main())
