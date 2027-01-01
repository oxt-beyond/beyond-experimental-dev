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

"""The engine's source files for the codebase map (build_map.py): what each is
about, the systems that compile it, the layer it stands in, which others it
needs and by which functions, and where a layer asks a higher one.

What a file needs of the others comes from a build, not from the text: the
JSON of "engine_links.py report --json" (tools/ci/engine_links.py), which the
Linux build uploads as the artifact "engine-links". Without it the map has the
files, but neither layers nor links.

The layers are worked out, not listed. Each is named by one file (LAYERS), and
a file stands in the layer of the highest of these files that it needs, by way
of others too: button.cpp needs image.cpp and no card.cpp but the group that it
is in, so it stands where that group does. If two of the named files come to
need each other again, their layers are one layer on the page, with both names.

  python3 tools/codebase-map/engine_layers.py engine-links.json [FILE ...]

prints the layers that a build has, from the top down, and where each FILE
(button.cpp) stands.
"""

import argparse
import collections
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(REPO, 'tools', 'ci'))
import engine_links  # noqa: E402

# ---------------------------------------------------------------------------
# What a file is about, by its name. The first rule that fits is taken. These
# say where to look for something; what needs what is measured (below).

SUBJECTS = [
    # id, title, rule
    ('platform-win', 'Windows', r'^(w32|dskw32|sysw32|native-layer-win32|windows-theme)'),
    ('platform-mac', 'macOS', r'^(mac|osx|dskmac|sysosx|syscf|cgimage|tilecachecg|coretext|desktop|platform)|\.mm$'),
    ('platform-linux', 'Linux', r'^(lnx|dsklnx|syslnx|linux-theme|native-layer-x11)'),
    ('platform-mobile', 'Android and iOS', r'^(mbl|native-layer-android|java|respring)'),
    ('platform-web', 'Web', r'^em-'),
    ('server', 'Server', r'^(srv|mode_server|native-layer-srv)'),
    ('modes', 'Kinds of engine and start',
     r'^(mode_|dskmain|main\.|dummystartup|startup|system-start|system-scripts|internal|license|securemode|enginekind|ide\.|globals|engine-host)'),
    ('deploy', 'Standalone builder', r'^(deploy|bsdiff|capsule|minizip)'),
    ('stackfile', 'Stack files', r'^(stackfile|objectstream|pickle|dump_stack|stacksecurity|stackcache|hc)'),
    ('interpreter', 'Script language',
     r'^(handler|hndlrlst|express|operator|variable|scriptpt|keywords|lextable|statemnt|literal|param\.|oxterror|callstack|syntaxfactory'
     r'|script(result|contexts|debugger|object|calls)|debug|uncaughterror|engine-(settings|stop)|language-host|newobj|parentscript'
     r'|randomnumbers|regex|patternmatcher|date|array-legacy|numbertext|actions|fiber|urlencoding|nativechars|diagnostics'
     r'|exec\.|exec-(array|datetime|keywords|logic|math|strings|filters|scripting|debugging|property)[.-])'),
    ('commands', 'Commands and functions', r'^(exec-|cmds|funcs|chunk|property|props\.|saveprops|ask|answer|thereis)'),
    ('events', 'Events and messages',
     r'^(dispatch|eventqueue|eventdispatch|messagepath|pendingmessages|mainloop|runloopactions|notif|clock|alarm|async|hooks|lockmessages|usersignals'
     r'|inputstate|focused|clickcounter|menu(keys|state|parse)|toolstate|choosetool|currentdispatcher|combiners)'),
    ('lcb-bridge', 'Widgets, xTalk Builder and externals',
     r'^(module-|widget|currentwidget|legacy_spec|foundation-legacy|jsobject|external|library-load|dummy\.)'),
    ('clipboard', 'Clipboard, drag and drop', r'^(clipboard|raw-clipboard|systemclipboards|dragdrop)'),
    ('text-fields', 'Fields, text and fonts',
     r'^(field|paragra|block|text|styledtext|rtf|segment|line\.|font|customfont|freetype|skiatypeface|unicode|loadedfonts|flst|cdata)'),
    ('sound', 'Sound and players', r'^(aclip|vclip|clipsound|player|quicktime)'),
    ('graphics', 'Drawing and pictures',
     r'^(context|graphics|metacontext|redraw|tilecache|surface|stack-surface|region|path|pattern|gradient|bitmapeffect|color|rgb|facecolors'
     r'|image_rep|imagebitmap|imageloader|i(bmp|con|draw|file|gif|import|jpg|png|quant|rle|transform|util)|glcontext|resolution|visual|dropper'
     r'|eps|cpalette|magnify)'),
    ('screen', 'Screen, windows and themes',
     r'^(uidc|screen|currentscreen|cursors|tooltip|areachoice|oxttheme|theme-|choosetheme|native-layer|interface-settings|layers|openstackwindows)'),
    ('objects', 'Stacks, cards and controls',
     r'^(object|button|card|control|stack|group|graphic|image|scrol|sel(lst|ected)|undolst|edittool|objptr|templateobjects|currentstacks'
     r'|closedstacks|deletedobjects|recentcards|attachedmenu|dskstack)'),
    ('network', 'Sockets and security', r'^(socket|opensslsocket|oxtssl|network-settings|md5|sha|uuid|oxtmessagedigest)'),
    ('os-services', 'Files, programs and the system',
     r'^(sys|dskspec|dskunx|oxtio|filepath|files-settings|process|util|oxtutility|oxtstring|dllst|osspec)'),
    ('printing', 'Printing', r'^(printer|customprinter)'),
]
SUBJECTS = [(i, title, re.compile(rule)) for i, title, rule in SUBJECTS]
OTHER = 'misc'


def subject(name):
    for i, _, rule in SUBJECTS:
        if rule.search(name):
            return i
    return OTHER


# ---------------------------------------------------------------------------
# The layers, from the bottom up.

LANGUAGE = 'exec.cpp'
SERVICES = 'services'
COMMANDS = 'commands'
LAYERS = [
    # the file that names it, title, what stands there
    (LANGUAGE, 'Script language',
     'Turns the text of a script into a result: words, expressions, statements, handlers and variables, with the values, '
     'dates, numbers and patterns they work on. With it stands what it needs itself, such as errors and settings. '
     'It knows no object: an object is only something that has a script.'),
    (SERVICES, 'Services',
     'What the engine does without knowing what a button is: files, programs, sockets, sound, clocks and events, the screen, '
     'fonts, colors, drawing, the pixels and files of pictures, and small files that each keep one thing the engine has to '
     'remember, such as which stack is the defaultStack.'),
    ('object.cpp', 'What all objects derive from',
     'OXTObject: names and ids, properties, scripts and messages, and how an object is written into a stack file.'),
    ('control.cpp', 'What all controls share',
     'OXTControl: where a control is, how it is moved, resized and drawn, and its scrollbars.'),
    ('field.cpp', 'Fields and their text',
     'Fields, paragraphs, lines and blocks: layout, painting, selecting and typing, styled text, HTML and RTF, and the clipboard.'),
    ('image.cpp', 'Images, graphics, players, clips',
     'Images with their paint tools, graphics, players, audio clips and video clips, and choosing a tool.'),
    ('card.cpp', 'Groups, buttons, cards',
     'Buttons and their menus, groups, cards with what is on them, and the objects that the pointer tool has selected.'),
    ('stack.cpp', 'Stacks and their windows',
     'Stacks, their windows on the screen, going from card to card, redrawing, and tooltips.'),
    ('widget.cpp', 'Widgets', 'Controls that are written in xTalk Builder, as objects of a card.'),
    ('dispatch.cpp', 'The dispatcher',
     'OXTDispatch, the root that all open stacks belong to: it passes on to a stack what happens to its window, and is the last '
     'place a message comes to.'),
    ('stackfile.cpp', 'Stack files',
     'Reads and writes whole stack files, with what this kind of engine (standalone, IDE, installer or server) does at its start.'),
    ('chunk.cpp', 'Chunks',
     'Finds what a script names, such as word 2 of field 1 of card 3, and the commands and functions that act on what is found.'),
    (COMMANDS, 'Commands, events and start',
     'The other statements and functions of the script language, the queue of events, the interface for externals, printing, '
     'and the start of the engine. It may use everything below.'),
]
# What needs one of these two stands above all objects (engine_links.py, TOP)
TOP = ('dispatch.cpp', 'chunk.cpp')


def closure(uses, name):
    """A file with all that it needs, by way of others too."""
    seen, todo = {name}, [name]
    while todo:
        for other in uses[todo.pop()]:
            if other not in seen:
                seen.add(other)
                todo.append(other)
    return seen


def layers(uses, said=print):
    """What stands where: [{title, what, files, anchor}] from the bottom up,
    and {file: how many files it takes with it}. uses is {file: {other: names}}."""
    needs = dict((name, closure(uses, name)) for name in uses)
    named = [a for a, _, _ in LAYERS if a not in (LANGUAGE, SERVICES, COMMANDS)]
    for name in [LANGUAGE] + named:
        if name not in uses:
            said('engine layers: %s is not in the build; its layer is left out (LAYERS in engine_layers.py)' % name)
    named = [name for name in named if name in uses]

    # Two named files of which the lower one needs the higher one are in one
    # layer, with those between them
    first = list(range(len(named)))
    for low, name in enumerate(named):
        for high in range(low + 1, len(named)):
            if named[high] in needs[name]:
                for between in range(low, high + 1):
                    first[between] = min(first[between], first[low])
    joined = [name for at, name in enumerate(named) if first[at] != at]
    if joined:
        said('engine layers: these no longer stand above what is named before them: %s' % ', '.join(joined))

    # The chunks and what needs each other with them, apart from what stands on them
    with_chunks = set(name for name in uses if named and named[-1] == 'chunk.cpp'
                      and 'chunk.cpp' in needs[name] and name in needs['chunk.cpp'])
    place = {}
    language = needs.get(LANGUAGE, set())
    for name in uses:
        at = [i for i, anchor in enumerate(named) if anchor in needs[name]]
        if not at:
            place[name] = LANGUAGE if name in language else SERVICES
        elif named[at[-1]] == 'chunk.cpp' and name not in with_chunks:
            place[name] = COMMANDS
        else:
            place[name] = named[first[at[-1]]]

    found = []
    for anchor, title, what in LAYERS:
        members = sorted(name for name in uses if place[name] == anchor)
        if anchor in joined:
            found[-1]['title'] += ' + ' + title[0].lower() + title[1:]
            found[-1]['what'] += ' ' + what
        elif members:
            found.append(dict(anchor=anchor if anchor in uses else '', title=title, what=what, files=members))
    return found, dict((name, len(needs[name])) for name in uses)


def without_arguments(name):
    """OXTStack::close of OXTStack::close(), and of a class's table of virtual
    functions, the class."""
    name = re.sub(r'^(vtable|typeinfo( name)?|VTT|guard variable) for ', '', name)
    depth, out = 0, []
    for at, c in enumerate(name):
        if c == '(' and not name.startswith('(anonymous namespace)', at) and depth == 0 and not name[:at].endswith('operator'):
            break
        depth += (c == '<') - (c == '>' and name[at - 1:at] != '-')
        out.append(c)
    return ''.join(out).strip() or name


# ---------------------------------------------------------------------------
# What a file says of itself, and the interfaces

def own_words(text, most=330):
    """The first comment of a header, if it is a sentence about the file: many
    of the engine's headers begin with one. '' for the others."""
    lines, at = text.split('\n'), 0
    while at < len(lines):
        line = lines[at].strip()
        if line.startswith('/*'):  # the licence, and who has changed the file
            while at < len(lines) and '*/' not in lines[at]:
                at += 1
            at += 1
            continue
        if line.startswith('//') and not re.match(r'^/{3,}|^//\s*$', line):
            break
        if line and not line.startswith(('#', '//')) and not re.match(r'^(class|struct|enum class|enum)\s+[\w:]+( : \w+)?;$', line):
            return ''
        at += 1
    said = []
    while at < len(lines) and re.match(r'^\s*//(?!/)\s*\S', lines[at]):
        said.append(lines[at].strip().lstrip('/').strip())
        at += 1
    said = re.sub(r'^OXT-Beyond: ', '', ' '.join(said))
    said = said[:1].upper() + said[1:]
    if not re.match(r'^[A-Z"].*[a-z]\w* .*[.:)]( |$)', said) or re.match(r'^(Private |INTERNAL|TODO|[A-Z]{2}-\d{4}|(?:MC|OXT)\w+,)', said):
        return ''
    return sentences(said, most)


def sentences(text, most):
    """As many whole sentences of a text as there is room for, at least one."""
    parts = re.split(r'(?<=[.:)])\s+(?=[A-Z("])', text)
    out = parts[0]
    for part in parts[1:]:
        if len(out) + 1 + len(part) > most:
            break
        out += ' ' + part
    if out.endswith(':'):  # a list follows, which is not here
        shorter = re.split(r'(?<=[.)])\s+(?=[A-Z("])', out)[:-1]
        out = ' '.join(shorter) or out[:-1] + '.'
    return out if re.search(r'[.)?!]$', out) else out + '.'


CLASS = re.compile(r'^(?P<said>(?:[ \t]*//(?!/)[^\n]*\n)*)(?:class|struct)\s+(?P<name>\w+)\s*(?::\s*public\s+(?P<base>\w+)\s*)?\{(?P<body>.*?)^\};',
                   re.M | re.S)


# What the page says in columns of its own
OWN = re.compile(r"\s*The engine's own (?:is|are) in [\w.-]+, and a test can have (?:another|others)\.")


def interfaces(sources, tests):
    """The small interfaces by which a file asks something of a layer above it:
    a class with nothing but questions, and a function that says who answers.
    sources and tests are {file name: text}."""
    found = []
    headers = sorted(name for name in sources if name.endswith('.h'))
    for header in headers:
        text = sources[header]
        for at in CLASS.finditer(text):
            name, body = at.group('name'), at.group('body')
            if not re.search(r'(Host|Popups|Factory)$', name):
                continue
            questions = re.findall(r'^\s*virtual\s[^;{]*?(\w+)\s*\([^;{]*\)\s*(?:const\s*)?=\s*0\s*;', body, re.M)
            questions += re.findall(r'^\s*[\w ]+\(\*(\w+)\)\(', body, re.M)
            if not questions:
                continue
            given = re.search(r'^void\s+(\w*Set\w+)\s*\(\s*(?:const\s+)?%s\s*\*' % name, text, re.M)
            answers = re.compile(r':\s*public\s+%s\b|\bconst\s+%s\s+\w+\s*=' % (name, name))
            # Its own comment, or the header's where that one says only who answers
            said = OWN.sub('', ' '.join(line.strip().lstrip('/').strip() for line in at.group('said').splitlines()))
            words = OWN.sub('', own_words(text, 600))
            if words and not re.match(r'What |The engine|The compiler|Sockets', said):
                said = words
            answered = sorted(f for f in sources if not f.endswith('.h') and answers.search(sources[f]))
            asks = [f for f in sources if given and not f.endswith('.h')
                    and re.search(r'^void\s+%s\s*\(' % given.group(1), sources[f], re.M)]
            if not asks:
                asks = [f for f in sources if '"%s"' % header in sources[f] and not f.endswith('.h') and f not in answered]
            found.append(dict(name=name, header=header, base=at.group('base') or '', said=sentences(said, 330) if said else '',
                              questions=questions, asks=sorted(asks), answers=answered,
                              tests=sorted(t for t in tests if answers.search(tests[t]))))
    # One that says more than another answers for that one too
    for more in found:
        for less in found:
            if more['base'] == less['name'] and not less['answers']:
                less['answers'] = more['answers']
                less['asks'] = [f for f in less['asks'] if f not in more['answers']]
    return found


def tests_of(name, tests):
    """The C++ tests that include a file's header, or that are named for it."""
    stem = name.rsplit('.', 1)[0]
    include = '"%s.h"' % stem
    like = 'test_' + stem.replace('-', '_') + '.'
    return sorted(t for t in tests if t.startswith(like) or include in tests[t])


# ---------------------------------------------------------------------------

SYSTEMS = (('windows', 'Windows'), ('mac', 'macOS'), ('linux', 'Linux'), ('android', 'Android'), ('web', 'Web'))


def compiled_for(root):
    """{file: (systems, whether the server has it)}, from gyp by way of
    engine_map.py. {} where gyp cannot be asked (on Windows)."""
    sys.path.insert(0, os.path.join(REPO, 'tools', 'ci', 'tests'))
    try:
        import engine_map
    finally:
        sys.path.pop(0)
    if not engine_map.UNIX:
        return {}
    known = {}
    for name, entry in engine_map.make(root)['files'].items():
        if name.startswith('src/'):
            known[name[4:]] = [i for i, (system, _) in enumerate(SYSTEMS) if system in entry['platforms']]
    return known


def read_folder(folder, endings):
    texts = {}
    for name in sorted(os.listdir(folder)):
        if name.endswith(endings):
            with open(os.path.join(folder, name), encoding='utf-8', errors='replace') as f:
                texts[name] = f.read()
    return texts


def analyse(root, texts, includes, reach, links=None, commit='', said=print):
    """All of it for the page. texts and includes are those of engine/src, by
    file name; reach is how many sources see a header; links the JSON of
    engine_links.py, as a path."""
    tests = read_folder(os.path.join(root, 'engine', 'test'), ('.cpp', '.mm', '.h'))
    try:
        systems = compiled_for(root)
    except Exception as e:  # the page says less then, but there is one
        said('engine files: which system compiles which is not known: %s' % e)
        systems = {}
    names = sorted(texts)
    number = dict((name, i) for i, name in enumerate(names))
    subjects = [s[0] for s in SUBJECTS] + [OTHER]
    files = []
    for name in names:
        stem = name.rsplit('.', 1)[0]
        words = own_words(texts.get(stem + '.h', ''))
        files.append(dict(n=name, l=texts[name].count('\n'), s=subjects.index(subject(name)),
                          p=systems.get(name, []), d=words, t=tests_of(name, tests),
                          i=sorted(number[h] for h in includes[name] if h in number)))
        if name.endswith('.h'):
            files[-1]['r'] = reach[name]
    data = dict(files=files, subjects=[dict(id=i, title=t) for i, t, _ in SUBJECTS] + [dict(id=OTHER, title='Other')],
                systems=[title for _, title in SYSTEMS], hosts=interfaces(texts, tests), layers=[], links=[], commit=commit)
    if not links:
        return data

    with open(links, encoding='utf-8') as f:
        measured = json.load(f)['uses']
    uses = dict((name[4:], dict((o[4:], s) for o, s in others.items())) for name, others in measured.items())
    gone = sorted(set(uses) - set(names))
    if gone:
        # The build is older than this source: what is gone needs nothing now
        said('engine links: the build has these, and this source does not: %s' % ', '.join(gone))
        uses = dict((n, dict((o, s) for o, s in others.items() if o in number)) for n, others in uses.items() if n in number)
    stand, takes = layers(uses, said)
    readable = engine_links.readable(set(s for others in uses.values() for used in others.values() for s in used))
    short = dict((s, without_arguments(readable[s])) for s in readable)
    symbols = sorted(set(short.values()))
    at = dict((s, i) for i, s in enumerate(symbols))
    where, between = {}, collections.defaultdict(set)
    for i, layer in enumerate(stand):
        for name in layer['files']:
            where[name] = i
            files[number[name]].update(y=i, k=takes[name])
    edges = []
    for name in sorted(uses):
        for other in sorted(uses[name]):
            edges.append([number[name], number[other], sorted(set(at[short[s]] for s in uses[name][other]))])
            if where[name] != where[other]:
                between[(where[name], where[other])] |= set(uses[name][other])
    for group in engine_links.knots(uses):
        if len(group) > 1:
            data.setdefault('groups', []).append([number[name] for name in group])
    above = [name for name in uses if any(top in closure(uses, name) for top in TOP if top in uses)]
    data.update(
        layers=[dict(title=y['title'], what=y['what'], files=[number[n] for n in y['files']],
                     anchor=number.get(y['anchor']), takes=max(takes[n] for n in ([y['anchor']] if y['anchor'] else y['files'])))
                for y in stand],
        between=[[a, b, len(s)] for (a, b), s in sorted(between.items())],
        links=edges, symbols=symbols, measured=len(uses), free=len(uses) - len(above),
        unmeasured=sorted(n for n in names if not n.endswith('.h') and n not in uses
                          and systems.get(n) and 2 in systems[n]))
    return data


def main(argv=None):
    ap = argparse.ArgumentParser(description='The layers of the engine, from the top down.')
    ap.add_argument('links', help='the JSON of "engine_links.py report --json"')
    ap.add_argument('file', nargs='*', help='a source file of the engine, such as button.cpp')
    args = ap.parse_args(argv)
    with open(args.links, encoding='utf-8') as f:
        measured = json.load(f)['uses']
    uses = dict((os.path.basename(name), set(os.path.basename(o) for o in others)) for name, others in measured.items())
    stand, takes = layers(uses)
    print('%d files in %d layers' % (len(uses), len(stand)))
    for number, layer in reversed(list(enumerate(stand, 1))):
        print('%3d  %4d files  %s' % (number, len(layer['files']), layer['title']))
    wrong = [name for name in args.file if name not in uses]
    for name in args.file:
        if name in uses:
            print('%s: %s; it needs %d other files, by way of others too' % (
                name, next(y['title'] for y in stand if name in y['files']), takes[name] - 1))
    for name in wrong:
        print('%s is not in this build' % name)
    return 1 if wrong else 0


if __name__ == '__main__':
    sys.exit(main())
