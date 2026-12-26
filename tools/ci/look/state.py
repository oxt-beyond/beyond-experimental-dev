"""state.py OLD NEW OUT: one card of the drawing diff on paper, after more or less of the
others: what of them changes how far its letters stand apart."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import drawing_diff  # noqa: E402
import windows_print_check  # noqa: E402

old, new, out = [os.path.abspath(x) for x in sys.argv[1:4]]
sys.stdout.reconfigure(encoding='utf-8', errors='replace')
FONTS = {'default': '', 'arimo': 'Arimo', 'tinos': 'Tinos', 'cousine': 'Cousine', 'droid': 'Droid Sans Combined'}


def case(name):
    sample, font, size = name.split('-')
    return '   textCase "text-%s", "%s", "%s", %s, "plain", "left", empty\n' % (name, sample, FONTS[font], size)


L, A = ['latin-%s-12' % x for x in FONTS], ['accents-%s-12' % x for x in FONTS]
VARIANTS = [
    ('it alone', ['accents-tinos-12'], (True,)),
    ('it alone, the plain job first', ['accents-tinos-12'], (False, True)),
    ('after latin in all fonts', L + A[:3], (True,)),
    ('after latin in all fonts, the plain job first', L + A[:3], (False, True)),
    ('after latin in its font', ['latin-tinos-12', 'accents-tinos-12'], (True,)),
    ('after accents in the default font', ['accents-default-12', 'accents-tinos-12'], (True,)),
    ('after accents in Arimo', ['accents-arimo-12', 'accents-tinos-12'], (True,)),
    ('after itself', ['accents-tinos-12', 'accents-tinos-12'], (True,)),
]
text = open(drawing_diff.SCRIPT, encoding='utf-8').read()
start, end = text.index('command everyCase'), text.index('end everyCase')
both = '         printCases "printed", false\n         printCases "printed-ideal", true\n'
assert text.count(both) == 1
for number, (says, cases, jobs) in enumerate(VARIANTS):
    script = text[:start] + 'command everyCase\n' + ''.join(case(x) for x in cases) + text[end:]
    script = script.replace(both, ''.join('         printCases "%s", %s\n' % (('printed', 'printed-ideal')[ideal], str(ideal).lower())
                                          for ideal in jobs))
    path = os.path.join(out, 'script-%d.livecodescript' % number)
    os.makedirs(out, exist_ok=True)
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write(script)
    drawing_diff.SCRIPT = path
    for name, engine in (('before', old), ('after', new)):
        folder = os.path.join(out, '%s-%d' % (name, number))
        try:
            code = drawing_diff.run_engine(engine, folder, 100, 'Microsoft Print to PDF')
            pdf = os.path.join(folder, 'printed-ideal.pdf')
            drawing_diff.wait_for_file(pdf)
            with open(pdf, 'rb') as f:
                pages = windows_print_check.read_pages(f.read())[1]
        except Exception as e:
            print('%s, %s: %r' % (says, name, e))
            continue
        letters = pages[-1]['letters']
        line = [x for x in letters if abs(x[3] - letters[0][3]) < 0.2]
        print('%-48s %-6s %s pages %d: ends at %.2f, %s' % (says, name, code, len(pages), max(x[2] for x in line), ' '.join(
            '%.1f' % (b[1] - a[1]) for a, b in zip(line, line[1:20]))))
        sys.stdout.flush()
