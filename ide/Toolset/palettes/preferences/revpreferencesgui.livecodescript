script "revPreferencesGUI"
-- OXT-Beyond: Preferences, in the look of Home and Learn.
--
-- The window is revSettingsKit's: the sections at the left with a search
-- over all of them, and at the right a page with a row for each setting.
-- What the settings are and do is the stack revPreferencesSettings, beside
-- this file. Here is what the two do not have: when the window opens and
-- closes, and the rows that are more than a switch or a menu (the Script
-- Editor's sample and colors, and the list of everything that is kept).
--
-- This is a new window for the one LiveCode had (revpreferencesgui.rev). It
-- keeps what one knew of it: the stack's name, oxtPrefsGoSection with the
-- old names of the sections, and every preference under its name.

-- The size the window opens at the first time, and its smallest
constant kWidth = 900
constant kHeight = 660
constant kMinWidth = 760
constant kMinHeight = 480
-- How high the rows of its own are
constant kColorsHigh = 196
constant kValuesHigh = 340
-- The sections as the classic window named them, and where that is now
constant kOldNames = "General,general;Files & Memory,files;Appearance,appearance;UI Tweaks,appearance,appearance_inspector;Extras,general,general_start;Object Sizes,objects;Script Editor,editor;Property Profiles,profiles;App Browser,browsers,browsers_app;Project Browser,browsers;Dictionary,dictionary;Mobile Support,mobile;Compatibility,compatibility;Automatic Updates,updates;Updates,updates;Troubleshooting,trouble;Debug Properties,trouble,trouble_values"

-- True while a setting is changed from here, whose message is not news
local sSetting
-- What the sample shows, and what the list of colours was made from
local sSample, sColors
-- The part whose colour is looked at, and the words that are looked for in
-- what is kept
local sPart, sValuesWords

################################################################################
#
# Opening and closing
#

-- (older scripts call the handlers by names that begin with "rev")
alias "rev*" for "oxt*"

on preOpenStack
   oxtIDEUseKit the long id of me, "revSettingsKit"
   -- (the IDE starts without the grid, and takes the setting when a menu is
   -- opened. This window did too before it was made anew: the switch says
   -- what is so, and the first click on it changes something)
   set the grid to oxtIDEGetPreference("cGrid") is true
   set the label of me to "Preferences"
   skTake pwAsk("psSettings"), oxtIDEGetPreference("cPreferencesSection")
   tkOpen oxtIDEGetPaletteRectPreference(the short name of me), kWidth, kHeight, kMinWidth, max(kMinHeight, skLeastHeight())
   skRefresh
end preOpenStack

on openStack
   local tMessage
   tkOpened
   lkEnter "side"
   repeat for each line tMessage in pwAsk("psWatched")
      oxtIDESubscribe tMessage
   end repeat
   select after text of field "sk_search" of me
end openStack

on closeStack
   local tMessage
   skKeep
   repeat for each line tMessage in pwAsk("psWatched")
      oxtIDEUnsubscribe tMessage
   end repeat
   oxtIDESetPreference "cPreferencesSection", skSection()
   pwKeepRect
   tkClosed
   oxtInternal__SavePreferences
end closeStack

on resizeStack
   pwKeepRect
   pass resizeStack
end resizeStack

on moveStack
   pwKeepRect
   pass moveStack
end moveStack

private command pwKeepRect
   if the mode of me is not 0 then
      oxtIDESetPaletteRectPreference the short name of me
   end if
end pwKeepRect

-- What revPreferencesSettings answers
private function pwAsk pFunction, p1, p2
   local tAnswer
   dispatch function pFunction to stack "revPreferencesSettings" with p1, p2
   put the result into tAnswer
   return tAnswer
end pwAsk

-- Goes to a section, by its key or by the name it had in the classic window
command oxtPrefsGoSection pSection
   local tLine, tNames
   put kOldNames into tNames
   replace ";" with return in tNames
   repeat for each line tLine in tNames
      if pSection is item 1 of tLine or pSection is item 2 of tLine then
         skGo item 2 of tLine, item 3 of tLine
         exit repeat
      end if
   end repeat
end oxtPrefsGoSection

-- Something else in the IDE has changed a setting
on idePreferenceChanged
   if sSetting is not true then
      pwLookSoon
   end if
end idePreferenceChanged

on ideLookColorChanged
   if sSetting is not true then
      pwLookSoon
   end if
   -- (the window itself is drawn in it too, which revLearnKit does)
   pass ideLookColorChanged
end ideLookColorChanged

private command pwLookSoon
   local tLine
   repeat for each line tLine in the pendingMessages
      if item 3 of tLine is "pwLook" then
         exit pwLookSoon
      end if
   end repeat
   send "pwLook" to me in 50 milliseconds
end pwLookSoon

on pwLook
   if the mode of me is not 0 then
      skRefresh
   end if
end pwLook

################################################################################
#
# What the kit asks
#

function skGet pKey
   return pwAsk("psValue", pKey)
end skGet

function skDefault pKey
   return pwAsk("psDefault", pKey)
end skDefault

function skSet pKey, pValue
   local tWrong, tError
   put true into sSetting
   try
      put pwAsk("psSet", pKey, pValue) into tWrong
   catch tError
      -- (the window goes on, and says what went wrong)
      put "That did not work:" && line 1 of tError into tWrong
   end try
   put false into sSetting
   if pKey is "editorProgram" and tWrong is empty then
      skSetItems pKey, pwAsk("psItemsOf", pKey)
   end if
   return tWrong
end skSet

command skDo pKey
   local tSays
   put true into sSetting
   put pwAsk("psDo", pKey) into tSays
   put false into sSetting
   if pKey is "resetAll" then
      if tSays is "done" then
         skRestart
         skGo skSection()
         tkRebuild
      end if
      exit skDo
   end if
   if tSays is not empty then
      skSay pKey, tSays
   end if
   skRefresh
end skDo

function skHeight pKey, pWidth
   switch pKey
      case "accent"
         return oxtIDEColorChooserHeight(pWidth, false)
      case "editorSample"
         return min(320, the number of lines of pwAsk("psSample") * pwLineHeight() + 20)
      case "editorColors"
         return kColorsHigh
      case "values"
         return kValuesHigh
   end switch
   return 0
end skHeight

-- Makes what is in a row of its own, or puts it in its place
command skDraw pKey, pGroup, pRect
   local tHome
   put the short name of pGroup into tHome
   switch pKey
      case "accent"
         pwDrawAccent tHome, pRect
         break
      case "editorSample"
         pwDrawSample tHome, pRect
         break
      case "editorColors"
         pwDrawColors tHome, pRect
         break
      case "values"
         pwDrawValues tHome, pRect
         break
   end switch
   skRefreshOwn pKey, pGroup
end skDraw

command skRefreshOwn pKey, pGroup
   switch pKey
      case "editorSample"
         pwShowSample
         break
      case "editorColors"
         pwShowColors
         break
      case "values"
         pwShowValues
         break
   end switch
end skRefreshOwn

on skAction pName, pValue, pNumber
   local tColor, tWrong
   switch pName
      case "own_parts"
         put line 1 of pValue into sPart
         pwShowPart
         break
      case "own_swatch"
      case "own_choose"
         put pwColorOf(sPart) into tColor
         if tColor is empty then
            answer color
         else
            answer color with tColor
         end if
         if it is not empty then
            put true into sSetting
            put pwAsk("psSetColor", sPart, it) into tWrong
            put false into sSetting
            skSay "editorColors", tWrong
            skRefresh
         end if
         break
      case "own_first"
         put true into sSetting
         put pwAsk("psResetColors") into tWrong
         put false into sSetting
         skSay "editorColors", tWrong
         skRefresh
         break
      case "own_find"
         put pValue into sValuesWords
         pwShowValues
         break
   end switch
end skAction

-- The window was built again: its own rows are empty
on skRebuilt
   put empty into sSample
   put empty into sColors
   skRefresh
end skRebuilt

################################################################################
#
# The color of the IDE
#

-- The swatches: a chooser that any window can have (oxtIDEColorChooser), in a
-- group of its own. It sets the color, and marks the one that is chosen.
private command pwDrawAccent pHome, pRect
   local tObj
   if there is a group "lookChooser" of me then
      put the long id of group "lookChooser" of me into tObj
      if the width of tObj is item 3 of pRect - item 1 of pRect and the height of tObj is item 4 of pRect - item 2 of pRect then
         set the topLeft of tObj to item 1 to 2 of pRect
         exit pwDrawAccent
      end if
   else
      get lkGroup("lookChooser", pRect, pHome)
      put the long id of group "lookChooser" of me into tObj
   end if
   oxtIDEColorChooser tObj, pRect, lkColor("ink"), false
end pwDrawAccent

################################################################################
#
# The Script Editor's sample and its colors
#

-- How the editor shows a script: its font, its size, its background and the
-- color of words that have none of their own
private function pwEditorLook
   local tLook
   put oxtIDEGetPreference("cScriptEditor,editor,font") into tLook["font"]
   put skGet("editorSize") into tLook["size"]
   put oxtIDEGetPreference("cScriptEditor,editor,backgroundcolor") into tLook["back"]
   if tLook["back"] is among the items of ",default" or tLook["back"] is not a color then
      put "255,255,255" into tLook["back"]
      if oxtIDEAppearanceIsDark() then
         put "30,30,30" into tLook["back"]
      end if
   end if
   put "0,0,0" into tLook["ink"]
   if pwIsDark(tLook["back"]) then
      put "238,238,238" into tLook["ink"]
   end if
   return tLook
end pwEditorLook

private function pwIsDark pColor
   if the number of items of pColor is not 3 then
      return false
   end if
   return item 1 of pColor * 299 + item 2 of pColor * 587 + item 3 of pColor * 114 < 128000
end pwIsDark

private function pwLineHeight
   return round(skGet("editorSize") * 1.36)
end pwLineHeight

private command pwDrawSample pHome, pRect
   local tObj
   if there is no graphic "own_sample_bg" of me then
      put lkBox("own_sample_bg", pRect, "255,255,255", 8, pHome) into tObj
      lkBorder tObj, lkColor("line")
      put lkLabel("own_sample", pRect, empty, 12, "0,0,0", pHome) into tObj
      set the dontWrap of tObj to true
      set the margins of tObj to "12,8,8,4"
      put empty into sSample
   end if
   set the rect of graphic "own_sample_bg" of me to pRect
   set the rect of field "own_sample" of me to item 1 of pRect, item 2 of pRect + 2, item 3 of pRect - 2, item 4 of pRect - 2
end pwDrawSample

private command pwShowSample
   local tLook, tNow, tObj, tError
   if there is no field "own_sample" of me then
      exit pwShowSample
   end if
   put pwEditorLook() into tLook
   put tLook["font"] & return & tLook["size"] & return & tLook["back"] & return & skGet("editorTheme") & return & pwAsk("psColors") into tNow
   if tNow is sSample then
      exit pwShowSample
   end if
   put tNow into sSample
   lock screen
   set the backgroundColor of graphic "own_sample_bg" of me to tLook["back"]
   put the long id of field "own_sample" of me into tObj
   set the textFont of tObj to tLook["font"]
   set the textSize of tObj to tLook["size"]
   set the textHeight of tObj to pwLineHeight()
   set the textColor of tObj to tLook["ink"]
   set the text of tObj to pwAsk("psSample")
   try
      dispatch "oxtSEColorizeField" to stack "revSEUtilities" with tObj, 1, the number of chars of the text of tObj
   catch tError
      -- (the sample is there without its colors)
   end try
   unlock screen
end pwShowSample

-- The list of a script's parts, each in its color, and the color of the one
-- that is chosen
private command pwDrawColors pHome, pRect
   local tX, tTop, tWide
   if there is no field "own_parts" of me then
      tkList "own_parts", pHome
      tkLabel "own_part", empty, 13, "ink", pHome, true
      tkButton "own_swatch", empty, empty, "swatch", pHome, "Choose its color"
      tkButton "own_choose", "Choose a Color" & numToCodepoint(8230), empty, "ghost", pHome
      tkButton "own_first", "Reset Colors", "rotate-ccw", "plain", pHome, "The colors this had before any was chosen"
      put empty into sColors
      if sPart is empty then
         put 1 into sPart
      end if
   end if
   put min(260, (item 3 of pRect - item 1 of pRect) div 2) into tWide
   put item 2 of pRect into tTop
   tkPlace "own_parts", item 1 of pRect, tTop, tWide, item 4 of pRect - tTop
   put item 1 of pRect + tWide + 20 into tX
   tkPlace "own_part", tX, tTop + 14, item 3 of pRect - tX, 20
   tkPlace "own_swatch", tX, tTop + 42, 34, 30
   tkPlace "own_choose", tX + 42, tTop + 42, tkWidth("own_choose"), 30
   tkPlace "own_first", tX - 8, item 4 of pRect - 32, tkWidth("own_first"), 28
end pwDrawColors

private command pwShowColors
   local tColors, tLook, tText, tLine, tNumber, tBack, tInks, tChosen, tObj
   if there is no field "own_parts" of me then
      exit pwShowColors
   end if
   put pwAsk("psColors") into tColors
   put pwEditorLook() into tLook
   if tColors & return & tLook["back"] is sColors then
      exit pwShowColors
   end if
   put tColors & return & tLook["back"] into sColors
   set the itemDelimiter to "|"
   repeat for each line tLine in tColors
      put item 1 of tLine & return after tText
      put item 2 of tLine & return after tInks
   end repeat
   delete the last char of tText
   set the itemDelimiter to comma
   -- the editor's background, unless most of the colors cannot be read on it
   dispatch function "oxtSENamesBackground" to stack "revSEUtilities" with tLook["back"], tInks
   put the result into tBack
   if tBack is not a color then
      put tLook["back"] into tBack
   end if
   dispatch function "oxtSEChosenNameColor" to stack "revSEUtilities" with tBack
   put the result into tChosen
   lock screen
   put "0,0,0" into tLook["ink"]
   if pwIsDark(tBack) then
      put "238,238,238" into tLook["ink"]
   end if
   tkGround "own_parts", tBack, tChosen, tLook["ink"]
   put the long id of field "own_parts" of me into tObj
   if the text of tObj is not tText then
      set the text of tObj to tText
   end if
   put 0 into tNumber
   repeat for each line tLine in tInks
      add 1 to tNumber
      if tLine is a color then
         set the textColor of line tNumber of tObj to tLine
      end if
   end repeat
   tkChoose "own_parts", sPart
   pwShowPart
   unlock screen
end pwShowColors

private command pwShowPart
   set the itemDelimiter to "|"
   tkSetText "own_part", item 1 of line sPart of sColors
   tkSetSwatch "own_swatch", pwColorOf(sPart)
end pwShowPart

private function pwColorOf pPart
   set the itemDelimiter to "|"
   return item 2 of line pPart of sColors
end pwColorOf

################################################################################
#
# Everything that is kept
#

private command pwDrawValues pHome, pRect
   local tObj, tTop
   if there is no field "own_values" of me then
      tkInput "own_find", "Search names and values", "search", pHome, sValuesWords
      tkList "own_values", pHome, empty, true, true
   end if
   put item 2 of pRect into tTop
   tkPlace "own_find", item 1 of pRect, tTop, item 3 of pRect - item 1 of pRect, 30
   tkPlace "own_values", item 1 of pRect, tTop + 38, item 3 of pRect - item 1 of pRect, item 4 of pRect - tTop - 38
   put the long id of field "own_values" of me into tObj
   set the tabStops of tObj to min(300, (item 3 of pRect - item 1 of pRect) * 45 div 100)
end pwDrawValues

private command pwShowValues
   local tText, tObj, tScroll
   if there is no field "own_values" of me then
      exit pwShowValues
   end if
   put pwAsk("psAll", sValuesWords) into tText
   put the long id of field "own_values" of me into tObj
   if the text of tObj is tText then
      exit pwShowValues
   end if
   lock screen
   put the vScroll of tObj into tScroll
   tkSetText "own_values", tText
   set the vScroll of tObj to tScroll
   lkScrollSync "own_values_thumb"
   unlock screen
end pwShowValues
