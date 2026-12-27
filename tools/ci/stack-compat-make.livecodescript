script "oxtStackCompatMake"
-- Makes the stacks that tools/ci/stack_compat.py compares and that nobody has:
-- the older of its two engines runs this, so they are what that engine writes.
--
-- usage (on Windows, macOS or Linux; the variables are the interface):
--   OXT_COMPAT_LIBRARIES=<the folder with the two libraries below>
--   OXT_COMPAT_MAKE_IN=<the folder to make them in>
--   OXT_COMPAT_FORMATS=<formats to save in, as "save ... with format" has them>
--   <engine> -ui tools/ci/stack-compat-make.livecodescript
--
-- They are the stack with everything that a stack file can hold
-- (stack-with-everything.livecodescript), in each of the formats that the
-- engine writes, and stacks of the formats that no engine has written since the
-- 1990s (stack-of-version.livecodescript).
--
-- Exit code: 0 when all are made; 2 when one could not be (the last line of
-- the output says why, after "FATAL ").

on startup
   local tLibraries, tFolder, tFormat, tVersion, tError
   set the lockMessages to true
   put $OXT_COMPAT_LIBRARIES into tLibraries
   put $OXT_COMPAT_MAKE_IN into tFolder
   try
      start using stack (tLibraries & "/stack-with-everything.livecodescript")
      start using stack (tLibraries & "/stack-of-version.livecodescript")

      write "MAKE what this engine did not take:" & return & MakeStackWithEverything("Everything", tLibraries) to stdout
      repeat for each item tFormat in $OXT_COMPAT_FORMATS
         save stack "Everything" as (tFolder & "/everything, format" && tFormat & ".livecode") with format tFormat
         if the result is not empty then
            throw "format" && tFormat & ":" && the result
         end if
         write "MAKE format" && tFormat & return to stdout
      end repeat

      repeat for each item tVersion in "1.0,1.3,1.4,2.0,2.3,2.4"
         put AStackOfVersion(tVersion) into URL ("binfile:" & tFolder & "/MetaCard, format" && tVersion & ".mc")
         if the result is not empty then
            throw "format" && tVersion & ":" && the result
         end if
         write "MAKE format" && tVersion && "of MetaCard" & return to stdout
      end repeat
   catch tError
      write "FATAL" && line 1 of tError & return to stdout
      quit 2
   end try
   quit 0
end startup
