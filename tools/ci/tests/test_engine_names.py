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

"""The engine's names begin with OXT and no longer with MC, and the old ones
that extensions know are still offered (docs/development/engine-names.md).

  python3 -m unittest discover -s tools/ci/tests
"""

import contextlib
import io
import os
import re
import subprocess
import sys
import tempfile
import unittest

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
sys.path.insert(0, os.path.join(REPO, 'tools'))
sys.path.insert(0, os.path.join(REPO, 'util'))

import old_names  # noqa: E402
import rename_engine_names as names  # noqa: E402

LIST = os.path.join(REPO, 'engine', 'old-names.txt')


def read(*path):
    with open(os.path.join(REPO, *path), encoding='utf-8', errors='replace') as f:
        return f.read()


class ANameTest(unittest.TestCase):
    def test_a_name_gets_the_new_beginning(self):
        for old, new in (('MCStack', 'OXTStack'), ('MCscreen', 'OXTscreen'), ('kMCTrue', 'kOXTTrue'),
                         ('__MCString', '__OXTString'), ('MC_DLLEXPORT', 'OXT_DLLEXPORT'), ('MCS_open', 'OXTS_open'),
                         ('MCGContextRef', 'OXTGContextRef'), ('s_MCthing', 's_OXTthing'),
                         ('MCCStringFree', 'OXTCStringFree'), ('com_runrev_livecode_MCWindow', 'OXTWindow'),
                         ('com_livecode_MCObjcDelegate', 'OXTObjcDelegate')):
            self.assertEqual(names.new_name(old), new)
            self.assertEqual(names.new_name(new), new)

    def test_a_name_that_others_know_stays(self):
        for name in ('MCExternalInitialize', '_MCExternalInitialize', '_MCCustomPrinterCreate', 'MCPATH',
                     'MCWinClass', 'com_runrev_livecode_nativeViewId', 'com_livecode_canvas_Initialize',
                     'MCI_OPEN', 'MCUs_per_row',
                     'MCP', 'TMCBuffer', 'MC', 'WMMCDEVICE', 'OXT_MCP_TIMEOUT_MS', 'MCPB', 'MCP_VERSIONS',
                     'F_MCI_SEND_STRING', 'PE_MCISENDSTRING_BADPARAM'):
            self.assertEqual(names.new_name(name), name)


class ASourceTest(unittest.TestCase):
    def test_text_that_is_a_name_stays_in_c(self):
        self.assertEqual(names.rename_c('MCFind("MCStringCopy"); // MCFind\n'
                                        'MCLog("MCFind failed"); /* "MCFind" */ x = \'"\'; MCGo("MCStringCopy");'),
                         'OXTFind("MCStringCopy"); // OXTFind\n'
                         'OXTLog("OXTFind failed"); /* "OXTFind" */ x = \'"\'; OXTGo("MCStringCopy");')
        self.assertEqual(names.rename_c('#include "MCBlock.h"\n"MCSystemPickContact"'),
                         '#include "OXTBlock.h"\n"OXTSystemPickContact"')

    def test_a_file_that_is_included(self):
        self.assertEqual(names.rename_c('#include "mcstring.h"\n'
                                        '#include "../src/mcio.h" // mcio.cpp, nomcio.h, mcio.hx\n'
                                        '#include "revbuild.h"\n'),
                         '#include "oxtstring.h"\n#include "../src/oxtio.h" // oxtio.cpp, nomcio.h, mcio.hx\n'
                         '#include "oxtbuild.h"\n')

    def test_a_class_of_the_mac(self):
        # The new name was a shorter way to write the old one: that line goes
        self.assertEqual(names.rename_c('@interface com_runrev_livecode_MCWindow: NSWindow\n'
                                        '@end\n@compatibility_alias OXTWindow com_runrev_livecode_MCWindow;\n'
                                        '@compatibility_alias Other com_runrev_livecode_MCOther;\n'
                                        'x = @"com_runrev_livecode_MCMovingFrame";\n'),
                         '@interface OXTWindow: NSWindow\n@end\n@compatibility_alias Other OXTOther;\n'
                         'x = @"OXTMovingFrame";\n')

    def test_a_name_that_a_macro_makes(self):
        self.assertEqual(names.rename('#define N(x) kMC##x, MC ## x'), '#define N(x) kOXT##x, OXT ## x')

    def test_a_line_can_say_that_it_keeps_one(self):
        text = 'typedef MCNew MCOld; /* an old name, kept */\ntypedef MCNew MCOther;\n'
        self.assertEqual(names.by_line(names.rename_c, text),
                         'typedef MCNew MCOld; /* an old name, kept */\ntypedef OXTNew OXTOther;\n')

    def test_which_files(self):
        for path in ('engine/src/stack.cpp', 'engine/src/em-async.js', 'thirdparty/libsqlite/libsqlite.gyp',
                     'tools/ci/asan_reports.py', 'docs/development/testing.md',
                     'tools/ci/compiler-warnings-baseline.json'):
            self.assertIsNotNone(names.change_for(path), path)
        for path in ('engine/src/canvas.lcb', 'thirdparty/libjpeg/src/jcarith.c', 'CHANGELOG.md',
                     'docs/notes/bugfix-13857.md', 'engine/old-names.txt', 'ide/tests/x.livecodescript'):
            self.assertIsNone(names.change_for(path), path)

    def test_a_script_has_them_in_comments_only(self):
        change = names.change_for('tests/lcs/core/x.livecodescript')
        self.assertEqual(change('-- MCStack\nput "MCStack" -- as MCStack\n/* MCStack\n*/ put MCStack()'),
                         '-- OXTStack\nput "MCStack" -- as OXTStack\n/* OXTStack\n*/ put MCStack()')

    def test_a_file_gets_the_new_name_too(self):
        self.assertEqual(names.renamed_path('engine/src/MCBlock.h'), 'engine/src/OXTBlock.h')
        self.assertEqual(names.renamed_path('engine/src/mcstring.h'), 'engine/src/oxtstring.h')
        self.assertEqual(names.renamed_path('engine/include/revbuild.h.in'), 'engine/include/oxtbuild.h.in')
        for path in ('engine/src/oxtstring.h', 'engine/src/mcivideo.h', 'docs/development/mcstring.h'):
            self.assertEqual(names.renamed_path(path), path)

    def test_no_source_has_an_old_name(self):
        """If this fails: python3 tools/rename_engine_names.py"""
        printed = io.StringIO()
        with contextlib.redirect_stdout(printed):
            code = names.main(['--check', REPO])
        self.assertEqual(code, 0, printed.getvalue()[:2000])


class MacApplicationTest(unittest.TestCase):
    """The class of an application on a Mac, which its Info.plist names."""

    def test_each_info_plist_names_the_class_there_is(self):
        source = read('engine', 'src', 'mac-core.mm')
        self.assertIn('@implementation OXTApplication\n', source)
        for path in (('builder', 'mac_info.plist'), ('engine', 'Test-Info.plist'),
                     ('engine', 'rsrc', 'Installer-Info.plist'), ('engine', 'rsrc', 'LiveCode-Info.plist'),
                     ('engine', 'rsrc', 'Standalone-Info.plist')):
            self.assertRegex(read(*path), r'<key>NSPrincipalClass</key>\s*<string>OXTApplication</string>', path)

    def test_the_class_that_an_older_one_names_is_there(self):
        self.assertRegex(read('engine', 'src', 'mac-core.mm'),
                         r'@interface com_runrev_livecode_MCApplication: OXTApplication .*\n@end\n\n'
                         r'@implementation com_runrev_livecode_MCApplication ')


class MergeTest(unittest.TestCase):
    """--merge, in a repository of three commits."""

    def setUp(self):
        self.folder = tempfile.mkdtemp()
        self.addCleanup(lambda: subprocess.run(['git', 'worktree', 'prune'], cwd=REPO, stdout=subprocess.DEVNULL))
        import shutil
        self.addCleanup(shutil.rmtree, self.folder, True)
        self.git('init', '-q', '-b', 'main')
        self.git('config', 'user.name', 'a')
        self.git('config', 'user.email', 'a@example.invalid')
        self.git('config', 'commit.gpgsign', 'false')
        self.git('config', 'core.autocrlf', 'false')
        self.write('engine/src/stack.cpp', 'MCOne();\nMCTwo();\nMCThree();\n\n\n\nMCFour();\n')
        self.write('engine/src/MCBlock.h', 'MCBlock();\n')
        self.commit('base')
        self.git('checkout', '-q', '-b', 'theirs')
        self.write('engine/src/stack.cpp', 'MCOne();\nMCTwo();\nMCThree();\n\n\n\nMCFour(MCFive());\n')
        self.write('engine/src/MCBlock.h', 'MCBlock();\nMCMore();\n')
        self.write('engine/src/new.cpp', 'MCNew("MCNew");\n')
        self.commit('theirs')
        self.git('checkout', '-q', 'main')

    def git(self, *arguments):
        return subprocess.run(('git',) + arguments, cwd=self.folder, check=True,
                              stdout=subprocess.PIPE).stdout.decode()

    def write(self, path, text):
        path = os.path.join(self.folder, path)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'w', newline='') as f:
            f.write(text)

    def read(self, path):
        with open(os.path.join(self.folder, path), newline='') as f:
            return f.read()

    def commit(self, message):
        self.git('add', '-A')
        self.git('commit', '-q', '-m', message)

    def run_script(self, *arguments):
        printed = io.StringIO()
        with contextlib.redirect_stdout(printed):
            code = names.main(list(arguments) + [self.folder])
        return code, printed.getvalue()

    def test_a_merge(self):
        code, text = self.run_script('--merge', 'theirs')
        self.assertEqual(code, 1)
        self.assertIn('old names itself', text)
        self.assertEqual(self.run_script()[0], 0)
        self.write('engine/src/stack.cpp', self.read('engine/src/stack.cpp').replace('OXTTwo', 'OXTTwoB'))
        self.commit('renamed, and a change')
        self.assertEqual(self.run_script('--merge', 'theirs'), (0, 'Merged. Look at it, and commit.\n'))
        self.git('commit', '-q', '--no-edit')
        self.assertEqual(self.read('engine/src/stack.cpp'),
                         'OXTOne();\nOXTTwoB();\nOXTThree();\n\n\n\nOXTFour(OXTFive());\n')
        self.assertEqual(self.read('engine/src/OXTBlock.h'), 'OXTBlock();\nOXTMore();\n')
        self.assertEqual(self.read('engine/src/new.cpp'), 'OXTNew("MCNew");\n')
        self.assertFalse(os.path.exists(os.path.join(self.folder, 'engine/src/MCBlock.h')))
        self.assertEqual(self.git('rev-parse', 'HEAD^2'), self.git('rev-parse', 'theirs'))
        self.assertEqual(self.run_script('--merge', 'theirs'), (0, 'Already up to date.\n'))

    def test_a_conflict(self):
        self.run_script()
        self.write('engine/src/stack.cpp', self.read('engine/src/stack.cpp').replace('OXTFour()', 'OXTFour(1)'))
        self.commit('renamed, and a change')
        code, text = self.run_script('--merge', 'theirs')
        self.assertEqual((code, text), (1, 'Conflicts to settle in:\nengine/src/stack.cpp\n'))
        self.assertIn('=======\nOXTFour(OXTFive());\n>>>>>>>', self.read('engine/src/stack.cpp'))


class OldNamesTest(unittest.TestCase):
    """engine/old-names.txt, and what the linkers get."""

    def setUp(self):
        self.names = old_names.read_list(read('engine', 'old-names.txt'))

    def test_the_list(self):
        every = [name for name, _, _ in self.names]
        self.assertEqual(every, sorted(set(every)))
        self.assertGreater(len(every), 1000)
        for name in every:
            # (the two scripts agree about the new one)
            self.assertEqual(old_names.new_name(name), names.new_name(name))
            self.assertNotEqual(old_names.new_name(name), name)

    def test_what_a_program_has(self):
        some = old_names.read_list('# about\nMCAll\nMCCanvas  engine\nMCSome win mac # why\nMCPhone engine android\n')
        self.assertEqual(old_names.chosen(some, 'engine', 'win'), ['MCAll', 'MCCanvas', 'MCSome'])
        self.assertEqual(old_names.chosen(some, 'engine', 'android'), ['MCAll', 'MCCanvas', 'MCPhone'])
        self.assertEqual(old_names.chosen(some, 'lc-run', 'mac'), ['MCAll', 'MCSome'])
        with self.assertRaises(ValueError):
            old_names.read_list('MCAll windows\n')

    def test_what_a_linker_gets(self):
        self.assertEqual(old_names.for_linker(['MCA', 'kMCB'], 'linux'), 'MCA = OXTA;\nkMCB = kOXTB;\n')
        self.assertEqual(old_names.for_linker(['MCA', 'kMCB'], 'mac'), '_OXTA _MCA\n_kOXTB _kMCB\n')
        self.assertEqual(old_names.for_linker(['MCA', 'kMCB'], 'win'), 'EXPORTS\n\tMCA=OXTA\n\tkMCB=kOXTB\n')

    def test_as_the_build_runs_it(self):
        action = read('engine', 'old-names.gypi').split("'action':")[1].split(']')[0]
        words = [w.replace('<(old_names_program)', 'lc-run').replace('<(OS)', 'win')
                 for w in re.findall(r"'([^']*)'", action)][2:]
        # gyp makes a path of a word without a hyphen when it writes a
        # project for Visual Studio (for "win" the path of engine/win)
        self.assertEqual(words, ['--program=lc-run', '--system=win', 'old-names.txt', '<(old_names_file).def'])
        with tempfile.TemporaryDirectory() as folder:
            made = os.path.join(folder, 'lc-run.def')
            self.assertEqual(old_names.main(words[:2] + [LIST, made]), 0)
            with open(made, encoding='ascii') as f:
                self.assertEqual(f.read(), old_names.for_linker(old_names.chosen(self.names, 'lc-run', 'win'), 'win'))

    def test_every_engine_and_lc_run_are_linked_with_them(self):
        engine = read('engine', 'engine.gyp')
        for target in ('server', 'standalone', 'installer', 'development'):
            its = engine[engine.index("'target_name': '%s'" % target):]
            dependencies = its[:its.index("'sources'")]
            self.assertIn("'old-names.gyp:engine-old-names'", dependencies, target)
        self.assertIn("'../../engine/old-names.gyp:lc-run-old-names'", read('toolchain', 'lc-compile', 'lc-run.gyp'))

    def test_the_web_engine_has_the_old_names_of_what_it_offers(self):
        table = read('engine', 'src', 'em-externals.cpp')
        table = table[table.index('kOXTEmscriptenEngineExports[] ='):]
        found = re.findall(r'\{ "(\w+)", reinterpret_cast<void \*>\((.*)\) \},', table[:table.index('};')])
        self.assertGreater(len(found), 20)
        for name, function in found:
            self.assertRegex(function, r'\b%s\)?$' % old_names.new_name(name))


LIBRARIES = ['ide/Toolset/libraries/rev%slibrary.livecodescript' % name for name in (
    'animation', 'common', 'database', 'geometry', 'print', 'profiles', 'table', 'xmlrpc')]
EXTERNALS = ('revbrowser/src/revbrowser.cpp', 'revdb/src/revdb.cpp', 'revspeech/src/revspeech.cpp',
             'revvideograbber/src/revvideograbber.cpp', 'revxml/src/revxml.cpp', 'revzip/src/revzip.cpp')
HANDLER = re.compile(r'^[ \t]*(private[ \t]+)?(?:on|command|function|getProp|setProp|before|after)[ \t]+(\w+)', re.I | re.M)

COMMENT = re.compile(r'/\*.*?\*/', re.S)
# What a plugin can ask for in its cREVLoadInfo: Plugin Settings offers all of
# them but three, which nothing in the IDE sends any more
PLUGIN_MESSAGES = {name.lower() for name in (
    'revChangeWindowSize', 'revCloseStack', 'revEditScript', 'revIDChanged', 'revMouseMove', 'revMoveControl',
    'revNameChanged', 'revNewTool', 'revPreOpenCard', 'revPreOpenStack', 'revResizeControl', 'revResizeStack',
    'revResumeStack', 'revSaveStackRequest', 'revSelectedObjectChanged', 'revSelectionChanged', 'revShutdown')}


def ide_scripts():
    """The scripts of the IDE in which handlers have their new names."""
    found = []
    for folder in names.SCRIPTS:
        for root, _, files in os.walk(os.path.join(REPO, *folder.split('/'))):
            found += [os.path.relpath(os.path.join(root, name), REPO).replace(os.sep, '/') for name in files
                      if name.endswith('.livecodescript')]
    return sorted(path for path in found if not path.startswith(names.OLD_SCRIPTS))


def stack_scripts():
    """The scripts in the IDE's stacks in the binary format, as their copies
    in text have them, in which handlers have their new names."""
    found = []
    for folder in names.STACK_SCRIPTS:
        for root, _, files in os.walk(os.path.join(REPO, *folder.split('/'))):
            found += [os.path.relpath(os.path.join(root, name), REPO).replace(os.sep, '/') for name in files
                      if name.endswith('.livecodescript')]
    return sorted(path for path in found if not path.startswith(names.OLD_STACKS))


def row_names(path):
    """The rows of an external's table: command or function, name, and what is called."""
    return re.findall(r'^[ \t]*EXTERNAL_DECLARE_(\w+)\([ \t]*"(\w+)",[ \t]*(\w+(?:<\w+>)?)', read(path), re.M)


class HandlersTest(unittest.TestCase):
    """The commands and functions that began with rev begin with oxt."""

    def test_a_script(self):
        new = {'revcopyfile': 'oxtCopyFile', 'revprofile': 'oxtProfile'}
        for old, now in (
                ('REVCopyFile tFile, revCopyFileTo -- revCopyFile, as before', 'oxtCopyFile tFile, revCopyFileTo -- oxtCopyFile, as before'),
                ('on revCopyFile\nend revcopyfile', 'on oxtCopyFile\nend oxtCopyFile'),
                ('/* revCopyFile\n"revCopyFile" */', '/* oxtCopyFile\n"oxtCopyFile" */'),
                ('send "revCopyFile" to me -- "revCopyFile"', 'send "revCopyFile" to me -- "oxtCopyFile"'),
                ('put "a -- b" & revCopyFile("#")', 'put "a -- b" & oxtCopyFile("#")'),
                ('put "not closed revCopyFile\nrevCopyFile', 'put "not closed revCopyFile\noxtCopyFile'),
                # a property that a stack has by that name
                ('set the revProfile of me to x', 'set the revProfile of me to x'),
                ('getProp revProfile', 'getProp oxtProfile')):
            self.assertEqual(names.rename_script(old, new), now)

    def test_a_text_that_is_a_message_of_the_ide(self):
        new = {name.lower(): 'oxt' + name[3:] for name in ('revSEUpdate', 'revScriptEditor', 'revCopyFile')}
        for old, now in (
                ('send "revSEUpdate" to me in 0 milliseconds', 'send "oxtSEUpdate" to me in 0 milliseconds'),
                ('send " revSEUpdate pMode" to tEditor', 'send " oxtSEUpdate pMode" to tEditor'),
                ('put "on menuPick;revSEUpdate;end menuPick"', 'put "on menuPick;oxtSEUpdate;end menuPick"'),
                # words that say something, a stack, and a message of a program
                ('put "see revSEUpdate"', 'put "see revSEUpdate"'),
                ('go stack "revSEUpdate"', 'go stack "revSEUpdate"'),
                ('send "revCopyFile" to me', 'send "revCopyFile" to me')):
            self.assertEqual(names.rename_script(old, new, {'revseupdate'}), now)

    def test_a_script_in_a_stack(self):
        copy = 'stack-scripts/ide/Toolset/palettes/%s.bst/scripts/stack_X.livecodescript'
        head = 'script "stack_X"\n-- Object: stack "revGoURL" > card (id 1002)\n\n'
        script = 'on revCleanUpAnswerDialog\n   revGoURL tURL\nend revCleanUpAnswerDialog\n'
        new = script.replace('revClean', 'oxtClean')
        change = names.change_for(copy % 'revsearch.rev')
        self.assertEqual(change(head + script), head + new.replace('revGoURL', 'oxtGoURL'))
        # a dialog that a standalone has too, in which a library can have the old names alone
        self.assertEqual(names.change_for(copy % 'revanswerdialog.rev')(head + script), head + new)
        # and one that is left as it is
        self.assertIsNone(names.change_for(copy % 'revpagesetup.rev'))

    def test_a_patch_of_a_stack(self):
        patch = ('# revGoURL opens the page\nfile: %s\nobject: button "revGoURL" of card 1\nreplace:\n'
                 '|   go stack "revGoURL"|\nwith:\n|/* revGoURL|\n|*/ revGoURL tURL|\n')
        change = names.change_for('tools/oxt/ide-stack-patches/x.txt')
        new = 'Toolset/palettes/revsearch.rev'
        self.assertEqual(change(patch % new), (patch % new).replace('# rev', '# oxt').replace('/* rev', '/* oxt')
                         .replace('*/ rev', '*/ oxt'))
        for old in ('Toolset/palettes/revpagesetup.rev', 'Resources/Examples/X.oxtstack'):
            self.assertEqual(change(patch % old), patch % old)
        self.assertIsNone(names.change_for('tools/oxt/ide-stack-patches/00-oxt-names-x.txt'))

    def test_a_comment_with_the_name_of_a_stack(self):
        new = {'revscripteditor': 'oxtScriptEditor'}
        for old, now in (('-- revScriptEditor opens it', '-- oxtScriptEditor opens it'),
                         ('-- of stack "revScriptEditor"', '-- of stack "revScriptEditor"'),
                         ('-- the substack revScriptEditor', '-- the substack revScriptEditor'),
                         ('-- "revScriptEditor" is open', '-- "revScriptEditor" is open')):
            self.assertEqual(names.rename_script(old, new), now)

    def test_a_page_of_the_documentation(self):
        new = {'revcopyfile': 'oxtCopyFile'}
        self.assertEqual(names.rename_doc('Name: revCopyFile\n\nSynonyms: revCopyFile\n\n<revCopyFile> `revCopyFile`', new),
                         'Name: oxtCopyFile\n\nSynonyms: revCopyFile\n\n<oxtCopyFile> `oxtCopyFile`')
        self.assertEqual(names.rename_doc('**revCopyFile**', new), '**oxtCopyFile**')
        self.assertEqual(names.renamed_path('docs/dictionary/command/revCopyFile.lcdoc'),
                         'docs/dictionary/command/oxtCopyFile.lcdoc')
        self.assertEqual(names.renamed_path('docs/dictionary/message/revXMLStartTree.lcdoc'),
                         'docs/dictionary/message/revXMLStartTree.lcdoc')

    def test_which_scripts(self):
        for path in ('ide/Toolset/libraries/revcommonlibrary.livecodescript', 'ide-support/revsblibrary.livecodescript'):
            self.assertIsNotNone(names.change_for(path), path)
        # an earlier engine runs them, or they are there to call the old names
        for path in ('ide/Extensions/org.openxtalk.plugin.mcpbridge/mcpbridge.livecodescript',
                     'extensions/script-libraries/drawing/drawing.livecodescript',
                     'ide/Toolset/palettes/revdatagridlibrary/behaviorsdatagridbuttonbehavior.livecodescript',
                     'ide/Toolset/libraries/revinitialisationlibrary.livecodescript',
                     'ide-support/revdocsparser.livecodescript', 'ide/tests/core/enginewords.livecodescript'):
            self.assertIsNone(names.change_for(path), path)

    def test_every_library_answers_to_the_names_from_before(self):
        listed = names.NEW_HANDLERS
        for path in LIBRARIES:
            with self.subTest(path):
                script = read(path)
                self.assertIn('\nalias "rev*" for "oxt*"\n', script.replace('\r\n', '\n'))
                handlers = [(private, name) for private, name in HANDLER.findall(script)]
                self.assertEqual([name for _, name in handlers if name.lower().startswith('rev')], [])
                new = {name for _, name in handlers if name.startswith('oxt')}
                self.assertTrue(new)
                self.assertEqual(new - set(listed.values()), set(), 'in tools/old-handler-names.txt by the old name')

    def test_a_library_can_have_the_old_names_back(self):
        # oxtSBStandaloneLibraryFile makes rev of every oxt with a capital or db_ after it, for a standalone
        back = re.compile(r'\boxt(?=[A-Z]|db_)')
        listed = set(names.NEW_HANDLERS.values())
        self.assertIn(r'"\boxt(?=[A-Z]|db_)"', read('ide-support', 'revsblibrary.livecodescript'))
        for path in LIBRARIES:
            words = {word for word in re.findall(r'\w+', read(path)) if word.startswith('oxt')}
            self.assertEqual({word for word in words if back.match(word)}, words & listed, path)

    def test_every_external_has_both_names(self):
        listed = names.handlers(names.HANDLERS)
        for path in EXTERNALS:
            with self.subTest(path):
                rows = row_names(path)
                old = [row for row in rows if row[1].startswith('rev')]
                new = [row for row in rows if row[1].startswith('oxt')]
                self.assertTrue(old)
                self.assertEqual([(kind, 'oxt' + name[3:], call) for kind, name, call in old], new)
                self.assertEqual({name for _, name, _ in new} - set(listed.values()), set())

    def test_the_list(self):
        with open(names.HANDLERS, encoding='utf-8') as f:
            listed = [line for line in f.read().splitlines() if not line.startswith('#')]
        self.assertEqual(listed, sorted({name.lower(): name for name in listed}.values(), key=str.lower))
        self.assertTrue(all(re.match(r'rev\w+$', name) for name in listed))
        there = {name.lower() for path in LIBRARIES for _, name in HANDLER.findall(read(path))}
        there |= {name.lower() for path in EXTERNALS for _, name, _ in row_names(path)}
        self.assertEqual({'oxt' + name[3:].lower() for name in listed} - there, set(), 'no handler of that name')

    def test_the_ides_own_handlers(self):
        listed, programs = names.handlers(names.IDE_HANDLERS), names.handlers(names.HANDLERS)
        self.assertGreater(len(listed), 1300)
        self.assertEqual(listed.keys() & programs.keys(), set())
        self.assertEqual({name for name in names.OLD_TEXTS} - listed.keys(), set())
        # (the parser of the documentation is called by the new names, and has the old ones written)
        parser = read('ide-support', 'revdocsparser.livecodescript').replace('\r\n', '\n')
        self.assertIn('\nalias "oxt*" for "rev*"\n', parser)
        there = {'oxt' + name[3:] for _, name in HANDLER.findall(parser)}
        for path in ide_scripts() + stack_scripts():
            with self.subTest(path):
                script = read(path).replace('\r\n', '\n')
                handlers = HANDLER.findall(COMMENT.sub('', script))
                there |= {name for _, name in handlers}
                # a new one goes into tools/old-ide-handler-names.txt by its old name, and then
                # tools/rename_engine_names.py is run
                self.assertEqual([name for _, name in handlers if re.match('rev[A-Z_]', name)
                                  and name.lower() not in PLUGIN_MESSAGES], [], 'begins with oxt or ide')
                if any(not private and name in listed.values() for private, name in handlers):
                    self.assertEqual(re.findall('^alias .*', script, re.M), ['alias "rev*" for "oxt*"'])
        self.assertEqual(set(listed.values()) - there, set(), 'no handler of that name')

    def test_what_plugins_get_keeps_its_name(self):
        # as the plugin settings offer it, and a plugin's stack has it stored
        self.assertEqual(PLUGIN_MESSAGES & names.NEW_IDE_HANDLERS.keys(), set())
        scripts = ''.join(read(path) for path in ide_scripts())
        self.assertGreater(len(stack_scripts()), 1000)
        asked = {name.lower() for name in re.findall(r'gREVMessageDispatch\["(\w+)"\]', scripts)}
        self.assertGreater(len(asked), 10)
        self.assertEqual(asked - PLUGIN_MESSAGES, set())

    def test_the_dictionary_has_the_old_name_as_a_synonym(self):
        folder = os.path.join(REPO, 'docs', 'dictionary')
        listed = {new: old for old, new in names.handlers(names.HANDLERS).items()}
        found = 0
        for kind in ('command', 'function', 'property'):
            for file in sorted(os.listdir(os.path.join(folder, kind))):
                name = file[:-len('.lcdoc')]
                self.assertNotIn(name.lower(), listed.values(), file)
                if name not in listed:
                    continue
                found += 1
                text = read('docs', 'dictionary', kind, file)
                synonyms = names.SYNONYMS.search(text).group()[len('Synonyms:'):].split(',')
                self.assertEqual(synonyms[0].strip().lower(), listed[name], file)
                self.assertRegex(text, r'^Name: %s\s' % name)
        self.assertGreater(found, 190)


if __name__ == '__main__':
    unittest.main()
