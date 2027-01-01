# Taking over the IDE's windows

This page is for whoever goes on with the new windows of the IDE. It says what is done,
what was tested, what is missing, and what was learned on the way. Everything here is in
OXT-Beyond Experimental only. Last brought up to date: 1 January 2027. Take the page out
once the work is merged.

The goal: the IDE's own windows look and work as one, in the look that Learn and
Components have, in light and dark. They should do at least what the old ones did,
faster, and everything new has tests.

## Where things stand

The branch starts at `5dd92dcb0`, a state of pull request 108 that is not merged yet.

| Commit | What it holds |
|---|---|
| `65780fe4e` | The finished windows: Message Watcher, Find and Replace, Preferences, Recent Stacks, Plugin Settings, and the two kits that they share |
| `05db9db30` | **Unfinished:** Standalone Settings. The old window is out, and the new one has three of its sections. Nothing can be built with it. Revert this commit to have the old window back |

Tested, on Linux only:

* Each finished window has tests of its own (`ide/tests/core`, `messagewatcher`, `search`,
  `preferences`, `plugins`, `menubar`, `messagebox`), and they passed.
* All IDE tests passed once, before Plugin Settings and the lists of `revSettingsKit`
  were added. The build tools' tests were run then too: 2 of 8,414 failed, and both
  passed after a repair.
* The new Standalone Settings was only opened and looked at. It has no tests.

Before the finished part is merged:

1. Wait for pull request 108 and the joint one after it, then merge main into the branch
   and build the engine again.
2. Run all IDE tests, the build tools' tests, `tools/ci/check_ide_stacks.py`, the compile
   and strict checks, and the whole IDE tour in light and dark.
3. Run the tests of Learn, Academy, Components and Share: the wheel's handler and
   `lkForget` in `revlearnkit.livecodescript` changed, and these windows use them.
4. Look at the windows on Windows and macOS. On macOS the words of check boxes may sit 2
   points too high.
5. Add the changelog lines at the end of this page as a fragment with the pull request's
   number, and a paragraph to `THIRD-PARTY-NOTICES.md` (after the one on Learn's icons):
   `revtoolkit.livecodescript` draws more Lucide icons of the same version and license.
6. `LEGACY-TODO.md` links to a script in `palettes/tools/scriptsnippets`, which is gone.

## How a window is made

`ide/Toolset/palettes/toolkit/revtoolkit.livecodescript` (prefix `tk`) has the controls
of a tool window. `revsettingskit.livecodescript` beside it (prefix `sk`) has windows of
settings: sections at the left, cards with rows at the right, a search, and a way back to
the first value for each row. Their opening comments describe every call and the whole
array that describes a window. A window is a script-only stack that takes a kit with
`oxtIDEUseKit`. Good patterns are `palettes/plugin settings/revplugineditor.livecodescript`
(small) and the two scripts in `palettes/preferences`.

* Colors come only from `lkColor` and `lkMix` of `revLearnKit`. On the window's own
  ground use "soft" for small words: "muted" has too little contrast there.
* `ide/tests/_toolwindows.livecodescript` has helpers for tests: words that are hard to
  read, controls that overlap, words without room, and answers to the IDE's questions.
* A file with a version in its name (`x.8.rev`) wins over one without, so an old binary
  stack has to be gone from an install before the new script is opened.
* A window that handles a message its kit handles too must `pass` it.
* Read settings from a copy of the array, not from the stack's property for each row: a
  page asks for each value two or three times.
* The names of public handlers begin with `oxt`. Old names that begin with `rev` go on
  working through `alias "rev*" for "oxt*"` (`tools/ci/tests/test_engine_names.py`).

## Standalone Settings: what is there and what is missing

`palettes/standalone settings/revstandalonesettings.livecodescript` is the window, and
`revstandalonesettingsrows.livecodescript` knows the rows, reads and writes the settings.
General, Stacks and Files are written. The old window, its behaviors and its patches are
in git before `05db9db30`, with readable scripts in `stack-scripts`.

Rules for the rest:

* The settings stay in `cRevStandaloneSettings` of the main stack, under the same names.
* Opening the window writes nothing. The first real change also writes what was missing.
* The standard Windows icons are kept as empty, and a stored path that ends with
  `/Sample Icons/genericapp.ico` or `genericdoc.ico` counts as the standard icon.

Still to write in the window: `oxtUpdateStandaloneProgress pMessage` and
`oxtConfirmInclusion pName, @rInclude, @rSilenceWarning`, which
`ide-support/revsblibrary.livecodescript` sends to it, and the sections:

* **Inclusions.** "inclusions" is "search" or "select". The list comes from
  `oxtSBInclusionsByTitle(oxtSBAvailableInclusions())`. A widget or library is a line with
  its id in `extensions`, a script library a line with its title in `scriptLibraries`, an
  external a line in `externals`, a database driver one in `databaseDrivers`, a resource a
  key with its id. Change only the one line, so that entries of extensions that are not
  installed stay. A resource that is off must be kept as false: empty is taken for true.
  `oxtSBSearchForInclusions` finds what a stack uses now. Extensions can have settings of
  their own (`oxtIDEStandaloneSettingsInfoOfExtension`), and those must be within reach
  while inclusions are searched for too.
* **Mac** ("OSX,…"). Targets `MacOSX x86-64` and `MacOSX x64-ARM64`, one or the other. A
  stack that is still set to 32-bit is built as 64-bit: say so.
* **Windows** ("Windows,…"). Targets `Windows` and `Windows x86-64`; icons, versions,
  version texts, `uacExecutionLevel`, `usePixelScaling` (empty means true). Make
  `Windows,UUID` with `oxtSBGenerateUUID()` when it is empty.
* **Linux** ("UNIX,…"). Targets with an engine or that are on, and four dialogs.
* **Android** ("android,…"). The builder writes a feature or permission for every *key* of
  `device capabilities` and `application permissions`, whatever its value: one that is not
  wanted must have no key, and a change must leave the others alone. Worth a row now, as
  only scripts could set them: `documentTypes`, `adaptive icon`, `themed icon`,
  `adaptive icon background`, `allow http`. The guide explains each setting.
* **Web** ("emscripten,…"): title, icon, splash, background, position, appearance,
  `fieldBackground`, `fonts`.
* **Error Reports** (`errorDialog…`). The old page could not be reached. Try first that
  the builder's part works.

The old file also held four stacks that the builders use, and each needs a file of its
own now: `revStandaloneProgress` (field 1 has the message), `revBuildResults` (modal,
property `cWarnings`), `revStandaloneInclusionWarning` (modal, `cInclusion`, `cInclude`,
`cSilenceWarning`) and `revErrorReport`, which is copied into standalones and so must not
need a kit.

To change with it: `ide/tests/standalonesettings`, `tests/lcs/standalonesettings`,
`tour_standalone_settings` in `tools/ci/ui-tour.livecodescript` and its neighbors in
`ui-tour-more.livecodescript`, the build tools' tests and baselines that name the old file
or its patches, `kIconsForLight` and `kIconStacks` in `revidelibrary.8`, and the guide
"Deploying Your Application" with its pictures.

Faults of the old window that must not come back: the boxes for pixel scaling and the
Linux color chooser did not show the stack's setting; a UAC level did not mark the stack
as changed; including property profiles called a handler that does not exist; Ask Dialog
and Answer Dialog could not be left out; away from a Mac its target could not be turned
off; permissions set by a script were dropped at the first click.

One more, in `ide-support/revsaveasstandalone.livecodescript`: `oxtCopyReferencedFiles`
calls `oxtCopyReferencedFile` for players without its last parameter, so their files go to
the wrong place.

## Not begun

Menu Builder, Extension Manager, Extension Builder, Object Library, Replicate, Navigator,
Rotate By, the icon and color choosers, page setup and printing, and the answer and ask
dialogs. They are binary stacks: either a new script-only window, or a script that gives
the old one the new look as it opens.

## With the color choices

The color choices are a change of their own and meet this one in Preferences. When both
are in: their patch for the old Preferences goes (`revpreferencesgui-look-accent-5.txt`),
and so does their test of it, which `ide/tests/preferences` covers. A window hears of a
new color through `ideLookColorChanged`, and has to pass it on to its kit.

## What behaves differently now

* **Find and Replace:** All Other no longer finds a field's text, or the colors and sizes
  of single words, through its htmlText. The edge of the column Type cannot be dragged.
* **Preferences:** settings that nothing read any more are gone, and so is the switch for
  the menu bar's place, which the menu bar turned on again at every start. Opening a page
  changes nothing. Choosing a backdrop color no longer brings the backdrop back at the
  next start. The IDE no longer loads Preferences at its start.
* **Plugin Settings:** `revMouseMove`, `revSelectionChanged` and `revResizeStack` are not
  offered, as nothing sends them; what is stored for them stays. Settings are kept at
  once. Plugins hear of every change of the tool, not only of those from the browse tool.
* **Menu bar:** its buttons are brought up to date a moment later, once for all changes.
* **Gone:** the 18 files in `palettes/tools/scriptsnippets`, which nothing read, and eight
  handlers of the old windows (`tools/old-ide-handler-names.txt`).

## Changelog lines

`#0` stands for the pull request's number.

```text
- Find and Replace is a new window in the look of the rest of the IDE, light and dark. It shows each place that it found, and what it would be, before anything is replaced; replaces in all, in some of the objects or in single places; takes the last replacings back (Undo); keeps capitals if wanted ("Invoice" becomes "Receipt", "invoice" becomes "receipt"); finds whole words; and looks through all stacks in memory and the folders in a folder too. It goes to the very line of a script or the words in a field. Text that has styles keeps them, and a search of a big stack is four to ten times as fast (oxt-beyond/beyond-experimental-dev#0)
- Message Watcher: a new window in the same look. It keeps up with thousands of messages without slowing down the scripts that send them, keeps the last 10,000 (it was 100), and can be searched while it grows. What is not to be listed is chosen in the window itself. A message that is chosen stays where it is, and its script or its object's properties are one click away (oxt-beyond/beyond-experimental-dev#0)
- Preferences is a new window in the same look, light and dark. All settings are in 12 sections, with a search over all of them, and each says what it does. Each shows when it is not at its default and can be put back alone, a whole section or everything. It opens in a fifth of the time, some settings that had no control before have one, and some that no longer did anything are gone (oxt-beyond/beyond-experimental-dev#0)
- Recent Stacks (File > Open Recent Stack > Browse) is a new window too: pictures of the stacks you opened last, with a search (oxt-beyond/beyond-experimental-dev#0)
- Scripts that make or rename many objects while the IDE runs are up to 25 times faster: the menu bar's buttons are brought up to date once for all of them, and a closed Message Box does nothing (oxt-beyond/beyond-experimental-dev#0)
- Plugin Settings is a new window in the same look: your plugins in a list with a search, and for each when it opens, how, and what the IDE tells it, in plain words. A plugin can be added from its file there. Plugins set to open when the IDE quits do so again, every change of the tool reaches the plugins that ask for it, a plugin that is a script-only stack can have settings, and settings are never again written into another stack that has the plugin's name (oxt-beyond/beyond-experimental-dev#0)
```
