script "org.openxtalk.plugin.xtalkassistant-window"
-- OXT-Beyond: the behavior of the xTalk Assistant's window (the stack
-- "revXTalkAssistant", which the plugin's main stack builds when the window
-- is first opened). It lays the controls out and hands every click to the
-- main stack, org.openxtalk.plugin.xtalkassistant, which does the work.
-- Here "me" is the window.
--
-- The window wears the look of the IDE's learning windows (see the main
-- stack), and its layout is the one it had in the xTalk Suite's look: a 16
-- pixel edge, rows of 24, gaps of 8. From the top: the header with the
-- mark, the title and the pill, the status line, the
-- row of settings, and the conversation on a panel, with the activity row
-- at its foot while the assistant works; from the bottom: the footer, the
-- prompt and Send, the row of actions on the answer, and, while the
-- assistant asks the user something, the bar that asks it, on a panel of
-- its own that the conversation makes room for.

constant kMain = "org.openxtalk.plugin.xtalkassistant"
constant kEdge = 16
constant kGap = 8
constant kRowHeight = 24
constant kBand = 44
constant kPromptHeight = 72
constant kSendWidth = 80
constant kAskHeight = 172
-- and its question's two lines
constant kAskTitleHeight = 34
constant kPillWidth = 92
constant kActivityHeight = 26
-- The least width of the provider's menu, and what the model keeps when
-- the provider's name asks for more
constant kProviderWidth = 150
constant kModelWidth = 110
-- How near its end the conversation is taken to be shown at it (as in the
-- main stack)
constant kEndSlack = 8
-- The prompt's line, as an entry field's is drawn (the window's
-- cFieldLine, the dark appearance's or this), and the accent (Learn's
-- violet) it takes while the prompt has the focus; where the title begins,
-- after the mark
constant kFieldLine = "203,213,225"
constant kAccent = "124,58,237"
constant kTitleLeft = 46

on preOpenStack
   xtawLayout the width of me, the height of me
   pass preOpenStack
end preOpenStack

on resizeStack pNewWidth, pNewHeight
   xtawLayout pNewWidth, pNewHeight
   pass resizeStack
end resizeStack

-- The main stack has shown or hidden the bar that asks the user
on xtawRelayout
   xtawLayout the width of me, the height of me
end xtawRelayout

-- The main stack has shown the provider: another one's name may need
-- another width
on xtawProviderShown
   if the mode of me is not 0 and the width of button "Provider" of me is not xtawProviderWidth(the width of me) then
      xtawLayout the width of me, the height of me
   end if
end xtawProviderShown

-- How wide the provider's menu is in a window pWidth wide: as wide as its
-- name and its arrow need, while that leaves the model its room (OpenAI's
-- name, longer than Anthropic's, was written over the arrow)
private function xtawProviderWidth pWidth
   return max(kProviderWidth, min(the formattedWidth of button "Provider" of me + 26, \
         pWidth - 2 * kEdge - 2 * (72 + kGap) - kGap - kModelWidth))
end xtawProviderWidth

on closeStack
   dispatch "xtaWindowClosed" to stack kMain
   pass closeStack
end closeStack

private command xtawLayout pWidth, pHeight
   local tLeft, tRight, tTop, tBottom, tX, tPanelTop, tAtEnd, tAsk, tTitle
   local tProvider
   put kEdge into tLeft
   put pWidth - kEdge into tRight
   lock screen

   -- The header, its gradient across it, the title on it and the pill at
   -- its right, then the status line under it
   set the rect of graphic "uiBand" of me to 0, 0, pWidth, kBand
   xtawBandGradient pWidth
   set the rect of field "uiTitle" of me to kTitleLeft, the top of field "uiTitle" of me, pWidth - kEdge - kPillWidth - kGap, the bottom of field "uiTitle" of me
   set the rect of graphic "PillBg" of me to tRight - kPillWidth, (kBand - 18) div 2, tRight, (kBand + 18) div 2
   set the rect of field "Pill" of me to tRight - kPillWidth, the top of field "Pill" of me, tRight, the bottom of field "Pill" of me
   set the rect of field "Status" of me to tLeft, kBand + 4, tRight, kBand + 22

   -- The settings: provider, model, the model list, and the menu of the
   -- rest
   put kBand + 28 into tTop
   put xtawProviderWidth(pWidth) into tProvider
   set the rect of button "Provider" of me to tLeft, tTop, tLeft + tProvider, tTop + kRowHeight
   dispatch "xtaPlaceMenu" to stack kMain with the short name of me, "More", \
         (tRight - 72) & comma & tTop & comma & tRight & comma & (tTop + kRowHeight)
   set the rect of button "Models" of me to tRight - 72 - kGap - 72, tTop, tRight - 72 - kGap, tTop + kRowHeight
   set the rect of button "Model" of me to tLeft + tProvider + kGap, tTop, tRight - 2 * (72 + kGap), tTop + kRowHeight
   put tTop + kRowHeight + kGap into tPanelTop

   -- Bottom up: the footer, the prompt and Send, then the row of actions
   -- on the answer
   set the rect of field "uiFooter" of me to tLeft, pHeight - 26, tRight, pHeight - 8
   put pHeight - 34 into tBottom
   set the rect of graphic "PromptBg" of me to tLeft, tBottom - kPromptHeight, tRight - kSendWidth - kGap, tBottom
   set the rect of field "PromptHint" of me to tLeft, tBottom - kPromptHeight, tRight - kSendWidth - kGap, tBottom
   set the rect of field "Prompt" of me to tLeft, tBottom - kPromptHeight, tRight - kSendWidth - kGap, tBottom
   set the rect of button "Send" of me to tRight - kSendWidth, tBottom - kPromptHeight, tRight, tBottom - kPromptHeight + kRowHeight
   put tBottom - kPromptHeight - kGap into tBottom
   set the rect of button "Include" of me to tLeft, tBottom - kRowHeight, tLeft + 200, tBottom
   set the rect of button "New" of me to tRight - 90, tBottom - kRowHeight, tRight, tBottom
   put tRight - 90 - kGap into tX
   set the rect of button "Insert" of me to tX - 100, tBottom - kRowHeight, tX, tBottom
   put tBottom - kRowHeight - kGap into tBottom

   -- The bar that asks the user, while it is shown: what is asked, the
   -- details, and the answers, the one that says yes at the right
   if the visible of graphic "AskPanel" of me then
      put xtawAskHeight(tRight - tLeft, tBottom - tPanelTop) into tAsk
      set the rect of graphic "AskPanel" of me to tLeft, tBottom - tAsk, tRight, tBottom
      put tBottom - tAsk into tTop
      put xtawAskTitleHeight(tRight - tLeft) into tTitle
      set the rect of field "AskTitle" of me to tLeft + 12, tTop + 10, tRight - 12, tTop + 10 + tTitle
      set the rect of field "AskDetail" of me to tLeft + 12, tTop + 14 + tTitle, tRight - 12, tBottom - 12 - kRowHeight - kGap
      put tRight - 12 into tX
      set the rect of button "AskYes" of me to tX - 90, tBottom - 12 - kRowHeight, tX, tBottom - 12
      put tX - 90 - kGap into tX
      if the visible of button "AskSession" of me then
         set the rect of button "AskSession" of me to tX - 160, tBottom - 12 - kRowHeight, tX, tBottom - 12
         put tX - 160 - kGap into tX
      end if
      set the rect of button "AskNo" of me to tX - 110, tBottom - 12 - kRowHeight, tX, tBottom - 12
      put tBottom - tAsk - kGap into tBottom
   end if

   -- The conversation takes the rest, on its panel; while the assistant
   -- works, the activity row is at the panel's foot, under a hairline
   set the rect of graphic "ConversationPanel" of me to tLeft, tPanelTop, tRight, tBottom
   if the visible of field "Activity" of me then
      set the rect of graphic "ActivityLine" of me to tLeft + 1, tBottom - kActivityHeight - 1, tRight - 1, tBottom - kActivityHeight
      set the rect of graphic "ActivitySpin" of me to tLeft + 14, tBottom - kActivityHeight + 6, tLeft + 28, tBottom - kActivityHeight + 20
      set the rect of field "Activity" of me to tLeft + 34, tBottom - kActivityHeight + 2, tRight - 76, tBottom - 4
      set the rect of field "ActivityTime" of me to tRight - 76, tBottom - kActivityHeight + 2, tRight - 12, tBottom - 4
      put tBottom - kActivityHeight into tBottom
   end if
   -- The bar and the activity row take their room from the conversation's
   -- foot, where its newest text is: what was shown at its end is shown at
   -- its end again, and what the user scrolled up to read stays
   put the vScroll of field "Conversation" of me into tTop
   put (tTop >= xtawConversationEnd() - kEndSlack) into tAtEnd
   set the rect of field "Conversation" of me to tLeft + 6, tPanelTop + 6, tRight - 6, tBottom - 6
   xtawFitScrollbar "Conversation"
   if tAtEnd then
      get xtawConversationEnd()
   else
      lock messages
      set the vScroll of field "Conversation" of me to tTop
      unlock messages
   end if
   unlock screen
end xtawLayout

-- How tall the bar that asks the user is, pWidth wide with pRoom above the
-- prompt: tall enough to show its details without scrolling, so that what
-- changes in a script can be read before it is applied, but never more than
-- two thirds of the room (what led to it is above), and never less than
-- kAskHeight.
private function xtawAskHeight pWidth, pRoom
   local tHeight, tOld, tTitle
   lock messages
   put the width of field "AskDetail" of me into tOld
   if tOld is not pWidth - 24 then
      set the width of field "AskDetail" of me to pWidth - 24
   end if
   put xtawAskTitleHeight(pWidth) into tTitle
   put the formattedHeight of field "AskDetail" of me + 14 + tTitle + 12 + kRowHeight + kGap + 2 into tHeight
   unlock messages
   return max(kAskHeight + tTitle - kAskTitleHeight, min(tHeight, pRoom * 2 div 3))
end xtawAskHeight

-- How tall the bar's question is, in a bar pWidth wide: one that names a
-- script or a file takes two or three lines, and all of it is to be read
private function xtawAskTitleHeight pWidth
   local tHeight
   lock messages
   if the width of field "AskTitle" of me is not pWidth - 24 then
      set the width of field "AskTitle" of me to pWidth - 24
   end if
   put the formattedHeight of field "AskTitle" of me into tHeight
   unlock messages
   return max(kAskTitleHeight, min(tHeight, 3 * kAskTitleHeight))
end xtawAskTitleHeight

-- Scrolls the conversation to its end, and returns its scroll there: the
-- engine keeps a field's vScroll within what there is to scroll
private function xtawConversationEnd
   lock messages
   set the vScroll of field "Conversation" of me to the formattedHeight of field "Conversation" of me
   unlock messages
   return the vScroll of field "Conversation" of me
end xtawConversationEnd

-- The header's gradient runs the window's width
private command xtawBandGradient pWidth
   local tFill
   put the fillGradient of graphic "uiBand" of me into tFill
   if tFill["type"] is empty then
      exit xtawBandGradient
   end if
   put pWidth & ",0" into tFill["to"]
   set the fillGradient of graphic "uiBand" of me to tFill
end xtawBandGradient

-- A field's scrollbar, only while it holds more than it shows (measured
-- with the scrollbar, so that taking it away cannot make the text longer
-- than the field)
private command xtawFitScrollbar pName
   lock messages
   set the vScrollbar of field pName of me to true
   if the formattedHeight of field pName of me <= the height of field pName of me then
      set the vScrollbar of field pName of me to false
   end if
   unlock messages
end xtawFitScrollbar

-- The main stack put something into the prompt or emptied it
on xtawPromptChanged
   xtawPromptShown
end xtawPromptChanged

-- The prompt's hint while it is empty, and its scrollbar while it holds
-- more than it shows
private command xtawPromptShown
   set the visible of field "PromptHint" of me to (field "Prompt" of me is empty)
   xtawFitScrollbar "Prompt"
end xtawPromptShown

on mouseUp pButton
   if pButton is not 1 then
      pass mouseUp
   end if
   switch the short name of the target
      case "Send"
         -- Stop, while a question is being answered
         dispatch "xtaSendOrStop" to stack kMain
         break
      case "Insert"
         dispatch "xtaInsertCode" to stack kMain
         break
      case "New"
         dispatch "xtaNewConversation" to stack kMain
         break
      case "Models"
         dispatch "xtaChooseModels" to stack kMain
         break
      case "Include"
         dispatch "xtaSetIncludeScript" to stack kMain with the hilite of the target
         break
      -- The bar that asks the user
      case "AskYes"
         dispatch "xtaAnswerAsk" to stack kMain with "yes"
         break
      case "AskSession"
         dispatch "xtaAnswerAsk" to stack kMain with "session"
         break
      case "AskNo"
         dispatch "xtaAnswerAsk" to stack kMain with "no"
         break
      default
         pass mouseUp
   end switch
end mouseUp

on menuPick pItem
   switch the short name of the target
      case "Provider"
         dispatch "xtaSetProviderByName" to stack kMain with pItem
         break
      case "Model"
         dispatch "xtaSetModel" to stack kMain with pItem
         break
      case "More"
         dispatch "xtaMoreMenuPick" to stack kMain with pItem
         break
      default
         pass menuPick
   end switch
end menuPick

-- The conversation's links: Remember and Dismiss under a note an answer
-- proposes to remember, and Undo after what the assistant changed
on linkClicked pLink
   if the short name of the target is "Conversation" then
      dispatch "xtaConversationLink" to stack kMain with pLink
   else
      pass linkClicked
   end if
end linkClicked

-- (A model name typed into the combo box is taken in closeField, above.)

on textChanged
   if the short name of the target is "Prompt" then
      xtawPromptShown
   end if
   pass textChanged
end textChanged

-- The prompt's line is the accent while the prompt has the focus
on openField
   if the short name of the target is "Prompt" then
      -- (the main stack keeps the accent here, which is the colour chosen
      -- for the IDE when one is)
      if the cAccent of me is not empty then
         set the foregroundColor of graphic "PromptBg" of me to the cAccent of me
      else
         set the foregroundColor of graphic "PromptBg" of me to kAccent
      end if
   end if
   pass openField
end openField

on exitField
   xtawPromptLeft
   pass exitField
end exitField

on closeField
   xtawPromptLeft
   if the short name of the target is "Model" then
      dispatch "xtaSetModel" to stack kMain with the label of the target
   end if
   pass closeField
end closeField

private command xtawPromptLeft
   if the short name of the target is "Prompt" then
      if the cFieldLine of me is not empty then
         set the foregroundColor of graphic "PromptBg" of me to the cFieldLine of me
      else
         set the foregroundColor of graphic "PromptBg" of me to kFieldLine
      end if
   end if
end xtawPromptLeft

-- Escape stops the assistant while it answers. With a menu of the window
-- open it closes the menu alone, as the engine does with a key that no
-- script keeps
on escapeKey
   if word 1 of the target is not "button" or the menuButton is empty then
      dispatch "xtaEscape" to stack kMain
      if the result is true then
         exit escapeKey
      end if
   end if
   pass escapeKey
end escapeKey

-- Return starts a new line in the prompt; Command-Return (Control-Return on
-- Windows and Linux) or Enter sends it.
on returnInField
   if the short name of the target is "Prompt" and the commandKey is down then
      dispatch "xtaSendPrompt" to stack kMain
   else
      pass returnInField
   end if
end returnInField

on enterInField
   if the short name of the target is "Prompt" then
      dispatch "xtaSendPrompt" to stack kMain
   else
      pass enterInField
   end if
end enterInField
