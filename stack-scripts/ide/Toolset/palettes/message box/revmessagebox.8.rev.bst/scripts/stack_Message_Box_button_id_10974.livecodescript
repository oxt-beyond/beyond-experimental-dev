script "stack_Message_Box_button_id_10974"
-- Stack file: ide/Toolset/palettes/message box/revmessagebox.8.rev
-- Object: stack "Message Box" > card "templates" (id 10773) > button "stacksRow Behavior Script" (id 10974)
-- Made from the stack by tools/oxt/stack-scripts.sh; the stack holds
-- the script that runs, so change it there, not here.

-- OXT-Beyond: the whole name; the field may have room for its start only
local lName

on FillInData pDataA, pRow
   local tScriptLines
   
   put pDataA["library stack"] into lName
   
   put pDataA["script lines"] into tScriptLines
   if tScriptLines is empty 
   then put 0 into field "scriptLines" of me
   else put tScriptLines into field "scriptLines" of me
   
   if pDataA["behavior script lines"] is not "-" then
      show field "behaviorScriptLines" of me
      put pDataA["behavior script lines"] into field "behaviorScriptLines" of me
   else 
      hide field "behaviorScriptLines" of me 
      put "-" into field "behaviorScriptLines" of me
   end if
end FillInData

on LayoutControl pControlRect
   local tMargin, tPadding, tLoc, tLoc1, tLoc2
   
   put the paletteMargin of me into tMargin
   put the palettePadding of me into tPadding
   
   set the rect of graphic "background" of me to pControlRect
   
   -- OXT-Beyond: (the name's width: below, when the numbers have their places)
   set the width of field "scriptLines" of me to the formattedWidth of field "scriptLines" of me
   set the width of field "behaviorScriptLines" of me to the formattedWidth of field "behaviorScriptLines" of me
   set the width of button "remove selected" of me to the formattedWidth of button "remove selected" of me
   
   put the loc of me into tLoc
   put item 1 of pControlRect + 20 into item 1 of tLoc
   set the loc of image "stack.png" of me to tLoc
   
   set the loc of field "stack name" of me to tLoc
   set the loc of button "remove selected" of me to tLoc
   set the loc of field "scriptLines" of me to tLoc
   set the loc of field "behaviorScriptLines" of me to tLoc
   
   set the right of button "remove selected" of me to item 3 of pControlRect - tMargin
   set the right of field "scriptLines" of me to the left of button "remove selected" of me - tPadding
   set the right of field "behaviorScriptLines" of me to the left of field "scriptLines" of me - 2
   -- OXT-Beyond: the name ends before the first of the two numbers
   local tNumber
   put "scriptLines" into tNumber
   if the visible of field "behaviorScriptLines" of me then put "behaviorScriptLines" into tNumber
   fitRowText the long id of field "stack name" of me, lName, item 1 of tLoc + tMargin, the left of field tNumber of me
end LayoutControl

getProp dvRowControl
   return the long id of me
end dvRowControl

setProp dvHilite[pHiliteColor] pBoolean
   if pBoolean then
      set the foregroundColor of field "stack name" of me to  oxtIDEColor("text_3")
      set the foregroundColor of field "scriptLines" of me to  oxtIDEColor("text_1")
      set the foregroundColor of field "behaviorScriptLines" of me to oxtIDEColor("text_1")
      
      set the backgroundColor of field "scriptLines" of me to  oxtIDEColor("dataView_TextHiliteColor")
      set the backgroundColor of field "behaviorScriptLines" of me to  oxtIDEColor("dataView_TextHiliteColor")
      
      -- OXT-Beyond: a colour that can be seen on the chosen row
      set the colorOverlay["color"] of image "stack.png" of me to oxtIDEHilitedTextColor(pHiliteColor)
   else
      set the foregroundColor of field "stack name" of me to oxtIDEColor("text_1")
      set the foregroundColor of field "scriptLines" of me to  oxtIDEColor("text_3")
      set the foregroundColor of field "behaviorScriptLines" of me to  oxtIDEColor("text_3")
      
      set the backgroundColor of field "scriptLines" of me to oxtIDEColor("dataView_hiliteColor")
      set the backgroundColor of field "behaviorScriptLines" of me to oxtIDEColor("dataView_hiliteColor")
      
      -- OXT-Beyond: light on a dark row
      oxtIDELightenPicture the long id of image "stack.png" of me
   end if
end dvHilite

on mouseUp
   switch the short name of the target
      case "scriptLines"
         edit the script of stack lName
         break
      case "behaviorScriptLines"
         edit the script of the behavior of stack lName
         break
      case "remove selected"
         stop using stack lName
         oxtIDEUpdateStacksInUse
         break
      default
         pass mouseUp
   end switch
end mouseUp
