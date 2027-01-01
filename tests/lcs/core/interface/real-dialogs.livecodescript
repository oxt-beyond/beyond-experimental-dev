script "CoreInterfaceRealDialogs"
/*
Copyright (C) 2026 OXT-Beyond contributors.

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

/*
The dialogs of the system for files, folders, colours and printers, with real keys.
*/

local sLibrary

on TestSetup
   local tProblem
   TestSkipIfNot "ui"
   TestSkipIfNot "platform", "Linux"
   put the effective filename of me into sLibrary
   set the itemDelimiter to slash
   put "_keys-and-mouse.livecodescript" into item -1 of sLibrary
   start using stack sLibrary
   put KeysAndMouseStart() into tProblem
   if tProblem is not empty then
      throw "there is no mouse:" && tProblem
   end if
   create stack "RealDialogs"
   set the defaultStack to "RealDialogs"
   set the rect of stack "RealDialogs" to 100,100,700,600
   wait 50 milliseconds with messages
   KeysAndMouse "move 110 110; focus" && the windowId of stack "RealDialogs"
   get WhatWasSaid()
   -- (so that no click counts as the second half of the last one)
   set the doubleClickInterval to 40
end TestSetup

on TestTeardown
   if there is a stack sLibrary then
      KeysAndMouseStop
   end if
   set the doubleClickInterval to 500
   if there is a stack "RealDialogs" then
      delete stack "RealDialogs"
   end if
   if there is a stack sLibrary then
      stop using stack sLibrary
      delete stack sLibrary
   end if
end TestTeardown

private command UseMouse pWhat
   KeysAndMouse pWhat
   TestAssertIs "done:" && pWhat, the result, empty
   set the defaultStack to "RealDialogs"
end UseMouse


-- what is done in the dialog that the next command opens
private command InTheDialog pWhat
   KeysAndMouse "look"
   KeysAndMouseMeanwhile "focus new; " & pWhat & "; gone"
end InTheDialog

-- the dialog has gone, and all was done in it
private command DialogIsDone pWhat
   KeysAndMouse "wait 1"
   TestAssertIs "done in the dialog:" && pWhat, the result, empty
   set the defaultStack to "RealDialogs"
end DialogIsDone

-- the keys for this text, one after the other
private function KeysFor pText
   local tChar, tKeys
   repeat for each char tChar in pText
      put "key" && tChar & "; " after tKeys
   end repeat
   return char 1 to -3 of tKeys
end KeysFor

-- (the place of a file is typed, and it takes a moment until the dialog has found it)
private function TypedAndReturn pText
   return "wait 300;" && KeysFor(pText) & "; wait 300; key Return"
end TypedAndReturn

private command MakeFiles @rFolder
   put TestMakeFolder() into rFolder
   put "1" into URL ("file:" & rFolder & "/one.txt")
   put "2" into URL ("file:" & rFolder & "/two.txt")
   create folder rFolder & "/inner"
end MakeFiles

-- what the dialog gave, and what it says of it
private function Answered pAnswer, pResult, pFolder
   if pFolder is not empty then
      put replaceText(pAnswer, pFolder, "FOLDER") into pAnswer
   end if
   return replaceText(pAnswer, return, space) & comma & pResult
end Answered

on TestAnswerFile
   local tFolder
   set the defaultStack to "RealDialogs"
   MakeFiles tFolder
   -- (the first one of a program shows what was used last, and nothing can be typed there with some versions of GTK)
   InTheDialog "wait 300; key Escape"
   answer file "Which one?"
   TestAssertIs "no file", Answered(it, the result), ",Cancel"
   DialogIsDone "no file"
   InTheDialog TypedAndReturn(tFolder & "/one.txt")
   answer file "Which one?" with tFolder & "/"
   TestAssertIs "a file", Answered(it, the result, tFolder), "FOLDER/one.txt,"
   DialogIsDone "a file"
   -- the next one begins where that one ended
   InTheDialog TypedAndReturn(tFolder & "/two.txt")
   answer file "Which one?"
   TestAssertIs "another file", Answered(it, the result, tFolder), "FOLDER/two.txt,"
   DialogIsDone "another file"
   -- a file that is chosen already
   InTheDialog "wait 500; key Return"
   answer file "Which one?" with tFolder & "/two.txt"
   TestAssertIs "the file it begins with", Answered(it, the result, tFolder), "FOLDER/two.txt,"
   DialogIsDone "the file it begins with"
   TestRemoveFolder tFolder
end TestAnswerFile

on TestAnswerFileWithFilters
   local tFolder, tFiles
   set the defaultStack to "RealDialogs"
   MakeFiles tFolder
   InTheDialog TypedAndReturn(tFolder & "/one.txt")
   answer file "Which one?" with tFolder & "/" with filter "Texts,*.txt;*.text" & return & "All files,*.*"
   TestAssertIs "with a filter", Answered(it, the result, tFolder), "FOLDER/one.txt,"
   DialogIsDone "with a filter"
   InTheDialog TypedAndReturn(tFolder & "/one.txt")
   answer file "Which one?" with filter "*.txt"
   TestAssertIs "with a pattern alone", Answered(it, the result, tFolder), "FOLDER/one.txt,"
   DialogIsDone "with a pattern alone"
   InTheDialog TypedAndReturn(tFolder & "/one.txt")
   answer file "Which one?" with type "Texts|txt,text|TEXT" or type "All files|*|*"
   TestAssertIs "with types", Answered(it, the result, tFolder), "FOLDER/one.txt,"
   DialogIsDone "with types"
   InTheDialog TypedAndReturn(tFolder & "/one.txt")
   answer files "Which ones?" with type "Texts|txt"
   TestAssertIs "more than one may be chosen", Answered(it, the result, tFolder), "FOLDER/one.txt,"
   DialogIsDone "more than one may be chosen"
   -- (Down goes to the list of files from where a name is typed)
   delete folder tFolder & "/inner"
   put "3" into URL ("file:" & tFolder & "/THREE.TXT")
   put "4" into URL ("file:" & tFolder & "/four.doc")
   InTheDialog "wait 500; key Down; wait 50; press Control_L; key a; release Control_L; wait 200; key Return"
   answer files "Which ones?" with tFolder with filter "Texts,*.txt"
   put it into tFiles
   sort lines of tFiles
   TestAssertIs "all of them, also one in capitals", Answered(tFiles, the result, tFolder), "FOLDER/one.txt FOLDER/THREE.TXT FOLDER/two.txt,"
   DialogIsDone "all of them"
   TestRemoveFolder tFolder
end TestAnswerFileWithFilters

-- a dialog belongs to the defaultStack, which is not always the one in front, or to that one when the defaultStack has no window
on TestWhoseDialogItIs
   local tPair
   create stack "RealDialogsToo"
   set the rect of stack "RealDialogsToo" to 200,200,500,400
   create invisible stack "RealDialogsNot"
   close stack "RealDialogsNot"
   repeat for each word tPair in "RealDialogs,RealDialogs RealDialogsToo,RealDialogsToo RealDialogsNot,RealDialogsToo"
      go stack "RealDialogsToo"
      InTheDialog "owner new; key Escape"
      set the defaultStack to item 1 of tPair
      answer color
      KeysAndMouse "wait 1"
      TestAssertIs "the one of" && item 1 of tPair, the result, "done" && the windowID of stack (item 2 of tPair)
   end repeat
   delete stack "RealDialogsToo"
   delete stack "RealDialogsNot"
end TestWhoseDialogItIs

on TestAskFile
   local tFolder
   set the defaultStack to "RealDialogs"
   MakeFiles tFolder
   InTheDialog "wait 500; key Return"
   ask file "Where?" with tFolder & "/new.txt"
   TestAssertIs "a new file", Answered(it, the result, tFolder), "FOLDER/new.txt,"
   DialogIsDone "a new file"
   InTheDialog TypedAndReturn(tFolder & "/other.txt")
   ask file "Where?"
   TestAssertIs "a place that is typed", Answered(it, the result, tFolder), "FOLDER/other.txt,"
   DialogIsDone "a place that is typed"
   InTheDialog "wait 300; key Escape"
   ask file "Where?" with "new.txt"
   TestAssertIs "no place", Answered(it, the result), ",Cancel"
   DialogIsDone "no place"
   -- (the name alone: the last folder is taken)
   InTheDialog "wait 500; key Return"
   ask file "Where?" with "name.txt" with filter "Texts,*.txt"
   TestAssertIs "a name alone, with a filter", Answered(it, the result, tFolder), "FOLDER/name.txt,Texts"
   DialogIsDone "a name alone"
   InTheDialog "wait 500; key Return"
   ask file "Where?" with tFolder & "/typed.txt" with type "Texts|txt"
   TestAssertIs "with a type", Answered(it, the result, tFolder), "FOLDER/typed.txt,Texts"
   DialogIsDone "with a type"
   InTheDialog "wait 500; key Return"
   ask file "Where?" with tFolder & "/one.txt"
   TestAssertIs "a file that is there", Answered(it, the result, tFolder), "FOLDER/one.txt,"
   DialogIsDone "a file that is there"
   TestRemoveFolder tFolder
end TestAskFile

on TestAnswerFolder
   local tFolder
   set the defaultStack to "RealDialogs"
   MakeFiles tFolder
   InTheDialog TypedAndReturn(tFolder & "/inner")
   answer folder "Which one?" with tFolder titled "Folders"
   TestAssertIs "a folder", Answered(it, the result, tFolder), "FOLDER/inner,"
   DialogIsDone "a folder"
   -- (with no folder to begin with the dialog shows what was used last)
   InTheDialog "wait 300; key Escape"
   answer folder "Which one?"
   TestAssertIs "no folder", Answered(it, the result), ",Cancel"
   DialogIsDone "no folder"
   TestRemoveFolder tFolder
end TestAnswerFolder

-- a key with the alt key, which goes to what has the letter underlined
private function Alt pKey
   return "press Alt_L; key" && pKey & "; release Alt_L"
end Alt

-- the keys that take the colour: the button says OK, and Select in the download for
-- Linux that has GTK 3
private function TakeTheColor
   if shell("grep -c libgtk-3 /proc/" & the processId & "/maps") > 0 then
      return Alt("s")
   end if
   return Alt("o")
end TakeTheColor

on TestAnswerColor
   set the defaultStack to "RealDialogs"
   InTheDialog "wait 500;" && TakeTheColor()
   answer color with "10,20,30"
   TestAssertIs "a colour", Answered(it, the result), "10,20,30,"
   DialogIsDone "a colour"
   InTheDialog "wait 500;" && Alt("r") & ";" && KeysFor("200") & "; key Tab; wait 50;" && TakeTheColor()
   answer color with "10,20,30"
   TestAssertIs "with more red", Answered(it, the result), "200,20,30,"
   DialogIsDone "with more red"
   InTheDialog "wait 300; key Escape"
   answer color with "red"
   TestAssertIs "no colour", Answered(it, the result), ",Cancel"
   DialogIsDone "no colour"
end TestAnswerColor

on TestAnswerPrinter
   set the defaultStack to "RealDialogs"
   InTheDialog "wait 500; key Escape"
   answer printer
   TestAssertIs "no printer", Answered(it, the result), "cancel,Cancel"
   DialogIsDone "no printer"
   -- there is always the one that prints into a file
   InTheDialog "wait 1000; key Tab; wait 50; key space; wait 300;" && Alt("p")
   answer printer
   TestAssertIs "a printer", Answered(it, the result) && the printerName, ", Print to File"
   TestAssert "and its file", the printerOutput begins with "file:/" and the printerOutput ends with "/output.pdf"
   DialogIsDone "a printer"
   set the printCopies to 3
   set the printCollate to true
   set the printRanges to "2-3,5"
   set the printDuplex to "long edge"
   -- (it begins with the printer that was chosen)
   InTheDialog "wait 1000;" && Alt("p")
   answer printer
   TestAssertIs "with more settings", Answered(it, the result) && the printCopies && the printCollate && the printRanges && the printDuplex, ", 3 true 2-3,5 long edge"
   DialogIsDone "with more settings"
   reset printing
end TestAnswerPrinter

on TestAnswerPageSetup
   local tOrientation
   set the defaultStack to "RealDialogs"
   InTheDialog "wait 500; key Escape"
   answer page setup
   TestAssertIs "no page setup", Answered(it, the result), "cancel,Cancel"
   DialogIsDone "no page setup"
   -- (the script has to have set one: in place of US Letter, with which it
   -- begins, the dialog shows the paper of the user's country)
   set the printPaperSize to "420,595"
   set the printPaperOrientation to "portrait"
   InTheDialog "wait 500;" && Alt("a")
   answer page setup
   TestAssertIs "a page setup, portrait", Answered(it, the result) && the printPaperSize && the printPaperOrientation, ", 420,595 portrait"
   DialogIsDone "a page setup, portrait"
   -- (the script has to have set one: in place of US Letter, with which it
   -- begins, the dialog shows the paper of the user's country)
   set the printPaperSize to "420,595"
   set the printPaperOrientation to "reverse portrait"
   InTheDialog "wait 500;" && Alt("a")
   answer page setup
   TestAssertIs "a page setup, reverse portrait", Answered(it, the result) && the printPaperSize && the printPaperOrientation, ", 420,595 reverse portrait"
   DialogIsDone "a page setup, reverse portrait"
   -- (the script has to have set one: in place of US Letter, with which it
   -- begins, the dialog shows the paper of the user's country)
   set the printPaperSize to "420,595"
   set the printPaperOrientation to "landscape"
   InTheDialog "wait 500;" && Alt("a")
   answer page setup
   TestAssertIs "a page setup, landscape", Answered(it, the result) && the printPaperSize && the printPaperOrientation, ", 420,595 landscape"
   DialogIsDone "a page setup, landscape"
   -- (the script has to have set one: in place of US Letter, with which it
   -- begins, the dialog shows the paper of the user's country)
   set the printPaperSize to "420,595"
   set the printPaperOrientation to "reverse landscape"
   InTheDialog "wait 500;" && Alt("a")
   answer page setup
   TestAssertIs "a page setup, reverse landscape", Answered(it, the result) && the printPaperSize && the printPaperOrientation, ", 420,595 reverse landscape"
   DialogIsDone "a page setup, reverse landscape"
   reset printing
end TestAnswerPageSetup
