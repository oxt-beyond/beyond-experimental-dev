script "CoreInterfaceTemplateObjects"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

-- What is created is a copy of the template object of its type, and so is much
-- of what the engine makes itself. (No object can be created that is a copy of
-- the templateAudioClip or the templateVideoClip)

constant kMade = "button,field,graphic,scrollbar,player,image,EPS,group"
constant kTemplates = "Stack,Card,Button,Field,Group,Graphic,Scrollbar,Player,Image,EPS,AudioClip,VideoClip"
-- One pixel
constant kPicture = "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mNk+M9QDwADhgGAWjR9awAAAABJRU5ErkJggg=="

local sFile

on TestSetup
   create invisible stack "TemplateObjectsTest"
end TestSetup

on TestTeardown
   local tTemplate
   repeat for each item tTemplate in kTemplates
      do "reset the template" & tTemplate
   end repeat
   repeat while there is a stack "TemplateObjectsChild"
      delete stack "TemplateObjectsChild"
   end repeat
   if there is a stack "TemplateObjectsTest" then delete stack "TemplateObjectsTest"
   if there is a stack "TemplateObjectsMore" then delete stack "TemplateObjectsMore"
   if sFile is not empty and there is a file sFile then delete file sFile
   put empty into sFile
end TestTeardown

private command __Mark pTemplate, pMark
   do "set the uMark of the template" & pTemplate && "to pMark"
end __Mark

private function __MarkOf pTemplate
   local tMark
   do "put the uMark of the template" & pTemplate && "into tMark"
   return tMark
end __MarkOf

-- Creates one, and returns the mark of what was made
private function __Create pType, pName
   do "create" && pType && "pName"
   return the uMark of it
end __Create

on TestControlsAreCopies
   local tType
   set the defaultStack to "TemplateObjectsTest"
   repeat for each item tType in kMade
      TestAssertIs tType && "before", __Create(tType, "one"), empty
      __Mark tType, "of the" && tType
      TestAssertIs tType && "with a template that was changed", __Create(tType, "two"), "of the" && tType
      TestAssertIs tType && "again", __Create(tType, "three"), "of the" && tType
      do "reset the template" & tType
      TestAssertIs tType && "after the reset", __Create(tType, "four"), empty
   end repeat
end TestControlsAreCopies

on TestTheirPropertiesAreCopied
   set the defaultStack to "TemplateObjectsTest"
   set the style of the templateButton to "checkbox"
   set the rect of the templateButton to 10,20,110,60
   set the lockText of the templateField to true
   set the style of the templateGraphic to "oval"
   set the endValue of the templateScrollbar to 500
   set the looping of the templatePlayer to true
   set the borderWidth of the templateImage to 7
   set the showBorder of the templateGroup to true
   create button "b"
   TestAssertIs "style", the style of button "b", "checkbox"
   TestAssertIs "rect", the rect of button "b", "10,20,110,60"
   create field "f"
   TestAssertIs "lockText", the lockText of field "f", true
   create graphic "g"
   TestAssertIs "graphic's style", the style of graphic "g", "oval"
   create scrollbar "s"
   TestAssertIs "endValue", the endValue of scrollbar "s", 500
   create player "p"
   TestAssertIs "looping", the looping of player "p", true
   create image "i"
   TestAssertIs "borderWidth", the borderWidth of image "i", 7
   create group "r"
   TestAssertIs "showBorder", the showBorder of group "r", true

   -- The template is not the copy
   set the style of button "b" to "menu"
   TestAssertIs "the template's style", the style of the templateButton, "checkbox"
   set the style of the templateButton to "standard"
   TestAssertIs "the copy's style", the style of button "b", "menu"
end TestTheirPropertiesAreCopied

-- To compare pixels, a template is drawn. It is on no card, and what is drawn asks
-- its owner for what it has not got itself: the engine crashed for a group, a
-- field, a scrollbar and all with a border in 3D (in LiveCode 9.6.3 too)
on TestTheirPixelsAreCompared
   local tTemplate, tWidth, tWhat, tHit
   set the defaultStack to "TemplateObjectsTest"
   create graphic "Square"
   set the style of graphic "Square" to "rectangle"
   set the filled of graphic "Square" to true
   set the rect of graphic "Square" to 0,0,100,100
   -- (a group with a border of 2 has the frame of the system's look, where it has one)
   repeat for each item tWidth in "2,3"
      repeat for each item tTemplate in "Button,Field,Group,Graphic,Scrollbar,Image,EPS,Player"
         put tTemplate && "with a border of" && tWidth into tWhat
         do "set the threeD of the template" & tTemplate && "to true"
         do "set the borderWidth of the template" & tTemplate && "to" && tWidth
         do "set the showBorder of the template" & tTemplate && "to true"
         do "set the rect of the template" & tTemplate && "to 20,20,80,80"
         do "put intersect(the template" & tTemplate & ", graphic" && quote & "Square" & quote & ", 1) into tHit"
         if __HasPixels(tTemplate, tWidth) then TestAssertIs tWhat && "over the square", tHit, true
         do "put intersect(graphic" && quote & "Square" & quote & ", the template" & tTemplate & ", 1) into tHit"
         if __HasPixels(tTemplate, tWidth) then TestAssertIs "the square over the" && tWhat, tHit, true
         do "set the rect of the template" & tTemplate && "to 200,20,280,80"
         do "put intersect(the template" & tTemplate & ", graphic" && quote & "Square" & quote & ", 1) into tHit"
         -- (on Android a player stays where it is, whatever its rect is set to)
         if tTemplate is not "Player" or the platform is not "android" then
            TestAssertIs tWhat && "beside the square", tHit, false
         end if
         do "put the owner of the template" & tTemplate && "into tHit"
         TestAssertIs tWhat && "is on no card afterwards", tHit, empty
      end repeat
   end repeat
   TestAssertIs "what the card has", the number of controls of stack "TemplateObjectsTest", 1
end TestTheirPixelsAreCompared

-- Whether the template can be seen. A Mac's look has no frame for an empty group when
-- the engine runs without windows.
private function __HasPixels pTemplate, pWidth
   return pTemplate is not "Group" or pWidth is not 2 or the platform is not "MacOS"
end __HasPixels

-- For its picture, too, a template is on the card of the defaultStack for a moment.
-- The engine crashed when that stack was closed (the released version, too)
on TestTheirPicturesWhenTheStackIsClosed
   local tTemplate, tOpen, tClosed, tHit, tState
   set the defaultStack to "TemplateObjectsTest"
   repeat for each item tState in "open,closed"
      if tState is "closed" then close stack "TemplateObjectsTest"
      set the defaultStack to "TemplateObjectsTest"
      TestAssertIs "the stack is" && tState, "TemplateObjectsTest" is among the lines of the openStacks, tState is "open"
      repeat for each item tTemplate in "Button,Field,Group,Graphic,Scrollbar,Image,EPS"
         do "set the rect of the template" & tTemplate && "to 20,20,80,80"
         do "export snapshot from the template" & tTemplate && "to tHit as PNG"
         if tState is "open" then
            put tHit into tOpen[tTemplate]
         else
            put tHit into tClosed[tTemplate]
         end if
         TestAssert tTemplate && "has a picture when the stack is" && tState, tHit is not empty
         do "put the owner of the template" & tTemplate && "into tHit"
         TestAssertIs tTemplate && "is on no card after that", tHit, empty
      end repeat
   end repeat
   repeat for each item tTemplate in "Button,Field,Group,Graphic,Scrollbar,Image,EPS"
      TestAssert tTemplate && "has the same picture in both", tOpen[tTemplate] is tClosed[tTemplate]
   end repeat
   TestAssert "the stack is still closed", "TemplateObjectsTest" is not among the lines of the openStacks
   import snapshot from rect "20,20,40,40" of the templateGroup
   TestAssertIs "a picture is put into the closed stack", the number of images of stack "TemplateObjectsTest", 1
end TestTheirPicturesWhenTheStackIsClosed

on TestMenusAreCopiesOfTheTemplateButton
   set the defaultStack to "TemplateObjectsTest"
   __Mark "Button", "a menu"
   create group "bar"
   set the menubar of this stack to "bar"
   create menu "One"
   TestAssertIs "the menu", the uMark of it, "a menu"
   TestAssertIs "is a button", word 1 of it, "button"
end TestMenusAreCopiesOfTheTemplateButton

on TestStacksAndCardsAreCopies
   set the defaultStack to "TemplateObjectsTest"
   __Mark "Stack", "a stack"
   __Mark "Card", "a card"
   set the resizable of the templateStack to false
   set the width of the templateStack to 234
   create invisible stack "TemplateObjectsChild"
   TestAssertIs "the stack", the uMark of stack "TemplateObjectsChild", "a stack"
   -- (On a phone every stack that is open is as large as the screen)
   if the platform is not among the items of "android,iphone" then
      TestAssertIs "its size", the width of stack "TemplateObjectsChild", 234
   end if
   TestAssertIs "whether it is resizable", the resizable of stack "TemplateObjectsChild", false
   TestAssertIs "its first card", the uMark of card 1 of stack "TemplateObjectsChild", "a card"
   create card "second"
   TestAssertIs "a card", the uMark of it, "a card"
   reset the templateCard
   create card "third"
   TestAssertIs "a card after the reset", the uMark of it, empty
   delete stack "TemplateObjectsChild"
   reset the templateStack
   create invisible stack "TemplateObjectsChild"
   TestAssertIs "a stack after the reset", the uMark of stack "TemplateObjectsChild", empty
   TestAssertIs "whether that is resizable", the resizable of stack "TemplateObjectsChild", true
end TestStacksAndCardsAreCopies

on TestWhatTheEngineMakesIsACopy
   set the defaultStack to "TemplateObjectsTest"
   __Mark "Group", "a group"
   -- (The groups that other tests have ungrouped are used first)
   repeat until the number of groups is 1
      create button "x"
      group button "x"
      if the uMark of group 1 is not "a group" then delete group 1
   end repeat
   delete group 1
   create button "a"
   create button "b"
   group button "a" and button "b"
   TestAssertIs "of the group command", the uMark of the owner of button "a", "a group"

   put the tempName & ".png" into sFile
   put base64Decode(kPicture) into url ("binfile:" & sFile)
   __Mark "Image", "an image"
   import paint from file sFile
   TestAssertIs "of the import command", the uMark of the last image, "an image"
   TestAssertIs "with what was in the file", the formattedWidth of the last image, 1
end TestWhatTheEngineMakesIsACopy

on TestResetMakesThemNew
   local tTemplate
   set the defaultStack to "TemplateObjectsTest"
   repeat for each item tTemplate in kTemplates
      __Mark tTemplate, "changed"
      TestAssertIs tTemplate && "changed", __MarkOf(tTemplate), "changed"
   end repeat
   -- one at a time: the others stay as they are
   repeat with i = 1 to the number of items of kTemplates
      do "reset the template" & item i of kTemplates
      repeat with j = 1 to the number of items of kTemplates
         get __MarkOf(item j of kTemplates)
         if j <= i then
            TestAssertIs item j of kTemplates && "after the reset of" && item i of kTemplates, it, empty
         else
            TestAssertIs item j of kTemplates && "before its reset, after that of" && item i of kTemplates, it, "changed"
         end if
      end repeat
   end repeat
end TestResetMakesThemNew

-- In statements that are sent to it, me is still the one that they were sent to
on TestResetByItself
   local tTemplate
   global gTemplateBack
   set the defaultStack to "TemplateObjectsTest"
   repeat for each item tTemplate in kTemplates
      put empty into gTemplateBack
      do "set the name of the template" & tTemplate && "to" && quote & "changed" & quote
      do "send" && quote & "reset the template" & tTemplate & \
            ";global gTemplateBack;put the short name of me into gTemplateBack" & quote && \
            "to the template" & tTemplate
      TestAssertIs tTemplate && "in the message", gTemplateBack, "changed"
      do "put the short name of the template" & tTemplate && "into gTemplateBack"
      TestAssert tTemplate && "after it", gTemplateBack is not "changed"
   end repeat
end TestResetByItself

on TestResetWhenItsScriptIsInserted
   local tWhere, tList
   set the defaultStack to "TemplateObjectsTest"
   repeat for each item tWhere in "front,back"
      do "insert the script of the templateButton into" && tWhere
      put value("the" && tWhere & "Scripts") into tList
      TestAssert tWhere & ": it is in the list", "the templateButton" is among the lines of tList
      reset the templateButton
      put value("the" && tWhere & "Scripts") into tList
      TestAssert tWhere & ": the new one is not", "the templateButton" is not among the lines of tList
      -- (messages go by where it was)
      create button "x"
      TestAssert tWhere & ": messages go on", there is a button "x"
      delete button "x"
   end repeat
end TestResetWhenItsScriptIsInserted

-- A handler of the message about what is just being made can reset the one that it is
-- made from
on TestResetWhileOneIsMade
   local tKind, tType, tMessage, tHow, tMade
   global gTemplateBack
   create invisible stack "TemplateObjectsMore"
   set the defaultStack to "TemplateObjectsTest"
   -- (the last word is what the message is about)
   repeat for each item tKind in kMade & ",group background,card,stack"
      put word 1 of tKind into tType
      put "new" & last word of tKind into tMessage
      set the script of stack "TemplateObjectsMore" to \
            "on" && tMessage & return & \
            "global gTemplateBack" & return & \
            "add 1 to gTemplateBack" & return & \
            "reset the template" & tType & return & \
            "end" && tMessage
      repeat for each item tHow in "create,clone"
         put 0 into gTemplateBack
         __Mark tType, "before"
         insert the script of stack "TemplateObjectsMore" into back
         if tHow is "create" then
            do "create invisible" && tType && quote & "TemplateObjectsChild" & quote
         else
            do "clone invisible the template" & tType
         end if
         put it into tMade
         remove the script of stack "TemplateObjectsMore" from back
         TestAssert tHow & "," && tMessage && "came", gTemplateBack > 0
         TestAssertIs tHow & "," && tMessage & ": what is made is a copy of the one before", the uMark of tMade, "before"
         TestAssertIs tHow & "," && tMessage & ": the template is new", __MarkOf(tType), empty
         delete tMade
      end repeat
   end repeat
end TestResetWhileOneIsMade

on TestResetWithAMessageOnItsWay
   global gTemplateBack
   local tEnd
   set the defaultStack to "TemplateObjectsTest"
   put empty into gTemplateBack
   __Mark "Button", "sent"
   send "global gTemplateBack;put the uMark of me into gTemplateBack" to the templateButton in 5 milliseconds
   -- (a slow phone takes its time)
   put the milliseconds + 5000 into tEnd
   repeat until gTemplateBack is not empty or the milliseconds > tEnd
      wait 10 milliseconds with messages
   end repeat
   TestAssertIs "it gets a message", gTemplateBack, "sent"

   put empty into gTemplateBack
   send "global gTemplateBack;put the uMark of me into gTemplateBack" to the templateButton in 5 milliseconds
   TestAssert "one is on its way", the pendingMessages contains "the templateButton"
   reset the templateButton
   TestAssert "it is gone with the button", not (the pendingMessages contains "the templateButton")
   put "none came" into gTemplateBack
   wait 20 milliseconds with messages
   TestAssertIs "and does not come", gTemplateBack, "none came"
end TestResetWithAMessageOnItsWay

-- Runs the lines. Returns whether they give that error, and says which they gave
private function __Gives pError, pLines
   local tError
   try
      do pLines
   catch tError
   end try
   if tError is empty then
      TestDiagnostic "no error"
      return false
   end if
   TestDiagnostic line 1 of tError
   return TestErrorMatches(tError, pError)
end __Gives

-- A template object is on no card and in no stack. What asks for its place there gives an
-- error, as it does for anything that cannot be where it should. (All of these crashed)
on TestCommandsThatNeedAPlace
   local tTemplate
   set the defaultStack to "TemplateObjectsTest"
   create button "x"
   repeat for each item tTemplate in "Button,Field,Group,Graphic,Scrollbar,Player,Image,EPS"
      TestAssert "relayer the template" & tTemplate, \
            __Gives("EE_RELAYER_SOURCENOTCONTROL", "relayer the template" & tTemplate && "before layer 1")
      TestAssert "relayer the template" & tTemplate && "to front", \
            __Gives("EE_RELAYER_SOURCENOTCONTROL", "relayer the template" & tTemplate && "to front of this card")
      TestAssert "relayer after the template" & tTemplate, \
            __Gives("EE_RELAYER_TARGETNOTCONTROL", "relayer button 1 after the template" & tTemplate)
      TestAssert "group the template" & tTemplate, \
            __Gives("EE_GROUP_NOTGROUPABLE", "select the template" & tTemplate & return & "group")
      select empty
   end repeat
   TestAssert "relayer to front of the templateGroup", \
         __Gives("EE_RELAYER_TARGETNOTCONTAINER", "relayer button 1 to front of the templateGroup")
   TestAssert "place the templateGroup", \
         __Gives("EE_PLACE_NOTABACKGROUND", "place the templateGroup onto this card")
   TestAssert "remove the templateGroup", \
         __Gives("EE_REMOVE_NOTABACKGROUND", "remove the templateGroup from this card")
   TestAssert "the button is where it was", there is a button "x"
end TestCommandsThatNeedAPlace

-- It has no card either, until one is made in it
on TestCopyToTheTemplateStack
   set the defaultStack to "TemplateObjectsTest"
   create button "x"
   TestAssert "without a card", __Gives("EE_CLIPBOARD_BADDEST", "copy button 1 to the templateStack")
   create card in the templateStack
   copy button "x" to the templateStack
   TestAssertIs "with a card", word 1 to 2 of it, "button id"
   create invisible stack "TemplateObjectsChild"
   TestAssert "the button is in what is made from it", \
         there is a button "x" of the last card of stack "TemplateObjectsChild"
end TestCopyToTheTemplateStack

on TestControlsInTheTemplates
   set the defaultStack to "TemplateObjectsTest"
   -- a card or a group that is created has a copy of what is in the template
   create button "x" in the templateGroup
   create group "one"
   TestAssertIs "in a group", the number of buttons of group "one", 1
   create button "y"
   relayer button "y" to front of the templateCard
   TestAssert "it is not here any more", there is no button "y" of this card
   create card "two"
   TestAssert "in a card", there is a button "y" of card "two"

   -- and it cannot hold itself
   TestAssert "create a group in it", \
         __Gives("EE_CREATE_BADBGORCARD", "create group in the templateGroup")
   TestAssert "copy it to itself", \
         __Gives("EE_CLIPBOARD_BADDEST", "copy the templateGroup to the templateGroup")
   create group "three"
   TestAssertIs "what is in it stays", the number of controls of group "three", 1
end TestControlsInTheTemplates

on TestEditTheTemplateGroup
   set the defaultStack to "TemplateObjectsTest"
   start editing the templateGroup
   create button "x"
   stop editing
   create group "one"
   TestAssertIs "what was created is in it", the number of buttons of group "one", 1

   -- What is made new during that has them too
   start editing the templateGroup
   create button "y"
   reset the templateGroup
   stop editing
   create group "two"
   TestAssertIs "after a reset", the number of buttons of group "two", 2
end TestEditTheTemplateGroup

on TestTheTemplateFieldHasNoText
   set the defaultStack to "TemplateObjectsTest"
   select text of the templateField
   TestAssertIs "its text cannot be selected", the selectedText, empty
   TestAssertIs "encoding", the encoding of the templateField, "unicode"
   create field "f"
   TestAssertIs "that of a new field", the encoding of field "f", "unicode"
end TestTheTemplateFieldHasNoText

on TestTheTemplateStackIsInNone
   local tProperties
   set the defaultStack to "TemplateObjectsTest"
   close the templateStack
   TestAssertIs "effective filename", the effective filename of the templateStack, empty
   put the effective properties of the templateStack into tProperties
   TestAssert "effective properties", tProperties is an array
   TestAssertIs "with a name for each", tProperties["style"], the style of the templateStack
end TestTheTemplateStackIsInNone

-- A stack cannot be a substack of a substack. The template is as before then
on TestAStackThatCannotBeCreated
   set the defaultStack to "TemplateObjectsTest"
   create invisible stack "TemplateObjectsChild"
   set the mainStack of stack "TemplateObjectsChild" to "TemplateObjectsTest"
   TestAssert "in a substack", \
         __Gives("EE_STACK_NOTMAINSTACK", "create invisible stack" && quote & "TemplateObjectsMore" & quote && \
         "in stack" && quote & "TemplateObjectsChild" & quote)
   TestAssert "none is made", there is no stack "TemplateObjectsMore"
   TestAssertIs "the visible of the template", the visible of the templateStack, true
end TestAStackThatCannotBeCreated

on TestTheTemplateClips
   set the defaultStack to "TemplateObjectsTest"
   set the scale of the templateVideoClip to 2.5
   set the dontRefresh of the templateVideoClip to true
   TestAssertIs "scale", the scale of the templateVideoClip, 2.5
   TestAssertIs "dontRefresh", the dontRefresh of the templateVideoClip, true
   reset the templateVideoClip
   TestAssertIs "scale after the reset", the scale of the templateVideoClip, 1
   TestAssertIs "dontRefresh after the reset", the dontRefresh of the templateVideoClip, false

   set the playLoudness of the templateAudioClip to 40
   TestAssertIs "playLoudness", the playLoudness of the templateAudioClip, 40
   reset the templateAudioClip
   TestAssertIs "playLoudness after the reset", the playLoudness of the templateAudioClip, 100
end TestTheTemplateClips

-- A copy of the template goes into the stack. (The template itself went, and stayed the
-- template: so it was deleted twice, and that ended the engine)
on TestCutTheTemplateClips
   local tType
   create invisible stack "TemplateObjectsMore"
   repeat for each item tType in "AudioClip,VideoClip"
      __Mark tType, "before"
      do "cut the template" & tType && "to stack" && quote & "TemplateObjectsMore" & quote
      TestAssertIs tType && "in the stack", the uMark of it, "before"
      set the uMark of it to "changed"
      TestAssertIs tType && "of the engine", __MarkOf(tType), "before"
      do "reset the template" & tType
      TestAssertIs tType && "after the reset", the uMark of it, "changed"
   end repeat
   delete stack "TemplateObjectsMore"
   do "copy the templateAudioClip to stack" && quote & "TemplateObjectsTest" & quote
   TestAssertIs "the next copy has no mark", the uMark of it, empty
end TestCutTheTemplateClips
