script "CoreInterfaceMoreOfStacksAndButtons"
/*
Copyright (C) 2027 OXT-Beyond contributors.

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

-- What scripts do with stacks and buttons and no other test did: a stack that is pasted,
-- files of stacks beside the stack or in the user's folder, cards sorted where some do not
-- count, the tabs of a button and the key beside its label.

constant kStack = "MoreOfStacksAndButtons"

local sFolder

on TestSetup
   create stack kStack
   put TestMakeFolder() into sFolder
end TestSetup

on TestTeardown
   local tName
   TestRemoveFolder sFolder
   repeat for each line tName in the openStacks & return & "Copy of" && kStack & return & "Copy (2) of" && kStack & return & kStack
      if kStack is in tName and there is a stack tName then
         delete stack tName
      end if
   end repeat
end TestTeardown

----------------------------------------------------------------

on TestPasteAStack
   set the defaultStack to kStack
   set the tag of stack kStack to "the first"
   copy stack kStack
   paste
   TestAssert "a copy of it is there", there is a stack ("Copy of" && kStack)
   TestAssertIs "with what it has", the tag of stack ("Copy of" && kStack), "the first"
   paste
   TestAssert "a second copy has a number", there is a stack ("Copy (2) of" && kStack)
   delete stack ("Copy of" && kStack)
   paste
   TestAssert "the first name that is free", there is a stack ("Copy of" && kStack)
   TestAssert "no third one", not (there is a stack "Copy (3) of" && kStack)
end TestPasteAStack

on TestSelectedTextOfAMenuButton
   set the defaultStack to kStack
   create button "menu"
   set the style of button "menu" to "menu"
   set the menuMode of button "menu" to "option"
   set the text of button "menu" to "one" & return & "two" & return & "three"
   set the menuHistory of button "menu" to 2
   TestAssertIs "the line that was chosen", the selectedText of button "menu", "two"
   TestAssertIs "where it is", the selectedLine of button "menu", "line 2 of button 1"
   set the text of button "menu" to "one"
   TestAssertIs "a line that is gone", the selectedText of button "menu", "one"
end TestSelectedTextOfAMenuButton

on TestOldLineThatIsGone
   set the defaultStack to kStack
   create button "menu"
   set the script of button "menu" to "on menuPick pNew, pOld" & return & \
         "set the tag of this stack to the paramCount && pNew && quote & pOld & quote" & return & "end menuPick"
   set the style of button "menu" to "menu"
   set the menuMode of button "menu" to "option"
   set the text of button "menu" to "one" & return & "two" & return & "three"
   set the menuHistory of button "menu" to 3
   TestAssertIs "a line that is chosen, and the one before", the tag of stack kStack, "2 three" && quote & "one" & quote
   lock messages
   set the text of button "menu" to "one" & return & "two"
   unlock messages
   set the menuHistory of button "menu" to 3
   set the menuHistory of button "menu" to 1
   TestAssertIs "the one before is not there any more", the tag of stack kStack, "2 one" && quote & "two" & quote
end TestOldLineThatIsGone

private command _MakeTabs
   create button "tabs"
   set the style of button "tabs" to "menu"
   set the menuMode of button "tabs" to "tabbed"
   set the text of button "tabs" to "one" & return & "two" & return & "three"
   set the rect of button "tabs" to 20,20,380,180
end _MakeTabs

on TestWidthOfTabs
   local tWidth, tLook, tLooks
   set the defaultStack to kStack
   open stack kStack
   put the lookAndFeel into tLook
   repeat for each line tLooks in "Appearance Manager" & return & "Macintosh" & return & "Windows 95" & return & "Motif"
      set the lookAndFeel to tLooks
      _MakeTabs
      put the formattedWidth of button "tabs" into tWidth
      TestAssert "three tabs have a width:" && tLooks && tWidth, tWidth > 60
      set the text of button "tabs" to "one" & return & "two" & return & "three" & return & "a fourth, which is long"
      TestAssert "four have more:" && tLooks && the formattedWidth of button "tabs", the formattedWidth of button "tabs" > tWidth + 60
      delete button "tabs"
   end repeat
   set the lookAndFeel to tLook
end TestWidthOfTabs

-- The first and the last column of a picture of the button "it" that is not clear
private function _ColumnsWithInk
   local tAlpha, tWidth, tHeight, tColumn, tRow, tFirst, tLast
   import snapshot from button "it"
   put the width of the last image into tWidth
   put the height of the last image into tHeight
   put the alphaData of the last image into tAlpha
   delete the last image
   put tWidth into tFirst
   put -1 into tLast
   repeat with tRow = 0 to tHeight - 1
      repeat with tColumn = 0 to tWidth - 1
         if byteToNum(byte tRow * tWidth + tColumn + 1 of tAlpha) > 0 then
            put min(tFirst, tColumn) into tFirst
            put max(tLast, tColumn) into tLast
         end if
      end repeat
   end repeat
   return tFirst & comma & tLast
end _ColumnsWithInk

on TestTheKeyBesideTheLabel
   local tSeen
   set the defaultStack to kStack
   create button "it"
   set the rect of button "it" to 20,20,220,50
   set the opaque of button "it" to false
   set the showBorder of button "it" to false
   set the showName of button "it" to true
   set the textAlign of button "it" to "left"
   set the label of button "it" to "n"
   open stack kStack
   put _ColumnsWithInk() into tSeen
   TestAssert "the label is on the left:" && tSeen, item 1 of tSeen >= 0 and item 2 of tSeen < 30
   set the acceleratorText of button "it" to "Ctrl+X"
   put _ColumnsWithInk() into tSeen
   TestAssert "the key is at the right end:" && tSeen, item 2 of tSeen > 180 and item 2 of tSeen < 200
   -- with a margin of its own it begins there
   set the rightMargin of button "it" to 100
   put _ColumnsWithInk() into tSeen
   TestAssert "and with another margin where that begins:" && tSeen, item 2 of tSeen > 110 and item 2 of tSeen < 170
end TestTheKeyBesideTheLabel

on TestStacksBesideTheStack
   set the defaultStack to kStack
   -- a stack finds another by the name of a file without a folder: beside its own file
   create stack "MoreOfStacksBeside"
   set the tag of stack "MoreOfStacksBeside" to "from the file"
   save stack "MoreOfStacksBeside" as (sFolder & "/beside.oxtstack")
   delete stack "MoreOfStacksBeside"

   set the stackFiles of stack kStack to "MoreOfStacksBeside,beside.oxtstack"
   TestAssert "nothing is beside a stack that has no file", not (there is a stack "MoreOfStacksBeside")
   save stack kStack as (sFolder & "/main.oxtstack")
   TestAssert "beside its file", there is a stack "MoreOfStacksBeside"
   TestAssertIs "with what it has", the tag of stack "MoreOfStacksBeside", "from the file"
   TestAssertIs "from there", the effective filename of stack "MoreOfStacksBeside", sFolder & "/beside.oxtstack"
   delete stack "MoreOfStacksBeside"

   set the stackFiles of stack kStack to "MoreOfStacksBeside," & sFolder & "/beside.oxtstack"
   TestAssert "by its whole path", there is a stack "MoreOfStacksBeside"
   delete stack "MoreOfStacksBeside"
end TestStacksBesideTheStack

on TestStacksInTheHomeFolder
   -- (a web page has no environment variables, and so no $HOME)
   TestSkipIf "platform", "HTML5"
   local tHome, tFolder, tPlace
   set the defaultStack to kStack
   create stack "MoreOfStacksAtHome"
   set the tag of stack "MoreOfStacksAtHome" to "from home"
   create folder sFolder & "/home"
   create folder sFolder & "/home/stacks"
   save stack "MoreOfStacksAtHome" as (sFolder & "/home/more-of-stacks-at-home.oxtstack")
   save stack "MoreOfStacksAtHome" as (sFolder & "/home/stacks/more-of-stacks-below-home.oxtstack")
   delete stack "MoreOfStacksAtHome"

   put $HOME into tHome
   repeat for each item tFolder in sFolder & "/home" & comma & sFolder & "/home/"
      put tFolder into $HOME
      repeat for each item tPlace in "more-of-stacks-at-home.oxtstack,more-of-stacks-below-home.oxtstack"
         TestAssert tPlace && "in" && tFolder, there is a stack tPlace
         if there is a stack "MoreOfStacksAtHome" then
            delete stack "MoreOfStacksAtHome"
         end if
      end repeat
   end repeat
   put tHome into $HOME
   TestAssert "and nowhere else", not (there is a stack "more-of-stacks-at-home.oxtstack")
end TestStacksInTheHomeFolder

private function _Cards
   local tCard, tNames
   repeat with tCard = 1 to the number of cards
      put the short name of card tCard & space after tNames
   end repeat
   return word 1 to -1 of tNames
end _Cards

on TestSortMarkedCards
   local tName, tKind
   set the defaultStack to kStack
   set the name of this card to "a"
   create field "what"
   put "5" into field "what"
   repeat for each item tName in "b,c,d,e"
      create card
      set the name of this card to tName
      create field "what"
   end repeat
   repeat for each item tKind in "numeric,dateTime,binary,text"
      sort cards by the short name of this card
      repeat for each item tName in "a 5,b 3,c 4,d 1,e 2"
         put word 2 of tName & "/2/2020" into field "what" of card (word 1 of tName)
         if tKind is not "dateTime" then
            put word 2 of tName into field "what" of card (word 1 of tName)
         end if
      end repeat
      unmark all cards
      mark card "a"
      mark card "b"
      mark card "e"
      do "sort marked cards" && tKind && "by field" && quote & "what" & quote
      TestAssertIs "those that are not marked come first:" && tKind, _Cards(), "c d e b a"
      do "sort marked cards descending" && tKind && "by field" && quote & "what" & quote
      TestAssertIs "and last the other way round:" && tKind, _Cards(), "a b e c d"
   end repeat
end TestSortMarkedCards
