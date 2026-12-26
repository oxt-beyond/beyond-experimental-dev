script "CoreInterface_PropertyTablesOfObjects"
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
Which kinds of objects know which properties, for
property-tables.livecodescript. Started as a stack of its own, it writes
the list to the standard output:

   standalone-community -ui _property-tables.livecodescript

(with the widget's when the clock's extension lies in the engine's folder,
as it does where the engine was built).
A line of the list has the property as a script writes it, the kinds of
objects that it can be read of, and those that it can be set of. With
"[]" behind it, it is asked with a key, as "the textStyle["bold"] of me"
is. A property counts as known when the engine does not answer that the
object does not have it, or that it cannot be set. A widget never answers
that: what neither it nor the engine knows becomes a custom property, which
does not count.

It keeps to what LiveCode 9.6.3 reads, so that its list can be had from
the same file. (That engine ends when an eps or a video clip is asked for
"the properties", and when the layer of a clip is set: KINDS in the
environment can name the kinds of objects to ask.) A test uses it as a
library: propertiesOf.
*/

constant kStack = "oxt_property_tables"
constant kKinds = "stack,card,group,button,field,graphic,image,scrollbar,player,eps,audioClip,videoClip,widget,char,line"

-- What the engine says to a property that an object does not have, and to
-- one that cannot be set
constant kHasNot = 348
constant kCannotSet = 361

-- No object has these, and LiveCode 9.6.3 ends when one is asked for them
constant kNotAsked = "fillBack,penBack,screenPixelScale"

-- The value that a property is set to: what it was
local sValue

on startup
   local tKinds
   put $KINDS into tKinds
   if tKinds is empty then
      put kKinds into tKinds
      loadClock
      if the result is not empty then delete item itemOffset("widget", tKinds) of tKinds
   end if
   write propertiesOf(tKinds) to stdout
   quit 0
end startup

private command loadClock
   local tName
   repeat for each item tName in "com.livecode.library.widgetutils,com.livecode.widget.clock"
      load extension from file (specialFolderPath("engine") & "/packaged_extensions/" & tName & "/module.lcm")
      if the result is not empty then return the result
   end repeat
   return empty
end loadClock

-- (a widget is a clock, whose extension has to be loaded before)
function propertiesOf pKinds
   local tKind, tReference, tName, tForm, tNames, tRead, tSet, tList, tKindsRead, tKindsSet
   makeObjects pKinds
   put the propertyNames into tNames
   sort lines of tNames
   repeat for each item tKind in pKinds
      put referenceTo(tKind) into tReference
      repeat for each line tName in tNames
         if tName is among the items of kNotAsked then next repeat
         repeat for each item tForm in tName & "," & tName & "[]"
            put canRead(tForm, tReference) into tRead
            put canSet(tForm, tReference) into tSet
            if tKind is "widget" then
               if tRead then put not isCustomToRead(tForm, tReference) into tRead
               if tSet then put not isCustomToSet(tForm, tReference) into tSet
            end if
            if tRead then put comma & tKind after tKindsRead[tForm]
            if tSet then put comma & tKind after tKindsSet[tForm]
         end repeat
      end repeat
   end repeat
   removeObjects
   repeat for each line tName in tNames
      repeat for each item tForm in tName & "," & tName & "[]"
         if tKindsRead[tForm] is empty and tKindsSet[tForm] is empty then next repeat
         put tForm & tab & char 2 to -1 of tKindsRead[tForm] & tab & \
               char 2 to -1 of tKindsSet[tForm] & return after tList
      end repeat
   end repeat
   return tList
end propertiesOf

private command makeObjects pKinds
   local tKind, tFile
   create invisible stack kStack
   set the defaultStack to kStack
   create field "field"
   set the text of field "field" of stack kStack to "one two" & return & "three"
   repeat for each item tKind in pKinds
      switch tKind
         case "stack"
         case "card"
         case "field"
         case "char"
         case "line"
            break
         case "widget"
            create widget "widget" as "com.livecode.widget.clock"
            break
         case "audioClip"
         case "videoClip"
            put the temporary folder & "/oxt-property-tables.wav" into tFile
            put oneSample() into url ("binfile:" & tFile)
            do "import" && tKind && "from file tFile"
            do "set the name of last" && tKind && "to tKind"
            delete file tFile
            break
         default
            do "create" && tKind && quote & tKind & quote
      end switch
   end repeat
end makeObjects

-- A sound of one sample, as a WAV file
private function oneSample
   return binaryEncode("a4Ia4a4IssIIssa4Is", "RIFF", 38, "WAVE", "fmt ", \
         16, 1, 1, 8000, 16000, 2, 16, "data", 2, 0)
end oneSample

private command removeObjects
   delete stack kStack
end removeObjects

-- (by its id, since the name is set too)
private function referenceTo pKind
   local tReference
   switch pKind
      case "stack"
         return "stack" && quote & kStack & quote
      case "card"
         return the long id of card 1 of stack kStack
      case "char"
         return "char 2 of" && the long id of field "field" of stack kStack
      case "line"
         return "line 1 of" && the long id of field "field" of stack kStack
      default
         do "put the long id of" && pKind && quote & pKind & quote && "of stack kStack into tReference"
         return tReference
   end switch
end referenceTo

private function canRead pName, pReference
   local tError
   put empty into sValue
   try
      do "put the" && asWritten(pName) && "of" && pReference && "into sValue"
   catch tError
      return isKnown(tError, kHasNot)
   end try
   return true
end canRead

private function canSet pName, pReference
   local tError
   try
      -- (the name gives the kind too, which is no part of the name)
      if pName is "name" then do "put the short name of" && pReference && "into sValue"
      do "set the" && asWritten(pName) && "of" && pReference && "to sValue"
   catch tError
      return isKnown(tError, kHasNot & comma & kCannotSet)
   end try
   return true
end canSet

-- Whether a widget has set pName as a custom property
private function isCustomToSet pName, pReference
   set the customKeys of pReference to empty
   get canSet(pName, pReference)
   return the customKeys of pReference is not empty
end isCustomToSet

-- ...and whether it is one, not the widget's or the engine's, that is read
private function isCustomToRead pName, pReference
   local tIsCustom
   if not isCustomToSet(pName, pReference) then return false
   put "a custom one" into sValue
   get canSet(pName, pReference)
   get canRead(pName, pReference)
   put sValue is "a custom one" into tIsCustom
   set the customKeys of pReference to empty
   return tIsCustom
end isCustomToRead

private function asWritten pName
   replace "[]" with "[" & quote & "key" & quote & "]" in pName
   return pName
end asWritten

-- (161: "do" could not read it as script)
private function isKnown pError, pUnknown
   return item 1 of line 1 of pError is not among the items of (pUnknown & comma & 161)
end isKnown
