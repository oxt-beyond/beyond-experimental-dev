script "com.livecode.pi.textalign.behavior"
-- Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
-- (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
-- Seth Morrow (2026); its Git history and CHANGELOG.md say what changed.

on editorInitialize
   set the editorMinWidth of me to 90
   set the editorMaxWidth of me to 90
   -- OXT-Beyond Experimental: with a colour chosen for the IDE, the button
   -- that is on is drawn in it (oxtIDEColors)
   if oxtIDELookAccent() is not "Default" then
      set the hiliteColor of widget 1 of me to oxtIDELookColor("solid")
   end if
end editorInitialize

on editorUpdate
   lock screen
   local tValue, tEffective, tEnabled, tConflicted
   put the editorValue of me into tValue
   put the editorEnabled of me into tEnabled
   put the editorEffective of me into tEffective
   put the editorConflicted of me into tConflicted
   lock messages
   if tConflicted then
      set the hilitedItemNames of widget 1 of me to empty
   else
      set the hilitedItemNames of widget 1 of me to tValue
   end if
   unlock messages
   unlock screen
end editorUpdate

on editorResize
   lock screen
   lock messages
   set the height of widget 1 of me to 21
   set the width of widget 1 of me to 90
   set the left of widget 1 of me to the left of me
   set the top of widget 1 of me to the top of me
   unlock messages
   unlock screen
end editorResize

on hiliteChanged
   valueChanged
end hiliteChanged

on valueChanged
   local tNames, tValue
   put the hilitedItemNames of widget 1 of me into tNames
   if the editorValue of me is not tNames then
      set the editorValue of me to tNames
   end if
   updateProperty
end valueChanged
