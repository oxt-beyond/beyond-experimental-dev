"""For a trial only: Windows' theme parts at four times their size, drawn in
several ways, as one grey picture in notices, and what the theme says of
their pictures."""
import base64
import ctypes
import lzma
import struct
import sys
from ctypes import wintypes as w

gdi, ux, user = ctypes.windll.gdi32, ctypes.windll.uxtheme, ctypes.windll.user32
H = ctypes.c_void_p


class RECT(ctypes.Structure):
    _fields_ = [('l', w.LONG), ('t', w.LONG), ('r', w.LONG), ('b', w.LONG)]


class SIZE(ctypes.Structure):
    _fields_ = [('x', w.LONG), ('y', w.LONG)]


class HEAD(ctypes.Structure):
    _fields_ = [('size', w.DWORD), ('w', w.LONG), ('h', w.LONG), ('planes', w.WORD), ('bits', w.WORD),
                ('comp', w.DWORD), ('image', w.DWORD), ('x', w.LONG), ('y', w.LONG), ('used', w.DWORD),
                ('imp', w.DWORD)]


for lib, name, res, args in (
        (ux, 'OpenThemeData', H, [H, w.LPCWSTR]), (ux, 'OpenThemeDataForDpi', H, [H, w.LPCWSTR, w.UINT]),
        (ux, 'DrawThemeBackground', ctypes.c_long, [H, H, ctypes.c_int, ctypes.c_int, ctypes.POINTER(RECT), H]),
        (ux, 'GetThemePartSize', ctypes.c_long, [H, H, ctypes.c_int, ctypes.c_int, H, ctypes.c_int,
                                                 ctypes.POINTER(SIZE)]),
        (ux, 'GetThemeInt', ctypes.c_long, [H, ctypes.c_int, ctypes.c_int, ctypes.c_int,
                                            ctypes.POINTER(ctypes.c_int)]),
        (ux, 'GetThemeEnumValue', ctypes.c_long, [H, ctypes.c_int, ctypes.c_int, ctypes.c_int,
                                                  ctypes.POINTER(ctypes.c_int)]),
        (ux, 'GetThemeFilename', ctypes.c_long, [H, ctypes.c_int, ctypes.c_int, ctypes.c_int, w.LPWSTR,
                                                 ctypes.c_int]),
        (ux, 'CloseThemeData', ctypes.c_long, [H]),
        (gdi, 'CreateCompatibleDC', H, [H]), (gdi, 'SelectObject', H, [H, H]), (gdi, 'DeleteObject', w.BOOL, [H]),
        (gdi, 'DeleteDC', w.BOOL, [H]), (gdi, 'GdiFlush', w.BOOL, []), (gdi, 'GetDeviceCaps', ctypes.c_int, [H, ctypes.c_int]),
        (gdi, 'CreateDCW', H, [w.LPCWSTR, w.LPCWSTR, w.LPCWSTR, H]),
        (user, 'SetThreadDpiAwarenessContext', H, [H]),
        (gdi, 'CreateDIBSection', H, [H, ctypes.POINTER(HEAD), w.UINT, ctypes.POINTER(H), H, w.DWORD])):
    f = getattr(lib, name)
    f.restype, f.argtypes = res, args

PARTS = (('check on', 'BUTTON', 3, 5, 13, 13), ('check off', 'BUTTON', 3, 1, 13, 13),
         ('radio on', 'BUTTON', 2, 5, 13, 13), ('radio off', 'BUTTON', 2, 1, 13, 13),
         ('combo marker', 'COMBOBOX', 1, 1, 18, 18), ('option arrow', 'COMBOBOX', 6, 1, 15, 22),
         ('option text', 'COMBOBOX', 5, 1, 40, 22),
         ('scroll up', 'SCROLLBAR', 1, 1, 17, 17), ('scroll left', 'SCROLLBAR', 1, 9, 17, 17),
         ('scroll thumb', 'SCROLLBAR', 2, 1, 30, 17), ('gripper', 'SCROLLBAR', 8, 1, 17, 17),
         ('spin up', 'SPIN', 1, 1, 17, 11), ('spin right', 'SPIN', 3, 1, 11, 17),
         ('thumb bottom', 'TRACKBAR', 4, 1, 11, 19), ('thumb right', 'TRACKBAR', 8, 1, 19, 11),
         ('track', 'TRACKBAR', 1, 1, 40, 4), ('tab', 'TAB', 4, 1, 40, 20), ('tab chosen', 'TAB', 5, 3, 40, 20),
         ('push button', 'BUTTON', 1, 1, 40, 23), ('group box', 'BUTTON', 4, 1, 40, 20),
         ('field', 'EDIT', 1, 1, 40, 20), ('progress', 'PROGRESS', 1, 1, 40, 15), ('chunk', 'PROGRESS', 3, 1, 20, 13),
         ('sort arrow', 'HEADER', 4, 1, 17, 17))
K = 4


def draw(theme, base, part, state, width, height):
    """Rows of grey bytes of the part on white."""
    head = HEAD(40, width, -height, 1, 32, 0, 0, 0, 0, 0, 0)
    bits = H()
    dc = gdi.CreateCompatibleDC(base)
    bitmap = gdi.CreateDIBSection(dc, ctypes.byref(head), 0, ctypes.byref(bits), None, 0)
    was = gdi.SelectObject(dc, bitmap)
    ctypes.memset(bits, 255, width * height * 4)
    rect = RECT(0, 0, width, height)
    ux.DrawThemeBackground(theme, dc, part, state, ctypes.byref(rect), None)
    gdi.GdiFlush()
    data = ctypes.string_at(bits, width * height * 4)
    size = SIZE()
    ux.GetThemePartSize(theme, dc, part, state, None, 1, ctypes.byref(size))
    dpi = gdi.GetDeviceCaps(dc, 88)
    gdi.SelectObject(dc, was)
    gdi.DeleteObject(bitmap)
    gdi.DeleteDC(dc)
    rows = [bytes((data[i] + 6 * data[i + 1] + 3 * data[i + 2]) // 10 for i in range(y * width * 4, (y + 1) * width * 4, 4))
            for y in range(height)]
    return rows, '%dx%d' % (size.x, size.y), dpi


printer = gdi.CreateDCW('WINSPOOL', sys.argv[1] if len(sys.argv) > 1 else 'Microsoft Print to PDF', None, None)
notes = ['printer dc %s, %s dpi; system dpi %d' % (bool(printer), gdi.GetDeviceCaps(printer, 88) if printer else '-',
                                                   user.GetDpiForSystem())]
CELL, GAP = 40 * K, 12
sheet = []
for name, classes, part, state, pw, ph in PARTS:
    plain, big = ux.OpenThemeData(None, classes), ux.OpenThemeDataForDpi(None, classes, 96 * K)
    cells, said = [], []
    small, size, _ = draw(plain, None, part, state, pw, ph)
    cells.append([bytes(v for v in row for _ in range(K)) for row in small for _ in range(K)])
    said.append(size)
    for theme, base in ((plain, None), (big, None), (big, printer), (plain, printer)):
        rows, size, dpi = draw(theme, base, part, state, pw * K, ph * K)
        cells.append(rows)
        said.append('%s@%d' % (size, dpi))
    was = user.SetThreadDpiAwarenessContext(ctypes.c_void_p(-4))
    aware = ux.OpenThemeDataForDpi(None, classes, 96 * K)
    rows, size, dpi = draw(aware, None, part, state, pw * K, ph * K)
    cells.append(rows)
    said.append('%s@%d' % (size, dpi))
    user.SetThreadDpiAwarenessContext(was)
    for y in range(ph * K):
        line = b''
        for c in cells:
            row = c[y] if y < len(c) else b''
            line += row + b'\xc8' * (CELL + GAP - len(row))
        sheet.append(line)
    sheet += [b'\xc8' * len(cells) * (CELL + GAP)] * GAP
    props = []
    for label, get, ids in (('bg', ux.GetThemeEnumValue, (4001,)), ('sizing', ux.GetThemeEnumValue, (4004,)),
                            ('glyph', ux.GetThemeEnumValue, (4012,)), ('select', ux.GetThemeEnumValue, (4013,)),
                            ('truescale', ux.GetThemeEnumValue, (4015,)), ('mindpi', ux.GetThemeInt, range(2420, 2425)),
                            ('count', ux.GetThemeInt, (2401,))):
        for i in ids:
            v = ctypes.c_int()
            if get(big, part, state, i, ctypes.byref(v)) == 0:
                props.append('%s %d' % (label, v.value))
    notes.append('%s: true size %s | %s' % (name, ' '.join(said), ', '.join(props)))
print('::notice title=notes::' + '%0A'.join(notes)[:3990])
width, height = len(sheet[0]), len(sheet)
packed = base64.b64encode(lzma.compress(struct.pack('<II', width, height) + b''.join(sheet), preset=9 | lzma.PRESET_EXTREME)).decode()
parts = [packed[i:i + 4000] for i in range(0, len(packed), 4000)]
print('%d x %d, %d notices' % (width, height, len(parts)))
for i, p in enumerate(parts[:9]):
    print('::notice title=sheet %d of %d::%s' % (i + 1, len(parts), p))
for i, p in enumerate(parts[9:19]):
    print('::warning title=sheet %d of %d::%s' % (i + 10, len(parts), p))
