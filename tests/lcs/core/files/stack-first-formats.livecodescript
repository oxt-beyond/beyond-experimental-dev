script "CoreFilesStackFirstFormats"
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

-- Stack files of MetaCard's first versions are opened, and have what they were
-- made with (lcs-input-files/stack-of-version.livecodescript). What changed from
-- one version to the next is where it was in those, too.

constant kVersions = "1.0,1.3,1.4,2.0,2.3"

local sFiles

on TestSetup
   start using stack TestGetInputFile("stack-of-version.livecodescript")
end TestSetup

on TestTearDown
   local tFile
   if there is a stack "First" then
      delete stack "First"
   end if
   repeat for each element tFile in sFiles
      if there is a file tFile then
         delete file tFile
      end if
   end repeat
   put empty into sFiles
   stop using stack "StackOfVersion"
end TestTearDown

-- A file to have a stack in, deleted after the test
private function _TempFile
   local tFile
   put the tempName into tFile
   put tFile into sFiles[the number of elements of sFiles + 1]
   return tFile
end _TempFile

-- What the stack in the file pFile has: [object][property]. With another file,
-- pSaveAs, it is saved there in the format of 2.4. Nothing when it can't be read.
private function _Read pFile, pSaveAs
   local tHas, tName, tControl, tObject, tError
   lock messages
   try
      put the short name of stack pFile into tName
      repeat with tControl = -1 to the number of controls of card 1 of stack tName
         if tControl is -1 then
            put the long id of stack tName into tObject
         else if tControl is 0 then
            put the long id of card 1 of stack tName into tObject
         else
            put the long id of control tControl of card 1 of stack tName into tObject
         end if
         get the short name of tObject
         put the properties of tObject into tHas[word 1 of tObject && it]
         put the script of tObject into tHas[word 1 of tObject && it]["script"]
      end repeat
      delete variable tHas["stack First"]["fileName"]
      if pSaveAs is not empty then
         save stack tName as pSaveAs with format "2.4"
      end if
      delete stack tName
   catch tError
      TestDiagnostic "reading it:" && line 1 of tError
   end try
   unlock messages
   return tHas
end _Read

-- What there is in the stack of 2.4 of what a file has: the object, the property
-- and, after the colon, its value
private function _WhatItHas
   local tList, tCaf
   put "caf" & numToCodepoint(233) into tCaf
   put "stack First, rect: 30,40,363,262" & return & \
         "stack First, title: a title of the" && tCaf & return & \
         "stack First, decorations: title,minimize,close" & return & \
         "stack First, minWidth: 100" & return & \
         "stack First, minHeight: 90" & return & \
         "stack First, maxWidth: 65535" & return & \
         "stack First, maxHeight: 65535" & return & \
         "stack First, icon: 1009" & return & \
         "stack First, textFont: Courier" & return & \
         "stack First, textSize: 14" & return & \
         "stack First, textStyle: plain" & return & \
         "stack First, linkColor: red" & return & \
         "stack First, linkHiliteColor: 0,255,0" & return & \
         "stack First, linkVisitedColor: blue" & return & \
         "stack First, underlineLinks: true" & return & \
         "stack First, formatForPrinting: true" & return after tList
   put "button icons, rect: 10,20,110,50" & return & \
         "button icons, icon: 1005" & return & \
         "button icons, hiliteIcon: 1003" & return & \
         "button icons, textFont: Times" & return & \
         "button icons, textSize: 20" & return & \
         "button icons, textStyle: bold" & return & \
         "button icons, style: standard" & return & \
         "button no icons, icon: 0" & return & \
         "button no icons, hiliteIcon: 0" & return & \
         "button default, default: true" & return & \
         "button default, rect: 10,20,110,50" & return & \
         "button in turn, traversalOn: true" & return & \
         "button in turn, rect: 10,20,110,50" & return & \
         "button a menu, menuName: a panel" & return & \
         "button a menu, menuMode: pulldown" & return & \
         "button a menu, style: transparent" & return & \
         "button a cascade, menuName: a panel" & return & \
         "button a cascade, menuMode: cascade" & return & \
         "button arms, autoArm: true" & return after tList
   put "field text, htmlText: <p><b><font face=" & quote & "Times" & quote && "size=" & quote & "20" & quote \
         & ">one </font></b><i><font face=" & quote & "Courier" & quote && "size=" & quote & "11" & quote \
         && "color=" & quote & "#FF0000" & quote && "bgcolor=" & quote & "#00FF00" & quote \
         & ">two </font></i><font bgcolor=" & quote & "#0000FF" & quote & ">caf&eacute;</font></p>\n<p>two</p>" & return & \
         "field text, rect: 10,20,110,100" & return & \
         "field list, htmlText: <p>a line</p>" & return & \
         "field list, listBehavior: true" & return & \
         "field list, traversalOn: false" & return & \
         "field lines between, vGrid: true" & return & \
         "field lines between, dontWrap: true" & return after tList
   put "graphic dashed, points: 12,22\n100,30\n90,90\n20,80\n12,22" & return & \
         "graphic dashed, dashes: 6,2" & return & \
         "graphic dashed, lineSize: 3" & return & \
         "graphic dashed, arrowSize: 5" & return & \
         "graphic whole, points: 12,22\n100,30\n90,90\n20,80\n12,22" & return & \
         "graphic whole, dashes: " & return & \
         "scrollbar in turn, rect: 10,20,110,50" & return & \
         "scrollbar shows its value, rect: 10,20,110,50" & return & \
         "scrollbar shows its value, thumbPosition: 100" & return & \
         "scrollbar shows its value, thumbSize: 8192" & return & \
         "scrollbar shows its value, lineInc: 512" & return & \
         "scrollbar shows its value, pageInc: 4096" & return & \
         "image picture, rect: 10,20,11,21" & return & \
         "EPS postscript, rect: 10,20,60,80" & return & \
         "colorPalette colors, rect: 10,20,60,80" & return & \
         "group as its button, rect: 10,20,110,50" & return & \
         "group as its button, showBorder: true" & return & \
         "group as its button, opaque: true" & return & \
         "group larger, boundingRect: 0,0,200,200" & return & \
         "group larger, showBorder: true" & return after tList
   return tList
end _WhatItHas

-- And what the older ones have otherwise: the last version that has it so, the
-- object, the property and its value. The borders that show what is typed at and
-- the default button were within the rect up to 2.0, and are around it since.
private function _Otherwise
   return "1.0 stack First, title: " & return & \
         "1.0 stack First, decorations: default" & return & \
         "2.0 stack First, formatForPrinting: false" & return & \
         "2.0 stack First, linkColor: " & return & \
         "2.0 stack First, linkHiliteColor: " & return & \
         "2.0 stack First, linkVisitedColor: " & return & \
         "2.0 stack First, underlineLinks: " & return & \
         "2.0 button default, rect: 14,24,106,46" & return & \
         "2.0 button in turn, rect: 12,22,108,48" & return & \
         "2.0 button a menu, style: menu" & return & \
         "2.0 button a menu, opaque: true" & return & \
         "2.0 button a menu, autoArm: false" & return & \
         "2.0 button a cascade, style: menu" & return & \
         "2.0 button a cascade, opaque: true" & return & \
         "2.0 button a cascade, traversalOn: true" & return & \
         "2.0 button arms, style: standard" & return & \
         "2.0 button arms, opaque: true" & return & \
         "2.0 button arms, traversalOn: true" & return & \
         "2.0 field text, rect: 12,22,108,98" & return & \
         "2.0 field list, rect: 12,22,108,98" & return & \
         "2.0 field list, traversalOn: true" & return & \
         "2.0 field lines between, rect: 12,22,108,98" & return & \
         "1.4 graphic dashed, arrowSize: 3" & return & \
         "1.4 graphic whole, arrowSize: 3" & return & \
         "2.0 scrollbar in turn, rect: 12,22,108,48" & return & \
         "2.0 scrollbar shows its value, rect: 14,24,106,46" & return & \
         "1.0 group as its button, showBorder: false" & return & \
         "1.0 group as its button, opaque: false" & return & \
         "1.0 group larger, boundingRect: 10,20,110,50" & return
end _Otherwise

-- Puts what a line of such a list says into an array: [object][property]
private command _Put pLine, @xHas
   local tObject, tProperty
   replace "\n" with return in pLine
   put char 1 to offset(",", pLine) - 1 of pLine into tObject
   put char offset(",", pLine) + 2 to offset(":", pLine) - 1 of pLine into tProperty
   put char offset(":", pLine) + 2 to -1 of pLine into xHas[tObject][tProperty]
end _Put

-- What differs between two such arrays, of the objects and properties of the
-- first: a line each
private function _Differences pExpected, pHas
   local tObject, tProperty, tDifferences
   repeat for each key tObject in pExpected
      repeat for each key tProperty in pExpected[tObject]
         if pHas[tObject][tProperty] is not pExpected[tObject][tProperty] then
            put tObject & ", the" && tProperty & ": <" & pHas[tObject][tProperty] & "> and not <" \
                  & pExpected[tObject][tProperty] & ">" & return after tDifferences
         end if
      end repeat
   end repeat
   return tDifferences
end _Differences

private command _NoneOf pWhat, pLines
   if pLines is not empty then
      TestDiagnostic line 1 to 40 of pLines
   end if
   TestAssert pWhat, pLines is empty
end _NoneOf

on TestTheOldestThatIsWritten
   local tFile, tHas, tLine, tExpected
   put _TempFile() into tFile
   put AStackOfVersion("2.4") into URL ("binfile:" & tFile)
   put _Read(tFile) into tHas
   repeat for each line tLine in _WhatItHas()
      _Put tLine, tExpected
   end repeat
   _NoneOf "a stack made as one of 2.4 has all that it was made with", _Differences(tExpected, tHas)
   TestAssertIs "its number of objects", the number of elements of tHas, 24
   TestAssertIs "its script", tHas["stack First"]["script"], \
         "on aMessage" & return & "end aMessage -- caf" & numToCodepoint(233)
end TestTheOldestThatIsWritten

on TestTheOlderOnes
   local tVersion, tFile, tSaved, tNow, tHas, tExpected, tLine
   put _TempFile() into tFile
   put AStackOfVersion("2.4") into URL ("binfile:" & tFile)
   put _Read(tFile) into tNow
   repeat for each item tVersion in kVersions
      put _TempFile() into tFile
      put _TempFile() into tSaved
      put AStackOfVersion(tVersion) into URL ("binfile:" & tFile)
      put _Read(tFile, tSaved) into tHas
      put tNow into tExpected
      repeat for each line tLine in _Otherwise()
         if word 1 of tLine >= tVersion then
            _Put char offset(" ", tLine) + 1 to -1 of tLine, tExpected
         end if
      end repeat
      _NoneOf "a stack of" && tVersion && "has what it had", _Differences(tExpected, tHas)
      _NoneOf "and what it has comes back from the format of 2.4", _Differences(tHas, _Read(tSaved))
   end repeat
end TestTheOlderOnes
