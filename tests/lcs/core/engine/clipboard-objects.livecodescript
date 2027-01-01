script "CoreEngineClipboardObjects"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

-- An object that is copied and pasted has all that it had, but for what a stack
-- file does not keep: it is on the clipboard as it would be in a file. The
-- objects are those of lcs-input-files/stack-with-everything.livecodescript,
-- which also says what is not kept.

on TestSetup
   TestSkipIf "environment", "server"
   TestSkipIfNot "desktop"
   if the platform is "Linux" then
      TestSkipIfNot "ui"
   end if
   start using stack TestGetInputFile("stack-with-everything.livecodescript")
end TestSetup

on TestTearDown
   local tStack
   repeat for each item tStack in "Everything,Pasted"
      if there is a stack tStack then
         delete stack tStack
      end if
   end repeat
   if "StackWithEverything" is among the lines of the stacksInUse then
      stop using stack "StackWithEverything"
   end if
end TestTearDown

-- What is not kept, for objects that are pasted: besides what a file does not
-- keep, whether a button is hilited
private function _NotKept
   local tNotKept
   put WhatAFileDoesNotKeep("8.1") into tNotKept
   put true into tNotKept["button"]["of card"]["false"]
   put true into tNotKept["group"]["of card"]["0"]
   return tNotKept
end _NotKept

-- Takes out what an object can't have in common with its copy
private command _ButForItself @xHas
   delete variable xHas["id"]
   delete variable xHas["layer"]
   -- (a card's, which has its button's id in it)
   delete variable xHas["defaultButton"]
   -- (a group's place is found again from what it holds)
   if xHas["kind"] is "group" then
      delete variable xHas["rect"]
   end if
end _ButForItself

-- The number of the card that is pMore after the card pCard, and that is the first one after the last
private function _CardAfter pCard, pMore
   return (pCard + pMore - 1) mod the number of cards of stack "Everything" + 1
end _CardAfter

on TestEachControl
   local tShown, tCard, tControl, tMade, tPasted, tNotKept, tCount
   get MakeStackWithEverything("Everything", TestGetInputFilesFolder())
   lock messages
   create invisible stack "Pasted"
   -- (A field of a shared group can have a text of its own on each card. The one
   -- that is copied is the card's, whether that one is shown or the next one)
   repeat with tShown = 0 to 1
      repeat with tCard = 1 to the number of cards of stack "Everything"
         go to card _CardAfter(tCard, tShown) of stack "Everything"
         repeat with tControl = 1 to the number of controls of card tCard of stack "Everything"
            add 1 to tCount
            put WhatAControlHas("Everything", tCard, tControl) into tMade[tCount]
            _ButForItself tMade[tCount]
            set the defaultStack to "Everything"
            copy control tControl of card tCard of stack "Everything"
            set the defaultStack to "Pasted"
            paste
            put WhatAControlHas("Pasted", 1, the number of it) into tPasted[tCount]
            if word 1 of it is "group" then
               set the cantDelete of it to false
            end if
            delete it
         end repeat
      end repeat
   end repeat
   unlock messages
   put _NotKept() into tNotKept
   get WhatDiffers("8.1", tMade, tPasted, tNotKept)
   TestDiagnostic it
   TestAssert "each of" && tCount / 2 && "controls is pasted with all that it had", it is empty
end TestEachControl

on TestEachCard
   local tShown, tCard, tControl, tMade, tPasted, tNotKept, tCount, tNew
   get MakeStackWithEverything("Everything", TestGetInputFilesFolder())
   lock messages
   create invisible stack "Pasted"
   repeat with tShown = 0 to 1
      repeat with tCard = 1 to the number of cards of stack "Everything"
         go to card _CardAfter(tCard, tShown) of stack "Everything"
         copy card tCard of stack "Everything"
         set the defaultStack to "Pasted"
         go to the last card of stack "Pasted"
         paste
         put the number of cards of stack "Pasted" into tNew
         add 1 to tCount
         put WhatACardHas("Everything", tCard) into tMade[tCount]
         put WhatACardHas("Pasted", tNew) into tPasted[tCount]
         _ButForItself tMade[tCount]
         repeat with tControl = 1 to the number of controls of card tCard of stack "Everything"
            add 1 to tCount
            put WhatAControlHas("Everything", tCard, tControl) into tMade[tCount]
            _ButForItself tMade[tCount]
            put WhatAControlHas("Pasted", tNew, tControl) into tPasted[tCount]
         end repeat
      end repeat
   end repeat
   unlock messages
   put _NotKept() into tNotKept
   get WhatDiffers("8.1", tMade, tPasted, tNotKept)
   TestDiagnostic it
   TestAssert "each of" && the number of cards of stack "Everything" && "cards is pasted with all that it had", it is empty
end TestEachCard
