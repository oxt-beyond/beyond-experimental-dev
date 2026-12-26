script "CoreFieldFontFileUnload"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT
ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

/*
"stop using font file" leaves the path it was given as it was. The engine
kept each loaded font's path as a string value and, as it unloaded the
font, freed that string's memory instead of releasing it (MCFontUnload,
engine/src/font.cpp; inherited from LiveCode). On a Mac the path resolved
from an absolute one is the script's own string, so the variable went on
holding freed memory. The test loads and unloads a font file many times
through one variable and uses the variable after each, as a stack that
switches fonts does; under a memory checker the old engine fails here.
*/

on TestFontFileLoadUnloadKeepsThePath
   local tFile, tCopy, tInUse, tBroken, tChar
   put TestGetEngineRepositoryPath() & "/engine/rsrc/emscripten-desktop-fonts/Arimo-Regular.ttf" into tFile
   -- an Android app has no copy of the repository's files
   if there is not a file tFile then
      TestSkip "load and unload a font file", "no font file here:" && tFile
      exit TestFontFileLoadUnloadKeepsThePath
   end if
   -- (with -ui the engine loads no fonts on Linux)
   if the platform is "Linux" then TestSkipIfNot "ui"
   -- a copy of the path made apart from tFile, to compare it with
   put empty into tCopy
   repeat for each char tChar in tFile
      put tChar after tCopy
   end repeat

   start using font file tFile
   if the result is not empty then
      TestSkip "load and unload a font file", "this engine loads no font file here:" && the result
      exit TestFontFileLoadUnloadKeepsThePath
   end if
   stop using font file tFile
   TestAssert "the first unload", the result is empty

   put false into tBroken
   repeat 50 times
      start using font file tFile
      if the result is not empty then put true into tBroken
      put the fontFilesInUse into tInUse
      stop using font file tFile
      if the result is not empty then put true into tBroken
      -- strings made between the two, which freed memory would be reused for
      put tFile & "-" & the milliseconds into tInUse
      if tFile is not tCopy then put true into tBroken
   end repeat
   TestAssert "every load and unload succeeded", not tBroken
   TestAssert "the path is as it was", tFile is tCopy
   TestAssert "the path's length is as it was", the length of tFile is the length of tCopy
   TestAssert "no font file left in use", tCopy is not among the lines of the fontFilesInUse
end TestFontFileLoadUnloadKeepsThePath
