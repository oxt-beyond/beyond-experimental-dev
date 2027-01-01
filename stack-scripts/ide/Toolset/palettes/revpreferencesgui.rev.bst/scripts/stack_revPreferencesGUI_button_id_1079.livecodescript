script "stack_revPreferencesGUI_button_id_1079"
-- Stack file: ide/Toolset/palettes/revpreferencesgui.rev
-- Object: stack "revPreferencesGUI" > card "Appearance" (id 1008) > group "Appearance" (id 1062) > button "hypertext color" (id 1079)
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
  global gRevHelpHiliteColor
  if theItem is empty then
    set the label of me to lastItem
    exit menuPick
  end if  
  if theItem contains "Other" then
    answer color
    if it is empty then
      set the wholeMatches to true
      set the menuHistory of me to lineOffset(lastItem,me)
      pass menuPick
    end if
    put it into theItem
  end if
  put spacesRemoved(theItem) into gRevHelpHiliteColor
  set the backgroundColor of graphic "Help Hilite Swatch" of card "Appearance" to gRevHelpHiliteColor
  set the cREVHelpHiliteColor of stack "revPreferences" to gRevHelpHiliteColor
end menuPick

function spacesRemoved theString
  local returnedString
  put empty into returnedString
  repeat for each word thisWord in theString
    put thisWord after returnedString
  end repeat
  return returnedString
end spacesRemoved
