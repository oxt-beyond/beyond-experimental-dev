script "TestToolWindows"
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

-- OXT-Beyond: what the tests of the windows made with revToolKit share.
--
--   put the long id of stack <this file> into sTools
--   insert the script of sTools into back
--   ...
--   remove the script of sTools from back

constant kPreferences = "revPreferences"
-- The engine's properties that a preference is set into
constant kEngineProperties = "backdrop,grid,gridSize,raisePalettes,raiseWindows,navigationArrows,toolTipDelay,httpProxy,selectionHandleColor"

local sSets, sCardNames, sEngine

-- A script written with ' where it has a quote
function quotedScript pScript
   replace "'" with quote in pScript
   return pScript
end quotedScript

-- How far two colours are apart, as WCAG has it: 1 (the same) to 21
function contrastOf pOne, pOther
   local tLight, tPart, tNumber, tAt, tColour
   set the itemDelimiter to comma
   repeat with tNumber = 1 to 2
      if tNumber is 1 then
         put pOne into tColour
      else
         put pOther into tColour
      end if
      put 0 into tLight[tNumber]
      repeat with tAt = 1 to 3
         put item tAt of tColour / 255 into tPart
         if tPart <= 0.03928 then
            put tPart / 12.92 into tPart
         else
            put ((tPart + 0.055) / 1.055) ^ 2.4 into tPart
         end if
         add tPart * item tAt of "0.2126,0.7152,0.0722" to tLight[tNumber]
      end repeat
   end repeat
   return (max(tLight[1], tLight[2]) + 0.05) / (min(tLight[1], tLight[2]) + 0.05)
end contrastOf

-- The colours that are behind a control, one a line: of the filled graphic
-- on top of those under its middle, which has several when they run from
-- one to another, or the window's
function groundsOf pControl, pStack
   local tX, tY, tNumber, tObj, tFound, tLayer, tLine, tColours, tSaved
   put item 1 of the loc of pControl into tX
   put item 2 of the loc of pControl into tY
   put the layer of pControl into tLayer
   put the defaultStack into tSaved
   set the defaultStack to pStack
   repeat with tNumber = the number of graphics down to 1
      if not the visible of graphic tNumber or not (tX & comma & tY is within the rect of graphic tNumber) then
         next repeat
      end if
      put the long id of graphic tNumber into tObj
      if the layer of tObj > tLayer or not the opaque of tObj or the blendLevel of tObj > 50 or not seenOnItsPage(tObj) then
         next repeat
      end if
      put tObj into tFound
      exit repeat
   end repeat
   set the defaultStack to tSaved
   if tFound is empty then
      return the backgroundColor of stack pStack
   end if
   if the fillGradient["type"] of tFound is empty or the fillGradient["type"] of tFound is "none" then
      return the backgroundColor of tFound
   end if
   repeat for each line tLine in the fillGradient["ramp"] of tFound
      put item 2 to 4 of tLine & return after tColours
   end repeat
   return line 1 to -1 of tColours
end groundsOf

-- Whether no group that a control is in is hidden
function seenOnItsPage pControl
   local tOwner
   put the long owner of pControl into tOwner
   repeat while word 1 of tOwner is "group"
      if not the visible of tOwner then
         return false
      end if
      put the long owner of tOwner into tOwner
   end repeat
   return true
end seenOnItsPage

-- The fields and buttons of the window that are seen, one a line. (The
-- three functions after this one take the list, for a window that is asked
-- about all three.)
function controlsInSight pStack
   local tNumber, tObj, tSaved, tList
   put the defaultStack into tSaved
   set the defaultStack to pStack
   repeat with tNumber = 1 to the number of controls
      -- (a large window has hundreds that are not)
      if the visible of control tNumber then
         put the long id of control tNumber into tObj
         if word 1 of tObj is among the items of "field,button" and seenOnItsPage(tObj) then
            put tObj & return after tList
         end if
      end if
   end repeat
   set the defaultStack to tSaved
   return line 1 to -1 of tList
end controlsInSight

-- One line for each label, entry field, button, check box and menu of the
-- window that is shown and enabled and whose words are less than pLeast
-- (4.5) from a colour behind them: which it is, how far, and the colours
function wordsHardToRead pStack, pLeast, pControls
   local tObj, tWords, tInk, tGround, tFar, tFound
   if pLeast is empty then
      put 4.5 into pLeast
   end if
   if pControls is empty then
      put controlsInSight(pStack) into pControls
   end if
   repeat for each line tObj in pControls
      if word 1 of tObj is "field" then
         put the text of tObj into tWords
      else if not the enabled of tObj or not the showName of tObj then
         next repeat
      else
         put the label of tObj into tWords
      end if
      if tWords is empty then
         next repeat
      end if
      put the effective foregroundColor of tObj into tInk
      repeat for each line tGround in groundsOf(tObj, pStack)
         put contrastOf(tInk, tGround) into tFar
         if tFar < pLeast then
            put word 1 to 2 of the name of tObj && quote & char 1 to 30 of line 1 of tWords & quote & ":" && round(tFar, 2) & comma && tInk && "on" && tGround & return after tFound
            exit repeat
         end if
      end repeat
   end repeat
   return line 1 to -1 of tFound
end wordsHardToRead

-- The page that a control is on: the group with a scroller of the kit's, or
-- nothing when it is on none
function pageOf pControl, pStack
   local tOwner, tPage
   put the long owner of pControl into tOwner
   repeat while word 1 of tOwner is "group"
      if there is a graphic (the short name of tOwner & "_thumb") of card 1 of stack pStack then
         put tOwner into tPage
      end if
      put the long owner of tOwner into tOwner
   end repeat
   return tPage
end pageOf

-- One line for each two of the window's fields and buttons that lie over
-- each other, and for each that goes out of the window or of its page, at
-- its sides. (Of what scrolls, only what is in view meets the rest.)
function controlsThatMeet pStack, pControls
   local tObj, tRect, tPage, tCount, tNames, tRects, tPages, tSeen, tFound, tOne, tTwo, i, j
   if pControls is empty then
      put controlsInSight(pStack) into pControls
   end if
   put 0 into tCount
   repeat for each line tObj in pControls
      if word 1 of tObj is "field" and the lockText of tObj and the text of tObj is empty then
         next repeat
      end if
      if the short name of tObj ends with "_hint" then
         -- (the words in an empty field lie under it)
         next repeat
      end if
      put the rect of tObj into tRect
      put pageOf(tObj, pStack) into tPage
      add 1 to tCount
      put word 1 of tObj && the short name of tObj into tNames[tCount]
      if word 1 of tObj is "button" and the style of tObj is "transparent" and not the showName of tObj and the icon of tObj is among the items of ",0" then
         -- (nothing to see: what is clicked over some words, as in the
         -- chooser of the IDE's color)
         put "area" into word 1 of tNames[tCount]
      end if
      put tRect into tRects[tCount]
      put tPage into tPages[tCount]
      if tPage is empty then
         put 0,0,the width of stack pStack, the height of stack pStack into tOne
         if item 2 of tRect < 0 or item 4 of tRect > item 4 of tOne then
            put tNames[tCount] && "is out of the window:" && tRect & return after tFound
         end if
      else
         put the rect of tPage into tOne
         put max(item 2 of tRect, item 2 of tOne) into item 2 of tRect
         put min(item 4 of tRect, item 4 of tOne) into item 4 of tRect
      end if
      if item 1 of tRect < item 1 of tOne or item 3 of tRect > item 3 of tOne then
         put tNames[tCount] && "goes out at the side:" && tRect && "of" && tOne & return after tFound
      end if
      put tRect into tSeen[tCount]
   end repeat
   repeat with i = 1 to tCount - 1
      repeat with j = i + 1 to tCount
         if tNames[i] begins with "area" and tNames[j] begins with "field" or tNames[j] begins with "area" and tNames[i] begins with "field" then
            next repeat
         end if
         if tPages[i] is tPages[j] then
            put tRects[i] into tOne
            put tRects[j] into tTwo
         else
            put tSeen[i] into tOne
            put tSeen[j] into tTwo
         end if
         if min(item 3 of tOne, item 3 of tTwo) - max(item 1 of tOne, item 1 of tTwo) > 1 and \
               min(item 4 of tOne, item 4 of tTwo) - max(item 2 of tOne, item 2 of tTwo) > 4 then
            put tNames[i] && "and" && tNames[j] & ":" && tOne && "and" && tTwo & return after tFound
         end if
      end repeat
   end repeat
   return line 1 to -1 of tFound
end controlsThatMeet

-- One line for each label and button of the window whose words have less
-- room than they need
function wordsWithoutRoom pStack, pControls
   local tObj, tNeed, tHave, tFound
   if pControls is empty then
      put controlsInSight(pStack) into pControls
   end if
   repeat for each line tObj in pControls
      if word 1 of tObj is "button" then
         if not the showName of tObj then
            next repeat
         end if
         put item 1 of measureText(the label of tObj, tObj, "size") into tNeed
         if the textAlign of tObj is "left" then
            -- (an icon is before them)
            add the leftMargin of tObj to tNeed
         else
            add 4 to tNeed
         end if
         put the width of tObj into tHave
      else if not the lockText of tObj or the listBehavior of tObj or the text of tObj is empty then
         next repeat
      else if the dontWrap of tObj then
         put the formattedWidth of tObj into tNeed
         put the width of tObj + 1 into tHave
      else
         put the formattedHeight of tObj into tNeed
         put the height of tObj into tHave
      end if
      if tNeed > tHave then
         put word 1 of tObj && the short name of tObj && "has" && tHave && "for" && tNeed & return after tFound
      end if
   end repeat
   return line 1 to -1 of tFound
end wordsWithoutRoom

-- Remembers every preference there is, and puts all of them back
command keepPreferences
   local tSet, tName
   put empty into sSets
   put empty into sEngine
   repeat for each line tSet in the customPropertySets of stack kPreferences
      put the customProperties[tSet] of stack kPreferences into sSets[tSet]
   end repeat
   put the customProperties of stack kPreferences into sSets["-"]
   put the cLanguageNames of card 1 of stack kPreferences into sCardNames
   repeat for each item tName in kEngineProperties
      do "put the" && tName && "into sEngine[tName]"
   end repeat
end keepPreferences

command putPreferencesBack
   local tSet, tName, tProps
   repeat for each line tSet in the customPropertySets of stack kPreferences
      if sSets[tSet] is empty then
         put empty into tProps
         set the customProperties[tSet] of stack kPreferences to tProps
      end if
   end repeat
   repeat for each key tSet in sSets
      if tSet is "-" then
         set the customProperties of stack kPreferences to sSets[tSet]
      else
         set the customProperties[tSet] of stack kPreferences to sSets[tSet]
      end if
   end repeat
   set the cLanguageNames of card 1 of stack kPreferences to sCardNames
   repeat for each key tName in sEngine
      do "set the" && tName && "to sEngine[tName]"
   end repeat
   oxtInternal__SavePreferences
end putPreferencesBack

-- Every preference and what it is, one a line, but those whose names are
-- among the items of pBut
function allPreferences pBut
   local tSet, tName, tProps, tAll
   repeat for each line tSet in "-" & return & the customPropertySets of stack kPreferences
      if tSet is "-" then
         put the customProperties of stack kPreferences into tProps
      else
         put the customProperties[tSet] of stack kPreferences into tProps
      end if
      repeat for each key tName in tProps
         if tName is not among the items of pBut and tSet is not among the items of pBut then
            put tSet & tab & tName & tab & the md5Digest of arrayEncode(tProps[tName]) & return after tAll
         end if
      end repeat
   end repeat
   put the cLanguageNames of card 1 of stack kPreferences & return after tAll
   repeat for each item tName in kEngineProperties
      put tName & tab & value("the" && tName) & return after tAll
   end repeat
   sort lines of tAll
   return tAll
end allPreferences

-- An IDE that has just started goes on setting some preferences for a while,
-- longer on a busy computer. This waits, once in an engine, until they have
-- stayed as they are for a second.
command waitForStartedIDE
   global gTestsIDEIsStarted
   local tWas, tNow, tSame, i
   if gTestsIDEIsStarted is true then
      exit waitForStartedIDE
   end if
   put allPreferences() into tWas
   repeat with i = 1 to 60
      wait 250 milliseconds with messages
      put allPreferences() into tNow
      if tNow is tWas then
         add 1 to tSame
      else
         put 0 into tSame
         put tNow into tWas
      end if
      if tSame >= 4 then
         exit repeat
      end if
   end repeat
   put true into gTestsIDEIsStarted
end waitForStartedIDE

-- From now on each question of the IDE's is answered with pAnswer, and none
-- is shown. What was asked is kept, for questionAsked.
command answerQuestionsWith pAnswer
   if "TestAnswers" is not among the lines of the mainStacks then
      create invisible stack "TestAnswers"
      set the script of stack "TestAnswers" to quotedScript("function oxtIDEKitDialog pSpec, @rChoice" & return & \
            "set the customProperties['uAsked'] of stack 'TestAnswers' to pSpec" & return & \
            "put the uAnswer of stack 'TestAnswers' into rChoice" & return & \
            "return true" & return & "end oxtIDEKitDialog")
      insert the script of stack "TestAnswers" into front
   end if
   set the customProperties["uAsked"] of stack "TestAnswers" to empty
   set the uAnswer of stack "TestAnswers" to pAnswer
end answerQuestionsWith

function questionAsked pPart
   local tSpec
   put the customProperties["uAsked"] of stack "TestAnswers" into tSpec
   return tSpec[pPart]
end questionAsked

command answerNoMore
   if "TestAnswers" is among the lines of the mainStacks then
      remove the script of stack "TestAnswers" from front
      lock messages
      delete stack "TestAnswers"
      unlock messages
   end if
end answerNoMore

-- Waits until the function pName of stack pStack answers pWanted, for 5
-- seconds at the most (a fixed time is too short on a slow computer)
command waitFor pStack, pName, pWanted
   local tUntil
   put the milliseconds + 5000 into tUntil
   repeat while the milliseconds < tUntil
      dispatch function pName to stack pStack
      if ("x" & the result) is ("x" & pWanted) then
         exit repeat
      end if
      wait 10 milliseconds with messages
   end repeat
end waitFor
