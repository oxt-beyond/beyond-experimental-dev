# Taking over the engine's modernization

This page is for whoever goes on with this work, whether they were part of it or not.
It says what the goal is, what is done, what is open and in which order it is merged, and
what comes next. Everything here is in OXT-Beyond Experimental only.

**Each pull request of this work brings this page up to date.** Last done: 31 December
2026.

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
numbers are those of 31 December 2026.

| What | Then | Finished |
| --- | --- | --- |
| Variables that all of the engine shares | None (there were 306) | Done, `engine_map.py` holds it |
| Headers that include each other in circles | None | Done, `engine_map.py` holds it |
| Language and compilers | C++17 everywhere, Visual Studio 2022 | Done |
| Layers: a file needs only what is below it | 406 of the 452 files on Linux, and Android is not checked | Checked on every system (`engine_links.py`); the rest stands above on purpose |
| Compiler warnings in our own code | 304 (Mac) to 697 (Android) | 0, and a new one stops a change (`compiler_warnings.py`) |
| A tool that searches the code for faults | None runs | One runs on every change, with no open finding |
| A stack's window, written into the stack itself | 161 functions, 62 of them empty | One window class with a version for each system |
| Shared files with code for one system in between | 144 files, about 550 places | Only where a written reason says so |
| Calls whose failure is not looked at (`UNCHECKED`) | 1,852 | 0 |
| Memory released by hand | About 2,100 places | Only in classes whose job it is |
| Functions longer than 400 lines | 17, the longest 876 | 0 |
| System calls that Apple, Android and Linux have left behind | The Mac's and Android's are done, and a check holds it; GTK 2 is Linux's default | None where a new call gives the same answer; GTK 3 is the default |
| Lines that the tests run | 73% (28 December) | 85% |

To count some of them again:

```sh
python3 tools/ci/tests/engine_map.py report --out /tmp/engine-map.md
grep -ro UNCHECKED engine/src | wc -l
grep -rnE '^\s*delete\b|OXTValueRelease\(' engine/src | wc -l
```

## What is open now, and in which order it goes in

| Order | Pull request | What it is | Waits for |
| --- | --- | --- | --- |
| 1 | [79](https://github.com/oxt-beyond/beyond-experimental-dev/pull/79) | The engine's files, the Mac's classes and the engine's `rev` words get OXT names | Its checks |
| 2 | [82](https://github.com/oxt-beyond/beyond-experimental-dev/pull/82) | The script language is a library with a test program of its own. This page | 79, which is merged into it already |
| 3 | [85](https://github.com/oxt-beyond/beyond-experimental-dev/pull/85) | The layers are the same on every system, Android too, and are checked on each | 79 and 82 |
| 4 | Not open yet: branch `claude/project-thread-hkkb1r` | Stage 1, first part: compiler warnings, and the faults that they showed | 82 |

Merge with "Create a merge commit": `.git-blame-ignore-revs` names commits that only
rename, and squashing would lose them.

## The stages

They were agreed on 31 December 2026, all five and in this order. A test build that people
try with their own stacks comes after stages 1, 2 and 3, before the next one starts.
The numbers of pull requests are guesses. The last eight steps took 4.5 hours each on
average, from opened to merged.

### 1. No warnings, and a fault finder (about 5 pull requests; begun)

* **First part, being written.** The compilers count a tab as four spaces, which ends about
  half of the warnings. What nothing uses goes. A `switch` case that runs on into the next
  says so. What can be a fault is read, one by one.
* **Second part:** numbers of another size or sign (`-Wsign-compare`, C4267, C4018 and
  C4305, about 550). Each needs a look: a size that does not fit is a fault, the rest is
  a cast.
* **Then the list goes to 0** on every system, the list of accepted warnings is removed,
  and a warning is an error.
* **The fault finder** is Clang's static analyzer (`clang++ --analyze`). A trial on 40 of
  884 files took 23 seconds. It gave 12 reports that need reading, in `clipboard.cpp`,
  `exec-interface-object.cpp`, `graphic.cpp` and `rtf.cpp` among them, and 33 of values
  that nobody reads. It should run as the warnings do: a list of what is accepted, which
  only gets shorter.

### 2. The stack window, and code that is there twice (about 10)

* **The window** leaves `OXTStack` for a class of its own, with a version for each system
  and one without any window for the server and for tests. Six pull requests: tests first
  (the web page has none, and Android only checks sizes), the class with Linux and the
  server, Windows, macOS, the web page and phones, and the places outside that ask for the
  window's handle. The stack keeps its functions and passes the question on, so the 92
  places in 25 files need not change at once. **It is paused until the test build after
  stage 1 has been tried.**
* **Code that is there twice:** 18 files have a function once for macOS and once for the
  other systems, though both do the same but for a few lines. They get one.
* **Code for one system in shared files** goes to that system's files.

### 3. Memory and failures (about 8, one part of the engine at a time)

* Each piece of memory gets one owner that gives it back by itself. Who owns what is
  written down before a part is changed.
* The 1,852 `UNCHECKED` calls are sorted first. Most only fail when the computer has no
  memory left, and need one answer for all of them. The others can fail for a reason that
  a stack can cause, and get handled.

### 4. Old system calls (about 3)

* **The Mac's old calls and Android's: done.** Where a new call gives the same answer, it
  has the old one's place. The Mac's are in `dskmacfiles.cpp` and `dskmacprograms.mm`, and
  `test_mac_files.cpp` and `test_mac_programs.cpp` ask both on every build. What has no
  such replacement stays, with the reason beside it: `dskmac.cpp` and `dskmacprocess.cpp`
  get a compiler warning for any other old call, and `tools/ci/android_java.py` has the
  list for Android's Java. On the Mac, these stay:
  * the Resource Manager (`getResource` and the other words for single resources);
  * Carbon's lists of folders on disks that are neither APFS nor HFS+ (FAT, network);
  * the Folder Manager, for the folder codes that `dskmacfiles.cpp` doesn't know;
  * the Process Manager's names of programs (`send ... to program`), which nothing else
    gives, and its call that brings the engine to the front after it was a background
    program;
  * `AuthorizationExecuteWithPrivileges` (`open elevated process`).
* GTK 3 becomes Linux's default. Experimental 3 and 4 offered both. The GTK 2 download
  stays.
* Two dates come from outside: Android 17 for every app by August 2027 (the constant
  `kDeployAndroidDefaultTargetSDK`), and Windows 11 turning VBScript off in 2027. More of
  them are in section 2.9 of the [plan](engine-modernization-plan.md).

### 5. The longest functions (about 4)

The 17 functions of more than 400 lines are taken apart after tests cover them:
`exec-property.cpp`, `property.cpp`, `buttondraw.cpp`, `stack2.cpp`, `chunk.cpp`,
`deploy_dmg.cpp`, `scriptpt.cpp` and `osxprinter-drawing.cpp` have the longest. This gains
the least, so it is the stage to drop if something more useful comes up.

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
