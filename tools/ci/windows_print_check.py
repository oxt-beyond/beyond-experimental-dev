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

"""Check on Windows that a script prints what it has set, and that the print
dialogs start with that and give it what is chosen in them.

  python3 tools/ci/windows_print_check.py --engine FILE [--out DIR] [--more-printers]

--engine is a standalone engine: a build output's standalone-community.exe, or a
package's Standalone.exe.

It prints with "Microsoft Print to PDF", which every Windows has, into files, and
never with another printer. Then it reads the pages:

  * JOBS: which cards are on them, in what order and where; the paper and its
    direction; two copies, some of the pages, the title;
  * each word of a card is on the paper where the field has it, and as large as
    the textSize says, in seven fonts and three sizes. It was up to 13% too large or
    16% too small, so that the parts of a line ran into each other or stood apart.

--more-printers adds two printers for as long as the check runs, and prints into
files with them too: one like that with Polish and Chinese letters in its name, and
one with another driver of Windows' own, which can print without colours, and the
copies of a page one after the other. The first is the default printer for a moment,
while an engine runs whose script then first needs a printer, and finds it. All this is
for a machine of the builds: only an administrator can add a printer.

"answer printer" and "answer page setup" open Windows' own dialogs. STEPS has
what is clicked in each, as somebody would, and what the script has after it, and
settings that were saved, by LiveCode 6 too.

The engine runs tools/ci/print-check.livecodescript, which says what it
writes; all of it is left in --out (a folder that must be empty or not there), or
is gone afterwards without it. The dialogs need a desktop. drawing_diff_printer.py
compares what two engines print.

Exit status 0 when every check passed, 1 otherwise.
"""

import argparse
import ctypes
import os
import re
import struct
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from drawing_diff_printer import wait_for_file  # noqa: E402
from print_check import (  # noqa: E402
    A4, ALL, TITLE, asked_when_needed, check, into_file, job, jobs_into_files, judge_job, judge_steps, line_of, log,
    run_script, saved_settings)

PRINTER = 'Microsoft Print to PDF'
# With --more-printers: a name with letters that native text has not, and a printer
# whose driver has settings that PRINTER has not, and writes PostScript
SECOND, POSTSCRIPT = '\u0141\u00f3d\u017a \u4e2d\u6587', 'OXT print check'
MORE = ((SECOND, 'Microsoft Print To PDF', 'PORTPROMPT:'), (POSTSCRIPT, 'MS Publisher Color Printer', 'FILE:'))


def settings_with(mode):
    """The printerSettings with what Windows calls a DEVMODE, as a part of a script. The
    printer's name ends with a null character, as in those of LiveCode 6."""
    return saved_settings((b'NMEA', PRINTER.encode() + b'\0'), (b'W32A', mode))


# As LiveCode 6 and those before it saved them, with a byte for each letter of the
# two names: landscape, on A4 (9), three copies, without colours (1), page by page
OLD_MODE = struct.pack('<32s4HI13h32sH13I', PRINTER.encode(), 0x401, 0, 156, 0, 1 | 2 | 0x100 | 0x800 | 0x8000,
                       2, 9, 0, 0, 0, 3, 0, 0, 1, 0, 0, 0, 0, b'A4', 0, *[0] * 13)


def postscript_job(name, sets, has, copies=1, colours=True, **more):
    """One with the printer POSTSCRIPT; also: how many times the printer is told to
    print each page, and whether they are in colour."""
    sets = 'set the printerName to "%s"; %s; %s' % (POSTSCRIPT, sets, into_file(name + '.ps'))
    return job(name, has=has + '|all|file:%s.ps|%s' % (name, POSTSCRIPT), sets=sets, kind='.ps', copies=copies,
               colours=colours, **more)


# (The printer of Windows Server 2022 leaves the first byte of a letter out of the
# title, and this one is a B then. From native text it is a question mark.)
TITLE_THERE = 'The title of %s B'
JOBS = jobs_into_files(2)
# With --more-printers. The settings of the first have its name, and find it again
MORE_JOBS = (
    job('another name', [1],
        'set the printerName to "%s"; get the printerSettings; reset printing; set the printerSettings to it; '
        'set the printTitle to "The title of another name" && numToCodepoint(322); ' % SECOND +
        into_file('another name.pdf'), has='|file:another name.pdf|' + SECOND),
    postscript_job('in colour', 'set the printColors to true', '|1 true|true', pages=[1]),
    postscript_job('without colours', 'set the printColors to false', '|1 true|false', pages=[1], colours=False),
    postscript_job('copies together', 'set the printCopies to 2', '|2 true|true', pages=[1, 2, 3, 4] * 2, prints=ALL),
    postscript_job('copies apart', 'set the printCopies to 2; set the printCollate to false', '|2 false|true', copies=2,
                   pages=[1, 2, 3, 4], prints=ALL),
)

# Then what the script does without printing (print_check.steps_text). What is clicked
# in a dialog, or written into a field, is told by the numbers that the controls have
# in it. In the print dialog 1 is Print, 2 Cancel, 1002 "Print to file", 1056 "All",
# 1057 "Selection", 1058 "Current Page" and 1059 "Pages" with its field 1152. In the
# page setup 1 is OK, 2 Cancel, 1056 and 1057 the two directions. (The copies are not
# looked at: with a printer that has none of its own, as this one, Windows gives one
# copy back. Nor is what this printer has no setting for: it prints in colour, with the
# copies together, whatever is asked of it, and Windows says so.)
START = 'reset printing; set the printerName to "%s"; ' % PRINTER + A4
SHEET = '595,842 landscape|72,72,72,72|*|true|'
STEPS = (
    ('settings that LiveCode 6 has saved', '', 'set the printerSettings to ' + settings_with(OLD_MODE), (),
     '[] 595,842 landscape|*|3 *'),
    ('broken settings are refused', '', START + 'set the printerSettings to ' + settings_with(b'broken' * 40), (),
     '[unknown printer] 595,842 portrait|*|1 true|true|all|device'),
    ('the print dialog starts with the pages that the script has set', 'Print',
     START + 'set the printPaperOrientation to "landscape"; set the printRanges to "2-3"; answer printer', (1,),
     '[] ' + SHEET + '2-3|device'),
    ('"All" in the print dialog', 'Print', 'answer printer', (1056, 1), '[] ' + SHEET + 'all|device'),
    ('some pages in it', 'Print', 'answer printer', (1059, (1152, '1,3-4'), 1), '[] ' + SHEET + '1,3-4|device'),
    ('"Current Page" in it', 'Print', 'answer printer', (1058, 1), '[] ' + SHEET + 'current|device'),
    ('"Selection" in it', 'Print', 'answer printer', (1057, 1), '[] ' + SHEET + 'selection|device'),
    ('it starts with that, and keeps it', 'Print', 'answer printer', (1,), '[] ' + SHEET + 'selection|device'),
    ('"Print to file" in it', 'Print', 'answer printer', (1056, 1002, 1), '[] ' + SHEET + 'all|file:'),
    ('the file that the script has named stays', 'Print', into_file('named.pdf') + '; answer printer', (1,),
     '[] ' + SHEET + 'all|file:named.pdf'),
    ('Cancel in the print dialog changes nothing', 'Print',
     'set the printerOutput to "device"; answer printer', (1057, 2), '[Cancel] ' + SHEET + 'all|device'),
    ('the page setup starts with what the script has set', 'Page Setup', 'answer page setup', (1,),
     '[] ' + SHEET + 'all|device'),
    ('the direction chosen in the page setup', 'Page Setup', 'answer page setup', (1056, 1),
     '[] 595,842 portrait|72,72,72,72|*|true|all|device'),
    ('Cancel in the page setup changes nothing', 'Page Setup', 'answer page setup', (1057, 2),
     '[Cancel] 595,842 portrait|72,72,72,72|*|true|all|device'),
)


# ------------------------------------------------------------------- verdicts

def judge_postscript(what, data):
    """The check of a file in PostScript: its pages, how many times each of them is
    asked for, and their colours. The driver writes "1 0 0 1 scol" for a colour and
    "0.3 0 scol" for a grey."""
    pages = ('\n' + data.decode('latin-1')).split('\n%%Page: ')
    copies = re.search(r'NumCopies (\d+)', pages[0])
    wrong = []
    if (len(pages) - 1, int(copies.group(1)) if copies else 1) != (len(what['pages']), what['copies']):
        wrong.append('it has %d pages, and %s copies of each' % (len(pages) - 1, copies.group(1) if copies else 'no'))
    number = r'(\d*\.?\d+)'
    for i, page in enumerate(pages[1:], 1):
        colours = {tuple(float(x) for x in found) for found in re.findall(' '.join([number] * 3) + r' 1 scol\b', page)}
        colours = {x for x in colours if max(x) - min(x) > 0.01}
        greys = {float(x) for x in re.findall(number + r' 0 scol\b', page)} - {0, 1}
        if ((1, 0, 0) not in colours) if what['colours'] else (colours or not greys):
            wrong.append('page %d has the colours %s and the greys %s' % (i, sorted(colours), sorted(greys)))
    return not wrong, what['name'], '; '.join(wrong)[:1500]


def judge(lines, files, jobs=JOBS):
    """The checks of a run, as (ok, what, detail): lines are those of the script,
    files a dict of a job's name to what is in its file."""
    return [x for what in jobs
            for x in judge_job(what, lines, files.get(what['name']), (TITLE, TITLE_THERE),
                               judge_postscript if what.get('kind') == '.ps' else None)] + judge_steps(lines, STEPS)


# ------------------------------------------------------------------- dialogs

BM_CLICK, WM_SETTEXT, SMTO_ABORTIFHUNG = 0xF5, 0x0C, 2


class Windows:
    """The windows of the desktop that the check runs on (print_check.answer_dialogs)."""
    pause = 1

    def __init__(self):
        from ctypes import wintypes
        self.user32 = user32 = ctypes.WinDLL('user32', use_last_error=True)
        self.callback = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
        self.process_id = wintypes.DWORD
        user32.EnumWindows.argtypes = [self.callback, wintypes.LPARAM]
        user32.GetDlgItem.argtypes, user32.GetDlgItem.restype = [wintypes.HWND, ctypes.c_int], wintypes.HWND
        user32.EnumChildWindows.argtypes = [wintypes.HWND, self.callback, wintypes.LPARAM]
        for name in ('GetDlgCtrlID', 'IsWindowVisible', 'IsWindowEnabled'):
            getattr(user32, name).argtypes = [wintypes.HWND]
        user32.GetWindowThreadProcessId.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.DWORD)]
        user32.GetWindowTextW.argtypes = [wintypes.HWND, wintypes.LPWSTR, ctypes.c_int]
        user32.GetClassNameW.argtypes = [wintypes.HWND, wintypes.LPWSTR, ctypes.c_int]
        user32.PostMessageW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM]
        user32.SendMessageTimeoutW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, ctypes.c_void_p,
                                               wintypes.UINT, wintypes.UINT, ctypes.POINTER(ctypes.c_size_t)]

    def dialog(self, process, title):
        """The dialog of a process with this title, or None."""
        found = []

        def look(window, _):
            owner, text, kind = self.process_id(), ctypes.create_unicode_buffer(100), ctypes.create_unicode_buffer(100)
            self.user32.GetWindowThreadProcessId(window, ctypes.byref(owner))
            if owner.value == process and self.user32.IsWindowVisible(window):
                self.user32.GetWindowTextW(window, text, 100)
                self.user32.GetClassNameW(window, kind, 100)
                if (kind.value, text.value) == ('#32770', title):
                    found.append(window)
            return True
        self.user32.EnumWindows(self.callback(look), 0)
        return found[0] if found else None

    def control(self, dialog, number):
        """A control of a dialog, or of the page in it, by its number, that can be
        used, or None. (1 is also the number of the list of the printers.)"""
        found = []

        def look(window, _):
            if (self.user32.GetDlgCtrlID(window) == number and self.user32.IsWindowVisible(window) and
                    self.user32.IsWindowEnabled(window)):
                kind = ctypes.create_unicode_buffer(100)
                self.user32.GetClassNameW(window, kind, 100)
                if kind.value in ('Button', 'Edit'):
                    found.append(window)
            return True
        self.user32.EnumChildWindows(dialog, self.callback(look), 0)
        return found[0] if found else None

    def use(self, dialog, action):
        """Clicks a control, or writes a text into it: (number, text)."""
        number, text = action if isinstance(action, tuple) else (action, None)
        control = self.control(dialog, number)
        if control is None:
            return False
        if number in (1, 2):
            # (the dialog closes: what clicks does not wait for that)
            self.user32.PostMessageW(control, BM_CLICK, 0, 0)
        else:
            text = text and ctypes.create_unicode_buffer(text)
            self.user32.SendMessageTimeoutW(control, WM_SETTEXT if text else BM_CLICK, 0, text, SMTO_ABORTIFHUNG, 5000,
                                            ctypes.byref(ctypes.c_size_t()))
        return True


# ----------------------------------------------------------------------- run

def powershell(commands):
    subprocess.run(['powershell', '-NoProfile', '-NonInteractive', '-Command',
                    '; '.join(["$ErrorActionPreference = 'Stop'"] + commands)], check=True, timeout=120)


def add_printers():
    # (the drivers come with Windows; that of PRINTER is there already)
    powershell([x for name, driver, port in MORE for x in (
        "Add-PrinterDriver -Name '%s'" % driver,
        "Add-Printer -Name '%s' -DriverName '%s' -PortName '%s'" % (name, driver, port))])


def remove_printers():
    powershell(["Get-Printer | Where-Object Name -in %s | Remove-Printer" % ', '.join("'%s'" % x[0] for x in MORE)])


def default_printer(name=None):
    """The name of the default printer. name: which one is to be that from now on."""
    from ctypes import wintypes
    spool = ctypes.WinDLL('winspool.drv', use_last_error=True)
    size = wintypes.DWORD()
    if name is not None and not spool.SetDefaultPrinterW(ctypes.c_wchar_p(name)):
        raise ctypes.WinError(ctypes.get_last_error())
    spool.GetDefaultPrinterW(None, ctypes.byref(size))
    found = ctypes.create_unicode_buffer(size.value + 1)
    spool.GetDefaultPrinterW(found, ctypes.byref(size))
    return found.value


def run_with_another_default(engine, out):
    """The checks of a script that first needs the printer when the default one is
    another than it was as the engine started. It is the one of before again then."""
    was, needed = default_printer(), (asked_when_needed(lambda: default_printer(SECOND), SECOND),)
    os.mkdir(out)
    try:
        failed, lines = run_script(engine, out, (), needed, Windows(), printer=SECOND)
    finally:
        if was:
            default_printer(was)
    return failed + judge_steps(lines, needed)


def run(engine, out, jobs=JOBS):
    more = '|'.join(x[0] for x in MORE) if len(jobs) > len(JOBS) else ''
    failed, lines = run_script(engine, out, jobs, STEPS, Windows(), printer=PRINTER, more=more)
    # (Windows writes a file after the job was closed)
    files, until = {}, time.time() + 60
    for what in jobs:
        path = os.path.join(out, what['name'] + what.get('kind', '.pdf'))
        if what['pages'] is not None and line_of(lines, what):
            wait_for_file(path, max(1, until - time.time()))
        if os.path.isfile(path):
            with open(path, 'rb') as f:
                files[what['name']] = f.read()
    return failed + judge(lines, files, jobs)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--engine', required=True, help='the standalone engine to run')
    ap.add_argument('--out', help='the folder for what it prints and writes')
    ap.add_argument('--more-printers', action='store_true',
                    help='print with two more printers too, which are added for that and removed again')
    args = ap.parse_args(argv)
    if sys.platform != 'win32':
        log('This check is for Windows only')
        return 0

    def run_all(out):
        engine, results = os.path.abspath(args.engine), []
        try:
            if args.more_printers:
                add_printers()
                results = run_with_another_default(engine, os.path.join(out, 'needed'))
            return results + run(engine, out, JOBS + MORE_JOBS * args.more_printers)
        finally:
            if args.more_printers:
                remove_printers()
    return check(run_all, args.out)


if __name__ == '__main__':
    sys.stdout.reconfigure(encoding='utf-8', errors='replace')
    sys.exit(main())
