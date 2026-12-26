script "SecondSave"
-- Reads a stack, saves it, reads that and saves it again, and once more, in each format

on startup
   local tFile, tFolder, tFormat, tTime, tLast, tNext, tName, tError
   set the lockMessages to true
   put $OXT_FILE into tFile
   put $OXT_FOLDER into tFolder
   start using stack $OXT_COMPAT_DUMPER
   repeat for each item tFormat in $OXT_FORMATS
      put tFile into tLast
      repeat with tTime = 1 to 4
         put tFolder & "/" & tFormat & "-" & tTime & ".livecode" into tNext
         try
            put the short name of stack tLast into tName
            if tTime > 1 then
               put textEncode(ideStackDump(tName), "UTF-8") into URL ("binfile:" & tFolder & "/" & tFormat & "-" & (tTime - 1) & ".txt")
            end if
            if tTime is 4 then
               delete stack tName
               exit repeat
            end if
            if tFormat is "default" then
               save stack tName as tNext
            else
               save stack tName as tNext with format tFormat
            end if
            if the result is not empty then
               write "SAID" && tFormat && tTime && line 1 of the result & return to stdout
               exit repeat
            end if
            delete stack tName
         catch tError
            write "SAID" && tFormat && tTime && line 1 of tError & return to stdout
            exit repeat
         end try
         put tNext into tLast
      end repeat
   end repeat
   write "DONE" & return to stdout
   quit 0
end startup
