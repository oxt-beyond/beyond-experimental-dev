"""For a trial only: where the inside of Windows' theme parts is."""
import ctypes
from ctypes import wintypes as w
gdi, ux, user = ctypes.windll.gdi32, ctypes.windll.uxtheme, ctypes.windll.user32
H = ctypes.c_void_p
class RECT(ctypes.Structure):
    _fields_ = [('l', w.LONG), ('t', w.LONG), ('r', w.LONG), ('b', w.LONG)]
class MARGINS(ctypes.Structure):
    _fields_ = [('l', ctypes.c_int), ('r', ctypes.c_int), ('t', ctypes.c_int), ('b', ctypes.c_int)]
for name, res, args in (
        ('OpenThemeData', H, [H, w.LPCWSTR]),
        ('GetThemeBackgroundContentRect', ctypes.c_long, [H, H, ctypes.c_int, ctypes.c_int, ctypes.POINTER(RECT), ctypes.POINTER(RECT)]),
        ('GetThemeMargins', ctypes.c_long, [H, H, ctypes.c_int, ctypes.c_int, ctypes.c_int, H, ctypes.POINTER(MARGINS)]),
        ('GetThemeEnumValue', ctypes.c_long, [H, ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.POINTER(ctypes.c_int)]),
        ('GetThemeBool', ctypes.c_long, [H, ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.POINTER(w.BOOL)])):
    f = getattr(ux, name)
    f.restype, f.argtypes = res, args
PARTS = (('check on', 'BUTTON', 3, 5, 13, 13), ('radio on', 'BUTTON', 2, 5, 13, 13),
         ('combo marker', 'COMBOBOX', 1, 1, 22, 22), ('combo marker off', 'COMBOBOX', 1, 4, 22, 22),
         ('option arrow', 'COMBOBOX', 6, 1, 15, 24), ('option text', 'COMBOBOX', 5, 1, 170, 24),
         ('scroll up', 'SCROLLBAR', 1, 1, 16, 16), ('scroll thumb h', 'SCROLLBAR', 2, 1, 30, 16),
         ('scroll thumb v', 'SCROLLBAR', 3, 1, 16, 30), ('track', 'SCROLLBAR', 4, 1, 60, 16), ('gripper', 'SCROLLBAR', 8, 1, 10, 9),
         ('spin up', 'SPIN', 1, 1, 17, 11), ('spin down', 'SPIN', 2, 1, 17, 11), ('spin left', 'SPIN', 3, 1, 11, 17), ('spin right', 'SPIN', 4, 1, 11, 17),
         ('thumb bottom', 'TRACKBAR', 4, 1, 11, 19), ('push button', 'BUTTON', 1, 1, 80, 24), ('field', 'EDIT', 1, 1, 80, 24), ('combo border', 'COMBOBOX', 4, 1, 170, 24),
         ('menu check', 'MENU', 11, 1, 16, 16), ('menu bullet', 'MENU', 11, 3, 16, 16), ('menu sub', 'MENU', 16, 1, 16, 16), ('sort arrow', 'HEADER', 4, 1, 17, 17))
notes = []
for name, classes, part, state, pw, ph in PARTS:
    theme = ux.OpenThemeData(None, classes)
    out = []
    for k in (1, 4):
        r, c = RECT(0, 0, pw * k, ph * k), RECT()
        res = ux.GetThemeBackgroundContentRect(theme, None, part, state, ctypes.byref(r), ctypes.byref(c))
        out.append('%d,%d,%d,%d of %dx%d%s' % (c.l, c.t, c.r, c.b, pw * k, ph * k, '' if res == 0 else ' (%x)' % (res & 0xffffffff)))
    for label, prop in (('sizing', 3601), ('content', 3602)):
        m = MARGINS()
        if ux.GetThemeMargins(theme, None, part, state, prop, None, ctypes.byref(m)) == 0:
            out.append('%s margins %d,%d,%d,%d' % (label, m.l, m.t, m.r, m.b))
    for label, prop in (('halign', 4005), ('valign', 4007), ('sizing', 4004), ('glyph', 4012), ('bg', 4001)):
        v = ctypes.c_int()
        if ux.GetThemeEnumValue(theme, part, state, prop, ctypes.byref(v)) == 0:
            out.append('%s %d' % (label, v.value))
    notes.append('%s: %s' % (name, '; '.join(out)))
print('::notice title=notes::' + '%0A'.join(notes)[:3990])
