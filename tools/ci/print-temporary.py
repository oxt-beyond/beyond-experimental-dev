"""For a trial only: the printed card's check with the released engine and
with a new one put in its place, told as notices, and the same card through
the system's own printing: print-temporary.py PACKAGE PLATFORM [ENGINE]"""
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TEMP = os.environ.get('RUNNER_TEMP') or '/tmp'
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'oxt'))
sys.path.insert(0, HERE)
import package  # noqa: E402
import run_livecode_check as rlc  # noqa: E402
import media_check  # noqa: E402
import standalone_check  # noqa: E402
import ui_tour  # noqa: E402
import print_appearance_check as pac  # noqa: E402


def notice(title, text, kind='notice'):
    text = text.replace('%', '%25').replace('\r', '').replace('\n', '%0A')
    print('::%s title=%s::%s' % (kind, title, text[:3900]), flush=True)


def check(root, platform, name):
    log = os.path.join(TEMP, name + '.log')
    code = subprocess.run([sys.executable, os.path.join(HERE, 'print_appearance_check.py'), '--install', root,
                           '--platform', platform, '--out', os.path.join(TEMP, name), '--log', log],
                          env=dict(os.environ, GITHUB_ACTIONS='')).returncode
    notice('%s: exit %d' % (name, code), open(log, encoding='utf-8').read() if os.path.exists(log) else 'no log')
    return code


def own_printer(tools, p, name):
    """The card through the system's own printing, to a file."""
    script = open(pac.SCRIPT, encoding='utf-8').read()
    old = '      open printing to pdf $OXT_PRINT_PDF\n'
    assert script.count(old) == 1
    choose = '      set the printerName to "Microsoft Print to PDF"\n' if p.family == 'windows' else ''
    script = script.replace(old, choose + '      logLine "INFO printers:" && replaceText(the availablePrinters, return, ", ")'
                            ' & "; chosen:" && the printerName\n'
                            '      set the printerOutput to "file:" & $OXT_PRINT_PDF\n      open printing\n')
    pac.SCRIPT = os.path.join(TEMP, 'own-printer.livecodescript')
    with open(pac.SCRIPT, 'w', encoding='utf-8', newline='\n') as f:
        f.write(script)
    work = os.path.join(TEMP, name + '-work')
    os.makedirs(work, exist_ok=True)
    engine, _ = media_check.stage_runtime(tools, p, work)
    pac.add_pdf_library(tools, p, engine)
    folder = os.path.join(TEMP, name)
    os.makedirs(folder, exist_ok=True)
    said, pages = [], {}
    for appearance in pac.APPEARANCES:
        restore = (ui_tour.set_mac if p.family == 'mac' else ui_tour.set_windows)(appearance)
        try:
            log, pages[appearance], problem = pac.run_engine(engine, folder, appearance, 90)
        finally:
            restore()
        said += ['%s: %s' % (appearance, x) for x in log + [problem or 'no problem']]
        if pages[appearance]:
            said.append('%s: %d bytes, colours %s' % (appearance, len(pages[appearance]),
                                                      '; '.join(pac.by_value(pac.colours(pages[appearance])))[:900]))
    if pages.get('dark') and pages.get('light'):
        same = sorted(pac.colours(pages['dark'])) == sorted(pac.colours(pages['light']))
        said.append('the two pages have %s colours' % ('the same' if same else 'other'))
    notice(name, '\n'.join(said))


def main():
    zip_name, platform = sys.argv[1:3]
    new = sys.argv[3] if len(sys.argv) > 3 else None
    p = package.PLATFORMS[platform]
    dest = os.path.join(TEMP, 'unpacked')
    os.makedirs(dest)
    root = os.path.join(dest, rlc.extract_package(os.path.abspath(zip_name), dest))
    args = type('A', (), dict(bin_dir=None, install=dest if p.family == 'mac' else root, package=None, engine=None))()
    lay = rlc.find_layout(args, p, [])
    print('layout', lay.root, 'tools', lay.tools, flush=True)
    if new is None:
        code = check(args.install, platform, 'released')
        try:
            own_printer(lay.tools, p, 'released-own-printer')
        except Exception as e:
            notice('released-own-printer', repr(e), 'warning')
        if code != 1:
            notice('released', 'the check passes with the released engine', 'error')
        return 0 if code == 1 else 1
    runtime = os.path.join(lay.tools, *standalone_check.RUNTIMES[standalone_check.own_target(p)].split('/'))
    if p.family == 'mac':
        program = os.path.join(runtime, *standalone_check.MAC_EXE.split('/'))
        os.remove(program)
        shutil.copy2(new, program)
        subprocess.run(['codesign', '--force', '--deep', '--sign', '-', runtime], check=True)
    else:
        os.remove(runtime)
        shutil.copy2(new, runtime)
    code = check(args.install, platform, 'new')
    try:
        own_printer(lay.tools, p, 'new-own-printer')
    except Exception as e:
        notice('new-own-printer', repr(e), 'warning')
    if code != 0:
        notice('new', 'the check fails with the new engine', 'error')
    return code


sys.exit(main())
