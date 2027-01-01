# Taking over the engine's modernization

This page is for whoever goes on with this work, whether they were part of it or not.
It says what the goal is, what is done, what is open and in which order it is merged, and
what comes next. Everything here is in OXT-Beyond Experimental only.

**Each pull request of this work brings this page up to date.** Last done: 1 January
2027.

Read these beside it:

* [Guide to the untangled engine](engine-guide.md): how the engine is put together now.
  What was split where, and how to change a part.
* [The engine's names](engine-names.md): from `MC` to `OXT`, the tool that renames, and what
  keeps its old name. The renaming is work of its own beside the stages below;
  ["Where the renaming stands"](engine-names.md#where-the-renaming-stands) is its handoff page.
* [The engine plan](engine-modernization-plan.md): the record of what was done since
  September 2026 and why. The stages below take the place of its section 2.10.
* [How a line of script becomes a result](script-pipeline.md), and
  [Testing](testing.md): how to run each check.

## The goal

The engine is modernized when the last column is true and a check keeps it true. The
numbers are those of 1 January 2027.

| What | Then | Finished |
| --- | --- | --- |
| Variables that all of the engine shares | None (there were 306) | Done, `engine_map.py` holds it |
| Headers that include each other in circles | None | Done, `engine_map.py` holds it |
| Language and compilers | C++17 everywhere, Visual Studio 2022 | Done |
| Layers: a file needs only what is below it | 414 of the 462 files on Linux, and about nine of ten on every other system; the rest stands above on purpose | Done, `engine_links.py` holds it in the build of every system |
| Compiler warnings in our own code | None (there were 304 on the Mac and up to 697 on Android) | Done, `compiler_warnings.py` stops a new one |
| A tool that searches the code for faults | One runs on every change; 133 findings are left, where there were 235 | One runs on every change, with no open finding |
| What C++ leaves undefined, as far as the tests get to it | None on Linux (there were about 80 places) | Done, `asan.yml` runs them all every night |
| A stack's window, written into the stack itself | None (there were 161 functions, 62 of them empty) | Done: `OXTStackWindow`, with a class for each system |
| Shared files with code for one system in between | 144 files, about 550 places | Only where a written reason says so |
| Calls whose failure is not looked at (`UNCHECKED`) | 1,829 | 0 |
| Memory released by hand | About 2,100 places | Only in classes whose job it is |
| Functions longer than 400 lines | None (there were 18, the longest 878) | Done, `test_function_lengths.py` holds it |
| System calls that Apple, Android and Linux have left behind | The Mac's and Android's are done, and a check holds it; GTK 2 is Linux's default | None where a new call gives the same answer; GTK 3 is the default |
| Lines that the tests run | 87% (there were 73% on 28 December) | Done: 85% was the goal |

To count some of them again:

```sh
python3 tools/ci/tests/engine_map.py report --out /tmp/engine-map.md
grep -ro UNCHECKED engine/src | wc -l
grep -rnE '^\s*delete\b|OXTValueRelease\(' engine/src | wc -l
```

## What is open now, and in which order it goes in

Since 1 January 2027 many parts are worked on at the same time. They change many of the same
lists and pages, so each merge would have given all the others a conflict and another round
of every check. Fifteen parts therefore go in together, in pull request [108](https://github.com/oxt-beyond/beyond-experimental-dev/pull/108): what it
becomes is built and tested once. It is merged with a merge commit, and GitHub then marks the
pull requests that are in it as merged.

| Pull request | What it is | Waits for |
| --- | --- | --- |
| [108](https://github.com/oxt-beyond/beyond-experimental-dev/pull/108) | **Stage 2, and the fourteen pull requests below** | Its checks |
| [90](https://github.com/oxt-beyond/beyond-experimental-dev/pull/90) | The commands and functions of the libraries get OXT names | In 108 |
| [93](https://github.com/oxt-beyond/beyond-experimental-dev/pull/93), [96](https://github.com/oxt-beyond/beyond-experimental-dev/pull/96), [102](https://github.com/oxt-beyond/beyond-experimental-dev/pull/102) | More of the engine's lines are tested: the longest functions, old file formats, wrong and failing statements, visual effects, numbers in files, ports and secure sockets | In 108 |
| [94](https://github.com/oxt-beyond/beyond-experimental-dev/pull/94) | Stage 4: encryption and signing use the calls of OpenSSL 3 | In 108 |
| [97](https://github.com/oxt-beyond/beyond-experimental-dev/pull/97) | What a script gets when Windows has no VBScript: tests and words, no code | In 108 |
| [98](https://github.com/oxt-beyond/beyond-experimental-dev/pull/98), [99](https://github.com/oxt-beyond/beyond-experimental-dev/pull/99), [101](https://github.com/oxt-beyond/beyond-experimental-dev/pull/101), [104](https://github.com/oxt-beyond/beyond-experimental-dev/pull/104) | Faults that the tests found: RTF, HTML and server pages (98); the canvas, the paint tools, images and HyperCard pictures (99); externals, widgets, apps for the Mac and Windows (101); menus, scrollbars and the arrow keys (104) | In 108 |
| [100](https://github.com/oxt-beyond/beyond-experimental-dev/pull/100) | GTK 3: a window that a user made smaller follows at once | In 108 |
| [103](https://github.com/oxt-beyond/beyond-experimental-dev/pull/103) | The fault finder's results outside `engine/`: 99 of the 101 are gone | In 108 |
| [105](https://github.com/oxt-beyond/beyond-experimental-dev/pull/105) | The engine is as fast as Experimental 4: two places that had become slower are not any more | In 108 |
| [106](https://github.com/oxt-beyond/beyond-experimental-dev/pull/106) | A run of everything under the sanitizer for undefined behavior, and what it found | In 108 |
| [107](https://github.com/oxt-beyond/beyond-experimental-dev/pull/107), with what follows it, in a second joint pull request | **All that is left of the stages below.** Stage 3: memory and failures in libfoundation (107), the values and scripts, fields, the files that talk to the system, printing, players, externals and the builders, and stacks, windows and buttons. Stage 4: the Mac's names of today for about 100 constants, and about 60 more old calls. Stage 5: the longest functions. Beside them the fault finder's results in `engine/`, a second set of tests and more faults that the tests found | 108. The parts are put together and tested on top of it while it has its checks, and go in right after it |
| After the next release | GTK 3 as Linux's default. It is decided: one release after the next. The next one's update check has to know both file names first, and does | That release |

The pull requests that went in before these are 79 (the engine's files have OXT names), 82
(the script language is a library), 85 (the layers are the same on every system and checked
on each), 91 (stage 1) and 95 (old calls of the Mac and of Java).

Merge with "Create a merge commit": `.git-blame-ignore-revs` names commits that only
rename, and squashing would lose them.

## The stages

They were agreed on 31 December 2026, all five and in this order. On 1 January 2027 it was
agreed to go straight from one to the next without waiting for a release, and to do at the
same time what does not touch the same files. Five parts run beside the main line: OpenSSL
(stage 4), the Mac's and Java's old calls (stage 4), tests of what is not tested yet, memory
and failures (stage 3, not in the files of stacks, buttons and windows), and the longest
functions (stage 5, the same).
The numbers of pull requests are guesses. The last eight steps took 4.5 hours each on
average, from opened to merged.

### 1. No warnings, and a fault finder (done with pull request 91)

* **The simple kinds:** the compilers count a tab as four spaces, which ended about half of
  the warnings. What nothing uses is gone. A `switch` case that runs on into the next says
  so. What could be a fault was read, one by one, and five were.
* **Numbers of another size or sign** (`-Wsign-compare`, C4267, C4018 and C4305, about 550),
  and calls that the systems and libraries call old. Where a number can fail to fit, that is
  repaired; the rest says that it converts.
* **The lists of accepted warnings are empty** on every system, and a new warning stops a
  build. What to do about one is at the top of `tools/ci/compiler_warnings.py`. (Java has its
  own compiler, which still marks five calls of `new Integer()` and `new Long()` as old.)
* **The fault finder** is Clang's static analyzer. A job of "Build (Linux)" runs it over
  every file of ours. Everything that it found was read, and about 30 faults are repaired.
  The rest is a list that only gets shorter: mostly ways that need a computer without memory
  (stage 3 ends those), or that something else in the engine rules out.
* **The sanitizer for undefined behavior** (`-fsanitize=undefined`) watches an engine while
  it runs. All tests run on such an engine every night, and so do damaged scripts and random
  programs; any report fails the run. The first run found about 80 places. Most of them made
  an integer of a number that has no room in one, where the answer was the processor's.
  `OXTRealToInteger` gives the same answer, and is what to use for a number that comes from
  a script or a file ([Testing](testing.md#undefinedbehaviorsanitizer) says more).

### 2. The stack window, and code that is there twice (done with stage 2's pull request)

* **The window** has a class of its own, `OXTStackWindow` (`stack-window.h`), with a class made
  from it for Windows, macOS, Linux, the web page and phones. The server has the plain one,
  which answers everything and does nothing, and a test can give a stack a window that only
  notes what it is asked for. The stack keeps its functions and asks its window.
* **Code that was there twice:** where the Mac had a function of its own that did the same as
  the other systems', there is one. Where they differ in a few lines, those lines stay apart
  and the rest is there once.
* **Code for one system** that stood in shared files is in that system's files. The guide has
  [a table of them](engine-guide.md), and the plan what was moved. Of the pieces of 20 lines or more there were 74 after the
  first half of this, and 53 are left. Most are in `buttondraw.cpp`, `object.cpp`, the sockets
  and `async.cpp`; those of `sysdefs.h` stay, as it is the place for them.
* **What nothing uses** is gone: 210 functions and the files that had nothing else in them.

### 3. Memory and failures (about 3, one part of the engine at a time)

* The answer is there, and so is the page that says who owns what: [Memory: who owns it, and
  what happens when there is none](memory-and-failures.md). A large block that can't be had
  fails the statement with an error that the script can catch, and a small one comes from
  memory that the engine keeps back. `nomemory.h` has what the engine's code needs for it.
* The core of the engine is done: libfoundation, fields, files and the network, pictures and
  the canvas, and all the rest that is not one system's or a window's. So are stacks, their
  windows and files, and buttons. Some 2,050 calls were noted as `UNCHECKED`, about 80 are
  left, most of them in `revbrowser`. `python3 tools/ci/unchecked_calls.py count` says how
  many, and CI fails if a pull request adds one.
* Printing, clips, sensors, dates, the players, externals, databases (`revdb`), the browser
  (`libbrowser`), the installer's mode and the builders (`deploy*.cpp`) are done. A build that
  fails has one reason, and no memory stays the reason (`OXTDeployThrow` in `deploy_file.cpp`).
* The system's own files (Windows, macOS, Linux, Android, iOS and the web) are done. Besides the
  calls with a note, the compiler was asked for those without one: every function of a header
  that gives back a `bool` got `warn_unused_result`, and what it then named was answered too.
* `new (nothrow) T[n]` has no note where nobody looks at the result. Wherever a script, a file
  or the network sets the size, it needs a look too.

### 4. Old system calls (about 3)

* **OpenSSL's old calls are gone.** `encrypt`, `decrypt` and the signing of an app for
  Windows use the calls of OpenSSL 3. The results of some 50,000 cases are those of the
  release before, bar ciphers that had stopped working at other sizes of key than 128 bits
  and work again. The engine is compiled without the old calls (`OPENSSL_API_COMPAT` and
  `OPENSSL_NO_DEPRECATED` in the kernel `.gyp` files), so a new one is an error on every
  system. Only the code of MariaDB and PostgreSQL still has them.
* **The Mac's old calls and Android's: done.** Where a new call gives the same answer, it
  has the old one's place. `test_mac_files.cpp`, `test_mac_programs.cpp`, `test_mac_appkit.mm`,
  `test_mac_date.cpp` and `test_mac_dialog.mm` ask both on every build, and
  `mac_panels_check.py` answers the panels for files as a user does. What has no such
  replacement stays, with the reason beside it. Any other old call stops a build: the Mac's
  compiler warns of it, and `tools/ci/android_java.py` has the list for Android's Java. On the
  Mac, these stay:
  * the Resource Manager (`getResource` and the other words for single resources);
  * Carbon's lists of folders on disks that are neither APFS nor HFS+ (FAT, network);
  * `exchangedata`, which swaps what is in two files on HFS+, where each stays the file it is;
  * the Folder Manager, for the folder codes that `dskmacfiles.cpp` doesn't know;
  * the Process Manager's names of programs (`send ... to program`), which nothing else
    gives, and its call that brings the engine to the front: with all of its windows, and
    also before it has any, or after it was a background program. Each of the newer ones
    lacks one of these;
  * `AuthorizationExecuteWithPrivileges` (`open elevated process`);
  * `dragImage`, as the newer call doesn't wait for the end of a drag;
  * `NSDisableScreenUpdates`, which keeps all windows still while the run loop runs;
  * the save panel's older call, the only one that shows a name without its suffix where the
    Finder does;
  * four colors that scripts read as the effective colors of an object, as the newer ones
    look different;
  * CUPS's functions for the file that macOS keeps of a printer: the newer ones ask the
    printer, which may be off;
  * WebView, in the browser widget and revBrowser. WKWebView, which Apple has in its place,
    answers a script later and not at once, so changing to it is a project of its own.
* GTK 3 becomes Linux's default right after the release whose update check knows the names
  of both downloads. The change is one constant (section 2.4 of the plan). The GTK 2
  download stays.
* A date comes from outside: Android 17 for every app by August 2027 (the constant
  `kDeployAndroidDefaultTargetSDK`). Windows 11 turning VBScript off in 2027 needs nothing
  more in the engine: a script is told "alternate language not found". More of these dates
  are in section 2.9 of the [plan](engine-modernization-plan.md).

### 5. The longest functions (done)

There were 18 functions of more than 400 lines. One, for the disk images of a Mac, was never
compiled and is gone. The others were taken apart after tests covered them, with a function for
each thing that they did, and what the engine does stayed the same.
`tools/ci/tests/test_function_lengths.py` stops a new one, and lists those over any length:
`python3 tools/ci/tests/test_function_lengths.py 300`.

### Beside the stages: tests for 85% of the lines

Done: the script tests and the IDE's tests run 87% of the engine's lines, counted as
["What the tests run"](../../BUILDING.md#what-the-tests-run) says, and 90% with the C++ tests.
They are in new files of `tests/lcs` and `engine/test` only.

What a script does with `click`, `drag` and `type` does not come from the system. A test that
needs the system's own keys and mouse, a window manager, a panel or another screen uses
`tests/lcs/core/interface/_keys-and-mouse`, and `_other-program` beside it is a second program
for the clipboard and for drags. Both need Linux, an X server and Python. What comes from
another program takes its time: such a test waits for what it expects (`WhatHappens`), never
for a set time. `engine/test/test_phone_commands.cpp` runs the phones' commands on a computer,
with a stand-in for each function of a phone. Who changes one of those changes its stand-in.

### Beside the stages: old faults that the tests found

The tests for more of the engine showed faults that are older than this work. Those of RTF, of
HTML lists, of server pages and of the script editor's colours are repaired, each with a test
that fails on the released engine. The metadata of a line is in a field's `rtfText` too, in a
group of its own (`{\*\oxtlinemetadata ...}`) that other programs and older engines pass over.
After that, random RTF, HTML and server requests went through the released engine, the new one
and one built with AddressSanitizer, and random fields through their own `htmlText` and
`rtfText`, and the texts were drawn too. What that showed is repaired, with a test for each
fault. Then each request for memory that RTF, HTML and a server page make failed in turn. A
script now gets error 1 wherever something would be missing, and the field it was for stays as
it is.

### Beside the stages: repairs of the canvas, pictures and paint tools

The tests for 85% of the lines showed faults that are older than OXT-Beyond. Those of the
canvas, the paint tools, images and HyperCard pictures are repaired, each with a test. Two
things stay as they are, and the dictionary says so: subpaths count from 0, and a gradient's
ramp whose stops are out of order is let through. Stacks and widgets may rely on both.

### Beside the stages: older faults that the tests found

The new tests met about 60 faults that the engine has had for years. They are repaired part
by part, each with a test that fails on the engine before it. Crashes and memory faults went
first: externals, widgets inside widgets, error texts that name a canvas value, apps made
for the Mac and Windows, files, sockets and the clipboard. Then came statements that worked
out a place twice, borders in a PDF, and visual effects and sound on phones.
The canvas, painting and HyperCard pictures, then menus, scrollbars
and keys, and then RTF, HTML and server pages each have a pull request of their own. A repair
that would change what scripts rely on is not made; it goes on the list that the next section
speaks of.

A statement that reads a part of a text and then writes to it, as `add` does, begins with an
`OXTSamePlace` (`chunk.h`): the functions in the place run once then, and `any` chooses once.
A new statement of that kind needs one too.

### Beside the stages: old faults with the keys, menus and scrollbars

The arrow keys, by chars and by words, now follow the text as it is seen, through Hebrew and
Arabic, cells and lines (`fmovefocus_visual` and `MoveAsSeen` in `paragraf.cpp`). Where two
places in the text are seen at one point, a key keeps the one that it went to (`keepfocus`).
Two things were looked at and stay: a stack can't be deleted while one of its groups is edited
and says so with an error, and a scrollbar's thumb that is let go outside of it says `mouseUp`.
To the keys by words, the word that the insertion point is in, or at, is the next one and the
one before (`IsInWord`). A key out of a selection goes to the end that is seen on its side
(`GoesToEndOfSelection`). The press of a scrollbar ends with the button whatever a handler did
(`ispressed` in `scrolbar.cpp`), and a key opens a menu wherever the mouse is (`openmenu`).

Places down a paragraph have 32 bits, and so have the keys' (`OXTParagraphCursorRect` in
`paragraf.h`), so a paragraph can be higher than 32,767 pixels. What is drawn is cropped first
(`OXTParagraphFillRect`), as a canvas takes rectangles of 16 bits. Places along a line still
have 16: a line that is not wrapped and wider than 65,535 pixels counts from 0 again there.

### Beside the stages: faster fields

A field lays out again only what an edit has changed. What it knows of its whole text is kept
up by hand: how high it is (`textheight`), how wide (`gettextwidth()`, which looks for the
widest line again when that one has changed or gone), how far letters and the labels of lists
go beyond their lines (`gettextoverhang()`), and how far down the insertion point and the
first selected line are (`findfocusedy()`). Call `uncountparagraph()` before a paragraph, or
its lines, are taken out of an open field.

The rule for all of it: after an edit, a field measures and looks as a fresh copy of it does.
The test `core/field/layout-after-edits` holds it to that with edits by chance, and is the
first one to run after a change there. A layout that gets faster also has to put each line's
end where it was: `core/field/words-too-wide` looks at that.

## What stays as it is, on purpose

* **Old behavior that stacks rely on.** Six old faults change what scripts get when they
  are repaired. They are listed in section 11 of the [plan](engine-modernization-plan.md),
  each has a test, and each needs its own yes.
* **The drawing library.** A new Skia was tried. It changed the pixels of 177 of 191 test
  cards, drew gradients more slowly and gave stacks nothing new.
* **C++20.** GCC 9, the compiler of the oldest Linux that the engine supports, has only a
  part of it.
* **gyp.** It works on Python 3 and on every system. Another build system would touch every
  build and improve nothing in the engine.
* **The old names of number types**, `uint2` and `Boolean` among them, used about 9,600
  times. New names would change nothing and make old changes harder to compare.
* **One library for each layer above the script language.** A test of the objects would
  carry two fifths of the engine or more, so it would hardly stand alone.

## Older faults that are known, and not repaired yet

The tests of what was not tested before found about 60. These are left:

* A text with a fraction that was put together (`put "2" & ".7" into tN`) counts as the
  rounded number once it was used as a place: after `get char 1 to tN of tText`, `tN + 1` is
  4, and not 3.7 (`OXTExecTypeConvertStringToNumber` in `exec.cpp` keeps the integer). When
  it was compared or added to before, 2.7 is kept, and then that place is char 2 and no longer
  char 3. Every repair changes one of these answers, and scripts may rely on it.

## How a step is done

1. The part gets its tests first, and they pass on the engine as it is.
2. One system or one part at a time, so that a step can be undone without the others.
3. The change is compared with the engine before it. What still differs for a script is
   listed in the pull request and in its changelog fragment (`changelog/<number>.md`).
4. A new warning, and a new tie between files that did not need each other, is refused.
5. The baselines and `LEGACY-TODO.md` are written anew in a last commit of their own.
6. All checks are green before it is merged. No test is skipped or made weaker for that.

A round of all checks takes 2 to 2.5 hours, and a push cancels the round that is running.
Do as much as possible on one's own computer before.

## What was learned, and costs a day to find out again

* **Build in a container** of Ubuntu 20.04 for Linux ([Building on Linux](../../BUILDING.md)).
  The check with AddressSanitizer runs on Ubuntu 24.04, whose newer Pango has a thread of
  its own that takes signals.
* **Without a Windows machine or a Mac**, most mistakes in their code are found by Clang or
  MinGW with stand-ins for the systems' headers. The rest shows in the first round.
* **The C++ tests run in random order** in one check. A test must not count on what an
  earlier one left behind. The seed is in the log.
* **Android's layers can be measured without Google's compiler.** `engine_links.py` reads the
  objects of any compiler: Clang makes them on a Linux machine, with stand-ins for Android's
  headers. A name that is used and defined nowhere shows there too, as a link would say it.
* **Two lists hold what about 5,000 wrong statements say**, each with the place and the
  names of its errors: `_mistakes-in-scripts.txt` and `_failing-statements.txt` in
  `tests/lcs/core/execution`. Whoever changes an error on purpose changes its line there. The
  test's output has the line as it has to be.
* **The log of a job on the Mac leaves the warnings out.** They are in a file that the job
  uploads.
* **`build-windows.yml`, `build-macos.yml` and `web-ide.yml` can be started by hand** for a
  branch, for one system's build and checks.
* **The phone emulator is about 15 times slower** than a computer in tests that make many
  stacks, and stops a test after 60 seconds. A test with hundreds of cases asks
  `TestTakesCase`.
* **Android's Java layer is compared with the released one.** A class without a name in the
  middle of a file moves the numbers of the others and fails that check.
* **How deep handlers can call each other** depends on how much of the call stack one call
  takes. 64-bit Windows is the first to miss the limit that
  `tests/lcs/core/execution/recursion-depth` holds.
* **What a window manager does comes in steps**, in an order that depends on how busy the
  computer is. Eight programs that only count, run beside `window_check.py`, show in a
  minute which check takes one order for granted.
