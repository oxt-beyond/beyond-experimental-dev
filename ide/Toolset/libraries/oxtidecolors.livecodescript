script "oxtIDEColors"
-- OXT-Beyond Experimental: the colour of the IDE: the one place that says
-- which colour its windows are drawn in, and every shade made from it.
--
-- The IDE is drawn in two purples, an indigo and a violet. Who would not
-- have purple (richmond62, openxtalk.org p=27245) chooses another colour,
-- or one of their own: View > IDE Color, or Preferences > Appearance. The
-- first version of that choice (0.2.9) gave Home, Learn and the windows
-- in their look another pair of colours and left the rest of the IDE in
-- purple, blue and orange. Here the choice is the whole IDE's: every
-- window asks this library.
--
-- What it promises:
--
--  * With no choice made ("Default") every colour is exactly the one that
--    was there before. Each answer for the default is written down here as
--    a number (lookStock) and nothing is worked out.
--  * Any other choice can be read. White words on "accent" and "accent2"
--    stand out at least 5 to 1, and words in the colour itself at least
--    4.5 to 1 on a page, on a panel and on a faint tint of the colour, in
--    the light appearance and the dark (WCAG 2 asks for 4.5 to 1, and for
--    3 to 1 for a mark). That holds for a colour of one's own as well: one
--    that is too light or too dark is made darker or lighter, in its own
--    hue, until it does (lookOwnPair).
--
-- What a window does with it:
--
--  * it asks for a colour by what it is for, with what it knows about the
--    desktop: oxtIDELookColor("soft", tDark). The names are at lookMake;
--  * it hears of another choice by oxtIDESubscribe "ideLookColorChanged"
--    (the choice's name is the parameter) and draws itself again. A window
--    in the look of Learn that calls lkFollowAppearance does not need to:
--    the kit sends it lkAppearanceChanged, as when the desktop turns dark;
--  * it offers the choice itself with the chooser, oxtIDEColorChooser.
--
-- docs/development/ide-colors.md is the page about it, and
-- ide/tests/core/lookcolors.livecodescript holds it to what it promises.

-- The choices, in the order they are shown. "Default" is the purple
constant kLooks = "Default,Blue,Sky,Teal,Green,Gold,Orange,Red,Rose,Pink,Grey"
-- The choice that is a colour of the user's own, which the preference
-- cIDELookAccent keeps as the colour itself ("r,g,b": an IDE from before
-- knows no such choice, and draws in purple)
constant kOwnLook = "Own"

-- White words on a button, and words in the colour on a page
constant kWhiteRatio = 5
constant kInkRatio = 4.5
-- (in the dark, where words in a colour look dimmer than the numbers say)
constant kDarkInkRatio = 5.5
-- No colour of one's own is darker than this against white: a button in it
-- is still told from a dark panel
constant kDeepestRatio = 8.5
-- A black picture on the colour behind it (on the orange it is 9)
constant kBackRatio = 7

-- The page and the panels that the colour is read on, as the Learn kit has
-- them (lkColor's "panel" and "bg")
constant kLightPanel = "255,255,255"
constant kLightPage = "241,245,249"
constant kDarkPanel = "30,41,59"
constant kDarkPage = "16,22,36"
-- The darkest that a palette is where the desktop is light, and the lightest
-- where it is dark: the window colour of macOS, Windows and the GTK themes
constant kLightPalette = "223,223,223"
constant kDarkPalette = "66,66,66"
-- The top of the Tools palette, and the palette itself where the desktop is
-- light (its tmColor)
constant kLightHead = "15,23,42"
constant kDarkHead = "2,6,23"
constant kLightTools = "226,232,240"
-- A list's row where the desktop is dark (oxtIDEColor's
-- "dataView_themedRowColor")
constant kDarkRow = "30,30,30"

-- What the preference was when the choice was read from it (empty is a
-- value of it too, so sRead says whether it has been read), the choice, its
-- two colours, and its shades in the light appearance and the dark
local sRead, sPreference, sLook, sPair, sShades
-- The brightness of each of the 256 values of red, green and blue (WCAG)
local sLinear

-- (older scripts call the handlers by names that begin with "rev")
alias "rev*" for "oxt*"

on extensionInitialize
   if the target is not me then
      pass extensionInitialize
   end if
   set the _ideoverride of me to true
   if the long id of me is not among the lines of the backScripts then
      insert the script of me into back
   end if
end extensionInitialize

on extensionFinalize
   if the target is not me then
      pass extensionFinalize
   end if
   remove the script of me from back
end extensionFinalize

################################################################################
#
# The choice
#

/**
The colours the IDE can be drawn in.

Returns: the names of the choices, separated by commas, in the order they
are shown. The first, "Default", is the IDE's purple. A colour of the
user's own is a choice too, and is not in the list.
*/
function oxtIDELookAccents
   return kLooks
end oxtIDELookAccents

/**
The colour the IDE is drawn in.

Returns: one of the names of <oxtIDELookAccents>, or "Own" for a colour of
the user's own.
*/
function oxtIDELookAccent
   lookRead
   return sLook
end oxtIDELookAccent

/**
Draws the IDE in another colour, and keeps the choice.

Parameters:
pName: a name of <oxtIDELookAccents> ("Purple" and empty are the
"Default", and "Gray" is "Grey"), a colour of the user's own as "r,g,b" or
"#rrggbb", or "Own" for the last such colour.

Returns (result): empty, or why the name was refused.

Description:
The open windows are told by the message ideLookColorChanged, sent once the
script that made the choice has ended: a window is often built again, and
what was clicked with it.
*/
command oxtIDESetLookAccent pName
   local tValue
   put word 1 to -1 of pName into pName
   if pName is empty or pName is "Purple" then
      put "Default" into pName
   else if pName is "Gray" then
      put "Grey" into pName
   end if
   if pName is kOwnLook then
      put oxtIDELookOwnColor() into pName
      if pName is empty then
         return "no color of your own has been chosen yet"
      end if
   end if
   put lookColor(pName) into tValue
   if tValue is not empty then
      -- (the last one is remembered when another choice is made)
      oxtIDESetPreference "cIDELookOwnColor", tValue
   else if pName is among the items of kLooks then
      if pName is not "Default" then
         put item itemOffset(pName, kLooks) of kLooks into tValue
      end if
   else
      return "there is no such color choice:" && pName
   end if
   if oxtIDEGetPreference("cIDELookAccent") is tValue then
      return empty
   end if
   oxtIDESetPreference "cIDELookAccent", tValue
   send "ideMessageSend" && quote & "ideLookColorChanged" & quote & "," & quote & oxtIDELookAccent() & quote \
         to stack "revIDELibrary" in 0 milliseconds
   return empty
end oxtIDESetLookAccent

/**
Asks for a colour of the user's own, with the desktop's own window for it,
and draws the IDE in that.

Returns (result): "cancel" when none was chosen, and otherwise empty.
*/
command oxtIDEChooseLookColor
   local tColor
   put oxtIDELookOwnColor() into tColor
   if tColor is empty then
      put line 1 of oxtIDELookSwatch(oxtIDELookAccent()) into tColor
   end if
   answer color with tColor
   if the result is "cancel" or lookColor(it) is empty then
      return "cancel"
   end if
   oxtIDESetLookAccent it
   return empty
end oxtIDEChooseLookColor

/**
The last colour of the user's own, as it was chosen.

Returns: "r,g,b", or empty when there has been none. It is what the user
picked; the IDE may be drawn in a darker or lighter shade of it, which is
<oxtIDELookSwatch>'s.
*/
function oxtIDELookOwnColor
   return lookColor(oxtIDEGetPreference("cIDELookOwnColor"))
end oxtIDELookOwnColor

/**
A choice's name as the IDE shows it.

Parameters:
pName: a name of <oxtIDELookAccents> or "Own"; empty is the choice made.
*/
function oxtIDELookAccentLabel pName
   if pName is empty then
      put oxtIDELookAccent() into pName
   end if
   switch pName
      case "Default"
         return "Purple"
      case "Grey"
         return "Gray"
      case kOwnLook
         return "Your own"
   end switch
   return pName
end oxtIDELookAccentLabel

/**
The two colours of a choice, to show it by.

Parameters:
pName: a name of <oxtIDELookAccents>, "Own", or a colour as "r,g,b".

Returns: two colours on a line each, or empty for "Own" when there has been
no such colour.
*/
function oxtIDELookSwatch pName
   local tColor, tPair
   if pName is kOwnLook then
      put oxtIDELookOwnColor() into pName
   end if
   put lookColor(pName) into tColor
   if tColor is not empty then
      put lookOwnPair(tColor) into tPair
   else
      put lookPair(pName) into tPair
   end if
   return replaceText(tPair, "\|", return)
end oxtIDELookSwatch

/**
The colour to draw the look's "indigo" or "violet" in.

Returns: a colour, or empty for the look's own (the default choice, or any
other of the look's colours).

Description:
A window that has its own purples to fall back on asks for this. It is
"accent" or "accent2" of <oxtIDELookColor>, but empty for the default.
*/
function oxtIDELookAccentColor pName
   lookRead
   if sLook is "Default" then
      return empty
   end if
   set the itemDelimiter to "|"
   switch pName
      case "indigo"
         return item 1 of sPair
      case "violet"
         return item 2 of sPair
   end switch
   return empty
end oxtIDELookAccentColor

/**
A colour of the IDE, by what it is for.

Parameters:
pUse: what it is for (see the list at lookMake in this script).
pDark (optional boolean): whether it is for the dark appearance; empty is
the desktop's.
pStock (optional): the colour that the place had before there was a
choice. It is the answer for the default, which is that everything stays as
it was.

Returns: "r,g,b", or empty for a use there is none for.
*/
function oxtIDELookColor pUse, pDark, pStock
   lookRead
   if pStock is not empty and sLook is "Default" then
      return pStock
   end if
   if pDark is empty then
      put oxtIDEAppearanceIsDark() into pDark
   end if
   put pDark is true into pDark
   if sShades[pDark] is not an array then
      put lookMake(pDark) into sShades[pDark]
   end if
   return sShades[pDark][pUse]
end oxtIDELookColor

/**
A ramp of colours for a gradient, by what it is for.

Parameters:
pUse: "side" for a dark sidebar or header, "banner" for a banner that white
words stand on, "tile" for a small thing: a badge, the tile behind a
window's picture, a bar that fills.
pColor (optional): the colour it runs through instead, for a part of the
IDE that has one of its own (the guides are blue, the examples orange).

Returns: the colours from first to last, separated by "|", which lie evenly
along the gradient. Without pColor, "tile" is empty by default: each
window's tile has purples of its own.

Description:
They are the same in the light appearance and the dark. None of them runs
into purple unless the colour itself is one.
*/
function oxtIDELookRamp pUse, pColor
   local tPair, tKey, tRamp
   lookRead
   put lookColor(pColor) into pColor
   if pColor is empty or pColor is lookItem(1) or pColor is lookItem(2) then
      put sPair into tPair
      put pUse into tKey
      if sLook is "Default" then
         switch pUse
            case "side"
               return "15,23,42|20,24,54|36,27,82"
            case "banner"
               return "67,56,202|124,58,237|219,39,119|249,115,22"
         end switch
         return empty
      end if
   else
      put lookOwnPair(pColor) into tPair
      put pUse && pColor into tKey
   end if
   if sShades["ramp"][tKey] is empty then
      put lookRamp(pUse, tPair) into sShades["ramp"][tKey]
   end if
   return sShades["ramp"][tKey]
end oxtIDELookRamp

/**
The colour that marks the tool in use, and what is chosen in the header of
a palette.

Parameters:
pUse: "mark" for a word or a picture in the colour, or "markBack" for the
colour behind a picture; see lookMake.
pDark (optional boolean): as <oxtIDELookColor>'s.

Returns: the colour chosen for it in Preferences > Appearance. With none
chosen there (it is the orange that the IDE comes with) it is the colour
the IDE is drawn in, when that is not the default, and otherwise the
orange.
*/
function oxtIDEToolSelectorColor pUse, pDark
   local tColor
   put oxtIDEGetPreference("cToolSelectorColor") into tColor
   lookRead
   if sLook is "Default" or (tColor is not empty and tColor is not "255,140,0") then
      return tColor
   end if
   return oxtIDELookColor(pUse, pDark)
end oxtIDEToolSelectorColor

/**
Gives a menu bar, or a pop-up menu, of the IDE the colour that the IDE is
drawn in, for the menu that is open and the item chosen in it.

Parameters:
pMenu: the group that is its window's menubar, or a pop-up menu's button,
as a long id.

Description:
By default a menu has no colour of its own, which is the system's, as it
was before there was a choice. The engine draws those two kinds of menus,
and no others, with their hiliteColor behind what is chosen and with black
or white words on it, when their menuUsesHiliteColor is true. On macOS the menus are the system's own, and keep its
colour.

A window does this for its menu bar when it opens and on
"ideLookColorChanged", and for a pop-up menu just before it pops up.

Example:
oxtIDELookMenu the long id of button "options" of me
popup button "options" of me
*/
command oxtIDELookMenu pMenu
   local tColor
   if not exists(pMenu) then
      exit oxtIDELookMenu
   end if
   put oxtIDELookColor("selection", empty, "none") into tColor
   if tColor is "none" then
      put empty into tColor
   end if
   set the hiliteColor of pMenu to tColor
   -- without this the engine leaves a menu in the system's colour
   set the menuUsesHiliteColor of pMenu to tColor is not empty
end oxtIDELookMenu

################################################################################
#
# The chooser
#

/**
Puts the chooser of the IDE's colour in a group of a window: a swatch for
each choice with its name under it, and one for a colour of the user's own.

Parameters:
pGroup: the group, as its long id. What is in it is taken out.
pRect: where the chooser goes on the card, as a rect. Its height is
<oxtIDEColorChooserHeight>'s for the width.
pInk (optional color): the colour of the names, in a window that draws its
own. With none they are in the colour of any label there.
pSmall (optional boolean): true for a small one, where there is little
room: smaller swatches, with their names as tooltips only. The window says
then which choice is made (<oxtIDELookAccentLabel>).

Returns (result): empty, or what was wrong.

Description:
It looks after itself from then on: it answers the mouse and the keyboard,
and marks the choice made, here or anywhere else. A window that builds
itself again makes the chooser again with the rest.

Example:
oxtIDEColorChooser the long id of group "colors", "24,80,384,220"
*/
command oxtIDEColorChooser pGroup, pRect, pInk, pSmall
   if word 1 of pGroup is not "group" or not exists(pGroup) then
      return "there is no such group:" && pGroup
   end if
   set the behavior of pGroup to the long id of stack "oxtIDEColorChooser"
   dispatch "oxtColorChooserDraw" to pGroup with pRect, pInk, pSmall
   return empty
end oxtIDEColorChooser

/**
How high the chooser is in a given width.

Parameters:
pWidth: the width there is, in points. From 672 the choices are in one
row, and from 336 in two; a narrower chooser has more. A small one has
them in one row from 384, and in two from 192.
pSmall (optional boolean): true for a small one.

Returns: the height, in points.
*/
function oxtIDEColorChooserHeight pWidth, pSmall
   dispatch function "oxtColorChooserHeight" to stack "oxtIDEColorChooser" with pWidth, pSmall
   return the result
end oxtIDEColorChooserHeight

################################################################################
#
# Colours that can be read
#

/**
How far two colours stand out from each other.

Returns: the contrast ratio of WCAG 2, from 1 (the same) to 21 (black on
white), or 0 when one of them is not a colour as "r,g,b".
*/
function oxtIDEColorContrast pOne, pOther
   local tOne, tOther
   if lookColor(pOne) is empty or lookColor(pOther) is empty then
      return 0
   end if
   put lookLuminance(pOne) + 0.05 into tOne
   put lookLuminance(pOther) + 0.05 into tOther
   return max(tOne, tOther) / min(tOne, tOther)
end oxtIDEColorContrast

/**
A colour that can be read.

Parameters:
pColor: the colour, as "r,g,b".
pGrounds: what is behind it: a colour, or several on a line each.
pRatio (optional number): how far it must stand out from each of them;
empty is 4.5, which words need.

Returns: pColor when it can be read on all of them. Otherwise the nearest
shade of it, in its own hue, that can: darker on a light ground, lighter on
a dark one.
*/
function oxtIDEColorReadable pColor, pGrounds, pRatio
   if lookColor(pColor) is empty then
      return pColor
   end if
   if pRatio is not a number then
      put kInkRatio into pRatio
   end if
   return lookReadable(pColor, pGrounds, pRatio)
end oxtIDEColorReadable

################################################################################
#
# The colours
#

-- The two colours of a choice: the first for what is pressed and marked,
-- the second beside it, a little further round the colour wheel (the
-- default's are an indigo and a violet, Tailwind CSS's 600). White words
-- are read on both, at kWhiteRatio or better
private function lookPair pName
   switch pName
      case "Default"
         return "79,70,229|124,58,237"
      case "Blue"
         return "37,99,235|2,110,180"
      case "Sky"
         return "0,110,168|14,116,144"
      case "Teal"
         return "15,118,110|14,116,144"
      case "Green"
         return "21,128,61|4,120,87"
      case "Gold"
         return "150,98,0|166,82,9"
      case "Orange"
         return "194,65,12|180,83,9"
      case "Red"
         return "200,32,32|190,18,60"
      case "Rose"
         return "215,25,68|190,24,93"
      case "Pink"
         return "190,24,140|162,28,175"
      case "Grey"
         return "71,85,105|88,103,126"
   end switch
   return empty
end lookPair

-- A colour of the user's own as such a pair: itself, made darker until
-- white words are read on it or lighter until it shows on a dark panel,
-- and the same colour a little further round the wheel. A grey has no
-- place on the wheel: its second colour is a darker grey
private function lookOwnPair pColor
   local tOne, tTwo, tHue, tSat, tLight
   put lookBetween(pColor) into tOne
   lookSplit tOne, tHue, tSat, tLight
   if tSat < 0.1 then
      put lookMix(tOne, "0,0,0", 0.12) into tTwo
   else
      put lookBetween(lookJoin(tHue + 19, tSat, tLight)) into tTwo
   end if
   return tOne & "|" & tTwo
end lookOwnPair

-- pColor, or its nearest shade that white words are read on and that is
-- no darker than kDeepestRatio
private function lookBetween pColor
   local tHue, tSat, tLight
   put lookReadable(pColor, "255,255,255", kWhiteRatio) into pColor
   lookSplit pColor, tHue, tSat, tLight
   repeat 100 times
      if oxtIDEColorContrast(pColor, "255,255,255") <= kDeepestRatio then
         exit repeat
      end if
      add 0.01 to tLight
      put lookJoin(tHue, tSat, tLight) into pColor
   end repeat
   return pColor
end lookBetween

-- Every shade of the choice, in the light appearance or the dark:
--
--   accent, accent2     behind white words: a button, a badge, a bar
--   accentHover,        the same with the pointer on it
--     accent2Hover
--   accentPress,        the same, pressed: a little darker
--     accent2Press
--   accentInk,          words and pictures in the colour, on a page, on a
--     accent2Ink        panel and on a faint tint of it
--   soft                behind what is on in a toolbar or a palette: a
--                       faint tint
--   softPress           the same, pressed
--   softInk             the picture on those, or the line round them
--   tint                behind a paragraph of plain words: fainter still
--   solid               behind a light picture of what is on, where a tint
--                       would not do
--   mark                a word or a picture that is chosen, straight on a
--                       palette
--   markBack            behind a picture that is black in the one
--                       appearance and white in the other
--   head, headTile      behind the pale pictures at the top of the Tools
--                       palette, and the strip there that Run and Edit
--                       are on
--   hover               behind a picture of the Tools palette that the
--                       pointer is on
--   selection,          behind a chosen row of a list, and its words
--     selectionText
--   row                 behind a chosen or ticked row whose words stay as
--                       they are: dark on a light row, light on a dark one
--   badge               behind the white number in a row of a list, chosen
--                       or not
--
-- From "tint" on, and the pressed ones, each place had colours of its own,
-- purple, blue, orange and red: for the default, a place gives its own as
-- oxtIDELookColor's pStock
private function lookMake pDark
   local tShades, tOne, tTwo
   if sLook is "Default" then
      return lookStock(pDark)
   end if
   put lookItem(1) into tOne
   put lookItem(2) into tTwo
   put tOne into tShades["accent"]
   put tTwo into tShades["accent2"]
   put lookHover(tOne) into tShades["accentHover"]
   put lookHover(tTwo) into tShades["accent2Hover"]
   put lookMix(tOne, "0,0,0", 0.14) into tShades["accentPress"]
   put lookMix(tTwo, "0,0,0", 0.14) into tShades["accent2Press"]
   put lookInk(tOne, pDark) into tShades["accentInk"]
   put lookInk(tTwo, pDark) into tShades["accent2Ink"]
   if pDark then
      put lookMix("0,0,0", tOne, 0.42) into tShades["soft"]
      put lookMix("0,0,0", tOne, 0.54) into tShades["softPress"]
      put lookReadable(lookMix(tOne, "255,255,255", 0.4), \
            tShades["soft"] & return & tShades["softPress"] & return & kDarkPanel, kInkRatio) into tShades["softInk"]
      put lookReadable(lookMix(tOne, "255,255,255", 0.4), kDarkPalette, kInkRatio) into tShades["mark"]
      put lookMix(kDarkPanel, tOne, 0.26) into tShades["tint"]
      put lookMix(kDarkRow, tOne, 0.6) into tShades["row"]
      put lookMix(kDarkHead, tOne, 0.22) into tShades["head"]
      put lookMix(kDarkHead, tOne, 0.05) into tShades["headTile"]
      put lookMix(kDarkPanel, tOne, 0.3) into tShades["hover"]
   else
      put lookMix("255,255,255", tOne, 0.16) into tShades["soft"]
      put lookMix("255,255,255", tOne, 0.28) into tShades["softPress"]
      put lookReadable(tOne, tShades["softPress"], kInkRatio) into tShades["softInk"]
      put lookReadable(tOne, kLightPalette, kInkRatio) into tShades["mark"]
      put lookMix("255,255,255", tOne, 0.06) into tShades["tint"]
      put tShades["softPress"] into tShades["row"]
      put lookMix(kLightHead, tOne, 0.3) into tShades["head"]
      put lookMix(kLightHead, tOne, 0.06) into tShades["headTile"]
      put lookMix(kLightTools, tOne, 0.2) into tShades["hover"]
   end if
   put tOne into tShades["solid"]
   put lookReadable(tOne, "0,0,0", kBackRatio) into tShades["markBack"]
   put tOne into tShades["selection"]
   put "255,255,255" into tShades["selectionText"]
   put lookMix(tOne, "0,0,0", 0.3) into tShades["badge"]
   return tShades
end lookMake

-- The same for the default, which is what every window had before: the
-- Learn kit's two purples and what it made of them (lkButton, lkAccentInk),
-- and the modern toolbar's and Tools palette's purple tints
private function lookStock pDark
   local tShades
   put "79,70,229" into tShades["accent"]
   put "124,58,237" into tShades["accent2"]
   put "107,100,233" into tShades["accentHover"]
   put "145,90,240" into tShades["accent2Hover"]
   if pDark then
      put "149,144,239" into tShades["accentInk"]
      put "176,137,244" into tShades["accent2Ink"]
      put "46,16,101" into tShades["soft"]
      put "59,25,128" into tShades["softPress"]
      put "167,139,250" into tShades["softInk"]
   else
      put "79,70,229" into tShades["accentInk"]
      put "124,58,237" into tShades["accent2Ink"]
      put "237,233,254" into tShades["soft"]
      put "221,214,254" into tShades["softPress"]
      put "124,58,237" into tShades["softInk"]
   end if
   put "124,58,237" into tShades["solid"]
   return tShades
end lookStock

-- The colours of a gradient for pUse (oxtIDELookRamp) through a pair of
-- colours
private function lookRamp pUse, pPair
   local tOne, tTwo, tHue, tSat, tLight, tSpan, tThird, tFourth
   set the itemDelimiter to "|"
   put item 1 of pPair into tOne
   put item 2 of pPair into tTwo
   set the itemDelimiter to comma
   if pUse is "side" then
      return "15,23,42|" & lookMix("15,23,42", tOne, 0.08) & "|" & lookMix("15,23,42", tOne, 0.28)
   end if
   lookSplit tOne, tHue, tSat, tLight
   if tSat < 0.25 then
      -- (a grey stays grey)
      put lookReadable(lookMix(tTwo, "255,255,255", 0.08), "255,255,255", kInkRatio) into tThird
      put lookMix(tTwo, "255,255,255", 0.2) into tFourth
   else
      -- It goes on to the colours that lie beside it: a red and a pink to
      -- orange, an orange and a gold to red and pink, a green to blue and
      -- a blue to green. Who chose one of these may have chosen it because
      -- it is not purple, so they turn back before they come to that
      if tHue < 10 then
         put 26 into tSpan
      else if tHue < 65 then
         put -50 into tSpan
      else if tHue < 200 then
         put 55 into tSpan
      else if tHue < 240 then
         put -55 into tSpan
      else if tHue < 300 then
         put 75 into tSpan
      else
         put min(65, 384 - tHue) into tSpan
      end if
      -- (the banner's words end where its third colour begins)
      put lookReadable(lookJoin(tHue + tSpan * 0.7, 0.75, 0.55), "255,255,255", kInkRatio) into tThird
      put lookReadable(lookJoin(tHue + tSpan, 0.85, 0.55), "255,255,255", 2.8) into tFourth
   end if
   if pUse is "banner" then
      return lookMix(tOne, "0,0,0", 0.15) & "|" & tTwo & "|" & tThird & "|" & tFourth
   end if
   if pUse is "tile" then
      return tOne & "|" & tThird
   end if
   return empty
end lookRamp

-- The first or the second colour of the choice
private function lookItem pWhich
   set the itemDelimiter to "|"
   return item pWhich of sPair
end lookItem

-- A button's colour with the pointer on it: a little lighter, as the Learn
-- kit's buttons are, or darker where the white words would be lost
private function lookHover pColor
   local tHover
   put lookMix(pColor, "255,255,255", 0.16) into tHover
   if oxtIDEColorContrast(tHover, "255,255,255") < kInkRatio then
      put lookMix(pColor, "0,0,0", 0.14) into tHover
   end if
   return tHover
end lookHover

-- The colour as words and pictures have it, on the page, on a panel and on
-- a panel tinted with it, as far as the Learn kit tints one that words
-- stand on (lkTint's 0.12)
private function lookInk pColor, pDark
   if pDark then
      return lookReadable(lookMix(pColor, "255,255,255", 0.4), \
            kDarkPanel & return & kDarkPage & return & lookMix(kDarkPanel, pColor, 0.216), kDarkInkRatio)
   end if
   return lookReadable(pColor, \
         kLightPanel & return & kLightPage & return & lookMix(kLightPanel, pColor, 0.12), kInkRatio)
end lookInk

################################################################################
#
# The preference
#

-- The choice, read from the preference when it is not what was last read:
-- whoever changes it (a profile of another version, Preferences, a plugin),
-- what is answered here is never the old one
private command lookRead
   local tPreference, tColor
   put oxtIDEGetPreference("cIDELookAccent") into tPreference
   if sRead is true and tPreference is sPreference then
      exit lookRead
   end if
   put lookColor(tPreference) into tColor
   if tColor is not empty then
      put kOwnLook into sLook
      put lookOwnPair(tColor) into sPair
   else if tPreference is not empty and tPreference is among the items of kLooks then
      put item itemOffset(tPreference, kLooks) of kLooks into sLook
      put lookPair(sLook) into sPair
   else
      put "Default" into sLook
      put lookPair(sLook) into sPair
   end if
   put empty into sShades
   put tPreference into sPreference
   put true into sRead
end lookRead

################################################################################
#
# Arithmetic
#

-- "r,g,b" of a colour given so or as "#rrggbb"; empty for anything else
-- (a colour's name too: no colour of the IDE is given by one)
private function lookColor pColor
   local tOut, tItem
   if char 1 of pColor is "#" then
      if not matchText(pColor, "^#[0-9A-Fa-f]{6}$") then
         return empty
      end if
      return baseConvert(char 2 to 3 of pColor, 16, 10) & comma & baseConvert(char 4 to 5 of pColor, 16, 10) & comma & \
            baseConvert(char 6 to 7 of pColor, 16, 10)
   end if
   if the number of items of pColor is not 3 then
      return empty
   end if
   repeat for each item tItem in pColor
      put word 1 to -1 of tItem into tItem
      if not matchText(tItem, "^[0-9]{1,3}$") or tItem > 255 then
         return empty
      end if
      put tItem + 0 & comma after tOut
   end repeat
   delete char -1 of tOut
   return tOut
end lookColor

private function lookMix pFrom, pTo, pAmount
   local tOut, tItem
   repeat with tItem = 1 to 3
      put round(item tItem of pFrom + (item tItem of pTo - item tItem of pFrom) * pAmount) into item tItem of tOut
   end repeat
   return tOut
end lookMix

-- How bright a colour is: 0 for black, 1 for white (WCAG's relative
-- luminance)
private function lookLuminance pColor
   local tValue, tShare
   if sLinear is not an array then
      repeat with tValue = 0 to 255
         put tValue / 255 into tShare
         if tShare <= 0.03928 then
            put tShare / 12.92 into sLinear[tValue]
         else
            put ((tShare + 0.055) / 1.055) ^ 2.4 into sLinear[tValue]
         end if
      end repeat
   end if
   return 0.2126 * sLinear[item 1 of pColor] + 0.7152 * sLinear[item 2 of pColor] + 0.0722 * sLinear[item 3 of pColor]
end lookLuminance

-- pColor as it is when it stands out pRatio to one from each of pGrounds
-- (a line each), and otherwise made darker or lighter until it does. Black
-- or white when no shade of it can
private function lookReadable pColor, pGrounds, pRatio
   local tHue, tSat, tLight, tStep
   if lookStandsOut(pColor, pGrounds, pRatio) then
      return pColor
   end if
   -- (at 0.18 black and white stand out as far as each other)
   if lookLuminance(line 1 of pGrounds) > 0.18 then
      put -0.01 into tStep
   else
      put 0.01 into tStep
   end if
   lookSplit pColor, tHue, tSat, tLight
   repeat 100 times
      add tStep to tLight
      if tLight <= 0 then
         return "0,0,0"
      end if
      if tLight >= 1 then
         return "255,255,255"
      end if
      put lookJoin(tHue, tSat, tLight) into pColor
      if lookStandsOut(pColor, pGrounds, pRatio) then
         exit repeat
      end if
   end repeat
   return pColor
end lookReadable

private function lookStandsOut pColor, pGrounds, pRatio
   local tGround, tOne, tOther
   put lookLuminance(pColor) + 0.05 into tOne
   repeat for each line tGround in pGrounds
      put lookLuminance(tGround) + 0.05 into tOther
      if max(tOne, tOther) / min(tOne, tOther) < pRatio then
         return false
      end if
   end repeat
   return true
end lookStandsOut

-- A colour's place on the wheel (0 to 360), how strong it is and how light
-- (0 to 1)
private command lookSplit pColor, @rHue, @rSat, @rLight
   local tR, tG, tB, tMost, tLeast, tSpan
   put item 1 of pColor / 255 into tR
   put item 2 of pColor / 255 into tG
   put item 3 of pColor / 255 into tB
   put max(tR, tG, tB) into tMost
   put min(tR, tG, tB) into tLeast
   put tMost - tLeast into tSpan
   put (tMost + tLeast) / 2 into rLight
   put 0 into rHue
   put 0 into rSat
   if tSpan = 0 then
      exit lookSplit
   end if
   if rLight > 0.5 then
      put tSpan / (2 - tMost - tLeast) into rSat
   else
      put tSpan / (tMost + tLeast) into rSat
   end if
   if tMost = tR then
      put (tG - tB) / tSpan into rHue
   else if tMost = tG then
      put (tB - tR) / tSpan + 2 into rHue
   else
      put (tR - tG) / tSpan + 4 into rHue
   end if
   multiply rHue by 60
   if rHue < 0 then
      add 360 to rHue
   end if
end lookSplit

private function lookJoin pHue, pSat, pLight
   local tChroma, tSector, tMiddle, tBase, tR, tG, tB
   put pHue mod 360 into pHue
   if pHue < 0 then
      add 360 to pHue
   end if
   put (1 - abs(2 * pLight - 1)) * pSat into tChroma
   put pHue / 60 into tSector
   put tChroma * (1 - abs(tSector mod 2 - 1)) into tMiddle
   put pLight - tChroma / 2 into tBase
   put 0 into tR
   put 0 into tG
   put 0 into tB
   switch trunc(tSector)
      case 0
         put tChroma into tR
         put tMiddle into tG
         break
      case 1
         put tMiddle into tR
         put tChroma into tG
         break
      case 2
         put tChroma into tG
         put tMiddle into tB
         break
      case 3
         put tMiddle into tG
         put tChroma into tB
         break
      case 4
         put tMiddle into tR
         put tChroma into tB
         break
      default
         put tChroma into tR
         put tMiddle into tB
   end switch
   return lookByte(tR + tBase) & comma & lookByte(tG + tBase) & comma & lookByte(tB + tBase)
end lookJoin

private function lookByte pShare
   return max(0, min(255, round(pShare * 255)))
end lookByte
