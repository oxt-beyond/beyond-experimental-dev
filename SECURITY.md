# Security policy

## Reporting a vulnerability

Please report security problems privately, not in a public issue.

Use GitHub's private reporting form:
<https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/security/advisories/new>
(you need to be signed in to GitHub). Only the maintainers can see the
report. GitHub's documentation explains
[how private reporting works](https://docs.github.com/en/code-security/security-advisories/guidance-on-reporting-and-writing-information-about-vulnerabilities/privately-reporting-a-security-vulnerability).

If the form ever says that it is not available, open an ordinary
[issue](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/issues) that says
only that you have a security report and would like a private way to
send it. Do not include any details of the problem in that issue. A
maintainer can then open a draft security advisory, which only the
maintainers and the people added to it can see, and
[add you to it](https://docs.github.com/en/code-security/security-advisories/working-with-repository-security-advisories/adding-a-collaborator-to-a-repository-security-advisory)
so that you can send the details there.

Please include:

- the OXT-Beyond version and build number (the version is in the title
  of the menubar window, for example "OXT-Beyond 0.2.8-dp.3", and in
  `ide/.version` of a source checkout; the build number is under
  *Preferences > Automatic Updates*), and your operating system and
  version (Windows; macOS, Apple Silicon or Intel; or your Linux
  distribution);
- which package you use (the installer or the portable zip on Windows;
  the disk image or the app zip on macOS; on Linux, x86-64 or arm64, the
  tar.xz run in place or installed with `install.sh`, or the AppImage; a
  server zip; the web IDE or the Stack Player);
- what an attacker can do, and what they need first (for example, "a
  user opens a crafted stack file");
- steps or a small stack or script that shows the problem.

This is a small volunteer project. There is no bug bounty and no
guaranteed response time, but reports will be read and answered as soon
as possible. Please give us a reasonable amount of time to fix a problem
before you publish details.

Problems in OpenXTalk Lite itself, in LiveCode or in the OpenXTalk
forums' own software are outside this project; report those to their
maintainers.

## Supported versions

Only the latest release, and the `main` branch, get fixes. A
pre-release (a release candidate such as 0.2.1-rc.1) is for testing: it
gets no fixes of its own, and the next pre-release or release replaces
it.

## Downloads and signatures

The Windows binaries (the installer, `OXT-Beyond.exe` and the other
programs and libraries) are **not code-signed**, so Windows SmartScreen
may warn about them. The macOS app is **signed ad hoc**, with a
signature that lets macOS check that the app's files are intact but
names no Apple Developer ID, and it is not notarized by Apple, so macOS
blocks it until you allow it (see the README's macOS section). The Linux packages (the tar.xz and the AppImage) are not signed. Download
them only from this repository's
[Releases page](https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/releases)
and check them against the `SHA256SUMS` file of the same release, which
lists every file of the release, for example:

```bat
certutil -hashfile OXT-Beyond-0.2.7-win-x86_64-setup.exe SHA256
```

On macOS, `shasum -a 256 <file>`; on Linux, in the folder with the
download and `SHA256SUMS`, `sha256sum -c SHA256SUMS --ignore-missing`.

Development builds (workflow artifacts on the Actions tab) are made by
the same workflows but are not reviewed as releases.

The standalone runtimes for the other platforms in each package come
from a release asset of this repository (`runtimes-0.2.8-dp.4`), which
the packager downloads and refuses unless its SHA-256 matches the one
recorded in
[`tools/oxt/external-assets.json`](tools/oxt/external-assets.json). The
Windows and Linux runtimes in it are built from this repository by its
CI, with the same libraries as the packages themselves, and so are the
Android runtime's Java layer and OXT-Beyond's own Android engine
(`Runtime/Android/Beyond`, used only for a stack whose settings ask for
it, as the Standalone Settings do from 0.2.8 for a stack set up for
Android for the first time). The other Android engines in it, which the
builder uses for every other stack, are not: they are OpenXTalk Lite 1.15's,
taken unchanged (LiveCode 9.6.3 builds and files as it shipped
them), and have not been rebuilt or updated. See
[THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md#standalone-runtimes-for-other-platforms).

## Updates

OXT-Beyond's update check (*Help > Check for Updates*, and the
automatic check if you turn it on in *Preferences > Automatic Updates*;
it is off by default):

- asks GitHub's API (`api.github.com`) over HTTPS for this repository's
  latest release, and for the list of its releases when the latest one
  is not an OXT-Beyond version (for example `prebuilts-v1`) or when you
  run a pre-release, and reads the version number (the release's `v`
  tag), name and notes from the answer; pre-releases are offered only
  to people who already run a pre-release;
- identifies itself to GitHub as OXT-Beyond with its version number
  (the User-Agent header), and sends nothing else about you or your
  computer beyond what any web request carries (such as your IP
  address);
- if the release is newer than yours, shows its notes and a button that
  opens the release page on github.com in your browser, and does nothing
  else;
- never downloads, installs or runs anything, never writes into the
  program folder and never asks for administrator rights;
- never contacts OpenXTalk Lite's update servers (tsites.co.uk,
  openxtalk.net).

You update by downloading the new installer, disk image or archive from
the Releases page yourself and checking it as described above.

OpenXTalk Lite's own updater worked differently: it downloaded IDE
files from its own servers and copied them into the program folder
with a script run with administrator rights. OXT-Beyond does not use
it. Its stack (`Toolset/palettes/updates/updates.livecode`) is still in
the program folder, unchanged, because binary stacks were not re-saved
for this release, but the IDE no longer opens it.

Some *Help* menu items open web pages in your browser, for example the
OpenXTalk forums (openxtalk.org) and *Dictionary Online* (OXT-Beyond's
own Dictionary, on sethmorrowsoftware.github.io). They are ordinary
links; nothing is downloaded into OXT-Beyond.

## Known issues in bundled components

OpenSSL and ICU are current releases, built from source for every
engine this repository builds: Windows, macOS and Linux (from 0.2.1-rc.3
on; before, the builds used the versions LiveCode Community last
shipped), the web engine and OXT-Beyond's own Android engine. So is
curl, for the server engine on Windows and Linux. LiveCode 9.6.3's
Android engines are not (see below):

| Component | Version in this build | Status |
| --- | --- | --- |
| OpenSSL | 3.5.9 (September 2026) | The 3.5 series is a long-term support release, supported until April 2030 ([release strategy](https://openssl-library.org/policies/releasestrat/)). Earlier releases of OXT-Beyond shipped 1.1.1g on Windows and 1.1.1w on Linux and macOS; the 1.1.1 series reached end of life in September 2023. |
| curl (libcurl) | 8.22.0 (September 2026) | Current; see curl's [vulnerability table](https://curl.se/docs/vulnerabilities.html). Used by the server engine (on macOS the server engine uses the system's libcurl). Earlier releases had 7.51.0 (2016). |
| ICU | 78.3 (March 2026) | Current. Earlier releases had 58.2 (2016). |
| zlib | 1.3.2 (February 2026) | Current. Earlier releases had 1.2.8 (2013). |
| libpng | 1.6.59 (September 2026) | Current. Earlier releases had 1.6.26 (2016). |
| giflib | 6.1.3 (April 2026) | Current. giflib 6 changed one function the engine does not call; 6.1 fixes a double free on a malformed GIF and memory leaks that 5.2.2 had. Earlier releases had 5.2.2 (2024, up to 0.2.8-dp.3) and 5.1.4 (2016). |
| libjpeg (IJG) | 9f (January 2024) | Current. Earlier releases had 9b (2016). |
| libxml2 | 2.15.4 | Current. Used by revXML. Earlier releases had 2.9.4 (2016). Its HTTP and FTP clients, which revXML uses for http:// and ftp:// URLs as 2.9.4 did, are 2.14.6's and 2.13.9's, the last releases that had them (2.15 and 2.14 removed them): plain HTTP and FTP, without TLS. revXML lets entities expand to 1000 times the size of the document read (2.15's default is 5 times; 2.9.4 had no limit), so that ordinary documents that reuse a large entity parse; nested entities that expand without bound ("billion laughs") are still refused. |
| libxslt | 1.1.45 (November 2025) | Current. Used by revXML for XSLT. Earlier releases had 1.1.28 (2012). Recursion is limited to 3000 nested template calls, as in 1.1.28, and goes past 1.1.45's own, lower count only while 96 KB of the C stack are left, where it stops with an error (see [`thirdparty/libxslt/ORIGIN`](thirdparty/libxslt/ORIGIN)). On small stacks (512 KB, as on iOS) a recursive stylesheet can still run out of stack within 1.1.45's count, as it could with 1.1.28. |
| libzip | 1.12.1 (October 2026) | Current. Used by revZip. Earlier releases had 1.12 (up to 0.2.8-dp.3) and a modified libzip 0.6.1 (July 2005). |
| MariaDB Connector/C | 3.4.11 (2026) | Current. The client library of the MySQL database driver since 0.2.8; it connects to MySQL (5.x to 8.4 and later) and MariaDB servers, including MySQL 8's default `caching_sha2_password` login. Earlier releases had MySQL Connector/C 6.0.0 (2009), whose encrypted connections asked for TLS 1.0 only until 0.2.7-rc.6.11 (#290). As before, the driver uses TLS only when the script asks for it and does not check the server's certificate (see [`thirdparty/libmysql/ORIGIN`](thirdparty/libmysql/ORIGIN)). |
| libpq (PostgreSQL) | 17.12 (November 2026) | Current in the 17 series. The client library of the PostgreSQL database driver since 0.2.8; it logs in with SCRAM-SHA-256, the default of PostgreSQL 14 and later. Earlier releases had 17.11 (up to 0.2.8-dp.3) and libpq from PostgreSQL 9.4.5 (2015). As before, the driver uses TLS when the server offers it unless the script says `sslmode=disable` (see [`thirdparty/libpq/ORIGIN`](thirdparty/libpq/ORIGIN)). |
| PCRE2 | 10.49 (September 2026) | Current. Matches the regular expressions of `matchText`, `matchChunk`, `replaceText` and `filter`, with changes that keep what a pattern matches as PCRE 8.45 matched it (see [`thirdparty/libpcre2/ORIGIN`](thirdparty/libpcre2/ORIGIN)). Earlier releases had PCRE 8.45 (2021, up to 0.2.9), the last release of PCRE 1, which is no longer maintained, and 8.39 (2016). |
| cairo, with pixman | 1.18.6 (September 2026), with pixman 0.46.4 (July 2025) | Current. Writes the PDFs of `open printing to pdf` (revPDFPrinter). Earlier releases had cairo 1.15.2, a development snapshot of December 2015. It copies the fonts that a document uses into it, and reads the header of a JPEG; changes of OXT-Beyond's keep it inside the data of a font or JPEG that is damaged (see [`thirdparty/libcairo/ORIGIN`](thirdparty/libcairo/ORIGIN)), and it is fuzzed every night. |

This one is recent, but falls behind Chromium's security fixes until a
release takes a newer CEF:

| Component | Version in this build | Status |
| --- | --- | --- |
| CEF / Chromium | CEF 156.0.26, Chromium 156.0.8078.88 (2026) | Current when it shipped, but Chromium's security fixes arrive every few weeks and OXT-Beyond takes them only with a new CEF in a release. Used by the browser widget and revBrowser on Windows and Linux x86-64. The other Linux builds (64-bit ARM, and the 32-bit standalone runtime) have no CEF and no revBrowser: there the browser widget uses the system's WebKitGTK, as it does on x86-64 where CEF cannot load. On macOS both use the system's WebKit, which the system updates. CEF runs without its sandbox. Do not use them to display content you do not trust. |

These are still old and have publicly known vulnerabilities:

| Component | Version in this build | Status |
| --- | --- | --- |
| LiveCode 9.6.3's Android engines (`Runtime/Android`) | OpenSSL 1.1.1g (April 2020) in the security library; ICU 58.2, zlib 1.2.8, libpng 1.6.26, libjpeg 9b and expat 2.2.0 in the engine; libxml2 2.9.4 and libxslt 1.1.28 in revXML; SQLite 3.34.0 and MySQL Connector/C 6.0.0 in the database drivers | OpenXTalk Lite 1.15's files, taken unchanged (see [Downloads and signatures](#downloads-and-signatures)), so none of the updates above reach them; the OpenSSL 1.1.1 series reached end of life in September 2023. The builder uses them for every stack whose `android,engine` setting is empty or `9.6.3`, so a stack set up for Android before 0.2.8 keeps them unless its **OXT-Beyond engine** box is ticked. OXT-Beyond's own Android engine (`Runtime/Android/Beyond`), which the Standalone Settings choose for a stack set up for Android from 0.2.8 on, has the versions of the first table. For an Android app that handles input you do not trust, tick **OXT-Beyond engine** on the Standalone Settings' Android card. |

Skia in `thirdparty/`, which draws everything that the engine shows, is
several years old too (a revision of 2017). SQLite was updated
to 3.51.1, to 3.51.3 in 0.2.7-rc.6.18 (the fix for the WAL-reset
database corruption bug), and to 3.54.1 in 0.2.8-dp.2 (the fixes of
the 3.53 and 3.54 patch releases, many for problems found with AI tools).
0.2.8-dp.2 also updated expat, which Skia uses in OXT-Beyond's own
Android engine, from 2.2.0 to 2.10.0 (the published vulnerabilities of
2.2.0 to 2.9.0 fixed, among them "billion laughs" entity expansion), and
FreeType, which draws text in the web engine and OXT-Beyond's own
Android engine, from 2.10.4 to 2.14.3 with the fixes for CVE-2026-50811
and CVE-2026-95512. 0.2.8-experimental.5 updated HarfBuzz, which
shapes that text, from 0.9.28 (2014) to 15.2.0, with the fixes of eleven
years for fonts made to break it, and changed cairo, which writes "print
to PDF" files, so that a damaged font or JPEG no longer makes it read or
write outside its memory. The same release fixed nine faults in the drawing library
(libgraphics and the Skia of 2017 under it) that numbers a script gives
could cause: a gradient with no stops, a picture narrower than its rows,
a clip, a blur or an arc with an enormous number; it is fuzzed every
night too, and Skia is still that revision. LiveCode 9.6.3's Android engines keep expat 2.2.0
and SQLite 3.34.0 (see the table above).

Upgrading Skia is planned. Until then, treat the browser
components and any network or file-parsing features as unsafe for
untrusted input. [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) lists
every bundled component.

Stacks are programs: opening a stack can run its scripts. Only open
stacks from sources you trust.
