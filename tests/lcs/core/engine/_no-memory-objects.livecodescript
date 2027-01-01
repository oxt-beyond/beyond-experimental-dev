script "NoMemoryObjects"
-- The stack that objects-without-memory.livecodescript starts, in an engine that can
-- have little memory. Each step works on a stack with some thousand objects and a field of
-- 20,000 lines, first when there is memory and then with more and more until there is enough:
-- a line for each goes into the file that OXT_NO_MEMORY_LOG names.
local sLog, sFill, sFilled, sGiven, sPiece, sFile, sCopy, sTold, sHyperCard

on startUp
   local tStep
   put $OXT_NO_MEMORY_LOG into sLog
   set the errorMode to "stderr"
   set the caseSensitive to true
   _log "started"
   put "0123456789abcdef" into sPiece
   repeat 20 times
      put sPiece after sPiece
   end repeat
   put "." after sPiece
   put the tempName into sFile
   put sFile & "2" into sCopy
   put sFile & "3" into sHyperCard
   _makeStack
   _makeHyperCardStack
   repeat for each word tStep in "opened fromData saved clonedStack clonedCard clonedField grouped substacks menu listed imported"
      _tryStep tStep
   end repeat
   delete file sFile
   delete file sCopy
   delete file sHyperCard
   _log "done"
   quit 0
end startUp

-- A stack of 4 cards with 600 buttons each, a group, a field with 20,000 lines and a menu with half
-- of them
private command _makeStack
   local tCard, tButton, tLines, tProperties
   lock screen
   create invisible stack "Many"
   set the defaultStack to "Many"
   repeat with tCard = 1 to 4
      if tCard > 1 then create card
      repeat with tButton = 1 to 600
         create button ("b" & tButton)
      end repeat
   end repeat
   go to card 1 of stack "Many"
   create group "Group"
   repeat with tButton = 1 to 50
      create button ("in" && tButton) in group "Group"
   end repeat
   repeat with tButton = 1 to 20000
      put "line" && tButton & return after tLines
      put tButton into tProperties["key" & tButton]
   end repeat
   create field "Lines"
   set the text of field "Lines" to tLines
   set the customProperties["many"] of stack "Many" to tProperties
   create button "Menu"
   set the style of button "Menu" to "menu"
   set the text of button "Menu" to line 1 to 10000 of tLines
   unlock screen
   save stack "Many" as sFile
   delete stack "Many"
end _makeStack

-- A stack of HyperCard with a card whose field has 60,000 lines. (A block has its length, its type and
-- its id in front, and the lines end with char 13)
private command _makeHyperCardStack
   local tZeros, tLines, tStack, tCard, tBackground
   repeat 2048 times
      put numToByte(0) after tZeros
   end repeat
   repeat 60000 times
      put numToByte(13) after tLines
   end repeat
   put "STAK" & byte 1 to 8 of tZeros & binaryEncode("N", 10) & byte 1 to 20 of tZeros & \
         binaryEncode("N", 7) & byte 1 to 396 of tZeros & binaryEncode("nn", 342, 512) & \
         byte 1 to 1094 of tZeros into tStack
   put "BKGD" & binaryEncode("N", 7) & byte 1 to 40 of tZeros into tBackground
   put "CARD" & binaryEncode("N", 8) & byte 1 to 24 of tZeros & binaryEncode("Nn", 7, 1) & \
         byte 1 to 6 of tZeros & binaryEncode("n", 1) & byte 1 to 4 of tZeros into tCard
   -- Its one part is a field with the id 1, and its one text is that of the card's part 1
   put binaryEncode("nnccnnnn", 32, 1, 2, 0, 10, 10, 200, 300) & byte 1 to 18 of tZeros & \
         binaryEncode("nn", -1, 60001) & byte 1 of tZeros & tLines & byte 1 to 3 of tZeros after tCard
   put _block(tStack) & _block(tBackground) & _block(tCard) & _block("TAIL" & byte 1 to 8 of tZeros) \
         into url ("binfile:" & sHyperCard)
end _makeHyperCardStack

private function _block pBytes
   return binaryEncode("N", the number of bytes of pBytes + 4) & pBytes
end _block

-- With each try there is four times as much as before, until it is enough: the memory ends at
-- another place of the step each time. The script is told, or it is done.
private command _tryStep pStep
   local tBefore, tNone, tAfter, tError, tTold, tRight
   put _Result(pStep) into tBefore

   repeat with tTimes = 0 to 12 step 2
      _ready pStep
      _takeMemory
      repeat tTimes times
         _giveMemory
      end repeat
      put empty into sTold
      put empty into tNone
      try
         dispatch function ("_" & pStep) to me
         put the result into tNone
      catch tError
         put "error" && item 1 of line 1 of tError into sTold
      end try
      put empty into sFill
      if sTold is empty then
         put tNone is tBefore into tRight
         exit repeat
      end if
      if sTold is not among the items of tTold then put sTold & comma after tTold
   end repeat

   put _Result(pStep) into tAfter
   _close
   _log pStep & ":" && tRight && (tBefore is not empty and tAfter is tBefore) && char 1 to -2 of tTold
end _tryStep

private function _Result pStep
   _ready pStep
   dispatch function ("_" & pStep) to me
   return the result
end _Result

-- The stack as it is in the file, and nothing that a step has made. (Those that open it do that
-- without the memory that it had)
private command _ready pStep
   _close
   if pStep is not among the words of "opened fromData imported" then go invisible stack sFile
end _ready

private command _close
   local tStack
   repeat for each line tStack in the mainStacks
      if tStack is not among the lines of ("NoMemoryObjects" & return & "home") then
         delete stack tStack
      end if
   end repeat
end _close

-- How many there are, and what is in them
private function _contents pStack
   return the number of cards of stack pStack && the number of controls of card 1 of stack pStack && \
         the number of controls of card 4 of stack pStack && \
         the number of lines of field "Lines" of card 1 of stack pStack && \
         the last line of field "Lines" of card 1 of stack pStack && \
         the number of lines of the customKeys["many"] of stack pStack && \
         the number of lines of button "Menu" of card 1 of stack pStack
end _contents

function _opened
   go invisible stack sFile
   return _contents("Many")
end _opened

function _fromData
   local tData
   put url ("binfile:" & sFile) into tData
   if the result is not empty then throw "1,0,0"
   go invisible stack tData
   return _contents("Many")
end _fromData

-- (A file that could not be written is as it was)
function _saved
   save stack "Many" as sCopy
   if the result is not empty then
      put the result into sTold
      return empty
   end if
   delete stack "Many"
   go invisible stack sCopy
   return _contents("Many")
end _saved

function _clonedStack
   clone stack "Many"
   return _contents(the name of it)
end _clonedStack

function _clonedCard
   set the defaultStack to "Many"
   clone card 1 of stack "Many"
   return the number of cards of stack "Many" && the number of controls of card 2 of stack "Many"
end _clonedCard

function _clonedField
   set the defaultStack to "Many"
   clone field "Lines" of card 1 of stack "Many"
   return the text of it
end _clonedField

function _grouped
   local tButton, tNames
   repeat with tButton = 1 to 600
      put "button" && quote & "b" & tButton & quote & " of card 2 of stack" && quote & "Many" & quote & " and " after tNames
   end repeat
   set the defaultStack to "Many"
   go to card 2 of stack "Many"
   do "group" && char 1 to -6 of tNames
   return the number of controls of last group of card 2 of stack "Many"
end _grouped

function _substacks
   local tStack
   repeat with tStack = 1 to 500
      create invisible stack ("Sub" & tStack) with group "Group" of card 1 of stack "Many"
   end repeat
   return the number of lines of the mainStacks
end _substacks

function _menu
   set the text of button "Menu" of card 1 of stack "Many" to the text of field "Lines" of card 1 of stack "Many"
   set the menuHistory of button "Menu" of card 1 of stack "Many" to 15000
   return the selectedText of button "Menu" of card 1 of stack "Many" && \
         length(the text of button "Menu" of card 1 of stack "Many")
end _menu

function _listed
   local tList, tControl
   repeat with tControl = 1 to 600
      put the long id of control tControl of card 2 of stack "Many" & return after tList
   end repeat
   repeat 6 times
      put tList & the properties of button "Menu" of card 1 of stack "Many" after tList
   end repeat
   return tList
end _listed

function _imported
   go invisible stack sHyperCard
   -- (In such a stack a field without more words is one of the background)
   return the number of cards of this stack && the number of lines of card field 1 of card 1 of this stack
end _imported

-- All the memory there is, but for less than 256 KB in one piece
private command _takeMemory
   local tSize, tError
   put empty into sFill
   put 0 into sFilled
   put 0 into sGiven
   -- (twice: an error can be for something small that the script did meanwhile)
   repeat for each item tSize in "16777216,4194304,1048576,262144,16777216,4194304,1048576,262144"
      try
         repeat forever
            put char 1 to tSize of sPiece into sFill[sFilled + 1]
            add 1 to sFilled
         end repeat
      catch tError
      end try
   end repeat
end _takeMemory

-- Gives back as much as it did before in all, or 256 KB the first time
private command _giveMemory
   local tGive
   put max(262144, sGiven) into tGive
   repeat while tGive > 0 and sFilled > 0
      subtract the number of codeunits of sFill[sFilled] from tGive
      add the number of codeunits of sFill[sFilled] to sGiven
      delete variable sFill[sFilled]
      subtract 1 from sFilled
   end repeat
end _giveMemory

private command _log pLine
   open file sLog for append
   write pLine & return to file sLog
   close file sLog
end _log
