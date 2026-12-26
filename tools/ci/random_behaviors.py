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

"""Makes programs about behaviors at random, for random_programs.py.

There are six buttons, a card and two stacks. A program gives them scripts
and makes some the behavior of others. Then it puts something into the
script locals that each object has of a behavior, and changes all of this:
scripts are set again, with the preserveVariables and without, behaviors are
taken away, and objects are deleted, copied, renamed and opened from a file.
Much of it happens in the middle of a behavior's own handlers.

A program is a list of lines for random-behaviors.livecodescript, which says
what each of them does. "|" in a script is the end of a line, and "'" a quote.
At its end it tells what every object has in these variables."""

import random

import random_language

# The script that runs the programs, in this folder
RUNNER = 'random-behaviors.livecodescript'

LOCALS = ['sOne', 'sTwo', 'sSix', 'sTen']

# The handlers of a script. {x} is one of its script locals, and "runOp" does one more
# step of the program, there and then.
HANDLERS = {
    'doWithin': ["put 'w' & the length of pOp into {x}", "dispatch 'runOp' to stack 'Runner' with pOp",
                 "dispatch 'tell' to stack 'Runner' with 'within', {x}"],
    'byRef': ["put 'r1' into {x}", 'changes {x}, pOp', "dispatch 'tell' to stack 'Runner' with 'byRef', {x}"],
    'counted': ['local tTurns', 'repeat with {x} = 1 to 3', "dispatch 'runOp' to stack 'Runner' with pOp",
                "dispatch 'tell' to stack 'Runner' with 'counted', {x}", 'add 1 to tTurns',
                'if tTurns > 4 then exit repeat', 'end repeat'],
    'eachOne': ["repeat for each {chunk} {x} in 'x,y,z'", "dispatch 'runOp' to stack 'Runner' with pOp",
                "dispatch 'tell' to stack 'Runner' with 'eachOne', {x}", 'end repeat'],
    'waits': ["put 'v' into {x}", "dispatch 'later' to stack 'Runner' with pOp",
              'wait 3 milliseconds with messages', "dispatch 'tell' to stack 'Runner' with 'waits', {x}"],
}
FUNCTIONS = [
    ['on changes @pX, pOp', "put 'c' after pX", "dispatch 'runOp' to stack 'Runner' with pOp", "put 'd' after pX",
     'end changes'],
    ['function added pOp', "put 'x' into {x}", 'put handled(pOp) after {x}', 'return {x}', 'end added'],
    ['function handled pOp', "dispatch 'runOp' to stack 'Runner' with pOp", 'return the length of pOp',
     'end handled'],
]


class Maker(random_language.Tables):
    """What makes one program"""

    words = {
        'button': ['o1', 'o2', 'o3', 'o4', 'o5', 'o6'],
        'stack': ['t1', 't2'],
        'chunk': ['item', 'word', 'char'],
        'local': LOCALS,
        'value': ['1', '22', 'text', 'a,longer,text,with,items'],
        'start value': ['one', 'two', '', '3', 'a longer text for a start'],
        'keep': ['keep', 'keep', '-'],
        'name': ['x1', 'x2', 'x3'],
        'number': ['5001', '5002', '5003'],
        'stacks': ['t1 t2', 't2 t1', 't1 t1', 't2 t2'],
    }
    expressions = {
        # Four of the buttons are in most of what happens
        'object': (((65, 'o1'), (65, 'o2'), (65, 'o3'), (65, 'o4'), (28, '{button}'), (28, 't1'), (28, 't2'),
                    (28, 'c1')),),
        # A step, and one that happens in the middle of a handler
        'step': (
            ((28, 'behavior {object} {object}'), (4, 'nobehavior {object}'), (36, 'script {object} {keep} {script}'),
             (4, 'noscript {object}'), (28, 'putIn {object} {local} {value}'), (10, 'state'), (4, 'value {object}'),
             (4, 'valueWrong {object}'), (4, 'send {object}'), (4, 'sendWrong {object}'), (4, 'sendLater {object}'),
             (6, 'delete {button}'), (6, 'make {button}'), (6, 'copy {button} {button}'),
             (4, 'rename {stack} {name}'), (4, 'reopen {stack}'), (2, 'group {stack}'),
             (3, 'newid {button} {number}'), (2, 'takeid {button} {button} {number}'), (1, 'close {stack}'),
             (1, 'main {stacks}'), (1, 'paste {button} {stack}'), (1, 'clone {stack}'), (3, 'same {object}')),
            ((66, '{step.}'), (7, 'doWithin {object} {step}'), (7, 'byRef {object} {step}'),
             (7, 'counted {object} {step}'), (3, 'eachOne {object} {step}'), (3, 'added {object} {step}'),
             (4, 'waits {object} {step}'))),
    }

    def make(self, kind, depth):
        return self.script() if kind == 'script' else super().make(kind, depth)

    def script(self):
        """A script with some script locals, on one line"""
        locals_ = self.chance.sample(LOCALS, self.chance.choice([0, 1, 1, 2, 2, 3, 4]))
        # (With many others in front of one, its place among them is another one)
        others = ['sX%d' % number for number in range(self.chance.choice([0, 0, 0, 0, 1, 3, 40]))]
        at = self.chance.randrange(len(locals_) + 1)
        rest = locals_[:at] + others + locals_[at:]
        lines = []
        while rest:
            count = self.chance.choice([1, 1, 2, 3])
            lines.append('local ' + ', '.join(
                name if self.chance.random() < .7 else self.fill(name + " = '{start value}'", 0)
                for name in rest[:count]))
            rest = rest[count:]
        for line in ('constant kC = 5', 'global gC'):
            if self.chance.random() < .1:
                lines.insert(self.chance.randrange(len(lines) + 1), line)
        x = self.chance.choice(locals_) if locals_ else 'tX'

        def filled(handler):
            handler = [line.replace('{x}', x) for line in handler]
            if not locals_:
                handler.insert(1, 'local tX')
            return [self.fill(line, 0) for line in handler]

        handlers = [filled(function) for function in FUNCTIONS]
        for name, body in HANDLERS.items():
            passes = ['pass ' + name] if self.chance.random() < .5 else []
            handlers.append(filled(['on %s pOp' % name] + body + passes + ['end ' + name]))
        handlers.append(['on putIn pName, pValue'] +
                        ["if pName is '%s' then put pValue into %s" % (name, name) for name in locals_] +
                        (['pass putIn'] if self.chance.random() < .5 else []) + ['end putIn'])
        handlers.append(['function kept', 'return ' + (
            " & '/' & ".join("'%s=' & %s" % (name, name) for name in sorted(locals_)) or "'none'"), 'end kept'])
        for kind in ('before', 'after'):
            if self.chance.random() < .25:
                name = self.chance.choice(['doWithin', 'byRef', 'counted'])
                handlers.append(filled([
                    '%s %s pOp' % (kind, name), "put '%s' after {x}" % kind[0],
                    "if the length of pOp mod 3 is %d then dispatch 'runOp' to stack 'Runner' with pOp"
                    % self.chance.randrange(3), "put '.' after {x}",
                    "dispatch 'tell' to stack 'Runner' with '%s %s', {x}" % (kind, name), 'end ' + name]))
        self.chance.shuffle(handlers)
        if self.chance.random() < .05:
            handlers.append(['on wrong', 'if', 'end wrong'])
        return '|'.join(lines + [line for handler in handlers for line in handler])


def program(seed, number):
    """(how it is run, its lines): the same for the same seed and number, always"""
    maker = Maker(random.Random('%s/%s' % (seed, number)))
    lines = []
    for _ in range(maker.chance.choice([1, 2, 3])):
        behavior = maker.fill(maker.chance.choice(['{object}', 'o3', 'o4', 't2']), 0)
        lines.append(maker.fill('script %s - {script}' % behavior, 0))
        for _ in range(maker.chance.choice([1, 2, 3])):
            lines.append(maker.fill('behavior {object} %s' % behavior, 0))
    for _ in range(maker.chance.choice([5, 10, 20, 30])):
        lines.append(maker.make('step', 2))
    return 'steps', lines


def text_of(how, lines):
    """What the engine is given"""
    return '\n'.join(lines)
