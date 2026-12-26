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

"""A card change as the screen shows it, on a stack with the Mac menu bar
hack: the forum's report of 2026-11-28 (neville, p=27062), a bug inherited
from LiveCode. On a Mac a stack whose menubar group is at the top of its
cards, with editMenus false, is shifted up by the group's height (its
vScroll), so that the group is out of view. "go to card" then did not
redraw the bottom of the window, as tall as the menu bar: it went on
showing the card before. MCStack::dirtyall handed dirtyrect() the visible
rect in stack coordinates, and dirtyrect() takes card coordinates and
shifts them up by the scroll (engine/src/stack2.cpp).

  python3 tools/ci/card_redraw_check.py --app OXT-Beyond.app --out DIR
      [--report-only]

Runs tools/ci/card-redraw-check.livecodescript as the development
engine's home stack (copied to <out>/tools/Startup.rev, REV_TOOLS_PATH
pointing there). The script opens such a stack, whose cards are black and
white in turn, changes card four ways, and after each says where the
window is and which colour it must be (a SHOT line in log.txt) and waits
for this script to look. Two areas of the window are taken from the
screen (screencapture -R): the bottom strip, as tall as the vScroll less a
margin, and the rest above it. Each is judged by its pixels: the card's
colour (ok), the other card's (old: not redrawn), or neither (mixed).

  opened    the stack as it opened: both areas must be ok, else the check
            cannot see the window or its bottom
  go        go card 2 (the report's)
  go-to-cd  go to cd 3, as the report wrote it
  locked    go card 4 with the screen locked
  back      go card 1, a card shown before

Exit status 0 when every area was ok, 1 when one was not, 2 when the check
itself could not run (no window seen, a vScroll too small to look at, a
script error). With --report-only, a fault found is reported and the exit
status is 0 (a release's run, whose fault is known). Only the Python 3
standard library is used.
"""

import argparse
import os
import shutil
import struct
import subprocess
import sys
import time
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import visual_effect_check as vec  # noqa: E402

SCRIPT = os.path.join(HERE, 'card-redraw-check.livecodescript')
# How far in from the window's left, right and top edges the pictures
# are taken, in points
INSET = 16
# How far in from each edge of the bottom strip (the vScroll's height)
MARGIN = 3
# The smallest vScroll the bottom strip can be looked at in
MIN_SCROLL = 2 * MARGIN + 4
# The share of an area's pixels that must be of a colour for it to be
# that colour
WHOLE = 0.97

OK, OLD, MIXED, UNKNOWN = 'ok', 'old', 'mixed', 'unknown'
OTHER = {'black': 'white', 'white': 'black'}
# The shot the check itself needs to be as expected to judge the others
CONTROL = 'opened'


def log(text=''):
    print(text)
    sys.stdout.flush()


# --------------------------------------------------------------- judging

def areas(rect, scroll):
    """The window's two areas to take from the screen, (x, y, width,
    height) in points: (above, bottom). None for the bottom when the
    vScroll is too small to look at."""
    left, top, right, bottom = rect
    inset = min(INSET, (right - left) // 4, (bottom - top) // 4)
    width = right - left - 2 * inset
    strip = None
    if scroll >= MIN_SCROLL:
        strip = (left + inset, bottom - scroll + MARGIN, width, scroll - 2 * MARGIN)
    above_bottom = bottom - max(scroll, inset)
    above = (left + inset, top + inset, width, max(1, above_bottom - top - inset - MARGIN))
    return above, strip


def judge_area(width, height, rows, colour, grid=16):
    """OK when nearly all of a grid of the picture's pixels are the
    colour, OLD when they are the other card's, otherwise MIXED."""
    if width < 1 or height < 1:
        return UNKNOWN
    counts = {}
    total = 0
    for gy in range(grid):
        y = min(height - 1, (2 * gy + 1) * height // (2 * grid))
        for gx in range(grid):
            x = min(width - 1, (2 * gx + 1) * width // (2 * grid))
            c = vec.colour_of(rows[y][x])
            counts[c] = counts.get(c, 0) + 1
            total += 1
    if counts.get(colour, 0) >= WHOLE * total:
        return OK
    if counts.get(OTHER.get(colour), 0) >= WHOLE * total:
        return OLD
    return MIXED


def verdict(shots, done, errors, report_only=False):
    """The exit status from the shots ((name, colour, above, bottom,
    detail) in the order taken), whether the script said DONE and its
    ERROR lines."""
    log('--- the card changes (the card\'s colour, then the area above the bottom strip and the strip)')
    by_name = {}
    for name, colour, above, bottom, detail in shots:
        by_name[name] = (above, bottom)
        log('%-9s %-6s above %-7s bottom %-7s %s' % (name, colour, above, bottom, detail))
    for line in errors:
        log('::error::the script: %s' % line)
    control = by_name.get(CONTROL)
    if control is None or control[0] != OK:
        log('::error::the card redraw check never saw the window (%s)'
            % (control[0] if control else 'no picture'))
        return 2
    if control[1] != OK:
        log('::error::the card redraw check cannot see the bottom of the window as it opened (%s):'
            ' no menu bar scroll, or a window it cannot read' % control[1])
        return 2
    if errors:
        return 2
    failed = []
    for name, colour, above, bottom, _ in shots:
        if name == CONTROL:
            continue
        if bottom != OK:
            failed.append('%s (the bottom strip %s)' % (name, bottom))
        elif above != OK:
            failed.append('%s (the card %s)' % (name, above))
    if not done:
        failed.append('(the script did not finish)')
    if failed:
        text = 'card changes not redrawn in the whole window: %s' % ', '.join(failed)
        if report_only:
            log('::warning::%s' % text)
            return 0
        log('::error::%s' % text)
        return 1
    log('Every card change was redrawn in the whole window.')
    return 0


# ---------------------------------------------------------------- looking

def look_mac(shots_dir, capture=vec.screencapture):
    """Takes the window's two areas from the screen: (above, bottom,
    detail, pictures)."""
    def judge(path, colour):
        try:
            with open(path, 'rb') as f:
                return judge_area(*vec.read_png(f.read()), colour=colour)
        except (OSError, ValueError, zlib.error, struct.error) as e:
            log('(%s: %s)' % (os.path.basename(path), e))
            return UNKNOWN

    def look(name, colour, rect, scroll):
        above_area, bottom_area = areas(rect, scroll)
        states = []
        pictures = []
        for part, area in (('above', above_area), ('bottom', bottom_area)):
            if area is None:
                states.append(UNKNOWN)
                continue
            path = os.path.join(shots_dir, '%s-%s.png' % (name, part))
            if capture(area, path):
                states.append(judge(path, colour))
                pictures.append(('%s-%s' % (name, part), path))
            else:
                states.append(UNKNOWN)
        detail = 'vScroll %d; bottom strip %s' % (scroll, ','.join(map(str, bottom_area)) if bottom_area else 'none')
        return states[0], states[1], detail, pictures
    return look


# -------------------------------------------------------------------- run

def run(args, look=None, env=None):
    out = os.path.abspath(args.out)
    if os.path.isdir(out):
        shutil.rmtree(out)
    work = os.path.join(out, 'work')
    shots_dir = os.path.join(out, 'shots')
    tools = os.path.join(out, 'tools')
    for folder in (work, shots_dir, tools):
        os.makedirs(folder)
    log_path = os.path.join(work, 'log.txt')
    shutil.copyfile(SCRIPT, os.path.join(tools, 'Startup.rev'))

    env = dict(os.environ if env is None else env)
    env['OXT_CR_DIR'] = work
    env['REV_TOOLS_PATH'] = tools
    command = [args.engine or vec.app_engine(args.app)]
    if look is None:
        look = look_mac(shots_dir)

    shots = []
    errors = []
    pictures = []
    done = False
    seen = 0
    status = 'did not finish in %d s' % args.timeout
    started = time.time()
    with open(os.path.join(out, 'engine-output.txt'), 'wb') as output:
        proc = subprocess.Popen(command, cwd=tools, env=env, stdout=output, stderr=subprocess.STDOUT)
        try:
            while time.time() - started < args.timeout:
                lines = vec.read_marks(log_path)
                # log.txt only grows (each line is appended), but a read
                # may find a line half written: seen never goes back
                for fields in lines[seen:]:
                    kind = fields[0]
                    if kind == 'SHOT' and len(fields) >= 5:
                        name, colour = fields[1], fields[2]
                        rect = vec.parse_rect(fields[3])
                        try:
                            scroll = int(fields[4])
                        except ValueError:
                            scroll = 0
                        if rect is None:
                            above, bottom, detail, taken = UNKNOWN, UNKNOWN, 'no rect (%s)' % fields[3], []
                        else:
                            above, bottom, detail, taken = look(name, colour, rect, scroll)
                        shots.append((name, colour, above, bottom, '%s; window at %s' % (detail, fields[3])))
                        pictures.extend(taken)
                        log('%6.1f s  %s: above %s, bottom %s (%s)' % (time.time() - started, name, above, bottom, colour))
                        open(os.path.join(work, 'go-' + name), 'w').close()
                    elif kind == 'ERROR':
                        errors.append(' '.join(fields[1:]))
                    elif kind == 'DONE':
                        done = True
                    else:
                        log('%6.1f s  %s' % (time.time() - started, ' '.join(fields)))
                seen = max(seen, len(lines))
                if proc.poll() is not None:
                    status = 'ended with exit status %d after %.0f s' % (proc.returncode, time.time() - started)
                    # the lines it wrote last
                    for fields in vec.read_marks(log_path)[seen:]:
                        if fields[0] == 'DONE':
                            done = True
                        elif fields[0] == 'ERROR':
                            errors.append(' '.join(fields[1:]))
                    break
                time.sleep(0.1)
        finally:
            if proc.poll() is None:
                proc.kill()
                try:
                    proc.wait(timeout=30)
                except subprocess.TimeoutExpired:
                    log('The engine did not end when killed')

    log('Engine: %s' % status)
    log('--- log.txt')
    for fields in vec.read_marks(log_path):
        log('\t'.join(fields))
    log('--- the engine\'s output (first 3000 bytes)')
    with open(os.path.join(out, 'engine-output.txt'), 'rb') as f:
        log(f.read(3000).decode('utf-8', 'replace'))
    for name, path in pictures:
        vec.print_image('%s/%s.png' % (os.path.basename(out), name), path)
    return verdict(shots, done, errors, args.report_only)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--app', help='OXT-Beyond.app')
    ap.add_argument('--engine', help='the engine to run, instead of the app\'s')
    ap.add_argument('--out', required=True, help='a folder for the run (emptied first)')
    ap.add_argument('--timeout', type=int, default=120, help='seconds for the whole run')
    ap.add_argument('--report-only', action='store_true',
                    help='report a fault found without failing (a release with a known fault)')
    args = ap.parse_args(argv)
    if not args.app and not args.engine:
        ap.error('--app or --engine is required')
    if sys.platform != 'darwin' and not args.engine:
        log('::error::the card redraw check takes the screen with screencapture, on macOS')
        return 2
    return run(args)


if __name__ == '__main__':
    sys.exit(main())
