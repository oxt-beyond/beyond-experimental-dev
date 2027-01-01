script "OXTWindowRandom"
-- The same random things done to the windows of a few stacks, in the same order
-- whatever engine runs this, and what a script sees and hears of them after each:
-- log.txt and metrics.txt in $OXT_DRAWING_OUT (on Android in the app's documents
-- folder, where drawing_diff_android.py reads them). Nothing is decided here.

constant kNames = "Ada,Bob,Cyd"
constant kSteps = 12
constant kHeard = "preOpenStack,openStack,preOpenCard,openCard,closeCard,closeStackRequest,closeStack,destroyStack,deleteStack,resizeStack,moveStack,suspendStack,resumeStack,iconifyStack,unIconifyStack,desktopChanged,orientationChanged,backKey"

local sRandom, sSeen, sLines

global gHeard

function outFolder
   if the platform is "android" then
      return specialFolderPath("documents") & "/drawing-out"
   end if
   return $OXT_DRAWING_OUT
end outFolder

command logLine pText
   put pText & return after URL ("binfile:" & outFolder() & "/log.txt")
end logLine

command metric pText
   put pText & return after sLines
end metric

command writeMetrics
   put sLines after URL ("binfile:" & outFolder() & "/metrics.txt")
   put empty into sLines
end writeMetrics

-- 1 to pCount, the same ones in every engine
function rwAny pCount
   put sRandom * 16807 mod 2147483647 into sRandom
   return sRandom mod pCount + 1
end rwAny

function rwPick pItems
   return item rwAny(the number of items of pItems) of pItems
end rwPick

function rwPickLine pLines
   return line rwAny(the number of lines of pLines) of pLines
end rwPickLine

function aRect
   local tX, tY
   put rwAny(40) * 20 - 100 into tX
   put rwAny(30) * 20 - 60 into tY
   return tX & "," & tY & "," & tX + 40 + rwAny(20) * 20 & "," & tY + 30 + rwAny(18) * 20
end aRect

function onPhone
   return the platform is "android" or the platform is "iphone"
end onPhone

function aStep pName, pOther
   local tStack, tYes, tWhat
   put "stack" && quote & pName & quote into tStack
   put rwPick("true,false") into tYes
   put rwAny(64) into tWhat
   switch
   case tWhat <= 12
      return rwPick("go,go,toplevel,modeless,palette,go invisible") && tStack
   case tWhat <= 15
      return "close" && tStack
   case tWhat <= 17
      return "hide" && tStack
   case tWhat <= 19
      return "show" && tStack
   case tWhat <= 23
      return "set the rect of" && tStack && "to" && aRect()
   case tWhat is 24
      return "set the loc of" && tStack && "to" && rwAny(700) & "," & rwAny(600)
   case tWhat is 25
      return "set the" && rwPick("width,height") && "of" && tStack && "to" && rwPick("1,50,120,320,500,1500")
   case tWhat is 26
      return "set the style of" && tStack && "to" && quote & rwPick("toplevel,modeless,palette") & quote
   case tWhat is 27
      return "set the decorations of" && tStack && "to" && quote & line rwAny(5) of ("title" & return & "title,close" & return & "default" & return & "system" & return & "noShadow") & quote
   case tWhat is 28
      return "set the" && rwPick("resizable,closeBox,systemWindow,cantModify,visible,destroyStack,destroyWindow") && "of" && tStack && "to" && tYes
   case tWhat is 29
      return "set the" && rwPick("minWidth,maxWidth,minHeight,maxHeight") && "of" && tStack && "to" && rwPick("40,100,200,350,600")
   case tWhat <= 32
      return "set the fullscreen of" && tStack && "to" && tYes
   case tWhat <= 35
      return "set the fullscreenMode of" && tStack && "to" && quote & line rwAny(6) of ("exactFit" & return & "letterbox" & return & "noBorder" & return & "noScale" & return & "showAll" & return) & quote
   case tWhat <= 37
      return "set the scaleFactor of" && tStack && "to" && rwPick("0.5,1,1,1.5,2")
   case tWhat is 38
      return "set the blendLevel of" && tStack && "to" && rwPick("0,0,30,100")
   case tWhat is 39
      return "set the title of" && tStack && "to" && quote & rwPick("One,Two") & quote
   case tWhat <= 42
      return "lock screen" & return & aStep(pName, pOther) & return & aStep(pOther, pName) & return & "unlock screen"
   case tWhat is 43
      return "lock messages" & return & aStep(pName, pOther) & return & "unlock messages"
   case tWhat is 44
      return "delete" && tStack
   case tWhat <= 46
      return "go" && tStack && "in window" && quote & pOther & quote
   case tWhat is 47
      return "set the defaultStack to" && quote & pName & quote
   case tWhat <= 50
      return "go" && rwPick("next,prev,first,last") && "card of" && tStack
   case tWhat is 51
      return "set the defaultStack to" && quote & pName & quote & return & "create card"
   case tWhat is 52
      return "lock screen for visual effect" & return & "go next card of" && tStack & return & "unlock screen with visual effect" && rwPick("dissolve,push left,wipe right,plain") && "very fast"
   case tWhat is 53
      return "visual effect" && rwPick("dissolve,push left,reveal up,zoom open") && "very fast" & return & "go" && tStack
   case tWhat <= 55
      return "set the acceleratedRendering of" && tStack && "to" && tYes
   case tWhat is 56
      return "send" && quote & "closeIt" && pName & quote && "to stack" && quote & the short name of me & quote && "in 300 milliseconds" & return & "modal" && tStack
   case tWhat is 57
      return "set the script of" && tStack && "to" && quote & "on" && rwPick("resizeStack,openStack,preOpenStack,closeStack") & quote && "& return &" && quote & rwPick("get the rect of me,set the width of me to 222,lock screen,go stack the topStack") & quote && "& return &" && quote & "end resizeStack" & quote
   case tWhat is 58
      return "clone" && tStack & return & "get it" & return & "close it" & return & "delete it"
   case tWhat is 59
      return "set the label of" && tStack && "to" && quote & rwPick("L,M") & quote
   case tWhat is 60
      return "set the backgroundColor of" && tStack && "to" && quote & rwAny(250) & "," & rwAny(250) & "," & rwAny(250) & quote
   case tWhat <= 62
      if onPhone() then
         return line rwAny(5) of ("mobileShowStatusBar" & return & "mobileHideStatusBar" & return & "mobileUseDeviceResolution true" & return & "mobileUseDeviceResolution false" & return & "mobileSetAllowedOrientations" && quote & "portrait,landscape left" & quote)
      end if
      return "set the iconic of" && tStack && "to" && tYes
   default
      return "set the layerMode of button 1 of card 1 of" && tStack && "to" && quote & rwPick("static,dynamic") & quote
   end switch
end aStep

on closeIt pName
   if there is a stack pName then
      close stack pName
   end if
end closeIt

command rwListen
   local tScript, tMessage
   create invisible stack "Ear"
   -- (its own handler, as no message goes from there to this stack)
   put "global gHeard" & return & "on rwHeard pMessage, pTarget, p1, p2" & return & \
         "get word -1 of pTarget" & return & "replace quote with empty in it" & return & \
         "if it is not among the items of" && quote & kNames & quote && "then exit rwHeard" & return & \
         "put pMessage & (numToChar(40)) & p1 &" && quote & ";" & quote && "& p2 & (numToChar(41)) && it &" && quote & "/" & quote && "after gHeard" & return & \
         "end rwHeard" & return into tScript
   repeat for each item tMessage in kHeard
      put "on" && tMessage && "p1, p2" & return & "rwHeard" && quote & tMessage & quote & ", the long id of the target, p1, p2" & return & "pass" && tMessage & return & "end" && tMessage & return after tScript
   end repeat
   set the script of stack "Ear" to tScript
   insert the script of stack "Ear" into front
end rwListen

function rwAbout pName
   local tOut, tPicture, tName
   if there is no stack pName then return pName & ": none"
   put pName & ":" && the rect of stack pName & ";" && the effective rect of stack pName & "; mode" && the mode of stack pName & "; vis" && the visible of stack pName into tOut
   put "; full" && the fullscreen of stack pName && the fullscreenMode of stack pName & "; scale" && the scaleFactor of stack pName after tOut
   put "; window" && (the windowId of stack pName is not 0 and the windowId of stack pName is not empty) & "; card" && the number of this card of stack pName after tOut
   put "; fast" && the acceleratedRendering of stack pName after tOut
   if the mode of stack pName is not 0 then
      try
         export snapshot from this card of stack pName to tPicture as PNG
         put "; looks" && rwShort(tPicture) after tOut
      catch tName
         put "; looks:" && line 1 of tName after tOut
      end try
   end if
   return tOut
end rwAbout

function rwShort pData
   local tHex
   get binaryDecode("H8", md5Digest(pData), tHex)
   return tHex
end rwShort

command rwLook
   local tName, tNow, tPicture, tError, tOpen, tLine
   if gHeard is not empty then
      metric "  heard" && gHeard
      put empty into gHeard
   end if
   repeat for each item tName in kNames
      put rwAbout(tName) into tNow
      if tNow is not sSeen[tName] then
         metric "  " & tNow
         put tNow into sSeen[tName]
      end if
   end repeat
   repeat for each line tLine in the openStacks
      if tLine is among the items of kNames then put tLine & "," after tOpen
   end repeat
   put "open" && tOpen && "top" && the topStack && "default" && the defaultStack && "screen" && the screenRect && the working screenRect into tNow
   put empty into tError
   try
      export snapshot from rect (the screenRect) to tPicture as PNG
      put " shows" && rwShort(tPicture) after tNow
   catch tError
      put " shows: error" after tNow
   end try
   if tNow is not sSeen["all"] then
      metric "  " & tNow
      put tNow into sSeen["all"]
   end if
end rwLook

command makeThem
   local tName, tPlace
   lock messages
   repeat for each item tName in kNames
      add 1 to tPlace
      create invisible stack tName
      set the rect of stack tName to item tPlace of "60,140,220" & "," & item tPlace of "80,160,240" & "," & item tPlace of "380,460,540" & "," & item tPlace of "300,380,460"
      set the backgroundColor of stack tName to line tPlace of ("220,60,60" & return & "60,180,60" & return & "60,90,220")
      set the defaultStack to tName
      create button "b"
      set the style of button "b" to "rectangle"
      set the showName of button "b" to false
      set the rect of button "b" to 20,20,90,60
      create card
      set the backgroundColor of this card to "240,240,120"
      go card 1 of stack tName
      close stack tName
      set the visible of stack tName to true
      set the defaultStack to the short name of me
   end repeat
   unlock messages
end makeThem

command endThem
   local tName, tTimes
   lock messages
   unlock screen
   repeat 3 times
      repeat for each item tName in kNames
         try
            if there is a stack tName then delete stack tName
         catch tTimes
         end try
      end repeat
      wait 20 milliseconds with messages
   end repeat
   unlock messages
   if onPhone() then mobileUseDeviceResolution false
   set the defaultStack to the short name of me
   go stack the short name of me
   wait 60 milliseconds with messages
   put empty into gHeard
   put empty into sSeen
end endThem

on openStack
   send "runThem" to me in 500 milliseconds
end openStack

on runThem
   local tSeed, tStep, tName, tOther, tError, tFirst, tBegan, tSeeds, tLast
   if the platform is "android" and there is not a folder outFolder() then create folder outFolder()
   put 1 into tFirst
   put 120 into tSeeds
   if $OXT_RANDOM_SEEDS is a number then put $OXT_RANDOM_SEEDS into tSeeds
   if $OXT_RANDOM_FIRST is a number then put $OXT_RANDOM_FIRST into tFirst
   put tFirst + tSeeds - 1 into tLast
   -- (the program before crashed: what it had done is a part of the run, and the next one goes on)
   if there is a file (outFolder() & "/at.txt") then
      put URL ("binfile:" & outFolder() & "/at.txt") + 1 into tFirst
      put URL ("binfile:" & outFolder() & "/now.txt") & return & "CRASHED" & return into sLines
      writeMetrics
   end if
   logLine "INFO platform=" & the platform & " version=" & the version & " build=" & the buildNumber & " from" && tFirst
   put the milliseconds into tBegan
   try
      rwListen
      repeat with tSeed = tFirst to tLast
         put tSeed * 7919 + 17 into sRandom
         get rwAny(7)
         get rwAny(7)
         put tSeed into URL ("binfile:" & outFolder() & "/at.txt")
         put "SEED" && tSeed into URL ("binfile:" & outFolder() & "/now.txt")
         makeThem
         metric "SEED" && tSeed
         repeat with tStep = 1 to kSteps
            put rwPick(kNames) into tName
            put rwPick(kNames) into tOther
            if tStep <= 2 then
               put "go stack" && quote & tName & quote into tError
            else
               put aStep(tName, tOther) into tError
            end if
            metric "STEP" && urlEncode(tError)
            put sLines into URL ("binfile:" & outFolder() & "/now.txt")
            doIt tError
            -- (on Android a wait sees to one or two of the events that are due)
            repeat 15 times
               wait 6 milliseconds with messages
            end repeat
            rwLook
         end repeat
         put sLines & "the end of it" into URL ("binfile:" & outFolder() & "/now.txt")
         endThem
         writeMetrics
      end repeat
      logLine "INFO" && the milliseconds - tBegan && "ms"
      logLine "DONE" && tSeeds
   catch tError
      writeMetrics
      logLine "ERROR" && tError
   end try
   quit
end runThem

command doIt pStep
   local tError
   try
      do pStep
   catch tError
      metric "  error" && line 1 of tError
   end try
   unlock screen
   unlock messages
end doIt
