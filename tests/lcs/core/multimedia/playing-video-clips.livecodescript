script "CoreMultimediaPlayingVideoClips"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

-- "play videoClip": of a file, of a clip in the stack and of an address, and what it says
-- to "pause", "step", "resume" and "stop" of one that plays and one that does not. What is
-- played is no film, so nothing is seen: a player is made for it all the same, and "the
-- movie" names it until the program has time to see that there is nothing to show.

local sFile

on TestSetup
   TestSkipIfNot "ui"
   -- (elsewhere the system's own player says what it thinks of such a file)
   TestSkipIfNot "platform", "Linux"
   put the tempName & ".mov" into sFile
   put "no film" into url ("binfile:" & sFile)
end TestSetup

on TestTeardown
   if there is a stack "Films" then delete stack "Films"
   if sFile is not empty and there is a file sFile then delete file sFile
end TestTeardown

private command _Start
   create stack "Films"
   set the defaultStack to "Films"
   set the rect of stack "Films" to 100, 100, 500, 400
   TestAssertIs "nothing plays", the movie, "done"
end _Start

on TestAFile
   _Start
   play videoClip sFile
   TestAssertIs "play", the result, empty
   TestAssertIs "the movie", the movie, "player" && quote & sFile & quote
   TestAssertIs "its player is none of the card's", the number of players, 0
   play pause videoClip sFile
   TestAssertIs "pause", the result, empty
   play resume videoClip sFile
   TestAssertIs "resume", the result, empty
   play step forward videoClip sFile
   TestAssertIs "step forward", the result, empty
   play step back videoClip sFile
   TestAssertIs "step back", the result, empty
   TestAssertIs "it is still there", the movie, "player" && quote & sFile & quote
   play stop videoClip sFile
   TestAssertIs "stop", the result, empty
   TestAssertIs "after that", the movie, "done"
   play stop videoClip sFile
   TestAssertIs "stop of what does not play", the result, "videoClip is not playing"
   play pause videoClip sFile
   TestAssertIs "pause of what does not play", the result, "videoClip is not playing"
end TestAFile

-- Without a name it is the one that was played last
on TestTheLastOne
   _Start
   play videoClip sFile at 50, 60
   play step forward videoClip
   TestAssertIs "step forward", the result, empty
   play step back videoClip
   TestAssertIs "step back", the result, empty
   TestAssertIs "it is still there", the movie, "player" && quote & sFile & quote
   play stop videoClip
   TestAssertIs "stop", the movie, "done"
   prepare videoClip sFile at 50, 60
   TestAssertIs "prepare", the movie, "player" && quote & sFile & quote
   play stop videoClip
   TestAssertIs "stop of a prepared one", the movie, "done"
end TestTheLastOne

on TestAClipOfTheStack
   local tName
   _Start
   import videoClip from file sFile
   TestAssertIs "import", the result, empty
   TestAssertIs "the clip is the stack's", the number of videoClips of this stack, 1
   put the short name of videoClip 1 into tName
   play videoClip tName
   TestAssertIs "play", the movie, "player" && quote & tName & quote
   play stop videoClip tName
   TestAssertIs "stop", the movie, "done"
   TestAssertIs "the clip is still there", the number of videoClips of this stack, 1
end TestAClipOfTheStack

on TestAnAddress
   local tError
   _Start
   play videoClip url ("binfile:" & sFile) at 10, 10
   TestAssertIs "play", the movie, "player" && quote & "binfile:" & sFile & quote
   play videoClip "/none/there.mov"
   TestAssertIs "what is not there", the result, "no data in videoClip"
   try
      play videoClip sFile at 1 / 0
   catch tError
   end try
   TestAssertIs "a place that is none", tError is empty, false
end TestAnAddress
