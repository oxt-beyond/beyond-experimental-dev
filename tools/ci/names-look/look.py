"""look.py --out DIR (--app APP | --engine ENGINE [--libs DIR]): runs
look.livecodescript as the engine's first stack and takes the screen."""
import argparse, glob, os, shutil, subprocess, sys, time
HERE = os.path.dirname(os.path.abspath(__file__))
ap = argparse.ArgumentParser()
ap.add_argument('--out', required=True); ap.add_argument('--app'); ap.add_argument('--engine')
ap.add_argument('--dev', action='store_true'); ap.add_argument('--libs'); ap.add_argument('--gtkrc'); ap.add_argument('--script', default='look.livecodescript'); ap.add_argument('--dialogs', default=''); ap.add_argument('--tools', default='/home/user/beyond-experimental-dev/tools/ci')
a = ap.parse_args()
sys.path.insert(0, a.tools)
out = os.path.abspath(a.out)
shutil.rmtree(out, ignore_errors=True); os.makedirs(out)
script = os.path.join(HERE, a.script)
env = dict(os.environ, LOOK_OUT=out, LOOK_DIALOGS=os.path.abspath(a.dialogs) if a.dialogs else '')
xvfb = None
if a.app:
    import visual_effect_check as vec
    tools = os.path.join(out, 'tools'); os.makedirs(tools)
    shutil.copyfile(script, os.path.join(tools, 'Startup.rev'))
    env['REV_TOOLS_PATH'] = tools
    command, cwd = [vec.app_engine(a.app)], tools
else:
    import drawing_diff as dd
    xvfb, display = dd.start_xvfb()
    env.update(DISPLAY=display, HOME=out); env.pop('WAYLAND_DISPLAY', None)
    if a.libs: env['LD_LIBRARY_PATH'] = a.libs
    if a.gtkrc: env['GTK2_RC_FILES'] = a.gtkrc
    command, cwd = [os.path.abspath(a.engine), script], out
    if a.dev:
        tools = os.path.join(out, 'tools'); os.makedirs(tools)
        shutil.copyfile(script, os.path.join(tools, 'Startup.rev'))
        env['REV_TOOLS_PATH'] = tools
        command, cwd = [os.path.abspath(a.engine)], tools
log = os.path.join(out, 'log.txt')
read = lambda: open(log, encoding='utf8', errors='replace').read() if os.path.exists(log) else ''
with open(os.path.join(out, 'engine-output.txt'), 'wb') as f:
    p = subprocess.Popen(command, cwd=cwd, env=env, stdout=f, stderr=subprocess.STDOUT)
    shot, start = False, time.time()
    taken = set()
    try:
        while time.time() - start < 90 and p.poll() is None:
            for line in read().splitlines():
                parts = line.split()
                if len(parts) == 3 and parts[0] == 'SCREEN' and parts[1] not in taken:
                    taken.add(parts[1])
                    x, y, r, b = [int(float(v)) for v in parts[2].split(',')]
                    if a.app:
                        vec.screencapture((x - 12, y - 40, r - x + 24, b - y + 52), os.path.join(out, 'screen-%s.png' % parts[1]))
                    else:
                        subprocess.run(['import', '-window', 'root', '-crop', '%dx%d+%d+%d' % (r - x + 24, b - y + 24, x - 12, y - 12), os.path.join(out, 'screen-%s.png' % parts[1])], env=env)
                    open(os.path.join(out, 'go-' + parts[1]), 'w').close()
            if 'SCREEN' in read().splitlines() and not shot:
                shot = True
                if a.app:
                    vec.screencapture((20, 40, 1040, 320), os.path.join(out, 'screen.png'))
                else:
                    subprocess.run(['import', '-window', 'root', os.path.join(out, 'screen.png')], env=env)
                open(os.path.join(out, 'go'), 'w').close()
            time.sleep(0.2)
        print('engine:', p.poll() if p.poll() is not None else 'still running after 90 s')
    finally:
        if p.poll() is None: p.kill(); p.wait()
        if xvfb: xvfb.kill(); xvfb.wait()
print(read())
print(open(os.path.join(out, 'engine-output.txt'), 'rb').read(1500).decode('utf8', 'replace'))
if a.app:
    for path in sorted(glob.glob(os.path.join(out, '*.png'))):
        vec.print_image('%s/%s' % (os.path.basename(out), os.path.basename(path)), path)
