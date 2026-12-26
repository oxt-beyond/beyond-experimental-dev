"""For a trial only: how large Windows' theme parts come out in a rectangle
as large as on a page of 300 or 600 dots an inch, with the theme's data as
OpenThemeData gives them and as OpenThemeDataForDpi does."""
import ctypes
import sys
from ctypes import wintypes as w

gdi, ux, user = ctypes.windll.gdi32, ctypes.windll.uxtheme, ctypes.windll.user32


class RECT(ctypes.Structure):
    _fields_ = [('l', w.LONG), ('t', w.LONG), ('r', w.LONG), ('b', w.LONG)]


class SIZE(ctypes.Structure):
    _fields_ = [('x', w.LONG), ('y', w.LONG)]


class HEAD(ctypes.Structure):
    _fields_ = [('size', w.DWORD), ('w', w.LONG), ('h', w.LONG), ('planes', w.WORD), ('bits', w.WORD),
                ('comp', w.DWORD), ('image', w.DWORD), ('x', w.LONG), ('y', w.LONG), ('used', w.DWORD),
                ('imp', w.DWORD)]


H = ctypes.c_void_p
for lib, name, res, args in (
        (ux, 'OpenThemeData', H, [H, w.LPCWSTR]), (ux, 'OpenThemeDataForDpi', H, [H, w.LPCWSTR, w.UINT]),
        (ux, 'DrawThemeBackground', ctypes.c_long, [H, H, ctypes.c_int, ctypes.c_int, ctypes.POINTER(RECT), H]),
        (ux, 'GetThemePartSize', ctypes.c_long, [H, H, ctypes.c_int, ctypes.c_int, H, ctypes.c_int,
                                                 ctypes.POINTER(SIZE)]),
        (ux, 'CloseThemeData', ctypes.c_long, [H]),
        (gdi, 'CreateCompatibleDC', H, [H]), (gdi, 'SelectObject', H, [H, H]), (gdi, 'DeleteObject', w.BOOL, [H]),
        (gdi, 'DeleteDC', w.BOOL, [H]), (gdi, 'GdiFlush', w.BOOL, []),
        (gdi, 'CreateDIBSection', H, [H, ctypes.POINTER(HEAD), w.UINT, ctypes.POINTER(H), H, w.DWORD])):
    if not hasattr(lib, name):
        print('no', name)
        continue
    f = getattr(lib, name)
    f.restype, f.argtypes = res, args

PARTS = (('check box', 'BUTTON', 3, 5, 13, 13), ('radio', 'BUTTON', 2, 5, 13, 13),
         ('combo arrow', 'COMBOBOX', 6, 1, 17, 20), ('push button', 'BUTTON', 1, 1, 80, 23),
         ('slider knob', 'TRACKBAR', 6, 1, 19, 11), ('slider knob v', 'TRACKBAR', 3, 1, 11, 19),
         ('scroll arrow', 'SCROLLBAR', 1, 1, 17, 17), ('scroll thumb', 'SCROLLBAR', 2, 1, 40, 17),
         ('tab', 'TAB', 1, 1, 50, 20), ('group box', 'BUTTON', 4, 1, 90, 60))


def drawn(theme, part, state, width, height):
    """(box of what is drawn on white, in pixels, and the darkest there)"""
    head = HEAD(40, width, -height, 1, 32, 0, 0, 0, 0, 0, 0)
    bits = H()
    dc = gdi.CreateCompatibleDC(None)
    bitmap = gdi.CreateDIBSection(dc, ctypes.byref(head), 0, ctypes.byref(bits), None, 0)
    was = gdi.SelectObject(dc, bitmap)
    ctypes.memset(bits, 255, width * height * 4)
    rect = RECT(0, 0, width, height)
    code = ux.DrawThemeBackground(theme, dc, part, state, ctypes.byref(rect), None)
    gdi.GdiFlush()
    data = ctypes.string_at(bits, width * height * 4)
    xs, ys, dark = [], [], 255
    for y in range(height):
        for x in range(width):
            p = data[(y * width + x) * 4:(y * width + x) * 4 + 3]
            if min(p) < 250:
                xs.append(x)
                ys.append(y)
                dark = min(dark, min(p))
    gdi.SelectObject(dc, was)
    gdi.DeleteObject(bitmap)
    size = SIZE()
    ux.GetThemePartSize(theme, dc, part, state, None, 1, ctypes.byref(size))
    gdi.DeleteDC(dc)
    box = '%d,%d,%d,%d' % (min(xs), min(ys), max(xs) + 1, max(ys) + 1) if xs else 'nothing'
    return '%s true %dx%d%s' % (box, size.x, size.y, '' if code == 0 else ' error %x' % (code & 0xffffffff))


lines = ['system dpi %d' % user.GetDpiForSystem()]
for name, classes, part, state, pw, ph in PARTS:
    for dpi in (96, 192, 300, 480, 600):
        width, height = round(pw * dpi / 96), round(ph * dpi / 96)
        a = ux.OpenThemeData(None, classes)
        b = ux.OpenThemeDataForDpi(None, classes, dpi)
        lines.append('%s at %d in %dx%d: %s | for its dpi %s' % (
            name, dpi, width, height, drawn(a, part, state, width, height) if a else 'no theme',
            drawn(b, part, state, width, height) if b else 'no theme'))
        for h in (a, b):
            if h:
                ux.CloseThemeData(h)
text = '%0A'.join(lines)
for i in range(0, len(lines), 25):
    print('::notice title=theme::' + '%0A'.join(lines[i:i + 25]))
