"""The pictures of pictures.livecodescript with an engine, as lines of the log."""
import base64
import os
import subprocess
import sys
import time

engine, out = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
sys.stdout.reconfigure(encoding='utf-8', errors='replace')
os.makedirs(out, exist_ok=True)
script = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'pictures.livecodescript')
try:
    subprocess.run([engine, script.replace('\\', '/')], env=dict(os.environ, LOOK_OUT=out.replace('\\', '/')), timeout=100)
except subprocess.TimeoutExpired:
    print('it did not end')
time.sleep(8)
name = os.path.basename(out)
for file in sorted(os.listdir(out)):
    with open(os.path.join(out, file), 'rb') as f:
        data = f.read()
    print('%s/%s: %d bytes' % (name, file, len(data)))
    if file.endswith('.txt'):
        print(data.decode('utf-8', 'replace'))
        continue
    text = base64.b64encode(data).decode()
    for i in range(0, len(text), 8000):
        print('FILE %s/%s %d %s' % (name, file, i // 8000, text[i:i + 8000]))
