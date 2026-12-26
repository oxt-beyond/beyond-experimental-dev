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

"""Whether a pull request's run may keep the result of its last finished
round instead of building and testing the same change again.

  python3 tools/ci/kept_result.py --repo OWNER/NAME --workflow FILE
      --head-repo OWNER/NAME --branch NAME --merge SHA --run ID
      [--output FILE] [--summary FILE]

Every push to a pull request started its builds, its web IDE run and its
Android engine again, also when the push only took in main or only
reworded a changelog line: about two hours, and fourteen hours of
machines, for a change that had just passed. So the first job of those
workflows asks this script, once it knows that the pull request is no
draft, and the others skip when the answer is that the result is kept.

THE RULE. The result of an earlier round is kept when

  - it is the newest run of the same workflow for the same branch of the
    same repository that did any work (one that was skipped as a draft's,
    or that kept a result itself, did none, and one that a newer push
    replaced before anything failed says nothing: the runs before it are
    looked at), it passed, and it was started at most HOURS ago; and
  - the pull request's change to the files that the workflow uses (its own
    `paths-ignore` or `paths` list says which) is the same as it was then:
    the same files, each with the same content before the change and the
    same content after it. "Then" is the pull request's commit of that
    round against the commit of main it had last taken in; "now" is the
    commit GitHub tests, which is that change merged into the newest main,
    against that main.

So a file that both main and the pull request have changed since builds
again, and so does a changed merge, a revert, and anything the pull
request itself adds. What is not tested again is the same change on top of
what other pull requests brought to main in the meantime, each of which
passed its own round: two changes that work apart and not together show in
the night's builds of main (nightly.py), or in the next round of either.

EVERY DOUBT BUILDS. A question that GitHub does not answer, a commit that
cannot be fetched, a round that failed or cannot be read: the run builds,
as it did before this script. So does every run while main's protection
waits for checks by name: a job of a matrix that is skipped reports none
under its own name (build-windows.yml, "THE DRAFT GATE"), and the pull
request would wait for it for good. And a run that somebody runs again by
hand builds (the workflows ask only on a run's first attempt), which is
how to have a kept result built after all.

It writes build=false and kept=<the earlier run's page> to --output when the
result is kept, build=true otherwise, and says why in the log; a kept result
also in a notice on the run's page and in --summary. Exit status 0 either
way. Standard library only, with git and the gh command (GH_TOKEN).
"""

import argparse
import datetime
import os
import subprocess
import sys
import tempfile
import urllib.parse

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)

from workflow_paths import gh_api, matches, names, paths, paths_ignore  # noqa: E402

# The oldest round whose result is kept: main is built every night, and a
# change that has not been tested on top of a newer main for longer than that
# is tested again
HOURS = 24
# The runs looked at, newest first (a page of GitHub's answer)
RUNS = 30
# The jobs that decide what a run does. A run in which no other job passed
# did no work: it was a draft's, or it kept a result itself.
DECIDING = ('Draft check', 'What the change needs')
BAD = ('failure', 'timed_out', 'startup_failure', 'action_required')


def log(text=''):
    print(text, flush=True)


class Commits:
    """The commits compared, fetched by their ids into a repository of this
    script's own: their lists of files, none of the files."""

    def __init__(self, url, folder):
        self.url, self.folder = url, folder
        self.git('init', '-q', '--bare', '.')

    def git(self, *args):
        env = dict(os.environ, GIT_TERMINAL_PROMPT='0')
        for name in ('GIT_DIR', 'GIT_WORK_TREE', 'GIT_INDEX_FILE'):
            env.pop(name, None)
        done = subprocess.run(['git'] + list(args), cwd=self.folder, env=env, capture_output=True, timeout=60)
        if done.returncode != 0:
            raise OSError('git %s: %s' % (args[0], done.stderr.decode('utf-8', 'replace').strip()[:300]))
        return done.stdout

    def fetch(self, *commits, **options):
        # a commit, and one before it when that is wanted, not the history;
        # GitHub's token answers when the repository asks for one
        self.git('-c', 'credential.helper=', '-c', 'credential.helper=!gh auth git-credential',
                 'fetch', '-q', '--no-tags', '--depth=%d' % options.get('depth', 1), '--filter=blob:none',
                 self.url, *commits)

    def parents(self, commit):
        return self.git('rev-list', '--parents', '-n', '1', commit).decode('ascii').split()[1:]

    def change(self, base, head, uses):
        """What head changes of base, in the files that uses() takes: the
        path of each, and its kind and content before and after."""
        fields = self.git('diff-tree', '-r', '-z', '--raw', '--no-renames', '--no-abbrev',
                          base, head).split(b'\0')
        changed = {}
        for meta, path in zip(fields[0::2], fields[1::2]):
            path = path.decode('utf-8', 'backslashreplace')
            if uses(path):
                changed[path] = meta.decode('ascii').lstrip(':')
        return changed


def used_by(workflow, folder=None):
    """A function that says whether a workflow uses a file: its pull
    requests' `paths` list, or everything but its `paths-ignore` list, as
    GitHub reads them. None when it has neither."""
    path = os.path.join(folder or os.path.join(REPO, '.github', 'workflows'), workflow)
    ignore, only = paths_ignore(path), paths(path)
    if ignore:
        return lambda name: not matches(name, ignore)
    if only:
        return lambda name: matches(name, only)
    return None


def when(text):
    return datetime.datetime.strptime(text, '%Y-%m-%dT%H:%M:%SZ').replace(tzinfo=datetime.timezone.utc)


def jobs_of(api, repo, run):
    """The jobs of a run's newest attempt, or None when they cannot all be
    read."""
    jobs, page = [], 1
    while True:
        answer = api('repos/%s/actions/runs/%s/jobs?per_page=100&page=%d' % (repo, run['id'], page))
        if not isinstance(answer, dict) or not isinstance(answer.get('jobs'), list):
            return None
        jobs += answer['jobs']
        if len(jobs) >= answer.get('total_count', 0) or not answer['jobs']:
            return jobs if len(jobs) >= answer.get('total_count', 0) else None
        page += 1


def came_to(api, repo, run):
    """What an earlier run came to: 'passed' (it did its work and passed),
    'nothing' (it did none, or was replaced by a newer push before anything
    failed), or 'failed' (or what cannot be told from that)."""
    conclusion = run.get('conclusion')
    if run.get('status') == 'completed' and conclusion not in ('success', 'cancelled', 'skipped'):
        return 'failed'
    jobs = jobs_of(api, repo, run)
    if jobs is None or any(job.get('conclusion') in BAD for job in jobs) and conclusion != 'success':
        return 'failed'
    if conclusion == 'success' and any(job.get('conclusion') == 'success' and job.get('name') not in DECIDING
                                       for job in jobs):
        return 'passed'
    return 'nothing'


def last_round(api, repo, workflow, head_repo, branch, run_id, now):
    """(run, why): the newest finished round of the pull request's branch,
    or None and why there is none to go by."""
    since = now - datetime.timedelta(hours=HOURS)
    answer = api('repos/%s/actions/workflows/%s/runs?event=pull_request&branch=%s&created=%s'
                 '&exclude_pull_requests=true&per_page=%d'
                 % (repo, workflow, urllib.parse.quote(branch, safe=''),
                    urllib.parse.quote('>=' + since.strftime('%Y-%m-%dT%H:%M:%SZ'), safe=''), RUNS))
    if not isinstance(answer, dict) or not isinstance(answer.get('workflow_runs'), list):
        return None, 'the earlier runs could not be read'
    earlier = [run for run in answer['workflow_runs']
               if run['id'] < run_id and run.get('event') == 'pull_request' and run.get('head_branch') == branch
               and (run.get('head_repository') or {}).get('full_name') == head_repo
               and when(run['created_at']) >= since]
    for run in sorted(earlier, key=lambda run: run['id'], reverse=True):
        result = came_to(api, repo, run)
        if result == 'passed':
            return run, ''
        if result == 'failed':
            return None, 'the last round, run %s, did not pass' % run['id']
    return None, 'no round of this branch has finished in the last %d hours' % HOURS


def waits_for_checks(api, repo, base):
    """Whether merging into the branch base waits for checks by their
    names (branch protection, or a ruleset); True when that cannot be
    read."""
    branch = urllib.parse.quote(base, safe='')
    answer, rules = api('repos/%s/branches/%s' % (repo, branch)), api('repos/%s/rules/branches/%s' % (repo, branch))
    if not isinstance(answer, dict) or not isinstance(rules, list):
        return True
    checks = (answer.get('protection') or {}).get('required_status_checks') or {}
    return bool(checks.get('contexts') or checks.get('checks')
                or any(rule.get('type') == 'required_status_checks' for rule in rules))


def kept(api, repo, workflow, head_repo, branch, merge, run_id, uses, url=None, now=None, main='main'):
    """(run, why): the earlier run whose result this one keeps, or None,
    and why, in a line. merge: the commit this run tests, the pull
    request's branch merged into main."""
    now = now or datetime.datetime.now(datetime.timezone.utc)
    if waits_for_checks(api, repo, main):
        return None, '%s\'s protection may wait for this run\'s checks by name' % main
    run, why = last_round(api, repo, workflow, head_repo, branch, run_id, now)
    if run is None:
        return None, why
    then = run['head_sha']
    try:
        with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as folder:
            commits = Commits(url or 'https://github.com/%s' % repo, folder)
            commits.fetch(merge, depth=2)
            parents = commits.parents(merge)
            if len(parents) != 2:
                return None, '%s is not the pull request merged into %s' % (merge[:10], main)
            newest = parents[0]
            # the second page has the common ancestor and no list of files
            answer = api('repos/%s/compare/%s...%s?per_page=1&page=2' % (repo, newest, then))
            base = ((answer or {}).get('merge_base_commit') or {}).get('sha')
            if not base:
                return None, 'what %s changed of %s could not be read' % (then[:10], main)
            commits.fetch(base, then)
            before, after = commits.change(base, then, uses), commits.change(newest, merge, uses)
    except (OSError, ValueError, subprocess.SubprocessError) as e:
        return None, 'the commits could not be compared (%s)' % e
    if not after:
        return None, 'the change has no file that this workflow uses'
    differ = sorted(path for path in set(before) | set(after) if before.get(path) != after.get(path))
    if differ:
        return None, ('since the last round, run %s, the change differs in %s'
                      % (run['id'], names(differ)))
    hours = (now - when(run['created_at'])).total_seconds() / 3600
    return run, ('run %s built and tested the same change %s, and passed'
                 % (run['id'], 'less than an hour ago' if hours < 1 else
                    'an hour ago' if hours < 2 else '%d hours ago' % hours))


def tell(run, why, summary=None):
    """Says on the run's page that a result was kept, and whose."""
    page = run.get('html_url') or ''
    log('::notice title=The last round\'s result is kept::This run builds nothing: %s. '
        'Its packages and reports are at %s . To build all the same, choose "Re-run all jobs".' % (why, page))
    if summary:
        with open(summary, 'a', encoding='utf-8') as f:
            f.write('### The last round\'s result is kept\n\n'
                    'This run builds nothing: [run %s](%s) built and tested the same change, and passed. Since '
                    'then the pull request has only taken in `main`, or changed files that this workflow does '
                    'not use.\n\n'
                    '- The packages and the reports are [that run\'s](%s).\n'
                    '- `main` is built every night, with every change merged into it.\n'
                    '- To build all the same, choose "Re-run all jobs".\n\n' % (run['id'], page, page))


def main(argv=None, api=gh_api, url=None, now=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--repo', required=True, help='OWNER/NAME')
    ap.add_argument('--workflow', required=True,
                    help='the workflow\'s file, or github.workflow_ref, which ends in it')
    ap.add_argument('--head-repo', required=True, help='the repository the pull request comes from')
    ap.add_argument('--branch', required=True, help='the pull request\'s branch')
    ap.add_argument('--merge', required=True, help='the commit this run tests (github.sha)')
    ap.add_argument('--run', required=True, type=int, help='this run\'s id')
    ap.add_argument('--output', help='the step\'s outputs file ($GITHUB_OUTPUT)')
    ap.add_argument('--summary', help='the job\'s summary ($GITHUB_STEP_SUMMARY)')
    args = ap.parse_args(argv)
    # OWNER/NAME/.github/workflows/FILE@REF
    workflow = args.workflow.split('@')[0].split('/')[-1]
    uses = used_by(workflow)
    if uses is None:
        run, why = None, '%s does not say which files it uses' % workflow
    else:
        run, why = kept(api, args.repo, workflow, args.head_repo, args.branch, args.merge, args.run, uses,
                        url=url, now=now)
    if run is None:
        log('This run builds: %s.' % why)
    else:
        tell(run, why, args.summary)
    if args.output:
        with open(args.output, 'a', encoding='utf-8') as f:
            f.write('build=%s\nkept=%s\n' % ('true' if run is None else 'false',
                                             (run or {}).get('html_url') or ''))
    return 0


if __name__ == '__main__':
    sys.exit(main())
