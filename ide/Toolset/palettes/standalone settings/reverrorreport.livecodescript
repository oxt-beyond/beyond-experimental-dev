script "revErrorReport"
-- OXT-Beyond: the window that an application shows when one of its scripts
-- has an error, if Standalone Settings > Error Reports says so. The standalone
-- builder has it made (oxtBuildErrorReport), fills it in, and puts a copy of
-- it, "copy of revErrorReport", into the application, where it is a library:
-- an error that no script takes comes here as errorDialog.
--
-- So this script runs without the IDE: it has no kit, and the controls are the
-- system's own. As a library it also hears what the application's own stacks
-- do not handle: erMine() says what is its own.

constant kWidth = 522
constant kHeight = 302

-- Makes its controls, once
command oxtBuildErrorReport
   local tSaved, tLocked, tName
   if there is a field "info" of me then
      exit oxtBuildErrorReport
   end if
   put the defaultStack into tSaved
   set the defaultStack to the short name of me
   put the lockMessages into tLocked
   lock messages
   -- (the card of a stack that was never open has no number yet, and the words
   -- of its fields belong to that number: they were gone once it opened)
   set the destroyStack of me to false
   open invisible stack (the short name of me)
   set the defaultStack to the short name of me
   set the title of me to "Error"
   set the resizable of me to false
   set the width of me to kWidth
   set the height of me to kHeight

   create button "icon"
   set the style of it to "transparent"
   set the showName of it to false
   set the traversalOn of it to false
   set the rect of it to 8, 8, 88, 84

   create field "info"
   set the lockText of it to true
   set the traversalOn of it to false
   set the opaque of it to false
   set the showBorder of it to false
   set the showFocusBorder of it to false
   set the rect of it to 92, 8, kWidth - 12, 86

   create group "comments"
   set the showBorder of it to false
   set the margins of it to 0
   create field "commentsLabel" in group "comments"
   set the lockText of it to true
   set the traversalOn of it to false
   set the opaque of it to false
   set the showBorder of it to false
   set the textAlign of it to "right"
   set the text of it to "Comments:"
   set the rect of it to 4, 94, 90, 118
   create field "comments" in group "comments"
   set the vScrollbar of it to true
   set the rect of it to 94, 94, kWidth - 12, 248

   repeat for each item tName in "Close,Email,Save"
      create button tName
      set the style of it to "standard"
   end repeat
   set the label of button "Email" to "Email Report"
   set the label of button "Save" to "Save Report To File..."
   set the rect of button "Close" to 146, 264, 236, 290
   set the rect of button "Email" to 244, 264, 350, 290
   set the rect of button "Save" to 358, 264, kWidth - 12, 290
   close stack (the short name of me)
   set the visible of me to true
   set the lockMessages to tLocked
   if tSaved is not empty and there is a stack tSaved then
      set the defaultStack to tSaved
   end if
end oxtBuildErrorReport

-- Whether a message is for this window
private function erMine
   return (quote & the short name of me & quote) is in the long id of the target
end erMine

on errorDialog pWhatError, pWhatError2
   set the executionError of me to pWhatError
   set the scriptError of me to pWhatError2
   set the uObject of me to the long id of the target
   modal me
end errorDialog

-- (a modal window could open off the screen, and the application seemed to
-- hang: LiveCode's bug 4799)
on preOpenStack
   if erMine() then
      set the loc of me to the screenLoc
   end if
   pass preOpenStack
end preOpenStack

on preOpenCard
   if erMine() then
      erReport
   end if
   pass preOpenCard
end preOpenCard

on escapeKey
   if erMine() then
      close me
      exit escapeKey
   end if
   pass escapeKey
end escapeKey

on mouseUp pButton
   local tText
   if not erMine() then
      pass mouseUp
   end if
   put the cReport of me & return & return & "Comments:" && the text of field "comments" of me into tText
   switch the short name of the target
      case "Close"
         close me
         break
      case "Email"
         oxtMail the cEmail of me, empty, "Error Report", replaceText(tText, quote, "'")
         break
      case "Save"
         ask file "Save the error report:"
         if it is not empty and the result is not "cancel" then
            put tText into url ("file:" & it)
         end if
         break
   end switch
end mouseUp

-- The report, from what the engine said of the error: of each step a line,
-- with the number of the error, the line and the char of the script, and a
-- word that belongs to it
private command erReport
   local tError, tParsing, tObject, tReport, tNumber, tLine, tHint, tScript, tProblem, tWords
   put the executionError of me into tError
   put the scriptError of me into tParsing
   put the uObject of me into tObject
   set the executionError of me to empty
   set the scriptError of me to empty
   set the uObject of me to empty
   if tError is empty and tParsing is empty then
      exit erReport
   end if
   if tError is not empty then
      put "Executing at" && the long time && "on" && the long date & return into tReport
      put line 1 of tError into tLine
      if item 2 of tLine is 0 then
         -- (the step that has a line is further up)
         put line -4 of tError into tLine
      end if
      put item 1 of tLine into tNumber
      if tNumber is not a number then
         -- what a script has thrown
         put "Object:" && tObject & return & "Error:" && tError & return after tReport
         set the cReport of me to tReport
         exit erReport
      end if
      put line tNumber of the cErrorsList of me into tWords
   else
      put tParsing into tError
      put "Compiling at" && the long time && "on" && the long date & return into tReport
      put line (item 1 of line 1 of tError) of the cScriptErrors of me into tWords
   end if
   put "Type:" && tWords & return after tReport
   try
      put "Object:" && the long name of tObject & return after tReport
      put the script of tObject into tScript
      put line 1 of tError into tLine
      if item 2 of tLine is 0 or word 1 to -1 of line (item 2 of tLine) of tScript is empty then
         put line -3 of tError into tLine
      end if
      put "Line:" && word 1 to -1 of line (item 2 of tLine) of tScript & return after tReport
   catch tProblem
      -- (the object, or its script, cannot be read)
   end try
   put "Line Num:" && item 2 of line 1 of tError & return after tReport
   put line 1 of tError into tHint
   repeat for each line tLine in tError
      if the number of items of tLine is 4 then
         put tLine into tHint
         exit repeat
      end if
   end repeat
   put "Hint:" && item 4 of tHint after tReport
   set the cReport of me to tReport
end erReport
