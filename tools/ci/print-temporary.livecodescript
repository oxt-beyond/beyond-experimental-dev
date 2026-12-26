script "PrintTemporary"
-- For one run only: a card without colours of its own, printed to a PDF.
-- $OXT_OUT is the path of what it writes, without its ending
private command say pText
   put pText & return after URL ("binfile:" & $OXT_OUT & ".txt")
end say

private command make pKind, pName, pRect
   if pKind is "field" then
      create field pName
   else if pKind is "scrollbar" then
      create scrollbar pName
   else
      create button pName
   end if
   set the rect of it to pRect
end make

on startup
   -- (a Mac takes its appearance after the startup message)
   send "printIt" to me in 1 second
end startup

on printIt
   local tName
   try
      create stack "Plain"
      set the defaultStack to "Plain"
      set the rect of stack "Plain" to 40,80,440,480

      make "field", "Words", "20,20,190,50"
      set the text of field "Words" to "A field with words"
      make "field", "Label", "20,56,190,78"
      set the opaque of field "Label" to false
      set the showBorder of field "Label" to false
      set the text of field "Label" to "A label on the card"
      make "field", "List", "20,84,190,144"
      set the text of field "List" to "One" & return & "Two" & return & "Three"
      set the listBehavior of field "List" to true
      set the hilitedLine of field "List" to 2
      make "field", "White", "20,150,190,176"
      set the backgroundColor of field "White" to "white"
      set the text of field "White" to "White of its own"
      make "field", "Off", "20,182,190,208"
      set the text of field "Off" to "A field, disabled"
      disable field "Off"

      make "button", "Push", "210,20,380,44"
      make "button", "Dim", "210,50,380,74"
      disable button "Dim"
      make "button", "Check", "210,80,290,104"
      set the style of button "Check" to "checkbox"
      set the hilite of button "Check" to true
      make "button", "Radio", "300,80,380,104"
      set the style of button "Radio" to "radiobutton"
      set the hilite of button "Radio" to true
      make "button", "Option", "210,110,380,134"
      set the style of button "Option" to "menu"
      set the menuMode of button "Option" to "option"
      set the text of button "Option" to "One" & return & "Two"
      make "button", "Combo", "210,140,380,164"
      set the style of button "Combo" to "menu"
      set the menuMode of button "Combo" to "comboBox"
      set the text of button "Combo" to "One" & return & "Two"
      make "button", "Down", "210,170,380,194"
      set the style of button "Down" to "menu"
      set the menuMode of button "Down" to "pulldown"
      set the text of button "Down" to "One" & return & "Two"
      make "button", "Square", "210,200,380,224"
      set the style of button "Square" to "rectangle"
      make "button", "Bare", "210,230,380,254"
      set the style of button "Bare" to "transparent"

      make "scrollbar", "Bar", "20,220,190,236"
      make "scrollbar", "Slide", "20,244,190,268"
      set the style of scrollbar "Slide" to "scale"
      set the thumbPosition of scrollbar "Slide" to 30000
      make "scrollbar", "Progress", "20,274,190,294"
      set the style of scrollbar "Progress" to "progress"
      set the thumbPosition of scrollbar "Progress" to 30000

      make "button", "Tabs", "20,304,380,380"
      set the style of button "Tabs" to "menu"
      set the menuMode of button "Tabs" to "tabbed"
      set the text of button "Tabs" to "First" & return & "Second" & return & "Third"

      go stack "Plain"
      wait 500 milliseconds with messages
      say "TEXT" && the version && the platform && the systemVersion && "appearance" && the systemAppearance
      say "TEXT card" && the effective backgroundColor of card 1 of stack "Plain"
      repeat for each item tName in "Words,Label,List,White"
         say "TEXT field" && tName && "back" && the effective backgroundColor of field tName && "fore" && the effective foregroundColor of field tName
      end repeat
      repeat for each item tName in "Push,Check,Option,Combo,Tabs"
         say "TEXT button" && tName && "back" && the effective backgroundColor of button tName && "fore" && the effective foregroundColor of button tName
      end repeat
      export snapshot from card 1 of stack "Plain" to file ($OXT_OUT & ".png") as PNG
      open printing to pdf ($OXT_OUT & ".pdf")
      if the result is not empty then say "TEXT open printing:" && the result
      print card 1 of stack "Plain" into 40,40,440,440
      close printing
      if the result is not empty then say "TEXT close printing:" && the result
      say "DONE"
   catch tError
      replace return with " | " in tError
      say "ERROR" && tError
   end try
   quit
end printIt
