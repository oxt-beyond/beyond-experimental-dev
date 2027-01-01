"""Three requests from the forum, all off or out of the way until chosen,
held in the source (the engine runs them in ui-tour.livecodescript's
project-browser-choices step and web-ide-tour.livecodescript's
stack-script-key and download-to steps):

- The Project Browser opens when OXT-Beyond starts, when its Preferences
  menu's "Open when OXT-Beyond starts" is chosen (LittleNemo,
  openxtalk.org p=27532).
- Its Preferences menu's "Hide stacks" leaves the stacks chosen out of its
  list (the same post).
- The web IDE's File > Download Stack To... asks where the stack goes,
  where the browser has a save picker (jacque, openxtalk.org p=27442).
  Download Stack is as it was.
"""

import os
import re
import unittest

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
TOOLSET = os.path.join(ROOT, 'ide', 'Toolset')


def read(*parts):
    with open(os.path.join(*parts), encoding='utf-8') as f:
        return f.read()


def handler(text, kind, name):
    """The body of handler name (kind is on, command, function, ...)."""
    m = re.search(r'^(?:private )?%s %s\b.*?^end %s\b' % (kind, re.escape(name), re.escape(name)),
                  text, re.M | re.S)
    if not m:
        raise AssertionError('no %s %s' % (kind, name))
    return m.group(0)


class ProjectBrowserChoices(unittest.TestCase):

    def setUp(self):
        self.pb = read(TOOLSET, 'palettes', 'project browser', 'revprojectbrowserbehavior.livecodescript')
        self.home = read(TOOLSET, 'home.livecodescript')
        self.lib = read(TOOLSET, 'libraries', 'revidelibrary.8.livecodescript')
        self.palette = read(TOOLSET, 'palettes', 'behaviors', 'revpalettebehavior.livecodescript')

    def test_menu_items(self):
        self.assertIn('addFrameItem "pb_openAtStartup","header","preference",'
                      '"Open when OXT-Beyond starts","boolean"', self.pb)
        self.assertIn('addFrameItem "pb_hiddenStacks","header","preference","Hide stacks","set"', self.pb)
        self.assertIn('oxtIDESubscribe "idePreferenceChanged:pb_hiddenStacks"', self.pb)

    def test_open_at_start_only_when_chosen(self):
        body = handler(self.home, 'on', 'oxtInternal__OpenProjectBrowserAtStart')
        # (an unset preference is empty: not true, so nothing opens)
        self.assertIn('oxtIDEGetPreference("pb_openAtStartup") is not true then exit', body)
        self.assertIn('oxtIDEOpenPalette "project browser"', body)
        self.assertIn('oxtInternal__OpenProjectBrowserAtStart',
                      handler(self.home, 'on', 'oxtInternal__ShowStartupPalettes'))

    def test_hidden_stacks_left_out_only_when_some_are(self):
        body = handler(self.lib, 'function', 'oxtIDEStacksForDataView')
        self.assertIn('oxtIDEGetPreference("pb_hiddenStacks") into tHidden', body)
        self.assertIn('if tHidden is not empty then', body)
        self.assertLess(body.index('put ideMainStacks() into tMainStacks'), body.index('pb_hiddenStacks'))

    def test_pick_toggles_and_show_brings_back(self):
        changed = handler(self.pb, 'on', 'preferenceChanged')
        self.assertIn('pbToggledLine(oxtIDEGetPreference("pb_hiddenStacks"), pValue)', changed)
        show = handler(self.pb, 'on', 'ideShowInProjectBrowser')
        self.assertIn('pbToggledLine(tHidden, tMain)', show)
        self.assertIn('pbUpdateHideStacksMenu', handler(self.pb, 'command', 'buildProjectView'))

    def test_choices_leave_out_what_the_menu_splits_on(self):
        body = handler(self.pb, 'function', 'pbHideStacksChoices')
        for sep in ('comma', '":"', '"|"', '"/"', '"&"', 'tab'):
            self.assertIn('tStack contains %s' % sep, body)
        # (a leading "(" would make the item disabled, "!" a mark)
        self.assertIn('char 1 of tStack is "("', body)
        self.assertIn('char 1 of tStack is "!"', body)

    def test_frame_values_redrawn_only_on_change(self):
        body = handler(self.palette, 'command', 'setFrameItemValues')
        self.assertIn('if sData[tIndex]["value"] is pValues then exit setFrameItemValues', body)

    def test_tour_step(self):
        tour = read(ROOT, 'tools', 'ci', 'ui-tour.livecodescript')
        # (after app-browser, which must follow project-browser)
        self.assertRegex(tour, r'constant kSteps = "[^"]*\bproject-browser,app-browser,project-browser-choices\b')
        self.assertIn('on tour_project_browser_choices', tour)


class WebDownloadStackTo(unittest.TestCase):

    def setUp(self):
        self.web = read(TOOLSET, 'libraries', 'revwebidelibrary.livecodescript')
        self.menubar = read(TOOLSET, 'palettes', 'menubar', 'revmenubar.livecodescript')

    def test_asks_the_browser_once_on_the_web_engine(self):
        body = handler(self.web, 'function', 'oxtWebIDECanAskWhereToSave')
        # (the web engine's platform is "HTML5": a test of "web" left the
        # item out in every browser)
        self.assertIn('the platform is "HTML5"', body)
        self.assertNotIn('the platform is "web"', body)
        self.assertIn("typeof window.showSaveFilePicker === 'function'", body)
        self.assertIn('window.isSecureContext === true', body)
        self.assertIn('if sCanAskWhereToSave is empty then', body)

    def test_menu_keeps_download_stack_and_adds_the_new_item(self):
        body = handler(self.web, 'function', '__webMenuAddDownload')
        self.assertIn('put "Download Stack" into tItem', body)
        self.assertIn('put "(Download Stack" into tItem', body)
        self.assertIn('if oxtWebIDECanAskWhereToSave() then', body)
        self.assertIn('"Download Stack To..."', body)
        self.assertIn('"(Download Stack To..."', body)

    def test_download_stack_unchanged(self):
        body = handler(self.web, 'command', 'oxtWebIDEDownloadStack')
        self.assertIn('__webGiveDownload tPath', body)
        body = handler(self.web, 'command', '__webGiveDownload')
        self.assertIn('specialFolderPath("downloads")', body)
        self.assertIn('put tData into URL ("binfile:" & tDownloads & slash & item -1 of pPath)', body)

    def test_picker_cancel_writes_nothing_and_failure_downloads(self):
        body = handler(self.web, 'function', 'oxtWebIDESaveToScript')
        self.assertIn('window.showSaveFilePicker({suggestedName: name})', body)
        self.assertIn("e.name === 'AbortError'", body)
        self.assertIn('download();', body)
        # (the name and the bytes go in as base64, never as quoted text)
        self.assertIn('base64Encode(textEncode(pName, "UTF-8"))', body)
        self.assertIn('base64Encode(pData)', body)

    def test_menu_pick(self):
        self.assertRegex(self.menubar, r'case "Download Stack To\.\.\."\s+oxtWebIDEDownloadStackTo the long id of the topStack')

    def test_tour_steps(self):
        tour = read(ROOT, 'tools', 'ci', 'web-ide-tour.livecodescript')
        steps = re.search(r'^constant kSteps = "([^"]*)"', tour, re.M).group(1).split(',')
        self.assertIn('download-to', steps)
        self.assertIn('stack-script-key', steps)
        self.assertIn('on tour_download_to', tour)
        self.assertIn('on tour_stack_script_key', tour)
        self.assertIn('tourAct "key Control+Shift+G"', tour)

    def test_stack_script_key_is_in_the_object_menu(self):
        self.assertIn('enableMenuItem("Stack Script/^@G", tIsUserTarget)', self.menubar)


if __name__ == '__main__':
    unittest.main()
