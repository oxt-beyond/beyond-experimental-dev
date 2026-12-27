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

"""The theme check: the controls that two engines draw, compared.

  python3 tools/ci/theme_check.py check --old FILE --new FILE --out DIR
  python3 tools/ci/theme_check.py run --engine FILE --out DIR
  python3 tools/ci/theme_check.py compare OLD NEW [--report DIR]

Buttons, menus, tabs, scrollbars, fields and groups look as the system's do, so
what an engine draws can only be compared with what another one draws on the same
computer. A script in each (theme-check.livecodescript) shows cards with all of
them in every state that a script can put them in, in each lookAndFeel. Another
program moves the mouse over them, presses it and opens their menus. Pictures are
taken of the screen, of the card and of what is printed. What a click does is noted
for every place along a scrollbar and a tabbed button, and so are the sizes, the
colours and the fonts that a script reads.

It compares as tools/ci/drawing_diff.py does, whose "check", "compare",
"--other-theme" and "--changed" are explained there: no pixel may be another, and
nothing that a script can read. The old engine runs twice, to see what is not always
the same.

On Linux it has a screen of its own (Xvfb), and runs once with each theme of GTK
that is installed (THEMES), or the ones that "--theme" names. "--platform windows"
there runs Windows engines with Wine. On Windows and macOS it moves the mouse, so
nobody can use the computer meanwhile.
"""

import argparse
import os
import shutil
import sys
import tempfile
import threading
import time

import drawing_diff
from clipboard_exchange import HERE, Wrong
from input_check import AT_MOST, PLATFORM, Input, make_test, uses_gtk3

SCRIPT = os.path.join(HERE, 'theme-check.livecodescript')

# The themes of GTK that are asked for: one that GTK 2 has itself, and some that the
# engines of themes draw in other ways
THEMES = ('Raleigh', 'Adwaita', 'Clearlooks', 'Yaru', 'HighContrast', 'Mist')
THEME_FOLDERS = ('/usr/share/themes', os.path.expanduser('~/.themes'))

# The looks that a script can choose, the system's first, and what their cases' names
# begin with. (The others are the engine's own, and the same with each theme.)
LOOKS = (('Appearance Manager', 'native'), ('Motif', 'motif'), ('Windows 95', 'win95'), ('Macintosh', 'mac'))
NATIVE = LOOKS[0]

# The library that Windows' engines print a PDF with (with Wine it has to be beside them)
WINDOWS_PDF_LIBRARY = 'revpdfprinter.dll'

# Beside the window, where the pointer is when it is over nothing
OUTSIDE = '640,220'
# All that a menu can be in: the window, and what is right of it and below
AROUND = '-20,-20,680,680'
# A place on every card where there is nothing (away from the edge: there the mouse sizes
# the windows of macOS)
CARD = '580,420'
# How far apart the places are that are clicked first
COARSE = 8
# How far below the place that opens a menu the pointer goes to look at its items
ITEMS = (0, 24, 60, 104, 132, 150)


def near(place, other):
    """Whether two places are so near each other that two clicks can be a double click"""
    return all(abs(int(a) - int(b)) < COARSE for a, b in zip(place.split(','), other.split(',')))


class Controls(Input):
    """The engine with its cards, and the other program that has the mouse"""
    def __init__(self, test, platform, words, folder, library=''):
        self.test = test
        self.platform = platform
        self.engine = None
        self.at_most = AT_MOST[platform]
        self.do('start using stack "%s"\nthemeCheckStart "%s", "%s"' % (
            test.named(SCRIPT).replace('\\', '/'), test.named(folder).replace('\\', '/'), library))
        self.do('wait 300 milliseconds with messages')
        self.engine = test.engine.proc
        self.corner = [int(n) for n in self.do('say the left of stack "Controls" && the top of stack "Controls"').split()]
        self.context = test.other('input', *words)
        self.other = self.context.__enter__()
        self.done = 0
        self.clicked = 0
        self.place = self.clicked_at = None
        if platform != 'mac':
            self.act(['focus Controls'])

    def picture(self, name, area=''):
        self.do('themeCheckPicture "%s", "%s"' % (name, area))

    def card(self, case, printed):
        """One card: as it is, and with the pointer and the keyboard on its controls"""
        self.act(['move ' + OUTSIDE])
        self.do('themeCheckCard "%s"\nthemeCheckMeasure "%s"\nthemeCheckFocusOnFirst' % (case, case))
        self.picture(case)
        self.do('themeCheckSnapshot "%s"' % case)
        if printed:
            self.do('themeCheckPrint "%s"' % case)
        for line in self.do('say themeCheckFocus()').splitlines():
            if line:
                name, control, area = line.split('\t')
                self.do('themeCheckFocusOn "%s"' % control.replace('"', '" & quote & "'))
                self.picture('%s-%s-focus' % (case, name), area)
        if self.ask(case):
            # (they have scripts now, and one of them has the keyboard)
            self.do('themeCheckCard "%s"' % case)
        self.do('themeCheckFocusOnFirst')
        for line in self.do('say themeCheckSpots()').splitlines():
            if line:
                self.spot(case, *(line.split(' ') + [''])[:4])

    def ask(self, case):
        """What a click does at every place along the scrollbars and tabs that the card asks
        about: at some places first, and then between each two where it is not the same.
        False if it asks about none."""
        asked = [line.split('\t') for line in self.do('say themeCheckListen()').splitlines() if line]
        bars = []
        for name, way, rect in asked:
            left, top, right, bottom = (int(n) for n in rect.split(','))
            if way == 'along':
                bars.append((name, lambda n, x=(left + right) // 2, y=top: (x, y + n), bottom - top, {}))
            else:
                # (a tab is at the top of its button)
                bars.append((name, lambda n, x=left, y=top + 8 if way == 'tab' else (top + bottom) // 2: (x + n, y),
                             right - left, {}))
        todo = [(n, bar) for bar in bars for n in [-1, *range(0, bar[2], COARSE), bar[2] - 1, bar[2]]]
        while todo:
            places = {'%d,%d' % bar[1](n): (n, bar) for n, bar in todo}
            for place, what in self.taps(case, list(places)).items():
                n, bar = places[place]
                bar[3][n] = '+'.join(what)
            todo = []
            for bar in bars:
                known = sorted(bar[3])
                todo += [((a + b) // 2, bar) for a, b in zip(known, known[1:]) if b - a > 1 and bar[3][a] != bar[3][b]]
        for name, _, _, known in bars:
            parts = []
            for n in sorted(known):
                if not parts or known[n] != parts[-1][1]:
                    parts.append((n, known[n]))
            self.do('themeCheckNote "%s", "clicks-%s", "%s"' % (
                case, name, ', '.join('%d: %s' % part for part in parts)))
        return bool(asked)

    def taps(self, case, places):
        """What a click at each of these places did, all in one go. Each has to come once:
        a click that is very soon after another can be lost, and all are made again then."""
        taps = []
        for place in [*places, CARD]:
            # (Windows takes two that are near each other for a double click)
            if taps and near(taps[-1], place):
                taps.append(CARD)
            taps.append(place)
        for _ in range(3):
            self.act(['tap ' + place for place in taps])
            heard = [line.partition('\t') for line in self.do('say themeCheckHeard(%d)' % len(taps)).splitlines()]
            came = [place for place, _, what in heard if not what]
            if came == taps:
                return {place: [what for where, _, what in heard if where == place and what] for place in places}
        raise Wrong('%s: these clicks have come: %s. They were: %s' % (case, ' '.join(came), ' '.join(taps)))

    def spot(self, case, name, place, area, what):
        """The pointer goes to a place, and is pressed there and let go elsewhere"""
        self.act(['move ' + place])
        name = '%s-%s' % (case, name)
        if what == 'tip':
            self.do('wait 400 milliseconds with messages')
            self.picture(name + '-tip', AROUND)
        elif self.platform == 'mac' and what == 'menu':
            # (macOS has menus of its own, and shows them itself)
            self.picture(name + '-over', area)
        else:
            self.picture(name + '-over', area)
            self.act(['press 1', 'wait 60'])
            if what == 'menu':
                x, y = (int(n) for n in place.split(','))
                for number, down in enumerate(ITEMS):
                    self.act(['move %d,%d' % (x + (20 if number else 0), y + down), 'wait 60'])
                    self.do('wait 150 milliseconds with messages')
                    self.picture('%s-open-%d' % (name, number), AROUND)
            else:
                self.picture(name + '-down', area)
                self.act(['move ' + OUTSIDE])
                self.picture(name + '-away', area)
        self.act(['move ' + OUTSIDE] + ([] if what == 'tip' else ['release 1']) + ['wait 60'])
        self.do('wait 60 milliseconds with messages')


def themes_here(gtk3):
    """The themes of THEMES that are installed for this GTK"""
    folder = 'gtk-3.0' if gtk3 else 'gtk-2.0'
    # (each GTK has some itself)
    own = ('Adwaita', 'HighContrast', 'Raleigh') if gtk3 else ('Raleigh',)
    return [name for name in THEMES
            if name in own or any(os.path.isdir(os.path.join(x, name, folder)) for x in THEME_FOLDERS)]


def use_theme(test, name, gtk3):
    """Has the engine draw with this theme of GTK"""
    if gtk3:
        test.env['GTK_THEME'] = name
    else:
        test.write('gtkrc', ('gtk-theme-name = "%s"\n' % name).encode())
        test.env['GTK2_RC_FILES'] = test.path('gtkrc')


def pdf_library(platform, engine):
    """What an engine prints a PDF with, or None if it has nothing"""
    engine = os.path.abspath(engine)
    if platform != PLATFORM:
        path = os.path.join(os.path.dirname(engine), WINDOWS_PDF_LIBRARY)
        return path if os.path.exists(path) else None
    try:
        return drawing_diff.pdf_library(engine)
    except RuntimeError:
        return None


def beside(platform, engine, folder):
    """(engine, library) as they are run: an engine looks for the library beside itself, which is
    where a standalone has it, so elsewhere it is a copy of the two in this folder. An app of
    macOS is signed, and gets the library's path instead."""
    library = pdf_library(platform, engine)
    if platform == 'mac':
        return engine, library
    if os.path.dirname(library) != os.path.dirname(engine):
        for path in (engine, library):
            shutil.copy2(path, folder)
        engine = os.path.join(folder, os.path.basename(engine))
    return engine, ''


def show(platform, engine, peer, folder, theme, looks, only, library, gtk3=False):
    """Everything in these looks with one theme, into a folder of its own. "library" is what it
    prints with, "" if that is beside it, None if nothing is printed."""
    os.makedirs(folder)
    test, words = make_test(platform, engine, peer)
    try:
        if theme:
            use_theme(test, theme, gtk3)
        controls = Controls(test, platform, words(test), folder, library or '')
        try:
            cases = controls.do('say themeCheckCases()').strip().split(',')
            for look, prefix in looks:
                controls.do('themeCheckLook "%s", "%s"' % (look, (theme.lower() + '-' if theme else '') + prefix))
                for case in cases:
                    if not only or case in only:
                        controls.card(case, library is not None and look == NATIVE[0])
                if not only:
                    controls.do('themeCheckColours')
            controls.do('themeCheckEnd')
        finally:
            controls.close()
        test.engine.quit()
    finally:
        test.close()


def together(folder, parts):
    """The parts' files in one folder, as one run"""
    lines, made, printed = [], 0, 0
    with open(os.path.join(folder, 'metrics.txt'), 'wb') as metrics:
        for part in parts:
            with open(os.path.join(part, 'log.txt'), encoding='utf-8') as f:
                said = f.read().splitlines()
            lines += [line for line in said if not line.startswith('DONE')]
            done = [line.split() for line in said if line.startswith('DONE')]
            if not done:
                raise drawing_diff.NotARun('%s: the script did not finish' % part)
            made += int(done[-1][1])
            printed += int(done[-1][2])
            for name in os.listdir(part):
                if name == 'metrics.txt':
                    with open(os.path.join(part, name), 'rb') as f:
                        metrics.write(f.read())
                elif name != 'log.txt':
                    os.rename(os.path.join(part, name), os.path.join(folder, name))
            shutil.rmtree(part)
    with open(os.path.join(folder, 'log.txt'), 'w', encoding='utf-8') as f:
        f.write('\n'.join(sorted(set(lines)) + ['DONE %d %d' % (made, printed)]) + '\n')


def run_engine(platform, engine, peer, folder, themes, only, printed, looks=LOOKS, most=5):
    """All that an engine draws, into a folder (emptied first). What read_run gives of it."""
    engine = os.path.abspath(engine)
    folder = os.path.abspath(folder)
    shutil.rmtree(folder, ignore_errors=True)
    os.makedirs(folder)
    gtk3 = platform == 'linux' and uses_gtk3(engine)
    if platform == 'linux':
        themes = themes or themes_here(gtk3)
        plan = [(theme, [look]) for look in looks for theme in (themes if look == NATIVE else themes[:1])]
    else:
        plan = [(None, looks)]
    parts = [os.path.join(folder, 'part%d' % n) for n in range(len(plan))]
    left, failures = list(zip(plan, parts)), []

    def work(engine, library):
        while left and not failures:
            (theme, looks), part = left.pop(0)
            try:
                show(platform, engine, peer, part, theme, looks, only, library, gtk3)
            except (Wrong, OSError, RuntimeError) as e:
                failures.append('%s: %s' % (theme or looks[0][0], e))
    copies = tempfile.mkdtemp()
    try:
        shown = beside(platform, engine, copies) if printed else (engine, None)
        # (only an engine for Linux has a screen of its own)
        workers = [threading.Thread(target=work, args=shown) for _ in range(most if platform == 'linux' else 1)]
        for worker in workers:
            worker.start()
        for worker in workers:
            worker.join()
    finally:
        shutil.rmtree(copies, ignore_errors=True)
    if failures:
        raise drawing_diff.NotARun('; '.join(failures))
    together(folder, parts)
    return read(folder)


def read(folder):
    run = drawing_diff.read_run(folder)
    for line in run[2]:
        drawing_diff.log('  ' + line)
    drawing_diff.log('  %d pictures, %d printed, %d measurements' % (len(run[1]), len(run[3]), len(run[0])))
    return run


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    sub = ap.add_subparsers(dest='command')
    sub.required = True
    p = sub.add_parser('run', help='draw everything with one engine')
    p.add_argument('--engine', required=True, help='the standalone engine to run')
    p = sub.add_parser('check', help='run two engines and compare them')
    p.add_argument('--old', required=True, help='the standalone engine before the change')
    p.add_argument('--new', required=True, help='the standalone engine after it')
    for p in sub.choices.values():
        p.add_argument('--out', required=True, help='the folder for the pictures and the report')
        p.add_argument('--platform', choices=('linux', 'windows', 'mac'), default=PLATFORM,
                       help='what the engines are made for (default: this computer)')
        p.add_argument('--peer', help='the other program for Windows or macOS, built before')
        p.add_argument('--theme', action='append', help='a theme of GTK (may be given more than once)')
        p.add_argument('--look', action='append', choices=[name for _, name in LOOKS],
                       help='only this look (may be given more than once)')
        p.add_argument('--only', action='append', help='only this card (may be given more than once)')
    compare = sub.add_parser('compare', help='compare two folders that this has written')
    compare.add_argument('old')
    compare.add_argument('new')
    compare.add_argument('--report', help='a folder for the pictures that differ')
    for p in (compare, sub.choices['check']):
        p.add_argument('--other-theme', action='store_true', help='as with tools/ci/drawing_diff.py')
        p.add_argument('--changed', metavar='FILE', help='what was changed on purpose, and why: as with it too')
    args = ap.parse_args(argv)
    if args.command != 'compare' and (args.only or args.look):
        drawing_diff.MIN_CASES = 1
    since = time.time()

    def run(engine, folder):
        return run_engine(args.platform, engine, args.peer, folder, args.theme, args.only, printed,
                          [look for look in LOOKS if not args.look or look[1] in args.look])
    try:
        changed = drawing_diff.read_changed(args.changed) if getattr(args, 'changed', None) else ()
        if args.command != 'compare':
            # (both or none)
            engines = [args.engine] if args.command == 'run' else [args.old, args.new]
            without = [engine for engine in engines if not pdf_library(args.platform, engine)]
            printed = not without
            if without:
                drawing_diff.log('Nothing is printed: there is no PDF library with %s' % ' and '.join(without))
        if args.command == 'run':
            run(args.engine, args.out)
            drawing_diff.log('%d seconds' % (time.time() - since))
            return drawing_diff.SAME
        if args.command == 'compare':
            found = drawing_diff.compare_runs(read(args.old), read(args.new), args.report, args.other_theme, changed)
            return drawing_diff.finish(found, args.report, args.old, args.new, 'Theme check', True, changed)
        return drawing_diff.check_engines(run, args.old, args.new, args.out, title='Theme check',
                                          other_theme=args.other_theme, printed=printed, changed=changed)
    except (drawing_diff.NotARun, Wrong, RuntimeError) as e:
        drawing_diff.log('The theme check could not be made: %s' % e)
        if os.environ.get('GITHUB_ACTIONS') == 'true':
            print('::error title=Theme check::%s' % str(e).replace('\n', ' '))
        return drawing_diff.BROKEN


if __name__ == '__main__':
    sys.exit(main())
