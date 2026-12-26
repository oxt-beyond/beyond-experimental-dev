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

"""Starts the macOS build of main's newest commit, once a night.

  python3 tools/ci/mac_nightly.py --repo OWNER/NAME [--branch main]
      [--workflow build-macos.yml] [--dry-run] [--summary FILE]

Since December 2026 a push to main starts no macOS build
(.github/workflows/build-macos.yml). GitHub runs five macOS jobs of the
account at a time, and main's macOS builds, one merge after another, built
and tested again what each pull request's own build had passed: about a
third of the account's macOS time in the 36 hours measured, when pull
requests waited hours for a Mac. Every night the nightly build's cutoff
(.github/workflows/nightly.yml, through tools/ci/nightly.py) makes this
decision for each build workflow instead; mac-nightly.yml runs it by hand. It starts the workflow on the branch
(workflow_dispatch), unless

  - the branch's newest commit has a run of the workflow already, started
    on the branch by a push (before December 2026) or by hand (by this
    script, by tag-release.yml, or by a person), finished or not, and not
    cancelled; or
  - every file that changed since the commit of the newest such run is in
    the workflow's paths-ignore list, which keeps a pull request that
    changes only those from starting the build too (the documentation, the
    changelog, the other platforms' files and so on).

A question GitHub does not answer in full (the commit or the runs could
not be read, a comparison that may leave files out) starts the build.
Releases do not wait for a night: tag-release.yml starts the macOS build
of the commit it tags when it has none, and release.yml takes the
packages of a run that passed, or builds its own.

Exit status 0, also when nothing is started; 1 when GitHub does not start
the run. Standard library only, with the gh command (GH_TOKEN).
"""

import argparse
import os
import re
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)

import android_runs  # noqa: E402  (glob_regex, matches, compared, gh_api, names)

WORKFLOW = 'build-macos.yml'
# the events of a run on the branch that built it as main is built: a push
# (until December 2026) and a run by hand (this script's, tag-release.yml's)
EVENTS = ('push', 'workflow_dispatch')
# a run that ended so does not count as a build of its commit
NOT_BUILT = ('cancelled', 'skipped')
RUNS = 30
# the dispatch is tried this many times, with a wait between the tries
TRIES = 3


def log(text=''):
    print(text, flush=True)


def paths_ignore(path):
    """The paths-ignore list of the workflow file at path: the `- '...'`
    lines after its first `paths-ignore:` that is followed by a list (in
    the other build workflows the list of the push trigger, given to the
    pull request's by a YAML anchor), comments skipped, up to the first
    other line. Empty when the file has none."""
    patterns, inside = [], False
    with open(path, encoding='utf-8') as f:
        for line in f:
            text = line.strip()
            if not inside:
                inside = re.match(r'^paths-ignore:(\s*&[\w-]+)?\s*$', text) is not None
                continue
            if not text or text.startswith('#'):
                continue
            item = re.match(r'''^-\s+(['"])(.+)\1\s*$''', text)
            if not item:
                break
            patterns.append(item.group(2))
    return patterns


def counts(run):
    """Whether a run of the workflow on the branch built its commit, or is
    building it: started as main's builds are, and not cancelled."""
    return run.get('event') in EVENTS and run.get('conclusion') not in NOT_BUILT


def decide(api, repo, branch, workflow, ignore):
    """(start, why): whether to start the workflow on the branch, and why,
    a line each."""
    head = api('repos/%s/commits/%s' % (repo, branch))
    if not isinstance(head, dict) or not head.get('sha'):
        return True, ['%s\'s newest commit could not be read: the build starts' % branch]
    sha = head['sha']
    answer = api('repos/%s/actions/workflows/%s/runs?branch=%s&per_page=%d' % (repo, workflow, branch, RUNS))
    if not isinstance(answer, dict) or not isinstance(answer.get('workflow_runs'), list):
        return True, ['the runs of %s on %s could not be read: the build starts' % (workflow, branch)]
    # newest first, as GitHub lists them
    built = [run for run in answer['workflow_runs'] if counts(run)]
    for run in built:
        if run.get('head_sha') == sha:
            return False, ['%s\'s newest commit, %s, has its build already: run %s (%s)'
                           % (branch, sha[:10], run.get('id'), run.get('conclusion') or run.get('status'))]
    if not built:
        return True, ['no build of %s on %s in its newest %d runs: the build starts' % (workflow, branch, RUNS)]
    last = built[0]
    base = last.get('head_sha') or ''
    changed = android_runs.compared(api, repo, base, sha) if base else None
    if changed is None:
        return True, ['the files changed since %s (run %s) could not all be read: the build starts'
                      % (base[:10] or 'the last build', last.get('id'))]
    uses = sorted(set(p for p in changed if not android_runs.matches(p, ignore)))
    if not uses:
        return False, ['since %s (run %s), %s changed only files the build leaves out (%s): nothing to build'
                       % (base[:10], last.get('id'), branch, android_runs.names(sorted(set(changed))) or 'none')]
    return True, ['%s changed since %s (run %s): the build starts'
                  % (android_runs.names(uses), base[:10], last.get('id'))]


def start(repo, workflow, branch, tries=TRIES, sleep=time.sleep):
    """Starts the workflow on the branch (workflow_dispatch); whether
    GitHub took it."""
    command = ['gh', 'api', '-X', 'POST', 'repos/%s/actions/workflows/%s/dispatches' % (repo, workflow),
               '-f', 'ref=%s' % branch]
    for attempt in range(1, tries + 1):
        try:
            out = subprocess.run(command, capture_output=True, text=True, timeout=60)
            said = (out.stderr or out.stdout).strip()
            if out.returncode == 0:
                return True
        except (OSError, subprocess.TimeoutExpired) as e:
            said = str(e)
        log('gh api POST .../%s/dispatches (try %d of %d): %s' % (workflow, attempt, tries, said[:300]))
        if attempt < tries:
            sleep(attempt * 5)
    return False


def main(argv=None, api=android_runs.gh_api):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--repo', default=os.environ.get('GH_REPO') or os.environ.get('GITHUB_REPOSITORY'),
                    help='OWNER/NAME (default: GH_REPO or GITHUB_REPOSITORY)')
    ap.add_argument('--branch', default='main', help='the branch to build (default: main)')
    ap.add_argument('--workflow', default=WORKFLOW, help='the workflow file to start (default: %s)' % WORKFLOW)
    ap.add_argument('--dry-run', action='store_true', help='say what would be done, and start nothing')
    ap.add_argument('--summary', default=os.environ.get('GITHUB_STEP_SUMMARY'),
                    help='a file to add the outcome to (default: GITHUB_STEP_SUMMARY)')
    args = ap.parse_args(argv)
    if not args.repo:
        ap.error('give --repo, or set GH_REPO or GITHUB_REPOSITORY')
    ignore = paths_ignore(os.path.join(REPO, '.github', 'workflows', args.workflow))
    if not ignore:
        log('::warning::%s has no paths-ignore list, so any change starts the build' % args.workflow)
    go, why = decide(api, args.repo, args.branch, args.workflow, ignore)
    for line in why:
        log(line)
    status = 0
    if not go:
        outcome = 'nothing started'
    elif args.dry_run:
        outcome = 'dry run: %s would be started on %s' % (args.workflow, args.branch)
    elif start(args.repo, args.workflow, args.branch):
        outcome = 'started %s on %s' % (args.workflow, args.branch)
    else:
        outcome = 'GitHub did not start %s on %s' % (args.workflow, args.branch)
        log('::error::%s' % outcome)
        status = 1
    log(outcome)
    if args.summary:
        with open(args.summary, 'a', encoding='utf-8') as f:
            f.write('### Nightly macOS build\n\n')
            for line in why + [outcome]:
                f.write('- %s\n' % line)
            f.write('\n')
    return status


if __name__ == '__main__':
    sys.exit(main())
