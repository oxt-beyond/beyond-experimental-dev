"""look.py ENGINE OUT PART...: what this computer has for printing (facts), print jobs into
files (jobs), and the print dialogs with their controls (dialogs)."""
import ctypes
import hashlib
import os
import re
import subprocess
import sys
import time
from ctypes import wintypes as wt

HERE = os.path.dirname(os.path.abspath(__file__))
PRINTER = os.environ.get('LOOK_PRINTER', 'Microsoft Print to PDF')
CASES = ('one,one again,a4,a4 landscape,letter upside down,letter landscape turned,own paper,pages,two copies,'
         'two copies apart,both sides,no colours,ranges,paper scale half,paper scale 1.15,print scale half,margins,'
         'borders,columns,several on a page,part of a card,into,nothing,only a break,page set while open,cancelled,'
         'reset,title,unicode path,existing file,no folder,settings,device,one more')
user32 = ctypes.WinDLL('user32', use_last_error=True)
CALLBACK = ctypes.WINFUNCTYPE(wt.BOOL, wt.HWND, wt.LPARAM)
user32.EnumWindows.argtypes = [CALLBACK, wt.LPARAM]
user32.EnumChildWindows.argtypes = [wt.HWND, CALLBACK, wt.LPARAM]
user32.SendMessageTimeoutW.argtypes = [wt.HWND, wt.UINT, wt.WPARAM, ctypes.c_void_p, wt.UINT, wt.UINT, ctypes.POINTER(ctypes.c_size_t)]
user32.PostMessageW.argtypes = [wt.HWND, wt.UINT, wt.WPARAM, wt.LPARAM]
user32.GetParent.restype = wt.HWND
user32.GetParent.argtypes = [wt.HWND]
WM_SETTEXT, WM_GETTEXT, BM_CLICK, BM_GETCHECK = 0x0C, 0x0D, 0xF5, 0xF0


def slashes(path):
    return path.replace('\\', '/')


def send(hwnd, message, w=0, p=None):
    out = ctypes.c_size_t()
    ok = user32.SendMessageTimeoutW(hwnd, message, w, p, 2, 3000, ctypes.byref(out))
    return out.value if ok else None


def text(hwnd):
    b = ctypes.create_unicode_buffer(400)
    send(hwnd, WM_GETTEXT, 400, b)
    return b.value


def kind(hwnd):
    b = ctypes.create_unicode_buffer(200)
    user32.GetClassNameW(hwnd, b, 200)
    return b.value


def process(hwnd):
    p = wt.DWORD()
    user32.GetWindowThreadProcessId(hwnd, ctypes.byref(p))
    return p.value


def windows():
    out = []
    user32.EnumWindows(CALLBACK(lambda h, _: (user32.IsWindowVisible(h) and out.append(h), True)[1]), 0)
    return out


def children(hwnd):
    out = []
    user32.EnumChildWindows(hwnd, CALLBACK(lambda h, _: (out.append(h), True)[1]), 0)
    return out


def dump(hwnd):
    r = wt.RECT()
    print('  window %r class %s process %d' % (text(hwnd), kind(hwnd), process(hwnd)))
    for h in children(hwnd):
        user32.GetWindowRect(h, ctypes.byref(r))
        k = kind(h)
        print('    %-22s id %5d %s%s %4d,%4d %3dx%3d %r%s' % (
            k, user32.GetDlgCtrlID(h), 'v' if user32.IsWindowVisible(h) else '-', 'e' if user32.IsWindowEnabled(h) else '-',
            r.left, r.top, r.right - r.left, r.bottom - r.top, text(h)[:60],
            ' checked %s' % send(h, BM_GETCHECK) if k == 'Button' else ''))


def control(hwnd, name, klass='Button'):
    for h in children(hwnd):
        if kind(h) == klass and text(h).replace('&', '').rstrip(':').lower() == name.lower() and user32.IsWindowVisible(h):
            return h
    return None


def click(hwnd, name):
    h = control(hwnd, name)
    if h is None or not user32.IsWindowEnabled(h):
        print('  no %r to click (%s)' % (name, 'disabled' if h else 'missing'))
        return
    if name.lower() in ('print', 'ok', 'cancel'):
        user32.PostMessageW(h, BM_CLICK, 0, 0)
    else:
        send(h, BM_CLICK)
    print('  clicked %r' % name)


def edit(hwnd, ident, value):
    for h in children(hwnd):
        if kind(h) == 'Edit' and user32.GetDlgCtrlID(h) == ident:
            send(h, WM_SETTEXT, 0, ctypes.create_unicode_buffer(value))
            print('  edit %d is %r' % (ident, text(h)))
            return
    print('  no edit %d' % ident)


ACTIONS = {
    'printer 1': [('click', 'Print')],
    'printer 2': [('click', 'Selection'), ('click', 'Print')],
    'printer 3': [('click', 'Current page'), ('click', 'Print')],
    'printer 4': [('click', 'Pages'), ('edit', 0x480, '1,4'), ('click', 'Print')],
    'printer 5': [('click', 'Print to file'), ('click', 'Print')],
    'printer 6': [('click', 'All'), ('click', 'Apply'), ('click', 'Cancel')],
    'printer 7': [('click', 'Cancel')],
    'printer 8': [('edit', 0x482, '3'), ('click', 'Print')],
    'page 1': [('click', 'OK')],
    'page 2': [('click', 'Portrait'), ('click', 'OK')],
    'page 3': [('click', 'Landscape'), ('click', 'Cancel')],
    'page 4': [('click', 'Cancel')],
}


def lines(path):
    try:
        with open(path, encoding='utf-8', errors='replace') as f:
            return f.read().split('\n')
    except OSError:
        return []


def start(engine, script, out, **env):
    os.makedirs(out, exist_ok=True)
    for x in os.listdir(out):
        os.remove(os.path.join(out, x))
    env = dict(os.environ, PRINT_NAME=PRINTER, PRINT_EXT='pdf', PRINT_OUT=slashes(out), PRINT_CASES=CASES, **env)
    return subprocess.Popen([engine, slashes(os.path.join(HERE, script))], env=env, cwd=HERE,
                            stdout=open(os.path.join(out, 'engine.txt'), 'wb'), stderr=subprocess.STDOUT)


def dialogs(engine, out):
    before = set(windows())
    proc = start(engine, 'dialogs.livecodescript', out, PRINT_DIALOGS='8')
    log, answered = os.path.join(out, 'log.txt'), 0
    end = time.time() + 150
    while time.time() < end and proc.poll() is None:
        opened = [x[7:] for x in lines(log) if x.startswith('DIALOG ')]
        if len(opened) > answered:
            what, found = opened[-1], None
            t = time.time()
            while found is None and time.time() - t < 15:
                time.sleep(0.2)
                for h in windows():
                    if h not in before and (kind(h) == '#32770' or process(h) != proc.pid) and text(h):
                        found = h
            print('== %s (after %.1f s)' % (what, time.time() - t))
            for h in windows():
                if h not in before:
                    print('  there is %r class %s process %d%s' % (text(h), kind(h), process(h), ' (the engine)' if process(h) == proc.pid else ''))
            if found is None:
                print('  NO DIALOG')
                break
            time.sleep(1)
            if what in ('printer 1', 'page 1', 'printer 5'):
                dump(found)
            for action in ACTIONS[what]:
                (click if action[0] == 'click' else edit)(found, *action[1:])
                time.sleep(0.4)
            t = time.time()
            while time.time() - t < 10 and proc.poll() is None and sum(x.startswith('ANSWER ') for x in lines(log)) <= answered:
                time.sleep(0.1)
            if sum(x.startswith('ANSWER ') for x in lines(log)) <= answered:
                print('  NOT ANSWERED; the windows now:')
                for h in windows():
                    if h not in before:
                        dump(h)
                break
            answered += 1
        time.sleep(0.1)
    if proc.poll() is None:
        time.sleep(2)
    print('engine: %s' % proc.poll())
    if proc.poll() is None:
        proc.kill()
    print('\n'.join(lines(log)))


def jobs(engine, out):
    t = time.time()
    proc = start(engine, 'jobs.livecodescript', out)
    try:
        print('jobs: status %s after %.1f s' % (proc.wait(170), time.time() - t))
    except subprocess.TimeoutExpired:
        proc.kill()
        print('jobs: ENDED after %.1f s' % (time.time() - t))
    time.sleep(3)
    print('\n'.join(lines(os.path.join(out, 'log.txt'))))
    for x in sorted(os.listdir(out)):
        with open(os.path.join(out, x), 'rb') as f:
            d = f.read()
        print('%-34s %7d bytes %s pages %d' % (ascii(x), len(d), hashlib.sha256(re.sub(rb'D:\d{14}[^)]*', b'', d)).hexdigest()[:16],
                                             len(re.findall(rb'/Type\s*/Page\b(?!s)', d))))


def main():
    engine, out = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
    if 'jobs' in sys.argv[3:]:
        for again in ('jobs', 'jobs again'):
            print('=== %s' % again)
            jobs(engine, os.path.join(out, again))
    if 'dialogs' in sys.argv[3:]:
        print('=== dialogs')
        dialogs(engine, os.path.join(out, 'dialogs'))


main()
