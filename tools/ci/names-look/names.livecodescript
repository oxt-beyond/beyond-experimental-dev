script "SubstackLook"
-- The names of a Mac's buttons and menus in main stacks with a colour of
-- their own: on the stack itself, on a light and on a dark panel and in a
-- light group
local sLog, sOut
constant kKinds = "Push,Bevelled,Option,Pulldown,No border,Off push,Off option,Off pulldown,Label,Check"

on startup
   send "lookRun" to me in 500 milliseconds
end startup

on openStack
   if the short name of the target is not "SubstackLook" then pass openStack
   send "lookRun" to me in 500 milliseconds
end openStack

command say pLine
   put pLine & return after sLog
   put sLog into URL ("file:" & sOut & "/log.txt")
end say

command namesColumn pColumn, pLeft, pInGroup
   local tKind, tName, tTop
   put 10 into tTop
   repeat for each item tKind in kKinds
      put tKind && pColumn into tName
      if pInGroup then
         create button tName in group "group"
      else
         create button tName
      end if
      set the label of button tName to tKind
      switch tKind
         case "Bevelled"
            set the style of button tName to "rectangle"
            set the threeD of button tName to true
            set the showBorder of button tName to true
            break
         case "Option"
         case "Off option"
            set the style of button tName to "menu"
            set the menuMode of button tName to "option"
            set the text of button tName to tKind & return & "Other"
            break
         case "Pulldown"
         case "Off pulldown"
         case "No border"
            set the style of button tName to "menu"
            set the menuMode of button tName to "pulldown"
            set the showBorder of button tName to tKind is not "No border"
            set the text of button tName to "One" & return & "Two"
            break
         case "Label"
            set the style of button tName to "transparent"
            break
         case "Check"
            set the style of button tName to "checkBox"
            break
      end switch
      if tKind begins with "Off" then set the disabled of button tName to true
      set the traversalOn of button tName to false
      set the rect of button tName to pLeft, tTop, pLeft + 116, tTop + 24
      add 28 to tTop
   end repeat
end namesColumn

command namesMake pStack, pTitle, pBack
   local tOld, tColumn, tLeft, i
   put the defaultStack into tOld
   create invisible stack pStack
   set the rect of stack pStack to 0, 0, 528, 296
   set the title of stack pStack to pTitle
   if pBack is not empty then set the backgroundColor of stack pStack to pBack
   set the defaultStack to pStack
   put 8 into tLeft
   repeat for each item tColumn in "stack,light,dark,group"
      if tColumn is "light" or tColumn is "dark" then
         create graphic tColumn
         set the style of graphic tColumn to "rectangle"
         set the filled of graphic tColumn to true
         set the backgroundColor of graphic tColumn to "240,240,220"
         if tColumn is "dark" then set the backgroundColor of graphic tColumn to "40,30,60"
         set the rect of graphic tColumn to tLeft - 5, 4, tLeft + 121, 292
      end if
      if tColumn is "group" then
         create group "group"
         set the opaque of group "group" to true
         set the showBorder of group "group" to false
         set the backgroundColor of group "group" to "240,240,220"
         namesColumn tColumn, tLeft, true
         set the rect of group "group" to tLeft - 5, 4, tLeft + 121, 292
      else
         namesColumn tColumn, tLeft, false
      end if
      add 130 to tLeft
   end repeat
   set the defaultStack to tOld
end namesMake

on lookRun
   local tError, tDark, tItem, tName, tBack, tReads, tKind, tColumn
   put $LOOK_OUT into sOut
   try
      put "(none)" into tDark
      do "put the systemAppearance into tDark"
   catch tError
   end try
   say "INFO version=" & the version & " platform=" & the platform & " appearance=" & tDark
   try
      repeat for each item tItem in "none/,cream/235-222-190,green/170-210-170,white/255-255-255,grey/120-120-120,dark/14-17-32"
         set the itemDelimiter to "/"
         put item 1 of tItem into tName
         put item 2 of tItem into tBack
         replace "-" with "," in tBack
         set the itemDelimiter to ","
         lock messages
         namesMake "Names", "A stack:" && tName && tBack, tBack
         set the topLeft of stack "Names" to 60, 90
         unlock messages
         go stack "Names"
         set the visible of stack "Names" to true
         wait 1200 milliseconds with messages
         repeat for each item tColumn in "stack,light,dark,group"
            put empty into tReads
            repeat for each item tKind in kKinds
               put tKind && the effective foregroundColor of button (tKind && tColumn) of stack "Names" & "; " after tReads
            end repeat
            say "READS" && tName && tColumn & ":" && tReads
         end repeat
         say "RECTS" && tName && "group" && the rect of button "Push group" of stack "Names"
         say "SCREEN" && tName && "60,90,588,386"
         repeat 80 times
            if there is a file (sOut & "/go-" & tName) then exit repeat
            wait 100 milliseconds with messages
         end repeat
         lock messages
         delete stack "Names"
         unlock messages
      end repeat
   catch tError
      say "ERROR " & tError
   end try
   say "DONE"
   quit
end lookRun
