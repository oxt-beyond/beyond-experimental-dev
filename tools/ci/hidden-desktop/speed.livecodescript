script "WindowSpeed"
/* For this branch only: how long the things take that an app with windows does all the
time, in microseconds for each. Written as "name<tab>microseconds" to the file OXT_OUT. */
local sCount, sWanted, sDone, sStart, sOut, sName, sList, sBest, sRound, sTimes
constant kActions = "message,dispatched,waited,idle turn,window,hidden window,palette,moved window,sized window,moved button,button text,hilite,field text,typed,styled text,scrolled,new control,card,lock screen,snapshot,image,menu,colours,tooltip,mouse,mouse button,screens,effect,graphic,timer,title"

on startup
   send "goOn" to me in 50 milliseconds
end startup

on goOn
   local i
   create stack "Speed"
   set the destroyStack of stack "Speed" to true
   set the rect of stack "Speed" to 60,60,660,460
   set the defaultStack to "Speed"
   create button "One"
   set the rect of button "One" to 20,20,140,44
   create field "Text"
   set the rect of field "Text" to 20,60,320,360
   repeat with i = 1 to 200
      put "This is line" && i && "of a text with some words in it" & return after field "Text"
   end repeat
   create graphic "Shape"
   set the style of graphic "Shape" to "oval"
   set the filled of graphic "Shape" to true
   set the rect of graphic "Shape" to 340,60,440,160
   create image "Picture"
   set the width of image "Picture" to 100
   set the height of image "Picture" to 100
   set the topLeft of image "Picture" to 340,180
   create button "Menu"
   set the style of button "Menu" to "menu"
   set the menuMode of button "Menu" to "option"
   set the text of button "Menu" to "One" & return & "Two" & return & "Three"
   set the rect of button "Menu" to 160,20,280,44
   create card
   create button "Other"
   go to card 1 of stack "Speed"
   create stack "Second"
   set the rect of stack "Second" to 700,100,900,250
   set the destroyStack of stack "Second" to false
   set the destroyWindow of stack "Second" to true
   close stack "Second"
   set the defaultStack to "Speed"
   put kActions into sList
   wait 300 milliseconds with messages
   nextAction
end goOn

on nextAction
   if sList is empty then
      open file $OXT_OUT for write
      write sOut & "DONE" & return to file $OXT_OUT
      close file $OXT_OUT
      quit 0
      exit nextAction
   end if
   put item 1 of sList into sName
   delete item 1 of sList
   put 1 into sTimes
   put 0 into sRound
   put empty into sBest
   measure
end nextAction

-- Twice as often until it takes long enough, then five times
command measure
   local tStart, tTook
   if sName is among the items of "message,idle turn,timer" then
      put 0 into sDone
      put the long milliseconds into sStart
      if sName is "message" then
         send "oneMessage" to me in 0 milliseconds
      else if sName is "timer" then
         send "oneMessage" to me in 1 millisecond
      else
         send "oneTurn" to me in 0 milliseconds
      end if
      exit measure
   end if
   put the long milliseconds into tStart
   try
      dispatch "do_" & replaceText(sName, " ", "_") with sTimes
   catch tStart
      put sName & tab & "error" && line 1 of tStart & return after sOut
      send "nextAction" to me in 0 milliseconds
      exit measure
   end try
   if it is not "handled" then
      put sName & tab & "error" && it & return after sOut
      send "nextAction" to me in 0 milliseconds
      exit measure
   end if
   measured the long milliseconds - tStart
end measure

command measured pTook
   -- (a window manager on Linux still works on thousands of titles when the next engine has
   -- begun, and answers it too late)
   if pTook < 60 and sRound is 0 and sTimes < 1000000 and (sName is not "title" or sTimes < 200) then
      multiply sTimes by 2
   else
      add 1 to sRound
      if sBest is empty or pTook < sBest then put pTook into sBest
      if sRound >= 5 then
         put sName & tab & round(sBest * 1000 / sTimes, 3) & return after sOut
         send "nextAction" to me in 0 milliseconds
         exit measured
      end if
   end if
   send "measure" to me in 0 milliseconds
end measured

on oneMessage
   add 1 to sDone
   if sDone >= sTimes then
      measured the long milliseconds - sStart
      exit oneMessage
   end if
   if sName is "timer" then
      send "oneMessage" to me in 1 millisecond
   else
      send "oneMessage" to me in 0 milliseconds
   end if
end oneMessage

-- (something changes in the window each time, and is drawn)
on oneTurn
   add 1 to sDone
   set the left of button "One" of stack "Speed" to 20 + sDone mod 50
   if sDone >= sTimes then
      measured the long milliseconds - sStart
      exit oneTurn
   end if
   send "oneTurn" to me in 0 milliseconds
end oneTurn

on nothing
end nothing

on do_dispatched pTimes
   repeat pTimes times
      dispatch "nothing" to button "One" of stack "Speed"
   end repeat
end do_dispatched

on do_waited pTimes
   repeat pTimes times
      wait 0 milliseconds with messages
   end repeat
end do_waited

on do_window pTimes
   repeat pTimes times
      open stack "Second"
      close stack "Second"
   end repeat
end do_window

on do_hidden_window pTimes
   open stack "Second"
   repeat pTimes times
      hide stack "Second"
      show stack "Second"
   end repeat
   close stack "Second"
end do_hidden_window

on do_palette pTimes
   repeat pTimes times
      palette stack "Second"
      close stack "Second"
   end repeat
end do_palette

on do_moved_window pTimes
   local i
   open stack "Second"
   repeat with i = 1 to pTimes
      set the left of stack "Second" to 700 + i mod 50
   end repeat
   close stack "Second"
end do_moved_window

on do_sized_window pTimes
   local i
   open stack "Second"
   repeat with i = 1 to pTimes
      set the width of stack "Second" to 200 + i mod 50
   end repeat
   close stack "Second"
end do_sized_window

on do_title pTimes
   local i
   repeat with i = 1 to pTimes
      set the title of stack "Speed" to "Title" && i
   end repeat
end do_title

on do_moved_button pTimes
   local i
   repeat with i = 1 to pTimes
      set the left of button "One" of stack "Speed" to 20 + i mod 50
      lookAtIt
   end repeat
end do_moved_button

on do_button_text pTimes
   local i
   repeat with i = 1 to pTimes
      set the label of button "One" of stack "Speed" to "Label" && i
      lookAtIt
   end repeat
end do_button_text

on do_hilite pTimes
   local i
   repeat with i = 1 to pTimes
      set the hilite of button "One" of stack "Speed" to i mod 2 is 0
      lookAtIt
   end repeat
end do_hilite

on do_field_text pTimes
   local i
   repeat with i = 1 to pTimes
      put "Another text" && i into line 3 of field "Text" of stack "Speed"
      lookAtIt
   end repeat
end do_field_text

on do_typed pTimes
   local i
   set the typingRate to 0
   select after line 5 of field "Text" of stack "Speed"
   repeat with i = 1 to pTimes
      type "a"
      if i mod 40 is 0 then
         put "This is line 5" into line 5 of field "Text" of stack "Speed"
         select after line 5 of field "Text" of stack "Speed"
      end if
   end repeat
   select empty
end do_typed

on do_styled_text pTimes
   local i
   repeat with i = 1 to pTimes
      set the textStyle of word 2 of line 4 of field "Text" of stack "Speed" to item 1 + i mod 2 of "bold,plain"
      lookAtIt
   end repeat
end do_styled_text

on do_scrolled pTimes
   local i
   repeat with i = 1 to pTimes
      set the vScroll of field "Text" of stack "Speed" to (i * 7) mod 2000
      lookAtIt
   end repeat
   set the vScroll of field "Text" of stack "Speed" to 0
end do_scrolled

on do_new_control pTimes
   repeat pTimes times
      create button "New" in card 1 of stack "Speed"
      delete button "New" of stack "Speed"
   end repeat
end do_new_control

on do_card pTimes
   repeat pTimes times
      go to card 2 of stack "Speed"
      go to card 1 of stack "Speed"
   end repeat
end do_card

on do_lock_screen pTimes
   local i
   repeat with i = 1 to pTimes
      lock screen
      set the left of button "One" of stack "Speed" to 20 + i mod 50
      set the left of graphic "Shape" of stack "Speed" to 340 + i mod 50
      unlock screen
      lookAtIt
   end repeat
end do_lock_screen

on do_snapshot pTimes
   local tPicture
   repeat pTimes times
      export snapshot from card 1 of stack "Speed" to tPicture as PNG
   end repeat
end do_snapshot

on do_image pTimes
   local i, tData, tByte
   put numToByte(0) & numToByte(200) & numToByte(20) & numToByte(20) into tByte
   repeat 10000 times
      put tByte after tData
   end repeat
   repeat with i = 1 to pTimes
      put numToByte(i mod 256) into byte 4 * (i mod 10000) + 2 of tData
      set the imageData of image "Picture" of stack "Speed" to tData
      lookAtIt
   end repeat
end do_image

on do_menu pTimes
   local i
   repeat with i = 1 to pTimes
      set the menuHistory of button "Menu" of stack "Speed" to 1 + i mod 3
      lookAtIt
   end repeat
end do_menu

on do_colours pTimes
   local i
   repeat with i = 1 to pTimes
      set the backgroundColor of stack "Speed" to item 1 + i mod 2 of "white,gray"
      lookAtIt
   end repeat
   set the backgroundColor of stack "Speed" to empty
end do_colours

on do_tooltip pTimes
   local i
   repeat with i = 1 to pTimes
      set the tooltip of button "One" of stack "Speed" to "Tip" && i
   end repeat
   set the tooltip of button "One" of stack "Speed" to empty
end do_tooltip

on do_mouse pTimes
   local tWhere
   repeat pTimes times
      put the mouseLoc & the shiftKey & the mouseH into tWhere
   end repeat
end do_mouse

on do_mouse_button pTimes
   local tWhere
   repeat pTimes times
      put the mouse into tWhere
   end repeat
end do_mouse_button

on do_screens pTimes
   local tWhere
   repeat pTimes times
      put the screenRect & the working screenRect & the screenRects into tWhere
   end repeat
end do_screens

on do_effect pTimes
   repeat pTimes times
      lock screen for visual effect
      hide graphic "Shape" of stack "Speed"
      unlock screen with visual effect plain
      show graphic "Shape" of stack "Speed"
      lookAtIt
   end repeat
end do_effect

on do_graphic pTimes
   local i
   repeat with i = 1 to pTimes
      set the backgroundColor of graphic "Shape" of stack "Speed" to item 1 + i mod 2 of "red,blue"
      lookAtIt
   end repeat
end do_graphic

-- (what has changed is drawn at the end of each statement, or when the engine has its turn)
command lookAtIt
   wait 0 milliseconds with messages
end lookAtIt
