# Engine stabilization and modernization plan

Status: **in progress**, in OXT-Beyond Experimental first  
Written: 27 September 2026. Brought up to date: 25 December 2026  
Scope: the engine (`engine/`) and the libraries right under it, on every
platform OXT-Beyond is built for  
First rule: **old stacks keep working, and scripts keep getting the results
they got before** (see
[Keeping old stacks working](../../CONTRIBUTING.md#keeping-old-stacks-working))

This plan was written when OXT-Beyond was built for Windows only, and it
planned for Windows first. OXT-Beyond is now built, tested and released for
Windows, macOS and Linux, with the web and Android engines beside them, so the
plan now covers all of them. What a step does to one platform it says, and it
names the platform that needs the step most.

A step goes ahead only once it has been agreed, one at a time. This document
describes the steps; it does not start them.

## 1. Where it stands

| Step | What it gives | State |
| --- | --- | --- |
| Map of the engine | Which file belongs to what, who compiles it, what it includes, who uses each global variable; a check that this gets no worse | Done (#157) |
| Test suites on every build | About 3,430 script and language tests on Windows, macOS and Linux, 32-bit too; old stacks and drawing compared with the newest release | Done |
| C++ tests on every platform | The engine's and libFoundation's own tests, about 180, after every desktop build | Done (#158) |
| iODBC 3.52.16 | A current version of the library that ODBC databases go through on macOS and Linux (it was 3.52.5); on every platform, numbers, dates and long text come whole | Done (#159, #162) |
| Clocks and timers | `send ... in`, `wait`, `move` and idle go by a clock that a test can replace | Done (#160) |
| Files and folders | 180 tests of what scripts get, on every platform, and 19 old faults that they showed fixed; Windows' and Linux' code in files of its own; macOS' own calls in place of Carbon's, but where only Carbon gives the old answer: section 2.1 | Done (#169, #171) |
| Code that no engine runs | About 14,000 lines and 14 global variables fewer: section 2.2 | Done (oxt-beyond/beyond-experimental-dev#6) |
| **The Windows compiler** | **The next step: section 2.3** | Not started |

Phases 0 and 1 of the work programme (section 6) are nearly done, Phase 2 has
its first two pieces and Phase 3 its first, and nothing of Phases 4 to 6 has
begun.

## 2. What comes next, in order

### 2.1 Files and folders, on every platform

Done (#169, #171). The engine already had the seam this needed:
`MCSystemInterface` (`engine/src/system.h`) is where it asks the operating system
for files, folders, processes and settings, and each platform has its own class
for it. What it had not was tests of the hard cases, and code behind it that is
easy to change.

| Platform | Where | What was done |
| --- | --- | --- |
| Windows | `dskw32path.cpp`, `dskw32files.cpp` | Path conversion, and the file and folder calls, moved out of `dskw32.cpp`: the same calls, in the same order. The path conversion uses no disk, and has C++ tests of its own. |
| macOS | `dskmacfiles.cpp`, called from `dskmac.cpp` | Lists, free disk space, volumes, special folders, file types, resource forks, aliases and the backup of a save asked Carbon's File Manager and Alias Manager, which Apple [deprecated in OS X 10.8](https://developer.apple.com/library/mac/releasenotes/General/CarbonCoreDeprecations/) (2012). They ask macOS' own calls now. |
| Linux | `dsklnxfiles.cpp` | The same split as Windows', and no path put together in a buffer that a long name does not fit. |
| Android | `mblandroidfs.cpp` | Its lists had the same two faults as Linux', and the `defaultFolder` lost its accents. |
| Web | `em-system.cpp` | Nothing. The tests pass there as they are. |

**The tests** (`tests/lcs/core/files`, `tests/lcb/stdlib/file.lcb`) came first, and
write down what scripts get: relative, home, drive, long, network and device paths;
accents, emoji and both ways of writing an accented letter; links and aliases;
read-only, locked, missing and refused; every item of `the detailed files`; each
`specialFolderPath`; what a save does to the file it replaces; and the resource
forks of macOS. They gave the same on the newest release and on the engine as it
was, and each answer that a fix changed is changed in its test.

**Carbon is still asked** where nothing else gives the old answer:

* a list on a disk that is neither APFS nor HFS+ (a FAT stick, a network disk);
* a folder code that is not in the table, a folder that is not there yet, and the
  special folders of a sandboxed app;
* resources (`getResource` and the others), whose format no other call reads.

`engine/test/test_mac_files.cpp` asks the old calls and the new ones about the same
files, on APFS, HFS+ and FAT, and compares the answers, so that a macOS which
makes them differ is seen in the build. When Carbon's file calls leave macOS, these
three are what still needs something in their place.

**Left as they were**, because scripts may count on them: on macOS and Linux
`delete file` and `rename` of a link act on what it points to; on Linux a saved
stack is a file that can be run; on macOS a volume is in the files of `/Volumes`,
not in its folders. A `file:` or `binfile:` URL of a file over 4 GB still gives
only its start (0.7 GB of one of 5 GB), since a value has no room for all of it;
`the result`, which was empty, is "error reading file" now. `open file` reads all
of it.

### 2.2 Code that no engine runs

About 14,000 lines that were in the tree and in no engine are gone, and nothing a
script sees changed:

* 41 files of `engine/src` that no platform compiled and nothing included, an
  unfinished text layout (`text-*.cpp`) most of them;
* the QuickTime player, recorder and visual effects, which only a 32-bit Mac
  engine had. What scripts get without QuickTime has tests now
  (`quicktime.livecodescript`);
* a system class for the Windows server, in `srvwindows.cpp`, that was left out of
  the build: the server uses the desktop's;
* 14 variables of `globals.h` that were set at most, and never read. The map named
  17: two of the others are used in `globals.cpp` alone and are its own now, and
  one, `MCactionsrequired`, is used by functions in `globals.h` itself.

54 more variables are used by one file each, and can move into it: that is where
Phase 4 begins.

### 2.3 The Windows compiler

The Windows engine is built with the compiler of Visual Studio 2017 (v141).
Microsoft stops supporting it on
[13 April 2027](https://learn.microsoft.com/en-us/lifecycle/faq/visual-c-faq), also
where a newer Visual Studio installs it. It will go on working, but a mistake in it
or in its libraries will no longer be fixed. The move is to v143, Visual Studio
2022's, which CEF's part of the build uses already:

* a pull request of its own that changes the compiler and nothing else;
* the engine tests, old stacks, drawing and a set of old externals compared before
  and after, 64-bit and 32-bit;
* the engine's C++ standard stays as it is until that is in (Phase 7).

### 2.4 Linux and GTK 3

The Linux engine is a GTK 2 program. RHEL, SUSE, openSUSE 16 and Arch no longer
have GTK 2, and Debian plans to leave it out of Debian 14, expected in 2027
([The Register, February
2026](https://www.theregister.com/2026/02/26/debian_14_will_drop_gtk2/)); Ubuntu
and Raspberry Pi OS take their packages from Debian. GTK is in the clipboard,
drag and drop, dialogs, the theme, windows and events, so it is a programme of
its own:

* a second Linux build with GTK 3 beside the GTK 2 one, which stays the default;
* the drawing diff, the HiDPI, window manager and desktop appearance checks run
  on both;
* GTK 3 becomes the default only after a release in which both gave the same
  results, and GTK 2 stays for the systems that have it.

### 2.5 The next seams

Processes and shell commands, then sockets, each as clocks and files were done:
tests first, then the code moves, then what a test can replace. Randomness, the
locale and the environment are small and can go with either.

### 2.6 Dates outside the project

| What | When | What it means here |
| --- | --- | --- |
| Microsoft's support of the Visual Studio 2017 compiler ends | 13 April 2027 | Section 2.3 |
| GTK 2 leaves Debian | Debian 14, expected in the middle of 2027 | Section 2.4 |
| GitHub's last Intel Mac runner, `macos-15-intel` | Autumn 2027 ([GitHub](https://github.blog/changelog/2025-09-19-github-actions-macos-13-runner-image-is-closing-down/)) | The Intel half of the Mac app would be built and tested on Apple Silicon only, through Rosetta, or on a Mac of our own |
| Carbon's file calls leave macOS | No date | Lists on FAT and network disks, a few special folders, and resources: section 2.1 |

## 3. Purpose

The engine cannot safely be improved by selecting large files and rewriting them.
Its observable behavior is the product, including undocumented edge cases on which
old stacks may rely. The first goal is therefore to make change *measurable and
reversible*. Architectural cleanup follows only where characterization tests and
repeatable builds are a safety net for it.

This plan is an incremental route from a tightly coupled engine to testable
components. It is not a new language, a wholesale rewrite, or a change of
everything on every platform at once.

## 4. The engine today

As of 25 December 2026. The numbers come from the map
(`python3 tools/ci/tests/engine_map.py report`) and the commands of the appendix;
they are signals, not quality judgements.

* `engine/src` has about 508,000 lines of C++, headers and Objective-C++ (504,000
  in September): 467 `.cpp`, 26 `.mm` and 258 `.h` files, nearly all in one
  folder.
* `globals.h` declares 312 variables. `MCscreen` is used by 148 files,
  `MCdefaultstackptr` by 81, `MCdispatcher` by 67. `test_engine_map.py` refuses a
  new one.
* 27 files that every platform shares include a header of one platform, and four
  headers include themselves through others. New ones are refused too.
* `exec.h` is 4,560 lines. Execution is spread across `exec.cpp`, `exec-*.cpp`,
  commands, functions, expressions, dispatch and object code. File names do not
  make a reliable boundary.
* The largest files are `module-canvas.cpp` (7,196 lines), `object.cpp` (6,589)
  and `dskmac.cpp` (5,965).
* About 2,000 `UNCHECKED` comments mark calls whose failure is not looked at. They
  do not say which cannot fail and which are ignored.
* One build graph makes four products (IDE, standalone, server, installer) for
  twelve platform and processor pairs. The map shows which products compile a
  file, so a change can be tried in all of them.

Of the four root problems this plan found in September, one is largely solved:
there is a baseline of behavior. Three remain: dependencies that point every way,
state that is global, and a build that does not hold a boundary (the map now keeps
the first two from growing).

## 5. What must not change

| Contract | What holds it today | What is missing |
| --- | --- | --- |
| **Language:** parsing, chunks, coercion, numbers, dates, Unicode, error text and order, the message path, `the result` | About 3,430 tests on every build; the 2012 engine tests (`exec` suite) on Linux; on Linux the first also run on the newest release, and are compared | The `exec` suite on Windows, for which it was written |
| **Stacks:** file versions, round trips, IDs, custom properties, scripts, damaged files | `stack_compat.py` reads old stacks with the newest release and the build; `stack-formats` and `damaged-stacks` tests; fuzzing every night | Saving, compared as reading is |
| **Drawing and text measurement** | The drawing diff against the newest release on Linux, the web and Android | Windows, macOS, printed PDFs |
| **Externals and extensions:** the external interface, xTalk Builder bindings, exported names, structure layout, who frees what | The extensions' own tests; every bundled library is loaded and called; the xTalk Suite's checks | A record of what the engine exports, compared between builds; an old external, built years ago, kept as a test |
| **Products:** IDE, standalone, server and installer start, stop, and find their files | Smoke, standalone, server and installer checks on each platform | |
| **Windows:** 10 and later, 64-bit for the IDE and 32-bit standalones too; paths, registry, processes, DPI, input, clipboard | Engine tests on both, window, dark mode and browser checks; the file tests, with long, network and device paths | Printing |
| **macOS:** 11 and later, Apple Silicon and Intel | Engine tests, window, drawing and menu checks on both; the file tests, with aliases and resource forks, and Carbon's answers compared with the new ones | Printing |
| **Linux:** glibc 2.31 and later, x86-64 and arm64, 32-bit standalones too | Engine tests on all three, desktop and browser checks | GTK 3 (section 2.4) |
| **Web and Android** | The script tests in Chromium and on an Android emulator; a runtime check in Chromium, Firefox and WebKit | |
| **Data and networks:** encodings, line endings, time zones, databases, TLS | Tests against MySQL, MariaDB and PostgreSQL servers, SQLite and ODBC; TLS checks | |

The policy is "preserve unless explicitly deprecated". New behavior comes under
new syntax or an option. A fix that has to change a result lists it in the pull
request and the release notes. Tests assert what a script sees, not how the engine
does it.

## 6. Work programme

### Phase 0: inventory and guardrails

Know what ships, and stop the debt from growing.

* **Done:** the map (`engine_map.py`) and its check on every pull request; what
  every file of a package is and where it came from, for each platform
  (`release_inventory.py`); the oldest system each part must run on
  (`platform-matrix.json`); one change to a pull request (CONTRIBUTING.md).
* **Left:** a record of what the engine and its libraries export, compared between
  builds.
* **Dropped:** an owner for each part of the engine. The project is too small for
  that to mean anything. Decision records in a folder of their own: decisions go
  in the pull request and, when they last, in this document.

### Phase 1: make the safety net executable

* **Done:** the script, xTalk Builder, compiler and parser suites on every
  desktop build, with lists of known failures (empty but for one test on 32-bit
  Linux); the 2012 engine tests on Linux, 88 of 388 on their list of known
  failures, each group with its reason; the C++ tests on all three platforms
  (#158); smoke tests of every package; the newest release and the build compared
  (engine tests, old stacks, drawing, databases); a trace of any crash in a test;
  symbols kept for each build; AddressSanitizer and fuzzing every night, Valgrind
  on each Linux build; a release only after
  all three platforms' tests.
* **Left:** the 2012 tests on Windows; tests of startup and shutdown order and of
  the message path when scripts fail.

### Phase 2: seams, without changing behavior

One capability at a time: tests first, then the interface, then a stand-in for
tests, then the callers.

1. clocks and timers: `MCClock` (#160). Randomness is left;
2. files and folders: `MCSystemInterface`, which was there, and its tests (section
   2.1);
3. processes and shell commands;
4. sockets;
5. environment and locale;
6. diagnostics and error reporting.

No service locator. The code that needs something is given that, and no more.
`MCUIDC` holding the clock is the pattern: the owner has it, a test sets another,
and nothing else sees a difference.

*Finished when* representative tests run with time and files that a test
controls, and no platform header shows through the new interfaces.

### Phase 3: take the platform code apart

`dskw32.cpp`, `dskmac.cpp` and `dsklnx.cpp` do the same job three times, in one
file each. Paths, files and folders are out of `dskw32.cpp` and `dsklnx.cpp`, and
the calls that took Carbon's place are in `dskmacfiles.cpp` (section 2.1). In every
platform, in this order: paths; files and folders; processes, environment and shell
(and Windows' registry); sockets and wake-up; events, input and clipboard; windows,
scaling, theme, graphics and printing.

* An extraction moves code before it changes it. The old entry points stay and
  call the new ones.
* What is the same on macOS and Linux is written once.
* Handles (Win32, Core Foundation, GObject) get a small owner class at the edge,
  and the rest of the engine does not learn of it.
* Deprecated system calls are replaced in this phase, once their part has tests:
  Carbon on macOS (its file calls are done), GTK 2 on Linux (section 2.4).

*Finished when* files, processes and sockets can be built and tested without the
user interface, and the old entry points only forward.

### Phase 4: partition runtime state

Sort the 312 variables: constants, services of the process, state of the engine,
of an execution, of the user interface, caches, and what is not needed. Begin with
what section 2.2 lists, then one group at a time from those the fewest files use.
Each group gets an owner object, a start, an end, and the thread it belongs to.
Old names may forward to it while callers move.

*Finished when* start, stop and one run without a window go through owned state,
and the number in `engine-map-baseline.json` only goes down.

### Phase 5: separate the language from the host

* Document the pipeline: parsing, syntax objects, evaluation, dispatch, conversion,
  errors, calls to the host.
* `MCExecContext` (`exec.h`) already carries the object, the handler, the
  delimiters and the status of an execution. Give it what is still global: the
  result, the error lists, the security settings, cancelling.
* Split `exec.h` by concept, with the old header including the new ones.
* Compare old and new on the whole test corpus: value, result, errors, messages.

*Finished when* pure language features run without starting a desktop, and the map
shows no language file that includes one platform's header.

### Phase 6: objects, drawing and libraries

After the earlier seams are proven, as several programmes:

* Object identity, saving, properties, scripts, layout and painting are interwoven
  in the object classes. Separate saving first; it has the best tests.
* Drawing goes through libgraphics already. Skia under it is years old, and cairo
  (1.15.2, a snapshot of 2015) makes the PDFs. Either can be replaced only with the
  drawing diff on every platform, printed PDFs too.
* The other old libraries: libffi on all but Apple Silicon, and PCRE 1, whose
  last release this is (PCRE 2 is another library, and must give `matchText` and
  `replaceText` the same answers).

### Phase 7: build system and compilers

* **Done:** gyp runs on Python 3, and `gyp_compare.py` proves that a change to it
  changes no project. CEF's code is built as C++20 and libFoundation as C++17;
  the engine is C++11 on macOS, Linux, Android and the web, and what Visual Studio
  2017 takes for granted (C++14) on Windows.
* **Next:** the Windows compiler (section 2.3). After it, C++17 for all of the
  engine, one platform at a time.
* **Last, if ever:** another build system than gyp. That is a way of delivering, not
  a cleanup of the engine, and never goes with a change of behavior.

## 7. Target dependency model

A modular monolith. Dependencies point inward, with platform details behind narrow
interfaces:

```text
products (IDE / standalone / server / installer)
        |
application services (startup, dispatch, persistence, deployment)
        |
language runtime       object model        rendering/media
        \                   |                   /
         domain services and explicit execution context
                            |
foundation adapters (strings, values, memory, errors, clocks, files)
                            |
platform adapters (Windows, macOS, Linux, Android, web)
```

* Domain code includes no `w32*`, `dsk*`, Cocoa, Android or Emscripten header (28
  shared files still do).
* Platform code may implement an interface that domain code owns, not the other way
  round.
* Which product it is, is decided where the product starts, not in `#if`s
  everywhere.
* No new global variables. Old ones move by capability, not all into one "god
  context".
* Who owns what, and what happens on failure, is explicit at each new boundary.
* Generated files are build outputs, and are not edited.

| Component | Owns | Must not own |
| --- | --- | --- |
| Foundation | values, strings, memory helpers, diagnostics primitives | engine globals, UI, OS policy |
| Language | lexer/parser, syntax, evaluation semantics | windows, files, sockets, rendering |
| Runtime | execution context, dispatch, scheduling, security capabilities | concrete system calls |
| Object model | identity, hierarchy, properties, persistence contracts | native window/event loops |
| Rendering | render data/commands, surfaces, text/image contracts | object serialization, script dispatch |
| Host services | files, clock, process, network interfaces | language semantics |
| Platform adapters | system calls and handle ownership | policy that all platforms share |
| Products | composition and lifecycle for IDE/server/standalone/installer | reusable subsystem internals |

## 8. What a pull request is held to

| Gate | Pull request | Night | Release |
| --- | --- | --- | --- |
| Scripts, workflows, engine map, notices | yes | | yes |
| Build on Windows, macOS, Linux and the web | yes | yes | yes |
| Script, builder, compiler and parser tests | yes | yes | yes |
| C++ tests | yes | yes | yes |
| Old stacks and drawing, compared with the newest release | yes (Linux, web) | yes | yes |
| Package, smoke, standalone, server, browser checks | yes | yes | yes |
| Android engine and builder | when it is touched | | |
| AddressSanitizer, fuzzing | libFoundation when it is touched | yes | |
| Exported names compared | not yet (Phase 0) | | |

Compiler and analysis warnings are taken up part by part: write down what there is,
refuse new ones, and work the list down.

## 9. How a step is done

Every pull request that restructures says, in its description:

1. what scripts could notice, and how that was compared before and after;
2. which tests were there before the change, and pass on the engine without it;
3. what moved from where to where;
4. which platforms and products ran it;
5. what the map says before and after (variables, cycles, platform includes);
6. what differs. "Nothing" is the aim.

A useful slice takes one behavior through an interface, its real version, its
stand-in, its tests and the products. Forwarding functions and a while of
duplication are fine when they make it easy to go back. Each step can be undone on
its own.

A new step goes into OXT-Beyond Experimental first. It goes on to OXT-Beyond
after it has been tried there with real stacks.

## 10. What not to do

* Do not rewrite the interpreter or object model from scratch.
* Do not replace gyp, compilers, third-party libraries, error handling and runtime
  architecture in one change.
* Do not convert every pointer to a smart pointer mechanically; who owns it is
  written down first.
* Do not hide all globals behind a singleton or service locator.
* Do not split files because they are long; split by responsibility.
* Do not reformat a file while changing what it does.
* Do not remove odd behavior because it is odd. An old stack may rely on it.
* Do not make failing tests silently optional. A list of known failures is debt, and
  says why each is on it.

## 11. Decisions

Answered since the plan was written:

| Question | Answer |
| --- | --- |
| Which systems? | Those of [`platform-matrix.json`](../../tools/ci/platform-matrix.json) and the README: Windows 10, macOS 11, glibc 2.31 |
| Which stack files? | Every version that opens today; [CONTRIBUTING.md](../../CONTRIBUTING.md#keeping-old-stacks-working) |
| Which products must stay releasable? | All of them, at every commit of `main` |
| Which tests hold up a pull request? | The checks of the three build workflows; section 8 |
| What of old quirks, and of security holes? | A quirk stays. A hole is closed, the old result is kept where it can be, and what differs is listed |

Still open. The next step, section 2.3, needs the first:

1. When the Windows compiler moves to v143 (section 2.3).
2. When a GTK 3 build of Linux is begun (section 2.4).
3. What happens to the Intel Mac tests after autumn 2027 (section 2.6).
4. Whether more than one engine in a process is a goal. Phase 4 does not need it.

## Appendix: the numbers again

```sh
python3 tools/ci/tests/engine_map.py report --out /tmp/engine-map.md
find engine/src -type f \( -name '*.cpp' -o -name '*.h' -o -name '*.mm' \) \
  -print0 | xargs -0 cat | wc -l
grep -ro UNCHECKED engine/src --include='*.cpp' --include='*.h' \
  --include='*.mm' | wc -l
```

Line counts are directional only. The programme is judged by old stacks that keep
working, dependency direction, testability, and how safe the next change is, not by
fewer lines.
