script "NoMemoryTexts"
-- The stack that texts-without-memory.livecodescript starts, in an engine that can
-- have little memory. A text of 1.2 million chars goes through each step, once when
-- there is memory, then with more and more until there is enough, and once more: a
-- line for each goes into the file that OXT_NO_MEMORY_LOG names.
local sLog, sFill, sFilled, sGiven, sPiece, sText, sWide, sScript, sMany, sLongDo, sSent

on startUp
   local tStep
   put $OXT_NO_MEMORY_LOG into sLog
   set the errorMode to "stderr"
   _log "started"
   create stack "NoMemory"
   set the defaultStack to "NoMemory"
   create button "Target"
   _makeText
   put "0123456789abcdef" into sPiece
   repeat 20 times
      put sPiece after sPiece
   end repeat
   put "." after sPiece
   -- (the library that does it is loaded at the first use)
   encrypt "a" using "aes-128-cbc" with password "a password"
   repeat for each word tStep in "joined changed upper replaced filtered split combined sorted numbers matched chunk bytes byteNumbers charToNum format merge encoded arrays base64 compressed encrypted random property properties keys propertySets parameter sent message shell clipboardText clipboardHtml done script"
      _tryStep tStep
   end repeat
   _log "done"
   quit 0
end startUp

private command _makeText
   local tLine
   repeat with tLine = 1 to 60000
      put tLine * 7919 mod 99991 & tab & "a line of text" & return after sText
   end repeat
   delete the last char of sText
   -- (one that is not native)
   put sText & numToCodepoint(8364) into sWide
   -- (many small things, and not one that is long)
   repeat with tLine = 1 to 20000
      put "a" & tLine & return after sMany
      put "add" && tLine && "to tSum" & return after sLongDo
   end repeat
   put "local tSum" & return & sLongDo & "return tSum" into sLongDo
   put "function big" & return & "return 7" & return & "end big" & return & "/*" & sText & "*/" into sScript
end _makeText

private command _tryStep pStep
   local tBefore, tNone, tAfter, tError, tTold, tRight
   set the caseSensitive to true
   put _Result(pStep) into tBefore

   -- With each try there is twice as much as before, until it is enough: the memory ends
   -- at another place of the step each time. It is told, or it is done.
   _takeMemory
   repeat 12 times
      put empty into tNone
      put empty into tError
      try
         put _Result(pStep) into tNone
      catch tError
      end try
      if tError is empty then
         put tNone is tBefore into tRight
         exit repeat
      end if
      if item 1 of line 1 of tError is not among the items of tTold then
         put item 1 of line 1 of tError & comma after tTold
      end if
      _giveMemory
   end repeat
   put empty into sFill

   put _Result(pStep) into tAfter
   _log pStep & ":" && char 1 to -2 of tTold && tRight && (tBefore is not empty and tAfter is tBefore)
end _tryStep

private function _Result pStep
   dispatch function ("_" & pStep) to me
   return the result
end _Result

function _joined
   return sText & return & sText
end _joined

function _changed
   local tText
   put sText into tText
   put "x" after tText
   return tText
end _changed

function _upper
   return toUpper(sText)
end _upper

function _replaced
   local tText
   put sText into tText
   replace "line" with "longer line" in tText
   return tText
end _replaced

function _filtered
   local tText
   put sText into tText
   filter lines of tText with "*1*"
   return tText
end _filtered

function _split
   local tText
   put sText into tText
   split tText by return and tab
   return the number of elements of tText & tText[7919]
end _split

function _combined
   local tText, tLine
   repeat for each line tLine in line 1 to 20000 of sText
      put sPiece into tText[1]
      put tLine into tText[item 1 of tLine]
   end repeat
   combine tText by return and tab
   return length(tText)
end _combined

function _sorted
   local tText
   put sText into tText
   sort lines of tText numeric by word 1 of each
   return tText
end _sorted

function _numbers
   local tText
   put sMany into tText
   replace "a" with empty in tText
   sort lines of tText descending numeric
   put tText into it
   replace return with comma in it
   return tText & sum(it)
end _numbers

-- 20,000 places that are found
function _matched
   local tPattern, tFound, tStart, tEnd
   get matchText(sText, "(?s)^(.*)line(.*)$", tFound, tPattern)
   return it & length(tFound) & tPattern & replaceText(sMany, "a([0-9])", "b")
end _matched

function _chunk
   return line 2 to -2 of sText
end _chunk

function _bytes
   return the number of bytes in byte 2 to -2 of sWide
end _bytes

function _byteNumbers
   local tNumbers, tValue
   get binaryDecode("s*", textEncode(sText, "UTF-16"), tNumbers)
   repeat for each codeunit tValue in char 1 to 20000 of sText
      put codepointToNum(tValue) & comma after it
   end repeat
   return it & tNumbers
end _byteNumbers

function _charToNum
   return charToNum(sWide)
end _charToNum

function _format
   return format("%s and %d", sText, 12)
end _format

function _merge
   return merge("[[1 + 1]]" & sText)
end _merge

function _encoded
   return textDecode(textEncode(sText, "UTF-16"), "UTF-16")
end _encoded

function _arrays
   local tArray, tCopy
   put sMany into tArray
   split tArray by return
   put sText into tArray["text"]["long"]
   put arrayDecode(arrayEncode(tArray)) into tCopy
   if tCopy is not tArray then return "not the same"
   get the keys of tCopy
   sort lines of it
   return it
end _arrays

function _base64
   return base64Encode(sText)
end _base64

function _compressed
   return decompress(compress(sText))
end _compressed

function _encrypted
   encrypt sText using "aes-128-cbc" with password "a password"
   if the result is not empty then return the result
   decrypt it using "aes-128-cbc" with password "a password"
   if the result is not empty then return the result
   return it
end _encrypted

function _random
   return the number of bytes of randomBytes(1200000) & the number of bytes of randomBytes(70000)
end _random

function _property
   set the cText of button "Target" of stack "NoMemory" to sText & "."
   return the cText of button "Target" of stack "NoMemory"
end _property

-- Many properties, names of sets and keys
function _properties
   local tArray
   put sText into tArray
   split tArray by return and tab
   set the customProperties["many"] of button "Target" of stack "NoMemory" to tArray
   if the customProperties["many"] of button "Target" of stack "NoMemory" is not tArray then return "not the same"
   get length(the customKeys["many"] of button "Target" of stack "NoMemory")
   set the customProperties["many"] of button "Target" of stack "NoMemory" to empty
   return it
end _properties

function _keys
   local tKeys
   set the customKeys["keys"] of button "Target" of stack "NoMemory" to sMany
   put the customKeys["keys"] of button "Target" of stack "NoMemory" into tKeys
   sort lines of tKeys
   return tKeys
end _keys

function _propertySets
   local tSets
   -- (each is some small things: this makes 60,000)
   set the customPropertySets of button "Target" of stack "NoMemory" to sMany & _Changed(sMany, "b") & _Changed(sMany, "c")
   put the customPropertySets of button "Target" of stack "NoMemory" into tSets
   set the customPropertySets of button "Target" of stack "NoMemory" to empty
   return tSets
end _propertySets

function _Changed pText, pChar
   replace "a" with pChar in pText
   return pText
end _Changed

function _parameter
   return _Given(sText & ".")
end _parameter

function _Given pText
   put "x" after pText
   return pText
end _Given

-- A message whose parameters are in one text
function _sent
   put empty into sSent
   send "wasSent" && quote & sText & "." & quote & ", 7" to me
   return sSent
end _sent

on wasSent pText, pNumber
   put pText & pNumber into sSent
end wasSent

function _message
   put empty into sSent
   dispatch "wasSent" to me with sText & ".", 8
   return sSent
end _message

function _shell
   return shell("seq 1 60000")
end _shell

function _clipboardText
   set the clipboardData["text"] to sWide
   return the clipboardData["text"]
end _clipboardText

function _clipboardHtml
   set the clipboardData["html"] to "<p>" & sWide & "</p>"
   return the clipboardData["html"]
end _clipboardHtml

-- 20,000 statements
function _done
   return value("_summed()", me)
end _done

function _summed
   do sLongDo
   return the result
end _summed

-- A script of which a part was left out must not run
function _script
   set the script of button "Target" of stack "NoMemory" to empty
   set the script of button "Target" of stack "NoMemory" to sScript
   local tAnswer
   dispatch function "big" to button "Target" of stack "NoMemory"
   put the result into tAnswer
   return tAnswer && length(the script of button "Target" of stack "NoMemory")
end _script

-- All the memory there is, but for less than 256 KB in one piece
private command _takeMemory
   local tSize, tError
   put empty into sFill
   put 0 into sFilled
   put 0 into sGiven
   -- (twice: an error can be for something small that the script did meanwhile)
   repeat for each item tSize in "16777216,4194304,1048576,262144,16777216,4194304,1048576,262144"
      try
         repeat forever
            put char 1 to tSize of sPiece into sFill[sFilled + 1]
            add 1 to sFilled
         end repeat
      catch tError
      end try
   end repeat
end _takeMemory

-- Gives back as much as it did before in all, or 256 KB the first time
private command _giveMemory
   local tGive
   put max(262144, sGiven) into tGive
   repeat while tGive > 0 and sFilled > 0
      subtract the number of codeunits of sFill[sFilled] from tGive
      add the number of codeunits of sFill[sFilled] to sGiven
      delete variable sFill[sFilled]
      subtract 1 from sFilled
   end repeat
end _giveMemory

private command _log pLine
   open file sLog for append
   write pLine & return to file sLog
   close file sLog
end _log
