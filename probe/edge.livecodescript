script "Edge"
on startup
   local tLook, tPixels, tRow, tX, tOut, tNone, tRed, tGreen, tBlue, tLast, tWide, tStyle
   create stack "EdgeStack"
   set the rect of stack "EdgeStack" to 0,0,100,100
   set the defaultStack to "EdgeStack"
   put "the version" && the version && the processor && the lookAndFeel && the environment & return into tOut
   repeat for each item tStyle in "rectangle,standard,opaque"
   repeat for each item tWide in "0,1000"
   repeat for each item tLook in "Motif,Windows 95,Macintosh,Appearance Manager"
      set the lookAndFeel to tLook
      create button "small"
      set the style of button "small" to tStyle
      set the labelWidth of button "small" to tWide
      set the showName of button "small" to false
      set the rect of button "small" to 30,30,90,60
      import snapshot from rect "0,0,100,100" of card 1 of stack "EdgeStack"
      put the imageData of the last image into tPixels
      delete the last image
      put empty into tRow
      put empty into tLast
      repeat with tX = 0 to 99
         get binaryDecode("CCCC", byte (45 * 100 + tX) * 4 + 1 to (45 * 100 + tX) * 4 + 4 of tPixels, tNone, tRed, tGreen, tBlue)
         if tRed & comma & tGreen & comma & tBlue is not tLast then
            put tRed & comma & tGreen & comma & tBlue into tLast
            put tX & ":" & tLast & space after tRow
         end if
      end repeat
      put tStyle && "labelWidth" && tWide && tLook & ":" && tRow & return after tOut
      delete button "small"
   end repeat
   end repeat
   end repeat
   write tOut to stdout
   quit
end startup
