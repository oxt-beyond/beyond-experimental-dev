script "NoMemoryFields"
-- The stack that text-without-memory.livecodescript starts, in an engine that can
-- have little memory. Each form of a field's text goes out, and in again, first when there
-- is memory and then with more and more until there is enough: a line for each goes into the
-- file that OXT_NO_MEMORY_LOG names. The text is one with long lines, and one with many.
local sLog, sFill, sFilled, sGiven, sPiece, sValue, sTold, sRight

on startUp
   local tForm
   put $OXT_NO_MEMORY_LOG into sLog
   set the errorMode to "stderr"
   set the caseSensitive to true
   _log "started"
   create stack "NoMemory"
   set the defaultStack to "NoMemory"
   create field "Long"
   create field "Many"
   create field "From"
   create field "To"
   _makeText
   put "0123456789abcdef" into sPiece
   repeat 20 times
      put sPiece after sPiece
   end repeat
   put "." after sPiece
   repeat for each item tForm in "text,plainText,formattedText,unicodeText,htmlText,rtfText,styledText,markdownText"
      _tryForm "Long", tForm
      _tryForm "Many", tForm
   end repeat
   repeat for each item tForm in "linkText,metadata,metadata of a line,letters"
      _tryLong tForm
   end repeat
   _trySort
   _log "done"
   quit 0
end startUp

-- About a million chars with a few styles, a list and a character that is not native
private command _makeText
   local tLine, tStyled, i
   put "abc " & numToCodepoint(8364) & " <&> \{} *x* " into tLine
   repeat 16 times
      put tLine after tLine
   end repeat
   put tLine into tStyled[1]["runs"][1]["text"]
   put "bold" into tStyled[1]["runs"][1]["style"]["textStyle"]
   put "plain" into tStyled[1]["runs"][2]["text"]
   put "a link" into tStyled[1]["runs"][2]["style"]["linkText"]
   put "the second" into tStyled[2]["runs"][1]["text"]
   put "disc" into tStyled[2]["style"]["listStyle"]
   set the dontWrap of field "Long" to true
   set the dontWrap of field "To" to true
   set the styledText of field "Long" to tStyled

   put empty into tLine
   repeat with i = 1 to 20000
      put "line" && i & return after tLine
   end repeat
   set the text of field "Many" to tLine
   set the textStyle of word 1 of line 10000 of field "Many" to "italic"
end _makeText

-- With each try there is twice as much as before, until it is enough: the memory ends at
-- another place of the step each time. The script is told, or it is done.
private command _tryForm pFrom, pForm
   local tTold, tOnce
   put the pForm of field pFrom into sValue

   set the text of field "To" to "as it was"
   _tryUntilDone "get", pFrom, pForm
   put sTold && sRight into tTold
   -- (the plainText can't be set)
   if pForm is "plainText" then
      _log pFrom && pForm & ":" && tTold
      exit _tryForm
   end if

   -- (not all of a field comes back from each form of its text)
   set the pForm of field "To" to sValue
   put the pForm of field "To" into tOnce
   set the text of field "To" to "as it was"
   _tryUntilDone "set", pFrom, pForm
   put space & sTold && sRight after tTold
   -- what is there in the end is whole
   put space & (the pForm of field "To" is tOnce) after tTold
   _log pFrom && pForm & ":" && tTold
end _tryForm

private command _tryUntilDone pStep, pFrom, pForm
   local tError
   put empty into sTold
   put true into sRight
   _takeMemory
   repeat 12 times
      put empty into tError
      try
         if pStep is "get" then _get pFrom, pForm
         else set the pForm of field "To" to sValue
      catch tError
      end try
      if tError is empty then exit repeat
      if item 1 of line 1 of tError is not among the items of sTold then
         put item 1 of line 1 of tError & comma after sTold
      end if
      _giveMemory
      -- (to look at it needs memory, too. If there is not enough yet, this is done after the next try)
      try
         if the text of field "To" is not "as it was" then put false into sRight
      catch tError
      end try
   end repeat
   put empty into sFill
   delete the last char of sTold
end _tryUntilDone

-- (without an error it is the same as when there is memory)
private command _get pFrom, pForm
   local tValue
   put the pForm of field pFrom into tValue
   if tValue is not sValue then put false into sRight
end _get

-- A text with one thing in it that is long. (Without memory for that, the text came without it)
private command _tryLong pWhat
   local tForm, tLong
   put char 1 to 1000000 of sPiece into tLong
   set the text of field "From" to "ab"
   put "htmlText" into tForm
   switch pWhat
      case "linkText"
         set the linkText of char 1 of field "From" to tLong
         break
      case "metadata"
         set the metadata of char 1 of field "From" to tLong
         break
      case "metadata of a line"
         set the metadata of line 1 of field "From" to tLong
         break
      case "letters"
         put "rtfText" into tForm
         set the text of field "From" to char 1 to 240000 of tLong
         break
   end switch
   put empty into tLong
   put the tForm of field "From" into sValue
   set the text of field "To" to "as it was"
   _tryUntilDone "set", "From", tForm
   _log "long" && pWhat & ":" && sTold && sRight && \
         (the text of field "To" is the text of field "From") && \
         (the linkText of char 1 of field "To" is the linkText of char 1 of field "From") && \
         (the metadata of char 1 of field "To" is the metadata of char 1 of field "From") && \
         (the metadata of line 1 of field "To" is the metadata of line 1 of field "From")
end _tryLong

-- A field with more lines than there is memory to list
private command _trySort
   local tLines, tBefore, tError, tTold
   put "b" & return & "a" & return into tLines
   repeat 16 times
      put tLines after tLines
   end repeat
   set the text of field "To" to tLines
   put the text of field "To" into tBefore
   put true into sRight
   _takeMemory
   repeat 12 times
      put empty into tError
      try
         sort lines of field "To"
      catch tError
      end try
      if tError is empty then exit repeat
      put item 1 of line 1 of tError into tTold
      _giveMemory
      try
         if the text of field "To" is not tBefore then put false into sRight
      catch tError
      end try
   end repeat
   put empty into sFill
   _log "sort:" && tTold && sRight && (line 1 to 2 of field "To" is "a" & return & "a") && \
         (the number of lines of field "To" is the number of lines of tBefore)
end _trySort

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
