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

"""What the scripts that decide whether a workflow has anything to do have
in common (android_runs.py, kept_result.py, mac_nightly.py, nightly.py): a
workflow's own lists of the files it is for, read as GitHub's paths filters
read them, and GitHub's answers.

Standard library only, with the gh command (GH_TOKEN) for gh_api().
"""

import functools
import json
import re
import subprocess


def log(text=''):
    print(text, flush=True)


@functools.lru_cache(maxsize=None)
def glob_regex(pattern):
    """A paths filter's pattern as a regular expression: ** is any
    characters, / among them; * and ? are any characters and one character
    but /."""
    out, i = [], 0
    while i < len(pattern):
        if pattern.startswith('**/', i):
            out.append('(?:.*/)?')
            i += 3
        elif pattern.startswith('**', i):
            out.append('.*')
            i += 2
        elif pattern[i] == '*':
            out.append('[^/]*')
            i += 1
        elif pattern[i] == '?':
            out.append('[^/]')
            i += 1
        else:
            out.append(re.escape(pattern[i]))
            i += 1
    return re.compile('^%s$' % ''.join(out))


def matches(path, patterns):
    """Whether a paths filter of these patterns takes the file path."""
    taken = False
    for pattern in patterns:
        leave = pattern.startswith('!')
        if glob_regex(pattern[1:] if leave else pattern).match(path):
            taken = not leave
    return taken


def listed(path, key, trigger='pull_request'):
    """The list of a workflow file under a key of that name (`paths-ignore`,
    `paths`) among the lines of one of its triggers: its `- '...'` lines,
    quoted or not, comments skipped, up to the first other line. Empty when
    the trigger has none (an alias, `*name`, is not followed)."""
    patterns, indent, inside = [], None, False
    with open(path, encoding='utf-8') as f:
        for line in f:
            text = line.strip()
            if not text or text.startswith('#'):
                continue
            deep = len(line) - len(line.lstrip())
            if indent is None:
                if re.match(r'^%s:$' % re.escape(trigger), text):
                    indent = deep
            elif inside:
                item = re.match(r'''^-\s+(?:(['"])(.+)\1|([^\s'"#].*))$''', text)
                if not item:
                    break
                patterns.append(item.group(2) or item.group(3))
            elif deep <= indent:
                break
            else:
                inside = re.match(r'^%s:(\s*&[\w-]+)?$' % re.escape(key), text) is not None
    return patterns


def paths_ignore(path):
    """The files whose change alone starts no run of a build workflow for a
    pull request."""
    return listed(path, 'paths-ignore')


def paths(path):
    """The files that a check is for: only a pull request that changes one
    of them starts it."""
    return listed(path, 'paths')


def names(paths, most=5):
    shown = ', '.join(paths[:most])
    return shown + (' and %d more' % (len(paths) - most) if len(paths) > most else '')


def gh_api(path):
    """GitHub's answer to GET path (gh api), as JSON; None when it gives
    none."""
    try:
        out = subprocess.run(['gh', 'api', '-H', 'Accept: application/vnd.github+json', path],
                             capture_output=True, text=True, timeout=60)
    except (OSError, subprocess.TimeoutExpired) as e:
        log('gh api %s: %s' % (path, e))
        return None
    if out.returncode != 0:
        log('gh api %s: %s' % (path, (out.stderr or out.stdout).strip()[:300]))
        return None
    try:
        return json.loads(out.stdout)
    except ValueError:
        return None
