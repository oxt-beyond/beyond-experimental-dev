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

"""Make the 3D models of the xTalk Academy's 3D platformer lessons
(ide/Toolset/palettes/academy/courses/files/*.obj and *.mtl).

The models are Kenney's (kenney.nl, CC0), the ones the xTalk Suite's Orb
Island plays with (box3dxt/examples/models/). They are glTF binaries that
colour themselves from a palette picture; the Kit's b3kSetLook draws an
OBJ model with a material (.mtl) text. The suite's own converter,
box3dxt/tools/build-game-models.py, already turns them into that, with
flat colours and fitted to the box a shape fills, so this tool imports it
and writes each model as two plain files a lesson can read:

    python3 tools/ci/academy-models.py <xtalk-suite folder>

The folder is a checkout (or `git archive`) of the xTalk Suite holding
box3dxt/examples/models/ and box3dxt/tools/build-game-models.py. Write
the commit it came from into courses/files/SOURCES.md.

Only the Python 3 standard library is used.
"""

import importlib.util
import os
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
OUT = os.path.join(REPO, 'ide', 'Toolset', 'palettes', 'academy', 'courses', 'files')

# name: (source, the box it fills as w,h,d metres centred on the origin,
# None keeping that axis in proportion, and "box" or "uniform" as the
# converter takes them). Each size is the size of the shape the lessons
# put the model on, so the picture and the shape agree:
#   hero      the player's capsule, 1.6 m tall (b3kPlayerMake)
#   platform  makePlatform's box, 3 by 0.6 by 3
#   island    the start, 12 by 1 by 12
#   flag      a flag 2.4 m tall over a sensor
#   cloud     scenery, no shape at all
#   trees     scenery on the island
MODELS = [
    ('hero', 'character.glb', (None, 1.6, None), 'uniform', {}),
    ('platform', 'platform.glb', (3.0, 0.6, 3.0), 'box', {}),
    ('island', 'platform-grass-large-round.glb', (12.0, 1.0, 12.0), 'box', {}),
    ('flag', 'flag.glb', (None, 2.4, None), 'uniform', {}),
    ('cloud', 'cloud.glb', (7.0, 3.2, 5.0), 'box', {}),
    ('trees', 'grass-trees-tall.glb', (3.8, 4.2, 3.8), 'box', {'ground': 0.065}),
]


def converter(suite):
    path = os.path.join(suite, 'box3dxt', 'tools', 'build-game-models.py')
    spec = importlib.util.spec_from_file_location('build_game_models', path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def main(argv):
    if len(argv) != 1:
        sys.stderr.write(__doc__)
        return 2
    suite = os.path.abspath(argv[0])
    bgm = converter(suite)
    src = os.path.join(suite, 'box3dxt', 'examples', 'models')
    palettes = {}
    for name, source, fit, mode, choice in MODELS:
        key = choice.get('palette', 'colormap.png')
        if key not in palettes:
            palettes[key] = bgm.read_png(os.path.join(src, key))
        tris = bgm.chosen(bgm.triangles(os.path.join(src, source), palettes[key]), choice)
        obj, mtl = bgm.build(fit, mode, tris)
        # the model names its materials as "<name>.mtl", the file beside it
        obj = obj.replace('mtllib model.mtl', 'mtllib %s.mtl' % name, 1)
        for suffix, text in (('obj', obj), ('mtl', mtl)):
            with open(os.path.join(OUT, '%s.%s' % (name, suffix)), 'w', encoding='ascii', newline='\n') as f:
                f.write(text)
        print('%s.obj %d bytes, %s.mtl %d bytes' % (name, len(obj), name, len(mtl)))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
