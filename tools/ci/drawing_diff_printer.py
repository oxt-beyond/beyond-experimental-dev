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

"""The drawing diff (tools/ci/drawing_diff.py) for paper: its cards from a
printer of Windows, a page each, printed by two engines and compared. That is
another way through the engine than into a PDF of its own ("open printing to
pdf"): Windows draws the page, with GDI, in the fonts that it has for that.

  python tools/ci/drawing_diff_printer.py check --old FILE --new FILE --out DIR
      Prints the cards with both engines, and compares the pages. When they
      differ, the old engine prints once more, to see that it prints the same
      way twice. The folders old, new and old-again in DIR have the files.

  python tools/ci/drawing_diff_printer.py compare OLD NEW
      Compares two such folders.

  --printer NAME (check)
      The printer. It must be one that prints into files, as "Microsoft Print
      to PDF" does, which every Windows has and which is taken without this.

  --changed FILE
      The cards that were changed on purpose (drawing_diff.py says how the file
      is written). The entry printed/<case> stands for a card's page, and
      printed-ideal/<case> for that with the stack's formatForPrinting set. The
      text of such a page may differ, and nothing else on it.

Exit status 0 when all pages are the same, 1 when one differs, 2 when they
could not be compared. What is compared is each page's drawing, with the text
as letters in their places, the fonts by their height and slope, and the
pictures, and what the page says of itself (the paper).

Only the Python 3 standard library is used.
"""

import argparse
import hashlib
import os
import re
import sys
import time
import zlib

import drawing_diff
import pdf_page
from drawing_diff import BROKEN, DIFFERENT, SAME, NotARun, log

# The files that the script prints: with the formatForPrinting as it is, and set
PRINTED = tuple(x.rstrip('/') for x in drawing_diff.ON_PAPER)
PRINTER = 'Microsoft Print to PDF'


# --------------------------------------------------------- what a page shows

# What sets the colour of a shape and of a line, how a line is drawn, and how
# both are laid over what is there
FILL, STROKE = ('g', 'rg', 'k', 'cs', 'sc', 'scn'), ('G', 'RG', 'K', 'CS', 'SC', 'SCN')
LINE, BOTH = ('w', 'J', 'j', 'M', 'd'), ('gs', 'i', 'ri')


def painted(drawing):
    """What a page's drawing paints but for its text, in its order: a list of
    (what, how), a shape or a picture with all that says how it looks."""
    out, stack, words, path, clip, text = [], [], [], [], None, False
    state = {'in': (1, 0, 0, 1, 0, 0), 'clip': ()}

    def paint(what, keys):
        out.append((what, [state.get(x) for x in keys]))

    for word, _ in pdf_page.values(drawing):
        if not isinstance(word, pdf_page.Word):
            words.append(word)
            continue
        text = word == 'BT' or text and word != 'ET'
        if text or word == 'ET':
            pass
        elif word == 'q':
            stack.append(dict(state))
        elif word == 'Q':
            state = stack.pop()
        elif word == 'cm':
            state['in'] = pdf_page.times(words, state['in'])
        elif word in ('m', 'l', 'c', 'v', 'y', 'h', 're'):
            path.append((word, words))
        elif word in ('W', 'W*'):
            clip = word
        elif word in ('n', 'f', 'f*', 'B', 'B*', 'b', 'b*', 'S', 's'):
            if word != 'n':
                paint((word, path), ('in', 'clip') + BOTH + (() if word in 'Ss' else FILL) +
                      (() if word in ('f', 'f*') else STROKE + LINE))
            if clip:
                state['clip'] += (clip, path, state['in']),
            path, clip = [], None
        elif word in ('Do', 'sh'):
            paint((word, words), ('in', 'clip') + BOTH + FILL)
        elif word in FILL + STROKE + LINE + BOTH:
            for x in FILL if word in FILL[:4] else STROKE if word in STROKE[:4] else ():
                state.pop(x, None)
            state[word] = words
        else:
            raise ValueError('a drawing with %s' % word)
        words = []
    return out


# --------------------------------------------------------------------- runs

def printed_pages(data):
    """The pages of a file that a Windows printer has made, in their order: a
    list of (what the page says of itself, its drawing). In the drawing each
    picture is named by what is in it, and each font by what it says of its
    height and slope: which letters it has follows from the other pages."""
    objects, names, pages = drawing_diff.read_pdf(data), {}, []

    def named(number):
        if number not in names:
            says, body = objects[number]
            if b'/Type /Font' in says:
                says = b' '.join(re.findall(rb'/(?:Ascent|CapHeight|Descent|Flags|ItalicAngle) \S+', says))
            names[number] = hashlib.sha256(re.sub(rb'\d+ 0 R', b'R', says) + (body or b'')).hexdigest()[:16].encode()
        return b'/' + names[number]

    def walk(number):
        says = objects[number][0]
        kids = re.search(rb'/Kids \[([^]]*)\]', says)
        if kids:
            for kid in re.findall(rb'(\d+) 0 R', kids.group(1)):
                walk(int(kid))
            return
        parts = re.search(rb'/Contents (\[[^]]*\]|\d+ 0 R)', says).group(1)
        drawing = b''.join(objects[int(x)][1] for x in re.findall(rb'(\d+) 0 R', parts))
        resources = objects[int(re.search(rb'/Resources (\d+) 0 R', says).group(1))][0]
        has = dict(re.findall(rb'(/(?:F|Image)\d+) (\d+) 0 R', resources))
        drawing = re.sub(rb'/(?:F|Image)\d+\b', lambda x: named(int(has[x.group()])), drawing)
        pages.append((re.sub(rb'\d+ 0 R', b'R', says), drawing))

    walk(next(n for n, (says, _) in objects.items() if b'/Type /Pages' in says and b'/Parent' not in says))
    return pages


def read_printed(folder):
    """The pages that a printer made of the cards, a dict of '<file>/<case>' to
    what printed_pages gives. NotARun when they are not all there."""
    pages = {}
    for job in PRINTED:
        part = os.path.join(folder, job)
        try:
            with open(os.path.join(part, 'log.txt'), encoding='utf-8', errors='replace') as f:
                lines = [x.rstrip('\r\n') for x in f if x.strip()]
        except OSError:
            raise NotARun('%s has no log.txt: the script did not run there' % part)
        said = [x for x in lines if x.startswith('ERROR')]
        if said or not lines[-1:] or not lines[-1].startswith('DONE'):
            raise NotARun('%s: the script ended with %s' % (part, ('; '.join(said or lines[-1:]) or 'nothing')[:600]))
        cases = [x.split()[2] for x in lines if x.startswith('PAGE ')]
        try:
            with open(os.path.join(part, job + '.pdf'), 'rb') as f:
                found = printed_pages(f.read())
        except (OSError, ValueError, LookupError, AttributeError, StopIteration, zlib.error) as e:
            raise NotARun('%s: %s.pdf could not be read: %s' % (part, job, e))
        if len(found) != len(cases) or len(cases) < drawing_diff.MIN_CASES:
            raise NotARun('%s: %s.pdf has %d pages, and the script printed %d' % (part, job, len(found), len(cases)))
        pages.update(('%s/%s' % (job, case), page) for case, page in zip(cases, found))
    return pages


def wait_for_file(path, seconds=120):
    """Waits until Windows has written the file of a print job, a PDF or PostScript,
    which it does in its own time, after the script has closed the job."""
    end = time.time() + seconds
    while time.time() < end:
        try:
            with open(path, 'rb') as f:
                f.seek(-20, os.SEEK_END)
                if f.read().rstrip(b'\r\n\x04').endswith(b'%%EOF'):
                    return
        except OSError:
            pass   # (not there yet, or nobody else may read it yet)
        time.sleep(0.2)


def run_and_read(engine, out, timeout, printer):
    """What read_printed gives of the pages of an engine. It is started anew for
    each file: up to 0.2.10, what a process had printed before could move the
    letters on a page with the formatForPrinting nearer to each other."""
    for job in PRINTED:
        part = os.path.join(out, job)
        script = {'OXT_DRAWING_PRINTER': printer, 'OXT_DRAWING_PRINTED': job}
        if drawing_diff.run_engine(engine, part, timeout, script) is None:
            raise NotARun('%s did not print in %d seconds' % (engine, timeout))
        wait_for_file(os.path.join(part, job + '.pdf'))
    return read_printed(out)


# --------------------------------------------------------------- comparison

def compare(old, new, changed=()):
    """The differences between the pages of two engines (as read_printed gives
    them), a list of (kind, page, text). Kind 'page', one that differs; 'cases',
    one that only one of them has; and 'changed page', which is no difference:
    one that differs in its text alone, and changed has an entry for it."""
    found = []
    for page in list(old) + [x for x in new if x not in old]:
        if page not in old or page not in new:
            found.append(('cases', page, 'is printed by the %s engine only' % ('old' if page in old else 'new')))
        elif old[page] != new[page]:
            (was_says, was), (now_says, now) = old[page], new[page]
            why = drawing_diff.why_changed(page, changed)
            if why and was_says == now_says and painted(was) == painted(now):
                found.append(('changed page', page, why))
            else:
                if was_says != now_says:
                    was, now = was_says, now_says
                found.append(('page', page, '`%s` was, `%s` is' % drawing_diff.first_difference(was, now)))
    return found


def failing(found):
    """The differences that are ones."""
    return [x for x in found if x[0] != 'changed page']


def finish(found, count, old_name, new_name, changed=()):
    """Reports a comparison of so many pages; the status."""
    wrong, title = failing(found), 'Drawing diff on paper'
    lines = ['%d page(s) differ between %s and %s:' % (len(wrong), old_name, new_name)] if wrong else [
        'Every %spage of %s and %s is the same: %d of %d.' % ('other ' if found else '', old_name, new_name,
                                                              count - len(found), count)]
    lines += ['  %s: %s' % (page, text) for _, page, text in wrong]
    for reason in sorted({x[2] for x in found if x[0] == 'changed page'}):
        pages = [x[1] for x in found if x[0] == 'changed page' and x[2] == reason]
        lines.append('%d page(s) differ in their text, which was changed on purpose: %s (%s)'
                     % (len(pages), reason, drawing_diff.names(pages)))
    lines += drawing_diff.not_needed([x[1] for x in found if x[0] == 'changed page'],
                                     [x for x in changed if x[0].startswith(drawing_diff.ON_PAPER)])
    log('\n'.join(lines))
    drawing_diff.summary(title, lines)
    if wrong and os.environ.get('GITHUB_ACTIONS') == 'true':
        print('::error title=%s::%d page(s) differ between %s and %s' % (title, len(wrong), old_name, new_name))
    return DIFFERENT if wrong else SAME


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    sub = ap.add_subparsers(dest='command')
    sub.required = True
    p = sub.add_parser('compare', help='compare the pages of two folders')
    p.add_argument('old')
    p.add_argument('new')
    p = sub.add_parser('check', help='print with two engines and compare the pages')
    p.add_argument('--old', required=True, help='the standalone engine before the change')
    p.add_argument('--new', required=True, help='the standalone engine after it')
    p.add_argument('--out', required=True, help='the folder for the files')
    p.add_argument('--printer', default=PRINTER, help='a printer that prints into files (%s)' % PRINTER)
    p.add_argument('--timeout', type=int, default=300, help='seconds an engine may take for a file')
    for p in sub.choices.values():
        p.add_argument('--changed', metavar='FILE', help='the cards that were changed on purpose, and why')
    args = ap.parse_args(argv)

    try:
        changed = drawing_diff.read_changed(args.changed) if args.changed else ()
        if args.command == 'compare':
            old, new = read_printed(args.old), read_printed(args.new)
            return finish(compare(old, new, changed), len(old), args.old, args.new, changed)
        if sys.platform != 'win32':
            raise RuntimeError('the printers are those of Windows')

        def run(engine, name):
            return run_and_read(engine, os.path.join(args.out, name), args.timeout, args.printer)
        log('Both engines print with "%s".' % args.printer)
        old, new = run(args.old, 'old'), run(args.new, 'new')
        found = compare(old, new, changed)
        if failing(found):
            log('The old engine again, to see that it prints the same way twice:')
            unstable = failing(compare(old, run(args.old, 'old-again'), changed))
            if unstable:
                return drawing_diff.unsteady(unstable)
        return finish(found, len(old), 'the old engine', 'the new engine', changed)
    except (NotARun, RuntimeError) as e:
        log('The pages could not be compared: %s' % e)
        if os.environ.get('GITHUB_ACTIONS') == 'true':
            print('::error title=Drawing diff on paper::%s' % str(e).replace('\n', ' '))
        return BROKEN


if __name__ == '__main__':
    # (a printer's name can have letters that Windows' code page has not)
    sys.stdout.reconfigure(encoding='utf-8', errors='replace')
    sys.exit(main())
