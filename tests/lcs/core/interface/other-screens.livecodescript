script "CoreInterfaceOtherScreens"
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

/*
Screens that are not as the one of the tests: with another scale, panels, and fewer colours. Each is
an X server of its own, where another program runs that says what it finds.
*/

local sLibrary, sMouse, sServer, sDisplay

on TestSetup
   TestSkipIfNot "ui"
   TestSkipIfNot "platform", "Linux"
   if shell("command -v Xvfb") is empty then
      throw "SKIP test needs Xvfb"
   end if
   put the effective filename of me into sLibrary
   set the itemDelimiter to slash
   put sLibrary into sMouse
   put "_other-program.livecodescript" into item -1 of sLibrary
   put "_keys-and-mouse.livecodescript" into item -1 of sMouse
   start using stack sLibrary
   start using stack sMouse
   put empty into sServer
end TestSetup

on TestTeardown
   NoScreen
   if there is a stack sMouse then
      stop using stack sMouse
      delete stack sMouse
   end if
   if there is a stack sLibrary then
      stop using stack sLibrary
      delete stack sLibrary
   end if
end TestTeardown

-- a screen of this size and depth, such as 1280x1024x24
private command NewScreen pSize, pOptions
   local tFile, tEnd
   NoScreen
   put the tempName into tFile
   put shell("Xvfb -displayfd 1 -nolisten tcp -screen 0" && pSize && pOptions && ">" && tFile && "2> /dev/null & echo $!") into sServer
   put word 1 of sServer into sServer
   put the milliseconds + 10000 into tEnd
   repeat until URL ("file:" & tFile) is not empty or the milliseconds > tEnd
      wait 20 milliseconds with messages
   end repeat
   put ":" & word 1 of URL ("file:" & tFile) into sDisplay
   delete file tFile
   get KeysAndMouseStart(sDisplay)
   if it is not empty then
      throw "no screen:" && it
   end if
end NewScreen

private command NoScreen
   if sServer is not empty then
      OtherProgramStop
      KeysAndMouseStop
      get shell("kill" && sServer)
      put empty into sServer
   end if
end NoScreen

-- the other program on that screen
private command NewProgram pBefore, pOptions
   OtherProgramStop
   get OtherProgramStart("env DISPLAY=" & sDisplay && pBefore, pOptions)
   if it is not empty then
      throw it
   end if
end NewProgram

private function OnIt pScript
   OtherProgram pScript
   return replaceText(the result, return, "/")
end OnIt

private command Desktop pWhat
   KeysAndMouse pWhat
   TestAssertIs "done:" && pWhat, the result, empty
end Desktop

private function Quoted pText
   return quote & pText & quote
end Quoted

on TestPanels
   local tSide, tRoom
   put "40,0,800,600/0,0,760,600/0,40,800,600/0,0,800,560" into tRoom
   set the itemDelimiter to slash
   repeat for each word tSide in "left right top bottom"
      NewScreen "800x600x24"
      Desktop "panel" && tSide && "40"
      NewProgram
      TestAssertIs "a panel at the" && tSide, OnIt("return the screenRect & space & the working screenRect"), "0,0,800,600" && item 1 of tRoom
      delete item 1 of tRoom
   end repeat
   Desktop "panel top 30; root _NET_WORKAREA CARDINAL 10 20 700 500"
   NewProgram
   TestAssertIs "two, and what the desktop says", OnIt("return the working screenRect"), "10,20,710,520"
end TestPanels

-- what a program sees of a screen whose dots are smaller
private function ScaledAsSeen
   return OnIt("local tSaid" & return & "put the screenRect & space & the screenPixelScale & space & the usePixelScaling & space & the pixelScale into tSaid" & return & \
         "set the rect of this stack to 50,60,250,160" & return & "wait 100 milliseconds with messages" & return & \
         "set the backgroundColor of this stack to " & Quoted("200,0,0") & return & "wait 100 milliseconds with messages" & return & \
         "put space & the rect of this stack after tSaid" & return & \
         "import snapshot from rect " & Quoted("40,50,260,170") & return & \
         "put space & the width of the last image & comma & the height of the last image & space & byteToNum(byte 2 of the imageData of the last image) after tSaid" & return & \
         "put space & byteToNum(byte ((the height of the last image div 2 * the width of the last image) + 30) * 4 + 2 of the imageData of the last image) after tSaid" & return & \
         "return tSaid")
end ScaledAsSeen

on TestScales
   NewScreen "1600x1200x24"
   NewProgram
   TestAssertIs "none", ScaledAsSeen(), \
         "0,0,1600,1200 1 false 1 50,60,250,160 220,120 0 200"
   NewProgram "GDK_SCALE=2"
   TestAssertIs "in the environment", ScaledAsSeen(), \
         "0,0,800,600 2 true 1 50,60,250,160 440,240 0 200"
   TestAssertIs "where the mouse is", OnIt("set the screenMouseLoc to 100,120" & return & "wait 50 milliseconds with messages" & return & "return the screenMouseLoc & space & the mouseLoc"), "100,120 50,60"
   Desktop "root RESOURCE_MANAGER STRING Xft.dpi: 192"
   NewProgram
   TestAssertIs "of the fonts", ScaledAsSeen(), \
         "0,0,800,600 2 true 1 50,60,250,160 440,240 0 200"
   NewProgram "GDK_SCALE=1"
   TestAssertIs "but not in the environment", ScaledAsSeen(), \
         "0,0,1600,1200 1 false 1 50,60,250,160 220,120 0 200"
   Desktop "settings Net/Number 7; settings Gdk/WindowScalingFactor 3"
   NewProgram
   TestAssertIs "of the desktop's settings", ScaledAsSeen(), \
         "0,0,534,400 3 true 1 50,60,250,160 660,360 0 200"
   TestAssertIs "without it", OnIt("set the usePixelScaling to false" & return & "return the screenRect & space & the usePixelScaling"), "0,0,1600,1200 false"
end TestScales

on TestScreensWithFewColors
   local tDepth, tLook
   -- a red of 200 is the 25th of 31 when there are 5 bits for it
   put "206,0 206,0 200,0" into tLook
   repeat for each item tDepth in "15,16,30"
      NewScreen "800x600x" & tDepth
      NewProgram
      TestAssertIs "a screen with" && tDepth && "bits", ColorsAsSeen(), "TrueColor" && word 1 of tLook
      delete word 1 of tLook
   end repeat
   NewScreen "800x600x8"
   NewProgram
   TestAssertIs "a screen with 8 bits", word 1 of ColorsAsSeen(), "PseudoColor"
end TestScreensWithFewColors

on TestBackdropOnOtherScreens
   local tDepth
   repeat for each item tDepth in "15,16,24,30"
      NewScreen "800x600x" & tDepth
      NewProgram
      TestAssertIs "a picture behind the stacks with" && tDepth && "bits", OnIt(Written("local tData, tSaid" & \
            "/repeat 64 times/put numToByte(0) & numToByte(255) & numToByte(255) & numToByte(0) after tData/end repeat" & \
            "/create image 'picture'/set the width of image 'picture' to 8/set the height of image 'picture' to 8" & \
            "/set the imageData of image 'picture' to tData" & \
            "/set the backdrop to 'blue'/put OnTheScreen(20, 20) into tSaid" & \
            "/set the backdrop to the id of image 'picture'/put space & OnTheScreen(20, 20) && OnTheScreen(500, 560) after tSaid" & \
            "/set the backdrop to 'none'/return tSaid && OnTheScreen(20, 20)")), \
            "0,0,255 255,255,0 255,255,0 0,0,0"
   end repeat
end TestBackdropOnOtherScreens

-- an X server has several ways to show colours, and the engine can be told to take another one
on TestWaysToShowColors
   local tVisual, tKinds, tKind, tDepth, tSeen
   put "StaticGray,GrayScale,StaticColor,PseudoColor,TrueColor,DirectColor" into tKinds
   repeat for each item tDepth in "8,24"
      NewScreen "800x600x" & tDepth
      put empty into tSeen
      repeat for each word tVisual in KeysAndMouseAsked("visuals")
         replace colon with comma in tVisual
         put item 1 of tVisual + 1 into tKind
         if tKind is not among the items of tSeen then
            put tKind & comma after tSeen
            NewProgram empty, "-visualid" && item 2 of tVisual
            TestAssertIs "a screen with" && tDepth && "bits shows colours as" && item tKind of tKinds, \
                  word 1 of ColorsAsSeen(), item tKind of tKinds
         end if
      end repeat
      TestAssert "there were some", tSeen is not empty
   end repeat
   NewProgram empty, "-visualid 1"
   TestAssertIs "one that is not there", ColorsAsSeen(), "TrueColor 200,0"
end TestWaysToShowColors

private function ColorsAsSeen
   return OnIt("local tSaid" & return & "put the screenType into tSaid" & return & \
         "set the backgroundColor of this stack to " & Quoted("200,0,0") & return & "wait 100 milliseconds with messages" & return & \
         "import snapshot from rect the rect of this stack" & return & \
         "return tSaid & space & byteToNum(byte 2 of the imageData of the last image) & comma & byteToNum(byte 3 of the imageData of the last image)")
end ColorsAsSeen

/*
With a window manager, which the programs of a desktop ask for the keyboard, the front, and how to be
minimized. Its name is that of a real one, as the engine is careful with what some of them do
*/
on TestWindowManagerPlain
   Manages "Plain", "()", "", ""
end TestWindowManagerPlain

-- here another program makes the frames, and had none for a window that was opened again at once
on TestWindowManagerGnome
   Manages "GNOME Shell", "()", "", ""
end TestWindowManagerGnome

-- under these two a palette belongs to the stack in use, and is minimized with it. KDE's is given
-- to the next one then, and so comes back at once
on TestWindowManagerKde
   Manages "KWin", "(One)", "Tool iconifyStack, |, Tool unIconifyStack", ""
end TestWindowManagerKde

on TestWindowManagerWlroots
   Manages "wlroots wm", "(One)", "Tool iconifyStack, |", "Tool unIconifyStack, "
end TestWindowManagerWlroots

-- pOwned: what the palette belongs to while the stack One is in use, pAway: what comes to it while
-- that is minimized, around what comes to the other stack, and pBack: when it is back
private command Manages pName, pOwned, pAway, pBack
   local tFrame, tWithTwo, tThen, tAll
   NewScreen "1000x800x24"
   Desktop "manage" && pName
   NewProgram
   put replaceText(pOwned, "One", "Two") into tWithTwo
   if pAway is empty then
      put "|" into pAway
   end if
   get OnIt(StacksThatSay())
   Says "opened", empty, "One suspendStack"
   InOrder "in order", "One() Two() Tool" & tWithTwo
   Desktop "activate" && IdOf("One")
   Says "another one is in use", empty, "Two suspendStack, One resumeStack"
   InOrder "and in front", "Two() One() Tool" & pOwned
   Desktop "minimize" && IdOf("One")
   Says "minimized", empty, "One iconifyStack, One suspendStack, " & replaceText(pAway, "\|", "Two resumeStack")
   InOrder "the windows then", word 1 to -1 of ("Two()" && Either(pName is "wlroots wm", "", "Tool" & tWithTwo))
   Desktop "activate" && IdOf("One")
   Says "and back", empty, "One unIconifyStack, " & pBack & "Two suspendStack, One resumeStack"
   InOrder "in front again", "Two() One() Tool" & pOwned
   Desktop "place" && IdOf("Two") && "50 60 400 300"
   Says "moved", empty, "Two resizeStack, Two moveStack"
   TestAssertIs "to there", OnIt(Written("return the rect of stack 'Two'")), "50,60,450,360"

   put KeysAndMouseAsked("frame" && IdOf("One")) into tFrame
   TestAssertIs "a frame", tFrame is not 0, pName is "GNOME Shell"
   -- (at once, but for the ones made with wlroots: there the stack that gets the keyboard meanwhile asks for
   -- it with its palettes, and whether that comes before the window or after it is up to chance)
   put Either(pName is "wlroots wm", "/get WhatHappens()/", "/") into tThen
   get OnIt(Written("hide stack 'One'" & tThen & "show stack 'One'"))
   InOrder "hidden and shown again", "Two() One() Tool" & pOwned
   get OnIt(Written("close stack 'Two'" & tThen & "go stack 'Two' in a new window" & tThen & "hide stack 'Two'" & tThen & "show stack 'Two'"))
   InOrder "closed and opened again", "One() Two() Tool(Two)"
   TestAssertIs "it got a new frame", KeysAndMouseAsked("frame" && IdOf("One")) is not tFrame, pName is "GNOME Shell"
   -- (what they said then is not asked)
   get OnIt("return WhatHappens()")

   Says "minimized by a script", "set the iconic of stack 'Two' to true", \
         "Two suspendStack, Tool iconifyStack, One resumeStack" & Either(pName is "KWin", ", Tool unIconifyStack", "")
   InOrder "what is left", "One()" & Either(pName is "KWin", " Tool(One)", "")
   Says "and back by a script", "set the iconic of stack 'Two' to false", \
         Either(pName is "KWin", "", "Tool unIconifyStack, ") & "One suspendStack, Two resumeStack"
   InOrder "all three", "One() Two() Tool(Two)"
   -- (KDE's leaves the palette with its stack)
   put Either(pName is "wlroots wm", "One() Tool() Two()", "One() Two() Tool" & Either(pName is "KWin", "(Two)", "()")) into tAll
   Says "with a backdrop", "set the backdrop to 'blue'", "Two suspendStack, Two resumeStack"
   InOrder "the backdrop is behind them all", "()" && tAll
   Says "and then without it", "set the backdrop to empty", empty
   InOrder "the order then", tAll
end Manages

-- after this is done in the other program, this is what its stacks say
private command Says pLabel, pScript, pExpected
   TestAssertIs pLabel, OnIt(Written(pScript & "/return WhatHappens('" & pExpected & "')")), pExpected
end Says

-- the windows come to be in this order
private command InOrder pLabel, pExpected
   local tOrder, tEnd
   put the milliseconds + 10000 into tEnd
   repeat
      put Order() into tOrder
      if tOrder is pExpected or the milliseconds > tEnd then
         exit repeat
      end if
      wait 50 milliseconds with messages
   end repeat
   TestAssertIs pLabel, tOrder, pExpected
end InOrder

-- a script in one line: with a slash between its lines, and ' in place of "
private function Written pScript
   replace slash with return in pScript
   replace "'" with quote in pScript
   return pScript
end Written

-- the stacks One and Two, and the palette Tool, which say what comes to them
private function StacksThatSay
   return Written("local tMessage, tScript, tStack" & \
         "/repeat for each word tMessage in 'resumeStack suspendStack iconifyStack unIconifyStack moveStack resizeStack'" & \
         "/put 'on ' & tMessage & return & 'Logs the short name of me && quote & ' & tMessage & 'X' & return & 'end ' & tMessage & return after tScript" & \
         "/end repeat" & \
         "/repeat for each word tMessage in 'resumeStack suspendStack iconifyStack unIconifyStack moveStack resizeStack'" & \
         "/replace 'quote & ' & tMessage & 'X' with quote & tMessage & quote in tScript" & \
         "/end repeat" & \
         "/repeat for each word tStack in 'One Two Tool'" & \
         "/create invisible stack tStack/set the rect of stack tStack to 100,100,300,200/set the script of stack tStack to tScript" & \
         "/if tStack is 'Tool' then/palette stack tStack/else/topLevel stack tStack/end if/show stack tStack/wait 150 milliseconds with messages" & \
         "/end repeat/close stack 'OtherProgram'")
end StacksThatSay

private function Either pIs, pThis, pThat
   if pIs then
      return pThis
   end if
   return pThat
end Either

private function IdOf pName
   return OnIt("return the windowID of stack " & Quoted(pName))
end IdOf

-- the names of the windows, as in "One() Tool(One)": the one in front last, each with that of the one it belongs to
private function Order
   local tOrder, tWindow, tNames, tName
   repeat for each word tName in "One Two Tool OtherProgram"
      put tName into tNames[IdOf(tName)]
   end repeat
   repeat for each word tWindow in KeysAndMouseAsked("order")
      put (tNames[tWindow] & item 1 of ("(" & tNames[KeysAndMouseAsked("owner" && tWindow)] & ")")) & space after tOrder
   end repeat
   return word 1 to -1 of tOrder
end Order
