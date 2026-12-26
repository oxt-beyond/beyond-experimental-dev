#!/usr/bin/env python3
"""What the released engine prints on a hosted Mac (temporary).

  python3 tools/ci/look/mac_look.py ENGINE OUT
"""
import base64
import glob
import json
import os
import re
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


def main():
    os.makedirs(OUT, exist_ok=True)
    title('the machine')
    sh('sw_vers; uname -m; id; lpstat -p -d; lpstat -v; ls -l /usr/bin/ipp* /usr/sbin/cups* /usr/bin/lp* | head -40; ls -l "%s"' % PPD)
    sh('defaults read org.cups.PrintingPrefs; ls /etc/cups; cat /etc/cups/cupsd.conf | grep -v "^#" | head -60')
    sh(['clang++', '-std=c++17', '-fobjc-arc', '-Wall', '-Wno-deprecated-declarations', os.path.join(HERE, 'pages.mm'), '-o', PAGES,
        '-framework', 'Cocoa', '-framework', 'Quartz'], 120)

    # Without any printer
    run('none', ['SAY|at the start|nothing', 'SAY|the printers|get the availablePrinters',
                 'SAY|an unknown one|set the printerName to "No such printer"', 'SAY|the settings|saveSettings',
                 'SAY|the settings set|setSettings'])
    for name, sets in (('none, letter', ''), ('none, A4', 'set the printPaperSize to 595,842'),
                       ('none, own size', 'set the printPaperSize to 300,400')):
        pdfs(run(name, [file_job(name, sets)], 40))
    run('none, to a printer', ['JOB|to a printer|reset printing|printCards 1, 1'], 40)

    title('printers')
    sh(['sudo', 'lpadmin', '-p', 'OXT_One', '-D', ONE, '-E', '-v', 'socket://127.0.0.1:9', '-P', PPD])
    sh(['sudo', 'lpadmin', '-p', 'OXT_Two', '-D', TWO, '-E', '-v', 'socket://127.0.0.1:9', '-P', PPD])
    sh('sudo lpadmin -d OXT_One; sudo cupsdisable OXT_One OXT_Two; lpstat -p -d -v; lpoptions -p OXT_One -l | head -30')
    names = ['SAY|at the start|nothing', 'SAY|the printers|get the availablePrinters']
    for name in (TWO, ONE, ONE.upper(), 'OXT_Two', 'No such printer', TWO, '', 'Generic Printer'):
        names.append('SAY|"%s"|set the printerName to "%s"' % (name, name))
    names += ['SAY|two again|set the printerName to "%s"' % TWO, 'SAY|its settings|saveSettings',
              'SAY|reset|reset printing', 'SAY|the settings set|setSettings',
              'SAY|one, A4 landscape, 3 copies|set the printerName to "%s"; set the printPaperSize to 595,842; '
              'set the printPaperOrientation to "landscape"; set the printCopies to 3; set the printCollate to false; '
              'set the printDuplex to "long edge"; set the printColors to false' % ONE,
              'SAY|its settings|saveSettings', 'SAY|reset|reset printing', 'SAY|the settings set|setSettings',
              'SAY|broken settings|set the printerSettings to "broken"']
    run('names', names)

    a4 = 'set the printPaperSize to 595,842; '
    everything = 'printCards 1, 4'
    out = run('jobs', [
        file_job('one card'), file_job('four pages', '', everything), file_job('A4', a4),
        file_job('A4 landscape', a4 + 'set the printPaperOrientation to "landscape"'),
        file_job('landscape turned', 'set the printPaperOrientation to "reverse landscape"'),
        file_job('portrait turned', 'set the printPaperOrientation to "reverse portrait"'),
        file_job('two copies', 'set the printCopies to 2', everything),
        file_job('some pages', 'set the printRanges to "2-3"', everything),
        file_job('margins', 'set the printMargins to 100, 20, 30, 40'),
        file_job('half as large', 'set the printScale to 0.5'),
        file_job('half as large on paper', 'set the printPaperScale to 0.5'),
        file_job('own size', 'set the printPaperSize to 300,400'),
        file_job('without colours', 'set the printColors to false'),
        file_job('into a place', '', 'print card 1 of stack "Pages" into 100, 120, 320, 340'),
        file_job('nothing', '', ''),
        file_job('cancelled', '', 'print card 1 of stack "Pages"; cancel printing'),
        file_job('no such folder', 'set the printerOutput to "file:" & $OXT_LOOK_OUT & "/none/x.pdf"')], 90)
    pdfs(out)
    sh([PAGES, 'words', os.path.join(out, 'one card.pdf')])
    for name in ('one card', 'A4 landscape', 'without colours', 'half as large on paper'):
        sh([PAGES, 'sheet', os.path.join(OUT, name + '.jpg'), '1', '900', '1', '0', '1', os.path.join(out, name + '.pdf')])
        picture(os.path.join(OUT, name + '.jpg'))
    picture(os.path.join(out, 'one card.pdf'))

    run('printer', [
        device_job('plain'), device_job('four pages', '', everything),
        device_job('A4 landscape', a4 + 'set the printPaperOrientation to "landscape"'),
        device_job('landscape turned', 'set the printPaperOrientation to "reverse landscape"'),
        device_job('two copies', 'set the printCopies to 2', everything),
        device_job('copies apart', 'set the printCopies to 2; set the printCollate to false', everything),
        device_job('long edge', 'set the printDuplex to "long edge"', everything),
        device_job('short edge', 'set the printDuplex to "short edge"', everything),
        device_job('some pages', 'set the printRanges to "2-3"', everything),
        device_job('own size', 'set the printPaperSize to 300,400'),
        device_job('without colours', 'set the printColors to false'),
        device_job('nothing', '', ''),
        device_job('cancelled', '', 'print card 1 of stack "Pages"; cancel printing'),
        'JOB|the other printer|reset printing; set the printerName to "%s"|printCards 1, 1' % TWO], 90)
    sh('lpstat -o; lpstat -p')
    spool()

    title('a printer of the network')
    server = subprocess.Popen('exec ippeveprinter -v -k -d "%s" -f application/pdf -2 -p 8631 -r off "%s" > "%s" 2>&1' %
                              (OUT, THREE, os.path.join(OUT, 'ipp.txt')), shell=True)
    time.sleep(2)
    log('the server: %s' % server.poll())
    sh(['sudo', 'lpadmin', '-p', 'OXT_Three', '-D', THREE, '-E', '-v', 'ipp://localhost:8631/ipp/print', '-m', 'everywhere'])
    sh('lpstat -p; lpoptions -p OXT_Three -l | head -40')
    out = run('network', ['JOB|to the network|reset printing; set the printerName to "%s"; set the printCopies to 2; '
                          'set the printDuplex to "long edge"; set the printPaperSize to 595,842|%s' % (THREE, everything)], 60)
    time.sleep(8)
    sh('lpstat -o; lpstat -p OXT_Three; ls -l "%s"; tail -80 "%s"' % (OUT, os.path.join(OUT, 'ipp.txt')))
    spool()

    def look_and(code, deep=False):
        def answer(proc, name):
            osascript('on run argv\ntell application "System Events" to set frontmost of (first application process '
                      'whose unix id is (item 1 of argv as integer)) to true\nend run', proc.pid)
            time.sleep(0.5)
            screen(name)
            if deep:
                log(osascript(AX, proc.pid, seconds=90))
            key(code)
        return answer
    set_first = ('reset printing; set the printerName to "%s"; set the printPaperSize to 595,842; '
                 'set the printPaperOrientation to "landscape"; set the printCopies to 3; set the printRanges to "2-3"; '
                 'set the printDuplex to "long edge"; set the printColors to false; ' % ONE)
    run('dialogs', ['DIALOG|print dialog|answer printer', 'DIALOG|print dialog, set before|' + set_first + 'answer printer',
                    'DIALOG|cancelled|' + set_first + 'answer printer',
                    'DIALOG|page setup|' + set_first + 'answer page setup',
                    'DIALOG|page setup cancelled|' + set_first + 'answer page setup'], 300,
        [look_and(RETURN, True), look_and(RETURN, True), look_and(ESCAPE), look_and(RETURN, True), look_and(ESCAPE)])
    spool()

    title('the cards of the drawing diff')
    for job in ('printed', 'printed-ideal'):
        part = os.path.join(OUT, 'cards', job)
        code = drawing_diff.run_engine(ENGINE, part, 200, {'OXT_DRAWING_PRINTER': ONE, 'OXT_DRAWING_PRINTED': job})
        with open(os.path.join(part, 'log.txt'), encoding='utf-8', errors='replace') as f:
            lines = f.read().splitlines()
        log('%s: exit status %s, %d lines, the last: %s' % (job, code, len(lines), lines[-1:]))
        path = os.path.join(part, job + '.pdf')
        if os.path.isfile(path):
            log('%d bytes' % os.path.getsize(path))
            for number, first in enumerate(range(0, 120, 30)):
                jpg = os.path.join(OUT, '%s-%d.jpg' % (job, number + 1))
                sh([PAGES, 'sheet', jpg, '6', '400', '0.45', str(first), '30', path])
                if job == 'printed':
                    picture(jpg)
            log('; '.join(' '.join(x.split()[1:3]) for x in lines if x.startswith('PAGE ')))

    title('the end')
    server.kill()
    sh('cancel -a -x; sudo lpadmin -x OXT_One; sudo lpadmin -x OXT_Two; sudo lpadmin -x OXT_Three; lpstat -p')
    return 0


if __name__ == '__main__':
    sys.exit(main())
