"""For this branch only: an engine on a desktop of its own that nobody sees, and what
Windows has of its windows after each step of stacks.livecodescript.

  python hidden.py ENGINE OUTFILE [--manifest]

Nothing comes to the user's screen: a program on another desktop has no part in the
foreground, the taskbar, the mouse or the keyboard. Nothing is sent to it either, the
script does everything. "--manifest": a copy of the engine that draws in the pixels of
the screen, as the IDE's does (windows_screen.py)."""

import ctypes
import os
import shutil
import subprocess
import sys
import tempfile
import time
from ctypes import wintypes as w

HERE = os.path.dirname(os.path.abspath(__file__))
NAME = 'oxt-window-test'
SECONDS = 240
user, kernel, gdi = (ctypes.WinDLL(n, use_last_error=True) for n in ('user32', 'kernel32', 'gdi32'))
ENUM = ctypes.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
user.CreateDesktopW.restype = w.HANDLE
user.CreateDesktopW.argtypes = [w.LPCWSTR, w.LPCWSTR, ctypes.c_void_p, w.DWORD, w.DWORD, ctypes.c_void_p]
user.EnumDesktopWindows.argtypes = [w.HANDLE, ENUM, w.LPARAM]
user.CloseDesktop.argtypes = [w.HANDLE]
user.GetWindowRgnBox.argtypes = [w.HWND, ctypes.POINTER(w.RECT)]
user.GetWindow.argtypes, user.GetWindow.restype = [w.HWND, w.UINT], w.HWND
user.GetWindowLongW.argtypes = [w.HWND, ctypes.c_int]
user.GetLayeredWindowAttributes.argtypes = [w.HWND, ctypes.POINTER(w.DWORD), ctypes.POINTER(w.BYTE), ctypes.POINTER(w.DWORD)]
user.SetProcessDpiAwarenessContext.argtypes = [ctypes.c_void_p]
for f in (user.GetWindowRect, user.GetClientRect):
    f.argtypes = [w.HWND, ctypes.POINTER(w.RECT)]
user.ClientToScreen.argtypes = [w.HWND, ctypes.POINTER(w.POINT)]


class Startup(ctypes.Structure):
    _fields_ = [('cb', w.DWORD), ('reserved', w.LPWSTR), ('desktop', w.LPWSTR), ('title', w.LPWSTR)] + [
        (n, w.DWORD) for n in ('x', 'y', 'xs', 'ys', 'xc', 'yc', 'fill', 'flags')] + [
        ('show', w.WORD), ('cb2', w.WORD), ('r2', ctypes.c_void_p), ('i', w.HANDLE), ('o', w.HANDLE), ('e', w.HANDLE)]


class Process(ctypes.Structure):
    _fields_ = [('process', w.HANDLE), ('thread', w.HANDLE), ('pid', w.DWORD), ('tid', w.DWORD)]


def text_of(window, function):
    buffer = ctypes.create_unicode_buffer(256)
    function(w.HWND(window), buffer, 256)
    return buffer.value


def about(window):
    """What Windows has of it"""
    h = w.HWND(window)
    r, c, o = w.RECT(), w.RECT(), w.POINT(0, 0)
    user.GetWindowRect(h, ctypes.byref(r))
    user.GetClientRect(h, ctypes.byref(c))
    user.ClientToScreen(h, ctypes.byref(o))
    out = ['"%s"' % text_of(window, user.GetWindowTextW).encode('unicode_escape').decode(), text_of(window, user.GetClassNameW),
           'at %d,%d,%d,%d' % (r.left, r.top, r.right, r.bottom),
           'inside %d,%d,%d,%d' % (o.x, o.y, o.x + c.right, o.y + c.bottom),
           'style %08x ex %08x' % (user.GetWindowLongW(h, -16) & 0xffffffff, user.GetWindowLongW(h, -20) & 0xffffffff)]
    key, alpha, flags = w.DWORD(), w.BYTE(), w.DWORD()
    if user.GetLayeredWindowAttributes(h, ctypes.byref(key), ctypes.byref(alpha), ctypes.byref(flags)):
        out.append('alpha %d (%d)' % (alpha.value, flags.value))
    region = w.RECT()
    kind = user.GetWindowRgnBox(h, ctypes.byref(region))
    if kind:
        out.append('region %d %d,%d,%d,%d' % (kind, region.left, region.top, region.right, region.bottom))
    out += [n for n, f in (('visible', user.IsWindowVisible), ('enabled', user.IsWindowEnabled), ('minimized', user.IsIconic),
                           ('maximized', user.IsZoomed)) if f(h)]
    owner = user.GetWindow(h, 4)
    if owner:
        out.append('owned by "%s"' % text_of(owner, user.GetWindowTextW))
    return ' '.join(out)


def windows_of(desktop, pid):
    found = []

    @ENUM
    def each(window, _):
        owner = w.DWORD()
        user.GetWindowThreadProcessId(w.HWND(window), ctypes.byref(owner))
        if owner.value == pid:
            found.append(window)
        return True
    user.EnumDesktopWindows(desktop, each, 0)
    # (what has neither a title nor a place on the screen is the engine's own business, and
    # Windows 11 adds some of its own, "UAC...")
    return [about(x) for x in found if (user.IsWindowVisible(w.HWND(x)) or text_of(x, user.GetWindowTextW) in ('One', 'Two'))
            and not (text_of(x, user.GetWindowTextW) + text_of(x, user.GetClassNameW)).startswith('UAC')]


def write(path, text):
    with open(path + '.new', 'w', encoding='utf-8', newline='\n') as f:
        f.write(text)
    os.replace(path + '.new', path)


def main(argv):
    engine, out = os.path.abspath(argv[0]), os.path.abspath(argv[1])
    user.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4))
    folder = tempfile.mkdtemp(prefix='run-', dir=os.path.dirname(out))
    if '--manifest' in argv:
        sys.path[:0] = [HERE, os.path.dirname(HERE)]
        import windows_screen
        copy = os.path.join(folder, 'engine.exe')
        shutil.copyfile(engine, copy)
        windows_screen.draw_in_pixels(copy)
        engine = copy
    os.environ['OXT_FOLDER'] = folder.replace('\\', '/')
    desktop = user.CreateDesktopW(NAME, None, None, 0, 0x10000000, None)
    if not desktop:
        raise ctypes.WinError(ctypes.get_last_error())
    start, process = Startup(desktop=NAME), Process()
    start.cb = ctypes.sizeof(start)
    command = ctypes.create_unicode_buffer(subprocess.list2cmdline(
        [engine, os.path.join(HERE, 'stacks.livecodescript').replace('\\', '/')]))
    began, seen, status = time.time(), 0, None
    try:
        if not kernel.CreateProcessW(None, command, None, None, False, 0x08000000, None, folder, ctypes.byref(start),
                                     ctypes.byref(process)):
            raise ctypes.WinError(ctypes.get_last_error())
        while status is None:
            if kernel.WaitForSingleObject(w.HANDLE(process.process), 4) == 0:
                code = w.DWORD()
                kernel.GetExitCodeProcess(w.HANDLE(process.process), ctypes.byref(code))
                status = 'ended with %d' % code.value
            elif time.time() - began > SECONDS:
                kernel.TerminateProcess(w.HANDLE(process.process), 99)
                status = 'stopped after %d seconds' % SECONDS
            try:
                with open(os.path.join(folder, 'look')) as f:
                    asked = int(f.read() or 0)
            except (OSError, ValueError):
                continue
            if asked > seen:
                seen = asked
                write(os.path.join(folder, 'seen%d' % seen), '\n'.join(windows_of(desktop, process.pid)) or '(none)')
    finally:
        if process.process and kernel.WaitForSingleObject(w.HANDLE(process.process), 0) != 0:
            kernel.TerminateProcess(w.HANDLE(process.process), 99)
        user.CloseDesktop(desktop)
    for name in ('said.txt', 'now.txt'):
        if os.path.exists(os.path.join(folder, name)):
            with open(os.path.join(folder, name), encoding='utf-8', errors='replace') as f:
                said = f.read()
            break
    else:
        said = '(nothing)'
    write(out, said)
    print('%s: %s, %d looks, %.0f seconds' % (os.path.basename(out), status, seen, time.time() - began))
    time.sleep(0.5)
    shutil.rmtree(folder, ignore_errors=True)
    return 0 if 'QUIT' in said and 'ERROR' not in said and status == 'ended with 0' else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
