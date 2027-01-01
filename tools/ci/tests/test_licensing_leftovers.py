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

"""What LiveCode's commercial licensing left in the code, and stays gone.

  - libURL's certificate checks: libUrlSetSSLVerification sets one switch
    for the whole IDE, so an IDE script that turns it off turns it off for
    every later https request of the session. RevOnline, LiveCode's old
    stack-sharing service, did that before every query (#713); no IDE
    script may.
  - RevOnline itself: its stacks, its Preferences card, the start-up hook
    that opened it and the command that shared a stack with it are gone,
    and nothing of the IDE asks for it.
  - The menubar's "OpenXTalk" pill and the dictionary's edition links
    open the OpenXTalk forum: no LiveCode Ltd sales page, no tracking
    parameters, and no fetch of http://google.com/ first.
  - The environment stack, which starts the IDE: LiveCode's activation is
    gone from it (its cards, its behaviors, the http posts to runrev.com
    and livecode.com), and it neither reads nor writes LiveCode's licence
    folder (RunRev/Licenses). It still gives the engine the Community
    licence with no limits.
  - The engine: no trial builds (banner, time limit) and no limits on
    dynamic scripting; "the scriptLimits" stays, and answers 0,0,0,0.

What the source can show without an engine; the engine tests check the
scriptLimits and that long scripts are not refused
(tests/lcs/core/engine/engine.livecodescript).

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import unittest

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
# Where the IDE's scripts are: the script-only stacks, and the scripts of the
# binary stacks as text
ROOTS = ('ide', 'ide-support', 'stack-scripts')
# The one script that may name the switch in code: libURL, which defines it
LIBURL = os.path.join(REPO, 'ide-support', 'revliburl.livecodescript')
HOME = os.path.join(REPO, 'ide', 'Toolset', 'home.livecodescript')
IDELIB = os.path.join(REPO, 'ide', 'Toolset', 'libraries', 'revidelibrary.8.livecodescript')
DICTIONARY = os.path.join(REPO, 'ide', 'Toolset', 'palettes', 'dictionary', 'behaviors',
                          'revdictionarybehavior.livecodescript')
ENVIRONMENT = os.path.join(REPO, 'engine', 'src', 'environment')
ENGINE_GYP = os.path.join(REPO, 'engine', 'engine.gyp')
ENGINE_SRC = os.path.join(REPO, 'engine', 'src')


def read(path):
    with open(path, encoding='utf-8-sig', errors='replace') as f:
        return f.read()


def code(text):
    """The script without its comments (/* */ blocks, and what follows
    --, # or // on a line, outside a string), for what it does and not
    what is said of it."""
    text = re.sub(r'/\*.*?\*/', '', text, flags=re.S)
    out = []
    for line in text.split('\n'):
        in_string = False
        for i, c in enumerate(line):
            if c == '"':
                in_string = not in_string
            elif not in_string and (line.startswith('--', i) or line.startswith('//', i) or c == '#'):
                line = line[:i]
                break
        out.append(line)
    return '\n'.join(out)


def cpp_code(text):
    """C++ without its comments."""
    text = re.sub(r'/\*.*?\*/', '', text, flags=re.S)
    return re.sub(r'//[^\n]*', '', text)


def handler(text, name):
    m = re.search(r'^(?:private +)?(?:on|command|function) +%s\b.*?^end +%s\b' % (re.escape(name), re.escape(name)),
                  text, re.M | re.S)
    if m is None:
        raise AssertionError('no handler %s' % name)
    return m.group(0)


def ide_scripts():
    for root in ROOTS:
        for folder, dirs, files in os.walk(os.path.join(REPO, root)):
            for name in files:
                if name.endswith('.livecodescript'):
                    yield os.path.join(folder, name)


def grep_ide(pattern, skip=()):
    found = []
    for path in ide_scripts():
        rel = os.path.relpath(path, REPO).replace(os.sep, '/')
        if rel in skip:
            continue
        for n, line in enumerate(code(read(path)).split('\n'), 1):
            if re.search(pattern, line, re.I):
                found.append('%s:%d: %s' % (rel, n, line.strip()))
    return found


class TheScan(unittest.TestCase):
    def test_it_sees_the_ide(self):
        # (a scan that found no scripts would pass whatever they held)
        paths = [os.path.relpath(p, REPO).replace(os.sep, '/') for p in ide_scripts()]
        self.assertGreater(len(paths), 1000)
        self.assertIn('ide/Toolset/home.livecodescript', paths)
        self.assertIn('stack-scripts/ide/Toolset/palettes/revresourcecenter.rev.bst/scripts/'
                      'stack_revResourceCenter.livecodescript', paths)

    def test_the_comment_cutter_keeps_code(self):
        self.assertEqual(code('put "a -- b" into x -- c'), 'put "a -- b" into x ')
        self.assertEqual(code('/* x\nlibUrlSetSSLVerification false */y'), 'y')


class CertificateChecks(unittest.TestCase):
    def test_no_ide_script_turns_them_off(self):
        found = grep_ide(r'\blibUrlSetSSLVerification\b', skip=('ide-support/revliburl.livecodescript',))
        self.assertEqual(found, [], 'an IDE script sets libURL\'s certificate checks for the whole IDE')

    def test_libURL_still_has_the_switch(self):
        # A script of the user's may still turn the checks off for itself
        self.assertRegex(read(LIBURL), r'(?m)^on libUrlSetSSLVerification pWhich$')


class RevOnline(unittest.TestCase):
    def test_its_stacks_are_gone(self):
        palettes = os.path.join(REPO, 'ide', 'Toolset', 'palettes')
        left = [n for n in os.listdir(palettes) if n.lower().startswith('revonline')]
        self.assertEqual(left, [])
        self.assertFalse(os.path.exists(os.path.join(palettes, 'behaviors', 'revonlinestackbehavior.livecodescript')))
        scripts = os.path.join(REPO, 'stack-scripts', 'ide', 'Toolset', 'palettes')
        self.assertEqual([n for n in os.listdir(scripts) if n.lower().startswith('revonline')], [])

    def test_nothing_asks_for_it(self):
        # Its handlers (revOnline..., rvo...), its stacks by name, its
        # start-up preference. Left alone on purpose: oxtRemoveRevOnlineKey,
        # which takes RevOnline's mark out of a user's stack when it is
        # saved as a standalone (what a standalone holds must not change),
        # and the edition table's revonline_hilite_color (a value a plugin
        # may ask for)
        found = grep_ide(r'\brevOnline(?!_hilite_color\b)\w*\s*\(|\b(?:send|dispatch)\b.*stack\s+"revOnline'
                         r'|\brevOnline(?:Pref|Session|Show|Library|Delete|Cache|Login)\w*\b|\brvo\w+'
                         r'|\bcStartupRevOnline\b|\brevGoOnline\b|\brevIDEShareStack\b')
        self.assertEqual(found, [])

    def test_the_resource_center_does_not_ask_it_to_cancel(self):
        rc = read(os.path.join(REPO, 'stack-scripts', 'ide', 'Toolset', 'palettes', 'revresourcecenter.rev.bst',
                               'scripts', 'stack_revResourceCenter.livecodescript'))
        body = code(handler(rc, 'resourceDownloadCancel'))
        self.assertNotIn('revOnline', body)
        self.assertNotIn('Licensed Download', body)
        self.assertIn('unload url sResourceDownloadURL', body)
        patch = read(os.path.join(REPO, 'tools', 'oxt', 'ide-stack-patches', 'resource-center-no-revonline.txt'))
        self.assertIn('file: Toolset/palettes/revresourcecenter.rev', patch)

    def test_the_preferences_have_no_card_for_it(self):
        scripts = os.path.join(REPO, 'stack-scripts', 'ide', 'Toolset', 'palettes', 'revpreferencesgui.rev.bst',
                               'scripts')
        for name in os.listdir(scripts):
            self.assertNotIn('card "RevOnline"', read(os.path.join(scripts, name)), name)
        with open(os.path.join(REPO, 'ide', 'Toolset', 'palettes', 'revpreferencesgui.rev'), 'rb') as f:
            stack = f.read()
        self.assertTrue(stack.startswith(b'REVO7000'))
        self.assertNotIn(b'revOnlinePrefLoad', stack)


class UpgradeLinks(unittest.TestCase):
    def test_no_ide_script_fetches_google_to_see_a_connection(self):
        self.assertEqual(grep_ide(r'"https?://(?:www\.)?google\.com/?"'), [])

    def test_the_pill_opens_the_forum(self):
        body = code(handler(read(IDELIB), 'ideShowUpgradeOptions'))
        self.assertIn('launch url oxtEnvironmentEditionProperty("upgrade_url")', body)
        self.assertNotIn('start center', body)
        self.assertNotIn('edition_external_url', body)
        # the forum is the upgrade_url (of the one edition there is: LiveCode's
        # other editions' settings are gone)
        table = code(handler(read(HOME), 'oxtEnvironmentEditionProperty'))
        for edition in ('communityplus', 'indy', 'commercial', 'business', 'professional'):
            self.assertNotIn('"%s"' % edition, table)
        self.assertRegex(table, r'case "upgrade_url"\s*\n\s*return "https://www\.openxtalk\.org/forum/"')

    def test_no_edition_links_to_livecode_ltd(self):
        table = code(handler(read(HOME), 'oxtEnvironmentEditionProperty'))
        self.assertNotIn('livecode.com', table)
        urls = re.findall(r'"(https?://[^"]*)"', table)
        self.assertTrue(urls)
        self.assertEqual(set(urls), {'https://www.openxtalk.org/forum/'}, urls)

    def test_the_dictionary_adds_no_tracking(self):
        body = code(handler(read(DICTIONARY), 'showUpgradeOptions'))
        self.assertNotIn('utm_', body)
        self.assertIn('edition_external_url', body)


class Environment(unittest.TestCase):
    def setUp(self):
        self.script = read(os.path.join(ENVIRONMENT, 'stackbehavior.livecodescript'))
        self.code = code(self.script)

    def test_it_talks_to_no_server(self):
        self.assertNotRegex(self.code, r'(?i)https?://')
        self.assertNotRegex(self.code, r'(?im)^\s*post\b')
        self.assertNotIn('revLoadLibrary', self.code)

    def test_it_leaves_the_licence_folder_alone(self):
        self.assertNotRegex(self.code, r'(?i)licenses|\.lclk|\.lcld|\.lcf\b|specialFolderPath')
        self.assertNotRegex(self.code, r'(?i)\binto +url\b|\bopen +file\b(?!.*sLogPath)|create +folder')

    def test_it_still_gives_the_community_licence(self):
        body = code(handler(self.script, 'licenseUnlock'))
        for line in ('put "community" into tSettings["class"]',
                     'put "macosx,windows,linux,ios,android,html5" into tSettings["deploy"]',
                     'put "LiveCode Community User" into tSettings["name"]',
                     'put empty into tSettings["organization"]',
                     'do "set the revLicenseLimits to tSettings"'):
            self.assertIn(line, body)
        startup = code(handler(self.script, 'startup'))
        self.assertIn('licenseUnlock', startup)
        self.assertIn('return sHomePath', startup)

    def test_its_activation_is_gone(self):
        for name in ('performAutomaticActivation', 'performFacelessActivation', 'performFacelessDeactivation',
                     'accountCreate', 'storeActivationDetails', 'storeLicenseForVersion', 'fetchLicenseForVersion',
                     'firstRun'):
            self.assertNotRegex(self.script, r'(?m)^(?:private +)?(?:on|command|function) +%s\b' % name)

    def test_the_build_lists_the_files_there_are(self):
        gyp = read(ENGINE_GYP)
        listed = set(re.findall(r"'src/environment/([^']+)'", gyp))
        there = {n for n in os.listdir(ENVIRONMENT) if n.endswith('.livecodescript')}
        self.assertEqual(listed, there)
        self.assertEqual(there, {'stackbehavior.livecodescript'})

    def test_the_stack_keeps_only_its_launch_card(self):
        with open(os.path.join(REPO, 'engine', 'src', 'environment.livecode'), 'rb') as f:
            stack = f.read()
        self.assertTrue(stack.startswith(b'REVO7000'))
        self.assertIn(b'EnvironmentStackBehavior,environment/stackbehavior.livecodescript', stack)
        for gone in (b'AccountSignup', b'Automatic Activation', b'EnvironmentResources', b'Unlicensed',
                     b'Buy Now', b'Introduction', b'GetStarted'):
            self.assertNotIn(gone, stack)


class Engine(unittest.TestCase):
    def test_no_limits_on_dynamic_scripting(self):
        h = cpp_code(read(os.path.join(ENGINE_SRC, 'license.h')))
        for field in ('script_limit', 'do_limit', 'using_limit', 'insert_limit'):
            self.assertNotIn(field, h)
        for name in os.listdir(ENGINE_SRC):
            if name.endswith(('.cpp', '.h', '.mm')):
                text = cpp_code(read(os.path.join(ENGINE_SRC, name)))
                self.assertNotRegex(text, r'\b(?:script|do|using|insert)_limit\b', name)
                self.assertNotRegex(text, r'\bEE_(?:DO|START|INSERT)_NOTLICENSED\b(?!,)', name)

    def test_the_scriptLimits_stay(self):
        body = cpp_code(read(os.path.join(ENGINE_SRC, 'exec-engine.cpp')))
        m = re.search(r'void OXTEngineEvalScriptLimits\(.*?\n}', body, re.S)
        self.assertIsNotNone(m)
        self.assertIn('OXTSTR("0,0,0,0")', m.group(0))

    def test_no_trial_builds(self):
        deploy_h = cpp_code(read(os.path.join(ENGINE_SRC, 'deploy.h')))
        for field in ('banner_class', 'banner_timeout', 'banner_stackfile'):
            self.assertNotIn(field, deploy_h)
        self.assertNotRegex(deploy_h, r'\buint32_t timeout;')
        deploy = cpp_code(read(os.path.join(ENGINE_SRC, 'deploy.cpp')))
        self.assertNotIn('t_is_trial', deploy)
        self.assertNotIn('kOXTCapsuleSectionTypeBanner', deploy)
        self.assertNotIn('"banner_class"', deploy)
        standalone = cpp_code(read(os.path.join(ENGINE_SRC, 'mode_standalone.cpp')))
        for name in ('mode_standalone.cpp', 'mode_standalone.h', 'mode_standalone_startup.cpp',
                     'mode_standalone_startup-android.cpp', 'em-standalone-startup.cpp'):
            text = cpp_code(read(os.path.join(ENGINE_SRC, name)))
            self.assertNotIn('execution_timeout', text, name)
            self.assertNotIn('banner_stackfile', text, name)
        # A standalone still reads the sections a capsule may hold, the
        # prologue's timeouts and a banner, rather than refuse to start
        self.assertIn('case kOXTCapsuleSectionTypeBanner:', standalone)
        self.assertIn('case kOXTCapsuleSectionTypePrologue:', standalone)
        # and the capsule's layout is unchanged
        capsule = read(os.path.join(ENGINE_SRC, 'capsule.h'))
        self.assertRegex(capsule, r'uint32_t banner_timeout;\s*\n\s*uint32_t program_timeout;')


if __name__ == '__main__':
    unittest.main()
