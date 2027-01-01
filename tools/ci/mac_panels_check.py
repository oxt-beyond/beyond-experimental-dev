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
the next one as well with Shift and the arrow down, a name is typed. Each of CHECKS says
what it is about, and has what the script got from the releases up to now.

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
import unicodedata
from concurrent.futures import ThreadPoolExecutor, wait

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from clipboard_exchange import Test, WINDOW, Wrong, arguments, checks_of, log, report, run, same  # noqa: E402
from mac_print_check import ESCAPE, RETURN, Mac  # noqa: E402

CHECKS = []
check = checks_of(CHECKS)

# What is done in a panel: a number is a key, a text is typed, and these. MORE has the
# next file as well, AWAY goes to another program and comes back, and NEXT waits for one
# more panel of the same script
MORE, AWAY, NEXT = ('one more file',), ('away and back',), ('the next panel',)

# What the panel is, once it is there: a dialog of the engine's own, or the sheet of a
# window. (What is in it belongs to another program, so its controls can't be asked for.
# The panel for colours hides as long as another program is in front)
OPENED = '''
on run argv
  tell application "System Events"
    set theProgram to first application process whose unix id is (item 1 of argv as integer)
    set frontmost of theProgram to true
    set thePanel to %s
    return name of thePanel
  end tell
end run
'''
PANELS = {
    'panel': 'first window of theProgram whose subrole is "AXDialog"',
    'sheet': 'sheet 1 of (first window of theProgram whose name is "%s")' % WINDOW,
    'colours': 'first window of theProgram whose name is "Colors"',
}
# (the arrow down. Command-A has all files only in a program whose menus have it, and a
# standalone has no menus)
ONE_MORE = 'tell application "System Events" to key code 125 using shift down'
AWAY_AND_BACK = '''
on run argv
  tell application "System Events"
    set theProgram to first application process whose unix id is (item 1 of argv as integer)
    set frontmost of (first application process whose name is "Finder") to true
    delay 2
    if frontmost of theProgram then error "it is still in front"
    set frontmost of theProgram to true
    delay 2
  end tell
end run
'''


class Panels(Mac):
    """The panels on the screen that the check runs on."""
    # How long a panel is left alone before its first key, and how long when that was not
    # enough: the names of the files come from another program, some time after the panel
    pauses = 3, 8, 15
    # How long a panel may take to open, and to close after its last key
    to_open, to_close = 20, 8

    def opened(self, process, kind):
        """The title of the panel that a process has opened, which gets the keys then, or
        None when there is none yet."""
        there, said = self.script(OPENED % PANELS[kind], process)
        return said.rstrip('\n') if there else None

    def press(self, process, action):
        if action == AWAY:
            return self.script(AWAY_AND_BACK, process)[0]
        return self.script(ONE_MORE)[0] if action == MORE else self.use(None, action)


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
        os.symlink('../far/for both.txt', self.at('texts/c link.txt'))
        os.symlink('none.txt', self.at('texts/d broken.txt'))
        os.symlink('../far', self.at('folders/a link'))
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
        answer: what it got, and after a "|" the result. The folder of the check is "*",
        by whichever of its two names the panel gives it."""
        if not self.made:
            self.make_files()
        script = 'put empty into it\n%s\nsay textEncode(it & "|" & the result, "UTF-8")' % opens
        for pause in self.desk.pauses:
            got, stayed = self.answered(script, actions, kind, pause)
            if not stayed:
                break
            log('NOTE a %s stayed open, whose first key came %s seconds after it' % (kind, pause))
        return got.replace('/private' + self.files, '*').replace(self.files, '*')

    def answered(self, script, actions, kind, pause):
        """What a script says whose panels are answered, and whether one stayed open after its
        last key. So one does that had its keys before its files. It is closed then."""
        self.titles = []
        pool = ThreadPoolExecutor(1)
        said = pool.submit(self.do, script)
        try:
            for of_this_panel in rounds(actions):
                self.answer(said, of_this_panel, kind, pause)
            stayed = not over(said, self.desk.to_close)
            while stayed and not said.done():
                self.press(ESCAPE)
                over(said, 1)
            return said.result().decode('utf-8'), stayed
        finally:
            pool.shutdown()

    def answer(self, said, actions, kind, pause):
        """Waits for a panel of a script and does this in it, as long as the script waits"""
        end, title = time.time() + self.desk.to_open, None
        while title is None and not said.done():
            if time.time() > end:
                self.engine.stop()
                raise Wrong('no %s opened' % kind)
            title = self.desk.opened(self.engine.proc.pid, kind)
        self.titles.append(title)
        time.sleep(pause)
        for action in actions:
            if said.done():
                break
            self.press(action)
            time.sleep(0.3)

    def press(self, action):
        if not self.desk.press(self.engine.proc.pid, action):
            raise Wrong('%s could not be pressed' % (action,))


def over(said, seconds):
    """Whether a script has said what it got, so many seconds from now at the latest"""
    return bool(wait([said], seconds).done)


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

# The files after the one that is chosen, as many as there are
REST = [MORE] * 7 + [RETURN]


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
    same(test.panel('answer files "Which?" with ' + test.named_at('two'), 'o', MORE, RETURN),
         '*/two/one.txt\n*/two/two.dat|')


@check('a link is chosen, and the script gets what it leads to')
def link_chosen(test):
    same(test.panel('answer file "Which?" with ' + test.named_at('texts'), 'c', RETURN), '*/far/for both.txt|')


@check('an alias is chosen, and the script gets what it is for')
def alias_chosen(test):
    same(test.panel('answer file "Which?" with ' + test.named_at('texts'), 'e', RETURN), '*/far/target.txt|')


@check('a folder and a file with letters of other languages')
def letters(test):
    same(test.panel('answer file "Which?" with ' + test.named_at('Gr\u00fc\u00dfe \u20ac'), 'a', RETURN),
         '*/Gr\u00fc\u00dfe \u20ac/\u00e4rger.txt|')


@check('/private before the path')
def private_file(test):
    same(test.panel('answer file "Which?" with ' + test.named_at('texts', '/private'), 'a', RETURN),
         '*/texts/a text.txt|')


@check('files of a type, by their suffix')
def files_by_suffix(test):
    got = test.panel('answer files "Which?" with %s with type "Texts|txt"' % test.named_at('texts'), 'a', *REST)
    # (whether macOS takes a link along with the files around it differs from one run to the next)
    same(got.replace('*/far/for both.txt\n', ''), '*/texts/a text.txt\n*/far/target.txt|')


@check('files of a type, by its four letters')
def files_by_letters(test):
    for types in ('with type "Typed||TEXT"', 'of type "TEXT"'):
        same(test.panel('answer files "Which?" with %s %s' % (test.named_at('texts'), types), 'a', *REST),
             '*/texts/g typed|')


@check('files of two types, of which the first is asked for')
def files_of_two_types(test):
    same(test.panel('answer files "Which?" with %s with type "Data|dat" or type "Texts|txt"' % test.named_at('texts'),
                    'a', *REST), '*/texts/b data.dat\n*/far/target.dat|Data')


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


@check('an alias of a folder is chosen, or a link to it')
def folder_alias(test):
    for letter in 'wa':
        same(test.panel('answer folder "Which?" with ' + test.named_at('folders'), letter, RETURN), '*/far|')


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
    # (macOS gives the accents of a new name as characters of their own, and those of its
    # folder in one way or the other)
    got = test.panel('ask file "Where?" with ' + test.named_at('Gr\u00fc\u00dfe \u20ac/\u00fcbung.txt'), RETURN)
    same(unicodedata.normalize('NFC', got), '*/Gr\u00fc\u00dfe \u20ac/\u00fcbung.txt|')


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


@check('a colour: somebody goes to another program and comes back, and afterwards Escape is the window\'s again')
def colour_and_escape(test):
    same(test.panel('answer color with "10,120,230"', AWAY, ESCAPE, kind='colours'), '|Cancel')
    test.do('set the script of this card of stack "Exchange" to "on escapeKey" & return & '
            '"set the uEscape of this stack to true" & return & "end escapeKey"\n'
            'set the uEscape of stack "Exchange" to false\nfocus on nothing')
    test.press(ESCAPE)
    got = test.do('repeat 100 times\n'
                  'if the uEscape of stack "Exchange" then exit repeat\n'
                  'wait 20 milliseconds with messages\n'
                  'end repeat\n'
                  'say the uEscape of stack "Exchange"\n'
                  'set the script of this card of stack "Exchange" to empty')
    same(got, b'true', 'whether the window got the key')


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
