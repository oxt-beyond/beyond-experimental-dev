#!/usr/bin/env python3
"""What the released engine prints on a hosted Mac, the second look (temporary).

  python3 tools/ci/look/mac_look.py ENGINE OUT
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
import drawing_diff  # noqa: E402

ENGINE, OUT = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
SCRIPT = os.path.join(HERE, 'mac-look.livecodescript')
PAGES = os.path.join(OUT, 'pages')
PPD = ('/System/Library/Frameworks/ApplicationServices.framework/Versions/A/Frameworks/PrintCore.framework/'
       'Versions/A/Resources/Generic.ppd')
ONE, TWO, THREE = 'OXT check one', 'Drukarka z\u0142o', 'OXT check three'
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


def run(name, steps, seconds=60, answers=None, script=SCRIPT, env=None):
    """Runs the engine with the steps, and prints what it logged."""
    title('run: ' + name)
    out = os.path.join(OUT, name)
    os.makedirs(out)
    with open(os.path.join(out, 'steps.txt'), 'w', encoding='utf-8') as f:
        f.write('\n'.join(steps) + '\n')
    since = time.time()
    said = open(os.path.join(out, 'said.txt'), 'wb')
    proc = subprocess.Popen([ENGINE, script], cwd=out, stdout=said, stderr=subprocess.STDOUT,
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


SEEN = set()


def spool():
    """The jobs that came to the printers since the last call."""
    time.sleep(2)
    listed = sh('sudo ls /var/spool/cups', quiet=True).split()
    for number in sorted(x[1:] for x in listed if re.match(r'c\d+$', x) and x not in SEEN):
        SEEN.add('c' + number)
        data = subprocess.run(['sudo', 'cat', '/var/spool/cups/c' + number], stdout=subprocess.PIPE).stdout
        says = [(k, v) for k, v in ipp(data) if k not in ('GROUP', 'attributes-charset', 'attributes-natural-language')]
        log('JOB %s: %s' % (number, '; '.join('%s=%s' % x for x in says)[:3500]))
        for part in [x for x in listed if x.startswith('d%s-' % number)]:
            path = os.path.join(OUT, 'spool-' + part)
            with open(path, 'wb') as f:
                f.write(subprocess.run(['sudo', 'cat', '/var/spool/cups/' + part], stdout=subprocess.PIPE).stdout)
            with open(path, 'rb') as f:
                log('  %s: %d bytes, %r' % (part, os.path.getsize(path), f.read(60)))
            sh([PAGES, 'brief', path], quiet=False)


def file_job(name, sets='', prints='printCards 1, 1'):
    out = 'set the printerOutput to "file:" & $OXT_LOOK_OUT & "/%s.pdf"' % name
    return 'JOB|%s|%s|%s' % (name, '; '.join(x for x in ('reset printing', out, sets) if x), prints)


def device_job(name, sets='', prints='printCards 1, 1'):
    return 'JOB|%s|%s|%s' % (name, '; '.join(x for x in ('reset printing', 'set the printerName to "%s"' % ONE, sets) if x),
                             prints)


def pdfs(out, how='brief'):
    found = sorted(glob.glob(os.path.join(out, '*.pdf')))
    if found:
        sh([PAGES, how] + found)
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


FLAT = {}


def flat(name, value, found):
    if isinstance(value, dict):
        for key, part in value.items():
            flat(key if key.startswith('com.apple') else name + '/' + key, part, found)
    elif isinstance(value, list):
        for number, part in enumerate(value):
            flat(name + '/%d' % number, part, found)
    elif not re.search('creator|client|modDate|stateFlag', name):
        found[name.replace('com.apple.print.', '').replace('ticket.itemArray/0/', '')] = str(value)[:60]
    return found


def panel(probe, name, presets, *keys):
    """The dialog by itself, with some things set before it: a picture, and what is different after it."""
    title('panel: %s %s' % (name, presets))
    xml = os.path.join(OUT, name + '.xml')
    said = open(os.path.join(OUT, name + '.txt'), 'wb')
    proc = subprocess.Popen([probe, 'panel', ONE] + presets + ['out=' + xml], stdout=said, stderr=subprocess.STDOUT)

    def text():
        with open(os.path.join(OUT, name + '.txt'), 'rb') as f:
            return f.read().decode('utf-8', 'replace')
    end = time.time() + 15
    while time.time() < end and proc.poll() is None and 'WINDOW' not in text():
        time.sleep(0.1)
    front(proc)
    screen('panel-' + name)
    at = [int(x) for x in (re.findall(r'^WINDOW (-?\d+) (-?\d+)', text(), re.M) or [(0, 0)])[0]]
    for step in keys:
        if isinstance(step, tuple):
            click(at[0] + step[0], at[1] + step[1])
            time.sleep(0.6)
            screen('panel-%s-clicked' % name)
        elif isinstance(step, str):
            typed(step)
        else:
            key(step)
        time.sleep(0.3)
    try:
        proc.wait(12)
    except subprocess.TimeoutExpired:
        screen('panel-%s-late' % name)
        proc.kill()
        proc.wait()
    said.close()
    log(text())
    log('  GOT ' + name)
    try:
        with open(xml, 'rb') as f:
            FLAT[name] = flat('', plistlib.loads(f.read()), {})
    except (OSError, ValueError) as e:
        log('no settings: %r' % e)
        return
    plain = FLAT.get('plain', {})
    for k in sorted(set(FLAT[name]) | set(plain)):
        if FLAT[name].get(k) != plain.get(k):
            log('  DIFFERENT %s: %s, plain %s' % (k, FLAT[name].get(k), plain.get(k)))
    if name == 'plain':
        log('  PLAIN ' + '; '.join('%s=%s' % x for x in sorted(plain.items())))


def main():
    os.makedirs(OUT, exist_ok=True)
    sh(['clang++', '-std=c++17', '-fobjc-arc', '-Wall', '-Wno-deprecated-declarations', os.path.join(HERE, 'pages.mm'), '-o', PAGES,
        '-framework', 'Cocoa', '-framework', 'Quartz'], 120)
    probe = os.path.join(OUT, 'pm_probe')
    sh(['clang++', '-std=c++17', '-fobjc-arc', '-Wall', '-Wno-deprecated-declarations', os.path.join(HERE, 'pm_probe.mm'), '-o', probe,
        '-framework', 'Cocoa', '-framework', 'Quartz'], 120)
    title('without a printer')
    sh([probe, 'destinations', 'none'], 30)
    title('printers')
    sh(['sudo', 'lpadmin', '-p', 'OXT_One', '-D', ONE, '-E', '-v', 'socket://127.0.0.1:9', '-P', PPD])
    sh('sudo lpadmin -d OXT_One -p OXT_One -o OptionDuplex=True; sudo lpadmin -d OXT_One; lpoptions -p OXT_One -l | grep -i duplex; lpstat -p -d -v')
    title('one destination after the other')
    sh([probe, 'destinations', ONE], 30)
    panel(probe, 'plain', [], RETURN)
    panel(probe, 'range with options', ['options', 'range=2-3', 'first=2-3'], RETURN)
    panel(probe, 'duplex', ['duplex'], RETURN)
    panel(probe, 'duplex key', ['duplex', 'key=Duplex:DuplexNoTumble'], RETURN)

    title('dialogs of the engine')
    ask = os.path.join(OUT, 'job.test')
    with open(ask, 'w') as f:
        f.write('{\n NAME "job"\n OPERATION Get-Job-Attributes\n GROUP operation-attributes-tag\n ATTR charset attributes-charset utf-8\n'
                ' ATTR naturalLanguage attributes-natural-language en\n ATTR uri job-uri $uri\n ATTR name requesting-user-name $user\n}\n')
    everything = 'printCards 1, 4'
    set_first = ('reset printing; set the printerName to "%s"; set the printPaperSize to 595,842; '
                 'set the printPaperOrientation to "landscape"; set the printCopies to 3; set the printRanges to "2-3"; '
                 'set the printDuplex to "long edge"; set the printColors to false; ' % ONE)
    stop, go = 'get shell("sudo cupsdisable OXT_One")', 'get shell("sudo cupsenable OXT_One")'
    file = 'set the printerOutput to "file:" & $OXT_LOOK_OUT & "/%s.pdf"'
    out = run('dialogs', [
        'SAY|stop|reset printing; ' + stop,
        'JOB|into a file|%s|printCards 1, 1' % (file % 'into a file'),
        'JOB|then to the printer|set the printerOutput to "device"|printCards 2, 3',
        'SAY|go on|get shell("ls -la " & $OXT_LOOK_OUT & "; lpstat -o; cancel -a"); ' + go,
        'DIALOG|pages 2 to 4|reset printing; answer printer; saveSettingsAs "pages 2 to 4"',
        'JOB|after pages 2 to 4, to the printer|%s; set the printerOutput to "device"|%s' % (stop, everything),
        'SAY|go on|get shell("lpstat -o; cancel -a"); ' + go,
        'DIALOG|print dialog, set before|' + set_first + 'answer printer; saveSettingsAs "set before"',
        'DIALOG|page setup|' + set_first + 'answer page setup; saveSettingsAs "page setup"',
        'DIALOG|page setup cancelled|' + set_first + 'answer page setup; saveSettingsAs "page setup cancelled"',
        'DIALOG|page setup, half as large|reset printing; answer page setup; saveSettingsAs "half as large"'], 100,
        [do(TAB, '2', TAB, '4', RETURN), do(RETURN), do((616.4, 241)), do(ESCAPE), do('50', (616.4, 241))])
    for path in sorted(glob.glob(os.path.join(out, '*.settings'))):
        if 'pages' not in path:
            settings(path)
    pdfs(out)
    for number in range(1, 9):
        said = sh(['ipptool', '-tv', 'ipp://localhost/jobs/%d' % number, ask], 20, True)
        lines = [x.strip() for x in said.splitlines() if re.search('job-name|page-ranges|job-state |sides|copies|ColorModel|print-color|job-media-sheets', x)]
        log('JOB %d: %s' % (number, '; '.join(lines) or said[-300:]))
    title('the end')
    sh('cancel -a -x; sudo lpadmin -x OXT_One; lpstat -p')
    return 0


if __name__ == '__main__':
    sys.exit(main())
