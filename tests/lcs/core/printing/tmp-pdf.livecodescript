script "CorePrintingTmpPdf"

on TestLookAtAPdf
   local tFile, tHebrew, tArabic, tCode, tText, tY, tN, tData, tPng, tError
   repeat for each item tCode in "5E9,5DC,5D5,5DD"
      put numToCodepoint(baseConvert(tCode, 16, 10)) after tHebrew
   end repeat
   repeat for each item tCode in "645,631,62D,628,627"
      put numToCodepoint(baseConvert(tCode, 16, 10)) after tArabic
   end repeat
   put TestGetTestBuildFolder() & slash & "tmp-look.pdf" into tFile
   create stack "Tmp Look"
   set the rect of stack "Tmp Look" to 0, 0, 560, 400
   set the defaultStack to "Tmp Look"
   put 10 into tY
   repeat for each line tText in ("Hamburg" & return & tHebrew && "123" & return & "Save" && tHebrew && "now" & return & tArabic && "123" & return & tHebrew && "Lines" && tHebrew & return & "a" & numToCodepoint(0x1F600) & "b" && numToCodepoint(0x1F44D) && "c")
      add 1 to tN
      create field ("f" & tN)
      set the text of field ("f" & tN) to tText
      set the rect of field ("f" & tN) to 10, tY, 180, tY + 40
      create button ("b" & tN)
      set the label of button ("b" & tN) to tText
      set the rect of button ("b" & tN) to 190, tY, 360, tY + 40
      create group ("p" & tN)
      set the lockLocation of group ("p" & tN) to true
      set the showName of group ("p" & tN) to true
      set the showBorder of group ("p" & tN) to true
      set the label of group ("p" & tN) to tText
      set the rect of group ("p" & tN) to 370, tY, 550, tY + 50
      add 64 to tY
   end repeat
   repeat with tN = 1 to the number of controls
      set the textSize of control tN to 18
   end repeat
   try
      export snapshot from rect "0,0,560,400" of this card to tPng as PNG
      put base64Encode(tPng) into tData
      replace return with empty in tData
      repeat while tData is not empty
         TestDiagnostic "PIC-screen" && char 1 to 400 of tData
         delete char 1 to 400 of tData
      end repeat
   catch tError
      TestDiagnostic "PIC-error" && tError
   end try
   open printing to pdf tFile
   print this card
   close printing
   TestDiagnostic "PDF-result" && quote & the result & quote
   put base64Encode(url ("binfile:" & tFile)) into tData
   replace return with empty in tData
   repeat while tData is not empty
      TestDiagnostic "PDF-DATA" && char 1 to 400 of tData
      delete char 1 to 400 of tData
   end repeat
   delete stack "Tmp Look"
   TestAssert "seen", false
end TestLookAtAPdf
