script "oxt_linux_print_check"
-- Copyright (C) 2026 OXT-Beyond contributors.
--
-- This file is part of OXT-Beyond.
--
-- OXT-Beyond is free software; you can redistribute it and/or modify it under
-- the terms of the GNU General Public License v3 as published by the Free
-- Software Foundation.
--
-- OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
-- WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
-- FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
-- details.
--
-- You should have received a copy of the GNU General Public License
-- along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.

-- The stack of tools/ci/linux_print_check.py: it opens GTK's two print dialogs,
-- each three times: to leave it as it is, to change something, and to cancel. It
-- writes to $OXT_LINUX_PRINT_CHECK_LOG, a line each:
--
--   DIALOG title                 one opens now
--   ANSWER [result] setting|...  what came of it
--   PRINTED [result] path        four cards, a page each, were printed after the first
--   READY                        that were all of them

on startup
   local i
   insert the script of me into back
   create stack "Pages"
   set the rect of stack "Pages" to 60, 60, 260, 160
   set the defaultStack to "Pages"
   repeat with i = 1 to 4
      if i > 1 then create card
      create field "Words"
      set the text of field "Words" to "Page" && i
   end repeat
   go card 1 of stack "Pages"
   send "openDialogs" to me in 500 milliseconds
end startup

on openDialogs
   local i, j, tResult, tFile
   -- (the one printer that every computer has, and none is chosen without it)
   set the printerName to "Print to File"
   set the printRanges to "2-3"
   set the printCopies to 2
   repeat with i = 1 to 3
      logLine "DIALOG Printer setup"
      answer printer
      logLine "ANSWER [" & the result & "]" && the printRanges & "|" & the printCopies & "|" & the printerOutput
      if i is 1 then
         open printing
         repeat with j = 1 to 4
            if j > 1 then print break
            print card j of stack "Pages"
         end repeat
         close printing
         put the result into tResult
         put char 6 to -1 of the printerOutput into tFile
         -- (the dialog asks before it takes the name of a file that is there)
         rename tFile to tFile & ".printed"
         logLine "PRINTED [" & tResult & "]" && tFile & ".printed"
      end if
   end repeat

   set the printPaperSize to 595, 842
   set the printPaperOrientation to "landscape"
   repeat with i = 1 to 3
      logLine "DIALOG Page setup dialog"
      answer page setup
      logLine "ANSWER [" & the result & "]" && the printPaperSize & "|" & the printPaperOrientation
   end repeat
   logLine "READY"
end openDialogs

private command logLine pLine
   open file $OXT_LINUX_PRINT_CHECK_LOG for "UTF-8" append
   write pLine & linefeed to file $OXT_LINUX_PRINT_CHECK_LOG
   close file $OXT_LINUX_PRINT_CHECK_LOG
end logLine
