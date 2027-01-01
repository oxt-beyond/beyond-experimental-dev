script "OldExternal"
-- The stack that old-external.livecodescript starts, in an engine of its own. Its arguments are
-- the external's file, and "native" or "UTF-8". It writes a line for each question, with what the
-- external got and what came of it.
global gShared
local sUTF8

on startUp
   local tArguments, tCount
   set the errorMode to "stderr"
   put the commandArguments into tArguments
   put the number of elements of tArguments into tCount
   set the externals of the templateStack to tArguments[tCount - 1]
   create stack "Asks"
   start using stack "Asks"
   set the defaultStack to "Asks"
   put tArguments[tCount] is "UTF-8" into sUTF8
   _makeControls
   _ask
   _askAboutVariables
   quit 0
end startUp

-- (é is a character of every system's own, and the euro in UTF-8 only)
private function _accented
   return "caf" & numToCodepoint(233)
end _accented

private command _makeControls
   create field "words"
   set the text of it to "one" & return & _accented()
   create field _accented()
   set the text of it to "two"
   create image "picture"
   create group "around"
   create field "inside" in group "around"
   set the text of it to "three"
end _makeControls

private command _ask
   put "shared" into gShared

   _say "getGlobal", "gShared"
   _say "getGlobal", "gNowhere"
   _say "setGlobal", "gShared", "changed" && _accented()
   _write "gShared", gShared
   _say "setGlobal", "gNew", "new"
   _say "getGlobal", "gNew"

   _say "fieldByName", "nothing", "words"
   _say "fieldByName", "true", "words"
   _say "fieldByName", "false", "words"
   _say "fieldByName", "nothing", _accented()
   _say "fieldByName", "nothing", "nowhere"
   _say "fieldByNum", "nothing", 2
   _say "fieldByNum", "nothing", 9
   _say "fieldById", "nothing", word 3 of the short id of field "words"
   _say "fieldById", "nothing", the short id of field "words"
   _say "fieldById", "nothing", 7
   _say "setFieldByName", "nothing", "words", "new" && _accented()
   _write "field", field "words"
   _say "setFieldByNum", "nothing", 2, "by number"
   _write "field", field 2
   _say "setFieldById", "nothing", the short id of field "words", "by id"
   _write "field", field "words"
   _say "setFieldByName", "nothing", "nowhere", "new"
   _say "imageByName", "nothing", "picture"
   _say "imageByName", "nothing", "nowhere"
   _say "imageByNum", "nothing", 1
   _say "imageByNum", "nothing", 9
   _say "imageById", "nothing", the short id of image "picture"
   _say "imageByLongId", the long id of image "picture"
   _say "imageByLongId", the long id of field "words"
   _say "imageByLongId", "not an image"

   _say "value", "1 + 2"
   _say "value", "toUpper(" & quote & _accented() & quote & ")"
   _say "value", "1 +"
   _say "value", "1 div 0"
   _say "message", "put 5 into gShared"
   _write "gShared", gShared
   _say "message", "no such message 1,2"
   _say "toUTF8", _accented()
   _say "toNative", _accented()
   _say "toNative", "cafe" & numToCodepoint(0x301)
   _say "file", "/"
   _write "nothing said", oldSilent() is empty
end _ask

-- An external sees the variables of the handler that calls it
private command _askAboutVariables
   local tPlain, tArray, tNew, tBinary, tNested, tString, tQuestion
   put "text," && _accented() into tPlain
   put "just text" into tString
   put "first" into tArray["a"]
   put _accented() into tArray["b"]
   put numToByte(0) & "x" & numToByte(0) into tBinary["zero"]
   put "deep" into tNested["a"]["b"]

   -- (each is what the external is asked, and a variable to write after that)
   set the itemDelimiter to "|"
   repeat for each line tQuestion in _questions()
      if sUTF8 then
         get oldAskUTF8(item 1 of tQuestion, item 2 of tQuestion, item 3 of tQuestion, item 4 of tQuestion)
      else
         get oldAsk(item 1 of tQuestion, item 2 of tQuestion, item 3 of tQuestion, item 4 of tQuestion)
      end if
      _write item 1 of tQuestion && item 2 of tQuestion && item 3 of tQuestion, it
      if item 5 of tQuestion is not empty then
         _write item 5 of tQuestion, value(item 5 of tQuestion)
      end if
   end repeat
end _askAboutVariables

private function _questions
   local tQuestions
   put "getVariable|tPlain" & return & \
         "getVariable|tArray" & return & \
         "getVariable|tNowhere" & return & \
         "getVariable|tArray[a]" & return & \
         "setVariable|tPlain|changed CAFE||tPlain" & return & \
         "setVariable|tNew|new||tNew" & return & \
         "getElement|tPlain" & return & \
         "getElement|tArray|a" & return & \
         "getElement|tArray|b" & return & \
         "getElement|tArray|CAFE" & return & \
         "getElement|tArray|nothing" & return & \
         "getElement|tArray" & return & \
         "getElement|tBinary|zero" & return & \
         "getElement|tNested|a" & return & \
         "getElement|tNested[a]|b" & return & \
         "getElement|tNowhere|a" & return & \
         "setElement|tArray|c|third|tArray['c']" & return & \
         "setElement|tArray|CAFE|fourth|tArray['CAFE']" & return & \
         "setElement|tPlain||plain|tPlain" & return & \
         "setElement|tPlain|k|key|tPlain['k']" & return & \
         "setElement|tNested[a]|c|deeper|tNested['a']['c']" & return & \
         "getArray|tArray" & return & \
         "getArray|tPlain" & return & \
         "getArray|tString" & return & \
         "getArray|tNowhere" & return & \
         "getArray|tNested" & return & \
         "getArray|tNested[a]" & return & \
         "setArray|tNew|CAFE|x|tNew['CAFE']" & return & \
         "getArray|tNew" & return & \
         "setNumbered|tNew|one||tNew[1]" & return & \
         "getArray|tNew" & return & \
         "setArray|tNested[a]|y|z|tNested['a']['y']" & return & \
         "value|tString & '!'" & return & \
         "message|put 7 into tString|||tString" into tQuestions
   replace "'" with quote in tQuestions
   replace "CAFE" with _accented() in tQuestions
   return tQuestions
end _questions

private command _say pWhat, pFirst, pSecond, pThird
   _write pWhat && pFirst && pSecond, _call(pWhat, pFirst, pSecond, pThird)
end _say

private function _call pWhat, pFirst, pSecond, pThird
   if sUTF8 then return oldAskUTF8(pWhat, pFirst, pSecond, pThird)
   return oldAsk(pWhat, pFirst, pSecond, pThird)
end _call

-- Characters that are not of ASCII are written as their numbers
private command _write pName, pText
   local tChar, tLine
   repeat for each codepoint tChar in pName & ":" && pText
      if codepointToNum(tChar) < 32 or codepointToNum(tChar) > 126 then
         put "<" & codepointToNum(tChar) & ">" after tLine
      else
         put tChar after tLine
      end if
   end repeat
   write tLine & return to stdout
end _write
