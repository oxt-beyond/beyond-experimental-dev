script "oxt_stack_compat"
-- What one engine reads in one stack file, as text, for
-- tools/ci/stack_compat.py to compare between two engines (the newest
-- release and a new build): every object with its properties, custom
-- properties, text and script, as tools/oxt/ide-stack-dump.livecodescript
-- writes it, and then whether each object's script compiles, and the
-- first error if it does not.
--
--    OXT_COMPAT_FILE=<stack file> OXT_COMPAT_OUT=<text file> \
--       OXT_COMPAT_DUMPER=<tools/oxt/ide-stack-dump.livecodescript> \
--       LiveCode-Community -ui tools/ci/stack-compat.livecodescript
--
-- With OXT_COMPAT_SAVE_IN (a folder) and OXT_COMPAT_FORMATS (stack file
-- formats, such as "5.5,7.0", or "default" for none given) the stack is
-- then saved in that folder in each of them, as <format>.livecode. The text
-- says of each whether it was, after "== save".
--
-- The stack file is only loaded into memory with messages locked: none of
-- its handlers runs, it is never opened, and nothing is saved over it. Each
-- script is compiled in a scratch button of a stack of this script's own, as
-- the IDE compile check does (tools/ci/ide-compile-check.livecodescript).
--
-- Exit code: 0 when the text was written, 2 when the stack could not be
-- read (the first line of the error is written to the output instead,
-- after "FATAL ", so that two engines that both refuse a stack agree).

local sScratch, sOut, sCompiled

on startup
   local tFile, tOut, tName, tError
   set the lockMessages to true
   put $OXT_COMPAT_FILE into tFile
   put $OXT_COMPAT_OUT into tOut
   if tFile is empty or there is not a file tFile or tOut is empty or $OXT_COMPAT_DUMPER is empty then
      write "FATAL set OXT_COMPAT_FILE, OXT_COMPAT_OUT and OXT_COMPAT_DUMPER" & return to stdout
      quit 2
   end if
   start using stack $OXT_COMPAT_DUMPER
   create invisible stack "oxtStackCompatScratch"
   set the defaultStack to "oxtStackCompatScratch"
   create button "scratch"
   put the long id of button "scratch" of stack "oxtStackCompatScratch" into sScratch
   try
      put the short name of stack tFile into tName
      put ideStackDump(tName) into sOut
      put "== compile" & return after sOut
      compileStack tName
      repeat for each line tSub in the substacks of stack tName
         compileStack the long id of stack tSub of stack tName
      end repeat
   catch tError
      put "FATAL " & line 1 of tError & return into sOut
      put textEncode(sOut, "UTF-8") into URL ("binfile:" & tOut)
      write "FATAL " & tFile & ": " & line 1 of tError & return to stdout
      quit 2
   end try
   put textEncode(sOut, "UTF-8") into URL ("binfile:" & tOut)
   if the result is not empty then
      write "FATAL could not write " & tOut & return to stdout
      quit 2
   end if
   if $OXT_COMPAT_SAVE_IN is not empty then
      saveInFormats tName, $OXT_COMPAT_SAVE_IN, $OXT_COMPAT_FORMATS, tOut
   end if
   write "COMPAT " & tFile & " -> " & tOut & return to stdout
   quit 0
end startup

-- (The stack goes by its short name: its long id has the file's path, which
-- "save as" changes.)
private command saveInFormats pName, pFolder, pFormats, pOut
   local tFile, tHow, tError
   addLine "== save", pOut
   repeat for each item tFormat in pFormats
      put pFolder & "/" & tFormat & ".livecode" into tFile
      try
         if tFormat is "default" then
            save stack pName as tFile
         else
            save stack pName as tFile with format tFormat
         end if
         put the result into tHow
         if tHow is empty then
            put "saved" into tHow
         end if
      catch tError
         put "error" && line 1 of tError into tHow
      end try
      addLine tFormat & ":" && line 1 of tHow, pOut
   end repeat
end saveInFormats

-- Adds a line to the text, in the file at once: when the engine ends in the
-- middle of a format, the text says which it was, and that the stack was read
private command addLine pLine, pOut
   open file pOut for append
   write pLine & return to file pOut
   close file pOut
end addLine

-- Every object of a stack that ideStackDump labelled, in its order: the
-- stack, each card, the controls of each card, and the groups on no card
private command compileStack pStack
   local tCard
   compileObject the long id of stack pStack
   repeat with tCardNumber = 1 to the number of cards of stack pStack
      put the long id of card tCardNumber of stack pStack into tCard
      compileObject tCard
      repeat with tControl = 1 to the number of controls of tCard
         compileObject the long id of control tControl of tCard
      end repeat
   end repeat
   repeat with tGroupNumber = 1 to the number of backgrounds of stack pStack
      compileObject the long id of background tGroupNumber of stack pStack
   end repeat
end compileStack

private command compileObject pObject
   local tLabel, tScript, tResult
   put ideStackDumpLabel(pObject) into tLabel
   if tLabel is empty or sCompiled[tLabel] then exit compileObject
   put true into sCompiled[tLabel]
   put the script of pObject into tScript
   if tScript is empty then exit compileObject
   set the script of sScratch to tScript
   put the result into tResult
   set the script of sScratch to empty
   if tResult is empty then
      put tLabel & ": compiles" & return after sOut
   else
      put tLabel & ": error " & line 1 of tResult & return after sOut
   end if
end compileObject
