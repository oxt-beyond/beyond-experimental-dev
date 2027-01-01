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

"""Write the release notes of an OXT-Beyond release for Windows, macOS and
Linux (Markdown, for gh release create --notes-file).

  python3 tools/ci/release_notes.py --version V [--commit SHA]
      (--dir DIR | --files NAME... | --files-from FILE)
      [--out FILE] [--excerpt] [--strict] [--summary]

The files are the release's (tools/ci/release_assets.py: --dir is the
folder that its "assemble" wrote; --files and --files-from, one name per
line, give the names alone, to try the notes without the files). They
must be exactly the files release_assets.py expects for --version, so the
notes never name a file that the release lacks, nor leave one out. A
version with a pre-release part (0.1.0-beta.1: anything after a "-") is
a pre-release, as release.yml marks it on GitHub.

The first lines are what every user of the IDE's update check sees:
ide/Toolset/libraries/oxtbeyondupdater.livecodescript shows at most 12
lines of the notes (runs of empty lines counted as one, Markdown heading
marks dropped) and at most 700 characters, as plain text. So the notes
open with INTRO: what the release is, which file to download for each
platform and its minimum system, the Gatekeeper step of the macOS app,
the extensions' higher minimums, and a pointer to the rest; no Markdown
links or code spans there, which the dialog would show as they are.
Then what the release changes, in words, when docs/releases/<version>.md
has it (whats_new); one section per platform with its files and what it
needs; the files of all platforms and how to check them against
SHA256SUMS; and where the parts come from. --changes FILE puts GitHub's
generated list of changes since the previous release after them
(release.yml fetches it when it creates the release), without the author
GitHub names on each line: OXT-Beyond is a community effort, and its
release notes name no authors (without_authors, which the nightly's notes
use too).

--excerpt prints what the update check shows of these notes (see
updater_excerpt) instead of the notes. The script checks that the
excerpt is exactly INTRO, whole; when it is not (a very long version
string can push it over 700 characters), it warns, or with --strict
fails. --summary appends the excerpt and the notes to the GitHub
Actions job summary.

Only the Python 3 standard library is used.
"""

import argparse
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import release_assets  # noqa: E402
import components  # noqa: E402  (tools/oxt, which release_assets puts on the path)

# The pinned runtimes asset, which every package carries: its record says
# which parts of the Android runtime were built from this repository
ASSETS = os.path.join(os.path.dirname(os.path.dirname(HERE)), 'tools', 'oxt', 'external-assets.json')

# What a release changes, written by hand for its page: <version>.md here
WHATS_NEW = os.path.join(os.path.dirname(os.path.dirname(HERE)), 'docs', 'releases')

# oxtbeyondupdater.livecodescript kExcerptLines and kExcerptChars
EXCERPT_LINES = 12
EXCERPT_CHARS = 700

# The minimum systems, as README.md states them and the builds check them
# (build-linux.yml: glibc 2.31 by check_elf_floor.py; build-macos.yml:
# 11.0 by check_macho_floor.py; the xTalk Suite libraries'
# floors by check_native_deps.py and check_linux_libraries.py)
WINDOWS_MIN = 'Windows 10 or later (x64)'
# (Every Apple Silicon Mac came with macOS 11 or later)
MAC_MIN = 'macOS 11 or later'
LINUX_MIN = 'Linux x86-64 (glibc 2.31 or later)'

# Twelve lines for the update check (blank lines count), with the version
# and the file names filled in; about 610 characters for a version such as
# 0.1.0, which leaves room for a pre-release part. Plain text: see the
# module comment.
INTRO = '''\
OXT-Beyond {version} for Windows, macOS and Linux.{pre}

Download from the release page, under Assets:
- {windows_min}: {root}-win-x86_64-setup.exe
- {mac_min}: {root}-mac-universal.dmg
- {linux_min}: {root}-linux-x86_64.tar.xz or .AppImage (64-bit ARM: -linux-arm64.tar.xz or .AppImage)

The Mac app is not notarized, so macOS blocks it until you allow it (see below).

The bundled xTalk extensions need macOS 10.15 or later on an Intel Mac.

The notes below list every file, what each platform needs, and how to check downloads.
'''

BODY = '''\
## Windows (x64)

Needs 64-bit Windows 10 or later.

- `{root}-win-x86_64-setup.exe`: the installer. It installs OXT-Beyond Experimental for all users or only for you, in a folder of its own beside OXT-Beyond and never over it, and adds a Start menu shortcut; the .oxtstack and .oxtscript file types are a box to tick.
- `{root}-win-x86_64-portable.zip`: the same program folder without an installer. Extract it and run `OXT-Beyond.exe`.
- `{root}-win-x86_64-core-setup.exe` and `{root}-win-x86_64-core-portable.zip`: the Core download, the same program without the standalone runtimes for other platforms and without the xTalk Suite extensions. The Core installer installs the same OXT-Beyond Experimental as the full one, in the same folder. Tools > Components... adds what it leaves out (see *Components* below).
- `{root}-win-x86_64-binaries.zip`: the engine, externals and tools as built (`win-x86_64-bin`), without debug symbols, plus the licence files.
- `{root}-win-x86_64-symbols.zip`: debug symbols (`*.pdb`) for the binaries.
- `{root}-win-x86_64-server.zip`: OXT-Beyond Server, the server engine that runs `.lc` pages on a web server (see *Server* below).

The executables are not code-signed, so Windows SmartScreen may warn when they are run for the first time.

## macOS (Apple Silicon and Intel)

One universal app, `OXT-Beyond Experimental.app`, which installs beside `OXT-Beyond.app` and never over it. It needs macOS 11 Big Sur or later, on Apple Silicon and on an Intel Mac (up to 0.2.7-rc.6.18, macOS 10.13 High Sierra on Intel; on macOS 10.15 Catalina it hung at launch). Standalones built with it need macOS 11 too.

- `{root}-mac-universal.dmg`: the disk image. Open it and drag OXT-Beyond Experimental onto the Applications folder next to it.
- `{root}-mac-universal.zip`: the same app, for scripted installs (`ditto -x -k {root}-mac-universal.zip /Applications`).
- `{root}-mac-universal-core.dmg` and `{root}-mac-universal-core.zip`: the Core download, the same app without the standalone runtimes for Windows, Linux, Android and the web and without the xTalk Suite extensions (it keeps the macOS runtimes). Tools > Components... adds what it leaves out (see *Components* below).
- `{root}-mac-universal-binaries.tar.xz`: the build output (`Release/`, the Apple Silicon and Intel builds joined with lipo), signed ad hoc, without debug symbols and the build's own tools, plus the licence files.
- `{root}-mac-universal-symbols.zip`: debug symbols (`.dSYM` bundles) for the binaries.
- `{root}-mac-universal-server.zip`: OXT-Beyond Server, the server engine that runs `.lc` pages on a web server (see *Server* below).

**Opening it for the first time.** The app is signed ad hoc: it is not signed with an Apple Developer ID and not notarized by Apple, so macOS does not open a downloaded copy until you allow it. You do this once. On macOS 15 Sequoia and later:

1. Double-click OXT-Beyond Experimental. macOS says that it was not opened; click **Done** (not *Move to Trash*).
2. Open **System Settings > Privacy & Security** and scroll down to *Security*. Next to "OXT-Beyond Experimental was blocked to protect your Mac", click **Open Anyway**.
3. Confirm with **Open Anyway** and your password (or Touch ID).

On macOS 13 and 14, Control-click the app in Finder, choose *Open* and then *Open* again; on macOS 12 and earlier, the button is in *System Preferences > Security & Privacy > General*. Or, in Terminal, remove the quarantine flag that the browser set on the download:

```sh
xattr -dr com.apple.quarantine '/Applications/OXT-Beyond Experimental.app'
```

The same command helps if macOS says the app "is damaged and can't be opened": that is how some macOS versions report an app that is not notarized.

## Linux (x86-64)

Needs 64-bit x86 Linux with glibc 2.31 or later (Ubuntu 20.04, Debian 11, Fedora 32 or later) and an X11 desktop (on Wayland it runs through XWayland), {linux_gtk} The launcher names any library that is missing, with its package. The browser widget and revBrowser also need NSS, ALSA and a few more X11 libraries for CEF; without them the browser widget uses WebKitGTK where it is installed (`libwebkit2gtk-4.1-0`) and revBrowser has no browser, and with neither the launcher turns the browser off. The bundled xTalk Suite extensions need nothing more: their libraries need glibc 2.28 at most and carry their own OpenSSL.

- `{root}-linux-x86_64.tar.xz`: the program folder `{root}{build}`. Extract it (onto a Linux file system, or a USB drive formatted FAT or exFAT, where `./oxt-beyond` copies the files tar could not hard-link the first time it starts) and run `./oxt-beyond` in it, or run `./install.sh` to install it for yourself: under `~/.local/share/oxt-beyond-experimental`, beside an OXT-Beyond installed there and never over it, with a menu entry, icons and the command `oxt-beyond-experimental`, without administrator rights (`./install.sh --open-files` also opens .oxtstack and .oxtscript files with it).
- `{root}-linux-x86_64-core.tar.xz`: the Core download, the same program folder without the standalone runtimes for other platforms and without the xTalk Suite extensions, installed the same way. Tools > Components... adds what it leaves out (see *Components* below).
- `{root}-linux-x86_64{build}-binaries.tar.xz`: the engine, externals and tools as built (`linux-x86_64{build}-bin`), without debug symbols and the build's own tools, plus the licence files.
- `{root}-linux-x86_64{build}-symbols.tar.xz`: debug symbols (`.dbg` files) for the binaries.
- `{root}-linux-x86_64-server.zip`: OXT-Beyond Server, the server engine that runs `.lc` pages on a web server (see *Server* below).
- `{root}-linux-x86_64.AppImage`: the same program folder as the tar.xz, unchanged, as one file that runs where you save it, with nothing to extract or install. Make it executable and start it: `chmod +x {root}-linux-x86_64.AppImage`, then `./{root}-linux-x86_64.AppImage` (or tick *Allow executing file as program* in its properties and double-click it). It needs what the tar.xz needs, and FUSE, which most desktops have (where there is none, as in a container, add `--appimage-extract-and-run`); it needs no libfuse2. Its program folder is read-only, as in an install for all users on Windows. New after 0.2.8-dp.3 and experimental. It brings no file types, and its menu entry and icon are named `oxt-beyond-experimental`, so that it sits beside OXT-Beyond. For a menu entry, use the tar.xz's `install.sh` (`--open-files` adds the file types), or a tool such as AppImageLauncher or Gear Lever.

## Linux (64-bit ARM)

For 64-bit ARM Linux with glibc 2.31 or later: a Raspberry Pi 3, 4 or 5 running a 64-bit system (Raspberry Pi OS 64-bit, Ubuntu), or an ARM server. It needs what the x86-64 package needs, and is installed the same way. New in 0.2.4-rc.2 and experimental. It has no revBrowser, because CEF, the browser engine revBrowser uses, has no Linux ARM build at the version OXT-Beyond uses; its browser widget uses WebKitGTK instead (`sudo apt install libwebkit2gtk-4.1-0`), and everything else, the player and the bundled xTalk Suite extensions included, is there, with the same glibc needs as on x86-64. It is built and tested on GitHub's ARM machines; no Raspberry Pi has run it in CI.

- `{root}-linux-arm64.tar.xz`: the program folder `{root}{build}`, as for x86-64.
- `{root}-linux-arm64-core.tar.xz`: the Core download, as for x86-64.
- `{root}-linux-arm64{build}-binaries.tar.xz`: the engine, externals and tools as built (`linux-arm64{build}-bin`), without debug symbols and the build's own tools, plus the licence files.
- `{root}-linux-arm64{build}-symbols.tar.xz`: debug symbols (`.dbg` files) for the binaries.
- `{root}-linux-arm64-server.zip`: OXT-Beyond Server, the server engine that runs `.lc` pages on a web server (see *Server* below).
- `{root}-linux-arm64.AppImage`: the program folder as one file that runs where you save it, as for x86-64.

{linux_second}
## Plugins for other xTalks

The xTalk Assistant and the xTalk MCP Bridge, which are built into OXT-Beyond, as extension packages for the IDEs of LiveCode Community 9, HyperXTalk and OpenXTalk. Install one with Tools > Extension Manager and its install button; it is then in Development > Plugins. OXT-Beyond does not need them. Experimental: checked as the Extension Manager checks a package, and not yet tried in every one of those IDEs (see `tools/plugins/README.md`).

- `{root}-xtalk-assistant-plugin.lce`: the xTalk Assistant.
- `{root}-mcp-bridge-plugin.lce`: the xTalk MCP Bridge, which lets Claude work in the IDE.

## Web

The Stack Player: OXT-Beyond's web engine with a stack that opens any stack you give it, so that people can try stacks in a browser. Put the folder in the zip on any web server (browsers do not run it from a file on disk) and open its `index.html`; then open or drop a stack file, a folder or a `.zip` with a stack and its files. It carries every script library, the web externals (revXML, revZip, revDB with SQLite, revSpeech) and every widget and library extension that run in a browser, and keeps the stacks it opened, and what they save, in the browser for the next visit. New in 0.2.7-rc.3 and experimental; it opens HyperCard stacks as File > Import Stack does on the desktop, and the stacks on a Mac disk image (see `tools/web-player/README.md`).

- `{root}-web-player.zip`: the Stack Player's folder.

The web IDE: the OXT-Beyond IDE itself in a web page, run by its own engine built for the web, with the Script Editor, the Property Inspector, the Message Box, the Dictionary and the xTalk Academy. Extract the zip and, in its folder, double-click `Start Web IDE.bat` on Windows or run `python3 serve.py` on macOS and Linux (it needs Python 3); your browser then opens it at `http://localhost:8000/`. Or put the folder's files on any web server. Stacks you make are kept in the browser, and File > Download Stack gives you a copy. Experimental: building standalones and a few other things a browser cannot do are left out (see `tools/web-ide/README.md`).

- `{root}-web-ide.zip`: the web IDE's folder, with its README.

The web bundle: the web IDE and the Stack Player together, ready to put on your own web site (shared hosting, nginx, Caddy or GitHub Pages), with compressed copies of the big files made once and the settings each of those servers needs. Put the two folders on two host names (for example ide.example.org and play.example.org), as its `README.txt` says. To keep the stacks made in the web IDE on your server instead of in each browser, run the web host on the two zips above (`tools/web-host/README.md`). New after 0.2.7 and experimental.

- `{root}-web-bundle.zip`: the web IDE's and the Stack Player's sites, with their web server settings.

## Components

A Core download is the whole program without the standalone runtimes for other platforms and without the xTalk Suite extensions; it builds standalones for the computer it runs on. In the IDE, Tools > Components... lists what it left out, downloads what you tick from this release, checks each file against the size and SHA-256 in the list below, and installs it into your own folders, outside the program's folder; the same window removes it again. A runtime serves the version it came with, so a new version of the program needs its runtimes again; the extensions stay installed. When a stack uses an extension that is not installed, the IDE says which one and offers to add it. A full download has every component already. With no internet connection, download a file here and use the window's *Install from File*.

{components}

## Server

OXT-Beyond Server runs xTalk scripts on a web server, as LiveCode Server did: a page is a `.lc` file with xTalk between `<?lc` and `?>`, which reads the request in `$_GET`, `$_POST`, `$_FILES`, `$_COOKIE` and `$_SERVER` and answers with `put header`, `put cookie` and `put`. Each zip above holds the engine `oxt-beyond-server` (and the same file as `livecode-community-server`, its name up to 0.2.9, so that a set-up made for that name runs it) with its `externals` (revDB, revXML, revZip) and `drivers` (SQLite, MySQL, PostgreSQL, ODBC) in the layout of LiveCode Community's server zips, so a web server set up for one runs it unchanged; its `README.txt` says how to set it up with Apache, IIS or nginx and what to change before putting it on the internet. New in 0.2.7-rc.6.15 and experimental. Every build runs it as a CGI program on each platform, and through Apache on Linux.

## All platforms

- `{root}-xtalk-sources.zip`: every file of the bundled xTalk Suite extensions as this release took it from their repositories, with the manifest that pins them, so that the release can be rebuilt without those repositories (see BUILDING.md, "xTalk Suite extensions").
- `SHA256SUMS`: SHA-256 checksums of all the files above.

**Checking a download.** Compare its SHA-256 with the line for it in `SHA256SUMS`:

- Windows, in Command Prompt: `certutil -hashfile {root}-win-x86_64-setup.exe SHA256`
- macOS, in Terminal: `shasum -a 256 {root}-mac-universal.dmg`
- Linux, in the folder with the download and `SHA256SUMS`: `sha256sum -c SHA256SUMS --ignore-missing`

## About this release

Made by the "Release" workflow (`.github/workflows/release.yml`){commit}, which builds and tests all three platforms and publishes the release only when every package has passed.

The full downloads include the xTalk Suite's extensions (SodiumXT, TorrentXT, enetxt, DataChannelXT, Box2Dxt, CoinXT, OnionXT, NostrXT and the others listed under *Components*) in their `Extensions` folder, taken from their repositories (a member's own, or the suite's) at the commits listed in `Extensions/XTALK-EXTENSIONS.txt`.

Each package's engine, externals and tools are built from this repository, for Windows x86-64, for macOS (Apple Silicon and Intel, joined into universal files) and for Linux x86-64 and arm64, and so are the standalone runtimes every full package carries for Windows (x86-64 and x86) and Linux (x86-64 and x86), with the time zone library code for them. Each full package also carries the HTML5 standalone runtime for web browsers, built from this repository into WebAssembly. {android} Only the macOS package has the macOS runtimes.

OXT-Beyond continues OpenXTalk Lite, started by Terry Little, with contributions from the OpenXTalk community. It is based on LiveCode Community and licensed under the GNU GPL version 3. It includes fixes and features adapted from HyperXTalk (by Emily-Elizabeth Howard, Mark Wieder, Brian Milby, BerndN, docmeth02 and others) and fixes reported by the OpenXTalk forum's testers, named in CHANGELOG.md; THIRD-PARTY-NOTICES.md lists the third-party components and their licences.
'''


# What the notes say of the two Linux downloads, by the GTK of the one to take
# first (release_assets.LINUX_GTK): what that one needs, and the section of the
# other one
LINUX_NEEDS = {
    2: ('with GTK 2: on Debian and Ubuntu the package `libgtk2.0-0` (`libgtk2.0-0t64` on Ubuntu 24.04 and Debian 13), '
        'on Fedora `gtk2`. For a system that has no GTK 2 any more there is a second download (see *Linux with GTK 3* '
        'below).'),
    3: ('with GTK 3, which most desktops have: on Debian and Ubuntu the package `libgtk-3-0` (`libgtk-3-0t64` on '
        'Ubuntu 24.04 and Debian 13), on Fedora `gtk3`. For a stack with an old external that uses GTK 2 itself '
        'there is a second download (see *Linux with GTK 2* below).'),
}
LINUX_SECOND = {
    2: '''\
## Linux with GTK 3

A second Linux download, for x86-64 and for 64-bit ARM: the same program, with an engine that uses GTK 3 in place of GTK 2. The downloads above are the ones to take first. Take this one where the system has no GTK 2 any more, as on Red Hat Enterprise Linux 10 and Arch Linux, or to try what may become the default later. New in 0.2.10-experimental.1 and experimental.

It needs what the downloads above need, but GTK 3 in place of GTK 2: on Debian and Ubuntu the package `libgtk-3-0` (`libgtk-3-0t64` on Ubuntu 24.04 and Debian 13), on Fedora `gtk3`. Stacks and scripts work in it as in the other. What to know before you take it:

- **An old external that uses GTK 2 itself does not work in it**, because one program cannot hold both. For a stack with such an external (one made for Linux that shows windows or controls of its own), take the GTK 2 download. Other externals work in either, and so does everything that comes with OXT-Beyond.
- Buttons, menus and scroll bars look as the desktop's GTK 3 theme draws them. Their places and sizes stay the same on the usual desktops.
- A standalone for Linux that you build with it uses GTK 3 too, when it is for the same kind of processor as your computer, so the people who run it need GTK 3. A standalone for another kind of processor uses GTK 2, as one that is built on Windows or on a Mac does.
- `./install.sh` puts it where it puts the GTK 2 one, so installing one of them replaces the other. To have both, run them from their folders, or as AppImages.

The files, each as the one of the same name without `-gtk3` above (the server and the web player have no GTK, so there is one of each):

- `{root}-linux-x86_64-gtk3.tar.xz` and `{root}-linux-arm64-gtk3.tar.xz`: the program folder `{root}-gtk3`.
- `{root}-linux-x86_64-gtk3-core.tar.xz` and `{root}-linux-arm64-gtk3-core.tar.xz`: the Core download.
- `{root}-linux-x86_64-gtk3.AppImage` and `{root}-linux-arm64-gtk3.AppImage`: the program folder as one file that runs where you save it.
- `{root}-linux-x86_64-gtk3-binaries.tar.xz` and `{root}-linux-arm64-gtk3-binaries.tar.xz`: the engine, externals and tools as built.
- `{root}-linux-x86_64-gtk3-symbols.tar.xz` and `{root}-linux-arm64-gtk3-symbols.tar.xz`: debug symbols (`.dbg` files) for the binaries.
''',
    3: '''\
## Linux with GTK 2

A second Linux download, for x86-64 and for 64-bit ARM: the same program, with an engine that uses GTK 2 in place of GTK 3, as LiveCode did. The downloads above are the ones to take first. Take this one when:

- **a stack has an old external that uses GTK 2 itself** (one made for Linux that shows windows or controls of its own). It does not work in the downloads above, because one program cannot hold both. Other externals work in either, and so does everything that comes with OXT-Beyond;
- the people who run the Linux standalones that you build have GTK 2 and no GTK 3. A standalone for the same kind of processor as your computer uses the GTK of the download that built it. A standalone for another kind of processor uses GTK 2, as one that is built on Windows or on a Mac does.

It needs GTK 2 in place of GTK 3: on Debian and Ubuntu the package `libgtk2.0-0` (`libgtk2.0-0t64` on Ubuntu 24.04 and Debian 13), on Fedora `gtk2`. Stacks and scripts work in it as in the other. Buttons, menus and scroll bars look as the desktop's GTK 2 theme draws them.

`./install.sh` puts it where it puts the GTK 3 one, so installing one of them replaces the other. To have both, run them from their folders, or as AppImages.

The files (the server and the web player have no GTK, so there is one of each):

- `{root}-linux-x86_64-gtk2.tar.xz` and `{root}-linux-arm64-gtk2.tar.xz`: the program folder `{root}`.
- `{root}-linux-x86_64-gtk2-core.tar.xz` and `{root}-linux-arm64-gtk2-core.tar.xz`: the Core download.
- `{root}-linux-x86_64-gtk2.AppImage` and `{root}-linux-arm64-gtk2.AppImage`: the program folder as one file that runs where you save it.
- `{root}-linux-x86_64-binaries.tar.xz` and `{root}-linux-arm64-binaries.tar.xz`: the engine, externals and tools as built.
- `{root}-linux-x86_64-symbols.tar.xz` and `{root}-linux-arm64-symbols.tar.xz`: debug symbols (`.dbg` files) for the binaries.
''',
}


class NotesError(Exception):
    pass


def is_prerelease(version):
    # What release.yml marks as a pre-release: a version with a pre-release
    # part, as semantic versioning and the update check order it
    return '-' in version


# Where the Android runtime's parts come from, as the pinned runtimes
# asset's record says (tools/oxt/make_runtimes_asset.py writes it): with
# "java_layer", the Java layer was built from the asset's commit
# (--android-classes); with "android_engine", the asset also carries
# OXT-Beyond's own Android engine, which a stack asks for with its
# "android,engine" setting (--android-engine); without either, the whole
# runtime is OpenXTalk Lite 1.15's
ANDROID_CARRIED = ('stock LiveCode 9.6.3 builds and files as OpenXTalk Lite shipped them; '
                   'see THIRD-PARTY-NOTICES.md')
ANDROID_ENGINE = (' A stack can ask for OXT-Beyond\'s own Android engine instead, built from this repository '
                  'with a current NDK, with its "android,engine" standalone setting; '
                  'LiveCode 9.6.3\'s engines stay the default.')


def runtimes_record(assets_file=ASSETS):
    """The pinned runtimes asset's record (its oxt-runtimes- entry)."""
    with open(assets_file, encoding='utf-8') as f:
        found = [a for a in json.load(f).get('assets', []) if str(a.get('id', '')).startswith('oxt-runtimes-')]
    if len(found) != 1:
        raise NotesError('%s has %d oxt-runtimes- assets, not one' % (assets_file, len(found)))
    return found[0]


def android_sentence(assets_file=ASSETS):
    record = runtimes_record(assets_file)
    if record.get('java_layer'):
        text = ('The Android standalone runtime\'s Java layer is built from this repository too; its engines '
                'and its other files are taken unchanged from OpenXTalk Lite 1.15 (%s).' % ANDROID_CARRIED)
    else:
        text = ('The Android standalone runtime is not built here: it is taken unchanged from OpenXTalk '
                'Lite 1.15 (%s).' % ANDROID_CARRIED)
    if record.get('android_engine'):
        text += ANDROID_ENGINE
    return text


def components_list(version):
    """The Components section's list: the index and every pack, in the
    order tools/oxt/components.py writes them."""
    lines = ['- `%s`: the list that the Components window reads: each file\'s size and SHA-256, and what '
             'it holds.' % components.index_name(version)]
    for pack_id, title, _, folder in components.RUNTIME_PACKS:
        lines.append('- `%s`: the %s standalone runtime, the folder `Runtime/%s`.'
                     % (components.runtime_pack_name(version, pack_id), title, folder))
    for m, exts in components.members():
        lines.append('- `%s`: %s from the xTalk Suite, the extensions %s.'
                     % (components.extension_pack_name(version, components.member_id(m)), m['name'],
                        ', '.join('`%s`' % e['id'] for e in exts)))
    return '\n'.join(lines)


def fill(template, version, commit, assets_file=ASSETS):
    root, gtk = release_assets.package_root(version), release_assets.LINUX_GTK
    return template.format(
        version=version,
        root=root,
        # (the folders in the packages are named as the builds name them)
        build='-gtk3' if gtk == 3 else '',
        linux_gtk=LINUX_NEEDS[gtk],
        linux_second=LINUX_SECOND[gtk].format(root=root),
        pre=' This is a pre-release.' if is_prerelease(version) else '',
        windows_min=WINDOWS_MIN, mac_min=MAC_MIN, linux_min=LINUX_MIN,
        commit=' from commit %s' % commit if commit else '',
        android=android_sentence(assets_file) if '{android}' in template else '',
        components=components_list(version) if '{components}' in template else '')


def check_files(version, names):
    want = release_assets.release_files(version)
    got = [n for n in names if n]
    problems = []
    for name in want:
        if name not in got:
            problems.append('%s is not among the files' % name)
    for name in got:
        if name not in want:
            problems.append('%s is not a file of the release' % name)
    if len(set(got)) != len(got):
        problems.append('a file name is given twice')
    if problems:
        raise NotesError('the files are not the release\'s (tools/ci/release_assets.py): ' + '; '.join(problems))


def whats_new(version, folder=WHATS_NEW):
    """What the release changes, in words: the text of <version>.md in
    folder (docs/releases), or '' for a version without one, whose page has
    GitHub's list of the pull requests alone. A release that GitHub can
    make no list for (the first of a repository) or whose changes came in
    a few big pull requests needs it. The names of the release's files can
    be written with {root}, as in BODY; any other brace is itself."""
    path = os.path.join(folder, version + '.md')
    if not os.path.isfile(path):
        return ''
    with open(path, encoding='utf-8') as f:
        text = f.read().replace('{root}', release_assets.package_root(version)).strip('\n')
    if not text.startswith('## '):
        raise NotesError('%s does not start with a heading (##)' % path)
    return text + '\n'


def notes(version, names, commit=None, assets_file=ASSETS, whats_new_folder=WHATS_NEW):
    if not release_assets.VERSION_RE.match(version):
        raise NotesError('%r is not a version such as 0.1.0 or 0.1.0-beta.1' % version)
    check_files(version, names)
    body = fill(BODY, version, commit, assets_file)
    for name in release_assets.release_files(version):
        # Every file is described (the table and the text must agree)
        if '`%s`' % name not in body:
            raise NotesError('the notes do not describe %s' % name)
    changed = whats_new(version, whats_new_folder)
    return fill(INTRO, version, commit) + '\n' + (changed + '\n' if changed else '') + body


# A line of GitHub's generated list of changes:
# * <the pull request's title> by @<author> in <the pull request's address>
GENERATED_CHANGE = re.compile(r'^(\* .*) by @\S+ in (\S+/pull/[0-9]+)[ \t\r]*$', re.M)


def without_authors(changes):
    """GitHub's generated list of changes (Markdown) with no author on its
    lines: "* Title by @name in <address>" becomes "* Title (<address>)",
    and GitHub shows the address as #<number>. Nothing else changes."""
    return GENERATED_CHANGE.sub(r'\1 (\2)', changes)


def _trim(text):
    # oxtbTrim: spaces, tabs and line ends at both ends
    return text.strip(' \t\n')


def _counted_lines(text, limit=None):
    """The lines oxtbNotesExcerpt counts: each trimmed, without leading "#"
    marks, and a run of empty lines as one empty line (none at the start).
    Returns (lines, True when there were more than limit)."""
    out = []
    last_empty = True
    for line in text.replace('\r', '').split('\n'):
        line = _trim(_trim(line).lstrip('#'))
        if not line:
            if last_empty:
                continue
            last_empty = True
        else:
            last_empty = False
        if limit is not None and len(out) >= limit:
            return out, True
        out.append(line)
    return out, False


def updater_excerpt(text):
    """What oxtbNotesExcerpt (oxtbeyondupdater.livecodescript) shows of
    release notes: at most EXCERPT_LINES counted lines (_counted_lines) and
    EXCERPT_CHARS characters, and " ..." when anything was cut. Returns
    (excerpt, cut)."""
    lines, cut = _counted_lines(text, EXCERPT_LINES)
    excerpt = _trim('\n'.join(lines))
    if len(excerpt) > EXCERPT_CHARS:
        excerpt = excerpt[:EXCERPT_CHARS]
        cut = True
    if cut and excerpt:
        excerpt += ' ...'
    return excerpt, cut


def check_intro(version, text):
    """None when the update check shows INTRO whole and nothing else;
    otherwise what is wrong."""
    intro = _trim(fill(INTRO, version, None))
    intro_lines = len(_counted_lines(intro)[0])
    if len(intro) > EXCERPT_CHARS:
        return ('the opening lines have %d characters; the update check shows %d'
                % (len(intro), EXCERPT_CHARS))
    if intro_lines != EXCERPT_LINES:
        return ('the opening lines count as %d lines for the update check, which shows %d'
                % (intro_lines, EXCERPT_LINES))
    excerpt, _ = updater_excerpt(text)
    shown = excerpt[:-len(' ...')] if excerpt.endswith(' ...') else excerpt
    if shown != intro:
        return 'the update check would not show exactly the opening lines'
    return None


def read_names(args):
    if args.dir:
        return sorted(e for e in os.listdir(args.dir) if os.path.isfile(os.path.join(args.dir, e)))
    if args.files_from:
        with open(args.files_from, encoding='utf-8') as f:
            return [line.strip() for line in f if line.strip()]
    return list(args.files)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--version', required=True, help='product version (ide/.version)')
    ap.add_argument('--commit', help='the commit the release is made from')
    src = ap.add_mutually_exclusive_group(required=True)
    src.add_argument('--dir', help='the release folder (release_assets.py assemble)')
    src.add_argument('--files', nargs='+', metavar='NAME', help='the release file names')
    src.add_argument('--files-from', metavar='FILE', help='a file with one release file name per line')
    ap.add_argument('--changes', metavar='FILE',
                    help='GitHub\'s generated list of changes, to go after the notes without its authors\' names')
    ap.add_argument('--out', help='write the notes here (default: standard output)')
    ap.add_argument('--excerpt', action='store_true', help='print what the update check shows instead')
    ap.add_argument('--strict', action='store_true', help='fail when the update check would not show the opening lines whole')
    ap.add_argument('--summary', action='store_true', help='also write to the GitHub Actions job summary')
    args = ap.parse_args(argv)

    changes = ''
    try:
        text = notes(args.version, read_names(args), args.commit)
        if args.changes:
            with open(args.changes, encoding='utf-8') as f:
                changes = '\n' + without_authors(f.read())
    except (NotesError, OSError) as e:
        if os.environ.get('GITHUB_ACTIONS') == 'true':
            print('::error title=Release notes::%s' % e)
        else:
            sys.stderr.write('error: %s\n' % e)
        return 1

    problem = check_intro(args.version, text)
    if problem:
        message = 'Release notes: %s (see INTRO in tools/ci/release_notes.py)' % problem
        if os.environ.get('GITHUB_ACTIONS') == 'true':
            print('::%s title=Release notes::%s' % ('error' if args.strict else 'warning', message))
        else:
            sys.stderr.write('%s: %s\n' % ('error' if args.strict else 'warning', message))
        if args.strict:
            return 1

    excerpt, _ = updater_excerpt(text)
    output = excerpt + '\n' if args.excerpt else text + changes
    if args.out:
        with open(args.out, 'w', encoding='utf-8', newline='\n') as f:
            f.write(output)
    else:
        sys.stdout.write(output)

    if args.summary and os.environ.get('GITHUB_STEP_SUMMARY'):
        with open(os.environ['GITHUB_STEP_SUMMARY'], 'a', encoding='utf-8', newline='\n') as f:
            f.write('### Release notes\n\nWhat the update check in the IDE shows:\n\n```text\n%s\n```\n\n'
                    'The notes (GitHub\'s generated list of changes follows them in the release):\n\n'
                    '<details><summary>Show</summary>\n\n%s\n</details>\n\n' % (excerpt, text))
    return 0


if __name__ == '__main__':
    sys.exit(main())
