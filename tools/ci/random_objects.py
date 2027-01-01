# Copyright (C) 2026 OXT-Beyond contributors.
#
# This file is part of OXT-Beyond.
#
# OXT-Beyond is free software; you can redistribute it and/or modify it under
# the terms of the GNU General Public License v3 as published by the Free
# Software Foundation.
#
# OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
# WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
# FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
# details.
#
# You should have received a copy of the GNU General Public License
# along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.

"""Makes programs that change the objects of a stack at random, for random_programs.py.

A program is a list of statements for random-objects.livecodescript, which makes
the stacks that they change, runs each of them on its own, and tells how it ended.
Then it tells what is in the stacks, draws the cards, saves the stack "S", opens it
from its file and tells it again.

There are programs of five kinds. Their statements change the same few objects again
and again, so that one of them comes to what another one has left:

  cards     groups, backgrounds, cards and a substack: edited, placed, grouped and
            ungrouped, copied, moved to another layer, deleted
  fields    a field with styled text: selected, typed into, cut, pasted, searched
  pictures  an image and a graphic: painted into, cropped, turned, given other data
  menus     buttons with menus, and a scrollbar
  windows   three stacks: opened in every way, closed, hidden, renamed, deleted

Most of them change something in the middle of what the engine is doing, too, which is where
it may go on with what is not there any more:

  when closeCard in card 2: delete card 1     a handler, which "itself" in its statement is the
                                              object of. "passing" in the place of "when" is one
                                              that passes the message
  during 3: cut button 'B'                    what is done when a statement comes to during(3, x),
                                              which gives x, or when "later 3" has its turn

"|" in a statement is the end of a line, and "'" a quote."""

import random
import re

import random_language

# The script that runs the programs, in this folder
RUNNER = 'random-objects.livecodescript'

WORDS = {
    'card': ['card 1', 'card 1', 'card 2', 'card 3', 'this card', 'last card'],
    'background': ["background 'bg'", "background 'bg'", "background 'none'", "group 'bg' of card 1",
                   "group 'outer' of card 1"],
    'group': ["group 'outer' of card 1", "group 'outer' of card 1", "group 'inner' of card 1", "group 'bg' of card 1",
              "background 'bg'", "background 'none'", "group 'new'", 'last group of this card'],
    'control': ["button 'B' of card 1", "button 'deep' of card 1", "field 'text' of card 1", "button 'bb' of card 1",
                "field 'F' of card 1", "image 'I' of card 1", "button 'Option' of card 1", 'control 1 of this card',
                'last control of this card', '{group}', '{group}'],
    'any object': ['{control}', '{control}', '{group}', '{card}'],
    'place': ['{card}', "card 1 of stack 'Sub'", '{group}'],
    'side': ['front of', 'back of', 'before', 'after'],
    'layer': ['1', '2', 'top', 'bottom', '{number}'],
    'number': ['0', '1', '2', '3', '5', '9', '-1', '40'],
    'logical': ['true', 'false'],
    'range': ['char 1', 'char 3 to 8', 'char 9 to 2', 'line 2', 'line 2 to 3', 'word 2', 'item 2', 'char 5 to -1',
              'line 1 to -1', 'word -1 of line 1', 'char 2 of line 9', 'item -1 of line 9', 'line 4'],
    'text': ["'x'", 'empty', "'one two'", 'return', "'a' & return & 'b'", 'numToCodepoint(128512)',
             'numToCodepoint(1488) & numToCodepoint(1489)', "'tab' & tab & 'tab'"],
    'field property': ['lockText', 'listBehavior', 'multipleHilites', 'nonContiguousHilites', 'sharedText', 'dontWrap',
                       'vGrid', 'hGrid', 'fixedLineHeight', 'vScrollbar', 'traversalOn', 'autoTab', 'cantSelect'],
    'text change': ["set the %s of {range} of field 'F' to '%s'" % tuple(change.split(' ', 1)) for change in (
        'textStyle bold', 'textStyle plain', 'textStyle link', 'textSize 24', 'textColor red', 'textAlign center',
        'listStyle decimal', 'listDepth 2', 'hidden true', 'hidden false', 'imageSource 1', 'metadata m',
        'tabStops 20,40', 'linkText l', 'spaceAbove 6', 'borderWidth 2', 'flagged true', 'textShift 4')],
    'tool': ['pencil', 'brush', 'eraser', 'spray can', 'line', 'rect', 'oval', 'round rect', 'select', 'curve',
             'bucket', 'polygon', 'text', 'browse', 'pointer'],
    'point': ['20,20', '30,30', '60,50', '70,70', '12,12', '-5,40', '200,200'],
    'rect': ['10,10,90,40', '10,10,11,11', '20,20,40,40', '-20,5,40,300', '0,0,0,0', '10,10,74,58'],
    'format': ['PNG', 'JPEG', 'GIF', 'paint'],
    'menu button': ["button 'Popup'", "button 'Option'", "button 'Combo'", "button 'Tabs'"],
    'menu mode': ['popup', 'pulldown', 'option', 'comboBox', 'tabbed', 'cascade', ''],
    'menu text': ["'a' & return & 'b'", 'empty', "'(no' & return & '-' & return & '!cYes/Y' & return & tab & 'sub'",
                  "'x'", "line 1 to 2 of the text of button 'Option'"],
    'a stack': ["stack 'S'", "stack 'S'", "stack 'Sub'", "stack 'Sub'", "stack 'T'"],
    'mode': ['toplevel', 'palette', 'modeless', 'go', 'go', 'topLevel'],
    'stack property': ['destroyStack', 'destroyWindow', 'cantModify', 'visible', 'resizable', 'iconic', 'fullscreen',
                       'dynamicPaths', 'alwaysBuffer'],
}

# What each kind of program does, and how often one of its statements is this one
ALL = (
    (1, 'wait 0 milliseconds with messages'), (1, "set the cNote of {own} to {number}"), (1, 'get the cNote of {own}'),
    (1, "set the behavior of {own} to the long id of {own}"), (1, "send 'mouseUp' to {own}"),
)
CARDS = (
    (5, 'go {card}'), (4, 'start editing {group}'), (4, 'stop editing'), (4, 'place {background} onto {card}'),
    (4, 'remove {background} from {card}'), (4, 'ungroup {group}'), (3, 'group {control} and {control}'),
    (2, 'group {control}'), (3, 'delete {any object}'), (3, 'clone {any object}'), (3, 'copy {any object}'),
    (3, 'cut {any object}'), (5, 'paste'), (2, 'undo'), (4, 'relayer {control} to {side} {control}'),
    (2, 'set the layer of {any object} to {layer}'), (3, 'set the backgroundBehavior of {group} to {logical}'),
    (2, 'choose pointer tool|select {control}'), (1, 'select empty|choose browse tool'), (2, 'create card'),
    (2, 'choose pointer tool|drag from the loc of {control} to {point}'),
    (1, 'choose pointer tool|select {control}|drag from the bottomRight of {control} to {point}'),
    (2, "create group 'new'"), (2, "create button 'in' in {group}"), (2, 'copy {any object} to {place}'),
    (2, "copy {card} to stack 'Sub'"), (1, "save stack 'S' as sFile|revert stack 'S'"),
    (1, "save stack 'S' as sFile|delete stack 'S'|go stack sFile"), (1, "close stack 'S'|go stack 'S'"),
    (1, "clone stack 'S'"), (1, 'move {control} to 50,50 in 1 milliseconds'), (1, 'hide {control}'),
    (1, 'set the id of {control} to {number}000'), (1, 'set the sharedBehavior of {group} to {logical}'),
    (1, 'set the rect of {control} to {rect}'), (1, "set the name of {control} to 'B'"),
    # (With two stacks "S" a dialog could not be closed by its name, so this is not among the windows)
    (1, "create stack 'S'"),
)
FIELDS = (
    (6, "select {range} of field 'F'"), (3, "select after {range} of field 'F'"), (2, "select text of field 'F'"),
    (1, 'select empty'), (4, 'type {text}'), (3, 'type numToChar(8)'), (2, 'type numToChar(127)'), (2, 'type return'),
    (3, 'cut'), (3, 'copy'), (5, 'paste'), (5, 'undo'), (3, 'delete'), (3, "put {text} into {range} of field 'F'"),
    (2, "put {text} after {range} of field 'F'"), (2, "delete {range} of field 'F'"), (2, "put {text} into field 'F'"),
    (1, "put 'zz' into the selection"), (2, "set the htmlText of {range} of field 'F' to '<p><b>n</b></p><p>m</p>'"),
    (8, '{text change}'), (4, "set the {field property} of field 'F' to {logical}"),
    (2, "set the hilitedLines of field 'F' to '{number},{number}'"), (2, 'go {card}'), (1, "find 'e' in field 'F'"),
    (1, "find string 'two'"), (1, "put 'zz' into the foundChunk"), (1, "set the vScroll of field 'F' to 30"),
    (2, "drag from {point} to {point}"), (1, "sort lines of field 'F' descending"),
    (1, "replace 'e' with return in field 'F'"), (1, "set the rtfText of field 'F' to the rtfText of field 'F'"),
    (1, "set the styledText of {range} of field 'F' to the styledText of {range} of field 'F'"),
    (1, "copy {range} of field 'F'"), (1, "delete field 'F'"), (1, "clone field 'F'"), (1, "focus on field 'G'"),
    (1, 'focus on nothing'), (1, "set the width of field 'F' to {number}"), (2, 'arrowKey down'), (1, 'arrowKey up'),
    (1, 'arrowKey left'), (1, 'tabKey'), (1, 'returnKey'),
)
PICTURES = (
    (10, 'choose {tool} tool|drag from {point} to {point}'), (2, 'choose bucket tool|drag from {point} to {point}'),
    (2, "select image 'I'"), (2, "select graphic 'P'"), (2, 'cut'), (2, 'copy'), (3, 'paste'), (3, 'undo'),
    (2, 'delete'), (2, "crop image 'I' to {rect}"), (2, "rotate image 'I' by {number}0"),
    (2, "flip image 'I' horizontal"), (1, "flip image 'I' vertical"), (3, "set the rect of image 'I' to {rect}"),
    (1, "set the width of image 'I' to {number}"), (1, "set the lockLoc of image 'I' to {logical}"),
    (1, "set the imageData of image 'I' to empty"), (2, "set the imageData of image 'I' to the imageData of image 'I'"),
    (1, "set the alphaData of image 'I' to the alphaData of image 'I'"), (1, "set the text of image 'I' to empty"),
    (2, "set the text of image 'I' to sPicture"), (1, "set the fileName of image 'I' to 'nowhere.png'"),
    (3, "export image 'I' to sPicture as {format}"), (1, 'import snapshot from rect 10,10,40,40 of this card'),
    (2, "set the angle of image 'I' to {number}5"), (1, "set the ink of image 'I' to 'srcXor'"),
    (1, "set the frameCount of image 'I' to {number}"), (1, "set the currentFrame of image 'I' to {number}"),
    (1, "set the icon of button 'B' to the id of image 'I'"), (1, "delete image 'I'"), (1, "clone image 'I'"),
    (2, 'go {card}'), (1, 'reset paint'), (1, "set the id of image 'I' to {number}000"),
    (2, "set the points of graphic 'P' to '{point}' & return & '{point}' & return & return & '{point}'"),
    (1, "set the points of graphic 'P' to empty"), (1, "set the style of graphic 'P' to 'curve'"),
    (1, "set the style of graphic 'P' to 'rect'"), (1, "set the rect of graphic 'P' to {rect}"),
    (1, "set the editMode of graphic 'P' to 'polygon'"), (1, "set the fillGradient['type'] of graphic 'P' to 'linear'"),
)
MENUS = (
    (4, 'drag from the loc of {menu button} to {point}'), (1, "drag from the loc of scrollbar 'V' to {point}"),
    (2, 'focus on {menu button}'), (2, "type 'o'"), (2, 'type return'), (1, 'type tab'), (2, 'type numToChar(27)'),
    (2, 'arrowKey down'), (1, 'arrowKey up'), (6, 'set the text of {menu button} to {menu text}'),
    (4, 'set the menuHistory of {menu button} to {number}'), (1, "set the label of {menu button} to 'typed'"),
    (6, "set the menuMode of {menu button} to '{menu mode}'"), (1, "set the style of {menu button} to 'standard'"),
    (1, "set the style of {menu button} to 'menu'"), (2, 'delete {menu button}'), (1, 'clone {menu button}'),
    (1, 'cut {menu button}'), (1, 'copy {menu button}'), (2, 'paste'), (1, 'undo'), (1, "delete scrollbar 'V'"),
    (1, "set the menuName of {menu button} to 'stack ' & quote & 'Sub' & quote"),
    (1, 'set the menuName of {menu button} to empty'), (1, 'disable menuItem 1 of {menu button}'),
    (1, "put 'x' after menuItem 2 of {menu button}"), (1, 'delete menuItem 1 of {menu button}'),
    (1, 'hide {menu button}'), (1, 'disable {menu button}'), (2, 'go {card}'),
    (1, "set the menubar of this stack to 'Bar'"), (1, 'set the menubar of this stack to empty'),
    (2, "set the script of {menu button} to 'on menuPick' & return & 'delete me' & return & 'end menuPick'"),
    (1, "set the thumbPos of scrollbar 'V' to {number}"), (1, "set the style of scrollbar 'V' to 'progress'"),
    (1, 'set the rect of {menu button} to {rect}'), (1, 'set the textSize of {menu button} to {number}'),
    (1, "send 'menuPick x' to {menu button}"), (1, 'set the lockMenus to {logical}'),
)
WINDOWS = (
    (8, '{mode} {a stack}'), (4, 'close {a stack}'), (2, 'hide {a stack}'), (2, 'show {a stack}'),
    (3, "go {a stack} in window 'S'"), (2, 'modal {a stack}'), (2, "sheet stack 'Sub' in stack 'S'"),
    (1, "popup stack 'Sub'"),
    (1, "drawer stack 'Sub' at left of stack 'S'"), (4, 'set the {stack property} of {a stack} to {logical}'),
    (2, "set the style of {a stack} to 'palette'"), (1, "set the style of {a stack} to 'topLevel'"),
    (1, "set the decorations of {a stack} to 'title,close'"), (2, 'set the rect of {a stack} to {rect}'),
    (1, "set the mainStack of stack 'T' to 'S'"), (1, "set the mainStack of stack 'Sub' to 'Sub'"),
    (3, 'delete {a stack}'), (2, 'clone {a stack}'), (1, "set the name of stack 'Sub' to 'T'"),
    (2, "set the defaultStack to 'T'"), (1, "start using stack 'T'"), (1, "stop using stack 'T'"),
    (1, "save stack 'S' as sFile"), (1, "revert stack 'S'"), (1, 'go stack sFile'), (1, "compact stack 'S'"),
    (1, "set the script of {a stack} to 'on closeStack' & return & 'delete me' & return & 'end closeStack'"),
    (1, "set the script of {a stack} to 'on openStack' & return & 'close me' & return & 'end openStack'"),
    (1, 'push card'), (1, 'pop card'), (1, 'go back'), (1, 'go {card} of {a stack}'), (1, "create stack 'U'"),
    (1, 'wait 0 milliseconds with messages'), (1, 'lock screen'), (1, 'unlock screen'),
    (1, "set the fullscreenMode of {a stack} to 'showAll'"), (1, 'set the scaleFactor of {a stack} to 2'),
)
# What a handler does with the object that it is in
ITSELF = (
    (6, 'delete itself'), (2, 'cut itself'), (1, 'copy itself'), (2, 'clone itself'), (2, 'hide itself'),
    (1, "set the name of itself to 'B'"), (1, 'set the id of itself to {number}000'), (1, 'select itself'),
    (1, "set the script of itself to empty"), (1, 'set the layer of itself to {layer}'),
    (1, 'relayer itself to {side} {control}'), (1, 'group itself'), (1, 'ungroup itself'), (1, 'start editing itself'),
    (1, 'remove itself from card 1'), (1, 'place itself onto {card}'), (1, 'close itself'), (1, 'go itself'),
    (1, 'focus on itself'), (1, 'set the rect of itself to {rect}'), (1, 'move itself to 50,50 in 1 milliseconds'),
)
KINDS = {'cards': CARDS, 'fields': FIELDS, 'pictures': PICTURES, 'menus': MENUS, 'windows': WINDOWS}

# The objects that get a handler in each kind of program, and the messages that come to them. (A card
# and the stack get those of the objects in them, too)
OPENING = """openCard closeCard preOpenCard openBackground closeBackground preOpenBackground openControl closeControl
    preOpenControl"""
MOUSE = ' mouseDown mouseUp mouseRelease mouseMove mouseEnter mouseLeave mouseWithin mouseStillDown mouseDoubleDown'
HANDLERS = {
    'cards': (['{control}', '{group}'], OPENING + """ newCard deleteCard newBackground deleteBackground newGroup deleteGroup
        newButton deleteButton newField deleteField newImage deleteImage selectedObjectChanged newTool nameChanged idChanged
        resizeControl moveControl moveStopped undoChanged objectSelectionStarted objectSelectionEnded propertyChanged"""),
    'fields': (["field 'F'", "field 'G'"], OPENING + MOUSE + """ openField closeField exitField textChanged
        selectionChanged keyDown keyUp rawKeyDown rawKeyUp enterInField returnInField tabKey backspaceKey deleteKey arrowKey
        cutKey copyKey pasteKey undoKey commandKeyDown linkClicked dragStart dragMove dragDrop dragEnd dragEnter dragLeave
        focusIn focusOut scrollbarDrag newField deleteField undoChanged"""),
    'pictures': (["image 'I'", "graphic 'P'", "button 'B'"], OPENING + MOUSE + """ newImage deleteImage newGraphic
        deleteGraphic newTool selectedObjectChanged resizeControl resizeControlStarted resizeControlEnded colorChanged
        undoChanged nodeChanged gradientEditStarted gradientEditEnded dragStart dragEnd moveControl"""),
    'menus': (['{menu button}', "scrollbar 'V'"], OPENING + MOUSE + """ menuPick focusIn focusOut keyDown keyUp rawKeyDown
        openField closeField textChanged newButton deleteButton deleteScrollbar scrollbarDrag scrollbarBeginning scrollbarEnd
        scrollbarLineInc scrollbarLineDec scrollbarPageInc scrollbarPageDec arrowKey returnKey enterKey tabKey escapeKey
        nameChanged resizeStack"""),
    'windows': (['{a stack}', 'card 1 of {a stack}'], OPENING + """ openStack closeStack preOpenStack resumeStack
        suspendStack resizeStack moveStack iconifyStack uniconifyStack closeStackRequest saveStackRequest newStack deleteStack
        nameChanged mainStackChanged idChanged updateScreen libraryStack releaseStack reloadStack focusIn focusOut"""),
}


# A value in a statement, where during(3, x) can stand as well
VALUE = re.compile(r"'[^']*'|(?<![\w.'-])-?\d+(?![\w.'])")


class Maker(random_language.Tables):
    """What makes one program"""

    words = WORDS

    def __init__(self, chance, how):
        super().__init__(chance)
        self.how = how
        self.objects = HANDLERS[how][0] + ["stack 'S'", "stack 'S'", 'card 1', 'card 2']
        self.words = dict(WORDS, own=self.objects)
        # How many statements there are that are done during others
        self.during = 0

    def statement(self, own=None):
        """A statement, for a handler with own as the object that it can change, too"""
        statement = self.fill(self.one_of(KINDS[self.how] + ALL), 0)
        if own and self.chance.random() < .4:
            statement = self.fill(self.one_of(ITSELF), 0)
        if self.during and self.chance.random() < .1:
            return 'later %d' % self.number()
        values = list(VALUE.finditer(statement))
        if self.during and values and self.chance.random() < .4:
            value = self.chance.choice(values)
            statement = '%sduring(%d, %s)%s' % (statement[:value.start()], self.number(), value.group(),
                                               statement[value.end():])
        return statement

    def number(self):
        return self.chance.randint(1, self.during)

    def handler(self):
        """A statement that an object does when a message comes"""
        return '%s %s in %s: %s' % (self.chance.choice(['when', 'passing']),
                                    self.chance.choice(HANDLERS[self.how][1].split()),
                                    self.fill(self.chance.choice(self.objects), 0), self.statement(own=True))

    def program(self):
        self.during = self.chance.choice([0, 0, 1, 2, 4])
        return (['during %d: %s' % (number, self.statement()) for number in range(1, self.during + 1)] +
                [self.handler() for _ in range(self.chance.choice([0, 0, 2, 4, 8, 16]))] +
                [self.statement() for _ in range(self.chance.choice([3, 5, 10, 20]))])


def program(seed, number):
    """(how it is run, its lines): the same for the same seed and number, always"""
    chance = random.Random('%s/%s' % (seed, number))
    how = chance.choice(sorted(KINDS) + ['cards'])
    return how, Maker(chance, how).program()


def text_of(how, lines):
    """What the engine is given"""
    return '\n'.join(lines)
