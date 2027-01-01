script "CoreToolKitPages"
/*
Copyright (C) 2027 OXT-Beyond contributors.

This file is part of OXT-Beyond, a fork of LiveCode Community.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

-- OXT-Beyond: revToolKit, what its larger windows are made of: pages that
-- scroll, places in a sidebar, colour swatches and tiles; where the
-- keyboard is; and that making them tells the rest of the IDE nothing.

constant kKit = "revToolKit"
constant kStack = "TestToolKitPages"

local sLoaded, sTools

on TestSetup
   local tPath, tStack
   put the mainStacks into sLoaded
   put the long id of stack (item 1 to -3 of the filename of this me & "/_toolwindows.livecodescript") into sTools
   insert the script of sTools into back
   put revEnvironmentToolsetPath() & "/palettes/" into tPath
   repeat for each item tStack in "learn/revlearnkit,toolkit/revtoolkit"
      get the number of cards of stack (tPath & tStack & ".livecodescript")
   end repeat
   create invisible stack kStack
   set the script of stack kStack to quotedScript(__Script())
   set the behavior of stack kStack to the long id of stack kKit
   set the defaultStack to kStack
   dispatch "tkOpen" to stack kStack with "100,100,600,500", 500, 400, 440, 300
   set the uTold of stack kStack to empty
end TestSetup

on TestTeardown
   local tStack
   if sTools is not empty then
      remove the script of sTools from back
   end if
   repeat for each item tStack in kStack & ",revToolKit,revLearnKit,TestToolWindows"
      if tStack is among the lines of the mainStacks and tStack is not among the lines of sLoaded then
         lock messages
         delete stack tStack
         unlock messages
      end if
   end repeat
end TestTeardown

-- The window: a sidebar with two places, fields, and a page with the rest
private function __Script
   return "on tkBuild" & return & \
         "tkHeader 'Pages', 'settings'" & return & \
         "tkButton 'first', 'First Place', 'settings', 'nav'" & return & \
         "tkButton 'second', 'Second Place', 'folder', 'nav'" & return & \
         "tkInput 'words', 'Find', 'search'" & return & \
         "tkInput 'several', 'Several lines', empty, empty, empty, true" & return & \
         "tkPage 'page'" & return & \
         "get lkBox('page_ground', lkR(0, 0, 30, 30), empty, 0, 'page')" & return & \
         "tkButton 'tile', empty, 'image', 'tile', 'page'" & return & \
         "tkButton 'other', empty, 'image', 'tile', 'page'" & return & \
         "tkSetTile 'tile', 'A Name.oxtstack', 'folder/of it'" & return & \
         "tkSetTile 'other', 'Another Name that is much longer than there is room for.oxtstack', 'a folder', 'The whole name'" & return & \
         "tkButton 'swatch', empty, empty, 'swatch', 'page', 'A colour'" & return & \
         "tkButton 'low', 'Far Below', empty, 'ghost', 'page'" & return & \
         "tkCheck 'check', 'A box', false, 'page'" & return & \
         "tkLabel 'label', 'A label', 13, 'soft', 'page'" & return & \
         "create button 'stranger' in group 'page'" & return & \
         "set the traversalOn of button 'stranger' to the uCanHaveIt of me is not false" & return & \
         "end tkBuild" & return & \
         "on tkLayout" & return & \
         "tkPlaceHeader the width of me, 200" & return & \
         "tkPlace 'first', 8, 60, 130, 30" & return & \
         "tkPlace 'second', 8, 94, 130, 30" & return & \
         "tkPlace 'words', 150, 60, 200, 30" & return & \
         "tkPlace 'several', 150, 94, 200, 50" & return & \
         "get the vScroll of group 'page' of me" & return & \
         "set the vScroll of group 'page' of me to 0" & return & \
         "tkPlace 'page', 150, 150, 340, 240" & return & \
         "tkPlace 'tile', 160, 160, 150, 120" & return & \
         "tkPlace 'other', 320, 160, 150, 120" & return & \
         "tkPlace 'swatch', 160, 300, 46, 26" & return & \
         "tkPlace 'check', 160, 340, tkWidth('check'), 22" & return & \
         "tkPlace 'label', 160, 370, 200, 20" & return & \
         "tkPlace 'low', 160, 700, 120, 30" & return & \
         "set the rect of graphic 'page_ground' of me to 150, 150, 480, 750" & return & \
         "set the vScroll of group 'page' of me to it" & return & \
         "tkScrollSync" & return & \
         "end tkLayout" & return & \
         "on tkAction pName, pValue, pNumber" & return & \
         "set the uTold of me to the uTold of me & pName & comma & pValue & return" & return & \
         "end tkAction" & return & \
         "on newButton" & return & \
         "set the uNew of me to the uNew of me + 1" & return & \
         "end newButton" & return & \
         "on newField" & return & \
         "set the uNew of me to the uNew of me + 1" & return & \
         "end newField" & return & \
         "on newGraphic" & return & \
         "set the uNew of me to the uNew of me + 1" & return & \
         "end newGraphic" & return & \
         "on newImage" & return & \
         "set the uNew of me to the uNew of me + 1" & return & \
         "end newImage" & return & \
         "on newGroup" & return & \
         "set the uNew of me to the uNew of me + 1" & return & \
         "end newGroup" & return & \
         "on deleteButton" & return & \
         "set the uGone of me to the uGone of me + 1" & return & \
         "end deleteButton" & return & \
         "on makeNow pMaker, p1, p2, p3, p4, p5" & return & \
         "do pMaker && 'p1, p2, p3, p4, p5'" & return & \
         "end makeNow"
end __Script

private command __Say pName, p1, p2, p3, p4
   set the defaultStack to kStack
   dispatch pName to stack kStack with p1, p2, p3, p4
end __Say

private function __Kit pName, p1, p2, p3
   set the defaultStack to kStack
   dispatch function pName to stack kStack with p1, p2, p3
   return the result
end __Kit

private function __Told
   local tTold
   put line 1 to -1 of the uTold of stack kStack into tTold
   set the uTold of stack kStack to empty
   return tTold
end __Told

-- A picture of pWidth x pHeight pixels, as the data of a PNG
private function __Picture pWidth, pHeight
   local tObj, tData
   set the defaultStack to kStack
   create invisible graphic "test_picture"
   put it into tObj
   set the style of tObj to "rectangle"
   set the filled of tObj to true
   set the lineSize of tObj to 0
   set the backgroundColor of tObj to "200,30,60"
   set the rect of tObj to 0, 0, pWidth, pHeight
   export snapshot from tObj to tData as PNG
   delete tObj
   return tData
end __Picture

-- (each message that an object was made with goes through the whole IDE)
on TestMakingControlsIsQuiet
   local tMaker, tNumber, tBefore, tSecond
   TestAssert "a window that opens tells nobody of its controls", the uNew of stack kStack is empty
   __Say "tkRebuild"
   TestAssert "nor when it makes them again", the uNew of stack kStack is empty and the uGone of stack kStack is empty
   repeat for each word tMaker in "tkButton tkCheck tkMenu tkInput tkLabel tkNotice tkList tkPanel tkPage tkDivider"
      add 1 to tNumber
      -- (the later ones have the name of a group there, or the way it lies)
      switch tMaker
         case "tkList"
         case "tkPanel"
         case "tkPage"
            put empty into tSecond
            break
         case "tkDivider"
            put "down" into tSecond
            break
         default
            put "Words" into tSecond
      end switch
      unlock messages
      put the number of controls of stack kStack into tBefore
      __Say "makeNow", tMaker, "more" & tNumber, tSecond
      TestAssert tMaker && "makes something", the number of controls of stack kStack > tBefore
      TestAssert tMaker && "tells nobody", the uNew of stack kStack is empty
      TestAssert tMaker && "lets messages through afterwards, as before", not the lockMessages
   end repeat
end TestMakingControlsIsQuiet

-- (a window can build with messages locked. The maker is called from one
-- of its own handlers, as "dispatch" from here lets them through)
on TestMessagesStayLocked
   set the script of stack kStack to the script of stack kStack & return & quotedScript("on locked pMaker" & return & \
         "lock messages" & return & "do pMaker && quote & 'again' & quote & comma & 'empty,empty'" & return & \
         "set the uLocked of me to the lockMessages" & return & "unlock messages" & return & "end locked")
   __Say "tkOpen", "100,100,600,500", 500, 400, 440, 300
   __Say "locked", "tkButton"
   TestAssert "after a button", the uLocked of stack kStack is true
end TestMessagesStayLocked

on TestAPlaceInTheSidebar
   local tGround, tDark
   repeat for each item tDark in "false,true"
      __Say "lkSetDark", tDark
      __Say "tkRebuild"
      __Say "tkMark", "second", false
      __Say "tkMark", "first", true
      put "first_bg" into tGround
      TestAssert "the one in front has a box, dark:" && tDark, the blendLevel of graphic tGround of stack kStack is 0 and the lineSize of graphic tGround of stack kStack is 1
      TestAssert "the other has none, dark:" && tDark, the blendLevel of graphic "second_bg" of stack kStack is 100 and the lineSize of graphic "second_bg" of stack kStack is 0
      TestAssert "its words are the brighter ones, dark:" && tDark, contrastOf(the foregroundColor of button "first" of stack kStack, "0,0,0") > \
            contrastOf(the foregroundColor of button "second" of stack kStack, "0,0,0")
      TestAssert "the Tab key goes to the one in front only, dark:" && tDark, the traversalOn of button "first" of stack kStack and not the traversalOn of button "second" of stack kStack
      __Say "tkMark", "first", false
      __Say "tkMark", "second", true
      TestAssert "then to the other, dark:" && tDark, the traversalOn of button "second" of stack kStack and not the traversalOn of button "first" of stack kStack
      TestAssert "whose box it is now, dark:" && tDark, the blendLevel of graphic tGround of stack kStack is 100 and the blendLevel of graphic "second_bg" of stack kStack is 0
      __Say "tkMark", "second", false
   end repeat
   get __Told()
   send "mouseUp" to button "second" of stack kStack
   TestAssert "a click tells the window", __Told() is "second,"
end TestAPlaceInTheSidebar

on TestASwatch
   __Say "tkSetSwatch", "swatch", "10,200,30"
   TestAssert "a colour in numbers", the backgroundColor of graphic "swatch_bg" of stack kStack is "10,200,30"
   __Say "tkSetSwatch", "swatch", "red"
   TestAssert "a colour by name", the backgroundColor of graphic "swatch_bg" of stack kStack is "red"
   __Say "tkSetSwatch", "swatch", empty
   TestAssert "none", the backgroundColor of graphic "swatch_bg" of stack kStack is __Kit("lkColor", "panel")
   __Say "tkSetSwatch", "swatch", "10,200,30"
   __Say "tkSetSwatch", "swatch", "no color"
   TestAssert "what is none is no error", the backgroundColor of graphic "swatch_bg" of stack kStack is __Kit("lkColor", "panel")
   TestAssert "it says what it is for", the toolTip of button "swatch" of stack kStack is "A colour"
   __Say "tkSetSwatch", "swatch", "10,200,30"
   -- (each frame draws it, lit or not)
   __Say "lkApply", "tk_swatch"
   TestAssert "a frame changes nothing of the colour", the backgroundColor of graphic "swatch_bg" of stack kStack is "10,200,30"
   get __Told()
   send "mouseUp" to button "swatch" of stack kStack
   TestAssert "a click tells the window", __Told() is "swatch,"
end TestASwatch

on TestATile
   local tObj
   TestAssert "its name", field "tile_name" of stack kStack is "A Name.oxtstack"
   TestAssert "its words", field "tile_words" of stack kStack is "folder/of it"
   TestAssert "both in the tool tip", the toolTip of button "tile" of stack kStack is "A Name.oxtstack" & return & "folder/of it"
   TestAssert "a tool tip of its own", the toolTip of button "other" of stack kStack is "The whole name"
   put the long id of field "other_name" of stack kStack into tObj
   TestAssert "a name without room ends with a mark", the last char of the text of tObj is numToCodepoint(0x2026)
   TestAssert "and has room then", the formattedWidth of tObj <= the width of tObj + 1
   TestAssert "a screen reader has it whole", the label of button "other" of stack kStack begins with "Another Name that is much longer" and the label of button "other" of stack kStack ends with ".oxtstack"
   TestAssert "the button over it draws no words", not the showName of button "other" of stack kStack
   get __Told()
   send "mouseUp" to button "tile" of stack kStack
   TestAssert "a click tells the window", __Told() is "tile,"
end TestATile

on TestThePictureOfATile
   local tGround, tObj, tSize, tRect
   put the rect of graphic "tile_ground" of stack kStack into tGround
   put the long id of image "tile_picture" of stack kStack into tObj
   TestAssert "a tile begins with its icon", the visible of image "tile_icon" of stack kStack and not the visible of tObj
   repeat for each line tSize in "400,100" & return & "100,400" & return & "40,20"
      __Say "tkSetPicture", "tile", __Picture(item 1 of tSize, item 2 of tSize)
      put the rect of tObj into tRect
      TestDiagnostic tSize & ":" && tRect && "on" && tGround
      TestAssert "of" && tSize & ": the picture is there, and no icon", the visible of tObj and not the visible of image "tile_icon" of stack kStack
      TestAssert "of" && tSize & ": it stays on its ground", item 1 of tRect >= item 1 of tGround and item 2 of tRect >= item 2 of tGround and item 3 of tRect <= item 3 of tGround and item 4 of tRect <= item 4 of tGround
      TestAssert "of" && tSize & ": in its middle", abs((item 1 of tRect + item 3 of tRect) - (item 1 of tGround + item 3 of tGround)) <= 2 and abs((item 2 of tRect + item 4 of tRect) - (item 2 of tGround + item 4 of tGround)) <= 2
      TestAssert "of" && tSize & ": as it was made", abs((the width of tObj / the height of tObj) / (item 1 of tSize / item 2 of tSize) - 1) < 0.1
   end repeat
   TestAssert "a small one is not made larger", the width of tObj is 40 and the height of tObj is 20
   __Say "tkSetPicture", "tile", __Picture(40, 20), "20,10"
   TestAssert "nor than the size that is said", the width of tObj is 20 and the height of tObj is 10
   __Say "tkPlace", "tile", 160, 160, 120, 110
   TestAssert "it moves with the tile", abs(item 1 of the loc of tObj - item 1 of the loc of graphic "tile_ground" of stack kStack) <= 1
   __Say "tkSetPicture", "tile", "no picture at all"
   TestAssert "what is none brings the icon back", not the visible of tObj and the visible of image "tile_icon" of stack kStack
   __Say "tkSetPicture", "tile", __Picture(40, 20)
   __Say "tkSetPicture", "tile", empty
   TestAssert "and so does nothing", not the visible of tObj and the visible of image "tile_icon" of stack kStack
end TestThePictureOfATile

on TestAPage
   local tPage, tLow
   put the long id of group "page" of stack kStack into tPage
   put the long id of button "low" of stack kStack into tLow
   TestAssert "it has room for what is on it", the formattedHeight of tPage >= 600
   TestAssert "it begins at its top", the vScroll of tPage is 0
   __Say "tkReveal", "page", the top of tLow, the bottom of tLow
   TestAssert "what is below is brought up", the vScroll of tPage > 0 and the bottom of tLow <= the bottom of tPage and the top of tLow >= the top of tPage
   get the vScroll of tPage
   __Say "tkRebuild"
   put the long id of group "page" of stack kStack into tPage
   TestAssert "a page that is made again is where it was", the vScroll of tPage is it
   __Say "tkReveal", "page", the top of button "tile" of stack kStack + it, the bottom of button "tile" of stack kStack + it
   TestAssert "and what is above is brought down", the top of button "tile" of stack kStack >= the top of tPage
end TestAPage

-- A page that is not on the window's ground says what color its thumb has
on TestTheThumbOfAPage
   __Say "tkPage", "dark", empty, "1,2,3"
   TestAssert "its own color", the backgroundColor of graphic "dark_thumb" of stack kStack is "1,2,3" and the backgroundColor of graphic "page_thumb" of stack kStack is not "1,2,3"
end TestTheThumbOfAPage

-- A question in the window's look
on TestAsking
   local tSpec, tAnswer
   answerQuestionsWith "Second"
   set the label of stack kStack to "The Window"
   put "Which one?" into tSpec["heading"]
   put "There are two." into tSpec["text"]
   put "First" & return & "Second" into tSpec["buttons"]
   put "First" into tSpec["cancel"]
   set the defaultStack to kStack
   dispatch function "tkAsk" to stack kStack with tSpec
   put the result into tAnswer
   TestAssert "the button that was chosen", tAnswer is "Second"
   TestAssert "what was asked", questionAsked("heading") is "Which one?" and questionAsked("text") is "There are two." and questionAsked("buttons") is ("First" & return & "Second") and questionAsked("cancel") is "First"
   TestAssert "the window's name is its title", questionAsked("title") is "The Window"
   put "Another" into tSpec["title"]
   dispatch function "tkAsk" to stack kStack with tSpec
   TestAssert "if it has none of its own", questionAsked("title") is "Another"
   answerNoMore
end TestAsking

on TestWhatIsOnAPage
   TestAssert "its controls, in the order in which they were made", __Kit("tkIn", "page") is \
         "tile" & return & "other" & return & "swatch" & return & "low" & return & "check" & return & "label"
   TestAssert "a page that there is not has none", __Kit("tkIn", "nowhere") is empty
end TestWhatIsOnAPage

on TestWhatCanHaveTheKeyboard
   local tName
   repeat for each item tName in "words,several,tile,swatch,low,check"
      TestAssert tName && "can", __Kit("tkCanFocus", tName)
   end repeat
   TestAssert "a label cannot", not __Kit("tkCanFocus", "label")
   TestAssert "what there is not is not seen", __Kit("tkVisible", "nothing") is false and __Kit("tkVisible", "label") is true
   TestAssert "nor what there is not", not __Kit("tkCanFocus", "nothing")
   repeat for each item tName in "words,low,check"
      __Say "tkEnable", tName, false
      TestAssert tName && "cannot while it is off", not __Kit("tkCanFocus", tName)
      __Say "tkEnable", tName, true
      TestAssert tName && "can when it is on again", __Kit("tkCanFocus", tName)
      __Say "tkShow", tName, false
      TestAssert tName && "cannot while it is hidden", not __Kit("tkCanFocus", tName)
      __Say "tkShow", tName, true
   end repeat
end TestWhatCanHaveTheKeyboard

-- (as the Tab key does: what is typed then takes the place of what is there)
on TestTheTabKeySelectsWhatIsInAField
   __Say "tkSetText", "words", "some words"
   __Say "tkSetText", "several", "a line"
   __Say "tkFocus", "words"
   TestAssert "the field has it", the short name of the focusedObject is "words"
   TestAssert "all of it is selected", the selectedText is "some words"
   __Say "tkFocus", "several"
   TestAssert "in one of several lines nothing is", the selectedText is empty and the short name of the focusedObject is "several"
end TestTheTabKeySelectsWhatIsInAField

on TestTheKeyboardStaysWhereItIs
   local tName
   __Say "tkSetText", "words", "some words"
   focus on field "words" of stack kStack
   select char 3 to 5 of field "words" of stack kStack
   __Say "tkRebuild"
   TestAssert "a field that is made again has it", the short name of the focusedObject is "words" and the long id of the focusedObject is the long id of field "words" of stack kStack
   TestAssert "with what was selected", the selectedText is "me "
   select after char 4 of field "words" of stack kStack
   __Say "tkRebuild"
   TestAssert "and with the place of the caret", word 2 of the selectedChunk is 5 and word 4 of the selectedChunk is 4
   repeat for each item tName in "low,tile,check"
      __Say "tkFocus", tName
      TestAssert tName && "has it", the short name of the focusedObject is tName
      __Say "tkRebuild"
      TestAssert tName && "has it when it is made again", the short name of the focusedObject is tName
   end repeat
   __Say "tkFocus", "low"
   TestAssert "a ring is round it", the lineSize of graphic "low_bg" of stack kStack is 2
   __Say "tkRebuild"
   TestAssert "and is round the new one", the lineSize of graphic "low_bg" of stack kStack is 2
   focus on button "tile" of stack kStack
   wait 450 milliseconds with messages
   __Say "tkFocus", "low"
   __Say "tkEnable", "low", false
   __Say "tkRebuild"
   TestAssert "what is off does not get it", the short name of the focusedObject is not "low"
   __Say "tkEnable", "low", true
   -- (a control that the window has from elsewhere, such as a swatch of the
   -- IDE's colors, which draws the window again when it is chosen)
   focus on button "stranger" of stack kStack
   __Say "tkRebuild"
   TestAssert "one that is not the kit's has it again", the short name of the focusedObject is "stranger"
   set the uCanHaveIt of stack kStack to false
   __Say "tkRebuild"
   TestAssert "unless it cannot have it any more", the short name of the focusedObject is not "stranger"
   set the uCanHaveIt of stack kStack to empty
end TestTheKeyboardStaysWhereItIs

on TestTheWordsCanBeRead
   local tDark, tHard
   repeat for each item tDark in "false,true"
      __Say "lkSetDark", tDark
      __Say "tkRebuild"
      __Say "tkMark", "first", true
      -- (a place in the sidebar is on the window's dark side, which this
      -- window has not)
      put wordsHardToRead(kStack) into tHard
      filter lines of tHard without "*Place*"
      if tHard is not empty then TestDiagnostic tHard
      TestAssert "dark:" && tDark, tHard is empty
      TestAssert "a place in the sidebar, dark:" && tDark, contrastOf(the foregroundColor of button "second" of stack kStack, __Kit("lkColor", "side")) >= 4.5 and \
            contrastOf(the foregroundColor of button "first" of stack kStack, __Kit("lkColor", "side2")) >= 4.5
   end repeat
   __Say "lkSetDark", false
   __Say "tkRebuild"
end TestTheWordsCanBeRead
