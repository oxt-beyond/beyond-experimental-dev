# What players on a Mac say and do with a film, by engine: players.py ENGINE FOLDER
import os, subprocess, sys, tempfile, time
ci = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools', 'ci')
sys.path.insert(0, ci)
from clipboard_exchange import Test, Wrong, log  # noqa: E402

engine, folder = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
only = sys.argv[3:]
t = Test(engine, {})


def film(name):
    return '"%s"' % os.path.join(folder, name)


def expression(text):
    """A text in a script"""
    return '"' + text.replace('"', '" & quote & "').replace('\n', '" & return & "') + '"'


HEARD = ''.join('on %s pA\n%send %s\n' % (m, '   note "%s" && pA\n' % m, m) for m in
                ('playStarted', 'playStopped', 'playPaused', 'currentTimeChanged', 'selectionChanged', 'playRateChanged'))
HEARD += ''.join('on %s pA\n   note "%s" && the currentTime of me div 100\nend %s\n' % (m, m, m) for m in ('one', 'two', 'three', 'four'))
HEARD += 'command note pWhat\n   set the uLog of stack "Exchange" to (the uLog of stack "Exchange") & pWhat & comma\nend note\n'
SAYS = 'set the uLog of stack "Exchange" to empty\nset the script of player "Film" to %s\n' % expression(HEARD)


def player(name, more=''):
    return ('if there is a player "Film" then delete player "Film"\ncreate player "Film"\nset the rect of player "Film" to 20,120,340,360\n' + SAYS +
            'set the filename of player "Film" to %s\n' % film(name) + more)


UNTIL = ('put the milliseconds + %d into tEnd\nrepeat until the milliseconds > tEnd\nwait 20 milliseconds with messages\n'
         'if %s then exit repeat\nend repeat\n')
LOG = 'say the uLog of stack "Exchange" && "|" && the currentTime of player "Film" && the paused of player "Film"\n'
ABOUT = ('repeat for each item tP in "duration,timeScale,startTime,endTime,formattedWidth,formattedHeight,trackCount,mediaTypes,tracks,enabledTracks,currentTime,'
         'paused,playRate,looping,loadedTime,playLoudness,playSelection,mirrored"\n'
         'put "?" into tV\ntry\nput the tP of player "Film" into tV\ncatch tE\nput "error" && line 1 of tE into tV\nend try\n'
         'replace return with "/" in tV\nput tP & "=" & tV & "; " after tR\nend repeat\nsay tR\n')
SHOT = ('export snapshot from player "Film" to tPicture as PNG\ncreate image "Seen"\nset the text of image "Seen" to tPicture\nput the imageData of image "Seen" into tData\n'
        'put the width of image "Seen" into tWide\nput the height of image "Seen" into tHigh\n'
        'put ((tHigh div 2) * tWide + tWide div 2) * 4 into tAt\nget binaryDecode("CCCC", char tAt + 1 to tAt + 4 of tData, tA, tR, tG, tB)\n'
        'put tWide & "x" & tHigh & ":" & tR && tG && tB & "; " after tAll\ndelete image "Seen"\n')
SHOTS = ('repeat for each item tT in "500,1500,2500,200"\nset the currentTime of player "Film" to tT\nwait 400 milliseconds with messages\n' + SHOT +
         'end repeat\nsay tAll\n')


def tell(what, script, seconds=90):
    if only and not any(o in what for o in only):
        return
    began = time.time()
    try:
        said = t.do(script, seconds).decode('utf-8', 'replace')
    except Wrong as e:
        said = 'WRONG ' + str(e)
    log('%-44s %5.1f s  %s' % (what, time.time() - began, said))


for name in ('film.mov', 'sound.mov', 'silent.mov', 'none.mov', 'text.mov', 'noise.wav'):
    tell('about ' + name, player(name, ABOUT))
for name in ('film.mov', 'sound.mov', 'silent.mov'):
    tell('to the end ' + name, player(name, 'start player "Film"\n' + UNTIL % (9000, '"playStopped" is in the uLog of stack "Exchange"') + 'wait 300 milliseconds with messages\n' + LOG))
tell('to the end, kept in memory', player('film.mov', 'set the alwaysBuffer of player "Film" to true\nwait 300 milliseconds with messages\nstart player "Film"\n' +
                                          UNTIL % (9000, '"playStopped" is in the uLog of stack "Exchange"') + 'wait 300 milliseconds with messages\n' + LOG))
CALLS = 'set the callbacks of player "Film" to "300,one" & return & "600,two" & return & "1200,three" & return & "2400,four"\n'
tell('callbacks', player('film.mov', 'put the timeScale of player "Film" into tScale\n' + CALLS + 'start player "Film"\n' +
                         UNTIL % (9000, '"playStopped" is in the uLog of stack "Exchange"') + LOG))
tell('pictures', player('film.mov', SHOTS))
tell('pictures, kept in memory', player('film.mov', 'set the alwaysBuffer of player "Film" to true\nwait 300 milliseconds with messages\n' + SHOTS))
tell('a selection', player('film.mov', 'set the startTime of player "Film" to 1000\nset the endTime of player "Film" to 1500\nset the playSelection of player "Film" to true\nstart player "Film"\n' +
                           UNTIL % (9000, '"playStopped" is in the uLog of stack "Exchange"') + 'wait 200 milliseconds with messages\n' + LOG))
tell('a selection, again and again', player('film.mov', 'set the startTime of player "Film" to 1000\nset the endTime of player "Film" to 1500\nset the playSelection of player "Film" to true\n'
                                            'set the looping of player "Film" to true\nstart player "Film"\nwait 3 seconds with messages\n' + LOG))
tell('twice as fast', player('film.mov', 'set the playRate of player "Film" to 2\nput the milliseconds into tBegan\nstart player "Film"\n' +
                             UNTIL % (9000, '"playStopped" is in the uLog of stack "Exchange"') + 'say (the milliseconds - tBegan) div 100 && "|" && the uLog of stack "Exchange" && the playRate of player "Film"'))
tell('backwards', player('film.mov', 'set the currentTime of player "Film" to 2000\nset the playRate of player "Film" to -1\nstart player "Film"\n' +
                         UNTIL % (5000, '"playStopped" is in the uLog of stack "Exchange"') + LOG))
tell('pause and go on', player('film.mov', 'start player "Film"\nwait 800 milliseconds with messages\nplay pause player "Film"\nput the currentTime of player "Film" into tOne\n'
                               'wait 500 milliseconds with messages\nput the currentTime of player "Film" into tTwo\nplay resume player "Film"\nwait 500 milliseconds with messages\n'
                               'say (tTwo - tOne) && (the currentTime of player "Film" > tTwo) && the uLog of stack "Exchange"'))
tell('balance while it plays', player('film.mov', 'start player "Film"\nrepeat with i = 1 to 60\nset the leftBalance of player "Film" to i\nset the audioPan of player "Film" to i - 30\n'
                                      'wait 20 milliseconds with messages\nend repeat\nsay the leftBalance of player "Film" && the rightBalance of player "Film" && the audioPan of player "Film"'))
GONE = ('repeat with i = 1 to %d\nif there is a player "Film" then delete player "Film"\ncreate player "Film"\nset the rect of player "Film" to 20,120,340,360\n%s'
        'set the filename of player "Film" to %s\nstart player "Film"\nwait (i mod 7) * 15 + 20 milliseconds with messages\nend repeat\ndelete player "Film"\n'
        'wait 500 milliseconds with messages\nsay "still here"')
for name in ('film.mov', 'sound.mov', 'noise.wav'):
    tell('gone while it plays ' + name, GONE % (60, '', film(name)))
tell('gone while it plays, kept in memory', GONE % (60, 'set the alwaysBuffer of player "Film" to true\n', film('film.mov')))
tell('gone while it plays, in edit mode', 'choose pointer tool\n' + GONE % (60, '', film('film.mov')) + '\nchoose browse tool')
tell('another film while it plays', player('film.mov', 'start player "Film"\nrepeat with i = 1 to 40\nset the filename of player "Film" to item (i mod 3 + 1) of (%s & comma & %s & comma & %s)\n'
                                           'start player "Film"\nwait 60 milliseconds with messages\nend repeat\nsay "still here" && the duration of player "Film"' %
                                           (film('film.mov'), film('sound.mov'), film('silent.mov'))))
try:
    log('the engine ends with %s' % t.engine.quit())
except Wrong as e:
    log('the engine at its end: %s' % e)
t.close()
