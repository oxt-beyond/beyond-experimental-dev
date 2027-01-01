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

"""Fetch Ubuntu 26.04's Pango, the libraries under it and libX11 into a
folder, for a check to run an engine with them (LD_LIBRARY_PATH).

  python3 tools/ci/ubuntu_pango.py --out DIR

Issue #639: the IDE crashed on Ubuntu 26.04, in Pango 1.57, where the
Pango of the CI runners (1.52, Ubuntu 24.04) did not. And what is typed by
way of X11's own input methods came one text too late with libX11 1.8.13,
not with theirs (1.8.7). The packages are
taken from snapshot.ubuntu.com at one moment, so they never change under
the check, and each is held to its SHA-256. Their libraries need glibc
2.38 or later (Ubuntu 24.04's runners have 2.39). The folder gets the
shared libraries of the packages, nothing else. Needs dpkg-deb.

snapshot.ubuntu.com answers 500, 502 or 503 for minutes at a time (on
2026-11-30 it refused a package five times in a row over a minute and a
half), so each package is asked of SOURCES in turn: the snapshot, then
Ubuntu's archive, where a package is while it is the current one, then
Launchpad, which keeps every package Ubuntu ever published. All three
serve the same file, and whichever answers is held to the pinned SHA-256:
a package that is not the one pinned is refused at once, from any of
them. When every source failed for the moment (an answer of 408, 425, 429
or 5xx, or a failed connection), they are asked again, ATTEMPTS rounds in
all, DELAYS apart; when none has the package, it is not asked for again.

On 2026-12-31 none of the three gave the runners a package for more than
an hour, and the checks that asked then failed. So --keep names a folder the packages stay
in, which the workflows keep between runs (actions/cache): a package that
is there with its SHA-256 is not asked for at all.

Exit status 0 when every library is in the folder, 1 otherwise.
"""

import argparse
import hashlib
import http.client
import os
import shutil
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request

SNAPSHOT = 'https://snapshot.ubuntu.com/ubuntu/20261125T000000Z/pool/main/'

# (path under SNAPSHOT, SHA-256): Ubuntu 26.04's ("resolute") on 2026-11-25
PACKAGES = (
    ('p/pango1.0/libpango-1.0-0_1.57.0-1_amd64.deb',
     '309f30a8ea77e0264a3c8b66811188f5b788fe87b33be3cafd97c8f221235591'),
    ('p/pango1.0/libpangoft2-1.0-0_1.57.0-1_amd64.deb',
     'c1e08ebf03feded26a42a0f07f94789e5995b402d704d2faafdc86fffda0b28b'),
    ('p/pango1.0/libpangocairo-1.0-0_1.57.0-1_amd64.deb',
     'a989e666bb0d64636a10a1253c949f92a282782d79d1725e0e1acc17282909a5'),
    ('f/fontconfig/libfontconfig1_2.17.1-3ubuntu1_amd64.deb',
     '72ba4fc43155566b46442b741a6892d5d1f1581ba58cdfd037aabf47ad9080f7'),
    ('h/harfbuzz/libharfbuzz0b_12.3.2-2_amd64.deb',
     'ec93ea39ddeb5a98179b60eab4af234b6c676f1958106645d1f4b19280d4cd09'),
    ('c/cairo/libcairo2_1.18.4-3_amd64.deb',
     '525ab7b5ad6529ea35aa09308ddd1fd2325c85ad70e7483ba66b526d8ee9f7a7'),
    ('f/freetype/libfreetype6_2.14.2+dfsg-1_amd64.deb',
     'a76ad9102039122ef72b01c9c364e7d8967331414cbe19151c01d1391ff9fe25'),
    ('libx/libx11/libx11-6_1.8.13-1_amd64.deb',
     '7e643e76063b94df9159c8b8fd4b8bf53d2fbf119c9889a5cc6842b6be272e4f'),
)

# The libraries the engine must find in the folder (their sonames)
SONAMES = ('libpango-1.0.so.0', 'libpangoft2-1.0.so.0', 'libpangocairo-1.0.so.0', 'libfontconfig.so.1',
           'libharfbuzz.so.0', 'libcairo.so.2', 'libfreetype.so.6', 'libX11.so.6')


# Where a package is asked for, in order: the URL of a PACKAGES path at each
SOURCES = (
    ('snapshot.ubuntu.com', lambda path: SNAPSHOT + path),
    ('archive.ubuntu.com', lambda path: 'https://archive.ubuntu.com/ubuntu/pool/main/' + path),
    ('Launchpad', lambda path: 'https://launchpad.net/ubuntu/+archive/primary/+files/' + path.rsplit('/', 1)[-1]),
)

# Ubuntu's archive answers 403 to the name that Python's urllib gives itself
USER_AGENT = 'ci-fetch/1.0'

# The answers worth asking again for: the server is busy or failed for the
# moment (tools/oxt/fetch_assets.py holds the same list)
TRANSIENT_HTTP = (408, 425, 429)
ATTEMPTS = 5
DELAYS = (5, 15, 30, 60)


def _transient(e):
    """Whether a failure to fetch is one that passes (worth asking again)."""
    if isinstance(e, urllib.error.HTTPError):
        return e.code in TRANSIENT_HTTP or e.code >= 500
    return isinstance(e, (urllib.error.URLError, OSError, http.client.HTTPException))


def _download(path):
    """(url, bytes) of path from the first of SOURCES that gives it, asked
    in turn ATTEMPTS rounds in all while one failed for the moment. The
    last failure is raised when every source failed for good (none has
    the package) or after the last round."""
    for attempt in range(1, ATTEMPTS + 1):
        passing = None
        last = None
        for name, url_of in SOURCES:
            url = url_of(path)
            try:
                request = urllib.request.Request(url, headers={'User-Agent': USER_AGENT})
                with urllib.request.urlopen(request, timeout=120) as response:
                    data = response.read()
            except (urllib.error.URLError, OSError, http.client.HTTPException) as e:
                last = e
                if _transient(e):
                    passing = e
                why = ('HTTP %d %s' % (e.code, e.reason) if isinstance(e, urllib.error.HTTPError)
                       else str(getattr(e, 'reason', e)))
                print('%s: %s' % (url, why), flush=True)
                continue
            if last is not None or attempt > 1:
                print('%s: from %s' % (path.rsplit('/', 1)[-1], name), flush=True)
            return url, data
        if passing is None or attempt == ATTEMPTS:
            raise passing or last
        delay = DELAYS[min(attempt, len(DELAYS)) - 1]
        print('%s: no source gave it; asking again in %d s (round %d of %d)'
              % (path.rsplit('/', 1)[-1], delay, attempt + 1, ATTEMPTS), flush=True)
        time.sleep(delay)
    raise AssertionError('not reached')


def fetch(path, digest, work, keep=None):
    """The file of the package at path: the one in the folder keep, when it
    has the SHA-256 digest, or a new one, written to keep when that is given
    and to work when not."""
    if keep is not None:
        kept = os.path.join(keep, os.path.basename(path))
        if os.path.isfile(kept):
            with open(kept, 'rb') as f:
                if hashlib.sha256(f.read()).hexdigest() == digest:
                    return kept
    url, data = _download(path)
    got = hashlib.sha256(data).hexdigest()
    if got != digest:
        raise RuntimeError('%s: SHA-256 %s, not %s' % (url, got, digest))
    folder = work if keep is None else keep
    os.makedirs(folder, exist_ok=True)
    deb = os.path.join(folder, os.path.basename(path))
    with open(deb, 'wb') as f:
        f.write(data)
    return deb


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--out', required=True, help='the folder for the libraries')
    ap.add_argument('--keep', help='a folder the packages stay in, to be used again by the next run')
    args = ap.parse_args(argv)

    out = os.path.abspath(args.out)
    os.makedirs(out, exist_ok=True)
    work = tempfile.mkdtemp(prefix='oxt-ubuntu-pango-')
    try:
        for path, digest in PACKAGES:
            deb = fetch(path, digest, work, args.keep)
            root = os.path.join(work, 'root')
            subprocess.run(['dpkg-deb', '-x', deb, root], check=True)
        libs = os.path.join(work, 'root', 'usr', 'lib', 'x86_64-linux-gnu')
        for name in sorted(os.listdir(libs)):
            if '.so' in name:
                src = os.path.join(libs, name)
                dst = os.path.join(out, name)
                if os.path.lexists(dst):
                    os.remove(dst)
                if os.path.islink(src):
                    os.symlink(os.readlink(src), dst)
                elif os.path.isfile(src):
                    shutil.copy2(src, dst)
        missing = [x for x in SONAMES if not os.path.exists(os.path.join(out, x))]
        if missing:
            raise RuntimeError('not in the packages: ' + ', '.join(missing))
    except (RuntimeError, OSError, http.client.HTTPException, subprocess.CalledProcessError) as e:
        print('::error title=Ubuntu 26.04 Pango::%s' % e if os.environ.get('GITHUB_ACTIONS') == 'true' else e)
        return 1
    finally:
        shutil.rmtree(work, ignore_errors=True)
    print('Ubuntu 26.04 Pango and its libraries in %s' % out)
    return 0


if __name__ == '__main__':
    sys.exit(main())
