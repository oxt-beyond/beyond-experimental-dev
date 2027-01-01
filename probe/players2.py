# mac_player_check.py for an engine that has not got the changes: players2.py ENGINE [wait]
# With "wait" every film has half a second before the script goes on, so that the system has its tracks
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools', 'ci'))
import mac_player_check as m
if 'wait' in sys.argv[2:]:
    whole = m.PlayerTest.player
    def player(self, name, more='', before=''):
        return whole(self, name, more='wait 500 milliseconds with messages\n' + more, before=before)
    m.PlayerTest.player = player
sys.exit(m.main(['--engine', sys.argv[1]]))
