# Engine stabilization and modernization plan

Status: **in progress**, in OXT-Beyond Experimental first  
Written: 27 September 2026. Brought up to date: 26 December 2026  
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
| Test suites on every build | About 3,730 script and language tests on Windows, macOS and Linux, 32-bit too, and the 2012 engine tests on Linux and Windows; old stacks and drawing compared with the newest release, on Linux and Windows, old stacks with LiveCode 9.6.3 too, and exported names on every platform | Done |
| C++ tests on every platform | The engine's and libFoundation's own tests, about 280 on macOS and Linux and 230 on Windows, after every desktop build | Done (#158) |
| iODBC 3.52.16 | A current version of the library that ODBC databases go through on macOS and Linux (it was 3.52.5); on every platform, numbers, dates and long text come whole | Done (#159, #162) |
| Clocks and timers | `send ... in`, `wait`, `move` and idle go by a clock that a test can replace | Done (#160) |
| Files and folders | 180 tests of what scripts get, on every platform, and 19 old faults that they showed fixed; Windows' and Linux' code in files of its own; macOS' own calls in place of Carbon's, but where only Carbon gives the old answer: section 2.1 | Done (#169, #171) |
| Processes and shell commands | 33 script tests and 49 C++ tests; each platform's code in files of its own, what Linux and macOS share written once, one owner for the list of processes, and the old faults that the tests showed fixed: section 2.5 | Done ([#10](https://github.com/oxt-beyond/beyond-experimental-dev/pull/10) of the development repository) |
| Sockets | 41 script tests and 26 C++ tests; one file of 2,676 lines is now one for each job, the list of sockets has one owner, the thread that watches them on Linux, macOS and Android is new and uses nothing of the engine, and the old faults that the tests showed are fixed: section 2.5 | Done ([#16](https://github.com/oxt-beyond/beyond-experimental-dev/pull/16) of the development repository) |
| Randomness, the environment, dates and times, and Windows' registry | 43 script tests and 11 C++ tests; the random numbers have an owner, the rest is in files of its own, and the old faults that the tests showed are fixed: section 2.5 | Done ([#16](https://github.com/oxt-beyond/beyond-experimental-dev/pull/16) of the development repository) |
| Errors, and what the engine itself has to say | 98 script tests and 25 C++ tests of how the engine starts and ends, of the way of a message, of errors, of handlers that delete something, of the debugger and of what stands on the terminal; one place for an error that no script caught and one for the engine's own words, and the old faults that the tests showed fixed: section 2.5 | Done ([#22](https://github.com/oxt-beyond/beyond-experimental-dev/pull/22) of the development repository) |
| The clipboard, and drag and drop | A second program on each desktop that copies, pastes and drags; one owner for the clipboard while it is changed, and about 40 old faults fixed: section 2.5 | Done ([#27](https://github.com/oxt-beyond/beyond-experimental-dev/pull/27) of the development repository) |
| Events and input | A second program that types and clicks, some 80 things that a user does; the keyboard, the mouse and what waits for its turn in files of their own on each desktop, and 27 old faults fixed: section 2.5 | Done ([#36](https://github.com/oxt-beyond/beyond-experimental-dev/pull/36) of the development repository) |
| The windows of stacks | A second program that looks at the windows and moves, sizes and closes them, 115 things that a user or a script does; one function for what a window looks like on each desktop, and the old faults that the check showed fixed: section 2.5 | Done ([#36](https://github.com/oxt-beyond/beyond-experimental-dev/pull/36) of the development repository) |
| The computer's screens | A second program that adds screens and takes them away, 55 things that stacks, menus and tooltips do on one, two and three of them; one list of the screens for all systems, and six old faults that the check showed fixed: section 2.5 | Done ([#36](https://github.com/oxt-beyond/beyond-experimental-dev/pull/36) of the development repository) |
| Code that no engine runs | About 14,000 lines and 14 global variables fewer: section 2.2 | Done (oxt-beyond/beyond-experimental-dev#6) |
| The Windows compiler | The engine, its externals and the libraries in them are built with Visual Studio 2022's compiler (v143), which Microsoft supports until 2032, in place of 2017's: section 2.3 | Done (oxt-beyond/beyond-experimental-dev#16) |
| PCRE2 10.49, libffi 3.8.3 and cairo 1.18.6 | Current versions of the libraries that match patterns, that call C functions and that print to PDF (they were of 2021, 2014 and 2015), and the old faults that their tests showed fixed: section 6, Phase 6 | Done (oxt-beyond/beyond-experimental-dev#25, oxt-beyond/beyond-experimental-dev#28) |
| Linux with GTK 3 | A second build of the engine beside the GTK 2 one, which stays the default; both go through the same checks, and a script gets the same from both: section 2.4 | Done ([#16](https://github.com/oxt-beyond/beyond-experimental-dev/pull/16) of the development repository); a second download beside the GTK 2 one after 0.2.9-experimental.1, to be tried in a release |
| C++17 | The engine, its externals and the libraries in them are compiled as C++17 on every platform, as libFoundation was; scripts get the same: section 2.6 | Done ([#20](https://github.com/oxt-beyond/beyond-experimental-dev/pull/20) of the development repository) |
| The state that all of the engine shares | 269 of 306 global variables have an owner, are constants or are gone: what scripts set, the mouse and the keys, menus, cursors, dragging, the clipboards, the paint tools, fields, the template objects, the way of every message, the look, the start and the end, and more; the old faults that the tests showed fixed: section 2.7 | Done ([#36](https://github.com/oxt-beyond/beyond-experimental-dev/pull/36) of the development repository), but for 37 |

Sections 2.2 to 2.4 and 2.6 are steps of their own beside these. Phases 0 to 2 of the
work programme (section 6) are done, Phase 3 has its first three pieces, Phase 4 is
under way and Phase 6 has its old libraries, and nothing of Phase 5 has begun.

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
  one, `MCactionsrequired`, was used by functions in `globals.h` itself.

54 more variables were used by one file each. Phase 4 began with them (section 2.7).

### 2.3 The Windows compiler

The Windows engine, its externals and the libraries in them were built with the
compiler of Visual Studio 2017 (v141), which Microsoft stops supporting on
[13 April 2027](https://learn.microsoft.com/en-us/lifecycle/faq/visual-c-faq). They
are built with Visual Studio 2022's (v143) now, supported until 13 January 2032,
which CEF's part of the build used already. What they call of Windows is still all
in Windows 7. C++17 came after it, as a step of its own (section 2.6).

What scripts could notice was compared in a build of `main` and one with the new
compiler, 64-bit and 32-bit:

| What | Result |
| --- | --- |
| The engine tests | The same results |
| Old stacks | The same objects, properties and scripts in 2,272 stack files, and the same pictures of their cards |
| Drawing | Every pixel and every measurement the same |
| Numbers: arithmetic, functions, formats and conversions at their limits | 29,750 results the same, to the last digit |
| 356,000 lines of script, right and wrong ones, compiled | The same errors |
| Externals and database drivers of LiveCode 9.6.3 (2021, 32-bit) and of the first OXT-Beyond (64-bit) | Load and work the same |
| Standalones | Work, made by either engine from either runtime |
| What the programs and libraries export | None of about 10,400 names is gone |
| Speed, in 15 kinds of work from arithmetic to layout and drawing | The same: on average 1.8% faster in 64-bit and 0.4% slower in 32-bit |
| 90,000 values of the wrong kind, for properties, functions and commands | **Some answers were left to chance**; fixed |
| How deep handlers can call each other | **Less deep**; fixed, and now deeper than before |

The last two come from the engine's own source, and any new compiler could have
brought them:

* In a dozen places the engine used a variable that it had not set when a value was
  of the wrong kind, so a script got what happened to be in memory. That was one
  thing in the 64-bit build and another in the 32-bit one, as in LiveCode 9.6.3:
  `repeat` with a count that is no number ran no time in 32-bit, and without
  end in 64-bit. They are set now, to what most versions gave. Each has a test, and
  the memory check of the Linux build (`memcheck_tests.py`) fails when one of them
  goes by a value that was never set.
* The `recursionLimit` counts bytes of the engine's own stack, so it moves with what
  the engine's functions take of it, and the new compiler gives some of them more:
  handlers were stopped 1 to 8% sooner, and 20 to 23% sooner through `value` and
  `merge` in 64-bit. What a call does not need while it runs is in functions of its
  own now, so that each call takes less, on every platform but the web, where the
  page's own stack is what ends most of them. Handlers go 4 to 45% deeper than
  before the move, and at least as deep as in LiveCode 9.6.3 in all the ways that
  `recursion-depth.livecodescript` holds to it.

The comparisons that can stay did, so the next move has them: every Windows build is
compared with the newest release (what it exports, with `binary_compare.py`; old
stacks; drawing), and loads the old externals (`old_externals_check.py`).

The Windows SDK stayed the one that every release was built with, 10.0.17763.0. It is
a step of its own as well, because the C library comes with it: the newer ones round
a half to the even digit, so that `format("%.0f", 2.5)` would give 2 instead of 3,
and `5 / 128` 0.039062 instead of 0.039063 (BUILDING.md, section 2.1). The engine
tests hold what scripts get now.

### 2.4 Linux and GTK 3

The Linux engine is a GTK 2 program. RHEL, SUSE, openSUSE 16 and Arch no longer
have GTK 2, and Debian plans to leave it out of Debian 14, expected in 2027
([The Register, February
2026](https://www.theregister.com/2026/02/26/debian_14_will_drop_gtk2/)); Ubuntu
and Raspberry Pi OS take their packages from Debian. GTK is in the clipboard,
drag and drop, dialogs, the theme, windows and events, so it is a programme of
its own.

**Its first part is done**
([#16](https://github.com/oxt-beyond/beyond-experimental-dev/pull/16) of the
development repository): one source makes both engines.
[BUILDING.md](../../BUILDING.md#the-gtk-3-build) says how the GTK 3 one is built
and what differs in it. The GTK 2 build stays the default.

* A workflow of its own, `linux-gtk3.yml`, builds and packages it for
  x86-64 and arm64, and runs what Build (Linux) runs on the GTK 2 package, the
  drawing diff and the HiDPI, window manager and desktop appearance checks among
  them. `test_linux_gtk3_workflow.py` keeps the two lists of checks the same.
* The engine tests and the old stacks give the same on the newest release and on
  both builds, and the IDE's tests on both. The drawing diff finds nothing
  different that a script can measure, and no pixel outside what the theme draws.
* New checks look at what depends on the GTK: which one is loaded, drag and drop,
  and ending at a logout. They showed two old faults of the GTK 2 engine, now fixed
  in both: what was dropped on another program could arrive empty, and the engine
  could hang at a logout.
* An old external that uses GTK 2 itself is left out of the GTK 3 engine, which
  says so (`tests/lcs/ext/gtk2-external.livecodescript`). At first it was taken, and
  the first widget it made stopped the engine for good.

**Its second part is a download of its own.** Nightlies and releases carry both
packages, the GTK 3 one with `gtk3` in its files' names, and the
[README](../../README.md#gtk-2-or-gtk-3) says which to take: the GTK 2 one
first. The release notes say what does not work with GTK 3, which is an old
external that uses GTK 2 itself. A copy that uses GTK 3 is told its own file
when it asks for updates, and where GTK 2 is missing the launcher names the
GTK 3 download.

**Left:**

* a release in which both downloads are tried on real desktops, with real
  stacks;
* when nothing serious has turned up by the release after it, GTK 3 becomes the
  default. The GTK 2 download stays beside it, for old externals and for the
  systems that have GTK 2.

### 2.5 The next seams

Processes and shell commands, sockets, then randomness, the environment and the
locale, and last errors and diagnostics, each as clocks and files were done: tests
first, then the code moves, then what a test can replace. All four are done, and
with them Phase 2.

**Processes and shell commands** are done ([#10](https://github.com/oxt-beyond/beyond-experimental-dev/pull/10) of the development repository): `shell()`, `open process` and the commands that go with it.

| Platform | Where | What was done |
| --- | --- | --- |
| Windows | `dskw32process.cpp`, `dskw32program.cpp` | The process code moved out of `dskw32.cpp`. What starts a program and reads its output was there twice; it is in a file of its own that uses nothing of the engine. |
| macOS | `dskmacprocess.cpp` | The process code moved out of `dskmac.cpp`. |
| Linux | `dsklnxprocess.cpp` | The process code moved out of `dsklnx.cpp`. |
| macOS and Linux | `dskunxprocess.cpp`, `dskunxprocesstable.cpp` | What the two do alike, written once: how a command line is split, a program started, written to and read from, and what has ended is found out. |
| All | `processtable.cpp`, `processoutput.cpp` | The list of the processes was two global variables that seven files changed. It has an owner, which also keeps a signal from looking through it in the middle of a change. |

**The tests** (`tests/lcs/core/engine/shell`, `tests/lcs/core/files/process`) came
first, and pass on the engine as it was but for the faults below. The C++ tests
(`test_unix_process.cpp`, `test_windows_program.cpp`, `test_process_table.cpp`)
start real programs with no engine around them. The faults that they showed are
fixed:

* macOS and Linux: `shell()` never came back from a command of more than 64 KB that
  wrote as much while it was read, and for a command that it ended after its second
  the result was now and then empty and not -1; `close process` did not end the
  input of a program while one that was opened after it ran; and a `kill process`
  right after `open process` was lost.
* Linux: `kill process` for a program that had ended, with output left to read,
  ended the engine.
* macOS: a program that ended at once was sometimes "not opened".
* Windows: every program that was started left a handle open in the engine, and
  `shell()` took half a second for the shortest command.

**Left as they were**, because scripts may count on them: a program that is not
there is "not opened" on Windows, and on macOS and Linux one that is opened and has
nothing to read; `shell()` waits on macOS and Linux for every program that has the
command's output, and on Windows for the command alone; and macOS knows signals by
number only, and takes a name for TERM.

**Sockets** are done ([#16](https://github.com/oxt-beyond/beyond-experimental-dev/pull/16) of the development repository): `open socket`, `accept connections`, `secure socket` and the commands that go with them. `opensslsocket.cpp` (2,676 lines) had it all.

| Part | Where | What was done |
| --- | --- | --- |
| Names and addresses | `socket_address.cpp`; this computer's own address in `sysw32network.cpp` and `sysosxnetwork.cpp` | Moved |
| Opening, accepting and closing | `socket_open.cpp` | Moved. A socket is made in one place, and a connection is taken in one place for every platform. |
| Reading and writing | `socket_io.cpp` | Moved, all but the part that is encrypted. |
| TLS | `opensslsocket.cpp` | What is left there, some 700 lines. |
| The list of the sockets | `socket_list.cpp` | It was two global variables that twelve files used. It has an owner. |
| Watching the sockets on Linux, macOS and Android | `sysunxsocketwatch.cpp`, `socket_events.cpp`; the pipe that wakes its thread, which `open process` has too, in `sysunxpipe.cpp` | Written anew. A thread looked through the engine's own list while the engine changed it. The new one knows nothing of the engine: it is given what to watch, and gives back what it found. |
| Watching them on Windows | `w32dcw32.cpp`; `socket_events.cpp` for an engine without windows | Windows itself tells the engine, with messages or events. |

**The tests** (`tests/lcs/core/network/socket`) came first: 32 pass on the engine as
it was, and twelve more show faults that it had. The C++ tests (`test_socket_list.cpp`,
`test_socket_watcher.cpp`, `test_socket_io.cpp`) use real connections with no engine
around them, and `tools/ci/wait_check.py` looks at an engine with windows on Linux.
Fixed are:

* Linux, and macOS without windows: a socket's message did not come during
  `wait 5 seconds with messages`, but after it or with another message; on Linux
  neither did one that a click's handler had sent.
* Linux, macOS and Android: a socket that was opened right after another had been
  closed could get a `socketError`; a script that wrote or read some 65,000 times
  without a wait stood still for good; a large `write to socket` could stop halfway
  until its time was up; on a busy computer one that was done could report an error,
  when the other end had closed the connection by then; and where the other end closed
  a connection, a `read from socket ... with message` that waited did not get what had
  come.
* macOS: a signal that came just while the engine started a program or a job in the
  background, such as the one that asks it to quit, was now and then lost. The thread
  that watches the sockets and those of the jobs are started in one way now
  (`unixthread.h`).
* All: `open socket` without a message to a host that has no address said nothing; a
  program that the engine had started kept its sockets open; and a `read from socket`
  that a listener refuses kept the engine busy.
* All, and the web engine: what came while a script waited in a `read from socket` or a
  `write to socket` without a message was not given to a `read from socket ... with
  message` of the same socket. That got it late, or never when the other end had closed
  the connection too.
* Windows, in an engine with windows: when the other end closed a connection and nothing
  was left for a `read from socket ... with message` that waited, that was often answered
  with nothing, and `socketClosed` came a second time
  ([#36](https://github.com/oxt-beyond/beyond-experimental-dev/pull/36)). The Windows
  builds run these script tests with windows too since then.

**Left as they were**, because scripts may count on them: a connection that is refused
sends the open message before its `socketError` on macOS and Linux, and only the
`socketError` on Windows; the name of a connection that a listener took ends in a
port on macOS and Linux and in the number of a handle on Windows; a listener secures
no connection on Windows; and the server engine sends no messages of sockets.

**Secure sockets** were looked at once more ([#27](https://github.com/oxt-beyond/beyond-experimental-dev/pull/27) of the development repository), with servers that each do something wrong: one is a stranger,
one hangs up, one speaks no TLS, one breaks off into something else, one is slow and
one says nothing (`tools/ci/tls_errors_check.py`). Fixed are:

* All: OpenSSL keeps the errors of a thread in one list, and what one connection had
  left there ended another. Each keeps its own now. `encrypt` and `decrypt` had the
  same fault.
* Linux and macOS: the engine kept a processor busy while a connection waited for the
  server's part of the handshake.
* Windows and macOS: a `read from socket` right after `open secure socket` could close
  the connection.
* All: a folder in the `sslCertificates` gave no certificate, and on Linux neither did
  a system that has them as single files.

**What wakes the engine** is done ([#27](https://github.com/oxt-beyond/beyond-experimental-dev/pull/27) of the development repository). An engine sleeps when there is nothing for it to do, and each platform has a way of its own to end that when another thread has something for it.

| Part | Where | What was done |
| --- | --- | --- |
| What other threads have for the engine to do | `notificationqueue.cpp`; the engine's own queue is in `notify.cpp` | Written anew. It is the same on every platform, and knows nothing of the engine. |
| Waking the engine | `wakeup.h`; `dskunxwait.cpp`, `dskw32wait.cpp`, `mac-core.mm`, `mblandroiddc.cpp` | One function, which each platform has. It was spread over the queue and every wait. |
| Sleeping | `dskunxwait.cpp` for Linux, and for macOS without windows; `dskw32wait.cpp` for Windows without windows | Moved out of `dsklnx.cpp`, `dskmac.cpp` and `dskw32.cpp`. What Linux and macOS do alike is written once. |

**The tests** are C++ ones for the most part (`test_notification_queue.cpp`,
`test_notify.cpp`, `test_unix_wait.cpp`), as a script cannot see most of it.
`tests/lcs/core/engine-lcb/wake-up` and `tests/lcs/core/network/socket` have what it
can, `tools/ci/tests/test_server_wait.py` looks at the engine of a server, and
`tools/ci/wait_check.py` at one with windows on Linux. Fixed are:

* All: a message that another thread had for the engine, such as that of a socket,
  could wait for the next event once a widget or an extension had asked the engine to
  look at its events, and on macOS once the screen had been drawn just then.
* Linux, and macOS without windows: another thread stood still for good once it had
  told an engine that never sleeps of some 65,000 things.
* Windows without windows: a script that only ever waits for no time at all got no
  message of a socket, and one with more than 64 sockets none of the others.
* Linux: Control-period did not stop a script that waited, or that waited again and
  again, as it does on Windows and macOS, and `the interrupt` said nothing of it. A
  script that did not wait and must not be stopped kept the key from the stack.
* Linux: `shell()` ended an engine that had more than 1,023 files open.
* The engine of a server kept a processor busy as long as a script waited: on Windows
  always, and on Linux when its input was at its end, as that of a service is.

**Left as it was:** `wait for messages` is over at once in the engine of a server on
Linux when there is something on its input, or that is at its end.

**The clipboard and drag and drop** are done ([#27](https://github.com/oxt-beyond/beyond-experimental-dev/pull/27) of the development repository): `copy`, `cut` and `paste`, the `clipboardData`, the `dragData` and their raw and full relatives, and what goes between a stack and other programs with them. `clipboard.cpp` has a seam since LiveCode 8: the script's side knows nothing of a platform, and each platform has a class of its own below it.

| Part | Where | What was done |
| --- | --- | --- |
| What all platforms share | `clipboard.cpp` | It is locked, changed and unlocked by an object, as one. Every caller did it by hand, and one that gave up in between left the clipboard cut off. |
| The forms of files, web pages and bitmaps | `clipboardformats.cpp` | Moved out of the files of three platforms, which only that platform built. It knows nothing of a platform, and is tested on all of them. |
| What other programs get on Linux | `lnx-selection.cpp` | Moved out of `lnxdclnx.cpp`, and then taught to send what is large in pieces. |
| The three platforms | `lnx-clipboard.cpp`, `w32-clipboard.cpp` and `w32dnd.cpp`, `mac-clipboard.mm` and `mac-pasteboard.mm` | They stay where they were. |

**The tests** have a second program on each platform, written for this, that copies,
pastes and drags with the mouse: `clipboard_exchange_check.py` for Linux,
`windows_exchange_check.py` and `mac_exchange_check.py` in `tools/ci`. The C++ tests
give the shared part a clipboard of their own (`test_clipboard.cpp`), and look at the
forms (`test_clipboard_formats.cpp`) and at two of the platforms
(`test_w32_clipboard.cpp`, `test_mac_clipboard.mm`); `tests/lcs/core/engine/clipboard`
has what a script sees. Fixed are:

* All: `copy` and `cut` of an object left the text or picture that had been copied
  before beside it; an array with "text" and "html" lost one of them; `cut` deleted
  what the clipboard had not taken; and something dragged across a stack was taken
  from the program that dragged it.
* Linux and macOS: text from a browser lost its accents.
* Linux: other programs got nothing of more than 16 MB; what had been copied stayed in
  memory; and the text of a field was unselected when another program copied something.
* Windows: `the dragAction` in `dragEnd` said "copy" for a move and "move" for a copy;
  there was no `dragImage`; and nothing could be copied or pasted while another
  program had the clipboard open, as Windows' own history of it does after each copy.
* macOS: `the dragAction` in `dragEnd` was always "none"; "+" and "%" in the names of
  files were lost; and web text in UTF-16 did not arrive.

**Left as they were**, because scripts may count on them: `the clipboardData` has no
"styledText" among its keys; the `rawClipboardData["public.file-url"]` is a path on
macOS; `the htmlText` takes a `<meta>` tag at its word; and on Android the clipboard is
always empty, as the engine has no part for it there.

**Events and input** are done ([#36](https://github.com/oxt-beyond/beyond-experimental-dev/pull/36) of the development repository): the keys, the mouse, and what waits for its turn while a script runs.

| Part | Where | What was done |
| --- | --- | --- |
| Which clicks make a double click, on Linux and macOS | `clickcounter.cpp` | Written anew, once for both: each button has clicks of its own. It knows nothing of a platform. |
| Linux | `lnx-events.cpp`, `lnx-eventqueue.cpp`, `lnx-keyboard.cpp` | Moved out of `lnxdclnx.cpp`, where one function of 717 lines did all of it, and `lnxkeymapping.cpp`. Each kind of event has a function. |
| Windows | `w32-keyboard.cpp`, `w32-mouse.cpp`, `w32-eventqueue.cpp` | Moved out of `w32dcw32.cpp`. Its function of 1,100 lines hands each kind of message on to one of its own now. |
| macOS | `mac-keyboard.mm`, `mac-mouse.mm`, and `desktop-keyboard.cpp` for what the engine makes of the keys | Moved out of `mac-core.mm`, `mac-window.mm` and `desktop.cpp`. What the engine remembers of the mouse is one object. |

**The tests** have a second program, as those of the clipboard do: it types and
clicks as a keyboard and a mouse do (`tools/ci/input_check.py`, some 80 things that a
user does). The messages that come for them are in `tools/ci/input-check`, one file for
each platform. The released 0.2.9 wrote them first, so the history of these files says
what each fix changed for a script. C++ tests have the click counter
(`test_click_counter.cpp`), Linux's queue of events (`test_linux_events.cpp`) and the
keys of macOS (`test_mac_keyboard.mm`). Fixed are:

* Every platform: of two buttons that were down together, one lost its `mouseUp` or its
  double click. On Linux a click with one button soon after one with another was taken
  for a double click, too.
* Every platform: an emoji, or another character beyond 16 bits, had no `keyDown`, half
  a character in it, or a wrong one.
* Windows and macOS: what the engine got wrong while a handler of the keys or the mouse
  waited for messages. A click lost its `mouseUp`, a `keyUp` came twice or a key too
  late, and a drag began by itself.
* Linux: `mouse(1)` was the middle button; `flushEvents("all")` threw away that a
  window had to be drawn; and an input method that answered late ended the engine.
* Windows: of two keys that overlap, and of one that was typed while a script was busy,
  the `keyUp` was lost or came with another letter. So was what some keys type after an
  accent that does not go with them.
* macOS: a character from the palette was lost; Command and a letter had no `keyUp`
  until the next key; and a handler that took the focus away, showed another stack or
  closed its window could end the engine.

**Left as they were**, because scripts may count on them, or because the messages are of
no harm:

* A fourth click in a row is the second of a new double click on Linux and Windows, and
  a click of its own on macOS.
* `the mouse` is any button on Windows and macOS, and the left one on Linux.
* `the keysDown` has a letter as Shift makes it on Linux and Windows, and the small one
  on macOS. The order of the keys is not the same either.
* A letter that is held down sends as many `keyUp`s as `keyDown`s on macOS, all of them
  when it is let go, and one elsewhere.
* The wheel runs handlers on Windows even while a script waits without messages, and the
  small steps of a touchpad count as whole ones on Windows and macOS.
* The two buttons at the side of a mouse send nothing on Windows.
* A press of another button while a control has the mouse sends `mouseDown 1` to the card.
* A key that types a sign on Linux's keypad has another number in `rawKeyUp` than in
  `rawKeyDown`.

**The windows of stacks** are done ([#36](https://github.com/oxt-beyond/beyond-experimental-dev/pull/36) of the development repository): how a window is made, what it looks like, where it is, and what is left when it closes.

| Part | Where | What was done |
| --- | --- | --- |
| What the three desktops share | `dskstack.cpp` | What a script's place and size do to a window, and the rect of a window with its frame, are written once. The stack says in one piece what a window is made from (`MCWindowTraits`). |
| Linux | `lnx-window.cpp` | Moved out of `lnxstack.cpp`, `lnxdcs.cpp` and `lnxdce.cpp`. What the window manager was asked for, and what it can still say about the time before, is kept by an object that a test can ask (`MCLinuxWindowRequests`). |
| Windows | `w32-window.cpp` | Moved out of `w32stack.cpp`, `w32dcs.cpp` and `w32dce.cpp`. |
| macOS | `desktop-stack.cpp` | It stays where it was. |

On each of the three, one function makes the style of a window from what the stack says
and from nothing else. It gives what the old code gave for all of the 13 million kinds
of stack that they can tell apart.

**The tests** have a second program again, which looks at the windows from outside and
moves, sizes, minimizes and closes them as a person does (`tools/ci/window_check.py`,
119 things that a person or a script does, on Linux with each of three window managers,
with none, and in a Wayland session as GNOME has it). What a script and a person get is
in `tools/ci/window-check`, and the released 0.2.9 wrote it first. C++ tests have the
styles and the requests
(`test_desktop_stack.cpp`), and `tests/lcs/core/interface/stack-windows` has what a
script sees. Fixed are:

* Windows and Linux: an app whose window a script had minimized never ended; a stack
  that got a rect in full screen stayed as large as the screen; the effective rect was
  wrong while the screen was locked; a stack that was changed while it was closed opened
  with its old window; and `popup stack ... at` left the place out while the mouse was
  over no stack.
* Linux: the engine took each answer of the window manager for where the window is, and
  that is some milliseconds old. A stack that was moved or sized in small steps ended at
  an earlier one, and one that opened was at 0,0 for a moment, or for good when it had no
  title bar. In a Wayland session none to four of 20 new stacks had the rect that a
  script gave them, and all of them have it now.
* Linux: an app with a backdrop crashed GNOME's window manager about one time in 20 when
  it quit, and in a Wayland session all that the user had open went with it. The app took
  its last windows away while the window manager was still busy with them. It waits for
  that now, a few milliseconds as a rule and a quarter of a second at most.
* Windows: a stack that a script made translucent jumped to another place and size on a
  screen that scales, and did not stay one that the mouse goes through; and a stack could
  not be given its own effective rect.

**Left as they were**, because scripts may count on them, or because they do no harm:

* `set the iconic` sends no `iconifyStack` or `unIconifyStack`.
* A script can make a stack smaller than its `minWidth`, and a person cannot.
* With a `fullscreenMode` a script can change the rect of a stack in full screen, and it
  has the new one afterwards.
* `ignoreMouseEvents` does nothing on Linux.

**The computer's screens** are done ([#36](https://github.com/oxt-beyond/beyond-experimental-dev/pull/36) of the development repository): which there are and where, how much of each the desktop leaves free, their scales, and what happens when one is added or taken away.

| Part | Where | What was done |
| --- | --- | --- |
| What all systems share | `screens.cpp` | The list of the screens is made in one place, with the main one first, and the screen that a window is on is looked up there. |
| Linux | `lnx-screens.cpp` | Moved out of `lnxdc.cpp`. What panels keep for themselves at the edges is taken off by a function that a test can ask. |
| Windows | `w32-screens.cpp` | Moved out of `w32dc.cpp`, `w32dce.cpp` and `w32dcs.cpp`. |
| macOS | `mac-screens.mm`, `desktop-screens.cpp` | Moved out of `mac-core.mm`, `desktop-dc.cpp` and `desktop.cpp`. |

**The tests** (`tools/ci/screen_check.py`, 55 things that stacks, menus and tooltips do)
have the second program of the windows once more. On Linux it has an X server of its own,
whose screens it adds, moves and takes away; elsewhere it uses the ones that are there.
What comes is in `tools/ci/screen-check`, and the released 0.2.9 wrote it first. C++
tests have the list and the panels (`test_screens.cpp`, `test_linux_screens.cpp`). Fixed
are:

* All: a menu, a popup or a tooltip near the edge of a screen came up on the one beside
  it, away from the mouse; and a tooltip could stay when its stack had gone.
* Linux: the main screen was the leftmost one, whatever the user had chosen;
  `desktopChanged` never came; and a modal stack could open half on one screen and half
  on another.
* Windows: a stack with a `maxWidth` became smaller than that when a person maximized it
  on a screen that scales.

**Left as they were:** `the windowBoundingRect` stays what it is when the screens change,
as the dictionary says, and so does a stack on a screen that is taken away, where the
system does not move it.

**The controls that the system draws** are done ([#NNN](https://github.com/oxt-beyond/beyond-experimental-dev/pull/NNN) of the development repository): the themes, which have GTK, Windows' visual style and AppKit draw buttons, fields, scrollbars, tabs and menus.

| Part | Where | What was done |
| --- | --- | --- |
| What all looks share | `theme-geometry.cpp` | Where the arrows, the track and the thumb of a scrollbar or a slider are, and how much of a progress bar is done, is written once, for both directions. GTK's theme, that of Windows and the looks that the engine draws itself each had it twice. |
| Linux | `lnx-theme-widgets.cpp`, `lnx-theme-draw.cpp`, `lnx-theme-pictures.h`, `lnx-appearance.cpp` | Moved out of `lnxgtktheme.cpp`: what GTK is asked for, the drawing, the pictures that are kept, and whether the desktop is light or dark. |
| Windows | `w32-theme-classes.cpp`, `w32-theme-parts.cpp`, `w32-theme-dark.cpp`, `w32-theme-menus.cpp` | Moved out of `w32theme.cpp`: the classes of the visual style, their parts and states, the dark appearance, and menus. The names of the parts are those of Windows' own header. |
| macOS | `mac-theme-draw.mm` | Moved out of `osxtheme.mm`. All that AppKit draws goes through one function, and what is drawn is one plain record in place of HITheme's own for each kind of control. |

`w32theme.cpp`, `lnxgtktheme.cpp` and `osxtheme.mm` still say which controls the theme has
and how large their parts are.

**The tests** compare two engines (`tools/ci/theme_check.py`), because what a system draws
is another thing on each computer. It shows twelve cards with every kind of control in
every state, in each `lookAndFeel` and with several themes of GTK, moves the mouse over
them, presses them and gives them the keyboard. It compares the pictures pixel by pixel,
what is printed, the sizes and colors that a script reads, and what a click does at each
place of a scrollbar. C++ tests have the geometry (`test_theme_geometry.cpp`), the parts
and states (`test_linux_theme.cpp`, `test_w32_theme.cpp`), and what the Mac draws
(`test_mac_theme.cpp`). Fixed are:

* All: a progress bar that does not begin at 0, or goes from high to low, was full too
  early or never; the thumb of a scrollbar from high to low was past its end, too short
  or missing; and the part of a scrollbar that was lit was not always the one under the
  mouse.
* Linux: the thumb of a slider with a small range was as long as the slider; that of a
  standing scrollbar was gone while `the proportionalThumbs` was false; and the gap below
  the chosen tab could stay below another one.
* macOS: one wrong line made a zero of each length that AppKit was given. So every thumb
  was as short as can be, groups had no frame, and the field with the focus had no ring.
  LiveCode 9.6.3 had all three, drawn by HITheme.
* The engine's own looks: a standing progress bar was full as soon as there was anything
  to show.

**Left as they were**, because scripts may count on them, or because they do no harm:

* On macOS each progress bar and each default button has a timer that ends a `wait for
  messages`, 30 and 12 times a second. It was for controls that moved before OS X 10.10.
  Nothing is drawn for it any more.
* A tabbed button without a chosen tab has no box in a system's look.
* A tab on Linux is drawn one pixel lower than its picture.

**The pictures that scripts take of the screen** are done ([#NNN](https://github.com/oxt-beyond/beyond-experimental-dev/pull/NNN) of the development repository): `import snapshot` and `export snapshot` of an area, of a window, and of what a user draws. (Those of a control or a stack are drawn by the engine itself, and are another matter.)

| Part | Where | What was done |
| --- | --- | --- |
| Drawing an area | `areachoice.cpp` | What the button, the mouse and Escape do to the area is written once for Linux and Windows, and knows nothing of either. |
| Linux | `lnx-snapshot.cpp` | Moved out of `lnxdcs.cpp`, and taken apart: the user's area, a window's, the image of either. The X server of a Wayland session has no picture of its screen: there it is put together from those of the windows. |
| Windows | `w32-snapshot.cpp` | Moved out of `w32dcs.cpp`, and taken apart in the same way. The six variables of the file are gone. |
| macOS | `mac-snapshot.mm` | It had a file of its own. The window in which the user draws knows itself what has been drawn, in place of variables of the file. |

**The tests** (`tools/ci/snapshot_check.py`, 40 kinds of pictures) paint two stacks so
that every pixel tells which one it is, and look for each pixel of the picture. The
second program of the windows draws the areas, presses Escape, and closes a stack
meanwhile. What comes is in `tools/ci/snapshot-check`, and the released 0.2.10 wrote it
first. On Linux it is done without a window manager, with openbox, and in a Wayland
session as GNOME has it (mutter without a screen, and Xwayland). C++ tests have the drawing (`test_area_choice.cpp`). Every picture that a script
takes without asking the user is what it was. Fixed are:

* Linux: Escape gave a picture of the whole screen; so did a button that was still down;
  and what came for the stacks while the user drew was thrown away. In a Wayland session
  every picture was black, and so was `the mouseColor`.
* Windows: each picture took the keyboard from the stack for a moment; a button that was
  still down could keep the program waiting for good; and a window that is not there gave
  a picture of another part of the screen.
* macOS: Escape did nothing; the area was another one when a screen lay left of the main
  one or below it; and a window that is not there left the picture undefined.

**Left as they were**, because scripts may count on them: a click without a drag gives a
picture of the whole main screen on macOS and of the window there on Linux, and an error
on Windows; and the picture of a hidden window is of what is to be seen in its place.
What other programs show in a Wayland session, and the desktop, came out black then: the
next part is about that.

**What the systems leave to the user to show** is done ([#NNN](https://github.com/oxt-beyond/beyond-experimental-dev/pull/NNN) of the development repository). In a Wayland session, and on macOS, a program has a picture of its own windows, and of what others show only when the user agrees.

| Part | Where | What was done |
| --- | --- | --- |
| What a script hears | `exec-interface.cpp`, `uidc.h` | `the result` is "screen not allowed" or "screen not available" when something is missing in a snapshot, and stays what it was when nothing is. There is always a picture, and never an error for this. |
| Linux | `lnx-portal.cpp` | The desktop's portal (`org.freedesktop.portal.Screenshot`, over GDBus) gives the picture and asks the user. It is asked only when a pixel of the area is not of a stack. |
| Linux | `lnx-snapshot.cpp` | The user draws the area in a window that covers the screen and can be seen through: X11 hears of the mouse only over windows of X11 programs there. |
| macOS | `mac-snapshot.mm` | macOS asked for leave at the first picture of the screen, even when nothing but stacks was in it. Now it does not ask for an area of stacks alone: that picture is made of the windows that a program sees anyway, by their numbers, and is the same, pixel for pixel. |
| macOS 27 | `mac-snapshot.mm` | Without the user's leave the desktop is gray there. So that is where a script is told. |

ScreenCaptureKit, Apple's new way to a picture of the screen, is not used. On macOS 15, 26
and 27 `CGWindowListCreateImage` gives the same picture, with the user's leave and without,
and does not need macOS 15.2. That was measured on 27 December 2026, with macOS 27.0.1.

In a Wayland session `the mouseColor` and the dropper never ask. The tests have a stand-in
for a desktop and its user (`tools/ci/desktop_stand_in.py`): it allows, refuses, does not
answer, or goes away while the user is asked. What it stands for was tried on real desktops:
GNOME 46, KDE Plasma 5.27 and Sway 1.9. On a Mac the check starts the engine once more as if
the user had allowed it nothing (`mac_peer.mm`).

**The backdrop** is done ([#NNN](https://github.com/oxt-beyond/beyond-experimental-dev/pull/NNN) of the development repository): the colour or the picture that `the backdrop` puts behind all stacks.

| Part | Where | What was done |
| --- | --- | --- |
| Linux | `lnx-backdrop.cpp` | Moved out of `lnxdcs.cpp`. |
| Windows | `w32-backdrop.cpp` | Moved out of `w32dcs.cpp` and `w32dcw32.cpp`. |
| macOS | `desktop-backdrop.cpp`, `mac-backdrop.mm` | Moved out of `desktop-dc.cpp`; what AppKit is asked for was moved out of `mac-core.mm`. |
| What nothing used | | A second kind of backdrop that hid the desktop for good, and its badge, are gone. Nothing asked for them. |

**The tests** came first: 23 scenarios of `tools/ci/window_check.py` have what a user and
a script do with it (clicks, keys, dialogs, palettes, other programs, full screen), and
seven of `tools/ci/screen_check.py` have a screen that gets another size, a second one
that comes or goes, and a panel that keeps an edge of the screen free. The released
0.2.10 wrote down what came before the repairs. Fixed are:

* Windows: the backdrop took the keyboard when it came, and what the user typed was lost;
  the right button was told as the middle one; a click on it took the keyboard from a
  dialog; and it was in the wrong place with a taskbar at the left or at the top.
* Linux: a picture or a pattern was see-through where the desktop has a compositor; with
  `the hideBackdrop` it never came back; it kept the size that the screens had when the
  app began; and Openbox put it in front of the stacks where there is a panel.
* macOS: `the hideBackdrop` did nothing, and the backdrop kept the size that the screen
  had when it came.

**Left as they were**: on Linux it covers all screens, and on Windows and macOS only the
main one; and with GNOME and Xfce a stack hears for a moment that it has lost the
keyboard when the backdrop comes.

**How windows are painted** is done ([#NNN](https://github.com/oxt-beyond/beyond-experimental-dev/pull/NNN) of the development repository), and Windows' light and dark appearance with it.

| Part | Where | What was done |
| --- | --- | --- |
| What a window is painted on | `stack-surface.cpp` | Windows, Linux and web pages each had a copy of the code that locks the pixels of a window, draws on a part of them and shows an image there. It is written once. What sets the pixels and shows them stays in `w32stack.cpp`, `lnxstack.cpp` and `em-surface.cpp`. macOS has surfaces of its own. |
| Who paints | `MCStackPaintedBy` in `stack-surface.h` | While a visual effect runs, its pictures are painted in place of the card. Each platform kept that in two variables of its own, for whatever stack was painted. It goes by the stack now. |
| Windows' appearance | `w32-appearance.cpp` | Moved out of `w32dcs.cpp`, `w32dc.cpp` and `w32dcw32.cpp`: the colours for light and dark, the title bars, and the user's change from one to the other. |
| What nothing used | | 30 functions of the screen's classes that nothing called, or that did nothing on any platform, are gone, with 26 variables that nothing read, and a visual effect that no engine had. |

**The tests**: `test_stack_surface.cpp` draws on a small surface and looks at its pixels.
The checks of the windows, the themes, the pictures of the screen and the backdrop, and
the drawing diff, give what they gave. Nothing changed for scripts.

**The sound of an audioClip** is done ([#NNN](https://github.com/oxt-beyond/beyond-experimental-dev/pull/NNN) of the development repository): the files that a clip comes from, and what plays it.

| Part | Where | What was done |
| --- | --- | --- |
| Reading sound files | `aclipimport.cpp` | Written anew: WAV, AIFF and AU. It knows nothing of a clip, and reads no byte that is not there, whatever the file says. |
| What plays a clip | `clipsound.h`, and `lnx-`, `w32-`, `mac-` and `em-clipsound` | A sound is an object that plays until it is deleted. Each system's way to do it was in between the lines of `aclip.cpp`, with its variables in the clip. |
| The form in which it is played | `MCClipFile` in `clipsound.cpp` | Each system changed the samples in the clip to what it wanted. They are copied, by the code that writes sound files. |
| EsounD | | Gone, with its header. It ended in 2009. Linux has PulseAudio, or PipeWire, which answers for it. |

**The tests** hear what is played (`tools/ci/sound_check.py`): 30 things that a script
does with tones, on a PulseAudio server whose sound goes nowhere, and how long, how high
and how loud each side is. The script tests of clips run once more with that server;
most of them had skipped themselves on every computer of the project. C++ tests
(`test_sound_files.cpp`) damage each kind of file at every length and in every number.
Fixed are:

* All systems: a damaged file, or one that was cut off, crashed the engine, and so did a
  long sound from a URL; AIFF sounds began four bytes early, so those of 24 bits were
  noise; a WAV file with an odd number of bytes before its sound was refused; the sound
  of a visual effect went on for ever after a `play` with `looping`; and a clip that had
  been played was saved in another form.
* Linux: `the playLoudness` did nothing, and sounds of 24 bits were silent.
* Windows: `the playLoudness` was 0 while a clip played.
* The Mac: `playStopped` never came for a clip. The engine asked for the message when
  the sound had finished, and then stopped the clip, which took back what was asked.

**Left as they were**: a clip has 16 bits for how many samples it has each second, so a
WAV file of 88,200 or more plays too slowly; and `the playLoudness` is the computer's own
on a Mac, one that Windows keeps for the program there, and the clips' alone on Linux and
in a web page.

**What a platform does of its own in files that all of them share** is done for the start of
an engine, for certificates and for the players of Linux ([#NNN](https://github.com/oxt-beyond/beyond-experimental-dev/pull/NNN) of the development repository).

| Part | Where | What was done |
| --- | --- | --- |
| The start of an engine on Windows | `mode_development_w32.cpp`, `mode_standalone_w32.cpp`, `mode_installer_w32.cpp` | Moved out of `mode_development.cpp`, `mode_standalone.cpp` and `mode_installer.cpp`. What was in all three is there once: `dskw32main.cpp` takes the console that a program was started from, and `w32-window.cpp` finds the window of a stack. |
| The program comes to the front | `MCUIDC::bringprogramtofront` | Asked of the class of the screen, by the IDE when it starts and when it starts again after an update. |
| The certificates that a system trusts | `w32-certificates.cpp`, `mac-certificates.cpp`, `mblandroidcertificates.cpp` | Moved out of `mcssl.cpp`. |
| Movies on Linux | `lnx-player.cpp` | Moved out of `player-legacy.cpp`: the player that has mplayer or GStreamer play, and the controller that the engine draws. |
| What nothing used | | Three hooks of the modes, and conversions of text for macOS and Windows. |

Of the 32 places where a shared file includes a platform's header, 20 are left. Those of the
fonts are gone since (below), and those of printing and of the sockets go with their own
sections; `prefix.h` holds what every file of a platform needs. Nothing changed for scripts.

**The list of fonts** is done ([#NNN](https://github.com/oxt-beyond/beyond-experimental-dev/pull/NNN) of the development repository). Each of the five systems had a class `MCFontlist` of its own, which kept the
fonts that were asked for and made them too, and four had the same chain of nodes for it.

| Part | Where | What was done |
| --- | --- | --- |
| Which fonts there are | `flst.cpp` | One list, for every system: a font is made once, and says what it was asked for with. |
| What a system does with fonts | `systemfonts.h`; `w32flst.cpp`, `osxflst.cpp`, `lnxflst.cpp`, `mblflst.cpp`, `em-fontlist.cpp` | A class each, which makes a font, unmakes it, and lists the names, sizes, styles and faces. The size 0, which only a widget can ask for, still finds what it did on each. |
| A font that was made | `MCFontStruct` in `sysdefs.h` | One structure instead of five. What libgraphics draws with it no longer depends on the system either (`graphics_util.h`). |
| The layout of text on Linux | `lnxtextlayout.cpp` | Moved out of `lnxflst.cpp`. |

**The tests** (`test_fontlist.cpp`, `tests/lcs/core/interface/font-lists`) ask the list with
fonts that only count, and the fonts of the system. Fixed are, with Android and in a web
page: a font with an encoding behind its name, as "Arial,Unicode" in a stack from before
LiveCode 7, lost the last letter of its name. In a web page the `fontSizes` were an error.

**No header includes itself through another one** any more. The last four did in pairs:
`edittool.h` and `graphic.h`, and `globdefs.h` and `sysdefs.h`, which both take the names of
the platforms from `platformdefs.h` now. And `sysdefs.h`, which every file has, no longer
includes GDK's headers on Linux: 11 of the 32 places where a shared file includes a platform's
header are left.

**Randomness, the environment and the locale** are done ([#16](https://github.com/oxt-beyond/beyond-experimental-dev/pull/16) of the development repository), and Windows' registry with them.

| Part | Where | What was done |
| --- | --- | --- |
| Random numbers | `randomnumbers.cpp` | They have an owner, and a test can make one for itself. The same seed gives the same numbers as before. |
| The environment | `dsklnxprocess.cpp`, `dskmacprocess.cpp`, `dskw32process.cpp` | Moved beside the programs that get it. |
| The formats of dates and times on Linux | `sysunxdatelocale.cpp` | Moved out of `sysunxdate.cpp`, and then written anew: it translates what the C library says into the engine's own notation. A test gives it any language. |
| Windows' registry | `dskw32registry.cpp` | Moved out of `dskw32.cpp`. |

**The tests** (`tests/lcs/core/math/random`, `tests/lcs/core/engine/environment`,
`tests/lcs/core/datetime/system-formats`, `tests/lcs/core/files/registry`) came first.
Fixed are:

* Linux: `the system time` had no AM or PM, and was empty in German, French and most
  other languages; `the system date` was "d.m.2026" in Czech and "d/m/26" in most
  languages of India.
* All: `convert` refused a time that ends in the user's own word for AM or PM; and the
  first encryption changed `the randomSeed`.
* Windows: `delete variable $NAME`, `queryRegistry()` for a value with no data and
  `setRegistry()` with the type "none" ended the engine; and `listRegistry()` gave a
  "?" for a letter that the computer's code page does not have.

**Left as they were:** `the long system date` keeps the English order on Linux, and
`the system time` follows the format that the user has set on Windows.

**Errors and diagnostics** are done ([#22](https://github.com/oxt-beyond/beyond-experimental-dev/pull/22) of the development repository): what becomes of an error that no script
caught, what a debugger is told, and what the engine itself says where there are no
windows.

| Part | Where | What was done |
| --- | --- | --- |
| Errors that no script caught | `uncaughterror.cpp` | `object.cpp`, `card.cpp` and `control.cpp` each decided who is told of one. It is one place now, and it forgets what was told, so that nothing of it is in the next error. |
| What the engine writes to the terminal | `diagnostics.cpp` | Written once, for the engine that cannot start, the script that does not compile and the line that failed. It was a `printf` in each place, in three encodings. |
| Why the engine cannot start | `X_get_startup_error` in `dskmain.cpp` | Each platform guessed it from the result; it is asked for now. |
| Whose script failed | `MCError` in `mcerror.cpp` | It knew the line only. It has the object that the line is in. |
| The debugger's messages | `debug.cpp` | What has failed is told once, and is not run again. |

**The tests** came first: how an engine starts and ends
(`tests/lcs/core/engine/lifecycle`, `messages`), the way of a message
(`message-path`), errors (`tests/lcs/core/execution/errors`), a debugger
(`debugger-messages`) and the terminal (`diagnostics`). Fixed are:

* All: something of an older error stood in the next one that a script got; an error
  in `idle`, `mouseWithin` or `mouseStillDown` brought a second, empty `errorDialog`;
  and `remove all scripts from front` ended the engine if there were none.
* With a debugger, as in the IDE from the start: a statement that failed was run
  again, with every handler that it calls, and the first `debugDo` after an error had
  no answer.
* Without windows: a script that does not compile was not told of; the line of an
  error stood beside the name of another object; what a script threw was not told;
  and letters beyond ASCII were lost.
* Linux: an engine that misses a library that it needs ended without a word.
* Windows: a wrong option made the engine read memory that it had freed.
* All: a handler that deletes the card, group, control or stack that the engine is
  busy with ended the engine in many cases (`deletion-in-messages`).

**Left as they were**, because scripts may count on them: a stack in use whose
handler ends the use of the stack after it gets that message a second time;
`start using stack "x"` takes a script that does not compile, and `start using "x"`
does not; an error in `releaseStack` is told to nobody; and a stack whose `startUp`
ends with `exit to top` stays open without the messages of opening.

### 2.6 C++17

The engine, its externals, its tools and the libraries in the repository are compiled
as C++17, on every platform
([#20](https://github.com/oxt-beyond/beyond-experimental-dev/pull/20) of the
development repository). They were C++11 on macOS, Linux, Android and the web, and
C++14 on Windows, which is what Visual Studio takes when it is not told. CEF's part
of the build stays C++20, as CEF asks. Each platform's settings (`config/`) name the
standard once, and `test_cxx_standard.py` reads what every project gets of it, in
every configuration.

No line of the engine had to change for the compilers to take it. But a newer
standard also changes what some lines do, without a word from the compiler, and that
is what was looked for:

* **The order in which a line is worked out.** Since C++17 the right side of an
  assignment comes before the left, and what a call is made on before what it is
  given; until then that was the compiler's choice. What each compiler makes of every
  source was compared in both standards: Clang (macOS, Android and the web) already
  worked in that order, in all of 149,000 functions; GCC (Linux) in 119,000 functions
  and Visual C++ in 123,000, for 64-bit and for 32-bit, did some lines the other way
  round. Each of those was read, and in none does one side change what the other one
  uses.
* **Libraries that stay in memory.** GCC marks a class's shared data in a C++17
  library so that the system never lets go of the library: a database driver was
  still there after its last connection was closed. `-fno-gnu-unique` keeps that as
  it was, and `test_libraries_unload.py` holds it.
* **Another function of the same name.** With Visual C++, C++17's own headers bring
  the `float` versions of functions such as `floor` and `sqrt` along, which eight
  lines of the drawing code now use. What those lines work out is the same.
* **The last digit of a number.** An ARM processor can multiply and add in one step,
  which rounds once instead of twice, and 32-bit Linux calculates with more digits
  than a number keeps. Where that happens is up to the compiler, so the instructions
  that calculate were compared too, in 60,000 functions for each of the two. The
  engine's are the same in both standards.
* **How much of the stack a function takes,** which is what the `recursionLimit`
  counts. Where a call is given a structure by value and works out another argument
  with a call of its own, C++17's order has Visual C++ keep a copy of the structure in
  the calling function. In 32-bit engines for Windows, handlers that call each other
  without end stopped 1 to 7% sooner in 20 of 74 ways to do so. The functions that are
  on the stack there now work such an argument out first, and handlers go as deep as
  before. `recursion-depth.livecodescript` holds 40 of those ways, where it had 28.

What scripts could notice was compared in builds that differ in nothing but the
standard, on Windows in 64-bit and in 32-bit:

| What | Linux | Windows |
| --- | --- | --- |
| The engine tests, and the tests of 2012 | The same results, in all 388 of those | The same results, in 188 of those |
| Old stacks | The same objects, properties and scripts in 235 stack files | The same |
| Drawing | Every pixel and every measurement the same | The same |
| Numbers, at their limits | 29,750 results the same, to the last digit | The same |
| 368,000 lines of script, right and wrong ones, compiled | The same errors | The same errors |
| 94,700 values of the wrong kind, for properties, functions and commands | The same answers | The same answers |
| How deep handlers can call each other | The same, or a little deeper | **Less deep in 32-bit**; fixed |
| Externals and database drivers, old ones and those of either build in the other | Load and work the same | Load and work the same |
| Standalones, made by either engine from either runtime | Work | Work |
| What the programs and libraries export | None of about 65,000 names is gone | None of about 10,400 names is gone |
| Speed | The same, or a little faster | The same |

A dozen of the wrong values get another answer from one run to the next, in both
builds.

### 2.7 The state that all of the engine shares

`globals.h` declared 306 variables that any part of the engine could change. They get
owners by what they are for, those that the fewest files use first. 269 are done, in
[#36](https://github.com/oxt-beyond/beyond-experimental-dev/pull/36) of the development
repository:

| Part | Where | What was done |
| --- | --- | --- |
| What one file used | 53 variables, in that file | Moved into it. What nothing changes is a constant, and what nothing reads is gone. |
| What scripts set | 80 variables, in `exec-interface2.cpp`, `exec-files.cpp`, `exec-multimedia.cpp`, `exec-network.cpp`, `exec-datetime.cpp` and `exec-legacy.cpp` | The functions of a property keep its setting, in small structures that say what each of them begins as (`interface-settings.h`, `pointer-settings.h`, `files-settings.h`, `multimedia-settings.h`, `network-settings.h`). The rest of the engine can only read them. |
| How deep handlers can call each other | `callstack.cpp`; `em-callstack.cpp` in a web page | Five variables, and the arithmetic that three files did with them. |
| The visual effects that wait for the screen | `visual.cpp` | A change of the card and `unlock screen` ask for them. |
| What the IDE listens to | `object.cpp`, `internal_development.cpp`, `dispatch.cpp` | Kept where it is told from. |
| Others that two files shared | the files that scripts have open in `exec-files.cpp`, the locks of the clipboard, the magnified image, what is asked of the screen at the start, and what Linux finds in its libraries | Kept where they are made, and asked for there. |
| How scripts are read, and what stops one | `exec-engine.cpp`, `engine-settings.h` | Five variables. The keys that stop a script had a copy of the rule in five places, which is one function. |
| The scripts in front and at the back, and the stacks in use | `messagepath.cpp` | Four variables, with what puts a message through them, which was in eight files. The lists hold weak references. |
| The cursors | `cursors.cpp` | Nine variables. One function picks between the watch, a script's cursor and the stack's own. |
| The mouse, the last click and the modifier keys | `inputstate.cpp` | Nine variables. Each platform's events write them, and everything else asks. |
| The menu bars, their lock and the `menuObject` | `menustate.cpp` | Four variables. |
| A drag and drop | `dragdrop.cpp` | Nine variables. |
| The clipboards | `clipboard.cpp` | Three variables: what is copied, selected and dragged. |
| The chosen tool, and the image that is painted in | `toolstate.cpp`, `image.cpp` | Five variables. What an unfinished drawing keeps belongs to the picture now, which had been one set for all of them. |
| The field that is selected, clicked and found | `field.cpp` | Three variables that only the fields set. |
| The template objects | `templateobjects.cpp` | Twelve variables that 27 files read. |
| The recent cards, and those that `push card` puts aside | `cardlst.cpp` | Three variables. |
| The look, the system's colors and the patterns | `mctheme.cpp`, `interface-settings.h`, `imagelist.cpp` | Ten variables. The screens and the themes say what the system's colors are. |
| What the engine is told as it starts, and what is taken from scripts | `startup.cpp`, `securemode.cpp` | Eight variables: the engine's path, the stacks on the command line, whether there are windows, and the `secureMode`. |
| Links, the `windowBoundingRect` and hidden images | `exec-interface2.cpp`, `interface-settings.h` | Three settings of scripts. |
| The locks of the screen, and how many waits go on | `redraw.cpp`, `uidc.cpp` | Three variables, with whether the application is in front. |
| What is known while a stack is saved or read | `mcio.cpp`, `group.cpp` | Three variables: whose characters a file has, how far its groups are scrolled, and the ungrouped groups. |
| What the last URL gave, and what is to be done after a statement | `exec-network.cpp`, `actions.h` | Two variables. |
| How the engine ends | `exec-engine.cpp`, `engine-settings.h` | Two variables: that it is to end, and with which status. One function ends what runs, which six places wrote out. |
| The clip that plays, and the players | `aclip.cpp`, `player.cpp` | Two variables, and the stack that hears of a clip's end. Three files had a copy of the list of the players. |

**The tests** came first: for each setting what it is at the start, what a script reads
back after it set it, and what is refused (`kept-settings`, `interface-settings`,
`tool-settings`, `paint-tools`, `pointer-settings`, `file-settings`,
`record-settings`, `network-settings`, `stack-limits`, `visual-effects`, `magnify` and
others in `tests/lcs/core`). A C++ test (`test_settings_at_start.cpp`) starts the
engine twice in one process, as Android does with an app that is opened again: each
setting begins as it did the first time. The faults that the tests showed are fixed:

* All: the `editScripts`, the `colorWorld`, the `allowKeyInField`, the
  `allowFieldRedraw`, the `remapColor`, the `lockColorMap` and the `privateColors` were
  an error since LiveCode 7; the cursor set to an image without a picture, and drawing
  in an image that is magnified without the IDE's Magnify palette, ended the engine;
  and a `closeStack` handler that asked for the `iconMenu` while an engine without
  windows quit read memory that had been freed.
* In a web page, handlers that call each other without end closed the page. They get
  the error that they get everywhere.
* Linux: a stack that a script made, sized and opened in one go often had another size
  or place, as window managers do what they are asked some time later
  (`tools/ci/stack_rect_check.py`).
* Windows and macOS: many pieces put after a long text took seconds, as the whole text
  was copied for nearly every one. On all, a piece that there was no memory for was left
  out without a word.

What the engine does with its mouse, menus, drags, clipboards, tools, fields and
template objects had tests of its own first (`script-settings`, `message-path`, `cursor`,
`mouse-and-keys`, `menus`, `drag-settings`, `clipboards`, `choose-tool`,
`image-editing`, `field-in-use`, `template-objects`, `recent-cards`, `shared-groups` and
others), about 1,900 pictures that the paint tools make, compared point by point, and
thousands of random runs that make, move, group, share, edit and delete. What they showed ended the engine
or lost something, each time because the variable outlived what it named:

* Painting: `undo`, polygons, and what is pasted or cropped, after the image was saved,
  copied, changed or left.
* A drag, a `find`, a menu or a `send` whose handler deletes what it is about.
* Groups that several cards have, when one of the cards ungroups, deletes or edits them.
* Template objects and audio clips where an object on a card is needed.

The rest changed nothing that a script gets. Its tests (`look-and-feel`,
`start-options`, `link-settings`, `window-bounds`, `buffer-hidden-images`, `lock-screen`,
`url-response`, `quit`, `playing-clips`, and more in `stack-formats` and `clipboards`)
pass on the engine before it as well, but for one: a stack that was deleted after the clip
that had played for it ended the engine as the next clip began.

**Next** are the 37 that are left: what is selected and undone; then the stacks and the
last errors; and at the end the dispatcher and the screen, which 70 and 156 files use.

### 2.8 Dates outside the project

| What | When | What it means here |
| --- | --- | --- |
| GTK 2 leaves Debian | Debian 14, expected in the middle of 2027 | Section 2.4 |
| GitHub's last Intel Mac runner, `macos-15-intel` | Autumn 2027 ([GitHub](https://github.blog/changelog/2025-09-19-github-actions-macos-13-runner-image-is-closing-down/)) | The Intel half of the Mac app would be built and tested on Apple Silicon only, through Rosetta, or on a Mac of our own |
| Microsoft's support of the Visual Studio 2022 compiler ends | [13 January 2032](https://learn.microsoft.com/en-us/lifecycle/faq/visual-c-faq) | The same move again, with the checks of section 2.3 already there |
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

* `engine/src` has about 512,000 lines of C++, headers and Objective-C++ (504,000
  in September): 487 `.cpp`, 26 `.mm` and 276 `.h` files, nearly all in one
  folder.
* `globals.h` declares 37 variables, 306 before section 2.7. `MCscreen` is used by
  156 files, `MCdefaultstackptr` by 79, `MCdispatcher` by 70. `test_engine_map.py`
  refuses a new one.
* 27 files that every platform shares include a header of one platform, and four
  headers include themselves through others. New ones are refused too.
* `exec.h` is 4,582 lines. Execution is spread across `exec.cpp`, `exec-*.cpp`,
  commands, functions, expressions, dispatch and object code. File names do not
  make a reliable boundary.
* The largest files are `module-canvas.cpp` (7,196 lines), `object.cpp` (6,600)
  and `dskmac.cpp` (5,068).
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
| **Language:** parsing, chunks, coercion, numbers, dates, Unicode, error text and order, the message path, `the result` | About 3,730 tests on every build; the 2012 engine tests (`exec` suite) on Linux and Windows; on Linux the first also run on the newest release, and are compared | |
| **Stacks:** file versions, round trips, IDs, custom properties, scripts, damaged files | `stack_compat.py` reads old stacks with the newest release and the build and saves them in every format, on Linux and Windows, and the files must be the same; the 32-bit builds are compared with LiveCode 9.6.3 so. The older engine makes some of those stacks itself, with every property of every kind of object. The same stack is saved in each format, and its objects are copied and pasted, in `stack-objects` and `clipboard-objects`; `stack-first-formats`, `stack-formats`, `stack-labels` and `damaged-stacks` tests; fuzzing every night | |
| **Drawing and text measurement** | The drawing diff against the newest release on Linux, Windows, macOS, the web and Android; on the first three it prints each card to a PDF too | |
| **Externals and extensions:** the external interface, xTalk Builder bindings, exported names, structure layout, who frees what | The extensions' own tests; every bundled library is loaded and called; the xTalk Suite's checks; the exported names compared with the newest release's on every platform; on Windows, Linux and macOS, externals and database drivers of 2021 (32-bit) and of the first OXT-Beyond for the system (64-bit) loaded and used in every build | |
| **Products:** IDE, standalone, server and installer start, stop, and find their files | Smoke, standalone, server and installer checks on each platform | |
| **Windows:** 10 and later, 64-bit for the IDE and 32-bit standalones too; paths, registry, processes, DPI, input, clipboard | Engine tests on both, window, dark mode and browser checks; the file tests, with long, network and device paths; what comes out of a printer compared with the newest release's, and print jobs and both print dialogs tried | |
| **macOS:** 11 and later, Apple Silicon and Intel | Engine tests, window, drawing and menu checks on both; the file tests, with aliases and resource forks, and Carbon's answers compared with the new ones; print jobs, what a printer is given and told, and both print dialogs tried | |
| **Linux:** glibc 2.31 and later, x86-64 and arm64, 32-bit standalones too | Engine tests on all three; desktop, browser and printing checks; all of them on the GTK 3 build too | A release that both downloads were tried in (section 2.4) |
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
* **Done:** what the engine and its libraries export, compared with the newest
  release in every build (`binary_compare.py`): Windows and Linux, 32-bit too, and
  both kinds of Mac. A name may go only with a reason, in `removed-exports.txt`.
* **Dropped:** an owner for each part of the engine. The project is too small for
  that to mean anything. Decision records in a folder of their own: decisions go
  in the pull request and, when they last, in this document.

### Phase 1: make the safety net executable

* **Done:** the script, xTalk Builder, compiler and parser suites on every
  desktop build, with lists of known failures (empty but for one test on 32-bit
  Linux); the 2012 engine tests on Linux and Windows, those that fail on a list,
  each group with its reason; the C++ tests on all three platforms
  (#158); smoke tests of every package; the newest release and the build compared
  (engine tests, old stacks, drawing, databases; old stacks and drawing on Windows
  too); old externals in the Windows, Linux and Mac builds; a trace of any crash in a
  test; symbols kept for each build; AddressSanitizer and fuzzing every night, Valgrind
  on each Linux build; a release only after
  all three platforms' tests.
* **Done last** (section 2.5): tests of how an engine starts and ends, and of the
  message path when scripts fail.

### Phase 2: seams, without changing behavior

One capability at a time: tests first, then the interface, then a stand-in for
tests, then the callers.

1. clocks and timers: `MCClock` (#160), and random numbers: `MCRandomNumbers` (section
   2.5);
2. files and folders: `MCSystemInterface`, which was there, and its tests (section
   2.1);
3. processes and shell commands: the same interface, and their tests (section 2.5);
4. sockets: their list and what watches them (section 2.5);
5. environment and locale: the same interface, and their tests (section 2.5);
6. diagnostics and error reporting: errors that no script caught, and what the
   engine writes to the terminal, each in one place, and their tests (section 2.5).

No service locator. The code that needs something is given that, and no more.
`MCUIDC` holding the clock is the pattern: the owner has it, a test sets another,
and nothing else sees a difference.

*Finished when* representative tests run with time and files that a test
controls, and no platform header shows through the new interfaces.

### Phase 3: take the platform code apart

`dskw32.cpp`, `dskmac.cpp` and `dsklnx.cpp` do the same job three times, in one
file each. Paths, files and folders are out of `dskw32.cpp` and `dsklnx.cpp`, the
calls that took Carbon's place are in `dskmacfiles.cpp` (section 2.1), and
processes, shell commands and the environment are out of all three, and the
registry out of `dskw32.cpp` (section 2.5). Sockets were in a file of their own,
which is taken apart, and what wakes the engine up has files of its own (section
2.5). So has what the clipboard and drag and drop make of files, pages and
pictures, and so have events and input, the windows of stacks, the computer's
screens, the controls that the system draws, the pictures that scripts take of the
screen, the backdrop, what a window is painted on, and what plays an audioClip.
Printing is next. In every platform, in this order: paths; files and folders;
processes, environment and shell (and Windows' registry); sockets and wake-up;
events, input and clipboard; windows, scaling, theme, graphics and printing.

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

Under way: 269 of the 306 variables are done (section 2.7). They are sorted into
constants, services of the process, state of the engine, of an execution, of the user
interface, caches, and what is not needed, and done one group at a time from those
the fewest files use. Each group gets an owner object, a start, an end, and the thread
it belongs to. Old names may forward to it while callers move.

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
  * **Done:** tests of everything that a stack file holds (section 5, "Stacks"), in
    every format that is read or written. They found thirteen old faults, in LiveCode
    9.6.3 too, of which twelve are fixed (oxt-beyond/beyond-experimental-dev#28). The other
    one stays, because scripts can depend on it: a scrollbar with a `numberFormat` or a
    `startValue` and no `endValue` goes to 0 when it comes from a file. Two ways in which
    a damaged stack crashed the engine came up with them, and are gone too.
  * **Done:** tests of how a field lays out and draws its text
    (`tests/lcs/core/field/layout-after-edits`). After edits by chance, of 52 kinds,
    every line and letter is where a field that is laid out from nothing has it, and
    the window shows what it shows when all of it is drawn again. A check of the Linux
    builds does the same with the system's keys (`tools/ci/field_keys_check.py`). They
    found 27 old faults, nearly all in LiveCode 9.6.3 too, and all are fixed
    (oxt-beyond/beyond-experimental-dev#36): a field took too little of its text to be
    changed, or a crash or a hang came of it. Left as they are: the dots of
    `showLines` start anew where a part of a line is drawn again, and the box around
    found text stays at its place in the text when what is before it changes.
  * **Done:** tests of how objects are painted when a script sets their properties
    (`tests/lcs/core/interface/shown-at-once`). Every property that can be set, of 23
    kinds of objects, is given its values from a list
    (`tests/lcs-input-files/object-settings.txt`), and a check keeps that list whole
    (`test_object_settings.py`). The window must show what it shows when all of it is
    drawn again, and when the card is opened again. They found twelve old faults, all in
    LiveCode 9.6.3 too, and all are fixed (oxt-beyond/beyond-experimental-dev#36). Left as
    it is: a group without `lockLoc` takes the size of what is in it only when it is opened
    again, as scripts would get another `rect` otherwise. The screen is read on Linux only
    so far. **Next:** the same with `acceleratedRendering`, where moved objects leave traces.
* Drawing goes through libgraphics already. The Skia under it is of December 2016
  (about milestone 57), and **stays**. Milestone 147, of early 2026, was tried on
  Linux with a port of libgraphics:
  * Layout: all 1,541 measurements of the drawing diff are the same. On Android and
    the web, where Skia measures the text too, that was not tried.
  * Look: 177 of its 191 cards have other pixels, text by 1 of 255, smooth edges
    mostly by 3 to 40 and gradients by 1 to 5. Nobody sees that without magnifying
    it, but every snapshot would differ.
  * Speed, in milliseconds a card, ours against the new one made with clang and with
    GCC 13: text 3.5, 3.9 and 4.6; smooth ovals 12.7, 13.6 and 15.2; rectangles 17.9,
    19.3 and 31.3; linear gradients 4.1, 16.5 and 54.7. The engine is as large as before.
  * Compilers: it needs C++20, and is only fast with clang, which would be a second
    compiler on Windows and for the oldest Linux.

  So it would cost the exact look and the speed of gradients, and give nothing that a
  stack shows. Ours is fuzzed every night, and repaired here. A new one is worth
  another look when it brings something that stacks need (another kind of colour font,
  drawing on the graphics card), behind a switch of its own.
* **Done:** PCRE 8.45, the last release of PCRE 1, is replaced by PCRE2 10.49, in a
  mode that gives `matchText`, `matchChunk`, `replaceText` and `filter` the same
  answers (`thirdparty/libpcre2/ORIGIN`).
* **Done:** libffi 3.2.1 of 2014, with which xTalk Builder code calls other
  libraries, is replaced by 3.8.3, the same on every platform
  (`thirdparty/libffi/ORIGIN`).
* **Done:** cairo 1.15.2, a snapshot of 2015 with links and bookmarks added, which writes
  the PDFs of `open printing to pdf`, is replaced by 1.18.6, with pages that look the
  same (`thirdparty/libcairo/ORIGIN`).

### Phase 7: build system and compilers

* **Done:** gyp runs on Python 3, and `gyp_compare.py` proves that a change to it
  changes no project. The Windows compiler is Visual Studio 2022's (section 2.3).
  The engine and its libraries are C++17 on every platform (section 2.6), and CEF's
  code is C++20.
* **Not now:** C++20 for the engine. The compiler of the oldest Linux that it is
  built on, GCC 9, has only a part of it.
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

* Domain code includes no `w32*`, `dsk*`, Cocoa, Android or Emscripten header (11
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
| Old stacks and drawing, compared with the newest release | yes (Linux, Windows, web) | yes | yes |
| Old stacks, compared with LiveCode 9.6.3 | yes (32-bit Linux and Windows) | yes | yes |
| Package, smoke, standalone, server, browser checks | yes | yes | yes |
| Android engine and builder | when it is touched | | |
| AddressSanitizer, fuzzing | libFoundation when it is touched | yes | |
| Exported names compared; old externals | yes | yes | yes |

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
| When does GTK 3 become Linux's default? | When a release has offered both downloads and nothing serious has turned up by the next one; the GTK 2 one stays available (section 2.4) |

Still open:

1. What happens to the Intel Mac tests after autumn 2027 (section 2.8).
2. Whether more than one engine in a process is a goal. Phase 4 does not need it.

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
