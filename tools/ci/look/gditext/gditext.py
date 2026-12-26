"""gditext.py OUT FONT FAMILY: builds gditext.cpp, runs it, and says where each letter is on its page."""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..'))
import drawing_diff  # noqa: E402
import windows_print_check  # noqa: E402

out, font, family = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), sys.argv[3]
sys.stdout.reconfigure(encoding='utf-8', errors='replace')
os.makedirs(out, exist_ok=True)
where = subprocess.check_output([os.environ['ProgramFiles(x86)'] + r'\Microsoft Visual Studio\Installer\vswhere.exe', '-latest',
                                 '-property', 'installationPath'], text=True).strip()
with open(os.path.join(out, 'build.cmd'), 'w') as f:
    f.write('@call "%s\\VC\\Auxiliary\\Build\\vcvars64.bat" >nul\n@cd /d "%s"\n'
            '@cl /nologo /EHsc /std:c++17 /utf-8 "%s" /Fe:gditext.exe gdi32.lib user32.lib winspool.lib\n' % (where, out, os.path.join(HERE, 'gditext.cpp')))
subprocess.check_call(['cmd', '/c', os.path.join(out, 'build.cmd')])
pdf = os.path.join(out, 'gditext.pdf')
if os.path.exists(pdf):
    os.unlink(pdf)
text = subprocess.run([os.path.join(out, 'gditext.exe'), font, family, pdf], stdout=subprocess.PIPE, text=True).stdout
print(text)
drawing_diff.wait_for_file(pdf)
with open(pdf, 'rb') as f:
    _, pages = windows_print_check.read_pages(f.read())
letters = pages[0]['letters']
for line in text.splitlines():
    if line.startswith('LINE'):
        y = int(line.split()[1]) + 72
        here = sorted((x[1], x[0], x[2] - x[1], x[4]) for x in letters if abs(x[3] - y) < 6)
        print(line)
        print('    ' + ' '.join('%s@%.2f' % (ascii(x[1])[1:-1], x[0]) for x in here) + '  sizes %s' % sorted({round(x[3], 2) for x in here}))
