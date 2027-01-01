# Building OXT-Beyond

This guide builds OXT-Beyond for 64-bit Windows (x86_64) from source,
packages it and makes its installer, using the same tools and commands
as the project's CI build. OXT-Beyond is also built, packaged and
released for macOS (one universal app for Apple Silicon and Intel) and
Linux (x86-64 and arm64), by their CI workflows; [Building on Linux](#12-building-on-linux)
and [Building on macOS](#13-building-on-macos) describe what those
workflows do, and [Making a release](#10-making-a-release) how one tag
releases all three. Every package also has the web engine, which runs
the HTML5 standalones that the IDE makes; it is built on Linux, and
[Building the web engine](#14-building-the-web-engine) describes it.
The upstream LiveCode instructions for other platforms are still in
`docs/development/`, but they are not maintained for this project.
How the engine's source is put together, and where to look for what,
is in the [guide to the untangled engine](docs/development/engine-guide.md).

The engine is built with Visual Studio 2022's C++ compiler (toolset
v143), and so are the prebuilt third-party libraries it links. A few
steps of the build are Unix scripts, which run in Cygwin. Packaging
needs Python 3, and the installer needs Inno Setup 6.

What you get from the build is a `win-x86_64-bin` folder with the
engines, externals and tools, and an IDE you can run straight from your
clone. The files in it are still named after LiveCode
(`LiveCode-Community.exe`). Packaging turns them, the IDE and the
standalone runtimes for other platforms into OXT-Beyond's installed
layout, with the development engine renamed `OXT-Beyond.exe`, and from
that the portable zip and the installer.

Contents:

1. [Quick reference](#1-quick-reference)
2. [Install the tools](#2-install-the-tools)
3. [Get the source](#3-get-the-source)
4. [Configure](#4-configure)
5. [Build](#5-build)
6. [Prebuilt libraries](#6-prebuilt-libraries)
7. [Run, check and package the result](#7-run-check-and-package-the-result)
8. [Troubleshooting](#8-troubleshooting)
9. [Continuous integration](#9-continuous-integration)
10. [Making a release](#10-making-a-release)
11. [Working on the IDE](#11-working-on-the-ide)
12. [Building on Linux](#12-building-on-linux)
13. [Building on macOS](#13-building-on-macos)
14. [Building the web engine](#14-building-the-web-engine)
15. [Building the Android engine](#15-building-the-android-engine)

## 1. Quick reference

Once the tools in section 2 are installed, a build is (in `cmd.exe`):

```bat
git clone --recurse-submodules https://github.com/SethMorrowSoftware/OpenXTalk-Beyond.git C:\src\OpenXTalk-Beyond
cd /d C:\src\OpenXTalk-Beyond
powershell -ExecutionPolicy Bypass -File prebuilt\build-libraries-windows.ps1
python config.py --platform win-x86_64
cd build-win-x86_64
cmd /c ..\make.cmd
cd ..
win-x86_64-bin\LiveCode-Community.exe
```

and, to make the packages and the installer (section 7; this needs
Python 3, Inno Setup 6 and, for the documentation, WSL):

```bat
wsl bash tools/ci/build_docs.sh /tmp/oxt-docs
powershell -ExecutionPolicy Bypass -File tools\ci\package-windows.ps1
powershell -ExecutionPolicy Bypass -File tools\ci\build-installer.ps1
```

The second line builds the prebuilt third-party libraries (OpenSSL,
curl, ICU and those of `thirdparty/`) once, in about 40 minutes (section
6); later builds reuse them.

Allow several gigabytes of disk space. On an existing tree the clone
(files and Git history) took about 0.8 GB, the prebuilt archives
0.3 GB, the unpacked prebuilt libraries 1.5 GB, the build folder 3.5 GB
and `win-x86_64-bin` 0.5 GB; building the prebuilt libraries needs a few
GB more in `prebuilt\build\windows`, which you can delete afterwards.
Packaging needs about 1 GB more for `dist\stage`, 0.2 GB for the
downloaded runtimes and about 0.6 GB for the zips, plus the installer.

A first build compiles everything, one project at a time, and takes a
long while. Later builds only rebuild what changed.

## 2. Install the tools

| Tool | Version | Where |
| --- | --- | --- |
| Visual Studio 2022 (Build Tools or any edition) | with its C++ build tools (v143), ATL, MFC and a Windows 10/11 SDK | default location |
| Python | 3.8 or later, 64-bit | default location, on `PATH` as `python` |
| Strawberry Perl | any recent 64-bit release | default location, on `PATH` |
| Git for Windows | any recent release | default location |
| Cygwin | 64-bit, with flex, bison, make and a few other packages | `C:\cygwin64`, **not** on `PATH` |
| NASM (for the prebuilt libraries) | any recent release | `C:\Program Files\NASM` or on `PATH` |
| CMake (for the prebuilt libraries) | 3.20 or later | on `PATH`, or Visual Studio's "C++ CMake tools for Windows" |
| Python 3 (for packaging) | 3.8 or later | any; found as `py -3`, `python3` or `python` |
| Inno Setup (for the installer) | 6.3 or later | default location |

You do not need the Microsoft Speech SDK 5.1 that the old upstream
instructions mention, or the QuickTime SDK that `config.py` looks for.
The old instructions also asked for the Windows 8.1 SDK, and the only
earlier build of this code that is known to work (OpenXTalk Lite's) did
compile against the Windows 8.1 SDK headers. This guide and CI use
Windows SDK 10.0.17763.0 instead, and CI builds every release with it;
no other Windows 10/11 SDK is known to give a complete build
(10.0.22621.0 fails). If you get compile errors in Windows SDK headers,
see [Troubleshooting](#8-troubleshooting).

### 2.1 Visual Studio 2022

Everything is compiled with Visual Studio 2022's own C++ toolset, `v143`:
the generated projects name it (`config/win32.gypi`), and the prebuilt
libraries are built with it. Everything is compiled as C++17
(`/std:c++17`), as on the other platforms, but for the five projects that
compile CEF 156's headers, which need C++20 (`/std:c++20`): revBrowser
(`external-revbrowser`), `libbrowser-cef` (`libbrowser-cef.dll`), the
helpers `libbrowser-cefprocess` and `revbrowser-cefprocess`, and CEF's
wrapper library (`libcef_library_wrapper`). You need these components:

| Component ID | What it is |
| --- | --- |
| `Microsoft.VisualStudio.Component.VC.Tools.x86.x64` | MSVC x64/x86 build tools (v143): the compiler, MSBuild and `vcvarsall.bat` |
| `Microsoft.VisualStudio.Component.VC.ATL` | ATL (the engine and revBrowser use ATL) |
| `Microsoft.VisualStudio.Component.VC.ATLMFC` | MFC (revBrowser's resource file includes `afxres.h`) |
| `Microsoft.VisualStudio.Component.Windows10SDK.17763` | Windows SDK 10.0.17763.0 |

Another Windows 10 or 11 SDK can be selected instead with
`WINSDK_VERSION` ([section 5](#5-build)), but CI builds only with
10.0.17763.0. It is the SDK that every release has been built with, and
the C library in it is linked into the programs, so another one is a
change to test on its own. It is also one that scripts notice. Where a
number ends half-way between two texts, the library of SDK 10.0.19041.0
and later writes the even digit
([Microsoft's note](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/printf-printf-l-wprintf-wprintf-l)):
in an engine built with 10.0.26100.0, `format("%.0f", 2.5)` gave 2 and
`5 / 128` gave 0.039062, where LiveCode 9.6.3 and CI's builds give 3 and
0.039063. With `legacy_stdio_float_rounding.obj` linked in they gave 3 and
0.039063 again, but `round(2147483649, 2)` was still 2147483648.999999.
The engine tests hold both (`tests/lcs/core/strings/format.livecodescript`).

Until December 2026 the engine and the libraries were built with Visual
Studio 2017's compiler (toolset v141, which Visual Studio 2022 has as an
option), and only the CEF projects with v143. The v141 components, if
you have them, are no longer used. Archives of the prebuilt libraries
that are named `v141` are not found any more: build them again
([section 6](#6-prebuilt-libraries)).

**A newer Visual Studio** (2026) has another compiler of its own. It can
build this with Visual Studio 2022's added to it, as the components
`Microsoft.VisualStudio.Component.VC.14.44.17.14.x86.x64`,
`Microsoft.VisualStudio.Component.VC.14.44.17.14.ATL` and
`Microsoft.VisualStudio.Component.VC.14.44.17.14.MFC`. `make.cmd` looks
for it there, but CI does not test that.

**New install of the Build Tools.** Download
[`vs_BuildTools.exe`](https://aka.ms/vs/17/release/vs_BuildTools.exe)
and run, from a command prompt in the download folder:

```bat
vs_BuildTools.exe --passive --wait --norestart ^
  --add Microsoft.VisualStudio.Workload.VCTools ^
  --add Microsoft.VisualStudio.Component.VC.Tools.x86.x64 ^
  --add Microsoft.VisualStudio.Component.VC.ATL ^
  --add Microsoft.VisualStudio.Component.VC.ATLMFC ^
  --add Microsoft.VisualStudio.Component.Windows10SDK.17763
```

**Existing Visual Studio 2022.** Add the components to it. Change
`--installPath` to your installation (for example
`C:\Program Files\Microsoft Visual Studio\2022\Community`):

```bat
"C:\Program Files (x86)\Microsoft Visual Studio\Installer\vs_installer.exe" modify ^
  --installPath "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools" ^
  --add Microsoft.VisualStudio.Component.VC.Tools.x86.x64 ^
  --add Microsoft.VisualStudio.Component.VC.ATL ^
  --add Microsoft.VisualStudio.Component.VC.ATLMFC ^
  --add Microsoft.VisualStudio.Component.Windows10SDK.17763 ^
  --passive --norestart
```

You can also tick the same items in the Visual Studio Installer under
*Modify > Individual components*: "MSVC v143 - VS 2022 C++ x64/x86 build
tools (Latest)", "C++ ATL for latest v143 build tools (x86 & x64)", "C++
MFC for latest v143 build tools (x86 & x64)" and "Windows 10 SDK
(10.0.17763.0)". The CI build uses
[`tools/ci/install-vs-components.ps1`](tools/ci/install-vs-components.ps1),
which you can also run from an elevated PowerShell prompt: it looks what
is there and adds what is missing. Add `-VerifyOnly` to check an
installation without changing it.

Microsoft documents the component IDs in
[Visual Studio Build Tools component directory](https://learn.microsoft.com/en-us/visualstudio/install/workload-component-id-vs-build-tools?view=vs-2022)
and the installer options in
[Use command-line parameters to install Visual Studio](https://learn.microsoft.com/en-us/visualstudio/install/use-command-line-parameters-to-install-visual-studio?view=vs-2022).

### 2.2 Python 3

`config.py` and the bundled copy of gyp need Python 3.8 or later. Install
a current 64-bit Python 3 from
[python.org](https://www.python.org/downloads/windows/) and let the
installer put it on `PATH`, so that `python` runs it: one build step
(`util/remove_matching.py`) runs `python` too.

Until December 2026 they needed Python 2.7 in `C:\Python27`. The gyp
they run was moved to Python 3 from the work
[HyperXTalk](https://github.com/emily-elizabeth/HyperXTalk) did on the
same copy of gyp (see
[THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md#code-adapted-from-hyperxtalk));
a `C:\Python27` left from then is no longer used and can be removed.

### 2.3 Strawberry Perl

Several build steps run `perl` through `cmd.exe` and need a native
Windows Perl. Install [Strawberry Perl](https://strawberryperl.com/)
(64-bit); its installer adds it to `PATH`. Check in a new command
prompt:

```bat
perl -e "print $^O"
```

This must print `MSWin32`. If it prints `cygwin` or `msys`, another Perl
(for example the one inside Git for Windows or Cygwin) comes first on
`PATH`; move Strawberry Perl ahead of it.

### 2.4 Git for Windows

Install [Git for Windows](https://gitforwindows.org/). Keep the default
choices, in particular:

- "Git from the command line and also from 3rd-party software" for
  `PATH`. Do not choose the option that also puts Git's Unix tools on
  `PATH`: Git's `usr\bin` contains its own `bash.exe`, `cygpath.exe` and
  `perl.exe`, which can be picked up instead of Cygwin's and Strawberry's.
- "Checkout Windows-style, commit Unix-style line endings"
  (`core.autocrlf=true`). This is the setup the existing builds used. See
  [line endings](#line-endings) below.

The build calls `git` while configuring, so Git has to be on `PATH`.

### 2.5 Cygwin

Several build steps (fetching the prebuilt libraries, flex and bison for
the xTalk Builder compiler, the time zone data) run as shell commands
through `util\invoke-unix.bat`, which needs Cygwin. Install the 64-bit
Cygwin into `C:\cygwin64` and do **not** add it to `PATH`.

Download [setup-x86_64.exe](https://cygwin.com/setup-x86_64.exe) and run:

```bat
setup-x86_64.exe -q -n -R C:\cygwin64 -l C:\cygwin64\packages ^
  -s https://mirrors.kernel.org/sourceware/cygwin/ ^
  -P flex,bison,m4,gawk,sed,grep,curl,tar,bzip2,make
```

`-q` runs unattended, `-n` skips the shortcuts, `-R` sets the install
folder, `-l` the package download folder, `-s` the download mirror (any
mirror from [cygwin.com/mirrors.html](https://cygwin.com/mirrors.html)
will do) and `-P` lists the extra packages. `bash`, `coreutils` and the
rest of the base system are always installed. See the
[Cygwin FAQ](https://cygwin.com/faq/faq.html#faq.setup.cli) for all
options. To add packages later, run the same command again.

`util\invoke-unix.bat` looks for Cygwin in this order: the folder in the
`CYGPATH` environment variable (the Cygwin root, for example
`set CYGPATH=D:\cygwin64`), then `C:\cygwin64`, then `C:\cygwin`, and
only then a `cygpath.exe` found on `PATH`. The Cygwin path must not
contain spaces.

Check:

```bat
C:\cygwin64\bin\flex.exe --version
C:\cygwin64\bin\bison.exe --version
```

### 2.6 Python 3 (for packaging)

The packaging tools in `tools/oxt/` are Python 3 scripts that use only
the standard library. Install a current Python 3 from
[python.org](https://www.python.org/downloads/windows/) (the installer's
`py` launcher is enough); it is the one `config.py` runs on (section
2.2). `tools\ci\package-windows.ps1` looks for
`py -3`, then `python3`, then a `python` that is Python 3.8 or later, or
uses the interpreter you give it with `-Python`. Packaging downloads the
[xTalk Suite extensions](#xtalk-suite-extensions) from `github.com` and
`raw.githubusercontent.com` unless they are in its cache.

### 2.7 Inno Setup 6 (for the installer)

The installer is compiled with Inno Setup 6.3 or later. Install it from
[jrsoftware.org](https://jrsoftware.org/isdl.php) into its default
folder, or with Chocolatey (`choco install innosetup`).
`tools\ci\build-installer.ps1` finds `ISCC.exe` there; if it cannot
find it, it tries to install Inno Setup with Chocolatey itself (see
[Installer](#installer)).

## 3. Get the source

Clone with Git, into a path **without spaces**:

```bat
git clone --recurse-submodules https://github.com/SethMorrowSoftware/OpenXTalk-Beyond.git C:\src\OpenXTalk-Beyond
```

- A "Download ZIP" of the repository will not configure: configuring
  runs `git rev-parse HEAD` to embed the source revision in the engine.
- The only submodule is `libcpptest/googletest`, used by the C++ unit
  tests. If you cloned without `--recurse-submodules`, run
  `git submodule update --init`.
- `ide/` (the IDE) and `thirdparty/` (third-party library sources) are
  ordinary folders in this repository, not submodules. `ide/` holds the
  OpenXTalk Lite 1.15 IDE with its history (see [HISTORY.md](HISTORY.md)).
- The longest path in `ide/` is 142 characters. If you clone into a deep
  folder and Git reports "Filename too long", enable long paths
  (`git config --global core.longpaths true`) or use a shorter folder.
- Paths with spaces break `util\invoke-unix.bat`, which passes the
  current folder to Cygwin unquoted.

## 4. Configure

Configuring runs gyp, which writes Visual Studio project files into
`build-win-x86_64\livecode\` (the solution is `livecode.sln`). In
`cmd.exe`:

```bat
cd /d C:\src\OpenXTalk-Beyond
python config.py --platform win-x86_64
```

`python` must be the Python 3 of section 2.2, which is also how CI runs
the build (one build step runs `python`).

Double-clicking `configure.bat` does the same thing interactively and
waits for a key press at the end. It uses the `python` on `PATH`; set
`PYTHON` to use another python.exe. It stops with an error if that is
not Python 3.8 or later.

Notes:

- The solution file says "Visual Studio 2015". That is expected: this
  old copy of gyp only knows project formats up to 2015. The projects
  themselves use the v143 toolset (section 2.1), and they build with
  Visual Studio 2022's MSBuild.
- Configuring also writes `debug_syms_inputs.txt` in the repository
  root (a list of the built programs, used by the debug-symbol build
  steps). The
  file came in with OpenXTalk Lite's changes and is tracked by Git. It
  normally comes out unchanged; if Git shows it as modified after
  configuring, restore it with `git checkout -- debug_syms_inputs.txt`
  rather than committing the change with unrelated work.
- Run `config.py` again after pulling changes to any `*.gyp` or
  `*.gypi` file. Never edit the generated files under
  `build-win-x86_64` by hand; they are overwritten.

## 5. Build

From the same command prompt:

```bat
cd build-win-x86_64
cmd /c ..\make.cmd
```

`make.cmd` finds Visual Studio, sets up the compiler environment with
`vcvarsall.bat x64`, and runs MSBuild on `livecode\livecode.sln` with
the `default` target. It ends with `exit`, which would close your
command prompt, so run it through `cmd /c` as shown.

MSBuild runs one project at a time (`/m:1`) and writes a full log to
`build-win-x86_64\msbuild.log`. When something fails, search that file
for `error`.

`make.cmd` reads these environment variables:

| Variable | Default | Meaning |
| --- | --- | --- |
| `BUILDTYPE` | `Release` | `Release` or `Debug`. |
| `BUILD_PLATFORM` | `win-x86_64` | `win-x86_64`, or `win-x86` for the 32-bit build (into `win-x86-bin`). That one is made for its standalone runtime, `Runtime\Windows\x86-32`, and is not packaged; build its prebuilt libraries first with `prebuilt\build-libraries-windows.ps1 -Arch x86`. |
| `VSINSTALLDIR` | found with `vswhere` | Visual Studio folder to use. Without it, `make.cmd` picks Visual Studio 2022 with its C++ build tools, then the newest installation of any version that has Visual Studio 2022's toolset added (section 2.1), then the newest with any C++ build tools. |
| `WINSDK_VERSION` | the SDK that `vcvarsall.bat` selected | Windows SDK version passed to MSBuild as `/p:WindowsTargetPlatformVersion`, for example `10.0.17763.0`. |
| `MSBUILD_EXTRA_ARGS` | empty | Extra arguments added to the end of the MSBuild command line, for example `/v:minimal`. |

For example, a Debug build against a particular SDK:

```bat
set BUILDTYPE=Debug
set WINSDK_VERSION=10.0.17763.0
cmd /c ..\make.cmd
```

`make.cmd` takes an optional MSBuild target as its first argument:

- no argument: the `default` target, which builds everything and copies
  the results into `win-x86_64-bin`;
- `check`: builds and runs the C++ unit tests (Google Test), as CI does
  after its build. It needs `git submodule update --init
  libcpptest/googletest` first. Each test program leaves a log,
  `test-<name>.log`, in `build-win-x86_64\livecode\Release`.

The intermediate files go to `build-win-x86_64\livecode\Release` (or
`Debug`). The finished files are copied to `win-x86_64-bin` in the
repository root, whichever build type you choose, so a Debug build
replaces the Release files there.

[`tools/ci/build-windows.ps1`](tools/ci/build-windows.ps1) runs the
configure and build steps with a checked tool setup (a Python 3.8 or
later first on `PATH`, a native Perl, Cygwin through `CYGPATH`, and no other
`cygpath.exe` on `PATH`). CI uses it, and you can too:

```bat
powershell -ExecutionPolicy Bypass -File tools\ci\build-windows.ps1
```

**Visual Studio IDE.** You can open `build-win-x86_64\livecode\livecode.sln`
in Visual Studio 2022 to read and debug the code. Building from inside
Visual Studio is not set up: the generated projects do not name a
Windows SDK, so MSBuild looks for the Windows 8.1 SDK and is expected to
fail with MSB8036. `make.cmd` passes the SDK version on the
command line, so build with it.

## 6. Prebuilt libraries

The engine links a set of third-party libraries that are not compiled
during the normal build. They come as prebuilt archives, one for each
library, architecture and configuration:

| Archive | Contents |
| --- | --- |
| `OpenSSL-3.5.9-...-PIC` | OpenSSL 3.5.9 (a long-term support release): libcrypto and libssl, static, with OpenSSL's legacy provider built in |
| `Curl-8.22.0-...-PIC` | libcurl 8.22.0, with OpenSSL (the server engine; on macOS the server engine uses the system's libcurl) |
| `ICU-78.3-...-1-PIC` | ICU 78.3, with its full data file, from which the build makes the cut-down copy the engines embed |
| `Thirdparty-e5e050573c...-PIC` | static libraries built from `thirdparty/` (cairo, libffi, giflib, libjpeg, libpng, zlib, libzip, PCRE2, Skia, libxml2, libxslt, MariaDB Connector/C, libpq, SQLite) |
| `CEF-156.0.26-...-g8ea0c73` | Chromium Embedded Framework 156 (Chromium 156.0.8078.88), for the browser widget and revBrowser on Windows (x86_64 and x86) and Linux x86_64 |

The versions are in `prebuilt/versions/`. Every platform builds
OpenSSL, curl, ICU and Thirdparty from source: Linux and macOS with
`prebuilt/build-libraries.sh` and `package-libs.sh` (see
[Building on Linux](#12-building-on-linux) and
[Building on macOS](#13-building-on-macos)), Windows with
`prebuilt\build-libraries-windows.ps1` (below). CEF is not compiled:
Windows and Linux x86_64 repackage Spotify's binary distribution of the
CEF version in `prebuilt/versions/cef*`, as LiveCode's scripts did,
downloaded from <https://cef-builds.spotifycdn.com> and checked against
the SHA-1 that Spotify publishes for the file, pinned in
[`prebuilt/cef-sha1sums`](prebuilt/cef-sha1sums)
(`prebuilt\build-libraries-windows.ps1 -Libraries CEF`,
`prebuilt/scripts/build-cef.sh`). macOS has no CEF, and neither has the
32-bit Linux build: CEF's 32-bit Linux builds ended with CEF 101. CI
builds the archives when their versions, scripts or sources change and
keeps them in its cache. Until OXT-Beyond 0.2.1-rc.2, Windows downloaded
LiveCode's archives of all five libraries (OpenSSL 1.1.1g, curl 7.51.0,
ICU 58.2, Thirdparty and CEF 74 for x86_64 only), mirrored in the
[`prebuilts-v1` release](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/releases/tag/prebuilts-v1),
which stays published for those versions; nothing is downloaded from it
now.

On Windows, `dbsqlite.dll` is compiled from the SQLite source in
`thirdparty/libsqlite` rather than linked from the Thirdparty archive,
as it was while that archive still held SQLite 3.34.0.

### Building them on Windows

```bat
powershell -ExecutionPolicy Bypass -File prebuilt\build-libraries-windows.ps1
```

builds OpenSSL, curl, ICU and Thirdparty for x86_64 Release, repackages
CEF, and writes their archives to `prebuilt\packaged`, where the build's
fetch step finds them. It takes about 40 minutes on a four-core machine. Besides
the tools of section 2 it needs:

- [NASM](https://www.nasm.us) (OpenSSL's assembler), in
  `C:\Program Files\NASM` or on `PATH`, for example from
  `choco install nasm`;
- CMake (for curl), which Visual Studio installs with its "C++ CMake
  tools for Windows" component, or any CMake on `PATH`;
- Cygwin's `make` (ICU's build runs under Cygwin with `cl`), which the
  package list of section 2.5 includes.

The compiler is MSVC v143 (14.30 to 14.44), the toolset the engine is
built with: a link cannot take static libraries made by a newer
compiler than its own. The script finds Visual Studio as `make.cmd` does
(or uses `VSINSTALLDIR`), calls `vcvarsall.bat` with the newest v143 it
has (`-vcvars_ver`) and the Windows SDK in `WINSDK_VERSION`, if set, and
checks that `cl.exe` is that one. OpenSSL is configured with
`no-shared no-module`, so that its static libraries take the C runtime
of whatever links them and the legacy provider (the older ciphers that
`encrypt` offers) is built in, and with a folder of the computer that it
runs on for its settings and certificates
(`C:\Program Files\Common Files\OXT-Beyond\SSL`); ICU is compiled with
`/std:c++17`, which ICU 75 and later need. Thirdparty is compiled by the
engine's own build files (`config.py` and the msbuild target
`thirdparty-prebuilts`, through `tools\ci\build-windows.ps1`), so it
also needs Python 3, and it uses the folder `build-win-x86_64`, which
the engine build then reuses.

Options: `-Libraries` (any of `OpenSSL`, `Curl`, `ICU`, `CEF`,
`Thirdparty`; curl needs the OpenSSL archive in the output folder
first, Thirdparty all four others), `-Arch x86`, `-Mode debug`
(CEF's debug libraries come from Spotify's standard distribution, the
release ones from its smaller "minimal" one), `-OutDir` (default
`prebuilt\packaged`), `-WorkDir` (downloads and build folders, default
`prebuilt\build\windows`), `-CygwinRoot`, `-VsInstallDir` and `-NoAsm`
(OpenSSL without NASM: slower, for trying things out only).

Instead of building them, you can take the archives a CI build made:
every run of the Build (Windows) workflow (see
[Continuous integration](#9-continuous-integration)) uploads them as the
artifact `prebuilt-libraries-win-x86_64` (Release, x86_64, CEF
included). Extract it into `prebuilt\packaged`.

**Debug builds need the debug archives.** Run the script with
`-Mode debug` as well, and set
`PREBUILT_WIN32_SUBPLATFORMS=v143_static_debug v143_static_release`
(below).

### Automatic fetch

The first build runs `prebuilt/fetch-libraries.sh` (through
`util\invoke-unix.bat` and Cygwin), which

1. copies each archive from `prebuilt\packaged` (or the folder in
   `PREBUILT_LOCAL_DIR`) into `prebuilt\fetched`; an archive that is not
   there would be downloaded from `PREBUILT_URL`, which has none of the
   current versions, so build them first;
2. checks downloads against [`prebuilt/SHA256SUMS`](prebuilt/SHA256SUMS);
   an archive copied from the local folder is checked too when it has an
   entry there, and is otherwise taken as built locally;
3. unpacks them into `prebuilt\unpacked`.

Later builds reuse what is there. All of these folders are ignored by
Git. An archive in `prebuilt\fetched` is not replaced by a newer one of
the same name in `prebuilt\packaged`: after rebuilding a library with
the same version, delete `prebuilt\fetched` and `prebuilt\unpacked`.

To fetch without building, run the script with Cygwin's bash:

```bat
C:\cygwin64\bin\bash.exe -lc "cd /cygdrive/c/src/OpenXTalk-Beyond/prebuilt && ./fetch-libraries.sh win32 x86_64"
```

### Settings

`fetch-libraries.sh` reads these optional environment variables. Set
them in the command prompt before running `make.cmd`; they are passed
through to the script.

| Variable | Meaning |
| --- | --- |
| `PREBUILT_LOCAL_DIR` | A folder that holds the `.tar.bz2` files; they are copied from there instead of downloaded. Default: `prebuilt\packaged`, if it exists. A Windows path such as `C:\prebuilts` is fine. |
| `PREBUILT_URL` | Where to download what is not in the local folder. Default: `https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/releases/download/prebuilts-v1`, which holds LiveCode's archives of the versions before 0.2.1-rc.3 only. |
| `PREBUILT_CACHE_DIR` | Download into this folder instead of `prebuilt\fetched`. |
| `PREBUILT_WIN32_LIBS` | Which libraries to fetch, for example `OpenSSL Curl`. Default: all five. |
| `PREBUILT_WIN32_SUBPLATFORMS` | Which variants to fetch. Default: `v143_static_release`; a Debug build needs `v143_static_debug v143_static_release`. |
| `PREBUILT_SKIP_VERIFY=1` | Do not check the SHA-256 sums. Only for testing new archives. |
| `PREBUILT_STRICT=1` | Fail if a downloaded archive has no entry in `prebuilt/SHA256SUMS` (by default that is only a warning). CI sets it. |
| `PREBUILT_SKIP_FETCH=1` | Fetch nothing, because the libraries are already in `prebuilt/` (built there without packaging them, as `tools/ci/build-web.sh` does). |

### Offline use

Build the archives where you have internet access (the script
downloads the source releases and Spotify's CEF distribution), or take
them from a CI run, and copy them into `prebuilt\packaged` on the build
machine (or another folder named by `PREBUILT_LOCAL_DIR`).

### Changing the prebuilt libraries

To move a library to a newer release, change its file in
`prebuilt/versions/` (and the build scripts, if its build changed),
build, and run the tests. CI builds the new archives by itself, since
the versions and scripts are part of its cache keys. Update the
versions in [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) and
[SECURITY.md](SECURITY.md) with them.

For a new CEF version, also add the SHA-1 lines of its files to
`prebuilt/cef-sha1sums`, as Spotify's `index.json` lists them (Windows
64-bit and 32-bit, minimal and standard, and Linux 64-bit minimal): a
download whose SHA-1 is not listed there, or differs, stops the build.

## 7. Run, check and package the result

### Run the IDE from your clone

```bat
cd /d C:\src\OpenXTalk-Beyond
win-x86_64-bin\LiveCode-Community.exe
```

The development engine sees that it is running from a folder called
`win-x86_64-bin` and loads the IDE from the `ide` folder next to it. It
also uses `ide-support\`, `extensions\script-libraries\`, `docs\` and the
`*.lcb` files in `engine\src` and `libscript\src`, so run it from a
complete checkout. This is the *development layout*; see
[Development and installed layouts](#development-and-installed-layouts)
for how it differs from an installed OXT-Beyond.

The menubar window's title shows "OXT-Beyond" and the version in
`ide/.version`; the build number (*Preferences > Automatic Updates*) is
the placeholder `0` from `ide/.buildnumber`. The IDE uses the same
preference, cache and log folders as an installed OXT-Beyond
(`%APPDATA%\OXT-Beyond`, `%LOCALAPPDATA%\OXT-Beyond`).

Running the IDE from your clone writes files in it that Git ignores:
`ide/environment_log.txt` and, in
`ide/Documentation/html_viewer/resources/data`, LiveCode's Dictionary
and the guides, which the IDE in this layout generates from `docs/`
and `ide/Documentation/guides` when they are missing or out of date, as
LiveCode's did. The text dictionary (*Preferences > Dictionary*) has no
entries until you [generate the documentation](#documentation).

### Check the build

```bat
powershell -ExecutionPolicy Bypass -File tools\ci\verify-build.ps1
```

[`tools/ci/verify-build.ps1`](tools/ci/verify-build.ps1) checks that the
expected files exist, that `dbsqlite.dll` contains the `SQLITE_SOURCE_ID`
from `thirdparty/libsqlite/include/sqlite3.h` (SQLite 3.54.1), and that
`LiveCode-Community.exe` contains the version from the `version` file.
The same checks by hand:

```bat
findstr /M /C:"9.7.1-BeyondEngine" win-x86_64-bin\LiveCode-Community.exe
findstr /M /C:"2026-10-16 14:45:20" win-x86_64-bin\dbsqlite.dll
```

Each command prints the file name if the text is found. The first text
is `BUILD_SHORT_VERSION` from the `version` file; the second is the date
and time that start `SQLITE_SOURCE_ID` in
`thirdparty/libsqlite/include/sqlite3.h`. After a version or SQLite
update, take them from there.

### Smoke test

```bat
powershell -ExecutionPolicy Bypass -File tools\ci\smoke-test.ps1
```

[`tools/ci/smoke-test.ps1`](tools/ci/smoke-test.ps1) starts the
development engine without a user interface (`-ui`) and runs
[`tools/ci/smoke-test.livecodescript`](tools/ci/smoke-test.livecodescript).
It checks the script engine, Unicode handling (ICU), encryption (OpenSSL,
through `revsecurity.dll`), SQLite through revDB (the version must match
`thirdparty/libsqlite/include/sqlite3.h`; FTS5 and JSON must work and
R*Tree must be compiled in), revXML and revZip. In an installed layout
with the [xTalk Suite extensions](#xtalk-suite-extensions) it also loads
each of them as the IDE does and calls it (see there). It prints one
line per check and exits with the number of failed checks.

Without options it tests `win-x86_64-bin\LiveCode-Community.exe`. It can
also test the other layouts:

| Option | What is tested |
| --- | --- |
| `-Package dist\OXT-Beyond-<ver>-win-x86_64-portable.zip` | The zip is extracted to a temporary folder and its layout detected: the portable zip is an installed layout, so `OXT-Beyond.exe` in it is tested, with the externals in `Externals` and the database drivers in `Externals\Database Drivers`. A zip with a `win-x86_64-bin` folder is tested as a development layout. |
| `-InstallDir <folder>` | An installed OXT-Beyond, for example `-InstallDir "C:\Program Files\OXT-Beyond"`. |
| `-Exe <file name>` | An engine with another file name. |
| `-LogFile <file>` | Also writes the engine's output to a file. |

The smoke test does not open the IDE's windows; to check those, start
the IDE normally.

On Linux and macOS (and on Windows too) the same test runs through
[`tools/ci/run_livecode_check.py`](tools/ci/run_livecode_check.py) with
Python 3:

```sh
python3 tools/ci/run_livecode_check.py smoke --bin linux-x86_64-bin
python3 tools/ci/run_livecode_check.py smoke --install <staged OXT-Beyond-<ver> folder>
python3 tools/ci/run_livecode_check.py smoke --package OXT-Beyond-<ver>-linux-x86_64.tar.xz
```

It passes what differs between platforms to the script (the processor,
the externals' suffix `.dll`/`.so`/`.bundle`, and the code folders the
IDE maps for LCB libraries) and takes the extension libraries'
dependencies from
[`tools/ci/check_native_deps.py`](tools/ci/check_native_deps.py), which
reads ELF, Mach-O and PE files itself (no readelf, otool or dumpbin): a
library that needs something that is neither a system library nor next
to it (on Linux: next to it with a run path of `$ORIGIN` itself, not
`$ORIGIN/lib`; on macOS: `@loader_path`, and a `.bundle` or `.framework`
folder is checked through its Mach-O) fails. `--package` extracts to a neutral temporary folder,
keeping modes and symbolic links; an installed layout in a folder named
`_build` or `*-bin` is refused, because the engine would run the IDE of
the checkout (repository mode). No X display is needed: `-ui` starts no
user interface.

### Documentation

LiveCode's Dictionary, the guides and OpenXTalk Lite's text dictionary
(*Preferences > Dictionary*) are generated from their sources, the only
copies Git keeps: the `.lcdoc` files of `docs/dictionary` and
`docs/glossary` and mergJSON's (`mergjson/mergJSON.lcdoc`), the
documentation comments of the xTalk Builder modules in
`libscript/src` and `engine/src`, the guides in `docs/guides`
and `ide/Documentation/guides`, and the documentation of the extensions
that OXT-Beyond installs and of the IDE library. For the
[xTalk Suite extensions](#xtalk-suite-extensions) that documentation is
the doc comments of their sources at the pinned commits, which the
script fetches (the sources only, no native library) into the work
folder; LiveCode's Dictionary reads the same
comments from the installed sources when the IDE loads the extensions. A
member whose source has no doc comments simply has no entries.
[`tools/ci/build_docs.sh`](tools/ci/build_docs.sh) generates them into
`ide/Documentation/html_viewer/resources/data`, which Git ignores and
where `package.py` takes them from; packaging stops when they are
missing. Every CI build runs it (the Docs job, see
[Continuous integration](#9-continuous-integration)).

The script runs on Linux x86-64, and so in WSL on Windows. Install what
it needs once (in WSL with Ubuntu):

```sh
sudo apt-get install curl xz-utils zip python3 libglib2.0-0 libfontconfig1 libfreetype6
```

and run it from the checkout before you package, with a work folder on
the Linux side:

```bat
wsl bash tools/ci/build_docs.sh /tmp/oxt-docs
```

It downloads the Linux x86-64 engine of an OXT-Beyond release (about
110 MB; the version and its SHA-256 are at the top of the script),
keeps it in the work folder for the next run, and writes the
documentation in a minute or so. On Linux or macOS it can use
your own build instead, named as a second argument: a Linux build's
`linux-<arch>-bin`, or a macOS build's `_build/mac/Release`
(`tools/ci/build_docs.sh /tmp/oxt-docs _build/mac/Release`, tried on an
Apple Silicon Mac by bwmilby, 2026-12-08). The engine's `modules/lci` decides which xTalk Builder modules
are documented, so the docs of a new module of `libscript/src` or
`engine/src` need a newer pinned engine.

### Package

```bat
powershell -ExecutionPolicy Bypass -File tools\ci\package-windows.ps1
```

[`tools/ci/package-windows.ps1`](tools/ci/package-windows.ps1) needs
Python 3 (section 2.6) and the [documentation](#documentation). It runs
[`tools/oxt/package.py`](tools/oxt/package.py), which writes the
*installed layout*, the program folder that the portable zip contains
and the installer installs, to `dist\stage\OXT-Beyond-<ver>\`. Then it
writes to `dist\` (`<ver>` is the content of `ide/.version`, for example
`0.0.1`):

| File | Contents |
| --- | --- |
| `OXT-Beyond-<ver>-win-x86_64-portable.zip` | The staged program folder, under one top folder `OXT-Beyond-<ver>\`. |
| `OXT-Beyond-<ver>-win-x86_64-binaries.zip` | `win-x86_64-bin` without `.pdb` files, plus the licence files (`LICENSE`, `LICENSE-EXCEPTION.md`, `ADDITIONAL-TERMS.md`, `THIRD-PARTY-NOTICES.md` and `Open Source Licenses.txt`). Extracting it into the root of a source checkout gives the same layout as a build. |
| `OXT-Beyond-<ver>-win-x86_64-symbols.zip` | The `.pdb` debug symbols, under `win-x86_64-bin\`, plus the licence files. |
| `OXT-Beyond-<ver>-xtalk-sources.zip` | Only with `-XtalkSourcesZip` (CI sets it for release builds): every file the [xTalk Suite extensions](#xtalk-suite-extensions) pin, as packaging took them, with the manifest. |
| `SHA256SUMS` | Checksums of the zips. [`build-installer.ps1`](#installer) rewrites it when it adds the installer. |

CI then writes the server zip, `OXT-Beyond-<ver>-win-x86_64-server.zip`, with
[`tools/oxt/package_server.py`](tools/oxt/README.md#the-server-zip-package_serverpy)
(`python tools\oxt\package_server.py --platform win-x86_64 --bin win-x86_64-bin --out dist --sums`)
and checks it with `python tools\ci\server_check.py --zip <zip>`, which runs
its engine as a CGI program with pages that use what server scripts rely on.
The Linux and macOS jobs do the same for theirs; on Linux the check also
runs the pages through Apache.

Options: `-BuildNumber <n>`, `-AssetsCache <folder>`,
`-NoExternalAssets`, `-NoXtalkExtensions`, `-XtalkCache <folder>`,
`-XtalkSourcesZip` (see
[xTalk Suite extensions](#xtalk-suite-extensions)), `-OutDir <folder>` (default `dist`),
`-StageParent <folder>` (default `<OutDir>\stage`), `-BinDir <folder>`,
`-Python <path>` and `-CompressionLevel Optimal|Fastest|NoCompression`.
Existing files of the same names are replaced; other files in `dist`
are left alone.

`package.py` puts the staged folder together from:

- **the IDE**, assembled by `tools/oxt/layout.py` from `ide/Toolset`,
  `ide/Plugins`, `ide/Resources`, `ide/Documentation` (with the
  [documentation](#documentation) generated there), `ide/Extensions`,
  the files at the root of `ide/` (`about.dat`, `.version`, the licence
  texts and so on) and the eleven `ide-support` libraries, with LF line
  endings in text files whatever Git's `core.autocrlf` is;
- **the build output**, at the paths that
  [`Installer/package.txt`](Installer/package.txt) gives them on Windows
  x86-64: `OXT-Beyond.exe` (the development engine
  `LiveCode-Community.exe`, renamed), `revsecurity.dll` and
  `revpdfprinter.dll` at the root; `Externals\` (with `Externals.txt`),
  `Externals\Database Drivers\` (with `Database Drivers.txt`) and
  `Externals\CEF\`; `Toolchain\` with `lc-compile`, `lc-run`,
  `lc-compile-ffi-java` and the modules; `Runtime\Windows\x86-64\` with
  the standalone engine, its externals, support files and manifest
  templates; and `Extensions\` with the build's `packaged_extensions`
  and the extensions in `ide/Extensions`;
- **generated files**: `edition.txt` ("community"), `.buildnumber`, and
  two empty dictionary folders
  (`Documentation\html_viewer\resources\data\api\exports\{builder,datagrid}\plugins`)
  that Git cannot store;
- **the licence files** `LICENSE`, `LICENSE-EXCEPTION.md` and
  `THIRD-PARTY-NOTICES.md`, at the root;
- **the external assets**, see [below](#external-assets);
- **the xTalk Suite extensions** in `Extensions\`, fetched from their
  repositories at pinned commits and built with this build's
  `lc-compile`, see [below](#xtalk-suite-extensions);
- **the web runtime** in `Runtime\Emscripten\js\`, from which the IDE
  makes HTML5 standalones: the folder that `tools/ci/build-web.sh`
  writes (see [Building the web engine](#14-building-the-web-engine)),
  named by the environment variable `OXT_WEB_RUNTIME`. Without it the
  package has no web runtime, and the IDE offers no HTML5 standalones.

Some build outputs are deliberately not installed: the `.pdb` files,
LiveCode's own installer engine (`installer.exe`), the server engine and
its externals, and the `canvas` and `ini` library extensions, which
`Installer/package.txt` does not list.

The build number written into the packaged `.buildnumber` is
`-BuildNumber` (`--build-number` for `package.py`), else the environment
variable `OXT_BUILD_NUMBER`, else the current UTC time as
`YYYYMMDDHHMM`. `ide/.buildnumber` in the repository is only a
placeholder (`0`).

You can also run `package.py` directly:

```bat
python tools\oxt\package.py --repo . --bin win-x86_64-bin --out dist\stage
```

It takes `--build-number N`, `--assets-cache DIR`,
`--no-external-assets`, `--no-xtalk-extensions`,
`--xtalk-cache DIR`, `--offline` (use cached assets and extension files
only), `--eol lf|crlf|keep`, `--web-runtime DIR` (instead of
`OXT_WEB_RUNTIME`), `--summary-json FILE` and the comparison options
below.

**Comparing with OpenXTalk Lite 1.15.** The staged layout is meant to
contain every file of OpenXTalk Lite 1.15 that is not part of the IDE,
at the same path, apart from intended differences. To check:

```bat
python tools\oxt\package.py --repo . --bin win-x86_64-bin --out %TEMP%\oxtb-stage --compare "C:\path\to\OpenXTalk Lite" --report compare.tsv
```

`--compare` takes the extracted `openxtalk-lite-1.15-win-noinstaller.7z`
folder, or a TSV path list written by `layout.py classify`. It fails if
a file of 1.15 that is not part of the IDE is missing without a reason,
if a staged file that is not part of the IDE is not in 1.15 and is not
an intended addition, or if a file from an external asset is not
byte-identical to 1.15's (but see the runtime folders below). IDE
changes since 1.15 are listed but are not errors. The intended
differences are:

- `OpenXTalk-Lite.exe` is staged as `OXT-Beyond.exe`;
- `Ext\` (the mergExt externals) is not included (see
  [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md#files-openxtalk-lite-shipped-that-oxt-beyond-does-not)),
  and `Ext\mergJSON`, built from [`mergjson/`](mergjson/README.md), is
  added;
- ten `.lci` files in `Toolchain\modules\lci` are missing: interfaces of
  LiveCode commercial-edition modules that this repository does not
  have, and `com.livecode.commercial.license.lci`, which this build does
  not write;
- files `layout.py` classes "excluded" (Apple's Human Interface
  Guidelines PDF, `animationEngine6.zip`) or "junk"
  (`OpenXTalk Lite.lnk`, `test.db`, an empty
  `Toolset\palettes\dictionary\api.sqlite`, the unused
  `Toolset\palettes\standalone settings\mac-arm-deploy.oxtstack`) are not
  staged;
- the licence files, the runtimes asset's `PROVENANCE-*.md` and the
  xTalk Suite extensions (with `Extensions\XTALK-EXTENSIONS.txt`) are
  added;
- with a runtimes asset made from this repository's builds (any but
  `oxt-runtimes-1.15`), the runtime folders it replaces
  (`Runtime\Windows\x86-32`, `Runtime\Linux` and the time zone library's
  code and data) may differ from 1.15's, lack the shared libraries that
  1.15's Linux runtimes bundled in `lib\`, or have new files.
  `Runtime\Android`, carried over unchanged, is still compared byte for
  byte, but for the Java layer that the asset's record names
  (`java_layer`), which is built from this repository;
- with a web runtime, `Runtime\Emscripten\js` is this repository's web
  engine: files that the reference has there and it lacks are intended
  missing, and the files it adds are intended additions.

Build outputs are staged as this repository builds them, so some of
them differ from OpenXTalk Lite 1.15's binaries even where the paths
match; the report marks them "rebuilt".

### Linux package

The Linux x86-64 package is made on Linux (or in WSL, under a Linux path
such as `/tmp`, never `/mnt/c`: the tree needs Unix modes and links)
from the two tarballs the Linux workflow uploads,
`OXT-Beyond-linux-x86_64-bin.tar.xz` and
`OXT-Beyond-linux-x86_64-symbols.tar.xz` (see
[tools/oxt/README.md](tools/oxt/README.md) for the layout), once the
[documentation](#documentation) is generated:

```sh
python3 tools/oxt/package.py --platform linux-x86_64 \
    --bin-tar OXT-Beyond-linux-x86_64-bin.tar.xz --out /tmp/stage --summary-json /tmp/stage.json
python3 tools/oxt/package_dist.py --summary /tmp/stage.json \
    --bin-tar OXT-Beyond-linux-x86_64-bin.tar.xz \
    --symbols-tar OXT-Beyond-linux-x86_64-symbols.tar.xz --out dist
```

This writes `OXT-Beyond-<ver>-linux-x86_64.tar.xz` (the program folder
`OXT-Beyond-<ver>`), `-binaries.tar.xz` (`linux-x86_64-bin` without the
`.dbg` files, plus the licence files), `-symbols.tar.xz` (the `.dbg`
files, plus the licence files) and `SHA256SUMS`. Besides the engine (`OXT-Beyond`) and the IDE,
the folder has the launcher `oxt-beyond`, `install.sh`, `uninstall.sh`
and `linux/` (desktop entry, MIME types, icons and the library list the
launcher checks), from
[`Installer/linux`](Installer/linux). Test it extracted to a folder
whose path has no `_build` or `*-bin` in it:

```sh
python3 tools/ci/run_livecode_check.py smoke --package dist/OXT-Beyond-<ver>-linux-x86_64.tar.xz
python3 tools/ci/run_livecode_check.py compile --install <folder>/OXT-Beyond-<ver> --engine <folder>/OXT-Beyond-<ver>/oxt-beyond
python3 tools/ci/check_linux_libraries.py --root <folder>/OXT-Beyond-<ver> --repo .
python3 tools/ci/standalone_check.py --install <folder>/OXT-Beyond-<ver> --platform linux-x86_64
python3 tools/ci/test_linux_package.py --root <folder>/OXT-Beyond-<ver>
```

`check_linux_libraries.py` runs `ldd` over every x86-64 ELF file and
checks that the package's list (`linux/libraries.txt`, from
`Installer/linux/libraries.txt`) names every system library
the package needs; run it where that list's packages are installed.
`test_linux_package.py` tests the launcher with a stand-in engine and
runs `install.sh` and `uninstall.sh` in scratch home folders (it never
touches your own). The Linux workflow's package jobs for x86_64 and
arm64 do all of this on `ubuntu-24.04` and
`ubuntu-24.04-arm` (with `linux-arm64` in place of `linux-x86_64`; see
[Continuous integration](#9-continuous-integration)).

The package of [the GTK 3 build](#the-gtk-3-build) is made by the same
commands, `--platform linux-x86_64` among them, from that build's tarballs
(`OXT-Beyond-linux-x86_64-gtk3-bin.tar.xz` and
`-gtk3-symbols.tar.xz`). The tools see in the engine which GTK it uses, and
give the GTK 3 package names of its own: the files are
`OXT-Beyond-<ver>-linux-x86_64-gtk3.tar.xz` and so on, the program folder is
`OXT-Beyond-<ver>-gtk3`, and the launcher's list names GTK 3's libraries.

#### Linux AppImage

The same jobs then make the AppImage from the tested tar.xz, an extra
download beside it: `OXT-Beyond-<ver>-linux-<arch>.AppImage`, the
program folder unchanged as one file that runs where it is saved. It
needs `squashfs-tools` and `gpgv` (and `fuse3` to run it mounted):

```sh
python3 tools/oxt/package_appimage.py --platform linux-x86_64 \
    --package dist/OXT-Beyond-<ver>-linux-x86_64.tar.xz --out dist --sums
python3 tools/ci/appimage_check.py --appimage dist/OXT-Beyond-<ver>-linux-x86_64.AppImage \
    --install <folder>/OXT-Beyond-<ver> --fuse auto --smoke
```

Inside it, `AppRun` starts the program folder's own launcher
`oxt-beyond`, so the AppImage checks the system's libraries and chooses
the browser exactly as the tar.xz does; nothing of the build machine is
bundled. In front of the image is the AppImage project's static type 2
runtime (no libfuse2 needed), a tagged release pinned in
[`tools/oxt/appimage/type2-runtime.json`](tools/oxt/appimage/type2-runtime.json)
and checked against the project's signing key kept beside it; it is
downloaded once into `prebuilt/fetched-assets/appimage-runtime` (or
give `--runtime` and `--runtime-sig`). `appimage_check.py` compares the
image's program folder with the tar.xz's file for file, runs the
AppImage headless with `-ui` mounted (FUSE) and with
`APPIMAGE_EXTRACT_AND_RUN=1`, and with `--smoke` runs the smoke test
with the AppImage as the engine. CI also starts the IDE from it on a
screen (`OXT_IDE_START_COMMAND` for `tools/ci/linux_ide_start.sh`). The
image is read-only while it runs, as an install for all users is on
Windows. What was taken from HyperXTalk's AppImage, and what is done
differently, is in the module comment of `package_appimage.py`.

### macOS app

The universal macOS app is made on a Mac (the job "Package
mac-universal" uses `macos-15`) from the two builds the macOS workflow
uploads, `OXT-Beyond-mac-arm64-bin.tar.xz` and
`OXT-Beyond-mac-x86_64-bin.tar.xz`, each with its `-symbols.tar.xz`
extracted over it (all four unpack as `Release/`, so each architecture
goes into a folder of its own). Keep every path free of folders named
`_build` or `*-bin`, which put the engine into repository mode. With the
[documentation](#documentation) generated, the steps, as the job runs them (see
[tools/oxt/README.md](tools/oxt/README.md#universal-build-signing-and-disk-image-macos)):

```sh
python3 tools/ci/merge_universal.py --arm64 A/Release --x86_64 X/Release --out U/Release --report merge-report.tsv
python3 tools/ci/sign_mac_app.py U/Release
python3 tools/oxt/package.py --platform mac-universal --bin U/Release --out /tmp/stage --summary-json /tmp/stage.json
python3 tools/ci/sign_mac_app.py /tmp/stage/OXT-Beyond-<ver>/OXT-Beyond.app
python3 tools/ci/merge_universal.py --check /tmp/stage/OXT-Beyond-<ver>/OXT-Beyond.app
python3 tools/oxt/package_dist.py --summary /tmp/stage.json --bin U/Release --out dist --dmg
```

This joins the two builds with `lipo`, signs the result ad hoc, stages
`OXT-Beyond.app` (the engine in `Contents/MacOS`, everything else in
`Contents/Tools`), signs the app from the inside out, checks that every
Mach-O file of macOS code in it holds arm64 and x86_64, and writes
`OXT-Beyond-<ver>-mac-universal.dmg`, `-mac-universal.zip`,
`-mac-universal-binaries.tar.xz`, `-mac-universal-symbols.zip` and
`SHA256SUMS`, and checks that the zip holds the same signed app (a
pull request's adds `--dmg-fast`, an LZFSE image written in about 9
fewer of the job's 14 minutes; see
[tools/oxt/README.md](tools/oxt/README.md#distribution-archives-package_distpy)). The
test jobs download only the disk image (the artifact
`OXT-Beyond-mac-universal-dmg`), install the app from it into a
neutral folder on an Apple Silicon and an Intel runner and run:

```sh
codesign --verify --deep --strict --verbose=2 <folder>/OXT-Beyond.app
python3 tools/ci/run_livecode_check.py smoke --install <folder> --platform mac-universal
python3 tools/ci/check_native_deps.py --root <folder>/OXT-Beyond.app/Contents/Tools --platform mac --matrix mac-universal/extensions
python3 tools/ci/check_macho_floor.py <folder>/OXT-Beyond.app --matrix mac-universal --arch arm64
python3 tools/ci/run_livecode_check.py compile --install <folder> --platform mac-universal
python3 tools/ci/standalone_check.py --install <folder> --platform mac-universal
```

The two floor checks read the platform matrix,
[`tools/ci/platform-matrix.json`](tools/ci/platform-matrix.json): the
oldest system each part of a package must run on, as this file and
README.md state them (macOS 11 on Apple Silicon and Intel; the
bundled extensions' Intel slices 10.15; glibc 2.31 on Linux, with the
32-bit extension libraries' higher floors as named exceptions). Each
slice of a universal file is held to its own architecture's floor, and
the Linux package (Build (Linux), "Check the package against the
platform matrix") gets the same check over every ELF file it ships with
`check_elf_floor.py --matrix linux-<arch>`. A floor changes in the
matrix and README.md together; `tools/ci/tests/test_platform_matrix.py`
fails when README.md no longer states one.

Each platform's build also records where every binary of its package
came from, with
[`tools/ci/release_inventory.py`](tools/ci/release_inventory.py): path,
size, SHA-256, format, architectures, floors and origin (built from the
commit, the runtimes asset and the commit it was built from, the Android
runtime carried over from 1.15, an xTalk Suite library and whether it
is the pinned file, or CEF). The JSON is the artifact
`release-inventory-<platform>` of the run; it is not a release asset.
A binary of unknown origin is a warning (`--fail-on-unknown` makes it
an error).

`standalone_check.py` builds a Mac standalone from the packaged runtime
with the engine's deploy command, signs it as the IDE does and runs it
(see [Standalone check](#standalone-check)).

### External assets

External assets are files that the packages include but that this
repository neither builds nor keeps in Git, such as the standalone
runtimes for other platforms. They are listed in
[`tools/oxt/external-assets.json`](tools/oxt/external-assets.json). Each
asset is one zip archive with a fixed URL, size and SHA-256:

| Field | Meaning |
| --- | --- |
| `id` | A unique name, used in messages and reports. |
| `url` | HTTPS URL of the archive. |
| `sha256`, `size` | SHA-256 (lowercase hex) and size in bytes of the archive. |
| `kind` | `zip` (the only kind so far). |
| `strip` | Number of leading path components removed from every member of the archive. |
| `dest` | Folder, relative to the installed root, that the remaining paths go into (`""` for the root). |
| `rename` | Optional: members that go somewhere else, as `{"<path after strip>": "<path relative to dest>"}`. |
| `java_layer` | Optional, the runtimes asset only: the Android runtime's Java layer (`Runtime/Android/Classes`) when it was built from the commit `source` names rather than carried over. |
| `android_engine` | Optional, the runtimes asset only: the folder of OXT-Beyond's own Android engine (`Runtime/Android/Beyond`) when the asset carries it, built from the commit `source` names (see [Building the Android engine](#15-building-the-android-engine)). |
| `description`, `licence`, `source` | Text for people and reports. |

Today there is one asset, `oxt-runtimes-0.2.10`: the Windows (x86-64
and x86) and Linux (x86-64 and x86) runtimes and the time zone library's
code for them and its zoneinfo data, made from this repository's CI
builds, the Android runtime's Java layer (`Runtime/Android/Classes`)
built from the same commit, and OXT-Beyond's own Android engine
(`Runtime/Android/Beyond`) from that commit's "Android engine" run, with
the rest of the Android runtime and its
time zone library code carried over unchanged from the earlier asset
`oxt-runtimes-1.15` (OpenXTalk Lite 1.15's files). Its `PROVENANCE.md` (installed as
`PROVENANCE-oxt-runtimes-0.2.10.md`) names the commit and the CI
runs and lists every file; the 1.15 asset's provenance comes with it as
`PROVENANCE-oxt-runtimes-1.15.md`. It is published as the file
`oxt-runtimes-0.2.10.zip` of this repository's release
`runtimes-0.2.10`. Each package leaves out the part its own build
makes (the entry's `exclude`). The manifest names that release in this
repository, so a fork downloads it from here too. To package
without the external assets, for example while a new asset is not
published yet, use `-NoExternalAssets` (in CI, the `no_external_assets`
input or the `OXT_NO_EXTERNAL_ASSETS` variable; see
[Continuous integration](#9-continuous-integration)).

**Download cache.** The archives are downloaded into the folder given
with `-AssetsCache` (`--assets-cache`), else the environment variable
`OXT_ASSETS_CACHE`, else `prebuilt\fetched-assets` in the repository
(ignored by Git). An archive in the cache is used when its size and
SHA-256 match the manifest; otherwise it is downloaded again over HTTPS
(redirects followed, transient errors retried) to a temporary name and
moved into place once it has been verified. A download whose size or
SHA-256 does not match the manifest is an error and is not retried.
[`tools/oxt/fetch_assets.py`](tools/oxt/fetch_assets.py) does the same
without packaging:

```bat
python tools\oxt\fetch_assets.py --list
python tools\oxt\fetch_assets.py
```

It also takes `--assets-cache DIR`, `--offline` and `--id ID`. To
package on a computer without internet access, copy the archive (with
its file name from the URL) into the cache folder; with `--offline`,
`package.py` makes sure nothing is downloaded.
`-NoExternalAssets` (`--no-external-assets`) leaves the assets out
altogether; the IDE then offers no standalone targets for other
platforms.

**Making the runtimes asset.** Start the "Runtimes asset" workflow
([`.github/workflows/runtimes.yml`](.github/workflows/runtimes.yml)) by
hand with a label (the version whose packages will take the asset, for
example `0.2.1-rc.3`) and the ids of a "Build (Windows)" and a "Build
(Linux)" run of the same commit whose 32-bit and 64-bit builds passed,
and, to carry OXT-Beyond's own Android engine beside 9.6.3's, the id of
an "Android engine" run of that commit whose builds and emulator job
passed (`android-engine-run`; see
[Building the Android engine](#15-building-the-android-engine)).
It builds the Android runtime's Java layer from that commit and checks
it as the "Android Java layer" workflow checks a pull request's (see
[Android Java layer](#android-java-layer)), makes the archive with
[`tools/oxt/make_runtimes_asset.py --builds --android-classes`](tools/oxt/README.md#the-runtimes-asset),
shows the manifest entry in its summary and, with `publish` and a
commit on `main`, publishes the pre-release `runtimes-<label>`. Then pin
that entry in `tools/oxt/external-assets.json` in a pull request. Make
a new asset for every release whose engine or externals changed, so that
the other platforms' runtimes in the packages are those of the release
(step 1 of [Making a release](#10-making-a-release)).
[`tools/ci/runtimes_provenance.py`](tools/ci/runtimes_provenance.py)
lists the commits since the pinned asset's that change the engine's
source; the CI checks workflow shows the list in its summary with a
warning, and "Tag a release" runs it with `--fail-on-stale`, so a
release is not tagged until a current asset is pinned.

`oxt-runtimes-1.15` was made differently, from an extracted OpenXTalk
Lite release, taking only files that `layout.py` classes "external" (not
`Ext\`):

```bat
python tools\oxt\make_runtimes_asset.py "C:\path\to\OpenXTalk Lite" --out C:\tmp\oxt-asset --source-archive openxtalk-lite-1.15-win-noinstaller.7z --update-manifest
```

It writes `oxt-runtimes-<version>.zip` and a copy of its `PROVENANCE.md`
to the `--out` folder. With `--stock-setup <file>` (the `.setup.exe` of
LiveCode Community 9.6.3 for Windows) `PROVENANCE.md` also says which
files are identical to LiveCode's. The zip is reproducible (sorted
entries, file dates from the files), so the same folder and options
give the same SHA-256. `--update-manifest` writes the size and SHA-256
into `tools/oxt/external-assets.json`; commit that change.

**Publishing an asset** made by hand is a manual step for a maintainer
(the runtimes workflow does the same itself). Create a release with a
tag that does not start with `v` and attach the files; `PROVENANCE.md` is
too long for release notes, so attach it as a file:

```bat
gh release create runtimes-1.15 C:\tmp\oxt-asset\oxt-runtimes-1.15.zip C:\tmp\oxt-asset\PROVENANCE.md --prerelease --title "Standalone runtimes from OpenXTalk Lite 1.15" --notes "Prebuilt files used by tools/oxt/package.py. See PROVENANCE.md (also inside the zip)."
```

`--prerelease` keeps the release from becoming the repository's latest
release, because GitHub never treats a pre-release as the latest
release. OXT-Beyond's update check reads the latest release first; it
skips releases whose tag is not a version, but people browsing the
Releases page would see an asset release marked latest. Never replace
the file of a published asset: the manifest pins its SHA-256, and
packages made earlier must stay reproducible. To change
an asset, publish it under a new tag and add or update the manifest
entry.

**Adding an asset**: add an entry with the URL of the release archive,
its size and SHA-256, `strip` and `dest`, and its description, licence
and source; add the component to
[THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md); and check the staged
result. Extensions from the xTalk Suite are not assets; they have their
own manifest, described next.

### xTalk Suite extensions

OXT-Beyond ships the extensions of the
[xTalk Suite](https://github.com/SethMorrowSoftware/xtalk-suite) built
in (the [README](README.md#xtalk-suite-extensions) lists them, and
`python tools/oxt/xtalk_extensions.py list` prints them): xTalk Builder
libraries with native code, and xTalk Script libraries.
They are neither kept in this repository nor copied into it.
[`tools/oxt/xtalk-extensions.json`](tools/oxt/xtalk-extensions.json)
pins, for each member, the repository it is taken from at a commit: the
member's own repository (`SethMorrowSoftware/<repository>`) for the
first eight, and the suite's repository (`SethMorrowSoftware/xtalk-suite`,
with the member's files under its folder, such as `curlxt/`) for the
others. It lists the exact files taken, each with the SHA-256
and size of its Git blob, and
[`tools/oxt/xtalk_extensions.py`](tools/oxt/xtalk_extensions.py) fetches
and builds them. `package.py` runs it with the build it packages, so a
package always has the pinned versions, compiled by its own
`lc-compile`.

| Field | Meaning |
| --- | --- |
| `name`, `repository`, `commit` | The member, its `owner/repository` on GitHub and the full commit SHA-1. |
| `version`, `version_from` | The member's version, and where `pin` reads it: a file and a regular expression (the `.lcb` metadata, or a version constant of a script library). |
| `files` | Every file taken: its `path` in the repository, its `role` (`source`; `library` for the native libraries in `src/code/<platform-id>/` (`<member>/src/code/<platform-id>/` for a member taken from the suite's repository), every platform id the member builds for (the four Android ones among them); `code-manifest` for the member's `MANIFEST.sha256`; `licence`), the `sha256` and `size` of its Git blob and, for Windows libraries, `imports`, the DLLs it imports. A licence file may have a `name` to use in `licenses/`, `"extract": "leading-comment"` (only the comment at the top of the file is shipped: the RHash notice in SodiumXT's `sha3.c`, the trezor-crypto notices in CoinXT's `address.c` and `hasher.c`), or a `repository` and `commit` of its own (none has one now). |
| `extensions` | What is made from the files: `kind` (`lcb` or `lcs`), `id`, `folder` in `Extensions\`, the `main` file, `probe` and `expect` (an expression and a regular expression its value must match, for the smoke test) and, for script libraries, `stack`, `title`, `author` and `requires`. |

Line endings matter: the SHA-256 values are those of the files as Git
stores them (LF), which is what `raw.githubusercontent.com` serves. A
clone with `core.autocrlf=true` has other bytes in its working copy.

**What is built.** For each LCB library, `Extensions\<id>\` with the
`.lcb` source, `module.lcm` and `manifest.xml` from `lc-compile`,
`code\<platform-id>\<library>` for Windows x86-64 and x86, Linux x86-64,
x86 and arm64, macOS, and Android's `arm64-android`, `armv7-android`,
`x86_64-android` and `x86-android`: every one of them the member builds
for (the [README](README.md#xtalk-suite-extensions) says which has none
for Android or for the 32-bit systems)
(the IDE maps the one for its platform into `revLibraryMapping`, the
standalone builder copies the one for the target into a standalone, and
the Android builder packs each Android one into an app as
`lib/<abi>/lib<library>`), and `licenses\`. Every package carries the
Android libraries, since each desktop IDE builds Android apps; the
Android builder workflow builds an app with them, and with the script
libraries over them, for all four ABIs, and on its emulators runs each
extension's smoke test in it and then the suite's functional tests
(`tools/ci/android-xtalk-tests.livecodescript`: known answers through
SodiumXT and CoinXT, a Box2D and a Box3D world stepped, a scene drawn by
render3dxt from a model read from the app's folder, a sound mixed with
no device and read back from a WAV file, an Excel workbook written and
read back cell for cell, a WebP picture saved and read back from a file,
a QR code read out of a picture, an ENet connection, a WebRTC
data channel and a curl request, each between two ends
inside the one app, a torrent session that must start unpaused, listen
on every address the device has and seed a file the app wrote (the
session of a TorrentXT library built for an Android older than 7.0
starts paused on Android 11 and later, and that is a failure), and a
Nostr event signed and verified;
`android_check.py ide --probe xtalk`, `device --xtalk`). `lc-compile` runs in that
folder with relative paths, because `module.lcm` embeds the source path
as given; writes the module interface into a temporary folder
(`--interface`), never into `modules\lci` (which the build checks is
unchanged); and runs without `-Werror`, because Box2Dxt's module id
`org.openxtalk.box2dxt` has a digit in a namespace component, which is a
warning. For each script library, `Extensions\<stack>\` with
`<stack>.livecodescript`, `manifest.xml` and `licenses\`. The script is
the pinned file with a `script "<stack>"` first line where it has none
(OnionXT's two files and the Box2Dxt Kit, whose line numbers are then
one more than in their repositories) and an `extensionInitialize` /
`extensionFinalize` pair appended at the end: the IDE loads a script
library by sending it `extensionInitialize`, and without that handler it
would sit in memory without being in the message path. The stack name,
the file name and the folder are the same and contain no dots, because
the IDE loads a script library under the part of its file name before
the first dot. The stack names are the ones the members document, not
reverse-DNS ids such as `org.openxtalk.library.coinxt`: a script
library's extension id is its stack name, a standalone loads it under
that name, and the members' code and documentation use
`start using stack "coinxt"` and so on. The cost is that a user's own
copy of one of these files, opened by its path while the built-in copy
is loaded, clashes with it: the engine keeps one stack per name and
sends `reloadStack`, and the IDE's handler then asks what to do. For an
`.lce` installed during the session, the built-in stack stays in memory
after it is unloaded, so the user's copy takes over only after a
restart. The README tells users this. `manifest.xml` is written from
the JSON; `requires` makes the IDE load a script library after the
libraries it needs.
`Extensions\XTALK-EXTENSIONS.txt` lists every extension with its
repository and commit. The same pins and `lc-compile` give the same
files.

**No DLL that Windows lacks.** Every DLL that a Windows library imports
must be a Windows system DLL (`SYSTEM_DLLS` in
`tools/oxt/xtalk_extensions.py`) or another library of the same member for
the same platform, such as the `freetds.dll` beside `mssqlxt.dll`. The
tool refuses any other, when `pin` takes it and whenever the manifest is
read, and nothing copies a DLL in to help. So a library loads on a PC
that never had the Visual C++ Redistributable, in the IDE and in a
standalone, whichever system the standalone was built on. The rule is one
of licences too. Up to 0.2.10 `enetxt.dll` and `box2dxt.dll` imported the
Visual C++ runtime, and the Windows packages held Microsoft's DLLs for
them. Those are no part of Windows and their source is not to be had, so
the GPL does not let them go along with a program that is under it (the
FSF's [answer](https://www.gnu.org/licenses/gpl-faq.html#WindowsRuntimeAndGPL)
about the Visual C++ runtime). A member links the C and C++ runtime
statically instead (`/MT`).

**Checks.** [`tools/ci/check-extension-imports.ps1`](tools/ci/check-extension-imports.ps1)
`-Root <installed layout>` reads the import tables of every DLL in
`Extensions\*\code\*-win32` and fails if one imports a DLL that is
neither a Windows system DLL (KERNEL32, USER32, ADVAPI32, WS2_32, WINMM,
CRYPT32, bcrypt, IPHLPAPI, MSWSOCK, msvcrt, Secur32, SETUPAPI, ole32,
SHELL32, RstrtMgr, GDI32, OLEAUT32 and api-ms-win-crt-*: `SYSTEM_DLLS`) nor next to it;
loading the libraries
on a computer that has Visual Studio proves nothing. The [smoke test](#smoke-test) maps each LCB library's
`code\x86_64-win32` files in `revLibraryMapping` as the IDE does, loads
its `module.lcm`, checks the result and evaluates its probe
(`sxVersion()`, `btLastError()`, `enLibraryVersion()`,
`dcLibraryVersion()`, `b2Version()` = 4, `cxKeccak256Len()` = 32); starts
each script library with `start using` after the ones it requires,
evaluates its probe (`cxHexEncode(numToByte(0))` = `00`, `b2kVersion()`
= 4, `oxVersion()`, `nxVersion()`, `nxrVersion()` and so on) and checks
that `extensionInitialize` and `extensionFinalize` put it into the back
scripts and take it out; and fails for a library whose imports the check
above would reject. The [IDE compile check](#ide-compile-check)
compiles the script libraries with the rest of `Extensions`.

**Cache and offline use.** The files are downloaded from
`https://raw.githubusercontent.com/<repository>/<commit>/<path>` into
the folder given with `--xtalk-cache`, else `OXT_XTALK_CACHE`, else the
`xtalk` folder of the asset cache (`prebuilt\fetched-assets\xtalk` by
default), as `<repository>\<commit>\<path>`. A cached file is used when
its size and SHA-256 match the manifest and deleted when they do not;
downloads go through `fetch_assets.py` (HTTPS only, transient errors
retried, verified before they are moved into place). The native
libraries are also checked against the member's `MANIFEST.sha256`.
`--offline` never downloads; with a filled cache, packaging works without
internet access. CI caches the folder, keyed on the manifest.

**Keeping the pinned files with a release.** The pins are commits of the
members' branches, fetched live, so rebuilding an old release depends on
the member repositories keeping those commits (a rewritten history, or a
renamed or private repository, would break it). Release builds
therefore also publish `OXT-Beyond-<ver>-xtalk-sources.zip` with the
release, listed in its `SHA256SUMS` (the Windows job writes it, once for
all platforms, since every platform takes the same pinned files): every pinned file, in the cache layout
`<repository>\<commit>\<path>`, with a copy of `xtalk-extensions.json`.
`xtalk_extensions.py export` writes it (sorted entries and fixed dates,
so the same pins give the same zip), and `package-windows.ps1
-XtalkSourcesZip` runs that. To rebuild an old tag, extract that
release's zip into an empty folder and use the folder as the cache:
`-XtalkCache <folder>` for `package-windows.ps1`, `--xtalk-cache <folder>
--offline` for `package.py`, `--cache <folder> --offline` for
`xtalk_extensions.py`. The files are still checked against the manifest.
As with external assets, never delete or replace this file of a
published release.

```bat
python tools\oxt\xtalk_extensions.py list
python tools\oxt\xtalk_extensions.py fetch
python tools\oxt\xtalk_extensions.py build --bin win-x86_64-bin --out %TEMP%\xtalk
python tools\oxt\xtalk_extensions.py export --out %TEMP%\xtalk-sources.zip
```

`fetch` also takes `--cache DIR`, `--offline`, `--member NAME` and
`--platforms x86_64-win32,x86-win32`; `build` takes `--cache`,
`--offline`, `--platforms` and `--summary-json FILE`, and replaces only
the folders it made before; `export` takes `--cache` and `--offline`.

**Every extension of the suite.** OXT-Beyond offers all of them, and
[`tools/oxt/xtalk_suite.py`](tools/oxt/xtalk_suite.py) keeps it so. It
reads the suite's own tables at the head of its `main`
(`tools/member-registry.py` and `tools/build-lce-packages.py`; they are
read, never run) and compares them with the manifest here:

```bat
python tools\oxt\xtalk_suite.py status
python tools\oxt\xtalk_suite.py update
```

`status` names the extensions OXT-Beyond does not offer (and then fails)
and the members with newer files. `update` writes the missing ones into the
manifest, takes the newer files, and lists what a new member still needs
written about it. Three things keep the lists from falling behind again:

- a scheduled Claude Code task runs `update` once a day with the
  maintainer's GitHub access and, when the suite has something new, writes
  the words a new member needs and opens a pull request, merged like any
  other, after its checks;
- [`tag-release.yml`](.github/workflows/tag-release.yml) runs
  `status --members-only` before it tags, so no release leaves out an
  extension the suite has. To release without one on purpose, give the
  reason in `NOT_OFFERED` in the tool;
- `tools/ci/tests/test_xtalk_suite_lists.py` fails until every member of
  the manifest is in the README's table, in
  [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md), in the xTalk
  Assistant's guide and in the Components window (`MEMBER_ABOUT` in
  `tools/oxt/components.py`), and `test_pages_extensions.py` until it has
  its card on the website (`EXTENSIONS` in `tools/pages/build_pages.py`).

An extension whose libraries the suite has not built yet is named as
waiting, which is no failure. A library that the web engine links moves
with its member when both were pinned at the same commit. A new one is not
taken this way, because each needs a place in the engine
([the suite's libraries in the web IDE](#the-xtalk-suites-libraries-in-the-web-ide-experimental));
`status` names the ones the suite builds for the web that the engine does
not link.

**Taking newer versions.** The pins change only when somebody runs
`update` (above) or `pin` and the result is merged. `pin` takes one
member, or a commit that is not the newest:

```bat
python tools\oxt\xtalk_extensions.py pin
python tools\oxt\xtalk_extensions.py pin --member CoinXT
python tools\oxt\xtalk_extensions.py pin --member Box2Dxt --ref <branch, tag or commit of the default branch>
```

`pin` resolves the commit (the head of the default branch unless
`--ref` is given; with `git ls-remote`, else the GitHub API). A commit
given with `--ref` must be on the member's default branch, which `pin`
checks with one call of the GitHub compare API. For a SHA-1 this is not
negotiable: `raw.githubusercontent.com` serves the commits of every fork
and unmerged pull request under the member's name, and a SHA-1 alone
does not show whose commit it is. A branch or tag named with `--ref`
whose commit is not on the default branch is refused as well, because
the packages fetch the pinned files live and such a commit disappears
when its branch is deleted; `--allow-off-branch` pins it anyway. Then
`pin` downloads every listed file at that commit, and rewrites the
manifest with the commit, the version, each file's SHA-256 and size and
the Windows libraries' imports, keeping its order and layout. It stops if a
library's hash differs from the member's `MANIFEST.sha256`, if that file
lists a library the manifest does not take (a new platform, for
example: add it to `files`), if a Windows library imports a DLL that
Windows does not have, or if an LCB source declares another module
id or a script library another stack name than its extension entry.
Then review the diff, package and run the smoke test, update
[THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md#xtalk-suite-extensions)
if the components or licences changed, and commit. `xtalk_suite.py update`
adds a new extension, and the new files of one it added; another new file
is added to the manifest by hand, then `pin` fills in its hashes.

**Leaving them out.** `-NoXtalkExtensions` (or the environment variable
`NO_XTALK_EXTENSIONS=1`) for `package-windows.ps1`,
`--no-xtalk-extensions` for `package.py`, and in CI the workflow input
`no_xtalk_extensions` or the repository variable
`OXT_NO_XTALK_EXTENSIONS=1` (release builds always include them).

### IDE compile check

```bat
powershell -ExecutionPolicy Bypass -File tools\ci\ide-compile-check.ps1 -Root dist\stage\OXT-Beyond-<ver>
```

[`tools/ci/ide-compile-check.ps1`](tools/ci/ide-compile-check.ps1) runs
[`tools/ci/ide-compile-check.livecodescript`](tools/ci/ide-compile-check.livecodescript)
with the engine of that layout, without a user interface. It compiles
every script-only stack (`*.livecodescript`, `*.oxtscript`) under
`Toolset`, `Plugins` and `Extensions`, and every object script (stacks,
cards, groups and controls) of the binary stacks (`*.livecode`, `*.rev`,
`*.oxtstack`) under `Toolset` and `Plugins`; the script-only stacks
include the script libraries of the
[xTalk Suite extensions](#xtalk-suite-extensions). Stacks are loaded
with messages locked; they are never opened or saved. Each error is one
line:

```text
<file> | <object> | line <n> | <message>
```

Errors listed in
[`tools/ci/ide-compile-baseline.txt`](tools/ci/ide-compile-baseline.txt)
are known, pre-existing errors. The check fails (exit code 1) when there
is an error that is not in the baseline, or when the engine does not
finish; baseline entries that no longer occur are reported as warnings.
Today the baseline lists no errors. Its last entry was a button script
in the macOS ARM standalone builder (`mac-arm-deploy.oxtstack`), which
called `_internal build MacARM`, a command this engine does not have;
nothing opened that stack, so it was removed.

Options: `-Root` (default: the single `OXT-Beyond-*` folder in
`dist\stage`), `-Engine` (default: the layout's `OXT-Beyond.exe`, or
`win-x86_64-bin\LiveCode-Community.exe` for a layout without an engine),
`-LogFile`, `-TimeoutSeconds`. To rewrite the baseline from the current
errors, add `-UpdateBaseline` (and `-BaselineSource "<description>"`);
review the result before committing it.

On Linux and macOS, `tools/ci/run_livecode_check.py compile` does the
same with the same baseline (`--install <layout>`, `--package <file>`,
`--root <folder> --engine <file>`, `--update-baseline`). With
`--repo-layout --bin <build output>` it checks the source checkout before
anything is packaged: the Toolset, Plugins and Extensions that
`tools/oxt/layout.py` assembles from `ide/` and `ide-support/`, plus the
build's packaged extensions, are written to a temporary folder with their
installed paths (so the error records match the baseline's) and checked
with the build's development engine. The Linux and macOS workflows run
it after every build.

A file that crashes the engine is recorded as
`<file> | (file) | line 0 | the engine crashed while checking it`, and the
rest is checked in a second run. Errors that occur on one platform only
are listed in `tools/ci/ide-compile-baseline-<windows|linux|mac>.txt`
next to the shared baseline, which the Python check adds on that
platform (`--update-baseline` leaves them out of the shared file). The
Linux file has no entries at present: it listed
`Plugins/Quick Dictionary.livecode` while the Linux engine crashed on a
stack whose `textFont` is `(System)` without a user interface (the GTK
theme gives that font no family there; the engine now falls back to its
default family).

### Engine tests

```bat
python tools\ci\run_engine_tests.py --bin win-x86_64-bin
```

[`tools/ci/run_engine_tests.py`](tools/ci/run_engine_tests.py) (Python
3) runs the test suites that LiveCode Community keeps in
[`tests/`](tests) against a build output (`win-x86_64-bin`,
`linux-<arch>-bin`, or on macOS `_build/mac/Release`), without a user
interface:

- `lcs`: each `on Test...` handler of the xTalk Script tests in
  `tests/lcs` (about 2,250), in its own run of the build's standalone
  engine with `-ui` (`tests/_testrunner.livecodescript invoke`) and a
  time limit (`--timeout`, 300 seconds). The xTalk Builder modules of
  `tests/` are compiled into `_tests/_build` first.
- `ext`: the extensions' own xTalk Script tests, those of a folder
  named `tests` or `test` of an extension in `extensions/` (the JSON
  library's, the widgets'...: about 270), run as those of `lcs` are and
  named by their path in `extensions/`. They load the extensions they
  test from the build's `packaged_extensions`. (LiveCode ran them with
  `extensions/Makefile`'s `extensions-check`, which no build here calls.)
- `lcb`: the xTalk Builder tests of `tests/lcb` (the virtual machine,
  the standard library and compiled code): each `Test...` handler of each
  module, in its own run of `lc-run` with the test library. (LiveCode's
  `tests/_testrunner.lcb` does the same, but not on Windows.)
- `compiler`: the xTalk Builder compiler tests of `tests/lcb/compiler`.
- `parser`: the xTalk Script parser tests.
- `exec` (only when asked for with `--suite exec`): the legacy engine
  tests of `engine/exec-tests` (321 `.test` files, about 390 blocks of
  checks), written in 2012 for the 5.5 engine's test framework
  (`engine/exec-tests/framework.livecode`) and never run until December
  2026. [`tools/ci/exec_tests.py`](tools/ci/exec_tests.py) makes each
  file an xTalk Script test in `_tests/_exec`, one `TestBlock<n>` for
  each `setup` ... `teardown` block, and they run as those of `lcs` do.
  The Linux x86-64 build and both Windows builds run them with their own
  baseline,
  [`tools/ci/exec-tests-baseline.txt`](tools/ci/exec-tests-baseline.txt)
  and its supplements for each platform, which say why each known failure
  fails (most check what the engine has done differently since 5.5; on
  Linux some were written for Windows).

`--suite` runs some of them; `--filter` takes a regular expression that
the name `<suite>: <test>` must match, for example
`--filter "core/strings/sort"`. `--jobs N` runs the xTalk Script tests
of N files at a time (the tests of one file one after the other); the
files that use fixed ports, the clipboard or programs they start
(`SERIAL_FILES` in the script) run one after the other. CI uses
`--jobs 4`. On 1 December 2026 all the suites (about 2,860 tests) took
about 70 seconds on Linux x86-64, 80 on arm64 and two and a half minutes
for 32-bit x86 in its container, and 6 to 9 minutes on an Apple silicon
Mac and 17 to 21 on an Intel one. (When `--jobs` came, on 1 October
2026, with about 1,170 tests, Linux took 24 seconds instead of 73 one at
a time, and macOS 12 minutes one at a time.)

Failed tests are compared with
[`tools/ci/engine-tests-baseline.txt`](tools/ci/engine-tests-baseline.txt)
(failures on every platform), the platform's
`engine-tests-baseline-<windows|linux|mac>.txt` next to it, and
`engine-tests-baseline-<platform>-<arch>.txt` for failures on one
processor architecture (`x86_64`, `arm64` or `x86`; `--arch`, by default
the computer's). A failure in none of them fails the check (exit code 1), but
first the test is run once more (`--retries`), and one that passes then
is only reported as flaky.
Baseline entries whose tests passed are reported so that they can be
removed; an entry marked `? ` fails only sometimes and is not reported.
`--update-baseline` rewrites the platform's file. When a test crashes the
engine, it is run again under a debugger and the stack goes into the log:
on Windows with [`tools/ci/win_crashtrace.py`](tools/ci/win_crashtrace.py)
(Python and Windows' own `dbghelp.dll`, with the `.pdb` files next to the
binaries, or `--symbols <folder>`, for example an extracted symbols zip),
on Linux with `gdb` and on macOS with `lldb` when they are installed. The
log (`--log`, by default `_tests/engine-tests.log`) has the output of
every failed test.

A few tests act on the computer they run on: they start Notepad
(TextEdit on macOS) and then end every running copy of it, write a file
to the Desktop, or set the system clipboard. They run in CI (where `CI`
is `true`) and are skipped elsewhere unless you pass `--desktop-tests`.
On Windows the tests run with `the hideConsoleWindows` set, so the
commands they run open no console windows.

About 600 tests need windows, a mouse, a keyboard or (on Linux) the
clipboard, which an engine with `-ui` does not have, and skip themselves
(`TestSkipIfNot "ui"`). On Linux, `--xvfb` then runs each of them once
more without `-ui`, on a screen of its own: an X server (`Xvfb`) that
starts for that one test, so that it shares no mouse and no clipboard
with other tests or with you. It needs `Xvfb` and the libraries that the
engine draws with, GTK 2 or GTK 3. The Linux x86-64 and arm64 builds pass
it; the lines of these tests end with `(on a screen)`.

On Windows and macOS, `--on-screen` does the same on your own screen, one
test after the other, however many files `--jobs` has side by side. Leave
the mouse and the keyboard alone while they run. The Windows builds pass
it.

A Windows engine with windows hears of its sockets in another way than one
with `-ui`: a message to one of them says what can be done with a socket.
`--with-windows core/network/` runs the tests with that in their names a
second time without `-ui`, on your own screen, and adds ` (with windows)` to
their names. Both Windows builds do.

The tests that reach the internet (they look up livecode.com and
google.com and connect to them, or ask web servers for files) are skipped
when the computer cannot reach livecode.com: the runner tries first, with
the operating system's own lookup, and says what it found on its
`Internet :` line. A sandbox or a container with no way out then reports
them as skipped instead of failed. Set `OXT_TEST_NO_INTERNET` to `0`
beforehand to run them anyway, or to `1` to skip them.

The MySQL and PostgreSQL tests of `tests/lcs/core/database`
(`server_databases.livecodescript` and `db_getters`) need servers, which
they read from the environment: `OXT_TEST_MYSQL_HOST` (`host:port`),
`OXT_TEST_MYSQL_DATABASE`, `OXT_TEST_MYSQL_USER`,
`OXT_TEST_MYSQL_PASSWORD` and `OXT_TEST_MYSQL_TLS` (`true` when the
server offers TLS), and the same with `POSTGRESQL`. Without them they are
skipped, as they are in the build jobs. The Linux build's jobs "Databases
linux-x86_64" start a MySQL or MariaDB and a PostgreSQL container with TLS,
one pair to a job (MySQL 8.0 with `mysql_native_password` and PostgreSQL
16 with md5; MySQL 8.4 and PostgreSQL 17 with their default logins,
`caching_sha2_password` and SCRAM-SHA-256; MariaDB 11.4 and PostgreSQL
18), and run them with `--filter '^lcs: core/database/'`, first on the
build and then on the newest release's Linux binaries. Each job's summary
then lists the tests whose result or output differs between the two
(`tools/ci/compare_test_output.py`, which compares two files that
`run_engine_tests.py --output` wrote; run it the same way to compare two
builds of your own). The tests pin what the drivers do, including what a
script might not expect: MySQL's `revCommitDatabase` and
`revRollBackDatabase` do nothing, a connection's character set is latin1
unless the script sets another, and the values `revDatabaseColumnTypes`
gives.

Every CI build runs the five suites after the IDE compile check: on
Windows (x86-64 and x86), Linux (x86-64, arm64 and x86) and macOS
(Apple Silicon and Intel). The job summary lists new failures, flaky
tests and baseline entries that passed. The 32-bit builds have
supplements of their own: `tools/ci/engine-tests-baseline-linux-x86.txt`
(dates before 1901, x87 floating point and the 32-bit `naturalfloat`) and
`tools/ci/engine-tests-baseline-windows-x86.txt` (the 32-bit
`naturalfloat`).

### What the tests run

Before a part of the engine is changed, it helps to know how much of it the
tests see. On Linux an engine can be built to count which of its lines it
runs, and [`tools/ci/engine_coverage.py`](tools/ci/engine_coverage.py)
(Python 3) makes a report of the counts: how much of each part of the engine
was run, and which functions no test ran, those that a script's words come to
first.

Configure as for a normal build ([Building on Linux](#12-building-on-linux)),
in a checkout of its own, and build the engines with these flags for the
compiler and the linker:

```bash
FLAGS="--coverage -fprofile-update=prefer-atomic -O1"
make -C build-linux-x86_64/livecode standalone server development \
  external-revdb dbsqlite external-revxml external-revzip external-revpdfprinter \
  BUILDTYPE=Release -j"$(nproc)" CFLAGS="$FLAGS" CXXFLAGS="$FLAGS" \
  LDFLAGS=--coverage LDFLAGS.host=--coverage
```

Unpack the `-binaries.tar.xz` of a nightly build or a release into the
checkout, so that it has a `linux-x86_64-bin`, and copy the engines and
externals from `build-linux-x86_64/livecode/out/Release` over those in it (the
externals also as `server-<name>.so`). The folder has to be inside the
checkout: the IDE looks for its own files from there. Then run the tests as
the sections around this one say, each kind with a folder of its own in
`GCOV_PREFIX`, which is where an engine adds its counts when it ends:

```bash
GCOV_PREFIX=/tmp/counts/scripts python3 tools/ci/run_engine_tests.py \
  --bin linux-x86_64-bin --suite lcs --suite ext --jobs 4 --xvfb --timeout 600 \
  --filter '^(?!.*(FailsPartWay|TooBigForMemory|long-append|TestRecursionDepth))'
GCOV_PREFIX=/tmp/counts/ide python3 tools/ci/run_engine_tests.py \
  --bin linux-x86_64-bin --suite ide --baseline tools/ci/ide-tests-baseline.txt
python3 tools/ci/engine_coverage.py report --build build-linux-x86_64/livecode \
  --data scripts=/tmp/counts/scripts --data ide=/tmp/counts/ide --out what-the-tests-run.md
```

(The tests that the filter leaves out fill the memory or the stack, which
takes such an engine very long.) An engine that is stopped in the middle, by a
crash or a time limit, writes nothing. A line that was run has not been
checked by anyone, so the report says where tests are missing, not where there
are enough.

[`tools/ci/engine_links.py`](tools/ci/engine_links.py) answers another
question, from a build for Linux, Windows, macOS, Android or the web: which
source files of the engine need which others. Above all objects stand the
dispatcher
(`dispatch.cpp`), which passes on to the stacks what happens to their windows,
and the chunks (`chunk.cpp`), which find what a script names. Most files are
free of both: they need nothing of the two, not even by way of others, so each
of them can be built, tested and changed without them. Files that need each
other are a group. Fields are one, and so are stacks with their windows.

```bash
python3 tools/ci/engine_links.py report --build build-linux-x86_64/livecode
python3 tools/ci/engine_links.py check --build build-linux-x86_64/livecode
```

`report` lists all of it, and the files that are closest to getting free with
the links that hold them. `check` fails when a file that
[`engine-links-baseline.json`](tools/ci/engine-links-baseline.json) has as free
needs one of the two again, and names what it uses there. The Linux (on
x86-64), Windows, macOS, Android (arm64) and web builds run it, so such a pull
request does not pass. It also fails when files need each other that did not
(on Linux with GTK 2): when what all objects derive from needs a field again,
say. It names the links that may have done it. A new file may join a group.
What is free on Linux has to be so on the others too; each has a list of its
own files besides, and of the groups that are not the same there. The folder to
name is `build-win-x86_64\livecode` on Windows, `_cache/mac` on macOS,
`build-android-arm64/livecode` for Android and `build-emscripten/livecode` for
the web. The last two also need the `llvm-nm` of the NDK or of the Emscripten
SDK: `--nm "$EMSDK/upstream/bin/llvm-nm"`. Often the file can be given what it
needs instead of asking for it: the sockets are given an `OXTScriptHost`, which
waits, sends messages to scripts and holds the result of a command, and a test
gives them one of its own. `update` writes the list again when a file has come
free, or when one has to need more. That is a decision, so explain it in the
pull request. It writes the list of the system that the build is for; `ground`,
which holds for all, and the groups are written from the GTK 2 build for Linux,
as above: two files that draw are free in the GTK 3 build only.

Files that need each other come free together or not at all, so on the way there
the list of the free ones stays as it was. `next` in that file is for such
files, with each function that they still use of the rest. `check` also fails
when they come to use another one, and `update` takes away those that they use
no more. It takes `next` away when all of them are free. (What all objects
derive from came free that way.)

[`tools/ci/compiler_warnings.py`](tools/ci/compiler_warnings.py) keeps new
compiler warnings out. The build prints many old ones. They have been read, and
[`compiler-warnings-baseline.json`](tools/ci/compiler-warnings-baseline.json)
has how many of which kind each file has on Linux (x86-64), macOS, Windows
(x86-64), Android (arm64) and the web. A build there fails when a file has more,
and says which lines have that kind of warning. The top of the script says what
to do then. To ask it at home, keep what the build prints:

```bash
make -C build-linux-x86_64/livecode LiveCode-all BUILDTYPE=Release -Otarget -j"$(nproc)" 2>&1 | tee build.log
python3 tools/ci/compiler_warnings.py check --system linux --log build.log
```

It counts what that build compiled, so after a small change only the files that
were compiled again are looked at. `update` in place of `check` makes the list
shorter by what is gone, from the log of a whole build. The log of a build on
GitHub will do as well. The list only gets shorter: `CI checks` fails when a pull
request lets more through than `main` does.

[`tools/ci/static_analysis.py`](tools/ci/static_analysis.py) looks for faults
that no compiler warns of. It runs Clang's static analyzer over each of our
source files. That follows a function along each way that leads through it, and
says where such a way uses memory that is freed, reads what was never set or goes
to an object that is not there. It runs nothing, so it also sees what no test
reaches. "Build (Linux)" does it in its job "Static analysis", in about eight
minutes, with what its build made. To ask it at home, about one part of the
engine, after a build:

```bash
python3 tools/ci/static_analysis.py run --build build-linux-x86_64/livecode --log analysis.txt engine/src/field
python3 tools/ci/compiler_warnings.py check --system analyzer --log analysis.txt
```

What it finds is in `analysis.txt`, each with the way that leads there. The same
list holds what was read and is no fault, under `analyzer`: most of it is a value
that is set and never read, or something that only happens when there is no memory
left. So a new finding is one that this change made. Read the way that leads to
it. If it is a fault, repair it. If it cannot happen, say so in the code with
`OXTAssert`, which the analyzer believes, or give the value a start.

### Standalone check

[`tools/ci/standalone_check.py`](tools/ci/standalone_check.py) builds a
standalone the way the IDE's standalone builder does at its core: the
layout's engine runs `tools/ci/standalone-deploy.livecodescript`, which
saves a one-handler stack and attaches it to a copy of a runtime with
`_internal deploy` (the command `revStandaloneDeployWithParams` uses).
The standalone must be a file of the runtime's format and architecture;
where this computer can run it, it is run without a user interface and
must report the engine's version, its processor, its platform and the
environment `command line`, and then whether its engine has a few changes
made since the runtimes asset was built that a script can see without a
user interface (`featureProbes` in the deploy script: `the
microseconds`, `matches wildcard` and `matches regex`, literal arrays).
The layout's own runtime must have them all; a runtime from the runtimes
asset (Windows' on a Linux or Mac layout, for one) is listed with its
answers and does not fail the check, since rebuilding the asset is a
decision of its own. Such a runtime may likewise report the version that
the asset's `PROVENANCE-oxt-runtimes-<label>.md` in the layout records for
it instead of the engine's, which is listed and does not fail: the asset's
runtimes keep the version text of the commit they were built from, as
Windows x86-32's said `9.7.1-OXT` after the engine's became
`9.7.1-BeyondEngine` (0.2.7-rc.6.12). Any other version fails, and without
that file every runtime must report the engine's. "Tag a release" refuses
an asset older than the engine's source or the `version` file
(`tools/ci/runtimes_provenance.py --fail-on-stale`), so a release never
carries one. Before that, the runtime's folder is
checked: its engine, its Support files and every external, database
driver and (for the browser) CEF library that its lists name must be
there, built for that runtime's architecture. A Mac standalone is made
twice: the second time of a copy of the runtime whose Intel half is as much
longer as it takes to end exactly on a page's boundary. Where it ends
depends on the engine's size alone, and macOS signs no program that has a
whole empty page between its two halves.

```bat
python tools\ci\standalone_check.py --package dist\OXT-Beyond-<ver>-win-x86_64-portable.zip --platform win-x86_64
python tools\ci\standalone_check.py --package dist\OXT-Beyond-<ver>-win-x86_64-portable.zip --platform win-x86_64 --targets all
python tools\ci\standalone_check.py --engine win-x86-bin\LiveCode-Community.exe --runtime win-x86-bin\standalone-community.exe --platform win-x86
```

`--install <folder>` takes an installed layout instead of a package. By
default (`--targets own`) the layout's own runtime is used; `--targets
all` takes every runtime of the layout (Windows x86-64 and x86, Linux
x86-64 and x86, the Mac's universal one), building each standalone with
the layout's engine, since any engine deploys for every platform:
Windows runs both Windows standalones, Linux and macOS their own. Android
standalones need the Android SDK, and have a check of their own
([Android standalone check](#android-standalone-check)). The CI jobs run
it with `--targets all` on every package (the Windows portable zip, the
Linux tar.xz and the macOS app on both Mac architectures), and on the
32-bit builds with `--engine` and `--runtime`.

### Android standalone check

[`tools/ci/android_check.py`](tools/ci/android_check.py) builds Android
packages with the IDE's own Android builder, from a probe stack, with an
Android SDK, and checks them. The IDE starts as a user starts it, with
[`tools/ci/android-check.livecodescript`](tools/ci/android-check.livecodescript)
named on its command line (under `xvfb-run` on Linux without a
`DISPLAY`), which first runs the units of the builder's handlers that
need no SDK (the manifest's components without `android:exported`, the
64-bit and extension warnings, the SDK check on made-up SDK folders),
then builds the probe five times as File > Save as Standalone
Application does: `debug` ("Sign for development only", all four
architectures, a push sender ID), `release` ("Sign with my key", with a
keystore the check makes; the script answers the builder's three
questions in its ask dialogs), `unsigned` ("Do not sign"), `legacy`
(a stack that never opened the Android card) and `bundle` (as `release`,
for arm64 and x86-64, with `"android,app bundle"`, so the builder also
makes `bundle.aab`; it downloads bundletool the first time, and `ide`
copies the jar it keeps to `<work>/bundletool.jar`). With
`--bundletool-fallback`, as `android.yml` runs it, a bundle build whose
download of bundletool GitHub's release host answered with an HTTP 5xx
(every try, from libURL and the JDK alike) is built again, once: `gh`
downloads the pinned jar through GitHub's API (its SHA-256 checked),
`ide` puts it where the builder keeps its download, the IDE builds the
App Bundle alone (no units, no Test; its lines in
`<work>/android-check-bundle.txt`), and its lines take the place of the
failure in `android-check.txt`, with a warning on the run saying so.
The builder's own download is still tried first, and any other failure
of it (a stall, the wrong file, a 404) stays a failure. It needs Python 3.8
or later, a JDK, and an Android SDK with `platforms;android-33`,
build-tools (with aapt2) and platform-tools:

```sh
python3 tools/ci/android_check.py ide --install <folder> --work <work> --sdk <sdk> --jdk <jdk>
python3 tools/ci/android_check.py verify --work <work> --sdk <sdk> --jdk <jdk>
python3 tools/ci/android_check.py compare --old <work of the released IDE> --new <work> --sdk <sdk>
python3 tools/ci/android_check.py device --apk <work>/out/debug.apk --serial emulator-5554 --sdk <sdk>
python3 tools/ci/android_check.py device --apk <work>/out/bundle.aab --serial emulator-5554 --sdk <sdk> \
    --bundletool <work>/bundletool.jar --jdk <jdk>
python3 tools/ci/android_check.py boot --serial emulator-5554 --sdk <sdk> --log <the emulator's log>
```

`verify` checks each package against what Android and Google Play ask:
the architectures it has, its signature (apksigner, with a v2 or v3
signature, signed by the debug key or the keystore; none for the other
two), zipalign, `resources.arsc` stored and aligned, every activity,
service and receiver with an intent-filter saying `android:exported`,
the 64-bit engine libraries aligned for 16 KB memory pages, the package
name and target API (`--target`, 33 unless given, or with
`--target-for <folder>` the one the builder picks for the runtime of the
IDE installed there: 36 when its Java layer has the classes the builder
looks for, which one built from this repository's sources has, and 33
for LiveCode 9.6.3's; at 36 the manifest must keep the stack's
orientation on large screens, below it, and with `--fills-large-screens`
for the size probe, it must not say so, and the size probe must go on
through a change of the density), that `ACCESS_LOCAL_NETWORK` is declared
for the network probe at API 37 and for no other package, that the sound
probe's service alone says that it plays sound, and the
builder's warnings (the `legacy` build must be told that it
has no arm64 build). For the `bundle` build it also checks `bundle.aab`:
it holds the package's files with the same bytes, in the base module
where bundletool wants them (bar the manifest, the resource table and
the resources' XML, which aapt2 converts), and no others; its
`BundleConfig.pb` keeps the native libraries compressed and the assets
stored in the device's packages (the engine loads externals from the
app's native library folder and opens its files at their place in the
installed package), and says bundletool 1.18.3; it is signed by the
package's signer (the JDK's `jarsigner` verifies it, `keytool` names the
signer); and `bundletool validate` takes it, its manifest naming the
package and the target API. Every package's activity must list the
configuration changes the builder gives it (`android:configChanges`
`0x50006fff`: see "The engine runs once in a process" below), and its
manifest must declare `com.runrev.android.RelaunchActivity`, in a
process of its own (`:relaunch`) and not exported, exactly when its dex
has that class. The bundletool jar must be the one the
builder pins (its SHA-256), and no other build may leave an `.aab`.
`compare` takes the packages a
released IDE made of the same probe stack (`ide --no-units --stack
<work>/AndroidProbe.livecode`: the stack goes into the engine library)
and fails on any file that differs, apart from what the builder's change
meant (the signatures, the push receiver's `android:exported`, the
activity's `android:configChanges`, which must have the new value).
`overlay --root <folder>` puts the checkout's builder into an unpacked
release, so that one release can be run with both builders, and with
`--classes <jar>` also a Java layer in place of the release's
`Runtime/Android/Classes` (see [Android Java layer](#android-java-layer)).
`ide --probe java` builds the Java layer's probe (`AndroidJavaProbe`)
instead: before it turns green its `openStack` schedules a local
notification an hour away and cancels it, which goes through the Java
layer's `PendingIntent`s; asks for its external folder
(`specialFolderPath("external documents")`) and whether it holds
`WRITE_EXTERNAL_STORAGE` (`androidHasPermission`); and exports a
one-pixel picture to the album as `oxt-beyond-probe`. It takes every
step, says what each answered in the device's log (`OXT-Beyond probe:`
lines, tag `LiveCode`), and turns orange (its fail colour) when any
failed. Its builds declare `POST_NOTIFICATIONS`, so on Android 13 and
newer the Java layer asks the user to let it post notifications as it
schedules one, and `WRITE_EXTERNAL_STORAGE`, which Android 13 and newer
refuse without asking and the rebuilt Java layer counts as granted there.
Once green, its `backKey` turns it blue and does not pass the message, so
the app stays.
`ide --probe busy` builds the busy probe (`AndroidBusyProbe`): the app
probe that, once green, every 10 milliseconds (`kBusyTick`) turns its
background the other of two greens that `device` reads as the same
(`kBusyColor`) and sets the text of its field, for as long as it runs, so
that the engine is redrawing the whole screen, or has drawn it and is
waiting for Android's thread to show it, much of the time. That is when a density change on Android 16 hung LiveCode 9.6.3's
engine (see [The engine runs once in a process](#the-engine-runs-once-in-a-process)).
`ide --probe edge` builds the edge probe (`AndroidEdgeProbe`): the app
probe built to be drawn edge to edge (its `"android,edge to edge"`
standalone setting, the Android card's "Edge to edge"), which, once
green, says in the log its `screenRect` and its `effective working
screenRect`, then again a second later (`kEdgeWait`), once Android has
given its window the bars' insets. It also has an adaptive icon, a
themed one (its `"android,adaptive icon"`, `"android,adaptive icon
background"` and `"android,themed icon"` settings, the probe's one-pixel
picture beside the stack as the foreground and the monochrome picture),
and `verify --adaptive-icon` reads it in the package with aapt: the icon
the manifest names is `drawable/icon` in both the default configuration
(a picture, for Android before 8.0) and `anydpi-v26`, which is
`res/drawable-anydpi-v26/icon.xml`, an `adaptive-icon` whose background,
foreground and monochrome layers each name a resource, and its pictures
are in `res/drawable-nodpi-v4` (the builder's `res/drawable-nodpi`, which
aapt packages under that name).
`ide --probe size` builds the size probe (`AndroidSizeProbe`): the app
probe whose stack has no `fullscreenMode`, so that it has the size of its
window, and which may be turned (`kTurns`). It says its size in the log as
it opens and with each `resizeStack`, and a tap on it puts the insertion
point into its field or takes it out again, for which Android shows the
keyboard and hides it.
`ide --probe network` builds the network probe (`AndroidNetworkProbe`): the
app probe whose `openStack` first gets a file from the computer that the
emulator runs on (`http://10.0.2.2:8017/`), which Android counts as a
device of the local network, by its URL and then over a socket, and turns
green once it has it both ways, with the Internet permission, the "Local
Network" box and "Allow HTTP connections".
`ide --probe sound` builds the sound probe (`AndroidSoundProbe`): the app
probe that plays a quiet tone of three minutes (`kSoundSeconds`) with the
Android Background Audio library, from a file that its `openStack` makes.
It is green once the tone has started, been stopped and started again:
Android says from a thread of its own that the library's service runs, and
the engine makes the player in the handler for that. With `device
--check-jni` Android checks each call that the engine makes into Java
(CheckJNI, by the property `debug.checkjni`), and ends the app at one with
the JNIEnv of another thread.
Every probe targets what the builder picks for the runtime, or with `ide
--target <API>` another API from 33 to 37, as the Android card's Target
menu sets it.
`device` installs a package with adb (an App Bundle as Google Play
installs it: `bundletool build-apks --connected-device`, signed with a
key made for it, then `install-apks`, and the app must be installed as
more than one APK), waits until the system has taken the install (the
broadcast queues and the package manager idle: in run 42324548829
Android 16 killed the Java layer's probe for memory while its apps were
still taking it), starts it, and waits until the
screen turns the probe's green, which only the probe's `openStack` makes
(or the fail colour, which fails at once), and prints what the probe said
(kept in the failure when it turns its fail colour). Another app's "isn't
responding" dialog in front of the probe (an emulator's launcher's, in
run 42354758286, its scrim dimming the probe's green) is answered with
its Wait button, at most three times in a wait; the probe's own is a
failure. With `--allow
<permission>` the probe must ask for that runtime permission: `device`
waits for Android's dialog, taps its Allow button (found in a
`uiautomator` dump) and checks that the package then holds the
permission (`dumpsys package`). A dialog still in front 6 seconds after
the tap has its Allow tapped again, at most three taps in all: in run
42568140662 another app's "isn't responding" dialog took the tap, and
the permission dialog stayed until the probe failed. With `--picture <name>` the picture the
probe exported must be among the shared pictures (`content query` of
MediaStore) in `Pictures/`, as the package's own; before it installs the
probe again, `device` then waits (up to 60 seconds) for MediaProvider to
say in the log that it took the removal of the one before, which it does
in a job of its own and which clears the owner of every picture of the
package's name, the new install's too (run 42359925885). With `--within-bars`
the screen's first and last rows, where the status and navigation bars
are, must not be the probe's green once it is green: the stack is not
drawn under the bars. When the first green screen has its green there,
`device` takes the screen again every second for up to 8 seconds, and
fails only if the bars never come over it (on the 16 KB image the first
green screen of a package that passes in other runs, soon after a cold
start, once had its green in the bottom row). With `--edge-to-edge`, its
opposite (`device` refuses the two together), the edge probe must be
drawn under the see-through status bar (the screen's first row mostly its
green), and the last `effective working screenRect` it said must lie
inside its `screenRect` and leave the status bar out; `device` prints
both rects and how much of the first and last rows is its green. With
`--sizes`, for the size probe, `device` gives its window other sizes:
twice as wide and 0.8 times as high, as a foldable that is opened, whose
screen has another density too (`wm density`) and which Android 16 must
give it as it is, and 0.6 times as high, as a
part of a shared screen (`wm size`, reset after each), the first again
while the keyboard shows, and turned on its side (the emulator's
accelerometer). Each time, within 30 seconds, the stack's green must fill
the window but for the bars and have the shape of the size that the stack
says it has, in points of the screen's density, a window it has been in
before must give it the size it had
there, the keyboard alone must give it none, and all of it must be in the
process it started in (`-size-1.png` and on beside `--out` keep the
screens). With `--keeps-shape`, on a screen that is on its side, the stack
must stand upright in the middle; `--place <file>` writes where its green
is, and with `--same-place <file>` that of another package must be there
too, to a hundredth of the screen's longer side. With `--serve` this
computer answers the network probe while it runs (on 127.0.0.1 alone,
which an emulator reaches as 10.0.2.2). With `--sound` `device` presses
Home, and 20 seconds later the sound probe must still have a player that
has started (`dumpsys audio`), in the process it began in: on Android 17
and newer with the app's service in the foreground (`dumpsys activity
services`) and no line of Android's that it keeps the app silent
(`AudioHardening`), on older Android without a service there. With
`--back` `device` then presses the back key,
and the probe's `backKey` must turn the screen blue (`-back.png` beside
`--out` keeps that screen). Three more check that the engine runs once in
a process, each once the probe is green, in this order, the first that
fails ending them: `--font-scale` sets the font size to 1.3 (`settings
put system font_scale`, put back after) and the app must go on in the
same process, still green; `--density` sets the screen's density to 85%
of its own (`wm density`, reset after), which no manifest can list, and
the app must start again in a new process and turn green there, and
again in a new process, green and without a crash, once the density is
reset (an app that hung there keeps its process, its screen black, and
nothing after the last change would ask), and with `--density-times <n>`
it makes that change and its return n times over, each change after the
first named in the log and the problems ("density change 2 of 3") and
keeping its own screen (`-density-2.png`); and
`--relaunch` presses the back key, which the app probe passes, so its
stack quits: its process must end within 20 seconds, and the app opened
again (`am start`) must turn green in a new one. Each fails on a crash or
an fdsan line of the probe in the device's log, the process it started
from counted as the probe's, and keeps its screen
beside `--out` (`-font-scale.png`, `-density.png`, `-again.png`).
The back key of `--back` and `--relaunch` is pressed once the probe's
window has the focus (another app's "isn't responding" dialog in front of
it is answered first), and a second time only when the first did nothing
and something stood between it and the probe: its window did not have
the focus, such a dialog was in front of it, or the soft keyboard was up,
which takes a back key first.
`ide --device <serial>` does what the IDE's
Test does for that device. `boot`
waits for an emulator to finish booting, and when it gives up it prints
whether the emulator still runs, `/dev/kvm`, adb's devices, the free disk
and the end of the emulator's log. With `--settle` it then waits for a
fresh image's first minute's work (its overlays and broadcasts), and with
`--awake` it first puts the image to sleep once, wakes it, unlocks it and
keeps it awake. The release's Java layer does not survive a second
start of the engine in one process, and Android relaunches a running
app's activity when, for example, the screen goes off and the system's
theme overlays change, so the workflow starts no probe until both are
done. When a
probe dies, `device` says whether Android paused it for sleep, changed
its `ApplicationInfo` or relaunched it.

The workflow "Android builder" (`android.yml`) runs all of it on the
latest release's IDE, with this checkout's builder put in, on Windows,
Linux and macOS, on a pull request that changes the builder or the check,
and on `main` the night after one was merged. On the Linux runner it also
runs Test, and the packages on an
Android 13 emulator and on one with 16 KB pages. On Linux it also builds
the Java layer from this checkout and makes the Java layer's probe twice
from the same stack, once with that layer and once with the release's,
and runs both on the Android 13 emulator: the rebuilt layer's must turn
green, ask for the notification permission (`--allow
android.permission.POST_NOTIFICATIONS`), leave its picture in the shared
Pictures folder (`--picture oxt-beyond-probe.png`), get its back key
(`--back`) and stay inside the system bars (`--within-bars`), there and
on the 16 KB emulator, as a package and as an App Bundle installed as
split APKs, in which it also reads the file it carries (`oxt-probe.txt`,
its standalone settings' `files`) from the base APK's stored assets; the
release's is only recorded, with what it said. The other builds' App
Bundle (`bundle.aab`) runs on the Android 13 emulator.
That layer is ready for API 36, so the builder makes the probe target 36
(`verify --target 36`), and the 16 KB emulator is the first such image
at API 36 (Android 16) or newer: there Android draws an app that targets
35 or newer edge to edge, which the Java layer pads, and sends the back
key of one that targets 36 only to its back callback. The other packages
target what the builder picks for the release's runtime (`verify
--target-for`: 33 with LiveCode 9.6.3's Java layer, which the runtimes
carried until 0.2.7-rc.6.18, and 36 with one built here), and must stay
inside the bars on both emulators too.
LiveCode 9.6.3's `PendingIntent`s throw on Android 12 and newer, and the
engine clears the exception without a word in the log, so that probe's
notification call answers no id and the probe turns its fail colour
instead of green. The app probe is also built with the rebuilt layer
(`<work>/java-app`), which has `RelaunchActivity`, and run on both
emulators with `--font-scale --density --relaunch`, and the busy probe
with the rebuilt layer (`<work>/java-busy`) with `--density
--density-times 5`, ten relaunches while it draws, and the edge probe with
the rebuilt layer (`<work>/java-edge`) with `--edge-to-edge`: the Java
layer draws an app that asks for it edge to edge from Android 11 on, on
Android 13 as on Android 16; the debug package
with the release's layer is run with `--font-scale` on the Android 13
emulator, and with `--density` and with `--relaunch` only for the
record.

The workflow "Android 17" (`android-17.yml`) runs the apps that a stack
makes when it targets API 37 on an emulator that has Android 17 and a
tablet's screen, with this checkout's builder and Java layer and LiveCode
9.6.3's engine, on a pull request that changes them. It builds the app
probe, whose stack stands upright, for API 36 and for API 37 from the same
stack file, and both must stand upright in the middle of the tablet, in
the same place and inside the bars: Android keeps the shape of the first,
and the Java layer that of the second (`--keeps-shape`, `--same-place`).
The network probe is built for both too: Android's question must come for
API 37 (`--allow android.permission.ACCESS_LOCAL_NETWORK`), and both must
get their file. The sound probe is built for both as well, and its sound
must go on when the app has left the screen, with every rule of Android 17
for such sound on (`adb shell cmd audio set-enable-hardening enable`). The
Java layer's probe targets API 37 and takes the same
steps as on the other emulators.

#### The engine runs once in a process

The Android engine starts once in its process. Started a second time
there, it opens stdin, stdout and stderr again
(`OXTAndroidSystem::Initialize`, `fdopen`), which the first start's
streams still hold, and Android 11 and newer stop an app that targets
API 30 or newer for it (fdsan: "fd 0 is owned by FILE*"). Android makes
the app's activity again in the same process for a configuration change
its manifest does not list, and when the app is opened again after its
stack quit while the process is still there; so an app closed when the
user changed the font size or the language, or opened it again after
the back key quit it. Three things keep the engine to one start:

- The builder's manifest lists the changes the app goes on through
  (`androidConfigChanges`): LiveCode's four as before (`keyboardHidden`,
  `orientation`, `uiMode`, `screenSize`), then `smallestScreenSize` and
  `screenLayout` (which come with a resized window), and those that
  change nothing the engine has read: `fontScale`,
  `fontWeightAdjustment`, `locale`, `layoutDirection`, `keyboard`,
  `navigation`, `touchscreen`, `colorMode`, `mcc` and `mnc`. Not
  `density`, which the engine reads as it starts, unless the stack fills
  large screens (its `"android,fill large screens"` setting): its script
  then sets the `pixelScale` to `mobilePixelDensity()`, with either engine.
  This holds with any Java layer.
- With a Java layer that has `com.runrev.android.RelaunchActivity` (this
  checkout's), the builder declares it in a process of its own
  (`android:process=":relaunch"`, translucent, not in the recents list,
  not exported; `androidDeclareRelaunch`). `LiveCodeActivity`, made again
  in a process whose engine has run, starts it with its own Intent and
  process id and finishes; it ends that process, starts the Intent, which
  Android starts in a new process, and ends its own (the pattern of
  ProcessPhoenix). Until it is destroyed, that activity, which has no
  engine, passes nothing to one: Android can still call it, as it did
  with the configuration change of a density's return. Without the
  declaration (a manifest of the app's own), the activity starts the
  engine as before.
- `LiveCodeActivity.onDestroy`, once the engine has finished and the
  activity is finishing (not for a configuration change), ends the
  process, so that the app opened again starts in a new one, as it does
  once Android has ended the process.

Android can make the activity again while the engine is in the middle of
showing what it drew: the engine draws into the view's bitmap, then
yields to Android's thread with a wake-up due at once, so that Android
shows the bitmap, and goes on when that wake-up comes. On Android 16 a
density change came in between (runs 42558963677 and 42593463112):
`onDestroy` cleared the wake-up, and LiveCode 9.6.3's engine, which is
resumed once as it is destroyed and then joined, went on from the drawing
only to yield again from its wait, so Android's thread waited for it for
good and the screen stayed black. So `onDestroy` first lets the engine
finish (`Engine.finishDrawing`): while the wake-up that is scheduled is
one the engine asked for as it drew (`invalidateBitmap` came after it),
it runs that wake-up at once, as the handler would have, at most eight
times, until the engine yields from its wait, which is where 9.6.3's
engine finishes when it is destroyed. An activity whose engine yielded
without drawing, or draws with OpenGL, is destroyed as before. When it
runs a wake-up, it says so in the device's log (`finishDrawing:`, tag
`revandroid.Engine`), and `device --density` prints that line for each
change and return. The busy probe checks it on both emulators
(`--density --density-times 5`).

### Android Java layer

The Android runtime's Java layer (`Runtime/Android/Classes`, a jar that
the builder dexes into every package as `LiveCode.jar`) is built from
this repository's sources in the runtimes asset from
`oxt-runtimes-0.2.7-rc.6.18` on; until then it was the one LiveCode
Community 9.6.3 shipped, carried over from OpenXTalk Lite 1.15, and the
engines beside it still are.
[`tools/ci/android_java.py`](tools/ci/android_java.py) builds it from
this checkout's sources (`engine/src/java`, the files
`engine/engine-sources.gypi` lists) and checks it against that runtime.
It needs Python 3.8 or later; `build` needs a JDK and an Android SDK
platform (36 by default), the rest nothing but the files:

```sh
python3 tools/ci/android_java.py build --sdk <sdk> --jdk <jdk> --api 36 --out <work>/Classes
python3 tools/ci/android_java.py compare --old <runtime>/Classes --new <work>/Classes
python3 tools/ci/android_java.py jni --classes <work>/Classes --runtime <runtime> --android-jar <sdk>/platforms/android-36/android.jar --every-named
python3 tools/ci/android_java.py rules --classes <work>/Classes
```

where `<runtime>` is the runtimes asset's `Runtime/Android` folder.

- `build` compiles for Java 8 (as the builder compiles its own classes)
  with each AIDL interface's committed `.java` beside its `.aidl`, so no
  `aidl` tool is needed, and writes a jar whose bytes depend only on the
  classes (sorted entries, one fixed time): the same sources give the
  same jar.
- `compare` reads both jars class by class, member by member and
  instruction by instruction (the constant pool's order, `ldc` against
  `ldc_w`, the names javac gives locals and a few other ways two
  compilers write the same code are read as the same), and fails on any
  difference the `EXPECTED` table of the script does not name with its
  reason, and on an `EXPECTED` entry that no longer differs. It names
  every addition too; with a runtime the table does not know, an
  addition is a failure.
- `jni` checks the jar against the engine that will load it: every
  `native` method has its `Java_*` function in each architecture's
  engine and every such function a method (`UNEXPORTED` names the methods
  9.6.3 declared and never implemented); every call the engine's C++
  makes into Java (`OXTAndroid*Call` with its signature letters, and
  `GetMethodID`) finds its method with that signature in the jar or in
  Android's classes (`KNOWN_CALLS` names the calls that never found one,
  in 9.6.3's jar too), and so does every call that 9.6.3's engine makes
  ([`tools/ci/android-calls-9.6.3.txt`](tools/ci/android-calls-9.6.3.txt)
  lists them), because a release runs that engine with the same jar: a
  method that it calls keeps its name and its signature, and what only this
  tree's engine needs is a method of its own; every LCB binding to
  `com.runrev` classes; every
  class the builder and the manifest name (bar a class the builder looks
  for in the jar before it names it, as it does `RelaunchActivity`, which
  a jar without it is said to lack and no more; `--every-named` asks for
  those too, of the jar built here); and the OpenGL ES version of the
  context `OpenGLView` makes for each engine against the library the
  engine draws with. One jar serves both engines: 9.6.3's draws with
  OpenGL ES 1 and calls `start()`, which makes the context it always
  had; an engine built from this tree draws with OpenGL ES 3 and calls
  `startGLES(3)` (`kOXTAndroidOpenGLESVersion` in
  `mblandroidopengl.cpp`). The workflow runs it on the release's jar as well, so that each statement
  is known to hold of the jar that ships.
- `rules` checks what Android asks of the code: today, that every
  `PendingIntent` says whether it is mutable (Android 12 and newer throw
  otherwise), through `Utils.immutablePendingIntentFlags` or
  `Utils.mutablePendingIntentFlags`, which add the flag only on those
  versions.

The workflow "Android Java layer" (`android-java.yml`) runs all four on
a pull request or push that changes the Java sources, the engine's
calls into Java, the LCB extensions, the builder or the check, in a few
minutes on one Linux runner with no build of the engine, and keeps the
jar it built for 14 days. The Android builder workflow runs that jar on
an emulator (above). The "Runtimes asset" workflow builds and checks it
the same way and ships it: its assets carry the Java layer built from
their commit in place of LiveCode Community 9.6.3's (the manifest entry's
`java_layer`; see [Making the runtimes asset](#external-assets)), and the
rest of `Runtime/Android` is still carried over from `oxt-runtimes-1.15`.
A package ships it once such an asset is pinned. From then on `compare`
compares a pull request's jar with that one, so a change to the Java
layer adds its `EXPECTED` entry under that jar's SHA-256.

The API a package targets follows the runtime's Java layer
(`androidTargetAPI` in the builder): 33, as before, with a Java layer
that is not ready for newer (LiveCode 9.6.3's), and 36 with one that is,
which the builder knows by the two classes it has for it
(`LiveCodeActivity$BackCallback` and `LiveCodeActivity$SystemBarsPadding`
in `Runtime/Android/Classes`). Google Play asks for 36 of a new app or
an update, and for 37 from August 2027. From 36 on the manifest also says
`android.window.PROPERTY_COMPAT_ALLOW_RESTRICTED_RESIZABILITY`, so that
Android 16 keeps the stack's orientation and size on a large screen as
before. Android 17 no longer reads that for an app that targets 37, and
the Java layer does the same instead (`LiveCodeActivity.ShapeLayout`, with
the rules in `StackShape`, which knows nothing of Android and is tested by
`test_android_stack_shape.py`): the stack has the part in the middle of the
window that has its shape. A stack with
`set the cRevStandaloneSettings["android,fill large screens"] of stack "<name>" to true`
(the Android card's **Fill large screens** box, beside the title of its
User Interface Options, made by the `android-card-large-screens-*.txt`
IDE stack patches as the Edge to edge box below is; the UI tour clicks it,
`tourAndroidLargeScreens`) has no such property and fills such a screen in
every position, and its manifest lists `density` among the changes that the
app goes on through (`androidConfigChanges`). A stack can pin the API with
`set the cRevStandaloneSettings["android,target sdk"] of stack "<name>" to 33`
(any of 33 to 37; the build stops with an error for anything else, and for
37 with a runtime whose Java layer has no `LiveCodeActivity$ShapeLayout`),
and an empty one leaves it to the runtime. The builder compiles against
`platforms;android-33` when the SDK has it, as before, whatever the
target: the manifest's `targetSdkVersion` decides how Android treats the
app (and build-tools 34's aapt failed on `android-36`'s resources when
tried).

Android 17 also keeps an app that targets 37 from the local network until
its user allows it, a permission that the app asks for while it runs
(`ACCESS_LOCAL_NETWORK`). A stack that needs it ticks the Android card's
**Local Network** box, made by the `android-card-local-network.txt` IDE
stack patch and stored as every application permission is; the builder
declares it for 37 and newer only (`androidDeclaresPermission`), as Android
gives it to an app that targets less with `INTERNET`. The Java layer asks
before it connects to a URL of the local network, or shows a page or a video
from there (`LocalNetwork`); which hosts those are is in `LocalAddress`,
which knows nothing of Android (`test_android_local_network.py` tries both).
Sockets do not go through Java, so a script
asks for them itself; the builder warns when an app that targets 37 has
sockets in its scripts and the box is not ticked (`androidWarnLocalNetwork`).

Whatever it targets, an app that is not on the screen sounds on Android 17
only while a service of it is in the foreground, which shows a notice. The
Android Background Audio library plays in the app's service
(`LiveCodeService`), and its metadata adds the permissions for that to the
app's; the builder then gives the service the type `mediaPlayback`
(`androidServiceType`), by which the Java layer knows that the service is to
be in the foreground, on Android 17 and newer, while something sounds and for
two minutes after (`test_android_service.py`). Another app's service, and
every service on older Android, never is.

Android 15 and newer draw an app that targets 35 or newer edge to edge,
and the Java layer pads the view that holds the stack by the bars, the
display's cutout and the keyboard (`keepOutOfSystemBars`), so the stack
keeps the area it had. A stack with
`set the cRevStandaloneSettings["android,edge to edge"] of stack "<name>" to true`
(the Android card's **Edge to edge** box, at the end of its Status Bar
row: a copy of "Android x86_64" in the build targets' group, made by the
`android-card-status-bar-edge-*.txt` IDE stack patches, which the group's
script stores, true when ticked and false when not, and the card's
behaviour shows; the UI tour clicks it, and `tourAndroidEngine` checks
that the group, grown down to hold it, takes no click from the controls
under it; `android-card-targets-group.txt` declares the group's growth
for its boxes there)
asks to be drawn under the bars instead: the builder writes the
meta-data `com.runrev.android.EDGE_TO_EDGE` into the manifest's
application (`androidAskForEdgeToEdge`), and stops with an error when the
runtime's Java layer has no `LiveCodeActivity$EdgeToEdge` (LiveCode 9.6.3's,
or a runtime older than this change), and the Java layer then draws the
stack edge to edge on every Android from 11 (`drawEdgeToEdge`): under the
see-through status and navigation bars and into the cutout, the bars'
icons dark in the light appearance and light in the dark, and the
keyboard still resizing it as before. Its `the screenRect` is the whole
of its window where the window is on the screen, the bars and the cutout
included (`Engine.getViewport`, which for any other stack is still the
default display's metrics from 0,0, which leave the navigation bar and
the cutout out), and the part of it that the
bars, the cutout and the keyboard leave is its
`the effective working screenRect` (`Engine.getEffectiveWorkarea`, which
for any other stack is still the window's visible display frame).
Android 10 and older draw it as before. The units (`unitEdgeToEdge`) run
the builder's handler on made-up runtimes, and the edge probe checks the
rest on both emulators (above).

A stack can have an adaptive launcher icon, a themed one with a
monochrome picture (see "Deploying Your Application"), through its
`"android,adaptive icon"` (the foreground, a PNG file), `"android,adaptive
icon background"` (`#RRGGBB`, `#AARRGGBB` or `r,g,b`, white when empty)
and `"android,themed icon"` (the monochrome picture) standalone settings.
The builder reads them before it builds (`androidAdaptiveIcon`: the
pictures found, relative to the stack's folder or full paths, and PNG
files; the colour read, `androidIconColour`; a themed icon only with a
foreground), and stops, saying which, when one is wrong. It writes the
pictures into `res/drawable-nodpi`, the colour as a colour resource
(`res/values/oxt_icon_background.xml`) and the icon as
`res/drawable-anydpi-v26/icon.xml` (`androidAddAdaptiveIcon`), under the
name of the icon the manifest already names (`@drawable/icon`), so that
Android 8.0 and newer take the adaptive icon and older Android the
picture: the stack's **Icon**, or the foreground when it has none. A
stack that names no foreground is built as before. The units
(`unitAdaptiveIcon`) run those handlers on made-up pictures, and the
edge probe's package is read by `verify --adaptive-icon` (above). The
launcher's drawing of the icon is not checked.

A stack with `set the cRevStandaloneSettings["android,app bundle"] of
stack "<name>" to true` (the Android card's **App Bundle** box, at the end
of its row of architectures: a copy of "Android x86_64" made by the
`android-card-app-bundle-*.txt` IDE stack patches, which the row's script
stores and the card's behaviour shows) also gets an Android App Bundle
beside its package (`<name>.aab`), as Google Play takes a new app: a build, never
Test, makes it (`androidBuildBundle`) from the package before zipalign.
`aapt2 convert --output-format proto` rewrites the manifest and the
resources as bundletool reads them; each file then goes to its place in
the base module (`androidBundleModulePath`: the manifest to `manifest/`,
the dex files to `dex/`, `res/`, `assets/`, `lib/<abi>/` and
`resources.pb` as they are, anything else to `root/`, the jar files the
builder leaves at the top of `lib/` nowhere); bundletool's `build-bundle`
makes the bundle with `androidBundleConfig`, which keeps the native
libraries compressed and the assets stored in the device's packages, as
in the `.apk` (the engine loads externals from the app's native library
folder and opens its files at their offsets in the installed package);
and the JDK's `jarsigner` signs it with the package's key, its passwords
in environment variables, not on its command line. The builder warns
when the bundle is signed with the debug key or not signed, which Google
Play refuses. bundletool is Google's jar, downloaded on the first such
build from its GitHub release (`kBundletoolURL`, version 1.18.3, checked
against `kBundletoolSHA256` before it is kept; a download that fails is
tried again, up to `kBundletoolTries` times, 2 seconds apart, the second
time with the JDK's own HTTP client through a small Java program,
`androidDownloadJavaSource`, which java runs from the temporary folder,
because libURL's download stalled three times in a row on the Android
builder check's macOS runner) into
`revEnvironmentUserCachePath()/Android`, unless
`the cMobileSupport["android.bundletool"] of stack "revPreferences"`
names a jar; OXT-Beyond ships no copy. aapt2 is in build-tools; the SDK
check (`deployCheckSDK`) does not ask for it, so an SDK without it still
builds packages, and only a bundle build stops with an error that says
so.

### Android Stack Player

[`tools/android-player`](tools/android-player/README.md) is an Android
app that opens any stack the user gives it, built by the IDE's own
Android builder with OXT-Beyond's Android engine, and
[`build_android_player.py`](tools/android-player/build_android_player.py) builds it,
checks its package (its name, the Internet permission and no other, the
filter that offers it for documents) and plays a sample stack in it on a
device by each way a stack comes in. Its README says how to run each
step. The "Android Stack Player" workflow
(`.github/workflows/android-player.yml`) runs them on an Android 13
emulator, in the IDE of the latest release with this checkout's builder
and Android Documents library put into it. The player's script has its
desktop tests in `tests/lcs/androidplayer`, and `build_android_player.py`'s
reading of the IDE, aapt2 and the device's log in
`tools/ci/tests/test_android_player.py`.

### Browser and player check

[`tools/ci/media_check.py`](tools/ci/media_check.py) checks the browser
widget, revBrowser and the player in a standalone with a user interface.
It copies the layout's own standalone runtime to a folder of its own (with
its Externals and, on Windows and Linux, CEF and its helper processes, as
a built standalone has them), serves a test page on 127.0.0.1 and runs
[`tools/ci/media-check.livecodescript`](tools/ci/media-check.livecodescript)
in that engine: the page must load in the browser widget and in revBrowser
(revBrowserOpenCef; on macOS revBrowserOpen), its JavaScript must call a
handler of the script, with CEF the widget's `htmlText` must be the page
while another handler runs scripts in it, and must not wait for good for a
page that went away, and the widget must close while its page calls a
handler, and a WAV file and
[`tools/ci/media/oxt-check.mp4`](tools/ci/media/oxt-check.mp4) (H.264 and
AAC; with it an AVI with Motion JPEG and PCM, and a video-only MP4 and
AVI, which tell a format a player cannot open from a machine without a
sound device) must play, pause and send `playStopped` at their end. Each
part runs in an engine of its own. What a platform's player is known not
to play is reported as KNOWN without failing the check (`known_failures`
in the script): on a Windows without Media Foundation or its H.264 decoder
(`MEDIA_FOUNDATION_DLLS`; the check says which is missing), MP4, which
DirectShow cannot open without a third-party filter, and on a Windows
machine without a sound device, the WAV file. Where Media Foundation is
there, the MP4 files must play: the Windows player opens a file DirectShow
cannot through Media Foundation (`engine/src/w32-mf-player.cpp`), and the
Windows build adds the runner's `Server-Media-Foundation` feature first
when it is missing. `--player-backend directshow` or `mediafoundation`
names one of the two for the engine (`OXT_PLAYER_BACKEND`).

```sh
python3 tools/ci/media_check.py --package dist/OXT-Beyond-<ver>-linux-x86_64.tar.xz
python3 tools/ci/media_check.py --install <folder> --platform mac-universal
```

On Linux the player runs `/usr/bin/mplayer` (the `mplayer` package), or
plays through GStreamer when mplayer is not installed;
`--player-backend mplayer` or `gstreamer` chooses one for the engine
(`OXT_PLAYER_BACKEND`), and the Linux build checks each. The engine runs
under `xvfb-run` when there is no `DISPLAY`, and on a machine without a
sound card mplayer plays without sound (`ao=null` through
`MPLAYER_HOME`), as GStreamer does by itself. The GStreamer half also has
a check of its own, without the engine: `python3
tools/ci/gst_player_check.py [--x11] [--sanitize]` builds
`engine/src/lnxgstplayer.cpp` with a small driver and plays the same
files (it needs g++ and GStreamer's base, good, libav and X plugins). There the check also clicks the controller the engine
draws below mplayer's video (play, pause, a click in the well of the AVI
file, whose frames are all key frames) and reads what it draws from
snapshots of the player; `--snapshots <folder>` keeps those snapshots and
the screen with the video (the Linux build puts them with its logs). The
CI runs it on every package after the standalone check, on macOS after the
IDE screenshots: there macOS then asks whether Python, which started it,
may find devices on the local network, and the question stays on the
screen. [`media-check.yml`](.github/workflows/media-check.yml) runs it on
the packages of a published release (by hand, for any tag), and on
macOS starts the release's IDE as well (`tools/ci/mac_ide_start.sh`).

### WebKitGTK browser check (Linux)

On Linux the browser widget uses CEF 156 wherever CEF loads, and WebKitGTK
where it does not: a package without `Externals/CEF/libcef.so` (the packages
ship CEF for x86-64 only, and CEF has no 32-bit Linux build), or a machine
without a library CEF needs.
The engine is a GTK 2 program and WebKitGTK needs GTK 3, which cannot share
one process, so each browser runs in a helper process,
`libbrowser-webkitprocess` next to the engine
([`libbrowser_webkitprocess_lnx.cpp`](libbrowser/src/libbrowser_webkitprocess_lnx.cpp)),
whose window the engine embeds through XEmbed, as it embeds CEF's. The
helper loads WebKitGTK 4.1, or else 4.0, with `dlopen`: it builds without
WebKitGTK's development files and needs none of it to start, and a machine
without WebKitGTK has no browser, as before. revBrowser has CEF only.
`OXT_BROWSER_BACKEND=WebKitGTK` (or `CEF`) makes the engine use only that
one, to check each; unset, or naming neither, CEF comes first as always.

[`tools/ci/webkit_browser_check.py`](tools/ci/webkit_browser_check.py)
builds libbrowser's sources with
[`tools/ci/webkit-browser-check.cpp`](tools/ci/webkit-browser-check.cpp)
and checks that half on its own, under `xvfb-run` when there is no
`DISPLAY`: the wire between the two processes, the parameters of a
javascriptHandler call (the types CEF gives them), the choice of the
browser, and a browser through the helper (htmlText, which is the page as its script
left it, as CEF's, pages and their messages in CEF's order, history, JavaScript, javascriptHandlers, the user
agent, a page that fails, an unknown URL scheme, the page drawn in a GTK 2
socket as the engine embeds it, the helper ending with the browser), then
a missing helper (no browser, no crash). It needs g++, `libx11-dev`, GTK 2
and WebKitGTK (`libwebkit2gtk-4.1-0`); `--helper` takes a built helper,
`--sanitize` builds with AddressSanitizer and UndefinedBehaviorSanitizer,
and LeakSanitizer then checks that javascriptHandler calls leave nothing
behind (only there: WebKitGTK's own allocations last until the process
ends).
The browser widget itself, in a standalone, is checked with `media_check.py
--what widget --browser-backend webkitgtk`.

```sh
sudo apt-get install g++ libx11-dev libgtk2.0-0 libwebkit2gtk-4.1-0 xvfb
python3 tools/ci/webkit_browser_check.py --sanitize
```

The Linux build runs both on its package after the GStreamer player check.

### Browser window manager check (Linux)

[`tools/ci/browser_wm_check.py`](tools/ci/browser_wm_check.py) runs the
browser widget in a standalone of the Linux package on an Xvfb screen
under real window managers, xfwm4, openbox and mutter (GNOME's) in turn,
and mutter again on a screen at a desktop scale of 2 (`GDK_SCALE=2`), with
[`tools/ci/browser-wm-check.livecodescript`](tools/ci/browser-wm-check.livecodescript),
and checks from outside the engine (xdotool and ImageMagick's `import`)
that the page is on the screen in a new stack, in that stack closed and
opened again, in a second stack, in that stack at a scaleFactor of 2, and
after a script has gone to another card and come back;
that the page is drawn at the desktop's scale (its `devicePixelRatio`);
that typing goes to a field of the stack after the page loaded, to the
page's text box after a click into it, and to the field again after a
click on it; that it goes to the next stack when the one with the page
closes; and that the application gets no `suspend` while the
keyboard is in the browser. `--browser` says which browsers it takes: the
widget with the one that it chooses itself, revBrowser, and `webkitgtk`,
the widget with WebKitGTK. Up to 0.2.3 the browser's window could stay
unmapped under openbox and kept the keyboard under xfwm4 (pull request
#57); up to 0.2.7-rc.6.1 a click into a page gave it the keyboard under
xfwm4 only, a page on a 2x desktop was drawn at half its size, and the
browser kept its size and place at any scaleFactor; and up to 0.2.10
nothing could be typed into a page of WebKitGTK's, which was empty after
another card.

```sh
sudo apt-get install xvfb xfwm4 openbox mutter xdotool x11-utils imagemagick libwebkit2gtk-4.1-0
python3 tools/ci/browser_wm_check.py --install <folder> --shots <folder>
python3 tools/ci/browser_wm_check.py --install <folder> --browser webkitgtk --shots <folder>
```

The Linux build runs it on its packages after the browser and player check:
with all three on x86-64, and with WebKitGTK on 64-bit ARM, which has no other.

### Raspberry Pi OS check (Linux arm64)

No real Raspberry Pi runs in CI, so the workflow
[`pi-os-check.yml`](.github/workflows/pi-os-check.yml) (Raspberry Pi OS
check) gives the arm64 package a virtual one. With
[`tools/ci/pi_os_check.sh`](tools/ci/pi_os_check.sh) it installs a finished
`OXT-Beyond-linux-arm64` package as a Pi owner does: on Debian bookworm and
trixie arm64 with the Raspberry Pi archive added and upgraded from, as
Raspberry Pi OS is, it installs only what the install instructions name
(GTK 2: `libgtk2.0-0`, `libgtk2.0-0t64` on trixie), checks that the
launcher then finds every library, starts the IDE as an ordinary user
with [`tools/ci/linux_ide_start.sh`](tools/ci/linux_ide_start.sh) (with the
Pi desktop's GTK theme when the archive has it), and runs `install.sh` and
the uninstall script. It does that natively on an ARM runner for both
releases, and for bookworm under QEMU as the Pi's own CPUs, the Cortex-A53
(Pi 3, Zero 2 W), A72 (Pi 4, 400) and A76 (Pi 5): the runners' Neoverse
CPUs have instructions the A53 and A72 lack (Armv8.1's LSE atomics), and
QEMU stops a program that uses one, as the Pi would. It cannot stand in
for the Pi's GPU, its memory size or the Wayland desktop. Start it with
Run workflow and the run ID of a Build (Linux) run (empty for the newest
package); a pull request that changes it runs it too. Each job uploads its
output and screenshots as `pi-os-check-<release or CPU>`.

### Web standalone check

[`tools/ci/web_check.py`](tools/ci/web_check.py) makes an HTML5
standalone of a probe stack,
[`tools/ci/web-probe.livecodescript`](tools/ci/web-probe.livecodescript),
serves it on 127.0.0.1 and opens it in headless Chromium. The probe
checks waits, timers, `do ... as "JavaScript"`, files, URLs, the page's
dialogs, the standard folders, a download, sound, the player, the
browser widget, the externals that the web engine has, encryption,
speech and printing, and writes what it finds to the browser's console;
the check then clicks, types, taps and drags a finger in the stack,
drags and drops, types with a touch screen's keyboard, holds the mouse
down in a loop that asks for it, takes snapshots of the page and drags
out the rectangle of one, clicks and types under a modal dialog and into
it, calls the stack's handlers from the page, and looks at what it
draws. Every check must pass, and nothing may
reach the browser's error console. It
needs Python 3.8 or later and [Playwright](https://playwright.dev/python/)
with its Chromium:

```sh
python3 -m pip install playwright==1.56.0
python3 -m playwright install --with-deps chromium
python3 tools/ci/web_check.py --install <folder> --platform linux-x86_64
python3 tools/ci/web_check.py --runtime <web runtime> --engine-cache <folder>
```

`--install <folder>` (or `--package <file>`) makes the standalone with
the layout's own IDE, as a user does: the IDE starts with
[`tools/ci/web-deploy.livecodescript`](tools/ci/web-deploy.livecodescript)
named on its command line (under `xvfb-run` on Linux without a
`DISPLAY`), which builds the probe stack with the IDE's web builder. `--bin
<folder>` does the same with a clone's IDE (repository mode), whose web
runtime is the clone's `emscripten-bin`. `--runtime <folder>` needs no
IDE: a development engine writes the standalone's startup data as the
web builder does, and the script puts the rest together; the engine is
`--engine <file>`, or the Linux x86-64 engine of the release that
`tools/ci/build_docs.sh` pins, downloaded into the `--engine-cache`
folder. `--built <folder>` opens a probe standalone that is already built,
and `--keep-serving` keeps the server running after the checks, to open
the page in a browser of your own. The work folder (`--work`) gets the
stack's screenshot and the IDE's lines. An IDE that has not loaded the
browser widget (Linux arm64, which has no CEF, without WebKitGTK)
builds standalones without it too: the check then accepts the probe's
report that the widget is not there, but only when the IDE said so too.

The jobs that make the packages run it on them (`--install`), and the
Linux build's job "Web runtime check" on the web runtime alone
(`--runtime`).

### Web engine tests

[`tools/ci/web_tests.py`](tools/ci/web_tests.py) runs the xTalk
Script tests of `tests/lcs` in the web engine, as the
[engine tests](#engine-tests) run them in the desktop's. It compiles
the xTalk Builder modules of `tests/` with the build's `lc-compile`,
makes a web standalone of the tests with the build's development engine
(as the [web standalone check](#web-standalone-check) does with
`--runtime`), serves it on 127.0.0.1 and opens it in headless Chromium.
The standalone's main stack,
[`tools/ci/web-tests.livecodescript`](tools/ci/web-tests.livecodescript),
runs the test commands one after the other, each with the test runner's
set-up and clean-up, and writes their results to the browser's console.
A test that quits is told it did (the quit is cancelled), and a test
that never ends, or stops the engine, fails; the page is then opened
again at the next test. Tests that need what a page cannot have skip
there through the test library's requirements: sockets and other
programs (`sockets` and `shell` in
[`tests/_testlib.livecodescript`](tests/_testlib.livecodescript)), and
the IDE and the xTalk Builder compiler (the tests run in a
standalone).

```sh
python3 tools/ci/web_tests.py --runtime <web runtime> --bin linux-x86_64-bin
```

`--runtime` is the [web runtime](#14-building-the-web-engine) and
`--bin` a build output folder, with `lc-compile` and the development
engine that writes the standalone's startup data (`--engine` names
another). `--filter` takes a regular expression that the test's name must
match, `--timeout` is the seconds a test may take (120). Failures are
compared with
[`tools/ci/web-tests-baseline.txt`](tools/ci/web-tests-baseline.txt) as
the engine tests compare theirs: one not in it is run again on a page of
its own, and only reported as flaky when it then passes; else it fails
the check (exit code 1). `--update-baseline` rewrites the file. The log
(`--log`, by default `web-tests.log` in the work folder, `--work`) has
the output of every failed test and what the browser's console said
while it ran.

The Linux x86-64 package job runs it on its build and the web runtime
it packages.

### Android script tests

[`tools/ci/android_tests.py`](tools/ci/android_tests.py) runs the
xTalk Script tests of `tests/lcs` on an Android emulator, as the
[web engine tests](#web-engine-tests) run them in the web engine, once
with LiveCode 9.6.3's Android engine and once with OXT-Beyond's own, so
that what a stack would see differently with the other engine is known
before either is the default. `prepare` puts the tests beside the stack
that the [Android standalone check](#android-standalone-check) makes as
its "tests" probe: the checkout's `tests/` folder, with the xTalk
Builder modules compiled by the IDE's own `lc-compile` and the files of
the checkout that the tests read, and the extensions the tests load,
from the IDE's `Extensions` folder (one the IDE does not have is noted,
and the tests that load it fail). The IDE's builder builds the
standalone, whose main stack is named `StandaloneTestRunnerMainstack`,
as LiveCode's standalone test runner's is, so that tests needing the
IDE or the xTalk Builder compiler skip; its script,
[`tools/ci/android-tests.livecodescript`](tools/ci/android-tests.livecodescript),
copies the tests into the app's documents folder (so that a test can
write beside itself), runs the test commands one after the other, each
with the test runner's set-up and clean-up, and writes their TAP output
to the device's log.

```sh
python3 tools/ci/android_tests.py prepare --work <work> --ide <ide> [--engine 9.6.3]
python3 tools/ci/android_check.py ide --install <ide> --work <work> --sdk <sdk> --jdk <jdk> \
    --no-units --builds debug --probe tests [--android-engine beyond]
python3 tools/ci/android_tests.py run --work <work> --serial <serial> --sdk <sdk> --engine 9.6.3
python3 tools/ci/android_tests.py compare --old <work>/android-tests-9.6.3.json --new <work>/android-tests-beyond.json
```

`run` installs the package, starts it, and reads the log: a test that
never ends within `--timeout` seconds (120), or stops the app, fails,
and the app is started again at the next test (the runner keeps the
last test that began in a file of its own), at most `--restarts` times
(40). A test that quits is told it did: the quit is cancelled, as in
the web engine. The device's log is not lossless: Android can drop a
burst of lines while the app goes on (liblog does not wait for logd; in
run 43093019217 four tests' lines and a fifth's end were lost among
about 1,600 tests in four minutes), and such a
test looks as if it never ran or never ended, or, when a line of its
output is lost, as if that line was never said: a lost failure would
pass. The runner's `DONE` therefore says how many lines of output the
test gave, and a test that said nothing, or less than its `DONE` says,
while the app went on past it is run again: `run` starts the app with those tests' lines
in the launch's extra `oxttests_again`, which the runner reads with
`mobileGetLaunchData()`, says `AGAIN` with them, runs them alone and
says `END`, at most `--again-starts` times (3), each time with those
still lost. Their results are those of that run (a test whose output is
still short after them fails, and says how many lines were lost), and the log and the
job summary name them; an app that does not take the extra (it
resumes, or begins another test) stops the run, and what the device's log says of the lines it dropped (liblog's
entries in its events buffer, which is cleared when the run begins,
those of the app's processes marked "(the app)") goes into the log. With `--again-check`,
which the workflow passes, the app is started once more when no test was
lost, to run again the first test that passed (whose result stays that
of its first run), so that every run shows that the way back in works. Failures are compared with the engine's baseline,
`tools/ci/android-tests-baseline-<engine>.txt`, as the engine tests
compare theirs: one not in it fails the check, an entry that passed is
reported so that it can be taken out, and `--update-baseline` rewrites
the file. A line that starts with `- ` names a test that is not run with
that engine: `prepare --engine <name>` leaves it out of the package. It is
for a test of a fault in LiveCode 9.6.3's engine that writes past its
memory and lets the app go on, which can then stop in a later test that
the engine passes otherwise (as in run 51870063763), and for a test
that it never ends, which would be waited for until `--timeout`. A test
that always stops the app itself needs no such mark, as the app is
started again after it. `--check-engine <runtime>` first checks that the package's
engine is the one built here (as `android_check.py verify --engine`
does). `compare` says which tests fail with the second engine and pass
with the first, and which the other way round; it decides nothing
unless `--strict`.

The "Script tests on the emulator" jobs of the "Android engine" workflow
([`android-engine.yml`](.github/workflows/android-engine.yml)) run it
after the build jobs, each on an Android 13 emulator of its own: one with
LiveCode 9.6.3's engine and one with the engine built here. Each keeps its
result and logs as `android-script-tests-<engine>`, and a third job
compares the two, which decides nothing. The "Runtimes asset" workflow does
not wait for them: they are evidence about the engine, not a gate on the
asset.

A test that fails says why in the job's log as soon as it has failed. To
look at a few tests again without the rest, start the workflow by hand
("Run workflow") on the branch, with a part of their names as `filter`,
and with the id of an earlier run whose engine will do as `engine_run`:
nothing is built then.

When the app stops now and then, in one test or another, tick
`memory_check` there (`run --memory-check`). Android's own C library then
fills the memory that the app frees and keeps it for a while, so that a use
of it stops the app each time, and at the place that is wrong, and says it
when something was written past a block. In December 2026 a stack that was
used after it was deleted had stopped the app once in some 25 runs, in the
test after the one that did it; with the check it stopped in each run. The
check needs an emulator whose adb can be root (an image without Google Play).

`jni_check` (`run --check-jni`) has Android look at each call that the
engine makes into Java, and stops the app at a wrong one, as the sound
probe's `--check-jni` does ("JNI DETECTED ERROR IN APPLICATION" in the log):
a call with the Java environment of another thread, or with an object that
is gone, otherwise works most of the time. Both can be ticked at once.

On a phone in Arabic, Persian or Bengali, Java writes a number in other
digits than the 0 to 9 that the engine, SQLite and a page read, where nobody
asks it for those. The tests of what a phone tells the engine
(`core/engine/phone-commands`, `android-notifications` and
`android-browsers`) therefore run a second time, in the job of the engine
built here, with the app in Arabic: `android_tests.py run --language ar-EG
--only <regex>`. Android can have one app in another language than the phone
from version 13 on, and a run fails when the app itself does not say that it
is in that language. To run all tests in another language, start the
workflow by hand with a `language`.

An emulator is about fifteen times slower than a computer in the tests that
make many stacks, and a test is stopped after 60 seconds. A test that goes
through hundreds of cases therefore asks `TestTakesCase`
(`tests/_testlib.livecodescript`) before each one: a computer runs all of
them, and a phone one in several.

### IDE screenshots

[`tools/ci/ui_tour.py`](tools/ci/ui_tour.py) looks at the IDE's own
windows, which no other check does: the other checks run the engine with
`-ui` or with a test stack, and the palettes, the Inspector, the editors
and the dialogs are stacks with colours of their own. It sets the
system's appearance (`--appearance light` or `dark`: on macOS
`AppleInterfaceStyle`, on Windows the apps and system mode, on Linux the
Adwaita or Adwaita-dark GTK 2 theme of `gnome-themes-extra`, else a
gtkrc of plain colours), restores it at the end, and starts the
installed IDE as a user does with
[`tools/ci/ui-tour.livecodescript`](tools/ci/ui-tour.livecodescript)
named on the command line. The script opens the palettes, each section
of the Inspector, the script editor, the message box, each pane of
Preferences and each card of the Standalone Settings, LiveCode's
Dictionary (whose page must report the entries of both languages and
of the extensions' widgets and show the entry for `try`), its guides
(each once, and the Printing guide with its images), the text
dictionary (on its entry for `try`, whose bullets must show, as they
did not while the entries were read as native text instead of UTF-8,
and whose links of one word and of two must be linked whole),
the other editors and some dialogs one by one, shows two tooltips and a
shape of the Tools palette under the pointer, and snapshots the screen
around each. The snapshots stay in `<out>/shots`
and are printed into the output, from which
[`tools/ci/print_images.py`](tools/ci/print_images.py) rebuilds them.
A step that fails, or a script error in the IDE's windows, fails the
check. `--only` runs some of the steps, named as the script's `kSteps`
names them (for example `--only appearance,tooltip-tools`).

```sh
sudo apt-get install xvfb gnome-themes-extra gtk2-engines-pixbuf
python3 tools/ci/ui_tour.py --install <folder> --appearance dark --out <folder>
```

Every build runs it light and dark (pull requests, `main` and
releases): on the Windows staged IDE, the Linux packages and the Mac app
on both architectures. On the Macs, a pull request that changes nothing
of the IDE or of how macOS draws it leaves it out, with the IDE tour on
macOS 26: they are about half of each Mac test job, and GitHub runs five
macOS jobs of the account at a time. The job "Mac IDE changes" of
`build-macos.yml` decides from the files GitHub lists for the pull
request (`ide/`, `ide-support/`, `libgraphics/`, the engine's macOS
code, the tour and the workflow; `tools/ci/tests/test_mac_ide_changes.py`
holds the list to files that exist), and a list it could not get in full
takes them. The Linux and Windows builds still take them for every pull
request, the Mac test jobs still run the everyday tasks below, and the
builds of `main` take everything.
[`ui-tour.yml`](.github/workflows/ui-tour.yml) runs it on the packages of
a published release (by hand, for any tag, on all the machines or on one
of them), and on the latest release for a pull request that changes the
tour, where the release's own problems only warn.

The same tool runs
[`tools/ci/everyday-tasks.livecodescript`](tools/ci/everyday-tasks.livecodescript)
(`--script`): about fifty things a person does in the IDE, each through
the IDE's own windows with the system's mouse and keyboard where they
reach it (xdotool on Linux, `mouse_event` on Windows, CGEvent on macOS):
a new stack, each common control dragged from the Tools palette, edits in
the Inspector, a handler typed and applied in the Script Editor, a
compile error in its Errors pane and its fix, the handler run in browse
mode, the Message Box, undo and redo, copy, paste, duplicate, group,
ungroup and align, cards with the Project Browser, find and replace and a
breakpoint in the Script Editor, Save As, Close and Remove From Memory
and opening the stack again, Revert to Saved, a Dictionary search, an
image as a button's icon, the Geometry Manager, a preference changed and
restored, the Application Browser, and File > Save as Standalone
Application with the build stopped by an error part way (of the stack,
and of a stack whose file is named .mc): the stack is left as it was,
without the IDE's Answer and Ask dialogs in it. The last two tasks build
with the builder's dialogs on. One builds a stack to the end: the IDE
says the standalone was saved, the stack is as it was, and the standalone
is run, writes what it finds itself to be and quits. The other has the
builder look for its engine where there is none: its dialog says the
builder's whole sentence and the file it looked for, and the stack is as
it was. Each task asserts what a
person would see, waits for it rather than sleeping, and snapshots it
(`everyday-*.png`); `--only` runs the tasks up to the last one named.
Builds run it on Linux light and dark at once (two Xvfb screens), on
Windows light then dark, and on the Macs one appearance each (light on
Apple silicon, dark on Intel); `ui-tour.yml` runs it light and dark on a
release. Its snapshots go in the same artifact, under `everyday-light/`
and `everyday-dark/`.

```sh
sudo apt-get install xvfb xdotool gnome-themes-extra gtk2-engines-pixbuf
python3 tools/ci/ui_tour.py --install <folder> --script tools/ci/everyday-tasks.livecodescript \
  --appearance light --timeout 900 --out <folder>
```

What neither of them photographs,
[`tools/ci/ui_tour_more.py`](tools/ci/ui_tour_more.py) does, for a look
through all of the IDE: the menus of the menu bar and of the Script
Editor, open, with some of their submenus, and the right-click menus; the
Script Editor's panes and small dialogs; the Message Box's other pages;
every section of the Inspector for each kind of object; the answer and ask
dialogs in their other forms; and the file, colour and print dialogs, the
engine's own and the system's. A menu and a dialog of the system's hold
the engine while they are open, so the program opens, photographs and
closes those from outside, with the system's mouse and keyboard, and finds
them by what changes on the screen. Its steps are in
[`tools/ci/ui-tour-more.livecodescript`](tools/ci/ui-tour-more.livecodescript),
which uses the tour's own handlers; `--only` runs some of them. A step
that ends the IDE fails alone: the IDE is started again for the rest. The
pictures (about 325, `g01-*.png` to `g18-*.png`) have the same names and
show the same objects each time, so those of two builds can be compared.
No build runs it: `ui-tour.yml` does, by hand, with "pictures" at "added",
all of the steps or those named in "only", and its log has the pictures
too. With `--scale 150` (Windows; 125 and 200 too, and on Linux 200) the
system shows everything that much larger, as it does on many laptops, and
the pictures have the screen's own pixels: a blurred icon or a line of
uneven width shows there that no build machine's ordinary screen has.
In place of a release's tag, `ui-tour.yml` also takes the number of a
build's run, of main or of a pull request, and then photographs the
package that the run has kept. A "runner" with `-gtk3` at its end takes
the Linux package that is made with GTK 3. With a branch or a commit of
OXT-Beyond in "ide", the release gets the IDE of that
([`tools/ci/lay_ide.py`](tools/ci/lay_ide.py)): a change to the IDE's own
scripts and stacks can be looked at on a Mac and on Windows with no build.

```sh
sudo apt-get install xvfb xdotool imagemagick gnome-themes-extra gtk2-engines-pixbuf
python3 tools/ci/ui_tour_more.py --install <folder> --appearance dark --out <folder>
```

With each picture it measures the buttons and fields of the window in that
system's fonts, and at the end
[`tools/ci/ui_tour_words.py`](tools/ci/ui_tour_words.py) lists the words
that need more room than they have, that lie over others, or that can
hardly be read against what is behind them (the lines `WORDS ...` of
`tour.txt` and of the log). It is a list to look through, and nothing
fails for it. `--with-tour` ("pictures" at "all") runs the tour's own steps
too, and so looks at the words of all of the IDE's windows. Of two builds,
only what the first did not have:

```sh
python3 tools/ci/ui_tour_words.py <new folder> --before <old folder>
```

[`tools/ci/ui_tour_more_web.py`](tools/ci/ui_tour_more_web.py) takes the
same pictures of the web IDE, under the same names, in Chromium: the steps
are the desktop's, and what they ask of the system they ask of the page
([`ui-tour-more-web.livecodescript`](tools/ci/ui-tour-more-web.livecodescript)).
Some of the steps look for what only a desktop has, and say so; nothing
fails for that. `ui-tour.yml` runs it too, with "runner" at "web": on a
release's web IDE, or with a nightly, a commit of main or `main` as the tag
on the one that main's Web IDE run has kept. It needs Python's Playwright
with its Chromium.

```sh
python3 tools/ci/ui_tour_more_web.py --site OXT-Beyond-<version>-web-ide.zip --appearance dark --with-tour --out <folder>
```

To look through them, each of those jobs uploads the snapshots, with the
script's lines of each appearance (`tour.txt`), as an artifact of their
own, `ide-screenshots-<platform>` in a build
(`win-x86_64`, `linux-x86_64`, `linux-arm64`, `mac-universal-arm64`,
`mac-universal-x86_64`) and `ui-tour-<platform>-<runner>` in
`ui-tour.yml`, kept 14 days, and its job summary links the download.
Unzip it and open `index.html`: each window light and dark side by side,
each a link to the full-size snapshot, with the steps that failed and the
script errors at the top.
[`tools/ci/ui_tour_page.py`](tools/ci/ui_tour_page.py) writes that page
from the folder with `light/` and `dark/` (the tours' `--out`):

```sh
python3 tools/ci/ui_tour_page.py <folder> --title "Linux x86_64"
```

The newest snapshots of the builds of `main` are also on the branch
[`ide-screenshots`](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/tree/ide-screenshots),
where GitHub shows them with nothing to download: a page for each
platform with each window light and dark side by side, and at the top a
line for each platform with the build they came from. Every night, once
`main`'s builds have finished (see
[Continuous integration](#9-continuous-integration)), and when a run of a
build workflow on `main` that a push or a person started finishes,
[`ide-screenshots.yml`](.github/workflows/ide-screenshots.yml) runs
[`tools/ci/ide_screenshots_branch.py`](tools/ci/ide_screenshots_branch.py),
which downloads the newest `ide-screenshots-<platform>` artifact of each
platform from the builds of main and writes those pages, and replaces the
branch with one commit of them, pushed with `--force`: only the newest
are kept, so the branch (about 25 MB) does not grow. A pull request that
changes the workflow or the script tries them, as it stands in the pull
request, on the newest finished builds of its branch and uploads the
result, as the artifact `ide-screenshots-branch`, instead. The pull
request's own builds start at the same time, so those are of an earlier
commit (or there are none yet, for a new branch): this checks the steps,
not the screenshots, which the builds' own artifacts have.

```sh
GH_REPO=<owner>/<repo> python3 tools/ci/ide_screenshots_branch.py download <folder>
python3 tools/ci/ide_screenshots_branch.py pages <folder> <out>
```

#### The web IDE's screenshots

[`tools/ci/web_ide_tour.py`](tools/ci/web_ide_tour.py) does the same for
the web IDE (below, "The web IDE"): it opens a site that
`build_site.py` made in headless Chromium, at 1400 by 900, and walks
through the IDE as a user does on the web: the IDE as a first visit
shows it, a stack of the user, the Inspector, the Script Editor, the
Message Box, the Project Browser, a click in browse mode that opens the
page's answer dialog, the Dictionary, Preferences, the File menu and
the page made narrow. The tour is
[`tools/ci/web-ide-tour.livecodescript`](tools/ci/web-ide-tour.livecodescript),
which the script puts into a copy of the site's `ide.zip` as a script
library extension, so that the IDE loads it as it starts (the site
itself is not changed); the two talk through the page, which takes the
screenshots, clicks and keys the tour asks for. A step that fails, a
script error in the IDE, an error of the page or a page that does not
open fails the check. The screenshots go to `<out>/shots`, with
`<out>/index.html` to look through them, the tour's lines (`tour.txt`)
and what the browser's console said (`console.txt`). `--only` runs some
of the steps, as the script's `kSteps` names them.

```sh
python3 -m pip install playwright && python3 -m playwright install chromium
python3 tools/ci/web_ide_tour.py --site web-ide-site --out <folder>
```

[`web-ide.yml`](.github/workflows/web-ide.yml) runs it on a pull request
that changes the IDE, the web IDE or the web engine's sources, every
night on `main` when `main` has changed any of those, and by hand. It
builds the web IDE's engine from the checkout
(kept in a cache keyed by the trees it is built from, so a change to the
IDE's scripts alone builds nothing), makes the site from the Linux
x86_64 package of the newest release (or the tag it is given) with the
checkout's script-only IDE stacks over it, and uploads the screenshots
as the artifact `web-ide-screenshots`, which its job summary links. It
runs the tour twice, in a light browser and a dark one
(`--color-scheme dark`, the artifact `web-ide-screenshots-dark`): the web
IDE's page follows the browser's colour scheme, and the tour's last step
switches it to the other scheme and back. The job Web IDE small window
opens the IDE on pages smaller than Home (`--size 800x500` and
`640x480`) in Chromium and Firefox and runs the tour's first two steps.

### Installer

```bat
powershell -ExecutionPolicy Bypass -File tools\ci\build-installer.ps1
```

[`tools/ci/build-installer.ps1`](tools/ci/build-installer.ps1) compiles
[`Installer/oxt-beyond/oxt-beyond.iss`](Installer/oxt-beyond/oxt-beyond.iss)
with Inno Setup 6.3 or later over the staged layout (default
`dist\stage\OXT-Beyond-<ver>`) into
`dist\OXT-Beyond-<ver>-win-x86_64-setup.exe`, then rewrites
`dist\SHA256SUMS` over all files in `dist`. It looks for `ISCC.exe` in
`-Iscc`, the usual Inno Setup 6 folders, Inno Setup's uninstall
registration and `PATH`; if it finds none, it runs
`choco install innosetup -y --no-progress` (which needs Chocolatey and
administrator rights), unless you pass `-NoInstall`. The wizard images
are made from the icon art by
[`Installer/oxt-beyond/make-wizard-images.ps1`](Installer/oxt-beyond/make-wizard-images.ps1)
in a temporary folder (`-NoWizardImages` uses Inno Setup's own). Other
options: `-Stage`, `-OutDir`, `-Version`, `-BuildNumber` and `-LogFile`.
The `.iss` script can also be compiled on its own in the Inno Setup
IDE; it then reads the version from `ide/.version` and expects the stage
in `dist\stage`.

What the installer does:

- It has a fixed `AppId`, so a newer version replaces an installed one.
  Before installing over an older version it deletes the `Toolset`,
  `Extensions`, `Externals`, `Toolchain` and `Runtime` folders, so no
  file that the new version no longer ships is left behind. It deletes
  the dictionaries' data too (in
  `Documentation\html_viewer\resources\data`, the `api_livecode_script`
  and `api_livecode_builder` folders and the text dictionary's
  `api\exports\<xtalk|builder|datagrid>\resaved` folders), so an older
  version's entries do not show up next to the new ones. The entries a
  user adds to the text dictionary, in `api\exports\<...>\plugins`, stay.
- It installs for all users into `C:\Program Files\OXT-Beyond` (with
  administrator rights) or, if chosen on its first page or with
  `/CURRENTUSER`, for the current user into
  `%LOCALAPPDATA%\Programs\OXT-Beyond`.
- It shows `LICENSE` as the licence page, adds a Start menu shortcut
  and, optionally, a desktop shortcut, and optionally associates
  `.oxtstack` and `.oxtscript` files with `OXT-Beyond.exe "%1"` (program
  IDs `OXTBeyond.Stack` and `OXTBeyond.Script`; `.livecode` is left
  alone). The IDE no longer shows OpenXTalk Lite's own "File
  Associations" dialog on Windows (`ide/Toolset/home.livecodescript`),
  so it does not register `.rev`, `.livecode` or `.livecodescript`
  either.
- The IDE writes to some data files inside the program folder at run
  time. In an install for all users, the Users group gets Modify
  permission on these data files: the dictionary's
  `Documentation\html_viewer\resources\data\api\exports` folder, and
  `Toolset\palettes\updates\updatehistory\*.txt` (opened with `open
  file`, which opens a file for reading and writing); and
  `Toolset\palettes\updates\whatsnew.txt` if a package has one (none
  has since 0.2.7-rc.6.12: it held OpenXTalk Lite's notes of its own
  last update, which Preferences showed as the "Summary of last
  update"). No folder or file with stacks, scripts or programs is made
  writable, so the few places where the IDE saves stacks inside the
  program folder fail for standard users in an install for all users:
  the Report Builder plugin saving itself when it closes, *Plugin
  Settings* changes to the plugins that come with OXT-Beyond, and edits
  to the built-in image libraries (see the README's
  [known limitations](README.md#known-limitations-and-plans)). An
  install for the current user, or the portable zip, does not have this
  problem.
- The uninstaller removes the program files, shortcuts and file
  associations, but not the preferences, caches and logs in
  `%APPDATA%\OXT-Beyond` and `%LOCALAPPDATA%\OXT-Beyond`.
- Setup always writes a log to `%TEMP%`.

### Test the installer

```bat
powershell -ExecutionPolicy Bypass -File tools\ci\test-installer.ps1 -Setup dist\OXT-Beyond-<ver>-win-x86_64-setup.exe
```

[`tools/ci/test-installer.ps1`](tools/ci/test-installer.ps1) installs
the setup program silently for the current user into a new temporary
folder (`/CURRENTUSER /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /DIR=...`,
with the desktop shortcut) and checks the exit code. Then it puts
dictionary entries of an older version and text dictionary entries of
a user in the folder, installs again over them, as a newer version is
installed over an older one, and checks that the older version's
entries are gone and the user's are kept. It checks the key files, that
every staged file was installed with the same size, `.version`, the
uninstall registration, the shortcuts, the file associations and the
Modify permissions, runs the smoke test on the installed
`OXT-Beyond.exe`, then uninstalls silently and checks that everything
was removed. It refuses to run if OXT-Beyond is already installed for
your user, and it leaves the file associations out if `.oxtstack` or
`.oxtscript` already open with another program. It changes your user
account while it runs (registry, Start menu, desktop), so a test
computer or virtual machine is a good place for it. Options:
`-InstallDir`, `-Stage`, `-LogDir`, `-TimeoutSeconds` and
`-SkipSmokeTest`.

### Development and installed layouts

| | Development layout (your clone) | Installed layout (`dist\stage`, portable zip, installer) |
| --- | --- | --- |
| Engine | `win-x86_64-bin\LiveCode-Community.exe` | `OXT-Beyond.exe` at the root |
| IDE | `ide\` and `ide-support\`, where they are in the repository | `Toolset\`, `Plugins\`, `Resources\`, `Documentation\` |
| Externals and database drivers | `win-x86_64-bin\` | `Externals\`, `Externals\Database Drivers\`, `Externals\CEF\` |
| Extensions | the build's (`win-x86_64-bin\packaged_extensions`), then those in `ide\Extensions`; not the xTalk Suite extensions | `Extensions\`: the build's, those in `ide/Extensions` (OXT Lite functions, DevGuides alignment guides, Calendar, Pie Chart, macOS Native Tools) and the [xTalk Suite extensions](#xtalk-suite-extensions) |
| Standalone runtimes | the build's Windows x86-64 engine | `Runtime\Windows\x86-64\` from the build, and the other platforms from the runtimes asset |
| Version and build number | `ide\.version`, `ide\.buildnumber` (`0`) | `.version`, `.buildnumber` (the real build number) at the root |
| `revEnvironmentIsInstalled()` | false | true |
| Used for | working on the engine and the IDE | what users run; what CI tests |

OpenXTalk Lite's IDE was made for, and tested in, the installed layout, and
the IDE has code paths for each layout, so check IDE changes in both. To
run the installed layout without installing it, start
`dist\stage\OXT-Beyond-<ver>\OXT-Beyond.exe`; but make your changes in
the repository, not in `dist\stage`, which the next packaging run
replaces.

## 8. Troubleshooting

Look in `build-win-x86_64\msbuild.log` for the first `error` line; the
lines before it usually show which step failed.

**"Cannot locate a Cygwin installation".** Install Cygwin into
`C:\cygwin64` (section 2.5), or set `CYGPATH` to its root folder.

**flex, bison or `/usr/bin/...` "No such file or directory".** The
shell steps ran in the wrong bash. When Cygwin is not in `CYGPATH`,
`C:\cygwin64` or `C:\cygwin`, `invoke-unix.bat` falls back to the first
`cygpath.exe` on `PATH`, which is often Git for Windows' `usr\bin`, and
Git's bash has no flex or bison. Install Cygwin as described, and keep
Git's `usr\bin`, MSYS2 and Cygwin itself off `PATH`.

**Messages from WSL (Windows Subsystem for Linux) instead of Cygwin.** A
plain `bash` typed in `cmd.exe` usually starts
`C:\Windows\System32\bash.exe`, the WSL launcher, not Cygwin. When you
run shell commands by hand (such as the manual fetch in section 6), call
Cygwin's bash by its full path, `C:\cygwin64\bin\bash.exe`.

**Python errors while configuring**, such as `config.py and gyp need
Python 3.8 or later`, or a syntax error in gyp. That is an old Python,
often a Python 2.7 left first on `PATH` (or in `PYTHON`) from before gyp
moved to Python 3. Run `config.py` with a Python 3 (or set `PYTHON` for
`configure.bat`).

**MSB8036: "The Windows SDK version 8.1 was not found"** (or another
version). The projects do not name an SDK, so `make.cmd` passes one.
Set `WINSDK_VERSION` to an installed SDK and build again, for example
`set WINSDK_VERSION=10.0.17763.0`. The installed versions are the folder
names in `C:\Program Files (x86)\Windows Kits\10\Include`.

**Compile errors in Windows SDK headers.** Set `WINSDK_VERSION` to
`10.0.17763.0`, the SDK that CI builds with, and build again (section
2.1 has its component). A newer SDK may expose problems that have not
been seen before: 10.0.22621.0 failed with C2059 and C2238 in `winnt.h`
while compiling `kernel-installer` with the compiler of Visual Studio
2017, and has not been tried since. Please also report the error in an
issue.

**MSB8020: "The build tools for v143 cannot be found".** That toolset
is not installed in the Visual Studio that `make.cmd` picked. It is
Visual Studio 2022's own (`VC.Tools.x86.x64`); Visual Studio 2017 and
2019 do not have it. Add the components from section 2.1, or point
`VSINSTALLDIR` at the Visual Studio 2022 installation that has them. If
the message says v141, the projects are from before December 2026: run
`config.py` again.

**`atlbase.h` or `afxres.h` not found.** The ATL or MFC component is
missing (section 2.1).

**The build fails in a folder with spaces in its name.** Move or clone
the repository to a path without spaces, such as `C:\src\OpenXTalk-Beyond`.

**Downloading CEF fails**, or reports a SHA-1 mismatch
(`prebuilt\build-libraries-windows.ps1`). A mismatching file is deleted,
so running the script again retries the download. Behind a proxy or
firewall, download the file named in the message from
<https://cef-builds.spotifycdn.com> some other way and put it into
`prebuilt\build\windows\downloads`; the script checks its SHA-1 before
using it (section 6).

**"failed to find library OpenSSL-..." (or Curl, ICU, Thirdparty)
during the build.** The prebuilt libraries have not been built: run
`prebuilt\build-libraries-windows.ps1` (section 6). For a Debug build,
run it with `-Mode debug` as well.

**`build-libraries-windows.ps1` stops** with "NASM not found" (install
NASM), "No v143 toolset" or "cl.exe of MSVC ... (v143) is not first on
PATH" (the C++ build tools are missing: section 2.1), "cmake.exe not
found" (install CMake) or a missing Cygwin tool (add `make` to Cygwin,
section 2.5). ICU's configure and build run in Cygwin's bash; their
output, and `prebuilt\build\windows\icu-<triple>-build\config.log`, show
what went wrong.

**LNK1104: cannot open file `libcef.lib`, `libcrypto.lib` and so on.**
The prebuilt libraries are not unpacked for the configuration you are
building. Check that `prebuilt\unpacked\<Library>\x86_64-win32-v143_static_release`
(or `_debug` for a Debug build) exists. If in doubt, delete
`prebuilt\unpacked` and build again; the archives in `prebuilt\fetched`
are unpacked again. Folders and archives named `v141` are from before
December 2026: build the libraries again (section 6).

**LNK2038: mismatch detected for 'RuntimeLibrary'.** A Debug build found
a Release library, or the other way round, usually because a library was
copied into `prebuilt\unpacked` by hand. Delete `prebuilt\unpacked` and
build again.

**The command prompt closes when the build finishes.** Run
`cmd /c ..\make.cmd` rather than `..\make.cmd`.

**Packaging fails to download the runtimes asset**
(`oxt-runtimes-0.2.10.zip`). The download comes from this
repository's `runtimes-0.2.10` release (also in a fork, which needs
no copy of its own), so a failure is usually the network:
a proxy or firewall, or no access to `github.com` and its download
servers. Copy the file into the cache folder, where it is used without
downloading when its size and SHA-256 match (see
[External assets](#external-assets)), or package with
`-NoExternalAssets`. In CI, start the workflow by hand with
`no_external_assets`, or set the repository variable
`OXT_NO_EXTERNAL_ASSETS` to `1`.

**An external asset's size or SHA-256 does not match** ("expected ..."
in the message). The downloaded file is not the one the manifest pins,
and packaging stops. A cached copy that does
not match is downloaded again automatically; a fresh download that
does not match means the published file has changed or the download was
tampered with. Report it; do not update the manifest to match a file
you have not checked.

**`package-windows.ps1` finds no Python 3.** Install Python 3 (section
2.6) or pass `-Python C:\path\to\python.exe`.

**`build-installer.ps1` cannot find `ISCC.exe`.** Install Inno Setup 6.3
or later (section 2.7) or pass `-Iscc C:\path\to\ISCC.exe`. The automatic
Chocolatey install needs Chocolatey and an elevated prompt.

**`test-installer.ps1` refuses to run.** OXT-Beyond is installed for
your user. Uninstall it first, or run the test in another account or on
a test computer.

### Line endings

With Git for Windows' default `core.autocrlf=true`, text files are
checked out with Windows (CRLF) line endings. This is the configuration
the existing builds used. Whatever your setting, `.gitattributes` forces
Unix (LF) line endings for the files that bash reads, such as `*.sh`,
`*.inc`, `prebuilt/versions/*` and `prebuilt/SHA256SUMS`, and Windows
(CRLF) line endings for `*.bat` and `*.cmd` files, which `cmd.exe` can
misread otherwise.

If bash reports `$'\r': command not found`, a shell script has CRLF line
endings, usually because it was edited with a Windows editor or the tree
did not come from `git clone`. Restore it with
`git checkout -- <file>`, and save shell scripts with LF line endings.
Do not change `core.autocrlf` in an existing clone; if you want a
different setting, make a fresh clone.

## 9. Continuous integration

The workflow [`.github/workflows/build-windows.yml`](.github/workflows/build-windows.yml)
("Build (Windows)") builds OXT-Beyond on GitHub's `windows-2022`
runners. It runs on every pull request to `main`, on `main` every night
([Builds of main](#builds-of-main)) and when started by hand from the
Actions tab; for a release,
[`release.yml`](#10-making-a-release) calls it (not on tags of its own).
A pull request that changes nothing a platform's build uses
starts no build of that platform: documentation (the Markdown files at
the top of the repository, the issue forms and the pull request
template), the workflows and scripts that build nothing (`release.yml`,
`runtimes.yml`, `tag-release.yml`, `web-prerelease.yml`, the screenshot and check-by-hand
workflows, `ci-checks.yml` and `tools/ci/tests`), and what only the
other platforms use (their build workflows, the `.ps1` scripts for
Windows, and so on). Each build workflow lists these in its
`paths-ignore`; a file that is not listed starts the build, and
`tools/ci/tests` checks that no list has a file its own workflow uses.
The dictionary and guides in `docs/` are built into the IDE, so changing
them still starts the builds.

"CI checks" ([`.github/workflows/ci-checks.yml`](.github/workflows/ci-checks.yml))
runs on every pull request and push to `main`, on one Linux runner, with
nothing built:

- [actionlint](https://github.com/rhysd/actionlint) on every workflow;
- the unit tests of the CI scripts in `tools/ci/tests`
  (`python3 -m unittest discover -s tools/ci/tests`, which needs PyYAML;
  the AppImage tests also need squashfs-tools and gpg, and skip without
  them except in CI, where they fail). CI runs them several at a time
  with [`tools/ci/run_ci_tests.py`](tools/ci/run_ci_tests.py), which
  keeps the tests of a class or module with fixtures of its own in one
  process and reports as unittest does: about 2.5 minutes instead of 19
  on a Mac runner's three cores, December 2026;
- the changelog fragments (`tools/ci/changelog.py check`, see
  [changelog/README.md](changelog/README.md));
- the docs' branding (`tools/ci/doc_branding.py check`);
- the modification notices (`tools/ci/modification_notices.py check`,
  see [NOTICE-OF-MODIFICATIONS.md](NOTICE-OF-MODIFICATIONS.md));
- that no more calls of the engine than before are noted as `UNCHECKED`
  (`tools/ci/unchecked_calls.py check`, see
  [Memory](docs/development/memory-and-failures.md));
- and, as a warning only, how far the runtimes asset is behind
  (`tools/ci/runtimes_provenance.py`).

It downloads its pinned actionlint with `gh`, through GitHub's API, and
from the release's web address (`github.com/.../releases/download`) only
when `gh` fails, and checks the archive's SHA-256 either way. On
9 November 2026 the web address answered `504 Gateway Time-out` to the
runners on and off for an hour, which ended three of these jobs before
any check ran. The unit tests take nearly all of the job's time, which
has grown with them: 584 s for 1,716 tests in early November 2026, and
4,147 tests in about 19 minutes on 1 December 2026, when the job's limit
went from 20 minutes to 40 (and that of the same tests on macOS, in
`ci-checks-other-os.yml`, from 30 to 60: they took 28 to 29 minutes there).

Among them is the map of the engine
([`tools/ci/tests/engine_map.py`](tools/ci/tests/engine_map.py)): every
source file of `engine/`, its part of the engine, the platforms and
products that compile it (as gyp works them out), what it includes, and
which files use each variable of `globals.h`. The job's summary shows it.
`test_engine_map.py` fails when a pull request makes the engine harder to
take apart: a new variable in `globals.h`, a file all platforms share that
includes one platform's own header, a file of the script language that
includes another part of the engine
([`docs/development/script-pipeline.md`](docs/development/script-pipeline.md)),
a header that includes itself through
others, a source no build compiles, or a listed file that is not there.
What there was of each in December 2026 is in `engine-map-baseline.json`.
Locally it takes about eight seconds, on Linux or a Mac (gyp runs Unix
shell commands for some of the platforms, which Windows has not):

```sh
python3 tools/ci/tests/engine_map.py report --out /tmp/engine-map.md
python3 tools/ci/tests/engine_map.py check
python3 tools/ci/tests/engine_map.py update   # when a new entry has to be
```

"gyp output compare" ([`.github/workflows/gyp-compare.yml`](.github/workflows/gyp-compare.yml))
runs on a pull request that changes gyp itself (`gyp/`, `config.py`,
`config.sh`): it writes the projects of every platform on one
Linux machine with the base branch's gyp and with the pull request's
([`tools/ci/gyp_compare.py`](tools/ci/gyp_compare.py)), and fails when
they differ in more than the order of lines or words, or when the new
gyp writes different projects from one run to the next. A platform that
the pull request adds has nothing to be compared with, and is only
named. It proved the
move of gyp from Python 2.7 to Python 3 (December 2026), and its
artifact holds both sets of projects. Locally, from the root of the
tree:

```sh
python3 tools/ci/gyp_compare.py generate --python python3 --out /tmp/gyp-a
# ... change gyp ...
python3 tools/ci/gyp_compare.py generate --python python3 --out /tmp/gyp-b
python3 tools/ci/gyp_compare.py diff /tmp/gyp-a /tmp/gyp-b
```

It follows this guide:

1. It reads the product version from `ide/.version` (a tag build fails
   straight away if the tag is not `v` followed by that version) and
   sets `OXT_BUILD_NUMBER` to the UTC time of the commit
   (`YYYYMMDDHHMM`), so every file of every platform's build of the
   commit has the same build number, the one `release.yml` gives a
   release of it.
2. Before the long build, it runs `tools/ci/check_ide_stacks.py` with
   the runner's Python 3.8 or later: every script patch of
   `tools/oxt/ide-stack-patches` is applied to the binary IDE stacks (see
   [Working on the IDE](#11-working-on-the-ide)).
3. It checks that the runner's Visual Studio 2022 has the components of
   section 2.1 with `tools/ci/install-vs-components.ps1` (the image has
   them; the script would add what it no longer has), checks that the
   image's Python is Python 3.8 or later (gyp and `config.py` run on it)
   and installs Cygwin. It takes the prebuilt libraries (section 6) from
   its cache, or, when their versions, build script or sources changed,
   installs NASM and builds them with
   `prebuilt/build-libraries-windows.ps1` (OpenSSL, curl, ICU and CEF,
   then Thirdparty, Release x86_64, about 40 minutes) and caches them;
   then it fetches them from there (`PREBUILT_STRICT=1`: an archive that
   had to be downloaded instead would fail the step).
4. It configures and builds Release x64 with `tools/ci/build-windows.ps1`
   and Windows SDK 10.0.17763.0, and checks the result with
   `tools/ci/verify-build.ps1`.
5. It packages with `tools/ci/package-windows.ps1`, with the
   documentation of the job Docs and the web runtime of the job Web
   (both below): the installed layout
   in `dist\stage\OXT-Beyond-<ver>` and the portable, binaries and
   symbols zips. The external assets' archives are cached from
   `prebuilt\fetched-assets\*.zip` between runs, keyed on the manifest. They
   are left out (`-NoExternalAssets`, with a warning in the run) when
   the workflow is started by hand with the input `no_external_assets`,
   or when the repository variable `OXT_NO_EXTERNAL_ASSETS` is `1`, for
   example while a new asset is not published yet. Release builds (the
   runs `release.yml` calls, its dry runs included) always include them.
   The files of the
   [xTalk Suite extensions](#xtalk-suite-extensions) are cached in
   `prebuilt\fetched-assets\xtalk`, keyed on their manifest, once a
   package has them all; they are
   left out with the input `no_xtalk_extensions` or the variable
   `OXT_NO_XTALK_EXTENSIONS`, except in release builds, which also write
   `OXT-Beyond-<ver>-xtalk-sources.zip` (see
   [xTalk Suite extensions](#xtalk-suite-extensions)), the one copy of it
   that a release carries for all platforms.
   `tools/ci/check-extension-imports.ps1` then checks that every Windows
   DLL under `Extensions` finds its imports.
6. It runs the [smoke test](#smoke-test) on the portable zip (including
   the xTalk Suite extensions), the
   [standalone check](#standalone-check) on it (a Windows x86-64
   standalone built and run), the
   [IDE compile check](#ide-compile-check) on the staged layout, the
   [engine tests](#engine-tests) on the build output, builds
   the [installer](#installer) and [tests it](#test-the-installer):
   install for the current user, smoke test of the installed program,
   uninstall. Then the [web standalone check](#web-standalone-check)
   makes an HTML5 standalone with the staged IDE and opens it in
   headless Chromium.

It uploads six artifacts:

- `OXT-Beyond-win-x86_64`: when every step succeeds, the files in
  `dist\` (the installer, the three zips, in release builds the xTalk
  sources zip, and `SHA256SUMS`; not the staged folder), kept for 30
  days;
- `OXT-Beyond-<ver>-win-x86_64-setup.exe`: the same installer alone and
  not zipped (uploaded with `archive: false`, so the artifact is the
  file and takes its name), for trying a build without downloading the
  whole set; kept for 14 days, and never part of a release;
- `release-inventory-win-x86_64`: where every binary of the package came
  from (`tools/ci/release_inventory.py`), kept for 30 days;
- `ide-screenshots-win-x86_64`: the IDE tour's screenshots (see
  [IDE screenshots](#ide-screenshots)), kept for 14 days;
- `build-logs-win-x86_64`: `msbuild.log` and the logs of packaging, the
  smoke test, the standalone check, the IDE compile check, the engine
  tests and building and testing the installer, kept
  for 14 days and uploaded even when the build fails;
- `prebuilt-libraries-win-x86_64`: the prebuilt library archives the
  build used (OpenSSL, curl, ICU, CEF and Thirdparty, Release x86_64;
  see [Prebuilt libraries](#6-prebuilt-libraries)), kept for 30 days.

A second job, "Build win-x86", builds the 32-bit engine the same way
(`prebuilt/build-libraries-windows.ps1 -Arch x86`, `BUILD_PLATFORM`
`win-x86`, with its own cache) for its standalone runtime. It checks it
like the x86-64 build (`verify-build.ps1`, the smoke test and the engine
tests, as 32-bit programs, and the [standalone check](#standalone-check)
with a standalone built from its runtime and run) and uploads `win-x86-bin`
without its `.pdb` files as the artifact `OXT-Beyond-win-x86-bin` (the
`.pdb` files as `OXT-Beyond-win-x86-symbols`). It is not packaged: the
packages take its runtime from the runtimes asset (see
[External assets](#external-assets)).

When a step fails, a "Failure diagnostics" table in the job summary
shows which step it was. Downloading artifacts requires a GitHub
account. Public downloads are Releases.

The badges at the top of the [README](README.md) and the
[Actions tab](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/actions)
show the state of the latest runs.

Dependabot ([`.github/dependabot.yml`](.github/dependabot.yml)) checks
every week for newer versions of the GitHub Actions the workflows use
and opens one pull request (`ci: bump the github-actions group ...`)
with all of them; like any pull request, it is merged once the three build
workflows pass. Nothing else is tracked: the build's sources and
prebuilt archives are pinned in the repository.

The Linux workflow ([`.github/workflows/build-linux.yml`](.github/workflows/build-linux.yml),
"Build (Linux)") builds x86-64 and arm64 in an Ubuntu 20.04 container
(see [Building on Linux](#12-building-on-linux)). Its jobs "Package
linux-x86_64" and "Package linux-arm64" then make and test the
[Linux package](#linux-package) of each architecture on `ubuntu-24.04`
and `ubuntu-24.04-arm` (the [standalone check](#standalone-check) among
the tests) and upload them as the artifacts `OXT-Beyond-linux-x86_64`
and `OXT-Beyond-linux-arm64`; the header of the workflow file lists
their steps. Its job "Build linux-x86"
builds the 32-bit engine for its standalone runtime in a Debian 11 i386
container (`tools/ci/i386-container.sh`: Ubuntu has no i386 images
after 18.04, and Debian 11 has the same glibc 2.31 floor), checks it
as the other legs do, plus the standalone check, and uploads
`OXT-Beyond-linux-x86-bin`; it is not packaged either. It takes the same `no_external_assets` and `no_xtalk_extensions`
inputs and repository variables as the Windows workflow.

The workflow [`.github/workflows/linux-gtk3.yml`](.github/workflows/linux-gtk3.yml)
("GTK 3 build (Linux)") does for GTK 3 what the Linux workflow does for
GTK 2: it builds x86-64 and arm64, puts their packages through the same
checks, and uploads them as the artifacts `OXT-Beyond-linux-x86_64-gtk3` and
`OXT-Beyond-linux-arm64-gtk3`. A push to `main` starts none of it. The
nightly build starts one for its commit, a release takes that one or makes
its own, and a pull request runs it when it changes what the two builds do
each in their own way: see [The GTK 3 build](#the-gtk-3-build).

The macOS workflow ([`.github/workflows/build-macos.yml`](.github/workflows/build-macos.yml),
"Build (macOS)") builds arm64 on `macos-15` and x86_64 on
`macos-15-intel` (see [Building on macOS](#13-building-on-macos)), when
the other two run. Its
job "Package mac-universal" joins the two into one universal
[macOS app](#macos-app), signed ad hoc, and uploads it as the artifact
`OXT-Beyond-mac-universal`; "Test mac-universal (arm64)" and "(x86_64)"
then install it from the disk image on each architecture and test it
(the signature, the smoke test, the IDE compile check, a standalone,
the IDE started as a user starts it, the field speed check with the Mac
light and dark, and the [IDE screenshots](#ide-screenshots); see [macOS app](#macos-app)). The IDE start
([`tools/ci/mac_ide_start.sh`](tools/ci/mac_ide_start.sh)) runs the app
with its home stack, menu bar and palettes and fails if it is not still
running after 90 seconds, printing the faulting thread of the crash
report macOS wrote; every other step runs the engine with `-ui` or with a
test stack of its own.

Each build workflow also watches the IDE start for "ghost windows", a
window other than the splash that comes up and goes again while the IDE
starts: [`tools/ci/startup_windows.py`](tools/ci/startup_windows.py)
watches the window manager's list on Linux (in
[`tools/ci/linux_ide_start.sh`](tools/ci/linux_ide_start.sh)), each
top-level window of the IDE's process shown and hidden on Windows (the
step "Start the IDE" of `build-windows.yml`, after the IDE screenshots),
and the IDE's windows on the screen on macOS (in `mac_ide_start.sh`), and
the step fails on one. The Raspberry Pi OS check on a pull request and the
media check, which start a package the change did not build, report them
as a warning (`OXT_GHOST_WINDOWS=warn`).

The Linux build also starts the IDE with plugins that open with it
([`tools/ci/ide_start_plugins_check.py`](tools/ci/ide_start_plugins_check.py)):
none, one with a window, and three that put the Tools palette away. The
palette must be on the screen in the end unless the plugin put it away,
and the menu bar must come before the plugin's window. It runs on any
extracted Linux package, in about a minute.
The repository variables `OXT_NO_EXTERNAL_ASSETS` and
`OXT_NO_XTALK_EXTENSIONS` work there too.

Each build workflow also runs the job "Docs"
([`.github/workflows/docs.yml`](.github/workflows/docs.yml)): on one
`ubuntu-24.04` runner, in a few minutes, it generates the
[documentation](#documentation) with `tools/ci/build_docs.sh` and
uploads it as the artifact `OXT-Beyond-docs-<windows|linux|macos>`
(30 days), which the jobs that package put into their checkout. It keeps
the sources of the xTalk Suite extensions that it downloads in the
Actions cache for the next build. The
Windows build waits for it before it starts; the Linux and macOS
package jobs need it. When it fails, they fail too.

Each build workflow also runs the job "Web"
([`.github/workflows/web.yml`](.github/workflows/web.yml)), which builds
the web runtime in an Ubuntu 22.04 container (see
[Building the web engine](#14-building-the-web-engine)) and uploads it
as the artifact `OXT-Beyond-web-<windows|linux|macos>` (30 days); the
jobs that package install it in `Runtime/Emscripten/js` (with
`OXT_WEB_RUNTIME`), and fail when it failed, as for the job Docs. It
takes the runtime from the Actions cache when nothing it is built from
changed (the top-level folders and files of the repository but `ide`,
`ide-support`, `docs`, `tests`, `tools`, `Installer`, `.github` and the
Markdown files, and `tools/ci/build-web.sh`), so a commit that changes
only those builds nothing; otherwise it takes the libraries, the
Emscripten SDK and ccache's cache of the compiled files from the cache,
and builds the engine. In the Linux workflow it also runs the
[web standalone check](#web-standalone-check) on the runtime, in the job
"Web runtime check", in Chromium, Firefox and WebKit. WebKit's web
process now and then crashes under the check where the next run passes,
so in WebKit a check that fails runs once more
([`tools/ci/retry_check.py`](tools/ci/retry_check.py), which keeps the
first try's files in `try-1` of the uploaded folder and gives a
warning), and the job fails only when both tries fail. Each try has a
time limit: one that hangs is stopped, with a list of what it was
running, and the next one runs. The web IDE's soak and xTalk Suite
checks (`web-ide.yml`) do the same in WebKit.

The Linux and macOS builds also upload their build outputs, without the
build's own tools (GENTLE among them, which may not be redistributed;
see `tools/ci/list_build_tools.py`), as `OXT-Beyond-<platform>-<arch>-bin`
and their debug symbols as `-symbols` (30 days); their logs are kept for
14 days. The checks of all three workflows are required for pull
requests into `main`: "Build win-x86_64", "Build linux-x86_64", "Build
linux-arm64", "Package linux-x86_64", "Build mac-arm64", "Build
mac-x86_64", "Package mac-universal", "Test mac-universal (arm64)" and
"Test mac-universal (x86_64)". The 32-bit builds, "Build win-x86" and
"Build linux-x86", run with them but are not in that list.

The Linux package of each architecture is made once and checked side by
side (since 2026-12-09; the one job before took about 100 minutes on
x86_64): "Make package linux-<arch>" makes the archives, the server zip
and the AppImage and uploads them as `OXT-Beyond-linux-<arch>-unchecked`
(3 days); "Package checks linux-<arch> (<part>)" runs the checks on
them, each part (system, web, ide and, on x86_64, learn) on a runner of
its own, every check in exactly one part; and "Package linux-<arch>",
the required check, fails unless the package was made and every part of
its architecture passed, and only then uploads `OXT-Beyond-linux-<arch>`
(with the Stack Player's zip that the web part made and checked). So a
failed or skipped part fails the required check, and the package is
still uploaded only when all its checks passed
(`tools/ci/tests/test_linux_package_split.py`).

On macOS the engine tests of each architecture run in "Engine tests
mac-<arch>", on the build's artifact, beside the package and its tests
instead of at the end of the build, which the package waited for (9
minutes on Apple silicon, 17 on Intel). The build job is "Compile
mac-<arch>", and the required check "Build mac-<arch>" fails unless the
builds and their engine tests passed
(`tools/ci/tests/test_mac_engine_tests_job.py`).

A draft pull request builds none of the three: each workflow's first
job, "Draft check", asks GitHub whether the pull request is a draft and
the rest skip, and marking it ready for review starts them. So that a
draft never looks all green, the workflow
[`draft-status.yml`](.github/workflows/draft-status.yml) gives its newest
commit the pending status "Platform builds", which turns to success when
the pull request is ready. A newer commit to a pull request or branch
cancels the older one's run; `main`'s builds are never cancelled, since
the nightly and the release come from them: a new one waits for the one
that is running to finish, and of several waiting only the newest runs.

The same first job skips the rest when the pull request's last finished
round tested the same change and passed (since 25 December 2026): a push
that only takes in `main`, or only rewords a changelog line, used to
build and test again what had just passed. The round's result is kept
when it is at most 24 hours old and the pull request changes the same
files that the workflow uses, each with the same content before and after,
as it did then; [`tools/ci/kept_result.py`](tools/ci/kept_result.py) says
how it is compared. A file that `main` has changed too builds again, and
so does anything that cannot be told for certain. A notice on the run's
page, and its summary, name the run whose result was kept, which has the
packages; "Re-run all jobs" on that page builds after all. What is not
tested again is the change on top of what other pull requests brought to
`main` since: `main`'s builds of the night test that
([Builds of main](#builds-of-main)). "Android engine" does the same with
the files that the engine is built from and that its tests read
([`tools/ci/android_runs.py`](tools/ci/android_runs.py)). No result is kept
where the branch protection of `main` waits for checks by name: a skipped
job of a matrix reports none under its own name, and the pull request would
wait for it for good.

The unit tests of the CI scripts run on Linux on every pull request
(`ci-checks.yml`), and on Windows and macOS only when something under
`tools/`, `util/`, `.github/workflows/` or `.github/actions/`, or
`engine/src/async-core*`, changes (`ci-checks-other-os.yml`).

Those short jobs, each workflow's "Draft check" (Android engine's "What
the change needs") and draft-status's "Platform builds status", can run on a
self-hosted runner on the maintainer's own Linux PC (since 2026-11-21): on
that day the few-second jobs waited 15 to 66 minutes for one of GitHub's
machines, and every build of a pull request waited behind them. A job goes
there only while the repository variable `PC_RUNNERS_LINUX` is `on`, and only
for a push, a dispatch, or a pull request from a branch of this repository; a
pull request from a fork, and every other event, runs on GitHub's
`ubuntu-24.04` as before. No other job names a self-hosted runner.
`tools/ci/tests/test_pc_runners.py` holds all of this by evaluating each
`runs-on` the way Actions does. The runner's setup (a service under its own
account with no sudo, a hard CPU and memory cap, nothing on the screen) is
the xTalk Suite's `tools/pc-runners/`, described in its
`docs/PC-RUNNERS.md`. A job sent to the PC waits for it, so before the PC is
off for long, set the variable to anything but `on`.

The workflow [`.github/workflows/runtimes.yml`](.github/workflows/runtimes.yml)
("Runtimes asset") is only started by hand: it makes the runtimes asset
from the outputs of one Windows and one Linux run, and optionally an
"Android engine" run, and can publish it (see
[External assets](#external-assets)).

The workflow [`.github/workflows/ide-screenshots.yml`](.github/workflows/ide-screenshots.yml)
("IDE screenshots (branch)") runs every night once `main`'s builds have
finished, and keeps the newest IDE screenshots
of each platform on the branch `ide-screenshots` (see
[IDE screenshots](#ide-screenshots)).

### Builds of main

A merge starts no build of `main` (since 25 December 2026; no macOS build
since earlier that month). It tested again what the pull request's own
round had passed, which took about nine machine hours a merge. CI checks
still run on every merge, and `main` is built once a night: the
[nightly build](#nightly-builds)'s cutoff, at 06:23 UTC, starts each of
the four build workflows (the [GTK 3 build](#the-gtk-3-build) is one of
its own) on `main` when `main` has changed a file it uses
since its last run there ([`tools/ci/nightly.py`](tools/ci/nightly.py),
[`tools/ci/mac_nightly.py`](tools/ci/mac_nightly.py)). On the same terms
it starts the checks that make no package, "Web IDE screenshots",
"Android engine" and "Android builder"; the nightly does not wait for
those.

Two merges that work apart but not together, which neither pull request's
round could see, therefore show in the next pull request that builds
(each is tested merged into the newest `main`) or in the night's runs.

- "Tag a release" starts the builds that the commit it tags has none of.
- Anyone may start one from the Actions tab (Run workflow, on `main`), to
  have `main`'s packages sooner.
- One kind of merge still starts the three builds at once: a change to
  what the libraries and downloads in the Actions cache are made from
  (`prebuilt/`, `thirdparty/`, `gyp/`, the pins in
  `tools/oxt/external-assets.json` and `tools/oxt/xtalk-extensions.json`,
  and so on; the workflows' push `paths`). Pull requests take those from
  `main`'s runs, and each would make them again until the night, 20
  minutes on an Intel Mac.
  `tools/ci/tests/test_build_paths.py` holds the lists to the cache keys.

## 10. Making a release

Releases are built by CI from a tag: the workflow
[`.github/workflows/release.yml`](.github/workflows/release.yml)
("Release") builds, packages and tests Windows, macOS and Linux (with GTK 2
and with GTK 3) from the tagged commit and publishes one GitHub Release with
the files of all of them. The product version is the content of `ide/.version` (for
example `0.1.0`); the tag is `v` followed by it (`v0.1.0`). The engine
version in the `version` file (9.7.1-BeyondEngine, build 25923; 9.7.1-OXT
until 0.2.7-rc.6.12) is separate:
change it only when the engine changes, and then also check
`tools/ci/verify-build.ps1` and the smoke test, which compare against
it.

1. Make sure the external assets in `tools/oxt/external-assets.json`
   are published (see [External assets](#external-assets)); packaging
   fails without them. Rebuild the runtimes asset whenever a commit
   since the pinned one changed the engine's source
   (`python3 tools/ci/runtimes_provenance.py` lists them; the CI checks
   show the same list): run the "Runtimes asset" workflow with
   `publish` on the latest commit of `main` whose Windows and Linux
   builds passed, labelled with the version being released, pin the
   entry its summary shows in a pull request and merge it (see
   [Making the runtimes asset](#external-assets)). Every release then
   carries the other platforms' runtimes of its own engine; "Tag a
   release" refuses to tag while the pinned asset is older than the
   engine's source. It also refuses while the xTalk Suite has an
   extension OXT-Beyond does not offer: `python3 tools/oxt/xtalk_suite.py
   status` says so, and names the members with newer files; take both
   with `update` and merge that first (see
   [xTalk Suite extensions](#xtalk-suite-extensions)).
2. Set `ide/.version` to the new version, for example `0.1.0`, or
   `0.1.0-beta.1` for a pre-release. Update the README's status and
   limitations if they changed. Leave `ide/.buildnumber` at `0`.
   `ide/.codename` holds the release name ("Frankenstein" for 0.2.1 to
   0.2.7-rc.5, "Bug Hunt" for 0.2.7-rc.6 to 0.2.7-rc.6.19, "Make It So"
   for 0.2.7 and kept for 0.2.8-dp.1, 0.2.8-dp.2, 0.2.8-dp.2.1,
   0.2.8-dp.3, 0.2.8-dp.4, 0.2.8-rc.1, 0.2.8-rc.2, 0.2.8, 0.2.9 and
   0.2.10), which the About window shows and the GitHub release's title
   carries; change it for a release with a new name, together with its
   artwork (`Installer/oxt-beyond/branding/README.md`).
   Fold the pull requests' changelog fragments into the "Unreleased"
   section of [CHANGELOG.md](CHANGELOG.md) with
   `python3 tools/ci/changelog.py fold`, which deletes them
   ([changelog/README.md](changelog/README.md)), then make that
   section the version's, at the top of CHANGELOG.md: one line per
   change, each ending with the number of the pull request that made it,
   in the order the pull requests were merged.
   To say on the release's page what it changes, in words, write
   `docs/releases/<version>.md`: it starts with a heading
   (`## What changed`), names no authors, and goes between the notes'
   opening lines and the downloads. Without the file the page has only
   GitHub's list of the pull requests, which the first release of a
   repository has not.
   Run `python3 tools/oxt/legacy_todo.py` so that
   [LEGACY-TODO.md](LEGACY-TODO.md) lists the notes, and their lines, of
   the code being released.
3. Merge that change into `main` through a pull request and wait for the
   checks of all three build workflows to pass. (A merge starts no build
   of `main`: they run every night, the GTK 3 build too, and "Tag a
   release" starts those its commit has none of; to have them sooner, run
   it at once, or start the four build workflows on `main` from the
   Actions tab.)
4. Do a [dry run](#dry-run) on `main` and look at its release files and
   notes (recommended; it takes as long as a release).
5. Tag the merged commit and push the tag:

   ```bat
   git checkout main
   git pull
   git tag -a v0.1.0 -m "OXT-Beyond 0.1.0"
   git push origin v0.1.0
   ```

   Without the right to push tags (from a cloud session, for example),
   wait until the build workflows have passed on `main`'s latest
   commit and run the "Tag a release" workflow
   ([`.github/workflows/tag-release.yml`](.github/workflows/tag-release.yml))
   on `main` instead: it tags that commit `v<ide/.version>`, refuses a
   tag that exists already, a runtimes asset older than the engine's
   source, a list without one of the xTalk Suite's extensions (both step
   1) or a commit whose builds did not pass, and
   starts `release.yml` on the new tag, which then does what step 6 says.
   (When the commit has no build of a platform, because no night has
   built it yet or because it changed nothing that build uses, it starts
   that build on `main` instead; run it again once they have passed, about
   two hours later.)

6. The tag starts `release.yml`:
   - **Prepare the release** checks `ide/.version` and that the tag is
     `v` followed by it exactly (a tag that is not stops the run before
     anything is built), stops if a release of the tag is published
     already, and chooses one build number (the UTC time of the commit,
     `YYYYMMDDHHMM`) for every platform. It then looks for `main`'s
     builds of the commit: for each platform, a run of its build workflow
     on `main` for this very commit (the night's, or a run by hand there)
     that passed, left nothing out of its packages, and still has them
     (artifacts are kept 30 days), waiting for one that is still running.
     Such a build made the same packages a release build would (same
     workflow, same build number, every asset and extension, and the
     xTalk sources zip), so that platform is **not built again**: publish
     takes its packages from that run. "Tag a release" tags only a commit
     whose builds all passed, so its releases normally build no
     platform again (only the Web IDE job below runs in every release).
   - **Windows**, **Linux**, **Linux with GTK 3** and **macOS**, for each
     platform with no such build of `main`, run `build-windows.yml`,
     `build-linux.yml`, `linux-gtk3.yml` and `build-macos.yml` as reusable
     workflows, with
     every build, package and test job they run for a pull request (the
     jobs show as "Windows / Build win-x86_64" and so on), as release
     builds: the external assets and xTalk Suite extensions are always
     included, and the Windows job writes the xTalk sources zip.
   - **Web IDE** runs `web-ide.yml` as a reusable workflow with its input
     `release` (its jobs show as "Web IDE / Web IDE engine" and so on).
     It runs in every release, because no build of `main` makes it, and
     starts once the Linux x86-64 package is there (this run's or
     `main`'s build's). It builds this commit's web IDE engine, usually
     taken from its cache, and zips the engine with that package's IDE
     as the web IDE zip, the artifact `OXT-Beyond-web-ide`.
   - **Publish GitHub Release** runs only when every one of those jobs
     passed (or was not needed). It downloads the platforms' package
     artifacts, from this run or from `main`'s build
     (`OXT-Beyond-win-x86_64`, `OXT-Beyond-mac-universal`,
     `OXT-Beyond-linux-x86_64` and `OXT-Beyond-linux-arm64`, and the last
     two with `-gtk3` at the end), and this
     run's web IDE zip (`OXT-Beyond-web-ide`). It builds the plugin
     packages for other xTalks' IDEs (`tools/plugins`) and the web bundle
     from the web IDE and Stack Player zips
     (`tools/web-host/make_bundle.py`), checks each of these against its
     own `SHA256SUMS` and against the release's list of files
     ([`tools/ci/release_assets.py`](tools/ci/release_assets.py)), and
     writes one `SHA256SUMS` over all of them. It writes the notes
     ([`tools/ci/release_notes.py`](tools/ci/release_notes.py)), creates
     the release "OXT-Beyond <version>" (followed by the release name
     of `ide/.codename` in quotes, for example
     `OXT-Beyond 0.2.8-dp.3 “Make It So”`) as a **draft** with those notes
     followed by GitHub's generated list of changes since the previous
     release (the latest published release whose tag starts with `v`,
     not an asset's `runtimes-*` or `prebuilts-*` tag), without the
     author GitHub names on each line, uploads every file,
     checks what GitHub now holds (names, sizes and SHA-256), and only
     then **publishes** the draft.
   - **Web pages**, once the release is published (never on a dry run),
     starts `pages.yml` ("Web pages") on `main` with the tag. That
     workflow puts the release's web IDE and Stack Player on the GitHub
     Pages site. The release is out whatever this job does, so a failure
     to start it is only a warning: run the "Web pages" workflow by hand
     with the tag.

   A version with a pre-release part (anything after a `-`, such as
   `0.1.0-beta.1` or `0.1.0-rc.1`) becomes a pre-release; the update
   check orders versions and offers pre-releases the same way. The
   release's files:

   | Platform | Files (`OXT-Beyond-<version>-...`) |
   | --- | --- |
   | Windows x86-64 | `win-x86_64-setup.exe`, `win-x86_64-portable.zip`, `win-x86_64-core-setup.exe`, `win-x86_64-core-portable.zip`, `win-x86_64-binaries.zip`, `win-x86_64-symbols.zip`, `win-x86_64-server.zip` |
   | macOS universal | `mac-universal.dmg`, `mac-universal.zip`, `mac-universal-core.dmg`, `mac-universal-core.zip`, `mac-universal-binaries.tar.xz`, `mac-universal-symbols.zip`, `mac-universal-server.zip` |
   | Linux x86-64 | `linux-x86_64.tar.xz`, `linux-x86_64-core.tar.xz`, `linux-x86_64-binaries.tar.xz`, `linux-x86_64-symbols.tar.xz`, `linux-x86_64-server.zip`, `linux-x86_64.AppImage` (and the same for `linux-arm64`) |
   | Linux x86-64 with GTK 3 | `linux-x86_64-gtk3.tar.xz`, `linux-x86_64-gtk3-core.tar.xz`, `linux-x86_64-gtk3-binaries.tar.xz`, `linux-x86_64-gtk3-symbols.tar.xz`, `linux-x86_64-gtk3.AppImage` (and the same for `linux-arm64`; the server engine has no GTK, so there is no server zip) |
   | Other xTalks' IDEs | `xtalk-assistant-plugin.lce`, `mcp-bridge-plugin.lce` (built by the publish job, `tools/plugins`) |
   | Web | `web-player.zip` (the Stack Player, made by the Linux x86-64 package job), `web-ide.zip` (the web IDE, made by the Web IDE job), `web-bundle.zip` (both, with their compressed copies and web server settings, to put on a web host; built by the publish job, `tools/web-host`) |
   | Components | `components.txt`, `runtime-<id>.zip` and `extension-<member>.zip`: what the Core downloads leave out (`tools/oxt/components.py`) |
   | All | `xtalk-sources.zip`, and `SHA256SUMS` |

   Edit the notes afterwards if needed, below the opening lines: what
   `docs/releases/<version>.md` did not say (step 2), or a known
   limitation from the README. Keep the
   first twelve lines as they are, or as short and platform-neutral:
   the IDE's update check shows every user those lines (at most 700
   characters, as plain text).
7. Check that GitHub shows the new release as the latest one, for
   example with
   `gh api repos/SethMorrowSoftware/OpenXTalk-Beyond/releases/latest --jq .tag_name`.
   OXT-Beyond's update check reads that release (and the list of
   releases, if it is not an OXT-Beyond version or the user runs a
   pre-release). If another release is
   marked latest, fix it with
   `gh release edit v0.1.0 --latest --repo SethMorrowSoftware/OpenXTalk-Beyond`.
   Pre-releases are never "latest"; the update check offers them only to
   people who already run a pre-release. After a pre-release, check the
   other way round: the latest release must still be the last one
   without a pre-release part, and the new one must be marked as a
   pre-release
   (`gh release view v0.1.0-rc.1 --json isPrerelease --repo SethMorrowSoftware/OpenXTalk-Beyond`).
   Number release candidates `-rc.1`, `-rc.2` and so on: the update check
   compares the parts after the `-` as SemVer does, so `-rc.10` comes
   after `-rc.2`, where `-RC10` would come before `-RC2`.

The `gh` commands here name the repository (with `--repo`, or in the API
path): a clone that also has LiveCode's repository as a remote may
otherwise send them there.

GitHub also attaches source code archives of the tagged commit to the
release. They include `ide/` and `thirdparty/`, which are part of this
repository. The runtimes asset has its own release and names its
sources in its `PROVENANCE.md`.

### Dry run

A dry run does everything a release does except the calls that create
it: it builds, packages and tests every platform, assembles and
checks the release files, writes the notes, and uploads the files as
the artifact `release-dry-run` (30 days); the notes, and the lines the
update check would show, are in the summary of its last job. It creates
no release, no draft and no tag. Start it on the Actions tab (*Release*,
*Run workflow*, pick the branch, usually `main`, and leave *Dry run*
ticked), or with the GitHub CLI:

```bat
gh workflow run release.yml --ref main -f dry-run=true --repo SethMorrowSoftware/OpenXTalk-Beyond
```

The files are named after `ide/.version` of that branch. A dry run of
`main` takes `main`'s builds of the commit, as a release does; tick
*Rebuild* (`-f rebuild=true`) to build every platform anyway. A run started
by hand without *Dry run* must be started on the tag `v<version>` (it
then publishes as a push of the tag does); on a branch it stops at once.

### When a release run fails

Nothing is published until every platform's files are uploaded and
checked, so a failure (a build, a test, a check, an upload) leaves at
most a **draft** release: only people with write access to the
repository see drafts, and the update check ignores them. The version is
not burned.

- **A passing problem** (a runner, the network, a flaky test): open the
  run and choose *Re-run failed jobs*. The publish job then reuses the
  draft of the tag, if there is one: its title and notes stay as they
  are (edit them on the Releases page if you like), the files are
  uploaded again, and it is published when everything is in. The draft
  must still name the run's commit: an edit of its notes must keep the
  line `Made by the "Release" workflow ... from commit <sha>`. A draft
  made from another commit (left by a run before the tag was moved) is
  refused, not published: delete it and re-run the job.
- **A problem in the code:** delete the draft, if there is one (on the
  Releases page; a new run's publish job refuses a draft of the old
  commit rather than publish its notes), fix the problem on `main`
  through a pull request, and release the fixed commit. Since nothing
  was published, you may delete the tag and tag the fixed commit with
  the same version (`git tag -d v0.1.0` and
  `git push origin :refs/tags/v0.1.0`, then steps 5 and 6), or tag a
  new version. Before you delete and push the tag again, cancel the old
  tag's run if it is still running (or let it finish), and never re-run
  that old run afterwards: it still builds the old commit, and its
  publish job refuses a tag that no longer points at the commit it
  built.

A release that is published is final: `release.yml` never changes or
replaces it (prepare and publish both stop with an error for a tag that
has one), and its tag must never be moved or deleted. Fix a problem in a
published release with a new version.

### A web pre-release for the community gallery

The community gallery
([oxt-stacks/oxt-community-stacks](https://github.com/oxt-stacks/oxt-community-stacks))
plays its stacks in a Stack Player that its `tools/pins.json` pins to
the files of one release, by SHA-256. When the web engine gains
something a shared stack needs (an xTalk Suite library linked in, for
example) and the next release is some way off,
[`web-prerelease.yml`](.github/workflows/web-prerelease.yml) gives the
gallery a player without a release of the desktop programs: Actions >
*Web pre-release* > Run workflow, on `main`, with a label such as
`2026.11.21`.

It builds nothing. It takes the Stack Player zip and the Linux x86-64
binaries from the packages that `build-linux.yml` made and tested for
the commit `main` points at, checks them against that build's
`SHA256SUMS`, and publishes them with a `SHA256SUMS` of their own under
the tag `web-<label>`, as a pre-release that is never the latest. The
tag does not begin with `v`, so `release.yml` does not start and
nothing that looks for the newest release (the website, the workflows
that fetch a release's files, the IDE) sees it. A label that exists is
refused: a tag is never moved and a published file never replaced. The
gallery then moves its pins to the new tag in a pull request of its
own, where its tests play every stack in the new player.

### Keeping up with OXT-Beyond's main

Everything merged into [OXT-Beyond](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond)'s
`main` goes into Experimental too.
[`tools/ci/sync_beyond_main.py`](tools/ci/sync_beyond_main.py) makes
the merge: it merges Beyond's `main` into the branch `claude/sync-main`
and opens a pull request of it, ready for review so that the builds run,
or adds to the one that is open. A scheduled Claude Code task runs it
every four hours with the maintainer's GitHub access; to run it by hand,
from a checkout of `main` with `gh` signed in:

```sh
python3 tools/ci/sync_beyond_main.py --repo oxt-beyond/beyond-experimental-dev
```

Merge the pull request with **Create a merge commit**, after its checks;
nothing merges into `main` by itself. While the open pull request's checks
are queued or running, the script pushes nothing, because a push would
cancel its builds. It refuses the public repository, which is only
published to.

From 0.2.9 Experimental's versions are based on Beyond's: after
Beyond's `<version>` comes Experimental's `<version>-experimental.1`,
then `.2` and so on, each a pre-release. When Beyond's `main` sets a
new version, both sides have changed `ide/.version`, so the script stops
on that conflict; settle it by keeping Experimental's version until
Experimental releases one based on Beyond's new version.

The names of the engine's functions and classes begin with `MC` in
OXT-Beyond and with `OXT` here. The script merges as if they did not
differ; for a merge by hand use
`python3 tools/rename_engine_names.py --merge COMMIT` instead of
`git merge` ([the engine's names](docs/development/engine-names.md)).

A conflict in a test baseline (`tools/ci/*baseline*.txt`) is settled by
keeping both sides' entries, sorted, when every line of it is a test and
no test has a different line on each side. Any other conflict stops the
script (exit status 2) with the files named and nothing pushed; settle it
by hand on `claude/sync-main`, push, and run the script again, which
opens the pull request. Runs never push over a merge settled by hand or
a person's commit on that branch.

It is not a GitHub Actions workflow because a workflow's own token
starts no build on the pull requests it opens and may not push a merge
that changes `.github/workflows`, as most of Beyond's do.

### The development and the public repository

Pull requests, checks and builds belong in `oxt-beyond/beyond-experimental-dev`.
`SethMorrowSoftware/beyond-experimental` is the public address: installed
copies ask it for updates and components, the website and the forum link to
it, and issues are opened there.
[`publish-public.yml`](.github/workflows/publish-public.yml) copies what is
finished from the first to the second with
[`tools/ci/publish_public.py`](tools/ci/publish_public.py): `main`, once its
CI checks passed (the same commits, never a forced push), and every
published release and nightly with its tag, notes and files. It switches off
the public repository's workflows, all but the web pages', so nothing is
built twice, and starts the web pages' when it has copied a release.
Workflows that need a released build download it from the public
repository, which has every release; the development repository has only
those made since it began.

A commit made in the public repository directly stops the publishing, with
an error that names it, until it is merged into the development
repository's `main`. A pull request opened there is brought over by pushing
its branch to the development repository.

Pull request numbers start again in the development repository, but its
commits and changelog are read in the public one, where `#2` is another
pull request, and where `Fixes #2` in a commit would close it. So a
changelog line ends with the pull request's full name,
`(oxt-beyond/beyond-experimental-dev#2)`, and a commit message or pull
request that closes a public issue writes it out, as
`Fixes SethMorrowSoftware/beyond-experimental#154`.

### The GTK that a release takes first

Releases and nightlies have two downloads for Linux: one with GTK 2 and one
with GTK 3 ([The GTK 3 build](#the-gtk-3-build)). The one to take first has
no GTK in its name, `OXT-Beyond-<ver>-linux-x86_64.tar.xz`, and the other
one says which it is. `LINUX_GTK` in
[`tools/ci/release_assets.py`](tools/ci/release_assets.py) is the GTK of the
first, and it is 2. With 3 the files of the GTK 3 build lose their `-gtk3`
and the others get `-gtk2`.

The builds do not change with it: an artifact, a build folder and the program
folder in a package keep the names they have, and so do the `-binaries` and
`-symbols` archives, which scripts fetch by name. Only
`release_assets.py assemble` and `nightly.py assemble` give the packages for
users (`.tar.xz`, `-core.tar.xz`, `.AppImage`) their names as they put a
release together.

What follows it by itself: `SHA256SUMS`, the texts of the release notes and
of a nightly, the update check (a copy looks for the file with its own GTK
under either name), the website's table of downloads, and the workflows that
run a release's Linux package, which install what the package's own
`linux/libraries.txt` names. The tests go through both values.

What does not, and has to be changed by hand with it: the README (its table
of downloads, what Linux needs, and [GTK 2 or GTK 3](README.md#gtk-2-or-gtk-3))
and [The GTK 3 build](#the-gtk-3-build) below, which says what the default is.

### Nightly builds

Between releases, [`nightly.yml`](.github/workflows/nightly.yml)
publishes `main` as it stood at each night's cutoff, 06:23 UTC, for
Windows, macOS and Linux (x86_64 and arm64, each with GTK 2 and with
GTK 3), as a pre-release tagged
`nightly-<date>-<time>`, always found at
[Releases, searched for nightly](https://github.com/SethMorrowSoftware/beyond-experimental/releases?q=nightly&expanded=true)
([`tools/ci/nightly.py`](tools/ci/nightly.py) has the details).

GitHub keeps its schedules as it pleases (the 06:23 run did not come at
all on 2026-12-13 or 2026-12-14), so no night waits on it: every run of
the workflow on `main`, whatever started it (either schedule, one of
`main`'s builds finishing, a run by hand), first asks whether a cutoff
has been taken since the night began at 06:23 UTC, and the first run that
finds none takes it then, with `main` as it stands; a cutoff that found
nothing to do counts as the night's.

It builds nothing either. At the cutoff it takes the commit `main`
points at, starts any of the four builds of `main` that commit has
none of (usually all four, see [Builds of main](#builds-of-main)),
tags the commit `nightly-<date>-<time>` while it is still `main`'s
newest (GitHub refuses the workflow's token a tag at an older commit
once `main`'s workflows have changed after it), and records it in a
draft release under that tag that only the maintainers see. The run that took the cutoff waits for the builds (up to five hours) and publishes the night itself; besides, whenever one of `main`'s builds finishes, and every hour, it looks
again, and once all four have passed for that commit (or for an
earlier one from which only files that build leaves out changed) it
takes their packages, checks them as a release does, uploads them to
the draft and publishes it, with the commit, the cutoff, the runs and
GitHub's list of the changes since the last release in the notes; the
nightlies before the last two are then deleted with their tags (the one
before stays a while, for the website's links). A
night when nothing a build uses changed publishes nothing; a night whose
build failed is given up at the next cutoff. The tag does not begin with
`v`, so the IDE's update check, the download pages and `release.yml` do
not see it; the files carry `ide/.version` as it was at that commit.
Actions > *Nightly build* > Run workflow, on `main`, publishes a waiting
night by hand, and with *cutoff* ticked takes a new cutoff at once.

## 11. Working on the IDE

The IDE is in `ide/` (and eleven libraries in `ide-support/`). Run it
from your clone to work on it (section 7), and read
[CONTRIBUTING.md](CONTRIBUTING.md#changing-the-ide) before you change
it.

**Script-only stacks** (`*.livecodescript`) are text. Edit them in the
IDE's script editor or any text editor, keep the file's style, mark
changes to inherited scripts with `-- OXT-Beyond:` comments, and run the
[IDE compile check](#ide-compile-check). Prefer script-only stacks for
new code.

**Binary stacks** (`*.livecode`, `*.rev`, `*.oxtstack`) are stored in Git
byte for byte; Git cannot show what changed inside them. Change the
scripts and properties of their objects with patch files, so that every
change is reviewable text that CI checks:

- write a script, property or clone patch (a clone patch adds a copy of
  a control, such as another check box) in `tools/oxt/ide-stack-patches/`,
  one file per change (the format is in
  [tools/oxt/README.md](tools/oxt/README.md#binary-ide-stacks)). A patch
  that changes what an earlier one wrote needs a file name that comes
  after the earlier one's;
- apply it with `tools/oxt/ide-stack-patch.sh <development engine>`,
  where the development engine is `LiveCode-Community` of a Linux or
  macOS build (for example from a release's
  `OXT-Beyond-<ver>-linux-x86_64-binaries.tar.xz`). The tool saves the
  patched stacks in `ide/` and verifies that nothing else in them
  changed; patches that are applied already are left alone;
- commit each patch file together with the stack it changes, and with
  `stack-scripts/`, which the tool brings up to date: every object script
  of the binary stacks as a text file (`tools/oxt/stack-scripts.sh`, see
  [tools/oxt/README.md](tools/oxt/README.md#the-stacks-scripts-as-text-stack-scripts)),
  so the diff shows the change. CI checks
  that every script patch is applied (`tools/ci/check_ide_stacks.py`)
  and the Linux build that every property, image and clone patch is
  (`tools/oxt/ide-stack-patch.sh --check` with the engine it built);
- run the IDE compile check, which also compiles the object scripts
  inside binary stacks, and try the change in the installed layout
  (`dist\stage\OXT-Beyond-<ver>\OXT-Beyond.exe`) as well.

A change that a patch cannot express, such as deleting objects or adding
one that is not a copy of another, is made with the IDE built from this
repository, running from
your clone, so that the stack is loaded from `ide/` and saved back there
by the engine this project ships. Change only that stack (saving
rewrites the whole file, and can change its format version and the paths
stored in it), commit it on its own, and show what changed with the
diff of the stack's dump before and after
(`tools/oxt/ide-stack-dump.livecodescript`, see
[tools/oxt/README.md](tools/oxt/README.md#binary-ide-stacks)).
Saving from the IDE also keeps what the IDE and your session left in
the stack (font lists, the script open in the editor, other session
data), and some stacks already hold such data from long ago. Clean it out
first, in a commit of its own, so that the dump diff of your change shows
only your change. Then run `tools/oxt/stack-scripts.sh <development
engine>` and commit `stack-scripts/` with the stack.

The "OpenXTalk Lite" text still inside some binary stacks is meant to be
changed with patches, a few stacks at a time.

**Importing IDE files** from an installed OpenXTalk Lite (or LiveCode)
folder is done with [`tools/oxt/layout.py`](tools/oxt/README.md):
`classify` shows where each installed file belongs, `import` makes the
IDE files in `ide/` and `ide-support/` mirror the installed ones, and
`verify` checks the result. [HISTORY.md](HISTORY.md) describes how the
OpenXTalk Lite history was imported with it, and
[CONTRIBUTING.md](CONTRIBUTING.md#importing-from-other-projects) the
rules for new imports.

## 12. Building on Linux

The Linux engine is built by the workflow
[`.github/workflows/build-linux.yml`](.github/workflows/build-linux.yml)
in an `ubuntu:20.04` container, for x86_64 on `ubuntu-24.04` runners and
for arm64 on `ubuntu-24.04-arm`. CI takes the image (and the 32-bit
build's `debian:bullseye`) through Google's mirror of Docker Hub,
`mirror.gcr.io/library/...`: the same images, without Docker Hub's pull
limit for GitHub's shared runners. It caches the packages of step 1
(main's builds save them once a month) and, in the package jobs, the
runtime libraries' packages (one entry per runner image). Ubuntu 20.04's
glibc 2.31 is the oldest the binaries need, and its Python 3.8 runs gyp
and `config.py`. These are the workflow's steps,
written for x86_64 (use `arm64` instead of `x86_64` for the other
build); they have been run in that container only. A contributor built
locally on Ubuntu 26.04 (bwmilby, openxtalk.org, December 2026), which
has no `g++-10`, by changing the compiler wrapper by hand;
[A newer distribution](#a-newer-distribution) says what to change
instead, which needs no edit.

1. **Tools** (as root in the container):

   ```sh
   apt-get update
   apt-get install -y --no-install-recommends \
     build-essential gcc g++ g++-10 make perl bison flex gawk pkg-config \
     python3 openjdk-11-jdk-headless \
     git curl ca-certificates bzip2 xz-utils zip unzip file binutils \
     libx11-dev libxext-dev libxrender-dev libxft-dev libxinerama-dev \
     libxv-dev libxcursor-dev libfreetype6-dev libfontconfig1-dev \
     libexpat1-dev libgtk2.0-dev libpopt-dev liblcms2-dev
   ```

   (Ubuntu 22.04 and later have no `g++-10`: leave it out there, see
   [A newer distribution](#a-newer-distribution).)

2. **Prebuilt libraries.** LiveCode's download server no longer serves
   the Linux ones, so they are built from the pinned sources in
   `prebuilt/versions` (the workflow keeps the result in the Actions
   cache): OpenSSL, curl, ICU and CEF (x86_64 only), then the Thirdparty
   set from `thirdparty/`:

   ```sh
   export MODE=release BUILDTYPE=Release PREBUILT_MAKE_JOBS="$(nproc)"
   cd prebuilt
   PREBUILT_BUILD_LIBS="openssl curl icu cef" ./build-libraries.sh linux x86_64
   ./package-libs.sh linux x86_64
   PREBUILT_LOCAL_DIR="$PWD/packaged" PREBUILT_SKIP_VERIFY=1 PREBUILT_LINUX_LIBS="OpenSSL Curl ICU CEF" \
     PREBUILT_BUILD_LIBS=thirdparty ./build-libraries.sh linux x86_64
   ./package-libs.sh linux x86_64
   PREBUILT_LOCAL_DIR="$PWD/packaged" PREBUILT_SKIP_VERIFY=1 ./fetch-libraries.sh linux x86_64
   cd ..
   ```

   (`PREBUILT_SKIP_VERIFY=1`: these tarballs were built here, so
   `prebuilt/SHA256SUMS`, which lists published files, has no entries
   for them.)

3. **Configure and build**, with the same `PREBUILT_LOCAL_DIR` and
   `PREBUILT_SKIP_VERIFY` in the environment. The second `make` copies
   the build products into `linux-x86_64-bin`; it runs on its own
   because its input folder is only created while the first one runs:

   ```sh
   export PREBUILT_LOCAL_DIR="$PWD/prebuilt/packaged" PREBUILT_SKIP_VERIFY=1
   export CXX="$PWD/tools/cxx_by_std.sh" CXX_host="$PWD/tools/cxx_by_std.sh"
   make config-linux-x86_64
   make -C build-linux-x86_64/livecode LiveCode-all debug-symbols BUILDTYPE=Release -j"$(nproc)"
   make -C build-linux-x86_64/livecode default BUILDTYPE=Release -j"$(nproc)"
   ```

   CEF 156's headers need C++20, which Ubuntu 20.04's GCC 9 does not
   have. [`tools/cxx_by_std.sh`](tools/cxx_by_std.sh) hands the
   browser's `-std=c++20` sources (libbrowser, revbrowser and the CEF
   wrapper, on x86_64 only) to `g++-10`. Everything else, and every
   link, goes to the usual compiler, so the binaries need no newer
   libstdc++ than before (step 4 checks this). Where there is no
   `g++-10` and `OXT_CXX20` is not set, the wrapper hands those sources
   to the usual compiler as well (see
   [A newer distribution](#a-newer-distribution)). gyp writes the compiler
   into the Makefiles exactly as it is given, and make runs it from
   `build-linux-x86_64/livecode`, so set `CXX` and `CXX_host` to the
   wrapper's absolute path, as above, before `make config-linux-*` (the
   commands run from the clone's root, where step 2 leaves you). On
   arm64 nothing takes `-std=c++20` and the wrapper changes nothing, but
   the workflow sets it there too.

4. **Check.** The workflow checks that the expected files are in
   `linux-x86_64-bin`, that no ELF file needs more than glibc 2.31 and
   the libstdc++ of that system (`tools/ci/check_elf_floor.py`), that
   the files of the server zip (`server-*`) need no more than glibc
   2.28 (they are linked for it: `config/linux-glibc-floor.c`), that
   the server engine runs a script, and compiles the checkout's IDE with
   the new development engine:

   ```sh
   python3 tools/ci/check_elf_floor.py linux-x86_64-bin --machine x86_64 --exclude '*.dbg' \
     --max GLIBC=2.31 --max GLIBCXX=3.4.28 --max CXXABI=1.3.12 --max GCC=7.0.0
   python3 tools/ci/run_livecode_check.py compile --repo-layout --bin linux-x86_64-bin
   ```

   The development engine, `linux-x86_64-bin/LiveCode-Community`, finds
   the IDE of the clone as the Windows one does (repository mode); CI
   runs it that way only headless, for this check. Built on a newer
   distribution, the files need its newer glibc and the first command
   fails: see [A newer distribution](#a-newer-distribution).

5. **Package** the x86_64 build as described in
   [Linux package](#linux-package): the workflow uploads
   `linux-x86_64-bin` as two tarballs (the `.dbg` debug files in the
   second; the build's own tools, GENTLE among them, in neither), and
   the job "Package linux-x86_64" makes the package from them on
   `ubuntu-24.04`, whose glibc and OpenSSL 3 load every bundled xTalk
   extension. The job "Package linux-arm64" does the same for the arm64
   build on `ubuntu-24.04-arm` (artifact `OXT-Beyond-linux-arm64`; it
   has no CEF, so its browser widget uses WebKitGTK and the CEF checks
   run on x86_64 only), and releases publish both.

### A newer distribution

The steps above are the release build's, in Ubuntu 20.04. To build for
yourself on a newer distribution (to try a change before a pull request,
say), two things differ, and neither needs an edit:

- **No `g++-10`.** Ubuntu 22.04 and later no longer package it, so leave
  it out of step 1. Their own `g++` (GCC 11 or newer) has C++20, and
  with `OXT_CXX20` unset and no `g++-10` on `PATH`,
  [`tools/cxx_by_std.sh`](tools/cxx_by_std.sh) hands every source to it
  (`$OXT_CXX`, `c++` by default). Step 3 works as written; not setting
  `CXX` and `CXX_host` at all comes to the same. To choose the C++20
  compiler yourself, set `OXT_CXX20` (for example `OXT_CXX20=g++-13`),
  which is then used whether or not it is there.
- **A newer glibc.** Everything is built against the system's glibc and
  libstdc++, so the binaries run on that distribution and newer ones
  only, and step 4's limits, which are the release's, fail. Leave the
  `--max` limits out, and the check reports what the files need and
  still checks the machine of every file:

  ```sh
  python3 tools/ci/check_elf_floor.py linux-x86_64-bin --machine x86_64 --exclude '*.dbg'
  ```

  The second command of step 4, the IDE compile, works as written.

Such a build is not a release and is not packaged for others: CI still
builds in Ubuntu 20.04 with `g++-10` and checks glibc 2.31. Run
`make config-linux-x86_64` again after changing `CXX`, which gyp writes
into the Makefiles; the wrapper reads `OXT_CXX20` and `OXT_CXX` as each
file compiles.

### The GTK 3 build

The Linux engine is a GTK 2 program, and distributions have begun to drop
GTK 2 (the [engine plan](docs/development/engine-modernization-plan.md),
section 2.4, says which). The same source also builds an engine that uses
GTK 3 in its place. The GTK 2 build is the default. Releases and nightlies
carry both (the [README](README.md#gtk-2-or-gtk-3) says which to take), and
[`.github/workflows/linux-gtk3.yml`](.github/workflows/linux-gtk3.yml)
makes and checks the GTK 3 one. The artifact `OXT-Beyond-linux-x86_64-gtk3`
of a run (or `-arm64-gtk3`) has the files that a release takes from it.

**Building it.** For `config.py` it is a platform of its own, with folders
of its own, so one clone can hold both builds. The clone has GTK 2's
headers (`thirdparty/headers`) and not GTK 3's, so step 1 needs
`libgtk-3-dev` as well. Step 2 is the same, and step 3 has the platform's
name:

```sh
make config-linux-x86_64-gtk3
make -C build-linux-x86_64-gtk3/livecode LiveCode-all debug-symbols BUILDTYPE=Release -j"$(nproc)"
make -C build-linux-x86_64-gtk3/livecode default BUILDTYPE=Release -j"$(nproc)"
```

The build is then in `linux-x86_64-gtk3-bin`. It is run, checked and
packaged as `linux-x86_64-bin` is (its package's `--platform` is
`linux-x86_64` too; see [Linux package](#linux-package)): `package.py` sees
in the engine which GTK it loads, and names the package after it and that
GTK's libraries in the list that the launcher checks.
[The engine tests](#engine-tests) use files of the clone, so run those of
one build after those of the other.

**What is different in it.** The server engine, the externals, the
extensions and the IDE are the same. The engines with windows differ in:

| | GTK 2 | GTK 3 |
| --- | --- | --- |
| What chooses it | `linux_gtk` is 2 in `common.gypi` | `config.py` makes it 3 for a platform with `-gtk3` at its end; [`engine/linux-gtk.gypi`](engine/linux-gtk.gypi) then defines `_LINUX_GTK3` and finds the headers |
| The functions the engine loads from GTK, GDK and X11 as it starts | [`linux.stubs`](engine/src/linux.stubs) | the same file, with the changes in [`linux-gtk3.stubs`](engine/src/linux-gtk3.stubs) laid over it |
| Controls drawn with the desktop's theme | `lnxgtkthemedrawing.cpp` | `lnxgtk3themedrawing.cpp` |
| Everything else | the same source | the same source: [`lnxgtk3.h`](engine/src/lnxgtk3.h) has the names that only changed, and where the two GTKs do a thing in two ways there is an `#ifdef _LINUX_GTK3` that says why |

So a change to one of the `lnx*` files is a change to two engines: build
both, or let the pull request's own run of the workflow do it.

**What a script and a user see.** A script gets the same answers from
both, and controls that the theme draws look as GTK 3's do. The sizes of
the theme's parts (a scrollbar's thumb and arrows, a field's border, the
box of a checkbox) are not GTK 3's: they stay what GTK 2 gave, Adwaita's
for a theme whose scrollbars have no arrows and GTK 2's plain ones for a
theme that has them. They can still differ from the GTK 2 build's in two
places: on a desktop that names no theme, where GTK 2 takes its plain look
(Raleigh) and GTK 3 takes Adwaita, and under a theme that gave GTK 2 sizes
of its own. A slider's knob is drawn as large as the theme has it, in the
middle of what GTK 2 gave it, and smaller in a slider that is lower than
that, where GTK 2's engine cuts its bottom off. An external that uses GTK 2
itself does not work in the GTK 3 engine, because one process cannot have
both: the first widget it made would stop the engine for good. So the engine
does not take a library that needs GTK 2 (`OXTLinuxLibraryUnfit` in
[`lnxmisc.cpp`](engine/src/lnxmisc.cpp)), and says so: on stderr, and in the
error of an extension that is bound to one. The browsers run in processes
of their own, and work in either. GDK 3 promises the window manager to say
when a window is drawn in a new size, and the engine, which draws its
windows itself, takes that promise back, and keeps GDK from waiting for the
window manager in turn (`tell_no_frames` in
[`lnx-window.cpp`](engine/src/lnx-window.cpp)): a window that a user made
smaller stood still otherwise.

**Checks.** The workflow runs on this build what
[`build-linux.yml`](.github/workflows/build-linux.yml) runs on the GTK 2
one. [`test_linux_gtk3_workflow.py`](tools/ci/tests/test_linux_gtk3_workflow.py)
holds the two together: a check that is added to one, or changed, must be
in the other as well, or the test must say why it is not.
[`test_linux_gtk3.py`](tools/ci/tests/test_linux_gtk3.py) checks what each
build is made of. These seven look at what depends on the GTK; both
workflows run them, and each takes the `standalone-community` of either
build:

```sh
python3 tools/ci/linux_gtk_check.py --engine linux-x86_64-gtk3-bin/standalone-community --gtk 3
python3 tools/ci/linux_print_check.py --engine linux-x86_64-gtk3-bin/standalone-community
python3 tools/ci/drag_drop_check.py --engine linux-x86_64-gtk3-bin/standalone-community \
  --other linux-x86_64-bin/standalone-community
python3 tools/ci/term_check.py --engine linux-x86_64-gtk3-bin/standalone-community
python3 tools/ci/gnome_check.py --engine linux-x86_64-gtk3-bin/standalone-community
python3 tools/ci/input_method_check.py --engine linux-x86_64-gtk3-bin/standalone-community
python3 tools/ci/drawing_diff.py check --other-theme --old linux-x86_64-bin/standalone-community \
  --new linux-x86_64-gtk3-bin/standalone-community --out /tmp/drawing
```

The first looks at which GTK the engine loads, and that nothing of the
other comes with it; of the GTK 3 build it also looks at how fields,
sliders, menus and other controls come out in the themes that GTK 3 has
built in, and in one that it makes with what KDE's, Xubuntu's and other
themes have. The second prints, with stand-ins for `lp` and `lpstat`,
and answers GTK's two print dialogs with the keyboard. The third drags
text and files inside a program and between two, here one of each build.
The fourth sends the engine the signal of a logout while it is busy with
other things. The fifth starts a session of GNOME on Wayland, without a
screen and apart from the desktop that it is started on, with the engine in
it and a program for Wayland beside it: the accents that are typed, what is
copied and dragged from each to the other, a dialog, a menu, where the keyboard
is when a web page that had it goes, whether a movie is seen, and what is left on
the clipboard when the app has quit. The sixth types Korean, Hindi and Ethiopic
with IBus and with Fcitx into fields whose handlers take longer than the next
key, over the bus of the session and over the display, and looks where the
letters that a syllable can be are listed. Over the display it also goes to and
fro between two windows, and quits the app (the workflows do this way once more
with Ubuntu 26.04's libX11). The last compares what the two draw, print
to a PDF and measure: with `--other-theme` a picture and a PDF may differ
where the theme draws, and nowhere else. They need Xvfb, xdotool, xwininfo, openbox and
ImageMagick, and `gnome_check.py` needs `gnome-shell`,
`gnome-settings-daemon`, `ibus`, `python3-gi`, `gir1.2-gtk-3.0`,
`gstreamer1.0-plugins-good`, `gstreamer1.0-x` and IBus's part for the engine's
GTK (`ibus-gtk3`, or `ibus-gtk` for the GTK 2 build), which
`input_method_check.py` needs as well, with `ibus-hangul`, `ibus-m17n`,
`m17n-db`, `fcitx5`, `fcitx5-hangul`, `fcitx5-m17n` and Fcitx's part
(`fcitx5-frontend-gtk3` or `fcitx5-frontend-gtk2`). `gnome_check.py` takes the browser widget
from the build folder or the package that the engine is in, with CEF, or else
`libwebkit2gtk-4.1-0`.

How each control looks, and what a click on every place of it does, is
compared with a release of the same GTK ([`theme_check.py`](tools/ci/theme_check.py)):
`build-linux.yml` takes the newest release for it, and `linux-gtk3.yml` the
newest that has a GTK 3 build. No pixel may differ but for what is named,
with the reason, in [`theme-changed-linux.txt`](tools/ci/theme-changed-linux.txt)
for both builds and in
[`theme-changed-linux-gtk3.txt`](tools/ci/theme-changed-linux-gtk3.txt) for the
GTK 3 one alone.

## 13. Building on macOS

The macOS engine is built by the workflow
[`.github/workflows/build-macos.yml`](.github/workflows/build-macos.yml),
natively for each architecture: arm64 on `macos-15`, x86_64 on
`macos-15-intel`. The steps below are the workflow's, for one
architecture (`ARCH` is `arm64` or `x86_64`, the machine's own); they
have been run on those runners only. A contributor built locally with
Xcode 27.2 on Apple Silicon (bwmilby, openxtalk.org, December 2026) by
raising the oldest macOS to 12.0 by hand; [A newer Xcode](#a-newer-xcode)
does that with one setting, which has not been run on a Mac yet.

1. **Tools:** Xcode 16.4 (`sudo xcode-select -s /Applications/Xcode_16.4.app`)
   with its macOS SDK, which releases are built with (a newer Xcode
   builds a local engine: see [A newer Xcode](#a-newer-xcode)); a JDK,
   for its headers only (`JAVA_SDK` names its
   home folder, which has `include/`); and Python 3.8 or later (the
   system's, or Homebrew's), for gyp, `config.py`, the checks and
   packaging. Until December 2026 gyp needed Python 2.7.18 first on
   `PATH`; it now runs on Python 3 (see [Python 3](#22-python-3)), so
   a Python 2 installed for it, with pyenv or otherwise, is no longer
   needed.

2. **Prebuilt libraries**, built from the pinned sources as on Linux
   (OpenSSL and ICU, then the Thirdparty set; there is no CEF on macOS,
   where revBrowser and the browser widget use the system's WebKit):

   ```sh
   export ARCH=arm64 TARGET_ARCH=arm64 PREBUILT_MAC_ARCHS=arm64
   export XCODE_TARGET_SDK=macosx XCODE_HOST_SDK=macosx MODE=release BUILDTYPE=Release
   export PREBUILT_MAKE_JOBS="$(sysctl -n hw.ncpu)"
   cd prebuilt
   PREBUILT_BUILD_LIBS="openssl icu" ./build-libraries.sh mac universal
   ./package-libs.sh mac universal
   PREBUILT_LOCAL_DIR="$PWD/packaged" PREBUILT_SKIP_VERIFY=1 PREBUILT_MAC_LIBS="OpenSSL ICU" \
     PREBUILT_BUILD_LIBS=thirdparty ./build-libraries.sh mac universal
   ./package-libs.sh mac universal
   PREBUILT_LOCAL_DIR="$PWD/packaged" PREBUILT_SKIP_VERIFY=1 ./fetch-libraries.sh mac
   cd ..
   ```

   (`PREBUILT_MAC_ARCHS` limits the "universal" libraries to this
   machine's architecture.)

3. **Configure and build**, with `PREBUILT_LOCAL_DIR` and
   `PREBUILT_SKIP_VERIFY` set as above:

   ```sh
   export PREBUILT_LOCAL_DIR="$PWD/prebuilt/packaged" PREBUILT_SKIP_VERIFY=1
   ./config.sh --platform mac
   xcodebuild -project build-mac/livecode/livecode.xcodeproj -configuration Release \
     -target default -jobs "$(sysctl -n hw.ncpu)"
   ```

   The build products are in `_build/mac/Release`, with
   `LiveCode-Community.app` (the development engine) and
   `Standalone-Community.app`.

   The Makefile's targets do the same, once the prebuilt libraries are
   in `prebuilt/packaged` (step 2), which the build takes them from by
   itself: `MODE=release` builds `Release`, as CI does (without it they
   build `Debug`, into `_build/mac/Debug`, which CI never builds), and
   `make all-mac MODE=release` runs the three in turn. CI does not run
   these targets, so they have not been run on a Mac since they were
   written for it:

   ```sh
   make config-mac
   make compile-mac MODE=release
   make sign-mac MODE=release
   ```

   **Sign the output before running anything in it.** The build strips
   every binary after Xcode has signed it
   ([`tools/extract-debug-symbols.sh`](tools/extract-debug-symbols.sh)),
   so the signatures no longer match, and on Apple Silicon macOS kills
   the engine as it starts. `make sign-mac` runs
   [`tools/ci/sign_mac_app.py`](tools/ci/sign_mac_app.py), which signs
   it all again ad hoc, as the workflow's packaging does:

   ```sh
   python3 tools/ci/sign_mac_app.py _build/mac/Release
   ```

   Sign again after every build: the next build strips them again.

4. **Check.** The workflow checks the expected files, the architecture
   of the engines and that they link nothing outside the system, that
   every Mach-O file
   records macOS 11.0 (arm64 and x86_64) as its minimum and SDK
   11.0 (`tools/ci/check_macho_floor.py`), that the server engine runs a
   script, and compiles the checkout's IDE with the new development
   engine:

   ```sh
   python3 tools/ci/run_livecode_check.py compile --repo-layout --bin _build/mac/Release
   ```

5. **Package:** the workflow uploads `_build/mac/Release` as two
   tarballs (the `.dSYM` bundles in the second; static libraries and the
   build's own tools, GENTLE among them, in neither), and the job
   "Package mac-universal" joins the two architectures into one
   universal app, as described in [macOS app](#macos-app).

### A newer Xcode

Xcode 27 refuses to build for a macOS older than 12 (a deployment target
below 12.0 is a build error), so with it the steps above, which build
for macOS 11, fail. For a local build, set the oldest macOS of the build
in the environment before step 2, and keep it set through step 3:

```sh
export OXT_MAC_DEPLOYMENT_TARGET=12.0
```

The prebuilt libraries
([`prebuilt/scripts/platform.inc`](prebuilt/scripts/platform.inc)) and
`config.py` read it; `config.py` then passes `-Dmac_deployment_target`
and `-Dmac_sdk_version` to gyp, so that
[`config/mac.gypi`](config/mac.gypi) builds every target for it and the
binaries record it as their SDK version too (the linker wants that no
older than the minimum). `./config.sh --platform mac
-Dmac_deployment_target=12.0` is the same for the engine alone; the
prebuilt libraries read only the variable. A version older than 11.0, or
anything that is not a version, is refused. Prebuilt libraries already
built for 11.0 have to be built again: delete `prebuilt/packaged`,
`prebuilt/fetched` and `prebuilt/unpacked` first.

Such a build runs on macOS 12 and later only, and is not a release: CI
sets nothing, builds with Xcode 16.4 for macOS 11, and its Verify step
(`tools/ci/check_macho_floor.py`) fails on any file that records another
minimum or SDK. To run that check on a 12.0 build, give it 12.0:
`python3 tools/ci/check_macho_floor.py _build/mac/Release --arch arm64
--minos arm64=12.0 --sdk 12.0`. Run `./config.sh` again after
changing the variable: the Xcode project holds the value it was made
with.

## 14. Building the web engine

HTML5 standalones run the web engine: the standalone engine built with
[Emscripten](https://emscripten.org) into WebAssembly, which browsers
run. Most of its code for the web is in `engine/src/em-*.cpp`, and in
`engine/src/em-*.js` the JavaScript for what a browser does its own way
(events, dialogs, files, URLs, sound, the player, the browser widget and
printing), which
[`util/emscripten-javascriptify.py`](util/emscripten-javascriptify.py)
links with the engine. The engine waits with Asyncify: while a handler
waits, the engine saves its WebAssembly stack and hands control back to
the browser, whose events and timers resume it. What a stack can and
cannot do in a browser is in the guide
[Deploying Your Application](ide/Documentation/guides/Deploying%20Your%20Application.md).

A browser loads no libraries, so the externals that the web engine runs,
revXML, revZip, revDB, revDB's SQLite driver and revSpeech (with the
browser's speech synthesis,
[`revspeech/src/emscriptenspeech.cpp`](revspeech/src/emscriptenspeech.cpp)),
are linked into it, and registered by name before it starts
([`engine/src/em-externals.cpp`](engine/src/em-externals.cpp)): the
engine and revDB find them by the names they load them by. Every external
has its own copy of libexternal, so each one is compiled with
[`libexternal/src/external-static.h`](libexternal/src/external-static.h)
(and revDB and its driver with
[`revdb/src/dbdriver-static.h`](revdb/src/dbdriver-static.h)), which
gives the names they would all define a prefix of their own. The SQLite
driver reports SQL errors with C++ exceptions, so it and the SQLite
library are compiled to catch them, and the engine is linked with
exception catching on; the engine's own code is not.

OpenSSL is linked into the web engine too, for `encrypt`, `decrypt` and
`the cipherNames`, rather than loaded as `revsecurity`
([`engine/kernel.gyp`](engine/kernel.gyp)). It is built for the web
without what a browser cannot do and what the engine does not use there
([`prebuilt/scripts/build-openssl.sh`](prebuilt/scripts/build-openssl.sh)),
and the web engine has OpenSSL's ciphers without the sockets that SSL
secures (`OXTSSL_CRYPTO` in
[`engine/src/sysdefs.h`](engine/src/sysdefs.h)).

It is built on Linux by
[`tools/ci/build-web.sh`](tools/ci/build-web.sh), which the job "Web" of
every build workflow ([`.github/workflows/web.yml`](.github/workflows/web.yml))
runs in an `ubuntu:22.04` container, whose Python 3.10 is new enough for
Emscripten and runs gyp and `config.py` too. These are its steps:

1. **Tools** (as root in the container): the compilers and tools of the
   Linux build, without its libraries, and the Emscripten SDK of the
   version in `config/emscripten-version`:

   ```sh
   apt-get update
   apt-get install -y --no-install-recommends \
     build-essential gcc g++ make perl bison flex gawk pkg-config \
     python3 git curl ca-certificates bzip2 xz-utils zstd zip unzip file
   version=$(head -n 1 config/emscripten-version)
   git clone --depth 1 --branch "$version" https://github.com/emscripten-core/emsdk.git /opt/emsdk
   /opt/emsdk/emsdk install "$version"
   /opt/emsdk/emsdk activate "$version"
   source /opt/emsdk/emsdk_env.sh
   ```

   (A tag can be moved, so `web.yml` checks that the tag is the
   commit it pins in `EMSDK_COMMIT`; a new Emscripten version needs
   both.)

2. **Build:**

   ```sh
   tools/ci/build-web.sh web-runtime
   ```

   The first run builds the libraries that no server publishes, in
   `prebuilt/`: OpenSSL, ICU and the Thirdparty libraries for the web
   (`prebuilt/lib/emscripten/js`), and ICU, libz and libffi for the
   build's own tools, which run on Linux (`prebuilt/lib/linux/<arch>`;
   libz and libffi in a build folder `build-linux-<arch>` configured for
   nothing else). A later run builds only the engine, and
   `tools/ci/build-web.sh --libraries` only the libraries. The script
   sets `PREBUILT_SKIP_FETCH=1`, because the build would otherwise look
   for archives of those libraries (see [Settings](#settings)), and
   `WEB_JOBS` sets how many jobs make runs at once (by default, one for
   each processor). It writes the web runtime into the folder that it
   is given, which must be new or empty:

   | File | Contents |
   | --- | --- |
   | `standalone-community-<version>.js`, `.wasm` | The engine. `<version>` is `BUILD_SHORT_VERSION` in the file `version` (`9.7.1-BeyondEngine`), which is how the IDE's web builder asks for it. |
   | `standalone-community-<version>.html` | The page of a standalone, from `engine/rsrc/emscripten-html-template.html`. |
   | `lean/standalone-community-<version>.js`, `.wasm`, `.html` | The same engine without the xTalk Suite's libraries, which the web builder gives a standalone that uses none of them. |
   | `emscripten-standalone-template/` | The files every standalone gets: the two fonts it draws text with (Droid Sans, regular and bold). |
   | `emscripten-desktop-fonts/` | The desktop fonts (Arimo, Tinos, Cousine), which the builder adds for the Web pane's "Desktop fonts". |
   | `emscripten-startup-template.livecodescript` | The template of a standalone's startup script. |

3. **Check** it with the [web standalone check](#web-standalone-check),
   and run the engine's own tests in it with the
   [web engine tests](#web-engine-tests) (which need a desktop build
   output for its development engine and `lc-compile`):

   ```sh
   python3 tools/ci/web_check.py --runtime web-runtime --engine-cache /tmp/oxt-engine
   python3 tools/ci/web_tests.py --runtime web-runtime --bin linux-x86_64-bin
   ```

4. **Package:** `tools/oxt/package.py` installs the runtime in
   `Runtime/Emscripten/js`, where the installed IDE's web builder
   ([`ide-support/revsaveasemscriptenstandalone.livecodescript`](ide-support/revsaveasemscriptenstandalone.livecodescript))
   takes it from, when `OXT_WEB_RUNTIME` names it (see
   [Package](#package)). Every platform's package gets the same web
   runtime. The IDE run from a clone (repository mode) takes the engine
   and the page from `emscripten-bin` instead, and the templates from
   `engine/rsrc`: to make HTML5 standalones with it, copy the three
   engine files there.

After a change to the engine, the build folder that the script
configured (`make config-emscripten`) builds the engine again by
itself, which compiles only what changed:

```sh
source /opt/emsdk/emsdk_env.sh
export PREBUILT_SKIP_FETCH=1
BUILDTYPE=Release emmake make -C build-emscripten/livecode javascriptify -j"$(nproc)"
```

The engine and the page are in `build-emscripten/livecode/out/Release`.

### The web IDE

The web IDE is the IDE run in a web page by the development engine built
for the web ([`tools/web-ide/README.md`](tools/web-ide/README.md) says
what works in it and how it is put together). It is built from an
installed Linux OXT-Beyond, whose Extensions, Dictionary and binary stacks
it takes, with this checkout's script-only stacks over them:

```sh
tools/ci/build-web-ide.sh <installed OXT-Beyond> web-ide-site
```

The script runs `tools/ci/build-web.sh --libraries` first, then builds the
web IDE's engine (the targets `development-web` and
`javascriptify-development` of [`engine/engine.gyp`](engine/engine.gyp),
which the web standalone engine's build does not build), then the site
with [`tools/web-ide/build_site.py`](tools/web-ide/build_site.py). The
site is static files: serve the folder with any web server (for example
`python3 -m http.server` in it) and open its `index.html`.

#### The xTalk Suite's libraries in the web IDE (experimental)

A browser opens no native library, so the web IDE's engine links the
xTalk Suite's SodiumXT, Box2Dxt, CoinXT, DataChannelXT, box3dxt,
render3dxt, audioxt, xlsxt, gamepadxt, webpxt, barcodext, midixt and
spellxt into itself, and the extensions the IDE ships call them unchanged
([`engine/src/em-xtalk-web.cpp`](engine/src/em-xtalk-web.cpp) says how
they are registered). The web standalone engine, which every HTML5
standalone and the Stack Player are built on, links them too
(`tools/ci/build-web.sh` fetches them); the desktop engines link none. Each member builds its library for the web as
`src/code/wasm32-emscripten/<name>.a`, and `"web_libraries"` in
[`tools/oxt/xtalk-extensions.json`](tools/oxt/xtalk-extensions.json) pins
each archive (repository, commit, SHA-256, and the Emscripten version it
was built with, which must be `config/emscripten-version`'s).
`build-web-ide.sh` fetches them with
[`tools/web-ide/xtalk_web_libraries.py`](tools/web-ide/xtalk_web_libraries.py),
which makes every symbol of each object local but its table, so that two
members carrying the same vendored code link side by side.
DataChannelXT's web build is not libdatachannel: it is the same `dcx_*`
contract over the browser's own WebRTC (`RTCPeerConnection`), so peers
and channels behave as the browser's do. gamepadxt's is SDL's gamepad
layer as SDL builds it for the web, which reads the browser's Gamepad
API: a browser shows a page a controller only after a button on it is
pressed, and gamepadxt's virtual pads need no controller at all. midixt's
web build, like DataChannelXT's, is not its desktop library: it is the
same `midi_*` shim over the browser's Web MIDI instead of RtMidi, which
asks the visitor once, at the first call that lists or opens a port, and
refuses a virtual port, which Web MIDI cannot make; what arrives waits in
a queue that `midiPoll` drains. spellxt's is its desktop library,
Hunspell, which reads a dictionary's two files from the page's own file
system: a stack downloads them, or writes them, there first. TorrentXT
and ENetXT need raw
TCP and UDP sockets, which a page cannot open, and OnionXT a tor daemon
reached over TCP, so none of them has a web build: a call to TorrentXT
or ENetXT throws an error a script can catch, and OnionXT's script runs
but cannot connect. curlxt has no web build either: it is not among the
`web_libraries`.

```sh
python3 tools/web-ide/xtalk_web_libraries.py list            # the pins
python3 tools/web-ide/xtalk_web_libraries.py pin --commit SHA  # after the suite rebuilt them
XTALK_WEB_LOCAL=<xTalk Suite checkout> tools/ci/build-web-ide.sh <installed OXT-Beyond> web-ide-site
NO_XTALK_WEB=1 tools/ci/build-web-ide.sh <installed OXT-Beyond> web-ide-site   # link none
```

The job "Web IDE xTalk Suite" of `web-ide.yml` runs
[`tools/ci/web-ide-xtalk.livecodescript`](tools/ci/web-ide-xtalk.livecodescript)
in the web IDE in Chromium, Firefox and WebKit (with
`tools/ci/web_ide_tour.py --tour`): known-answer checks of the
libraries, xTalk Chat against a local Nostr relay
([`tools/ci/nostr_test_relay.py`](tools/ci/nostr_test_relay.py)), Hold'em's
self-test, the Box2Dxt platformer, DataChannelXT's own harness (a live
loopback in the page), midixt's ports through a stand-in for the
browser's Web MIDI with a loop cable (CI's browsers have no MIDI device)
and the refusals of TorrentXT and ENetXT, with the
apps, that harness and NostrXT's relay
library (which has a browser transport) taken from the suite at the
pinned commit (`xtalk_web_libraries.py test-files`).

## 15. Building the Android engine

Packages ship the Android engines of the runtimes asset, LiveCode
Community 9.6.3's, built with NDK r15 and its standalone toolchains (GNU
binutils, the bfd linker, Android 4.1 as the lowest). This tree also builds
them itself with a current NDK (the Android plan's phase 2), beside the
9.6.3 engine, which stays the builder's default: a package has it only
when its stack asks for it, with
`set the cRevStandaloneSettings["android,engine"] of stack "<name>" to "beyond"`
(the Android card's **OXT-Beyond engine** box, "OXT-Beyond engine
(preview)" until 0.2.8, under the device capabilities: a copy of
"Android x86_64" in the build targets' group, made by the
`android-card-engine-*.txt` IDE stack patches, which the group's script
stores, beyond when ticked and empty when not, and the card's behaviour
shows; the UI tour clicks it, and checks that the group, grown over the
card to hold it, takes no click from the controls under it). From 0.2.8
the card asks for it for a stack set up for Android then: the first
architecture such a stack ticks ticks the box too, and stores beyond,
when the runtimes carry this engine (`updateAndroidArch` on the card asks
the builder's `androidEngineOnFirstTarget`, with the settings as they
were before the tick). Every other stack keeps what it has, so it is
built as before: one with an architecture saved (ticked or not) or the
`android` setting (on or off, as LiveCode saved it before it had
architectures), one that names an engine, and any stack when the
runtimes have no Beyond folder. The Android check's units
(`unitFirstTargetEngine`) run the rule, and the UI tour ticks a first
architecture for a new stack, one set up before and one that names
9.6.3 (`tourAndroidFirstTargetEngine`). The builder (`androidRuntimeFolder`) then takes every file of the
runtime's from `Runtime/Android/Beyond`, where runtimes that carry this
engine keep it as a whole runtime of its own (the folder that
`build-android.sh` writes, below), and not one from 9.6.3's: the engines
and externals, the Java layer, the manifest and the files beside them. An
empty setting or `"9.6.3"` builds with 9.6.3's from `Runtime/Android`, as
before; asked of runtimes without the Beyond folder, or for any other
name, the build stops and says why.

[`tools/ci/build-android.sh`](tools/ci/build-android.sh) builds the
engine (`Standalone`) and the externals an Android standalone can include
(`RevDb`, `DbSqlite`, `DbMysql`, `RevXml`, `RevZip`, `RevSecurity`,
`RevPdfPrinter`) for one architecture, with the Java layer and the files
the builder puts beside them, into a folder laid out as
`Runtime/Android` (the libraries stripped of their debug information,
which `debug/<abi>` keeps):

```sh
export ANDROID_SDK=<sdk>       # with ndk;<config/android-ndk-version>, platforms;android-36 and build tools
tools/ci/build-android.sh arm64 android-runtime     # or armv7, x86_64, x86
tools/ci/build-android.sh arm64 --libraries         # only the libraries
python3 tools/ci/android_engine.py check android-runtime --abi arm64-v8a
python3 tools/ci/android_java.py jni --classes android-runtime/Classes --runtime android-runtime
```

It needs Linux x86_64 with the tools of a Linux build (Python 3.8 or
later as `python3` among them), a JDK, and the SDK with the NDK of
[`config/android-ndk-version`](config/android-ndk-version). The NDK's own
toolchain builds everything: Clang with the lowest Android in its target
(API 21, Android 5.0, the lowest a current NDK builds for), the LLVM
tools, the lld linker, and libc++ linked into each library. `config.py`
chooses it for the engine, and `prebuilt/scripts/android.inc` for the
libraries, when there is no standalone toolchain (`ANDROID_TOOLCHAIN`, or
`~/android/toolchain/standalone-<arch>`); with one, both build as before.
`ANDROID_FUSE_LD` names the linker to `config/android-settings.gypi`
(`bfd` with a standalone toolchain, `lld` without), and `engine/engine.gyp`
gives the engine's link the linker script for it: GNU ld takes
`engine/standalone-android.link` as before, and lld a copy,
`engine/standalone-android-lld.link`, that puts `.got` inside RELRO
(lld counts it as RELRO wherever a script puts it, and with the old
script RELRO ended in the page `.data` starts in, which Android's loader
makes read-only whole: the engine died loading on the emulator). On
that route the settings also keep code's checks of a null `this`
(`-fno-delete-null-pointer-checks`), which a current Clang deletes and
which HarfBuzz 0.9.28 made for every null object it destroyed: the
engine died on its first text without it, where NDK r16's Clang, which
built the 9.6.3 engine, kept them. (HarfBuzz 15.2.0, bundled since
0.2.8-experimental.5, makes no such check; the setting is kept for the
rest of the code.) Like the web engine's script, it builds the prebuilt libraries that no server publishes:
OpenSSL, ICU and the Thirdparty libraries for Android, into
`prebuilt/lib/android/<arch>/ndk21r<NDK major>`, and ICU, libz and libffi
for the build's host tools.

`android_engine.py check` checks each library as Android and the IDE's
builder will take it: the right machine and word size; every LOAD segment
of a 64-bit one aligned to 16 KB (Android 15's devices with 16 KB pages
load nothing aligned to less, and Google Play asks it of apps that target
Android 15); no text relocations, which Android 6.0 and later refuse;
nothing writable but RELRO in the pages RELRO starts and ends in, at 16 KB
for the 64-bit ABIs and 4 KB for the others (Android's loader makes those
pages read-only whole, so the first write to what shares them crashes);
only Android's own system libraries needed (never `libc++_shared.so`);
API 21 in the note the NDK writes; and in the engine, the `.project`
section that the builder writes the stack into, last in memory and at the
end of the last LOAD segment (as `OXTDeployToELF` in
`engine/src/deploy_linux.cpp` requires), and `JNI_OnLoad`. `android_java.py
jni` checks the engine against the Java layer built with it.

The workflow "Android engine"
([`android-engine.yml`](.github/workflows/android-engine.yml)) runs both
for each architecture in an Ubuntu 22.04 container with the runner's
Android SDK, on a pull request that changes what the engine is built from
and every night on `main` when `main` has changed any of that, and keeps
each folder for 14 days as
`android-engine-<abi>`. The "Runtimes asset" workflow takes a run's four
folders into the runtimes asset, as `Runtime/Android/Beyond`, when it is
given the run's id (`android-engine-run`): the run must be of the builds'
commit, and its build jobs and emulator job must have passed. The
workflow runs on `main` once a night at most,
so for a later commit start it by hand first (Actions > Android engine >
Run workflow). The libraries come from a cache keyed by what
they are built with, so a change to the engine builds only the engine.

Its "Android engine on the emulator" job then runs the engine. It makes
the four folders one runtime, and puts it and this checkout's builder
into the latest release's IDE:

```sh
python3 tools/ci/android_engine.py merge <runtime> <arm64-v8a> <armeabi-v7a> <x86> <x86_64>
python3 tools/ci/android_check.py overlay --root <ide> --beyond <runtime>
```

`merge` takes each architecture's engine and externals from the one
folder that has it, and the files beside them from the first folder,
which every other folder must have the same (the Java layer, which each
build job compiles apart, with the same files in it whatever their
dates); nothing else (not `debug/`), and nothing at all when a file is
missing or differs, so that the runtime the emulators run is made as
the one a runtimes asset carries: the "Runtimes asset" workflow runs the
same `merge` on the same run's folders, and
[`make_runtimes_asset.py --android-engine`](tools/oxt/README.md#the-runtimes-asset)
checks the runtime again before the archive takes it.

`--beyond` puts the runtime beside the release's, as
`Runtime/Android/Beyond`, where the builder takes it for a stack that asks
for it: every architecture's engine and externals, and the Java layer and
the files beside them, the release's own runtime left as it is. It
changes nothing when the runtime lacks one of them. A `Beyond` folder the
release has already (its own, as the runtimes carry it from
0.2.7-rc.6.19 on) is taken away as a whole first, so that the probes are
built from this checkout's engine and none of the release's files, and
no package mixes the two engines; one that is a link or a file is
refused.
(`--engine` instead puts them over the release's own, each over its file
of that name.) The builder there builds the app probe and the Java
layer's probe (debug, for all four architectures) as stacks whose
`"android,engine"` is `"beyond"` (`ide --android-engine beyond`), and
`verify --engine <runtime>` checks that each package's engine is the one
built here, so that the setting picked it: the same code (its `.text`
section, which the builder's deploy writes out as it was). The Android
standalone check's units (`unitEngine`) run the builder's choice itself,
with the release's runtime and a `Beyond` folder they make and take away. Both probes then run on an Android 13 emulator
and on the first image with 16 KB pages, with the checks that the
[Android standalone check](#android-standalone-check) makes of them with
the 9.6.3 engine: the Java layer's probe's notification permission, its
picture and its back key; neither probe drawn under the system bars.
And the app probe, which carries this checkout's Java layer (with
`RelaunchActivity`), is run with `--font-scale`, `--density` and
`--relaunch`, as that check runs it with the 9.6.3 engine: the engine
starts once in a process, so the app goes on in its process through a
font size change, starts again in a new one for a density change, and
opens again in a new one once the back key has quit its stack. There
only, and not with the 9.6.3 engine, which hangs there, it is also run
with `--density-in-wait`: a tap makes the probe's `mouseUp` wait 20
seconds with messages, and the density changes while it waits, so that
the engine, let go on to finish as Android destroys the activity, yields
to Android's thread again before it has finished: `doDestroy` (in
`engine/src/mblandroidstart.cpp`) lets it go on until it has, where it
once joined the engine thread at once and both waited for good. The
script's wait then ends at once (`OXTScreenDC::wait`, with "wait:
aborted"), and the check fails a process that held Android's thread for
more than 5 seconds as its activity went (from its stop to the activity
made again, by the events buffer): the engine once waited out the wait
there, and Android called the app not responding. A tap that a system
hiccup took (another app's "isn't responding" dialog in front of the
probe, its window without the focus, its activity paused) is given once
more; one with nothing in its way is a failure at once. The screen that
says where to tap is taken up to three times, a second apart, as one
screencap came back cut short on the 16 KB image.
