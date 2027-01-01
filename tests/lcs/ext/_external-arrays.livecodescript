script "ExternalArrays"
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

/*
Run by external-arrays.livecodescript in an engine of its own, with -ui. The argument after
this file's name is the file of the external that _external-arrays.cpp makes. The stack has
it work on arrays, and writes what they are then to stdout, a line for each: "what: value".
*/

on startUp
   -- $0 is the engine in a standalone engine, and this stack's file in the
   -- development one
   local tIndex
   repeat with tIndex = 0 to $#
      if value("$" & tIndex) ends with "_external-arrays.livecodescript" then exit repeat
   end repeat

   set the externals of the templateStack to value("$" & (tIndex + 1))
   create invisible stack "Arrays"
   start using it
   set the defaultStack to "Arrays"
   create button "Addressee"
   set the script of button "Addressee" to "on getsIt pArray, pKey" & return & \
         "put pKey into pArray[pKey]" & return & "end getsIt"
   send "doAll" to me in 0 milliseconds
end startUp

on errorDialog pError
   write "error:" && item 1 of line 1 of pError & return to stdout
   quit 1
end errorDialog

-- An array with its keys in order: {a=1 in={x=3}}
private function _Shown pValue
   local tKeys, tKey, tText
   if pValue is not an array then return pValue
   put the keys of pValue into tKeys
   sort tKeys
   repeat for each line tKey in tKeys
      put tKey & "=" & _Shown(pValue[tKey]) & space after tText
   end repeat
   return "{" & char 1 to -2 of tText & "}"
end _Shown

-- What was done, and what the values are after it
private command _Say pWhat
   local tIndex, tLine
   put pWhat & ":" into tLine
   repeat with tIndex = 2 to the paramCount
      put space & _Shown(param(tIndex)) after tLine
   end repeat
   write tLine & return to stdout
end _Say

-- {a=1 b=2 in={x=3}}. As the keys are put into the variable itself, its array is one that the
-- engine goes on changing where it is
private command _Make @rArray
   put empty into rArray
   put 1 into rArray["a"]
   put 2 into rArray["b"]
   put 3 into rArray["in"]["x"]
end _Make

on doAll
   -- (The message begins with the default stack set back)
   set the defaultStack to "Arrays"
   _DoStores
   _DoRemoves
   _DoKeeps
   _DoObjects
   _DoOfLcidlc
   quit 0
end doAll

private command _DoStores
   local tArray, tSame, tOther
   _Make tArray
   put tArray into tSame
   xaPut tArray, "a", "new"
   xaPut tArray, "c", "made"
   xaPut tArray, "B", "other letters"
   _Say "stored", tArray, tSame

   -- The parameter is an element itself, and then one that is not there
   _Make tArray
   put tArray into tSame
   xaPut tArray["in"], "x", "new"
   xaPut tArray["more"], "y", "made"
   _Say "stored in an element", tArray, tSame

   _Make tArray
   xaPut tArray["in"], "self", tArray
   _Say "an array in itself", tArray

   put empty into tArray
   xaPut tArray, "a", "made"
   _Say "stored in an empty variable", tArray

   _Make tArray
   _Make tOther
   put "other" into tOther["in"]["x"]
   xaExchange tArray["in"], tOther
   _Say "exchanged", tArray, tOther

   _Say "numbers", xaNumbers(3)
   _Say "many numbers", the number of lines of the keys of xaNumbers(5000)

   put "before" into it
   xaContext "a", "new"
   _Say "it and the result", it, the result
end _DoStores

private command _DoRemoves
   local tArray, tSame, tTaken
   _Make tArray
   put tArray into tSame
   put xaTake(tArray, "a") into tTaken
   _Say "taken out", tTaken, tArray, tSame

   _Make tArray
   put "more" into tArray["in"]["y"]
   put tArray into tSame
   put xaTake(tArray["in"], "y") into tTaken
   _Say "taken out of an element", tTaken, tArray, tSame
   put xaTake(tArray, "in") into tTaken
   put "later" into tTaken["x"]
   _Say "an array is taken out", tTaken, tArray, tSame

   put xaWithout(tSame, "a") into tArray
   _Say "without", tArray, tSame
end _DoRemoves

private command _DoKeeps
   local tArray, tSame
   _Make tArray
   xaKeep tArray
   put "later" into tArray["a"]
   put "later" into tArray["in"]["x"]
   _Say "kept", xaKept()

   _Make tArray
   xaLook tArray, "in"
   put "later" into tArray["in"]["x"]
   _Say "what a key has is kept", xaKept()

   _Make tArray
   put xaSame(tArray) into tSame
   put "later" into tArray["a"]
   _Say "given back", tSame, tArray
end _DoKeeps

private command _DoObjects
   local tArray, tSent
   _Make tArray
   xaSetProperty the long id of button "Addressee", "uArray", tArray
   put "later" into tArray["a"]
   _Say "a property", the uArray of button "Addressee"

   -- A handler gets the external's array, and then the external itself does
   _Make tArray
   put xaSend(the long id of button "Addressee", "getsIt", tArray, "c") into tSent
   _Say "sent to a handler", tSent
   put xaSend(the long id of button "Addressee", "xaPut", tArray, "c") into tSent
   _Say "sent to an external", tSent
end _DoObjects

private command _DoOfLcidlc
   local tArray, tSame
   _Make tArray
   put tArray into tSame
   xaStoreKey tArray, "", "a", "new"
   xaStoreKey tArray, "in", "x", "new"
   xaStoreKey tArray, "in", "y", "made"
   xaStoreKey tArray, "further,down", "z", "made"
   _Say "stored on a path", tArray, tSame
   xaRemoveKey tArray, "", "b"
   xaRemoveKey tArray, "in", "x"
   xaRemoveKey tArray, "not,there", "x"
   _Say "taken out on a path", tArray, tSame

   -- (The result is the number of the error: what has a text is no array)
   put "text" into tArray
   xaStoreKey tArray, "", "a", "new"
   _Say "stored in a text", the result, tArray
   _Make tArray
   xaStoreKey tArray, "a,down", "z", "new"
   _Say "stored under a text", the result, tArray
end _DoOfLcidlc
