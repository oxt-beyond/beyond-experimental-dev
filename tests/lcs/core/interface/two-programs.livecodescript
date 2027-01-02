script "CoreInterfaceTwoPrograms"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

/*
What goes from one program to another, in both directions: what is copied, selected and dragged,
and pictures of the windows of another one.
*/

-- 3 by 2 dots, all 10,20,30
constant kPicture = "iVBORw0KGgoAAAANSUhEUgAAAAMAAAACCAIAAAASFvFNAAAAEElEQVR4nGPgEpGDIAY4CwANrAFp+FF+3AAAAABJRU5ErkJggg=="

local sLibrary, sMouse

on TestSetup
   local tProblem
   TestSkipIfNot "ui"
   TestSkipIfNot "platform", "Linux"
   put the effective filename of me into sLibrary
   set the itemDelimiter to slash
   put "_other-program.livecodescript" into item -1 of sLibrary
   start using stack sLibrary
   put OtherProgramStart() into tProblem
   if tProblem is not empty then
      throw "there is no other program:" && tProblem
   end if
end TestSetup

on TestTeardown
   if there is a stack sLibrary then
      OtherProgramStop
      stop using stack sLibrary
      delete stack sLibrary
   end if
   if sMouse is not empty and there is a stack sMouse then
      KeysAndMouseStop
      stop using stack sMouse
      delete stack sMouse
   end if
   put empty into sMouse
   set the doubleClickInterval to 500
   if there is a stack "TwoPrograms" then
      delete stack "TwoPrograms"
   end if
end TestTeardown

-- a window here too, and a mouse that goes to both
private command TakeMouse
   put sLibrary into sMouse
   set the itemDelimiter to slash
   put "_keys-and-mouse.livecodescript" into item -1 of sMouse
   start using stack sMouse
   get KeysAndMouseStart()
   if it is not empty then
      throw "there is no mouse:" && it
   end if
   create stack "TwoPrograms"
   set the defaultStack to "TwoPrograms"
   set the rect of stack "TwoPrograms" to 100,100,700,600
   wait 50 milliseconds with messages
   set the doubleClickInterval to 40
end TakeMouse

private command UseMouse pWhat
   KeysAndMouse pWhat
   TestAssertIs "done:" && pWhat, the result, empty
   set the defaultStack to "TwoPrograms"
end UseMouse

-- what the other program says, in one line
private function Elsewhere pScript
   OtherProgram pScript
   return InOneLine(the result)
end Elsewhere

-- what the system itself has is only there while the clipboard is locked
private function KeysOfTheSystem
   local tKeys
   lock clipboard
   put InOneLine(the keys of the rawClipboardData) into tKeys
   unlock clipboard
   return tKeys
end KeysOfTheSystem

private function FormOfTheSystem pForm
   local tData
   lock clipboard
   put the rawClipboardData[pForm] into tData
   unlock clipboard
   return tData
end FormOfTheSystem

private function InOneLine pText
   return replaceText(pText, return, "/")
end InOneLine

-- a script that returns this, which has no quotes that are not its own
private function Giving pWhat
   return "return" && pWhat
end Giving

on TestTextIsCopied
   get Elsewhere("set the clipboardData[" & quote & "text" & quote & "] to " & quote & "words, caf" & quote & " & numToCodepoint(233)")
   TestAssertIs "done there", it, empty
   TestAssertIs "the text", the clipboardData["text"], "words, caf" & numToCodepoint(233)
   TestAssertIs "its keys", InOneLine(the keys of the clipboardData), "text/unicode/styles/rtf/html"
   TestAssertIs "all its keys", InOneLine(the keys of the fullClipboardData), "text"
   TestAssertIs "the keys as the system has them", KeysOfTheSystem(), "UTF8_STRING/UTF-8/text/plain;charset=utf-8/text/plain;charset=UTF-8/text/plain;charset=utf-16/STRING/TEXT/text/plain/TARGETS/MULTIPLE/TIMESTAMP"
   TestAssertIs "the clipboard", the clipboard, "text"
   set the clipboardData["text"] to "other words"
   TestAssertIs "back", Elsewhere(Giving("the clipboardData[" & quote & "text" & quote & "]")), "other words"
   TestAssertIs "the keys there", Elsewhere(Giving("the keys of the clipboardData")), "text/unicode/styles/rtf/html"
   TestAssertIs "all the keys there", Elsewhere(Giving("the keys of the fullClipboardData")), "text"
   TestAssertIs "the keys there, as the system has them", Elsewhere("local tKeys" & return & "lock clipboard" & return & "put the keys of the rawClipboardData into tKeys" & return & "unlock clipboard" & return & "return tKeys"), "UTF8_STRING/UTF-8/text/plain;charset=utf-8/text/plain;charset=UTF-8/text/plain;charset=utf-16/STRING/TEXT/text/plain/TARGETS/MULTIPLE/TIMESTAMP"
   set the clipboardData to empty
   TestAssertIs "and nothing", Elsewhere(Giving("the keys of the clipboardData")), empty
end TestTextIsCopied

on TestStyledTextIsCopied
   local tForm, tDo
   repeat for each item tForm in "html,rtf,styledText"
      put "create field " & quote & "styled" & quote & return & \
            "set the htmlText of field 1 to " & quote & "<p>some <b>bold</b> words</p>" & quote & return into tDo
      if tForm is "styledText" then
         put "set the fullClipboardData[" & quote & "styledText" & quote & "] to the styledText of field 1" after tDo
      else
         put "set the clipboardData[" & quote & tForm & quote & "] to the" && tForm & "Text of field 1" after tDo
      end if
      TestAssertIs tForm & ": done there", Elsewhere(tDo), empty
      TestAssertIs tForm & ": its keys", InOneLine(the keys of the clipboardData), "text/unicode/styles/rtf/html"
      TestAssertIs tForm & ": all its keys", InOneLine(the keys of the fullClipboardData), "text/rtftext/htmltext/styles/styledtext/rtf/html"
      TestAssertIs tForm & ": the text", the clipboardData["text"], "some bold words"
      TestAssert tForm & ": as html", the clipboardData["html"] contains "some <b>bold</b> words"
      TestAssert tForm & ": as RTF", the clipboardData["rtf"] begins with "{\rtf1"
   end repeat
end TestStyledTextIsCopied

on TestLargeTextIsCopied
   local tText
   -- (more than X takes at once: it goes in pieces)
   get Elsewhere("local tText" & return & "repeat 1800000 times" & return & "put " & quote & "0123456789" & quote & " after tText" & return & "end repeat" & return & \
         "set the clipboardData[" & quote & "text" & quote & "] to tText")
   TestAssertIs "done there", it, empty
   put the clipboardData["text"] into tText
   TestAssertIs "from there", length(tText) && char 1 to 12 of tText && char -12 to -1 of tText, "18000000 012345678901 890123456789"
   put "end" after tText
   set the clipboardData["text"] to tText
   TestAssertIs "from here", Elsewhere("local tText" & return & "put the clipboardData[" & quote & "text" & quote & "] into tText" & return & \
         "return length(tText) && char 1 to 12 of tText && char -12 to -1 of tText"), "18000003 012345678901 123456789end"
end TestLargeTextIsCopied

on TestPicturesAreCopied
   create stack "TwoPrograms"
   set the defaultStack to "TwoPrograms"
   get Elsewhere("create image" & return & "set the width of it to 4" & return & "set the height of it to 3" & return & "put it into tImage" & return & \
         "set the imageData of tImage to " & "textEncode(" & quote & "@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@" & quote & ")" & return & \
         "export tImage to tPicture as PNG" & return & "set the clipboardData[" & quote & "image" & quote & "] to tPicture")
   TestAssertIs "done there", it, empty
   TestAssertIs "its keys", InOneLine(the keys of the clipboardData), "image"
   TestAssertIs "all its keys", InOneLine(the keys of the fullClipboardData), "image/png"
   TestAssertIs "the clipboard", the clipboard, "image"
   create image "pasted"
   set the text of image "pasted" to the clipboardData["image"]
   TestAssertIs "the picture", the formattedWidth of image "pasted" && the formattedHeight of image "pasted" && byteToNum(byte 2 of the imageData of image "pasted"), "4 3 64"
   paste
   TestAssertIs "pasted", the number of images && the width of image 2 && the height of image 2, "2 4 3"
end TestPicturesAreCopied

on TestFilesAreCopied
   get Elsewhere("set the clipboardData[" & quote & "files" & quote & "] to " & quote & "/etc/hosts" & quote & " & return & " & quote & "/tmp/a file" & quote)
   TestAssertIs "done there", it, empty
   TestAssertIs "the files", InOneLine(the clipboardData["files"]), "/etc/hosts//tmp/a file"
   TestAssertIs "their keys", InOneLine(the keys of the clipboardData), "files/text"
   TestAssertIs "all their keys", InOneLine(the keys of the fullClipboardData), "text/files"
   TestAssertIs "as the system has them", FormOfTheSystem("text/uri-list"), "file:///etc/hosts" & crlf & "file:///tmp/a%20file" & crlf
   TestAssertIs "the clipboard", the clipboard, "files"
end TestFilesAreCopied

-- a script that copies these forms: each with its name and an expression
private function Copying
   local tDo, tIndex
   put "lock clipboard" & return & "set the rawClipboardData to empty" & return into tDo
   repeat with tIndex = 1 to the paramCount - 1 step 2
      put "set the rawClipboardData[" & quote & param(tIndex) & quote & "] to" && param(tIndex + 1) & return after tDo
      if tIndex is the paramCount - 1 then
         exit repeat
      end if
   end repeat
   return tDo & "unlock clipboard"
end Copying

private function Quoted pText
   return quote & pText & quote
end Quoted

-- what this program makes of it
private function Known pForms
   local tAnswer, tKey, tData
   put "has" && InOneLine(the keys of the clipboardData) into tAnswer
   repeat for each item tKey in pForms
      put the clipboardData[tKey] into tData
      if tData is not empty then
         put "; " & tKey & ":" && InOneLine(tData) after tAnswer
      end if
   end repeat
   return replaceText(tAnswer, "<font [^>]*>|</font>", empty)
end Known

on TestFormsOfTheSystem
   TestAssertIs "done there", Elsewhere(Copying("application/x-test", Quoted("raw data"), "text/html", Quoted("<p>a <i>b</i></p>"))), empty
   TestAssertIs "a form that nobody knows", FormOfTheSystem("application/x-test"), "raw data"
   TestAssertIs "the keys", KeysOfTheSystem(), "application/x-test/text/html/TARGETS/MULTIPLE/TIMESTAMP"
   TestAssertIs "what is known of them", InOneLine(the keys of the fullClipboardData) & "; " & Known("html"), "text/rtftext/htmltext/styles/styledtext/html; has text/unicode/styles/rtf/html; html: <p>a <i>b</i></p>"
   TestAssertThrow "one that is not there", "ReadFormThatIsNotThere", the long id of me, "EE_CLIPBOARD_BADREP"
   unlock clipboard
   get Elsewhere(Copying("text/plain;charset=utf-8", "textEncode(" & Quoted("words") & " & numToCodepoint(8364)," & Quoted("UTF-8") & ")"))
   TestAssertIs "text with the name that it has on Wayland", Known("text,html"), "has text/unicode/styles/rtf/html; text: words" & numToCodepoint(8364) & "; html: <p>words&euro;</p>"
   get Elsewhere(Copying("STRING", Quoted("caf") & " & numToByte(233)"))
   TestAssertIs "text in Latin 1", Known("text,html"), "has text/unicode/styles/rtf/html; text: caf" & numToCodepoint(233) & "; html: <p>caf&eacute;</p>"
   get Elsewhere(Copying("UTF8_STRING", "textEncode(" & Quoted("caf") & " & numToCodepoint(233)," & Quoted("UTF-8") & ")"))
   TestAssertIs "text in UTF-8", Known("text,html"), "has text/unicode/styles/rtf/html; text: caf" & numToCodepoint(233) & "; html: <p>caf&eacute;</p>"
   get Elsewhere(Copying("text/html", "numToByte(255) & numToByte(254) & textEncode(" & Quoted("<b>wide</b>") & "," & Quoted("UTF-16LE") & ")"))
   TestAssertIs "a page in UTF-16", Known("html"), "has text/unicode/styles/rtf/html; html: <p><b>wide</b></p>"
   get Elsewhere(Copying("text/rtf", Quoted("{\rtf1\ansi some {\b bold} words\par}")))
   TestAssertIs "RTF", Known("html"), "has text/unicode/styles/rtf/html; html: <p>some <b>bold</b> words</p>"
   get Elsewhere(Copying("text/uri-list", Quoted("# files") & " & crlf & " & Quoted("file:///etc/hosts") & " & crlf & " & Quoted("file://localhost/tmp/a%20b") & " & crlf & " & Quoted("http://example.org/") & " & crlf"))
   TestAssertIs "a list of files and pages", Known("files,text"), "has files/text; files: /etc/hosts//tmp/a b/http://example.org/; text: /etc/hosts//tmp/a b/http://example.org/"
   get Elsewhere(Copying("image/bmp", "numToByte(66) & numToByte(77) & " & Quoted("no picture")))
   TestAssertIs "what is no picture", Known("text,html,files,image"), "has "
end TestFormsOfTheSystem

on ReadFormThatIsNotThere
   lock clipboard
   get the rawClipboardData["application/x-none"]
end ReadFormThatIsNotThere

-- a place of a window that begins at this corner, to begin to drag from
private function DraggingFrom pX, pY
   return "move" && pX && pY & "; wait 20; down 1; wait 20; move" && pX + 3 && pY + 3 & "; move" && pX + 6 && pY + 6 & "; wait 150; "
end DraggingFrom

private function DroppedAt pX, pY
   return "move" && pX && pY & "; wait 150; move" && pX + 1 && pY & "; wait 150; up 1; wait 300"
end DroppedAt

private function ScriptThatGives pForms
   return "on dragStart" & return & pForms & return & "end dragStart" & return & \
         "on dragEnd" & return & "Logs " & Quoted("dragEnd") & " && the dragAction && (the dragDestination is empty)" & return & "end dragEnd"
end ScriptThatGives

private function ScriptThatTakes pForms
   local tScript, tForm
   put "on dragEnter" & return & "set the dragAction to " & Quoted("copy") & return & "end dragEnter" & return & "on dragDrop" & return & \
         "Logs " & Quoted("dragDrop") & " && (the dragSource is empty)" & return into tScript
   repeat for each item tForm in pForms
      put "Logs " & item itemOffset(tForm, "image,text,html,files,private") of "length,,,,," & "(the dragData[" & Quoted(tForm) & "])" & return after tScript
   end repeat
   return tScript & "end dragDrop"
end ScriptThatTakes

-- In both programs there is a button that gives something and one that takes it
on TestDragsBetweenPrograms
   local tForm, tForms, tTaken
   TakeMouse
   -- (what the objects here say is logged by a handler of this stack)
   start using me
   create button "giver"
   set the rect of button "giver" to 20,20,120,60
   create button "taker"
   set the rect of button "taker" to 20,100,120,140
   get Elsewhere("create button" && Quoted("giver") & return & "set the rect of it to 20,20,120,60" & return & "create button" && Quoted("taker") & return & "set the rect of it to 20,100,120,140")
   TestAssertIs "done there", it, empty
   repeat for each item tForm in "text,html,files,image,private"
      put "some text" into tTaken
      put Quoted("some text") into tForms
      switch tForm
      case "html"
         put "<p>a <b>b</b></p>" into tTaken
         put Quoted("<p>a <b>b</b></p>") into tForms
         break
      case "files"
         put "/etc/hosts//etc/a file" into tTaken
         put Quoted("/etc/hosts") & " & return & " & Quoted("/etc/a file") into tForms
         break
      case "image"
         -- (its length is what is logged)
         put length(base64Decode(kPicture)) into tTaken
         put "base64Decode(" & Quoted(kPicture) & ")" into tForms
         break
      case "private"
         -- (that is for the program that it comes from)
         put empty into tTaken
         break
      end switch
      put "set the dragData[" & Quoted(tForm) & "] to" && tForms into tForms
      set the script of button "giver" to ScriptThatGives(tForms)
      set the script of button "taker" to ScriptThatTakes(tForm)
      get InThere("giver", ScriptThatGives(tForms)) & InThere("taker", ScriptThatTakes(tForm))
      TestAssertIs tForm & ": done there", it, empty
      UseMouse DraggingFrom(150, 130) & DroppedAt(770, 220)
      TestAssertIs tForm & ": to the other program", InOneLine(WhatWasLoggedHere()) && "|" && Elsewhere("return WhatWasLogged()"), \
            "dragEnd copy true | dragDrop true, " & tTaken
      UseMouse DraggingFrom(770, 130) & DroppedAt(150, 220)
      TestAssertIs tForm & ": from the other program", InOneLine(WhatWasLoggedHere()) && "|" && Elsewhere("return WhatWasLogged()"), \
            "dragDrop true, " & tTaken & " | dragEnd copy true"
   end repeat
   -- A field takes text by itself, and moves it with the Alt key. (The keys are for the other program then, so this one has to
   -- ask which are held)
   create field "words"
   set the rect of field "words" to 20,160,220,200
   get InThere("giver", "on dragStart" & return & "set the allowableDragActions to" && Quoted("copy,move") & return & \
         "set the dragData[" & Quoted("text") & "] to" && Quoted("words") & return & "end dragStart" & return & \
         "on dragEnd" & return & "Logs the dragAction" & return & "end dragEnd")
   TestAssertIs "one for a field: done there", it, empty
   UseMouse "focus" && Elsewhere("return the windowID of this stack")
   -- (what the field may do is said here)
   set the allowableDragActions to "copy,move"
   repeat for each item tForm in "copy,move,copy"
      UseMouse DraggingFrom(770, 130) & Either(tForm is "move", "press Alt_L; ", empty) & DroppedAt(150, 280) & Either(tForm is "move", "; release Alt_L", empty)
      TestAssertIs "in a field to" && tForm, field "words" & ":" && Elsewhere("return WhatWasLogged()"), "words:" && tForm
      put empty into field "words"
   end repeat
   set the allowableDragActions to "copy"
end TestDragsBetweenPrograms

private function Either pIs, pThis, pThat
   if pIs then
      return pThis
   end if
   return pThat
end Either

-- gives a button of the other program a script
private function InThere pButton, pScript
   return Elsewhere("set the script of button" && Quoted(pButton) && "to textDecode(base64Decode(" & Quoted(replaceText(base64Encode(pScript), "\n", empty)) & "))")
end InThere

local sLogged

command Logs pWhat
   put pWhat & ", " after sLogged
end Logs

private function WhatWasLoggedHere
   local tLog
   put sLogged into tLog
   put empty into sLogged
   return char 1 to -3 of tLog
end WhatWasLoggedHere

on TestSelectionsArePasted
   local tText
   TakeMouse
   create field "text"
   set the rect of field "text" to 20,20,300,120
   put "here" into field "text"
   get Elsewhere("create field" && Quoted("text") & return & "set the rect of it to 20,20,280,120" & return & "put " & Quoted("there") & " into field 1")
   TestAssertIs "done there", it, empty
   -- (the mouse selects the line, and the middle button pastes that in the other program)
   UseMouse SelectingFrom(744, 130) & "; move 380 180; down 2; up 2; wait 300"
   TestAssertIs "what is selected there", field "text", "herethere"
   put "here" into field "text"
   UseMouse SelectingFrom(124, 130) & "; move 980 180; down 2; up 2; wait 300"
   TestAssertIs "what is selected here", Elsewhere("return field 1"), "therehere"
   select empty
   UseMouse "move 980 180; down 2; up 2; wait 300"
   TestAssertIs "and when nothing is", Elsewhere("return field 1"), "therehere"
end TestSelectionsArePasted

private function SelectingFrom pX, pY
   return "move" && pX && pY & "; wait 50; down 1; wait 20; move" && pX + 10 && pY & "; move" && pX + 120 && pY & "; wait 50; up 1; wait 100"
end SelectingFrom

-- the colour of a dot of the picture with that name
private function ColorOf pName, pX, pY
   local tStart
   put ((pY * the width of image pName) + pX) * 4 into tStart
   return byteToNum(byte tStart + 2 of the imageData of image pName) & comma & byteToNum(byte tStart + 3 of the imageData of image pName) & comma & \
         byteToNum(byte tStart + 4 of the imageData of image pName)
end ColorOf

private function PictureOf pName
   return the width of image pName & comma & the height of image pName & ":" && ColorOf(pName, 0, 0) && ColorOf(pName, the width of image pName - 1, the height of image pName - 1)
end PictureOf

-- the window of the other program is red, and has a blue part
private command PaintThem
   TakeMouse
   set the backgroundColor of stack "TwoPrograms" to "0,255,0"
   get Elsewhere("set the backgroundColor of stack" && Quoted("OtherProgram") && "to " & Quoted("255,0,0") & return & "create graphic" && Quoted("part") & return & \
         "set the filled of graphic 1 to true" & return & "set the lineSize of graphic 1 to 0" & return & "set the backgroundColor of graphic 1 to " & Quoted("0,0,255") & return & \
         "set the rect of graphic 1 to 150,150,300,300" & return & "return the windowID of stack" && Quoted("OtherProgram"))
   UseMouse "focus" && the windowId of stack "TwoPrograms"
   wait 200 milliseconds with messages
   return it
end PaintThem

on TestPicturesOfTheScreen
   local tWindow
   PaintThem
   put the result into tWindow
   import snapshot from rect "690,90,730,110"
   set the name of the last image to "both"
   TestAssertIs "a part of the screen", PictureOf("both"), "40,20: 0,0,0 255,0,0"
   import snapshot from rect "140,140,160,170" of window tWindow
   set the name of the last image to "window"
   TestAssertIs "a part of a window of the other program", PictureOf("window"), "20,30: 255,0,0 0,0,255"
   export snapshot from rect "860,240,880,260" to tWindow as PNG
   create image "exported"
   set the text of image "exported" to tWindow
   TestAssertIs "exported", PictureOf("exported"), "20,20: 255,0,0 0,0,255"
   import snapshot from rect "860,240,880,260" at size 10,5
   set the name of the last image to "small"
   TestAssertIs "smaller", PictureOf("small"), "10,5: 255,0,0 0,0,255"
end TestPicturesOfTheScreen

on TestPicturesThatTheUserDraws
   PaintThem
   KeysAndMouseMeanwhile "wait 300; move 860 240; wait 50; down 1; wait 50; move 870 250; wait 50; move 900 270; wait 100; up 1"
   import snapshot
   set the name of the last image to "drawn"
   TestAssertIs "an area", the result & ":" && PictureOf("drawn"), ": 41,31: 255,0,0 0,0,255"
   KeysAndMouseMeanwhile "wait 300; move 900 270; wait 50; down 1; wait 50; move 880 250; wait 50; move 860 240; wait 100; up 1"
   import snapshot
   set the name of the last image to "backwards"
   TestAssertIs "an area, from its end to its start", the result & ":" && PictureOf("backwards"), ": 41,31: 255,0,0 0,0,255"
   KeysAndMouseMeanwhile "wait 300; move 760 140; wait 50; down 1; wait 50; up 1"
   import snapshot
   set the name of the last image to "clicked"
   TestAssertIs "a click: the window that is there", the result & ":" && PictureOf("clicked"), ": 300,300: 255,0,0 0,0,255"
   KeysAndMouseMeanwhile "wait 300; move 1000 900; wait 50; down 1; wait 50; up 1"
   import snapshot
   set the name of the last image to "screen"
   TestAssertIs "a click where there is none: the screen", word 1 of PictureOf("screen"), item 3 of the screenRect & comma & item 4 of the screenRect & ":"
   KeysAndMouseMeanwhile "wait 300; move 860 240; down 1; move 880 260; wait 50; key Escape; wait 50; up 1"
   TestAssertThrow "none, with Escape", "DrawOnTheScreen", the long id of me, "EE_SNAPSHOT_FAILED"
end TestPicturesThatTheUserDraws

on DrawOnTheScreen
   import snapshot
end DrawOnTheScreen

on TestProgramThatCopiedEnds
   get Elsewhere("set the clipboardData[" & Quoted("text") & "] to " & Quoted("last words"))
   TestAssertIs "before", the clipboardData["text"], "last words"
   OtherProgramStop
   wait 200 milliseconds with messages
   TestAssertIs "and after", InOneLine(the keys of the clipboardData) & ";" && the clipboardData["text"], "; "
end TestProgramThatCopiedEnds

-- with a program that keeps it, which most desktops have
on TestProgramThatCopiedEndsAndItIsKept
   TakeMouse
   UseMouse "keep"
   get Elsewhere("set the clipboardData[" & Quoted("text") & "] to " & Quoted("last words"))
   TestAssertIs "before", the clipboardData["text"], "last words"
   KeysAndMouseMeanwhile "kept 1500"
   OtherProgramStop
   wait 200 milliseconds with messages
   TestAssertIs "and after", InOneLine(the keys of the clipboardData) & ";" && the clipboardData["text"], "text/unicode/styles/rtf/html; last words"
   UseMouse "wait 0"
end TestProgramThatCopiedEndsAndItIsKept
