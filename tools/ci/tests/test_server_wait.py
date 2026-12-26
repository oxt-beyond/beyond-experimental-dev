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

"""A server engine that waits sleeps (MCUIDC::wait in engine/src/uidc.cpp).

Every wait of the Linux server engine also looked whether there was something
on its standard input, which nothing reads. The input of a service or of a
cron job is at its end from the start, and that counts as something: "wait 10
seconds" went round and round, with a whole processor, until the time was
over. (The engine of a server did so on Windows with any input. There
engine/test/test_notify.cpp has the check for it.)

What stays as it was: a wait lasts its time, "send ... in" works in it, and
"wait for messages" and "wait until" go on at once when the input is at its
end.

The tests run when OXT_SERVER_ENGINE names a Linux server engine and skip
without one (the build workflows give it).

  OXT_SERVER_ENGINE=.../server-community \\
    python3 -m unittest discover -s tools/ci/tests -p test_server_wait.py
"""

import os
import subprocess
import sys
import tempfile
import unittest

ENGINE = os.environ.get('OXT_SERVER_ENGINE', '')


def processor_seconds():
    # (Windows has no such module, and skips these tests)
    import resource
    used = resource.getrusage(resource.RUSAGE_CHILDREN)
    return used.ru_utime + used.ru_stime


@unittest.skipUnless(ENGINE and sys.platform.startswith('linux'),
                     'needs OXT_SERVER_ENGINE, a Linux server engine')
class TheServerEngine(unittest.TestCase):
    def run_script(self, body, stdin=subprocess.DEVNULL):
        """What the script writes, and the seconds of a processor it takes."""
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, 'wait.lc')
            with open(path, 'w', encoding='utf-8') as f:
                f.write('<?lc\n' + body + '\n?>\n')
            before = processor_seconds()
            proc = subprocess.run([ENGINE, path], stdin=stdin, capture_output=True, text=True, timeout=60, cwd=tmp)
            used = processor_seconds() - before
        self.assertEqual(proc.returncode, 0, proc.stdout + proc.stderr)
        return proc.stdout.split('\n'), used

    def check_wait(self, wait, stdin):
        lines, used = self.run_script('put the milliseconds into tStart\n' + wait + '\n'
                                      'put the milliseconds - tStart', stdin)
        self.assertGreaterEqual(int(lines[0]), 2000, 'it lasts its time')
        self.assertLess(int(lines[0]), 4000, 'and no longer')
        self.assertLess(used, 1, 'and the engine sleeps')

    def test_a_wait_with_an_input_that_is_at_its_end(self):
        self.check_wait('wait 2 seconds', subprocess.DEVNULL)

    def test_a_wait_with_messages(self):
        self.check_wait('wait 2 seconds with messages', subprocess.DEVNULL)

    def test_a_wait_with_something_on_the_input(self):
        # which stays there for a script to read
        with tempfile.TemporaryFile() as f:
            f.write(b'a line\n')
            f.seek(0)
            self.check_wait('wait 2 seconds', f)
            f.seek(0)
            lines, _ = self.run_script('wait 100 milliseconds\nread from stdin for 1 line\nput "[" & it & "]"', f)
        self.assertEqual(lines[:2], ['[a line', ']'])

    def test_a_message_in_a_wait(self):
        lines, used = self.run_script(
            'on later\n  put "sent" & return\nend later\n'
            'send "later" to me in 1 second\n'
            'wait 2 seconds with messages\n'
            'put "waited" & return')
        self.assertEqual(lines[:2], ['sent', 'waited'])
        self.assertLess(used, 1)

    def test_what_ends_with_the_input(self):
        lines, _ = self.run_script(
            'put the milliseconds into tStart\n'
            'wait for messages\n'
            'put the milliseconds - tStart & return\n'
            'put the milliseconds + 500 into tEnd\n'
            'wait until the milliseconds >= tEnd\n'
            'put the milliseconds - tEnd & return\n'
            'wait until the milliseconds >= tEnd + 500 with messages\n'
            'put the milliseconds - tEnd - 500 & return')
        for line in lines[:3]:
            self.assertLess(int(line), 200)


if __name__ == '__main__':
    unittest.main()
