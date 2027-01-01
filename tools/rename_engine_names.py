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

"""The engine's names, from MC... to OXT...

  python3 tools/rename_engine_names.py [--check | --merge COMMIT] [FOLDER]

The classes, functions, constants and macros of the engine began with "MC",
for MetaCard, whose engine it was in the 1990s. They begin with "OXT" now:
MCStack is OXTStack, kMCTrue is kOXTTrue, __MCString is __OXTString and
MCscreen is OXTscreen. So did some of its files (mcstring.h is oxtstring.h),
and the Mac's Objective-C classes had names of both companies
(com_runrev_livecode_MCWindow is OXTWindow). This script made that change, and
makes it again in
source that still has the old names: what comes from OXT-Beyond's main
branch, a branch from before the change, or code taken from LiveCode or
HyperXTalk. FOLDER is a working copy of the repository; without it, this one.
A tree that has the new names already is left as it is, so it can be run at
any time. --check changes nothing and fails if something would change.

--merge COMMIT is "git merge --no-commit COMMIT" for a commit that has the
old names, and is what a merge of OXT-Beyond's main branch needs: git would
find a conflict wherever both sides changed a line that has a name in it, and
leave the old names in what is new. It merges the two as they would be with
the new names from the start. Then settle what conflicts there are, if any,
and commit: it is recorded as a merge of COMMIT.

What keeps its old name, because something outside of this source knows it:

- KEEP: what externals export, the names of windows' classes on Windows,
  environment variables, and names that scripts can see;
- com_runrev_livecode_nativeViewId and its like, with which the view that an
  external puts in a window says who it is (engine/src/mac-window.mm);
- FOREIGN: names of the system's and of libraries' own that begin so too;
- text in quotation marks that is one of these names and nothing else, in
  C++: such text is what others look a function up by (dlsym, a compiled
  extension). RENAMED_TEXT has the few that are not;
- the sources in xTalk Builder (.lcb): the names of the handlers of the
  standard modules are in each extension that has been compiled, and what
  they bind to is found by its old name (toolchain/lc-compile/src/emit.cpp);
- a line with MARK in it.

The handlers of the libraries that programs use began with "rev", and begin
with "oxt" now: revCopyFile is oxtCopyFile. old-handler-names.txt, beside this
script, has the old names. In the scripts of the IDE and its libraries they
are renamed where a handler is written and where it is called, and in the
Dictionary and the guides.
Text in quotation marks is left as it is. It can be a message that a program's
own script takes by its old name ("send "revDatabaseError" to tObject"), and a
handler answers to both names anyway.

The old names of the functions that the engine offers to extensions go on
working: engine/old-names.txt.
"""

import argparse
import os
import re
import subprocess
import sys
import tempfile

OLD, NEW = 'MC', 'OXT'

# A line that has this in a comment is left alone
MARK = 'an old name, kept'

C_FAMILY = ('.c', '.cc', '.cpp', '.h', '.hpp', '.inc', '.m', '.mm', '.rc', '.stubs')
# What the build makes C++ of, or is told names by, and what looks for names
OTHER = ('.b', '.exports', '.g', '.gyp', '.gypi', '.in', '.java', '.js', '.l', '.link', '.order', '.pl', '.plist',
         '.py', '.r', '.sh', '.t', '.y')
ENGINE = ('config', 'engine', 'lcidlc', 'libbrowser', 'libcore', 'libcpptest', 'libexternal', 'libexternalv1',
          'libfoundation', 'libgraphics', 'libscript', 'revbrowser', 'revdb', 'revmobile', 'revpdfprinter',
          'revspeech', 'revvideograbber', 'revxml', 'revzip', 'toolchain', 'util')
CHECKS = ('tests', 'tools/ci', 'tools/codebase-map')
# Text about the engine as it is. (CHANGELOG.md, docs/notes and the like tell
# what was, and docs/guides is for authors of extensions, who use the names
# that every version has)
TEXT = ('.github/workflows/', 'BUILDING.md', 'docs/development/')
# Lists of the engine's files that a check compares with
LISTS = ('tools/ci/compiler-warnings-baseline.json', 'tools/ci/engine-links-baseline.json')
# Files that are about the names themselves, or have old ones for a reason
LEFT = ('docs/development/engine-names.md', 'engine/old-names.txt', 'tools/ci/removed-exports.txt',
        'tools/ci/tests/test_engine_names.py', 'tools/rename_engine_names.py', 'util/old_names.py')

# The scripts in which handlers get their new names: those that run in the
# engine they come with. The tests go on calling the handlers by the old
# names, and the extensions and plugins have to, because people install them in
# earlier versions too
SCRIPTS = ('ide/Toolset/', 'ide-support/')
# But not those that go into standalones as they are, where the engine can be
# an earlier one (oxtSBStandaloneLibraryFile in revsblibrary), and the parser
# of the documentation, which an earlier engine runs too (tools/ci/build_docs.sh)
OLD_SCRIPTS = ('ide/Toolset/palettes/revdatagridlibrary/', 'ide/Toolset/libraries/revinitialisationlibrary.livecodescript',
               'ide-support/revhtml5urllibrary.livecodescript', 'ide-support/revdocsparser.livecodescript')
# The Dictionary and the guides have the new names. An entry of the Dictionary
# has the old one as a synonym
DOCS = ('docs/dictionary/', 'docs/glossary/', 'docs/guides/', 'ide/Documentation/guides/')
SYNONYMS = re.compile(r'^Synonyms:[^\n]*$', re.M)
# The scripts in the IDE's stacks in the binary format, as their copies in text
# have them (tools/oxt/stack-scripts.sh), and the patches that are made to them.
# (The examples are programs, and so are what they save)
STACK_SCRIPTS = tuple('stack-scripts/ide/' + folder for folder in (
    'Toolset/', 'Plugins/', 'Documentation/rev/', 'Documentation/html_viewer/'))
STACK_PATCHES = 'tools/oxt/ide-stack-patches/'
# (the patches that gave the stacks these names)
NAME_PATCHES = STACK_PATCHES + '00-oxt-names-'
# Four stacks in a file format that the engine does not save: they are left
# alone, and call handlers by the old names
OLD_STACKS = tuple(folder + name for folder, names in (
    ('stack-scripts/ide/Toolset/palettes/', ('revpagesetup.rev', 'inspector/editors/com.livecode.pi.customprops.livecode')),
    ('stack-scripts/ide/Documentation/rev/', ('scripts.rev', 'Shortcut Reference.rev'))) for name in names)
# Those that go into standalones, where the names of a library's handlers can be
# the old ones: only what they have themselves is renamed
STANDALONE_STACKS = re.compile(r'(revanswerdialog|revaskdialog)\.rev\b|/stack_revErrorReport')
# The lists of the Property Inspector: which handlers get and set a property
DEFINITIONS = 'ide/Toolset/resources/supporting_files/property_definitions/'
# What the tools say about the IDE's handlers. (Their tests also look at stacks
# in the binary format and at scripts with old names, and a plugin has those)
MENTIONS = ('tools/', '.github/workflows/')
NO_MENTIONS = ('tools/ci/tests/', STACK_PATCHES, 'tools/plugins/')
# The handlers that programs use, and the IDE's own
HANDLERS, IDE_HANDLERS = (os.path.join(os.path.dirname(os.path.abspath(__file__)), name)
                          for name in ('old-handler-names.txt', 'old-ide-handler-names.txt'))
# The IDE's own that are the name of a stack too, or that a stack in the
# binary format or of a plugin can take as a message: in a text they stay
OLD_TEXTS = frozenset(name.lower() for name in (
    'revSaveAsEmscriptenStandalone', 'revScriptEditor', 'revStandaloneProgress', 'revStandaloneSettings',
    'revHyperCardImportSummary', 'revHyperCardImageChooser', 'revUpdatePalette', 'revTimeMove', 'revInitialise',
    # what the App Browser is sent, which can be a copy that somebody installed
    'revAODeleteStack', 'revAppBrowserFinalise', 'revClearControlCache', 'revInitAppBrowser', 'revMainStackChanged',
    'revNewStack', 'revRefreshControls', 'revRetainStacks', 'revSetVScrollbar', 'revUpdateCards'))

KEEP = frozenset((
    # what an external exports (engine/src/externalv1.cpp), and what
    # revpdfprinter and the browser library do
    'MCExternalDescribe', 'MCExternalInitialize', 'MCExternalFinalize',
    'MCCustomPrinterCreate', 'MCBrowserCefCreateFactory',
    # environment variables
    'MCPATH', 'MCNOFILES',
    # the classes of windows on Windows, by which other programs find them
    'MCBackdropWinClass', 'MCCEFWIN32MSGWINDOW', 'MCMenuWinClass', 'MCPopupWinClass', 'MCSnapshotWinClass',
    'MCVideoWinClass', 'MCWinClass', 'MCWinClassW',
    # the mark of a drag inside of the program
    'MCRD', 'MCRDMSTK',
))
# The Mac's Objective-C classes
CLASSES = re.compile(r'com_(?:runrev_livecode_MC|livecode_MC|runrev_rrecapture_)(\w+)$')
# The engine's files that began with mc, for MetaCard, or rev, for Revolution
FILES = {'mc' + name: 'oxt' + name for name in (
    'control', 'error', 'io', 'managedpthread', 'messagedigest', 'semaphore', 'ssl', 'string', 'theme', 'time64',
    'tristate', 'utility')}
FILES['revbuild'] = 'oxtbuild'
FOREIGN = re.compile(
    # Windows' multimedia commands
    r'(MCI_\w+|MCIERROR|MCIDEVICEID|MCIWnd\w*'
    # and its Mac relatives' month calendar; a parameter of its messages
    r'|MCW_\w+'
    # libjpeg's "minimum coded unit"
    r'|MCUs?_(per_row|rows_in_scan|blocks|buffer|width|height|data|membership|ctr|vert_offset'
    r'|rows_per_iMCU_row)\w*|MCUs_\w+'
    # the Model Context Protocol
    r'|MCPBridge\w*)$')
# Text that is one name and yet not looked up by anybody else
RENAMED_TEXT = re.compile(
    r'MC(Android|System)\w+$'                   # what the Android engine writes to its log
    r'|MCWin32DS\w+$'                           # the parts of a DirectShow graph of ours
    r'|MC(execution|parsing)errors$')

NAME = re.compile(r'[A-Za-z_]\w*')
# not in OXT_MCP_TIMEOUT_MS (the Model Context Protocol) or F_MCI_SEND_STRING
INSIDE = re.compile(r'(?<![A-Z])MC(?=[A-Za-z_])(?!P[BS]?(?:_|\b)|I(?:_|SENDSTRING))')
# The name of a file, as #include and gyp have it
FILE = re.compile(r'(?<![A-Za-z0-9_])(%s)(?=\.(?:h|cpp)\b)' % '|'.join(sorted(FILES)))
# What is left of "@compatibility_alias OXTWindow com_runrev_livecode_MCWindow;"
ALIAS = re.compile(r'^@compatibility_alias[ \t]+(\w+)[ \t]+\1[ \t]*;[ \t]*\r?\n', re.M)
# MC ## name, k ## MC and the like of a macro: a name in the making
PASTED = re.compile(r'(?<![A-Za-z0-9_])(k?|__|__k|_k)MC(?=\s*##)')
# The parts of C++: a comment, a character, a text, and the rest
PARTS = re.compile(r'/\*.*?\*/|//[^\n]*|\'(?:[^\'\\\n]|\\.)\'|"(?:[^"\\\n]|\\.)*"|[^"/\'\n]+|.', re.S)
COMMENT = re.compile(r'(/\*.*?\*/|^[ \t]*(?:--|#|//)[^\n]*|[ \t](?:--|//) [^"\n]*$)', re.S | re.M)

# The parts of a script: a comment, a text, a name and the rest. (A text ends
# with its line)
MESSAGE = re.compile(r'((?:^"|;) *)([A-Za-z_]\w*)')
# What is before the name of a stack in a comment
STACK = re.compile(r'(\b(sub)?stack |")"?$', re.I)
SCRIPT = re.compile(r'/\*.*?\*/|(?:--|#|//)[^\n]*|"[^"\n]*"?|[A-Za-z_]\w*|[^A-Za-z_"#/-]+|.', re.S)


def handlers(file):
    """The handlers' old names in small letters, and the new names."""
    with open(file, encoding='utf-8') as f:
        return {name.lower(): 'oxt' + name[3:] for name in f.read().split('\n') if name and name[0] != '#'}


def rename_script(text, new_names, in_texts=()):
    """A script: the names of handlers in it, but for those in texts and for
    a property that has the name of one ("the revProfile of this stack").
    in_texts are the names that are renamed in a text as well, when it is a
    message or a script: it begins with the name, or has it after a ";"."""
    before = ''

    def message(m):
        name = m.group(2)
        return m.group(1) + (new_names[name.lower()] if name.lower() in in_texts else name)

    def part(m):
        nonlocal before
        s = m.group()
        if s[0] == '"':
            if before.lower() not in ('stack', 'script'):
                s = MESSAGE.sub(message, s)
            before = s
            return s
        if s[:2] in ('/*', '--', '//') or s[0] == '#':
            return NAME.sub(lambda n: n.group() if n.group().lower() in OLD_TEXTS and STACK.search(s[:n.start()])
                            else new_names.get(n.group().lower(), n.group()), s)
        if s[0].isalpha() or s[0] == '_':
            s = new_names.get(s.lower(), s) if before.lower() != 'the' else s
            before = s
        return s
    return SCRIPT.sub(part, text)


def rename_patch(text, new_names, in_texts=()):
    """A patch of a stack in the binary format: the lines of scripts in it,
    which are between bars, and what is said about it."""
    lines, script = [], []

    def end():
        if script:
            lines.extend('|%s|' % line for line in rename_script('\n'.join(script), new_names, in_texts).split('\n'))
            script.clear()
    for line in text.split('\n'):
        if len(line) > 1 and line[0] == line[-1] == '|':
            script.append(line[1:-1])
            continue
        end()
        lines.append(NAME.sub(lambda n: new_names.get(n.group().lower(), n.group()), line) if line[:1] == '#' else line)
    end()
    return '\n'.join(lines)


def rename_doc(text, new_names):
    """A page of the documentation: the names of handlers in it, but for the
    synonyms."""
    synonyms = SYNONYMS.search(text)
    parts = [text] if synonyms is None else [text[:synonyms.start()], synonyms.group(), text[synonyms.end():]]
    parts[::2] = [NAME.sub(lambda n: new_names.get(n.group().lower(), n.group()), part) for part in parts[::2]]
    return ''.join(parts)


def rename_names(text, new_names):
    """A text: the names of handlers in it, but for those of a stack too."""
    return NAME.sub(lambda n: n.group() if n.group().lower() in OLD_TEXTS
                    else new_names.get(n.group().lower(), n.group()), text)


def new_name(name):
    """The name that the engine has for it now: the same if it keeps it."""
    if CLASSES.match(name):
        return NEW + CLASSES.match(name).group(1)
    # (The Mac's linker is told _MCExternalInitialize)
    if OLD not in name or name in KEEP or name[:1] == '_' and name[1:] in KEEP or FOREIGN.match(name):
        return name
    return INSIDE.sub(NEW, name)


def rename(text):
    """The text with every name in it renamed."""
    text = PASTED.sub(lambda m: m.group(1) + NEW, NAME.sub(lambda m: new_name(m.group()), text))
    return FILE.sub(lambda m: FILES[m.group(1)], text)


def rename_c(text):
    """A C++ source: as rename(), but text that is a name and nothing else
    is what others know it by."""
    def part(m):
        s = m.group()
        if s[0] == '"' and len(s) > 2:
            inner = s[1:-1]
            if (NAME.fullmatch(inner) and INSIDE.search(inner) and not RENAMED_TEXT.match(inner)
                    and not CLASSES.match(inner)):
                return s
        return rename(s)
    return ALIAS.sub('', PARTS.sub(part, text))


NEW_IDE_HANDLERS = handlers(IDE_HANDLERS)
NEW_HANDLERS = dict(NEW_IDE_HANDLERS, **handlers(HANDLERS))


def by_line(change, text):
    """change(text), but for the lines that say they keep an old name."""
    if MARK not in text:
        return change(text)
    kept = []

    def hide(m):
        kept.append(m.group())
        return '\1%d\1' % (len(kept) - 1)
    text = re.sub(r'[^\n]*%s[^\n]*' % re.escape(MARK), hide, text)
    return re.sub('\1([0-9]+)\1', lambda m: kept[int(m.group(1))], change(text))


def change_for(path):
    """What is done to the text of the file at the path in the repository,
    or None."""
    if path in LEFT or path.startswith(NAME_PATCHES):
        return None
    extension = os.path.splitext(path)[1]
    if extension == '.livecodescript' and path.startswith(SCRIPTS) and not path.startswith(OLD_SCRIPTS):
        return lambda text: rename_script(text, NEW_HANDLERS, NEW_IDE_HANDLERS.keys() - OLD_TEXTS)
    if extension in ('.lcdoc', '.md') and path.startswith(DOCS):
        return lambda text: rename_doc(text, NEW_HANDLERS)
    if (path.startswith(STACK_SCRIPTS) and extension == '.livecodescript' and not path.startswith(OLD_STACKS)
            or path.startswith(STACK_PATCHES)):
        return lambda text: change_of_stack(path, text)
    if path.startswith(DEFINITIONS):
        return lambda text: rename_names(text, NEW_HANDLERS)
    if path.startswith(MENTIONS) and extension in ('.py', '.md', '.yml') and not path.startswith(NO_MENTIONS):
        return lambda text: rename_names((change_of_code(path, extension) or str)(text), NEW_IDE_HANDLERS)
    return change_of_code(path, extension)


def change_of_stack(path, text):
    """The copy in text of a script in a stack, or a patch of one."""
    change = rename_script
    if path.startswith(STACK_PATCHES):
        change = rename_patch
        path = 'stack-scripts/ide/' + re.search('^file: *(.*)$', text, re.M).group(1)
        if not path.startswith(STACK_SCRIPTS) or path.startswith(OLD_STACKS):
            return text
    # (The copy in text begins with what it is a copy of)
    head, text = ('', text) if change is rename_patch else (text[:text.index('\n\n')], text[text.index('\n\n'):])
    return head + change(text, NEW_IDE_HANDLERS if STANDALONE_STACKS.search(path) else NEW_HANDLERS,
                  NEW_IDE_HANDLERS.keys() - OLD_TEXTS)


def change_of_code(path, extension):
    """The same, for the engine's own names."""
    if path.startswith('thirdparty/') and extension in ('.gyp', '.gypi'):
        return rename
    if path.startswith(tuple(folder + '/' for folder in ENGINE + CHECKS)):
        if extension in C_FAMILY:
            return rename_c
        if extension == '.md' or extension in OTHER:
            return rename
        if extension == '.livecodescript':
            return lambda text: COMMENT.sub(lambda m: rename(m.group()), text)
    if path.startswith(TEXT) or path in LISTS:
        return rename
    return None


def renamed_file(path, data):
    """The bytes of a file, renamed, or the same."""
    change = change_for(path)
    if change is None or b'\0' in data:
        return data
    # (a source may be in any encoding: the names are ASCII in all of them)
    return by_line(change, data.decode('latin-1')).encode('latin-1')


def renamed_path(path):
    """The path that the file has now."""
    folder, name = os.path.split(path)
    stem = name.split('.')[0]
    if path.startswith(DOCS) and name.endswith('.lcdoc') and stem.lower() in NEW_HANDLERS:
        return '%s/%s.lcdoc' % (folder, NEW_HANDLERS[stem.lower()])
    new = FILES.get(stem) or new_name(stem)
    if change_for(path) is None or not path.startswith(tuple(f + '/' for f in ENGINE)) or new == stem:
        return path
    return '/'.join(filter(None, (folder, new + name[len(stem):])))


def git(folder, *arguments):
    return subprocess.run(('git',) + arguments, cwd=folder, check=True, stdout=subprocess.PIPE).stdout


def renamed_commit(folder, commit, parents=()):
    """A commit of the tree that the commit has, renamed. Nothing else is
    touched: no branch, no index, no file."""
    with tempfile.TemporaryDirectory() as temporary:
        environment = dict(os.environ, GIT_INDEX_FILE=os.path.join(temporary, 'index'))

        def index(*arguments, **options):
            return subprocess.run(('git',) + arguments, cwd=folder, check=True, stdout=subprocess.PIPE,
                                  env=environment, **options).stdout
        index('read-tree', commit)
        entries = []
        for line in index('ls-files', '-s', '-z').split(b'\0'):
            if line:
                (mode, blob, _), path = line.split(b'\t', 1)[0].split(), line.split(b'\t', 1)[1].decode('utf-8')
                if mode.startswith(b'100') and change_for(path) is not None:
                    entries.append((mode.decode(), blob.decode(), path))
        contents = index('cat-file', '--batch', input=''.join(e[1] + '\n' for e in entries).encode())
        changed, new, at = [], [], 0
        for mode, blob, path in entries:
            end = contents.index(b'\n', at)
            size = int(contents[at:end].split()[2])
            before = contents[end + 1:end + 1 + size]
            at = end + 1 + size + 1
            after, new_path = renamed_file(path, before), renamed_path(path)
            if after != before or new_path != path:
                file = os.path.join(temporary, str(len(new)))
                with open(file, 'wb') as f:
                    f.write(after)
                new.append(file)
                changed.append((mode, path, new_path))
        blobs = index('hash-object', '-w', '--no-filters', '--stdin-paths',
                      input=''.join(file + '\n' for file in new).encode()).decode().split()
        lines = ''
        for (mode, path, new_path), blob in zip(changed, blobs):
            if new_path != path:
                lines += '0 %s\t%s\n' % ('0' * len(blob), path)
            lines += '%s %s\t%s\n' % (mode, blob, new_path)
        index('update-index', '--index-info', input=lines.encode('utf-8'))
        tree = index('write-tree').decode().strip()
    arguments = ['commit-tree', '-m', 'With the new names: ' + commit, tree]
    for parent in parents:
        arguments += ['-p', parent]
    return subprocess.run(['git', '-c', 'user.name=rename_engine_names', '-c', 'user.email=none@example.invalid']
                          + arguments, cwd=folder, check=True, stdout=subprocess.PIPE).stdout.decode().strip()


def merge(folder, commit):
    """git merge --no-commit, with the new names on both sides."""
    def say(*arguments):
        return git(folder, *arguments).decode().strip()
    if say('status', '--porcelain', '--untracked-files=no'):
        print('There are changes that are not committed yet.')
        return 1
    ours = say('rev-parse', 'HEAD')
    theirs = say('rev-parse', '--verify', commit + '^{commit}')
    if theirs in say('merge-base', '--all', ours, theirs).split():
        print('Already up to date.')
        return 0
    # Both sides, what they have in common, what those have in common when
    # there are several, and so on: all that git looks at to merge
    commits = [ours, theirs]
    for commit in commits:
        for other in list(commits):
            if other != commit:
                commits += [c for c in say('merge-base', '--all', commit, other).split() if c not in commits]
    # The same commits, renamed, and which comes from which
    before = {c: [o for o in commits if o != c and say('merge-base', o, c) == o] for c in commits}
    renamed = {}
    for commit in sorted(commits, key=lambda c: len(before[c])):
        parents = [c for c in before[commit] if not any(c in before[o] for o in before[commit])]
        renamed[commit] = renamed_commit(folder, commit, [renamed[c] for c in parents])
    if say('rev-parse', ours + '^{tree}') != say('rev-parse', renamed[ours] + '^{tree}'):
        print('This branch has old names itself. Run this script without --merge first, and commit.')
        return 1
    # Merge those, and say then that it was the others (the tree of
    # renamed[ours] is that of HEAD, so moving HEAD there changes no file)
    of_git = os.path.join(folder, say('rev-parse', '--git-dir'))
    branch = say('rev-parse', '--symbolic-full-name', 'HEAD')
    git(folder, 'update-ref', '--no-deref', 'HEAD', renamed[ours])
    try:
        result = subprocess.run(('git', 'merge', '--no-commit', '--no-ff', renamed[theirs]), cwd=folder,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    finally:
        if branch == 'HEAD':
            git(folder, 'update-ref', '--no-deref', 'HEAD', ours)
        else:
            git(folder, 'symbolic-ref', 'HEAD', branch)
    if not os.path.exists(os.path.join(of_git, 'MERGE_HEAD')):
        print(result.stdout.decode('utf-8', 'replace'))
        return 1
    with open(os.path.join(of_git, 'MERGE_HEAD'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(theirs + '\n')
    with open(os.path.join(of_git, 'MERGE_MSG'), 'w', encoding='utf-8', newline='\n') as f:
        f.write("Merge commit '%s'\n" % theirs)
    unsettled = say('diff', '--name-only', '--diff-filter=U')
    if unsettled:
        print('Conflicts to settle in:\n' + unsettled)
        return 1
    print('Merged. Look at it, and commit.')
    return 0


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('folder', nargs='?', default=os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
    either = parser.add_mutually_exclusive_group()
    either.add_argument('--check', action='store_true', help='change nothing, and fail if something would change')
    either.add_argument('--merge', metavar='COMMIT', help='merge a commit that has the old names')
    options = parser.parse_args(argv)
    if options.merge:
        return merge(options.folder, options.merge)
    changed = []
    for path in git(options.folder, 'ls-files', '-z').decode('utf-8').split('\0'):
        file = os.path.join(options.folder, path)
        if not path or change_for(path) is None or os.path.islink(file) or not os.path.isfile(file):
            continue
        with open(file, 'rb') as f:
            before = f.read()
        after, new_path = renamed_file(path, before), renamed_path(path)
        if after == before and new_path == path:
            continue
        changed.append(path)
        if options.check:
            print('%s has old names' % path)
            continue
        if after != before:
            with open(file, 'wb') as f:
                f.write(after)
        if new_path != path:
            git(options.folder, 'mv', path, new_path)
    print('%d files %s' % (len(changed), 'to rename names in' if options.check else 'changed'))
    return 1 if options.check and changed else 0


if __name__ == '__main__':
    sys.exit(main())
