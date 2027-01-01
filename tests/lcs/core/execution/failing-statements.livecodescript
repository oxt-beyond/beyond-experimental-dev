script "CoreExecutionFailingStatements"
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

-- What a script says when a statement fails as it runs: each row of
-- _failing-statements.txt is a statement, where it fails (line,character of the
-- statement; a 0 where the engine does not say), and the names of the errors, first the innermost. Scripts catch these
-- numbers and the IDE explains them, so none may change unnoticed.
--
-- In a row "|" is a new line, and BAD is a value that fails: (1/"a"). Each row runs in
-- a card of a new stack "c" with two cards; the first has one button, field, image,
-- group, graphic and scrollbar. a is an array with a[1] = 1, and t is 5. The names are
-- those of engine/src/executionerrors.h without EE_, up to the one that every failing
-- statement has (HANDLER_BADSTATEMENT). "no error" is a statement that changes nothing
-- or says so in the result.
--
-- The rows of a part "Linux: ..." name files, programs and things of the desktop, or
-- have no error; they are tried on Linux only.

constant kStack = "c"

local sErrors, sRows, sStacks

on TestSetup
   -- (the list of errors is a file of the engine's source, which the test app of
   -- a phone and the web engine don't have)
   TestSkipIfNot "ide"
   if sErrors is empty then put TestBuildErrorMap("executionerrors.h", "EE", "UNDEFINED") into sErrors
   if sRows is empty then put _ReadRows() into sRows
   put the mainStacks into sStacks
   lock messages
end TestSetup

on TestTeardown
   if sStacks is not empty then _Forget
   unlock messages
end TestTeardown

private function _ReadRows
   local tFile, tText
   put the filename of me into tFile
   set the itemDelimiter to "/"
   put "_failing-statements.txt" into item -1 of tFile
   put url ("binfile:" & tFile) into tText
   if tText is empty then throw "cannot read" && tFile && the result
   replace numToChar(13) with empty in tText
   return tText
end _ReadRows

-- The rows below the line "# pSection"
private function _Rows pSection
   local tRows, tFrom
   put return & sRows & return & "# " into tRows
   put offset(return & "# " & pSection & return, tRows) into tFrom
   if tFrom is 0 then return empty
   delete char 1 to tFrom + the number of chars of pSection + 3 of tRows
   delete char offset(return & "# ", return & tRows) to -1 of tRows
   return tRows
end _Rows

private command _Make
   create invisible stack kStack
   set the defaultStack to kStack
   create button "b"
   create field "f"
   create image "i"
   create group "g"
   create graphic "r"
   create scrollbar "s"
   create card "two"
   go card 1 of stack kStack
end _Make

-- Every stack that is not one of the test's goes, also one whose group is being changed
private command _Forget
   local tName, tNames
   put the mainStacks into tNames
   lock messages
   repeat for each line tName in tNames
      if tName is among the lines of sStacks then next repeat
      set the defaultStack to tName
      stop editing
      set the cantDelete of stack tName to false
      set the defaultStack to the short name of me
      delete stack tName
   end repeat
end _Forget

private command _Check pSection
   _CheckRows pSection
   if the platform is "Linux" then _CheckRows "Linux:" && pSection
end _Check

private command _CheckRows pSection
   local tRow, tRows, tScript, tPlace, tSaid, tWrong, tError
   set the itemDelimiter to tab
   put _Rows(pSection) into tRows
   repeat for each line tRow in tRows
      if tRow is empty then next repeat
      _Make
      put the long id of card 1 of stack kStack into tPlace
      put item 1 of tRow into tScript
      replace "BAD" with "(1/" & quote & "a" & quote & ")" in tScript
      replace "|" with return in tScript
      set the script of tPlace to "on x" & return & "local a, t" & return & "put 1 into a[1]" & return & "put 5 into t" & return & tScript & return & "end x" & return
      put the result into tSaid
      if tSaid is not empty then put tab & "does not compile:" && tSaid into tSaid
      else
         put tab & "no error" into tSaid
         try
            dispatch "x" to tPlace
         catch tError
            put _Errors(tError) into tSaid
         end try
      end if
      if tSaid is not item 2 to 3 of tRow then
         put item 1 of tRow & tab & tSaid & return after tWrong
      end if
      _Forget
   end repeat
   TestAssertIs pSection & ": the statements that say something else", tWrong, empty
end _CheckRows

-- Where the first error of pError is, and the names of all of them
private function _Errors pError
   local tLine, tName, tNames
   set the itemDelimiter to comma
   if item 1 of pError is not an integer or the number of items of line 1 of pError < 3 then
      replace return with ";" in pError
      return tab & pError
   end if
   repeat for each line tLine in pError
      put sErrors[format("%04d", item 1 of tLine)] into tName
      if tName is "EE_HANDLER_BADSTATEMENT" then exit repeat
      put char 4 to -1 of tName & space after tNames
   end repeat
   delete the last char of tNames
   return max(0, item 2 of pError - 4) & comma & item 3 of line 1 of pError & tab & tNames
end _Errors

on TestWordsThatRun
   _Check "words that run"
end TestWordsThatRun

on TestImagesLibrariesAndMessages
   _Check "images, libraries and messages"
end TestImagesLibrariesAndMessages

on TestMovingPlayingStartingAndStopping
   _Check "moving, playing, starting and stopping"
end TestMovingPlayingStartingAndStopping

on TestCopyingMakingAndDeleting
   _Check "copying, making and deleting"
end TestCopyingMakingAndDeleting

on TestStartingProgramsLoadingAndNaming
   _Check "starting programs, loading and naming"
end TestStartingProgramsLoadingAndNaming

on TestChangingTextImagesAndLayers
   _Check "changing text, images and layers"
end TestChangingTextImagesAndLayers

on TestGoingToCards
   _Check "going to cards"
end TestGoingToCards

on TestShowingHidingAndLocking
   _Check "showing, hiding and locking"
end TestShowingHidingAndLocking

on TestNumbersAndArrays
   _Check "numbers and arrays"
end TestNumbersAndArrays

on TestPrinting
   _Check "printing"
end TestPrinting

on TestFilesProcessesAndSockets
   _Check "files, processes and sockets"
end TestFilesProcessesAndSockets

on TestEncryptionExportImportAndFilter
   _Check "encryption, export, import and filter"
end TestEncryptionExportImportAndFilter

on TestConditionsLoopsAndResults
   _Check "conditions, loops and results"
end TestConditionsLoopsAndResults

on TestQuestionsToThePerson
   _Check "questions to the person"
end TestQuestionsToThePerson

on TestFunctions
   _Check "functions"
end TestFunctions

on TestOperatorsAndPartsOfAText
   _Check "operators and parts of a text"
end TestOperatorsAndPartsOfAText

on TestPropertiesAndObjects
   _Check "properties and objects"
end TestPropertiesAndObjects

on TestAStackThatIsLockedClosedOrHasTheWrongThings
   _Check "a stack that is locked, closed, or has the wrong things"
end TestAStackThatIsLockedClosedOrHasTheWrongThings

on TestTheGoCommandInAndOutOfWindows
   _Check "the go command in and out of windows"
end TestTheGoCommandInAndOutOfWindows

on TestAHandlerThatIsPrivateOrThatIsNotThere
   _Check "a handler that is private, or that is not there"
end TestAHandlerThatIsPrivateOrThatIsNotThere

on TestAnObjectThatIsNotThereByEveryWayToNameOne
   _Check "an object that is not there, by every way to name one"
end TestAnObjectThatIsNotThereByEveryWayToNameOne

on TestEveryFunctionWithAPictureATextOrAnArrayWhereItCannotUseOne
   _Check "every function with a picture, a text or an array where it cannot use one"
end TestEveryFunctionWithAPictureATextOrAnArrayWhereItCannotUseOne

on TestOperatorsWithAnArrayAndNumbersThatAreTooBig
   _Check "operators with an array, and numbers that are too big"
end TestOperatorsWithAnArrayAndNumbersThatAreTooBig

on TestPuttingIntoPlacesThatTakeNothing
   _Check "putting into places that take nothing"
end TestPuttingIntoPlacesThatTakeNothing

on TestDeletingAndSortingWhatCannotBe
   _Check "deleting and sorting what cannot be"
end TestDeletingAndSortingWhatCannotBe

on TestEncryptionWithWhatItCannotUse
   _Check "encryption with what it cannot use"
end TestEncryptionWithWhatItCannotUse

on TestPrintingWhatCannotBe
   _Check "printing what cannot be"
end TestPrintingWhatCannotBe

on TestReadingAndWritingNothing
   _Check "reading and writing nothing"
end TestReadingAndWritingNothing

on TestImportingAndExportingWhatCannotBe
   _Check "importing and exporting what cannot be"
end TestImportingAndExportingWhatCannotBe

on TestLoopsSwitchesAndErrorsInsideOfThem
   _Check "loops, switches and errors inside of them"
end TestLoopsSwitchesAndErrorsInsideOfThem

on TestTalkingToOtherProgramsAndSounds
   _Check "talking to other programs, and sounds"
end TestTalkingToOtherProgramsAndSounds

on TestLibraryAndMessagePath
   _Check "library and message path"
end TestLibraryAndMessagePath

on TestWhatAWrongNumberPlaceOrColourGives
   _Check "what a wrong number, place or colour gives"
end TestWhatAWrongNumberPlaceOrColourGives
