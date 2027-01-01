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

"""Pin, fetch and build the xTalk Suite extensions that OXT-Beyond ships
built in (tools/oxt/xtalk-extensions.json).

The extensions are consumed from GitHub at pinned commits, from a member's
own repository (github.com/SethMorrowSoftware/<Repo>) or from its folder of
the suite's (SethMorrowSoftware/xtalk-suite); nothing of them is kept in
this repository. The manifest lists, per member, the repository, the
commit, a version and the exact files taken, each with the SHA-256 and size
of its git blob (LF line endings; a CRLF working copy has other bytes), and
the extensions made from them:

  lcb  a LiveCode Builder library: the .lcb source is compiled with the
       build's lc-compile into module.lcm and manifest.xml, and the member's
       native libraries (src/code/<platform-id>/<token>.<ext>, all platform
       ids the manifest lists) go into code/<platform-id>/;
  lcs  a LiveCode Script library (a script-only stack): the file is shipped
       with a 'script "<stack>"' header when it has none and an appended
       extensionInitialize / extensionFinalize pair, which the IDE sends to
       put the library into the message path; its manifest.xml is written
       from the JSON.

Every extension folder also gets the member's licence files in licenses/.

Subcommands

  pin    [--member NAME] [--ref REF [--allow-off-branch]]
         resolve the member's commit (default: HEAD of its default branch,
         through git ls-remote or the GitHub API; it must be on the default
         branch, which --allow-off-branch waives for a branch or tag named
         by --ref, never for a SHA-1), download every listed file at that
         commit and rewrite the manifest with the commit, the version
         (version_from) and each file's sha256, size and, for Windows
         libraries, the DLLs it imports. Files with their own
         "repository" and "commit" (the OpenSSL licence text) keep their
         commit and are only re-hashed. This is how maintainers take a newer
         version of a member.
  fetch  [--cache DIR] [--offline] [--platforms LIST] [--member NAME]
         download every pinned file into the cache and verify its size and
         SHA-256 (a mismatch is fatal and the file is deleted), then check
         the native libraries against the member's src/code/MANIFEST.sha256.
  build  --bin DIR --out DIR [--platforms LIST] [--cache DIR] [--offline]
         fetch, then compile and assemble <out>/<folder>/ for every
         extension and write <out>/XTALK-EXTENSIONS.txt. Folders this tool
         made before (listed in the old XTALK-EXTENSIONS.txt) are replaced;
         nothing else in <out> is touched.
  export --out FILE.zip [--cache DIR] [--offline]
         fetch, then write every pinned file (all members and platforms)
         into a reproducible zip in the cache layout <Repo>/<commit>/<path>,
         with a copy of the manifest. Tag builds attach it to the release,
         so that the release can be rebuilt ("build --cache <unzipped>
         --offline") even if a member repository loses the pinned commit.
  list   print the members, their extensions and probes.

The cache folder is --cache, else the environment variable OXT_XTALK_CACHE,
else the xtalk folder of the external-assets cache (OXT_ASSETS_CACHE, else
<repo>/prebuilt/fetched-assets, ignored by git), the same folder that
package.py uses; a file lives at <cache>/<Repo>/<commit>/<path>. Downloads
use tools/oxt/fetch_assets.py (HTTPS only, retries with backoff, verified
before they are moved into place).

No DLL that Windows lacks. Every DLL a Windows library imports must be a
Windows system DLL (SYSTEM_DLLS) or another library of the same member for
the same platform: anything else is refused, when it is pinned and when the
manifest is read. Nothing is copied in to help. Up to 0.2.10 enetxt.dll and
box2dxt.dll imported the Visual C++ runtime and the Windows packages held
Microsoft's DLLs for them, which the GPL does not let go along with a GPL
program: they are no part of Windows, and their source is not to be had. A
member links the C and C++ runtime statically instead (/MT).

Only the Python 3 standard library is used.
"""

import argparse
import collections
import hashlib
import http.client
import json
import os
import re
import shutil
import stat
import struct
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.parse
import urllib.request
import xml.etree.ElementTree as ET
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import fetch_assets  # noqa: E402

DEFAULT_MANIFEST = os.path.join(HERE, 'xtalk-extensions.json')
CACHE_ENV = 'OXT_XTALK_CACHE'
RAW_URL = 'https://raw.githubusercontent.com/%s/%s/%s'
API_COMMIT_URL = 'https://api.github.com/repos/%s/commits/%s'
API_COMPARE_URL = 'https://api.github.com/repos/%s/compare/%s...HEAD?per_page=1'
# The compare statuses of <commit>...HEAD that mean the default branch is at
# the commit or after it, so the commit is one of its ancestors
ON_DEFAULT_BRANCH = ('ahead', 'identical')
STAMP_NAME = 'XTALK-EXTENSIONS.txt'
LICENCE_DIR = 'licenses'

ROLES = ('source', 'library', 'code-manifest', 'licence')
KINDS = ('lcb', 'lcs')
EXTRACTS = ('leading-comment',)

# Windows platform ids -> PE machine of the libraries in them
WINDOWS_PLATFORMS = collections.OrderedDict([
    ('x86_64-win32', 0x8664),
    ('x86-win32', 0x14c),
])

# DLLs every supported Windows has: an import of one of these needs nothing
# shipped. api-ms-win-crt-* is the Universal CRT, part of Windows 10 and
# later (and of Windows 7/8.1 with KB2999226). msvcrt.dll is the system C
# runtime that MinGW builds (coinxt) use, not the Visual C++ runtime.
# secur32.dll is SSPI, through which curlxt's Schannel TLS works (on every
# Windows since NT). setupapi.dll, ole32.dll and shell32.dll are what SDL,
# inside gamepadxt, imports besides those: SetupAPI lists the controllers
# plugged in, ole32 is COM; all three are in every Windows since 2000.
# rstrtmgr.dll is the Restart Manager, which DuckDB, inside duckdbxt, imports
# to name the process holding a database file open; it is in every Windows
# since Vista. gdi32.dll is what PDFium, beside pdfxt, draws through, and
# oleaut32.dll what camxt reads a camera's DirectShow properties with; both
# are in every Windows.
# tools/ci/check-extension-imports.ps1 keeps the same list, held equal by
# tools/ci/tests/test_xtalk_extensions_curlxt.py.
SYSTEM_DLLS = frozenset((
    'kernel32.dll', 'user32.dll', 'advapi32.dll', 'ws2_32.dll', 'winmm.dll',
    'crypt32.dll', 'bcrypt.dll', 'iphlpapi.dll', 'mswsock.dll', 'msvcrt.dll',
    'secur32.dll', 'setupapi.dll', 'ole32.dll', 'shell32.dll', 'rstrtmgr.dll',
    'gdi32.dll', 'oleaut32.dll',
))
SYSTEM_DLL_PREFIXES = ('api-ms-win-crt-',)

HTTP_TIMEOUT = 60

# The pair of handlers appended to a script library. It follows
# extensions/script-libraries/diff/diff.livecodescript (the pattern of the
# script libraries LiveCode ships): the IDE loads a script library extension
# with revInternal__LoadLibrary, which sends extensionInitialize to the
# stack; a stack that does not handle it would be in memory but never in
# the message path. The guard keeps a second extensionInitialize from
# inserting the script twice. Appended at the end so that no declaration
# of the library moves (script-level declarations resolve by position) and
# its line numbers stay those of the member repository.
LCS_WRAPPER = '''
-- OXT-Beyond: added when this library was bundled as an extension (see
-- tools/oxt/xtalk_extensions.py in the OXT-Beyond repository). The IDE
-- sends extensionInitialize to a script library extension when it loads it
-- and extensionFinalize when it unloads it.
on extensionInitialize
   if the target is not me then
      pass extensionInitialize
   end if

   if the long id of me is not among the lines of the backScripts then
      insert the script of me into back
   end if

   if the environment contains "development" then
      set the _ideoverride of me to true
   end if
end extensionInitialize

on extensionFinalize
   if the target is not me then
      pass extensionFinalize
   end if

   remove the script of me from back
end extensionFinalize
'''


class XtalkError(Exception):
    pass


class HttpError(XtalkError):
    """An HTTP error status that is not worth retrying (a 404, say)."""
    def __init__(self, code, message):
        XtalkError.__init__(self, message)
        self.code = code


# ---------------------------------------------------------------------------
# Manifest

def load_manifest(path=DEFAULT_MANIFEST, pinned=True):
    """Return the manifest as ordered dicts, validated. With pinned=False the
    commits, hashes and sizes may still be empty (before the first pin)."""
    try:
        with open(path, encoding='utf-8') as f:
            data = json.load(f, object_pairs_hook=collections.OrderedDict)
    except (OSError, ValueError) as e:
        raise XtalkError('%s: %s' % (path, e))
    validate(data, path, pinned)
    return data


def _need(cond, where, msg):
    if not cond:
        raise XtalkError('%s: %s' % (where, msg))


def _is_sha1(value):
    return isinstance(value, str) and re.match(r'^[0-9a-f]{40}$', value) is not None


def _is_repository(value):
    """owner/name as GitHub allows it. cache_file uses the name as a
    folder, so '.' and '..' (which GitHub refuses anyway) must not pass,
    or the cache path leaves the cache (fetch and 'pin --cache' write
    there). A leading dot is legitimate (owner/.github)."""
    return (isinstance(value, str)
            and re.match(r'^[A-Za-z0-9-]+/[A-Za-z0-9._-]+$', value) is not None
            and value.split('/')[1] not in ('.', '..'))


def _safe_name(value):
    """A single path component that Windows can store and that does not
    start with a dot (the IDE skips such folders)."""
    return (isinstance(value, str) and value not in ('', '.', '..')
            and not value.startswith('.')
            and re.search(r'[\\/<>:"|?*\x00-\x1f]', value) is None
            and not value.endswith((' ', '.')))


def validate(data, where='manifest', pinned=True):
    _need(isinstance(data, dict), where, 'expected a JSON object')
    platforms = data.get('platforms')
    _need(isinstance(platforms, list) and platforms, where, '"platforms" must be a non-empty list')
    for p in platforms:
        _need(isinstance(p, str) and re.match(r'^[a-z0-9_]+-[a-z0-9]+$', p), where, 'bad platform id %r' % (p,))
    members = data.get('members')
    _need(isinstance(members, list) and members, where, '"members" must be a non-empty list')
    names, folders, ids = set(), {}, {}
    for m in members:
        _need(isinstance(m, dict), where, 'every member must be an object')
        name = m.get('name')
        w = '%s: member %s' % (where, name)
        _need(isinstance(name, str) and re.match(r'^[A-Za-z0-9][A-Za-z0-9._-]*$', name), where, 'bad member name %r' % (name,))
        _need(name.lower() not in names, where, 'duplicate member %s' % name)
        names.add(name.lower())
        _need(_is_repository(m.get('repository')), w, 'bad repository')
        _need(_is_sha1(m.get('commit')) or (not pinned and m.get('commit') == ''), w,
              'commit must be a full 40-digit SHA-1 (run "xtalk_extensions.py pin")')
        _need(isinstance(m.get('version'), str) and (m['version'] or not pinned), w, 'version missing')
        files = m.get('files')
        _need(isinstance(files, list) and files, w, '"files" must be a non-empty list')
        seen = set()
        code_manifests = []
        for f in files:
            _validate_file(f, m, w, platforms, pinned)
            key = (f.get('repository', m['repository']).lower(), f['path'].lower())
            _need(key not in seen, w, 'file %s is listed twice' % f['path'])
            seen.add(key)
            if f['role'] == 'code-manifest':
                code_manifests.append(f)
        libraries = member_files(m, 'library')
        _need(len(code_manifests) <= 1, w, 'more than one code-manifest file')
        if libraries:
            _need(code_manifests, w, 'native libraries need the member\'s code-manifest (MANIFEST.sha256)')
            code_dir = posix_dirname(code_manifests[0]['path'])
            for f in libraries:
                _need(posix_dirname(posix_dirname(f['path'])) == code_dir, w,
                      '%s is not in %s/<platform>/' % (f['path'], code_dir))
                # Only once pinned: "list" and "pin" must be able to read a
                # manifest of old pins, or it could never be moved past them
                missing = foreign_dlls(libraries, f) if pinned else []
                _need(not missing, w, '%s imports %s, which Windows does not have and which is no library of '
                                      'the member. Nothing copies a DLL in: the member must link it statically '
                                      '(the C and C++ runtime with /MT)' % (f['path'], ', '.join(missing)))
        vf = m.get('version_from')
        _need(isinstance(vf, dict) and isinstance(vf.get('path'), str) and isinstance(vf.get('pattern'), str),
              w, '"version_from" needs "path" and "pattern"')
        _need(any(f['path'] == vf['path'] and 'repository' not in f for f in files), w,
              'version_from.path %s is not one of its files' % vf['path'])
        try:
            _need(re.compile(vf['pattern']).groups >= 1, w, 'version_from.pattern needs a group')
        except re.error as e:
            raise XtalkError('%s: version_from.pattern: %s' % (w, e))
        exts = m.get('extensions')
        _need(isinstance(exts, list) and exts, w, '"extensions" must be a non-empty list')
        lcb_count = 0
        for e in exts:
            _validate_extension(e, m, w)
            lcb_count += e['kind'] == 'lcb'
            key = e['folder'].lower()
            _need(key not in folders, w, 'extension folder %s is used twice' % e['folder'])
            folders[key] = e['folder']
            _need(e['id'].lower() not in ids, w, 'extension id %s is used twice' % e['id'])
            ids[e['id'].lower()] = e
        _need(lcb_count <= 1, w, 'more than one lcb extension (the native libraries go into the one)')
        _need(lcb_count == 1 or not libraries, w, 'native libraries but no lcb extension to put them in')
    # requires: known ids, no cycles
    for m in members:
        for e in m['extensions']:
            for r in e.get('requires', []):
                _need(r.lower() in ids, where, 'extension %s requires unknown extension %s' % (e['id'], r))
    dependency_order(data)


def _validate_file(f, m, w, platforms, pinned):
    _need(isinstance(f, dict), w, 'every file must be an object')
    path = f.get('path')
    try:
        _need(isinstance(path, str) and fetch_assets.safe_relpath(path) == path, w, 'bad file path %r' % (path,))
    except fetch_assets.AssetError as e:
        raise XtalkError('%s: %s' % (w, e))
    wf = '%s: file %s' % (w, path)
    _need(f.get('role') in ROLES, wf, 'role must be one of %s' % ', '.join(ROLES))
    if 'repository' in f or 'commit' in f:
        _need(_is_repository(f.get('repository')), wf, 'bad repository')
        _need(_is_sha1(f.get('commit')), wf, 'a file with its own repository needs a full commit SHA-1')
        _need(f['role'] == 'licence', wf, 'only licence files may come from another repository')
    if pinned:
        _need(isinstance(f.get('sha256'), str) and re.match(r'^[0-9a-f]{64}$', f['sha256']), wf,
              'sha256 must be 64 lowercase hex digits (run "xtalk_extensions.py pin")')
        _need(isinstance(f.get('size'), int) and f['size'] > 0, wf, 'size must be a positive integer')
    if f['role'] == 'library':
        _need(len(path.split('/')) >= 3 and path.split('/')[-3] == 'code', wf,
              'a library must be at <dir>/code/<platform-id>/<file>')
        platform = library_platform(f)
        _need(platform in platforms, wf, 'platform id %s is not in "platforms"' % platform)
        if platform in WINDOWS_PLATFORMS and pinned:
            _need(isinstance(f.get('imports'), list) and all(isinstance(x, str) for x in f['imports']), wf,
                  'a Windows library needs its "imports" (run "xtalk_extensions.py pin")')
    if 'name' in f:
        _need(f['role'] == 'licence' and _safe_name(f['name']), wf, 'bad name %r' % (f['name'],))
    if 'extract' in f:
        _need(f['role'] == 'licence' and f['extract'] in EXTRACTS, wf,
              'extract must be one of %s, on a licence file' % ', '.join(EXTRACTS))


def _validate_extension(e, m, w):
    _need(isinstance(e, dict), w, 'every extension must be an object')
    we = '%s: extension %s' % (w, e.get('id'))
    _need(e.get('kind') in KINDS, we, 'kind must be one of %s' % ', '.join(KINDS))
    _need(isinstance(e.get('id'), str) and re.match(r'^[A-Za-z][A-Za-z0-9_.-]*$', e['id']), we, 'bad id')
    _need(_safe_name(e.get('folder')), we, 'bad folder %r' % (e.get('folder'),))
    main = e.get('main')
    _need(any(f['path'] == main and f['role'] == 'source' and 'repository' not in f for f in m['files']),
          we, 'main %r is not one of the member\'s source files' % (main,))
    _need(isinstance(e.get('probe'), str) and e['probe'].strip(), we, 'probe missing')
    _need('\t' not in e['probe'] and '\n' not in e['probe'], we, 'the probe must be one line without tabs')
    _need(isinstance(e.get('expect'), str) and '\t' not in e['expect'], we, 'expect missing')
    try:
        re.compile(e['expect'])
    except re.error as err:
        raise XtalkError('%s: expect: %s' % (we, err))
    requires = e.get('requires', [])
    _need(isinstance(requires, list) and all(isinstance(r, str) for r in requires), we, 'requires must be a list')
    if e['kind'] == 'lcb':
        _need(main.endswith('.lcb'), we, 'the main file of an lcb extension must be a .lcb')
        _need(not requires, we, 'the requires of an lcb extension come from its "use" clauses')
    else:
        # The IDE takes the id of a script library from its stack name and
        # loads it by "item 1 of <file name>" with "." as the delimiter, so
        # the stack name, the file name and the folder must agree and must
        # not contain dots.
        stack = e.get('stack')
        _need(isinstance(stack, str) and re.match(r'^[A-Za-z][A-Za-z0-9_-]*$', stack), we,
              'stack must be a name without dots')
        _need(e['id'] == stack and e['folder'] == stack, we, 'id and folder must equal the stack name')
        _need(main.endswith('.livecodescript'), we, 'the main file of an lcs extension must be a .livecodescript')
        for k in ('title', 'author'):
            _need(isinstance(e.get(k), str) and e[k], we, '%s missing' % k)
    if 'found_by' in e:
        # The prefix of the handlers the library's manifest.xml names
        # (lcs_manifest), by which the standalone builder's "Search for
        # required inclusions" finds the library in a stack that calls them
        _need(e['kind'] == 'lcs', we, 'found_by is for a script library: an lcb extension\'s handlers come from its module')
        _need(isinstance(e['found_by'], str) and re.match(r'^[A-Za-z][A-Za-z0-9_]*$', e['found_by']), we,
              'found_by must be the start of a handler name')


def posix_dirname(path):
    return path.rsplit('/', 1)[0] if '/' in path else ''


def member_files(member, role=None):
    return [f for f in member['files'] if role is None or f['role'] == role]


def library_platform(f):
    return f['path'].split('/')[-2]


def foreign_dlls(libraries, f):
    """The DLLs that f, one of a member's libraries, imports (as the
    manifest records) and that are neither a Windows system DLL nor another
    of those libraries for the same platform."""
    beside = {posix_basename(x['path']).lower() for x in libraries if library_platform(x) == library_platform(f)}
    return [d for d in f.get('imports') or [] if not is_system_dll(d) and d.lower() not in beside]


def file_source(member, f):
    """(repository, commit) a file is taken from."""
    return f.get('repository', member['repository']), f.get('commit', member['commit'])


def file_url(member, f):
    repo, commit = file_source(member, f)
    return RAW_URL % (repo, commit, urllib.parse.quote(f['path']))


def all_extensions(data):
    for m in data['members']:
        for e in m['extensions']:
            yield m, e


def dependency_order(data):
    """[(member, extension)]: every lcb extension first (in manifest order),
    then the lcs extensions, each after the ones it requires."""
    pairs = list(all_extensions(data))
    by_id = {e['id'].lower(): (m, e) for m, e in pairs}
    order, state = [], {}

    def visit(pair, trail):
        key = pair[1]['id'].lower()
        if state.get(key) == 'done':
            return
        if state.get(key) == 'visiting':
            raise XtalkError('circular requires: %s' % ' -> '.join(trail + [pair[1]['id']]))
        state[key] = 'visiting'
        for r in pair[1].get('requires', []):
            if r.lower() in by_id:
                visit(by_id[r.lower()], trail + [pair[1]['id']])
        state[key] = 'done'
        order.append(pair)

    for pair in [p for p in pairs if p[1]['kind'] == 'lcb'] + [p for p in pairs if p[1]['kind'] == 'lcs']:
        visit(pair, [])
    return order


def selected_platforms(data, platforms):
    if not platforms:
        return list(data['platforms'])
    chosen = []
    for item in platforms:
        for p in item.split(','):
            p = p.strip()
            if not p:
                continue
            if p not in data['platforms']:
                raise XtalkError('unknown platform id %s (the manifest has %s)' % (p, ', '.join(data['platforms'])))
            if p not in chosen:
                chosen.append(p)
    return [p for p in data['platforms'] if p in chosen]


def wanted_files(member, platforms):
    return [f for f in member['files'] if f['role'] != 'library' or library_platform(f) in platforms]


# Rewriting the manifest: two-space indentation like json.dump, but every
# entry of "files" and "extensions" on one line, as the file is written by
# hand, so that a pin changes only the values and diffs stay readable.
COMPACT_LISTS = ('files', 'extensions')


def dump_manifest(data):
    return _dump(data, 0, None) + '\n'


def _dump(value, level, key):
    pad = '  ' * level
    if isinstance(value, dict):
        if not value:
            return '{}'
        rows = ['%s  %s: %s' % (pad, json.dumps(k, ensure_ascii=False), _dump(v, level + 1, k))
                for k, v in value.items()]
        return '{\n' + ',\n'.join(rows) + '\n' + pad + '}'
    if isinstance(value, list):
        if not value:
            return '[]'
        if key in COMPACT_LISTS:
            rows = [pad + '  ' + json.dumps(x, ensure_ascii=False) for x in value]
        else:
            rows = [pad + '  ' + _dump(x, level + 1, None) for x in value]
        return '[\n' + ',\n'.join(rows) + '\n' + pad + ']'
    return json.dumps(value, ensure_ascii=False)


def write_manifest(path, data):
    text = dump_manifest(data)
    tmp = path + '.tmp'
    with open(tmp, 'w', encoding='utf-8', newline='\n') as f:
        f.write(text)
    os.replace(tmp, path)


# ---------------------------------------------------------------------------
# PE images (Windows DLLs): machine, imported DLLs and functions, exports

# What the headers of a PE image say of how it is loaded, by name: bits of
# the file's Characteristics and of the optional header's DllCharacteristics
PE_FILE_FLAGS = ((0x0020, 'large addresses'),)
PE_DLL_FLAGS = ((0x0020, 'high-entropy ASLR'), (0x0040, 'ASLR'), (0x0100, 'DEP'), (0x0400, 'no SEH'),
                (0x4000, 'control flow guard'), (0x8000, 'terminal server aware'))
PE_DEBUG_EX_DLLCHARACTERISTICS = 20


class PeInfo(object):
    __slots__ = ('machine', 'timestamp', 'imports', 'exports', 'linker', 'system', 'flags', 'sections')

    def __init__(self):
        self.machine = None
        self.timestamp = 0          # when it was linked, as the linker wrote it (seconds since 1970)
        self.imports = collections.OrderedDict()   # DLL name -> [function names; '#<n>' for ordinals]
        self.exports = set()
        self.linker = None          # (major, minor) of the optional header
        self.system = None          # (major, minor): the oldest Windows that loads it
        self.flags = []             # of PE_FILE_FLAGS, PE_DLL_FLAGS, 'SafeSEH' and 'CET'
        self.sections = []          # their names, in the order of the file


def pe_info(data, what='image'):
    """Parse a PE image's headers, import table, delay-load import table and
    export names. Raises XtalkError for anything that is not a valid PE."""
    def u16(off):
        return struct.unpack_from('<H', data, off)[0]

    def u32(off):
        return struct.unpack_from('<I', data, off)[0]

    def u64(off):
        return struct.unpack_from('<Q', data, off)[0]

    try:
        if data[:2] != b'MZ':
            raise ValueError('no MZ header')
        pe = u32(0x3c)
        if data[pe:pe + 4] != b'PE\0\0':
            raise ValueError('no PE signature')
        info = PeInfo()
        info.machine = u16(pe + 4)
        nsections = u16(pe + 6)
        info.timestamp = u32(pe + 8)
        optsize = u16(pe + 20)
        opt = pe + 24
        magic = u16(opt)
        # MajorLinkerVersion, MinorLinkerVersion: MSVC's link.exe writes
        # its toolset version (14.51 for Visual Studio 2026's first
        # toolset), GNU ld its own (2.41 for CoinXT's MinGW build)
        info.linker = (data[opt + 2], data[opt + 3])
        if magic == 0x10b:
            wide, image_base, dirs = False, u32(opt + 28), opt + 96
        elif magic == 0x20b:
            wide, image_base, dirs = True, u64(opt + 24), opt + 112
        else:
            raise ValueError('unknown optional header magic 0x%x' % magic)
        info.system = (u16(opt + 48), u16(opt + 50))
        info.flags = [name for bit, name in PE_FILE_FLAGS if u16(pe + 22) & bit] + \
                     [name for bit, name in PE_DLL_FLAGS if u16(opt + 70) & bit]
        ndirs = u32(dirs - 4)
        sections = []
        for i in range(nsections):
            s = opt + optsize + 40 * i
            vsize, va, rawsize, rawptr = struct.unpack_from('<IIII', data, s + 8)
            sections.append((va, max(vsize, rawsize), rawptr, rawsize))
            info.sections.append(data[s:s + 8].rstrip(b'\0').decode('latin-1'))

        def off(rva):
            for va, size, rawptr, rawsize in sections:
                if va <= rva < va + size:
                    if rva - va >= rawsize:
                        raise ValueError('RVA 0x%x is in uninitialised data' % rva)
                    return rva - va + rawptr
            raise ValueError('RVA 0x%x is outside every section' % rva)

        def cstr(rva):
            o = off(rva)
            end = data.index(b'\0', o)
            return data[o:end].decode('ascii')

        def thunks(rva):
            names = []
            if not rva:
                return names
            o = off(rva)
            step, flag = (8, 1 << 63) if wide else (4, 1 << 31)
            while True:
                v = u64(o) if wide else u32(o)
                if not v:
                    return names
                names.append('#%d' % (v & 0xffff) if v & flag else cstr((v & 0x7fffffff) + 2))
                o += step

        def add(dll, names):
            for known in info.imports:
                if known.lower() == dll.lower():
                    info.imports[known].extend(names)
                    return
            info.imports[dll] = list(names)

        if ndirs > 1:
            rva = u32(dirs + 8)
            if rva:
                o = off(rva)
                while True:
                    olt, _, _, name, first = struct.unpack_from('<IIIII', data, o)
                    if not (olt or name or first):
                        break
                    add(cstr(name), thunks(olt or first))
                    o += 20
        if ndirs > 13:
            rva = u32(dirs + 13 * 8)
            if rva:
                o = off(rva)
                while True:
                    attrs, name, _, _, names_rva = struct.unpack_from('<IIIII', data, o)
                    if not name:
                        break
                    # Old-style (attrs bit 0 clear) descriptors hold VAs
                    base = 0 if attrs & 1 else image_base
                    add(cstr(name - base), thunks(names_rva - base if names_rva else 0))
                    o += 32
        if ndirs > 0:
            rva = u32(dirs)
            if rva:
                o = off(rva)
                count, names_rva = u32(o + 24), u32(o + 32)
                if count:
                    n = off(names_rva)
                    for i in range(count):
                        info.exports.add(cstr(u32(n + 4 * i)))
        if ndirs > 6 and u32(dirs + 6 * 8):
            entry, size = u32(dirs + 6 * 8), u32(dirs + 6 * 8 + 4)
            for o in range(off(entry), off(entry) + size, 28):
                kind, length, _, raw = struct.unpack_from('<IIII', data, o + 12)
                if kind == PE_DEBUG_EX_DLLCHARACTERISTICS and length >= 4 and u32(raw) & 1:
                    info.flags.append('CET')
        if ndirs > 10 and u32(dirs + 10 * 8) and not wide:
            # IMAGE_LOAD_CONFIG_DIRECTORY32: its size, then SEHandlerTable
            o = off(u32(dirs + 10 * 8))
            if u32(o) >= 72 and u32(o + 64):
                info.flags.append('SafeSEH')
        return info
    except (ValueError, struct.error, IndexError, UnicodeDecodeError) as e:
        raise XtalkError('%s is not a valid PE image: %s' % (what, e))


def is_system_dll(name):
    n = name.lower()
    return n in SYSTEM_DLLS or n.startswith(SYSTEM_DLL_PREFIXES)


# ---------------------------------------------------------------------------
# Network

def _http_get(url, log, accept='application/octet-stream'):
    """Bytes at an HTTPS URL; transient errors are retried with backoff."""
    opener = urllib.request.build_opener(fetch_assets._HttpsOnlyRedirects())
    for attempt in range(1, fetch_assets.ATTEMPTS + 1):
        request = urllib.request.Request(url, headers={'User-Agent': fetch_assets.USER_AGENT, 'Accept': accept})
        try:
            with opener.open(request, timeout=HTTP_TIMEOUT) as response:
                if urllib.parse.urlsplit(response.geturl()).scheme != 'https':
                    raise XtalkError('%s ended at a non-HTTPS URL' % url)
                length = response.headers.get('Content-Length')
                body = response.read()
                if length and length.isdigit() and int(length) != len(body):
                    raise OSError('connection closed after %d of %s bytes' % (len(body), length))
                return body
        except urllib.error.HTTPError as e:
            if e.code in (408, 425, 429) or e.code >= 500:
                problem = 'HTTP %d %s' % (e.code, e.reason)
            else:
                raise HttpError(e.code, 'HTTP %d %s for %s' % (e.code, e.reason, url))
        except fetch_assets.AssetError as e:
            raise XtalkError(str(e))
        except (urllib.error.URLError, OSError, http.client.HTTPException) as e:
            problem = str(getattr(e, 'reason', e))
        if attempt == fetch_assets.ATTEMPTS:
            raise XtalkError('download of %s failed: %s' % (url, problem))
        delay = fetch_assets.DELAYS[attempt - 1]
        log('  %s: %s; retrying in %d s' % (url, problem, delay))
        time.sleep(delay)
    raise XtalkError('download of %s failed' % url)


def resolve_commit(repository, ref, log):
    """Full commit SHA-1 of ref (a branch, a tag, HEAD for the default
    branch, or a full SHA-1) in github.com/<repository>. A SHA-1, and any
    answer of the GitHub API, must be on the default branch (see
    on_default_branch); a branch or tag that git ls-remote resolves is a
    ref of the repository itself."""
    if _is_sha1(ref):
        return on_default_branch(repository, ref, log)
    git = shutil.which('git')
    if git:
        url = 'https://github.com/%s.git' % repository
        patterns = ['HEAD'] if ref == 'HEAD' else ['refs/heads/' + ref, 'refs/tags/' + ref, 'refs/tags/' + ref + '^{}']
        try:
            p = subprocess.run([git, 'ls-remote', url] + patterns, stdout=subprocess.PIPE,
                               stderr=subprocess.PIPE, timeout=180,
                               env=dict(os.environ, GIT_TERMINAL_PROMPT='0'))
        except (OSError, subprocess.SubprocessError) as e:
            p = None
            log('  git ls-remote %s failed (%s); asking the GitHub API' % (url, e))
        if p is not None and p.returncode == 0:
            refs = {}
            for line in p.stdout.decode('utf-8', 'replace').splitlines():
                parts = line.split('\t')
                if len(parts) == 2 and _is_sha1(parts[0]):
                    refs[parts[1]] = parts[0]
            for name in ('HEAD', 'refs/tags/%s^{}' % ref, 'refs/heads/' + ref, 'refs/tags/' + ref):
                if name in refs and (name == 'HEAD') == (ref == 'HEAD'):
                    return refs[name]
            raise XtalkError('%s has no branch or tag %s' % (url, ref))
        if p is not None:
            log('  git ls-remote %s failed (%s); asking the GitHub API'
                % (url, p.stderr.decode('utf-8', 'replace').strip()))
    body = _http_get(API_COMMIT_URL % (repository, urllib.parse.quote(ref, safe='')), log,
                     accept='application/vnd.github.sha')
    sha = body.decode('ascii', 'replace').strip()
    if not _is_sha1(sha):
        raise XtalkError('the GitHub API gave no commit for %s %s' % (repository, ref))
    # The API also resolves a short SHA-1, to any commit of the fork network
    return on_default_branch(repository, sha, log)


_compare_status = {}


def default_branch_status(repository, commit, log):
    """How commit relates to the head of the default branch of
    github.com/<repository>, from one call of the GitHub compare API:
    'identical' or 'ahead' (ON_DEFAULT_BRANCH) when the default branch is
    at it or after it, 'behind' or 'diverged' when it is not on the
    default branch, or a note when the API answers 404 (no history in
    common, or no such commit). The answer is kept for the rest of the
    run, so that pin asks once per commit."""
    key = (repository.lower(), commit)
    if key not in _compare_status:
        try:
            body = _http_get(API_COMPARE_URL % (repository, commit), log, accept='application/vnd.github+json')
        except HttpError as e:
            if e.code not in (404, 422):
                raise
            status = 'HTTP %d, no history in common or no such commit' % e.code
        else:
            try:
                status = json.loads(body.decode('utf-8')).get('status')
            except (ValueError, AttributeError):
                status = None
        _compare_status[key] = status
    return _compare_status[key]


def on_default_branch(repository, commit, log):
    """commit, if the default branch of github.com/<repository> is at it or
    after it; else raise. raw.githubusercontent.com/<repository>/<commit>/
    and the commits API serve every commit of the repository's fork
    network, so a commit pushed to anybody's fork, or the head of an
    unmerged pull request, downloads under the member's name: pinned, it
    would ship as the member's code (the SHA-256s only prove that it is
    what was pinned), and in a manifest diff its SHA-1 looks like any
    other. A name that git ls-remote resolved is a ref of the repository
    itself and needs no check here (cmd_pin still wants it on the default
    branch, so that it stays reachable)."""
    status = default_branch_status(repository, commit, log)
    if status not in ON_DEFAULT_BRANCH:
        raise XtalkError('%s is not on the default branch of github.com/%s (compare: %s); it may be a '
                         'commit of a fork or an unmerged pull request. Pin a branch or tag of the '
                         'repository by name (--ref NAME, with --allow-off-branch if it is not on the '
                         'default branch)' % (commit, repository, status))
    return commit


# ---------------------------------------------------------------------------
# MANIFEST.sha256 (the members' list of their native libraries)

def parse_sha256_list(data, what):
    """{relative path: sha256} from sha256sum output; CR, blank lines, '#'
    comments and the binary-mode '*' are tolerated (a CRLF checkout of the
    file must parse the same as the LF blob)."""
    out = {}
    for n, line in enumerate(data.decode('utf-8', 'replace').splitlines(), 1):
        line = line.strip().rstrip('\r')
        if not line or line.startswith('#'):
            continue
        m = re.match(r'^([0-9a-fA-F]{64}) [ *](.+)$', line)
        if not m:
            raise XtalkError('%s line %d is not "<sha256>  <path>": %r' % (what, n, line))
        out[m.group(2).strip().replace('\\', '/').lstrip('./')] = m.group(1).lower()
    return out


def check_code_manifest(member, data, platforms_all, checked_platforms):
    """Compare the member's libraries with its MANIFEST.sha256 (data): each
    library of checked_platforms must be listed with its pinned SHA-256, and
    every listed file of a platform the manifest takes must be taken."""
    cm = member_files(member, 'code-manifest')[0]
    code_dir = posix_dirname(cm['path'])
    listed = parse_sha256_list(data, '%s %s' % (member['name'], cm['path']))
    taken = {}
    for f in member_files(member, 'library'):
        taken[f['path'][len(code_dir) + 1:]] = f
    problems, notes = [], []
    for rel, f in sorted(taken.items()):
        if library_platform(f) not in checked_platforms:
            continue
        if rel not in listed:
            problems.append('%s is not in %s' % (f['path'], cm['path']))
        elif listed[rel] != f['sha256']:
            problems.append('%s: %s lists SHA-256 %s, the pin is %s' % (f['path'], cm['path'], listed[rel], f['sha256']))
    for rel in sorted(listed):
        if rel in taken:
            continue
        if rel.split('/')[0] in platforms_all:
            problems.append('%s lists %s/%s, which xtalk-extensions.json does not take; add it to "files"'
                            % (cm['path'], code_dir, rel))
        else:
            notes.append('%s lists %s/%s for a platform id that is not in "platforms"' % (cm['path'], code_dir, rel))
    if problems:
        raise XtalkError('%s at %s: %s' % (member['name'], member['commit'][:12], '; '.join(problems)))
    return notes


# ---------------------------------------------------------------------------
# Checks on sources

def lcb_module_id(text):
    m = re.search(r'^\s*(?:library|widget|module)\s+([A-Za-z0-9_.]+)\s*$', text, re.M)
    return m.group(1) if m else None


def lcs_header(data):
    """The stack name in a 'script "<name>"' first line, or None."""
    text = data[3:] if data.startswith(b'\xef\xbb\xbf') else data
    first = text.split(b'\n', 1)[0].rstrip(b'\r')
    m = re.match(rb'^\s*script\s+"([^"]*)"\s*$', first, re.I)
    return m.group(1).decode('utf-8', 'replace') if m else None


def check_sources(member, contents):
    """Raise if a pinned source no longer matches its extension entry
    (module id of an lcb, script header name of an lcs)."""
    for e in member['extensions']:
        data = contents[e['main']]
        if e['kind'] == 'lcb':
            found = lcb_module_id(data.decode('utf-8', 'replace'))
            if found != e['id']:
                raise XtalkError('%s: %s declares module %s, the manifest says %s (the folder name and '
                                 'the id users see follow it; update the extension entry)'
                                 % (member['name'], e['main'], found, e['id']))
        else:
            name = lcs_header(data)
            if name is not None and name.lower() != e['stack'].lower():
                raise XtalkError('%s: %s starts with script "%s", the manifest says stack %s'
                                 % (member['name'], e['main'], name, e['stack']))


# ---------------------------------------------------------------------------
# pin

def pin_member(data, member, commit, cache, log):
    """Point member at commit and re-hash its files. Returns a list of
    (path, old sha256, new sha256) for the files that changed."""
    old_commit = member['commit']
    member['commit'] = commit
    contents, changes = {}, []
    for f in member['files']:
        url = file_url(member, f)
        body = _http_get(url, log)
        digest = hashlib.sha256(body).hexdigest()
        if f.get('sha256') != digest:
            changes.append((f['path'], f.get('sha256') or '-', digest))
        f['sha256'] = digest
        f['size'] = len(body)
        if f['role'] == 'library':
            platform = library_platform(f)
            if platform in WINDOWS_PLATFORMS:
                info = pe_info(body, '%s %s' % (member['name'], f['path']))
                if info.machine != WINDOWS_PLATFORMS[platform]:
                    raise XtalkError('%s %s: PE machine 0x%04x, expected 0x%04x for %s'
                                     % (member['name'], f['path'], info.machine,
                                        WINDOWS_PLATFORMS[platform], platform))
                f['imports'] = list(info.imports)
            else:
                f.pop('imports', None)
        if 'repository' not in f:
            contents[f['path']] = body
        if cache:
            _store(cache_file(cache, member, f), body)
        log('  %-52s %10d  %s' % (f['path'] if 'repository' not in f else
                                  '%s:%s' % (f['repository'], f['path']), len(body), digest[:16]))
    vf = member['version_from']
    m = re.search(vf['pattern'], contents[vf['path']].decode('utf-8', 'replace'), re.M)
    if not m:
        raise XtalkError('%s: version_from.pattern does not match %s at %s' % (member['name'], vf['path'], commit))
    member['version'] = m.group(1)
    cms = member_files(member, 'code-manifest')
    if cms:
        for note in check_code_manifest(member, contents[cms[0]['path']], data['platforms'], data['platforms']):
            log('  note: ' + note)
    check_sources(member, contents)
    if old_commit and old_commit != commit:
        log('  %s: %s -> %s' % (member['name'], old_commit[:12], commit[:12]))
    return changes


def _store(path, body):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    tmp = path + '.part'
    with open(tmp, 'wb') as f:
        f.write(body)
    os.replace(tmp, path)


def cmd_pin(args, log=print):
    data = load_manifest(args.manifest, pinned=False)
    members = data['members']
    if args.member:
        wanted = {n.lower() for n in args.member}
        unknown = wanted - {m['name'].lower() for m in members}
        if unknown:
            raise XtalkError('unknown member: %s' % ', '.join(sorted(unknown)))
        members = [m for m in members if m['name'].lower() in wanted]
    if args.ref and len(members) != 1:
        raise XtalkError('--ref needs exactly one --member')
    cache = cache_dir(args.repo, args.cache) if not args.no_cache else None
    total = 0
    for m in members:
        ref = args.ref or 'HEAD'
        commit = resolve_commit(m['repository'], ref, log)
        log('%s: %s %s is %s' % (m['name'], m['repository'], ref, commit))
        # The pinned files are fetched live from raw.githubusercontent.com,
        # so the commit must stay reachable for as long as a release that
        # pins it may be rebuilt. The members publish by fast-forwarding
        # their default branch, never force-pushed, so its commits stay; a
        # commit reachable only from another branch, or from a tag, which
        # can be moved, disappears when that goes. (A SHA-1, and a ref the
        # GitHub API resolved, were checked by resolve_commit already.)
        if ref != 'HEAD' and not args.allow_off_branch:
            status = default_branch_status(m['repository'], commit, log)
            if status not in ON_DEFAULT_BRANCH:
                raise XtalkError('%s: %s (%s) is not on the default branch of github.com/%s (compare: %s); '
                                 'it can disappear when its branch is deleted or its tag is moved. Pin a '
                                 'commit of the default branch, or pass --allow-off-branch to pin it anyway'
                                 % (m['name'], commit, ref, m['repository'], status))
        changes = pin_member(data, m, commit, cache, log)
        log('  version %s; %d file(s) changed' % (m['version'], len(changes)))
        total += len(changes)
    validate(data, args.manifest, pinned=True)
    with open(args.manifest, encoding='utf-8') as f:
        before = f.read()
    after = dump_manifest(data)
    if before == after:
        log('%s is unchanged' % args.manifest)
    else:
        write_manifest(args.manifest, data)
        log('rewrote %s (%d file hash(es) changed); review and commit it' % (args.manifest, total))
    return 0


# ---------------------------------------------------------------------------
# fetch

def cache_dir(repo_root=None, override=None, assets_cache=None):
    """--cache, else OXT_XTALK_CACHE, else the xtalk folder of the
    external-assets cache (assets_cache, else fetch_assets' own default:
    OXT_ASSETS_CACHE, else <repo>/prebuilt/fetched-assets). The CLI and
    package.py must agree, or 'fetch' online and then 'package.py
    --offline' look in different folders when OXT_ASSETS_CACHE is set."""
    if override:
        return os.path.abspath(override)
    env = os.environ.get(CACHE_ENV)
    if env:
        return os.path.abspath(env)
    if not assets_cache:
        assets_cache = fetch_assets.cache_dir(repo_root)
    return os.path.join(os.path.abspath(assets_cache), 'xtalk')


def cache_file(cache, member, f):
    repo, commit = file_source(member, f)
    return os.path.join(cache, repo.split('/')[1], commit, *f['path'].split('/'))


def fetch(data, cache, offline=False, platforms=None, members=None, log=print):
    """Make sure every pinned file (of the given platforms and members) is
    in the cache and verified. Returns {(member name, repository, path):
    local file}."""
    platforms = platforms or list(data['platforms'])
    local = {}
    for m in data['members']:
        if members and m['name'].lower() not in members:
            continue
        downloaded = cached = 0
        for f in wanted_files(m, platforms):
            path = cache_file(cache, m, f)
            if os.path.isfile(path):
                problem = fetch_assets.check_file(f, path)
                if problem is None:
                    local[(m['name'], file_source(m, f)[0], f['path'])] = path
                    cached += 1
                    continue
                log('%s %s: the cached file does not match the pin (%s); deleting it' % (m['name'], f['path'], problem))
                os.remove(path)
            asset = collections.OrderedDict([('id', '%s %s' % (m['name'], f['path'])), ('url', file_url(m, f)),
                                             ('sha256', f['sha256']), ('size', f['size'])])
            try:
                got = fetch_assets.fetch(asset, os.path.dirname(path), offline, log)
            except fetch_assets.AssetError as e:
                raise XtalkError(str(e))
            if os.path.normcase(os.path.abspath(got)) != os.path.normcase(os.path.abspath(path)):
                raise XtalkError('%s %s was saved as %s, expected %s' % (m['name'], f['path'], got, path))
            local[(m['name'], file_source(m, f)[0], f['path'])] = path
            downloaded += 1
        cms = member_files(m, 'code-manifest')
        if cms:
            with open(local[(m['name'], m['repository'], cms[0]['path'])], 'rb') as fh:
                check_code_manifest(m, fh.read(), data['platforms'], platforms)
        log('%s %s at %s: %d file(s) verified%s' % (m['name'], m['version'], m['commit'][:12],
                                                     downloaded + cached,
                                                     ' (%d downloaded)' % downloaded if downloaded else ''))
    return local


def fetch_sources(data, cache, offline=False, log=print):
    """Make sure the 'source' files of every member are in the cache and
    verified, and nothing else: the text dictionary's docs build reads the
    extensions' doc comments and needs no native library. Returns
    {(member name, path): local file}."""
    local = {}
    for m in data['members']:
        for f in member_files(m, 'source'):
            path = cache_file(cache, m, f)
            if os.path.isfile(path) and fetch_assets.check_file(f, path) is None:
                local[(m['name'], f['path'])] = path
                continue
            if os.path.isfile(path):
                os.remove(path)
            asset = collections.OrderedDict([('id', '%s %s' % (m['name'], f['path'])), ('url', file_url(m, f)),
                                             ('sha256', f['sha256']), ('size', f['size'])])
            try:
                got = fetch_assets.fetch(asset, os.path.dirname(path), offline, log)
            except fetch_assets.AssetError as e:
                raise XtalkError(str(e))
            if os.path.normcase(os.path.abspath(got)) != os.path.normcase(os.path.abspath(path)):
                raise XtalkError('%s %s was saved as %s, expected %s' % (m['name'], f['path'], got, path))
            local[(m['name'], f['path'])] = path
    return local


def cmd_fetch(args, log=print):
    data = load_manifest(args.manifest)
    platforms = selected_platforms(data, args.platforms)
    members = _member_filter(data, args.member)
    cache = cache_dir(args.repo, args.cache)
    log('xTalk extensions cache: %s' % cache)
    fetch(data, cache, args.offline, platforms, members, log)
    return 0


def _member_filter(data, names):
    if not names:
        return None
    wanted = {n.lower() for n in names}
    unknown = wanted - {m['name'].lower() for m in data['members']}
    if unknown:
        raise XtalkError('unknown member: %s' % ', '.join(sorted(unknown)))
    return wanted


# ---------------------------------------------------------------------------
# build

def lc_compile_path(bin_dir):
    for name in ('lc-compile.exe', 'lc-compile'):
        path = os.path.join(bin_dir, name)
        if os.path.isfile(path):
            return path
    raise XtalkError('no lc-compile in %s' % bin_dir)


def _lci_snapshot(folder):
    out = {}
    for name in os.listdir(folder):
        st = os.stat(os.path.join(folder, name))
        out[name] = (st.st_size, st.st_mtime)
    return out


def _rmtree(path):
    # Read-only files (a copy of a read-only checkout, say) are made
    # writable and removed again; onerror is deprecated from Python 3.12
    def retry(func, p, error):
        try:
            os.chmod(p, stat.S_IWRITE)
            func(p)
        except OSError:
            raise error
    if sys.version_info >= (3, 12):
        shutil.rmtree(path, onexc=retry)
    else:
        shutil.rmtree(path, onerror=lambda func, p, exc_info: retry(func, p, exc_info[1]))


def extract_leading_comment(data, what):
    text = data.decode('utf-8', 'replace').replace('\r\n', '\n')
    stripped = text.lstrip()
    if not stripped.startswith('/*') or '*/' not in stripped:
        raise XtalkError('%s does not start with a /* ... */ comment' % what)
    return stripped[:stripped.index('*/') + 2] + '\n'


def _xml(text):
    return (text.replace('&', '&amp;').replace('<', '&lt;').replace('>', '&gt;')
            .replace('"', '&quot;'))


# A handler a script library defines for any script to call: "on",
# "command" or "function" at the start of a line, not "private"
_LCS_PUBLIC_HANDLER = re.compile(r'^[ \t]*(?:on|command|function)[ \t]+([A-Za-z_][A-Za-z0-9_]*)', re.M | re.I)


def lcs_found_by_handlers(e, script):
    """The handlers a script library's manifest names, so that the IDE's
    standalone builder finds the library in a stack that calls them
    ("Search for required inclusions": revsblibrary oxtCheckObject, through
    oxtIDEExtensionLibraryHandlers): every public handler of script (the
    library's bytes) whose name begins with e["found_by"], in the order the
    script defines them, each once. Empty when e has no "found_by"; an
    error when it has one that names no handler (a renamed library would
    otherwise drop out of the search unseen)."""
    prefix = e.get('found_by')
    if not prefix:
        return []
    text = script.decode('utf-8', 'replace') if isinstance(script, bytes) else script
    names, seen = [], set()
    for name in _LCS_PUBLIC_HANDLER.findall(text):
        if name.lower().startswith(prefix.lower()) and name.lower() not in seen:
            seen.add(name.lower())
            names.append(name)
    if not names:
        raise XtalkError('%s: found_by %r names no public handler of %s' % (e['id'], prefix, e['main']))
    return names


def lcs_manifest(member, e, script=None):
    """manifest.xml of a script library, in the element order LiveCode's
    extension-utils writes (extensionGenerateManifestForLCSExtension),
    with a <handler> for each of lcs_found_by_handlers(e, script)."""
    lines = ['<package version="0.0">',
             '  <name>%s</name>' % _xml(e['stack']),
             '  <title>%s</title>' % _xml(e['title']),
             '  <author>%s</author>' % _xml(e['author']),
             '  <version>%s</version>' % _xml(member['version']),
             '  <type>library</type>',
             '  <license>community</license>']
    for r in e.get('requires', []):
        lines.append('  <requires name="%s"/>' % _xml(r))
    if e.get('found_by'):
        if script is None:
            raise XtalkError('%s: the manifest of a library with found_by needs its script' % e['id'])
        for h in lcs_found_by_handlers(e, script):
            lines.append('  <handler name="%s"/>' % _xml(h))
    lines.append('</package>')
    return ('\n'.join(lines) + '\n').encode('utf-8')


def wrap_lcs(data, stack, what):
    """The script library as shipped: the pinned bytes with a script header
    if there is none, plus LCS_WRAPPER, or the bytes unchanged if the
    library handles both messages itself."""
    header = lcs_header(data)
    if header is not None and header.lower() != stack.lower():
        raise XtalkError('%s starts with script "%s", the manifest says stack %s' % (what, header, stack))
    text = data.decode('utf-8', 'replace')
    has_init = re.search(r'^\s*(?:on|command)\s+extensionInitialize\b', text, re.M | re.I) is not None
    has_fini = re.search(r'^\s*(?:on|command)\s+extensionFinalize\b', text, re.M | re.I) is not None
    if has_init != has_fini:
        raise XtalkError('%s handles only one of extensionInitialize and extensionFinalize' % what)
    out = data
    if header is None:
        bom = b'\xef\xbb\xbf' if data.startswith(b'\xef\xbb\xbf') else b''
        out = bom + ('script "%s"\n' % stack).encode('ascii') + data[len(bom):]
    if not has_init:
        if not out.endswith(b'\n'):
            out += b'\n'
        out += LCS_WRAPPER.encode('ascii')
    return out, header is None, not has_init


def build(data, bin_dir, out, cache, platforms=None, offline=False, log=print):
    """Fetch, compile and assemble every extension into out. Returns a
    summary dict (see the end of this function)."""
    platforms = platforms or list(data['platforms'])
    bin_dir = os.path.abspath(bin_dir)
    lc_compile = lc_compile_path(bin_dir)
    lci_dir = os.path.join(bin_dir, 'modules', 'lci')
    if not os.path.isdir(lci_dir) or not any(n.endswith('.lci') for n in os.listdir(lci_dir)):
        raise XtalkError('%s has no module interfaces (*.lci)' % lci_dir)
    out = os.path.abspath(out)
    local = fetch(data, cache, offline, platforms, None, log)
    os.makedirs(out, exist_ok=True)

    # Clear what this tool made before: the folders the old stamp lists and
    # the folders of the current manifest. Nothing else in out is touched.
    owned = {e['folder'] for _, e in all_extensions(data)}
    stamp = os.path.join(out, STAMP_NAME)
    if os.path.isfile(stamp):
        with open(stamp, encoding='utf-8', errors='replace') as f:
            for line in f:
                first = line.rstrip('\r\n').split('\t')[0]
                if line.strip() and not line.startswith('#') and _safe_name(first):
                    owned.add(first)
        os.remove(stamp)
    for name in os.listdir(out):
        path = os.path.join(out, name)
        if os.path.isdir(path) and (name in owned or name.startswith('.building-')):
            _rmtree(path)

    lci_before = _lci_snapshot(lci_dir)
    scratch = tempfile.mkdtemp(prefix='oxt-xtalk-lci-')
    built = []
    try:
        for m, e in dependency_order(data):
            log('')
            log('%s (%s, %s %s)' % (e['folder'], e['kind'], m['name'], m['version']))
            tmp = os.path.join(out, '.building-' + e['folder'])
            os.makedirs(tmp)
            main_path = local[(m['name'], m['repository'], e['main'])]
            with open(main_path, 'rb') as f:
                main_data = f.read()
            if e['kind'] == 'lcb':
                _build_lcb(m, e, tmp, main_data, lc_compile, lci_dir, scratch, log)
                for f in member_files(m, 'library'):
                    platform = library_platform(f)
                    if platform not in platforms:
                        continue
                    dest = os.path.join(tmp, 'code', platform)
                    os.makedirs(dest, exist_ok=True)
                    shutil.copyfile(local[(m['name'], m['repository'], f['path'])],
                                    os.path.join(dest, posix_basename(f['path'])))
                for platform in WINDOWS_PLATFORMS:
                    folder = os.path.join(tmp, 'code', platform)
                    if platform in platforms and os.path.isdir(folder):
                        _check_recorded_imports(m, folder, platform)
            else:
                shipped, headed, wrapped = wrap_lcs(main_data, e['stack'], '%s %s' % (m['name'], e['main']))
                if lcs_header(shipped) is None:
                    raise XtalkError('%s: the shipped script has no script header' % e['folder'])
                with open(os.path.join(tmp, e['stack'] + '.livecodescript'), 'wb') as f:
                    f.write(shipped)
                with open(os.path.join(tmp, 'manifest.xml'), 'wb') as f:
                    f.write(lcs_manifest(m, e, main_data))
                log('  %s.livecodescript: %s%s' % (e['stack'], 'script header added, ' if headed else '',
                                                    'extensionInitialize/extensionFinalize appended'
                                                    if wrapped else 'load handlers already present'))
            _add_licences(m, tmp, local)
            final = os.path.join(out, e['folder'])
            os.rename(tmp, final)
            files = []
            for dirpath, dirnames, filenames in os.walk(final):
                dirnames.sort()
                for name in sorted(filenames):
                    files.append(os.path.relpath(os.path.join(dirpath, name), out).replace(os.sep, '/'))
            built.append(collections.OrderedDict([
                ('folder', e['folder']), ('kind', e['kind']), ('id', e['id']), ('member', m['name']),
                ('version', m['version']), ('repository', m['repository']), ('commit', m['commit']),
                ('probe', e['probe']), ('expect', e['expect']), ('requires', list(e.get('requires', []))),
                ('stack', e.get('stack', '')), ('files', files)]))
            log('  %d files' % len(files))
    finally:
        shutil.rmtree(scratch, ignore_errors=True)
    if _lci_snapshot(lci_dir) != lci_before:
        raise XtalkError('%s changed while compiling; lc-compile must write the interfaces elsewhere' % lci_dir)

    _write_stamp(stamp, built, platforms)
    return collections.OrderedDict([
        ('out', out), ('stamp', STAMP_NAME), ('extensions', built), ('platforms', platforms),
    ])


def posix_basename(path):
    return path.rsplit('/', 1)[-1]


def _sha256_file(path):
    return fetch_assets.file_digest(path)[0]


def _check_recorded_imports(member, folder, platform):
    """The DLLs a library imports must be the ones the manifest records,
    which validate checks against what Windows has."""
    for f in member_files(member, 'library'):
        if library_platform(f) != platform:
            continue
        with open(os.path.join(folder, posix_basename(f['path'])), 'rb') as fh:
            actual = pe_info(fh.read(), f['path']).imports
        if sorted(x.lower() for x in actual) != sorted(x.lower() for x in f['imports']):
            raise XtalkError('%s %s imports %s, the manifest records %s; run "xtalk_extensions.py pin"'
                             % (member['name'], f['path'], ', '.join(actual), ', '.join(f['imports'])))


def _build_lcb(member, e, folder, source, lc_compile, lci_dir, scratch, log):
    # The source goes next to module.lcm under its own name, and lc-compile
    # runs in that folder with relative paths: module.lcm embeds the source
    # path exactly as given, so the module is the same wherever it is built
    # and the IDE finds the source that matches it. --interface keeps the
    # .lci out of --modulepath (lc-compile writes it into the first
    # --modulepath otherwise). No -Werror: org.openxtalk.box2dxt has a digit
    # in a namespace component, which is a warning that cannot be fixed
    # without changing the id.
    name = posix_basename(e['main'])
    with open(os.path.join(folder, name), 'wb') as f:
        f.write(source)
    cmd = [lc_compile, '--modulepath', lci_dir, '--interface', os.path.join(scratch, e['id'] + '.lci'),
           '--manifest', 'manifest.xml', '--output', 'module.lcm', name]
    try:
        p = subprocess.run(cmd, cwd=folder, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=600)
    except (OSError, subprocess.SubprocessError) as err:
        raise XtalkError('%s: could not run %s: %s' % (e['folder'], lc_compile, err))
    output = p.stdout.decode('utf-8', 'replace').strip()
    for line in output.splitlines():
        log('  lc-compile: ' + line.rstrip())
    if p.returncode != 0:
        raise XtalkError('%s: lc-compile failed with exit code %d' % (e['folder'], p.returncode))
    for produced in ('module.lcm', 'manifest.xml'):
        if not os.path.isfile(os.path.join(folder, produced)):
            raise XtalkError('%s: lc-compile wrote no %s' % (e['folder'], produced))
    try:
        root = ET.parse(os.path.join(folder, 'manifest.xml')).getroot()
    except ET.ParseError as err:
        raise XtalkError('%s: manifest.xml: %s' % (e['folder'], err))
    if root.tag != 'package' or (root.findtext('name') or '') != e['id']:
        raise XtalkError('%s: manifest.xml names %r, expected %s' % (e['folder'], root.findtext('name'), e['id']))
    if (root.findtext('version') or '') != member['version']:
        raise XtalkError('%s: manifest.xml has version %r, the manifest %s'
                         % (e['folder'], root.findtext('version'), member['version']))
    log('  compiled %s: module.lcm %d bytes, %d handlers'
        % (name, os.path.getsize(os.path.join(folder, 'module.lcm')), len(root.findall('handler'))))


def _add_licences(member, folder, local):
    dest = os.path.join(folder, LICENCE_DIR)
    os.makedirs(dest, exist_ok=True)
    for f in member_files(member, 'licence'):
        repo, commit = file_source(member, f)
        target = os.path.join(dest, f.get('name') or posix_basename(f['path']))
        if os.path.exists(target):
            raise XtalkError('%s: two licence files are named %s; give one a "name"'
                             % (member['name'], os.path.basename(target)))
        path = local[(member['name'], repo, f['path'])]
        if f.get('extract') == 'leading-comment':
            with open(path, 'rb') as fh:
                comment = extract_leading_comment(fh.read(), f['path'])
            text = ('The licence notice at the top of %s in github.com/%s at commit %s,\n'
                    'which is compiled into the native libraries of this extension:\n\n%s'
                    % (f['path'], repo, commit, comment))
            with open(target, 'wb') as fh:
                fh.write(text.encode('utf-8'))
        else:
            shutil.copyfile(path, target)


def _write_stamp(path, built, platforms):
    lines = [
        '# xTalk Suite extensions bundled with OXT-Beyond',
        '#',
        '# Built by tools/oxt/xtalk_extensions.py from tools/oxt/xtalk-extensions.json',
        '# in the OXT-Beyond repository. Each extension comes unchanged from its',
        '# repository at the commit below (script libraries get a script header if',
        '# they have none and an extensionInitialize/extensionFinalize pair; LCB',
        '# libraries are compiled with this release\'s lc-compile). The licence',
        '# files of each extension are in its licenses folder; THIRD-PARTY-NOTICES.md',
        '# at the root of the program folder lists what each one contains.',
        '#',
        '# Native library platforms: %s' % ', '.join(platforms),
        '#',
        '# folder\tkind\tid\tmember\tversion\tsource',
    ]
    for b in built:
        lines.append('\t'.join([b['folder'], b['kind'], b['id'], b['member'], b['version'],
                                'https://github.com/%s/tree/%s' % (b['repository'], b['commit'])]))
    lines.append('#')
    lines.append('# No library needs a DLL that Windows itself does not have.')
    with open(path, 'wb') as f:
        f.write(('\r\n'.join(lines) + '\r\n').encode('utf-8'))


def cmd_build(args, log=print):
    data = load_manifest(args.manifest)
    platforms = selected_platforms(data, args.platforms)
    cache = cache_dir(args.repo, args.cache)
    log('xTalk extensions cache: %s' % cache)
    t0 = time.time()
    result = build(data, args.bin, args.out, cache, platforms, args.offline, log)
    log('')
    log('built %d extensions into %s in %.0f s' % (len(result['extensions']), result['out'], time.time() - t0))
    if args.summary_json:
        with open(args.summary_json, 'w', encoding='utf-8', newline='\n') as f:
            json.dump(result, f, indent=2)
            f.write('\n')
    return 0


# ---------------------------------------------------------------------------
# export

# Every entry of the export zip gets this date (the earliest a zip can
# hold), so the zip depends only on the pinned files, not on when they
# were downloaded
EXPORT_DATE = (1980, 1, 1, 0, 0, 0)
EXPORT_README = '''xTalk Suite extension sources of an OXT-Beyond release
=====================================================

Every file that tools/oxt/xtalk-extensions.json (the copy in this zip)
pins, exactly as tools/oxt/xtalk_extensions.py downloaded and verified it
from https://raw.githubusercontent.com/<repository>/<commit>/<path>, in the
layout of its download cache: <repository name>/<commit>/<path>.

The packages fetch these files from the member repositories when they are
made. This copy keeps a release reproducible if a member repository later
loses a pinned commit (a rewritten history, a renamed or private
repository). To rebuild the release, check out its tag, extract this zip
into an empty folder and package with that folder as the cache, offline:

  package-windows.ps1 -XtalkCache <folder> ...     (tools/ci)
  python tools/oxt/package.py --xtalk-cache <folder> --offline ...
  python tools/oxt/xtalk_extensions.py build --cache <folder> --offline ...

Every file is still checked against the size and SHA-256 in the manifest.
The licence of each file is that of its repository (see its licenses/
folder in the program's Extensions folder and THIRD-PARTY-NOTICES.md).
'''


def export_entries(data, cache):
    """[(name in the zip, local file)] for every pinned file, sorted and
    without duplicates (two members may pin the same file, OpenSSL's
    licence text)."""
    entries = {}
    for m in data['members']:
        for f in m['files']:
            path = cache_file(cache, m, f)
            name = os.path.relpath(path, cache).replace(os.sep, '/')
            entries.setdefault(name, path)
    return sorted(entries.items())


def _zip_info(name):
    zi = zipfile.ZipInfo(name, date_time=EXPORT_DATE)
    zi.compress_type = zipfile.ZIP_DEFLATED
    zi.create_system = 3
    zi.external_attr = (0o100644 & 0xFFFF) << 16
    return zi


def export(data, manifest_bytes, cache, out, offline=False, log=print):
    """Fetch every pinned file and write out (a zip). Returns (files,
    bytes of the files, sha256 of the zip)."""
    fetch(data, cache, offline, None, None, log)
    entries = export_entries(data, cache)
    out = os.path.abspath(out)
    os.makedirs(os.path.dirname(out), exist_ok=True)
    tmp = out + '.part'
    total = 0
    with zipfile.ZipFile(tmp, 'w', compression=zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        # The manifest with LF line endings, as git stores it, so that a
        # CRLF checkout exports the same zip
        z.writestr(_zip_info('xtalk-extensions.json'), manifest_bytes.replace(b'\r\n', b'\n'))
        z.writestr(_zip_info('README.txt'), EXPORT_README.encode('utf-8'))
        for name, path in entries:
            with open(path, 'rb') as src, z.open(_zip_info(name), 'w') as dst:
                while True:
                    b = src.read(1 << 20)
                    if not b:
                        break
                    dst.write(b)
                    total += len(b)
    os.replace(tmp, out)
    return len(entries), total, _sha256_file(out)


def cmd_export(args, log=print):
    data = load_manifest(args.manifest)
    with open(args.manifest, 'rb') as f:
        manifest_bytes = f.read()
    cache = cache_dir(args.repo, args.cache)
    log('xTalk extensions cache: %s' % cache)
    count, size, digest = export(data, manifest_bytes, cache, args.out, args.offline, log)
    log('wrote %s: %d pinned files (%s bytes), SHA-256 %s'
        % (os.path.abspath(args.out), count, '{:,}'.format(size), digest))
    return 0


# ---------------------------------------------------------------------------
# list

def cmd_list(args, log=print):
    data = load_manifest(args.manifest, pinned=False)
    for m in data['members']:
        log('%s %s  %s@%s' % (m['name'], m['version'] or '?', m['repository'], m['commit'] or '(not pinned)'))
        size = sum(f.get('size') or 0 for f in m['files'])
        log('  %d files, %s bytes' % (len(m['files']), '{:,}'.format(size)))
        for e in m['extensions']:
            requires = (' requires ' + ', '.join(e['requires'])) if e.get('requires') else ''
            log('  %-4s Extensions/%s%s' % (e['kind'], e['folder'], requires))
            log('       probe %s  expect /%s/' % (e['probe'], e['expect']))
        for f in member_files(m, 'library'):
            beside = [d for d in f.get('imports') or [] if not is_system_dll(d)]
            if beside:
                log('  %s needs %s' % (f['path'], ', '.join(beside)))
    return 0


# ---------------------------------------------------------------------------
# Command line

def main(argv=None):
    parser = argparse.ArgumentParser(
        description='Pin, fetch and build the xTalk Suite extensions listed in tools/oxt/xtalk-extensions.json.')
    parser.add_argument('--manifest', default=DEFAULT_MANIFEST, help='manifest (default: %(default)s)')
    parser.add_argument('--repo', help='repository root (default: two levels above this script)')
    sub = parser.add_subparsers(dest='command')
    sub.required = True

    p = sub.add_parser('pin', help='pin members to a commit and re-hash their files')
    p.add_argument('--member', action='append', help='only this member (repeatable; default: all)')
    p.add_argument('--ref', help='branch, tag or commit to pin (default: HEAD of the default branch); '
                                 'needs exactly one --member. A commit given by its SHA-1 must be on the '
                                 'default branch; so must a branch or tag, unless --allow-off-branch')
    p.add_argument('--allow-off-branch', action='store_true',
                   help='pin a --ref branch or tag whose commit is not on the default branch (it '
                        'disappears when that branch is deleted)')
    p.add_argument('--cache', metavar='DIR', help='also store the downloads in this cache '
                                                  '(default: as for fetch)')
    p.add_argument('--no-cache', action='store_true', help='do not store the downloads')
    p.set_defaults(func=cmd_pin)

    p = sub.add_parser('fetch', help='download and verify the pinned files')
    p.add_argument('--cache', metavar='DIR', help='cache folder (default: $%s, else <asset cache>/xtalk, the '
                                                  'asset cache being $%s, else <repo>/%s)'
                                                  % (CACHE_ENV, fetch_assets.CACHE_ENV,
                                                     fetch_assets.DEFAULT_CACHE_REL.replace(os.sep, '/')))
    p.add_argument('--offline', action='store_true', help='use the cache only')
    p.add_argument('--platforms', action='append', metavar='LIST',
                   help='only the native libraries of these platform ids (comma-separated; default: all)')
    p.add_argument('--member', action='append', help='only this member (repeatable)')
    p.set_defaults(func=cmd_fetch)

    p = sub.add_parser('build', help='compile and assemble the extension folders')
    p.add_argument('--bin', required=True, help='engine build output with lc-compile and modules/lci')
    p.add_argument('--out', required=True, help='folder to write the extension folders into')
    p.add_argument('--cache', metavar='DIR', help='cache folder (as for fetch)')
    p.add_argument('--offline', action='store_true', help='use the cache only')
    p.add_argument('--platforms', action='append', metavar='LIST',
                   help='only the native libraries of these platform ids (comma-separated; default: all)')
    p.add_argument('--summary-json', metavar='FILE', help='write what was built as JSON')
    p.set_defaults(func=cmd_build)

    p = sub.add_parser('export', help='write every pinned file into a zip in the cache layout, to keep with '
                                      'a release')
    p.add_argument('--out', required=True, metavar='FILE.zip', help='zip to write')
    p.add_argument('--cache', metavar='DIR', help='cache folder (as for fetch)')
    p.add_argument('--offline', action='store_true', help='use the cache only')
    p.set_defaults(func=cmd_export)

    p = sub.add_parser('list', help='list the members, extensions and probes')
    p.set_defaults(func=cmd_list)

    args = parser.parse_args(argv)
    try:
        return args.func(args)
    except (XtalkError, fetch_assets.AssetError) as e:
        sys.stderr.write('error: %s\n' % e)
        return 1


if __name__ == '__main__':
    sys.exit(main())
