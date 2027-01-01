#!/usr/bin/env python3
"""For this branch only, not for main: stacks that are open as menus, and what a user does
with a real mouse (window_check.py has the rest: --engine, --record, --folder)."""
import base64
import os
import subprocess
import sys
import tempfile
import window_check as wc
M, O, T, D, P = wc.MAIN, wc.OTHER, wc.THIRD, wc.DIALOG, wc.PALETTE
NL = '\n'
def button(stack, name, rect, script='', more=''):
    lines = ['set the defaultStack to "%s"' % stack, 'create button "%s"' % name, 'set the rect of button "%s" to %s' % (name, rect)]
    if more: lines += more.replace('IT', 'button "%s"' % name).split(NL)
    if script: lines.append('set the script of button "%s" to "%s"' % (name, script.replace('"', '" & quote & "').replace(NL, '" & return & "')))
    lines.append('set the defaultStack to "Exchange"')
    return 'do ' + NL.join(lines)
SAYS = 'on mouseUp' + NL + 'windowCheckSay the short name of me && the clickLoc' + NL + 'end mouseUp'
IN = button('Third', 'Inside', '20,10,180,50', SAYS)
OPENER = button('Main', 'Opener', '20,20,120,60', 'on mouseDown' + NL + 'popup stack "Third"' + NL + 'end mouseDown' + NL + 'on mouseUp' + NL + 'windowCheckSay "Opener is up"' + NL + 'end mouseUp')
CASC = button('Third', 'More', '20,60,180,100', 'on menuPick pItem' + NL + 'windowCheckSay "picked" && pItem' + NL + 'end menuPick', 'set the style of IT to "menu"' + NL + 'set the autoArm of IT to true' + NL + 'set the menuMode of IT to "cascade"' + NL + 'set the text of IT to "One" & return & "Two" & return & "Three"')
TEXTM = button('Main', 'Text', '20,70,120,110', 'on menuPick pItem' + NL + 'windowCheckSay "picked" && pItem' + NL + 'end menuPick', 'set the style of IT to "menu"' + NL + 'set the menuMode of IT to "pulldown"' + NL + 'set the text of IT to "Alpha" & return & "Beta" & return & tab & "Gamma" & return & tab & "Delta" & return & "Last"')
def pop(target): return 'later dispatch "windowCheckPopup" to %s with "Third", "50,100"' % target
two = wc.opened('Main', 'Other') + wc.make('Third')
S = [
 ('card, in it', two + [IN, pop('card 1 of ' + M), 'look', 'click Third 100,30', 'look', 'click Other 250,150', 'look']),
 ('card, beside it in another', two + [IN, pop('card 1 of ' + M), 'look', 'click Other 250,150', 'look', 'click Other 250,150', 'look', 'key a', 'look']),
 ('card, beside it in its own', two + [IN, pop('card 1 of ' + M), 'look', 'click Main 20,20', 'look', 'click Main 20,20', 'look', 'key a', 'look']),
 ('stack, in it', two + [IN, pop(M), 'look', 'click Third 100,30', 'look', 'click Other 250,150', 'look']),
 ('stack, beside it in another', two + [IN, pop(M), 'look', 'click Other 250,150', 'look', 'click Other 250,150', 'look', 'key a', 'look']),
 ('stack, beside it in its own', two + [IN, pop(M), 'look', 'click Main 20,20', 'look', 'click Main 20,20', 'look', 'key a', 'look']),
 ('stack, escape', two + [IN, pop(M), 'look', 'key escape', 'look', 'key a', 'look', 'click Other 250,150', 'look']),
 ('card, a script closes it, and again', two + [IN, pop('card 1 of ' + M), 'do close ' + T, 'look', pop('card 1 of ' + M), 'look', 'click Third 100,30', 'look', 'click Other 250,150', 'look']),
 ('stack, a script closes it, and again', two + [IN, pop(M), 'do close ' + T, 'look', pop(M), 'look', 'click Third 100,30', 'look', 'click Other 250,150', 'look']),
 ('card, a palette by now', two + [IN, pop('card 1 of ' + M), 'do close ' + T, 'do palette ' + T, 'look', 'click Other 250,150', 'look', 'click Third 100,30', 'look', 'key a', 'look']),
 ('stack, a palette by now', two + [IN, pop(M), 'do close ' + T, 'do palette ' + T, 'look', 'click Other 250,150', 'look', 'click Third 100,30', 'look', 'key a', 'look']),
]
def press(kind):
    # (Main is at 200,150: Opener is at 220..320,170..210. Third opens where the mouse is: at 270,190)
    return [
 ('press, drag and release in it', two + [IN, OPENER, 'move 270 190', 'press 1', 'wait 300', 'look', 'move 330 205', 'wait 50', 'move 350 215', 'wait 50', 'release 1', 'look', 'click Other 250,150', 'look']),
 ('press, drag and release beside it', two + [IN, OPENER, 'move 270 190', 'press 1', 'wait 300', 'look', 'move 350 215', 'wait 50', 'move 600 400', 'wait 50', 'release 1', 'look', 'click Other 250,150', 'look']),
 ('a quick click, then in it', two + [IN, OPENER, 'move 270 190', 'press 1', 'wait 20', 'release 1', 'look', 'move 340 210', 'wait 50', 'move 350 215', 'press 1', 'wait 20', 'release 1', 'look', 'click Other 250,150', 'look']),
 ('a quick click, then beside it', two + [IN, OPENER, 'move 270 190', 'press 1', 'wait 20', 'release 1', 'look', 'click Other 250,150', 'look', 'click Other 250,150', 'look']),
 ('a quick click, then its submenu', two + [IN, CASC, OPENER, 'move 270 190', 'press 1', 'wait 20', 'release 1', 'look', 'move 340 260', 'wait 300', 'move 350 265', 'wait 500', 'move 440 268', 'wait 50', 'move 470 270', 'wait 100', 'move 480 283', 'wait 100', 'press 1', 'wait 20', 'release 1', 'look', 'click Other 250,150', 'look']),
 ('a quick click, then beside its submenu', two + [IN, CASC, OPENER, 'move 270 190', 'press 1', 'wait 20', 'release 1', 'look', 'move 340 260', 'wait 300', 'move 350 265', 'wait 500', 'move 600 400', 'wait 100', 'press 1', 'wait 20', 'release 1', 'look', 'click Other 250,150', 'look']),
 ('press and drag to its submenu', two + [IN, CASC, OPENER, 'move 270 190', 'press 1', 'wait 300', 'look', 'move 340 260', 'wait 300', 'move 350 265', 'wait 500', 'move 440 268', 'wait 50', 'move 470 270', 'wait 100', 'move 480 283', 'wait 100', 'release 1', 'look', 'click Other 250,150', 'look']),
 ('a menu of text, and its submenu', two + [TEXTM, 'move 270 235', 'press 1', 'wait 20', 'release 1', 'wait 300', 'look', 'move 250 271', 'wait 200', 'move 250 292', 'wait 600', 'move 285 292', 'wait 50', 'move 300 292', 'wait 100', 'move 310 314', 'wait 100', 'press 1', 'wait 20', 'release 1', 'look', 'click Other 250,150', 'look']),
]
def what(kind): return S + press(kind)


class Shots(wc.Windows):
    """With a picture of the screen where an action asks for one, in the log"""
    def act(self, action):
        if not action.startswith('shot '):
            return super().act(action)
        name = action[5:]
        place = os.path.join(tempfile.mkdtemp(), name)
        subprocess.run(['screencapture', '-x', '-R', '180,130,480,320', place + '.png'], check=False)
        subprocess.run(['sips', '-s', 'format', 'jpeg', '-s', 'formatOptions', '50', '-Z', '480', place + '.png', '--out', place + '.jpg'],
                       check=False, stdout=subprocess.DEVNULL)
        with open(place + '.jpg', 'rb') as f:
            print('SHOT %s %s' % (name, base64.b64encode(f.read()).decode()), file=sys.stderr, flush=True)


def all_of(kind):
    """With a look at each step of the way to the submenu"""
    steps = ['move 340 260', 'wait 300', 'move 350 265', 'wait 500', 'shot NAME-over-more', 'look', 'move 440 268', 'wait 50', 'move 470 270', 'wait 100',
             'shot NAME-in-it', 'look', 'move 480 283', 'wait 100', 'shot NAME-on-two', 'look']
    def named(name): return [one.replace('NAME', name) for one in steps]
    some = [one for one in S if one[0].startswith(('card, a', 'stack, a'))]
    return some + [
        ('dragged', two + [IN, CASC, OPENER, 'move 270 190', 'press 1', 'wait 300', 'look'] + named('drag') +
         ['release 1', 'wait 200', 'shot drag-after', 'look', 'click Other 250,150', 'look']),
        ('clicked', two + [IN, CASC, OPENER, 'move 270 190', 'press 1', 'wait 20', 'release 1', 'look'] + named('click') +
         ['press 1', 'wait 20', 'release 1', 'wait 200', 'shot click-after', 'look', 'click Other 250,150', 'look'])]


if __name__ == '__main__':
    wc.TIMES = 1
    sys.exit(wc.main(what=all_of, windows=Shots))
