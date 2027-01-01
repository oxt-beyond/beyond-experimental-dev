script "stack_Message_Box_field_id_2532"
-- Stack file: ide/Toolset/palettes/message box/revmessagebox.8.rev
-- Object: stack "Message Box" > card "Global Properties" (id 2525) > group "controls" (id 2535) > field "contents" (id 2532)
-- Made from the stack by tools/oxt/stack-scripts.sh; the stack holds
-- the script that runs, so change it there, not here.

-- The names from before go on working
alias "rev*" for "oxt*"

on oxtSetDiscreteProperty
   local tSelected, tProperty
   if the cREVFieldStyle of this card is "List" then
      put line (the hilitedLine of field "type") of field "type" into tSelected
      put line (the hilitedLine of field "contents") of field "contents" into tProperty
      do "set the" && tSelected && "to" && quote & tProperty & quote
   end if
end oxtSetDiscreteProperty

on mouseUp
   oxtSetDiscreteProperty
   pass mouseUp
end mouseUp

on arrowKey
   send "oxtSetDiscreteProperty" to me in 10 milliseconds
   pass arrowKey
end arrowKey

on closeField
   local tSelected
   put line (the hilitedLine of field "type") of field "type" into tSelected
   if the cREVFieldStyle of this card is "Editable" and tSelected is not empty
   then do "set the" && tSelected && "to field" && quote & "contents" & quote
   pass closeField
end closeField
