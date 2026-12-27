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

"""Check on a Mac that a script prints what it has set, into files and for a
printer, and that the print dialogs start with that and give it what is chosen in
them.

  python3 tools/ci/mac_print_check.py --engine FILE [--out DIR]

--engine is a standalone engine: the program in Standalone-Community.app.

It is for a machine of the builds: the Mac must have no printer, sudo must need no
password, and the language must be English. First the engine prints without a printer.
Then there are two for as long as the check runs, which lead nowhere. (They are added
while an engine runs, whose script then first needs a printer: it finds the default
one.) ONE is for the files and the dialogs. TWO, the default printer, is stopped and
keeps what it is given, and so the check sees what a printer would get.

  * jobs_into_files (print_check.py), which windows_print_check.py has too: which cards
    are on the pages, in what order and where; the paper and its direction; some of the
    pages, the title; each word where the field has it, and as large;
  * PRINTED: what comes to the printer, and what it is told: the copies, both sides, the
    paper, no colours; a file of the job before it stays as it was; and nothing comes
    there when nothing is printed, when the script cancels, or when the file that is
    asked for can't be written;
  * steps(): settings that were saved, by older versions too, printers that are not
    there, and the two dialogs of macOS, in which keys are pressed and a button is
    clicked as somebody would.

The engine runs tools/ci/print-check.livecodescript, which says what it writes; all of
it is left in --out (a folder that must be empty or not there), or is gone afterwards
without it. The dialogs need the screen to themselves.

Exit status 0 when every check passed, 1 otherwise.
"""

import argparse
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from print_check import (  # noqa: E402
    A4, ALL, TITLE, asked_when_needed, check, into_file, job, jobs_into_files, judge_job, judge_pages, judge_steps,
    line_of, log, run_script, said_of_job, saved_settings, settings_parts)

# The two printers: what CUPS calls them, and what a script does. The second has a
# letter that native text has not
ONE, TWO = 'OXT check one', 'Drukarka z\u0142o'
PRINTERS = (('OXT_One', ONE), ('OXT_Two', TWO))
# (nobody listens there)
NOWHERE = 'socket://127.0.0.1:9'
PPD = ('/System/Library/Frameworks/ApplicationServices.framework/Versions/A/Frameworks/PrintCore.framework/'
       'Versions/A/Resources/Generic.ppd')

DEVICE = 'set the printerOutput to "device"'
FAILED = 'printing failed,printing failed,printing failed'

# What the engine does before there is a printer. The name of the printer is empty then,
# and all that can be printed is a file.
WITHOUT = (
    job('a file without a printer', [1],
        has=' portrait|72,72,72,72|1 true|true|all|file:a file without a printer.pdf|'),
    job('no printer', None, DEVICE, results=FAILED, has='|all|device|'),
)
WITHOUT_STEPS = (
    ('its name is empty', '', 'tell "<" & the printerName & ">"', (), '[<>] *|device'),
)


def printed(name, cards, sets='', prints='printCards 1, 1', told=None, pages=None, has='|all|device|', **more):
    """A job for the printer TWO: the cards that come to it, or None when nothing does;
    and what the printer is told, by the names that CUPS has for it."""
    return job(name, pages, 'set the printerName to "%s"; %s' % (TWO, sets or DEVICE), prints, has=has + TWO,
               printed=cards, told=told or {}, **more)


PRINTED = (
    # (the same printer first prints a file, and that is still there afterwards)
    printed('after a file', [2, 3],
            into_file('after a file.pdf') + '; open printing; printCards 1, 1; close printing; ' + DEVICE,
            'printCards 2, 3', {'copies': '1', 'sides': 'one-sided'}, pages=[1]),
    printed('on both sides', [1, 2, 3, 4], DEVICE + '; set the printCopies to 2; set the printDuplex to "long edge"',
            ALL, {'copies': '2', 'collate': 'true', 'sides': 'two-sided-long-edge'}, has='|2 true|true|all|device|'),
    printed('on a sheet of A4', [1], DEVICE + '; ' + A4 + 'set the printPaperOrientation to "landscape"',
            told={'media': 'A4'}, has='595,842 landscape|72,72,72,72|1 true|true|all|device|'),
    printed('without colours', [1], DEVICE + '; set the printColors to false', told={'ColorModel': 'Gray'},
            has='|1 true|false|all|device|', colours=False),
    printed('nothing for it', None, prints=''),
    printed('cancelled for it', None, prints='print card 1 of stack "Pages"; cancel printing',
            results=',Cancel,Cancel'),
    printed('no such folder with it', None, into_file('none/y.pdf'), results=FAILED, has='|file:none/y.pdf|'),
)
JOBS = jobs_into_files(1) + PRINTED

# What the script does then (print_check.steps_text). In a dialog a number is a key, a
# text is typed, and a place is clicked, as far from the right and the bottom of the
# dialog as it says: OK is there in the page setup, which Return does not close
RETURN, TAB, ESCAPE, OK = 36, 48, 53, (52, 30)
CHOSEN = '595,842 landscape|72,72,72,72|3 true|false|%s|device'


def steps(parts):
    """parts: those of settings that the engine has saved (settings_parts)."""
    start = 'reset printing; set the printerName to "%s"; ' % ONE
    rest = [(name, parts.get(name, b'')) for name in (b'OSXS', b'OSXP')]
    # (older versions saved the name with a null character at its end, and a space as the
    # name when there was no printer)
    old, none, gone, broken = [saved_settings((b'NMEA', name), *more) for name, more in (
        (ONE.encode() + b'\0', rest), (b' \0', rest), (b'No such printer', rest), (b'No such printer', ()))]
    return (
        ('settings that were saved find their printer', '',
         start + 'set the printCopies to 3; set the printColors to false; get the printerSettings; '
         'reset printing; set the printerSettings to it; tell the printerName', (),
         '[%s] *|3 true|false|all|device' % ONE),
        ('and so do those of older versions', '',
         'reset printing; set the printerSettings to %s; tell the printerName' % old, (),
         '[%s] *|1 true|true|all|device' % ONE),
        ('those that older versions saved without a printer have the default one', '',
         start + 'set the printerSettings to %s; tell the result & "," & the printerName' % none, (),
         '[,%s] *|1 true|true|all|device' % TWO),
        ('the default printer takes the place of one that is not there', '',
         start + 'set the printerName to "No such printer"; '
         'tell the result & "," & the printerName & "," & the printerFeatures', (),
         '[unknown printer,%s,collate,copies,duplex] *|1 true|true|all|device' % TWO),
        ('and also when saved settings are for it', '',
         start + 'set the printerSettings to %s; tell the result & "," & the printerName' % gone, (),
         '[unknown printer,%s] *|1 true|true|all|device' % TWO),
        ('broken settings change nothing', '',
         start + A4 + 'set the printerSettings to %s; tell the result & "," & the printerName' % broken, (),
         '[unknown printer,%s] 595,842 portrait|*|1 true|true|all|device' % ONE),
        # (it starts with all pages, whatever a script has set)
        ('the print dialog starts with what the script has set', 'Print',
         start + A4 + 'set the printPaperOrientation to "landscape"; set the printCopies to 3; '
         'set the printColors to false; set the printRanges to "2-3"; answer printer', (RETURN,),
         '[] ' + CHOSEN % 'all'),
        ('some pages in it', 'Print', 'answer printer', (TAB, '2', TAB, '4', RETURN), '[] ' + CHOSEN % '2-4'),
        ('Cancel in it changes nothing', 'Print', 'answer printer', (ESCAPE,), '[Cancel] ' + CHOSEN % '2-4'),
        ('the page setup keeps what it has no choice of', 'Page Setup',
         'set the printDuplex to "long edge"; answer page setup', (OK,), '[] ' + CHOSEN % '2-4'),
        ('that both sides are printed on, too', '', 'tell the printDuplex', (), '[long edge] ' + CHOSEN % '2-4'),
        ('Cancel in the page setup changes nothing', 'Page Setup', 'answer page setup', (ESCAPE,),
         '[Cancel] ' + CHOSEN % '2-4'),
    )


# ------------------------------------------------------------------- verdicts

def judge_printed(what, lines, queue):
    """The check of what comes to the printer from a job, as (ok, what, detail). lines:
    those of the script; queue: the jobs that the printers have, as (what they are told,
    data)."""
    name, title = what['name'] + ', at the printer', 'The title of %s ' % what['name']
    there = [x for x in queue if x[0].get('job-name', '').startswith(title)]
    if what['printed'] is None or len(there) != 1:
        return what['printed'] is None and not there, name, 'it has %d jobs of that' % len(there)
    told, data = there[0]
    has, wrong = said_of_job(what, line_of(lines, what))
    if not wrong:
        wrong = '; '.join(judge_pages(what, what['printed'], has, data, [TITLE % what['name']])[1] + [
            'its %s is %s, not %s' % (x, told.get(x), y) for x, y in what['told'].items() if told.get(x) != y])
    return not wrong, name, wrong[:1500]


def judge(lines, files, jobs, all_steps, queue=()):
    """The checks of a run, as (ok, what, detail): files is a dict of a job's name to
    what is in its file."""
    results = [x for what in jobs for x in judge_job(what, lines, files.get(what['name']))]
    for_printer = [x for x in jobs if 'printed' in x]
    results += [judge_printed(what, lines, queue) for what in for_printer]
    if for_printer:
        titles = [x[0].get('job-name') for x in queue]
        results.append((len(titles) == len([x for x in for_printer if x['printed']]), 'nothing else comes to a printer',
                        'they have %s' % titles))
    return results + judge_steps(lines, all_steps)


# ------------------------------------------------------------------- dialogs

# (what is in a dialog belongs to another program, so its controls can't be asked for)
DIALOG = '''
on run argv
  tell application "System Events"
    set theProgram to first application process whose unix id is (item 1 of argv as integer)
    set theDialog to first window of theProgram whose subrole is "AXDialog" and name is (item 2 of argv)
    set frontmost of theProgram to true
    set {x, y} to position of theDialog
    set {w, h} to size of theDialog
    return (x as text) & " " & y & " " & w & " " & h
  end tell
end run
'''
TYPE = 'on run argv\ntell application "System Events" to keystroke (item 1 of argv)\nend run'
KEY = '''
ObjC.import("CoreGraphics")
function run(argv) {
  for (const down of [true, false]) {
    $.CGEventPost($.kCGHIDEventTap, $.CGEventCreateKeyboardEvent(null, Number(argv[0]), down))
    delay(0.05)
  }
}
'''
CLICK = '''
ObjC.import("CoreGraphics")
function run(argv) {
  const place = $.CGPointMake(Number(argv[0]), Number(argv[1]))
  for (const kind of [$.kCGEventMouseMoved, $.kCGEventLeftMouseDown, $.kCGEventLeftMouseUp]) {
    $.CGEventPost($.kCGHIDEventTap, $.CGEventCreateMouseEvent(null, kind, place, $.kCGMouseButtonLeft))
    delay(0.1)
  }
}
'''


class Mac:
    """The dialogs on the screen that the check runs on (print_check.answer_dialogs)."""
    pause = 2

    def script(self, text, *args, language='AppleScript'):
        """(whether a script did what it should, what it said)"""
        ran = subprocess.run(['osascript', '-l', language, '-e', text] + [str(x) for x in args],
                             stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, timeout=60)
        return ran.returncode == 0, ran.stdout.decode('utf-8', 'replace')

    def dialog(self, process, title):
        """Where the dialog of a process with this title is, which gets the keys then:
        its left, top, width and height; or None."""
        there, said = self.script(DIALOG, process, title)
        return [int(x) for x in said.split()] if there else None

    def use(self, dialog, action):
        """Presses a key, types a text or clicks a place."""
        if isinstance(action, str):
            return self.script(TYPE, action)[0]
        if isinstance(action, int):
            return self.script(KEY, action, language='JavaScript')[0]
        left, top, width, height = dialog
        return self.script(CLICK, left + width - action[0], top + height - action[1], language='JavaScript')[0]


# ------------------------------------------------------------------ printers

# What CUPS says of a job
JOB_TEST = '''{
  NAME "job"
  OPERATION Get-Job-Attributes
  GROUP operation-attributes-tag
  ATTR charset attributes-charset utf-8
  ATTR naturalLanguage attributes-natural-language en
  ATTR uri job-uri $uri
  ATTR name requesting-user-name $user
}
'''


def command(*words, must=True):
    """What a command prints. must: whether it has to succeed."""
    env = dict(os.environ, LC_ALL='C')
    return subprocess.run(words, stdout=subprocess.PIPE, check=must, timeout=60, env=env).stdout


def has_printers():
    return b'device for ' in command('lpstat', '-v', must=False)


def add_printers():
    for queue, name in PRINTERS:
        command('sudo', 'lpadmin', '-p', queue, '-D', name, '-E', '-v', NOWHERE, '-P', PPD)
    command('sudo', 'lpadmin', '-d', PRINTERS[1][0])
    command('sudo', 'cupsdisable', PRINTERS[1][0])


def remove_printers():
    for queue, _ in PRINTERS:
        command('sudo', 'cancel', '-a', '-x', queue, must=False)
        command('sudo', 'lpadmin', '-x', queue, must=False)


# What a script does first when there is a printer, while there was none as the engine
# started. (The settings are for steps().)
FIRST_STEPS = (
    asked_when_needed(add_printers, TWO,
                      'put the printerSettings into URL ("binfile:" & $OXT_PRINT_CHECK_OUT & "/settings"); '),
)


def queued(folder):
    """The jobs that the printers have, one after the other: (what the printer is told,
    by its names in CUPS; the file, which stays in the folder too)."""
    test = os.path.join(folder, 'job.test')
    with open(test, 'w', encoding='ascii') as f:
        f.write(JOB_TEST)
    jobs, listed = [], command('lpstat', '-o', must=False)
    for number in sorted(int(x) for x in re.findall(rb'^\S+-(\d+)\s', listed, re.MULTILINE)):
        said = command('ipptool', '-tv', 'ipp://localhost/jobs/%d' % number, test, must=False)
        said = said.decode('utf-8', 'replace')
        # (a job that prints nothing has no file)
        data = command('sudo', 'cat', '/var/spool/cups/d%05d-001' % number, must=False)
        for end, what in (('txt', said.encode()), ('pdf', data)):
            with open(os.path.join(folder, 'printed %d.%s' % (number, end)), 'wb') as f:
                f.write(what)
        jobs.append((dict(re.findall(r'^\s+([\w.-]+) \([^)]*\) = (.*)$', said, re.MULTILINE)), data))
    return jobs


# ----------------------------------------------------------------------- run

def files_of(folder, jobs):
    files = {}
    for name in [x['name'] for x in jobs]:
        if os.path.isfile(os.path.join(folder, name + '.pdf')):
            with open(os.path.join(folder, name + '.pdf'), 'rb') as f:
                files[name] = f.read()
    return files


def saved_in(folder):
    """The parts of the settings that the script has saved in the folder."""
    try:
        with open(os.path.join(folder, 'settings'), 'rb') as f:
            return settings_parts(f.read())
    except OSError:
        return {}


def run(engine, out):
    desk, results = Mac(), []
    before, first, folder = (os.path.join(out, x) for x in ('before', 'first', 'printed'))
    for x in (before, first, folder):
        os.mkdir(x)
    failed, lines = run_script(engine, before, WITHOUT, WITHOUT_STEPS, desk)
    results += failed + judge(lines, files_of(before, WITHOUT), WITHOUT, WITHOUT_STEPS)
    try:
        failed, lines = run_script(engine, first, (), FIRST_STEPS, desk, printer=TWO)
        results += failed + judge_steps(lines, FIRST_STEPS)
        then = steps(saved_in(first))
        failed, lines = run_script(engine, folder, JOBS, then, desk, printer=ONE, more=TWO, queue=TWO)
        queue = queued(folder)
    finally:
        remove_printers()
    return results + failed + judge(lines, files_of(folder, JOBS), JOBS, then, queue)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--engine', required=True, help='the standalone engine to run')
    ap.add_argument('--out', help='the folder for what it prints and writes')
    args = ap.parse_args(argv)
    if sys.platform != 'darwin':
        log('This check is for a Mac only')
        return 0
    if has_printers():
        log('FAIL this Mac has a printer already, and the check needs one without')
        return 1
    return check(lambda out: run(os.path.abspath(args.engine), out), args.out)


if __name__ == '__main__':
    sys.stdout.reconfigure(encoding='utf-8', errors='replace')
    sys.exit(main())
