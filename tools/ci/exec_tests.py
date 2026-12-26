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

"""The legacy engine tests of engine/exec-tests, made into LiveCode Script
tests that tools/ci/run_engine_tests.py runs as its "exec" suite.

  python3 tools/ci/exec_tests.py [--out DIR]

engine/exec-tests holds 324 .test files (about 1,300 checks of the
engine's functions and commands: dates, files, filters, maths, strings,
the interface...) written for LiveCode 5.5's test framework,
engine/exec-tests/framework.livecode. That stack turned them into one
script, deployed it as a Windows standalone, and was never run by any
build; until this, neither were the tests.

A .test file is a list of blocks:

    setup ["description"]
    <script lines>
    test <expression>            checks that the expression is true
    test-error <expression>      checks that evaluating it throws
    test-no-error <expression>   checks that evaluating it does not throw
    <script lines>
    teardown

This writes each file as a .livecodescript in the form of tests/lcs (one
"on TestBlock<n>" handler for each block, each check a TestAssert named
by its line) under the same folder names, so that the tests are named
"exec: <folder>/<file>: TestBlock<n>". The framework's own differences are
kept where they cannot change a result: each block runs with a new stack
"Test", never opened, as the default stack, as the framework's template
did, and use
"revLibURL" loads the Internet library from ide-support. One is not: the
framework checked a test-error line against "__error__", a variable it
never set, so every test-error line failed there; here it checks the
error it caught.

A check of the framework's was no command of its own, so what it checked
left "the result" as it was, for the next line to check ("test the result
is "bad key""). A TestAssert is one, and empties it: so each check keeps
the result that its expression left, and gives it back (keepResult).

The tests of engine/exec-tests/network need the internet, and skip
themselves without it (TestSkipIfNot "internet"). The blocks of
NEEDS_WINDOWS and NEEDS_CLIPBOARD skip themselves in an engine that runs
with -ui (TestSkipIfNot "ui"), and run_engine_tests.py --xvfb runs them on
a screen.
"""

import argparse
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
SOURCE = os.path.join(REPO, 'engine', 'exec-tests')
OUT = os.path.join(REPO, '_tests', '_exec')
NEEDS_INTERNET = ('network',)
# Files whose blocks cannot run here, each skipped with its reason
SKIP = {
    'engine/ExecWaitUntil': 'waits until the millisecs equal one value 2 ms ahead, a moment the engine '
                            'need not see, so the wait can last for ever',
}
# Blocks that click, move the mouse, press keys, look at the focus or at the
# screen, or know only the environment of an engine with windows
NEEDS_WINDOWS = tuple('interface/' + x for x in (
    'EvalClickChar 1', 'EvalClickCharChunk 1', 'EvalClickChunk 1', 'EvalClickField 1', 'EvalClickH 1',
    'EvalClickLine 1', 'EvalClickLoc 1', 'EvalClickText 1', 'EvalClickV 1', 'EvalCommandKey 2',
    'EvalControlKey 2', 'EvalGlobalLoc 1', 'EvalLocalLoc 1', 'EvalOptionKey 2', 'EvalShiftKey 2',
    'ExecChooseTool 1', 'ExecClickCmd 1', 'ExecFocusOn 1', 'ExecFocusOnNothing 1')) + ('legacy/EvalLicensed 1',)
# Blocks that need a clipboard, which the engine has not with -ui on Linux
NEEDS_CLIPBOARD = tuple('pasteboard/' + x for x in (
    'ExecCopy 1', 'ExecCopyObject 1', 'ExecCut 1', 'ExecCutObject 1', 'ExecPaste 1'))


class ConvertError(Exception):
    pass


def lcs_string(text):
    """text as a LiveCode string literal (it has no quote characters of its
    own: they are written as 'quote')."""
    parts = text.split('"')
    return ' & quote & '.join('"%s"' % p for p in parts)


def convert(text, module, name):
    """The .test file text as a LiveCode Script test file."""
    out = ['script "exec_%s_%s"' % (re.sub(r'\W', '_', module), re.sub(r'\W', '_', name)),
           '-- Made by tools/ci/exec_tests.py from engine/exec-tests/%s/%s.test;' % (module, name),
           '-- do not edit: change the .test file.',
           '',
           'local sOldDefault',
           '',
           'on TestSetup']
    if module in NEEDS_INTERNET:
        out.append('   TestSkipIfNot "internet"')
    out += ['   put the defaultStack into sOldDefault',
            '   if there is a stack "Test" then delete stack "Test"',
            '   create stack "Test"',
            'end TestSetup',
            '',
            'on TestTeardown',
            '   if there is a stack "Test" then delete stack "Test"',
            '   if sOldDefault is not empty and there is a stack sOldDefault then',
            '      set the defaultStack to sOldDefault',
            '   end if',
            'end TestTeardown',
            '',
            '-- use "revLibURL": the Internet library, as the framework inserted it',
            'private command use pLibrary',
            '   if pLibrary is "revLibURL" and not TestIsInStandalone() then',
            '      send "extensionInitialize" to stack (TestGetEngineRepositoryPath() & "/ide-support/revliburl.livecodescript")',
            '   end if',
            'end use',
            '',
            '-- gives "the result" back to the block (see exec_tests.py)',
            'private command keepResult pResult',
            '   return pResult',
            'end keepResult',
            '',
            '-- the framework\'s log, as a diagnostic',
            'private command log pMessage',
            '   TestDiagnostic pMessage',
            'end log',
            '']
    block = 0
    inside = False
    for number, raw in enumerate(text.splitlines(), 1):
        line = raw.rstrip()
        word = line.split(None, 1)[0] if line.strip() else ''
        rest = line.strip()[len(word):].strip()
        if word == 'setup':
            if inside:
                raise ConvertError('line %d: setup inside a block' % number)
            block += 1
            inside = True
            out.append('on TestBlock%d' % block)
            out.append('   local ___temp___, ___error___, ___result___')
            if '%s/%s' % (module, name) in SKIP:
                out.append('   TestSkip "block %d", %s' % (block, lcs_string(SKIP['%s/%s' % (module, name)])))
                out.append('   exit TestBlock%d' % block)
            needs = '%s/%s %d' % (module, name, block)
            if needs in NEEDS_WINDOWS:
                out.append('   TestSkipIfNot "ui"')
            elif needs in NEEDS_CLIPBOARD:
                out.append('   if the platform is "Linux" then TestSkipIfNot "ui"')
            # (the runner sets the default stack to the test's own after
            # TestSetup; the framework ran each block with "Test" as it)
            out.append('   set the defaultStack to "Test"')
            description = rest[1:-1].strip() if rest.startswith('"') and rest.endswith('"') else rest
            out.append('   TestDiagnostic %s' % lcs_string('%s/%s: %s' % (module, name, description or 'functionality')))
        elif word == 'teardown':
            if not inside:
                raise ConvertError('line %d: teardown outside a block' % number)
            inside = False
            out.append('end TestBlock%d' % block)
            out.append('')
        elif not inside:
            # a comment between blocks ("--- DOES NOT SEEM TO WORK!!") stays one
            if line.strip().startswith(('--', '#', '//')):
                out.append(line.strip() if line.strip().startswith('--') else '-- ' + line.strip())
            elif line.strip():
                raise ConvertError('line %d: outside a block: %s' % (number, line.strip()))
        elif word == 'test':
            out.append('   put (%s) into ___temp___' % rest)
            out.append('   put the result into ___result___')
            out.append('   TestAssert %s, ___temp___' % lcs_string('line %d: %s' % (number, rest)))
            out.append('   keepResult ___result___')
        elif word in ('test-error', 'test-no-error'):
            out.append('   put empty into ___error___')
            out.append('   try')
            out.append('      put (%s) into ___temp___' % rest)
            out.append('   catch ___error___')
            out.append('   end try')
            out.append('   put the result into ___result___')
            check = 'is not empty' if word == 'test-error' else 'is empty'
            what = 'throws' if word == 'test-error' else 'does not throw'
            out.append('   TestAssert %s, ___error___ %s' % (lcs_string('line %d: %s %s' % (number, rest, what)), check))
            out.append('   keepResult ___result___')
        else:
            out.append(line)
    if inside:
        raise ConvertError('no teardown at the end')
    if block == 0:
        return None
    return '\n'.join(out) + '\n'


def write_all(source=SOURCE, out_dir=OUT):
    """Writes every .test file under source as a test file under out_dir.
    Returns (written, [(test file, error)], [test files with no blocks])."""
    written, errors, empty = 0, [], []
    for folder, dirs, files in os.walk(source):
        dirs.sort()
        for f in sorted(files):
            if not f.endswith('.test'):
                continue
            path = os.path.join(folder, f)
            module = os.path.relpath(folder, source).replace('\\', '/')
            name = f[:-len('.test')]
            with open(path, encoding='utf-8', errors='replace') as fh:
                text = fh.read()
            try:
                script = convert(text, module, name)
            except ConvertError as e:
                errors.append((os.path.relpath(path, source).replace('\\', '/'), str(e)))
                continue
            if script is None:
                empty.append(os.path.relpath(path, source).replace('\\', '/'))
                continue
            target = os.path.join(out_dir, module, name + '.livecodescript')
            os.makedirs(os.path.dirname(target), exist_ok=True)
            with open(target, 'w', encoding='utf-8', newline='\n') as fh:
                fh.write(script)
            written += 1
    return written, errors, empty


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--out', default=OUT)
    args = ap.parse_args(argv)
    written, errors, empty = write_all(out_dir=args.out)
    print('%d test files written to %s' % (written, args.out))
    for path in empty:
        print('no tests in %s' % path)
    for path, error in errors:
        print('not converted: %s: %s' % (path, error))
    return 1 if errors else 0


if __name__ == '__main__':
    sys.exit(main())
