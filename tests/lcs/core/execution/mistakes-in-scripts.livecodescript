script "CoreExecutionMistakesInScripts"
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

-- What a script says when it is written wrongly: each row of
-- _mistakes-in-scripts.txt is a statement with a mistake, where the first error is
-- (line,character of the statement), and the names of the errors, first the
-- innermost. Scripts and the IDE's script editor read these numbers, and people
-- find their mistake by the place, so neither may change unnoticed.
--
-- In a row "|" is a new line. The names are those of engine/src/parseerrors.h
-- without PE_, up to the one that every wrong statement has in the end
-- (HANDLER_BADCOMMAND). Statements that the engine takes though they look wrong
-- have no row: nothing here says that they must be taken.

constant kStack = "Mistakes in scripts"

local sErrors, sRows, sExplicit

on TestSetup
   -- (the list of errors is a file of the engine's source, which the test app of
   -- a phone and the web engine don't have)
   TestSkipIfNot "ide"
   if sErrors is empty then put TestBuildErrorMap("parseerrors.h", "PE", "UNDEFINED") into sErrors
   if sRows is empty then put _ReadRows() into sRows
   put the explicitVariables into sExplicit
   create invisible stack kStack
end TestSetup

on TestTeardown
   if sExplicit is not empty then set the explicitVariables to sExplicit
   if there is a stack kStack then delete stack kStack
end TestTeardown

private function _ReadRows
   local tFile, tText
   put the filename of me into tFile
   set the itemDelimiter to "/"
   put "_mistakes-in-scripts.txt" into item -1 of tFile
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

-- Each statement in a handler, or with pWhole as the script, and what comes of it
private command _Check pSection, pWhole
   local tRow, tRows, tScript, tFirst, tSaid, tWrong, tCount
   set the itemDelimiter to tab
   put _Rows(pSection) into tRows
   put 0 into tCount
   if pWhole then put 0 into tFirst
   else put 1 into tFirst
   repeat for each line tRow in tRows
      if tRow is empty then next repeat
      add 1 to tCount
      put item 1 of tRow into tScript
      replace "|" with return in tScript
      if not pWhole then put "on x" & return & tScript & return & "end x" & return into tScript
      set the script of stack kStack to tScript
      put the result into tSaid
      put _Errors(tSaid, tFirst) into tSaid
      if tSaid is not item 2 to 3 of tRow then
         put item 1 of tRow & tab & tSaid & return after tWrong
      end if
   end repeat
   TestAssert pSection & ": there are rows", tCount > 9
   TestAssertIs pSection & ": the statements that say something else", tWrong, empty
end _Check

-- Where the first error of pSaid is, and the names of all of them
private function _Errors pSaid, pFirst
   local tLine, tName, tNames
   set the itemDelimiter to comma
   if pSaid is empty then return "no error"
   repeat for each line tLine in pSaid
      put sErrors[format("%04d", item 1 of tLine)] into tName
      delete char 1 to 3 of tName
      if tName is among the items of "HANDLER_BADCOMMAND,HANDLERLIST_BADHANDLER" then
         if tNames is empty then put tName & space into tNames
         exit repeat
      end if
      put tName & space after tNames
   end repeat
   delete the last char of tNames
   return (item 2 of pSaid - pFirst) & comma & item 3 of line 1 of pSaid & tab & tNames
end _Errors

on TestToolsDatesAndWordsThatRun
   _Check "tools, dates and words that run"
end TestToolsDatesAndWordsThatRun

on TestLookingForTextAndMarkingCards
   _Check "looking for text and marking cards"
end TestLookingForTextAndMarkingCards

on TestPuttingSettingSortingAndWaiting
   _Check "putting, setting, sorting and waiting"
end TestPuttingSettingSortingAndWaiting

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

on TestConditionsAndLoops
   _Check "conditions and loops"
end TestConditionsAndLoops

on TestNamesOfVariables
   _Check "names of variables"
end TestNamesOfVariables

on TestValuesOperatorsAndPartsOfAText
   _Check "values, operators and parts of a text"
end TestValuesOperatorsAndPartsOfAText

on TestFunctions
   _Check "functions"
end TestFunctions

on TestWholeScripts
   _Check "whole scripts", true
end TestWholeScripts

on TestNamesThatNothingGivesAValueToWithExplicitVariables
   set the explicitVariables to true
   _Check "names that nothing gives a value to, with explicitVariables"
end TestNamesThatNothingGivesAValueToWithExplicitVariables
