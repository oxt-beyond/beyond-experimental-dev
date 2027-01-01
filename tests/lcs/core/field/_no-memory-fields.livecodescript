script "NoMemoryFields"
-- The stack that text-without-memory.livecodescript starts, in an engine that can
-- have little memory. Each form of a field's text goes out, and in again, once
-- when there is memory and once when there is not enough: a line for each goes
-- into the file that OXT_NO_MEMORY_LOG names.
local sLog, sFill, sPiece

on startUp
   local tForm
   put $OXT_NO_MEMORY_LOG into sLog
   set the errorMode to "stderr"
   _log "started"
   create stack "NoMemory"
   set the defaultStack to "NoMemory"
   create field "From"
   create field "To"
   _makeText
   put "0123456789abcdef" into sPiece
   repeat 20 times
      put sPiece after sPiece
   end repeat
   put "." after sPiece
   repeat for each item tForm in "text,plainText,formattedText,unicodeText,htmlText,rtfText,styledText,markdownText"
      _tryForm tForm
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
   local tLine, tStyled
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
   set the dontWrap of field "From" to true
   set the dontWrap of field "To" to true
   set the styledText of field "From" to tStyled
end _makeText

private command _tryForm pForm
   local tValue, tNone, tError, tGet, tSet
   put the pForm of field "From" into tValue
   set the text of field "To" to "as it was"

   _takeMemory
   try
      put the pForm of field "From" into tNone
   catch tError
   end try
   put empty into sFill
   put item 1 of line 1 of tError && (tNone is empty) into tGet

   -- (the plainText can't be set)
   if pForm is "plainText" then
      _log pForm & ":" && tGet
      exit _tryForm
   end if

   put empty into tError
   _takeMemory
   try
      set the pForm of field "To" to tValue
   catch tError
   end try
   put empty into sFill
   put item 1 of line 1 of tError && (the text of field "To" is "as it was") into tSet

   -- and with memory it all works again
   set the pForm of field "To" to tValue
   _log pForm & ":" && tGet && tSet && (the pForm of field "To" is the pForm of field "To") && \
         (the number of chars of field "To" > 500000)
end _tryForm

-- There is memory for the text as it comes, and none for one thing that is in it
private command _tryLong pWhat
   local tForm, tLong, tValue, tError, tSame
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
   put the tForm of field "From" into tValue
   set the text of field "To" to "as it was"

   _takeMemory
   try
      set the tForm of field "To" to tValue
   catch tError
   end try
   put empty into sFill
   put the text of field "To" is "as it was" into tSame

   set the tForm of field "To" to tValue
   _log "long" && pWhat & ":" && item 1 of line 1 of tError && tSame && \
         (the text of field "To" is the text of field "From") && \
         (the linkText of char 1 of field "To" is the linkText of char 1 of field "From") && \
         (the metadata of char 1 of field "To" is the metadata of char 1 of field "From") && \
         (the metadata of line 1 of field "To" is the metadata of line 1 of field "From")
end _tryLong

-- A field with more lines than there is memory to list
private command _trySort
   local tLines, tBefore, tError, tSame
   put "b" & return & "a" & return into tLines
   repeat 16 times
      put tLines after tLines
   end repeat
   set the text of field "To" to tLines
   put the text of field "To" into tBefore
   _takeMemory
   try
      sort lines of field "To"
   catch tError
   end try
   put empty into sFill
   put the text of field "To" is tBefore into tSame
   sort lines of field "To"
   _log "sort:" && item 1 of line 1 of tError && tSame && (line 1 to 2 of field "To" is "a" & return & "a") && \
         (the number of lines of field "To" is the number of lines of tBefore)
end _trySort

-- All the memory there is, but for less than 256 KB in one piece. There is room for what is small: a long text
-- with many styles takes many small pieces, and without one of those the engine can't go on
private command _takeMemory
   local tSize, tCount, tError
   put empty into sFill
   repeat with tCount = 1 to 1200
      put char 1 to 60000 of sPiece into sFill["small"][tCount]
   end repeat
   repeat for each item tSize in "16777216,4194304,1048576,262144"
      try
         repeat forever
            add 1 to tCount
            put char 1 to tSize of sPiece into sFill[tCount]
         end repeat
      catch tError
      end try
   end repeat
   repeat with tCount = 1 to 1200 step 2
      delete variable sFill["small"][tCount]
   end repeat
end _takeMemory

private command _log pLine
   open file sLog for append
   write pLine & return to file sLog
   close file sLog
end _log
