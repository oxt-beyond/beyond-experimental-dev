# Third-party libraries

This folder holds the sources of the third-party libraries that the
engine and externals use: cairo, CEF (headers and C++ wrapper), curl
(headers), expat, libffi, FreeType, giflib, HarfBuzz, iODBC, libjpeg,
MySQL Connector/C, OpenSSL (glue code), PCRE2, libpng, libpq, Skia,
SQLite, libxml2, libxslt, zlib and libzip. Every library folder has an
`ORIGIN` file (the upstream version; `ORIGIN.txt` in `libgif`) and,
where upstream provided one, its licence under `docs/` (`COPYING` in
`libharfbuzz`), except `libopenssl`, which holds only glue code.
[THIRD-PARTY-NOTICES.md](../THIRD-PARTY-NOTICES.md) lists the licences.

It was the separate `livecode/livecode-thirdparty` repository, included
as a submodule. It was imported unchanged from upstream commit
`e5e050573c226f60acfbb9107c2b4aea853b0cbe` (commit `4c9715a77` in this
repository). Since then, Tom Perry's changes (commit `38d5712b2`)
updated SQLite in `libsqlite/` from 3.34.0 to 3.51.1 and added
`libexpat/lib/asciitab_old.h`, a copy of `asciitab.h` from his working
files. SQLite was then updated to 3.51.3, its last patch release (0.2.7-rc.6.18),
and to 3.54.1 (0.2.8-dp.2), with a change that keeps the text of real numbers
as 3.51 wrote it (see `libsqlite/ORIGIN`). 0.2.8-dp.2 also updated expat
from 2.2.0 to 2.10.0 and FreeType from 2.10.4 to 2.14.3 (see their `ORIGIN`
files). 0.2.8-dp.4 updated giflib from 5.2.2 to 6.1.3, libzip
from 1.12 to 1.12.1 and libpq from PostgreSQL 17.11 to 17.12.
0.2.8-experimental.5 updated HarfBuzz from 0.9.28 to 15.2.0, with changes
that keep text shaped as 0.9.28 shaped it (see `libharfbuzz/ORIGIN`), changed
cairo 1.15.2 so that damaged fonts and JPEGs cannot make it read or write
outside its memory, and changed Skia's clip so that a rectangle
wider than an int can count is cut (see `libskia/ORIGIN`;
`tools/ci/tests/test_graphics_ops.py` holds what libgraphics and Skia draw to
what they drew before, in the nightly fuzzing workflow's "graphics" job).
0.2.10 replaced PCRE 8.45 (`libpcre/`), the last release of PCRE 1, by PCRE2
10.49 (`libpcre2/`), with a mode in which a pattern matches what it matched
before (see `libpcre2/ORIGIN`; `tools/ci/tests/test_pcre2.py` holds it to what
PCRE 8.45 gave), and libffi 3.2.1 by 3.8.3, with one set of headers for all
platforms (see `libffi/ORIGIN`; `tools/ci/tests/test_libffi.py` makes random calls with
it, on Linux, macOS and Windows). It also replaced cairo 1.15.2 with LiveCode's
additions, and the pixman in it, by cairo 1.18.6 and pixman 0.46.4, with changes that
keep links, bookmarks and what a PDF says about itself as they were, and that keep it
inside the data of a damaged font or JPEG (see `libcairo/ORIGIN`;
`tools/ci/tests/test_cairo_pdf.py` holds its PDFs to those of the release as it is).
`tools/ci/tests/test_thirdparty_libraries.py` compiles SQLite, expat,
FreeType, HarfBuzz, giflib and libzip from this folder and checks what they give
against answers pinned from the versions before (Linux only, no build of the engine needed).

## How the builds use it

Every platform's build compiles the "Thirdparty" libraries from this
folder (zlib, libpng, libjpeg, giflib, PCRE2, libffi, Skia, libxml2,
libxslt, libzip, cairo, MySQL Connector/C, libpq, SQLite and, on Linux
and macOS, iODBC) into prebuilt archives, which the engine then links
(`prebuilt/unpacked/Thirdparty/...` on Windows):

- on Linux and macOS, in their workflows' step "Build the Thirdparty
  libraries from thirdparty/" (`prebuilt/build-libraries.sh`; see
  [Building on Linux](../BUILDING.md#12-building-on-linux) and
  [Building on macOS](../BUILDING.md#13-building-on-macos));
- on Windows, with `prebuilt\build-libraries-windows.ps1` (the msbuild
  target `thirdparty-prebuilts`; see
  [Prebuilt libraries](../BUILDING.md#6-prebuilt-libraries)). Until
  0.2.1-rc.2 Windows linked LiveCode Ltd's archive of this folder at
  commit `e5e0505` instead.

CI keeps the archives in its cache, keyed on the Git tree of this
folder, so any change here is built into the next build of every
platform; no archive has to be published. The headers are always taken
from this folder. Some pieces are compiled by the normal build instead:
`libsqlite/` for the `dbsqlite` database driver on Windows, the CEF C++
wrapper in `libcef/`, and `libopenssl/`, which builds `revsecurity` from
the prebuilt OpenSSL. FreeType, HarfBuzz, expat and iODBC are not used
on Windows.

## Updating a library

1. Replace the sources, keeping the folder layout and the `.gyp` file
   working, and update the library's `ORIGIN` file and licence files.
2. Update [THIRD-PARTY-NOTICES.md](../THIRD-PARTY-NOTICES.md) and, if it
   fixes security problems, [SECURITY.md](../SECURITY.md).
3. Build and test on every platform: CI rebuilds the Thirdparty archives
   by itself. For a local Windows build, run
   `prebuilt\build-libraries-windows.ps1 -Libraries Thirdparty` again and
   delete `prebuilt\fetched\Thirdparty-*` and `prebuilt\unpacked\Thirdparty`,
   which keep the archive of the same name built before.

The upstream update procedure that used to be described here (submodule
pointers, the `livecode-private` repository and LiveCode's build
servers) no longer applies. It is in the Git history of this file.
