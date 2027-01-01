script "TreeViewQuestions"
/*
Copyright (C) 2027 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

-- What the tree view asks before it deletes an element, or puts one below an
-- element that has a value. The dialog is a stack of the test's own that says
-- what it was given, and closes itself.

constant kDialog = "Answer Dialog"
constant kStack = "TreeViewQuestions Window"

on TestSetup
   TestLoadExtension "com.livecode.library.widgetutils"
   TestLoadExtension "com.livecode.widget.treeview"
end TestSetup

on TestTearDown
   if there is a stack kStack then
      delete stack kStack
   end if
   if there is a stack kDialog then
      delete stack kDialog
   end if
   set the dialogData to empty
end TestTearDown

-- A window with a tree view that has one element, under this key
private command _Show pKey, pAnswer
   local tData
   create stack kDialog
   set the script of stack kDialog to "on openCard" & return & \
         "set the cGiven of this stack to the dialogData" & return & \
         "set the dialogData to the cAnswer of this stack" & return & \
         "close this stack" & return & \
         "end openCard"
   set the cAnswer of stack kDialog to pAnswer

   create stack kStack
   set the defaultStack to kStack
   create widget "Tree" as "com.livecode.widget.treeview"
   set the rect of widget "Tree" to 0,0,400,200
   set the readOnly of widget "Tree" to false
   put "a value" into tData[pKey]
   set the arrayData of widget "Tree" to tData
   show stack kStack
   wait 200 milliseconds with messages
end _Show

-- Clicks one of the two icons in the row of the element, and returns the
-- lines of what was asked that have the element's key in them
private function _Asked pIcon
   local tRowHeight, tRight, tAsked
   -- (the first row adds an element)
   put the formattedHeight of widget "Tree" / 2 into tRowHeight
   put the right of widget "Tree" - 6 - the iconHeight of widget "Tree" / 2 into tRight
   if pIcon is "add" then
      subtract 6 + the iconHeight of widget "Tree" from tRight
   end if
   set the cGiven of stack kDialog to empty
   set the defaultStack to kStack
   click at round(tRight), round(tRowHeight * 1.5)
   wait 100 milliseconds with messages
   put the cGiven of stack kDialog into tAsked
   return tAsked
end _Asked

private command _Keys pWhat, pKeys
   local tData
   put the arrayData of widget "Tree" of stack kStack into tData
   TestAssert pWhat, the keys of tData is pKeys
end _Keys

private command _TestKey pWhat, pKey
   local tAsked
   TestSkipIfNot "ui"
   _Show pKey, "Cancel"
   put _Asked("delete") into tAsked
   TestDiagnostic tAsked
   TestAssert pWhat && "to delete: the question has the key as it is", \
         tAsked contains "Really delete array element at path [" & pKey & "]?"
   _Keys pWhat && "to delete: kept", pKey
   put _Asked("add") into tAsked
   TestDiagnostic tAsked
   TestAssert pWhat && "to add below: the question has the key as it is", \
         tAsked contains "The array element at path [" & pKey & "] is not empty."
   _Keys pWhat && "to add below: kept", pKey
   set the cAnswer of stack kDialog to "OK"
   get _Asked("delete")
   _Keys pWhat && "deleted", empty
end _TestKey

on TestAWord
   _TestKey "a word", "first"
end TestAWord

on TestAKeyWithQuotes
   _TestKey "quotes", "say" && quote & "hi" & quote
end TestAKeyWithQuotes
