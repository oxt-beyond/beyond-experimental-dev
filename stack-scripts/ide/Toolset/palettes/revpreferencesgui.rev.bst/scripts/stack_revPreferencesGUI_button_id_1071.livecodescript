script "stack_revPreferencesGUI_button_id_1071"
-- Stack file: ide/Toolset/palettes/revpreferencesgui.rev
-- Object: stack "revPreferencesGUI" > card "Appearance" (id 1008) > group "Appearance" (id 1062) > button "backdrop color" (id 1071)
-- Made from the stack by tools/oxt/stack-scripts.sh; the stack holds
-- the script that runs, so change it there, not here.

local lastItem

on mouseDown
  oxtRetainLabel
end mouseDown

on returnKey
  oxtRetainLabel
  pass returnKey
end returnKey

on enterKey
  oxtRetainLabel
  pass enterKey
end enterKey

-- The names from before go on working
alias "rev*" for "oxt*"

on oxtRetainLabel
  put the label of me into lastItem
end oxtRetainLabel

on menuPick theItem
  if theItem is empty then
    set the label of me to lastItem
    exit menuPick
  end if
  if theItem contains"Other" then
    answer color
    if it is empty then -- canceled the dialog
      set the wholeMatches to true
      set the menuHistory of me to lineOffset(lastItem,me)
      pass menuPick
    end if
    put it into theItem
  end if
  set the backgroundColor of graphic "Backdrop Swatch" to theItem
  if the backdrop is not "none" then set the backdrop to theItem
  set the cBackDropColor of stack "revPreferences" to theItem
  set the cBackDrop of stack "revPreferences" to theItem
end menuPick
