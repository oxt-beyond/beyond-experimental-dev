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

"""Check on Windows and on a Mac that a card prints the same page in the
dark appearance as in the light one, that the screen stays as it was, and that
Windows' check marks and arrows are as large on the page as on the screen.

  python tools/ci/print_appearance_check.py (--install DIR | --package FILE)
      [--platform P] [--scale PERCENT] [--out DIR] [--log FILE]
      [--timeout SECONDS]

The layout's standalone runtime is copied to a folder of its own
(media_check.stage_runtime), with the library that writes PDFs beside the
engine as in a built standalone, and runs
tools/ci/print-appearance-check.livecodescript twice: with the system set to
the dark appearance and to the light one, as a user sets it (ui_tour.py's
set_windows and set_mac), which is put back at the end. The script makes a
card with a control of each kind, none with a colour of its own but one
white field, and prints it in the two ways an engine prints: to a PDF that
revpdfprinter writes ("open printing to pdf"), and with the system's own
printing into a file ("Microsoft Print to PDF" on Windows, where that
printer is there, and a Mac's print job). Then:

  1. the engine was in the appearance that was set: the systemAppearance,
     and the card's ground and a field's words, dark and light or the other
     way round (else the check could not tell anything);
  2. printing left the screen as it was: the same three, and the same
     snapshot of the card but for a few pixels, before and after it, and no
     systemAppearanceChanged message;
  3. the card was printed: a PDF with its words in it;
  4. each page of the dark appearance is the light one's, to the last byte
     but for the time the PDF was made and its ID;
  5. on Windows, what the theme has a picture of (a check box, a radio
     button, the arrows of menus and scrollbars, a slider's knob) is as large
     on the page as on the screen, which a second snapshot shows in the
     screen's pixels. It is measured in the light appearance, on the page
     that revpdfprinter wrote, whose pictures can be read; the engine draws
     them in the same way for the other;
  6. and on the screen the arrows of menus are Windows' own, and not such as
     were made larger or smaller for their place: they are the same in a
     third snapshot, a fifth larger, for which that is not done yet;
  7. and all of them are as large on the page of an engine that has no window
     (-ui): on Windows the script is run a third time for it.

With --scale, on Windows, the main screen is set to that scale for the time
(windows_screen.py), and the engine draws in its pixels, as the IDE does and a
standalone built with the Hi-DPI setting. Windows has other pictures there,
and enlarges some of them for a page by itself.

Up to OXT-Beyond 0.2.10 a card printed on a dark Windows computer came out
as the screen shows it, a page of 32,32,32 with white words. On a dark Mac
the card was white already, but the words on it were white too: labels and
the names of buttons were gone from the page, and fields, lists and tabs
were nearly black. Measured with this check's first form on 0.2.10, on
Windows Server 2022 and macOS 15 (2026-12-26). LiveCode has no dark
appearance on Windows and prints such a card light. The engine now draws a
page in the light appearance whatever the system's is (MCPrinter::DoPrint,
engine/src/printer.cpp).

The theme's pictures were a quarter of their size on a page, a check box 3
points instead of 13: a page is drawn at four times the card's size, and
Windows leaves them as small as on the screen (MCThemeDraw,
engine/src/w32theme.cpp, whose code for this came from LiveCode). At 125
percent and more that was so for the arrows alone.

Windows and macOS only (elsewhere it reports that and exits 0: on Linux a
dark desktop's colours are its GTK theme's, on a page too, as in LiveCode).
--out keeps the pages and the snapshots. Exit status 0 when every check
passed, 1 otherwise. Under GitHub Actions failures are annotations and the
results go into the job summary. Only the Python 3 standard library is used.
"""

import argparse
import collections
import os
import re
import shutil
import subprocess
import sys
import tempfile
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'oxt'))
sys.path.insert(0, HERE)
import check_native_deps  # noqa: E402
import package  # noqa: E402
import run_livecode_check as rlc  # noqa: E402
import lessons_check  # noqa: E402
import media_check  # noqa: E402
import standalone_check  # noqa: E402
import ui_tour  # noqa: E402
import windows_screen  # noqa: E402

SCRIPT = os.path.join(HERE, 'print-appearance-check.livecodescript')
APPEARANCES = ('dark', 'light')
PDF_LIBRARY = {'windows': 'revpdfprinter.dll', 'mac': 'revpdfprinter.bundle'}
# How the script prints, and what that is called here
WAYS = {'library': 'the page written by revpdfprinter', 'system': 'the page of the system\'s own printing'}

# A colour is dark below DARK and light above LIGHT (luma, 0-255: the
# grounds are 32 and 240 on Windows, 37 and 255 on a Mac, and the words 0
# and 255)
DARK, LIGHT = 100, 160

# The pieces of text the page has at least: the card has the words of 7
# fields and the names of 13 buttons
WORDS = 15

# Two snapshots of the card are the same screen while no more than this share
# of their pixels is another colour, one whose luma is at least STEP away: a
# light appearance left on a dark screen changes nearly every pixel
SHARE, STEP = 0.02, 40

# Where the script prints the card on the page (left, top, in points)
INTO = (40, 40)

# A pixel is drawn on, not ground, when its luma is at least INK from the most
# common one of its place. What the theme has a picture of is as large on the
# page as on the screen when its width and height are within a quarter of
# theirs there, or within NEAR points when they are small: the edges of a
# picture that was made larger are soft
INK, NEAR = 60, 1.5

# How many times as large as on the screen the card is in the third snapshot
# (print-appearance-check.livecodescript)
LARGER = 1.2
# What Windows draws in one size in every place, at every scale. (It enlarges a
# check box, a radio button and a knob by itself at 125 percent and more, and
# chooses a scrollbar's arrows by the size of their button.)
ARROWS = ('an option menu\'s arrow', 'a combo box\'s arrow', 'a little arrow')

SCREEN = re.compile(r'^SCREEN (before|after) (\S+) (\d+),(\d+),(\d+) (\d+),(\d+),(\d+)$')


def gha():
    return bool(os.environ.get('GITHUB_ACTIONS'))


def luma(rgb):
    """Rec. 601 luma of an (r, g, b), 0 to 255."""
    return (299 * rgb[0] + 587 * rgb[1] + 114 * rgb[2]) / 1000.0


def screens(log):
    """{'before' and 'after': (the systemAppearance, the card's ground, a
    field's words)} of a run's log."""
    out = {}
    for x in log:
        m = SCREEN.match(x)
        if m:
            n = [int(v) for v in m.groups()[2:8]]
            out[m.group(1)] = (m.group(2), tuple(n[:3]), tuple(n[3:]))
    return out


def parts(log):
    """{name: (left, top, right, bottom)} of the places on the card where the
    script says that the theme has a picture."""
    found = [re.match(r'PART (\d+),(\d+),(\d+),(\d+) (.+)$', x) for x in log]
    return {m.group(5): tuple(int(v) for v in m.groups()[:4]) for m in found if m}


def after_word(log, word):
    """What follows a word at the start of a line of the log, or None."""
    for x in log:
        if x == word or x.startswith(word + ' '):
            return x[len(word):].strip()
    return None


def said(screen):
    return 'the systemAppearance %s, the card %d,%d,%d, words %d,%d,%d' % ((screen[0],) + screen[1] + screen[2])


def changed_pixels(before, after):
    """(how many pixels of two snapshots, (width, height, RGB bytes) each,
    differ in luma by STEP or more, how many there are, the box around
    those that do as (left, top, right, bottom) or None)."""
    width, height, a = before
    b = after[2]
    if after[:2] != (width, height):
        return width * height, width * height, (0, 0, width, height)
    count, box = 0, None
    for y in range(height):
        row = y * width * 3
        if a[row:row + width * 3] == b[row:row + width * 3]:
            continue
        for x in range(width):
            at = row + x * 3
            if abs(luma(a[at:at + 3]) - luma(b[at:at + 3])) >= STEP:
                count += 1
                box = ((x, y, x + 1, y + 1) if box is None
                       else (min(box[0], x), box[1], max(box[2], x + 1), y + 1))
    return count, width * height, box


def page(data):
    """A PDF without the time it was made and its ID, which are all that
    two PDFs of the same page differ in."""
    data = re.sub(rb'/(?:CreationDate|ModDate)\s*\([^)]*\)', b'', data)
    return re.sub(rb'/ID\s*\[[^\]]*\]', b'', data)


def drawing(data):
    """What a PDF's streams draw with, inflated and joined: its pages and
    the patterns and forms they use (not its pictures and its fonts)."""
    out = []
    for m in re.finditer(rb'<<(.{0,2000}?)>>\s*stream\r?\n', data, re.S):
        head = m.group(1)
        if b'/Image' in head or b'/Length1' in head or b'/FontFile' in head:
            continue
        stream = data[m.end():data.find(b'endstream', m.end())]
        if b'/FlateDecode' in head:
            try:
                stream = zlib.decompressobj().decompress(stream)
            except zlib.error:
                continue
        if b'begincmap' in stream:
            continue
        out.append(stream)
    return b'\n'.join(out)


def pictures_on_page(data):
    """The pictures of a PDF of one page as cairo writes them, in the order
    they are drawn: [(their place on the page, (left, top, right, bottom) in
    points from its upper left corner; the picture, (width, height, RGB
    bytes))]."""
    images = {}
    for m in re.finditer(rb'(\d+) \d+ obj\s*<<((?:(?!endobj|stream).)*?/Subtype\s*/Image\b.*?)>>\s*stream\r?\n', data, re.S):
        head = m.group(2)
        size = [re.search(rb'/%s\s+(\d+)' % x, head) for x in (b'Width', b'Height', b'BitsPerComponent')]
        channels = {b'DeviceRGB': 3, b'DeviceGray': 1}.get((re.search(rb'/ColorSpace\s*/(\w+)', head) or [b'', b''])[1])
        if None in size or channels is None or int(size[2].group(1)) != 8 or b'/FlateDecode' not in head:
            continue
        width, height = int(size[0].group(1)), int(size[1].group(1))
        try:
            pixels = zlib.decompressobj().decompress(data[m.end():])
        except zlib.error:
            continue
        if len(pixels) < width * height * channels:
            continue
        pixels = pixels[:width * height * channels]
        images[m.group(1)] = (width, height, pixels if channels == 3 else bytes(v for v in pixels for _ in range(3)))
    names = dict(re.findall(rb'/(x\d+)\s+(\d+)\s+\d+\s+R\b', data))
    page_size = re.search(rb'/MediaBox\s*\[\s*[\d.]+\s+[\d.]+\s+[\d.]+\s+([\d.]+)', data)
    out = []
    number = rb'(-?[\d.]+)\s+'
    for m in re.finditer(number + rb'0\s+0\s+' + number * 3 + rb'cm\s+(?:/\w+\s+gs\s+)?/(x\d+)\s+Do\b', drawing(data)):
        picture = images.get(names.get(m.group(5)))
        if picture and page_size:
            width, height, left, bottom = [float(v) for v in m.groups()[:4]]
            top = float(page_size.group(1)) - bottom - height
            out.append(((left, top, left + width, top + height), picture))
    return out


def drawn(picture, box):
    """The size in pixels of what is drawn in a box (left, top, right,
    bottom) of a picture (width, height, RGB bytes): the (width, height)
    round the pixels that are not the box's ground, (0, 0) without any."""
    width, height, pixels = picture
    left, top, right, bottom = (max(0, box[0]), max(0, box[1]), min(width, box[2]), min(height, box[3]))
    rows = [[round(luma(pixels[(y * width + x) * 3:(y * width + x) * 3 + 3])) for x in range(left, right)]
            for y in range(top, bottom)]
    counts = collections.Counter(v for row in rows for v in row)
    if not counts:
        return 0, 0
    ground = counts.most_common(1)[0][0]
    ink = [(x, y) for y, row in enumerate(rows) for x, v in enumerate(row) if abs(v - ground) >= INK]
    if not ink:
        return 0, 0
    columns, lines = [x for x, _ in ink], [y for _, y in ink]
    return max(columns) - min(columns) + 1, max(lines) - min(lines) + 1


def colours(data):
    """The colours a PDF draws with, as "r,g,b" of 0 to 255."""
    out = set()
    number = rb'(-?[\d.]+)'
    text = drawing(data)
    for m in re.finditer(number + rb'\s+' + number + rb'\s+' + number + rb'\s+(?:rg|RG)\b', text):
        out.add('%d,%d,%d' % tuple(round(float(v) * 255) for v in m.groups()))
    for m in re.finditer(number + rb'\s+[gG]\b', text):
        out.add(','.join(['%d' % round(float(m.group(1)) * 255)] * 3))
    return out


def pieces_of_text(data):
    """How many times a PDF shows text (the operators Tj and TJ)."""
    return len(re.findall(rb'\bT[jJ]\b', drawing(data)))


def by_value(names):
    return sorted(names, key=lambda x: [int(v) for v in x.split(',')])


def check_run(appearance, log, pdfs, pictures, check):
    """The checks of one appearance's run: its log, its PDFs (a way of WAYS:
    the bytes, or None when it wrote none) and its two snapshots (what
    lessons_check.read_png gives, or None)."""
    name = 'the %s appearance' % appearance
    seen = screens(log)
    before, after = seen.get('before'), seen.get('after')
    if before is None:
        check(name, 'the engine is in it', False, 'the script did not say')
    else:
        ground, words = luma(before[1]), luma(before[2])
        ok = before[0] == appearance and (
            ground < DARK and words > LIGHT if appearance == 'dark' else ground > LIGHT and words < DARK)
        check(name, 'the engine is in it', ok, said(before))
    what = 'printing leaves the screen as it was'
    if before is None or after is None or None in pictures:
        check(name, what, False, 'the script did not say')
    else:
        count, whole, box = changed_pixels(*pictures)
        check(name, what, before == after and count <= SHARE * whole,
              '%s; %s' % ('the same colours' if before == after else 'before: %s; after: %s' % (said(before), said(after)),
                          'the same snapshot' if pictures[0] == pictures[1]
                          else '%d of the snapshot\'s %d pixels are another colour%s'
                          % (count, whole, ', in %d,%d,%d,%d' % box if box else '')))
    changed = after_word(log, 'CHANGED')
    check(name, 'printing sends no systemAppearanceChanged', changed == '0', '%s sent' % (changed or 'not logged:'))
    for way in WAYS:
        if way == 'system' and after_word(log, 'NOPRINTER') is not None:
            continue
        pdf = pdfs[way]
        printed = after_word(log, 'PRINTED ' + way)
        pieces = pieces_of_text(pdf) if pdf else 0
        check(name, WAYS[way], printed == '|' and pdf is not None and pdf.startswith(b'%PDF') and pieces >= WORDS,
              'open and close printing said "%s"; %s' % (
                  'nothing: not logged' if printed is None else printed,
                  'no PDF' if pdf is None else 'a PDF of %d bytes with %d pieces of text' % (len(pdf), pieces)))


def on_card(snapshot, times, place):
    """The size in pixels of what is drawn in a place of the card (left, top,
    right, bottom, in points) in a snapshot times as large as the card."""
    return drawn(snapshot, tuple(round(v * times) for v in place)) if snapshot else (0, 0)


def check_parts(name, log, pdf, snapshot, check):
    """On Windows: what the theme has a picture of is as large on a page as in
    the snapshot of the card in the light appearance, which is one in the
    screen's pixels. The log is that snapshot's."""
    places, on_page = parts(log), pictures_on_page(pdf) if pdf else []
    scale = float(after_word(log, 'SCALE') or 1)
    wrong, said = [], []
    for part, (left, top, right, bottom) in places.items():
        screen = tuple(v / scale for v in on_card(snapshot, scale, (left, top, right, bottom)))
        # The last picture drawn over the place has all that is under it
        page = None
        for (x0, y0, x1, y1), picture in on_page:
            across, down = picture[0] / (x1 - x0), picture[1] / (y1 - y0)
            at = (left + INTO[0] - x0, top + INTO[1] - y0, right + INTO[0] - x0, bottom + INTO[1] - y0)
            if at[0] >= 0 and at[1] >= 0 and at[2] <= x1 - x0 and at[3] <= y1 - y0:
                size = drawn(picture, tuple(round(v * f) for v, f in zip(at, (across, down, across, down))))
                page = (size[0] / across, size[1] / down)
        ok = page is not None and all(abs(a - b) <= max(NEAR, b / 4.0) for a, b in zip(page, screen))
        text = '%s %.3gx%.3g points%s' % ((part,) + screen + (
            ', and no picture of it on the page' if page is None else '' if ok and screen == (0, 0)
            else ', on the page %.1fx%.1f' % page,))
        said.append(text)
        if not ok:
            wrong.append(text)
    # (the arrows of Windows 11's scrollbars show only under the mouse)
    seen = [x for x in said if ' 0x0 points' not in x]
    check(name, 'check marks and arrows are as large on the page as on the screen',
          len(seen) >= 3 and not wrong, '; '.join(wrong or said) or 'the script did not say where they are')


def check_screen(percent, log, snapshots, check):
    """On Windows, in the light appearance: the engine draws in the pixels of
    a screen of that scale, and shows Windows' own arrows on it. The
    snapshots are the one in these pixels and the one a fifth larger."""
    scale, places = after_word(log, 'SCALE'), parts(log)
    check('the light appearance', 'the engine draws in the pixels of a screen of %d percent' % percent,
          scale == '%g' % (percent / 100.0), 'the screenPixelScale is %s' % (scale or 'not logged'))
    wrong, said = [], []
    for name in ARROWS:
        sizes = [on_card(x, float(scale or 1) * times, places.get(name, (0, 0, 0, 0)))
                 for x, times in zip(snapshots, (1, LARGER))]
        said.append('%s %dx%d and %dx%d' % ((name,) + sizes[0] + sizes[1]))
        if sizes[0] != sizes[1] or 0 in sizes[0]:
            wrong.append(said[-1])
    check('the light appearance', 'the screen shows Windows\' own arrows', not wrong,
          'in pixels, on it and in a snapshot a fifth larger: ' + '; '.join(wrong or said))


def check_pages(way, dark, light, check):
    """One way's page of the dark appearance against the light one's."""
    what = WAYS[way] + ' is the light appearance\'s'
    if dark is None or light is None:
        check('the dark appearance', what, False, 'there are not two pages')
        return
    if page(dark) == page(light):
        check('the dark appearance', what, True, 'the same %d bytes' % len(page(dark)))
        return
    in_dark, in_light = colours(dark), colours(light)
    check('the dark appearance', what, False,
          '%d and %d bytes; colours only on the dark one\'s page: %s; only on the light one\'s: %s'
          % (len(dark), len(light), '; '.join(by_value(in_dark - in_light)) or 'none',
             '; '.join(by_value(in_light - in_dark)) or 'none'))


def read_log(path):
    if not os.path.exists(path):
        return []
    with open(path, encoding='utf-8', errors='replace') as f:
        return [x.rstrip('\r\n') for x in f if x.strip()]


def read_bytes(path):
    if not os.path.exists(path):
        return None
    with open(path, 'rb') as f:
        return f.read()


def read_picture(path):
    """A snapshot's (width, height, RGB bytes), or None."""
    try:
        return lessons_check.read_png(path)
    except (OSError, ValueError, zlib.error):
        return None


def add_pdf_library(tools, p, engine):
    """Puts the runtime's library that writes PDFs beside the engine, where
    a built standalone has it and the engine looks for it."""
    runtime = os.path.join(tools, *standalone_check.RUNTIMES[standalone_check.own_target(p)].split('/'))
    name = PDF_LIBRARY[p.family]
    source = os.path.join(os.path.dirname(runtime), 'Support', name)
    if not os.path.exists(source):
        raise rlc.CheckError('no %s at %s' % (name, source))
    dest = os.path.join(os.path.dirname(engine), name)
    if os.path.isdir(source):
        shutil.copytree(source, dest, symlinks=True)
    else:
        shutil.copy2(source, dest)
    return dest


def run_engine(engine, folder, name, timeout, window=True):
    """Prints the card, into files with that name, with an engine that has a
    window or one that has none; (the log, the PDFs, the snapshots before and
    after it, those in the screen's pixels and a fifth larger, which only
    Windows has, a problem or None)."""
    paths = {'OXT_PRINT_' + k: os.path.join(folder, '%s%s' % (name, e))
             for k, e in (('LOG', '.log'), ('LIBRARY', '-library.pdf'), ('SYSTEM', '-system.pdf'),
                          ('BEFORE', '-before.png'), ('AFTER', '-after.png'), ('SCREEN', '-screen.png'),
                          ('LARGER', '-larger.png'))}
    for path in paths.values():
        if os.path.exists(path):
            os.remove(path)
    env = dict(os.environ)
    env.update({k: v.replace('\\', '/') for k, v in paths.items()})
    problem = None
    proc = subprocess.Popen([engine] + ([] if window else ['-ui']) + [SCRIPT], cwd=folder, env=env,
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        proc.wait(timeout=timeout)
    except subprocess.TimeoutExpired:
        problem = 'the engine did not quit within %d seconds' % timeout
        proc.kill()
        proc.wait()
    log = read_log(paths['OXT_PRINT_LOG'])
    if problem is None and 'DONE' not in log:
        problem = 'the engine ended before the script did (exit code %s)' % proc.returncode
    return (log, {way: read_bytes(paths['OXT_PRINT_' + way.upper()]) for way in WAYS},
            (read_picture(paths['OXT_PRINT_BEFORE']), read_picture(paths['OXT_PRINT_AFTER'])),
            (read_picture(paths['OXT_PRINT_SCREEN']), read_picture(paths['OXT_PRINT_LARGER'])), problem)


def main(argv=None):
    ap = argparse.ArgumentParser(description='Check that a card prints the same page in the dark appearance as in '
                                             'the light one (Windows and macOS).')
    ap.add_argument('--install', metavar='DIR', help='installed layout')
    ap.add_argument('--package', metavar='FILE', help='a package to extract and check like --install')
    ap.add_argument('--platform', choices=list(package.PLATFORMS),
                    help='the layout (default: this machine\'s, %s)' % rlc.default_platform())
    ap.add_argument('--scale', type=int, metavar='PERCENT', choices=windows_screen.SCALES,
                    help='on Windows: with the screen at this scale, and an engine that draws in its pixels')
    ap.add_argument('--out', metavar='DIR', help='keep the pages, the snapshots and the logs here')
    ap.add_argument('--log', metavar='FILE', help='write the results here too')
    ap.add_argument('--timeout', type=int, default=90, help='seconds for each run (default: %(default)s)')
    args = ap.parse_args(argv)
    if bool(args.install) == bool(args.package):
        ap.error('pass --install or --package')
    p = package.PLATFORMS[args.platform or rlc.default_platform()]
    if args.scale and p.family != 'windows':
        ap.error('--scale is for Windows')
    if p.family not in PDF_LIBRARY or p.family != check_native_deps.host_family():
        rlc.log('Print appearance check: Windows and macOS only; nothing to check for %s here.' % p.name)
        return 0

    lines, problems, temp_dirs, pdfs, skipped, put_back = [], [], [], {}, False, None

    def check(name, what, ok, detail):
        line = '%s %s: %s (%s)' % ('PASS' if ok else 'FAIL', name, what, detail)
        lines.append(line)
        if not ok:
            problems.append(line[5:])

    def went_wrong(name, log, problem):
        errors = [x[6:] for x in log if x.startswith('ERROR ')]
        problems.extend('%s: %s' % (name, x) for x in errors + ([problem] if problem else []))

    try:
        base = os.environ.get('RUNNER_TEMP') or tempfile.gettempdir()
        work = tempfile.mkdtemp(prefix='oxt-print-', dir=base)
        temp_dirs.append(work)
        args.bin_dir, args.engine = None, None
        lay = rlc.find_layout(args, p, temp_dirs)
        rlc.log('Layout  : %s' % lay.root)
        engine, _ = media_check.stage_runtime(lay.tools, p, work)
        rlc.log('Engine  : %s' % engine)
        rlc.log('PDFs by : %s' % add_pdf_library(lay.tools, p, engine))
        folder = os.path.abspath(args.out) if args.out else os.path.join(work, 'pages')
        os.makedirs(folder, exist_ok=True)
        if args.scale:
            windows_screen.draw_in_pixels(engine)
            put_back = windows_screen.set_scale(args.scale)
        for appearance in APPEARANCES:
            restore = (ui_tour.set_mac if p.family == 'mac' else ui_tour.set_windows)(appearance)
            try:
                log, pdfs[appearance], pictures, in_pixels, problem = run_engine(engine, folder, appearance,
                                                                                 args.timeout)
            finally:
                restore()
            lines += ['%s (the %s appearance)' % (x, appearance) for x in log if x.startswith(('INFO ', 'NOPRINTER'))]
            went_wrong('the %s appearance' % appearance, log, problem)
            check_run(appearance, log, pdfs[appearance], pictures, check)
            if appearance == 'light' and p.family == 'windows':
                check_parts('the light appearance', log, pdfs[appearance]['library'], in_pixels[0], check)
                check_screen(args.scale or 100, log, in_pixels, check)
                # (it is light without a window, whatever the system is)
                name = 'an engine without a window'
                said, pages, _, _, problem = run_engine(engine, folder, 'windowless', args.timeout, window=False)
                went_wrong(name, said, problem)
                check_parts(name, log, pages['library'], in_pixels[0], check)
            skipped = skipped or after_word(log, 'NOPRINTER') is not None
        for way in WAYS:
            if way == 'library' or not skipped:
                check_pages(way, pdfs['dark'][way], pdfs['light'][way], check)
    except (rlc.CheckError, OSError) as e:
        problems.append(str(e))
    finally:
        try:
            if put_back:
                put_back()
        except OSError as e:
            problems.append(str(e))
        for d in temp_dirs:
            shutil.rmtree(d, ignore_errors=True)

    rlc.log('')
    for x in lines:
        rlc.log(x)
    for msg in problems:
        rlc.log('::error title=Print appearance check::%s' % msg if gha() else 'error: %s' % msg)
    result = 'passed' if not problems else 'FAILED (%d problems)' % len(problems)
    rlc.log('Print appearance check %s.' % result)
    rlc._append('GITHUB_STEP_SUMMARY', '### Print appearance check (%s%s)\n\n%s\n\nResult: **%s**\n\n'
                % (p.name, ', %d percent' % args.scale if args.scale else '',
                   '\n'.join('- ' + x for x in lines), result))
    if args.log:
        with open(args.log, 'w', encoding='utf-8', newline='\n') as f:
            f.write('\n'.join(lines + problems + [result]) + '\n')
    return 1 if problems else 0


if __name__ == '__main__':
    sys.exit(main())
