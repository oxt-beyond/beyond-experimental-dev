#!/usr/bin/env python3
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

"""Makes programs of the script language at random, for random_programs.py.

A program puts values into five variables, changes them with the commands and
the functions of the language, and tells what they hold at its end. It has
loops, and none of them goes on for ever; it has errors, and most are caught.
What it is made of is in tables: to try something new, add a line."""

import random
import re

# The script that runs the programs, in this folder
RUNNER = 'random-language.livecodescript'

# The variables of a program. What they hold at its end is what it gives.
VARIABLES = ('tA', 'tB', 'tC', 'tD', 'tE')

# What a program is made of. A word in braces in one of the tables below stands
# for one of these, each time for another one.
WORDS = {
    'variable': VARIABLES,
    'small': '1 2 3 -1 -2 0 4 5 6 10'.split(),
    'integer': '0 1 -1 2 3 4 5 7 10 12 100 255 256 1000 65535 65536 2147483647 2147483648 -2147483648 '
               '4294967295 4294967296 9007199254740993 123456789012'.split(),
    'real': '0.5 -0.5 1.5 2.5 2.25 3.14159 -7.75 1e10 1e-10 1.0 100.0 1e308 0.1 0.000001 1234567.891 '
            '99999.5 1e15 1e16 1e21'.split(),
    # What may be a number, and what looks like one
    'number text': ['"010"', '"0x1F"', '" 12 "', '"1e3"', '"1."', '".5"', '"+5"', '"--5"', '"1,5"', '"12abc"',
                    '"inf"', '"nan"', '"-0"', '"0b11"', '"1 2"', '"1e"', '"0x"', '"- 3"', '"12"', '"-3"',
                    '"4.50"', '"1e400"', '"\u0663"'],
    'short text': [
        '""', '"a"', '"abc"', '"ABC"', '"aBcAbC"', '"Hello World"', '"the quick brown fox jumps"', '"a,b,c"',
        '"a,,b,"', '"3,1,2"', '"10,9,8.5,11"', '"b,a,C,B,c"', '"  two  words "', '"x=1;y=2"', '"[a-c]+"',
        '"a*"', '"*b*"', '"?"', '"true"', '"FALSE"', '"yes"', '"1,2"', '"10,10,50,60"', '"red"', '"#FF8800"',
        '"key"', '"255,0,10"', '"1/2/2020"', '"\'"', '"a\\b"', '"%d"', '","', '";"', '" "',
        '"One. Two! Three?"',
        # Accents, other scripts, and characters outside of the first 65,536
        '"\u00e9t\u00e9"', '"Stra\u00dfe"', '"\u65e5\u672c\u8a9e \u30c6\u30ad\u30b9\u30c8"', '"a\U0001f600b"',
        '"\u00e9x"', '"\u0130i"', '"\ufb01"', '"\u00e9\u00e0\u00fc,\u00f1,\u00e7"', '"\ufeffx"', '"z,y\u0301,x"',
        '"\u03a9\u2248\u00e7\u221a"', '"\u2018q\u2019 \u20ac5"', '"\u20ac"',
        '{split letter}'],
    # Letters that are two characters or three when texts are compared, the letters
    # that these belong to, and emoji that are a part of another one
    'split letter': [
        '"x\ufb2ay\u05e9"', '"\u05e9\u05c1"', '"\ufb2a"', '"\u05e9"', '"\u05c1a"', '"\u0958,\u0915"',
        '"\u0915\u093c"', '"\u0344"', '"a\u0308\u0301"', '"\U0001d15e a"', '"\U0001d157\U0001d165"',
        '"\U0001f468\u200d\U0001f469,\U0001f468"', '"\U0001f468"', '"\U0001f1e9\U0001f1ea\U0001f1e9"',
        '"\u212b\u00c5\u00e5"', '"q\u0301q"', '"\u017f\u1e9e\u00df"', '"\u0345\u03b9"'],
    'long text': [
        '("one" & return & "two" & return & "three")', '("b 2" & return & "a 10" & return & "c 1" & return)',
        '("k1=v1" & return & "k2=v2" & return & "k1=v3")', '(return & return & "x")',
        '("p,3" & return & "q,1" & return & "r,2")', '("a" & tab & "b" & return & "c" & tab & "d")',
        '("A" & return & "b" & return & "a" & return & "B")', '("x y" && quote & "in quotes" & quote && "z")',
        '("a\\nb" & crlf & "c")', '(numToChar(0) & "nul" & numToChar(0))',
        '("1" & return & "2" & return & "10" & return & "-3")'],
    'constant': 'empty space return tab comma quote null colon slash backslash linefeed formfeed cr pi true '
                'false up ten zero one five'.split(),
    'true or false': ['true', 'false', '"TRUE"', '"false"', 'not true', 'not false', 'tA', 'tB'],
    'chunk': ['char', 'word', 'item', 'line', 'character', 'token'],
    'any chunk': ['char', 'character', 'word', 'item', 'line', 'token', 'sentence', 'paragraph', 'trueWord',
                  'segment', 'codepoint', 'codeunit', 'byte'],
    'first': ['first', 'second', 'third', 'fourth', 'fifth', 'last', 'middle', 'tenth'],
    'regular expression': ['"a"', '"[a-c]+"', '"(\\w+) (\\w+)"', '"^(.)(.*)$"', '"b*"', '"(?i)ABC"', '"\\d+"',
                           '"(a)|(b)"', '"["', '"."', '"^$"', '"\\s"', '"(o)(.)"'],
    'encoding': ['"utf-8"', '"utf-16"', '"utf-16le"', '"utf-32"', '"native"', '"ascii"', '"iso-8859-1"',
                 '"CP1252"', '"macroman"', '"nothing"'],
    'number format': ['"0.00"', '"#.####"', '"000"', '"0.########"', '"0"', '"#"', '"0.0000000000000000"',
                      '"x"', '""'],
    'function': 'abs round trunc sqrt exp exp1 exp2 exp10 ln ln1 log2 log10 sin cos tan asin acos atan floor '
                'ceil'.split(),
    'function of many': 'min max sum average avg median stdDev popStdDev variance popVariance geometricMean '
                        'harmonicMean aveDev sampStdDev arithmeticMean'.split(),
    'offset': 'offset itemOffset lineOffset wordOffset tokenOffset codepointOffset codeunitOffset byteOffset '
              'sentenceOffset paragraphOffset trueWordOffset'.split(),
    'arithmetic': '+ - * / mod div wrap ^ bitAnd bitOr bitXor'.split(),
    'compare': ['=', '<>', '<', '>', '<=', '>=', 'is', 'is not'],
    'type': ['a number', 'an integer', 'a boolean', 'a point', 'a rect', 'a date', 'a color', 'an array',
             'strictly an integer', 'strictly a real', 'strictly a boolean', 'strictly a string',
             'strictly a binary string', 'strictly nothing', 'strictly an array', 'an ascii string'],
    'of': ['of', 'in'],
    'into': ['into', 'into', 'into', 'before', 'after'],
    'code': ['65', '97', '233', '255', '0', '300', '-1', '10', '8364', '128512', '65.6'],
    'number of format': ['%d', '%5d', '%-5d|', '%05d', '%.2f', '%8.3f', '%x', '%X', '%o', '%c', '%e', '%g', '%%',
                         '%i', '%u', '%+d'],
    'text of format': ['%s', '%10s', '%-10s|', '%.3s'],
    'base': ['10', '2', '16', '36', '1', '37'],
    'form': ['"NFC"', '"NFD"', '"NFKC"', '"NFKD"', '"x"'],
    'one text to another': [
        'toUpper', 'toLower', 'upper', 'lower', 'base64Encode', 'base64Decode', 'urlEncode', 'urlDecode',
        'md5Digest', 'sha1Digest', 'uniEncode', 'uniDecode', 'macToISO', 'ISOToMac'],
    'has': ['contains', 'is in', 'is not in', 'begins with', 'ends with'],
    'place text': ['"1,2"', '"20,20"', '"10,10"', '{text.}'],
    'rectangle text': ['"10,10,50,60"', '"0,0,1,1"', '{text.}'],
    'value of': ['"1+2"', '"tA"', '"tB & 3"', '"item 2 of tA"', '"1 +"', '"twice(4)"', '"(((1)))"', '{text}'],
    'merged': ['"a[[1+2]]b"', '"[[tA]]-[[tB]]"', '"<?return 5?>"', '"[[ [[ ]]"', '{text.}'],
    'key': ['1', '2', '3', '"key"', '"a"', '"b"', '"x"', '0', '1.0', '"1"', '{variable}', '{short text}', '"K1"',
            '"k1"', '(1+1)'],
    'list text': ['"a,b,c"', '"k1=v1,k2=v2"', '"3,1,2"', '"x"', '"a=1,b=2,A=3"', '{short text}'],
    'list delimiter': ['comma', 'comma and "="', '{delimiter} and {delimiter}'],
    'delimiter': ['comma', 'return', 'tab', 'space', '";"', '"="', '"ab"', '"\u00e9"', 'empty', '"a"',
                  '"\U0001f600"', '{split letter}', '{split letter}'],
    'pattern': ['"a*"', '"*b*"', '"?"', '"[a-c]*"', '"*,*"', '"(a|b)"', '{text.}'],
    'filtered': ['with', 'without', 'matching', 'not matching', 'matching wildcard', 'matching pattern',
                 'without pattern', 'not matching regex pattern'],
    'sorted': ['lines', 'items'],
    'order': ['', ' ascending', ' descending'],
    'as': ['', ' text', ' numeric', ' international', ' dateTime'],
    'date': ['seconds', 'dateItems', 'short date', 'long date', 'long time', 'internet date', 'english date',
             'abbr date and short time'],
    'done': ['"put 3 into tC"', '"add 1 to tA"', '"put tB & 7 into tNew" & return & "put tNew into tD"', '"x y z"',
             '"if true then" & return & "put 1 into tE" & return & "end if"', '"return 5"', '{text.}'],
}

# The expressions: how often each is taken, and how it is written. A word in braces is
# another one of its kind, a level less deep; with a full stop behind it, it is one of
# the first of the two tables, whose expressions lead no further.
EXPRESSIONS = {
    'number': (
        ((45, '{small}'), (15, '{integer}'), (15, '{real}'), (7, '{number text}'), (18, '{variable}')),
        ((33, '({number} {arithmetic} {number})'), (4, '(- ({number}))'), (4, '(bitNot ({number}))'),
         (7, '{function}({number})'), (7, 'the {function} of ({number})'), (4, '{function of many}({text})'),
         (4, '{function of many}({number},{number},{number})'), (4, 'round({number},{small})'),
         (1, 'annuity({number},{number})'), (1, 'compound({number},{number})'), (1, 'atan2({number},{number})'),
         (1, 'statRound({number},{number})'), (3, 'length({text})'), (3, 'the number of chars of {text}'),
         (9, 'the number of {any chunk}s {of} {text}'), (5, '{offset}({text},{text})'),
         (2, '{offset}({text},{text},{small})'), (1, 'charToNum({text})'), (1, 'nativeCharToNum({text})'),
         (1, 'codepointToNum({text})'), (1, 'byteToNum({text})'), (4, 'the number of elements {of} {variable}'))),
    'text': (
        ((50, '{short text}'), (15, '{long text}'), (10, '{constant}'), (2, '{integer}'), (2, '{real}'),
         (1, '{number text}'), (20, '{variable}')),
        ((12, '({text} & {text})'), (6, '({text} && {text})'), (25, '({part} {of} {text})'),
         (14, '{one text to another}({text})'), (2, 'the toUpper of {text}'), (2, 'numToChar({code})'),
         (2, 'numToCodepoint({code})'), (1, 'numToByte({code})'), (1, 'numToNativeChar({code})'),
         (6, 'replaceText({text},{regular expression},{text.})'), (5, 'format("{number of format}",{number})'),
         (2, 'format("{text of format}",{text})'), (4, 'baseConvert({number},{base},{base})'),
         (1, 'decompress(compress({text}))'), (4, 'textEncode({text},{encoding})'),
         (3, 'textDecode({text},{encoding})'), (2, 'normalizeText({text},{form})'), (3, 'value({value of})'),
         (3, 'merge({merged})'), (3, 'keysOf({variable})'), (3, '{variable}[{key}]'))),
    'truth': (
        ((1, '{true or false}'),),
        ((24, '({number} {compare} {number})'), (18, '({text} {compare} {text})'), (6, '({truth} and {truth})'),
         (6, '({truth} or {truth})'), (4, '(not {truth})'), (14, '({text} {has} {text})'),
         (7, '({any} is {type})'), (6, '({any} is not {type})'),
         (4, '({text.} is among the {any chunk}s of {text})'),
         (3, '({text.} is not among the {any chunk}s of {text})'), (2, '({key} is among the keys of {variable})'),
         (2, '({place text} is within {rectangle text})'), (1, 'matchText({text},{regular expression})'),
         (1, 'matchChunk({text},{regular expression})'), (1, 'matchText({text},{regular expression},tD,tE)'),
         (1, 'matchChunk({text},{regular expression},tD,tE)'))),
    'any': (
        ((40, '{number.}'), (40, '{text.}'), (15, '{truth.}'), (5, '{variable}[{key}]')),
        ((40, '{number}'), (40, '{text}'), (12, '{truth}'), (1, '{variable}'), (2, '{variable}[{key}]'),
         (1, '{variable}[{key}][{key}]'), (1, 'twice({number})'), (2, 'joined({text},{number})'),
         (1, 'depth({small})'))),
    # What a value is put into
    'place': (
        ((45, '{variable}'), (20, '{variable}[{key}]'), (5, '{variable}[{key}][{key}]'),
         (20, '{part} of {variable}'), (10, '{part} of {variable}[{key}]')),),
}

# The statements that stand on a line of their own
STATEMENTS = (
    (270, 'put {any} {into} {place}'),
    (20, 'add {number} to {place}'), (20, 'subtract {number} from {place}'),
    (15, 'multiply {place} by {number}'), (15, 'divide {place} by {number}'),
    (15, 'delete {part} of {variable}'), (15, 'delete variable {variable}'),
    (15, 'delete variable {variable}[{key}]'),
    (40, 'replace {text.} with {text.} in {variable}'),
    (20, 'sort {sorted} of {variable}{order}{as}'), (15, 'sort {sorted} of {variable}{order}{as} by {part} of each'),
    (10, 'sort {sorted} of {variable}{order}{as} by the length of each'),
    (5, 'sort {sorted} of {variable}{order}{as} by twice(each)'),
    (15, 'filter {variable} {filtered} {pattern}'), (15, 'filter lines of {variable} {filtered} {pattern}'),
    (10, 'filter items of {variable} {filtered} {pattern} into {variable}'),
    (15, 'split {variable} by {delimiter}'), (15, 'split {variable} by {delimiter} and {delimiter}'),
    (10, 'split {variable} using {delimiter} as set'), (10, 'split {variable} by row'),
    (10, 'split {variable} by column'),
    (10, 'combine {variable} using {delimiter} and {delimiter}'), (10, 'combine {variable} using {delimiter}'),
    (10, 'combine {variable} using {delimiter} as set'), (5, 'combine {variable} by row'),
    (5, 'combine {variable} by column'),
    (15, 'union {variable} with {variable}'), (10, 'intersect {variable} with {variable}'),
    (5, 'union {variable} with {variable} recursively'),
    (12, 'set the itemDelimiter to {delimiter}'), (12, 'set the lineDelimiter to {delimiter}'),
    (6, 'set the columnDelimiter to {delimiter}'), (6, 'set the rowDelimiter to {delimiter}'),
    (8, 'set the caseSensitive to {truth.}'), (6, 'set the wholeMatches to {truth.}'),
    (6, 'set the numberFormat to {number format}'), (4, 'set the convertOctals to {truth.}'),
    (4, 'set the formSensitive to {truth.}'), (4, 'set the useUnicode to {truth.}'),
    (40, 'get {any}'),
    (3, 'swap tA,tB'), (3, 'swap tC,tA[1]'), (3, 'grow tB'), (3, 'grow tA["key"]'), (3, 'answers {any}'),
    (3, 'answersFor "value",{any}'), (3, 'answersFor "error",{any}'), (3, 'put the result into tC'),
    (3, 'put it into tD'), (3, 'put the itemDelimiter & the lineDelimiter into tE'),
    (20, 'do {done}'), (6, 'throw {text.}'), (15, 'convert {variable} to {date}'),
)

# The ones that others stand in. {block} is one to three of them
BLOCKS = (
    (3, 'if {truth} then put {any} into {variable} else put {any} into {variable}'),
    (3, 'if {truth} then\n{block}\nend if'),
    (2, 'if {truth} then\n{block}\nelse\n{block}\nend if'),
    (1, 'if {truth} then\n{block}\nelse if {truth} then\n{block}\nend if'),
    (1, 'switch\n   case {truth}\n{block}\n      break\n   case {truth}\n{block}\n   default\n{block}\nend switch'),
    (1, 'switch {any}\n   case {any}\n   case {any}\n{block}\n      break\n   case {any}\n{block}\nend switch'),
    (1, 'try\n{block}\ncatch tE\n{block}\nend try'),
    (1, 'try\n{block}\n   throw {text.}\ncatch tE\n{block}\nfinally\n{block}\nend try'),
)
# {loop} is a new variable, and {held back} ends a loop that goes on too long, or whose
# texts grow with each turn
LOOPS = (
    (2, 'repeat with {loop} = {small} to {small}\n{held back}\n   put {loop} & "." after tE\n{block}\n'
        'end repeat'),
    (1, 'repeat with {loop} = {small} down to {small} step {small}\n{held back}\n   put {loop} & "." after tE\n'
        '{block}\nend repeat'),
    (3, 'repeat for each {any chunk} {loop} in {text}\n{held back}\n   put {loop} & "." after tE\n{block}\n'
        'end repeat'),
    (1, 'repeat for each key {loop} in {variable}\n{held back}\n   put {loop} & "." after tE\n{block}\n'
        'end repeat'),
    (1, 'repeat for each element {loop} in {variable}\n{held back}\n   put {loop} & "." after tE\n{block}\n'
        'end repeat'),
    (1, 'repeat {small} times\n{held back}\n{block}\n   if {truth} then exit repeat\n{block}\nend repeat'),
    (1, 'repeat until the length of tE > {small}\n{held back}\n{block}\n   if {truth} then next repeat\n'
        '   put "+" after tE\nend repeat'),
)
HELD_BACK = 'if turns(%s) > 200 then exit repeat' % ' & '.join(VARIABLES)

# What goes into a program whose text is changed in one place
ANY_WORD = '''( ) " [ ] { -- /* */ # \\ end of the each in to @ & --[[ , ; < = if repeat then else it me 1 $ ? . ..'''.split()

WORD = re.compile(r'\{([a-z ]+)(\.?)\}')
CHUNKS_BY_SIZE = ['byte', 'codeunit', 'codepoint', 'char', 'token', 'word', 'trueWord', 'item', 'line', 'sentence',
                  'paragraph']
OTHER_NAMES = {'character': 'char', 'segment': 'word'}


class Tables:
    """What makes something of tables like these, always the same for the same random numbers"""

    words = {}
    expressions = {}

    def __init__(self, chance):
        self.chance = chance

    def one_of(self, table):
        """One line of a table, each as often as its number says"""
        at = self.chance.randrange(sum(line[0] for line in table))
        for line in table:
            at -= line[0]
            if at < 0:
                return line[1]
        raise AssertionError(table)

    def fill(self, text, depth):
        """The text with something in the place of each word in braces"""
        return WORD.sub(lambda word: self.make(word.group(1), 0 if word.group(2) else depth), text)

    def make(self, kind, depth):
        """One word or expression of a kind"""
        if kind in self.words:
            return self.fill(self.chance.choice(self.words[kind]), depth)
        tables = self.expressions[kind]
        if len(tables) == 1 or (depth > 0 and self.chance.random() >= .25):
            return self.fill(self.one_of(tables[-1]), depth - 1)
        return self.fill(self.one_of(tables[0]), 0)


class Maker(Tables):
    """What makes one program"""

    words = WORDS
    expressions = EXPRESSIONS

    def __init__(self, chance):
        super().__init__(chance)
        self.loops = 0
        self.loop_count = 0

    def make(self, kind, depth):
        return self.part(depth) if kind == 'part' else super().make(kind, depth)

    def part(self, depth):
        """One or two chunks, such as "char 2 to 3 of the last word" """
        parts = {}
        for _ in range(self.chance.randint(1, 2)):
            chunk = self.make('chunk' if self.chance.random() < .75 else 'any chunk', 0)
            how = self.chance.random()
            if how < .2:
                text = self.fill('the {first} ' if how < .1 else '{first} ', 0) + chunk
            else:
                text = chunk + ' ' + self.make('small' if self.chance.random() < .8 else 'number', min(depth, 1))
                text += ' to ' + self.make('small', 0) if how > .6 else ''
            parts[CHUNKS_BY_SIZE.index(OTHER_NAMES.get(chunk, chunk))] = text
        # What is smaller comes first, and no chunk twice, or it does not compile. (That
        # it does not is something to try as well, now and then)
        order = sorted(parts, reverse=self.chance.random() > .97)
        return ' of '.join(parts[size] for size in order)

    def block(self, depth):
        return [line for _ in range(self.chance.randint(1, 3)) for line in self.statement(depth)]

    def statement(self, depth):
        """The lines of one statement, and of those that stand in it"""
        how = self.chance.random()
        if depth > 0 and how < .1 and self.loops < 2:
            table = LOOPS
        elif depth > 0 and how < .22:
            table = BLOCKS
        else:
            return [self.fill(self.one_of(STATEMENTS), 2)]
        text = self.one_of(table)
        if table is LOOPS:
            self.loops += 1
            self.loop_count += 1
            text = text.replace('{loop}', 'i%d' % self.loop_count)
        lines = []
        for line in text.split('\n'):
            if line == '{block}':
                lines += ['   ' + inner for inner in self.block(depth - 1)]
            elif line == '{held back}':
                lines.append('   ' + HELD_BACK)
            else:
                lines.append(self.fill(line, 1))
        if table is LOOPS:
            self.loops -= 1
        return lines

    def damaged(self, lines):
        """The program with one place of its text changed"""
        text = '\n'.join(lines)
        words = list(re.finditer(r'\w+|[^\w\s]|\n', text))
        at, other = self.chance.choice(words), self.chance.choice(words)
        new = self.chance.choice(['', other.group(0), other.group(0) + ' ' + at.group(0),
                                  self.chance.choice(ANY_WORD) + ' ' + at.group(0)])
        return (text[:at.start()] + new + text[at.end():]).split('\n')


# How often a program's text is changed in one place, so that most of these do not compile
DAMAGED = .1


def program(seed, number):
    """(how it is run, its lines): the same for the same seed and number, always

    It is a handler of an object with variables of its own ("handler") or of the
    script ("script"), or it is given to "do"."""
    chance = random.Random('%s/%s' % (seed, number))
    maker = Maker(chance)
    how = chance.choice(['do', 'script', 'script', 'handler', 'handler', 'handler', 'handler'])
    statements = []
    for variable in VARIABLES:
        value = chance.random()
        if value < .75:
            statements.append([maker.fill('put {any} into ', 1) + variable])
        elif value < .9:
            statements.append([maker.fill('put {list text} into %s' % variable, 0)])
            statements.append([maker.fill('split %s by {list delimiter}' % variable, 0)])
    for _ in range(chance.randint(2, 7)):
        statements.append(maker.statement(2))
    lines = []
    for statement in statements:
        if how == 'handler':
            # Each on its own: what fails does not end the program
            lines += ['try'] + ['   ' + line for line in statement] + ['catch tError', '   tell "error", tError',
                                                                       'end try']
        else:
            lines += statement
    if chance.random() < DAMAGED:
        lines = maker.damaged(lines)
    return how, lines


def text_of(how, lines):
    """What the engine is given: the lines, and those that tell what the program gives"""
    if how == 'do':
        return '\n'.join(lines)
    variables = ', '.join(VARIABLES)
    start = ['local ' + variables, 'on theProgram']
    if how == 'handler':
        start = ['on theProgram', '   local %s, tError' % variables]
    telling = ['tell "the result", the result', 'tell "it", it'] + ['tell "%s", %s' % (v, v) for v in VARIABLES]
    return '\n'.join(start + ['   ' + line for line in lines + telling] + ['end theProgram'])
