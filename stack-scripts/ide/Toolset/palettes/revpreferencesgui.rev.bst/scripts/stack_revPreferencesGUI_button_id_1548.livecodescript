script "stack_revPreferencesGUI_button_id_1548"
-- Stack file: ide/Toolset/palettes/revpreferencesgui.rev
-- Object: stack "revPreferencesGUI" > card "Appearance" (id 1008) > group "Appearance" (id 1062) > button "lookAccent" (id 1548)
-- Made from the stack by tools/oxt/stack-scripts.sh; the stack holds
-- the script that runs, so change it there, not here.

-- OXT-Beyond: the colour of Home, Learn and the windows in their look
on menuPick pItemName
   oxtIDESetLookAccent pItemName
end menuPick
