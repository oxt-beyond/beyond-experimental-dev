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

"""Copy finished work from the development repository to the public one.

OXT-Beyond Experimental is developed in SOURCE, whose organization may run
many macOS jobs at once, and lives for everyone else in PUBLIC: the address
that installed copies ask for updates and components, that the website and
the forum link to, and where issues are opened. Nobody should see a
difference, so each run (.github/workflows/publish-public.yml)

  1. switches off every workflow of PUBLIC but those in KEEP, so that a
     commit or tag that arrives there builds nothing a second time, and
     goes no further when it cannot;
  2. moves PUBLIC's main forward to the newest commit of SOURCE's main
     whose CI checks passed: the same commits, with the same ids. Never a
     forced push: when PUBLIC's main has a commit that SOURCE's lacks,
     nothing is written and the run fails, until that commit is merged
     into SOURCE;
  3. copies each published release that PUBLIC does not have, with its
     tag, notes and files. It is a draft until every file there has the
     size and SHA-256 it has in SOURCE. A release that PUBLIC has
     published is never changed, and a tag never moved;
  4. deletes the nightlies PUBLIC no longer needs, as nightly.py does.

  python3 tools/ci/publish_public.py [--dry-run]

GH_TOKEN reads SOURCE. PUBLISH_TOKEN writes PUBLIC: a fine-grained token
for that repository alone with Contents, Workflows and Actions set to read
and write. It reaches git through a credential helper that reads the
environment, so it is in no command line, address or file. Without it, and
with --dry-run, the run says what it would do and writes nothing.
"""

import argparse
import glob
import json
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import nightly  # noqa: E402

SOURCE = 'oxt-beyond/beyond-experimental-dev'
PUBLIC = 'SethMorrowSoftware/beyond-experimental'
BRANCH = 'main'
CHECKS = 'ci-checks.yml'
# The workflows that go on running in PUBLIC: its web pages, which GitHub
# lets only a repository's own workflow put up
KEEP = ('.github/workflows/pages.yml',)
RELEASE_TAG = re.compile(r'^(v[0-9]|nightly-|runtimes-|web-)[A-Za-z0-9._+-]*$')
# The states of a workflow that starts nothing
OFF = ('disabled_manually', 'deleted')
HELPER = '!f() { test "$1" = get && echo username=x-access-token && echo "password=$PUBLISH_TOKEN"; }; f'


class Refused(Exception):
    """Something a person has to look at; nothing more is written."""


def log(text=''):
    print(text, flush=True)


class GitHub:
    """GitHub through gh, with the token of one repository's side."""

    def __init__(self, token):
        self.env = dict(os.environ, GH_TOKEN=token or '')

    def run(self, args, text=None):
        out = subprocess.run(['gh'] + args, input=text, env=self.env, capture_output=True, text=True, timeout=1800)
        if out.returncode != 0:
            raise Refused('gh %s: %s' % (' '.join(args[:4]), (out.stderr or out.stdout).strip()[:400]))
        return out.stdout

    def get(self, path):
        return json.loads(self.run(['api', path]))

    def write(self, method, path, fields=None):
        args = ['api', '-X', method, path] + (['--input', '-'] if fields is not None else [])
        out = self.run(args, json.dumps(fields) if fields is not None else None)
        return json.loads(out) if out.strip() else {}

    def pages(self, path, key=None):
        """Every entry of a list that GitHub gives in pages of 100."""
        found, page = [], 1
        while True:
            answer = self.get('%s%sper_page=100&page=%d' % (path, '&' if '?' in path else '?', page))
            entries = answer[key] if key else answer
            found += entries
            if len(entries) < 100:
                return found
            page += 1

    def download(self, repo, tag, name, folder):
        self.run(['release', 'download', tag, '--repo', repo, '--dir', folder, '--pattern', glob.escape(name)])

    def upload(self, repo, tag, path):
        self.run(['release', 'upload', tag, '--repo', repo, path])


class Git:
    """The checkout of SOURCE (its whole history), and PUBLIC's address."""

    def __init__(self, folder, url):
        self.folder, self.url = folder, url

    def run(self, *args, check=True):
        out = subprocess.run(['git', '-c', 'credential.helper=', '-c', 'credential.helper=' + HELPER] + list(args),
                             cwd=self.folder, capture_output=True, text=True,
                             env=dict(os.environ, GIT_TERMINAL_PROMPT='0'))
        if check and out.returncode != 0:
            raise Refused('git %s: %s' % (args[0], out.stderr.strip()[:400]))
        return out

    def public_refs(self):
        out = self.run('ls-remote', self.url, 'refs/heads/' + BRANCH, 'refs/tags/*').stdout
        return dict(reversed(line.split('\t')) for line in out.splitlines())

    def fetch_public(self):
        self.run('fetch', '--quiet', '--no-tags', self.url, '+refs/heads/%s:refs/public/%s' % (BRANCH, BRANCH))
        return self.run('rev-parse', 'refs/public/' + BRANCH).stdout.strip()

    def fetch_tag(self, tag):
        """The tag as SOURCE has it now: (the tag's own id, its commit)."""
        ref = 'refs/tags/' + tag
        self.run('fetch', '--quiet', '--no-tags', 'origin', '+%s:%s' % (ref, ref))
        return (self.run('rev-parse', ref).stdout.strip(),
                self.run('rev-parse', ref + '^{commit}').stdout.strip())

    def contains(self, commit, head):
        """Whether commit is head or an ancestor of it."""
        out = self.run('merge-base', '--is-ancestor', commit, head, check=False)
        if out.returncode not in (0, 1):
            raise Refused('git merge-base: ' + out.stderr.strip()[:400])
        return out.returncode == 0

    def push(self, commit, ref):
        self.run('push', '--quiet', self.url, '%s:%s' % (commit, ref))


def switch_off(public, repo, dry_run):
    """Switch off the workflows of PUBLIC that must not run there."""
    for w in public.pages('repos/%s/actions/workflows' % repo, 'workflows'):
        # (GitHub's own, such as pages-build-deployment, are not files)
        if w['path'] in KEEP or w['state'] in OFF or not w['path'].startswith('.github/workflows/'):
            continue
        log('%s %s in %s' % ('would switch off' if dry_run else 'switching off', w['path'], repo))
        if not dry_run:
            public.write('PUT', 'repos/%s/actions/workflows/%s/disable' % (repo, w['id']))


def passed_commit(source, repo, git, head):
    """The newest commit of SOURCE's main whose CI checks passed there."""
    answer = source.get('repos/%s/actions/workflows/%s/runs?branch=%s&status=success&per_page=50'
                        % (repo, CHECKS, BRANCH))
    passed = set(r['head_sha'] for r in answer['workflow_runs']
                 # not a pull request's, whose branch may be called main too
                 if r['event'] in ('push', 'workflow_dispatch')
                 and (r.get('head_repository') or {}).get('full_name') == repo)
    for commit in git.run('rev-list', '--first-parent', '--max-count=500', head).stdout.split():
        if commit in passed:
            return commit
    return None


def publish_main(git, commit, dry_run):
    """Move PUBLIC's main forward to commit; the commit it then has."""
    have = git.fetch_public()
    if commit is None:
        log('no commit of main has passed its CI checks: main stays at %s' % have[:10])
        return have
    if git.contains(commit, have):
        # (behind PUBLIC's main only when that has a commit of its own)
        if commit != have and not git.contains(have, 'refs/remotes/origin/' + BRANCH):
            raise Refused('the public main has commits that this repository lacks: merge %s here first' % have[:10])
        log('main is up to date (%s)' % have[:10])
        return have
    if not git.contains(have, commit):
        raise Refused('the public main (%s) is not an ancestor of %s: merge what was committed there here first'
                      % (have[:10], commit[:10]))
    log('main: %s to %s%s' % (have[:10], commit[:10], ' (dry run)' if dry_run else ''))
    if not dry_run:
        git.push(commit, 'refs/heads/' + BRANCH)
    return commit


def to_publish(ours, theirs):
    """The releases of SOURCE that PUBLIC lacks, oldest first. A nightly
    older than PUBLIC's newest was there and was deleted."""
    have = set(r['tag_name'] for r in theirs if not r['draft'])
    newest = max([t for t in have if t.startswith(nightly.DRAFT_PREFIX)] or [''])
    found = [r for r in ours if not r['draft'] and RELEASE_TAG.match(r['tag_name']) and r['tag_name'] not in have
             and not (r['tag_name'].startswith(nightly.DRAFT_PREFIX) and r['tag_name'] < newest)]
    return sorted(found, key=lambda r: r['published_at'])


def files_of(release):
    return dict((a['name'], (a['size'], a.get('digest'))) for a in release['assets'])


def publish_release(source, public, git, args, release, theirs, tags, main):
    """Copy one release; False when its commit is not in PUBLIC's main yet."""
    tag = release['tag_name']
    tag_id, commit = git.fetch_tag(tag)
    if not git.contains(commit, main):
        log('::warning::%s waits: its commit %s is not in the public main yet' % (tag, commit[:10]))
        return False
    there = tags.get('refs/tags/' + tag)
    if there not in (None, tag_id):
        raise Refused('the public repository has another tag %s (%s)' % (tag, there[:10]))
    log('%s: %d files%s' % (tag, len(release['assets']), ' (dry run)' if args.dry_run else ''))
    if args.dry_run:
        return True
    for draft in theirs:
        # what a run that stopped half-way left
        if draft['draft'] and draft['tag_name'] == tag:
            public.write('DELETE', 'repos/%s/releases/%s' % (args.public, draft['id']))
    if there is None:
        git.push(tag_id, 'refs/tags/' + tag)
    made = public.write('POST', 'repos/%s/releases' % args.public, {
        'tag_name': tag, 'name': release['name'], 'body': release['body'],
        'draft': True, 'prerelease': release['prerelease']})
    # One file at a time: a release is 12 GB, near all the room a runner has
    for name in sorted(files_of(release)):
        with tempfile.TemporaryDirectory() as folder:
            source.download(args.source, tag, name, folder)
            if os.listdir(folder) != [name]:
                raise Refused('%s: %s did not download' % (tag, name))
            public.upload(args.public, tag, os.path.join(folder, name))
    path = 'repos/%s/releases/%s' % (args.public, made['id'])
    if files_of(public.get(path)) != files_of(release):
        raise Refused('%s: the files uploaded are not the release\'s; it stays a draft' % tag)
    public.write('PATCH', path, {'draft': False, 'prerelease': release['prerelease'],
                                 'make_latest': 'false' if release['prerelease'] else 'legacy'})
    if tag.startswith(nightly.DRAFT_PREFIX):
        def api(where):
            return public.get(where)

        def write(method, where, fields=None):
            try:
                return public.write(method, where, fields)
            except Refused as e:
                log('::warning::%s' % e)
                return None
        for line in nightly.retire(api, write, args.public, made['id'])[1]:
            log(line)
    return True


def publish(source, public, git, args):
    switch_off(public, args.public, args.dry_run)
    head = git.run('rev-parse', 'refs/remotes/origin/' + BRANCH).stdout.strip()
    main = publish_main(git, passed_commit(source, args.source, git, head), args.dry_run)
    ours = source.pages('repos/%s/releases' % args.source)
    theirs = public.pages('repos/%s/releases' % args.public)
    tags = git.public_refs()
    for release in to_publish(ours, theirs):
        publish_release(source, public, git, args, release, theirs, tags, main)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--source', default=SOURCE)
    ap.add_argument('--public', default=PUBLIC)
    ap.add_argument('--dry-run', action='store_true')
    args = ap.parse_args(argv)
    token = os.environ.get('PUBLISH_TOKEN')
    if not token and not args.dry_run:
        log('::warning::no PUBLISH_TOKEN: this is a dry run')
        args.dry_run = True
    reader = os.environ.get('GH_TOKEN')
    try:
        publish(GitHub(reader), GitHub(token or reader), Git('.', 'https://github.com/%s.git' % args.public), args)
    except Refused as e:
        log('::error::%s' % e)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
