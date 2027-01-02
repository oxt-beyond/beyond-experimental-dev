# Contributing to OXT-Beyond

Thank you for helping. Bug reports, fixes, documentation, testing on
different Windows, macOS and Linux setups and work on the plans listed
in the
[README](README.md#known-limitations-and-plans) are all welcome.

This project is small and run by volunteers. Please be patient with
reviews, and be kind to each other: everyone taking part is expected to
follow the [Code of Conduct](CODE_OF_CONDUCT.md). Questions about using
OXT-Beyond are best asked on the
[OpenXTalk forums](https://openxtalk.org/forum/) (see
[SUPPORT.md](SUPPORT.md)); this repository's issues are for bugs and
feature requests.

## Licence of contributions

There is **no contributor licence agreement** (CLA). LiveCode Ltd needed
one because it also sold LiveCode under a commercial licence; this
project does not.

By opening a pull request you agree that your contribution is licensed
under the GNU General Public License version 3 ([LICENSE](LICENSE)) with
the same additional permission to combine the code with OpenSSL and
Microsoft ATL that LiveCode Ltd granted
([LICENSE-EXCEPTION.md](LICENSE-EXCEPTION.md)), and with the additional
term under GPLv3 section 7(b) in
[ADDITIONAL-TERMS.md](ADDITIONAL-TERMS.md), which asks those who pass
it on to keep the OXT-Beyond contributors' attribution. Only contribute work you
have the right to contribute. If you bring in work by someone else (for
example from an OpenXTalk forum post), say so in the pull request, with
its author, source and licence.

Commits do not need a `Signed-off-by` line.

## Before you start

- For anything bigger than a small fix, open an
  [issue](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/issues) first to
  talk about the idea. It saves work on both sides.
- Read [BUILDING.md](BUILDING.md) and get a local build working. Changes
  to the engine, externals or build files need to be built and tried
  before review. Changes to IDE scripts can be tried on Windows with a
  downloaded `OXT-Beyond-<version>-win-x86_64-binaries.zip` extracted
  into your clone, but the IDE compile check and packaging need
  Python 3.
- This project builds, packages and tests Windows x86-64, macOS (one
  universal app for Apple Silicon and Intel), Linux x86-64 and Linux
  arm64, builds the 32-bit Windows and Linux engines for their
  standalone runtimes, and builds the web engine for HTML5 standalones,
  the Stack Player and the web IDE. The Android engine is built here
  too, with a current NDK (`android-engine.yml`; see
  [BUILDING.md](BUILDING.md#15-building-the-android-engine)), and from
  0.2.7-rc.6.19 on every package carries it beside LiveCode Community
  9.6.3's prebuilt engine, which stays the builder's default: from
  0.2.8-dp.1 a stack set up for Android for the first time is built with
  OXT-Beyond's own, and one set up before keeps the engine it had (see
  the [README](README.md#known-limitations-and-plans)). A pull request
  that changes the engine, `engine/src/java` or the Android builder runs
  the Android workflows; they are not among the required checks below,
  so look at them and try not to break Android. iOS is not supported and its build is gone
  from the tree (the iOS Native Button widget stays, for the stacks that
  use it); please don't add iOS code back. The Linux and macOS builds run in CI (see
  [BUILDING.md](BUILDING.md#12-building-on-linux), sections 12 and 13),
  so the checks of a pull request build and test a change on all three
  platforms.

## Keeping old stacks working

Compatibility with existing stacks comes first, and a change that
breaks them is not merged. Stacks made with earlier releases, and with
the LiveCode and OpenXTalk versions this project comes from, must keep
opening, and old syntax must keep giving the results it gave before.
This holds for the engine, the externals, the IDE and the stack file
format.

- If a change could alter what a script sees, run the scripts it
  touches on the latest release and on your build, and compare the
  results. For a change to an external alone, the released engine can
  run with the old external and then the new one: pull request #81 did
  this for its library updates, running about 1,800 scripts on the
  released 0.2.4 engine with 0.2.4's externals and with its own.
- A change to how text is measured or drawn, or to how graphics are
  drawn (the engine's text and graphics code, libgraphics, or a library
  under them such as Skia, cairo or HarfBuzz), goes through the drawing
  diff: `python3 tools/ci/drawing_diff.py check --old <the release's
  standalone> --new <yours> --out <folder>` makes the same text and
  shapes in both engines on your machine and compares every measurement
  a script can read, every pixel, and everything in the PDFs that it
  prints the same cards to. (Another version of cairo writes the same page
  in other words. Its PDFs are compared by what their pages show:
  `python3 tools/ci/pdf_page.py <old.pdf> <new.pdf>` does the same for
  two files.) "Package checks linux-x86_64 (system)",
  "Build win-x86_64" and the two "Engine tests mac-..." jobs run it
  against the newest release on every pull request. A measurement that
  differs stops the work; a pixel or a PDF that differs is shown to the
  owner as before-and-after pictures (the check writes them, and the two
  PDFs) and is never accepted silently.
  A printer of Windows is another way through the engine:
  `python tools/ci/drawing_diff_printer.py check --old <release's
  standalone> --new <yours> --out <folder>` prints the same cards with
  "Microsoft Print to PDF" into files, and compares the pages.
  "Build win-x86_64" runs that too. What is meant to differ on Windows
  is in `tools/ci/drawing-changed-windows.txt`, with the reason, until
  the newest release does it so too. A card that could not be printed
  before and can now is no difference, only named.
  The web engine has its own copies of the drawing libraries, so it has
  the same check: `python3
  tools/ci/drawing_diff_web.py check --old <the release's
  Runtime/Emscripten/js> --new <yours> --engine <a desktop development
  engine> --out <folder>` (it needs Playwright's Chromium), which
  "Package checks linux-x86_64 (web)" runs. OXT-Beyond's own Android engine has its copies too,
  and `tools/ci/drawing_diff_android.py` makes the same check on the
  emulator of "Script tests on the emulator", between the newest
  release's engine and the build's. What is meant to differ there is in
  `tools/ci/drawing-changed-android.txt`. An entry can name a measurement
  too, once the owner has agreed to what scripts then get. The desktop
  check runs on Linux, Windows and macOS; the web's and Android's print
  no PDFs.
- What a script sets before it prints on Windows, and what the user
  chooses in the two print dialogs, has to come out on the paper:
  `python tools/ci/windows_print_check.py --engine <your standalone>`
  prints with "Microsoft Print to PDF" into files, reads their pages,
  and answers the dialogs as somebody would. "Build win-x86_64" runs it.
  It opens the dialogs on your screen for some seconds, and nothing goes
  to any other printer.
  `python3 tools/ci/mac_print_check.py --engine <your standalone>` does
  the same on a Mac, and also looks at what a printer is given and told.
  The Mac builds run it on both processors. It adds two printers that
  lead nowhere and takes them away again, so it needs a Mac that has no
  printer, and `sudo`.
- What a script gets from the panels of macOS for files, folders and
  colours (`answer file`, `answer folder`, `ask file`, `answer color`),
  over everything and as sheets, stays as it was:
  `python3 tools/ci/mac_panels_check.py --engine <your standalone>`
  opens them and answers them with the keyboard. The Mac builds run it on
  both processors. It types, so leave the computer alone meanwhile.
- What a player on a Mac says of its film, what it shows at which time,
  and what it tells a script while it plays, stays as it was:
  `python3 tools/ci/mac_player_check.py --engine <your standalone>` makes
  small films and plays them for two minutes. It takes players away while
  they play, too. The Mac builds run it on both processors.
- Old stack files are read by the newest release and by every Linux
  x86_64 and Windows x86_64 build in CI, and compared object by object
  (`tools/ci/stack_compat.py`; the job's summary lists what differs).
  Each engine then saves them in every format, and the files are
  compared byte for byte, so that a stack saved by a new version opens
  in the older ones as it did. A stack that the release reads or saves
  and the build does not fails the build. The 32-bit builds do the same
  with LiveCode Community 9.6.3 in the release's place. Run it yourself
  on any folder of old stacks with
  `python3 tools/ci/stack_compat.py --before <release's linux-x86_64-bin>
  --after <your build's> --corpus <folder>`, or with `--before-livecode`
  and a 32-bit build.
- xTalk Builder extensions find the engine's functions by their exported
  names, and the engine finds those of externals and database drivers in
  the same way. So a name that the newest release's programs and
  libraries export and a build's do not fails that build, on every
  platform (`python3 tools/ci/binary_compare.py --before <release's
  win-x86_64-bin> --after <your build's>`). A name that nothing can be
  using goes into `tools/ci/removed-exports.txt`, with the reason. The
  names that no one chose to export do not count: on Linux and macOS
  those that begin with an underscore, and ICU's.
- Externals that people have were made years ago, by other compilers.
  Every build for Windows, Linux and macOS but Linux's for arm64, which
  has no old ones, loads a set of them and uses it
  (`tools/ci/old_externals_check.py --bin <your build's>`): revXML,
  revZip, revSpeech (not on Linux) and revDB with its drivers, the 32-bit
  ones from LiveCode Community 9.6.3 and the 64-bit ones from the first
  OXT-Beyond for the system, 0.0.1 on Windows and 0.1.0 on Linux and
  macOS, and the old and the new revDB each with the other's drivers.
- Add new behaviour under new syntax or an option, not by changing what
  existing syntax does.
- When a fix has to change behaviour (a crash, a security hole), keep
  the old result wherever it can be kept, and list each difference that
  remains in the pull request and in the README's notes for the
  release.
- If something cannot be done without breaking old stacks, open an
  issue and ask before writing it.

## Branches and pull requests

- `main` is the only long-lived branch. Releases are tags on `main`
  (see [BUILDING.md](BUILDING.md#10-making-a-release)).
- Work on a feature branch in your fork (or, for maintainers, in this
  repository) with a short descriptive name, for example
  `fix-dark-mode-menus` or `docs-building`.
- Open a pull request against `main` and fill in the template.
- The checks of the three build workflows must pass before a pull
  request is merged: "Build win-x86_64"; "Build linux-x86_64", "Build
  linux-arm64" and "Package linux-x86_64"; "Build mac-arm64", "Build
  mac-x86_64", "Package mac-universal", "Test mac-universal (arm64)" and
  "Test mac-universal (x86_64)". If one fails, the log artifacts of its
  run help: `build-logs-win-x86_64` (`msbuild.log` and the logs of
  packaging, the smoke test, the IDE compile check, the engine tests,
  and the installer test), `build-logs-linux-<arch>`
  and `build-logs-mac-<arch>` (uploaded when a build fails),
  `package-logs-linux-<arch>`, `package-logs-mac-universal` and
  `test-logs-mac-universal-<arch>`.
- Keep each pull request to one change, or a few closely related ones.
  Update it by pushing more commits.
- Merge `main` into your branch only when GitHub reports a conflict, or
  when your change needs something merged since you started. A pull
  request does not have to be up to date with `main` to be merged, and
  a push that changes what a platform's build uses builds and tests that
  platform again (about two hours for all three). Changelog lines go in
  [changelog](changelog/README.md), so they cause no conflicts.
- A push that only takes in `main`, or only changes files that a build
  does not use (the changelog, for example), **keeps the result** of the
  pull request's last finished round if that passed in the last 24 hours:
  the builds show as skipped, and the page of the run says which run's
  result was kept and has its packages. To build all the same, choose
  "Re-run all jobs" there.
- A **draft** pull request runs the CI checks and the other workflows
  that its files start (the Android ones, for example), but the three
  build workflows, the Web IDE workflow and the Web host workflow skip
  it. Their first job, *Draft check*, asks GitHub whether the pull
  request is a draft at that moment, and the rest of the run is skipped
  if it is (the run itself then shows as passed, with a notice that
  nothing was built; "Draft status" marks the newest commit pending,
  "Platform builds", so that a draft's checks never show all green). Marking
  it ready for review starts them on its newest commit, so work in a
  draft while you are still pushing, and mark it ready when it is done.
  Merge only after the builds of that run have passed (or a later run
  has kept their result): the skipped builds of its draft commits show
  as checks too, but they tested nothing.

### How pull requests are merged

- **Ordinary changes** may be merged with "Squash and merge", which
  turns the pull request into one commit on `main`.
- **Pull requests that carry imported history must be merged with
  "Create a merge commit".** Never squash or rebase them. This applies
  to every pull request whose commits record other people's work with
  its original authors and dates, such as the OpenXTalk Lite IDE history
  (commits with their original authors), a future import of a
  newer OpenXTalk Lite, xTalk Suite or upstream LiveCode change, or any
  other history taken over from another repository. Squashing would
  replace those authors and dates with the maintainer's and lose the
  per-version commits; rebasing would rewrite every commit. Say in the
  pull request description that it carries imported history.

The upstream LiveCode branch model (`develop`, `develop-X.Y`,
`release-X.Y`, described in `docs/development/release_branching_policy.md`)
does not apply here.

## Commit messages

```text
Short summary of the change (about 72 characters at most)

A longer explanation of what the change does and why, wrapped at about
72 characters. Mention anything a reviewer would not guess from the
diff: alternatives you tried, things you could not test, follow-up
work.

Fixes #123
```

- Write the summary in the imperative ("Fix crash when ...", not "Fixed"
  or "Fixes").
- Refer to GitHub issues as `#N`. Writing `Fixes #N` in the commit message
  or pull request description closes the issue when the change is merged.
- Old commits use tags such as `[[ Bug 12345 ]]`, which refer to LiveCode
  Ltd's bug tracker (quality.livecode.com). Do not use them for new work.
- A commit that changes a binary stack without a patch file must say
  what changed in it (see [below](#binary-stacks)), because Git cannot
  show it.

## Coding style

The [guide to the untangled engine](docs/development/engine-guide.md) says
how the engine is put together, and where in it a change belongs.

Follow the style of the file you are editing (including tabs or spaces
and line endings). For new code, the upstream guides still apply:

- C++: [C++ coding style](docs/development/C++-style.md) and
  [use of C++ language features](docs/development/C++-features.md). The
  engine, its externals, its tools and the libraries in this repository
  are compiled as C++17 on every platform, so do not use language
  features newer than that. The settings are in `config/`
  (`tools/ci/tests/test_cxx_standard.py` checks every project). Only the
  browser's CEF code (in revBrowser, libbrowser, the CEF helper processes
  and CEF's wrapper library) is compiled as C++20, because CEF 156's
  headers need it: with the same compiler on Windows, and with g++-10 on
  Linux x86-64 (`tools/cxx_by_std.sh`; the system's compiler where there
  is no g++-10). The names of the engine's classes, functions, constants
  and macros begin with `OXT`, as `MC` did before 0.2.10
  ([the engine's names](docs/development/engine-names.md)); CI fails on an
  old one.
- xTalk Builder:
  [Builder Style Guide](docs/guides/Builder%20Style%20Guide.md).
- xTalk script in the IDE: keep the style of the surrounding script.
  Mark changes to inherited scripts with a comment that starts with
  `-- OXT-Beyond:` and says why. Keep the existing dated comments, in the
  form `(name 28-6-24)`; they are the
  record of their changes.
- Python (`tools/oxt/`, `tools/ci/`): Python 3.8 or later, standard
  library only, working on Windows, Linux and macOS.
- PowerShell (`tools/ci/`): must run in both Windows PowerShell 5.1 and
  PowerShell 7, with `$ErrorActionPreference = 'Stop'`, and must check
  `$LASTEXITCODE` after running programs.
- Documentation: [docs/contributing_to_docs.md](docs/contributing_to_docs.md)
  describes the dictionary and guide formats. Its parts about LiveCode's
  CLA, build servers and bug tracker do not apply here.
- Batch and command files (`*.bat`, `*.cmd`) are checked out with
  Windows (CRLF) line endings; keep them that way. Shell scripts
  (`*.sh`, `*.inc`) must use Unix (LF) line endings.

Please do not reformat code you are not otherwise changing; it makes
the real change hard to review.

## Changing the IDE

The IDE is in `ide/` (and 11 libraries in `ide-support/`). Much of it is
stored in binary stacks (`*.livecode`, `*.rev`, `*.oxtstack`), which Git
can store but not diff or merge.

### Prefer script-only stacks

- Put new IDE code in script-only stacks (`*.livecodescript`), for
  example a new library in `ide/Toolset/libraries/`, rather than in a
  binary stack. They can be reviewed, diffed and merged like any other
  text file.
- When you need to change a script that lives inside a binary stack,
  consider moving it into a script-only stack first (for example as a
  behavior), in its own commit.

### Binary stacks

- Change the scripts and properties of objects in binary stacks with a
  patch file in `tools/oxt/ide-stack-patches/`, applied with
  `tools/oxt/ide-stack-patch.sh`, and commit the patch file together
  with the stack it changes (see
  [BUILDING.md](BUILDING.md#11-working-on-the-ide)). The patch is the
  reviewable record of the change, and CI checks that every patch is
  applied.
- Do not open and save binary stacks you do not intend to change.
  Saving rewrites the whole file (and can change its stack format
  version and the paths stored in it), even if you changed nothing.
- A change that a patch cannot express (adding or deleting objects, for
  example) is made with the IDE built from this repository, run from
  your clone, so that the stack is saved by the engine this project
  ships. Keep it in its own commit, and say in the commit message which
  objects, properties or scripts changed and why.
- Make every change you can outside the IDE (with a patch); saving a
  stack from the IDE also keeps whatever the IDE and your session left
  in it. Many stacks already hold data that does not belong there: font
  lists, the script that was open in the editor, and other data bound to
  a session. Before an IDE change to such a stack, clean that data out in
  a commit of its own, so that the commit with your change, and the diff
  of the stack's dump, show only your change.
- Commit `stack-scripts/` with every binary stack change. It keeps each
  object script of the binary stacks as a text file, so the diff shows
  what changed; `tools/oxt/ide-stack-patch.sh` updates it, and after any
  other change run `tools/oxt/stack-scripts.sh <development engine>`. The
  Linux build checks that it matches the stacks. Do not edit these files:
  they are made from the stacks.
- Give a control of an IDE window a text colour of its own only together
  with a background of its own, and likewise a stack, card or group whose
  controls take its colour. With neither it is drawn in the theme's
  colours, light and dark; black words on the theme's background cannot
  be read on a dark window, and a white box of a control's own hides the
  theme's white words there. The same tool reads every IDE stack for a
  text colour like that (`tools/ci/stack_inks.py`), and the Linux build
  fails on one.
- Do not remove other people's credits or dated comments from stacks.
- The "OpenXTalk Lite" text that is still inside binary stacks will be
  changed in reviewable steps like these; please coordinate in an issue
  before changing many stacks at once.

### Check your change

- Run the IDE from your clone and try the part you changed.
- Run the IDE compile check (see
  [BUILDING.md](BUILDING.md#ide-compile-check)). It compiles every
  script, including the object scripts inside binary stacks, and fails
  on errors that are not in `tools/ci/ide-compile-baseline.txt`. If your
  change fixes a known error, remove its line from the baseline in the
  same pull request.
- If you changed anything that runs at start-up, packaging or the
  installer, also try the packaged or installed program.

### The OXT Lite functions plugin

`ide/Extensions/community.openxtalk.plugin.oxtlite` carries its
author's notice, which must stay with the plugin unaltered. Do not edit its
header; see
[THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md#tom-perrys-notice-for-communityopenxtalkpluginoxtlite).

## Importing from other projects

- **OpenXTalk Lite or other installed IDEs.**
  [`tools/oxt/layout.py`](tools/oxt/README.md) classifies the files of an
  installed OpenXTalk Lite (or LiveCode) folder, imports its IDE files
  into `ide/` and `ide-support/`, and verifies the result. Use it for any
  future import, in a branch of its own: one commit per upstream version,
  with the original author and date, a message that names the sources
  and credits the people involved, and a merge commit (see
  [above](#how-pull-requests-are-merged)). Record what was left out and
  why.
- **Code from another fork or project** (HyperXTalk, OpenXTalk DPE,
  OXTL7, a forum post, and so on), copied or re-implemented from it: the
  commit names the source and its commit (or post), and carries a
  `Co-authored-by:` line for each author whose code it takes, as the
  HyperXTalk commits do. Add a row for it to the table of its source in
  [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) (or a new section for
  a new source), and say in the code, where it helps, where it came from.
  A reporter whose report led to a fix is named in the changelog line.
  Its engine has the names that ours had before: run
  `python3 tools/rename_engine_names.py` over the tree after copying code
  in, or merge with its `--merge`
  ([the engine's names](docs/development/engine-names.md)).
- **A file from LiveCode Community, changed for the first time** needs
  its "Modified from LiveCode Community" notice (GPLv3 section 5(a); see
  [NOTICE-OF-MODIFICATIONS.md](NOTICE-OF-MODIFICATIONS.md)):
  `python3 tools/ci/modification_notices.py write` adds it, naming
  everyone whose commits changed the file, and CI checks fails without
  it. A notice already there is not rewritten; add a name to it by hand
  when you bring in someone else's change to the file.
- **Binaries this repository does not build** are not committed. The
  runtimes for other platforms are listed in
  [`tools/oxt/external-assets.json`](tools/oxt/external-assets.json) with
  a URL, size and SHA-256 (see
  [BUILDING.md](BUILDING.md#external-assets)), and the extensions of the
  xTalk Suite are pinned to commits of the repositories they are taken
  from (their own, or the suite's, `SethMorrowSoftware/xtalk-suite`) in
  [`tools/oxt/xtalk-extensions.json`](tools/oxt/xtalk-extensions.json)
  (see [BUILDING.md](BUILDING.md#xtalk-suite-extensions)). The packager
  adds both.
- Every import must come with its licence: update
  [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md), and leave out files
  whose terms do not allow redistribution (as `layout.py` does with the
  files it classes "excluded").

## What not to commit

Build output and downloaded files: `build-win-x86_64/`,
`win-x86_64-bin/`, `build-linux-<arch>/`, `linux-<arch>-bin/`,
`build-mac/`, `_build/`, `prebuilt/fetched/`, `prebuilt/unpacked/`,
`prebuilt/fetched-assets/`, `prebuilt/packaged/` and `dist/`. Most are
already ignored by Git.
Never commit hand-edited files from `build-win-x86_64`; change the
`*.gyp` or `*.gypi` files and run `config.py` again.

Generated documentation, which Git ignores: LiveCode's Dictionary, the
guides and the text dictionary in
`ide/Documentation/html_viewer/resources/data`, written by
`tools/ci/build_docs.sh` and by the IDE when you run it from your
clone. Change their sources instead: the `.lcdoc` files in
`docs/`, the documentation comments of the code, and the guides in
`docs/guides` and `ide/Documentation/guides` (see BUILDING.md,
[Documentation](BUILDING.md#documentation)).

`debug_syms_inputs.txt` in the repository root is different: configuring
rewrites it, but it is tracked by Git (it came with OpenXTalk Lite's
changes). If it shows up as modified, restore it with
`git checkout -- debug_syms_inputs.txt` rather than committing the
change with unrelated work.

`ide/.buildnumber` holds the placeholder `0`; do not commit a real
build number (packaging writes it).

## Third-party code

`thirdparty/` holds the sources of the third-party libraries. Most of
them are not compiled by the normal build: the engine links the static
libraries of the "Thirdparty" prebuilt archive, which every platform
builds from `thirdparty/` beforehand (CI rebuilds it whenever
`thirdparty/` changes; on your own Windows machine, run
`prebuilt\build-libraries-windows.ps1 -Libraries Thirdparty` again). See
[thirdparty/README.md](thirdparty/README.md) and the "Prebuilt libraries"
section of [BUILDING.md](BUILDING.md#6-prebuilt-libraries).

When you add or update third-party code, content or an external asset,
update [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) and keep the
licence file in the tree (or in the asset).

## Testing

Say in your pull request how you tested the change. Depending on what
you changed:

- build Release x64 with `make.cmd` (BUILDING.md, section 5);
- run the IDE from your clone (`win-x86_64-bin\LiveCode-Community.exe`)
  and try the part you changed;
- run `tools\ci\verify-build.ps1` and `tools\ci\smoke-test.ps1` if you
  changed the engine, externals or build;
- run `tools\ci\package-windows.ps1` and `tools\ci\ide-compile-check.ps1`
  if you changed the IDE or packaging;
- run `tools\ci\build-installer.ps1` and `tools\ci\test-installer.ps1` if
  you changed the installer;
- on Linux or macOS, run `python3 tools/ci/run_livecode_check.py`
  (`smoke` and `compile`), and the checks of the
  [Linux package](BUILDING.md#linux-package) or the
  [macOS app](BUILDING.md#macos-app), if you changed something that
  works differently there;
- run the engine tests of `tests/` with
  `tools/ci/run_engine_tests.py` (see
  [BUILDING.md](BUILDING.md#engine-tests)) if you changed the engine,
  the toolchain or a test; `--filter` runs only the tests whose name
  matches;
- run the IDE lint check (`python tools/ci/check_ide_stacks.py`, which
  needs no build) if you changed the IDE; the Linux build also checks
  the binary IDE stacks with the engine it built
  (`tools/oxt/ide-stack-patch.sh <development engine> --check` and
  `tools/oxt/stack-scripts.sh <development engine> --check`, which you
  can run yourself with a Linux or macOS development engine).

CI runs all of these on every pull request, and the C++ unit tests
(`cmd /c ..\make.cmd check`; [BUILDING.md](BUILDING.md) says what they
need) on Windows, macOS and Linux.

## Release notes

Releases use GitHub's generated release notes, which list the merged
pull requests, after a description written by the release workflow
(`tools/ci/release_notes.py`: what the release is, which file to
download on each platform, what each platform needs, and how to check
the downloads). Give your pull request a title that makes sense in that
list, and describe any change users will notice in its description. The
fragments in `docs/notes/` are upstream LiveCode release notes; do not
add new ones there. [CHANGELOG.md](CHANGELOG.md) lists every change
since OpenXTalk Lite's last commit, under the release that included it; the
maintainer adds a release's section in the pull request that sets its
version (see [BUILDING.md](BUILDING.md#10-making-a-release)), so you do
not need to edit it. To give your change its own line, add a file to
[changelog](changelog/README.md) instead of editing CHANGELOG.md:
pull requests then never conflict with each other there. [HISTORY.md](HISTORY.md) records the history up to
OXT-Beyond 0.0.1.

## Reporting bugs

Use the [issue forms](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/issues/new/choose)
for bugs, build problems and feature requests. Report security problems
privately as described in [SECURITY.md](SECURITY.md). For general
questions about xTalk programming, the
[OpenXTalk forums](https://openxtalk.org/forum/) are a good place to
ask.
