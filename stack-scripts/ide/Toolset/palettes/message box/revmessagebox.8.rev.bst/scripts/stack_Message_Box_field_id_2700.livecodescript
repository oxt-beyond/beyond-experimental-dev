script "stack_Message_Box_field_id_2700"
-- Stack file: ide/Toolset/palettes/message box/revmessagebox.8.rev
-- Object: stack "Message Box" > card "Global Variables" (id 2526) > group "controls" (id 2704) > field "filter" (id 2700)
-- Made from the stack by tools/oxt/stack-scripts.sh; the stack holds
-- the script that runs, so change it there, not here.

-- The names from before go on working
alias "rev*" for "oxt*"

command oxtFilter
   local tText
   local tSelectedLine, tTect
   put line (the hilitedLine of field "type") of field "type" into tSelectedLine
   put the cREVFullText of field "type" into tText
   filter tText with ("*" & the text of me & "*")
   put tText into field "type"
   set the wholeMatches to true
   set the hilitedLine of field "type" to lineOffset(tSelectedLine,tText)
   send "oxtDisplayGlobals" to field "type"
end oxtFilter

on rawKeyUp
   oxtFilter
   pass rawKeyUp
end rawKeyUp
