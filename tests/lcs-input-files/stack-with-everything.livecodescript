script "StackWithEverything"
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

-- Makes a stack that has one of everything that a stack file can hold: for each
-- kind of object, one object for each of its properties, which has only that
-- one at another value than the usual, and one that has all of them. And says
-- what such a stack has, and what differs between it and what came back from
-- its file, for which it knows what the formats of stack files do not keep.
-- (tests/lcs/core/files/stack-objects saves it and reads it again in each
-- format; tests/lcs/core/engine/clipboard-objects copies and pastes it.)

constant kKinds = "button,field,graphic,image,scrollbar,player,group,EPS"

local sRefused, sPicture, sBehavior

-- Makes it, called pName, with a substack for the properties of stacks and one
-- for those of cards. pMedia is the folder with the pictures and sounds of the
-- tests (tests/lcs-input-files). Returns what this engine did not take, a line
-- each: what was set, of what, and what it said.
function MakeStackWithEverything pName, pMedia
   local tDefault, tKind, tLine, tCount, tName, tError
   put empty into sRefused
   put the defaultStack into tDefault
   lock messages
   try
      create invisible stack pName
      set the defaultStack to pName
      set the name of this card of stack pName to "Shared"
      create image "Picture"
      set the text of image "Picture" to URL ("binfile:" & pMedia & "/tiny.png")
      put the id of image "Picture" into sPicture
      create button "Behavior"
      set the script of button "Behavior" to "on aMessage" & return & "end aMessage"
      put the long id of button "Behavior" into sBehavior

      repeat for each item tKind in kKinds
         _MakeCard tKind
         _MakeControl tKind, "as it was made"
         _MakeControl tKind, "with everything"
         put 0 into tCount
         repeat for each line tLine in _Properties(tKind) & return & _ControlProperties() & return & _ObjectProperties()
            if tLine is empty then
               next repeat
            end if
            -- (the older formats have no names with other than native characters)
            add 1 to tCount
            put tCount & ":" && _LastProperty(tLine) into tName
            _MakeControl tKind, tName
            _SetProperty tLine, the long id of control (tKind && tName)
            _SetProperty tLine, the long id of control (tKind && "with everything")
         end repeat
      end repeat
      _MakeTexts
      _MakePictures pMedia
      _MakeWidgets
      _MakeShared
      _MakeCards
      _MakeStacks pName
      _MakeClips pName, pMedia
   catch tError
      put "making it: " & tError & return after sRefused
   end try
   unlock messages
   set the defaultStack to tDefault
   return sRefused
end MakeStackWithEverything

private command _MakeControl pKind, pName
   put pKind && pName into pName
   switch pKind
      case "button"
         create button pName
         break
      case "field"
         create field pName
         break
      case "graphic"
         create graphic pName
         break
      case "image"
         create image pName
         break
      case "scrollbar"
         create scrollbar pName
         break
      case "player"
         create player pName
         break
      case "group"
         create group pName
         break
      case "EPS"
         create EPS pName
         break
   end switch
end _MakeControl

-- Sets what a line of a list below has: "property=value", or several of them
-- with "|" between them, of which the last is the one that the line is for
private command _SetProperty pLine, pObject
   local tPart, tProperty, tValue, tError
   set the caseSensitive to true
   replace "PICTURE" with sPicture in pLine
   replace "BEHAVIOR" with sBehavior in pLine
   replace "LONGSCRIPT" with _LongScript() in pLine
   replace "\n" with return in pLine
   split pLine by "|"
   repeat with tPart = 1 to the number of elements of pLine
      put char 1 to offset("=", pLine[tPart]) - 1 of pLine[tPart] into tProperty
      put char offset("=", pLine[tPart]) + 1 to -1 of pLine[tPart] into tValue
      try
         if tValue begins with "{" then
            -- {key: value; key: value}
            put char 2 to -2 of tValue into tValue
            split tValue by ";" and ":"
         end if
         set the tProperty of pObject to tValue
         if the result is not empty then
            put pLine[tPart] && "of" && word 1 of pObject & ": " & the result & return after sRefused
         end if
      catch tError
         put pLine[tPart] && "of" && word 1 of pObject & ": " & line 1 of tError & return after sRefused
      end try
   end repeat
end _SetProperty

-- (a script of more than 64K has its length in another place)
private function _LongScript
   local tScript
   repeat 1000
      put "-- a line of a script that is longer than any that there was when this was made" & return after tScript
   end repeat
   return tScript
end _LongScript

private function _LastProperty pLine
   set the itemDelimiter to "|"
   put the last item of pLine into pLine
   set the itemDelimiter to "="
   return item 1 of pLine
end _LastProperty

-- (A new card has the groups in the background of the card that is open.)
private command _MakeCard pName
   go to card 1
   create card pName
end _MakeCard

-- A field for each property that a part of a text or one of its lines can have
private command _MakeTexts
   local tLine, tCount, tName, tText
   _MakeCard "text"
   put "one two three" & return & "caf" & numToCodepoint(233) && numToCodepoint(26085) & numToCodepoint(26412) \
         & tab & numToCodepoint(128512) & " four" & return & return & "five six" & return & "seven" into tText
   create field "text as it was made"
   set the text of field "text as it was made" to tText
   create field "text with everything"
   set the text of field "text with everything" to tText
   put 0 into tCount
   repeat for each line tLine in _TextProperties()
      add 1 to tCount
      put item 2 of tLine into tName
      put "text" && tCount & ":" && _LastProperty(tName) into tName
      create field tName
      set the text of field tName to tText
      _SetTextProperty tLine, the long id of field tName
      _SetTextProperty tLine, the long id of field "text with everything"
   end repeat
end _MakeTexts

-- Sets a property of a part of a text: "part,property=value"
private command _SetTextProperty pLine, pField
   local tPart, tProperty, tValue, tError
   put item 1 of pLine into tPart
   delete item 1 of pLine
   put char 1 to offset("=", pLine) - 1 of pLine into tProperty
   put char offset("=", pLine) + 1 to -1 of pLine into tValue
   try
      do "set the" && tProperty && "of" && tPart && "of" && pField && "to tValue"
      if the result is not empty then
         put pLine && "of" && tPart & ": " & the result & return after sRefused
      end if
   catch tError
      put pLine && "of" && tPart & ": " & line 1 of tError & return after sRefused
   end try
end _SetTextProperty

-- A picture of each kind of data, as large as it is and larger, alone and with
-- the colors that an object has besides those of its picture
private command _MakePictures pMedia
   local tFile, tName, tPixels
   _MakeCard "picture"
   repeat for each item tFile in "tiny.png,tiny.gif,tiny.jpg"
      create image ("picture" && tFile)
      set the text of image ("picture" && tFile) to URL ("binfile:" & pMedia & "/" & tFile)
      put "picture" && tFile && "larger, with colors" into tName
      create image tName
      set the text of image tName to URL ("binfile:" & pMedia & "/" & tFile)
      set the lockLoc of image tName to true
      set the rect of image tName to "10,20,110,130"
      set the backColor of image tName to "1,2,3"
      set the borderColor of image tName to "yellow"
      set the borderPattern of image tName to sPicture
   end repeat
   set the repeatCount of image "picture tiny.gif larger, with colors" to 5
   create image "picture of lines"
   set the text of image "picture of lines" to "<svg width=" & quote & "9" & quote && "height=" & quote & "7" & quote \
         && "xmlns=" & quote & "http://www.w3.org/2000/svg" & quote & "><rect width=" & quote & "5" & quote \
         && "height=" & quote & "3" & quote && "fill=" & quote & "#ff0000" & quote & "/></svg>"
   -- (pixels that a script made, which are kept as the engine's own data)
   repeat for each item tName in "pixels,pixels with a mask,pixels that show in part,pixels with colors,pixels half there,pixels not half there,pixels made larger"
      create image tName
      set the rect of image tName to "0,0,4,3"
      put empty into tPixels
      repeat with tAt = 1 to 12
         put numToByte(0) & numToByte(tAt * 20) & numToByte(255 - tAt) & numToByte(tAt) after tPixels
      end repeat
      set the imageData of image tName to tPixels
   end repeat
   set the maskData of image "pixels with a mask" to _Bytes("255,255,0,0,255,0,0,255,0,255,255,255")
   set the alphaData of image "pixels that show in part" to _Bytes("0,20,40,60,80,100,120,140,160,180,200,255")
   set the backColor of image "pixels with colors" to "9,8,7"
   set the topPattern of image "pixels with colors" to sPicture
   set the ink of image "pixels half there" to "blendSrcOver"
   set the blendLevel of image "pixels half there" to 50
   set the ink of image "pixels not half there" to "blendSrcOver"
   set the blendLevel of image "pixels not half there" to 40
   set the lockLoc of image "pixels made larger" to true
   set the rect of image "pixels made larger" to "10,20,50,50"
end _MakePictures

private function _Bytes pNumbers
   local tBytes, tNumber
   repeat for each item tNumber in pNumbers
      put numToByte(tNumber) after tBytes
   end repeat
   return tBytes
end _Bytes

-- A widget for each type of what a widget keeps. They are of a kind that isn't
-- there, so that they keep what they are given here.
private command _MakeWidgets
   local tStates, tName, tWidget
   _MakeCard "widget"
   put (1 is 1) into tStates["true"]
   put (1 is 2) into tStates["false"]
   put the number of items of "a,b,c" into tStates["whole"]
   put 1 / 4 into tStates["fraction"]
   put "a text, caf" & numToCodepoint(233) && numToCodepoint(26085) into tStates["text"]
   put empty into tStates["no text"]
   put numToByte(0) & numToByte(255) & numToByte(7) into tStates["data"]
   put byte 1 to 0 of numToByte(7) into tStates["no data"]
   put "x" into tStates["array"]["one"]["within another"]
   put 7 / 2 into tStates["array"]["two"]
   put "first" into tStates["list"][1]
   put numToByte(200) into tStates["list"][2]
   put the number of items of "a,b" into tStates["list"][3]
   put "a" into tStates["no array"]["x"]
   delete variable tStates["no array"]["x"]
   put "org.openxtalk.no-such-widget" into tWidget["$kind"]
   repeat for each key tName in tStates
      put empty into tWidget["$state"]
      put tStates[tName] into tWidget["$state"]["it"]
      import widget from array tWidget
      set the name of widget (the number of widgets of this card) of this card to "widget" && tName
   end repeat
   put tStates into tWidget["$state"]
   import widget from array tWidget
   set the name of widget (the number of widgets of this card) of this card to "widget with everything"
   create widget "widget as it was made" as "org.openxtalk.no-such-widget"
end _MakeWidgets

-- A group on three cards, with one of each kind of control in a group within it,
-- and with what is each card's own: the text of a field and whether a button is
-- hilited
private command _MakeShared
   local tCard, tKind
   _MakeCard "shared 1"
   create group "outer"
   set the backgroundBehavior of group "outer" to true
   create field "each card's own" in group "outer"
   create field "every card's" in group "outer"
   set the sharedText of field "every card's" to true
   create button "each card's own" in group "outer"
   set the style of button "each card's own" to "checkBox"
   set the sharedHilite of button "each card's own" to false
   create button "every card's" in group "outer"
   set the style of button "every card's" to "checkBox"
   create group "inner" in group "outer"
   repeat for each item tKind in kKinds
      do "create" && tKind && quote & "within" & quote && "in group" && quote & "inner" & quote
   end repeat
   repeat with tCard = 2 to 3
      create card ("shared" && tCard)
      if there is not a group "outer" of this card then
         place group "outer" onto this card
      end if
   end repeat
   repeat with tCard = 1 to 3
      go to card ("shared" && tCard)
      put "of card" && tCard into field "each card's own"
      set the textStyle of word tCard of field "each card's own" to "bold"
      set the hilited of button "each card's own" to (tCard is 2)
   end repeat
   put "of all" into field "every card's"
   set the hilited of button "every card's" to true
end _MakeShared

-- A card for each property of a card
private command _MakeCards
   local tLine, tCount, tName, tAll
   _MakeCard "card as it was made"
   _MakeCard "card with everything"
   put the long id of this card into tAll
   put 0 into tCount
   repeat for each line tLine in _CardProperties() & return & _ObjectProperties()
      add 1 to tCount
      put "card" && tCount & ":" && _LastProperty(tLine) into tName
      _MakeCard tName
      _SetProperty tLine, the long id of this card
      _SetProperty tLine, tAll
   end repeat
end _MakeCards

-- And a substack for each property of a stack
private command _MakeStacks pMain
   local tLine, tCount, tName, tAll
   put _MakeStack(pMain, "stack as it was made") into tName
   put _MakeStack(pMain, "stack with everything") into tAll
   put 0 into tCount
   repeat for each line tLine in _StackProperties() & return & _ObjectProperties() & return & "cantModify=true"
      add 1 to tCount
      put _MakeStack(pMain, "stack" && tCount & ":" && _LastProperty(tLine)) into tName
      _SetProperty tLine, tName
      _SetProperty tLine, tAll
   end repeat
   set the defaultStack to pMain
end _MakeStacks

private function _MakeStack pMain, pName
   create invisible stack pName
   set the mainStack of stack pName to pMain
   return the long id of stack pName
end _MakeStack

private command _MakeClips pName, pMedia
   import audioClip from file (pMedia & "/testBlankAudio.wav")
   set the name of the last audioClip of stack pName to "a sound"
   set the playLoudness of audioClip "a sound" of stack pName to 44
   set the altId of audioClip "a sound" of stack pName to 77
   import videoClip from file (pMedia & "/testBlankVideo.mpeg")
   set the name of the last videoClip of stack pName to "a film"
   set the frameRate of videoClip "a film" of stack pName to 12
   set the scale of videoClip "a film" of stack pName to 2.5
   set the dontRefresh of videoClip "a film" of stack pName to true
end _MakeClips

-- What every object has
private function _ObjectProperties
   return "altId=77" & return & \
         "backColor=10,20,30" & return & \
         "foreColor=yellow" & return & \
         "borderColor=#102030" & return & \
         "topColor=200,0,0" & return & \
         "bottomColor=0,200,0" & return & \
         "shadowColor=0,0,200" & return & \
         "focusColor=1,2,3" & return & \
         "hiliteColor=magenta" & return & \
         "backPattern=PICTURE" & return & \
         "forePattern=PICTURE" & return & \
         "borderPattern=PICTURE" & return & \
         "topPattern=PICTURE" & return & \
         "bottomPattern=PICTURE" & return & \
         "shadowPattern=PICTURE" & return & \
         "focusPattern=PICTURE" & return & \
         "hilitePattern=PICTURE" & return & \
         "behavior=BEHAVIOR" & return & \
         "textFont=Courier" & return & \
         "textSize=19" & return & \
         "textStyle=bold,italic" & return & \
         "theme=legacy" & return & \
         "script=on aMessage\n   -- caf" & numToCodepoint(233) && numToCodepoint(26085) & "\nend aMessage"
end _ObjectProperties

-- What every control has besides
private function _ControlProperties
   return "blendLevel=40" & return & \
         "borderWidth=5" & return & \
         "cantSelect=true" & return & \
         "colorOverlay={color:10,20,30;opacity:200}" & return & \
         "disabled=true" & return & \
         "dropShadow={color:255,0,0;distance:7;angle:30}" & return & \
         "innerGlow={color:1,2,3;size:9}" & return & \
         "innerShadow={color:0,255,0;spread:20}" & return & \
         "outerGlow={color:0,0,255;range:90}" & return & \
         "ink=blendDstOver" & return & \
         "ink=srcAnd" & return & \
         "layerMode=dynamic" & return & \
         "lockLoc=true" & return & \
         "opaque=false" & return & \
         "opaque=true" & return & \
         "rect=10,20,133,144" & return & \
         "shadow=true" & return & \
         "shadowOffset=7" & return & \
         "showBorder=true" & return & \
         "showBorder=false" & return & \
         "showFocusBorder=false" & return & \
         "threeD=false" & return & \
         "toolTip=a tip, caf" & numToCodepoint(233) && numToCodepoint(26085) & return & \
         "traversalOn=true" & return & \
         "traversalOn=false" & return & \
         "visible=false"
end _ControlProperties

-- What each kind has besides (an EPS object has nothing of its own)
private function _Properties pKind
   switch pKind
      case "button"
         return "accelKey=F5" & return & \
               "accelMods=control,shift" & return & \
               "accelText=Ctrl+F5" & return & \
               "armBorder=false" & return & \
               "armedIcon=1001" & return & \
               "armFill=true" & return & \
               "autoArm=true" & return & \
               "autoHilite=false" & return & \
               "default=true" & return & \
               "disabledIcon=1002" & return & \
               "family=3" & return & \
               "hiliteBorder=false" & return & \
               "hilited=true" & return & \
               "hiliteFill=false" & return & \
               "hiliteIcon=1003" & return & \
               "hoverIcon=1004" & return & \
               "icon=1005" & return & \
               "visitedIcon=1006" & return & \
               "iconGravity=topLeft" & return & \
               "label=caf" & numToCodepoint(233) & return & \
               "label=" & numToCodepoint(26085) & numToCodepoint(26412) & return & \
               "textFont=Helvetica|textSize=23|textStyle=underline|label=" & numToCodepoint(26085) & return & \
               "labelWidth=33" & return & \
               "margins=9" & return & \
               "margins=1,2,3,4" & return & \
               "menuLines=7" & return & \
               "menuMode=pulldown" & return & \
               "menuMode=popup" & return & \
               "menuMode=option" & return & \
               "menuMode=comboBox" & return & \
               "menuMode=cascade" & return & \
               "menuMode=tabbed" & return & \
               "menuMouseButton=3" & return & \
               "menuName=a panel" & return & \
               "mnemonic=2" & return & \
               "script=LONGSCRIPT" & return & \
               "sharedHilite=false" & return & \
               "showHilite=true" & return & \
               "showIcon=true" & return & \
               "showName=false" & return & \
               "style=transparent" & return & \
               "style=opaque" & return & \
               "style=rectangle" & return & \
               "style=roundRect" & return & \
               "style=shadow" & return & \
               "style=checkBox" & return & \
               "style=radioButton" & return & \
               "style=oval" & return & \
               "style=menu" & return & \
               "text=one\ntwo\n" & numToCodepoint(26085) & return & \
               "textAlign=right"
      case "field"
         return "autoHilite=false" & return & \
               "autoTab=true" & return & \
               "cursorMovement=visual" & return & \
               "dontSearch=true" & return & \
               "dontWrap=true" & return & \
               "firstIndent=11" & return & \
               "fixedLineHeight=false" & return & \
               "hGrid=true" & return & \
               "hScrollbar=true" & return & \
               "hScrollbar=true|scrollbarWidth=17" & return & \
               "keyboardType=numeric" & return & \
               "returnKeyType=done" & return & \
               "htmlText=<p>one <b>two</b> <a href=" & quote & "there" & quote & ">three</a></p><p align=" & quote & "center" & quote & ">caf&eacute; &#26085;</p>" & return & \
               "listBehavior=true" & return & \
               "lockText=true" & return & \
               "margins=9" & return & \
               "margins=1,2,3,4" & return & \
               "multipleHilites=true" & return & \
               "noncontiguousHilites=true" & return & \
               "vScrollbar=true|scrollbarWidth=17" & return & \
               "sharedText=true" & return & \
               "showLines=true" & return & \
               "style=transparent" & return & \
               "style=opaque" & return & \
               "style=shadow" & return & \
               "style=scrolling" & return & \
               "tabStops=20,50,90" & return & \
               "tabStops=20,50,90|tabAlign=right,center,left" & return & \
               "text=one\ntwo\n\nfour" & return & \
               "textAlign=center" & return & \
               "textDirection=rtl" & return & \
               "textHeight=31" & return & \
               "threeDHilite=true" & return & \
               "toggleHilites=true" & return & \
               "vGrid=true" & return & \
               "vScrollbar=true"
      case "graphic"
         return "angle=30" & return & \
               "antialiased=false" & return & \
               "style=oval|arcAngle=200" & return & \
               "style=line|arrowSize=9" & return & \
               "capStyle=butt" & return & \
               "capStyle=square" & return & \
               "dashes=3,4,5" & return & \
               "dontResize=true" & return & \
               "endArrow=true" & return & \
               "filled=true" & return & \
               "fillGradient={type:linear;ramp:0.00000,255,0,0/1.00000,0,0,255;from:10,20;to:90,20;via:10,80}" & return & \
               "strokeGradient={type:radial;ramp:0.00000,0,255,0/1.00000,0,0,0;mirror:true;repeat:3}" & return & \
               "fillRule=evenOdd" & return & \
               "fillRule=nonZero" & return & \
               "joinStyle=miter" & return & \
               "joinStyle=bevel" & return & \
               "label=caf" & numToCodepoint(233) & return & \
               "label=" & numToCodepoint(26085) & numToCodepoint(26412) & return & \
               "textFont=Helvetica|textSize=25|textStyle=underline|label=" & numToCodepoint(26085) & return & \
               "lineSize=6" & return & \
               "margins=9" & return & \
               "margins=1,2,3,4" & return & \
               "style=polygon|markerDrawn=true" & return & \
               "style=polygon|markerFilled=true" & return & \
               "style=polygon|markerLineSize=4" & return & \
               "style=polygon|markerPoints=1,2\n5,6\n9,2" & return & \
               "miterLimit=3.5" & return & \
               "style=regular|polySides=7" & return & \
               "roundEnds=false" & return & \
               "style=roundRect|roundRadius=33" & return & \
               "showName=true" & return & \
               "style=oval|startAngle=45" & return & \
               "startArrow=true" & return & \
               "style=line" & return & \
               "style=oval" & return & \
               "style=curve" & return & \
               "style=regular" & return & \
               "style=roundRect" & return & \
               "style=polygon" & return & \
               "style=curve|points=10,10\n90,20\n50,80" & return & \
               "style=line|points=10,10\n90,20" & return & \
               "style=polygon|points=10,10\n90,20\n\n50,80\n10,10"
      case "image"
         return "alwaysBuffer=true" & return & \
               "angle=90" & return & \
               "centerRect=1,1,2,2" & return & \
               "constantMask=true" & return & \
               "dontDither=true" & return & \
               "filename=no such picture.png" & return & \
               "hotSpot=3,4" & return & \
               "palindromeFrames=true" & return & \
               "repeatCount=5" & return & \
               "resizeQuality=best" & return & \
               "resizeQuality=good"
      case "scrollbar"
         return "endValue=300|lineInc=3|pageInc=30" & return & \
               "lineInc=3" & return & \
               "numberFormat=0.00" & return & \
               "pageInc=30" & return & \
               "showValue=true" & return & \
               "startValue=100" & return & \
               "style=scale" & return & \
               "style=progress" & return & \
               "thumbPosition=12" & return & \
               "thumbSize=77"
      case "player"
         return "alwaysBuffer=true" & return & \
               "callbacks=100,aMessage\n200,anotherMessage" & return & \
               "endTime=900" & return & \
               "filename=no such film.mp4" & return & \
               "looping=true" & return & \
               "playRate=2" & return & \
               "playSelection=true" & return & \
               "showBadge=true" & return & \
               "showController=true" & return & \
               "showSelection=true" & return & \
               "startTime=100"
      case "group"
         return "backgroundBehavior=true" & return & \
               "boundingRect=5,6,205,206" & return & \
               "cantDelete=true" & return & \
               "clipsToRect=true" & return & \
               "dontSearch=true" & return & \
               "hScrollbar=true" & return & \
               "hScrollbar=true|scrollbarWidth=17" & return & \
               "label=caf" & numToCodepoint(233) & return & \
               "label=" & numToCodepoint(26085) & numToCodepoint(26412) & return & \
               "textFont=Helvetica|textSize=27|textStyle=underline|label=" & numToCodepoint(26085) & return & \
               "margins=9" & return & \
               "margins=1,2,3,4" & return & \
               "radioBehavior=false" & return & \
               "vScrollbar=true|scrollbarWidth=17" & return & \
               "selectGroupedControls=false" & return & \
               "sharedBehavior=true" & return & \
               "showName=true" & return & \
               "tabGroupBehavior=true" & return & \
               "unboundedHScroll=true" & return & \
               "unboundedVScroll=true" & return & \
               "vScrollbar=true"
   end switch
end _Properties

private function _CardProperties
   return "blendLevel=40" & return & \
         "borderWidth=5" & return & \
         "cantDelete=true" & return & \
         "dontSearch=true" & return & \
         "ink=srcAnd" & return & \
         "mark=true" & return & \
         "shadowOffset=7" & return & \
         "showBorder=true" & return & \
         "threeD=false"
end _CardProperties

private function _StackProperties
   return "alwaysBuffer=true" & return & \
         "blendLevel=40" & return & \
         "cantAbort=true" & return & \
         "cantDelete=true" & return & \
         "decorations=title,close" & return & \
         "decorations=title,menu,minimize,maximize,close,metal,noShadow" & return & \
         "destroyStack=true" & return & \
         "destroyWindow=true" & return & \
         "dynamicPaths=true" & return & \
         "editMenus=true" & return & \
         "externals=no such external\nnor this one" & return & \
         "formatForPrinting=true" & return & \
         "fullscreenMode=letterbox" & return & \
         "hcAddressing=true" & return & \
         "icon=1009" & return & \
         "linkColor=1,2,3" & return & \
         "linkHiliteColor=yellow" & return & \
         "linkVisitedColor=#112233" & return & \
         "liveResizing=false" & return & \
         "maxHeight=900" & return & \
         "maxWidth=800" & return & \
         "menubar=a menu" & return & \
         "metal=true" & return & \
         "minHeight=77" & return & \
         "minWidth=88" & return & \
         "rect=30,40,333,444" & return & \
         "resizable=false" & return & \
         "scaleFactor=2" & return & \
         "shadow=false" & return & \
         "stackFiles=one,one.livecode\ntwo,a folder/two.livecode" & return & \
         "startUpIconic=true" & return & \
         "style=palette" & return & \
         "style=modal" & return & \
         "style=modeless" & return & \
         "systemWindow=true" & return & \
         "title=caf" & numToCodepoint(233) & return & \
         "title=" & numToCodepoint(26085) & numToCodepoint(26412) & return & \
         "underlineLinks=false" & return & \
         "windowManagerPlace=true" & return & \
         "windowShape=PICTURE"
end _StackProperties

private function _TextProperties
   return "word 1 of line 1,textFont=Courier" & return & \
         "word 1 of line 1,textSize=21" & return & \
         "word 2 of line 1,textStyle=bold" & return & \
         "word 2 of line 1,textStyle=italic,underline" & return & \
         "word 3 of line 1,textStyle=strikeout,box" & return & \
         "word 3 of line 1,textStyle=threeDBox" & return & \
         "word 3 of line 1,textStyle=condensed" & return & \
         "word 3 of line 1,textStyle=expanded" & return & \
         "word 2 of line 1,textShift=-4" & return & \
         "word 1 of line 2,textColor=200,0,0" & return & \
         "word 2 of line 2,textColor=yellow" & return & \
         "word 2 of line 2,backgroundColor=0,200,0" & return & \
         "word 3 of line 2,backgroundColor=magenta" & return & \
         "word 4 of line 2,linkText=somewhere" & return & \
         "word 4 of line 2,textStyle=link" & return & \
         "char 2 of line 4,imageSource=1001" & return & \
         "char 3 of line 4,imageSource=no such picture.png" & return & \
         "word 1 of line 4,metadata=caf" & numToCodepoint(233) && numToCodepoint(26085) & return & \
         "word 2 of line 4,flagged=true" & return & \
         "line 1,textAlign=center" & return & \
         "line 2,textAlign=justify" & return & \
         "line 4,textAlign=right" & return & \
         "line 1,listStyle=disc" & return & \
         "line 2,listStyle=decimal" & return & \
         "line 2,listDepth=3" & return & \
         "line 2,listIndex=7" & return & \
         "line 2,listIndent=33" & return & \
         "line 4,listStyle=skip" & return & \
         "line 1,firstIndent=11" & return & \
         "line 1,leftIndent=22" & return & \
         "line 1,rightIndent=33" & return & \
         "line 1,spaceAbove=5" & return & \
         "line 1,spaceBelow=6" & return & \
         "line 2,tabStops=20,60" & return & \
         "line 2,tabAlign=right,center" & return & \
         "line 1,backgroundColor=1,2,3" & return & \
         "line 2,borderWidth=2" & return & \
         "line 2,borderColor=3,2,1" & return & \
         "line 4,padding=4" & return & \
         "line 1,hGrid=true" & return & \
         "line 1,vGrid=true" & return & \
         "line 1,dontWrap=true" & return & \
         "line 5,invisible=true" & return & \
         "line 4,metadata=caf" & numToCodepoint(233) && numToCodepoint(26085)
end _TextProperties

-- What there is to see of such a stack: an array of its objects by name, each
-- with its properties, "kind" (button, card, ...) and "of card", which is what it
-- has for that card: the text of a field, whether a button is hilited. (An object
-- of a group that is on several cards is there once for each.)
function WhatAStackHas pStack
   local tHas, tCard, tControl, tName, tClip
   repeat for each line tName in pStack & return & the substacks of stack pStack
      put the properties of stack tName into tHas[tName]
      put "stack" into tHas[tName]["kind"]
      put the script of stack tName into tHas[tName]["script"]
      -- (where it was read from is not in the file)
      delete variable tHas[tName]["fileName"]
      put the number of cards of stack tName into tHas[tName]["cards"]
   end repeat
   repeat with tCard = 1 to the number of cards of stack pStack
      put the short name of card tCard of stack pStack into tName
      put WhatACardHas(pStack, tCard) into tHas[tName]
      repeat with tControl = 1 to the number of controls of card tCard of stack pStack
         _AddControl pStack, tCard, tControl, tHas
      end repeat
   end repeat
   repeat with tClip = 1 to the number of audioClips of stack pStack
      put the properties of audioClip tClip of stack pStack into tHas["audioClip" && tClip]
      put the name of audioClip tClip of stack pStack into tHas["audioClip" && tClip]["name"]
      put "audioClip" into tHas["audioClip" && tClip]["kind"]
   end repeat
   repeat with tClip = 1 to the number of videoClips of stack pStack
      put the properties of videoClip tClip of stack pStack into tHas["videoClip" && tClip]
      put the name of videoClip tClip of stack pStack into tHas["videoClip" && tClip]["name"]
      put "videoClip" into tHas["videoClip" && tClip]["kind"]
   end repeat
   return tHas
end WhatAStackHas

private command _AddControl pStack, pCard, pControl, @xHas
   local tHas, tCard, tName
   put WhatAControlHas(pStack, pCard, pControl) into tHas
   put the short name of card pCard of stack pStack into tCard
   put tHas["name"] into tName
   if tName is among the keys of xHas or tCard begins with "shared" then
      put tCard & ":" && tHas["kind"] && tName into tName
   end if
   put tHas into xHas[tName]
end _AddControl

-- The same of one card
function WhatACardHas pStack, pCard
   local tHas
   put the properties of card pCard of stack pStack into tHas
   put "card" into tHas["kind"]
   put the short name of card pCard of stack pStack into tHas["name"]
   put the script of card pCard of stack pStack into tHas["script"]
   put the number of controls of card pCard of stack pStack into tHas["controls"]
   return tHas
end WhatACardHas

-- And of one control, by the numbers of its card and of itself there. (The
-- long id of an object of a shared group names the card that is open, so what is
-- a card's own has to be asked for by number.)
function WhatAControlHas pStack, pCard, pControl
   local tHas, tObject, tKind, tProperty, tWidget
   put the long id of control pControl of card pCard of stack pStack into tObject
   put word 1 of tObject into tKind
   put the properties of tObject into tHas
   put tKind into tHas["kind"]
   put the short name of tObject into tHas["name"]
   put the script of tObject into tHas["script"]
   switch tKind
      case "field"
         delete variable tHas["htmlText"]
         put the styledText of control pControl of card pCard of stack pStack into tHas["of card"]
         break
      case "button"
         delete variable tHas["hilited"]
         put the hilited of control pControl of card pCard of stack pStack into tHas["of card"]
         break
      case "group"
         delete variable tHas["hilitedButton"]
         put the hilitedButton of control pControl of card pCard of stack pStack into tHas["of card"]
         break
      case "widget"
         do "export" && tObject && "to array tWidget"
         put tWidget["$kind"] into tHas["widget's kind"]
         put _Described(tWidget["$state"]) into tHas["state"]
         break
      case "image"
         repeat for each item tProperty in "imageData,maskData,alphaData,text"
            put base64Encode(md5Digest(the tProperty of tObject)) into tHas[tProperty]
         end repeat
         break
   end switch
   return tHas
end WhatAControlHas

-- A value as text, with its type
private function _Described pValue
   local tKeys, tKey, tText
   if pValue is strictly an array then
      put the keys of pValue into tKeys
      sort lines of tKeys
      repeat for each line tKey in tKeys
         put tKey & ":" && _Described(pValue[tKey]) & "; " after tText
      end repeat
      return "{" & tText & "}"
   else if pValue is strictly nothing then
      return "nothing"
   else if pValue is strictly a boolean then
      return "boolean" && pValue
   else if pValue is strictly an integer then
      return "whole number" && pValue
   else if pValue is strictly a real then
      return "number" && pValue
   else if pValue is strictly a binary string then
      return "data" && base64Encode(pValue)
   end if
   return "text" && pValue
end _Described

-- What differs between the stack as it was made (pMade) and as it came back from
-- a file of version pFormat, but for what the file is not said to keep: a line
-- each. xNotKept is the list for that version, of which is taken out what is found.
function WhatDiffers pFormat, pMade, pRead, @xNotKept
   local tObject, tKind, tProperty, tMade, tRead, tLine, tBack, tDifferences
   repeat for each key tObject in pMade
      put pMade[tObject]["kind"] into tKind
      if tKind is "widget" and pFormat < 8 and pRead[tObject] is not an array then
         -- (there were none before)
         next repeat
      end if
      repeat for each key tProperty in pMade[tObject]
         put pMade[tObject][tProperty] into tMade
         put pRead[tObject][tProperty] into tRead
         if tKind is "field" and tProperty is "of card" then
            put _Joined(_StyledTextIn(pFormat, tMade)) into tMade
            put _Joined(tRead) into tRead
         end if
         if _Same(tMade, tRead) then
            next repeat
         end if
         put tKind into tLine
         if xNotKept[tKind][tProperty] is not an array then
            put "control" into tLine
         end if
         put tRead into tBack
         if tBack is empty then
            put "nothing" into tBack
         else if tMade is not an array and tBack is _Native(tMade) then
            put "native" into tBack
         else if tProperty is "boundingRect" and the number of items of tBack is 4 then
            -- (where it is depends on how high the group's name is, in a font of the platform)
            put item 3 of tBack - item 1 of tBack && "by" && item 4 of tBack - item 2 of tBack into tBack
         end if
         if tBack is not an array and tBack is among the keys of xNotKept[tLine][tProperty] then
            put false into xNotKept[tLine][tProperty][tBack]
         else
            put tObject & ", the" && tProperty & ": <" & tMade & "> came back as <" & tRead & ">" & return after tDifferences
         end if
      end repeat
   end repeat
   repeat for each key tObject in pRead
      if pMade[tObject] is not an array then
         put tObject && "was not there before" & return after tDifferences
      end if
   end repeat
   return tDifferences
end WhatDiffers

-- The list for a file of version pFormat: [kind][property][what comes back]
function WhatAFileDoesNotKeep pFormat
   local tList, tLine, tBack, tOne
   repeat for each line tLine in _NotKept()
      if word 1 of tLine is "never" or word 1 of tLine > pFormat then
         put char offset(":", tLine) + 2 to -1 of tLine into tBack
         replace " or " with return in tBack
         put char 1 to offset(":", tLine) - 1 of tLine into tLine
         if tBack is empty then
            put true into tList[word 2 of tLine][word 3 of tLine]["nothing"]
         end if
         repeat for each line tOne in tBack
            put true into tList[word 2 of tLine][word 3 of tLine][tOne]
         end repeat
      end if
   end repeat
   return tList
end WhatAFileDoesNotKeep

-- What a file does not keep, a line each: the first version of the format that
-- keeps it ("never" when none does), the kind of object ("control" for each kind
-- of those), the property and, after the colon, what comes back in its place:
-- nothing, or "native" for a text in the platform's own 256 characters, with
-- question marks for the others.
private function _NotKept
   local tList, tProperty
   put "never field cursorMovement: default" & return & \
         "never image repeatCount: 0 or -1" & return & \
         "never stack editMenus: false" & return & \
         "never stack fullscreenMode:" & return & \
         "never stack scaleFactor: 1" & return into tList

   -- A group is saved as it is before it scrolls, and is as large as what is in it.
   put "never group hScroll: 0" & return & \
         "never group vScroll: 0" & return & \
         "never group boundingRect: 200 by 200" & return after tList

   -- A graphic keeps what its style has, and a stack its limits only when it
   -- can be resized.
   put "never graphic arcAngle: 360" & return & \
         "never graphic polySides: 4" & return & \
         "never graphic roundRadius: 15" & return & \
         "never graphic startAngle: 0" & return & \
         "never stack maxHeight: 65535" & return & \
         "never stack maxWidth: 65535" & return & \
         "never stack minHeight: 32" & return & \
         "never stack minWidth: 32" & return after tList

   -- What a scrollbar moves by is in the file as a number of steps, of which its
   -- range has 65535. The rest is cut off. (What becomes of a number that is
   -- larger than the range is not the same on every platform, so none here is.)
   -- When a scrollbar has one of startValue, endValue and numberFormat, all three
   -- are in the file, and an endValue that is empty there is read as 0, where it is
   -- 65535 in memory. That stays: a thumbSize of 0 is what lets the thumb move when
   -- a script then sets the endValue alone (the test of scrollbars in stack-objects).
   put "never scrollbar lineInc: 4 or 0 or -0.781262" & return & \
         "never scrollbar pageInc: 0 or -12.518502" & return & \
         "never scrollbar thumbSize: 0 or -12.518502" & return after tList

   -- The older formats have one list of colors and one of patterns for an image,
   -- and its picture's colors are in it. The later ones have a second, for the
   -- image's own.
   repeat for each item tProperty in "backColor,foreColor,borderColor,topColor,bottomColor,shadowColor,focusColor,hiliteColor"
      put "2.7 image" && tProperty & ":" & return after tList
   end repeat
   repeat for each item tProperty in "backPattern,forePattern,borderPattern,topPattern,bottomPattern,shadowPattern,focusPattern,hilitePattern"
      put "2.7 image" && tProperty & ":" & return after tList
   end repeat

   -- (labels and the texts of buttons are kept)
   put "7.0 control script: native" & return & \
         "7.0 card script: native" & return & \
         "7.0 stack script: native" & return & \
         "5.5 control toolTip: native" & return & \
         "5.5 stack title: native" & return after tList

   -- (the card of the widgets)
   put "8.0 card controls: 0" & return after tList

   put "2.7 control blendLevel: 0" & return & \
         "2.7 card blendLevel: 0" & return & \
         "2.7 stack blendLevel: 0" & return & \
         "2.7 card ink: srcCopy" & return & \
         "2.7 control ink: srcCopy" & return & \
         "2.7 image ink: srcCopy or blend" & return & \
         "2.7 button hoverIcon: 0" & return & \
         "2.7 button iconGravity:" & return & \
         "2.7 field textDirection: auto" & return & \
         "2.7 graphic antialiased: false" & return & \
         "2.7 graphic fillGradient:" & return & \
         "2.7 graphic strokeGradient:" & return & \
         "2.7 graphic margins: 4" & return & \
         "2.7 graphic miterLimit: 10" & return & \
         "2.7 group clipsToRect: false" & return & \
         "2.7 image centerRect:" & return & \
         "2.7 image resizeQuality: normal" & return after tList
   return tList
end _NotKept

private function _Same pOne, pOther
   if pOne is pOther then
      return true
   end if
   if pOne is an array or pOther is an array then
      return false
   end if
   -- (numbers of a scrollbar are in the file as text, rounded)
   return pOne is a number and pOther is a number and abs(pOne - pOther) <= 0.001 * abs(pOther) + 0.00001
end _Same

-- (what a character is that is not one of the platform's own: "?")
private function _Native pText
   return textDecode(textEncode(pText, "native"), "native")
end _Native

-- A field's text as a file of version pFormat keeps it: what goes with a run
-- or a paragraph is native before 7.0, and paragraphs have nothing of their own
-- before 5.5
private function _StyledTextIn pFormat, pText
   local tParagraph, tRun
   if pFormat >= 7 then
      return pText
   end if
   repeat for each key tParagraph in pText
      if pFormat < 5.5 then
         delete variable pText[tParagraph]["style"]
         delete variable pText[tParagraph]["metadata"]
      else if pText[tParagraph]["metadata"] is not empty then
         put _Native(pText[tParagraph]["metadata"]) into pText[tParagraph]["metadata"]
      end if
      repeat for each key tRun in pText[tParagraph]["runs"]
         if pFormat < 5.5 then
            delete variable pText[tParagraph]["runs"][tRun]["metadata"]
         else if pText[tParagraph]["runs"][tRun]["metadata"] is not empty then
            put _Native(pText[tParagraph]["runs"][tRun]["metadata"]) into pText[tParagraph]["runs"][tRun]["metadata"]
         end if
      end repeat
   end repeat
   return pText
end _StyledTextIn

-- A field's text with those of its runs in one that differ in nothing, without
-- what is there and empty
private function _Joined pText
   local tParagraph, tRun, tRuns, tLast, tJoined, tProperty
   repeat with tParagraph = 1 to the number of elements of pText
      repeat for each key tProperty in pText[tParagraph]["style"]
         put pText[tParagraph]["style"][tProperty] into tJoined[tParagraph]["style"][tProperty]
      end repeat
      if pText[tParagraph]["metadata"] is not empty then
         put pText[tParagraph]["metadata"] into tJoined[tParagraph]["metadata"]
      end if
      put pText[tParagraph]["runs"] into tRuns
      put 0 into tLast
      repeat with tRun = 1 to the number of elements of tRuns
         if tLast > 0 and _Same(tRuns[tRun]["style"], tJoined[tParagraph]["runs"][tLast]["style"]) \
               and tRuns[tRun]["metadata"] is tJoined[tParagraph]["runs"][tLast]["metadata"] then
            put tRuns[tRun]["text"] after tJoined[tParagraph]["runs"][tLast]["text"]
         else
            add 1 to tLast
            repeat for each key tProperty in tRuns[tRun]
               if tRuns[tRun][tProperty] is an array or tRuns[tRun][tProperty] is not empty then
                  put tRuns[tRun][tProperty] into tJoined[tParagraph]["runs"][tLast][tProperty]
               end if
            end repeat
         end if
      end repeat
   end repeat
   return tJoined
end _Joined
