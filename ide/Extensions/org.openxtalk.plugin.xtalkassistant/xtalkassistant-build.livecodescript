script "org.openxtalk.plugin.xtalkassistant-build"
-- OXT-Beyond: what the xTalk Assistant does to the user's stacks once the
-- user says yes: the changes it makes (its make_changes tool), the code it
-- runs (run_code), and what it reads of a script paused in the debugger
-- (debug_state). The plugin's main stack loads this with "start using"
-- when the assistant is turned on, as it loads the core, and asks the user
-- before it calls anything here that changes or runs something: nothing
-- here asks. It needs no IDE, so the engine tests in
-- tests/lcs/xtalkassistant/build.livecodescript load it the same way.
--
-- Changes. The model sends a batch of changes to one stack: create a
-- control, a card or a stack; set properties, custom properties and
-- scripts; delete a control or a card. xtaBuildPlan checks the whole batch
-- before the user sees it, so that a mistake goes back to the model rather
-- than to the user: every property is one the engine knows (a misspelt
-- one would quietly become a custom property), every value is first set
-- on a stand-in (a copy of the object, or a new one of its kind, in a
-- hidden stack made for the check), so that a value the engine refuses is
-- found then, and every script compiles and is made of handlers.
-- xtaBuildApply makes the changes with messages locked, as the IDE makes
-- an object from the Tools palette (revIDECreateObject), so that none of
-- the user's handlers runs meanwhile, then tells the IDE (ideNewControl and
-- the others) so that the Project Browser keeps up. If a change fails, the
-- changes made before it are taken back: a batch is made whole or not at
-- all.
--
-- The journal. Each batch applied is an entry, and each entry can be
-- undone, newest first, until the assistant is turned off: a created
-- object is deleted; a changed object gets back every property, custom
-- property and its script as they were; a deleted object, kept as a copy
-- in a hidden stack, is copied back with its ids and its layer. An entry
-- remembers how it left each object, and Undo says when the user changed
-- one since (the plugin then asks before it undoes).
--
-- Runs. Code runs in a sandbox, a hidden stack made for the run and
-- deleted after it, or in the user's stack after a checkpoint: the stack's
-- file saved as a copy, which Undo reverts the stack to, and which goes
-- once nothing can be undone with it. Either way the run
-- is a "send" inside try, so an error comes back here rather than to the
-- debugger, with what the code put into the Message Box and what it
-- returned. It goes in a message of its own, so that code that leaves
-- every handler that is running (exit to top) leaves the run, not the
-- question or the call that asked for it. A run that never ends is stopped
-- only by the engine's interrupt (Control-period, Command-period on a Mac).
-- What a run does outside the stack (files, the network, other programs)
-- cannot be undone; xtaRiskScan names it, so that the user is told before.
--
-- The debugger. While a script of the user's is paused, at a breakpoint
-- or an error with Script Debug Mode on, xtaDebugState reads where it is,
-- the handlers that called it and their variables, through the engine's
-- debugContext, as the IDE's debugger does (revdebuggerlibrary). It only
-- reads. Stepping stays the user's: the assistant's own handlers run
-- inside the debugger's pause, and a step would only happen after they
-- return.
--
-- Two findings about this engine shape the code: "relayer" crashes it when
-- a group goes into itself (to its front or back, or beside a control of
-- its own), so a layer is put back with "set the layer" and the
-- relayerGroupedControls, and "relayer" is only used where that is ruled
-- out (xtbPutInGroup); and "revert" while the stack is the defaultStack
-- crashes it at the next "there is a stack", so the defaultStack is moved
-- away first.
--
-- Public handlers:
--    xtaBuildPlan(pInput, pStack, pCompileOnly)   a make_changes batch,
--                                     checked
--    xtaBuildApply(pPlan)             makes it, all or nothing
--    xtaBuildUndo(pEntry, pForce), xtaBuildUndoAll(pForce)
--    xtaBuildEntries()                the journal, for the window
--    xtaBuildStackGone pStack         a stack was closed: its entries go
--    xtaBuildStackRenamed pOld, pNew  a stack has a new name: they follow
--    xtaRunPlan(pInput, pStack), xtaRunCode(pRun), xtaRiskScan(pCode)
--    xtaRunGuard pKey, pObject        for the scripts of xtbGuardBegin only
--    xtaRunNow pKey                   for the message of xtaRunCode's only
--    xtaCheckpointSave(pStack), xtaCheckpointRestore(pPath, pStack)
--    xtaRunCheckpointLimit()          how many stacks a run saves
--    xtaDebugState()                  a paused script, for the model
--    xtaStackDump(pStack)             a stack as text, to compare
--    xtaStackPrint(pStack)            a digest of a stack, to compare
--    xtaUnappliedScripts(pStack, @rSure), xtaHasUnappliedScripts(pStack)
--       changes the Script Editor holds
--    xtaTargetStack(pName, pDefault)  the stack a tool names, checked
--    xtaBuildAllowStackFile pFile     a stack file the user let a tool load
--    xtaOpenStackPlan(pPath, pDefault)   what open_stack is to open, checked
--    xtaOpenStackFile(pPlan, pRunHandlers)   opens it, with messages locked
--    xtaOpenNow pKey                  for the message of xtaOpenStackFile's
--                                     only
--    xtaShowInput(pInput)             what show_in_ide was given, as an array
--    xtaShowInIDE(pWhat, pDefault)    shows the user a stack, a card,
--                                     controls or a script (show_in_ide)
--    xtaBuildStackInMemory(pName)     a stack by its name, if it is loaded
--    xtaBuildIsListedStack(pName)     a stack in the stackFiles of another
--    xtaBuildIsIDEStack(pStack), xtaBuildIsIDEFile(pFile)   the IDE's own
--    xtaBuildTestOnlyIDEFolders, xtaBuildTestOnlyStackFileRule   for tests
--    xtaKeepOnScreen pStack, pShrink  a window moved whole onto the screen
--    xtaOnScreenRect(pRect, pFrame, pArea, pMin)   where it goes
--    xtaKeepClear pStack              a new stack moved from under the IDE's
--                                     menu bar and Tools palette
--    xtaClearRect(pRect, pFrame, pArea, pBar, pTools)   where it goes
--    xtaFreeArea(pArea)               the part of a screen those two leave
--    xtaOpenModal pStack              a dialog that was just made opens
--    xtaThrownText(pError)           an error thrown, in words
--    xtaBuildCleanup                  forgets all of it (turning off)

-- The hidden stacks made here; their names begin with "rev", so the IDE
-- takes them for its own: the copies of deleted objects, the stand-ins of
-- the checks, and the sandbox
constant kHoldStack = "revXTalkAssistantJournal"
constant kStandInStack = "revXTalkAssistantStandIn"
constant kSandboxStack = "revXTalkAssistantSandbox"
-- The handler a sandbox run's statements are put in
constant kRunHandler = "xtaSandboxRun"
-- The most changes in one batch
constant kMaxChanges = 100
-- What a change may not set as a property: what the engine keeps (ids),
-- what has keys of its own in a change (the script, custom properties),
-- and what would lock the user out, or move or join stacks
constant kRefusedProperties = "id,altId,script,properties,customProperties,customPropertySet,customPropertySets,customKeys,password,key,passKey,cantModify,mainStack,substacks,stackFiles,owner,externals,fileName"
-- What is set on the real object only: it depends on the objects around
-- it, or would load a file
constant kNotOnStandIn = "layer,number,defaultButton"
-- What moves or resizes a stack's window (in lower case), which Undo puts
-- back with care (xtbRestoreWindow)
constant kWindowProperties = "rect,rectangle,width,height,left,top,right,bottom,loc,location,topleft,topright,bottomleft,bottomright"
-- The most text of one value, of what a run put into the Message Box and
-- of what it returned, given back to the model
constant kMaxValueChars = 2000
constant kMaxOutputChars = 4000
-- The variables of a paused handler shown, the keys of an array, and the
-- handlers whose variables are read (from the innermost)
constant kMaxVariables = 40
constant kMaxKeys = 20
constant kMaxDebugContexts = 2
-- How many days nothing has touched the checkpoints another session left
-- before they are deleted (xtbSweepCheckpoints)
constant kLeftoverDays = 14
-- The execution error whose hint names the object the lines before it
-- were in
constant kObjectNameError = 353

-- The execution errors of a script that was stopped while it ran (the
-- user pressed Control-period, Command-period on a Mac): repeat, wait,
-- do, read, shell, click, drag, move, type, if and a handler, "aborted"
constant kAbortErrors = "98,160,171,240,251,324,470,488,538,604,624"

-- The journal: entries 1 to N, each an array with "number", "kind"
-- ("changes" or "run"), "state" ("applied", "undone", "closed" once its
-- stack was closed, or "lost" for a run that could not be undone because
-- its checkpoint was gone, until an earlier entry that takes the whole
-- stack back is undone), "main" (the name of the main stack it changed),
-- "mainId" (that stack's long id), "stack" (the long id of the stack),
-- "summary" (a line for the user), "steps" (what to undo, in order),
-- "prints" (how it left each object, by long id), "before" (how the
-- objects of the entries before it on the same stack were when it was
-- made, by long id), "after" (how it left those same objects), and for a
-- run "checkpoint" (the file it reverts to)
local sJournal
-- True once the IDE was asked to say when a stack is closed or renamed
local sWatching
-- How many steps the last xtbUndoSteps could not undo
local sStepsFailed
-- The controls it gave their layer back, but not their group, as that is
-- gone: where each is now, a sentence, by the control's id
local sPutElsewhere
-- The ids of the objects xtbRestoreDeleted has put back and whose
-- behaviors are still to be given again (xtbRebindBehaviors), by stack
local sPutBack
-- This session's folder of checkpoints, and how many it has
local sCheckpointFolder, sCheckpointCount
-- The checkpoints of stacks that were script-only when they were saved,
-- by file
local sCheckpointScriptOnly
-- The size each checkpoint was saved with, by file (xtbCheckpointIsGood)
local sCheckpointSize
-- True once the checkpoints that earlier sessions left were looked for
local sSwept
-- The stacks whose window an undo left as the user has moved or resized it
-- since, though the batch had moved or resized it too, one per line
local sWindowsKept
-- True while xtaBuildPlan checks a batch whose scripts are only compiled
-- (its pCompileOnly)
local sCompileOnly
-- Whether the script-local variables of each object kept their values when
-- the last batch set its script, by its long id (xtbSetScript)
local sVariablesKept

--------------------------------------------------------------------------------
-- The kinds of object a change creates
--
-- The model names what it wants as the Tools palette does ("checkbox",
-- "text area", "round rectangle"...). Each kind is an engine type, the
-- properties the IDE gives it (the "Default" column of its file in
-- ide/Toolset/resources/supporting_files/property_definitions, without the
-- sample text), its size when no rect is given, and its name when none is.

private function xtbKinds
   local tKinds
   xtbKind tKinds, "button", "button", "style=standard", 82, 23, "Button"
   xtbKind tKinds, "default button", "button", "style=standard;default=true", 82, 23, "Button"
   xtbKind tKinds, "checkbox", "button", "style=checkbox;opaque=false;showBorder=false;hiliteBorder=false", 120, 23, "Check"
   xtbKind tKinds, "radio button", "button", "style=radioButton;opaque=false;hiliteBorder=false", 120, 23, "Radio"
   xtbKind tKinds, "option menu", "button", "style=menu;menuMode=option", 120, 22, "Option Menu"
   xtbKind tKinds, "pulldown menu", "button", "style=menu;menuMode=pulldown;textAlign=left", 102, 22, "Pulldown Menu"
   xtbKind tKinds, "popup menu", "button", "style=menu;menuMode=popup", 102, 22, "Popup Menu"
   xtbKind tKinds, "combo box", "button", "style=menu;menuMode=comboBox", 120, 22, "Combo Box"
   xtbKind tKinds, "tab panel", "button", "style=menu;menuMode=tabbed", 234, 144, "Tab Menu"
   xtbKind tKinds, "field", "field", empty, 160, 23, "Field"
   xtbKind tKinds, "text area", "field", "vScrollbar=true", 250, 120, "Field"
   xtbKind tKinds, "label", "field", "lockText=true;opaque=false;showBorder=false;dontWrap=true;traversalOn=false;autoHilite=false", 100, 21, "Label"
   xtbKind tKinds, "list field", "field", "lockText=true;listBehavior=true;vScrollbar=true;autoHilite=true", 250, 120, "List"
   xtbKind tKinds, "table field", "field", "lockText=true;dontWrap=true;vScrollbar=true;basicTableObject=true;cellEdit=true;hGrid=true;vGrid=true;tabStops=75;fixedLineHeight=true", 250, 120, "Table"
   xtbKind tKinds, "rectangle", "graphic", "style=rectangle;opaque=true", 120, 120, "Rectangle"
   xtbKind tKinds, "round rectangle", "graphic", "style=roundRect;opaque=true;roundRadius=15", 120, 120, "Round Rectangle"
   xtbKind tKinds, "oval", "graphic", "style=oval;opaque=true", 120, 120, "Oval"
   xtbKind tKinds, "line", "graphic", "style=line", 120, 20, "Line"
   xtbKind tKinds, "polygon", "graphic", "style=polygon", 100, 100, "Polygon"
   xtbKind tKinds, "regular polygon", "graphic", "style=regular;polySides=8;opaque=true", 100, 100, "Regular Polygon"
   xtbKind tKinds, "curve", "graphic", "style=curve", 100, 100, "Curve"
   xtbKind tKinds, "scrollbar", "scrollbar", "style=scrollbar", 200, 20, "Scrollbar"
   xtbKind tKinds, "slider", "scrollbar", "style=scale;showValue=true;startValue=0;endValue=100;thumbPosition=0", 160, 38, "Slider"
   xtbKind tKinds, "progress bar", "scrollbar", "style=progress;startValue=0;endValue=100;thumbPosition=0", 200, 16, "Progress"
   xtbKind tKinds, "image", "image", empty, 120, 120, "Image"
   xtbKind tKinds, "player", "player", "showController=true", 310, 264, "Player"
   xtbKind tKinds, "group", "group", empty, 0, 0, "Group"
   xtbKind tKinds, "widget", "widget", empty, 160, 160, "Widget"
   xtbKind tKinds, "card", "card", empty, 0, 0, empty
   xtbKind tKinds, "stack", "stack", empty, 0, 0, empty
   return tKinds
end xtbKinds

private command xtbKind @xKinds, pKind, pType, pProperties, pWidth, pHeight, pName
   put pType into xKinds[pKind]["type"]
   put pProperties into xKinds[pKind]["properties"]
   put pWidth into xKinds[pKind]["width"]
   put pHeight into xKinds[pKind]["height"]
   put pName into xKinds[pKind]["name"]
end xtbKind

-- A kind as the model wrote it, as xtbKinds names it ("Check_Box" is
-- "checkbox"), or empty
private function xtbKindName pKind
   put toLower(word 1 to -1 of pKind) into pKind
   replace "_" with space in pKind
   replace "-" with space in pKind
   put word 1 to -1 of pKind into pKind
   repeat while pKind contains "  "
      replace "  " with space in pKind
   end repeat
   switch pKind
      case "push button"
      case "standard button"
         return "button"
      case "check box"
         return "checkbox"
      case "radio"
      case "radiobutton"
         return "radio button"
      case "menu"
      case "option"
      case "optionmenu"
         return "option menu"
      case "pulldown"
         return "pulldown menu"
      case "popup"
         return "popup menu"
      case "combobox"
      case "combo"
         return "combo box"
      case "tabs"
      case "tab"
      case "tabbed"
      case "tab menu"
         return "tab panel"
      case "text field"
      case "entry field"
      case "input"
         return "field"
      case "scrolling field"
      case "textarea"
         return "text area"
      case "label field"
         return "label"
      case "list"
      case "scrolling list"
      case "scrolling list field"
         return "list field"
      case "table"
         return "table field"
      case "rect"
         return "rectangle"
      case "roundrect"
      case "round rect"
      case "rounded rectangle"
         return "round rectangle"
      case "ellipse"
      case "circle"
         return "oval"
      case "regular"
         return "regular polygon"
      case "scale"
         return "slider"
      case "progress"
      case "progressbar"
         return "progress bar"
      case "substack"
         return empty
   end switch
   return pKind
end xtbKindName

-- The kinds, for a message to the model
private function xtbKindList
   local tKinds, tList, tKind
   put xtbKinds() into tKinds
   repeat for each key tKind in tKinds
      put tKind & return after tList
   end repeat
   sort lines of tList
   replace return with ", " in tList
   return char 1 to -3 of tList
end xtbKindList

--------------------------------------------------------------------------------
-- Planning a batch
--
-- A batch is a JSON object: "stack" (the name of the stack, or of one of
-- its substacks; empty for the one the user works on) and "changes", in
-- order. Each change has "action":
--    create   "kind" (xtbKinds), "name", "ref" (a word the later changes of
--             the batch name it by), "card" (an id, a ref or a card's name;
--             the current card when none), "group" (an id or a ref),
--             "rect" (left, top, right, bottom), "widget_kind",
--             "properties", "custom_properties", "script". A kind "stack"
--             is the first change of its batch, and the batch is in it; a
--             kind "card" goes after the stack's current card.
--    set      "object" (an id, "stack" or a ref), "properties",
--             "custom_properties", "script"
--    delete   "object" (an id or a ref): a control, or a card
-- A value may be a JSON string, number or boolean; a list of numbers is
-- the items of one value ([10, 10, 100, 30] is "10,10,100,30"), a list of
-- lists is its lines (points), and an object is an array (dropShadow).
--
-- Returns an array: "ok", "problems" (one per line, for the model; empty
-- when ok), "changes" (each checked and in the form xtaBuildApply takes),
-- "stack" (the long id of the stack; empty when the batch makes it),
-- "newStack" (true when it does), "name" (the stack's name), "count",
-- "lines" (what each change does, one per line, for the user), "risks"
-- (what the scripts it installs seem to use that cannot be undone, as
-- xtaRiskScan gives it) and "notes" (for the model: the members of the
-- batch and of its changes that nothing reads, one per line; with
-- mistakes, they end "problems" too).
--
-- pCompileOnly, when true, checks each script of the batch only as the
-- engine does when it is set (xtaCompileProblem): for a script from a file
-- of the user's (the MCP Bridge's set_script_from_file), which may use
-- names it does not declare, as old scripts do. Without it, as before,
-- a script is checked as code the model wrote (xtaCheckScript).

function xtaBuildPlan pInput, pStack, pCompileOnly
   local tPlan, tError, tFailed
   put (pCompileOnly is true) into sCompileOnly
   try
      put xtbBuildPlan(pInput, pStack) into tPlan
   catch tError
      put true into tFailed
   end try
   put false into sCompileOnly
   -- (after the try, here and wherever an error is passed on: LiveCode
   -- 9.6.3 and HyperXTalk lose one that is thrown inside a catch, and go
   -- on as though nothing had failed)
   if tFailed is true then
      throw tError
   end if
   return tPlan
end xtaBuildPlan

private function xtbBuildPlan pInput, pStack
   local tPlan, tChanges, tCount, tIndex, tChange, tRefs, tProblems, tTarget, tFirst, tProblem
   put false into tPlan["ok"]
   put false into tPlan["newStack"]
   put xtaJsonMember(pInput, "changes") into tChanges
   if xtaJsonType(tChanges) is not "array" or xtaJsonCount(tChanges) is 0 then
      put "Give the changes as a list (changes), with one change at least." into tPlan["problems"]
      return tPlan
   end if
   put xtaJsonCount(tChanges) into tCount
   if tCount > kMaxChanges then
      put "A batch has" && kMaxChanges && "changes at most, and this one has" && tCount & ": send it in parts." into tPlan["problems"]
      return tPlan
   end if
   put tCount into tPlan["count"]
   -- The stack: a new one when the batch begins by making it, else the one
   -- named, else the one the user is working on
   put xtaJsonItem(tChanges, 1) into tFirst
   if toLower(word 1 to -1 of xtaJsonText(xtaJsonMember(tFirst, "action"))) is "create" and \
         xtbKindName(xtaJsonText(xtaJsonMember(tFirst, "kind"))) is "stack" then
      put true into tPlan["newStack"]
      put word 1 to -1 of xtaJsonText(xtaJsonMember(tFirst, "name")) into tPlan["name"]
   else
      put xtbTargetStack(xtaJsonText(xtaJsonMember(pInput, "stack")), pStack) into tTarget
      if tTarget["problem"] is not empty then
         put tTarget["problem"] into tPlan["problems"]
         return tPlan
      end if
      put tTarget["stack"] into tPlan["stack"]
      put the short name of tTarget["stack"] into tPlan["name"]
   end if
   repeat with tIndex = 1 to tCount
      put xtbPlanChange(xtaJsonItem(tChanges, tIndex), tIndex, tPlan, tRefs) into tChange
      put tChange into tPlan["changes"][tIndex]
      if tChange["problem"] is not empty then
         put "change" && tIndex & ":" && tChange["problem"] & return after tProblems
      end if
   end repeat
   -- Each value, set first on a stand-in
   if tProblems is empty then
      repeat with tIndex = 1 to tCount
         put xtbTryOnStandIn(tPlan["changes"][tIndex], tPlan, tRefs) into tProblem
         if tProblem is not empty then
            put "change" && tIndex & ":" && tProblem & return after tProblems
         end if
      end repeat
   end if
   -- (a widget's properties may have had a stand-in before this)
   xtbStandInCleanup
   -- The members that nothing reads, for the plan's answer
   repeat for each line tProblem in xtbUnreadMembers(pInput, "batch")
      put tProblem & return after tPlan["notes"]
   end repeat
   repeat with tIndex = 1 to tCount
      repeat for each line tProblem in tPlan["changes"][tIndex]["notes"]
         put "change" && tIndex & ":" && tProblem & return after tPlan["notes"]
      end repeat
   end repeat
   delete the last char of tPlan["notes"]
   if tProblems is not empty then
      delete the last char of tProblems
      put tProblems into tPlan["problems"]
      if tPlan["notes"] is not empty then
         put return & tPlan["notes"] after tPlan["problems"]
      end if
      return tPlan
   end if
   repeat with tIndex = 1 to tCount
      put tPlan["changes"][tIndex]["label"] & return after tPlan["lines"]
   end repeat
   delete the last char of tPlan["lines"]
   put xtbPlanRisks(tPlan) into tPlan["risks"]
   put true into tPlan["ok"]
   return tPlan
end xtbBuildPlan

-- What the scripts that a batch installs seem to use that cannot be undone
-- (xtaRiskScan's words, one per line), for the user to be told before
-- they apply it: Undo takes a script back, but not what it did when it
-- ran. A script may name the stack it goes into, and its globals are the
-- user's program's own.
private function xtbPlanRisks pPlan
   local tOwn, tMain, tIndex, tScan, tRisk, tName, tOther, tRisks
   put pPlan["name"] into tOwn
   if pPlan["stack"] is not empty then
      put xtbMainStackOf(pPlan["stack"]) into tMain
      put return & the short name of tMain & return & the substacks of tMain after tOwn
   end if
   repeat with tIndex = 1 to pPlan["count"]
      if word 1 to -1 of pPlan["changes"][tIndex]["script"] is empty then
         next repeat
      end if
      put xtaCodeScan(pPlan["changes"][tIndex]["script"]) into tScan
      repeat for each line tRisk in tScan["risks"]
         if tRisk is "global variables" or tRisk is among the lines of tRisks then
            next repeat
         end if
         if tRisk is "other stacks" and tScan["anyStack"] is not true then
            put false into tOther
            repeat for each line tName in tScan["stacks"]
               if tName is not among the lines of tOwn then
                  put true into tOther
               end if
            end repeat
            if not tOther then
               next repeat
            end if
         end if
         put tRisk & return after tRisks
      end repeat
   end repeat
   delete the last char of tRisks
   return tRisks
end xtbPlanRisks

-- What becomes of a stack file that a tool names and that is not in memory.
-- The engine loads such a file at the first mention of its path, so a tool
-- given a path read a file the user never opened, and left it in memory.
--    "ask"     it is loaded only once the user has said so, for each file
--              (xtaBuildAllowStackFile: the bridge and the assistant each
--              ask them, and a yes to one holds for the other)
--    "load"    it is loaded without a question, as it was until now
--    "refuse"  it is never loaded
constant kStackFileRule = "ask"

-- The stack files the user let a tool load (real paths, one per line); and,
-- for the tests only, a rule in place of kStackFileRule
local sStackFilesAllowed, sStackFileRuleSet

-- The stack a batch or a run is in: pName (the main stack's name, a
-- substack's of it, another stack's in the IDE, or a substack named with
-- its main stack as "Sub of Main"), else pDefault
-- (the long id of the main stack the user works on). An array with
-- "stack" (its long id), or "problem"; and with "file", beside the
-- problem, when pName is a stack file that is not in memory and that the
-- user has not been asked about (kStackFileRule "ask"): the file's real
-- path (xtbRealPath), where pName is a path of it or a name that one of
-- the user's stacks in memory lists in its stackFiles
-- (xtbStackFileListed).
-- (xtaTargetStack: the same, for the plugin's tools that save a stack and
-- look at a card.)
function xtaTargetStack pName, pDefault
   return xtbTargetStack(pName, pDefault)
end xtaTargetStack

-- The user said that a tool may load the stack file pFile (its real path,
-- as xtaTargetStack gave it in "file")
command xtaBuildAllowStackFile pFile
   set the caseSensitive to true
   if pFile is not empty and pFile is not among the lines of sStackFilesAllowed then
      put pFile & return after sStackFilesAllowed
   end if
end xtaBuildAllowStackFile

-- For the tests only: pRule in place of kStackFileRule (empty for the
-- constant again), and no file allowed any more. Nothing else may call it.
command xtaBuildTestOnlyStackFileRule pRule
   put pRule into sStackFileRuleSet
   put empty into sStackFilesAllowed
end xtaBuildTestOnlyStackFileRule

-- The stack named pName among the stacks in memory, a long id, or empty:
-- for a caller that must not load a file by asking (the bridge, of a new
-- stack's name)
function xtaBuildStackInMemory pName
   return xtbStackInMemory(word 1 to -1 of pName)
end xtaBuildStackInMemory

-- True when one of the user's stacks in memory lists pName in its
-- stackFiles, with a file that is there: the name then stands for that
-- file, as a path does. Nothing of the file is read.
function xtaBuildIsListedStack pName
   return xtbStackFileListed(xtbBareStackName(pName)) is not empty
end xtaBuildIsListedStack

private function xtbStackFileRule
   if sStackFileRuleSet is not empty then
      return sStackFileRuleSet
   end if
   return kStackFileRule
end xtbStackFileRule

-- The stack that pName names among the stacks in memory, a long id, or
-- empty. As the engine reads a stack's name: its name, in any case, or a
-- main stack's file; then "Sub of Main", the substack of that name of
-- that main stack (two main stacks may each have a substack of one name,
-- and a name alone reaches only the first); then, as the engine has it,
-- the name inside stack "...", whatever follows it. Unlike "there is a
-- stack", it never goes on to look for a file of that name.
private function xtbStackInMemory pName
   local tStack, tName
   put xtbStackNamedInMemory(pName, false) into tStack
   if tStack is empty and " of " is in pName then
      put xtbSubstackOfMain(pName) into tStack
   end if
   if tStack is empty and pName begins with "stack" and quote is in pName then
      put char offset(quote, pName) + 1 to -1 of pName into tName
      if quote is in tName then
         put xtbStackNamedInMemory(char 1 to offset(quote, tName) - 1 of tName, false) into tStack
      end if
   end if
   return tStack
end xtbStackInMemory

-- The stack whose name, or whose file when it is a main stack, is pName,
-- among the stacks in memory (the main stacks alone when pMainOnly is
-- true): a long id, or empty
private function xtbStackNamedInMemory pName, pMainOnly
   local tMain, tSub, tFile, tError
   if pName is empty then
      return empty
   end if
   repeat for each line tMain in the mainStacks
      put empty into tFile
      try
         put the filename of stack tMain into tFile
      catch tError
         next repeat
      end try
      -- (as text: "1.0" is no name for a stack named "1")
      if ("x" & pName) is ("x" & tMain) or ("x" & pName) is ("x" & tFile) then
         return the long id of stack tMain
      end if
      if pMainOnly is not true then
         repeat for each line tSub in the substacks of stack tMain
            if ("x" & pName) is ("x" & tSub) then
               return xtbSubstackId(tSub, the long id of stack tMain)
            end if
         end repeat
      end if
   end repeat
   return empty
end xtbStackNamedInMemory

-- The long id of the substack named pName of the main stack pMain (a long
-- id), as text: also of one that the engine does not find by its name, a
-- number (xtbReadsBack then says so of it)
private function xtbSubstackId pName, pMain
   return "stack" && quote & pName & quote && "of" && pMain
end xtbSubstackId

-- True when pStack, the long id of a stack in memory, can be used to name
-- it: it reads back (the core's xtaIsPlainId), and the engine finds the
-- stack by it (a number for a name is taken for an id)
private function xtbReadsBack pStack
   local tFound, tError
   if not xtaIsPlainId(pStack) then
      return false
   end if
   try
      put there is a pStack into tFound
   catch tError
      put false into tFound
   end try
   return tFound
end xtbReadsBack

-- The substack that pName names as "Sub of Main", each of the two names
-- bare, in quotes, or as stack "...": a long id, or empty. A name may
-- itself hold " of ", so each one in pName is tried as the join.
private function xtbSubstackOfMain pName
   local tFrom, tAt, tSub, tMain, tName
   put 0 into tFrom
   repeat
      put offset(" of ", pName, tFrom) into tAt
      if tAt is 0 then
         exit repeat
      end if
      add tAt to tFrom
      put xtbBareStackName(char 1 to tFrom - 1 of pName) into tSub
      put xtbStackNamedInMemory(xtbBareStackName(char tFrom + 4 to -1 of pName), true) into tMain
      if tSub is not empty and tMain is not empty then
         if not xtaIsPlainId(tMain) then
            return tMain
         end if
         repeat for each line tName in the substacks of tMain
            if ("x" & tName) is ("x" & tSub) then
               return xtbSubstackId(tName, tMain)
            end if
         end repeat
      end if
   end repeat
   return empty
end xtbSubstackOfMain

-- A stack's name out of "Name", stack "Name" or Name
private function xtbBareStackName pText
   put word 1 to -1 of pText into pText
   if pText begins with "stack" and word 1 to -1 of (char 6 to -1 of pText) begins with quote then
      put word 1 to -1 of (char 6 to -1 of pText) into pText
   end if
   if pText begins with quote and pText ends with quote and the number of chars of pText > 1 then
      put char 2 to -2 of pText into pText
   end if
   return pText
end xtbBareStackName

-- The full path of the file pName names, when there is such a file; else
-- empty. It only asks whether the file is there: nothing of it is read.
private function xtbStackFileNamed pName
   local tFile
   put pName into tFile
   if tFile begins with "stack" and quote is in tFile then
      delete char 1 to offset(quote, tFile) of tFile
      if quote is in tFile then
         put char 1 to offset(quote, tFile) - 1 of tFile into tFile
      end if
   end if
   if tFile is empty or return is in tFile or there is not a file tFile then
      return empty
   end if
   if the platform is "Win32" then
      replace backslash with slash in tFile
   end if
   if not (tFile begins with slash or tFile begins with "~" or char 2 of tFile is ":") then
      put the defaultFolder & slash & tFile into tFile
   end if
   return tFile
end xtbStackFileNamed

-- The file that one of the user's main stacks in memory gives for the name
-- pName in its stackFiles, its full path, when that file is there; else
-- empty. A stack listed so is one of the user's program, which the engine
-- finds by that name: among the main stacks in memory, each one's first
-- entry of that name, in any case; a file that is not given whole is
-- beside the stack that lists it, or, for a stack with no file, in the
-- current folder (or in the home folder, when it begins with ~). The
-- stackFiles of the IDE's own stacks are not read, and nothing of the
-- file is: it is only asked whether it is there. (The engine goes on to
-- look for a file that is not there in the current folder and beyond.
-- That is not followed.)
private function xtbStackFileListed pName
   local tMain, tStack, tLines, tOwn, tLine, tAt, tFile, tError
   if pName is empty or return is in pName then
      return empty
   end if
   repeat for each line tMain in the mainStacks
      put empty into tFile
      try
         put the long id of stack tMain into tStack
         put the stackFiles of stack tMain into tLines
         put the filename of stack tMain into tOwn
      catch tError
         next repeat
      end try
      repeat for each line tLine in tLines
         put offset(comma, tLine) into tAt
         -- (as text: "1.0" is no name for a stack listed as "1")
         if tAt > 1 and ("x" & char 1 to tAt - 1 of tLine) is ("x" & pName) then
            put char tAt + 1 to -1 of tLine into tFile
            exit repeat
         end if
      end repeat
      if tFile is empty then
         next repeat
      end if
      if xtbIsIDEStack(tStack) then
         next repeat
      end if
      if not (tFile begins with slash or char 2 of tFile is ":") then
         if tOwn contains slash then
            set the itemDelimiter to slash
            put item 1 to -2 of tOwn & slash & tFile into tFile
         else if not (tFile begins with "~") then
            try
               put the defaultFolder & slash & tFile into tFile
            catch tError
               -- (the current folder is gone, and what was in it)
               next repeat
            end try
         end if
      end if
      if there is a file tFile then
         return tFile
      end if
   end repeat
   return empty
end xtbStackFileListed

-- The stack that the name pName, listed in a stack's stackFiles, stands
-- for once its file's main stack (pMain, a long id) is in memory, as the
-- engine has it: the substack of that name in the file, else the file's
-- main stack, whatever its own name is
private function xtbStackListedIn pMain, pName
   local tSub
   repeat for each line tSub in the substacks of pMain
      if ("x" & tSub) is ("x" & pName) then
         return xtbSubstackId(tSub, pMain)
      end if
   end repeat
   return pMain
end xtbStackListedIn

-- The main stack in memory whose file is pReal (a file's real path, as
-- xtbRealPath gives it), by whatever path it was opened: a long id, or
-- empty
private function xtbStackOfFile pReal
   local tMain, tStack, tFile, tError
   repeat for each line tMain in the mainStacks
      put empty into tFile
      try
         put the long id of stack tMain into tStack
         put the filename of stack tMain into tFile
      catch tError
         next repeat
      end try
      if tFile is not empty and xtbIsSamePath(xtbRealPath(tFile), pReal) then
         return tStack
      end if
   end repeat
   return empty
end xtbStackOfFile

-- True when pA and pB are one path, read as text: without regard to case
-- where the names of files have none (Windows, macOS)
private function xtbIsSamePath pA, pB
   set the caseSensitive to (the platform is not "Win32" and the platform is not "MacOS")
   return ("x" & pA) is ("x" & pB)
end xtbIsSamePath

-- Loads the stack file pFile (pReal is its real path), which the user let
-- a tool load: its stack, a long id; or empty, with what is wrong with
-- the file in xWhy, as the end of a sentence about it. Of a file that is
-- no stack, nothing stays in memory.
private function xtbLoadStackFile pFile, pReal, @xWhy
   local tBefore, tStack, tName, tOwn, tReason, tError
   -- When the engine cannot open a file it goes on to look for one of that
   -- name in the current folder and others, and loads what it finds there:
   -- a file nobody was asked about
   if pFile is not among the lines of the openFiles then
      open file pFile for binary read
      put the result into tReason
      if tReason is not empty then
         put "cannot be opened (" & tReason & ")" into xWhy
         return empty
      end if
      close file pFile
   end if
   put the mainStacks into tBefore
   try
      -- (named once: each mention of a file that does not load loads it
      -- again)
      put the long id of stack pFile into tStack
   catch tError
      put the result into tReason
      put empty into tStack
   end try
   if tStack is empty then
      if tReason is empty or tReason is "file is not a stack" then
         put "is not a stack file" into xWhy
      else
         put "could not be read as a stack (" & tReason & ")" into xWhy
      end if
      return empty
   end if
   -- The engine has one main stack of a name. For a file whose stack has
   -- the name of one in memory it gives the one in memory: another stack
   -- than the one the tool and the user meant. (A HyperCard stack is made
   -- anew from its file, is named as the file is and has no file: that is
   -- the one meant, now and when it is named again. And one of the IDE's
   -- is refused as such by the caller.)
   put the short name of tStack into tName
   if tName is among the lines of tBefore and not xtbIsIDEStack(tStack) then
      put the filename of tStack into tOwn
      set the itemDelimiter to slash
      if not xtbIsSamePath(xtbRealPath(tOwn), pReal) and not (tOwn is empty and tName is the last item of pReal) then
         put "holds a stack named" && quote & tName & quote & ", and another stack of that name is in memory already (" into xWhy
         if tOwn is empty then
            put "it has no file)" after xWhy
         else
            put "its file is" && tOwn & ")" after xWhy
         end if
         put ". Name that stack to work on it, or ask the user to close it first" after xWhy
         return empty
      end if
   else if not xtbIsIDEStack(tStack) then
      -- (the engine looks a path up in the stackFiles of the stacks in
      -- memory too, by its last item, and loads the file it finds there: one
      -- that nobody was asked about)
      put the filename of tStack into tOwn
      if tOwn is not empty and not xtbIsSameFile(tOwn, pReal) then
         xtbForgetLoaded tStack
         put "was not opened: a stack in memory has another file for that name in its stackFiles (" & tOwn & "), and the engine loads that one" into xWhy
         return empty
      end if
   end if
   return tStack
end xtbLoadStackFile

-- True when the file pFile is the one whose real path is pReal, by its own
-- real path or, where that is written in another way, by what is in it
private function xtbIsSameFile pFile, pReal
   local tSame, tError
   if xtbIsSamePath(xtbRealPath(pFile), pReal) then
      return true
   end if
   try
      put (md5Digest(url ("binfile:" & pFile)) is md5Digest(url ("binfile:" & pReal))) into tSame
   catch tError
      put false into tSame
   end try
   return tSame
end xtbIsSameFile

private function xtbTargetStack pName, pDefault
   local tResult, tMain, tStack, tSub, tRule, tFile, tReal, tListed, tBare, tWhy
   put word 1 to -1 of pName into pName
   if pDefault is not empty and not xtaIsPlainId(pDefault) then
      if pName is empty then
         -- (stack "Name", without the word and the marks around it)
         put xtbOddName(char 8 to -2 of pDefault) into tResult["problem"]
         return tResult
      end if
   else if pDefault is not empty then
      if there is a pDefault then
         put the long id of pDefault into tMain
      end if
   end if
   if pName is empty then
      if tMain is empty then
         put "No stack of the user's is open. Begin the batch by creating one (kind" && quote & "stack" & quote & \
               "), or ask the user to open theirs." into tResult["problem"]
         return tResult
      end if
      put tMain into tStack
   else if tMain is not empty and pName is the short name of tMain then
      put tMain into tStack
   else
      if tMain is not empty then
         repeat for each line tSub in the substacks of tMain
            if tSub is pName then
               put xtbSubstackId(tSub, tMain) into tStack
               exit repeat
            end if
         end repeat
      end if
      put xtbStackFileRule() into tRule
      if tStack is empty then
         put xtbStackInMemory(pName) into tStack
      end if
      if tStack is empty and tRule is "load" then
         -- As it was: the engine looks among the stacks in memory, then
         -- for a file of that name, and loads the one it finds
         if there is a stack pName then
            put the long id of stack pName into tStack
         end if
      else if tStack is empty then
         -- A name that one of the user's stacks in memory lists in its
         -- stackFiles is a stack of their program: its file is as a path
         -- given outright (the engine loaded it unasked, and when no name
         -- loaded a file any more, such a stack was not found). Its stack
         -- may be in memory already, under another name than the list's.
         -- (The name may come as stack "Name", as for one in memory.)
         put xtbBareStackName(pName) into tBare
         put xtbStackFileListed(tBare) into tFile
         put (tFile is not empty) into tListed
         if not tListed then
            put xtbStackFileNamed(pName) into tFile
         end if
         -- One file has many paths (a linked folder on the way, "..", ~).
         -- It is known by its real one: a stack of it in memory is found,
         -- one of the IDE's is not taken for the user's, and the user is
         -- asked about each file once and sees where it is.
         if tFile is not empty then
            if not xtaIsPlainId("stack" && quote & tFile & quote) then
               put xtbOddName(tFile) into tResult["problem"]
               return tResult
            end if
            put xtbRealPath(tFile) into tReal
            put xtbStackOfFile(tReal) into tStack
         end if
         if tFile is not empty and tStack is empty then
            -- A stack file that is not in memory. One of the IDE's own is
            -- not looked at at all.
            if xtaBuildIsIDEFile(tFile) then
               put "The file" && tFile && "is one of the IDE's" & xtbWhyIDEs("it", xtbIDEFolderOfFile(tFile)) into tResult["problem"]
               return tResult
            end if
            if tRule is "ask" and xtbStackFileAllowed(tReal) then
               -- (loaded by the path it was named by, which the engine
               -- keeps as the stack's file and finds it by again)
               put xtbLoadStackFile(tFile, tReal, tWhy) into tStack
               if tStack is empty then
                  put "There is no stack named" && quote & pName & quote && "open: the file" && tReal && tWhy & "." into tResult["problem"]
                  return tResult
               end if
            else
               put "The stack file" && tReal && "is not open. Ask the user to open it in the IDE, then name the stack." into tResult["problem"]
               if tRule is "ask" then
                  put tReal into tResult["file"]
               end if
               return tResult
            end if
         end if
         if tListed and xtaIsPlainId(tStack) then
            put xtbStackListedIn(tStack, tBare) into tStack
         end if
      end if
      if tStack is empty then
         put "There is no stack named" && quote & pName & quote && "open." into tResult["problem"]
         return tResult
      end if
   end if
   if not xtbReadsBack(tStack) then
      put xtbOddName(xtbBareStackName(pName)) into tResult["problem"]
      return tResult
   end if
   if xtbIsIDEStack(tStack) then
      put "The stack" && quote & the short name of tStack & quote && "is one of the IDE's" & xtbWhyIDEs("its file", xtbIDEFolderAlone(tStack)) \
            into tResult["problem"]
      return tResult
   end if
   if xtbIsProtected(tStack) then
      put "The stack" && quote & the short name of tStack & quote && "is password-protected, so the assistant does not change or run it." \
            into tResult["problem"]
      return tResult
   end if
   put tStack into tResult["stack"]
   return tResult
end xtbTargetStack

-- True when the user let a tool load the stack file pFile
private function xtbStackFileAllowed pFile
   set the caseSensitive to true
   return pFile is among the lines of sStackFilesAllowed
end xtbStackFileAllowed

--------------------------------------------------------------------------------
-- Opening a stack, and showing one
--
-- What the tools open_stack and show_in_ide do, for the assistant and for
-- the bridge. Nothing here asks: the two ask the user first, in words of
-- their own. A stack opens, and its window goes to a card, with messages
-- locked, so that no handler of it runs; it opens with its own handlers
-- only when the user said yes to just that. What the engine or the IDE
-- would put a dialog up about is looked for before it can, and told in
-- words: a dialog holds the tool until the user answers it. (The engine
-- sends resumeStack to a stack whose window gets the focus. One that comes
-- to the front gets it a moment later, as when the user clicks it, so what
-- is said is that its handlers for opening and for a card do not run.)
--
-- And it opens in an editable window, whatever its style is. "go" opens a
-- stack as its style says, and one whose style is modal would hold the
-- tool until the user closed it. "go" does so to a stack that is open
-- already, too (a palette opened to be edited became a palette again), so
-- a card is gone to "as" what the window is now (xtbToFront).

-- How long the Script Editor is given to load a script, which it does in
-- messages of its own, and how often it is asked, in milliseconds
constant kEditorWait = 3000
constant kEditorLook = 50
-- The most controls that are selected at once
constant kMaxSelected = 100

-- What pPath names for open_stack: a stack in memory (by its name, as
-- xtaTargetStack finds it, or by its file), else a stack file, by its path
-- or by a name that one of the user's stacks lists in its stackFiles.
-- pDefault is the main stack the user works on, whose substacks are looked
-- at first. An array: "problem", why it cannot be opened, in a sentence
-- (and "missing", true when there is no such stack or file); or "stack",
-- its long id, and "open", true when it has a window; or, for a file that
-- is not in memory, "file", its real path, "path", what it is loaded by,
-- and "ask", true when the user is to be asked before it is loaded (a yes
-- is told with xtaBuildAllowStackFile). The file is not read to find this
-- out.
function xtaOpenStackPlan pPath, pDefault
   local tPlan, tError, tFailed
   try
      put xtbOpenStackPlan(pPath, pDefault) into tPlan
   catch tError
      put true into tFailed
   end try
   if tFailed is true then
      -- (a substack named 2024: the engine takes a number for its place)
      put empty into tPlan
      put "The engine cannot find the stack" && quote & xtbShort(word 1 to -1 of pPath) & quote && "by that name:" && xtbErrorMessage(tError) & "." \
            into tPlan["problem"]
   end if
   return tPlan
end xtaOpenStackPlan

private function xtbOpenStackPlan pPath, pDefault
   local tPlan, tName, tBare, tStack, tSub, tFile
   put word 1 to -1 of pPath into tName
   put xtbBareStackName(tName) into tBare
   if tBare is empty then
      put "Give the full path of a stack file, or the name of a stack that is in memory." into tPlan["problem"]
      return tPlan
   end if
   if xtaIsPlainId(pDefault) and there is a pDefault then
      repeat for each line tSub in the substacks of pDefault
         if ("x" & tSub) is ("x" & tBare) then
            put the long id of stack tSub of pDefault into tStack
            exit repeat
         end if
      end repeat
   end if
   if tStack is empty then
      put xtbStackInMemory(tName) into tStack
   end if
   if tStack is empty then
      put xtbStackInMemory(tBare) into tStack
   end if
   if tStack is empty then
      put xtbStackFileListed(tBare) into tFile
      if tFile is not empty then
         put tBare into tPlan["listed"]
      else
         put xtbStackFileNamed(tName) into tFile
      end if
      if tFile is empty then
         put xtbStackFileNamed(tBare) into tFile
      end if
      if tFile is empty then
         put xtbNoStackFile(tBare) into tPlan["problem"]
         put true into tPlan["missing"]
         return tPlan
      end if
      if not xtaIsPlainId("stack" && quote & tFile & quote) then
         put xtbOddName(tFile) into tPlan["problem"]
         return tPlan
      end if
      -- One file has many paths: its stack may be in memory by another
      put tFile into tPlan["path"]
      put xtbRealPath(tFile) into tPlan["file"]
      put xtbStackOfFile(tPlan["file"]) into tStack
      if tStack is empty then
         if xtaBuildIsIDEFile(tFile) then
            put "The file" && tFile && "is one of the IDE's" & xtbWhyIDEs("it", xtbIDEFolderOfFile(tFile)) into tPlan["problem"]
         else if xtbStackFileRule() is "refuse" then
            put "The stack file" && tPlan["file"] && "is not open. Ask the user to open it in the IDE, then name the stack." into tPlan["problem"]
         end if
         put (xtbStackFileRule() is "ask" and not xtbStackFileAllowed(tPlan["file"])) into tPlan["ask"]
         return tPlan
      end if
      if tPlan["listed"] is not empty and xtaIsPlainId(tStack) then
         put xtbStackListedIn(tStack, tBare) into tStack
      end if
   end if
   if not xtaIsPlainId(tStack) then
      put xtbOddName(tBare) into tPlan["problem"]
      return tPlan
   end if
   if xtbIsIDEStack(tStack) then
      put "The stack" && quote & the short name of tStack & quote && "is one of the IDE's" & xtbWhyIDEs("its file", xtbIDEFolderAlone(tStack)) \
            into tPlan["problem"]
      return tPlan
   end if
   put tStack into tPlan["stack"]
   put (the mode of tStack is not 0) into tPlan["open"]
   return tPlan
end xtbOpenStackPlan

-- What to say of a stack in memory or a file, named pName, whose long id
-- does not read back as that stack, so that it is not used (the core's
-- xtaIsPlainId)
private function xtbOddName pName
   if pName is a number then
      return "The engine takes the name of the stack" && quote & pName & quote & ", a number, for the id of a stack, so these tools cannot reach it. " & \
            "The user can rename it."
   end if
   return "The stack" && quote & xtbShort(pName) & quote && "has a quotation mark or a line break in its name, its main stack's or the path of its file, " & \
         "and these tools do not work with such a stack. The user can rename it."
end xtbOddName

-- True when the main stack pStack (whose own long id is plain: with a file,
-- its name is not in that) or a substack of it has such a name
private function xtbHasOddName pStack
   local tName
   put the short name of pStack into tName
   if not xtaIsPlainId("stack" && quote & tName & quote) then
      return true
   end if
   repeat for each line tName in the substacks of pStack
      if quote is in tName then
         return true
      end if
      -- (each line of a name with a line break is no substack's; a number
      -- is taken for the place of one)
      if tName is not a number and there is not a stack tName of pStack then
         return true
      end if
   end repeat
   return false
end xtbHasOddName

-- What to say of pName, which names no stack in memory and no file
private function xtbNoStackFile pName
   replace return with space in pName
   if slash is in pName or (the platform is "Win32" and backslash is in pName) then
      if there is a folder pName then
         return pName && "is a folder, not a stack file. Give the path of a stack file in it."
      end if
      return "There is no file" && pName & "."
   end if
   return "There is no stack named" && quote & pName & quote && "in memory, and no file of that name. Give the full path of the stack file."
end xtbNoStackFile

-- Opens what pPlan (xtaOpenStackPlan's, once the user has been asked)
-- names, in an editable window clear of the IDE's menu bar and Tools
-- palette, and tells the IDE as it hears of any stack that opens. A stack
-- that has a window already comes to the front. It opens to be edited, with
-- the pointer tool; and one that brings native code (its externals) opens
-- only with pRunHandlers. With that true the
-- stack's own handlers run as it opens (preOpenStack, openStack,
-- openCard): that is code from a file, and the caller asks the user about
-- it every time. Returns an array: "ok", true when the stack is open now;
-- "text", what was done, or why nothing was, for the model; "brief", when
-- it is open, the same for a model that the user has not let read that
-- stack: with nothing of what is in it; "summary", a line for the user;
-- "stack", its long id, when it is open; "loaded", true when it came into
-- memory with this; and "kind", "hypercard" for a file that is a HyperCard
-- stack, which is imported, not opened. A stack that is refused does not
-- stay in memory.
function xtaOpenStackFile pPlan, pRunHandlers
   local tResult, tLoaded, tOldLock, tOldDefault, tOldScreen, tError, tFailed
   put the lockScreen into tOldScreen
   put the lockMessages into tOldLock
   put the defaultStack into tOldDefault
   try
      put xtbOpenPlanned(pPlan, pRunHandlers is true, tLoaded) into tResult
   catch tError
      put true into tFailed
   end try
   if tFailed is true then
      put xtbNotOpened(xtbErrorMessage(tError)) into tResult
   end if
   if tResult["ok"] is not true and tLoaded is not empty then
      xtbForgetLoaded tLoaded
   end if
   set the lockMessages to tOldLock
   xtbRestoreDefaultStack tOldDefault
   if tResult["tool"] is true then
      -- (its Tools palette shows which one is chosen)
      xtbTellIDE "ideToolChanged"
   end if
   if tResult["opened"] is true then
      xtbTellIDEOfOpen tResult["stack"]
   end if
   if tResult["ok"] is true and xtbOpenScriptOnly(tResult["stack"]) then
      put return & "The IDE opens its script in the Script Editor." after tResult["text"]
      put return & "The IDE opens its script in the Script Editor." after tResult["brief"]
   end if
   xtbScreenAsItWas tOldScreen
   return tResult
end xtaOpenStackFile

-- The Script Editor locks the screen as it goes to a line, and leaves it to
-- the engine to unlock it once every handler is over. The assistant's go on
-- until the question is answered, waiting with messages, and until then no
-- window would be drawn. pWasLocked is the lockScreen from before.
private command xtbScreenAsItWas pWasLocked
   if pWasLocked is true then
      exit xtbScreenAsItWas
   end if
   -- (it is locked as many times as it was asked to be)
   repeat 100 times
      if the lockScreen is not true then
         exit repeat
      end if
      unlock screen
   end repeat
end xtbScreenAsItWas

private function xtbNotOpened pWhy
   local tResult
   put false into tResult["ok"]
   put "Nothing was opened:" && pWhy into tResult["text"]
   put "Could not open the stack" into tResult["summary"]
   return tResult
end xtbNotOpened

-- xtaOpenStackFile's work, with messages locked but while the stack's own
-- handlers run. xLoaded is the main stack it loaded, a long id, while that
-- is to go again when nothing comes of the opening.
private function xtbOpenPlanned pPlan, pRun, @xLoaded
   local tResult, tStack, tMain, tName, tShared, tRan, tHow, tPlace, tTool
   put false into tResult["ok"]
   if pPlan["problem"] is not empty then
      return xtbNotOpened(pPlan["problem"])
   end if
   lock messages
   put pPlan["stack"] into tStack
   if tStack is empty then
      -- (the user may have opened it while they were asked)
      put xtbStackOfFile(pPlan["file"]) into tStack
      if tStack is not empty then
         if not xtaIsPlainId(tStack) then
            return xtbNotOpened(xtbOddName(pPlan["file"]))
         end if
         if xtbIsIDEStack(tStack) then
            return xtbNotOpened("It is one of the IDE's stacks.")
         end if
      end if
   else if xtbIsStaleStack(tStack) or there is not a tStack then
      -- (stale is asked first, without the id being evaluated: one of a
      -- file that is not in memory any more would load it)
      return xtbNotOpened("The stack was closed, or saved as another file, while the user was asked.")
   end if
   if tStack is empty then
      put xtbLoadToOpen(pPlan, tResult) into tStack
      if tStack is empty then
         return tResult
      end if
      put tStack into xLoaded
      put true into tResult["loaded"]
   end if
   if pPlan["listed"] is not empty then
      put xtbStackListedIn(xtbMainStackOf(tStack), pPlan["listed"]) into tStack
      if not xtaIsPlainId(tStack) then
         return xtbNotOpened(xtbOddName(pPlan["listed"]))
      end if
   end if
   if the mode of tStack is not 0 then
      return xtbOpenAlready(tStack)
   end if
   put xtbMainStackOf(tStack) into tMain
   put the short name of tStack into tName
   -- (the IDE reads the long ids of the stacks that are open, too)
   if xtbHasOddName(tMain) then
      if pPlan["file"] is empty then
         put "The stack" && quote & tName & quote & ", or one that is kept in one file with it, has" into tHow
      else
         put "The file" && pPlan["file"] && "holds a stack with" into tHow
      end if
      return xtbNotOpened(tHow && "a quotation mark or a line break in its name, and these tools do not open such a stack. " & \
            "The user can open it, and rename that one.")
   end if
   -- When a stack's opening handlers run, the IDE's do too, and one of them
   -- puts a warning up when another stack in memory has a name of this
   -- one's. (Two main stacks of one name are never in memory together:
   -- xtbLoadStackFile.)
   put xtbSharedNames(tMain) into tShared
   if pRun and tShared is not empty and tStack is tMain then
      return xtbNotOpened(xtbNamesInText(tShared) && "in the stack" && quote & tName & quote && \
            "is also the name of another stack in memory, and the IDE would show the user a warning about it while the stack's own handlers run. " & \
            "Open it without run_handlers, or ask the user to close the other stack first.")
   end if
   -- The engine loads the libraries a stack lists in its externals as its
   -- window opens, and they run, with messages locked too. (Its substacks'
   -- load as theirs do, which the user may open next.)
   if not pRun and xtbNativeCode(tMain) is not empty then
      return xtbNotOpened("The stack" && quote & tName & quote && "brings native code (its externals:" && xtbNamesInText(xtbNativeCode(tMain)) & \
            "), which the engine loads and runs as the window opens. With run_handlers it opens as it is, once the user has said yes to that.")
   end if
   put the topLeft of tStack into tPlace
   xtbPlaceWindow tStack
   if pRun then
      unlock messages
      put xtbOpenInItsMessage(tStack) into tRan
      lock messages
      if tRan["refused"] is not empty then
         return xtbNotOpened(tRan["refused"])
      end if
      -- From here on what it did is done: it is not taken away again
      put empty into xLoaded
      put xtbHowItRan(tRan) into tHow
      if xtbIsStaleStack(tStack) or there is not a tStack then
         put xtbNotOpened("The stack" && quote & tName & quote && "is not in memory any more: its own handlers closed it as it opened." & tHow) into tResult
         return tResult
      end if
      if the mode of tStack is 0 then
         put xtbNotOpened("The stack" && quote & tName & quote && "is in memory, and has no window: its own handlers closed it as it opened." & tHow) into tResult
         return tResult
      end if
   else
      xtbScaleAsIDE tStack
      -- With the browse tool the stack is in use as soon as it is open: the
      -- engine puts the caret into a field and sends idle, and its handlers
      -- run. It opens to be edited, with the tool for that.
      put the tool into tTool
      if tTool begins with "browse" then
         choose pointer tool
         put true into tResult["tool"]
      end if
      toplevel tStack
      if the mode of tStack is 0 then
         return xtbNotOpened("The engine did not open a window for the stack" && quote & tName & quote & ".")
      end if
   end if
   -- (again: now the window has the title bar and the border it really has,
   -- and its own handlers may have moved it)
   xtbPlaceWindow tStack
   put empty into xLoaded
   put true into tResult["ok"]
   put true into tResult["opened"]
   put tStack into tResult["stack"]
   if tResult["tool"] is true then
      put " The pointer tool (Edit) is chosen now, so that it can be edited: to use it, the user chooses the browse tool (Run)." into tHow
   end if
   if not pRun and the topLeft of tStack is not tPlace then
      put " Its window was moved clear of the IDE's own." after tHow
   end if
   put xtbOpenedText(tStack, pRun, tHow, tShared, false) into tResult["text"]
   put xtbOpenedText(tStack, pRun, tHow, tShared, true) into tResult["brief"]
   put "Opened the stack" && quote & the short name of tStack & quote into tResult["summary"]
   if pRun then
      put " with its own handlers" after tResult["summary"]
   end if
   return tResult
end xtbOpenPlanned

-- Loads the file of pPlan (xtaOpenStackPlan's): its main stack, a long id,
-- or empty, with xResult as xtaOpenStackFile returns it. Only a file that
-- the user let a tool load, where the rule is to ask.
private function xtbLoadToOpen pPlan, @xResult
   local tStack, tBefore, tWhy, tRule, tFile
   put pPlan["file"] into tFile
   put xtbStackFileRule() into tRule
   if tRule is "refuse" or (tRule is "ask" and not xtbStackFileAllowed(tFile)) then
      put xtbNotOpened("The user has not let the stack file" && tFile && "be opened.") into xResult
      return empty
   end if
   if there is not a file pPlan["path"] then
      put xtbNotOpened("There is no file" && tFile && "any more.") into xResult
      return empty
   end if
   -- (the engine would make a stack of it, without what the IDE's import
   -- does for its scripts, its look and its sounds)
   if xtbIsHyperCardFile(pPlan["path"]) then
      put xtbNotOpened("The file" && tFile && "is a HyperCard stack, which is imported, not opened.") into xResult
      put "hypercard" into xResult["kind"]
      return empty
   end if
   put the mainStacks into tBefore
   put xtbLoadStackFile(pPlan["path"], tFile, tWhy) into tStack
   if tStack is empty then
      -- (the engine's words for the two, "stack was produced by a newer
      -- version" and "stack is corrupted, check for ~ backup file")
      if "newer version" is in tWhy then
         put "was saved by a newer version of the engine than this IDE's, which cannot read it" into tWhy
      else if "corrupt" is in tWhy then
         put "is damaged, and the engine cannot read it. There may be a backup copy beside it, whose name ends with ~" into tWhy
      end if
      put xtbNotOpened("The file" && tFile && tWhy & ".") into xResult
      return empty
   end if
   if the short name of tStack is among the lines of tBefore then
      -- (the engine has one main stack of a name, and gave the one that was
      -- there: xtbLoadStackFile lets one of the IDE's through)
      put xtbNotOpened("The file" && tFile && "holds a stack named" && quote & the short name of tStack & quote & \
            ", and a stack of the IDE's has that name: the two cannot be in memory together.") into xResult
      return empty
   end if
   if xtbIsIDEStack(tStack) then
      put xtbNotOpened("The stack" && quote & the short name of tStack & quote && "in the file" && tFile && "is one of the IDE's" & \
            xtbWhyIDEs("its file", xtbIDEFolderAlone(tStack))) into xResult
      xtbForgetLoaded tStack
      return empty
   end if
   return tStack
end xtbLoadToOpen

-- True when the file begins as a HyperCard stack does, or a MacBinary,
-- AppleSingle or BinHex copy of one, as the IDE's import (and the bridge's
-- mcbIsHyperCardFile) tells
private function xtbIsHyperCardFile pFile
   local tHeader
   open file pFile for binary read
   if the result is not empty then
      return false
   end if
   read from file pFile for 256
   put it into tHeader
   close file pFile
   if byte 5 to 8 of tHeader is "STAK" then
      return true
   end if
   if byte 1 to 4 of tHeader is (numToByte(0) & numToByte(5) & numToByte(22) & numToByte(0)) then
      return true
   end if
   if byteToNum(byte 1 of tHeader) is 0 and byteToNum(byte 75 of tHeader) is 0 and byteToNum(byte 83 of tHeader) is 0 then
      return byte 66 to 69 of tHeader is "STAK"
   end if
   return "BinHex" is in tHeader
end xtbIsHyperCardFile

-- Takes the main stack pStack, which was loaded for an opening that came to
-- nothing, out of memory again; its file is not touched
private command xtbForgetLoaded pStack
   local tOldLock, tError
   put the lockMessages into tOldLock
   lock messages
   try
      if not xtbIsStaleStack(pStack) then
         -- (LiveCode 9.6.3 crashes when the defaultStack is deleted)
         set the defaultStack to the short name of me
         set the cantDelete of pStack to false
         delete pStack
      end if
   catch tError
   end try
   set the lockMessages to tOldLock
end xtbForgetLoaded

-- The native libraries that the main stack pStack and its substacks list
-- in their externals, one per line
private function xtbNativeCode pStack
   local tStack, tLine, tCode
   repeat for each line tStack in (pStack & return & xtaSubstacks(pStack))
      repeat for each line tLine in the externals of tStack
         if word 1 to -1 of tLine is not empty and tLine is not among the lines of tCode then
            put tLine & return after tCode
         end if
      end repeat
   end repeat
   delete the last char of tCode
   return tCode
end xtbNativeCode

-- The names that the main stack pStack and its substacks have in common
-- with another main stack in memory or its substacks, one per line
private function xtbSharedNames pStack
   local tOwn, tMain, tName, tShared
   put the short name of pStack & return & the substacks of pStack into tOwn
   repeat for each line tMain in the mainStacks
      if the long id of stack tMain is pStack then
         next repeat
      end if
      repeat for each line tName in (tMain & return & the substacks of stack tMain)
         if tName is not empty and tName is among the lines of tOwn and tName is not among the lines of tShared then
            put tName & return after tShared
         end if
      end repeat
   end repeat
   delete the last char of tShared
   return tShared
end xtbSharedNames

-- pNames, one per line, each in quotes, with commas between
private function xtbNamesInText pNames
   local tName, tText
   repeat for each line tName in pNames
      put quote & tName & quote & ", " after tText
   end repeat
   delete char -2 to -1 of tText
   return tText
end xtbNamesInText

-- Moves the window of pStack clear of the IDE's own and onto the screen, as
-- a new stack's is; one that shows nothing, or fills the screen, stays
private command xtbPlaceWindow pStack
   if the visible of pStack is not true or the fullScreen of pStack is true then
      exit xtbPlaceWindow
   end if
   xtaKeepClear pStack
end xtbPlaceWindow

-- The size the user looks at the stack in, which the IDE keeps in it and
-- its own preOpenStack sets: that does not run while messages are locked
private command xtbScaleAsIDE pStack
   local tScale, tError
   try
      put the cREVGeneral["scalefactor"] of pStack into tScale
      if tScale is a number and tScale is not 1 then
         set the scaleFactor of pStack to tScale
      end if
   catch tError
   end try
end xtbScaleAsIDE

-- The openings under way, by number, each an array: "stack"; "state"
-- ("asked", "begun" once its message has come, and "ended" once the opening
-- has come back); and "error", what its handlers threw
local sOpens, sOpenCount

-- Has xtaOpenNow open pStack, whose own handlers then run, in a message of
-- its own, waits until it has, and gives what it kept (sOpens), as
-- xtbRunInItsMessage does and for the same reason: a handler of the stack's
-- that leaves every handler that is running (exit to top) would take the
-- call or the question that asked for this along.
private function xtbOpenInItsMessage pStack
   local tKey, tMessage, tError, tDone
   add 1 to sOpenCount
   put sOpenCount into tKey
   put pStack into sOpens[tKey]["stack"]
   put "asked" into sOpens[tKey]["state"]
   send "xtaOpenNow" && tKey to me in 0 milliseconds
   put the result into tMessage
   try
      wait until sOpens[tKey]["state"] is not "asked" or not xtbIsPending(tMessage) with messages
   catch tError
   end try
   if sOpens[tKey]["state"] is "asked" then
      cancel tMessage
      if tError is not empty then
         -- (the wait ends with an error only when the user stops it)
         put "The user stopped it before it began." into sOpens[tKey]["refused"]
      else
         -- (a script that ran meanwhile cancelled the message)
         xtaOpenNow tKey
      end if
   end if
   put sOpens[tKey] into tDone
   delete variable sOpens[tKey]
   return tDone
end xtbOpenInItsMessage

-- The message that carries out the opening pKey (xtbOpenInItsMessage)
on xtaOpenNow pKey
   local tError
   if sOpens[pKey]["state"] is not "asked" then
      exit xtaOpenNow
   end if
   put "begun" into sOpens[pKey]["state"]
   try
      if xtbIsStaleStack(sOpens[pKey]["stack"]) then
         put "The stack was closed before it opened." into sOpens[pKey]["refused"]
      else
         toplevel sOpens[pKey]["stack"]
      end if
   catch tError
      put tError into sOpens[pKey]["error"]
   end try
   put "ended" into sOpens[pKey]["state"]
end xtaOpenNow

-- What there is to say of how a stack's own handlers ran as it opened
-- (pRan, xtbOpenInItsMessage's), after a space, or empty when all went well
private function xtbHowItRan pRan
   if pRan["error"] is not empty then
      if xtbWasStopped(pRan["error"]) then
         return " The user stopped them before they were done."
      end if
      return " An error stopped them, and what comes after it did not run:" & return & xtaErrorText(pRan["error"]) & return
   end if
   if pRan["state"] is not "ended" then
      return " One of them left every handler that was running (exit to top), so what comes after it did not run."
   end if
   return empty
end xtbHowItRan

-- The answer for the stack pStack, which has a window already: it comes to
-- the front as it is
private function xtbOpenAlready pStack
   local tResult, tHow
   if the mode of pStack is among the items of "1,2,3,4,12" then
      xtbToFront pStack
   end if
   put true into tResult["ok"]
   put pStack into tResult["stack"]
   put "was open already" into tHow
   if the visible of pStack then
      put ", and is in front now" after tHow
   end if
   put ". It was not opened again, so none of its handlers ran." & return after tHow
   put "The stack" && xtbNameAndFile(pStack) && tHow & xtbStackFacts(pStack, empty, false) into tResult["text"]
   put "The stack" && quote & the short name of pStack & quote && tHow & xtbStackFacts(pStack, empty, true) into tResult["brief"]
   put "The stack" && quote & the short name of pStack & quote && "was open already" into tResult["summary"]
   return tResult
end xtbOpenAlready

-- Brings the window of pStack to the front, minimized or not, as what it
-- is (a palette stays one); and with pCard, the long id of a card of it, goes
-- to that card. Messages are to be locked. "go" alone would open the window
-- again as the stack's style says, where that is not what it is now.
private command xtbToFront pStack, pCard
   switch the mode of pStack
      case 3
         if pCard is empty then
            modeless pStack
         else
            go pCard as modeless
         end if
         break
      case 4
         if pCard is empty then
            palette pStack
         else
            go pCard as palette
         end if
         break
      default
         if pCard is empty then
            toplevel pStack
         else
            go pCard as toplevel
         end if
   end switch
end xtbToFront

-- The answer's text for pStack, just opened: with its own handlers when
-- pRun is true, of which pHow says how they ran (pBrief is xtbStackFacts')
private function xtbOpenedText pStack, pRun, pHow, pShared, pBrief
   local tText
   if pBrief then
      put "Opened the stack" && quote & the short name of pStack & quote into tText
   else
      put "Opened the stack" && xtbNameAndFile(pStack) into tText
   end if
   if the visible of pStack and the mode of pStack is 1 then
      put " in an editable window" after tText
   end if
   if pRun then
      put ", and let its own handlers (preOpenStack, openStack, openCard) run as it opened." & pHow after tText
   else
      put ". Messages were locked as it opened, so its opening handlers (preOpenStack, openStack, openCard) did not run. Now that it is open, " & \
            "its other handlers can, as when the user opens it." & pHow after tText
   end if
   if the last char of tText is not return then
      put return after tText
   end if
   return tText & xtbStackFacts(pStack, pShared, pBrief)
end xtbOpenedText

-- pStack for an answer: its name in quotes, then its file, and for a
-- substack its main stack, between brackets
private function xtbNameAndFile pStack
   local tFile, tText
   put the effective filename of pStack into tFile
   if tFile is empty then
      put "never saved" into tFile
   end if
   put quote & the short name of pStack & quote && "(" into tText
   if the owner of pStack is not empty then
      put "a substack of" && quote & the short name of the owner of pStack & quote & ", " after tText
   end if
   return tText & tFile & ")"
end xtbNameAndFile

-- What the model is told of a stack that is open: its cards and their
-- size, its substacks, and what keeps the other tools or the user from
-- working in it. pShared is xtbSharedNames'. With pBrief true, nothing of
-- what is in it: the user has not let the model read it.
private function xtbStackFacts pStack, pShared, pBrief
   local tText, tMain, tCount, tProtected
   put xtbMainStackOf(pStack) into tMain
   put xtbIsProtected(pStack) into tProtected
   put the number of cards of pStack into tCount
   if the scriptOnly of tMain is true then
      put "It is a script-only stack: a script, and no window to look at." into tText
   else if not pBrief then
      if tCount is 1 then
         put "It has 1 card," into tText
      else
         put "It has" && tCount && "cards," into tText
      end if
      put space & the width of pStack && "by" && the height of pStack && "pixels" after tText
      if tProtected then
         put "." after tText
      else
         put ", and is on" && xtbNamed(xtbCurrentCard(pStack)) & "." after tText
      end if
   end if
   if pStack is tMain and the substacks of pStack is not empty and not pBrief then
      put return & "Its substacks:" && xtbNamesInText(the substacks of pStack) & "." after tText
   end if
   if pShared is not empty and not pBrief then
      put return & "Another stack in memory has this name too:" && xtbNamesInText(pShared) & ". Name such a substack with its main stack, as" && \
            quote & "Sub of Main" & quote & "." after tText
   end if
   if the scriptOnly of tMain is not true and the visible of pStack is not true then
      put return & "Its window is hidden (its visible is false), so the user does not see it." after tText
   end if
   if the cantModify of pStack is true then
      put return & "Its cantModify is true: the user cannot select or edit what is in it until that is off." after tText
   end if
   if tProtected then
      put return & "It is password-protected, so the other tools do not read or change it." after tText
   else
      put return & "read_stack gives its outline" after tText
      if pBrief then
         put ", once the user lets you read it" after tText
      end if
      if pStack is tMain then
         put ". The other tools work on it when no stack is named." after tText
      else
         -- (the tools' own stack is always a main stack)
         put ". In the other tools, name it as" && quote & the short name of pStack && "of" && the short name of tMain & quote & "." after tText
      end if
   end if
   if char 1 of tText is return then
      delete char 1 of tText
   end if
   return tText
end xtbStackFacts

-- Tells the IDE of the stack pStack, which opened just now, what its own
-- handlers tell it of any stack that opens (they do not run while messages
-- are locked, and hearing it twice does no harm): the recent files have
-- it, the Project Browser lists it, and the menus follow. It is not marked
-- as edited.
private command xtbTellIDEOfOpen pStack
   local tMain, tError
   put xtbMainStackOf(pStack) into tMain
   if the effective filename of tMain is not empty then
      try
         revIDEAddRecentStack the effective filename of tMain
      catch tError
      end try
   end if
   -- (its card: some of the IDE's libraries take the card's owner)
   xtbTellIDE "ideOpenStack", xtbCurrentCard(pStack)
   xtbTellIDE "ideActiveStacksChanged"
end xtbTellIDEOfOpen

-- A script-only stack has no window to look at: its script opens in the
-- Script Editor, as with File > Open Stack. True when pStack is one, and
-- there is a Script Editor that takes it.
private function xtbOpenScriptOnly pStack
   local tMain, tFailed, tError
   put xtbMainStackOf(pStack) into tMain
   if the scriptOnly of tMain is not true or not xtbHasScriptEditor(tMain) or xtbHasOutsideEditor() then
      return false
   end if
   try
      revIDEEditScriptOfObject tMain
   catch tError
      put true into tFailed
   end try
   return tFailed is not true
end xtbOpenScriptOnly

-- What a tool call of show_in_ide asks for (pInput, parsed JSON), as
-- xtaShowInIDE takes it. A list that holds something else than text and
-- numbers does not pass for a shorter one.
function xtaShowInput pInput
   local tWhat, tKey, tNode, tIndex, tId, tIds
   repeat for each item tKey in "stack,card,script_of,line,handler"
      put word 1 to -1 of xtaJsonText(xtaJsonMember(pInput, tKey)) into tWhat[tKey]
   end repeat
   put xtaJsonMember(pInput, "select") into tNode
   if xtaJsonType(tNode) is "array" then
      repeat with tIndex = 1 to xtaJsonCount(tNode)
         put word 1 to -1 of xtaJsonText(xtaJsonItem(tNode, tIndex)) into tId
         if tId is empty then
            put "nothing" into tId
         end if
         put tId & return after tIds
      end repeat
   else
      -- (one id, or several in a text)
      put xtaJsonText(tNode) into tIds
      replace comma with return in tIds
      replace space with return in tIds
   end if
   put tIds into tWhat["select"]
   return tWhat
end xtaShowInput

-- What show_in_ide does: brings a stack's window to the front, goes to a
-- card of it, selects controls, or opens a script in the Script Editor. It
-- changes what the user sees and nothing else, so nobody asks them. pWhat
-- is an array of what to show, each empty when it is not asked for:
-- "stack", a stack's name (else the one the user works on, pDefault);
-- "card", a card's id; "select", the ids of controls, one per line;
-- "script_of", an id, or "stack" for the stack's own script; and "line", a
-- number, or "handler", a name, in that script. All of it is looked up
-- before anything moves, so that nothing is half shown. And "unread", true
-- when the text goes to a model that the user has not let read that stack:
-- it then names what is in the stack by the ids alone, and tells nothing of
-- a script. Returns an array: "ok", "text" and "summary", as
-- xtaOpenStackFile's (the summary, a line for the user, has the names).
function xtaShowInIDE pWhat, pDefault
   local tShow, tResult, tStack, tText, tDone, tOldLock, tOldDefault, tOldScreen, tError, tFailed, tUnread
   put xtbShowPlan(pWhat, pDefault) into tShow
   if tShow["problem"] is not empty then
      put false into tResult["ok"]
      put "Nothing was shown:" && tShow["problem"] into tResult["text"]
      put "Could not show it" into tResult["summary"]
      return tResult
   end if
   put tShow["stack"] into tStack
   put true into tResult["ok"]
   put (pWhat["unread"] is true) into tUnread
   put the lockScreen into tOldScreen
   if tShow["window"] is true then
      put the lockMessages into tOldLock
      put the defaultStack into tOldDefault
      lock messages
      try
         put xtbShowWindow(tStack, tShow["card"], tUnread) into tDone
      catch tError
         put true into tFailed
      end try
      set the lockMessages to tOldLock
      xtbRestoreDefaultStack tOldDefault
      if tFailed is true then
         put false into tResult["ok"]
         put "Nothing was shown:" && xtbErrorMessage(tError) into tResult["text"]
         put "Could not show it" into tResult["summary"]
         return tResult
      end if
      put tDone["text"] & return into tText
      put "Showed" && xtbNamed(tStack) into tResult["summary"]
      if tShow["card"] is not empty then
         put "Showed" && xtbNamed(tShow["card"], true) && "of" && xtbNamed(tStack) into tResult["summary"]
      end if
   end if
   if tShow["ids"] is not empty then
      put xtbShowSelected(tShow["ids"], xtbCurrentCard(tStack), tUnread) into tDone
      put tDone["text"] & return after tText
      if tDone["ok"] is not true then
         put false into tResult["ok"]
      else
         put "Selected" && tDone["count"] && "on" && xtbNamed(xtbCurrentCard(tStack), true) && "of" && xtbNamed(tStack) into tResult["summary"]
      end if
   end if
   if tShow["script of"] is not empty then
      put xtbShowScript(tShow["script of"], tShow["line"], tShow["handler"], tUnread) into tDone
      put tDone["text"] & return after tText
      if tDone["ok"] is not true then
         put false into tResult["ok"]
      else
         put "Showed the script of" && xtbNamed(tShow["script of"], true) into tResult["summary"]
         if word 1 of tShow["script of"] is not "stack" then
            put " of" && xtbNamed(tStack) after tResult["summary"]
         end if
      end if
   end if
   xtbScreenAsItWas tOldScreen
   delete the last char of tText
   put tText into tResult["text"]
   return tResult
end xtaShowInIDE

-- What xtaShowInIDE is to show, looked up: an array with "problem", or
-- "stack"; "window", true when the stack's window comes to the front;
-- "card", when a card of it is to be shown; "ids", the controls', one per
-- line; "script of", an object, and "line" and "handler" in its script;
-- and "unread", pWhat's. Nothing is changed, and no file is loaded.
private function xtbShowPlan pWhat, pDefault
   local tShow, tPlan, tStack, tName, tId, tIds, tScriptOf
   put word 1 to -1 of pWhat["stack"] into tName
   put word 1 to -1 of pWhat["card"] into tId
   put word 1 to -1 of pWhat["select"] into tIds
   put word 1 to -1 of pWhat["script_of"] into tScriptOf
   put (pWhat["unread"] is true) into tShow["unread"]
   if tName is empty then
      if pDefault is not empty and not xtaIsPlainId(pDefault) then
         -- (stack "Name", without the word and the marks around it)
         put xtbOddName(char 8 to -2 of pDefault) into tShow["problem"]
         return tShow
      end if
      if pDefault is empty or there is not a pDefault then
         put "The user has no stack of their own open. Name one that is in memory, or open one with open_stack." into tShow["problem"]
         return tShow
      end if
      put the long id of pDefault into tStack
   else
      put xtaOpenStackPlan(tName, pDefault) into tPlan
      put tPlan["stack"] into tStack
      if tPlan["missing"] is true then
         put "There is no stack named" && quote & xtbShort(tName) & quote && "in memory." into tShow["problem"]
      else if tPlan["problem"] is not empty then
         put tPlan["problem"] into tShow["problem"]
      else if tStack is empty then
         put "The stack file" && tPlan["file"] && "is not open, and show_in_ide opens no file. open_stack does." into tShow["problem"]
      end if
      if tShow["problem"] is not empty then
         return tShow
      end if
   end if
   put tStack into tShow["stack"]
   put quote & the short name of tStack & quote into tName
   if xtbIsProtected(tStack) and (tId & tIds & tScriptOf) is not empty then
      put "The stack" && tName && "is password-protected: only its window can be shown, with nothing but its name given." into tShow["problem"]
      return tShow
   end if
   -- (a script-only stack has a script to show, and no window)
   if the scriptOnly of xtbMainStackOf(tStack) is true and not xtbIsProtected(tStack) then
      if (tId & tIds) is not empty then
         put "The stack" && tName && "is script-only: it has a script, and no cards or controls to show." into tShow["problem"]
         return tShow
      end if
      if tScriptOf is empty then
         put "stack" into tScriptOf
      end if
   end if
   if tScriptOf is empty or (tId & tIds) is not empty then
      put true into tShow["window"]
      put xtbNoWindowToShow(tStack) into tShow["problem"]
      if tShow["problem"] is not empty then
         return tShow
      end if
   end if
   if tId is not empty then
      put xtbIdProblem(tId, tStack, "card") into tShow["problem"]
      if tShow["problem"] is not empty then
         return tShow
      end if
      put the long id of card id tId of tStack into tShow["card"]
   end if
   if tIds is not empty then
      xtbShowPlanSelect tIds, tShow
      if tShow["problem"] is not empty then
         return tShow
      end if
   end if
   if tScriptOf is not empty or word 1 to -1 of (pWhat["line"] & pWhat["handler"]) is not empty then
      xtbShowPlanScript tScriptOf, word 1 to -1 of pWhat["line"], word 1 to -1 of pWhat["handler"], tShow
   end if
   return tShow
end xtbShowPlan

-- Why the window of pStack cannot come to the front, in a sentence, or
-- empty when it can
private function xtbNoWindowToShow pStack
   local tName
   put quote & the short name of pStack & quote into tName
   if the mode of pStack is 0 then
      return "The stack" && tName && "is in memory and has no window. open_stack, given its name, opens one."
   end if
   if the visible of pStack is not true then
      return "The stack" && tName && "is hidden (its visible is false), so nothing in it can be shown."
   end if
   if the mode of pStack is not among the items of "1,2,3,4,12" then
      return "The stack" && tName && "is open as a dialog or a menu, which is in front until it closes."
   end if
   return empty
end xtbNoWindowToShow

-- Why pId is not the id of a pKind ("card", "control", or "object" for
-- either) of the stack pStack, in a sentence, or empty when it is
private function xtbIdProblem pId, pStack, pKind
   local tName
   if not xtbIsAnId(pId) then
      return "An id is a whole number from 1, as read_stack gives it, not" && quote & xtbShort(pId) & quote & "."
   end if
   if pKind is not "control" and there is a card id pId of pStack then
      return empty
   end if
   if pKind is not "card" and there is a control id pId of pStack then
      return empty
   end if
   put quote & the short name of pStack & quote into tName
   if pKind is "card" and there is a control id pId of pStack then
      return "The id" && pId && "of the stack" && tName && "is a control's, not a card's: select takes the ids of controls."
   end if
   if pKind is "control" and there is a card id pId of pStack then
      return "The id" && pId && "of the stack" && tName && "is a card's, and select takes the ids of controls."
   end if
   if pKind is "object" then
      put "card or control" into pKind
   end if
   return "The stack" && tName && "has no" && pKind && "with the id" && pId & ". Ids repeat from stack to stack: name the substack it is in as stack."
end xtbIdProblem

-- The controls of xtbShowPlan: pIds, their ids, one per line, into xShow,
-- with the card that has them all when none was asked for: the one that is
-- shown, else the one the first that is not there is on
private command xtbShowPlanSelect pIds, @xShow
   local tStack, tName, tId, tIds, tCard, tAsked, tOther
   put xShow["stack"] into tStack
   put "The stack" && quote & the short name of tStack & quote into tName
   repeat for each line tId in pIds
      put word 1 to -1 of tId into tId
      if tId is empty then
         next repeat
      end if
      put xtbIdProblem(tId, tStack, "control") into xShow["problem"]
      if xShow["problem"] is not empty then
         exit xtbShowPlanSelect
      end if
      -- (as a number: "01004" is the id 1004)
      add 0 to tId
      if tId is not among the lines of tIds then
         put tId & return after tIds
      end if
   end repeat
   if the number of lines of tIds > kMaxSelected then
      put "At most" && kMaxSelected && "controls are selected at once." into xShow["problem"]
      exit xtbShowPlanSelect
   end if
   if the cantModify of tStack is true then
      put tName && "is set not to be changed (its cantModify is true), so the IDE selects nothing in it. Leave select out to show its card." \
            into xShow["problem"]
      exit xtbShowPlanSelect
   end if
   if the mode of tStack is among the items of "3,4" then
      put tName && "is open as a palette or a dialog, not to be edited, so the IDE selects nothing in it. Leave select out to show its card." \
            into xShow["problem"]
      exit xtbShowPlanSelect
   end if
   put xShow["card"] into tCard
   put (tCard is not empty) into tAsked
   if not tAsked then
      put xtbCurrentCard(tStack) into tCard
      repeat for each line tId in tIds
         if xtbOnCard(tId, tCard) is empty then
            put xtbCardWith(tId, tStack) into tOther
            if tOther is not empty then
               put tOther into tCard
            end if
            exit repeat
         end if
      end repeat
   end if
   repeat for each line tId in tIds
      if xtbOnCard(tId, tCard) is empty then
         put xtbCardWith(tId, tStack) into tOther
         if tOther is empty then
            put "The control with the id" && tId && "is on no card, so it cannot be shown." into xShow["problem"]
            exit xtbShowPlanSelect
         end if
         put "The control with the id" && tId && "is on" && xtbTold(tOther, xShow["unread"]) & ", not on" && xtbTold(tCard, xShow["unread"]) & \
               ". What is selected at once is on one card." into xShow["problem"]
         exit xtbShowPlanSelect
      end if
   end repeat
   put char 1 to -2 of tIds into xShow["ids"]
   put tCard into xShow["card"]
end xtbShowPlanSelect

-- The control with the id pId on the card pCard (a long id), whose groups
-- may be on other cards too: its long id there, or empty when it is not on
-- that card. (The card is named by its id: "control id 5 of" a card that a
-- variable holds finds a control of any card.)
private function xtbOnCard pId, pCard
   local tStack, tCardId
   put xtbStackOf(pCard) into tStack
   put the short id of pCard into tCardId
   if there is a control id pId of card id tCardId of tStack then
      return the long id of control id pId of card id tCardId of tStack
   end if
   return empty
end xtbOnCard

-- The script of xtbShowPlan: pScriptOf, whose, and the line pLine or the
-- handler pHandler of it, into xShow
private command xtbShowPlanScript pScriptOf, pLine, pHandler, @xShow
   local tStack, tObject, tScript, tCount, tNames
   put xShow["stack"] into tStack
   if pScriptOf is empty then
      put "A line or a handler is of a script: say whose with script_of (an id, or the word stack for the stack's own)." into xShow["problem"]
      exit xtbShowPlanScript
   end if
   if pScriptOf is "stack" then
      put tStack into tObject
   else
      put xtbIdProblem(pScriptOf, tStack, "object") into xShow["problem"]
      if xShow["problem"] is not empty then
         exit xtbShowPlanScript
      end if
      if there is a card id pScriptOf of tStack then
         put the long id of card id pScriptOf of tStack into tObject
      else
         -- (with its card, which xtbCardWith has the engine look at)
         get xtbCardWith(pScriptOf, tStack)
         put the long id of control id pScriptOf of tStack into tObject
      end if
   end if
   if pLine is not empty and pHandler is not empty then
      put "Give a line or a handler of the script, not both." into xShow["problem"]
      exit xtbShowPlanScript
   end if
   if not xtbHasScriptEditor(tObject) then
      put "There is no Script Editor here to show a script in." into xShow["problem"]
      exit xtbShowPlanScript
   end if
   if xtbHasOutsideEditor() then
      put "The user has the IDE open scripts in an editor outside it, and that is left to them. Tell them which script to open, and the line." \
            into xShow["problem"]
      exit xtbShowPlanScript
   end if
   put the script of tObject into tScript
   if pLine is not empty then
      put max(1, the number of lines of tScript) into tCount
      if pLine is not an integer or pLine < 1 then
         put "A line is a whole number from 1, not" && quote & xtbShort(pLine) & quote & "." into xShow["problem"]
         exit xtbShowPlanScript
      end if
      if pLine > tCount then
         if xShow["unread"] is true then
            put "The script of" && xtbTold(tObject, true) && "has no line" && pLine & "." into xShow["problem"]
         else
            put "The script of" && xtbNamed(tObject) && "ends at line" && tCount & ", so it has no line" && pLine & "." into xShow["problem"]
         end if
         exit xtbShowPlanScript
      end if
   end if
   if pHandler is not empty then
      -- ("on mouseUp" is mouseUp)
      put the last word of pHandler into pHandler
      put xtbHandlerLine(tObject, tScript, pHandler, tNames) into pLine
      if pLine is empty then
         put "The script of" && xtbTold(tObject, xShow["unread"]) && "has no handler" && quote & xtbShort(pHandler) & quote & "." into xShow["problem"]
         if tNames is not empty and xShow["unread"] is not true then
            put " It has" && xtbSomeNames(tNames) & "." after xShow["problem"]
         end if
         exit xtbShowPlanScript
      end if
   end if
   put tObject into xShow["script of"]
   put pLine into xShow["line"]
   put pHandler into xShow["handler"]
end xtbShowPlanScript

-- The line on which the handler pName of the script pScript, pObject's,
-- begins, or empty when it has none; xNames is then those it has, one per
-- line. The engine knows them once the script compiles; one that does not
-- is looked through line by line.
private function xtbHandlerLine pObject, pScript, pName, @xNames
   local tLine, tHandlers
   put the revAvailableHandlers of pObject into tHandlers
   repeat for each line tLine in tHandlers
      if ("x" & word 2 of tLine) is ("x" & pName) then
         return word 3 of tLine
      end if
      put word 2 of tLine & return after xNames
   end repeat
   if tHandlers is not empty then
      return empty
   end if
   return xtbHandlerLineIn(pScript, pName, xNames)
end xtbHandlerLine

-- The same for a script that is only a text
private function xtbHandlerLineIn pScript, pName, @xNames
   local tLine, tNumber, tFirst
   put 0 into tNumber
   repeat for each line tLine in pScript
      add 1 to tNumber
      if word 1 of tLine is "private" then
         delete word 1 of tLine
      end if
      put word 1 of tLine into tFirst
      if tFirst is among the items of "on,command,function,getprop,setprop,before,after" and word 2 of tLine is not empty then
         if ("x" & word 2 of tLine) is ("x" & pName) then
            return tNumber
         end if
         put word 2 of tLine & return after xNames
      end if
   end repeat
   return empty
end xtbHandlerLineIn

-- Brings the window of pStack to the front, on the card pCard when one is
-- given, and says so ("text"; pUnread is xtbTold's)
private function xtbShowWindow pStack, pCard, pUnread
   local tDone, tWasOn
   put xtbCurrentCard(pStack) into tWasOn
   if pCard is empty or pCard is tWasOn then
      xtbToFront pStack
   else
      xtbToFront pStack, pCard
   end if
   put "The stack" && quote & the short name of pStack & quote && "is in front now" into tDone["text"]
   if xtbIsProtected(pStack) then
      put "." after tDone["text"]
      return tDone
   end if
   put ", on" && xtbTold(xtbCurrentCard(pStack), pUnread) & "." after tDone["text"]
   if xtbCurrentCard(pStack) is not tWasOn then
      put " It went to that card with messages locked, so none of its own handlers (closeCard, openCard) ran." after tDone["text"]
   end if
   return tDone
end xtbShowWindow

-- Selects the controls with the ids pIds (one per line) of the card pCard,
-- which is shown, as the IDE does when the user clicks them: they get
-- handles, and the Inspector follows. An array: "ok", "text" (pUnread is
-- xtbTold's) and "count".
private function xtbShowSelected pIds, pCard, pUnread
   local tDone, tId, tControl, tControls, tNames, tNoIDE, tPlain, tOldLock, tError
   put true into tPlain
   repeat for each line tId in pIds
      put xtbOnCard(tId, pCard) into tControl
      if not xtaIsPlainId(tControl) then
         put false into tPlain
      end if
      put tControl & return after tControls
      put xtbTold(tControl, pUnread) & ", " after tNames
   end repeat
   delete the last char of tControls
   delete char -2 to -1 of tNames
   put false into tNoIDE
   -- (the IDE's handler makes a statement of them, which it runs)
   if tPlain then
      try
         revIDESelectObjects tControls
      catch tError
         put true into tNoIDE
      end try
   end if
   if not xtbIsSelected(tControls) then
      put the lockMessages into tOldLock
      lock messages
      try
         select empty
         repeat for each line tControl in tControls
            set the selected of tControl to true
         end repeat
      catch tError
      end try
      set the lockMessages to tOldLock
      xtbTellIDE "ideSelectedObjectChanged"
   end if
   put xtbIsSelected(tControls) into tDone["ok"]
   if tDone["ok"] then
      put "Selected for the user:" && tNames & "." into tDone["text"]
      if tNoIDE then
         put " (There is no IDE here whose Inspector would follow.)" after tDone["text"]
      end if
   else
      put "The IDE did not select" && tNames & "." into tDone["text"]
   end if
   if the number of lines of pIds is 1 then
      put "1 control" into tDone["count"]
   else
      put the number of lines of pIds && "controls" into tDone["count"]
   end if
   return tDone
end xtbShowSelected

-- True when what is selected now is pObjects (long ids, one per line), all
-- of it and nothing else
private function xtbIsSelected pObjects
   local tLine, tCount, tError
   put 0 into tCount
   repeat for each line tLine in the selectedObjects
      add 1 to tCount
      try
         if the long id of tLine is not among the lines of pObjects then
            return false
         end if
      catch tError
         return false
      end try
   end repeat
   return tCount is the number of lines of pObjects
end xtbIsSelected

-- True where there is the IDE's Script Editor, which its libraries answer
-- for: not in an engine without the IDE
private function xtbHasScriptEditor pObject
   local tError
   try
      get revScriptEditor(pObject)
   catch tError
      return false
   end try
   return true
end xtbHasScriptEditor

-- True when the user has the IDE give scripts to an editor outside it (a
-- preference of OXT-Beyond's). No tool has it do so: it starts a program,
-- asks which when none is chosen, and writes the script over the copy of
-- it that the user may be changing there.
private function xtbHasOutsideEditor
   local tOutside, tError
   if xtbStackNamedInMemory("revPreferences", false) is empty then
      return false
   end if
   try
      put the cExternalScriptEditor of stack "revPreferences" into tOutside
   catch tError
   end try
   return tOutside is true
end xtbHasOutsideEditor

-- Opens the script of pObject in the Script Editor, at its line pLine when
-- that is given (where its handler pHandler begins, when that is): in the
-- window the user has open for scripts, where the IDE does so. An array:
-- "ok" and "text" (pUnread is xtbTold's). What the user has typed there and
-- not applied stays: the editor keeps the text of each script it holds.
private function xtbShowScript pObject, pLine, pHandler, pUnread
   local tDone, tWhat, tEditor, tUntil, tError, tFailed, tUnapplied, tText, tFound, tNames, tMark
   put false into tDone["ok"]
   put "the script of" && xtbTold(pObject, pUnread) into tWhat
   try
      revIDEEditScriptOfObject pObject
   catch tError
      put true into tFailed
   end try
   if tFailed is true then
      put "The Script Editor did not open" && tWhat & ":" && xtbErrorMessage(tError) into tDone["text"]
      return tDone
   end if
   -- A new window of the editor's gets its script a few messages later
   put the milliseconds + kEditorWait into tUntil
   repeat
      put xtbEditorWith(pObject) into tEditor
      if tEditor is not empty or the milliseconds > tUntil then
         exit repeat
      end if
      wait kEditorLook milliseconds with messages
   end repeat
   if tEditor is empty then
      put "The Script Editor did not show" && tWhat && "in time." into tDone["text"]
      return tDone
   end if
   put xtbIsUnapplied(tEditor, pObject) into tUnapplied
   if tUnapplied and pHandler is not empty then
      -- Where the handler is in the text the user is changing
      try
         dispatch function "revSEGetScript" to stack tEditor
         put the result into tText
         put xtbHandlerLineIn(tText, pHandler, tNames) into tFound
      catch tError
      end try
      if tFound is not empty then
         put tFound into pLine
      end if
   end if
   put "The Script Editor shows" && tWhat into tDone["text"]
   if pLine is not empty then
      put "true" into tMark
      try
         send "revSEGoExecutionPoint pObject, pLine, tMark" to stack tEditor
      catch tError
         put true into tFailed
      end try
      if tFailed is true then
         put ", but did not go to line" && pLine after tDone["text"]
      else if pHandler is not empty then
         put ", at its handler" && pHandler after tDone["text"]
         if pUnread is not true then
            put " (line" && pLine & ")" after tDone["text"]
         end if
      else
         put ", at line" && pLine after tDone["text"]
      end if
   end if
   put "." after tDone["text"]
   if tUnapplied then
      put " It holds changes that the user has not applied. They are as the user left them, and its lines may not be those of the script as it was last applied." after tDone["text"]
   end if
   put (tFailed is not true) into tDone["ok"]
   return tDone
end xtbShowScript

-- The name of the Script Editor's window that shows the script of pObject
-- now, or empty
private function xtbEditorWith pObject
   local tEditor, tShown, tError
   try
      put revScriptEditor(pObject) into tEditor
      if tEditor is empty then
         return empty
      end if
      send "revSEGetCurrentObject" to stack tEditor
      put the result into tShown
      if tShown is not empty and there is a tShown then
         if the long id of tShown is the long id of pObject then
            return tEditor
         end if
      end if
   catch tError
   end try
   return empty
end xtbEditorWith

-- True when the Script Editor's window pEditor holds changes to the script
-- of pObject that are not applied
private function xtbIsUnapplied pEditor, pObject
   local tLine, tSure
   repeat for each line tLine in xtbUnappliedIn(pEditor, tSure)
      if there is a tLine then
         if the long id of tLine is the long id of pObject then
            return true
         end if
      end if
   end repeat
   return false
end xtbIsUnapplied

-- The objects whose scripts the user changed in the Script Editor's window
-- pEditor and has not applied, one per line; rSure is false when the editor
-- does not say (another IDE's). The editor's own list leaves out a script
-- that does not compile as it stands, which a script that is being written
-- often does not: of the others it holds, the editor is asked one by one.
private function xtbUnappliedIn pEditor, @rSure
   local tChanged, tHeld, tLine, tDirty, tError
   put false into rSure
   try
      send "revSEGetModifiedObjects" to stack pEditor
      put the result into tChanged
      send "listTabs" to group "Script Tabs" of stack pEditor
      put the result into tHeld
      repeat for each line tLine in tHeld
         if tLine is among the lines of tChanged then
            next repeat
         end if
         dispatch "getDirty" to group "Editor" of stack pEditor with tLine
         put the result into tDirty
         if tDirty is true then
            put return & tLine after tChanged
         end if
      end repeat
      put true into rSure
   catch tError
   end try
   return tChanged
end xtbUnappliedIn

-- An object as the model is told of it: as xtbNamed has it, or, with
-- pUnread true (the user has not let the model read its stack), by its id
-- alone: the control with the id 1004. A stack keeps its name.
private function xtbTold pObject, pUnread
   local tId
   put the long id of pObject into tId
   if pUnread is not true or word 1 of tId is "stack" then
      return xtbNamed(pObject)
   end if
   if word 1 of tId is "card" then
      return "the card with the id" && the short id of pObject
   end if
   return "the control with the id" && the short id of pObject
end xtbTold

-- An object as the user would name it, with its id: the button "Go" (id
-- 1004), or, with pNoId true, without it. (A stack imported from HyperCard
-- names its controls as HyperCard did: the card button "Go".)
private function xtbNamed pObject, pNoId
   local tName, tAt
   put the name of pObject into tName
   put offset(quote, tName) into tAt
   if tAt is 0 then
      return "the" && tName
   end if
   put "the" && char 1 to tAt - 2 of tName && quote & the short name of pObject & quote into tName
   if word 2 of tName is not "stack" and pNoId is not true then
      put " (id" && the short id of pObject & ")" after tName
   end if
   return tName
end xtbNamed

--------------------------------------------------------------------------------
-- One change of a batch

-- One change, checked: an array as xtaBuildApply takes it, with "problem"
-- when it cannot be made. xRefs has, by ref, the objects the changes
-- before it create ("type", "name", "change").
private function xtbPlanChange pNode, pIndex, @xPlan, @xRefs
   local tChange, tAction
   if xtaJsonType(pNode) is not "object" then
      put "a change is an object with an action (create, set or delete)" into tChange["problem"]
      return tChange
   end if
   put toLower(word 1 to -1 of xtaJsonText(xtaJsonMember(pNode, "action"))) into tAction
   put tAction into tChange["action"]
   switch tAction
      case "create"
         xtbPlanCreate pNode, pIndex, xPlan, xRefs, tChange
         break
      case "set"
         xtbPlanSet pNode, xPlan, xRefs, tChange
         break
      case "delete"
         xtbPlanDelete pNode, xPlan, xRefs, tChange
         break
      default
         put "the action is create, set or delete, not" && quote & tAction & quote into tChange["problem"]
   end switch
   put xtbUnreadMembers(pNode, tAction) into tChange["notes"]
   return tChange
end xtbPlanChange

-- The members that each action reads, and a batch
constant kCreateMembers = "action,kind,name,ref,widget_kind,group,card,rect,properties,custom_properties,script"
constant kSetMembers = "action,object,properties,custom_properties,script"
constant kDeleteMembers = "action,object"
constant kBatchMembers = "changes,stack"

-- What to say of the members of pNode that pAction ("create", "set",
-- "delete", or "batch" for the batch itself) does not read, one per line:
-- such a member is left out, as it always was, and no longer in silence
-- (a misspelt "propertys" changed nothing and said nothing)
private function xtbUnreadMembers pNode, pAction
   local tKnown, tWhat, tIndex, tName, tNames, tNear, tNotes
   switch pAction
      case "create"
         put kCreateMembers into tKnown
         break
      case "set"
         put kSetMembers into tKnown
         break
      case "delete"
         put kDeleteMembers into tKnown
         break
      case "batch"
         put kBatchMembers into tKnown
         break
      default
         return empty
   end switch
   if pAction is "batch" then
      put "the batch" into tWhat
   else
      put pAction into tWhat
   end if
   put tKnown into tNames
   replace comma with return in tNames
   repeat with tIndex = 1 to xtaJsonCount(pNode)
      put pNode["names"][tIndex] into tName
      if tName is empty or tName is among the items of tKnown then
         next repeat
      end if
      put "the member" && quote & tName & quote && "is not one that" && tWhat && "reads, so it was left out" & return after tNotes
      put line 1 of xtaNearest(tName, tNames, 1) into tNear
      if tNear is not empty then
         put " (the nearest that it reads is" && quote & tNear & quote & ")" before the last char of tNotes
      end if
   end repeat
   delete the last char of tNotes
   return tNotes
end xtbUnreadMembers

private command xtbPlanCreate pNode, pIndex, @xPlan, @xRefs, @xChange
   local tKinds, tKind, tType, tRef, tWidgetKind, tRect, tRectNode
   put xtbKinds() into tKinds
   put xtbKindName(xtaJsonText(xtaJsonMember(pNode, "kind"))) into tKind
   if tKind is empty or tKinds[tKind]["type"] is empty then
      put "there is no kind" && quote & xtaJsonText(xtaJsonMember(pNode, "kind")) & quote & "; the kinds are" && xtbKindList() into xChange["problem"]
      exit xtbPlanCreate
   end if
   put tKind into xChange["kind"]
   put tKinds[tKind]["type"] into tType
   put tType into xChange["type"]
   put word 1 to -1 of xtaJsonText(xtaJsonMember(pNode, "name")) into xChange["name"]
   if xChange["name"] contains return or xChange["name"] contains quote then
      put "a name is one line, without double quotes" into xChange["problem"]
      exit xtbPlanCreate
   end if
   if tType is "stack" then
      if pIndex is not 1 then
         put "a new stack is made by the first change of its batch, and the batch is then in it" into xChange["problem"]
         exit xtbPlanCreate
      end if
      if xChange["name"] is empty then
         put "a new stack needs a name" into xChange["problem"]
         exit xtbPlanCreate
      end if
      -- (among the stacks in memory: "there is a stack" goes on to look for
      -- a file of that name, and loads the one it finds)
      if xtbStackNamedInMemory(xChange["name"], false) is not empty then
         put "a stack named" && quote & xChange["name"] & quote && "is open already: choose another name" into xChange["problem"]
         exit xtbPlanCreate
      end if
   else if xChange["name"] is empty then
      put tKinds[tKind]["name"] into xChange["name"]
   end if

   put word 1 to -1 of xtaJsonText(xtaJsonMember(pNode, "ref")) into tRef
   if tRef is not empty then
      if not matchText(tRef, "^[A-Za-z_][A-Za-z0-9_]*$") then
         put "a ref is one word of letters, digits and _" into xChange["problem"]
         exit xtbPlanCreate
      end if
      if xRefs[tRef]["type"] is not empty then
         put "the ref" && quote & tRef & quote && "is given twice" into xChange["problem"]
         exit xtbPlanCreate
      end if
      put tRef into xChange["ref"]
   end if

   if tType is "widget" then
      put word 1 to -1 of xtaJsonText(xtaJsonMember(pNode, "widget_kind")) into tWidgetKind
      if tWidgetKind is empty then
         put "a widget needs its widget_kind, such as com.livecode.widget.svgpath" into xChange["problem"]
         exit xtbPlanCreate
      end if
      if not (tWidgetKind is among the lines of the loadedExtensions) then
         put "the widget kind" && quote & tWidgetKind & quote && "is not installed. Installed:" && xtbWidgetKinds() into xChange["problem"]
         exit xtbPlanCreate
      end if
      put tWidgetKind into xChange["widgetKind"]
   end if

   if tType is not "stack" and tType is not "card" then
      xtbPlanContainer pNode, xPlan, xRefs, xChange
      if xChange["problem"] is not empty then
         exit xtbPlanCreate
      end if
   end if

   put xtaJsonMember(pNode, "rect") into tRectNode
   if xtaJsonType(tRectNode) is not "missing" and xtaJsonType(tRectNode) is not "null" then
      if tType is "card" then
         put "a card has no rect of its own: set the stack's width and height" into xChange["problem"]
         exit xtbPlanCreate
      end if
      put xtbRect(xtbValue(tRectNode)) into tRect
      if tRect is empty then
         put "a rect is four whole numbers: left, top, right, bottom (right more than left, bottom more than top)" into xChange["problem"]
         exit xtbPlanCreate
      end if
      put tRect into xChange["rect"]
   end if

   xtbPlanValues pNode, tType, xChange, xPlan
   if xChange["problem"] is not empty then
      exit xtbPlanCreate
   end if
   if tRef is not empty then
      put tType into xRefs[tRef]["type"]
      put xChange["name"] into xRefs[tRef]["name"]
      put pIndex into xRefs[tRef]["change"]
      -- (for a later change that sets the widget: xtbStandInWidget)
      put xChange["widgetKind"] into xRefs[tRef]["widgetKind"]
   end if
   put xtbCreateLabel(xChange, xPlan, xRefs) into xChange["label"]
end xtbPlanCreate

-- Where a new control goes: "in" is "card id N", "card ref R", "group id
-- N", "group ref R" or "first card" (of a stack the batch makes)
private command xtbPlanContainer pNode, @xPlan, @xRefs, @xChange
   local tGroupNode, tCardNode, tValue, tStack, tControl
   put xPlan["stack"] into tStack
   put xtaJsonMember(pNode, "group") into tGroupNode
   if xtaJsonType(tGroupNode) is not "missing" and xtaJsonType(tGroupNode) is not "null" then
      put word 1 to -1 of xtaJsonText(tGroupNode) into tValue
      if xRefs[tValue]["type"] is not empty then
         if xRefs[tValue]["type"] is not "group" then
            put "the ref" && quote & tValue & quote && "is a" && xRefs[tValue]["type"] & ", not a group" into xChange["problem"]
            exit xtbPlanContainer
         end if
         put "group ref" && tValue into xChange["in"]
         exit xtbPlanContainer
      end if
      if xtbIsAnId(tValue) and tStack is not empty then
         if there is a control id tValue of tStack then
            put the long id of control id tValue of tStack into tControl
            if word 1 of tControl is "group" then
               put "group id" && tValue into xChange["in"]
               exit xtbPlanContainer
            end if
         end if
      end if
      put "there is no group" && quote & tValue & quote && "(give a group's id, or the ref of a group this batch creates)" into xChange["problem"]
      exit xtbPlanContainer
   end if
   put xtaJsonMember(pNode, "card") into tCardNode
   if xtaJsonType(tCardNode) is "missing" or xtaJsonType(tCardNode) is "null" then
      if xPlan["newStack"] is true then
         put "first card" into xChange["in"]
      else
         put "card id" && the id of xtbCurrentCard(tStack) into xChange["in"]
      end if
      exit xtbPlanContainer
   end if
   put word 1 to -1 of xtaJsonText(tCardNode) into tValue
   if xRefs[tValue]["type"] is not empty then
      if xRefs[tValue]["type"] is not "card" then
         put "the ref" && quote & tValue & quote && "is a" && xRefs[tValue]["type"] & ", not a card" into xChange["problem"]
         exit xtbPlanContainer
      end if
      put "card ref" && tValue into xChange["in"]
      exit xtbPlanContainer
   end if
   if tStack is not empty then
      if tValue is an integer then
         if xtbIsAnId(tValue) and there is a card id tValue of tStack then
            put "card id" && tValue into xChange["in"]
            exit xtbPlanContainer
         end if
      else if tValue is not empty and there is a card tValue of tStack then
         put "card id" && the id of card tValue of tStack into xChange["in"]
         exit xtbPlanContainer
      end if
   end if
   put "there is no card" && quote & tValue & quote && "(give a card's id or name, or the ref of a card this batch creates)" into xChange["problem"]
end xtbPlanContainer

-- The properties that make a field one of the IDE's table fields, as its
-- inspector names them. The IDE keeps them in the field's custom property
-- sets (revIDESetTableProperty in the IDE's library), where its table
-- library reads them, so they are no properties of the engine's.
constant kTableProperties = "basicTableObject,cellEdit,cellFormat,maxColumnCount"

-- The properties, custom properties and script of a change of the batch
-- pPlan, checked
private command xtbPlanValues pNode, pType, @xChange, pPlan
   local tNames, tNode, tIndex, tRawName, tName, tCount, tScript, tCounts, tCheck, tLine
   local tTable, tOwn, tProblem
   put the propertyNames into tNames
   put xtaJsonMember(pNode, "properties") into tNode
   put 0 into tCount
   if xtaJsonType(tNode) is not "missing" and xtaJsonType(tNode) is not "null" then
      if xtaJsonType(tNode) is not "object" then
         put "properties is an object of names and values" into xChange["problem"]
         exit xtbPlanValues
      end if
      repeat with tIndex = 1 to xtaJsonCount(tNode)
         put tNode["names"][tIndex] into tRawName
         put word 1 to -1 of tRawName into tName
         if word 1 of tName is "the" then
            put word 2 to -1 of tName into tName
         end if
         if tName is "script" then
            put "a script goes in script, not in properties" into xChange["problem"]
            exit xtbPlanValues
         end if
         if tName is among the items of "customProperties,customKeys,customPropertySet,customPropertySets" then
            put "custom properties go in custom_properties" into xChange["problem"]
            exit xtbPlanValues
         end if
         if tName is "fileName" and pType is among the items of "image,player" then
            -- Where an image or a player reads its file is one of its own
            -- properties, unlike a stack's file
         else if tName is among the items of kRefusedProperties then
            put "the property" && tName && "is not one the assistant sets" into xChange["problem"]
            exit xtbPlanValues
         end if
         if tName is "name" and pType is "stack" and xChange["action"] is "set" then
            put "the assistant does not rename a stack (its other scripts would not find it); ask the user to" into xChange["problem"]
            exit xtbPlanValues
         end if
         if pType is "field" and tName is among the items of kTableProperties then
            -- The IDE's own properties of a table field: xtbPlanTable
            put xtbValue(tNode["members"][tRawName]) into tTable[toLower(tName)]
            next repeat
         end if
         if not (tName is among the lines of tNames) then
            -- A widget has properties of its own, which are taken here
            -- where a stand-in of the widget has one by that name
            put false into tOwn
            if pType is "widget" then
               put xtbWidgetTakes(xChange, tName, xtbValue(tNode["members"][tRawName]), tProblem) into tOwn
               if tProblem is not empty then
                  put tProblem into xChange["problem"]
                  exit xtbPlanValues
               end if
            end if
            if not tOwn then
               put "there is no property named" && quote & tName & quote && "(a misspelt property would quietly become a custom property);" && \
                     "a custom property goes in custom_properties" into xChange["problem"]
               put xtaNearest(tName, tNames, 3) into tLine
               if tLine is not empty then
                  replace return with ", " in tLine
                  put "; the nearest properties are" && tLine after xChange["problem"]
               end if
               exit xtbPlanValues
            end if
         end if
         if tName is among the items of "behavior,parentScript" then
            put xtbBehaviorProblem(xtbValue(tNode["members"][tRawName])) into xChange["problem"]
            if xChange["problem"] is not empty then
               exit xtbPlanValues
            end if
         end if
         add 1 to tCount
         put tName into xChange["properties"][tCount]["name"]
         put xtbValue(tNode["members"][tRawName]) into xChange["properties"][tCount]["value"]
      end repeat
   end if

   put xtaJsonMember(pNode, "custom_properties") into tNode
   put 0 into tCount
   if xtaJsonType(tNode) is not "missing" and xtaJsonType(tNode) is not "null" then
      if xtaJsonType(tNode) is not "object" then
         put "custom_properties is an object of names and values" into xChange["problem"]
         exit xtbPlanValues
      end if
      repeat with tIndex = 1 to xtaJsonCount(tNode)
         put tNode["names"][tIndex] into tRawName
         put word 1 to -1 of tRawName into tName
         if not matchText(tName, "^[A-Za-z_][A-Za-z0-9_]*$") then
            put "a custom property's name is one word of letters, digits and _, not" && quote & tName & quote into xChange["problem"]
            exit xtbPlanValues
         end if
         if tName is among the lines of tNames then
            put tName && "is a property of the engine's: it goes in properties" into xChange["problem"]
            exit xtbPlanValues
         end if
         add 1 to tCount
         put tName into xChange["custom"][tCount]["name"]
         put xtbValue(tNode["members"][tRawName]) into xChange["custom"][tCount]["value"]
      end repeat
   end if
   if tTable is an array then
      xtbPlanTable tTable, xChange
      if xChange["problem"] is not empty then
         exit xtbPlanValues
      end if
   end if

   put xtaJsonMember(pNode, "script") into tNode
   put false into xChange["hasScript"]
   if xtaJsonType(tNode) is not "missing" and xtaJsonType(tNode) is not "null" then
      put true into xChange["hasScript"]
      put xtaJsonText(tNode) into tScript
      replace crlf with return in tScript
      replace numToChar(13) with return in tScript
      if sCompileOnly is true then
         -- A script from a file of the user's: taken when the engine takes it
         put xtaCompileProblem(tScript, pPlan["stack"]) into tLine
         if tLine is not empty then
            put "its script does not compile:" & return & "  - " & tLine into xChange["problem"]
            exit xtbPlanValues
         end if
      else if word 1 to -1 of tScript is not empty then
         put xtaScriptCounts(tScript) into tCounts
         if tCounts["handlers"] is 0 then
            put "a script is made of handlers (on mouseUp ... end mouseUp); these lines are outside any handler, and the engine would ignore them" \
                  into xChange["problem"]
            exit xtbPlanValues
         end if
         put xtaCheckScript(tScript, empty, pPlan["stack"]) into tCheck
         if tCheck["ok"] is not true then
            put "its script does not compile:" into xChange["problem"]
            repeat for each line tLine in tCheck["issues"]
               put return & "  - " & tLine after xChange["problem"]
            end repeat
            exit xtbPlanValues
         end if
      end if
      put tScript into xChange["script"]
   end if
end xtbPlanValues

-- Adds the table properties of a field (pTable, by name in lower case)
-- to xChange as the custom properties the IDE keeps them in: they are set
-- and undone as custom properties are, and "shown" is the name each is
-- told to the user by. A field made a table also gets what the IDE gives
-- it then: what it shows as the text the table holds.
private command xtbPlanTable pTable, @xChange
   local tCount, tName, tValue, tKey, tText, tIndex
   put the number of elements of xChange["custom"] into tCount
   repeat for each item tName in kTableProperties
      put toLower(tName) into tKey
      if tKey is not among the keys of pTable then
         next repeat
      end if
      put pTable[tKey] into tValue
      if tName is "maxColumnCount" then
         if tValue is not empty and not (tValue is an integer and tValue > 0) then
            put "maxColumnCount is a whole number above 0, or empty for no limit" into xChange["problem"]
            exit xtbPlanTable
         end if
         put "cREVTable[" & quote & "maxColumnCount" & quote & "]" into tKey
      else
         if tValue is not a boolean then
            put tName && "is true or false" into xChange["problem"]
            exit xtbPlanTable
         end if
         if tName is "basicTableObject" then
            put "cREVGeneral[" & quote & "table" & quote & "]" into tKey
         else
            put "cREVTable[" & quote & tKey & quote & "]" into tKey
         end if
      end if
      add 1 to tCount
      put tKey into xChange["custom"][tCount]["name"]
      put tValue into xChange["custom"][tCount]["value"]
      put tName into xChange["custom"][tCount]["shown"]
      if tName is "basicTableObject" and tValue is true then
         -- The text it will have: this change's, else the field's own
         put empty into tText
         if xChange["action"] is "set" and xChange["longId"] is not empty then
            if there is a xChange["longId"] then
               put the text of xChange["longId"] into tText
            end if
         end if
         repeat with tIndex = 1 to the number of elements of xChange["properties"]
            if xChange["properties"][tIndex]["name"] is "text" then
               put xChange["properties"][tIndex]["value"] into tText
            end if
         end repeat
         add 1 to tCount
         put "cREVTable[" & quote & "currentview" & quote & "]" into xChange["custom"][tCount]["name"]
         put tText into xChange["custom"][tCount]["value"]
         put tName into xChange["custom"][tCount]["shown"]
      end if
   end repeat
end xtbPlanTable

private command xtbPlanSet pNode, @xPlan, @xRefs, @xChange
   xtbPlanObject pNode, xPlan, xRefs, xChange
   if xChange["problem"] is not empty then
      exit xtbPlanSet
   end if
   if xtaJsonType(xtaJsonMember(pNode, "properties")) is "missing" and xtaJsonType(xtaJsonMember(pNode, "custom_properties")) is "missing" \
         and xtaJsonType(xtaJsonMember(pNode, "script")) is "missing" then
      put "there is nothing to set: give properties, custom_properties or script" into xChange["problem"]
      exit xtbPlanSet
   end if
   xtbPlanValues pNode, xChange["objectType"], xChange, xPlan
   if xChange["problem"] is not empty then
      exit xtbPlanSet
   end if
   if xChange["hasScript"] and xChange["longId"] is not empty then
      if xtbIsRunning(xChange["longId"]) then
         put "the script of" && xtbLabel(xChange["longId"]) && "is running (the debugger is paused in it, or it waits):" && \
               "ask the user to stop it (Stop, in the Script Editor), then send the change again" into xChange["problem"]
         exit xtbPlanSet
      end if
   end if
   put xtbSetLabel(xChange, xRefs) into xChange["label"]
   -- A script-only stack is saved as its script alone: the user is told
   -- before they say yes to it for a stack that has more than a script
   if xChange["objectType"] is "stack" and xChange["longId"] is not empty then
      if xtbMakesScriptOnly(xChange) then
         if the number of cards of xChange["longId"] > 1 or the number of controls of card 1 of xChange["longId"] > 0 then
            put " (take care: a script-only stack is saved as its script alone, without its cards and controls)" after xChange["label"]
         end if
      end if
   end if
end xtbPlanSet

-- True when the change sets scriptOnly to true
private function xtbMakesScriptOnly pChange
   local tIndex
   repeat with tIndex = 1 to the number of elements of pChange["properties"]
      if pChange["properties"][tIndex]["name"] is "scriptOnly" and pChange["properties"][tIndex]["value"] is true then
         return true
      end if
   end repeat
   return false
end xtbMakesScriptOnly

-- The cards that the stack of a batch has once the changes planned so far
-- are made: those it has now (a new stack begins with one), with the ones
-- they make, less the ones they delete. (Counted without them, a batch
-- could delete every card, the ones it had made too: the engine then gives
-- the stack an empty one, and undo left it there beside the cards it put
-- back.)
private function xtbPlannedCards pPlan
   local tIndex, tCards
   if pPlan["stack"] is empty then
      put 1 into tCards
   else
      put the number of cards of pPlan["stack"] into tCards
   end if
   repeat with tIndex = 1 to the number of elements of pPlan["changes"]
      if pPlan["changes"][tIndex]["action"] is "create" and pPlan["changes"][tIndex]["type"] is "card" then
         add 1 to tCards
      else if pPlan["changes"][tIndex]["action"] is "delete" and pPlan["changes"][tIndex]["objectType"] is "card" then
         subtract 1 from tCards
      end if
   end repeat
   return tCards
end xtbPlannedCards

private command xtbPlanDelete pNode, @xPlan, @xRefs, @xChange
   local tObject, tIndex, tControl
   xtbPlanObject pNode, xPlan, xRefs, xChange
   if xChange["problem"] is not empty then
      exit xtbPlanDelete
   end if
   if xChange["objectType"] is "stack" then
      put "the assistant does not delete stacks; ask the user to" into xChange["problem"]
      exit xtbPlanDelete
   end if
   if xChange["objectType"] is "card" and xtbPlannedCards(xPlan) <= 1 then
      put "a stack keeps one card at least" into xChange["problem"]
      exit xtbPlanDelete
   end if
   put xChange["longId"] into tObject
   if tObject is not empty then
      if xChange["objectType"] is "card" then
         -- A group the card shares with other cards would come back as a
         -- copy of its own, not as the same group
         repeat with tIndex = 1 to the number of groups of tObject
            put the long id of group tIndex of tObject into tControl
            if the number of lines of the cardIds of tControl > 1 then
               put "the card shows the group" && quote & the short name of tControl & quote && "that other cards show too;" && \
                     "the assistant does not delete such a card: ask the user to" into xChange["problem"]
               exit xtbPlanDelete
            end if
            -- So would a shared group (a background) that only this card
            -- shows: the engine keeps it in the stack when the card goes
            if the sharedBehavior of tControl is true then
               put "the card shows the group" && quote & the short name of tControl & quote && "which is shared (a background) and would stay in the stack without a card;" && \
                     "the assistant does not delete such a card: ask the user to" into xChange["problem"]
               exit xtbPlanDelete
            end if
         end repeat
      else if xChange["objectType"] is "group" then
         if the number of lines of the cardIds of tObject > 1 then
            put "the group is on" && the number of lines of the cardIds of tObject && "cards, and deleting it takes it off all of them;" && \
                  "the assistant does not delete such a group: ask the user to" into xChange["problem"]
            exit xtbPlanDelete
         end if
      end if
      -- What the engine would refuse is refused here, before anything is
      -- changed: a card or group the user set not to be deleted, one that
      -- holds such a group, and one that holds a control whose script is
      -- running
      if xChange["objectType"] is "card" or xChange["objectType"] is "group" then
         if the cantDelete of tObject is true then
            put "the" && xChange["objectType"] && "is set not to be deleted (its cantDelete is true);" && \
                  "the assistant does not delete it: ask the user to" into xChange["problem"]
            exit xtbPlanDelete
         end if
         repeat with tIndex = 1 to the number of groups of tObject
            put the long id of group tIndex of tObject into tControl
            if the cantDelete of tControl is true then
               put "the" && xChange["objectType"] && "holds the group" && quote & the short name of tControl & quote & \
                     ", which is set not to be deleted (its cantDelete is true);" && \
                     "the assistant does not delete it: ask the user to" into xChange["problem"]
               exit xtbPlanDelete
            end if
         end repeat
      end if
      if xtbIsRunning(tObject) then
         put "the script of" && xtbLabel(tObject) && "is running: ask the user to stop it first" into xChange["problem"]
         exit xtbPlanDelete
      end if
      if xtbIsRunningIn(tObject) then
         put "the script of a control in" && xtbLabel(tObject) && "is running: ask the user to stop it first" into xChange["problem"]
         exit xtbPlanDelete
      end if
      put "Delete" && xtbLabel(tObject) into xChange["label"]
      if xChange["objectType"] is not "card" then
         put " from" && xtbLabel(xtbCardOf(tObject)) after xChange["label"]
      end if
   else
      put "Delete the" && xRefs[word 2 of xChange["object"]]["type"] && quote & xRefs[word 2 of xChange["object"]]["name"] & quote && \
            "made above" into xChange["label"]
   end if
end xtbPlanDelete

-- The object a set or a delete is about: "object" is "stack", "id N" or
-- "ref R"; "objectType" its type; "longId" the long id of one that is
-- there already
private command xtbPlanObject pNode, @xPlan, @xRefs, @xChange
   local tValue, tStack
   put word 1 to -1 of xtaJsonText(xtaJsonMember(pNode, "object")) into tValue
   put xPlan["stack"] into tStack
   if tValue is empty then
      put "give the object: an id from read_stack, " & quote & "stack" & quote & ", or the ref of an object this batch creates" into xChange["problem"]
      exit xtbPlanObject
   end if
   if tValue is "stack" then
      put "stack" into xChange["object"]
      put "stack" into xChange["objectType"]
      put tStack into xChange["longId"]
      exit xtbPlanObject
   end if
   if xRefs[tValue]["type"] is not empty then
      put "ref" && tValue into xChange["object"]
      put xRefs[tValue]["type"] into xChange["objectType"]
      if xRefs[tValue]["widgetKind"] is not empty then
         put xRefs[tValue]["widgetKind"] into xChange["widgetKind"]
      end if
      exit xtbPlanObject
   end if
   if xtbIsAnId(tValue) and tStack is not empty then
      if there is a card id tValue of tStack then
         put "id" && tValue into xChange["object"]
         put "card" into xChange["objectType"]
         put the long id of card id tValue of tStack into xChange["longId"]
         exit xtbPlanObject
      end if
      if there is a control id tValue of tStack then
         put "id" && tValue into xChange["object"]
         put the long id of control id tValue of tStack into xChange["longId"]
         put word 1 of xChange["longId"] into xChange["objectType"]
         exit xtbPlanObject
      end if
   end if
   if tStack is empty then
      put "there is no object" && quote & tValue & quote && "(in a stack this batch makes, name objects by their ref)" into xChange["problem"]
   else
      put "the stack" && quote & the short name of tStack & quote && "has no card or control with the id" && quote & tValue & quote into xChange["problem"]
   end if
end xtbPlanObject

-- True when pValue can be an object's id: a whole number from 1 to the
-- largest id there is. The engine takes 0, and a number past the largest,
-- all the same: card id 0 is the current card, and control id 0 the first
-- control, so a change to the object 0 changed one that nobody had named.
private function xtbIsAnId pValue
   return pValue is an integer and pValue >= 1 and pValue <= 4294967295
end xtbIsAnId

-- What a create does, for the user
private function xtbCreateLabel pChange, pPlan, pRefs
   local tLabel, tWhere
   if pChange["type"] is "stack" then
      put "Create a new stack" && quote & pChange["name"] & quote into tLabel
   else if pChange["type"] is "card" then
      put "Create a card" && quote & pChange["name"] & quote into tLabel
   else
      put "Create" && xtbArticle(pChange["kind"]) && pChange["kind"] && quote & pChange["name"] & quote into tLabel
      switch word 1 to 2 of pChange["in"]
         case "card id"
            put " on" && xtbLabel(the long id of card id (word 3 of pChange["in"]) of pPlan["stack"]) into tWhere
            break
         case "card ref"
            put " on the new card" && quote & pRefs[word 3 of pChange["in"]]["name"] & quote into tWhere
            break
         case "group id"
            put " in" && xtbLabel(the long id of control id (word 3 of pChange["in"]) of pPlan["stack"]) into tWhere
            break
         case "group ref"
            put " in the new group" && quote & pRefs[word 3 of pChange["in"]]["name"] & quote into tWhere
            break
      end switch
      put tWhere after tLabel
      if pChange["rect"] is not empty then
         put " at" && pChange["rect"] after tLabel
      end if
   end if
   return tLabel & xtbValuesLabel(pChange)
end xtbCreateLabel

private function xtbSetLabel pChange, pRefs
   local tLabel
   switch word 1 of pChange["object"]
      case "stack"
         if pChange["longId"] is empty then
            put "Change the new stack" into tLabel
         else
            put "Change" && xtbLabel(pChange["longId"]) into tLabel
         end if
         break
      case "ref"
         put "Change the new" && pRefs[word 2 of pChange["object"]]["type"] && quote & pRefs[word 2 of pChange["object"]]["name"] & quote into tLabel
         break
      default
         put "Change" && xtbLabel(pChange["longId"]) into tLabel
   end switch
   return tLabel & xtbValuesLabel(pChange)
end xtbSetLabel

-- ": label, textSize; custom property cScore; a script of 12 lines"
private function xtbValuesLabel pChange
   local tParts, tList, tIndex, tLines, tShown, tCustom, tTold
   repeat with tIndex = 1 to the number of elements of pChange["properties"]
      if tList is not empty then
         put ", " after tList
      end if
      put pChange["properties"][tIndex]["name"] after tList
   end repeat
   -- A table field's properties are told by the names they were given by
   -- (xtbPlanTable), with the properties, and each one once
   repeat with tIndex = 1 to the number of elements of pChange["custom"]
      put pChange["custom"][tIndex]["shown"] into tShown
      if tShown is empty or tShown is among the items of tTold then
         next repeat
      end if
      put tShown & comma after tTold
      if tList is not empty then
         put ", " after tList
      end if
      put tShown after tList
   end repeat
   if tList is not empty then
      put tList into tParts
   end if
   put empty into tList
   put 0 into tCustom
   repeat with tIndex = 1 to the number of elements of pChange["custom"]
      if pChange["custom"][tIndex]["shown"] is not empty then
         next repeat
      end if
      add 1 to tCustom
      if tList is not empty then
         put ", " after tList
      end if
      put pChange["custom"][tIndex]["name"] after tList
   end repeat
   if tList is not empty then
      if tParts is not empty then
         put "; " after tParts
      end if
      if tCustom is 1 then
         put "custom property" && tList after tParts
      else
         put "custom properties" && tList after tParts
      end if
   end if
   if pChange["hasScript"] is true then
      if tParts is not empty then
         put "; " after tParts
      end if
      put the number of lines of pChange["script"] into tLines
      if word 1 to -1 of pChange["script"] is empty then
         put "its script removed" after tParts
      else if tLines is 1 then
         put "a script of 1 line" after tParts
      else
         put "a script of" && tLines && "lines" after tParts
      end if
   end if
   if tParts is empty then
      return empty
   end if
   if pChange["action"] is "create" then
      return ", with" && tParts
   end if
   return ":" && tParts
end xtbValuesLabel

private function xtbArticle pWord
   if char 1 of pWord is among the items of "a,e,i,o,u" then
      return "an"
   end if
   return "a"
end xtbArticle

-- The widget kinds installed, for a message to the model
private function xtbWidgetKinds
   local tList, tLine
   repeat for each line tLine in the loadedExtensions
      if tLine contains ".widget." then
         put tLine & ", " after tList
      end if
   end repeat
   if tList is empty then
      return "none"
   end if
   return char 1 to -3 of tList
end xtbWidgetKinds

--------------------------------------------------------------------------------
-- Values

-- A JSON value (parsed) as the engine takes it: text as it is, a number as
-- written, a boolean as true or false, null as empty; a list of values is
-- their items ([10, 20] is "10,20") and a list of lists is lines of them;
-- an object is an array
private function xtbValue pNode
   local tType, tValue, tIndex, tItem, tLines, tName
   put xtaJsonType(pNode) into tType
   switch tType
      case "string"
      case "number"
      case "boolean"
         return xtaJsonText(pNode)
      case "array"
         put false into tLines
         repeat with tIndex = 1 to xtaJsonCount(pNode)
            if xtaJsonType(xtaJsonItem(pNode, tIndex)) is "array" then
               put true into tLines
            end if
         end repeat
         repeat with tIndex = 1 to xtaJsonCount(pNode)
            put xtbValue(xtaJsonItem(pNode, tIndex)) into tItem
            if tIndex > 1 then
               if tLines then
                  put return after tValue
               else
                  put comma after tValue
               end if
            end if
            put tItem after tValue
         end repeat
         return tValue
      case "object"
         repeat with tIndex = 1 to xtaJsonCount(pNode)
            put pNode["names"][tIndex] into tName
            put xtbValue(pNode["members"][tName]) into tValue[tName]
         end repeat
         return tValue
   end switch
   return empty
end xtbValue

-- A rect of four whole numbers, rounded, or empty when pValue is not one
private function xtbRect pValue
   local tRect, tItem
   if pValue is an array or the number of items of pValue is not 4 then
      return empty
   end if
   repeat for each item tItem in pValue
      put word 1 to -1 of tItem into tItem
      if tItem is not a number then
         return empty
      end if
      if tRect is not empty then
         put comma after tRect
      end if
      put round(tItem) after tRect
   end repeat
   if item 3 of tRect <= item 1 of tRect or item 4 of tRect <= item 2 of tRect then
      return empty
   end if
   return tRect
end xtbRect

-- pValue as one line, cut, for a message
private function xtbShort pValue
   if pValue is an array then
      return "(an array)"
   end if
   replace return with "\n" in pValue
   if the number of chars of pValue > 80 then
      return char 1 to 77 of pValue & "..."
   end if
   return pValue
end xtbShort

-- xtbErrorMessage for the assistant's window
function xtaThrownText pError
   return xtbErrorMessage(pError)
end xtaThrownText

-- The message of the first line of an error the engine threw, or the
-- error as it was thrown by a script
private function xtbErrorMessage pError
   local tLine, tCode, tMessage
   repeat for each line tLine in pError
      put item 1 of tLine into tCode
      if tCode is not an integer then
         if word 1 to -1 of tLine is not empty then
            return tLine
         end if
         next repeat
      end if
      if tCode is kObjectNameError then
         next repeat
      end if
      put empty into tMessage
      if tCode > 0 then
         put line tCode of the scriptExecutionErrors into tMessage
      end if
      if tMessage is empty then
         put "error" && tCode into tMessage
      else
         put " (error" && tCode & ")" after tMessage
      end if
      if item 4 to -1 of tLine is not empty then
         put ", near" && quote & item 4 to -1 of tLine & quote after tMessage
      end if
      return tMessage
   end repeat
   return "an error"
end xtbErrorMessage

--------------------------------------------------------------------------------
-- Stand-ins
--
-- Before the user is asked, each value of a change is set on a stand-in:
-- for a new object, one of its kind; for one that is there already, a copy
-- of it, so that a value that depends on the object (a menu's
-- menuHistory, for one) is tried as it would be. They are made in a hidden
-- stack with messages locked, and the stack goes when the batch is
-- checked. A stack cannot be copied without its file, so a stack's values
-- are tried on a new hidden stack (xtbTryOnStandInStack). A widget runs
-- its kind's own code, so it has a stand-in only where that code keeps to
-- the widget (xtbWidgetStandsIn).

-- The problem with pChange's values, or empty
private function xtbTryOnStandIn pChange, pPlan, pRefs
   local tObject, tType, tIndex, tName, tValue, tProblem, tError
   if pChange["action"] is "delete" then
      return empty
   end if
   if the number of elements of pChange["properties"] is 0 and the number of elements of pChange["custom"] is 0 and pChange["rect"] is empty then
      return empty
   end if
   if pChange["action"] is "create" then
      put pChange["type"] into tType
   else
      put pChange["objectType"] into tType
   end if
   if tType is "stack" then
      return xtbTryOnStandInStack(pChange)
   end if
   if tType is "widget" then
      put xtbStandInWidget(pChange) into tObject
   else
      put xtbStandIn(pChange, tType) into tObject
   end if
   if tObject is empty then
      return empty
   end if
   lock messages
   try
      if pChange["action"] is "create" then
         xtbSetKindDefaults tObject, pChange["kind"]
         if pChange["rect"] is not empty then
            set the rect of tObject to pChange["rect"]
         end if
      end if
      repeat with tIndex = 1 to the number of elements of pChange["properties"]
         put pChange["properties"][tIndex]["name"] into tName
         if tName is among the items of kNotOnStandIn or tName is "fileName" then
            next repeat
         end if
         put pChange["properties"][tIndex]["value"] into tValue
         if xtbIsObjectValue(tName, tValue) then next repeat
         try
            set tName of tObject to tValue
         catch tError
            put "setting" && tName && "to" && quote & xtbShort(tValue) & quote && "failed:" && xtbErrorMessage(tError) into tProblem
            exit repeat
         end try
      end repeat
      -- A custom property of a widget may be a property of its own, which
      -- takes only some values
      if tType is "widget" and tProblem is empty then
         repeat with tIndex = 1 to the number of elements of pChange["custom"]
            put pChange["custom"][tIndex]["name"] into tName
            put pChange["custom"][tIndex]["value"] into tValue
            try
               set tName of tObject to tValue
            catch tError
               put "setting" && tName && "to" && quote & xtbShort(tValue) & quote && "failed:" && xtbErrorMessage(tError) into tProblem
               exit repeat
            end try
         end repeat
      end if
   catch tError
      put "it could not be made:" && xtbErrorMessage(tError) into tProblem
   end try
   unlock messages
   return tProblem
end xtbTryOnStandIn

-- What the stand-in of a stack is not given: a name, which it is found
-- by, what would show it, cover the screen or change the menus, and the
-- card to be on, which only the real stack has
constant kNotOnStandInStack = "name,visible,invisible,showing,iconic,fullscreen,currentCard,menubar"

-- The problem with the values pChange gives a stack, or empty. They are
-- set on a new hidden stack, which goes at once. If none can be made,
-- nothing is tried, as before.
private function xtbTryOnStandInStack pChange
   local tOldDefault, tStandIn, tIndex, tName, tValue, tProblem, tError
   if the number of elements of pChange["properties"] is 0 then
      return empty
   end if
   put kStandInStack & "Stack" into tStandIn
   put the defaultStack into tOldDefault
   lock messages
   try
      xtbDeleteOwnStack tStandIn
      create invisible stack tStandIn
      set the _ideoverride of stack tStandIn to true
   catch tError
      put empty into tStandIn
   end try
   set the defaultStack to tOldDefault
   if tStandIn is not empty then
      repeat with tIndex = 1 to the number of elements of pChange["properties"]
         put pChange["properties"][tIndex]["name"] into tName
         if tName is among the items of kNotOnStandIn or tName is among the items of kNotOnStandInStack then
            next repeat
         end if
         put pChange["properties"][tIndex]["value"] into tValue
         try
            set tName of stack tStandIn to tValue
         catch tError
            put "setting" && tName && "to" && quote & xtbShort(tValue) & quote && "failed:" && xtbErrorMessage(tError) into tProblem
            exit repeat
         end try
      end repeat
      try
         xtbDeleteOwnStack tStandIn
      catch tError
      end try
      set the defaultStack to tOldDefault
   end if
   unlock messages
   return tProblem
end xtbTryOnStandInStack

-- A stand-in for pChange's object, of type pType, in the stand-in stack
private function xtbStandIn pChange, pType
   local tStack, tSource, tObject, tOldDefault
   put xtbStandInStack() into tStack
   put pChange["longId"] into tSource
   lock messages
   if pChange["action"] is "set" and tSource is not empty then
      if pType is "card" then
         copy tSource to tStack
      else
         copy tSource to card 1 of tStack
      end if
      put it into tObject
   else if pType is "card" then
      put the defaultStack into tOldDefault
      set the defaultStack to kStandInStack
      create card
      put it into tObject
      set the defaultStack to tOldDefault
   else
      put xtbCreate(pType, "StandIn", empty, the long id of card 1 of tStack) into tObject
   end if
   unlock messages
   return tObject
end xtbStandIn

-- Whether a widget of pKind may have a stand-in. A widget runs the code
-- of its kind, and a stand-in runs it before the user has said yes, with
-- the values the model gave. So only the kinds that come with the IDE have
-- one, whose code keeps to the widget, and of those not the browser, which
-- would fetch the page a value names, nor the native controls, which are
-- the system's.
private function xtbWidgetStandsIn pKind
   if not (pKind begins with "com.livecode.widget." or pKind begins with "org.openxtalk.widget.") then
      return false
   end if
   if pKind contains ".browser" or pKind contains ".native." then
      return false
   end if
   return pKind is among the lines of the loadedExtensions
end xtbWidgetStandsIn

-- A stand-in for the widget of pChange in the stand-in stack: a copy of
-- the widget it sets, or a new one of the kind it creates (or of the kind
-- this batch makes above and sets here). Empty when there is none
-- (xtbWidgetStandsIn), and nothing is tried then, as before.
private function xtbStandInWidget pChange
   local tKind, tSource, tStack, tObject, tError
   put pChange["longId"] into tSource
   try
      if pChange["action"] is "create" or tSource is empty then
         put empty into tSource
         put pChange["widgetKind"] into tKind
      else
         put the kind of tSource into tKind
      end if
   catch tError
      put empty into tKind
   end try
   if not xtbWidgetStandsIn(tKind) then
      return empty
   end if
   put xtbStandInStack() into tStack
   lock messages
   try
      if tSource is not empty then
         copy tSource to card 1 of tStack
         put it into tObject
      else
         put xtbCreate("widget", "StandIn", tKind, the long id of card 1 of tStack) into tObject
      end if
   catch tError
      put empty into tObject
   end try
   unlock messages
   return tObject
end xtbStandInWidget

-- Whether the widget of pChange has a property of its own named pName.
-- Nothing lists a widget's properties to a script, so pValue is set on a
-- stand-in: a property that the widget does not have becomes a custom
-- property there. rProblem is why the widget, which has the property, did
-- not take the value. The value is tried alone, on a widget that has none
-- of the change's other values yet. False where no stand-in is made, as
-- before.
private function xtbWidgetTakes pChange, pName, pValue, @rProblem
   local tObject, tOwn, tError
   put empty into rProblem
   if not matchText(pName, "^[A-Za-z_][A-Za-z0-9_]*$") then
      return false
   end if
   put xtbStandInWidget(pChange) into tObject
   if tObject is empty then
      return false
   end if
   put false into tOwn
   lock messages
   try
      if not (pName is among the lines of the customKeys of tObject) then
         try
            set pName of tObject to pValue
            put not (pName is among the lines of the customKeys of tObject) into tOwn
         catch tError
            put true into tOwn
            put "setting" && pName && "to" && quote & xtbShort(pValue) & quote && "failed:" && xtbErrorMessage(tError) into rProblem
         end try
      end if
      delete tObject
   catch tError
   end try
   unlock messages
   return tOwn
end xtbWidgetTakes

private function xtbStandInStack
   local tOldDefault
   if there is a stack kStandInStack then
      return the long id of stack kStandInStack
   end if
   put the defaultStack into tOldDefault
   lock messages
   create invisible stack kStandInStack
   set the _ideoverride of stack kStandInStack to true
   set the defaultStack to tOldDefault
   unlock messages
   return the long id of stack kStandInStack
end xtbStandInStack

private command xtbStandInCleanup
   if there is a stack kStandInStack then
      lock messages
      xtbDeleteOwnStack kStandInStack
      unlock messages
   end if
end xtbStandInCleanup

--------------------------------------------------------------------------------
-- Applying a batch

-- Makes the changes of pPlan (xtaBuildPlan's, ok), in order, with messages
-- locked; when one fails, the changes made before it are taken back.
-- Returns an array: "ok"; "entry" (its number in the journal); "summary"
-- (one line for the user); "text" (for the model: what each change made,
-- with the ids of new objects); or "error" (for both, when nothing was
-- changed).
function xtaBuildApply pPlan
   local tResult, tEntry, tStack, tRefs, tIndex, tChange, tError, tFailed, tOldDefault, tMade, tUndoProblems
   put false into tResult["ok"]
   if pPlan["ok"] is not true then
      put "The batch was not checked." into tResult["error"]
      return tResult
   end if
   put xtbStillThere(pPlan) into tError
   if tError is not empty then
      put "Nothing was changed:" && tError into tResult["error"]
      return tResult
   end if
   put the defaultStack into tOldDefault
   put pPlan["stack"] into tStack
   put empty into sVariablesKept
   put "changes" into tEntry["kind"]
   if tStack is not empty then
      -- The entries made earlier name the stack as it is named now, before
      -- any of their ids is used
      get xtbAnchorEntries(the short name of xtbMainStackOf(tStack))
      put xtbBeforePrints(the short name of xtbMainStackOf(tStack)) into tEntry["before"]
   end if
   lock screen
   lock messages
   repeat with tIndex = 1 to the number of elements of pPlan["changes"]
      put pPlan["changes"][tIndex] into tChange
      try
         xtbApplyChange tChange, tStack, tRefs, tEntry
         put the result into tMade[tIndex]
      catch tError
         put tIndex into tFailed
         exit repeat
      end try
   end repeat
   if tFailed is not empty then
      xtbUndoSteps tEntry["steps"]
      put the result into tUndoProblems
      unlock messages
      xtbRestoreDefaultStack tOldDefault
      unlock screen
      put "Nothing was changed: change" && tFailed && "(" & pPlan["changes"][tFailed]["label"] & ") failed:" && xtbErrorMessage(tError) & \
            ", so what the changes before it made was taken back." into tResult["error"]
      if tUndoProblems is not empty then
         put return & "Taking it back did not all work:" && tUndoProblems after tResult["error"]
      end if
      return tResult
   end if

   put tStack into tEntry["stack"]
   put xtbMainStackOf(tStack) into tEntry["mainId"]
   put the short name of tEntry["mainId"] into tEntry["main"]
   put "applied" into tEntry["state"]
   put the number of elements of sJournal + 1 into tEntry["number"]
   -- The cards made are opened, the last one last to show the user what was
   -- built, before the prints are taken: the engine settles some of what is
   -- on a card when it first opens it (a scrolling field's scrollbarWidth,
   -- for one), which is not the user changing it
   xtbOpenCardsMade tEntry, tStack
   xtbTakePrints tEntry
   xtbTakeAfterPrints tEntry
   xtbNoteRenames tEntry
   unlock messages
   xtbRestoreDefaultStack tOldDefault
   unlock screen

   if the number of elements of pPlan["changes"] is 1 then
      put "Applied 1 change to the stack" && quote & tEntry["main"] & quote into tEntry["summary"]
   else
      put "Applied" && the number of elements of pPlan["changes"] && "changes to the stack" && quote & tEntry["main"] & quote into tEntry["summary"]
   end if
   -- In the journal first: a script that hears of the new objects can leave
   -- every handler that is running (exit to top), this one too, and the
   -- batch then had no Undo
   put tEntry into sJournal[tEntry["number"]]
   xtbWatchStacks
   xtbTellIDEOfSteps tEntry["steps"], false
   xtbMarkEdited tStack
   put tEntry["number"] into tResult["entry"]
   put tEntry["summary"] into tResult["summary"]
   put tEntry["summary"] & ":" into tResult["text"]
   repeat with tIndex = 1 to the number of elements of pPlan["changes"]
      put return & "- change" && tIndex & ":" && tMade[tIndex] after tResult["text"]
   end repeat
   put return & "The user can undo them." after tResult["text"]
   put xtbWaitingNote(tEntry["steps"]) into tResult["waiting"]
   if tResult["waiting"] is not empty then
      put return & tResult["waiting"] after tResult["text"]
   end if
   put true into tResult["ok"]
   return tResult
end xtaBuildApply

-- Moves the window of pStack (a long id or a name) whole into the working
-- area of the screen it is most on (the screen less the taskbar, the Dock
-- and the menu bar), its title bar included, when part of it is outside:
-- a new stack the model gave the rect 0,0,... opened with its title bar
-- above the screen, out of reach, and a window centred on another near
-- the top of the screen grew past it. With pShrink true a resizable
-- window taller or wider than the area is made smaller to fit, down to its
-- minHeight and minWidth; one that is still too large goes to the area's
-- top left. A window that fits is not moved. Returns its new rect, or
-- empty when it was left where it was (also when the engine has no screen,
-- as without a user interface).
command xtaKeepOnScreen pStack, pShrink
   local tArea, tMin, tRect
   if pStack is empty or there is not a stack pStack then
      return empty
   end if
   put line (the screen of stack pStack) of the working screenRects into tArea
   if the number of items of tArea is not 4 then
      put the working screenRect into tArea
   end if
   if pShrink is true and the resizable of stack pStack then
      put the minWidth of stack pStack, the minHeight of stack pStack into tMin
   end if
   put xtaOnScreenRect(the rect of stack pStack, the effective rect of stack pStack, tArea, tMin) into tRect
   if tRect is empty or tRect is the rect of stack pStack then
      return empty
   end if
   set the rect of stack pStack to tRect
   return the rect of stack pStack
end xtaKeepOnScreen

-- Where xtaKeepOnScreen puts a window: pRect is its rect (the card's),
-- pFrame its effective rect (with the title bar and border, the same as
-- pRect while it has no window), pArea the working area of its screen,
-- and pMin empty to keep its size, else the least width and height it may
-- be made to fit. Empty when pArea is no area (no screen).
function xtaOnScreenRect pRect, pFrame, pArea, pMin
   local tTitle, tEdge, tWidth, tHeight, tLeft, tTop
   if item 3 of pArea <= item 1 of pArea or item 4 of pArea <= item 2 of pArea then
      return empty
   end if
   -- The window's frame, at least what the platforms draw while it has
   -- none yet
   put max(32, item 2 of pRect - item 2 of pFrame) into tTitle
   put max(8, item 1 of pRect - item 1 of pFrame) into tEdge
   put item 3 of pRect - item 1 of pRect into tWidth
   put item 4 of pRect - item 2 of pRect into tHeight
   if pMin is not empty then
      put max(item 1 of pMin, min(tWidth, item 3 of pArea - item 1 of pArea - 2 * tEdge)) into tWidth
      put max(item 2 of pMin, min(tHeight, item 4 of pArea - item 2 of pArea - tTitle - tEdge)) into tHeight
   end if
   put max(item 1 of pArea + tEdge, min(item 1 of pRect, item 3 of pArea - tEdge - tWidth)) into tLeft
   put max(item 2 of pArea + tTitle, min(item 2 of pRect, item 4 of pArea - tEdge - tHeight)) into tTop
   return tLeft & comma & tTop & comma & (tLeft + tWidth) & comma & (tTop + tHeight)
end xtaOnScreenRect

-- Moves the window of pStack (a long id or a name), a stack that was just
-- made, so that all of it is on the screen, as xtaKeepOnScreen does, and
-- none of it under the IDE's own menu bar and Tools palette. Those float
-- above every stack at the top left of the screen, where a rect such as
-- 100,100,500,400 opens too: the new stack's title bar was under them, and
-- it could not be dragged out by it. File > New Mainstack opens a stack
-- beside them, and so does this. A window clear of them is not moved, and
-- none is made smaller. Returns its new rect, or empty when it was left
-- where it was.
command xtaKeepClear pStack
   local tArea, tRect
   if pStack is empty or there is not a stack pStack then
      return empty
   end if
   put line (the screen of stack pStack) of the working screenRects into tArea
   if the number of items of tArea is not 4 then
      put the working screenRect into tArea
   end if
   put xtaClearRect(the rect of stack pStack, the effective rect of stack pStack, tArea, xtbPaletteRect("revMenuBar"), xtbPaletteRect("revTools")) into tRect
   if tRect is empty or tRect is the rect of stack pStack then
      return empty
   end if
   set the rect of stack pStack to tRect
   return the rect of stack pStack
end xtaKeepClear

-- Where xtaKeepClear puts a window: pRect, pFrame and pArea as in
-- xtaOnScreenRect, and pBar and pTools the rects of the IDE's menu bar and
-- Tools palette, each empty while it is not shown. Empty when pArea is no
-- area (no screen).
function xtaClearRect pRect, pFrame, pArea, pBar, pTools
   local tRect, tFrame, tFree, tTitle, tEdge
   put xtaOnScreenRect(pRect, pFrame, pArea, empty) into tRect
   if tRect is empty then
      return empty
   end if
   put max(32, item 2 of pRect - item 2 of pFrame) into tTitle
   put max(8, item 1 of pRect - item 1 of pFrame) into tEdge
   put (item 1 of tRect - tEdge) & comma & (item 2 of tRect - tTitle) & comma & (item 3 of tRect + tEdge) & comma & (item 4 of tRect + tEdge) into tFrame
   if not xtbRectsMeet(tFrame, pBar) and not xtbRectsMeet(tFrame, pTools) then
      return tRect
   end if
   put xtbFreeOf(pArea, pBar, pTools) into tFree
   -- One too wide or too tall for the room they leave stays where it is
   -- that way: its place on the screen comes first
   if item 3 of tFree - item 1 of tFree < item 3 of tFrame - item 1 of tFrame then
      put item 1 of pArea into item 1 of tFree
      put item 3 of pArea into item 3 of tFree
   end if
   if item 4 of tFree - item 2 of tFree < item 4 of tFrame - item 2 of tFrame then
      put item 2 of pArea into item 2 of tFree
      put item 4 of pArea into item 4 of tFree
   end if
   return xtaOnScreenRect(pRect, pFrame, tFree, empty)
end xtaClearRect

-- The part of pArea (the working area of a screen) that the IDE's menu bar
-- and Tools palette leave free
function xtaFreeArea pArea
   return xtbFreeOf(pArea, xtbPaletteRect("revMenuBar"), xtbPaletteRect("revTools"))
end xtaFreeArea

-- pArea less the room of the menu bar, at its top, and of the Tools
-- palette, at its left or, where the user has it there, its right. One
-- that is on another screen, or in the middle of this one, takes nothing.
-- (With the 32 and 8 pixels xtaOnScreenRect leaves for a title bar and a
-- frame, a window is then where File > New Mainstack opens one: 40 below
-- the bar and 20 beside the palette)
private function xtbFreeOf pArea, pBar, pTools
   local tMiddle
   if xtbRectsMeet(pArea, pBar) and item 4 of pBar < (item 2 of pArea + item 4 of pArea) / 2 then
      put item 4 of pBar + 8 into item 2 of pArea
   end if
   if xtbRectsMeet(pArea, pTools) then
      put (item 1 of pArea + item 3 of pArea) / 2 into tMiddle
      if item 3 of pTools < tMiddle then
         put item 3 of pTools + 12 into item 1 of pArea
      else if item 1 of pTools > tMiddle then
         put item 1 of pTools - 12 into item 3 of pArea
      end if
   end if
   return pArea
end xtbFreeOf

-- The rect of the IDE's palette pName with its title bar and border, or
-- empty when there is no such window on the screen
private function xtbPaletteRect pName
   if pName is not among the lines of the openStacks then
      return empty
   end if
   if not the visible of stack pName or the iconic of stack pName then
      return empty
   end if
   return the effective rect of stack pName
end xtbPaletteRect

-- Opens pStack (a name), a dialog that was made with "create invisible
-- stack", as a modal window where it was put, and returns when it has
-- closed. "modal" returns at once for an invisible stack, so the stack has
-- to be visible first; but a stack just made is open already, as an
-- ordinary window that is not shown. Made visible as it was, that window
-- came on the screen, and at once another took its place, the modal one:
-- on Linux the window manager could leave the dialog behind the
-- assistant's window, or at the top left of the screen. So the stack is
-- closed first (it stays in memory), and opens once, as what it is. And
-- the engine centres a modal window over the defaultStack's, wherever it
-- was put, so its place is given back to it as it opens.
command xtaOpenModal pStack
   local tDestroy
   if there is not a stack pStack then
      exit xtaOpenModal
   end if
   lock messages
   put the destroyStack of stack pStack into tDestroy
   set the destroyStack of stack pStack to false
   close stack pStack
   set the destroyStack of stack pStack to tDestroy
   set the cXtaOpenAt of stack pStack to the rect of stack pStack
   if not (the script of stack pStack contains "on preOpenStack") then
      set the script of stack pStack to the script of stack pStack & return & "on preOpenStack" & return & \
            "   set the rect of me to the cXtaOpenAt of me" & return & "   pass preOpenStack" & return & "end preOpenStack" & return
   end if
   set the visible of stack pStack to true
   unlock messages
   modal stack pStack
end xtaOpenModal

-- True when two rects have a part in common; an empty one has none
private function xtbRectsMeet pOne, pOther
   if the number of items of pOne is not 4 or the number of items of pOther is not 4 then
      return false
   end if
   return item 1 of pOne < item 3 of pOther and item 3 of pOne > item 1 of pOther \
         and item 2 of pOne < item 4 of pOther and item 4 of pOne > item 2 of pOther
end xtbRectsMeet

-- Empty when every object pPlan names is still there, else what is not
private function xtbStillThere pPlan
   local tIndex, tChange, tObject
   if pPlan["newStack"] is true then
      if xtbStackNamedInMemory(pPlan["name"], false) is not empty then
         return "a stack named" && quote & pPlan["name"] & quote && "was opened meanwhile."
      end if
      return empty
   end if
   if pPlan["stack"] is empty then
      return "the stack" && quote & pPlan["name"] & quote && "is no longer open."
   end if
   -- Asked first, and without evaluating the id the plan took: one of a
   -- file the stack no longer has would make the engine read that file
   if xtbIsStaleStack(pPlan["stack"]) then
      if pPlan["name"] is among the lines of the mainStacks then
         return "the stack" && quote & pPlan["name"] & quote && "was saved as another file since the batch was checked: send the batch again."
      end if
      return "the stack" && quote & pPlan["name"] & quote && "is no longer open."
   end if
   if there is not a pPlan["stack"] then
      return "the stack" && quote & pPlan["name"] & quote && "is no longer open."
   end if
   repeat with tIndex = 1 to the number of elements of pPlan["changes"]
      put pPlan["changes"][tIndex]["longId"] into tObject
      if tObject is not empty then
         if there is not a tObject then
            return "an object it changes is gone (" & pPlan["changes"][tIndex]["label"] & ")."
         end if
      end if
   end repeat
   return empty
end xtbStillThere

-- True when pStack (the long id of a stack, as it was taken earlier) names
-- no stack in memory now: its main stack was closed, renamed or saved as
-- another file since. Asked without evaluating pStack: the id of a file
-- the stack no longer has would make the engine read that file again
private function xtbIsStaleStack pStack
   local tMain, tName
   put xtbMainRefOf(pStack) into tMain
   repeat for each line tName in the mainStacks
      if the long id of stack tName is tMain then
         return false
      end if
   end repeat
   return true
end xtbIsStaleStack

-- The main stack's part of the long id of a stack: the whole of a main
-- stack's, the end of a substack's (stack "Sub" of stack "Main")
private function xtbMainRefOf pStack
   local tAt
   put offset(quote & " of stack " & quote, pStack) into tAt
   if tAt > 0 then
      return char tAt + 5 to -1 of pStack
   end if
   return pStack
end xtbMainRefOf

-- Makes one change. xStack is the long id of the batch's stack (set by a
-- create stack), xRefs the long ids of what the batch made, by ref, and
-- xEntry the journal entry being made. The result is what was done, for
-- the model; an error is thrown on.
private command xtbApplyChange pChange, @xStack, @xRefs, @xEntry
   local tObject, tIn, tStep, tCard, tOldDefault, tDone, tCount, tName, tError, tRefused
   switch pChange["action"]
      case "create"
         switch pChange["type"]
            case "stack"
               create stack pChange["name"]
               put the long id of it into tObject
               put tObject into xStack
               put "createdStack" into tStep["op"]
               put pChange["name"] into tStep["name"]
               put tObject into tStep["object"]
               xtbAddStep xEntry, tStep
               if pChange["rect"] is not empty then
                  set the rect of tObject to pChange["rect"]
               end if
               break
            case "card"
               put the defaultStack into tOldDefault
               set the defaultStack to xtbStackName(xStack)
               put xtbCurrentCard(xStack) into tCard
               create card pChange["name"]
               put the long id of it into tObject
               -- The user stays where they were until the batch is made
               if there is a tCard then
                  go tCard
               end if
               set the defaultStack to tOldDefault
               put "created" into tStep["op"]
               put tObject into tStep["object"]
               xtbAddStep xEntry, tStep
               put tObject into xEntry["lastCard"]
               break
            default
               put xtbContainer(pChange["in"], xStack, xRefs) into tIn
               put xtbCreate(pChange["type"], pChange["name"], pChange["widgetKind"], tIn) into tObject
               put "created" into tStep["op"]
               put tObject into tStep["object"]
               xtbAddStep xEntry, tStep
               xtbSetKindDefaults tObject, pChange["kind"]
               if pChange["rect"] is not empty then
                  set the rect of tObject to pChange["rect"]
               else
                  xtbPlaceNew tObject, pChange["kind"], xStack
               end if
         end switch
         xtbSetValues tObject, pChange, xStack, xRefs
         if pChange["ref"] is not empty then
            put tObject into xRefs[pChange["ref"]]
         end if
         put "created" && xtbLabel(tObject) into tDone
         if pChange["type"] is not "stack" and pChange["type"] is not "card" then
            if word 1 of the long id of the owner of tObject is "group" then
               put " in" && xtbLabel(the long id of the owner of tObject) after tDone
            end if
            put " on" && xtbLabel(xtbCardOf(tObject)) after tDone
         end if
         if pChange["ref"] is not empty then
            put " (ref" && pChange["ref"] & ")" after tDone
         end if
         return tDone
      case "set"
         put xtbObjectOf(pChange["object"], xStack, xRefs) into tObject
         if word 1 of pChange["object"] is not "ref" and xEntry["snapped"][tObject] is not true then
            put "changed" into tStep["op"]
            put tObject into tStep["object"]
            put xtbSnapshot(tObject) into tStep["snapshot"]
            put xtbNamesOf(pChange) into tStep["names"]
            xtbAddStep xEntry, tStep
            put true into xEntry["snapped"][tObject]
         end if
         if word 1 of pChange["object"] is not "ref" then
            xtbKeepExtras xEntry, tObject, pChange
         end if
         xtbSetValues tObject, pChange, xStack, xRefs
         -- (a change to its layer may have taken it out of its group)
         if xtbFind(tObject) is not empty then
            put xtbFind(tObject) into tObject
         end if
         return "changed" && xtbLabel(tObject) & xtbValuesLabel(pChange)
      case "delete"
         put xtbObjectOf(pChange["object"], xStack, xRefs) into tObject
         put xtbLabel(tObject) into tName
         if word 1 of pChange["object"] is not "ref" then
            put "deleted" into tStep["op"]
            put xtbKeepForUndo(tObject) into tStep["record"]
            put tObject into tStep["object"]
            -- The step is kept once the object is gone, not before: when
            -- the engine refuses the delete the object is still there,
            -- and taking the batch back copied it in a second time
            put false into tRefused
            try
               delete tObject
            catch tError
               put true into tRefused
            end try
            if tRefused is true then
               xtbDropCopy tStep["record"]["copy"]
               throw tError
            end if
            xtbAddStep xEntry, tStep
         else
            delete tObject
         end if
         return "deleted" && tName
   end switch
   throw "there is no action" && pChange["action"]
end xtbApplyChange

private command xtbAddStep @xEntry, pStep
   put pStep into xEntry["steps"][the number of elements of xEntry["steps"] + 1]
end xtbAddStep

-- A snapshot is "the properties" of an object and its custom properties,
-- which do not hold all that a change can set: a stack's scriptOnly is not
-- among them, nor are a widget's own properties (set as custom properties
-- are). Undo left those as the change had set them and said it was done.
-- So each one the change pChange names that the snapshot of pObject does
-- not hold is read here, before it is set, into the step's "extras" (the
-- first value read is kept: it is the one before the batch).
private command xtbKeepExtras @xEntry, pObject, pChange
   local tIndex, tStep, tNames, tName, tValue, tError
   repeat with tIndex = the number of elements of xEntry["steps"] down to 1
      if xEntry["steps"][tIndex]["op"] is "changed" and xEntry["steps"][tIndex]["object"] is pObject then
         put tIndex into tStep
         exit repeat
      end if
   end repeat
   if tStep is empty then
      exit xtbKeepExtras
   end if
   -- The step has the names the first change of the batch set on pObject.
   -- A later one that sets the layer is added: Undo puts back a layer
   -- only where the batch set it (xtbRestore)
   if "layer" is among the lines of xtbNamesOf(pChange) and "layer" is not among the lines of xEntry["steps"][tStep]["names"] then
      put "layer" & return after xEntry["steps"][tStep]["names"]
   end if
   repeat with tIndex = 1 to the number of elements of pChange["properties"]
      put pChange["properties"][tIndex]["name"] into tName
      if tName is not among the keys of xEntry["steps"][tStep]["snapshot"]["properties"] then
         put tName & return after tNames
      end if
   end repeat
   if word 1 of pObject is "widget" then
      repeat with tIndex = 1 to the number of elements of pChange["custom"]
         put pChange["custom"][tIndex]["name"] & return after tNames
      end repeat
   end if
   repeat for each line tName in tNames
      if xEntry["steps"][tStep]["extras"] is an array then
         if tName is among the keys of xEntry["steps"][tStep]["extras"] then
            next repeat
         end if
      end if
      try
         put the tName of pObject into tValue
         put tValue into xEntry["steps"][tStep]["extras"][tName]
      catch tError
      end try
   end repeat
end xtbKeepExtras

-- The names of the properties a change sets, one per line, in order
private function xtbNamesOf pChange
   local tNames, tIndex
   repeat with tIndex = 1 to the number of elements of pChange["properties"]
      put pChange["properties"][tIndex]["name"] & return after tNames
   end repeat
   return tNames
end xtbNamesOf

-- Makes a control of pType named pName (a widget of pWidgetKind) in pIn
-- (the long id of a card or a group). Returns its long id.
private function xtbCreate pType, pName, pWidgetKind, pIn
   switch pType
      case "button"
         create button pName in pIn
         break
      case "field"
         create field pName in pIn
         break
      case "graphic"
         create graphic pName in pIn
         break
      case "scrollbar"
         create scrollbar pName in pIn
         break
      case "image"
         create image pName in pIn
         break
      case "player"
         create player pName in pIn
         break
      case "group"
         create group pName in pIn
         break
      case "widget"
         create widget pName as pWidgetKind in pIn
         break
      default
         throw "there is no type" && pType
   end switch
   return the long id of it
end xtbCreate

-- The properties the IDE gives an object of pKind
private command xtbSetKindDefaults pObject, pKind
   local tKinds, tPair, tName, tAt
   put xtbKinds() into tKinds
   set the itemDelimiter to ";"
   repeat for each item tPair in tKinds[pKind]["properties"]
      put offset("=", tPair) into tAt
      put char 1 to tAt - 1 of tPair into tName
      set tName of pObject to char tAt + 1 to -1 of tPair
   end repeat
end xtbSetKindDefaults

-- A new control with no rect given: its kind's size, in the middle of
-- the card, where the IDE puts one (revIDECreateObject)
private command xtbPlaceNew pObject, pKind, pStack
   local tKinds
   put xtbKinds() into tKinds
   if tKinds[pKind]["width"] > 0 then
      set the width of pObject to tKinds[pKind]["width"]
      set the height of pObject to tKinds[pKind]["height"]
      set the loc of pObject to (the width of pStack div 2), (the height of pStack div 2)
   end if
end xtbPlaceNew

-- Sets a change's properties, custom properties and script on pObject.
-- pStack, pRefs: the batch's stack and the objects it has made so far, by
-- ref, for a behavior that names one (xtbBehaviorOf)
private command xtbSetValues pObject, pChange, pStack, pRefs
   local tIndex, tName
   repeat with tIndex = 1 to the number of elements of pChange["properties"]
      put pChange["properties"][tIndex]["name"] into tName
      if xtbIsObjectValue(tName, pChange["properties"][tIndex]["value"]) then
         set the behavior of pObject to xtbBehaviorOf(pChange["properties"][tIndex]["value"], pStack, pRefs)
      else if tName is "layer" and word 1 of pObject is not "card" then
         xtbSetLayer pObject, pChange["properties"][tIndex]["value"]
      else
         set tName of pObject to pChange["properties"][tIndex]["value"]
      end if
   end repeat
   repeat with tIndex = 1 to the number of elements of pChange["custom"]
      put pChange["custom"][tIndex]["name"] into tName
      set tName of pObject to pChange["custom"][tIndex]["value"]
   end repeat
   if pChange["hasScript"] is true then
      xtbSetScript pObject, pChange["script"]
      if the result is not empty then
         throw "its script did not compile (" & line 1 of the result & ")"
      end if
   end if
end xtbSetValues

-- Sets the script of pObject as the Script Editor does: its script-local
-- variables keep their values (the preserveVariables), unless the user has
-- turned that off in the editor's settings. Set without that, a script with
-- a "send ... in" waiting went on with every variable empty, and its next
-- message failed. The result is the engine's: what did not compile.
private command xtbSetScript pObject, pScript
   local tOld, tKeeps, tResult, tError, tFailed
   put xtbKeepsVariables() into tKeeps
   put the preserveVariables into tOld
   put false into tFailed
   try
      set the preserveVariables to tKeeps
      set the script of pObject to pScript
      put the result into tResult
   catch tError
      put true into tFailed
   end try
   if tFailed and tKeeps then
      -- In a stack that is as HyperCard's (the hyperTalkCompatible) a script
      -- that is running can be set, but not with its variables kept
      put false into tKeeps
      put false into tFailed
      try
         set the preserveVariables to false
         set the script of pObject to pScript
         put the result into tResult
      catch tError
         put true into tFailed
      end try
   end if
   set the preserveVariables to tOld
   if tFailed then
      throw tError
   end if
   put tKeeps into sVariablesKept[pObject]
   return tResult
end xtbSetScript

-- True unless the user has turned off, in the Script Editor's settings, that
-- variables keep their values when a script is applied
private function xtbKeepsVariables
   local tKeeps, tError
   put true into tKeeps
   try
      put (revIDEGetPreference("cScriptEditor,preserveVariables") is not false) into tKeeps
   catch tError
   end try
   return tKeeps
end xtbKeepsVariables

-- The messages (send ... in) that wait for the objects whose scripts the
-- steps of a batch have changed, for the model: they go to the new script.
-- A script that is some object's behavior has those of that object. Empty
-- when none waits.
private function xtbWaitingNote pSteps
   local tIndex, tObject, tLine, tTarget, tIs, tNames, tText, tError
   set the caseSensitive to true
   repeat with tIndex = 1 to the number of elements of pSteps
      if pSteps[tIndex]["op"] is not "changed" then
         next repeat
      end if
      put xtbFind(pSteps[tIndex]["object"]) into tObject
      if tObject is empty or the script of tObject is pSteps[tIndex]["snapshot"]["script"] then
         next repeat
      end if
      put empty into tNames
      repeat for each line tLine in the pendingMessages
         put item 4 to -1 of tLine into tTarget
         put (tTarget is tObject) into tIs
         try
            if not tIs and xtaIsPlainId(tTarget) and there is a tTarget then
               put (the behavior of tTarget is tObject) into tIs
            end if
         catch tError
         end try
         if tIs and item 3 of tLine is not among the items of tNames then
            put item 3 of tLine & comma after tNames
         end if
      end repeat
      if tNames is empty then
         next repeat
      end if
      delete the last char of tNames
      replace comma with ", " in tNames
      put return & "Messages (send ... in) are waiting for" && xtbLabel(tObject) & ":" && tNames & ". They go to the new script. " after tText
      if sVariablesKept[pSteps[tIndex]["object"]] is false then
         put "Its script-local variables are empty now, so what waits may fail: start it again." after tText
      else
         put "Its script-local variables have kept their values. But one that is given a value where it is declared (local sCount = 0) has that one again, and one that is new is empty until a handler sets it." after tText
      end if
   end repeat
   delete char 1 of tText
   return tText
end xtbWaitingNote

-- What is wrong with pValue as a behavior, or empty. The engine reads the
-- text as a reference, and works out what is in it: stack the value of "f()"
-- calls f. A model may have it from a stack that somebody else made. So it
-- is a reference with nothing to work out, of the kinds of objects, their
-- ids, numbers and names in quotes, or none; and its stack is in memory: the
-- engine would load the file of one that is not, which the user is asked
-- about.
private function xtbBehaviorProblem pValue
   local tKind, tPart, tStack, tText
   if pValue is an array or word 1 to -1 of pValue is empty then
      return empty
   end if
   put "(?:(?:card|cd|background|bkgnd|bg)\s+)?(?:stack|card|cd|background|bkgnd|bg|group|grp|button|btn)" into tKind
   put "(?:" & tKind & "\s+(?:id\s+)?(?:[0-9]+|" & quote & "[^\r\n" & quote & "]*" & quote & ")|(?:this|the current)\s+(?:stack|card|cd))" into tPart
   if not matchText(pValue, "(?i)^\s*" & tPart & "(?:\s+(?:of|in)\s+" & tPart & ")*\s*\z") then
      return "the behavior" && quote & xtbShort(pValue) & quote && "is not a reference to an object that these tools take. Give the long id of a button or a stack, as " & \
            "read_stack does (button id 1003 of card id 1002 of stack" && quote & "Name" & quote & "), or an object with ref (one made earlier in the batch) or id (one in the stack)"
   end if
   if matchText(pValue, "(?i)stack\s+(" & quote & "[^" & quote & "]*" & quote & ")\s*\z", tStack) then
      put char 2 to -2 of tStack into tText
      if tText is not empty and xtbStackInMemory(tText) is empty and xtbStackOfFile(xtbRealPath(tText)) is empty then
         return "the stack" && tStack && "of the behavior is not in memory: open it first (open_stack), then set the behavior; an object made in the same batch is given with ref"
      end if
   end if
   return empty
end xtbBehaviorProblem

-- True for a behavior given as an object, {"ref": "b"} or {"id": 1010},
-- and not as text: it names an object of the batch or of the stack, as a
-- change names the object it is about. (A ref as plain text, "b", was
-- set as it was and left the behavior empty.) It is not tried on a
-- stand-in, which is in another stack.
private function xtbIsObjectValue pName, pValue
   return pName is "behavior" and pValue is an array
end xtbIsObjectValue

-- The long id of the object a behavior given as an object names: one made
-- earlier in the batch (its ref), or one in the stack (its id)
private function xtbBehaviorOf pValue, pStack, pRefs
   if pValue["ref"] is not empty then
      if pRefs[pValue["ref"]] is empty then
         throw "the behavior names the ref" && quote & pValue["ref"] & quote & ", and no change before this one in the batch made an object with that ref"
      end if
      return pRefs[pValue["ref"]]
   end if
   if pValue["id"] is an integer then
      if there is a card id pValue["id"] of pStack or there is a control id pValue["id"] of pStack then
         return xtbObjectOf("id" && pValue["id"], pStack, pRefs)
      end if
      throw "the behavior names the id" && pValue["id"] & ", and the stack has no card or control with that id"
   end if
   throw "a behavior is the long id of an object as text, or an object with ref (one made earlier in the batch) or id (one in the stack)"
end xtbBehaviorOf

-- Sets the layer of a control, with the relayerGroupedControls: a layer
-- among those of a group's controls puts the control in that group, and
-- any other takes it out of the group it is in, so its long id changes
-- with its layer (xtbFind finds it again, and setting the layer it had
-- puts it back where it was). The engine sets a layer only on the card
-- that is open (error 345), so the stack goes to that card meanwhile, and
-- a closed stack is opened hidden and closed again, all with messages
-- locked. xObject is the control's long id, and is its new one after.
-- pGroup, where undo gives it: the id of the group the control was in, or
-- 0 for none. The engine also puts a control in a group when its layer is
-- the one after the group's last control, so a card's button right above
-- a background came back inside the background, and on every card that
-- shows it. With 0 the control is taken out again and put above the group.
-- A control right above a group that is itself in a group came back in
-- that inner group: with an id it goes to the group it was in. When that
-- is gone (the user has ungrouped or deleted it since), undo says where
-- the control is (sPutElsewhere).
private command xtbSetLayer @xObject, pLevel, pGroup
   local tStack, tCard, tCurrent, tOpened, tWasVisible, tOldRelayer, tError, tNow, tId
   put xtbStackOf(xObject) into tStack
   put xtbCardOf(xObject) into tCard
   put the id of xObject into tId
   put false into tOpened
   put the relayerGroupedControls into tOldRelayer
   lock screen
   lock messages
   try
      if xtbIsOpen(tStack) then
         put xtbCurrentCard(tStack) into tCurrent
         if tCurrent is not tCard then
            go tCard
         end if
      else
         put the visible of tStack into tWasVisible
         put true into tOpened
         go invisible tCard
      end if
      set the relayerGroupedControls to true
      set the layer of xObject to pLevel
      if pGroup is 0 then
         put the long id of control id tId of tStack into tNow
         if word 1 of the long id of the owner of tNow is "group" then
            -- Layer 1 is in no group. From there, and with the
            -- relayerGroupedControls false, its layer is the one above
            -- the group; where the group is the last thing on the card
            -- the engine puts it under the group, so it goes to the top
            set the layer of tNow to 1
            put the long id of control id tId of tStack into tNow
            set the relayerGroupedControls to false
            set the layer of tNow to pLevel
            if the layer of tNow < pLevel then
               set the layer of tNow to the number of controls of tCard + 1
            end if
         end if
      else if pGroup is not empty then
         xtbPutInGroup the long id of control id tId of tStack, pGroup, tCard
      end if
   catch tError
   end try
   set the relayerGroupedControls to tOldRelayer
   if tOpened then
      close tStack
      set the visible of tStack to tWasVisible
   else if tCurrent is not empty and tCurrent is not tCard then
      go tCurrent
   end if
   unlock messages
   unlock screen
   if tError is not empty then
      throw tError
   end if
   -- The control may be in another group now, or in none: the caller goes
   -- on with the long id it has now
   put xtbFind(xObject) into tNow
   if tNow is not empty then
      put tNow into xObject
   end if
   if pGroup is not empty and pGroup is not 0 then
      delete variable sPutElsewhere[tId]
      put the long id of the owner of xObject into tNow
      if word 1 of tNow is not "group" then
         put xtbLabel(xObject) && "is on its card now, and not in the group it was in" into sPutElsewhere[tId]
      else if the id of tNow is not pGroup then
         put xtbLabel(xObject) && "is in" && xtbLabel(tNow) && "now, and not in the group it was in" into sPutElsewhere[tId]
      end if
   end if
end xtbSetLayer

-- Whether the group with the id pId is on a card of pStack. One that was
-- ungrouped stays in the stack, on no card, and nothing can be copied into
-- it. (Its long id, "bkgnd id N of stack S", does not find it: "control id
-- N" does.)
private function xtbGroupIsThere pId, pStack
   local tOwner
   if there is not a control id pId of pStack then
      return false
   end if
   put the long id of the owner of control id pId of pStack into tOwner
   repeat while word 1 of tOwner is not among the items of "card,stack"
      put word 3 of tOwner into pId
      put the long id of the owner of control id pId of pStack into tOwner
   end repeat
   return the cardIds of control id pId of pStack is not empty
end xtbGroupIsThere

-- Moves a control that has its layer again, and is not in the group it was
-- in (the id pGroup), into that group: right after the control before it.
-- pCard is the card it is on, and the open one.
-- "relayer" crashes this engine when a group goes into itself, so not
-- where that group is in this control now.
private command xtbPutInGroup pObject, pGroup, pCard
   local tGroup, tBefore, tOwner
   put the long id of the owner of pObject into tOwner
   if word 1 of tOwner is "group" and the id of tOwner is pGroup then
      exit xtbPutInGroup
   end if
   if there is not a control id pGroup of pCard then
      exit xtbPutInGroup
   end if
   -- (one that was ungrouped is in the stack still, a "bkgnd", and one
   -- that is on another card only is found through this one)
   put the long id of control id pGroup of pCard into tGroup
   put tGroup into tOwner
   repeat while word 1 of tOwner is "group"
      if the id of tOwner is the id of pObject then
         exit xtbPutInGroup
      end if
      put the long id of the owner of tOwner into tOwner
   end repeat
   if word 1 of tOwner is not "card" or the id of tOwner is not the id of pCard then
      exit xtbPutInGroup
   end if
   if the layer of pObject > 1 then
      -- What it goes after: the control before it, or the one in the group
      -- that holds that control
      put the long id of control (the layer of pObject - 1) of pCard into tBefore
      put the long id of the owner of tBefore into tOwner
      repeat while word 1 of tOwner is "group" and the id of tOwner is not pGroup
         put tOwner into tBefore
         put the long id of the owner of tBefore into tOwner
      end repeat
      if word 1 of tOwner is "group" then
         relayer pObject after tBefore
         exit xtbPutInGroup
      end if
   end if
   -- The user has moved or deleted others since, and its layer is not one
   -- of the group's now: it goes to the end of the group that is nearer.
   -- (On the card alone it would be missing on the others that show the
   -- group.) The first control of a group with no other comes here too
   if the layer of pObject < the layer of tGroup then
      relayer pObject to back of tGroup
   else
      relayer pObject to front of tGroup
   end if
end xtbPutInGroup

-- The long id of the card or group a new control goes in
private function xtbContainer pIn, pStack, pRefs
   switch word 1 to 2 of pIn
      case "card id"
         return the long id of card id (word 3 of pIn) of pStack
      case "group id"
         return the long id of control id (word 3 of pIn) of pStack
      case "card ref"
      case "group ref"
         return pRefs[word 3 of pIn]
      case "first card"
         return the long id of card 1 of pStack
   end switch
   throw "there is no place" && pIn
end xtbContainer

-- The long id of the object a set or a delete is about
private function xtbObjectOf pObject, pStack, pRefs
   switch word 1 of pObject
      case "stack"
         return pStack
      case "ref"
         return pRefs[word 2 of pObject]
      case "id"
         if there is a card id (word 2 of pObject) of pStack then
            return the long id of card id (word 2 of pObject) of pStack
         end if
         return the long id of control id (word 2 of pObject) of pStack
   end switch
   throw "there is no object" && pObject
end xtbObjectOf

-- The long id pObject has now, or empty when it is gone. A step and a
-- print keep the long id an object had when they were made, which names
-- the group it was in: a control that has left its group since (a change
-- to its layer takes it out, and the user may group or ungroup) is not
-- found by it any more, and undo passed over it and said it was done. Its
-- id is still its own in its stack, so it is looked for by that.
private function xtbFind pObject
   local tAt, tStack, tId
   if pObject is empty then
      return empty
   end if
   if there is a pObject then
      return pObject
   end if
   if word 1 of pObject is among the items of "stack,card" or word 2 of pObject is not "id" then
      return empty
   end if
   put offset(" of stack ", pObject) into tAt
   if tAt is 0 then
      return empty
   end if
   put char tAt + 4 to -1 of pObject into tStack
   put word 3 of pObject into tId
   if there is not a tStack then
      return empty
   end if
   if there is a control id tId of tStack then
      if word 1 of the long id of control id tId of tStack is word 1 of pObject then
         return the long id of control id tId of tStack
      end if
   end if
   return empty
end xtbFind

--------------------------------------------------------------------------------
-- The journal

-- The journal, for the window: entries 1 to N, each with "number", "kind",
-- "state", "main" and "summary"
function xtaBuildEntries
   local tEntries, tIndex
   repeat with tIndex = 1 to the number of elements of sJournal
      put sJournal[tIndex]["number"] into tEntries[tIndex]["number"]
      put sJournal[tIndex]["kind"] into tEntries[tIndex]["kind"]
      put sJournal[tIndex]["state"] into tEntries[tIndex]["state"]
      put sJournal[tIndex]["main"] into tEntries[tIndex]["main"]
      put sJournal[tIndex]["summary"] into tEntries[tIndex]["summary"]
   end repeat
   return tEntries
end xtaBuildEntries

-- Renames the main stack pStack (a long id) to pNew, with messages locked,
-- and makes the journal follow: every reference to it or to what is in it
-- (a long id, which ends with its name while it has no file) names it by
-- pNew, so that undo still finds what was made and changed there, and a
-- print of the stack taken as it was now is taken again, so that the new
-- name does not read as the user changing it. Returns empty, or what went
-- wrong (nothing is renamed then). For the MCP bridge's save_stack, which
-- names a stack never saved at its first save.
function xtaBuildRenameStack pStack, pNew
   local tOld, tOldRef, tOldPrint, tNewStack, tNewPrint, tIndex, tError
   if there is not a pStack then
      return "the stack is no longer open"
   end if
   put the short name of pStack into tOld
   get xtbAnchorEntries(tOld)
   put the long id of pStack into tOldRef
   put xtbPrint(pStack) into tOldPrint
   lock messages
   try
      set the name of pStack to pNew
   catch tError
      unlock messages
      return xtbErrorMessage(tError)
   end try
   unlock messages
   put the long id of stack pNew into tNewStack
   put xtbPrint(tNewStack) into tNewPrint
   repeat for each key tIndex in sJournal
      if sJournal[tIndex]["main"] is tOld then
         put xtbRenamedEntry(sJournal[tIndex], tOldRef, tNewStack, tOld, pNew, tOldPrint, tNewPrint) into sJournal[tIndex]
      end if
   end repeat
   return empty
end xtaBuildRenameStack

-- Tells the journal that the stack named pOld is named pNew now (the user
-- renamed it; the IDE's ideNameChanged says so): its entries follow, as
-- xtaBuildRenameStack makes them, so that they can still be undone. A
-- print of the stack itself is left as it was taken, so Undo asks about
-- the stack the user renamed. pOld and pNew are short names, or names as
-- the nameChanged message gives them (stack "Name"). The result is how
-- many entries followed.
command xtaBuildStackRenamed pOld, pNew
   local tIndex, tCount, tRef, tOldRef, tNewRef, tError
   put xtbPlainStackName(pOld) into pOld
   put xtbPlainStackName(pNew) into pNew
   put 0 into tCount
   if pOld is empty or pNew is empty or pOld is pNew then
      return tCount
   end if
   if pNew is among the lines of the mainStacks then
      xtbFollowRename pOld, pNew
      return the result
   end if
   -- A substack: the entries made in it, when their main stack has one of
   -- the new name now
   repeat for each key tIndex in sJournal
      put sJournal[tIndex]["stack"] into tRef
      if sJournal[tIndex]["state"] is not "applied" or not (tRef begins with ("stack" && quote & pOld & quote && "of stack ")) then
         next repeat
      end if
      if xtbAnchorEntries(sJournal[tIndex]["main"]) is not empty then
         next repeat
      end if
      put sJournal[tIndex]["stack"] into tOldRef
      put "stack" && quote & pNew & quote && "of" && sJournal[tIndex]["mainId"] into tNewRef
      try
         if there is a tNewRef then
            put xtbRenamedEntry(sJournal[tIndex], tOldRef, tNewRef, empty, empty, empty, empty) into sJournal[tIndex]
            put xtbMainRefOf(tNewRef) into sJournal[tIndex]["mainId"]
            add 1 to tCount
         end if
      catch tError
      end try
   end repeat
   return tCount
end xtaBuildStackRenamed

-- True for the state of an entry whose stack the journal follows, through
-- a new name, another file and its closing: one that can be undone, and a
-- run that could not be ("lost"), which an earlier entry may still take
-- back with it
private function xtbIsFollowed pState
   return pState is "applied" or pState is "lost"
end xtbIsFollowed

-- Tells the journal that pStack (a main stack or a substack: its short
-- name, or the long id it had) was closed and taken out of memory: the
-- entries still applied there can never be undone, so they are "closed"
-- from now on, and a new stack of the same name is not undone into. The
-- bridge's close_stack calls it. The result is how many entries went.
command xtaBuildStackGone pStack
   local tName, tIndex, tCount, tEntry
   put xtbPlainStackName(pStack) into tName
   put 0 into tCount
   if pStack is empty then
      return tCount
   end if
   repeat for each key tIndex in sJournal
      put sJournal[tIndex] into tEntry
      if not xtbIsFollowed(tEntry["state"]) then
         next repeat
      end if
      if tEntry["main"] is tName or xtbEntryMainRef(tEntry) is pStack or tEntry["stack"] is pStack \
            or tEntry["stack"] begins with ("stack" && quote & tName & quote && "of stack ") then
         xtbCloseEntry tIndex
         add 1 to tCount
      end if
   end repeat
   return tCount
end xtaBuildStackGone

-- The entry pIndex can never be undone: its stack is gone
private command xtbCloseEntry pIndex
   put "closed" into sJournal[pIndex]["state"]
   -- A run's checkpoint has nothing left to revert
   xtbDropCheckpoint pIndex
end xtbCloseEntry

-- Asks the IDE, once, to say when a stack is taken out of memory and when
-- one is renamed (ideDestroyStack and ideNameChanged, below), so that the
-- journal hears of what the user does to a stack outside the assistant.
-- Where there is no IDE nothing answers, and nothing is asked again.
private command xtbWatchStacks
   local tError
   if sWatching is true then
      exit xtbWatchStacks
   end if
   put true into sWatching
   try
      dispatch "revIDESubscribe" to me with "ideDestroyStack"
      dispatch "revIDESubscribe" to me with "ideNameChanged"
   catch tError
   end try
end xtbWatchStacks

-- The IDE took a stack out of memory. It names the stack it was asked to
-- close, which may be a substack of the main stack that went with it, so
-- the journal is gone through instead: an entry still applied whose main
-- stack is not in memory any more, or whose substack is not in its main
-- stack, is closed. Asked by name, never with an id the entry took.
on ideDestroyStack pStack
   local tIndex, tMain, tRef, tAt
   repeat for each key tIndex in sJournal
      if not xtbIsFollowed(sJournal[tIndex]["state"]) then
         next repeat
      end if
      put sJournal[tIndex]["main"] into tMain
      if tMain is not among the lines of the mainStacks then
         xtbCloseEntry tIndex
         next repeat
      end if
      put sJournal[tIndex]["stack"] into tRef
      put offset(quote & " of stack " & quote, tRef) into tAt
      if tAt > 8 then
         if char 8 to tAt - 1 of tRef is not among the lines of the substacks of stack tMain then
            xtbCloseEntry tIndex
         end if
      end if
   end repeat
   pass ideDestroyStack
end ideDestroyStack

-- The IDE passes on every nameChanged: the old and the new name as "the
-- name" gives them (stack "Name"), and the object. A stack's entries follow.
on ideNameChanged pOldName, pNewName, pObject
   if word 1 of pOldName is "stack" and word 1 of pNewName is "stack" then
      xtaBuildStackRenamed pOldName, pNewName
   end if
   pass ideNameChanged
end ideNameChanged

-- A stack's short name from pName: a short name as it is, or the name
-- between the quotes of stack "Name"
private function xtbPlainStackName pName
   put word 1 to -1 of pName into pName
   if pName begins with ("stack" && quote) and char -1 of pName is quote and not (pName contains (quote && "of stack" && quote)) then
      return char 8 to -2 of pName
   end if
   return pName
end xtbPlainStackName

-- Makes the entries still applied on the main stack named pMain name it,
-- and all that is in it, as it is named now. A long id ends with the
-- stack's name while it has no file and with its file once it has one, so
-- a first save, Save As or a new name leaves the ids an entry took stale:
-- undo then found nothing to undo and said it had undone it, and the id of
-- a file the stack no longer has made the engine read that file again (in
-- the IDE, a question whether to purge the open stack, for every id). So
-- the stack is found by its name among the main stacks in memory, never by
-- an old id, and the ends of the ids are rewritten. Returns empty, or why
-- the entries cannot be used now (no main stack of that name is in
-- memory: it was closed, or renamed by the user): they are left as they
-- are, still applied.
private function xtbAnchorEntries pMain
   local tNow, tIndex, tOld
   if pMain is empty then
      return empty
   end if
   if pMain is not among the lines of the mainStacks then
      return "The stack" && quote & pMain & quote && "is not open any more (it was closed, or given another name), so what was changed in it cannot be undone now."
   end if
   put the long id of stack pMain into tNow
   repeat for each key tIndex in sJournal
      if sJournal[tIndex]["main"] is not pMain or not xtbIsFollowed(sJournal[tIndex]["state"]) then
         next repeat
      end if
      put xtbEntryMainRef(sJournal[tIndex]) into tOld
      if tOld is empty or tOld is tNow then
         next repeat
      end if
      put xtbRenamedEntry(sJournal[tIndex], tOld, tNow, pMain, pMain, empty, empty) into sJournal[tIndex]
   end repeat
   return empty
end xtbAnchorEntries

-- The long id an entry knows its main stack by: the one it keeps, or for
-- an entry made without one, the main stack's part of its stack's long id
private function xtbEntryMainRef pEntry
   if pEntry["mainId"] is not empty then
      return pEntry["mainId"]
   end if
   return xtbMainRefOf(pEntry["stack"])
end xtbEntryMainRef

-- The entries still applied on the main stack that was named pOld follow
-- it to its new name pNew (a main stack in memory). The result is how many.
private command xtbFollowRename pOld, pNew
   local tIndex, tCount, tNewRef
   put 0 into tCount
   put the long id of stack pNew into tNewRef
   repeat for each key tIndex in sJournal
      if sJournal[tIndex]["main"] is pOld and xtbIsFollowed(sJournal[tIndex]["state"]) then
         put xtbRenamedEntry(sJournal[tIndex], xtbEntryMainRef(sJournal[tIndex]), tNewRef, pOld, pNew, empty, empty) into sJournal[tIndex]
         add 1 to tCount
      end if
   end repeat
   return tCount
end xtbFollowRename

-- The journal entry pEntry of the main stack whose long id was pOldRef and
-- is pNewRef now, and whose name was pOldName and is pNewName (the same
-- when only its file changed), with each reference to an object in it
-- naming the stack as it is now: the entry's stack, the keys of its
-- prints, the objects its steps made, changed or deleted, the name of a
-- step that made the stack, and the stack's own print taken again
-- (pOldPrint, when given, is replaced by pNewPrint). What a step kept of an
-- object (its snapshot: the user's properties and custom properties) is
-- left as it was, so that undo puts back what was there, but for the
-- stack's own name. A run's checkpoint file keeps the old name inside it,
-- which undo puts right (checkpointName).
private function xtbRenamedEntry pEntry, pOldRef, pNewRef, pOldName, pNewName, pOldPrint, pNewPrint
   local tKind, tKey, tNewKey, tMap, tIndex, tStep
   put xtbRenamedRef(pEntry["stack"], pOldRef, pNewRef) into pEntry["stack"]
   put pNewRef into pEntry["mainId"]
   repeat for each item tKind in "prints,before,after"
      put empty into tMap
      repeat for each key tKey in pEntry[tKind]
         put xtbRenamedRef(tKey, pOldRef, pNewRef) into tNewKey
         put pEntry[tKind][tKey] into tMap[tNewKey]
         if pOldPrint is not empty and tNewKey is pNewRef then
            if xtbSamePrint(tMap[tNewKey], pOldPrint) then
               put pNewPrint into tMap[tNewKey]
            end if
         end if
      end repeat
      if pEntry[tKind] is an array then
         put tMap into pEntry[tKind]
      end if
   end repeat
   repeat with tIndex = 1 to the number of elements of pEntry["steps"]
      put pEntry["steps"][tIndex] into tStep
      put xtbRenamedRef(tStep["object"], pOldRef, pNewRef) into tStep["object"]
      if tStep["record"] is an array then
         put xtbRenamedRef(tStep["record"]["stack"], pOldRef, pNewRef) into tStep["record"]["stack"]
      end if
      if pOldName is not pNewName then
         if tStep["op"] is "createdStack" and tStep["name"] is pOldName then
            put pNewName into tStep["name"]
         end if
         -- A change to the stack itself: undo keeps the name the user gave it
         if tStep["op"] is "changed" and tStep["object"] is pNewRef and tStep["snapshot"]["properties"]["name"] is pOldName then
            put pNewName into tStep["snapshot"]["properties"]["name"]
         end if
      end if
      put tStep into pEntry["steps"][tIndex]
   end repeat
   if pOldName is not pNewName then
      if pEntry["kind"] is "run" and pEntry["checkpointName"] is empty then
         put pOldName into pEntry["checkpointName"]
      end if
      put pNewName into pEntry["main"]
   end if
   return pEntry
end xtbRenamedEntry

-- pRef (the long id of an object, or of a stack) naming the stack whose
-- long id was pOld by pNew instead: pOld is the end of the ids of all that
-- is in that stack. Anything else as it is.
private function xtbRenamedRef pRef, pOld, pNew
   if pOld is empty or pRef is empty then
      return pRef
   end if
   if pRef is pOld then
      return pNew
   end if
   if pRef ends with (space & pOld) then
      return char 1 to -(the number of chars of pOld + 1) of pRef & pNew
   end if
   return pRef
end xtbRenamedRef

-- Undoes the entry pEntry, and every later one on the same stack first,
-- newest first. Unless pForce, nothing is undone when the user changed
-- what they made since: then "changed" lists what, for the plugin to ask
-- about, and "entries" the entries that would be undone, newest first.
-- Returns "ok", "undone" (the entries, one per line), "count" (how many
-- they are, or would be), "summary" (for the user), "changed", or "error".
-- "note" says what stays as the user has it all the same (a window that
-- they moved or resized after the batch had).
-- "left" is the part of "error"
-- that is about entries not undone, which stay applied and can be undone
-- later (their stack is not open now, or a script that undoing would
-- replace is running), one reason per line. "lost" has the runs that
-- could not be undone because their checkpoints were gone, one per line:
-- they are not among "undone". Asked for such a run itself, nothing is
-- undone: what came after it would only go to make way for it.
-- With pForce "plan", nothing is undone either way: "entries" and "count"
-- are what would be, and "changed" what the user changed of it, or empty,
-- for a caller that asks before it undoes anything.
function xtaBuildUndo pEntry, pForce
   local tResult, tList, tIndex, tMain
   if pEntry is an integer then
      -- (1.0 is the entry 1)
      add 0 to pEntry
   end if
   -- A number that no entry has was once "undone already"
   if pEntry is not an integer or sJournal[pEntry]["state"] is empty then
      put false into tResult["ok"]
      put "There is no change with that number." into tResult["error"]
      return tResult
   end if
   if sJournal[pEntry]["state"] is "closed" then
      put false into tResult["ok"]
      put "The stack it changed was closed since, so it cannot be undone any more." into tResult["error"]
      return tResult
   end if
   if sJournal[pEntry]["state"] is "lost" then
      put false into tResult["ok"]
      put "The copy of the stack that was saved before that run is gone, so the run cannot be undone any more." into tResult["error"]
      return tResult
   end if
   if sJournal[pEntry]["state"] is not "applied" then
      put false into tResult["ok"]
      put "That was undone already." into tResult["error"]
      return tResult
   end if
   if sJournal[pEntry]["kind"] is "run" and not xtbCheckpointIsGood(sJournal[pEntry]["checkpoint"]) then
      put false into tResult["ok"]
      put pEntry & return into tResult["lost"]
      put xtbLoseRun(pEntry) into tResult["error"]
      return tResult
   end if
   put sJournal[pEntry]["main"] into tMain
   repeat with tIndex = the number of elements of sJournal down to pEntry
      if sJournal[tIndex]["state"] is "applied" and sJournal[tIndex]["main"] is tMain then
         put tIndex & return after tList
      end if
   end repeat
   return xtbUndoEntries(tList, pForce)
end xtaBuildUndo

-- Undoes every entry still applied, newest first
function xtaBuildUndoAll pForce
   local tList, tIndex, tResult
   repeat with tIndex = the number of elements of sJournal down to 1
      if sJournal[tIndex]["state"] is "applied" then
         put tIndex & return after tList
      end if
   end repeat
   if tList is empty then
      put false into tResult["ok"]
      put "There is nothing to undo." into tResult["error"]
      return tResult
   end if
   return xtbUndoEntries(tList, pForce)
end xtaBuildUndoAll

private function xtbUndoEntries pList, pForce
   local tResult, tIndex, tChanged, tOldDefault, tProblems, tCount, tMain, tAsked, tWhy, tList, tBlocked, tKeep, tWas
   local tChecked, tWaiting, tStill, tGone, tWhole, tWith, tBack
   put false into tResult["ok"]
   -- Each stack is found again by its name before any id an entry took is
   -- used. The entries of a stack that is not in memory under that name
   -- are not undone, and stay applied: that is said, not passed over
   repeat for each line tIndex in pList
      put sJournal[tIndex]["main"] into tMain
      if tAsked[tMain] is not true then
         put true into tAsked[tMain]
         put xtbAnchorEntries(tMain) into tWhy[tMain]
         if tWhy[tMain] is not empty then
            put tWhy[tMain] & return after tResult["error"]
            put tWhy[tMain] & return after tResult["left"]
         end if
      end if
      if tWhy[tMain] is empty then
         put tIndex & return after tList
      end if
   end repeat
   put tList into pList
   if pList is empty then
      delete the last char of tResult["error"]
      return tResult
   end if
   -- A run whose checkpoint is gone has nothing to go back to: what it
   -- changed stays. It is left out of the two checks that follow, so that
   -- no script counts as replaced for it, and what the entries before it
   -- made is compared with how that is now (what the run changed of it
   -- is asked about, like what the user changed)
   put xtbWithoutLostRuns(pList) into tChecked
   -- A script that undoing would replace or delete cannot be while it
   -- runs: that is said before anything is undone, and the entries stay
   put xtbUndoBlocked(tChecked) into tBlocked
   if tBlocked is not empty then
      put tBlocked & return after tResult["error"]
      put tBlocked & return after tResult["left"]
      delete the last char of tResult["error"]
      return tResult
   end if
   if pForce is not true then
      put xtbChangedSince(tChecked) into tChanged
      if tChanged is not empty or pForce is "plan" then
         delete the last char of tChanged
         put tChanged into tResult["changed"]
         put xtbWithGivenUpRuns(tChecked) into tResult["entries"]
         put the number of lines of tResult["entries"] into tResult["count"]
         return tResult
      end if
   end if
   put the defaultStack into tOldDefault
   lock screen
   lock messages
   put 0 into tCount
   put empty into sWindowsKept
   repeat for each line tIndex in pList
      put false into tKeep
      put empty into tProblems
      put xtbTakesStackBack(tIndex) into tWhole
      if sJournal[tIndex]["kind"] is "run" then
         -- Its checkpoint is gone: nothing is put back, so it is not
         -- undone (it was once marked undone, and counted). It waits: when
         -- an earlier entry of its stack, later on this list, takes the
         -- whole stack back, the stack is as it was before both
         if not tWhole then
            put tIndex & return after tWaiting
            next repeat
         end if
         put xtbPrint(sJournal[tIndex]["stack"]) into tWas
         put xtaCheckpointRestore(sJournal[tIndex]["checkpoint"], sJournal[tIndex]["stack"], sJournal[tIndex]["checkpointName"]) into tProblems
         if tProblems is not empty and xtbIsStaleStack(sJournal[tIndex]["stack"]) then
            -- The engine took the stack out of memory and could not read
            -- the checkpoint back. That is not undone: the entry is closed,
            -- as its stack is, and the copy is left where it is, and named,
            -- since it may be all there is of the stack. The entries before
            -- it are not tried: an id in a stack that is gone from memory
            -- would make the engine read its file
            put "closed" into sJournal[tIndex]["state"]
            put "The stack" && quote & sJournal[tIndex]["main"] & quote && "is not open any more: it could not be read back from the copy saved before the run. That copy is still in the file" && \
                  quote & sJournal[tIndex]["checkpoint"] & quote & "." & return after tResult["error"]
            exit repeat
         else if tProblems is not empty and there is a file sJournal[tIndex]["checkpoint"] then
            -- The engine would not revert the stack (a handler of it is
            -- running, for one): the stack is as it was and the checkpoint
            -- is still good, so the run can be undone later
            if there is a sJournal[tIndex]["stack"] then
               put xtbSamePrint(xtbPrint(sJournal[tIndex]["stack"]), tWas) into tKeep
            end if
            if tKeep then
               put "The stack could not be taken back to how it was before the run (" & tProblems & "). If one of its scripts is running, stop it, then undo again." into tProblems
            end if
         end if
      else
         xtbUndoSteps sJournal[tIndex]["steps"]
         put the result into tProblems
         -- Not one of its steps could be undone
         put (sStepsFailed > 0 and sStepsFailed >= the number of elements of sJournal[tIndex]["steps"]) into tKeep
      end if
      if tProblems is not empty then
         put tProblems & return after tResult["error"]
      end if
      -- An entry of which nothing could be undone is not spent: it stays
      -- applied, with those before it on the list (they are undone after it)
      if tKeep then
         put tProblems & return after tResult["left"]
         exit repeat
      end if
      put "undone" into sJournal[tIndex]["state"]
      add 1 to tCount
      -- Its checkpoint has done its work. One that did not put everything
      -- back is left, as it may be the user's only copy of the rest
      if tProblems is empty then
         xtbDropCheckpoint tIndex
      end if
      if tWhole and tProblems is empty then
         -- The stack is as it was before this entry, so the later runs on
         -- it that could not be undone, now or before, are undone with it
         repeat with tGone = tIndex + 1 to the number of elements of sJournal
            if sJournal[tGone]["main"] is not sJournal[tIndex]["main"] then
               next repeat
            end if
            if sJournal[tGone]["state"] is "lost" or (sJournal[tGone]["state"] is "applied" and tGone is among the lines of tWaiting) then
               put "undone" into sJournal[tGone]["state"]
               xtbDropCheckpoint tGone
               put tGone & return after tWith
               add 1 to tCount
            end if
         end repeat
      end if
   end repeat
   unlock messages
   xtbRestoreDefaultStack tOldDefault
   unlock screen
   -- What was undone, newest first as it was asked for (every entry of
   -- the list was applied until now)
   put empty into tList
   repeat with tIndex = the number of elements of sJournal down to 1
      if sJournal[tIndex]["state"] is "undone" and (tIndex is among the lines of pList or tIndex is among the lines of tWith) then
         put tIndex & return after tList
      end if
   end repeat
   -- A run that waited in vain was not undone, and the answer says so. One
   -- before which an entry is still applied that will take the stack back
   -- past it (that was refused for now) stays applied, to go with it.
   repeat for each line tIndex in pList
      if sJournal[tIndex]["state"] is "applied" then
         put tIndex & return after tStill
      end if
   end repeat
   put xtbWithoutLostRuns(tStill) into tStill
   repeat for each line tGone in tWaiting
      if sJournal[tGone]["state"] is "applied" and tGone is not among the lines of tStill then
         put tGone & return after tResult["lost"]
         put xtbLoseRun(tGone) & return after tResult["error"]
      end if
   end repeat
   put tList into pList
   put empty into tBack
   repeat for each line tIndex in pList
      if sJournal[tIndex]["kind"] is not "run" then
         xtbTellIDEOfSteps sJournal[tIndex]["steps"], true
      else if sJournal[tIndex]["main"] is not among the lines of tBack then
         put sJournal[tIndex]["main"] & return after tBack
      end if
      -- (a stack that the undo took out of memory is not asked for: by its
      -- long id, the engine loads a file of that name)
      if not xtbIsStaleStack(sJournal[tIndex]["stack"]) and there is a sJournal[tIndex]["stack"] then
         xtbMarkEdited sJournal[tIndex]["stack"]
      end if
   end repeat
   repeat for each line tMain in tBack
      xtbTellIDEOfStackBack tMain
   end repeat
   put pList into tResult["undone"]
   put tCount into tResult["count"]
   repeat for each line tMain in sWindowsKept
      put "The window of the stack" && quote & tMain & quote && "keeps the place or the size that the user gave it since." & space after tResult["note"]
   end repeat
   delete the last char of tResult["note"]
   if tCount is 1 then
      put "Undid 1 set of changes" into tResult["summary"]
   else if tCount > 0 then
      put "Undid" && tCount && "sets of changes" into tResult["summary"]
   end if
   put (tResult["error"] is empty) into tResult["ok"]
   return tResult
end xtbUndoEntries

-- pList (entries, newest first) without the runs that have nothing to go
-- back to: those whose checkpoint is gone, unless an earlier entry of the
-- same stack, later on the list, takes the whole stack back past them
private function xtbWithoutLostRuns pList
   local tLine, tIndex, tMain, tCovered, tList
   repeat with tLine = the number of lines of pList down to 1
      put line tLine of pList into tIndex
      put sJournal[tIndex]["main"] into tMain
      if xtbTakesStackBack(tIndex) then
         put true into tCovered[tMain]
      else if sJournal[tIndex]["kind"] is "run" and tCovered[tMain] is not true then
         next repeat
      end if
      put tIndex & return before tList
   end repeat
   return tList
end xtbWithoutLostRuns

-- pList (entries that can be undone, newest first) with the runs given up
-- before ("lost") that are undone with them after all: those that an entry
-- of the list takes the stack back past
private function xtbWithGivenUpRuns pList
   local tIndex, tMain, tFrom, tList
   repeat for each line tIndex in pList
      if xtbTakesStackBack(tIndex) then
         put tIndex into tFrom[sJournal[tIndex]["main"]]
      end if
   end repeat
   repeat with tIndex = the number of elements of sJournal down to 1
      put sJournal[tIndex]["main"] into tMain
      if tIndex is among the lines of pList or (sJournal[tIndex]["state"] is "lost" and tFrom[tMain] is not empty and tFrom[tMain] < tIndex) then
         put tIndex & return after tList
      end if
   end repeat
   return tList
end xtbWithGivenUpRuns

-- True when undoing the entry pIndex takes its whole stack back to before
-- it, with all that came after it there: a run that has its checkpoint,
-- and the batch that made the stack (which goes again)
private function xtbTakesStackBack pIndex
   local tStep
   if sJournal[pIndex]["kind"] is "run" then
      return xtbCheckpointIsGood(sJournal[pIndex]["checkpoint"])
   end if
   repeat for each element tStep in sJournal[pIndex]["steps"]
      if tStep["op"] is "createdStack" then
         return true
      end if
   end repeat
   return false
end xtbTakesStackBack

-- Marks the run pIndex as one that could not be undone, its checkpoint
-- being gone or damaged: "lost", a state of its own, so that it is neither
-- called undone nor tried again. What is left of a damaged one goes, as
-- nothing can be put back from it. Returns the words for it, which the user
-- reads in the Assistant's window, and a model through the bridge.
private function xtbLoseRun pIndex
   local tWhy
   put "gone" into tWhy
   if there is a file sJournal[pIndex]["checkpoint"] then
      put "damaged" into tWhy
   end if
   put "lost" into sJournal[pIndex]["state"]
   xtbDropCheckpoint pIndex
   return "The run that changed the stack" && quote & sJournal[pIndex]["main"] & quote && "could not be undone:" && \
         "the copy of the stack that was saved before the run is" && tWhy & ". What that run changed stays as it is."
end xtbLoseRun

-- Empty, or why the entries of pList cannot be undone now: the script of
-- an object that undoing would set back or delete is running (the debugger
-- is paused in it, or it called what led here). The engine refuses both
-- then, and what could not be undone was once counted as undone.
-- (A handler that itself waits is not among the engine's
-- executionContexts, so it is not seen here: see xtbUndoEntries, which
-- keeps an entry of which nothing could be undone.)
private function xtbUndoBlocked pList
   local tRunning, tLine, tContext, tIndex, tStep, tSteps, tObject, tBlocked
   repeat for each line tLine in the executionContexts
      put xtbParseContext(tLine) into tContext
      if tContext["object"] is empty then
         next repeat
      end if
      if there is a tContext["object"] then
         put the long id of tContext["object"] & return after tRunning
      end if
   end repeat
   repeat for each line tIndex in pList
      put empty into tBlocked
      if sJournal[tIndex]["kind"] is "run" then
         -- Reverting replaces every script of the stack
         put sJournal[tIndex]["stack"] into tObject
         if xtbRunsIn(tRunning, tObject, true) then
            put tObject into tBlocked
         end if
      else
         put sJournal[tIndex]["steps"] into tSteps
         repeat with tStep = 1 to the number of elements of tSteps
            put tSteps[tStep]["object"] into tObject
            if tObject is empty or tSteps[tStep]["op"] is "deleted" then
               next repeat
            end if
            put xtbFind(tObject) into tObject
            if tObject is empty then
               next repeat
            end if
            if tSteps[tStep]["op"] is "changed" then
               -- Its script is set back only when it is another now
               set the caseSensitive to true
               if the script of tObject is not tSteps[tStep]["snapshot"]["script"] and xtbRunsIn(tRunning, tObject, false) then
                  put tObject into tBlocked
               end if
               set the caseSensitive to false
            else if xtbRunsIn(tRunning, tObject, true) then
               -- Made by the entry: it is deleted, with what it holds
               put tObject into tBlocked
            end if
            if tBlocked is not empty then
               exit repeat
            end if
         end repeat
      end if
      if tBlocked is not empty then
         -- (read by the user in the Assistant's window, and by a model
         -- through the bridge: it is worded for both)
         return "A script of" && xtbLabel(tBlocked) && "is running (the debugger is paused in it, or it waits), and undoing would replace it:" && \
               "stop it (Stop, in the Script Editor), then undo again."
      end if
   end repeat
   return empty
end xtbUndoBlocked

-- True when pObject is among pRunning (long ids, a line each) or, with
-- pHolds, holds one of them: the long id of what an object holds ends
-- with its own
private function xtbRunsIn pRunning, pObject, pHolds
   local tLine
   repeat for each line tLine in pRunning
      if tLine is pObject then
         return true
      end if
      if pHolds and tLine ends with (" of" && pObject) then
         return true
      end if
   end repeat
   return false
end xtbRunsIn

-- Undoes the steps of an entry, the last first. The result is what could
-- not be undone, if anything, or not to where it was.
private command xtbUndoSteps pSteps
   local tIndex, tError, tProblems, tElsewhere
   put 0 into sStepsFailed
   put empty into sPutBack
   put empty into sPutElsewhere
   repeat with tIndex = the number of elements of pSteps down to 1
      try
         xtbUndoStep pSteps[tIndex]
      catch tError
         add 1 to sStepsFailed
         put xtbErrorMessage(tError) & return after tProblems
      end try
   end repeat
   xtbRebindBehaviors
   repeat for each key tIndex in sPutElsewhere
      put sPutElsewhere[tIndex] & return after tElsewhere
   end repeat
   sort lines of tElsewhere
   return tProblems & tElsewhere
end xtbUndoSteps

-- An object whose behavior was deleted goes on naming it, but the engine
-- has let go of it: with the behavior back under its id, "the behavior"
-- read as before and a message to the object still found no handler,
-- until the behavior was set again. So once the steps are undone, every
-- object of the stacks concerned (a main stack and its substacks) whose
-- behavior is one of the objects put back is given it again.
private command xtbRebindBehaviors
   local tStack, tMain, tStacks, tSub, tIn, tCard, tIndex, tObjects, tObject, tBehavior, tDone, tFrom, tError
   repeat for each key tStack in sPutBack
      if there is not a tStack then
         next repeat
      end if
      put xtbMainStackOf(tStack) into tMain
      if tDone[tMain] is true then
         next repeat
      end if
      put true into tDone[tMain]
      put tMain & return into tStacks
      put xtaSubstacks(tMain) after tStacks
      repeat for each line tIn in tStacks
         put tIn & return into tObjects
         repeat with tCard = 1 to the number of cards of tIn
            put the long id of card tCard of tIn & return after tObjects
            repeat with tIndex = 1 to the number of controls of card tCard of tIn
               put the long id of control tIndex of card tCard of tIn & return after tObjects
            end repeat
         end repeat
         repeat for each line tObject in tObjects
            put the behavior of tObject into tBehavior
            if tBehavior is empty or word 2 of tBehavior is not "id" or not xtaIsPlainId(tBehavior) then
               next repeat
            end if
            repeat for each key tFrom in sPutBack
               if word 3 of tBehavior is among the lines of sPutBack[tFrom] and tBehavior ends with (" of" && tFrom) then
                  -- (set to what it is already, it is left as it is)
                  try
                     set the behavior of tObject to empty
                     set the behavior of tObject to tBehavior
                  catch tError
                  end try
                  exit repeat
               end if
            end repeat
         end repeat
      end repeat
   end repeat
   put empty into sPutBack
end xtbRebindBehaviors

private command xtbUndoStep pStep
   local tObject
   put pStep["object"] into tObject
   switch pStep["op"]
      case "createdStack"
         if there is a stack pStep["name"] then
            xtbDeleteMade the long id of stack pStep["name"]
         end if
         break
      case "created"
         put xtbFind(tObject) into tObject
         if tObject is not empty then
            xtbDeleteMade tObject
         end if
         break
      case "changed"
         put xtbFind(tObject) into tObject
         if tObject is not empty then
            xtbRestore tObject, pStep["snapshot"], pStep["names"], pStep["extras"], pStep["window"]
         end if
         break
      case "deleted"
         xtbRestoreDeleted pStep["record"]
         break
   end switch
end xtbUndoStep

-- Everything a change can set on pObject: its properties, script and
-- custom properties (every set)
private function xtbSnapshot pObject
   local tSnap, tSet, tOwner
   put the properties of pObject into tSnap["properties"]
   put xtbGivenName(pObject) into tSnap["given"]
   -- The group a control is in, or 0: its layer alone does not say
   -- (xtbSetLayer)
   if word 1 of pObject is not among the items of "stack,card" then
      put the long id of the owner of pObject into tOwner
      if word 1 of tOwner is "group" then
         put the id of tOwner into tSnap["group"]
      else
         put 0 into tSnap["group"]
      end if
   end if
   put the script of pObject into tSnap["script"]
   put the customPropertySets of pObject into tSnap["sets"]
   put the customProperties of pObject into tSnap["custom"]
   repeat for each line tSet in tSnap["sets"]
      put the customProperties[tSet] of pObject into tSnap["setValues"][tSet]
   end repeat
   return tSnap
end xtbSnapshot

-- Puts pObject back as pSnap has it: its script and custom properties,
-- the properties the change set (pNames), newest first, then any other
-- that changed with them. pExtras: what the change set that a snapshot
-- does not hold (xtbKeepExtras), as it was before, by name
private command xtbRestore pObject, pSnap, pNames, pExtras, pWindow
   local tIndex, tName, tNow, tOldRelayer, tSet, tError, tIsControl, tScriptKept, tIsStack, tWindowNow, tBehaviorKept
   set the caseSensitive to true
   -- (before anything else of the stack is put back: its minWidth, for
   -- one, would resize the window)
   put word 1 of pObject is "stack" into tIsStack
   if tIsStack then
      put the rect of pObject into tWindowNow
   end if
   -- The engine does not set a script while one of its handlers runs
   -- (error 360). That once ended the restore at its first line, with no
   -- property put back either: the rest is now put back, and the script
   -- is named at the end as what could not be.
   put false into tScriptKept
   if the script of pObject is not pSnap["script"] then
      try
         xtbSetScript pObject, pSnap["script"]
      catch tError
         put true into tScriptKept
      end try
   end if
   -- Before the custom properties: a name that was a custom property and
   -- was not there before goes again with them
   repeat for each key tName in pExtras
      if tIsStack and toLower(tName) is among the items of kWindowProperties then
         next repeat
      end if
      try
         set tName of pObject to pExtras[tName]
      catch tError
      end try
   end repeat
   if xtbValueText(the customProperties of pObject) is not xtbValueText(pSnap["custom"]) then
      set the customProperties of pObject to pSnap["custom"]
   end if
   repeat for each line tSet in pSnap["sets"]
      if xtbValueText(the customProperties[tSet] of pObject) is not xtbValueText(pSnap["setValues"][tSet]) then
         set the customProperties[tSet] of pObject to pSnap["setValues"][tSet]
      end if
   end repeat
   if the customPropertySets of pObject is not pSnap["sets"] then
      set the customPropertySets of pObject to pSnap["sets"]
   end if
   put word 1 of pObject is not among the items of "stack,card" into tIsControl
   put the relayerGroupedControls into tOldRelayer
   set the relayerGroupedControls to true
   repeat with tIndex = the number of lines of pNames down to 1
      put line tIndex of pNames into tName
      if tIsStack and toLower(tName) is among the items of kWindowProperties then
         next repeat
      end if
      if tName is among the keys of pSnap["properties"] then
         if xtbIsOddBehavior(tName, pSnap["properties"][tName]) then
            next repeat
         end if
         try
            if tName is "layer" and tIsControl then
               xtbSetLayer pObject, pSnap["properties"][tName], pSnap["group"]
            else
               set tName of pObject to pSnap["properties"][tName]
            end if
         catch tError
         end try
      end if
   end repeat
   put the properties of pObject into tNow
   repeat for each key tName in pSnap["properties"]
      if tName is among the items of "id,altId,fileName" or (tIsStack and toLower(tName) is among the items of kWindowProperties) then
         next repeat
      end if
      -- Which button the keyboard is on is not part of what is put back (a
      -- button that had it would look armed for good, one that has it would
      -- not hear Return any more), nor is whether the user has minimised
      -- the window. What the change itself set is back already.
      if tName is among the items of "armed,defaultButton,iconic" then
         next repeat
      end if
      -- A layer the batch did not set is left as it is. It is another
      -- number when the user has deleted, or sent back, another control,
      -- and Undo does not ask about a layer: the number it had would move
      -- the control above, or under, others
      if tName is "layer" and "layer" is not among the lines of pNames then
         next repeat
      end if
      if xtbValueText(tNow[tName]) is not xtbValueText(pSnap["properties"][tName]) then
         if xtbIsOddBehavior(tName, pSnap["properties"][tName]) then
            put true into tBehaviorKept
            next repeat
         end if
         try
            if tName is "layer" and tIsControl then
               xtbSetLayer pObject, pSnap["properties"][tName], pSnap["group"]
            else
               set tName of pObject to pSnap["properties"][tName]
            end if
         catch tError
         end try
      end if
   end repeat
   set the relayerGroupedControls to tOldRelayer
   if tIsStack then
      xtbRestoreWindow pObject, pSnap["properties"]["rect"], pWindow, tWindowNow
   end if
   if tScriptKept then
      throw "the script of" && xtbLabel(pObject) && "is running, so it was not put back (the rest of that change was): stop it, then undo again"
   end if
   if tBehaviorKept is true then
      throw "the behavior of" && xtbLabel(pObject) && "was not put back (the rest of that change was): the name of the stack it is in has a quotation mark or " & \
            "a line break in it, and the engine would run what comes after it"
   end if
end xtbRestore

-- True when pValue is a behavior, as the property pName keeps it, whose
-- text names something else than it seems to (the core's xtaIsPlainId): it
-- is not set, since the engine reads it as it does
private function xtbIsOddBehavior pName, pValue
   set the caseSensitive to false
   return pName is among the items of "behavior,parentScript" and pValue is not empty and not xtaIsPlainId(pValue)
end xtbIsOddBehavior

-- Puts the window of pStack back where it was before a batch, and to its
-- size then (pBefore, its rect). The window is the user's to move and
-- resize, and Undo does not ask about it: so its place goes back only while
-- it is where the batch left it (pAfter, its rect once the batch was made),
-- and its width and its height each while they are as the batch left them.
-- pNow is its rect when this undo began. pAfter is empty for a batch that
-- failed and is taken back at once: then all of it goes back.
private command xtbRestoreWindow pStack, pBefore, pAfter, pNow
   local tLeft, tTop, tWidth, tHeight, tKept, tRect
   if the number of items of pBefore is not 4 then
      exit xtbRestoreWindow
   end if
   put item 1 of pBefore into tLeft
   put item 2 of pBefore into tTop
   put item 3 of pBefore - item 1 of pBefore into tWidth
   put item 4 of pBefore - item 2 of pBefore into tHeight
   if the number of items of pAfter is 4 then
      put false into tKept
      if item 1 to 2 of pNow is not item 1 to 2 of pAfter then
         put (item 1 to 2 of pAfter is not item 1 to 2 of pBefore) into tKept
         put item 1 of pNow into tLeft
         put item 2 of pNow into tTop
      end if
      if (item 3 of pNow - item 1 of pNow) is not (item 3 of pAfter - item 1 of pAfter) then
         put tKept or ((item 3 of pAfter - item 1 of pAfter) is not tWidth) into tKept
         put item 3 of pNow - item 1 of pNow into tWidth
      end if
      if (item 4 of pNow - item 2 of pNow) is not (item 4 of pAfter - item 2 of pAfter) then
         put tKept or ((item 4 of pAfter - item 2 of pAfter) is not tHeight) into tKept
         put item 4 of pNow - item 2 of pNow into tHeight
      end if
      if tKept and the short name of pStack is not among the lines of sWindowsKept then
         put the short name of pStack & return after sWindowsKept
      end if
   end if
   put tLeft & comma & tTop & comma & (tLeft + tWidth) & comma & (tTop + tHeight) into tRect
   if the rect of pStack is not tRect then
      set the rect of pStack to tRect
   end if
end xtbRestoreWindow

-- What is needed to put pObject (a control or a card) back after it is
-- deleted: a copy in the hold stack, and its id, place and layer, and the
-- ids of what it holds, in order
private function xtbKeepForUndo pObject
   local tRecord, tHold, tOwner
   put xtbHoldStack() into tHold
   put word 1 of pObject into tRecord["type"]
   put the id of pObject into tRecord["id"]
   put xtbStackOf(pObject) into tRecord["stack"]
   put xtbControlIds(pObject) into tRecord["ids"]
   if tRecord["type"] is "card" then
      put the number of pObject into tRecord["number"]
      copy pObject to tHold
      put the long id of it into tRecord["copy"]
   else
      put the id of xtbCardOf(pObject) into tRecord["card"]
      put the long id of the owner of pObject into tOwner
      if word 1 of tOwner is "group" then
         put the id of tOwner into tRecord["group"]
      end if
      put the layer of pObject into tRecord["layer"]
      put xtbTextsByCard(pObject) into tRecord["cards"]
      copy pObject to card 1 of tHold
      put the long id of it into tRecord["copy"]
   end if
   return tRecord
end xtbKeepForUndo

-- Deletes pCopy, a copy kept for undo that is not needed after all. What it
-- was made of may be set not to be deleted, and then so is the copy. (An
-- error here took the place of the one that says what was refused.)
private command xtbDropCopy pCopy
   local tError
   try
      xtbDeleteMade pCopy
   catch tError
   end try
end xtbDropCopy

-- Deletes pObject, a long id of what this library or a batch made, also
-- when it is set not to be deleted (cantDelete) or holds a group that is:
-- the engine refuses those. What is still there afterwards is as it was
-- set: pObject itself, when the engine refused it for another reason (its
-- script is running), and a shared group of a card that went.
private command xtbDeleteMade pObject
   local tStack, tKept, tIds, tId, tIndex, tRefused, tError
   put false into tKept
   put false into tRefused
   put xtbStackOf(pObject) into tStack
   if word 1 of pObject is among the items of "stack,card,group" then
      put the cantDelete of pObject into tKept
   end if
   if word 1 of pObject is among the items of "card,group" then
      repeat with tIndex = 1 to the number of groups of pObject
         if the cantDelete of group tIndex of pObject is true then
            put the id of group tIndex of pObject & return after tIds
         end if
      end repeat
   end if
   try
      if tKept is true then
         set the cantDelete of pObject to false
      end if
      repeat for each line tId in tIds
         set the cantDelete of control id tId of tStack to false
      end repeat
      delete pObject
   catch tError
      put true into tRefused
   end try
   if tRefused is true and tKept is true then
      set the cantDelete of pObject to true
   end if
   repeat for each line tId in tIds
      if there is a control id tId of tStack then
         set the cantDelete of control id tId of tStack to true
      end if
   end repeat
   if tRefused is true then
      throw tError
   end if
end xtbDeleteMade

-- A control in a group that several cards show (a background, as every
-- stack brought in from HyperCard has) can hold a text for each card, and
-- a button a hilite for each: the copy kept for undo has those of one card
-- only, and the others came back empty. What pObject, and what it holds,
-- has on each of the group's cards: an array by card id, then by control
-- id, of "htmlText" (a field whose text is not shared) or "hilite" (a
-- button whose hilite is not). Empty for a control in no such group.
-- (Each is read as "field id N of card id C": the long id of such a
-- control names one card whichever card it was asked through.)
private function xtbTextsByCard pObject
   local tTexts, tGroup, tOwner, tStack, tCards, tCard, tList, tIndex, tType, tId
   put the long id of the owner of pObject into tOwner
   repeat while word 1 of tOwner is "group"
      put tOwner into tGroup
      put the long id of the owner of tOwner into tOwner
   end repeat
   if tGroup is empty then
      return empty
   end if
   put the cardIds of tGroup into tCards
   if the number of lines of tCards < 2 then
      return empty
   end if
   put xtbStackOf(pObject) into tStack
   put the id of pObject & return into tList
   if word 1 of pObject is "group" then
      repeat with tIndex = 1 to the number of controls of pObject
         put the id of control tIndex of pObject & return after tList
      end repeat
   end if
   repeat for each line tCard in tCards
      repeat for each line tId in tList
         put word 1 of the name of control id tId of tStack into tType
         if tType is "field" then
            if the sharedText of field id tId of tStack is false then
               put the htmlText of field id tId of card id tCard of tStack into tTexts[tCard][tId]["htmlText"]
            end if
         else if tType is "button" then
            if the sharedHilite of button id tId of tStack is false then
               put the hilite of button id tId of card id tCard of tStack into tTexts[tCard][tId]["hilite"]
            end if
         end if
      end repeat
   end repeat
   return tTexts
end xtbTextsByCard

-- Puts back what xtbTextsByCard kept, on the cards that are still there
private command xtbRestoreTextsByCard pStack, pTexts
   local tCard, tId, tError
   repeat for each key tCard in pTexts
      if there is not a card id tCard of pStack then
         next repeat
      end if
      repeat for each key tId in pTexts[tCard]
         try
            if "htmlText" is among the keys of pTexts[tCard][tId] then
               set the htmlText of field id tId of card id tCard of pStack to pTexts[tCard][tId]["htmlText"]
            end if
            if "hilite" is among the keys of pTexts[tCard][tId] then
               set the hilite of button id tId of card id tCard of pStack to pTexts[tCard][tId]["hilite"]
            end if
         catch tError
         end try
      end repeat
   end repeat
end xtbRestoreTextsByCard

-- Copies a deleted object back from the hold stack, with its ids, and its
-- layer or its card's number
private command xtbRestoreDeleted pRecord
   local tStack, tCopy, tInto, tNew, tOldDefault, tCurrent, tThere
   put pRecord["stack"] into tStack
   if there is not a tStack then
      throw "the stack it was in is no longer open"
   end if
   put pRecord["copy"] into tCopy
   -- Still there, or there again (the user took the stack back to its
   -- file): nothing is put back, and a copy would be a second one of it
   if pRecord["type"] is "card" then
      put there is a card id pRecord["id"] of tStack into tThere
   else
      put there is a control id pRecord["id"] of tStack into tThere
   end if
   if tThere then
      if there is a tCopy then
         delete tCopy
      end if
      exit xtbRestoreDeleted
   end if
   if there is not a tCopy then
      throw "its copy is gone"
   end if
   if pRecord["type"] is "card" then
      -- A card copied in becomes the current one; the user stays where
      -- they were
      if xtbIsOpen(tStack) then
         put xtbCurrentCard(tStack) into tCurrent
      end if
      put the defaultStack into tOldDefault
      set the defaultStack to xtbStackName(tStack)
      copy tCopy to tStack
      put the long id of it into tNew
      set the defaultStack to tOldDefault
      set the id of tNew to pRecord["id"]
      put the long id of card id pRecord["id"] of tStack into tNew
      set the number of tNew to pRecord["number"]
      xtbRestoreIds tNew, pRecord["ids"]
      if tCurrent is not empty then
         if there is a tCurrent then
            go tCurrent
         end if
      end if
   else
      if pRecord["group"] is not empty then
         if not xtbGroupIsThere(pRecord["group"], tStack) then
            throw "the deleted" && pRecord["type"] && "was in a group that is not there any more"
         end if
         put the long id of control id pRecord["group"] of tStack into tInto
      else
         if there is not a card id pRecord["card"] of tStack then
            throw "the deleted" && pRecord["type"] && "was on a card that is not there any more"
         end if
         put the long id of card id pRecord["card"] of tStack into tInto
      end if
      copy tCopy to tInto
      put the long id of it into tNew
      set the id of tNew to pRecord["id"]
      put the long id of control id pRecord["id"] of tStack into tNew
      xtbRestoreIds tNew, pRecord["ids"]
      if pRecord["group"] is not empty then
         xtbSetLayer tNew, pRecord["layer"], pRecord["group"]
      else
         xtbSetLayer tNew, pRecord["layer"], 0
      end if
      if pRecord["cards"] is an array then
         xtbRestoreTextsByCard tStack, pRecord["cards"]
      end if
   end if
   put pRecord["id"] & return & pRecord["ids"] & return after sPutBack[tStack]
   delete tCopy
end xtbRestoreDeleted

-- The ids of the controls a card or a group holds, in order (a copy has
-- them in the same order, with new ids)
private function xtbControlIds pObject
   local tIds, tIndex
   if word 1 of pObject is not "card" and word 1 of pObject is not "group" then
      return empty
   end if
   repeat with tIndex = 1 to the number of controls of pObject
      put the id of control tIndex of pObject & return after tIds
   end repeat
   return tIds
end xtbControlIds

private command xtbRestoreIds pObject, pIds
   local tIndex
   repeat with tIndex = 1 to the number of lines of pIds
      if tIndex > the number of controls of pObject then
         exit repeat
      end if
      if the id of control tIndex of pObject is not line tIndex of pIds then
         set the id of control tIndex of pObject to line tIndex of pIds
      end if
   end repeat
end xtbRestoreIds

-- The stack the copies of deleted objects are kept in: hidden, closed, and
-- never saved
private function xtbHoldStack
   if there is not a stack kHoldStack then
      xtbMakeClosedStack kHoldStack
   end if
   return the long id of stack kHoldStack
end xtbHoldStack

-- Makes the stack pStack, one of this script's own for scripts or for
-- copies, in place of one left behind. Closed, it stays in memory, where
-- its script runs and objects can still be copied in and out. "create
-- invisible stack" opens it, and it would be the topStack, which the code
-- of a run and the IDE's Message Box ask for. No message is sent for it.
private command xtbMakeClosedStack pStack
   local tOldDefault, tLocked
   put the defaultStack into tOldDefault
   put the lockMessages into tLocked
   lock messages
   xtbDeleteOwnStack pStack
   create invisible stack pStack
   set the _ideoverride of stack pStack to true
   -- (the user's templateStack may have it true, and it would be gone)
   set the destroyStack of stack pStack to false
   close stack pStack
   set the defaultStack to tOldDefault
   set the lockMessages to tLocked
end xtbMakeClosedStack

-- Deletes the stack pStack, one of this script's own, also when it is set
-- not to be deleted: code in the sandbox can set its stack so, and a value
-- of a batch is tried on another. An error is thrown on when the engine
-- refuses it all the same (its script is running), with the lockMessages
-- as it was: messages stayed locked in the whole IDE.
private command xtbDeleteOwnStack pStack
   local tLocked, tRefused, tError
   if there is not a stack pStack then
      exit xtbDeleteOwnStack
   end if
   put the lockMessages into tLocked
   put false into tRefused
   lock messages
   try
      set the cantDelete of stack pStack to false
      delete stack pStack
   catch tError
      put true into tRefused
   end try
   set the lockMessages to tLocked
   if tRefused is true then
      throw tError
   end if
end xtbDeleteOwnStack

-- Goes to each card the entry made that is still there, in the order they
-- were made, when their stack is open: the user is left on the last one,
-- and what was made on each has been opened once. (What was made on a
-- card that was there already is first opened when the user goes to it,
-- and Undo may then ask whether to undo it anyway.)
private command xtbOpenCardsMade pEntry, pStack
   local tIndex, tStep
   if pEntry["lastCard"] is empty or not xtbIsOpen(pStack) then
      exit xtbOpenCardsMade
   end if
   repeat with tIndex = 1 to the number of elements of pEntry["steps"]
      put pEntry["steps"][tIndex] into tStep
      if tStep["op"] is "created" and word 1 of tStep["object"] is "card" then
         if there is a tStep["object"] then
            go tStep["object"]
         end if
      end if
   end repeat
end xtbOpenCardsMade

-- How the entry left each object it made or changed, to tell later
-- whether the user changed it since
private command xtbTakePrints @xEntry
   local tIndex, tStep, tObject
   repeat with tIndex = 1 to the number of elements of xEntry["steps"]
      put xEntry["steps"][tIndex] into tStep
      if tStep["op"] is "deleted" then
         next repeat
      end if
      put tStep["object"] into tObject
      if xtbFind(tObject) is not empty then
         put xtbPrint(xtbFind(tObject)) into xEntry["prints"][tObject]
         -- (a print leaves out where a stack's window is)
         if tStep["op"] is "changed" and word 1 of tObject is "stack" then
            put the rect of xtbFind(tObject) into xEntry["steps"][tIndex]["window"]
         end if
      end if
   end repeat
end xtbTakePrints

-- How the entry left the objects of the entries before it on its stack
-- (those its "before" has), to tell later whether the user changed one of
-- them after this entry was made
private command xtbTakeAfterPrints @xEntry
   local tObject
   repeat for each key tObject in xEntry["before"]
      if xtbFind(tObject) is not empty then
         put xtbPrint(xtbFind(tObject)) into xEntry["after"][tObject]
      end if
   end repeat
end xtbTakeAfterPrints

-- What the user changed since the entries of pList (newest first) were
-- applied, of what they made or changed, one per line, or empty. An entry
-- has how it left its own objects (its "prints") and those of the entries
-- before it on its stack (its "after"). For the newest entry on a stack
-- they are compared with how each object is now; for an earlier one, with
-- how it was when the next on that stack was applied (its "before"), which
-- is how undoing that one leaves it. So what the user changed after a
-- later entry is found too, whatever that entry touched: an earlier
-- entry's objects were once compared only with the next entry's "before",
-- and the user's work after it went without a question. (An entry with no
-- "after", as they were made then, is still compared that way.)
private function xtbChangedSince pList
   local tIndex, tMain, tNewer, tOurs, tKind, tObject, tNow, tChanged, tLabel
   -- What undoing pList takes back: the objects of its entries
   repeat for each line tIndex in pList
      repeat for each key tObject in sJournal[tIndex]["prints"]
         put true into tOurs[sJournal[tIndex]["main"]][tObject]
      end repeat
   end repeat
   repeat for each line tIndex in pList
      put sJournal[tIndex]["main"] into tMain
      repeat for each item tKind in "prints,after"
         repeat for each key tObject in sJournal[tIndex][tKind]
            if tKind is "after" then
               -- Of the earlier entries' objects, those pList takes back
               -- that this entry did not make or change itself
               if tOurs[tMain][tObject] is not true or tObject is among the keys of sJournal[tIndex]["prints"] then
                  next repeat
               end if
            end if
            if tNewer[tMain] is empty then
               if xtbFind(tObject) is empty then
                  next repeat
               end if
               put xtbPrint(xtbFind(tObject)) into tNow
            else
               if tObject is not among the keys of sJournal[tNewer[tMain]]["before"] then
                  next repeat
               end if
               put sJournal[tNewer[tMain]]["before"][tObject] into tNow
            end if
            if not xtbSamePrint(tNow, sJournal[tIndex][tKind][tObject]) then
               put xtbLabel(tObject) into tLabel
               if xtbFind(tObject) is not empty then
                  put xtbLabel(xtbFind(tObject)) into tLabel
               end if
               if not (tLabel is among the lines of tChanged) then
                  put tLabel & return after tChanged
               end if
            end if
         end repeat
      end repeat
      put tIndex into tNewer[tMain]
   end repeat
   return tChanged
end xtbChangedSince

-- True when two prints are the same: digests, compared as text whose case
-- counts
private function xtbSamePrint pA, pB
   set the caseSensitive to true
   return ("d" & pA) is ("d" & pB)
end xtbSamePrint

-- How the objects of the entries still applied on the main stack pMain
-- are now, by long id (for the entry about to be made)
private function xtbBeforePrints pMain
   local tIndex, tObject, tPrints
   repeat with tIndex = 1 to the number of elements of sJournal
      if sJournal[tIndex]["state"] is not "applied" or sJournal[tIndex]["main"] is not pMain then
         next repeat
      end if
      repeat for each key tObject in sJournal[tIndex]["prints"]
         if tObject is among the keys of tPrints then
            next repeat
         end if
         if xtbFind(tObject) is not empty then
            put xtbPrint(xtbFind(tObject)) into tPrints[tObject]
         end if
      end repeat
   end repeat
   return tPrints
end xtbBeforePrints

-- A digest of how the main stack of pStack is, with its substacks. With a
-- substack that is not looked at (the core's xtaSubstacks) it is not known
-- whether all is the same: then no two are, so that a run counts as one
-- that changed the stack, and can be undone.
private function xtbDumpPrint pStack
   return base64Encode(md5Digest(textEncode(xtaStackDump(pStack) & xtbNotLookedAt(xtbMainStackOf(pStack)), "UTF-8")))
end xtbDumpPrint

-- How often xtbNotLookedAt gave a text
local sNotLookedAt

-- Text that is another each time when the main stack pMain has a substack
-- that is not looked at, else empty
private function xtbNotLookedAt pMain
   if xtaSubstacksLeftOut(pMain) is empty then
      return empty
   end if
   add 1 to sNotLookedAt
   return "not known" && sNotLookedAt && the milliseconds
end xtbNotLookedAt

-- A digest of how pObject is, and all it holds. A main stack holds its
-- substacks too: undoing a run takes the whole file back, and undoing the
-- making of a stack deletes them with it, so what the user did in a
-- substack since must be asked about like the rest (it once went without
-- a question). Where the windows are is left out.
private function xtbPrint pObject
   local tDigest, tText, tSub
   put xtbStateText(pObject, true, false) into tText
   if word 1 of pObject is "stack" then
      if the owner of pObject is empty then
         repeat for each line tSub in xtaSubstacks(the long id of pObject)
            put xtbStateText(tSub, true, false) after tText
         end repeat
         put xtbNotLookedAt(the long id of pObject) after tText
      end if
   else if word 1 of pObject is not "card" then
      -- A control of a background, or a background: what it holds on
      -- each of its cards, not only on the one its long id names
      put xtbValueText(xtbTextsByCard(pObject)) after tText
   end if
   put md5Digest(textEncode(tText, "UTF-8")) into tDigest
   return base64Encode(tDigest)
end xtbPrint

-- The most cards and controls of a stack that xtaStackPrint reads
constant kMaxPrintCards = 50
constant kMaxPrintControls = 200

-- A digest of how the main stack of pStack is, with its substacks: the same
-- text later means that nothing in it was changed meanwhile (where its
-- windows are and how far things are scrolled is left out). Empty for one
-- of more cards or controls than are read quickly, and for one with a name
-- that does not read back (xtaIsPlainId, or a substack's that is a number):
-- of these it is not known. For the bridge's close_stack.
function xtaStackPrint pStack
   local tPrint, tError
   try
      put xtbStackPrint(pStack) into tPrint
   catch tError
   end try
   return tPrint
end xtaStackPrint

private function xtbStackPrint pStack
   local tMain, tStacks, tStack, tSub, tCards, tControls, tIndex
   put xtbMainStackOf(pStack) into tMain
   if not xtaIsPlainId("stack" && quote & the short name of tMain & quote) or xtaSubstacksLeftOut(tMain) is not empty then
      return empty
   end if
   put tMain & return & xtaSubstacks(tMain) into tStacks
   put 0 into tCards
   put 0 into tControls
   repeat for each line tStack in tStacks
      add the number of cards of tStack to tCards
      if tCards > kMaxPrintCards then
         return empty
      end if
      repeat with tIndex = 1 to the number of cards of tStack
         add the number of controls of card tIndex of tStack to tControls
      end repeat
      if tControls > kMaxPrintControls then
         return empty
      end if
   end repeat
   return xtbPrint(tMain)
end xtbStackPrint

-- The objects of the main stack of pStack, and of its substacks, to whose
-- scripts a window of the Script Editor holds changes that the user has not
-- applied: long ids, one per line. rSure is false when there may be others
-- (no IDE, one that does not say, or scripts that go to an editor outside
-- it).
function xtaUnappliedScripts pStack, @rSure
   local tMain, tEditors, tEditor, tChanged, tLine, tSure, tList, tError
   put xtbMainStackOf(pStack) into tMain
   put not xtbHasOutsideEditor() into rSure
   try
      put revListScriptEditors() into tEditors
      repeat for each line tEditor in tEditors
         put xtbUnappliedIn(tEditor, tSure) into tChanged
         if tSure is false then
            put false into rSure
         end if
         repeat for each line tLine in tChanged
            if there is a tLine then
               if xtbMainStackOf(xtbStackOf(tLine)) is tMain then
                  put the long id of tLine & return after tList
               end if
            end if
         end repeat
      end repeat
   catch tError
      put false into rSure
   end try
   delete the last char of tList
   return tList
end xtaUnappliedScripts

-- True when there are such scripts, or when there may be
function xtaHasUnappliedScripts pStack
   local tSure
   return xtaUnappliedScripts(pStack, tSure) is not empty or tSure is false
end xtaHasUnappliedScripts

--------------------------------------------------------------------------------
-- A stack as text
--
-- An object as text, the same for the same object: its properties, by
-- name, its script and its custom properties, every set; with pDeep, what
-- it holds after it, in order (a stack's cards, a card's controls, a
-- group's). Its layer is left out, as the order says it; so is a stack's
-- id, which is the engine's count of the ids it gave, and what changes
-- while nobody changes the object: which button the keyboard is on, and
-- the frame an animated picture has come to. Unless pAll, so is how the
-- user looks at it: where a stack's window is, how far a field or a group
-- is scrolled, and where in its script the Script Editor was.

-- The main stack of pStack and its substacks (those that can be named:
-- the core's xtaSubstacks), as text: two stacks that are the same give the
-- same text
function xtaStackDump pStack
   local tMain, tText, tSub
   put xtbMainStackOf(pStack) into tMain
   put xtbStateText(tMain, true, true) into tText
   repeat for each line tSub in xtaSubstacks(tMain)
      put xtbStateText(tSub, true, true) after tText
   end repeat
   return tText
end xtaStackDump

private function xtbStateText pObject, pDeep, pAll
   local tText, tType, tProps, tKeys, tKey, tSet, tIndex, tCustom, tWidget, tState, tError
   put word 1 of the long id of pObject into tType
   if tType is "stack" then
      put "stack" && the short name of pObject & return into tText
   else
      put tType && "id" && the id of pObject & return into tText
   end if
   put the properties of pObject into tProps
   -- (On Windows and Linux a click leaves the keyboard on the button. Undo
   -- then asked about a button that the user had only tried, as changed
   -- since.)
   delete variable tProps["armed"]
   delete variable tProps["defaultButton"]
   if tProps["repeatCount"] is not 0 then
      delete variable tProps["currentFrame"]
   end if
   if not pAll then
      delete variable tProps["iconic"]
      delete variable tProps["hScroll"]
      delete variable tProps["vScroll"]
   end if
   put the keys of tProps into tKeys
   sort lines of tKeys
   repeat for each line tKey in tKeys
      if tKey is "layer" then
         next repeat
      end if
      if tType is "stack" and (tKey is "id" or (tKey is "rect" and not pAll)) then
         next repeat
      end if
      put "  " & tKey & "=" & xtbValueText(tProps[tKey]) & return after tText
   end repeat
   put "  (script)=" & xtbValueText(the script of pObject) & return after tText
   put "  (custom)=" & xtbValueText(the customProperties of pObject) & return after tText
   repeat for each line tSet in the customPropertySets of pObject
      put the customProperties[tSet] of pObject into tCustom
      if tSet is "cREVGeneral" and not pAll then
         -- (The Script Editor keeps here where the user was in the script.
         -- Undo then asked about an object whose script they had only
         -- looked at, as changed since.)
         delete variable tCustom["scripteditorvscroll"]
         delete variable tCustom["scripteditorselection"]
         if the keys of tCustom is empty then
            next repeat
         end if
      end if
      put "  (custom " & tSet & ")=" & xtbValueText(tCustom) & return after tText
   end repeat
   -- A widget's own properties are in none of those, so Undo did not see
   -- that the user had set one, nor that a run had. Its state as the
   -- engine exports it holds them.
   if tType is "widget" then
      try
         put the long id of pObject into tWidget
         export tWidget to array tState
         put "  (widget)=" & xtbValueText(tState) & return after tText
      catch tError
      end try
   end if
   if not pDeep then
      return tText
   end if
   switch tType
      case "stack"
         repeat with tIndex = 1 to the number of cards of pObject
            put xtbStateText(the long id of card tIndex of pObject, true, pAll) after tText
         end repeat
         break
      case "card"
         -- Each control is read through this card: one of a group that
         -- several cards show (a background) has a text, or a hilite, for
         -- each card, and its long id names only the card that is open. So
         -- what the other cards held was never read: Undo did not ask
         -- about what the user typed there, and a run that changed only
         -- that was said to have left the stack as it was.
         repeat with tIndex = 1 to the number of controls of pObject
            put xtbStateText("control id" && the id of control tIndex of pObject && "of" && pObject, false, pAll) after tText
         end repeat
         break
      case "group"
         repeat with tIndex = 1 to the number of controls of pObject
            put xtbStateText(the long id of control tIndex of pObject, false, pAll) after tText
         end repeat
         break
   end switch
   return tText
end xtbStateText

-- A value as one line: an array's keys sorted, each with its value
private function xtbValueText pValue
   local tKeys, tKey, tText
   if pValue is an array then
      put the keys of pValue into tKeys
      sort lines of tKeys
      repeat for each line tKey in tKeys
         put tKey & ":" & xtbValueText(pValue[tKey]) & ";" after tText
      end repeat
      return "{" & tText & "}"
   end if
   replace "\" with "\\" in pValue
   replace return with "\n" in pValue
   replace numToChar(13) with "\r" in pValue
   return pValue
end xtbValueText

--------------------------------------------------------------------------------
-- Checkpoints
--
-- A checkpoint is the main stack, with its substacks, saved to a file of
-- its own before a run on it: "save as" with messages locked (no
-- saveStackRequest, so the IDE does not count it as saved), then the
-- stack's file set back, so the stack is saved where it was, and an
-- unsaved stack stays unsaved. Restoring is "revert" with the stack's
-- file set to the checkpoint for the moment.
--
-- A checkpoint goes as soon as nothing can be undone with it: its run was
-- undone, or never can be. One is kept although its run cannot be undone:
-- that of a stack the run itself closed, which may be all there is of a
-- stack never saved. All of them go when the assistant is turned off, and
-- what a session that ended without that left goes when a later one
-- starts (xtbSweepCheckpoints). The files are the user's alone to read.

-- What earlier sessions left is looked for when this library is started.
-- (The engine sends this more than once for one start, and again for each
-- library started after this one: it does nothing then.)
on libraryStack
   xtbSweepCheckpoints
   pass libraryStack
end libraryStack

-- Deletes the checkpoints of sessions that ended without turning the
-- assistant off (the IDE crashed, or was ended). In the temporary folder,
-- the folder xtalkassistant-<process>-<seconds>-<number> holds those of one
-- session. This one has none yet, so a folder with this process's own id
-- is from a process that had it before, and goes. Any other goes only when
-- nothing in it was touched for kLeftoverDays days and no process with its
-- id is running: an IDE left open for weeks still needs its checkpoints.
-- (Folders without a process in their name, xtalkassistant-<seconds>-
-- <number>, are from before it was there; how old they are decides.)
private command xtbSweepCheckpoints
   local tTemp, tLine, tName, tProcess, tRest, tRunning, tAsked, tError
   if sSwept is true or sCheckpointFolder is not empty then
      exit xtbSweepCheckpoints
   end if
   put true into sSwept
   put false into tAsked
   -- (nothing here may keep the assistant from starting)
   try
      put specialFolderPath("temporary") into tTemp
      if tTemp is empty or there is not a folder tTemp then
         exit xtbSweepCheckpoints
      end if
      repeat for each line tLine in folders(tTemp, "detailed")
         put urlDecode(item 1 of tLine) into tName
         put empty into tProcess
         put empty into tRest
         if not matchText(tName, "^xtalkassistant-([0-9]+)-[0-9]+(-[0-9]+)?$", tProcess, tRest) then
            next repeat
         end if
         if tRest is empty then
            put empty into tProcess
         end if
         if tProcess is empty or tProcess is not the processID then
            if not xtbIsLeftOver(tTemp & "/" & tName, item 5 of tLine) then
               next repeat
            end if
            if tProcess is not empty then
               if not tAsked then
                  put true into tAsked
                  put xtbProcesses() into tRunning
               end if
               -- (kept when the system does not say what is running)
               if tRunning is empty or tProcess is among the lines of tRunning then
                  next repeat
               end if
            end if
         end if
         xtbDeleteCheckpoints tTemp & "/" & tName
      end repeat
   catch tError
   end try
end xtbSweepCheckpoints

-- True when the folder pFolder, last changed at pChanged (in seconds), and
-- each file in it were not touched for kLeftoverDays days. One whose time
-- the system does not give counts as touched.
private function xtbIsLeftOver pFolder, pChanged
   local tLine, tLimit
   put the seconds - kLeftoverDays * 86400 into tLimit
   if pChanged is not a number or pChanged > tLimit then
      return false
   end if
   repeat for each line tLine in files(pFolder, "detailed")
      if item 5 of tLine is not a number or item 5 of tLine > tLimit then
         return false
      end if
   end repeat
   return true
end xtbIsLeftOver

-- Deletes the checkpoints in pFolder, then the folder when that leaves it
-- empty: a file that was not made here is not deleted
private command xtbDeleteCheckpoints pFolder
   local tFile
   repeat for each line tFile in files(pFolder)
      if matchText(tFile, "^checkpoint-[0-9]+\.livecode$") then
         delete file (pFolder & "/" & tFile)
      end if
   end repeat
   if files(pFolder) is empty then
      delete folder pFolder
   end if
end xtbDeleteCheckpoints

-- The ids of the processes that are running, one per line, or empty when
-- the system does not say (a list without this process's own is no answer)
private function xtbProcesses
   local tText, tLine, tProcess, tList, tOldHide, tError
   try
      if the platform is "Win32" then
         -- (no console window for it)
         put the hideConsoleWindows into tOldHide
         set the hideConsoleWindows to true
         try
            put shell("tasklist /NH /FO CSV") into tText
         catch tError
         end try
         set the hideConsoleWindows to tOldHide
         repeat for each line tLine in tText
            if matchText(tLine, "^\x22[^\x22]*\x22,\x22([0-9]+)\x22", tProcess) then
               put tProcess & return after tList
            end if
         end repeat
      else if there is a folder "/proc/self" then
         put folders("/proc") into tList
      else
         repeat for each line tLine in shell("ps -A -o pid=")
            put word 1 of tLine & return after tList
         end repeat
      end if
   catch tError
      return empty
   end try
   if the processID is not among the lines of tList then
      return empty
   end if
   return tList
end xtbProcesses

-- Deletes the checkpoint of the entry pIndex, when it has one: nothing can
-- be undone with it any more
private command xtbDropCheckpoint pIndex
   local tFile
   put sJournal[pIndex]["checkpoint"] into tFile
   if tFile is empty then
      exit xtbDropCheckpoint
   end if
   if there is a file tFile then
      delete file tFile
   end if
   delete variable sCheckpointSize[tFile]
   delete variable sCheckpointScriptOnly[tFile]
end xtbDropCheckpoint

-- True while the checkpoint pFile can be gone back to: its file is there,
-- with the size it was saved with. A revert takes the stack out of memory
-- before it reads the file, so one cut short or written over since would
-- take the user's stack away and put nothing back. (One whose size the
-- system does not say is not called damaged: it would be given up, and
-- deleted.)
private function xtbCheckpointIsGood pFile
   local tSize
   if pFile is empty or there is not a file pFile then
      return false
   end if
   put xtbFileSize(pFile) into tSize
   return tSize is empty or sCheckpointSize[pFile] is empty or sCheckpointSize[pFile] is tSize
end xtbCheckpointIsGood

-- The size of the file pFile in bytes, or empty when the system does not
-- say
private function xtbFileSize pFile
   local tFolder, tLine, tError
   set the itemDelimiter to slash
   put item 1 to -2 of pFile into tFolder
   put item -1 of pFile into pFile
   set the itemDelimiter to comma
   try
      repeat for each line tLine in files(tFolder, "detailed")
         if urlDecode(item 1 of tLine) is pFile then
            return item 2 of tLine
         end if
      end repeat
   catch tError
   end try
   return empty
end xtbFileSize

-- Saves a checkpoint of the main stack of pStack; returns its file, or
-- empty with the reason in the result
function xtaCheckpointSave pStack
   local tMain, tFile, tOldFile, tError, tProblem, tScriptOnly, tOldMask
   put xtbMainStackOf(pStack) into tMain
   -- (when this library was started with messages locked)
   xtbSweepCheckpoints
   if sCheckpointFolder is empty or there is not a folder sCheckpointFolder then
      put specialFolderPath("temporary") & "/xtalkassistant-" & the processID & "-" & the seconds & "-" & random(100000) into sCheckpointFolder
      put xtbPrivateFiles() into tOldMask
      create folder sCheckpointFolder
      xtbPrivateFilesEnd tOldMask
      if there is not a folder sCheckpointFolder then
         put empty into sCheckpointFolder
         return "the folder for checkpoints could not be made in" && specialFolderPath("temporary") for error
      end if
      if tOldMask is empty and the platform is not "Win32" then
         -- (where the engine could not be told)
         get shell("chmod 700" && quote & sCheckpointFolder & quote)
      end if
   end if
   add 1 to sCheckpointCount
   put sCheckpointFolder & "/checkpoint-" & sCheckpointCount & ".livecode" into tFile
   put the fileName of tMain into tOldFile
   -- A script-only stack is saved as its script alone, so its checkpoint
   -- held nothing else: undoing a run took away the cards and controls
   -- the stack had in memory. The checkpoint is saved as a whole stack,
   -- and the stack is script-only again after it, and after a revert.
   put (the scriptOnly of tMain is true) into tScriptOnly
   lock messages
   put xtbPrivateFiles() into tOldMask
   try
      if tScriptOnly then
         set the scriptOnly of tMain to false
      end if
      save tMain as tFile
      put the result into tProblem
   catch tError
      put xtbErrorMessage(tError) into tProblem
   end try
   xtbPrivateFilesEnd tOldMask
   if tScriptOnly then
      set the scriptOnly of tMain to true
      put true into sCheckpointScriptOnly[tFile]
   end if
   set the fileName of tMain to tOldFile
   unlock messages
   if tProblem is not empty or there is not a file tFile then
      if tProblem is empty then
         put "the file was not written" into tProblem
      end if
      return tProblem for error
   end if
   put xtbFileSize(tFile) into sCheckpointSize[tFile]
   return tFile
end xtaCheckpointSave

-- What is made from here until xtbPrivateFilesEnd is the user's alone to
-- read, where the system has file modes: a checkpoint has the user's
-- scripts and data in it, and the temporary folder is often one that every
-- user of the computer shares. (On Windows it is the user's own.) Returns
-- what xtbPrivateFilesEnd puts back.
private function xtbPrivateFiles
   local tOldMask, tError
   if the platform is "Win32" then
      return empty
   end if
   try
      put the umask into tOldMask
      -- (63 is 077 in octal: nothing for the group, nothing for others)
      set the umask to (tOldMask bitOr 63)
   catch tError
      return empty
   end try
   return tOldMask
end xtbPrivateFiles

private command xtbPrivateFilesEnd pOldMask
   if pOldMask is an integer then
      set the umask to pOldMask
   end if
end xtbPrivateFilesEnd

-- Reverts the main stack of pStack to the checkpoint pPath; the result is
-- empty, or what went wrong
-- pFileName: the name the stack has in that file, when the stack was
-- renamed since (xtaBuildRenameStack); it keeps the name it has now
-- The windows stay as the user has them: a revert leaves the stack on its
-- first card with its window where the file has it, and closes its
-- substacks, so where each window is, the card it shows and which
-- substacks are open are noted first and put back after.
function xtaCheckpointRestore pPath, pStack, pFileName
   local tMain, tName, tOldFile, tOldDefault, tError, tProblem, tWindows
   if there is not a file pPath then
      return "the checkpoint's file is gone"
   end if
   if there is not a pStack then
      return "the stack is no longer open"
   end if
   put xtbMainStackOf(pStack) into tMain
   put the short name of tMain into tName
   put the fileName of tMain into tOldFile
   put xtbWindowsOf(tMain) into tWindows
   -- Reverting the defaultStack crashes this engine at the next "there is
   -- a stack": it is moved to this stack, which stays
   put the defaultStack into tOldDefault
   set the defaultStack to the short name of me
   lock messages
   try
      set the fileName of tMain to pPath
      revert stack tName
      -- (both names are looked for among the stacks in memory: "there is a
      -- stack" loads a file of that name, which is then taken for the stack)
      if pFileName is not empty and pFileName is not tName and xtbStackNamedInMemory(tName, false) is empty \
            and xtbStackNamedInMemory(pFileName, false) is not empty and the effective filename of stack pFileName is pPath then
         set the name of stack pFileName to tName
      end if
   catch tError
      put xtbErrorMessage(tError) into tProblem
   end try
   if xtbStackNamedInMemory(tName, false) is not empty then
      set the fileName of stack tName to tOldFile
      if tProblem is empty then
         -- (the checkpoint of a script-only stack is a whole stack)
         if sCheckpointScriptOnly[pPath] is true then
            set the scriptOnly of stack tName to true
         end if
         xtbPutWindowsBack the long id of stack tName, tWindows
      end if
   else if tProblem is empty then
      -- (the engine says nothing when it reads no stack back)
      put "the stack could not be read back from the checkpoint" into tProblem
   end if
   unlock messages
   if tOldDefault is not empty and there is a stack tOldDefault then
      set the defaultStack to tOldDefault
   end if
   return tProblem
end xtaCheckpointRestore

-- Where the windows of the main stack pMain and of its substacks are: an
-- array by stack name ("" for the main stack) of "mode" (0 when it is not
-- open), "rect" and "card" (the id of the card it shows)
private function xtbWindowsOf pMain
   local tWindows, tSub, tStack
   put the mode of pMain into tWindows["main"]["mode"]
   put the rect of pMain into tWindows["main"]["rect"]
   put the id of this card of pMain into tWindows["main"]["card"]
   repeat for each line tStack in xtaSubstacks(pMain)
      put the short name of tStack into tSub
      put the mode of tStack into tWindows["subs"][tSub]["mode"]
      put the rect of tStack into tWindows["subs"][tSub]["rect"]
      put the id of this card of tStack into tWindows["subs"][tSub]["card"]
   end repeat
   return tWindows
end xtbWindowsOf

-- Puts the windows of the main stack pMain and of its substacks back as
-- pWindows (xtbWindowsOf's) has them, with messages locked by the caller:
-- each where it was, on the card it showed when that card is still there,
-- and a substack that was open is opened again as it was (an editable
-- window, a palette or a modeless one; one that was modal is left closed)
private command xtbPutWindowsBack pMain, pWindows
   local tSub, tStack, tCard, tError
   try
      set the rect of pMain to pWindows["main"]["rect"]
      if pWindows["main"]["mode"] is not 0 and there is a card id pWindows["main"]["card"] of pMain then
         put the long id of card id pWindows["main"]["card"] of pMain into tCard
         go tCard
      end if
   catch tError
   end try
   repeat for each key tSub in pWindows["subs"]
      try
         if there is not a stack tSub of pMain then
            next repeat
         end if
         put the long id of stack tSub of pMain into tStack
         set the rect of tStack to pWindows["subs"][tSub]["rect"]
         switch pWindows["subs"][tSub]["mode"]
            case 1
               go tStack
               break
            case 2
               modeless tStack
               break
            case 3
               palette tStack
               break
            default
               next repeat
         end switch
         if there is a card id pWindows["subs"][tSub]["card"] of tStack then
            put the long id of card id pWindows["subs"][tSub]["card"] of tStack into tCard
            go tCard
         end if
      catch tError
      end try
   end repeat
end xtbPutWindowsBack

-- The name the main stack that was named pName (its long id pRef) has
-- after a run on it: the same while a main stack of that name is in
-- memory; the new one when the run renamed it (a stack with a file is
-- found by its long id, which is its file; one with no file as the one
-- main stack, not the IDE's, that is new since pMains listed them); or
-- empty when it cannot be found (the run closed it)
private function xtbNameAfterRun pName, pRef, pMains
   local tName, tNew
   if pName is among the lines of the mainStacks then
      return pName
   end if
   repeat for each line tName in the mainStacks
      if the long id of stack tName is pRef then
         return tName
      end if
      if tName is not among the lines of pMains then
         if not xtbIsIDEStack(the long id of stack tName) then
            put tName & return after tNew
         end if
      end if
   end repeat
   if pRef is ("stack" && quote & pName & quote) and the number of lines of tNew is 1 then
      return line 1 of tNew
   end if
   return empty
end xtbNameAfterRun

-- A run that left its stack closed (its journal entry pEntry is "closed")
-- kept a checkpoint that nothing can be taken back to: the text for the
-- model does not say that the user can go back to it, and says why not
private command xtbSayRunClosedItsStack @xResult, pEntry
   if pEntry["state"] is not "closed" then
      exit xtbSayRunClosedItsStack
   end if
   replace ", after a checkpoint that the user can go back to" with empty in xResult["text"]
   put return & "The stack is not open any more after this run (the run closed it, or made it part of another stack), so this run cannot be undone." after xResult["text"]
end xtbSayRunClosedItsStack

--------------------------------------------------------------------------------
-- Runs
--
-- A run is JSON: "code" (statements, run as the Message Box runs them:
-- what "put" without a container puts goes into the Message Box, and
-- "return" gives a value back, in the sandbox and on the user's stack,
-- where the code is sent as the Message Box sends it, "send script"),
-- "where" ("sandbox", the default, or "stack"), for the sandbox "handlers"
-- (handlers the code can call), and for the user's stack "stack" (its
-- name, empty for the one the user works on) and "target" (the id of the
-- card or control that is "me", the current card when none).

-- How the words begin in "unseen" (below) and in "beyond" for a property
-- whose handler is in a script elsewhere (xtbPropsElsewhere); its name
-- follows, in brackets
constant kPropsElsewhere = "uses properties that other scripts have handlers for"

-- Checks a run before the user is asked. Returns an array: "ok",
-- "problems" (for the model), "where", "code", "handlers", "stack" (the
-- long id of the user's stack, for a run on it), "target", "risks" (what
-- it does that cannot be undone, as xtaRiskScan gives it) and "label"
-- (for the user). The sandbox is a stack in the same engine, so it does
-- not keep code from the user's stacks: "risks" has "the user's stacks"
-- when the code names one that it does not run on, "stacksNamed" has
-- their long ids, and "unseen" has what keeps the scan from vouching for
-- the code (xtaCodeScan). "note" (for the model, and in the run's answer)
-- says when "stack" or "target" came for a run in the sandbox, which
-- reads neither.
function xtaRunPlan pInput, pStack
   local tRun, tWhere, tCode, tHandlers, tCounts, tCheck, tLine, tTarget, tTargetValue, tStack
   local tScan, tNamed, tOthers, tMain, tOwn, tName, tRisk, tProps
   put false into tRun["ok"]
   put toLower(word 1 to -1 of xtaJsonText(xtaJsonMember(pInput, "where"))) into tWhere
   if tWhere is empty then
      put "sandbox" into tWhere
   end if
   if tWhere is not "sandbox" and tWhere is not "stack" then
      put "where is " & quote & "sandbox" & quote & " or " & quote & "stack" & quote into tRun["problems"]
      return tRun
   end if
   put tWhere into tRun["where"]
   put xtaJsonText(xtaJsonMember(pInput, "code")) into tCode
   replace crlf with return in tCode
   replace numToChar(13) with return in tCode
   if word 1 to -1 of tCode is empty then
      put "Give the code to run (statements, as in the Message Box)." into tRun["problems"]
      return tRun
   end if
   put xtaScriptCounts(tCode) into tCounts
   if tCounts["handlers"] > 0 then
      put "code is statements, run as the Message Box runs them. Handlers go in handlers (in the sandbox), or into the stack with make_changes." \
            into tRun["problems"]
      return tRun
   end if
   put xtaCheckScript(tCode, empty) into tCheck
   if tCheck["ok"] is not true then
      put "The code does not compile:" into tRun["problems"]
      repeat for each line tLine in tCheck["issues"]
         put return & "- " & tLine after tRun["problems"]
      end repeat
      return tRun
   end if
   put tCode into tRun["code"]

   put xtaJsonText(xtaJsonMember(pInput, "handlers")) into tHandlers
   replace crlf with return in tHandlers
   replace numToChar(13) with return in tHandlers
   if word 1 to -1 of tHandlers is not empty then
      if tWhere is "stack" then
         put "handlers run in the sandbox only. To run new handlers in the user's stack, put them there with make_changes first, then run code that calls them." \
               into tRun["problems"]
         return tRun
      end if
      put xtaScriptCounts(tHandlers) into tCounts
      if tCounts["handlers"] is 0 or tCounts["statements"] > 0 then
         put "handlers holds whole handlers only; statements go in code." into tRun["problems"]
         return tRun
      end if
      put xtaCheckScript(tHandlers, empty) into tCheck
      if tCheck["ok"] is not true then
         put "The handlers do not compile:" into tRun["problems"]
         repeat for each line tLine in tCheck["issues"]
            put return & "- " & tLine after tRun["problems"]
         end repeat
         return tRun
      end if
      if matchText(tHandlers, "(?im)^\s*(private\s+)?(on|command|function)\s+(" & kRunHandler & "|msgChanged)\b") then
         put "handlers may not define" && kRunHandler && "or msgChanged: the sandbox uses them." into tRun["problems"]
         return tRun
      end if
   end if
   put tHandlers into tRun["handlers"]

   if tWhere is "stack" then
      put xtbTargetStack(xtaJsonText(xtaJsonMember(pInput, "stack")), pStack) into tTarget
      if tTarget["problem"] is not empty then
         put tTarget["problem"] into tRun["problems"]
         return tRun
      end if
      put tTarget["stack"] into tStack
      put tStack into tRun["stack"]
      put word 1 to -1 of xtaJsonText(xtaJsonMember(pInput, "target")) into tTargetValue
      if tTargetValue is empty then
         put xtbCurrentCard(tStack) into tRun["target"]
      else if xtbIsAnId(tTargetValue) and there is a card id tTargetValue of tStack then
         put the long id of card id tTargetValue of tStack into tRun["target"]
      else if xtbIsAnId(tTargetValue) and there is a control id tTargetValue of tStack then
         put the long id of control id tTargetValue of tStack into tRun["target"]
      else
         put "The stack" && quote & the short name of tStack & quote && "has no card or control with the id" && quote & tTargetValue & quote & "." into tRun["problems"]
         return tRun
      end if
      put "Run on the stack" && quote & the short name of xtbMainStackOf(tStack) & quote & ", as" && xtbLabel(tRun["target"]) into tRun["label"]
   else
      put "Run in a sandbox (a hidden stack made for the run)" into tRun["label"]
      if word 1 to -1 of xtaJsonText(xtaJsonMember(pInput, "stack")) is not empty \
            or word 1 to -1 of xtaJsonText(xtaJsonMember(pInput, "target")) is not empty then
         put "Note: stack and target count only with where" && quote & "stack" & quote & \
               ". This code ran in the sandbox, where" && quote & "this stack" & quote && "is the sandbox, and not on that stack." into tRun["note"]
      end if
   end if

   put xtaCodeScan(tHandlers & return & tCode) into tScan
   put tScan["unseen"] into tRun["unseen"]
   put xtbStacksNamed(tScan) into tNamed
   put tScan["stacks"] into tOthers
   if tWhere is "stack" then
      -- The stack it runs on has a checkpoint, so that stack named is
      -- neither a risk nor a thing unseen: any other stack is
      put xtbMainStackOf(tStack) into tMain
      put xtbWithoutLine(tNamed, tMain) into tNamed
      put the short name of tMain & return & the effective fileName of tMain & return & the substacks of tMain into tOwn
      put empty into tOthers
      repeat for each line tName in tScan["stacks"]
         if tName is not among the lines of tOwn then
            put tName & return after tOthers
         end if
      end repeat
      if tScan["anyStack"] is true and tOthers is empty then
         -- (which stack, the text does not settle: the user is asked)
         put empty into tNamed
      end if
   end if
   put xtbWithoutLine(tScan["risks"], "other stacks") into tRun["risks"]
   if tNamed is not empty then
      put "the user's stacks" into tRisk
   else if tOthers is not empty or (tWhere is "sandbox" and tScan["anyStack"] is true) then
      put "other stacks" into tRisk
   end if
   if tRisk is not empty then
      if tRun["risks"] is not empty then
         put return after tRun["risks"]
      end if
      put tRisk after tRun["risks"]
   end if
   if tNamed is empty and tOthers is empty and tScan["anyStack"] is not true then
      put xtbWithoutLine(tRun["unseen"], "names a stack") into tRun["unseen"]
   else if "names a stack" is not among the lines of tRun["unseen"] then
      if tRun["unseen"] is not empty then
         put return before tRun["unseen"]
      end if
      put "names a stack" before tRun["unseen"]
   end if
   put tNamed into tRun["stacksNamed"]
   -- A property can be a call too: that of a script elsewhere
   put xtbPropsElsewhere(tHandlers & return & tCode, tMain) into tProps
   if tProps is not empty then
      if tRun["unseen"] is not empty then
         put return after tRun["unseen"]
      end if
      put kPropsElsewhere && "(" & xtbSomeNames(tProps) & ")" after tRun["unseen"]
   end if
   -- (for the question: the stacks it can change are saved first, those of
   -- a run on a stack too, which a build library before this did not do)
   put true into tRun["savesOthers"]
   -- What of that an allowance for the session does not cover
   put tRun["unseen"] into tRun["beyond"]
   if tWhere is "stack" and tRun["unseen"] is not empty then
      xtbCoverOwnHandlers tRun, tScan, tMain
   end if
   put (tRun["risks"] is empty and tRun["beyond"] is empty) into tRun["covered"]
   put true into tRun["ok"]
   return tRun
end xtaRunPlan

--------------------------------------------------------------------------------
-- What an allowance for a stack covers
--
-- "Allow on This Stack" lets code run on that stack with no question, and
-- code calls the stack's own handlers more often than not. Those are
-- covered: they are what the user let run. Nothing beyond them is: a
-- library's handler, the IDE's, one of another stack. So a call is
-- covered only when the stack's own handler is the one that answers it,
-- and a message only when its text settles that it goes to an object of
-- the stack; and as handlers of the stack can bring another stack to the
-- front while the code runs, each message is looked at again when it is
-- sent (xtbGuardBegin).

-- The stack whose script goes before every other while a run that was not
-- asked about calls handlers of its stack by a name that others have too,
-- or sends messages (xtbGuardBegin). Named here, above the first handler
-- that looks for it: above its line, a constant is no more than a word.
constant kGuardStack = "revXTalkAssistantGuard"

-- Messages that the engine itself sends, which the IDE's own scripts
-- before every other one take and pass on: that they do is no reason to
-- ask about one that the code sends to an object of the stack
constant kEngineMessages = "mousedown,mouseup,mouserelease,mousestilldown,mousedoubledown,mousedoubleup,mouseenter,mouseleave,mousewithin,mousemove,menupick,keydown,keyup,rawkeydown,rawkeyup,arrowkey,tabkey,returnkey,enterkey,returninfield,enterinfield,escapekey,backspacekey,deletekey,functionkey,openfield,closefield,exitfield,textchanged,selectionchanged,focusin,focusout,opencontrol,preopencontrol,closecontrol,opencard,preopencard,closecard,openbackground,preopenbackground,closebackground,openstack,preopenstack,closestack,closestackrequest,resizestack,movestack,suspendstack,resumestack,iconifystack,uniconifystack,movestopped,resizecontrol,movecontrol,scrollbardrag,scrollbarlineinc,scrollbarlinedec,scrollbarpageinc,scrollbarpagedec,dragstart,dragenter,dragleave,dragmove,dragdrop,dragend,idle"

-- Says in xRun, a run on the main stack pMain, what of its "unseen" an
-- allowance for that stack does not cover: "beyond", worded as "unseen"
-- is. "ownCalls" has the stack's own handlers that the code uses, one per
-- line, and "guard" what xtbGuardBegin looks at while it runs. pScan is
-- xtaCodeScan's.
private command xtbCoverOwnHandlers @xRun, pScan, pMain
   local tName, tLetter, tLetters, tIsOwn, tLeft, tOwn, tIndex, tSent, tKey, tUsed, tObject, tSentLeft, tOut, tOldDefault, tError
   put the defaultStack into tOldDefault
   try
      -- (where the run begins: its objects are looked for from there)
      set the defaultStack to xtbStackName(xtbStackOf(xRun["target"]))
      repeat for each line tName in pScan["calls"]
         put pScan["kinds"][toLower(tName)] into tLetters
         put (tLetters is not empty and matchText(tName, "^[A-Za-z_][A-Za-z0-9_]*$")) into tIsOwn
         repeat for each char tLetter in tLetters
            if tIsOwn then
               put (xtbAnswers(xRun["target"], tName, tLetter, pMain, true) is "own" \
                     and not xtbFrontAnswers(tName, tLetter, pMain)) into tIsOwn
            end if
         end repeat
         if not tIsOwn then
            put tName & return after tLeft
            next repeat
         end if
         put tName into xRun["ownCalls"][toLower(tName)]
         repeat for each char tLetter in tLetters
            put true into tUsed["target"][tLetter && toLower(tName)]
            -- With a handler of that name beyond the stack too, that its
            -- own answers is looked at again at each call: the code may
            -- have taken it away
            if xtbBeyondAnswers(tName, tLetter) then
               put tName into xRun["guard"][tLetter && toLower(tName)]["name"]
            end if
         end repeat
      end repeat
      put false into tSentLeft
      if pScan["sent"] is an array then
         put xtbOwnHandlers(pMain) into tOwn
         repeat with tIndex = 1 to the number of elements of pScan["sent"]
            put pScan["sent"][tIndex] into tSent
            put tSent["name"] into tName
            put tSent["kind"] && toLower(tName) into tKey
            put tSent["object"] into tObject
            put (tName is not empty and tSent["settled"] is true and tOwn[tKey] is true) into tIsOwn
            if tIsOwn then
               put not xtbFrontAnswers(tName, tSent["kind"], pMain) into tIsOwn
            end if
            if tIsOwn and matchText(tObject, "^(|me|this (card|cd|stack)|([a-z]+ (id )?(\x22[^\x22]*\x22|[0-9]+)( (of|in) |$))+(me|this (card|cd|stack)|stack \x22[^\x22]*\x22)?)$") then
               -- An object that is there now, whose message another
               -- script answers (a behavior from another stack), is asked
               -- about now rather than stopped by the guard
               put xtbObjectNow(tObject, xRun["target"]) into tObject
               if tObject is not empty then
                  put xtbOwnAnswers(tObject, tName, tSent["kind"], pMain) into tIsOwn
               end if
            else if tSent["verb"] is "call" then
               -- (the engine does not say which object a call goes to, so
               -- the guard works it out: from a name or a number only)
               put false into tIsOwn
            end if
            if tSent["verb"] is "call" and tSent["object"] is not empty and tSent["object"] is not "me" then
               put tSent["object"] & return after xRun["guard"][tKey]["called"]
               put true into tUsed["called"][tKey]
            else
               put true into tUsed["target"][tKey]
            end if
            if tIsOwn then
               put tName into xRun["ownCalls"][toLower(tName)]
               put tName into xRun["guard"][tKey]["name"]
            else
               put true into tSentLeft
            end if
         end repeat
         -- (a name that is called of an object, and sent too, leaves the
         -- guard unable to tell the one from the other)
         repeat for each line tKey in the keys of tUsed["called"]
            if tUsed["target"][tKey] is true then
               put true into tSentLeft
            end if
         end repeat
      end if
   catch tError
      -- (what could not be worked out is asked about)
      put empty into xRun["ownCalls"]
      put empty into xRun["guard"]
      put xRun["unseen"] into xRun["beyond"]
      xtbRestoreDefaultStack tOldDefault
      exit xtbCoverOwnHandlers
   end try
   xtbRestoreDefaultStack tOldDefault
   delete the last char of tLeft
   if "names a stack" is among the lines of xRun["unseen"] then
      put "names a stack" & return after tOut
   end if
   if tSentLeft then
      put "sends messages" & return after tOut
   end if
   if tLeft is not empty then
      put "calls handlers that are not in this code (" & xtbSomeNames(tLeft) & ")" & return after tOut
   end if
   repeat for each line tName in xRun["unseen"]
      if tName begins with kPropsElsewhere then
         put tName & return after tOut
      end if
   end repeat
   delete the last char of tOut
   put tOut into xRun["beyond"]
   combine xRun["ownCalls"] by return
end xtbCoverOwnHandlers

-- The first five of pNames (one per line), and how many more there are
private function xtbSomeNames pNames
   local tName, tCount, tShown
   put 0 into tCount
   repeat for each line tName in pNames
      add 1 to tCount
      if tCount > 5 then
         return tShown & ", and" && the number of lines of pNames - 5 && "more"
      end if
      if tShown is not empty then
         put ", " after tShown
      end if
      put tName after tShown
   end repeat
   return tShown
end xtbSomeNames

-- True when the script of pObject itself (not a behavior of it) has a
-- handler named pName, of a kind that is one of pLetters: "M", a message
-- or a command; "F", a function; "B" and "A", before and after. A private
-- one counts only with pPrivateToo: no other script can call it.
private function xtbScriptHas pObject, pName, pLetters, pPrivateToo
   local tPrivate, tHandlers, tWritten
   if pPrivateToo is true then
      put "P?" into tPrivate
   end if
   put the revAvailableHandlers of pObject into tHandlers
   if matchText(tHandlers, "(?im)^" & tPrivate & "[" & pLetters & "] ?" & pName & "( |$)") then
      return true
   end if
   -- It may be another name of one of them (xtbHandlersOf)
   put the revScriptDescription of pObject into tWritten
   put tWritten["aliases"][pName] into tWritten
   return tWritten is not empty and matchText(tHandlers, "(?im)^[" & pLetters & "] ?\Q" & tWritten & "\E( |$)")
end xtbScriptHas

-- The handlers of the script of pObject, as the revAvailableHandlers has
-- them, and a line like it for each other name that the script gives one
-- of them: with the line alias "rev*" for "oxt*" in it, a command oxtFoo
-- answers to revFoo too. A private one has no other name.
private function xtbHandlersOf pObject
   local tHandlers, tOthers, tOther, tByName, tLine, tMore
   put the revAvailableHandlers of pObject into tHandlers
   put the revScriptDescription of pObject into tOthers
   put tOthers["aliases"] into tOthers
   if tOthers is not an array then
      return tHandlers
   end if
   repeat for each key tOther in tOthers
      put tOther & return after tByName[tOthers[tOther]]
   end repeat
   repeat for each line tLine in tHandlers
      if char 1 of tLine is "P" then
         next repeat
      end if
      repeat for each line tOther in tByName[word 2 of tLine]
         put return & word 1 of tLine && tOther && word 3 to 4 of tLine after tMore
      end repeat
   end repeat
   return tHandlers & tMore
end xtbHandlersOf

-- The object that pObject, as code has it (a name or a number in each
-- part, or nothing for the object the code runs as), is for code that runs
-- as pTarget: a long id, or empty when there is none now
private function xtbObjectNow pObject, pTarget
   local tObject, tError
   if pObject is empty then
      put "me" into pObject
   end if
   try
      put value("the long id of" && pObject, pTarget) into tObject
   catch tError
      put empty into tObject
   end try
   return tObject
end xtbObjectNow

-- True when pName, sent to pObject, stays with the main stack pMain: the
-- object is one of that stack and a script of the stack answers; or none
-- does at all, for a message of the engine's (a click on a button with no
-- script is no error)
private function xtbOwnAnswers pObject, pName, pLetter, pMain
   local tAnswer
   if xtbMainStackOf(pObject) is not pMain then
      return false
   end if
   put xtbAnswers(pObject, pName, pLetter, pMain, false) into tAnswer
   return tAnswer is "own" or (tAnswer is empty and toLower(pName) is among the items of kEngineMessages and not xtbBeyondAnswers(pName, pLetter, true))
end xtbOwnAnswers

-- Which script answers pName (a command or a message, pLetter "M", or a
-- function, "F") when code calls it from pObject, or sends it there: "own"
-- when it is one of the main stack pMain, "other" when a behavior from
-- another stack comes first or on the way, and empty when no script from
-- pObject to pMain has it. The way is the engine's: each object's script,
-- then its behaviors, then its owner; for a card, its backgrounds too.
private function xtbAnswers pObject, pName, pLetter, pMain, pPrivateToo
   local tObject, tAnswer, tControl, tCount
   put the long id of pObject into tObject
   repeat forever
      put xtbChainAnswers(tObject, pName, pLetter, pMain, pPrivateToo) into tAnswer
      if tAnswer is not empty then
         return tAnswer
      end if
      put false into pPrivateToo
      if word 1 of tObject is "card" then
         put the number of groups of tObject into tCount
         repeat with tControl = 1 to tCount
            if the backgroundBehavior of group tControl of tObject is true then
               put xtbChainAnswers(the long id of group tControl of tObject, pName, pLetter, pMain, false) into tAnswer
               if tAnswer is not empty then
                  return tAnswer
               end if
            end if
         end repeat
      end if
      if the owner of tObject is empty then
         return empty
      end if
      put the long id of the owner of tObject into tObject
   end repeat
end xtbAnswers

-- The same for the script of pObject and its behaviors alone
private function xtbChainAnswers pObject, pName, pLetter, pMain, pPrivateToo
   local tScript, tCount, tAnswer
   put pObject into tScript
   repeat with tCount = 1 to 32
      if tCount > 1 and xtbMainStackOf(tScript) is not pMain then
         if xtbScriptHas(tScript, pName, pLetter & "BA", false) then
            return "other"
         end if
      else if tAnswer is empty and xtbScriptHas(tScript, pName, pLetter, pPrivateToo) then
         put "own" into tAnswer
      end if
      put false into pPrivateToo
      if the behavior of tScript is empty then
         return tAnswer
      end if
      put xtaBehaviorOf(tScript) into tScript
      if tScript is empty then
         -- (its stack has a name that does not read back)
         return "other"
      end if
   end repeat
   return "other"
end xtbChainAnswers

-- True when a script before every other one (the frontScripts) that is not
-- of the main stack pMain has a handler named pName. The IDE's own count
-- for every name but those of the engine's messages.
private function xtbFrontAnswers pName, pLetter, pMain
   local tScript, tStack
   repeat for each line tScript in the frontScripts
      if tScript contains kGuardStack then
         -- (one that a run could not take away)
         next repeat
      end if
      put xtbMainStackOf(tScript) into tStack
      if tStack is pMain or (toLower(pName) is among the items of kEngineMessages \
            and (xtbIsIDEStack(tStack) or xtbIsAssistantObject(tStack))) then
         next repeat
      end if
      if xtbChainAnswers(the long id of tScript, pName, pLetter & "BA", tStack, false) is not empty then
         return true
      end if
   end repeat
   return false
end xtbFrontAnswers

-- True when a script after the stack's own on a message's way has a
-- handler named pName: a stack in use, a script in the back, Home; and
-- when that cannot be told. With pNotIDE, the IDE's own do not count.
private function xtbBeyondAnswers pName, pLetter, pNotIDE
   local tScript, tScripts, tStack
   put the backScripts into tScripts
   repeat for each line tScript in the stacksInUse
      put return & "stack" && quote & tScript & quote after tScripts
   end repeat
   if there is a stack "Home" then
      put return & "stack" && quote & "Home" & quote after tScripts
   end if
   repeat for each line tScript in tScripts
      if tScript is empty then
         next repeat
      end if
      if there is not a tScript then
         return true
      end if
      put xtbMainStackOf(tScript) into tStack
      if pNotIDE is true and (xtbIsIDEStack(tStack) or xtbIsAssistantObject(tStack)) then
         next repeat
      end if
      if xtbChainAnswers(the long id of tScript, pName, pLetter & "BA", tStack, false) is not empty then
         return true
      end if
   end repeat
   return false
end xtbBeyondAnswers

-- The handlers that a message can reach in the scripts of the main stack
-- pMain, its substacks, their cards and controls, and those of their
-- behaviors that are objects of that main stack: an array whose keys are
-- "M" or "F", a space and the name in lower case. No private one: a
-- message does not reach it.
private function xtbOwnHandlers pMain
   local tOwn, tStacks, tStack, tCard, tCards, tControl, tControls, tSeen, tId
   put the long id of pMain & return & xtaSubstacks(the long id of pMain) into tStacks
   repeat for each line tStack in tStacks
      xtbAddHandlers tStack, pMain, tOwn
      put empty into tSeen
      put the number of cards of tStack into tCards
      repeat with tCard = 1 to tCards
         xtbAddHandlers the long id of card tCard of tStack, pMain, tOwn
         put the number of controls of card tCard of tStack into tControls
         repeat with tControl = 1 to tControls
            put the id of control tControl of card tCard of tStack into tId
            if tSeen[tId] is true then
               -- (a background's controls are on each of its cards)
               next repeat
            end if
            put true into tSeen[tId]
            xtbAddHandlers the long id of control tControl of card tCard of tStack, pMain, tOwn
         end repeat
      end repeat
   end repeat
   return tOwn
end xtbOwnHandlers

private command xtbAddHandlers pObject, pMain, @xOwn
   local tCount, tLine
   repeat with tCount = 1 to 32
      if tCount = 1 or xtbMainStackOf(pObject) is pMain then
         repeat for each line tLine in xtbHandlersOf(pObject)
            if word 1 of tLine is "M" or word 1 of tLine is "F" then
               put true into xOwn[word 1 of tLine && toLower(word 2 of tLine)]
            end if
         end repeat
      end if
      put xtaBehaviorOf(pObject) into pObject
      if pObject is empty then
         exit xtbAddHandlers
      end if
   end repeat
end xtbAddHandlers

-- pLines without the lines that are pLine
private function xtbWithoutLine pLines, pLine
   local tOut, tLine
   repeat for each line tLine in pLines
      if tLine is not pLine then
         put tLine & return after tOut
      end if
   end repeat
   delete the last char of tOut
   return tOut
end xtbWithoutLine

-- The stack whose script goes before every other while code runs, to keep
-- each thing that the code puts into the Message Box, which holds only
-- the last (xtbPutsBegin)
constant kPutsStack = "revXTalkAssistantPuts"

-- The runs under way, by number (the last one's is sRunCount), each an
-- array: "run" (xtaRunPlan's); "state" ("asked", "begun" once its message
-- has come, and "ended" once its code has come back); what was taken before
-- the code ran, for what is done after it; and what came of the code
-- (xtbRunBegin)
local sRuns, sRunCount

-- Has xtaRunNow carry out pRun in a message of its own, waits until it has,
-- and gives what it kept (sRuns). Code that leaves every handler that is
-- running (exit to top, which many stacks have where the user cancels, and
-- what Stop in the debugger does) leaves that message, and what asked for
-- the run goes on. Sent from here, such code took it along: Claude's call
-- got no answer, the assistant's window said it was working until the
-- assistant was turned off, and what the run had changed had no Undo.
private function xtbRunInItsMessage pRun
   local tKey, tMessage, tError, tDone
   add 1 to sRunCount
   put sRunCount into tKey
   put pRun into sRuns[tKey]["run"]
   put "asked" into sRuns[tKey]["state"]
   send "xtaRunNow" && tKey to me in 0 milliseconds
   put the result into tMessage
   try
      wait until sRuns[tKey]["state"] is not "asked" or not xtbIsPending(tMessage) with messages
   catch tError
   end try
   if sRuns[tKey]["state"] is "asked" then
      cancel tMessage
      if tError is not empty then
         -- (the wait ends with an error only when the user stops it)
         xtbRunRefused tKey, "The user stopped it before it began, so nothing ran.", "Did not run: you stopped it"
      else
         -- A script that ran meanwhile cancelled the message (some cancel
         -- all that are pending): it runs from here, as it used to
         xtaRunNow tKey
      end if
   end if
   put sRuns[tKey] into tDone
   delete variable sRuns[tKey]
   return tDone
end xtbRunInItsMessage

-- True while the message pMessage (its id) is still to be sent
private function xtbIsPending pMessage
   local tLine
   repeat for each line tLine in the pendingMessages
      if item 1 of tLine is pMessage then
         return true
      end if
   end repeat
   return false
end xtbIsPending

-- Nothing of the run pKey ran: why, for the model, and in a line for the user
private command xtbRunRefused pKey, pWhy, pSummary
   put false into sRuns[pKey]["refused"]["ok"]
   put false into sRuns[pKey]["refused"]["ran"]
   put pWhy into sRuns[pKey]["refused"]["error"]
   put pWhy into sRuns[pKey]["refused"]["text"]
   put pSummary into sRuns[pKey]["refused"]["summary"]
end xtbRunRefused

-- The message that carries out the run pKey (xtbRunInItsMessage). An error
-- on the way to the code is kept, for xtaRunCode to throw.
on xtaRunNow pKey
   local tError
   if sRuns[pKey]["state"] is not "asked" then
      exit xtaRunNow
   end if
   put "begun" into sRuns[pKey]["state"]
   try
      xtbRunBegin pKey
   catch tError
      put true into sRuns[pKey]["failed"]
      put tError into sRuns[pKey]["thrown"]
   end try
end xtaRunNow

-- Readies the run pKey and runs its code. Everything from the look at the
-- stack to the end of the code is one message, in which nothing else runs
-- (but what the code itself waits for): a timer of the user's stack that
-- moved something in between would count as changed by the run.
private command xtbRunBegin pKey
   local tRun, tWhere, tMain, tMainRef, tCheckpoint, tError
   put sRuns[pKey]["run"] into tRun
   put tRun["where"] into tWhere
   if tWhere is "stack" then
      -- The first is asked without evaluating the id the plan took: one of
      -- a file the stack no longer has would make the engine read that file
      if xtbIsStaleStack(tRun["stack"]) or there is not a tRun["stack"] or there is not a tRun["target"] then
         xtbRunRefused pKey, "The stack or the object to run it as is no longer open.", "Did not run: the stack is no longer open"
         exit xtbRunBegin
      end if
      -- What the stack is known by before the run, which may rename it
      put xtbMainStackOf(tRun["stack"]) into tMainRef
      put the short name of tMainRef into tMain
      put tMainRef into sRuns[pKey]["mainRef"]
      put tMain into sRuns[pKey]["main"]
      put the mainStacks into sRuns[pKey]["mains"]
      get xtbAnchorEntries(tMain)
      put xtbBeforePrints(tMain) into sRuns[pKey]["entry"]["before"]
      put xtbDumpPrint(tRun["stack"]) into sRuns[pKey]["print"]
      put xtaCheckpointSave(tRun["stack"]) into tCheckpoint
      if tCheckpoint is empty then
         xtbRunRefused pKey, "The checkpoint could not be saved (" & the result & "), so nothing ran.", "Did not run: the checkpoint could not be saved"
         exit xtbRunBegin
      end if
      put tCheckpoint into sRuns[pKey]["checkpoint"]
   end if
   -- A run in the sandbox can reach the user's stacks too, and a run on a
   -- stack the others: those its code can change are looked after here, and
   -- answered for before xtaRunCode returns
   put xtbSandboxWatch(tRun) into sRuns[pKey]["watch"]

   lock messages
   xtbPutsBegin
   put msg into sRuns[pKey]["msg"]
   put empty into msg
   if tWhere is "sandbox" then
      xtbMakeSandbox tRun["handlers"], tRun["code"]
      put the result into sRuns[pKey]["handlersLines"]
   end if
   unlock messages
   put the milliseconds into sRuns[pKey]["start"]
   try
      if tWhere is "sandbox" then
         set the defaultStack to kSandboxStack
         send kRunHandler to stack kSandboxStack
      else
         set the defaultStack to xtbStackName(xtbStackOf(tRun["target"]))
         xtbGuardBegin tRun
         send script tRun["code"] to tRun["target"]
      end if
      put the result into sRuns[pKey]["value"]
   catch tError
      put tError into sRuns[pKey]["error"]
   end try
   put "ended" into sRuns[pKey]["state"]
end xtbRunBegin

-- Runs pRun (xtaRunPlan's, ok). Returns an array: "ok" (true when it ran
-- without an error), "ran" (false when it could not start: then "error"
-- says why), "ms", "value" (what it returned), "output" (what it put into
-- the Message Box: every put, in order, one after the other, with "puts",
-- how many there were), "trace" and "errorText" (an error, in words, with the
-- lines around it), "stopped" (true when the user stopped it while it
-- ran: Control-period), "held" (true when something it did would have gone
-- beyond its stack, in a run that was not asked about, and was stopped:
-- xtbGuardBegin), "left" (true when the code did not come back: it, or a
-- handler it called, left every handler that was running, as exit to top
-- does, and Stop in the debugger), "entry" (for a run on the user's stack,
-- the journal entry that reverts it; none when the run left the stack as it
-- was, whose checkpoint is then deleted), "summary" (for the user) and
-- "text" (for the model). A run that changed stacks of the user's other
-- than the one it runs on has an entry for each one that can be taken back:
-- "entry" is the first, and "entries", "changed", "cannotUndo" and
-- "watched" say the rest (xtbSandboxWatchEnd).
function xtaRunCode pRun
   local tResult, tDone, tCheckpoint, tOldDefault, tError, tValue, tOutput, tHandlersLines, tEntry, tWhere, tBeforeRun, tKept, tSame
   local tPuts, tGuarded, tLeft, tWatch, tMainWas, tMainRefWas, tMainsWas, tMainNow, tMainRefNow, tStays
   put false into tResult["ok"]
   put false into tResult["ran"]
   if pRun["ok"] is not true then
      put "The run was not checked." into tResult["error"]
      return tResult
   end if
   put pRun["where"] into tWhere
   put the defaultStack into tOldDefault
   put xtbRunInItsMessage(pRun) into tDone
   if tDone["refused"] is an array then
      return tDone["refused"]
   end if
   if tDone["failed"] is true then
      -- (nothing ran)
      get xtbGuardEnd()
      if "msg" is among the keys of tDone then
         put tDone["msg"] into msg
      end if
      xtbPutsEnd
      unlock messages
      if tDone["checkpoint"] is not empty and there is a file tDone["checkpoint"] then
         delete file tDone["checkpoint"]
      end if
      throw tDone["thrown"]
   end if
   put tDone["main"] into tMainWas
   put tDone["mainRef"] into tMainRefWas
   put tDone["mains"] into tMainsWas
   put tDone["entry"] into tEntry
   put tDone["print"] into tBeforeRun
   put tDone["checkpoint"] into tCheckpoint
   put tDone["watch"] into tWatch
   put tDone["handlersLines"] into tHandlersLines
   put tDone["value"] into tValue
   put tDone["error"] into tError
   put (tDone["state"] is not "ended") into tLeft
   put tLeft into tResult["left"]
   put true into tResult["ran"]
   put the milliseconds - tDone["start"] into tResult["ms"]
   put xtbGuardEnd() into tGuarded
   put (tGuarded is not empty) into tResult["held"]
   if tError is empty then
      put tGuarded into tError
   end if
   put msg into tOutput
   lock messages
   put xtbPutsTaken(tOutput) into tPuts
   put tPuts["text"] into tOutput
   put tPuts["count"] into tResult["puts"]
   if tWhere is "sandbox" or tPuts["any"] is not true then
      -- The Message Box holds what it held before
      put tDone["msg"] into msg
   end if
   xtbPutsEnd
   if tWhere is "sandbox" then
      -- (one that cannot go now goes before the next run)
      try
         xtbDeleteOwnStack kSandboxStack
      catch tStays
      end try
   end if
   unlock messages
   xtbRestoreDefaultStack tOldDefault

   put xtbCut(tValue, kMaxOutputChars) into tResult["value"]
   put xtbCut(tOutput, kMaxOutputChars) into tResult["output"]
   put tError into tResult["trace"]
   put false into tResult["stopped"]
   if tError is not empty then
      put xtbRunErrorText(tError, pRun, tHandlersLines) into tResult["errorText"]
      put xtbWasStopped(tError) into tResult["stopped"]
   else
      put true into tResult["ok"]
   end if

   -- A run that left the stack as it was (it only read it) keeps no
   -- checkpoint and makes no entry: there is nothing to undo
   put true into tKept
   if tWhere is "stack" then
      -- The run may have renamed its stack, saved it as another file or
      -- closed it. It is found again by name, never by the id taken before
      -- the run, and what the journal and the run know it by follows: a
      -- run that renamed a stack never saved once made this handler throw
      put xtbNameAfterRun(tMainWas, tMainRefWas, tMainsWas) into tMainNow
      put "run" into tEntry["kind"]
      put tMainWas into tEntry["main"]
      put tMainRefWas into tEntry["mainId"]
      if tMainNow is not empty then
         if tMainNow is not tMainWas then
            xtbFollowRename tMainWas, tMainNow
         end if
         get xtbAnchorEntries(tMainNow)
         put the long id of stack tMainNow into tMainRefNow
         put xtbRenamedRef(pRun["stack"], tMainRefWas, tMainRefNow) into pRun["stack"]
         put xtbRenamedRef(pRun["target"], tMainRefWas, tMainRefNow) into pRun["target"]
         put xtbRenamedEntry(tEntry, tMainRefWas, tMainRefNow, tMainWas, tMainNow, empty, empty) into tEntry
         -- Digests, compared as text whose case counts
         set the caseSensitive to true
         put ("d" & xtbDumpPrint(tMainRefNow)) is ("d" & tBeforeRun) into tSame
         set the caseSensitive to false
         if tSame then
            put false into tKept
            delete file tCheckpoint
         end if
      end if
   end if
   if tWhere is "stack" and tKept then
      put tCheckpoint into tEntry["checkpoint"]
      put the number of elements of sJournal + 1 into tEntry["number"]
      put "Ran code on the stack" && quote & tEntry["main"] & quote into tEntry["summary"]
      if tMainNow is empty then
         -- The run closed its stack: there is nothing to put the
         -- checkpoint back into, and another stack of its name is not it
         put "closed" into tEntry["state"]
         put tMainRefWas into tEntry["stack"]
      else
         put "applied" into tEntry["state"]
         put tMainRefNow into tEntry["stack"]
         put xtbPrint(tEntry["stack"]) into tEntry["prints"][tEntry["stack"]]
         xtbTakeAfterPrints tEntry
         -- The run changed the stack: the IDE is told that it has
         -- changes not saved, as it is told after a batch
         xtbMarkEdited tEntry["stack"]
      end if
      put tEntry into sJournal[tEntry["number"]]
      xtbWatchStacks
      -- "entry" is the entry that reverts the run: one whose stack the
      -- run closed reverts nothing, and is not given as one that does
      if tEntry["state"] is "applied" then
         put tEntry["number"] into tResult["entry"]
      end if
   end if

   if tWhere is "sandbox" then
      put "Ran the code in a sandbox" into tResult["summary"]
      put "Ran in a sandbox (a hidden stack, deleted after the run)" into tResult["text"]
   else if tKept then
      put "Ran the code on the stack" && quote & tEntry["main"] & quote into tResult["summary"]
      put "Ran on the stack" && quote & tEntry["main"] & quote & ", as" && xtbLabel(pRun["target"]) & \
            ", after a checkpoint that the user can go back to" into tResult["text"]
   else
      put "Ran the code on the stack" && quote & tEntry["main"] & quote into tResult["summary"]
      put "Ran on the stack" && quote & tEntry["main"] & quote & ", as" && xtbLabel(pRun["target"]) & \
            ", and left it as it was (so there is nothing to undo)" into tResult["text"]
   end if
   put " in" && tResult["ms"] && "ms" after tResult["text"]
   if tLeft and tError is empty then
      put ": it left with exit to top, or was stopped in the debugger" after tResult["summary"]
      put ". It did not come back: the code, or a handler it called, left every handler that was running (exit to top does that, and so does Stop in the debugger). What came after that point was not done, and nothing was returned." after tResult["text"]
   else if tError is empty then
      put ": no error" after tResult["summary"]
      put ": no error." after tResult["text"]
   else if tResult["stopped"] then
      put ": you stopped it" after tResult["summary"]
      put ": the user stopped it before it ended (it may never end by itself). Where it was:" & return & tResult["errorText"] after tResult["text"]
   else
      put ": an error" after tResult["summary"]
      put ": it stopped at an error." & return & tResult["errorText"] after tResult["text"]
   end if
   if tValue is not empty then
      put return & "It returned:" && tResult["value"] after tResult["text"]
   end if
   if tOutput is not empty then
      if tPuts["count"] > 1 then
         put return & "It put into the Message Box" && tPuts["count"] && "times, in order:" & return & tResult["output"] after tResult["text"]
      else
         put return & "It put into the Message Box:" & return & tResult["output"] after tResult["text"]
      end if
   end if
   if tValue is empty and tOutput is empty and tError is empty and not tLeft then
      put return & "It returned nothing and put nothing into the Message Box (use return, or put without a container, to see a value)." after tResult["text"]
   end if
   if pRun["note"] is not empty then
      put return & pRun["note"] after tResult["text"]
   end if
   xtbSayRunClosedItsStack tResult, tEntry
   if tMainNow is not empty then
      -- (a new name of the run's own stack is no other stack's)
      put return & tMainNow after tWatch["mains"]
   else
      put tMainWas into tWatch["gone"]
   end if
   xtbSandboxWatchEnd tWatch, tResult
   return tResult
end xtaRunCode

--------------------------------------------------------------------------------
-- The user's stacks during a run
--
-- The sandbox is a stack in the same engine, so its code can name the
-- user's stacks and change them (set a script of stack "My App", delete a
-- button of it). Nothing was kept of them before such a run, so the change
-- was in no journal and Undo could not take it back. So before a run in
-- the sandbox, each main stack of the user's that the code can change is
-- looked after as a run on the stack looks after its own: how it is (a
-- print) and a checkpoint. After the run, a stack that is as it was keeps
-- no checkpoint and gets no entry; one that changed gets an entry of its
-- own, which Undo takes back as it takes back any run. Code that names no
-- stack of the user's, and cannot reach one, runs as before with nothing
-- taken. A run on a stack has a checkpoint of that stack; the others that
-- its code can change are looked after here in the same way, beside it.

-- The most stacks that get a checkpoint here before one run. A
-- checkpoint is the stack's whole file written again, so each makes the
-- run start later by what a save of that stack takes. Code names one stack
-- as a rule, seldom two; but code that says "the topStack" can reach every
-- stack in memory, and saving them all before each such run would keep the
-- user waiting. Three covers what code names and, for most people, every
-- stack they have open. A stack past it gets a print only: a change to it
-- is told, with the plain statement that it cannot be undone.
constant kMaxRunCheckpoints = 3

-- That number, for the question a caller asks before a run
function xtaRunCheckpointLimit
   return kMaxRunCheckpoints
end xtaRunCheckpointLimit

-- Before a run (pRun, xtaRunPlan's). Returns what xtbSandboxWatchEnd
-- needs after the run: "count", how many stacks are looked after (0 for
-- code that names no stack and cannot reach one; the stack of a run on a
-- stack is not one of them, as xtaRunCode looks after it); "on", the name
-- of that stack's main stack (empty in the sandbox); "gone", the same once
-- the run has closed it or made it part of another; "mains", the main stacks
-- in memory before the run; and for each stack, 1 to count: "name" and
-- "ref" (its main stack's short name and long id), "subs" (its
-- substacks), "print" (how it is, with its substacks), "before" (as a
-- run's entry keeps it), and "checkpoint" (its file; empty past
-- kMaxRunCheckpoints, and when it could not be saved: "why" then says so).
-- It never throws: a stack that cannot be read (one with a password) is
-- not looked after.
private function xtbSandboxWatch pRun
   local tWatch, tScan, tRef, tStack, tCount, tKept, tOwn, tError
   put 0 into tWatch["count"]
   -- What xtaRunPlan found says whether there is anything to look after:
   -- for most runs there is not, and such a run costs what it did
   if pRun["stacksNamed"] is empty and "names a stack" is not among the lines of pRun["unseen"] \
         and "code it builds as it runs" is not among the lines of pRun["risks"] then
      return tWatch
   end if
   put 0 into tCount
   put 0 into tKept
   try
      -- Which stacks is asked again now, of the stacks in memory now: the
      -- ids the plan took may name a file that a stack no longer has
      put xtaCodeScan(pRun["handlers"] & return & pRun["code"]) into tScan
      put the mainStacks into tWatch["mains"]
      if pRun["where"] is "stack" then
         put xtbMainStackOf(pRun["stack"]) into tOwn
         put the short name of tOwn into tWatch["on"]
      end if
      repeat for each line tRef in xtbWatchList(tScan)
         if tRef is tOwn then
            next repeat
         end if
         put empty into tStack
         put tWatch["on"] into tStack["on"]
         try
            put tRef into tStack["ref"]
            put the short name of tRef into tStack["name"]
            put the substacks of tRef into tStack["subs"]
            get xtbAnchorEntries(tStack["name"])
            put xtbBeforePrints(tStack["name"]) into tStack["before"]
            put xtbDumpPrint(tRef) into tStack["print"]
         catch tError
            next repeat
         end try
         if tKept < kMaxRunCheckpoints then
            try
               put xtaCheckpointSave(tRef) into tStack["checkpoint"]
               if tStack["checkpoint"] is empty then
                  put the result into tStack["why"]
               else
                  add 1 to tKept
               end if
            catch tError
               put xtbErrorMessage(tError) into tStack["why"]
            end try
         end if
         add 1 to tCount
         put tStack into tWatch[tCount]
      end repeat
   catch tError
   end try
   put tCount into tWatch["count"]
   return tWatch
end xtbSandboxWatch

-- The user's main stacks that a run is looked after for
-- (pScan, xtaCodeScan's of its code), their long ids one per line, those
-- that most need a checkpoint first: the stacks the code names; then, when
-- the code can reach stacks that its text does not name (the topStack, a
-- stack named by a variable, code that it builds as it runs), every other
-- one, those open in a window first, from the front. Never one of the
-- IDE's, nor of the assistant's (xtbStacksNamed).
private function xtbWatchList pScan
   local tAny, tNamed, tAll, tList, tName, tRef, tError
   set the caseSensitive to true
   put (pScan["anyStack"] is true or "code it builds as it runs" is among the lines of pScan["risks"]) into tAny
   put false into pScan["anyStack"]
   put xtbStacksNamed(pScan) into tNamed
   if not tAny then
      return tNamed
   end if
   put true into pScan["anyStack"]
   put xtbStacksNamed(pScan) into tAll
   if tNamed is not empty then
      put tNamed & return into tList
   end if
   repeat for each line tName in the openStacks
      put empty into tRef
      try
         put xtaReadableStack(tName) into tRef
         if tRef is not empty then
            put xtbMainStackOf(tRef) into tRef
         end if
      catch tError
         next repeat
      end try
      if tRef is among the lines of tAll and tRef is not among the lines of tList then
         put tRef & return after tList
      end if
   end repeat
   repeat for each line tRef in tAll
      if tRef is not among the lines of tList then
         put tRef & return after tList
      end if
   end repeat
   delete the last char of tList
   return tList
end xtbWatchList

-- After a run (pWatch, xtbSandboxWatch's): each stack that
-- was looked after is found again and compared with its print. One that is
-- as it was keeps nothing. One that changed and has a checkpoint gets a
-- journal entry of its own, and the IDE is told that it has changes not
-- saved. One that changed with no checkpoint, and one that is not open any
-- more, are named as what cannot be undone. No checkpoint file is left
-- that no entry holds, and nothing is thrown. Added to xResult
-- (xtaRunCode's): "watched" (how many stacks were looked after), "entry"
-- (the entry of the first stack whose change can be undone), "entries"
-- (the entry of each such stack, one per line; the run's own stack, when
-- it runs on one and changed it, is the first), "changed" (the stacks the
-- run changed or closed, by name, one per line), "cannotUndo" (those of
-- them that cannot be taken back), and the words for it at the end of
-- "summary" (for the user) and of "text" (for the model).
private command xtbSandboxWatchEnd pWatch, @xResult
   local tIndex, tGone, tStack, tOutcome, tError, tName, tTaken
   local tUndo, tLost, tLostNoRoom, tLostText, tClosed, tMade, tUnsure, tText, tSummary
   put pWatch["count"] + 0 into xResult["watched"]
   if xResult["watched"] is 0 then
      exit xtbSandboxWatchEnd
   end if
   if xResult["entry"] is not empty then
      put xResult["entry"] & return into xResult["entries"]
   end if
   -- The stacks that are gone under their names: the run renamed them,
   -- closed them or made them part of another stack
   repeat with tIndex = 1 to pWatch["count"]
      if pWatch[tIndex]["name"] is not among the lines of the mainStacks then
         put pWatch[tIndex]["name"] & return after tGone
      end if
   end repeat
   if pWatch["gone"] is not empty then
      put pWatch["gone"] & return after tGone
   end if
   repeat with tIndex = 1 to pWatch["count"]
      put pWatch[tIndex] into tStack
      put empty into tOutcome
      try
         put xtbWatchedStackAfter(tStack, pWatch["mains"], tGone) into tOutcome
      catch tError
         put "lost" into tOutcome["what"]
         put tStack["name"] into tOutcome["name"]
         put "it could not be looked at after the run" into tOutcome["why"]
      end try
      -- The checkpoint of a stack that got no entry is not left behind
      if tStack["checkpoint"] is not empty and not xtbCheckpointIsKept(tStack["checkpoint"]) then
         if there is a file tStack["checkpoint"] then
            delete file tStack["checkpoint"]
         end if
      end if
      put tOutcome["name"] & return after tTaken
      switch tOutcome["what"]
         case "undo"
            put tOutcome["name"] & return after tUndo
            put tOutcome["entry"] & return after xResult["entries"]
            if tOutcome["unsure"] is true then
               put tOutcome["name"] & return after tUnsure
            end if
            break
         case "lost"
            put tOutcome["name"] & return after tLost
            if tOutcome["why"] is empty and tStack["why"] is not empty then
               put "its checkpoint could not be saved (" & tStack["why"] & ")" into tOutcome["why"]
            end if
            if tOutcome["why"] is empty then
               put tOutcome["name"] & return after tLostNoRoom
            else
               put return & "The run changed the stack" && quote & tOutcome["name"] & quote & ", and this cannot be undone:" && tOutcome["why"] & "." after tLostText
            end if
            break
         case "closed"
            put tOutcome["name"] & return after tClosed
            break
      end switch
   end repeat
   delete the last char of xResult["entries"]
   put line 1 of xResult["entries"] into xResult["entry"]
   put tUndo & tLost & tClosed into xResult["changed"]
   delete the last char of xResult["changed"]
   put tLost & tClosed into xResult["cannotUndo"]
   delete the last char of xResult["cannotUndo"]
   if xResult["changed"] is empty then
      -- (it only read them: the answer is as it was)
      exit xtbSandboxWatchEnd
   end if
   -- A stack that the run made, or loaded, and left in memory
   repeat for each line tName in the mainStacks
      if tName is among the lines of pWatch["mains"] or tName is among the lines of tTaken then
         next repeat
      end if
      try
         if not xtbIsIDEStack(the long id of stack tName) then
            put tName & return after tMade
         end if
      catch tError
      end try
   end repeat

   if tUndo is not empty then
      if the number of lines of tUndo is 1 then
         put return & "The run changed the user's stack" && xtbQuotedList(tUndo) & ". A checkpoint of it was saved before the run, so this can be undone." after tText
      else
         put return & "The run changed" && the number of lines of tUndo && "of the user's stacks:" && xtbQuotedList(tUndo) & \
               ". A checkpoint of each was saved before the run, so each change can be undone." after tText
      end if
      if tUnsure is not empty then
         put return & "(It may have changed nothing in" && xtbQuotedList(tUnsure) & \
               ": a substack there has a name that these tools cannot use, so it was not compared.)" after tText
      end if
      put ". It changed" && xtbStacksWord(tUndo) && xtbQuotedList(tUndo) after tSummary
   end if
   if tLostNoRoom is not empty then
      put return & "The run changed" && xtbStacksWord(tLostNoRoom) && xtbQuotedList(tLostNoRoom) after tText
      if tUndo is not empty then
         put " too" after tText
      end if
      if the number of lines of tLostNoRoom is 1 then
         put ", and this cannot be undone: no checkpoint of it was saved before the run" after tText
      else
         put ", and this cannot be undone: no checkpoint of them was saved before the run" after tText
      end if
      if pWatch["on"] is empty then
         put " (a run in the sandbox saves" && kMaxRunCheckpoints && "stacks at most)." after tText
      else
         put " (a run on a stack saves" && kMaxRunCheckpoints && "other stacks at most)." after tText
      end if
   end if
   put tLostText after tText
   if tLost is not empty then
      if tUndo is empty then
         put ". It changed" && xtbStacksWord(tLost) && xtbQuotedList(tLost) & ", which cannot be undone" after tSummary
      else if the number of lines of tLost is 1 then
         put ". Its change to" && xtbQuotedList(tLost) && "cannot be undone" after tSummary
      else
         put ". Its changes to" && xtbQuotedList(tLost) && "cannot be undone" after tSummary
      end if
   end if
   if tClosed is not empty then
      if the number of lines of tClosed is 1 then
         put return & "The stack" && xtbQuotedList(tClosed) && "is not open any more after this run (the run closed it, or made it part of another stack), so what the run did to it cannot be undone." after tText
         put ". The stack" && xtbQuotedList(tClosed) && "is not open any more" after tSummary
      else
         put return & "The stacks" && xtbQuotedList(tClosed) && "are not open any more after this run (the run closed them, or made them part of another stack), so what the run did to them cannot be undone." after tText
         put ". The stacks" && xtbQuotedList(tClosed) && "are not open any more" after tSummary
      end if
   end if
   if tMade is not empty then
      if the number of lines of tMade is 1 then
         put return & "The run also left a new stack in memory," && xtbQuotedList(tMade) & ": undoing does not take it away." after tText
      else
         put return & "The run also left new stacks in memory," && xtbQuotedList(tMade) & ": undoing does not take them away." after tText
      end if
   end if
   put tText after xResult["text"]
   put tSummary after xResult["summary"]
end xtbSandboxWatchEnd

-- What became of one stack that a run was looked after for
-- (pStack, one of xtbSandboxWatch's; pMains, the main stacks before the
-- run), done as xtaRunCode does it for the stack of a run on a stack: the
-- stack is found again by its name, never by the id taken before the run
-- (the run may have renamed it, saved it as another file or closed it),
-- the journal follows a new name, and the stack is compared with its
-- print. pGone: the stacks looked after that are gone under their names,
-- one per line. Returns an array: "name" (the stack's name now, or the
-- one it had), "what" ("same": as it was; "undo": changed, with an entry,
-- whose number is "entry"; "lost": changed, and not to be undone, for want
-- of a checkpoint or for the reason in "why"; "closed": not open any more,
-- with an entry that cannot be undone when it had a checkpoint).
private function xtbWatchedStackAfter pStack, pMains, pGone
   local tOutcome, tWas, tRefWas, tNow, tRefNow, tEntry, tChanged, tSub
   put pStack["name"] into tWas
   put pStack["ref"] into tRefWas
   put tWas into tOutcome["name"]
   put xtbNameAfterRun(tWas, tRefWas, pMains) into tNow
   if tNow is not empty and tNow is not tWas and the number of lines of pGone > 1 then
      -- A stack never saved is known again only as the one new stack
      -- there is: with more than one gone, only a file tells which is which
      if the long id of stack tNow is not tRefWas then
         put empty into tNow
      end if
   end if
   put "run" into tEntry["kind"]
   put tWas into tEntry["main"]
   put tRefWas into tEntry["mainId"]
   put pStack["before"] into tEntry["before"]
   put true into tChanged
   if tNow is not empty then
      if tNow is not tWas then
         xtbFollowRename tWas, tNow
      end if
      get xtbAnchorEntries(tNow)
      put the long id of stack tNow into tRefNow
      put xtbRenamedEntry(tEntry, tRefWas, tRefNow, tWas, tNow, empty, empty) into tEntry
      put tNow into tOutcome["name"]
      put not xtbSamePrint(xtbDumpPrint(tRefNow), pStack["print"]) into tChanged
   end if
   if not tChanged then
      put "same" into tOutcome["what"]
      return tOutcome
   end if
   if tNow is not empty then
      -- A stack that the run made part of this one is in no checkpoint of
      -- this one: going back would take it out of memory with all that is
      -- in it, so this change is not one that Undo takes back
      repeat for each line tSub in the substacks of tRefNow
         if tSub is among the lines of pGone and tSub is not among the lines of pStack["subs"] then
            put "lost" into tOutcome["what"]
            put "the run made the stack" && quote & tSub & quote && "part of it, and going back would take that stack out of memory" into tOutcome["why"]
            xtbMarkEdited tRefNow
            return tOutcome
         end if
      end repeat
   end if
   if pStack["checkpoint"] is empty then
      if tNow is empty then
         put "closed" into tOutcome["what"]
      else
         put "lost" into tOutcome["what"]
         xtbMarkEdited tRefNow
      end if
      return tOutcome
   end if
   put pStack["checkpoint"] into tEntry["checkpoint"]
   put the number of elements of sJournal + 1 into tEntry["number"]
   if pStack["on"] is empty then
      put "Ran code in a sandbox that changed the stack" && quote & tEntry["main"] & quote into tEntry["summary"]
   else
      put "Ran code on the stack" && quote & pStack["on"] & quote && "that changed the stack" && quote & tEntry["main"] & quote into tEntry["summary"]
   end if
   if tNow is empty then
      -- The run closed it: there is nothing to put the checkpoint back
      -- into, and another stack of its name is not it
      put "closed" into tEntry["state"]
      put tRefWas into tEntry["stack"]
      put "closed" into tOutcome["what"]
   else
      put "applied" into tEntry["state"]
      put tRefNow into tEntry["stack"]
      put xtbPrint(tEntry["stack"]) into tEntry["prints"][tEntry["stack"]]
      xtbTakeAfterPrints tEntry
      put "undo" into tOutcome["what"]
      put (xtaSubstacksLeftOut(tRefNow) is not empty) into tOutcome["unsure"]
   end if
   put tEntry into sJournal[tEntry["number"]]
   put tEntry["number"] into tOutcome["entry"]
   xtbWatchStacks
   if tNow is not empty then
      xtbMarkEdited tRefNow
   end if
   return tOutcome
end xtbWatchedStackAfter

-- True when an entry of the journal holds the checkpoint file pFile
private function xtbCheckpointIsKept pFile
   local tIndex
   set the caseSensitive to true
   repeat with tIndex = the number of elements of sJournal down to 1
      if sJournal[tIndex]["checkpoint"] is pFile then
         return true
      end if
   end repeat
   return false
end xtbCheckpointIsKept

-- "stack" for one line of pNames, "stacks" for more
private function xtbStacksWord pNames
   if the number of lines of pNames is 1 then
      return "the stack"
   end if
   return "the stacks"
end xtbStacksWord

-- The names pNames, one per line, as words: "A"; "A" and "B"; "A", "B"
-- and "C"
private function xtbQuotedList pNames
   local tCount, tIndex, tText
   put the number of lines of pNames into tCount
   repeat with tIndex = 1 to tCount
      if tIndex > 1 and tIndex is tCount then
         put " and " after tText
      else if tIndex > 1 then
         put ", " after tText
      end if
      put quote & line tIndex of pNames & quote after tText
   end repeat
   return tText
end xtbQuotedList

-- The sandbox: a hidden stack whose script is the run's handlers, then a
-- handler of the statements, then a msgChanged that keeps what "put"
-- puts into the Message Box from opening it
private command xtbMakeSandbox pHandlers, pCode
   local tOldDefault, tScript, tLines
   xtbDeleteOwnStack kSandboxStack
   put the defaultStack into tOldDefault
   create invisible stack kSandboxStack
   set the _ideoverride of stack kSandboxStack to true
   set the defaultStack to tOldDefault
   -- The result is the number of lines before the run's own handler,
   -- which the line numbers of an error are counted from: those of the
   -- handlers (none when there are none, and a last empty line counts)
   if pHandlers is not empty then
      put pHandlers & return into tScript
   end if
   put the number of lines of tScript into tLines
   put "on" && kRunHandler & return & pCode & return & "end" && kRunHandler & return & \
         "on msgChanged" & return & "end msgChanged" after tScript
   set the script of stack kSandboxStack to tScript
   return tLines
end xtbMakeSandbox

-- Begins keeping what code puts into the Message Box: each put changes
-- the box and sends msgChanged, which a script before every other one
-- takes first, keeps, and passes on. When this cannot be set up, the run
-- gives what the box holds at its end, the last put, as it did before.
--
-- The IDE has a script in front too, which opens its Message Box at each
-- msgChanged that reaches it. Two kinds do not go on to it. What the
-- sandbox puts, as the box is given back what it held. And what this
-- script itself puts: it empties the box before a run, and gives it back
-- what it held when the run was in the sandbox or put nothing. The IDE
-- opened its Message Box at each, empty, over the user's work. (It is told
-- of the giving back when it has shown something since: what a handler of
-- the user's put that the sandbox called, or one that ran meanwhile.)
private command xtbPutsBegin
   local tError
   try
      xtbMakeClosedStack kPutsStack
      set the xtaBuilder of stack kPutsStack to the long id of me
      set the script of stack kPutsStack to "local sPuts, sCount, sChars, sShown" & return & \
            "on msgChanged" & return & \
            "if the long id of the target is the xtaBuilder of me then" & return & \
            "if sShown is true then" & return & \
            "pass msgChanged" & return & \
            "end if" & return & \
            "exit msgChanged" & return & \
            "end if" & return & \
            "add 1 to sCount" & return & \
            "if sChars < " & (kMaxOutputChars * 4) & " then" & return & \
            "put msg into sPuts[sCount]" & return & \
            "add the number of chars of msg to sChars" & return & \
            "end if" & return & \
            "if the long id of the target contains" && quote & kSandboxStack & quote && "then" & return & \
            "exit msgChanged" & return & \
            "end if" & return & \
            "put true into sShown" & return & \
            "pass msgChanged" & return & \
            "end msgChanged" & return & \
            "function xtaPutsTaken" & return & \
            "put sCount into sPuts[" & quote & "count" & quote & "]" & return & \
            "return sPuts" & return & \
            "end xtaPutsTaken"
      insert the script of stack kPutsStack into front
   catch tError
   end try
end xtbPutsBegin

-- Ends what xtbPutsBegin began
private command xtbPutsEnd
   local tError
   try
      if there is a stack kPutsStack then
         remove the script of stack kPutsStack from front
         xtbDeleteOwnStack kPutsStack
      end if
   catch tError
   end try
end xtbPutsEnd

-- What was put into the Message Box since xtbPutsBegin. Returns an array:
-- "count" (how many times the code put into it), "any" (true when it put
-- anything, an empty text too) and "text" (what it put, in order, one put
-- after the other). pLast is what the box holds at the end, the last put:
-- it is the text when there was one put or none was seen, as before, and
-- it is kept when the puts are too many to give whole.
private function xtbPutsTaken pLast
   local tPuts, tTaken, tError, tCount, tKept, tIndex, tText, tRoom
   put (pLast is not empty) into tPuts["any"]
   put pLast into tPuts["text"]
   if pLast is empty then
      put 0 into tPuts["count"]
   else
      put 1 into tPuts["count"]
   end if
   try
      if there is a stack kPutsStack then
         dispatch function "xtaPutsTaken" to stack kPutsStack
         put the result into tTaken
      end if
   catch tError
   end try
   if tTaken is not an array then
      return tPuts
   end if
   put tTaken["count"] into tCount
   if tCount is an integer and tCount > 0 then
      put true into tPuts["any"]
   end if
   if tCount is not an integer or tCount < 2 then
      return tPuts
   end if
   put the number of elements of tTaken - 1 into tKept
   repeat with tIndex = 1 to tKept
      put tTaken[tIndex] & return after tText
   end repeat
   if tKept < tCount then
      put "... (" & tCount - tKept && "more puts left out, but for the last)" & return & pLast & return after tText
   else if tTaken[tKept] is not pLast then
      -- (a put made while messages were locked is not seen: the box has it)
      put pLast & return after tText
      add 1 to tCount
   end if
   delete the last char of tText
   put the number of chars of pLast into tRoom
   if the number of chars of tText > kMaxOutputChars and tRoom < kMaxOutputChars div 2 then
      put char 1 to kMaxOutputChars - tRoom - 60 of tText & return & "... (the puts between are left out)" & return & pLast into tText
   end if
   put tText into tPuts["text"]
   put tCount into tPuts["count"]
   return tPuts
end xtbPutsTaken

-- What the guard (kGuardStack) looks at: "main" (the long id of the run's
-- main stack), "target", "depth" (how many handlers were running when the
-- run began), "names", xtaRunPlan's "guard", and "said" (what it stopped,
-- in words); empty when no run is looked at
local sGuard

-- Holds pRun, a run that the user was not asked about, to its own stack:
-- each message that its code sends, and each handler it calls whose name
-- others have too, comes here before any script answers it, and goes on
-- only when a handler of the stack is the one to answer. The plan read
-- that from the code's text; but a handler of the stack can leave another
-- stack in front, where the next "button 1" is not this stack's. Throws
-- when it cannot be set up, so that nothing runs.
private command xtbGuardBegin pRun
   local tKey, tScript, tName, tKind, tError
   get xtbGuardEnd()
   if pRun["unasked"] is not true or pRun["guard"] is not an array then
      exit xtbGuardBegin
   end if
   repeat for each line tKey in the keys of pRun["guard"]
      put word 2 of tKey into tName
      if word 1 of tKey is "F" then
         put "function" into tKind
      else
         put "on" into tKind
      end if
      put tKind && tName & return & "xtaRunGuard" && quote & tKey & quote & comma && "the long id of the target" & return & \
            "pass" && tName & return & "end" && tName & return after tScript
   end repeat
   try
      xtbMakeClosedStack kGuardStack
      set the script of stack kGuardStack to tScript
      insert the script of stack kGuardStack into front
      if the script of stack kGuardStack is not tScript or not (line 1 of the frontScripts contains kGuardStack) then
         put "not in place" into tError
      end if
   catch tError
   end try
   if tError is not empty then
      throw "The check that holds a run to its own stack could not be put in place, so nothing ran."
   end if
   put xtbMainStackOf(pRun["target"]) into sGuard["main"]
   put pRun["target"] into sGuard["target"]
   put the number of lines of the executionContexts - 1 into sGuard["depth"]
   put pRun["guard"] into sGuard["names"]
end xtbGuardBegin

-- Ends what xtbGuardBegin began, and gives what the guard stopped, in
-- words: dispatch keeps an error on the message's way to itself, and the
-- code may too
private function xtbGuardEnd
   local tError, tSaid
   put sGuard["said"] into tSaid
   put empty into sGuard
   try
      if there is a stack kGuardStack then
         remove the script of stack kGuardStack from front
         xtbDeleteOwnStack kGuardStack
      end if
   catch tError
   end try
   return tSaid
end xtbGuardEnd

-- The guard's scripts call this with each message or call that they see:
-- pKey is its key in xtaRunPlan's "guard", pObject the object it is for.
-- Only what the run's own code sends or calls is looked at: what the
-- stack's handlers do is theirs, and the user let them run. It throws, and
-- so the message goes nowhere, when no handler of the stack would answer.
on xtaRunGuard pKey, pObject
   local tContexts, tFrom, tRef, tRefs, tName, tLetter, tSaid
   if sGuard["names"][pKey]["name"] is empty then
      exit xtaRunGuard
   end if
   put the executionContexts into tContexts
   put sGuard["depth"] + 1 into tFrom
   if the number of lines of tContexts is not tFrom + 2 or item -2 of line tFrom of tContexts is not "message" then
      exit xtaRunGuard
   end if
   put word 1 of pKey into tLetter
   put word 2 of pKey into tName
   -- The target is the object that a message goes to, but for call, which
   -- leaves it as it was: the objects of the code's calls are found here
   put pObject into tRefs
   if sGuard["names"][pKey]["called"] is not empty then
      put empty into tRefs
      repeat for each line tRef in sGuard["names"][pKey]["called"]
         put xtbObjectNow(tRef, sGuard["target"]) & return after tRefs
      end repeat
   end if
   repeat for each line tRef in tRefs
      if tRef is not empty and xtbOwnAnswers(tRef, tName, tLetter, sGuard["main"]) then
         next repeat
      end if
      put sGuard["names"][pKey]["name"] && "was stopped" into tSaid
      if tRef is not empty and xtbMainStackOf(tRef) is not sGuard["main"] then
         put " on its way to the stack" && quote & the short name of xtbMainStackOf(tRef) & quote after tSaid
      else
         put ": no handler of the stack answers it there" after tSaid
      end if
      put tSaid & ". This code ran without a question, which is for the handlers of its own stack only. Send the same code again, and the user is asked." into sGuard["said"]
      throw sGuard["said"]
   end repeat
end xtaRunGuard

-- True when the run stopped because the user stopped it: its innermost
-- error is one of the engine's "aborted"
private function xtbWasStopped pTrace
   local tLine
   replace crlf with return in pTrace
   repeat for each line tLine in pTrace
      if word 1 to -1 of tLine is empty then
         next repeat
      end if
      return item 1 of tLine is among the items of kAbortErrors
   end repeat
   return false
end xtbWasStopped

-- A run's error in words. In the sandbox, a line number is said as the
-- model wrote it (of the handlers, or of the code); a run on the user's
-- stack has the line numbers of their scripts, and of the code (which the
-- engine counts from the line after its own first).
private function xtbRunErrorText pTrace, pRun, pHandlersLines
   local tText, tLine, tPending, tObject, tWhere, tLineNo, tExcerptSource, tExcerptLine, tNoSource, tNoLine
   replace crlf with return in pTrace
   repeat for each line tLine in pTrace
      if word 1 to -1 of tLine is empty then
         next repeat
      end if
      if item 1 of tLine is not an integer then
         put "- thrown by the script:" && tLine & return after tText
         next repeat
      end if
      if item 1 of tLine is kObjectNameError then
         put item 4 to -1 of tLine into tObject
         -- The lines of the assistant's own handlers are not the run's
         if not xtbIsAssistantObject(tObject) then
            put xtbRunTraceLines(tPending, tObject, pRun, pHandlersLines, tExcerptSource, tExcerptLine) after tText
         end if
         put empty into tPending
         next repeat
      end if
      put tLine & return after tPending
   end repeat
   -- Lines after the last object named are those of the handler that
   -- caught the error, the assistant's; but code sent to the user's stack
   -- ("send script", a run on the stack) runs as a handler of no object's
   -- script, and the engine names no object after its lines: an error in
   -- the code itself has only those lines, and its text was empty ("it
   -- stopped at an error." and nothing more). They are the code's, whose
   -- lines the engine counts from the line after its own first, up to the
   -- one that names its handler, "message"; the assistant's come after.
   if tPending is not empty and pRun["where"] is "stack" then
      put xtbSentCodeLines(tPending) into tPending
      -- The lines around it only when the error is the code's own (not of
      -- a handler of the stack it called, whose lines are above)
      if tPending is not empty and tText is empty then
         put xtbRunCodeLines(tPending, pRun, tExcerptSource, tExcerptLine) after tText
      else if tPending is not empty then
         put xtbRunCodeLines(tPending, pRun, tNoSource, tNoLine) after tText
      end if
   end if
   if tExcerptSource is not empty then
      put "Around that line:" & return & xtaScriptExcerpt(tExcerptSource, tExcerptLine) & return after tText
   end if
   if tText is not empty then
      delete the last char of tText
   end if
   return tText
end xtbRunErrorText

-- Of the lines of a trace that no object follows, those of the code sent
-- to the user's stack: up to the line that names its handler (message),
-- which "send script" gives it; none when there is no such line
private function xtbSentCodeLines pLines
   local tLine, tOut
   repeat for each line tLine in pLines
      put tLine & return after tOut
      if item 4 to -1 of tLine is "message" then
         delete the last char of tOut
         return tOut
      end if
   end repeat
   return empty
end xtbSentCodeLines

-- The lines of a trace that no object follows, in a run on the user's
-- stack: those of the code sent (xtbRunErrorText), in words, with the
-- code's own line numbers; the first gives the excerpt when none has
private function xtbRunCodeLines pLines, pRun, @xExcerptSource, @xExcerptLine
   local tText, tLine, tCode, tLineNo, tMessage, tHint
   repeat for each line tLine in pLines
      put item 1 of tLine into tCode
      put item 2 of tLine into tLineNo
      put item 4 to -1 of tLine into tHint
      -- The hint of the code's handler is its name, which says nothing
      if tHint is "message" then
         put empty into tHint
      end if
      put empty into tMessage
      if tCode > 0 then
         put line tCode of the scriptExecutionErrors into tMessage
      end if
      if tMessage is empty then
         put "error" && tCode into tMessage
      else
         put " (error" && tCode & ")" after tMessage
      end if
      put "- " & tMessage after tText
      if tLineNo is an integer and tLineNo > 1 then
         put ", line" && tLineNo - 1 && "of the code" after tText
         if xExcerptSource is empty then
            put pRun["code"] into xExcerptSource
            put tLineNo - 1 into xExcerptLine
         end if
      end if
      if tHint is not empty then
         put ", near" && quote & tHint & quote after tText
      end if
      put return after tText
   end repeat
   return tText
end xtbRunCodeLines

-- The lines of one object of a trace, in words; the first that has a line
-- number in the run's own code or handlers gives the excerpt
private function xtbRunTraceLines pLines, pObject, pRun, pHandlersLines, @xExcerptSource, @xExcerptLine
   local tText, tLine, tCode, tLineNo, tMessage, tWhere, tInSandbox, tHint
   put (pObject contains kSandboxStack) into tInSandbox
   repeat for each line tLine in pLines
      put item 1 of tLine into tCode
      put item 2 of tLine into tLineNo
      put item 4 to -1 of tLine into tHint
      put empty into tMessage
      if tCode > 0 then
         put line tCode of the scriptExecutionErrors into tMessage
      end if
      if tMessage is empty then
         put "error" && tCode into tMessage
      else
         put " (error" && tCode & ")" after tMessage
      end if
      put empty into tWhere
      if tLineNo is an integer and tLineNo > 0 then
         if tInSandbox then
            if tLineNo <= pHandlersLines then
               put ", line" && tLineNo && "of the handlers" into tWhere
               if xExcerptSource is empty then
                  put pRun["handlers"] into xExcerptSource
                  put tLineNo into xExcerptLine
               end if
            else if tLineNo > pHandlersLines + 1 then
               put ", line" && tLineNo - pHandlersLines - 1 && "of the code" into tWhere
               if xExcerptSource is empty then
                  put pRun["code"] into xExcerptSource
                  put tLineNo - pHandlersLines - 1 into xExcerptLine
               end if
            end if
         else
            put ", line" && tLineNo into tWhere
         end if
      end if
      put "- " & tMessage & tWhere after tText
      if tHint is not empty then
         put ", near" && quote & tHint & quote after tText
      end if
      put return after tText
   end repeat
   if pObject is not empty and not tInSandbox then
      put "  (in the script of" && pObject & ")" & return after tText
   end if
   return tText
end xtbRunTraceLines

-- What pCode does that cannot be undone, as words for the user, one per
-- line: "files", "the network", "other programs", "stacks saved, closed
-- or deleted", "quitting", "the clipboard", "printing", "messages sent for
-- later", "code it builds as it runs", "other stacks", "scripts it
-- changes", "scripts it reads", "scripts that stay in use", "settings
-- that stay changed", "databases", "the registry", "global variables",
-- "the mouse, the keyboard or the menus", "pictures of the screen". It
-- reads the code, so it cannot see what a handler the code calls does: the
-- user is told that too. It names what the code seems to use; it never
-- says that code is safe.
function xtaRiskScan pCode
   local tScan
   put xtaCodeScan(pCode) into tScan
   return tScan["risks"]
end xtaRiskScan

-- Words that open or close a block, a handler or a declaration: the first
-- word of a statement that is none of these, and no command of the
-- engine's, calls a handler
constant kScanStructure = "on,command,function,private,getprop,setprop,before,after,end,if,then,else,repeat,switch,case,default,break,next,exit,pass,return,try,catch,finally,throw,local,global,constant,variable,script"
-- Words that a bracket may follow without being a function called
constant kScanWords = "the,of,in,into,to,from,at,with,without,and,or,not,is,a,an,among,contains,mod,div,bitand,bitor,bitxor,bitnot,by,for,each,while,until,times,step,as,onto,this,me,it,there,no,any,first,second,third,fourth,fifth,sixth,seventh,eighth,ninth,tenth,last,middle,mid,previous,prev,char,chars,character,characters,word,words,line,lines,item,items,token,tokens,byte,bytes,codepoint,codepoints,codeunit,codeunits,sentence,sentences,paragraph,paragraphs,segment,segments,trueword,truewords,element,elements,key,button,btn,buttons,field,fld,fields,image,img,images,graphic,grc,graphics,group,grp,groups,background,bg,bkgnd,backgrounds,card,cd,cards,stack,stacks,scrollbar,sb,scrollbars,player,players,widget,widgets,control,controls,window,audioclip,videoclip,eps,menu,menuitem,layer,part,url,file,folder,directory,process,socket,driver,printer,down,up,begins,ends,within,through,thru,empty,true,false"

-- Words of the language that neither those lists nor the engine's own
-- (the commandNames, functionNames, propertyNames, constantNames) have
constant kScanKnown = "abgr,ac,acs,ae,aiff,alias,aligned,all,anchor,append,appending,appleevent,application,argb,array,ascending,ascii,audioclips,back,backward,barn,best,better,bgra,bgs,binary,bit,bkgnds,black,blinds,bmp,bookmark,boolean,box,browse,browser,btns,bucket,callback,caller,can,cds,center,cert,certificate,checkerboard,cipher,class,closed,color,colorpalette,connections,content,cookie,curl,current,cursors,curve,data,datagram,datagrams,dateitems,datetime,descending,dialog,dialogs,digest,display,dissolve,document,door,dropper,editing,effect,effects,elevated,epss,error,extension,eye,failure,fast,finding,finish,flc,flds,fli,font,forever,forth,forward,front,gif,globally,good,gray,grcs,grey,grps,header,hint,horizontal,host,httponly,hypercard,imgs,info,information,initially,int1,int1s,int2,int2s,int4,int4s,int8,int8s,integer,international,inverse,iris,iv,jpeg,keyword,lasso,layers,level,link,listener,logical,macseticon,magnifier,marked,markup,mask,matching,menuitems,message,messages,metacard,moves,moving,msg,neither,newest,normal,nothing,numeric,only,optimized,options,out,oval,page,paint,parts,passphrase,path,pause,pbm,pencil,pgm,picture,plain,playing,png,pnm,point,pointer,poly,polygon,port,ppm,preserving,printing,privatekey,program,proj,project,public,publickey,quality,question,raw,reading,real,real4,real4s,real8,real8s,really,recent,recursively,referringstack,reg,regex,regular,rel,relative,replacing,resource,resume,returnid,rgba,rounded,rsa,salt,sbs,sender,session,setup,shrink,slow,slowly,snapshot,sql,standard,standarderror,standardinput,standardoutput,stderr,stdin,stdout,stretch,strictly,string,styles,success,supercard,taskbar,tempo,titlebar,titled,types,uint1,uint1s,uint2,uint2s,uint4,uint4s,uint8,uint8s,ulaw,unicode,update,updating,urlheader,urlresult,using,var,vc,vcs,venetian,verification,vertical,very,video,videoclips,waiting,warning,wave,wd,where,white,whole,wildcard,wipe,wrap,writing,xbm,xwd"
-- Words that a variable, or a name without its quotes, may come right
-- after. After any other word, after a variable, a number, a literal or a
-- closed bracket, such a name begins another statement (xtbScanSplitLine)
constant kScanBeforeOperand = "the,of,in,into,to,from,at,with,without,and,or,not,is,a,an,among,contains,mod,div,bitand,bitor,bitxor,bitnot,wrap,by,for,each,while,until,step,as,onto,on,no,before,after,begins,ends,within,through,thru,using,where,char,chars,character,characters,word,words,line,lines,item,items,token,tokens,byte,bytes,codepoint,codepoints,codeunit,codeunits,sentence,sentences,paragraph,paragraphs,segment,segments,trueword,truewords,element,elements,key,button,btn,field,fld,image,img,graphic,grc,group,grp,background,bg,bkgnd,card,cd,stack,scrollbar,sb,player,widget,control,window,audioclip,videoclip,eps,menu,menuitem,layer,part,id,url,file,folder,directory,process,socket,driver,printer,alias,variable,local,global,filter,clear,type,titled,question,error,warning,info,information,password,passphrase,program,message,port,pattern,regex,wildcard,matching,whole,normal,string,salt,iv,digest,certificate,mask,format,tempo,size,array,script,document,urlresult,path,if,switch,case,catch"

-- Reads pCode (statements, handlers or both) and returns an array:
--    risks     what it seems to use that cannot be undone (see xtaRiskScan)
--    unseen    what keeps the scan from vouching for it, one per line, each
--              a way to end "it ...": "names a stack", "sends messages",
--              "calls handlers that are not in this code (a, b)"
--    calls     the handlers it calls and did not bring, one per line
--    kinds     for each of them, in lower case: "M" (called as a command),
--              "F" (as a function) or both letters
--    sent      the messages it sends, by number (xtbScanSent)
--    stacks    the stacks it names by a literal, one per line (never "this
--              stack", nor a stack that the code makes)
--    anyStack  true when it names a stack in a way that its text does not
--              settle (a variable, the topStack, the mainStacks, ...)
--    literals  the text of its literals, one per line
-- Comments and the text of literals are not read as code, but for a
-- literal that the code runs (do, send, call, dispatch, value, merge).
-- This is a list of what to look for, read from the code's text, so code
-- can be written to get past it: it names risks and never clears code.
function xtaCodeScan pCode
   local tScan, tParts, tRunParts, tCode, tAll, tRisks, tLiteral, tUnseen, tRest
   put xtbScanParts(pCode) into tParts
   put tParts["code"] into tCode
   -- (what is looked for is looked for in whole lines too: a line split
   -- where it should not be hides nothing)
   put tParts["lines"] & return & tCode into tAll
   if tParts["run"] is not empty then
      put xtbScanParts(tParts["run"]) into tRunParts
      put return & tRunParts["lines"] & return & tRunParts["code"] after tAll
   end if
   put tParts["literals"] into tScan["literals"]

   -- The stacks it names
   put false into tScan["anyStack"]
   xtbScanStacks tCode, tParts["literals"], tScan
   if tRunParts["code"] is not empty then
      xtbScanStacks tRunParts["code"], empty, tScan
   end if
   if matchText(tAll, "\b(topstack|mainstacks?|openstacks|defaultstack|mousestack|clickstack|substacks|(rev|oxt)loadedstacks|templatestack)\b") \
         or matchText(tAll, "\b(mousecontrol|selectedobjects?|selobjs?|selectedfield|selectedimage|selectedbutton|selectedgraphic|focusedobject)\b") \
         or matchText(tAll, "\b(clickfield|foundfield|dragsource|dragdestination|menuobject|controlatloc|controlatscreenloc)\b") \
         or xtbScanBuiltIn(tAll, "stacks|windows") then
      put true into tScan["anyStack"]
   end if
   repeat for each line tLiteral in tParts["literals"]
      -- (a literal that reads as the start of a reference to a stack)
      if matchText(tLiteral, "(?i)(^\s*|\bof\s+)stack\b") then
         put true into tScan["anyStack"]
         exit repeat
      end if
   end repeat

   if matchText(tAll, "url\s*\(?\s*\x22(file|binfile|resfile):") or matchText(tAll, "\b(open|close|read|write|seek)\b[^\n]*\b(file|driver)\b") \
         or matchText(tAll, "\bdelete\s+(file|folder|directory)\b") \
         or matchText(tAll, "\bcreate\s+(folder|directory|alias)\b") or matchText(tAll, "\brename\s") \
         or matchText(tAll, "\b(rev|oxt)(copy|delete|move)(file|folder)\b") or matchText(tAll, "\bthe\s+(defaultfolder|directory)\b") \
         or matchText(tAll, "\b(export|import)\b[^\n]*\bfile\b") or matchText(tAll, "\b(rev|oxt)zip") \
         or matchText(tAll, "\bset\s+(the\s+)?filename\b") or matchText(tAll, "\b(rev|oxt)xml[a-z0-9_]*file") \
         or matchText(tAll, "(?m)^\s*(record|_internal)\b(?!\s*(pause|resume)\b)") \
         or xtbScanBuiltIn(tAll, "files|folders|directories|drives|volumes|setresource|deleteresource|copyresource|getresource|getresources") then
      put "files" & return after tRisks
   end if
   if matchText(tAll, "url\s*\(?\s*\x22(https?|ftp):") or matchText(tAll, "\b(load|unload)\s+url\b") \
         or matchText(tAll, "\bopen\s+(secure\s+)?(datagram\s+)?socket\b") or matchText(tAll, "\baccept\s+(secure\s+)?(datagram\s+)?connections\b") \
         or matchText(tAll, "\b(read|write|close)\b[^\n]*\bsocket\b") or matchText(tAll, "\blaunch\s+url\b") \
         or matchText(tAll, "\bpost\b[^\n]*\bto\s+url\b") or matchText(tAll, "\blibur") \
         or matchText(tAll, "\b(tsnet|revbrowser|oxtbrowser)") or xtbScanBuiltIn(tAll, "hostnametoaddress|hostaddresstoname|dnsservers") then
      put "the network" & return after tRisks
   end if
   if not ("files" is among the lines of tRisks) and not ("the network" is among the lines of tRisks) and matchText(tAll, "\burl\b") then
      put "files or the network" & return after tRisks
   end if
   if xtbScanBuiltIn(tAll, "shell") or matchText(tAll, "\b(open|close)\s+process\b") \
         or matchText(tAll, "(?m)^\s*kill\b") \
         or matchText(tAll, "\b(read|write)\b[^\n]*\bprocess\b") \
         or matchText(tAll, "\blaunch\b(?!\s+url)") or matchText(tAll, "\bthe\s+shellcommand\b") \
         or matchText(tAll, "\bas\s+(applescript|vbscript|javascript|jscript)\b") or matchText(tAll, "\b(rev|oxt)(gourl|mail)") \
         or matchText(tAll, "\b(send|request|reply)\b[^\n]*\b(to\s+program|appleevent)\b") then
      put "other programs" & return after tRisks
   end if
   if matchText(tAll, "\b(save|revert)\b") or matchText(tAll, "\b(delete|close)\s+(this\s+)?stack\b") \
         or matchText(tAll, "\b(revide|oxtide|ide)[a-z0-9_]*(save|revert|close|delete|purge)") or matchText(tAll, "\b(rev|oxt)(save|revert)") then
      put "stacks saved, closed or deleted" & return after tRisks
   end if
   if matchText(tAll, "\bquit\b") then
      put "quitting" & return after tRisks
   end if
   if matchText(tAll, "\b(fullclipboarddata|clipboarddata|rawclipboarddata)\b") or matchText(tAll, "\bpaste\b") \
         or matchText(tAll, "(?m)^\s*cut\b") or matchText(tAll, "(?m)^\s*copy\b(?![^\n]*\bto\b)") then
      put "the clipboard" & return after tRisks
   end if
   if matchText(tAll, "\bprint\b") or matchText(tAll, "\bopen\s+printing\b") or matchText(tAll, "\b(rev|oxt)print") then
      put "printing" & return after tRisks
   end if
   if matchText(tAll, "\bsend\b[^\n]*\bin\s+[-+.0-9a-z(\x22]") then
      put "messages sent for later" & return after tRisks
   end if
   if matchText(tAll, "(?m)^\s*(do|debugdo)\b") or xtbScanBuiltIn(tAll, "value|merge") or tParts["built"] is true then
      put "code it builds as it runs" & return after tRisks
   end if
   if tScan["stacks"] is not empty or tScan["anyStack"] then
      put "other stacks" & return after tRisks
   end if
   -- (the properties of an object, set all at once, hold its script too)
   if matchText(tAll, "\bset\s+(the\s+)?(script|behavior|parentscript|properties)\s+of\b") then
      put "scripts it changes" & return after tRisks
   end if
   -- (a script that is read goes where the run's answer goes)
   put replaceText(tAll, "\bset\s+(the\s+)?script\s+of\b", "set") into tRest
   if matchText(tRest, "\bscript\s+of\b") then
      put "scripts it reads" & return after tRisks
   end if
   if matchText(tAll, "(?m)^\s*(insert|start\s+using|stop\s+using|load\s+extension|unload\s+extension)\b") \
         or matchText(tAll, "(?m)^\s*remove\b[^\n]*\bscript\b") then
      put "scripts that stay in use" & return after tRisks
   end if
   if matchText(tAll, "\bset\s+(the\s+)?(allowinterrupts|securemode|lockerrordialogs|cantabort|errormode|breakpoints|watchedvariables|tracestack|traceabort|tracereturn|traceuntil|tracedelay|debugcontext|scriptexecutionerrors|scriptparsingerrors|externals|stackfiles|(rev|oxt)librarymapping)\b") \
         or matchText(tAll, "(?m)^\s*choose\b") then
      put "settings that stay changed" & return after tRisks
   end if
   if matchText(tAll, "\b(rev|oxt)(db|opendatabase|closedatabase|executesql|datafromquery|querydatabase|commitdatabase|rollbackdatabase|moveto[a-z]*record|queryresult|database)") then
      put "databases" & return after tRisks
   end if
   if xtbScanBuiltIn(tAll, "setregistry|deleteregistry|queryregistry|listregistry") then
      put "the registry" & return after tRisks
   end if
   if matchText(tAll, "(?m)^\s*global\b") or matchText(tAll, "\b(globals|globalnames)\b") then
      put "global variables" & return after tRisks
   end if
   if matchText(tAll, "(?m)^\s*(click|type|drag|domenu)\b") or matchText(tAll, "\bset\s+(the\s+)?screenmouseloc\b") then
      put "the mouse, the keyboard or the menus" & return after tRisks
   end if
   if matchText(tAll, "\bsnapshot\b") then
      put "pictures of the screen" & return after tRisks
   end if
   delete the last char of tRisks
   put tRisks into tScan["risks"]

   -- What it cannot see into
   put xtbScanCalls(tCode, pCode, tScan["kinds"]) into tScan["calls"]
   put xtbScanSent(tParts) into tScan["sent"]
   if tScan["stacks"] is not empty or tScan["anyStack"] then
      put "names a stack" & return after tUnseen
   end if
   if matchText(tAll, "(?m)^\s*(send|dispatch|call)\b") then
      put "sends messages" & return after tUnseen
   end if
   if tScan["calls"] is not empty then
      put "calls handlers that are not in this code (" & xtbSomeNames(tScan["calls"]) & ")" & return after tUnseen
   end if
   delete the last char of tUnseen
   put tUnseen into tScan["unseen"]
   return tScan
end xtaCodeScan

-- The user's main stacks that pCode names, their long ids one per line: by
-- the name of the stack or of a substack of it in a literal, or every one
-- of them when the code names a stack in a way its text does not settle.
-- The sandbox does not keep a run from them, so what runs code can ask
-- which of them to look after.
function xtaStacksNamed pCode
   return xtbStacksNamed(xtaCodeScan(pCode))
end xtaStacksNamed

private function xtbStacksNamed pScan
   local tNamed, tMain, tLong, tNames, tName, tIsNamed
   repeat for each line tMain in the mainStacks
      if there is not a stack tMain then
         next repeat
      end if
      put the long id of stack tMain into tLong
      if xtbIsIDEStack(tLong) or xtbIsAssistantObject(tLong) then
         next repeat
      end if
      put pScan["anyStack"] is true into tIsNamed
      if not tIsNamed then
         put tMain & return & the effective fileName of stack tMain & return & the substacks of stack tMain into tNames
         repeat for each line tName in tNames
            if tName is empty then
               next repeat
            end if
            if tName is among the lines of pScan["stacks"] or tName is among the lines of pScan["literals"] then
               put true into tIsNamed
               exit repeat
            end if
         end repeat
      end if
      if tIsNamed then
         put tLong & return after tNamed
      end if
   end repeat
   delete the last char of tNamed
   return tNamed
end xtbStacksNamed

-- True when pCode calls one of the engine's functions (pNames, a regular
-- expression's choices) in either of its two forms: name(...) or the name
private function xtbScanBuiltIn pCode, pNames
   return matchText(pCode, "\b(" & pNames & ")\s*\(") \
         or matchText(pCode, "\bthe\s+((detailed|long|short|abbreviated|abbrev|abbr|english|system|internet)\s+)?(" & pNames & ")\b")
end xtbScanBuiltIn

-- pCode as the scan reads it. An array: "code" (lower case, one statement
-- per line: comments taken out, the text of each literal blanked but for a
-- url's scheme, continued lines joined, and what follows ";", "then" and
-- "else", or another statement with nothing between them, on a line of its
-- own), "lines" (the same, with such statements left together),
-- "literals" (the text of the literals, one
-- per line, in the order of the code's quotes), "run" (the literals that
-- the code runs as code: those of do, the message of send, call and
-- dispatch, those beside value and merge) and "built" (true when what a
-- send or a call runs is not one plain literal).
private function xtbScanParts pCode
   local tParts, tLine, tLineNo, tLastCloser, tTriple, tState, tText, tLiterals, tOut, tJoined, tPending
   local tLits, tSeen, tStatement, tBare, tCount, tIndex
   replace crlf with return in pCode
   replace numToChar(13) with return in pCode
   replace tab with space in pCode
   put quote & quote & quote into tTriple
   -- OXT-Beyond: three quotes at a line's end open a text of many lines
   -- when a later line starts with three quotes
   put 0 into tLastCloser
   if pCode contains tTriple then
      put 0 into tLineNo
      repeat for each line tLine in pCode
         add 1 to tLineNo
         if matchText(tLine, "^ *" & tTriple) then
            put tLineNo into tLastCloser
         end if
      end repeat
   end if
   put 0 into tLineNo
   repeat for each line tLine in pCode
      add 1 to tLineNo
      put xtbScanLine(tLine, tState, tText, tLiterals, (tLineNo < tLastCloser)) & return after tOut
   end repeat
   put toLower(tOut) into tOut

   repeat for each line tLine in tOut
      put word 1 to -1 of tLine into tLine
      if the last char of tLine is "\" then
         delete the last char of tLine
         put tLine & space after tPending
         next repeat
      end if
      put tPending & tLine & return after tJoined
      put empty into tPending
   end repeat
   if tPending is not empty then
      put tPending & return after tJoined
   end if
   replace ";" with return in tJoined
   put replaceText(tJoined, "\bthen\b", "then" & return) into tJoined
   put replaceText(tJoined, "\belse\b", return & "else" & return) into tJoined
   delete the last char of tJoined
   put tJoined into tParts["lines"]
   put xtbScanSplit(tJoined) into tJoined
   put tJoined into tParts["code"]
   put tLiterals into tParts["literals"]
   delete the last char of tParts["literals"]

   -- The literals that are run as code: each literal left two quotes in
   -- the code, so counting quotes says which literals a statement has
   put tLiterals into tLits
   split tLits by return
   put 0 into tSeen
   put false into tParts["built"]
   repeat for each line tStatement in tJoined
      put tStatement into tBare
      replace quote with empty in tBare
      put (the number of chars of tStatement - the number of chars of tBare) div 2 into tCount
      if matchText(tStatement, "^\s*(do|debugdo)\b") or matchText(tStatement, "\b(value|merge)\s*\(") \
            or matchText(tStatement, "\bthe\s+(value|merge)\b") then
         repeat with tIndex = tSeen + 1 to tSeen + tCount
            put tLits[tIndex] & return after tParts["run"]
         end repeat
      else if matchText(tStatement, "^\s*(send|call|dispatch)\b") then
         if matchText(tStatement, "^\s*(send|call|dispatch)\s+(command\s+|function\s+)?\x22[^\x22]*\x22\s*(to\b|of\b|in\b|with\b|$)") then
            put tLits[tSeen + 1] & return after tParts["run"]
         else if not matchText(tStatement, "^\s*dispatch\b") then
            -- (dispatch calls a handler by its name; send and call run
            -- what they are given when no handler has that name)
            put true into tParts["built"]
         end if
      end if
      add tCount to tSeen
   end repeat
   return tParts
end xtbScanParts

-- What each word of the language is to the scan: "starts" when a statement
-- can begin with it, "known" otherwise; and the words of
-- kScanBeforeOperand. Worked out once.
local sScanWords, sScanBefore

-- pCode (as xtbScanParts has it, in lower case) with each statement on a
-- line of its own: the engine takes a second one on a line with nothing
-- between them (put 1 into x doThis), and looking at a line's first word
-- alone did not see it
private function xtbScanSplit pCode
   local tWord, tLine, tOut
   if sScanWords is not an array then
      repeat for each line tWord in (the functionNames & return & the propertyNames & return & the constantNames)
         put "known" into sScanWords[toLower(tWord)]
      end repeat
      repeat for each item tWord in (kScanStructure & comma & kScanWords & comma & kScanKnown)
         put "known" into sScanWords[tWord]
      end repeat
      repeat for each line tWord in (the commandNames & return & "global")
         if tWord is "global" or tWord is not among the items of kScanStructure then
            put "starts" into sScanWords[toLower(tWord)]
         end if
      end repeat
      repeat for each item tWord in kScanBeforeOperand
         put true into sScanBefore[tWord]
      end repeat
   end if
   repeat for each line tLine in pCode
      put xtbScanSplitLine(tLine) & return after tOut
   end repeat
   delete the last char of tOut
   return tOut
end xtbScanSplit

-- One line of xtbScanSplit's: a new line goes before each word that a
-- statement can begin with (a command of the engine's, or a name that is
-- no word of the language) where the word before it ends an operand
private function xtbScanSplitLine pLine
   local tRest, tOut, tFrom, tTo, tToken, tSpace, tIsFirst, tEnds, tPrevious
   if word 1 of pLine is among the items of "on,command,function,private,getprop,setprop,before,after" \
         or (word 1 of pLine is "end" and word 2 of pLine is not among the items of "if,repeat,switch,try") then
      -- (the first or the last line of a handler)
      return pLine
   end if
   put pLine into tRest
   put true into tIsFirst
   put false into tEnds
   repeat while matchChunk(tRest, "(\x22[^\x22]*\x22|0x[0-9a-f]+|[0-9]+\.?[0-9]*(?:e[-+]?[0-9]+)?|[$a-z_\x{80}-\x{ffff}][a-z0-9_.\x{80}-\x{ffff}]*|[^\s])", tFrom, tTo)
      put char tFrom to tTo of tRest into tToken
      put char 1 to tFrom - 1 of tRest into tSpace
      delete char 1 to tTo of tRest
      if matchText(tToken, "^[$a-z_\x{80}-\x{ffff}]") then
         if tEnds and sScanWords[tToken] is not "known" then
            put return into tSpace
            put true into tIsFirst
            put empty into tPrevious
         end if
         if tIsFirst then
            -- What comes after a command is its first operand, but after
            -- one that has none
            if sScanWords[tToken] is "known" then
               put (sScanBefore[tToken] is not true and tToken is not among the items of "exit,pass,throw,return,repeat,local,constant,variable") into tEnds
            else
               put (tToken is among the items of "undo,redo,paste,breakpoint,break,quit,revert,compact") into tEnds
            end if
         else if tPrevious is "the" or (tPrevious is among the items of "end,exit,next" and tToken is among the items of "if,repeat,switch,try") \
               or tPrevious is among the items of "this,next,prev,previous,first,second,third,fourth,fifth,sixth,seventh,eighth,ninth,tenth,last,middle,mid,any,recent,pop" then
            put true into tEnds
         else
            put (sScanBefore[tToken] is not true) into tEnds
         end if
      else
         put (char 1 of tToken is a number or char 1 of tToken is in (quote & ")]}")) into tEnds
      end if
      put false into tIsFirst
      put tToken into tPrevious
      put tSpace & tToken after tOut
   end repeat
   return tOut & tRest
end xtbScanSplitLine

-- One line as the scan reads it: its comments taken out, and each literal
-- left as two quotes (with a url's scheme between them, which says
-- whether the url is a file or an address). xState carries a block comment
-- ("comment") or a text of many lines ("text", gathered in xText) over to
-- the next line; the text of each literal is added to xLiterals.
private function xtbScanLine pLine, @xState, @xText, @xLiterals, pMayOpenText
   local tOut, tRest, tTriple, tFirst, tKind, tMark, tAt, tEnd, tLiteral
   put quote & quote & quote into tTriple
   put pLine into tRest
   if xState is "text" then
      if not matchText(tRest, "^ *" & tTriple) then
         -- (a line of the text: the statement that opened it goes on)
         put tRest & space after xText
         return "\"
      end if
      put xText & return after xLiterals
      put empty into xText
      put empty into xState
      delete char 1 to offset(tTriple, tRest) + 2 of tRest
   end if
   repeat forever
      if xState is "comment" then
         put offset("*/", tRest) into tEnd
         if tEnd is 0 then
            return tOut
         end if
         delete char 1 to tEnd + 1 of tRest
         put empty into xState
         put space after tOut
      end if
      -- What comes first: a literal, a comment to the line's end, or the
      -- start of a block comment
      put 0 into tFirst
      repeat for each item tMark in (quote & ",--,#,//,/*")
         put offset(tMark, tRest) into tAt
         if tAt > 0 and (tFirst is 0 or tAt < tFirst) then
            put tAt into tFirst
            put tMark into tKind
         end if
      end repeat
      if tFirst is 0 then
         return tOut & tRest
      end if
      put char 1 to tFirst - 1 of tRest after tOut
      delete char 1 to tFirst - 1 of tRest
      if tKind is quote then
         if pMayOpenText and tRest begins with tTriple and matchText(char 4 to -1 of tRest, "^ *$") then
            put "text" into xState
            put empty into xText
            return tOut & quote & quote & " \"
         end if
         delete char 1 of tRest
         put offset(quote, tRest) into tEnd
         if tEnd is 0 then
            put tRest into tLiteral
            put empty into tRest
         else
            put char 1 to tEnd - 1 of tRest into tLiteral
            delete char 1 to tEnd of tRest
         end if
         put tLiteral & return after xLiterals
         put quote & xtbScanScheme(tLiteral) & quote after tOut
      else if tKind is "/*" then
         delete char 1 to 2 of tRest
         put "comment" into xState
      else
         return tOut
      end if
   end repeat
end xtbScanLine

-- The scheme that a literal begins with, when it is one of a url's
private function xtbScanScheme pLiteral
   local tScheme
   if matchText(pLiteral, "(?i)^\s*(file|binfile|resfile|https?|ftp):", tScheme) then
      return toLower(tScheme) & ":"
   end if
   return empty
end xtbScanScheme

-- Adds to xScan the stacks that pCode (as xtbScanParts gives it, with its
-- literals) names: "stacks" by a literal, "anyStack" otherwise. "this
-- stack" is the code's own, and so is a stack that it creates.
private command xtbScanStacks pCode, pLiterals, @xScan
   local tLits, tSeen, tStatement, tRest, tStart, tEnd, tBefore, tAfter, tBare, tDone, tName, tMade, tNames
   put pLiterals into tLits
   split tLits by return
   put 0 into tSeen
   repeat for each line tStatement in pCode
      put tStatement into tRest
      put 0 into tDone
      repeat while matchChunk(tRest, "\b(stack)\b", tStart, tEnd)
         put char 1 to tStart - 1 of tRest into tBefore
         put char tEnd + 1 to -1 of tRest into tAfter
         put tBefore into tBare
         replace quote with empty in tBare
         add (the number of chars of tBefore - the number of chars of tBare) to tDone
         delete char 1 to tEnd of tRest
         if matchText(tBefore, "\bthis\s+$") then
            next repeat
         end if
         put empty into tName
         if matchText(tAfter, "^\s*\x22") then
            put tLits[tSeen + (tDone div 2) + 1] into tName
         end if
         if matchText(tBefore, "\bcreate\s+(invisible\s+)?$") then
            if tName is not empty then
               put tName & return after tMade
            end if
         else if tName is not empty then
            put tName & return after tNames
         else
            put true into xScan["anyStack"]
         end if
      end repeat
      put tStatement into tBare
      replace quote with empty in tBare
      add (the number of chars of tStatement - the number of chars of tBare) div 2 to tSeen
   end repeat
   repeat for each line tName in tNames
      if tName is among the lines of tMade or tName is among the lines of xScan["stacks"] then
         next repeat
      end if
      if xScan["stacks"] is not empty then
         put return after xScan["stacks"]
      end if
      put tName after xScan["stacks"]
   end repeat
end xtbScanStacks

-- The handlers that pCode (as xtbScanParts gives it) calls and does not
-- define, one per line, as pSource spells them: a statement's first word
-- that is no command of the engine's, and a name before a bracket that is
-- no function of the engine's. The engine itself says which are its own
-- (the commandNames, the functionNames). xKinds says how each is called,
-- by its name in lower case: "M" as a command, "F" as a function. A
-- handler of the code's own counts for calls of its kind alone: with a
-- function of that name, the command still goes to another script.
private function xtbScanCalls pCode, pSource, @xKinds
   local tCommands, tFunctions, tWord, tOwn, tStatement, tKind, tName, tCalls, tSeen, tRest, tStart, tEnd, tFound, tSpelt
   local tLetter
   repeat for each line tWord in toLower(the commandNames)
      put true into tCommands[tWord]
   end repeat
   repeat for each item tWord in kScanStructure
      put true into tCommands[tWord]
   end repeat
   put tCommands into tFunctions
   repeat for each line tWord in toLower(the functionNames)
      put true into tFunctions[tWord]
   end repeat
   repeat for each item tWord in kScanWords
      put true into tFunctions[tWord]
   end repeat
   repeat for each line tStatement in pCode
      put word 1 of tStatement into tKind
      put word 2 of tStatement into tName
      if tKind is "private" then
         put word 2 of tStatement into tKind
         put word 3 of tStatement into tName
      end if
      if tKind is among the items of "on,command,before,after" and tName is not empty then
         put true into tOwn["M" && tName]
      else if tKind is "function" and tName is not empty then
         put true into tOwn["F" && tName]
      end if
   end repeat
   repeat for each line tStatement in pCode
      put empty into tFound
      if matchText(tStatement, "^\s*([a-z_\x{80}-\x{ffff}][a-z0-9_.\x{80}-\x{ffff}]*)", tWord) then
         if tWord is among the items of "on,command,function,getprop,setprop,before,after,private,end" then
            -- (the first or the last line of a handler names it)
            next repeat
         end if
         if tCommands[tWord] is not true then
            put "M" && tWord & return after tFound
         end if
      end if
      put tStatement into tRest
      if tFound is not empty then
         -- (the bracket after a command holds its first parameter)
         put replaceText(tRest, "^\s*[a-z_\x{80}-\x{ffff}][a-z0-9_.\x{80}-\x{ffff}]*", empty) into tRest
      end if
      repeat while matchChunk(tRest, "([a-z_\x{80}-\x{ffff}][a-z0-9_.\x{80}-\x{ffff}]*)\s*\(", tStart, tEnd)
         put char tStart to tEnd of tRest into tWord
         delete char 1 to tEnd of tRest
         if tFunctions[tWord] is not true then
            put "F" && tWord & return after tFound
         end if
      end repeat
      repeat for each line tWord in tFound
         if tOwn[tWord] is true then
            next repeat
         end if
         put word 1 of tWord into tLetter
         delete word 1 of tWord
         if tLetter is not in xKinds[tWord] then
            put tLetter after xKinds[tWord]
         end if
         if tSeen[tWord] is true then
            next repeat
         end if
         put true into tSeen[tWord]
         put tWord into tSpelt
         replace "." with "\." in tWord
         if matchText(pSource, "(?i)(?<![a-z0-9_.])(" & tWord & ")(?![a-z0-9_.])", tName) then
            put tName into tSpelt
         end if
         put tSpelt & return after tCalls
      end repeat
   end repeat
   delete the last char of tCalls
   return tCalls
end xtbScanCalls

-- What an object is written as where the text settles which stack it is
-- in: its type and its name, number or id (or a variable for one of
-- them), each part in the next, up to me, this card, this stack, a stack
-- named by a literal, or nothing more, which is the front card. A
-- variable alone is none of these: it may hold any object.
constant kSettledPart = "(button|btn|field|fld|image|img|graphic|grc|group|grp|background|bkgnd|bg|scrollbar|player|widget|control|card|cd)\s+(id\s+)?(\x22\x22|[0-9]+|[a-z_][a-z0-9_]*)"
constant kSettledEnd = "(me|this\s+(card|cd|stack)|stack\s+\x22\x22)"

-- The messages that pParts (xtbScanParts' array) sends with send, dispatch
-- or call, by number, each an array: "verb"; "name", the handler's name,
-- when the message is one literal that is a name (or, for send and call,
-- a name and numbers), and "kind", "M" or "F" (a function); "settled",
-- true when the text settles which stack it goes to; and "object", the
-- object as the code has it (empty for the one the code runs as).
private function xtbScanSent pParts
   local tLits, tSeen, tStatement, tBare, tCount, tSent, tIndex, tVerb, tForm, tRest, tName, tObject, tAt, tNumbers
   put pParts["literals"] into tLits
   split tLits by return
   put 0 into tSeen
   put 0 into tIndex
   repeat for each line tStatement in pParts["code"]
      put tStatement into tBare
      replace quote with empty in tBare
      put (the number of chars of tStatement - the number of chars of tBare) div 2 into tCount
      if matchText(tStatement, "^\s*(send|call|dispatch)\b", tVerb) then
         add 1 to tIndex
         put tVerb into tSent[tIndex]["verb"]
         put false into tSent[tIndex]["settled"]
         put empty into tForm
         put empty into tRest
         if matchText(tStatement, "^\s*(send|call|dispatch)\s+(command\s+|function\s+)?\x22\x22\s*(.*)$", tVerb, tForm, tRest) then
            put empty into tNumbers
            if matchText(tLits[tSeen + 1], "^([A-Za-z_][A-Za-z0-9_]*)(\s+-?[0-9][0-9.]*(\s*,\s*-?[0-9][0-9.]*)*)?$", tName, tNumbers) \
                  and (tNumbers is empty or tVerb is not "dispatch") then
               put tName into tSent[tIndex]["name"]
            end if
            if word 1 of tForm is "function" then
               put "F" into tSent[tIndex]["kind"]
            else
               put "M" into tSent[tIndex]["kind"]
            end if
            -- Where it goes: what is left when the verb's own words are gone
            put empty into tObject
            put word 1 to -1 of tRest into tRest
            if tVerb is "dispatch" then
               put replaceText(tRest, "(^|\s+)with\b.*$", empty) into tRest
            end if
            if tRest is empty then
               put true into tSent[tIndex]["settled"]
            else if matchText(tRest, "^(?:to|of)\s+(.*)$", tObject) and (tVerb is "call" or word 1 of tRest is "to") then
               put matchText(tObject, "^" & kSettledEnd & "$") \
                     or matchText(tObject, "^" & kSettledPart & "(\s+(of|in)\s+" & kSettledPart & ")*(\s+(of|in)\s+" & kSettledEnd & ")?$") \
                     into tSent[tIndex]["settled"]
               put tSeen + 2 into tAt
               repeat while offset(quote & quote, tObject) > 0
                  put quote & numToChar(1) & tLits[tAt] & quote into char offset(quote & quote, tObject) to offset(quote & quote, tObject) + 1 of tObject
                  add 1 to tAt
               end repeat
               replace numToChar(1) with empty in tObject
               put tObject into tSent[tIndex]["object"]
            end if
         end if
      end if
      add tCount to tSeen
   end repeat
   return tSent
end xtbScanSent

-- Words that may stand between "the" and a property's name
constant kScanAdjectives = "long,short,abbreviated,abbrev,abbr,effective,working,english,internet,system,detailed,custom"

-- The properties of pCode that a script elsewhere has a handler for, one
-- per line: the engine runs a getProp or setProp handler of a script in
-- front, one in the back, a stack in use or Home whenever a property of
-- its name is read or set, of any object, and the code says no more than
-- "the x of me". A property named by a variable (the tX of me, where tX
-- has the name) can be any of them, so then all of them count. The scripts
-- of the main stack pMain, which the run is on (empty in the sandbox), do
-- not count, and neither do the IDE's: there are no others as a rule.
private function xtbPropsElsewhere pCode, pMain
   local tHandlers, tParts, tCode, tStatement, tFrom, tTo, tName, tBefore, tAsProperty, tInAll, tNames, tFound
   put xtbPropHandlersElsewhere(pMain) into tHandlers
   if tHandlers is not an array then
      return empty
   end if
   put xtbScanParts(pCode) into tParts
   put tParts["code"] into tCode
   if tParts["run"] is not empty then
      put xtbScanParts(tParts["run"]) into tParts
      put return & tParts["code"] after tCode
   end if
   -- How often each word stands in the code, and how often as a property
   repeat for each line tStatement in tCode
      put empty into tBefore
      repeat while matchChunk(tStatement, "([a-z_\x{80}-\x{ffff}][a-z0-9_.\x{80}-\x{ffff}]*)", tFrom, tTo)
         put char tFrom to tTo of tStatement into tName
         delete char 1 to tTo of tStatement
         add 1 to tInAll[tName]
         if tBefore is "the" or tBefore is "set" then
            add 1 to tAsProperty[tName]
         end if
         put tName into tBefore
      end repeat
   end repeat
   put the propertyNames & return & the functionNames into tNames
   repeat for each key tName in tAsProperty
      -- (it is a variable that no other word of the code need name)
      if (tAsProperty[tName] < tInAll[tName] or tName is "it") and tName is not among the lines of tNames \
            and tName is not among the items of kScanAdjectives and tName is not "the" then
         combine tHandlers by return
         sort lines of tHandlers
         return tHandlers
      end if
   end repeat
   repeat for each key tName in tHandlers
      if tInAll[tName] > 0 then
         put tHandlers[tName] & return after tFound
      end if
   end repeat
   sort lines of tFound
   return tFound
end xtbPropsElsewhere

-- The getProp and setProp handlers that xtbPropsElsewhere looks for: an
-- array, by their names in lower case, of their names as they are written;
-- empty when there are none
private function xtbPropHandlersElsewhere pMain
   local tScripts, tScript, tStack, tCount, tLine, tNames
   put the frontScripts & return & the backScripts into tScripts
   repeat for each line tScript in the stacksInUse
      put return & "stack" && quote & tScript & quote after tScripts
   end repeat
   if there is a stack "Home" then
      put return & "stack" && quote & "Home" & quote after tScripts
   end if
   repeat for each line tScript in tScripts
      if tScript is empty or tScript contains kGuardStack or there is not a tScript then
         next repeat
      end if
      put xtbMainStackOf(tScript) into tStack
      if tStack is pMain or xtbIsIDEStack(tStack) or xtbIsAssistantObject(tStack) then
         next repeat
      end if
      put the long id of tScript into tScript
      repeat with tCount = 1 to 32
         repeat for each line tLine in xtbHandlersOf(tScript)
            if word 1 of tLine is "G" or word 1 of tLine is "S" then
               put word 2 of tLine into tNames[toLower(word 2 of tLine)]
            end if
         end repeat
         put xtaBehaviorOf(tScript) into tScript
         if tScript is empty then
            exit repeat
         end if
      end repeat
   end repeat
   return tNames
end xtbPropHandlersElsewhere

--------------------------------------------------------------------------------
-- The debugger
--
-- While a script is paused in the debugger, the engine runs the IDE's
-- windows (and the assistant's) inside the pause, so the handlers here run
-- after the paused ones in the executionContexts (oldest first). The
-- user's are the last run of handlers that are not the IDE's or the
-- assistant's: what started them may be the IDE's (the Message Box sends
-- what is typed into it). The debugContext names one by its line there,
-- and debugDo evaluates in it.

-- What is paused: an array with "paused" (false when no script of the
-- user's is), "stack" (the long id of the main stack of the innermost
-- paused handler), "object", "handler" and "line" (where it is), "summary"
-- (for the user) and "text" (for the model: the handlers, innermost first,
-- the variables of the innermost few, and the script around the line).
function xtaDebugState
   local tState, tContexts, tIndex, tContext, tInner, tUser, tCount, tText, tShown, tScript, tObject, tExcerpt
   put false into tState["paused"]
   put the executionContexts into tContexts
   -- From the newest: past the assistant's handlers and the IDE's, then
   -- the user's, innermost first, up to the first that is not theirs
   put the number of lines of tContexts into tIndex
   repeat while tIndex > 0
      put xtbParseContext(line tIndex of tContexts) into tContext
      if tContext["object"] is not empty and not xtbIsIDEObject(tContext["object"]) then
         exit repeat
      end if
      subtract 1 from tIndex
   end repeat
   put 0 into tCount
   repeat while tIndex > 0
      put xtbParseContext(line tIndex of tContexts) into tContext
      if tContext["object"] is empty or xtbIsIDEObject(tContext["object"]) then
         exit repeat
      end if
      add 1 to tCount
      put tIndex into tContext["number"]
      put tContext into tInner[tCount]
      subtract 1 from tIndex
   end repeat
   -- Oldest first, as the rest reads them
   repeat with tIndex = 1 to tCount
      put tInner[tCount - tIndex + 1] into tUser[tIndex]
   end repeat
   if tCount is 0 or the traceStack is empty then
      put "The debugger is not paused in a script of the user's." into tState["text"]
      put "Looked at the debugger: it is not paused" into tState["summary"]
      return tState
   end if
   put true into tState["paused"]
   put tUser[tCount] into tContext
   put xtbMainStackOf(xtbStackOf(tContext["object"])) into tState["stack"]
   put tContext["object"] into tState["object"]
   put tContext["handler"] into tState["handler"]
   put tContext["line"] into tState["line"]
   put "The debugger is paused at line" && tContext["line"] && "of the handler" && tContext["handler"] && "in" && xtbScriptOwnerLabel(tContext) & "." & return into tText
   if tCount > 1 then
      put "The handlers that led there, innermost first:" & return after tText
      repeat with tIndex = tCount down to 1
         put "-" && tUser[tIndex]["handler"] & ", line" && tUser[tIndex]["line"] & "," && xtbScriptOwnerLabel(tUser[tIndex]) & return after tText
      end repeat
   end if
   put 0 into tShown
   repeat with tIndex = tCount down to 1
      if tShown >= kMaxDebugContexts then
         exit repeat
      end if
      add 1 to tShown
      put xtbDebugVariables(tUser[tIndex]) after tText
   end repeat
   put xtbScriptOwner(tContext) into tObject
   if tContext["handler"] is not "message" and not xtbIsProtected(xtbStackOf(tObject)) then
      put the script of tObject into tScript
      put xtaScriptExcerpt(tScript, tContext["line"]) into tExcerpt
      if tExcerpt is not empty then
         put "The script of" && xtbLabel(tObject) & ", around line" && tContext["line"] & ":" & return & tExcerpt & return after tText
      end if
   end if
   delete the last char of tText
   put tText into tState["text"]
   put "Read the debugger: paused in" && tContext["handler"] & ", line" && tContext["line"] & "," && xtbLabel(tContext["object"]) into tState["summary"]
   return tState
end xtaDebugState

-- One line of the executionContexts: "object" (a long id, which may have
-- commas in it), "handler", "line", and "behavior" (the behavior whose
-- script the handler is in, if any): the line number is the first item
-- that is a whole number, as the IDE's debugger reads it
private function xtbParseContext pLine
   local tContext, tIndex, tItem
   put 0 into tIndex
   repeat for each item tItem in pLine
      add 1 to tIndex
      if tIndex > 2 and tItem is an integer then
         put item 1 to tIndex - 2 of pLine into tContext["object"]
         put item tIndex - 1 of pLine into tContext["handler"]
         put tItem into tContext["line"]
         put item tIndex + 1 to -1 of pLine into tContext["behavior"]
         exit repeat
      end if
   end repeat
   return tContext
end xtbParseContext

-- The object whose script a context's handler is in: its behavior's, or
-- its own
private function xtbScriptOwner pContext
   if pContext["behavior"] is not empty then
      if there is a pContext["behavior"] then
         return the long id of pContext["behavior"]
      end if
   end if
   if there is a pContext["object"] then
      return the long id of pContext["object"]
   end if
   return pContext["object"]
end xtbScriptOwner

private function xtbScriptOwnerLabel pContext
   -- "send script" (the Message Box) runs its code as a handler named
   -- message, whose lines are those of the code sent
   if pContext["handler"] is "message" then
      return "code sent to" && xtbLabel(pContext["object"]) && "(as the Message Box sends it)"
   end if
   if pContext["behavior"] is not empty then
      return "the behavior" && xtbLabel(pContext["behavior"]) && "of" && xtbLabel(pContext["object"])
   end if
   return "the script of" && xtbLabel(pContext["object"])
end xtbScriptOwnerLabel

-- The variables of one paused handler, read in its context: its
-- parameters, its locals and its script's locals, each with its value
-- (an array as its keys and their values)
private function xtbDebugVariables pContext
   local tText, tNames, tKinds, tKindIndex, tName, tValue, tIsArray, tKeys, tKey, tCount, tError, tLine
   if xtbIsProtected(xtbStackOf(pContext["object"])) then
      return "(The variables of" && pContext["handler"] && "are not read: its stack is password-protected.)" & return
   end if
   put "Variables of" && pContext["handler"] && "(line" && pContext["line"] & "):" & return into tText
   -- Set back to empty after, as the IDE's debugger does after each use
   -- (revdebuggerlibrary): it keeps the context the user picked in its
   -- own variables, and the engine's form of a context ("object,handler,
   -- line") cannot be set back as it reads
   try
      set the debugContext to pContext["number"]
      debugDo "return the variableNames"
      put the result into tNames
   catch tError
      set the debugContext to empty
      return tText & "  (they could not be read)" & return
   end try
   put "parameter,local,script local" into tKinds
   put 0 into tCount
   repeat with tKindIndex = 1 to 3
      put line tKindIndex of tNames into tLine
      repeat for each item tName in tLine
         put word 1 to -1 of tName into tName
         if tName is empty then
            next repeat
         end if
         -- it, when it holds nothing, says nothing
         if tName is "it" then
            try
               debugDo "return it is empty"
               if the result is true then
                  next repeat
               end if
            catch tError
            end try
         end if
         add 1 to tCount
         if tCount > kMaxVariables then
            exit repeat
         end if
         try
            debugDo "return" && tName && "is an array"
            put (the result is true) into tIsArray
            if tIsArray then
               debugDo "return the keys of" && tName
               put the result into tKeys
               sort lines of tKeys
               put "  " & tName && "(" & item tKindIndex of tKinds & ") = an array of" && the number of lines of tKeys && "keys:" after tText
               put 0 into tValue
               repeat for each line tKey in tKeys
                  add 1 to tValue
                  if tValue > kMaxKeys then
                     put " ..." after tText
                     exit repeat
                  end if
                  if tKey contains quote then
                     put space & "[" & tKey & "]" after tText
                     next repeat
                  end if
                  debugDo "return" && tName & "[" & quote & tKey & quote & "]"
                  put space & "[" & tKey & "]=" & xtbShortValue(the result) after tText
               end repeat
               put return after tText
            else
               debugDo "return" && tName
               put "  " & tName && "(" & item tKindIndex of tKinds & ") =" && xtbShortValue(the result) & return after tText
            end if
         catch tError
            put "  " & tName && "(" & item tKindIndex of tKinds & "): could not be read" & return after tText
         end try
      end repeat
   end repeat
   set the debugContext to empty
   if tCount is 0 then
      put "  (none)" & return after tText
   else if tCount > kMaxVariables then
      put "  (and more, left out)" & return after tText
   end if
   return tText
end xtbDebugVariables

-- A value as the model reads it: quoted, on one line, cut
private function xtbShortValue pValue
   if pValue is an array then
      return "(an array)"
   end if
   replace return with "\n" in pValue
   if the number of chars of pValue > kMaxValueChars then
      put char 1 to kMaxValueChars of pValue & "... (" & the number of chars of pValue && "characters)" into pValue
   end if
   return quote & pValue & quote
end xtbShortValue

--------------------------------------------------------------------------------
-- Telling the IDE
--
-- The IDE learns of a new, renamed or deleted object from the engine's
-- messages (newButton, nameChanged, deleteCard...), which a locked change
-- does not send, so it is told as its own handlers of them tell it:
-- ideNewControl and the others, and the stack marked as edited, so that
-- closing it asks to save. Outside the IDE there is nobody to tell.

private command xtbTellIDEOfSteps pSteps, pUndone
   local tIndex, tStep, tObject, tStacks
   put false into tStacks
   repeat with tIndex = 1 to the number of elements of pSteps
      put pSteps[tIndex] into tStep
      put tStep["object"] into tObject
      switch tStep["op"]
         case "createdStack"
            put true into tStacks
            if pUndone then
               xtbTellIDE "ideDestroyStack", tObject
            else
               xtbTellIDE "ideNewStack", tObject
            end if
            break
         case "created"
            if word 1 of tObject is "card" then
               if pUndone then
                  xtbTellIDE "ideCardDeleted", tObject
               else
                  xtbTellIDE "ideNewCard", tObject
               end if
            else if pUndone then
               xtbTellIDE "ideControlDeleted", tObject
            else
               xtbTellIDE "ideNewControl", tObject
            end if
            break
         case "changed"
            if tStep["renamed"] is not an array then
               break
            end if
            if pUndone then
               xtbTellIDEOfName tObject, tStep["renamed"]["now"], tStep["renamed"]["was"]
            else
               xtbTellIDEOfName tObject, tStep["renamed"]["was"], tStep["renamed"]["now"]
            end if
            break
         case "deleted"
            if word 1 of tObject is "card" then
               if pUndone then
                  xtbTellIDE "ideNewCard", tObject
               else
                  xtbTellIDE "ideCardDeleted", tObject
               end if
            else if pUndone then
               xtbTellIDE "ideNewControl", tObject
            else
               xtbTellIDE "ideControlDeleted", tObject
            end if
            break
      end switch
   end repeat
   if tStacks then
      -- (the Message Box and the menus follow the stack in front)
      xtbTellIDE "ideActiveStacksChanged"
   end if
end xtbTellIDEOfSteps

private command xtbTellIDE pMessage, pTarget
   local tError
   try
      ideMessageSend pMessage, pTarget
   catch tError
   end try
end xtbTellIDE

-- pObject's name went from pOld to pNew: names as nameChanged gives them,
-- without the kind, and empty for none
private command xtbTellIDEOfName pObject, pOld, pNew
   local tParams, tError
   put pOld into tParams[1]
   put pNew into tParams[2]
   put pObject into tParams[3]
   try
      ideMessageSendWithParameters "ideNameChanged", pObject, tParams
   catch tError
   end try
end xtbTellIDEOfName

-- The main stack pMain was put back whole, from the copy saved before a
-- run: what it had is gone from memory, and its copy is new there. The
-- Project Browser went on listing what the run had made and named.
private command xtbTellIDEOfStackBack pMain
   local tStack
   if xtbStackNamedInMemory(pMain, false) is empty then
      exit xtbTellIDEOfStackBack
   end if
   put the long id of stack pMain into tStack
   xtbTellIDE "ideDestroyStack", tStack
   xtbTellIDE "ideNewStack", tStack
end xtbTellIDEOfStackBack

-- Notes in each step of xEntry that changed an object whether the batch
-- renamed it: "renamed", its name before ("was") and after ("now"). Its
-- names do not say so: they are those of the first change to it.
private command xtbNoteRenames @xEntry
   local tIndex, tStep, tObject, tNow, tRenamed
   set the caseSensitive to true
   repeat with tIndex = 1 to the number of elements of xEntry["steps"]
      put xEntry["steps"][tIndex] into tStep
      if tStep["op"] is not "changed" or word 1 of tStep["object"] is "stack" then
         next repeat
      end if
      put xtbFind(tStep["object"]) into tObject
      if tObject is empty then
         next repeat
      end if
      put xtbGivenName(tObject) into tNow
      if tNow is not tStep["snapshot"]["given"] then
         put empty into tRenamed
         put tStep["snapshot"]["given"] into tRenamed["was"]
         put tNow into tRenamed["now"]
         put tRenamed into xEntry["steps"][tIndex]["renamed"]
      end if
   end repeat
end xtbNoteRenames

-- The name pObject was given, or empty for one that has none, whose name
-- the engine makes of its id (button id 1003)
private function xtbGivenName pObject
   local tName
   put the name of pObject into tName
   if char 1 of word 2 of tName is not quote then
      return empty
   end if
   return char (offset(quote, tName) + 1) to -2 of tName
end xtbGivenName

-- Tells the IDE that something in pStack, or in a stack it belongs to, was
-- changed: closing it asks to save, and the Script Editor shows the scripts
-- as they are now
private command xtbMarkEdited pStack
   local tError
   try
      revIDESetEdited the short name of xtbMainStackOf(pStack)
   catch tError
   end try
   xtbScriptEditorsFollow pStack
end xtbMarkEdited

-- The windows of the Script Editor show the scripts they hold of the main
-- stack of pStack, and of its substacks, as they are now. They went on
-- showing the old ones, and asked what to do when they next came to the
-- front. Where the user has typed something that is not applied, the editor
-- keeps that and asks then, as before; so does an editor that does not know
-- this message (another IDE's).
private command xtbScriptEditorsFollow pStack
   local tMain, tEditors, tEditor, tObjects, tObject, tError
   try
      put xtbMainStackOf(pStack) into tMain
      put revListScriptEditors() into tEditors
      repeat for each line tEditor in tEditors
         send "listTabs" to group "Script Tabs" of stack tEditor
         put the result into tObjects
         repeat for each line tObject in tObjects
            if xtaIsPlainId(tObject) and there is a tObject then
               if xtbMainStackOf(xtbStackOf(tObject)) is tMain then
                  dispatch "revSEReloadTargetObject" to stack tEditor with tObject
               end if
            end if
         end repeat
      end repeat
   catch tError
   end try
end xtbScriptEditorsFollow

--------------------------------------------------------------------------------
-- Objects

-- An object for the user and the model: button "OK" (id 1004), card id
-- 1002, stack "Notes"
private function xtbLabel pObject
   local tName, tType
   if pObject is empty or there is not a pObject then
      return pObject
   end if
   put the name of pObject into tName
   put word 1 of tName into tType
   if tType is "stack" then
      return "stack" && quote & the short name of pObject & quote
   end if
   if char 1 of word 2 of tName is quote then
      return tType && quote & the short name of pObject & quote && "(id" && the id of pObject & ")"
   end if
   return tName
end xtbLabel

-- The long id of the stack an object is in (its own for a stack): the end
-- of its long id
private function xtbStackOf pObject
   local tAt
   put the long id of pObject into pObject
   if word 1 of pObject is "stack" then
      return pObject
   end if
   put offset(" of stack ", pObject) into tAt
   return char tAt + 4 to -1 of pObject
end xtbStackOf

-- The long id of a stack's main stack
private function xtbMainStackOf pStack
   put xtbStackOf(pStack) into pStack
   if the owner of pStack is empty then
      return the long id of pStack
   end if
   return the long id of the owner of pStack
end xtbMainStackOf

-- The long id of the card a control is on (as its long id says), or of a
-- card. Of a stack that has just come from its file, the engine gives the
-- long id of a control without a card, until something was asked of its
-- card: the card is looked for then.
private function xtbCardOf pObject
   local tAt, tId, tStack, tCard
   put the long id of pObject into pObject
   if word 1 of pObject is "card" then
      return pObject
   end if
   put offset(" card id ", pObject) into tAt
   put char tAt + 1 to -1 of pObject into tId
   put word 3 of tId into tId
   put xtbStackOf(pObject) into tStack
   if tAt is 0 then
      put xtbCardWith(word 3 of pObject, tStack) into tCard
      if tCard is not empty then
         return tCard
      end if
   end if
   return the long id of card id tId of tStack
end xtbCardOf

-- The long id of the first card of pStack that the control with the id pId
-- is on, or empty when it is on none (in a group that no card has)
private function xtbCardWith pId, pStack
   local tCardId
   repeat for each line tCardId in the cardIds of pStack
      if there is a control id pId of card id tCardId of pStack then
         return the long id of card id tCardId of pStack
      end if
   end repeat
   return empty
end xtbCardWith

-- The long id of a stack's current card
private function xtbCurrentCard pStack
   return the long id of this card of pStack
end xtbCurrentCard

-- A stack's name as "set the defaultStack" takes it: a main stack's short
-- name, a substack's long id
private function xtbStackName pStack
   if the owner of pStack is empty then
      return the short name of pStack
   end if
   return the long id of pStack
end xtbStackName

private function xtbIsOpen pStack
   return the short name of xtbStackOf(pStack) is among the lines of the openStacks
end xtbIsOpen

-- True for one of the IDE's stacks (as the plugin's xtaIsIDEStack, and
-- revIDEStackNameIsIDEStack), or a substack of one
private function xtbIsIDEStack pStack
   return xtaBuildIsIDEStack(pStack)
end xtbIsIDEStack

-- The end of the sentence that a stack, or a file, is one of the IDE's.
-- When only its folder makes it one (pFolder; empty when something else
-- does), it may be a stack of the user's own that was saved there: the
-- sentence then says which folder it is, and what to do. pWhat is what is
-- in the folder ("its file", or "it" for a file).
private function xtbWhyIDEs pWhat, pFolder
   if pFolder is empty then
      return "; the assistant changes only the user's stacks."
   end if
   return ", because" && pWhat && "is in one of the IDE's own folders (" & pFolder & "); the assistant changes only the user's stacks. " & \
         "A stack saved outside the IDE's folders can be worked on."
end xtbWhyIDEs

-- The folder of the IDE's that alone makes the stack pStack one of the
-- IDE's (xtaBuildIsIDEStack): its file is there, and nothing else about
-- it or its main stack does (its name, the IDE's mark, a library the IDE
-- loaded). Else empty.
private function xtbIDEFolderAlone pStack
   if xtbIsIDEStackItself(pStack, true) then
      return empty
   end if
   if the owner of pStack is not empty then
      if xtbIsIDEStackItself(the long id of the owner of pStack, true) then
         return empty
      end if
   end if
   return xtbFolderAround(the effective filename of pStack, xtbIDEFolders())
end xtbIDEFolderAlone

-- The same for the file pFile, of which only the name is known: empty for
-- one that is named as the IDE names its own
private function xtbIDEFolderOfFile pFile
   local tName
   set the itemDelimiter to slash
   put the last item of pFile into tName
   if tName begins with "rev" or tName begins with "com.livecode." or tName begins with "org.openxtalk." then
      return empty
   end if
   return xtbFolderAround(pFile, xtbIDEFolders())
end xtbIDEFolderOfFile

-- The IDE's own folders, one per line (xtbIDEFolders); the folders where
-- the IDE keeps stacks of its own beside what may be the user's, so that
-- only a stack named "rev..." there is the IDE's; true once both have been
-- worked out; and true when they came from the IDE itself (or from the
-- tests), so that a file outside them all is known not to be the IDE's
local sIDEFolders, sIDERevFolders, sIDEFoldersSet, sIDEFoldersSure

-- The one rule of which stacks are the IDE's own, and so not the user's to
-- read, change, run, save or close: the assistant's (xtaIsIDEStack in its
-- plugin), this library's and the bridge's (mcbIsIDEStack) all answer
-- through it. True for pStack, a stack, when it or its main stack:
--  - is named as the IDE names its own: Message Box, Answer Dialog, Ask
--    Dialog, Home, or a name that begins with com.livecode. or
--    org.openxtalk.;
--  - has its file in one of the IDE's own folders (xtbIDEFolders): until
--    this looked there, the IDE's stacks on no list of names (its
--    autocomplete library, the Tools palette's pop-up, the Card
--    Navigator...) passed for the user's;
--  - has a name that begins with "rev", unless its file is outside every
--    folder of the IDE's: that one is the user's own (a "Revenue Tracker"
--    saved among their documents). The IDE marks every stack named so as
--    its own when it opens (_ideoverride, in revfrontscriptlibrary's
--    preOpenStack), so for these names the mark says nothing and the file
--    decides. One with no file, or kept with the IDE's preferences, or
--    that the IDE loaded as a library, or while the IDE's folders are not
--    known, is the IDE's as before;
--  - is marked as the IDE's (_ideoverride), is the IDE's by its own rule
--    (revIDEStackNameIsIDEStack: the libraries it loaded, its windows
--    whose names do not begin with "rev"), or is a launcher that a
--    plugin's package wrote (xtbIsPluginLauncher).
--
-- True, too, for a stack whose long id does not read back (the core's
-- xtaIsPlainId): asking anything of it by that id could run what its name
-- holds. What goes through the stacks in memory passes it over so, and
-- what is asked for one by name says why it is not used (xtbOddName).
function xtaBuildIsIDEStack pStack
   if not xtaIsPlainId(pStack) then
      return true
   end if
   if xtbIsIDEStackItself(pStack) then
      return true
   end if
   if the owner of pStack is not empty then
      return xtbIsIDEStackItself(the long id of the owner of pStack)
   end if
   return false
end xtaBuildIsIDEStack

-- The rule for one stack, without its main stack's; with pNotByFolder
-- true, without the IDE's own folders too: whether anything but the folder
-- of its file makes the stack the IDE's
private function xtbIsIDEStackItself pStack, pNotByFolder
   local tName, tFile, tAnswer, tError
   put the short name of pStack into tName
   if tName begins with "com.livecode." or tName begins with "org.openxtalk." then
      return true
   end if
   if tName is among the items of "Message Box,Answer Dialog,Ask Dialog,Home" then
      return true
   end if
   -- (a substack's is its main stack's file)
   put the effective filename of pStack into tFile
   if xtaBuildIsIDEFile(tFile) then
      if pNotByFolder is not true then
         return true
      end if
      -- (named as the IDE names its own, and among them)
      if tName begins with "rev" then
         return true
      end if
   end if
   if tName begins with "rev" then
      if tFile is empty or sIDEFoldersSure is not true or xtbIsInFolders(tFile, sIDERevFolders) then
         return true
      end if
      return xtbIsIDELibrary(tName)
   end if
   if the _ideoverride of pStack is true then
      return true
   end if
   if the owner of pStack is not empty then
      return false
   end if
   if xtbIsPluginLauncher(pStack) then
      return true
   end if
   -- The IDE's own rule, where there is an IDE to ask (not in LiveCode
   -- Community's older IDEs, nor in the tests' engine)
   put false into tAnswer
   try
      put revIDEStackNameIsIDEStack(tName) into tAnswer
   catch tError
      put false into tAnswer
   end try
   return tAnswer is true
end xtbIsIDEStackItself

-- True when pFile, a file's full path, is in one of the IDE's own folders,
-- by whatever path it is named: as it is given, or as it really is.
-- Names of files differ by case on Linux, and not on Windows or macOS.
function xtaBuildIsIDEFile pFile
   if pFile is empty then
      return false
   end if
   return xtbIsInFolders(pFile, xtbIDEFolders())
end xtaBuildIsIDEFile

private function xtbIsInFolders pFile, pFolders
   return xtbFolderAround(pFile, pFolders) is not empty
end xtbIsInFolders

-- The one of pFolders (one per line, each as given and as it really is:
-- xtbWithRealFolders) that the file pFile is in, or empty
private function xtbFolderAround pFile, pFolders
   local tFolder
   if pFile is empty then
      return empty
   end if
   -- (a path that goes back up is read as it really is alone: a file
   -- beside the IDE's folder is not in it)
   if not (pFile contains "/../") then
      put xtbFolderHolding(pFile, pFolders) into tFolder
   end if
   -- (not a name alone, which the bridge may ask about: it is no path)
   if tFolder is empty and (pFile begins with slash or pFile begins with "~" or char 2 of pFile is ":") then
      put xtbFolderHolding(xtbRealPath(pFile), pFolders) into tFolder
   end if
   return tFolder
end xtbFolderAround

-- As xtbFolderAround, by the text of the paths
private function xtbFolderHolding pFile, pFolders
   local tFolder
   set the caseSensitive to (the platform is not "Win32" and the platform is not "MacOS")
   repeat for each line tFolder in pFolders
      if tFolder is not empty and pFile begins with (tFolder & slash) then
         return tFolder
      end if
   end repeat
   return empty
end xtbFolderHolding

-- The real path of the file pFile: whole, with every link on the way to it
-- followed. A file may be named through a linked folder, with ".." or "//"
-- in its path, on Linux as /proc/self/root/..., and is the same file.
-- longFilePath follows a link that is the file itself (and gives a whole
-- path, and on Windows the long form of a short name); the folder it is in
-- is made real by xtbRealFolder. Where the file's folder is not there, or
-- cannot be entered, the path as it came. (Not followed on Windows: the
-- engine is told a linked folder's own path there.)
private function xtbRealPath pFile
   local tFile, tFolder, tError
   try
      put the longFilePath of pFile into tFile
   catch tError
      put empty into tFile
   end try
   if tFile is empty then
      put pFile into tFile
   end if
   set the itemDelimiter to slash
   put xtbRealFolder(item 1 to -2 of tFile & slash) into tFolder
   if tFolder is empty then
      return tFile
   end if
   if not (tFolder ends with slash) then
      put slash after tFolder
   end if
   return tFolder & the last item of tFile
end xtbRealPath

-- Where the folder pFolder (a whole path) really is, or empty when it is
-- not there or cannot be entered. The system follows every link on the way
-- when a folder is made the current one, so that is done, and the current
-- folder is put back: always, and nothing is tried when it could not be
-- (it was deleted, or may not be entered any more).
private function xtbRealFolder pFolder
   local tBefore, tReal, tError
   try
      put the defaultFolder into tBefore
      xtbClearResult
      set the defaultFolder to tBefore
      if the result is not empty then
         return empty
      end if
   catch tError
      return empty
   end try
   try
      xtbClearResult
      set the defaultFolder to pFolder
      if the result is empty then
         put the defaultFolder into tReal
      end if
   catch tError
      put empty into tReal
   end try
   set the defaultFolder to tBefore
   return tReal
end xtbRealFolder

-- Leaves the result empty, as a command that returns nothing does: a
-- property that is set says in the result when it failed, and nothing when
-- it did not
private command xtbClearResult
end xtbClearResult

-- pFolders (one per line), each followed by where it really is when that
-- is another path: the IDE may itself be installed behind a link
private function xtbWithRealFolders pFolders
   local tFolder, tReal, tList
   repeat for each line tFolder in pFolders
      if tFolder is empty then
         next repeat
      end if
      put tFolder & return after tList
      put xtbFolderPath(xtbRealFolder(xtbRealPath(tFolder) & slash)) into tReal
      if tReal is not empty and not xtbIsSamePath(tReal, tFolder) then
         put tReal & return after tList
      end if
   end repeat
   return tList
end xtbWithRealFolders

-- The IDE's own folders, one per line, none with a slash at its end,
-- worked out once and kept: its Toolset, Plugins, Extensions and
-- Documentation, as the IDE gives them. Not the user's own Plugins and
-- Extensions folders, nor the IDE's Resources, whose examples are for the
-- user to open. Where the IDE cannot be asked for its Toolset (another
-- xTalk's older IDE), the folder that holds the stack Home; in the web
-- IDE, /boot, where its bundle is unpacked and no file of the user's ever
-- is. And kept apart (sIDERevFolders), the folders where only a stack
-- named "rev..." is the IDE's: that of its preferences (the stack
-- revPreferences is kept there) and, run from a clone of its source, the
-- clone's ide-support and extensions, where it loads libraries from.
private function xtbIDEFolders
   local tAsked, tFolder, tLine, tList, tRepository, tToolset, tPreferences
   if sIDEFoldersSet is true then
      return sIDEFolders
   end if
   put xtbFolderPath(xtbIDEFolderAsked("toolset")) into tToolset
   put tToolset & return into tAsked
   repeat for each item tFolder in "plugins,extensions,every extensions,documentation"
      put xtbIDEFolderAsked(tFolder) & return after tAsked
   end repeat
   if tToolset is empty and "Home" is among the lines of the mainStacks then
      put the effective filename of stack "Home" into tFolder
      set the itemDelimiter to slash
      put item 1 to -2 of tFolder & return after tAsked
   end if
   if the platform is "HTML5" then
      put "/boot" & return after tAsked
   end if
   repeat for each line tLine in tAsked
      put xtbFolderPath(tLine) into tFolder
      if tFolder is not empty and tFolder is not among the lines of tList then
         put tFolder & return after tList
      end if
   end repeat
   put xtbWithRealFolders(tList) into sIDEFolders
   put xtbFolderPath(xtbIDEFolderAsked("preferences")) into tPreferences
   put tPreferences & return into sIDERevFolders
   put xtbFolderPath(xtbIDEFolderAsked("repository")) into tRepository
   if tRepository is not empty then
      put tRepository & "/ide-support" & return & tRepository & "/extensions" & return after sIDERevFolders
   end if
   put xtbWithRealFolders(sIDERevFolders) into sIDERevFolders
   -- Sure only with both: a stack named "rev..." outside them all is then
   -- the user's, and the IDE's own revPreferences must not pass for one
   put (tToolset is not empty and tPreferences is not empty) into sIDEFoldersSure
   put true into sIDEFoldersSet
   return sIDEFolders
end xtbIDEFolders

-- One of the IDE's folders, asked of the IDE; empty where the IDE has no
-- such function (another xTalk's IDE may lack one, the tests' engine has
-- none), each asked on its own so that one missing leaves the others
private function xtbIDEFolderAsked pWhich
   local tFolder, tError
   try
      switch pWhich
         case "toolset"
            put revEnvironmentToolsetPath() into tFolder
            break
         case "plugins"
            put revEnvironmentPluginsPath() into tFolder
            break
         case "extensions"
            put revEnvironmentExtensionsPath() into tFolder
            break
         case "every extensions"
            -- (OXT-Beyond's own, run from a clone: its second line)
            put revEnvironmentExtensionsPaths() into tFolder
            break
         case "documentation"
            put revEnvironmentDocumentationPath() into tFolder
            break
         case "preferences"
            put revEnvironmentUserPreferencesPath() into tFolder
            break
         case "repository"
            if revEnvironmentIsInstalled() is false then
               put revEnvironmentRepositoryPath() into tFolder
            end if
            break
      end switch
   catch tError
      put empty into tFolder
   end try
   return tFolder
end xtbIDEFolderAsked

-- A folder's path with no slash at its end; empty for one that is no
-- folder's (nothing, or the root alone, which would make every file the
-- IDE's)
private function xtbFolderPath pPath
   put word 1 to -1 of pPath into pPath
   repeat while pPath ends with slash
      delete the last char of pPath
   end repeat
   if the number of chars of pPath < 2 then
      return empty
   end if
   return pPath
end xtbFolderPath

-- For the tests only, which have no IDE to ask: pFolders, one per line,
-- are taken for the IDE's own folders, and pRevFolders for those where
-- only a stack named "rev..." is the IDE's; with pFolders empty, both are
-- worked out again. Nothing else may call it.
command xtaBuildTestOnlyIDEFolders pFolders, pRevFolders
   local tLine, tFolder
   put empty into sIDEFolders
   put empty into sIDERevFolders
   put false into sIDEFoldersSet
   put false into sIDEFoldersSure
   if word 1 to -1 of pFolders is empty then
      exit xtaBuildTestOnlyIDEFolders
   end if
   repeat for each line tLine in pFolders
      put xtbFolderPath(tLine) into tFolder
      if tFolder is not empty then
         put tFolder & return after sIDEFolders
      end if
   end repeat
   repeat for each line tLine in pRevFolders
      put xtbFolderPath(tLine) into tFolder
      if tFolder is not empty then
         put tFolder & return after sIDERevFolders
      end if
   end repeat
   put xtbWithRealFolders(sIDEFolders) into sIDEFolders
   put xtbWithRealFolders(sIDERevFolders) into sIDERevFolders
   put true into sIDEFoldersSet
   put true into sIDEFoldersSure
end xtaBuildTestOnlyIDEFolders

-- True when the IDE loaded a stack named pName as one of its libraries
private function xtbIsIDELibrary pName
   local tLibraries, tError
   try
      put revInternal__ListLoadedLibraries() into tLibraries
   catch tError
      put empty into tLibraries
   end try
   return pName is among the lines of tLibraries
end xtbIsIDELibrary

-- True for a launcher: the small script-only stack that a plugin's
-- package writes into the user's Plugins folder, in an IDE whose menu does
-- not list the plugin itself (tools/plugins/plugin-compat.livecodescript.in,
-- whose kLauncherMark its script begins with). It is in a folder of the
-- user's and sets no mark, and is no stack of theirs.
private function xtbIsPluginLauncher pStack
   local tLine, tError
   try
      if the scriptOnly of pStack is not true then
         return false
      end if
      put line 1 of the script of pStack into tLine
   catch tError
      return false
   end try
   return tLine begins with "-- xtalk-plugin-launcher: "
end xtbIsPluginLauncher

-- True for an object of one of the assistant's own stacks (its plugin,
-- its libraries), but not the sandbox, whose script is the run's
private function xtbIsAssistantObject pObject
   return pObject contains (quote & "org.openxtalk.plugin.xtalkassistant") or pObject contains ("/org.openxtalk.plugin.xtalkassistant/")
end xtbIsAssistantObject

-- True for an object of the IDE's, the assistant's, or a library's that is
-- not the user's (a context in the debugger the user did not write)
private function xtbIsIDEObject pObject
   local tStack, tError
   try
      if there is not a pObject then
         return true
      end if
      put xtbStackOf(pObject) into tStack
      return xtbIsIDEStack(tStack)
   catch tError
      return true
   end try
end xtbIsIDEObject

-- True when the stack (or its main stack) has a password: its scripts are
-- not the assistant's to read or change
private function xtbIsProtected pStack
   local tPassword, tError
   put "protected" into tPassword
   try
      put the password of xtbMainStackOf(pStack) into tPassword
      if tPassword is empty then
         put the password of pStack into tPassword
      end if
   catch tError
   end try
   return tPassword is not empty
end xtbIsProtected

-- True while a handler of pObject's script runs (paused in the debugger,
-- or waiting): its script cannot be set then (engine error 360)
private function xtbIsRunning pObject
   local tLine, tContext
   put the long id of pObject into pObject
   repeat for each line tLine in the executionContexts
      put xtbParseContext(tLine) into tContext
      if tContext["object"] is empty then
         next repeat
      end if
      if there is a tContext["object"] then
         if the long id of tContext["object"] is pObject then
            return true
         end if
      end if
   end repeat
   return false
end xtbIsRunning

-- True while a handler runs in the script of something pObject holds (a
-- control of a card or a group, anything in a stack): the long id of what
-- an object holds ends with its own
private function xtbIsRunningIn pObject
   local tLine, tContext
   put the long id of pObject into pObject
   repeat for each line tLine in the executionContexts
      put xtbParseContext(tLine) into tContext
      if tContext["object"] is empty then
         next repeat
      end if
      if there is a tContext["object"] then
         if the long id of tContext["object"] ends with (" of" && pObject) then
            return true
         end if
      end if
   end repeat
   return false
end xtbIsRunningIn

private command xtbRestoreDefaultStack pStack
   if pStack is not empty and there is a stack pStack then
      set the defaultStack to pStack
   end if
end xtbRestoreDefaultStack

-- pText cut to pMax characters, saying so
private function xtbCut pText, pMax
   if pText is an array then
      return "(an array)"
   end if
   if the number of chars of pText <= pMax then
      return pText
   end if
   return char 1 to pMax of pText & return & "... (" & the number of chars of pText - pMax && "more characters left out)"
end xtbCut

--------------------------------------------------------------------------------
-- Turning off

-- Forgets the journal and deletes the hidden stacks and the checkpoints:
-- what was applied stays as it is, and can no longer be undone
command xtaBuildCleanup
   local tFile, tStack, tError
   put empty into sJournal
   if sWatching is true then
      put false into sWatching
      try
         dispatch "revIDEUnsubscribe" to me with "ideDestroyStack"
         dispatch "revIDEUnsubscribe" to me with "ideNameChanged"
      catch tError
      end try
   end if
   lock messages
   -- (the sandbox stays while code in it waits, and goes when that ends)
   repeat for each item tStack in (kHoldStack & comma & kStandInStack & comma & kSandboxStack)
      try
         xtbDeleteOwnStack tStack
      catch tError
      end try
   end repeat
   unlock messages
   if sCheckpointFolder is not empty and there is a folder sCheckpointFolder then
      repeat for each line tFile in files(sCheckpointFolder)
         delete file (sCheckpointFolder & "/" & tFile)
      end repeat
      delete folder sCheckpointFolder
   end if
   put empty into sCheckpointFolder
   put 0 into sCheckpointCount
   put empty into sCheckpointScriptOnly
   put empty into sCheckpointSize
   -- The next start looks for what is left again
   put empty into sSwept
end xtaBuildCleanup
