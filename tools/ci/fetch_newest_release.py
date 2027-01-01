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

"""Download a file of the newest release that has it.

  python3 tools/ci/fetch_newest_release.py --repo OWNER/NAME \\
      --suffix=-linux-x86_64-binaries.tar.xz --dir DIR

The newest release, not a draft, whose tag starts with "v" and a digit
(release candidates and developer previews included, nightlies not) and
that has a file ending in SUFFIX: that file is written to DIR, and its tag
and path are printed ("tag path"). Nothing is printed, and the exit status
is 0, when no release has one; any other failure is an error.

Python's standard library only: the Linux build job runs in an Ubuntu
20.04 container that has no GitHub CLI, so "gh release list" there found
no command, the loop over its tags ran no times, and the comparisons with
the release were skipped on every build without a word. The token, when
there is one, is read from GH_TOKEN or GITHUB_TOKEN.

What the network loses is asked for again (TRIES times in all): on 1
January 2027 a Mac runner did not find api.github.com for a moment, after
two hours of tests that had passed, and the job failed for it.
"""

import argparse
import http.client
import json
import os
import re
import sys
import time
import urllib.error
import urllib.request

API = 'https://api.github.com'
TAG = re.compile(r'^v[0-9]')
# How often something is asked for, and the seconds before the second time
# (twice as many before each one after it: 75 s in all)
TRIES = 5
WAIT = 5


def _get(url, token, accept='application/vnd.github+json'):
    request = urllib.request.Request(url, headers={'Accept': accept,
                                                   'User-Agent': 'oxt-beyond-ci'})
    if token:
        request.add_header('Authorization', 'Bearer ' + token)
    return urllib.request.urlopen(request, timeout=300)


def _again(ask, what):
    """What ask() gives; asked again when the network or GitHub's server
    failed. An answer such as "not found" stays one."""
    for attempt in range(1, TRIES + 1):
        try:
            return ask()
        except (OSError, http.client.HTTPException) as e:
            if isinstance(e, urllib.error.HTTPError) and e.code < 500 and e.code != 429:
                raise
            # (stdout is what the workflows read)
            print('%s (try %d of %d): %s' % (what, attempt, TRIES, e), file=sys.stderr)
            if attempt == TRIES:
                raise
        time.sleep(WAIT * 2 ** (attempt - 1))


def releases(repo, token, pages=3):
    """The releases, newest first, as the API lists them."""
    def ask(page):
        with _get('%s/repos/%s/releases?per_page=30&page=%d' % (API, repo, page), token) as r:
            return json.load(r)

    out = []
    for page in range(1, pages + 1):
        batch = _again(lambda: ask(page), 'the releases of %s' % repo)
        out.extend(batch)
        if len(batch) < 30:
            break
    return out


def choose(release_list, suffix):
    """(tag, asset) of the first release that is not a draft, has a tag
    like v1.2.3 and a file ending in suffix; None when none has."""
    for release in release_list:
        if release.get('draft') or not TAG.match(release.get('tag_name') or ''):
            continue
        for asset in release.get('assets') or []:
            if asset.get('name', '').endswith(suffix):
                return release['tag_name'], asset
    return None


def download(asset, token, folder):
    os.makedirs(folder, exist_ok=True)
    path = os.path.join(folder, os.path.basename(asset['name']))

    def ask():
        with _get(asset['url'], token, 'application/octet-stream') as r, open(path, 'wb') as f:
            while True:
                chunk = r.read(1 << 20)
                if not chunk:
                    break
                f.write(chunk)
        # (read() with a size says nothing of an end that comes too early)
        if asset.get('size') is not None and os.path.getsize(path) != asset['size']:
            raise OSError('%d of %d bytes came' % (os.path.getsize(path), asset['size']))

    _again(ask, asset['name'])
    return path


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--repo', required=True)
    ap.add_argument('--suffix', required=True)
    ap.add_argument('--dir', required=True)
    args = ap.parse_args(argv)
    token = os.environ.get('GH_TOKEN') or os.environ.get('GITHUB_TOKEN')
    found = choose(releases(args.repo, token), args.suffix)
    if not found:
        return 0
    tag, asset = found
    print('%s %s' % (tag, download(asset, token, args.dir)))
    return 0


if __name__ == '__main__':
    sys.exit(main())
