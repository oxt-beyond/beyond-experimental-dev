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

"""Check on Linux that the IDE's palettes leave the keyboard to the stack that
is clicked under Xfce's window manager, and stay above that stack elsewhere.

  python3 tools/ci/palette_keyboard_check.py --install FOLDER
      [--only RUN,...] [--log FILE] [--shots DIR]

The IDE of an extracted Linux package is started through its launcher, with a
scratch home folder and a stack of the check's own (palette-keyboard-check
.livecodescript), on an Xvfb screen of its own, and used with the system's
mouse and keyboard. The Inspector, the Message Box and the Script Editor are
opened from the toolbar, one after the other, and after each the check clicks
into its stack. The runs:

  xfce      xfwm4 in a session that says it is Xfce's: the IDE is idle, and
            what is typed after each click reaches the stack.
  xfwm4     xfwm4 in a session with another name: the same.
  ubuntu    openbox in Ubuntu's session, where the IDE's palettes are modeless
            windows as they are in Xfce's: the IDE is idle, and the Tools
            palette, the Inspector and the Script Editor are above the stack
            that is clicked after one of them.
  desktop   a whole Xfce desktop (xfce4-session), as xfce. Only when --only
            names it.

Each time one of the IDE's stacks gets the keyboard the menu bar sets the
visible of the Script Editor, the Inspector and the Tools palette to true
(mbFixUpRestoreState), which raises them. xfwm4 gives a window that is raised
the keyboard too, so up to 0.2.9 the stack lost it to the Tools palette, and
with the Inspector open the two took it from each other for ever: one click on
Inspector and the IDE answered no other.

Needs Xvfb, xfwm4, openbox, dbus-run-session, xdotool and xprop (ImageMagick's
import for the pictures). Exit status 0 when every check passed, 1 otherwise.
Only the Python 3 standard library is used.
"""

import argparse
import os
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
STACK = os.path.join(HERE, 'palette-keyboard-check.livecodescript')
STACK_NAME = 'PaletteKeyboardCheck'
TOOLS = 'revTools'
INSPECTOR = 'revPropertyInspector 1'
EDITOR = 'revNewScriptEditor 1'
MESSAGE_BOX = 'message box'
MENUBAR = 'revMenubar'
# The palettes a toolbar button opens, and the button's middle from the menu
# bar's top left
BUTTONS = {INSPECTOR: (38, 48), EDITOR: (104, 48), MESSAGE_BOX: (247, 48)}
# The middle of the Tools palette's first tool, from its top left
BROWSE_TOOL = (25, 20)
# name: (window manager, $DESKTOP_SESSION, $XDG_CURRENT_DESKTOP)
XFWM4 = ['xfwm4', '--compositor=off', '--replace']
OPENBOX = ['openbox', '--replace']
RUNS = {
    'xfce': (XFWM4, 'xfce', 'XFCE'),
    'xfwm4': (XFWM4, 'other', 'Other'),
    'ubuntu': (OPENBOX, 'ubuntu', 'ubuntu:GNOME'),
    'desktop': (['xfce4-session'], 'xfce', 'XFCE'),
}
EVERY_TIME = ('xfce', 'xfwm4', 'ubuntu')
# Of one processor: the IDE at rest needs a few hundredths, the circle most of one
IDLE = 0.4


def log(msg=''):
    print(msg, flush=True)


def parse_state(text):
    """The stack's report as a dictionary, or None when it is not whole:
    text, field (x, y), shows {stack: (left, top, right, bottom)}, windows
    {stack: X window id}, for the stacks that show"""
    lines = text.splitlines()
    if not lines or lines[-1] != 'END':
        return None
    state = {'text': '', 'field': None, 'shows': {}, 'windows': {}}
    for line in lines[:-1]:
        word, _, rest = line.partition(' ')
        if word == 'TEXT':
            state['text'] = rest
        elif word == 'FIELD':
            state['field'] = tuple(int(n) for n in rest.split(','))
        elif word == 'SHOWS':
            rect, window, stack = rest.split(' ', 2)
            state['shows'][stack] = tuple(int(n) for n in rect.split(','))
            state['windows'][stack] = int(window)
    return state


def stacking(text):
    """The window ids of xprop's _NET_CLIENT_LIST_STACKING line, lowest first"""
    return [int(w, 16) for w in re.findall(r'0x[0-9a-f]+', text)]


def above(order, upper, lower):
    """Is each of the windows upper above the window lower?"""
    return lower in order and all(w in order and order.index(w) > order.index(lower) for w in upper)


def cpu_seconds(pid):
    """The processor time of a process so far"""
    with open('/proc/%d/stat' % pid) as f:
        fields = f.read().rsplit(')', 1)[1].split()
    return (int(fields[11]) + int(fields[12])) / os.sysconf('SC_CLK_TCK')


class Run:
    def __init__(self, install, name, shots):
        self.install, self.name, self.shots = install, name, shots
        self.wm, self.session, self.desktop = RUNS[name]
        self.dir = tempfile.mkdtemp(prefix='oxt-palette-keyboard-')
        self.state_file = os.path.join(self.dir, 'state.txt')
        self.procs = []
        self.engine_pid = None
        self.env = None
        self.results = []

    def check(self, what, ok, detail=''):
        self.results.append((bool(ok), '%s: %s' % (self.name, what), detail))
        log('  %s %s%s' % ('PASS' if ok else 'FAIL', what, (': ' + detail) if detail and not ok else ''))

    def x(self, *cmd):
        try:
            proc = subprocess.run(cmd, env=self.env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=30)
        except (OSError, subprocess.SubprocessError) as e:
            return 'error: %s' % e
        return proc.stdout.decode('utf-8', 'replace').strip()

    def report(self):
        """The stack's report, or None while it is being written"""
        try:
            with open(self.state_file, encoding='utf-8', errors='replace') as f:
                return parse_state(f.read())
        except OSError:
            return None

    def wait_for(self, test, seconds):
        """The stack's report once test is true of it, or None"""
        end = time.time() + seconds
        while time.time() < end:
            state = self.report()
            if state is not None and test(state):
                return state
            time.sleep(0.05)
        return None

    def state(self):
        """The stack's report now, or an empty one when it does not come"""
        return self.wait_for(lambda s: True, 10) or {'text': '(no report)', 'field': (0, 0),
                                                    'shows': {}, 'windows': {}}

    def shot(self, label):
        if self.shots:
            self.x('import', '-window', 'root', os.path.join(self.shots, '%s-%s.png' % (self.name, label)))

    def click(self, at):
        self.x('xdotool', 'mousemove', str(at[0]), str(at[1]))
        time.sleep(0.3)
        self.x('xdotool', 'click', '1')
        time.sleep(1.5)

    def type_into_field(self, text, label):
        """Click into the stack's field and type: the field's text then"""
        state = self.state()
        self.click(state['field'])
        self.x('xdotool', 'type', '--delay', '60', text)
        self.wait_for(lambda s: s['text'].endswith(text), 5)
        self.shot(label)
        return self.state()['text']

    def busy(self, seconds=3):
        """How much of a processor the engine uses"""
        before = cpu_seconds(self.engine_pid)
        time.sleep(seconds)
        return (cpu_seconds(self.engine_pid) - before) / seconds

    def palettes_above(self, label, stacks):
        """Check that the windows of these stacks are above the check's stack"""
        state = self.wait_for(lambda s: all(stack in s['shows'] for stack in stacks + [STACK_NAME]), 5)
        if state is None:
            self.check(label, False, 'report %r' % self.state())
            return
        windows = [state['windows'][stack] for stack in stacks]
        stack = state['windows'][STACK_NAME]
        order = stacking(self.x('xprop', '-root', '_NET_CLIENT_LIST_STACKING'))
        self.check(label, above(order, windows, stack),
                   'the stack is %s, %s are %s, the order is %s' % (stack, ', '.join(stacks), windows, order))

    def open_palette(self, stack, label):
        """Open a palette with its toolbar button: False when that leaves the
        IDE busy, or the palette does not open"""
        bar = self.state()['shows'][MENUBAR]
        self.click((bar[0] + BUTTONS[stack][0], bar[1] + BUTTONS[stack][1]))
        opened = self.wait_for(lambda s: stack in s['shows'], 15)
        self.shot(label)
        self.check('%s opened' % stack, opened is not None, 'report %r' % self.state())
        time.sleep(3)
        busy = self.busy()
        self.check('with %s open the IDE is idle' % stack, busy < IDLE, 'it uses %d %% of a processor' % (busy * 100))
        return opened is not None and busy < IDLE

    def typed_reaches_stack(self, what, text, label):
        """Check that a text reaches the stack's field, clicked and typed into"""
        before = self.state()['text']
        now = self.type_into_field(text, label)
        self.check('with %s open, what is typed reaches the stack' % what, now == before + text,
                   'its field had %r and has %r' % (before, now))

    def start(self):
        display = None
        for n in range(91, 140):
            if not os.path.exists('/tmp/.X%d-lock' % n):
                display = ':%d' % n
                break
        home = os.path.join(self.dir, 'home')
        for folder in ('.config', '.local/share'):
            os.makedirs(os.path.join(home, folder))
        self.env = dict(os.environ, DISPLAY=display, HOME=home, XDG_CONFIG_HOME=home + '/.config',
                        XDG_DATA_HOME=home + '/.local/share', DESKTOP_SESSION=self.session,
                        XDG_CURRENT_DESKTOP=self.desktop, OXT_PK_STATE=self.state_file)
        for name in ('GDK_SCALE', 'DESKTOP_SESSION_WM', 'WAYLAND_DISPLAY'):
            self.env.pop(name, None)
        quiet = dict(stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)
        self.procs.append(subprocess.Popen(['Xvfb', display, '-screen', '0', '2400x1000x24', '-nolisten', 'tcp'],
                                           **quiet))
        time.sleep(1.5)
        # (a session bus: xfwm4 asks xfconf for its settings)
        self.procs.append(subprocess.Popen(['dbus-run-session', '--'] + self.wm, env=self.env, **quiet))
        time.sleep(3)
        self.output = os.path.join(self.dir, 'ide-output.txt')
        with open(self.output, 'w') as output:
            ide = subprocess.Popen([os.path.join(self.install, 'oxt-beyond'), STACK], cwd=self.dir, env=self.env,
                                   stdout=output, stderr=subprocess.STDOUT, start_new_session=True)
        # the launcher ends as the engine (exec), so its process is the engine's
        self.procs.append(ide)
        self.engine_pid = ide.pid

    def run(self):
        self.start()
        try:
            wanted = [STACK_NAME, TOOLS, MENUBAR]
            state = self.wait_for(lambda s: s['field'] and all(w in s['shows'] for w in wanted), 90)
            if state is None:
                self.shot('0-not-ready')
                with open(self.output, encoding='utf-8', errors='replace') as f:
                    self.check('the IDE opened the stack and its Tools palette', False,
                               'report %r, output %r' % (self.state(), f.read()[-2000:]))
                return
            # (the end of the start: the IDE opens the Tools palette again)
            time.sleep(8)
            self.wait_for(lambda s: all(w in s['shows'] for w in wanted), 30)
            above = [TOOLS]
            if self.name == 'ubuntu':
                # (from the palette to the stack: a stack that has the keyboard
                # already gets no resumeStack, and goes above when it is clicked)
                left, top = self.state()['shows'][TOOLS][:2]
                self.click((left + BROWSE_TOOL[0], top + BROWSE_TOOL[1]))
                self.click(self.state()['field'])
                self.shot('1-tools')
                self.palettes_above('the Tools palette is above the stack that was clicked', above)
            elif self.name != 'xfwm4':
                # (in a session of another name the Tools palette alone gives
                # the menu bar nothing to go by yet)
                self.typed_reaches_stack('the Tools palette', 'one', '1-tools')
            # (the Script Editor last: it can cover the toolbar)
            for n, stack in enumerate((INSPECTOR, MESSAGE_BOX, EDITOR), 2):
                label = '%d-%s' % (n, stack.split()[0])
                if not self.open_palette(stack, label):
                    return
                if self.name == 'ubuntu':
                    self.click(self.state()['field'])
                    self.shot(label + '-clicked')
                    if stack != MESSAGE_BOX:
                        above.append(stack)
                    self.palettes_above('the palettes are above the stack that was clicked: %s' % ', '.join(above),
                                        above)
                else:
                    self.typed_reaches_stack(stack, '+%d' % n, label + '-typed')
        finally:
            for p in reversed(self.procs):
                if p.poll() is None:
                    # each has a session of its own: the window manager under
                    # dbus-run-session, and whatever the IDE started, end too
                    try:
                        os.killpg(p.pid, signal.SIGKILL)
                    except OSError:
                        p.kill()
                    p.wait(10)

    def cleanup(self):
        shutil.rmtree(self.dir, ignore_errors=True)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--install', required=True, help='the extracted Linux package')
    ap.add_argument('--only', default=','.join(EVERY_TIME), help='the runs to make, comma-separated')
    ap.add_argument('--log', help='write the results to this file too')
    ap.add_argument('--shots', help='keep pictures of the screen in this folder')
    args = ap.parse_args(argv)

    if not sys.platform.startswith('linux'):
        log('The palette keyboard check is for Linux only')
        return 0
    if args.shots:
        os.makedirs(args.shots, exist_ok=True)
    names = [n.strip() for n in args.only.split(',') if n.strip()]
    unknown = [n for n in names if n not in RUNS]
    tools = ['Xvfb', 'dbus-run-session', 'xdotool', 'xprop']
    tools += [RUNS[n][0][0] for n in names if n in RUNS]
    missing = [t for t in dict.fromkeys(tools) if shutil.which(t) is None]
    if unknown or missing:
        log('FAIL %s' % '; '.join((['no run named ' + ', '.join(unknown)] if unknown else []) +
                                  (['missing: ' + ', '.join(missing)] if missing else [])))
        return 1

    results = []
    for name in names:
        run = Run(os.path.abspath(args.install), name, args.shots)
        log('%s (%s, DESKTOP_SESSION=%s):' % (name, run.wm[0], run.session))
        try:
            run.run()
        finally:
            run.cleanup()
        results.extend(run.results)

    failed = [r for r in results if not r[0]]
    lines = ['%s %s%s' % ('PASS' if ok else 'FAIL', what, (': ' + detail) if detail and not ok else '')
             for ok, what, detail in results]
    lines.append('%d of %d checks passed' % (len(results) - len(failed), len(results)))
    log(lines[-1])
    if args.log:
        with open(args.log, 'w', encoding='utf-8') as f:
            f.write('\n'.join(lines) + '\n')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
