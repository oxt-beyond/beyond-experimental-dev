script "OXTHiddenStacks"
-- What a script, and Windows, have of the windows of stacks on each screen of this computer.
-- $OXT_FOLDER is where "said.txt" goes and where the program that started this looks.

constant kMessages = "preOpenStack,openStack,closeStack,resizeStack,moveStack,iconifyStack,unIconifyStack,closeStackRequest"
local sSaid, sCame, sLook

on startup
   local tError, tScreens, tNumber
   try
      put the screenRects into tScreens
      say "screens" && replaceText(tScreens, return, " and ") && "scale" && the screenPixelScale && the usePixelScaling && the systemAppearance
      makeMessages
      repeat with tNumber = 1 to the number of lines of tScreens
         runOn tNumber, line tNumber of tScreens
      end repeat
      if the number of lines of tScreens > 1 then
         betweenScreens tScreens
      end if
   catch tError
      say "ERROR" && replaceText(tError, return, " | ")
   end try
   say "QUIT"
   put sSaid into URL ("binfile:" & $OXT_FOLDER & "/said.txt")
   put "done" into URL ("binfile:" & $OXT_FOLDER & "/done")
   quit 0
end startup

on say pText
   put pText & return after sSaid
   put pText & return into URL ("binfile:" & $OXT_FOLDER & "/now.txt")
end say

on makeMessages
   local tScript, tMessage
   create invisible stack "Messages"
   repeat for each item tMessage in kMessages
      put "on " & tMessage & " p1, p2, p3, p4" & return & "noteMessage " & quote & tMessage & quote & \
            ", the short name of this stack, p1, p2, p3, p4" & return & "pass " & tMessage & return & \
            "end " & tMessage & return after tScript
   end repeat
   set the script of stack "Messages" to tScript
   insert the script of stack "Messages" into front
   start using stack "OXTHiddenStacks"
end makeMessages

on noteMessage pMessage, pStack, p1, p2, p3, p4
   local tValues
   put p1 & "," & p2 & "," & p3 & "," & p4 into tValues
   repeat while the last char of tValues is ","
      delete the last char of tValues
   end repeat
   put pMessage & "(" & tValues & ") " after sCame
end noteMessage

on look pWhat
   local tName, tLine, tStart
   wait 120 milliseconds with messages
   say "==" && pWhat
   repeat for each item tName in "One,Two"
      if there is no stack tName then next repeat
      put tName & ": rect" && the rect of stack tName && "effective" && the effective rect of stack tName into tLine
      put " mode" && the mode of stack tName && "visible" && the visible of stack tName after tLine
      put " iconic" && the iconic of stack tName && "blend" && the blendLevel of stack tName after tLine
      put " decorations" && the decorations of stack tName && "resizable" && the resizable of stack tName after tLine
      put " card" && the rect of this card of stack tName after tLine
      if the mode of stack tName is not 0 then put " screen" && the screen of stack tName after tLine
      say tLine
   end repeat
   say "came:" && sCame
   put empty into sCame
   -- the other program says what Windows has
   add 1 to sLook
   put sLook into URL ("binfile:" & $OXT_FOLDER & "/look")
   put the milliseconds into tStart
   repeat until there is a file ($OXT_FOLDER & "/seen" & sLook)
      wait 5 milliseconds with messages
      if the milliseconds - tStart > 5000 then
         say "nobody looked"
         exit look
      end if
   end repeat
   -- (a virus scanner can have the file first)
   repeat until the milliseconds - tStart > 5000
      put URL ("binfile:" & $OXT_FOLDER & "/seen" & sLook) into tLine
      if tLine is not empty then exit repeat
      wait 5 milliseconds with messages
   end repeat
   say tLine
end look

on makeOne pName, pRect, pColor
   lock messages
   create invisible stack pName
   set the title of stack pName to pName
   set the rect of stack pName to pRect
   set the backgroundColor of stack pName to pColor
   close stack pName
   set the visible of stack pName to true
   unlock messages
   set the defaultStack to "OXTHiddenStacks"
end makeOne

on removeAll
   local tName
   repeat for each item tName in "One,Two"
      if there is a stack tName then delete stack tName
   end repeat
   wait 50 milliseconds with messages
   put empty into sCame
end removeAll

function placed pScreen, pLeft, pTop, pWidth, pHeight
   return (item 1 of pScreen + pLeft) & "," & (item 2 of pScreen + pTop) & "," & \
         (item 1 of pScreen + pLeft + pWidth) & "," & (item 2 of pScreen + pTop + pHeight)
end placed

on runOn pNumber, pScreen
   local tR, tS, tLook, tStyle, tError
   put "screen" && pNumber & ", " into tS
   put placed(pScreen, 120, 110, 301, 203) into tR

   makeOne "One", tR, "220,60,60"
   go stack "One"
   look tS & "opened"
   set the topLeft of stack "One" to (item 1 of pScreen + 201) & "," & (item 2 of pScreen + 151)
   look tS & "moved"
   set the width of stack "One" to 333
   set the height of stack "One" to 217
   look tS & "sized"
   set the rect of stack "One" to the effective rect of stack "One"
   look tS & "its effective rect"
   lock screen
   set the rect of stack "One" to tR
   say "locked" && the rect of stack "One" && the effective rect of stack "One"
   unlock screen
   look tS & "sized while locked"
   set the title of stack "One" to "A title" && numToCodepoint(20013) & numToCodepoint(25991)
   look tS & "a title"
   hide stack "One"
   look tS & "hidden"
   show stack "One"
   look tS & "shown"
   set the iconic of stack "One" to true
   look tS & "minimized"
   set the iconic of stack "One" to false
   look tS & "restored"
   close stack "One"
   look tS & "closed"
   go stack "One"
   look tS & "opened again"

   repeat for each line tLook in "title" & return & "title,minimize,close" & return & "title,menu,minimize,maximize,close" & return & "0" & return & "title,close,noShadow" & return & "noShadow" & return & "default"
      try
         set the decorations of stack "One" to tLook
      catch tError
         say "not taken:" && line 1 of tError
      end try
      look tS & "decorations" && tLook
   end repeat
   set the resizable of stack "One" to false
   look tS & "not resizable"
   set the resizable of stack "One" to true
   set the minWidth of stack "One" to 320
   set the minHeight of stack "One" to 210
   set the maxWidth of stack "One" to 500
   look tS & "limits"
   set the width of stack "One" to 100
   look tS & "smaller than its limits"
   removeAll

   makeOne "One", tR, "60,180,60"
   go stack "One"
   set the blendLevel of stack "One" to 40
   look tS & "translucent"
   set the width of stack "One" to 350
   look tS & "translucent and sized"
   set the ignoreMouseEvents of stack "One" to true
   look tS & "translucent, and lets the mouse through"
   set the blendLevel of stack "One" to 0
   look tS & "lets the mouse through"
   set the ignoreMouseEvents of stack "One" to false
   look tS & "opaque"
   set the blendLevel of stack "One" to 100
   look tS & "invisible"
   set the blendLevel of stack "One" to 0
   close stack "One"
   set the blendLevel of stack "One" to 25
   go stack "One"
   look tS & "opened translucent"
   removeAll

   repeat for each item tStyle in "sharp,soft"
      makeOne "One", tR, "60,90,220"
      makeShape "One", tStyle is "soft"
      set the windowShape of stack "One" to the id of image "shape" of stack "One"
      go stack "One"
      look tS & "opened with a shape," && tStyle
      set the blendLevel of stack "One" to 30
      look tS & "a translucent shape," && tStyle
      set the blendLevel of stack "One" to 0
      set the windowShape of stack "One" to 0
      look tS & "no shape," && tStyle
      set the windowShape of stack "One" to the id of image "shape" of stack "One"
      look tS & "a shape again," && tStyle
      removeAll
   end repeat

   makeOne "One", tR, "230,200,50"
   makeOne "Two", placed(pScreen, 260, 240, 240, 160), "180,80,200"
   go stack "One"
   repeat for each item tStyle in "palette,modeless,topLevel"
      do tStyle && "stack " & quote & "Two" & quote
      look tS & "the second as" && tStyle
      close stack "Two"
   end repeat
   repeat for each item tStyle in "modal,sheet"
      put empty into sCame
      send "lookAtDialog" && quote & tS & tStyle & quote to stack "OXTHiddenStacks" in 250 milliseconds
      if tStyle is "modal" then
         modal stack "Two"
      else
         sheet "Two" in stack "One"
      end if
      look tS & "after" && tStyle
   end repeat
   drawer "Two" at right of stack "One"
   look tS & "a drawer"
   close stack "Two"
   set the systemWindow of stack "Two" to true
   go stack "Two"
   look tS & "a system window"
   set the systemWindow of stack "Two" to false
   look tS & "no system window"
   removeAll

   makeOne "One", tR, "100,200,200"
   go stack "One"
   set the scaleFactor of stack "One" to 1.5
   look tS & "a scaleFactor"
   set the scaleFactor of stack "One" to 1
   look tS & "no scaleFactor"
   repeat for each item tStyle in "exactFit,letterbox,noBorder,noScale,showAll"
      set the fullScreenMode of stack "One" to tStyle
      set the fullScreen of stack "One" to true
      look tS & "full screen" && tStyle
      set the fullScreen of stack "One" to false
      look tS & "after full screen" && tStyle
   end repeat
   removeAll

   -- opened where nothing of it would be seen, and by the window manager
   makeOne "One", placed(pScreen, 5000, 5000, 300, 200), "90,90,90"
   go stack "One"
   look tS & "opened far away"
   removeAll
end runOn

on lookAtDialog pWhat
   look pWhat
   close stack "Two"
end lookAtDialog

-- pSoft: with half-transparent pixels, else it is cut into the edge of the window
on makeShape pStack, pSoft
   local tPixels, tAlpha, tRow, tHalf
   repeat 200 times
      put numToByte(255) & numToByte(200) & numToByte(0) & numToByte(0) after tRow
   end repeat
   repeat 100 times
      put numToByte(255) after tHalf
   end repeat
   repeat 50 times
      if pSoft then put numToByte(128) after tHalf
      else put numToByte(255) after tHalf
   end repeat
   repeat 50 times
      put numToByte(0) after tHalf
   end repeat
   repeat 150 times
      put tRow after tPixels
      put tHalf after tAlpha
   end repeat
   set the defaultStack to pStack
   create invisible image "shape"
   set the rect of image "shape" to 0,0,200,150
   set the imageData of image "shape" to tPixels
   set the alphaData of image "shape" to tAlpha
   set the defaultStack to "OXTHiddenStacks"
end makeShape

on betweenScreens pScreens
   local tLine, tNumber, tRect
   makeOne "One", placed(line 1 of pScreens, 120, 110, 301, 203), "200,120,40"
   go stack "One"
   repeat with tNumber = 2 to the number of lines of pScreens
      set the rect of stack "One" to placed(line tNumber of pScreens, 120, 110, 301, 203)
      look "moved to screen" && tNumber
      set the blendLevel of stack "One" to 40
      look "translucent on screen" && tNumber
      set the blendLevel of stack "One" to 0
      look "opaque on screen" && tNumber
      -- half on this one and half on the first
      put line tNumber of pScreens into tRect
      set the topLeft of stack "One" to (item 1 of tRect - 150) & "," & (item 2 of tRect + 150)
      look "across the left edge of screen" && tNumber
      set the rect of stack "One" to placed(line 1 of pScreens, 120, 110, 301, 203)
      look "back from screen" && tNumber
   end repeat
   removeAll
end betweenScreens
