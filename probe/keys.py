# What an engine's scripts get from the panels with these keys
import os, sys, time
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools', 'ci'))
import mac_panels_check as m
DOWN, UP, LEFT, RIGHT, TAB = 125, 126, 123, 124, 48
ALL = ('key code 0 using command down',)
MORE, UPMORE, END = ('key code 125 using shift down',), ('key code 126 using shift down',), ('key code 119',)
WHERE = '''
on run argv
  set out to ""
  tell application "System Events"
    set theProgram to first application process whose unix id is (item 1 of argv as integer)
    repeat with w in windows of theProgram
      set out to out & (name of w) & "|" & (subrole of w) & "|" & (count of sheets of w) & "; "
    end repeat
  end tell
  return out
end run
'''
class Keys(m.Panels):
    patience = 12
    def press(self, action):
        if isinstance(action, tuple) and len(action) == 1 and action[0].startswith('key'):
            return self.script('tell application "System Events" to ' + action[0])[0]
        return super().press(action)
test = m.PanelTest(os.path.abspath(sys.argv[1]), Keys())
test.make_files()
os.symlink('c link.txt', test.at('texts/h link of link.txt'))
os.makedirs(test.at('links')); os.symlink('../far', test.at('links/l folder')); open(test.at('links/m file.txt'), 'w').write('x')
answer = test.answer
def answers(said, actions, kind):
    answer(said, actions, kind)
    end = time.time() + 3
    while not said.done() and time.time() < end: time.sleep(0.1)
    if not said.done():
        test.open = True
        test.desk.press(m.ESCAPE); time.sleep(1)
        if not said.done(): test.desk.press(m.ESCAPE)
test.answer = answers
def raw(opens, *actions, **kind):
    # (with the name of the folder as the panel gives it)
    files, test.files = test.files, '/nothing to replace'
    try: return test.panel(opens, *actions, **kind).replace('/private' + files, '/private*').replace(files, '*')
    finally: test.files = files
def show(what, opens, *actions, **kind):
    test.open = False
    start = time.time()
    try: got = ascii(raw(opens, *actions, **kind))
    except Exception as e: got = 'FAILS %s' % (str(e)[:200],)
    print('%-34s %s%s  (%.1f s)' % (what, got, ' (was open still)' if test.open else '', time.time() - start), flush=True)
    return got
R, E = m.RETURN, m.ESCAPE
at = test.named_at
part = sys.argv[2:] or ['keys', 'types', 'rest']
if 'keys' in part:
    show('two: o', 'answer files "Which?" with ' + at('two'), 'o', R)
    show('two: o, shift down', 'answer files "Which?" with ' + at('two'), 'o', MORE, R)
    show('two: down', 'answer files "Which?" with ' + at('two'), DOWN, R)
    show('two: down, shift down', 'answer files "Which?" with ' + at('two'), DOWN, MORE, R)
    show('two: right', 'answer files "Which?" with ' + at('two'), RIGHT, R)
    show('two: command a', 'answer files "Which?" with ' + at('two'), ALL, R)
    show('two: o, command a', 'answer files "Which?" with ' + at('two'), 'o', ALL, R)
    show('two: t, shift up', 'answer files "Which?" with ' + at('two'), 't', UPMORE, R)
    show('two: o, shift down x 3', 'answer files "Which?" with ' + at('two'), 'o', MORE, MORE, MORE, R)
if 'types' in part:
    for words in ('', ' with type "Texts|txt"', ' with type "Typed||TEXT"', ' of type "TEXT"', ' with type "Data|dat" or type "Texts|txt"', ' with type "Both|dat|TEXT"', ' with type "All|"'):
        for first in 'abcdefgh' if words in ('', ' with type "Texts|txt"', ' with type "All|"', ' with type "Both|dat|TEXT"') else '':
            show('files%s: %s' % (words, first), 'answer files "Which?" with %s%s' % (at('texts'), words), first, R)
        show('files%s: a, 8 x shift down' % words, 'answer files "Which?" with %s%s' % (at('texts'), words), 'a', *([MORE] * 8 + [R]))
        show('files%s, sheet: a, 8 x shift down' % words, 'answer files "Which?" with %s%s as sheet' % (at('texts'), words), 'a', *([MORE] * 8 + [R]), kind='sheet')
    for first in 'pq':
        show('apps: ' + first, 'answer file "Which?" with %s with type "Apps|app"' % at('apps'), first, R)
if 'rest' in part:
    letters = 'Gr\u00fc\u00dfe \u20ac'
    show('letters: down', 'answer file "Which?" with ' + at(letters), DOWN, R)
    show('letters: the file itself', 'answer file "Which?" with ' + at(letters + '/\u00e4rger.txt'), R)
    show('letters: a', 'answer file "Which?" with ' + at(letters), 'a', R)
    show('letters: sheet', 'answer file "Which?" with %s as sheet' % at(letters), DOWN, R, kind='sheet')
    show('letters: folder', 'answer folder "Which?" with ' + at(letters), R)
    show('letters: new', 'ask file "Where?" with ' + at(letters + '/\u00fcbung.txt'), R)
    show('letters: new, typed', 'ask file "Where?" with ' + at(letters + '/\u00fcbung.txt'), 'other', R)
    show('letters: new, sheet', 'ask file "Where?" with %s as sheet' % at(letters + '/\u00fcbung.txt'), R, kind='sheet')
    for first in 'aiw':
        show('folders: ' + first, 'answer folder "Which?" with ' + at('folders'), first, R)
        show('folders, sheet: ' + first, 'answer folder "Which?" with %s as sheet' % at('folders'), first, R, kind='sheet')
    show('links: l', 'answer folder "Which?" with ' + at('links'), 'l', R)
    show('links, files: l', 'answer file "Which?" with ' + at('links'), 'l', R)
    show('links, files: l m', 'answer file "Which?" with ' + at('links'), 'l', 'm', R)
    show('a path that is not there', 'answer file "Which?" with ' + at('none/at all'), E)
    show('new, a folder that is not there', 'ask file "Where?" with ' + at('none/name.txt'), R)
    show('new, with a colon', 'ask file "Where?" with ' + at('save/one:two.txt'), R)
    show('new, without a suffix', 'ask file "Where?" with ' + at('save/name'), R)
    show('new, type txt, other suffix', 'ask file "Where?" with %s with type "Texts|txt"' % at('save/name.dat'), R)
    show('new, type txt, no suffix', 'ask file "Where?" with %s with type "Texts|txt"' % at('save/name'), R)
    show('new, types, typed', 'ask file "Where?" with %s with type "Texts|txt" or type "Data|dat"' % at('save/name.txt'), 'other', R)
    show('new, sheet, typed', 'ask file "Where?" with %s as sheet' % at('save/name.txt'), 'other', R, kind='sheet')
    show('new, there already', 'ask file "Where?" with ' + at('save/there.txt'), R)
    show('the last folder', 'answer file "Which?"', DOWN, R)
test.close()
