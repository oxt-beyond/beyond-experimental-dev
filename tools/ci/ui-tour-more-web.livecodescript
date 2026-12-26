-- The web IDE's part of ui-tour-more.livecodescript. ui_tour_more_web.py
-- puts the handlers below in place of the desktop's of the same names, and
-- the script into the web IDE as an extension's: what the steps ask of the
-- system (a picture, the mouse, a menu's picture, a line for the log) they
-- ask of the page here, and that program does it.
--
-- A handler whose name begins with web is this file's own, and one that is
-- called with desktop before its name is the one that this file's takes the
-- place of. This file alone is not a script.

local sWebHome

----------------------------------------------------------------
-- The page: window.oxtTour (ui_tour_more_web.py)

-- The value of the JavaScript expression pExpression in the page
function webJS pExpression
   do pExpression as "JavaScript"
   return the result
end webJS

command webTell pText
   replace "\" with "\\" in pText
   replace "'" with "\'" in pText
   replace return with "\n" in pText
   replace numToChar(13) with "\r" in pText
   get webJS("window.oxtTour.record('" & pText & "')")
end webTell

-- Has the page's hand do pActs, as moreHand has the desktop's, and waits
-- for it. (A picture and a move of the mouse are asked for so: they are no
-- sign that a step goes on)
command webDo pActs
   webAsk pActs
   moreHandDone
end webDo

command webAsk pActs
   add 1 to sMoreHand
   webTell "HAND" && sMoreHand & return & pActs
end webAsk

-- Waits until the page's hand is "ready" or "done" with the last acts
command webUntil pWhat, pSeconds
   local tUntil
   put the milliseconds + 1000 * pSeconds into tUntil
   repeat until webJS("window.oxtTour." & pWhat) >= sMoreHand
      if the milliseconds > tUntil then throw "the page's hand was not" && pWhat && "in" && pSeconds && "s"
      tourWait 50
   end repeat
end webUntil

-- Whether a dialog of the page's own is open: what the engine asks in a
-- browser (answer, ask, a file's name, a colour)
function webAsks
   return webJS("String(document.querySelector('.oxt-dialog') !== null)") is "true"
end webAsks

----------------------------------------------------------------
-- The start

-- (the IDE starts each of its extensions with this message)
on extensionInitialize
   if the target is not me then pass extensionInitialize
   if sStarted is true or webJS("typeof window.oxtTour") is not "object" then exit extensionInitialize
   put true into sStarted
   -- (what ui_tour.py tells the desktop's script in its environment)
   put webJS("window.matchMedia('(prefers-color-scheme: dark)').matches ? 'dark' : 'light'") into $OXT_TOUR_APPEARANCE
   put "/tmp/oxt-tour/shots" into sOut
   create folder "/tmp/oxt-tour"
   create folder sOut
   send "tourWhenStarted 0" to me in 1 second
end extensionInitialize

on tourWhenStarted pTries
   if webJS("window.oxtTour.go") is "true" then
      put webJS("window.oxtTour.only") into sOnly
      desktopTourWhenStarted pTries
   else
      send "tourWhenStarted 0" to me in 500 milliseconds
   end if
end tourWhenStarted

-- (The web IDE opens Home as it starts, where the desktop's opens none when
-- it is started with a script; and Home's moving colours would be behind
-- the windows)
command moreStart pStep
   if sWebHome is empty then
      put "closed" into sWebHome
      moreClose "revHub"
   end if
   desktopMoreStart pStep
end moreStart

----------------------------------------------------------------
-- What the desktop's handlers ask of the system

-- (the words of the windows with the line after the picture: the page has
-- them then even if the step ends it)
command tourRecord pLine
   local tFile
   put "/tmp/oxt-tour/words.txt" into tFile
   if there is a file tFile then
      webTell "WORDS" & return & textDecode(URL ("binfile:" & tFile), "UTF-8")
      delete file tFile
   end if
   webTell pLine
end tourRecord

-- The page as it is seen, with the title bars that it gives the windows,
-- and at its own size: pSize is for the log of a build
command tourShotRect pRect, pFile, pSize
   tourUnlockScreen pFile
   -- (what the engine has drawn is on the page a moment later)
   tourWait 150
   webDo "shot" && pFile && pRect
   moreWords pRect, pFile
end tourShotRect

command tourMoveMouse pLoc
   webDo "move" && pLoc
end tourMoveMouse

command tourClick pX, pY
   webDo "press" && pX & "," & pY
end tourClick

on tourShotDialog pFile
   local tError
   if not webAsks() then
      desktopTourShotDialog pFile
      exit tourShotDialog
   end if
   try
      webDo "take" && pFile & return & "away"
   catch tError
      tourRecord "INFO" && pFile && "FAILED" && tourJoin(tError)
   end try
end tourShotDialog

command tourCloseDialogs pAnyModal
   if webAsks() then
      tourRecord "INFO closing the page's dialog"
      webDo "away"
   end if
   desktopTourCloseDialogs pAnyModal
end tourCloseDialogs

-- (the assistant's question is the page's here, and its last button is Turn
-- Off. With no answer its window would stay, in front of what comes next)
on tourXtaTurnOff
   if webAsks() then
      webDo "key Return"
   else
      desktopTourXtaTurnOff
   end if
end tourXtaTurnOff

command moreHand pActs
   moreGoesOn
   webAsk pActs
end moreHand

command moreHandReady
   webUntil "ready", 15
   -- (an act before it that failed)
   if webJS("window.oxtTour.done") >= sMoreHand then moreHandDone
end moreHandReady

function moreHandSaid
   webUntil "done", 45
   return webJS("window.oxtTour.said")
end moreHandSaid
