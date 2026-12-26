script "CoreGraphicsTmpLook"

private command _Out pName
   local tData
   export snapshot from rect 0, 0, 780, 260 of card 1 of stack "Tmp Look" to tData as PNG
   put base64Encode(tData) into tData
   replace return with empty in tData
   repeat while tData is not empty
      TestDiagnostic "PIC-" & pName && char 1 to 400 of tData
      delete char 1 to 400 of tData
   end repeat
end _Out

private command _Stack
   create stack "Tmp Look"
   set the rect of stack "Tmp Look" to 0, 0, 780, 260
   open stack "Tmp Look"
   set the defaultStack to "Tmp Look"
   set the backgroundColor of stack "Tmp Look" to "white"
end _Stack

on TestLookAtLabels
   local tWord, tText, tY, tN, i
   put numToCodepoint(0x05E9) & numToCodepoint(0x05DC) & numToCodepoint(0x05D5) & numToCodepoint(0x05DD) into tWord
   start using font file (TestGetEngineRepositoryPath() & "/engine/rsrc/tmpfont/DejaVuSans.ttf")
   _Stack
   put 10 into tY
   repeat for each line tText in (tWord && "123" & return & "Save" && tWord && "now" & return & tWord && "Lines" && tWord)
      add 1 to tN
      create field ("f" & tN)
      set the showBorder of field ("f" & tN) to false
      set the text of field ("f" & tN) to tText
      set the rect of field ("f" & tN) to 10, tY, 190, tY + 50
      create button ("b" & tN)
      set the label of button ("b" & tN) to tText
      set the rect of button ("b" & tN) to 200, tY, 380, tY + 40
      create group ("p" & tN)
      set the lockLocation of group ("p" & tN) to true
      set the showName of group ("p" & tN) to true
      set the showBorder of group ("p" & tN) to true
      set the label of group ("p" & tN) to tText
      set the rect of group ("p" & tN) to 390, tY, 570, tY + 60
      create button ("t" & tN)
      set the style of button ("t" & tN) to "menu"
      set the menuMode of button ("t" & tN) to "tabbed"
      set the showName of button ("t" & tN) to false
      set the text of button ("t" & tN) to tText
      set the rect of button ("t" & tN) to 580, tY, 770, tY + 64
      add 82 to tY
   end repeat
   repeat with i = 1 to the number of controls
      set the textFont of control i to "DejaVu Sans"
      set the textSize of control i to 17
   end repeat
   _Out "labels"
   delete stack "Tmp Look"
   TestAssert "seen", false
end TestLookAtLabels

on TestLookAtLists
   local tX, tStyle, tN
   start using font file (TestGetEngineRepositoryPath() & "/engine/rsrc/emscripten-desktop-fonts/Arimo-Regular.ttf")
   _Stack
   put 10 into tX
   repeat for each item tStyle in "disc,circle,square"
      add 1 to tN
      create field ("f" & tN)
      set the textFont of field ("f" & tN) to "Arimo"
      set the textSize of field ("f" & tN) to 18
      set the text of field ("f" & tN) to "Apples" & return & "Pears" & return & "Plums"
      set the listStyle of line 1 to 3 of field ("f" & tN) to tStyle
      set the rect of field ("f" & tN) to tX, 10, tX + 180, 110
      add 200 to tX
   end repeat
   _Out "lists"
   delete stack "Tmp Look"
   TestAssert "seen", false
end TestLookAtLists
