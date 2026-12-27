#!/usr/bin/env node
// Copyright (C) 2026 OXT-Beyond contributors.
//
// This file is part of OXT-Beyond.
//
// OXT-Beyond is free software; you can redistribute it and/or modify it under
// the terms of the GNU General Public License v3 as published by the Free
// Software Foundation.
//
// OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
// WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
// FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
// details.
//
// You should have received a copy of the GNU General Public License
// along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.

// The MCP server of the xTalk MCP Bridge: Claude's own apps (the Claude
// desktop app, Claude Code) start it, and it passes what Claude asks for to
// OXT-Beyond, so that Claude, paid for by the user's own Claude plan, can
// read, build and run the stacks open in the IDE. Anthropic lets no other
// program sign in to a Claude account, so the IDE does not talk to Claude:
// Claude talks to the IDE, through this.
//
// The Model Context Protocol over stdio: JSON-RPC 2.0 messages, one per
// line, on standard input and output (anything else this prints goes to
// standard error). The tools are listed here, with their descriptions and
// schemas, so that Claude sees them even while OXT-Beyond is closed; a call
// then says how to start the bridge.
//
// OXT-Beyond's side (mcpbridge-tools.livecodescript, in the folder above)
// listens on 127.0.0.1 only, on a port the system picks, and writes the
// port and a token to ~/.oxt-beyond/mcp-bridge.json while the bridge is on
// (OXT_MCP_BRIDGE_FILE names another file, for tests). Each call goes to it
// as a line of JSON with the token, and its answer comes back as a line.
// Calls go one at a time: the IDE does one thing at a time anyway.
//
// Node 16 or later, its standard library only: the Claude desktop app runs
// this with the Node it carries, so the user installs nothing.
//
// The web IDE. OXT-Beyond's IDE also runs in a browser tab (tools/web-ide),
// where nothing can listen for a connection and no file is shared with
// other programs. Started with --web (or OXT_MCP_WEB=1), this server turns
// it around once more: it listens on 127.0.0.1 itself, on OXT_MCP_WEB_PORT
// (47861 unless set), for a WebSocket from the tab, which connects when
// the user chooses Connect in the web IDE's xTalk MCP Bridge item. The
// lines are the same as over the desktop socket, without a token. Instead
// the two ends prove to each other, when the tab connects, that they hold
// the same key, OXT_MCP_WEB_KEY, which the web IDE made and put into the
// setup it gave (its desktop extension, or its Claude Code command): the
// page sends a fresh nonce, this answers with its own and an HMAC of both,
// the page answers with its HMAC, and this says it took the page
// (WebLink.upgrade, mcp/web-link.js).
// The page will not take requests from a program that took the port
// first, and this will not send Claude's to one that is not the page. Only
// a page from an origin this allows (the hosted web IDE, OXT-Beyond's own
// pages on localhost, and those in OXT_MCP_WEB_ORIGINS, a comma list) can
// connect at all, since a browser always sends a page's true origin.
// One Claude app can start this server more than once (Claude's desktop
// app starts one for its own chats and another for its Cowork and Code
// sessions), and only one can listen on the port. The one that finds the
// port taken sends its calls to the one listening, over HTTP on the same
// port (WebLink.relay, relayRequest): it first asks that one to prove it
// holds the key, so nothing goes to a program that took the port, then
// sends each call with its own proof, and takes the answer only with that
// one's proof of it. It tries the port again whenever the other is gone.
// Without --web, none of this runs, and the server does exactly what it
// does for the desktop IDE. With it, since 0.2.8-dp.2, a call made while no
// web IDE is connected goes to the desktop IDE when its bridge is on
// (DualBridge), so that one server serves both; OXT_MCP_WEB_ONLY=1 keeps
// it to the web IDE.
//
// Which file serves. Claude's app keeps this server running for as long as
// the app is open, and a desktop extension holds a copy of this file taken
// when it was saved: either way an OXT-Beyond updated since talked to an
// older server, whose tools Claude went on seeing. So, for the desktop
// IDE: OXT-Beyond writes where its own server.js is beside its bridge
// file (mcp-bridge-server.json, kept while it is closed), and the file
// Claude's app started serves with that one's code when it is another
// (installedServer). And while it runs, it looks before a call whether
// the file it serves with has changed, or OXT-Beyond now names another,
// and when no call is going on it loads that one in its place, in this
// same process, and tells the client that the tools changed (reloaded).
// One object, kept in globalThis, outlives the reloads: it reads standard
// input and hands each line to the code serving now. OXT_MCP_OWN_SERVER=1
// keeps a server to its own file, as loaded.

'use strict';

const crypto = require('crypto');
const fs = require('fs');
const http = require('http');
const net = require('net');
const os = require('os');
const path = require('path');
const readline = require('readline');

// The server's version: this, and after the tools are listed a digest of
// them (SERVER_VERSION), so that it changes whenever what Claude is told
// of the tools does: at 0.2.0 from the first release to 0.2.8-dp.1, a
// client had no way to see that it had changed
const SERVER_BASE_VERSION = '0.4.0';
// The bridge protocol this speaks (the "protocol" of the IDE's file and of
// its answer to hello)
const BRIDGE_PROTOCOL = 1;
// The MCP versions this answers to, newest first: a client asking for one
// of them gets it, any other client the newest
const MCP_VERSIONS = ['2025-11-25', '2025-06-18', '2025-03-26', '2024-11-05'];
// A number of milliseconds from the environment, where 0 is a value of its
// own (Number(...) || default would take it as unset)
function envMs(name, fallback) {
  const text = process.env[name];
  const value = Number(text);
  return text === undefined || text === '' || !Number.isFinite(value) || value < 0 ? fallback : value;
}
// How long a call may take, in milliseconds: a run, or the user answering
// a question in the IDE, can take minutes
const CALL_TIMEOUT_MS = Number(process.env.OXT_MCP_TIMEOUT_MS) || 10 * 60 * 1000;
const CONNECT_TIMEOUT_MS = 5000;
// How long OXT-Beyond may take to answer hello: it answers at once unless
// it is stuck
const HELLO_TIMEOUT_MS = Number(process.env.OXT_MCP_HELLO_TIMEOUT_MS) || 15000;
// How long a call waits for an earlier one to finish before it is told
// that OXT-Beyond is busy (the earlier one may be waiting for the user to
// answer a question there)
const BUSY_WAIT_MS = Number(process.env.OXT_MCP_BUSY_WAIT_MS) || 20000;
// While a call takes long, how often OXT-Beyond is asked what it waits for
// (its status, over a connection of its own), to tell the client that
// asked for progress; and how long it may take to answer that
const STATUS_INTERVAL_MS = Number(process.env.OXT_MCP_STATUS_INTERVAL_MS) || 15000;
const STATUS_TIMEOUT_MS = Number(process.env.OXT_MCP_STATUS_TIMEOUT_MS) || 3000;
// How long a call waits for OXT-Beyond before it is answered that it is
// not done yet: for the user to answer OXT-Beyond's question (Run, Save,
// an undo), or, since 0.2.8-dp.2, for a run that simply takes long (a
// test suite, a sweep of stacks). Claude's apps give up on a call after
// about a minute, and a yes given after that ran what nobody waited for,
// and a long run's output went to nobody. The call goes on in OXT-Beyond,
// and pending_result gives what came of it. 0: wait as long as the call
// may take (CALL_TIMEOUT_MS), as before 0.2.7-rc.6.15. Then how often it
// looks again while OXT-Beyond says it is done with the call (its answer
// is on its way, or was lost: see answerLost)
const ANSWER_WAIT_MS = envMs('OXT_MCP_ANSWER_WAIT_MS', 40000);
const ANSWER_RECHECK_MS = envMs('OXT_MCP_ANSWER_RECHECK_MS', 5000);
// The longest pending_result waits for an answer, in seconds, and what it
// waits when not told: less than the minute after which Claude's apps give up
const PENDING_WAIT_MAX_S = 50;
const PENDING_WAIT_DEFAULT_S = 30;
// How many calls pending_result keeps the outcome of
const PENDING_KEEP = 20;
// The longest wait_until waits, in seconds (OXT-Beyond's kWaitUntilMax):
// less than ANSWER_WAIT_MS, so that it answers by itself
const WAIT_UNTIL_MAX_S = 30;
// How long restart_ide waits for OXT-Beyond to be back with its bridge on,
// once it has said it quits, and how often it looks
const RESTART_WAIT_MS = envMs('OXT_MCP_RESTART_WAIT_MS', 30000);
const RESTART_LOOK_MS = 500;
// The tools that end what holds an earlier call up (a script paused in the
// debugger, a dialog a stack opened): OXT-Beyond answers them while that
// call waits (its kUnblockingTools), so they do not wait their turn here
// behind it, which they did until 0.2.7-rc.6.15 and were then refused as
// busy; and how long one may take
const UNBLOCKING_TOOLS = new Set(['stop_paused_script', 'answer_dialog']);
const ASIDE_TIMEOUT_MS = 30000;
// How much may wait to be written to the client before this server stops
// reading from it, and how long it then waits at most (writeMessage)
const OUTPUT_HIGH_BYTES = 4 * 1024 * 1024;
const OUTPUT_WAIT_MS = envMs('OXT_MCP_OUTPUT_WAIT_MS', 30000);
// Once it reads again, the calls that waited go on when nothing has come
// from the client for INPUT_QUIET_MS, or after INPUT_LOOKS times that at
// the latest (letCallsGo)
const INPUT_QUIET_MS = envMs('OXT_MCP_INPUT_QUIET_MS', 100);
const INPUT_LOOKS = 30;
// A write to the client that took this long stood still for it (writeMessage)
const STOOD_STILL_MS = 50;
// For the web IDE (see the top of this file): whether this server is for
// it, the port it listens on for the tab, the key the two ends share, the
// origins it lets connect, the largest message it reads from the tab (a
// picture of a card, or a long script, is a few megabytes at most), and
// how long a tab has to prove it holds the key
const WEB = process.argv.includes('--web') || process.env.OXT_MCP_WEB === '1';
const WEB_PORT = Number(process.env.OXT_MCP_WEB_PORT) || 47861;
const WEB_KEY = String(process.env.OXT_MCP_WEB_KEY || '');
const WEB_ORIGINS = ['https://sethmorrow.com'].concat((process.env.OXT_MCP_WEB_ORIGINS || '').split(',')
  .map((o) => o.trim().replace(/\/+$/, '')).filter(Boolean));
const WEB_MAX_MESSAGE = 64 * 1024 * 1024;
const WEB_PROOF_TIMEOUT_MS = 10000;
// How often a server that found the port taken looks whether the server
// holding it is still there (WebLink.watch); 0: never, as before 0.4.0
const WEB_WATCH_MS = envMs('OXT_MCP_WEB_WATCH_MS', 3000);
// How far a relayed call's time may be from this computer's clock, and the
// largest call a server relays (its arguments: a script, a batch of changes)
const RELAY_WINDOW_MS = 60000;
const RELAY_MAX_REQUEST = 16 * 1024 * 1024;

// What Claude's app shows the model about these tools before any is called.
// Claude Code cuts it where it is longer than it takes (2,048 characters
// before its v2.1.296, 4,096 since), so it stays under 2,048, and the first
// 512 say by themselves what to begin with.
const INSTRUCTIONS = [
  'These tools work in OXT-Beyond, a free IDE for xTalk Script (the language of LiveCode Community 9 and',
  'OpenXTalk, descended from HyperCard), on the user\'s open stacks.',
  'Call xtalk_guide once before you write xTalk code.',
  'list_stacks finds the stacks, and ide_context what the user has in front of them (the selection, the open script,',
  'the last error). Read with read_stack, build with make_changes, try code with run_code, undo with',
  'undo_changes, and look things up with lookup_dictionary rather than guess.',
  // The first 512 characters end here
  'ide_info says which IDE this is. read_stack gives an outline first, then cards or controls by',
  'their ids; search_scripts finds text in scripts; look_at_card shows a card. A long script is read in parts with',
  'read_script and changed in parts with edit_script. check_code compiles without running,',
  'save_stack saves, list_changes lists what was changed or run.',
  'A change is made as soon as the user allows the tool here; OXT-Beyond asks the user itself before every run of code',
  '(showing it), before saving, and before undoing what they changed since. The user can turn that asking off for runs',
  'and saves (Stop Asking in OXT-Beyond, or set_asking, which asks them first); they then go ahead at once, so take the',
  'same care as if the user were watching.',
  'When a call waits or is refused as busy, its text says what OXT-Beyond waits for: the user\'s answer to its question',
  '(ask them to look for that window), a script paused in the debugger (debug_state reads it, stop_paused_script',
  'stops it), or a dialog a stack opened (answer_dialog). A call still',
  'waiting or running after about forty seconds is answered that it is not done; it goes on, and',
  'pending_result gives what came of it: do not send it again. wait_until waits, with no code run, for a field or',
  'property to be as you say.',
  'close_stack closes the test stacks you made. import_hypercard imports a HyperCard stack without running its scripts.',
  'set_script_from_file sets a long script from a file. set_quiet turns the engine\'s',
  'sounds off. restart_ide restarts OXT-Beyond.'
].join(' ');

const READ_ONLY = { readOnlyHint: true, destructiveHint: false, idempotentHint: true, openWorldHint: false };
const CHANGES = { readOnlyHint: false, destructiveHint: true, idempotentHint: false, openWorldHint: false };
// Code run in OXT-Beyond can do what the IDE can: files, the network, other programs
const RUNS = { readOnlyHint: false, destructiveHint: true, idempotentHint: false, openWorldHint: true };
// What make_changes creates (the xTalk Assistant's xtbKinds)
const KINDS = ['button', 'default button', 'checkbox', 'radio button', 'option menu', 'pulldown menu', 'popup menu', 'combo box',
  'tab panel', 'field', 'text area', 'label', 'list field', 'table field', 'rectangle', 'round rectangle', 'oval', 'line',
  'polygon', 'regular polygon', 'curve', 'scrollbar', 'slider', 'progress bar', 'image', 'player', 'group', 'widget', 'card',
  'stack'];
// A tool's stack. What a name finds, and what a stack file's path brings (a
// question to the user before the file is loaded), is said once, by
// list_stacks, which each of these points to: eleven tools take a stack,
// and the whole list is sent to the model.
const STACK = { type: 'string', description: 'The stack or substack, by name or by file as list_stacks says; empty for the one the user is working on' };
// Claude Code keeps the tools of a server until it searches for them, bar
// those marked so, which it loads with the session ("anthropic/alwaysLoad"
// in a tool's _meta: its documentation of MCP, "Mark a tool to load upfront
// or stay deferred"). Marked: the four every task begins with. A tool loaded
// so may have a description of 2,048 characters there (4,096 since its
// v2.1.296), which these stay under.
const ALWAYS_LOADED = { 'anthropic/alwaysLoad': true };

const TOOLS = [
  {
    name: 'xtalk_guide',
    title: 'Read the xTalk guide',
    description: 'Gives the guide to writing xTalk Script for OXT-Beyond: the language, its objects, what this engine does ' +
      'differently from other xTalks, and the house style. Read it once, before you write xTalk code.',
    inputSchema: { type: 'object', properties: {} },
    annotations: READ_ONLY,
    _meta: ALWAYS_LOADED
  },
  {
    name: 'list_stacks',
    title: 'List the stacks',
    description: 'Lists the user\'s stacks in memory in OXT-Beyond (not the IDE\'s own): each one\'s name, file, cards and ' +
      'substacks, whether it is open in a window or only loaded, whether it has changes not saved, ' +
      'and which one the user is working on (that of the script open in the Script Editor, else the stack in front). ' +
      'A tool\'s stack parameter takes one of these names, which finds a stack in memory only, or a stack file\'s path: a ' +
      'file not in memory is loaded only after the user says yes in OXT-Beyond (unless they turned that asking off).',
    inputSchema: { type: 'object', properties: {} },
    annotations: READ_ONLY,
    _meta: ALWAYS_LOADED
  },
  {
    name: 'ide_context',
    title: 'See what the user has in front of them',
    description: 'Tells what the user has in front of them in OXT-Beyond: the stack they work on and the card in front (when ' +
      'no stack is open in a window, the stacks that are loaded), the ' +
      'objects selected with the pointer tool, the script open in the Script Editor with the line its caret is on (and ' +
      'whether it holds changes they have not applied), the last error the IDE showed them with the script around it, the ' +
      'last lines the Message Box showed, and ' +
      'whether a script is paused in the debugger.',
    inputSchema: { type: 'object', properties: {} },
    annotations: READ_ONLY,
    _meta: ALWAYS_LOADED
  },
  {
    name: 'ide_info',
    title: 'See which IDE this is',
    description: 'Tells which IDE and engine this is, and what is installed in it: the IDE\'s name and version, the engine\'s ' +
      'version, the platform and the screens, the extensions, libraries and widget kinds installed, and how many fonts ' +
      'there are. Use it before you rely on what not every xTalk IDE has (a library, a widget, a newer command).',
    inputSchema: {
      type: 'object',
      properties: { fonts: { type: 'boolean', description: 'List every font by name, not only how many there are' } }
    },
    annotations: READ_ONLY
  },
  {
    name: 'read_stack',
    title: 'Read a stack',
    description: 'Reads a stack of the user\'s. With no id: an outline of it and its substacks, their cards and their ' +
      'controls with ids and rects, and how long each script is. With an id from the outline, and the stack it is in ' +
      '(ids repeat from stack to stack): that card\'s or control\'s properties and script, and a card\'s controls. ' +
      'With ids: several at once. An object\'s properties are those a new one of its kind would not have (all_properties ' +
      'for every one), with its custom properties and their values. With details true and no id: the stack\'s own ' +
      'properties, cards and script. Password-protected stacks are not read. ' +
      'A script is shown up to 24,000 characters; read_script reads a longer one whole, in parts.',
    inputSchema: {
      type: 'object',
      properties: {
        stack: STACK,
        id: { type: 'integer', description: 'The id of a card or control, as the outline gives it' },
        ids: { type: 'array', items: { type: 'integer' }, maxItems: 20, description: 'Several ids, read at once' },
        details: { type: 'boolean', description: 'With no id: the stack\'s own properties and script instead of the outline' },
        all_properties: { type: 'boolean', description: 'Every property with a short value, not only those a new object would not have' }
      }
    },
    annotations: READ_ONLY,
    _meta: ALWAYS_LOADED
  },
  {
    name: 'read_script',
    title: 'Read a script',
    description: 'Reads the script of a stack, card or control of the user\'s, with line numbers and where each handler ' +
      'begins and ends: the whole of a long script, in parts (about 20,000 characters at a time; the result says where ' +
      'to read on), or one handler by name. Use it before edit_script, which takes these line numbers.',
    inputSchema: {
      type: 'object',
      properties: {
        stack: STACK,
        id: { type: 'integer', description: 'The id of a card or control, as read_stack gives it; none for the stack\'s own script' },
        handler: { type: 'string', description: 'Only this handler, by name (mouseUp)' },
        from_line: { type: 'integer', description: 'The first line to read (1 when none)' },
        to_line: { type: 'integer', description: 'The last line to read (the end when none)' }
      }
    },
    annotations: READ_ONLY
  },
  {
    name: 'search_scripts',
    title: 'Search the scripts',
    description: 'Finds text in every script of a stack of the user\'s (the stack, its cards and controls, and its substacks), ' +
      'or of all their stacks in memory when none is named: each line found with its object, line number and the handler it is ' +
      'in, and where a handler of that name is defined. Case is ignored.',
    inputSchema: {
      type: 'object',
      properties: {
        text: { type: 'string', description: 'What to find: a handler\'s name, a word, a phrase' },
        stack: { type: 'string', description: 'The stack, by name or by file as list_stacks says, searched with its main stack and substacks; every stack of the user\'s in memory when none' },
        regex: { type: 'boolean', description: 'text is a regular expression (PCRE), matched against each line' }
      },
      required: ['text']
    },
    annotations: READ_ONLY
  },
  {
    name: 'look_at_card',
    title: 'Look at a card',
    description: 'Takes a picture of a card of the user\'s stack as it looks now: where the controls are, whether they ' +
      'overlap or are cut off, whether their text fits. With labels, each control is outlined with its id written on ' +
      'it, to match what you see with read_stack; with id, only that control is shown.',
    inputSchema: {
      type: 'object',
      properties: {
        stack: STACK,
        card: { type: 'integer', description: 'The id of the card, as the outline gives it; the card the stack shows when none' },
        id: { type: 'integer', description: 'Only this control, by its id' },
        labels: { type: 'boolean', description: 'Outline each control and write its id on it' }
      }
    },
    annotations: READ_ONLY
  },
  {
    name: 'lookup_dictionary',
    title: 'Look up the Dictionary',
    description: 'Looks up the OXT-Beyond Dictionary, which covers xTalk Script (its commands, functions, properties, ' +
      'messages, keywords, constants and control structures) and every library, widget and the data grid. Give term to ' +
      'read one entry (put, split, topStack, mouseUp, repeat, JsonImport, dgData...): its syntax, parameters, ' +
      'description and examples, or the entries with the nearest names when there is none. Or give search to find ' +
      'entries: a short list of those whose name or summary has the words, which type, library and new_only narrow. ' +
      'Each answer names the entry\'s library.',
    inputSchema: {
      type: 'object',
      properties: {
        term: { type: 'string', description: 'To read one entry: its name alone (topStack, not the topStack)' },
        search: { type: 'string', description: 'To find entries: words to look for in entry names and summaries' },
        type: { type: 'string', description: 'Only entries of this type: command, function, property, message, keyword, ' +
          'control structure, object, constant, widget, library...' },
        library: { type: 'string', description: 'Only entries of this library, by its name or a part of it (JSON, data grid)' },
        new_only: { type: 'boolean', description: 'Only entries that are new in OXT-Beyond\'s engine' }
      }
    },
    annotations: READ_ONLY
  },
  {
    name: 'check_code',
    title: 'Compile code',
    description: 'Compiles xTalk Script on OXT-Beyond\'s engine as the Script Editor does, without running it, and gives ' +
      'each problem with its line: compile errors, curly quotes, lines outside any handler, a handler defined twice and, ' +
      'in handlers, names never declared. Give whole handlers, or statements (checked inside a handler of their own).',
    inputSchema: {
      type: 'object',
      properties: { code: { type: 'string', description: 'The code, as it would be in a script' } },
      required: ['code']
    },
    annotations: READ_ONLY
  },
  {
    name: 'make_changes',
    title: 'Change a stack',
    description: 'Changes the user\'s stack as one batch: creates controls, cards or a new stack; sets properties, custom ' +
      'properties and scripts; deletes controls or cards. The batch is checked first, and a mistake (a property the engine ' +
      'does not have, a value it refuses, a script that does not compile) comes back with nothing changed, to correct and ' +
      'send again. A batch is made whole or not at all, with messages locked (none of the user\'s handlers runs), and ' +
      'undo_changes takes it back. The result gives the ids of what was created. ' +
      'Each change has an action: create (a kind, one of those the schema lists: a control, a group, a ' +
      'widget (give its widget_kind), a card or a stack; with name, rect, properties, custom_properties, script, and ref, a word ' +
      'the later changes of the batch can use for it as object, card or group); set (object, and properties, ' +
      'custom_properties or script); or delete (object: a control or a card). A new stack is the first change of its ' +
      'batch, and the rest of the batch is in it; a new card goes after the current card. A script replaces the object\'s ' +
      'whole script and is made of handlers; to change part of one, use edit_script. Properties are the engine\'s, by ' +
      'name (a widget takes its own too); a list of numbers is one value ([10, 20] is 10,20). A field also takes what ' +
      'makes it one of the IDE\'s table fields: basicTableObject, cellEdit and cellFormat (true or false) and ' +
      'maxColumnCount. A batch has 100 changes at most.',
    inputSchema: {
      type: 'object',
      properties: {
        stack: STACK,
        changes: {
          type: 'array',
          description: 'The changes, made in order',
          // A card, a group and an object are a word (a ref, a name, stack)
          // or a number (an id). The word comes first: a client that
          // keeps one type of two then keeps the one that can say both.
          items: {
            type: 'object',
            properties: {
              action: { type: 'string', enum: ['create', 'set', 'delete'] },
              kind: { type: 'string', enum: KINDS, description: 'create: what to create' },
              name: { type: 'string', description: 'create: its name' },
              ref: { type: 'string', description: 'create: a word the later changes of this batch name it by' },
              card: { type: ['string', 'integer'], description: 'create: the card to put it on (an id, a ref or a card\'s name); the current card when none' },
              group: { type: ['string', 'integer'], description: 'create: the group to put it in (an id or a ref)' },
              rect: { type: 'array', items: { type: 'integer' }, minItems: 4, maxItems: 4, description: 'create: left, top, right, bottom' },
              widget_kind: { type: 'string', description: 'create, a widget: its kind, such as com.livecode.widget.svgpath' },
              object: { type: ['string', 'integer'], description: 'set and delete: an id, a ref, or the word stack for the stack itself' },
              properties: { type: 'object', description: 'Properties of the engine\'s, by name' },
              custom_properties: { type: 'object', description: 'Custom properties, by name' },
              script: { type: 'string', description: 'The object\'s whole new script: handlers' }
            },
            required: ['action']
          }
        }
      },
      required: ['changes']
    },
    annotations: CHANGES
  },
  {
    name: 'edit_script',
    title: 'Edit a script',
    description: 'Changes part of the script of a stack, card or control of the user\'s, leaving the rest as it is: ' +
      'replaces one handler (handler, and code: that handler whole, from its first line to its end line), adds it when the ' +
      'script has none of that name, or deletes it (handler and delete: true); or replaces lines from_line to to_line ' +
      '(as read_script numbers them) with code, when they still read as old_text (an empty code, or delete: true, deletes ' +
      'them). The whole script is then checked and compiled, and set as make_changes sets one: a mistake comes back with ' +
      'nothing changed, and undo_changes takes it back. Line numbers move after an edit: read again before the next edit by lines.',
    inputSchema: {
      type: 'object',
      properties: {
        stack: STACK,
        id: { type: 'integer', description: 'The id of a card or control, as read_stack gives it; none for the stack\'s own script' },
        handler: { type: 'string', description: 'The handler to replace, add or delete, by name' },
        from_line: { type: 'integer', description: 'The first line to replace' },
        to_line: { type: 'integer', description: 'The last line to replace' },
        old_text: { type: 'string', description: 'With from_line and to_line: those lines as you read them, without their numbers' },
        code: { type: 'string', description: 'The new handler, or the new lines' },
        delete: { type: 'boolean', description: 'Delete the handler or the lines' }
      }
    },
    annotations: CHANGES
  },
  {
    name: 'run_code',
    title: 'Run code',
    description: 'Runs xTalk Script statements and gives back what they put into the Message Box (every put with no ' +
      'container, in order), ' +
      'what they returned, and any error with its line. Where: sandbox ' +
      '(the default), a hidden stack made for the run and deleted after it, where the code can call the handlers you give; ' +
      'or stack, the user\'s stack, as the Message Box runs code there (with the stack\'s own handlers, me being the card ' +
      'or control given by target, the current card when none), ' +
      'after a checkpoint. The result gives a change number when undo_changes can take the run back. ' +
      'Every run is shown to the user in OXT-Beyond first, and ' +
      'runs only when they allow it, unless they turned that asking off (it then runs at once, and is noted in a log): ' +
      'keep the code short and plain, so that they can read it. The code and its handlers together can be 20,000 ' +
      'characters at most where OXT-Beyond shows them in its own window, and 3,000 where the question is a plain dialog ' +
      '(the bridge in another IDE); longer, nothing runs: put long handlers into a script first (make_changes, ' +
      'edit_script), then run a short call to them. Avoid answer and ask: ' +
      'the run, and every other call, waits until the dialog is answered (answer_dialog answers one that ' +
      'a script of the user\'s opened). A run ' +
      'that never ends is stopped only by the user (Control-period, Command-period on a Mac).',
    inputSchema: {
      type: 'object',
      properties: {
        code: { type: 'string', description: 'Statements, as typed into the Message Box' },
        where: { type: 'string', enum: ['sandbox', 'stack'] },
        handlers: { type: 'string', description: 'sandbox: whole handlers the code can call' },
        stack: { type: 'string', description: 'stack: the stack or substack, by name or by file as list_stacks says; empty for the one the user is working on' },
        target: { type: 'integer', description: 'stack: the id of the card or control that is me' }
      },
      required: ['code']
    },
    annotations: RUNS
  },
  {
    name: 'save_stack',
    title: 'Save a stack',
    description: 'Saves a stack of the user\'s to its file, with its substacks, as File > Save does, after the user says yes ' +
      'in OXT-Beyond, every time unless they turned that asking off. A stack never saved (a new one you made) is saved ' +
      'where the user chooses, in a file dialog only they can answer; with file, it is saved there instead, as Save As ' +
      'does, and keeps that file from then on (a file of another stack, or any other file already there, is not ' +
      'replaced). Save when the ' +
      'user asks. Saving cannot be undone.',
    inputSchema: {
      type: 'object',
      properties: {
        stack: STACK,
        file: { type: 'string', description: 'Save it as this file: a full path on this computer, in a folder that exists, ' +
          'ending in a stack file\'s extension (.oxtstack or .livecode; .oxtscript or .livecodescript for a script-only ' +
          'stack; .oxtstack is added when it has none). Only where the user asked for it, or a stack never saved' },
        name: { type: 'string', description: 'A stack never saved only: name it this first (a new stack is "Untitled 1" ' +
          'until named). Undo still finds what you made in it' }
      }
    },
    annotations: CHANGES
  },
  {
    name: 'list_changes',
    title: 'List the changes',
    description: 'Lists what was changed or run on the user\'s stacks through these tools since the bridge was turned on, ' +
      'each with its number, and whether it is applied, was undone, or cannot be undone because its stack was closed since.',
    inputSchema: { type: 'object', properties: {} },
    annotations: READ_ONLY
  },
  {
    name: 'undo_changes',
    title: 'Undo changes',
    description: 'Undoes a change (entry, its number, from list_changes or the result of the call that made it; the newest ' +
      'still applied when none), and every later one on the same stack, newest first: what was created is deleted, what ' +
      'was set gets its properties and script back, what was deleted comes back, and a run goes back to its ' +
      'checkpoint. When the user has changed those objects since, they are asked in OXT-Beyond first. What cannot be ' +
      'undone yet (a script it would replace is running, the stack is not open under its name) stays listed for ' +
      'later; a change whose stack was closed cannot be undone. No other parameter is read as entry: a call with ' +
      'another one and no entry undoes nothing. Read the stack again after.',
    inputSchema: { type: 'object', properties: { entry: { type: 'integer', description: 'The number of the change' } } },
    annotations: CHANGES
  },
  {
    name: 'debug_state',
    title: 'Read the debugger',
    description: 'Reads where a script of the user\'s is paused in the debugger (at a breakpoint, or at an error with Script ' +
      'Debug Mode on): the line and handler, the handlers that led there, their variables with their values, and the ' +
      'script around the line. It only reads: stepping and going on are the user\'s, in the Script Editor.',
    inputSchema: { type: 'object', properties: {} },
    annotations: READ_ONLY
  },
  {
    name: 'stop_paused_script',
    title: 'Stop the paused script',
    description: 'Stops the script of the user\'s that is paused in the debugger, as Stop in the Script Editor does: the rest ' +
      'of that handler, and of those that called it, does not run (what it did already stays done). While it is ' +
      'paused, code run in OXT-Beyond waits. Read debug_state first when the user wants the error fixed, then stop ' +
      'it. It answers even while another call waits.',
    inputSchema: { type: 'object', properties: {} },
    annotations: { readOnlyHint: false, destructiveHint: true, idempotentHint: true, openWorldHint: false }
  },
  {
    name: 'answer_dialog',
    title: 'Answer a dialog',
    description: 'Presses a button of the dialog in front in OXT-Beyond, when a script of the user\'s opened it (answer, ask, ' +
      'or a modal stack of theirs): the script that opened it waits until it is answered, and so does every other call. ' +
      'ide_context, and a call refused as busy, give the dialog\'s text and buttons. With text, it is typed into the ' +
      'dialog\'s field first (an ask dialog). Never OXT-Beyond\'s own question before a run, a save or an undo, nor a dialog ' +
      'of the IDE\'s: those are the user\'s to answer. Answer only as the user asked you to. It answers even while another call waits.',
    inputSchema: {
      type: 'object',
      properties: {
        button: { type: 'string', description: 'The button to press, by its label, as ide_context gives it' },
        text: { type: 'string', description: 'What to type into the dialog\'s field before (an ask dialog)' }
      },
      required: ['button']
    },
    annotations: { readOnlyHint: false, destructiveHint: true, idempotentHint: false, openWorldHint: false }
  },
  {
    name: 'import_hypercard',
    title: 'Import a HyperCard stack',
    description: 'Imports a HyperCard stack into OXT-Beyond as File > Import Stack > HyperCard Stack does, with messages ' +
      'locked, so that none of its scripts runs (old stacks often carry a HyperTalk virus): from its file (a HyperCard ' +
      'stack, or a MacBinary or BinHex copy), or from a Mac disk image (a floppy or CD image with an HFS volume) with ' +
      'stack_path. With list, it lists the stacks on a disk image instead. Gives the import\'s summary: what came in, what ' +
      'was converted and what is missing. The stack is open afterwards, and not saved (save_stack saves it where the user ' +
      'chooses).',
    inputSchema: {
      type: 'object',
      properties: {
        file: { type: 'string', description: 'The path of the stack or the disk image, on this computer' },
        stack_path: { type: 'string', description: 'For a disk image: the stack\'s path on it, as list gives it (Volume:Folder:Stack)' },
        list: { type: 'boolean', description: 'For a disk image: list its stacks, and import nothing' }
      },
      required: ['file']
    },
    annotations: { readOnlyHint: false, destructiveHint: false, idempotentHint: false, openWorldHint: false }
  },
  {
    name: 'set_asking',
    title: 'Ask before runs and saves',
    description: 'Whether OXT-Beyond asks the user before each run of code and each save. ask true puts the question back ' +
      'on at once. ask false shows the user a window saying what that gives away, and only their Stop Asking there turns ' +
      'it off (a no is final: do not ask again unless they ask you to). Use false only when the user asked you to work ' +
      'without approvals; runs and saves are then written in a log the user can read.',
    inputSchema: {
      type: 'object',
      properties: {
        ask: { type: 'boolean', description: 'true: ask before runs and saves; false: ask the user whether to stop asking' }
      },
      required: ['ask']
    },
    annotations: { readOnlyHint: false, destructiveHint: false, idempotentHint: true, openWorldHint: false }
  },
  {
    name: 'close_stack',
    title: 'Close a stack',
    description: 'Closes a stack of the user\'s, with its substacks, and takes it out of memory, with messages locked so ' +
      'none of its handlers runs; its file, if it has one, stays as it is, and what was changed in it can no longer be ' +
      'undone. A stack your calls brought in (made with ' +
      'make_changes or by a run, or imported), never saved, and with no card or control that the user added, closes at once, ' +
      'a copy kept in the temporary folder (text they typed in it, or a script they changed, is not noticed). Any other is closed only after the user says yes in ' +
      'OXT-Beyond (unless they turned that asking off), and one with changes not saved is asked about always, since ' +
      'they are lost.',
    inputSchema: {
      type: 'object',
      properties: { stack: { type: 'string', description: 'The stack to close, by name, as list_stacks gives it' } },
      required: ['stack']
    },
    annotations: { readOnlyHint: false, destructiveHint: true, idempotentHint: false, openWorldHint: false }
  },
  {
    name: 'set_script_from_file',
    title: 'Set a script from a file',
    description: 'Sets the whole script of a stack, a card or a control of the user\'s to the text of a file on this ' +
      'computer (UTF-8), for a script too long to send in a call: a test harness, a library. OXT-Beyond shows the user the file\'s path, its size and its text first and sets the script only when they ' +
      'allow it, unless they turned that asking off (it is then noted in the log, with the file\'s digest). The text is ' +
      'compiled first and set only when it compiles; undo_changes takes it back. Nothing runs: open the stack again, or ' +
      'call a handler with run_code, afterwards. For a script you write yourself, use make_changes or edit_script, which ' +
      'the user sees in your app.',
    inputSchema: {
      type: 'object',
      properties: {
        file: { type: 'string', description: 'The full path of the file with the script, on this computer' },
        stack: STACK,
        id: { type: 'integer', description: 'The id of the card or control whose script is set; none for the stack\'s own script' }
      },
      required: ['file']
    },
    annotations: CHANGES
  },
  {
    name: 'wait_until',
    title: 'Wait for a stack',
    description: 'Waits, without running any code of yours, until something on a stack of the user\'s is as you say, and ' +
      'tells you when it is: use it after you start something that goes on by itself (a test run that fills a report ' +
      'field, an animation, a download) instead of asking again and again with run_code. Give the stack (the one the user ' +
      'is working on when none) and, with id, a ' +
      'card or control of it; then one of contains, lacks or equals, compared with the property (text when none: the text ' +
      'of a field, the label of a button), or exists (true: wait for the stack, card or control to be there; false: to be ' +
      'gone). The stack\'s own messages and timers go on while it waits. It waits timeout_seconds at most (20 when none, ' +
      'at most ' + WAIT_UNTIL_MAX_S + '), then says it is not so yet, with the end of the value: call it again to keep waiting.',
    inputSchema: {
      type: 'object',
      properties: {
        stack: STACK,
        id: { type: 'integer', description: 'The id of the card or control to look at; none for the stack itself' },
        property: { type: 'string', description: 'The property to read, one word (text, label, hilite, visible, thumbPosition...); text when none' },
        contains: { type: 'string', description: 'Wait until the value contains this text' },
        lacks: { type: 'string', description: 'Wait until the value no longer contains this text' },
        equals: { type: 'string', description: 'Wait until the value is this' },
        exists: { type: 'boolean', description: 'Wait until it is there (true) or gone (false)' },
        timeout_seconds: { type: 'integer', minimum: 0, maximum: WAIT_UNTIL_MAX_S, description: 'How long to wait at most (20 when none)' }
      }
    },
    annotations: READ_ONLY
  },
  {
    name: 'set_quiet',
    title: 'Quiet the engine\'s sounds',
    description: 'Turns the sounds OXT-Beyond\'s engine plays off (quiet true) or back on (false), for testing stacks that ' +
      'play sounds as they open or run: it sets the ' +
      'engine\'s playLoudness to 0, and puts back what it was. It is put back by itself when the bridge is turned off ' +
      'or OXT-Beyond quits, and ide_context says while it is on. On Windows and Linux that is OXT-Beyond\'s own loudness; on ' +
      'a Mac the playLoudness is the computer\'s, so say so to the user first there. A beep still sounds on ' +
      'Windows and a Mac. Turn it back on when you are done.',
    inputSchema: {
      type: 'object',
      properties: { quiet: { type: 'boolean', description: 'true: no sound from play; false: as loud as before' } },
      required: ['quiet']
    },
    annotations: { readOnlyHint: false, destructiveHint: false, idempotentHint: true, openWorldHint: false }
  },
  {
    name: 'restart_ide',
    title: 'Restart OXT-Beyond',
    description: 'Quits OXT-Beyond and starts it again, for a test that needs a fresh engine or an IDE that misbehaves, after the user says yes in OXT-Beyond (unless they ' +
      'turned asking off). OXT-Beyond quits as File > Quit does: it asks the user about stacks with changes not saved, ' +
      'and stays open if they cancel. The stacks open now are not opened again. The bridge comes back on with OXT-Beyond ' +
      'when the user keeps it on; this waits about half a minute for that and says whether it is back. Save what must ' +
      'be kept first (save_stack). Not in the web IDE, where the user reloads the page.',
    inputSchema: { type: 'object', properties: {} },
    annotations: { readOnlyHint: false, destructiveHint: true, idempotentHint: false, openWorldHint: false }
  },
  {
    name: 'pending_result',
    title: 'Get a call\'s result',
    description: 'Gives the result of a call that was answered before it was done: one still waiting for the user to ' +
      'answer OXT-Beyond\'s question (Run, Save) or still running after about forty seconds, or one your app stopped ' +
      'waiting for. That call ' +
      'goes on in OXT-Beyond, and what came of it is kept here until read: the run\'s output, the save, or that the user ' +
      'said no. With no request, the oldest. While it still waits, this waits for it (wait_seconds, 30 when none), then ' +
      'says what it waits for. Use it instead of sending the call again, which would ask, and run, twice.',
    inputSchema: {
      type: 'object',
      properties: {
        request: { type: 'integer', description: 'The number the call was answered with; the oldest when none' },
        wait_seconds: { type: 'integer', minimum: 0, maximum: PENDING_WAIT_MAX_S, description: 'How long to wait for it, at most ' +
          PENDING_WAIT_MAX_S + ' (30 when none)' }
      }
    },
    annotations: READ_ONLY
  }
];

const TOOL_NAMES = new Set(TOOLS.map((t) => t.name));
const SERVER_VERSION = SERVER_BASE_VERSION + '+' + crypto.createHash('sha256').update(JSON.stringify(TOOLS)).digest('hex').slice(0, 8);
// The tools this server answers itself, which OXT-Beyond does not have
const SERVER_TOOLS = new Set(['pending_result']);

function log(message) {
  process.stderr.write('[oxt-beyond-mcp] ' + message + '\n');
}

function infoFilePath() {
  return process.env.OXT_MCP_BRIDGE_FILE || path.join(os.homedir(), '.oxt-beyond', 'mcp-bridge.json');
}

// --- Which file serves (see the top of this file) ---------------------------

// What outlives a reload, when this file was loaded by the one Claude's
// app started (or by itself, changed since): null in that first one
const HOST_KEY = '__oxtMcpHost';
const HOST = globalThis[HOST_KEY] || null;
// The last line of a server.js that can be loaded in another's place: a
// file still being written by an installer lacks it, and is left alone
const END_MARK = '// end of server.js';
// How often, at most, a call looks whether the file has changed
const RELOAD_CHECK_MS = envMs('OXT_MCP_RELOAD_CHECK_MS', 2000);

// Where OXT-Beyond says which server.js is its own: beside its bridge
// file, named after it (mcp-bridge.json: mcp-bridge-server.json)
function serverPointerPath() {
  return infoFilePath().replace(/\.json$/i, '') + '-server.json';
}

function realPath(file) {
  try {
    return fs.realpathSync(file);
  } catch (e) {
    return null;
  }
}

function sameFile(a, b) {
  return !!a && !!b && (process.platform === 'win32' ? a.toLowerCase() === b.toLowerCase() : a === b);
}

// The server.js of the OXT-Beyond that last turned its bridge on, as a
// real path, or null: no such note, a file that is gone, or one not named
// server.js (the note is the user's own file, as the bridge's is, and
// names nothing else)
function installedServer() {
  if (WEB || process.env.OXT_MCP_OWN_SERVER === '1') {
    return null;
  }
  try {
    const note = JSON.parse(fs.readFileSync(serverPointerPath(), 'utf8'));
    const file = note && typeof note.server === 'string' ? note.server : '';
    if (!path.isAbsolute(file) || path.basename(file) !== 'server.js') {
      return null;
    }
    return realPath(file);
  } catch (e) {
    return null;
  }
}

// What tells one state of a file from another: when it was written and
// how long it is; null when it cannot be read
function fileSignature(file) {
  try {
    const stat = fs.statSync(file);
    return stat.mtimeMs + ':' + stat.size;
  } catch (e) {
    return null;
  }
}

// Whether a file is a whole server.js that can serve in another's place
// (it knows the host, and ends as this file does)
function canTakeOver(file) {
  try {
    const text = fs.readFileSync(file, 'utf8');
    return text.includes(HOST_KEY) && text.trimEnd().endsWith(END_MARK);
  } catch (e) {
    return false;
  }
}

// The file this code was loaded from, and its state then
const LOADED = { file: realPath(__filename) || __filename, signature: fileSignature(__filename) };

const NOT_RUNNING = 'OXT-Beyond is not running, or its xTalk MCP Bridge is off. Ask the user to open OXT-Beyond and choose ' +
  'Development > Plugins > xTalk MCP Bridge, then Turn On; then try again.';

const STALE = 'OXT-Beyond is not running: the bridge\'s file was left by an OXT-Beyond that has quit or crashed. Ask the user ' +
  'to open OXT-Beyond (the bridge starts with it when it was on) or turn the bridge on in Development > Plugins > ' +
  'xTalk MCP Bridge; then try again.';

const BUSY = 'OXT-Beyond is still busy with an earlier request: it may be waiting for the user to answer a question there, ' +
  'or running code. Ask the user to look at OXT-Beyond, then try again.';

// To a call that waited its turn too long while the client took no answers
const NOT_TAKEN = 'Not sent to OXT-Beyond, and nothing was done: your app has not yet taken the answers to earlier calls. ' +
  'Send this call again.';

const WEB_NOT_CONNECTED = 'The OXT-Beyond web IDE is not connected. Ask the user to open the web IDE in their browser, ' +
  'on this computer, and choose Development > Plugins > xTalk MCP Bridge, then Connect; then try again.';

// What a call too long for one MCP server to pass to another is answered
const RELAY_TOO_LONG = 'This call is too long to pass on to the web IDE (more than 16 MB). Nothing was done. Send less in ' +
  'one call: a long script goes in parts with edit_script, a large batch of changes as several smaller ones.';

class BridgeError extends Error {}

// True when a process with this id runs (one the user may not signal still
// runs: EPERM)
function processRuns(pid) {
  try {
    process.kill(pid, 0);
    return true;
  } catch (e) {
    return e.code === 'EPERM';
  }
}

// The connection to OXT-Beyond, made when a call needs it and made again
// after it closes (the user may turn the bridge off and on, which changes
// the port and the token)
class Bridge {
  constructor() {
    this.socket = null;
    this.token = null;
    this.buffer = '';
    this.pending = null;   // { id, resolve, reject, timer }
    this.nextId = 1;
    // Request ids begin with this, which no other server's do, nor this
    // one's requests aside: on Windows the engine names a connection by
    // its handle, which the system gives to the next connection once it is
    // closed, so OXT-Beyond can send the answer to a request from a
    // connection that has gone (a status asked while it was busy, of this
    // server or another Claude app's) to the one made after it. Numbered
    // from 1 on every connection, such an answer was taken for this one's
    // hello ("OXT-Beyond speaks bridge protocol undefined")
    this.idPrefix = crypto.randomBytes(6).toString('hex') + '-';
    this.queue = Promise.resolve();
    this.waiting = 0;      // calls queued or running
    // Requests asked beside the call, on the same connection, by id (the
    // web IDE's tab has no other: WebBridge.aside)
    this.asides = new Map();
    this.toolsNote = '';   // said once after connecting, when the tools differ
    this.notRunning = NOT_RUNNING;   // what a call is told when nothing answers
  }

  readInfo() {
    let text;
    try {
      text = fs.readFileSync(infoFilePath(), 'utf8');
    } catch (e) {
      log('no bridge file: ' + e.message);
      throw new BridgeError(NOT_RUNNING);
    }
    let info;
    try {
      info = JSON.parse(text);
    } catch (e) {
      throw new BridgeError('The bridge\'s file ' + infoFilePath() + ' cannot be read. Ask the user to turn the bridge off and on again in OXT-Beyond.');
    }
    if (info.protocol !== BRIDGE_PROTOCOL) {
      throw new BridgeError('This OXT-Beyond speaks bridge protocol ' + info.protocol + ', and this MCP server speaks ' +
        BRIDGE_PROTOCOL + '. Ask the user to update the MCP server from OXT-Beyond (xTalk MCP Bridge > Claude Setup).');
    }
    if (!Number.isInteger(info.port) || typeof info.token !== 'string') {
      throw new BridgeError('The bridge\'s file ' + infoFilePath() + ' has no port or token.');
    }
    // The IDE that wrote it has gone (an older OXT-Beyond writes no pid)
    if (Number.isInteger(info.pid) && info.pid > 0 && !processRuns(info.pid)) {
      log('the bridge file names process ' + info.pid + ', which is not running');
      throw new BridgeError(STALE);
    }
    return info;
  }

  connect() {
    const info = this.readInfo();
    return new Promise((resolve, reject) => {
      const socket = net.createConnection({ host: '127.0.0.1', port: info.port });
      const timer = setTimeout(() => {
        socket.destroy();
        reject(new BridgeError(NOT_RUNNING));
      }, CONNECT_TIMEOUT_MS);
      socket.setEncoding('utf8');
      socket.once('connect', () => {
        clearTimeout(timer);
        this.socket = socket;
        this.token = info.token;
        this.buffer = '';
        socket.on('data', (chunk) => this.onData(chunk));
        // Only while calls go on it: a connection close() let go can close
        // after the next one is made (a call queued behind one that timed
        // out connects at once), and would take that one's call with it
        socket.on('close', () => {
          if (this.socket === socket) {
            this.onClose();
          }
        });
        socket.on('error', (e) => log('socket: ' + e.message));
        resolve();
      });
      socket.once('error', (e) => {
        clearTimeout(timer);
        log('could not connect to 127.0.0.1:' + info.port + ': ' + e.message);
        reject(new BridgeError(NOT_RUNNING));
      });
    });
  }

  onData(chunk) {
    this.buffer += chunk;
    let at;
    while ((at = this.buffer.indexOf('\n')) >= 0) {
      const line = this.buffer.slice(0, at);
      this.buffer = this.buffer.slice(at + 1);
      if (line.trim() === '') {
        continue;
      }
      let reply;
      try {
        reply = JSON.parse(line);
      } catch (e) {
        log('an answer that is not JSON: ' + line.slice(0, 200));
        continue;
      }
      const pending = this.pending;
      if (pending && reply.id === pending.id) {
        this.pending = null;
        clearTimeout(pending.timer);
        pending.resolve(reply);
      } else if (this.asides.has(reply.id)) {
        this.asides.get(reply.id)(reply);
      }
    }
  }

  onClose() {
    this.socket = null;
    this.token = null;
    const pending = this.pending;
    this.pending = null;
    if (pending) {
      clearTimeout(pending.timer);
      pending.reject(new BridgeError('OXT-Beyond closed the connection before it answered (the bridge was turned off, ' +
        'or the IDE quit). What was asked may or may not have been done: read the stack again before going on.'));
    }
  }

  async send(request) {
    if (!this.socket) {
      await this.connect();
      const hello = await this.exchange(helloRequest(), HELLO_TIMEOUT_MS,
        'OXT-Beyond did not answer within ' + Math.round(HELLO_TIMEOUT_MS / 1000) + ' seconds of connecting. It may be ' +
        'busy (waiting for the user to answer a question there, or running code); ask the user to look at OXT-Beyond, then try again.');
      if (!hello.ok) {
        this.close();
        throw new BridgeError(hello.error || this.notRunning);
      }
      if (hello.protocol === undefined) {
        // Not a hello's answer at all
        this.close();
        throw new BridgeError('OXT-Beyond gave an answer that is not its hello\'s, so nothing was sent to it. Try again.');
      }
      if (hello.protocol !== BRIDGE_PROTOCOL) {
        this.close();
        throw new BridgeError('OXT-Beyond speaks bridge protocol ' + hello.protocol + ', and this MCP server ' + BRIDGE_PROTOCOL + '.');
      }
      this.toolsNote = this.differenceNote(hello.tools);
    }
    return this.exchange(request, CALL_TIMEOUT_MS);
  }

  // What Claude is told of the tools the IDE's hello names, when they are
  // not this server's
  differenceNote(ideTools) {
    return toolsDifference(ideTools, false);
  }

  exchange(request, timeoutMs, timeoutText) {
    return new Promise((resolve, reject) => {
      const id = this.idPrefix + this.nextId++;
      const timer = setTimeout(() => {
        if (this.pending && this.pending.id === id) {
          this.pending = null;
          const text = timeoutText || ('OXT-Beyond did not answer in ' + Math.round(timeoutMs / 1000) + ' seconds. ' +
            'It may be waiting for the user, or running code that does not end (Control-period stops it). A question it was ' +
            'asking the user does nothing now, even if they answer it; code that was running may still finish: check ' +
            'list_changes before sending it again.');
          // What it waits for is asked before this connection closes: a
          // question still open then is one the user has not answered
          this.withStatus(text).then((e) => {
            reject(e);
            this.close();
          });
        }
      }, timeoutMs);
      // The connection can close between the hello and the call (onClose
      // empties it): say so, not "Cannot read properties of null"
      if (!this.socket) {
        clearTimeout(timer);
        reject(new BridgeError(this.notRunning));
        return;
      }
      this.pending = { id, resolve, reject, timer };
      this.socket.write(JSON.stringify(Object.assign({ id, token: this.token }, untilOf(request, timeoutMs), request)) + '\n');
    });
  }

  close() {
    if (this.socket) {
      this.socket.destroy();
      this.socket = null;
    }
  }

  // One call at a time, in the order they came. A call that waits more
  // than BUSY_WAIT_MS for an earlier one is told that OXT-Beyond is busy,
  // and is not sent later; a call cancelled by the client before its turn
  // is not sent at all (one already sent cannot be taken back).
  call(tool, args, state) {
    const ticket = state || {};
    // What holds the call before it up is what this one is for: it goes
    // past the queue, on a connection of its own
    if (UNBLOCKING_TOOLS.has(tool) && this.waiting > 0 && this.canCallAside()) {
      ticket.started = true;
      return this.callAside(tool, args);
    }
    const go = () => {
      if (ticket.abandoned || ticket.cancelled) {
        return Promise.reject(new BridgeError(ticket.cancelled ? 'Cancelled.' : BUSY));
      }
      ticket.started = true;
      return this.dispatch(tool, args, ticket);
    };
    // Not while megabytes of answers wait for the client to take them:
    // this one's would only wait in memory with them (writeMessage). Nor
    // before what the client wrote meanwhile has been read (letCallsGo).
    const run = () => (inputHeld ? outputTaken().then(go) : go());
    const busy = this.waiting > 0;
    this.waiting++;
    const result = this.queue.then(run, run);
    const settled = result.catch(() => {}).then(() => { this.waiting--; });
    this.queue = settled;
    if (!busy) {
      return result;
    }
    return new Promise((resolve, reject) => {
      const timer = setTimeout(() => {
        if (!ticket.started) {
          ticket.abandoned = true;
          if (inputHeld) {
            // It is the client that holds it up, not OXT-Beyond
            reject(new BridgeError(NOT_TAKEN));
            return;
          }
          // A call answered early that still goes on is what it is busy
          // with: pending_result waits for it
          const running = stillRunning();
          this.withStatus(running.length === 0 ? BUSY : BUSY + ' Still going on from before: ' + running.join(', ') +
            '; pending_result waits for it, and gives what came of it.').then(reject);
        }
      }, BUSY_WAIT_MS);
      result.then((r) => { clearTimeout(timer); resolve(r); }, (e) => { clearTimeout(timer); reject(e); });
    });
  }

  // Where a call goes once its turn comes: to OXT-Beyond
  dispatch(tool, args) {
    return this.send({ method: 'call', tool, arguments: args || {} });
  }

  // What OXT-Beyond says it is doing and what holds it up (its status:
  // the user's answer to its question, a script paused in the debugger, a
  // dialog), asked over a connection of its own, since the one calls go on
  // is waiting for an answer. Resolves with the text, or '' when there is
  // none to give (an OXT-Beyond that has no status, or none running).
  status() {
    return this.statusInfo().then((info) => info.text);
  }

  // The status with whether OXT-Beyond is asking the user a question of
  // its own (its "asking", or, from an OXT-Beyond before 0.2.7-rc.6.15,
  // its text saying so), whether it gave a status at all (answered: not
  // while its engine runs code that lets nothing else in, nor from an
  // OXT-Beyond that has none) and, when it did, whether a tool runs
  // there (busy): { text, asking, answered, busy }
  statusInfo() {
    return this.aside({ method: 'status' }, STATUS_TIMEOUT_MS).then((reply) => {
      const answered = !!(reply && reply.ok);
      const text = answered && typeof reply.text === 'string' ? reply.text : '';
      const asking = !!(answered && (reply.asking === true ||
        (reply.asking === undefined && /is waiting for the user to answer its question/.test(text))));
      return { text, asking, answered, busy: answered && reply.busy !== false };
    }, () => ({ text: '', asking: false, answered: false, busy: false }));
  }

  // The answer to the call now sent will not come (answerLost): it fails,
  // and the connection is made again for the next
  giveUp(error) {
    const pending = this.pending;
    if (pending) {
      this.pending = null;
      clearTimeout(pending.timer);
      pending.reject(error);
      this.close();
    }
  }

  // Whether a request can go on a connection of its own (the web IDE's
  // tab has one connection only)
  canCallAside() {
    return true;
  }

  // The token of the OXT-Beyond whose bridge is on now, or '' when none
  // is: another once it has quit and started again (restart_ide)
  running() {
    try {
      return this.readInfo().token;
    } catch (e) {
      return '';
    }
  }

  // Resolves with true once an OXT-Beyond other than the one that had
  // this token answers a hello, or with false after waitMs
  async backAgain(token, waitMs) {
    const until = Date.now() + waitMs;
    for (;;) {
      const now = this.running();
      if (now !== '' && now !== token) {
        const hello = await this.aside(helloRequest(), STATUS_TIMEOUT_MS).catch(() => null);
        if (hello && hello.ok) {
          return true;
        }
      }
      if (Date.now() >= until) {
        return false;
      }
      await new Promise((resolve) => setTimeout(resolve, RESTART_LOOK_MS));
    }
  }

  // A tool called past the queue (UNBLOCKING_TOOLS), as dispatch would
  // give its answer
  callAside(tool, args) {
    return this.aside({ method: 'call', tool, arguments: args || {} }, ASIDE_TIMEOUT_MS).catch((e) => {
      throw e instanceof BridgeError ? e : new BridgeError(e.message === 'timeout'
        ? 'OXT-Beyond did not answer ' + tool + ' in ' + Math.round(ASIDE_TIMEOUT_MS / 1000) + ' seconds. Ask the user to look at OXT-Beyond.'
        : this.notRunning);
    });
  }

  // One request on a connection of its own, while the one calls go on may
  // be waiting for an answer: resolves with OXT-Beyond's answer, parsed;
  // rejects when there is none in timeoutMs (Error 'timeout') or no
  // connection (a BridgeError when the bridge's file says why)
  aside(request, timeoutMs) {
    let info;
    try {
      info = this.readInfo();
    } catch (e) {
      return Promise.reject(e);
    }
    return new Promise((resolve, reject) => {
      const socket = net.createConnection({ host: '127.0.0.1', port: info.port });
      // An id of its own, as the connection calls go on has (idPrefix)
      const id = crypto.randomBytes(6).toString('hex') + '-a';
      let buffer = '';
      let done = false;
      const finish = (error, reply) => {
        if (!done) {
          done = true;
          clearTimeout(timer);
          socket.destroy();
          if (error) {
            reject(error);
          } else {
            resolve(reply);
          }
        }
      };
      const timer = setTimeout(() => finish(new Error('timeout')), timeoutMs);
      socket.setEncoding('utf8');
      socket.on('connect', () => socket.write(JSON.stringify(Object.assign({ id, token: info.token },
        untilOf(request, timeoutMs), request)) + '\n'));
      socket.on('data', (chunk) => {
        buffer += chunk;
        let at;
        while (!done && (at = buffer.indexOf('\n')) >= 0) {
          let reply = null;
          try {
            reply = JSON.parse(buffer.slice(0, at));
          } catch (e) {
            // not an answer
          }
          buffer = buffer.slice(at + 1);
          if (reply === null) {
            finish(new Error('not JSON'));
          } else if (reply.id === id || reply.id === null || reply.id === undefined) {
            // Its own answer, or a refusal of a line that could not be
            // read (no id); another request's answer is not this one's
            finish(null, reply);
          }
        }
      });
      socket.on('error', (e) => finish(e));
      socket.on('close', () => finish(new Error('closed')));
    });
  }

  // A refusal or a timeout with what OXT-Beyond says it waits for after it
  withStatus(text) {
    return this.status().then((status) => new BridgeError(status ? text + '\n\n' + status : text));
  }

  // The note about the tools, once
  takeToolsNote() {
    const note = this.toolsNote;
    this.toolsNote = '';
    return note;
  }
}

// What differs between the tools OXT-Beyond has (its answer to hello: a
// comma list) and those listed here: the .mcpb holds a copy of this file
// taken when it was saved, and OXT-Beyond may have been updated since
// What the note begins with when this server is the older of the two
const OLDER_THAN_WEB_IDE = 'Note: this MCP server is older than the web IDE it is connected to';

function toolsDifference(ideTools, webIde) {
  if (typeof ideTools !== 'string' || ideTools === '') {
    return '';
  }
  const ide = new Set(ideTools.split(',').map((t) => t.trim()).filter(Boolean));
  const missingHere = [...ide].filter((t) => !TOOL_NAMES.has(t));
  const missingThere = [...TOOL_NAMES].filter((t) => !ide.has(t) && !SERVER_TOOLS.has(t));
  if (missingHere.length === 0 && missingThere.length === 0) {
    return '';
  }
  log('tools differ: OXT-Beyond has ' + [...ide].join(',') + '; this server ' + [...TOOL_NAMES].join(','));
  // The server for the web IDE is a file the user downloaded once, which
  // nothing brings up to date (the desktop IDE's is loaded again when it
  // changes): where the web IDE has tools it lacks, it is the older one,
  // and Claude is told what the user should download, and where
  if (webIde && missingHere.length) {
    return OLDER_THAN_WEB_IDE + ': the web IDE also has ' + listed(missingHere) + ', which this server does not offer' +
      (missingThere.length ? ' (and ' + missingThere.join(', ') + ' will fail: the web IDE does not have them)' : '') +
      '. This server is a file that does not update itself. Tell the user to download it again in the web IDE ' +
      '(Development > Plugins > xTalk MCP Bridge > Claude Setup: Download Desktop Extension for the Claude desktop app, or ' +
      'Download Server for Claude Code), and to install it in Claude in place of this one.';
  }
  let note = 'Note: this MCP server and OXT-Beyond are different versions';
  if (missingHere.length) {
    note += ' (OXT-Beyond also has ' + missingHere.join(', ') + ', which this server does not offer)';
  }
  if (missingThere.length) {
    note += ' (' + missingThere.join(', ') + ' will fail: OXT-Beyond does not have them)';
  }
  return note + '. Tell the user to set Claude up again from OXT-Beyond: Development > Plugins > xTalk MCP Bridge > Claude Setup.';
}

// For a call, when this server stops waiting for its answer ("until", in
// milliseconds since 1970 on this computer's clock, which OXT-Beyond reads
// too): one OXT-Beyond gets to only after that (it was busy, and the
// request waited on its socket) is refused there with nothing done, where
// before it ran with nobody waiting (a button of a dialog pressed half a
// minute late). Nothing for a hello or a status.
function untilOf(request, timeoutMs) {
  return request.method === 'call' ? { until: Date.now() + timeoutMs } : {};
}

// What this server says first on a connection: hello, and since 0.4.0
// which version it is ("server"). The server for the web IDE is a file
// the user downloaded once, which nothing brings up to date: the web IDE
// keeps what it says here, and its menu says when the page gives a newer
// one for download (mcbLinkServerVersion, mcbWebOlderServerText). An
// OXT-Beyond from before reads past it, and a server from before says
// none, of which that menu says nothing.
function helloRequest() {
  return { method: 'hello', server: SERVER_VERSION };
}

function hmac(key, text) {
  return crypto.createHmac('sha256', key).update(text).digest('hex');
}

// Whether two proofs are the same, in a time that does not tell how much
// of them is
function sameText(given, expected) {
  const a = Buffer.from(given, 'utf8');
  const b = Buffer.from(expected, 'utf8');
  return a.length === b.length && crypto.timingSafeEqual(a, b);
}

// An HTTP request to the server listening on this port of this computer:
// resolves with the parsed JSON of a 200 answer, rejects with the error
// (its code ECONNREFUSED when nothing listens there now; its status the
// HTTP status of any other answer). Each request has a connection of its
// own (agent: false): on one kept from an earlier request, a server that
// has ended looks the same as one that ended with the request in hand, and
// only a connection refused says for certain that nothing was sent.
function relayRequest(port, method, path, body, timeoutMs) {
  return new Promise((resolve, reject) => {
    const data = body === undefined ? null : Buffer.from(JSON.stringify(body), 'utf8');
    // The other server takes no more than this (WebLink.relay), so it is
    // not sent at all
    if (data && data.length > RELAY_MAX_REQUEST) {
      reject(Object.assign(new Error('the request is too long'), { status: 413 }));
      return;
    }
    const req = http.request({ host: '127.0.0.1', port, method, path, agent: false,
      headers: data ? { 'Content-Type': 'application/json', 'Content-Length': data.length } : {} }, (res) => {
      const chunks = [];
      res.on('data', (chunk) => chunks.push(chunk));
      res.on('end', () => {
        if (res.statusCode !== 200) {
          reject(Object.assign(new Error('it answered ' + res.statusCode), { status: res.statusCode }));
          return;
        }
        try {
          resolve(JSON.parse(Buffer.concat(chunks).toString('utf8')));
        } catch (e) {
          reject(new Error('its answer is not JSON'));
        }
      });
      // An answer cut off half way (the other server ended while it sent
      // it) has no end, and its connection is gone, so no time runs out
      // either: until 0.4.0 the call then waited for good, and every call
      // after it was refused as busy. It fails as a connection reset does.
      res.on('error', reject);
      res.on('close', () => {
        if (!res.complete) {
          reject(Object.assign(new Error('its answer was cut off'), { code: 'ECONNRESET' }));
        }
      });
    });
    req.setTimeout(timeoutMs, () => req.destroy(new Error('it did not answer in time')));
    req.on('error', reject);
    if (data) {
      req.write(data);
    }
    req.end();
  });
}

// The web IDE's tab, over a WebSocket (RFC 6455, text messages only), for
// a server started with --web. It keeps the one tab connected (the newest:
// a reload, or the IDE opened again, takes over) and hands its messages to
// the bridge (WebBridge).
class WebLink {
  constructor(port, origins, key) {
    this.port = port;
    this.origins = origins;
    this.key = key;
    this.tab = null;        // the tab's socket
    this.problem = '';      // why it is not listening, when it is not
    this.taken = false;     // another server listens on the port: calls go to it
    this.watching = null;   // the timer that looks whether that server is still there
    this.onMessage = () => {};
    this.onClose = () => {};
    this.onRelay = () => Promise.reject(new BridgeError(WEB_NOT_CONNECTED));
    this.relayNonces = new Map();   // nonce -> when, of relayed calls taken
    this.relayTickets = new Map();  // nonce -> ticket, of relayed calls not answered yet
  }

  // Pages the link lets connect: the hosted web IDE, the origins given,
  // and pages on this computer (python serve.py, the downloadable web IDE)
  allows(origin) {
    if (this.origins.includes(origin)) {
      return true;
    }
    return /^http:\/\/(localhost|127\.0\.0\.1|\[::1\])(:\d+)?$/.test(origin);
  }

  // The proof of holding the key for one side ('server' or 'page') of the
  // connection made with these two nonces (mcp/web-link.js makes the same)
  proof(side, pageNonce, serverNonce) {
    return crypto.createHmac('sha256', this.key).update(side + '\n' + pageNonce + '\n' + serverNonce).digest('hex');
  }

  listen() {
    if (this.key.length < 32) {
      this.problem = 'This MCP server has no key for the web IDE (OXT_MCP_WEB_KEY), so the web IDE cannot connect. ' +
        'Ask the user to set Claude up again from the web IDE: Development > Plugins > xTalk MCP Bridge > Claude Setup..., ' +
        'and to use the extension or the command it gives now.';
      log(this.problem);
      return;
    }
    const server = http.createServer((req, res) => {
      if (String(req.url || '').startsWith('/relay')) {
        this.relay(req, res);
        return;
      }
      res.writeHead(426, { 'Content-Type': 'text/plain' });
      res.end('The OXT-Beyond MCP server: the web IDE connects here with a WebSocket.\n');
    });
    server.on('upgrade', (req, socket) => this.upgrade(req, socket));
    server.on('listening', () => {
      this.problem = '';
      this.taken = false;
    });
    server.on('error', (e) => {
      this.taken = e.code === 'EADDRINUSE';
      this.problem = e.code === 'EADDRINUSE'
        ? 'Port ' + this.port + ' of this computer is taken by a program that is not this MCP server set up for the same web IDE ' +
          '(another Claude app set up from another browser, or another program). Ask the user to quit it. (A different port is the ' +
          'web IDE\'s cMcpBridge,webPort preference, then Claude Setup... there again, which gives it to this server too.)'
        : 'This MCP server could not listen for the web IDE on port ' + this.port + ': ' + e.message;
      log(this.problem);
      if (this.taken) {
        this.watch();
      }
    });
    server.listen(this.port, '127.0.0.1', () => log('waiting for the web IDE on ws://127.0.0.1:' + this.port));
  }

  // The server that held the port is gone: this one listens there from now
  // on, and the tab connects to it the next time it tries.
  // Not taken from now on, not only once it listens: until then a call
  // queued behind the one that found the port free was relayed to this
  // server's own port, waited behind itself and failed as busy (and the
  // port's old problem answered the calls after it). Only the first to
  // find the port free listens; the error handler marks it taken again if
  // another program got there first.
  takeOver() {
    if (this.taken) {
      log('the server that held port ' + this.port + ' is gone; this one listens there now');
      this.taken = false;
      this.problem = '';
      this.listen();
    }
  }

  // While another server holds the port, this one looks every few seconds
  // whether anything still listens there, and takes the port once nothing
  // does, so that the web IDE's page finds a server at its next try. Until
  // 0.4.0 the port was taken only by a call that found it free: when
  // Claude's app closed the first of its two servers, the page stayed
  // disconnected until Claude called a tool, and that call failed. It only
  // connects and lets go: nothing is sent to what listens there.
  watch() {
    if (this.watching || !(WEB_WATCH_MS > 0)) {
      return;
    }
    let looking = false;
    this.watching = setInterval(() => {
      if (!this.taken) {
        clearInterval(this.watching);
        this.watching = null;
        return;
      }
      if (looking) {
        return;
      }
      looking = true;
      const socket = net.createConnection({ host: '127.0.0.1', port: this.port });
      socket.setTimeout(CONNECT_TIMEOUT_MS, () => socket.destroy());
      socket.once('connect', () => socket.destroy());
      socket.once('error', (e) => {
        if (e.code === 'ECONNREFUSED') {
          this.takeOver();
        }
      });
      socket.once('close', () => { looking = false; });
    }, WEB_WATCH_MS);
    this.watching.unref();
  }

  // A call another server of this computer relays (see the top of this
  // file): GET /relay-hello?n=<nonce> answers with this server's proof of
  // holding the key; POST /relay takes {request, proof}, where request is
  // the JSON text of {nonce, time, tool, arguments} and proof its HMAC,
  // and answers {response, proof}, response being the JSON text of
  // {reply, note} or {error} and proof its HMAC with the call's nonce
  // (note: the tools note, which the follower's client is the one to be
  // told). POST /relay-cancel takes {request, proof} the same way, request
  // being the JSON text of {nonce, time} of a call relayed before: the
  // client cancelled it, so if it still waits its turn here it is not
  // sent, as a call cancelled on this server is not. A browser page
  // always sends an Origin, so a request with one is refused.
  relay(req, res) {
    const answer = (status, body) => {
      res.writeHead(status, { 'Content-Type': 'application/json' });
      res.end(JSON.stringify(body));
    };
    const host = String(req.headers.host || '');
    if (req.headers.origin !== undefined || !/^(127\.0\.0\.1|localhost):\d+$/.test(host) || this.key.length < 32) {
      log('refused a relayed call from ' + (req.headers.origin || host || 'an unknown program'));
      answer(403, { error: 'refused' });
      return;
    }
    const url = new URL(req.url, 'http://127.0.0.1');
    if (req.method === 'GET' && url.pathname === '/relay-hello') {
      const nonce = url.searchParams.get('n') || '';
      if (!/^[0-9a-f]{64}$/.test(nonce)) {
        answer(400, { error: 'no nonce' });
        return;
      }
      answer(200, { proof: hmac(this.key, 'relay-hello\n' + nonce) });
      return;
    }
    if (req.method !== 'POST' || (url.pathname !== '/relay' && url.pathname !== '/relay-cancel')) {
      answer(404, { error: 'not found' });
      return;
    }
    const chunks = [];
    let size = 0;
    req.on('data', (chunk) => {
      size += chunk.length;
      if (size > RELAY_MAX_REQUEST) {
        // Too long to take: the rest is read and dropped, and the refusal
        // given at its end. Closed on the spot, the connection looked to
        // the server that sent the call like this one ending, and that
        // server took the call to the desktop IDE. Only what goes on and
        // on is cut off.
        chunks.length = 0;
        if (size > 4 * RELAY_MAX_REQUEST) {
          req.destroy();
        }
        return;
      }
      chunks.push(chunk);
    });
    req.on('end', () => {
      if (size > RELAY_MAX_REQUEST) {
        answer(413, { error: 'too long' });
        return;
      }
      let body = null;
      let request = null;
      try {
        body = JSON.parse(Buffer.concat(chunks).toString('utf8'));
        request = JSON.parse(String(body.request));
      } catch (e) {
        answer(400, { error: 'not JSON' });
        return;
      }
      // Written so a time that is not a number is outside the window:
      // Math.abs(NaN) > RELAY_WINDOW_MS is false
      if (url.pathname === '/relay-cancel') {
        if (!sameText(String(body.proof || ''), hmac(this.key, 'relay-cancel\n' + body.request)) ||
            !(Math.abs(Date.now() - Number(request.time)) <= RELAY_WINDOW_MS)) {
          log('refused to cancel a relayed call: the request does not hold this server\'s key');
          answer(403, { error: 'refused' });
          return;
        }
        const ticket = this.relayTickets.get(String(request.nonce));
        if (ticket) {
          ticket.cancelled = true;
        }
        answer(200, { cancelled: !!ticket });
        return;
      }
      if (!sameText(String(body.proof || ''), hmac(this.key, 'relay\n' + body.request)) ||
          !/^[0-9a-f]{64}$/.test(String(request.nonce)) || typeof request.tool !== 'string' ||
          !(Math.abs(Date.now() - Number(request.time)) <= RELAY_WINDOW_MS) || this.relayNonces.has(request.nonce)) {
        log('refused a relayed call: it does not hold this server\'s key, or was sent before');
        answer(403, { error: 'refused' });
        return;
      }
      const now = Date.now();
      for (const [nonce, when] of this.relayNonces) {
        if (now - when > 2 * RELAY_WINDOW_MS) {
          this.relayNonces.delete(nonce);
        }
      }
      this.relayNonces.set(request.nonce, now);
      const ticket = {};
      this.relayTickets.set(request.nonce, ticket);
      const respond = (result) => {
        this.relayTickets.delete(request.nonce);
        const response = JSON.stringify(result);
        answer(200, { response, proof: hmac(this.key, 'relayed\n' + request.nonce + '\n' + response) });
      };
      this.onRelay(request.tool, request.arguments || {}, ticket).then((done) => respond({ reply: done.reply, note: done.note }),
        (e) => respond({ error: e instanceof BridgeError ? e.message : 'The server the call was relayed to failed: ' + e.message }));
    });
  }

  upgrade(req, socket) {
    // Heard from the start, for a connection that is refused too: one
    // reset while its refusal was written ended the whole server until
    // 0.4.0 (an error nobody listened for), with the calls it carried
    socket.on('error', (e) => log('web IDE socket: ' + e.message));
    const origin = String(req.headers.origin || '');
    const key = req.headers['sec-websocket-key'];
    const upgrade = String(req.headers.upgrade || '').toLowerCase();
    // A request target that is no URL (//[, which any page can ask for)
    // has no nonce, and is refused below: reading it ended the server too
    let nonce = '';
    try {
      nonce = new URL(req.url || '/', 'http://127.0.0.1').searchParams.get('n') || '';
    } catch (e) {
      // no nonce
    }
    if (!this.allows(origin) || !key || upgrade !== 'websocket' || !/^[0-9a-f]{32,128}$/.test(nonce)) {
      log('refused a connection from ' + (origin || 'a program that is not a web page'));
      socket.end('HTTP/1.1 403 Forbidden\r\nConnection: close\r\n\r\n');
      return;
    }
    const accept = crypto.createHash('sha1').update(key + '258EAFA5-E914-47DA-95CA-C5AB0DC85B11').digest('base64');
    socket.write('HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n' +
      'Sec-WebSocket-Accept: ' + accept + '\r\n\r\n');
    socket.setNoDelay(true);
    // The tab is the page only once it proves it holds the key: until then
    // its first message is that proof, and it neither takes over from the
    // tab connected now nor hears a request
    const serverNonce = crypto.randomBytes(32).toString('hex');
    const expected = this.proof('page', nonce, serverNonce);
    let proven = false;
    const timer = setTimeout(() => {
      log('a connection did not prove it is the web IDE in time; it is closed');
      this.drop(socket);
    }, WEB_PROOF_TIMEOUT_MS);
    this.frame(socket, 0x1, Buffer.from(JSON.stringify({
      oxtMcpWeb: 1, nonce: serverNonce, proof: this.proof('server', nonce, serverNonce)
    }), 'utf8'));
    const prove = (text) => {
      let message = null;
      try {
        message = JSON.parse(text);
      } catch (e) {
        // not a proof
      }
      const given = Buffer.from(String((message && message.proof) || ''), 'utf8');
      if (given.length !== expected.length || !crypto.timingSafeEqual(given, Buffer.from(expected, 'utf8'))) {
        log('refused a connection from ' + origin + ': it does not hold this server\'s key (set Claude up again from the web IDE)');
        this.drop(socket);
        return;
      }
      proven = true;
      clearTimeout(timer);
      // Said before the tab is taken: a request can only come after it
      this.frame(socket, 0x1, Buffer.from(JSON.stringify({ oxtMcpWeb: 1, connected: true }), 'utf8'));
      if (this.tab) {
        log('a newer web IDE tab takes over');
        const older = this.tab;
        this.tab = null;
        this.onClose();
        this.drop(older);
      }
      this.tab = socket;
      log('the web IDE connected from ' + origin);
    };
    let buffer = Buffer.alloc(0);
    let parts = [];
    let size = 0;
    socket.on('data', (chunk) => {
      buffer = Buffer.concat([buffer, chunk]);
      for (;;) {
        if (buffer.length < 2) {
          return;
        }
        const fin = (buffer[0] & 0x80) !== 0;
        const opcode = buffer[0] & 0x0f;
        const masked = (buffer[1] & 0x80) !== 0;
        let length = buffer[1] & 0x7f;
        let at = 2;
        if (length === 126) {
          if (buffer.length < 4) {
            return;
          }
          length = buffer.readUInt16BE(2);
          at = 4;
        } else if (length === 127) {
          if (buffer.length < 10) {
            return;
          }
          length = Number(buffer.readBigUInt64BE(2));
          at = 10;
        }
        // A browser masks every frame it sends; one too long to read is
        // not one of the IDE's
        if (!masked || size + length > WEB_MAX_MESSAGE) {
          log('the web IDE sent a frame this does not read; the connection is closed');
          this.drop(socket);
          return;
        }
        if (buffer.length < at + 4 + length) {
          return;
        }
        const mask = buffer.subarray(at, at + 4);
        const data = Buffer.from(buffer.subarray(at + 4, at + 4 + length));
        for (let i = 0; i < data.length; i++) {
          data[i] ^= mask[i & 3];
        }
        buffer = buffer.subarray(at + 4 + length);
        if (opcode === 0x8) {
          this.drop(socket);
          return;
        }
        if (opcode === 0x9) {
          this.frame(socket, 0xA, data);
        } else if (opcode === 0x1 || opcode === 0x0) {
          parts.push(data);
          size += data.length;
          if (fin) {
            const text = Buffer.concat(parts).toString('utf8');
            parts = [];
            size = 0;
            if (!proven) {
              prove(text);
            } else if (socket === this.tab) {
              this.onMessage(text);
            }
          }
        }
      }
    });
    const closed = () => {
      clearTimeout(timer);
      if (socket === this.tab) {
        this.tab = null;
        log('the web IDE disconnected');
        this.onClose();
      }
    };
    socket.on('end', () => {
      closed();
      socket.destroy();
    });
    socket.on('close', closed);
  }

  frame(socket, opcode, data) {
    const length = data.length;
    let head;
    if (length < 126) {
      head = Buffer.from([0x80 | opcode, length]);
    } else if (length < 65536) {
      head = Buffer.from([0x80 | opcode, 126, length >> 8, length & 0xff]);
    } else {
      head = Buffer.alloc(10);
      head[0] = 0x80 | opcode;
      head[1] = 127;
      head.writeBigUInt64BE(BigInt(length), 2);
    }
    socket.write(Buffer.concat([head, data]));
  }

  send(text) {
    if (this.tab) {
      this.frame(this.tab, 0x1, Buffer.from(text, 'utf8'));
    }
  }

  // Closes a tab's connection; a closed socket's 'close' tells the bridge
  drop(socket) {
    try {
      this.frame(socket, 0x8, Buffer.alloc(0));
    } catch (e) {
      // already closed
    }
    socket.destroy();
  }
}

// The bridge to the web IDE: the desktop's Bridge, with the tab's
// WebSocket in place of the TCP socket and no file or token
class WebBridge extends Bridge {
  constructor(link) {
    super();
    this.link = link;
    this.notRunning = WEB_NOT_CONNECTED;
    link.onMessage = (text) => {
      if (this.socket) {
        this.onData(text.replace(/\n+$/, '') + '\n');
      }
    };
    link.onClose = () => {
      if (this.socket) {
        this.onClose();
      }
    };
    // A relayed call waits its turn here like this server's own, and the
    // tools note goes with its answer, to the client that asked
    link.onRelay = (tool, args, ticket) => this.call(tool, args, ticket)
      .then((reply) => ({ reply, note: reply && reply.ok ? this.takeToolsNote() : '' }));
  }

  // A call whose turn has come goes to the tab, or, while another server
  // holds the port, to that server (see the top of this file). It waits
  // its turn here first either way, so one the client cancels before then
  // is not sent at all.
  dispatch(tool, args, ticket) {
    if (!this.link.taken) {
      return super.dispatch(tool, args, ticket);
    }
    return this.relay(tool, args, ticket);
  }

  async relay(tool, args, ticket) {
    const port = this.link.port;
    const key = this.link.key;
    const timeout = CALL_TIMEOUT_MS + BUSY_WAIT_MS + 5000;
    // For a request that failed with nothing of the call sent yet
    const retry = (e) => {
      // Nothing listens there now: this server takes the port, and the
      // tab connects to it the next time it tries (WebLink.takeOver)
      if (e.code === 'ECONNREFUSED' || e.code === 'ECONNRESET') {
        this.link.takeOver();
        throw new BridgeError(WEB_NOT_CONNECTED);
      }
      throw new BridgeError(this.link.problem + ' (A call to it failed: ' + e.message + '.)');
    };
    // For the request that carries the call. Until 0.4.0 it was treated as
    // the hello is: when the other server ended while the web IDE was
    // carrying the call out, the client was told that no web IDE is
    // connected, and with the desktop IDE on the same call was carried out
    // there as well. Only a connection refused, or the other server's own
    // refusal, says that the call was not taken.
    const lost = (e) => {
      if (e.status === 413) {
        throw new BridgeError(RELAY_TOO_LONG);
      }
      if (e.code === 'ECONNREFUSED' || e.status !== undefined) {
        return retry(e);
      }
      if (e.code === 'ECONNRESET' || e.code === 'EPIPE') {
        this.link.takeOver();
      }
      throw new BridgeError('The MCP server holding port ' + port + ', which was passing this call to the web IDE, ended or ' +
        'stopped answering before it gave the answer (' + e.message + '). What was asked may or may not have been done: read ' +
        'the stack again before going on.');
    };
    const hello = crypto.randomBytes(32).toString('hex');
    const proven = await relayRequest(port, 'GET', '/relay-hello?n=' + hello, undefined, CONNECT_TIMEOUT_MS).catch(retry);
    if (!sameText(String(proven.proof || ''), hmac(key, 'relay-hello\n' + hello))) {
      log('what listens on port ' + port + ' does not hold the key; nothing was sent to it');
      throw new BridgeError(this.link.problem);
    }
    const nonce = crypto.randomBytes(32).toString('hex');
    if (ticket && ticket.cancelled) {
      throw new BridgeError('Cancelled.');
    }
    // Cancelled once sent: the other server does not send it either if it
    // still waits its turn there
    const cancel = () => {
      const what = JSON.stringify({ nonce, time: Date.now() });
      relayRequest(port, 'POST', '/relay-cancel', { request: what, proof: hmac(key, 'relay-cancel\n' + what) }, CONNECT_TIMEOUT_MS)
        .catch((e) => log('could not cancel a relayed call: ' + e.message));
    };
    if (ticket) {
      ticket.onCancel = cancel;
    }
    const request = JSON.stringify({ nonce, time: Date.now(), tool, arguments: args || {} });
    const answer = await relayRequest(port, 'POST', '/relay', { request, proof: hmac(key, 'relay\n' + request) }, timeout)
      .catch(lost).finally(() => {
        if (ticket) {
          ticket.onCancel = null;
        }
      });
    const response = String(answer.response || '');
    if (!sameText(String(answer.proof || ''), hmac(key, 'relayed\n' + nonce + '\n' + response))) {
      throw new BridgeError('The answer from the server on port ' + port + ' did not carry its proof, so it was not used. What was asked ' +
        'may or may not have been done: read the stack again before going on.');
    }
    const result = JSON.parse(response);
    if (result.error !== undefined) {
      throw new BridgeError(String(result.error));
    }
    if (result.note) {
      this.toolsNote = String(result.note);
    }
    return result.reply;
  }

  // One request beside the call that waits for its answer, on the tab's
  // one connection (there is no second one to ask on): the web IDE takes
  // a second request while a tool of its asks the user or waits (its
  // mcbWebPoll), and answers a status at once. An engine running code that
  // lets nothing else in answers only after that code, to nobody: this
  // waits timeoutMs and no longer. Until 0.4.0 nothing was asked there,
  // and a call of the web IDE's was never answered before it was done.
  aside(request, timeoutMs) {
    if (this.link.taken || !this.socket) {
      return Promise.reject(new Error('no tab here'));
    }
    return new Promise((resolve, reject) => {
      const id = this.idPrefix + 'a' + this.nextId++;
      const timer = setTimeout(() => {
        this.asides.delete(id);
        reject(new Error('timeout'));
      }, timeoutMs);
      this.asides.set(id, (reply) => {
        this.asides.delete(id);
        clearTimeout(timer);
        resolve(reply);
      });
      this.socket.write(JSON.stringify(Object.assign({ id, token: this.token }, untilOf(request, timeoutMs), request)) + '\n');
    });
  }

  // That this server is older than the web IDE is said once while it
  // runs, not each time the page connects again
  differenceNote(ideTools) {
    const note = toolsDifference(ideTools, true);
    if (note.startsWith(OLDER_THAN_WEB_IDE)) {
      if (note === this.saidOlder) {
        return '';
      }
      this.saidOlder = note;
    }
    return note;
  }

  // While another server holds the port, the tab is that server's: what
  // the web IDE waits for cannot be asked from here (unasked)
  statusInfo() {
    if (this.link.taken) {
      return Promise.resolve({ text: '', asking: false, answered: false, busy: false, unasked: true });
    }
    return super.statusInfo();
  }

  // No call goes past the one that waits: stop_paused_script and
  // answer_dialog wait their turn with the web IDE, as before
  canCallAside() {
    return false;
  }

  // The web IDE is not restarted from here
  running() {
    return '';
  }

  connect() {
    if (this.link.problem) {
      return Promise.reject(new BridgeError(this.link.problem));
    }
    if (!this.link.tab) {
      return Promise.reject(new BridgeError(WEB_NOT_CONNECTED));
    }
    const tab = this.link.tab;
    this.token = null;
    this.buffer = '';
    this.socket = {
      write: (line) => {
        if (this.link.tab === tab) {
          this.link.send(line.replace(/\n+$/, ''));
        }
      },
      destroy: () => {
        if (this.link.tab === tab) {
          this.link.drop(tab);
        }
      }
    };
    return Promise.resolve();
  }
}

// Whether this file runs as the server, which it does however it was
// started: under the Node.js built into Claude's desktop app, a server
// that ran only when require.main was this module never read its first
// message (the app gave up on it: "Request timed out"), as when a script
// of its own loads this file. Only a
// program that loads it to read TOOLS sets OXT_MCP_LIBRARY=1.
const SERVES = process.env.OXT_MCP_LIBRARY !== '1';

// The web IDE's server with the desktop IDE behind it: a call goes to the
// web IDE's tab while one is connected (the user chose Connect there),
// and otherwise to the desktop IDE when its bridge is on, so that the one
// server Claude's app runs for the web IDE works with whichever IDE is
// open. A server that found the port taken (WebBridge.relay) asks the one
// holding it first, and takes the desktop IDE when that one has no tab.
// What Claude is told once, when the IDE answering is another than before,
// goes with the tools note.
class DualBridge {
  constructor(web, desktop) {
    this.web = web;
    this.desktop = desktop;
    this.last = web;
    this.said = web;
    this.note = '';
  }

  desktopOn() {
    return this.desktop.running() !== '';
  }

  // Sends a call with one of the two, which its ticket then names: what
  // is asked about that call later (what it waits for, whether a request
  // can go past it) is asked of the one that carries it. Asked of the last
  // one used, a call the desktop IDE had was never answered early by a
  // server that found the port taken: that one tries the web IDE first.
  use(bridge, tool, args, state) {
    this.last = bridge;
    state.carrier = bridge;
    if (this.said !== bridge) {
      this.said = bridge;
      this.note = bridge === this.desktop
        ? 'Note: no web IDE is connected, so this was answered by OXT-Beyond on the desktop, whose bridge is on.'
        : 'Note: this was answered by the web IDE, which is connected now.';
    }
    return bridge.call(tool, args, state);
  }

  call(tool, args, state) {
    const ticket = state || {};
    const link = this.web.link;
    if (!link.tab && !link.taken && this.desktopOn()) {
      return this.use(this.desktop, tool, args, ticket);
    }
    return this.use(this.web, tool, args, ticket).catch((e) => {
      if (!(e instanceof BridgeError) || !e.message.startsWith(WEB_NOT_CONNECTED)) {
        throw e;
      }
      if (this.desktopOn()) {
        // It waits its turn again, with the desktop IDE: left as begun,
        // one that waited too long there was never told that it is busy
        ticket.started = false;
        return this.use(this.desktop, tool, args, ticket);
      }
      throw new BridgeError(e.message + ' (Or, for OXT-Beyond on the desktop: open it and turn its xTalk MCP Bridge on; this ' +
        'server works with it too.)');
    });
  }

  get waiting() {
    return this.web.waiting + this.desktop.waiting;
  }

  // The one that carries the call of this ticket; with none, the last used
  of(ticket) {
    return (ticket && ticket.carrier) || this.last;
  }

  status(ticket) {
    return this.of(ticket).status();
  }

  statusInfo(ticket) {
    return this.of(ticket).statusInfo();
  }

  running() {
    return this.last.running();
  }

  backAgain(token, waitMs) {
    return this.last.backAgain(token, waitMs);
  }

  giveUp(error, ticket) {
    this.of(ticket).giveUp(error);
  }

  takeToolsNote() {
    const notes = [this.last.takeToolsNote(), this.note].filter(Boolean);
    this.note = '';
    return notes.join('\n\n');
  }

  close() {
    this.web.close();
    this.desktop.close();
  }
}

let bridge;
if (WEB) {
  const link = new WebLink(WEB_PORT, WEB_ORIGINS, WEB_KEY);
  const web = new WebBridge(link);
  bridge = process.env.OXT_MCP_WEB_ONLY === '1' ? web : new DualBridge(web, new Bridge());
  if (SERVES) {
    link.listen();
  }
} else {
  bridge = new Bridge();
}
// The state of each tools/call not yet answered, by its request id
const inFlight = new Map();

function textResult(text, isError) {
  return { content: [{ type: 'text', text }], isError: !!isError };
}

// The calls answered before they were done (deferred while the user was
// asked, or cancelled by the client once sent), by number, with what came
// of each once it has: pending_result reads them, once
class PendingCalls {
  constructor() {
    this.calls = new Map();
    this.next = 1;
  }

  // Keeps work's outcome (a promise of an MCP result) under a new number;
  // ticket is the call's, for what it still waits for
  add(tool, work, ticket) {
    const number = this.next++;
    const entry = { number, tool, done: false, result: null, settled: null, ticket: ticket || null };
    entry.settled = work.then((result) => result, (e) => textResult('The call failed: ' + e.message, true))
      .then((result) => {
        entry.done = true;
        entry.result = result;
        entry.ticket = null;
      });
    this.calls.set(number, entry);
    // The oldest that are done go first when too many are kept
    for (const [key, old] of this.calls) {
      if (this.calls.size <= PENDING_KEEP) {
        break;
      }
      if (old.done) {
        this.calls.delete(key);
      }
    }
    return number;
  }

  get(number) {
    if (number === undefined) {
      return this.calls.values().next().value || null;
    }
    return this.calls.get(number) || null;
  }

  take(entry) {
    this.calls.delete(entry.number);
  }
}

const pending = new PendingCalls();
// The results not read yet go with a reload (reloaded): none of them is
// still going on then
if (HOST && HOST.carried) {
  for (const entry of HOST.carried.calls) {
    pending.calls.set(entry.number, entry);
  }
  pending.next = HOST.carried.next;
  HOST.carried = null;
}

// What a call deferred while the user is asked is answered
function deferredText(number, tool, status) {
  return 'Not done yet: OXT-Beyond is asking the user before it carries out ' + tool + ', and they have not answered. The ' +
    'question stays open, and the call goes on as soon as they answer. Ask the user to look for that window in OXT-Beyond ' +
    '(it may be behind others), then call pending_result with request ' + number + ' to get what came of it. Do not send ' +
    'this call again: it would ask, and run, twice.' + (status ? '\n\n' + status : '');
}

// What a call deferred because it takes long is answered
function runningText(number, tool, seconds, status) {
  return 'Not done yet: OXT-Beyond is still carrying out ' + tool + ' (' + seconds + ' seconds so far). It goes on there, and ' +
    'other calls wait until it is done. Call pending_result with request ' + number + ' to wait for what comes of it (again, ' +
    'while it says not done). Do not send this call again: it would run twice.' + (status ? '\n\n' + status : '');
}

// What a call passed to the web IDE by another MCP server is answered
// when it takes long: what the web IDE waits for cannot be asked from here
function unaskedText(number, tool, seconds) {
  return 'Not done yet: the web IDE has not answered ' + tool + ' (' + seconds + ' seconds so far). It may be asking the user ' +
    'before it carries it out (ask them to look at the web IDE), or still be carrying it out. The call goes on there, and ' +
    'other calls wait until it is done. Call pending_result with request ' + number + ' to wait for what comes of it (again, ' +
    'while it says not done). Do not send this call again: it would ask, and run, twice.';
}

// What a call is answered when OXT-Beyond says it is done with it and no
// answer came (see answerLost)
const ANSWER_LOST = 'OXT-Beyond carried the call out, but its answer did not arrive here (the connection it was sent on had ' +
  'gone). What was asked was done: read the stack or list_changes to see what came of it before going on; do not send it again ' +
  'without looking.';

// The calls answered early that still go on, for a call refused as busy:
// "call 3 (run_code)"
function stillRunning() {
  const names = [];
  for (const entry of pending.calls.values()) {
    if (!entry.done) {
      names.push('call ' + entry.number + ' (' + entry.tool + ')');
    }
  }
  return names;
}

// The MCP result of OXT-Beyond's reply to a call
function resultOf(reply) {
  if (!reply.ok) {
    return textResult(reply.error || 'OXT-Beyond refused the request.', true);
  }
  const note = bridge.takeToolsNote();
  const content = [{ type: 'text', text: (reply.text || '') + (note ? '\n\n' + note : '') }];
  if (reply.image) {
    content.push({ type: 'image', data: reply.image, mimeType: reply.imageType || 'image/png' });
  }
  return { content, isError: !!reply.isError };
}

// --- Prompts ----------------------------------------------------------------

// What the user starts from a menu of Claude's app (its slash commands, or
// the + of a chat): each is one short message of theirs, which says what
// they want and names the tools to do it with. What the user gave goes
// where the text names it (${arguments.description}), which is how the
// manifest of a desktop extension writes a prompt: manifest.json lists
// these with the same texts.
const PROMPTS = [
  {
    name: 'fix_last_error',
    title: 'Fix the last error',
    description: 'Finds the last error OXT-Beyond showed, and fixes the script it is in',
    text: 'Fix the last error OXT-Beyond showed me. Read it with ide_context, which gives the error and the script ' +
      'around it. If a script is paused in the debugger, read where with debug_state, then stop it with ' +
      'stop_paused_script. Read the handler with read_script, and look up what you are not sure of with ' +
      'lookup_dictionary. Change only what is wrong, with edit_script, and compile the new code with check_code first. ' +
      'Then tell me what was wrong and what you changed.'
  },
  {
    name: 'explain_selected_script',
    title: 'Explain the selected script',
    description: 'Explains the script open in the Script Editor, or that of the selected object',
    text: 'Explain the script I have open in the Script Editor, or the script of the object I have selected. Find ' +
      'which it is with ide_context, and read it with read_script. Say in plain words what each handler does and when ' +
      'it runs, and point out anything that looks wrong. Change nothing.'
  },
  {
    name: 'review_stack',
    title: 'Review this stack',
    description: 'Reads the stack you are working on, its cards and scripts, and says what to improve',
    text: 'Review the stack I am working on. Call xtalk_guide first. Read its outline with read_stack, look at its ' +
      'cards with look_at_card, and read its scripts with read_script and search_scripts. Compile what looks doubtful ' +
      'with check_code. Then tell me what does not work or may break, what is hard to use, and what you would change, ' +
      'the most important first. Change nothing until I say so.'
  },
  {
    name: 'build_from_description',
    title: 'Build an app from a description',
    description: 'Builds a stack from what you describe, looks at it and tries it',
    arguments: [{ name: 'description', description: 'What to build, in your own words', required: true }],
    text: 'Build this in OXT-Beyond: ${arguments.description}\n\nCall xtalk_guide first, then ' +
      'list_stacks and ide_context to see what I have open. Build a new stack with make_changes, in several batches, ' +
      'unless I am clearly asking for a change to the stack in front. Look at each card with look_at_card, and try the ' +
      'handlers with run_code. Then tell me what you built and how to use it, and offer to save it with save_stack.'
  },
  {
    name: 'import_hypercard_stack',
    title: 'Import a HyperCard stack',
    description: 'Imports a HyperCard stack, or one from a Mac disk image, and says what came in',
    arguments: [{ name: 'path', description: 'The full path of the stack, or of a Mac disk image, on this computer', required: true }],
    text: 'Import the HyperCard stack at ${arguments.path} into OXT-Beyond with import_hypercard. If ' +
      'that file is a disk image, list its stacks first and ask me which one to import. Then read what came in with ' +
      'read_stack and look_at_card, and tell me what was converted, what is missing and what I should check. Do not ' +
      'run its scripts, and do not save it until I say so.'
  }
];

// The message of a prompt, with what the user gave where its text names it
function promptText(prompt, given) {
  return prompt.text.replace(/\$\{arguments\.([A-Za-z_]+)\}/g, (whole, name) => (typeof given[name] === 'string' ? given[name] : ''));
}

// A prompt as prompts/list gives it
function promptListed(prompt) {
  const listing = { name: prompt.name, title: prompt.title, description: prompt.description };
  if (prompt.arguments) {
    listing.arguments = prompt.arguments;
  }
  return listing;
}

// --- What a call's parameters are named -------------------------------------

// Other names for a parameter, by tool: one idea is id in one tool, target
// in another and object in a change, and so with handler and handlers, and
// with entry for the request of pending_result. Each is read as the proper
// name where that one is absent or empty, never in its place, before the
// call goes on. Until 0.4.0 such a name was dropped in silence and the call
// did something else: edit_script with target changed the stack's own script.
// undo_changes has none, and must not get one: no word is read as its
// entry (undoNotGuessed says why, and what such a call is answered).
const ALIASES = {
  read_stack: { target: 'id', object: 'id' },
  read_script: { target: 'id', object: 'id', handlers: 'handler' },
  look_at_card: { target: 'id', object: 'id' },
  edit_script: { target: 'id', object: 'id', handlers: 'handler' },
  run_code: { id: 'target', object: 'target', handler: 'handlers' },
  set_script_from_file: { target: 'id', object: 'id' },
  wait_until: { target: 'id', object: 'id' },
  pending_result: { entry: 'request' }
};
// A name that is another's only when its value can be that one's, as
// OXT-Beyond takes it. Until 0.4.0 such a name was dropped and the call
// carried out all the same: read as the proper name, a value that cannot
// be one would have it refused. So it goes on as it came, and the note
// says which name is near; but not to a tool that would then write to
// another script (scriptNotGuessed). Each of these is asked of the value,
// with the call's arguments, since the others can settle it too.
//
// An id, and the target of run_code, which is one: a whole number from 1
// to the engine's largest id, as a number or as digits. target "this card"
// or object "button 1" is none ("An id is a whole number"), and neither is
// 0, nor a number past the largest: the engine takes card id 0 to be the
// current card, and reads 4294967296 as 0. (The word stack is read apart:
// renamed.)
const ID_MAX = 4294967295;
const AN_ID = (value) => (typeof value === 'number' || (typeof value === 'string' && /^\s*[0-9]+\s*$/.test(value))) &&
  Number.isInteger(Number(value)) && Number(value) >= 1 && Number(value) <= ID_MAX;
// The handler of read_script and edit_script, which is one handler's name:
// one word that begins as a name does. A list of names, a handler's text,
// a number, or a word for all of them or none is not one, and the whole
// script is read as before. Nor is it one beside from_line or to_line,
// which say what part is meant: a handler wins over them in OXT-Beyond,
// and an edit that deletes two lines would delete the handler
const ONE_HANDLER = (value, args) => typeof value === 'string' && /^\s*[\p{L}_][^\s,;"()]*\s*$/u.test(value) &&
  !/^\s*(all|any|every|none|true|false)\s*$/i.test(value) && !AN_ID(args.from_line) && !AN_ID(args.to_line);
// The handlers of run_code, which is the text of whole handlers for a run
// in the sandbox: text with a line that begins one and, after it, the line
// that ends it. A handler's name is not that, and on the user's stack
// OXT-Beyond takes no handlers: read as them, either would stop the run
const WHOLE_HANDLERS = (value, args) => {
  if (typeof value !== 'string' || (typeof args.where === 'string' && args.where.trim().toLowerCase() === 'stack')) {
    return false;
  }
  const begun = new Set();
  return value.split(/[\r\n]+/).some((line) => {
    const begins = /^\s*(?:private\s+)?(?:on|command|function|getprop|setprop|before|after)\s+([^\s(]+)/i.exec(line);
    const ends = /^\s*end\s+([^\s(]+)/i.exec(line);
    if (begins) {
      begun.add(begins[1].toLowerCase());
    }
    return !!ends && begun.has(ends[1].toLowerCase());
  });
};
const ALIAS_WHEN = {
  read_stack: { target: AN_ID, object: AN_ID },
  read_script: { target: AN_ID, object: AN_ID, handlers: ONE_HANDLER },
  look_at_card: { target: AN_ID, object: AN_ID },
  edit_script: { target: AN_ID, object: AN_ID, handlers: ONE_HANDLER },
  run_code: { id: AN_ID, object: AN_ID, handler: WHOLE_HANDLERS },
  set_script_from_file: { target: AN_ID, object: AN_ID },
  wait_until: { target: AN_ID, object: AN_ID },
  // The number of a call, which begins at 1 too
  pending_result: { entry: AN_ID }
};
// And in a change of make_changes that sets or deletes, where an object is
// an id, the word stack, or the ref of an object that a change before it
// makes (properNames). OXT-Beyond refuses a set or a delete with no object,
// and says what an object is. One with id 0 must stay refused: read as the
// object, 0 is the current card
const CHANGE_ALIASES = { id: 'object', target: 'object' };
// The parameters each tool has
const PARAMETERS = new Map(TOOLS.map((tool) => [tool.name, Object.keys(tool.inputSchema.properties || {})]));

function absent(value) {
  return value === undefined || value === null;
}

// No value: absent, or a text with nothing in it, which is what OXT-Beyond
// makes of a parameter that is not there
function none(value) {
  return absent(value) || (typeof value === 'string' && value.trim() === '');
}

function hasOwn(object, key) {
  return Object.prototype.hasOwnProperty.call(object, key);
}

// values with each other name in aliases read as its proper name (where
// when, if it speaks of that name, says its value can be the other's):
// values itself when it has none of them, else a copy
function renamed(values, aliases, when) {
  let out = values;
  for (const alias of Object.keys(aliases)) {
    const proper = aliases[alias];
    if (!hasOwn(out, alias) || absent(out[alias]) || !none(out[proper])) {
      continue;
    }
    // The word stack in place of an id is the stack itself, which is what
    // no id gives (and what such a call got before)
    const itself = (proper === 'id' || proper === 'target') && typeof out[alias] === 'string' &&
      out[alias].trim().toLowerCase() === 'stack';
    if (!itself && when && when[alias] && !when[alias](out[alias], values)) {
      continue;
    }
    if (out === values) {
      out = Object.assign({}, values);
    }
    if (!itself) {
      out[proper] = out[alias];
    }
    delete out[alias];
  }
  return out;
}

// The arguments of a call of the tool name, with the proper names
function properNames(name, args) {
  let out = ALIASES[name] ? renamed(args, ALIASES[name], ALIAS_WHEN[name]) : args;
  if (name === 'make_changes' && Array.isArray(out.changes)) {
    let changes = null;
    // The words that name an object where the batch has got to
    const words = new Set(['stack']);
    const word = (value) => (typeof value === 'string' ? value.trim().toLowerCase() : '');
    const anObject = (value) => AN_ID(value) || words.has(word(value));
    out.changes.forEach((change, index) => {
      if (!change || typeof change !== 'object' || Array.isArray(change)) {
        return;
      }
      const action = word(change.action);
      if (action === 'create' && word(change.ref) !== '') {
        words.add(word(change.ref));
      }
      const proper = action === 'set' || action === 'delete' ? renamed(change, CHANGE_ALIASES, { id: anObject, target: anObject }) : change;
      if (proper !== change) {
        changes = changes || out.changes.slice();
        changes[index] = proper;
      }
    });
    if (changes) {
      out = Object.assign({}, out, { changes });
    }
  }
  return out;
}

// How many letters must be changed, added or taken out to make a of b
function lettersApart(a, b) {
  let row = [];
  for (let j = 0; j <= b.length; j++) {
    row.push(j);
  }
  for (let i = 1; i <= a.length; i++) {
    const next = [i];
    for (let j = 1; j <= b.length; j++) {
      next.push(Math.min(row[j] + 1, next[j - 1] + 1, row[j - 1] + (a[i - 1] === b[j - 1] ? 0 : 1)));
    }
    row = next;
  }
  return row[b.length];
}

// The one of known that given was most likely meant to be, or '' when
// none is near
function nearestName(given, known) {
  const plain = (text) => text.toLowerCase().replace(/[^a-z0-9]/g, '');
  const asked = plain(given);
  let best = '';
  let least = Infinity;
  for (const name of known) {
    const there = plain(name);
    // One inside the other (timeout, timeout_seconds) is near whatever
    // the letters between them
    const apart = asked.length > 2 && (there.includes(asked) || asked.includes(there)) ? 1 : lettersApart(asked, there);
    if (apart < least) {
      best = name;
      least = apart;
    }
  }
  return least <= Math.max(1, Math.floor(asked.length / 2)) ? best : '';
}

function listed(names) {
  return names.length < 2 ? names.join('') : names.slice(0, -1).join(', ') + ' and ' + names[names.length - 1];
}

// What a call's result says of the arguments that are no parameter of
// its tool, or '': the call is made all the same, with them as they came
// (an OXT-Beyond newer than this server may know them)
function unknownNote(name, args) {
  const known = PARAMETERS.get(name) || [];
  // OXT-Beyond reads a name whatever the case of its letters (Stack is
  // stack there), so such a one is used, and is not said to be unknown;
  // this server reads the parameters of its own tools as they are written
  const read = SERVER_TOOLS.has(name) ? (key) => key : (key) => key.toLowerCase();
  const unknown = Object.keys(args).filter((key) => !known.includes(key) && !known.includes(read(key)));
  if (unknown.length === 0) {
    return '';
  }
  const aliases = ALIASES[name] || {};
  const said = unknown.slice(0, 5).map((key) => {
    // Another name of a parameter that was given too is no use beside it
    const near = hasOwn(aliases, key) ? aliases[key] : nearestName(key, known);
    return '"' + key.slice(0, 60).replace(/["\r\n]/g, ' ') + '"' + (unknown.length === 1 ? ' of ' + name : '') + ' (' +
      (near ? 'the nearest is "' + near + '"' : known.length ? 'it takes ' + listed(known) : 'it takes none') + ')';
  });
  if (unknown.length > 5) {
    said.push((unknown.length - 5) + ' more');
  }
  return 'Note: this server knows no parameter ' + said.join(', nor ') + (unknown.length === 1 ? '' : ' of ' + name) +
    '. A parameter that is not known is not used.';
}

// What a call of undo_changes that must not go on is answered, or '' for
// one that may. An undo cannot be done again, so which change is meant is
// never guessed: a call that gives a word the tool does not have, and no
// entry, is not passed on to OXT-Beyond, which would drop the word and
// undo the newest change (as every such call did until 0.4.0; read as
// entry, a number meant for pending_result undid that change and every
// later one on its stack). The answer says that nothing was undone, names
// the word, and says what the tool takes, from its schema. With an entry
// the change is named: the call goes on with the note, as any tool's does.
// No entry is also one that OXT-Beyond reads no number from, and so takes
// the newest for (an empty text, a list).
function undoNotGuessed(args) {
  const known = PARAMETERS.get('undo_changes') || [];
  const unknown = Object.keys(args).filter((key) => !known.includes(key));
  const entry = args.entry;
  const named = typeof entry === 'number' || typeof entry === 'boolean' || (typeof entry === 'string' && entry !== '');
  if (unknown.length === 0 || named) {
    return '';
  }
  const said = unknown.slice(0, 5).map((key) => '"' + key.slice(0, 60).replace(/["\r\n]/g, ' ') + '"');
  if (unknown.length > 5) {
    said.push((unknown.length - 5) + ' more');
  }
  const others = known.filter((key) => key !== 'entry');
  return 'Nothing was undone: undo_changes has no parameter ' + said.join(', nor ') + '. It takes entry, the number of a ' +
    'change as list_changes gives it' + (others.length ? ', and ' + listed(others) : '') + '; with no entry it undoes the ' +
    'newest change still applied. An undo cannot be done again, so this call was not passed on to OXT-Beyond. Send it ' +
    'again with entry, or with no parameter at all to undo the newest.';
}

// What a call of edit_script or set_script_from_file that must not go on is
// answered, or '' for one that may. To both, no id is the stack's own
// script. So a call that names its object as target or object with a value
// that is no id (target "this card", object 0) does not go on without that
// name, as a call that only reads does: what was meant for a button would
// be written into the script of its stack, as it was until 0.4.0. (Asked
// whatever the case of the letters, as OXT-Beyond reads names.)
const WRITES_A_SCRIPT = new Set(['edit_script', 'set_script_from_file']);
function scriptNotGuessed(name, args) {
  if (!WRITES_A_SCRIPT.has(name)) {
    return '';
  }
  const has = (key, names) => names.includes(key.toLowerCase()) && !none(args[key]);
  const keys = Object.keys(args);
  const others = Object.keys(ALIASES[name]).filter((other) => ALIASES[name][other] === 'id');
  const other = keys.find((key) => has(key, others));
  if (!other || keys.some((key) => has(key, ['id']))) {
    return '';
  }
  return 'Nothing was changed: ' + name + ' takes a card or a control by its id, a whole number as read_stack gives it, and the "' +
    other + '" of this call is not one that it can use. With no id it changes the stack\'s own script, so this call was not passed ' +
    'on to OXT-Beyond. Send it again with id, or without "' + other + '" for the stack\'s own script.';
}

// result with note at the end of its text
function withNote(result, note) {
  if (!note || !result || !Array.isArray(result.content)) {
    return result;
  }
  const content = result.content.slice();
  const at = content.findIndex((part) => part && part.type === 'text');
  if (at < 0) {
    content.unshift({ type: 'text', text: note });
  } else {
    content[at] = Object.assign({}, content[at], { text: (content[at].text ? content[at].text + '\n\n' : '') + note });
  }
  return Object.assign({}, result, { content });
}

async function callTool(params, state) {
  const name = params && params.name;
  if (!TOOL_NAMES.has(name)) {
    return textResult('There is no tool named "' + name + '".', true);
  }
  const given = params.arguments && typeof params.arguments === 'object' ? params.arguments : {};
  // What is no list of named values goes on as it came, as it did
  const args = Array.isArray(given) ? given : properNames(name, given);
  const note = Array.isArray(given) ? '' : unknownNote(name, args);
  // An undo that would have to be guessed is not made, and no script is
  // written where the call may mean another
  const guessed = Array.isArray(given) ? '' : name === 'undo_changes' ? undoNotGuessed(args) : scriptNotGuessed(name, args);
  if (guessed) {
    return textResult(guessed, true);
  }
  if (name === 'pending_result') {
    return withNote(await pendingResult(args, state), note);
  }
  let sent = bridge.call(name, args, state);
  if (name === 'restart_ide') {
    // OXT-Beyond answers, then quits: this says whether it came back
    const before = bridge.running();
    sent = sent.then(async (reply) => {
      if (!reply || !reply.ok || reply.isError || before === '') {
        return reply;
      }
      const back = await bridge.backAgain(before, RESTART_WAIT_MS);
      return Object.assign({}, reply, { text: (reply.text || '') + '\n\n' + (back
        ? 'OXT-Beyond is running again, with its bridge on. The stacks that were open are closed: open what you need again.'
        : 'OXT-Beyond is not back with its bridge on after ' + Math.round(RESTART_WAIT_MS / 1000) + ' seconds: it may still be ' +
          'asking the user about a stack not saved, or starting. list_stacks says when it is there.') });
    });
  }
  const work = sent.then(resultOf, (e) => {
    if (e instanceof BridgeError) {
      return textResult(e.message, true);
    }
    throw e;
  }).then((result) => withNote(result, note));
  state.tool = name;
  state.work = work;
  if (!(ANSWER_WAIT_MS > 0)) {
    return work;
  }
  // Answered early while OXT-Beyond asks the user (ANSWER_WAIT_MS), and
  // kept for pending_result: the call itself goes on
  return new Promise((resolve, reject) => {
    let done = false;
    let timer = null;
    work.then((result) => {
      if (!done) {
        done = true;
        clearTimeout(timer);
        resolve(result);
      }
    }, (e) => {
      if (!done) {
        done = true;
        clearTimeout(timer);
        reject(e);
      }
    });
    const began = Date.now();
    let idle = 0;
    const look = () => {
      if (done || state.cancelled) {
        return;
      }
      // Only a call that has gone to OXT-Beyond waits for the user's answer
      // to its question, or for a long run; one waiting its turn here is
      // told it is busy. What it waits for is asked of the IDE that
      // carries it, known only once it has gone (DualBridge.use): the
      // desktop IDE on a connection of its own, the web IDE on its tab's.
      if (!state.started) {
        timer = setTimeout(look, ANSWER_RECHECK_MS);
        return;
      }
      bridge.statusInfo(state).then((info) => {
        if (done || state.cancelled) {
          return;
        }
        if (info.asking) {
          done = true;
          state.deferred = true;
          resolve(textResult(deferredText(pending.add(name, work, state), name, info.text), false));
        } else if (info.unasked) {
          // Passed to the web IDE by another server: asking or running
          done = true;
          state.deferred = true;
          resolve(textResult(unaskedText(pending.add(name, work, state), name, Math.round((Date.now() - began) / 1000)), false));
        } else if (info.busy || !info.answered) {
          // A tool runs there, or its engine lets nothing else in (code
          // that does not wait): the call takes long
          done = true;
          state.deferred = true;
          resolve(textResult(runningText(pending.add(name, work, state), name, Math.round((Date.now() - began) / 1000), info.text), false));
        } else if (++idle >= 2) {
          // OXT-Beyond says, twice, that no tool runs there, and this
          // call has no answer: the answer went to a connection that had
          // gone (untilOf says how), and none will come
          bridge.giveUp(new BridgeError(ANSWER_LOST), state);
        } else {
          timer = setTimeout(look, ANSWER_RECHECK_MS);
        }
      });
    };
    timer = setTimeout(look, ANSWER_WAIT_MS);
  });
}

// A whole number given as a number or as its digits, else undefined:
// OXT-Beyond reads "5" as 5 in every tool of its own, and until 0.4.0
// pending_result with request "2" read no number and gave the oldest
// result, that of another call
function wholeNumber(value) {
  if (typeof value === 'string' && /^\s*[0-9]+\s*$/.test(value)) {
    return Number(value);
  }
  return Number.isInteger(value) ? value : undefined;
}

// pending_result: the outcome of a deferred call, once, waiting for it a
// while when it has none yet. state is that of this pending_result itself:
// one the client cancels stops waiting, and leaves the outcome to be read.
async function pendingResult(args, state) {
  const asked = wholeNumber(args.request);
  const entry = pending.get(asked);
  if (!entry) {
    return textResult(asked === undefined
      ? 'No call is waiting for an answer here, and none has a result not yet read.'
      : 'There is no call ' + asked + ' here: its result was read already, or no call was answered with that number ' +
        '(they are kept only while this MCP server runs).', asked !== undefined);
  }
  let seconds = wholeNumber(args.wait_seconds);
  seconds = seconds === undefined ? PENDING_WAIT_DEFAULT_S : seconds;
  seconds = Math.max(0, Math.min(PENDING_WAIT_MAX_S, seconds));
  if (!entry.done && seconds > 0) {
    let timer;
    await Promise.race([entry.settled, new Promise((resolve) => {
      timer = setTimeout(resolve, seconds * 1000);
      if (state) {
        state.onCancel = resolve;
      }
    })]);
    clearTimeout(timer);
    if (state) {
      state.onCancel = null;
    }
  }
  // The client stopped waiting for this answer (notifications/cancelled),
  // and gets none: the outcome stays here for the next pending_result.
  // Until 0.4.0 it was taken all the same, and so read by nobody.
  if (state && state.cancelled) {
    return textResult('Cancelled.', true);
  }
  if (!entry.done) {
    const info = await bridge.statusInfo(entry.ticket);
    return textResult('Call ' + entry.number + ' (' + entry.tool + ') is not done yet. Call pending_result again to keep ' +
      'waiting; do not send it again.' + (info.text ? '\n\n' + info.text : ''), false);
  }
  pending.take(entry);
  const content = entry.result.content.slice();
  content[0] = { type: 'text', text: 'Call ' + entry.number + ' (' + entry.tool + ') is done. What came of it:\n\n' +
    (content[0] && content[0].text || '') };
  return { content, isError: !!entry.result.isError };
}

// One message to the client, as a line. While more than OUTPUT_HIGH_BYTES
// of them wait to be taken (the client is not reading its answers, or
// slowly), nothing more is read from the client, so that it is not asked
// for more than it takes: until 0.4.0 every answer was kept in memory
// meanwhile (twelve pictures of 8 MB each, 450 MB). Reading goes on when
// the client has taken them, or after OUTPUT_WAIT_MS at the latest, so
// that a client stuck writing its requests is never left stuck for good.
// It is standard input itself that is paused, which the file Claude's app
// started reads for whichever code serves. Calls already read wait too
// (outputTaken): twelve sent at once were all read before the first
// answer was there, and each was sent on, its picture kept with the rest.
// inputPaused: nothing is read from the client. inputHeld: calls wait, from
// then until what it wrote meanwhile has been read too (letCallsGo). holds
// counts how often that began.
// On Windows Node.js writes to a pipe there and then: nothing waits in
// memory, but the whole server stands still until the client has taken the
// message, and what it wrote meanwhile is unread as the write ends. Calls
// wait for that there too: a run that the user had stopped went to
// OXT-Beyond, as its cancellation was read just after it.
let inputPaused = false;
let inputHeld = false;
let holds = 0;
let outputWaiters = [];

function writeMessage(message) {
  const line = JSON.stringify(message) + '\n';
  const began = performance.now();
  process.stdout.write(line);
  if (inputPaused) {
    return;
  }
  if (!(process.stdout.writableLength > OUTPUT_HIGH_BYTES)) {
    if (performance.now() - began >= STOOD_STILL_MS) {
      inputHeld = true;
      holds++;
      letCallsGo();
    }
    return;
  }
  inputPaused = true;
  inputHeld = true;
  holds++;
  process.stdin.pause();
  let timer = null;
  const readOn = () => {
    clearTimeout(timer);
    process.stdout.removeListener('drain', readOn);
    inputPaused = false;
    process.stdin.resume();
    letCallsGo();
  };
  timer = setTimeout(readOn, OUTPUT_WAIT_MS);
  process.stdout.once('drain', readOn);
}

// The calls that waited go on once what the client wrote meanwhile has been
// read, for it may have cancelled one of them there: let go at once, that
// call went to OXT-Beyond before its cancellation was read. How much the
// client wrote is not known, and what its pipe does not hold is still in its
// hands, so they go when nothing more comes for a moment. A client that
// never stops writing is not waited for longer than INPUT_LOOKS moments.
// setImmediate: when the server was busy for the whole of the moment, what
// came is still unread as the timer ends, and is read just after it.
function letCallsGo() {
  const hold = holds;
  const look = (before, looks) => setTimeout(() => setImmediate(() => {
    // Reading was stopped again: they go when that is over
    if (hold !== holds) {
      return;
    }
    const read = process.stdin.bytesRead;
    if (read !== before && looks > 1) {
      look(read, looks - 1);
      return;
    }
    inputHeld = false;
    const waiters = outputWaiters;
    outputWaiters = [];
    waiters.forEach((go) => go());
  }), INPUT_QUIET_MS);
  look(process.stdin.bytesRead, INPUT_LOOKS);
}

// Resolves when the client has taken the answers that waited for it, or
// OUTPUT_WAIT_MS have passed, and what it wrote meanwhile has been read: the
// next call goes to OXT-Beyond then
function outputTaken() {
  return new Promise((resolve) => outputWaiters.push(resolve));
}

// An answer goes to the client as a line of its own, or to out when it is
// one of a batch's (handleBatch)
function respond(id, result, out) {
  (out || writeMessage)({ jsonrpc: '2.0', id, result });
}

function respondError(id, code, message, out) {
  (out || writeMessage)({ jsonrpc: '2.0', id, error: { code, message } });
}

// The MCP version agreed with the client at initialize, kept with what
// outlives a reload; '' before initialize, and after a reload from a
// server.js that did not keep it (0.3.0 and before), where this server
// answers as it did then
let agreedVersion = '';

function mcpVersion() {
  const host = globalThis[HOST_KEY];
  return host && typeof host.protocol === 'string' ? host.protocol : agreedVersion;
}

// Several messages in one line, which MCP 2025-03-26 alone has (the
// versions after it took batches out again): each is handled as a line of
// its own is, and the answers go back as one batch once all are there.
// Notifications get none, so a batch of them gets no line at all.
async function handleBatch(messages) {
  const answers = [];
  const out = (answer) => answers.push(answer);
  await Promise.all(messages.map((message) => handle(message, out).catch((e) => log('error: ' + e.stack))));
  if (answers.length > 0) {
    writeMessage(answers);
  }
}

async function handle(message, out) {
  if (!message || typeof message !== 'object' || Array.isArray(message)) {
    respondError(null, -32600, 'Invalid request', out);
    return;
  }
  const { id, method, params } = message;
  // An answer of the client's (to a request this server never made): it
  // gets none. Until 0.4.0 it was answered "Method not found: undefined",
  // an error for a request the client did not make.
  if (method === undefined && (message.result !== undefined || message.error !== undefined)) {
    return;
  }
  const isRequest = id !== undefined && id !== null;
  if (!isRequest) {
    // A cancelled call is not sent if it has not been yet, and gets no
    // answer; other notifications (initialized...) need nothing
    if (method === 'notifications/cancelled' && params && inFlight.has(params.requestId)) {
      const state = inFlight.get(params.requestId);
      // Said twice, it is done once: the second time kept the same run
      // under another number
      if (state.cancelled) {
        return;
      }
      state.cancelled = true;
      if (typeof state.onCancel === 'function') {
        state.onCancel();
      }
      // Nobody waits for word of it any more. Until 0.4.0 the client was
      // sent progress for the request it had cancelled until the call
      // ended in OXT-Beyond.
      if (state.progress) {
        clearInterval(state.progress);
        state.progress = null;
      }
      // One already sent goes on in OXT-Beyond (a run the user may still
      // allow): what comes of it is kept for pending_result
      if (state.started && state.work && !state.deferred) {
        pending.add(state.tool, state.work, state);
      }
    }
    return;
  }
  // A request that names no method (it has none, or one that is no text)
  // is no request: JSON-RPC's -32600. Until 0.4.0 it was answered -32601,
  // "Method not found: undefined".
  if (typeof method !== 'string') {
    respondError(id, -32600, 'Invalid request: it names no method', out);
    return;
  }
  switch (method) {
    case 'initialize': {
      const asked = params && params.protocolVersion;
      agreedVersion = MCP_VERSIONS.includes(asked) ? asked : MCP_VERSIONS[0];
      if (globalThis[HOST_KEY]) {
        globalThis[HOST_KEY].initialized = true;
        globalThis[HOST_KEY].protocol = agreedVersion;
        // The client is told of prompts here: a server.js loaded in this
        // one's place later may say that they changed (reloaded)
        globalThis[HOST_KEY].prompts = true;
      }
      respond(id, {
        protocolVersion: agreedVersion,
        // The tools and the prompts change when this file is loaded again
        // after an update of OXT-Beyond (reloaded); never for the web
        // IDE's server
        capabilities: { tools: { listChanged: !WEB }, prompts: { listChanged: !WEB } },
        serverInfo: WEB ? { name: 'oxt-beyond-web', title: 'OXT-Beyond (web IDE)', version: SERVER_VERSION }
          : { name: 'oxt-beyond', title: 'OXT-Beyond', version: SERVER_VERSION },
        instructions: INSTRUCTIONS
      }, out);
      return;
    }
    case 'ping':
      respond(id, {}, out);
      return;
    case 'tools/list':
      respond(id, { tools: TOOLS }, out);
      return;
    case 'prompts/list':
      respond(id, { prompts: PROMPTS.map(promptListed) }, out);
      return;
    case 'prompts/get': {
      const asked = params && typeof params.name === 'string' ? params.name : null;
      const prompt = PROMPTS.find((one) => one.name === asked);
      if (!prompt) {
        respondError(id, -32602, asked === null ? 'Invalid params: prompts/get needs the name of a prompt'
          : 'Unknown prompt: ' + asked, out);
        return;
      }
      const given = params.arguments && typeof params.arguments === 'object' ? params.arguments : {};
      const missing = (prompt.arguments || []).find((argument) => argument.required &&
        !(typeof given[argument.name] === 'string' && given[argument.name].trim() !== ''));
      if (missing) {
        respondError(id, -32602, 'Missing required argument: ' + missing.name + ' (' + missing.description + ')', out);
        return;
      }
      respond(id, { description: prompt.description,
        messages: [{ role: 'user', content: { type: 'text', text: promptText(prompt, given) } }] }, out);
      return;
    }
    case 'tools/call': {
      // From MCP 2025-06-18 on, a call that names no tool of this server
      // is an error of the protocol (-32602). For a client of an older
      // version it stays the tool error it was (callTool).
      if (mcpVersion() >= '2025-06-18' && !(params && typeof params.name === 'string' && TOOL_NAMES.has(params.name))) {
        respondError(id, -32602, params && typeof params.name === 'string' ? 'Unknown tool: ' + params.name
          : 'Invalid params: tools/call needs the name of a tool', out);
        return;
      }
      const state = { cancelled: false };
      inFlight.set(id, state);
      // A client that asked for progress (a progressToken) is told, while
      // the call takes long, what OXT-Beyond waits for
      const token = params && params._meta && params._meta.progressToken;
      let ticks = 0;
      state.progress = (token === undefined || token === null) ? null : setInterval(() => {
        bridge.status(state).then((text) => {
          // Not for a call cancelled while its status was asked
          if (text && !state.cancelled && inFlight.get(id) === state) {
            ticks++;
            writeMessage({ jsonrpc: '2.0', method: 'notifications/progress',
              params: { progressToken: token, progress: ticks, message: text } });
          }
        });
      }, STATUS_INTERVAL_MS);
      let result;
      let failure;
      try {
        result = await callTool(params, state);
      } catch (e) {
        failure = e;
      }
      if (state.progress) {
        clearInterval(state.progress);
        state.progress = null;
      }
      inFlight.delete(id);
      if (state.cancelled) {
        return;
      }
      if (failure) {
        respondError(id, -32603, 'Internal error: ' + failure.message, out);
      } else {
        respond(id, result, out);
      }
      return;
    }
    default:
      respondError(id, -32601, 'Method not found: ' + method, out);
  }
}

// One line from the client, for the code serving now
function handleLine(line) {
  if (line.trim() === '') {
    return;
  }
  if (reloaded(line)) {
    return;
  }
  let message;
  try {
    message = JSON.parse(line);
  } catch (e) {
    respondError(null, -32700, 'Parse error');
    return;
  }
  // A batch, for a client of the one MCP version that has them (which
  // says a server must take them); for any other it is the invalid
  // request it was, as an empty one always is
  if (Array.isArray(message) && message.length > 0 && mcpVersion() === '2025-03-26') {
    handleBatch(message).catch((e) => log('error: ' + e.stack));
    return;
  }
  handle(message).catch((e) => log('error: ' + e.stack));
}

// True while no call is going on here, in OXT-Beyond or kept for
// pending_result
function idle() {
  if (inFlight.size > 0 || bridge.waiting > 0) {
    return false;
  }
  for (const entry of pending.calls.values()) {
    if (!entry.done) {
      return false;
    }
  }
  return true;
}

// Loads the server.js that should serve now in this one's place, when it
// is another file or this one changed since it was loaded (see the top of
// this file), and hands it the line; true when it did. Looked at before a
// line is handled, at most every RELOAD_CHECK_MS, and only while no call
// is going on.
function reloaded(line) {
  const host = globalThis[HOST_KEY];
  if (!host || WEB) {
    return false;
  }
  const now = Date.now();
  if (now - host.checked < RELOAD_CHECK_MS) {
    return false;
  }
  host.checked = now;
  // OXT-Beyond's own; with no note of it (never written, or being
  // written now), the file serving now while it is there, else the one
  // Claude's app started
  const target = installedServer() || (fileSignature(LOADED.file) !== null ? LOADED.file : host.entry);
  const signature = fileSignature(target);
  if (signature === null || (sameFile(target, LOADED.file) && signature === LOADED.signature)) {
    return false;
  }
  // One that could not be loaded is not tried again as it is
  if (host.failed === target + '\n' + signature || !idle()) {
    return false;
  }
  if (!canTakeOver(target)) {
    // An older server.js, or one an installer is still writing
    host.failed = target + '\n' + signature;
    log('not loading ' + target + ': it is not a whole server.js that can be loaded in this one\'s place');
    return false;
  }
  const before = host.current;
  host.carried = { calls: [...pending.calls.values()], next: pending.next };
  try {
    forget(target);
    require(target);
    if (host.current === before) {
      throw new Error('it did not take over');
    }
  } catch (e) {
    host.carried = null;
    host.current = before;
    host.failed = target + '\n' + signature;
    log('could not load ' + target + ' (' + e.message + '); still serving with ' + LOADED.file);
    return false;
  }
  log('now serving with ' + target + (sameFile(target, LOADED.file) ? ', changed since it was loaded' : ''));
  bridge.close();
  if (host.initialized) {
    writeMessage({ jsonrpc: '2.0', method: 'notifications/tools/list_changed' });
    // And the prompts, when the file loaded lists others (or is from
    // before 0.4.0 and has none), for a client that was told there are
    // prompts
    if (host.prompts && host.current.prompts !== before.prompts) {
      writeMessage({ jsonrpc: '2.0', method: 'notifications/prompts/list_changed' });
    }
  }
  host.current.handleLine(line);
  return true;
}

// Takes a file out of the modules Node keeps, so that loading it runs it
// again (by its real path too: Windows names a file in more than one way)
function forget(file) {
  for (const key of Object.keys(require.cache)) {
    if (sameFile(key, file) || sameFile(realPath(key), file)) {
      delete require.cache[key];
    }
  }
}

// What the host calls of the code serving now
function serving() {
  return { handleLine, close: () => bridge.close(), file: LOADED.file, prompts: JSON.stringify(PROMPTS.map(promptListed)) };
}

// Starts serving: in the file Claude's app started, with OXT-Beyond's own
// server.js when that is another file, and reading standard input for
// whichever code serves; in a file loaded by that one, by taking its place
function main() {
  if (HOST) {
    HOST.current = serving();
    return;
  }
  const other = installedServer();
  if (other && !sameFile(other, LOADED.file) && !canTakeOver(other)) {
    // OXT-Beyond's own is an older server.js, which reads standard input
    // itself: it serves alone
    log('serving with ' + other + ', the server of the OXT-Beyond installed');
    require(other);
    return;
  }
  const host = { entry: LOADED.file, current: serving(), checked: Date.now(), failed: '', carried: null, initialized: false };
  globalThis[HOST_KEY] = host;
  if (other && !sameFile(other, LOADED.file)) {
    try {
      require(other);
      log('serving with ' + other + ', the server of the OXT-Beyond installed');
    } catch (e) {
      host.current = serving();
      host.failed = other + '\n' + fileSignature(other);
      log('could not load ' + other + ' (' + e.message + '); serving with ' + LOADED.file);
    }
  }
  const input = readline.createInterface({ input: process.stdin, crlfDelay: Infinity });
  input.on('line', (line) => host.current.handleLine(line));
  input.on('close', () => {
    host.current.close();
    process.exit(0);
  });
}

if (SERVES) {
  main();
}

module.exports = { TOOLS, PROMPTS, MCP_VERSIONS, BRIDGE_PROTOCOL, SERVER_VERSION };
// end of server.js
