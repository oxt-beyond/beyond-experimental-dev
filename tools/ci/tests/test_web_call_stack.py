#!/usr/bin/env python3
# Copyright (C) 2026 OXT-Beyond contributors.
#
# This file is part of OXT-Beyond.
#
# OXT-Beyond is free software; you can redistribute it and/or modify it
# under the terms of the GNU General Public License v3 as published by the
# Free Software Foundation.
#
# OXT-Beyond is distributed in the hope that it will be useful, but
# WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General
# Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.

"""How the web engine tries how much of the browser's stack is left
(OXTEmscriptenAsyncTryStack in engine/src/em-async.js, for
engine/src/em-callstack.cpp). Run in Node with a stand-in for the engine's
function:

- a function that calls itself until the stack is full comes back to the
  engine as any other does, with Chrome's and Safari's error and with
  Firefox's;
- it gets the number of calls that it is asked for;
- any other error still goes to the page: it would be a fault of the engine.

And what the engine makes of it (engine/src/em-callstack.cpp), compiled with a
stand-in for the browser, whose stack is as large as the test says: how much it
keeps free for the last handler in a computer's browser and on an iPhone.

The web engine itself is tested by tools/ci/web_tests.py
(tests/lcs/core/execution/recursion-depth.livecodescript) and, with a phone's
stack, by tools/ci/mobile_web_check.py (mwcCalls). Skipped where Node, or the
compiler, is missing."""

import json
import os
import shutil
import subprocess
import sys
import tempfile
import unittest

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.dirname(os.path.dirname(CI))
LIBRARY = os.path.join(REPO, 'engine', 'src', 'em-async.js')

NODE_HARNESS = r'''
const fs = require('fs');
const lib = {};
global.LibraryManager = { library: lib };
global.mergeInto = (target, obj) => Object.assign(target, obj);
eval(fs.readFileSync(process.argv[2], 'utf8'));
const out = {};
const tryWith = (engine, calls) => {
    let called = null;
    global.Module = { ccall: (name, type, types, args) => {
        called = [name, args];
        return engine(...args);
    } };
    try {
        lib.OXTEmscriptenAsyncTryStack(calls);
        return { called, thrown: null };
    } catch (e) {
        return { called, thrown: e.name };
    }
};
let deep = 0;
const fill = (calls) => { deep++; if (deep < calls) fill(calls); return deep; };
out.enough = tryWith(fill, 100);
out.enough.deep = deep;
deep = 0;
out.full = tryWith(fill, 1e9);
out.full.deep = deep > 1000 && deep < 1e9;
class InternalError extends Error {}
InternalError.prototype.name = 'InternalError';
out.firefox = tryWith(() => { throw new InternalError('too much recursion'); }, 100);
out.other = tryWith(() => { throw new TypeError('not a function'); }, 100);
out.trap = tryWith(() => { throw new WebAssembly.RuntimeError('unreachable'); }, 100);
console.log(JSON.stringify(out));
'''


class TryStack(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.result = None
        node = shutil.which('node')
        if not node:
            return
        with tempfile.TemporaryDirectory() as work:
            harness = os.path.join(work, 'harness.js')
            with open(harness, 'w', encoding='utf-8') as f:
                f.write(NODE_HARNESS)
            proc = subprocess.run([node, harness, LIBRARY], capture_output=True, text=True, timeout=60)
        if proc.returncode != 0:
            raise AssertionError(proc.stdout + proc.stderr)
        cls.result = json.loads(proc.stdout.strip().splitlines()[-1])

    def setUp(self):
        if self.result is None:
            self.skipTest('no Node')

    def test_it_asks_the_engine_for_that_many_calls(self):
        self.assertEqual(self.result['enough'], {
            'called': ['OXTEmscriptenAsyncFillStack', [100]], 'thrown': None, 'deep': 100})

    def test_a_full_stack_comes_back(self):
        self.assertIsNone(self.result['full']['thrown'])
        self.assertTrue(self.result['full']['deep'])

    def test_a_full_stack_comes_back_in_firefox(self):
        self.assertIsNone(self.result['firefox']['thrown'])

    def test_any_other_error_goes_to_the_page(self):
        self.assertEqual(self.result['other']['thrown'], 'TypeError')
        self.assertEqual(self.result['trap']['thrown'], 'RuntimeError')


# What em-callstack.cpp takes from the engine's headers
PREFIX = r'''
#include <stdint.h>
#include <stddef.h>
#define OXT_DLLEXPORT_DEF
template <class T, class U> inline T OXTMin(T a, U b) { return a < b ? a : T(b); }
template <class T, class U> inline T OXTMax(T a, U b) { return a > b ? a : T(b); }
extern "C" void OXTEmscriptenAsyncTryStack(uint32_t p_calls);
void OXTEmscriptenAsyncYielded(void);
uint32_t OXTCallStackGetTaken(void *p_here);
bool OXTEmscriptenIsCallStackFull(const void *p_here, bool p_in_a_handler);
extern uintptr_t g_call_stack_grows_from;
extern uint32_t g_call_stack_can_grow;
'''

# Reads numbers: how much of the engine's stack a handler finds taken, and how
# much of the browser's is left there, and whether it only asks to go on to one
# more thing in a thing. Says for each whether the stack is full,
# and how often the browser was tried so far.
STACK_HARNESS = r'''
#include "prefix.h"
#include <stdio.h>
extern "C" void OXTEmscriptenAsyncFillStack(uint32_t p_calls);
static uint32_t s_left = 0;
static int s_tries = 0;
extern "C" void OXTEmscriptenAsyncTryStack(uint32_t p_calls)
{
	// a call takes 3840 bytes, and one that does not fit is not made
	uint32_t t_fit = s_left / 3840;
	s_tries++;
	if (t_fit > 0)
		OXTEmscriptenAsyncFillStack(t_fit < p_calls ? t_fit : p_calls);
}
uint32_t OXTCallStackGetTaken(void *) { return 0; }
int main(void)
{
	uint32_t t_taken, t_in_a_handler;
	while (scanf("%u %u %u", &t_taken, &s_left, &t_in_a_handler) == 3)
	{
		// (the stack begins at a gigabyte, and grows down)
		const void *t_here = reinterpret_cast<const void *>(uintptr_t(1 << 30) - t_taken);
		bool t_full = OXTEmscriptenIsCallStackFull(t_here, t_in_a_handler != 0);
		printf("%d %d\n", t_full ? 1 : 0, s_tries);
	}
	return 0;
}
'''

# The question as the engine's functions ask it, with their own frames and the
# engine's own callstack.h. Reads how many bytes deeper than main() a function
# asks, and how much of the browser's stack is left there. Says whether the stack
# is full, and how often that function had to call one to know it, and how often
# the browser was tried so far.
HERE_HARNESS = r'''
#include "prefix.h"
#include "callstack.h"
#include <alloca.h>
#include <stdio.h>
#include <string.h>
extern "C" void OXTEmscriptenAsyncFillStack(uint32_t p_calls);
static uint32_t s_left = 0;
static int s_tries = 0;
static int s_calls = 0;
extern "C" void OXTEmscriptenAsyncTryStack(uint32_t p_calls)
{
	uint32_t t_fit = s_left / 3840;
	s_tries++;
	if (t_fit > 0)
		OXTEmscriptenAsyncFillStack(t_fit < p_calls ? t_fit : p_calls);
}
static char *s_bottom = nullptr;
uint32_t OXTCallStackGetTaken(void *p_here) { return uint32_t(s_bottom - static_cast<char *>(p_here)); }
bool OXTCallStackIsNearlyFull(void *p_here)
{
	s_calls++;
	return OXTEmscriptenIsCallStackFull(p_here, true);
}
__attribute__((noinline)) bool asks(void)
{
	return OXTCallStackIsNearlyFullHere();
}
__attribute__((noinline)) bool deeper(uint32_t p_bytes)
{
	volatile char *t_taken = static_cast<volatile char *>(alloca(p_bytes + 1));
	t_taken[0] = 1;
	bool t_full = asks();
	return t_full && t_taken[0] == 1;
}
__attribute__((noinline)) void yields(uint32_t p_bytes)
{
	volatile char *t_taken = static_cast<volatile char *>(alloca(p_bytes + 1));
	t_taken[0] = 1;
	OXTEmscriptenAsyncYielded();
	t_taken[0] = 2;
}
int main(void)
{
	char t_bottom;
	s_bottom = &t_bottom;
	char t_what[16];
	uint32_t t_bytes;
	while (scanf("%15s %u %u", t_what, &t_bytes, &s_left) == 3)
	{
		bool t_full = false;
		if (strcmp(t_what, "wait") == 0)
			yields(t_bytes);
		else
			t_full = deeper(t_bytes);
		printf("%d %d %d\n", t_full ? 1 : 0, s_calls, s_tries);
	}
	return 0;
}
'''

# The engine's own stack, which is in the page's memory, with all of callstack.cpp.
# Reads how many bytes of it are taken, and how much of the browser's is left there.
# Says whether handlers are too deep, whether it is nearly full, and both again for a
# message of the debugger.
MEMORY_HARNESS = r'''
#include "prefix.h"
#include "callstack.h"
#include <stdio.h>
extern "C" void OXTEmscriptenAsyncFillStack(uint32_t p_calls);
static uint32_t s_left = 0;
extern "C" void OXTEmscriptenAsyncTryStack(uint32_t p_calls)
{
	uint32_t t_fit = s_left / 3840;
	if (t_fit > 0)
		OXTEmscriptenAsyncFillStack(t_fit < p_calls ? t_fit : p_calls);
}
extern "C" char stack_in_memory[4 * 1024 * 1024];
char stack_in_memory[4 * 1024 * 1024];
int main(void)
{
	char *t_bottom = stack_in_memory + sizeof(stack_in_memory) - 100;
	OXTCallStackBegin(t_bottom);
	OXTCallStackSetRecursionLimit(UINT32_MAX, t_bottom);
	uint32_t t_taken;
	while (scanf("%u %u", &t_taken, &s_left) == 2)
	{
		char *t_here = t_bottom - t_taken;
		printf("%d %d", OXTHandlersAreTooDeep(t_here), OXTCallStackIsNearlyFull(t_here));
		OXTNoRecursionLimit t_no_limit;
		printf(" %d %d\n", OXTHandlersAreTooDeep(t_here), OXTCallStackIsNearlyFull(t_here));
	}
	return 0;
}
'''
KB = 1024
MB = 1024 * KB


class HowMuchIsKeptFree(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.work = None
        cxx = shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')
        if not cxx:
            return
        cls.work = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.work.cleanup)
        for name, text in (('prefix.h', PREFIX), ('em-async.h', ''), ('globdefs.h', ''), ('callstack.h', ''),
                           ('harness.cpp', STACK_HARNESS)):
            with open(os.path.join(cls.work.name, name), 'w', encoding='utf-8') as f:
                f.write(text)
        # (a copy: the engine's own headers are beside the original)
        shutil.copy(os.path.join(REPO, 'engine', 'src', 'em-callstack.cpp'), cls.work.name)
        cls.program = os.path.join(cls.work.name, 'harness')
        proc = subprocess.run([cxx, '-std=c++17', '-I', cls.work.name, '-o', cls.program,
                               os.path.join(cls.work.name, 'harness.cpp'),
                               os.path.join(cls.work.name, 'em-callstack.cpp')],
                              capture_output=True, text=True, timeout=120)
        if proc.returncode != 0:
            raise AssertionError(proc.stdout + proc.stderr)

    def setUp(self):
        if self.work is None:
            self.skipTest('no C++ compiler')

    def ask(self, *places):
        """For each (taken, left), or (taken, left, True) for one more thing in
        a thing: whether the stack is full; and the tries."""
        proc = subprocess.run([self.program], input='\n'.join('%d %d %d' % (p + (0,))[:3] for p in places),
                              capture_output=True, text=True, timeout=60)
        self.assertEqual(proc.returncode, 0, proc.stderr)
        lines = [line.split() for line in proc.stdout.splitlines()]
        self.assertEqual(len(lines), len(places))
        return [line[0] == '1' for line in lines], [int(line[1]) for line in lines]

    def test_a_computers_browser_keeps_64_kb(self):
        # (what is left where the stack has grown that far since the last try)
        full, _ = self.ask((2000, 984 * KB), (60000, 70 * KB), (70000, 60 * KB))
        self.assertEqual(full, [False, False, True])

    def test_a_phone_keeps_no_more_than_it_has_for(self):
        # An iPhone's page: 150 KB when the first handler is called. Handlers
        # that had less than 64 KB went on before, and do
        full, _ = self.ask((2000, 150 * KB), (12000, 64 * KB), (16000, 40 * KB), (20000, 24 * KB), (24000, 15 * KB))
        self.assertEqual(full, [False, False, False, False, True])

    def test_a_phone_with_less_keeps_what_a_call_takes(self):
        full, _ = self.ask((2000, 70 * KB), (12000, 20 * KB), (16000, 15 * KB))
        self.assertEqual(full, [False, False, True])

    def test_a_thing_in_a_thing_goes_on_where_no_handler_would(self):
        # (so that it is the handler that is one too many, and not what is in
        # its value(): 56 KB of a computer's 64, 14 of a phone's 16)
        full, _ = self.ask((2000, 984 * KB), (60000, 60 * KB, 1), (64000, 60 * KB), (70000, 55 * KB, 1))
        self.assertEqual(full, [False, False, True, True])
        full, _ = self.ask((2000, 70 * KB), (12000, 15 * KB, 1), (16000, 15 * KB), (20000, 13 * KB, 1))
        self.assertEqual(full, [False, False, True, True])

    def test_it_is_tried_again_only_when_the_stack_has_grown(self):
        # 512 KB found less 64 KB, a sixteenth of it: 28 KB
        _, tries = self.ask((2000, 984 * KB), (2000 + 27 * KB, 800 * KB), (1000, 984 * KB), (2000, 984 * KB),
                            (1000 + 29 * KB, 800 * KB))
        self.assertEqual(tries, [1, 1, 1, 1, 2])

    def test_an_empty_stack_is_full(self):
        self.assertEqual(self.ask((2000, 0))[0], [True])


class WhatTheEnginesFunctionsAsk(unittest.TestCase):
    """OXTCallStackIsNearlyFullHere, which every expression of a script asks."""

    @classmethod
    def setUpClass(cls):
        cls.work = None
        cxx = shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')
        if not cxx or os.name == 'nt':
            return
        cls.work = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.work.cleanup)
        for name, text in (('prefix.h', PREFIX), ('em-async.h', ''), ('globdefs.h', ''), ('typedefs.h', ''),
                           ('harness.cpp', HERE_HARNESS)):
            with open(os.path.join(cls.work.name, name), 'w', encoding='utf-8') as f:
                f.write(text)
        for name in ('em-callstack.cpp', 'callstack.h'):
            shutil.copy(os.path.join(REPO, 'engine', 'src', name), cls.work.name)
        cls.program = os.path.join(cls.work.name, 'harness')
        proc = subprocess.run([cxx, '-std=c++17', '-O1', '-D__EMSCRIPTEN__', '-I', cls.work.name, '-o', cls.program,
                               os.path.join(cls.work.name, 'harness.cpp'),
                               os.path.join(cls.work.name, 'em-callstack.cpp')],
                              capture_output=True, text=True, timeout=120)
        if proc.returncode != 0:
            raise AssertionError(proc.stdout + proc.stderr)

    def setUp(self):
        if self.work is None:
            self.skipTest('no C++ compiler')

    def ask(self, *places):
        """For each (what, bytes deeper, left): whether the stack is full, how
        often a function was called for it, and how often the browser was tried."""
        proc = subprocess.run([self.program], input='\n'.join('%s %d %d' % p for p in places),
                              capture_output=True, text=True, timeout=60)
        self.assertEqual(proc.returncode, 0, proc.stderr)
        lines = [[int(word) for word in line.split()] for line in proc.stdout.splitlines()]
        self.assertEqual(len(lines), len(places))
        return [line[0] == 1 for line in lines], [line[1] for line in lines], [line[2] for line in lines]

    def test_it_calls_nothing_while_there_is_room(self):
        # (512 KB found less 64 KB, a sixteenth of it: 28 KB. And one that has less
        # taken than there was is noted once)
        full, calls, tries = self.ask(
            ('ask', 2000, 984 * KB), ('ask', 2000, 984 * KB), ('ask', 2000 + 27 * KB, 800 * KB),
            ('ask', 1000, 984 * KB), ('ask', 1000, 984 * KB), ('ask', 2000, 984 * KB),
            ('ask', 1000 + 29 * KB, 800 * KB), ('ask', 2000 + 29 * KB, 800 * KB))
        self.assertEqual(full, [False] * 8)
        self.assertEqual(calls, [1, 1, 1, 2, 2, 2, 3, 3])
        self.assertEqual(tries, [1, 1, 1, 1, 1, 1, 2, 2])

    def test_it_stops_where_there_is_none(self):
        full, calls, tries = self.ask(
            ('ask', 2000, 984 * KB), ('ask', 60000, 60 * KB), ('ask', 70000, 55 * KB), ('ask', 70000, 55 * KB),
            ('ask', 2000, 984 * KB), ('ask', 2000, 984 * KB))
        self.assertEqual(full, [False, False, True, True, False, False])
        # (where it is full, and where it was found full further down, it is tried each time)
        self.assertEqual(calls, [1, 2, 3, 4, 5, 5])
        self.assertEqual(tries, [1, 2, 3, 4, 5, 5])

    def test_it_is_tried_again_after_a_wait(self):
        # (not when nothing but what waits for the next event was there)
        full, calls, tries = self.ask(
            ('ask', 2000, 984 * KB), ('wait', 2000, 984 * KB), ('ask', 2000, 984 * KB),
            ('wait', 20 * KB, 984 * KB), ('ask', 20 * KB, 984 * KB), ('ask', 20 * KB, 984 * KB))
        self.assertEqual(full, [False] * 6)
        self.assertEqual(tries, [1, 1, 1, 1, 2, 2])
        self.assertEqual(calls, [1, 1, 1, 1, 2, 2])


class TheStackInThePagesMemory(unittest.TestCase):
    """Where the browser has more room than the engine's own stack, which has 4 MB
    (STACK_SIZE in util/emscripten-javascriptify.py), and a script sets the
    recursionLimit to more than that."""

    @classmethod
    def setUpClass(cls):
        cls.work = None
        cxx = shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')
        # (only GNU's linker gives the two ends the names that Emscripten's gives them)
        if not cxx or not sys.platform.startswith('linux'):
            return
        cls.work = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.work.cleanup)
        utility = ('typedef int32_t int4;\n#define nil nullptr\n'
                   'inline int4 OXTU_abs(int4 a) { return a < 0 ? -a : a; }\n')
        for name, text in (('prefix.h', PREFIX), ('em-async.h', ''), ('globdefs.h', ''), ('typedefs.h', ''),
                           ('oxtutility.h', utility), ('harness.cpp', MEMORY_HARNESS)):
            with open(os.path.join(cls.work.name, name), 'w', encoding='utf-8') as f:
                f.write(text)
        sources = ['harness.cpp', 'callstack.cpp', 'em-callstack.cpp']
        for name in sources[1:] + ['callstack.h']:
            shutil.copy(os.path.join(REPO, 'engine', 'src', name), cls.work.name)
        cls.program = os.path.join(cls.work.name, 'harness')
        proc = subprocess.run([cxx, '-std=c++17', '-O1', '-D__EMSCRIPTEN__', '-I', cls.work.name, '-o', cls.program,
                               '-Wl,--defsym=__stack_low=stack_in_memory',
                               '-Wl,--defsym=__stack_high=stack_in_memory+%d' % (4 * MB)]
                              + [os.path.join(cls.work.name, name) for name in sources],
                              capture_output=True, text=True, timeout=120)
        if proc.returncode != 0:
            raise AssertionError(proc.stdout + proc.stderr)

    def setUp(self):
        if self.work is None:
            self.skipTest('no C++ compiler, or not on Linux')

    def ask(self, *places):
        """For each (taken, left): whether handlers are too deep, whether the stack
        is nearly full, and both for a message of the debugger."""
        proc = subprocess.run([self.program], input='\n'.join('%d %d' % p for p in places),
                              capture_output=True, text=True, timeout=60)
        self.assertEqual(proc.returncode, 0, proc.stderr)
        lines = [[word == '1' for word in line.split()] for line in proc.stdout.splitlines()]
        self.assertEqual(len(lines), len(places))
        return lines

    def test_its_last_128_kb_are_kept_free(self):
        # (and an eighth more where a handler calls the next; the debugger's message gets half)
        self.assertEqual(
            self.ask((2000, 8 * MB), (2 * MB, 6 * MB), (4 * MB - 150 * KB, 2 * MB), (4 * MB - 140 * KB, 2 * MB),
                     (4 * MB - 120 * KB, 2 * MB), (4 * MB - 60 * KB, 2 * MB), (2000, 8 * MB)),
            [[False] * 4, [False] * 4, [False] * 4, [True, False, False, False],
             [True, True, False, False], [True] * 4, [False] * 4])

    def test_the_browsers_is_full_before_it(self):
        self.assertEqual(
            self.ask((2000, 984 * KB), (300 * KB, 70 * KB), (400 * KB, 50 * KB)),
            [[False] * 4, [False] * 4, [True, True, False, True]])


if __name__ == '__main__':
    unittest.main()
