script "stack_revPreferencesGUI_button_id_1450"
-- Stack file: ide/Toolset/palettes/revpreferencesgui.rev
-- Object: stack "revPreferencesGUI" > card "Troubleshooting" (id 1439) > group (id 1447) > button "InspectorTopLevel" (id 1450)
-- Made from the stack by tools/oxt/stack-scripts.sh; the stack holds
-- the script that runs, so change it there, not here.

on mouseUp
   set the cInspectorTopLevel of stack "revPreferences" to the hilite of me
   oxtUpdateAB
end mouseUp
