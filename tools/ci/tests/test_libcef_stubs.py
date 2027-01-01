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

"""CEF 156 in the build: the generated files of thirdparty/libcef (the weak
stubs of libcef and the wrapper's source list) match what their
generators make of the vendored headers and sources, the stub generator's
rules, tools/cxx_by_std.sh (the C++20 compiler for the browser's sources
on the Linux build's GCC 9), and the CEF files the packages take.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.dirname(os.path.dirname(CI))
LIBCEF = os.path.join(REPO, 'thirdparty', 'libcef')
CXX_BY_STD = os.path.join(REPO, 'tools', 'cxx_by_std.sh')
FILES = os.path.join(CI, 'cef-156-files.txt')
sys.path.insert(0, os.path.join(REPO, 'tools', 'oxt'))


def generate(script, *args, cwd=LIBCEF):
    return subprocess.run([sys.executable, script] + list(args), cwd=cwd, check=True,
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE, universal_newlines=True)


def read(path):
    with open(path, encoding='utf-8') as f:
        return f.read()


class Generated(unittest.TestCase):
    def test_libcef_stubs_is_fresh(self):
        out = generate('gen_libcef_stubs.py', 'include').stdout
        self.assertEqual(out, read(os.path.join(LIBCEF, 'libcef.stubs')),
                         'run "python3 gen_libcef_stubs.py include > libcef.stubs" in thirdparty/libcef')

    def test_libcef_gypi_is_fresh(self):
        out = generate('gen_libcef_paths.py', 'libcef_dll').stdout
        self.assertEqual(out, read(os.path.join(LIBCEF, 'libcef.gypi')),
                         'run "python3 gen_libcef_paths.py libcef_dll > libcef.gypi" in thirdparty/libcef')

    def test_only_known_types_are_left_out(self):
        # What the generator does not know it writes as a comment, so the
        # function has no stub; these are Windows entry points and a test
        # function, which the browser does not call
        err = generate('gen_libcef_stubs.py', 'include').stderr
        unknown = set(re.findall(r'unknown type: (.+)', err))
        self.assertLessEqual(unknown, {'HINSTANCE', 'LPWSTR', 'mainPtr', 'wWinMainPtr', 'cef_test_cert_type_t'})

    def test_the_cef_version_matches_prebuilt(self):
        version = read(os.path.join(REPO, 'prebuilt', 'versions', 'cef')).strip()
        rev = read(os.path.join(REPO, 'prebuilt', 'versions', 'cef_buildrevision')).strip()
        chromium = read(os.path.join(REPO, 'prebuilt', 'versions', 'cefchromium')).strip()
        header = read(os.path.join(LIBCEF, 'include', 'cef_version.h'))
        self.assertIn('#define CEF_VERSION "%s+%s+chromium-%s"' % (version, rev, chromium), header)
        sums = read(os.path.join(REPO, 'prebuilt', 'cef-sha1sums'))
        for dist in ('linux64_minimal', 'windows64_minimal', 'windows32_minimal'):
            self.assertIn('cef_binary_%s+%s+chromium-%s_%s.tar.bz2' % (version, rev, chromium, dist), sums)

    def test_cef_config_keeps_x11_to_linux(self):
        text = read(os.path.join(LIBCEF, 'include', 'cef_config.h'))
        self.assertRegex(text, r'#if defined\(__linux__\)\n#define CEF_X11 1\n#endif')


def revbrowser_on_linux(text):
    """What revBrowser's app tells Chromium as it starts, on Linux alone."""
    app = re.search(r'\nclass OXTRevBrowserCefApp : public CefApp\n.*?\n\};\n', text, re.S).group(0)
    return re.search(r'\n#if defined\(__linux__\)\n(.*?)\n#endif\n', app, re.S).group(1)


class MainArgs(unittest.TestCase):
    def test_cef_gets_the_program_on_linux(self):
        # CEF 156 (Chrome's start-up) reads the program from the arguments
        # on Linux, which CEF 74 was given none of
        for path in ('libbrowser/src/libbrowser_cef.cpp', 'revbrowser/src/cefbrowser.cpp'):
            text = read(os.path.join(REPO, *path.split('/')))
            self.assertIn('readlink("/proc/self/exe"', text, path)
            self.assertIn('return CefMainArgs(1, s_argv);', text, path)
            self.assertRegex(text, r'#if defined\(__linux__\)\n\tCefMainArgs t_args = OXTCefLinuxMainArgs\(\);', path)

    def test_chromium_loads_no_gtk_3_into_the_gtk_2_engine(self):
        # Chromium's Linux UI would load GTK 3 beside the engine's GTK 2,
        # and CefInitialize crashed; the fallback UI loads no GTK
        for path in ('libbrowser/src/libbrowser_cef.cpp', 'revbrowser/src/cefbrowser.cpp'):
            text = read(os.path.join(REPO, *path.split('/')))
            self.assertRegex(text, r'if \(!p_command_line->HasSwitch\(kUiToolkit\)\)\n\t+'
                                   r'p_command_line->AppendSwitchWithValue\(kUiToolkit, "fallback"\);', path)
            self.assertIn('static const char kUiToolkit[] = "ui-toolkit";', text, path)
        lib = read(os.path.join(REPO, 'libbrowser', 'src', 'libbrowser_cef.cpp'))
        # in the browser process's own command line, before CEF reads it
        # (the child processes' would be too late: the UI is the browser's)
        m = re.search(r'void OnBeforeCommandLineProcessing\(.*?\n\t\}\n', lib, re.S)
        self.assertIsNotNone(m)
        self.assertIn('\t\tAppendLinuxUiToolkit(p_command_line);\n', m.group(0))
        m = re.search(r'void OnBeforeChildProcessLaunch\(.*?\n\t\}\n', lib, re.S)
        self.assertNotIn('AppendLinuxUiToolkit', m.group(0))
        rev = read(os.path.join(REPO, 'revbrowser', 'src', 'cefbrowser.cpp'))
        # revBrowser had no CefApp; it now has one, that gives the switch on Linux
        self.assertIn('\n\tCefRefPtr<CefApp> t_app = new OXTRevBrowserCefApp();\n', rev)
        self.assertIn('p_command_line->AppendSwitchWithValue(kUiToolkit, "fallback");', revbrowser_on_linux(rev))

    def test_chromium_is_told_x11_whatever_the_session_is_named(self):
        # Where XDG_SESSION_TYPE is "wayland" Chromium takes Wayland for
        # its own windows unless it is told a platform; the engine is an
        # X11 program there too, and its browser is the child of a stack's
        # X window (test_browser_wayland_session.py: what the Linux build
        # runs in such a session)
        for path in ('libbrowser/src/libbrowser_cef.cpp', 'revbrowser/src/cefbrowser.cpp'):
            text = read(os.path.join(REPO, *path.split('/')))
            self.assertRegex(text, r'if \(!p_command_line->HasSwitch\(kOzonePlatform\)\)\n\t+'
                                   r'p_command_line->AppendSwitchWithValue\(kOzonePlatform, "x11"\);', path)
            self.assertIn('static const char kOzonePlatform[] = "ozone-platform";', text, path)
        lib = read(os.path.join(REPO, 'libbrowser', 'src', 'libbrowser_cef.cpp'))
        # in the browser process's own command line, before Chromium chooses
        # (it hands its choice on to the child processes itself), on Linux alone
        m = re.search(r'void OnBeforeCommandLineProcessing\(.*?\n\t\}\n', lib, re.S)
        self.assertIsNotNone(m)
        self.assertRegex(m.group(0), r'#if defined\(TARGET_PLATFORM_LINUX\)\n(?:\t\t\w+\(p_command_line\);\n)*'
                                     r'\t\tAppendLinuxOzonePlatform\(p_command_line\);\n'
                                     r'(?:\t\t\w+\(p_command_line\);\n)*#endif\n')
        self.assertEqual(lib.count('AppendLinuxOzonePlatform(p_command_line);'), 1)
        m = re.search(r'#if defined\(TARGET_PLATFORM_LINUX\)\n\t// OXT-Beyond: \[\[ CEF 156 \]\] The engine is a GTK 2 '
                      r'program\..*?\n#endif\n', lib, re.S)
        self.assertIsNotNone(m)
        self.assertIn('static void AppendLinuxOzonePlatform(CefRefPtr<CefCommandLine> p_command_line)', m.group(0))
        rev = read(os.path.join(REPO, 'revbrowser', 'src', 'cefbrowser.cpp'))
        # revBrowser starts CEF itself where it is the first to make a browser
        self.assertIn('p_command_line->AppendSwitchWithValue(kOzonePlatform, "x11");', revbrowser_on_linux(rev))
        self.assertEqual(rev.count('AppendSwitchWithValue(kOzonePlatform'), 1)


class RevBrowserAsCef74(unittest.TestCase):
    """What revBrowser sends and reports where CEF 156 differs from CEF 74;
    the browser compatibility check runs them on Linux."""

    def setUp(self):
        self.text = read(os.path.join(REPO, 'revbrowser', 'src', 'cefbrowser.cpp'))

    def body(self, name):
        m = re.search(r'\n\t(?:virtual )?\w[\w *]* %s\(.*?\n\t\}\n' % name, self.text, re.S)
        self.assertIsNotNone(m, name)
        return m.group(0)

    def test_no_before_navigate_for_htmltext(self):
        # CEF 74's LoadString asked nothing: the htmltext page's own request
        # returns before browserBeforeNavigate
        body = self.body('OnBeforeBrowse')
        skip = body.index('m_pending_sources.Has(t_url)')
        self.assertLess(skip, body.index('CB_NavigateRequest'))
        self.assertIn('if (p_frame->IsMain() && !p_is_redirect && m_pending_sources.Has(t_url))\n\t\t\treturn false;',
                      body)
        source = read(os.path.join(REPO, 'libbrowser', 'src', 'libbrowser_cef_source.h'))
        self.assertIn('bool Has(const CefString &p_url)', source)

    def test_the_error_page_by_its_cef_74_url(self):
        self.assertIn('static const char kOXTCefErrorPageURL[] = "chrome-error://chromewebdata/";', self.text)
        end = self.body('OnLoadEnd')
        self.assertLess(end.index('CB_DocumentFailed('), end.index('CB_DocumentComplete(m_owner->GetInst(), kOXTCefErrorPageURL);'))
        self.assertIn('m_shows_error_page = true;', end)
        # a page that loads, or the next page that starts, leaves it
        self.assertIn('m_shows_error_page = false;', end)
        self.assertIn('m_shows_error_page = false;', self.body('OnLoadStart'))
        # the url property names it meanwhile
        self.assertIn('return OXTCefCopyText(m_client->MainFrameURL(m_browser->GetMainFrame()));', self.text)
        self.assertRegex(self.body('MainFrameURL'), r'if \(m_shows_error_page\)\n\t\t\treturn kOXTCefErrorPageURL;')


class WidgetAsCef74(unittest.TestCase):
    """The same for the browser widget (libbrowser)."""

    def setUp(self):
        self.text = read(os.path.join(REPO, 'libbrowser', 'src', 'libbrowser_cef.cpp'))

    def body(self, name):
        m = re.search(r'\n\t(?:virtual )?\w[\w *]* %s\(.*?\n\t\}\n' % name, self.text, re.S)
        self.assertIsNotNone(m, name)
        return m.group(0)

    def test_the_error_page_by_its_cef_74_url(self):
        self.assertIn('static const char kOXTCefErrorPageURL[] = "chrome-error://chromewebdata/";', self.text)
        end = self.body('OnLoadEnd')
        failed = end.index('m_owner->OnNavigationFailed(')
        load = end.index('m_owner->OnDocumentLoadComplete(t_frame, kOXTCefErrorPageURL);')
        nav = end.index('m_owner->OnNavigationComplete(t_frame, kOXTCefErrorPageURL);')
        self.assertLess(failed, load)
        self.assertLess(load, nav)
        self.assertIn('m_shows_error_page = true;', end)
        self.assertIn('m_shows_error_page = false;', end)
        self.assertIn('m_shows_error_page = false;', self.body('OnLoadStart'))
        url = re.search(r'bool OXTCefBrowserBase::GetURL\(char \*&r_url\)\n\{.*?\n\}', self.text, re.S).group(0)
        # an htmlText page's url stays empty, as CEF 74 left it
        self.assertLess(url.index('PageOrigin::kSetSource'), url.index('ShowsErrorPage()'))
        self.assertIn('t_url = kOXTCefErrorPageURL;', url)


class RendererMessages(unittest.TestCase):
    """CEF 156 sends a process message through a frame. A message the
    page's script sends (a handler call, the Linux focus request) goes
    through that script's frame: an iframe of another origin has its own
    renderer, with no main frame."""

    def test_script_messages_go_through_the_scripts_frame(self):
        for path in ('libbrowser/src/libbrowser_cefprocess.cpp', 'revbrowser/src/cefprocess.cpp'):
            text = read(os.path.join(REPO, *path.split('/')))
            helper = re.search(r'static inline bool OXTCefSendProcessMessageFromScript\(.*?\n\}\n', text, re.S)
            self.assertIsNotNone(helper, path)
            self.assertIn('CefRefPtr<CefFrame> t_frame = p_context->GetFrame();', helper.group(0))
            handler = re.search(r'(?:bool|void) OXTCefSendHandlerMessage\(.*?\n\}\n', text, re.S).group(0)
            self.assertIn('OXTCefSendProcessMessageFromScript(CefV8Context::GetCurrentContext(), PID_BROWSER, t_message);',
                          handler, path)
        focus = read(os.path.join(REPO, 'libbrowser', 'src', 'libbrowser_cef_take_focus_lnx.h'))
        focus = re.search(r'class OXTCefTakeFocusHandler.*?IMPLEMENT_REFCOUNTING', focus, re.S).group(0)
        self.assertIn('OXTCefSendProcessMessageFromScript(t_context, PID_BROWSER, t_message);', focus)
        self.assertNotIn('OXTCefSendProcessMessage(t_browser', focus)

    def test_a_click_into_a_page_gives_its_browser_the_keyboard(self):
        # (on Linux, where Chromium takes it itself only under some window
        # managers), in the browser widget and in revBrowser
        for process, browser, linux in (
                ('libbrowser/src/libbrowser_cefprocess.cpp', 'libbrowser/src/libbrowser_cef.cpp',
                 'defined(TARGET_PLATFORM_LINUX)'),
                ('revbrowser/src/cefprocess.cpp', 'revbrowser/src/cefbrowser.cpp', 'defined(__linux__)')):
            text = read(os.path.join(REPO, *process.split('/')))
            self.assertIn('#if %s\n#include "libbrowser_cef_take_focus_lnx.h"\n#endif\n' % linux, text, process)
            created = text[text.index('virtual void OnContextCreated('):]
            created = created[:created.index('\n\t}\n')]
            # each frame of the page, so before anything looks at which one it is
            self.assertIn('OXTCefAddTakeFocusListener(p_context);', created, process)
            self.assertNotIn('return', created[:created.index('OXTCefAddTakeFocusListener(p_context);')], process)
            text = read(os.path.join(REPO, *browser.split('/')))
            asked = text[text.index('t_message_name == OXT_CEFMSG_TAKE_FOCUS'):]
            self.assertIn('p_browser->GetHost()->SetFocus(true);', asked[:asked.index('return true;')], browser)


class SourceKey(unittest.TestCase):
    def test_the_key_has_no_fragment(self):
        # a base URL with a fragment: the request for it has none, so the
        # key is put together from the parts without the spec (CefCreateURL
        # takes one or the other), and loses any fragment left
        text = read(os.path.join(REPO, 'libbrowser', 'src', 'libbrowser_cef_source.h'))
        key = re.search(r'inline std::string OXTCefSourceKey\(const CefString &p_url\)\n\{.*?\n\}\n', text, re.S).group(0)
        self.assertIn('cef_string_clear(&t_without_spec.spec);', key)
        self.assertIn('cef_string_clear(&t_without_spec.fragment);', key)
        self.assertEqual(key.count('return OXTCefSourceKeyWithoutFragment('), 4)
        self.assertNotRegex(key, r'return (p_url|t_canonical)\.ToString\(\);')


class StubRules(unittest.TestCase):
    """The generator on headers of its own."""

    def stubs(self, files):
        d = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, d)
        for name, text in files.items():
            path = os.path.join(d, 'include', name)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, 'w') as f:
                f.write(text)
        gen = os.path.join(LIBCEF, 'gen_libcef_stubs.py')
        return generate(gen, 'include', cwd=d).stdout.splitlines()

    def test_types_and_optional_stubs(self):
        lines = self.stubs({
            'capi/cef_a_capi.h': 'CEF_EXPORT int64_t cef_a(uint32_t x, const char* y);\n'
                                 'CEF_EXPORT void cef_b(void);\n'
                                 'CEF_EXPORT cef_basetime_t cef_c(cef_basetime_t t);\n',
            'internal/cef_x_win.h': 'CEF_EXPORT int cef_w(int x);\n',
            'internal/cef_x_linux.h': 'CEF_EXPORT int cef_l(int x);\n',
            'test/cef_t_capi.h': 'CEF_EXPORT void* cef_t(void);\n',
            'views/cef_d_capi.h': 'CEF_EXPORT int cef_r(const cef_rect_t* r);\n'
                                  'CEF_EXPORT int cef_v(cef_rect_t r);\n',
        })
        self.assertEqual(lines[0], 'cef ./Externals/CEF/libcef ./Externals/CEF/libcef ./Externals/CEF/libcef')
        body = set(lines[1:])
        self.assertIn('\tcef_a: (integer,pointer) -> (integer64)', body)
        self.assertIn('\tcef_b: () -> ()', body)
        self.assertIn('\tcef_c: (integer64) -> (integer64)', body)
        # one platform's or the test library's: optional
        self.assertIn('\t? cef_w: (integer) -> (integer)', body)
        self.assertIn('\t? cef_l: (integer) -> (integer)', body)
        self.assertIn('\t? cef_t: () -> (pointer)', body)
        # a 16-byte struct by pointer is a pointer; by value, optional
        self.assertIn('\tcef_r: (pointer) -> (integer)', body)
        self.assertIn('\t? cef_v: (pointer) -> (integer)', body)


class CxxByStd(unittest.TestCase):
    """tools/cxx_by_std.sh hands -std=c++20 to $OXT_CXX20 and the rest to
    $OXT_CXX (two fake compilers that say who they are)."""

    def setUp(self):
        self.dir = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.dir)
        self.env = dict(os.environ)
        # found now: some tests narrow PATH to show what the wrapper finds
        self.sh = shutil.which('sh') or 'sh'
        for name in ('old', 'new'):
            path = os.path.join(self.dir, name)
            with open(path, 'w') as f:
                f.write('#!/bin/sh\necho %s "$@"\n' % name)
            os.chmod(path, 0o755)
        self.env['OXT_CXX'] = os.path.join(self.dir, 'old')
        self.env['OXT_CXX20'] = os.path.join(self.dir, 'new')

    def run_it(self, *args):
        return subprocess.run([self.sh, CXX_BY_STD] + list(args), env=self.env, check=True,
                              stdout=subprocess.PIPE, universal_newlines=True).stdout.strip()

    def test_cxx20_goes_to_the_new_compiler(self):
        for flag in ('-std=c++20', '-std=gnu++20', '-std=c++2a', '-std=gnu++2a'):
            self.assertEqual(self.run_it('-c', 'a.cpp', '-std=c++17', flag), 'new -c a.cpp -std=c++17 ' + flag)

    def test_the_rest_goes_to_the_usual_compiler(self):
        self.assertEqual(self.run_it('-c', 'a.cpp', '-std=c++17'), 'old -c a.cpp -std=c++17')
        self.assertEqual(self.run_it('-o', 'x', 'a.o', 'b.o'), 'old -o x a.o b.o')

    def test_arguments_with_spaces_survive(self):
        self.assertEqual(self.run_it('-DX=a b', '-std=c++20'), 'new -DX=a b -std=c++20')

    @unittest.skipIf(os.name == 'nt', 'PATH is narrowed to one folder, which sh on Windows (Git\'s or WSL\'s) may not take')
    def test_without_g10_cxx20_goes_to_the_usual_compiler(self):
        # A newer distribution has no g++-10 and its own compiler has C++20:
        # with OXT_CXX20 unset and no g++-10 on PATH, $OXT_CXX takes it all
        path = os.path.join(self.dir, 'bin')
        os.mkdir(path)
        del self.env['OXT_CXX20']
        self.env['PATH'] = path
        self.assertEqual(self.run_it('-c', 'a.cpp', '-std=c++20'), 'old -c a.cpp -std=c++20')
        self.assertEqual(self.run_it('-o', 'x', 'a.o'), 'old -o x a.o')
        # with a g++-10 on PATH (CI's container), it takes -std=c++20 as before
        with open(os.path.join(path, 'g++-10'), 'w') as f:
            f.write('#!/bin/sh\necho g10 "$@"\n')
        os.chmod(os.path.join(path, 'g++-10'), 0o755)
        self.assertEqual(self.run_it('-c', 'a.cpp', '-std=c++20'), 'g10 -c a.cpp -std=c++20')
        self.assertEqual(self.run_it('-o', 'x', 'a.o'), 'old -o x a.o')

    @unittest.skipIf(os.name == 'nt', 'PATH is narrowed to one folder, which sh on Windows (Git\'s or WSL\'s) may not take')
    def test_a_set_oxt_cxx20_is_used_even_without_g10(self):
        path = os.path.join(self.dir, 'bin')
        os.mkdir(path)
        self.env['PATH'] = path
        self.assertEqual(self.run_it('-std=c++20'), 'new -std=c++20')

    def test_it_is_executable(self):
        # As git records it: Windows checkouts have no execute bit
        out = subprocess.run(['git', 'ls-files', '--stage', '--', 'tools/cxx_by_std.sh'], cwd=REPO, check=True,
                             stdout=subprocess.PIPE, universal_newlines=True).stdout
        self.assertTrue(out.startswith('100755 '), out)

    def test_the_linux_build_configures_with_it(self):
        text = read(os.path.join(REPO, '.github', 'workflows', 'build-linux.yml'))
        self.assertRegex(text, r'export CXX="\$GITHUB_WORKSPACE/tools/cxx_by_std\.sh"[^\n]*\n\s*make config-linux-"\$ARCH"')
        self.assertRegex(text, r'BUILD_PKGS: >-\n\s+build-essential gcc g\+\+ g\+\+-10 ')

    def test_only_the_browser_takes_cxx20(self):
        found = []
        for root, dirs, files in os.walk(REPO):
            dirs[:] = [d for d in dirs if d not in ('.git', 'node_modules') and not d.startswith('build-')]
            for name in files:
                if name.endswith(('.gyp', '.gypi')):
                    if '-std=c++20' in read(os.path.join(root, name)):
                        found.append(os.path.relpath(os.path.join(root, name), REPO).replace(os.sep, '/'))
        self.assertEqual(sorted(found), ['libbrowser/libbrowser.gyp', 'revbrowser/revbrowser.gyp',
                                         'thirdparty/libcef/libcef.gyp'])


class PackageFiles(unittest.TestCase):
    """The CEF files of package.txt and package.py are the distribution's."""

    def distribution(self, platform):
        names = set()
        for line in read(FILES).splitlines():
            if line.startswith('#') or not line.strip():
                continue
            plat, path, _size = line.split('\t')
            if plat != platform:
                continue
            name = path.split('/', 1)[1]
            if name.startswith('locales/'):
                continue
            names.add(name)
        return names

    def package_txt(self, component, prefix):
        text = read(os.path.join(REPO, 'Installer', 'package.txt'))
        m = re.search(r'^component %s\n(.*?)(?=^component |\Z)' % re.escape(component), text, re.S | re.M)
        self.assertIsNotNone(m, component)
        return {x for x in re.findall(prefix + r':Externals/CEF/(\S+)', m.group(1)) if x != 'locales'}

    def test_linux(self):
        dist = self.distribution('linux64')
        self.assertEqual(self.package_txt('Externals.CEF.Linux', r'linux-\[\[TargetArchitecture\]\]'), dist)
        import package
        p = package.PLATFORMS['linux-x86_64']
        # chrome-sandbox is installed by package.txt but left out of the package
        self.assertEqual(set(p.cef['files']), dist - {'chrome-sandbox'})

    # What of the Windows distribution is not shipped: the launchers, the
    # import library, and Microsoft's Direct3D shader compiler, which is
    # closed (package.py, MICROSOFT_DLLS); Chromium takes Windows' own
    NOT_SHIPPED = ('bootstrap.exe', 'bootstrapc.exe', 'libcef.lib', 'd3dcompiler_47.dll')

    def test_windows(self):
        dist = self.distribution('windows64') - set(self.NOT_SHIPPED)
        self.assertEqual(self.package_txt('Externals.CEF.Windows', r'win-\[\[TargetArchitecture\]\]'), dist)
        import package
        p = package.PLATFORMS['win-x86_64']
        self.assertEqual(set(p.cef['files']), dist)

    def test_the_windows_build_copies_what_is_shipped(self):
        # prebuilt/libcef.gyp puts CEF's files into the build output, which
        # is what the binaries archive and the tests take them from
        gyp = read(os.path.join(REPO, 'prebuilt', 'libcef.gyp'))
        copied = set(re.findall(r"'unpacked/cef/<\(uniform_arch\)-win32-[^']*/lib/CEF/([^/']+)'", gyp))
        self.assertEqual(copied, self.distribution('windows64') - set(self.NOT_SHIPPED))

    def x64_only(self):
        """The files CEF's README marks "(x64 only)": its 32-bit Windows
        distribution has none of them."""
        names = set()
        for m in re.finditer(r'^\* [^\n]*\(x64 only\)\.\n((?:  \* \S+\n)+)', read(os.path.join(LIBCEF, 'README.txt')), re.M):
            names.update(re.findall(r'^  \* (\S+)$', m.group(1), re.M))
        return names

    def test_windows_32_bit_takes_no_x64_only_file(self):
        # Nothing packages the x86 build: it is made for its runtime, and
        # only the runtimes asset reads this list. With a file of the 64-bit
        # distribution alone in it the asset cannot be made: the first one
        # for 0.2.8-dp.2 stopped at "win-x86: build output missing:
        # Externals/CEF/dxcompiler.dll"
        only64 = self.x64_only()
        self.assertEqual(only64, {'dxcompiler.dll'})
        import package
        p64, p32 = package.PLATFORMS['win-x86_64'], package.PLATFORMS['win-x86']
        self.assertEqual(set(p32.cef['files']), set(p64.cef['files']) - only64)
        self.assertEqual(len(p32.cef['files']), len(set(p32.cef['files'])))
        for key in ('helpers_in_cef', 'helpers_at_engine', 'helpers_at_runtime', 'trees'):
            self.assertEqual(p32.cef[key], p64.cef[key], key)

    def test_the_runtimes_asset_asks_the_x86_build_for_no_x64_only_file(self):
        # As the "Runtimes asset" workflow reads a build: a win-x86 build
        # folder with what CEF's 32-bit distribution has (the 64-bit one's
        # files without the x64 only ones) lacks nothing of CEF's
        import tempfile
        import make_runtimes_asset
        only64 = self.x64_only()
        with tempfile.TemporaryDirectory() as tmp:
            folder = os.path.join(tmp, 'win-x86-bin')
            for line in read(FILES).splitlines():
                if not line.startswith('windows64\t'):
                    continue
                name = line.split('\t')[1].split('/', 1)[1]
                if name in only64 or name in self.NOT_SHIPPED:
                    continue
                path = os.path.join(folder, 'Externals', 'CEF', *name.split('/'))
                os.makedirs(os.path.dirname(path), exist_ok=True)
                open(path, 'wb').close()
            _, problems = make_runtimes_asset.plan_build_parts('win-x86', folder)
        # the folder has CEF's files alone, so the engine, the externals and
        # the helpers this build makes are missing; nothing of CEF's is
        ours = ('libbrowser-cefprocess.exe', 'revbrowser-cefprocess.exe', 'libbrowser-cef.dll')
        cef = [x for x in problems if 'Externals/CEF/' in x and not any(o in x for o in ours)]
        self.assertEqual(cef, [])
        self.assertTrue(any('standalone-community.exe' in x for x in problems), problems[:3])


if __name__ == '__main__':
    unittest.main()
