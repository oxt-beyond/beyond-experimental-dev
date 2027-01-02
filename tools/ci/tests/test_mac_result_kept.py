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

"""What a function gives its caller on a Mac whose screen is updated in
between.

A window update on macOS 11 and later runs the run loop for a moment
(OXTMacPlatformWindow::DoUpdate, engine/src/mac-window.mm), and a message
that comes in there runs its handler at once. Every handler starts by
emptying the result, which is also where a function's value waits for its
caller. Since 0.2.4 an update a script asked for can come after a later
statement (OXTRedrawIsScreenUpdateDue, engine/src/redraw.cpp), so also right
after a return: the IDE tour stopped once on "invalid_type: general",
because the IDE's list of its metadata types had come back empty while its
menu bar was being restored (#821's run on Apple silicon), and the windows
it shows took the focus from one another.

So an update on a Mac keeps the result, and what kind of result it is. It
sets the value aside, not the variable, because externals are given the
result through a container on it that is made once
(OXTExternalContextQuery, engine/src/externalv1.cpp); engine/test/
test_variable.cpp tries that exchange. The IDE tour's step result-kept
(tools/ci/ui-tour.livecodescript) minimizes and restores a window on a real
Mac, so that the focus moves while a function and a command return. This
test reads the source, so that every platform's checks hold the rule and
the step.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import unittest

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))


def read(*parts):
    with open(os.path.join(REPO, *parts), encoding='utf-8') as f:
        return f.read()


def between(text, start, end):
    at = text.index(start)
    return text[at:text.index(end, at)]


class AnUpdateKeepsTheResult(unittest.TestCase):

    def setUp(self):
        self.source = read('engine', 'src', 'redraw.cpp')

    def test_every_update_of_a_mac_does(self):
        update = between(self.source, '\nvoid OXTRedrawDoUpdateScreen(void)\n', '\n}\n')
        kept = update.index('OXTScriptResultKeeper t_keep_result;')
        # on the Mac alone, where an update lets messages in
        self.assertEqual(update[:kept].rstrip().splitlines()[-1], '#if defined(_MAC_DESKTOP)')
        # before the first window is updated, for the whole of the update
        self.assertLess(kept, update.index('OXTOpenStacksGet('))
        self.assertLess(kept, update.index('sptr->openrect('))
        self.assertLess(kept, update.index('sptr -> applyupdates()'))
        # and the function has no other way to the windows
        self.assertEqual(self.source.count('applyupdates()'), 1)

    def test_what_is_kept_comes_back(self):
        keep = between(read('engine', 'src', 'scriptresult.cpp'), '\nOXTScriptResultKeeper::OXTScriptResultKeeper(void)\n', '\n////')
        start, end = keep.split('OXTScriptResultKeeper::~OXTScriptResultKeeper(void)')
        # what runs in the update starts with no result
        self.assertRegex(start, r': m_mode\(s_mode\)\s*\{\s*m_value \. type = kOXTExecValueTypeNone;')
        self.assertRegex(start, r's_result->exchangevalue\(m_value\);\s*s_mode = kOXTExecResultModeReturn;\s*\}')
        # and what it leaves goes, when the script's own is back
        self.assertRegex(end, r's_result->exchangevalue\(m_value\);\s*s_mode = static_cast<OXTExecResultMode>\(m_mode\);'
                              r'\s*\}\s*OXTExecTypeRelease\(m_value\);\s*\}')

    def test_the_result_stays_the_same_variable(self):
        # An external keeps a container on the variable that the result was
        # when the first external asked for it
        external = read('engine', 'src', 'externalv1.cpp')
        self.assertRegex(external, r'if \(s_external_v1_result == nil\)\s*\{\s*'
                                   r'if \(s_external_v1_result_container == nil\)\s*s_external_v1_result_container = '
                                   r'new \(nothrow\) OXTContainer\(OXTScriptResultGetVariable\(\)\);')
        self.assertNotIn('OXTScriptResultGetVariable', self.source)
        # and nothing makes the result another variable, but where the engine
        # starts and stops
        places = re.findall(r'\n(\w[^\n]*\))\n\{((?:(?!\n\}).)*(?:\bs_result\s*=[^=]|delete s_result|, s_result\))'
                            r'(?:(?!\n\}).)*)\n\}', read('engine', 'src', 'scriptresult.cpp'), re.S)
        self.assertEqual([place[0] for place in places],
                         ['bool OXTScriptResultInitialize(void)', 'void OXTScriptResultFinalize(void)'])

    def test_a_value_is_exchanged_and_not_copied(self):
        body = between(read('engine', 'src', 'variable.cpp'), '\nvoid OXTVariable::exchangevalue(OXTExecValue& x_value)\n', '\n}\n')
        self.assertEqual([line.strip() for line in body.strip().splitlines()[2:]],
                         ['OXTExecValue t_value = value;', 'value = x_value;', 'x_value = t_value;'])

    def test_a_statement_is_what_an_update_can_follow(self):
        # the reason for it: the update comes after the return, and the
        # caller reads the value only then
        handler = between(read('engine', 'src', 'handler.cpp'), '\nExec_stat OXTHandler::exec(', '\n}\n')
        self.assertLess(handler.index('tspr->exec_ctxt(ctxt);'), handler.index('OXTActionsRunAfterStatement();'))
        call = between(read('engine', 'src', 'keywords.cpp'), '\nvoid OXTFuncref::eval_ctxt(', '\n}\n')
        self.assertLess(call.index('function.exec(ctxt'), call.index('OXTScriptResultFinishFunction('))


class TheTourTriesIt(unittest.TestCase):

    def setUp(self):
        self.tour = read('tools', 'ci', 'ui-tour.livecodescript')
        self.step = between(self.tour, '\non tour_result_kept\n', '\nend tour_result_kept\n')

    def test_where_it_runs(self):
        steps = re.search(r'^constant kSteps = "([^"]+)"', self.tour, re.M).group(1).split(',')
        self.assertEqual(steps.index('result-kept'), steps.index('minimize-restore') + 1)
        # the newest macOS too, in its own job
        only = re.search(r'--appearance light --timeout 900 --only (\S+)',
                         read('.github', 'workflows', 'build-macos.yml')).group(1).split(',')
        self.assertIn('result-kept', only)
        for step in only:
            self.assertIn(step, steps)

    def test_the_screen_is_unlocked(self):
        # the step before it can leave the screen locked, and then no window
        # is updated, in a return or anywhere else
        self.assertRegex(self.step, r'tourWait \d+\n(\s*--[^\n]*\n)*\s*tourUnlockScreen "result-kept"\n')
        self.assertLess(self.step.index('tourUnlockScreen "result-kept"'), self.step.index('repeat while gTourKeptRan is empty'))
        self.assertNotIn('lock screen', self.step.split('tourUnlockScreen "result-kept"', 1)[1])

    def test_nothing_else_lets_the_messages_in(self):
        loop = between(self.step, 'repeat while gTourKeptRan is empty', '\n            end repeat\n')
        # a wait lets them in as well, and there is no value to lose
        self.assertNotRegex(loop, r'(?i)\bwait\b|tourWait|tourRecord|tourShot')
        # What changes on the screen before each call. The first change is
        # shown at once, since the update before it was long ago, and so are
        # the first few after a wait; what comes in at the return is the
        # update of one after those
        changes = int(re.search(r'repeat with tChange = 1 to (\d+)\n\s*'
                                r'set the text of field "Count" of stack kKeptScreen to [^\n]*\n\s*'
                                r'end repeat\n', loop).group(1))
        early = int(re.search(r'kOXTRedrawEarlyUpdates = (\d+);', read('engine', 'src', 'redraw.cpp')).group(1))
        self.assertGreater(changes, 1 + early)
        # then the window is minimized or restored, and the call is next, so
        # that the first update after it, which moves the focus, is the one
        # in the return
        self.assertRegex(loop, r'end repeat\n\s*'
                               r'if tCalls is 1 then set the iconic of stack kKeptWindow to tIconic\n\s*'
                               r'if tKind is "function" then\n\s*'
                               r'put tourKeptValue\(tBytes\) into tKept\n\s*'
                               r'else\n\s*'
                               r'tourKeptCommand tBytes\n\s*'
                               r'put the result into tKept\n\s*'
                               r'end if\n\s*'
                               r'if tKept is not "kept" then add 1 to tLost$')

    def test_the_updates_come_in_the_returns(self):
        # one statement each, its return, which works for longer than an
        # update is ever put off
        digests = 3
        for kind, name in (('function', 'tourKeptValue'), ('command', 'tourKeptCommand')):
            body = between(self.tour, '\n%s %s pBytes\n' % (kind, name), '\nend %s\n' % name).strip().splitlines()[1:]
            self.assertEqual([line.strip() for line in body],
                             ['return char 1 to 4 of ("kept"%s)' % (' & md5Digest(pBytes)' * digests)], name)
        longest = float(re.search(r's_screen_update_due = t_finished \+ OXTMin\(OXTMax\([^;]*, ([\d.]+)\);',
                                  read('engine', 'src', 'redraw.cpp')).group(1))
        works = int(re.search(r'if the milliseconds - tStarted >= (\d+) then exit repeat',
                              between(self.tour, '\nfunction tourKeptBytes\n', '\nend tourKeptBytes\n')).group(1))
        self.assertGreater(digests * works, 1000 * longest)

    def test_it_says_what_came_in(self):
        # the focus is what moves (a window minimized by a script is sent no
        # iconifyStack), and both windows note it
        noted = re.search(r'repeat for each item tMessage in "([^"]+)"', self.step).group(1).split(',')
        for message in ('suspendStack', 'resumeStack', 'focusIn', 'focusOut'):
            self.assertIn(message, noted)
        for window in ('kKeptWindow', 'kKeptScreen'):
            self.assertRegex(self.step, r'\n\s*tourTbMake %s, [^\n]*, tScript\n' % window)
        # with the handlers that were running, by which the step tells
        # whether it had anything to catch
        self.assertIn('the executionContexts into gTourKeptRan', self.step)
        self.assertIn('tourKeptWhen(gTourKeptRan)', self.step)
        when = between(self.tour, '\nfunction tourKeptWhen pRan\n', '\nend tourKeptWhen\n')
        self.assertIn('if line -2 of pRan contains ",tour_result_kept," then', when)

    def test_a_lost_value_fails(self):
        self.assertIn('repeat for each item tKind in "function,command"', self.step)
        self.assertIn('repeat for each item tIconic in "true,false"', self.step)
        self.assertIn('if tLost > 0 then put tSaid & return after tFails', self.step)
        # both windows go, whatever happened
        after = self.step.split('end try', 1)[1]
        self.assertIn('if there is a stack kKeptWindow then delete stack kKeptWindow', after)
        self.assertIn('if there is a stack kKeptScreen then delete stack kKeptScreen', after)
        self.assertIn('if tFails is not empty then throw', after)


if __name__ == '__main__':
    unittest.main()
