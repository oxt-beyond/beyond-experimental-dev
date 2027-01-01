script "revBuildResults"
-- OXT-Beyond: the application is built, and there is something to know about
-- it. The standalone builder sets the property cWarnings of this stack, one
-- warning a line, which shows them and waits until the window is closed.
--
-- It is made with revToolKit, which is its behavior.

constant kWidth = 620
constant kHeight = 400
constant kMinWidth = 420
constant kMinHeight = 260
constant kSide = 20

local sWarnings

setProp cWarnings pWarnings
   put pWarnings into sWarnings
   if the last char of sWarnings is return then
      delete the last char of sWarnings
   end if
   unlock messages
   if the mode of me is not 0 then
      close me
   end if
   -- (it waits, and nothing opens in front of it)
   modal me
end cWarnings

getProp cWarnings
   return sWarnings
end cWarnings

on preOpenStack
   oxtIDEUseKit the long id of me, "revToolKit"
   set the label of me to "Application Built"
   tkOpen empty, kWidth, kHeight, kMinWidth, kMinHeight
   brShow
end preOpenStack

on openStack
   tkOpened
   tkFocus "ok"
end openStack

on closeStack
   tkClosed
end closeStack

on tkBuild
   tkHeader "Your application is built", "package"
   tkPanel "panel"
   create field "Warnings"
   set the style of it to "scrolling"
   set the lockText of it to true
   set the traversalOn of it to true
   set the autoHilite of it to true
   set the showBorder of it to false
   set the showFocusBorder of it to false
   set the opaque of it to false
   set the dontWrap of it to false
   set the margins of it to 8
   set the textSize of it to 13
   set the textColor of it to lkDarkLiteral(lkColor("text"), "ink")
   tkButton "ok", "OK", empty, "primary"
end tkBuild

on tkLayout
   local tWidth, tHigh
   put the width of me into tWidth
   put the height of me into tHigh
   tkPlaceHeader tWidth, kSide
   tkPlace "panel", kSide, tkHeadHeight() + 16, tWidth - 2 * kSide, tHigh - tkHeadHeight() - 76
   set the rect of field "Warnings" of me to kSide + 4, tkHeadHeight() + 20, tWidth - kSide - 4, tHigh - 64
   tkPlace "ok", tWidth - kSide - 90, tHigh - 46, 90, 30
   brScroll
end tkLayout

on tkRebuilt
   brShow
end tkRebuilt

private command brShow
   set the text of field "Warnings" of me to sWarnings
   set the spaceBelow of line 1 to -1 of field "Warnings" of me to 8
   if the number of lines of sWarnings is 1 then
      tkSay "There is one thing to know about it"
   else
      tkSay "There are" && the number of lines of sWarnings && "things to know about it"
   end if
   brScroll
end brShow

-- The scroll bar is there when it is needed
private command brScroll
   set the vScrollBar of field "Warnings" of me to false
   set the vScrollBar of field "Warnings" of me to \
         (the formattedHeight of field "Warnings" of me > the height of field "Warnings" of me)
end brScroll

on tkAction pName
   if pName is "ok" then
      close me
   end if
end tkAction

on tkEscape
   close me
end tkEscape
