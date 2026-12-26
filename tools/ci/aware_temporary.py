"""For a trial only: gives a program the manifest of the IDE's engine
(engine/src/engine.manifest), with which it draws in the screen's pixels."""
import ctypes
import os
import shutil
from ctypes import wintypes as w

HERE = os.path.dirname(os.path.abspath(__file__))


def aware(program):
    text = open(os.path.join(HERE, '..', '..', 'engine', 'src', 'engine.manifest'), 'rb').read()
    k = ctypes.WinDLL('kernel32', use_last_error=True)
    k.BeginUpdateResourceW.argtypes, k.BeginUpdateResourceW.restype = [w.LPCWSTR, w.BOOL], w.HANDLE
    k.UpdateResourceW.argtypes = [w.HANDLE, ctypes.c_void_p, ctypes.c_void_p, w.WORD, ctypes.c_char_p, w.DWORD]
    k.EndUpdateResourceW.argtypes = [w.HANDLE, w.BOOL]
    h = k.BeginUpdateResourceW(program, False)
    assert h, ctypes.get_last_error()
    # RT_MANIFEST, the program's own, in US English
    assert k.UpdateResourceW(h, 24, 1, 0x409, text, len(text)), ctypes.get_last_error()
    assert k.EndUpdateResourceW(h, False), ctypes.get_last_error()


def aware_copy(program, name):
    to = os.path.join(os.path.dirname(program), name)
    shutil.copy2(program, to)
    aware(to)
    return to
