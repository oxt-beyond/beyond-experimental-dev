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

"""The nightly build: main as it stood at the night's cutoff, for Windows,
macOS and Linux, published as a pre-release "nightly-<date>-<time>", which
replaces the one before.

  python3 tools/ci/nightly.py cutoff --repo OWNER/NAME [--dry-run] [--if-due]
  python3 tools/ci/nightly.py due --repo OWNER/NAME [--output FILE]
  python3 tools/ci/nightly.py plan --repo OWNER/NAME [--output FILE]
  python3 tools/ci/nightly.py assemble --version V --artifacts DIR --out DIR
  python3 tools/ci/nightly.py notes --repo OWNER/NAME --draft ID --out FILE
      [--generated FILE]
  python3 tools/ci/nightly.py retire --repo OWNER/NAME --keep ID

.github/workflows/nightly.yml runs these. Nothing here builds anything:
the nightly is made of the packages that main's own builds made and
tested (build-windows.yml, build-linux.yml, linux-gtk3.yml, build-macos.yml),
the same packages a release takes (release.yml, "Builds of main").

cutoff (every night at the cutoff time, or the first run after it, see due) takes
the commit main points at as the night's commit, and

  - does nothing when the published nightly is of that commit already, or
    when every file that changed since it is one that all the builds
    leave out (their paths-ignore lists: the documentation, the changelog
    and so on), so that the same packages are not published again;
  - otherwise starts each platform's build of main that it has none of
    yet, as mac_nightly.py decides (in practice all of them: a merge starts
    no build of main since 2026-12-25, unless it changes what the libraries
    and downloads in the Actions cache are made from), makes the tag
    "nightly-<date>-<time>" at the night's commit and records the commit in
    a draft release under that tag, which only the maintainers see. That
    draft is the nightly's whole state: it replaces any older one (and its
    tag), so a night whose builds never passed is given up when the next
    night's cutoff comes;
  - and either way starts main's other checks (CHECKS: the web IDE in its
    browsers, the Android engine and the Android builder), each when main
    has changed a file it is for since its last run on main. A merge starts
    none of those either since 2026-12-25: its pull request's have passed.
    They make nothing a nightly carries, so no night waits for them or
    fails with them; a red one is on main's Actions page.

    The tag is made now, while the commit is main's newest, and never by
    the publish run: GitHub refuses the workflow's token a tag at an older
    commit when main has changed workflow files since it (HTTP 403,
    "Resource not accessible by integration", the first nightlies,
    2026-12-11; a token may not write workflows), and by the time the
    builds pass main may well have moved on.

due, and cutoff --if-due, make the night's cutoff happen without a
person, though GitHub keeps its schedules as it pleases: the 06:23 run
fired at no time near 06:23 for days on end, or not at all (2026-12-13 and
2026-12-14, when the cutoff was started by hand). So every run of the
workflow on main, whatever started it (either schedule, a build of main
finishing, a run by hand), asks whether the night's cutoff is still owed:
it is when no cutoff job has passed (or is running) since the night began,
at the most recent CUTOFF_AT. When it is, that run takes it; the cutoff
job asks again once it holds the cutoff's lock, so two runs that both found
it owed take it once. A night whose cutoff came late takes main as it
stands then, as a cutoff by hand did; the notes give the exact commit and
time. A run by hand with "cutoff" ticked takes a new cutoff whatever.

plan (after the cutoff, and whenever one of main's builds finishes; and
over and over in the run that took the cutoff, until the night is ready
or a build failed, see nightly.yml) reads
the draft and looks, for each platform, for a passed run of its build on
main of the night's commit, or of an earlier commit from which only files
that build leaves out changed (its packages are then the same as the
night's commit's would be), that still has its packages and left nothing
out of them (no "left out" warning, as release.yml checks). It writes
ready=true and those runs when every one has one; otherwise it says what
each is waiting for. With --retry (every run on main, never a pull
request's), a build of the night's commit that failed or was cancelled on
its first attempt has its failed jobs run again once (RETRIES), and the
night waits for that attempt: on 2026-12-19 both builds of the night's
commit were cancelled, replaced while they waited behind an earlier build
of main by a newer push, and on 2026-12-20 the Windows build failed one
check that passed on the builds before and after it, and each night was given up until
the next cutoff, so that no nightly came for two days. A build that fails
again is given up as before: the next night's cutoff starts a new one when
main changes.

assemble checks the packages' artifacts' files against their own
SHA256SUMS and against what a release holds of them
(release_assets.ASSETS), and Beyond Remote's kit, which a nightly carries
and a release does not (NIGHTLY_ONLY), and puts them in one folder with
one SHA256SUMS, as release_assets.py does for a release (without the web
IDE, the web bundle and the plugin packages, which the release workflow
builds itself). The components a Core download leaves out are in it too
(BUILT_HERE): the publish job packs them from the Windows and Linux
packages, as a release does, so that a nightly's Tools > Components...
has its own nightly's to add.

notes writes the release's notes: what the nightly is, the commit and
cutoff, the runs it took, the changes since the last release (GitHub's
generated list, --generated, without the authors it names, as in a
release's notes, and sorted by the system each is about: sorted_changes)
and the SHA256SUMS.

The publish run uploads the files to the draft and publishes it where it
stands; then retire deletes the published nightlies but the newest two,
with their tags (and the rolling "nightly" of the first design, should
one be there): the one before stays so that the website's links to it
(tools/pages/list_downloads.py) work until the site is built again, at
most three hours later (pages.yml). Its stable address is the releases page
searched for "nightly" (NIGHTLY_PAGE).

The nightly is never an OXT-Beyond release: its tag begins "nightly-", not
v<version>, so release.yml does not start and the IDE's update check, the
download pages (tools/pages/pick_releases.py) and the release notes'
"previous release" ignore it; it is a pre-release and never the latest.

Standard library only, with the gh command (GH_TOKEN).
"""

import argparse
import base64
import datetime
import json
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)

import android_runs  # noqa: E402  (gh_api, matches, names)
import mac_nightly  # noqa: E402  (decide, start, paths_ignore)
import release_assets  # noqa: E402  (expected, check_artifact, SUMS)
import public_repos  # noqa: E402  (READ_IN)
import release_notes  # noqa: E402  (without_authors)

# the rolling tag of the first design (2026-12-10), which GitHub would not
# let the workflow make; retire removes one should it be there
TAG = 'nightly'
DRAFT_PREFIX = 'nightly-'
# where a reader finds the nightly whatever its tag
NIGHTLY_PAGE = '%s/%s/releases?q=nightly&expanded=true'
# Each development repository and the public one its work is copied to
# (publish_public.py): a nightly's notes are copied as they are, so they
# are written for the repository they are read in. The map is
# public_repos.py's, which the Linux build reads without this script
READ_IN = public_repos.READ_IN
BRANCH = 'main'
# The line of a draft's or the nightly's notes that says which commit it is
MARK = re.compile(r'<!-- nightly: commit=([0-9a-f]{40}) cutoff=(\S+) -->')
# What a nightly carries that a release does not: (artifact, what it is,
# the files after "<root>" in their names), as release_assets.ASSETS has a
# release's. Beyond Remote's kit (tools/remote/remote_kit.py pack), which
# the Linux x86_64 build packs ("Beyond Remote kit" in build-linux.yml)
# and the IDE carries in Toolset/remote-kit: experimental, so in nightlies
# and not in releases (seth's choice, 2026-12-15).
NIGHTLY_ONLY = (
    ('OXT-Beyond-Remote-Kit', 'remote-kit', ('-remote-kit.zip',)),
)
# What the publish job makes of the builds' packages, as release.yml
# does, and a nightly carries as a release does: the components a Core
# download leaves out (tools/oxt/components.py packs --commit), which a
# nightly's IDE takes from its own nightly, found by the commits its notes
# name: the night's (mark), and the one each platform's packages were
# built from (built), which can be earlier (find_build)
# (oxtComponentsNightlyTag in ide/Toolset/libraries/
# oxtcomponents.livecodescript). Without them a Core nightly could add
# nothing (bwmilby, openxtalk.org t=2420; seth's choice, 2026-12-24).
BUILT_HERE = ('OXT-Beyond-components',)
# (platform, its build workflow, the artifacts of its packages). Linux is
# there twice: the build with GTK 2, which is the one to take first, and the
# one with GTK 3, a second download
PLATFORMS = (
    ('windows', 'build-windows.yml', ('OXT-Beyond-win-x86_64',)),
    ('macos', 'build-macos.yml', ('OXT-Beyond-mac-universal',)),
    ('linux', 'build-linux.yml', ('OXT-Beyond-linux-x86_64', 'OXT-Beyond-linux-arm64', 'OXT-Beyond-Remote-Kit')),
    ('linux-gtk3', 'linux-gtk3.yml', ('OXT-Beyond-linux-x86_64-gtk3', 'OXT-Beyond-linux-arm64-gtk3')),
)
ARTIFACTS = tuple(a for _, _, names in PLATFORMS for a in names)
# What a nightly says of its two Linux downloads, by the GTK of the one to take
# first (release_assets.LINUX_GTK)
LINUX_DOWNLOADS = {
    2: ('There are two downloads for Linux. Take the one without `gtk3` in its name first; the files '
        'with `-gtk3` are the same program with an engine that uses GTK 3 in place of GTK 2, for a '
        'system that has no GTK 2 any more, and to try. An old external that uses GTK 2 itself does '
        'not work in it.'),
    3: ('There are two downloads for Linux. Take the one without `gtk2` in its name first: its engine '
        'uses GTK 3. The files with `-gtk2` are the same program with an engine that uses GTK 2 in '
        'place of GTK 3, for a stack with an old external that uses GTK 2 itself, which does not work '
        'in the other.'),
}
TITLES = {'windows': 'Windows', 'macos': 'macOS', 'linux': 'Linux', 'linux-gtk3': 'Linux with GTK 3'}
# A build that has no paths-ignore list of its own leaves out what this
# other one does, but for its own workflow: the GTK 3 build is made of the
# files that Build (Linux) uses (its workflow has a list for pull requests
# alone, of the files in which the two builds differ)
IGNORES_LIKE = {'linux-gtk3.yml': 'build-linux.yml'}
# Main's other checks that a merge does not start: the cutoff does, once a
# night (start_checks). Each is for the files of its paths list
CHECKS = ('web-ide.yml', 'android-engine.yml', 'android.yml')
RUNS = 30
# the night begins at the cutoff time, UTC (nightly.yml's first schedule;
# test_nightly.py holds the two together), and its cutoff is owed from then
# until a cutoff job has passed
CUTOFF_AT = (6, 23)
WORKFLOW = 'nightly.yml'
# the cutoff job's name in nightly.yml (test_nightly.py holds the two together)
CUTOFF_JOB = "Take the night's cutoff"
# how far before the night's start a run may have been made and still
# have run its cutoff job after it (the job waits for the cutoff's lock)
EARLY = datetime.timedelta(hours=1)
# at most this many pages of the workflow's runs are read
RUN_PAGES = 5
# how often the cutoff looks again when main moves while it starts builds
ROUNDS = 3


def log(text=''):
    print(text, flush=True)


def ignore_lists(repo=REPO):
    """{workflow: its paths-ignore list, or the one of IGNORES_LIKE}."""
    lists = {}
    for _, wf, _ in PLATFORMS:
        like = mac_nightly.paths_ignore(os.path.join(repo, '.github', 'workflows', IGNORES_LIKE.get(wf, wf)))
        lists[wf] = [p for p in like if p != '.github/workflows/' + wf]
    return lists


def mark(commit, cutoff):
    return '<!-- nightly: commit=%s cutoff=%s -->' % (commit, cutoff)


def marked(release):
    """(commit, cutoff) that a release's notes name, or None."""
    m = MARK.search((release or {}).get('body') or '')
    return (m.group(1), m.group(2)) if m else None


def gh_write(method, path, fields=None):
    """GitHub's answer to METHOD path with the JSON fields (gh api), or
    None when it refuses."""
    command = ['gh', 'api', '-X', method, '-H', 'Accept: application/vnd.github+json', path]
    if fields is not None:
        command += ['--input', '-']
    try:
        out = subprocess.run(command, input=json.dumps(fields) if fields is not None else None,
                             capture_output=True, text=True, timeout=120)
    except (OSError, subprocess.TimeoutExpired) as e:
        log('gh api -X %s %s: %s' % (method, path, e))
        return None
    if out.returncode != 0:
        log('gh api -X %s %s: %s' % (method, path, (out.stderr or out.stdout).strip()[:300]))
        return None
    try:
        return json.loads(out.stdout) if out.stdout.strip() else {}
    except ValueError:
        return {}


def drafts(api, repo):
    """The nightly drafts (a draft release whose tag begins "nightly-" and
    whose notes carry the mark), newest first. A token that may write
    sees drafts in the list; they come first in it."""
    answer = api('repos/%s/releases?per_page=100' % repo)
    if not isinstance(answer, list):
        return None
    found = [r for r in answer if r.get('draft') and (r.get('tag_name') or '').startswith(DRAFT_PREFIX)
             and marked(r)]
    return sorted(found, key=lambda r: r.get('created_at') or '', reverse=True)


def is_nightly_tag(tag):
    return tag == TAG or (tag or '').startswith(DRAFT_PREFIX)


def published_all(api, repo):
    """The published nightlies (a release, not a draft, whose tag is a
    nightly's and whose notes carry the mark), newest cutoff first; None
    when the releases could not be read."""
    answer = api('repos/%s/releases?per_page=100' % repo)
    if not isinstance(answer, list):
        return None
    found = [r for r in answer if not r.get('draft') and is_nightly_tag(r.get('tag_name')) and marked(r)]
    return sorted(found, key=lambda r: marked(r)[1], reverse=True)


def published(api, repo):
    """The newest published nightly, or None."""
    found = published_all(api, repo)
    return found[0] if found else None


def comparison(api, repo, base, head):
    """('same'|'ahead'|'other', files): how head stands to base, and the
    files changed from base to head when head is ahead of it (None when
    GitHub does not say all of them). 'other': base is not an ancestor of
    head (a later commit, or another line)."""
    if base == head:
        return 'same', []
    answer = api('repos/%s/compare/%s...%s' % (repo, base, head))
    if not isinstance(answer, dict):
        return 'other', None
    status = answer.get('status')
    if status == 'identical':
        return 'same', []
    if status != 'ahead':
        return 'other', None
    files = answer.get('files')
    if not isinstance(files, list) or len(files) >= android_runs.COMPARE_FILES:
        return 'ahead', None
    out = []
    for f in files:
        out.append(f['filename'])
        if f.get('previous_filename'):
            out.append(f['previous_filename'])
    return 'ahead', out


def uses(files, ignore):
    """The files a build with this paths-ignore list uses."""
    return sorted(set(p for p in files if not android_runs.matches(p, ignore)))


# --- cutoff ---------------------------------------------------------------

def decide_cutoff(api, repo, ignores):
    """(commit, why): the night's commit when a nightly is due; None when
    none is (the nightly is of main already, or no build uses what
    changed); False when main could not be read, which is no answer."""
    head = api('repos/%s/commits/%s' % (repo, BRANCH))
    if not isinstance(head, dict) or not head.get('sha'):
        return False, ['%s\'s newest commit could not be read: no cutoff now' % BRANCH]
    sha = head['sha']
    current = published(api, repo)
    last = marked(current)
    if not last:
        return sha, ['no nightly is published yet: tonight\'s is %s' % sha[:10]]
    state, files = comparison(api, repo, last[0], sha)
    if state == 'same':
        return None, ['the nightly is of %s already, main\'s newest commit' % sha[:10]]
    if state == 'ahead' and files is not None:
        used = sorted(set(p for wf in ignores for p in uses(files, ignores[wf])))
        if not used:
            return None, ['since the nightly\'s %s, main changed only files that no build uses (%s): '
                          'no new nightly' % (last[0][:10], android_runs.names(sorted(set(files))) or 'none')]
        return sha, ['%s changed since the nightly\'s %s: tonight\'s is %s'
                     % (android_runs.names(used), last[0][:10], sha[:10])]
    return sha, ['the change since the nightly\'s %s could not all be read: tonight\'s is %s'
                 % (last[0][:10], sha[:10])]


def night_start(now):
    """When the night that NOW is in began: the most recent CUTOFF_AT."""
    start = now.replace(hour=CUTOFF_AT[0], minute=CUTOFF_AT[1], second=0, microsecond=0)
    return start if now >= start else start - datetime.timedelta(days=1)


def when_of(text):
    """A time GitHub gives (2026-12-14T06:23:05Z), or None."""
    try:
        return datetime.datetime.strptime(text or '', '%Y-%m-%dT%H:%M:%SZ').replace(
            tzinfo=datetime.timezone.utc)
    except ValueError:
        return None


def stamp(moment):
    return moment.strftime('%Y-%m-%dT%H:%M:%SZ')


def owed(api, repo, now, this_run=None):
    """(owed, why): whether the night's cutoff is still to be taken, that
    is whether no cutoff job of this workflow on main has passed, or is
    running, since the night began (this run's own left out). A cutoff
    that found nothing to do counts: it is the night's. When GitHub does
    not say, the cutoff is owed: a second cutoff in a night replaces the
    first's draft, while a missing one is a night without a nightly."""
    start = night_start(now)
    since = stamp(start - EARLY).replace(':', '%3A')
    for page in range(1, RUN_PAGES + 1):
        answer = api('repos/%s/actions/workflows/%s/runs?branch=%s&created=%%3E%%3D%s&per_page=100&page=%d'
                     % (repo, WORKFLOW, BRANCH, since, page))
        runs = answer.get('workflow_runs') if isinstance(answer, dict) else None
        if not isinstance(runs, list):
            return True, ['GitHub did not list the runs since %s: the night\'s cutoff is taken to be owed'
                          % stamp(start)]
        for r in runs:
            if r.get('event') == 'pull_request' or str(r.get('id')) == str(this_run or ''):
                continue
            jobs = api('repos/%s/actions/runs/%s/jobs?per_page=100' % (repo, r.get('id')))
            jobs = jobs.get('jobs') if isinstance(jobs, dict) else None
            if not isinstance(jobs, list):
                return True, ['GitHub did not list the jobs of run %s: the night\'s cutoff is taken to be owed'
                              % r.get('id')]
            for job in jobs:
                if job.get('name') != CUTOFF_JOB:
                    continue
                began = when_of(job.get('started_at'))
                if began is None or began < start:
                    continue
                if job.get('conclusion') == 'success' or job.get('status') == 'in_progress':
                    return False, ['the night that began %s has its cutoff: run %s (%s, %s)'
                                   % (stamp(start), r.get('id'), r.get('event'),
                                      job.get('conclusion') or job.get('status'))]
        if len(runs) < 100:
            break
    return True, ['no cutoff has been taken since the night began, %s: it is owed' % stamp(start)]


def start_checks(api, repo, start, dry_run=False):
    """Starts each of main's other checks (CHECKS) that main has changed a
    file for since its last run on main, as mac_nightly.py decides; why, a
    line each. One that GitHub does not start is a warning, not a failed
    cutoff: the night does not wait for it, and the next one looks again."""
    why = []
    for wf in CHECKS:
        # (a list that could not be read is every file)
        only = mac_nightly.paths(os.path.join(REPO, '.github', 'workflows', wf)) or ['**']
        go, reasons = mac_nightly.decide(api, repo, BRANCH, wf, (), only)
        for line in reasons:
            log('%s: %s' % (wf, line))
        if not go:
            continue
        if dry_run:
            why.append('dry run: %s would be started on %s' % (wf, BRANCH))
        elif start(repo, wf, BRANCH):
            why.append('started %s on %s' % (wf, BRANCH))
        else:
            why.append('GitHub did not start %s on %s: the next cutoff looks again' % (wf, BRANCH))
            log('::warning::%s' % why[-1])
    return why


def cutoff(args, api=android_runs.gh_api, write=gh_write, start=mac_nightly.start, now=None):
    if getattr(args, 'if_due', False):
        due, why = owed(api, args.repo, now or datetime.datetime.now(datetime.timezone.utc),
                        os.environ.get('GITHUB_RUN_ID'))
        for line in why:
            log(line)
        if not due:
            why.append('no cutoff: the night\'s was taken by another run')
            args.taken = False
            return 0, why
    ignores = ignore_lists()
    sha, why = decide_cutoff(api, args.repo, ignores)
    for line in why:
        log(line)
    if sha is False:
        # failed, so that the cutoff stays owed and a later run takes it
        # (a cutoff that passed is the night's; see owed)
        log('::error::%s' % why[-1])
        return 1, why
    if not sha:
        return 0, why + start_checks(api, args.repo, start, args.dry_run)
    status = 0
    # Each build of main that the commit has none of yet; mac_nightly.py
    # decides as it did every night for the macOS build alone. A dispatch
    # builds the branch, not a commit: when main moves while this runs,
    # the build started may be of the newer commit, which the plan would
    # never take for the older one. So main is read again afterwards, and
    # when it moved the newer commit becomes the night's and its builds
    # are looked at again (each round reads main afresh)
    for attempt in range(1, ROUNDS + 1):
        for platform, wf, _ in PLATFORMS:
            go, reasons = mac_nightly.decide(api, args.repo, BRANCH, wf, ignores[wf])
            for line in reasons:
                log('%s: %s' % (wf, line))
            if not go:
                continue
            if args.dry_run:
                why.append('dry run: %s would be started on %s' % (wf, BRANCH))
            elif start(args.repo, wf, BRANCH):
                why.append('started %s on %s' % (wf, BRANCH))
            else:
                why.append('GitHub did not start %s on %s' % (wf, BRANCH))
                log('::error::GitHub did not start %s on %s' % (wf, BRANCH))
                status = 1
        head = api('repos/%s/commits/%s' % (args.repo, BRANCH))
        now_sha = head.get('sha') if isinstance(head, dict) else None
        if not now_sha or now_sha == sha:
            break
        if attempt == ROUNDS:
            # still moving: no round is left to see to the builds of the
            # newest commit, so the night records nothing, and the next
            # cutoff (or a run by hand) takes main again
            # failed, so that the cutoff stays owed and a later run takes it
            why.append('main is still moving (now %s) after %d rounds: no nightly is recorded now'
                       % (now_sha[:10], ROUNDS))
            log('::error::%s' % why[-1])
            return 1, why
        why.append('main moved to %s while the builds were started: it is the night\'s commit instead'
                   % now_sha[:10])
        log(why[-1])
        sha = now_sha
    why += start_checks(api, args.repo, start, args.dry_run)
    moment = now or datetime.datetime.now(datetime.timezone.utc)
    when = moment.strftime('%Y-%m-%dT%H:%MZ')
    # the time too: a second cutoff on one day (by hand) must not take the
    # tag of a nightly published that day
    tag = DRAFT_PREFIX + moment.strftime('%Y-%m-%d-%H%M')
    old = drafts(api, args.repo) or []
    if args.dry_run:
        why.append('dry run: the tag and draft %s would record %s (cutoff %s), replacing %d older'
                   % (tag, sha[:10], when, len(old)))
        return status, why
    # the new night replaces any night still waiting for its builds, and
    # its tag (a draft's tag is made here, so it is the night's own)
    for draft in old:
        if write('DELETE', 'repos/%s/releases/%s' % (args.repo, draft['id'])) is None:
            log('::warning::could not delete the older nightly draft %s' % draft['id'])
        elif draft.get('tag_name') != tag:
            delete_tag(write, args.repo, draft.get('tag_name'))
    delete_tag(write, args.repo, tag, quiet=True)
    # The tag now, while the commit is main's newest (see the top of this
    # file): the publish run only publishes the draft where it stands
    if write('POST', 'repos/%s/git/refs' % args.repo, {'ref': 'refs/tags/' + tag, 'sha': sha}) is None:
        why.append('::error::the tag %s could not be made at %s' % (tag, sha[:10]))
        log(why[-1])
        return 1, why
    made = write('POST', 'repos/%s/releases' % args.repo, {
        'tag_name': tag, 'target_commitish': sha, 'name': 'Nightly %s' % when[:10],
        'body': mark(sha, when) + '\n\nWaiting for the builds of this commit.\n',
        'draft': True, 'prerelease': True})
    if not made or not made.get('id'):
        why.append('::error::the draft %s could not be made' % tag)
        log(why[-1])
        return 1, why
    why.append('the draft %s (%s) records %s, cut off at %s' % (tag, made['id'], sha[:10], when))
    log(why[-1])
    return status, why


def delete_tag(write, repo, tag, quiet=False):
    """Delete a nightly's tag; True when GitHub did (or there was none to
    delete and quiet is set)."""
    if not is_nightly_tag(tag):
        return False
    if write('DELETE', 'repos/%s/git/refs/tags/%s' % (repo, tag)) is None:
        if not quiet:
            log('::warning::could not delete the tag %s' % tag)
        return False
    return True


# --- retire ---------------------------------------------------------------

# the published nightlies that stay: the new one and the one before
KEPT = 2


def retire(api, write, repo, keep):
    """Delete the published nightlies but KEEP (a release id) and the
    newest others up to KEPT, each with its tag, and the first design's
    rolling tag once it is not kept. (status, why): a refusal is a
    warning, as the new nightly is already out."""
    found = published_all(api, repo)
    if found is None:
        return 1, ['::warning::the releases could not be read: the older nightlies stay']
    kept = [r for r in found if str(r['id']) == str(keep)]
    if not kept:
        return 1, ['::warning::the nightly %s is not among the published ones: nothing was deleted' % keep]
    why = []
    staying = kept + [r for r in found if str(r['id']) != str(keep)][:KEPT - 1]
    for r in found:
        if r in staying:
            continue
        if write('DELETE', 'repos/%s/releases/%s' % (repo, r['id'])) is None:
            why.append('::warning::the older nightly %s (%s) could not be deleted' % (r['tag_name'], r['id']))
            continue
        why.append('deleted the older nightly %s' % r['tag_name'])
        if all(r['tag_name'] != k['tag_name'] for k in staying) and not delete_tag(write, repo, r['tag_name']):
            why.append('::warning::its tag %s stays' % r['tag_name'])
    if all(r['tag_name'] != TAG for r in staying) and delete_tag(write, repo, TAG, quiet=True):
        why.append('deleted the tag %s of the first design' % TAG)
    return 0, why


# --- plan -----------------------------------------------------------------

def left_out(api, repo, run_id):
    """Whether a run packaged without something (a "left out (no_..."
    warning of its Package step, as release.yml checks); None when it
    cannot be read."""
    jobs = api('repos/%s/actions/runs/%s/jobs?per_page=100' % (repo, run_id))
    if not isinstance(jobs, dict) or not isinstance(jobs.get('jobs'), list) or not jobs['jobs']:
        return None
    for job in jobs['jobs']:
        notes = api('repos/%s/check-runs/%s/annotations?per_page=100' % (repo, job['id']))
        if not isinstance(notes, list):
            return None
        if any('left out (no_' in (n.get('message') or '') for n in notes):
            return True
    return False


# How many times a failed or cancelled build of the night's commit is run
# again (its failed jobs, GitHub's "Re-run failed jobs") before the night is
# given up: once, so that a check that failed by chance, or a build that a
# newer push replaced while it waited, costs the night a few hours and not a
# day, and a build that fails for a reason costs one build more, not one
# every hour.
RETRIES = 1


def find_build(api, repo, wf, artifacts, commit, ignore, retry=None, found=None):
    """(state, run id, why) of the platform's build of the commit: 'ready'
    (a run to take), 'waiting' (one has not finished, or retry ran the
    newest failed one again), 'failed' or 'none'. retry(run id) runs a
    failed run's failed jobs again and says whether GitHub took it; it is
    asked only of the newest failed run, and only while that run has been
    run fewer than RETRIES + 1 times. found, a dict, is given the commit
    the run taken was built from ('commit'): the night's commit, or an
    earlier one when only files this build leaves out changed since, which
    its packages name as their .commit (tools/oxt/package.py)."""
    answer = api('repos/%s/actions/workflows/%s/runs?branch=%s&per_page=%d' % (repo, wf, BRANCH, RUNS))
    if not isinstance(answer, dict) or not isinstance(answer.get('workflow_runs'), list):
        return 'none', None, 'the runs of %s could not be read' % wf
    known = {}
    busy = failed = None
    skipped = []
    # newest first, as GitHub lists them
    for run in answer['workflow_runs']:
        if run.get('event') not in mac_nightly.EVENTS:
            continue
        sha = run.get('head_sha') or ''
        if sha not in known:
            state, files = comparison(api, repo, sha, commit)
            if state == 'same':
                known[sha] = 'same'
            elif state == 'other':
                known[sha] = 'later'      # after the cutoff, or not main's line
            elif files is None or uses(files, ignore):
                known[sha] = 'older'
            else:
                known[sha] = 'same'       # only files this build leaves out changed
        if known[sha] == 'later':
            continue
        if known[sha] == 'older':
            break                         # every run below is older still
        if run.get('status') != 'completed':
            busy = busy or run.get('id')
            continue
        if run.get('conclusion') != 'success':
            failed = failed or run
            continue
        have = api('repos/%s/actions/runs/%s/artifacts?per_page=100' % (repo, run['id']))
        names = set(a.get('name') for a in (have or {}).get('artifacts', []) if not a.get('expired'))
        missing = [a for a in artifacts if a not in names]
        if missing:
            skipped.append('run %s no longer has %s' % (run['id'], ', '.join(missing)))
            continue
        out = left_out(api, repo, run['id'])
        if out is not False:
            skipped.append('run %s %s' % (run['id'], 'left something out of its packages' if out
                                          else 'could not be checked for packages left out'))
            continue
        if found is not None:
            found['commit'] = sha
        return 'ready', run['id'], 'run %s, of %s' % (run['id'], sha[:10])
    if busy:
        return 'waiting', busy, 'run %s has not finished' % busy
    if failed:
        # (only when no run of the commit passed or is running: one run
        # again by hand, or by an earlier plan, is taken or waited for)
        attempt = failed.get('run_attempt') or 1
        if retry is not None and attempt <= RETRIES and retry(failed['id']):
            return 'waiting', failed['id'], 'run %s %s; its failed jobs run again (attempt %d)' % (
                failed['id'], 'was cancelled' if failed.get('conclusion') == 'cancelled' else 'failed',
                attempt + 1)
        return 'failed', failed['id'], 'run %s failed' % failed['id']
    return 'none', None, '; '.join(skipped) or 'no build of %s on %s yet' % (commit[:10], BRANCH)


def version_at(api, repo, commit):
    answer = api('repos/%s/contents/ide/.version?ref=%s' % (repo, commit))
    if not isinstance(answer, dict) or answer.get('encoding') != 'base64':
        return None
    text = base64.b64decode(answer.get('content') or '').decode('utf-8', 'replace').strip()
    return text if release_assets.VERSION_RE.match(text) else None


def plan(args, api=android_runs.gh_api, write=gh_write):
    """(outputs, why)."""
    found = drafts(api, args.repo)
    if found is None:
        return {'ready': 'false'}, ['the releases could not be read']
    if not found:
        return {'ready': 'false'}, ['no nightly is waiting for its builds']
    draft = found[0]
    commit, when = marked(draft)
    why = ['the draft %s waits for the builds of %s (cutoff %s)' % (draft['tag_name'], commit[:10], when)]
    ignores = ignore_lists()
    outputs = {'draft': str(draft['id']), 'draft-tag': draft['tag_name'], 'commit': commit, 'cutoff': when}
    ready = True
    failed = False
    retry = None
    if getattr(args, 'retry', False):
        def retry(run_id):
            return write('POST', 'repos/%s/actions/runs/%s/rerun-failed-jobs' % (args.repo, run_id)) is not None
    for platform, wf, artifacts in PLATFORMS:
        got = {}
        state, run_id, said = find_build(api, args.repo, wf, artifacts, commit, ignores[wf], retry, got)
        if retry is not None and 'run again' in said:
            log('::notice::the %s build of the nightly\'s commit: %s' % (TITLES[platform], said))
        why.append('%s: %s' % (TITLES[platform], said))
        outputs['%s-run' % platform] = str(run_id or '')
        outputs['%s-commit' % platform] = got.get('commit', '') if state == 'ready' else ''
        ready = ready and state == 'ready'
        if state == 'failed':
            failed = True
            log('::warning::the %s build of the nightly\'s commit failed (%s); the nightly waits for '
                'the next night' % (TITLES[platform], said))
    version = version_at(api, args.repo, commit)
    if not version:
        why.append('ide/.version of %s could not be read' % commit[:10])
        ready = False
    outputs['version'] = version or ''
    outputs['ready'] = 'true' if ready else 'false'
    # (for the wait after a cutoff: a failed build ends it)
    outputs['failed'] = 'true' if failed else 'false'
    why.append('ready to publish' if ready else 'not ready yet')
    return outputs, why


# --- assemble and notes ---------------------------------------------------

def expected(version):
    """[(artifact, platform, [file names])] of a nightly: what a release
    takes of the builds' artifacts (release_assets.expected), the
    components the publish job packs from them (BUILT_HERE), and
    NIGHTLY_ONLY."""
    root = release_assets.package_root(version)
    return ([(artifact, platform, names) for artifact, platform, names in release_assets.expected(version)
             if artifact in ARTIFACTS or artifact in BUILT_HERE]
            + [(artifact, what, [root + suffix for suffix in suffixes])
               for artifact, what, suffixes in NIGHTLY_ONLY])


def assemble(version, artifacts_dir, out, log=log):
    """Problems (empty when the files are in out with one SHA256SUMS)."""
    problems = release_assets.Problems()
    if not release_assets.VERSION_RE.match(version):
        problems.add('--version', '%r is not a version' % version)
        return problems
    found = {}
    for artifact, platform, names in expected(version):
        folder = os.path.join(artifacts_dir, artifact)
        for name, digest in release_assets.check_artifact(folder, artifact, names, problems).items():
            if name in found:
                problems.add(artifact, '%s comes from %s as well' % (name, found[name][0]))
            found[name] = (artifact, folder, digest)
        log('%-28s %-17s checked against its %s' % (artifact, platform, release_assets.SUMS))
    if problems:
        return problems
    if os.path.isdir(out) and os.listdir(out):
        problems.add('--out', '%s is not empty' % out)
        return problems
    lines = release_assets.put_together(found, out)
    log('%d files in %s, and %s' % (len(lines), out, release_assets.SUMS))
    return problems


def built(commit):
    """The line of a nightly's notes that names a commit its packages were
    built from: an IDE whose .commit is that commit finds its nightly by
    it (oxtComponentsNightlyTag in ide/Toolset/libraries/
    oxtcomponents.livecodescript)."""
    return '<!-- nightly: built from %s -->' % commit


# The nightly's list of changes, sorted by the system each is about
# (sorted_changes), so that nobody has to read past the others' to find
# their own (micmac, openxtalk.org, 2026-12-28). Each section's heading,
# in the order they are shown, and what in a title names it. "Windows" at
# the start of a title is more often the plural (WINDOWS_PLURAL).
EVERY, PROJECT = 'For every system, or for several', 'Builds, tests and the project\'s pages'
SYSTEMS = (
    ('Windows', re.compile(r'\bWindows\b')),
    ('macOS', re.compile(r'\b(macOS|Macs?)\b')),
    ('Linux', re.compile(r'\b(Linux|GTK|GNOME|KDE|Wayland|X11|Raspberry Pi)\b')),
    ('Server and Private Back Ends', re.compile(r'\b(Server|Beyond Remote|Private Back Ends?)\b', re.I)),
    ('Web', re.compile(r'\b(Web(?! page)|web (IDE|standalones?|engine|player)|HTML5)\b')),
    ('Android and iOS', re.compile(r'\b(Android|iOS|iPhones?|iPads?)\b')),
)
WINDOWS_PLURAL = re.compile(r'^Windows (?!on Arm|and (?:macOS|Macs?|Linux|Android|iOS)\b|packages?\b|installer|engine|IDE|download|[0-9])')
PROJECT_AREA = re.compile(r'^(CI|Checks?|Tests?|Builds?|Releases?|Nightl(y|ies)|Website|Welcome pages?|Workflows?)\b[^:]*:')
CHANGE = re.compile(r'^[*-] (.*\S)[ \t\r]*$')


def change_section(title):
    """The section a change goes to, by its title ("Linux: a window has the
    size a script gave it"). A system's own section takes it only when the
    title is about that system alone: its area (what stands before the
    first colon) names one system and nothing follows a semicolon, or a
    title that says one thing names one. Anything less sure goes to EVERY,
    which everybody reads, so that nobody misses a change."""
    if PROJECT_AREA.match(title):
        return PROJECT
    plain = WINDOWS_PLURAL.sub('windows ', title)

    def named(text):
        return [name for name, words in SYSTEMS if words.search(text)]
    everywhere = named(plain)
    if len(everywhere) != 1 or ';' in plain:
        return EVERY
    area, colon, _ = plain.partition(':')
    if colon and named(area):
        return everywhere[0]
    if re.search(r',| and ', plain):
        return EVERY
    return everywhere[0]


def sorted_changes(changes):
    """A list of changes (Markdown, a change on each line that begins "* "
    or "- "), under a heading for each system. The sections with nothing in
    them are left out, a section keeps the list's order, and what follows
    the list stays behind it. A text with no such line comes back as it is."""
    lines = changes.strip().splitlines()
    first = next((i for i, line in enumerate(lines) if CHANGE.match(line)), None)
    if first is None:
        return changes.strip()
    last = first
    while last < len(lines) and (CHANGE.match(lines[last]) or not lines[last].strip()):
        last += 1
    sections = {}
    for line in lines[first:last]:
        change = CHANGE.match(line)
        if change:
            # (the address or number at the end is not part of the title)
            title = re.sub(r' \((https?://\S+|[^()]*#[0-9]+)\)$', '', change.group(1))
            sections.setdefault(change_section(title), []).append('* ' + change.group(1))
    out = [line for line in lines[:first] if line.strip() and line.strip() != "## What's Changed"]
    for name in (EVERY,) + tuple(name for name, _ in SYSTEMS) + (PROJECT,):
        if name in sections:
            out += ([''] if out else []) + ['### ' + name, ''] + sections[name]
    rest = '\n'.join(lines[last:]).strip()
    return '\n'.join(out + (['', rest] if rest else []))


def notes(commit, when, version, runs, server, repo, generated='', sums='', builds=None):
    """The nightly's notes (Markdown); runs: {platform: run id}; builds:
    {platform: the commit its run was built from}, which may be earlier
    than the night's commit (find_build), each named in a line of its own
    (built) for the IDEs of the nightly to find it by."""
    url = '%s/%s' % (server, repo)
    page = READ_IN.get(repo, repo)
    out = [mark(commit, when)]
    for sha in sorted(set((builds or {}).values())):
        out.append(built(sha))
    out += ['',
           '**A nightly build of OXT-Beyond, not a release.** It is main as it stood at the night\'s '
           'cutoff, %s UTC: everything merged by then, up to commit [%s](%s/commit/%s).'
           % (when.replace('T', ' ').rstrip('Z'), commit[:10], '%s/%s' % (server, page), commit),
           '',
           'Nothing was built for it: these are the packages that main\'s own builds made and tested, '
           'the ones a release would take. '
           + ', '.join('%s: [run %s](%s/actions/runs/%s)' % (TITLES[p], runs[p], url, runs[p])
                       for p, _, _ in PLATFORMS) + '.',
           '',
           LINUX_DOWNLOADS[release_assets.LINUX_GTK],
           '',
           'The components a Core download leaves out (the standalone runtimes for other platforms and '
           'the xTalk Suite extensions) are packed from those packages, as a release packs them. In a '
           'nightly, Tools > Components... installs them from the nightly it came from; once the next '
           'nightly replaces this one, download that one to add components.',
           '',
           'The file names and the IDE carry the version in ide/.version at that commit, %s. A nightly '
           'is for trying fixes before they are released; it has had less testing than a release, and '
           'the IDE\'s update check never offers one. For OXT-Beyond itself, take a release whose tag '
           'begins with v. Each night\'s nightly replaces the one before; the newest is always at '
           '%s.' % (version, NIGHTLY_PAGE % (server, page)),
           '',
           '`%s-remote-kit.zip` is Beyond Remote\'s kit, experimental: the server library, the web '
           'client, the web servers\' settings, a sample and the Deploy to Server window, for a back end '
           'of one\'s own. The IDE carries the same files (File > Deploy to Server). Releases do not '
           'carry the kit yet.' % release_assets.package_root(version),
           '']
    if generated.strip():
        out += ['## Changes since the last release', '',
                sorted_changes(release_notes.without_authors(generated)), '']
    if sums.strip():
        out += ['## SHA256SUMS', '', '```', sums.strip(), '```', '']
    return '\n'.join(out)


# --- main -----------------------------------------------------------------

def write_outputs(path, outputs):
    if path:
        with open(path, 'a', encoding='utf-8') as f:
            for key in sorted(outputs):
                f.write('%s=%s\n' % (key, outputs[key]))


def write_summary(path, title, lines):
    if path:
        with open(path, 'a', encoding='utf-8') as f:
            f.write('### %s\n\n' % title)
            for line in lines:
                f.write('- %s\n' % line)
            f.write('\n')


def main(argv=None, api=android_runs.gh_api, write=gh_write):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    sub = ap.add_subparsers(dest='command', required=True)
    repo_default = os.environ.get('GH_REPO') or os.environ.get('GITHUB_REPOSITORY')
    summary_default = os.environ.get('GITHUB_STEP_SUMMARY')
    c = sub.add_parser('cutoff', help='take main\'s commit for tonight, and start its builds')
    c.add_argument('--repo', default=repo_default)
    c.add_argument('--dry-run', action='store_true', help='say what would be done, and change nothing')
    c.add_argument('--output', default=os.environ.get('GITHUB_OUTPUT'))
    c.add_argument('--if-due', action='store_true',
                   help='only when no cutoff has been taken since the night began')
    c.add_argument('--summary', default=summary_default)
    d = sub.add_parser('due', help='whether the night\'s cutoff is still owed (due=true or false)')
    d.add_argument('--repo', default=repo_default)
    d.add_argument('--output', default=os.environ.get('GITHUB_OUTPUT'))
    d.add_argument('--summary', default=summary_default)
    p = sub.add_parser('plan', help='whether the night\'s builds are there')
    p.add_argument('--repo', default=repo_default)
    p.add_argument('--output', default=os.environ.get('GITHUB_OUTPUT'))
    p.add_argument('--summary', default=summary_default)
    p.add_argument('--retry', action='store_true',
                   help='run the failed jobs of a failed build of the night\'s commit again, once')
    a = sub.add_parser('assemble', help='check the packages and put them in one folder')
    a.add_argument('--version', required=True)
    a.add_argument('--artifacts', required=True)
    a.add_argument('--out', required=True)
    n = sub.add_parser('notes', help='write the nightly\'s notes')
    n.add_argument('--commit', required=True)
    n.add_argument('--cutoff', required=True)
    n.add_argument('--version', required=True)
    n.add_argument('--runs', required=True, help=','.join('%s=ID' % p for p, _, _ in PLATFORMS))
    n.add_argument('--builds', required=True, help='%s: the commits the runs were built from'
                   % ','.join('%s=COMMIT' % p for p, _, _ in PLATFORMS))
    n.add_argument('--repo', default=repo_default)
    n.add_argument('--server', default=os.environ.get('GITHUB_SERVER_URL', 'https://github.com'))
    n.add_argument('--generated', help='a file with GitHub\'s generated list of changes')
    n.add_argument('--sums', help='the SHA256SUMS file')
    n.add_argument('--out', required=True)
    r = sub.add_parser('retire', help='delete the published nightlies but one, and their tags')
    r.add_argument('--repo', default=repo_default)
    r.add_argument('--keep', required=True, help='the id of the nightly that stays')
    r.add_argument('--summary', default=summary_default)
    args = ap.parse_args(argv)
    if args.command in ('cutoff', 'due', 'plan', 'notes', 'retire') and not args.repo:
        ap.error('give --repo, or set GH_REPO or GITHUB_REPOSITORY')

    if args.command == 'cutoff':
        status, why = cutoff(args, api=api)
        # taken=false: --if-due found the night's cutoff taken already, and
        # this run does not wait for the night's builds
        write_outputs(args.output, {'taken': 'false' if getattr(args, 'taken', True) is False else 'true'})
        write_summary(args.summary, 'Nightly cutoff', why)
        return status
    if args.command == 'due':
        due, why = owed(api, args.repo, datetime.datetime.now(datetime.timezone.utc),
                        os.environ.get('GITHUB_RUN_ID'))
        for line in why:
            log(line)
        write_outputs(args.output, {'due': 'true' if due else 'false'})
        write_summary(args.summary, 'Nightly cutoff owed?', why)
        return 0
    if args.command == 'plan':
        outputs, why = plan(args, api=api, write=write)
        for line in why:
            log(line)
        write_outputs(args.output, outputs)
        write_summary(args.summary, 'Nightly builds', why)
        return 0
    if args.command == 'retire':
        status, why = retire(api, write, args.repo, args.keep)
        for line in why:
            log(line)
        write_summary(args.summary, 'Older nightlies', why)
        return status
    if args.command == 'assemble':
        problems = assemble(args.version, args.artifacts, args.out)
        if problems:
            release_assets.report(problems, 'The nightly\'s files')
            return 1
        return 0
    runs = dict(item.split('=', 1) for item in args.runs.split(',') if '=' in item)
    platforms = [p for p, _, _ in PLATFORMS]
    if set(runs) != set(platforms):
        ap.error('--runs names %s' % ', '.join(platforms))
    builds = dict(item.split('=', 1) for item in args.builds.split(',') if '=' in item)
    if set(builds) != set(platforms) or \
            not all(re.match(r'^[0-9a-f]{40}$', sha) for sha in builds.values()):
        ap.error('--builds names the commit of each of %s, 40 hex digits' % ', '.join(platforms))

    def text(path):
        if not path:
            return ''
        with open(path, encoding='utf-8') as f:
            return f.read()
    body = notes(args.commit, args.cutoff, args.version, runs, args.server, args.repo,
                 text(args.generated), text(args.sums), builds)
    with open(args.out, 'w', encoding='utf-8', newline='\n') as f:
        f.write(body)
    return 0


if __name__ == '__main__':
    sys.exit(main())
