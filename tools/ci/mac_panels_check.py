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

"""Check what a script gets from the panels of macOS for files, folders and colours.

  python3 tools/ci/mac_panels_check.py --engine FILE [--log FILE] [--only WORDS]...

--engine is the program in Standalone-Community.app. It opens the panels of "answer
file", "answer folder", "ask file" and "answer color", over everything and as sheets,
and keys are pressed in them as somebody would: a file is chosen by its first letter,
all of them with Command-A, a name is typed. Each of CHECKS says what it is about, and
has what the script got from the releases up to now.

It types, so nobody can use the computer meanwhile, and the language must be English.
The engine runs tools/ci/clipboard-exchange-check.livecodescript, which does the steps
of the check. Exit status 0 when every check passed, 1 otherwise.
"""

import base64
import os
import shutil
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from clipboard_exchange import Test, WINDOW, Wrong, arguments, checks_of, log, report, run, same  # noqa: E402
from mac_print_check import ESCAPE, RETURN, Mac  # noqa: E402

CHECKS = []
check = checks_of(CHECKS)

# What is done in a panel: a number is a key, a text is typed, and these. NEXT waits for
# one more panel of the same script
ALL, NEXT = ('everything',), ('the next one',)

# What the panel is, once it is there: a dialog of the engine's own, or the sheet of a
# window. (What is in it belongs to another program, so its controls can't be asked for)
OPENED = '''
on run argv
  tell application "System Events"
    set theProgram to first application process whose unix id is (item 1 of argv as integer)
    set thePanel to %s
    set frontmost of theProgram to true
    return name of thePanel
  end tell
end run
'''
PANELS = {
    'panel': 'first window of theProgram whose subrole is "AXDialog"',
    'sheet': 'sheet 1 of (first window of theProgram whose name is "%s")' % WINDOW,
    'colours': 'first window of theProgram whose name is "Colors"',
}
EVERYTHING = 'tell application "System Events" to keystroke "a" using command down'


class Panels(Mac):
    """The panels on the screen that the check runs on."""
    # (the names of the files come from another program, some time after the panel)
    pause = 2
    # How long a panel may take to open
    patience = 20

    def opened(self, process, kind):
        """The title of the panel that a process has opened, which gets the keys then, or
        None when there is none yet."""
        there, said = self.script(OPENED % PANELS[kind], process)
        return said.rstrip('\n') if there else None

    def press(self, action):
        return self.script(EVERYTHING)[0] if action == ALL else self.use(None, action)


class PanelTest(Test):
    """An engine whose panels are answered, and a folder with the files to choose from."""
    def __init__(self, engine, desk=None):
        super().__init__(engine, {})
        self.desk = desk or Panels()
        # (/tmp and what it leads to, /private/tmp, are both names that a script may have)
        self.files = tempfile.mkdtemp(prefix='oxt-panels-', dir='/tmp')
        self.made = False

    def close_screen(self):
        shutil.rmtree(self.files, ignore_errors=True)

    def make_files(self):
        """The folder's files. The engine makes the aliases and the file with a type"""
        for name in ('texts/a text.txt', 'texts/b data.dat', 'two/one.txt', 'two/two.dat', 'far/target.txt',
                     'far/target.dat', 'far/for both.txt', 'folders/inside/x', 'save/there.txt',
                     'Gr\u00fc\u00dfe \u20ac/\u00e4rger.txt', 'apps/p app.app/Contents/x', 'apps/q folder/x'):
            path = self.at(name)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, 'w') as f:
                f.write('x')
        os.symlink('a text.txt', self.at('texts/c link.txt'))
        os.symlink('none.txt', self.at('texts/d broken.txt'))
        for alias, target in (('texts/e alias', 'far/target.txt'), ('texts/f alias', 'far/target.dat'),
                              ('folders/way out', 'far')):
            same(self.do('create alias %s to %s\nsay the result' % (self.named_at(alias), self.named_at(target))), b'',
                 'the result of "create alias"')
        same(self.do('set the fileType to "ttxtTEXT"\nput "x" into URL ("binfile:" & %s)\nsay the result\n'
                     'set the fileType to "????????"' % self.named_at('texts/g typed')), b'', 'the result of "put"')
        self.made = True

    def at(self, name):
        return os.path.join(self.files, name)

    def named_at(self, name, before=''):
        """The path of one of the files in a script"""
        return expression(before + self.at(name))

    def panel(self, opens, *actions, kind='panel'):
        """What a script has after the line that opens a panel, which these actions
        answer: what it got, and after a "|" the result. The folder of the check is "*"."""
        if not self.made:
            self.make_files()
        script = 'put empty into it\n%s\nsay textEncode(it & "|" & the result, "UTF-8")' % opens
        self.titles = []
        pool = ThreadPoolExecutor(1)
        said = pool.submit(self.do, script)
        try:
            self.answer(said, actions, kind)
            return said.result().decode('utf-8').replace(self.files, '*')
        finally:
            pool.shutdown()

    def answer(self, said, actions, kind):
        """Answers the panels of a script, until it has said what it got"""
        for actions in rounds(actions):
            end, title = time.time() + self.desk.patience, None
            while title is None and not said.done():
                if time.time() > end:
                    self.engine.stop()
                    raise Wrong('no %s opened' % kind)
                title = self.desk.opened(self.engine.proc.pid, kind)
            self.titles.append(title)
            time.sleep(self.desk.pause)
            for action in actions:
                if said.done():
                    break
                if not self.desk.press(action):
                    raise Wrong('%s could not be pressed' % (action,))
                time.sleep(0.3)


def rounds(actions):
    """The actions for each of the panels"""
    out = [[]]
    for action in actions:
        if action == NEXT:
            out.append([])
        else:
            out[-1].append(action)
    return out


def expression(text):
    """A text in a script, whose file holds native text"""
    if text.isascii():
        return '"%s"' % text
    return 'textDecode(base64Decode("%s"), "UTF-8")' % base64.b64encode(text.encode()).decode()


# ------------------------------------------------------------------- files

@check('a file is chosen')
def file_chosen(test):
    same(test.panel('answer file "Which?" with ' + test.named_at('texts'), 'a', RETURN), '*/texts/a text.txt|')


@check('the path of a file is there, and the panel opens at its folder')
def file_path(test):
    same(test.panel('answer file "Which?" with ' + test.named_at('texts/b data.dat'), 'a', RETURN),
         '*/texts/a text.txt|')


@check('no file is chosen')
def file_cancelled(test):
    same(test.panel('answer file "Which?" with ' + test.named_at('texts'), ESCAPE), '|Cancel')


@check('the panel has the title that it is given')
def file_title(test):
    test.panel('answer file "Which?" with %s titled "A title"' % test.named_at('texts'), ESCAPE)
    same(test.titles, ['A title'], 'the title')


@check('several files are chosen')
def files_chosen(test):
    same(test.panel('answer files "Which?" with ' + test.named_at('two'), ALL, RETURN), '*/two/one.txt\n*/two/two.dat|')


@check('a link is chosen')
def link_chosen(test):
    same(test.panel('answer file "Which?" with ' + test.named_at('texts'), 'c', RETURN), '*/texts/c link.txt|')


@check('an alias is chosen, and the script gets what it is for')
def alias_chosen(test):
    same(test.panel('answer file "Which?" with ' + test.named_at('texts'), 'e', RETURN), '*/far/target.txt|')


@check('a folder and a file with letters of other languages')
def letters(test):
    same(test.panel('answer file "Which?" with ' + test.named_at('Gr\u00fc\u00dfe \u20ac'), ALL, RETURN),
         '*/Gr\u00fc\u00dfe \u20ac/\u00e4rger.txt|')


@check('/private before the path')
def private_file(test):
    same(test.panel('answer file "Which?" with ' + test.named_at('texts', '/private'), 'a', RETURN),
         '*/texts/a text.txt|')


@check('files of a type, by their suffix')
def files_by_suffix(test):
    same(test.panel('answer files "Which?" with %s with type "Texts|txt"' % test.named_at('texts'), ALL, RETURN),
         '*/texts/a text.txt\n*/texts/c link.txt\n*/far/target.txt|')


@check('files of a type, by its four letters')
def files_by_letters(test):
    same(test.panel('answer files "Which?" with %s with type "Typed||TEXT"' % test.named_at('texts'), ALL, RETURN),
         '*/texts/g typed|')
    same(test.panel('answer files "Which?" with %s of type "TEXT"' % test.named_at('texts'), ALL, RETURN),
         '*/texts/g typed|')


@check('files of two types, of which the first is asked for')
def files_of_two_types(test):
    same(test.panel('answer files "Which?" with %s with type "Data|dat" or type "Texts|txt"' % test.named_at('texts'),
                    ALL, RETURN), '*/texts/b data.dat\n*/far/target.dat|Data')


@check('an app is a file, and has its own type')
def app_chosen(test):
    same(test.panel('answer file "Which?" with %s with type "Apps|app"' % test.named_at('apps'), 'p', RETURN),
         '*/apps/p app.app|')


# ------------------------------------------------------------------- folders

@check('a folder is chosen: the one that the panel opens at')
def folder_chosen(test):
    for name in ('folders', 'folders/'):
        same(test.panel('answer folder "Which?" with ' + test.named_at(name), RETURN), '*/folders|')
    same(test.panel('answer folder "Which?" with ' + test.named_at('folders', '/private'), RETURN), '*/folders|')


@check('a folder is chosen: one in that')
def folder_inside(test):
    same(test.panel('answer folder "Which?" with ' + test.named_at('folders'), 'i', RETURN), '*/folders/inside|')


@check('an alias of a folder is chosen')
def folder_alias(test):
    same(test.panel('answer folder "Which?" with ' + test.named_at('folders'), 'w', RETURN), '*/far|')


@check('no folder is chosen')
def folder_cancelled(test):
    same(test.panel('answer folder "Which?" with ' + test.named_at('folders'), ESCAPE), '|Cancel')


# ------------------------------------------------------------------- a new file

@check('a new file has the name that is there')
def name_there(test):
    same(test.panel('ask file "Where?" with ' + test.named_at('save/name.txt'), RETURN), '*/save/name.txt|')
    same(test.titles, ['Where?'], 'the title')
    same(test.panel('ask file "Where?" with ' + test.named_at('save/name.txt', '/private'), RETURN), '*/save/name.txt|')


@check('a new file has the name that is typed')
def name_typed(test):
    same(test.panel('ask file "Where?" with ' + test.named_at('save/name.txt'), 'other', RETURN), '*/save/other.txt|')


@check('a new file in a folder')
def folder_for_name(test):
    same(test.panel('ask file "Where?" with ' + test.named_at('save'), RETURN), '*/save/Untitled|')


@check('a new file without a folder: it is the last one')
def last_folder(test):
    test.panel('ask file "Where?" with ' + test.named_at('save/name.txt'), RETURN)
    same(test.panel('ask file "Where?" with "again.txt"', RETURN), '*/save/again.txt|')


@check('a new file with letters of other languages')
def name_letters(test):
    name = 'Gr\u00fc\u00dfe \u20ac/\u00fcbung.txt'
    same(test.panel('ask file "Where?" with ' + test.named_at(name), RETURN), '*/%s|' % name)


@check('a new file of one type or another')
def name_types(test):
    same(test.panel('ask file "Where?" with %s with type "Texts|txt" or type "Data|dat"' %
                    test.named_at('save/name.txt'), RETURN), '*/save/name.txt|Texts')


@check('no new file')
def name_cancelled(test):
    same(test.panel('ask file "Where?" with ' + test.named_at('save/name.txt'), ESCAPE), '|Cancel')


# ------------------------------------------------------------------- sheets

@check('as sheets: a file, a folder and a new file')
def sheets(test):
    for opens, actions, got in (
            ('answer file "Which?" with ' + test.named_at('texts'), ('a', RETURN), '*/texts/a text.txt|'),
            ('answer folder "Which?" with ' + test.named_at('folders'), ('i', RETURN), '*/folders/inside|'),
            ('ask file "Where?" with ' + test.named_at('save/name.txt'), (RETURN,), '*/save/name.txt|'),
            ('answer file "Which?" with ' + test.named_at('texts'), (ESCAPE,), '|Cancel'),
            ('ask file "Where?" with ' + test.named_at('save/name.txt'), (ESCAPE,), '|Cancel')):
        same(test.panel(opens + ' as sheet', *actions, kind='sheet'), got)


@check('a sheet right after another')
def two_sheets(test):
    one, two = ('ask file "Where?" with %s as sheet' % test.named_at('save/%s.txt' % x) for x in ('one', 'two'))
    same(test.panel(one + '\nput it into tFirst\n' + two + '\nput tFirst & "," & it into it',
                    RETURN, NEXT, RETURN, kind='sheet'), '*/save/one.txt,*/save/two.txt|')


# ------------------------------------------------------------------- colours

@check('a colour: the one that is there, and none')
def colour(test):
    same(test.panel('answer color with "10,120,230"', RETURN, kind='colours'), '10,120,230|')
    same(test.panel('answer color with "10,120,230"', ESCAPE, kind='colours'), '|Cancel')


def main(argv=None):
    args = arguments(__doc__.split('\n\n')[0]).parse_args(argv)
    if sys.platform != 'darwin':
        log('This check is for a Mac only')
        return 0
    engine = os.path.abspath(args.engine)
    if not os.path.isfile(engine):
        log('FAIL missing: %s' % engine)
        return 1
    return report(run(PanelTest(engine), CHECKS, args.only), args.log)


if __name__ == '__main__':
    sys.stdout.reconfigure(encoding='utf-8', errors='replace')
    sys.exit(main())
