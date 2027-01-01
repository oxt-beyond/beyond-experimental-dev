# Copyright (C) 2026 OXT-Beyond contributors.
#
# This file is part of OXT-Beyond.
#
# OXT-Beyond is free software; you can redistribute it and/or modify it under
# the terms of the GNU General Public License v3 as published by the Free
# Software Foundation.
#
# OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
# WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
# FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
# details.
#
# You should have received a copy of the GNU General Public License
# along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.

"""Start the IDE of an extracted Linux package with plugins that open as it
starts, and check what is on the screen, and in which order it came.

  python3 tools/ci/ide_start_plugins_check.py <package folder> --out DIR
      [--seconds N] [--only NAME]...

The IDE makes its Tools palette hidden while the splash shows and puts it on
the screen at the end of its start (oxtInternal__ShowToolsAtStart in
ide/Toolset/home.livecodescript). Each start here is the real one, through
the package's launcher, on an Xvfb screen of its own under openbox with a
scratch home folder:

  none     no plugin: the menu bar and the Tools palette are there once the
           splash has gone. (A start without that last step looks like a
           repeat of an earlier one in the script, and leaves the IDE with
           no Tools palette.)
  window   a plugin with a window: that too, and the menu bar was on the
           screen before the plugin's window (bwmilby, openxtalk.org p=28031)
  hide     a plugin that hides the Tools palette as it opens, as Fourth
           World's Devolution does: it stays hidden (p=27992)
  close    one that closes it
  later    one that hides it a fifth of a second after it opened, while the
           splash still shows

The plugins are made by the package's own engine and put in the Plugins
folder of the scratch home's user folder. DIR gets, for each start, the
windows that came and went (tools/ci/startup_windows.py), a screenshot and
the engine's output. Exit status 0 when every start was as it should be. Needs Xvfb, openbox,
ImageMagick's import (for the screenshot only) and python3-xlib.
"""

import argparse
import os
import shutil
import subprocess
import sys
import tempfile
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import startup_windows  # noqa: E402

PLUGIN = 'IDEStartPluginsCheck'
# The user folder that the IDE makes in the home folder, which holds Plugins
# (oxtInternal__SetupCustomizationPath in home.livecodescript)
USER_FOLDER = 'OXT-Beyond_Experimental_extensions'
TOOLS = 'Tools'
SPLASH = 'revSplash'

# start: (the plugin's openStack or None for no plugin, whether the Tools
# palette is on the screen in the end)
STARTS = {
    'none': (None, True),
    'window': ('', True),
    'hide': ('hide stack "revTools"', False),
    'close': ('close stack "revTools"', False),
    'later': ('send "hideTools" to me in 200 milliseconds', False),
}

MAKE_PLUGIN = '''script "IDEStartPluginsCheckMake"
on startup
   local tScript, tError
   try
      put "on openStack" & return & $OXT_PLUGIN_SCRIPT & return & "end openStack" & return into tScript
      put "on hideTools" & return & "hide stack" && quote & "revTools" & quote & return & "end hideTools" after tScript
      create invisible stack "%(name)s"
      set the rect of stack "%(name)s" to 900,600,1200,800
      set the title of stack "%(name)s" to "%(name)s"
      set the cREVLoadInfo["load"] of stack "%(name)s" to "startup"
      set the cREVLoadInfo["mode"] of stack "%(name)s" to "palette"
      set the script of stack "%(name)s" to tScript
      if the result is not empty then throw the result
      set the visible of stack "%(name)s" to true
      save stack "%(name)s" as $OXT_PLUGIN_FILE
      if the result is not empty then throw the result
      write "made" & return to stdout
   catch tError
      write "failed:" && tError & return to stdout
   end try
   quit
end startup
''' % {'name': PLUGIN}


def problems(events, titles, plugin, tools):
    """What is wrong with a start: events are startup_windows.watch_x11's
    (time, sign, id, title), titles the titles at the end by window id
    (one still says the IDE's name as it comes), plugin whether there was
    one with a window, tools whether the Tools palette should be there"""
    up = []
    first = {}
    for when, sign, wid, title in (e[:4] for e in events):
        if sign == '+':
            up.append(wid)
            first.setdefault(wid, when)
        elif wid in up:
            up.remove(wid)
    named = dict((wid, titles.get(wid) or '') for wid in up)
    found = []
    if any(t == SPLASH for t in named.values()):
        found.append('the splash is still there')
    bars = [w for w, t in named.items() if t.startswith('OXT-Beyond')]
    if not bars:
        found.append('the menu bar is not there')
    there = TOOLS in named.values()
    if tools and not there:
        found.append('the Tools palette is not there')
    if there and not tools:
        found.append('the Tools palette is there, though the plugin put it away')
    if plugin:
        windows = [w for w, t in named.items() if t == PLUGIN]
        if not windows:
            found.append("the plugin's window is not there")
        elif bars and min(first[w] for w in bars) > min(first[w] for w in windows):
            found.append("the plugin's window was on the screen before the menu bar")
    return found


def window_titles(display_name):
    """The titles of the windows the window manager has now, by id"""
    from Xlib import X, display
    d = display.Display(display_name)
    root = d.screen().root
    p = root.get_full_property(d.intern_atom('_NET_CLIENT_LIST'), X.AnyPropertyType)
    titles = {}
    for wid in (list(p.value) if p is not None else []):
        try:
            w = d.create_resource_object('window', wid)
            t = w.get_full_property(d.intern_atom('_NET_WM_NAME'), d.intern_atom('UTF8_STRING'))
            value = t.value if t is not None and t.value else w.get_wm_name()
            titles[wid] = value.decode('utf-8', 'replace') if isinstance(value, bytes) else str(value or '')
        except Exception:  # a window that went meanwhile
            titles[wid] = ''
    d.close()
    return titles


def make_plugin(launcher, folder, script):
    os.makedirs(folder, exist_ok=True)
    maker = os.path.join(folder, '..', 'make-plugin.livecodescript')
    with open(maker, 'w', encoding='utf-8') as f:
        f.write(MAKE_PLUGIN)
    env = dict(os.environ, OXT_PLUGIN_SCRIPT=script,
               OXT_PLUGIN_FILE=os.path.join(folder, PLUGIN + '.oxtstack'),
               HOME=tempfile.mkdtemp(prefix='oxt-make-'))
    try:
        r = subprocess.run([launcher, '-ui', maker], env=env, stdin=subprocess.DEVNULL,
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=60)
        text = r.stdout.decode('utf-8', 'replace')
    finally:
        shutil.rmtree(env['HOME'], ignore_errors=True)
    if 'made' not in text.split():
        raise RuntimeError('the plugin could not be made: %s' % text.strip())


def start(name, package, out, seconds, number):
    """One start of the IDE: its problems, a list of texts"""
    script, tools = STARTS[name]
    launcher = os.path.join(package, 'oxt-beyond')
    folder = os.path.join(out, name)
    os.makedirs(folder, exist_ok=True)
    home = tempfile.mkdtemp(prefix='oxt-start-')
    screen = ':%d' % number
    running = []
    try:
        if script is not None:
            make_plugin(launcher, os.path.join(home, USER_FOLDER, 'Plugins'), script)
        env = dict(os.environ, DISPLAY=screen, HOME=home, XDG_CONFIG_HOME=os.path.join(home, '.config'),
                   XDG_DATA_HOME=os.path.join(home, '.local', 'share'))
        for folder_name in ('.config', os.path.join('.local', 'share')):
            os.makedirs(os.path.join(home, folder_name), exist_ok=True)
        quiet = {'stdin': subprocess.DEVNULL, 'stdout': subprocess.DEVNULL, 'stderr': subprocess.DEVNULL}
        running.append(subprocess.Popen(['Xvfb', screen, '-screen', '0', '1600x1000x24', '-nolisten', 'tcp'],
                                        **quiet))
        time.sleep(2)
        running.append(subprocess.Popen(['openbox'], env=env, **quiet))
        time.sleep(2)
        output = open(os.path.join(folder, 'ide-output.txt'), 'wb')

        def launch():
            running.append(subprocess.Popen([launcher], env=env, stdin=subprocess.DEVNULL,
                                            stdout=output, stderr=subprocess.STDOUT))
        events = startup_windows.watch_x11(screen, seconds, on_ready=launch)
        titles = window_titles(screen)
        if shutil.which('import'):
            subprocess.run(['import', '-window', 'root', os.path.join(folder, 'screen.png')], env=env, **quiet)
        found = problems(events, titles, script is not None, tools)
        if running[-1].poll() is not None:
            found.insert(0, 'the IDE ended with exit status %s' % running[-1].returncode)
        with open(os.path.join(folder, 'windows.txt'), 'w', encoding='utf-8') as f:
            for when, sign, wid, title in (e[:4] for e in events):
                f.write('%8.3f %s %#x %s\n' % (when, sign, wid, titles.get(wid) or title or '(no title)'))
        return found
    except Exception as e:
        return ['the check itself failed: %s' % e]
    finally:
        for p in reversed(running):
            p.terminate()
        for p in reversed(running):
            try:
                p.wait(10)
            except subprocess.TimeoutExpired:
                p.kill()
        shutil.rmtree(home, ignore_errors=True)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('package', help='the extracted package, with its launcher oxt-beyond')
    ap.add_argument('--out', required=True, metavar='DIR', help='where the logs and screenshots go')
    ap.add_argument('--seconds', type=int, default=45, metavar='N',
                    help='how long each start is watched (default: %(default)s)')
    ap.add_argument('--only', action='append', choices=sorted(STARTS), metavar='NAME',
                    help='only this start (may be given again)')
    args = ap.parse_args()
    out = os.path.abspath(args.out)
    os.makedirs(out, exist_ok=True)
    names = [n for n in STARTS if not args.only or n in args.only]
    free = [n for n in range(120, 200) if not os.path.exists('/tmp/.X%d-lock' % n)]
    results = {}

    def one(name, number):
        results[name] = start(name, os.path.abspath(args.package), out, args.seconds, number)
    # each on a screen of its own, so all at once
    threads = [threading.Thread(target=one, args=(n, free[i])) for i, n in enumerate(names)]
    for t in threads:
        t.start()
    for t in threads:
        t.join()
    bad = 0
    for name in names:
        print('%s  %s' % ('FAIL' if results[name] else 'ok  ', name))
        for text in results[name]:
            bad += 1
            print('      %s' % text)
            if os.environ.get('GITHUB_ACTIONS') == 'true':
                print('::error title=IDE start with plugins::%s: %s (tools/ci/ide_start_plugins_check.py)'
                      % (name, text))
        try:
            with open(os.path.join(out, name, 'windows.txt'), encoding='utf-8') as f:
                print(''.join('      ' + line for line in f), end='')
        except OSError:
            pass
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
