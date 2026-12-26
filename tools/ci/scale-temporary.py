"""For a trial only: scale-temporary.py PERCENT: sets the main screen of this
session to that scale, with the calls that Settings itself makes."""
import ctypes
import struct
import sys
import time

SCALES = 100, 125, 150, 175, 200, 225, 250, 300, 350, 400, 450, 500
user = ctypes.WinDLL('user32', use_last_error=True)
user.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4))


class Mode(ctypes.Structure):
    """The screen's size in pixels: DEVMODEW"""
    _fields_ = [('name', ctypes.c_uint16 * 32), ('version', ctypes.c_uint16 * 2), ('size', ctypes.c_uint16),
                ('extra', ctypes.c_uint16), ('fields', ctypes.c_uint32), ('place', ctypes.c_uint32 * 4),
                ('paper', ctypes.c_int16 * 5), ('form', ctypes.c_uint16 * 32), ('inch', ctypes.c_uint16),
                ('bits', ctypes.c_uint32), ('width', ctypes.c_uint32), ('height', ctypes.c_uint32),
                ('rest', ctypes.c_uint32 * 10)]


def modes():
    def mode(which):
        found = Mode(size=ctypes.sizeof(Mode))
        return (found.width, found.height) if user.EnumDisplaySettingsW(None, which, ctypes.byref(found)) else None
    found, which = set(), 0
    while mode(which) and which < 10000:
        found.add(mode(which))
        which += 1
    return sorted(found, key=lambda s: (s[0] * s[1], s)), mode(0xFFFFFFFF)


def main_screen():
    paths, count = ctypes.c_uint32(), ctypes.c_uint32()
    assert not user.GetDisplayConfigBufferSizes(2, ctypes.byref(paths), ctypes.byref(count))
    path = ctypes.create_string_buffer(72 * max(1, paths.value))
    mode = ctypes.create_string_buffer(64 * max(1, count.value))
    assert not user.QueryDisplayConfig(2, ctypes.byref(paths), path, ctypes.byref(count), mode, None)
    return struct.unpack_from('<8s2I', path.raw, 0)[:2]


def scale(step=None):
    adapter, number = main_screen()
    if step is not None:
        told = ctypes.create_string_buffer(struct.pack('<iI8sIi', -4, 24, adapter, number, step), 24)
        error = user.DisplayConfigSetDeviceInfo(told)
        assert not error, 'the scale is not taken: %d' % error
    asked = ctypes.create_string_buffer(struct.pack('<iI8sI3i', -3, 32, adapter, number, 0, 0, 0), 32)
    error = user.DisplayConfigGetDeviceInfo(asked)
    assert not error, 'the scale is not said: %d' % error
    return struct.unpack_from('<3i', asked.raw, 20)


percent = int(sys.argv[1])
sizes, size = modes()
wide = [x for x in sizes if x[0] >= 1920 and x[1] >= 1080][:1] or sizes[-1:]
if wide[0] != size:
    mode = Mode(size=ctypes.sizeof(Mode), fields=0x180000, width=wide[0][0], height=wide[0][1])
    print('to', wide[0], user.ChangeDisplaySettingsW(ctypes.byref(mode), 0))
    time.sleep(2)
first, now, last = scale()
scale(SCALES.index(percent) + first)
time.sleep(2)
first, now, last = scale()
print('::notice title=screen::%s of %s, %d percent, at most %d' % (modes()[1], sizes, SCALES[now - first], SCALES[last - first]))
sys.exit(SCALES[now - first] != percent)
