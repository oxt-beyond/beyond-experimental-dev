script "stack_revPreferencesGUI_button_id_1520"
-- Stack file: ide/Toolset/palettes/revpreferencesgui.rev
-- Object: stack "revPreferencesGUI" > card "UI Tweaks" (id 1512) > button "inspectorBkgnd" (id 1520)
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
   if theitem contains "Default" then
      set the label of me to "Default"
      set the backgroundColor of graphic "InspectorBkgnd Swatch" to ""
      set the cInspectorBackgroundColor of stack "revPreferences" to ""
      put "" into theItem
   end if
   if theItem contains "Other" then
      answer color
      if it is empty then -- canceled the dialog
         set the wholeMatches to true
         set the menuHistory of me to lineOffset(lastItem,me)
         pass menuPick
      end if
      put it into theItem
   end if
   set the backgroundColor of graphic "InspectorBkgnd Swatch" to theItem
   set the cInspectorBackgroundColor of stack "revPreferences" to theItem
   try
      if there is a stack "revPropertyInspector 1" then
         send "updateInspector" to stack "revPropertyInspector 1"
      end if
   end try
end menuPick

