# OXT-Beyond (OpenXTalk Beyond)

<p align="center">
  <img src="Installer/oxt-beyond/branding/art/oxt-beyond-banner.png" alt="OXT-Beyond 0.2.10 &quot;Make It So&quot;">
</p>

<p align="center">
  <a href="https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/releases"><img alt="Latest release" src="https://img.shields.io/github/v/release/SethMorrowSoftware/OpenXTalk-Beyond?include_prereleases&amp;label=latest&amp;sort=semver"></a>
  <a href="LICENSE"><img alt="Licence: GPL v3" src="https://img.shields.io/badge/licence-GPLv3-blue"></a>
  <a href="https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/actions/workflows/build-windows.yml"><img alt="Build (Windows)" src="https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/actions/workflows/build-windows.yml/badge.svg"></a>
  <a href="https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/actions/workflows/build-macos.yml"><img alt="Build (macOS)" src="https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/actions/workflows/build-macos.yml/badge.svg"></a>
  <a href="https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/actions/workflows/build-linux.yml"><img alt="Build (Linux)" src="https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/actions/workflows/build-linux.yml/badge.svg"></a>
  <a href="https://openxtalk.org/forum/"><img alt="Community: OpenXTalk forums" src="https://img.shields.io/badge/community-OpenXTalk%20forums-orange"></a>
</p>

<p align="center">
  <a href="https://sethmorrowsoftware.github.io/OpenXTalk-Beyond/"><b>Website</b></a> ·
  <a href="https://sethmorrowsoftware.github.io/OpenXTalk-Beyond/#downloads"><b>Download</b></a> ·
  <a href="https://sethmorrowsoftware.github.io/OpenXTalk-Beyond/ide/">Web IDE</a> ·
  <a href="https://sethmorrowsoftware.github.io/OpenXTalk-Beyond/player/">Stack Player</a> ·
  <a href="https://sethmorrowsoftware.github.io/OpenXTalk-Beyond/dictionary/">Dictionary</a> ·
  <a href="https://sethmorrowsoftware.github.io/OpenXTalk-Beyond/extensions/">Extensions</a> ·
  <a href="https://openxtalk.org/forum/">Forum</a> ·
  <a href="CHANGELOG.md">Changelog</a>
</p>

OXT-Beyond is the leading free, open source xTalk development
environment, for Windows, macOS and Linux and in a web browser, in which
you build programs with an English-like scripting language in the
HyperCard/HyperTalk tradition ("xTalk"). It continues OpenXTalk and
LiveCode Community 9, opens HyperCard stacks, and builds apps for the
desktop, the web and Android. You
lay out stacks of cards with buttons, fields and other controls, and
write scripts that respond to what the user does:

```
on mouseUp
   put "Hello, world!" into field "Greeting"
end mouseUp
```

Compatibility comes first: stacks and scripts made with LiveCode
Community 9 and OpenXTalk Lite keep working as they did, and the whole
thing is built, packaged and tested in the open from this repository.

<p align="center">
  <img src=".github/images/home-light.png" alt="OXT-Beyond's Home window, light appearance" width="49%">
  <img src=".github/images/home-dark.png" alt="OXT-Beyond's Home window on macOS, dark appearance" width="49%">
</p>

## Contents

- [Highlights](#highlights)
- [Where OXT-Beyond comes from](#where-oxt-beyond-comes-from)
- [Status](#status) and [Release notes by version](#release-notes-by-version)
- [Download](#download) and [Quick start](#quick-start)
- [What is in it](#what-is-in-it): [the IDE](#the-ide),
  [xTalk Suite extensions](#xtalk-suite-extensions),
  [the engine](#the-engine)
- [Building from source](#building-from-source) and
  [repository layout](#repository-layout)
- [Known limitations and plans](#known-limitations-and-plans)
- [Getting help and reporting problems](#getting-help-and-reporting-problems)
- [Contributing](#contributing), [Credits](#credits),
  [Licence](#licence)

## Highlights

- **Desktop IDE for Windows, macOS and Linux**, including 64-bit ARM
  Linux such as a Raspberry Pi, with a light and a dark appearance
  throughout, a modern Tools palette and toolbar, and Home: one window
  for getting started, the lessons and the examples.
- **Learn to program in it.** The xTalk Academy is a course in
  programming for complete beginners, with a live playground in every
  lesson, and Learn holds 74 how-to lessons and remastered examples.
- **HyperCard stacks come in.** File > Import Stack > HyperCard Stack brings in
  cards, scripts, pictures, palettes, colour and sound, reads Mac disk
  images, and makes the imported scripts compile and run.
- **Stacks on the web.** HTML5 standalones work, the
  [Stack Player](https://sethmorrowsoftware.github.io/OpenXTalk-Beyond/player/)
  opens any stack in a browser, the Responsive Starter lays one stack
  out for a phone, a tablet and a desktop, and the whole IDE runs in a
  web page as the
  [web IDE](https://sethmorrowsoftware.github.io/OpenXTalk-Beyond/ide/).
  Both can run on your own web site: the release's web bundle drops onto
  any web host, and the web host keeps your stacks on your own server
  ([tools/web-host](tools/web-host/README.md)).
- **The xTalk Suite built in**: cryptography, HTTP(S), FTP(S), SFTP, SCP
  and SMTP (with tsNet's calls by name), BitTorrent, reliable UDP,
  WebRTC, Tor, Bitcoin and Ethereum primitives, Nostr, 2-D and 3-D
  physics, a 3-D renderer, sound, MIDI, game controllers, Excel
  workbooks, WebP pictures, and QR codes and barcodes, as ready-to-use
  xTalk handlers (see
  [xTalk Suite extensions](#xtalk-suite-extensions)).
- **AI help that stays yours.** The xTalk Assistant writes, runs and
  debugs xTalk with the model you choose, a local one included, and the
  xTalk MCP Bridge lets Claude build stacks in the IDE. Both are off
  until you turn them on.
- **OXT-Beyond Server** (experimental) runs `.lc` pages on a web
  server, as LiveCode Server did.
- **Current libraries**: OpenSSL 3.5, curl, ICU, libxml2, libzip and
  the image libraries are built from source for every platform.

<p align="center">
  <img src=".github/images/academy.png" alt="The xTalk Academy: lessons on the left, a lesson in the middle, a live playground on the right" width="49%">
  <img src=".github/images/learn.png" alt="Learn: 74 how-to lessons with code to copy" width="49%">
</p>

## Where OXT-Beyond comes from

OXT-Beyond continues **OpenXTalk Lite**. OpenXTalk Lite was (to my understanding) initiated by
**Terry Little** (TerryL) in September 2023 as a debranded LiveCode
Community 9.6.3, and went from version 0.91 (September 2023) to version 1.15
(June 2026), for macOS, Linux and Windows, with contributions from **Paul
McClernan** (OpenXTalkPaul) and other members of the [OpenXTalk
community](https://www.openxtalk.org). Version 1.15 is its last on the
LiveCode 9 engine, and OXT-Beyond carries it on. [HISTORY.md](HISTORY.md)
tells the story up to OXT-Beyond 0.0.1, version by version; the notes of
each release since are on the [Releases
page](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/releases), and
[CHANGELOG.md](CHANGELOG.md) lists every change made since OpenXTalk Lite's
last commit, release by release.

Like OpenXTalk Lite, OXT-Beyond is based on **LiveCode Community**, the
GPLv3 edition of LiveCode by LiveCode Ltd and its contributors. The
upstream LiveCode Community repositories have had no changes since July
2021 and are now archived (read-only). Every source file changed from
LiveCode Community says so in a notice of its own;
[NOTICE-OF-MODIFICATIONS.md](NOTICE-OF-MODIFICATIONS.md) covers the rest.

This repository, **OpenXTalk-Beyond**, holds all of it: the engine source (LiveCode Community 9.7 plus
OpenXTalk Lite's 9.7.1-OXT engine work), the OpenXTalk Lite 1.15 IDE with
its history, and the scripts that build, package and test OXT-Beyond
for Windows, macOS and Linux. It is maintained by
[SethMorrowSoftware](https://github.com/SethMorrowSoftware). GitHub
forwards the old name's addresses, so existing clones and links keep
working; `git remote set-url origin
https://github.com/SethMorrowSoftware/OpenXTalk-Beyond.git` points a
clone at the new one.

## Status

**OXT-Beyond 0.2.10 "Make It So"** is the current stable release. It
closes a hole in the check of secure connections, so please update
whichever version you have, and it brings two weeks of changes, many of
them asked for by the testers on the
[OpenXTalk forums](https://openxtalk.org/forum/): faults fixed, scripts
that run faster, small Core downloads whose missing parts the IDE
installs, and four more xTalk Suite extensions. It is on the
[Releases page](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/releases),
and the [downloads](https://sethmorrowsoftware.github.io/OpenXTalk-Beyond/#downloads)
on the website offer it, and the newest pre-release when there is one,
each under its own heading. This is a young project; please read the
notes below before you download it.

### Release notes by version

Each version's notes are under [The IDE](#the-ide), and the IDE's
Release Notes window shows them too; [CHANGELOG.md](CHANGELOG.md) lists
every change, release by release.

| Version | What it brings |
| --- | --- |
| [0.2.10](#0210-a-secure-connection-fix-faster-scripts-and-core-downloads) | 0.2.9 with some ninety changes, the first of them a reason to update: secure connections refuse a certificate made for another host. A line to change in OXT-Beyond Server's set-up for Apache; damaged pictures and stacks that crashed or hung the engine; faster scripts; constants that are worked out, text of several lines, and emoji that are one character; Core downloads, with Tools > Components for the rest; mailxt, duckdbxt, mssqlxt and ocrxt built in; and the forum's reports fixed in the IDE, on the Raspberry Pi, in the browser and on Android |
| [0.2.9](#029-the-forums-fixes-for-028) | 0.2.8 with the forum's reports fixed: a stray `%` that crashed OXT-Beyond Server, Strict Compilation Mode that would not stay set, a Linux window that kept a core busy, the Effects popup, Mac check box labels, tsNet calls in a standalone, header lines servers refused, the web IDE on a Chromebook, and the Dictionary's versions; and three opt-in properties: `the textLineEndings`, `the modifierRawKeys` (Mac) and `the sessionStrictMode` (server) |
| [0.2.8](#028-the-stable-release) | The stable release of everything since 0.2.7: stacks made for phones, with OXT-Beyond's own Android engine; the web IDE and web standalones with WebSockets and a self-hosted bundle; more of the xTalk Suite built in; autocomplete, markdownText and the SVG Drawing widget from HyperXTalk; the Background Jobs, Workers and Database libraries; the engine audited for production. Since 0.2.8-rc.2: a crash after the engine has quit on Linux is reported every time, a card's read-only Inspector fields take no typing, the Dictionary opens where it was last, `scriptTextSize` as a command, the text size of a new stack, several controls sized together, and a colour for Home and Learn other than purple |
| [0.2.8-rc.2](#028-rc2-the-release-candidate-of-028-with-rc1s-linux-fault-fixed) | 0.2.8-rc.1 with one fault fixed: on Linux, a request to end (SIGTERM) that reached the engine while it was already quitting crashed it, and the crash made it kill processes that were not its own. 0.2.8-rc.1 was withdrawn for it |
| [0.2.8-rc.1](#028-rc1-the-first-release-candidate-of-028) | Withdrawn the day it came out (see 0.2.8-rc.2, which has all of it). The first release candidate of 0.2.8: no new features since 0.2.8-dp.4, and the fixes of an audit of the engine for production: damaged stacks, pictures and HyperCard stacks no longer crash it, accented text and emoji in chunks come out right, memory is freed the way it was made, and new nightly checks (sanitizers, fuzzing) watch for more; the IDE's scripts compile with strict compilation where nothing changes; a Mac click brings the whole app forward with the backdrop; "as JPG" after export |
| [0.2.8-dp.4](#028-dp4-the-fourth-developer-preview-of-028) | The fourth developer preview of 0.2.8: the Background Jobs, Workers and Database libraries; fonts by face and formattedBaseline; faster scripts from HyperXTalk; render3dxt 0.3.0 on the graphics card, with 32 lights and bloom; the Academy's Make a game course; a Linux AppImage and a smaller Windows install; builds on Python 3; and fixes for printing a field to PDF, vanishing lines, the Mac menu bar under the Dock, colour profiles, secure sockets and saving in the browser |
| [0.2.8-dp.3](#028-dp3-the-third-developer-preview-of-028) | The third developer preview of 0.2.8, with HyperXTalk's best in it: autocomplete with parameter hints in the Script Editor, the markdownText of fields, `move file ... to trash` and `show ... in finder`, language words as array keys, effects drawn on widgets and externals in folders of their own; the SVG Drawing widget; midixt built in, on the desktop and in the browser; the opt-in closeEndedProcesses; smaller downloads; and fixes for yellow-green graphics, the Mac File menu's stray Exit, Copy and Paste on the first press, a crash on Ubuntu 26.04, a UDP listener that spun a core, shell() spinning on Linux, and TorrentXT on Android 11 and later |
| [0.2.8-dp.2.1](#028-dp21-seven-xtalk-suite-extensions-livecode-11s-arrays-and-beyond-beats) | A developer preview between 0.2.8-dp.2 and 0.2.8-dp.3: box3dxt, render3dxt, audioxt, xlsxt, gamepadxt, webpxt and barcodext built in, on the desktop and in the browser, with the Render3D Tour; LiveCode 11's kinds of array and the `as` operator; SQLite's math functions and REGEXP; Beyond Beats in the Stack Player; Android documents; private session files, safe session IDs and opt-in Secure and SameSite session cookies on the server; and fixes for a crash on Linux when the first browser opens on GNOME and other desktops, double-size WebKitGTK pages, the Message Box drawn twice, older stacks' white words in the dark appearance and stacks under Android 15's navigation bar |
| [0.2.8-dp.2](#028-dp2-the-second-developer-preview-of-028) | The second developer preview of 0.2.8, again with stacks made for phones as its highlight: Ember Bricks, a brick breaker with an online duel that opens on a lobby; a Target menu for the API an Android app targets, and Android libraries with their own resources; the browser widget and revBrowser on Chromium 156; curlxt and tsNet's calls built in; MP4 on Windows with no codec to install; animated GIFs as browsers show them; the community's stacks in the File menu; about fifty more HyperCard externals that do their work; and the fixes for what 0.2.8-dp.1's testers reported: the Quick Start Guide's first lesson and its lessons in the dark, a build that stops and leaves the stack as it was, the keyboard left in the Linux backdrop, full screen that stays on an iPad, and four engine crashes |
| [0.2.8-dp.1](#028-dp1-the-first-developer-preview-of-028) | The first developer preview of 0.2.8, with stacks made for phones as its highlight: new Android apps are built with OXT-Beyond's own Android engine, launcher icons can be adaptive and themed, an app with an .aar builds again, and Nova Rescue is flown by tilt; WebSockets, desktop-width fonts and a self-hosted bundle on the web; MySQL 8.4 and PostgreSQL's SCRAM logins; video on Linux without mplayer; Windows follows a switch between light and dark at once; and the dark appearance's last unreadable menus and dialogs |
| [0.2.7](#027-make-it-so) | The stable release that the Bug Hunt's nineteen rounds made, with the last of the forum's finds squashed: the SVG icon picker, the Message Box's colours, the Extension Manager's icons and the Project Browser's Refresh arrows in the dark; ticks in a submenu, so File > Import Stack's HyperCard options show; the "menu" button style in the Inspector; Android apps that can be drawn edge to edge, a box to build them with OXT-Beyond's own Android engine, and no hang on a density change; the "Make It So" splash, installer and banner |
| [0.2.7-rc.6.19](#027-rc619-the-bug-hunt-round-nineteen) | Puzzle Almanac, a daily puzzle book for phones, in the Stack Player and on the website; Android apps can be built with OXT-Beyond's own Android engine, and no longer crash after a density change; macOS 11 on Intel Macs too, where Catalina hung at launch; fonts a stack loads drawn as themselves on Linux and Windows, so the Script Editor shows code in Source Code Pro; one Undo for a drag and drop in the Script Editor; readable names on a selected Project Browser row; widgets in the Tools palette as soon as they are installed; tooltips that can be read in a dark browser |
| [0.2.7-rc.6.18](#027-rc618-the-bug-hunt-round-eighteen) | Two games made for phones in the Stack Player, Nova Rescue and Wobble Forts; Android apps ready for Google Play: target API 36, App Bundles, notifications on Android 13 and newer, pictures saved on Android 10 and newer, the back gesture on Android 16, no more closing on a font size or language change, and the Android runtime's Java layer built from OXT-Beyond's source; a stack's sounds exported as WAV, AIFF or AU files; default buttons that went blank on a Mac; the App Browser back in the Tools menu with sharp icons; a splash image while a web standalone loads; SQLite 3.51.3, and libsodium 1.0.22 and OpenSSL 3.5.9 in the xTalk Suite |
| [0.2.7-rc.6.17](#027-rc617-the-bug-hunt-round-seventeen) | The round to squash what was left before 0.2.7 is stable: buttons on a coloured card in the web IDE, a dark menu item on Linux, a main window that wouldn't minimize on Windows 11, an App Browser that listed itself (and the Card Navigator), windows that flashed at start, Inclusions in a new order every run, the Responsive Starter's second save, the Phone Starter's pinch and its fit on an iPhone's Home Screen; and Lessons, a course in xTalk, on the website |
| [0.2.7-rc.6.16](#027-rc616-the-bug-hunt-round-sixteen) | The Responsive Starter lays one stack out for a phone, a tablet and a desktop; phone stacks use touch, sensors, the camera and the share sheet; a stack plays with nothing around it; Android packages install again; the website gets an Extensions page; the Script Editor's black words on grey, a blank Dictionary on Windows and unreadable menu words are fixed |
| [0.2.7-rc.6.15](#027-rc615-the-bug-hunt-round-fifteen) | The Mobile Web library and the Phone Starter bring stacks to phones; animations that wait 0 ms show in the browser; a Clear button for the Inspector's colours; named tools; the web IDE and the website rest; `write to process` sends text as written |
| [0.2.7-rc.6.14](#027-rc614-the-bug-hunt-round-fourteen) | The Inspector's colours stay up to date in the web IDE; Windows' full colour dialog; visible Linux menu ticks on dark menus; a calmer website front page; a new splash; Learn stacks for the Box2Dxt Kit and the rest of the xTalk Suite |
| [0.2.7-rc.6.13](#027-rc613-the-bug-hunt-round-thirteen) | A Menu Builder whose controls no longer overlap; no crash on the Mac when typed text is committed; the logo in Home's sidebar; two preset sizes for new stacks; SVG-to-graphics from the Object menu; Learn Box2D, thirteen live physics lessons |
| [0.2.7-rc.6.12](#027-rc612-the-bug-hunt-round-twelve) | The engine is called BeyondEngine; the welcome, the Academy and Learn become one Home window; more HyperCard stacks open; SVGs import with their colours and clip paths and turn into graphics; Copy Graphics as SVG Paths pastes into Illustrator as curves |
| [0.2.7-rc.6.11](#027-rc611-the-bug-hunt-round-eleven) | The Mac's colours and the IDE's widgets follow light and dark; no crash in the Script Editor's Breakpoints pane; safer saves; `revRollBackDatabase` rolls back instead of committing (PostgreSQL, SQLite, ODBC) and MySQL connects over TLS 1.2 and 1.3 |
| [0.2.7-rc.6.10](#027-rc610-the-bug-hunt-round-ten) | Every switch between light and dark is followed on the Mac; the web IDE follows the browser's dark mode; fixes for a Linux hilite, the Dictionary's links and the Inspector's colours |
| [0.2.7-rc.6.9](#027-rc69-the-bug-hunt-round-nine) | The Dictionary shows the docs of externals you add; web standalones follow the browser's dark mode and stay small when they use none of the xTalk Suite |
| [0.2.7-rc.6.8](#027-rc68-the-bug-hunt-round-eight) | A dark Script Editor; easier-to-read Project Browser counts and Tools palette icons; the xTalk Suite's libraries in web standalones and the Stack Player; fewer imported HyperCard stacks hang |
| [0.2.7-rc.6.7](#027-rc67-the-bug-hunt-round-seven) | Right-to-left and mixed text laid out in ICU's order; no crash on the next background of a card with none; the web IDE stays in the browser between visits; many more imported HyperCard scripts run |
| [0.2.7-rc.6.6](#027-rc66-the-bug-hunt-round-six) | Crash and redraw fixes (PDF printing with links, Close and Remove From Memory, scrolled fields); Inspector, Dictionary, Message Box and file dialog fixes; the dark appearance in Release Notes, the Extension Manager and the examples; imported HyperCard stacks get HyperCard's text properties and their own Inspector; literal arrays, as in LiveCode 10 |
| [0.2.7-rc.6.5](#027-rc65-the-bug-hunt-round-five) | A Mac IDE that seemed to freeze, two crashes, the IDE's messages that said LiveCode; a modern toolbar; the dark appearance in Home, Learn, the Academy, About, xTalk Chat, the xTalk Assistant and the Dictionary |
| [0.2.7-rc.6.4](#027-rc64-the-bug-hunt-round-four) | The Tools palette's icons, the Inspector and the Message Box in the dark, the Menu Builder, Linux menus and players, Mac controls, the Geometry Manager on the web; mergJSON and some of HyperXTalk's syntax come back |
| [0.2.7-rc.6.3](#027-rc63-the-bug-hunt-round-three) | Imported HyperCard stacks get their MACE sounds and HyperCard's message order; two web tabs keep each other's files; the dark appearance's rows and switching; many more services for the xTalk Assistant |
| [0.2.7-rc.6.2](#027-rc62-the-bug-hunt-round-two) | The Mac IDE's start-up stall, Linux's browser widget, the modern Tools palette and many more imported HyperCard scripts; the xTalk Suite and a zip download in the web IDE; a local model for the xTalk Assistant |
| [0.2.7-rc.6.1](#027-rc61-the-bug-hunts-fixes) | Linux at HiDPI and its audio clips, Safari reloading the web IDE, the Mac menu bar and external editor, the Tools palette's labels; the macOS user folder moves to `~/Documents/OXT-Beyond` |
| [0.2.7-rc.6](#027-rc6-bug-hunt-the-xtalk-academy-and-the-ide-in-learns-look) | "Bug Hunt", frozen for play testing: the xTalk Academy, Home and Release Notes on the desktop, a modern Tools palette, File > Import Stack works again, imported HyperCard stacks open on the web |
| [0.2.7-rc.5](#027-rc5-hypercard-scripts-that-compile-xtalk-chat-and-the-xtalk-suites-apps) | Imported HyperCard scripts compile; xTalk Chat; three xTalk Suite apps in Learn; a new About window; the Web card on macOS 26 |
| [0.2.7-rc.4](#027-rc4-claude-in-the-web-ide-the-extension-manager-and-polish) | Claude in the web IDE through the xTalk MCP Bridge; OXT DPE's Extension Manager; `specialFolderPath("resources")` in the Stack Player |
| [0.2.7-rc.3](#027-rc3-stacks-and-the-ide-on-the-web-learn-and-more-of-hypercard) | The Stack Player, the IDE in a web page, Learn, and HyperCard import with pictures, palettes, colour, sound and Mac disk images |
| [0.2.7-rc.2](#027-rc2-importing-hypercard-stacks) | A File menu item for importing HyperCard stacks; de-branded macOS app settings |
| [0.2.7-rc.1](#027-rc1-a-new-web-font-and-firefox-and-safari) | A new web font with a bold face; web tests in Firefox and WebKit; the Linux clipboard fix; xTalk Suite extensions that load on older Linux and macOS |
| [0.2.6-rc.6](#026-rc6-the-web-panes-page-settings) | The Web pane's page settings |
| [0.2.6-rc.5](#026-rc5-web-standalones) | HTML5 standalones work |
| [0.2.6-rc.4](#026-rc4-hypercard-import-a-quick-start-on-windows-and-plugins) | HyperCard import, a quick start on Windows, and the xTalk Assistant and the bridge for other xTalks' IDEs |
| [0.2.6-rc.3](#026-rc3-setting-up-the-claude-desktop-app) | Setting up the Claude desktop app |
| [0.2.6-rc.2](#026-rc2-the-bridge-asks-before-every-run) | The bridge asks before every run |
| [0.2.6-rc.1](#026-rc1-the-xtalk-mcp-bridge) | The xTalk MCP Bridge |

Earlier versions, from 0.0.1 to 0.2.5, are described under
[The IDE](#the-ide) too, and [HISTORY.md](HISTORY.md) tells the story up
to 0.0.1.

### Before you download

- **Windows, macOS and Linux.** From 0.1.0 on, every release has
  packages for 64-bit Windows, for macOS (one universal app for Apple
  Silicon and Intel Macs, see [macOS](#macos)) and for 64-bit x86 Linux
  (see [Linux](#linux-x86-64)), made and tested together from one tag
  (0.0.1 and 0.0.2 were for Windows only). From 0.2.4-rc.2 on there is
  a package for 64-bit ARM Linux too (a Raspberry Pi 3, 4 or 5 on a
  64-bit system; see [Linux (64-bit ARM)](#linux-64-bit-arm)), without
  revBrowser; its browser widget uses WebKitGTK from 0.2.8-dp.2 on, and
  up to 0.2.8-dp.1 (0.2.7 included) it has no browser widget. 32-bit
  Windows and Linux are built in CI but not packaged, for their
  standalone runtimes.
- **The default Android engines are still prebuilt ones.** Each package's
  engine, externals and tools are built from this repository (Windows
  x86-64, macOS for Apple Silicon and Intel, Linux x86-64 and arm64),
  and so are the standalone runtimes that every package carries for Windows
  (x86-64 and x86) and Linux (x86-64 and x86): CI builds the 32-bit
  engines for them, and a release asset (`oxt-runtimes-0.2.10.zip`)
  brings each platform's runtimes into the other packages. The web
  engine of HTML5 standalones, which every package carries, is built
  from this repository too (see [The engine](#the-engine)), and so is
  the Android runtime's Java layer (`Runtime/Android/Classes`) from
  0.2.7-rc.6.18 on. The builder's default Android engines, though, are
  still OpenXTalk Lite 1.15's (stock LiveCode 9.6.3 builds as it
  shipped them), carried over unchanged in that asset. From
  0.2.7-rc.6.19 on it carries OXT-Beyond's own Android engine beside
  them, built here with a current NDK (`Runtime/Android/Beyond`), and a
  stack is built with it only when its "android,engine" setting is
  "beyond". From 0.2.8-dp.1 the Standalone Settings store that for a
  stack set up for Android for the first time, with the first
  architecture it ticks; a stack set up before keeps the engine it had
  (see [BUILDING.md](BUILDING.md#15-building-the-android-engine)). Only
  the macOS package has the macOS runtimes, OXT-Beyond does not support
  iOS and has no iOS build or runtimes (so the Standalone
  Settings have no iOS card, and a stack set to build for iOS in
  LiveCode builds for its other platforms), and
  32-bit Linux standalones have no browser (CEF's 32-bit
  Linux builds ended with CEF 101). A Linux standalone uses the system's
  libraries, as LiveCode's do (OpenXTalk Lite 1.15's Linux runtimes came
  with copies of some). The automatic tests build a standalone from every
  runtime a package carries, Android aside, and run those the test
  machine can run; Android packages are built by the IDE's Android
  builder with a real Android SDK, checked, and run on Android emulators
  by a workflow of their own (see [BUILDING.md](BUILDING.md#android-standalone-check)),
  and the xTalk Script tests run on an Android emulator with both
  Android engines (see [BUILDING.md](BUILDING.md#android-script-tests)).
- **Some old third-party libraries.** OpenSSL (3.5.9, a long-term
  support release), curl (8.22.0) and ICU (78.3) are current, built from
  source for every platform, and so are the image and pattern libraries
  the engine compiles in (zlib 1.3.2, libpng 1.6.59, giflib 6.1.3,
  libjpeg 9f and PCRE2 10.49), and revXML's
  libxml2 2.15.4 and libxslt 1.1.45, revZip's libzip 1.12.1, and cairo
  1.18.6, which writes PDFs. On
  Windows and Linux x86-64 the browser widget and revBrowser use CEF 156
  (Chromium 156, from 2026); macOS has no CEF (its browser widget and
  revBrowser use the system's WebKit), and on 64-bit ARM Linux the
  browser widget uses WebKitGTK and there is no revBrowser. Skia, which
  draws everything that the engine shows, is of 2017, and upgrading it is
  planned; and LiveCode 9.6.3's Android engines have libraries of 2009 to
  2020 with known vulnerabilities. See [SECURITY.md](SECURITY.md).
- **Not code-signed or notarized.** On Windows, SmartScreen may warn
  about the installer and the program. The macOS app is signed ad hoc,
  not with an Apple Developer ID, and not notarized, so macOS blocks it
  until you allow it once (see [macOS](#macos)). Check downloads against
  `SHA256SUMS`.
- **The installer is new.** The Inno Setup installer first ships with
  0.0.1. CI installs and uninstalls it on every build, but it has had
  little use on real computers yet.
- **Branding is not finished.** The text parts of the IDE (window title,
  About text, menus and dialogs built by scripts) say OXT-Beyond, but
  some windows, dialogs and guides stored in binary stacks still say
  "OpenXTalk Lite"; they will be changed in a later release. The files in
  the build output folder are still named after LiveCode
  (`LiveCode-Community.exe`); packages and the installer rename the
  development engine to `OXT-Beyond.exe`.
- **Some OpenXTalk Lite files are not included.** OpenXTalk Lite shipped
  the mergExt externals (`Ext/`: blur, mergJSON, mergMarkdown,
  mergMicrophone), Apple's Human Interface Guidelines PDF and
  `animationEngine6.zip`. OXT-Beyond does not redistribute them; see
  [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md#files-openxtalk-lite-shipped-that-oxt-beyond-does-not).
  It builds mergJSON from its source instead, so `JSONToArray` and
  `ArrayToJSON` work as in LiveCode (see [mergjson/README.md](mergjson/README.md)).
- **Mostly separate settings.** OXT-Beyond keeps its preferences, caches
  and logs in its own folders (`%APPDATA%\OXT-Beyond`,
  `%LOCALAPPDATA%\OXT-Beyond`) and does not copy LiveCode's or OpenXTalk
  Lite's settings: the first start uses default preferences. A few
  things are still shared with OpenXTalk Lite or LiveCode: dictionary
  favourites and notes, custom script editor colours, recent-stack
  thumbnails and the engine's licence file (see
  [Where OXT-Beyond keeps your files](#where-oxt-beyond-keeps-your-files)).
- **Tested automatically, but only in part.** Every Windows CI build
  checks that the programs and libraries exist and are genuine x86-64 PE
  images with the expected versions, runs a headless smoke test of the
  engine in the portable zip and in an installed copy (the script engine,
  Unicode, OpenSSL, SQLite 3.54.1 through revDB, revXML and revZip), compiles
  every script of the IDE and compares the errors with a list of known
  ones, builds a standalone from each runtime in the portable zip and
  runs the Windows ones, and installs and uninstalls the installer (see
  [BUILDING.md](BUILDING.md#7-run-check-and-package-the-result)). The
  macOS and Linux packages get the same smoke test (with every bundled
  xTalk Suite extension), IDE compile check and standalone check on
  their own systems, from the disk image on an Apple Silicon and an
  Intel Mac and from the extracted tarball on Ubuntu 24.04, plus a
  signature check (macOS), and library checks and the install scripts
  (Linux). The 32-bit Windows and Linux builds, made for their
  standalone runtimes, get the smoke test, the engine tests and the
  standalone check too. Every build on all three platforms also runs the
  engine tests in `tests/` (LiveCode Community's, and many more added
  here: xTalk Script, xTalk Builder, the xTalk Builder compiler and
  the script parser)
  and compares the failures with a list of known ones (see
  [BUILDING.md](BUILDING.md#engine-tests)). CI also checks that the
  patches of the IDE's binary stacks are applied (see
  [Continuous integration](BUILDING.md#9-continuous-integration)). Every
  build also opens the IDE's own windows one by one, with the system
  light and dark, and
  takes screenshots of them; a step that fails, or a script error, fails
  the build (see [IDE screenshots](BUILDING.md#ide-screenshots)). The
  newest of each platform from `main` are on the
  [`ide-screenshots`](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/tree/ide-screenshots)
  branch. Testers on the [OpenXTalk forums](https://openxtalk.org/forum/)
  use the Windows, macOS and Linux x86-64 packages on their own
  computers and report what they find; each release's notes name the
  fixes.
- **Mac and Linux parts of the IDE.** The IDE also contains
  parts for macOS and Linux only. The IDE compile check and the IDE
  tour (the IDE's windows, light and dark, on every platform) exercise
  them, though not every part of them.
- **Build toolchain.** Building on Windows needs Visual Studio 2022 and
  Cygwin (until December 2026 it needed the C++ compiler of Visual Studio
  2017 as well); the Linux build runs in an Ubuntu 20.04 container and
  the macOS build uses Xcode 16.4. gyp and `config.py` run on Python 3
  since December 2026 (they needed Python 2.7 before). See
  [BUILDING.md](BUILDING.md).

## Download

Releases are published on the
[Releases page](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/releases).
From 0.1.0 on, each release has these files for all three platforms
(0.0.1 and 0.0.2 have the Windows files only); `<version>` is the
version, for example `0.1.0`:

| Platform | File | What it is |
| --- | --- | --- |
| Windows 10 or later, 64-bit (x64) | `OXT-Beyond-<version>-win-x86_64-setup.exe` | The installer. Use this unless you have a reason not to. |
| | `OXT-Beyond-<version>-win-x86_64-portable.zip` | The same program folder without an installer. |
| | `OXT-Beyond-<version>-win-x86_64-core-setup.exe`, `OXT-Beyond-<version>-win-x86_64-core-portable.zip` | The Core download: the same program without the standalone runtimes for other platforms and without the xTalk Suite's extensions, which Tools > Components... adds when they are wanted (see [Core downloads and components](#core-downloads-and-components)). It installs where the full one does. From 0.2.8-experimental.2. |
| | `OXT-Beyond-<version>-win-x86_64-binaries.zip` | Only the built engine, externals and tools (`win-x86_64-bin`, without debug symbols) and the licence files, for use with a source checkout. |
| | `OXT-Beyond-<version>-win-x86_64-symbols.zip` | Debug symbols (`.pdb`), for developers. |
| | `OXT-Beyond-<version>-win-x86_64-server.zip` | OXT-Beyond Server: the server engine with its externals and database drivers, to run `.lc` pages on a web server (see [OXT-Beyond Server](#oxt-beyond-server)). From 0.2.7-rc.6.15; experimental. |
| macOS 11 or later on Apple Silicon and Intel | `OXT-Beyond-<version>-mac-universal.dmg` | A disk image with `OXT-Beyond Experimental.app`, one app for Apple Silicon and Intel Macs, to drag to Applications (see [macOS](#macos)). |
| | `OXT-Beyond-<version>-mac-universal.zip` | The same app, for scripted installs. |
| | `OXT-Beyond-<version>-mac-universal-core.dmg`, `OXT-Beyond-<version>-mac-universal-core.zip` | The Core download of the app (see [Core downloads and components](#core-downloads-and-components)). From 0.2.8-experimental.2. |
| | `OXT-Beyond-<version>-mac-universal-binaries.tar.xz` | Only the built engine, externals and tools (`Release/`, both architectures joined), without debug symbols and the build's own tools, and the licence files. |
| | `OXT-Beyond-<version>-mac-universal-symbols.zip` | Debug symbols (`.dSYM`), for developers. |
| | `OXT-Beyond-<version>-mac-universal-server.zip` | OXT-Beyond Server: the server engine with its externals and database drivers, to run `.lc` pages on a web server (see [OXT-Beyond Server](#oxt-beyond-server)). From 0.2.7-rc.6.15; experimental. |
| Linux x86-64 with glibc 2.31 or later | `OXT-Beyond-<version>-linux-x86_64.tar.xz` | The program folder, with a launcher and `install.sh` for a per-user install (see [Linux](#linux-x86-64)). |
| | `OXT-Beyond-<version>-linux-x86_64-core.tar.xz` | The Core download of the program folder (see [Core downloads and components](#core-downloads-and-components)). From 0.2.8-experimental.2. |
| | `OXT-Beyond-<version>-linux-x86_64-binaries.tar.xz` | Only the built engine, externals and tools (`linux-x86_64-bin`), without debug symbols and the build's own tools, and the licence files. |
| | `OXT-Beyond-<version>-linux-x86_64-symbols.tar.xz` | Debug symbols (`.dbg`), for developers. |
| | `OXT-Beyond-<version>-linux-x86_64-server.zip` | OXT-Beyond Server: the server engine with its externals and database drivers, to run `.lc` pages on a web server (see [OXT-Beyond Server](#oxt-beyond-server)). From 0.2.7-rc.6.15; experimental. |
| | `OXT-Beyond-<version>-linux-x86_64.AppImage` | The same program folder as one file that runs where you save it, nothing to extract or install (see [AppImage](#appimage)). After 0.2.8-dp.3; experimental. |
| 64-bit ARM Linux with glibc 2.31 or later (from 0.2.4-rc.2) | `OXT-Beyond-<version>-linux-arm64.tar.xz` | The same program folder for 64-bit ARM, such as a Raspberry Pi 3, 4 or 5 on a 64-bit system, whose browser widget uses WebKitGTK and which has no revBrowser (see [Linux (64-bit ARM)](#linux-64-bit-arm)). |
| | `OXT-Beyond-<version>-linux-arm64-core.tar.xz` | The Core download of the program folder for 64-bit ARM. From 0.2.8-experimental.2. |
| | `OXT-Beyond-<version>-linux-arm64-binaries.tar.xz` | Only the built engine, externals and tools (`linux-arm64-bin`), as for x86-64. |
| | `OXT-Beyond-<version>-linux-arm64-symbols.tar.xz` | Debug symbols (`.dbg`), for developers. |
| | `OXT-Beyond-<version>-linux-arm64-server.zip` | OXT-Beyond Server: the server engine with its externals and database drivers, to run `.lc` pages on a web server (see [OXT-Beyond Server](#oxt-beyond-server)). From 0.2.7-rc.6.15; experimental. |
| | `OXT-Beyond-<version>-linux-arm64.AppImage` | The same, as one file that runs where you save it (see [AppImage](#appimage)). After 0.2.8-dp.3; experimental. |
| Linux with GTK 3, x86-64 and 64-bit ARM | `OXT-Beyond-<version>-linux-x86_64-gtk3.tar.xz`, `OXT-Beyond-<version>-linux-arm64-gtk3.tar.xz` | The same program folder with an engine that uses GTK 3 in place of GTK 2, for systems that no longer have GTK 2. Take the download without `gtk3` in its name first (see [GTK 2 or GTK 3](#gtk-2-or-gtk-3)). After 0.2.9-experimental.1; experimental. |
| | The same names with `-gtk3-core.tar.xz` and `-gtk3.AppImage` at the end | Its Core download, and the same as one file, as above. |
| | The same names with `-gtk3-binaries.tar.xz` and `-gtk3-symbols.tar.xz` at the end | Its built engine, externals and tools, and its debug symbols, for developers. |
| Web, on your own web server or computer | `OXT-Beyond-<version>-web-ide.zip` | The web IDE as a folder: run it on your own computer with its small server (double-click `Start Web IDE.bat` on Windows, or run `python3 serve.py` on macOS and Linux; it needs Python 3), or put its files on any web server (see [tools/web-ide](tools/web-ide/README.md)). From 0.2.7-rc.6.2; experimental. |
| | `OXT-Beyond-<version>-web-player.zip` | The Stack Player: a web page that opens any stack, as a folder to put on a web server (a browser does not run it from a file on disk; see [tools/web-player](tools/web-player/README.md)). From 0.2.7-rc.3; experimental. |
| | `OXT-Beyond-<version>-web-bundle.zip` | The web IDE and the Stack Player ready for your own web site, with compressed copies and the settings Apache, nginx, Caddy and GitHub Pages need. Put the two on two host names, as its `README.txt` says (see [tools/web-host](tools/web-host/README.md)). From 0.2.8-dp.1; experimental. |
| Other xTalks' IDEs (LiveCode Community 9, HyperXTalk, OpenXTalk) | `OXT-Beyond-<version>-xtalk-assistant-plugin.lce`, `OXT-Beyond-<version>-mcp-bridge-plugin.lce` | The xTalk Assistant and the xTalk MCP Bridge as extension packages, to install with that IDE's Extension Manager (see [tools/plugins](tools/plugins/README.md)). OXT-Beyond has both built in. Experimental. |
| All | `OXT-Beyond-<version>-xtalk-sources.zip` | Every file of the bundled xTalk Suite extensions as the release took it from their repositories, so that it can be rebuilt without them. |
| All | `OXT-Beyond-<version>-components.txt`, `OXT-Beyond-<version>-runtime-<id>.zip`, `OXT-Beyond-<version>-extension-<member>.zip` | The components a Core download leaves out, one zip a standalone runtime and one an xTalk Suite member, and their list with each one's size and SHA-256 (and, from 0.2.8-experimental.3, what each one is and an extension's repository and documentation), which Tools > Components... reads. From 0.2.8-experimental.2. |
| All | `SHA256SUMS` | SHA-256 checksums of all the files above. |

The bundled xTalk Suite extensions need nothing newer than the IDE
(from 0.2.7-rc.1; up to 0.2.6 they needed macOS 15, and on Linux glibc
2.33 for SodiumXT or glibc 2.38 and OpenSSL 3 for DataChannelXT); see
[macOS](#macos) and
[Linux](#linux-x86-64). The release notes list each platform's
requirements too.

Releases whose tags do not start with `v` are not OXT-Beyond releases.
`prebuilts-v1` holds the prebuilt third-party libraries for 64-bit
Windows that the Windows builds before 0.2.1-rc.3 downloaded.
Each `runtimes-<label>` release, from `runtimes-1.15` (OpenXTalk Lite
1.15's) to the newest, holds the standalone runtimes for the other
platforms that the packager downloads (the one
`tools/oxt/external-assets.json` pins). Each `web-<label>` pre-release,
such as `web-2026.11.28`, holds `main`'s Stack Player and Linux x86-64
engine between two releases, for the community stacks gallery (see
[A web pre-release for the community gallery](BUILDING.md#a-web-pre-release-for-the-community-gallery)):
its files are named after the version `main` had at that commit, but
they are not that release's files.

**Latest development build.** Every successful run of a build workflow
uploads the same files as an artifact: open the workflow, pick a
successful run and download the artifact under *Artifacts*.

| Platform | Workflow | Artifact |
| --- | --- | --- |
| Windows | [Build (Windows)](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/actions/workflows/build-windows.yml) | `OXT-Beyond-win-x86_64`, and the installer alone as `OXT-Beyond-<ver>-win-x86_64-setup.exe` (kept for 14 days) |
| macOS | [Build (macOS)](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/actions/workflows/build-macos.yml) | `OXT-Beyond-mac-universal` |
| Linux | [Build (Linux)](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/actions/workflows/build-linux.yml) | `OXT-Beyond-linux-x86_64`, `OXT-Beyond-linux-arm64` |

You need to be signed in to GitHub to download artifacts, and they are
deleted after 30 days. These builds pass the automatic checks, but
nobody has tried them by hand. Of these, only the Windows builds of
`main` have the xTalk sources zip (builds of pull requests, and the
macOS and Linux builds, have none), and a build's number is the UTC
time of its commit, as a release's is.

## Quick start

On Windows, use the installer or the portable zip (below). For macOS and
Linux, see [macOS](#macos) and [Linux](#linux-x86-64).

To check a download, compare its SHA-256 with the line for it in
`SHA256SUMS`. On Windows, in Command Prompt, for example:

```bat
certutil -hashfile OXT-Beyond-<version>-win-x86_64-setup.exe SHA256
```

On macOS, in Terminal, compare the output of

```sh
shasum -a 256 OXT-Beyond-<version>-mac-universal.dmg
```

with its line. On Linux, in the folder with the download and
`SHA256SUMS`, this checks every file of the list that is there:

```sh
sha256sum -c SHA256SUMS --ignore-missing
```

### Core downloads and components

From 0.2.8-experimental.2 each desktop platform also has a **Core**
download (the files with `-core` in their names): the whole IDE, with
the standalone runtime for its own platform, but without the runtimes
for the other platforms and without the xTalk Suite's extensions. It is
a smaller download, and the same on Windows, macOS and Linux. It installs
where the full download does (the Windows Core setup is the same program
to *Settings > Apps*, so either one replaces the other), and the full
downloads are as they were.

What Core leaves out is added in the IDE, with **Tools > Components...**:
the window lists the runtimes and the extensions, says which ones this
install has, and installs one from this version's release after checking
it against the size and SHA-256 that the release's list of components
gives. A nightly build whose version's release has no components (the
release is not out yet, or came before Core) installs them from the
nightly it came from instead, which carries its own; once the nightlies
no longer have that one, download a newer nightly to add components. A
runtime goes into the runtimes folder of your own Runtime folder
for this version, where the standalone builders find it; an extension is
installed as the Extension Manager installs any package. Install from
File... installs a component downloaded before. Each one this install
does not have has a box in the list: tick as many as you want (Select All
ticks the whole list), and **Install Selected** installs them all, one
after the other, with the members of the suite they need first; one that
fails does not stop the others, and the window says at the end which
were not installed and why. When a stack whose scripts call missing
extensions opens, the IDE names them, and **Install All** installs every
one of them on the spot, in a small window that shows how far it has got
and then what was installed; a build for a platform whose runtime is
missing says which runtime to add.

An extension the release has a newer version of than the one installed
says **Update available** in the list, and has a box like one that is
not installed: Install Selected updates it. Its page gives the release's
version, and the installed one where they differ. Releases before this
one list no versions, so the list can only say an extension is added.

Each component's page says what it is, gives an extension's version, and
links to its documentation and its source code, in that member's repository on
GitHub (the window opens no other address). Core leaves out only the
xTalk Suite's extensions and the other platforms' runtimes: every
library and widget of the engine and the IDE stays in it. The parts of
the IDE built on the suite say what they need when Core left it out, and
offer to install it on the spot: xTalk Chat, which needs NostrXT, CoinXT
and SodiumXT, when it opens; a game of xTalk Academy, which needs
Box2Dxt or box3dxt and its Kit, when its code runs; and Community
Stacks, which checks the gallery's signature with SodiumXT, when it
opens.

### With the installer

beyond-experimental's installer installs **OXT-Beyond Experimental**
beside a released OXT-Beyond, never over it: its own folder, Start menu
entry, entry in *Settings > Apps*, file types and user folders (see
[Where OXT-Beyond keeps your files](#where-oxt-beyond-keeps-your-files)).

1. Run `OXT-Beyond-<version>-win-x86_64-setup.exe`.
2. Choose whether to install for all users (into
   `C:\Program Files\OXT-Beyond Experimental`; this needs administrator
   rights) or only for you (into
   `%LOCALAPPDATA%\Programs\OXT-Beyond Experimental`; no administrator
   rights needed).
3. Accept the licence (the GNU GPL version 3) and pick the options: a
   desktop shortcut, and whether `.oxtstack` and `.oxtscript` files should
   open with OXT-Beyond Experimental (unticked, so that an OXT-Beyond
   installed already keeps them). It does not take over `.livecode`,
   `.rev` or `.livecodescript` files: the installer does not associate
   them, and the IDE does not offer to (OpenXTalk Lite's "File
   Associations" dialog is not shown on Windows).
4. Start OXT-Beyond Experimental from the Start menu.

To remove it, use *Settings > Apps* or "Uninstall OXT-Beyond Experimental"
in the Start menu. The uninstaller removes the program but keeps your
preferences. Installing a newer version over an older one replaces it.

The installer is made with Inno Setup and accepts its usual
[command-line options](https://jrsoftware.org/ishelp/index.php?topic=setupcmdline),
for example `/CURRENTUSER /VERYSILENT` for a silent install for the
current user.

### Portable

1. Extract `OXT-Beyond-<version>-win-x86_64-portable.zip` somewhere you
   can write to, such as your Documents folder (not `C:\Program Files`):
   the dictionary writes its index files into the program folder. You
   get one folder, `OXT-Beyond-<version>`.
2. Run `OXT-Beyond.exe` inside that folder.

Keep the folders inside `OXT-Beyond-<version>` together; the program
finds the IDE, externals and runtimes by their places next to
`OXT-Beyond.exe`. The portable copy does not associate any file types
with itself; open stacks from the IDE, or with *Open with* in
Explorer.

### macOS

OXT-Beyond Experimental for macOS is one universal app,
`OXT-Beyond Experimental.app` (bundle id
`io.github.sethmorrowsoftware.oxt-beyond-experimental`), which installs
beside `OXT-Beyond.app` and never over it, for Apple Silicon and Intel
Macs, in `OXT-Beyond-<version>-mac-universal.dmg` (a
disk image) and `OXT-Beyond-<version>-mac-universal.zip` (the same app,
for scripted installs). Releases carry them from 0.1.0 on (see
[Download](#download)); the latest development build is the artifact
`OXT-Beyond-mac-universal` of a successful run of the
[Build (macOS) workflow](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/actions/workflows/build-macos.yml).

**Requirements.** The IDE runs on macOS 11 Big Sur or later, on Apple
Silicon and on Intel Macs. Up to 0.2.7-rc.6.18 an Intel Mac needed
macOS 10.13 High Sierra, but on macOS 10.15 Catalina the IDE hung at
launch (openxtalk.org p=26154, p=26182), and no Mac older than macOS 13
was there to find out why: an Intel Mac below macOS 11 now gets macOS's
own message that the app needs a newer macOS. The bundled xTalk Suite
extensions with native code (all but OnionXT, NostrXT, mailxt, docxt,
mqttxt and artnetxt) have native
libraries built for macOS 10.15 Catalina on Intel and macOS 11 on
Apple Silicon, so they load wherever the IDE runs (from
0.2.7-rc.1; up to 0.2.6 they needed macOS 15 Sequoia). No Mac older
than macOS 15 has loaded them yet. One of them ships a second library
that asks for more: the PDFium inside pdfxt needs macOS 13, so on
macOS 11 and 12 pdfxt loads, and its `pdfLoad(empty)` is false.

**Install.**

1. Check the download if you like: in Terminal, compare the output of
   `shasum -a 256 OXT-Beyond-<version>-mac-universal.dmg` with the line
   for that file in `SHA256SUMS`.
2. Open `OXT-Beyond-<version>-mac-universal.dmg` and drag
   **OXT-Beyond Experimental** onto the **Applications** folder next to it. Eject the
   disk image. (From the zip: double-click it, or run
   `ditto -x -k OXT-Beyond-<version>-mac-universal.zip /Applications`.)
3. Start OXT-Beyond from Applications. The first time, macOS blocks it.

**Opening it for the first time (Gatekeeper).** OXT-Beyond is signed
*ad hoc*: it is not signed with an Apple Developer ID and not notarized
by Apple, so macOS will not open a downloaded copy until you allow it.
You do this once. On macOS 15 Sequoia and later:

1. Double-click OXT-Beyond Experimental. macOS says that it was not opened, because
   Apple could not verify it is free of malware. Click **Done** (not
   *Move to Trash*).
2. Open **System Settings > Privacy & Security** and scroll down to
   *Security*. Next to "OXT-Beyond Experimental was blocked to protect your Mac",
   click **Open Anyway**.
3. Confirm with **Open Anyway** and your password (or Touch ID).

macOS 15 no longer offers *Open* when you Control-click the app, so use
these steps (on macOS 13 and 14, Control-click the app in Finder, choose
*Open* and then *Open* again; on macOS 12 and earlier, the button is in
*System Preferences > Security & Privacy > General*). Or, in Terminal,
remove the quarantine flag that the browser set on the download:

```sh
xattr -dr com.apple.quarantine '/Applications/OXT-Beyond Experimental.app'
```

The same command helps if macOS says the app "is damaged and can't be
opened": that is how some macOS versions report an app that is not
notarized. After this, OXT-Beyond Experimental opens like any other app.
It opens `.oxtstack` and `.oxtscript` files, and LiveCode's `.livecode`,
`.rev` and `.livecodescript` files, but it takes none of them over from
an installed OXT-Beyond or LiveCode.

To remove OXT-Beyond Experimental, move `OXT-Beyond Experimental.app` to
the Trash.

**Limitations on macOS** (besides those
[for every platform](#known-limitations-and-plans)):

- The app is ad hoc signed and not notarized, hence the steps above.
  Developer ID signing and notarization are planned.
- The IDE still writes a few files into its own program folder (the
  dictionary's index files), which on macOS is inside the app,
  after the app was signed. Moving them to your user folders is planned.
- Mac standalones: the standalone builder's Intel target builds x86_64
  apps; its Apple Silicon target (*MacOS-IntelArmUniversal* in the
  standalone settings) builds arm64-only apps and needs macOS 14 Sonoma
  or later on the Mac that builds them. Universal standalones are
  planned. Standalones run on macOS 11 or later, on Intel and Apple
  Silicon (10.13 on Intel up to 0.2.7-rc.6.18, and 10.15 for one that
  includes an xTalk Suite extension; macOS 15 for that up to 0.2.6).

### Linux (x86-64)

The Linux package is `OXT-Beyond-<version>-linux-x86_64.tar.xz`.
Releases carry it from 0.1.0 on (see [Download](#download)). It is also
built and tested by every run of the
[Build (Linux) workflow](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/actions/workflows/build-linux.yml)
(artifact `OXT-Beyond-linux-x86_64`, with the binaries and symbols
tarballs and `SHA256SUMS`). Check it with
`sha256sum -c SHA256SUMS --ignore-missing`.

What it needs:

- **64-bit x86 Linux with glibc 2.31 or newer** (Ubuntu 20.04, Debian 11,
  Fedora 32 or later) and an X11 desktop; on Wayland it runs through
  XWayland, which the usual desktops start by themselves. The IDE uses
  GTK 2, as LiveCode did (OpenXTalk Lite 1.14 and 1.15 had a GTK 3
  build, and a GTK 2 one beside it): on Debian and Ubuntu
  `sudo apt install libgtk2.0-0` (`libgtk2.0-0t64` on Ubuntu 24.04 and
  Debian 13), on Fedora `sudo dnf install gtk2`. A system that has no
  GTK 2 to install takes the other download, which uses GTK 3 (see
  [GTK 2 or GTK 3](#gtk-2-or-gtk-3)). The launcher checks for
  every library the engine needs and names the missing ones with their
  packages, instead of the engine ending without a word.
- **HiDPI screens** (0.2.7-rc.6.1): on a desktop scaled to 200% or
  more, the IDE and every stack are drawn at the desktop's scale, as on
  Windows and macOS, instead of at half the size of everything else.
  The scale is the one GTK 3 programs use: `GDK_SCALE` when it is set,
  else the desktop's own setting (the `Gdk/WindowScalingFactor` that
  GNOME, Cinnamon, MATE, Xfce and KDE publish), else, on a desktop
  without a settings daemon, an `Xft.dpi` of about 192 or more. Only
  whole scales are used, as GTK 3 does, so a desktop at 150% is drawn
  at 1. Stacks keep their sizes in points, as on a Retina Mac: on a
  2560 x 1600 screen at 200%, the `screenRect` is 0,0,1280,800 and the
  `screenPixelScale` 2. `GDK_SCALE=1 ./oxt-beyond` turns the scaling
  off, and so does `set the usePixelScaling to false` in a script. On
  a desktop that is not scaled nothing changes: `usePixelScaling` stays
  false and cannot be set, as before. After 0.2.7-rc.6.1, cursors made
  from images (the IDE's pointing hand and grab hand) are drawn at the
  desktop's size too, and the browser widget draws its page at the
  desktop's scale.
- **The browser widget and revBrowser** (CEF 156) also need NSS, ALSA and a
  few more X11 libraries (the `browser` lines of `linux/libraries.txt` in
  the package). Without them the browser widget uses WebKitGTK instead,
  when it is installed (`sudo apt install libwebkit2gtk-4.1-0` on Debian
  and Ubuntu, or `libwebkit2gtk-4.0-37` where there is no 4.1, as on
  Ubuntu 20.04): the launcher names the libraries CEF is missing, the
  IDE still shows the dictionary and other web pages in its own windows
  and has the browser widget in the Tools palette, and revBrowser, which
  uses CEF alone, has no browser. With neither, the launcher turns the
  browser off (`LIVECODE_USE_CEF=0`), says which libraries are missing,
  and the IDE shows the dictionary and other web pages in your web
  browser instead, and leaves the browser widget out of the Tools
  palette.
- **The bundled xTalk extensions need nothing newer than the IDE**
  (from 0.2.7-rc.1): their 64-bit libraries need glibc 2.28 at most and
  carry their own OpenSSL. Up to 0.2.6, SodiumXT needed glibc 2.33 and
  DataChannelXT glibc 2.38 and OpenSSL 3. The 32-bit libraries that x86
  standalones get still need glibc 2.33 (SodiumXT and xlsxt), 2.34
  (Box2Dxt, box3dxt, audioxt, render3dxt, pdfxt, gpioxt and serialxt),
  2.34 and OpenSSL 3 (curlxt), 2.35 (jsxt), 2.38 (gamepadxt, barcodext,
  midixt, duckdbxt, ocrxt, camxt and spellxt), or
  2.38 and OpenSSL 3 (TorrentXT, DataChannelXT and mssqlxt); mssqlxt's
  OpenSSL is that of its FreeTDS library. aixt has no 32-bit library: a
  language model does not fit in a 32-bit program. midixt's libraries also need
  ALSA's library, through which Linux has its MIDI (`libasound.so.2`: the
  package `libasound2`, `libasound2t64` on Ubuntu 24.04 and Debian 13 and
  later, or `alsa-lib`); the browser widget needs it too. Every desktop
  Linux has it, and without it only midixt fails to load.
- **The player** runs `/usr/bin/mplayer` when it is installed, and plays
  through GStreamer 1.x when it is not (many distributions no longer
  package mplayer). For GStreamer, install its plugins: on Debian and
  Ubuntu `sudo apt install gstreamer1.0-plugins-good gstreamer1.0-libav
  gstreamer1.0-x` (MP4 files need libav); or install mplayer (`sudo apt
  install mplayer`). With neither, players open no file, and the Tools
  palette has no Player tool. `OXT_PLAYER_BACKEND=gstreamer` (or
  `mplayer`) in the environment chooses one of the two. Either draws
  only the video: the controller below it (`showController`) is drawn by
  OXT-Beyond, with a play/pause button and a well to seek in, but no
  volume, step or selection buttons as on Windows and macOS. A click in
  the well of an MP4 file goes to the key frame before that time when
  mplayer plays it, as mplayer seeks.

Either one can be turned on or off in Preferences > Compatibility ("Disable
the Browser widget", "Disable the Player tool"); the IDE sets them when it
first starts, from what it finds, and a change takes effect when it starts
again. The browser widget is in the Widgets section of the Tools palette,
which is hidden at first on every platform: the arrow at the palette's top
right shows it.

To run it where you extract it:

```sh
tar -xJf OXT-Beyond-<version>-linux-x86_64.tar.xz
cd OXT-Beyond-<version>
./oxt-beyond
```

It runs from a Linux file system (ext4, Btrfs, XFS and so on) and also
from a USB stick or drive formatted FAT or exFAT. There tar reports that
it "Cannot hard link" about a hundred files, the standalone runtimes'
copies of libraries the package stores once; the first `./oxt-beyond`
copies them (once, which takes a few seconds), and starts the engine
`.oxt-beyond-engine`, because such a drive keeps only one of
`OXT-Beyond` and `oxt-beyond`, whose names differ only in case. Keep it
out of folders named `_build` or ending in `-bin`, which make the engine
look for a source checkout above it. `oxt-beyond` is the launcher;
`OXT-Beyond` is the engine itself, which starts without the library
check. `OXT_BEYOND_SKIP_LIBRARY_CHECK=1` skips the check.

To install it for yourself, beside an OXT-Beyond installed there and
never over it, with a menu entry (under Development), icons and the
command `oxt-beyond-experimental`:

```sh
./install.sh
```

(`./install.sh --open-files` also registers the `.oxtstack` and
`.oxtscript` file types, which are left to an installed OXT-Beyond
otherwise.) It copies the folder to
`~/.local/share/oxt-beyond-experimental` (or
`$XDG_DATA_HOME/oxt-beyond-experimental`), links
`~/.local/bin/oxt-beyond-experimental` to the launcher, and needs no administrator rights; it refuses to run as root
or with `sudo`. The extracted folder can be deleted afterwards. Running
a newer package's `install.sh` replaces the installed copy.
`~/.local/share/oxt-beyond-experimental/uninstall.sh` removes exactly what
`install.sh` added (it keeps a list in the installed folder). Like the
Windows installer, it leaves `.livecode`, `.livecodescript` and `.rev`
files alone, and OpenXTalk Lite's Linux "file associations" dialog is
not shown. Your preferences, caches and logs are in
`~/.oxt-beyond-experimental`; uninstalling keeps them.

#### AppImage

`OXT-Beyond-<version>-linux-x86_64.AppImage` (and `-linux-arm64.AppImage`)
is the same program folder as the tar.xz, unchanged, in one file that
runs where you save it, with nothing to extract or install:

```sh
chmod +x OXT-Beyond-<version>-linux-x86_64.AppImage
./OXT-Beyond-<version>-linux-x86_64.AppImage
```

or tick *Allow executing file as program* in its properties and
double-click it. It starts the same launcher, so it needs the same
system libraries and names any that are missing. It also needs FUSE,
which desktops have (it needs no `libfuse2`); where there is none, as in
a container, run it with `--appimage-extract-and-run`. Its program folder
is read-only while it runs, as in an install for all users on Windows,
with the same limit: the built-in image libraries cannot be edited. For
a menu entry, use the tar.xz's `install.sh` (above; `--open-files` adds
the file types), or a tool such as AppImageLauncher or Gear Lever. The
AppImage brings no file types of its own, and its menu entry and icon
are named `oxt-beyond-experimental`, so that it sits beside an
OXT-Beyond installed the same way. `--appimage-extract` unpacks it into
`squashfs-root/`. New after 0.2.8-dp.3, and experimental: CI runs it
headless and starts its IDE on every build, but it is not yet tried on
many desktops.

#### GTK 2 or GTK 3

From 0.2.10-experimental.1 on there are two downloads for Linux, for x86-64
and for 64-bit ARM. The one above uses GTK 2, as every version before did,
and is the one to take first. Some systems no longer have GTK 2, such as Red Hat
Enterprise Linux 10 and Arch Linux, and Debian plans to leave it out of its
next version. The other download is for them: its files have `-gtk3` after
the processor in their names (`OXT-Beyond-<version>-linux-x86_64-gtk3.tar.xz`),
and it is the same program with an engine that uses GTK 3 instead. It is
experimental: every nightly and release puts it through the same checks,
but it is not yet tried on many desktops.

What is different in the GTK 3 one:

- It needs GTK 3 and no GTK 2: on Debian and Ubuntu
  `sudo apt install libgtk-3-0` (`libgtk-3-0t64` on Ubuntu 24.04 and
  Debian 13), on Fedora and Red Hat Enterprise Linux
  `sudo dnf install gtk3`, on Arch Linux `sudo pacman -S gtk3`. Most
  desktops have it.
- **An old external that uses GTK 2 itself does not work in it**, because one
  program cannot have both. The engine leaves such an external out, and says
  so on the terminal it was started from. Keep the GTK 2 download for it.
  The externals and extensions that come with OXT-Beyond work in both.
- Buttons, menus and scrollbars that follow the desktop's theme look as they
  do in the desktop's GTK 3 programs. Scripts get the same results from both.
- A Linux standalone that it makes for this computer's own kind of processor
  uses GTK 3 too, and needs it on the computer that runs the standalone. For
  the other kinds, and from every other download of OXT-Beyond, Linux
  standalones use GTK 2.
- The two share your preferences, and `./install.sh` keeps one of them:
  the one you install last takes the other's place. To try one beside the
  other, run it from the folder you extracted, or as an AppImage.
- Help > Check for Updates names the GTK 3 file when the copy that asks uses
  GTK 3.

### Linux (64-bit ARM)

From 0.2.4-rc.2 on, releases also carry
`OXT-Beyond-<version>-linux-arm64.tar.xz`, for 64-bit ARM Linux: a
Raspberry Pi 3, 4 or 5 running a 64-bit system (Raspberry Pi OS 64-bit,
Ubuntu) or an ARM server. It is experimental. It is the same program
folder as the x86-64 package, built natively on GitHub's ARM machines
and put through the same checks there (the IDE starts, a standalone is
built and run, the player plays, the bundled xTalk Suite extensions
load), and it is installed and run the same way (see
[Linux (x86-64)](#linux-x86-64)). It needs the same libraries, glibc
2.31 or later and a 64-bit system: a 32-bit Raspberry Pi OS cannot run
it.

What it does not have:

- **No CEF, so no revBrowser.** OXT-Beyond does not take CEF's Linux ARM
  build yet, so the package has no CEF, and revBrowser, which only uses
  CEF, is left out. The browser widget uses WebKitGTK instead (#497), as
  it does on x86-64 wherever CEF cannot load: install it with
  `sudo apt install libwebkit2gtk-4.1-0` (Raspberry Pi OS, Debian,
  Ubuntu). With WebKitGTK the IDE shows the dictionary and other web
  pages in its own windows and the Tools palette has the browser widget;
  without it the IDE opens them in your web browser and the Tools
  palette has no browser widget.
- **Standalones for 64-bit ARM Linux are built only by this package**,
  from its own runtime ("Linux arm64" in the standalone settings). The
  other packages carry no arm64 runtime, so they do not offer it.
- **No Raspberry Pi has run it in CI**: the checks run on GitHub's ARM
  servers, under a virtual screen.

### Where OXT-Beyond keeps your files

OXT-Beyond Experimental's folders are its own, never a released
OXT-Beyond's, so the two can be installed side by side and neither reads
or changes the other's preferences, extensions or plugins. (Up to
0.2.8-experimental.1 it shared OXT-Beyond's folders; it starts afresh in
its own, and leaves OXT-Beyond's as they are.) The web IDE, which has
nothing to install over, keeps the folders it had in the browser
(`~/.oxt-beyond` and `~/OXT-Beyond_extensions`), so a browser's
preferences and extensions are still there after the site is updated.

On Windows:

| What | Where |
| --- | --- |
| Preferences (`oxt-beyond7.rev`) | `%APPDATA%\OXT-Beyond Experimental\Preferences` |
| Cache, crash logs, documentation cache and IDE logs | `%LOCALAPPDATA%\OXT-Beyond Experimental\` (`Cache`, `Crash Logs`, `Documentation Cache`, `Logs`) |
| Script copies for an external script editor (if you turn that option on) | `%LOCALAPPDATA%\OXT-Beyond Experimental\Cache\IDEScriptEdits` |
| Your own extensions and plugins | `Documents\OXT-Beyond Experimental extensions`, unless you choose another folder in Preferences |

On macOS:

- Preferences: `~/Library/Preferences/OXT-Beyond Experimental`
- Cache, crash logs and documentation cache:
  `~/Library/Application Support/OXT-Beyond Experimental/` (`Cache`,
  `Crash Logs`, `Documentation Cache`); the script copies for an external
  script editor are in `Cache/IDEScriptEdits`
- IDE logs: `~/Library/Logs/OXT-Beyond Experimental/`
- Your own extensions, plugins and other additions:
  `~/Documents/OXT-Beyond Experimental`, unless you choose another folder
  in Preferences. OXT-Beyond's `~/Documents/OXT-Beyond` (and its older
  `~/Documents/OXT-Beyond extensions`, which OXT-Beyond itself moves) are
  never touched.

On Linux:

- Preferences, cache, crash logs, documentation cache and IDE logs:
  `~/.oxt-beyond-experimental/` (`preferences`, `cache`, `crashlogs`,
  `documentationcache`, `logs`); the script copies for an external
  script editor are in `cache/IDEScriptEdits`
- Your own extensions and plugins: `~/OXT-Beyond_Experimental_extensions`,
  unless you choose another folder in Preferences

When it starts, the IDE makes `Extensions`, `Plugins` and `Externals`
folders in the folder for your own additions, if they are not there yet.
A stack put in `Plugins` is in the *Development > Plugins* menu, and an
external put in `Externals` is loaded the next time the IDE starts.

The xTalk Assistant keeps the notes you ask it to remember in
`xTalk Assistant Memory.txt`, in the preferences folder.

xTalk Chat (*Development > Plugins > xTalk Chat*) keeps your chat key
and the name you chose in `identity.txt`, in `.oxt-beyond/xtalk-chat`
in your home folder (on Windows your user folder), readable only by
you. The key is who you are in the chat: keep a copy (the chat's
settings can copy it) to be the same person on another computer.

Installed and portable copies of OXT-Beyond on the same computer share
these folders. LiveCode and OpenXTalk Lite keep their preferences
elsewhere (on Windows `%APPDATA%\RunRev` and `%APPDATA%\xtalk`), so
OXT-Beyond can be installed next to them.

Some files are still kept in the same places as OpenXTalk Lite or
LiveCode, because binary stacks or the engine, which this release does
not change, read or write them there. The table gives the Windows
locations; macOS and Linux use their own equivalents:

| What | Where | Shared with |
| --- | --- | --- |
| Dictionary favourites and notes | `%APPDATA%\xtalk\xTalkDictionary` | OpenXTalk Lite |
| Custom script editor colours | `%APPDATA%\xtalk\Preferences\customScriptColours.dat`, once you customize them | OpenXTalk Lite |
| Thumbnails of recent stacks | `Documents\OXTRecentStacks` | OpenXTalk Lite |

A change made in one of these programs, such as a dictionary favourite,
shows up in the others. Moving them to OXT-Beyond's own folders is
planned (see [Known limitations and plans](#known-limitations-and-plans)).

Up to 0.2.9 the engine also wrote a Community licence file when it
started, `%APPDATA%\RunRev\Licenses\livecode-community-9_7_1-BeyondEngine-25923.lclk`
(`...-9_7_1-OXT-25923.lclk` before 0.2.7-rc.6.12), and a
`livecode-firstrun.lcf` beside it. Later releases neither write nor read
them, and leave any already there alone.

### Updates

*Help > Check for Updates* asks GitHub for the latest release of
beyond-experimental (OXT-Beyond Experimental's own releases, never a
released OXT-Beyond's, which is another program beside it).
If it is newer than yours, OXT-Beyond shows an excerpt of its release
notes and a button that opens the release page in your browser; you
download and install the new version yourself. OXT-Beyond never
downloads or installs anything by itself and never asks for
administrator rights to update. An automatic check (at most once a day)
can be turned on in *Preferences > Automatic Updates*; it is off by
default. See [SECURITY.md](SECURITY.md#updates).

## What is in it

### The IDE

The IDE is OpenXTalk Lite 1.15's, with its history back to Terry Little's
first release (see [HISTORY.md](HISTORY.md)). Compared with the
LiveCode Community 9.6.3 IDE it started from, it has, among other
things:

- light and dark appearance (with the engine's Windows dark mode), dark
  icon sets for the tools palette, an orange accent colour, more script
  editor colour schemes and customisable script editor colours;
- a draggable menubar, a tools palette in sections (with more shapes,
  rebuilt paint tools and an optional eight-column layout) and many new
  keyboard shortcuts;
- `.oxtstack` and `.oxtscript` as the default file types (the
  `.livecode` and `.livecodescript` types still open);
- a stack-based dictionary with a plain-text export, favourites and
  notes, *Help > Dictionary Online*, the "All Guides" stack, Terry
  Little's User Guide and Data Grid Guide (PDF), lessons, examples and
  demo stacks (*Help > Demos*);
- the Quick Dictionary, Report Builder and App Browser plugins, Axwald's
  Message Watcher, a Card Navigator, *Edit > Replicate*, optional
  alignment guides while dragging objects, and tool snippets (sample
  scripts for new objects);
- preferences to switch off the data grid, the Player tool and the
  browser widget, a prompt to name new stacks, a gallery of recent
  stacks, lock/unlock of all objects and a "remove effects" command;
- the Calendar and Pie Chart widgets.

OXT-Beyond 0.0.1 adds:

- the OXT-Beyond name, About text and credits, splash screen and icon
  (adapted from OpenXTalk Lite's icon);
- its own preference, cache, log and extension folders (see above);
- an update check against this repository's GitHub Releases that only
  notifies (OpenXTalk Lite's own updater, which downloaded files from
  its own servers and installed them with administrator rights, is
  no longer used);
- a Windows installer and a portable zip in the installed layout, with
  the standalone runtimes for other platforms.

OXT-Beyond 0.0.2 adds:

- the [xTalk Suite extensions](#xtalk-suite-extensions), built in and
  taken from their own repositories at pinned versions;
- a fix so that an extension you install yourself is loaded instead of
  a built-in copy of the same extension (which copy won used to be
  random);
- from OpenXTalk Lite's macOS work: guards against a crash when a menu sends
  a key press to a closed stack and against recursive menu bar updates,
  and "semibold" as a text style name (the same as "demibold");
- behind the scenes, the same engine building for Linux and macOS in
  CI, on the way to packages for those platforms.

OXT-Beyond 0.1.0 adds:

- packages for macOS and Linux, made and tested together with the
  Windows ones from one tag: one universal `OXT-Beyond.app` for Apple
  Silicon and Intel Macs (a disk image and a zip, signed ad hoc, see
  [macOS](#macos)) and a portable Linux x86-64 package with a launcher
  and a per-user install script (see [Linux](#linux-x86-64));
- readable text in the Windows dark mode: disabled labels (toolbar,
  buttons, checkboxes, radio buttons, tabs) are drawn once in a flat
  grey instead of an engraved double image, scrollbars are dark and
  follow a switch between light and dark, and the IDE's lists, Extension
  Manager, Tools palette and toolbar icons have dark colours, partly
  adapted from HyperXTalk (see [Credits](#credits));
- two light mode colours restored that OpenXTalk Lite 1.15 had changed
  by mistake (white text on selected list rows and on coloured badges);
- a fix for a crash of the Linux engine when it opens a stack whose
  text font is "(System)" without a display.

OXT-Beyond 0.2.0 adds:

- stacks that stay readable in the dark appearance: where a stack sets
  some colours but not others (a white field with no text colour, say, or
  a checkbox on a light card), the unset colours now fit the ones the
  author set, so a stack designed light looks as designed, and only a
  stack that sets no colours at all is drawn dark;
- the engine properties `appAppearance` (the application's appearance:
  "light", the default, "dark" or "system") and `stackAppearance` (one
  stack's), with their `effective` forms, in the dictionary. Standalones
  are light unless they set the `appAppearance`; standalones built with
  OpenXTalk Lite 1.14 or later or OXT-Beyond 0.1.0 followed the dark mode
  of Windows and macOS, and do so again after
  `set the appAppearance to "system"` (on macOS from 10.14 on);
- the Windows native controls drawn dark in the dark appearance
  (checkboxes, radio buttons, tabs, field and group frames, sliders,
  progress bars, option menus and combo boxes), dark title bars per
  window, and the light appearance whenever a High Contrast theme is on;
- the macOS native controls drawn dark in the dark appearance (push
  buttons, checkboxes, radio buttons, option menus, combo boxes, little
  arrows, tabs, field and group frames, scrollbars, sliders and progress
  bars), by the engine itself, since the classic macOS theme only draws
  them light (experimental);
- printing always in the light appearance, and a fix for a crash when a
  snapshot of the screen was taken on Windows;
- about 40 fixes from HyperXTalk (see
  [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md#code-adapted-from-hyperxtalk)),
  among them painted images kept when the card changes, no crash exporting
  a widget, script editor hangs on "/*" and on binary data in a tree
  view, the macOS backdrop and custom cursors, Linux dialog leaks and
  typing lag, localized Desktop and Documents folders on Linux, File >
  Open with a missing folder, file dates after 2038, and `pop` with
  nothing pushed;

and in the IDE:

- a light IDE on every system, dark ones included, with the appearance
  as a choice: *View > Appearance* (and *Preferences > Appearance*) sets
  the IDE's appearance (**Light**, the default; **Dark**; **Follow the
  System**) and, separately, that of your own stacks (**Light, like a
  standalone**, the default; **Dark**; **Follow the System**; **Same as
  the IDE**). A change shows at once in every palette. The choices need
  the engine's new appearance properties. Dark mode is for Windows and
  macOS: on Linux the appearance follows the GTK theme, so there the items
  are shown but disabled;
- your stacks looking in the IDE as they will in a standalone. A
  standalone is light unless its stack asks for the system's appearance,
  with one line in its `startup` or `preOpenStack` handler:
  `set the appAppearance to "system"` (or `"dark"`);
- the menubar as a standard window on a new install (and in a profile
  that has no setting yet); a profile that already stores the docked
  menubar keeps it, and *Preferences > Appearance > Show the menu bar in
  a window* switches it;
- a dark script editor (One Dark Pro by default, adapted from HyperXTalk,
  with OpenXTalk Lite's schemes still in the menu; the editor keeps separate
  light and dark colours in *Preferences > Script Editor*, the custom
  scheme's included, and a dark scheme and background chosen in an
  earlier version become the dark appearance's too, while the light
  appearance keeps them), and a
  readable Inspector, Message Box, error dialog, Find and Replace,
  Standalone Application Settings, Menu Builder and dictionary code
  examples in the dark appearance;
- light mode fixes for colours OpenXTalk Lite 1.15 saved into the
  Extension Manager, Extension Builder, Search, the icon chooser and the
  warning shown before opening a stack with scripts, and blue links in
  About, the User Guides and the dictionary instead of OpenXTalk Lite's
  yellow (a profile that still has the yellow default gets the blue one;
  a colour you chose yourself stays);
- *View > Show IDE Stacks In Lists* in one click (from HyperXTalk).

OXT-Beyond 0.2.1 "Frankenstein" (its release candidates were 0.2.1-rc.1
to 0.2.1-rc.7) adds:

- LiveCode Community's engine test suites, about 1,150 tests of xTalk
  Script, xTalk Builder, the xTalk Builder compiler and the script
  parser, on every build of all three platforms, compared with lists of
  known failures (see [BUILDING.md](BUILDING.md#engine-tests));
- fixes for engine bugs that those tests and the compiler's warnings
  found. On Windows: creating a player in a stack that has no window (for
  example without a user interface, `-ui`) no longer crashes; output
  redirected to a file or a pipe (`standalone.exe > log.txt`, or `shell()`
  from another program) reaches it again; without a user interface,
  `accept connections` listens again and `wait` no longer keeps a
  processor busy; dates before 1970 convert; file paths that a script
  puts on the clipboard are native; the `playLoudness` of a player and
  the player properties that the Windows player cannot get (the duration
  and current time of a file it cannot play, for example) no longer
  return random values; the `fontNames` no longer fail for no reason;
  and without a user interface (`-ui`) the engine no longer reads past
  the end of its screen object for the theme font, which now and then
  crashed the 32-bit engine at startup, or for the device context it
  measures fonts and draws themed controls with (new in 0.2.1-rc.3);
- on Linux and macOS, `~` is `$HOME`, and on Linux `~user/folder`
  resolves; on Linux the last second of 1969 converts, and file lists on
  the clipboard and in drag and drop keep names with spaces and "+"; on
  macOS, Java support finds Java 9 and later, on Apple Silicon an
  Objective-C exception in a method that xTalk Builder calls is an LCB
  error again instead of ending the program, and without a user interface
  (`-ui`) socket events are handled at once instead of at the next timer,
  so libURL's requests no longer take until their 60-second timeout
  (new in 0.2.1-rc.2); and on Linux the player plays files: it had sent
  its commands to mplayer without ending them, so mplayer ignored them,
  and a paused player no longer moves on a frame each time a script reads one
  of its properties, in the IDE and in the Linux standalones that every
  package builds (new in 0.2.1-rc.4);
- in the IDE on Linux, the Player tool and the browser widget are on where
  they can work (with mplayer, and with the libraries the browser needs),
  instead of off as OpenXTalk Lite left them, and the Player tool creates
  a player again (new in 0.2.1-rc.5);
- on Linux a player shows its controller (`showController`), with a
  play/pause button and a well to seek in: mplayer draws only the video,
  and OpenXTalk Lite's player had no controller at all; and the engine no
  longer hangs now and then when a movie ends, and a shell command's exit
  status is no longer lost while a player is open, in the IDE and in the
  Linux standalones that every package builds (new in 0.2.1-rc.6);
- on every platform: text compares by codepoint however the engine holds
  it (on Windows and macOS, `sort ... text` and `<` on text with chars
  such as the euro sign or curly quotes depended on how the string had
  been made); a pressed button's hilite follows the pointer again
  instead of flickering; exporting a widget whose kind is not loaded no
  longer crashes; xTalk Builder's base conversion no longer crashes
  for a base below 2; and the `constraints` of a player (QTVR, which no
  current player supports) are zeros instead of random numbers;
- one change in behaviour: `baseConvert` (and xTalk Builder's
  `converted from base`) of a number above 4,294,967,295 is an error
  instead of a wrong, wrapped-around result;
- the repository's new address,
  [github.com/SethMorrowSoftware/OpenXTalk-Beyond](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond)
  (it was `winoxt`), in the update check, the About box and the
  installer (new in 0.2.1-rc.2). 0.2.0 and 0.2.1-rc.1 still find updates
  through GitHub's redirect from the old address;
- current versions of three libraries that had reached their end of
  life, built from source for every platform, Windows included (new in
  0.2.1-rc.3): OpenSSL 3.5.9 instead of 1.1.1 (secure sockets, `encrypt`
  and the database drivers' encryption), ICU 78.3 instead of 58.2
  (Unicode 17 instead of 9: text comparison, sorting, case and break
  rules) and, for the server engine, curl 8.22.0 instead of 7.51.0.
  `encrypt` and the `cipherNames` still offer the older ciphers (Blowfish,
  DES, RC4 and others), from OpenSSL's legacy provider. Secure
  connections now need TLS 1.2 or later, and keys of at least 2048 bits
  (RSA) in the certificates: OpenSSL 3's default security level refuses
  less, which also ends the old MySQL driver's encrypted connections
  (it speaks TLS 1.0 only). The macOS server engine follows HTTP
  redirects again (a version check skipped them with the system's
  curl 8);
- current versions of the image and pattern libraries that the engine
  compiles in (new in 0.2.1-rc.3): zlib 1.3.2 instead of 1.2.8, libpng
  1.6.59 instead of 1.6.26, giflib 5.2.2 instead of 5.1.4, libjpeg 9f
  instead of 9b and PCRE 8.45 (the last release of PCRE 1) instead of
  8.39, which fix their published vulnerabilities in reading
  compressed data, images and regular expressions;
- standalone runtimes built from this repository in every package (new
  in 0.2.1-rc.3), for Windows (x86-64 and x86) and Linux (x86-64 and
  x86), in place of OpenXTalk Lite 1.15's: the macOS and Linux packages
  can build Windows x86-64 standalones now, and Linux standalones built
  with the Windows and macOS packages get their externals and database
  drivers and a 64-bit `revsecurity` and `revpdfprinter` (1.15's 64-bit
  Linux runtime had no externals list and 32-bit copies of those two).
  Every package's tests build a standalone from each runtime it carries;
- a check of the browser widget, revBrowser and the player in a
  standalone on every build of all three platforms (new in 0.2.1-rc.4;
  see [BUILDING.md](BUILDING.md#browser-and-player-check));
- [CHANGELOG.md](CHANGELOG.md), which lists every change made since
  OpenXTalk Lite's last commit, release by release (new in 0.2.1-rc.4);
- the "Frankenstein" artwork of 0.2.1: a new OXT-Beyond icon (an orange
  "OXT" struck by lightning, over a stitched seam) for the app on Windows,
  macOS and Linux, the About box and the dialogs, and a friendly
  flat-topped monster on the splash screens and the Windows installer.
  The About box names the release "Frankenstein" (new in 0.2.1-rc.7).

OXT-Beyond 0.2.2 fixes a crash of 0.2.1: on macOS 14 and 15 the IDE quit
just after its splash screen, on Apple Silicon and Intel Macs alike.
macOS adds submenus of its own to the Edit menu (AutoFill, Writing
Tools), and the engine took them for its own menus. Every macOS build
now also starts the IDE and fails if it is not still running after 90
seconds (see [BUILDING.md](BUILDING.md)).

OXT-Beyond 0.2.3 adds dark mode on macOS (experimental). From macOS 10.14
on, stacks follow the `appAppearance` and `stackAppearance` as they do on
Windows, and the IDE's appearance choices (*View > Appearance* and
*Preferences > Appearance*) work on the Mac. The classic macOS theme only
draws its native controls light, so the engine draws the controls of a
dark stack itself, in macOS's dark colours with the Mac's accent colour.
The IDE and your stacks stay light unless you choose otherwise. 0.2.3
also fixes *Preferences > Appearance*, where the appearance menus and
their note covered the window's bottom row and part of the Reset button
([#51](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/issues/51)).

OXT-Beyond 0.2.4 is what its seven release candidates, 0.2.4-rc.1 to
0.2.4-rc.7, were; nothing in the program changed after 0.2.4-rc.7. What
each of them changed follows, in order.

OXT-Beyond 0.2.4-rc.1, a test release, fixes bugs reported on 0.2.3:

- macOS: a script that changes what is on screen at every statement (a
  stack that fills and clears dozens of fields while a card opens, for
  example) no longer freezes the IDE. Each such update used to wait for
  the Mac to draw, about 50 ms a time; the screen now catches up with the
  script instead.
- Linux: the browser widget always shows its page, no longer keeps the
  keyboard after a page loads (typing into the message box or another
  stack works again), and clicking a stack takes the keyboard back from
  it.
- Linux: with a dark GTK theme the engine reports the `systemAppearance`
  as `"dark"`, so the IDE draws its dark palettes. *View > Appearance*
  shows "Follow the System" there.
- The text dictionary works when the install's folder cannot be written
  (the Mac app run from its disk image or by a user who is not an
  administrator, or a Linux install owned by root): it used to open empty
  and stop responding. The Quick Dictionary's auto-search finds entries
  again instead of reporting a database error.

OXT-Beyond 0.2.4-rc.2, a second test release, adds a package for 64-bit
ARM Linux (a Raspberry Pi 3, 4 or 5 on a 64-bit system, or an ARM
server), experimental and without the browser widget (see
[Linux (64-bit ARM)](#linux-64-bit-arm)). The bundled xTalk Suite
extensions carry 64-bit ARM Linux libraries for it, and the standalone
builder offers "Linux arm64" in that package. Everything else is
0.2.4-rc.1's.

OXT-Beyond 0.2.4-rc.3, a third test release, fixes how the IDE looks,
in the light and the dark appearance, on Windows, macOS and Linux:

- Tooltips over anything drawn dark are dark grey with white text; they
  were white, or pale yellow on Linux, behind white text.
- A stack opened in the dark appearance keeps all its controls. Any
  stack with a tree view widget in a group lost some (the Script Editor
  opened with 62 of its 101), and saving it then would have lost them
  for good.
- The dark Tools palette, Project Browser, Inspector, Standalone
  Settings, icon chooser and the Script Editor's search results no
  longer have dark shapes, icons or text on their dark background, and
  on macOS the default and pressed buttons of dark dialogs have white
  labels.
- The dictionary shows the bullets and accented characters of its
  entries (each showed as two or three wrong characters), links each of
  its links whole (about 1,700 of its 5,900 were underlined on the
  wrong letters or missing), and draws them in a light blue in the dark
  appearance.
- Linux: fields and scrollbars no longer have red frames and troughs
  under the Adwaita theme on X servers with a DirectColor visual (Xvfb
  and many Xorg setups).
- Windows: a focused list field no longer draws a stray line where the
  last text cursor was (for example in Preferences); standalones get
  this fix too.
- Script errors in the Inspector, Preferences and Standalone Settings
  are gone, and so are smaller faults: the names in *Preferences >
  Debug Properties* were black on dark blue, the Standalone Settings
  title kept the previous card's name on its Mac and Android cards, and
  the Message Box showed "97,97,97" in its results.
- iOS standalones cannot be built with the open source version, so the
  Standalone Settings have no iOS card any more, and a stack set to
  build for iOS builds for its other platforms.

These fixes were checked in CI (the builds, their tests and screenshots
of the IDE's windows in both appearances on every platform), not yet by
people using the IDE, so please report anything that looks or works
wrong (see
[Getting help and reporting problems](#getting-help-and-reporting-problems)).

#### 0.2.4-rc.4: OpenXTalk Lite's dark mode and macOS work

OXT-Beyond 0.2.4-rc.4, a fourth test release, takes out OXT-Beyond's own
dark mode work and goes back to OpenXTalk Lite's, so that Beyond builds
on version 1.15 as it was. Our dark mode carries on in a
separate, experimental repository.

Taken out (all added from 0.1.0 to 0.2.4-rc.3):

- the `appAppearance` and `stackAppearance` properties, *View >
  Appearance* and *Preferences > Appearance*. The IDE and your stacks
  follow the system's appearance again, as in OpenXTalk Lite 1.15. A
  stack that sets either property now gets a script error there;
- the dark controls the engine drew itself on Windows and macOS, the
  dark colours it fitted to a stack's own, dark tooltips, the dark GTK
  theme on Linux, and the dark colours, icons and script editor schemes
  added to the IDE.

What you get instead:

- Windows: OpenXTalk Lite's dark mode, as in OpenXTalk Lite 1.15 (dark title
  bars and system colours, dark checkmarks and arrows). Its readability
  problems that 0.1.0 fixed (engraved disabled labels, light scrollbars)
  are back.
- macOS: OpenXTalk Lite's macOS engine work, new in OXT-Beyond: dark mode
  that follows the Mac, with buttons, menus, scrollbars, progress bars,
  sliders, tabs and group boxes drawn by AppKit; the `macSetIcon` command
  and function, which set a file's Finder icon; screen updates that no
  longer wait for the Mac to draw each one; and changes to how some
  controls behave on the Mac: a radio button with autoHilite turns off on
  a second click, a scrollbar is hidden when the content fits and the
  field wraps into the space, and button labels are drawn 2 pixels
  higher. Its developer commands `_internal dump stack` and
  `_internal build MacARM` are in the macOS IDE too.
- Every platform: `matchText`, `matchChunk` and `replaceText` follow the
  `caseSensitive` (false by default), as OpenXTalk Lite's shipped 1.15 engines
  do. LiveCode always matched case.
- Linux: light only, until OpenXTalk Lite's Linux 1.15 source is merged.

Kept: every fix that is not dark mode, among them the Windows snapshot
crash fix (in that dark mode code), the light colours OpenXTalk
Lite 1.15 had saved into some IDE stacks, the macOS freeze and crash
fixes, the dictionary fixes and the Linux packages.

None of this macOS work has been tried on a Mac by the people
working on OXT-Beyond yet, only built and tested in CI. Please report
what looks or works wrong.

#### 0.2.4-rc.5: LiveCode's Dictionary

OXT-Beyond 0.2.4-rc.5, a fifth test release, brings back LiveCode's
Dictionary as *Help > Dictionary*: every entry of the language, up to
the newest syntax, and the entries of the extensions and widgets that
OXT-Beyond installs (the tree view, header bar, calendar and pie chart
widgets among them), with its guides beside it. OpenXTalk Lite's
text dictionary is still there: choose it in *Preferences > Dictionary*
("Use Dictionary stack instead of a browser instance"). The first start
of 0.2.4-rc.5 switches *Help > Dictionary* to LiveCode's Dictionary
once, whichever one you used before.

- The dictionary, its guides and the text dictionary are made from
  their sources in every build, as LiveCode's were, instead of from
  copies kept by hand, so they say the same, and a fix to an entry
  reaches all three.
- The guides list each guide once (eight were listed twice), without
  LiveCode's build instructions and its 9.0 release notes.
- Linux: the dictionary and the guides open in the IDE, as on Windows
  and macOS; they opened in your web browser even where the browser
  widget works. The 64-bit ARM package, which has no browser widget,
  still opens them in your web browser.
- The dictionary names its languages xTalk Script and xTalk Builder,
  and five glossary entries that only the text dictionary had (MIDI,
  OpenXION, playSentence, soundFont, soundbank) are in both.

#### 0.2.4-rc.6: fixes from the inherited notes

OXT-Beyond 0.2.4-rc.6, a sixth test release, fixes bugs that FIXME and
TODO notes in the code inherited from LiveCode pointed to (the notes
are listed in [LEGACY-TODO.md](LEGACY-TODO.md)):

- `play videoClip` with a URL, or with the clip's data, plays again; it
  always failed with "error writing videoClip".
- Linux: `toUpper`, `toLower` and `sort ... international` use your
  locale (from LC_ALL, LC_COLLATE or LANG), as on Windows and macOS;
  they always used US English.
- Linux: `ask file` and `answer file` honor `with filter`, written as on
  Windows. `*.jpg` also finds `PHOTO.JPG`, and `*.*` shows every file.
- macOS: a player sizes its movie from the video track as the track is
  meant to be shown, so a portrait phone video is portrait.
- Windows: `open process` no longer stops checking the other processes
  when one that has ended still has output to read.
- `messageDigest` with a type it doesn't know is an error that names
  that type.
- revPDFPrinter draws quadratic curves, and a print that fails or is
  cancelled no longer leaves a partial PDF behind.
- Widgets and libraries: the canvas takes its documented fill rule
  "non-zero" (only "non zero" worked); file saves from xTalk Builder
  work across drives on Windows and report errors on macOS and Linux;
  comparing numbers no longer overflows.
- Windows: the installer removes an older version's dictionary data
  before it installs, so an update shows no stale entries.

The standalone runtimes for the other platforms in each package are
built again for this release, so standalones for Windows and Linux get
these fixes too.

#### 0.2.4-rc.7: more engine and library fixes

OXT-Beyond 0.2.4-rc.7, a seventh test release, fixes more bugs found in
the code inherited from LiveCode. Two of them change what existing
scripts see, so they come first:

- `try`: an error in the `catch` part, or in the `finally` part, is
  thrown to the caller instead of being dropped, and `finally` still
  runs after an error in `catch`. A script with a failing statement in
  a `catch` part used to carry on silently and will now report the
  error. A `try` whose try part is empty still runs `finally`, and
  `exit`, `return`, `pass`, `exit repeat` and `next repeat` inside
  `finally` work; they were ignored.
- macOS and Linux: serial ports (`open driver`) are set to raw mode, so
  data arrives as the device sends it. Scripts that relied on the old
  CR to LF translation will see the raw bytes. Data bits other than 8
  and even parity after an odd setting work, Linux ports can receive,
  and a port that can't take its settings fails to open.
- `repeat for each element` over a numbered array visits every element
  (keys like 1, 2.5 and 3 no longer pass for a list), and `repeat for
  each key` over a list goes in number order. `repeat for each line`
  (or item, word...) over empty text leaves the loop variable as it was.
- `intersect` with a threshold counts pixels exactly at the threshold,
  so "opaque pixels" finds hits against a solid object, and the answer
  no longer depends on the order of the two objects.
- Multipart form posts (`libURLMultipartFormData`) pass the strict
  checks of web servers that use the OWASP rules: the boundary is no
  longer quoted, and file parts carry no Content-Transfer-Encoding
  header.
- The httpd library reads large POSTs in full, answers "Expect:
  100-continue", adds no stray bytes, and sends a 500 when the request
  handler fails.
- Linux: file, folder and colour dialogs are in your language, numbers
  always use "." whatever your locale, and `startUpIconic` opens the
  stack minimised.
- Windows: while you compose Chinese, Japanese or Korean text, the
  caret and the candidate window sit where they should, and two
  programs asking for `the tempName` at the same time get different
  names.
- Standalone builder: a copied file inside the stack's folder keeps its
  subfolders in the standalone.
- Widgets and libraries: `the local date` has the right UTC offset on
  Windows and Linux; a foreign library that fails to load is named,
  with the reason; `execute script` says what went wrong; file saves on
  Windows check the write; the log of 0 throws a domain error; and a
  handler that couldn't be bound throws instead of crashing.

The standalone runtimes for the other platforms in each package are
built again for this release, so standalones for Windows and Linux get
these fixes too.

OXT-Beyond 0.2.5 is what its five release candidates, 0.2.5-rc.1 to
0.2.5-rc.5, were, with the xTalk Suite's documentation comments taken
from the members' latest commits
([#98](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/pull/98));
nothing in the engine changed after 0.2.5-rc.2. What each of them
changed follows, in order.

#### 0.2.5-rc.1: newer XML and zip libraries

OXT-Beyond 0.2.5-rc.1, a test release, replaces the libraries under
revXML and revZip, which had published vulnerabilities: libxml2 2.9.4
(2016) with 2.15.4, libxslt 1.1.28 (2012) with 1.1.45, and revZip's
libzip 0.8 (about 2008) with 1.12. Old stacks and old revXML and revZip
scripts are meant to work as they did. Each script was run on 0.2.4's
engine with the old and the new externals and the results compared:
about 1,800 scripts in all, covering every revXML, XSLT and revZip call,
the IDE's own uses (extension manifests, XML-RPC, the drawing library's
SVGs, the mobile and HTML5 builders) and every stack in the repository.

- Kept as in 0.2.4: accented text in a document that declares no
  encoding, `&nbsp;` and other undefined entities in a recovered
  document, adjacent CDATA sections, SAX text in one `revStartXMLData`
  message, http:// and ftp:// URLs in `revXMLCreateTreeFromFile`, the
  XSLT file functions and `document()`, the partial result of a
  transform that stops, XSLT recursion depth, and revZip's progress
  messages and cancel.
- Crashes and memory errors of 0.2.4 are gone, among them a stylesheet
  made from a tree freeing that tree, `revXMLAppend` with a UTF-16
  fragment, XPath results longer than revXML's buffer, extracting a
  replaced item, and changing an archive from its own progress handler
  (now "ziperr,archive busy").
- Differences a script can still see: error messages name the first
  error in a document, not the last; documents nested more than 2048
  deep and entity bombs are refused; encodings 0.2.4 did not know
  (windows-1252 and others) now parse; `revXMLText` writes well-formed
  XML where 0.2.4 dropped text or wrote raw control characters; and
  revZip reads names not marked UTF-8 as code page 437, records Unix
  file permissions in new items, and opens Zip64 archives. Pull request
  [#81](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/pull/81)
  lists every difference.

Regular expressions (`matchText`, `matchChunk`, `replaceText`) match
case again, whatever the `caseSensitive`, as in LiveCode and as the
dictionary says (see [The engine](#the-engine)); `(?i)` at the start
of a pattern ignores case. From 0.2.4-rc.4 to 0.2.4 they followed the
`caseSensitive`.

The standalone runtimes for the other platforms in each package are
built again for this release, so standalones for Windows and Linux get
these changes too.

#### 0.2.5-rc.2: export crashes fixed, and the xTalk Assistant

OXT-Beyond 0.2.5-rc.2, a test release, has everything in 0.2.5-rc.1
and:

- `export` without "snapshot" of an object that is not an image, such
  as `export group "Logo" to file "logo.png" as PNG`, no longer crashes
  the engine (a group, graphic or button) or hangs it (a card). It
  exports nothing, leaves the variable or file as it was, and sets
  `the result` to "export: selected object is not an image". To make a
  picture of a group, use `export snapshot from group ...`. Exporting
  an image, the selected image, a snapshot, or a widget to an array
  works as before.
- `export snapshot` and `import snapshot` of an object whose picture
  would be over 4 GiB (about 32,000 pixels square, counting every
  control of a group), or for which there is not enough memory, throw
  "snapshot: the image is too big to make" instead of crashing.
- The **xTalk Assistant**, a plugin under *Development > Plugins*, is
  new and **off by default**: until you turn it on, it adds only its
  menu item and connects to nothing. It is a window in which you ask an
  AI model of your choice, from Anthropic or OpenAI (or a service or
  local server with OpenAI's API, such as Ollama), for help with a
  script, with your own API key. It can send the script open in the
  Script Editor with your question, and its Insert button puts the code
  of an answer at the caret in the Script Editor as one step that Undo
  takes out again. It never changes a script or an object by itself.
  The key you type is kept in memory until you quit, forget it or turn
  the assistant off, never in the preferences, a stack or a log;
  without one, `ANTHROPIC_API_KEY` or `OPENAI_API_KEY` from the
  environment is used. Setting the environment variable
  `OXTBEYOND_XTALK_ASSISTANT` to `off` keeps it off, for example on a
  classroom's computers.

Old stacks are meant to work as they did; these are the differences a
script can see. A field exported without "snapshot" exported nothing
before too, and now also sets `the result`. And every `export` now
starts with an empty `the result`: a script that, after an export,
reads `the result` of a command it ran before the export now finds it
empty. The other changes affect only commands that used to crash.

The standalone runtimes for the other platforms in each package are
built again for this release, so standalones for Windows and Linux get
these fixes too.

#### 0.2.5-rc.3: the xTalk Assistant's window opens

OXT-Beyond 0.2.5-rc.3, a test release, has everything in 0.2.5-rc.2
and fixes the xTalk Assistant, which in rc.2 seemed to do nothing when
it was turned on:

- Pressing **Turn On** under *Development > Plugins > xTalk Assistant*
  now asks for your API key when there is none, then shows the
  assistant's window in the middle of the screen. In rc.2 the window
  was made but stayed hidden, so there was nowhere to type the key. If
  you have set a base URL of your own (a local server, which may need
  no key), it does not ask, just as sending a question does not.
- Choosing the menu item again shows the window where you left it.
  While there is no key, the window's status line says where to set
  one: *More > Set API Key...*.

Only the plugin changed, and it is still off until you turn it on, so
no script or stack sees a difference from 0.2.5-rc.2. The engine and the
standalone runtimes are those of 0.2.5-rc.2.

#### 0.2.5-rc.4: the xTalk Assistant builds, runs and debugs

OXT-Beyond 0.2.5-rc.4, a test release, has everything in 0.2.5-rc.3
and a much more capable xTalk Assistant, still off until you turn it
on:

- **Your key works when you paste it.** In rc.3 the key was asked for
  in a dialog that keeps only keys typed one by one, so a pasted key
  came back empty and the assistant said there was no key. Now
  **More > Settings...** (which **Turn On** opens when there is no key)
  has every setting in one dialog: the provider, the API key, a base
  URL for a local server, the model, the longest answer, how long to
  wait for one, and what the model may do. **Get Models** lists the
  provider's models and says at once whether the key works. The
  current models are offered before that, and one is chosen for you.
- **Answers it has checked.** The model gets a guide to xTalk Script
  on OXT-Beyond, and every block of xTalk code in its answer is
  compiled before you read it; one that does not compile goes back to
  the model to correct (up to 5 times, which you can change). The
  model can look things up in the Dictionary, check its code, and read
  your stack and the last error you hit (it asks before it reads a
  stack).
- **It builds, runs and debugs, when you say yes.** Ask for what you
  want ("add a field and a button that counts") rather than for code
  to paste: the model can make the changes in your stack, run code to
  try them (in a hidden stack made for the run, or on your stack after
  a copy of it is saved), and read a script paused at a breakpoint.
  Each change and each run is shown in a bar in the assistant's window
  first and happens only when you press **Apply** or **Run** (or allow
  runs for the session); code that reaches files, the network or other
  programs is asked about every time. **Undo**, after each change in
  the conversation, takes it back exactly, and **More > Undo All
  Changes...** takes back everything. Control-period (Command-period
  on a Mac) stops a run that does not end. A switch in Settings turns
  changing and running off.
- **Notes it remembers.** Notes about you and about the stack you work
  on go with every question. The model may suggest one, which is kept
  only when you press **Remember**; **More > Memory...** shows and
  edits them. They are kept in `xTalk Assistant Memory.txt` in the
  preferences folder.
- **A new look.** The window, Settings and Memory look like the xTalk
  Suite's demos, with a status pill that says when the assistant is
  working or needs you.

Only the plugin changed, and it is still off until you turn it on, so
no script or stack sees a difference from 0.2.5-rc.3. Once it is on, it
changes a stack or runs code only after you say yes. Each question now
sends the guide too, and may make more than one request (while the
model corrects its code or uses a tool), each costing what a question
does. The engine and the standalone runtimes are those of 0.2.5-rc.2.

#### 0.2.5-rc.5: the xTalk Suite in both dictionaries

OXT-Beyond 0.2.5-rc.5, a test release, has everything in 0.2.5-rc.4,
and:

- **The xTalk Suite's extensions are in both dictionaries.** Every
  public handler of the 15 libraries that the
  [xTalk Suite extensions](#xtalk-suite-extensions) bring, 1162 in all,
  has an entry in LiveCode's Dictionary and in the text dictionary
  (*Preferences > Dictionary*), as the other built-in extensions have:
  its summary, syntax, parameters, what it returns, an example and a
  description, with links to related entries. Each library has an
  entry of its own as well. The documentation was added in the members'
  repositories, and OXT-Beyond now takes the commits that have it.
- **The xTalk Assistant keeps you posted.** From Send until the answer,
  a row under the conversation says what the assistant is doing
  ("Waiting for the model", "Reading the stack", "Checking that the
  code compiles", "Waiting for your answer, below") beside a turning
  spinner and a clock. The pill says **Thinking**, **Working** or
  **Needs you**, Escape stops it as Stop does, and each answer ends with
  what it took: the time, the requests and the tokens.
- **Answers are laid out.** Headings, lists, quotes, bold, italics,
  inline code and links show as such, and each block of code is a card
  headed with its language, with **Copy**, and **Insert** for xTalk. A
  link opens in your browser. Before the first question, the window
  says what the assistant can do and offers four questions to start
  with.
- **New stacks it can look at and save.** Asked for an app, a tool or a
  game, the model makes a new stack, moved beside the assistant's
  window when it would open under it. Once you allow it to read a
  stack, it can look at a card (a picture of it, to check the layout it
  built), and it can save a stack, which it asks about every time. A new
  switch in Settings, **Let the model see pictures of your cards**,
  turns the pictures off. The *More* menu has **Explain the Open
  Script** and **Copy the Conversation**, and the window and the model
  call the language xTalk Script.
- **Answers no longer come back blank.** Anthropic's models think before
  they answer, and the thinking counts toward how long an answer may be,
  so a question that builds something could use all of the 4096 tokens
  0.2.5-rc.4 asked for and come back empty. The assistant now asks
  Anthropic for 16000 tokens when the Settings give no limit. An answer
  cut off before it says anything, or while it writes a call to a tool,
  is asked for again with more room, up to 32000 tokens; otherwise an
  answer cut off at the limit ends with a note that says why. A call cut
  off at the limit is never carried out, an answer stopped on safety
  grounds says so, and a request waits at least ten minutes for an
  answer when the Settings do not say (it was three). A limit set in the
  Settings is what each answer is asked for first, and a wait set there
  is used as before. The conversation's colours show, which they never
  did.
- **Dictionary lookups find the built-in entries again.** The Script
  Editor's lookups and the xTalk Assistant's could find no entry for
  `put`, `menuPick`, `menubar` and the rest: every build of one engine
  version shares one documentation cache, and one first made by a build
  without the Dictionary's database kept only the extensions' entries.
  The cache now notes which copy of that database it holds, and when it
  changes, the first lookup brings the built-in entries up to date and
  keeps the extensions'. The Dictionary window, which reads its own
  files, was not affected.
- **A fix in the Preferences.** The *Automatic Updates* card no longer
  stops with an error when the window moves to another card right after
  showing it (CI's screenshot tour did that on an Intel Mac).

The suite's extensions changed only in their comments, except the
Box2Dxt Kit, which brings the fixes made for Box2Dxt's platformer game.
Two of them change what existing calls do:

- After a saved stack reopens, `b2kSound`, `b2kSoundLoop` and
  `b2kSoundIsLoaded` use the `b2ksnd_` audio clip saved in the stack,
  where before the sound counted as not made yet.
- With `b2kSheetPersist` on, `b2kSheetLoadAtlas` reuses the regions
  saved with the sheet's image instead of reading the atlas's XML
  again, and saves them in two new custom properties of the image,
  `uB2kAtlasXml` and `uB2kAtlasRows`.

The Kit also sweeps a previous session's leftover sprite controls off
the card in one pass when it tears down, with the same result, and has
three new handlers (`b2kSoundClip`, `b2kSheetAdoptAtlas` and
`b2kSheetAtlasRows`). The suite has tested these changes headlessly;
they have not yet run on an engine. The xTalk Assistant is still off
until you turn it on, so with it off nothing else differs from
0.2.5-rc.4. Once it is on, it sends a picture of a card only after you
allow it to read that stack, and saves a stack only when you press
**Save**; a question may cost more than in 0.2.5-rc.4, since an answer
may be longer and one that is cut off may be asked for again. The
Preferences fix changes only the Preferences window, and the Dictionary
fix only the IDE's documentation cache. The engine and the standalone
runtimes are those of 0.2.5-rc.2.

Known problem: in 51 of the new entries a line of the description is
read as a separate part, because it starts with one word and a colon.
The library entry of NostrXT's relay client stops at "Call nxrShutdown
from", without its last paragraph: the library handles the engine's
`socketError`, `socketClosed` and `socketTimeout` messages, and a stack
script that handles them too must pass the ones that are not its own,
or another library will hang. `dcCreateChannel` shows its last sentence
as a return value named "It", and in the other 49 a word runs into the
next one after a colon (for example "automatic:creating"). The fix is
in the xTalk Suite (its pull request 158) and comes with the next
release.

OXT-Beyond 0.2.6 is what its six release candidates, 0.2.6-rc.1 to
0.2.6-rc.6, were; nothing in the program changed after 0.2.6-rc.6.
What each of them changed follows.

#### 0.2.6-rc.1: the xTalk MCP Bridge

OXT-Beyond 0.2.6-rc.1, a test release, has everything in 0.2.5 and the
**xTalk MCP Bridge**, a plugin under *Development > Plugins*, new and
**off by default**: until you turn it on, it adds only its menu item
and opens nothing. It lets Claude, in the Claude desktop app or Claude
Code and signed in with your own Claude plan (no API key), read the
stacks open in the IDE and build in them: make cards, controls and
scripts, run code, look at a card, check a script, save, and undo what
it did. Anthropic lets no other program sign in to a Claude account,
so the IDE does not call Claude itself: Claude's app runs a small MCP
server (`server.js`, which needs Node.js) that passes each step to the
IDE over a connection only your own computer can reach, with a key the
IDE writes to `~/.oxt-beyond/mcp-bridge.json` when the bridge is on.
Its menu item's **Claude Setup...** saves a desktop extension for the
Claude desktop app, or copies the command that adds it to Claude Code.
Claude's app asks you before each step; the IDE asks too before what
cannot be undone (code that reaches files, the network or other
programs, saving a stack, and undoing over your own edits). Setting the
environment variable `OXTBEYOND_MCP_BRIDGE` to `off` keeps it off.
The bridge uses the xTalk Assistant's tools without turning the
assistant on, and the two share one list of changes for undo.

Nothing else changes: with the bridge off, no script or stack sees a
difference from 0.2.5. It has been tested on Linux, the IDE's side
against 0.2.5-rc.5's engine and the server against a stand-in; it has
not yet been tried with the Claude desktop app, or on Windows or macOS.
The engine and the standalone runtimes are those of 0.2.5-rc.2.

#### 0.2.6-rc.6: the Web pane's page settings

OXT-Beyond 0.2.6-rc.6, a test release, has everything in 0.2.6-rc.5,
whose release was withdrawn: its Standalone Settings still sent you to
Webtalk, a separate project, for web standalones, and on Linux, **Test**
could freeze the IDE. The **Web** pane of the Standalone Settings now
builds an HTML5 standalone: tick **Build for HTML5**, and set the page's
**Title**, its **Icon** (an image that the browser shows in its tab and
bookmarks), its **Background** colour and the **Position** of the main
stack in the page. A stack without these settings gets the same page
as in 0.2.6-rc.5. The guide *Deploying Your Application* describes
them.

On Linux, **Development > Test** with a browser as the Test Target no
longer holds the IDE until that browser quits, so the page loads, and
the Test Target menu lists Chromium and Microsoft Edge when they are
installed, and only the browsers that are. Also on Linux, a period
typed while a handler runs, or into a file dialog that it opened, no
longer stops the handler; Control-period or Control-Break does, as the
dictionary says and as on Windows. That is the one change a script can
see. Pull request
[#109](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/pull/109)
lists every difference from 0.2.6-rc.5.

#### 0.2.6-rc.5: web standalones

OXT-Beyond 0.2.6-rc.5, a test release, makes HTML5 standalones work.
The IDE builds a stack into a web page that runs in a current browser
from any web server: tick **Build for HTML5** in the Standalone
Settings, and **Test** serves it from your own computer and opens it in
your browser. Its engine is the standalone engine built from this
repository into WebAssembly with a current Emscripten, and every
package carries it. LiveCode's last HTML5 engine could not `wait` in
most handlers and had no dialogs, sound, player, browser widget,
externals, `encrypt`, printing or drag and drop; this one has them all,
each in the browser's own way:

- `wait` works everywhere but in a handler that the page's JavaScript
  calls. `answer`, `ask`, `ask password` and `answer color` show
  dialogs in the page, `answer file` shows the browser's file picker,
  and a file written to `/downloads` (where `ask file` puts it) reaches
  you as a download.
- URLs, the mouse, touch and a touch screen's keyboard, drag and drop,
  sound, the player, the browser widget, printing (to the browser's
  print dialog or to a PDF), snapshots of the screen, `encrypt`,
  revXML, revZip, revDB with SQLite and revSpeech work.
- Stacks other than the main stack open in windows with title bars,
  which the user moves, resizes and closes; modal dialogs, palettes,
  `blendLevel` and `ignoreMouseEvents` work as on the desktop.
- Controls are drawn in the "Windows 95" look with Windows' light
  colours, not LiveCode's old Motif look, and `start using font file`
  loads fonts.

What a browser does not let a page do (sockets, `shell()` and other
programs, other externals, dragging out of the page) fails as it does
on a desktop that cannot do it, and windows cannot be minimized or
maximized. The guide *Deploying Your Application* says what works and
how, and pull request
[#108](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/pull/108)
lists what differs from LiveCode 9.6.3's HTML5 engine. Each package's
automatic tests build an HTML5 standalone and check it in Chromium;
it has not yet been tried in Firefox, Safari or a phone's browser.

On the desktop, one change can be seen by a script, and it is a crash
fix: `do ... in widget`, `go back in widget`, `go forward in widget`
and `launch url ... in widget` crashed the engine for a widget whose
extension is not loaded, and now do nothing, as the widget's other
actions already did. Apart from HTML5 standalones and that fix,
nothing differs from 0.2.6-rc.4.

#### 0.2.6-rc.4: HyperCard import, a quick start on Windows and plugins

OXT-Beyond 0.2.6-rc.4 fixes two things, and changes nothing an existing
script sees:

- Importing a HyperCard stack no longer crashes the engine. Cards come
  in HyperCard's order with their backgrounds, pictures, icons, cursors,
  sounds and styled text, from HyperCard 1 and 2 stacks and from
  MacBinary and BinHex files; a file that is not a HyperCard stack gives
  the same error as before.
- Windows: the installer dates the files it installs correctly. West of
  UTC they were dated hours in the future (four in New York), and until
  the clock caught up the IDE rebuilt its whole dictionary at every
  launch: it stopped answering for about 20 seconds after it had
  started, which Windows reported as a hang. Every Windows release
  before this one did it for the first hours after it was installed.

It also brings the xTalk Assistant and the xTalk MCP Bridge to other
xTalks' IDEs (LiveCode Community 9, HyperXTalk and OpenXTalk): each
release now carries both as extension packages
(`OXT-Beyond-<version>-xtalk-assistant-plugin.lce` and
`OXT-Beyond-<version>-mcp-bridge-plugin.lce`), which that IDE's
Extension Manager installs into Development > Plugins (see
[tools/plugins](tools/plugins/README.md)). They are experimental:
checked as the Extension Manager checks a package, but not yet tried in
those IDEs. In another IDE the bridge has its own server in Claude
(`livecode`, `hyperxtalk` or `openxtalk`), so it and OXT-Beyond can
both be bridged on one computer. OXT-Beyond's built-in copies work as
before. Nothing else differs from 0.2.6-rc.3.

An earlier 0.2.6-rc.4, published on 14 October and withdrawn the same
evening, also kept the Linux clipboard after quitting and tidied old
notes; those changes are not in this one.

#### 0.2.6-rc.3: setting up the Claude desktop app

OXT-Beyond 0.2.6-rc.3 makes the bridge easier to add to the Claude
desktop app. **Claude Setup...** has a new button, **Add to Claude
Desktop**, which adds OXT-Beyond to Claude's settings file
(`claude_desktop_config.json`) after asking, keeps every other setting
in it, and saves a copy of the file beside it; that way needs Node.js.
The desktop extension still needs nothing installed: the dialogs now
say to install it from Claude's *Settings > Extensions > Advanced
settings > Install Extension...*, since opening the saved file does
nothing where the system does not know it is Claude's (on Windows, as
0.2.6-rc.2's testing found). Nothing else differs from 0.2.6-rc.2.

#### 0.2.6-rc.2: the bridge asks before every run

OXT-Beyond 0.2.6-rc.2 fixes what a review of 0.2.6-rc.1's bridge found.
The IDE now asks you before it runs **any** code Claude sends, and
shows you the code: rc.1 asked only when a scan saw a risk, and that
scan missed some ways of reaching the shell or files. Claude can read
a long script in numbered parts and change one handler or a few lines
of it (new tools `read_script` and `edit_script`), where before it saw
only the first 24,000 characters and had to send the whole script
back. The bridge's file names the IDE that wrote it and only you can
read it; quitting the IDE deletes it, and an IDE deletes only its own,
so a second IDE no longer breaks the first one's bridge. The server in
the desktop extension says so when the file was left by an IDE that
has quit, when the IDE is busy with an earlier request, and when the
extension is older than the IDE (set Claude up again from
**Claude Setup...** after updating).

Claude has more to work with too. It can ask what you have in front
of you (what is selected, the script open in the Script Editor and the
line the caret is on, the last error the IDE showed you), search every
script of a stack for a handler or a word, read several cards or
controls at once (with only the properties a new one would not have,
and the values of custom properties), and look at a card with each
control's id written on it. The Dictionary suggests the nearest
entries for a name it does not have, a misspelt property is answered
with the nearest ones, and a run of code on a stack that changes
nothing keeps no checkpoint. Claude reads a guide of its own, which
leaves out what only the assistant's window has.

The xTalk Assistant changes in small ways: its script check puts each
problem on its own line, a misspelt property is answered with the
nearest names, a run on a stack that changes nothing has nothing to
undo, and the folders where it keeps copies of stacks before changing
them are readable by you alone. The Script Editor can tell the bridge
the line its caret was on. With the bridge off, nothing else differs
from 0.2.6-rc.1.

#### 0.2.10: a secure connection fix, faster scripts and Core downloads

OXT-Beyond 0.2.10 follows 0.2.9 by two weeks and holds some ninety
changes. The first fix below is a reason for everyone to update. Thank
you to everyone on the OpenXTalk forums who said what went wrong, and
what was missing.

##### Secure connections and OXT-Beyond Server

- **A certificate made for another host was accepted** when it had no
  common name, and many have none. Whoever sat between you and a server
  could answer in its place with such a certificate. `open secure
  socket`, `secure socket` and https URLs now compare every name with
  the host's, on Windows, macOS and Linux. Up to 0.2.9 they did not
  (#817).
- **OXT-Beyond Server with Apache: change one line of your set-up.** With
  the set-up that the zip's README.txt gave up to 0.2.9, a visitor could
  read any file under the site through the engine's own address, also
  one that a password or a rule keeps out. In the lines for the engine's
  folder, write `Require env REDIRECT_STATUS` where they say `Require
  all granted`, and restart Apache (#731).
- **Two requests of one session at the same time** no longer wait for
  each other until the web server ends one, and what a page puts into
  `$_SESSION` is no longer lost (#720, #725).
- **OXT-Beyond Server runs on more hosts.** The Linux zips start on glibc
  2.28, which most shared web hosts have; a page runs under IIS, which
  gives no DOCUMENT_ROOT; and more than 48 KB sent to a page arrives
  whole on Windows (#794). A Mac server no longer crashes when a page
  opens a MySQL database (neville) (#760). The engine is now called
  `oxt-beyond-server`; the zips have it under its old name too, so a
  site set up for that name runs as it is (#755).

##### Crashes and hangs

- **Damaged files.** A damaged BMP, XBM, XPM, XWD, PBM, PGM, PPM or EPS
  picture is refused, or is black where its file holds nothing (#766,
  #808, #816, #818). A damaged stack file with no card opens with one
  (#758), and a HyperCard stack with a damaged palette is imported
  (#787).
- **Scripts.** `union`, `intersect` and `difference` on a name that is no
  variable give an error (neville) (#747); `the foundLine` of a field
  whose stack was never opened is empty (#771); `put` into a byte of a
  word works in 32-bit standalones (#745); and `byteOffset`, and drawing
  with enormous numbers, stay inside their memory (#794).
- **Print to PDF** reads no further than the end of a font or a JPEG, so
  a damaged one, and on Windows and macOS some whole fonts too, can no
  longer end the app (#794).
- **The browser widget** no longer ends the app now and then on Windows,
  as when the Dictionary opened. There and on Linux each question to a
  page gets its own answer, and one to a page that goes away no longer
  waits for good (#822).
- **MySQL works as it did before 0.2.8.** A server that never answers no
  longer hangs the engine, a slow query on Linux and macOS has a minute to
  answer again, not 20 seconds, and a connection that the server closed
  says "MySQL server has gone away" (#823).

##### Faster

- **Scripts.** Local variables, arithmetic, loops, conditions and handler
  calls cost less: a pass of an empty `repeat with` takes about a fifth
  of the work it took. Results are the same, and the environment
  variable `OXT_FAST_PATHS`, set to 0 before the engine starts, turns
  the new paths off, to compare (#797, #810).
- **Text and arrays.** Finding a line, an item or a column in text with
  any character outside the native set is many times faster (from
  HyperXTalk) (#744). `put ... after` an element of an array adds to it
  where it is, so 32 MB built in 1,024 pieces takes 43 milliseconds, not
  6.5 seconds, and an object's properties are read and set in about a
  third less time (#749).
- **Background Workers.** 20,000 calls made at once are answered in under
  2 seconds, not 38 (#749).
- **Pictures a script makes.** With the new `paintCompression` "none", a
  640 x 480 image with transparency takes its imageData in about 1
  millisecond, not 34 (#795).

##### The language

- **Constants can be worked out.** `constant kLine = "a" & return & "b"`
  and `constant kTwice = kSum * 2` compile (bwmilby's idea) (#798).
- **Text of several lines.** Three quotes (`"""`) at the end of a line
  open a text that runs to the next line that starts with three quotes.
  Quotes and comments in it are text, and the Script Editor colours it
  as text (bwmilby's idea) (#798).
- **An emoji is one character.** A family, a rainbow flag and each flag
  of a row are one char each, as browsers count them. `set the
  legacyCharBreaks to true` has the old count back (neville) (#746).
- **Bytes of text with emoji and accents.** `byte 1 of char 2 of tText`
  is a byte of that char, and `put` into a byte of such text, or
  `delete` of one, changes the char it stands for (neville) (#742, #745,
  #746).
- **An error inside a sort's function is reported.** It was empty, so a
  `try` had nothing to show (neville) (#752, #753).
- **`specialFolderPath("downloads")`** is your Downloads folder on
  Windows, macOS and Linux (TerryL) (#777).
- **A dialog's text size.** `the dialogTextSize` of stack "Answer Dialog"
  or "Ask Dialog", and for the IDE's own dialogs Preferences >
  Appearance, enlarge the words, the field and the buttons (LittleNemo,
  richmond62) (#756, #757).
- **XML from strangers.** `revXMLSetMaxEntityAmplification` limits how
  much a document's entities may grow (#720).

##### Downloads and extensions

- **Core downloads.** Beside each full download is a small one: the whole
  IDE without the standalone runtimes for other platforms and without
  the xTalk Suite's extensions. The Windows installer is about 210 MB
  instead of 700, the Mac's disk image 140 instead of 900, and the Linux
  package 200 instead of 720. **Tools > Components...** adds what you
  want of the rest, and a stack that needs an extension you do not have
  offers to install it (see
  [Core downloads and components](#core-downloads-and-components))
  (#796).
- **Four more xTalk Suite extensions built in:** mailxt (email over SMTP
  and IMAP), duckdbxt (SQL over CSV, Parquet and JSON files), mssqlxt
  (Microsoft SQL Server) and ocrxt (text read from pictures) (#796,
  #814).
- **CoinXT checks its own work**, so a key or a signature that a browser
  or a processor gets wrong is made again or refused, and never reaches
  a script (#813, #815).
- **A USB drive will do.** The Linux package runs from a drive formatted
  exFAT or FAT (LittleNemo) (#799).
- **Every download carries the licence** of each part in it. The Stack
  Player has a page with them all (#819).

##### The IDE

- **The Project Browser** can open when OXT-Beyond starts, and hides the
  stacks you do not want in its list (LittleNemo) (#737).
- **The Script Editor.** Command-Option-Return (Control-Alt-Return on
  Windows and Linux) applies the script, saves its stack and closes the
  tab (micmac) (#748). "Order-of-appearance" lists handlers as they
  appear in the script (bwmilby) (#761), in a list wide enough for their
  names (#765). Cut and Copy work on one selected character (#789).
- **An external editor** gets a .livecodescript file, Done asks before it
  overwrites what you changed in the Script Editor since, and Discard
  ends an edit without applying it (bwmilby) (#776).
- **As in LiveCode Community again,** where OpenXTalk Lite had changed it:
  Save As offers a 7.0 stack its own format first and keeps a name that
  ends in .livecode, Use Owner's Color leaves a control's background
  alone, palettes float above other windows after you switch away and
  back, resizing a stack that does not use the Geometry Manager adds
  nothing to it, and a Mac app with an accented name can be signed
  (#763).
- **Minimizing** the IDE hides its palettes, and restoring it brings
  every window back, on a Mac and a Raspberry Pi too; on a Mac, a menu
  item chosen while it is minimized restores it first (LittleNemo,
  bwmilby) (#773, #775, #784).
- **The dictionaries.** The Quick Dictionary finds entries again with its
  Script and Builder filters (LittleNemo) (#770), and the Dictionary
  opens where you left it on a slow computer too (#743, #771, #779,
  #783).
- **Standalone Settings** lists a stack file that is not there, so that
  you can remove it (Skids) (#777, #779).
- **Tooltips**, your stacks' too, open just below the pointer, which
  covered their first line (LittleNemo) (#727).
- **Copying a triple-clicked line** that was extended with Shift gives
  the whole text, where it came out empty (#801).
- **On a dark Mac,** a field without a border has the colour that it has
  with one, as in LiveCode Community (neville) (#821).
- **Gone:** RevOnline, the old stack-sharing service, and the activation
  and trial code that no Community engine used (#728).

##### Linux and the Raspberry Pi

- **The Xfce desktop.** The IDE no longer hangs when the Property
  Inspector or the Script Editor opens beside the Tools palette, and what
  you type after a click into your stack goes into your stack (#824).
- **Raspberry Pi OS's desktop (labwc).** The Property Inspector has its
  title bar (LittleNemo) (#781), and palettes stay in front of your
  stack (#800, #803).
- **Opening a folder or a document a second time** opens it, while the
  first one's window is still open too (LittleNemo) (#757).
- **The Inspector keeps its height** as you go from tab to tab
  (LittleNemo) (#756), and the Project Browser and the Standalone
  Settings follow a dark GTK theme (#779).
- **Windows that moved or vanished.** Dragging a file dialog no longer
  drags the menu bar on GNOME (#782), the menu bar docks again when you
  turn its window off (#786), and the Tools palette no longer vanishes
  for a moment at the first menu you open on Ubuntu, Xubuntu, Xfce and
  IceWM (#790) (bwmilby).

##### The web and Android

- **The xTalk Suite Showcase**, in the Stack Player, has a live demo of
  every xTalk Suite extension that runs in a browser, with the xTalk
  that drives it (#762).
- **The web IDE.** File > Download Stack To... asks where a stack goes
  (jacque) (#737), File > Download File gives you a file that a script
  wrote, and a script can be stepped through without function keys, as
  on a Chromebook (#802).
- **In a browser**, italic text is slanted in a font that has no italic
  (jacque) (#756), and `answer folder` waits for Chrome's question about
  the upload (Simon) (#751).
- **Android.** A page in a browser control can choose a file, use the
  camera and download (#738, #739), and a request to a server in the
  same app no longer stands still (#785). Text on Android and the web is
  shaped by a current HarfBuzz (#724).

##### What a script or a user could see differently from 0.2.9

- **Secure sockets and https URLs** opened with verification refuse a
  certificate whose names are all of other hosts ("application
  verification failure"). They accept one made for the IP address that
  the socket is opened to, and a host's name in capitals (#817).
- **Char counts and positions** change in text with emoji sequences or
  several flags in a row, and nowhere else; `the legacyCharBreaks`
  brings the old ones back (#746).
- **Bytes** read from, put into or deleted from a chunk of text with
  characters outside the native set are that chunk's (#742, #746), and a
  byte of `the last word` or `the middle item` is in that word or item
  (#745). Native text by number, and data, are as they were.
- **The effective textFont of a chunk** with a font of its own is that
  font, not the field's (#740).
- **Values that were empty:** the error of a sort whose function fails
  (#752), `specialFolderPath("downloads")` on the desktop (#777), the
  name in `revLicenseInfo` at the very first start (#728), and on the
  Linux server `the result` after a `shell()` that ends with an exit
  code other than 0 (#744).
- **The selectedChunk** after a triple-click that is extended with Shift,
  or a drag back over its first line, is what is selected, and `copy`
  with nothing selected leaves the clipboard as it was (#801).
- **An Answer dialog** whose stack or card has a backColor keeps the
  foregroundColor that a script gave it, and an Ask dialog opens wholly
  on the screen (#756).
- **On Linux,** a second `launch document` or `launch url` opens where it
  did nothing, and xdg-open is not in `the openProcesses` (#757). Under
  labwc a palette is minimized with its stack (#800). Under Xfce the IDE's
  palettes can go behind the stack you click: they stayed above it, and
  took the keyboard from it (#824).
- **On a dark Mac,** a field with no border, and no colour of its own nor
  of its group, card or stack, is filled with the system's field colour,
  not with a fixed grey (#821).
- **The browser widget** on Windows and Linux x86-64: `the htmlText` asked
  for while another handler runs a script in the page is the page, not
  what that script gave. When the page goes away first, it is the new
  page's, or empty when the browser was closed (#822).
- **MySQL** on Linux and macOS refuses LOAD DATA LOCAL INFILE, as up to
  0.2.7. On Windows it works, as it always has (#823).
- **Pictures** that are damaged are refused or partly black, and with the
  `paintCompression` "png" or "jpeg" an image keeps its picture when the
  new one is too large for the format, where it went blank (#818).
- **Scripts that did not compile** may now, or name another line first,
  if they have three quotes at the end of a line or a constant with an
  expression (#798). Scripts that use either do not compile in earlier
  versions, nor in LiveCode Community.
- **In the IDE,** palettes, Save As and resizing behave as said above
  (#763), and in a Core install a build whose runtime is missing says so
  in its error (#796).
- **In a browser,** italic text is drawn slanted, as wide as before
  (#756). There and on Android, text that starts with a combining mark
  takes the font of its letter, and a few sequences that no language
  writes are shaped otherwise (#724).
- **New names:** the handlers of mailxt, which begin with `mail`, are
  below a stack's own in the message path (#796), and revXML has the two
  that set and give the entity limit (#720).

The licence of OXT-Beyond's own code has one more term, under section
7(b) of the GPLv3: whoever passes the program on keeps its notices and
the credit in the About window. It asks nothing of what you make with
OXT-Beyond (see [ADDITIONAL-TERMS.md](ADDITIONAL-TERMS.md)) (#769).

#### 0.2.9: the forum's fixes for 0.2.8

OXT-Beyond 0.2.9 is 0.2.8 with the faults reported since it came out
fixed. Thank you to everyone on the OpenXTalk forums who reported them.

- **OXT-Beyond Server: a stray `%` crashed the engine.** A request whose
  query, form or cookie held a `%` not followed by two hex digits
  (`?a=ab%zzz`) made the engine exit as soon as the page read `$_GET`,
  `$_POST` or `$_COOKIE`. Every value decodes as it did before (#713).
- **Strict Compilation Mode stays as you set it.** The box in
  Preferences > Script Editor was never saved, so the mode could not be
  turned on, or off where an older build had saved it on (bwmilby)
  (#719).
- **RevOnline left https unchecked.** The IDE's old stack-sharing
  library turned libURL's certificate checks off before each of its
  queries, which left them off for every later https request of the
  session. It no longer does (#713).
- **Linux: a window that is not resizable kept a core busy** when its
  stack's size was outside its own limits, under GNOME and Openbox. The
  Effects tab's popup was one; it also keeps its height now (#715).
- **macOS: check box and radio button labels** are level with their box
  again, 2 to 3 pixels lower than in 0.2.8 (#710).
- **macOS: Open With.** Finder offers OXT-Beyond for stacks saved
  as .livecode or .rev (OpenXTalkPaul) (#717).
- **Standalones with tsNet calls.** tsNet calls (curlxt) ticked alone in
  the Inclusions pane now bring curlxt with them, so tsNetPost works in
  the standalone as in the IDE (neville) (#709).
- **libURL: header lines given with CRLF** go out ending CR LF, not
  CR CR LF, which strict servers refused (neville) (#712).
- **Web IDE on a Chromebook:** a stack opened with File > Open Stack can
  be saved after a reload, Ctrl+S and the IDE's other shortcuts are the
  IDE's, the mouse works after a dialog, and a stalled load says so
  (jacque) (#711).
- **The Dictionary** says whose version an entry's Introduced is, so
  an old entry's "2.0" no longer reads as a version of OXT-Beyond
  (richmond62), and an IDE
  run from a clone loads the extensions in ide/Extensions (bwmilby)
  (#716).

Three new properties, each off until a script sets it, so stacks see
what they saw in 0.2.8:

- **`the textLineEndings`** ("lf", "crlf" or "cr") ends the lines of
  text written to files and processes that way on every platform (#714).
- **`the modifierRawKeys`** sends rawKeyDown and rawKeyUp on macOS when
  Shift, Control, Option, Command or Caps Lock is pressed alone, as
  Windows and Linux always have (#717).
- **`the sessionStrictMode`** (OXT-Beyond Server) has `start session`
  take a cookie's session id only for a session the server made (#713).

What a script or a user could see differently from 0.2.8, with none of
the new properties set: a server page given a stray `%` runs where it
crashed; the Strict Compilation box keeps its setting; https requests
after RevOnline has run check certificates; header lines given with
CRLF arrive ending in one CR LF; a check box's label sits 2 to 3 pixels
lower on a Mac; and the Dictionary's Introduced names whose version it
is.

#### 0.2.8: the stable release

OXT-Beyond 0.2.8 "Make It So" is the stable release of everything built
and fixed since 0.2.7. Five developer previews (0.2.8-dp.1 to
0.2.8-dp.4) and two release candidates came before it, and the notes of
each are below: all of it is in this release. Thank you to everyone on
the OpenXTalk forums who opened their own stacks in them and said what
broke.

Since 0.2.8-rc.2, from the forum's reports and requests:

- **A card's size and position could be typed into, to no effect.** In
  the Inspector a card's width, height and location are read-only (a
  card is as large as its stack), but only the first field of each was
  disabled: Location's "y" field and the arrows still took the mouse,
  and what was entered was thrown away. Every field and arrow of a
  read-only value is disabled now (#707).
- **The Dictionary opens where you left it.** It opens on the entry it
  showed last, keeps its History between runs, and lists the newest
  entry first (richmond62, bwmilby) (#707).
- **`scriptTextSize 18`** in the Message Box or a script sets the size
  of the text in every open Script Editor and keeps it, and the Script
  Editor's Edit menu has a Text Size submenu (OpenXTalkPaul) (#707).
- **The text size of a new stack** is yours to choose, in Preferences >
  Object Sizes. It stays 16 until you type another (micmac) (#707).
- **Several controls sized together.** With more than one control
  selected, drag a handle of one with the Command key down (Control on
  Windows and Linux) and the others follow; a control whose
  lockLocation is true keeps its size (micmac) (#707, #708).
- **Not fond of purple?** Preferences > Appearance has "Colour of Home
  and Learn": Blue, Teal, Green, Orange, Rose or Grey for Home, Learn,
  the Academy, the Release Notes and the windows in their look.
  "Default" is the purple (richmond62) (#707).
- **Linux: a crash after the engine has quit is reported every time**,
  and ends with a crash's status (#706).

What a script or a user could see differently from 0.2.8-rc.2: in the
IDE, `scriptTextSize 14` was no command and stopped a script with
"can't find handler", and now sets the size (a stack's own handler of
that name is still asked first, and the scriptTextSize property and
standalones are as they were); a handle dragged with Command or Control
held, with several controls selected, sized the one control and now
sizes them all; and the Dictionary opens on its last entry, not its
first page. Nothing else changes until a preference is set.

#### 0.2.8-rc.2: the release candidate of 0.2.8, with rc.1's Linux fault fixed

OXT-Beyond 0.2.8-rc.2 is 0.2.8-rc.1 with one fault fixed, and it takes
rc.1's place: 0.2.8-rc.1 was withdrawn hours after it came out. It adds
no features to 0.2.8-dp.4. Please open your own stacks in it and report
anything that works differently from 0.2.7. 0.2.7 "Make It So" stays
the stable release until 0.2.8 is released.

Fixed:

- **Linux: the engine could kill processes that were not its own**
  (0.2.8-rc.1 only). When a request to end (a SIGTERM, as a desktop
  sends a program when you log out) reached the engine while it was
  already quitting, the engine crashed, and the crash handler that
  0.2.8-rc.1 got then sent SIGKILL to thousands of numbers that were
  never process ids of its own. On a test machine that ended every
  process there. Quitting now leaves the engine's count of its
  processes at 0, only a process the engine opened is ever killed, and
  a SIGTERM during quit lets the quit finish (#704). 0.2.8-dp.4, 0.2.7
  and earlier did not have that handler: there the same SIGTERM ended
  the engine with a crash and nothing else.

Everything under 0.2.8-rc.1 below is in this release too.

#### 0.2.8-rc.1: the first release candidate of 0.2.8

*Withdrawn on the day it came out, for the Linux fault that 0.2.8-rc.2
fixes. Everything below is in 0.2.8-rc.2.*

OXT-Beyond 0.2.8-rc.1 is the first release candidate of 0.2.8. It adds
no features to 0.2.8-dp.4: it is what 0.2.8 will be, unless testers
find something that must be fixed first. Please open your own stacks in
it and report anything that works differently from 0.2.7. 0.2.7 "Make
It So" stays the stable release until 0.2.8 is released. Help > Check
for Updates offers this candidate to someone who runs a 0.2.8 preview;
on 0.2.7 it says you are up to date.

Fixed:

- **An audit of the engine for production use** found and fixed crashes
  that a damaged file could cause: damaged stack files, legacy and 7.0+
  (#701), damaged JPEG, GIF, BMP, XBM and XPM pictures and very large
  ones (#699), and four kinds of damaged HyperCard stack on import
  (#694). Each damaged file is now a test.
- Text with an accent that combines (as macOS gives file names) comes
  out right in base64Encode, the digests, byte chunks and binary files;
  it came out as garbage (#694).
- Codepoint chunks after an emoji count right: `codepoint 3 of` "a",
  an emoji and "b" is "b", where it was empty (#694).
- `urlDecode` of text ending in "%" always reads the missing digits as
  0; it read past the text (#694).
- On Linux and the web, a URL that starts with an accented letter no
  longer ends the engine, and replacing text in a field no longer reads
  freed memory (#699).
- Saving in the 2.7 or 5.5 format no longer turns array keys outside
  the native characters into "?" in memory, and writes the same file
  whichever card is open (#701).
- Memory is freed the way it was made everywhere the tests reach, in
  the engine, revDB's drivers, revXML and revZip (#701, #702).
- A server script or a stack run with -ui that crashes ends at once on
  Linux, where it could hang (#696).
- On macOS, with the backdrop showing, a click on any window of the app
  brings the whole app forward (bwmilby) (#700).
- Uninstalling an extension takes its stacks out of memory, so it can be
  installed again or upgraded (#695).
- `export ... as JPG` writes a JPEG, as in OpenXTalk Lite (richmond62)
  (#698).
- From HyperXTalk: Mac standalones from an engine linked with chained
  fixups, GLib's timers on Linux, and the Inspector's effect settings
  after the selection changes (Brian Milby, Emily-Elizabeth Howard,
  Stam Kapetanakis) (#693).
- The IDE's own scripts compile with strict compilation wherever the
  fix cannot change what a script does, and the menu bar's handlers
  have names of their own; the old names still work (bwmilby) (#691).

What a script can see:

- `codepoint` chunks of text with characters outside the Basic
  Multilingual Plane, and text with combining accents made native,
  give the right answers where they gave wrong ones (#694).
- `urlDecode("5%")` is "5" and a zero byte every time (#694).
- On Linux and the web, characters over 255 are no longer letters,
  digits or spaces by accident (#699).
- Damaged pictures and stack files are refused instead of crashing the
  engine; undamaged ones load as before (#699, #701).
- `export ... as JPG` compiles, where it did not; every line that
  compiled before means what it did (#698).
- No other change is meant to be seen by a script.

Known issues of this candidate: those of 0.2.8-dp.3 below.

#### 0.2.8-dp.4: the fourth developer preview of 0.2.8

OXT-Beyond 0.2.8-dp.4 is the fourth developer preview of 0.2.8: the
fixes for what was reported in 0.2.8-dp.3, work in the background
without freezing the window, and render3dxt 0.3.0. 0.2.7 "Make It So"
stays the stable release. Help > Check for Updates offers this preview
to someone who runs an earlier 0.2.8 preview; on 0.2.7 it says you are
up to date.

New:

- **Work in the background.** The Background Jobs library runs a shell
  command or a program, reads, writes and copies files and lists
  folders while the window stays live; the Background Workers library
  runs a script's handlers in a second engine, on the desktop and in a
  web page; the Background Database library runs revDB's queries in a
  worker. shell(), open process, URLs and revDB's own calls are
  unchanged (#649, #679).
- **Fonts by face.** `fontNames("faces")` and
  `fontStyles(fontName, fontSize, "faces")` list the faces by the names
  `textFont` takes, Windows and Linux draw a face named that way
  ("Arial Black", "DejaVu Sans Bold Oblique"), and the
  `formattedBaseline` of a field or a chunk of one gives the y its text
  sits on (neville) (#665, #671, #676).
- **Faster scripts**, with the same results: handler calls, whole
  variables, numbers as text, comparisons, `mod`, small array keys and
  counting words, from Stam Kapetanakis's HyperXTalk work (#669).
- **The xTalk Suite.** render3dxt 0.3.0 draws a scene on the graphics
  card when it asks (OpenGL, OpenGL ES and WebGL 2), with 32 lights
  where there were 8 and bloom; box3dxt's Kit can use both and is built
  in; curlxt 0.2.1 answers liburlHttpRequest by name;
  audioxt 0.1.1 takes a longer sound buffer in a web page. The Render3D
  Tour has a GPU switch (#651, #659, #677, #680, #687, #690).
- **The Academy's Make a game course**: a 2D platformer in ten lessons
  and a 3D one in nine, each played on a game stage (#657, #659).
- **HyperCard import** takes several stacks of a disk image, or all of
  them (#664, #666).
- **A Linux AppImage** for x86-64 and 64-bit ARM, beside the tar.xz
  (#675). The Windows install takes about 500 MB less of the disk, the
  web IDE's ide.zip is 34.3 MB in place of 39.8 MB, and the standalone
  builder is much faster on macOS and Linux (Richmond) (#654, #660,
  #661, #663).
- **Building from source** needs no Python 2.7: gyp runs on Python 3,
  from HyperXTalk's port (docmeth02, Mark Wieder, Emily-Elizabeth
  Howard); a Mac build with Xcode 27 sets OXT_MAC_DEPLOYMENT_TARGET
  (#688, #689). giflib 6.1.3, libzip 1.12.1 and libpq 17.12 (#658).

Fixed:

- revPrintField and revPrintText inside `open printing to pdf` make the
  PDF; no file was written (#687). A line squashed by dragging a
  handle across it no longer vanishes (#686).
- On macOS the IDE's menu bar keeps clear of the Dock (bwmilby) (#670),
  a stack with the menu bar hack is redrawn whole on a change of card
  (neville) (#655), and wipe, push, reveal and scroll with no direction
  go left, as in LiveCode 8 (richmond62) (#653).
- The Tools palette is seen when it is shown, and the Script Editor's
  line numbers follow the script after an Up arrow (Skids,
  richmond62) (#652). Home's and Release Notes' lists scroll to their
  last item (#668).
- JPEGs and PNGs with a Display P3 or ProPhoto profile show the right
  colours on macOS and Linux (Skids) (#672).
- A secure socket refuses a certificate for another host however the
  script began the conversation (#673).
- On the web: a file a stack gives the user on an iPhone or iPad goes
  to the Share sheet (CamelCaps) (#652), a stack saved in the browser
  is no longer lost when its storage stops answering (#656), and a key
  let go of with Shift held leaves the keysDown (#667).
- revGetDatabaseDriverPath gives empty where no driver path is set,
  where it ended the engine (#649).

What a script can see:

- The three Background libraries, `formattedBaseline` and the "faces"
  forms of fontNames and fontStyles are new; an object with a custom
  property named formattedBaseline keeps it (#649, #665).
- On Windows and Linux a `textFont` that names a face draws in that
  face, where it drew in the default font, so such text looks as it
  does on a Mac (#665).
- A field printed inside `open printing to pdf` makes the PDF (#687).
- A secure socket with another host's certificate closes with a
  socketError and no data, however the conversation began (#673).
- On macOS and iOS, wipe, push, reveal and scroll with no direction go
  left (#653).
- revGetDatabaseDriverPath gives empty where no driver path is set
  (#649).
- With render3dxt 0.3.0, r3ABIVersion() returns 3, and box3dxt's Kit
  takes an eighth lamp where it refused it; `b3kCamShake` lasts its
  time on the world's clock (#690).
- In a web page, the keysDown no longer lists a key let go of with
  Shift held (#667).
- No other change is meant to be seen by a script.

Known issues of this preview: those of 0.2.8-dp.3 below. The
Background libraries are new; a report is welcome.

#### 0.2.8-dp.3: the third developer preview of 0.2.8

OXT-Beyond 0.2.8-dp.3 is the third developer preview of 0.2.8: the
fixes for what was reported in 0.2.8-dp.2 and 0.2.8-dp.2.1, and much
that came from HyperXTalk. 0.2.7 "Make It So" stays the stable
release. Help > Check for Updates offers this preview to someone who
runs an earlier 0.2.8 preview; on 0.2.7 it says you are up to date.

New:

- **Autocomplete in the Script Editor.** A list of completions beside
  the caret, the language's words and the message path's handlers, by
  their start or their humps, with a call's parameters shown above the
  line and what fits where the word is (commands at a statement's
  start, messages after "on", properties after "set the"). It is off
  until Edit > Options > Autocomplete is ticked. From HyperXTalk
  (Emily-Elizabeth Howard and Stam Kapetanakis) (#627, #646).
- **The language.** `move file <path> to trash` (or `move folder`) and
  `show <path> in finder` (or `in explorer`); the markdownText of a
  field, or a chunk of one; a word of the language as a key in
  brackets (`tArray[from]`); randomBytes without the security library;
  and the opt-in global `the closeEndedProcesses`, which makes Linux
  and macOS drop a process read to its end from the openProcesses, as
  Windows always has (#627, #633).
- **Widgets and extensions.** The SVG Drawing widget shows a whole SVG
  in its own colours, scaled to fit, and a saved stack shows it
  without the drawing library (#579). dropShadow, innerShadow,
  outerGlow, innerGlow and colorOverlay are drawn on widgets, and an
  external in a folder of its own loads (#627). midixt is built in,
  under ShowControl's id and handlers, and in the web engines over the
  browser's Web MIDI (#630). box3dxt's renderer paints a sky (#624).
- **Smaller downloads, the same files:** the Mac disk image about 850
  MB instead of 1,056 MB, the Linux x86-64 package about 638 MB
  instead of 707 MB, and the Windows installer about 135 MB smaller
  (#636).
- **Docs in OXT-Beyond's own name**, xTalk Script and xTalk Builder,
  with every guide screenshot taken from OXT-Beyond (#637, #640).

Fixed:

- New graphics no longer come out under a yellow-green overlay once
  the Property Inspector's colour editor has been used (Stam
  Kapetanakis, from HyperXTalk) (#638).
- On macOS, File no longer gains an Exit item, nor Help an About item,
  after the pointer slides from File to Edit and back (#644).
- Cmd+C and Cmd+V (Ctrl on Windows and Linux) work the first time they
  are pressed (#621).
- On Ubuntu 26.04 the IDE no longer crashes as the Extension Builder
  opens when the machine has its own FontAwesome font (reported by
  Brian Milby) (#642).
- Closing a UDP listener that had heard a sender no longer leaves a
  thread using a whole core on Linux and macOS, nor stalls the
  engine's other sockets, and quitting afterwards can no longer crash
  (#628). shell() on the server no longer spins on Linux when a child
  ends at the wrong moment (Stam Kapetanakis, from HyperXTalk) (#635).
- TorrentXT on Android needs Android 7.0 or later, and a session now
  starts, listens and seeds on Android 11 and later (#625). webpxt
  refuses an animation longer than WebP can time, where it wrote it
  wrong (#629).
- The Project Browser's own stack no longer carries the stray audio clip
  "Clap.mp3" (#632); a click into a custom property's value in the
  Property Inspector no longer selects all of it, and the splash opens
  on the screen the menu bar was last on (from HyperXTalk) (#627); the
  preferences no longer keep window positions for temporary stacks
  (Mark Wieder, from HyperXTalk) (#646); the Dictionary's `return`
  entry names its placeholder apart from its keywords (#645).

What a script can see:

- `move ... to trash`, `show ... in finder`, the markdownText of a
  field, keys such as `tArray[from]`, the graphic effects of a widget
  and `the closeEndedProcesses` are new; each is written so that a
  script that worked before works as before, and CHANGELOG.md says how
  for each (#627, #633). `show tVar in finder` with tVar holding an
  object's name, which showed the object and stopped, now gives "file
  not found".
- A write to a datagram name whose listener has closed fails with
  "error sending datagram", where it went out through whatever had
  been given the closed descriptor since (#628).
- No other change is meant to be seen by a script.

Known issues of this preview: those of 0.2.8-dp.2 below, bar the
Android 15 navigation bar, which 0.2.8-dp.2.1 fixed. The Script
Editor's autocomplete is new and off by default; a report is welcome.

#### 0.2.8-dp.2.1: seven xTalk Suite extensions, LiveCode 11's arrays and Beyond Beats

OXT-Beyond 0.2.8-dp.2.1 is a developer preview between 0.2.8-dp.2 and
0.2.8-dp.3: seven more xTalk Suite extensions built in, the fixes for
what was reported in 0.2.8-dp.2, and what else was ready by then.
0.2.7 "Make It So" stays the stable release. Help > Check for Updates
offers this preview to someone who runs an earlier 0.2.8 preview; on
0.2.7 it says you are up to date.

New:

- **Seven more xTalk Suite extensions built in**, each linked into the
  web engines too, so the web IDE, HTML5 standalones and the Stack
  Player run them: box3dxt, 3D rigid-body physics through Box3D with a
  small renderer (#606); render3dxt, a software 3D renderer of
  textured, lit meshes that also draws what box3dxt simulates, with the
  Render3D Tour, ten small 3D scenes, in the Stack Player and the Learn
  palette (#607); audioxt, sound through miniaudio beside the engine's
  own `play`, and the microphone (#611); xlsxt, Excel .xlsx workbooks
  written and read (#618); gamepadxt, game controllers through SDL 3
  (#612); webpxt, WebP pictures read and written (#614); and barcodext,
  QR codes and barcodes read out of pictures and made (#614). All but
  gamepadxt have Android libraries too.
- **LiveCode 11's kinds of array.** A literal `[...]` is a sequence and
  `{...}` a dictionary, and `is a sequence`, `is a dictionary`,
  `is a numeric sequence`, `is strictly a sequence` and
  `is strictly a dictionary` read the kind; the `as` operator converts
  a value (`put 1 as an integer into tV`); `the sequencesAsLists` hands
  sequences to LCB as Lists; and the JSON Codec 1.1.0 marks what
  `jsonDecode` reads (#578).
- **SQLite's math functions and REGEXP** (sqrt(), pow(), log() and the
  rest, and regexpi() for a match that ignores case) in every SQLite
  connection, on the web and Android too (#613).
- **Beyond Beats**, a beat studio in the Stack Player grown from Beat
  Box: a channel rack, a playlist, a piano roll, a mixer, the user's
  own samples, and songs saved to a file and exported as WAV (#582).
- **Android documents.** The Android Documents library opens Android's
  own "Open document" screen and copies a document it gives into a
  file, and a stack's `android,documentTypes` setting offers its app
  for documents of those kinds (#569).
- The Window menu lists the IDE's other open windows (#616); File >
  Community Stacks offers Open and Run after Get a Copy (#617); the
  Mobile Web library tells the card when the whole screen comes, goes
  or is refused (#589); the online Dictionary opens at a word, and the
  website plays stacks attached to forum posts in a box (#581).

Fixed:

- What was reported on the forum for 0.2.8-dp.2: on Linux the IDE no
  longer ends with "Segmentation fault" when its first browser is made on
  GNOME, Xfce, Cinnamon, Unity, Pantheon, Deepin, UKUI or COSMIC; pages
  of the browser widget through WebKitGTK on a desktop scaled to 200%
  are no longer drawn at double size; the Message Box is drawn once
  when it opens; and the last line of a long page in File > Community
  Stacks, Help > Release Notes and the About window comes wholly into
  view. The browser's helper processes no longer end with "stack
  smashing detected" (#604). A stack's blendLevel set twice before its
  window is redrawn no longer leaves the window as it was (#615).
- On Android 15 and newer a standalone no longer has the bottom of its
  stack under the navigation bar (#584), and a permission in no
  permission group, such as INTERNET, exists (#586).
- In the dark appearance an older stack's words with no colour of their
  own are black on the light colours it gives them, where they were
  white (#608).
- Twelve bugs from LiveCode Community: five crashes and seven wrong
  results (richmond62) (#583).
- `shrink` and `stretch` with no place play to and from the center on
  every platform (#596); the navigation bar widget's editor is dark in
  the dark appearance (#587); a long path in the IDE's dialogs is
  broken onto lines that fit (#585).

What a script can see:

- The kinds of array, `as` and `the sequencesAsLists` are new syntax,
  which failed to compile before; `sequence`, `dictionary`, `as` and
  `sequencesAsLists` still work as names, and comparing arrays,
  `arrayEncode` and saved stacks ignore the kind. `jsonDecode` marks
  `[ ]` and `{ }`, and `jsonEncode` reads the marks only with the
  option `marks` (#578).
- On the server, `the sessionCookieSecure` and
  `the sessionCookieSameSite` are new words of the language: a script
  that used one of them as an undeclared variable's name must rename
  it. Both are off by default, so the session cookie is as it was until
  a script sets them. Session files are readable by the engine's user
  alone on Linux and macOS, and `start session` with an ID that holds a
  folder separator gets a new ID (#594).
- A SQLite query that uses one of the new functions runs where it
  failed with "no such function", and `PRAGMA function_list` lists
  them; a stack that loads an extension of its own only after such a
  query fails no longer loads it; a database whose views, indexes or
  triggers use them needs them wherever it is opened, and earlier
  versions have none (#613).
- On Linux `shrink` and `stretch` with no place played to the bottom
  and now play to the center (#596).
- In the dark appearance, the effective foregroundColor of a field or
  button with no text colour of its own, on a light background colour
  that its stack, group or card gives it, is 0,0,0, where it was
  255,255,255; nothing changes in the light appearance (#608).
- `format` with `%d`, `%i`, `%u`, `%x`, `%X` or `%o` gives the right
  number past 32 bits; `popup button` with the mouse over no stack
  opens the menu, where it ended in error 583; on Linux `revCopyFile`,
  `revCopyFolder`, `revMoveFolder` and `revDeleteFolder` work on a file
  whose name has a `$`, a backtick, a double quote or a backslash; and
  the five crashes give an empty value or an error result (#583).
- On Android, `androidPermissionExists` is true for a permission in no
  group, `androidHasPermission` answers for it and
  `androidRequestPermission` asks for it (#586); on Android 15 and
  newer a standalone is no longer told at launch that the keyboard
  shows (#584).
- After `mwStart` the card gets `fullScreenChanged` and
  `fullScreenError`: a stack with handlers of those names is now sent
  them (#589).
- No other change is meant to be seen by a script.

The runtimes that every package carries for the other platforms are
rebuilt from this release's engine, with the Android runtime's Java
layer and OXT-Beyond's own Android engine from the same source (#622).

Known issues of this preview: those of 0.2.8-dp.2 below, bar the
Android 15 navigation bar, which this preview fixes.

#### 0.2.8-dp.2: the second developer preview of 0.2.8

OXT-Beyond 0.2.8-dp.2 is the second developer preview of 0.2.8: the
fixes for what was reported in 0.2.8-dp.1, and a good deal that is new.
0.2.7 "Make It So" stays the stable release. Help > Check for Updates
offers this preview to someone who runs 0.2.8-dp.1; on 0.2.7 it says
you are up to date, because a preview is offered only to someone who
already runs one. The highlight is again stacks made for phones:

- **Ember Bricks.** The brick-breaking demo of the Android sampler is
  now a full game for phones, tablets and desktops: twenty-four levels,
  five kinds of brick (tough, armoured, steel, bomb and ember), ten
  sparks to catch, a heat that multiplies the score, and a layout for
  any window, upright or wide. It is in the Stack Player and in Home's
  gallery (#529). On a phone a level begins with one drawing, where
  pressing Play drew the screen more than a hundred times (#533).
  Played with a mouse, the pointer is hidden over the arena while a
  level runs, and is back on Pause, in the menus, and over the Pause
  button and the score (LittleNemo) (#556).
- **An online duel, with a lobby.** Two players race for three minutes
  on the same wall, each seeing the other's arena (#529). The duel
  opens on a lobby: give a name and go online, see who else is there
  and tap one to challenge them, take a quick match, or make a room
  for a friend and send its link or its six letters (#548). The
  players meet on public Nostr relays through NostrXT, with a key made
  for the visit, and nothing is sent before you choose to go online; a
  relay that drops is asked again before the lobby gives itself up
  (#549). Swapping two codes by hand is still there, as Play By Code.
  The duel plays in a browser and in OXT-Beyond on a desktop, and not
  yet on Android.
- **Android, the API level an app targets.** Standalone Application
  Settings has a Target menu beside the minimum Android version
  (Default, or API 33 to the newest the builder knows): the
  "android,target sdk" setting, which until now only a script could
  set. A stack that never picks keeps the builder's choice (#500,
  #550).
- **Android libraries with their own resources.** A stack built with
  an Android library (.aar: an extension's, or a Play Services
  dependency's) gets the library's resource ids as they are in the
  package, where a library could get another resource, or none; and on
  macOS and Linux a library's class is no longer refused as defined
  twice. The checks now build an app with a real .aar (#501).
- **Android networking.** With OXT-Beyond's own engine `the dnsServers`
  answers the network's DNS servers, where it threw an error (#504),
  and `the peerAddress` of a socket answers empty, where it handed
  back a stray value (#495).
- **The xTalk Suite on Android.** SodiumXT, TorrentXT, enetxt,
  dataChannelXT, Box2Dxt, CoinXT and curlxt carry their native
  libraries for Android (arm64-v8a, armeabi-v7a, x86_64 and x86), so
  an Android app that includes one gets its library, and the four
  that open sockets add the INTERNET permission. Each one's own test
  runs in an app on the Android 13 and 16 emulators (#572).

New on the desktop:

- **A modern browser.** The browser widget and revBrowser run CEF 156
  (Chromium 156, from 2026) on Windows and on Linux x86-64, where they
  ran CEF 74 (Chromium 74, from 2019). Scripts get the same `htmlText`
  and `url` as before (#499), and a page's JavaScript handlers
  (`liveCode.<handler>`) are there before the page's own script runs,
  as they were (#540). On Linux, where CEF cannot load, the widget
  uses WebKitGTK (#497), and in a Wayland session Chromium stays on
  X11, like the engine, so that a page is drawn inside the stack's
  window (bwmilby) (#560). The Mac's browser is unchanged.
- **Networking built in.** curlxt does HTTP(S), FTP(S), SFTP, SCP and
  SMTP through libcurl, with its curlHelpers library, and tsNetCompat
  answers LiveCode tsNet's calls by name (tsNetGet, tsNetPost,
  tsNetGetSync, tsNetSmtpSync and the rest), so a stack written for
  tsNet finds it. libURL is unchanged (#516).
- **JSON lists and objects that round-trip.** The JSON Codec Library
  (new, opt-in) gives jsonDecode, jsonDecodeWithShape and jsonEncode,
  which keep a JSON list a list and an object an object: a shape
  beside the value records each container's kind, an object's key
  order and each number as written, so the same JSON comes back.
  jsonGuessShape, jsonSetKind and jsonKindOf read and change a shape
  (#573).
- **MP4 on Windows.** The player opens a file DirectShow cannot, such
  as an MP4, through Media Foundation, with no codec to install. Every
  file DirectShow opens plays as before (#506).
- **Animated GIFs as browsers show them.** Optimised GIFs flashed or
  showed holes; a frame's transparent pixels now leave what the frames
  before it drew. An image has two new properties, `the frameDurations`
  (each frame's milliseconds) and `the playRate` (2 is twice as fast)
  (OpenXTalkPaul) (#505).
- **The community's stacks, in the IDE.** File > Community Stacks shows
  the OXT Community Stacks gallery in a window, and only when the
  gallery's list carries the gallery's signature. For each stack it
  gives the title, the author, the licence, what the stack does and
  what it reaches for (the internet, files, JavaScript), with Play in
  Browser, Read Its Scripts and Get a Copy. A copy is checked file by
  file against the signed list, and can be opened to look at with its
  opening scripts not run (#547, #552, and bwmilby's reports of the
  first builds, #559). File > Share Stack packs a stack of yours into
  one .zip for the gallery, which you attach to a post on the forum,
  so sharing needs no GitHub account (#509, #544). A stack is shared
  as GPL 3 or GPL 3 or later, the two licences the gallery takes: a
  stack plays there on OXT-Beyond's engine, which is GPL 3 (#554).
- **Script libraries from the gallery.** The same window has a
  Libraries side. Each library's page says what it gives your stacks
  and what it reaches for, with Try the Demo and Read Its Script.
  Install asks first, checks the package against the gallery's
  signed list and installs it through the Extension Manager (#571).
- **HyperCard import.** The HyperCard Library does the work of about
  fifty more of the externals old stacks call, where its stand-ins did
  nothing: text files (#508), text windows and dialogs (#512), files
  and folders (#519), lists, pictures and alerts (#520), sounds and the
  PICT writers (#522, #524), and Switch, FindInField, the file dialogs
  and Harry Chesley's MacTCP externals, on this engine's sockets
  (#543). A HyperCard standalone imports (#502), more script lines
  come in working (#502, #517, #542), and the text a script runs with
  `do` gets the same rewrites as the stack's scripts (#546).
- **xTalk MCP Bridge.** A call that takes long is answered after 40
  seconds that it is still going on; there are four new tools for
  Claude (set a long script from a file, wait until something is so,
  quiet the sounds, restart the IDE); and the server Claude's app runs
  stays current with the OXT-Beyond installed (#510). A call whose
  code ended with `exit to top` no longer leaves the bridge refusing
  every later call as busy, and the question before an undo of
  something you have changed since says which change it is, what goes
  with it, and what Undo and Cancel each do (#566).
- **Fresher libraries inside.** SQLite 3.54.1, expat 2.10.0 and
  FreeType 2.14.3, for their security fixes; values come back and text
  is laid out as before (#498).

New on the web:

- **Two more samples in the Stack Player.** Ember Bricks (#529) and
  the xTalk Suite's seven-level Box2Dxt platformer (#503).
- **`go stack URL` in an HTML5 standalone.** It opens a stack from the
  page's own site, and from another site whose server sends an
  `Access-Control-Allow-Origin` header, as on the desktop. It is
  checked on every build now, and the Deploying guide explains the
  other-site case (OpenXTalkPaul) (#496).
- **A fullscreen stack follows the page** when the page gets narrower
  or shorter, not only wider (OpenXTalkPaul) (#521).
- **A website that search engines can read.** The site has a
  sitemap.xml, and each of its pages names its one address (#525).

Squashed since 0.2.8-dp.1:

- **Four engine crashes.** `the properties` of an EPS, a color palette
  or a video clip quit the engine, as it did in LiveCode Community
  9.6.3 (bwmilby) (#521); `popup` of a field crashed it (#502);
  deleting the default stack with no stack window open crashed it at
  its next use; and on a Mac a TERM signal (`kill`, `killall`) could
  hang or crash the IDE or a standalone, a known issue of 0.2.8-dp.1
  (#494).
- **A build that stopped and left its marks.** A standalone build that
  stopped on an error could leave the IDE's Answer and Ask dialogs in
  your stack and lose its standalone settings, and the next Save wrote
  that into the stack's file. A build that stops now leaves the stack
  as it was (#511).
- **Stack files the builder refused.** A stack file named .mc, .lc,
  .stk or .oxtscript builds, where the build stopped with error 91
  (#511). When the engine to attach is missing, the dialog says its
  whole message, where the first word was lost (#514).
- **The Quick Start Guide's first lesson.** It says that its stack is
  the lesson's own window, that the Message Box is a small window of
  its own, opened with Ctrl-M (Cmd-M on a Mac), and which tile of the
  Tools palette the standard button is (xapwing) (#530, #531).
- **Lessons you could not read in the dark.** The Guide's lessons
  follow dark mode; their pages stayed light, so a control dropped on
  a Try It box had white words on a white box (bwmilby, xapwing)
  (#532).
- **Icons you could not see in a dark Inspector.** Under Navigation
  data, a navigation bar's item icons were drawn in the Inspector's
  light text colour on the editor's white sheet, so only the
  highlighted icon showed. They are black on the sheet in either
  appearance now (bwmilby) (#570).
- **Visual effects that did not play on a Mac.** On macOS 11 and
  later a `visual effect` drew each of its frames as the card it was
  going to, so the card just changed. Dissolve, wipe, push, iris,
  barn door and the Core Image transitions play again
  (OpenXTalkPaul) (#574).
- **Visual effects that crashed with no direction.** A wipe, push,
  reveal or scroll given no direction (`visual effect wipe`, or "wipe"
  in a variable, as HyperCard stacks have it) quit the engine on
  macOS, iOS, Android and the web. With none, wipe, push and reveal go
  down and scroll goes left, as they already did on Linux (richmond62)
  (#576).
- **A click that waited on Windows.** After many controls had been
  named, a press of the mouse reached its window late, by half a
  second and then by seconds. It does not wait now (#538).
- **"A stack with the same name is already open".** After File > Save
  As under another name the IDE asked this when a control was renamed,
  and the same question could stop a standalone build on Windows. It
  no longer asks (#538).
- **Keys that went nowhere on Linux.** With the backdrop shown,
  closing the Message Box or the Tools palette (Ctrl+M, Ctrl+T) left
  the keyboard in the backdrop until a click; it goes on to the stack
  in front. On Ubuntu, Xubuntu, Xfce and IceWM the two palettes open
  once, where they opened and were made again, zoomed in (bwmilby)
  (#536).
- **Breakpoints that took their neighbour's condition.** After a
  breakpoint was dropped because its control was deleted, the ones
  after it took the state and the condition of the one before. Each
  keeps its own now, and so do watches (#545).
- **An extension lost by installing another.** Installing an extension
  after removing one in the same session no longer loses Box2D or
  refuses the Box2Dxt Kit (#528).
- **Settings a standard user could not save.** In an install for all
  users, Plugin Settings and the Report Builder keep their settings in
  the user's preferences (#507).
- **Dates that lost their time zone.** `convert` reads an internet
  date's time zone when no "from" form is named; since LiveCode 7.0 it
  took the time as local and dropped the zone (#526).
- **"No Java" that did not say why.** When no Java can be started on
  the desktop, the error says where the engine looked and what failed
  (#507).
- **Two padlocks lost in the dark.** Edit > Replicate's two padlock
  buttons can be seen in the dark appearance (#494).
- **Full screen that came back on an iPad.** A web stack that asked
  for full screen, as the Phone Starter's "Full screen" button does,
  got it and lost it "in a split second", in Safari and in Chrome.
  Safari ends full screen on an iPad when a text input takes the
  focus, and the input that takes the keys for the stacks had it from
  the first tap. That input now gives the focus up while the page is
  full screen (CamelCaps) (#563). The two limits are under Known
  issues.
- **Examples lost in the dark, or cut off.** A Data Grid Tour's grids
  and A Tour of SQLite's hint bar and "not connected" labels can be
  read in the dark look; on Linux SVG Lab's checkboxes no longer draw
  over the first letter of their labels, and the code sample of
  Home's "Your first app" is whole; and at the window's smallest size
  an Academy lesson's header keeps its reading time (#557).
- **A key that turned the page.** In Home, the Academy, How-to, Guides
  and the examples the left and right arrow keys no longer turn the
  page: a key pressed after a click on a lesson's words took the
  reader off it. Back, Next and the list turn it, and a card built to
  play the arrow keys still hears them. In the Edit tool the arrow
  keys no longer nudge the controls an installed example was built
  with (#557).

What a script can see since 0.2.8-dp.1:

- `convert` with no "from" form reads the zone of an internet date:
  "Mon, 16 Nov 2026 12:00:00 +0000" converts to noon universal time
  wherever the computer is. A date in the local zone converts as
  before; one in another zone now converts to the moment it names
  (#526).
- `the properties` (and `the effective properties`) of an EPS, a color
  palette or a video clip gives an array (#521), and `popup` of a
  field looks for a stack by the field's text, as `popup` of a name
  does, with "can't find stack" in `the result` when there is none
  (#502). Both ended the engine before.
- Deleting the default stack when no stack window is open makes the
  home stack the default stack, where the engine was left with none.
  On a Mac a TERM signal sends shutDownRequest and shutDown from the
  event loop, after the handler that is running ends, with the same
  outcomes (#494).
- An image has `the frameDurations` and `the playRate`. Neither is
  saved with the stack or listed among `the properties`, and without
  them a GIF plays at its own pace, as before. An animated GIF's
  transparent pixels keep what earlier frames drew, where they punched
  holes (#505).
- On Windows and Linux x86-64 the browser widget and revBrowser are
  CEF 156; `htmlText` and `url` give what they gave. On Linux the
  browser needs four more system libraries (libcups2, libgbm1,
  libxkbcommon0 and libudev1); without one the launcher turns the
  browser off, as it does for the others (#499). In a Wayland session
  Chromium is kept on X11 (XWayland), as the engine is (#560).
- A stack that tests for tsNet now finds it, answered by tsNetCompat
  over curlxt; libURL is unchanged (#516).
- The JSON Codec Library's handlers are new names. Nothing calls them
  unless a script does: JsonImport, JsonExport, JSONToArray and
  ArrayToJSON give what they gave before, and a script's own handler
  of the same name is still found first (#573).
- On Windows the player opens a file DirectShow cannot, through Media
  Foundation; a file DirectShow opens plays as before (#506).
- On Android, in a stack built with OXT-Beyond's own engine, `the
  dnsServers` answers the DNS servers, one a line, where it threw an
  error; it needs the ACCESS_NETWORK_STATE permission and answers
  empty without it (#504), and `the peerAddress` of a socket is empty
  (#495). A stack built with LiveCode 9.6.3's engine gets what it got.
  A library's resource ids are the package's (#501).
- On the web, a fullscreen stack takes the page's size when the page
  gets narrower or shorter too, with resizeStack in the modes that
  resize the stack (#521). In a browser on an iPad or an iPhone, the
  engine's hidden text input is without the focus from the moment the
  page asks for full screen until full screen ends, unless a field
  wants the keyboard, so the keys of an attached keyboard do not reach
  the stacks in that time; every other browser is as it was (#563).
- SQLite 3.54.1 gives values back as before, with two small
  differences: quote() of a real that 15 digits cannot hold writes 18
  digits in the exponent form instead of 19 (both read back to the
  same number), and the 15th digit of a real above about 1e29 or below
  about 1e-29 is rounded correctly, where 3.51 was sometimes one off.
  With FreeType 2.14.3, in the web and Android engines, text is
  measured and laid out as before, and a hinted glyph's outline can
  differ by a pixel (#498).
- In a HyperCard stack imported from now on, the externals named above
  give their values where their stand-ins gave empty: Switch(5), for
  one, gives 5, as the original did (#543); and `do` text that names a
  variable the import renamed reaches that variable (#546). Stacks
  imported before keep the library and the scripts they were given. A
  new function, revHyperCardImageFileInfo, gives a file's type,
  creator, dates and fork sizes on a disk image (#519).
- After a standalone build that stops on an error, the stack is the
  one in its file, as after a build that works (#511). When no Java
  can be started, the error has more words after its old first ones,
  "Could not initialise Java Runtime Environment" (#507).
- In the Quick Start Guide's stack, lines of the first lesson's fields
  have new words (#530, #531); the six lessons' cards have
  cStageFollowsLook, the objects on their stage have uLight and uDark
  sets, and the textColor of field "Field Test" of card "Buttons &
  Fields" is black where it was empty (#532).
- In Home, the Academy, How-to, Guides and the examples the left and
  right arrow keys no longer turn the page; a card built to play the
  arrow keys gets them as before. Each installed example carries
  `cOXTBuiltTopId`, the highest id its builder gave a control, and in
  the Edit tool the arrow keys nudge only controls made since. A stack
  without that mark, and a copy of an example saved outside the
  install's Examples folder, are nudged as before: no other stack's
  arrow keys change (#557).
- Inside the IDE: new are `revIDEActionShareStack` and the stack
  `revShareStack` (#509), whose licence menu offers GPL 3 and GPL 3 or
  later alone, where it offered thirteen with MIT first (#554);
  `revIDEActionCommunityStacks`, `revIDECommunityStacksGetCopy` and the
  stack `revCommunityStacks` (#547); `revIDECommunityLibraryInstall`,
  and an optional third parameter of `revIDEActionCommunityStacks`,
  "libraries" to open the window on its Libraries side (#571);
  `lkListLines` and `lkListCentre`
  in the learning windows' kit, revLearnKit (#559); and an optional
  third parameter of `xtaBuildPlan` (#510). On the Android card of
  Standalone Settings the Minimum menu's textAlign is left, as the new
  Target menu's is (#550).
- On macOS 11 and later a card change made with a visual effect shows
  the effect again and takes its effectRate's time on the screen, as
  on Windows, Linux and older macOS; the engine always waited that
  long, and only the drawing was missing (#574).
- A wipe, push, reveal or scroll with no direction plays down (scroll:
  left) on macOS, iOS, Android and the web, where the engine quit; on
  Linux it plays as before. On Windows, where it drew with rectangles
  that were never set, it now plays the same way (#576).
- No other change is meant to be seen by a script.

A standalone built for another platform runs on this release's engine:
the runtimes that every package carries for the other platforms are
rebuilt from it, with the Android runtime's Java layer and OXT-Beyond's
own Android engine from the same source, and the browser of the
Windows and Linux x86-64 runtimes is CEF 156 too (#577).

Known issues of this preview:

- Ember Bricks' online duel plays in a browser and on a desktop, and
  not yet on Android.
- File > Community Stacks is in the desktop IDE and not in the web
  IDE. On Windows and on a Mac nobody has yet tried its window against
  the live gallery, or its Show the Folder button, by hand; the
  automatic tour runs the window there with a stand-in gallery. A
  report is welcome.
- On an iPad, a web stack in full screen has two limits, both from
  Safari's rule that a text input with the focus ends full screen:
  the keys of a keyboard attached to the iPad do not reach the stack
  while the page is full screen, and tapping a field brings the
  keyboard and ends full screen. The fix was shown on Apple's iPad
  simulator (iPadOS 18.5 and 26) with a test page that does what the
  engine does; the built engine has not run on a real iPad here. A
  report from one is welcome.
- Ember Bricks' hidden pointer is tested on Linux and in Chromium and
  WebKit pages. Nobody has yet watched it by eye on a Mac or on
  Windows.
- Nova Rescue's tilt is tested with made-up sensor readings and has
  not had a pass on a real phone yet. A report from a phone is welcome.
- The xTalk Suite's Android libraries for ARM (arm64-v8a and
  armeabi-v7a) are in every package but have not run on a phone yet;
  the x86 and x86_64 ones ran on the emulators. A report from a phone
  is welcome.
- On Android 15 and newer, a standalone may have the bottom of its
  stack hidden under the navigation bar. This is not new: standalones
  built with 0.2.7 and 0.2.8-dp.1 do the same. A fix is coming after
  this preview.

#### 0.2.8-dp.1: the first developer preview of 0.2.8

OXT-Beyond 0.2.8-dp.1 is the first developer preview of 0.2.8: what
has been built and fixed since 0.2.7 "Make It So", which stays the
stable release. A developer preview is for anyone who would like the
new things early and does not mind telling us what breaks; Help > Check
for Updates offers a preview only to someone who already runs one, and
the website's downloads show the stable release and the newest preview
side by side (#464). The highlight is stacks made for phones:

- **Android apps on OXT-Beyond's own engine.** A stack set up for
  Android in 0.2.8 is built with the Android engine built here: the
  first architecture it ticks ticks the engine box too, and the box is
  no longer called a preview. A stack set up for Android before keeps
  the engine it had, so nothing changes under an app you already ship
  (#458). The engine's own test scripts now run inside an Android app
  on an emulator, with both engines, and none that passes with
  LiveCode 9.6.3's fails with ours (#456); the app check also runs on
  Android 5.0, the oldest Android an app can be built for (#455).
- **Launcher icons that fit the phone.** An Android app can have an
  adaptive icon, which Android 8 and newer draw in the launcher's own
  shape, and a themed one, which Android 13 and newer tint with the
  wallpaper's colours. A stack without the new settings is built as
  before (#457).
- **Android apps with an .aar build again.** An app that carries an
  .aar, an extension's or a Play Services dependency's, builds with
  JDK 17 or newer; the builder compiled such a library's R classes
  with options that no JDK since 9 accepts (#482). No build of such an
  app has run in our checks yet: a report is welcome.
- **Nova Rescue, flown by tilt.** The tilt flies the ship much faster,
  a lean of up to about 3 degrees moves nothing, so the ship no longer
  drifts, a phone on its side tilts along the screen's sides, and
  turning the phone no longer pauses a run flown by tilt
  (OpenXTalkPaul) (#475). In a window wider than the play column,
  meteors go behind its dimmed sides (#471).

New on the web:

- **WebSockets.** In an HTML5 standalone and in the Stack Player,
  `open socket to` a ws:// or wss:// address opens a WebSocket, and the
  socket reads and writes as a desktop one does (#462). NostrXT reaches
  its relays that way, so xTalk Chat connects in the web IDE (#443).
- **Text that wraps as it does on the desktop.** A new Fonts setting on
  the Web pane, "Desktop fonts", adds Arimo, Tinos and Cousine (open
  fonts as wide as Arial, Times New Roman and Courier New) to an HTML5
  standalone, and the Stack Player has them too, so stacks in Arial,
  Helvetica, Times or Courier, HyperCard stacks among them, lay out
  their text as on the desktop. The default builds a standalone as
  before (#460).
- **Host it yourself.** A web bundle, the web IDE and the Stack Player
  ready to drop onto any web host, with settings for Apache, nginx,
  Caddy and GitHub Pages, and a small web host of your own that keeps
  the IDE's stacks on your server, behind a password (#451).
- **A Stack Player that fills the window.** `?fill=yes` in the bare
  player's address scales the stack to the window on a desktop too
  (LittleNemo) (#459). A HyperCard stack converted before its scripts
  were fixed is offered Fix and Reopen (#453), and a box on the page
  turns off the classic look (#448).
- **A dark Dictionary in a dark web IDE.** The Dictionary's pages are
  dark in a dark browser; they opened light (#440).

New on the desktop:

- **Databases that log in to today's servers.** The MySQL driver is
  built on MariaDB Connector/C 3.4.11 and logs in to MySQL 8.4 and
  later; the PostgreSQL driver is built on libpq 17.11 and logs in with
  SCRAM-SHA-256, the default since PostgreSQL 14. Error texts read as
  before (#452).
- **Video on Linux without mplayer.** The player plays through
  GStreamer where mplayer is not installed, which is most distributions
  now; where mplayer is installed it still plays the movie. A first
  start turns the Player tool on when GStreamer is there, and Play a
  Video no longer asks for mplayer (#450).
- **HyperCard import.** The HyperCard Library stands in for many more
  of the externals old stacks call, and the summary after an import
  says what was converted, what was stood in for and what was dropped
  (#445); the Mac fonts a stack names are shown in look-alikes
  (Chicago, Geneva, New York, Monaco, Palatino), and the classic look
  draws a card's own fields flat too, not only a background's (#448).
- **Card Navigator.** Clone Card copies the card in front with
  everything on it, and Show All goes through every card and back to
  the first (OpenXTalkPaul) (#467).
- **xTalk Academy.** The lessons' text can be selected and copied, and
  A- and A+ make it smaller or larger (LittleNemo) (#446).
- **xTalk Assistant.** A Context length setting for a model on your
  own computer, so LM Studio loads the model with room for the
  assistant's guide (#383, #474).

Squashed since 0.2.7:

- **White words on white buttons on Windows.** A switch between light
  and dark while the IDE or your app runs is followed at once, by
  buttons, option menus, title bars and every window; before, a button
  stayed light under the dark appearance's white words until the next
  start (richmond62) (#465).
- **Heavy code in the Script Editor on Windows.** The Script Editor
  drew its code in Source Code Pro Medium, heavier than on a Mac or on
  Linux; plain text is drawn in a font's regular face now (#470).
- **"socket timeout" from some HTTPS servers.** `put url` to a server
  that sends a TLS 1.3 session ticket with its handshake (Caddy and
  other Go servers) never sent its request, and a large HTTPS `post`
  could end with no reply; both go through now (bwmilby) (#463).
- **A white button in a dark snapshot on a Mac.** In the dark
  appearance, `import snapshot from` a button draws it dark, as the
  screen shows it (a known issue of 0.2.7) (#473).
- **A selection too light to read in the Message Box.** The selection
  there is drawn in the Script Editor's highlight colour (a known issue
  of 0.2.7; bwmilby) (#439).
- **Menus with nothing to read in the dark.** Standalone Settings'
  "UAC Execution Level" menu, the Object Library's library menu and a
  few more kept black words of their own, which the dark window
  swallowed; on a Mac the Script Editor's handler menu did too. They
  are drawn in the theme's colours, and so are the "Required", "Used"
  and "n/a" headers of the Android and iOS cards. The property names
  of Preferences > Debug Properties were blue on blue on a Mac and on
  Windows, and can be read (#483).
- **Replicate in the dark.** Edit > Replicate's labels, numbers and
  buttons were black on the dark window; they are drawn in the theme's
  colours, and so are the Printer Chooser's. The print dialog's two
  white boxes, which took the dark appearance's white words, are drawn
  as the theme's fields (#484). Both of these came out of looking at
  every IDE screenshot, and at the windows the screenshots do not
  show, before this release; a check now reads every IDE window's
  controls for a colour that the dark or the light window hides.
- **Shapes that changed places in the Tools palette.** On some Linux
  disks Speech Bubble stood where Rectangle stands, and Rectangle
  last: the shapes had no place of their own and stood as the disk
  listed their files. They stand the same everywhere now, as they
  always did on Windows and macOS (#490).
- **A note that sent you to Java 8.** With no JDK found, Preferences >
  Mobile Support named Java 8's installers, which today's Android
  tools do not run on. It names JDK 17 (#483).
- **A script library that built and did nothing.** The Extension
  Builder says why in its log: the first compile error by its line,
  docs with no library block or Version line, a main file that is not
  a stack (Skids) (#468).
- **A server session that started over.** The Server could cut the
  last character off the last cookie's value, so a session's second
  request could begin a new session (#449).
- **Sparks that turned round in Home.** On a slow computer a long
  frame could send the Move page's sparks backwards (#454).

What a script can see since 0.2.7:

- On Windows, `systemAppearanceChanged` is sent, once for each change;
  it was never sent there before (#465).
- On Windows, plain text in a font family that has a Medium (weight
  500) face is drawn in its regular face, as on macOS and Linux: Source
  Code Pro in the IDE, a family your stack loads with all its weights,
  and a few system families such as Yu Gothic. A family without a
  Medium face is drawn as before (#470).
- On a Mac in the dark appearance, a snapshot of a push button,
  checkbox, radio button, option menu or combo box has the dark
  appearance's face, as the screen shows it. The light appearance, the
  screen and printing are as before (#473).
- In an HTML5 standalone, `open socket to` a ws:// or wss:// address
  works; any other socket still fails with "not supported" (#462). In
  the web engine `the screenDepth` is 32, as on the desktop, where it
  was 0 (#453).
- In an HTML5 standalone built with Desktop fonts, and in the Stack
  Player, Arial, Helvetica, Times, Courier and the like are drawn in
  fonts of their width and are in `the fontNames`; a standalone built
  with the default is as before. A font from the Copy Files pane is
  read from the standalone's fonts folder whatever `the defaultFolder`
  is; it was found only at startup (#460).
- A HyperCard stack's XFCN that the library does not answer gives
  empty, where a script stopped at it; stacks imported before keep the
  library they were given (#445).
- A stack you set up for Android from now on is built with
  OXT-Beyond's own engine. The one known difference for an existing
  script: a `wait` that Android ends by destroying the app's screen
  throws "wait: aborted", where LiveCode 9.6.3's engine hangs (#458).
  Three new standalone settings: "android,adaptive icon",
  "android,adaptive icon background" and "android,themed icon" (#457).
- `revIDEPropertiesInfoOfSection` asked for one section gives that
  section's rows; it stopped with "can't find handler" (#447).
- The MySQL and PostgreSQL drivers keep their error texts; a MySQL
  connection keeps latin1 unless the script sets another character
  set, and uses TLS only when asked (#452).
- In the IDE's own Replicate, Printer Chooser and Menu Builder style
  chooser stacks `the foregroundColor` of the stack reads empty, and so
  does `the backgroundColor` of the print dialog's "Pages" and file
  name fields, so they follow the theme. The Printer Chooser and the
  print dialog can be copied into a Linux standalone, where they now
  follow the desktop's appearance (#484).
- Inside the IDE, the entries of `revIDEGraphics()` and
  `revIDEGraphicTools()` carry an `order` (#490).

A standalone built for another platform runs on this release's engine:
the runtimes that every package carries for the other platforms are
rebuilt from it, with the Android runtime's Java layer and OXT-Beyond's
own Android engine from the same source (#491).

Known issues of this preview:

- Nova Rescue's new tilt is tested with made-up sensor readings and
  has not had a pass on a real phone yet, and the pause of about a
  second reported around sector 3 on an iPhone could not be reproduced.
  A report from a phone is welcome.
- No Android app with an .aar has been built in our checks yet (#482).
- On macOS, a TERM signal (`kill`, `killall`) may not quit OXT-Beyond
  or a standalone, or may crash it: the engine runs the shutdown
  messages inside the signal handler. Quit from the menu, the Dock and
  at logout are not affected. This is old, and is on the list for a
  later preview.

#### 0.2.7: Make It So

OXT-Beyond 0.2.7 "Make It So" is the stable release that the Bug Hunt
made. The hunt began with 0.2.7-rc.6 on 20 October, and nineteen rounds
of release candidates followed, to 0.2.7-rc.6.19 on 8 November; each
round squashed what the testers on the OpenXTalk forums found, and the
notes of every round are below. Thank you, bug hunters. This release
has everything in 0.2.7-rc.6.19, and squashes the last of the forum's
finds:

- **An icon chooser you couldn't read in the dark.** The Inspector's SVG
  icon chooser drew black icons on the dark card; in the dark
  appearance its icons and names are light grey and its frame,
  scrollbar and popup dark, and in the light appearance it is as
  before. A widget can now ask whether it is drawn dark (bwmilby)
  (#422). On Linux with a dark GTK theme, where the IDE is dark while
  the systemAppearance stays light, the chooser asks the widget for
  its dark colours too (#438).
- **Olive and navy words in a dark Message Box.** The script typed in
  the Message Box kept the colours of the appearance it was typed in, so
  after a switch to dark its words were dark on the dark field, and
  after a switch back light on white. It is coloured again on every
  switch, with the Script Editor's colours, and so is a line recalled
  from its history (#424).
- **HyperCard options that looked off when they were on.** In the
  menus the engine draws (on Linux, in the web IDE and in Windows'
  classic look), a submenu's ticks and radio dots were never drawn
  when its menu's top level had none, so File > Import Stack's
  HyperCard options looked off whatever they were set to. Such a
  submenu now shows its ticks; every other menu, and macOS's menus, are
  drawn as before (#425).
- **Icons lost in the Mac's dark appearance.** The Extension Manager's
  icon for each extension was the colour of the dark selected row, and
  the Project Browser's Refresh arrows stayed black on the dark window.
  Both can be seen now, and the arrows follow a switch between light
  and dark; the light appearance, and Linux, are as before (bwmilby)
  (#433).
- **No "menu" style in the Inspector.** The Property Inspector's Style
  menu for buttons offers "menu", so a push button becomes a popup,
  pulldown or option menu without a script, and a menu button shows its
  Style row, so it can be turned back (OpenXTalkPaul) (#434).
- **A Home that was slow on a low-powered computer.** Home builds the
  first page of its tour as it opens and each other page the first
  time it is shown, where it built all six, some 550 controls, before
  its window came up. On a computer that takes longer than 16
  milliseconds to draw a frame, Home, the Academy and Learn now wait
  as long after each frame as it took, so about half of the time is
  left for clicks, keys and your own stacks; their animations move as
  far in fewer frames. A computer that draws a frame in 16 milliseconds
  or less draws as many frames as before, and every page looks and
  works as it did (#436).
- **Android apps boxed in by the bars.** A stack can be drawn edge to
  edge, as current Android apps are: tick **Edge to edge** on the
  Android card's Status Bar row, and on Android 11 and newer it fills
  the screen under see-through status and navigation bars, and
  `the effective working screenRect` is the part they leave uncovered.
  A stack that doesn't tick it is built as before (#432).
- **OXT-Beyond's own Android engine only by script.** The Android
  card has an **OXT-Beyond engine (preview)** box, which builds the
  stack with the Android engine built here instead of LiveCode 9.6.3's;
  a stack that never ticks it is built with 9.6.3's, as before (#426).
- **Android apps that hung on a density change.** An app could hang
  with a black screen when Android made it again, for a display size or
  density change, while it was drawing; it now lets the engine finish
  first (#431). With OXT-Beyond's own Android engine, a `wait` that
  Android interrupts that way now ends at once, so Android no longer
  calls the app not responding (#427).

The release's name is a wink: you say what you want, in xTalk, and
make it so. The splash, the Windows installer and the release banner
wear its art, as the 0.2.7 promo does: the logo in a burst of gold
streaks on a navy sky, and the line "Say it in xTalk. Make it so."

What a script can see, since 0.2.7-rc.6.19: with OXT-Beyond's own
Android engine (the preview, chosen by the box above or the
"android,engine" setting), a `wait` that Android ends by destroying the
app's screen throws "wait: aborted", and the rest of that handler no
longer runs (#427); with LiveCode 9.6.3's engine the app hung there.
A stack built with **Edge to edge** ticked gets the whole screen as
`the screenRect` (#432). The icon picker widget has a new property,
`darkIcons`: false unless a script sets it, and not saved with a
stack; set to true, the widget draws its dark colours whatever the
systemAppearance (#438). No other change is meant to be seen by a
script.

Behind the scenes, the web IDE tour checks the Message Box's colours
across a switch (#424) and File > Import Stack's ticks (#425); the IDE
tour checks a submenu's ticks in the menus the engine draws on Linux
(#435), the icon chooser (#422) and the Inspector's own chooser by
the colour of its card as drawn (#438), the Extension Manager's icons
and the Refresh arrows (#433) in the dark, makes menu buttons through
the Inspector (#434) and clicks the Android card's new boxes (#426,
#432); a Linux check opens Home and fails when it builds more than
its first page or, made slow, keeps a core busy (#436);
the Android checks run an app that redraws its whole screen through
five density changes (#431), check a stack drawn edge to edge on both
emulators (#432), tap a permission dialog's Allow again when a tap is
lost (#428) and build the App Bundle again when GitHub's release host
refuses bundletool (#430); the Android Java layer is checked against
Android 5.0, the oldest an app can ask for, so a call of newer Android
that nothing keeps from an old phone fails the build (#437); the
Android engine's check runs this tree's engine in place of the
release's (#427); a test of the CI scripts that failed now and then
is fixed (#435); the CI checks download
actionlint through GitHub's API (#429); and the runtimes every package
carries are rebuilt from this release's engine.

#### 0.2.7-rc.6.19: the Bug Hunt, round nineteen

OXT-Beyond 0.2.7-rc.6.19 has everything in 0.2.7-rc.6.18. This round
puts a puzzle book for phones in the Stack Player, lets an Android app
be built with OXT-Beyond's own Android engine, and squashes what the
forum found since rc.6.18; it is meant to be the last release candidate
before 0.2.7. Here is each change, listed as the bug it squashes:

- **Nothing calm to play on a phone.** Puzzle Almanac is a daily puzzle
  book for phones, and a calm one for a child: a Number Place of 4, 6
  or 9 squares a side that never needs a guess, with notes, a hint and
  undo, and a Hidden Word of 4, 5 or 6 letters in six tries, whose
  tiles carry a mark as well as a colour. There are new puzzles every
  day, the same for everyone, stickers to collect (thirty animals, then
  gold stars), and Practice for as many more as anyone likes, with no
  clock and no score. It fits a phone upright or turned, the keys alone
  play it on a computer, and it is in the Stack Player, in Home's
  gallery and on a page of its own in the website's web stacks gallery,
  where a phone opens it on the whole screen. Its pictures and sounds
  are Kenney's (CC0), its font is Atkinson Hyperlegible and its words
  are ENABLE's (#410).
- **Android apps stuck with an engine from 2019.** A stack can be built
  with OXT-Beyond's own Android engine, built from this repository with
  a current NDK, instead of LiveCode 9.6.3's: `set the
  cRevStandaloneSettings["android,engine"] of stack "<name>" to
  "beyond"`. The runtimes every package carries hold it beside 9.6.3's,
  in `Runtime/Android/Beyond`. LiveCode 9.6.3's engine stays the
  default, and a stack that names no engine is built as before (#413,
  #416).
- **Android apps that crashed after a density change.** When Android
  made an app's screen again for a change such as the screen's density,
  and called that screen before the app had started again, the app
  crashed; it now goes on (#415).
- **An IDE that hung at launch on macOS Catalina.** On macOS 10.15 the
  IDE hung after its menu bar showed, and no cause could be found
  without a Mac that old. OXT-Beyond, and the standalones it builds for
  the Mac, now need macOS 11 Big Sur or later on Intel Macs too, as on
  Apple Silicon (10.13 High Sierra before); on an older macOS the app
  says so instead of hanging. A stack for a Catalina or older Intel Mac
  must be built with 0.2.7-rc.6.18 or earlier (#420).
- **Code in the wrong font in the Script Editor.** On Linux, fonts a
  stack loads with `start using font file` were neither in the
  fontNames nor drawn, so the Script Editor showed code in a fallback
  face instead of the IDE's Source Code Pro. On Windows, a loaded font
  could be drawn in another loaded font's face, varying from launch to
  launch. On both, each loaded font is now listed and drawn as itself
  (#420).
- **Names you couldn't read on a selected Project Browser row.** On
  macOS and Windows they were blue on the blue selection, in the light
  and dark appearances alike; they are white again, as LiveCode drew
  them, and black on the grey of a list that doesn't have the focus
  (bwmilby). In the web IDE a selected row's names are white on its
  blue, and so are the App Browser's, and the Project Browser's Refresh
  button shows its arrows and names the right window in its tooltip
  (littlenemo) (#412, #420).
- **A drag and drop that took two Undos.** In the Script Editor, the
  first Undo after dragging text to a new place deleted it, and only a
  second put it back where it came from; one Undo now takes back the
  whole move. Fields in your stacks are unchanged (Skids) (#421).
- **Widgets that didn't show in the Tools palette.** A widget installed
  or uninstalled, with the Extension Builder or the Extension Manager,
  shows or goes in the Tools palette at once, as in LiveCode, instead
  of after a restart. The Extension Manager's selected row can be read
  in the dark appearance too (bwmilby) (#417).
- **Black tooltips in a dark browser.** In the web engine, a tooltip's
  text is white on its dark background when the browser is dark, so
  the web IDE's tooltips and a stack's can be read (bwmilby) (#414).
- **A "same name" dialog when a sample stack opened.** Launching an
  extension's sample stack once the Project Browser had been opened
  asked about a stack of the same name already open; it now just
  opens. And a saved stack that a script deletes stays deleted, where
  the Project Browser read it back from its file (#420).
- **A game that could stall a browser's sound.** Wobble Forts plays at
  most six sounds at once in a browser: a falling fort asked for many in
  one moment, and WebKit (Safari's engine) on Linux stalled for about
  30 seconds after such a burst (#420).

Behind the scenes, the IDE tour reads Source Code Pro among the
fontNames and loads and unloads font files on every platform, selects a
Project Browser row and reads its names, and on a Mac puts the IDE in
the background without the Finder and measures a button's dark face on
the screen (#412, #420); the IDE tests check widget installs in the
Tools palette (#417), a sample stack's launch and a deleted stack
(#420), and the Script Editor's undo after a drag (#421); the release
notes say where the Android runtime's parts come from, from the
runtimes asset's own record (#420); the Android builder's checks
target the API the installed runtime asks for (#418) and count a crash
in an app's first process as the app's (#415); the Android engine's
workflow makes its four builds one runtime and runs that on the
emulators, and the runtimes asset can carry it (#413, #416); the CI
checks have time to finish (#419); the Mac check of the extensions'
native libraries holds each to its own floor (#420); and the runtimes
every package carries are rebuilt from this release's engine, with
OXT-Beyond's own Android engine beside LiveCode 9.6.3's.

#### 0.2.7-rc.6.18: the Bug Hunt, round eighteen

OXT-Beyond 0.2.7-rc.6.18 has everything in 0.2.7-rc.6.17. This round
puts two games made for phones in the Stack Player, brings Android
standalones up to what Google Play asks of an app today, gets a stack's
sounds back out as files, and squashes what the forum found since
rc.6.17. Here is each change, listed as the bug it squashes:

- **Not enough to play on a phone.** The Stack Player has two new games
  made for phones. In Nova Rescue you drag a finger to fly, rescue the
  drifting crews for a growing bonus, dodge meteors and raiders, and
  beat a mothership every fourth sector. In Wobble Forts, built on
  Box2DXT, you pull back and fling the round Bloops at the Grumps'
  wobbly forts of wood, glass, stone, metal and TNT: fifteen forts in
  three lands, with a boss at the end of each. Both fill a phone's
  screen upright or turned, use Kenney's CC0 pictures and sounds, are in
  Home's gallery, and have a page of their own in the website's web
  stacks gallery, where a phone opens them on the whole screen (#401,
  #403).
- **Android apps that Google Play would turn away.** Google Play asks
  new apps and updates to target Android 16 (API 36), and takes a new
  app as an App Bundle. A package now targets API 36, and a stack can
  ask for an App Bundle (.aab) beside its package with the new "App
  Bundle" box on the Android card of Standalone Settings. The bundle
  holds what the package holds and is signed with the package's key;
  the builder warns when that is the debug key, or none, which Google
  Play refuses. The first bundle build downloads Google's bundletool
  (checked by its SHA-256) into the IDE's cache folder, and needs aapt2
  from the Android SDK's build-tools. A stack can pin its target API
  with its "android,target sdk" setting, from 33 to 36. A stack that
  never ticks the box is built as before (#395, #397, #400).
- **An Android runtime from 2019.** Standalones now carry the Android
  runtime's Java layer built from OXT-Beyond's own source instead of
  LiveCode 9.6.3's, which is what lets the fixes below reach your apps.
  The Android engines themselves are still LiveCode 9.6.3's (#393).
- **Android apps that closed when you changed the font size or the
  language.** Android makes an app's screen again when the user changes
  the font size, bold text or the language, attaches a keyboard or
  resizes the window, and on Android 11 and newer the app closed. It
  now goes on through those changes. For a change no app can be told
  of, such as the display size, it starts again instead of closing, and
  once its stack quits, opening the app again starts it afresh. On
  Android 10 and older, where those changes started the stack again, it
  now goes on as it does on newer Android (#405).
- **Notifications that never showed on Android 12 and newer.**
  mobileCreateLocalNotification schedules the notification and answers
  its id there, where it answered nothing. A new "Post Notifications"
  box among the Application Permissions makes the app ask the user, the
  first time it schedules one, so that Android 13 and newer show it
  (#393, #394).
- **Pictures that wouldn't save on Android 10 and newer.**
  mobileExportImageToAlbum adds the picture through Android's media
  store, as Android asks there; writing the file failed on Android 10,
  and on 11 and newer when another app's picture had the name. On
  Android 13 and newer, an app that ticks "Write External Storage" gets
  its external folders and saves to the album again (#394).
- **The back button on Android 16, and stacks under the bars on 15.**
  An app that targets API 35 or 36 still gets backKey on Android 16,
  and its stack is kept out of the status and navigation bars, the
  camera cutout and the keyboard, so it has the area it had (#395).
- **Keyboard messages that came late on Android.** keyboardActivated
  and keyboardDeactivated are sent when the keyboard shows or hides,
  not at the next event (#393).
- **A stack's sounds that you couldn't get back out.** `export
  audioClip "x" to file "x.wav"` writes a clip as a WAV, AIFF or AU
  file (by `as wave`, `as aiff`, `as ulaw` or the file's extension), so
  the sounds the HyperCard importer brings in, and any other imported
  sound, can be got out of a stack again; `export videoClip` writes the
  file a video clip came from. These lines didn't compile before
  (OpenXTalkPaul) (#391).
- **Default buttons that went blank on a Mac.** After a script launched
  another app, every default button of the stack was white on white:
  in the background the Mac draws a default button plain, without its
  accent colour, and its label stayed white. The label is white only
  while the app is active now, and in the background it has the
  button's own text colour, as any other button's has (Skids) (#406).
- **An App Browser that hid in the Plugins menu, with tiny icons.**
  Tools > Application Browser is back, under Project Browser, and opens
  and closes it (it stays in Development > Plugins too). Its icons are
  drawn sharp at 20 points for each stack, card, clip and control, dark
  grey on a light window and light grey on a dark one, and the
  triangles that open a stack are triangles on every platform
  (richmond62) (#390).
- **A web page that sat blank while it loaded.** An HTML5 standalone
  can show a splash image while the engine and the stack download and
  start: the new Splash setting in the Web pane of Standalone Settings
  puts an image in the middle of the window, on the page's colour, with
  what is loading under it. A stack without one gets the page it got
  before (bwmilby) (#398).
- **A Mobile Web library that kept laying out after a reload.**
  Unloading the library, as the IDE does when it reloads its extensions,
  now forgets the stacks `mwResponsive` lays out, as it was meant to
  (#385).
- **SQLite 3.51.3.** The SQLite driver and the web engine use SQLite's
  last 3.51 patch release, with its fix for a database corruption bug
  when a WAL file is reset. Values come back exactly as before; 3.53
  and later would change the text scripts get for real numbers, so they
  aren't used (#396).
- **Older libsodium and OpenSSL in the xTalk Suite.** SodiumXT carries
  libsodium 1.0.22 on every platform, and TorrentXT and dataChannelXT
  carry OpenSSL 3.5.9 on macOS and Linux, as the engine does; their
  scripts and behaviour are unchanged (#408).

Behind the scenes, about fifty everyday things a person does are
clicked through the IDE's own windows on every build, light and dark
(#363); both new games are played on emulated phones, in Chromium and
in WebKit (Safari's engine), on every build (#401, #403); a draft pull
request runs its platform builds once it is marked ready (#386); the Android builder's checks keep their emulators awake,
tap Allow on Android's permission dialogs, check the target API, the
back key, the bars, the album, a font size and a density change, an app
opened again after it quits, and App Bundles installed as Google Play
does, on Android 13 and on Android 16 (#384, #394, #395, #397, #405);
they answer another app's "isn't responding" dialog and wait out the
emulator's slower steps (#404); the IDE tour checks the App Bundle box
(#400), the App Browser's icons and its Tools menu item (#390) and, as
its last step on a Mac, puts the IDE in the background
and reads a default button's label there (#406); the Android engine
itself is built here with a current NDK for all four architectures and
checked as Android takes it (#402), and it now runs: both probes are
built with it and run on the Android 13 and 16 KB page emulators, though
packages still carry LiveCode 9.6.3's engines (#407), and an app built with
it no longer hangs when Android destroys its activity while a script waits
or the engine draws (#411); a test pins the text SQLite gives scripts (#396); a
check finds any handler that uses a script local declared below it
(#385); and the runtimes that every package carries are rebuilt from
this release's engine, with the Android Java layer built here (#393,
#409).

#### 0.2.7-rc.6.17: the Bug Hunt, round seventeen

OXT-Beyond 0.2.7-rc.6.17 has everything in 0.2.7-rc.6.16. This round
set out to squash every bug still open before 0.2.7 is called stable,
so here is each change since then, listed as the bug it squashes:

- **Buttons that took the card's colour in the web IDE.** On a coloured
  card, a push button, a default button and a tab panel with no colour
  of their own filled themselves with the card's colour in the browser,
  where Windows draws them in the theme's face. They now take the
  theme's face on the web too, in a light or a dark browser, enabled or
  disabled, wherever their words can be read on it; rectangle buttons,
  buttons with a colour of their own, and white words on a dark card keep
  the card's colour. Only the drawing changes: a script still gets the
  same backgroundColor (TerryL) (#372).
- **A dark menu item you couldn't read on Linux.** In a window with a
  dark colour of its own, the hilited item of a menu drew its words in
  that dark colour on GTK's selection blue. It now uses the theme's
  hilited words (white), as menus on the theme's own colour do; a light
  window's colour, which reads fine there, is kept (#372).
- **A main window that wouldn't minimize on Windows 11.** A click on the
  IDE's menu bar's minimize button did nothing: Windows kept the title
  bar it had laid out while the window faded in at start, with its
  buttons one place off. A window with a title bar that stops being
  translucent is now made again in the same place, as one that starts
  being translucent always has been, and the new window stays the active
  one, so no stack is suspended or resumed and a stack that hid itself
  stays hidden. A script can see one thing: such a stack gets a new
  windowID when its blendLevel goes back to 0, as it already did when
  its blendLevel went above 0 (#380, #389).
- **An App Browser that listed itself.** The App Browser showed itself
  among your stacks, and so did three more of the IDE's own: the Card
  Navigator and the two stacks that Learn and Home read their lessons and
  guides from. Their names don't begin with "rev", so the IDE took them
  for yours. They are the IDE's stacks again, by name and by their files
  in the IDE's folders; a stack of yours with the same name is still
  yours (OpenXTalkPaul) (#372).
- **Small, faint text in the App Browser.** Its lists of stacks, cards,
  controls and clips are in 13-point text instead of 11, and its names
  are dark grey on a light window instead of a mid grey that was too
  faint to read comfortably; on a dark window they stay light grey. A
  size or colour you set yourself is kept (richmond62) (#372).
- **A Box2D body that wouldn't be grabbed.** In Learn Box2D, a quick
  press and drag on a busy machine could grab nothing: the lesson looked
  for a body where the mouse was when it got round to the press, not
  where you pressed. It now looks where you pressed (#372).
- **Windows that flashed while the IDE started.** The Tools palette and
  the Message Box came up for a moment and went again while the splash
  was showing, most visibly on Linux. They now stay hidden until the IDE
  shows them, and every other palette opens as before (LittleNemo)
  (#369, #375).
- **A Script Editor that opened at two different widths.** On a screen
  under 1250 pixels wide, the Script Editor opened narrower than its own
  minimum the first time, and Windows sometimes widened it as it showed,
  so on a 1024 by 768 screen it opened 410 wide one time and 500 the
  next. The first time, it now opens at least at its minimum (500 by
  250) as far as the screen allows; a size kept from before is used as
  it was (#370).
- **Inclusions in a different order every time.** Standalone Settings'
  Inclusions pane listed its rows in the order the extensions happened
  to load, which changed from one run to the next. They are now A to Z,
  the same every time. In the dark appearance the ticked rows were
  nearly invisible under their white names; they are drawn in a dark
  version of the selection colour now. Which inclusions a stack has, and
  what is saved, are unchanged (#366).
- **Preset stack sizes hidden on a first run.** File > New Stack's preset
  sizes are shown the first time the desktop IDE runs. An IDE that has
  run before keeps your setting, and the web IDE keeps them hidden, as
  the list is too wide for a phone's page (richmond62) (#374).
- **A Responsive Starter that stopped on its second save.** Saving a
  second place stopped with "can't find background", and the Saved card
  didn't show its places' names and words. Both work now, with or
  without the Mobile Web library. On an iPhone turned on its side, the
  library reads the safe area again once it has changed, so a control
  near the notch moves out of it (bwmilby) (#379).
- **A pinch that walked the dot off the pad.** On the Phone Starter's
  Gestures pad, a pinch sized the dot round its corner, so it walked up
  and to the left and off the pad. It now sizes round its own centre,
  two fingers moved together move it, and it stays on the pad (bwmilby)
  (#382).
- **A Phone Starter that didn't fit an iPhone's Home Screen.** Saved to
  the Home Screen and turned on its side, the Phone Starter left a gap
  on the left and lost its right edge, and once turned back, its
  footer sat where a browser's toolbar would be, with black under it.
  It fills the screen either way now, and so does any stack the Mobile
  Web library makes as big as the page (bwmilby) (#387).
- **A guide that named the wrong folder.** Deploying Your Application,
  the specialFolderPath entry and the Stack Player's README said a web
  standalone's home folder is /livecode. It has been /openxtalk since
  0.2.7-rc.6.2 (/livecode still links to it), and they say so now. The
  Stack Player's errors about a stack in its library show the stack's
  name without the folder again (bwmilby) (#381).
- **A wrong name in the Dictionary.** The Tile widget's label is its
  tileLabel; its page said titleLabel (#376).
- **No course to learn xTalk from on the website.** The website has
  Lessons: a course in 83 lessons, from the first line of a script to
  xTalk Builder extensions and shipping a program, with over 600
  examples to copy and run, a try-it-yourself with a solution in every
  lesson, and a search. The lessons about objects build their cards the way a beginner
  does, with the Tools palette and the Property Inspector. Its last
  level, Extensions, covers the extensions that come with OXT-Beyond:
  the xTalk Suite, the text, QR code, SVG, time zone, web server and
  sign-in libraries, and the widgets (#371, #376).
- **A repository that was hard to find your way into.** The README opens
  with a front page (links, screenshots, highlights) and a table of
  every version's notes, there is a code of conduct and a SUPPORT page,
  and the bug form knows Linux arm64, browsers and Android (#368).

Behind the scenes, every example in the new lessons runs on the engine
and must put exactly what its page shows; the web check draws a
coloured card in a light and a dark browser and reads its buttons off
the screen; a check runs the Mobile Web library's page code with the
sizes an iPhone gives a Home Screen app, turned both ways; the IDE
tour reads a hilited menu item in a window of its own dark and light
colour, opens and checks the App Browser, fails when
any of the IDE's own stacks is listed among the user's, imports a
HyperCard stack from a disk image, and moves a window that would sit
under the Tools palette; the Windows, macOS and Linux builds watch the
IDE start for windows that come and go, and know a window the engine
makes again in either order; the Windows builds check that every
stack's title bar is as tall as a plain stack's, and that a window
going opaque suspends no stack and shows no hidden one; Learn Box2D's
mouse check holds the engine while it presses and drags; the Android
boot tests keep a clock of their own; new IDE tests cover the Script
Editor's first size, the Inclusions order and colours, the preset sizes
and the startup palettes; a check holds the deploying guide to the web
engine's home folder; the Android runtime's Java layer is built from
this repository's sources and checked against the shipped one (it ships
in a later release); and the runtimes that every package carries for
the other platforms are rebuilt from this release's engine (#366, #367,
#369, #370, #372, #373, #374, #375, #376, #377, #379, #380, #381, #382,
#387, #388, #389, #392).

The Android bug found last round is still open: an Android app made
with OXT-Beyond closes when Android makes its screen again without
ending the app, as after a change of font size or language. Fixing it
needs the Android engine built here; this round's Java layer is the
first step.

#### 0.2.7-rc.6.16: the Bug Hunt, round sixteen

OXT-Beyond 0.2.7-rc.6.16 has everything in 0.2.7-rc.6.15. In the spirit
of the Bug Hunt, here is every change since then, each listed as the bug
it squashes:

- **A phone stack that only fitted phones.** The Mobile Web library lays
  one stack out for a phone, a tablet and a desktop: mwLayoutClass and
  mwSetBreakpoints say which the window is, mwResponsive sends
  layoutChanged when it changes, layout rules kept on the controls
  (mwLayout custom properties, followed by mwApplyLayout) place them for
  each, mwFlow reflows a grid, and mwPointer and mwAppearance say
  whether there is a mouse and whether the look is dark. The Responsive
  Starter, in Home's gallery and the Stack Player, is a stack to copy
  made with it: a tab bar on a phone, a rail on a tablet, a sidebar on a
  desktop, a grid that reflows, details in a sheet or a pane, and a dark
  look. The new guide "Stacks for Every Screen" shows how. A stack that
  uses none of it is laid out as before (#350).
- **A phone stack that couldn't use the phone.** The Mobile Web library
  gives each finger its own touchStart, touchMove, touchEnd and
  touchRelease; reads the location, heading, acceleration and rotation
  rate (mwStartSensor); takes a photo from the camera or the library
  (mwPickPhoto); opens the share sheet (mwShare); keeps the screen on
  (mwKeepAwake); and hides the browser's bars (mwFullScreen). Each does
  nothing on a desktop, and says "not from a tap" when the browser needs
  a tap first. The Phone Starter has a Phone card that uses them, and the
  new guide "Stacks for Phones" shows how. "Search for required
  inclusions" finds the library in a stack that calls it (#348).
- **A blank page where a stack should be.** When the engine stops in a
  browser (out of the stack space an iPhone or an iPad gives a page,
  WebAssembly turned off by an iPhone's Lockdown Mode, a browser older
  than Safari 15 and iOS 15, or a damaged engine file), an HTML5
  standalone and the Stack Player say which instead of showing a blank
  page. On a phone, the Stack Player gives a stack the whole screen,
  with a button back to the library (#348).
- **A stack with a frame around it.** The bare player, at play/ beside
  the Stack Player and on the website, shows a stack and nothing else:
  no bar, no window, no library, in the middle of the page or at its top
  left. It plays a stack of the same site (?stack=) or one of the
  player's samples (?play=). On a phone it gives a Mobile Web stack the
  whole screen and keeps it out of the notch; on a desktop it shows a
  stack at its own size, as the Stack Player does. The Stack Player's
  own page on a desktop is unchanged (LittleNemo) (#349, #355).
- **Android packages that wouldn't install.** Test builds and "Sign for
  development only" builds are signed with the Android SDK's debug key,
  as LiveCode's builder signed them (before, they were not signed at
  all); "Sign with my key" builds keep the v2 and v3 signatures Android
  11 and newer need, and their passwords no longer go on apksigner's
  command line; an app with a push sender ID installs on Android 12 and
  newer (its push receiver says android:exported="true"); and a stack
  whose Android card opens with no architecture saved gets arm64 ticked
  beside armv7. The builder makes its packages without zip, sh and find,
  so it builds on Windows, finds a keystore chosen there, and runs the
  SDK's tools with the JDK of Preferences even when JAVA_HOME names an
  older Java. It takes an SDK whose platform is newer than Android 13,
  warns about what Google Play or Android 12 would refuse, and says what
  an SDK lacks and how to install it (#353).
- **No page for the extensions.** The website has an Extensions page
  with a card for each xTalk Suite extension OXT-Beyond ships built in
  (SodiumXT, TorrentXT, enetxt, DataChannelXT, Box2Dxt, CoinXT, OnionXT,
  NostrXT), with what it does, its repository and a download button for
  each of its .lce packages from the suite's newest release that has
  them (a link to the suite's releases until there is one), and cards
  for the xTalk Assistant and the xTalk MCP Bridge with their .lce
  packages (#351).
- **A Responsive Starter cut off on an iPad.** On a tablet, the Stack
  Player and the bare player give a stack made with the Mobile Web
  library the whole screen, so the Responsive Starter is laid out as a
  tablet's instead of opening at its desktop size and cut off at the
  right. Every other stack opens on a tablet as before, at its own size
  (#361).
- **A pattern the Inspector's Clear couldn't take away.** The Clear
  beside a colour is enabled when the row's fill is a pattern, and takes
  the pattern away with the colour, so a pattern no longer needs the
  right-click menu to remove (LittleNemo) (#356).
- **Black words on grey in the Script Editor.** The built-in light
  colour scheme on a dark editor background, or the built-in dark one on
  a light background, gave black text on grey. Each now loads the other
  for the background drawn, keeping the saved scheme's name; custom and
  other named schemes are unchanged (richmond62) (#357).
- **A grey box in the Menu Builder.** On macOS's dark appearance, a light
  grey box sat after the option menus of the menu's and the item's
  Mnemonic letter. Each was an empty button whose icon no stack has;
  both are transparent now, keep their tooltip and draw nothing on any
  platform (#358).
- **Menu words you couldn't read on Linux.** In a window with a colour
  of its own, a menu's items took the theme's text colour: light grey on
  a light window in a dark theme, dark grey on a dark one in a light
  theme. Where the theme's text cannot be read on that colour, the words
  are drawn black or white by it, as the item's tick is; menus on the
  theme's colour are unchanged (#359).
- **A blank Dictionary on Windows.** LiveCode's Dictionary could open
  blank, in its window's own colour, when it opened where it was last:
  its page was fitted to the window only when the window changed size.
  It is fitted once the window is open (#360).
- **Option menu lists you couldn't read.** On Windows, Linux and the web,
  an option menu's or a combo box's list took the theme's list colour
  and the button's words, so light words on a dark button were light
  grey on white (SVG Lab's dark look on the web), and black words were
  black on Windows' dark list. Where the two cannot be read against each
  other, the list takes the button's background colour, or else the
  theme's words; every list that could be read is drawn as before, and
  the Mac's lists are unchanged (#360).
- **A stack that wouldn't leave memory.** If the Project Browser had
  been opened while a stack was still unsaved, even if it was closed
  again, File > Close and Remove From Memory left that stack in memory
  once it was saved: the browser, which keeps listening when closed,
  looked the stack up in a way that read it back from its file. It now
  looks only for the stack's own row; with none, an open browser lists
  what is in memory again and a closed one does nothing. 0.2.6 did the
  same (#362).
- **An App Browser that missed changes.** The App Browser (the
  Application Browser) never heard about new, renamed or removed stacks:
  the IDE still sent its news to the browser's old name, so a stack
  removed from memory stayed listed until Refresh. The open browser now
  hears it, leaves out the IDE's own File Selector, and its names can be
  read on a dark window. A stack of yours named "App Browser" or "File
  Selector" is not mistaken for the IDE's. 0.2.6 did the same (#364).
- **A hidden error on every stack open.** The extension library failed
  quietly each time a stack opened while no extension's sample stack was
  opening; only an IDE run from the source showed it, as an ERROR line
  in the Message Box. Now it returns at once in that case, and nothing
  else changes (#365).

Behind the scenes, the Responsive Starter is checked in a browser on an
iPhone, an iPad and a desktop, light and dark, with a notch, turned on
its side and in a narrowed window; the bare player is opened by the
player's check, which reads the drawn stack from its screenshot (at its
own size on a desktop, to every edge on an iPhone), and held at rest by
the site's; the new "Android builder"
workflow builds packages with the released builder and with this one on
Windows, Linux and macOS, checks their signatures, alignment and
android:exported, compares them file by file, and on Linux runs them on
an Android 13 emulator and on one with 16 KB pages; the player's check
opens the Responsive Starter and 2048 on an iPad, portrait and
landscape, the one drawn to the window's corners and the other exactly
where and how big it was before; the IDE tour clears a pattern with the
Inspector's Clear and fails on a Menu Builder button that draws only a
bare box; the editor theme check covers a saved dark background in a
light appearance and a light one in a dark appearance; the IDE tour
draws a menu in a window of its own colour under three dark GTK themes
and reads the Dictionary's page off the screen; the web check reads
option menu lists on a light and a dark page; the IDE's tests remove
a saved stack from memory with the Stack Inspector open on it and after
the Project Browser was opened and closed, or left open; new IDE tests
watch the App Browser hear about new, renamed and removed stacks and
send a stack open past the extension library without an error; the
changelog check refuses a fragment that was folded already; the WebKit
checks fetch their browser's packages with a time limit and keep them
in a cache, so a slow mirror no longer holds them past their time; and
the runtimes that every package carries for the other platforms are
rebuilt from this release's engine (#348, #349, #350, #353, #354, #355,
#356, #357, #358, #359, #360, #361, #362, #364, #365).

One bug found this round is not fixed in it. An Android app made with
OXT-Beyond closes when Android makes its screen again without ending
the app, as after a change of font size or language: the Android
engine, carried over from LiveCode Community 9.6.3, opens its input a
second time then. Packages from earlier releases do the same. Fixing it
needs that engine built here, which is next on the Android list.

#### 0.2.7-rc.6.15: the Bug Hunt, round fifteen

OXT-Beyond 0.2.7-rc.6.15 has everything in 0.2.7-rc.6.14. In the spirit
of the Bug Hunt, here is every change since then, each listed as the bug
it squashes:

- **No way to make a stack for a phone.** The new Mobile Web library
  (com.livecode.library.mobileweb) is for stacks built for HTML5 and
  played on phones. One line, mwStart, makes a resizable stack fill the
  phone's screen, again when the phone turns, and scales a stack too big
  for it; swipe, pinch and longPress go to the control under the finger
  as mouse messages do; orientationChanged, keyboardActivated and
  keyboardDeactivated arrive as on iOS and Android; and fingers scroll.
  On a desktop it does nothing. The Phone Starter, in the Stack Player
  and Home's gallery, is a stack to copy that is made with it, in
  portrait and landscape (#339).
- **An animation the browser never showed.** In a web standalone or the
  web IDE, a loop that waited 0 milliseconds with messages between its
  frames drew nothing until it ended, and took no clicks. The browser
  now gets a turn when a frame has gone by, so the animation is seen as
  it runs and the loop takes clicks, as on the desktop (OpenXTalkPaul)
  (#346).
- **A web IDE that kept the browser busy.** Home's four drifting lights
  were drawn again every frame, and Home kept drawing behind other
  windows and while the browser was not in use. They are drawn once into
  pictures, and Home holds still behind other windows: from up to 39% of
  a core at rest to 0.5%. Home's Examples, How-to, Guides and Academy
  pages hold still the same way, and on the desktop Home holds still
  behind other windows too (#345).
- **A website that kept moving.** The Web Stacks gallery, the Stack
  Player's home page and the codebase map no longer move without end at
  rest: the gallery and the player went from more than two cores to none
  at rest, and the map from over half a core to none. They light up and
  move while pointed at, as the front page does since 0.2.7-rc.6.14
  (#343).
- **Stopped by a browser extension.** An error from a script that is not
  the page's, such as a browser extension's, no longer stops the web IDE
  starting with "Something went wrong", or shows "The engine could not
  start" over a web stack that runs well; an error of the page's own
  still does (#341).
- **A zero byte after every letter.** On Linux, write to process sent
  text as UTF-16, so a program reading its input as text, such as an MCP
  server, got a zero byte after every character; on macOS binary data
  went out UTF-8 encoded, and a process opened for "UTF-8" text was sent
  UTF-16 everywhere, all since LiveCode 7. It sends the text written, in
  the encoding the process was opened with. Windows' text and binary
  writes and macOS's plain text writes are unchanged (#342).
- **No Clear button beside a colour.** Each colour in the Inspector's
  Colors section has a Clear button beside its swatch again, as LiveCode
  7's Inspector had: it takes the object's own colour away so it shows
  its owner's, and is greyed out while there is none to take (LittleNemo,
  TerryL) (#334).
- **Tools without names.** The modern Tools palette shows each tool's
  name beside its icon by default, in one column. A profile that has
  used the modern look already, or saved a choice of Show Names, keeps
  its look (#347).
- **A Dictionary that stayed light.** The online Dictionary follows the
  reader's light or dark setting, and search matches are readable in the
  dark (#338).
- **No server download, and a crash on a second require.** Each release
  has the server engine for Windows, macOS and Linux as a zip in the
  layout of LiveCode Community's server zips, with a README on setting it
  up with Apache, IIS or nginx (experimental). A second require of the
  same file no longer crashes the server engine (#337).
- **A warning about html5.** lc-compile warned "Non-lowercase namespace
  component" about a digit, as in html5, utf8 or md5. A digit is fine
  now; an uppercase letter still draws the warning (OpenXTalkPaul)
  (#346).
- **A slow start with many extensions.** Loading extensions ran the dark
  mode hook once for every extension, leaving hundreds of messages
  waiting in a slow start; it runs once a batch now (#336).
- **One card's picture in another.** In the Launch Editor, a card's image
  and a background's of the same number (HyperCard stacks) shared one
  temporary file, so Update gave one the other's picture. Each has its
  own now (#336).
- **A library that lost its name.** A script library's first doc block
  is the library's even when a handler follows it, so a library like
  PhotonJson keeps its name, title and version in the docs (Skids)
  (#336).
- **HyperCard handlers left out.** The HyperCard import handles a `do`
  that puts into a variable named by a word this engine refuses, and a
  `play` whose notes are on the next line: 11 more handlers in 6 stacks
  of the 2,202-stack corpus compile, and 4 lines in 2 stacks are no
  longer left out (#336).
- **Claude's MCP calls stuck behind the user.** In the xTalk MCP Bridge,
  stop_paused_script and answer_dialog go ahead while another call waits;
  a call still waiting for your Run or Save after 40 seconds says so and
  goes on, and pending_result gives what came of it, so a late yes is no
  longer lost; save_stack can save to a full path; and the new
  close_stack closes a stack Claude is done with, asking first if you'd
  lose changes (#340).
- **Physics lessons that kept a core busy.** Learn Box2D draws only the
  bodies that moved and nothing while paused (a paused lesson went from
  up to 5% of a core to almost none), and in Learn Box2D and Learn
  Box2Dxt Kit a lesson waits while its window is hidden. The Body Types
  lesson's shelf falls where it can be seen again (#344).
- **Not seeing what OXT-Beyond does with SVG.** Home's Examples has SVG
  Lab: the logo as live SVG compiled every frame, the old compile beside
  the new either side of a line you drag, each compile option on and off
  with Convert to Graphics and Export SVG, a drawing against a bitmap of
  it, and recolouring, on the logo or an SVG of your own (#335).

Behind the scenes, the Mobile Web library and the Phone Starter are
checked on emulated phones (Chromium's Pixel 7 and iPhone 13, and
WebKit as an iPhone) in portrait and landscape; the web check counts the
browser's frames during `wait 0 milliseconds with messages`; the web IDE
at rest is measured, Home's lights checked pixel for pixel against their
gradients; the site's pages are measured at rest in a browser; the Web
IDE starts in Chromium and Firefox with other scripts' errors thrown at
it, and a newer web IDE must open a kept profile's stack and preference;
the bytes write to process sends are tested in every mode on Linux and
macOS, and cmd.exe on Windows; every build runs its server zip as a web
server does, through Apache on Linux; the IDE tour checks each Clear
button, the Tools palette's names on fresh and kept profiles, and waits
for what a click on the Inspector shows; the compiler tests gain a
%NOWARNINGS assertion; and the runtimes that every package carries for
the other platforms are rebuilt from this release's engine (#334, #337,
#339, #341, #342, #343, #345, #346, #347).

#### 0.2.7-rc.6.14: the Bug Hunt, round fourteen

OXT-Beyond 0.2.7-rc.6.14 has everything in 0.2.7-rc.6.13. In the spirit
of the Bug Hunt, here is every change since then, each listed as the bug
it squashes:

- **A colour that stayed after Reset, in the web IDE.** After a swatch's
  right-click Reset to default, or a colour a script set or took away,
  the web IDE's Inspector kept showing the old colour until its window
  was closed: the web engine never told the IDE that a property had
  changed. It does now, as the desktop engines do (LittleNemo) (#330).
- **A colour dialog with a row of black squares.** On Windows, answer
  color and the Inspector's swatches open the colour dialog in its full
  form, with the spectrum and the red, green and blue boxes, instead of
  the short form with its row of black "Custom colors" (TerryL) (#330).
- **Menu ticks you could barely see.** On Linux a menu's tick marks were
  black on a dark menu whenever the menu's window had a dark colour of
  its own, as under Ubuntu MATE's dark theme. They follow the colour the
  menu is drawn on, so light menus keep black marks (#330).
- **A front page that kept the fans spinning.** The website's front page
  kept a browser without a graphics card at well over one core, its
  memory growing. The stars twinkle twice and rest, the logo moves for
  the first seconds and again when pointed at, and the rest moves only
  while pointed at: under 2% of a core at rest (#329, #330).
- **Asking before every run, every time.** The xTalk MCP Bridge has
  Stop Asking..., off by default: Claude runs code and saves stacks
  without asking each time, and each run and save is written down with
  its code in ~/.oxt-beyond/mcp-bridge-unasked.log. Ask Me Again, or
  turning the bridge off, brings the questions back; undoing your own
  changes is still asked about (#327).
- **No wheel to turn.** Web Stacks has Waterwheel: one Box2D body on a
  motorized hinge turns a whole group of graphics while a second group
  scrolls under it. Spin it, flick it, brake it, pour water on it, or
  throw it with the mouse (#319).
- **Web Stacks without pages of their own.** Every stack in the Web
  Stacks gallery has a page of its own, with the stack running in the
  Stack Player (#320).
- **No lessons for the Box2Dxt Kit.** Home's Examples has Learn Box2Dxt
  Kit: twelve lessons in making games in pixels with the Kit (bodies,
  joints, the keyboard, sprites and sprite sheets, animation, a camera
  that follows the player, sound, contacts and terrain) and a searchable
  Reference of every Kit call, linked with Learn Box2D. In both, a
  lesson's buttons light up while they work and new shapes no longer
  flash at the middle of the card, and the Kit's camera works in a
  viewport away from the card's corner (#326).
- **No lessons for the rest of the xTalk Suite.** Home's Examples has a
  new group, The xTalk Suite: Learn SodiumXT, CoinXT, NostrXT, ENet,
  dataChannelXT, TorrentXT and OnionXT, each a set of lessons with a
  script to change and run, and a searchable reference of every handler.
  Their words read at 4.5 to 1 or better in light and dark (#325).
- **macOS Native Tools showing "error".** On macOS the Extension Manager
  could show the macOS Native Tools library as an error: when the IDE
  can't ask lc-compile for its bytecode version it looked for files the
  library doesn't ship. It now falls back to the engine's own
  module.2.lcm, and an extension that loaded before loads the same file
  (Skids) (#332).
- **A font menu that looked switched off.** When a control takes its
  font from its card or stack, the Inspector's font menu showed that
  font in grey, so the menu looked disabled. It is in italics in the
  menu's own colour now; the other fields keep their grey italics
  (richmond62) (#333).
- **A splash from before the new logo.** The IDE's splash has the Web
  IDE's look: the new logo over "OXT-Beyond" and the release's name, the
  version under it, and an orange loading bar that fills as the IDE
  starts, light and dark (#331).

Behind the scenes, the website's check measures the browser's CPU and
memory at rest in Firefox as well as Chromium; the Linux tour checks
menu marks under MATE's and Yaru's dark themes and High Contrast
Inverse; the IDE tours, desktop and web, reset a colour in the
Inspector and check the swatch; the IDE tour photographs each window in
front of its own and controls on a card with a colour of its own, and
checks that the font menu shows an inherited font in its own colour;
the web runtime check opens a page once more when WebKit crashes it
before its engine starts; a new Raspberry Pi OS check installs the
Linux arm64 package as a Pi owner does, on Debian bookworm and trixie
with the Raspberry Pi archive, natively and as the Pi 3, 4 and 5's
processors; the Learn stacks are tested lesson by lesson and click by
click, their words' contrast included; a test holds the Extension
Manager's module.2.lcm fallback, and the branding tests hold the
splash's art to its script; and the runtimes that every package
carries for the other platforms are rebuilt from this release's engine
(#309, #325, #330, #331, #332, #333).

#### 0.2.7-rc.6.13: the Bug Hunt, round thirteen

OXT-Beyond 0.2.7-rc.6.13 has everything in 0.2.7-rc.6.12. In the spirit
of the Bug Hunt, here is every change since then, each listed as the bug
it squashes:

- **A Menu Builder that ran into itself.** On Linux the Menu Builder's
  lists, buttons and check boxes ran into one another: "Disable Menu"
  and "Menu Mnemonic" were drawn under the lists, "Item Mnemonic" over
  "Mark:", Option, Command and Shift past the frame, and labels such as
  "Delete Menu" were cut off. The IDE put back an older layout each time
  the palette opened. Every control is where the palette's layout puts
  it, on every platform, and every label is whole (#322).
- **A crash on committing typed text.** On macOS, committing marked text
  (an input method's composition, or the Accessibility Keyboard's) while
  a field had the focus could crash; the composition ends and its text
  is kept (#322).
- **An old tile in Home.** Home's sidebar, in each of its places (Home,
  the Academy, How-to, Guides and Examples), shows the OXT-Beyond logo
  as the About window does; it showed the old orange tile with the
  layers icon (#321).
- **Too few sizes of new stack.** File > New Stack's preset sizes, which
  Preferences shows with "Show a list of preset new stack sizes in File
  menu > New Stack", include SVGA's 800 x 600 and three quarters of the
  main screen's width and height (richmond62) (#322).
- **An SVG you could convert only by right-clicking.** Object > Convert
  SVG Image to Graphics, enabled when one image made from an SVG is
  selected, makes and selects its group of graphics, as the image's
  right-click Convert to Graphics does (OpenXTalkPaul) (#324).
- **No way to learn Box2D by playing with it.** Learn Box2D, a new
  example in Home's Examples under Tours, teaches Box2D in thirteen
  lessons: the world, body types, shapes, materials, forces, hinges,
  springs, sliders, wheels, dragging, contacts and sensors, ray casts,
  and terrain and blasts. Each lesson is a live world to throw things
  around in with the mouse (Reset, Pause and Step), with buttons that
  run the card's own handlers, how it works, and every Box2D call the
  card's script makes, each explained on a click; where Box2Dxt is not
  loaded, each lesson says so (#323).

Behind the scenes, the web standalone check compiles an SVG with the
drawing library in the browser and checks that the IDE's web build
carries the library's SVG specification; a Web IDE soak try that hangs
is stopped and the next one runs, naming the step where the page
stopped answering; the IDE tour checks the Menu Builder's layout, the
New Stack sizes and the new Object menu item; the Linux package plays
every Learn Box2D lesson and presses its buttons; and the runtimes that
every package carries for the other platforms are rebuilt from this
release's engine (#322, #323, #324).

#### 0.2.7-rc.6.12: the Bug Hunt, round twelve

OXT-Beyond 0.2.7-rc.6.12 has everything in 0.2.7-rc.6.11. In the spirit
of the Bug Hunt, here is every change since then, each listed as the bug
it squashes:

- **A flat icon.** The new SVG logo of SVG Lab (orange "OXT"
  struck by lightning over a glowing, rayed tile) is the logo everywhere:
  the app icon on Windows, macOS and Linux, the About window and the
  answer and ask dialogs, the splash screens, the Windows installer, the
  release banner and the web pages, where it moves. The splash screens,
  installer and banner keep the Bug Hunt beetle beside it, and nothing a
  script sees changes: the dialog images keep their names and sizes.
- **An engine that still said OXT.** `the version` reads
  9.7.1-BeyondEngine where it read 9.7.1-OXT, and so do the About box
  and `-v`; the long version ends "(BeyondEngine)". 9.7.1 and build
  25923 are unchanged, so a script that takes the part before the "-"
  (`set the itemDelimiter to "-"`) or reads `the buildNumber` gets what
  it did; one that looks for "OXT" in the version no longer finds it
  (#293).
- **Three windows for one welcome.** OXT-Beyond Home is one window for
  the welcome, the xTalk Academy and Learn, with a sidebar of five
  places: Home, Academy, How-to, Guides and Examples. Help's Lessons and
  Demos are now How-to and Examples, and a script that opens them by
  their old names still gets them. Startup is as before. The package
  leaves out the classic windows Home replaces, about 13 MB (#298).
- **SVG that Illustrator would not paste.** Object > Copy Graphics as SVG
  Paths also puts the SVG on the clipboard in Illustrator's formats, so
  it pastes as vector paths into Illustrator or VectorCraft; the plain
  text is as before (OpenXTalkPaul) (#293).
- **Ovals pasted as a few hundred corners.** Copy Graphics as SVG Paths
  copies an oval, an arc of one and a rounded rectangle as the curves
  the engine draws, so they paste as smooth shapes you can edit; they
  were the polygon of their points, a corner for every degree or so. A
  filled arc is a wedge, and a rounded rectangle's corners are the size
  drawn. Rectangles, polygons and lines copy as before (OpenXTalkPaul)
  (#305).
- **A copy you could not ask for.** Copy Graphics as SVG Paths is
  enabled whenever the selection holds a graphic, and greyed out when
  it holds none; with a field or a button selected beside a graphic it
  was greyed out, though it copies the graphics alone (OpenXTalkPaul)
  (#305).
- **SVGs that came in black.** An imported SVG keeps its style sheet's
  colours, its opacity, its gradients and the clip paths it draws
  through, and a radial gradient with no focal point is centred; such
  SVGs came in black, opaque, unclipped or lopsided. The IDE's import
  does all of this; a script asks `drawingSvgCompile` for it with a new
  list of options, and with none gets the same drawing as before. A
  drawing with a clip path needs an rc.6.12 or later engine (#307).
- **One SVG that broke the next.** An SVG that writes an arc's flags
  together, as minifiers do, imports; it failed, and so did every SVG
  after it in the same session (#307).
- **Shapes that vanished.** A drawing with a polygon of 32 points or
  more draws it and every shape after it; the engine drew nothing from
  there on (#307).
- **Half circles drawn as slivers, and curves drawn straight.** An arc
  whose ends are a diameter apart, as in the Korean flag, draws in full,
  and a run of smooth quadratic curves (SVG's T) bends as it should
  (#307).
- **Imported art you could not edit.** An image made from an SVG has
  Convert to Graphics on its right-click menu, which makes a group of
  graphics with the shapes' colours, gradients, line styles and opacity
  (richmond62) (#307).
- **No way back out.** The drawing library's `drawingDecode` reads a
  drawing back as its shapes, `drawingFlatten` turns it into polygon
  points, and `drawingSvgDecompile` writes it back out as SVG
  (OpenXTalkPaul) (#307).
- **A Line tool that kept its light.** In the Tools palette, choosing
  another vector tool after the Line tool lights the one you chose; the
  light stayed on Line (micmac) (#305).
- **Search results you could not read.** In the dark appearance the
  Script Editor's Search Results are light grey and near white; they
  were the light appearance's dark greys, on a dark pane (#305).
- **A selected line dark on its hilite.** On Linux and Windows, in the
  dark appearance, the line selected in the lists of Release Notes,
  How-to, Guides, Examples and the Academy is white on its hilite; it
  read dark on violet (#305).
- **Sparkles on the words.** The sparkles of a How-to or Academy page's
  banner keep off its words and buttons; in a narrow window they landed
  on the title (#305).
- **Half a dictionary online.** Help > Dictionary Online has every
  entry the IDE's dictionaries have: the xTalk Suite libraries, the
  bundled widgets and libraries and the IDE library, 4421 entries where
  it had LiveCode's 2763 (#294).
- **An option cut short.** On Linux and the Mac, Search and Replace
  shows "Search [Marked] cards only" whole; "only" was cut off (#305).
- **Labels cut short on Linux.** In Preferences, Search and Replace and
  the Standalone Application Settings every check box, button and label
  shows whole in Linux's wider font; more than 40 were cut off or ran
  into the next control (#305).
- **A path off the edge.** On Windows, the line under each Preferences
  pane that says where the preferences are saved ran off the window, as
  the path has the user's name in it. Folders in its middle give way to
  "...", and its tooltip shows the whole path (#305).
- **Somebody else's update notes.** Preferences' Automatic Updates pane
  no longer shows OpenXTalk Lite's notes of its own last update as the
  "Summary of last update"; Release Notes has what each release changes
  (#305).
- **Icons you could not see.** On Linux with a dark theme, the icons of
  the Standalone Settings' Inclusions card are dark on its light rows;
  they were white (#305).
- **Disabled buttons that looked enabled.** On a dark Windows or Linux
  theme a disabled button's label is a dim grey; on Windows' dark mode it
  was etched in white and read as enabled, and on a dark GTK theme it all
  but vanished (#305).
- **Three check boxes that kept their etching.** Preferences' "Show
  classic Start Center" and "Load Start Center when last user stack is
  closed", and the Standalone Settings' "Rename stackfiles generically",
  are grey when disabled like the rest; a colour saved on each that is
  never painted kept them white on Windows' dark mode (#305).
- **Bold words run together.** On Linux the words of bold text could be
  drawn against each other ("Threewindowsforonewelcome" in the release
  notes): after a font file was loaded, as the IDE does when Home opens,
  a font could be measured with another font's widths. Text measures as
  it did before the font file (#305).
- **Menus with no arrow.** In Windows' dark mode, option menus and combo
  boxes show their arrow; they were plain boxes (#305).
- **Light scrollbars in the dark.** In Windows' dark mode scrollbars are
  dark, a field's own too; they were light grey with white arrows (#305).
- **A white label on light grey.** On macOS 11 and later a hilited
  standard button's label keeps its own colour in the light appearance;
  it was white on the light grey the Mac draws it in (#305).
- **A scrollbar you could not turn.** The Inspector sets a scrollbar's
  Orientation, Horizontal or Vertical, swapping its width and height
  about its centre; it was read only (TerryL) (#293).
- **Check boxes that looked ticked.** On a web page that follows a dark
  browser, an unticked check box is a dark box; it was a white one, which
  looked ticked (#293).
- **Tall Mac buttons with a short bezel.** On macOS 11 and later a
  standard button taller than 30 points draws its rounded bezel its
  whole height; the bezel stayed 21 points high (Skids) (#293).
- **A message the IDE kept for itself.** `systemAppearanceChanged`
  reaches a handler in your card or stack even when the IDE holds the
  defaultStack (#297).
- **An IDE window that would not minimize.** On Windows 11 the IDE's
  main window minimizes again, and a stack that goes from translucent to
  opaque gets its frame back (#302).
- **HyperCard stacks that stopped as they opened.** Stacks that call the
  externals Files, ResText, SystemPath or FindFolder open: the HyperCard
  Library stands in for them (the Star Trek guides, SonnetFolio and BGC's
  stacks among them), and `card it-1` is the card before the last, as in
  HyperCard (#300).
- **A crash on Apply.** On macOS, typing in the script editor with the
  Accessibility Keyboard and pressing Apply no longer crashes: the
  system's text input could call a window's view after the window was
  gone (#308).
- **A toolbar that cut off its own words.** On Linux a toolbar toggle
  that is on, such as Select Grouped, shows its whole label. A lit
  button draws its label bold, and in DejaVu Sans eight of the eleven
  were too narrow for it (#311).
- **An arrow on the last letter.** On Linux, Preferences > Script
  Editor's colour scheme menu keeps its words at its left, clear of the
  arrow GTK draws over its right, which ran over the last "e" of
  "Follow System Appearance" (#311).
- **Notes missing the tops of their letters.** On Linux the first line
  of each note in the xTalk Assistant's Settings shows its capitals
  whole; their tops lost a row of pixels (#311).
- **A menu you could not read.** On Windows and Linux the icon chooser's
  Image library menu takes the theme's colour for its words; in the
  dark appearance they were black on dark grey (#311).

Behind the scenes, the project's web pages have a new front page with a
Downloads section (#295) and a Web Stacks section (first called Web
Games; its address is still games/) with Pixel Platformer Maker, a platformer and level maker written in xTalk with Box2Dxt
physics, whose menus are now readable (#301, #303, #306), and SVG Lab,
every new SVG feature with its tests, opening with the logo as live SVG
(#310, #312, #313, #314), now a gallery that shows the Stack Player's
samples too, and the Stack Player opens a sample named in its address
(`?play=<title>`) (#317); the HyperCard
sweep in CI answers dialogs as a person would and skips hidden buttons
(#296); the revZip test stacks check every revZip command and find
revzip wherever OXT-Beyond is (mwieder, from HyperXTalk) (#299); and the
runtimes that every package carries for the other platforms are rebuilt
from this release's engine (#305).

#### 0.2.7-rc.6.11: the Bug Hunt, round eleven

OXT-Beyond 0.2.7-rc.6.11 has everything in 0.2.7-rc.6.10. In the spirit
of the Bug Hunt, here is every change since then, each listed as the bug
it squashes:

- **Mac colours that never followed a switch.** A stack or card with no
  colours of its own takes the Mac's own colours and changes the moment
  the Mac switches between light and dark. The dark appearance was a
  fixed 61,61,61 that no script could read, and the effective colours
  kept those of the appearance the IDE started in. The light appearance
  looks and reads as before, and a stack printed in the dark appearance
  prints in the light one's colours (bwmilby) (#291).
- **Widgets stuck in light mode.** A header bar, navigation bar,
  segmented control, switch button or tree view whose colours nobody set
  by hand goes dark in the dark appearance; the IDE gave it its light
  defaults as colours of its own, so it stayed light grey on a dark card.
  Colours set by hand are drawn as set, and the properties read what
  they did (bwmilby, OpenXTalkPaul) (#291).
- **Dark mode on Linux, if you want it.** A new setting, `the
  useDesktopAppearance`, lets `the systemAppearance` follow GNOME's
  light or dark setting, with `systemAppearanceChanged` when it switches;
  Preferences > Appearance has a box for it. It is off unless you turn
  it on (bwmilby) (#290).
- **Black text on black in the Script Editor.** A dark colour scheme
  saved by an early Beyond build (0.2.1 to 0.2.3) overruled the one
  picked in Preferences, so every word was black on the dark background
  (#290).
- **Unticking a breakpoint crashed the IDE.** An old engine bug from
  LiveCode: a script that deleted the group holding its own control
  freed that control while it was still running. It now lives until its
  handler is done, and Linux CI runs those tests under valgrind
  (mwieder) (#290).
- **Mac targets that vanished.** On Linux or Windows, opening the OS X
  card of Standalone Settings no longer unticks a stack's Mac targets
  (#290).
- **Saves that could leave a cut-short file.** Saving a script-only
  stack keeps a `stack~` copy until the new text is written and puts it
  back if the save fails; a failed write is reported in `the result`.
  The web IDE shows a "Not saved" bar, with the browser's reason, when
  the browser stops keeping your files (#291).
- **A rollback that committed.** `revRollBackDatabase` rolls a
  PostgreSQL, SQLite or ODBC transaction back; it committed it. The
  MySQL driver connects over TLS 1.2 or 1.3 again, where it offered only
  TLS 1.0, which current servers refuse (#290).
- **Two different greys on the web.** A new Fields setting in Standalone
  Settings > HTML5 gives fields the card's grey; existing web apps look
  the same unless you turn it on (bwmilby). The web IDE zip is 1.3 MB
  smaller (bwmilby, OpenXTalkPaul) (#291).
- **"LiveCode Dictionary".** Help > Dictionary Online opens
  OXT-Beyond's own Dictionary (richmond62) (#291).
- **A lost selection.** The Script Editor's Handlers button keeps your
  selection, and puts it back when you close the list without picking a
  handler (#291).
- **Undo that skipped a Return.** In a field, Undo takes out a Return
  you typed, as it does typed text (#291).
- **Copy Graphics as SVG Paths that did nothing.** Object > Copy
  Graphics as SVG Paths puts the selected graphics on the clipboard as
  an SVG document, a path for each; the menu item always called a
  command that was never written (OpenXTalkPaul) (#292).

Behind the scenes, the runtimes that every package carries for the
other platforms are rebuilt from this release's engine (#292), and CI
reads the widgets' and the Mac's colours off the screen in light and
dark (#291).

#### 0.2.7-rc.6.10: the Bug Hunt, round ten

OXT-Beyond 0.2.7-rc.6.10 has everything in 0.2.7-rc.6.9. In the spirit of
the Bug Hunt, here is every change since then, each listed as the bug it
squashes:

- **A Mac that switched to dark and an IDE that stayed light.** When
  macOS announced a switch between light and dark, the engine could
  still read the old setting, so the windows, `the systemAppearance`
  and the colours stayed on the appearance being left, and the next
  switch seemed to do nothing. The engine now reads the setting afresh
  each time, and CI switches a Mac there and back and checks every
  switch (bwmilby) (#287).
- **Dictionary links that vanished.** A link to an entry the Dictionary
  does not have showed nothing, because the browser took words such as
  `<effective>` for HTML; it now shows its words. The
  systemAppearanceChanged entry's links all lead somewhere (bwmilby)
  (#287).
- **A cut-off colour scheme menu.** Preferences > Script Editor's
  colour scheme menu is wide enough for "Follow System Appearance"
  (bwmilby) (#287).
- **Unreadable hilited rows on Linux.** The Project Browser's hilited
  row text was the accent colour, unreadable on Ubuntu's yellow and
  purple; it is black or white, whichever stands out from the theme's
  selection colour. macOS and Windows are unchanged (bwmilby) (#287).
- **A widget colour that could not be cleared.** In the Property
  Inspector, a widget colour whose default is a colour of its own can be
  cleared with Clear in its editor's right-click menu, so the widget
  takes its colour from its owner again (OpenXTalkPaul) (#287).
- **A web IDE that stayed light in a dark browser.** The web IDE follows
  the browser between light and dark: `the systemAppearance` is the
  browser's, `systemAppearanceChanged` arrives when it changes, and the
  menu bar, toolbar, Home and title bars go dark too. A light browser
  shows the web IDE as before, and a web standalone stays light unless
  its page asks (OpenXTalkPaul) (#287).
- **Invisible ticks in the web engine's dark appearance.** On a page
  that follows a dark browser, a check box's tick is black in its white
  box, arrows on dark backgrounds are white, and the light edge of a 3-D
  border is dark grey, so disabled labels no longer show twice. The
  light appearance draws as before (#287).

Behind the scenes, CI now opens the web IDE in small windows, checks
every binary against the oldest macOS and glibc the README promises,
runs the MySQL and PostgreSQL drivers against real servers, asks each
standalone about engine features, and runs its own scripts' tests on
Windows and macOS (#287).

#### 0.2.7-rc.6.9: the Bug Hunt, round nine

OXT-Beyond 0.2.7-rc.6.9 has everything in 0.2.7-rc.6.8. In the spirit of
the Bug Hunt, here is every change since then, each listed as the bug it
squashes:

- **Docs of added externals that never showed.** The IDE loads every
  external in your Externals folder (in the User Additions folder), but
  the Dictionary read only the docs of installed extensions, so an
  external's `.lcdoc` was ignored. A `.lcdoc` beside an external, in a
  folder of one, or in a bundle's `Contents/Resources` now shows in the
  Dictionary and the Script Editor under its `Library:` name. An edit
  shows at the next start without emptying the docs cache, and a removed
  file's entries go. A folder without `.lcdoc` files adds nothing, as
  before (#285).
- **Undocumented mergJSON functions.** `ArrayToJSON` and `JSONToArray`,
  the functions of the mergJSON script library, are in the Dictionary,
  with docs by Paul McClernan (#285).
- **A folder called "User Extensions" that holds more.** Preferences >
  Files & Memory calls the folder of your extensions, externals and
  plugins "User Additions", and so does its folder chooser. Only the
  words change: the folder and its preference are the same (#285).
- **A web standalone that stayed light in a dark browser.** The web
  engine said "light" for `the systemAppearance` whatever the browser's
  colour scheme. Standalone Settings > Web has an Appearance menu:
  Light, the default, keeps every page as it was, and Follow the
  browser makes `the systemAppearance` and the default control colours
  follow the browser's light or dark scheme, with
  `systemAppearanceChanged` when it changes (#285).
- **Windows tooltips on the Web card.** The Web card's controls showed
  the Windows card's tooltips, about an application's `.ico` icon and
  file description. Each now says what it does on the page (#285).
- **Web standalones that got bigger for libraries they never call.**
  Since 0.2.7-rc.6.8 every HTML5 standalone got the engine with the
  xTalk Suite's libraries. A standalone now gets it only when it
  includes an extension that uses one of them; any other gets the
  smaller engine every standalone had before. The Stack Player keeps the
  full engine, and the setting `emscripten,xtalklibraries` set to
  `always` asks for it in any standalone (#283).

#### 0.2.7-rc.6.8: the Bug Hunt, round eight

OXT-Beyond 0.2.7-rc.6.8 has everything in 0.2.7-rc.6.7. In the spirit of
the Bug Hunt, here is every change since then, each listed as the bug it
squashes:

- **A Script Editor that stayed white in dark mode.** In the dark
  appearance the Script Editor kept a white background and light-theme
  colors. Preferences > Script Editor > Colorization Scheme now offers
  Follow System Appearance: a dark background, light text and a dark
  syntax scheme in the dark appearance, white in the light one, changing
  while an editor is open, with the debugger's background following too.
  A background you chose stays as you chose it, and an existing install
  keeps its saved white until you pick Follow. The mode is saved as an
  empty preference, which older builds read as their own default, so
  going back to an earlier build still works (#281).
- **Script counts that were hard to read.** The Project Browser's
  script-count badges were white on light blue. They are white on dark
  blue now, with one dark red for script errors, on every kind of row
  and on a selected row (#281).
- **Faint Tools palette icons.** With Drawn Icons on, the modern Tools
  palette's icons are drawn stronger in both appearances, and the Label
  Field is a caption reading "Label", drawn as shapes, so it needs no
  font and stays sharp at both icon sizes. Drawn Icons off and the
  classic look are as before (#281).
- **Strips of old lines after scrolling.** A field with a hidden border
  and both scrollbars, as the Script Editor has, could show a strip of
  an earlier line at its edge after a scroll: the native scrollbar
  strips on macOS, and one row on Windows. A scrolled field now redraws
  all of itself, on every platform (#281).
- **An invisible player in the web IDE.** A player's video is hidden
  while you edit in the web IDE, so the player could not be seen. It
  draws a grey box with a play triangle while you edit; in browse mode
  players draw as before (#281).
- **xTalk Suite extensions that stopped on the web.** An HTML5
  standalone or the Stack Player that called sodiumxt, box2dxt, coinxt
  or datachannelxt stopped with "unable to load foreign library". The
  web standalone engine links them now, as the web IDE's does. A stack
  that calls none of them runs as before; every standalone's `.wasm` is
  larger (#280).
- **A Stack Player that let arrow keys escape.** The up and down arrows
  a played stack passed went back to the player's library. They stay in
  the stack that plays; identical copies of a stack in the library are
  merged, a stack opened again makes no copy, and the page's menu bar
  buttons no longer take the keyboard focus (#280).
- **HyperCard stacks that hung or said they needed System 7.** In an
  imported stack, `the systemVersion` is "7.55", as on a Mac with
  System 7.5.5, so the 19 stacks of the corpus that checked for System 7
  find it, and the HyperCard Library stands in for the SysEnv,
  SysEnvirons and MacType externals. A loop that walks a path back to
  its folder looking for a colon ends when the path runs out, where it
  hung at open (Anatomy HC, File Combiner, Script Manager, the Star
  Trek guides and more). A stack with a comma in its name gets its
  HyperCard Library, `select (theLine)` is imported, and a go to a
  stack on a disk image takes the copy nearest the stack (#278, #279).
- **A stack that lost count of its cards.** A `go` to a card of a
  background that has none left the stack counting that background's
  cards alone, so every later `go` by number or name failed. Where a
  `go` goes is unchanged (#279).

#### 0.2.7-rc.6.7: the Bug Hunt, round seven

OXT-Beyond 0.2.7-rc.6.7 has everything in 0.2.7-rc.6.6. In the spirit of
the Bug Hunt, here is every change since then, each listed as the bug it
squashes:

- **Right-to-left text in the wrong order.** In a right-to-left
  paragraph, the text after an embedding or an isolate that had closed
  was laid out at the level of left-to-right text, so it came out in the
  wrong order (stam66). Fields now order right-to-left and mixed text as
  the Unicode bidirectional algorithm and ICU do, in that case and the
  others where they differed: a "$", "%" or "#" goes with the number
  beside it and nothing more, so a Hebrew or Arabic word between "$100"
  and "$200" is no longer laid out backwards, and "50%" in right-to-left
  text no longer reads "%50"; a ZWNJ, ZWJ or soft hyphen no longer
  splits a word of the other direction into pieces in the wrong order;
  an empty embedding no longer changes the text around it; and the text
  either side of an isolate is resolved as one. What a script sees: in
  those cases the runs of a field's `styledText` fall where the new
  levels change. Its text, styles, `htmlText` and `rtfText` are as
  before, and so is the layout of text with no right-to-left letters,
  Arabic digits or right-to-left marks in a field whose `textDirection`
  is "ltr" or "auto" (#269).
- **A crash on the next background of a card with none.** Asking for
  the next or the previous background of a card that has no background
  (`the short name of next background`, `go to card 1 of prev bkgnd`)
  crashed the engine. The chunk stops with "Chunk: can't find
  background", and the go goes to that card of the stack, as for a
  background that is not there (#273).
- **A web IDE that downloaded itself on every visit.** The web IDE
  downloaded its engine and the IDE, about 62 MB, each time it was
  opened. The browser now keeps a copy, so a visit after the first opens
  without downloading them, and the engine compiles while it downloads.
  A browser that cannot keep a copy loads the IDE as before, and the
  loading bar no longer miscounts on a server that compresses (#265).
- **Tools palette buttons that did not look like buttons.** With Drawn
  Icons on, the modern Tools palette drew its buttons as an empty box
  with a dash, and the Label Field as a "T", which is the text tool in
  GIMP and Inkscape (richmond62). The buttons now have a shaded face
  with "OK" on it, the Label Field is the text "Ab" with no box, the Tab
  Panel three tabs with the first open, the Popup Menu a menu open at
  the pointer, and the Player a movie with its play button and
  controller bar. Only the pictures change: Drawn Icons off and the
  classic look are as before (#276).
- **HyperCard stacks that stopped or took the wrong turn.** In a stack
  whose `hyperTalkCompatible` is true (File > Import Stack sets it), a
  `userLevel` above 5 reads as 5, HyperCard's highest, so a stack that
  checks for the scripting level finds it; `play` takes the sound a
  field or a button of another card names; and a script can call or
  send one of HyperCard's own messages (`openCard`, `idle`, ...) that no
  handler takes, and go on, where it stopped with "can't find handler"
  (#263). After a `go` to another stack, the menu items a `doMenu`
  chooses act on that stack's card, as in HyperCard, so `go home` and
  then `doMenu "Paste Button"` pastes the button on Home's card (#266).
  One change goes the other way: setting the script of an object whose
  handler is running, which rc.6.6 allowed in such a stack (#262), is
  refused again, with "can't set script while it is executing", while
  the `preserveVariables` is true and the object's script has script
  locals, whose values the new script would lose (#263). Every other
  stack is as before.
- **A HyperCard stack that quit as it opened.** HyperCard's `ask
  password` put into `it` a number it made from the reply, and stacks
  kept that number and compared a later reply's with it. This engine's
  gives the reply as it was typed, which no such number matches, so
  Jerome's Journal quit as it opened, whatever was typed. In an imported
  stack, `ask password` gives HyperCard's number, made as HyperCard 2.2's
  code makes it, and nothing, with "Cancel" in the result, when the
  dialog is cancelled; `ask password clear` gives the reply as typed, as
  before (#275).
- **HyperCard scripts that the import left out or misread.** File >
  Import Stack has 24 new rules, T50 to T73, for HyperTalk this engine
  refuses or reads differently, and many older rules take more: a
  property of an object that a chunk names, a font named in several
  words, a chunk of a chunk in any order, a variable named in quotes, a
  find in the marked cards, a sort of one background's cards, a go to a
  background, the showPict, the text tool's own text properties, a
  stack's version, HyperCard 2.2's speech and its global properties,
  `quit`, `help` and `answer program`, a stack that is not open,
  `print` of an expression and the print text properties, a stack's own
  functions named like this engine's, and `ask password` (#263, #264,
  #266, #267, #268, #270, #271, #272, #273, #274, #275). The HyperCard
  Library stands in for six more of the externals that stacks call:
  FontName, available, IsFile, FileIsOpen and translit (#274), and
  Dartmouth's Password, which stopped with an error (#275). The rules
  change only the scripts of a stack as it is imported.

Under the hood, the engine's tests check the direction runs of
mixed-direction text in a field for each of the bidi fixes (#269) and
ask for the next and the previous background of a card with none
(#273); each import rule has its own tests, and the HyperCard sweep tool
tours a stack on past a script's `exit to top`, logs each step and the
line that failed inside a repeat or an if, and finds the stacks beside
one on its disk image (#263, #268, #272).

#### 0.2.7-rc.6.6: the Bug Hunt, round six

OXT-Beyond 0.2.7-rc.6.6 has everything in 0.2.7-rc.6.5, and scripts can
write literal arrays, as in LiveCode 10: where an expression goes,
`["red", "green", "blue"]` is an array keyed 1 to 3, and
`{"name": "Ada", "born": 1815}` one with those two keys. Every script
that compiled before compiles to what it did; `value` and `do` of text
with a literal in it give the array, where they stopped with an error
(#261). In the spirit of the Bug Hunt, here is every other
change since rc.6.5, each listed as the bug it squashes:

- **A crash printing a PDF with links.** A PDF with more than one link,
  from `print link` or from a field's link text, crashed the engine at
  the end of its page: the PDF printer kept only part of each
  link's address and read the rest of it from the memory past it. A PDF
  with one link is as before (#228).
- **A crash on cancel while printing links.** `cancel printing` or
  `reset printing` while a PDF with links was printing could crash, as
  the printer freed its links before the page that used them (#238).
- **A crash typing after Close and Remove From Memory.** Typing in any
  field crashed after removing a stack in which an undo had put deleted
  text back into a field with more than one line selected, as an
  autoTab field's is (#238).
- **`show 0 cards` ended the engine.** So did `show -1 cards`,
  `show 65536 cards`, an empty count and `show marked cards` with no
  card marked. They show no card, and the handler goes on;
  every other count shows the same cards, with the same messages (#249).
- **A Script Editor that hung on a comment.** Typing in a script with a
  `/*` that is not closed, or a `*/` before a `/*`, hung the IDE (from
  OXT DPE) (#250).
- **A wait that hung the headless engine.** A wait without messages
  (`wait 1 second`) hung the engine run with `-ui` while an object with
  an idle handler was open, as a HyperCard stack's own idle handler is.
  On the desktop such a wait now sleeps, and the next idle message comes
  when the idleRate says (#242).
- **Pieces of lines left along a scrolled field.** A scrolled field kept
  a row of pieces of the lines scrolled past, along its top on macOS and
  along the bottom of a field with no border everywhere, until it was
  redrawn (#238).
- **Return that erased an autoTab field on the Mac.** On macOS, and in
  the Macintosh look, Return in a "tab on return" field whose text
  autoTab had selected replaced the text with a return; it moves on to
  the next field, as on Windows and Linux (#238).
- **Pictures in text that lost their picture.** A char that shows an
  image (its imageSource) lost the image, and its colours, text style,
  font, size, link and metadata, when a return was put or typed in front
  of it, when an undo put it back, and when it was copied or cut and
  pasted. Chars without an image split as before (#245).
- **An image's ID with an icon chooser.** The Inspector offered the icon
  chooser for an image's ID, so a picture chosen there became the
  image's new ID, and the image still showed nothing. The ID
  is a number (#230).
- **A field's Scrollbar width that did not stick.** The Inspector offered
  12, 16 and 20, but the engine takes 16 and 20 as one width, the look's,
  so choosing the other did nothing or went back. It offers 12
  and Standard; the scrollbarWidth a script sets is as before (#230).
- **A blank Gravity for a button.** The Inspector showed a blank line for
  a button's empty icon gravity. It shows Default, and choosing Default
  sets it back to empty. A property's options in a property
  definitions file or a widget's metadata can be written `Label|value`
  (#244).
- **An Inspector showing a control that is gone.** After File > Close and
  Remove From Memory, or Delete Substack in the Project Browser, the
  Inspector went on showing the control that was gone. It
  moves off it, as when a stack is closed, and no longer reads a deleted
  stack back from its file to do so (#251).
- **Flip or rotate an animated GIF.** Flip Image and Rotate Image keep
  only the frame an image shows, and Undo cannot bring the others back.
  For an animated GIF stored in its stack they ask first; still images,
  images from a file and the flip and rotate commands are as before
  (OpenXTalkPaul) (#241).
- **Tool settings named by their tooltips.** With names shown, the
  vector and paint tools' settings were named by whole sentences, cut off
  once the Tools palette was narrower. They are Fill Color, Line Color,
  Line Size, Brush Pattern, Polygon Sides and Corner Radius; their
  tooltips are as they were (#251).
- **Dictionary filters that came off one at a time.** Each filter applied
  in the Dictionary's left column has a cross, and Clear all removes them
  all (#251).
- **Pending Messages cut off.** The Message Box's Pending Messages list
  showed its lines cut off until the Message Box was resized.
  They are whole as soon as it opens, and a row's buttons act on that
  row's own message (#258).
- **The IDE's own file dialog stopped with an error.** With the
  systemFileSelector false, `answer folder`, `answer file` and
  `ask file` stopped with an error as the dialog opened, and Return and
  Escape did nothing. They open, and Return and Escape click OK and
  Cancel (#255).
- **Extension docs that the text dictionary did not see.** With the text
  dictionary chosen in Preferences, an installed extension's docs never
  reached the docs database that the Script Editor's documentation, the
  xTalk Assistant and the MCP bridge read. They do, and so do those of
  the extensions the IDE ships; uninstalling an extension removes its
  entries (bwmilby) (#255).
- **mergJSON missing from the Dictionary.** mergJSONEncode,
  mergJSONDecode and the mergJSON library are in the Dictionary and the
  text dictionary, for macOS, Windows and Linux (bwmilby) (#238).
- **A PDF to "~/...".** `open printing to pdf` with a path that begins
  with "~" prints to the home folder, as every other file command reads
  "~", where it looked for a folder named "~" (#255).
- **32-bit Intel Mac standalones with no code.** A stack set to build for
  32-bit Intel Macs made an app with no code in it, and any build with
  that target left out the stack's externals; OXT-Beyond has no 32-bit
  Mac engine. It is built for 64-bit Intel Macs, with a warning, and the
  32-bit box is disabled (#247).
- **The debugger and the Extension Builder.** A breakpoint or watch saved
  for a deleted control no longer stops a stack's preOpenStack, and the
  Extension Builder ignores the `._` files macOS leaves (from OXT DPE)
  (#250).
- **Light windows on a dark desktop.** Release Notes, the Extension
  Manager's rows (Find More Widgets too), the script error window and the
  Script Editor's Errors pane follow the dark appearance
  (#232), and on Windows so do the Project Browser's rows and tabbed
  buttons such as the Object Library's (#234).
- **Remastered examples that stayed light.** The remastered examples
  (Learn > Examples) follow the dark appearance, as Learn does: their
  pages, tiles and panels are dark, and each program's stage stays light
  (#257).
- **Back in the remastered examples.** Back goes to the card you came
  from, however you came; with none, to the card before, as it did.
  Spin's tagline in Animate a Letter says that a click on a letter makes
  an image of it to click and spin (#251).
- **HyperCard stacks.** An imported stack keeps its doMenu handlers, and
  doMenu does HyperCard's menu items by name (#231); many more
  HyperTalk lines compile, and a handler that does not compile keeps the
  lines that do (#231, #237, #239, #240, #248); the HyperCard Library
  stands in for the twenty externals imported stacks call most (#243,
  #246); and in a stack whose `hyperTalkCompatible` is true, arithmetic
  that gives no number goes on with HyperCard's INF and NAN, and messages
  take HyperCard's dynamic path (#252), the `textFont`, `textSize`,
  `textStyle` and `textHeight` of a button, a field or its text with none
  of its own are the ones in use, a `textStyle` takes HyperCard's style
  names, grouped text reads as group, and `round` takes a half to the
  even number, as HyperCard's did (#256). Grouped text, HyperCard's
  hypertext, is drawn as HyperCard drew it, underlined only after
  `show groups`, and `the seconds` count from 1 January 1904 in local
  time, as HyperCard's did, so seconds such a stack stored with rc.6.3
  to rc.6.5 read as dates 66 years earlier (#260). In such a stack
  `numToChar` and `charToNum` number the characters as the Mac did, on
  every platform, a script can set the script of an object whose
  handler is running, and the id of a card is "card id 1234", as in
  HyperCard; and File > Import Stack has `play` take the sound a field
  names (#262).
  Every other stack is as before.
- **Disk images that imported nothing.** File > Import Stack >
  HyperCard Stack... with a disk image did nothing at all, on every
  platform, as the list of the image's stacks never showed
  (OpenXTalkPaul). It opens in the middle of the screen with the first
  stack picked, and Import brings that stack in with its resource fork.
  An image kept in a MacBinary file is read, and an HFS+ volume or a
  compressed .dmg, which the importer does not read, is named, with how
  to make a copy it reads, where it was "not a HyperCard stack" (#261).
- **An import summary that never showed.** The window that says what a
  HyperCard import brought in and what it did not stayed hidden. It
  shows in the middle of the screen (#261).
- **Go back after an import.** In the session a stack is imported in,
  which in the web Stack Player is every session, a stack's first `go
  back`, or a `pop card` after its own `push recent card`, went to the
  import's hidden menus substack or to one of the HyperCard Library's own
  windows, and Carrie's Coins and Datebook+ stopped there. They go back
  through the stack's own cards now (#261).
- **Imported HyperCard stacks in the IDE.** In a stack imported from
  HyperCard, the engine names a control as HyperCard did (`card button
  "OK"`), and the IDE took every button, field and image for a card: the
  Inspector showed a card's properties, the right-click menu was the
  card's, and Launch Editor did nothing. Each control has its own
  Inspector and right-click menu now (OpenXTalkPaul) (#261).

Under the hood, the engine's tests print PDFs with links and cancel
them, undo in autoTab fields and show every count of cards; the IDE's
tours scroll fields, flip an animated GIF, set a button's Gravity and
inspect an imported stack's controls on Windows, macOS and Linux (#238,
#241, #244, #249, #261). The scripts inside the
IDE's binary stacks are kept as text in `stack-scripts/`, and the Linux
build checks that they match the stacks (#254). The engine's tests
write literal arrays, and every script in the repository compiles to
what it did before them, and the IDE's tests answer the list of a disk
image's stacks with Import and Cancel (#261).

#### 0.2.7-rc.6.5: the Bug Hunt, round five

OXT-Beyond 0.2.7-rc.6.5 has everything in 0.2.7-rc.6.4. In the spirit of
the Bug Hunt, here is every change since then, each listed as the bug it
squashes:

- **A Mac IDE that seemed to freeze.** With the backdrop on (View >
  Backdrop), a click on it, after a menu of the menu bar or not, brought
  the backdrop in front of the IDE's menu bar and stacks, so that only
  the palettes were left and the IDE looked frozen: macOS raises a
  clicked window after the click, also one that only closed a menu. The
  backdrop now goes back behind the IDE's windows as soon as they are
  covered, and looks again just after a click on it.
  `mouseDownInBackdrop` and `mouseUpInBackdrop` are sent as before
  (#222).
- **Paint tools named by their whole tooltips.** With Show Names on, the
  modern Tools palette names a paint tool by the first part of its
  tooltip ("Pencil Tool"), where the whole tooltip ("Pencil Tool - Draw
  a freehand line on an image") was cut off at the top and the bottom of
  its tile; the filter still finds the rest of it (#222).
- **Pale pictures for the controls and tools.** The modern look draws
  the icons of its Controls, Vector Tools and Paint Tools, as it draws
  the widgets' and its Shapes: sharp at any size, Large Icons included,
  and in the light and dark looks' colours, where the classic look's
  white and pale grey pictures were blurred and hard to see in the light
  look. Drawn Icons in the palette's menu turns them off and gives back
  the pictures; the classic look is unchanged (#224).
- **A toolbar left behind.** The toolbar under the menu bar still had
  its 2010s pictures on a grey bar, beside the modern Tools palette. It
  now has a modern look, on by default: drawn icons, sharp at any size,
  on a strip in the Tools palette's colours, light or dark as the
  desktop is and switching with it, and a toggle that is on (Select
  Grouped, Suppress Messages, Suppress Errors, Edit Group) is lit, as
  the palette marks its tool. The menus look as before. View > Modern
  Toolbar turns it off and gives back the classic toolbar, as it was in
  rc.6.4 (#225).
- **Light windows on a dark desktop.** Home, Learn, the xTalk Academy,
  About, the IDE's kit dialogs (the update check, warnings), xTalk Chat
  and the xTalk Assistant, with its Settings and Memory windows, follow
  the desktop's dark mode, with white text instead of grey, and switch
  while open, keeping what was typed in them. In the light appearance a
  few small captions on their dark sidebars are brighter (#223).
- **A light Dictionary in the dark.** The Dictionary's API and Guide
  pages follow the desktop's dark mode, with white text, and switch while
  open, as the text dictionary already did (#223).
- **An IDE that called itself LiveCode.** Choosing a new user extensions
  folder in Preferences said "LiveCode must be restarted to complete this
  change". That message and the IDE's others that called it LiveCode name
  OXT-Beyond: the restart after Reset Preferences to Defaults, the error
  dialog for a value a script throws and nothing catches, the warnings
  about stacks with the same name and about names that begin with rev,
  Search and Replace's messages about the IDE's stacks (which named a View
  menu item that does not exist), the standalone builders' errors, the
  PICT conversion offer on the Mac and the type a script-only stack is
  saved as. So do the Extension Builder's test window, the Book Library
  sample and the macOS Native App Tools sample, whose buttons brought
  LiveCode to the front instead of the IDE. Names that scripts use, such
  as the `com.livecode.*` stacks and libraries, stay (#226).
- **A crash on a script file without its first line.** The engine run on
  a file that is neither a stack nor a script-only stack (whose first
  line is `script "name"`), such as `OXT-Beyond -ui file`, crashed with
  signal 11. It ends with a startup error instead, "file is not a stack",
  and exit code -1, as for a file it cannot read (#226).
- **A crash on invisible direction marks.** Text in which a POP
  DIRECTIONAL ISOLATE (U+2069) comes after an isolate that an earlier
  one closed, such as the string ">>> " with a U+2068
  and two U+2069 before " <<<", crashed OXT-Beyond as soon as a field
  showed it, pasted, typed or set by a script, and so did OXT Lite and
  LiveCode Community. The engine's text direction code now counts each
  isolate off as it is closed, as Unicode's bidi algorithm says, and
  lays such text out; text that was laid out before is laid out as it
  was (#227).
- **A card border that did not show.** A card showed a change a script
  made to its border only when something else redrew it: a border
  turned on with a borderWidth of 20 stayed hidden, and a 3D border
  stayed after threeD was turned off. A card now shows a
  change to its showBorder, borderWidth or threeD as soon as it is
  set, as it did a change to its colours; the properties' values are as
  before (#227).
- **Windows icons in the Linux package.** The Linux and Mac packages had
  the two Windows icon files at the root of the IDE, OXT-Beyond's (the
  Windows installer's) and OpenXTalk Lite's, which nothing on those
  platforms opens. Only the Windows package has them now. The sample
  icons that the standalone builder gives a Windows application built
  on any platform stay in every package (#227).

Under the hood, every Mac build clicks a menu of the IDE and its
backdrop with real mouse events and checks with the window server that
the backdrop stays behind the IDE's windows, and the IDE's tours click
the Property Inspector's section icons with the system's mouse and in
the browser, as a person would (#222). The engine's tests print a card
with text and a graphic to PDF and check that the file holds them, where
a white page passed before, and the smoke tests start the engine on a
file that is not a stack (#226). And the engine's tests put text with
the direction marks that crashed a field into one, in each text
direction, and the tours read a card's border from the screen after each
change a script makes to it (#227). The tours check the toolbar in both
looks, and that its buttons, pictures and menus are the same to a script
in each (#225).

A script sees no difference from 0.2.7-rc.6.4: the changes are in the
IDE's own windows and messages, in the Mac's backdrop staying behind the
app's windows after a click on it, in the engine ending with a startup
error, and a field laying out text, where they crashed, and in a card
showing a change to its border at once, where it showed it at its next
redraw. The toolbar's buttons and pictures keep their names and IDs in
both looks. Two things act differently: the macOS Native App Tools
sample's buttons, which bring OXT-Beyond to the front instead of
LiveCode, and the View menu, which gains a Modern Toolbar item after
Toolbar Text, moving the items below it down by one. On Linux and macOS
the IDE's folder no longer has the two Windows icon files, which no
script of the IDE reads; a Windows standalone built there from a stack
whose icon was one of them gets the generic icon, with a warning.

#### 0.2.7-rc.6.4: the Bug Hunt, round four

OXT-Beyond 0.2.7-rc.6.4 has everything in 0.2.7-rc.6.3. In the spirit of
the Bug Hunt, here is every change since then, each listed as the bug it
squashes:

- **Tools palette icons you could hardly see.** In the light appearance
  the modern look's window is a shade darker, and the white check box
  and radio button icons of macOS and Linux are drawn dark. The widgets'
  icons are larger and closer together (26 points in tiles of 34 by 34,
  instead of 20 in tiles of 48 by 30), so more of them fit across a wide
  palette, and Large Icons in the palette's menu makes the icons and
  tiles half as large again (#211). The modern look's Shapes are drawn
  from the shapes, in the icons' colour, so they are sharp at any size
  and can be seen on the dark look; the classic look is unchanged
  (#217).
- **No way back to the modern palette.** The classic look has a "Modern
  look" button above its tools, as well as Tools > Modern Tools Palette
  (#211).
- **Inherited values unreadable in the dark.** The Property Inspector's
  grey inherited values, such as the font menu's "(Text)", are a light
  grey on the dark appearance's dark controls, so they and the font
  menu's list can be read (#211). That holds on macOS and Windows too,
  where the system draws those controls, and on an Inspector with a
  background colour of its own (#217).
- **Popups on top of the object.** The Gradient and graphic effect
  popups open beside the Inspector, where they cover neither it nor the
  object being edited, on the screen the Inspector is on; when every
  place there would cover the object, the Gradient popup opens to the
  Inspector's left, as before (#211, #217).
- **Breakpoints that never stopped.** HyperXTalk's `the sql date`, and
  the convert command's `sql date` format (or `sql`),
  `YYYY-MM-DD HH:MM:SS` in local time, work, so its stacks that use them
  compile; a handler that did not compile had breakpoints that never
  stopped. `from sql date` also takes a date alone. `sql` is not a
  reserved word, so a variable, handler or custom property named sql
  works as before (#211).
- **The years 0 to 99 on the web.** A year from 0 to 99 written with
  more than two digits (`0099-10-24 14:30:05`, or `0099` in dateItems)
  is that year, as on Windows, macOS and Linux, instead of 1900 to 1999;
  a two-digit year still goes through the centuryCutoff (#211).
- **Message Box lists stuck in the old appearance.** Its Front Scripts,
  Back Scripts, Pending Messages and Stacks in Use lists follow a switch
  between light and dark, instead of changing only when another tab was
  shown (#208).
- **A Mac Tools palette left in the old appearance.** After a switch
  between light and dark on macOS, the palette looks again for a few
  seconds and draws itself again if it was drawn in the old one (#213).
- **A Mac Tools palette that opened light in the dark.** On Apple
  Silicon `the systemAppearance` could come back empty, as the engine
  filled in only half of it, and the modern Tools palette then took its
  light colours in the dark appearance; it is "light" or "dark" every
  time now (#220).
- **HyperCard sounds that came in as noise.** Sounds whose 'snd '
  resource starts with a nullCmd (a fifth of the sounds on one CD) are
  read from their real header (#207).
- **HyperCard stacks that stopped.** On Windows, a stack whose name has
  a character Windows refuses in a file name ("WhatIsIt?") imports from
  a disk image and keeps its name. A stack's handler named like a
  command ("sort", "rename", "remove") is reached by its bare calls, and
  menu items written "in menu", by their place ("last menuItem") or
  without "the" work. `the heapSpace` reads 16 MB, so stacks that check
  for memory run; "Quit HyperCard" closes the stack in the IDE instead
  of quitting OXT-Beyond; openCard and HyperCard's other messages called
  as commands no longer stop with "can't find handler". The HyperCard 2
  Home stack's handlers that stacks call (getHomeInfo and others) are in
  the HyperCard Library, palettes no longer run the stack's openStack
  again as they open, and stacks named with a comma or a number import
  fully (#207).
- **An MCP Bridge that only said "timed out".** A call held up by a
  question, a paused script or a dialog says what it waits for, and new
  tools stop a paused script, answer a dialog a stack opened and import
  HyperCard stacks. run_code on a stack gives the error's text and line,
  HyperCard stacks' controls are labelled and searched correctly, and on
  Windows the bridge's question before a run stays in front of other
  windows (#210). A call that waited behind one that timed out is sent
  and answered, instead of being told that OXT-Beyond closed the
  connection (#217).
- **JSONToArray: "can't find handler".** The IDE has Monte Goulding's
  mergJSON external again, built from its source into `Ext/mergJSON` on
  Windows, macOS (Apple Silicon included) and Linux, so stacks written
  for LiveCode can call `JSONToArray` and `ArrayToJSON` as they did
  there, and the OAuth2 library, which calls them, works. The Standalone
  Settings list mergJSON under Inclusions, and a standalone for the
  platform the IDE runs on can include it (#214).
- **HyperXTalk stacks that would not compile.** `the microseconds` (also
  `the long microseconds`), the `matches wildcard` and `matches regex`
  operator, and the HyperXTalk Compatibility library's `iff`,
  `quotedPrintableEncode`, `quotedPrintableDecode` and `microseconds()`,
  with no new reserved word; the Script Editor's right-click menu has
  Comment and Uncomment, as its Edit menu does (#215).
- **A Geometry Manager that did nothing on the web.** A number above
  2147483647 that a script computed (the milliseconds, a sum) keys an
  array by its own digits, as on the desktop, instead of every one
  becoming the key "2147483647", so the Geometry Manager's settings take
  effect in the web IDE and web standalones; the web IDE's Geometry pane
  fits the web's theme (#216).
- **Vertical sliders that looked like scrollbars on the web.** In the
  web engine a vertical slider (a scrollbar whose style is "scale") is
  drawn as a horizontal one is, on its side: a groove, a thumb that
  points right and tick marks to its right, as a vertical Windows
  trackbar has them, instead of the engine's older look, a grey trough
  with a block for a thumb; a click and a drag find the thumb where it
  is drawn. Desktop sliders are drawn as before, in a look set by script
  too (#219).
- **Menu ticks you could not see on Linux.** On a dark desktop theme a
  menu item's tick, radio dot and submenu arrow are white, so options
  such as File > Import Stack's HyperCard settings show as ticked; a
  light theme's menus, and menus with a colour of their own, are drawn
  as before (#217).
- **A Linux player you could not make.** When the Player tool was off as
  the IDE started (as a first start without /usr/bin/mplayer leaves it),
  turning it on in Preferences lets you make a player again, and a
  player made by script shows its properties in the Property Inspector,
  Source included. The setting only hides the tool, saves at once and
  takes effect without a restart, and on macOS and Windows it hides the
  tool too (#217).
- **A Menu Builder that stopped halfway.** On a stack with a menu bar it
  opens fully, with its lists of menus and items filled, instead of
  stopping on a handler that does not exist, and "New Main Menu" marks
  the stack as edited again; its lists' text follows the dark
  appearance. The App Browser's Delete of an audio or video clip no
  longer stops on the same handler (#217).
- **A Mac menu bar under the menu bar, with dead buttons.** Made a
  window in Preferences > Appearance, the IDE's menu bar opens with all
  of its title bar below the Mac's own menu bar, and a drag leaves it
  where it was put; it was moved down by its own height and 20 points
  more, and its buttons stopped working, as did those of a palette then
  dragged under it (#217).
- **Wrong times on 32-bit Linux.** The Time zone library's
  ToUniversalTime and FromUniversalTime gave a wrong time or an error
  for every time on 32-bit Linux, as they handed the C library a 64-bit
  time where it takes a 32-bit one; they give the right times now
  (#217).
- **Stark white Mac controls.** On macOS 10.14 and later, text and list
  fields have their frame again, a tabbed button shows its tabs and
  pane, a slider's knob is no longer cut off, and an idle or disabled
  scrollbar, slider or progress bar is drawn instead of vanishing. A new
  global property, `useSystemWindowColor` (Preferences > Appearance >
  Stacks in the Mac's window colour), draws a Mac stack with no
  backgroundColor of its own in the system's window colour instead of
  white; it is off unless set (#212).
- **A web site that kept the last release.** A release that reuses
  main's builds starts the GitHub Pages site's update again, instead of
  skipping it (#206).

Under the hood, the extensions' own tests (the JSON library's
JSONTestSuite cases, the widgets' and libraries' tests) run in every
platform's build for the first time, and the IDE screenshots check more
of the Tools palette, the Inspector, the menus and light/dark switching.

A script sees these differences from 0.2.7-rc.6.3, each a fix.
`the sql date`, `the microseconds` and the `matches` operator are read
only where a line did not compile without them, so a line that compiled
means what it did; the one difference is that a `merge` template's
`[[...]]` or `<?...?>`, or a `send` parameter given as text, that does
not compile without them was left as text before and is now worked out.
`JSONToArray`, `ArrayToJSON`, `iff`, `quotedPrintableEncode`,
`quotedPrintableDecode` and `microseconds()` come after a script's own
handlers of those names, which are called as before. On the web, a year
from 0 to 99 in more than two digits is that year, and a computed number
above 2147483647 keys an array by its own digits, as on the desktop. A
vertical slider on the web is drawn as the horizontal one is, on its
side, and its thumb, like the horizontal one's, is 11 pixels long (fewer
on a slider narrower than 26 pixels) where it was 30, so a click just
beyond the thumb moves it a page where it grabbed it before; its values
and messages are as before. On 32-bit Linux, and in 32-bit Android
standalones, the time zone library gives the right times, and a time
after 19 January 2038 or a result before 1970 is an error, as a result
before 1970 is on 64-bit platforms. On macOS 10.14 and later, fields,
tabbed buttons, sliders, progress bars and scrollbars are drawn as they
are meant to look, and windows stay white unless `useSystemWindowColor`
is set; a script that used that name for a custom property of its own
reaches the engine's property. On macOS, `the systemAppearance` is
"light" or "dark" every time it is read, where on Apple Silicon it could
be empty. Imported HyperCard stacks run more of their scripts; stacks
imported and saved before, and ordinary stacks, are untouched.

#### 0.2.7-rc.6.3: the Bug Hunt, round three

OXT-Beyond 0.2.7-rc.6.3 has everything in 0.2.7-rc.6.2. In the spirit
of the Bug Hunt, here is every change since then, each listed as the
bug it squashes:

- **A stack lost between two web tabs.** With the web IDE, or any web
  stack, open in two tabs, a file one tab had saved in the home folder
  was deleted from the browser's storage the next time the other tab
  wrote a file, because each tab put back its own copy of the whole
  folder. Each tab now adds what it wrote and reads in what the other
  wrote, and a file changed in one tab is never put back to an older
  copy by the other (#203).
- **Submenus out of reach by touch.** On a phone or tablet (iOS Safari
  and Chrome), a tap on a menu item with a submenu closed the menu
  instead of opening the submenu, so the web IDE's deeper menus could
  not be reached; a pressed menu also took the keyboard and came to the
  front, which a desktop menu does not (#197).
- **Unreadable rows in the dark.** In the dark appearance on macOS and
  Windows, the Project Browser's and Message Box's rows were white and
  light grey under white labels; they are dark now. The Tools palette,
  the Project Browser and the menu bar follow a switch between light
  and dark without a restart (#201).
- **Linux colours from the last theme.** Switching the desktop between
  light and dark left menu text and other themed colours from the
  previous theme until a restart, and no script heard of the switch;
  the colours now follow it, and the engine sends
  `systemAppearanceChanged`, as on macOS and Windows (#201).
- **HyperCard scripts the parser refused** (#196, #198). More imported
  handlers compile instead of being left out: an answer's replies not
  in quotes or on the next line, `convert` of an expression, `the
  mouseLoc`, `the optionKey` and the like written without "the",
  `version of HyperCard`, `go to card 1 of home`, names of several
  words not in quotes, an external's arguments not in quotes,
  `select ""`, `repeat with i is`, `sort the lines of`, and more.
- **HyperCard externals that stopped a script.** The HyperCard Library
  now answers StandardFile, SelectFile, SelectDir, MultiFinder,
  CapsLock, FileExists and inKey, and HyperCard's messages that no
  handler takes end quietly, as in HyperCard (#198).
- **An import that said nothing.** File > Import Stack shows a summary
  of what came in and what is missing (File > Import Stack > Show
  Import Summary turns it off) (#198, #200).
- **HyperCard stacks in colour.** An imported stack opened with the
  IDE's look; it now has HyperCard's black-and-white look, in the IDE
  and in the Stack Player (File > Import Stack > Classic HyperCard Look
  turns it off) (#200).
- **A silent SpeakString.** `SpeakString` and `Say` in an imported stack
  speak, through the browser's speech synthesis in the Stack Player
  (#200).
- **HyperCard sounds left behind.** The engine's importer leaves out a
  stack's MACE 3:1 and 6:1 sounds, so many HyperCard stacks played no
  sound at all. File > Import Stack and the Stack Player now decode
  them into audio clips named as the sounds were, with an IDE-only port
  of FFmpeg's MACE decoder (LGPL 2.1 or later), and the import summary
  counts only the sounds still missing (#202).
- **Card scripts that never heard a background click.** In HyperCard,
  a message that a background's button or field did not handle went to
  the card before the background, and stacks often caught background
  clicks in the card script; OXT sent them past the card, so those
  handlers never ran. HyperCard stacks' own `on doMenu` handlers did
  not compile at all. A new stack property, `hyperTalkCompatible`,
  gives a stack and its substacks HyperCard's order (card, then
  background, then stack), allows a `doMenu` handler, and sends
  `doMenu` as a message before its menu item runs. It is false unless
  a script sets it; File > Import Stack sets it on the stacks it
  imports (File > Import Stack > HyperCard Message Order turns that
  off), and so does the Stack Player for a HyperCard stack (#204).
- **More HyperCard scripts the parser refused** (#204). `put x in y`,
  `on` and `off` as values, `doMenu` with a bare word, `play` with its
  notes not in quotes, and `send ... to card` after `then` or `else`
  are rewritten as the stack is imported.
- **An assistant tied to a few services.** The xTalk Assistant's
  Settings have a Services menu that sets it up for OpenRouter, Groq,
  Google Gemini, DeepSeek, Mistral, Cerebras, Together AI, Fireworks
  AI, Hugging Face or xAI, each with its own key (a key typed for one
  service is never sent to another), and Local adds llama.cpp, Jan,
  vLLM and KoboldCpp to LM Studio and Ollama. The xTalk MCP Bridge's
  Other MCP Apps... gives the command for Codex and Gemini CLI and the
  MCP JSON that Cursor, VS Code, Windsurf, LM Studio and other apps
  read (#195).
- **A web site that kept the last release.** A second deploy of the
  GitHub Pages site from one commit kept the first, and a release made
  by the "Tag a release" workflow never reached the site; each deploy
  now has a build version of its own, and publishing a release starts
  the site's update (#193, #194).

Measured on a corpus of 2,202 HyperCard stacks with the same engine,
File > Import Stack now leaves 2,667 handlers that do not compile,
where 0.2.7-rc.6.2 left 3,209 (17% fewer), and none that compiled
before fails now; 389 of the corpus's 389 MACE sounds, in 32 stacks,
come in as audio clips, where 0.2.7-rc.6.2 brought in none; and the
script errors met while running the stacks went from 4,830 to 4,632.

A script sees these differences from 0.2.7-rc.6.2. On the web, a
file another tab of the same site saved in the home folder appears in
this tab's home folder too, where before it could vanish from the
browser's storage; with one tab, what is kept is as before. On Linux,
the engine sends `systemAppearanceChanged` when the desktop switches
between light and dark (`the systemAppearance` still answers "light"
there, as before). In the dark appearance on macOS and Windows, the
Project Browser's and Message Box's rows have dark colours. A HyperCard
stack imported from now on has more of its scripts compiled and
rewritten, opens with the classic black-and-white look and with
`hyperTalkCompatible` set, so its background messages reach the card
first and its `doMenu` handlers run, as in HyperCard; stacks
imported and saved before, and ordinary stacks, are untouched.

#### 0.2.7-rc.6.2: the Bug Hunt, round two

OXT-Beyond 0.2.7-rc.6.2 has everything in 0.2.7-rc.6.1. In the spirit
of the Bug Hunt, here is every change since then, each listed as the
bug it squashes:

- **macOS: a start-up that never finished.** The IDE could stop with
  the splash still open and the palettes never shown, because the
  engine waited forever for a window hidden before its redraw came. It
  now lets go of that wait, and waits at most half a second for a
  redraw that is slow to come (#183).
- **Linux: a browser widget that would not take typing.** A click into
  a browser widget's page did not give it the keyboard under GNOME
  (Mutter) or openbox, so the Dictionary's search field stayed empty
  (#180).
- **Linux: tiny pages and cursors at HiDPI.** On a desktop at 200% or
  more, the browser widget drew its page at half size and cursors made
  from images (the IDE's pointing and grab hands) were tiny; the
  browser widget and the other native layers also ignored a stack's
  `scaleFactor` and `fullscreenMode` (#180).
- **The modern Tools palette.** On Windows, turning a section on or
  off from its menu, or choosing Classic Look, left the palette empty; a
  look changed while the palette was closed stopped at an error and left
  a narrow strip of tiles; and it drew piece by piece for seconds, where
  it now builds in about 0.2 seconds. The last bug was that the nicer
  palette hid behind a menu: the modern look is now the default, and
  anyone who chose the classic look keeps it (#181).
- **A title bar out of reach.** A stack that opened with its title bar
  above the screen, or too far to a side (a HyperCard stack at 0,0, or
  one a script moved), could not be dragged. The IDE now moves it just
  far enough onto the screen to grab, and does not mark it as changed
  (#177).
- **The remastered examples.** After a click, the arrow keys turned the
  page instead of playing Animate a Letter, Play a Video's Theater and
  the Balloon Game; a tile clicked to go to another card was still lit
  when you came back to it; and the cursor stayed a hand over
  everything (#177).
- **No card game in Learn.** Texas Hold'em, the xTalk Suite's poker
  game, is in Learn, with computer opponents and its card art and
  sounds inside the stack (#178).
- **HyperCard stacks that stopped with errors** (#182). Imported scripts
  stopped on dozens of HyperTalk forms that now do what HyperCard did:
  `go` to a stack that is not open (found beside the file or on its
  disk image), `go home`, HyperCard's cursors, `flash`, `picture`, the
  message box's properties, HyperCard 2.2's menus, `choose tool`,
  `set the scale`, statements continued with `\`, and more. Handlers the
  parser refused (variables named like keywords, `field next`, `global`
  lists over several lines, `answer ... with "A", "B"`, and more) now
  compile instead of being left out. A call to a stack's own XCMD gets a
  stand-in that says so in the result, instead of stopping the script
  with "can't find handler". Deleting one imported stack no longer
  breaks the HyperCard Library of every other. The Stack Player opens
  HyperCard stacks the way File > Import Stack does, whatever the file
  is named, and lists the stacks on a Mac disk image.
- **The web engine's extensions.** A C `bool` that an extension returned
  as false could come back true (#179). The web IDE had none of the
  xTalk Suite: SodiumXT, Box2Dxt, CoinXT and DataChannelXT (over the
  browser's WebRTC) now run in it, with xTalk Chat, the Box2D platformer
  and Hold'em (#179). A call into an extension the web engine does not
  have said `<name>.so: not found`, and now says the library is not
  linked into the web engine (#179).
- **The web on a phone.** In portrait, File's submenus opened off the
  left edge of the screen, out of reach; a submenu with no room on
  either side now opens over its menu, on the screen (#186).
- **A web home folder with the old name.** The web home folder was
  still called `/livecode`; it is `/openxtalk` now. `/livecode` stays as
  a link to it, so scripts and saved paths that name it keep working,
  and what the browser kept for `/livecode` is copied over on the first
  visit, leaving the old copy as it was (#186).
- **Web pages that would not start.** A browser that kept another
  version's copy of an engine file stopped with "import object field
  ... is not a Function", and a site behind Cloudflare's Rocket Loader
  with "The engine could not start in this browser"; the Stack Player
  showed the old copy of a stack when a newer one of the same name was
  opened (#177).
- **No web IDE of your own.** Every release now has
  `OXT-Beyond-<version>-web-ide.zip`, the web IDE with a small server
  (`serve.py`, `Start Web IDE.bat`) to run on your own computer or web
  server (#185), and the web IDE and the Stack Player are on the
  repository's GitHub Pages site (#187, #188, #189).
- **An assistant that needed the cloud.** The xTalk Assistant's
  Settings have a Local menu that uses a model running on your own
  computer in LM Studio or Ollama, with no key; it skips a local
  model's thinking and says what to try when the server is not running
  or the model's context is too short. Anthropic stays the default
  (#184).
- **An iOS build nobody could use.** OXT-Beyond does not support iOS,
  so the iOS build and its libraries are gone from the source. Desktop,
  Android and web builds are unchanged (#177).

A script sees these differences from 0.2.7-rc.6.1. On the web,
`specialFolderPath("home")`, and the documents, desktop, preferences
and support folders under it, are under `/openxtalk` instead of
`/livecode`, and a path resolved through the old name reads
`/openxtalk` (files read and write under both names). In the web
engine, an extension's C `bool` result of false is false, and a call
into an extension the web engine lacks still throws `unable to load
foreign library '<name>'`, with the reason
`<name>.so: not linked into this web engine (a browser loads no native
library)` instead of `<name>.so: not found`. A HyperCard stack imported
from now on has its library substack named
`HyperCard Library (<stack name>)` instead of `HyperCard Library`, and
more of its scripts are rewritten as they are imported; stacks
imported and saved before are left as they are, and ordinary stacks
are untouched. In the IDE, a stack that opens with its title bar off
the screen is moved onto it, so its `rect` differs from the one saved.
On Linux, a browser widget follows the stack's `scaleFactor` and
`fullscreenMode`, as on Windows and macOS. The IDE's iOS deploy
libraries are gone; the Preferences' calls to them answer that no iOS
SDK is installed, as on a computer without Xcode.

#### 0.2.7-rc.6.1: the Bug Hunt's fixes

OXT-Beyond 0.2.7-rc.6.1 has everything in 0.2.7-rc.6 and the fixes for
what play testers reported against it:

- **Linux at HiDPI.** On a desktop scaled to 200% or more (GNOME,
  Cinnamon, MATE, Xfce and KDE publish the scale; `GDK_SCALE` and
  `Xft.dpi` count too), the IDE and every stack are drawn at the
  desktop's scale, as on a Retina Mac, where they were half the size of
  everything else. Text in a scaled stack is no longer drawn twice the
  size and garbled, and is measured at the size it is drawn. Start with
  `GDK_SCALE=1`, or set `the usePixelScaling` to false, for the old
  sizes.
- **Linux audio clips play** through PulseAudio or PipeWire, where they
  were silent without EsounD, and the sound becomes "done" when a clip
  has played, so `wait until the sound is "done"` returns.
- **Safari no longer reloads the web IDE**: the web engine is built so
  that Safari's WebAssembly compiler needs a fraction of the memory it
  did.
- **The web**: answer and ask dialogs and drop-down menus show in the
  Stack Player's full screen; a drop-down menu's scroll bar can be
  clicked and dragged; installing a widget's `.lce` in the web IDE no
  longer shows a "no shell" error; the web IDE keeps the dictionary's
  extension docs between visits and its Home draws less while the
  browser is not in use.
- **The Mac IDE**: the menu bar's Y offset from the preferences
  survives a restart, and a Mac with a camera notch docks the menu bar
  below the notch (#174); any external script editor can be chosen in
  Preferences, and scripts open in the editor chosen (#173).
- **The macOS user folder is `~/Documents/OXT-Beyond`**, where it was
  `~/Documents/OXT-Beyond extensions` (#175). The IDE moves the old
  folder on its first start, when nothing is at the new place yet, and
  leaves a link with the old name, so paths saved into it still work.
  A folder chosen in Preferences is not moved.
- **The modern Tools palette**: the section captions and the names are
  no longer cut off at the bottom.
- **Saving**: a stack save or object copy whose final write fails
  reports the error, where it reported success with a damaged file.
- **revBrowser on 64-bit Windows**: a page asking for a user name and
  password no longer risks a crash.

A script sees these differences from 0.2.7-rc.6. On a Linux desktop
scaled to 200% or more, the screen rects are in points, `the
screenPixelScale` and `the systemPixelScale` give the scale and `the
usePixelScaling` is true; at 1x nothing changes. On any Linux desktop,
`the formattedWidth` of text in a stack whose `scaleFactor` is not 1
can differ from rc.6's by fractions of a point per character, and
`play audioClip` finishes and sends `playStopped`. On macOS, an engine
run without a UI (`-ui`) finishes a played clip a second after its
length, where it never finished; with a UI nothing changes. On macOS,
in the IDE, `revEnvironmentCustomizationPath()` is
`~/Documents/OXT-Beyond` unless a folder was chosen in Preferences or
the new place was taken. On every platform a save whose length
write-back fails returns that error. On the web, an SQLite commit in
the home folder returns before the browser's storage has it, as every
other file there already does, and `revCopyFile` and `revCopyFolder`
copy instead of throwing `no shell`. Pull request
[#172](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/pull/172)
lists every change.

#### 0.2.7-rc.6: Bug Hunt, the xTalk Academy, and the IDE in Learn's look

OXT-Beyond 0.2.7-rc.6 "Bug Hunt", a test release frozen for play
testing, has everything in 0.2.7-rc.5, and:

- **The xTalk Academy** (*Help > xTalk Academy*, or "New to coding?
  Try the Academy" in Learn and "Learn to code" on Home): a course in
  programming for beginners and schools, in conventional xTalk. Its 47
  lessons are in three courses: Coding with xTalk (31 lessons, from
  sequence and variables to searching, sorting and recursion), Projects
  (10 small programs) and For teachers. Each lesson has examples to try,
  quick checks and a challenge, which is marked by running your code
  against tests. The playground beside it runs code in a sandbox stack,
  stops a loop that runs on after ten seconds, explains errors in plain
  words and marks the line. The courses are text files in
  `Toolset/palettes/academy/courses` that a teacher can change.
- **Home on the desktop** (*Help > Welcome to OXT-Beyond*): the
  six-page welcome with live examples that the web IDE opens at startup,
  worded for the desktop, with your recent stacks on its last card. It
  opens at startup only if you turn on "Show Home at startup" in its
  sidebar.
- **A Release Notes window** (*Help > Release Notes*, and every Release
  Notes button), in the look of Home and Learn: every release from the
  changelog, newest first, with its notes from this README and every
  change it brought, each linked to its pull request, and a search.
  **Classic notes** (or the Option (Alt) key) opens the old window.
- **A modern Tools palette** (*Tools > Modern Tools Palette*): the
  objects and tools as tiles in Learn's look, light or dark with the
  system, in sections that fold, with a filter, names that can be shown
  (a long name shrinks or wraps rather than being cut off), and a window
  you can size freely. The classic look stays the default and its
  settings are untouched.
- **The IDE's questions in Learn's look.** Help > Check for Updates,
  every window of the xTalk MCP Bridge and the warning before a stack
  opens use a new dialog: a dark header with the question, Learn's
  callouts, code on Learn's code panel in colour with a Copy button, and
  the same buttons as before. The warning before a stack opens adds
  Cancel, and Peek shows the file's scripts in colour. With the Option
  (Alt) key down, in the web IDE, or in another xTalk's IDE, the old
  dialogs open. The xTalk Assistant's windows take Learn's look too.
- **Windows that can be made bigger**: Home, the new dialogs, About,
  Release Notes and the xTalk Assistant's Memory window. Each opens at
  the size it had and cannot be made smaller.
- **File > Import Stack works in the IDE again.** In 0.2.7-rc.5 it did
  nothing after the file dialog, because the two HyperCard libraries were
  loaded but not in the message path. A second import no longer takes
  the first stack's "HyperCard Library", and the library is no longer
  left open as the topStack.
- **HyperCard stacks on the web.** A HyperCard stack imported and saved
  on the desktop now opens in the Stack Player, where it stopped with
  "can't find handler playerLog". A stack whose openStack or openCard
  fails (usually an XCMD it no longer has) opens, and the player shows
  the error in a dialog, where it said "Could not open".
- **The xTalk Suite demos open built**, in the middle of the screen,
  where No Cloud Quick Share and Torrent Client built their windows as
  you watched.
- **The Calendar and Pie Chart widgets load** where the IDE cannot
  compile them, where the Extension Manager showed them red. With Paul
  McClernan's changes
  ([#154](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/pull/154)),
  a new pie chart draws its labels in its own colour and font, so they
  show in dark mode, and takes its sector colours from `sectorColors`.
- **The web IDE makes a player** (Object > New Control > Player stopped
  on a script error), and its Help menu has Release Notes.
- **The web IDE's MCP Bridge from a Cowork or Code session.** Claude
  Desktop starts two copies of the bridge's server, and only one can hold
  the web IDE's port; the other now passes its calls to it, where it
  failed with "Port 47861 of this computer is taken". The note on
  Claude Desktop's built-in Node.js under 0.2.7-rc.5 still holds.
- **The Bug Hunt look**: new splash screens, installer art and banner,
  and the release name "Bug Hunt" in the About window.

A script sees these differences from 0.2.7-rc.5. The backScripts of
the IDE hold the two HyperCard libraries, `revHyperCardScriptLibrary`
and `revHyperCardDiskImageLibrary`, which were loaded but not in the
message path. A pie chart saved before this release keeps its black
labels in the default font (its `themedLabels` is false), and draws its
sectors in the default colours when it opens: 0.2.7-rc.5 did not load
its colours, so its sectors could not paint. It has two new
properties, `sectorColors` and `themedLabels`;
a new one draws its labels in the widget's foreground colour and font
and starts with twelve sectors. With more sectors than colours every
sector is painted (painting stopped at the first sector without a
colour), and `sectorClicked` names the sector under the click after a
resize or new values (it could name the one from the first paint). In
the Stack Player, a stack whose openStack or openCard throws opens with
an error dialog, where the player said "Could not open"; the player's
handlers that it calls after `go` are private. The IDE's own flow
differs: Help has two new items (Welcome to OXT-Beyond, at the top, and
xTalk Academy) and Tools one (Modern Tools Palette);
`tOpenReleaseNotes` of the Preferences opens the stack
"revReleaseNotes" (with the Option key down, `ReleaseNotes.oxtstack` as before);
the warning before a stack opens is modal, so several stacks chosen at
once are asked about in turn; the MCP Bridge's `mcbAsk` passes its
asker's `mcbConfirm` an optional fourth parameter; the IDE library has
`revIDEKitDialog`; and the Academy, Home's startup switch and the
modern Tools palette keep their settings as new preferences. `answer`,
`ask` and the classic windows are unchanged, and desktop engines and
stacks are otherwise unchanged. Pull requests
[#151](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/pull/151)
and
[#156](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/pull/156)
to
[#169](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/pull/169)
list every change.

#### 0.2.7-rc.5: HyperCard scripts that compile, xTalk Chat, and the xTalk Suite's apps

OXT-Beyond 0.2.7-rc.5, a test release and the last candidate before
0.2.7, has everything in 0.2.7-rc.4, and:

- **HyperCard scripts that compile.** About one HyperCard script in ten
  did not compile here (a variable called `group` or `name`, a handler
  called `doMenu`, `the message box`, `of cd`, notes after `play`), and
  one bad line lost every handler of its script. File > Import Stack now
  rewrites each script that does not compile, leaving strings and
  comments alone, and keeps the HyperTalk of every object it changes. A
  handler that still does not compile passes its message, with its
  HyperTalk commented out inside it to fix by hand. Over 2,186 HyperCard
  stacks, the handlers lost went from 21.8% to 3.3%, and no script that
  compiled stopped compiling. The rewritten scripts call a small
  library, added to the stack as the substack "HyperCard Library" and
  made its behavior, where HyperCard's Home stack was. File > Import
  Stack > Make HyperTalk Scripts Compile turns it off.
- **Stand-ins for the HyperCard externals stacks call most.** An XCMD
  or XFCN is 68k code this engine cannot run, so a call to one failed
  with "can't find handler". The HyperCard Library now answers 22 of
  them, which 503 of the 2,186 stacks call: the file dialogs FileName,
  NewFileName and PutFile; PopUpMenu and HPopUpMenu; the list dialogs
  XScrollBox, ShowList and DoList; PrintField; Speak and Talk, where
  there is speech; HCBalloon as the target's tooltip; MaxDepth; and
  Promptoid. NewMenu, DeleteMenu, ShowMenu, Dialoger, ShowDialog,
  ResCopy, Search, ColorizeHC and popUp give the error an XCMD would.
  The dialogs and popups are verified statically and need a pass in the
  IDE.
- **More stand-ins, and no XFCN stops a script.** The library also
  answers EnableMenu, CheckMenu and ChangeMenu, AddColor, MacinTalk
  (Phonemes, SayPhonetic, MacinTalkSay, TurnSpeechOn and Off, SetPitch,
  SetRate), LeafName, killPalette, ZoomRect, Progress, CopyRes,
  ModResCopy and the Pioneer, Panasonic and Sony videodisc drivers. An
  XFCN of the stack's resource fork that the library does not answer
  now gives empty, as an XCMD already did nothing, so the script goes
  on; up to 0.2.7 it stopped there. A stack imported before keeps the
  library it was given.
- **The import summary in three parts.** The window File > Import Stack
  shows after an import now reads Converted (the scripts rewritten, and
  the icons, cursors, sounds, pictures and palettes made from the
  resource fork), Stood in for (the XCMDs that do nothing and the XFCNs
  that give empty) and Dropped (the handlers and lines left out, the
  sounds, pictures and resources not converted, the fonts this system
  lacks), on one screen.

- **xTalk Chat** (*Development > Plugins > xTalk Chat*): a chat in the
  IDE for the people using xTalk who choose to go online, with public
  rooms, who is online now and private messages, over Nostr through the
  xTalk Suite extensions OXT-Beyond ships built in, so there is no
  server of ours. It connects to nothing until you press **Go online**
  in its window, which first says what goes to the relays and who can
  read it; the environment variable `OXTBEYOND_XTALK_CHAT=off` keeps it
  off for good. Its key and name are kept in `.oxt-beyond/xtalk-chat`
  in your home folder (see [Where OXT-Beyond keeps your
  files](#where-oxt-beyond-keeps-your-files)).
- **Three xTalk Suite apps in Learn**, under "xTalk Suite demos": No
  Cloud Quick Share (send a file of any size with a short code, straight
  from one computer to another), Torrent Client and Box2D Platformer,
  each a stack whose script is the suite's own, on the extensions
  OXT-Beyond ships built in (see
  [tools/examples](tools/examples/README.md#xtalk-suite-demos)).
- **A new About window**, in the look of Home and Learn: the version,
  the release's name, the build and the engine with a Copy version
  button, the about text, and the licences. With the Option (Alt) key
  down, Help > About opens the classic window as before.
- **The Dictionary is no longer blank** when Preferences > Dictionary
  chooses the text dictionary. LiveCode's Dictionary still opens then
  (Help > Dictionary with Shift, an entry's link in the Script Editor or
  the inspector), but its page and data were never made, so the
  Documentation Cache folder stayed empty. It makes them the first time
  it opens.
- **The Extension Manager is light again**: its rows are white and
  light grey with dark text, as before 0.2.7-rc.4, in the light and the
  dark appearance. The Repo and Playground tabs, web pages that were
  slow to load, are gone; Install extension installs a package from a
  file.
- **The Standalone Settings' Web card on macOS 26** is whole again: it
  showed its heading and nothing else, so a stack could not be built for
  the web there.
- **The web IDE's MCP Bridge under Claude Desktop.** The desktop
  extension that Claude Setup downloads now serves when Claude Desktop
  starts it with its own built-in Node.js, where before it never
  started ("Request timed out"). With Claude Desktop's built-in
  Node.js, Desktop can still fail to reach it ("Unable to connect to
  extension server"): turn off *Use Built-in Node.js for MCP* (Settings
  > Extensions > Advanced settings) and it connects. Desktop starts two
  copies of the server and only the first holds the web IDE's port, so
  use the bridge from a regular Claude Desktop chat.

A script sees these differences from 0.2.7-rc.4. A HyperCard stack
imported with File > Import Stack (or from a disk image) has rewritten
scripts, the "HyperCard Library" substack as its behavior, its original
HyperTalk in `uHyperCard["script"]` of each changed object and a list
of the changes in the stack's `uHyperCard["scripts"]`, and one more line
in its hcImportStat; with the menu item off it comes in as before. In
such a stack, scripts that compiled already change in two ways only: a
`doMenu` command goes to the stack's own `doMenu` handler (now
`hcDoMenu`, which never compiled before, so never ran), and
`the version` reads `2.4.1`, HyperCard's, where it read the engine's.
A call in such a stack to one of the 22 externals above that the stack
does not define itself reaches the library's stand-in, at the end of its
message path, where it threw "can't find handler".
Open Stack, `go stack` and `import stack` on a HyperCard file, and stacks
imported earlier, are unchanged; the IDE loads one more library,
`revHyperCardScriptLibrary`, whose handlers start with `revHyperCard`.
On a Mac,
revcommonlibrary's private `_revEnvironmentPlatform` always says "MacOS
X", so on macOS 26 the IDE's font helpers return Lucida Grande at 11
where they threw; on macOS 10 to 15, Windows and Linux nothing changes.
`mbOpenAbout` of the menu bar opens the stack "revAbout" (with the
Option key down, "aboutstack" as before); Learn's examples table has a
group "suite" and three rows; with the text dictionary chosen, the IDE
library's dictionary handlers work once LiveCode's Dictionary has
opened (its new `revIDEEnsureBrowserDictionary` makes the page and its
data); the Extension Manager has no "repo" or
"playground" frame item, its `showExtensionStore` (which the Tools
palette's more-widgets button sends) shows the Widgets list, and a
double-click on a row does nothing; and the menu bar's Development > Plugins
has an "xTalk Chat" line when its extension is installed. The MCP
Bridge's server serves however Node.js loads it, unless
`OXT_MCP_LIBRARY=1`. Desktop engines and stacks are otherwise unchanged.
Pull requests
[#146](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/pull/146)
to
[#150](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/pull/150),
[#152](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/pull/152),
[#153](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/pull/153)
and
[#155](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/pull/155)
list every change.

#### 0.2.7-rc.4: Claude in the web IDE, the Extension Manager, and polish

OXT-Beyond 0.2.7-rc.4, a test release, has everything in 0.2.7-rc.3,
and:

- **Claude in the web IDE.** Development > Plugins > xTalk MCP Bridge
  has a **Connect** choice on the web: Claude's app runs the bridge's
  MCP server in a web mode on the same computer, the page connects out
  to it, and every tool the desktop bridge has works, with running code
  and saving a stack still asked in the page first. **Claude Setup...**
  downloads a ready Claude Desktop extension or gives the command for
  Claude Code; the page and the server prove a shared key to each other
  before either takes a request. The xTalk Assistant can use Anthropic
  from the browser (see the bridge's
  [README](ide/Extensions/org.openxtalk.plugin.mcpbridge/mcp/README.md)).
- **Web menus close when the page is clicked.** In the web IDE and
  web standalones, a menu from the menu bar, or an option or popup
  menu, closes when the page around the windows, a window's title bar or
  a browser widget's page is clicked, or the page loses the focus, as a
  click outside a menu does on the desktop. Before, it stayed open until
  its own button was clicked again.
- **The Extension Manager from OXT DPE** (from Paul McClernan,
  [#139](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/pull/139)):
  a **Repo** tab on the OpenXTalk Resource Depot in place of LiveCode
  Ltd's old store page, a **Playground** tab, colours that follow the
  light or dark appearance, sample stacks opened from a row's menu, and
  installs of base64-encoded `.lce.b64` packages. The Sample Stacks and
  Snippets tabs show when an extension of that kind is installed.
- **The Stack Player finds a stack's own files through
  `specialFolderPath("resources")`.** A stack opened with its folder
  (or its `.zip`) already found the files beside it by relative paths;
  now a path built from `specialFolderPath("resources")`, as a stack
  builds one in the IDE and in its own standalone, finds them too. A
  field of links to pictures in a `resources` folder, which a user
  reported showing nothing, shows them.
- **Polish.** Home and Learn in the web IDE, the remastered examples
  and the Stack Player's sample stacks had a look-and-wording pass:
  words centred in their pills, chips, badges and circles, greys dark
  enough to read, a note in each empty grid, table and box until it
  fills, Learn's page titles on the body's column and its long index
  lines ending in an ellipsis, and small text fixes. xTalk Primer's
  checkbox and radio buttons draw their own marks, as a browser drew
  the engine's as broken arcs.

A script sees these differences from 0.2.7-rc.3. In the web IDE and
web standalones, a click on the page outside every window, or the page
losing the focus, closes an open menu with no `menuPick`, as a click
outside it on a stack already did. On the web, the xTalk Assistant's
requests leave out `Connection: close`, which browsers refuse, and its
requests to Anthropic carry `anthropic-dangerous-direct-browser-access`;
the MCP Bridge's library has four more handlers, `mcbLinkStart`,
`mcbLinkStop`, `mcbLinkHandle` and `mcbLinkLost`, and hides the IDE's
own stacks from Claude. The Extension Manager's stack is OXT DPE's
(its card "search" is now "web"). In the Stack Player,
`specialFolderPath("resources")` still returns `/boot/standalone`, but
while a stack is open `files()` and `folders()` of that folder also
list the entries beside the stack (except names the player's own files
have there), and writing through one of them writes into the stack's
own folder, which the browser keeps, where before the write went to the
player's folder, which a reload loses. In the remastered Animate a
Letter the graphic "Boundry" is named "Boundary"; Quick Start Guide's
lists of commands and functions leave out the engine's names that start
with `_`; and the xTalk Primer sample has a label. Desktop engines, the
desktop MCP Bridge and the desktop assistant are unchanged. Pull
requests
[#140](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/pull/140)
to
[#144](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/pull/144)
list every change.

#### 0.2.7-rc.3: stacks and the IDE on the web, Learn, and more of HyperCard

OXT-Beyond 0.2.7-rc.3, a test release, has everything in 0.2.7-rc.2,
and:

- **The Stack Player**, a new file of the release
  (`OXT-Beyond-<version>-web-player.zip`): a web page that opens any
  stack. Put its folder on a web server, open its `index.html`, then
  open or drop a stack file, a folder or a `.zip` with a stack and its
  files, and the stack takes the page. It carries every script library
  (the Data Grid among them), the web externals (revXML, revZip, revDB
  with SQLite, revSpeech) and the widgets and library extensions that
  run in a browser, keeps the stacks it opened in the browser for the
  next visit, and shows a script error with its object and line. Its
  home page has three whole stacks (a tour of what a stack can do in a
  page, Learn xTalk, a first course in ten lessons, and the xTalk
  Primer) and thirteen small ones, from Fireworks and Live Weather to
  Kanban Board, Markdown Notes, UI Gallery and Photo Lab, each with a
  button that shows its scripts in colour. Experimental: HyperCard
  stacks do not open in it yet (see
  [tools/web-player](tools/web-player/README.md)).
- **The IDE in a web page.** The real IDE, its scripts and stacks run
  by its own engine built for the web, with nothing to install: the
  Tools palette, the Property Inspector, the Message Box, the Script
  Editor, browse mode and the Dictionary, with stacks kept in the
  browser and downloaded or opened from your computer. It opens with
  Home, a welcome stack of live demos. It is not a file of the release
  yet: [tools/web-ide](tools/web-ide/README.md) says how to build one
  from a package and serve it.
- **Learn.** Help > Lessons, Help > Guides, Help > Demos and the
  toolbar's Sample Stacks open one window for the lessons, the guides
  and the examples, with real headings, code blocks with a Copy button,
  a search box and an index. Its gallery has a card for each example,
  saying what it shows and who made it, the Stack Player's stacks among
  them. Fourteen of the IDE's examples have a remaster in Learn's look
  (Zip Build and Zip Extract share one), each program on a stage with
  its scripts beside it; the originals
  are under Classic and open as before. Hold Option (Alt on Windows
  and Linux) to open the classic Lessons, Guides and Demos stacks,
  which have not changed.
- **More of a HyperCard stack comes in.** PICT pictures become images
  (in a hidden background group "HC Pictures"), HyperCard 2 palettes
  become substacks whose buttons send their messages, AddColor colours
  become a colour layer on each coloured card and background, and
  sounds with extended or IMA-compressed headers become audio clips.
  A stack copied off a Mac without its resource fork finds the fork
  beside it (`._Name`, `__MACOSX`, `Name.rsrc` and the other usual
  places), AppleSingle files import, and a stack whose scripts play
  HyperCard's own boing, harpsichord or flute gets a synthesised
  sound of that name, with `play`'s notes and tempo. File > Import
  Stack > HyperCard Stack... also takes a Mac disk image (a floppy or
  CD image with an HFS volume) and lists the stacks on it. The import
  log names what it still cannot convert, and warns when an icon and
  an object have the same id.
- **Web standalones.** An open menu closes when its stack's window
  moves, as a browser closes a list when the page moves under it. A
  standalone's zip unpacks deflated files over 64 KB correctly, a
  browser widget showing a local page finds the fonts and pictures its
  style sheets name, and drawing an empty region or asking for the
  rect of a closed window no longer stops the engine.
- **macOS.** The AppleScript dictionary's remaining "LiveCode" names
  say "xTalk" (from Paul McClernan,
  [#119](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/pull/119)).

A script sees these differences from 0.2.7-rc.2. In a HyperCard stack
as it is imported (a stack imported earlier and saved is unchanged):
it can have the images, background group, substacks and audio clips
above, so `the number of bgs`, `the substacks` and `the number of
audioClips` can be higher, the new objects come after every other
object and take ids above theirs, and its next id can be higher; it has
a custom property set `uHyperCard` (its resources, its XCMDs and XFCNs,
and where the fork came from) when it had a resource fork; and `play`
with notes and one of its HyperCard sounds plays the melody, so a tempo
that is not a number throws "play: bad movie location" there. With any
other sound `play` is unchanged. The IDE loads one more library,
`revHyperCardDiskImageLibrary`, whose handlers start with
`revHyperCard`. In a web standalone, a menu closed because its window
moved sends no `menuPick`, as a click outside it does not; an `answer`
or `ask` opened by a Return (a `returnInField` handler) waits for the
user where it closed at once with its default button; and showing a
window that is already on the screen no longer takes the keyboard from
the window the user clicked. Pull requests
[#118](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/pull/118)
to
[#137](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/pull/137)
list every change.

#### 0.2.7-rc.2: importing HyperCard stacks

OXT-Beyond 0.2.7-rc.2, a test release, has everything in 0.2.7-rc.1,
and:

- **File > Import Stack > HyperCard Stack...** imports a HyperCard
  stack: the stack itself, or a MacBinary or BinHex copy of it. Open
  Stack still converts one too, but runs its scripts as it opens, as
  for any stack; Import Stack opens it with messages locked, so none of
  its handlers run while it is imported. Many of the HyperCard stacks
  still around carry the MerryXmas virus or one of its clones, written
  in HyperTalk, which run from those handlers. The stack's handlers run
  as usual once you use it. A file that is not a HyperCard stack is
  refused with a message saying so, and the imported stack has no file
  name, so Save asks where to save it. Other importers can join the
  submenu later.
- **No extra empty first card.** A HyperCard stack opened with
  messages unlocked (Open Stack, or `go` to its file) got an empty card
  in front of HyperCard's first one: the IDE's newStack handler refers
  to a card of the new stack, and the engine made one on the stack
  before its cards were read. The stack now starts on HyperCard's first
  card, with HyperCard's number of cards, as it did with messages
  locked.
- **HyperCard text comes in as the right characters on Windows and
  Linux.** A HyperCard stack's text, names and scripts are MacRoman,
  and off the Mac the importer converted them the wrong way round
  (since LiveCode): a curly quote came in as "ñ" or "î", "™" as "»"
  and "®" as "¬". They now come in as the characters HyperCard showed,
  as they always did on the Mac.
- **macOS: the app describes itself as OXT-Beyond.** Its AppleScript
  dictionary says "xTalk" where it said "LiveCode" (the commands and
  their codes are the same), its document types name OpenXTalk stacks,
  and it has the usage descriptions that recent macOS versions show
  when a stack asks for the microphone, the camera, Bluetooth, speech
  recognition, notifications, Apple events or a protected folder.
  Without the microphone's, recording sound on Apple Silicon under
  macOS 15 crashed. From Paul McClernan,
  [#112](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/pull/112);
  [#113](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/pull/113)
  keeps the IDE's normal quit, with its prompt to save changes, when
  you log out or restart.
- **Dialogs and windows open whole on the screen.** An `answer` dialog
  in the IDE, or in a standalone that includes the Answer dialog, and
  the IDE's own palettes and dialogs are moved inside the screen's
  working area when they would open partly off it (on Windows a long
  answer dialog could open with its title bar above the top of the
  screen). A window that already fits stays where it was and none is
  resized. User stacks are not moved.
- **xTalk Assistant and MCP Bridge.** An error in the middle of a
  question ends it with a message instead of leaving the window busy;
  the settings are locked while a question is answered; the send keys
  are named correctly (Ctrl+Enter, or Command-Return on a Mac). The
  bridge keeps Claude's changes undoable when the assistant is turned
  off, says what a partial undo did, does nothing when a question is
  answered after the MCP server stopped waiting, refuses code too long
  to show in full before a run, and finds Node.js on a Mac when the IDE
  is opened from the Finder or the Dock.

A script sees two differences from 0.2.7-rc.1, both in a HyperCard
stack as it is imported: opened with messages unlocked, it no longer
has the extra empty first card, so its number of cards and its card
numbers are HyperCard's; and on Windows and Linux its text, names and
scripts have the characters HyperCard had where letters such as "ñ"
stood before. A stack imported earlier and saved keeps its text. (A
dialog or IDE window moved onto the screen is a change you see, not one
a script sees: `it` and the result are the same.) Pull
requests
[#112](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/pull/112),
[#113](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/pull/113),
[#114](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/pull/114),
[#115](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/pull/115),
[#116](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/pull/116)
and
[#117](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/pull/117)
list every change.

#### 0.2.7-rc.1: a new web font, and Firefox and Safari

OXT-Beyond 0.2.7-rc.1, a test release, has everything in 0.2.6, and:

- **HTML5 standalones draw text in Droid Sans and Droid Sans Bold**,
  under free licences: Google's Apache-licensed Droid fonts, with
  symbols from DejaVu Sans and Noto Sans CJK, which make each file as
  a whole SIL Open Font License 1.1 (see
  [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md)). The font they
  had, which came with LiveCode's HTML5 standalones, carried a
  commercial licence and had no bold face, so bold text was drawn
  plain. Plain text keeps its
  widths and line height. Bold text is bold and wider,
  `fontStyles("Droid Sans")` lists bold, and `the fontNames` lists
  "Droid Sans Bold" too. About 300 symbols the old font also drew
  (arrows, box drawing, circled numbers, mathematics) come from DejaVu
  Sans and Noto Sans CJK now and have other widths. A standalone's
  `standalone.zip` grows from about 4 MB to 8 MB (from 1.8 MB to
  3.9 MB as a web server sends it compressed), since both faces carry
  the Chinese, Japanese and Korean characters.
- **HTML5 standalones are tested in Firefox and WebKit**, Safari's
  engine, as well as in Chromium, by each package's automatic tests.
  Firefox found that moving a window or choosing a snapshot's
  rectangle never ended where a browser sends the mouse's events
  without pointer events; both now take either. Two differences remain
  between browsers, and the guide *Deploying Your Application* says
  what they mean for a script: in Safari a page of the stack's own
  site in a browser widget gets its `liveCode` object only once it has
  loaded, and text that an input method composes reaches a field with
  no `keyDown`. A browser widget's frame is given only the sandbox
  settings the browser knows, which changes only what Safari writes to
  its console. Touch dragging, dropping files from outside the page
  and printing to paper are checked in Chromium only, and no phone has
  run the tests.
- **Linux: what you copy stays on the clipboard after OXT-Beyond or a
  standalone quits**, when a clipboard manager that keeps it is
  running. This came with the first 0.2.6-rc.4, which was withdrawn
  while a Windows freeze was looked for; the freeze was the
  installer's file dates, fixed in the second 0.2.6-rc.4. A test
  checks it on every Linux build.
- **The xTalk Suite extensions load on older systems.** Their native
  libraries are built again from the same sources, for glibc 2.28 on
  64-bit Linux (with OpenSSL inside DataChannelXT's) and for macOS
  10.15 on an Intel Mac and 11 on Apple Silicon. Up to 0.2.6, SodiumXT
  needed glibc 2.33, DataChannelXT glibc 2.38 and OpenSSL 3, and every
  extension macOS 15, so on Ubuntu 22.04, Debian 12 or a Mac older than
  macOS 15 they did not load. The Windows libraries are built again
  too. Each package's automatic tests load every extension and call it
  in OXT-Beyond's engine, and passed with the new libraries on Linux
  (Ubuntu 24.04) and macOS 15; none has yet run on a Mac older than
  macOS 15 or a Linux older than Ubuntu 24.04.

On the desktop, a script sees one difference from 0.2.6: on those older
systems the extensions now load where they failed to. Pull request
[#111](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/pull/111)
lists every difference.

### xTalk Suite extensions

OXT-Beyond ships the extensions of the
[xTalk Suite](https://github.com/SethMorrowSoftware/xtalk-suite) built
in, in the program's `Extensions` folder. They are taken from their own
repositories at pinned commits when OXT-Beyond is packaged (see
[BUILDING.md](BUILDING.md#xtalk-suite-extensions)):

| Extension | What it is | Repository |
| --- | --- | --- |
| `org.openxtalk.library.sodium` | SodiumXT: modern cryptography through libsodium (authenticated encryption, Argon2id, X25519, ed25519, BLAKE2b, random bytes) | [SodiumXT](https://github.com/SethMorrowSoftware/SodiumXT) |
| `org.openxtalk.library.torrent`, `torrentHelpers` | TorrentXT: BitTorrent and the DHT through libtorrent, and its script helpers | [TorrentXT](https://github.com/SethMorrowSoftware/TorrentXT) |
| `org.openxtalk.library.enet`, `enetHelpers` | enetxt: reliable UDP networking through ENet, and its script helpers | [enetxt](https://github.com/SethMorrowSoftware/enetxt) |
| `org.openxtalk.library.datachannel`, `dataChannelHelpers` | DataChannelXT: WebRTC data channels through libdatachannel, and its script helpers | [dataChannelXT](https://github.com/SethMorrowSoftware/dataChannelXT) |
| `org.openxtalk.box2dxt`, `box2dxt-kit` | Box2Dxt: 2D physics through Box2D, and the Box2Dxt Kit | [Box2Dxt](https://github.com/SethMorrowSoftware/Box2Dxt) |
| `org.openxtalk.library.coin`, `coinxt` | CoinXT: Bitcoin and Ethereum cryptography (hashes, keys, addresses, HD wallets, transactions) | [CoinXT](https://github.com/SethMorrowSoftware/CoinXT) |
| `onionxt`, `onion-httpd` | OnionXT: Tor transport and onion services, and a small HTTP server on top of it (xTalk Script) | [OnionXT](https://github.com/SethMorrowSoftware/OnionXT) |
| `nostrxt`, `nostr-relay` | NostrXT: the Nostr protocol and a relay client (xTalk Script) | [NostrXT](https://github.com/SethMorrowSoftware/NostrXT) |
| `org.openxtalk.library.curl`, `curlHelpers`, `tsNetCompat`, `liburlHttp` | curlxt: HTTP(S), FTP(S), SFTP, SCP, SMTP and WebSockets through libcurl, its script helpers, the tsNet calls by name over them, and Create Classic 11's liburlHttpRequest calls | [xtalk-suite, `curlxt/`](https://github.com/SethMorrowSoftware/xtalk-suite/tree/main/curlxt) |
| `org.openxtalk.library.boxthreed`, `box3dxt-kit` | box3dxt: 3D rigid-body physics through Box3D (bodies, eight kinds of shape, joints, ray casts, contact and sensor events) and a small renderer that draws the world into a picture for an image, and the Box3Dxt Kit (a world, a camera, the keyboard and a player in a few lines) | [xtalk-suite, `box3dxt/`](https://github.com/SethMorrowSoftware/xtalk-suite/tree/main/box3dxt) |
| `org.openxtalk.library.audioxt` | audioxt: sound through miniaudio, beside the engine's own `play` (mixing, streaming, tones, 3D sound and microphone capture; WAV, FLAC and MP3) | [xtalk-suite, `audioxt/`](https://github.com/SethMorrowSoftware/xtalk-suite/tree/main/audioxt) |
| `org.openxtalk.library.xlsxt` | xlsxt: Excel `.xlsx` workbooks written (cells, formats, formulas, charts, pictures, page setup) and read back, through libxlsxwriter, zlib and Expat; also in the web engine | [xtalk-suite, `xlsxt/`](https://github.com/SethMorrowSoftware/xtalk-suite/tree/main/xlsxt) |
| `org.openxtalk.library.gamepadxt` | gamepadxt: game controllers through SDL 3 (Xbox, PlayStation, Switch and most other pads in one button layout, plugged in and out while a stack runs, with rumble, lights and virtual pads made in software); also in the web engine, where it reads the browser's Gamepad API | [xtalk-suite, `gamepadxt/`](https://github.com/SethMorrowSoftware/xtalk-suite/tree/main/gamepadxt) |
| `org.openxtalk.library.webpxt` | webpxt: WebP pictures read and written through libwebp, lossy and lossless, with transparency, and animations a frame at a time | [xtalk-suite, `webpxt/`](https://github.com/SethMorrowSoftware/xtalk-suite/tree/main/webpxt) |
| `org.openxtalk.library.barcodext` | barcodext: QR codes and barcodes read out of pictures and made as pictures, SVG or rows of squares, through zxing-cpp | [xtalk-suite, `barcodext/`](https://github.com/SethMorrowSoftware/xtalk-suite/tree/main/barcodext) |
| `org.openxtalk.library.renderthreed` | render3dxt: a 3D renderer that draws textured, lit meshes (OBJ models, PNG, JPEG, BMP and TGA textures, lights, fog, a sky, a camera, picking) into a picture for an image, on the processor or, when a stack asks, on the graphics card (OpenGL, OpenGL ES on Android, WebGL 2 in a browser), and draws what box3dxt simulates | [xtalk-suite, `render3dxt/`](https://github.com/SethMorrowSoftware/xtalk-suite/tree/main/render3dxt) |
| `org.openxtalk.library.midi` | midixt: realtime MIDI through RtMidi (the computer's MIDI ports listed, opened and sent to, and what arrives read by polling, with its timing; virtual ports on macOS and Linux); also in the web engine, where it uses the browser's Web MIDI | [xtalk-suite, `midixt/`](https://github.com/SethMorrowSoftware/xtalk-suite/tree/main/midixt) |
| `mailxt` | mailxt: email (messages with HTML, attachments and inline pictures sent over SMTP, a mailbox read over IMAP, received mail taken apart, and Gmail and Microsoft 365 sign-in with OAuth2), over the engine's own sockets (xTalk Script) | [xtalk-suite, `mailxt/`](https://github.com/SethMorrowSoftware/xtalk-suite/tree/main/mailxt) |
| `org.openxtalk.library.duckdbxt` | duckdbxt: SQL over CSV, Parquet and JSON files, and databases of its own, through DuckDB (compiled in, with Parquet and JSON; no extension can be downloaded or loaded) | [xtalk-suite, `duckdbxt/`](https://github.com/SethMorrowSoftware/xtalk-suite/tree/main/duckdbxt) |
| `org.openxtalk.library.mssqlxt` | mssqlxt: Microsoft SQL Server and Azure SQL through FreeTDS's DB-Library, which ships beside it as a library of its own (`freetds`, LGPL) | [xtalk-suite, `mssqlxt/`](https://github.com/SethMorrowSoftware/xtalk-suite/tree/main/mssqlxt) |
| `org.openxtalk.library.ocrxt` | ocrxt: text read from pictures through Tesseract 5 and Leptonica (pages, words with their places, searchable PDFs); a stack downloads the language data, none is bundled | [xtalk-suite, `ocrxt/`](https://github.com/SethMorrowSoftware/xtalk-suite/tree/main/ocrxt) |
| `org.openxtalk.library.pdfxt` | pdfxt: PDF files through PDFium, Chrome's PDF engine: pages drawn into an image, their text read and searched, bookmarks and links followed; new PDFs made, forms filled in, files merged, split and attached. PDFium ships beside it as a library of its own (`pdfium`) | [xtalk-suite, `pdfxt/`](https://github.com/SethMorrowSoftware/xtalk-suite/tree/main/pdfxt) |
| `docxt` | docxt: Word documents filled in from a template made in Word (invoices, letters, a whole mail merge), with its fonts, tables and pictures kept, and no copy of Word needed (xTalk Script) | [xtalk-suite, `docxt/`](https://github.com/SethMorrowSoftware/xtalk-suite/tree/main/docxt) |
| `org.openxtalk.library.spellxt` | spellxt: spelling checked through Hunspell, the checker of LibreOffice and Firefox: the misspelled words of a whole field marked, and others suggested; a stack downloads the dictionaries it needs, none is bundled | [xtalk-suite, `spellxt/`](https://github.com/SethMorrowSoftware/xtalk-suite/tree/main/spellxt) |
| `org.openxtalk.library.aixt` | aixt: language models that answer and chat, search by meaning, and speech turned into text, all on the user's own computer through llama.cpp and whisper.cpp; a stack names the model file, none is bundled. 64-bit desktops only | [xtalk-suite, `aixt/`](https://github.com/SethMorrowSoftware/xtalk-suite/tree/main/aixt) |
| `org.openxtalk.library.jsxt` | jsxt: JavaScript, and libraries written in it, run inside a stack through QuickJS-ng, with no browser and no network, and with limits on time and memory | [xtalk-suite, `jsxt/`](https://github.com/SethMorrowSoftware/xtalk-suite/tree/main/jsxt) |
| `org.openxtalk.library.camxt` | camxt: webcams through openpnp-capture: a camera's live picture in an image, snapshots, and its settings; a simulated camera to test a stack with. Desktop only | [xtalk-suite, `camxt/`](https://github.com/SethMorrowSoftware/xtalk-suite/tree/main/camxt) |
| `org.openxtalk.library.serialxt` | serialxt: serial ports, USB serial adapters and Arduino boards: listed, opened, read by the line and written without waiting; simulated ports to test a stack with. Desktop only | [xtalk-suite, `serialxt/`](https://github.com/SethMorrowSoftware/xtalk-suite/tree/main/serialxt) |
| `org.openxtalk.library.gpioxt` | gpioxt: a Raspberry Pi's pins, I2C and SPI, through lg on Linux; on every desktop a simulator of all three, to write a stack before it meets the board. Desktop only | [xtalk-suite, `gpioxt/`](https://github.com/SethMorrowSoftware/xtalk-suite/tree/main/gpioxt) |
| `mqttxt` | mqttxt: MQTT, for Home Assistant, ESP32 and Arduino boards and any broker, over the engine's own sockets with TLS and WebSockets, or over the browser's WebSocket in a web page (xTalk Script) | [xtalk-suite, `mqttxt/`](https://github.com/SethMorrowSoftware/xtalk-suite/tree/main/mqttxt) |
| `org.openxtalk.library.lanxt` | lanxt: services announced and found on the local network by name, as Bonjour does (mDNS and DNS-SD): other stacks, printers, speakers, web servers. Desktop only | [xtalk-suite, `lanxt/`](https://github.com/SethMorrowSoftware/xtalk-suite/tree/main/lanxt) |
| `org.openxtalk.library.osc` | oscxt: Open Sound Control messages built and read through tinyosc, for TouchOSC, QLab, Resolume, Pure Data and most show-control software; a stack sends them over the engine's own UDP sockets. Desktop only | [xtalk-suite, `oscxt/`](https://github.com/SethMorrowSoftware/xtalk-suite/tree/main/oscxt) |
| `org.openxtalk.library.artnet` | artnetxt: DMX lighting over Art-Net: levels for dimmers, LED fixtures and moving lights sent and read, and the nodes on the network found, over the engine's own UDP sockets, with no native code | [xtalk-suite, `artnetxt/`](https://github.com/SethMorrowSoftware/xtalk-suite/tree/main/artnetxt) |

- The IDE loads them when it starts, like its other built-in
  extensions; the *Extension Manager* lists them and can unload them or
  stop them loading. The script libraries are put into the message path
  when they load, so `start using stack "coinxt"` and the like, which
  the members' documentation mentions, are not needed in the IDE. They
  do no harm, because a stack name finds the built-in copy.
- The script libraries keep the stack names the members document
  (`coinxt`, `nostrxt`, `nostr-relay`, `onionxt`, `onion-httpd`,
  `box2dxt-kit`, `box3dxt-kit`, `torrentHelpers`, `enetHelpers`,
  `dataChannelHelpers`, `curlHelpers`, `tsNetCompat`, `liburlHttp`,
  `mailxt`, `docxt`, `mqttxt`),
  and only one stack of a given name can be in memory. While the
  built-in library is loaded, opening your own copy of the same file by
  its path, or loading it with
  `start using stack "<folder>/datachannel-helpers.livecodescript"`,
  makes the IDE ask what to do with the stack "already open". *Cancel*
  keeps the built-in copy in use; *Save* also writes the built-in copy
  back into the `Extensions` folder. In the IDE, load these libraries by
  name. To use your own copy instead, first unload the built-in one in
  the *Extension Manager* (and turn off "Load on startup" if it should
  stay unloaded).
- If you install your own copy of one of them (an `.lce` through the
  *Extension Manager*), the IDE loads your copy instead of the built-in
  one. For the LCB libraries this happens at once. For a script library
  it happens after you restart the IDE: until then the IDE asks about
  the stack "already open" (choose *Cancel*), and the built-in copy
  stays in use.
- For standalones, the standalone builder, when it searches for the
  inclusions a stack needs, adds an LCB library whose handlers your
  scripts use, together with its native library for the target platform.
  The extensions have native libraries for Windows x86-64 and x86, Linux
  x86-64, x86 and arm64, and macOS, except that aixt has none for
  32-bit systems (Windows x86 and Linux x86). Nineteen of the LCB
  libraries (SodiumXT, TorrentXT, enetxt, DataChannelXT, Box2Dxt, CoinXT,
  curlxt, box3dxt, render3dxt, audioxt, xlsxt, webpxt, barcodext,
  duckdbxt, mssqlxt, ocrxt, pdfxt, jsxt and spellxt) also have them for
  Android's four architectures
  (arm64-v8a, armeabi-v7a, x86_64 and x86), which the Android builder
  packs into an app; the five that open sockets (TorrentXT, enetxt,
  DataChannelXT, curlxt and mssqlxt) add the INTERNET permission to an app
  that includes them. The PDFium inside pdfxt needs Android 6.0 or later:
  on an older one pdfxt loads and refuses every call with a reason.
  TorrentXT's Android libraries need Android 7.0 or
  later, where the others run from Android 5.0: built for an older
  Android, libtorrent asks for a netlink socket that Android 11 and
  later refuse an app, and a session started paused there, listening
  nowhere. Android 5.0 and 6.0 lack a call the newer library asks for
  and will not load it (not tried on one), so give an app that needs
  torrents a minimum Android version of 7.0. Each one's smoke test runs
  in an Android app on the Android builder workflow's x86_64 emulators
  (Android 13, and Android 16 with 16 KB pages); the ARM libraries have
  not run on a device yet. An app that records with audioxt must ask
  for the RECORD_AUDIO permission
  itself. gamepadxt has no Android libraries: SDL reaches controllers
  there through a Java activity of its own, which an OXT-Beyond app does
  not have. Nor has midixt: RtMidi's Android backend needs Android 10
  and Java code of its own. aixt, camxt, gpioxt, lanxt, oscxt and
  serialxt are for desktops, and have none either. artnetxt has no native
  code, so it needs none. The standalone builder never adds the script
  libraries by itself: tick them in *Standalone Settings*, with the LCB libraries they
  need (for example `coinxt` with `org.openxtalk.library.coin`).
- In the web engine (HTML5 standalones, the Stack Player and the web
  IDE) SodiumXT, Box2Dxt, CoinXT, DataChannelXT (over the browser's
  WebRTC), box3dxt, render3dxt, audioxt, xlsxt, gamepadxt (the
  browser's Gamepad API), webpxt, barcodext, midixt (the browser's
  Web MIDI) and spellxt are linked in. TorrentXT and enetxt need sockets a page
  cannot open, and a call to them throws an error a script can catch;
  none of the other native libraries is linked in; OnionXT's script runs
  but cannot reach a tor daemon, while mqttxt uses the browser's own
  WebSocket (see [BUILDING.md](BUILDING.md#14-building-the-web-engine)).
- Both dictionaries have them: every public handler of their libraries
  has an entry in LiveCode's Dictionary, which reads it from the
  extension's source when the IDE loads the extension, and in the text
  dictionary (*Preferences > Dictionary*), which is made from the same
  sources when OXT-Beyond is built. Their guides and the rest of their
  documentation are in their repositories (`docs/`).
- **The tsNet calls.** LiveCode's tsNet external came only with its
  paid editions. `tsNetCompat` gives the same calls by name
  (`tsNetGet`, `tsNetPost`, `tsNetGetSync`, `tsNetSmtpSync` and the
  rest, with tsNet's parameter orders and callbacks), written from
  tsNet's public dictionary over curlxt, so a stack written for tsNet
  runs, and so do the asynchronous calls of the IDE's Dropbox library,
  which were written for tsNet (checked with curlxt's script tests, not
  yet with Dropbox itself).
  `tsNetVersion()` answers 1.4.5, the tsNet LiveCode last shipped.
  libURL is untouched: `get url`, `post`, `put ... into url` and the
  `the httpHeaders` family behave as before; only a script that calls
  a `tsNet*` handler reaches curlxt. A stack that tested whether tsNet
  was there (for example by trying `tsNetVersion()` and catching the
  error) now finds it. The [differences from
  tsNet](https://github.com/SethMorrowSoftware/xtalk-suite/blob/main/curlxt/docs/tsnet-compat.md)
  are listed in curlxt's `docs/tsnet-compat.md`.
  In a standalone, tick *tsNet calls (curlxt)* in the Standalone
  Settings' Inclusions pane (or let *Search for required inclusions*
  find it): the builder adds curlxt and its helpers, which it needs,
  and the standalone loads all three at startup, as the IDE does, with
  no `start using`. Up to 0.2.8 the builder added only the rows that
  were ticked, so all three had to be.
- **The liburlHttpRequest calls.** LiveCode Ltd's Create Classic
  11 added a LibURL HTTP Library; `liburlHttp` gives its three calls by
  name (`liburlHttpRequest`, `liburlHttpRequestAbort` and
  `liburlHttpRequestDestroyAll`), written from LiveCode Ltd's public
  description over curlxt. A request is synchronous, with `it` the
  array of `status`, `status-code`, `response`, `error-message`,
  `request-headers` and `response-headers`, or asynchronous, with a
  completion message of seven parameters, a progress message, request
  IDs, cancelling, and the `timeout`, `upload-file`, `download-file`,
  `is-binary`, `send-abort` and `request-id` settings. libURL is
  untouched, as for the tsNet calls. Where the description left a
  detail open (the status words other than `complete`, the unit of
  `timeout`), curlxt's
  [docs/liburlhttp-compat.md](https://github.com/SethMorrowSoftware/xtalk-suite/blob/main/curlxt/docs/liburlhttp-compat.md)
  says what it does. It pairs with the JSON Codec Library's
  jsonEncode and jsonDecode, though its jsonDecode throws on text that
  is not JSON, where Create Classic 11's article reads the reason from
  `the result`.
- Their licences (MIT, and those of the libraries built into them) are
  in each extension's `licenses` folder and in
  [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md#xtalk-suite-extensions).

### The engine

The engine is the LiveCode Community **9.7 development tree** (the upstream
`develop` branch as it was left in July 2021, version 9.7.0-dp-1), not the
9.6.3 release, plus OpenXTalk Lite's engine changes for Windows (commit
`38d5712b2`) and, from 0.2.4-rc.4, for macOS (its Apple Silicon working
copy, as merged in
[OpenXTalk-Lite-1.15](https://github.com/SethMorrowSoftware/OpenXTalk-Lite-1.15)):

- **Windows dark mode.** Dark window title bars, dark system colours
  that update when the theme changes (with a `systemAppearanceChanged`
  message and a redraw of open stacks), and dark-mode aware checkmarks
  and cascade arrows.
- **Windows 11 detection.** The engine reports Windows 11 correctly.
- **`_internal respring`.** A development-engine command that restarts
  the IDE in place: it closes all stacks and reloads the home stack.
- **Faster script editor colourisation.** Colours and styles are set in
  one pass, and comment nesting is cached.
- **OneCore voices.** revSpeech (text to speech) lists the Windows
  OneCore voices.
- **No first-run licence dialog** in the development environment.
- **SQLite 3.51.1** (was 3.34.0) for the SQLite database driver;
  OXT-Beyond has since moved it to 3.51.3 (0.2.7-rc.6.18) and to 3.54.1
  (0.2.8-dp.2).
- **Version 9.7.1-BeyondEngine**, build 25923 (see the `version` file;
  9.7.1-OXT until 0.2.7-rc.6.12). The engine version is separate from the
  OXT-Beyond product version in `ide/.version`.

**macOS dark mode and more.** On macOS the engine follows the Mac's
appearance and draws buttons, menus, scrollbars, progress bars, segmented
controls, sliders, group boxes and tab panes with AppKit
(`engine/src/osxtheme.mm`); window updates no longer wait for the Mac to
draw each one, and a `wait` or the end of a handler shows the latest state;
`macSetIcon` sets a file's Finder icon; and a few controls behave as in
OpenXTalk Lite's macOS release (radio buttons, scrollbars that hide when the
content fits, button labels 2 pixels higher). Where its two working copies
change the same engine file differently, the file holds both, in `OXT-TOM`
regions: macOS compiles the macOS lines, Windows and Linux the Windows
lines.

**Regular expressions** (`matchText`, `matchChunk`, `replaceText`)
always match case, whatever the `caseSensitive`, as in LiveCode and as the
dictionary says; `(?i)` at the start of the pattern ignores case. From
0.2.4-rc.4 to 0.2.4 they followed the `caseSensitive`, as OpenXTalk Lite's
shipped 1.15 engines do; that broke scripts written for LiveCode, whose
patterns stopped matching case while the `caseSensitive` was false (its
default), so it was reverted.

**HTML5 standalones.** The IDE makes standalones that run in a web
page (tick **Build for HTML5** in the standalone settings). Their
engine, the standalone engine built from this repository with a current
Emscripten into WebAssembly, is in every package, in
`Runtime/Emscripten/js`. Stacks run in the browser as on the desktop:
`wait`, the dialogs, windows with title bars, modal stacks, files,
URLs, the mouse, touch and
the touch screen's keyboard, drag and drop, sound, the player, the
browser widget, printing, snapshots of the screen, `encrypt`, revXML,
revZip, revDB with SQLite and revSpeech work, each in the browser's own
way. What a browser does not
let a page do (sockets other than WebSockets to `ws://` and `wss://`
addresses, other programs, other externals) fails as it does on a
desktop that cannot do it. The guide *Deploying Your
Application* says what works, and how to put a standalone on a web
site.

#### OXT-Beyond Server

The engine also comes as a server engine that runs xTalk scripts on a
web server, as LiveCode Server did: a page is a `.lc` file with xTalk
between `<?lc` and `?>`, which reads the request in `$_GET`, `$_POST`,
`$_FILES`, `$_COOKIE` and `$_SERVER`, answers with `put header`,
`put cookie` and `put`, shares code with `include` and `require`, and
keeps state with `start session` and `$_SESSION`. Every build has made
it (`server-community` in the binaries archives); from 0.2.7-rc.6.15
each release also has it as `OXT-Beyond-<version>-<platform>-server.zip`
for Windows x86-64, macOS (universal) and Linux x86-64 and arm64, in the
layout of LiveCode Community's server zips: the engine
`oxt-beyond-server` with `externals/` (revDB, revXML, revZip) and
`drivers/` (SQLite, MySQL, PostgreSQL, ODBC). The same engine is there
as `livecode-community-server` too, its name up to 0.2.9 and in
LiveCode Community's server zips, so that a web server set up for that
name runs it unchanged; a later release will leave the old name out,
and the release before it will say so. The zip's
`README.txt` ([`tools/oxt/server-readme.txt`](tools/oxt/server-readme.txt))
says how to set it up with Apache, IIS or nginx and what to change
before putting it on the internet. The Linux zips start on glibc 2.28
(the IDE needs 2.31), which is what most shared web hosts have; up to
the builds of 14 December 2026 they needed glibc 2.29. It is
experimental. Every build runs
each zip's engine as a CGI program, and on Linux through Apache, with
pages that use all of the above, revDB with SQLite, revXML and revZip
([`tools/ci/server_check.py`](tools/ci/server_check.py)). From
0.2.7-rc.6.15 a second `require` of the same file no longer crashes the
engine (LiveCode Community 9.6.3's server engine crashed there too).
From 0.2.8-dp.2.1 the session files and their index are private to the user
the engine runs as (on Linux and macOS), a session ID that names a file
outside the session folder is replaced by a new one, and two new
properties, off by default, give the session cookie the attributes
browsers now expect: `the sessionCookieSecure` (true or false) and
`the sessionCookieSameSite` (`lax`, `strict` or `none`). From 0.2.9
a request whose query string, form or cookie ends a value with a `%`
escape that is not one (such as `?a=ab%zzz`) no longer crashes the
engine when a page reads it; the value is decoded as it was before
(LiveCode Community 9.6.3's server engine crashed there too). A new
property, off by default, `the sessionStrictMode`, makes `start
session` refuse a session ID a browser made up: with it set to true,
an ID from the session cookie that names no session, or one that has
expired, is replaced by a new one, so nobody can hand a visitor an ID
they chose before the visitor logs in. A page that parses XML from
strangers can likewise set `revXMLSetMaxEntityAmplification` to a small
factor, such as 10, so that a document's entities cannot expand to more
than that many times its size; it is 1000 unless set, so that documents
0.2.4 read still parse, and a megabyte of XML can then still make a
gigabyte.

Changes made in this repository to build it: the `thirdparty` and `ide`
submodules are ordinary folders in the repository, the prebuilt
third-party libraries are built from source (CEF alone is not
compiled: the build repackages Spotify's binary distribution of it,
see [BUILDING.md](BUILDING.md)),
the build scripts and projects were moved to Visual Studio 2022 and its
compiler (v143), and GitHub Actions workflows build, package and test it
for Windows, macOS and Linux.

## Building from source

See [BUILDING.md](BUILDING.md). In short: install Visual Studio 2022 with
its C++ build tools, ATL and MFC, Python 3, Strawberry Perl, Git and
Cygwin, then

```bat
git clone --recurse-submodules https://github.com/SethMorrowSoftware/OpenXTalk-Beyond.git C:\src\OpenXTalk-Beyond
cd /d C:\src\OpenXTalk-Beyond
python config.py --platform win-x86_64
cd build-win-x86_64
cmd /c ..\make.cmd
```

and run `win-x86_64-bin\LiveCode-Community.exe` from the repository.
To make the installed layout, the zips and the installer, see
[Package](BUILDING.md#package) and [Installer](BUILDING.md#installer)
(they need Python 3 and Inno Setup 6).

Linux and macOS are built by their CI workflows: BUILDING.md describes
their steps in [Building on Linux](BUILDING.md#12-building-on-linux) and
[Building on macOS](BUILDING.md#13-building-on-macos), and how a
release is made from a tag in
[Making a release](BUILDING.md#10-making-a-release). The web engine of
HTML5 standalones is built on Linux, as
[Building the web engine](BUILDING.md#14-building-the-web-engine)
describes.

## Repository layout

| Path | What it is |
| --- | --- |
| `engine/` | The engine: IDE ("development"), standalone, server and installer engines. |
| `libfoundation/`, `libgraphics/`, `libscript/`, `libcore/`, `libbrowser/`, `libexternal*/` | Libraries the engine is built from. |
| `rev*/` | Externals: database access (`revdb`), XML, zip, speech, PDF printing, browser and others. |
| `toolchain/` | The xTalk Builder compiler (`lc-compile`) and runner (`lc-run`). |
| `extensions/` | Widgets and libraries written in xTalk Builder, and script libraries. |
| `ide/` | The IDE: OpenXTalk Lite 1.15's IDE, with its history from Terry Little's .91 onwards (see [HISTORY.md](HISTORY.md)), and OXT-Beyond's changes. `ide/Extensions/` holds the extensions the IDE ships but this repository does not build. |
| `ide-support/` | Nine IDE libraries kept in the engine repository (the standalone builders for the desktop, Android and HTML5, the Android and HTML5 deploy libraries, libURL and others); they are installed into `Toolset/libraries`. |
| `docs/` | Dictionary, guides and release note fragments from LiveCode Community; development notes in `docs/development/`. |
| `thirdparty/` | Third-party library sources, vendored from `livecode/livecode-thirdparty`. |
| `prebuilt/` | Scripts that build the prebuilt third-party libraries from source (`build-libraries-windows.ps1` on Windows, `build-libraries.sh` on Linux and macOS) and fetch them for the build, with their versions and checksums. CEF is not compiled: Windows and Linux x86-64 repackage Spotify's binary distribution of the version in `prebuilt/versions/cef*`, checked against the SHA-1s in `prebuilt/cef-sha1sums`; the `prebuilts-v1` release keeps only the Windows x86-64 archives that builds before 0.2.1-rc.3 downloaded, and nothing is downloaded from it now. |
| `config/`, `gyp/`, `config.py`, `make.cmd` | Build configuration: gyp generates the Visual Studio projects. |
| `tools/oxt/` | Python tools that map an installed OpenXTalk Lite folder to the repository and back (`layout.py`), stage OXT-Beyond's installed layout (`package.py`), fetch the external assets listed in `external-assets.json`, pin, fetch and build the xTalk Suite extensions listed in `xtalk-extensions.json` (`xtalk_extensions.py`), and write the text dictionary's entries (`text_dictionary.py`). See [tools/oxt/README.md](tools/oxt/README.md). |
| `Installer/oxt-beyond/` | The Inno Setup script of the installer, the scripts that make its images, and the icon's source art. |
| `tools/ci/` | PowerShell, Python and shell scripts used by CI to install components, build, generate the dictionary and the guides (`build_docs.sh`), check, package, smoke-test, compile-check the IDE, run the engine tests of `tests/` (and trace a Windows crash), build and test the installer, join and sign the macOS app, test the Linux package, and assemble a release and its notes. |
| `.github/workflows/` | The GitHub Actions workflows: `build-windows.yml`, `build-macos.yml` and `build-linux.yml` build, package and test each platform on every pull request into `main` and on `main` every night; `docs.yml`, which each of them calls, generates the dictionary and the guides, and `web.yml`, which each of them calls too, builds the web runtime; `release.yml` builds all three from a `v` tag and publishes the release; `tag-release.yml` tags `main` and starts it; `runtimes.yml` makes the standalone runtimes asset; `web-prerelease.yml` publishes main's Stack Player between releases for the community gallery; `media-check.yml` checks the browser and player in a published release. |
| `Installer/package.txt`, `builder/` | LiveCode's packaging manifest (the packager follows its rules for Windows, Linux and macOS) and LiveCode's build tools, whose docs builder makes the dictionary and the guides (its installer builder is not used). |
| `tests/`, `engine/exec-tests/` and others | Upstream test suites; CI runs those of `tests/`, and the legacy tests of `engine/exec-tests/` as the `exec` suite (see [Engine tests](BUILDING.md#engine-tests)). |

New to the engine's source? The [guide to the untangled engine](docs/development/engine-guide.md)
says how it is put together, where to look for what, and how to change a part of it.
What was done to make the engine easier to test and change is in the
[engine stabilization and modernization plan](docs/development/engine-modernization-plan.md).
Whoever goes on with that work begins with [the handoff page](docs/development/engine-handoff.md):
the goal, what is open and what comes next.

Working on a window of the IDE? [The color of the IDE](docs/development/ide-colors.md)
says how it gets its colors, so that it follows the one the user has chosen.

## Known limitations and plans

Known limitations, in rough order of importance:

1. Old third-party libraries: Skia in `thirdparty/`, which draws
   everything that the engine shows, is of 2017. (OpenSSL, curl,
   ICU, zlib, libpng, giflib, libjpeg and PCRE are current from
   0.2.1-rc.3 on, and cairo after 0.2.10,
   except in LiveCode 9.6.3's Android engines (item 2),
   which carry OpenSSL 1.1.1g and ICU 58.2; and from 0.2.8-dp.2 the
   browser is CEF 156, where it was CEF 74, from 2019.) Chromium's security fixes arrive every few
   weeks, and OXT-Beyond takes them only with a new CEF in a release
   (see [SECURITY.md](SECURITY.md)). Plan: update Skia too.
2. The builder's default Android standalone engines are OpenXTalk Lite
   1.15's (LiveCode Community 9.6.3 builds), not built from this
   repository; the Java layer beside them is built here from
   0.2.7-rc.6.18 on, and with it a package targets Android 16 (API 36),
   as Google Play asks of new apps and updates. OXT-Beyond's own Android
   engine is built here with a current NDK, and every package carries it
   from 0.2.7-rc.6.19 on. From 0.2.8-dp.1 a stack set up for Android for
   the first time is built with it; a stack set up before is built with
   9.6.3's until its **OXT-Beyond engine** box is ticked. The Android
   builder is tested automatically with each engine (packages built with
   a real Android SDK, checked, and run on Android 13 and 16 KB page
   emulators), and the xTalk Script tests run in an Android
   standalone with each. The Windows and Linux runtimes are built from
   this repository from 0.2.1-rc.3 on, and every package's tests build a
   standalone from each of them.
3. The Windows binaries are not code-signed, and the macOS app is signed
   ad hoc, not with an Apple Developer ID, and not notarized. Plan:
   Developer ID signing and notarization for macOS.
4. "OpenXTalk Lite" still appears inside binary stacks, and the build
   output files are named after LiveCode. Plan: change the binary stacks
   a few at a time with the stack patches of `tools/oxt/ide-stack-patches`
   (see [BUILDING.md](BUILDING.md#11-working-on-the-ide)), and rename the
   engine files.
5. The Windows build runs a few Unix scripts in Cygwin. (The engine moved
   to Visual Studio 2022's compiler, and gyp and `config.py` to Python 3,
   in December 2026.)
6. The mergExt externals are not included, except mergJSON, which is
   built from its source.
7. It has not been confirmed that OpenXTalk Lite's contributors offer their
   changes with LiveCode's permission to combine the code with ATL (see
   [LICENSE-EXCEPTION.md](LICENSE-EXCEPTION.md)). OpenSSL no longer needs
   that permission: from 0.2.1-rc.3 on, OXT-Beyond ships OpenSSL 3, under
   the Apache License 2.0, which the GPLv3 is compatible with.
8. Dictionary favourites and notes, custom script editor colours and
   recent-stack thumbnails are shared with OpenXTalk Lite (see
   [Where OXT-Beyond keeps your files](#where-oxt-beyond-keeps-your-files)).
   Plan: move them to OXT-Beyond's folders when the binary stacks are
   changed.
9. Dark mode follows the system on Windows and macOS. On Windows,
   check boxes, radio buttons, sliders, progress bars and field frames
   are still drawn in Windows' light style on a dark window. On Linux
   the engine and the IDE take the colours of the desktop's GTK theme,
   dark with a dark theme, but `the systemAppearance` stays "light", so
   on a dark theme a script that picks its colours by it, and the
   header bar, navigation bar, segmented control, switch button and
   tree view widgets, stay light, unless `the useDesktopAppearance` is
   true: it then follows GNOME's light or dark setting, or a GTK theme
   whose name says "dark". The IDE sets it from *Preferences >
   Appearance* ("Follow the desktop's light or dark setting"); a
   standalone sets it itself. Please report any window or control that
   cannot be read in either appearance.
10. The player depends on what the system can play. On Windows it opens
   a file with DirectShow, as it always has, and a file DirectShow cannot
   open, such as an MP4 (H.264 and AAC) without a third-party filter like
   LAV Filters, through Media Foundation, which is part of Windows (not
   of the N editions without the Media Feature Pack, nor of Windows
   Server without its Media Foundation feature). Such a movie cannot be
   mirrored (`mirrored`), and with a selection played (`playSelection`)
   it stops within a tenth of a second of its end. On Linux it runs mplayer, or GStreamer when mplayer is not installed
   (its plugins: `sudo apt install gstreamer1.0-plugins-good
   gstreamer1.0-libav gstreamer1.0-x` on Debian and Ubuntu); with
   neither no file plays. macOS
   plays both.
11. In an install for all users, Setup keeps the stacks and scripts in
   the program folder read-only for standard users. *Plugin Settings*
   changes to the plugins that come with OXT-Beyond, and the place of
   the Report Builder plugin's Report window, are then kept in the
   user's preferences instead of the plugins' own stacks (where those
   stacks can be saved, they are saved as before). Edits to the
   built-in image libraries still fail there: install for the current
   user only, or use the portable zip, if you need them. Plan: keep
   that state in the user's own folders too.
12. HTML5 standalones are tested automatically in Chromium, Firefox and
   WebKit (Safari's engine), on phones that Chromium and WebKit
   emulate, and, for full screen, in Safari on Apple's iPad simulator,
   but not on a real phone or tablet (the touch screen's keyboard is
   checked with a stand-in for a phone's). A finger dragged across the
   stack, a file dropped from outside the page and printing to paper
   are checked in Chromium only.
   Two things differ between browsers. In Safari, a page of the stack's
   own site that a browser widget shows gets its `liveCode` object only
   once it has loaded, so a script that runs while the page loads cannot
   call the stack's handlers yet. And text that a keyboard sends as an
   input method's composition, as the tests' stand-in for a touch
   screen's keyboard does in Firefox, reaches the field with no
   `keyDown` messages.

Done since 0.0.1: the extensions of the xTalk Suite are built in, taken
from their repositories (a member's own, or the suite's) at pinned
commits (see
[xTalk Suite extensions](#xtalk-suite-extensions) and
[BUILDING.md](BUILDING.md#xtalk-suite-extensions)). Their limitations:
the native libraries are the members' prebuilt binaries, which
OXT-Beyond checks but does not build; and the standalone builder does
not add the script libraries by itself.

Issues and pull requests for any of these are welcome.

## Getting help and reporting problems

- **Bugs and feature requests:**
  [GitHub issues](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/issues).
  There are forms for bugs, build problems and feature requests.
- **Security problems:** report them privately, as described in
  [SECURITY.md](SECURITY.md).
- **Questions and discussion about xTalk and OpenXTalk in general:** the
  [OpenXTalk forums](https://openxtalk.org/forum/), where each release
  of OXT-Beyond has its own thread.
- **Learning:** the xTalk Academy, the how-to lessons and the examples
  in Home, the
  [Dictionary online](https://sethmorrowsoftware.github.io/OpenXTalk-Beyond/dictionary/),
  and [SUPPORT.md](SUPPORT.md), which says where to take which
  question.

Please report problems with OXT-Beyond here, not to OpenXTalk Lite's
contributors or LiveCode Ltd.

## Contributing

Contributions are welcome. There is no contributor licence agreement;
contributions are accepted under the same licence as the project. See
[CONTRIBUTING.md](CONTRIBUTING.md), and please follow the
[Code of Conduct](CODE_OF_CONDUCT.md) in the project's spaces.

## Credits

- **Terry Little** (TerryL) started OpenXTalk Lite in September 2023:
  the debranding of LiveCode Community 9.6.3, the App Browser, Quick
  Dictionary and Report Builder plugins, the User Guide and Data Grid
  Guide PDFs, lessons, examples and demo stacks, and IDE changes up to
  1.15.
- **OpenXTalk Lite** 0.91 to 1.15: most of the IDE changes, the
  packaged releases for macOS, Linux and Windows, and the 9.7.1-OXT
  engine work this repository is built on (for Windows: dark mode,
  `_internal respring`, the colourisation speed-ups, OneCore voices,
  Windows 11 detection and the SQLite update; for macOS: AppKit dark
  mode, `macSetIcon`, faster window updates and the arm64 work). The
  OXT-Beyond icon up to 0.2.1-rc.6 was adapted from its icon, and a few
  engine fixes come from the OpenXTalk Lite 7 source. The source files
  and [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) name the authors.
- **Paul McClernan** (OpenXTalkPaul) started OpenXTalk DPE, the "DON'T
  PANIC! Edition", in September 2021, a week after LiveCode Community
  ended: the free continuation of Community 9.6.3 that kept the project
  going for the two years before OpenXTalk Lite
  ([HISTORY.md](HISTORY.md#livecode-community-and-openxtalk)). He also
  contributed `.oxtstack` support, the dark-mode hook, the alignment
  guides integration, the macOS Native Tools library, the Extension
  Manager this repository takes from DPE, and lessons.
- Other people credited in OpenXTalk Lite's history and code: Richmond
  (richmond62), Axwald (Message Watcher, App Browser fixes), Neville,
  overclockedmind, micmac, mwieder, MaxV (whose MaxDictionary is the
  basis of Quick Dictionary) and the FerrusLogic team (DevGuides).
- **HyperXTalk** ([emily-elizabeth/HyperXTalk](https://github.com/emily-elizabeth/HyperXTalk)),
  Emily-Elizabeth Howard's GPL-3.0 fork of the same LiveCode Community
  code, with docmeth02, Mark Wieder, Brian Milby, Paul McClernan, BerndN,
  Stam Kapetanakis and other contributors. Code taken from HyperXTalk
  names the HyperXTalk commit and its author in the commit message.
- **The people who report, test and suggest on the OpenXTalk forums.**
  Each fix their report led to names them in [CHANGELOG.md](CHANGELOG.md)
  and in its commit. Among them: bwmilby (Brian Milby),
  OpenXTalkPaul, richmond62, Skids, LittleNemo, TerryL, stam66,
  mwieder (Mark Wieder), micmac, PaoloM and Emily-Elizabeth Howard.
- **SethMorrowSoftware** maintains OXT-Beyond.
- **LiveCode Ltd and the LiveCode Community contributors** wrote LiveCode
  Community, on which all of this is based
  ([livecode/livecode](https://github.com/livecode/livecode),
  [livecode/livecode-ide](https://github.com/livecode/livecode-ide),
  [livecode/livecode-thirdparty](https://github.com/livecode/livecode-thirdparty)).
- **The OpenXTalk community** at [openxtalk.org](https://www.openxtalk.org)
  keeps xTalk development going. OpenXTalk Lite's downloads and release
  notes are in its
  [downloads post](https://openxtalk.org/forum/viewtopic.php?t=590).
- The authors of the third-party libraries listed in
  [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).

## Licence

OXT-Beyond is free software, licensed under the GNU General Public
License version 3 ([LICENSE](LICENSE)). The LiveCode Community code it
is based on also carries LiveCode Ltd's additional permission to combine
it with OpenSSL and Microsoft ATL, and contributions made under
[CONTRIBUTING.md](CONTRIBUTING.md) are offered with the same
permission. Whether the engine and IDE changes of OpenXTalk Lite's
contributors carry that permission has not been
confirmed yet; see [LICENSE-EXCEPTION.md](LICENSE-EXCEPTION.md).

The OXT-Beyond contributors' own work also carries one additional term
under section 7(b) of the GPLv3: whoever passes it on keeps its
attribution notices, and keeps the credit to OXT-Beyond and its
contributors, with the link to this repository, in the About window or
whatever shows the program's legal notices. It covers only their own
work, not LiveCode Ltd's, OpenXTalk Lite's or anyone else's code, and
asks nothing of apps made with OXT-Beyond. See
[ADDITIONAL-TERMS.md](ADDITIONAL-TERMS.md).

Some parts have their own terms. In particular, the OXT Lite
functions plugin (`community.openxtalk.plugin.oxtlite`) carries a
condition that it must not be used in any LiveCode product or in a fork
bearing the LiveCode product name. Third-party components keep their
own licences. See [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).

The LiveCode Community engine, libraries and IDE are, unless otherwise
noted, Copyright © 2003-2019 LiveCode Ltd. Later changes are copyright
their authors.

## Trademarks

LiveCode is a trademark of LiveCode Ltd. This project is not affiliated
with, sponsored by or endorsed by LiveCode Ltd. The LiveCode name still
appears in some file names and parts of the programs only because they
have not been renamed yet.
