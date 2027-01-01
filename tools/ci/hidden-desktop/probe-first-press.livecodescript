script "ProbeFirstPress"
-- For this branch only: what the first press on a new object sees on a Mac

global gLog

constant kStack = "Probe press"

on TestSetup
   TestSkipIfNot "ui"
   set the repeatDelay to 10000
   create stack kStack
   set the defaultStack to kStack
   set the rect of stack kStack to 60,60,560,560
   local tScript, tMessage
   put "global gLog" & return into tScript
   repeat for each item tMessage in "mouseEnter,mouseLeave,mouseMove,mouseDown,mouseUp,mouseRelease,mouseStillDown,scrollbarBeginning,scrollbarEnd,scrollbarLineInc,scrollbarLineDec,scrollbarPageInc,scrollbarPageDec,scrollbarDrag,focusIn,focusOut"
      put format("on %s pA, pB\n   put \" %s(\" & pA & comma & pB & \") to \" & the short name of the target & \" mouse \" & the mouseLoc & \" \" & the mouse & \" stack \" & the mouseStack & \";\" after gLog\n   pass %s\nend %s\n", tMessage, tMessage, tMessage, tMessage) after tScript
   end repeat
   set the script of stack kStack to tScript
end TestSetup

on TestTeardown
   set the lookAndFeel to "Appearance Manager"
   if there is a stack kStack then
      set the script of stack kStack to empty
      delete stack kStack
   end if
end TestTeardown

private command _Say pWhat
   write "# " & pWhat & return to stdout
end _Say

on TestProbe
   local tLook, tStyle, tWait, tTurn, tStart, tTarget
   _Say "screen" && the screenRect && "mouse at" && the screenMouseLoc && "stack" && the rect of stack kStack && "system" && the systemVersion
   repeat for each item tLook in "Motif,Windows 95"
      set the lookAndFeel to tLook
      repeat for each item tStyle in "scrollbar,scale"
         repeat for each item tWait in "no wait,20 ms with messages,300 ms with messages"
            repeat with tTurn = 1 to 3
               set the defaultStack to kStack
               create scrollbar "Bar"
               put the long id of scrollbar "Bar" into tTarget
               set the style of tTarget to tStyle
               set the rect of tTarget to 50, 50, 350, 70
               set the startValue of tTarget to 0
               set the endValue of tTarget to 1000
               set the thumbSize of tTarget to 100
               set the lineIncrement of tTarget to 5
               set the pageIncrement of tTarget to 20
               set the thumbPosition of tTarget to 500
               if tWait is not "no wait" then wait word 1 of tWait milliseconds with messages
               put "[before]" into gLog
               put the milliseconds into tStart
               click at 110,60
               _Say tLook && tStyle && tWait && tTurn & ": at" && the thumbPosition of tTarget && "after" && (the milliseconds - tStart) && "ms," && gLog
               put "[again]" into gLog
               set the thumbPosition of tTarget to 500
               click at 110,60
               _Say "   again: at" && the thumbPosition of tTarget & "," && gLog
               delete tTarget
            end repeat
         end repeat
      end repeat
   end repeat
   _Say "mouse at" && the screenMouseLoc
   TestAssert "done (this one always fails, so that its words are in the log)", false
end TestProbe
