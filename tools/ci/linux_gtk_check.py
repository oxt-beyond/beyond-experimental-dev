#!/usr/bin/env python3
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

"""Check on Linux which GTK an engine runs with, and what comes of it.

  python3 tools/ci/linux_gtk_check.py --engine FILE [--gtk 2|3] [--log FILE]

The engine is linked to no GTK: it loads one as it opens the screen, GTK 2 or,
in the GTK 3 build (BUILDING.md, "The GTK 3 build"), GTK 3. A standalone
engine shows a window with a control of each kind that the desktop's theme
draws (tools/ci/linux-gtk-check.livecodescript) on an Xvfb screen of its own,
in a session without a D-Bus bus, and then

  * the libraries in its memory are those of the GTK it is built for (--gtk;
    what the engine's file names when it is left out), and none are the
    other's: a process with both ends in GTK's own fatal error;
  * GTK, GDK and GLib wrote no warning to its stderr;
  * no session bus was started for it: GTK 3 starts one for the desktop's
    accessibility service, and Chromium then found a keyring, whose window
    for a new password held up the browser's pages;
  * the programs it starts are given the variables that it was given itself;
  * it quits with exit status 0.

Needs Xvfb, and dbus-launch (Debian's and Ubuntu's dbus-x11) for the bus: a
machine without it can start none. Exit status 0 when every check passed, 1
otherwise.
"""

import argparse
import glob
import os
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..', 'oxt'))
from grab_menu_check import read_lines, start_xvfb, wait_for  # noqa: E402
import package  # noqa: E402

SCRIPT = os.path.join(HERE, 'linux-gtk-check.livecodescript')
CONTROLS = 10
# What only one GTK's process has
LIBRARIES = {2: ('libgtk-x11-2.0.so', 'libgdk-x11-2.0.so'), 3: ('libgtk-3.so', 'libgdk-3.so')}
# What every version of the engine has had GTK 2 say, as it draws a spin box
KNOWN = ('GtkSpinButton: setting an adjustment with non-zero page size is deprecated',)
# The variables that the shell sets which runs a command
SHELLS_OWN = ('_', 'PWD', 'OLDPWD', 'SHLVL')


def log(msg=''):
    print(msg, flush=True)


def loaded_libraries(maps):
    """The names of the files in a /proc/PID/maps."""
    return set(os.path.basename(line.split(None, 5)[5]) for line in maps.splitlines()
               if len(line.split(None, 5)) == 6 and '/' in line)


def library_checks(names, gtk):
    """The checks of the files in the engine's memory, as (ok, what, detail)."""
    results = []
    for soname in LIBRARIES[gtk]:
        results.append((any(n.startswith(soname) for n in names), 'the engine has %s' % soname, 'it is not loaded'))
    other = sorted(n for n in names if n.startswith(LIBRARIES[5 - gtk]))
    results.append((not other, 'and nothing of GTK %d' % (5 - gtk), ', '.join(other)))
    return results


def warnings(text):
    """The lines of GTK's libraries in what the engine wrote to stderr."""
    return [line for line in text.splitlines() if re.search(r'\b(WARNING|CRITICAL|ERROR) \*\*', line)
            and not any(known in line for known in KNOWN)]


def environment_check(given, lines):
    """The check of the ENV lines against the variables the engine was given."""
    seen = dict(line[4:].split('=', 1) for line in lines if line.startswith('ENV ') and '=' in line)
    changed = ['%s was %s, and is %s' % (name, given.get(name, '(not there)'), seen.get(name, '(not there)'))
               for name in sorted(set(given) | set(seen))
               if name not in SHELLS_OWN and given.get(name) != seen.get(name)]
    return (bool(seen) and not changed, 'the programs it starts have its environment', '; '.join(changed) or 'no ENV lines')


def stop_bus(files):
    """Stops the session buses that were started for the check."""
    for path in files:
        with open(path) as f:
            m = re.search(r'^DBUS_SESSION_BUS_PID=(\d+)$', f.read(), re.M)
        if m:
            try:
                os.kill(int(m.group(1)), signal.SIGTERM)
            except OSError:
                pass


def run(engine, gtk):
    work = tempfile.mkdtemp(prefix='oxt-linux-gtk-')
    procs = []
    results = []
    try:
        xvfb, display = start_xvfb()
        procs.append(xvfb)
        lines_file = os.path.join(work, 'lines.txt')
        home = os.path.join(work, 'home')
        runtime = os.path.join(work, 'runtime')
        os.makedirs(home)
        os.makedirs(runtime, 0o700)
        # (not the variables this was started with: they may say where there
        # is a bus, and what differs is printed)
        env = dict((name, os.environ[name]) for name in ('PATH', 'LD_LIBRARY_PATH') if name in os.environ)
        env.update(DISPLAY=display, HOME=home, XDG_RUNTIME_DIR=runtime, LANG='C.UTF-8', OXT_GTK_CHECK_LOG=lines_file)
        with open(os.path.join(work, 'stderr.txt'), 'wb') as err:
            proc = subprocess.Popen([engine, SCRIPT], env=env, cwd=work, stdout=subprocess.DEVNULL, stderr=err)
        procs.insert(0, proc)
        ready = wait_for(lines_file, 'READY', proc)
        lines = read_lines(lines_file)
        results.append((ready and 'CONTROLS %d' % CONTROLS in lines, 'the engine showed its window',
                        'its lines were %s (exit code %s)' % (lines[:3], proc.poll())))
        if ready:
            with open('/proc/%d/maps' % proc.pid) as f:
                results.extend(library_checks(loaded_libraries(f.read()), gtk))
            results.append(environment_check(env, lines))
            with open(lines_file + '.quit', 'w'):
                pass
            end = time.time() + 15
            while time.time() < end and proc.poll() is None:
                time.sleep(0.05)
            results.append((proc.poll() == 0, 'it quits', 'exit code %s' % proc.poll()))
        with open(os.path.join(work, 'stderr.txt'), encoding='utf-8', errors='replace') as f:
            said = warnings(f.read())
        results.append((not said, 'GTK wrote no warnings', ' | '.join(said)[:2000]))
        # dbus-launch writes one of these for each bus it starts for a display
        buses = glob.glob(os.path.join(home, '.dbus', 'session-bus', '*'))
        results.append((not buses, 'no session bus was started', ', '.join(map(os.path.basename, buses))))
        stop_bus(buses)
    except RuntimeError as e:
        results.append((False, 'the run', str(e)))
    finally:
        for proc in procs:
            if proc.poll() is None:
                proc.kill()
                proc.wait()
        shutil.rmtree(work, ignore_errors=True)
    return results


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--engine', required=True, help='the standalone engine to run')
    ap.add_argument('--gtk', type=int, choices=(2, 3), help='the GTK it must run with (default: what its file names)')
    ap.add_argument('--log', help='write the results to this file too')
    args = ap.parse_args(argv)

    if not sys.platform.startswith('linux'):
        log('The GTK check is for Linux only')
        return 0
    if shutil.which('Xvfb') is None:
        log('FAIL missing: Xvfb')
        return 1
    engine = os.path.abspath(args.engine)
    gtk = args.gtk or package.linux_engine_gtk(engine)
    results = run(engine, gtk)
    lines = ['GTK %d%s' % (gtk, '' if shutil.which('dbus-launch') else
                           ' (there is no dbus-launch here, so nothing could have started a session bus)')]
    lines += ['%s %s%s' % ('PASS' if ok else 'FAIL', what, (': ' + detail) if detail and not ok else '')
              for ok, what, detail in results]
    failed = [r for r in results if not r[0]]
    lines.append('%d of %d checks passed' % (len(results) - len(failed), len(results)))
    text = '\n'.join(lines)
    log(text)
    if args.log:
        os.makedirs(os.path.dirname(os.path.abspath(args.log)), exist_ok=True)
        with open(args.log, 'w', encoding='utf-8') as f:
            f.write(text + '\n')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
