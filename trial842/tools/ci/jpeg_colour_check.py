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

"""JPEGs with an embedded colour profile as an image shows them: the
forum's report of 2026-11-30 (Skids, p=27113). On a Mac a JPEG that sips
made from a DNG, which carries a ROMM RGB (ProPhoto) profile, showed a
colour cast: greens yellow, the sky violet. The colour transform handed
CoreGraphics the engine's pixels (RGBA, bytes R, G, B, A) described as
bytes B, G, R, x, so the profile was applied to red as if it were blue
and to blue as if it were red (engine/src/mac-color.mm). An sRGB profile
does next to nothing to any channel, which hid it; a wide-gamut one does
not. Linux's LittleCMS transform had the same mistake (TYPE_BGRA_8,
engine/src/lnxcolor.cpp); Windows's described its pixels as they are.

  python3 tools/ci/jpeg_colour_check.py --app OXT-Beyond.app --out DIR
  python3 tools/ci/jpeg_colour_check.py --engine standalone --out DIR
      [--report-only] [--require-cms]

Runs tools/ci/jpeg-colour-check.livecodescript: on a Mac as the
development engine's home stack (copied to <out>/tools/Startup.rev,
REV_TOOLS_PATH pointing there), on Linux as the standalone engine's stack
on an Xvfb screen of its own. With -ui the engine has no colour
management, so the engine tests of tests/lcs cannot see this. The script
loads the JPEGs of tests/lcs-input-files/colour (made by make-jpegs.py
there: four flat patches each, the same in every file, only the profile
differing) into images and writes the middle pixel of each patch as the
imageData has it. Each file is judged:

  untagged.jpg  no profile: the values written (the control)
  srgb.jpg      lcms's sRGB profile: the same as untagged.jpg, within
                one step, as before the fix (ordinary JPEGs are unchanged)
  romm-v4.jpg   ROMM RGB, an ICC v4 profile with 'para' curves as sips
                writes: within TOLERANCE of what LittleCMS makes of it in
                sRGB
  p3.jpg        Display P3 primaries, gamma 2.2: the same

A profiled file whose pixels are the values written was not colour
managed at all: on Linux that is a machine without liblcms2 (the engine
loads it if it is there), reported and passed unless --require-cms.

Exit status 0 when every file was as expected, 1 when one was not, 2
when the check itself could not run (a file not read, a script error).
With --report-only, a fault found is reported and the exit status is 0
(a release's run, whose fault is known). Only the Python 3 standard
library is used.
"""

import argparse
import os
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import visual_effect_check as vec  # noqa: E402
from window_opacity_check import start_xvfb  # noqa: E402

SCRIPT = os.path.join(HERE, 'jpeg-colour-check.livecodescript')
INPUT = os.path.normpath(os.path.join(HERE, '..', '..', 'tests', 'lcs-input-files', 'colour'))

# What make-jpegs.py printed: the values each patch decodes to, then what
# LittleCMS makes of them in sRGB, and what the engine showed before
# 2026-11-30 with red and blue exchanged around the transform
WRITTEN = [(151, 100, 81), (101, 130, 86), (94, 105, 150), (128, 128, 128)]
EXPECTED = {
    'romm-v4.jpg': [(206, 104, 95), (99, 154, 96), (76, 126, 172), (146, 146, 146)],
    'p3.jpg': [(161, 97, 76), (93, 132, 80), (91, 106, 155), (129, 129, 129)],
}
SWAPPED = {
    'romm-v4.jpg': [(174, 123, 12), (115, 156, 30), (111, 112, 201), (146, 146, 146)],
    'p3.jpg': [(157, 101, 75), (99, 133, 70), (91, 103, 160), (129, 129, 129)],
}
FILES = ['romm-v4.jpg', 'p3.jpg', 'srgb.jpg', 'untagged.jpg']
# How far a channel may be from LittleCMS's value: CoreGraphics and
# LittleCMS round, and interpolate curves, a little differently. The
# fault is 20 to 70 steps off on ROMM's patches.
TOLERANCE = 6
# How far the untagged and sRGB pixels may be from the values written
NEAR = 1


def log(text=''):
    print(text)
    sys.stdout.flush()


def fmt(p):
    return ','.join(str(c) for c in p)


def distance(a, b):
    return max(abs(x - y) for x, y in zip(a, b))


def parse_pixels(lines):
    """{file: [rgb of patch 1..4]} from the PIXEL lines."""
    pixels = {}
    for fields in lines:
        if fields[0] != 'PIXEL' or len(fields) < 4:
            continue
        try:
            patch = int(fields[2])
            rgb = tuple(int(c) for c in fields[3].split(','))
        except ValueError:
            continue
        if len(rgb) != 3 or not 1 <= patch <= len(WRITTEN):
            continue
        pixels.setdefault(fields[1], [None] * len(WRITTEN))[patch - 1] = rgb
    return pixels


def judge(pixels):
    """[(file, state, detail)]: state 'ok', 'fault', 'unmanaged' or
    'missing'."""
    results = []
    for name in FILES:
        got = pixels.get(name)
        if got is None or None in got:
            results.append((name, 'missing', 'no pixels'))
            continue
        shown = ' '.join(fmt(p) for p in got)
        if name == 'untagged.jpg':
            off = max(distance(g, w) for g, w in zip(got, WRITTEN))
            results.append((name, 'ok' if off <= NEAR else 'fault', '%s (written %s)' % (shown, ' '.join(fmt(p) for p in WRITTEN))))
            continue
        if name == 'srgb.jpg':
            plain = pixels.get('untagged.jpg')
            if plain is None or None in plain:
                results.append((name, 'missing', 'no untagged pixels to compare with'))
                continue
            off = max(distance(g, w) for g, w in zip(got, plain))
            results.append((name, 'ok' if off <= NEAR else 'fault',
                            '%s (untagged %s)' % (shown, ' '.join(fmt(p) for p in plain))))
            continue
        expected = EXPECTED[name]
        off = max(distance(g, e) for g, e in zip(got, expected))
        if off <= TOLERANCE:
            results.append((name, 'ok', '%s (in sRGB %s)' % (shown, ' '.join(fmt(p) for p in expected))))
        elif max(distance(g, w) for g, w in zip(got, WRITTEN)) <= NEAR:
            results.append((name, 'unmanaged', '%s: the values written, no colour transform' % shown))
        else:
            why = ''
            if max(distance(g, s) for g, s in zip(got, SWAPPED[name])) <= TOLERANCE:
                why = '; red and blue exchanged around the transform (the 2026-11-30 fault)'
            results.append((name, 'fault', '%s, %d steps from %s%s'
                            % (shown, off, ' '.join(fmt(p) for p in expected), why)))
    return results


def verdict(results, done, errors, report_only=False, require_cms=False):
    log('--- the JPEGs (the middle pixel of each patch, red,green,blue)')
    for name, state, detail in results:
        log('%-13s %-9s %s' % (name, state, detail))
    for line in errors:
        log('::error::the script: %s' % line)
    if errors or any(state == 'missing' for _, state, _ in results):
        log('::error::the JPEG colour check could not read every file')
        return 2
    if not done:
        log('::error::the JPEG colour check\'s script did not finish')
        return 2
    faults = [name for name, state, _ in results if state == 'fault']
    unmanaged = [name for name, state, _ in results if state == 'unmanaged']
    if unmanaged and (require_cms or sys.platform == 'darwin'):
        faults += ['%s (not colour managed)' % n for n in unmanaged]
    elif unmanaged:
        log('::notice::no colour management on this machine (liblcms2 not loaded): %s shown as written'
            % ', '.join(unmanaged))
    if faults:
        text = 'JPEGs with a colour profile shown wrongly: %s' % ', '.join(faults)
        if report_only:
            log('::warning::%s' % text)
            return 0
        log('::error::%s' % text)
        return 1
    log('Every JPEG was shown as its profile says.')
    return 0


def run(args, env=None):
    out = os.path.abspath(args.out)
    if os.path.isdir(out):
        shutil.rmtree(out)
    work = os.path.join(out, 'work')
    os.makedirs(work)
    log_path = os.path.join(work, 'log.txt')

    env = dict(os.environ if env is None else env)
    env['OXT_JC_DIR'] = work
    env['OXT_JC_INPUT'] = args.input
    xvfb = None
    if args.app:
        tools = os.path.join(out, 'tools')
        os.makedirs(tools)
        shutil.copyfile(SCRIPT, os.path.join(tools, 'Startup.rev'))
        env['REV_TOOLS_PATH'] = tools
        command = [args.engine or vec.app_engine(args.app)]
        cwd = tools
    else:
        command = [args.engine, SCRIPT]
        cwd = work
    if sys.platform.startswith('linux') and 'OXT_JC_NO_XVFB' not in env:
        xvfb, display = start_xvfb()
        if xvfb is None:
            log('::error::Xvfb did not start')
            return 2
        env['DISPLAY'] = display
        log('Xvfb on %s' % display)

    status = 'did not finish in %d s' % args.timeout
    started = time.time()
    try:
        with open(os.path.join(out, 'engine-output.txt'), 'wb') as output:
            proc = subprocess.Popen(command, cwd=cwd, env=env, stdout=output, stderr=subprocess.STDOUT)
            try:
                while time.time() - started < args.timeout:
                    if proc.poll() is not None:
                        status = 'ended with exit status %d after %.0f s' % (proc.returncode, time.time() - started)
                        break
                    time.sleep(0.2)
            finally:
                if proc.poll() is None:
                    proc.kill()
                    try:
                        proc.wait(timeout=30)
                    except subprocess.TimeoutExpired:
                        log('The engine did not end when killed')
    finally:
        if xvfb is not None:
            xvfb.kill()

    lines = vec.read_marks(log_path)
    log('Engine: %s' % status)
    log('--- log.txt')
    for fields in lines:
        log('\t'.join(fields))
    log('--- the engine\'s output (first 3000 bytes)')
    with open(os.path.join(out, 'engine-output.txt'), 'rb') as f:
        log(f.read(3000).decode('utf-8', 'replace'))
    done = any(fields[0] == 'DONE' for fields in lines)
    errors = [' '.join(fields[1:]) for fields in lines if fields[0] == 'ERROR']
    return verdict(judge(parse_pixels(lines)), done, errors, args.report_only, args.require_cms)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--app', help='OXT-Beyond.app (a Mac)')
    ap.add_argument('--engine', help='the standalone engine (Linux), or the engine to run instead of the app\'s')
    ap.add_argument('--out', required=True, help='a folder for the run (emptied first)')
    ap.add_argument('--input', default=INPUT, help='the folder of the JPEGs (tests/lcs-input-files/colour)')
    ap.add_argument('--timeout', type=int, default=120, help='seconds for the whole run')
    ap.add_argument('--report-only', action='store_true',
                    help='report a fault found without failing (a release with a known fault)')
    ap.add_argument('--require-cms', action='store_true',
                    help='fail, not pass, when the engine did no colour management (Linux without liblcms2)')
    args = ap.parse_args(argv)
    if not args.app and not args.engine:
        ap.error('--app or --engine is required')
    args.input = os.path.abspath(args.input)
    if sys.platform == 'darwin':
        if not args.app:
            ap.error('on a Mac the check runs the app (--app)')
    elif sys.platform.startswith('linux'):
        if args.app:
            ap.error('on Linux the check runs the standalone engine (--engine)')
        if shutil.which('Xvfb') is None:
            log('::error::the JPEG colour check needs Xvfb')
            return 2
    else:
        log('::error::the JPEG colour check runs on a Mac and on Linux')
        return 2
    return run(args)


if __name__ == '__main__':
    sys.exit(main())
