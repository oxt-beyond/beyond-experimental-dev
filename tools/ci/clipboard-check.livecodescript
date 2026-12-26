script "OXTClipboardCheck"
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

-- Run by tools/ci/clipboard_check.py: does what $OXT_CLIPBOARD_DOES says,
-- writes about it to $OXT_CLIPBOARD_LOG and quits:
--
--   text         puts $OXT_CLIPBOARD_TEXT on the clipboard. Whether it
--                outlives the engine is what the Python script checks
--   give files   puts the files $OXT_CLIPBOARD_TEXT on it, one on each line
--   take files, take text, take html, take image, take TEXT as it is
--                writes twice what another program has put on it: the files
--                with "|" for each return, and how many bytes the text (as
--                UTF-8), the HTML, the picture or the raw form TEXT has and
--                their MD5 digest
--   lock and take text
--                the same, with the clipboard locked
--   take text before and after
--                the same, with the clipboard locked and once
--                $OXT_CLIPBOARD_GO is there, and then with it unlocked
--   take text from a command
--                puts text on the clipboard, runs a command that ends once
--                $OXT_CLIPBOARD_GO is there, and writes about the text that is
--                on the clipboard then. Then puts $OXT_CLIPBOARD_TEXT there and
--                waits until $OXT_CLIPBOARD_GO has gone

command logLine pText
   put pText & return after URL ("binfile:" & $OXT_CLIPBOARD_LOG)
end logLine

command logBytes pKind, pBytes
   local tDigest
   get binaryDecode("H*", md5Digest(pBytes), tDigest)
   logLine pKind && the number of bytes of pBytes && tDigest
end logBytes

command logTheClipboard pKind
   local tFiles
   switch pKind
      case "files"
         put the clipboardData["files"] into tFiles
         replace return with "|" in tFiles
         logLine "FILES " & textEncode(tFiles, "UTF-8")
         break
      case "text"
         logBytes "TEXT", textEncode(the clipboardData["text"], "UTF-8")
         break
      case "image"
         logBytes "IMAGE", the clipboardData["image"]
         break
      case "html"
         logBytes "HTML", the clipboardData["html"]
         break
      case "raw"
         logBytes "RAW", the rawClipboardData["TEXT"]
         break
   end switch
end logTheClipboard

on startup
   logLine "INFO platform=" & the platform & " version=" & the version & " processor=" & the processor
   try
      switch $OXT_CLIPBOARD_DOES
         case "give files"
            set the clipboardData["files"] to $OXT_CLIPBOARD_TEXT
            break
         case "take files"
         case "take text"
         case "take html"
         case "take image"
            logTheClipboard word 2 of $OXT_CLIPBOARD_DOES
            logTheClipboard word 2 of $OXT_CLIPBOARD_DOES
            break
         case "take TEXT as it is"
            lock the clipboard
            logTheClipboard "raw"
            logTheClipboard "raw"
            unlock the clipboard
            break
         case "lock and take text"
            lock the clipboard
            logTheClipboard "text"
            logTheClipboard "text"
            unlock the clipboard
            break
         case "take text before and after"
            lock the clipboard
            logLine "LOCKED"
            repeat until there is a file $OXT_CLIPBOARD_GO
               wait 20 milliseconds with messages
            end repeat
            logTheClipboard "text"
            unlock the clipboard
            logTheClipboard "text"
            break
         case "take text from a command"
            set the clipboardData["text"] to "this script's own text"
            logLine "WAITING"
            get shell("while ! test -e '" & $OXT_CLIPBOARD_GO & "'; do sleep 0.02; done")
            logTheClipboard "text"
            set the clipboardData["text"] to $OXT_CLIPBOARD_TEXT
            wait 200 milliseconds with messages
            logLine "WAITING AGAIN"
            repeat while there is a file $OXT_CLIPBOARD_GO
               wait 20 milliseconds with messages
            end repeat
            break
         default
            set the clipboardData["text"] to $OXT_CLIPBOARD_TEXT
            -- Read it back: the engine's own view of the clipboard
            logLine "SET " & (the clipboardData["text"] is $OXT_CLIPBOARD_TEXT)
            if $OXT_CLIPBOARD_GO is not empty then
               logLine "WAITING"
               repeat until there is a file $OXT_CLIPBOARD_GO
                  wait 20 milliseconds with messages
               end repeat
            end if
      end switch
   catch tError
      logLine "ERROR " & tError
   end try
   logLine "QUIT " & the milliseconds
   quit
end startup
