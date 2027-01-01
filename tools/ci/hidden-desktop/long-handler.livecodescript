script "OXTLongHandler"
-- For this branch only. What one handler that does not end keeps, each time it does a
-- thing: the rounds are all in one handler, and the other program counts while it waits.

local sCount

on startup
   send "doLong" to me in 50 milliseconds
end startup

on doLong
   local tError, tRound
   try
      dispatch "thing" & $OXT_CASE & "Before"
      wait 200 milliseconds with messages
      repeat with tRound = 1 to $OXT_ROUNDS
         repeat $OXT_TIMES times
            dispatch "thing" & $OXT_CASE
            if it is "unhandled" then throw "no such thing"
         end repeat
         wait 300 milliseconds with messages
         say tRound
         repeat until there is a file ($OXT_FOLDER & "/seen" & sCount)
            wait 5 milliseconds with messages
         end repeat
      end repeat
   catch tError
      say "ERROR" && replaceText(tError, return, " | ")
      quit 1
      exit doLong
   end try
   say "over"
   quit 0
end doLong

private command say pText
   add 1 to sCount
   put pText into url ("binfile:" & $OXT_FOLDER & "/new")
   rename file ($OXT_FOLDER & "/new") to ($OXT_FOLDER & "/said" & sCount)
end say

on openOne
   create stack "One"
   set the rect of stack "One" to 100,100,500,400
   create button "B" in card 1 of stack "One"
   create field "F" in card 1 of stack "One"
end openOne

on thingNothing
end thingNothing

on thingWait
   wait 1 millisecond with messages
end thingWait

on thingWaitAlone
   wait 1 millisecond
end thingWaitAlone

on thingWindow
   create stack "Two"
   set the rect of stack "Two" to 100,100,500,400
   close stack "Two"
   delete stack "Two"
   wait 1 millisecond with messages
end thingWindow

on thingUnseen
   create invisible stack "Two"
   delete stack "Two"
end thingUnseen

on thingMoveBefore
   openOne
end thingMoveBefore

on thingMove
   set the loc of button "B" of stack "One" to random(300), random(200)
   wait 1 millisecond with messages
end thingMove

on thingTextBefore
   openOne
end thingTextBefore

on thingText
   set the text of field "F" of stack "One" to random(300)
   wait 1 millisecond with messages
end thingText

on thingTitleBefore
   openOne
end thingTitleBefore

on thingTitle
   set the title of stack "One" to random(300)
end thingTitle

on thingMouse
   get the mouseLoc
end thingMouse

on thingScreens
   get the screenRects
end thingScreens

on thingKeys
   get the keysDown
   get the shiftKey
   get the mouse
end thingKeys

on thingFonts
   get the formattedWidth of field "F" of stack "One"
end thingFonts

on thingFontsBefore
   openOne
end thingFontsBefore

on thingPictureBefore
   openOne
end thingPictureBefore

on thingPicture
   local tPicture
   export snapshot from card 1 of stack "One" to tPicture as PNG
end thingPicture

on thingClipboard
   set the clipboardData["text"] to "some words"
   get the clipboardData["text"]
end thingClipboard

on thingFiles
   get the files
   get specialFolderPath("documents")
end thingFiles

on thingAppearance
   get the systemAppearance
end thingAppearance

on thingDialogBefore
   create invisible stack "Two"
   set the rect of stack "Two" to 100,100,400,300
   close stack "Two"
   set the visible of stack "Two" to true
   set the defaultStack to the short name of me
end thingDialogBefore

on thingDialog
   send "closeTwo" to me in 1 millisecond
   modal stack "Two"
end thingDialog

on closeTwo
   close stack "Two"
end closeTwo
