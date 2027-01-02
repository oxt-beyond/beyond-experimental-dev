script "CoreInterfaceRealPlayers"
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
Players on Linux, whose movie is nothing that can be played: their controller, which a mouse clicks
here, and their properties.
*/

local sLibrary

on TestSetup
   local tProblem
   TestSkipIfNot "ui"
   TestSkipIfNot "platform", "Linux"
   put the effective filename of me into sLibrary
   set the itemDelimiter to slash
   put "_keys-and-mouse.livecodescript" into item -1 of sLibrary
   start using stack sLibrary
   put KeysAndMouseStart() into tProblem
   if tProblem is not empty then
      throw "there is no mouse:" && tProblem
   end if
   create stack "RealPlayers"
   set the defaultStack to "RealPlayers"
   set the rect of stack "RealPlayers" to 100,100,700,600
   wait 50 milliseconds with messages
   KeysAndMouse "move 110 110; focus" && the windowId of stack "RealPlayers"
   get WhatWasSaid()
end TestSetup

on TestTeardown
   if there is a stack sLibrary then
      KeysAndMouseStop
   end if
   choose browse tool
   if there is a stack "RealPlayers" then
      delete stack "RealPlayers"
   end if
   if there is a stack sLibrary then
      stop using stack sLibrary
      delete stack sLibrary
   end if
end TestTeardown

private command UseMouse pWhat
   KeysAndMouse pWhat
   TestAssertIs "done:" && pWhat, the result, empty
   set the defaultStack to "RealPlayers"
end UseMouse


-- the mouse goes to a place of the card
private function Over pLoc
   return "move" && PlaceOnTheScreen(pLoc)
end Over

-- This many things that were said: the program that plays takes its time to begin and to end
private function Said pCount
   local tEnd, tNext, tSaid
   put the milliseconds + 10000 into tEnd
   repeat
      put WhatWasSaid() into tNext
      if tNext is not empty then
         put ", " & tNext after tSaid
      end if
      if the number of items of tSaid > pCount or the milliseconds > tEnd then
         return char 3 to -1 of tSaid
      end if
      wait 10 milliseconds with messages
   end repeat
end Said

-- The colors of these places of the card on the screen
private function ColorsAt pPlaces
   local tPlace, tData, tColors
   wait 50 milliseconds with messages
   repeat for each word tPlace in pPlaces
      import snapshot from rect (globalLoc(tPlace), globalLoc((item 1 of tPlace + 1) & comma & (item 2 of tPlace + 1)))
      put the imageData of the last image into tData
      delete the last image
      put byteToNum(byte 2 of tData) & comma & byteToNum(byte 3 of tData) & comma & byteToNum(byte 4 of tData) & space after tColors
   end repeat
   return word 1 to -1 of tColors
end ColorsAt

-- Linux plays movies with mplayer, or GStreamer, which may not be there. So this is a file that
-- neither plays: it ends as soon as it begins
on TestPlayersOfNothing
   local tFolder, tBefore
   set the defaultStack to "RealPlayers"
   put TestMakeFolder() into tFolder
   put "no movie" into URL ("binfile:" & tFolder & "/a.avi")
   put $OXT_PLAYER_BACKEND into tBefore
   put "mplayer" into $OXT_PLAYER_BACKEND
   create player "movie"
   set the rect of player "movie" to 20,20,340,260
   set the showController of player "movie" to true
   set the script of player "movie" to ScriptThatSays("playStarted,playStopped,playPaused,currentTimeChanged,mouseDown,mouseUp")
   set the filename of player "movie" to tFolder & "/a.avi"
   TestAssertIs "looked at", Said(1), "playStopped movie"
   TestAssertIs "what it is", the filename of player "movie", tFolder & "/a.avi"
   TestAssertIs "how long it is", the duration of player "movie" && the timeScale of player "movie" && the currentTime of player "movie", "0 1000 0"
   TestAssertIs "how it is", the paused of player "movie" && the playRate of player "movie" && the playLoudness of player "movie" && the looping of player "movie", "true 1 100 false"
   -- its bar, the button, the place where it is, and the way to the end
   TestAssertIs "what its controller looks like", ColorsAt("25,245 34,245 53,245 200,245 200,252"), "34,34,34 255,255,255 255,255,255 0,0,0 34,34,34"
   set the backgroundColor of player "movie" to "200,0,0"
   TestAssertIs "with a color of its own", ColorsAt("25,245 34,245 53,245 200,245 200,252"), "34,34,34 200,0,0 200,0,0 0,0,0 34,34,34"
   start player "movie"
   TestAssertIs "started", Said(1), "playStopped movie"
   -- the controller is at its lower edge: a button, and the place where it is
   UseMouse Over("28,252") & "; down 1"
   TestAssertIs "its button is clicked", Said(2), "mouseDown 1 movie, playStopped movie"
   UseMouse "up 1"
   TestAssertIs "and let go", Said(1), "mouseUp 1 movie"
   UseMouse Over("200,252") & "; down 1"
   TestAssertIs "its bar is clicked", Said(2), "mouseDown 1 movie, playStopped movie"
   UseMouse Over("240,252")
   TestAssertIs "the place is dragged", Said(1), "playStopped movie"
   UseMouse "up 1"
   TestAssertIs "and let go again", Said(2), "currentTimeChanged 0 movie, mouseUp 1 movie"
   UseMouse Over("200,100") & "; down 1; up 1"
   TestAssertIs "the movie itself is clicked", Said(2), "mouseDown 1 movie, mouseUp 1 movie"
   set the currentTime of player "movie" to 100
   set the playLoudness of player "movie" to 50
   set the looping of player "movie" to true
   set the playRate of player "movie" to 2
   set the startTime of player "movie" to 10
   set the endTime of player "movie" to 20
   set the playSelection of player "movie" to true
   TestAssertIs "other properties", the currentTime of player "movie" && the playLoudness of player "movie" && the looping of player "movie" && the playRate of player "movie" && \
         the startTime of player "movie" && the endTime of player "movie" && the playSelection of player "movie", "0 50 true 2 0 0 true"
   play step forward player "movie"
   play step back player "movie"
   play pause player "movie"
   play resume player "movie"
   set the rect of player "movie" to 20,20,240,160
   play stop player "movie"
   TestAssertIs "and what it says of all that", Said(1), "playStopped movie"
   set the showController of player "movie" to false
   set the visible of player "movie" to false
   set the visible of player "movie" to true
   TestAssertIs "its parts", the formattedWidth of player "movie" && the formattedHeight of player "movie" && the mediaTypes of player "movie" && the trackCount of player "movie", "0 0  0"
   set the filename of player "movie" to empty
   TestAssertIs "and no movie", the filename of player "movie" & ":" && the duration of player "movie", ": 0"
   delete player "movie"
   put tBefore into $OXT_PLAYER_BACKEND
   TestRemoveFolder tFolder
end TestPlayersOfNothing
