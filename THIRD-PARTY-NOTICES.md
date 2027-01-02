# Third-party notices

OXT-Beyond is licensed under the GNU General Public License, version 3
([LICENSE](LICENSE)); [LICENSE-EXCEPTION.md](LICENSE-EXCEPTION.md)
describes an additional permission and which parts it covers. The
OXT-Beyond packages (on Windows the installer, the portable zip and the
binaries zip; on macOS the disk image, the app zip and the binaries
tar.xz; on Linux the program tar.xz and the binaries tar.xz) also
contain software and content written by other people under other terms.
This file lists them, with their licence and where the licence text can
be found. The texts themselves travel with every download, in
[`ide/Open Source Licenses.txt`](ide/Open%20Source%20Licenses.txt) (see
[The IDE's own notice file](#the-ides-own-notice-file)).

It covers the Windows x86-64 packages, the macOS universal packages
(what differs from Windows is in [The macOS app](#the-macos-app)), the
Linux x86-64 package (see [The Linux x86-64 package](#the-linux-x86-64-package)
for what differs there) and this repository. Versions are
the ones this repository builds or ships today. Paths in the text are
relative to the repository root; "where it ends up" gives the path in
the installed program folder. Links point to the upstream licence text
for the matching version where the text is not in this repository.

This list was put together by reading the build files, the file headers
and the contents of the prebuilt archives and of OpenXTalk Lite 1.15. It
may be incomplete. If you spot something missing or wrong, please open
an issue.

Contents:

- [Prebuilt libraries](#prebuilt-libraries)
- [Libraries built from `thirdparty/`](#libraries-built-from-thirdparty)
- [Third-party code inside LiveCode's own sources](#third-party-code-inside-livecodes-own-sources)
- [The IDE](#the-ide)
- [mergJSON](#mergjson)
- [xTalk Suite extensions](#xtalk-suite-extensions)
- [Standalone runtimes for other platforms](#standalone-runtimes-for-other-platforms)
- [The web runtime](#the-web-runtime)
- [The macOS app](#the-macos-app)
- [The Linux x86-64 package](#the-linux-x86-64-package)
- [Files OpenXTalk Lite shipped that OXT-Beyond does not](#files-openxtalk-lite-shipped-that-oxt-beyond-does-not)
- [The installer](#the-installer)
- [Microsoft components](#microsoft-components)
- [GENTLE](#gentle)
- [Build-time tools (not shipped)](#build-time-tools-not-shipped)
- [Still to review](#still-to-review)

## Prebuilt libraries

OpenSSL, curl and ICU are built from their source releases (the
versions in `prebuilt/versions/`) for every platform, by the CI
workflows (`prebuilt/build-libraries-windows.ps1` on Windows,
`prebuilt/build-libraries.sh` on Linux and macOS). CEF is not
compiled: the Windows (x86-64 and x86) and Linux x86-64 workflows
repackage Spotify's CEF binary distributions
(`cef-builds.spotifycdn.com`), checked against the SHA-1 that Spotify
publishes for each file (pinned in `prebuilt/cef-sha1sums`). Until
0.2.1-rc.2, Windows used LiveCode Ltd's archive of CEF 74.1.19 (64-bit
only), mirrored in the
[`prebuilts-v1` release](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/releases/tag/prebuilts-v1);
the packages had CEF 74 until 0.2.8-dp.2 brought CEF 156.
All their licence texts are in the IDE's notice file
(see [The IDE's own notice file](#the-ides-own-notice-file)), which the
packages install.

| Component | Version | Where it ends up | Licence | Licence text |
| --- | --- | --- | --- | --- |
| Chromium Embedded Framework (CEF) | 156.0.26+g8ea0c73 | `Externals/CEF/libcef.dll` and resources; used by the browser widget and revBrowser | BSD 3-clause | [`thirdparty/libcef/LICENSE.txt`](thirdparty/libcef/LICENSE.txt), also in `ide/Open Source Licenses.txt`; [upstream](https://github.com/chromiumembedded/cef/blob/master/LICENSE.txt) |
| Chromium (inside CEF, including V8 and `chrome_elf.dll`) | 156.0.8078.88 | `Externals/CEF/` (`libcef.dll`, `*.pak`, `icudtl.dat`, `v8_context_snapshot.bin`) | BSD 3-clause for Chromium's own code; Chromium includes many other components under their own licences (see `third_party/` in the Chromium source for that version), FFmpeg under the GNU LGPL 2.1 among them | in `ide/Open Source Licenses.txt`; the other components' notices are inside `resources.pak`, and a browser widget shows them at `chrome://credits`; [Chromium LICENSE](https://github.com/chromium/chromium/blob/156.0.8078.88/LICENSE) |
| ANGLE | as built into Chromium 156 | inside `Externals/CEF/libcef.dll` | BSD 3-clause | in `ide/Open Source Licenses.txt`; [upstream](https://github.com/google/angle/blob/main/LICENSE) |
| SwiftShader | as bundled with Chromium 156 | `Externals/CEF/vk_swiftshader.dll`, `vk_swiftshader_icd.json` | Apache License 2.0 | in `ide/Open Source Licenses.txt`; [upstream](https://github.com/google/swiftshader/blob/master/LICENSE.txt) |
| Vulkan loader | as bundled with Chromium 156 | `Externals/CEF/vulkan-1.dll` | Apache License 2.0 | in `ide/Open Source Licenses.txt`; [upstream](https://github.com/KhronosGroup/Vulkan-Loader/blob/main/LICENSE.txt) |
| DirectX Shader Compiler (`dxcompiler.dll`) | as shipped in the CEF binary distribution | `Externals/CEF/` (64-bit Windows; CEF's 32-bit distribution has none, so `Runtime/Windows/x86-32` has none) | University of Illinois/NCSA Open Source License | in `ide/Open Source Licenses.txt`; [upstream](https://github.com/microsoft/DirectXShaderCompiler/blob/main/LICENSE.TXT) |
| OpenSSL | 3.5.9 | statically linked into `revsecurity` (which the engines and database drivers use for SSL and encryption), into the server engine and into the web engine (without the parts that it does not use: `prebuilt/scripts/build-openssl.sh`) | Apache License 2.0 | in [`ide/Open Source Licenses.txt`](ide/Open%20Source%20Licenses.txt); [upstream](https://github.com/openssl/openssl/blob/openssl-3.5.9/LICENSE.txt) |
| libcurl | 8.22.0 (headers in `thirdparty/libcurl/include`) | statically linked into the server engine on Windows and Linux (`server-community`, in the binaries archives, and `oxt-beyond-server` and `livecode-community-server`, the same file, in the server zips) | curl licence (MIT/X style) | [`thirdparty/libcurl/COPYING`](thirdparty/libcurl/COPYING), also in `ide/Open Source Licenses.txt` |
| ICU | 78.3 | statically linked into the engines and tools (through libfoundation), with a cut-down copy of its data | Unicode License V3, plus the older ICU licence and the third-party notices of its data (among them the word-break dictionaries the engines include) in the same file | in `ide/Open Source Licenses.txt`; [upstream](https://github.com/unicode-org/icu/blob/release-78.3/LICENSE) |

Chromium's security fixes arrive every few weeks, and OXT-Beyond takes
them only with a new CEF in a release. See [SECURITY.md](SECURITY.md).

## Libraries built from `thirdparty/`

The "Thirdparty" prebuilt archive holds static libraries that every
platform's build compiles from the `thirdparty/` tree (upstream
`livecode-thirdparty` at commit
`e5e050573c226f60acfbb9107c2b4aea853b0cbe`, now vendored in this
repository; on Windows from 0.2.1-rc.3 on, before which it was LiveCode
Ltd's archive of the same sources). A few pieces, such as the CEF C++
wrapper, are compiled from `thirdparty/` during the normal build
instead. Either way the source and, where upstream provided it, the
licence text are in `thirdparty/`, and `ide/Open Source Licenses.txt` has
the text of every one that asks for it.

| Component | Version | Used by | Licence | Licence text |
| --- | --- | --- | --- | --- |
| cairo (including pixman) | 1.18.6, and pixman 0.46.4, with OXT-Beyond's changes (see [`thirdparty/libcairo/ORIGIN`](thirdparty/libcairo/ORIGIN)) | revPDFPrinter (on Windows the server engine does not link it) | LGPL 2.1 or MPL 1.1, at your choice (pixman: MIT) | [`thirdparty/libcairo/docs/`](thirdparty/libcairo/docs/) (`COPYING`, `COPYING-LGPL-2.1`, `COPYING-MPL-1.1`; pixman's is `COPYING-pixman`, also in `ide/Open Source Licenses.txt`) |
| CEF C++ wrapper and headers | 156.0.26 (`thirdparty/libcef/include/cef_version.h`) | browser widget, revBrowser | BSD 3-clause | [`thirdparty/libcef/LICENSE.txt`](thirdparty/libcef/LICENSE.txt) |
| libffi | 3.8.3, with its headers written for all platforms (see [`thirdparty/libffi/ORIGIN`](thirdparty/libffi/ORIGIN)) | LiveCode Builder runtime, `lc-compile`, `lc-run` | MIT | [`thirdparty/libffi/docs/LICENSE`](thirdparty/libffi/docs/LICENSE), also in `ide/Open Source Licenses.txt` |
| giflib | 6.1.3 | engines, libgraphics | MIT | [`thirdparty/libgif/docs/COPYING`](thirdparty/libgif/docs/COPYING) |
| libjpeg (IJG) | 9f | engines, libgraphics | IJG licence | "LEGAL ISSUES" in [`thirdparty/libjpeg/docs/README`](thirdparty/libjpeg/docs/README) |
| libpng | 1.6.59 | engines, libgraphics | libpng licence | [`thirdparty/libpng/docs/LICENSE`](thirdparty/libpng/docs/LICENSE) |
| zlib | 1.3.2 | engines, revZip, revXML | zlib licence | "Copyright notice" in [`thirdparty/libz/docs/README`](thirdparty/libz/docs/README) |
| libzip | 1.12.1, with two changes (see [`thirdparty/libzip/ORIGIN`](thirdparty/libzip/ORIGIN)) | revZip, web engine | BSD 3-clause | [`thirdparty/libzip/docs/LICENSE`](thirdparty/libzip/docs/LICENSE) |
| PCRE2 | 10.49, with local changes (see [`thirdparty/libpcre2/ORIGIN`](thirdparty/libpcre2/ORIGIN)) | engines | BSD 3-clause, with an exemption for binary packages | [`thirdparty/libpcre2/docs/LICENCE.md`](thirdparty/libpcre2/docs/LICENCE.md) |
| Skia | revision `20471894`, with three changes (see [`thirdparty/libskia/ORIGIN`](thirdparty/libskia/ORIGIN)) | engine, libgraphics | BSD 3-clause | [upstream](https://github.com/google/skia/blob/main/LICENSE); file headers in `thirdparty/libskia/` |
| libxml2 | 2.15.4, with local changes and the HTTP and FTP clients of 2.14.6 and 2.13.9 (see [`thirdparty/libxml/ORIGIN`](thirdparty/libxml/ORIGIN)) | revXML, web engine | MIT | [`thirdparty/libxml/docs/COPYING`](thirdparty/libxml/docs/COPYING) |
| libxslt | 1.1.45, with local changes (see [`thirdparty/libxslt/ORIGIN`](thirdparty/libxslt/ORIGIN)) | revXML, web engine | MIT-style | [`thirdparty/libxslt/docs/COPYING`](thirdparty/libxslt/docs/COPYING) |
| SQLite | 3.54.1 (with the change described in `thirdparty/libsqlite/ORIGIN`), and its regexp extension (`ext/misc/regexp.c`) | `dbsqlite.dll`, web engine | Public domain | header of `thirdparty/libsqlite/include/sqlite3.h`, [sqlite.org/copyright.html](https://www.sqlite.org/copyright.html) |
| sqlitedataset | 0.1.0 | `dbsqlite.dll`, web engine | MIT | [`thirdparty/libsqlite/docs/LICENSE`](thirdparty/libsqlite/docs/LICENSE) |
| MariaDB Connector/C | 3.4.11, with local changes (see [`thirdparty/libmysql/ORIGIN`](thirdparty/libmysql/ORIGIN)) | `dbmysql.dll` | GNU Library General Public License version 2 or later (its `COPYING.LIB` is the GNU LGPL 2.1, under which OXT-Beyond uses it), but for `ma_dtoa.c`, which came under version 2 alone and is used under the GPLv3, as section 3 of that licence allows; a few of its files have permissive notices of their own (David M. Gay's `dtoa`, the dynamic columns, code from PHP) | [`thirdparty/libmysql/COPYING.LIB`](thirdparty/libmysql/COPYING.LIB); the notices are in `ide/Open Source Licenses.txt` |
| libpq (from PostgreSQL) | 17.12, with local changes (see [`thirdparty/libpq/ORIGIN`](thirdparty/libpq/ORIGIN)) | `dbpostgresql.dll` | PostgreSQL licence | [`thirdparty/libpq/COPYRIGHT`](thirdparty/libpq/COPYRIGHT) |

Not used by the Windows build, although present in `thirdparty/`:
FreeType 2.14.3 (with two later security fixes and two changes, see
[`thirdparty/libfreetype/ORIGIN`](thirdparty/libfreetype/ORIGIN)) and
HarfBuzz 15.2.0 (Android and HTML5 builds only, with local changes; see
[`thirdparty/libharfbuzz/ORIGIN`](thirdparty/libharfbuzz/ORIGIN), and
[The web runtime](#the-web-runtime) for the web engine's), expat 2.10.0
(Android only; see [`thirdparty/libexpat/ORIGIN`](thirdparty/libexpat/ORIGIN)), and
iODBC 3.52.16 (with local changes, see
[`thirdparty/libiodbc/ORIGIN`](thirdparty/libiodbc/ORIGIN); the Windows
ODBC driver uses the system `odbc32.dll`). Their
licences are in `thirdparty/libfreetype/docs/`,
`thirdparty/libharfbuzz/COPYING`, `thirdparty/libexpat/NOTICE` and
`thirdparty/libiodbc/docs/`, and in `ide/Open Source Licenses.txt`.

## Third-party code inside LiveCode's own sources

| Component | Where | Licence |
| --- | --- | --- |
| bsdiff (Colin Percival) | `engine/src/bsdiff_build.cpp`, `bsdiff_apply.cpp` | BSD 2-clause, in the file |
| SHA-2 and SHA-3 code from RHash (Aleksey Kravchenko) | `engine/src/sha256.cpp`, `sha512.cpp`, `sha3.cpp` (compiled into the engines) | Permissive (MIT-style) licence, in the file headers |
| GENTLE 97 runtime and parser code generated by GENTLE | compiled into `lc-compile` and `lc-compile-ffi-java` (`lc-compile.exe` and `lc-compile-ffi-java.exe` on Windows; installed in `Toolchain/`, in the app under `Contents/Tools/Toolchain/`) | GENTLE's licence for generated software; see [below](#gentle) |
| IANA time zone code and data | `extensions/libraries/timezone/tz/` (timezone library) | Public domain; some files BSD 3-clause; see [`tz/LICENSE`](extensions/libraries/timezone/tz/LICENSE) |
| The drawing of controls as the GTK theme does (Mozilla, Brian Ryner) | `engine/src/lnxgtkthemedrawing.cpp` and `.h` (the Linux engines) | MPL 1.1, GPL 2 or later, or LGPL 2.1 or later, at your choice, in the file headers |
| Google Play billing and the video view (Google, the Android Open Source Project) | `engine/src/java/com/runrev/android/billing/google/` and `engine/src/java/com/android/vending/billing/`, and `nativecontrol/ExtVideoView.java` (the Android runtime's Java classes) | Apache License 2.0, in the file headers |
| inih (Ben Hoyt) | `extensions/libraries/ini/inih/` (INI library) | BSD 3-clause, [`inih/LICENSE.txt`](extensions/libraries/ini/inih/LICENSE.txt) |
| QR code generator (John Craig) | `extensions/script-libraries/qr/` | Public domain, stated in the file |
| HyperCardPreview (Pierre Lorenzi) | its HyperCard test stacks, in `tests/lcs-input-files/hypercard/` (engine tests only; not installed); the HyperCard importer's bitmap decoding in `engine/src/hc.cpp` follows its `BitmapLoading.swift` | MIT, [`hypercard/LICENSE.txt`](tests/lcs-input-files/hypercard/LICENSE.txt) |
| Surf, a HyperCard game from [damianuhx/hypercard-games](https://github.com/damianuhx/hypercard-games) | `tests/lcs-input-files/hypercard/games/` (engine tests only; not installed) | Public domain (Unlicense), [`games/UNLICENSE.txt`](tests/lcs-input-files/hypercard/games/UNLICENSE.txt) |

## The IDE

The IDE in `ide/` (installed as `Toolset/`, `Plugins/`, `Resources/`,
`Documentation/` and `Extensions/`) is the OpenXTalk Lite 1.15 IDE with
OXT-Beyond's changes; [HISTORY.md](HISTORY.md) describes where it came
from.

### OpenXTalk Lite's changes to the LiveCode IDE

The LiveCode Community IDE is Copyright © LiveCode Ltd and licensed
under the GPLv3. OpenXTalk Lite changed and extended it: Terry Little
(from September 2023), Tom Perry (from September 2023 to 1.15), Paul
McClernan and other OpenXTalk forum members (see the
[README credits](README.md#credits)). These changes came to this
repository as installed files, without a separate licence statement.
Tom Perry has said on the OpenXTalk forums that OpenXTalk Lite remains
under LiveCode Community's licence, the GPLv3, and OXT-Beyond
distributes the IDE on that basis. Whether their changes also carry
LiveCode Ltd's permission to combine the code with OpenSSL and ATL has
not been confirmed; see [LICENSE-EXCEPTION.md](LICENSE-EXCEPTION.md).

### Code adapted from HyperXTalk

[HyperXTalk](https://github.com/emily-elizabeth/HyperXTalk), by
Emily-Elizabeth Howard and contributors (docmeth02, Mark Wieder, Brian
Milby, Paul McClernan, BerndN, Stam Kapetanakis and others), is another
fork of LiveCode Community, licensed under the GPLv3 (without LiveCode Ltd's ATL/OpenSSL
permission; see [LICENSE-EXCEPTION.md](LICENSE-EXCEPTION.md)). Code
adapted from it keeps its authors: each OXT-Beyond commit that takes code
from HyperXTalk names the HyperXTalk commit and carries a
`Co-authored-by` line for its author. Some HyperXTalk commits were written
with an AI assistant; they say so in their own messages.

| In OXT-Beyond | From HyperXTalk |
|---|---|
| `MCCard::createimage` and `MCStack::setcard` (`engine/src/card.cpp`, `engine/src/stack3.cpp`): painted images are kept when the card changes | Emily-Elizabeth Howard, commit 677331fd0 ("Fix painted images disappearing when navigating away from card (#427)") |
| `MCWidget::GetState` (`engine/src/widget.cpp`): exporting a widget that has no OnSave handler | Brian Milby, commit 91e8f81fe ("Fix widget export crash (#433)") |
| `MCMacPlatformSyncMouseAfterModal` and the mouse resync after native dialogs (`engine/src/mac-core.mm`, `mac-dialog.mm`, `mac-printer.mm`, `mac-internal.h`) | Emily-Elizabeth Howard, commit 081dd632e ("Resync mouse window after native modal panels close (#525)") |
| `MCMacPlatformHandleMouseCursorChange` (`engine/src/mac-core.mm`): custom cursors on resizable stacks | Emily-Elizabeth Howard, commit 468ab56c4 ("mac: fix custom cursor ignored on resizable stacks") |
| `send_startup_message` (`engine/src/dispatch.cpp`): quitting after a startup script error in -ui mode | docmeth02, commit 9ab07dd57 ("engine: exit cleanly after startup script errors in -ui mode") |
| `autoCompleteInSlashCommentOrOutOfHandler` in the Script Editor's `revsecommoneditorbehavior.livecodescript` | BerndN, commit 217d4cd50 ("Prevent hang on "/\*" in if-then structs (#476)") |
| `scriptCompile` in the Script Editor's `revseeditorbehavior.livecodescript`: compilation errors stay flagged with Live Errors off | BerndN, commit d05c45457 ("Fix vanishing compilation errors (#479)") |
| `displayWidth` in `extensions/widgets/treeview/treeview.lcb`: no hang on binary data | BerndN, commit f6892a61b ("Stop Hang with binary Data treeview.lcb") |
| `IntegerToString` in `extensions/widgets/treeview/treeview.lcb`: whole numbers without scientific notation | Emily-Elizabeth Howard, commit 75c99baf7 ("397 the ide displays large numbers in an array using scientific notation (#432)") |
| Removing the GTK dialogs' redraw timer and freeing the multiple-selection file names (`engine/src/lnxans.cpp`) | docmeth02, commit 1feacd6a9 ("Fix GLib 2.88 compat and bugs found in code review") |
| `MCScreenDC::processdesktopchanged` (`engine/src/w32dcs.cpp`): the backdrop sized in screen pixels | Emily-Elizabeth Howard, commit 4234ad57f ("Fix win backdrop on external monitor (#419)") |
| `MCMacPlatformSyncBackdrop` (`engine/src/mac-core.mm`): other applications' windows are left alone | Emily-Elizabeth Howard, commit d58a3b980 ("fix(mac): prevent backdrop sync from activating foreign app windows") |
| `MCMacPlatformSyncBackdrop`: reordering in a `CATransaction` without ordering the backdrop out | Emily-Elizabeth Howard, commit d0fed9bd9 ("fix(mac): eliminate backdrop flicker when switching modes or windows") |
| `MCMacPlatformWindow::DoShow` (`engine/src/mac-window.mm`): new windows above the backdrop | Emily-Elizabeth Howard, commit f02730974 ("fix(mac): ensure new windows appear above the backdrop") |
| `MCPlatformConfigureBackdrop` (`engine/src/mac-core.mm`): the backdrop cannot become the key window | Emily-Elizabeth Howard, commit 9c1a49fa2 ("fix(mac): prevent backdrop window from stealing key focus") |
| `enablebackdrop` and `enactraisewindows` (`engine/src/desktop-dc.cpp`): the backdrop is configured before it is shown | Emily-Elizabeth Howard, commit 10def9b65 ("fix(mac): prevent backdrop from stealing key window focus") |
| `MCA_do_file_dialog` (`engine/src/w32ans.cpp`): the dialog opens when its initial folder is gone | Emily-Elizabeth Howard, commit ffcc29a5e ("fix(win): File > Open no longer blocks when saved folder path is gone") |
| The sample stacks of script-library extensions in `__revIDELCSExtensionLoad` (`ide/Toolset/libraries/revideextensionlibrary.livecodescript`) | Paul McClernan, commit b3c915681 ("Update revideextensionlibrary.livecodescript") |
| The wholeMatches, expansion levels, `allParentsExpanded` and sort-type fixes in the Project Browser's `revprojectbrowserbehavior.livecodescript` | BerndN, commit 34d707279 ("Update revprojectbrowserbehavior.livecodescript") |
| `MCButton::docascade` and `MCButton::mup` (`engine/src/button.cpp`, `button.h`): menuPick's previous selection | Mark Wieder, commit 28f9576b8 ("Allow combo and option menus to report the previous selection") |
| `specialFolderPath("documents")` on Linux (`engine/src/dsklnx.cpp`) | Mark Wieder, commit 3affbfed8 ("allow specialfolder(documents) on linux") |
| The localized desktop and documents folders on Linux (`engine/src/dsklnx.cpp`), re-implemented | Mark Wieder, commit d89d30993 ("Localized specialFolderPath for desktop and documents (#403)") |
| `MCScreenDC::snapshot` (`engine/src/lnxdcs.cpp`): rubber-band snapshots without a server grab | Mark Wieder, commit 1212ec400 ("import snapshot doesn't hang linux") |
| `GetTemporaryFileName` with `mkstemp` (`engine/src/dsklnx.cpp`) and deleting the probe's temporary file in `extensionLCCompileVersion` (`extension-utils.livecodescript`) | Mark Wieder, commit aa0c8cbfe ("//tmp//prefXXXXXX was getting crowded") |
| The shorter wait for the owner of the PRIMARY selection (`WaitForSelectionNotify` in `engine/src/lnx-clipboard.cpp`) | Emily-Elizabeth Howard, commit 6bf54896d ("503 lin script editormessage box slow typing (#515)") |
| Locking the Message Box fields over the divider (`revmessageboxmultiplelinescardbehavior.livecodescript`) | BerndN, commit 74b089829 ("Make dragging vertical divider more responsive (#505)") |
| The widget properties table (`engine/src/exec-interface-object.cpp`) and `MCWidget::getpropertytable` (`engine/src/widget.h`) | Brian Milby, commit 525216689 ("Add `the properties` support for widgets (#349)") |
| `backspaceKey` in the Script Editor's `revsecommoneditorbehavior.livecodescript` | BerndN, commit 4def940a1 ("Fixes to backspace key") |
| `actionSelectAll` in the Script Editor's `revsecommoneditorbehavior.livecodescript`: the line numbers follow Select All | BerndN, commit 680bdfc03 ("SyncNumberOnSelectAll_ScriptEditor") |
| `getCaretToken` in the Script Editor's `revsecommoneditorbehavior.livecodescript`: Go To Definition ignores comments | Emily-Elizabeth Howard, commit a7abeb122 ("fix(ide): improve Go To Definition token detection in script editor") |
| The token delimiter expression in `getCaretToken` | Emily-Elizabeth Howard, commit 2c7c9b655 ("Update revsecommoneditorbehavior.livecodescript") |
| The drop target check in the Tools palette's `mouseDown` (`revtools.livecodescript`) | BerndN, commit d596bb2f0 ("Hilite stacks at mouseLoc when dragging controls") |
| The popup editor clean-up and selection restore in the Inspector's `revinspectoreditorbehavior.livecodescript` | Emily-Elizabeth Howard, commit 0c17d5c08 ("Update revinspectoreditorbehavior.livecodescript") |
| Hiding the bitmap icons beside an SVG icon in the Extension Builder's `revextensionbuilderbehavior.livecodescript` | Paul McClernan, commit 99babb63f ("Refactor extension builder behavior script") |
| `commandKeyDown` (Ctrl/Cmd-W) in `ide/Toolset/palettes/reverrordisplay.livecodescript` | Emily-Elizabeth Howard, commit 84025274f ("handle key command to close window") |
| 64-bit times in `MCSystemFolderEntry` (`engine/src/system.h`) and the platforms' folder listings | Emily-Elizabeth Howard, commit 2aa83ba07 ("fix for Year 2038 problem") |
| The null card checks in `MCInterfaceExecPop` and `MCInterfaceExecPopToLast` (`engine/src/exec-interface.cpp`) and the pop error in slot 396 | Emily-Elizabeth Howard, commit eb5fe5e2f ("Fix pop without push causing silent SIGSEGV crash (#425)") |
| *View > Show IDE Stacks In Lists* | Emily-Elizabeth Howard, commits e02b2627d and 084195cbe |
| `the microseconds` and its other names (`MCMicrosecs` in `engine/src/funcs.h`; `MCS_microseconds` in `engine/src/sysunxdate.cpp`, `syscfdate.cpp` and `w32date.cpp`), with names that are no keywords, and `microseconds()` in the HyperXTalk Compatibility library (`extensions/libraries/hxtcompat`) | Mark Wieder, commit 57cfd10c0 ("It's the twenty-first century and millisecond timing is no longer good enough") |
| The `matches wildcard` and `matches regex` operator (`MCMatches` in `engine/src/operator.cpp` and `operator.h`), with `matches` no keyword | Mark Wieder, commit 5e069cb7e ("Add a matches operator"); its two error codes, Emily-Elizabeth Howard, commit 2c3ac0e00 ("fix: add EE_MATCHES_BADLEFT/BADRIGHT error codes to executionerrors.h") |
| `MCFiltersQuotedPrintableEncode` and `MCFiltersQuotedPrintableDecode` (`libfoundation/src/foundation-filters.cpp`), with lines of at most 76 characters, for `quotedPrintableEncode` and `quotedPrintableDecode` in the HyperXTalk Compatibility library | Emily-Elizabeth Howard, commit ab8f00ed5 ("Add quotedPrintableEncode and quotedPrintableDecode functions (#484)") |
| `iff` in the HyperXTalk Compatibility library, as a handler of the library | Emily-Elizabeth Howard, commit 8a594ecbd ("Add iff() ternary function for inline conditional expressions") |
| Comment and Uncomment in the Script Editor's context menu (`prepareContextMenu` and `menuPick` in `revseeditorbehavior.livecodescript`) | Emily-Elizabeth Howard, commit 9e4b604fc ("added commenting/uncommenting to the context menu") |
| `the sql date` and `convert`'s `sql` format (`engine/src/date.cpp`, `cmds.cpp`, `property.cpp`, `parsedef.h`, `lextable.cpp`, `sysunxdate.cpp`), re-implemented in OXT-Beyond commit ddea75eab | HyperXTalk's `sql` date format, by Mark Wieder, commits 211a7509 ("sql date") and 71900085 ("convert to short\|long still not working properly") |
| The two revZip test stacks and their test data (`revzip/revziptest.rev`, `revziptestnew.rev`, `revzip/rsrc/`, `revzip/temp/`, `revzip/replace.txt`; run by hand, not installed) | Mark Wieder, HyperXTalk pull request #561, commits daccfaa0 and d76683af, brought over unchanged as OXT-Beyond commit fe42e17db |
| Building the docs without a screen: the database driver path in `builder/builder_tool.livecodescript` and the parameter in `ide-support/revdocsparser.livecodescript` | Brian Milby, commit 84910aec ("[[Issue 249]] Update doc/guide build process", HyperXTalk #262), as OXT-Beyond commit f7cafca97 |
| The debranded dictionary entries in `docs/dictionary/` | Paul McClernan's "Debranded Dictionary Edits from OpenXTalk DPE", as HyperXTalk commit 444b48ee, taken as OXT-Beyond commit bb526c2e0 (with Tom Perry's debranding from OpenXTalk Lite's dictionary for `docs/glossary/` and some mobile entries) |
| Array keys that are words of the language (`tArray[from]`, `tArray[to]`, `tArray[before]`, `tArray[after]`, `tArray[into]`; `MCVarref` key parsing in `engine/src/variable.cpp`), with a key that compiled before giving what it gave | Emily-Elizabeth Howard, commit 2144ce3a ("Fix debugger failure when array keys are reserved words (from/to/before/after) (#608)") |
| `randomBytes` without the security library (`MCSecurityEvalRandomBytes` in `engine/src/exec-security.cpp`) | Stam Kapetanakis, commit a2be9591 ("Stop randomBytes depending on the security library", HyperXTalk #590) |
| The graphic effects of widgets (`is_engine_effect_prop` in `engine/src/widget.cpp`, the widget property table in `engine/src/exec-interface-object.cpp`, the widget rows of `com.livecode.interface.classic.widget.tsv`), with a widget's custom properties of those names kept (`MCObject::hascustomprop` in `engine/src/objectpropsets.cpp`) | Stam Kapetanakis, commit 0ff5de18 ("Make graphic effects work on widgets", HyperXTalk #604) |
| `move file <path> to trash` and `move folder <path> to trash` (`MCFilesExecMoveToTrash` in `engine/src/exec-files.cpp`; `MoveToTrash` in `engine/src/dsklnxfiles.cpp`, `dskw32files.cpp`, `dskmac.cpp` and `mac-core.mm`; the parse in `engine/src/cmdse.cpp`), with "trash" no word of the language | Emily-Elizabeth Howard, commit 72be0fee ("Implement MoveFileToTrash for macOS, Windows, and Linux; clean up diagnostics (#538)") |
| `show <path> in finder` and `show <path> in explorer` (`MCFilesExecRevealFile` in `engine/src/exec-files.cpp`; `RevealInFileManager` in `engine/src/dsklnxfiles.cpp`, `dskw32files.cpp`, `dskmac.cpp` and `mac-core.mm`; the parse in `engine/src/cmdss.cpp`), with "finder" and "explorer" no words of the language | Emily-Elizabeth Howard, commit fa24a0db ("Add `show <file> in finder\|explorer` command (#539)") |
| The markdownText of fields (`engine/src/fieldmarkdown.cpp`; `setmarkdown` in `engine/src/fieldh.cpp`; the field accessors in `exec-interface-field.cpp` and `exec-interface-field-chunk.cpp`), reached as a custom property is (`MCChunk::getsetmarkdowntext` in `engine/src/chunk.cpp`) so that a field's custom property of that name is kept, with a hang, a crash and some escapes fixed | Emily-Elizabeth Howard, commit 6d114085 ("Feature/markdowntext (#448)") |
| The script editor's list of completions (`ide/Toolset/libraries/ideautocompletelibrary.livecodescript`, and the calls to it at the top of the Script Editor's `revsecommoneditorbehavior.livecodescript`), off until the user turns it on | Emily-Elizabeth Howard, commits 7441fa1d ("feat(ide): add basic script editor autocomplete") to b0c46dd6, merged as 20a0c9f3, and bb7159b4 (#420), 62684d4f (#421) and b1a58f2b (#423); Stam Kapetanakis, commit e251ec02 ("Script editor autocomplete: keyboard selection, own-script handlers, hump matching", HyperXTalk #596); Stam Kapetanakis, commits 0efcc5fc to a3a32bfe ("Script editor autocomplete: quiet keywords, position-aware completions" to "Autocomplete: no title bar flicker when the list appears on Windows", HyperXTalk #607): parameter hints, completions that fit where the word is, quiet keywords, variables, block-aware end and exit, the built-in message list and the Windows window handling, with Edit > Options > Match Abbreviations for its "Match abbreviations" preference |
| Externals in folders of their own (`revInternal__FolderExternals` and the two handlers it calls in `ide/Toolset/home.livecodescript`) | Stam Kapetanakis, commit 2db7c5f6 ("Load an external from a folder of its own, like an extension", HyperXTalk #575) |
| The splash on the screen the menu bar was last on (`splashToMenubarScreen` in `ide/Toolset/palettes/splash/revsplashstackbehavior.livecodescript`) | Emily-Elizabeth Howard, commit 4a06f9ed ("fix(splash): centre splash screen on IDE's monitor at launch (#442)") |
| The custom property editor's `openField` in the Inspector (`com.livecode.pi.customprops.behavior.livecodescript`) | BerndN, commit 973afeb0 ("Update com.livecode.pi.customprops.behavior.livecodescript (#601)") |
| `shell()` on Linux: the server's wait for more output tries poll again only when poll itself was interrupted, and the SIGCHLD handler leaves `errno` as it found it (`MCS_lnx_shellread` in `engine/src/dsklnxprocess.cpp`, `handle_signal` in `engine/src/dsklnx.cpp`) | Stam Kapetanakis, commit f23d49b4 ("Linux server: stop shell() spinning at 100% CPU after a child exits", HyperXTalk #581) |
| The IDE's start-up goes on when the dictionary build throws (`revInternal__openStack` in `ide/Toolset/home.livecodescript`) | Stam Kapetanakis, commit 9ec83c1d ("IDE start-up carries on when the dictionary build fails", HyperXTalk #615) |
| The templateGraphic's colorOverlay put back after colour names are read (`__fetchNamesToColors` in `ide/Toolset/libraries/revidelibrary.8.livecodescript`) | Stam Kapetanakis, HyperXTalk pull request #620 ("Tools palette: Browse and Pointer icons visible in dark mode; no green tint on new graphic objects"), its `__fetchNamesToColors` change only |
| No window position kept for a stack named by a file in the temporary folder, and those kept before taken out as the IDE starts (`revIDESetPaletteRectPreference`, `revIDEStackNameIsTempPath` and `revIDEForgetTempPaletteRects` in `ide/Toolset/libraries/revidelibrary.8.livecodescript`, called from `ide/Toolset/home.livecodescript`), for any OS's temporary folder | Mark Wieder, HyperXTalk pull request #623 ("Preferences stack cleaning"), its `palette_rect_/tmp` change only |
| gyp on Python 3 (`gyp/pylib/gyp/`, the generators and the modules they use: `except ... as`, octal literals, `print()`, `items()` for `iteritems()`, `//` where an integer is meant, `__lt__` for `__cmp__`, sorting by key, and UTF-8 for MD5's input), taken as a patch onto the same LiveCode copy of gyp, without HyperXTalk's own Windows changes (Visual Studio filter folders named by their whole path) and debugging lines; OXT-Beyond then finished the port (subprocess output as text, lazy `filter` and `map`, `winreg`, the `ast`-based checked eval, UTF-8 files) and made the output the same on every run (`FlattenToList` sorted by target, as gyp-next does, and the other set-ordered lists sorted) | docmeth02, commits 7f148a08 ("gyp: port vendored gyp to Python 3"), 9ce14d57 and d7ce89aa; Mark Wieder, commit 9810017b; Emily-Elizabeth Howard, commits 9b11624c, c5771cd7 and c81260b8 |
| The engine speed-ups of HyperXTalk pull request #628: handler frame storage from a recycled pool (`MCFrameAllocate` in `engine/src/variable.cpp`, its use in `handler.cpp`, `cmdse.cpp` and `keywords.cpp`); whole variables read and written directly (`MCVarref::eval_ctxt`, `set` and `give_value`, `MCVariable::synchronize`, `MCChunk::set` in `engine/src/chunk.cpp`); whole numbers formatted without sprintf (`MCU_r8tos` in `engine/src/numbertext.cpp`); the not-numeric mark of a string (`MCStringSetIsNotNumeric` in `libfoundation/src/foundation-string.cpp`, its use in `MCExecContext::ConvertToNumber`); comparisons of numbers and whole-number mod (`MCComparisonOperatorCtxt` in `engine/src/operator.h`, `exec-logic.cpp`, `mc_mod` in `exec-math.cpp`); the names of small array indices (`MCNameCreateWithIndex` in `libfoundation/src/foundation-name.cpp`); and word scanning (`libfoundation/src/foundation-chunk.cpp`, `MCUnicodeIsWhitespace` in `foundation-unicode.cpp`) | Stam Kapetanakis, pull request #628, commits 6ba334b8, 616f1ca7, fb4cb952, 2cd6890c, 1d5541a3, bd2a5097 and 74d2e45e, not yet merged there |
| Moving `LC_DYLD_EXPORTS_TRIE` and `LC_DYLD_CHAINED_FIXUPS` with `__LINKEDIT` when a macOS standalone is built (`MCDeployToMacOSXMainBody` in `engine/src/deploy_macosx.cpp`) | Brian Milby, commit 5af93efd ("Update deploy_macosx.cpp", HyperXTalk #535) |
| The Linux engine's wait ending no later than GLib's own deadline (`MCLinuxDesktop::Poll` in `engine/src/dsklnx.cpp`), written for its `select()` | Emily-Elizabeth Howard, commit 128521ac ("Linux: fix slow window opening and reduce idle/redraw overhead (#636)"), its `dsklnx.cpp` change only |
| A graphic effect's popup that follows the selection, and no popup left sending to a deleted editor (`inspectorPopupsReconcile` and `inspectorClear` in `revinspectorbehavior.livecodescript`; `editorFinalize` and `editorAdoptPopup` in `revinspectoreditorbehavior.livecodescript`; `targetExists` and `dismissPopup` in `revinspectorpopupstackbehavior.livecodescript`; `editorPopupFollows` in `com.livecode.pi.graphiceffect.behavior.livecodescript`) | Stam Kapetanakis, commits 111a1696 ("Close an inspector popup when its editor goes away") and f957b5fb ("Let a graphic effect's popup follow the selection"), HyperXTalk #606 |
| `shell()` on the Linux server: the exit code of the command is kept as the result, and no `waitpid` or `kill` is given the 0 of a child already reaped, which killed the whole process group when an open process was running (`MCLinuxProcesses::Shell` in `engine/src/dsklnxprocess.cpp`, its `_SERVER` branch), with OXT-Beyond's wait of up to 20 ms for a child that has just closed its output | Stam Kapetanakis, commit f74f351d ("Linux server: report the exit code of shell()", HyperXTalk #650) |
| The search for one ASCII delimiter in a UTF-16 string done over its code units (`__MCStringFind` in `libfoundation/src/foundation-string.cpp`) | Emily-Elizabeth Howard, commit c426f400 ("libfoundation: fast path for single-char delimiter search in UTF-16 strings", HyperXTalk pull request #645, not yet merged there) |

### Code from Tom Perry's OpenXTalk Lite 7

OXTL7 ("OpenXTalk Lite 7") is Tom Perry's IDE on a 64-bit build of
LiveCode Community 7 ([HISTORY.md](HISTORY.md#after-115-oxtl7)), under
LiveCode Community's licence, the GPLv3. These OXT-Beyond changes take
his code or his fix from its engine source; the commit of each names it:

| In OXT-Beyond | From OXTL7 |
|---|---|
| Measuring text with no transform (`libgraphics/src/lnxtext.cpp`), OXT-Beyond commit be963d6b0 | Tom Perry's engine source, as the comment in the file says |
| The result of `MCS_writeat` returned when saving or copying objects (`engine/src/stackfile-object.cpp`; the same pattern in `pickle.cpp`), OXT-Beyond commit 95be3ca52 | Tom Perry's fix in `object.cpp` |
| `LONG_PTR` for the login dialog's pointer in revBrowser's CEF code on Windows, OXT-Beyond commit 11c32b854 | Tom Perry changed the same line for 64-bit builds |

OXT-Beyond's engine also carries Tom Perry's 9.7.1-OXT engine work for
Windows and macOS (see the [README credits](README.md#credits)); the
commits that brought it over name him and his working copies.

### The MACE decoder from FFmpeg

`ide/Toolset/libraries/revhypercardmacelibrary.livecodescript`, which
decodes the MACE 3:1 and 6:1 sounds of HyperCard stacks when File >
Import Stack imports them (and in the Stack Player, which carries the
library as script), is a port to xTalk of FFmpeg's
`libavcodec/mace.c`: Copyright © 2002 Laszlo Torok, adapted to libavcodec
by Francois Revol. Unlike the rest of OXT-Beyond, that file is under the
GNU Lesser General Public License, version 2.1 or (at your option) any
later version; its header says so, and the licence's text is in
[`thirdparty/libcairo/docs/COPYING-LGPL-2.1`](thirdparty/libcairo/docs/COPYING-LGPL-2.1).
It runs only in the IDE and the Stack Player: the engine and the
standalones it builds do not contain it, and an imported stack keeps the
decoded audio clips, not the decoder.

Parts of the IDE that have their own author or terms are listed below.

### Extensions shipped with the IDE

These are in `ide/Extensions/` and are installed in `Extensions/`.
The `<license>community</license>` element in their `manifest.xml`
files is not a licence statement: `lc-compile` writes it into every
manifest it generates
([`toolchain/lc-compile/src/generate.g`](toolchain/lc-compile/src/generate.g)).
The same goes for the xTalk Suite extensions, which are also installed
in `Extensions/` and are listed in their own
[section](#xtalk-suite-extensions).

| Extension | Author | Terms |
| --- | --- | --- |
| `community.openxtalk.plugin.oxtlite` (OXT Lite Custom Functions, `OXTLiteFunctions.livecodescript`, version 0.0.1, February 2024) | Tom Perry (manifest author "OpenXTalk") | Tom Perry's own notice, with a condition; quoted in full [below](#tom-perrys-notice-for-communityopenxtalkpluginoxtlite). |
| `community.ferruslogic.plugin.devguides` (DevGuides, manifest version 1.0.2, header version 1.0.6, August 2021): alignment guides while dragging objects | FerrusLogic Team ("( c ) FerrusLogic Team" in the header); changed by Tom Perry to be a preference | MIT, from FerrusLogic's own repository, https://github.com/Ferruslogic/DevGuides (this copy is its tag `v1.0.6`, commit `249a8ee`, with a few lines changed). The text is in `ide/Open Source Licenses.txt`. |
| `org.openxtalk.library.macosnativeapptools` (Openxtalk.org macOS Native Tools, version 1.0.2), with the sample stack `samples/MacOS-Native-Tools-Tester.oxtstack`; macOS only | Paul McClernan | MIT, according to the library's documentation comment ("This library is MIT licensed"). The text, with Paul McClernan's name, is in `ide/Open Source Licenses.txt`. |
| `com.livecode.widget.calendar` (Calendar, 1.0.0) and `com.livecode.widget.piechart` (Pie Chart, 1.0.0), sources `calendar.lcb`, `calendar-support.lcb` and `pieChart.lcb` with compiled modules | Manifest author "LiveCode"; added to OpenXTalk Lite by Terry Little (Pie Chart in .9, both widgets in 1.11) | The sources have no copyright or licence header, and where they were obtained is not recorded. They are not part of LiveCode Community's `extensions/` tree. See [Still to review](#still-to-review). |

#### Tom Perry's notice for `community.openxtalk.plugin.oxtlite`

The header of
[`ide/Extensions/community.openxtalk.plugin.oxtlite/OXTLiteFunctions.livecodescript`](ide/Extensions/community.openxtalk.plugin.oxtlite/OXTLiteFunctions.livecodescript)
reads, exactly:

```text
/*
* OXT Lite Custom Functions
* No copyright. This is free. There's only one stipulation*
* Feb 2024
* version 0.0.1
*
* This code is intended to provide extra functions to OpenXTalk / OpenXTalk Lite.
* This should be considered free to use by anyone, however there is one stipulation / condition:
* This code should in no part be used in any LiveCode product, or fork bearing the LiveCode product name. This stipulation cannot be modified or altered, and this notice MUST go with this plugin unaltered.
*/
```

OXT-Beyond ships the plugin with this notice unaltered. OXT-Beyond is
not a LiveCode product and is not named after LiveCode. If you reuse
this plugin, or OXT-Beyond as a whole, you must respect the condition
too: do not use the plugin in a LiveCode product or in a fork that bears
the LiveCode product name, and keep the notice with it unchanged. Do
not edit this header when changing the plugin.

### Plugins

These are in `ide/Plugins/` and are installed in `Plugins/`.

| Plugin | Author | Licence |
| --- | --- | --- |
| `Quick Dictionary.livecode` (v1.4) | Terry Little; concept and some SQLite code from MaxDictionary by MaxV; changes by Tom Perry (2024) | GPL version 3 or later, stated in the stack's script |
| `Report Builder.livecode` (v1.3) | Terry Little; changes by Tom Perry | GPL version 3 or later, stated in the stack's script |
| `App Browser.livecode` | LiveCode Ltd's Application Browser (`revapplicationoverview`), renamed and changed for OpenXTalk Lite by Terry Little, Tom Perry and Axwald | GPLv3, as part of the LiveCode Community IDE |

### Guides, dictionary and lessons

| Component | Where | Origin and terms |
| --- | --- | --- |
| User Guide and Data Grid Guide (PDF) | `ide/Documentation/PDF/` | Terry Little's debranded versions of LiveCode's User Guide and Data Grid guide. LiveCode's guides are part of LiveCode Community (GPLv3). No separate licence statement. |
| Guides in Markdown | `ide/Documentation/guides/`, `docs/guides/` | Debranded copies of LiveCode Community's guides (GPLv3), dated 2022, apparently from the earlier OpenXTalk debranding work. |
| Dictionary and guide data | `ide/Documentation/html_viewer/resources/data/` (`api/api.sqlite`, `api_livecode_*/`, `guide/`), generated by `tools/ci/build_docs.sh` and not kept in Git | Generated in each build from LiveCode Community's dictionary sources in `docs/` (GPLv3), debranded by the OpenXTalk community and OXT-Beyond, the guides above, and the documentation of the libraries and extensions OXT-Beyond ships. |
| Plain-text dictionary exports | `ide/Documentation/html_viewer/resources/data/api/exports/` (about 3,900 files), generated by `tools/oxt/text_dictionary.py` and not kept in Git, except the entries of `exports/xtalk/plugins` | Generated from that data for Tom Perry's dictionary stack (`oxt_dictionary.oxtstack`). |
| "All Guides" and lessons stacks | `ide/Toolset/palettes/userguides/` | Tom Perry's stacks, collecting LiveCode's guides and lessons with Terry Little's and Paul McClernan's lessons. |
| Linked files | `ide/Documentation/linked_files/` | Sample stacks, zip archives and texts that the guides and lessons refer to, mostly from LiveCode's lessons, samples and newsletter articles (for example the data grid samples and the project environments for writing externals). Their terms are not recorded; see [Still to review](#still-to-review). |

### Examples and other resources

| Component | Where | Origin and terms |
| --- | --- | --- |
| Example stacks (the originals of the remasters) | `tools/examples/originals/`, not installed since 0.2.7-rc.6.12 (they were in `ide/Resources/Examples/` and `ide/Resources/Start Center/samples/`) | The examples OpenXTalk Lite added in place of LiveCode's samplers: among them Terry Little's Quick Start, Animate Letter and DataGrid Table, a Video Player example (1.15), and LiveCode's Data Grid Tour and SQLite Tour, "edited and debranded for open source as requested by LiveCode Ltd." according to their text; and three samples of LiveCode Community's Start Center. The remasters' builders read them. The authors of the other examples are not recorded. Terry Little's Text To Image and demo stacks (*Help > Demos*), LiveCode's mobile template and mobile examples, and the Start Center itself left the repository with them. |
| `neville-segments.mp4` | `ide/Resources/Examples/` | A video file shipped with the examples. Its author and licence are not recorded; see [Still to review](#still-to-review). |
| Remastered examples | `ide/Resources/Examples/Remastered/`, built by `tools/examples/` | OXT-Beyond's remakes of examples above, in Home's look; the originals stay as they were, in the repository. A remaster keeps its original's programs, comments, credits, pictures and sounds, and is under its original's terms: Terry Little's Quick Start, Animate Letter and DataGrid Table state the GPL version 3 or later; LiveCode Ltd's Data Grid Tour and SQLite Tour and the Start Center's Balls, BookLibrary and balloon samples are LiveCode Community's (GPLv3); RSS Demo (its script says "via theotherbassist, April 2016"), Scroll Image, Video Player, SQLite Book Library and the two Zip demos (remastered as one, Zip Archives) record no author or terms (see [Still to review](#still-to-review)). What OXT-Beyond added (the window, the new cards and programs, the builders) is under the GPLv3, as the rest of the IDE. |
| Learn Box2D and Learn Box2Dxt Kit | `ide/Resources/Examples/Remastered/`, built by `tools/examples/` | Made here, in the remasters' look, and under the GPLv3 as the rest of the IDE. Learn Box2Dxt Kit's pictures are Kenney's (https://kenney.nl), CC0 (public domain), from the xTalk Suite's `box2dxt/Spritesheets`, copied to `tools/examples/assets/kenney/`; its GIF was made here from two of those frames. |
| The Academy's game course | `ide/Toolset/palettes/academy/courses/files/` (`alienGreen.png`, `items_sheet.png` and their `.xml` frame lists, and the 3D models: six `.obj` files and their `.mtl` colours) and `ide/Toolset/palettes/academy/courses/pictures/games-*.png` | The sprite sheets and models are Kenney's (https://kenney.nl), CC0 1.0 (public domain). The sprite sheets are from the Platformer Pack Redux, copied from the xTalk Suite's `box2dxt/Spritesheets`; the models are from the Starter Kit 3D Platformer and the Starter Kit City Builder, made OBJ models from the xTalk Suite's `box3dxt/examples/models/` by `tools/ci/academy-models.py`; `SOURCES.md` beside them names each file. The pictures of the lessons were taken here by running the lessons (`tools/ci/academy-pictures.livecodescript`), and the course itself (`courses/04-games.txt`) is under the GPLv3, as the rest of the IDE. |
| Nova Rescue's pictures, sounds and font | `tools/web-player/nova-rescue/` (`art/`, `sounds/`, `fonts/kenvector_future.ttf`), inside `tools/web-player/stacks/Nova Rescue.oxtstack`, which the Stack Player, the web IDE and an installed IDE (`Resources/Examples/Showcase/`) carry; some of the pictures and the font are also on the game's page of the web site, `tools/pages/games/nova-rescue/` | Kenney's (https://kenney.nl), CC0 1.0 (public domain), from the packs Space Shooter Redux, Space Shooter Extension, UI Pack: Space Expansion, Digital Audio, Interface Sounds and Music Jingles; each pack's licence is in `licenses/` beside them and `SOURCES.md` names the file each comes from. The pictures were drawn again larger from Kenney's vector sheets, the sounds made WAV files and the title's NOVA drawn from the font, by `make_assets.py` there. The game itself (its builder and script) is under the GPLv3, as the rest. |
| Wobble Forts' pictures, sounds and font | `tools/web-player/wobble-forts/` (`art/`, `sounds/`, `fonts/kenney_future_narrow.ttf`), inside `tools/web-player/stacks/Wobble Forts.oxtstack`, which the Stack Player, the web IDE and an installed IDE (`Resources/Examples/Showcase/`) carry; some of the pictures and the font are also on the game's page of the web site, `tools/pages/games/wobble-forts/` | Kenney's (https://kenney.nl), CC0 1.0 (public domain), from the packs Physics Assets, Game Icons, Particle Pack, Font Package, Impact Sounds, Interface Sounds, Digital Audio and Music Jingles; each pack's licence is in `licenses/` beside them and `SOURCES.md` names the file each comes from. The pictures were drawn again larger from Kenney's vector sheets, the sounds made WAV files and the title's words drawn from Kenney Blocks (Font Package), by `make_assets.py` there. The game itself (its builder, script and levels) is under the GPLv3, as the rest. |
| Puzzle Almanac's pictures, sounds, font and words | `tools/web-player/puzzle-almanac/` (`art/`, `sounds/`, `fonts/`, `data/words.txt`), inside `tools/web-player/stacks/Puzzle Almanac.oxtstack`, which the Stack Player, the web IDE and an installed IDE (`Resources/Examples/Showcase/`) carry; some of the pictures and the font are also on the game's page of the web site, `tools/pages/games/puzzle-almanac/` | The pictures and sounds are Kenney's (https://kenney.nl), CC0 1.0 (public domain), from the packs Letter Tiles, Puzzle Pack 2, Animal Pack Redux, RPG Audio and Voiceover Pack. The font is Atkinson Hyperlegible (below). The words a try may be are ENABLE2K's (the Enhanced North American Benchmark Lexicon, compiled by Alan Beale), which its README places in the public domain: `data/words.txt` keeps its words of 4, 5 and 6 letters. Each licence is in `licenses/` beside them and `SOURCES.md` names the file each comes from; `make_assets.py` there made the pictures larger and the sounds WAV files. The game itself (its builder and script, its puzzles, made by `make_puzzles.py`, and its hidden words and what they mean, `data/answers.txt`) is under the GPLv3, as the rest. |
| Ember Bricks' sounds, font and levels | `tools/web-player/ember-bricks/` (`sounds/`, `fonts/`, `levels.txt`), inside `tools/web-player/stacks/Ember Bricks.oxtstack`, which the Stack Player, the web IDE and an installed IDE (`Resources/Examples/Showcase/`) carry | The sounds were made for the game by `make_assets.py` there, from sine, square and triangle waves and noise: nothing is recorded and nothing is anyone else's. The game has no pictures: everything it shows is a graphic its builder makes. The levels were drawn for it. So the game (its builder and script), its sounds and its levels are OXT-Beyond's own, under the GPLv3, as the rest. The font is Atkinson Hyperlegible (below), the same two files as Puzzle Almanac's; `SOURCES.md` names each file. Its Online Duel links two players with DataChannelXT (the xTalk Suite's, below), and asks a public STUN server, `stun.l.google.com:19302`, for each player's address on the internet; no part of a match goes through it. Its lobby finds the players for each other through NostrXT (the xTalk Suite's, below) on three public Nostr relays, `wss://nos.lol`, `wss://relay.damus.io` and `wss://nostr.mom`, which are other people's services and the ones xTalk Chat uses: a player who chooses to go online sends them a name and small signed messages of the ephemeral kinds, which relays pass on to the other players and are not meant to keep (some hold them a few minutes), and they see the player's internet address. Nothing is sent to them before that choice, and no part of a match goes through them. |
| The Box2Dxt platformer | inside `tools/web-player/stacks/Box2Dxt Platformer.oxtstack`, which the Stack Player carries (built by `tools/web-player/box2dxt-platformer.livecodescript` from the files `box2dxt-platformer/pin.json` pins; its picture, `Box2Dxt Platformer.webp`, is of its first level) | The game and the b2k Game Kit in its script are the xTalk Suite's (`box2dxt/examples/box2dxt-platformer.livecodescript`), MIT, © 2026 Seth Morrow and Box2Dxt contributors. Its pictures are Kenney's (https://kenney.nl), CC0 1.0 (public domain), from the suite's `box2dxt/Spritesheets`; its sounds are made by its script. |
| Live Weather's and Quake Map's data | shown by `tools/web-player/stacks/Live Weather.oxtstack` and `Quake Map.oxtstack`, which the Stack Player, the web IDE and an installed IDE (`Resources/Examples/Showcase/`) carry; it is fetched when the stack runs, and only Quake Map's coastlines are in the stack | The forecasts are Open-Meteo's (https://open-meteo.com) and their place names GeoNames' (https://www.geonames.org), both under Creative Commons Attribution 4.0: Live Weather shows the credit under its title, with links to both and to the licence, and a stack made from it has to keep them. The earthquakes are the U.S. Geological Survey's (https://earthquake.usgs.gov), and the coastlines are Natural Earth's; both are in the public domain. |
| `oxt-respring.zip` | `ide/Resources/MacOs/` | Tom Perry's macOS helper application (an AppleScript applet) that restarts the IDE after an update on macOS. Not used on Windows. |
| `Default Preferences/livecode7.rev` | `ide/Resources/` | A preferences template from OpenXTalk Lite's installer. |
| The rest of `ide/Resources/` (object library, sample icons) | | LiveCode Community's (GPLv3). |

### Fonts

| Font | Where | Licence |
| --- | --- | --- |
| Adobe Source Code Pro (14 `SourceCodePro-*.ttf` files) | `ide/Toolset/resources/supporting_files/fonts/` | SIL Open Font License 1.1, [`LICENSE.txt`](ide/Toolset/resources/supporting_files/fonts/LICENSE.txt) in the same folder |
| `fontawesome.ttf` (an icon font named "fontawesome", generated by IcoMoon) | `ide/Toolset/resources/supporting_files/fonts/` | SIL Open Font License 1.1: its icons are Font Awesome 4.1's, by Dave Gandy ([fontawesome.io](http://fontawesome.io)), found by comparing their outlines with that font's. All but ten: nine for lining up and spacing out objects (U+E600 to U+E608) and a dashed square (U+E60B), which match none of the icon sets compared (see [Still to review](#still-to-review)) |
| `lcideicons.ttf` (icon font generated with Fontello) | `ide/Toolset/resources/supporting_files/fonts/` | Its icons, by comparing their outlines with those of Fontello's sets: 21 from Font Awesome 4 (Dave Gandy), 7 from Entypo (Daniel Bruce) and 1 from Modern Pictograms (John Caserta), all under the SIL Open Font License 1.1; 1 from Maki (MapBox, BSD 3-clause); and `sliders`, which matches none of the sets compared (see [Still to review](#still-to-review)) |
| ChicagoFLF 2.0 (`ChicagoFLF.ttf`, Robin Casady; a look-alike of the Macintosh font Chicago, loaded only for imported HyperCard stacks) | `ide/Toolset/resources/supporting_files/fonts/hypercard/` | Public domain, by the designer's statement of 2014-01-30 and the font's own licence field; [`README.txt`](ide/Toolset/resources/supporting_files/fonts/hypercard/README.txt) in the same folder quotes it. Taken from the npm package chicago.css 1.0.3. |
| Droid Sans Mono (`DroidSansMono.ttf`, "Digitized data copyright 2007, Google Corporation", made by Ascender Corporation) | `ide/Documentation/html_viewer/resources/data/api/` (used by the dictionary) | Apache License 2.0, according to the font's own licence field (its text is in `ide/Open Source Licenses.txt`; [online](https://www.apache.org/licenses/LICENSE-2.0)). "Droid" is a trademark of Google. |
| KenVector Future (`kenvector_future.ttf`, Kenney) | `tools/web-player/nova-rescue/fonts/`, inside Nova Rescue's stack, and `tools/pages/games/nova-rescue/` | CC0 1.0 (public domain), with Kenney's UI Pack: Space Expansion (above, "Nova Rescue's pictures, sounds and font") |
| Kenney Future Narrow (`kenney_future_narrow.ttf`, Kenney) | `tools/web-player/wobble-forts/fonts/`, inside Wobble Forts' stack, and `tools/pages/games/wobble-forts/` | CC0 1.0 (public domain), with Kenney's Font Package (above, "Wobble Forts' pictures, sounds and font") |
| Atkinson Hyperlegible (`AtkinsonHyperlegible-Regular.ttf` and `AtkinsonHyperlegible-Bold.ttf`, "Copyright 2020 Braille Institute of America, Inc.") | `tools/web-player/puzzle-almanac/fonts/`, inside Puzzle Almanac's stack, and `tools/pages/games/puzzle-almanac/`; the same two files in `tools/web-player/ember-bricks/fonts/`, inside Ember Bricks' stack | SIL Open Font License 1.1, [`atkinson-hyperlegible-OFL.txt`](tools/web-player/puzzle-almanac/licenses/atkinson-hyperlegible-OFL.txt); from Google Fonts, modified by `tools/web-player/puzzle-almanac/make_assets.py`, which adds Macintosh name records that say what the font's own Windows ones do (the web engine's font loader reads those), and nothing else. The licence names no Reserved Font Name, so the modified font keeps its name. |
| Glyphicons Halflings (part of Bootstrap 3.3.7) | `ide/Documentation/html_viewer/fonts/` | MIT, with Bootstrap (below) |
| Bricolage Grotesque (`bricolage-grotesque.woff2`, "Copyright 2022 The Bricolage Grotesque Project Authors") | `tools/pages/welcome/assets/fonts/`, the welcome pages of the web site | SIL Open Font License 1.1, [`bricolage-grotesque-OFL.txt`](tools/pages/welcome/assets/fonts/bricolage-grotesque-OFL.txt) in the same folder; the Latin subset of the variable font in Fontsource's `@fontsource-variable/bricolage-grotesque` 5.3.0, unchanged |
| Inter (`inter.woff2`, "Copyright 2016 The Inter Project Authors") | `tools/pages/welcome/assets/fonts/`, the welcome pages of the web site | SIL Open Font License 1.1, [`inter-OFL.txt`](tools/pages/welcome/assets/fonts/inter-OFL.txt) in the same folder; the Latin subset of the variable font in Fontsource's `@fontsource-variable/inter` 5.3.0, unchanged |
| JetBrains Mono (`jetbrains-mono.woff2`, "Copyright 2020 The JetBrains Mono Project Authors") | `tools/pages/welcome/assets/fonts/`, the welcome pages of the web site | SIL Open Font License 1.1, [`jetbrains-mono-OFL.txt`](tools/pages/welcome/assets/fonts/jetbrains-mono-OFL.txt) in the same folder; the Latin subset of the variable font in Fontsource's `@fontsource-variable/jetbrains-mono` 5.3.0, unchanged |

The icon library (`com.livecode.library.iconSVG`,
`extensions/libraries/iconsvg/`) draws no font: it has the outlines of
Font Awesome 4's icons as SVG paths, under the same SIL Open Font License
1.1 as the font. The notices and the text of the licence, for all the
fonts above, are in `ide/Open Source Licenses.txt`.

KenVector Future and Kenney Future Narrow were first published by Kenney
on FontStruct, and their own name tables still say "Creative Commons
Attribution Share Alike" (CC BY-SA 3.0), FontStruct's licence for them.
Kenney later released both, in the packs named above, under CC0 1.0,
and OXT-Beyond uses them on those terms. Both are credited to Kenney
here and in the games' `SOURCES.md` either way.

### Documentation viewer

The HTML documentation viewer (`ide/Documentation/html_viewer/`)
includes these web libraries:

| Component | Version | Licence |
| --- | --- | --- |
| Bootstrap (with the Glyphicons Halflings font, and normalize.css 3.0.3) | 3.3.7 | MIT, stated in the file header |
| jQuery | 1.11.1 | MIT ([jquery.org/license](https://jquery.org/license)) |
| jQuery Cookie | 1.4.1 | MIT, stated in the file header |
| jQuery Mousewheel | 3.1.13 | MIT, stated in the file header |
| marked | as bundled | MIT, stated in the file header |
| remarkable | 1.4.1 | MIT, stated in the file header |
| highlight.js (`js/highlight.pack.js`) | between 8.4 and 8.5, by comparing its code with theirs (the file has no header) | BSD 3-clause, Copyright (c) 2006, Ivan Sagalaev |
| `css/userguide.css` | from Bootstrap Docs, changed | Creative Commons Attribution 3.0, stated in the file header |
| `css/stackedit.css` | from [StackEdit](https://github.com/benweet/stackedit) (Benoit Schweblin) | Apache License 2.0 |

Their notices and texts are in `ide/Open Source Licenses.txt`, "Documentation
viewer License". jQuery Session Plugin (`js/jquery.session.js`) was here
until 0.2.9; it stated no licence, and the viewer now has a few lines of its
own in its place (`session_get` and `session_set` in
`js/dictionary_functions.js`).

### The codebase map

The codebase map on the GitHub Pages site (`tools/codebase-map/`,
published by `.github/workflows/pages.yml`) carries a copy of d3 inside
its page. The repository holds no copy: the workflow takes it from npm
and checks its SHA-256.

| Component | Version | Licence |
| --- | --- | --- |
| d3 (`dist/d3.min.js`, Copyright 2010-2023 Mike Bostock) | 7.9.0 | ISC; `build_map.py` puts the package's `LICENSE` above the copy in the page |

### The IDE's own notice file

[`ide/Open Source Licenses.txt`](ide/Open%20Source%20Licenses.txt),
installed at the root of the program folder, began as the notice file of
LiveCode Community. It has the text of every licence in this file that
asks to go with a copy of the program, under a heading for each part and a
list of them at the top: the libraries of [Prebuilt libraries](#prebuilt-libraries),
of `thirdparty/` and of [the web runtime](#the-web-runtime), the
[code inside LiveCode's own sources](#third-party-code-inside-livecodes-own-sources),
the fonts, the documentation viewer, GENTLE and the AppImages' runtime. For
what is under the GNU LGPL it has that licence too, and says where the
source is. (The xTalk Suite's extensions and mergJSON have their texts in
folders of their own: `Extensions/<extension>/licenses/` and
`Ext/mergJSON/`.) `tools/ci/tests/test_licence_texts.py` holds it to the
tables here and to the licence files of `thirdparty/`: a library that is
added or updated fails that test until its text is in the file.

It goes, with [LICENSE](LICENSE), [LICENSE-EXCEPTION.md](LICENSE-EXCEPTION.md),
[ADDITIONAL-TERMS.md](ADDITIONAL-TERMS.md) and this file, wherever the
programs go:

| Download | Where they are |
| --- | --- |
| the packages, the installer, the disk image and the AppImages | the root of the program folder (in the macOS app, `Contents/Tools/`) |
| the binaries and symbols archives | the top of the archive |
| a runtime pack (`-runtime-<platform>.zip`), and the runtime the IDE makes of it | `Licenses/` in the runtime's folder |
| the server zips | the folder beside the server |
| the runtimes archive that the packages are made with (`oxt-runtimes-<version>.zip`) | `Licenses/`, from the first one made after 0.2.9 |
| the xTalk Assistant's and the xTalk MCP Bridge's own packages (`-plugin.lce`) | the root of the package: `LICENSE` and `ADDITIONAL-TERMS.md` |
| the web IDE | the root of `ide.zip`, which the page unpacks |
| the Stack Player (`-web-player.zip`, the web bundle's `player/`, the web site's `player/`) | `licenses/`, with those of the xTalk Suite extensions it has, and a page that lists them and says where the source is |

A standalone that you build and give to others has the engine and some of
these libraries in it too: put the same files with it.

### The OXT-Beyond icon

The OXT-Beyond icon and artwork from 0.2.1 "Frankenstein", 0.2.7's
release candidates ("Bug Hunt") and 0.2.7 "Make It So" (`ide/OXT-Beyond.ico`,
`engine/rsrc/oxt-beyond.ico`, the images in `Installer/oxt-beyond/branding/`,
the macOS app's `OXT-Beyond.icns`, which packaging makes from them, the
splash screens and the icon images in `ide/Toolset/palettes/revgeneralicons.rev`)
were drawn for OXT-Beyond by
[`Installer/oxt-beyond/branding/draw_branding.py`](Installer/oxt-beyond/branding/draw_branding.py)
and are covered by the GNU General Public License version 3, like the
rest of OXT-Beyond. Releases up to 0.2.1-rc.6 used an icon adapted from
Tom Perry's OpenXTalk Lite icon (`ide/OpenXTalk-lite_1024.ico`,
introduced in OpenXTalk Lite 1.04), which is still distributed as part
of the IDE, on the same basis as the rest of OpenXTalk Lite's changes
(above).

### The web IDE's icons

The icons of the web IDE's toolbar
(`ide/Toolset/palettes/menubar/images-web/`) are drawn from
[Lucide](https://lucide.dev) icons (lucide-static 0.469.0), under the ISC
License: "Copyright (c) for portions of Lucide are held by Cole Bemis
2013-2022 as part of Feather (MIT). All other copyright (c) for Lucide
are held by Lucide Contributors 2022." The licence's full text is in that
folder's [`README.md`](ide/Toolset/palettes/menubar/images-web/README.md),
which lists the icons used.

The desktop IDE's toolbar, in its modern look
([`ide/Toolset/palettes/menubar/revmenubar.livecodescript`](ide/Toolset/palettes/menubar/revmenubar.livecodescript)),
draws the same 16 Lucide icons as the web IDE's toolbar, of the same
version and under the same licence, from their SVG text, which its script
carries with the licence's full text.

Home, the web IDE's welcome stack
([`ide/Toolset/palettes/web home/revwebhome.livecodescript`](ide/Toolset/palettes/web%20home/revwebhome.livecodescript)),
draws 25 Lucide icons of the same version, under the same licence, from
their SVG text, which its script carries with the licence's full text.

Learn, the IDE's window for the lessons, the guides and the examples
([`ide/Toolset/palettes/learn/`](ide/Toolset/palettes/learn/)), draws 90
Lucide icons of the same version, under the same licence, from their SVG
text, which its kit (`revlearnkit.livecodescript`) carries with the
licence's full text. xTalk Chat
([`ide/Extensions/org.openxtalk.plugin.xtalkchat/`](ide/Extensions/org.openxtalk.plugin.xtalkchat/))
draws its icons with the same kit.

The IDE's tool windows, such as Find and Replace, Preferences and the
Message Watcher, draw 28 more Lucide icons of the same version, under the
same licence, from their paths in their kit
([`ide/Toolset/palettes/toolkit/revtoolkit.livecodescript`](ide/Toolset/palettes/toolkit/revtoolkit.livecodescript)).
The licence's full text is in `revlearnkit.livecodescript`.

The Tools palette's modern look
([`ide/Toolset/palettes/tools/revtools.livecodescript`](ide/Toolset/palettes/tools/revtools.livecodescript))
draws 17 Lucide icons of the same version, under the same licence,
from their SVG text (square-check with a larger tick), which its script
carries with the licence's full text.

The remastered examples
([`ide/Resources/Examples/Remastered/`](ide/Resources/Examples/Remastered/))
draw Learn's icons and 56 more of the same version, under the same
licence, from their SVG text, which the builders in
[`tools/examples/`](tools/examples/) carry;
`tools/examples/builder.livecodescript` carries the licence's full text.
Two of those, `play-solid` and `pause-solid`, are Lucide's play and
pause, filled. Play a Video also draws `stop-solid`, a plain filled
square that is not Lucide's.

## mergJSON

The packages include Monte Goulding's mergJSON, the JSON external of
LiveCode's mergExt collection, built from its source in
[`mergjson/`](mergjson/) (see [`mergjson/README.md`](mergjson/README.md)),
in `Ext/mergJSON` (in the app under `Contents/Tools/Ext/mergJSON`): the
external, its library `mergJSONLibrary.livecodescript`, and the two
licences. A standalone that includes the external gets the library too.

| Component | Version | Used by | Licence | Licence text |
| --- | --- | --- | --- | --- |
| mergJSON (Monte Goulding, mergExt) | commit `db85296` of [montegoulding/mergJSON](https://github.com/montegoulding/mergJSON) (18 June 2019) | `JSONToArray`, `ArrayToJSON`, the OAuth2 library, and the Dictionary's mergJSON entries (from `mergJSON.lcdoc`) | GPL 3 (also offered under a commercial licence, which this copy is not) | [`mergjson/LICENSE.txt`](mergjson/LICENSE.txt), installed as `Ext/mergJSON/LICENSE.txt` |
| Jansson (Petri Lehtinen), Monte Goulding's fork | commit `17ac0ee` of [montegoulding/jansson](https://github.com/montegoulding/jansson) (`v2.11-31-g17ac0ee`) | mergJSON, compiled into it | MIT | [`mergjson/jansson/LICENSE`](mergjson/jansson/LICENSE), installed as `Ext/mergJSON/LICENSE-jansson.txt` |

## xTalk Suite extensions

The packages include the extensions of the xTalk Suite by Seth Morrow
Software that the table below lists, in `Extensions/`: LiveCode Builder
libraries with native code, and LiveCode Script libraries. They are not
kept in this repository.
[`tools/oxt/xtalk_extensions.py`](tools/oxt/xtalk_extensions.py) takes
them from GitHub, from each member's own repository
(`SethMorrowSoftware/<repository>`) or, for the members the table below
gives as `xtalk-suite`, from the member's folder of
`SethMorrowSoftware/xtalk-suite`, at the commits pinned in
[`tools/oxt/xtalk-extensions.json`](tools/oxt/xtalk-extensions.json),
checks every file against the SHA-256 recorded there, compiles the LCB
sources with OXT-Beyond's `lc-compile`, gives the script libraries a
`script "<name>"` first line where they have none and an
`extensionInitialize` / `extensionFinalize` pair at the end, and ships
everything else unchanged. `Extensions/XTALK-EXTENSIONS.txt` lists each
extension with its repository and commit. The native libraries
(`code/<platform>/` in each LCB extension, for Windows x86-64 and x86,
Linux x86-64, x86 and arm64, macOS (universal) and Android arm64, armv7,
x86-64 and x86, as far as the member has them: the
[README](README.md#xtalk-suite-extensions) says which has none for
Android or for the 32-bit systems) are the
prebuilt binaries committed to those repositories, which build them from
the sources there; this repository does not rebuild them. The source of
each member's own code, including its native shim, is in its repository
at the pinned commit.

Every extension folder has a `licenses/` folder with its member's
licence files, which hold the full licence texts of the components
below.

| Extensions (folder in `Extensions/`) | Repository | Licence | Compiled into the native libraries | Licence texts in `licenses/` |
| --- | --- | --- | --- | --- |
| `org.openxtalk.library.sodium` | `SodiumXT` | MIT, © 2026 Seth Morrow | libsodium 1.0.22: ISC, © Frank Denis; its SHA-256 and SHA-512: BSD 2-clause, © Colin Percival. SHA-3 from RHash (© 2013 Aleksey Kravchenko), taken through trezor-crypto: a permission notice in the style of the MIT licence. trezor-crypto's helpers: MIT, © Tomas Dzetkulic and Pavol Rusnak. | `LICENSE` (with libsodium's ISC text and Colin Percival's notice), `trezor-crypto-LICENSE`, `RHash-SHA3-NOTICE.txt` (the notice from the header of the member's `src/vendor/sha3.c`, the only place it has it) |
| `org.openxtalk.library.torrent`, `torrentHelpers` | `TorrentXT` | MIT, © 2026 Seth Morrow | libtorrent-rasterbar (2.1.2 in the Windows libraries, 2.0.11 in the others): BSD 3-clause, © Arvid Norberg and the others whom the member's `THIRD-PARTY-LICENSES.md` names. The code it includes has its own terms, given there: puff (© Mark Adler; zlib-style terms in its header) and the ed25519 implementation (© Orson Peters): zlib licence. try_signal: BSD 3-clause. SHA-1 (Steve Reid) and SHA-256 (from LibTomCrypt): public domain. Boost: Boost Software License 1.0. In the Windows libraries, for WebTorrent peers, also libdatachannel 0.24.6 and libjuice 1.7.4 (Mozilla Public License 2.0, © Paul-Louis Ageneau), usrsctp (BSD 3-clause) and plog (MIT). OpenSSL 3 (3.6.5 in the Windows libraries, 3.5.9 in the macOS, the Android and the Linux x86-64 and arm64 ones), statically linked: Apache License 2.0; the Linux x86 library uses the system's OpenSSL (`libssl.so.3`) instead. | `LICENSE`, `THIRD-PARTY-LICENSES.md`, `OpenSSL-LICENSE.txt` |
| `org.openxtalk.library.enet`, `enetHelpers` | `enetxt` | MIT, © 2026 Seth Morrow | ENet 1.3.18: MIT, © Lee Salzman. The Windows libraries link the Visual C++ runtime statically. | `LICENSE`, `THIRD-PARTY-LICENSES.md` |
| `org.openxtalk.library.datachannel`, `dataChannelHelpers` | `dataChannelXT` | MIT, © 2026 Seth Morrow Software | libdatachannel 0.24.5 and libjuice: Mozilla Public License 2.0, © Paul-Louis Ageneau. usrsctp: BSD 3-clause. plog: MIT. OpenSSL 3 (3.6.5 in the Windows libraries, 3.5.9 in the macOS, the Android and the Linux x86-64 and arm64 ones), statically linked: Apache License 2.0; the Linux x86 library uses the system's OpenSSL (`libssl.so.3`) instead. | `LICENSE`, `THIRD-PARTY-LICENSES.md`, `OpenSSL-LICENSE.txt` |
| `org.openxtalk.box2dxt`, `box2dxt-kit` | `Box2Dxt` | MIT, © 2026 Seth Morrow and Box2Dxt contributors | Box2D 3.1.0: MIT, © 2019 Erin Catto. The Windows libraries link the Visual C++ runtime statically. | `LICENSE` (with Box2D's notice) |
| `org.openxtalk.library.coin`, `coinxt` | `CoinXT` | MIT, © 2026 Seth Morrow | trezor-crypto: MIT, © Tomas Dzetkulic and Pavol Rusnak (`address.c` also © Daira Hopwood, `hasher.c` © Saleem Rashid). libsecp256k1: MIT, © Pieter Wuille. SHA-2 (`sha2.c`): BSD 3-clause, © Aaron D. Gifford and Pavol Rusnak, whose notice must be reproduced with the binaries. SHA-3/Keccak from RHash: MIT. RIPEMD-160: public domain. BLAKE-256 and BLAKE2b: CC0 1.0 (BLAKE-256's header: BSD 3-clause, © The Monero Project). Groestl: MIT, © Projet RNRT SAPHIR. The member's `THIRD-PARTY-LICENSES.md` maps every vendored file to its licence and copyright holder. | `LICENSE`, `THIRD-PARTY-LICENSES.md`, `trezor-crypto-LICENSE` (trezor-crypto's MIT text, from the member's `native/vendor/LICENSE`, which its own licence files only point to), `trezor-crypto-address-NOTICE.txt` and `trezor-crypto-hasher-NOTICE.txt` (the notices from the headers of `native/vendor/address.c` and `hasher.c`) |
| `onionxt`, `onion-httpd` | `OnionXT` | MIT, © 2026 Seth Morrow | none (LiveCode Script only) | `LICENSE` |
| `nostrxt`, `nostr-relay` | `NostrXT` | MIT, © 2026 Seth Morrow | none (LiveCode Script only) | `LICENSE` |
| `org.openxtalk.library.curl`, `curlHelpers`, `tsNetCompat`, `liburlHttp` | `xtalk-suite` (`curlxt/`) | MIT, © 2026 Seth Morrow | libcurl 8.22.0: the curl licence (MIT-style), © Daniel Stenberg and many contributors; two of its files: ISC-style, © Internet Software Consortium. libssh2 1.11.1: BSD 3-clause, © Sara Golemon and others. OpenSSL 3.5.9, statically linked into the macOS, the Android and the Linux x86-64 and arm64 libraries: Apache License 2.0; the Linux x86 library uses the system's OpenSSL (`libssl.so.3`) and the Windows libraries Windows' own Schannel instead. The Windows libraries link the Visual C++ runtime statically. | `LICENSE`, `THIRD-PARTY-LICENSES.md` (libcurl's and libssh2's texts), `OpenSSL-LICENSE.txt` |
| `org.openxtalk.library.boxthreed`, `box3dxt-kit` | `xtalk-suite` (`box3dxt/`) | MIT, © 2026 Seth Morrow | Box3D (a pinned commit, before its first release): MIT, © 2026 Erin Catto, with three small libraries it carries, all MIT: qsort (© Alexey Tourbin), rapidhash (© Nicolas De Carli) and Verstable (© Jackson L. Allan). The Windows libraries link the Visual C++ runtime statically. | `LICENSE` (with the notices of all four) |
| `org.openxtalk.library.audioxt` | `xtalk-suite` (`audioxt/`) | MIT, © 2026 Seth Morrow | miniaudio 0.11.26, compiled into each library with its WAV, FLAC and MP3 decoders (dr_wav, dr_flac and dr_mp3): public domain (Unlicense) or MIT No Attribution, at the user's choice, © 2026 David Reid. The Windows libraries link the Visual C++ runtime statically. | `LICENSE` (with miniaudio's notice) |
| `org.openxtalk.library.xlsxt` | `xtalk-suite` (`xlsxt/`) | MIT, © 2026 Seth Morrow | libxlsxwriter 1.2.4: BSD 2-clause, © 2014-2026 John McNamara; the code it carries has its own terms, given in the member's `THIRD-PARTY-LICENSES.md`: `queue.h` and `tree.h` from FreeBSD (BSD), tmpfileplus (Mozilla Public License 2.0, © David Ireland, unmodified; its source is in libxlsxwriter's repository under `third_party/tmpfileplus`) and Alexander Peslyak's MD5 (public domain). zlib 1.4 with its minizip: the zlib licence, © Jean-loup Gailly and Mark Adler, minizip © Gilles Vollant and others; the PCG32 random numbers inside minizip: Apache License 2.0, © M.E. O'Neill. Expat 2.10.0: MIT, © Thai Open Source Software Center, Clark Cooper and the Expat maintainers. The same code is linked into the web engine. | `LICENSE`, `THIRD-PARTY-LICENSES.md` (the texts of all of them) |
| `org.openxtalk.library.gamepadxt` | `xtalk-suite` (`gamepadxt/`) | MIT, © 2026 Seth Morrow | SDL 3.4.20 (its joystick, gamepad and haptic parts, statically linked): the zlib licence, © 1997-2026 Sam Lantinga. The HIDAPI that SDL carries, compiled in to read controllers directly: BSD-style, © 2010 Alan Ott, Signal 11 Software. The yuv2rgb that SDL carries, linked in with its picture code: BSD 3-clause, © 2016 Adrien Descamps. The Windows libraries link the Visual C++ runtime statically. The web engine links SDL's gamepad layer too. | `LICENSE` (with SDL's, HIDAPI's and yuv2rgb's notices) |
| `org.openxtalk.library.webpxt` | `xtalk-suite` (`webpxt/`) | MIT, © 2026 Seth Morrow | libwebp 1.6.0: BSD 3-clause, © 2010 Google Inc. The Windows libraries link the Visual C++ runtime statically. | `LICENSE` (with libwebp's notice) |
| `org.openxtalk.library.barcodext` | `xtalk-suite` (`barcodext/`) | MIT, © 2026 Seth Morrow | zxing-cpp 3.1.1: Apache License 2.0, © ZXing authors, Nu-book Inc. and Axel Waggershauser. The Zint backend its writer is built on: BSD 3-clause, © Robin Stuart and others. Two fonts inside that backend, for the text under a barcode: a subset of Arimo (Apache License 2.0, © 2013 Steve Matteson) and a subset of OCR-B (© Matthew Skala and Norbert Schwarz, released without limitation). The Windows libraries link the Visual C++ runtime statically. | `LICENSE` (with every notice above) |
| `org.openxtalk.library.renderthreed` | `xtalk-suite` (`render3dxt/`) | MIT, © 2026 Seth Morrow | stb_image 2.34 (the picture reader, built with its PNG, JPEG, BMP and TGA decoders): MIT, © Sean Barrett; offered as MIT or public domain, taken as MIT. fast_obj 1.3 (the OBJ reader): MIT, © 2018 thisistherk and Richard Knight. Both are compiled into the library from pinned commits. The Windows libraries link the Visual C++ runtime statically. | `LICENSE` (with the notices of stb_image and fast_obj) |
| `org.openxtalk.library.midi` | `xtalk-suite` (`midixt/`) | MIT, © 2026 Seth Morrow Software and the ShowControl contributors | RtMidi 6.0.0: MIT, © 2003-2023 Gary P. Scavone. The Windows libraries link the Visual C++ runtime statically, and the Linux libraries the GNU C++ runtime (under its GCC Runtime Library Exception); on Linux they use the system's ALSA library, which is not shipped. The web engine's copy has none of RtMidi's code: there the same shim works over the browser's Web MIDI. | `LICENSE`, `THIRD-PARTY-LICENSES.md` (with RtMidi's notice) |
| `mailxt` | `xtalk-suite` (`mailxt/`) | MIT, © 2026 the xTalk suite contributors | none (LiveCode Script only) | `LICENSE` |
| `org.openxtalk.library.duckdbxt` | `xtalk-suite` (`duckdbxt/`) | MIT, © 2026 Seth Morrow | DuckDB 1.5.6, with its core functions, Parquet and JSON extensions compiled in: MIT, © 2018-2025 Stichting DuckDB Foundation. The libraries DuckDB bundles in its `third_party/` folder (among them Brotli, fmt, RE2, Snappy, zstd, LZ4, miniz, mbedTLS, Thrift and utf8proc, each under its own terms) are listed with their full texts in the member's `THIRD-PARTY-LICENSES.md`. The Windows libraries link the Visual C++ runtime statically. | `LICENSE`, `THIRD-PARTY-LICENSES.md` (the texts of all of them) |
| `org.openxtalk.library.mssqlxt` | `xtalk-suite` (`mssqlxt/`) | MIT, © 2026 Seth Morrow (the `mssqlxt` library, which contains no third-party code) | FreeTDS 1.5.9's DB-Library, shipped beside it as a library of its own (`freetds`), never linked into `mssqlxt`: GNU LGPL 2.0 or later, © 1998-2025 Brian Bruns, James K. Lowden, Frediano Ziglio and the FreeTDS authors, built unmodified from its `v1.5.9` commit (the member's `THIRD-PARTY-LICENSES.md` says where its source and the build change are). Inside the `freetds` library: OpenSSL 3 (3.6.5 on Windows, 3.5.9 elsewhere; the Linux x86 library uses the system's), Apache License 2.0; on Windows win-iconv 0.0.11 by Yukihiro Nakadaira (public domain); on Android GNU libiconv 1.18 (GNU LGPL 2.1 or later, © 1999-2024 Free Software Foundation, Inc.), linked statically and built unchanged. | `LICENSE`, `THIRD-PARTY-LICENSES.md` (both LGPLs in full), `OpenSSL-LICENSE.txt` |
| `org.openxtalk.library.ocrxt` | `xtalk-suite` (`ocrxt/`) | MIT, © 2026 Seth Morrow | Tesseract 5.5.5: Apache License 2.0, © Google and the Tesseract contributors. Leptonica 1.87.0: BSD 2-clause, © 2001-2020 Leptonica. libjpeg-turbo 3.1.4.1 (IJG licence and BSD 3-clause), libpng 1.6.59 (the libpng licence), zlib 1.4 (the zlib licence) and, on Android, cpu_features 0.11.0 (Apache License 2.0). No language data is in the library or the package: a stack downloads the files it needs, which carry their own licence (Apache License 2.0). | `LICENSE`, `THIRD-PARTY-LICENSES.md` (the texts of all of them) |
| `org.openxtalk.library.pdfxt` | `xtalk-suite` (`pdfxt/`) | MIT, © 2026 Seth Morrow (the `pdfxt` library, which contains no third-party code) | PDFium 160.0.8165.0, shipped beside it as a library of its own (`pdfium`), prebuilt and unchanged from the release `chromium/8165` of [pdfium-binaries](https://github.com/bblanchon/pdfium-binaries) (built without V8 and without XFA; the packaging is MIT, © Benoit Blanchon): BSD 3-clause, © 2014 The PDFium Authors, with parts under the Apache License 2.0. Inside that library, each under its own terms: Abseil, AGG 2.3, dragonbox, fast_float, FreeType (the FreeType Project licence), HarfBuzz, Highway, ICU, Little CMS, libjpeg-turbo, libpng, libyuv, LLVM's libc, OpenJPEG, simdutf, zlib and the Brotli decoder and, on Android, Catapult, cpu_features and LLVM's libunwind. The member's `THIRD-PARTY-LICENSES.md` has the full text of each. The Windows libraries link the Visual C++ runtime statically. | `LICENSE`, `THIRD-PARTY-LICENSES.md` (the texts of all of them) |
| `docxt` | `xtalk-suite` (`docxt/`) | MIT, © 2026 Seth Morrow Software | none (LiveCode Script only) | `LICENSE` |
| `org.openxtalk.library.spellxt` | `xtalk-suite` (`spellxt/`) | MIT, © 2026 the xTalk Suite contributors | Hunspell 1.7.6 (commit `15faca15532b34db3106d50f162e5edc2503d6d6`): offered under the Mozilla Public License 1.1, the GNU GPL 2.0 or later, or the GNU LGPL 2.1 or later, and taken here under the GPL; © László Németh and the Hunspell contributors, with parts © Kevin Hendricks and others. Tables made from the Unicode Character Database 15.1.0: the Unicode License, © Unicode, Inc. No dictionary is in the library or the package: a stack downloads the ones it needs, each with a licence of its own, which the member's catalog names. The Windows libraries link the Visual C++ runtime statically. | `LICENSE`, `THIRD-PARTY-LICENSES.md` (the texts of all of them) |
| `org.openxtalk.library.aixt` | `xtalk-suite` (`aixt/`) | MIT, © 2026 Seth Morrow | llama.cpp b12868, with its ggml, and whisper.cpp 1.9.6: MIT, © 2023-2026 The ggml authors, with four parts from other projects, also MIT: llamafile's matrix multiplication (© 2024 Mozilla Foundation), YaRN (© 2023 Jeffrey Quesnelle and Bowen Peng), ggllm.cpp's tokenizer (© 2023 cmp-nct) and a function of Arm's optimized routines (© 1999-2022 Arm Limited). miniaudio: public domain (Unlicense) or MIT No Attribution, at the user's choice, © 2026 David Reid. Tables made from the Unicode Character Database: the Unicode License, © Unicode, Inc. No model is in the library or the package: a stack names a model file, which has a licence of its own. The Windows libraries link the Visual C++ runtime statically. | `LICENSE` (with every notice above) |
| `org.openxtalk.library.jsxt` | `xtalk-suite` (`jsxt/`) | MIT, © 2026 Seth Morrow | QuickJS-ng 0.18.0: MIT, © Fabrice Bellard, Charlie Gordon, Ben Noordhuis, Saúl Ibarra Corretgé and others, its atomics header © Marcin Kolny. Tables made from the Unicode Character Database: the Unicode License, © Unicode, Inc. The Windows libraries link the Visual C++ runtime statically. | `LICENSE` (with every notice above) |
| `org.openxtalk.library.camxt` | `xtalk-suite` (`camxt/`) | MIT, © 2026 Seth Morrow | openpnp-capture 0.0.30: MIT, © 2017 Jason von Nieda and Niels Moseley. In the Linux libraries also libjpeg-turbo 3.1.4.1: the IJG licence and BSD 3-clause. The Windows libraries link the Visual C++ runtime statically. | `LICENSE`, `THIRD-PARTY-LICENSES.md` (the texts of both) |
| `org.openxtalk.library.serialxt` | `xtalk-suite` (`serialxt/`) | MIT, © 2026 Seth Morrow | no third-party code. The Windows libraries link the Visual C++ runtime statically. | `LICENSE` |
| `org.openxtalk.library.gpioxt` | `xtalk-suite` (`gpioxt/`) | MIT, © 2026 Seth Morrow | lg 0.2.2's lgpio, by joan2937, in the Linux libraries only: public domain. The others hold the member's own simulator alone. The Windows libraries link the Visual C++ runtime statically. | `LICENSE` (with lg's dedication) |
| `mqttxt` | `xtalk-suite` (`mqttxt/`) | MIT, © 2026 the xTalk suite contributors | none (LiveCode Script only) | `LICENSE` |
| `org.openxtalk.library.lanxt` | `xtalk-suite` (`lanxt/`) | MIT, © 2026 Seth Morrow | mdns 1.4.3, by Mattias Jansson: public domain. The Windows libraries link the Visual C++ runtime statically. | `LICENSE` (with its dedication) |
| `org.openxtalk.library.osc` | `xtalk-suite` (`oscxt/`) | MIT, © 2026 Seth Morrow Software and the ShowControl contributors | tinyosc: ISC, © 2015 Martin Roth. The Windows libraries link the Visual C++ runtime statically. | `LICENSE`, `THIRD-PARTY-LICENSES.md` (with tinyosc's notice) |
| `org.openxtalk.library.artnet` | `xtalk-suite` (`artnetxt/`) | MIT, © 2026 Seth Morrow Software and the ShowControl contributors | none (LiveCode Builder only). Art-Net™ is designed by and © Artistic Licence Holdings Ltd. | `LICENSE` |

Notes:

- **OpenSSL 3.** `torrentxt`, `datachannelxt`, `curlxt` and mssqlxt's
  `freetds` link OpenSSL 3 statically, except where the table says that
  they use the system's: OpenSSL is Copyright © 1998-2026 The OpenSSL
  Project Authors and © 1995-1998 Eric A. Young and Tim J. Hudson, and is
  licensed under the Apache License 2.0, which asks for a copy of the
  licence to go with the binaries. That copy is `OpenSSL-LICENSE.txt` in
  the `licenses/` folders of the four members' extensions: OpenSSL's own
  `LICENSE.txt`, unchanged. OpenSSL 3 has no `NOTICE` file. These copies
  are separate from the OpenSSL 3.5.9 inside `revsecurity.dll`
  ([Prebuilt libraries](#prebuilt-libraries)).
- **MPL 2.0 source.** The source of libdatachannel and libjuice is at
  [paullouisageneau/libdatachannel](https://github.com/paullouisageneau/libdatachannel)
  and [paullouisageneau/libjuice](https://github.com/paullouisageneau/libjuice).
  dataChannelXT's `CMakeLists.txt` at the pinned commit gives the exact
  versions it builds, and TorrentXT's `THIRD-PARTY-LICENSES.md` the ones
  inside its Windows libraries.
- **Hunspell's source.** The Hunspell inside `spellxt` is unchanged, from
  [hunspell/hunspell](https://github.com/hunspell/hunspell) at the commit
  the table gives. Of its three licences the GNU GPL is the one that goes
  together with OXT-Beyond and with an app made with it.
- **The Microsoft Visual C++ runtime.** No extension brings it as DLLs.
  The Windows libraries link it statically or, like CoinXT's MinGW
  build, use Windows' own `msvcrt.dll`, and packaging refuses a library
  that needs a DLL Windows does not have. Up to 0.2.10 `enetxt.dll` and
  `box2dxt.dll` needed it, and the Windows packages held Microsoft's
  `msvcp140.dll`, `vcruntime140.dll` and `vcruntime140_1.dll` next to
  them. Those are neither a part of Windows nor open source, so they
  could not go with a program that is under the GPL.
- **Standalones.** When a standalone includes one of these extensions,
  the standalone builder copies its native libraries into the
  standalone, but not its `licenses/` folder. Include those licence files
  with your application.
- **The web engines.** A browser opens no native library, so the
  `wasm32-emscripten` builds of thirteen members (`web_libraries` in
  `tools/oxt/xtalk-extensions.json`: SodiumXT, Box2Dxt, CoinXT,
  DataChannelXT, box3dxt, render3dxt, audioxt, xlsxt, gamepadxt, webpxt,
  barcodext, midixt and spellxt; see "The xTalk Suite's libraries in the web IDE"
  in [BUILDING.md](BUILDING.md)) are linked into both of OXT-Beyond's web
  engines: the web IDE's (`development-community-<version>.wasm`, in the
  web IDE's zip) and the web standalone engine
  (`standalone-community-<version>.wasm`, in every package's web runtime;
  see [The web runtime](#the-web-runtime)), which the Stack Player and
  every HTML5 standalone that includes an extension using them get. Each
  carries the components the table names for it, except that
  DataChannelXT's and midixt's web builds are their own code alone, over
  the browser's WebRTC and Web MIDI (no libdatachannel, libjuice, usrsctp,
  plog, OpenSSL or RtMidi), and gamepadxt's is SDL's gamepad layer over
  the browser's Gamepad API, without HIDAPI. The web runtime's `lean/`
  folder has the same standalone engine without any of them, which the
  builder gives an HTML5 standalone that uses none. Their licence texts
  are the same extensions' `licenses/` folders, in `Extensions/` of every
  package and in the web IDE's `ide.zip`; include them with an HTML5
  standalone that gets the engine with the libraries.

### xTalk Suite demos

Four apps of the xTalk Suite (No Cloud Quick Share, Torrent Client, Box2D
Platformer and Texas Hold'em) were installed in
`ide/Resources/Examples/xTalk Suite/` from 0.2.7-rc.5 to 0.2.7-rc.6.11,
MIT, © 2026 Seth Morrow, with Kenney's CC0 pictures and sounds. They are
no longer installed: the suite, where they are made, has them and their
notices.

## Standalone runtimes for other platforms

Every package carries standalone runtimes for the other platforms that
the IDE's standalone builder targets, so that it can build standalones
for them and not only for its own platform. They come from one release
asset of this repository, `oxt-runtimes-<version>.zip` (release tag
`runtimes-<version>`), named with its SHA-256 in
[`tools/oxt/external-assets.json`](tools/oxt/external-assets.json). The
"Runtimes asset" workflow made it with
[`tools/oxt/make_runtimes_asset.py`](tools/oxt/make_runtimes_asset.py)
`--builds` from the outputs of this repository's CI builds of one
commit, and so is the Android runtime's Java layer (`Runtime/Android/Classes`). It
also carries OXT-Beyond's own Android engine, built here as a whole runtime
of its own (`Runtime/Android/Beyond`); the rest of the Android runtime, the
engines the builder uses for a stack that does not ask for that one, is not
built here. Its `PROVENANCE.md`,
installed as `PROVENANCE-oxt-runtimes-<version>.md` at the root of the
program folder, names that commit and the CI runs and lists every file
with its size, SHA-256 and the build it comes from. Each package leaves
out what its own build makes: the Windows and Linux packages their own
x86-64 runtime and the time zone library's code for it, and the Linux
and macOS packages the zoneinfo data (the asset's `exclude`).

| Where it ends up | What it is |
| --- | --- |
| `Runtime/Windows/x86-32/`, and `Runtime/Windows/x86-64/` in the macOS and Linux packages | Windows standalone engines, `revsecurity.dll` and `revpdfprinter.dll`, the externals, the database drivers and CEF, built from this repository by the Windows workflow's 32-bit and 64-bit jobs: the same components as the Windows package's own files (see [Prebuilt libraries](#prebuilt-libraries) and [Libraries built from `thirdparty/`](#libraries-built-from-thirdparty)). |
| `Runtime/Linux/x86-64/` in the Windows and macOS packages, and `Runtime/Linux/x86-32/` | Linux standalone engines, support libraries, externals and database drivers, built from this repository by the Linux workflow (x86-64 in its Ubuntu 20.04 container, x86 in its Debian 11 i386 container), with CEF in the x86-64 runtime only: the same components as the Linux package's own files (see [The Linux x86-64 package](#the-linux-x86-64-package)). There are no shared libraries of other projects in them: a Linux standalone uses the system's. |
| `Extensions/com.livecode.library.timezone/code/<platform>/` and `.../resources/` | The time zone library's native code for Windows x86-32 and x86-64 and Linux x86-32 and x86-64, built from this repository, and its zoneinfo data, compiled by the Linux x86-64 build; the Android code (next row) is 1.15's. |
| `Runtime/Android/Classes` | The Android runtime's Java layer, built by the "Runtimes asset" workflow from this repository's `engine/src/java` at the asset's commit, in place of 1.15's. |
| `Runtime/Android/Beyond/` | OXT-Beyond's own Android engine, a runtime of its own that the builder uses only for a stack whose `"android,engine"` setting is `"beyond"` (from 0.2.8 the Standalone Settings store that for a stack set up for Android for the first time): the standalone engines and the externals (`RevDb`, `DbSqlite`, `DbMysql`, `RevXml`, `RevZip`, `RevSecurity`, `RevPdfPrinter`) for four ABIs, its Java layer, manifest and the files beside them, built from this repository at the asset's commit with a current NDK by the "Android engine" workflow (see [BUILDING.md](BUILDING.md#15-building-the-android-engine)). Its libraries hold OpenSSL, ICU and the libraries of `thirdparty/`, built for Android from this repository: the components of [Libraries built from `thirdparty/`](#libraries-built-from-thirdparty) and the sections above. |
| the rest of `Runtime/Android/` and `Extensions/com.livecode.library.timezone/code/*-android/` | Carried over unchanged from the earlier asset `oxt-runtimes-1.15`, which holds OpenXTalk Lite 1.15's files: Android standalone engines for four ABIs (version string 9.6.3-rc-3) and support files, of which 31 of these 37 are identical to LiveCode's 9.6.3 installer and the others are as Tom Perry shipped them. That asset's provenance is installed as `PROVENANCE-oxt-runtimes-1.15.md`. |

Licences and corresponding source:

- **Built from this repository** (all but the Android files, the
  Java layer `Classes` and the `Beyond` runtime included): as the
  packages' own files of those platforms: GPLv3 with the exception in
  [LICENSE-EXCEPTION.md](LICENSE-EXCEPTION.md) for OXT-Beyond's code, and
  the third-party components of the sections above (OpenSSL, curl, ICU,
  the libraries of `thirdparty/`, CEF). Source: this repository at the
  commit that `PROVENANCE-oxt-runtimes-<version>.md` names.
- **Android files identical to LiveCode Community 9.6.3**: GPLv3.
  Source: [livecode/livecode](https://github.com/livecode/livecode), tag
  [`9.6.3`](https://github.com/livecode/livecode/tree/9.6.3). This
  repository's history contains the upstream commits up to that tag.
- **The other Android files** (the engines that report `9.6.3-rc-3`,
  `Manifest.xml` and the arm64 `DbMysql`): GPLv3. They are as
  Tom Perry shipped them in OpenXTalk Lite; how the engines and `DbMysql`
  were built is not recorded. They may be LiveCode builds (source: tag
  [`9.6.3-rc-3`](https://github.com/livecode/livecode/tree/9.6.3-rc-3)
  or [`9.6.3`](https://github.com/livecode/livecode/tree/9.6.3)) or
  builds of OpenXTalk Lite's source, which is unchanged in
  [OpenXTalk-Lite-1.15](https://github.com/SethMorrowSoftware/OpenXTalk-Lite-1.15),
  at the tags
  [`tom-perry-1.15`](https://github.com/SethMorrowSoftware/OpenXTalk-Lite-1.15/tree/tom-perry-1.15)
  (Windows) and
  [`tom-perry-1.15-macos`](https://github.com/SethMorrowSoftware/OpenXTalk-Lite-1.15/tree/tom-perry-1.15-macos).
  `Manifest.xml` is `engine/rsrc/android-manifest.xml` of the second.
- **IANA time zone data** (`resources/zoneinfo`): public domain; the
  source is in `extensions/libraries/timezone/tz/`.

The asset holds no standalone runtimes for macOS or iOS, and nothing
from `Ext/`. The macOS standalone runtimes are this repository's, in
the macOS package only (see [The macOS app](#the-macos-app)). Until
0.2.1-rc.2 the packages took the asset `oxt-runtimes-1.15` instead:
OpenXTalk Lite 1.15's runtimes, unchanged (LiveCode 9.6.3 builds for
32-bit Windows, and Linux runtimes with shared libraries of other
projects in their `lib/`), which had no Windows x86-64 runtime.

## The web runtime

Every package also carries the web runtime, from which the IDE makes
HTML5 standalones, in `Runtime/Emscripten/js/` (in the macOS app,
`Contents/Tools/Runtime/Emscripten/js/`). Every HTML5 standalone
contains its engine and its two fonts, and one built with the desktop
fonts those as well. It is built from this repository, in
the Ubuntu 22.04 container of `.github/workflows/web.yml`, with
Emscripten 6.0.12 (the version in `config/emscripten-version`); every
platform's package has the same files.

| Where it ends up | What it is | Licence |
| --- | --- | --- |
| `standalone-community-<version>.wasm` and `.js` | The web engine, built from this repository, with revXML, revZip, revDB, revDB's SQLite driver and revSpeech linked into it, and these libraries built for the web: zlib, libpng, giflib, libjpeg, PCRE2, Skia, libffi, libxml2, libxslt, libzip, SQLite and sqlitedataset (see [Libraries built from `thirdparty/`](#libraries-built-from-thirdparty)), OpenSSL 3.5.9 and ICU 78.3 (see [Prebuilt libraries](#prebuilt-libraries)), and FreeType 2.14.3 and HarfBuzz 15.2.0 from `thirdparty/`, which draw its text | GPLv3 with the permission in [LICENSE-EXCEPTION.md](LICENSE-EXCEPTION.md); the libraries as listed in those sections; FreeType: the FreeType License or GPLv2, at your choice ([`thirdparty/libfreetype/docs/`](thirdparty/libfreetype/docs/)); HarfBuzz: the "Old MIT" licence ([`thirdparty/libharfbuzz/COPYING`](thirdparty/libharfbuzz/COPYING)) |
| the same two files | From 0.2.7-rc.6.8, the xTalk Suite's web libraries, linked into the same engine (`engine/src/em-xtalk-web.cpp`): the `wasm32-emscripten` builds of the members in `web_libraries` of [`tools/oxt/xtalk-extensions.json`](tools/oxt/xtalk-extensions.json) (SodiumXT, Box2Dxt, CoinXT, DataChannelXT, box3dxt, render3dxt, audioxt, xlsxt, gamepadxt, webpxt, barcodext, midixt and spellxt), each with its own code and the components that [xTalk Suite extensions](#xtalk-suite-extensions) lists for its native libraries, among them libsodium, trezor-crypto (with RHash's SHA-3), libsecp256k1 and SHA-2 by Aaron D. Gifford, Box2D, Box3D, miniaudio (with dr_wav, dr_flac and dr_mp3), libxlsxwriter with zlib 1.4 and Expat, SDL 3's gamepad layer (without HIDAPI), libwebp, zxing-cpp with its Zint backend and fonts, stb_image, fast_obj and Hunspell (taken under the GPL); DataChannelXT's and midixt's web builds hold only their own code (over the browser's WebRTC and Web MIDI). The Stack Player has this engine, and so does an HTML5 standalone that includes one of those extensions or a script library that calls them (or an LCB module that binds to one of the libraries), or whose `emscripten,xtalklibraries` setting is `always` | each as in [xTalk Suite extensions](#xtalk-suite-extensions); the texts are in the `licenses/` folders of those thirteen extensions. The engine holds all thirteen libraries whichever of them a standalone includes, and the builder copies none of those folders: include all thirteen with a standalone that gets this engine |
| the same two files | Emscripten's runtime: the JavaScript that Emscripten writes around the engine, and the system libraries that it links into it (its C library, based on musl; libc++ and libc++abi; compiler-rt; dlmalloc) | Emscripten: MIT or the University of Illinois/NCSA Open Source License, at your choice ([upstream](https://github.com/emscripten-core/emscripten/blob/6.0.12/LICENSE)); musl: MIT; libc++, libc++abi and compiler-rt: Apache License 2.0 with LLVM Exceptions; dlmalloc: public domain |
| `lean/standalone-community-<version>.wasm`, `.js` and `.html` | From 0.2.7-rc.6.9, the same engine, Emscripten runtime and page without the xTalk Suite's libraries, which the builder gives every other HTML5 standalone (`getEngineFiles` in `ide-support/revsaveasemscriptenstandalone.livecodescript`) | as the web engine and Emscripten's runtime above, without the xTalk Suite's libraries; the page: GPLv3 |
| `standalone-community-<version>.html`, `emscripten-startup-template.livecodescript` | A standalone's page and the template of its startup script, from `engine/rsrc/` | GPLv3 |
| `emscripten-standalone-template/boot/standalone/DroidSansCombined.ttf` and `DroidSansCombined-Bold.ttf` | The two fonts that HTML5 standalones draw text with, plain and bold, made by [`tools/oxt/build_web_fonts.py`](tools/oxt/build_web_fonts.py) (from 0.2.7-rc.1; before, one file that came with LiveCode's HTML5 standalones, with no bold, whose licence field held Ascender Corporation's commercial licence): Droid Sans and Droid Sans Bold (builds 113 and 112, "Digitized data copyright © 2007, Google Corporation") and Droid Sans Fallback 2.55b from the Android Open Source Project, with about 400 symbols that the old file also drew (arrows, box drawing, circled numbers, maths) from DejaVu Sans 2.37 and Noto Sans CJK SC (2.004), each source taken from an Ubuntu 24.04 package and pinned by its SHA-256 in the script | The SIL Open Font License 1.1 ([text](https://openfontlicense.org/open-font-license-official-text/)), which Noto Sans CJK's glyphs bring to the files as a whole; the parts from Droid Sans and Droid Sans Fallback are also under the Apache License 2.0, which their files state ("Licensed under the Apache License, Version 2.0"), and DejaVu Sans' under the Bitstream Vera Fonts licence (DejaVu's changes are in the public domain). The licence field of each file says so. "Droid" is a trademark of Google. |
| `emscripten-desktop-fonts/` (`Arimo-*.ttf`, `Tinos-*.ttf` and `Cousine-*.ttf`, plain, bold, italic and bold italic) | The desktop fonts that an HTML5 standalone gets when its Web pane's **Fonts** setting is **Desktop fonts** (from 0.2.8), and the Stack Player: Google's Croscore fonts Arimo, Tinos and Cousine ("Copyright 2010 Google Inc. All Rights Reserved."), from Ubuntu 24.04's `fonts-croscore` package (version 20201225-2), subset to Latin, Greek, Cyrillic and common symbols, without hinting, by [`tools/oxt/build_web_desktop_fonts.py`](tools/oxt/build_web_desktop_fonts.py), which pins each source by its SHA-256. The fonts declare no Reserved Font Name, so the subsets keep their names | The SIL Open Font License 1.1 ([text](https://openfontlicense.org/open-font-license-official-text/)), which the licence field of each file states. "Arimo", "Tinos" and "Cousine" are trademarks of Google Inc. |

## The macOS app

`OXT-Beyond-<version>-mac-universal.dmg` and `-mac-universal.zip` hold
`OXT-Beyond.app`: the engine in `Contents/MacOS`, and in
`Contents/Tools` everything that the Windows program folder holds at its
root (the IDE, externals, toolchain, extensions and runtimes).
`-mac-universal-binaries.tar.xz` holds the build output (`Release/`,
like the Windows binaries zip) without the build's own tools
(`gentle-target`, `reflex-target`, `perfect-target`, the lc-compile
bootstrap stages, `zic`, `lcidlc`; see [GENTLE](#gentle)), and
`-mac-universal-symbols.zip` its `.dSYM` debug symbols (not those of the
build's own tools). Every program file below is built from this
repository twice, for Apple Silicon (arm64) and Intel (x86_64), and the
two are joined into one file with `lipo`. This list was made from the
files the macOS packaging stages. What is not mentioned is as on
Windows: the IDE, the xTalk Suite extensions (whose macOS libraries
are the `code/universal-mac/*.dylib` files; see
[xTalk Suite extensions](#xtalk-suite-extensions)) and the runtimes
asset.

| Where it ends up (in `OXT-Beyond.app`) | What it is | Licence |
| --- | --- | --- |
| `Contents/MacOS/OXT-Beyond`, `revsecurity.dylib`, `revpdfprinter.bundle`; `Contents/Tools/Externals/` (`revxml`, `revzip`, `revdb`, `revbrowser`, `revspeech`, `revandroid` and the `Database Drivers`, as `.bundle` folders); `Contents/Tools/Toolchain/` (`lc-compile`, `lc-run`, `lc-compile-ffi-java`) | the engine, externals and toolchain | GPLv3 (and LiveCode Ltd's permission, see [LICENSE-EXCEPTION.md](LICENSE-EXCEPTION.md) and the note on OpenSSL below). They statically link the libraries listed under [Prebuilt libraries](#prebuilt-libraries) (OpenSSL 3.5.9 and ICU 78.3, built from source by the macOS workflow; there is no CEF on macOS, where revBrowser and the browser widget use the system's WebKit) and under [Libraries built from `thirdparty/`](#libraries-built-from-thirdparty), plus iODBC (next row). The GENTLE-generated parser is in `lc-compile` and `lc-compile-ffi-java`, as on Windows (see [GENTLE](#gentle)). |
| the `dbodbc.bundle` database driver (in `Externals/Database Drivers/` and in each runtime's) | iODBC 3.52.16, statically linked (the Windows driver uses the system's `odbc32.dll` instead) | dual-licensed: LGPL version 2 or the BSD licence, at your choice; [`thirdparty/libiodbc/docs/LICENSE`](thirdparty/libiodbc/docs/LICENSE), [`LICENSE.LGPL`](thirdparty/libiodbc/docs/LICENSE.LGPL), [`LICENSE.BSD`](thirdparty/libiodbc/docs/LICENSE.BSD) |
| `Contents/Tools/Runtime/Mac OS X/x86-64/Standalone.app`, `x64-ARM64/Standalone-blank.app` and `x86-32/Standalone.app` (with `Support/` and `Externals/`, and `arm64/Externals/`) | the macOS standalone engine (`Standalone-Community.app` of the same build), under the folder names the IDE's standalone builder uses; it becomes part of every Mac standalone | GPLv3, with the same statically linked libraries as the engine |
| `Contents/Tools/Extensions/com.livecode.library.timezone/code/universal-mac-macosx/tz.dylib` and `.../resources/zoneinfo` | the time zone library's native code and the IANA time zone data, built here (the runtimes asset's copies are left out) | see [Third-party code inside LiveCode's own sources](#third-party-code-inside-livecodes-own-sources) (IANA tz: public domain, some files BSD 3-clause) |
| `Contents/Resources/OXT-Beyond.icns` | the OXT-Beyond icon, made from the images in `Installer/oxt-beyond/branding/png/` by [`tools/oxt/icns.py`](tools/oxt/icns.py) | see [The OXT-Beyond icon](#the-oxt-beyond-icon) |
| `Contents/Resources/LiveCode.icns`, `LiveCodeDoc.icns` (the icon of LiveCode's own document types), `terminology.sdef`, `LiveCode-Community.rsrc`, the `*.lproj/Localisation.strings`; `Standalone.icns` and `StandaloneDoc.icns` in each runtime (the default icons of Mac standalones) | LiveCode Community's resources from `engine/rsrc/` | GPLv3, as part of LiveCode Community. The LiveCode name and logo are LiveCode Ltd's trademarks (see the README's "Trademarks"). |
| `Contents/Info.plist` | generated by `tools/oxt/package.py` from LiveCode's `engine/rsrc/LiveCode-Info.plist` | part of OXT-Beyond (GPLv3) |
| the build output's `server-community` (in the binaries tar.xz, and as `oxt-beyond-server` and `livecode-community-server` in `-mac-universal-server.zip`) | LiveCode Server | GPLv3, statically linking OpenSSL as on Windows; on macOS it uses the system's libcurl (`prebuilt/libcurl.gyp`) instead of libcurl 8.22.0 |

The macOS system frameworks and libraries that this code uses (AppKit,
WebKit, libc++, libcups and the rest) are part of macOS and are not
shipped. The app, every bundle and every Mach-O file of macOS code in it
are signed ad hoc (no Apple Developer ID); the signatures are made in CI
and contain no third-party material.

**OpenSSL on macOS.** `revsecurity.dylib` (which the engine, the
standalones and the database drivers use for SSL and encryption) and the
server engine statically link OpenSSL 3.5.9 on macOS, as they do on
Windows and Linux. OpenSSL 3 is under the Apache License 2.0, which the
Free Software Foundation considers compatible with the GPLv3, so this
combination needs no additional permission. (LiveCode Ltd's permission
in [LICENSE-EXCEPTION.md](LICENSE-EXCEPTION.md) describes the feature
"on Windows and Linux"; whether it covered the macOS packages of
0.2.1-rc.2 and earlier, which linked OpenSSL 1.1.1w, has not been
reviewed: see [Still to review](#still-to-review).)

## The Linux x86-64 package

`OXT-Beyond-<version>-linux-x86_64.tar.xz` holds the same IDE and
licence files as the Windows packages, their xTalk Suite extensions,
the Linux engine, externals and tools built from this repository (in the
Ubuntu 20.04 container of `.github/workflows/build-linux.yml`), and the
parts of the runtimes asset that the Linux build does not replace. What
differs from the Windows packages, file by file (every CEF file is
there twice, in `Externals/CEF/` for the IDE and in
`Runtime/Linux/x86-64/Externals/CEF/` for standalones; the tarball
stores the second copy as a hard link):

| Where it ends up | What it is | Licence |
| --- | --- | --- |
| `OXT-Beyond`, `revpdfprinter.so`, `revsecurity.so`, `Externals/*.so`, `Externals/Database Drivers/*.so`, `Toolchain/lc-compile`, `lc-run`, `lc-compile-ffi-java`, and in `Runtime/Linux/x86-64/` the standalone engine `Standalone` with its own `Support/` and `Externals/` | Built from this repository, with the libraries of [Prebuilt libraries](#prebuilt-libraries) and [Libraries built from `thirdparty/`](#libraries-built-from-thirdparty) as on Windows, except that the engines and revPDFPrinter use the system's FreeType and Fontconfig instead of linking their own, and `dbodbc.so` links iODBC (next row) | GPLv3 with the permission in [LICENSE-EXCEPTION.md](LICENSE-EXCEPTION.md); the third-party parts as listed in those sections |
| `Externals/Database Drivers/dbodbc.so` | iODBC 3.52.16 (`thirdparty/libiodbc`), the ODBC driver manager, statically linked (on Windows the driver uses the system's `odbc32.dll`) | GNU Library General Public License version 2 or the BSD licence, at your choice: [`thirdparty/libiodbc/docs/`](thirdparty/libiodbc/docs/) (`LICENSE`, `LICENSE.LGPL`, `LICENSE.BSD`) |
| `Externals/CEF/libcef.so`, `resources.pak`, `chrome_100_percent.pak`, `chrome_200_percent.pak`, `v8_context_snapshot.bin`, `locales/*.pak` (55 locales) | Chromium Embedded Framework 156.0.26+g8ea0c73 with Chromium 156.0.8078.88 (including V8 and ANGLE): the `linux64_minimal` binary distribution from Spotify's CEF build server (`cef-builds.spotifycdn.com`), taken by `prebuilt/scripts/build-cef.sh`. Left out of the package: `chrome-sandbox` (CEF runs without its sandbox) | CEF: BSD 3-clause; Chromium: BSD 3-clause for its own code, and many components under their own licences (see [Prebuilt libraries](#prebuilt-libraries) and [Still to review](#still-to-review)) |
| `Externals/CEF/icudtl.dat` | ICU data, as bundled with Chromium 156 | Unicode licence (ICU) |
| `Externals/CEF/libvk_swiftshader.so`, `vk_swiftshader_icd.json` | SwiftShader, as bundled with Chromium 156 | Apache License 2.0 |
| `Externals/CEF/libvulkan.so.1` | The Vulkan loader, as bundled with Chromium 156 | Apache License 2.0 |
| `Externals/CEF/revbrowser-cefprocess`, `libbrowser-cefprocess` (at the root, and both at the root of `Runtime/Linux/x86-64/`) | The CEF helper processes of revBrowser and the browser widget, built from this repository (`revbrowser/`, `libbrowser/`) | GPLv3 |
| `Extensions/com.livecode.library.timezone/code/x86_64-linux/tz.so` and `resources/zoneinfo/` | The time zone library and the IANA zoneinfo data, built from this repository (the Windows packages take both from the runtimes asset) | GPLv3; the zoneinfo data is public domain |
| `oxt-beyond`, `install.sh`, `uninstall.sh`, `linux/` | The launcher, the per-user install scripts, the desktop entry, the MIME type definitions and the library list (from `Installer/linux/`), and the OXT-Beyond icon in eight sizes (see [The OXT-Beyond icon](#the-oxt-beyond-icon)) | GPLv3 |

The Linux package's own `Runtime/Linux/x86-64` is its build's; the
runtimes asset adds the other platforms' runtimes, as in the other
packages: `Runtime/Windows/x86-64/`, `Runtime/Windows/x86-32/`,
`Runtime/Linux/x86-32/`, `Runtime/Android/` and the time zone library's
code for those platforms (see
[Standalone runtimes for other platforms](#standalone-runtimes-for-other-platforms)).

The package does not contain the system libraries that the engine and
CEF load: GTK 2, GDK, GLib, Pango, cairo, FreeType, Fontconfig, X11 and
its extensions, NSS, NSPR, ALSA, D-Bus, expat, CUPS, GBM, xkbcommon,
udev and the accessibility libraries (`linux/libraries.txt`, which the
launcher checks). They come
from the user's distribution, under their own licences. Where the table
in [xTalk Suite extensions](#xtalk-suite-extensions) says so, the
extensions' Linux libraries use the system's OpenSSL 3.

## Files OpenXTalk Lite shipped that OXT-Beyond does not

OpenXTalk Lite 1.15 shipped these files. OXT-Beyond leaves them out of
the repository, its history and its packages:

| File | Why |
| --- | --- |
| `Ext/` (the mergExt externals blur 1.1.53, mergJSON 1.0.70, mergMarkdown 1.0.66 and mergMicrophone 1.0.66, for Windows, Linux and macOS) | The collection that LiveCode's installer builder downloaded from LiveCode's server. Each folder has a `LICENSE.txt` (MIT texts naming Trevor DeVore or M E R Goulding, and the GPLv3 text), but whether these cover the binaries as shipped, and where their corresponding source is, has not been established. Until it has, OXT-Beyond does not redistribute them. mergJSON is built from its source instead, into `Ext/mergJSON` (see [mergJSON](#mergjson)); stacks that use the others need a copy from elsewhere. |
| `Documentation/linked_files/apple-human-interface-guidelines-2005.pdf` | Apple Inc. copyright, with no licence to redistribute. |
| `Documentation/linked_files/animationEngine6.zip` | A third-party library with no licence in the release. |

[`tools/oxt/layout.py`](tools/oxt/layout.py) classes the last two as
"excluded" (`NOT_REDISTRIBUTABLE`), and
[`tools/oxt/package.py`](tools/oxt/package.py) reports OpenXTalk Lite's
`Ext/` as an intended difference from OpenXTalk Lite 1.15, and
OXT-Beyond's own `Ext/mergJSON` as an intended addition. OpenXTalk Lite's
`OpenXTalk Lite.lnk` shortcut and two empty SQLite files (`test.db`,
`Toolset/palettes/dictionary/api.sqlite`) are left out as well; they
contain nothing of use.

## The server zips

`OXT-Beyond-<version>-<platform>-server.zip` (Windows x86-64, macOS
universal, Linux x86-64 and arm64; from 0.2.7-rc.6.15) is OXT-Beyond
Server, written by [`tools/oxt/package_server.py`](tools/oxt/package_server.py)
from the build output. Everything in it is built from this repository:

| File in the zip | What it is | Licence |
| --- | --- | --- |
| `oxt-beyond-server` and `livecode-community-server`, the same file (`.exe` on Windows) | the server engine, the build's `server-community` | GPLv3 with the permission in [LICENSE-EXCEPTION.md](LICENSE-EXCEPTION.md). It statically links the libraries listed under [Prebuilt libraries](#prebuilt-libraries) (OpenSSL 3.5.9, ICU 78.3 and, on Windows and Linux, libcurl 8.22.0; on macOS it uses the system's libcurl) and under [Libraries built from `thirdparty/`](#libraries-built-from-thirdparty) |
| `externals/revdb`, `revxml`, `revzip` | revDB, revXML and revZip, the build's `server-*` libraries (on Windows, where the build makes no server copy of one, its desktop DLL) | GPLv3; revXML links libxml2 and libxslt, revZip libzip and zlib (see [Libraries built from `thirdparty/`](#libraries-built-from-thirdparty)) |
| `drivers/dbsqlite`, `dbmysql`, `dbpostgresql`, `dbodbc` | revDB's database drivers, the same way | GPLv3; with SQLite (public domain), MariaDB Connector/C 3.4.11 (LGPL 2.1 or later), libpq 17.12 (PostgreSQL licence) and, on macOS and Linux, iODBC (LGPL 2 or BSD; the Windows driver uses the system's `odbc32.dll`), as listed in the sections above |
| `README.txt` | how to set it up, from [`tools/oxt/server-readme.txt`](tools/oxt/server-readme.txt) | part of OXT-Beyond (GPLv3) |
| `LICENSE`, `LICENSE-EXCEPTION.md`, `ADDITIONAL-TERMS.md`, `THIRD-PARTY-NOTICES.md`, `Open Source Licenses.txt` | the licence files and the third-party licence texts (`ide/Open Source Licenses.txt`) | as they say |

The scripts a server runs with it are not covered by the GPL: running a
program on a web server is not distributing it.

## The Linux AppImages

`OXT-Beyond-<version>-linux-x86_64.AppImage` and
`-linux-arm64.AppImage` (after 0.2.8-dp.3), written by
[`tools/oxt/package_appimage.py`](tools/oxt/package_appimage.py), hold
the program folder of the same version's tar.xz, unchanged (see
[The Linux x86-64 package](#the-linux-x86-64-package)), with a few files
of their own, and in front of it the AppImage runtime:

| What | What it is | Licence |
| --- | --- | --- |
| The first part of the file, before the image | The AppImage project's type 2 runtime (`runtime-x86_64` or `runtime-aarch64`), the release pinned in [`tools/oxt/appimage/type2-runtime.json`](tools/oxt/appimage/type2-runtime.json), used as released (its signature is checked against the project's key, [`tools/oxt/appimage/type2-runtime-signing-key.asc`](tools/oxt/appimage/type2-runtime-signing-key.asc)). Source: <https://github.com/AppImage/type2-runtime> at the pinned commit. It is linked statically with musl libc, libfuse 3, squashfuse, zstd, zlib and mimalloc | The runtime: MIT. Inside it: musl (MIT), libfuse 3 (its library: GNU LGPL 2.1), squashfuse (BSD 2-clause), zstd (BSD 3-clause), zlib (zlib licence), mimalloc (MIT); their sources are those the pinned commit's build scripts name. The texts are in `ide/Open Source Licenses.txt`, "AppImage runtime License" |
| `AppRun`, `oxt-beyond.desktop`, `oxt-beyond.png`, `.DirIcon`, `usr/share/` | The AppImage's own files: the script that starts the program folder's launcher, and the package's desktop entry, icons and MIME types (`Installer/linux/`) | GPLv3; the icon as in [The OXT-Beyond icon](#the-oxt-beyond-icon) |

The AppImages bundle no system library: they need what the tar.xz
needs, from the user's distribution.

## The installer

`OXT-Beyond-<version>-win-x86_64-setup.exe` is made with
[Inno Setup](https://jrsoftware.org/isinfo.php) 6. The setup program and
the uninstaller it installs contain Inno Setup's code, Copyright ©
Jordan Russell and portions Copyright © Martijn Laan, under the
[Inno Setup License](https://jrsoftware.org/files/is/license.txt), a
permissive licence. The installer script
([`Installer/oxt-beyond/oxt-beyond.iss`](Installer/oxt-beyond/oxt-beyond.iss))
is part of OXT-Beyond.

## Microsoft components

The engine and revBrowser use Microsoft's Active Template Library (ATL),
and the binaries built from this repository statically link the
Microsoft Visual C++ runtime. The ATL combination is the reason for the
licence exception in [LICENSE-EXCEPTION.md](LICENSE-EXCEPTION.md).

The packages hold no closed DLLs of Microsoft's. Up to 0.2.10 they held
two kinds: the Visual C++ runtime, for two of the xTalk Suite extensions
(see the note on the runtime in
[xTalk Suite extensions](#xtalk-suite-extensions)), and Direct3D's shader
compiler, `d3dcompiler_47.dll`, which is in CEF's distribution for
Windows. The browser now uses the compiler that Windows has.
`dxcompiler.dll`, the DirectX Shader Compiler, is Microsoft's as well, but
open source (see [Prebuilt libraries](#prebuilt-libraries)).

## GENTLE

GENTLE 97 Campus Edition (Metarga GmbH) is in `toolchain/gentle/`. It
has been in the LiveCode Community tree since upstream. Its licence,
[`toolchain/gentle/LICENSE`](toolchain/gentle/LICENSE), has two parts:

- **GENTLE itself** is a build-time tool and is not shipped. It may be
  used at no charge for personal and educational purposes and in
  non-commercial projects; commercial use of any kind needs a licence
  from Metarga, and GENTLE itself may not be redistributed (apart from
  the copies the licence allows to be given to students and project
  partners). The Linux and macOS builds leave it in their build output
  as `gentle-target` and `reflex-target`; `tools/oxt/package_dist.py`
  keeps those, and the build's other own tools, out of the binaries and
  symbols archives, and fails if a `gentle-*` or `reflex-*` file would
  get in.
- **What GENTLE generates is shipped.** The build uses GENTLE to
  generate the parser of the LiveCode Builder compiler, and that
  parser, together with the GENTLE runtime (`grts`), is compiled into
  `lc-compile.exe` and `lc-compile-ffi-java.exe` on Windows, and into
  `lc-compile` and `lc-compile-ffi-java` on macOS and Linux. They are in
  the build outputs (`win-x86_64-bin`, the macOS `Release/`,
  `linux-x86_64-bin`), and so in the binaries zip and the macOS and
  Linux binaries tar.xz archives, and in `Toolchain/` of the installed
  program (in the app, `Contents/Tools/Toolchain/`). For a
  non-commercial project, the licence allows the generated code and the
  runtime to be distributed as part of software distributed under the
  GNU General Public License, and it puts software generated with
  GENTLE under the GNU General Public License version 2 text that
  follows in the same file. Both are in `ide/Open Source Licenses.txt`,
  which goes with the compiler.

## Build-time tools (not shipped)

| Component | Where | Licence | Notes |
| --- | --- | --- | --- |
| GENTLE 97 Campus Edition | `toolchain/gentle/` | see [GENTLE](#gentle) | Generates the LiveCode Builder compiler's parser; its output is shipped, as described above. |
| gyp | `gyp/` | BSD 3-clause | Generates the Visual Studio projects. [`gyp/LICENSE`](gyp/LICENSE). Its move to Python 3 came from HyperXTalk and is GPLv3 (see [Code adapted from HyperXTalk](#code-adapted-from-hyperxtalk)). |
| Google Test | `libcpptest/googletest` (submodule) | BSD 3-clause | C++ unit tests only. |
| Cygwin, Python, Perl, Visual Studio, Inno Setup, Chocolatey | installed separately | their own licences | See [BUILDING.md](BUILDING.md). Inno Setup's code is part of the setup program (see [The installer](#the-installer)). |
| The Emscripten SDK (Emscripten, LLVM, Binaryen, Node.js) | installed separately | their own licences | Builds the web engine (see [BUILDING.md](BUILDING.md#14-building-the-web-engine)); what it puts into the engine is listed in [The web runtime](#the-web-runtime). |

## Still to review

- **LiveCode Ltd's OpenSSL permission on macOS, for 0.2.1-rc.2 and
  earlier.** The permission in [LICENSE-EXCEPTION.md](LICENSE-EXCEPTION.md)
  names Windows and Linux; the macOS packages up to 0.2.1-rc.2 combined
  the same GPL code with OpenSSL 1.1.1w. Whether the permission covered
  them needs a legal read by the maintainer. Later packages use OpenSSL 3
  (see [The macOS app](#the-macos-app)), for which the question does not
  arise.
- **Tom Perry's condition** on `community.openxtalk.plugin.oxtlite`
  (quoted [above](#tom-perrys-notice-for-communityopenxtalkpluginoxtlite))
  is a restriction that the GPLv3 does not contain. How it fits with
  distributing the plugin inside a GPLv3 program has not been reviewed.
- **`community.openxtalk.plugin.oxtlite` was started from DevGuides'
  template.** Its script-local and constant declarations (lines 13-14 of
  `OXTLiteFunctions.livecodescript`) are identical to lines 12-13 of
  `DevGuides.livecodescript`, and its `extensionInitialize` /
  `extensionFinalize` skeleton follows the same pattern, so Tom Perry's
  "No copyright" notice sits over a few lines that come from FerrusLogic,
  whose licence for them is the MIT licence.
- **The Calendar and Pie Chart widgets** have no copyright or licence
  header, and their origin is not recorded.
- **`neville-segments.mp4`**, the examples whose authors are not
  recorded (and their remasters), and **`Documentation/linked_files/`**
  (the sample stacks and zip archives from LiveCode's lessons and
  samples): authors and terms are not recorded.
- **Terry Little's Text To Image**, which said "Terry Little ©2013, All
  Rights Reserved" and granted no licence, is no longer shipped (since
  0.2.7-rc.6.12), and has no remaster until he agrees to one.
- **The runtimes asset's Android files from OpenXTalk Lite 1.15:** how
  Tom Perry built those that differ from LiveCode's 9.6.3 files is not
  recorded. OXT-Beyond's own Android engine (`Runtime/Android/Beyond`),
  built from this repository, settles it for the stacks built with it
  (from 0.2.8, a stack set up for Android for the first time); the
  question remains for the 1.15 engines, which the builder still uses
  for every other stack.
- **Eleven icons of the IDE's icon fonts**, `sliders` in `lcideicons.ttf`
  and the ten of `fontawesome.ttf` that [Fonts](#fonts) names, match none
  of the icon sets that the other icons of those fonts come from.
  `lcideicons.ttf` says "Copyright (C) 2014 by original authors @
  fontello.com"; `fontawesome.ttf` names nobody.
- How GENTLE's terms for generated software (the GPL version 2 text and
  the non-commercial condition) fit with distributing `lc-compile.exe`
  under the GPLv3 has not been reviewed. Nor has the fact that this
  repository, like LiveCode Community before it, contains GENTLE's own
  source in `toolchain/gentle/`.
