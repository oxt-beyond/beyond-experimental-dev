script "OXTWindowScriptSizeCheck"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

-- The stacks for tools/ci/window_script_size_check.py (see there), which
-- runs
--
--    <standalone engine> tools/ci/window-script-size-check.livecodescript
--
-- on Linux under Xvfb and a window manager, and looks at the windows from
-- outside. Environment:
--    OXT_WSS_DIR   a folder: the script appends its lines (READY name
--                  windowId rect wanted, where wanted is the rect that
--                  the script gave the stack; ERROR ..., DONE) to
--                  log.txt and goes on from a case once go-<name> exists

command logLine pText
   put pText & return after URL ("binfile:" & $OXT_WSS_DIR & "/log.txt")
end logLine

command waitGo pName
   repeat 600 times
      if there is a file ($OXT_WSS_DIR & "/go-" & pName) then exit waitGo
      wait 100 milliseconds with messages
   end repeat
   logLine "ERROR no go-" & pName
end waitGo

on startup
   try
      runCheck
   catch tError
      logLine "ERROR " & line 1 of tError
   end try
   logLine "DONE"
   quit
end startup

-- What the window manager does with a window arrives as events: a while
-- later the stack has the rect it is going to keep
command settle
   wait 700 milliseconds with messages
end settle

command showCase pName, pWanted
   settle
   logLine "READY" && pName && the windowId of stack pName && the rect of stack pName && pWanted
   waitGo pName
end showCase

command endCase pName
   close stack pName
   delete stack pName
end endCase

command runCheck
   local tRect, tFile
   logLine "INFO platform=" & the platform & " version=" & the version

   -- a new stack is 256 by 256 until a script says something else
   create stack "WSSMade"
   set the rect of stack "WSSMade" to 200,150,500,350
   showCase "WSSMade", "200,150,500,350"
   endCase "WSSMade"

   -- the same, and gone to at once, which raises the window
   create stack "WSSGone"
   set the rect of stack "WSSGone" to 220,150,520,350
   go stack "WSSGone"
   showCase "WSSGone", "220,150,520,350"
   endCase "WSSGone"

   -- one property after the other
   create stack "WSSParts"
   set the width of stack "WSSParts" to 340
   set the height of stack "WSSParts" to 180
   set the topLeft of stack "WSSParts" to 240,150
   go stack "WSSParts"
   showCase "WSSParts", "240,150,580,330"
   endCase "WSSParts"

   -- a stack from a file, which its own openStack sizes and raises
   put $OXT_WSS_DIR & "/opens.livecode" into tFile
   create invisible stack "WSSOpens"
   set the rect of stack "WSSOpens" to 100,100,500,400
   set the script of stack "WSSOpens" to "on openStack" & return & \
         "set the rect of me to 260,150,600,370" & return & "go me" & return & "end openStack"
   save stack "WSSOpens" as tFile
   delete stack "WSSOpens"
   go stack tFile
   showCase "WSSOpens", "260,150,600,370"
   endCase "WSSOpens"

   -- two at once, the first one gone to
   create stack "WSSFirst"
   create stack "WSSSecond"
   set the rect of stack "WSSFirst" to 280,150,580,350
   set the rect of stack "WSSSecond" to 640,150,1000,390
   go stack "WSSFirst"
   showCase "WSSFirst", "280,150,580,350"
   showCase "WSSSecond", "640,150,1000,390"
   endCase "WSSFirst"
   endCase "WSSSecond"

   -- windows that are open for a while, changed and changed back at once: they
   -- have to keep what the stack says right after that
   create stack "WSSBack"
   settle
   set the rect of stack "WSSBack" to 300,150,620,350
   settle
   set the width of stack "WSSBack" to 500
   set the width of stack "WSSBack" to 320
   put the rect of stack "WSSBack" into tRect
   showCase "WSSBack", tRect
   endCase "WSSBack"

   -- (a pixel is enough to have a window laid out and drawn again)
   create stack "WSSPixel"
   settle
   set the rect of stack "WSSPixel" to 320,150,640,350
   settle
   set the height of stack "WSSPixel" to the height of stack "WSSPixel" + 1
   set the height of stack "WSSPixel" to the height of stack "WSSPixel" - 1
   put the rect of stack "WSSPixel" into tRect
   showCase "WSSPixel", tRect
   endCase "WSSPixel"

   create stack "WSSMoved"
   settle
   set the rect of stack "WSSMoved" to 340,150,660,350
   settle
   set the topLeft of stack "WSSMoved" to 500,300
   set the topLeft of stack "WSSMoved" to 340,150
   put the rect of stack "WSSMoved" into tRect
   showCase "WSSMoved", tRect
   endCase "WSSMoved"
end runCheck
