"""For a trial only: at each of some scales of the screen, how large Windows
says that it draws the parts of its theme in places of several sizes, and how
large it draws them. Without an argument: for each scale; with one: this scale,
in a process that knows about it."""
import ctypes
import os
import subprocess
import sys
from ctypes import wintypes as w

HERE = os.path.dirname(os.path.abspath(__file__))
if len(sys.argv) < 2:
    for percent in 100, 125, 150, 175:
        subprocess.run([sys.executable, os.path.join(HERE, 'scale-temporary.py'), str(percent)])
        subprocess.run([sys.executable, os.path.abspath(__file__), str(percent)])
    sys.exit(0)

gdi, ux, user = ctypes.windll.gdi32, ctypes.windll.uxtheme, ctypes.windll.user32
H = ctypes.c_void_p
user.SetProcessDPIAware()


class RECT(ctypes.Structure):
    _fields_ = [('l', w.LONG), ('t', w.LONG), ('r', w.LONG), ('b', w.LONG)]


class SIZE(ctypes.Structure):
    _fields_ = [('x', w.LONG), ('y', w.LONG)]


class HEAD(ctypes.Structure):
    _fields_ = [('size', w.DWORD), ('w', w.LONG), ('h', w.LONG), ('planes', w.WORD), ('bits', w.WORD),
                ('comp', w.DWORD), ('image', w.DWORD), ('x', w.LONG), ('y', w.LONG), ('used', w.DWORD),
                ('imp', w.DWORD)]


for lib, name, res, args in (
        (ux, 'OpenThemeData', H, [H, w.LPCWSTR]),
        (ux, 'DrawThemeBackground', ctypes.c_long, [H, H, ctypes.c_int, ctypes.c_int, ctypes.POINTER(RECT), H]),
        (ux, 'GetThemePartSize', ctypes.c_long, [H, H, ctypes.c_int, ctypes.c_int, ctypes.POINTER(RECT), ctypes.c_int,
                                                 ctypes.POINTER(SIZE)]),
        (gdi, 'CreateCompatibleDC', H, [H]), (gdi, 'SelectObject', H, [H, H]), (gdi, 'DeleteObject', w.BOOL, [H]),
        (gdi, 'DeleteDC', w.BOOL, [H]), (gdi, 'GdiFlush', w.BOOL, []), (gdi, 'GetDeviceCaps', ctypes.c_int, [H, ctypes.c_int]),
        (user, 'GetDC', H, [H]),
        (gdi, 'CreateDIBSection', H, [H, ctypes.POINTER(HEAD), w.UINT, ctypes.POINTER(H), H, w.DWORD])):
    f = getattr(lib, name)
    f.restype, f.argtypes = res, args

PARTS = (('check on', 'BUTTON', 3, 5, 13, 13), ('radio on', 'BUTTON', 2, 5, 13, 13),
         ('combo', 'COMBOBOX', 1, 1, 22, 22), ('option arrow', 'COMBOBOX', 6, 1, 15, 24),
         ('scroll up', 'SCROLLBAR', 1, 1, 17, 17), ('scroll left', 'SCROLLBAR', 1, 9, 17, 17),
         ('gripper', 'SCROLLBAR', 8, 1, 17, 17), ('spin up', 'SPIN', 1, 1, 16, 12), ('spin right', 'SPIN', 3, 1, 12, 16),
         ('knob down', 'TRACKBAR', 4, 1, 11, 19), ('knob right', 'TRACKBAR', 8, 1, 19, 11),
         ('knob', 'TRACKBAR', 3, 1, 11, 19), ('push', 'BUTTON', 1, 1, 40, 23))
screen = user.GetDC(None)
dpi = gdi.GetDeviceCaps(screen, 88)


def draw(theme, part, state, width, height):
    """How large what is drawn is: the box round the pixels unlike most."""
    head = HEAD(40, width, -height, 1, 32, 0, 0, 0, 0, 0, 0)
    bits = H()
    dc = gdi.CreateCompatibleDC(screen)
    bitmap = gdi.CreateDIBSection(dc, ctypes.byref(head), 0, ctypes.byref(bits), None, 0)
    was = gdi.SelectObject(dc, bitmap)
    ctypes.memset(bits, 200, width * height * 4)
    rect = RECT(0, 0, width, height)
    ux.DrawThemeBackground(theme, dc, part, state, ctypes.byref(rect), None)
    gdi.GdiFlush()
    data = ctypes.string_at(bits, width * height * 4)
    gdi.SelectObject(dc, was)
    gdi.DeleteObject(bitmap)
    gdi.DeleteDC(dc)
    at = [(i // 4 % width, i // 4 // width) for i in range(0, len(data), 4) if data[i:i + 3] != b'\xc8\xc8\xc8']
    if not at:
        return 'none'
    xs, ys = [x for x, _ in at], [y for _, y in at]
    return '%dx%d' % (max(xs) - min(xs) + 1, max(ys) - min(ys) + 1)


def size(theme, part, state, what, rect=None):
    s = SIZE()
    error = ux.GetThemePartSize(theme, screen, part, state, rect and ctypes.byref(rect), what, ctypes.byref(s))
    return 'error %x' % (error & 0xffffffff) if error else '%dx%d' % (s.x, s.y)


notes = ['%d dpi; each: TS_TRUE | the place: TS_DRAW there, TS_TRUE there, how large it is drawn' % dpi]
for name, classes, part, state, pw, ph in PARTS:
    theme = ux.OpenThemeData(None, classes)
    said = []
    for times in 1, 1.25, 2, 4 * 96.0 / dpi:
        width, height = [int(v * dpi / 96.0 * times + 0.5) for v in (pw, ph)]
        rect = RECT(0, 0, width, height)
        said.append('%dx%d: %s, %s, %s' % (width, height, size(theme, part, state, 2, rect),
                                           size(theme, part, state, 1, rect), draw(theme, part, state, width, height)))
    notes.append('%s %s | %s' % (name, size(theme, part, state, 1), ' | '.join(said)))
print('::notice title=theme at %d::%s' % (dpi, '%0A'.join(notes)))
