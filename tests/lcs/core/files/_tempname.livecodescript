script "_tempName"
/*
Run by files.livecodescript and disk-and-temp.livecodescript in an engine of
its own, with -ui. It writes the tempName to stdout, or, in UTF-8, to the file
that its argument names (one that ends in ".txt").
*/
on startup
   local tFile
   repeat for each element tFile in the commandArguments
      if tFile ends with ".txt" then
         put textEncode(the tempName, "UTF-8") into url ("binfile:" & tFile)
         quit 0
      end if
   end repeat
   write the tempName to stdout
   quit 0
end startup
