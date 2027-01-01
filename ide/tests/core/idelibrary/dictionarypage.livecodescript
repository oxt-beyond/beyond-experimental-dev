script "CoreIDELibraryDictionaryPage"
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

-- OXT-Beyond: the pages of the Dictionary window (its APIs and its Guides)
-- are kept with the preferences, and name their style sheets and scripts by
-- their full paths. A page that an IDE in another folder made is made anew:
-- it stayed white after the IDE was moved, or a newer version was put in
-- another folder.

local sPages, sStyles

on TestSetup
   put revIDESpecialFolderPath("documentation") & "/html_viewer/css/" into sStyles
   repeat for each item tWhich in "api,guide"
      get revIDEGetDictionaryUrl(tWhich)
      if there is a file it then put url ("binfile:" & it) into sPages[tWhich]
   end repeat
end TestSetup

on TestTeardown
   repeat for each item tWhich in "api,guide"
      get revIDEGetDictionaryUrl(tWhich)
      if sPages[tWhich] is empty then
         delete file it
      else
         put sPages[tWhich] into url ("binfile:" & it)
      end if
   end repeat
end TestTeardown

private command __Try pWhich
   local tFile, tPage
   put revIDEGetDictionaryUrl(pWhich) into tFile
   
   delete file tFile
   revIDEEnsureDictionaryUrl pWhich
   put url ("binfile:" & tFile) into tPage
   TestAssert "a page that is not there is made:" && pWhich, (quote & sStyles & "bootstrap.min.css") is in tPage
   
   -- as a version in another folder made it, a moment ago
   replace sStyles with "/another folder/html_viewer/css/" in tPage
   put tPage into url ("binfile:" & tFile)
   revIDEEnsureDictionaryUrl pWhich
   put url ("binfile:" & tFile) into tPage
   TestAssert "one of another folder is made anew:" && pWhich, \
         (quote & sStyles & "bootstrap.min.css") is in tPage and "/another folder/" is not in tPage
   
   -- OXT-Beyond Experimental: as an earlier version in this same folder made
   -- it, without the sheet that has the colour chosen for the IDE
   filter lines of tPage without "*/oxt-accent.css*"
   put tPage into url ("binfile:" & tFile)
   revIDEEnsureDictionaryUrl pWhich
   put url ("binfile:" & tFile) into tPage
   TestAssert "one of an earlier version is made anew:" && pWhich, \
         (quote & sStyles & "oxt-accent.css" & quote) is in tPage and (quote & sStyles & "bootstrap.min.css") is in tPage
   
   -- (the page of the APIs may have been made to open on a word)
   put "<!-- kept -->" after tPage
   put tPage into url ("binfile:" & tFile)
   revIDEEnsureDictionaryUrl pWhich
   TestAssert "one of this folder is kept:" && pWhich, url ("binfile:" & tFile) is tPage
end __Try

on TestGuides
   __Try "guide"
end TestGuides

on TestAPIs
   __Try "api"
end TestAPIs
