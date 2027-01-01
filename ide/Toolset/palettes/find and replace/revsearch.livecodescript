script "revSearch"
-- OXT-Beyond: Find and Replace, in the look of Home and Learn.
--
-- It looks for words in names, scripts, texts and properties: of what is
-- selected, a card, a stack, a stack file, every open stack, the stacks of
-- a folder, or in global variables. What it finds is listed with every
-- place, and can be replaced, all of it or some.
--
-- This is a new window for the one LiveCode had (revsearch.rev). The
-- searching and replacing is the stack revSearchStacks; this is its
-- window, and keeps what one knew of the old one: the stack's name; the
-- fields "Search Term", "Replace", "Folder"; the buttons "Search" and
-- "Search In", and the check boxes' names; oxtFeedBack, which the IDE
-- sends when Show IDE Stacks in Lists changes; and where it looks.
--
-- What is new:
--  - It is fast, and one can go on working while it searches, or stop it.
--  - Every place is shown, with the line it is in, and there is what it
--    would be with the words in "Replace" before anything is replaced.
--  - A double click goes to the place itself: the line of the script, the
--    words in the field, the property in the Inspector.
--  - Undo takes a replacement back, styles and all.
--  - Whole words; all stacks in memory; the folders in a folder; only
--    some of what was found (choose several lines).
--  - Nothing that it has to say comes in a dialog.
--  - It remembers its options, its size and its place.
--
-- It is a script-only stack, so it keeps no controls: this script makes
-- them when it opens (see revToolKit).

-- The size the window opens at the first time, and its smallest
constant kWidth = 720
constant kHeight = 660
constant kMinWidth = 640
constant kMinHeight = 540
constant kPad = 12
-- The room inside the panel with the options, that of the words before its
-- fields, and the widths of the menus of where to look
constant kInner = 14
constant kLabelRoom = 60
constant kScopeWidth = 236
constant kCardsWidth = 148
-- The most lines that the entry fields grow to, in a window that is as high
-- as this or higher; for each step that it is lower it is a line less
constant kFieldLines = 4
constant kFieldsRoom = 700
constant kFieldsStep = 50
-- The most objects in the list, and the widths of its first and last column
constant kLines = 5000
constant kTypeWidth = 78
constant kCountWidth = 110
-- How the columns between them share the room, in hundredths, when their
-- words leave some or need more than there is; the least that each of them
-- needs, and the gap after its words; and how many of its longest words are
-- measured
constant kShares = "36,30,34"
constant kLeastColumn = 60
constant kColumnGap = 12
constant kMeasured = 60
-- The part of the two lists' room that is the upper one's, what is between
-- them, and the least that they can be made by dragging
constant kShare = 0.52
constant kBetween = 26
constant kLeastResults = 76
constant kLeastPlaces = 52
-- A list that is written sooner than this is written while its columns are
-- dragged, and a longer one when they are let go
constant kQuickList = 15
-- How long a piece of the search takes, and the first one: a short search
-- is done in it, and nothing flickers. How often the list grows meanwhile.
constant kPiece = 40
constant kFirstPiece = 160
constant kGrowEvery = 300
-- A search that took no longer than this is done again by itself when one
-- of the check boxes is clicked
constant kQuick = 1000

-- Where it can look: the words of the menu, and what fiBegin calls it
constant kScopes = "The current selection,selection;This card,card;This stack,stack;This stack file,file;This stack file and its stack files,stackFiles;-,-;All open stacks,open;All open stack files,openFiles;All stacks in memory,memory;One of the open stack files,named;-,-;All stack files in a folder,folder;-,-;Global variables,globals"
constant kCardChoices = "All cards,;Marked cards only,marked;Unmarked cards only,unmarked"
-- The check boxes for where in an object to look, and for how
constant kPlaceBoxes = "Name,name;Script,script;Field Text,field;Button Contents,button;Custom Properties,custom;All Other Object Properties,other"
constant kHowBoxes = "Case sensitive searching,case;Whole words,whole;Term is a regular expression,pattern;Obey dontSearch properties,obey"

-- Whether a search is going on, the message that will go on with it, when
-- it began, how long the last one took, and when the list last grew; and
-- what the window says while a replacing takes longer
local sSearching, sPending, sBegan, sTook, sGrown, sTelling
-- What was found, a line each as fiTable gives it, in the list's order; the
-- numbers of those in the list, one a line; how many objects these are, in
-- how many places, and how many of the places can still be replaced
local sRows, sShown, sFoundCount, sPlaceCount, sOpenCount
-- The column that the list is sorted by ("2", or "-2" for downwards)
local sSorted
-- The numbers of the objects chosen, one a line; the places of the first
-- of them (fiPlaces), and how many; and whether it is some of these places
-- that the buttons below are for (the list of them was clicked last)
local sChosen, sPlaces, sPlacesShown, sInPlaces
-- The words between the lists, not cut to their room, and where they are
local sInfo, sProblem, sInfoAt
-- True when what is asked for is not what was searched for any more
local sStale
-- The stack that "this stack" is, by its long id, and what the choice in
-- "In" means just now, in words
local sHere, sWhere
-- The pending messages that show the places again and where "this" is
local sPreview, sLook
-- The widths of the list's columns of names, what their words need, and the
-- widths that the user gave them, if any; the words cut to the widths, how
-- long that took, and the message that will cut them anew
local sWidths, sNeeds, sSplit, sCuts, sListTook, sRelist
-- The two lists' room: where it begins, how high it is, and the part of it
-- that the user gave the upper one, if any
local sListsTop, sListsHigh, sShare
-- What to choose in the Script Editor when it has opened a script: line,
-- first and last character
local sGoTo
-- What was ticked and chosen when the window was last open
-- (frReadOptions), and what was in its two fields
local sOptions, sTerm, sWith

################################################################################
#
# Opening and closing
#

on preOpenStack
   local tWords
   put frSelectedWords() into tWords
   oxtIDEUseKit the long id of me, "revToolKit"
   frReadOptions
   put false into sSearching
   set the label of me to "Find and Replace"
   tkOpen oxtIDEGetPaletteRectPreference(the short name of me), kWidth, kHeight, kMinWidth, kMinHeight
   frLookFor tWords
   frLookHere
   frShowScope
   frShowNotice
   frShowState
end preOpenStack

on openStack
   tkOpened
   lkEnter "side"
   frBegin
   oxtIDESubscribe "ideActiveStacksChanged"
   oxtIDESubscribe "ideSelectedObjectChanged"
   oxtIDESubscribe "ideOpenPalette"
end openStack

-- The IDE was asked for this window. When it was open already nothing else
-- says so.
on ideOpenPalette pPalette
   if pPalette is "search" and the mode of me is not 0 then
      frLookFor frSelectedWords()
      frBegin
   end if
end ideOpenPalette

-- The words that are selected in a field, of a stack or of the Script
-- Editor, are what to look for, if they are in one line; not those that are
-- selected in this window itself
private function frSelectedWords
   local tText, tName
   put the selectedText into tText
   if tText is empty or return is in tText or the number of chars of tText > 200 \
         or the focusedObject ends with the long id of me then
      return empty
   end if
   repeat for each item tName in "Search Term,Replace,Folder"
      if there is a field tName of me and the selectedText of field tName of me is not empty then
         return empty
      end if
   end repeat
   return tText
end frSelectedWords

private command frLookFor pWords
   if pWords is not empty and pWords is not the text of field "Search Term" of me then
      tkSetText "Search Term", pWords
      frGrow
      frChanged
   end if
end frLookFor

private command frBegin
   focus on field "Search Term" of me
   select the text of field "Search Term" of me
end frBegin

on closeStack
   frStop
   oxtIDEUnsubscribe "ideActiveStacksChanged"
   oxtIDEUnsubscribe "ideSelectedObjectChanged"
   oxtIDEUnsubscribe "ideOpenPalette"
   frKeepOptions
   frKeepRect
   tkClosed
   frForget
end closeStack

on resizeStack
   frKeepRect
   pass resizeStack
end resizeStack

on moveStack
   frKeepRect
   pass moveStack
end moveStack

private command frKeepRect
   if the mode of me is not 0 and there is a stack "revPreferences" then
      oxtIDESetPaletteRectPreference the short name of me
   end if
end frKeepRect

################################################################################
#
# Its controls
#

on tkBuild
   local tBox
   tkHeader "Find and Replace", "search"
   tkButton "Undo", "Undo", "undo-2", "dark", empty, "Take back what was replaced last"
   -- What to look for, and where
   tkPanel "ask"
   tkLabel "findLabel", "Find", 13, "soft"
   tkInput "Search Term", "What to look for", "search", empty, sTerm, true
   tkButton "Search", "Find", "search", "primary", empty, "Look for it (Return)"
   tkLabel "replaceLabel", "Replace", 13, "soft"
   tkInput "Replace", "What to put in its place, or nothing to take it out", "replace", empty, sWith, true
   tkCheck "Keep Capitals", "Keep Capitals", sOptions["capitals"]
   set the toolTip of button "Keep Capitals" of me to "Put Receipt in the place of Invoice, and receipt in that of invoice"
   tkButton "Replace All", "Replace All", empty, "ghost", empty, "Replace it in everything that is listed"
   tkLabel "inLabel", "In", 13, "soft"
   tkMenu "Search In", frItems(kScopes), frWords(kScopes, sOptions["scope"]), empty, "Where to look"
   tkMenu "Specific Stack", space, empty, empty, "The stack file to look in"
   tkLabel "where", empty, 13, "muted"
   tkMenu "Marked or Unmarked", frItems(kCardChoices), frWords(kCardChoices, sOptions["cards"]), empty, "Which cards to look at"
   tkLabel "folderLabel", "Folder", 13, "soft"
   tkInput "Folder", "The path of a folder", empty, empty, sOptions["folder"]
   tkButton "Choose Folder", empty, "folder-open", "ghost", empty, "Choose a folder"
   tkCheck "Folders In It", "And the folders in it", sOptions["deep"]
   tkLabel "lookLabel", "Look at", 13, "soft"
   frBox "Name", "Name", "The names of objects"
   frBox "Script", "Script", "The scripts of objects"
   frBox "Field Text", "Field Text", "The text in fields"
   frBox "Button Contents", "Button Text", "The text in buttons: the items of menus"
   frBox "Custom Properties", "Custom", "Custom properties and property sets: their names and what they hold"
   frBox "All Other Object Properties", "All Other", "The other properties: labels, tool tips, fonts, colors, file names and so on"
   tkLabel "howLabel", "Options", 13, "soft"
   frBox "Case sensitive searching", "Case Sensitive", "Capital and small letters are not the same"
   frBox "Whole words", "Whole Words", "Only where it is a word of its own"
   frBox "Term is a regular expression", "Regular Expression", "What to look for is a pattern, and \1 in the replacement is what its first ( ) found"
   frBox "Obey dontSearch properties", "Obey dontSearch", "Do not look in cards, groups and fields whose dontSearch is set"
   -- What has to be known (frShowNotice)
   tkNotice "Notice", "triangle-alert"
   tkButton "Save Them", "Save Them", empty, "ghost", empty, "Save the stacks that were changed and are not open"
   tkShow "Notice", false
   tkShow "Save Them", false
   -- What was found
   tkList "Results", empty, empty, true
   tkColumns "Results", "Type" & return & "Name" & return & "Card" & return & "Stack" & return & "Places", true, "2,3"
   tkLabel "Feedback", empty, 13, "muted", empty, false, true
   set the textAlign of field "Feedback" of me to "center"
   tkLabel "Item Info", empty, 12, "ink"
   tkLabel "problem", empty, 12, "bad"
   set the textAlign of field "problem" of me to "right"
   set the rightMargin of field "problem" of me to 6
   tkDivider "Share", "down", empty, "Drag to share the room between the lists (double click to put it back)"
   tkList "Places", empty, empty, true, true
   tkButton "Go There", "Go There", "square-arrow-out-up-right", "ghost", empty, "Go to the place that is chosen (double click)"
   tkButton "Inspect", "Inspect", "sliders-horizontal", "ghost", empty, "Open the Property Inspector on the object that is chosen"
   tkButton "Remove from List", "Remove from List", "list-x", "ghost", empty, "Take what is chosen off the list, so that it is not replaced (Delete)"
   tkButton "Replace in Chosen", "Replace in Chosen", "replace", "ghost", empty, "Replace it only in what is chosen: in these objects, or in these places"
   frWorkIn sInPlaces is true
end tkBuild

-- The controls were made anew, for the other of light and dark: the places
-- have colors in their text
on tkRebuilt
   frWritePlaces
   frShowButtons
end tkRebuilt

-- The buttons at the foot of the window are for the objects that are
-- chosen, or for the places: for what was clicked last
private command frWorkIn pPlaces
   put pPlaces into sInPlaces
   tkInFront "Results", not pPlaces
   tkInFront "Places", pPlaces
end frWorkIn

-- One of the check boxes for where in an object to look, or how
private command frBox pName, pLabel, pTip
   tkCheck pName, pLabel, sOptions[pName]
   set the toolTip of button pName of me to pTip
end frBox

-- The words of a list such as kScopes, one a line
private function frItems pList
   local tPair, tItems
   set the itemDelimiter to ";"
   repeat for each item tPair in pList
      set the itemDelimiter to comma
      put item 1 of tPair & return after tItems
      set the itemDelimiter to ";"
   end repeat
   delete the last char of tItems
   return tItems
end frItems

-- What stands for the words pWords in such a list, and the other way round
private function frValue pList, pWords
   local tPair
   replace ";" with return in pList
   repeat for each line tPair in pList
      if item 1 of tPair is pWords then
         return item 2 of tPair
      end if
   end repeat
   return empty
end frValue

private function frWords pList, pValue
   local tPair
   replace ";" with return in pList
   repeat for each line tPair in pList
      if item 2 of tPair is pValue and item 1 of tPair is not "-" then
         return item 1 of tPair
      end if
   end repeat
   return item 1 of line 1 of pList
end frWords

private function frScope
   return frValue(kScopes, tkChosen("Search In"))
end frScope

on tkLayout
   local tWidth, tHeight, tLeft, tEdge, tRight, tRoom, tTop, tX, tBox, tButtons, tHigh
   if there is no button "Search" of me then
      exit tkLayout
   end if
   put the width of me into tWidth
   put the height of me into tHeight
   -- The header
   put tWidth - kPad - tkWidth("Undo") into tX
   tkPlace "Undo", tX, 11, tkWidth("Undo"), 28
   tkPlaceHeader tWidth, tWidth - tX + 8
   -- What to look for, and what to put there
   put kPad + kInner into tLeft
   put tLeft + kLabelRoom into tEdge
   put tWidth - kPad - kInner into tRight
   put max(tkWidth("Search"), tkWidth("Replace All"), 112) into tButtons
   put tRight - tButtons - 8 - tEdge into tRoom
   put tkHeadHeight() + kPad + 12 into tTop
   put tkLinesHeight("Search Term", frFieldLines()) into tHigh
   tkPlaceBeside "findLabel", tLeft, tTop + 15, kLabelRoom - 6
   tkPlace "Search Term", tEdge, tTop, tRoom, tHigh
   tkPlace "Search", tRight - tButtons, tTop, tButtons, 30
   add tHigh + 6 to tTop
   put tkLinesHeight("Replace", frFieldLines()) into tHigh
   tkPlaceBeside "replaceLabel", tLeft, tTop + 15, kLabelRoom - 6
   put tkWidth("Keep Capitals") into tBox
   tkPlace "Replace", tEdge, tTop, tRoom - tBox - 10, tHigh
   tkPlace "Keep Capitals", tEdge + tRoom - tBox, tTop + 4, tBox, 22
   tkPlace "Replace All", tRight - tButtons, tTop, tButtons, 30
   add tHigh + 6 to tTop
   -- Where
   tkPlaceBeside "inLabel", tLeft, tTop + 14, kLabelRoom - 6
   tkPlace "Search In", tEdge, tTop, kScopeWidth, 28
   put tEdge + kScopeWidth + 8 into tX
   tkPlace "Specific Stack", tX, tTop, tRight - kCardsWidth - 8 - tX, 28
   tkPlaceBeside "where", tX + 2, tTop + 14, tRight - kCardsWidth - 10 - tX
   frSetLabel "where", sWhere
   tkPlace "Marked or Unmarked", tRight - kCardsWidth, tTop, kCardsWidth, 28
   add 28 + 6 to tTop
   if frScope() is "folder" then
      put tkWidth("Folders In It") into tBox
      tkPlaceBeside "folderLabel", tLeft, tTop + 14, kLabelRoom - 6
      tkPlace "Folder", tEdge, tTop, tRight - tBox - 10 - 34 - tEdge, 28
      tkPlace "Choose Folder", tRight - tBox - 10 - 28, tTop, 28, 28
      tkPlace "Folders In It", tRight - tBox, tTop + 3, tBox, 22
      add 28 + 6 to tTop
   end if
   -- What to look at, and how
   add 2 to tTop
   tkPlaceBeside "lookLabel", tLeft, tTop + 11, kLabelRoom - 6
   frPlaceBoxes kPlaceBoxes, tEdge - 3, tTop, tRight
   add 22 + 4 to tTop
   tkPlaceBeside "howLabel", tLeft, tTop + 11, kLabelRoom - 6
   frPlaceBoxes kHowBoxes, tEdge - 3, tTop, tRight
   add 22 + 10 to tTop
   tkPlace "ask", kPad, tkHeadHeight() + kPad, tWidth - 2 * kPad, tTop - tkHeadHeight() - kPad
   add 8 to tTop
   if tkVisible("Notice") then
      put 0 into tX
      if tkVisible("Save Them") then
         put tkWidth("Save Them") into tX
         tkPlace "Save Them", tWidth - kPad - 4 - tX, tTop + 4, tX, 26
         add 10 to tX
      end if
      tkPlace "Notice", kPad, tTop, tWidth - 2 * kPad, 34, tX
      add 34 + 8 to tTop
   end if
   -- What was found: the two lists share the room
   put tWidth - 2 * kPad into tRoom
   put tTop into sListsTop
   put tHeight - kPad - 28 - 8 - tTop - kBetween into sListsHigh
   put frUpperHeight() into tHigh
   tkPlace "Results", kPad, tTop, tRoom, tHigh
   tkPlace "Feedback", kPad + 40, tTop + 22 + max(4, (tHigh - 22) div 2 - 20), tRoom - 80, 40
   frPlaceColumns
   add tHigh to tTop
   tkPlace "Share", kPad, tTop - 3, tRoom, 9
   put tTop + 13 into sInfoAt
   frPlaceInfo
   add kBetween to tTop
   tkPlace "Places", kPad, tTop, tRoom, tHeight - kPad - 28 - 8 - tTop
   -- What can be done with it
   put tHeight - kPad - 28 into tTop
   put kPad into tX
   repeat for each item tBox in "Go There,Inspect,Remove from List"
      tkPlace tBox, tX, tTop, tkWidth(tBox), 28
      add tkWidth(tBox) + 8 to tX
   end repeat
   frPlaceReplace
end tkLayout

-- How high the list of what was found is, of the room for it and the places
private function frUpperHeight
   local tPart
   put sShare into tPart
   if tPart is empty or sListsHigh < kLeastResults + kLeastPlaces then
      put kShare into tPart
   end if
   return max(min(kLeastResults, sListsHigh div 2), min(sListsHigh - kLeastPlaces, round(sListsHigh * tPart)))
end frUpperHeight

-- The line between the lists was dragged to pAt; with pAt empty each of them
-- has what it had to begin with
private command frShare pAt
   if pAt is empty then
      put empty into sShare
   else
      put max(0, min(1, (pAt - 1 - sListsTop) / max(1, sListsHigh))) into sShare
   end if
   lock screen
   tkLayout
   tkScrollSync
   unlock screen
end frShare

-- How many lines the entry fields can grow to: the lists need their room
private function frFieldLines
   return max(1, kFieldLines - ceiling(max(0, kFieldsRoom - the height of me) / kFieldsStep))
end frFieldLines

-- The button at the right foot of the window: its words change with what
-- is chosen
private command frPlaceReplace
   local tWidth
   put tkWidth("Replace in Chosen") into tWidth
   tkPlace "Replace in Chosen", the width of me - kPad - tWidth, the height of me - kPad - 28, tWidth, 28
end frPlaceReplace

-- The line between the lists: what is chosen, and at the right what is
-- wrong with it, if anything (it takes what room it needs, up to half)
private command frPlaceInfo
   local tRoom, tProblem, tObj
   put the width of me - 2 * kPad - 4 into tRoom
   put 0 into tProblem
   put the long id of field "problem" of me into tObj
   if sProblem is not empty then
      put min(tRoom div 2, ceiling(item 1 of measureText(sProblem, tObj, "size")) + 16) into tProblem
   end if
   tkPlaceBeside "Item Info", kPad + 2, sInfoAt, tRoom - tProblem
   tkPlaceBeside "problem", kPad + 2 + tRoom - tProblem, sInfoAt, max(10, tProblem) + 4
   frSetLabel "Item Info", sInfo
   frSetLabel "problem", sProblem
end frPlaceInfo

private command frTellOf pInfo, pProblem
   put pInfo into sInfo
   put pProblem into sProblem
   lock screen
   frPlaceInfo
   unlock screen
end frTellOf

-- A row of check boxes, as wide as their words, with what is left over
-- between them (no more than 18 points)
private command frPlaceBoxes pList, pLeft, pTop, pRight
   local tPair, tSum, tCount, tGap
   replace ";" with return in pList
   put 0 into tSum
   repeat for each line tPair in pList
      add tkWidth(item 1 of tPair) to tSum
      add 1 to tCount
   end repeat
   put min(18, max(2, (pRight - pLeft - tSum) div (tCount - 1))) into tGap
   repeat for each line tPair in pList
      tkPlace item 1 of tPair, pLeft, pTop, tkWidth(item 1 of tPair), 22
      add tkWidth(item 1 of tPair) + tGap to pLeft
   end repeat
end frPlaceBoxes

-- The columns of what was found. Those of the name, the card and the stack
-- are as wide as their words need, when there is room for that: what is
-- left is shared. When there is not enough room, a column that needs less
-- than its share has what it needs, and the others share the rest. Widths
-- that the user gave them stay as they are to each other.
private command frPlaceColumns
   local tRoom, tParts, tWide, tMore, tX, tTabs, tWidths, tAll, i
   put the width of me - 2 * kPad - 10 - kTypeWidth - kCountWidth into tRoom
   put 100 into tParts
   if sSplit is not empty then
      put item 1 of sSplit + item 2 of sSplit + item 3 of sSplit into tAll
      repeat with i = 1 to 3
         put tRoom * item i of sSplit / tAll into tWide[i]
      end repeat
      put 0 into tParts
      put 0 into tRoom
   end if
   put sNeeds is not empty and sSplit is empty into tMore
   repeat while tMore
      put false into tMore
      repeat with i = 1 to 3
         if tWide[i] is empty and item i of sNeeds <= tRoom * item i of kShares / tParts then
            put item i of sNeeds into tWide[i]
            subtract tWide[i] from tRoom
            subtract item i of kShares from tParts
            put true into tMore
         end if
      end repeat
   end repeat
   put kTypeWidth into tX
   put "0," & tX into tTabs
   repeat with i = 1 to 3
      if tParts is 0 then
         add tRoom * item i of kShares / 100 to tWide[i]
      else if tWide[i] is empty then
         put tRoom * item i of kShares / tParts into tWide[i]
      end if
      put round(tX + tWide[i]) - round(tX) & comma after tWidths
      add tWide[i] to tX
      put comma & round(tX) after tTabs
   end repeat
   delete the last char of tWidths
   frSetWidths tWidths
   tkColumnsAt "Results", tTabs, sSorted
end frPlaceColumns

-- The right edge of a column (2, the name's, or 3, the card's) was dragged
-- to pAt, from where the first column begins. The edge beside it gives way.
-- With pAt empty each column is as wide as its words need again.
private command frDragColumn pColumn, pAt
   local tOne, tTwo, tEnd
   if pAt is empty then
      put empty into sSplit
   else
      put item 1 of sWidths into tOne
      put tOne + item 2 of sWidths into tTwo
      put tTwo + item 3 of sWidths into tEnd
      subtract kTypeWidth from pAt
      if pColumn is 2 then
         put max(kLeastColumn, min(pAt, tEnd - 2 * kLeastColumn)) into tOne
         put max(tTwo, tOne + kLeastColumn) into tTwo
      else
         put max(2 * kLeastColumn, min(pAt, tEnd - kLeastColumn)) into tTwo
         put min(tOne, tTwo - kLeastColumn) into tOne
      end if
      put tOne & comma & tTwo - tOne & comma & tEnd - tTwo into sSplit
   end if
   lock screen
   frPlaceColumns
   unlock screen
end frDragColumn

-- The widths of the columns of the name, the card and the stack. The list
-- is written again with its words cut to them: now when that is quick, and
-- otherwise when they have stopped changing.
private command frSetWidths pWidths
   if pWidths is sWidths then
      exit frSetWidths
   end if
   put pWidths into sWidths
   put empty into sCuts
   if sShown is empty then
      exit frSetWidths
   end if
   if sListTook < kQuickList then
      frList
   else if sRelist is empty then
      send "frRelist" to me in 120 milliseconds
      put the result into sRelist
   end if
end frSetWidths

on frRelist
   put empty into sRelist
   if the mode of me is not 0 then
      frList
   end if
end frRelist

################################################################################
#
# Where to look
#

-- The stack that "this stack" is: the front one, unless it is the IDE's
-- and the IDE's stacks are not searched
private function frFrontStack
   local tStack, tError
   put the topStack into tStack
   if tStack is empty or (not frAllStacks() and oxtStackNameIsIDEStack(tStack)) then
      put line 1 of frOpenStacks() into tStack
   end if
   if tStack is empty or there is no stack tStack then
      return empty
   end if
   return the long id of stack tStack
end frFrontStack

-- Whether the IDE's own stacks are searched (Show IDE Stacks in Lists)
private function frAllStacks
   global gREVShowStacks
   return gREVShowStacks is true
end frAllStacks

private function frOpenStacks
   if frAllStacks() then
      return the openStacks
   end if
   return oxtFilterStacksList(the openStacks)
end frOpenStacks

-- The IDE's messages that another stack is in front, or something else is
-- selected (several can come at once)
on ideActiveStacksChanged
   frLookSoon
end ideActiveStacksChanged

on ideSelectedObjectChanged
   frLookSoon
end ideSelectedObjectChanged

-- The IDE's Show IDE Stacks in Lists was changed
on oxtFeedBack
   frLookSoon
end oxtFeedBack

alias "rev*" for "oxt*"

private command frLookSoon
   if sLook is empty then
      send "frLookAgain" to me in 60 milliseconds
      put the result into sLook
   end if
end frLookSoon

on frLookAgain
   put empty into sLook
   if the mode of me is not 0 then
      frLookHere
   end if
end frLookAgain

-- Says which stack, card or objects the choice in "In" means
private command frLookHere
   local tText, tStack, tCount, tObjects
   put frFrontStack() into tStack
   put tStack into sHere
   switch frScope()
      case "selection"
         put the selectedObjects into tObjects
         if tObjects is empty then
            put "Nothing is selected" into tText
         else if the number of lines of tObjects is 1 then
            put frObjectName(tObjects) into tText
         else
            put frMany(the number of lines of tObjects, "object") into tText
         end if
         break
      case "card"
         if tStack is not empty then
            put frObjectName("card id" && the short id of this card of tStack && "of" && tStack) && "of" && the short name of tStack into tText
         end if
         break
      case "stack"
         if tStack is not empty then
            put the short name of tStack into tText
         end if
         break
      case "file"
      case "stackFiles"
         if tStack is not empty then
            put the mainStack of tStack into tText
            put the number of lines of the substacks of stack (the mainStack of tStack) into tCount
            if tCount > 0 then
               put " and" && frMany(tCount, "substack") after tText
            end if
         end if
         break
      case "open"
      case "openFiles"
         put frMany(the number of lines of frOpenStacks(), "stack") into tText
         break
      case "memory"
         if frAllStacks() then
            put frMany(the number of lines of the mainStacks, "stack") into tText
         else
            put frMany(the number of lines of oxtFilterStacksList(the mainStacks), "stack") into tText
         end if
         break
      case "named"
         frListStacks
         break
   end switch
   if tText is empty and frScope() is among the items of "card,stack,file,stackFiles" then
      put "No stack is open" into tText
   end if
   put tText into sWhere
   frSetLabel "where", sWhere
end frLookHere

-- The open stack files, for the menu of them
private command frListStacks
   local tList, tStack, tMain
   set the wholeMatches to true
   repeat for each line tStack in frOpenStacks()
      if there is a stack tStack then
         put the mainStack of stack tStack into tMain
         if tMain is not among the lines of tList then
            put tMain & return after tList
         end if
      end if
   end repeat
   delete the last char of tList
   sort lines of tList
   if tList is empty then
      put "No stack is open" into tList
   end if
   tkSetItems "Specific Stack", tList, tkChosen("Specific Stack")
end frListStacks

-- What belongs to the choice in "In" is shown, and nothing else
private command frShowScope
   local tScope
   put frScope() into tScope
   lock screen
   tkShow "Specific Stack", tScope is "named"
   tkShow "where", tScope is not "named"
   tkShow "Marked or Unmarked", tScope is not among the items of "globals,selection"
   tkShow "folderLabel", tScope is "folder"
   tkShow "Folder", tScope is "folder"
   tkShow "Choose Folder", tScope is "folder"
   tkShow "Folders In It", tScope is "folder"
   frEnableBoxes tScope is not "globals"
   tkLayout
   unlock screen
end frShowScope

-- A global variable has contents and nothing else to look at
private command frEnableBoxes pOn
   local tPair, tList
   put kPlaceBoxes into tList
   replace ";" with return in tList
   repeat for each line tPair in tList
      tkEnable item 1 of tPair, pOn
   end repeat
   tkEnable "Obey dontSearch properties", pOn
end frEnableBoxes

################################################################################
#
# What the user does
#

on tkAction pName, pValue, pNumber
   switch pName
      case "Search"
         if sSearching then
            frStop
            frFinished
         else
            frFind
         end if
         break
      case "Search Term"
         frGrow
         frChanged
         break
      case "Replace"
         frGrow
         frPreviewSoon
         break
      case "Search In"
         frLookHere
         frShowScope
         frChanged
         break
      case "Specific Stack"
      case "Folder"
      case "Folders In It"
      case "Marked or Unmarked"
         frChanged
         break
      case "Choose Folder"
         frChooseFolder
         break
      case "Results"
         if pValue is "sort" then
            frSortBy pNumber
         else if pValue is "open" then
            frGo 1
         else if pValue is "column" then
            frDragColumn item 1 of pNumber, item 2 of pNumber
         else
            frWorkIn false
            frChoose pValue
         end if
         break
      case "Share"
         frShare pNumber
         break
      case "Places"
         if pValue is "open" then
            frGo pNumber
         else
            frWorkIn the hilitedLines of field "Places" of me is not empty
            frShowButtons
         end if
         break
      case "Keep Capitals"
         frPreviewSoon
         break
      case "Go There"
         frGo item 1 of (the hilitedLines of field "Places" of me & ",1")
         break
      case "Inspect"
         frInspect
         break
      case "Remove from List"
         frRemove
         break
      case "Replace in Chosen"
         if sInPlaces then
            frReplace line 1 of sChosen, frChosenPlaces()
         else
            frReplace sChosen
         end if
         break
      case "Replace All"
         frReplace frNumbers()
         break
      case "Undo"
         frUndo
         break
      case "Save Them"
         frSave
         break
      default
         -- (a check box: a search that was quick is done again)
         frChanged
         if sStale and sTook < kQuick then
            frFind
         end if
   end switch
end tkAction

-- The keyboard is in one of the lists now, as after a click in it, also on
-- a line that was chosen already
on tkFocused pName
   if sInPlaces is not (pName is "Places" and the hilitedLines of field "Places" of me is not empty) then
      frWorkIn not sInPlaces
      frShowButtons
   end if
end tkFocused

-- The entry fields grow with their lines
private command frGrow
   local tHigh
   put tkLinesHeight("Search Term", frFieldLines()) & comma & tkLinesHeight("Replace", frFieldLines()) into tHigh
   if tHigh is not the height of graphic "Search Term_bg" of me & comma & the height of graphic "Replace_bg" of me then
      lock screen
      tkLayout
      tkScrollSync
      unlock screen
   end if
end frGrow

-- Return in Find begins the search; in Replace, and with the Shift key, it
-- is a new line. Escape stops a search, or closes the window.
on returnInField
   if the short name of the target is "Replace" or the shiftKey is down then
      pass returnInField
   end if
   if not sSearching then
      frFind
   end if
end returnInField

on enterInField
   if not sSearching then
      frFind
   end if
end enterInField

-- Delete takes what is chosen off the list
on deleteKey
   if frRemoveKey() is false then
      pass deleteKey
   end if
end deleteKey

on backspaceKey
   if frRemoveKey() is false then
      pass backspaceKey
   end if
end backspaceKey

private function frRemoveKey
   if the short name of the target is not among the items of "Results,Places" then
      return false
   end if
   frRemove
   return true
end frRemoveKey

on tkEscape
   if sSearching then
      frStop
      frFinished
      exit tkEscape
   end if
   close this stack of me
end tkEscape

private command frChooseFolder
   answer folder "Choose a folder with stack files" with the text of field "Folder" of me
   if it is not empty then
      tkSetText "Folder", it
      frChanged
   end if
end frChooseFolder

-- What is asked for was changed: what is listed is of another search
private command frChanged
   if sFoundCount > 0 or sTook is a number then
      put true into sStale
   end if
   frShowState
end frChanged

################################################################################
#
# Searching
#

-- Begins a search
private command frFind
   local tWhat, tProblem
   frStop
   frAsk tWhat, tProblem
   if tProblem is empty then
      dispatch function "fiBegin" to stack "revSearchStacks" with tWhat
      put the result into tProblem
   end if
   frClear
   if tProblem is not empty then
      put empty into sTook
      frSay tProblem
      frShowState
      exit frFind
   end if
   put the milliseconds into sBegan
   put sBegan into sGrown
   put true into sSearching
   frWorkOn kFirstPiece
   if sSearching then
      tkSetIcon "Search", "x"
      tkSetLabel "Search", "Stop"
      frShowState
   end if
end frFind

-- What the fields, menus and check boxes ask for, as fiBegin takes it; and
-- what is wrong with it, if anything
private command frAsk @rWhat, @rProblem
   local tPair, tList, tIn
   put the text of field "Search Term" of me into rWhat["for"]
   put frScope() into rWhat["scope"]
   put frAllStacks() into rWhat["all"]
   put kHowBoxes into tList
   replace ";" with return in tList
   repeat for each line tPair in tList
      put the hilite of button (item 1 of tPair) of me into rWhat[item 2 of tPair]
   end repeat
   put kPlaceBoxes into tList
   replace ";" with return in tList
   repeat for each line tPair in tList
      if the hilite of button (item 1 of tPair) of me then
         put item 2 of tPair & comma after tIn
      end if
   end repeat
   delete the last char of tIn
   put tIn into rWhat["in"]
   if rWhat["for"] is not empty and tIn is empty and rWhat["scope"] is not "globals" then
      put "in" into rProblem
   end if
   put frValue(kCardChoices, tkChosen("Marked or Unmarked")) into rWhat["cards"]
   switch rWhat["scope"]
      case "selection"
         put the selectedObjects into rWhat["objects"]
         break
      case "card"
      case "stack"
      case "file"
      case "stackFiles"
         put frFrontStack() into rWhat["stack"]
         break
      case "named"
         if there is a stack tkChosen("Specific Stack") then
            put the long id of stack tkChosen("Specific Stack") into rWhat["stack"]
         end if
         break
      case "folder"
         put the text of field "Folder" of me into rWhat["folder"]
         put the hilite of button "Folders In It" of me into rWhat["deep"]
         break
   end switch
end frAsk

on frWork
   put empty into sPending
   if sSearching is true then
      frWorkOn kPiece
   end if
end frWork

private command frWorkOn pMilliseconds
   dispatch function "fiWork" to stack "revSearchStacks" with pMilliseconds
   if the result is true then
      put false into sSearching
      put the milliseconds - sBegan into sTook
      frFinished
      exit frWorkOn
   end if
   if the milliseconds - sGrown > kGrowEvery then
      frGrowList
      put the milliseconds into sGrown
   end if
   frShowProgress
   send "frWork" to me in 0 milliseconds
   put the result into sPending
end frWorkOn

-- Ends a search that is going on
private command frStop
   if sPending is not empty then
      cancel sPending
      put empty into sPending
   end if
   if sSearching is true then
      put false into sSearching
      put the milliseconds - sBegan into sTook
      dispatch "fiStop" to stack "revSearchStacks"
   end if
end frStop

-- What was found is listed, and the first of it chosen
private command frFinished
   lock screen
   tkProgress
   tkSetIcon "Search", "search"
   tkSetLabel "Search", "Find"
   put false into sStale
   frTake
   frMeasure
   put empty into sShown
   frPlaceColumns
   frShowNotice
   frList
   if sShown is not empty then
      tkChoose "Results", 1
      frChoose 1
   else
      frSay "none"
   end if
   frShowState
   unlock screen
end frFinished

private command frShowProgress
   local tPart, tAt, tCount
   dispatch function "fiProgress" to stack "revSearchStacks"
   put the result into tPart
   tkProgress tPart
   dispatch function "fiAt" to stack "revSearchStacks"
   put the result into tAt
   dispatch function "fiFoundCount" to stack "revSearchStacks"
   put the result into tCount
   tkSay "Looking in" && tAt & ":" && tCount && "found"
end frShowProgress

-- Lets go of what is listed
private command frClear
   put empty into sRows
   put empty into sShown
   put empty into sChosen
   put empty into sPlaces
   put 0 into sPlacesShown
   put 0 into sFoundCount
   put 0 into sPlaceCount
   put 0 into sOpenCount
   put false into sStale
   lock screen
   frWorkIn false
   tkSetText "Results", empty
   tkChoose "Results", empty
   tkSetText "Places", empty
   tkChoose "Places", empty
   frTellOf
   frSetLabel "Feedback", empty
   unlock screen
end frClear

private command frForget
   frClear
   put empty into sTook
   dispatch "fiForget" to stack "revSearchStacks"
end frForget

################################################################################
#
# The list of what was found
#

-- Takes what was found from revSearchStacks, sorted
private command frTake
   local tRow
   dispatch function "fiTable" to stack "revSearchStacks"
   put the result into sRows
   put the number of lines of sRows into sFoundCount
   put 0 into sPlaceCount
   put 0 into sOpenCount
   set the itemDelimiter to tab
   repeat for each line tRow in sRows
      add item 6 of tRow to sPlaceCount
      add item 9 of tRow to sOpenCount
   end repeat
   frSort
end frTake

-- What the columns of the name, the card and the stack need for the words
-- in them; with pKeep no less than they had, so that the columns stay where
-- they are when some of the names are others now
private command frMeasure pKeep
   local tRow, tSeen, tNames, tName, tObj, tWide, tNeeds, i
   put the long id of field "Results" of me into tObj
   set the caseSensitive to true
   set the itemDelimiter to tab
   repeat for each line tRow in line 1 to kLines of sRows
      repeat with i = 1 to 3
         put true into tSeen[i][item i + 2 of tRow]
      end repeat
   end repeat
   set the itemDelimiter to comma
   repeat with i = 1 to 3
      put kLeastColumn into tWide
      -- (the longest words: the widest is one of these, or nearly as wide)
      put the keys of tSeen[i] into tNames
      sort lines of tNames descending numeric by the number of chars of each
      repeat for each line tName in line 1 to kMeasured of tNames
         put max(tWide, ceiling(item 1 of measureText(tName, tObj, "size")) + kColumnGap + 1) into tWide
      end repeat
      if pKeep is true and sNeeds is not empty then
         put max(tWide, item i of sNeeds) into tWide
      end if
      put tWide & comma after tNeeds
   end repeat
   delete the last char of tNeeds
   put tNeeds into sNeeds
end frMeasure

private command frSort
   local tColumn
   if sSorted is empty or sSorted is 0 then
      exit frSort
   end if
   set the itemDelimiter to tab
   put abs(sSorted) + 1 into tColumn
   if tColumn is 6 then
      if sSorted > 0 then
         sort lines of sRows ascending numeric by item 6 of each
      else
         sort lines of sRows descending numeric by item 6 of each
      end if
   else if sSorted > 0 then
      sort lines of sRows ascending by item tColumn of each
   else
      sort lines of sRows descending by item tColumn of each
   end if
end frSort

private command frSortBy pColumn
   if sSorted is pColumn then
      put - pColumn into sSorted
   else
      put pColumn into sSorted
   end if
   frSort
   lock screen
   frList
   tkLayout
   unlock screen
end frSortBy

-- Writes the list, and chooses in it again what was chosen
private command frList
   local tRow, tText, tCount, tLines, tScroll, tNumber, tBegan
   put the milliseconds into tBegan
   if sRelist is not empty then
      -- (it was to be written again: it is now)
      cancel sRelist
      put empty into sRelist
   end if
   put empty into sShown
   put 0 into tCount
   set the wholeMatches to true
   set the itemDelimiter to tab
   repeat for each line tRow in sRows
      add 1 to tCount
      if tCount > kLines then
         exit repeat
      end if
      put item 1 of tRow into tNumber
      put frLine(tRow) & return after tText
      put tNumber & return after sShown
      if tNumber is among the lines of sChosen then
         put tCount & comma after tLines
      end if
   end repeat
   delete the last char of tText
   delete the last char of sShown
   delete the last char of tLines
   lock screen
   put the vScroll of field "Results" of me into tScroll
   tkSetText "Results", tText
   tkChoose "Results", tLines
   set the vScroll of field "Results" of me to tScroll
   lkScrollSync "Results_thumb"
   unlock screen
   put the milliseconds - tBegan into sListTook
end frList

-- While the search goes on, what was found since the list last grew
private command frGrowList
   local tRows, tRow, tText, tCount
   put the number of lines of sShown into tCount
   if sShown is empty then
      put 0 into tCount
   end if
   if tCount >= 500 then
      -- (the whole list comes at the end)
      exit frGrowList
   end if
   dispatch function "fiTable" to stack "revSearchStacks" with tCount + 1, 500
   put the result into tRows
   if tRows is empty then
      exit frGrowList
   end if
   set the itemDelimiter to tab
   repeat for each line tRow in tRows
      put frLine(tRow) & return after tText
      if sShown is not empty then
         put return after sShown
      end if
      put item 1 of tRow after sShown
   end repeat
   delete the last char of tText
   lock screen
   if the text of field "Results" of me is empty then
      tkSetText "Results", tText
   else
      tkSetText "Results", the text of field "Results" of me & return & tText
   end if
   tkChoose "Results", empty
   lkScrollSync "Results_thumb"
   unlock screen
end frGrowList

-- A line of the list: type, name, card, stack, places
private function frLine pRow
   local tKind, tCount
   set the itemDelimiter to tab
   put item 2 of pRow into tKind
   put toUpper(char 1 of tKind) into char 1 of tKind
   if tKind is "Global" then
      put "Variable" into tKind
   end if
   if item 7 of pRow > 0 and item 7 of pRow < item 6 of pRow then
      put item 7 of pRow && "of" && item 6 of pRow && "replaced" into tCount
   else if item 7 of pRow > 0 then
      put item 7 of pRow && "replaced" into tCount
   else if item 8 of pRow is true then
      put "not replaced" into tCount
   else
      put item 6 of pRow into tCount
   end if
   return tKind & tab & frCut(item 3 of pRow, 1) & tab & frCut(item 4 of pRow, 2) & tab & frCut(item 5 of pRow, 3) & tab & tCount
end frLine

-- pText as far as it goes in its column, pColumn of sWidths
private function frCut pText, pColumn
   local tCut, tRoom
   set the itemDelimiter to comma
   put item pColumn of sWidths - kColumnGap into tRoom
   if the number of chars of pText * 11 <= tRoom then
      -- (no letter is wider than 11 points)
      return pText
   end if
   put sCuts[pColumn & pText] into tCut
   if tCut is empty then
      put tkFit(pText, tRoom, the long id of field "Results" of me) into tCut
      put tCut into sCuts[pColumn & pText]
   end if
   return tCut
end frCut

private function frNumbers
   local tRow, tNumbers
   set the itemDelimiter to tab
   repeat for each line tRow in sRows
      put item 1 of tRow & return after tNumbers
   end repeat
   delete the last char of tNumbers
   return tNumbers
end frNumbers

-- Chooses lines of the list: the places of the first are shown
private command frChoose pLines
   local tLine
   put empty into sChosen
   repeat for each item tLine in pLines
      put line tLine of sShown & return after sChosen
   end repeat
   delete the last char of sChosen
   frShowPlaces
   frShowButtons
end frChoose

-- The places that are chosen in the list of them, as an array of them
private function frChosenPlaces
   local tChosen, tLine
   repeat for each item tLine in the hilitedLines of field "Places" of me
      put sPlaces[tLine] into tChosen[tLine]
   end repeat
   return tChosen
end frChosenPlaces

-- Takes what is chosen off the list: objects, or places of one of them
private command frRemove
   local tNumber, tAt, tPlace, tPlaces
   if sChosen is empty or sSearching is true or not frAnyListed() then
      exit frRemove
   end if
   set the wholeMatches to true
   put line 1 of sChosen into tNumber
   put lineOffset(tNumber, sShown) into tAt
   lock screen
   if sInPlaces then
      put item 1 of the hilitedLines of field "Places" of me into tPlace
      put frChosenPlaces() into tPlaces
      dispatch "fiLeaveOut" to stack "revSearchStacks" with tNumber, tPlaces
      frTake
      if tNumber is among the lines of frNumbers() then
         -- (the place that is now where the first of them was)
         put tNumber into sChosen
         frList
         frShowPlaces
         tkChoose "Places", min(tPlace, sPlacesShown)
         frShowState
         unlock screen
         exit frRemove
      end if
      -- (it has none left: on with the next object)
   else
      repeat for each line tNumber in sChosen
         dispatch "fiLeaveOut" to stack "revSearchStacks" with tNumber
      end repeat
      frTake
   end if
   put empty into sChosen
   frList
   -- (the one that is now where the first of them was)
   if sShown is not empty then
      put min(tAt, the number of lines of sShown) into tAt
      tkChoose "Results", tAt
      frChoose tAt
   else
      frWorkIn false
      frChoose empty
   end if
   frShowState
   unlock screen
end frRemove

-- Whether something is chosen that can be taken off the list: an object,
-- or a place that was not replaced
private function frAnyListed
   local tLine
   if not sInPlaces then
      return sChosen is not empty
   end if
   repeat for each item tLine in the hilitedLines of field "Places" of me
      if sPlaces[tLine]["new"] is not true then
         return true
      end if
   end repeat
   return false
end frAnyListed

################################################################################
#
# The places in what is chosen
#

private command frPreviewSoon
   if sPreview is not empty then
      cancel sPreview
   end if
   send "frPreview" to me in 120 milliseconds
   put the result into sPreview
end frPreviewSoon

on frPreview
   put empty into sPreview
   if the mode of me is not 0 and sPlacesShown > 0 then
      frWritePlaces
   end if
end frPreview

private command frShowPlaces
   local tFound, tInfo, tCount
   put empty into sPlaces
   put 0 into sPlacesShown
   lock screen
   if sChosen is not empty then
      dispatch function "fiFound" to stack "revSearchStacks" with line 1 of sChosen
      put the result into tFound
      dispatch function "fiPlaces" to stack "revSearchStacks" with line 1 of sChosen
      put the result into sPlaces
      put the number of elements of sPlaces into sPlacesShown
      put frDescribed(tFound) into tInfo
      if the number of lines of sChosen > 1 then
         put "First of" && the number of lines of sChosen & ":" & space before tInfo
      end if
   end if
   tkChoose "Places", empty
   set the vScroll of field "Places" of me to 0
   frWritePlaces
   if sPlacesShown > 0 then
      tkChoose "Places", 1
   end if
   if tFound["broken"] is not empty then
      frTellOf tInfo, "Line" && tFound["broken"] && "of its script has an error now"
   else
      frTellOf tInfo, tFound["problem"]
   end if
   unlock screen
end frShowPlaces

-- Each place: what it is in, its line, and the line's words, with what was
-- found marked, and what it would be
private command frWritePlaces
   local tStyled, tPlace, tWith, tColumn, tNew, tRuns, tRun, tText, tObj, tLines, tScroll, tShown, i
   local tMarked, tGone, tAdded, tSoft, tCapitals
   put the long id of field "Places" of me into tObj
   lock screen
   if sPlacesShown is 0 then
      tkSetText "Places", empty
      lkScrollSync "Places_thumb"
      unlock screen
      exit frWritePlaces
   end if
   put the text of field "Replace" of me into tWith
   put the hilite of button "Keep Capitals" of me into tCapitals
   put tkMarker() into tMarked
   put lkMix(lkColor("panel"), lkColor("rose"), 0.22) into tGone
   put lkMix(lkColor("panel"), lkColor("emerald"), 0.28) into tAdded
   put lkColor("soft") into tSoft
   -- (the first column is as wide as the longest of its words)
   put 60 into tColumn
   repeat with i = 1 to sPlacesShown
      if tShown[sPlaces[i]["what"]] is empty then
         put true into tShown[sPlaces[i]["what"]]
         put max(tColumn, item 1 of measureText(sPlaces[i]["what"], tObj, "size")) into tColumn
      end if
   end repeat
   put min(ceiling(tColumn) + 16, (the width of tObj) * 0.36) into tColumn
   repeat with i = 1 to sPlacesShown
      put sPlaces[i] into tPlace
      put empty into tRuns
      put tkFit(tPlace["what"], tColumn - 12, tObj) & tab & tPlace["line"] & tab into tRuns[1]["text"]
      put tSoft into tRuns[1]["style"]["textColor"]
      put char 1 to (tPlace["from"] - 1) of tPlace["text"] into tRuns[2]["text"]
      put char tPlace["from"] to tPlace["to"] of tPlace["text"] into tRuns[3]["text"]
      put tMarked into tRuns[3]["style"]["backgroundColor"]
      put 4 into tRun
      if tWith is not empty and tPlace["kept"] is not true and not tPlace["new"] then
         put tGone into tRuns[3]["style"]["backgroundColor"]
         put "strikeout" into tRuns[3]["style"]["textStyle"]
         dispatch function "fiWouldBe" to stack "revSearchStacks" with tPlace, tWith, tCapitals
         put the result into tNew
         replace return with space in tNew
         replace tab with space in tNew
         put tNew into tRuns[4]["text"]
         put tAdded into tRuns[4]["style"]["backgroundColor"]
         put 5 into tRun
      else if tPlace["new"] is true then
         put tAdded into tRuns[3]["style"]["backgroundColor"]
      end if
      put char tPlace["to"] + 1 to -1 of tPlace["text"] into tRuns[tRun]["text"]
      put tRuns into tStyled[i]["runs"]
   end repeat
   put the hilitedLines of tObj into tLines
   put the vScroll of tObj into tScroll
   lock messages
   set the styledText of tObj to tStyled
   unlock messages
   set the tabStops of tObj to round(tColumn) & comma & round(tColumn) + 44
   lkListCentre tObj
   tkChoose "Places", tLines
   set the vScroll of tObj to tScroll
   lkScrollSync "Places_thumb"
   unlock screen
end frWritePlaces

-- The object in words: button "Go" on card "Main" of stack "Customers"
private function frDescribed pFound
   local tText
   if pFound["kind"] is "global" then
      return "Global variable" && pFound["name"]
   end if
   put frNamed(pFound["kind"], pFound["name"]) into tText
   put toUpper(char 1 of tText) into char 1 of tText
   if pFound["kind"] is not among the items of "card,stack" then
      put " on" && frNamed("card", pFound["card"]) after tText
   end if
   if pFound["kind"] is not "stack" then
      put " of stack" && frQuoted(pFound["stack"]) after tText
   end if
   return tText
end frDescribed

-- Its kind and its name; one that has no name is called card id 1002
private function frNamed pKind, pName
   if pName begins with (pKind & " id ") then
      return pName
   end if
   return pKind && frQuoted(pName)
end frNamed

-- An object by its kind and its name or number
private function frObjectName pObject
   local tName
   put the name of pObject into tName
   replace quote with empty in tName
   return tName
end frObjectName

private function frQuoted pText
   return numToCodepoint(8220) & pText & numToCodepoint(8221)
end frQuoted

private function frMany pCount, pWord
   if pCount is 1 then
      return "1" && pWord
   end if
   return pCount && pWord & "s"
end frMany

################################################################################
#
# What the window says
#

-- A label's words, cut to its width
private command frSetLabel pName, pText
   local tObj
   put the long id of field pName of me into tObj
   if pName is not "Feedback" then
      put tkFit(pText, the width of tObj - 8, tObj) into pText
   end if
   if the text of tObj is not pText then
      set the text of tObj to pText
   end if
end frSetLabel

-- Why there is nothing in the list
private command frSay pWhat
   local tText, tField
   switch pWhat
      case "term"
         put "Type what to look for." into tText
         put "Search Term" into tField
         break
      case "pattern"
         put "There is a mistake in the regular expression." into tText
         put "Search Term" into tField
         break
      case "in"
         put "Tick at least one of the boxes after " & frQuoted("Look at") & "." into tText
         break
      case "selection"
         put "Nothing is selected." into tText
         break
      case "stack"
         put "There is no stack open to look in." into tText
         break
      case "folder"
         put "There is no such folder." into tText
         put "Folder" into tField
         break
      case "card"
         put "This card says not to search it (its dontSearch is set)." into tText
         break
      case "mark"
         if tkChosen("Marked or Unmarked") begins with "Marked" then
            put "This card is not marked." into tText
         else
            put "This card is marked." into tText
         end if
         break
      case "none"
         put "Nothing was found for" && frQuoted(frShort(the text of field "Search Term" of me)) & "." into tText
         break
   end switch
   frSetLabel "Feedback", tText
   if tField is not empty and there is a field tField of me then
      focus on field tField of me
   end if
end frSay

private function frShort pText
   if the number of chars of line 1 of pText > 40 or the number of lines of pText > 1 then
      return char 1 to 40 of line 1 of pText & numToCodepoint(8230)
   end if
   return pText
end frShort

-- The line under the window's name, and which buttons can be used
private command frShowState
   local tText
   if sSearching is not true then
      if sStale is true then
         put "Changed: press Find to search again" into tText
      else if sFoundCount > 0 then
         put frMany(sPlaceCount, "place") && "in" && frMany(sFoundCount, "object") into tText
         if sFoundCount > kLines then
            put "," && kLines && "are listed" after tText
         end if
      else if sTook is a number then
         put "Nothing found" into tText
      else
         put "Look through stacks, folders and variables" into tText
      end if
      tkSay tText
   end if
   frShowButtons
end frShowState

private command frShowButtons
   local tReady, tCan, tCount
   dispatch function "fiCanUndo" to stack "revSearchStacks"
   put the result is true into tCan
   put sSearching is not true and sStale is not true and sOpenCount > 0 into tReady
   lock screen
   tkShow "Undo", tCan
   tkEnable "Replace All", tReady
   -- (it says what it would do)
   if sInPlaces then
      put the number of items of the hilitedLines of field "Places" of me into tCount
      if tCount is 1 then
         tkSetLabel "Replace in Chosen", "Replace This Place"
      else
         tkSetLabel "Replace in Chosen", "Replace" && tCount && "Places"
      end if
   else if the number of lines of sChosen > 1 then
      tkSetLabel "Replace in Chosen", "Replace in" && the number of lines of sChosen && "Objects"
   else
      tkSetLabel "Replace in Chosen", "Replace in This Object"
   end if
   frPlaceReplace
   tkEnable "Replace in Chosen", tReady and sChosen is not empty and frAnyOpen()
   tkEnable "Remove from List", sSearching is not true and sChosen is not empty and frAnyListed()
   tkEnable "Go There", sChosen is not empty and frScope() is not "globals"
   tkEnable "Inspect", sChosen is not empty and frScope() is not "globals"
   unlock screen
end frShowButtons

-- What has to be known about what was found or changed, in a line above the
-- list: stacks that were changed and are not open, so that nothing on the
-- screen shows it; scripts that could not be read; files that could not be
-- looked in
private command frShowNotice
   local tText, tStacks, tStack, tCount, tFiles, tFile, tNames
   dispatch function "fiUnsaved" to stack "revSearchStacks"
   put the result into tStacks
   if tStacks is not empty then
      repeat for each line tStack in tStacks
         put the short name of tStack & ", " after tNames
      end repeat
      put "Changed, but not open:" && char 1 to -3 of tNames into tText
   else
      dispatch function "fiLocked" to stack "revSearchStacks"
      put the result into tCount
      if tCount > 0 then
         put frMany(tCount, "script") && "could not be read, because the stack has a password." into tText
      end if
      dispatch function "fiNotLoaded" to stack "revSearchStacks"
      put the result into tFiles
      set the itemDelimiter to slash
      repeat for each line tFile in tFiles
         put item -1 of tFile & ", " after tNames
      end repeat
      if tNames is not empty then
         if tText is not empty then
            put space after tText
         end if
         put "Not looked in, because another stack of the same name is in memory:" && char 1 to -3 of tNames after tText
      end if
   end if
   lock screen
   if tkVisible("Notice") is not (tText is not empty) or tkVisible("Save Them") is not (tStacks is not empty) then
      tkShow "Notice", tText is not empty
      tkShow "Save Them", tStacks is not empty
      tkSetText "Notice", tText
      tkLayout
      tkScrollSync
   else
      tkSetText "Notice", tText
   end if
   unlock screen
end frShowNotice

-- Saves the stacks that were changed and are not open
private command frSave
   dispatch function "fiSave" to stack "revSearchStacks"
   tkSay "Saved" && frMany(the result, "stack file")
   frShowNotice
end frSave

-- Whether there is something to replace in what is chosen
private function frAnyOpen
   local tRow, tLine
   if sInPlaces then
      repeat for each item tLine in the hilitedLines of field "Places" of me
         if sPlaces[tLine]["new"] is not true and sPlaces[tLine]["kept"] is not true then
            return true
         end if
      end repeat
      return false
   end if
   set the wholeMatches to true
   set the itemDelimiter to tab
   repeat for each line tRow in sRows
      if item 9 of tRow > 0 and item 1 of tRow is among the lines of sChosen then
         return true
      end if
   end repeat
   return false
end frAnyOpen

################################################################################
#
# Replacing
#

-- Replaces in the objects with these numbers; with pPlaces (some of the
-- places that are listed) only in these
private command frReplace pNumbers, pPlaces
   local tReport
   if pNumbers is empty or sSearching is true or sStale is true then
      exit frReplace
   end if
   put "Replacing" into sTelling
   dispatch function "fiReplace" to stack "revSearchStacks" with pNumbers, the text of field "Replace" of me, \
         the hilite of button "Keep Capitals" of me, pPlaces, the long id of me
   put the result into tReport
   lock screen
   tkProgress
   frShowAgain
   tkSay frReported(tReport)
   unlock screen
end frReplace

-- Shows what is listed as it is now, with the same lines chosen
private command frShowAgain
   local tPlaces, tScroll
   put the hilitedLines of field "Places" of me into tPlaces
   put the vScroll of field "Places" of me into tScroll
   frShowNotice
   frTake
   frMeasure true
   frPlaceColumns
   frList
   frShowPlaces
   tkChoose "Places", tPlaces
   set the vScroll of field "Places" of me to tScroll
   lkScrollSync "Places_thumb"
   frShowButtons
end frShowAgain

private function frReported pReport
   local tText
   if pReport["places"] is 0 and pReport["failed"] is 0 then
      return "Nothing was changed: it is the same as it was"
   end if
   put "Replaced in" && frMany(pReport["places"], "place") && "of" && frMany(pReport["objects"], "object") into tText
   if pReport["failed"] > 0 then
      put "," && pReport["failed"] && "could not be" after tText
   end if
   if pReport["broken"] > 0 then
      put "," && frMany(pReport["broken"], "script") && "with an error now" after tText
   end if
   return tText
end frReported

private command frUndo
   local tReport, tText
   put "Taking back" into sTelling
   dispatch function "fiUndo" to stack "revSearchStacks" with the long id of me
   put the result into tReport
   put "Taken back in" && frMany(tReport["places"], "place") && "of" && frMany(tReport["objects"], "object") into tText
   if tReport["skipped"] > 0 then
      put ", but not" && frMany(tReport["skipped"], "change") && "that were changed again since" after tText
   end if
   if sFoundCount > 0 and tReport["listed"] is not true then
      -- (it was of a search before this one)
      put true into sStale
   end if
   lock screen
   tkProgress
   frShowAgain
   tkSay tText
   unlock screen
end frUndo

-- How far a replacing is that takes longer, or taking it back
on fiReplacing pDone, pAll
   lock screen
   tkProgress pDone / pAll
   tkSay sTelling & ":" && pDone && "of" && pAll
   unlock screen
end fiReplacing

################################################################################
#
# Going to a place
#

-- Goes to place pPlace of the object that is chosen
private command frGo pPlace
   local tFound, tPlace, tObject
   if sChosen is empty or frScope() is "globals" then
      exit frGo
   end if
   dispatch function "fiFound" to stack "revSearchStacks" with line 1 of sChosen
   put the result into tFound
   put tFound["object"] into tObject
   if there is not a tObject then
      frTellOf sInfo, "It is not there any more"
      exit frGo
   end if
   put sPlaces[pPlace] into tPlace
   switch tPlace["kind"]
      case "script"
         frGoScript tObject, tPlace
         break
      case "field"
         frGoCard tFound
         lock messages
         select char tPlace["first"] to max(tPlace["first"], tPlace["last"]) of tObject
         unlock messages
         break
      case "part"
         -- (the words that are the link, or have the font)
         frGoCard tFound
         lock messages
         if tPlace["chars"] is "0,0" then
            select line tPlace["line"] of tObject
         else
            select char (item 1 of tPlace["chars"]) to (item 2 of tPlace["chars"]) of tObject
         end if
         unlock messages
         break
      default
         frGoCard tFound
         frInspect
   end switch
end frGo

-- Shows the card of what was found. (Without messages: what the card does
-- when it is opened could change what is on it.)
private command frGoCard pFound
   local tStack
   put pFound["home"] into tStack
   if there is not a tStack then
      exit frGoCard
   end if
   if the mode of tStack is 0 then
      go to tStack
   end if
   if pFound["cardId"] is not empty and the short id of this card of tStack is not pFound["cardId"] then
      lock messages
      set the defaultStack to the short name of tStack
      go to card id pFound["cardId"]
      unlock messages
   end if
end frGoCard

private command frInspect
   local tFound
   dispatch function "fiFound" to stack "revSearchStacks" with line 1 of sChosen
   put the result into tFound
   if tFound["object"] is not empty and there is a (tFound["object"]) then
      oxtIDEInspectObjects tFound["object"]
   end if
end frInspect

-- Opens a script at the place: the Script Editor says when it has it
private command frGoScript pObject, pPlace
   local tScript, tStart, tCallback, tTarget, tError
   put the script of pObject into tScript
   put 0 into tStart
   if pPlace["line"] > 1 then
      put the number of chars of line 1 to (pPlace["line"] - 1) of tScript + 1 into tStart
   end if
   put pPlace["line"] & comma & pPlace["first"] - tStart & comma & max(pPlace["first"], pPlace["last"]) - tStart into sGoTo
   put "scriptOpened" into tCallback
   put the long id of me into tTarget
   try
      send "oxtSERegisterObjectCallback tCallback, tTarget, pObject" to oxtScriptEditorMain()
   catch tError
      -- (a Script Editor of another kind: the script opens at its beginning)
   end try
   edit the script of pObject
end frGoScript

command scriptOpened pObject, pScriptEditor
   local tLine, tPlace, tError
   if sGoTo is empty then
      exit scriptOpened
   end if
   put item 1 of sGoTo into tLine
   put item 2 to 3 of sGoTo into tPlace
   put empty into sGoTo
   try
      send "goLine tLine," && quote & "position" & quote & ", tPlace" to group "Editor" of pScriptEditor
   catch tError
      -- (an editor of another kind opens at its beginning)
   end try
end scriptOpened

################################################################################
#
# What is remembered
#

constant kOptionsName = "cFindOptions"

-- The options as they were when the window was last open, or as the old
-- window had them: names and scripts, and nothing else ticked. (It looked
-- in the selection at first; this one in the front stack's file.)
private command frReadOptions
   local tLine, tText, tKey
   put empty into sOptions
   put true into sOptions["Name"]
   put true into sOptions["Script"]
   put "file" into sOptions["scope"]
   put empty into sOptions["cards"]
   put 2 into sSorted
   put oxtIDEGetPreference(kOptionsName) into tText
   repeat for each line tLine in tText
      put item 1 of tLine into tKey
      put item 2 to -1 of tLine into sOptions[tKey]
   end repeat
   if sOptions["sorted"] is an integer and abs(sOptions["sorted"]) is among the items of "1,2,3,4,5" then
      put sOptions["sorted"] into sSorted
   end if
   if sOptions["folder"] is empty then
      put the defaultFolder into sOptions["folder"]
   end if
   -- (what the user gave the columns and the lists by dragging)
   put empty into sSplit
   put sOptions["columns"] into tText
   if the number of items of tText is 3 and item 1 of tText > 0 and item 2 of tText > 0 and item 3 of tText > 0 then
      put tText into sSplit
   end if
   put empty into sShare
   if sOptions["share"] is a number and sOptions["share"] >= 0 and sOptions["share"] <= 1 then
      put sOptions["share"] into sShare
   end if
end frReadOptions

private command frKeepOptions
   local tText, tPair, tList
   if there is no button "Search" of me or there is no stack "revPreferences" then
      exit frKeepOptions
   end if
   put the text of field "Search Term" of me into sTerm
   put the text of field "Replace" of me into sWith
   put kPlaceBoxes & ";" & kHowBoxes into tList
   replace ";" with return in tList
   repeat for each line tPair in tList
      put item 1 of tPair & comma & the hilite of button (item 1 of tPair) of me & return after tText
   end repeat
   put "deep," & the hilite of button "Folders In It" of me & return after tText
   put "capitals," & the hilite of button "Keep Capitals" of me & return after tText
   put "scope," & frScope() & return after tText
   put "cards," & frValue(kCardChoices, tkChosen("Marked or Unmarked")) & return after tText
   put "folder," & line 1 of the text of field "Folder" of me & return after tText
   put "sorted," & sSorted & return after tText
   put "columns," & sSplit & return after tText
   put "share," & sShare after tText
   if tText is not oxtIDEGetPreference(kOptionsName) then
      oxtIDESetPreference kOptionsName, tText
   end if
end frKeepOptions
