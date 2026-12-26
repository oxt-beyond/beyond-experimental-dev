script "oxt_start_look"
-- Says when it has started, waits for a file, asks for the printer, and waits for another
-- file (temporary, for start.py)
on startup
   put the milliseconds into URL ("file:" & $OXT_LOOK_OUT & "/started.txt")
   wait until there is a file ($OXT_LOOK_OUT & "/go on") with messages
   put the milliseconds into line 1 of tAsked
   put the printerName into line 3 of tAsked
   put the milliseconds into line 2 of tAsked
   put textEncode(tAsked, "UTF-8") into URL ("binfile:" & $OXT_LOOK_OUT & "/asked.txt")
   wait until there is a file ($OXT_LOOK_OUT & "/end") with messages
   quit
end startup
