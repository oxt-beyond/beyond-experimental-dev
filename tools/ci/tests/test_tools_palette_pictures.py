"""The Tools palette's pictures (ide/Toolset/resources/supporting_files/themes):
each theme, in light and in dark, has one for every tool the palette lists, and
the ones that are only lines can be seen on the palette they are drawn on."""

import os
import re
import struct
import unittest
import zlib

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..')
THEMES = os.path.join(ROOT, 'ide', 'Toolset', 'resources', 'supporting_files', 'themes')
LIBRARY = os.path.join(ROOT, 'ide', 'Toolset', 'libraries', 'revidelibrary.8.livecodescript')
PALETTE = os.path.join(ROOT, 'ide', 'Toolset', 'palettes', 'tools', 'revtools.livecodescript')

NAMES = ('linux', 'mac.10.0', 'win.5.1', 'win.6.0')

# The palette's own color: a dark one (Breeze Dark's, the lightest of the dark
# window colors on the three systems) and a light one (Breeze's)
DARK = (49, 54, 59)
LIGHT = (239, 240, 241)

# The pictures that are lines on nothing: what is drawn has to stand out by itself
SHAPES = ['interface.classic.%s' % x for x in (
    'Arrow', 'FivePointStar', 'OvalGraphic', 'RectangleGraphic', 'RegularGraphic',
    'RoundRectGraphic', 'SpeechBubble', 'TenPointStar', 'LineGraphic', 'PolygonGraphic')]
LINES = SHAPES + ['interface.classic.LabelField', 'tool.Select', 'tool.BrushPattern',
                  'tool.PolygonSides', 'tool.RoundRadius']

# White on Linux's light palette until 0.2.11 (macOS draws the accent color behind them)
LINUX_MARKS = ['interface.classic.%s' % x for x in (
    'Checkbox', 'RadioButton', 'LittleArrows', 'OptionMenu', 'PulldownMenu')]


def picture(theme, name):
    return os.path.join(THEMES, 'com.livecode.theme.' + theme, 'com.livecode.%s.icon.png' % name)


def rgba(path):
    """The pixels of a PNG file of 8 bits a channel, RGBA and not interlaced, as
    (r, g, b, a): what the pictures named above are saved as."""
    with open(path, 'rb') as f:
        data = f.read()
    if data[:8] != b'\x89PNG\r\n\x1a\n':
        raise ValueError('not a PNG')
    at, packed, head = 8, [], None
    while at + 8 <= len(data):
        length, kind = struct.unpack('>I4s', data[at:at + 8])
        body = data[at + 8:at + 8 + length]
        if kind == b'IHDR':
            head = struct.unpack('>IIBBBBB', body)
        elif kind == b'IDAT':
            packed.append(body)
        at += 12 + length
    width, height, depth, colour, _, _, interlace = head
    if (depth, colour, interlace) != (8, 6, 0):
        raise ValueError('a PNG of depth %d, color type %d, interlace %d' % (depth, colour, interlace))
    raw, stride, before, pixels = zlib.decompress(b''.join(packed)), width * 4, bytearray(width * 4), []
    for y in range(height):
        kind, line = raw[y * (stride + 1)], bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        for i in range(stride):
            left, up = line[i - 4] if i >= 4 else 0, before[i]
            corner = before[i - 4] if i >= 4 else 0
            if kind == 1:
                add = left
            elif kind == 2:
                add = up
            elif kind == 3:
                add = (left + up) // 2
            elif kind == 4:
                near = [abs(up - corner), abs(left - corner), abs(left + up - 2 * corner)]
                add = (left, up, corner)[near.index(min(near))]
            else:
                add = 0
            line[i] = (line[i] + add) & 255
        before = line
        pixels += [tuple(line[i:i + 4]) for i in range(0, stride, 4)]
    return pixels


def luminance(colour):
    parts = [c / 255 for c in colour]
    parts = [c / 12.92 if c <= 0.03928 else ((c + 0.055) / 1.055) ** 2.4 for c in parts]
    return 0.2126 * parts[0] + 0.7152 * parts[1] + 0.0722 * parts[2]


def contrast(a, b):
    high, low = sorted((luminance(a), luminance(b)), reverse=True)
    return (high + 0.05) / (low + 0.05)


def seen(pixels, behind):
    """The contrast that the better half of what a picture draws has with what is
    behind it: its lines, whatever faint edge or shadow it has too."""
    found = sorted(contrast(p[:3], behind) for p in pixels if p[3] >= 200)
    return found[len(found) // 2] if found else 1


class ThePicturesAreThere(unittest.TestCase):

    def listed(self):
        """The tools and their settings as the library lists them for the palette"""
        with open(LIBRARY, encoding='utf-8') as f:
            script = f.read()
        found = set()
        for name in ('oxtIDEGraphicToolControllers', 'oxtIDEPaintTools', 'oxtIDEPaintToolControllers'):
            body = re.search(r'^function %s\b(.*?)^end %s\b' % (name, name), script, re.S | re.M).group(1)
            found |= set(re.findall(r'"com\.livecode\.(tool\.\w+)"', body))
        return found

    def test_each_tool_has_a_picture_in_each_theme(self):
        listed = self.listed()
        self.assertIn('tool.RoundRadius', listed)
        self.assertGreaterEqual(len(listed), 14)
        missing = [picture(theme + part, name) for theme in NAMES for part in ('', '/dark') for name in listed
                   if not os.path.isfile(picture(theme + part, name))]
        self.assertEqual(missing, [], 'the palette leaves these tools empty')

    def test_dark_has_every_picture_that_light_has(self):
        for theme in NAMES:
            folder = os.path.join(THEMES, 'com.livecode.theme.' + theme)
            light = {x for x in os.listdir(folder) if x.endswith('.png')}
            self.assertEqual(light - set(os.listdir(os.path.join(folder, 'dark'))), set(), theme)


class TheLinesCanBeSeen(unittest.TestCase):

    def test_in_dark(self):
        for theme in NAMES:
            for name in LINES:
                with self.subTest(theme=theme, picture=name):
                    self.assertGreater(seen(rgba(picture(theme + '/dark', name)), DARK), 4.5)

    def test_the_line_sizes_bars_in_dark(self):
        for theme in ('win.5.1', 'win.6.0'):
            self.assertGreater(seen(rgba(picture(theme + '/dark', 'tool.LineSize')), DARK), 4.5, theme)

    def test_a_shape_is_an_outline_in_dark_as_it_is_in_light(self):
        """The light palette is as light as what fills the shapes; on the dark
        one that filling was a white shape."""
        for theme in NAMES:
            for name in SHAPES:
                pixels = rgba(picture(theme + '/dark', name))
                with self.subTest(theme=theme, picture=name):
                    self.assertLess(sum(1 for p in pixels if p[3]) / len(pixels), 0.55)

    def test_the_marks_on_linux_in_light(self):
        for name in LINUX_MARKS:
            pixels = [p for p in rgba(picture('linux', name)) if p[3] >= 200]
            with self.subTest(picture=name):
                self.assertEqual([p for p in pixels if min(p[:3]) >= 250], [], 'white on the light palette')
                self.assertGreater(max(contrast(p[:3], LIGHT) for p in pixels), 7)

    def test_the_marks_on_linux_in_dark(self):
        for name in LINUX_MARKS:
            pixels = [p for p in rgba(picture('linux/dark', name)) if p[3] >= 200]
            with self.subTest(picture=name):
                self.assertGreater(max(contrast(p[:3], DARK) for p in pixels), 7)


class ThePaletteChoosesThem(unittest.TestCase):
    """What only a dark Windows shows, or a dark Linux: the palette takes the
    dark pictures there too, and draws the widgets' icons light."""

    def setUp(self):
        with open(PALETTE, encoding='utf-8') as f:
            self.script = f.read()

    def handler(self, name):
        return re.search(r'^on %s\b(.*?)^end %s\b' % (name, name), self.script, re.S | re.M).group(1)

    def test_the_dark_pictures_on_windows(self):
        self.assertRegex(self.handler('generatePalette'),
                         r'if the platform contains "mac" or the platform contains "win" then\s+'
                         r'if the systemAppearance is "dark" then put "dark" into tThemeClarify')

    def test_the_widgets_icons(self):
        for name in ('generatePalette', 'mouseLeave'):
            self.assertRegex(self.handler(name),
                             r'if oxtIDEAppearanceIsDark\(\) then\s+set the foregroundColor of [^\n]* to 210,210,210',
                             name)


if __name__ == '__main__':
    unittest.main()
