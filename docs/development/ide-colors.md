# The color of the IDE

The IDE's windows are drawn in purple, unless the user chooses another
color: in View > IDE Color, or in Preferences > Appearance. This page is for
whoever works on a window of the IDE, and tells how the window gets its
colors, so that it follows the choice too.

One library knows all of it: `oxtIDEColors`
([ide/Toolset/libraries/oxtidecolors.livecodescript](../../ide/Toolset/libraries/oxtidecolors.livecodescript)).
No window should have an accent color of its own written into it.

## What is promised

- **By default nothing changes.** With no choice made, every window has
  exactly the colors that it had before there was one. A window gives its old
  color along when it asks, and gets that back.
- **Every choice can be read**, in the light appearance and the dark: white
  words on the color at least 5 to 1, and words in the color at least 4.5
  to 1 on everything they stand on (WCAG 2 asks for 4.5 to 1). That is also
  true of a color of the user's own. One that is too light or too dark is made
  darker or lighter, in its own hue, until it can be read.
- **Open windows follow at once**, without a restart.

## A window that follows the color

Ask for a color by what it is for, and give along the color that the place has
by default:

```
set the backgroundColor of graphic "selected" of me to \
      oxtIDELookColor("selection", tDark, "48,160,209")
```

`tDark` says whether the window is drawn for the dark appearance; empty is the
desktop's. Without the third parameter, the default's answer is the IDE's own
purple, which there is for the uses in the first five rows of the table.

| Use | For |
| --- | --- |
| `accent`, `accent2` | behind white words: a button, a badge, a bar |
| `accentHover`, `accent2Hover` | the same with the pointer on it |
| `accentInk`, `accent2Ink` | words and pictures in the color, on a page, a panel or a faint tint |
| `soft`, `softPress`, `softInk` | a button that is on in a toolbar, the same pressed, and the picture on both; `softInk` is also for the picture in a row of a list |
| `solid` | behind a light picture, where a tint would not do |
| `accentPress`, `accent2Press` | behind white words, pressed |
| `tint` | behind a paragraph of plain words |
| `mark` | a word or a picture that is chosen, straight on a palette |
| `markBack` | behind a picture that is black in one appearance and white in the other |
| `selection`, `selectionText` | behind the chosen row of a list, and its words |
| `row` | behind a chosen row whose words keep their color |
| `badge` | behind a white number in a row, chosen or not |
| `head`, `headTile`, `hover` | the top of the Tools palette, a tile on it, and the tile under the pointer |

For a gradient there is `oxtIDELookRamp` (`side`, `banner`, `tile`), which
gives its colors separated by `|`.

Then hear of a new choice, and draw the window again:

```
on preOpenStack
   oxtIDESubscribe "ideLookColorChanged"
end preOpenStack

on ideLookColorChanged
   drawMyColors
end ideLookColorChanged
```

A window that is closed but still in memory hears it as well. One that has
much to draw can leave it at that (`if the mode of me is 0 then exit
ideLookColorChanged`) when it draws itself as it opens.

A window in the look of Learn needs neither. It calls `lkFollowAppearance` and
takes its colors from `lkColor`, and the kit sends it `lkAppearanceChanged`,
as it does when the desktop turns dark.

### Menus

```
oxtIDELookMenu the long id of button "options" of me
popup button "options" of me
```

`oxtIDELookMenu` gives a pop-up menu, or the group that is a window's
`menubar`, the color for the item that is chosen in it: one line before the
menu pops up, and for a menu bar when the window opens and on
`ideLookColorChanged`. By default the menu has no color of its own, which is
the system's. On macOS the menus are the system's and keep its color; on
Windows, on Linux and on the web the engine draws them. The color is the menu's
`hiliteColor`, and on Windows and Linux the engine only uses it when the menu's
`menuUsesHiliteColor` is true, which `oxtIDELookMenu` sets too: a user's stack
whose menus had a `hiliteColor` before looks as it did.

### A list

What is behind the chosen line of a list depends on who draws the words on it.
A list that draws its own rows (a data view, or the tree widget) keeps the
words as they are, so it takes `row`. In a list field the engine does it: on
Windows and Linux the words turn white, so the field's `hiliteColor` is
`selection`, and on macOS they stay as they are, so it is `row` in the light
appearance. (In a field with a `backgroundColor` of its own they turn into
that color, and not into white.) Both are empty by default, which is the
system's color.

### A page in a browser

The Dictionary and the guides are pages, which take the color from two
variables of
[oxt-accent.css](../../ide/Documentation/html_viewer/css/oxt-accent.css):
`--oxt-ink` for words, and `--oxt-solid` behind white ones. The window gives
them along in the page's address and sets them again on
`ideLookColorChanged`. By default it gives none, and no rule of that file
applies.

### Words in a color of your own

A window that has a color of its own, for instance one for each section, can
ask whether it can be read (`oxtIDEColorContrast`), or for the nearest shade
of it that can (`oxtIDEColorReadable`).

## The chooser

`oxtIDEColorChooser` puts the swatches into a group of any window:

```
oxtIDEColorChooser the long id of group "colors", "24,80,384,220"
```

It needs nothing more from the window: it answers the mouse and the keyboard
and marks the choice, wherever it was made. `oxtIDEColorChooserHeight` says
how high it is for a width, and the fourth parameter makes it a small one.

## Another choice

The choices are one line, `kLooks`, and their two colors are in `lookPair`.
White words have to stand out 5 to 1 from both colors. Everything else is
worked out from the two. A new one also needs its place in `kColumns` of
[the chooser](../../ide/Toolset/palettes/behaviors/oxtidecolorchooser.livecodescript).

## The preferences

- `cIDELookAccent`: the choice's name, or the color itself as `r,g,b` when it
  is one of the user's own. Empty is the default. An IDE from before the
  choice was the whole IDE's knows some of the names, and draws in purple for
  the others.
- `cIDELookOwnColor`: the last color of the user's own, to come back to.

The color of the tool in use has a preference of its own, which is older
(`cToolSelectorColor`, Preferences > Appearance). What the user chose there
stays. The orange that it comes with gives way to the IDE's color, unless that
is the default.

## The tests

| Test | What it holds |
| --- | --- |
| `ide/tests/core/lookcolors.livecodescript` | every choice, and two hundred colors of one's own, can be read; the default is what it was; the names, the preferences, the message |
| `ide/tests/core/lookchooser.livecodescript` | the chooser: what is drawn, the mouse, the keyboard, and its place in the Preferences |
| `ide/tests/core/lookwindows.livecodescript` | the toolbar, the Tools palette, the Inspector, the Script Editor, the Project Browser and the Extension Manager: nothing purple in another color, and by default every control as before |
| `tools/ci/tests/test_dictionary_accent.py` | the Dictionary's pages: what is in the color, and that nothing is by default |
| `tools/ci/ui-tour.livecodescript`, steps `look-accent`, `look-menus` and `look-dictionary` | the same on a real screen, on each system |
| `tools/ci/web-ide-tour.livecodescript` | the menus and the Dictionary of the IDE in a web browser |
| `tests/lcs/core/interface/real-menus-hilite.livecodescript` | the engine's part of the menus, with a real mouse |
