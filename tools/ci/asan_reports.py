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

"""Sums up the reports that AddressSanitizer, or UndefinedBehaviorSanitizer,
wrote while an engine built with it ran the tests
(.github/workflows/asan.yml).

  python3 tools/ci/asan_reports.py FOLDER

FOLDER is where the log_path of ASAN_OPTIONS or UBSAN_OPTIONS put them
(log_path=FOLDER/asan writes one file, FOLDER/asan.<process>, for each
engine that found an error). Reports of one kind (the same error, in the
same function: the first of the stack that is not the sanitizer's or the C
library's) are listed together, with the first frames of the first one's
stack and the files of the rest, so that one bug that 50 tests reach reads
as one bug. A file with no error in it (a warning only) is listed apart and
does not count.

AddressSanitizer ends the engine at its first error, so a file of its has
one. UndefinedBehaviorSanitizer lets it go on, and a file of its can have
many; those of one line of the source, and of one kind, are one. The
numbers in its words ("2147483647 + 1 cannot be represented") are those of
the first one.

Exit status: 0 when no file has an error (or there is no FOLDER: no
engine found one), 1 when one has, 2 when FOLDER cannot be read. With
GITHUB_STEP_SUMMARY set, the same list goes into the job's summary.
"""

import argparse
import os
import re
import sys

# The first line of a report: "==1337==ERROR: AddressSanitizer: <kind> ..."
# (LeakSanitizer's, when it is on, starts the same way)
ERROR = re.compile(r'^==\d+==ERROR: (\w+Sanitizer): (.*)$', re.M)
# UndefinedBehaviorSanitizer's: "../../engine/src/util.cpp:1275:13: runtime
# error: left shift of negative value -2", and its stack, if it has one
UNDEFINED = re.compile(r'^(?P<place>\S+:\d+):\d+: runtime error: (?P<what>.*)$', re.M)
# What differs in its words from one time to the next: addresses and numbers
# (not the 32 of "32-bit type", nor those in a name)
NUMBER = re.compile(r'0x[0-9a-f]+|(?<![\w.])-?(?:\d+(?:\.\d+)?(?:e[+-]?\d+)?|nan|inf)(?![\w.-])')
SUMMARY = re.compile(r'^SUMMARY: (\w+Sanitizer: .*)$', re.M)
FRAME = re.compile(r'^\s*#\d+ 0x[0-9a-f]+ in .*$', re.M)
# A frame's function and where it is, the frame's last word: "#2 0xc4c869
# in OXTAsyncJobsShell ../../engine/src/async.cpp:1208" (a C++ function's
# parameters have spaces in them)
FRAME_PARTS = re.compile(r'#\d+ 0x[0-9a-f]+ in (.*) (\S+)$')
# Frames that say where the error was seen, not where it is: the
# sanitizer's interceptors (memset, memcpy) and the C library's headers
NOT_OURS = ('libsanitizer', 'sanitizer_common', '/usr/include/', 'libc.so', 'libc_start')

FRAMES_SHOWN = 8
# A fault that every engine runs into has a file from each of thousands
FILES_SHOWN = 20


class Undefined:
    """One report of UndefinedBehaviorSanitizer, of the many that a file can have."""

    is_error = True

    def __init__(self, path, match, text):
        self.path = path
        self.kind = '%s (%s)' % (NUMBER.sub('N', match.group('what')), match.group('place'))
        self.said = '%s: %s' % (match.group('place'), match.group('what'))
        frames = []
        for line in text[match.end() + 1:].split('\n'):
            if FRAME.match(line):
                frames.append(line.strip())
            elif frames or UNDEFINED.match(line):
                break
        self.frames = [self.said] + frames[:FRAMES_SHOWN]


class Report:
    """One file that log_path wrote, as AddressSanitizer does."""

    def __init__(self, path, text):
        self.path = path
        self.text = text
        error = ERROR.search(text)
        summary = SUMMARY.search(text)
        self.is_error = error is not None
        self.frames = [f.strip() for f in FRAME.findall(text)[:FRAMES_SHOWN]]
        if error:
            # what went wrong, without the address or the sizes:
            # "heap-use-after-free on address 0x...", "SEGV on unknown
            # address 0x...", "out of memory: allocator is trying to ..."
            what = '%s: %s' % (error.group(1), re.split(r' on |: | 0x', error.group(2))[0])
            where = first_own_frame(self.frames)
            self.kind = '%s in %s' % (what, where) if where else (
                summary.group(1) if summary else what)
        else:
            self.kind = None


def first_own_frame(frames):
    """'function (file:line)' of the first frame that is the program's own,
    or None."""
    for frame in frames:
        parts = FRAME_PARTS.search(frame)
        if parts and not any(x in frame for x in NOT_OURS):
            return '%s (%s)' % (parts.group(1), parts.group(2))
    return None


def read_reports(folder):
    """The reports in folder, in name order; none when it does not exist."""
    if not os.path.isdir(folder):
        return []
    reports = []
    for name in sorted(os.listdir(folder)):
        path = os.path.join(folder, name)
        if os.path.isfile(path):
            with open(path, encoding='utf-8', errors='replace') as f:
                text = f.read()
            undefined = {}
            for match in UNDEFINED.finditer(text):
                report = Undefined(path, match, text)
                undefined.setdefault(report.kind, report)
            reports.extend(undefined.values())
            if not undefined or ERROR.search(text):
                reports.append(Report(path, text))
    return reports


def group(reports):
    """{kind: [report, ...]} of the reports with an error, the kinds in the
    order they were first met."""
    kinds = {}
    for report in reports:
        if report.is_error:
            kinds.setdefault(report.kind, []).append(report)
    return kinds


def describe(reports):
    """The lines of the sum-up, as Markdown."""
    kinds = group(reports)
    others = [r for r in reports if not r.is_error]
    errors = sum(len(v) for v in kinds.values())
    if errors == 0:
        lines = ['The sanitizer reported no error.']
    else:
        lines = ['The sanitizer reported %d error(s), of %d kind(s):' % (errors, len(kinds)), '']
        for kind, members in kinds.items():
            lines.append('- **%s** (%d report(s))' % (kind, len(members)))
            lines.append('')
            lines.append('  ```')
            lines.extend('  ' + f for f in (members[0].frames or ['(no stack in %s)' % members[0].path]))
            lines.append('  ```')
            lines.append('')
            names = [os.path.basename(m.path) for m in members]
            if len(names) > FILES_SHOWN:
                names[FILES_SHOWN:] = ['and %d more' % (len(names) - FILES_SHOWN)]
            lines.append('  ' + ', '.join(names))
            lines.append('')
    if others:
        lines.append('')
        lines.append('Output that is no error (not counted): ' +
                     ', '.join(os.path.basename(r.path) for r in others))
    return lines


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('folder', help='the folder of ASAN_OPTIONS\'s log_path')
    args = ap.parse_args(argv)
    try:
        reports = read_reports(args.folder)
    except OSError as e:
        print('asan_reports: cannot read %s: %s' % (args.folder, e), file=sys.stderr)
        return 2
    lines = describe(reports)
    print('\n'.join(lines))
    summary = os.environ.get('GITHUB_STEP_SUMMARY')
    if summary:
        with open(summary, 'a', encoding='utf-8') as f:
            f.write('\n'.join(lines) + '\n')
    errors = sum(1 for r in reports if r.is_error)
    if errors and os.environ.get('GITHUB_ACTIONS') == 'true':
        print('::error::The sanitizer reported %d error(s), of %d kind(s); the run\'s artifacts have the reports' %
              (errors, len(group(reports))))
    return 1 if errors else 0


if __name__ == '__main__':
    sys.exit(main())
