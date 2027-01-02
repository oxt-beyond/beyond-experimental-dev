script "revSearchStacks"
-- OXT-Beyond: finds words in stacks, and replaces them. Find and Replace
-- (the stack revSearch) is its window; this has no controls and asks
-- nothing, so that the searching can be tested by itself.
--
-- fiBegin takes what to look for and where. The search then goes on in
-- pieces, each as long as the caller says (fiWork), so a window can show
-- how far it is and stop it. What was found is numbered from 1: fiFound
-- gives one of them, fiPlaces every place in it. fiReplace replaces in
-- some of them, and fiUndo takes back what the last fiReplace did, then
-- what the one before it did, and so on.
--
-- It finds what the Find and Replace that LiveCode had found
-- (revsearch.rev), and what that one missed:
--  - with All Other it did not look at the custom properties, and never at
--    the values in a set of them (unless they were arrays);
--  - a search for custom properties did not mind the case when it was told
--    to;
--  - a pattern's ^ and $ stood for the ends of a whole script, not of a
--    line, and case was ignored for the letters A to Z alone;
--  - This Stack File left the main stack out when the stack was a
--    substack;
--  - a card whose dontSearch is set, and a search of the marked or the
--    unmarked cards only, ended in a script error.
-- And it replaces what that one broke: text that had styles lost them, a
-- value with a quotation mark or a return in it ended in an error, and a
-- global variable's contents were run as a script.
--
-- It is fast where that one was not. Naming a control "control i of card
-- c" makes the engine count through the card each time, and even "control
-- id n of card id c" costs twenty times what "control id n of stack s"
-- does. So a card is asked for the ids of its controls once, and the
-- controls are named by id and stack. And a stack that is not the
-- defaultStack is looked up by its name each time, which in the IDE, with
-- its hundred stacks, takes ten times as long as the rest: while a stack
-- is searched it is the defaultStack.

-- The properties searched with All Other, by the kind of object. They are
-- the old window's, and "behavior", and the file of a player. In place of
-- a field's htmlText are the properties that parts of its text can have
-- (fiParts): in the htmlText the text itself was found as well, and what
-- was put into it could destroy its tags.
constant kButtonProperties = "accelKey,accelMods,accelText,altId,arm,armBorder,armFill,autoArm,autoHilite,behavior,borderWidth,colors,default,disabled,family,hilite,hiliteBorder,hiliteFill,hiliteIcon,icon,id,ink,label,labelWidth,layer,lockLoc,margins,menuHistory,menuLines,menuMode,menuMouseButton,menuName,mnemonic,number,opaque,patterns,rect,shadow,shadowOffset,sharedHilite,showBorder,showHilite,showIcon,showName,style,textAlign,textFont,textSize,textStyle,threeD,toolTip,traversalOn,visible"
constant kFieldProperties = "altId,autoHilite,autoTab,behavior,borderWidth,colors,disabled,dontSearch,dontWrap,firstIndent,fixedLineHeight,hGrid,hilitedLines,hScroll,hScrollbar,id,ink,layer,listBehavior,lockLoc,lockText,margins,multipleHilites,noncontiguousHilites,number,opaque,patterns,rect,scrollbarWidth,shadow,shadowOffset,sharedText,showBorder,showLines,style,tabStops,textAlign,textFont,textHeight,textSize,textStyle,threeD,threeDHilite,toggleHilites,toolTip,traversalOn,vGrid,visible,vScroll,vScrollbar,wideMargins"
constant kCardProperties = "altId,behavior,borderWidth,cantDelete,colors,defaultButton,id,marked,number,showBorder,textFont,textSize,textStyle,threeD"
constant kGroupProperties = "altId,behavior,borderWidth,cantDelete,colors,hilitedButton,hScrollbar,id,label,lockLoc,margins,number,patterns,radioBehavior,rect,showBorder,showName,tabGroupBehavior,textFont,textSize,textStyle,threeD,toolTip,traversalOn,visible,vScrollbar"
constant kGraphicProperties = "altId,angle,arcAngle,arrowSize,behavior,borderWidth,colors,dashes,disabled,dontResize,endArrow,filled,id,ink,label,layer,lineSize,lockLoc,markerDrawn,markerFilled,markerLineSize,markerPoints,number,opaque,patterns,points,polySides,rect,relativePoints,roundRadius,showBorder,showName,startAngle,startArrow,style,textFont,textSize,textStyle,threeD,toolTip,visible"
constant kImageProperties = "altId,alwaysBuffer,behavior,borderWidth,colors,currentFrame,disabled,dontDither,fileName,frameCount,hotSpot,id,imagePixmapId,ink,layer,lockLoc,maskPixmapId,number,opaque,palindromeFrames,rect,repeatCount,showBorder,size,threeD,toolTip,visible,xHot,yHot"
constant kScrollbarProperties = "altId,behavior,borderWidth,bottomRight,colors,disabled,endValue,id,layer,lineInc,lockLoc,number,numberFormat,opaque,orientation,pageInc,patterns,rect,showBorder,showValue,startValue,style,textFont,textSize,textStyle,threeD,thumbPosition,thumbSize,toolTip,traversalOn,visible"
constant kPlayerProperties = "behavior,fileName,id,layer,lockLoc,number,opaque"
constant kStackProperties = "altId,alwaysBuffer,behavior,cantAbort,cantDelete,cantModify,colors,decorations,destroyStack,destroyWindow,dynamicPaths,externals,hcAddressing,icon,iconic,mainStack,maxHeight,maxWidth,menubar,minHeight,minWidth,passkey,password,patterns,rect,resizable,scroll,size,stackFiles,startUpIconic,style,substacks,textFont,textSize,textStyle,title,visible,windowManagerPlace"
constant kPartProperties = "linkText,imageSource,textFont,metadata"
-- Those that say what an object is and not how: replacing in them would
-- make it another one, or is not possible
constant kKeptProperties = "id,number,layer,altId,mainStack,substacks,password,passkey,imagePixmapId,maskPixmapId,frameCount"

-- How much of the text before a place a pattern is shown with the rest
-- (fiSpots), and the most places that are counted in one text when each
-- has to be looked for by itself
constant kBehind = 16
constant kMostSpots = 5000
-- About how many characters of a long text are looked through at a time
constant kPiece = 12000
-- The most places of one object that fiPlaces gives, and how much of a
-- long line it shows
constant kMostPlaces = 400
-- How many times fiReplace can be taken back
constant kMostUndone = 20
constant kShownBefore = 40
constant kShownLine = 400
-- When a replacing tells how far it is for the first time, and then how
-- often (in milliseconds)
constant kTellAfter = 400
constant kTellEach = 200

-- What is looked for, as fiBegin was given it; the pattern for it, if it
-- is one, its parts (fiMakePattern), whether what is before a place
-- matters to it, and whether all it finds is in one line
local sWhat, sPattern, sCore, sLead, sByPlace, sInLines
local sGuarded
-- The stacks to go through: number, then "stack" (its long id) or "file",
-- and "card" when only that card is searched; how many they are, and which
-- one is being searched
local sTodo, sTodoCount, sTodoAt
-- Of the stack being searched: its long id and name, the ids of its
-- cards, the controls already seen and those to be passed over, its
-- hcAddressing if it had that
local sStack, sStackName, sCards, sCardCount, sCardAt, sSeen, sPassed, sWasHC
-- Of the card being searched: its id and name, the ids of its controls
local sCard, sCardName, sControls, sControlCount, sControlAt
-- What was found, by number (fiFound), and how many
local sFound, sFoundCount
-- Stacks loaded from files for this search, by long id; files not
-- searched because another stack of their name is in memory; scripts that
-- could not be read
local sLoaded, sNotLoaded, sLocked
-- Which search this is, and which fiReplace was the last; whether what is
-- put in gets the capitals of what was there
local sSearch, sReplacing, sCapitals, sTellAt
-- What was replaced and can be taken back (fiUndo): each change by number,
-- from sUndoFirst to sUndoLast
local sUndo, sUndoFirst, sUndoLast
-- The names that controls and cards have been given (fiPutName), and the
-- main stacks that were changed (fiUnsaved)
local sRenamed, sChanged

################################################################################
#
# Beginning a search, and going on with it
#

-- Begins a search. pWhat is an array:
--    "for"      the words, or the pattern
--    "pattern"  true: a regular expression
--    "case"     true: capital and small letters are not the same
--    "whole"    true: whole words only
--    "in"       where in an object: items of "name,script,field,button,
--               custom,other"
--    "obey"     true: not in what has its dontSearch set
--    "cards"    "marked" or "unmarked": only these cards
--    "scope"    "selection", "card", "stack", "file", "stackFiles",
--               "open", "openFiles", "memory", "named", "folder" or
--               "globals"
--    "stack"    the stack that "stack", "file" and so on are about
--    "objects"  the objects of "selection", one a line
--    "folder"   the folder, and "deep" true: with the folders in it
--    "all"      true: the IDE's stacks and variables too
-- Returns empty, or why there is nothing to search: "term", "pattern",
-- "selection", "stack", "folder", "card" (the card says not to search it)
-- or "mark" (it is not one of the marked or unmarked ones).
function fiBegin pWhat
   local tError
   fiClear
   put pWhat into sWhat
   if sWhat["for"] is empty then
      return "term"
   end if
   fiMakePattern
   if sPattern is not empty then
      try
         get matchText("x", sPattern)
         get matchText("x", fiGuarded(kBehind))
      catch tError
         return "pattern"
      end try
   end if
   if sWhat["scope"] is "globals" then
      fiSearchGlobals
      return empty
   end if
   if sWhat["scope"] is "selection" then
      if sWhat["objects"] is empty then
         return "selection"
      end if
      fiSearchObjects sWhat["objects"]
      return empty
   end if
   return fiList()
end fiBegin

-- Lets go of everything: what was found, what could be taken back, and the
-- stacks that were loaded for it and are neither open nor changed
command fiForget
   put empty into sUndo
   put 1 into sUndoFirst
   put 0 into sUndoLast
   fiClear
end fiForget

-- Lets go of what was found. (What was replaced can still be taken back.)
private command fiClear
   local tStack
   add 1 to sSearch
   fiLeaveStack
   repeat for each key tStack in sLoaded
      fiUnload tStack
   end repeat
   put empty into sNotLoaded
   put empty into sTodo
   put 0 into sTodoCount
   put 0 into sTodoAt
   put empty into sFound
   put 0 into sFoundCount
   put 0 into sLocked
   put empty into sCards
   put 0 into sCardCount
   put 0 into sCardAt
   put empty into sControls
   put 0 into sControlCount
   put 0 into sControlAt
   if sUndoFirst is empty then
      put 1 into sUndoFirst
      put 0 into sUndoLast
   end if
end fiClear

-- Goes on with the search for pMilliseconds. Returns true when it is done.
function fiWork pMilliseconds
   local tUntil, tId, tSaved, tDone
   put the milliseconds + pMilliseconds into tUntil
   put the defaultStack into tSaved
   put false into tDone
   lock screen
   if sStack is not empty and there is a sStack then
      set the defaultStack to sStack
      fiPlainAddressing
   end if
   repeat
      if sControlAt < sControlCount then
         add 1 to sControlAt
         fiControl sControls[sControlAt]
      else if sCard is not empty then
         -- (a card comes after what is on it)
         put sCard into tId
         put empty into sCard
         fiLook "card", "card id" && tId && "of" && sStack, empty
      else if sCardAt < sCardCount then
         add 1 to sCardAt
         fiCard sCards[sCardAt]
      else
         fiLeaveStack
         if sTodoAt >= sTodoCount then
            put true into tDone
            exit repeat
         end if
         add 1 to sTodoAt
         fiEnterStack
      end if
      if the milliseconds >= tUntil then
         exit repeat
      end if
   end repeat
   -- (a stack is given back what it had between two pieces of the work)
   fiGiveBack
   if tSaved is not empty and there is a stack tSaved then
      set the defaultStack to tSaved
   end if
   return tDone
end fiWork

-- Ends the search with what it has found
command fiStop
   fiLeaveStack
   put 0 into sTodoCount
   put 0 into sTodoAt
end fiStop

-- How far the search is, from 0 to 1
function fiProgress
   local tPart
   if sTodoCount is 0 then
      return 1
   end if
   if sCardCount > 0 then
      put (sCardAt - 1) / sCardCount into tPart
      if sControlCount > 0 then
         add sControlAt / sControlCount / sCardCount to tPart
      end if
   else
      put 0 into tPart
   end if
   return min(1, max(0, (sTodoAt - 1 + tPart) / sTodoCount))
end fiProgress

-- The stack or file that is being searched
function fiAt
   return sStackName
end fiAt

################################################################################
#
# The stacks to search
#

private function fiList
   local tStack, tMain, tList, tLine, tOpen
   set the wholeMatches to true
   put sWhat["stack"] into tStack
   if sWhat["scope"] is among the items of "card,stack,file,stackFiles,named" then
      if tStack is empty or there is not a tStack then
         return "stack"
      end if
      put the long id of tStack into tStack
   end if
   switch sWhat["scope"]
      case "card"
         return fiListCard(tStack)
      case "stack"
         fiAddStack tStack
         return empty
      case "file"
      case "named"
         fiAddFile tStack
         return empty
      case "stackFiles"
         fiAddFile tStack
         put fiMainOf(tStack) into tMain
         repeat for each line tLine in the stackFiles of tMain
            put item 1 of tLine into tLine
            if tLine is not empty and there is a stack tLine then
               fiAddFile the long id of stack tLine
            end if
         end repeat
         return empty
      case "open"
      case "openFiles"
      case "memory"
         if sWhat["scope"] is "memory" then
            put the mainStacks into tList
         else
            put the openStacks into tList
         end if
         if sWhat["all"] is not true then
            put oxtFilterStacksList(tList) into tList
         end if
         repeat for each line tLine in tList
            if there is not a stack tLine then
               next repeat
            end if
            if sWhat["scope"] is "open" then
               fiAddStack the long id of stack tLine
            else
               fiAddFile the long id of stack tLine
            end if
         end repeat
         if sTodoCount is 0 then
            return "stack"
         end if
         return empty
      case "folder"
         if sWhat["folder"] is empty or there is not a folder sWhat["folder"] then
            return "folder"
         end if
         fiAddFolder sWhat["folder"]
         return empty
   end switch
   return "stack"
end fiList

private function fiListCard pStack
   local tCard
   put "card id" && the short id of this card of pStack && "of" && pStack into tCard
   if sWhat["obey"] is true and the dontSearch of tCard then
      return "card"
   end if
   if (sWhat["cards"] is "marked" and not the mark of tCard) or (sWhat["cards"] is "unmarked" and the mark of tCard) then
      return "mark"
   end if
   fiAddStack pStack
   put the short id of tCard into sTodo[sTodoCount]["card"]
   return empty
end fiListCard

-- A stack is searched once, however often it is named
private command fiAddStack pStack
   local i
   repeat with i = 1 to sTodoCount
      if sTodo[i]["stack"] is pStack then
         exit fiAddStack
      end if
   end repeat
   add 1 to sTodoCount
   put pStack into sTodo[sTodoCount]["stack"]
end fiAddStack

private function fiMainOf pStack
   return the long id of stack (the mainStack of pStack)
end fiMainOf

-- The main stack of a file and its substacks
private command fiAddFile pStack
   local tMain, tSub
   put fiMainOf(pStack) into tMain
   fiAddStack tMain
   repeat for each line tSub in the substacks of tMain
      fiAddStack the long id of stack tSub of tMain
   end repeat
end fiAddFile

-- The files of a folder that hold stacks; they are loaded when their turn
-- comes (fiEnterStack)
private command fiAddFolder pFolder
   local tFile, tFiles, tFolders
   if char -1 of pFolder is not slash then
      put slash after pFolder
   end if
   put files(pFolder) into tFiles
   sort lines of tFiles
   repeat for each line tFile in tFiles
      if fiIsStackFile(pFolder & tFile) then
         add 1 to sTodoCount
         put pFolder & tFile into sTodo[sTodoCount]["file"]
      end if
   end repeat
   if sWhat["deep"] is true then
      put folders(pFolder) into tFolders
      sort lines of tFolders
      repeat for each line tFile in tFolders
         -- (not "..", and not a hidden one: a repository's own files)
         if char 1 of tFile is not "." then
            fiAddFolder pFolder & tFile
         end if
      end repeat
   end if
end fiAddFolder

-- Whether a file holds a stack, by how it begins. (Asking the engine "there
-- is a stack" loads it.)
private function fiIsStackFile pFile
   local tStart, tExtension
   set the itemDelimiter to "."
   put item -1 of pFile into tExtension
   open file pFile for binary read
   if the result is not empty then
      return false
   end if
   read from file pFile for 64
   put it into tStart
   close file pFile
   if tStart begins with "REVO" or tStart begins with "#!/bin/sh" & return & "# MetaCard" then
      return true
   end if
   -- (a script-only stack, with or without a byte order mark)
   if byte 1 to 3 of tStart is numToByte(239) & numToByte(187) & numToByte(191) then
      delete byte 1 to 3 of tStart
   end if
   return word 1 of tStart is "script" and char 1 of word 2 of tStart is quote
end fiIsStackFile

-- The next stack: its file is loaded, if that is what it is, and its cards
-- are listed
private command fiEnterStack
   local tStack, tFile, tBefore, tSub, tError, tAt, tLocked
   put empty into sStack
   put empty into sCards
   put 0 into sCardCount
   put 0 into sCardAt
   put empty into sSeen
   put empty into sPassed
   put sTodo[sTodoAt]["file"] into tFile
   if tFile is not empty then
      put tFile into sStackName
      put the mainStacks into tBefore
      put the lockMessages into tLocked
      lock messages
      try
         put the long id of stack tFile into tStack
      catch tError
         put empty into tStack
      end try
      set the lockMessages to tLocked
      if tStack is not ("stack " & quote & tFile & quote) then
         -- (one of its name is in memory already, and the engine gives that
         -- one; or it is not a stack after all)
         put tFile & return after sNotLoaded
         exit fiEnterStack
      end if
      set the wholeMatches to true
      if the short name of tStack is not among the lines of tBefore then
         put true into sLoaded[tStack]
      end if
      -- (its substacks come after it)
      put sTodoAt into tAt
      repeat for each line tSub in the substacks of tStack
         add 1 to tAt
         fiInsert tAt, the long id of stack tSub of tStack
      end repeat
   else
      put sTodo[sTodoAt]["stack"] into tStack
      if there is not a tStack then
         exit fiEnterStack
      end if
   end if
   put tStack into sStack
   put the short name of tStack into sStackName
   set the defaultStack to tStack
   fiPlainAddressing
   if sTodo[sTodoAt]["card"] is not empty then
      put sTodo[sTodoAt]["card"] into sCards[1]
      put 1 into sCardCount
      exit fiEnterStack
   end if
   put the cardIDs of tStack into sCards
   put the number of lines of sCards into sCardCount
   split sCards by return
   -- (the stack itself)
   fiLook "stack", tStack, empty
end fiEnterStack

private command fiInsert pAt, pStack
   local i
   repeat with i = sTodoCount down to pAt
      put sTodo[i] into sTodo[i + 1]
   end repeat
   put empty into sTodo[pAt]
   put pStack into sTodo[pAt]["stack"]
   add 1 to sTodoCount
end fiInsert

-- A stack that came from HyperCard can have hcAddressing, in which the
-- same names mean other objects. It is searched without, and given it back
-- whenever this stops to work.
private command fiPlainAddressing
   if sStack is not empty and the hcAddressing of sStack then
      put true into sWasHC
      set the hcAddressing of sStack to false
   end if
end fiPlainAddressing

private command fiGiveBack
   if sWasHC is true and sStack is not empty and there is a sStack then
      set the hcAddressing of sStack to true
   end if
   put false into sWasHC
end fiGiveBack

-- Done with a stack. One that was loaded for this search and has nothing
-- of what is looked for is let go again.
private command fiLeaveStack
   local tMain, i
   fiGiveBack
   if sStack is not empty and there is a sStack then
      put fiMainOf(sStack) into tMain
      if sLoaded[tMain] is true and not fiIsNext(tMain) then
         repeat with i = 1 to sFoundCount
            if sFound[i]["main"] is tMain then
               put empty into tMain
               exit repeat
            end if
         end repeat
         if tMain is not empty then
            fiUnload tMain
         end if
      end if
   end if
   put empty into sStack
   put empty into sCard
   put empty into sCards
   put 0 into sCardCount
   put 0 into sCardAt
   put empty into sControls
   put 0 into sControlCount
   put 0 into sControlAt
end fiLeaveStack

-- Whether the next stack to search is a substack of pMain
private function fiIsNext pMain
   local tNext
   put sTodo[sTodoAt + 1]["stack"] into tNext
   return tNext is not empty and tNext ends with " of " & pMain
end fiIsNext

-- Lets go of a main stack that was loaded here, unless it is changed and
-- not saved, or something in it can still be taken back. One that has been
-- opened is its user's.
private command fiUnload pStack
   local tLocked, i
   if there is not a pStack or fiIsOpen(pStack) then
      delete variable sLoaded[pStack]
      exit fiUnload
   end if
   if oxtIDEStackIsEdited(the short name of pStack) then
      exit fiUnload
   end if
   if fiCanUndo() then
      repeat with i = sUndoFirst to sUndoLast
         if sUndo[i]["target"]["main"] is pStack then
            exit fiUnload
         end if
      end repeat
   end if
   put the lockMessages into tLocked
   lock messages
   delete pStack
   set the lockMessages to tLocked
   delete variable sLoaded[pStack]
end fiUnload

################################################################################
#
# The objects to search
#

-- The next card: its controls are listed, unless it says not to search it
-- or is not one of the marked or unmarked ones
private command fiCard pCard
   local tCard
   put "card id" && pCard && "of" && sStack into tCard
   put empty into sCard
   put empty into sControls
   put 0 into sControlCount
   put 0 into sControlAt
   if sWhat["obey"] is true and the dontSearch of tCard then
      exit fiCard
   end if
   if (sWhat["cards"] is "marked" and not the mark of tCard) or (sWhat["cards"] is "unmarked" and the mark of tCard) then
      exit fiCard
   end if
   put pCard into sCard
   put the short name of tCard into sCardName
   put the controlIDs of tCard into sControls
   put the number of lines of sControls into sControlCount
   split sControls by return
end fiCard

-- A control of the card. One in a group that is on several cards comes up
-- with each of them: it is searched with the first, and after that only
-- the text of a field that has another on each card is.
private command fiControl pId
   local tControl, tKind, tInside
   put "control id" && pId && "of" && sStack into tControl
   if sPassed[pId] is true then
      exit fiControl
   end if
   if sSeen[pId] is not empty then
      if sSeen[pId] is "field" and "field" is among the items of sWhat["in"] then
         fiTextOfCard pId
      end if
      exit fiControl
   end if
   put word 1 of the name of tControl into tKind
   if sWhat["obey"] is true and tKind is among the items of "field,group" and the dontSearch of tControl then
      -- (and nothing that is in such a group)
      put true into sPassed[pId]
      if tKind is "group" then
         repeat for each line tInside in the controlIDs of tControl
            put true into sPassed[tInside]
         end repeat
      end if
      exit fiControl
   end if
   put tKind into sSeen[pId]
   if tKind is "field" and not the sharedText of tControl then
      -- (its text is the card's, so the card has to be named)
      put "field id" && pId && "of card id" && sCard && "of" && sStack into tControl
   end if
   fiLook tKind, tControl, pId
end fiControl

-- A field that has been searched with another card: its text on this one
private command fiTextOfCard pId
   local tField
   put "field id" && pId && "of" && sStack into tField
   if the sharedText of tField then
      -- (the same everywhere)
      put "shared" into sSeen[pId]
      exit fiTextOfCard
   end if
   put "field id" && pId && "of card id" && sCard && "of" && sStack into tField
   if fiMatches(the text of tField) then
      fiFoundOne "field", tField, pId, "field"
   end if
end fiTextOfCard

-- Looks at an object in the places that were asked for. This is run for
-- every object there is, so it only finds out whether it has what is
-- looked for; where in it is fiPlaces' business.
private command fiLook pKind, pObject, pId
   local tValue, tError, tName, tNames, tSet, tValues
   repeat for each item tName in sWhat["in"]
      switch tName
         case "name"
            if fiMatches(the short name of pObject) then
               fiFoundOne pKind, pObject, pId
               exit fiLook
            end if
            break
         case "script"
            try
               put the script of pObject into tValue
            catch tError
               add 1 to sLocked
               put empty into tValue
            end try
            if tValue is not empty then
               if fiMatches(tValue) or (sPattern is not empty and "\" & return is in tValue and fiMatches(fiJoined(tValue))) then
                  fiFoundOne pKind, pObject, pId
                  exit fiLook
               end if
            end if
            break
         case "field"
            if pKind is "field" and fiMatches(the text of pObject) then
               fiFoundOne pKind, pObject, pId
               exit fiLook
            end if
            break
         case "button"
            if pKind is "button" and fiMatches(the text of pObject) then
               fiFoundOne pKind, pObject, pId
               exit fiLook
            end if
            break
         case "custom"
            repeat for each line tSet in fiSets(pObject)
               if tSet is not "customKeys" and fiMatches(tSet) then
                  fiFoundOne pKind, pObject, pId
                  exit fiLook
               end if
               put fiSet(pObject, tSet) into tValues
               if fiInArray(tValues) then
                  fiFoundOne pKind, pObject, pId
                  exit fiLook
               end if
            end repeat
            break
         case "other"
            repeat for each item tNames in fiProperties(pKind, pObject)
               put fiProperty(pObject, tNames) into tValue
               if tValue is not empty and fiMatches(tValue) then
                  fiFoundOne pKind, pObject, pId
                  exit fiLook
               end if
            end repeat
            if pKind is "field" then
               put fiParts(pObject) into tValues
               repeat for each element tValue in tValues
                  if fiMatches(tValue["value"]) then
                     fiFoundOne pKind, pObject, pId
                     exit fiLook
                  end if
               end repeat
            end if
            break
      end switch
   end repeat
end fiLook

-- The selected objects, and what is in the groups among them
private command fiSearchObjects pObjects
   local tObject, tKind, tId, tAt, tDone
   set the wholeMatches to true
   repeat for each line tObject in pObjects
      if tObject is empty or there is not a tObject then
         next repeat
      end if
      put the long id of tObject into tObject
      put word 1 of tObject into tKind
      put word wordOffset("stack", tObject) to -1 of tObject into sStack
      put the short name of sStack into sStackName
      fiPlainAddressing
      put empty into sCard
      put empty into sCardName
      put wordOffset("card", tObject) into tAt
      if tAt > 0 then
         put word tAt + 2 of tObject into sCard
         put the short name of card id sCard of sStack into sCardName
      end if
      if tKind is among the items of "card,stack" then
         fiLook tKind, tObject, empty
      else
         put the short id of tObject into tId
         repeat for each line tId in tId & return & fiInside(tKind, tObject)
            if tDone[sStack][tId] is not true then
               put true into tDone[sStack][tId]
               put empty into sSeen[tId]
               fiControl tId
            end if
         end repeat
      end if
      put empty into sCard
      fiGiveBack
   end repeat
   put empty into sStack
end fiSearchObjects

private function fiInside pKind, pObject
   if pKind is "group" then
      return the controlIDs of pObject
   end if
   return empty
end fiInside

-- Notes an object that has what is looked for. pOnly is given for the text
-- that a field has on one more card.
private command fiFoundOne pKind, pObject, pId, pOnly
   local tRow, tValue, tCount, tValues, tPlaces
   put pKind into tRow["kind"]
   put the short name of pObject into tRow["name"]
   put sStackName into tRow["stack"]
   put fiMainOf(sStack) into tRow["main"]
   switch pKind
      case "stack"
         put pObject into tRow["object"]
         put empty into tRow["card"]
         break
      case "card"
         put pObject into tRow["object"]
         put tRow["name"] into tRow["card"]
         put the short id of pObject into tRow["cardId"]
         break
      default
         put fiLongId(pId) into tRow["object"]
         put sCardName into tRow["card"]
         put pId into tRow["id"]
         put sCard into tRow["cardId"]
   end switch
   put sStack into tRow["home"]
   if pOnly is empty then
      put sWhat["in"] into tRow["only"]
   else
      put pOnly into tRow["only"]
   end if
   add 1 to sFoundCount
   put tRow into sFound[sFoundCount]
   fiCount sFoundCount
end fiFoundOne

-- The long id of a control of the card being searched. (The engine gives
-- one in a group that is on several cards the id of the card that its
-- stack shows, not of the one it was asked for.)
private function fiLongId pId
   local tLong, tAt
   set the wholeMatches to true
   put the long id of control id pId of card id sCard of sStack into tLong
   put wordOffset("card", tLong) into tAt
   if tAt > 0 and word tAt + 1 of tLong is "id" then
      put sCard into word tAt + 2 of tLong
   end if
   return tLong
end fiLongId

-- How many places an object has: "places" of it, and "open", how many of
-- them can be replaced; and in what they are: "in"
private command fiCount pNumber
   local tValues, tCount, tAll, tOpen, tIn, i, tMost
   put fiValues(pNumber) into tValues
   put 0 into tAll
   put 0 into tOpen
   put the number of elements of tValues into tMost
   repeat with i = 1 to tMost
      if tValues[i]["value"] is empty then
         next repeat
      end if
      if tValues[i]["joined"] is true then
         add max(1, the number of lines of fiJoinedSpots(tValues[i]["value"], kMostSpots)) to tAll
      else
         if not fiMatches(tValues[i]["value"]) then
            next repeat
         end if
         put fiSpotCount(tValues[i]["value"]) into tCount
         -- (none when it was found but nothing of it, as with x*)
         add max(1, tCount) to tAll
         if tValues[i]["kept"] is not true then
            add tCount to tOpen
         end if
      end if
      if tValues[i]["kind"] is not among the items of tIn then
         put tValues[i]["kind"] & comma after tIn
      end if
   end repeat
   delete the last char of tIn
   put max(1, tAll) into sFound[pNumber]["places"]
   put tOpen into sFound[pNumber]["open"]
   put 0 into sFound[pNumber]["done"]
   put tIn into sFound[pNumber]["in"]
end fiCount

################################################################################
#
# What an object holds
#

-- What is looked at in an object that was found, in order: an array of
-- arrays with "kind" (fiPlaces' kinds), "key" and "set" (of a property),
-- "value", and "kept" true for what is never replaced. With "joined" true
-- the value has nothing of a pattern by itself, but the script has when
-- its lines that end in \ are taken together.
private function fiValues pNumber
   local tValues, tCount, tObject, tKind, tName, tValue, tSet, tSets, tProperty, tError, tKey, tArray, tMost, i
   put sFound[pNumber]["object"] into tObject
   put sFound[pNumber]["kind"] into tKind
   put 0 into tCount
   if sWhat["scope"] is "globals" then
      put fiGlobal(sFound[pNumber]["name"]) into tValue
      if tValue is an array then
         fiGather tValue, "global", empty, empty, tValues, tCount
      else
         put "global" into tValues[1]["kind"]
         put tValue into tValues[1]["value"]
      end if
      return tValues
   end if
   repeat for each item tName in sFound[pNumber]["only"]
      switch tName
         case "name"
            add 1 to tCount
            put "name" into tValues[tCount]["kind"]
            put the short name of tObject into tValues[tCount]["value"]
            -- (one that has no name: the engine makes this of its id)
            put not fiHasName(tObject) into tValues[tCount]["kept"]
            break
         case "script"
            put empty into tValue
            try
               put the script of tObject into tValue
            catch tError
            end try
            add 1 to tCount
            put "script" into tValues[tCount]["kind"]
            put tValue into tValues[tCount]["value"]
            if sPattern is not empty and "\" & return is in tValue and not fiMatches(tValue) then
               put fiMatches(fiJoined(tValue)) into tValues[tCount]["joined"]
            end if
            break
         case "field"
         case "button"
            if tKind is tName then
               add 1 to tCount
               put tName into tValues[tCount]["kind"]
               if tKind is "field" then
                  put the text of fiFieldOf(sFound[pNumber]) into tValues[tCount]["value"]
               else
                  put the text of tObject into tValues[tCount]["value"]
               end if
            end if
            break
         case "custom"
            put fiSets(tObject) into tSets
            repeat for each line tSet in tSets
               if tSet is not "customKeys" then
                  add 1 to tCount
                  put "setName" into tValues[tCount]["kind"]
                  put tSet into tValues[tCount]["set"]
                  put tSet into tValues[tCount]["value"]
               end if
               put fiSet(tObject, tSet) into tArray
               put the keys of tArray into tProperty
               sort lines of tProperty
               repeat for each line tKey in tProperty
                  add 1 to tCount
                  put "keyName" into tValues[tCount]["kind"]
                  put tSet into tValues[tCount]["set"]
                  put tKey into tValues[tCount]["key"]
                  put tKey into tValues[tCount]["value"]
                  if tArray[tKey] is an array then
                     fiGather tArray[tKey], "custom", tSet, tKey, tValues, tCount
                  else
                     add 1 to tCount
                     put "custom" into tValues[tCount]["kind"]
                     put tSet into tValues[tCount]["set"]
                     put tKey into tValues[tCount]["key"]
                     put tArray[tKey] into tValues[tCount]["value"]
                  end if
               end repeat
            end repeat
            break
         case "other"
            repeat for each item tProperty in fiProperties(tKind, tObject)
               add 1 to tCount
               put "other" into tValues[tCount]["kind"]
               put tProperty into tValues[tCount]["key"]
               put fiProperty(tObject, tProperty) into tValues[tCount]["value"]
               put tProperty is among the items of kKeptProperties into tValues[tCount]["kept"]
            end repeat
            if tKind is "field" then
               put fiParts(fiFieldOf(sFound[pNumber])) into tArray
               put the number of elements of tArray into tMost
               repeat with i = 1 to tMost
                  add 1 to tCount
                  put tArray[i] into tValues[tCount]
               end repeat
            end if
            break
      end switch
   end repeat
   return tValues
end fiValues

-- What parts of a field's text have that the rest has not (links, the
-- files of pictures, fonts, metadata): values as in fiValues, of the kind
-- "part", "key" the property, "set" the how manieth of its kind it is,
-- and "first" and "last", the characters that have it ("of" their line,
-- when it is the line's metadata)
private function fiParts pField
   local tStyled, tParts, tCount, tStart, tEnd, tKey, tValue, tLast, tNumber, tLines, tRuns, i, j
   put the styledText of pField into tStyled
   put 0 into tCount
   put 1 into tStart
   put the number of elements of tStyled into tLines
   repeat with i = 1 to tLines
      if tStyled[i]["metadata"] is not empty then
         fiAddPart "metadata", tStyled[i]["metadata"], 0, 0, i, tParts, tCount, tNumber
      end if
      put empty into tLast
      put the number of elements of tStyled[i]["runs"] into tRuns
      repeat with j = 1 to tRuns
         put tStart + the number of chars of tStyled[i]["runs"][j]["text"] - 1 into tEnd
         repeat for each item tKey in kPartProperties
            if tKey is "metadata" then
               put tStyled[i]["runs"][j]["metadata"] into tValue
            else
               put tStyled[i]["runs"][j]["style"][tKey] into tValue
            end if
            if tValue is empty then
               put empty into tLast[tKey]
               next repeat
            end if
            if tLast[tKey] is not empty and fiSame(tParts[tLast[tKey]]["value"], tValue) then
               -- (it goes on: a link of which a word is bold)
               put tEnd into tParts[tLast[tKey]]["last"]
               next repeat
            end if
            fiAddPart tKey, tValue, tStart, tEnd, i, tParts, tCount, tNumber
            put tCount into tLast[tKey]
         end repeat
         put tEnd + 1 into tStart
      end repeat
      -- (the return)
      add 1 to tStart
   end repeat
   return tParts
end fiParts

private command fiAddPart pKey, pValue, pFirst, pLast, pLine, @xParts, @xCount, @xNumber
   add 1 to xCount
   add 1 to xNumber[pKey]
   put "part" into xParts[xCount]["kind"]
   put pKey into xParts[xCount]["key"]
   put xNumber[pKey] into xParts[xCount]["set"]
   put pValue into xParts[xCount]["value"]
   put pFirst into xParts[xCount]["first"]
   put pLast into xParts[xCount]["last"]
   put pLine into xParts[xCount]["line"]
end fiAddPart

-- The characters of a field that have a part's property
private function fiPartOf pField, pPart
   if pPart["first"] is 0 then
      return "line" && pPart["line"] && "of" && pField
   end if
   return "char" && pPart["first"] && "to" && pPart["last"] && "of" && pField
end fiPartOf

-- The values in an array, and in the arrays in it, each with its path of
-- keys. Its keys are not replaced: whatever reads the array asks for them.
private command fiGather pArray, pKind, pSet, pPath, @rValues, @rCount
   local tKeys, tKey, tPath
   put the keys of pArray into tKeys
   sort lines of tKeys
   repeat for each line tKey in tKeys
      if pPath is empty then
         put tKey into tPath
      else
         put pPath & numToByte(0) & tKey into tPath
      end if
      if fiMatches(tKey) then
         add 1 to rCount
         put "arrayKey" into rValues[rCount]["kind"]
         put pSet into rValues[rCount]["set"]
         put tPath into rValues[rCount]["key"]
         put tKey into rValues[rCount]["value"]
         put true into rValues[rCount]["kept"]
      end if
      if pArray[tKey] is an array then
         fiGather pArray[tKey], pKind, pSet, tPath, rValues, rCount
      else
         add 1 to rCount
         put pKind into rValues[rCount]["kind"]
         put pSet into rValues[rCount]["set"]
         put tPath into rValues[rCount]["key"]
         put pArray[tKey] into rValues[rCount]["value"]
      end if
   end repeat
end fiGather

-- A field that was found, by its card: it can have another text on each
private function fiFieldOf pFound
   return "field id" && pFound["id"] && "of card id" && pFound["cardId"] && "of" && pFound["home"]
end fiFieldOf

private function fiHasName pObject
   return char 1 of word 2 of the name of pObject is quote
end fiHasName

-- A script with its statements that go on over several lines on one
private function fiJoined pScript
   replace "\" & return with empty in pScript
   return pScript
end fiJoined

-- The names of an object's sets of custom properties, "customKeys" first
-- for the properties that are in none. The sets that the IDE keeps for
-- itself (cREVGeneral with the handlers and the breakpoints of a script,
-- cREVGeometry, ...) are left out unless the IDE's stacks are searched too.
private function fiSets pObject
   local tSets
   put the customPropertySets of pObject into tSets
   if sWhat["all"] is not true then
      filter tSets without "cREV*"
   end if
   if tSets is empty then
      return "customKeys"
   end if
   return "customKeys" & return & tSets
end fiSets

-- The properties of a set, as an array. (This asks no getProp handler:
-- what is searched is what the object holds.)
private function fiSet pObject, pSet
   local tWas, tArray
   if pSet is not "customKeys" then
      return the customProperties[pSet] of pObject
   end if
   put the customPropertySet of pObject into tWas
   if tWas is not empty then
      set the customPropertySet of pObject to empty
      put the customProperties of pObject into tArray
      set the customPropertySet of pObject to tWas
      return tArray
   end if
   return the customProperties of pObject
end fiSet

-- The properties that All Other looks at. A widget has its own, which it
-- is asked for.
private function fiProperties pKind, pObject
   local tNames, tProperties, tName
   switch pKind
      case "button"
         return kButtonProperties
      case "field"
         return kFieldProperties
      case "card"
         return kCardProperties
      case "group"
         return kGroupProperties
      case "graphic"
         return kGraphicProperties
      case "image"
         return kImageProperties
      case "scrollbar"
         return kScrollbarProperties
      case "player"
         return kPlayerProperties
      case "stack"
         return kStackProperties
      case "widget"
         put the properties of pObject into tProperties
         repeat for each key tName in tProperties
            if tName is not "name" and tProperties[tName] is not an array then
               put tName & comma after tNames
            end if
         end repeat
         delete the last char of tNames
         sort items of tNames
         return tNames
   end switch
   return "id,layer,visible,rect,toolTip"
end fiProperties

private function fiProperty pObject, pProperty
   local tValue, tError
   try
      put the pProperty of pObject into tValue
   catch tError
      -- (not one that this object has)
      return empty
   end try
   if tValue is an array then
      return empty
   end if
   return tValue
end fiProperty

-- Whether the array has what is looked for in a key or a value
private function fiInArray pArray
   local tKey
   repeat for each key tKey in pArray
      if fiMatches(tKey) then
         return true
      end if
      if pArray[tKey] is an array then
         if fiInArray(pArray[tKey]) then
            return true
         end if
      else if fiMatches(pArray[tKey]) then
         return true
      end if
   end repeat
   return false
end fiInArray

################################################################################
#
# Global variables
#

private command fiSearchGlobals
   local tName, tValue, tRow
   repeat for each item tName in the globals
      if sWhat["all"] is not true and (tName begins with "gREV" or tName is among the items of "msg,each") then
         next repeat
      end if
      if not fiIsVariable(tName) then
         next repeat
      end if
      put fiGlobal(tName) into tValue
      if tValue is an array then
         if not fiInArray(tValue) then
            next repeat
         end if
      else if not fiMatches(tValue) then
         next repeat
      end if
      put empty into tRow
      put "global" into tRow["kind"]
      put tName into tRow["name"]
      put "global" into tRow["only"]
      add 1 to sFoundCount
      put tRow into sFound[sFoundCount]
      fiCount sFoundCount
   end repeat
end fiSearchGlobals

-- (its name goes into a "do": nothing but a name may)
private function fiIsVariable pName
   return matchText(pName, "^\$?[\p{L}_#$][\p{L}\p{N}_#$]*$")
end fiIsVariable

private function fiGlobal pName
   local tValue
   if not fiIsVariable(pName) then
      return empty
   end if
   do "global" && pName & return & "put" && pName && "into tValue"
   return tValue
end fiGlobal

private command fiSetGlobal pName, pValue
   if fiIsVariable(pName) then
      do "global" && pName & return & "put pValue into" && pName
   end if
end fiSetGlobal

################################################################################
#
# The words, or the pattern
#

-- Whole words, and a pattern, are looked for with the engine's regular
-- expressions; words alone without, which is faster and knows all letters
-- however they are written.
--
-- In a pattern ^ and $ are the beginning and the end of a line, and its
-- letters and "\w" are those of all languages (UCP), also where capital and
-- small letters are the same (for that UTF16 is needed as well).
private command fiMakePattern
   local tSign, tError
   put empty into sPattern
   put empty into sCore
   put empty into sLead
   put empty into sGuarded
   put false into sByPlace
   put false into sInLines
   if sWhat["pattern"] is not true and sWhat["whole"] is not true then
      exit fiMakePattern
   end if
   put sWhat["for"] into sCore
   if sWhat["pattern"] is true then
      put fiStaysInLine(sCore) into sInLines
   else
      put return is not in sCore into sInLines
      -- (\Q...\E: as it is written)
      replace "\E" with "\E\\E\Q" in sCore
      put "\Q" & sCore & "\E" into sCore
   end if
   if sWhat["whole"] is true then
      -- (\p{M}: an accent that is a sign of its own, after its letter)
      put "(?<![\w\p{M}])(?:" & sCore & ")(?![\w\p{M}])" into sCore
   end if
   put "(*UTF16)(*UCP)(?m" into sLead
   if sWhat["case"] is not true then
      put "i" after sLead
   end if
   put ")" after sLead
   put sLead & sCore into sPattern
   -- What is before a place matters to these, and a pattern that can find
   -- nothing (x*) finds it everywhere
   try
      put matchText(empty, sPattern) into sByPlace
   catch tError
      -- (a mistake in it: fiBegin says so)
   end try
   repeat for each item tSign in "^,\b,\B,(?<,\A,\G"
      if tSign is in sCore then
         put true into sByPlace
         exit repeat
      end if
   end repeat
end fiMakePattern

-- Whether what the pattern pPattern finds, and what it looks at for that, is
-- always in one line. (When it is not sure it says no: that is only slower,
-- in a long text.)
private function fiStaysInLine pPattern
   if return is in pPattern or (tab & "-") is in pPattern or "\t-" is in pPattern then
      return false
   end if
   -- (signs after a backslash that stand for no return: one by one, so that
   -- "\\s" is a backslash and an s)
   put replaceText(pPattern, "\\(?:[wSdbBhNt1-9]|p\{[LNMPS]|[^A-Za-z0-9])", "x") into pPattern
   -- (any other; "all but these"; classes by name; options, as (?s) is one)
   return "\" is not in pPattern and "[^" is not in pPattern and "[:" is not in pPattern and "(*" is not in pPattern \
         and not matchText(pPattern, "\(\?[A-OQ-Za-z^-]")
end fiStaysInLine

-- The pattern with the whole of what it finds as its first group, and not
-- within the first pBefore codepoints, which are there only to be looked
-- at (by ^, \b or a look behind)
private function fiGuarded pBefore
   local tGuard, tDots, i
   if sGuarded[pBefore] is not empty then
      return sGuarded[pBefore]
   end if
   if pBefore > 0 then
      put "\A" into tGuard
      repeat with i = 1 to pBefore - 1
         put "." after tDots
         put "|\A(?s:" & tDots & ")" after tGuard
      end repeat
      put "(?<!" & tGuard & ")" into tGuard
   end if
   put sLead & tGuard & "(" & fiShifted(sCore) & ")" into sGuarded[pBefore]
   return sGuarded[pBefore]
end fiGuarded

-- A pattern that is put into a group: what it says of its own groups by
-- their numbers (\1, \g{1}, (?1)) is one higher
private function fiShifted pPattern
   local tResult, tAt, tLength, tChar, tNumber, tForm
   if not matchText(pPattern, "\\[1-9]|\\g\{?[1-9]|\(\?[1-9]|\(\?\([1-9]") then
      return pPattern
   end if
   put the number of chars of pPattern into tLength
   put 1 into tAt
   repeat while tAt <= tLength
      put char tAt of pPattern into tChar
      put empty into tNumber
      if matchText(char tAt to tAt + 12 of pPattern, "^(\\g\{?|\\|\(\?\(|\(\?)([1-9][0-9]?)", tForm, tNumber) then
         put tForm & tNumber + 1 after tResult
         add the number of chars of tForm + the number of chars of tNumber to tAt
         next repeat
      end if
      if tChar is "\" then
         put char tAt to tAt + 1 of pPattern after tResult
         add 2 to tAt
         next repeat
      end if
      put tChar after tResult
      add 1 to tAt
   end repeat
   return tResult
end fiShifted

-- Whether pText has what is looked for
private function fiMatches pText
   if sPattern is empty then
      set the caseSensitive to sWhat["case"] is true
      return sWhat["for"] is in pText
   end if
   return matchText(pText, sPattern)
end fiMatches

-- How many places of it pText has, which has it
private function fiSpotCount pText
   local tSign, tLeft, tLength, tAt, tMarked
   if sPattern is not empty and sByPlace then
      return the number of lines of fiSpots(pText, kMostSpots)
   end if
   -- (each place is made one sign that is not in the text, and the signs
   -- are counted)
   put fiSignNotIn(pText) into tSign
   if sPattern is empty then
      set the caseSensitive to sWhat["case"] is true
      replace sWhat["for"] with tSign in pText
   else
      put the number of chars of pText into tLength
      put 0 into tAt
      repeat until tAt >= tLength
         put replaceText(fiPiece(pText, tLength, tAt), sPattern, tSign) after tMarked
      end repeat
      put tMarked into pText
   end if
   put pText into tLeft
   replace tSign with empty in tLeft
   return the number of chars of pText - the number of chars of tLeft
end fiSpotCount

-- The next piece of a text: whole lines, kPiece characters or some more. (The
-- engine looks through all of a text before it looks for a pattern in it,
-- again for each place, so a long text takes the square of its length.)
-- rAt is how many characters came before it, and then how many are done.
private function fiPiece pText, pLength, @rAt
   local tStart, tEnd
   put rAt into tStart
   if not sInLines or pLength - tStart <= kPiece then
      put pLength into rAt
      if tStart is 0 then
         return pText
      end if
      return char tStart + 1 to -1 of pText
   end if
   put offset(return, pText, tStart + kPiece) into tEnd
   if tEnd is 0 then
      put pLength into rAt
      return char tStart + 1 to -1 of pText
   end if
   add kPiece + tEnd to rAt
   return char tStart + 1 to rAt - 1 of pText
end fiPiece

private function fiSignNotIn pText
   local i
   repeat with i = 1 to 8
      if numToByte(i) is not in pText then
         return numToByte(i)
      end if
   end repeat
   return numToCodepoint(0xF0F1)
end fiSignNotIn

-- Where in pText it is: the first and the last character of each place,
-- and for a pattern those of its groups after them, one place a line,
-- pMost of them at the most
private function fiSpots pText, pMost
   local tSpots, tFrom, tAt, tLength, tCount, tMore, tBefore
   put 0 into tCount
   put 0 into tFrom
   if sPattern is empty then
      set the caseSensitive to sWhat["case"] is true
      put the number of chars of sWhat["for"] into tLength
      repeat while tCount < pMost
         put offset(sWhat["for"], pText, tFrom) into tAt
         if tAt is 0 then
            exit repeat
         end if
         add tAt to tFrom
         put tFrom & comma & tFrom + tLength - 1 & return after tSpots
         add 1 to tCount
         add tLength - 1 to tFrom
      end repeat
      delete the last char of tSpots
      return tSpots
   end if
   put the number of chars of pText into tLength
   put 0 into tAt
   repeat until tAt >= tLength or tCount >= pMost
      put tAt into tBefore
      put fiSpotsInPiece(fiPiece(pText, tLength, tAt), pMost - tCount, tBefore) into tMore
      if tMore is not empty then
         add the number of lines of tMore to tCount
         put tMore & return after tSpots
      end if
   end repeat
   delete the last char of tSpots
   return tSpots
end fiSpots

-- Where the pattern is in the piece pText of a text, which has pBefore
-- characters before it
private function fiSpotsInPiece pText, pMost, pBefore
   local tSpots, tFrom, tCount, tStart, tEmpty, tRest, tPattern
   local tA0, tZ0, tA1, tZ1, tA2, tZ2, tA3, tZ3, tA4, tZ4, tA5, tZ5, tA6, tZ6, tA7, tZ7, tA8, tZ8, tA9, tZ9
   put 0 into tCount
   put 0 into tFrom
   put 0 into tEmpty
   repeat while tCount < pMost and tEmpty < 200
      put max(0, tFrom - kBehind) into tStart
      if tStart is 0 then
         put pText into tRest
      else
         put char tStart + 1 to -1 of pText into tRest
      end if
      -- (a letter with its accents can be several codepoints)
      put fiGuarded(the number of codepoints of (char 1 to (tFrom - tStart) of tRest)) into tPattern
      if not matchChunk(tRest, tPattern, tA0, tZ0, tA1, tZ1, tA2, tZ2, tA3, tZ3, tA4, tZ4, tA5, tZ5, tA6, tZ6, tA7, tZ7, tA8, tZ8, tA9, tZ9) then
         exit repeat
      end if
      if tZ0 < tA0 then
         -- (it found nothing at all, as x* does: on with the next character)
         add 1 to tEmpty
         put tStart + tA0 into tFrom
         next repeat
      end if
      put tStart + tZ0 into tFrom
      add pBefore to tStart
      put tStart + tA0 & comma & tStart + tZ0 & comma & \
            fiGroup(tStart, tA1, tZ1) & comma & fiGroup(tStart, tA2, tZ2) & comma & fiGroup(tStart, tA3, tZ3) & comma & \
            fiGroup(tStart, tA4, tZ4) & comma & fiGroup(tStart, tA5, tZ5) & comma & fiGroup(tStart, tA6, tZ6) & comma & \
            fiGroup(tStart, tA7, tZ7) & comma & fiGroup(tStart, tA8, tZ8) & comma & fiGroup(tStart, tA9, tZ9) & return after tSpots
      add 1 to tCount
   end repeat
   delete the last char of tSpots
   return tSpots
end fiSpotsInPiece

private function fiGroup pStart, pFirst, pLast
   if pFirst is empty or pLast < pFirst then
      return "0,0"
   end if
   return pStart + pFirst & comma & pStart + pLast
end fiGroup

-- pText with pWith in its places pSpots. rWith gets what went into each, and
-- rNew where these are then (first and last character), one place a line.
private function fiReplaced pText, pSpots, pWith, @rWith, @rNew
   local tResult, tSpot, tFrom, tFound, tCount, tMoved
   put empty into rWith
   put empty into rNew
   put 1 into tFrom
   put 0 into tCount
   put 0 into tMoved
   repeat for each line tSpot in pSpots
      add 1 to tCount
      if item 1 of tSpot > tFrom then
         put char tFrom to (item 1 of tSpot - 1) of pText after tResult
      end if
      put item 2 of tSpot + 1 into tFrom
      if sCapitals is true then
         put char (item 1 of tSpot) to (item 2 of tSpot) of pText into tFound
      end if
      put fiInPlace(pWith, pText, tSpot, tFound) into rWith[tCount]
      put rWith[tCount] after tResult
      put item 1 of tSpot + tMoved & comma & item 1 of tSpot + tMoved + the number of chars of rWith[tCount] - 1 & return after rNew
      add the number of chars of rWith[tCount] - (item 2 of tSpot - item 1 of tSpot + 1) to tMoved
   end repeat
   delete the last char of rNew
   if tFrom <= the number of chars of pText then
      put char tFrom to -1 of pText after tResult
   end if
   return tResult
end fiReplaced

-- What goes into one place, where pFound was. For a pattern \1 to \9 in
-- pWith are what its groups found there, \0 is all of it, \n a return, \t
-- a tab and \\ a backslash.
private function fiInPlace pWith, pText, pSpot, pFound
   local tResult, tAt, tNext, tFirst
   if sWhat["pattern"] is not true or "\" is not in pWith then
      put pWith into tResult
   else
      put 1 into tAt
      repeat while tAt <= the number of chars of pWith
         if char tAt of pWith is not "\" then
            put char tAt of pWith after tResult
            add 1 to tAt
            next repeat
         end if
         put char tAt + 1 of pWith into tNext
         switch
            case tNext is among the chars of "0123456789"
               put item (tNext * 2 + 1) of pSpot into tFirst
               if tFirst > 0 then
                  put char tFirst to (item (tNext * 2 + 2) of pSpot) of pText after tResult
               end if
               break
            case tNext is "\"
               put "\" after tResult
               break
            case tNext is "n"
               put return after tResult
               break
            case tNext is "t"
               put tab after tResult
               break
            default
               put "\" & tNext after tResult
         end switch
         add 2 to tAt
      end repeat
   end if
   if sCapitals is true then
      return fiCapitals(tResult, pFound)
   end if
   return tResult
end fiInPlace

-- pText with the capitals of pLike: RECEIPT for INVOICE, Receipt for
-- Invoice, receipt for invoice
private function fiCapitals pText, pLike
   local tFirst
   set the caseSensitive to true
   if toUpper(pLike) is toLower(pLike) then
      -- (no letters)
      return pText
   end if
   if pLike is toUpper(pLike) and the number of chars of pLike > 1 then
      return toUpper(pText)
   end if
   put char 1 of pLike into tFirst
   if toUpper(tFirst) is toLower(tFirst) then
      return pText
   end if
   if tFirst is toUpper(tFirst) then
      put toUpper(char 1 of pText) into char 1 of pText
   else
      put toLower(char 1 of pText) into char 1 of pText
   end if
   return pText
end fiCapitals

-- What would be put in the place pPlace (one of fiPlaces') for pWith, to
-- be shown before it is done. pCapitals is fiReplace's.
function fiWouldBe pPlace, pWith, pCapitals
   put pCapitals is true into sCapitals
   return fiInPlace(pWith, pPlace["value"], pPlace["spot"], pPlace["found"])
end fiWouldBe

################################################################################
#
# What was found
#

function fiFoundCount
   return sFoundCount
end fiFoundCount

-- One of what was found: "kind" ("button", "card", "global", ...), "name",
-- "card" and "stack" (their names), "object" (its long id), "places" (how
-- many), "in" (which of fiBegin's "in"), "done" and "open" (how many were
-- replaced, and how many can still be), and "problem"
function fiFound pNumber
   return sFound[pNumber]
end fiFound

-- All of it, a line each: number, kind, name, card, stack, places, how
-- many were replaced, true if something could not be, and how many can
-- still be replaced, with a tab between them. (Names can have tabs and
-- returns in them.) With pFrom, from that one on, and pMost of them at the
-- most.
function fiTable pFrom, pMost
   local tLines, tTo, i
   if pFrom is not a number then
      put 1 into pFrom
   end if
   put sFoundCount into tTo
   if pMost is a number then
      put min(tTo, pFrom + pMost - 1) into tTo
   end if
   repeat with i = pFrom to tTo
      if sFound[i]["kind"] is empty then
         -- (taken off the list)
         next repeat
      end if
      put i & tab & sFound[i]["kind"] & tab & fiOneLine(sFound[i]["name"]) & tab & fiOneLine(sFound[i]["card"]) & tab & \
            fiOneLine(sFound[i]["stack"]) & tab & sFound[i]["places"] & tab & sFound[i]["done"] & tab & \
            (sFound[i]["problem"] is not empty or sFound[i]["broken"] is not empty) & tab & sFound[i]["open"] & return after tLines
   end repeat
   delete the last char of tLines
   return tLines
end fiTable

private function fiOneLine pText
   replace return with space in pText
   replace tab with space in pText
   return pText
end fiOneLine

-- The scripts that could not be read (their stack has a password)
function fiLocked
   return sLocked
end fiLocked

-- The files of a folder that were not searched, as another stack of the
-- same name is in memory
function fiNotLoaded
   return sNotLoaded
end fiNotLoaded

-- Takes something off the list: all of one that was found, or with
-- pPlaces (some of its fiPlaces) only these
command fiLeaveOut pNumber, pPlaces
   local tPlace, tWhere, tOut, tValues, tSettled, tMost, i
   if pPlaces is empty then
      put empty into sFound[pNumber]
      exit fiLeaveOut
   end if
   repeat for each element tPlace in pPlaces
      if tPlace["new"] is true then
         next repeat
      end if
      put tPlace["first"] & comma & tPlace["last"] & ",out" & return after tOut[fiWhere(tPlace["kind"], tPlace["set"], tPlace["key"])]
      subtract 1 from sFound[pNumber]["places"]
      if tPlace["kept"] is not true then
         subtract 1 from sFound[pNumber]["open"]
      end if
   end repeat
   if sFound[pNumber]["places"] < 1 then
      put empty into sFound[pNumber]
      exit fiLeaveOut
   end if
   put fiValues(pNumber) into tValues
   put the number of elements of tValues into tMost
   repeat with i = 1 to tMost
      put fiWhere(tValues[i]["kind"], tValues[i]["set"], tValues[i]["key"]) into tWhere
      if tOut[tWhere] is empty then
         next repeat
      end if
      put fiSettled(pNumber, tValues[i]) into tSettled
      if tSettled is not empty then
         put return after tSettled
      end if
      put tOut[tWhere] after tSettled
      delete the last char of tSettled
      sort lines of tSettled ascending numeric by item 1 of each
      put tSettled into sFound[pNumber]["settled"][tWhere]["at"]
      put tValues[i]["value"] into sFound[pNumber]["settled"][tWhere]["in"]
   end repeat
end fiLeaveOut

-- Every place in one of what was found, the first kMostPlaces: an array of
-- arrays with
--    "kind"   one of fiBegin's "in"; or "part" (a link, a font of a field's
--             text), "setName", "keyName" or "arrayKey"
--    "what"   what that is called: "Script", "toolTip", "Custom uKey"
--    "line"   the line in it, when it can have several
--    "text"   the line, without the blanks around it
--    "from", "to"  the characters of "text" that were found
--    "first", "last"  the characters of the whole value
--    "found"  what was found there (not more than 200 characters of it)
--    "chars"  of a part, the characters of the field that have it ("0,0":
--             its line)
--    "kept"   true when it is not replaced
--    "new"    true when it was replaced: it is what is there now
function fiPlaces pNumber
   local tValues, tPlaces, tCount, tSpots, tSpot, tNew, tMost, i
   if sFound[pNumber]["kind"] is empty then
      return empty
   end if
   if sWhat["scope"] is not "globals" and there is not a (sFound[pNumber]["object"]) then
      return empty
   end if
   put 0 into tCount
   put fiValues(pNumber) into tValues
   put the number of elements of tValues into tMost
   repeat with i = 1 to tMost
      if tCount >= kMostPlaces then
         exit repeat
      end if
      put fiOpenSpots(pNumber, tValues[i], kMostPlaces - tCount) into tSpots
      -- (and what was replaced in it)
      put empty into tNew
      repeat for each line tSpot in fiSettled(pNumber, tValues[i])
         if item 3 of tSpot is "new" then
            put tSpot & return after tNew
         end if
      end repeat
      if tNew is not empty then
         put tNew before tSpots
         sort lines of tSpots ascending numeric by item 1 of each
      end if
      fiAddPlaces tValues[i], tSpots, tPlaces, tCount
   end repeat
   return tPlaces
end fiPlaces

-- The places pSpots of one value
private command fiAddPlaces pValue, pSpots, @xPlaces, @xCount
   local tSpot, tPlace, tLine, tSeen, tText
   put 1 into tLine
   put 1 into tSeen
   repeat for each line tSpot in pSpots
      if xCount >= kMostPlaces then
         exit repeat
      end if
      -- (the line the place begins in, counted from the last one)
      if item 1 of tSpot > tSeen then
         put char tSeen to (item 1 of tSpot - 1) of pValue["value"] into tText
         set the itemDelimiter to return
         add the number of items of (tText & "x") - 1 to tLine
         set the itemDelimiter to comma
         put item 1 of tSpot into tSeen
      end if
      put empty into tPlace
      put pValue["kind"] into tPlace["kind"]
      put pValue["key"] into tPlace["key"]
      put pValue["set"] into tPlace["set"]
      put fiNameOf(pValue) into tPlace["what"]
      if item 3 of tSpot is "new" then
         put true into tPlace["new"]
      else
         put pValue["kept"] is true or pValue["joined"] is true or item 2 of tSpot < item 1 of tSpot into tPlace["kept"]
      end if
      if pValue["kind"] is among the items of "script,field,button,global,custom" then
         put tLine into tPlace["line"]
      else if pValue["kind"] is "part" then
         -- (that of the text which has it, and its characters)
         put pValue["line"] into tPlace["line"]
         put pValue["first"] & comma & pValue["last"] into tPlace["chars"]
      end if
      put item 1 of tSpot into tPlace["first"]
      put item 2 of tSpot into tPlace["last"]
      put tSpot into tPlace["spot"]
      put char (item 1 of tSpot) to min(item 2 of tSpot, item 1 of tSpot + 199) of pValue["value"] into tPlace["found"]
      if sWhat["pattern"] is true and tPlace["new"] is not true then
         put pValue["value"] into tPlace["value"]
      end if
      fiShownLine pValue["value"], tPlace
      add 1 to xCount
      put tPlace into xPlaces[xCount]
   end repeat
end fiAddPlaces

-- What a place is called
private function fiNameOf pValue
   local tKey
   put pValue["key"] into tKey
   replace numToByte(0) with "][" in tKey
   switch pValue["kind"]
      case "name"
         return "Name"
      case "script"
         return "Script"
      case "field"
         return "Text"
      case "button"
         return "Contents"
      case "other"
         return tKey
      case "setName"
         return "Name of a property set"
      case "keyName"
         return "Name of a custom property"
      case "custom"
         if pValue["set"] is not "customKeys" then
            return pValue["set"] & "[" & tKey & "]"
         end if
         if "][" is in tKey then
            put "[" into char (offset("][", tKey)) to (offset("][", tKey) + 1) of tKey
            put "]" after tKey
         end if
         return tKey
      case "arrayKey"
         return "Key in an array"
      case "part"
         return tKey
      case "global"
         if tKey is not empty then
            -- (of an array)
            return "[" & tKey & "]"
         end if
         return "Contents"
   end switch
   return pValue["kind"]
end fiNameOf

-- The line around a place: "text", with "from" and "to" in it
private command fiShownLine pValue, @xPlace
   local tStart, tEnd, tBlank, tFirst, tLast
   put xPlace["first"] into tFirst
   put max(xPlace["last"], tFirst - 1) into tLast
   -- (from its beginning, or not far before the place in a long line)
   put tFirst into tStart
   repeat while tStart > 1 and char tStart - 1 of pValue is not return and tFirst - tStart < kShownBefore * 4
      subtract 1 from tStart
   end repeat
   put offset(return, pValue, max(0, tFirst - 1)) into tEnd
   if tEnd is 0 then
      put the number of chars of pValue into tEnd
   else
      put tFirst - 1 + tEnd - 1 into tEnd
   end if
   put min(tEnd, tStart + kShownLine) into tEnd
   -- (without the blanks that it begins with)
   repeat while tStart < tFirst and char tStart of pValue is among the chars of (space & tab)
      add 1 to tStart
   end repeat
   put char tStart to tEnd of pValue into xPlace["text"]
   replace tab with space in xPlace["text"]
   replace return with space in xPlace["text"]
   put tFirst - tStart + 1 into xPlace["from"]
   put min(tLast, tEnd) - tStart + 1 into xPlace["to"]
   if tStart > 1 and char tStart - 1 of pValue is not among the chars of (return & space & tab) then
      put numToCodepoint(8230) before xPlace["text"]
      add 1 to xPlace["from"]
      add 1 to xPlace["to"]
   end if
end fiShownLine

-- The places of a pattern in a script whose statements that go on over
-- several lines are taken as one, as places of the script as it is
private function fiJoinedSpots pScript, pMost
   local tSpots, tSpot, tMoved, tSkips, tFrom, tAt, tFirst, tLast, tSkip, tCount
   -- where, in the script with its lines joined, two characters were left out
   put 0 into tFrom
   put 0 into tCount
   repeat
      put offset("\" & return, pScript, tFrom) into tAt
      if tAt is 0 then
         exit repeat
      end if
      add tAt to tFrom
      put tFrom - 2 * tCount & return after tSkips
      add 1 to tCount
      add 1 to tFrom
   end repeat
   put fiSpots(fiJoined(pScript), pMost) into tSpots
   repeat for each line tSpot in tSpots
      put item 1 of tSpot into tFirst
      put item 2 of tSpot into tLast
      repeat for each line tSkip in tSkips
         if tSkip <= item 1 of tSpot then
            add 2 to tFirst
         end if
         if tSkip <= item 2 of tSpot then
            add 2 to tLast
         else
            exit repeat
         end if
      end repeat
      put tFirst & comma & tLast & return after tMoved
   end repeat
   delete the last char of tMoved
   return tMoved
end fiJoinedSpots

################################################################################
#
# Replacing, and taking it back
#

-- Replaces what was looked for with pWith in those of what was found whose
-- numbers pNumbers has (one a line), except where that was done already.
-- With pCapitals true what is put in gets the capitals of what was there.
-- With pPlaces (some of the fiPlaces of the one that pNumbers is) only
-- these are replaced. The object pTell, if there is one, is told how far
-- it is when it takes longer (fiTell).
--
-- Returns an array: "places" and "objects" (how many were replaced),
-- "failed" (in how many objects something could not be), "broken" (the
-- scripts that no longer compile) and "stacks" (the main stacks that were
-- changed, one a line). Each object's "done", "problem" and, for a script,
-- "broken" (the line that does not compile) are in fiFound after it.
function fiReplace pNumbers, pWith, pCapitals, pPlaces, pTell
   local tNumber, tReport, tStacks, tOnly, tPlace, tDone, tChanged, tAt, tAll
   repeat for each item tNumber in "places,objects,failed,broken"
      put 0 into tReport[tNumber]
   end repeat
   repeat for each element tPlace in pPlaces
      put true into tOnly[fiWhere(tPlace["kind"], tPlace["set"], tPlace["key"]) & comma & tPlace["first"]]
   end repeat
   put pCapitals is true into sCapitals
   add 1 to sReplacing
   put 0 into tAt
   put the number of lines of pNumbers into tAll
   put the milliseconds + kTellAfter into sTellAt
   lock screen
   repeat for each line tNumber in pNumbers
      fiTell pTell, tAt, tAll
      add 1 to tAt
      if sFound[tNumber]["kind"] is empty then
         next repeat
      end if
      put sFound[tNumber]["done"] into tDone
      fiReplaceIn tNumber, pWith, tOnly
      if sFound[tNumber]["done"] > tDone then
         add sFound[tNumber]["done"] - tDone to tReport["places"]
         add 1 to tReport["objects"]
         put true into tChanged[tNumber]
      end if
      if sFound[tNumber]["problem"] is not empty then
         add 1 to tReport["failed"]
      end if
      if sFound[tNumber]["broken"] is not empty then
         add 1 to tReport["broken"]
      end if
   end repeat
   fiNameRenamed
   -- (when all is done: a stack's name can have been among it)
   repeat for each key tNumber in tChanged
      if sFound[tNumber]["main"] is not empty then
         put true into tStacks[sFound[tNumber]["main"]]
      end if
   end repeat
   -- (the oldest can no longer be taken back)
   repeat while fiCanUndo() and sUndo[sUndoFirst]["replacing"] <= sReplacing - kMostUndone
      delete variable sUndo[sUndoFirst]
      add 1 to sUndoFirst
   end repeat
   put the keys of tStacks into tReport["stacks"]
   fiTellIDE tReport["stacks"]
   return tReport
end fiReplace

-- Tells how far a replacing is, or taking it back: sends fiReplacing to the
-- object pTell with how many are done and how many there are, a few times a
-- second once it takes longer. (Each object that gets another name is told
-- to everyone in the IDE: a thousand of them take ten seconds.)
private command fiTell pTell, pDone, pAll
   if pTell is empty or the milliseconds < sTellAt then
      exit fiTell
   end if
   unlock screen
   dispatch "fiReplacing" to pTell with pDone, pAll
   lock screen
   put the milliseconds + kTellEach into sTellAt
end fiTell

-- Replaces in one object: what parts of a text have before the text itself
-- moves them, its name last, and the names of its custom properties after
-- their values
private command fiReplaceIn pNumber, pWith, pOnly
   local tValues, tObject, tSpots, tProblem, tKind, i, tMost
   put empty into sFound[pNumber]["problem"]
   put empty into sFound[pNumber]["broken"]
   put sFound[pNumber]["object"] into tObject
   if sFound[pNumber]["kind"] is not "global" and there is not a tObject then
      put "It is not there any more." into sFound[pNumber]["problem"]
      exit fiReplaceIn
   end if
   put fiValues(pNumber) into tValues
   put the number of elements of tValues into tMost
   repeat for each item tKind in "script,part,field,button,global,other,custom,keyName,setName,name"
      repeat with i = 1 to tMost
         if tValues[i]["kind"] is not tKind or tValues[i]["kept"] is true or tValues[i]["joined"] is true then
            next repeat
         end if
         put fiOpenSpots(pNumber, tValues[i], the number of chars of tValues[i]["value"], pOnly) into tSpots
         if tSpots is empty or item 2 of line 1 of tSpots < item 1 of tSpots then
            next repeat
         end if
         fiChange pNumber, tValues[i], tSpots, pWith
         if the result is not empty and tProblem is empty then
            put the result into tProblem
         end if
      end repeat
   end repeat
   put tProblem into sFound[pNumber]["problem"]
end fiReplaceIn

-- Whether two texts are the same, letter by letter. (1.0 is not "01": the
-- engine compares what looks like numbers as numbers.)
private function fiSame pOne, pOther
   set the caseSensitive to true
   return ("x" & pOne) is ("x" & pOther)
end fiSame

-- Makes one change, in the places pSpots of a value, and notes how it was.
-- Returns empty, or why not.
private command fiChange pNumber, pValue, pSpots, pWith
   local tStep, tProblem, tWhere, tCount
   -- ("kind", "key", "set" and, of a part, its characters)
   put pValue into tStep
   delete variable tStep["value"]
   put pValue["value"] into tStep["old"]
   put pSpots into tStep["spots"]
   put fiReplaced(tStep["old"], pSpots, pWith, tStep["with"], tStep["newSpots"]) into tStep["new"]
   if fiSame(tStep["new"], tStep["old"]) then
      -- (the same as it was)
      return empty
   end if
   put sFound[pNumber] into tStep["target"]
   put pNumber into tStep["number"]
   put sSearch into tStep["search"]
   put sReplacing into tStep["replacing"]
   if pValue["kind"] is "field" then
      -- (with its styles)
      put the styledText of fiFieldOf(tStep["target"]) into tStep["styled"]
   end if
   put fiPut(tStep, false) into tProblem
   if tStep["broken"] is not empty then
      put tStep["broken"] into sFound[pNumber]["broken"]
   end if
   if tProblem is not empty then
      return tProblem
   end if
   -- (how it is now: what is not like this any more is not taken back)
   put fiNow(tStep) into tStep["now"]
   if pValue["kind"] is "field" then
      put the styledText of fiFieldOf(tStep["target"]) into tStep["styledNow"]
   end if
   add 1 to sUndoLast
   put tStep into sUndo[sUndoLast]
   -- what is settled in it now
   put the number of lines of pSpots into tCount
   add tCount to sFound[pNumber]["done"]
   subtract tCount from sFound[pNumber]["open"]
   put fiWhere(pValue["kind"], pValue["set"], pValue["key"]) into tWhere
   put fiSettledWith(sFound[pNumber]["settled"][tWhere]["at"], pSpots, tStep["newSpots"]) into sFound[pNumber]["settled"][tWhere]["at"]
   put tStep["new"] into sFound[pNumber]["settled"][tWhere]["in"]
   if pValue["kind"] is among the items of "keyName,setName" then
      fiRenamedProperty pNumber, pValue["kind"], pValue["set"], tStep["old"], tStep["new"]
   end if
   return empty
end fiChange

################################################################################
#
# What is settled: the places that were replaced, and those taken off the
# list. They are not replaced (again), also when what was put in has what is
# looked for in it, as "invoices" has "invoice".
#

-- What an object holds is told apart by this
private function fiWhere pKind, pSet, pKey
   return pKind & numToByte(1) & pSet & numToByte(1) & pKey
end fiWhere

-- The settled places of a value: the first and the last character, and
-- "new" (replaced) or "out" (taken off the list), one a line. When it was
-- changed otherwise since, as in the Script Editor, those before and after
-- that change are still known, and those within it are not.
private function fiSettled pNumber, pValue
   local tWhere, tSettled, tWas, tStart, tEnd, tMoved, tLine, tNow
   put fiWhere(pValue["kind"], pValue["set"], pValue["key"]) into tWhere
   put sFound[pNumber]["settled"][tWhere]["at"] into tSettled
   if tSettled is empty then
      return empty
   end if
   put sFound[pNumber]["settled"][tWhere]["in"] into tWas
   if fiSame(tWas, pValue["value"]) then
      return tSettled
   end if
   put fiSameStart(tWas, pValue["value"]) into tStart
   put the number of chars of tWas - fiSameEnd(tWas, pValue["value"], tStart) into tEnd
   put the number of chars of pValue["value"] - the number of chars of tWas into tMoved
   repeat for each line tLine in tSettled
      if item 2 of tLine <= tStart then
         put tLine & return after tNow
      else if item 1 of tLine > tEnd then
         put item 1 of tLine + tMoved & comma & item 2 of tLine + tMoved & comma & item 3 of tLine & return after tNow
      end if
   end repeat
   delete the last char of tNow
   put tNow into sFound[pNumber]["settled"][tWhere]["at"]
   put pValue["value"] into sFound[pNumber]["settled"][tWhere]["in"]
   return tNow
end fiSettled

-- How many characters two texts have in common from the beginning
private function fiSameStart pOne, pOther
   local tLow, tHigh, tMiddle
   put 0 into tLow
   put min(the number of chars of pOne, the number of chars of pOther) into tHigh
   repeat while tLow < tHigh
      put (tLow + tHigh + 1) div 2 into tMiddle
      if fiSame(char tLow + 1 to tMiddle of pOne, char tLow + 1 to tMiddle of pOther) then
         put tMiddle into tLow
      else
         put tMiddle - 1 into tHigh
      end if
   end repeat
   return tLow
end fiSameStart

-- And how many from the end, not counting the first pStart again
private function fiSameEnd pOne, pOther, pStart
   local tLow, tHigh, tMiddle
   put 0 into tLow
   put min(the number of chars of pOne, the number of chars of pOther) - pStart into tHigh
   repeat while tLow < tHigh
      put (tLow + tHigh + 1) div 2 into tMiddle
      if fiSame(char (- tMiddle) to (- tLow - 1) of pOne, char (- tMiddle) to (- tLow - 1) of pOther) then
         put tMiddle into tLow
      else
         put tMiddle - 1 into tHigh
      end if
   end repeat
   return tLow
end fiSameEnd

-- The places of what is looked for in one value of what was found, without
-- those that are settled; with pOnly (from fiReplace), only those it has
private function fiOpenSpots pNumber, pValue, pMost, pOnly
   local tSpots, tSpot, tSettled, tWhere, tCount, tAt, tOpen
   put fiSettled(pNumber, pValue) into tSettled
   if pValue["joined"] is true then
      -- (the statement goes on over several lines of the script)
      put fiJoinedSpots(pValue["value"], pMost + the number of lines of tSettled) into tSpots
   else
      put fiSpots(pValue["value"], pMost + the number of lines of tSettled) into tSpots
   end if
   if tSpots is empty and tSettled is empty and pValue["value"] is not empty and fiMatches(pValue["value"]) then
      -- (found, but nothing of it: a pattern such as x*)
      put "1,0" into tSpots
   end if
   if tSettled is empty and pOnly is empty then
      return tSpots
   end if
   put fiWhere(pValue["kind"], pValue["set"], pValue["key"]) into tWhere
   put the number of lines of tSettled into tCount
   split tSettled by return
   put 1 into tAt
   repeat for each line tSpot in tSpots
      -- (both are in order)
      repeat while tAt <= tCount and item 2 of tSettled[tAt] < item 1 of tSpot
         add 1 to tAt
      end repeat
      if tAt <= tCount and item 1 of tSettled[tAt] <= item 2 of tSpot then
         next repeat
      end if
      if pOnly is an array and pOnly[tWhere & comma & item 1 of tSpot] is not true then
         next repeat
      end if
      put tSpot & return after tOpen
   end repeat
   delete the last char of tOpen
   return tOpen
end fiOpenSpots

-- The settled places of a value once its places pSpots have become pNew,
-- which are settled then
private function fiSettledWith pSettled, pSpots, pNew
   local tResult, tLine, tAt, tCount, tMoved
   put the number of lines of pSpots into tCount
   split pSpots by return
   split pNew by return
   put 1 into tAt
   put 0 into tMoved
   repeat for each line tLine in pSettled
      repeat while tAt <= tCount and item 1 of pSpots[tAt] < item 1 of tLine
         put pNew[tAt] & ",new" & return after tResult
         put item 2 of pNew[tAt] - item 2 of pSpots[tAt] into tMoved
         add 1 to tAt
      end repeat
      put item 1 of tLine + tMoved & comma & item 2 of tLine + tMoved & comma & item 3 of tLine & return after tResult
   end repeat
   repeat while tAt <= tCount
      put pNew[tAt] & ",new" & return after tResult
      add 1 to tAt
   end repeat
   delete the last char of tResult
   return tResult
end fiSettledWith

-- And the other way round: what was put in at pNew is taken back, and the
-- places are pSpots again
private function fiSettledWithout pSettled, pSpots, pNew
   local tResult, tLine, tAt, tCount, tMoved
   put the number of lines of pSpots into tCount
   split pSpots by return
   split pNew by return
   put 1 into tAt
   put 0 into tMoved
   repeat for each line tLine in pSettled
      repeat while tAt <= tCount and item 1 of pNew[tAt] < item 1 of tLine
         put item 2 of pSpots[tAt] - item 2 of pNew[tAt] into tMoved
         add 1 to tAt
      end repeat
      if tAt <= tCount and item 3 of tLine is "new" and item 1 to 2 of tLine is pNew[tAt] then
         put item 2 of pSpots[tAt] - item 2 of pNew[tAt] into tMoved
         add 1 to tAt
         next repeat
      end if
      put item 1 of tLine + tMoved & comma & item 2 of tLine + tMoved & comma & item 3 of tLine & return after tResult
   end repeat
   delete the last char of tResult
   return tResult
end fiSettledWithout

-- What is settled in a custom property or a set of them that has another
-- name now
private command fiRenamedProperty pNumber, pKind, pSet, pOld, pNew
   local tWas, tNow, tWhere, tPart
   put sFound[pNumber]["settled"] into tWas
   set the itemDelimiter to numToByte(1)
   repeat for each key tWhere in tWas
      put tWhere into tPart
      if pKind is "setName" and fiSame(item 2 of tPart, pOld) then
         put pNew into item 2 of tPart
      end if
      if pKind is "keyName" and fiSame(item 2 of tPart, pSet) and item 1 of tPart is among the lines of ("custom" & return & "keyName") then
         if fiSame(item 3 of tPart, pOld) then
            put pNew into item 3 of tPart
         else if item 3 of tPart begins with (pOld & numToByte(0)) then
            put pNew into char 1 to (the number of chars of pOld) of item 3 of tPart
         end if
      end if
      put tWas[tWhere] into tNow[tPart]
   end repeat
   put tNow into sFound[pNumber]["settled"]
end fiRenamedProperty

################################################################################
#
# Changing what an object holds
#

-- Puts a step's new value where it belongs, or with pBack its old one.
-- Returns empty, or why it could not.
private function fiPut @xStep, pBack
   local tObject, tValue, tError, tResult, tArray, tFrom, tName, tLocked, tProblem
   put xStep["target"]["object"] into tObject
   if pBack then
      put xStep["old"] into tValue
      put xStep["new"] into tFrom
   else
      put xStep["new"] into tValue
      put xStep["old"] into tFrom
   end if
   put the lockMessages into tLocked
   try
      switch xStep["kind"]
         case "script"
            set the script of tObject to tValue
            put the result into tResult
            if tResult is not empty and not pBack then
               put item 2 of line 1 of tResult into xStep["broken"]
            end if
            break
         case "field"
            fiPutText xStep, pBack
            break
         case "button"
            set the text of tObject to tValue
            break
         case "part"
            put fiPartOf(fiFieldOf(xStep["target"]), xStep) into tObject
         case "other"
            put xStep["key"] into tName
            set the tName of tObject to tValue
            if not fiSame(fiProperty(tObject, tName), tValue) then
               -- (the engine took it otherwise, or not at all)
               if fiSame(fiProperty(tObject, tName), tFrom) then
                  put "Its" && tName && "cannot be" && fiQuoted(tValue) & "." into tProblem
               end if
            end if
            break
         case "custom"
         case "keyName"
         case "setName"
            put fiPutCustom(xStep, tValue, tFrom) into tProblem
            break
         case "global"
            if xStep["key"] is empty then
               fiSetGlobal xStep["target"]["name"], tValue
            else
               put fiGlobal(xStep["target"]["name"]) into tArray
               fiIntoArray tArray, xStep["key"], tValue
               fiSetGlobal xStep["target"]["name"], tArray
            end if
            break
         case "name"
            put fiPutName(xStep, tValue) into tProblem
      end switch
   catch tError
      put fiWhyNot(tError) into tProblem
   end try
   set the lockMessages to tLocked
   return tProblem
end fiPut

-- What is now where a step was made
private function fiNow pStep
   local tObject
   put pStep["target"]["object"] into tObject
   set the wholeMatches to true
   switch pStep["kind"]
      case "script"
         return the script of tObject
      case "field"
         return the text of fiFieldOf(pStep["target"])
      case "button"
         return the text of tObject
      case "part"
         return fiProperty(fiPartOf(fiFieldOf(pStep["target"]), pStep), pStep["key"])
      case "other"
         return fiProperty(tObject, pStep["key"])
      case "name"
         return the short name of tObject
      case "setName"
         return pStep["new"] is among the lines of the customPropertySets of tObject
      case "keyName"
         return pStep["new"] is among the keys of fiSet(tObject, pStep["set"])
      case "custom"
         return fiOfArray(fiSet(tObject, pStep["set"]), pStep["key"])
      case "global"
         if pStep["key"] is empty then
            return fiGlobal(pStep["target"]["name"])
         end if
         return fiOfArray(fiGlobal(pStep["target"]["name"]), pStep["key"])
   end switch
   return empty
end fiNow

-- What the engine says when it will not change something, in words
private function fiWhyNot pError
   switch item 1 of line 1 of pError
      case 345
         return "Its script is running."
   end switch
   if "cantModify" is in pError then
      return "Its stack cannot be modified."
   end if
   return "It could not be changed."
end fiWhyNot

private function fiQuoted pText
   if the number of lines of pText > 1 or the number of chars of pText > 40 then
      put char 1 to 39 of line 1 of pText & numToCodepoint(8230) into pText
   end if
   return numToCodepoint(8220) & pText & numToCodepoint(8221)
end fiQuoted

-- The text of a field, place by place, so that each word keeps its style
private command fiPutText pStep, pBack
   local tField, tStyled, tWas, tText, tWith, tSpots, tSpot, i
   set the caseSensitive to true
   put fiFieldOf(pStep["target"]) into tField
   put the styledText of tField into tWas
   if pBack then
      put pStep["old"] into tText
      put pStep["newSpots"] into tSpots
      put 0 into i
      repeat for each line tSpot in pStep["spots"]
         add 1 to i
         put char (item 1 of tSpot) to (item 2 of tSpot) of tText into tWith[i]
      end repeat
      if tWas is pStep["styledNow"] then
         -- (as it was, exactly)
         put pStep["styled"] into tStyled
      else
         -- (its styles have been changed since)
         put fiRestyled(tWas, tSpots, tWith) into tStyled
      end if
   else
      put pStep["new"] into tText
      put pStep["spots"] into tSpots
      put pStep["with"] into tWith
      put fiRestyled(tWas, tSpots, tWith) into tStyled
   end if
   fiSetStyled tField, tStyled
   if fiSame(the text of tField, tText) then
      exit fiPutText
   end if
   -- (a letter and its accent in two styles, perhaps: the engine does it)
   fiSetStyled tField, tWas
   repeat with i = the number of lines of tSpots down to 1
      put line i of tSpots into tSpot
      if item 2 of tSpot < item 1 of tSpot then
         put tWith[i] before char (item 1 of tSpot) of tField
      else
         set the text of char (item 1 of tSpot) to (item 2 of tSpot) of tField to tWith[i]
      end if
   end repeat
   if not fiSame(the text of tField, tText) then
      -- (never half)
      set the text of tField to tText
   end if
end fiPutText

-- A field's text with its styles; it stays scrolled as it is, and the same
-- lines stay chosen
private command fiSetStyled pField, pStyled
   local tAcross, tDown, tLines, tLocked
   put the hScroll of pField into tAcross
   put the vScroll of pField into tDown
   put the hilitedLines of pField into tLines
   put the lockMessages into tLocked
   lock messages
   set the styledText of pField to pStyled
   if tLines is not empty and the hilitedLines of pField is not tLines then
      set the hilitedLines of pField to tLines
   end if
   if the hScroll of pField is not tAcross then
      set the hScroll of pField to tAcross
   end if
   if the vScroll of pField is not tDown then
      set the vScroll of pField to tDown
   end if
   set the lockMessages to tLocked
end fiSetStyled

-- The styled text pStyled with pWith (by number) in its places pSpots. What
-- is put in has the style of what was there. (The engine gives what is put
-- into a chunk of a field the style of what is before it: the word after a
-- bold one would become bold, and a bold word alone would not stay so. And
-- this is many times faster in a long text.)
private function fiRestyled pStyled, pSpots, pWith
   local tNew, tLines, tRuns, tCount, tAt, tStart, tEnd, tCut, tFrom, tText, tPut, tRun, tMost, tLast, i, j
   put the number of lines of pSpots into tCount
   split pSpots by return
   -- the next place, and the last character of the one before it
   put 1 into tAt
   put 0 into tCut
   -- the character that a run begins with
   put 1 into tStart
   put 0 into tLines
   put the number of elements of pStyled into tLast
   repeat with i = 1 to tLast
      if i is 1 or tCut < tStart - 1 then
         -- (the return before this line is still there)
         add 1 to tLines
         put 0 into tRuns
         put pStyled[i] into tNew[tLines]
         delete variable tNew[tLines]["runs"]
      end if
      put empty into tRun
      put the number of elements of pStyled[i]["runs"] into tMost
      repeat with j = 1 to tMost
         put pStyled[i]["runs"][j] into tRun
         put tRun["text"] into tText
         put tStart + the number of chars of tText - 1 into tEnd
         if tCut < tStart and (tAt > tCount or item 1 of pSpots[tAt] > tEnd) then
            -- (nothing is in it)
            add 1 to tRuns
            put tRun into tNew[tLines]["runs"][tRuns]
            put tEnd + 1 into tStart
            next repeat
         end if
         put empty into tPut
         put max(tStart, tCut + 1) into tFrom
         repeat while tAt <= tCount and item 1 of pSpots[tAt] <= tEnd
            if item 1 of pSpots[tAt] > tFrom then
               put char (tFrom - tStart + 1) to (item 1 of pSpots[tAt] - tStart) of tText after tPut
            end if
            put pWith[tAt] after tPut
            put item 2 of pSpots[tAt] into tCut
            put tCut + 1 into tFrom
            add 1 to tAt
         end repeat
         if tFrom <= tEnd then
            put char (tFrom - tStart + 1) to -1 of tText after tPut
         end if
         fiAddRun tNew, tLines, tRuns, tRun, tPut
         put tEnd + 1 into tStart
      end repeat
      -- (a place that begins with the return at the line's end, or what was
      -- taken out at the very end of the text)
      repeat while tAt <= tCount and item 1 of pSpots[tAt] <= tStart
         fiAddRun tNew, tLines, tRuns, tRun, pWith[tAt]
         put item 2 of pSpots[tAt] into tCut
         add 1 to tAt
      end repeat
      add 1 to tStart
   end repeat
   return tNew
end fiRestyled

-- pText at the end of the line pLines of a styled text, in the style of
-- pRun. A return in it begins a line like that one.
private command fiAddRun @xNew, @xLines, @xRuns, pRun, pText
   local tLine, tStyle, tFirst
   if pText is empty then
      exit fiAddRun
   end if
   put xNew[xLines]["style"] into tStyle
   put true into tFirst
   -- (with one more return, so that one at its end counts)
   repeat for each line tLine in pText & return
      if not tFirst then
         add 1 to xLines
         put 0 into xRuns
         put tStyle into xNew[xLines]["style"]
      end if
      put false into tFirst
      if tLine is not empty then
         add 1 to xRuns
         put tLine into pRun["text"]
         put pRun into xNew[xLines]["runs"][xRuns]
      end if
   end repeat
end fiAddRun

-- Custom properties: a value, or one in an array that is the value; or the
-- name of one, or of a set of them. They are set without messages, so that
-- no setProp handler makes something else of them.
private function fiPutCustom pStep, pValue, pFrom
   local tObject, tSet, tArray, tSets, tWas, tValue, tAt
   put pStep["target"]["object"] into tObject
   put pStep["set"] into tSet
   set the wholeMatches to true
   lock messages
   if pStep["kind"] is "setName" then
      if pValue is empty then
         return "The name of a property set would be empty."
      end if
      put the customPropertySets of tObject into tSets
      if pValue is among the lines of tSets and not (pValue is pFrom) then
         return "There is a property set" && fiQuoted(pValue) && "already."
      end if
      put the customProperties[pFrom] of tObject into tArray
      put the customPropertySet of tObject into tWas
      put lineOffset(pFrom, tSets) into tAt
      put pValue into line tAt of tSets
      set the customPropertySet of tObject to empty
      set the customPropertySets of tObject to tSets
      set the customProperties[pValue] of tObject to tArray
      if tWas is pFrom then
         set the customPropertySet of tObject to pValue
      else
         set the customPropertySet of tObject to tWas
      end if
      return empty
   end if
   put fiSet(tObject, tSet) into tArray
   if pStep["kind"] is "keyName" then
      if pValue is empty then
         return "The name of a custom property would be empty."
      end if
      if return is in pValue then
         return "The name of a custom property cannot have a return in it."
      end if
      if pValue is among the keys of tArray and not (pValue is pFrom) then
         return "There is a custom property" && fiQuoted(pValue) && "already."
      end if
      put tArray[pFrom] into tValue
      delete variable tArray[pFrom]
      put tValue into tArray[pValue]
   else
      fiIntoArray tArray, pStep["key"], pValue
   end if
   fiSetSet tObject, tSet, tArray
   return empty
end fiPutCustom

-- Sets the properties of a set
private command fiSetSet pObject, pSet, pArray
   local tWas
   if pSet is not "customKeys" then
      set the customProperties[pSet] of pObject to pArray
      exit fiSetSet
   end if
   put the customPropertySet of pObject into tWas
   if tWas is not empty then
      set the customPropertySet of pObject to empty
   end if
   set the customProperties of pObject to pArray
   if tWas is not empty then
      set the customPropertySet of pObject to tWas
   end if
end fiSetSet

-- Puts pValue into the array at the end of a path of keys, and takes it
-- from there
private command fiIntoArray @xArray, pPath, pValue
   local tInner
   set the itemDelimiter to numToByte(0)
   if the number of items of pPath < 2 then
      put pValue into xArray[pPath]
      exit fiIntoArray
   end if
   put xArray[item 1 of pPath] into tInner
   fiIntoArray tInner, item 2 to -1 of pPath, pValue
   put tInner into xArray[item 1 of pPath]
end fiIntoArray

private function fiOfArray pArray, pPath
   set the itemDelimiter to numToByte(0)
   if the number of items of pPath < 2 then
      return pArray[pPath]
   end if
   return fiOfArray(pArray[item 1 of pPath], item 2 to -1 of pPath)
end fiOfArray

-- A name. A stack's is in the long id of everything in it, so what was
-- found in it is called otherwise from then on.
private function fiPutName @xStep, pName
   local tObject, tKind, tWas, tNow, tPart, i
   put xStep["target"]["object"] into tObject
   put xStep["target"]["kind"] into tKind
   if pName is empty then
      return "Its name would be empty."
   end if
   if tKind is not "stack" then
      set the name of tObject to pName
      if not fiSame(the short name of tObject, pName) then
         return "It cannot be called" && fiQuoted(pName) & "."
      end if
      put pName into xStep["target"]["name"]
      if tKind is "card" then
         put "card" && the short id of tObject into tPart
      else
         put xStep["target"]["id"] into tPart
      end if
      put pName into sRenamed[xStep["target"]["home"]][tPart]
      return empty
   end if
   if there is a stack pName and the long id of stack pName is not tObject then
      return "There is a stack" && fiQuoted(pName) && "already."
   end if
   put the long id of tObject into tWas
   set the name of tObject to pName
   if there is a tObject then
      -- (its long id is its file)
      put the long id of tObject into tNow
   else
      put "stack " & quote & pName & quote into tNow
      -- (a substack: stack "Settings" of stack "Shop")
      if word 3 of tWas is "of" then
         put " of " & word 4 to -1 of tWas after tNow
      end if
   end if
   if there is not a tNow or not fiSame(the short name of tNow, pName) then
      return "It cannot be called" && fiQuoted(pName) & "."
   end if
   put the long id of tNow into tNow
   -- (what was renamed in it is noted by its old name)
   fiNameRenamed
   repeat with i = 1 to sFoundCount
      fiRenamedStack sFound[i], tWas, tNow, pName
   end repeat
   fiRenamedStack xStep["target"], tWas, tNow, pName
   return empty
end fiPutName

-- Gives what was found the names that its controls and cards have now. (In
-- one go when all are changed: there can be thousands.)
private command fiNameRenamed
   local i, tHome
   if sRenamed is empty then
      exit fiNameRenamed
   end if
   repeat with i = 1 to sFoundCount
      put sFound[i]["home"] into tHome
      if sRenamed[tHome] is empty then
         next repeat
      end if
      if sFound[i]["id"] is not empty and sRenamed[tHome][sFound[i]["id"]] is not empty then
         put sRenamed[tHome][sFound[i]["id"]] into sFound[i]["name"]
      end if
      if sFound[i]["cardId"] is not empty and sRenamed[tHome]["card" && sFound[i]["cardId"]] is not empty then
         put sRenamed[tHome]["card" && sFound[i]["cardId"]] into sFound[i]["card"]
         if sFound[i]["kind"] is "card" then
            put sFound[i]["card"] into sFound[i]["name"]
         end if
      end if
   end repeat
   put empty into sRenamed
end fiNameRenamed

-- What was found, after the stack tWas is called tNow
private command fiRenamedStack @xFound, pWas, pNow, pName
   if xFound["object"] is pWas then
      put pName into xFound["name"]
   end if
   if xFound["object"] is pWas or xFound["object"] ends with " of " & pWas then
      put pNow into char (- the number of chars of pWas) to -1 of xFound["object"]
   end if
   if xFound["home"] is pWas then
      put pName into xFound["stack"]
      put pNow into xFound["home"]
   else if xFound["home"] ends with " of " & pWas then
      put pNow into char (- the number of chars of pWas) to -1 of xFound["home"]
   end if
   if xFound["main"] is pWas then
      put pNow into xFound["main"]
   end if
end fiRenamedStack

################################################################################
#
# Taking it back
#

-- Takes back what the last fiReplace did that was not taken back yet, in
-- the opposite order. What was changed again since stays as it is. Returns
-- an array as fiReplace does, with "skipped" for how many changes those
-- are, and "listed" true if it was done in what is found now. pTell is told
-- how far it is, as by fiReplace.
function fiUndo pTell
   local tStep, tReport, tStacks, tProblem, tObjects, tReplacing, tAt, tAll
   repeat for each item tProblem in "places,objects,skipped"
      put 0 into tReport[tProblem]
   end repeat
   put false into tReport["listed"]
   lock screen
   put sUndo[sUndoLast]["replacing"] into tReplacing
   put 0 into tAt
   put 0 into tAll
   repeat while fiCanUndo() and sUndoLast - tAll >= sUndoFirst and sUndo[sUndoLast - tAll]["replacing"] is tReplacing
      add 1 to tAll
   end repeat
   put the milliseconds + kTellAfter into sTellAt
   repeat while fiCanUndo() and sUndo[sUndoLast]["replacing"] is tReplacing
      fiTell pTell, tAt, tAll
      add 1 to tAt
      put sUndo[sUndoLast] into tStep
      delete variable sUndo[sUndoLast]
      subtract 1 from sUndoLast
      if tStep["search"] is sSearch then
         put true into tReport["listed"]
      end if
      put "changed" into tProblem
      if fiIsStill(tStep) then
         put fiPut(tStep, true) into tProblem
      end if
      if tProblem is not empty then
         add 1 to tReport["skipped"]
         next repeat
      end if
      add the number of lines of tStep["spots"] to tReport["places"]
      if tStep["search"] is sSearch and sFound[tStep["number"]]["kind"] is not empty then
         fiUnsettle tStep["number"], tStep
      end if
      put true into tObjects[tStep["number"] & comma & tStep["search"]]
      if tStep["target"]["main"] is not empty then
         put true into tStacks[tStep["target"]["main"]]
      end if
   end repeat
   fiNameRenamed
   put the number of elements of tObjects into tReport["objects"]
   put the keys of tStacks into tReport["stacks"]
   fiTellIDE tReport["stacks"]
   return tReport
end fiUndo

function fiCanUndo
   return sUndoLast is a number and sUndoLast >= sUndoFirst
end fiCanUndo

-- Whether what a step changed is still as it left it
private function fiIsStill pStep
   local tError, tNow
   if pStep["kind"] is not "global" and there is not a (pStep["target"]["object"]) then
      return false
   end if
   try
      put fiNow(pStep) into tNow
   catch tError
      return false
   end try
   return fiSame(tNow, pStep["now"])
end fiIsStill

-- The places of a step that was taken back can be replaced again
private command fiUnsettle pNumber, pStep
   local tWhere, tCount
   if pStep["kind"] is among the items of "keyName,setName" then
      fiRenamedProperty pNumber, pStep["kind"], pStep["set"], pStep["new"], pStep["old"]
   end if
   put fiWhere(pStep["kind"], pStep["set"], pStep["key"]) into tWhere
   put fiSettledWithout(sFound[pNumber]["settled"][tWhere]["at"], pStep["spots"], pStep["newSpots"]) into sFound[pNumber]["settled"][tWhere]["at"]
   put pStep["old"] into sFound[pNumber]["settled"][tWhere]["in"]
   put the number of lines of pStep["spots"] into tCount
   put max(0, sFound[pNumber]["done"] - tCount) into sFound[pNumber]["done"]
   add tCount to sFound[pNumber]["open"]
   put empty into sFound[pNumber]["problem"]
   put empty into sFound[pNumber]["broken"]
end fiUnsettle

################################################################################
#
# The stacks that were changed
#

-- Tells the IDE which main stacks were changed: closing one asks to save
-- it, and a Script Editor that has one of its scripts open shows it as it
-- is now (unless something typed there has not been applied: it asks then)
private command fiTellIDE pStacks
   local tStack, tEditor, tObject, tObjects, tError
   if pStacks is empty then
      exit fiTellIDE
   end if
   set the wholeMatches to true
   repeat for each line tStack in pStacks
      if there is a tStack then
         put true into sChanged[the long id of tStack]
         oxtIDESetEdited the short name of tStack
      end if
   end repeat
   try
      repeat for each line tEditor in oxtListScriptEditors()
         send "listTabs" to group "Script Tabs" of stack tEditor
         put the result into tObjects
         repeat for each line tObject in tObjects
            if there is a tObject and fiMainOf(word wordOffset("stack", tObject) to -1 of tObject) is among the lines of pStacks then
               dispatch "oxtSEReloadTargetObject" to stack tEditor with tObject
            end if
         end repeat
      end repeat
   catch tError
      -- (no Script Editor)
   end try
end fiTellIDE

-- The main stacks that were changed here, are not open and were not saved
-- since, one a line: nothing on the screen shows that they have to be
function fiUnsaved
   local tStack, tList
   repeat for each key tStack in sChanged
      if there is a tStack and oxtIDEStackIsEdited(the short name of tStack) then
         if not fiIsOpen(tStack) then
            put tStack & return after tList
         end if
      else
         delete variable sChanged[tStack]
      end if
   end repeat
   delete the last char of tList
   sort lines of tList
   return tList
end fiUnsaved

-- Saves them. Returns how many were.
function fiSave
   local tStack, tCount, tSaved
   put the defaultStack into tSaved
   put 0 into tCount
   repeat for each line tStack in fiUnsaved()
      oxtIDESaveStack tStack
      if there is a tStack and oxtIDEStackIsEdited(the short name of tStack) then
         -- (it was not: the IDE has said why)
         next repeat
      end if
      add 1 to tCount
   end repeat
   if tSaved is not empty and there is a stack tSaved then
      set the defaultStack to tSaved
   end if
   return tCount
end fiSave

-- Whether a main stack or one of its substacks is open
private function fiIsOpen pStack
   local tSub
   if the mode of pStack is not 0 then
      return true
   end if
   repeat for each line tSub in the substacks of pStack
      if the mode of stack tSub of pStack is not 0 then
         return true
      end if
   end repeat
   return false
end fiIsOpen
