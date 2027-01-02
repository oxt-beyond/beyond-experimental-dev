script "CoreInterface_PropertyTables"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT
ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

/*
No kind of object may lose a property: a script that reads or sets it
would stop there with an error. _property-tables.txt says which kind of
object each property can be read and set of. It was written by
_property-tables.livecodescript, whose first lines say what is in it, and
holds all that LiveCode 9.6.3 has as well: OXT-Beyond's own are the
frameDurations and the playRate of an image, the hyperTalkCompatible of
a stack, and the menuUsesHiliteColor of a button and a group. A new one makes nothing fail here; it is shown, and gets a line in
the file.

What a property gives is not looked at here.
*/

on TestSetup
   local tFolder
   put the filename of me into tFolder
   set the itemDelimiter to "/"
   delete item -1 of tFolder
   start using stack (tFolder & "/_property-tables.livecodescript")
end TestSetup

on TestTeardown
   stop using stack "CoreInterface_PropertyTablesOfObjects"
end TestTeardown

on TestPropertiesOfObjects
   comparePropertiesOf "stack,card,group,button,field,graphic,image,scrollbar,player,eps,audioClip,videoClip,char,line"
end TestPropertiesOfObjects

on TestPropertiesOfWidgets
   TestSkipIfNot "lcb"
   TestLoadExtension "com.livecode.library.widgetutils"
   TestLoadExtension "com.livecode.widget.clock"
   comparePropertiesOf "widget"
end TestPropertiesOfWidgets

private command comparePropertiesOf pKinds
   local tFile, tExpected, tActual, tName, tKind, tCount, tAdd
   put the filename of me into tFile
   set the itemDelimiter to "/"
   put "_property-tables.txt" into item -1 of tFile
   put kindsOfEach(url ("binfile:" & tFile), pKinds) into tExpected
   put kindsOfEach(propertiesOf(pKinds), pKinds) into tActual

   set the itemDelimiter to comma
   repeat for each item tKind in pKinds
      local tLost
      put 0 into tCount
      put empty into tLost
      repeat for each key tName in tExpected
         if tKind is not among the items of tExpected[tName] then next repeat
         add 1 to tCount
         if tKind is not among the items of tActual[tName] then put tName & return after tLost
      end repeat
      TestAssert tKind & ": the list has its properties", tCount > 20
      sort lines of tLost
      TestAssertIs tKind & ": has all of the" && tCount && "that it had", tLost, empty
   end repeat

   repeat for each key tName in tActual
      repeat for each item tKind in tActual[tName]
         if tKind is empty or tKind is among the items of tExpected[tName] then next repeat
         put tName && "a" && tKind & return after tAdd
      end repeat
   end repeat
   sort lines of tAdd
   if tAdd is not empty then
      TestDiagnostic "New, for _property-tables.txt:" & return & tAdd
   end if
end comparePropertiesOf

-- A list as an array: "read textFont of" and "set textFont of", each with
-- the kinds of pKinds that it is so for
private function kindsOfEach pList, pKinds
   local tLine, tKind, tKinds
   replace numToChar(13) with empty in pList
   repeat for each line tLine in pList
      set the itemDelimiter to tab
      local tName, tRead, tSet
      put item 1 of tLine into tName
      put item 2 of tLine into tRead
      put item 3 of tLine into tSet
      set the itemDelimiter to comma
      repeat for each item tKind in pKinds
         if tKind is among the items of tRead then put comma & tKind after tKinds["read" && tName && "of"]
         if tKind is among the items of tSet then put comma & tKind after tKinds["set" && tName && "of"]
      end repeat
   end repeat
   return tKinds
end kindsOfEach
