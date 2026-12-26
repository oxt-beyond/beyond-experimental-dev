#!/usr/bin/env python3
"""The changed printing on a hosted Mac, the fifth look (temporary).

  python3 tools/ci/look/mac_look.py seen OUT            what a run of the check has written
  python3 tools/ci/look/mac_look.py released ENGINE OUT the check with the released engine
  python3 tools/ci/look/mac_look.py more OUT NEW OLD    more tries
"""
import base64
import glob
import json
import os
import plistlib
import re
import struct
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import mac_print_check  # noqa: E402
import print_check  # noqa: E402

SCRIPT = os.path.join(HERE, 'mac-look.livecodescript')
OUT = ''
ONE, TWO, GREY, COLOUR = 'OXT check one', 'Drukarka z\u0142o', 'OXT grey', 'OXT colour'
STARTED = time.time()


def log(text=''):
    print(text, flush=True)


def title(text):
    log('\n===== %s (%d s)' % (text, time.time() - STARTED))


def sh(command, seconds=60, quiet=False):
    try:
        ran = subprocess.run(command, shell=isinstance(command, str), stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                             timeout=seconds)
        said = ran.stdout.decode('utf-8', 'replace').rstrip()
        code = ran.returncode
    except subprocess.TimeoutExpired as e:
        said, code = (e.stdout or b'').decode('utf-8', 'replace') + ' (no end in %d s)' % seconds, None
    if not quiet:
        log('$ %s%s' % (command if isinstance(command, str) else ' '.join(command), '' if code == 0 else '   -> %s' % code))
        if said:
            log(said)
    return said


def picture(path, name=None):
    """A file into the log."""
    try:
        with open(path, 'rb') as f:
            data = f.read()
        log('PICTURE %s %s' % ((name or os.path.basename(path)).replace(' ', '_'), base64.b64encode(data).decode()))
    except OSError as e:
        log('(no picture %s: %s)' % (path, e))


def screen(name):
    path = os.path.join(OUT, name + '.png')
    small = os.path.join(OUT, name + '.jpg')
    sh(['screencapture', '-x', path], 20, True)
    sh(['sips', '-s', 'format', 'jpeg', '-s', 'formatOptions', '70', '-Z', '1400', path, '--out', small], 20, True)
    picture(small)


def osascript(text, *args, seconds=60, language=None):
    return sh(['osascript'] + (['-l', language] if language else []) + ['-e', text] + [str(x) for x in args], seconds, True)


AX = '''
on run argv
  set out to ""
  tell application "System Events"
    set p to first application process whose unix id is (item 1 of argv as integer)
    repeat with w in windows of p
      set out to out & "WINDOW " & (name of w as text) & " | " & (subrole of w as text) & " | " & (size of w as text) & linefeed
      repeat with e in (entire contents of w)
        try
          set k to role of e as text
          set n to ""
          set d to ""
          set v to ""
          try
            set n to name of e as text
          end try
          try
            set d to description of e as text
          end try
          try
            set v to value of e as text
          end try
          set out to out & "  " & k & " | " & n & " | " & d & " | " & v & linefeed
        end try
      end repeat
    end repeat
  end tell
  return out
end run
'''


def key(code, flags=0):
    osascript('ObjC.import("CoreGraphics");'
              'var d = $.CGEventCreateKeyboardEvent(null, %d, true);'
              'var u = $.CGEventCreateKeyboardEvent(null, %d, false);'
              '$.CGEventSetFlags(d, %d); $.CGEventSetFlags(u, %d);'
              '$.CGEventPost(0, d); delay(0.05); $.CGEventPost(0, u);' % (code, code, flags, flags), language='JavaScript')


RETURN, ESCAPE = 36, 53


def crash_reports(since):
    for path in glob.glob(os.path.expanduser('~/Library/Logs/DiagnosticReports/*.ips')):
        if os.path.getmtime(path) < since:
            continue
        with open(path, encoding='utf-8', errors='replace') as f:
            text = f.read()
        try:
            report = json.loads(text.split('\n', 1)[1])
            images = report.get('usedImages', [])
            log('CRASH %s: %s %s' % (os.path.basename(path), report.get('exception'), report.get('termination')))
            thread = report['threads'][report.get('faultingThread', 0)]
            for frame in thread['frames'][:30]:
                image = images[frame['imageIndex']]
                log('  %-28s %s + %s   (offset %#x)' % (image.get('name'), frame.get('symbol'), frame.get('symbolLocation'),
                                                      frame['imageOffset']))
        except (ValueError, LookupError, TypeError) as e:
            log('CRASH %s (%s)\n%s' % (os.path.basename(path), e, text[:3000]))


def run(name, steps, engine, seconds=60, answers=None, script=SCRIPT, env=None):
    """Runs the engine with the steps, and prints what it logged."""
    title('run: ' + name)
    out = os.path.join(OUT, name)
    os.makedirs(out)
    with open(os.path.join(out, 'steps.txt'), 'w', encoding='utf-8') as f:
        f.write('\n'.join(steps) + '\n')
    since = time.time()
    said = open(os.path.join(out, 'said.txt'), 'wb')
    proc = subprocess.Popen([engine, script], cwd=out, stdout=said, stderr=subprocess.STDOUT,
                            env=dict(os.environ, OXT_LOOK_OUT=out, **(env or {})))
    end = since + seconds
    log_file = os.path.join(out, 'log.txt')

    def lines():
        try:
            with open(log_file, encoding='utf-8', errors='replace') as f:
                return f.read().splitlines()
        except OSError:
            return []
    for number, answer in enumerate(answers or ()):
        while time.time() < end and proc.poll() is None and len([x for x in lines() if x.startswith('OPEN ')]) <= number:
            time.sleep(0.1)
        if proc.poll() is not None or time.time() >= end:
            break
        time.sleep(2.5)
        answer(proc, '%s-%d' % (name, number + 1))
        done = time.time() + 25
        while time.time() < min(end, done) and proc.poll() is None and \
                len([x for x in lines() if x.startswith('SAID ')]) + len([x for x in lines() if x.startswith('ERROR ')]) <= number:
            time.sleep(0.1)
    while time.time() < end and proc.poll() is None:
        time.sleep(0.1)
    late = proc.poll() is None
    if late:
        screen(name + '-late')
        sh(['sample', str(proc.pid), '1', '-mayDie'], 30, True)
        text = sh('sample %d 1 2>/dev/null | sed -n 1,80p' % proc.pid, 30, True)
        log(text)
        proc.kill()
    proc.wait()
    said.close()
    for line in lines():
        if not line.startswith('WORD ') or name == 'jobs':
            log('  ' + line)
    with open(os.path.join(out, 'said.txt'), 'rb') as f:
        text = f.read().decode('utf-8', 'replace').strip()
    log('  exit status %s%s, %.1f s%s' % (proc.returncode, ' (stopped)' if late else '', time.time() - since,
                                          '; it said: ' + text[-1500:] if text else ''))
    if proc.returncode and not late:
        time.sleep(3)
        crash_reports(since)
    return out


def ipp(data):
    """What a control file of CUPS says, as (name, value)."""
    at, name, found = 8, '', []
    while at < len(data):
        tag = data[at]
        at += 1
        if tag == 3:
            break
        if tag < 0x10:
            found.append(('GROUP', tag))
            continue
        size = int.from_bytes(data[at:at + 2], 'big')
        if size:
            name = data[at + 2:at + 2 + size].decode('utf-8', 'replace')
        at += 2 + size
        size = int.from_bytes(data[at:at + 2], 'big')
        value = data[at + 2:at + 2 + size]
        at += 2 + size
        found.append((name, int.from_bytes(value, 'big', signed=True) if tag in (0x21, 0x23) else bool(value[0]) if tag == 0x22
                      else value.decode('utf-8', 'replace') if tag >= 0x40 else value.hex()))
    return found


def settings(path):
    """What the printerSettings of a script say, name by name."""
    with open(path, 'rb') as f:
        data = f.read()
    at, said = 12, {}
    while at + 8 <= len(data):
        key, size = data[at:at + 4].decode('latin-1'), struct.unpack('>I', data[at + 4:at + 8])[0]
        said[key] = data[at + 8:at + 8 + size]
        at += 8 + (size + 3) // 4 * 4
    log('SETTINGS %s: %d bytes: %s' % (os.path.basename(path), len(data), ', '.join('%s %d' % (k, len(v)) for k, v in said.items())))
    log('  NMEA %r NMEU %r' % (said.get('NMEA'), said.get('NMEU')))

    def flat(name, value):
        if isinstance(value, dict):
            for key, part in value.items():
                flat(key if key.startswith('com.apple') else name + '/' + key, part)
        elif isinstance(value, list):
            for number, part in enumerate(value):
                flat(name + '/%d' % number, part)
        elif not re.search('creator|client|modDate|stateFlag', name):
            found.append('%s=%s' % (name.replace('com.apple.print.', '').replace('ticket.itemArray/0/', ''), str(value)[:60]))
    for part in ('OSXS', 'OSXP'):
        found = []
        try:
            flat('', plistlib.loads(said[part]))
        except (KeyError, ValueError) as e:
            found.append(repr(e))
        log('  %s: %s' % (part, '; '.join(found)))


def click(x, y):
    osascript('ObjC.import("CoreGraphics");'
              'var p = $.CGPointMake(%f, %f);'
              '["5", "1", "2"].forEach(function(t) {'
              ' var e = $.CGEventCreateMouseEvent(null, Number(t), p, 0); $.CGEventPost(0, e); delay(0.12); });' % (x, y),
              language='JavaScript')


def typed(text):
    osascript('on run argv\ntell application "System Events" to keystroke (item 1 of argv)\nend run', text)


def window_of(proc):
    """The place of the dialog on the screen: left, top, width, height."""
    said = osascript('on run argv\ntell application "System Events"\nset p to first application process whose unix id is '
                     '(item 1 of argv as integer)\nset w to first window of p whose subrole is "AXDialog"\n'
                     'set {x, y} to position of w\nset {a, b} to size of w\nreturn (x as text) & " " & y & " " & a & " " & b & " " & '
                     '(name of w)\nend tell\nend run', proc.pid)
    log('  the dialog: ' + said)
    return [float(x) for x in re.findall(r'-?\d+', said)[:4]]


TAB = 48


def front(proc):
    osascript('on run argv\ntell application "System Events" to set frontmost of (first application process '
              'whose unix id is (item 1 of argv as integer)) to true\nend run', proc.pid)
    time.sleep(0.5)


def do(*steps, deep=False):
    """An answer to a dialog: each step a key's number, a text to type, or a place to click in it."""
    def answer(proc, name):
        front(proc)
        screen(name)
        try:
            left, top, _, _ = window_of(proc)
        except ValueError:
            left = top = 0
        if deep:
            log(osascript(AX, proc.pid, seconds=60))
        for step in steps:
            if isinstance(step, tuple):
                click(left + step[0], top + step[1])
            elif isinstance(step, str):
                typed(step)
            else:
                if step in (RETURN, ESCAPE) and len(steps) > 1:
                    time.sleep(0.4)
                    screen(name + '-filled')
                key(step)
            time.sleep(0.3)
    return answer


def seen(out):
    """What a run of the check has written into its folder."""
    for folder in ('before', 'printed'):
        path = os.path.join(out, folder)
        if not os.path.isdir(path):
            log('no folder %s' % folder)
            continue
        title(folder)
        sh(['ls', '-l', path])
        for name in ('log.txt', 'engine-output.txt'):
            try:
                with open(os.path.join(path, name), encoding='utf-8', errors='replace') as f:
                    lines = [x for x in f.read().splitlines() if not x.startswith('WORD')]
                log('--- %s\n%s' % (name, '\n'.join(lines)))
            except OSError as e:
                log(str(e))
        for name in sorted(glob.glob(os.path.join(path, 'printed *.txt'))):
            with open(name, encoding='utf-8', errors='replace') as f:
                text = f.read()
            said = re.findall(r'^\s+([\w.-]+) \([^)]*\) = (.*)$', text, re.MULTILINE)
            log('--- %s: %s' % (os.path.basename(name), '; '.join('%s=%s' % x for x in said if not re.search(
                'uri|time|charset|language|job-id|uuid|host|k-octets|user', x[0]))[:1500]))
        for name in sorted(glob.glob(os.path.join(path, '*.pdf'))):
            with open(name, 'rb') as f:
                data = f.read()
            try:
                said, pages = print_check.read_pages(data)
                log('--- %s: %d bytes, title %r, pages %s' % (os.path.basename(name), len(data), said, [
                    (x['paper'], len(x['letters']), len(x['boxes'])) for x in pages]))
            except Exception as e:
                log('--- %s: %d bytes: %r %r' % (os.path.basename(name), len(data), e, data[:60]))


def released(engine, out):
    """The check with an engine that never ends when pages apart are to be printed."""
    mac_print_check.JOBS = tuple(x for x in mac_print_check.JOBS if x['name'] != 'pages apart')
    return mac_print_check.main(['--engine', engine, '--out', out])


def told(folder, *names):
    """What the jobs in the queues are told."""
    os.makedirs(folder, exist_ok=True)
    for said, data in mac_print_check.queued(folder):
        log('  JOB %s: %s; %d bytes' % (said.get('job-name'), '; '.join('%s=%s' % (x, said.get(x)) for x in (
            'copies', 'collate', 'sides', 'media', 'ColorModel', 'print-color-mode', 'orientation-requested', 'printer-uri',
            'job-printer-uri')), len(data)))


def answer(printer):
    return 'reset printing; set the printerName to "%s"; answer printer' % printer


def more(out, new, old):
    global OUT
    OUT = out
    os.makedirs(out)
    try:
        mac_print_check.add_printers()
        title('settings of one engine in the other')
        setup = ('reset printing; set the printerName to "%s"; set the printCopies to 3; set the printPaperSize to 595,842; '
                 'set the printPaperOrientation to "landscape"; set the printDuplex to "long edge"; set the printColors to false; '
                 'set the printRanges to "2-3"; set the printMargins to 40,50,60,70; saveSettingsAs "%s"')
        paths = {}
        for name, engine in (('old', old), ('new', new)):
            folder = run('saved-' + name, ['SAY|saved|' + setup % (ONE, name)], engine)
            paths[name] = os.path.join(folder, name + '.settings')
            settings(paths[name])
        read = 'reset printing; set the printerSettings to URL "binfile:%s"'
        for name, engine, other in (('new-reads-old', new, 'old'), ('new-reads-new', new, 'new'), ('old-reads-new', old, 'new'),
                                    ('old-reads-old', old, 'old')):
            run(name, ['SAY|read|' + read % paths[other]], engine)

        title('colours off, and on again, in one run')
        for name, engine in (('new', new), ('old', old)):
            run('colours-' + name, [
                'JOB|%s off|reset printing; set the printerName to "%s"; set the printColors to false|printCards 1, 1' % (name, TWO),
                'JOB|%s on|set the printColors to true|printCards 1, 1' % name,
                'JOB|%s landscape|set the printPaperOrientation to "landscape"; set the printPaperSize to 842,1191|printCards 1, 1' % name],
                engine)
        told(os.path.join(out, 'told-1'))
        sh('sudo cancel -a -x OXT_Two')

        title('Print in Color, switched off and on in the dialog')
        run('switch', ['DIALOG|off|' + answer(ONE), 'DIALOG|on again|answer printer', 'DIALOG|off once more|answer printer',
                       'JOB|after it|get empty|printCards 1, 1'],
            new, 90, [do((471, 287), RETURN), do((471, 287), RETURN), do((471, 287), RETURN)])

        title('printers of the network')
        servers = []
        for number, (queue, name, speed) in enumerate((('OXT_Grey', GREY, '10,0'), ('OXT_Colour', COLOUR, '10,10'))):
            folder = os.path.join(out, queue)
            os.makedirs(folder)
            servers.append(subprocess.Popen(
                ['ippeveprinter', '-v', '-k', '-d', folder, '-f', 'application/pdf', '-2', '-s', speed, '-p', str(8631 + number), '-r', 'off', name],
                stdout=open(os.path.join(out, queue + '.txt'), 'wb'), stderr=subprocess.STDOUT))
        time.sleep(3)
        for number, queue in enumerate(('OXT_Grey', 'OXT_Colour')):
            sh(['sudo', 'lpadmin', '-p', queue, '-D', (GREY, COLOUR)[number], '-E', '-v', 'ipp://localhost:%d/ipp/print' % (8631 + number),
                '-m', 'everywhere'])
            sh('lpoptions -p %s -l' % queue)
        for name, printer in (('grey', GREY), ('colour', COLOUR)):
            run('network-' + name, [
                'DIALOG|plain|' + answer(printer),
                'DIALOG|colours off|reset printing; set the printerName to "%s"; set the printColors to false; answer printer' % printer,
                'JOB|%s without colours|get empty|printCards 1, 1' % name,
                'JOB|%s with colours|set the printColors to true|printCards 1, 1' % name], new, 90, [do(RETURN), do(RETURN)])
        time.sleep(6)
        for queue in ('OXT_Grey', 'OXT_Colour'):
            sh('ls -l "%s"' % os.path.join(out, queue))
            sh('grep -E -i "color|job-name|create-job|print-job" "%s" | sort | uniq -c | head -40' % os.path.join(out, queue + '.txt'))
        for server in servers:
            server.terminate()
        for queue in ('OXT_Grey', 'OXT_Colour'):
            sh(['sudo', 'lpadmin', '-x', queue])

        title('preview')
        for name, engine in (('old', old), ('new', new)):
            run('preview-' + name, ['JOB|%s preview|reset printing; set the printerName to "%s"; set the printerOutput to "preview"|'
                                    'printCards 1, 2' % (name, ONE),
                                    'JOB|%s preview without a page|reset printing; set the printerName to "%s"; '
                                    'set the printerOutput to "preview"|get empty' % (name, ONE)], engine)
            time.sleep(6)
            log(osascript('tell application "System Events" to return name of windows of (application processes whose name is "Preview")'))
            screen('preview-' + name)
            sh('killall Preview')
            time.sleep(1)
    finally:
        mac_print_check.remove_printers()


if __name__ == '__main__':
    sys.stdout.reconfigure(encoding='utf-8', errors='replace')
    what, args = sys.argv[1], [os.path.abspath(x) for x in sys.argv[2:]]
    sys.exit({'seen': seen, 'released': released, 'more': more}[what](*args) or 0)
