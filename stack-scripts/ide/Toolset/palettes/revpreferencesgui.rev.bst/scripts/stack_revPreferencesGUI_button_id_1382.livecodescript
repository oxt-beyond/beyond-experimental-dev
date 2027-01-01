script "stack_revPreferencesGUI_button_id_1382"
-- Stack file: ide/Toolset/palettes/revpreferencesgui.rev
-- Object: stack "revPreferencesGUI" > card "Dictionary" (id 1390) > button "inExtBrowser" (id 1382)
-- Made from the stack by tools/oxt/stack-scripts.sh; the stack holds
-- the script that runs, so change it there, not here.

on mouseUp
  set the cDictionaryDisplayMethod of stack "revPreferences" to the hilite of me
  oxtUpdateAB
end mouseUp
