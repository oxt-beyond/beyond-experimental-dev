script "stack_allguides_card_id_1620"
-- Stack file: ide/Toolset/palettes/userguides/allguides.oxtstack
-- Object: stack "allguides" > card "Release Notes" (id 1620)
-- Made from the stack by tools/oxt/stack-scripts.sh; the stack holds
-- the script that runs, so change it there, not here.

on opencard
   local tCloseMe
   put the short name of this stack into tCloseMe
   oxtIDEShowReleaseNotes
   close stack tCloseMe
end opencard
