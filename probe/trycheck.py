# mac_panels_check.py with an engine, and what is on the screen when something is not as it expects
import base64, os, subprocess, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools', 'ci'))
import mac_panels_check as m
SEEN = '''
on run argv
  set out to ""
  tell application "System Events"
    set theProgram to first application process whose unix id is (item 1 of argv as integer)
    repeat with w in windows of theProgram
      set out to out & (name of w) & "|" & (subrole of w) & "|" & (count of sheets of w) & linefeed
    end repeat
  end tell
  return out
end run
'''
shots = []
def shot(name):
    if len(shots) > 5: return
    f = '/tmp/w/' + name + '.png'; subprocess.run(['screencapture', '-x', f]); subprocess.run(['sips', '-Z', '900', f], stdout=subprocess.DEVNULL); shots.append((name, f))
class Seen(m.Panels):
    n = 0
    def press(self, action):
        Seen.n += 1
        if Seen.n in (1, 2, 30): shot('press%d' % Seen.n); print('  ', repr(self.script(SEEN, test.engine.proc.pid)[1]), flush=True)
        return super().press(action)
test = m.PanelTest(os.path.abspath(sys.argv[1]), Seen())
answer = test.answer
def answers(said, actions, kind):
    try: answer(said, actions, kind)
    except m.Wrong: shot('wrong'); print('  ', repr(test.desk.script(SEEN, test.engine.proc.pid)[1]), flush=True); raise
    try: said.result(8)
    except Exception as e: print('   still open?', type(e), repr(test.desk.script(SEEN, test.engine.proc.pid)[1]), flush=True); shot('open')
test.answer = answers
m.report(m.run(test, m.CHECKS))
for name, f in shots: print('PNG', name); print('\n'.join(base64.b64encode(open(f, 'rb').read()).decode()[i:i + 4000] for i in range(0, os.path.getsize(f) * 4 // 3 + 4, 4000))); print('GNP')
