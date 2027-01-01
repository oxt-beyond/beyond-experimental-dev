# What an engine's scripts get from the panels with these keys
import os, sys, time
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools', 'ci'))
import mac_panels_check as m
DOWN, UP, LEFT, RIGHT, TAB = 125, 126, 123, 124, 48
ALL = ('key code 0 using command down',)
MORE, UPMORE, END = ('key code 125 using shift down',), ('key code 126 using shift down',), ('key code 119',)
class Keys(m.Panels):
    to_open, to_close = 12, 3
    def press(self, action):
        if isinstance(action, tuple) and len(action) == 1 and action[0].startswith('key'):
            return self.script('tell application "System Events" to ' + action[0])[0]
        return super().press(action)
test = m.PanelTest(os.path.abspath(sys.argv[1]), Keys())
test.make_files()
os.symlink('c link.txt', test.at('texts/h link of link.txt'))
os.makedirs(test.at('links')); os.symlink('../far', test.at('links/l folder')); open(test.at('links/m file.txt'), 'w').write('x')
def show(what, opens, *actions, kind='panel'):
    start = time.time()
    script = 'put empty into it\n%s\nsay textEncode(it & "|" & the result, "UTF-8")' % opens
    try:
        got, stayed = test.answered(script, actions, kind, 2)
        # (with the name of the folder as the panel gives it)
        got = ascii(got.replace('/private' + test.files, '/private*').replace(test.files, '*'))
    except Exception as e: got, stayed = 'FAILS %s' % (str(e)[:200],), False
    print('%-34s %s%s  (%.1f s)' % (what, got, ' (was open still)' if stayed else '', time.time() - start), flush=True)
    return got
R, E = m.RETURN, m.ESCAPE
at = test.named_at
part = sys.argv[2:] or ['keys', 'types', 'rest']
if 'range' in part:
    show('range', 'answer files "Which?" with ' + at('texts'), 'a', *([MORE] * 8 + [R]))
    show('range, again', 'answer files "Which?" with ' + at('texts'), 'a', *([MORE] * 8 + [R]))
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
if 'colour' in part:
    FRONT = 'on run argv\ntell application "System Events" to set frontmost of (first application process whose unix id is (item 1 of argv as integer)) to true\nend run'
    for front in ((True,) if 'front' in part else (False, True)):
        for what, keys in (('Return by System Events', (('key code 36',),)), ('Return', (R,)), ('Enter', (76,)), ('Return twice', (R, R)), ('Escape', (E,)), ('a Tab and Return', (TAB, R)), ('two Tabs and Return', (TAB, TAB, R)), ('a letter and Return', ('a', R)), ('Down and Return', (DOWN, R)), ('Space and Return', (49, R))):
            if front:
                test.do('say 1')
                print('   to the front:', test.desk.script(FRONT, test.engine.proc.pid), flush=True)
            if 'SPY' in os.environ:
                open(os.environ['SPY'], 'a').write('### %s%s\n' % (what, ', in front before' if front else ''))
            show('colour: ' + what + (', in front before' if front else ''), 'answer color with "10,120,230"', *keys, kind='colours')
if 'escape' in part:
    # Whether a window gets the Escape key after a colour panel, and after one that was left for another program and come back to
    FRONT = 'on run argv\ntell application "System Events" to set frontmost of (first application process whose unix id is (item 1 of argv as integer)) to true\nend run'
    FINDER = 'tell application "System Events" to set frontmost of (first application process whose name is "Finder") to true'
    def escape(what):
        test.do('set the script of this card of stack "Exchange" to "on escapeKey" & return & "set the cGot of stack " & quote & "Exchange" & quote & " to the cGot of stack " & quote & "Exchange" & quote & " & " & quote & "x" & quote & return & "end escapeKey"\nset the cGot of stack "Exchange" to empty\nfocus on nothing\nsay the result')
        test.desk.script(FRONT, test.engine.proc.pid); time.sleep(1)
        for i in range(2):
            test.desk.script('tell application "System Events" to key code 53'); time.sleep(0.5)
        print('%-50s the window got %s of 2 Escape keys' % (what, len(test.do('say the cGot of stack "Exchange"'))), flush=True)
    escape('before any panel')
    def away(*keys):
        from concurrent.futures import ThreadPoolExecutor
        test.desk.script(FRONT, test.engine.proc.pid)
        with ThreadPoolExecutor(1) as pool:
            said = pool.submit(test.do, 'put empty into it\nanswer color with "10,120,230"\nsay it & "|" & the result')
            end = time.time() + 12
            while test.desk.opened(test.engine.proc.pid, 'colours') is None and time.time() < end: pass
            time.sleep(1.5)
            for key in keys:
                if key in (FRONT, FINDER): print('   ', 'to Finder' if key == FINDER else 'back', test.desk.script(key, test.engine.proc.pid)); time.sleep(2)
                else: test.press(key); time.sleep(0.5)
            return said.result(timeout=20)
    print('a panel:', away(53), flush=True); escape('after a colour panel')
    print('a panel that is left and come back to:', away(FINDER, FRONT, 53), flush=True); escape('after one that was left and come back to')
    print('once more a panel:', away(53), flush=True); escape('after one more')
test.close()
