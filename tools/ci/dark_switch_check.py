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

"""Check on Windows that a standard button, an option menu, a combo box and
a field are drawn for the appearance Windows has (light or dark): when the
engine starts in it, and when Windows is switched to it while the engine
runs; and that the colours a stack made before the dark appearance sets
keep its words readable in both appearances.

  python tools/ci/dark_switch_check.py (--install DIR | --package FILE)
      [--platform P] [--log FILE] [--timeout SECONDS] [--need-visual-styles]
      [--need-screen]

The layout's standalone runtime is copied to a folder of its own
(media_check.stage_runtime) and runs tools/ci/dark-switch-check.livecodescript,
which opens a stack with the four controls, none with a colour of its own
(FOLLOWING), and six with the colours of an older stack, none with a text
colour: a field with a white background of its own, a field with no
background of its own in a group with a light one, a button with a light
background of its own, a check box with a white one, checked (LEGACY); a
field with a dark background of its own, and a field with a white one
whose line has a dark one, which fills it (DARK_OWN). It measures each
from a snapshot when this script tells it to: its face (the colour most of
its inside has) and its ink (the colour there that differs most from the
face: its label); and the effective foregroundColor of each field and
button (of the line, for the second of DARK_OWN). This script sets Windows'
appearance, the value AppsUseLightTheme that applications follow, as
Settings > Personalization > Colors does, and puts it back when it is done.
The engine is started twice (RUNS):

  starts dark   the appearance is dark when the engine starts; then it is
                switched to light with no notice;
  starts light  it is light when the engine starts; then it is switched to
                dark with no notice, to light with Windows' notice, and to
                dark with it; then the notice is sent once more with
                nothing changed.

A third time it is started without a stack (without_a_stack). Then it can
only say in a message box that it has nothing to run, and it must go on
saying so when Windows' notice comes meanwhile.

"With Windows' notice" is how Settings does it: the value is written and
every top-level window is sent WM_SETTINGCHANGE "ImmersiveColorSet" (here
the engine's own windows are; the results name each window's class and
whether it takes wide strings or ANSI ones). "With no notice" writes the
value and nothing else: a program that only believes the notice then draws
for the appearance it was last told of. After each step:

  1. each control of FOLLOWING has a face that is dark in the dark
     appearance and light in the light one, and its ink stands out from
     it; each of LEGACY keeps its light face and has dark words in both
     appearances, as LiveCode Community drew them, and an effective
     foregroundColor that is dark; DARK_OWN keeps its dark face, and in
     the dark appearance the appearance's light words, and an effective
     foregroundColor that is light (in the light appearance its words are
     LiveCode Community's black, on its own dark colour, and nothing is
     judged);
  2. the systemAppearance is the appearance that was set;
  3. after a switch, the stack was sent systemAppearanceChanged; and after
     a notice that changed nothing, it was not;
  4. the window's title bar is the appearance's (what DWM says of it; where
     DWM does not say, that is reported and nothing is checked);
  5. on the screen, where the window is, each control's face and ink are
     the appearance's too, after the control was drawn again: what a
     person sees.

After a switch with Windows' notice, two more, taken before the script is
told to measure, while it has drawn nothing and asked for nothing (so they
are the notice's doing alone):

  6. the title bar is already the appearance's;
  7. the stack was already sent systemAppearanceChanged.

The snapshots of 1 are drawn by the engine for the check; the screen of 5
is what the window shows. A reading of the screen also reads whatever else
is on it, so the window is put above every other first, the runner's
console too, and before a reading counts the screen is asked which window
it shows at the middle and near each corner of the stack's inside. When
that is another window, or the script gave no reading, the screen could
not be read: that is reported, and with --need-screen it is a failure (a
check that cannot look must not pass for one that looked). At first the
screen's readings were only reported: in the check's first runs the
stack's window was not shown at all and what was read was the runner's
console. Since it is shown, the screen and the snapshots have agreed at
every step, on 0.2.7 and on the fixed engine, on both Windows versions.

Up to OXT-Beyond 0.2.8-dp.2 the words of LEGACY were the dark
appearance's white in it, white on white in the field and in the checked
check box (measured with 0.2.8-dp.1 on seth's Windows 11 PC, 2026-11-21,
where the xTalk Suite's xlsxt and pdfxt demos showed it: the check box's
face 255,255,255 and its ink 255,255,255), and their effective
foregroundColor was 255,255,255; the engine now draws them black there
(MCObject::getlegacywords), and DARK_OWN's as before: the words of a line
with a dark colour of its own are judged on that colour, not on the
field's white (MCField::getwordsback).

Up to OXT-Beyond 0.2.7 the dark appearance filled a button and an option
menu with a background colour the engine kept from its start, under words
in the colour of the appearance read as they were drawn, and Windows'
notice, which was to set that colour again, was never acted on (its name
was read as a wide string in an ANSI window). Switched to dark while the
engine ran, with the notice or without, they were light grey with white
words, a white button with white text (openxtalk.org p=26224), in a window
whose title bar stayed light, and no systemAppearanceChanged was sent:
this check, run on 0.2.7 with visual styles on, measured exactly that.

Up to OXT-Beyond 0.2.10 the notice ended an engine that had no stack: it
wants the fonts of all stacks made again, and with none that read from
address 0 (MCDispatch::recomputefonts). Whoever had started it saw the
message box go by, or nothing at all.

The fault of 0.2.7 needs visual styles (without them the engine draws the controls
itself, with colours it reads each time), which Windows 10 and 11 have as
people use them and the Windows Server sessions of the CI runners have only
when the Themes service is started: the results say whether they are on,
and --need-visual-styles makes it a failure when they are not.

Windows only (elsewhere it reports that and exits 0). Needs the runner's
desktop, as media_check.py does. Exit status 0 when every check passed, 1
otherwise. Under GitHub Actions failures are annotations and the results
go into the job summary. Only the Python 3 standard library is used.
"""

import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'oxt'))
sys.path.insert(0, HERE)
import package  # noqa: E402
import run_livecode_check as rlc  # noqa: E402
import media_check  # noqa: E402

SCRIPT = os.path.join(HERE, 'dark-switch-check.livecodescript')
# No colour of their own: drawn as the appearance has it
FOLLOWING = ('Push', 'Option', 'Combo', 'Plain')
# A light background of their own (or their group's) and no text colour:
# dark words in both appearances, as LiveCode Community drew them. Tick is a
# check box, checked: its box is not measured
LEGACY = ('Paper', 'Label', 'Key', 'Tick')
# A dark background of its own and no text colour: the dark appearance's
# light words in it. Shade is a field with a white background of its own
# whose line has a dark one, which its words are on (its effective
# foregroundColor is its line's)
DARK_OWN = ('Night', 'Shade')
CONTROLS = FOLLOWING + LEGACY + DARK_OWN
PERSONALIZE = r'Software\Microsoft\Windows\CurrentVersion\Themes\Personalize'
VALUE = 'AppsUseLightTheme'

# (name, the appearance the engine starts in,
#  ((label, the appearance to set, whether Windows' notice is sent), ...)).
# A step that sets the appearance Windows already has, with the notice, is
# a notice that changes nothing (Windows sends the same notice for more than
# the appearance, and may send it more than once for one change).
RUNS = (
    ('starts dark', 'dark', (('quiet-light', 'light', False),)),
    ('starts light', 'light', (('quiet-dark', 'dark', False), ('told-light', 'light', True),
                               ('told-dark', 'dark', True), ('told-again', 'dark', True))),
)

# Seconds the engine is given to act on Windows' notice before its title bar
# is read and it is told to measure (it takes the notice at once; its
# message to the script waits for the script's next wait), and how many more
# it has for a title bar that has not followed by then: a busy machine may
# give it no turn in half a second
NOTICE_WAIT = 0.5
NOTICE_MORE = 5

# The class of a message box's window
MESSAGE_BOX = '#32770'

# A face is dark below DARK_FACE and light above LIGHT_FACE (luma, 0-255:
# the dark appearance's is 32, the light one's 225 to 255), and an ink
# stands out from its face when their lumas are CONTRAST apart (white on the
# light grey of the fault is 15 apart; black on it, or white on dark, 200)
DARK_FACE, LIGHT_FACE, CONTRAST = 100, 160, 90

MEASURE = re.compile(r'^(MEASURE|SCREEN) (\S+) (\S+) face=(\d+),(\d+),(\d+) ink=(\d+),(\d+),(\d+) '
                     r'size=(\d+)x(\d+)$')
EFFECTIVE = re.compile(r'^EFFECTIVE (\S+) (\S+) (\d+),(\d+),(\d+)$')


def gha():
    return bool(os.environ.get('GITHUB_ACTIONS'))


def luma(rgb):
    """Rec. 601 luma of an (r, g, b), 0 to 255."""
    return (299 * rgb[0] + 587 * rgb[1] + 114 * rgb[2]) / 1000.0


def measurements(log, label, word='MEASURE'):
    """{control: (face, ink)} of a label's MEASURE lines (from a snapshot
    of each control), or of its SCREEN lines (read from the screen)."""
    out = {}
    for x in log:
        m = MEASURE.match(x)
        if m and m.group(1) == word and m.group(2) == label:
            n = [int(v) for v in m.groups()[3:9]]
            out[m.group(3)] = (tuple(n[:3]), tuple(n[3:]))
    return out


def effective(log, label):
    """{control: (r, g, b)} of a label's EFFECTIVE lines: the effective
    foregroundColor of each field and button."""
    out = {}
    for x in log:
        m = EFFECTIVE.match(x)
        if m and m.group(1) == label:
            out[m.group(2)] = tuple(int(v) for v in m.groups()[2:5])
    return out


def value_of(log, word, label):
    """The last word of the line "<word> <label> <value>", or None."""
    for x in log:
        parts = x.split()
        if len(parts) == 3 and parts[0] == word and parts[1] == label:
            return parts[2]
    return None


def judge(appearance, face, ink):
    """Whether a control with this face and ink is drawn for the appearance:
    (ok, what was found)."""
    f, i = luma(face), luma(ink)
    detail = 'face %d,%d,%d, ink %d,%d,%d' % (face + ink)
    if appearance == 'dark' and f >= DARK_FACE:
        return False, detail + ': a light face in the dark appearance'
    if appearance == 'light' and f <= LIGHT_FACE:
        return False, detail + ': a dark face in the light appearance'
    if abs(f - i) < CONTRAST:
        return False, detail + ': the ink does not stand out from the face'
    return True, detail


def judge_legacy(face, ink):
    """Whether a control with a light colour of its own and no text colour
    keeps its light face and has dark words, as LiveCode Community drew
    them, whatever the appearance: (ok, what was found)."""
    f, i = luma(face), luma(ink)
    detail = 'face %d,%d,%d, ink %d,%d,%d' % (face + ink)
    if f <= LIGHT_FACE:
        return False, detail + ': its light colour is not its face'
    if i >= DARK_FACE:
        return False, detail + ': light words on its light colour'
    if abs(f - i) < CONTRAST:
        return False, detail + ': the ink does not stand out from the face'
    return True, detail


def judged(appearance):
    """The controls whose drawing is judged in an appearance: all of them in
    the dark one; in the light one DARK_OWN's words are LiveCode Community's
    black on its own dark colour, and it is left out."""
    return CONTROLS if appearance == 'dark' else FOLLOWING + LEGACY


def judge_control(control, appearance, face, ink):
    """judge_legacy for a control of LEGACY, else judge."""
    if control in LEGACY:
        return judge_legacy(face, ink)
    return judge(appearance, face, ink)


def judge_effective(control, rgb):
    """Whether the effective foregroundColor of a control of LEGACY or
    DARK_OWN is the colour its words are drawn in: dark for LEGACY, light
    for DARK_OWN (in the dark appearance): (ok, what was found)."""
    detail = 'it is %d,%d,%d' % rgb
    if control in LEGACY:
        return luma(rgb) < DARK_FACE, detail
    return luma(rgb) > LIGHT_FACE, detail


def is_count(text):
    return bool(text) and text.isdigit()


def check_step(log, run, label, appearance, switched, check, told=False):
    """The checks of one step of a run, from the script's log. switched:
    the step set another appearance than Windows had; told: with Windows'
    notice."""
    name = '%s, %s' % (run, label)
    found = measurements(log, label)
    for control in judged(appearance):
        what = '%s is drawn for the %s appearance' % (control, appearance)
        if control not in found:
            check(name, what, False, 'not measured')
            continue
        check(name, what, *judge_control(control, appearance, *found[control]))
    colours = effective(log, label)
    for control in judged(appearance):
        if control in FOLLOWING:
            continue
        what = 'the effective foregroundColor of %s is the colour of its words' % control
        if control not in colours:
            check(name, what, False, 'not logged')
            continue
        check(name, what, *judge_effective(control, colours[control]))
    got = value_of(log, 'APPEARANCE', label)
    check(name, 'the systemAppearance is %s' % appearance, got == appearance, 'it is %s' % (got or 'not logged'))
    count = value_of(log, 'CHANGED', label)
    if switched:
        if told:
            noticed = value_of(log, 'NOTICED', label)
            check(name, 'Windows\' notice alone sent systemAppearanceChanged',
                  is_count(noticed) and int(noticed) >= 1, '%s times' % noticed if noticed else 'not logged')
        check(name, 'the stack was sent systemAppearanceChanged', is_count(count) and int(count) >= 1,
              '%s times' % count if count else 'not logged')
    elif told:
        check(name, 'a notice that changed nothing sent no systemAppearanceChanged', count == '0',
              '%s times' % count if count else 'not logged')


def check_title_bar(name, what, appearance, dark, check, lines):
    """What DWM says of the window's title bar against the appearance; where
    DWM does not say (dark is None), a line for the results and no check."""
    if dark is None:
        lines.append('INFO %s: %s: DWM does not say' % (name, what))
    else:
        check(name, what, dark == (appearance == 'dark'),
              'DWM says it is %s' % ('dark' if dark else 'light'))


def title_bar_after_notice(w, hwnd, appearance):
    """What DWM says of the title bar NOTICE_WAIT after Windows' notice of a
    switch to appearance or, where it has not followed by then, once it has,
    or NOTICE_MORE later. (Read once, it was still the one from before the
    notice on a busy runner, on 25 December 2026.)"""
    time.sleep(NOTICE_WAIT)
    end = time.time() + NOTICE_MORE
    while True:
        dark = w.dark_title_bar(hwnd)
        if dark is None or dark == (appearance == 'dark') or time.time() >= end:
            return dark
        time.sleep(0.05)


def check_screen(log, run, label, appearance, covered, need_screen, check, lines):
    """The checks of what the screen showed at a step: each control's face
    and ink, read where the window is. covered: the class of another window
    that the screen shows where the stack's is (then what was read is that
    window, and is not judged). A screen that could not be read, covered
    or with no reading from the script, is a failed check with need_screen
    and a line for the results without it."""
    name = '%s, %s' % (run, label)

    def unread(what, detail):
        if need_screen:
            check(name, what, False, detail)
        else:
            lines.append('INFO %s: %s: %s' % (name, what, detail))

    if covered:
        unread('the screen shows the stack\'s window',
               'a window of the class %s is over it there: the screen was not read' % covered)
        return
    found = measurements(log, label, 'SCREEN')
    for control in judged(appearance):
        what = 'on the screen %s is drawn for the %s appearance' % (control, appearance)
        if control not in found:
            unread(what, 'not read')
            continue
        check(name, what, *judge_control(control, appearance, *found[control]))


def inside_points(left, top, right, bottom, inset=8):
    """The points of a rectangle at which the screen is asked which window
    it shows: the middle, and each corner inset pixels in (less in a
    rectangle too small for that)."""
    dx, dy = min(inset, (right - left) // 2), min(inset, (bottom - top) // 2)
    return [((left + right) // 2, (top + bottom) // 2),
            (left + dx, top + dy), (right - 1 - dx, top + dy),
            (left + dx, bottom - 1 - dy), (right - 1 - dx, bottom - 1 - dy)]


def read_log(path):
    if not os.path.exists(path):
        return []
    with open(path, encoding='utf-8', errors='replace') as f:
        return [x.rstrip('\r\n') for x in f if x.strip()]


class Windows:
    """The setting and the few user32/uxtheme/dwmapi calls the check needs."""

    WM_SETTINGCHANGE = 0x001A
    SMTO_ABORTIFHUNG = 0x0002
    DWMWA_USE_IMMERSIVE_DARK_MODE = 20
    HWND_TOPMOST = -1
    SWP_NOSIZE, SWP_NOMOVE, SWP_NOACTIVATE = 0x0001, 0x0002, 0x0010

    def __init__(self):
        import ctypes
        import winreg
        from ctypes import wintypes
        self.ct, self.wt, self.winreg = ctypes, wintypes, winreg
        self.user32 = ctypes.WinDLL('user32', use_last_error=True)
        self.user32.SendMessageTimeoutW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, ctypes.c_wchar_p,
                                                    wintypes.UINT, wintypes.UINT, ctypes.POINTER(ctypes.c_size_t)]
        self.user32.SendMessageTimeoutW.restype = ctypes.c_ssize_t
        self.user32.GetWindowThreadProcessId.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.DWORD)]
        self.user32.GetClassNameW.argtypes = [wintypes.HWND, wintypes.LPWSTR, ctypes.c_int]
        self.user32.IsWindowUnicode.argtypes = [wintypes.HWND]
        self.user32.SetWindowPos.argtypes = [wintypes.HWND, wintypes.HWND, ctypes.c_int, ctypes.c_int,
                                             ctypes.c_int, ctypes.c_int, wintypes.UINT]
        self.user32.GetClientRect.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.RECT)]
        self.user32.ClientToScreen.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.POINT)]
        self.user32.WindowFromPoint.argtypes = [wintypes.POINT]
        self.user32.WindowFromPoint.restype = wintypes.HWND
        self.user32.GetAncestor.argtypes = [wintypes.HWND, wintypes.UINT]
        self.user32.GetAncestor.restype = wintypes.HWND
        self.key = winreg.CreateKeyEx(winreg.HKEY_CURRENT_USER, PERSONALIZE, 0,
                                      winreg.KEY_READ | winreg.KEY_SET_VALUE)
        try:
            self.before = winreg.QueryValueEx(self.key, VALUE)[0]
        except OSError:
            self.before = None

    def set_appearance(self, appearance):
        self.winreg.SetValueEx(self.key, VALUE, 0, self.winreg.REG_DWORD, 0 if appearance == 'dark' else 1)

    def restore(self):
        if self.before is None:
            try:
                self.winreg.DeleteValue(self.key, VALUE)
            except OSError:
                pass
        else:
            self.winreg.SetValueEx(self.key, VALUE, 0, self.winreg.REG_DWORD, self.before)
        self.winreg.CloseKey(self.key)

    def themed(self):
        """Whether visual styles are on (uxtheme IsThemeActive)."""
        try:
            return bool(self.ct.WinDLL('uxtheme').IsThemeActive())
        except (OSError, AttributeError):
            return False

    def windows_of(self, pid):
        """The top-level windows of a process, a list of (window, class)."""
        windows = []
        proc_type = self.ct.WINFUNCTYPE(self.wt.BOOL, self.wt.HWND, self.wt.LPARAM)

        def each(hwnd, _):
            owner = self.wt.DWORD()
            self.user32.GetWindowThreadProcessId(hwnd, self.ct.byref(owner))
            if owner.value == pid:
                name = self.ct.create_unicode_buffer(128)
                self.user32.GetClassNameW(hwnd, name, 128)
                windows.append((hwnd, name.value))
            return True
        self.user32.EnumWindows(proc_type(each), 0)
        return windows

    def tell(self, pid):
        """Send Windows' notice of a changed appearance to each top-level
        window of a process, and wait for each to take it. For each window:
        (its class, whether it takes wide strings, whether it took the
        notice). Windows hands the notice's name to a window as that window
        takes its strings: wide, or ANSI."""
        out = []
        for hwnd, name in self.windows_of(pid):
            wide = bool(self.user32.IsWindowUnicode(hwnd))
            result = self.ct.c_size_t()
            taken = self.user32.SendMessageTimeoutW(hwnd, self.WM_SETTINGCHANGE, 0, 'ImmersiveColorSet',
                                                    self.SMTO_ABORTIFHUNG, 5000, self.ct.byref(result))
            out.append((name, wide, bool(taken)))
        return out

    def forward(self, hwnd):
        """Put a window above every other, without giving it the focus: the
        runner's console is on the desktop too, and a reading of the screen
        where the window is must read the window."""
        return bool(self.user32.SetWindowPos(hwnd, self.wt.HWND(self.HWND_TOPMOST), 0, 0, 0, 0,
                                             self.SWP_NOSIZE | self.SWP_NOMOVE | self.SWP_NOACTIVATE))

    def covering(self, hwnd):
        """The class of another window that the screen shows where a
        window's inside is: at its middle, or near one of its corners. None
        when the screen shows that window itself at all five (or its place
        cannot be told)."""
        rect = self.wt.RECT()
        if not self.user32.GetClientRect(hwnd, self.ct.byref(rect)):
            return None
        for x, y in inside_points(rect.left, rect.top, rect.right, rect.bottom):
            point = self.wt.POINT(x, y)
            if not self.user32.ClientToScreen(hwnd, self.ct.byref(point)):
                return None
            there = self.user32.WindowFromPoint(point)
            root = self.user32.GetAncestor(there, 2) if there else None  # (GA_ROOT)
            if root and root != hwnd:
                name = self.ct.create_unicode_buffer(128)
                self.user32.GetClassNameW(root, name, 128)
                return name.value or 'with no name'
        return None

    def dark_title_bar(self, hwnd):
        """What DWM says of a window's dark title bar, where it tells
        (DWMWA_USE_IMMERSIVE_DARK_MODE): True, False or None."""
        try:
            dwmapi = self.ct.WinDLL('dwmapi')
        except OSError:
            return None
        v = self.wt.BOOL()
        hr = dwmapi.DwmGetWindowAttribute(self.wt.HWND(hwnd), self.DWMWA_USE_IMMERSIVE_DARK_MODE,
                                          self.ct.byref(v), self.ct.sizeof(v))
        return bool(v.value) if hr == 0 else None


def wait_for(log_path, wanted, seconds, proc):
    """Wait until the log has the line wanted (or an ERROR, or the engine
    is gone); the log, and whether the line came."""
    end = time.time() + seconds
    while True:
        log = read_log(log_path)
        if wanted in log:
            return log, True
        if any(x.startswith('ERROR ') or x == 'DONE' for x in log) or proc.poll() is not None \
                or time.time() >= end:
            return read_log(log_path), wanted in read_log(log_path)
        time.sleep(0.05)


def told_windows(windows):
    """What Windows.tell has given, in words."""
    return ', '.join('%s, %s%s' % (cls, 'wide' if wide else 'ANSI', '' if taken else ', NOT taken')
                     for cls, wide, taken in windows)


def without_a_stack(w, engine, work, timeout, lines, problems, check):
    """The engine with no stack to run: Windows' notice comes while its
    message box is open."""
    proc = subprocess.Popen([engine], cwd=work, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        end = time.time() + timeout
        while MESSAGE_BOX not in [cls for _, cls in w.windows_of(proc.pid)]:
            if proc.poll() is not None or time.time() >= end:
                problems.append('no stack: the engine %s' % (
                    'opened no message box within %d seconds' % timeout if proc.poll() is None else
                    'ended with status 0x%08X and opened no message box' % (proc.poll() & 0xffffffff)))
                return
            time.sleep(0.05)
        windows = w.tell(proc.pid)
        lines.append('INFO no stack: Windows\' notice to %d windows (%s)' % (len(windows), told_windows(windows)))
        try:
            status = proc.wait(timeout=NOTICE_WAIT)
        except subprocess.TimeoutExpired:
            status = None
        stays = status is None and MESSAGE_BOX in [cls for _, cls in w.windows_of(proc.pid)]
        check('no stack', 'the engine still says that it has none after Windows\' notice', stays,
              'its message box is open' if stays else 'the message box is gone' if status is None else
              'it ended with status 0x%08X' % (status & 0xffffffff))
    finally:
        if proc.poll() is None:
            proc.kill()
            proc.wait()


def run_engine(w, engine, work, run, start, steps, timeout, lines, problems, check, need_screen=False):
    """One start of the engine: the appearance it starts in, then the
    steps. Appends to lines and problems. need_screen: a screen that could
    not be read at a step is a failure (check_screen)."""
    slug = run.replace(' ', '-')
    log_path = os.path.join(work, 'dark-switch-%s.log' % slug)
    go_path = os.path.join(work, 'go-%s' % slug)
    env = dict(os.environ)
    env.update({'OXT_DARK_LOG': log_path.replace('\\', '/'), 'OXT_DARK_GO': go_path.replace('\\', '/')})
    w.set_appearance(start)
    proc = subprocess.Popen([engine, SCRIPT], cwd=work, env=env,
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    plan = (('start', start, None),) + tuple(steps)
    number, stopped, current = 0, False, start
    try:
        for label, appearance, told in plan:
            number += 1
            name = '%s, %s' % (run, label)
            log, ok = wait_for(log_path, 'STEP %d' % number, timeout, proc)
            if not ok:
                problems.append('%s: the script did not reach step %d (%s) within %d seconds'
                                % (run, number, label, timeout))
                stopped = True
                break
            window = value_of(log, 'WINDOW', 'DarkSwitch')
            hwnd = int(window) if window and window.isdigit() else None
            if number == 1 and hwnd is not None and not w.forward(hwnd):
                lines.append('INFO %s: the window could not be put above the others: the readings of the '
                             'screen may be of another window' % run)
            switched = told is not None and appearance != current
            if told is not None:
                w.set_appearance(appearance)
                current = appearance
                how = 'with no notice'
                if told:
                    windows = w.tell(proc.pid)
                    how = 'with Windows\' notice to %d windows (%s)' % (len(windows), told_windows(windows))
                lines.append('INFO %s: %s %s' % (name, 'switched to %s' % appearance if switched
                                                 else 'still %s,' % appearance, how))
                if told:
                    # What the notice alone did, before the script draws or asks
                    if switched and hwnd is not None:
                        check_title_bar(name, 'after Windows\' notice alone the title bar is %s' % appearance,
                                        appearance, title_bar_after_notice(w, hwnd, appearance), check, lines)
                    else:
                        time.sleep(NOTICE_WAIT)
            with open('%s.%d' % (go_path, number), 'w') as f:
                f.write(label + '\n')
            log, ok = wait_for(log_path, 'MEASURED ' + label, timeout, proc)
            if not ok:
                problems.append('%s: no measurements of %s within %d seconds' % (run, label, timeout))
                stopped = True
                break
            check_step(log, run, label, appearance, switched, check, bool(told))
            check_screen(log, run, label, appearance, w.covering(hwnd) if hwnd is not None else None,
                         need_screen, check, lines)
            if hwnd is not None:
                check_title_bar(name, 'the title bar is %s' % appearance, appearance, w.dark_title_bar(hwnd),
                                check, lines)
        if not stopped:
            with open('%s.%d' % (go_path, number + 1), 'w') as f:
                f.write('quit\n')
            try:
                proc.wait(timeout=30)
            except subprocess.TimeoutExpired:
                problems.append('%s: the engine did not quit' % run)
    finally:
        if proc.poll() is None:
            proc.kill()
    log = read_log(log_path)
    lines += ['%s (%s)' % (x, run) for x in log if x.startswith(('INFO ', 'ERROR '))]
    problems += ['%s: %s' % (run, x[6:]) for x in log if x.startswith('ERROR ')]
    return log


def main(argv=None):
    ap = argparse.ArgumentParser(description='Check that buttons and fields are drawn for Windows\' appearance, '
                                             'at the engine\'s start and when it is switched, and that an older '
                                             'stack\'s colours keep its words readable (Windows).')
    ap.add_argument('--install', metavar='DIR', help='installed layout')
    ap.add_argument('--package', metavar='FILE', help='a package to extract and check like --install')
    ap.add_argument('--platform', choices=list(package.PLATFORMS),
                    help='the layout (default: this machine\'s, %s)' % rlc.default_platform())
    ap.add_argument('--log', metavar='FILE', help='write the results here too')
    ap.add_argument('--timeout', type=int, default=60, help='seconds for each step (default: %(default)s)')
    ap.add_argument('--need-visual-styles', action='store_true',
                    help='fail when visual styles are off (the Themes service is not running)')
    ap.add_argument('--need-screen', action='store_true',
                    help='fail when the screen cannot be read at a step (another window is over the stack\'s, '
                         'or the script gave no reading)')
    args = ap.parse_args(argv)
    if bool(args.install) == bool(args.package):
        ap.error('pass --install or --package')
    p = package.PLATFORMS[args.platform or rlc.default_platform()]
    if p.family != 'windows' or os.name != 'nt':
        rlc.log('Dark switch check: Windows only; nothing to check for %s.' % p.name)
        return 0

    lines, problems, temp_dirs, w = [], [], [], None

    def check(name, what, ok, detail):
        line = '%s %s: %s (%s)' % ('PASS' if ok else 'FAIL', name, what, detail)
        lines.append(line)
        if not ok:
            problems.append(line[5:])

    try:
        base = os.environ.get('RUNNER_TEMP') or tempfile.gettempdir()
        work = tempfile.mkdtemp(prefix='oxt-dark-', dir=base)
        temp_dirs.append(work)
        args.bin_dir, args.engine = None, None
        lay = rlc.find_layout(args, p, temp_dirs)
        rlc.log('Layout  : %s' % lay.root)
        engine, _ = media_check.stage_runtime(lay.tools, p, work)
        rlc.log('Engine  : %s' % engine)
        w = Windows()
        themed = w.themed()
        lines.append('INFO visual styles %s; %s was %s' % ('on' if themed else 'off', VALUE, w.before))
        if not themed:
            lines.append('INFO without visual styles the engine draws the controls itself: the Windows theme\'s '
                         'dark buttons, which this check was written for, are not drawn here')
            if args.need_visual_styles:
                problems.append('visual styles are off (is the Themes service running?)')
        for run, start, steps in RUNS:
            run_engine(w, engine, work, run, start, steps, args.timeout, lines, problems, check,
                       args.need_screen)
        without_a_stack(w, engine, work, args.timeout, lines, problems, check)
    except (rlc.CheckError, OSError) as e:
        problems.append(str(e))
    finally:
        if w is not None:
            w.restore()
        for d in temp_dirs:
            shutil.rmtree(d, ignore_errors=True)

    rlc.log('')
    for x in lines:
        rlc.log(x)
    for msg in problems:
        rlc.log('::error title=Dark switch check::%s' % msg if gha() else 'error: %s' % msg)
    result = 'passed' if not problems else 'FAILED (%d problems)' % len(problems)
    rlc.log('Dark switch check %s.' % result)
    rlc._append('GITHUB_STEP_SUMMARY', '### Dark switch check (%s)\n\n%s\n\nResult: **%s**\n\n'
                % (p.name, '\n'.join('- ' + x for x in lines), result))
    if args.log:
        with open(args.log, 'w', encoding='utf-8', newline='\n') as f:
            f.write('\n'.join(lines + problems + [result]) + '\n')
    return 1 if problems else 0


if __name__ == '__main__':
    sys.exit(main())
