script "revStandaloneInclusionWarning"
-- OXT-Beyond: the standalone builder's question about an inclusion that the
-- system it builds for has already. Standalone Settings opens this window
-- (oxtConfirmInclusion) with the inclusion's name in the property cInclusion,
-- and reads cInclude and cSilenceWarning when it is closed.
--
-- It is made with revToolKit, which is its behavior.

constant kWidth = 480
constant kHeight = 226
constant kSide = 20

on preOpenStack
   oxtIDEUseKit the long id of me, "revToolKit"
   set the label of me to "Inclusions"
   tkOpen empty, kWidth, kHeight, kWidth, kHeight
   set the resizable of me to false
   siShow
   tkSetCheck "Check", false
end preOpenStack

on openStack
   tkOpened
   tkFocus "Remove"
end openStack

on closeStack
   tkClosed
end closeStack

on tkBuild
   tkHeader "Include it all the same?", "package"
   tkLabel "Warning", empty, 13, "text", empty, false, true
   tkCheck "Check", "Do not ask again for this application"
   tkButton "Include", "Include It", empty, "ghost"
   tkButton "Remove", "Leave It Out", empty, "primary"
end tkBuild

on tkLayout
   tkPlaceHeader the width of me, kSide
   tkPlace "Warning", kSide, tkHeadHeight() + 18, kWidth - 2 * kSide, 66
   tkPlace "Check", kSide, 138, kWidth - 2 * kSide, 24
   tkPlace "Remove", kWidth - kSide - 120, kHeight - 46, 120, 30
   tkPlace "Include", kWidth - kSide - 240, kHeight - 46, 110, 30
end tkLayout

on tkRebuilt
   siShow
end tkRebuilt

private command siShow
   set the text of field "Warning" of me to "One of the systems you build for has" && quote & the cInclusion of me & quote && \
         "already, in a form made for it. Your application may not work as well there if it brings its own."
end siShow

command optionSelected pInclude
   set the cInclude of me to pInclude
   set the cSilenceWarning of me to the hilite of button "Check" of me
   close me
end optionSelected

on tkAction pName
   if pName is "Remove" or pName is "Include" then
      optionSelected pName is "Include"
   end if
end tkAction

on tkEscape
   optionSelected false
end tkEscape
