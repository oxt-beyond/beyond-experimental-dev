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

"""Check that the binary IDE stacks carry the script patches of
tools/oxt/ide-stack-patches.

  python tools/ci/check_ide_stacks.py [--repo DIR]

Binary stacks (ide/**/*.livecode) are changed only by
tools/oxt/ide-stack-patch.livecodescript, which needs a LiveCode engine. This
check needs none: a stack file of format 7.0 or later stores each script as
one UTF-8 string, with LF line ends, so an applied patch can be seen in the
file's bytes. For every script patch it checks that the replacement text
occurs exactly once in the stack file and the replaced text does not occur
(when patches of several objects with the same script write the same text,
as the two copies of a script editor pane do, it occurs once for each; when
a patch changes the script of a copy that a clone patch makes, the copy's
source keeps the replaced text, once for each such patch). A script patch
file with several replace:/with: pairs (the strict-compilation fixes of a
stack, strict-*.txt) is checked pair by pair, each as a patch of its own.
A later patch (by file name, or further down in the file) may change the
text that an earlier one wrote: the later patches of the stack file are
then taken back, the last first, in a copy of its bytes, and the earlier
patch is applied when it finds itself so there.

Property patches (a colour or another property of an object) cannot be
seen this way: a stack file stores properties in a binary form that no
tool here decodes. This check only reads them (each names an existing
stack file and has object:, property:, from: and to:);
the Linux build checks that they are applied, with the engine of the
build (tools/oxt/ide-stack-patch.sh --check).

Image patches (an image's data replaced with a PNG file of the repository)
are checked here too: a stack file stores an image's PNG data unchanged,
so an applied patch shows as the PNG file's bytes in the stack file.

Clone patches (a copy of a control, with its own name, unique id and some
properties) are checked in part: the copy's name and its unique id (a
custom property) are strings, which the stack file stores as they are, so
each must be in its bytes; the engine check above says the rest.

It also checks what the patches are for, so that a stack saved from the IDE
cannot bring the old code back unnoticed:
  - the dataView behaviour in Toolset/palettes/revCore.8.livecode paints row
    backgrounds with _GetEffectiveColor("row color") and
    _GetEffectiveColor("alternate row color") (the colours each list sets
    from oxtIDEColor), and _HiliteControl sets no literal grey.

Exit status 1 when a check fails. Under GitHub Actions failures become
error annotations. Needs Python 3.8 or later, standard library only.
"""

import argparse
import os
import re
import sys

PATCH_DIR = os.path.join('tools', 'oxt', 'ide-stack-patches')
REVCORE = os.path.join('ide', 'Toolset', 'palettes', 'revCore.8.livecode')


# What a clone patch leaves to the clone command and the stack
CLONE_UNSET = ('name', 'shortname', 'id', 'altid', 'layer', 'number', 'owner')


def script_pair(path, fields, sections):
    """(object, old text, new text) of one replace:/with: pair, as bytes."""
    if not fields.get('file') or not fields.get('object') or not sections['old'] or not sections['new']:
        raise ValueError('%s: needs file:, object:, replace: and with:' % path)
    # As in the patch tool, each text ends with the line end of its last line
    old = '\n'.join(sections['old']) + '\n'
    new = '\n'.join(sections['new']) + '\n'
    if old in new:
        # An applied patch is recognised by the replaced text being gone
        raise ValueError('%s: the replacement contains the text to replace; replace a text that the patch changes' % path)
    return fields['object'], old.encode('utf-8'), new.encode('utf-8')


def read_patch(path):
    """('script', file, object, old text, new text) of a script patch, or
    ('scripts', file, [(object, old text, new text), ...]) of a script
    patch file with more than one replace:/with: pair, or ('property',
    file, [(object, property, from, to), ...]) of a property patch, or
    ('image', file, [(object, png, from-sha1), ...]) of an image patch, or
    ('clone', file, object, name, unique id, [(property, to), ...]) of a
    clone patch (tools/oxt/ide-stack-patch.livecodescript describes
    them)."""
    fields = {}
    sections = {'old': [], 'new': []}
    section = None
    kind = None
    obj = None
    changes = []
    pairs = []
    with open(path, 'r', encoding='utf-8') as f:
        for number, line in enumerate(f.read().splitlines(), 1):
            if section is None and (not line or line.startswith('#')):
                continue
            if kind == 'clone' and (line.startswith('file:') or line.startswith('object:')):
                raise ValueError('%s line %d: a clone patch copies one object: file: and object: come before clone:'
                                 % (path, number))
            if line.startswith('clone:'):
                if kind is not None:
                    raise ValueError('%s line %d: a clone patch is a file of its own' % (path, number))
                if not obj:
                    raise ValueError('%s line %d: clone: before object:' % (path, number))
                kind = 'clone'
                fields['object'] = obj
                fields['clone'] = line[6:].strip()
            elif kind == 'clone' and line.startswith('unique-id:'):
                fields['unique-id'] = line[10:].strip()
            elif kind == 'clone' and line.startswith('property:'):
                name = line[9:].strip()
                if not re.match(r'^[A-Za-z][A-Za-z0-9]*$', name):
                    raise ValueError('%s line %d: not a property name: %s' % (path, number, name))
                if name.lower() in CLONE_UNSET:
                    raise ValueError('%s line %d: a clone patch does not set %s' % (path, number, name))
                if any(c['property'] == name for c in changes):
                    raise ValueError('%s line %d: %s is set twice' % (path, number, name))
                changes.append({'property': name})
            elif kind == 'clone' and line.startswith('to:'):
                if not changes or 'to' in changes[-1]:
                    raise ValueError('%s line %d: to: without its property:' % (path, number))
                changes[-1]['to'] = line[3:].strip()
            elif line.startswith('file:'):
                if kind == 'script' and sections['new']:
                    raise ValueError('%s line %d: a script patch file patches one stack file' % (path, number))
                fields['file'] = line[5:].strip()
            elif line.startswith('object:'):
                obj = line[7:].strip()
                if kind == 'script' and sections['new']:
                    # the pair before this object is complete
                    pairs.append(script_pair(path, fields, sections))
                    sections = {'old': [], 'new': []}
                    section = None
                elif kind == 'script' and sections['old']:
                    raise ValueError('%s line %d: object: in a replace: without its with:' % (path, number))
                if kind not in ('property', 'image'):
                    fields['object'] = obj
            elif line.startswith('image:'):
                if kind not in (None, 'image'):
                    raise ValueError('%s line %d: a patch is a script, a property or an image patch' % (path, number))
                kind = 'image'
                if not obj:
                    raise ValueError('%s line %d: image: before object:' % (path, number))
                changes.append({'object': obj, 'png': line[6:].strip()})
            elif kind == 'image' and line.startswith('from-sha1:'):
                changes[-1]['from'] = line[10:].strip()
            elif line.startswith('property:'):
                if kind == 'image':
                    raise ValueError('%s line %d: a patch is a script, a property or an image patch' % (path, number))
                if kind == 'script':
                    raise ValueError('%s line %d: a patch is either a script or a property patch' % (path, number))
                kind = 'property'
                if not obj:
                    raise ValueError('%s line %d: property: before object:' % (path, number))
                name = line[9:].strip()
                if not re.match(r'^[A-Za-z][A-Za-z0-9]*$', name):
                    raise ValueError('%s line %d: not a property name: %s' % (path, number, name))
                changes.append({'object': obj, 'property': name})
            elif kind == 'property' and (line.startswith('from:') or line.startswith('to:')):
                key, value = line.split(':', 1)
                changes[-1][key] = value.strip()
            elif line == 'replace:' and kind not in ('property', 'image', 'clone'):
                if kind == 'script' and sections['new']:
                    # another pair: the one before is a patch of its own
                    pairs.append(script_pair(path, fields, sections))
                    sections = {'old': [], 'new': []}
                elif kind == 'script' and sections['old']:
                    raise ValueError('%s line %d: replace: again before with:' % (path, number))
                kind = 'script'
                section = 'old'
            elif line == 'with:' and kind not in ('property', 'image', 'clone'):
                if section != 'old':
                    raise ValueError('%s line %d: with: without its replace:' % (path, number))
                kind = 'script'
                section = 'new'
            elif section and len(line) >= 2 and line.startswith('|') and line.endswith('|'):
                sections[section].append(line[1:-1])
            elif not line:
                continue
            else:
                raise ValueError('%s line %d: not a patch line: %s' % (path, number, line))
    if kind == 'property':
        if not fields.get('file'):
            raise ValueError('%s: needs file:' % path)
        for change in changes:
            if 'from' not in change or 'to' not in change:
                raise ValueError('%s: the property %s of %s needs from: and to:' % (path, change['property'], change['object']))
        return 'property', fields['file'], [(c['object'], c['property'], c['from'], c['to']) for c in changes]
    if kind == 'clone':
        if (not fields.get('file') or not fields.get('clone')
                or not re.match(r'^[1-9][0-9]{12}$', fields.get('unique-id', ''))):
            raise ValueError('%s: a clone patch needs file:, object:, clone: and unique-id: (13 digits, the '
                             'milliseconds as the IDE gives a new object)' % path)
        if '"' in fields['clone'] or ' > ' in fields['clone']:
            raise ValueError('%s: the name of a clone has no quote and no " > "' % path)
        for change in changes:
            if 'to' not in change:
                raise ValueError('%s: the property %s of the clone needs to:' % (path, change['property']))
        return ('clone', fields['file'], fields['object'], fields['clone'], fields['unique-id'],
                [(c['property'], c['to']) for c in changes])
    if kind == 'image':
        if not fields.get('file'):
            raise ValueError('%s: needs file:' % path)
        for change in changes:
            if not re.match(r'^[0-9a-f]{40}$', change.get('from', '')):
                raise ValueError('%s: the image %s needs from-sha1: (40 lowercase hex digits)' % (path, change['object']))
        return 'image', fields['file'], [(c['object'], c['png'], c['from']) for c in changes]
    pairs.append(script_pair(path, fields, sections))
    if len(pairs) > 1:
        return 'scripts', fields['file'], pairs
    return ('script', fields['file']) + pairs[0]


def script_patches(name, patch):
    """[(name, ('script', file, object, old, new)), ...]: each pair of a
    script patch file as a patch of its own, named as the patch tool names
    it (<file>, <file> #2, ...); other patches as they are."""
    if patch[0] != 'scripts':
        return [(name, patch)]
    return [(name if i == 0 else '%s #%d' % (name, i + 1), ('script', patch[1]) + pair)
            for i, pair in enumerate(patch[2])]


def handler_span(data, start, end):
    """The bytes of the one handler from `start` to `end` (both bytes)."""
    first = data.find(start)
    if first < 0 or data.find(start, first + 1) >= 0:
        return None
    last = data.find(end, first)
    if last < 0:
        return None
    return data[first:last + len(end)]


def changed_again_by(data, name, patches, applied):
    """The name of the later script patch that changed the text which the
    script patch `name` wrote, or None. `data` is the stack file's bytes,
    `patches` every patch in the order they are applied in, and
    applied(bytes, patch) says whether a patch shows in the bytes. The
    patch tool's scriptChangedAgainBy does the same with the script of the
    patch's object; the bytes do not say whose script a text is in, so here
    the later patches of the whole stack file are taken back."""
    patch = patches[name]
    names = list(patches)
    for later in reversed(names[names.index(name) + 1:]):
        other = patches[later]
        if isinstance(other, Exception) or other[0] != 'script' or other[1] != patch[1]:
            continue
        # once for each patch: the same change to two objects is two patches
        data = data.replace(other[4], other[3], 1)
        if applied(data, patch):
            return later
    return None


def check_patches(repo, failures):
    folder = os.path.join(repo, PATCH_DIR)
    names = sorted(n for n in os.listdir(folder) if n.endswith('.txt'))
    if not names:
        failures.append((PATCH_DIR, 'no patch definitions'))
    patches = {}
    files = {}
    for name in names:
        try:
            read = read_patch(os.path.join(folder, name))
        except (OSError, ValueError) as e:
            patches[name] = e
            files[name] = name
            continue
        for pair_name, patch in script_patches(name, read):
            patches[pair_name] = patch
            files[pair_name] = name
    # The objects whose script each text is written into, for each stack
    # file. Objects, not patches: a later patch may write the text of an
    # earlier one of the same object again, and the script has it once (the
    # bytes do not say what an object is, so both must name it the same way)
    writers = {}
    for patch in patches.values():
        if not isinstance(patch, Exception) and patch[0] == 'script':
            writers.setdefault((patch[1], patch[4]), set()).add(patch[2])
    # A script patch of a clone (the object it names is a copy that a clone
    # patch of the same stack file makes) leaves the replaced text in the
    # copy's source: the Card Navigator's "Clone Card" is "New Card" with
    # one line changed. Each such patch lets the replaced text stay once
    clones = set((p[1], p[3]) for p in patches.values()
                 if not isinstance(p, Exception) and p[0] == 'clone')
    kept = {}
    for patch in patches.values():
        if not isinstance(patch, Exception) and patch[0] == 'script':
            first = re.match(r'^\w+ "([^"]*)"', patch[2])
            if first and (patch[1], first.group(1)) in clones:
                kept[(patch[1], patch[3])] = kept.get((patch[1], patch[3]), 0) + 1

    def applied(data, patch):
        stack, old, new = patch[1], patch[3], patch[4]
        return data.count(new) == len(writers[(stack, new)]) and data.count(old) <= kept.get((stack, old), 0)

    for name in patches:
        rel_patch = PATCH_DIR.replace(os.sep, '/') + '/' + files[name]
        patch = patches[name]
        if isinstance(patch, Exception):
            failures.append((rel_patch, str(patch)))
            continue
        stack = patch[1]
        rel_stack = 'ide/' + stack
        path = os.path.join(repo, 'ide', *stack.split('/'))
        if not os.path.isfile(path):
            failures.append((rel_patch, 'stack file not found: %s' % rel_stack))
            continue
        if patch[0] == 'property':
            print('engine  %s: %d property change(s) of %s, checked by tools/oxt/ide-stack-patch.sh --check'
                  % (name, len(patch[2]), rel_stack))
            continue
        with open(path, 'rb') as f:
            data = f.read()
        if patch[0] == 'clone':
            clone, unique = patch[3], patch[4]
            missing = [what for what, text in (('name', clone), ('unique id', unique))
                       if text.encode('utf-8') not in data]
            if missing:
                failures.append((rel_stack, '%s is not applied: the %s of %s, the copy of %s, %s not in the '
                                 'stack file; run tools/oxt/ide-stack-patch.sh'
                                 % (name, ' and the '.join(missing), clone, patch[2],
                                    'are' if len(missing) > 1 else 'is')))
            else:
                print('ok      %s: %s, the copy of %s, is in %s (its name and unique id; its properties are '
                      'checked by tools/oxt/ide-stack-patch.sh --check)' % (name, clone, patch[2], rel_stack))
            continue
        if patch[0] == 'image':
            for obj, png, _ in patch[2]:
                try:
                    with open(os.path.join(repo, *png.split('/')), 'rb') as f:
                        image = f.read()
                except OSError as e:
                    failures.append((rel_patch, 'cannot read %s: %s' % (png, e)))
                    continue
                if data.count(image) >= 1:
                    print('ok      %s: %s is the image data of %s in %s' % (name, png, obj, rel_stack))
                else:
                    failures.append((rel_stack, '%s is not applied: %s is not the data of %s; '
                                     'run tools/oxt/ide-stack-patch.sh' % (name, png, obj)))
            continue
        obj, old, new = patch[2], patch[3], patch[4]
        if applied(data, patch):
            print('ok      %s: applied to %s, %s' % (name, rel_stack, obj))
            continue
        later = changed_again_by(data, name, patches, applied)
        if later:
            print('ok      %s: applied to %s, %s, and changed again by %s' % (name, rel_stack, obj, later))
        else:
            failures.append((rel_stack, '%s is not applied to %s (replacement found %d time(s) for %d object(s), '
                             'replaced text %d time(s)); run tools/oxt/ide-stack-patch.sh'
                             % (name, obj, data.count(new), len(writers[(stack, new)]), data.count(old))))


def check_dataview(repo, failures):
    with open(os.path.join(repo, REVCORE), 'rb') as f:
        data = f.read()
    rel = REVCORE.replace(os.sep, '/')
    span = handler_span(data, b'private command _HiliteControl pControl, pBoolean\n', b'\nend _HiliteControl')
    if span is None:
        failures.append((rel, 'the dataView behaviour has not exactly one _HiliteControl handler'))
        return
    literal = re.search(rb'set the backgroundColor of control "Background" of pControl to\s+"?\d{1,3}\s*,\s*\d{1,3}\s*,\s*\d{1,3}', span)
    if literal:
        failures.append((rel, '_HiliteControl sets a literal row colour: %s' % literal.group(0).decode('utf-8', 'replace')))
    for call in (b'_GetEffectiveColor("alternate row color")', b'_GetEffectiveColor("row color")'):
        if call not in span:
            failures.append((rel, '_HiliteControl does not paint rows with %s' % call.decode('ascii')))
    if not any(r == rel for r, _ in failures):
        print('ok      %s: _HiliteControl paints rows with the lists\' row colours' % rel)


def main(argv=None):
    here = os.path.dirname(os.path.abspath(__file__))
    parser = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    parser.add_argument('--repo', default=os.path.normpath(os.path.join(here, '..', '..')),
                        help='repository root (default: two levels up from this script)')
    args = parser.parse_args(argv)

    failures = []
    check_patches(args.repo, failures)
    check_dataview(args.repo, failures)

    for rel, message in failures:
        print('FAILED  %s: %s' % (rel, message))
        if os.environ.get('GITHUB_ACTIONS') == 'true':
            print('::error file=%s,title=IDE stacks::%s' % (rel, message))
    summary = os.environ.get('GITHUB_STEP_SUMMARY')
    if summary:
        with open(summary, 'a', encoding='utf-8') as f:
            f.write('### IDE stacks\n\n%s\n\n' % ('All script patches of `tools/oxt/ide-stack-patches` are applied.'
                                                 if not failures else '\n'.join('- `%s`: %s' % item for item in failures)))
    print('IDE stacks: %s' % ('passed' if not failures else 'FAILED (%d problem(s))' % len(failures)))
    return 1 if failures else 0


if __name__ == '__main__':
    sys.exit(main())
