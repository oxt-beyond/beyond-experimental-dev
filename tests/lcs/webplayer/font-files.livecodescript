script "TestWebPlayerFontFiles"
-- OXT-Beyond: the font files of the games in tools/web-player/stacks that
-- have a font of their own, on a desktop engine.
--
-- Such a game keeps its font in a custom property, and writes it to a file
-- in the temporary folder for "start using font file". Every copy of the
-- game has the same file, and on Linux an engine reads a font from its file
-- while it draws: a copy that started as another one ran wrote the file
-- again, and that could end the other one with a bus error. So each game
-- has a function for the file (ebFontFile and the like): it leaves a file
-- that has the font as it is, and gives a new one its name once it is whole.

local sFile

on TestTeardown
   if sFile is not empty and there is a file sFile then
      delete file sFile
   end if
end TestTeardown

on TestEmberBricksWritesItsFontOnce
   testFontFile "Ember Bricks", "ebFontFile", "cFontRegular"
end TestEmberBricksWritesItsFontOnce

on TestNovaRescueWritesItsFontOnce
   testFontFile "Nova Rescue", "nrFontFile", "cFont"
end TestNovaRescueWritesItsFontOnce

on TestPuzzleAlmanacWritesItsFontOnce
   testFontFile "Puzzle Almanac", "paFontFile", "cFontRegular"
end TestPuzzleAlmanacWritesItsFontOnce

on TestWobbleFortsWritesItsFontOnce
   testFontFile "Wobble Forts", "wfFontFile", "cFont"
end TestWobbleFortsWritesItsFontOnce

-- The game's stack is asked without opening it, for a file of a name that
-- no other test has
private command testFontFile pGame, pFunction, pProperty
   local tStack, tName, tFont, tWritten
   put TestGetEngineRepositoryPath() & "/tools/web-player/stacks/" & pGame & ".oxtstack" into tStack
   put "font-file-test-" & pFunction & "-" & the processID & ".ttf" into tName
   put specialFolderPath("temporary") & slash & tName into sFile
   put the pProperty of stack tStack into tFont
   TestAssert "the game has a font", the number of bytes of tFont > 10000

   dispatch function pFunction to stack tStack with tName, tFont
   TestAssert "the game says where the file is", the result is sFile
   TestAssert "the file has the font", url ("binfile:" & sFile) is tFont

   put writtenAt(tName) into tWritten
   -- (the time of a file is in seconds)
   wait 1100 milliseconds
   dispatch function pFunction to stack tStack with tName, tFont
   TestAssert "a file that has the font is found again", the result is sFile
   TestAssert "and left as it is", tWritten is a number and writtenAt(tName) is tWritten

   put "not the font" into url ("binfile:" & sFile)
   dispatch function pFunction to stack tStack with tName, tFont
   TestAssert "a file that has something else gets the font", url ("binfile:" & sFile) is tFont
   TestAssert "nothing is left beside the file", the number of lines of filesOf(tName) is 1
end testFontFile

-- The lines of "the detailed files" for the file and what is called like it
private function filesOf pName
   local tFiles
   put files(specialFolderPath("temporary"), "detailed") into tFiles
   filter tFiles with urlEncode(pName) & "*"
   return tFiles
end filesOf

private function writtenAt pName
   return item 5 of filesOf(pName)
end writtenAt
