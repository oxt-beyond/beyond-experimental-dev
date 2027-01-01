script "stack_revPreferencesGUI_button_id_1550"
-- Stack file: ide/Toolset/palettes/revpreferencesgui.rev
-- Object: stack "revPreferencesGUI" > card "Appearance" (id 1008) > group "Appearance" (id 1062) > button "dialogTextSize" (id 1550)
-- Made from the stack by tools/oxt/stack-scripts.sh; the stack holds
-- the script that runs, so change it there, not here.

-- OXT-Beyond: the text size of the Answer and Ask dialogs
on menuPick pItemName
   oxtIDESetDialogTextSize pItemName
end menuPick
