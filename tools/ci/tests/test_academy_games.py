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

"""The xTalk Academy's course Make a game (courses/04-games.txt) and what
the Academy gained for it: pictures (<picture>), game stages
("stage: box2d", "stage: box3d") and a stack's script to paste (<code
text stack>). What the source can show without an engine:

  - the course's lessons are games with unique ids, and every lesson's
    picture is in the folder pictures, every picture there is used, and
    each one the course shows a game in is one academy-pictures takes
    (so none is drawn by hand);
  - every file the lessons' code loads (academyFile, gameFile) is in the
    folder files, each sprite sheet with its list of frames and each 3D
    model with its colours, and the files' source and licence are
    written down; the 3D Kit is one of the built-in extensions;
  - the Academy draws a picture, knows a game stage, keeps a game's
    frames on its stage while it is up and takes the game away when the
    stage goes, and lessons without these run as before (a stage of
    "yes" is the stage it was);
  - the course check loads the game Kits, lets each game play, checks each
    picture and each stack's script; the web IDE carries the pictures and
    files.

tools/ci/academy_check.py runs every lesson on an engine.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', '..', 'oxt'))
import xtalk_extensions  # noqa: E402

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
ACADEMY = os.path.join(REPO, 'ide', 'Toolset', 'palettes', 'academy')
COURSES = os.path.join(ACADEMY, 'courses')
COURSE = os.path.join(COURSES, '04-games.txt')
SCRIPT = os.path.join(ACADEMY, 'revacademy.livecodescript')
CHECK = os.path.join(REPO, 'tools', 'ci', 'academy-check.livecodescript')
PICTURES = os.path.join(REPO, 'tools', 'ci', 'academy-pictures.livecodescript')


def read(path):
    with open(path, encoding='utf-8') as f:
        return f.read()


def handler(text, name):
    """The text of handler name (on, command or function, private or not)."""
    m = re.search(r'^(?:private )?(?:on|command|function) %s\b.*?^end %s$' % (name, name),
                  text, re.S | re.M)
    if not m:
        raise AssertionError('no handler %s' % name)
    return m.group(0)


def lessons(text):
    """(id, stage, body) of each lesson of a course file."""
    out = []
    for part in re.split(r'^lesson: ', text, flags=re.M)[1:]:
        lid = re.search(r'^id: (.+)$', part, re.M).group(1).strip()
        stage = re.search(r'^stage: (.+)$', part, re.M)
        out.append((lid, stage.group(1).strip() if stage else '', part))
    return out


def pictures_named(text):
    return re.findall(r'^<picture>\n([^\n]+)\n', text, re.M)


class CourseTest(unittest.TestCase):

    def setUp(self):
        self.text = read(COURSE)
        self.lessons = lessons(self.text)

    def test_the_course_is_a_course_of_games(self):
        self.assertIn('course: Make a game\nid: games\n', self.text)
        ids = [lid for lid, _, _ in self.lessons]
        self.assertGreaterEqual(len(ids), 10)
        self.assertEqual(len(ids), len(set(ids)))
        for lid, stage, _ in self.lessons:
            self.assertIn(stage, ('box2d', 'box3d'), lid)
            # (the 3D unit's lessons are the ones whose ids say so)
            self.assertEqual(stage == 'box3d', lid.startswith('3d-'), lid)
        self.assertIn('\nunit: A 3D platformer\n', self.text)

    def test_every_lesson_shows_what_you_should_see(self):
        for lid, _, body in self.lessons:
            # (a sound is heard, not seen)
            if lid == 'sounds':
                continue
            self.assertTrue(pictures_named(body), '%s has no picture' % lid)

    def test_every_picture_is_there_and_used(self):
        named = set(pictures_named(self.text))
        there = {name for name in os.listdir(os.path.join(COURSES, 'pictures')) if name.startswith('games-')}
        self.assertEqual(named - there, set(), 'pictures the course names that are not there')
        self.assertEqual(there - named, set(), 'pictures nobody shows')

    def test_the_pictures_of_games_are_taken_by_running_them(self):
        taken = set(re.findall(r'"(games-[a-z0-9-]+\.png)\|04-games\.txt\|', read(PICTURES)))
        # (the sprite sheet is Kenney's own picture, not a game)
        self.assertEqual(set(pictures_named(self.text)) - taken,
                         {'games-sheet.png', 'games-own-stack.png', 'games-3d-own-stack.png'})
        for name in taken:
            self.assertIn(name, pictures_named(self.text))

    def test_every_file_the_code_loads_is_there(self):
        files = os.path.join(COURSES, 'files')
        loaded = set(re.findall(r'(?:academyFile|gameFile)\("([^"]+)"\)', self.text))
        self.assertTrue(loaded)
        for name in loaded:
            self.assertTrue(os.path.isfile(os.path.join(files, name)), name)
            if name.endswith('.png'):
                self.assertTrue(os.path.isfile(os.path.join(files, name[:-4] + '.xml')), name)
            if name.endswith('.obj'):
                self.assertTrue(os.path.isfile(os.path.join(files, name[:-4] + '.mtl')), name)
        sources = read(os.path.join(files, 'SOURCES.md'))
        for name in os.listdir(files):
            if name != 'SOURCES.md':
                self.assertIn('`%s`' % name, sources)
        self.assertIn('CC0', sources)
        self.assertIn('Toolset/palettes/academy/courses/files', read(os.path.join(REPO, 'THIRD-PARTY-NOTICES.md')))

    def test_the_frames_the_code_names_are_in_its_sheets(self):
        frames = set()
        for name in ('alienGreen.xml', 'items_sheet.xml'):
            frames |= set(re.findall(r'name="([^"]+)"', read(os.path.join(COURSES, 'files', name))))
        for frame in re.findall(r'"([A-Za-z]+(?:_[a-z0-9]+)?\.png)"', self.text):
            if frame in ('alienGreen.png', 'items_sheet.png'):
                continue
            self.assertIn(frame, frames)
        for group in re.findall(r'"((?:alienGreen_[a-z0-9]+\.png,)+alienGreen_[a-z0-9]+\.png)"', self.text):
            for frame in group.split(','):
                self.assertIn(frame, frames)

    def test_each_unit_ends_with_a_stack_to_paste(self):
        ids = [lid for lid, _, _ in self.lessons]
        self.assertEqual(ids[-1], '3d-own-stack')
        # (the 2D unit's stack is its last lesson, before the 3D unit's first)
        self.assertEqual(ids[ids.index('3d-world') - 1], 'own-stack')
        for lid, names, files in (
                ('own-stack', ('b2kSensorEnter', 'b2kFrame'), ('alienGreen.png', 'items_sheet.xml')),
                ('3d-own-stack', ('b3kSensorEnter', 'b3kFell'), ('hero.obj', 'trees.mtl'))):
            body = [b for i, _, b in self.lessons if i == lid][0]
            script = body.split('<code text stack>\n', 1)[1].split('\n</code>', 1)[0]
            for name in ('openCard', 'closeCard', 'clearLevel', 'gameFile') + names:
                self.assertRegex(script, r'(?m)^(?:on|function) %s\b' % name, lid)
            # (in a stack of its own the files are beside it, not the Academy's)
            self.assertNotIn('academyFile', script, lid)
            # the lesson copies every file the stack's script loads
            copied = body.split('<code dialog>\n', 1)[1].split('\n</code>', 1)[0]
            for name in set(re.findall(r'gameFile\("([^"]+)"\)', script)) | set(files):
                self.assertIn(name, copied, lid)

    def test_the_3d_models_are_made_by_the_tool(self):
        # each model the tool makes is a pair beside the lessons, named
        # for its colours, and each pair is one the lessons use
        tool = read(os.path.join(REPO, 'tools', 'ci', 'academy-models.py'))
        made = re.findall(r"^    \('([a-z]+)', '[a-z-]+\.glb'", tool, re.M)
        self.assertEqual(sorted(made), ['cloud', 'flag', 'hero', 'island', 'platform', 'trees'])
        files = os.path.join(COURSES, 'files')
        for name in made:
            obj = read(os.path.join(files, name + '.obj'))
            self.assertTrue(obj.startswith('mtllib %s.mtl\n' % name), name)
            self.assertIn('newmtl ', read(os.path.join(files, name + '.mtl')))
            self.assertIn('gameFile("%s.obj")' % name, self.text)


class KitTest(unittest.TestCase):

    def test_the_3d_kit_is_built_in(self):
        data = xtalk_extensions.load_manifest()
        member = [m for m in data['members'] if m['name'] == 'box3dxt'][0]
        kits = [e for e in member['extensions'] if e['id'] == 'box3dxt-kit']
        self.assertEqual(len(kits), 1)
        self.assertEqual(kits[0]['kind'], 'lcs')
        self.assertEqual(kits[0]['requires'], ['org.openxtalk.library.boxthreed'])


class AcademyTest(unittest.TestCase):

    def setUp(self):
        self.script = read(SCRIPT)

    def test_a_picture_is_a_block(self):
        self.assertIn('code,tip,note,important,caution,quiz,challenge,picture', handler(self.script, 'acBlockTag'))
        self.assertIn('acPictureBlock tIndex', handler(self.script, 'acRenderLesson'))
        path = handler(self.script, 'acPicturePath')
        # (a picture's name cannot climb out of the folder pictures)
        self.assertIn('pFile contains ".."', path)
        self.assertIn('"/pictures/"', path)

    def test_stages_that_were_are_as_they_were(self):
        arg = handler(self.script, 'acStageArg')
        self.assertIn('return pStage is true or pStage is "yes"', arg)
        self.assertIn('acStageArg(pStage)', handler(self.script, 'oxtAcademyRun'))
        self.assertIn('acStageArg(sCourses[sCourse]["lesson"][sLesson[sCourse]]["stage"])',
                      handler(self.script, 'acStageLesson'))
        self.assertIn('return pKind is "box2d" or pKind is "box3d"', handler(self.script, 'acIsGameKind'))
        make = handler(self.script, 'acMakeStage')
        self.assertIn('set the width of stack kStage to 480', make)
        self.assertIn('set the height of stack kStage to 360', make)

    def test_a_game_stage(self):
        make = handler(self.script, 'acMakeStage')
        self.assertIn('set the width of stack kStage to kGameWidth', make)
        self.assertIn('acKitHook true', make)
        self.assertIn('acKitProblem(pStage)', handler(self.script, 'acRunCode'))
        problem = handler(self.script, 'acKitProblem')
        self.assertIn('b2kVersion()', problem)
        self.assertIn('b3kHasPhysics()', problem)
        stop = handler(self.script, 'acKitStop')
        self.assertIn('b2kTeardown', stop)
        self.assertIn('b3kTeardown', stop)
        self.assertIn('acKitHook false', stop)
        self.assertIn('acKitStop', handler(self.script, 'acDropStage'))
        self.assertIn('acKitStop', handler(self.script, 'acCloseStage'))

    def test_a_games_frames_are_its_stages(self):
        hook = handler(self.script, 'acKitHook')
        made = handler(self.script, 'acKitHookScript')
        # (one frame message for each Kit: b2kStep and b3kStep)
        pairs = re.search(r'repeat for each item tPair in "([^"]*)"', made)
        self.assertIsNotNone(pairs)
        # each kind's frame is the real name its Kit sends, not one cut
        # from the kind (both kinds begin "bo")
        self.assertEqual(dict(p.split('=') for p in pairs.group(1).split(',')),
                         {'box2d': 'b2kStep', 'box3d': 'b3kStep'})
        self.assertNotIn('char 1 to 2 of tKind', made)
        self.assertIn('put item 1 of tPair into tKind', made)
        self.assertIn('put item 2 of tPair into tStep', made)
        self.assertIn('"on" && tStep && "pGen"', made)
        self.assertIn('set the defaultStack to', made)
        self.assertIn('"   pass" && tStep', made)
        self.assertIn('acKitHookScript()', hook)
        self.assertIn('insert the script of stack kGameHook into front', hook)
        self.assertIn('remove the script of stack kGameHook from front', hook)

    def test_the_stage_takes_its_game_away_as_it_closes(self):
        helper = handler(self.script, 'acHelperScript')
        self.assertIn('if acIsGameKind(sStageKind) then', helper)
        self.assertIn('"on closeStack"', helper)
        self.assertIn('acKitTeardown(sStageKind)', helper)
        self.assertIn('function academyFile pName', helper)
        self.assertIn('(acIsGameKind(sStageKind) and tName is "closeStack")', handler(self.script, 'acSandboxScript'))
        teardown = handler(self.script, 'acKitTeardown')
        self.assertIn('return "b3kTeardown"', teardown)
        self.assertIn('return "b2kTeardown"', teardown)

    def test_a_stack_script_is_shown_not_run(self):
        block = handler(self.script, 'acCodeBlock')
        self.assertIn('if not (pBlock["flags"] contains "text") then', block)
        self.assertIn('a whole stack\'s script, to paste', block)


class CheckTest(unittest.TestCase):

    def test_the_check_runs_the_games(self):
        check = read(CHECK)
        self.assertIn('loadGameKit tToolset', handler(check, 'startup'))
        lesson = handler(check, 'checkLesson')
        self.assertIn('put pLesson["stage"] into tStage', lesson)
        self.assertIn('academyLateError()', lesson)
        self.assertIn('checkStackScript pWhere', lesson)
        self.assertIn('case "picture"', lesson)
        self.assertIn('frameError3d()', lesson)
        self.assertIn('b3kFrameError()', handler(check, 'frameError3d'))
        stack = handler(check, 'checkStackScript')
        self.assertIn('takes its level away as the stack closes', stack)
        self.assertIn('b3kThingCount()', stack)
        load = handler(check, 'loadGameKit3d')
        self.assertIn('"org.openxtalk.library.boxthreed", "box3dxt"', load)
        self.assertIn('"org.openxtalk.library.renderthreed", "render3dxt"', load)
        self.assertIn('/Extensions/box3dxt-kit/box3dxt-kit.livecodescript', load)
        # (the 3D Kit loads even when Box2Dxt's was loaded already)
        self.assertIn('loadGameKit3d installOf(pToolset)', handler(check, 'loadGameKit'))
        pictures = read(PICTURES)
        self.assertIn('with tCode, tStage', handler(pictures, 'takePicture'))
        self.assertIn('b3kInputInject tKeys', handler(pictures, 'takePicture'))

    def test_the_kit_library_is_the_one_for_this_processor(self):
        # (an arm64 Linux runner runs the check too: its library is in
        # code/arm64-linux, as Home finds an extension's code)
        for path, name in ((CHECK, 'loadGameKit'), (PICTURES, 'loadGameKit'),
                           (CHECK, 'loadNativeModule'), (PICTURES, 'loadNativeModule')):
            load = handler(read(path), name)
            self.assertIn('"/code/" & the processor & "-linux/', load, path)
            self.assertIn('"/code/" & the processor & "-win32/', load, path)
            self.assertNotIn('/code/x86_64-linux/', load, path)

    def test_the_web_ide_carries_the_pictures_and_files(self):
        site = read(os.path.join(REPO, 'tools', 'web-ide', 'build_site.py'))
        self.assertIn("for folder in ('pictures', 'files'):", site)


if __name__ == '__main__':
    unittest.main()
