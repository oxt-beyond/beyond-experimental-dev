script "revToolsSnippets"
-- OXT-Beyond: the scripts that new objects begin with when Preferences >
-- New Objects > "Begin with a script" is on. (They were custom properties of
-- a button of the classic Preferences, which had to be loaded for them.)
-- Every variable is declared, so that they also compile when the IDE is set
-- to want that.

-- The script for a kind of object, such as "checkbox_button" or "graphic"
-- (tPopulateWithScript in revTools says which), and nothing for a kind that
-- has none
function oxtToolsFirstScript pKind
   switch pKind
      case "standard_button"
      case "rectangle_button"
      case "label_field"
         return tsScript("on mouseUp", \
               "   ", \
               "end mouseUp")
      case "checkbox_button"
      case "radiobutton_button"
         return tsScript("on mouseUp", \
               "   if the hilite of me is true then", \
               "      -- do something if ticked here", \
               "   else", \
               "      -- do something if unticked here", \
               "   end if", \
               "end mouseUp")
      case "optionmenu_button"
         return tsScript("on mouseUp", \
               "   local tChosenOption, tOptions, tWhichLine", \
               "   put the label of me into tChosenOption", \
               "   put the text of me into tOptions", \
               "   set the wholeMatches to true", \
               "   put lineOffset(tChosenOption, tOptions) into tWhichLine", \
               "   put `you chose: ` & tChosenOption & return & `which was line ` & tWhichLine & ` of this menu.`", \
               "end mouseUp")
      case "combobox_button"
      case "pulldownmenu_button"
         return tsScript("on menuPick", \
               "   local tChosenOption", \
               "   put the menuHistory of me into tChosenOption", \
               "   put tChosenOption", \
               "end menuPick")
      case "menu_button"
         return tsScript("on mouseUp", \
               "   local tClickedTab", \
               "   put the selectedText of me into tClickedTab", \
               "   put tClickedTab", \
               "end mouseUp")
      case "field_field"
         return tsScript("on mouseEnter", \
               "   select the text of me", \
               "end mouseEnter")
      case "scrollingfield_field"
      case "table_field"
         return tsScript("on mouseUp", \
               "   -- put something interesting here", \
               "end mouseUp")
      case "scrollinglistfield_field"
         return tsScript("on mouseUp", \
               "   local tClickedLine, tClickedText", \
               "   put word 1 of the hilitedLine of me into tClickedLine", \
               "   put line tClickedLine of me into tClickedText", \
               "   put `clicked line ` & tClickedLine & return & `text is: ` & tClickedText", \
               "end mouseUp")
      case "datagrid_group"
         return tsScript("on mouseEnter", \
               "   -- script for the data grid goes here", \
               "   put the dgHilitedLines of me", \
               "end mouseEnter")
      case "scrollbar_scrollbar"
         return tsScript("on mouseUp", \
               "   local tScrollbarValue", \
               "   put the thumbPosition of me into tScrollbarValue", \
               "   put `scrollbar dragged to position: ` & tScrollbarValue", \
               "end mouseUp")
      case "progress_scrollbar"
         return tsScript("on mouseDown", \
               "   set the startValue of me to 0", \
               "   set the endValue of me to 50", \
               "   set the thumbPosition of me to 0 -- start with an empty bar", \
               "   -- it fills in steps, each of which asks for the next", \
               "   if not (the pendingMessages contains `tProgUpdate`) then", \
               "      send `tProgUpdate` to me in 1 tick", \
               "   end if", \
               "end mouseDown", \
               empty, \
               "on tProgUpdate", \
               "   set the thumbPosition of me to the thumbPosition of me + 1", \
               "   if the thumbPosition of me is the endValue of me then", \
               "      exit tProgUpdate -- the bar is full", \
               "   end if", \
               "   send `tProgUpdate` to me in 5 milliseconds", \
               "end tProgUpdate")
      case "image"
         return tsScript("on mouseUp", \
               "   local tFileTypes, tImageFile", \
               "   put `JPEG Images|jpg|JPEG` & return & `PNG Images|png` & return & `GIF Images|gif` into tFileTypes", \
               "   answer file `please select an image` with type tFileTypes", \
               "   if it is empty then", \
               "      exit mouseUp", \
               "   end if", \
               "   put it into tImageFile", \
               "   set the fileName of me to tImageFile", \
               "end mouseUp")
      case "graphic"
         return tsScript("on mouseUp", \
               "   local tColA, tColB, tColC", \
               "   put random(255) into tColA", \
               "   put random(255) into tColB", \
               "   put random(255) into tColC", \
               "   set the backgroundColor of me to tColA, tColB, tColC", \
               "end mouseUp")
   end switch
   return empty
end oxtToolsFirstScript

-- The kinds that have one, one a line (for the tests)
function oxtToolsFirstScripts
   return "standard_button" & return & "rectangle_button" & return & "label_field" & return & \
         "checkbox_button" & return & "radiobutton_button" & return & "optionmenu_button" & return & \
         "combobox_button" & return & "pulldownmenu_button" & return & "menu_button" & return & \
         "field_field" & return & "scrollingfield_field" & return & "table_field" & return & \
         "scrollinglistfield_field" & return & "datagrid_group" & return & "scrollbar_scrollbar" & return & \
         "progress_scrollbar" & return & "image" & return & "graphic"
end oxtToolsFirstScripts

-- Its parameters as the lines of a script: ` stands for a double quote
private function tsScript
   local tScript, tNumber
   repeat with tNumber = 1 to the paramCount
      put param(tNumber) & return after tScript
   end repeat
   delete the last char of tScript
   replace "`" with quote in tScript
   return tScript
end tsScript
