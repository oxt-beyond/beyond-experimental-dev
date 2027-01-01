# The engine's names

The classes, functions, constants and macros of the engine begin with
`OXT`. They began with `MC` until 0.2.10, for MetaCard, the program whose
engine this was in the 1990s:

| Before | Now |
| --- | --- |
| `MCStack`, `MCStringRef`, `MCStringCopy()` | `OXTStack`, `OXTStringRef`, `OXTStringCopy()` |
| `kMCTrue`, `__MCString`, `MC_DLLEXPORT` | `kOXTTrue`, `__OXTString`, `OXT_DLLEXPORT` |
| `MCscreen`, `MCS_open()`, `MCU_strtol()` | `OXTscreen`, `OXTS_open()`, `OXTU_strtol()` |
| the files `mcstring.h`, `mcio.cpp`, `MCBlock.h`, `revbuild.h` | `oxtstring.h`, `oxtio.cpp`, `OXTBlock.h`, `oxtbuild.h` |
| the Mac's Objective-C classes `com_runrev_livecode_MCWindow`, `com_livecode_MCObjcDelegate` | `OXTWindow`, `OXTObjcDelegate` |

The rule has no exceptions but those below, so a name in an old bug
report, a crash report or LiveCode Community's source is found by reading
`OXT` for its `MC`. Nothing else changed with it: the functions are the
same, and the machine code is.

## Where the renaming stands

The state on 31 December 2026, for whoever goes on with it. The names from
MetaCard (`MC`, `mc`) and Runtime Revolution (`rev`) go step by step, the
engine first. A pull request with a step in it brings this page up to date too.

| Step | What gets a new name | State |
| --- | --- | --- |
| 1 | The names in the engine's code: `MCStack` | done ([#74](https://github.com/oxt-beyond/beyond-experimental-dev/pull/74)) |
| 2 | The engine's source files, and the Mac's Objective-C classes | done ([#79](https://github.com/oxt-beyond/beyond-experimental-dev/pull/79)) |
| 3 | The engine's own words in scripts: `the revAvailableHandlers` | done ([#79](https://github.com/oxt-beyond/beyond-experimental-dev/pull/79)) |
| 4 | The commands and functions that programs use, of the IDE's libraries and of the externals: `revCopyFile`, `revOpenDatabase`. 513 names | done ([#90](https://github.com/oxt-beyond/beyond-experimental-dev/pull/90)) |
| 5 | The IDE's own handlers: `revIDEGetPreference`. 1,529 names, in its script files and in 34 of its windows in the binary format | done ([#90](https://github.com/oxt-beyond/beyond-experimental-dev/pull/90)) |
| 6 | Identifiers that begin with `com.livecode` or `com.runrev`: the kinds of the extensions, the Java classes of the Android engine | not started. It has to be decided first if they change at all, since stacks, installed extensions and apps have them stored |

**It is in Experimental only.** OXT-Beyond's main branch has the old names.
What comes from there gets the new ones on the way in ("Merging source that
has the old names", below). The renaming goes to OXT-Beyond only when it is
decided that it moves there, not with a fix that is taken over.

**The old names go on working**, for each step in another way:

- 1 and 2: the linker gives the functions that a compiled extension or an
  external can ask for their old names too ("What keeps its old name").
- 3: both words are in the engine's table ("Words of the script language").
- 4 and 5: a script can say that its handlers answer to a second name, with
  the line `alias "rev*" for "oxt*"`, which is new in the engine with step 4
  ("Commands and functions of the libraries", "The IDE's own handlers"). Each
  library and each script of the IDE gets that line, and an external has both
  names in its table. An engine from before has no such line, so a library
  that the standalone builder puts into a standalone keeps its old names in
  writing.

**Left alone in steps 4 and 5**, on purpose:

- The messages that a plugin or a program gets, such as
  `revSelectedObjectChanged` and `revXMLStartTree`: they have handlers for
  them by that name.
- `revInitialisationLibrary`, `revhtml5urllibrary` and the Data Grid's
  library: they go into standalones as they are.
- Four of the IDE's windows, which have a stack file format that a save would
  change: Page Setup (`revpagesetup.rev`), the editor of custom properties
  (`com.livecode.pi.customprops.livecode`), and `scripts.rev` and
  `Shortcut Reference.rev` of the documentation. They call the IDE by the old
  names.
- The names of the IDE's stacks and files, `revMenuBar` for one, which
  scripts and settings have in quotation marks.
- The lessons and the examples, which people also open in a release from
  before. They can have the new names once a release has them.

**When a release is made from this**, the runtimes that it offers for other
platforms have to be built from it too, or only the old names work in the
standalones made with them. The app engine for Android can be LiveCode
Community 9.6.3's, which never has the new ones.

## What keeps its old name

Other people's work knows some of the names, and it goes on working.

- **The functions that an extension can find by name.** A compiled xTalk
  Builder extension has `MCStringGetLength` and the like written in it.
  The engine and lc-run offer about 1,600 such functions by both names,
  on Linux, Windows, macOS and Android. `engine/old-names.txt` lists the
  old ones, and the linker makes them second names of the same functions
  (`engine/old-names.gyp`). A function that is new has one name, and is
  not added to the list. When one is removed, its line in the list goes
  too, or the linker stops with "undefined". In a browser it is the table
  in `engine/src/em-externals.cpp`, which has the old names only.
- **The handlers of the standard modules** (`engine/src/*.lcb`,
  `libscript/src/*.lcb`), `MCCanvasFillPath` for one. They are in every
  compiled extension that uses Builder's own syntax, so a widget compiled
  with new ones would not load in an engine from before, nor in
  HyperXTalk or LiveCode 9.6.3. `lc-compile` writes the C++ that calls the
  function by its new name (`FunctionOfBuiltin` in
  `toolchain/lc-compile/src/emit.cpp`). For the same reason an
  extension's source should bind to the old name of a function that has
  one: it then works in all of them.
- **What externals export**, `MCExternalInitialize` and its two fellows,
  and `MCCustomPrinterCreate` and `MCBrowserCefCreateFactory` of our own
  libraries.
- **Three types in `libexternal/include/revolution/external.h`**, which
  has both names of them.
- **The Mac's class of an application**, `com_runrev_livecode_MCApplication`,
  beside the new `OXTApplication`: the Info.plist of an application that was
  built before names it.
- **`com_runrev_livecode_nativeViewId`** and the three methods like it, by
  which an external's view and the window that it is in know each other on a
  Mac (`engine/src/mac-window.mm`, `revbrowser/src/osxbrowser.mm`).
- **Text that something outside the engine sees**: the names of the
  windows' classes on Windows, `MCPATH` and `MCNOFILES` in the
  environment, and what scripts can read.

A line with the words "an old name, kept" in a comment is left alone by
the script below.

## Words of the script language

The engine's own properties that begin with `rev` have a second word that
begins with `oxt`: `the oxtAvailableHandlers` is `the
revAvailableHandlers`. Both are in `engine/src/lextable.cpp`, with the
same number, and the old one stays for good. The Dictionary has the entry
under the new word, and the old one is its synonym.

- A script that is to run in an older version or another xTalk engine too
  has to use the old word. There the new one gives empty (`the
  oxtAvailableHandlers of me`), or the script does not compile (`the
  oxtLicenseInfo`).
- A widget has such a property as a custom one, or not at all, and it goes
  on having it by its old name (`lookup_name_for_prop` in
  `exec-interface-widget.cpp`).
- `mcEncrypt`, `revRelicense` and `revRuntimeBehaviour` do nothing any more
  and have no new word. `exit to metacard` has one from long ago, `exit to
  top`. The `mci` of `mciSendString` is Windows' Media Control Interface.
- A new word of the engine takes its name from scripts: they cannot declare
  a variable by it. So it begins with `oxt`, and `tests/lcs/core/engine/oxt-words`
  fails if a word for a command or a function begins like that, which would
  take the name of a handler.

## Commands and functions of the libraries

The commands and functions that stacks use, and that the engine does not
have itself, begin with `oxt` as well: `oxtCopyFile`, `oxtOpenDatabase`,
`oxtXMLCreateTree`. They began with `rev`, and go on answering to those
names. `tools/old-handler-names.txt` lists them by the old names.

- **A library of the IDE** (`ide/Toolset/libraries`) has its handlers
  written with the new names, and a line between them:

  ```
  alias "rev*" for "oxt*"
  ```

  With it, every public handler of that script whose name begins with
  `oxt` has a second name that begins with `rev`, for a call, `send`,
  `dispatch`, `getProp` and `setProp` (`OXTHandlerArray::addothernames` in
  `engine/src/hndlrlst.cpp`). It is not a rule for all scripts: a stack
  may have an `oxtCopyFile` of its own that calls `revCopyFile`, and with
  such a rule it would call itself. An engine without the line leaves it
  out, as every line there that declares nothing. The Dictionary describes
  it (`alias`), because other libraries can use it.
- **An external** (`revdb`, `revxml`, `revzip`, `revspeech`,
  `revvideograbber`, `revbrowser`) has both names in its table.
- **A library in a standalone** gets the old names back, and the line
  `alias "oxt*" for "rev*"` (`oxtSBStandaloneLibraryFile` in
  `ide-support/revsblibrary.livecodescript`): the standalone's engine can be
  an earlier one that knows neither the line nor the new names, such as
  LiveCode Community 9.6.3's for Android. So in the script of such a
  library no word but the old name of a handler, renamed, may begin with
  `oxt` and a capital letter (`tools/ci/tests/test_engine_names.py`).
- **A name in quotation marks stays the old one** in the IDE's scripts,
  `send "revUpdateGeometry" to tStack in 250 milliseconds`. It is what a
  stack's own script may handle, and what others look for in the
  `pendingMessages`.
- **What looks for a handler by a name that somebody typed** has to know both.
  `the revAvailableHandlers` and the "handlers" of `the revScriptDescription`
  have the names that the handlers are written with. The description has the
  second ones under "aliases", and "Go to definition" in the Script Editor and
  the message box look there too.
- **Scripts that an earlier engine runs** stay with the old names: the
  extensions and plugins (people install them in other versions), the Data
  Grid's, which go into standalones as they are, and the parser of the
  documentation, which `tools/ci/build_docs.sh` runs in a released engine.
- **The Dictionary** has one entry for both, under the new name. The old
  one is its synonym, and finds it in the Dictionary, in the Script Editor
  and in links.

The script below renames in the IDE's scripts and the documentation too.

## The IDE's own handlers

The other handlers of the IDE begin with `oxt` as well, in its script files
and in its stacks in the binary format, such as the App Browser:
`revIDEGetPreference` is `oxtIDEGetPreference`, `revSBLibrary`'s
`revSBUpdateSettingsForExtensions` is `oxtSBUpdateSettingsForExtensions`.
`tools/old-ide-handler-names.txt` lists them by the old names. Each script
that has some has the line `alias "rev*" for "oxt*"`, so a plugin that calls
`revIDEGetPreference`, or sends a message by an old name to one of the IDE's
stacks, does so as before.

- **What a plugin gets keeps its name**: `revSelectedObjectChanged`,
  `revSaveStackRequest` and the other messages that the plugin settings
  offer. A plugin's own stack says by name which of them it wants, and has
  handlers for them.
- **In quotation marks** a name is renamed when it is what is sent
  (`send "oxtMenubarBuildMenus" to me in 5 milliseconds`), but not when it is
  the name of a stack too (`stack "revStandaloneSettings"`), nor when a stack
  that somebody installed can be the one that takes it
  (`OLD_TEXTS` in `tools/rename_engine_names.py`).
- **These keep the old names**: `revInitialisationLibrary` and
  `revhtml5urllibrary`, which go into standalones as they are; the examples,
  which are programs; and four stacks in a file format that a save would
  change (`OLD_STACKS` in the script). The IDE finds what those call by the
  old names. The answer and the ask dialog go into standalones too, so they
  call the libraries by the old names.
- **The stacks in the binary format** got the names through the patches
  `tools/oxt/ide-stack-patches/00-oxt-names-*.txt`. They come before the other
  patches, which have the new names in what they look for and in what they
  write. The script looks at the copies in text, `stack-scripts/`, to find a
  name that is left: change the stack with a patch then, not the copy
  ([tools/oxt/README.md](../../tools/oxt/README.md#binary-ide-stacks)).
- **A new handler of the IDE** begins with `oxt`, or with `ide`, and one that
  comes with a merge and begins with `rev` goes into the list; then run the
  script. `tools/ci/tests/test_engine_names.py` fails until then.
- **A check that runs this checkout's scripts in a release** may meet an IDE
  or an engine that knows the old names only. The one of the Android builder
  gives the builder the old names there (`tools/ci/android_check.py overlay`),
  and what a check calls in the release's IDE it calls by the old name, which
  both know.

## Merging source that has the old names

OXT-Beyond's main branch has the old names, and so has a branch that was
started before the change. `git merge` alone would find a conflict in every
line with a name in it that both sides changed, and new lines would bring
old names back. `tools/rename_engine_names.py` made the change, and makes
it on what is merged too:

```sh
git fetch beyond main
python3 tools/rename_engine_names.py --merge beyond/main
# settle the conflicts, if there are any
git commit
```

It gives the result and the conflicts that `git merge --no-commit` would
have given if both sides had had the new names from the start.
`tools/ci/sync_beyond_main.py`, which keeps `main` up to date with
OXT-Beyond's, merges this way.

A branch of your own from before the change gets the new names first:

```sh
git show origin/main:tools/rename_engine_names.py > ../rename.py
git show origin/main:tools/old-handler-names.txt > ../old-handler-names.txt
git show origin/main:tools/old-ide-handler-names.txt > ../old-ide-handler-names.txt
python3 ../rename.py .
git commit -am "Give the engine's names their new form"
python3 ../rename.py --merge origin/main .
git commit
```

For code taken from LiveCode Community or HyperXTalk, copy it in and run
`python3 tools/rename_engine_names.py`. It leaves what has the new names
as it is. CI fails if a source has old ones
(`tools/ci/tests/test_engine_names.py`).

## Who changed a line

The commits that only renamed are in `.git-blame-ignore-revs`. GitHub
leaves them out by itself; for your own clone:

```sh
git config blame.ignoreRevsFile .git-blame-ignore-revs
```
