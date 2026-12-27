# look_spelling.py INSTALL NAME: someone writes into a page of the browser widget and of revBrowser, on Windows;
# a picture of the screen goes into the log
import base64
import ctypes
import io
import os
import sys
import tempfile
import time

sys.path[:0] = ['tools/ci', 'tools/oxt']
import browser_calls_check as c  # noqa: E402
import media_check  # noqa: E402
import package  # noqa: E402
from PIL import ImageGrab  # noqa: E402

user32 = ctypes.windll.user32


def click(x, y):
    user32.SetCursorPos(x, y)
    time.sleep(0.3)
    user32.mouse_event(2, 0, 0, 0, 0)
    time.sleep(0.1)
    user32.mouse_event(4, 0, 0, 0, 0)
    time.sleep(0.7)


def write(text):
    for character in text:
        key = user32.VkKeyScanW(ord(character))
        if key & 0x100:
            user32.keybd_event(0x10, 0, 0, 0)
        user32.keybd_event(key & 0xff, 0, 0, 0)
        user32.keybd_event(key & 0xff, 0, 2, 0)
        if key & 0x100:
            user32.keybd_event(0x10, 0, 2, 0)
        time.sleep(0.05)


work = tempfile.mkdtemp()
engine, revbrowser = media_check.stage_runtime(sys.argv[1], package.PLATFORMS['win-x86_64'], work)
site = os.path.join(work, 'site')
os.makedirs(site)
with open(os.path.join(site, 'index.html'), 'w') as f:
    f.write('<!DOCTYPE html><html lang="en"><body style="margin:0"><textarea lang="en" style="position:absolute;'
            'left:10px;top:10px;width:380px;height:100px;font-size:20px"></textarea></body></html>')
server, port = media_check.serve(site)
env = dict(os.environ, OXT_CALLS_URL='http://127.0.0.1:%d/index.html' % port,
           OXT_CALLS_EXTENSIONS=os.path.join(sys.argv[1], 'Extensions').replace('\\', '/'),
           OXT_CALLS_REVBROWSER=revbrowser.replace('\\', '/'))
programs = [c.Program('SpellWidget', 'widget', (100, 100, 520, 300), True, 'widget'),
            c.Program('SpellRev', 'revbrowser', (100, 400, 520, 600), True, 'revbrowser')]
for p in programs:
    p.begin(engine, work, env)
    print(sys.argv[2], p.name, 'page there:', p.shows('/index.html', 40), p.lines())
time.sleep(3)
for p in programs:
    click(p.rect[0] + 100, p.rect[1] + 50)
    write('I have a mispeled wrd here ')
    time.sleep(2)
time.sleep(6)
picture = ImageGrab.grab((80, 60, 560, 640))
data = io.BytesIO()
picture.save(data, 'PNG')
print('PICTURE spelling-%s.png %s' % (sys.argv[2], base64.b64encode(data.getvalue()).decode()))
for p in programs:
    print(p.name, 'quit by itself:', p.end())
