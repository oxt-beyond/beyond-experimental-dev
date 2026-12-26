"""state2.py OLD NEW OUT: the cards of the drawing diff with the formatForPrinting, on
paper, printed by a process that has printed nothing before, by both engines; and what
the old engine must have printed before a card's letters stand nearer to each other."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import drawing_diff  # noqa: E402
import windows_print_check  # noqa: E402

old, new, out = [os.path.abspath(x) for x in sys.argv[1:4]]
sys.stdout.reconfigure(encoding='utf-8', errors='replace')
text = open(drawing_diff.SCRIPT, encoding='utf-8').read()
start, end = text.index('command everyCase'), text.index('end everyCase')
body = text[start:end]
both = '         printCases "printed", false\n         printCases "printed-ideal", true\n'
assert text.count(both) == 1
CARD = '   textCase "text-accents-tinos-12", "accents", "Tinos", 12, "plain", "left", empty\n'
parts = body.split('   styledCases\n')
assert len(parts) == 2 and parts[0].rstrip().endswith('textCases')
VARIANTS = {
    'all': body,
    'the card': 'command everyCase\n' + CARD,
    'texts': parts[0],
    'all but the texts': 'command everyCase\n   local tInk, tStyle\n   styledCases\n' + parts[1],
    'styled': 'command everyCase\n   styledCases\n',
    'controls': 'command everyCase\n   controlCases\n',
    'images': 'command everyCase\n' + ''.join(x + '\n' for x in parts[1].splitlines() if 'imageCase' in x),
    'blends': 'command everyCase\n' + ''.join(x + '\n' for x in parts[1].splitlines() if 'blendCase' in x),
}


def pages_of(number, engine, first, then):
    """The pages of the ideal job (then), after the plain job (first, or None)."""
    folder = os.path.join(out, str(number))
    # (each job has the cases of its own)
    script = text[:start] + 'command everyCase\n   if sJob is "printed" then\n      plainCases\n   else\n      idealCases\n   end if\n' + text[end:]
    for name, cases in (('plainCases', VARIANTS[first or 'the card']), ('idealCases', VARIANTS[then])):
        script += '\n' + cases.replace('command everyCase', 'command ' + name) + 'end %s\n' % name
    if first is None:
        script = script.replace(both, both.split('\n', 1)[1])
    path = os.path.join(out, 'script-%s.livecodescript' % number)
    os.makedirs(out, exist_ok=True)
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write(script)
    drawing_diff.SCRIPT = path
    code = drawing_diff.run_engine(engine, folder, 150, 'Microsoft Print to PDF')
    pdf = os.path.join(folder, 'printed-ideal.pdf')
    drawing_diff.wait_for_file(pdf)
    with open(os.path.join(folder, 'log.txt'), encoding='utf-8', errors='replace') as f:
        names = [x.split()[3] for x in f if x.startswith('PAGE printed-ideal ')]
    with open(pdf, 'rb') as f:
        data = f.read()
    pages = windows_print_check.read_pages(data)[1]
    assert code == 0 and len(pages) == len(names), (code, len(pages), len(names))
    return dict(zip(names, pages)), dict(zip(names, drawing_diff.printed_pages(data)))


def ends(page):
    letters = page['letters']
    if not letters:
        return 'no letters'
    line = [x for x in letters if abs(x[3] - letters[0][3]) < 0.2]
    return '%.2f' % max(x[2] for x in line)


before, before_drawn = pages_of('old', old, None, 'all')
after, after_drawn = pages_of('new', new, None, 'all')
print('The ideal job alone: %d pages' % len(before))
for case in before:
    if before_drawn[case] != after_drawn[case]:
        moved = [abs(a[1] - b[1]) for a, b in zip(before[case]['letters'], after[case]['letters'])]
        print('  %-28s differs: %d and %d letters, the first line ends at %s and %s, moved up to %.2f' % (
            case, len(before[case]['letters']), len(after[case]['letters']), ends(before[case]), ends(after[case]),
            max(moved or [0])))
sys.stdout.flush()
for first in ('all', 'texts', 'all but the texts', 'styled', 'controls', 'images', 'blends'):
    try:
        pages, _ = pages_of('after-' + first.replace(' ', '-'), old, first, 'the card')
    except Exception as e:
        print('%s: %r' % (first, e))
        continue
    print('The old engine, a plain job of %s first: the line ends at %s' % (first, ends(pages['text-accents-tinos-12'])))
    sys.stdout.flush()
