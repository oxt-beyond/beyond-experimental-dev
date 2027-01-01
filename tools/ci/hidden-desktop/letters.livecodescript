script "LettersSpeed"
-- For this branch only: how long an engine takes to draw a card with much text

local sReport

on startup
   send "goOn" to me in 300 milliseconds
end startup

on goOn
   local tError
   try
      buildCard
      wait 500 milliseconds with messages
      repeat 3 times
         timeRedraw
         timeScroll
         timeType
         timeOneWord
      end repeat
      timeFontFile
      tell "INFO done"
   catch tError
      tell "ERROR" && replaceText(tError, return, " | ")
   end try
   put sReport into url ("binfile:" & $OXT_OUT)
   quit 0
end goOn

private command tell pText
   put pText & return after sReport
end tell

private command buildCard
   local tText, tLine, tWord, tFonts
   create stack "Letters"
   set the title of stack "Letters" to "Letters"
   set the rect of stack "Letters" to 40,40,900,720
   set the defaultStack to "Letters"
   lock screen
   create field "Text"
   set the rect of field "Text" to 10,10,600,670
   put "Arial,Times New Roman,Courier New,Verdana,Georgia" into tFonts
   repeat with tLine = 1 to 90
      repeat with tWord = 1 to 9
         put char tWord to tWord + 4 of "the quick brown fox jumps" & tLine & space into word tWord of line tLine of field "Text"
         put space after word tWord of line tLine of field "Text"
      end repeat
      set the textStyle of word 2 to 3 of line tLine of field "Text" to "bold"
      set the textStyle of word 5 of line tLine of field "Text" to "italic"
      set the textFont of word 7 to 8 of line tLine of field "Text" to item (tLine mod 5 + 1) of tFonts
      set the textSize of word 8 of line tLine of field "Text" to 10 + tLine mod 6
      set the textColor of word 9 of line tLine of field "Text" to "blue"
   end repeat
   create field "Small"
   set the rect of field "Small" to 610,10,850,300
   create field "Word"
   set the rect of field "Word" to 610,310,850,340
   unlock screen
   tell "INFO" && the version && the buildNumber && the number of lines of field "Text" && the formattedHeight of field "Text" && the screenPixelScale
end buildCard

-- All that is seen is drawn anew
private command timeRedraw
   local tStart
   put the milliseconds into tStart
   repeat with i = 1 to 100
      lock screen
      set the backgroundColor of this card to 200 + i mod 50, 220, 220
      unlock screen
   end repeat
   tell "TIME redraw" && (the milliseconds - tStart) / 100
end timeRedraw

private command timeScroll
   local tStart
   set the vScroll of field "Text" to 0
   put the milliseconds into tStart
   repeat with i = 1 to 100
      set the vScroll of field "Text" to i * 5
   end repeat
   tell "TIME scroll" && (the milliseconds - tStart) / 100
end timeScroll

private command timeType
   local tStart
   put empty into field "Small"
   put the milliseconds into tStart
   repeat with i = 1 to 400
      put char (i mod 26 + 1) of "abcdefghijklm nopqrst uvwxyz" after field "Small"
   end repeat
   tell "TIME type" && (the milliseconds - tStart) / 400
end timeType

private command timeOneWord
   local tStart
   put the milliseconds into tStart
   repeat with i = 1 to 400
      put "Number" && i into field "Word"
   end repeat
   tell "TIME oneword" && (the milliseconds - tStart) / 400
end timeOneWord

-- A font file that is not used any more: can it be deleted?
private command timeFontFile
   local tFile
   put $OXT_FONT into tFile
   start using font file tFile
   tell "INFO start using font file:" && the result
   set the textFont of field "Word" to "Tahoma"
   put "Number of things" into field "Word"
   wait 100 milliseconds with messages
   stop using font file tFile
   tell "INFO stop using font file:" && the result
   put "Number of other things" into field "Word"
   wait 100 milliseconds with messages
   delete file tFile
   tell "INFO delete file:" && the result && sysError()
end timeFontFile
