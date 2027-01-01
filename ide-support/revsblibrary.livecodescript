script "revSBLibrary"
-- Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
-- (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
-- Seth Morrow (2026) and Tom Perry (2023-2026); its Git history and
-- CHANGELOG.md say what changed.

#?library
# Standalone Builder Library functions
#?author
# Marcus van Houdt

-- (older scripts call the handlers by names that begin with "rev")
alias "rev*" for "oxt*"

on extensionInitialize
   if the target is me then
      insert the script of me into back
      
      __InitialiseScriptLibraries
      __InitialiseInclusionDependencies
      __InitialiseBuiltInInclusions
   end if
end extensionInitialize

on extensionFinalize
   if the target is me then
      remove the script of me from back
   end if
end extensionFinalize

-- OXT-Beyond: the libraries that "Search for required inclusions" keeps
-- when a stack's scripts call one of their handlers (oxtCheckObject).
-- tsNetCompat and liburlHttp answer LiveCode's tsNet and liburlHttp calls
-- by name, so a stack that calls them was written for them; with them
-- come curlHelpers and the curlxt library they require. A library whose
-- manifest names no handlers is never found, whatever this list says
constant kSBLibrariesKeptWhenFound = "com.livecode.library.mobileweb,tsNetCompat,liburlHttp"

-- OXT-Beyond: the Remote Client library (Private Back Ends), which the
-- search keeps in a stack whose scripts say remoteConnect, the command
-- every use of it begins with. It is looked for as a whole word, not as
-- the handlers above are: a script with a name such as
-- "sRemoteConnection" in it, or with remoteError for a variable, may be
-- older than the library and has no use for it (oxtCheckObject). What the
-- library needs goes in with it, however it was chosen
-- (__InitialiseInclusionDependencies)
constant kSBRemoteClientLibrary = "com.livecode.library.remoteclient"
constant kSBRemoteClientPattern = "(?i)\bremoteConnect\b"

local sScriptLibraries

-- Some higher level wrappers..

#?semantics
# Copies the file pSourceFile to the folder pTargetFolder (which is not created if it does not exist).
#?author
# Marcus van Houdt
on oxtSBCopyFileToFolder pSourceFile, pTargetFolder, pCallback, pCallbackTarget
   if there is no folder pTargetFolder then
      return "target folder not found"
   end if
   set the itemDelimiter to "/"
   local tTargetFile
   put pTargetFolder & "/" & item -1 of pSourceFile into tTargetFile
   __revSBCopyFile pSourceFile, tTargetFile, pCallback, pCallbackTarget
   return the result
end oxtSBCopyFileToFolder

on oxtSBCopyFile pSourceFile, pTargetFile, pCallback, pCallbackTarget
   __revSBCopyFile pSourceFile, pTargetFile, pCallback, pCallbackTarget
   return the result
end oxtSBCopyFile

on oxtSBCopyFileToFile pSourceFile, pTargetFile, pCallback, pCallbackTarget
   __revSBCopyFile pSourceFile, pTargetFile, pCallback, pCallbackTarget
   return the result
end oxtSBCopyFileToFile

on oxtSBCopyFolder pSource, pTarget, pCallback, pCallbackTarget
   __revSBCopyFolder pSource, pTarget, pCallback, pCallbackTarget
   return the result
end oxtSBCopyFolder

# Slightly unfortunate naming, perhaps, but what do I call it folderToFolder?!
on oxtSBCopyFolderToDestination pSourceFolder, pDestinationFolder, pCallback, pCallbackTarget, pSettings
   if there is no folder pDestinationFolder then
      return "destination folder not found"
   end if
   set the itemDelimiter to "/"
   local tTargetFolder
   put pDestinationFolder & "/" & item -1 of pSourceFolder into tTargetFolder
   __revSBCopyFolder pSourceFolder, tTargetFolder, pCallback, pCallbackTarget, pSettings
   return the result
end oxtSBCopyFolderToDestination

on oxtSBReadFile pFile, pMode, @rData, pCallback, pCallbackTarget
   local tResult
   
   if tResult is empty then
      if there is no file pFile then
         put "file not found" into tResult
      end if
   end if
   
   local tTotalSize
   if tResult is empty then
      local tOldFolder
      put the defaultFolder into tOldFolder
      set the itemDelimiter to "/"
      set the defaultFolder to item 1 to -2 of pFile
      get the detailed files
      filter it with (the urlEncode of item -1 of pFile) & "*"
      set the itemDelimiter to ","
      put item 2 of it into tTotalSize
      set the defaultFolder to tOldFolder
   end if
   
   if tResult is empty then
      if pMode is "binary" then
         open file pFile for binary read
      else
         open file pFile for text read
      end if
   end if
   put the result into tResult
   
   local tAmountRead
   if tResult is empty then
      if pCallbackTarget is not empty and there is a pCallbackTarget then
         send pCallback to pCallbackTarget
      end if
      repeat forever
         read from file pFile for 524288
         if the result is not empty and the result is not "eof" then
            put the result into tResult
            exit repeat
         end if
         put it after rData
         if the result is "eof" or it is empty then
            exit repeat
         end if
         add 524288 to tAmountRead
         if pCallbackTarget is not empty and there is a pCallbackTarget then
            send pCallback && tAmountRead, tTotalSize to pCallbackTarget
         end if
      end repeat
   end if
   if tResult is empty then
      if pCallbackTarget is not empty and there is a pCallbackTarget then
         send pCallback && tAmountRead, tTotalSize to pCallbackTarget
      end if
   end if
   
   if tResult is empty then
      close file pFile
   end if
   
   return tResult
end oxtSBReadFile


local sLog = "false"

private command log pMessage
   #put pMessage & return after msg
end log



# This handler has not been tested..
on oxtSBWriteFile pFile, pMode, @pData, pCallback, pCallbackTarget, pLog
   local tResult
   
   put pLog into sLog
   
   if tResult is empty then
      if "binary" is in pMode then
         if "update" is in pMode then
            open file pFile for binary update
         else
            open file pFile for binary write
         end if
      else
         if "update" is in pMode then
            open file pFile for text update
         else
            open file pFile for text write
         end if
      end if
   end if
   put the result into tResult
   
   log "Result of opening file: " & tResult
   
   local tTotalSize
   local tCurrentCount
   if tResult is empty then
      put the number of chars of pData into tTotalSize
      put 1 into tCurrentCount
      if pCallbackTarget is not empty and there is a pCallbackTarget then
         send pCallback to pCallbackTarget
      end if
      repeat forever
         get char tCurrentCount to (tCurrentCount + 524288 - 1) of pData
         if it is empty then
            exit repeat
         end if
         write it to file pFile
         if the result is not empty then
            put the result into tResult
            exit repeat
         end if
         add 524288 to tCurrentCount
         if pCallbackTarget is not empty and there is a pCallbackTarget then
            send pCallback && tCurrentCount, tTotalSize to pCallbackTarget
         end if
      end repeat
   end if
   if tResult is not empty then
      if pCallbackTarget is not empty and there is a pCallbackTarget then
         send pCallback && tTotalSize, tTotalSize to pCallbackTarget
      end if
   end if
   
   if tResult is empty then
      close file pFile
   end if
   
   return tResult
end oxtSBWriteFile


---

-- OXT-Beyond: the shell commands of a copy, run together. On macOS and
-- Linux each file the builder copies cost three shell commands (readlink,
-- to see whether it is a symbolic link, then chmod and chown, to give it
-- the source's permissions and owner), and each shell() starts a process
-- from the IDE: a build with the browser widget copies CEF (some 230
-- files for each Windows or Linux target, more with a Mac one), so a Mac,
-- Windows and Linux build waited on thousands of them (openxtalk.org,
-- Richmond, 2026-11-29: building for Mac Intel, Windows and Linux 64 at
-- once takes a very long time, on an Intel Mac with macOS 12). Between
-- oxtSBBeginShellBatch and oxtSBEndShellBatch (a folder copy is one, and
-- the builder's copy of the CEF files another) the files' symbolic links
-- are found with one shell call, and their permissions and owners are
-- given at the end, a chmod for all the files of one mode and a chown
-- for all of one owner: the same commands on the same paths, quoted the
-- same way, every chmod before every chown as each file had them, so the
-- standalone is the one it was. A path holding a character the shell
-- reads inside double quotes ($ ` \ ") or a line break has its commands
-- run alone, as before, and so does a file whose Mac slices are removed
-- after it is copied (oxtSBRemoveUnneededSlicesFromMacCode), to keep
-- them before lipo's.
local sSBBatching = false
local sSBLinksA
local sSBDeferredA
local sSBDetailedFilesA

-- (the most one shell call is given: well under the smallest ARG_MAX of
-- the systems the IDE runs on, macOS's 256 KB)
constant kSBShellBatchBytes = 32768

-- True when pPath can be one of a batch's: no character the shell reads
-- inside double quotes, and no line break
private function __SBPathBatchable pPath
   if pPath contains quote or pPath contains "$" or pPath contains "`" or pPath contains "\" then
      return false
   end if
   if pPath contains return or pPath contains numToCodepoint(13) then
      return false
   end if
   return true
end __SBPathBatchable

-- Starts a batch (see sSBBatching) on macOS and Linux, and finds which
-- of pSourceFiles (full paths, a line each) are symbolic links. Returns
-- true when it started one, which the caller ends with
-- oxtSBEndShellBatch; false when there is no shell to batch, or a batch
-- already (that one goes on, with pSourceFiles' links found too, and its
-- end runs the commands).
function oxtSBBeginShellBatch pSourceFiles
   if the platform is not "macos" and the platform is not "Linux" then return false
   if sSBBatching then
      __SBFindLinks pSourceFiles
      return false
   end if
   put empty into sSBDeferredA
   put empty into sSBLinksA
   put empty into sSBDetailedFilesA
   __SBFindLinks pSourceFiles
   put true into sSBBatching
   return true
end oxtSBBeginShellBatch

-- Ends the batch oxtSBBeginShellBatch started: runs its chmods, then its
-- chowns, the results unread as each one's was before
command oxtSBEndShellBatch
   local tPass, tKey, tLine, tChunk, tPath
   if not sSBBatching then exit oxtSBEndShellBatch
   put false into sSBBatching
   put empty into sSBLinksA
   put empty into sSBDetailedFilesA
   set the caseSensitive to true
   repeat for each item tPass in "chmod,chown"
      repeat for each line tKey in the keys of sSBDeferredA
         if word 1 of tKey is not tPass then next repeat
         put tKey into tLine
         repeat for each line tPath in sSBDeferredA[tKey]
            if the number of bytes of tLine + the number of bytes of tPath > kSBShellBatchBytes then
               __SBShellChunk tLine, tChunk
               put tKey into tLine
            end if
            put space & tPath after tLine
         end repeat
         __SBShellChunk tLine, tChunk
      end repeat
   end repeat
   if tChunk is not empty then
      get shell(tChunk)
      /* WORKAROUND: BUG 22255 (as in __revSBCopyFile) */
      wait 0 with messages
   end if
   put empty into sSBDeferredA
end oxtSBEndShellBatch

-- Adds the command pLine to the script xChunk, running xChunk first when
-- the two would be too long for one shell call
private command __SBShellChunk pLine, @xChunk
   if xChunk is not empty and the number of bytes of xChunk + the number of bytes of pLine > kSBShellBatchBytes then
      get shell(xChunk)
      wait 0 with messages
      put empty into xChunk
   end if
   put pLine & return after xChunk
end __SBShellChunk

-- pCommand (chmod or chown) with pArgument (the mode, or user:group) on
-- pPath: now, as "pCommand pArgument "pPath"" always ran, or at the
-- batch's end
private command __SBShell pCommand, pArgument, pPath, pNow
   if sSBBatching and not pNow and __SBPathBatchable(pPath) then
      set the caseSensitive to true
      put quote & pPath & quote & return after sSBDeferredA[pCommand && pArgument]
   else
      get shell(pCommand && pArgument && quote & pPath & quote)
   end if
end __SBShell

-- What __SBFindLinks found about pPath: true, false, or empty when it
-- was not asked about it. (Keys as the paths are: two files whose names
-- differ only in case are two files on Linux.)
private function __SBKnownLink pPath
   set the caseSensitive to true
   return sSBLinksA[pPath]
end __SBKnownLink

-- The detailed files of pFolder, read once a batch: __revSBCopyFile read
-- the whole of its source's folder for each file it copied, and a
-- folder of CEF files has some 230 (the folder's path told apart by case,
-- as the file system may)
private function __SBDetailedFiles pFolder
   local tOldFolder
   set the caseSensitive to true
   if pFolder is not among the keys of sSBDetailedFilesA then
      put the defaultFolder into tOldFolder
      set the defaultFolder to pFolder
      put the detailed files into sSBDetailedFilesA[pFolder]
      set the defaultFolder to tOldFolder
   end if
   return sSBDetailedFilesA[pFolder]
end __SBDetailedFiles

private command __SBForgetDetailedFiles pFolder
   set the caseSensitive to true
   delete variable sSBDetailedFilesA[pFolder]
end __SBForgetDetailedFiles

-- Which of pSourceFiles are symbolic links, added to sSBLinksA (true or false,
-- by the path __revSBCopyFile is given), with a shell call for every
-- kSBShellBatchBytes of paths: "[ -L ... ]" is true of exactly the paths
-- readlink prints something for. A path left out is asked readlink
-- about, as before.
private command __SBFindLinks pSourceFiles
   local tIndexA, tIndex, tPath, tOut, tLine, tChunk
   set the caseSensitive to true
   put 0 into tIndex
   repeat for each line tPath in pSourceFiles
      if tPath is empty or not __SBPathBatchable(tPath) then next repeat
      add 1 to tIndex
      put tPath into tIndexA[tIndex]
      put "[ -L" && quote & tPath & quote && "] && echo" && tIndex into tLine
      if tChunk is not empty and the number of bytes of tChunk + the number of bytes of tLine > kSBShellBatchBytes then
         put shell(tChunk) after tOut
         wait 0 with messages
         put empty into tChunk
      end if
      put tLine & return after tChunk
   end repeat
   if tChunk is not empty then
      put shell(tChunk) after tOut
      wait 0 with messages
   end if
   repeat with tIndex = 1 to the number of elements of tIndexA
      put false into sSBLinksA[tIndexA[tIndex]]
   end repeat
   repeat for each line tLine in tOut
      if tLine is an integer and tIndexA[tLine] is not empty then
         put true into sSBLinksA[tIndexA[tLine]]
      end if
   end repeat
end __SBFindLinks

#?semantics
# Copies a folder and all it's contents, under which we understand:
# - (sub)folders
# - (ordinary) files (including finder shortcuts etc)
# - bsd symlinks (TO DO)
#?author
# Marcus van Houdt
private command __revSBCopyFolder pSource, pTarget, pCallback, pCallbackTarget, pSettings
   local tResourceList
   local tResult
   
   put oxtSBReadLink(pSource) into pSource
   
   local tOldFolder
   put the defaultfolder into tOldFolder
   if there is no folder pSource then
      put "no such source folder found" into tResult
   end if
   
   # OK-2008-09-10 : Bug 7147
   set the defaultFolder to pSource
   if the defaultFolder is not pSource then
      put "can't enter source folder" into tResult
   end if
   
   local tTotalNumber
   put __EnumerateFolder(pSource) into tResourceList
   put the number of lines of tResourceList into tTotalNumber
   
   if there is no folder pTarget then
      __revSBEnsureFolder pTarget -- create it and all its parents as required...
      put the result into tResult
   end if
   
   -- OXT-Beyond: this copy's shell commands together (see sSBBatching)
   local tBatch, tSourceFiles
   put false into tBatch
   if tResult is empty then
      repeat for each line tResource in tResourceList
         if tResource is not empty and char -1 of tResource is not "/" then
            put pSource & "/" & tResource & return after tSourceFiles
         end if
      end repeat
      put oxtSBBeginShellBatch(tSourceFiles) into tBatch
   end if
   
   local tNumberCopied
   put 0 into tNumberCopied
   if tResult is empty then
      if pCallbackTarget is not empty and there is a pCallbackTarget then
         send pCallback to pCallbackTarget -- with empty paramaters..
      end if
      repeat for each line tResource in tResourceList
         add 1 to tNumberCopied
         if char -1 of tResource is "/" then
            -- create the folder, stat the source
            local tSubFolder
            put pTarget & "/" & char 1 to -2 of tResource into tSubFolder
            if there is not a folder tSubFolder then
               create folder tSubFolder
               if the result is not empty then
                  put "cannot create subfolder ", the result , tResource into tResult
                  exit repeat
               end if
            end if
            if the platform is "macos" or the platform is "Linux" then -- stat it and set some flags
               local tUser, tGroup
               set the itemDelimiter to "/"
               set the defaultFolder to pSource & "/" & item 1 to -2 of tResource
               get the detailed folders
               filter it with (the urlEncode of item -1 of tResource) & "*"
               set the itemDelimiter to ","
               put item 8 of it into tUser
               put item 9 of it into tGroup
               if tUser is not empty or tGroup is not empty then
                  __SBShell "chown", tUser & ":" & tGroup, pTarget & "/" & char 1 to -2 of tResource
               end if
            end if
            # Creating a folder takes no time, so do not send a callback.
         else if tResource is not empty then
            local tFileCallback
            put pCallback && tNumberCopied, tTotalNumber & comma into tFileCallback
            __revSBCopyFile pSource & "/" & tResource, pTarget & "/" & tResource, tFileCallback, pCallbackTarget, pSettings
            if the result is not empty then
               put the result into tResult
               exit repeat
            end if
         end if
         -- Send the callback ones every 50 items, say, if for some reason no files were encountered..
         if tNumberCopied mod 50 is 0 and pCallbackTarget is not empty and there is a pCallbackTarget then
            send pCallback && tNumberCopied, tTotalNumber to pCallbackTarget
         end if
      end repeat
   end if
   
   -- OXT-Beyond: the copy's permissions and owners, for the files it
   -- wrote (also when it stopped on an error, as each was given them
   -- before)
   if tBatch then
      oxtSBEndShellBatch
   end if
   
   -- make sure we finish on a "full" callback
   if tResult is empty then
      if pCallbackTarget is not empty and there is a pCallbackTarget then
         send pCallback && tTotalNumber, tTotalNumber to pCallbackTarget
      end if
   end if
   
   set the defaultFolder to tOldFolder
   
   if tResult is not empty then
      oxtStandaloneAddWarning tResult & ":" && quote & pSource & quote
   end if
   
   return tResult
end __revSBCopyFolder

#?semantics
# Copy a file and it's attributes for as much as we can.
# Sends a callback with the number of bytes currently copied and the number left to copy..
#?author
# Marcus van Houdt
private command __revSBCopyFile pSourceFile, pTargetFile, pCallback, pCallbackTarget, pSettings
   -- Stat the source file
   local tOldFolder, tSize, tPermissions, tUser, tGroup, tFileType
   local tResult
   
   local tSourceFileIsLink
   if tResult is empty then
      -- OXT-Beyond: in a batch whose links were found together
      -- (__SBFindLinks), the answer readlink gave
      if sSBBatching and __SBKnownLink(pSourceFile) is not empty then
         put __SBKnownLink(pSourceFile) into tSourceFileIsLink
      else
         put __readlink(pSourceFile) is not empty into tSourceFileIsLink
      end if
      if not tSourceFileIsLink and there is no file pSourceFile then
         put "cannot find source file" into tResult
      end if
   end if
   
   if tResult is empty then
      put the defaultFolder into tOldFolder
      set the itemDelimiter to "/"
      set the defaultFolder to item 1 to -2 of pSourceFile
      
      -- OXT-Beyond: in a batch, the folder's listing as the batch first
      -- read it (__SBDetailedFiles)
      if sSBBatching then
         get __SBDetailedFiles(item 1 to -2 of pSourceFile)
      else
         get the detailed files
      end if
      filter it with (the urlEncode of item -1 of pSourceFile) & "*"
      set the itemDelimiter to ","
      put item 2 of it into tSize
      put item 8 of it into tUser
      put item 9 of it into tGroup
      put item 10 of it into tPermissions
      put item 11 of it into tFileType
      
      if there is a file pTargetFile then
         delete file pTargetFile
         if the result is not empty then
            put "cannot overwrite existing target file" into tResult
         end if
      end if
      
      local tOldFileType
      if tResult is empty then
         put the fileType into tOldFileType
         if tFileType is not empty then
            set the fileType to tFileType
         else
            set the fileType to "????????"
         end if
      end if
   end if
   
   if tSourceFileIsLink then
      if tResult is empty then
         # __readlink only works for MacOS and Linux so no need for a switch here
         get shell("cp -a" && quote & pSourceFile & quote && \
               quote & pTargetfile & quote)
         if it is not empty then
            put "cannot copy symbolic link" into tResult
         end if
         # Copying a symbolic link takes no time, so do not send a callback.
      end if
   else # regular file
      if tResult is empty then
         open file pTargetFile for binary write
         if the result is not empty then
            put "cannot create target file" into tResult
         end if
      end if
      
      if tResult is empty then
         open file pSourceFile for binary read
         if the result is not empty then
            put "cannot read from source file", the result into tResult
         end if
      end if
      
      local tAmountCopied
      if tResult is empty then
         if pCallbackTarget is not empty and there is a pCallbackTarget then
            send pCallback && 0, tSize to pCallbackTarget
         end if
         repeat forever
            read from file pSourceFile for 1048576
            if the result is not empty and the result is not "eof" then
               put "cannot read from source file", the result into tResult
               exit repeat
            end if
            if it is empty then
               exit repeat
            end if
            write it to file pTargetFile
            if the result is not empty then
               put "cannot write to target file" into tResult
               exit repeat
            end if
            add the number of chars of it to tAmountCopied
            if pCallbackTarget is not empty and there is a pCallbackTarget then
               send pCallback && tAmountCopied, tSize to pCallbackTarget
            end if
         end repeat
      end if
      
      if pTargetFile is among the lines of the openFiles then
         close file pTargetFile
      end if
      if pSourceFile is among the lines of the openFiles then
         close file pSourceFile
      end if
   end if
   
   -- OXT-Beyond: a folder a batch has read is read again once a file is
   -- written into it
   if sSBBatching then
      set the itemDelimiter to "/"
      __SBForgetDetailedFiles item 1 to -2 of pTargetFile
   end if
   
   -- OXT-Beyond: a file whose slices are removed below has its commands
   -- run now, before lipo's, as before; the others, in a batch, at its
   -- end (__SBShell)
   local tRemoveSlices
   set the itemDel to slash
   put pSettings["externals"] contains item -1 of pTargetFile into tRemoveSlices
   
   # OK-2007-11-30 : Modified to work for Linux too
   if tResult is empty and the platform is "macos" or the platform is "Linux" then
      if tPermissions is not empty then
         __SBShell "chmod", tPermissions, pTargetfile, tRemoveSlices
      end if
      if tUser is not empty or tGroup is not empty then
         __SBShell "chown", tUser & ":" & tGroup, pTargetFile, tRemoveSlices
      end if
   end if
   
   -- Remove unneeded slices from the MacOS externals
   if tRemoveSlices then
      oxtSBRemoveUnneededSlicesFromMacCode pTargetFile, pSettings
   end if
   
   if tOldFolder is not empty then
      set the defaultFolder to tOldFolder
   end if
   if tOldFileType is not empty then
      set the fileType to tOldFileType
   end if
   
   /* WORKAROUND: BUG 22255 
    *
    * Multiple shell calls in a tight loop can cause a deadlock on macOS */
   wait 0 with messages
   
   return tResult
end __revSBCopyFile


#?semantics
# Creates a folder and all parents as required.
#?author
# Marcus van Houdt
on oxtSBEnsureFolder pFolder
   __revSBEnsureFolder pFolder
   return the result
end oxtSBEnsureFolder

command oxtSBRemoveUnneededSlicesFromMacCode pTargetFile, pSettings
   if the platform is "macos" and pSettings is not empty then
      local tRemove
      if pSettings["MacOSX x86-64"] is true and pSettings["MacOSX x86-32"] is not true then
         put "i386" into tRemove
      else if pSettings["MacOSX x86-32"] is true and pSettings["MacOSX x86-64"] is not true then
         put "x86_64" into tRemove
      end if
      
      if tRemove is not empty then
         replace " " with "\ " in pTargetFile
         local tShell
        put "lipo " & pTargetFile & " -remove " & tRemove & " -output " & pTargetFile into tShell
         get shell(tShell)
      end if
   end if
   
end oxtSBRemoveUnneededSlicesFromMacCode

private command __revSBEnsureFolder pFolder
   set the itemDel to "/"
   if there is no folder pFolder and pFolder is not empty then
      __revSBEnsureFolder item 1 to -2 of pFolder
      if the result is not empty then
         return the result
      end if
      create folder pFolder
      return the result
   end if
end __revSBEnsureFolder

function oxtSBEnumerateFolder pFolder, pRecursive
   return __EnumerateFolder(pFolder, "", pRecursive)
end oxtSBEnumerateFolder

private function __EnumerateFolder pFolder, pPrefix, pRecursive
   local tRecursive
   -- recursive by default
   put pRecursive is not false into tRecursive
   
   local tResult
   local tSubFolder
   
   repeat for each line tSubFolder in folders(pFolder)
      if tSubFolder is among the items of ".,.." then
         next repeat
      end if
      # For our purposes we need the folder first, so it can be created ahead of file creation..
      appendToStringList pPrefix & tSubFolder & "/", tResult
      if tRecursive then
         get __EnumerateFolder(pFolder & "/" & tSubFolder, pPrefix & tSubFolder & "/")
         if it is not empty then
            appendToStringList it, tResult
         end if
      end if
   end repeat
   
   local tFile
   repeat for each line tFile in files(pFolder)
      appendToStringList pPrefix & tFile, tResult
   end repeat
   
   return tResult
end __EnumerateFolder

function oxtSBCalculateRelativePath pRoot, pFile
   local tResult, tCount
   set the itemDel to "/"
   put 1 into tCount
   local tIsFolder
   put there is a folder pFile into tIsFolder
   repeat for each item tNode in pRoot
      if item 1 to tCount of pRoot is item 1 to tCount of pFile then
      else
         put "../" before tResult
         if item tCount of pFile is not empty then
            put item tCount of pFile & "/" after tResult
         end if
      end if
      add 1 to tCount
   end repeat
   put "./" before tResult
   put item tCount to -1 of pFile after tResult
   
   if char -1 of tResult is "/" then
      delete char -1 of tResult
   end if
   
   return tResult
end oxtSBCalculateRelativePath

function oxtSBCalculateAbsolutePath pRoot, pRelativeFile
   if pRelativeFile is empty then
      return __revSBCalculateAbsolutePath(pRoot)
   else
      local tRoot
      put pRoot into tRoot
      if char -1 of tRoot is "/" then
         delete char -1 of tRoot
      end if
      if char 1 of pRelativeFile is "/" then
         return __revSBCalculateAbsolutePath(tRoot & pRelativeFile)
      else
         return __revSBCalculateAbsolutePath(tRoot & "/" & pRelativeFile)
      end if
   end if
end oxtSBCalculateAbsolutePath

private function __revSBCalculateAbsolutePath pPath
   local tPath
   set the itemDelimiter to "/"
   repeat for each item tPart in pPath
      switch tPart
         case "."
            next repeat
         case ".."
            delete the last item of tPath
            break
         default
            put tPart & "/" after tPath
      end switch
   end repeat
   if tPath is not "/" then
      delete the last char of tPath
   end if
   return tPath
end __revSBCalculateAbsolutePath


#?Semantics
# Returns "absolute" or "relative" depending on the type of path.
function oxtSBPathType pPath
   if the platform is "macos" then
      if char 1 of pPath is "/" then
         return "absolute"
      else
         return "relative"
      end if
   end if
   if the platform is "win32" then
      if char 2 of pPath is ":" then
         return "absolute"
      else
         return "relative"
      end if
   end if
end oxtSBPathType

function oxtSBGenerateUUID
   _internal call "generate_uuid"
   return the result
end oxtSBGenerateUUID

private function __readlink pPath
   if the platform is "Win32" then
      return empty
   end if
   
   local tLink
   put shell("readlink " & quote & pPath & quote) into tLink
   if the last char of tLink is cr then
      delete the last char of tLink
   end if
   return tLink
end __readlink

// Resolve symbolic links
private function oxtSBReadLink pPath
   repeat forever
      local tLink
      put __readlink(pPath) into tLink
      
      if tLink is empty then
         return pPath
      end if
      
      if the first char of tLink is not slash then
         set the itemdel to slash
         put oxtSBCalculateAbsolutePath(item 1 to -2 of pPath, tLink) into tLink
      end if
      
      put tLink into pPath
   end repeat
end oxtSBReadLink

----------

local sWarnings

command oxtStandaloneResetWarnings
   put empty into sWarnings
end oxtStandaloneResetWarnings

function oxtStandaloneGetWarnings
   return sWarnings
end oxtStandaloneGetWarnings

command oxtStandaloneAddWarning pWarning
   if pWarning is not among the lines of sWarnings then
      put pWarning & return after sWarnings
   end if
end oxtStandaloneAddWarning

----------

command oxtStandaloneProgress pMessage
   if not oxtSBSuppressDialogs() then
      send "oxtUpdateStandaloneProgress pMessage" to stack "revStandaloneSettings"
   end if
end oxtStandaloneProgress

-- OXT-Beyond: a copy's events are handled at most every
-- kSBProgressEventsMs. A copy calls back for every file it starts and
-- every megabyte it writes (some 600 times for each target's CEF files),
-- and on the Mac each pass of the event loop is slow: the CEF files took
-- 35 to 70 s a target there, against a few seconds on Linux
-- (openxtalk.org, Richmond, 2026-11-29). The window still answers ten
-- times a second.
constant kSBProgressEventsMs = 100
local sSBProgressEventsAt

# This is an event handler, not a command.
on oxtStandaloneProgressCallback
   if not oxtSBSuppressDialogs() then
      if sSBProgressEventsAt is a number and the milliseconds - sSBProgressEventsAt < kSBProgressEventsMs then
         exit oxtStandaloneProgressCallback
      end if
      wait 0 ticks with messages
      put the milliseconds into sSBProgressEventsAt
   end if
end oxtStandaloneProgressCallback

command oxtStandaloneProgressFinished
   if not oxtSBSuppressDialogs() then
      close stack "revStandaloneProgress"
   end if
end oxtStandaloneProgressFinished

----------

# AL-2015-01-29: [[ Scriptify revSaveAsStandalone ]] Move some general utility code into revSBLibrary
function oxtFolderNameIllegalChars
   return "\/:*?<>|" & quote & return
end oxtFolderNameIllegalChars

function oxtFolderNameIsIllegal pName
   repeat for each char tChar in oxtFolderNameIllegalChars()
      if pName contains tChar then
         return true
      end if
   end repeat
   
   # This appears to be the max length from looking at older code. There was also a limit of 
   # 27 chars on Mac, but i think this is left over from classic so removed it.
   if the length of pName > 246 then
      return true
   end if
   
   return false
end oxtFolderNameIsIllegal

function oxtFolderNameMakeLegal pName
   local tLegalName
   put pName into tLegalName
   
   repeat for each char tChar in oxtFolderNameIllegalChars()
      replace tChar with space in tLegalName
   end repeat
   
   return tLegalName
end oxtFolderNameMakeLegal

// List of all desktop target platforms + architecture
-- added MacOSX x64-ARM64, tperry 25-09-2025
-- added Linux arm64 (64-bit ARM: Raspberry Pi 3/4/5 on a 64-bit OS), OXT-Beyond 2026-10-06
constant kDesktopTargets = "Windows,Windows x86-64,MacOSX x86-32,MacOSX x86-64,MacOSX x64-ARM64,Linux,Linux x64,Linux armv6-hf,Linux arm64"
function oxtSBDesktopTargets
   return kDesktopTargets
end oxtSBDesktopTargets

constant kAdditionalTargets = "iOS,Android,Emscripten"
function oxtSBAdditionalTargets
   return kAdditionalTargets
end oxtSBAdditionalTargets

function oxtSBTargetToPlatform pTarget
   if pTarget begins with "MacOSX" then
      return "MacOSX"
   else if pTarget begins with "Linux" then
      return "Linux"
   else if pTarget begins with "Windows" then
      return "Windows"
   else
      return pTarget
   end if
end oxtSBTargetToPlatform

-- item 1 of the architectures should be the default architecture
constant kWindowsArchitectures = "x86-32,x86-64"
constant kMacOSXArchitectures = "x86-32,x86-64,x64-ARM64"
constant kLinuxArchitectures =  "x86-32,x86-64,armv6-hf,arm64"
constant kAndroidArchitectures =  "armv7,arm64,x86,x86_64"
constant kiOSArchitectures =  "armv7,arm64"
constant kEmscriptenArchitectures =  "js"

function oxtSBPlatformArchitectures pPlatform
   switch pPlatform
      case "Windows"
         return kWindowsArchitectures
      case "MacOSX"
         return kMacOSXArchitectures
      case "Linux"
         return kLinuxArchitectures
      case "Android"
         return kAndroidArchitectures
      case "iOS"
         return kiOSArchitectures
      case "Emscripten"
         return kEmscriptenArchitectures
      default
         return empty
   end switch
end oxtSBPlatformArchitectures

private function __ArchitectureSynonyms pArchitecture
   switch pArchitecture
      case "x86-32"
         return pArchitecture,"x86,i386"
      case "x86-64"
         return pArchitecture,"x64,x86_64"
   end switch
   
   return pArchitecture
end __ArchitectureSynonyms

private command __ExternalArchitecture pPlatform, @xName, @rArchitecture
   local tArchitectures
   put oxtSBPlatformArchitectures(pPlatform) into tArchitectures
   
   local tArchitecture,tFoundArchitecture
   repeat for each item tArchitecture in tArchitectures
      local tArchitectureIdentifier
      repeat for each item tArchitectureIdentifier in __ArchitectureSynonyms(tArchitecture)
         if xName ends with tArchitectureIdentifier then
            put tArchitecture into tFoundArchitecture 
            set the itemDelimiter to "-"
            if the number of items of xName > 1 then
               delete item -(the number of items of tArchitectureIdentifier) to -1 of xName
            else
               set the itemDelimiter to "_"
               if the number of items of xName > 1 then
                  delete item -(the number of items of tArchitectureIdentifier) to -1 of xName
               end if
            end if
            set the itemDelimiter to comma
            
            exit repeat
         end if
      end repeat
      
      if tFoundArchitecture is not empty then
         exit repeat
      end if
   end repeat
   
   if tFoundArchitecture is empty then
      if pPlatform is "MacOSX" then
         put tArchitectures into tFoundArchitecture
      else
         put item 1 of tArchitectures into tFoundArchitecture
      end if
   end if
   
   put tFoundArchitecture into rArchitecture
end __ExternalArchitecture

private function __TargetArchitecture pTarget
   local tPlatform
   put oxtSBTargetToPlatform(pTarget) into tPlatform
   
   local tArchitectures
   put oxtSBPlatformArchitectures(tPlatform) into tArchitectures
   
   local tArchitecture
   repeat for each item tArchitecture in tArchitectures
      local tArchitectureIdentifier
      repeat for each item tArchitectureIdentifier in __ArchitectureSynonyms(tArchitecture)
         if pTarget ends with tArchitectureIdentifier then
            return tArchitecture
         end if
      end repeat
   end repeat
   
   return item 1 of tArchitectures
end __TargetArchitecture

constant kDefaultCreator             = "????"
constant kDefaultDocumentType        = ""
constant kDefaultDocumentExtension   = ""
constant kDefaultDynamicMemory       = "true"
constant kDefaultMinimumSize         = 15000
constant kDefaultPreferredSize       = 15000
constant kDefaultRegion              = 1
constant kDefaultRelease             = "Final"
constant kDefaultVersionNumber       = "1.0.0.0"
constant kDefaultScriptLibraries     = ""
constant kAskDialog                  = "true"
constant kAnswerDialog               = "true"
constant kCursors                    = "false"

// SN-2015-01-21: [[ Bug 14371 ]] 'MacOSX' has been replaced by 'MacOSX x86-32'
constant kInitialTargets = "Windows,MacOSX x86-64,Linux"

on oxtSBDefaultStandaloneSettings pStack, @xSettingsA
   local tPlatform,tName
   -- name
   if xSettingsA["name"] = "" then put pStack into xSettingsA["name"]
   put char 1 to 246 of xSettingsA["name"] into xSettingsA["name"]
   if xSettingsA["inclusions"] = "" then put "search" into xSettingsA["inclusions"]
   if xSettingsA["OSX,name"] = "" then put pStack into xSettingsA["OSX,name"]
   if xSettingsA["Windows,ProductName"] = "" then put pStack into xSettingsA["Windows,ProductName"]
   -- main resources
   if xSettingsA["askDialog"] = "" then 
      put kAskDialog into xSettingsA["askDialog"]
      -- assume no properties set
      if xSettingsA["scriptLibraries"] = "" then put replaceText(kDefaultScriptLibraries,",",cr) into xSettingsA["scriptLibraries"]
      
      put oxtEnvironmentRuntimePath() & "/Windows/x86-32/Support/Sample Icons" into tName
      if xSettingsA["Windows,iconFile"] = "" then put tName & "/genericapp.ico" into xSettingsA["Windows,iconFile"]
      if xSettingsA["Windows,documenticonFile"] = "" then put tName & "/genericdoc.ico" into xSettingsA["Windows,documenticonFile"]
   end if
   if xSettingsA["answerDialog"] = "" then put kAnswerDialog into xSettingsA["answerDialog"]
   if xSettingsA["cursors"] = "" then put kCursors into xSettingsA["cursors"]
   -- version
   set the itemDel to "."
   repeat with X=1 to the number of items of kDefaultVersionNumber
      if xSettingsA["Windows,fileversion"&X] = "" then put item X of kDefaultVersionNumber into xSettingsA["Windows,fileversion"&X]
      if xSettingsA["Windows,productversion"&X] = "" then put item X of kDefaultVersionNumber into xSettingsA["Windows,productversion"&X]
   end repeat
   set the itemDel to ","
   if xSettingsA["OSX,longVersion"] = "" then put pStack&&kDefaultVersionNumber into xSettingsA["OSX,longVersion"]
   if xSettingsA["OSX,info"] = "" then put pStack&&"Version"&&kDefaultVersionNumber into xSettingsA["OSX,info"]
   if xSettingsA["OSX,shortVersion"] = "" then put kDefaultVersionNumber into xSettingsA["OSX,shortVersion"]
   if xSettingsA["Windows,FileDescription"] = "" then put pStack&&kDefaultVersionNumber&&"for Windows" into xSettingsA["Windows,FileDescription"]
   -- document types
   if the number of chars of xSettingsA["OSX,signature"] <> 4 then put kDefaultCreator into xSettingsA["OSX,signature"]
   if xSettingsA["OSX,documentType"] = "" then put kDefaultDocumentType into xSettingsA["OSX,documentType"]
   if xSettingsA["OSX,documentExtension"] = "" then put kDefaultDocumentExtension into xSettingsA["OSX,documentExtension"]
   -- set the unix stuff to true because they will only be imported into unix builds anyway
   if xSettingsA["UNIX,colorChooser"] = "" then put true into xSettingsA["UNIX,colorChooser"]
   if xSettingsA["UNIX,printerChooser"] = "" then put true into xSettingsA["UNIX,printerChooser"]
   if xSettingsA["UNIX,pageSetup"] = "" then put true into xSettingsA["UNIX,pageSetup"]
   if xSettingsA["UNIX,fileSelector"] = "" then put true into xSettingsA["UNIX,fileSelector"]
   
   -- build for every platform we have engines for
   repeat for each item tTarget in kInitialTargets
      if tTarget is "MacOSX x86-64" then 
         if xSettingsA["MacOSX x86-32"] then next repeat
      end if
      if xSettingsA[tTarget] = "" then
         put oxtEngineCheck(tTarget) into xSettingsA[tTarget]
      end if
   end repeat
   
   -- copyright
   get the seconds
   convert it to dateItems
   if xSettingsA["OSX,copyright"] = "" then put item 1 of it&&the cUserOrganisation of stack "Home"&&"All rights reserved worldwide" into xSettingsA["OSX,copyright"]
   if xSettingsA["OSX,identifier"] = "" then put "com."&replaceText(toLower(the cUserOrganisation of stack "Home")," ","")&"."&replaceText(toLower(xSettingsA["name"])," ","") into xSettingsA["OSX,identifier"]
   if xSettingsA["Windows,LegalCopyright"] = "" then put item 1 of it&&the cUserOrganisation of stack "Home"&&"All rights reserved worldwide" into xSettingsA["Windows,LegalCopyright"]
   if xSettingsA["Windows,companyname"] = "" then put the cUserOrganisation of stack "Home" into xSettingsA["Windows,companyname"]
   
   -- Since the intel choice, set the default here:
   -- MM-2014-03-21: [[ PPC Support Dropped ]] Only create standalone setting for Intel (for OS X) by default.
   if xSettingsA["MacOSX x86-64"] is empty and xSettingsA["MacOSX x86-32"] is empty then
      put true into xSettingsA["MacOSX x86-64"]
   end if
   
   -- Auto-remove stack passwords from community stacks
   if not oxtEnvironmentEditionProperty("password_protection") then
      if xSettingsA["password"] is not empty then
         delete variable xSettingsA["password"]
      end if
   end if
end oxtSBDefaultStandaloneSettings

function oxtSBRemoveUnlicensedTargetsFromSettings @xSettingsA
   -- don't build for any platform we are not licensed for
   local tRemoved
   repeat for each item tTarget in kDesktopTargets, kAdditionalTargets
      if xSettingsA[tTarget] then
         if not oxtSBLicensedToDeployToTarget(tTarget) then
            put false into xSettingsA[tTarget]
            put true into tRemoved[tTarget]
         end if
      end if
   end repeat
   return the keys of tRemoved
end oxtSBRemoveUnlicensedTargetsFromSettings

-- OXT-Beyond: there is no 32-bit Mac engine. The Mac engines have no i386
-- slice, and the runtime's Mac OS X/x86-32 folder (the Intel target needs
-- its Standalone.app, for the icons) has no Externals or Support. So a
-- stack set to build for 32-bit Intel Macs (as LiveCode 6 and 7 stacks
-- are, and older ones whose Mac or PowerPC setting became that) got an
-- app with no code in it, and the builder took the externals, database
-- drivers, revsecurity and revpdfprinter from that folder for any build
-- with that target in it, so even one with 64-bit Intel or ARM too had
-- none of them (openxtalk.org p=25421). This turns the target off in
-- xSettingsA and, when it was the only Mac target, turns 64-bit Intel on
-- in its place, so such a stack builds what the stack set to its other
-- Mac target, or to 64-bit Intel, builds. Returns true when 64-bit Intel
-- took its place, false otherwise.
function oxtSBRemove32BitMacFromSettings @xSettingsA
   if xSettingsA["MacOSX x86-32"] is not true then
      return false
   end if
   put false into xSettingsA["MacOSX x86-32"]
   if xSettingsA["MacOSX x86-64"] is true or xSettingsA["MacOSX x64-ARM64"] is true then
      return false
   end if
   put true into xSettingsA["MacOSX x86-64"]
   return true
end oxtSBRemove32BitMacFromSettings

-- OXT-Beyond: pListMissing true (the Standalone Settings' Stacks card) adds
-- the stack files whose file is not there, after the others, and lists
-- them in rStackFiles["missing"] too: they were left out, so the card
-- could not remove them and setting the stackFiles from the Message Box
-- was the only way (openxtalk.org p=27796, issue #774). Without it the
-- list is the one the builders use, as before.
command oxtSBRelativeStackFilesList pStack, @rStackFiles, pListMissing
   local tLine,tChars,tMainStackPath
   
   local tFullStackFiles, tMissing
   oxtSBGetStackFilesList pStack, tFullStackFiles
   if pListMissing is true then
      put oxtSBMissingStackFiles(pStack, tFullStackFiles) into tMissing
      repeat for each line tLine in tMissing
         appendToStringList tLine, tFullStackFiles
      end repeat
   end if
   
   local tRelativeStackFiles
   set the itemDelimiter to slash
   put item 1 to -2 of line 1 of tFullStackFiles & "/" into tMainStackPath
   
   repeat for each line tLine in tFullStackFiles
      put utilityMakePathRelative(tLine, tMainStackPath) into tLine
      appendToStringList tLine, tRelativeStackFiles
   end repeat
   
   put tFullStackFiles into rStackFiles["full"]
   put tRelativeStackFiles into rStackFiles["relative"]
   put tMissing into rStackFiles["missing"]
end oxtSBRelativeStackFilesList

-- OXT-Beyond: the path of the stack file pPath (item 2 of a line of a
-- stack's stackFiles) of the stack whose file is pStackFile: a relative
-- path is relative to the folder of pStackFile.
function oxtSBStackFilePath pStackFile, pPath
   if pPath begins with "/" or pPath begins with "~" or char 2 of pPath is ":" then
      return pPath
   end if
   set the itemDelimiter to slash
   return item 1 to -2 of pStackFile & slash & pPath
end oxtSBStackFilePath

-- OXT-Beyond: the paths (as oxtSBStackFilePath gives them) of the stack
-- files of pStack, of its substacks and of the stack files in pStackFiles
-- (the list oxtSBGetStackFilesList gives), whose stack is not there
function oxtSBMissingStackFiles pStack, pStackFiles
   local tMissing, tFile
   __MissingStackFiles pStack, tMissing
   repeat for each line tFile in line 2 to -1 of pStackFiles
      if there is a stack tFile then
         __MissingStackFiles tFile, tMissing
      end if
   end repeat
   return tMissing
end oxtSBMissingStackFiles

private command __MissingStackFiles pStack, @xMissing
   local tLines, tRef, tPath, tSubstack
   put the stackFiles of stack pStack & return into tLines
   repeat for each line tSubstack in the substacks of stack pStack
      put the stackFiles of stack tSubstack of stack pStack & return after tLines
   end repeat
   set the itemDelimiter to comma
   repeat for each line tRef in tLines
      if tRef is empty then next repeat
      -- (the file is all after the first comma: a file name may have
      -- commas, as the engine reads the stackFiles)
      if there is a stack (item 2 to -1 of tRef) then next repeat
      put oxtSBStackFilePath(the effective fileName of stack pStack, item 2 to -1 of tRef) into tPath
      if there is a stack tPath then next repeat
      if tPath is among the lines of xMissing then next repeat
      appendToStringList tPath, xMissing
   end repeat
end __MissingStackFiles

command oxtSBGetStackFilesList pStack, @rStackFiles
   local tStackFiles
   put the effective fileName of stack pStack into tStackFiles
   __RecursiveStackFileList pStack, tStackFiles
   
   put tStackFiles into rStackFiles
end oxtSBGetStackFilesList

private command __RecursiveStackFileList pStack, @xStackFiles
   local tFileName
   set the itemDelimiter to slash
   put item 1 to -2 of the fileName of stack pStack & slash into tFileName
   
   local tStackFiles
   put the stackFiles of stack pStack into tStackFiles
   split tStackFiles by return and comma
   
   set the itemDel to comma
   local tStack
   repeat for each key tStack in tStackFiles
      if there is not a stack tStackFiles[tStack] then put tFileName before tStackFiles[tStack]
      if there is a stack tStackFiles[tStack] then
         local tEffectiveFilename
         put the effective fileName of stack  tStackFiles[tStack] into tEffectiveFilename
         if tEffectiveFilename is not among the lines of xStackFiles then
            appendToStringList tEffectiveFilename, xStackFiles
            __RecursiveStackFileList tStack, xStackFiles
         end if
      end if
   end repeat
   repeat for each line tStack in the substacks of stack pStack
      __RecursiveStackFileList tStack, xStackFiles
   end repeat
end __RecursiveStackFileList

function oxtDownloadEngine pEngine
  if oxtEngineCheck(pEngine) then
    return true
  else 
    return false
  end if
end oxtDownloadEngine

function oxtEngineCheck pEngine
   -- MW-2013-06-13: [[ CloneAndRun ]] Assume appropriate things are there if not installed.
   if not oxtEnvironmentIsInstalled() then
      return true
   end if
   
   -- MW-2013-11-06: [[ LinuxX64 ]] Make sure we check both runtime and user runtime paths
   if oxtSBEngineCheckIn(pEngine, oxtEnvironmentRuntimePath() & return & oxtEnvironmentUserRuntimePath()) then
      return true
   end if
   
   -- OXT-Beyond: then the runtime pack installed for this version of the
   -- IDE, only where the folders above have no runtime (the check above is
   -- the one this function made before, unchanged, so it answers true
   -- wherever it did)
   return oxtSBEngineCheckIn(pEngine, oxtEnvironmentUserRuntimePackPath())
end oxtEngineCheck

-- OXT-Beyond: oxtEngineCheck's check of the runtime folders in pPaths, one
-- per line, as it was made before runtime packs
private function oxtSBEngineCheckIn pEngine, pPaths
   local tPaths
   put pPaths into tPaths
   repeat for each line tPath in tPaths
      if tPath is empty then
         next repeat
      end if
      
      -- MM-2014-03-21: [[ PPC Support Dropped ]] Assume all OSX builds to be Intel.
      switch pEngine
         case "MacOSX"
         case "MacOSX PowerPC-32"
         case "MacOSX x86-32"
         case "MacOSX x86-64"
            return there is a directory (tPath & "/Mac OS X/x86-32/Standalone.app")
         case "MacOSX x64-ARM64"
            return there is a directory (tPath & "/Mac OS X/x64-ARM64/Standalone-blank.app")
         case "Windows"
            if there is a file (tPath & "/Windows/x86-32/Standalone") then
               return true
            end if
            break
         case "Windows x86-64"
            if there is a file (tPath & "/Windows/x86-64/Standalone") then
               return true
            end if
            break
            # OK-2007-08-07 : Added linux support
         case "Linux"
            if there is a file (tPath & "/Linux/x86-32/Standalone") then
               return true
            end if
            break
            -- MW-2013-11-06: [[ LinuxX64 ]] Check to see if the 64-bit engine is present
         case "Linux x64"
            if there is a file (tPath & "/Linux/x86-64/Standalone") then
               return true
            end if
            break
            -- FG-2014-08-19: [[ RPi ]] Check to see if the ARMv6 engine is present
         case "Linux ARMv6-HF"
            if there is a file (tPath & "/Linux/armv6-hf/Standalone") then
               return true
            end if
            break
         case "Linux arm64"
            if there is a file (tPath & "/Linux/arm64/Standalone") then
               return true
            end if
            break
         case "Emscripten"
            if there is a folder (tPath & "/Emscripten/js") then
               return true
            end if
            break
      end switch
   end repeat
   return false
end oxtSBEngineCheckIn

# OK-2007-07-09 : Bug 4592, Abstracted this code as it was duplicated in four buttons

# Parameters
#   pTargetPlatform : The platform for which the icon applies to. Either "Mac OS", "Mac OS X", "Windows" or "Unix"
# Description
#   Prompts the user to choose an icon file as appropriate to the platform. Returns the full path of the file, or empty
#   if no file was chosen.
function utilityChooseIconFile pTargetPlatform
  local tPrompt
  put "Select icon file: " into tPrompt
  
  local tTypes
  put "All files|*" & return into tTypes
  
  # Roughly preserves old behavior, just using answer file with type instead of filter.
  local tIconFile
  if pTargetPlatform is "Mac OS X" then
    put "Icon Resource Files|icns|ICNS" after tTypes
  else if pTargetPlatform is "Windows" then
    put "Icon Files|ico|ICO" after tTypes
  end if
  
  if the number of lines of tTypes is 2 then
    answer file tPrompt with type (line 2 of tTypes) or type (line 1 of tTypes)
  else
    answer file tPrompt with type (line 1 of tTypes)
  end if
  put it into tIconFile
  
  if tIconFile is empty then
    return empty
  end if
  
  return tIconFile
end utilityChooseIconFile

# Parameters
#   pFile : The full path to a file
#   pFolder : The full path of the folder to attempt to make the file relative to.
# Description
#   Simple function that attempts to make the file path pPath relative to the folder path pFolder. If pFile cannot be
#   be make relative, ie because it is not in pFolder then the function returns pFile. If pFile can be made relative
#   then the relative path from pFolder to pFile is returned.
function utilityMakePathRelative pFile, pFolder
  local tFolder
  put pFolder into tFolder
  if the last char of tFolder is not slash then
    put slash after tFolder
  end if
  
  local tFile
  put pFile into tFile
  
  local tCharCount
  put the number of chars of tFolder into tCharCount
  if char 1 to tCharCount of tFile = tFolder then
    delete char 1 to tCharCount of tFile
  end if
  
  return tFile
end utilityMakePathRelative

//////////////////////////////////////////////////////////////////////////////////////////////////////////////

# AL-2015-02-02: [[ Scriptify IDE ]] As we remove buttons from revLIbrary, we'll need to add to
# this function to return the 'common' name of each of the libraries.
function oxtSBScriptLibraryNameFromStackName pStack
   # AL-2015-03-05: [[ Bug 14813 ]] Internet and Printing are the only script library naming exceptions
   switch pStack
      case "revLibUrl"
         return "Internet"
      case "revPrintLibrary"
         return "Printing"
      default
         local tLibrary
         repeat for each element tLibrary in sScriptLibraries
            if tLibrary["id"] is pStack then
               return tLibrary["title"]
            end if
         end repeat
         
         if pStack begins with "rev" then
            delete char 1 to 3 of pStack
            if pStack ends with "Library" then
               delete char -7 to -1 of pStack
            end if
            put toUpper(char 1 of pStack) into char 1 of pStack
         end if
         break
   end switch
   
   return pStack
end oxtSBScriptLibraryNameFromStackName

function oxtSBStackNameFromScriptLibraryName pLib
   # AL-2015-03-05: [[ Bug 14813 ]] Internet and Printing are the only script library naming exceptions
   switch pLib
      case "Internet"
         return "revLibUrl"
      case "Printing"
         return "revPrintLibrary"
      default
         local tLibrary
         repeat for each element tLibrary in sScriptLibraries
            if tLibrary["title"] is pLib then
               return tLibrary["id"]
            end if
         end repeat
         
         return "rev" & pLib & "Library"
   end switch
end oxtSBStackNameFromScriptLibraryName

constant kScriptLibraries = "Animation,DataGrid,Geometry,Internet,Printing,Table,XMLRPC"
private function __ScriptLibraries
   -- rev script libraries
   # AL-2105-03-05: [[ Bug 14813 ]] Use static list of libs rather than generate from loaded libs list
   // SN-2015-10-19: [[ Bug 16238 ]] Add DataGrid library amongst the libraries
   local tLibs
   put kScriptLibraries into tLibs
   if the cDisableDataGrid of stack "revPreferences" is true then -- don't load datagrid libs if it's disabled (tperry 13-4-24)
      replace "Datagrid"  with "" in tLibs
   end if
   replace ",," with "," in tLibs -- sanity check
   --
   replace comma with return in tLibs
   -- user script libraries
   local tEnvironmentScripts
   put oxtAbsoluteFolderListing(oxtEnvironmentResourcesPath("Script Libraries")) into tEnvironmentScripts
   
   local tUserScripts
   put oxtAbsoluteFolderListing(oxtEnvironmentUserResourcesPath("Script Libraries")) into tUserScripts
   
   local tFiles
   put oxtCombineFilePaths(tUserScripts,tEnvironmentScripts) into tFiles
   repeat for each line tLine in tFiles
      if there is a stack tLine then 
         put return & the short name of stack tLine after tLibs
      end if
   end repeat
   return tLibs
end __ScriptLibraries

private function oxtSBPlatformToRuntimeFolderName pPlatform
   -- Ensure folder casing is correct
   switch pPlatform
      case "MacOSX"
         return "Mac OS X"
      case "iOS"
         return "iOS"
      case "Windows"
         return "Windows"
      case "Linux"
         return "Linux"
      case "Android"
         return "Android"
      case "Emscripten"
         return "Emscripten"
   end switch
   
   return empty
end oxtSBPlatformToRuntimeFolderName

function oxtSBExternalsMapping
   return "revbrowser Browser,revdb Database,revspeech Speech,revvideograbber Video Grabber,revxml XML,revzip Revolution Zip"
end oxtSBExternalsMapping

function oxtSBDatabaseDriversMapping
   return "mysql MySQL,odbc ODBC,postgresql PostgreSQL,sqlite SQLite,oracle Oracle"
end oxtSBDatabaseDriversMapping

function oxtSBFileIsFontFile pFile
   return (pFile ends with ".ttf" or pFile ends with ".ttc" or pFile ends with ".otf")
end oxtSBFileIsFontFile

-- MW-2013-06-13: [[ CloneAndRun ]] If we aren't installed, then generate the externals
--   list by hand.
private function oxtSBExternalsBuildList pPlatform
   -- For now, only allow externals for the current build platform
   local tExpectedPlatform
   switch the platform
      case "MacOS"
         put "MacOSX" into tExpectedPlatform
         break
      case "Win32" 
         put "Windows" into tExpectedPlatform
         break
      case "Linux"
         put "Linux" into tExpectedPlatform
         break
      default
         break
   end switch
   if tExpectedPlatform is not pPlatform then
      return empty
   end if
   
   return oxtExternalsList()
end oxtSBExternalsBuildList

private function oxtSBDesktopExternalsFromFolder pFolder
   -- Find all relevant Externals.txt files
   local tFilesList
   put oxtSBEnumerateFolder(pFolder) into tFilesList
   filter tFilesList with "*/Externals.txt"
   
   local tExternalsInfo, tListA
   repeat for each line tLine in tFilesList
      put url("file:" & pFolder & slash & tLine) into tExternalsInfo
      repeat for each line tLine in tExternalsInfo
         put true into tListA[item 1 of tLine]
      end repeat
   end repeat
   
   return tListA
end oxtSBDesktopExternalsFromFolder

private function oxtSBDesktopExternalsList pPlatform
   local tPlatformFolder
   put oxtSBPlatformToRuntimeFolderName(pPlatform) into tPlatformFolder
   
   local tListA
   
   local tTargetFolder
   put oxtEnvironmentRuntimePath() & slash & tPlatformFolder into tTargetFolder
   union tListA with oxtSBDesktopExternalsFromFolder(tTargetFolder)
   
   put oxtEnvironmentUserRuntimePath() & slash & tPlatformFolder into tTargetFolder
   union tListA with oxtSBDesktopExternalsFromFolder(tTargetFolder)
   
   -- OXT-Beyond: and the runtime pack's, when the build takes its runtime
   -- from the pack (oxtSBRuntimeRootFor)
   if oxtSBRuntimeRootFor(tPlatformFolder) is not oxtEnvironmentRuntimePath() then
      put oxtSBRuntimeRootFor(tPlatformFolder) & slash & tPlatformFolder into tTargetFolder
      union tListA with oxtSBDesktopExternalsFromFolder(tTargetFolder)
   end if
   
   return the keys of tListA
end oxtSBDesktopExternalsList

private function oxtSBMobileExternalsFromFolder pFolder
   local tFilesList
   put oxtSBEnumerateFolder(pFolder) into tFilesList
   
   -- Trim down to the actual files
   local tFilesA
   set the itemdelimiter to slash
   repeat for each line tLine in tFilesList
      put true into tFilesA[item -1 of tLine]
   end repeat
   
   local tFixedExternals
   put oxtSBExternalsMapping() into tFixedExternals
   
   local tListA
   repeat for each item tItem in tFixedExternals
      if tFilesA[word 1 of tItem] then
         put true into tListA[word 2 to -1 of tItem]
      end if
   end repeat

   return tListA
end oxtSBMobileExternalsFromFolder

private function oxtSBMobileExternalsList pPlatform
   -- Since the mobile Runtime folders don't have Externals.txt, 
   -- just check which externals are available from the fixed list
   local tPlatformFolder
   put oxtSBPlatformToRuntimeFolderName(pPlatform) into tPlatformFolder
   
   local tListA
   
   local tTargetFolder
   put oxtEnvironmentRuntimePath() & slash & tPlatformFolder into tTargetFolder
   union tListA with oxtSBMobileExternalsFromFolder(tTargetFolder)
   
   put oxtEnvironmentUserRuntimePath() & slash & tPlatformFolder into tTargetFolder
   union tListA with oxtSBMobileExternalsFromFolder(tTargetFolder)
   
   -- OXT-Beyond: and the runtime pack's, when the build takes its runtime
   -- from the pack (oxtSBRuntimeRootFor)
   if oxtSBRuntimeRootFor(tPlatformFolder) is not oxtEnvironmentRuntimePath() then
      put oxtSBRuntimeRootFor(tPlatformFolder) & slash & tPlatformFolder into tTargetFolder
      union tListA with oxtSBMobileExternalsFromFolder(tTargetFolder)
   end if
   
   return the keys of tListA
end oxtSBMobileExternalsList

-- OXT-Beyond: the externals that the web engine links into itself, as it
-- can load no others (engine/src/em-externals.cpp), and the database
-- driver it links in for revDB
private function oxtSBEmscriptenExternalsList
   return "XML" & return & "Database" & return & "Revolution Zip" & return & "Speech"
end oxtSBEmscriptenExternalsList

private function oxtSBEmscriptenDatabaseDriversList
   return "SQLite"
end oxtSBEmscriptenDatabaseDriversList

-- Check in the IDE and user-defined externals locations for 
-- Externals.txt files
function oxtSBExternalsList pPlatform
   -- OXT-Beyond: the web engine has its externals in itself
   if pPlatform is "Emscripten" then
      return oxtSBEmscriptenExternalsList()
   end if
   
   if not oxtEnvironmentIsInstalled() then
      return oxtSBExternalsBuildList(pPlatform)
   end if
   
   switch pPlatform
      case "MacOSX"
      case "Linux"
      case "Windows"
         return oxtSBDesktopExternalsList(pPlatform)
      case "iOS"
      case "Android"
         return oxtSBMobileExternalsList(pPlatform)
      default 
         return empty
   end switch
end oxtSBExternalsList

-- MW-2013-06-13: [[ CloneAndRun ]] If we aren't installed, then generate the externals
--   list by hand.
private function oxtSBDatabaseDriversBuildList pPlatform
   -- For now, only allow externals for the current build platform
   local tExpectedPlatform
   switch the platform
      case "MacOS"
         put "MacOSX" into tExpectedPlatform
         break
      case "Win32" 
         put "Windows" into tExpectedPlatform
         break
      case "Linux"
         put "Linux" into tExpectedPlatform
         break
      default
         break
   end switch
   if tExpectedPlatform is not pPlatform then
      return empty
   end if
   
   return oxtDatabaseDriverList()
end oxtSBDatabaseDriversBuildList

private function oxtSBDesktopDatabaseDriversFromFolder pFolder
   -- Find all relevant Database Drivers.txt files
   local tFilesList
   put oxtSBEnumerateFolder(pFolder) into tFilesList
   filter tFilesList with "*/Database Drivers.txt"
   
   local tDriversInfo, tListA
   repeat for each line tLine in tFilesList
      put url("file:" & pFolder & slash & tLine) into tDriversInfo
      repeat for each line tLine in tDriversInfo
         put true into tListA[item 1 of tLine]
      end repeat
   end repeat
   
   return tListA
end oxtSBDesktopDatabaseDriversFromFolder

-- Check in the IDE and user-defined DB driver locations for 
-- Database Drivers.txt files
private function oxtSBDesktopDatabaseDriversList pPlatform
   local tPlatformFolder
   put oxtSBPlatformToRuntimeFolderName(pPlatform) into tPlatformFolder
   
   local tListA
   
   local tTargetFolder
   put oxtEnvironmentRuntimePath() & slash & tPlatformFolder into tTargetFolder
   union tListA with oxtSBDesktopDatabaseDriversFromFolder(tTargetFolder)
   
   put oxtEnvironmentUserRuntimePath() & slash & tPlatformFolder into tTargetFolder
   union tListA with oxtSBDesktopDatabaseDriversFromFolder(tTargetFolder)
   
   -- OXT-Beyond: and the runtime pack's, when the build takes its runtime
   -- from the pack (oxtSBRuntimeRootFor)
   if oxtSBRuntimeRootFor(tPlatformFolder) is not oxtEnvironmentRuntimePath() then
      put oxtSBRuntimeRootFor(tPlatformFolder) & slash & tPlatformFolder into tTargetFolder
      union tListA with oxtSBDesktopDatabaseDriversFromFolder(tTargetFolder)
   end if
   
   return the keys of tListA
end oxtSBDesktopDatabaseDriversList

private function oxtSBMobileDatabaseDriversFromFolder pFolder
   local tFilesList
   put oxtSBEnumerateFolder(pFolder) into tFilesList
   
   -- Trim down to the actual files
   local tFilesA
   set the itemdelimiter to slash
   repeat for each line tLine in tFilesList
      put true into tFilesA[item -1 of tLine]
   end repeat
   
   local tFixedDrivers
   put oxtSBDatabaseDriversMapping() into tFixedDrivers
   
   local tListA
   set the itemdelimiter to comma
   repeat for each item tItem in tFixedDrivers
      if tFilesA["Db" & word 1 of tItem] then
         put true into tListA[word 2 to -1 of tItem]
      end if
   end repeat

   return tListA
end oxtSBMobileDatabaseDriversFromFolder

private function oxtSBMobileDatabaseDriversList pPlatform
   -- Since the mobile Runtime folders don't have Externals.txt, 
   -- just check which DB drivers are available from the fixed list
   local tPlatformFolder
   put oxtSBPlatformToRuntimeFolderName(pPlatform) into tPlatformFolder
   
   local tListA
   
   local tTargetFolder
   put oxtEnvironmentRuntimePath() & slash & tPlatformFolder into tTargetFolder
   union tListA with oxtSBMobileDatabaseDriversFromFolder(tTargetFolder)
   
   put oxtEnvironmentUserRuntimePath() & slash & tPlatformFolder into tTargetFolder
   union tListA with oxtSBMobileDatabaseDriversFromFolder(tTargetFolder)
   
   -- OXT-Beyond: and the runtime pack's, when the build takes its runtime
   -- from the pack (oxtSBRuntimeRootFor)
   if oxtSBRuntimeRootFor(tPlatformFolder) is not oxtEnvironmentRuntimePath() then
      put oxtSBRuntimeRootFor(tPlatformFolder) & slash & tPlatformFolder into tTargetFolder
      union tListA with oxtSBMobileDatabaseDriversFromFolder(tTargetFolder)
   end if
   
   return the keys of tListA
end oxtSBMobileDatabaseDriversList

function oxtSBDatabaseDriversList pPlatform
   -- OXT-Beyond: the web engine has its database driver in itself
   if pPlatform is "Emscripten" then
      return oxtSBEmscriptenDatabaseDriversList()
   end if
   
   if not oxtEnvironmentIsInstalled() then
      return oxtSBDatabaseDriversBuildList(pPlatform)
   end if
   
   switch pPlatform
      case "MacOSX"
      case "Linux"
      case "Windows"
         return oxtSBDesktopDatabaseDriversList(pPlatform)
      case "iOS"
      case "Android"
         return oxtSBMobileDatabaseDriversList(pPlatform)
      default 
         return empty
   end switch
end oxtSBDatabaseDriversList

-- Inclusions that are or require binary blobs from the 
-- Runtime folder
function oxtSBBuiltinInclusions pPlatform
   # AL-2105-03-05: [[ Bug 14813 ]] Use array key method to ignore duplicates
   local tPath,tSave,tLibrariesA,tBtn,tExternals
   -- rev externals
   get oxtSBExternalsList(pPlatform)
   repeat for each line tLine in it
      put empty into tLibrariesA[tLine]
   end repeat

   if pPlatform is not "emscripten" then
   put empty into tLibrariesA["SSL & Encryption"]
      put empty into tLibrariesA["Revolution Zip"]
   end if
   
   if "Browser" is among the keys of tLibrariesA then
      put empty into tLibrariesA["Browser (CEF)"]
   end if

   return the keys of tLibrariesA
end oxtSBBuiltinInclusions

function oxtSBLcextFileIsZipArchive pFile, @rError
   open file pFile for binary read
   if the result is empty then
      read from file pFile for 4 bytes
      close file pFile
   end if
   if it is empty then
      put "could not open external -" && pFile into rError
      return false
   end if
   
   return byte 1 of it is "P" and byte 2 of it is "K" and \ 
         byte 3 of it is numToByte(3) and byte 4 of it is numToByte(4)
end oxtSBLcextFileIsZipArchive

function oxtSBLcextExternalHasFolder pExternal, pPlatform
   local tContents, tFolder
   put oxtSBPlatformToRuntimeFolderName(pPlatform) into tFolder
   
   oxtZipOpenArchive pExternal, "read"
   if the result is empty then
      put oxtZipEnumerateItems(pExternal) into tContents
      filter tContents with tFolder & "/*"
   end if
   return tContents is not empty
end oxtSBLcextExternalHasFolder

function revSBLcextFileIsMobileExternal pFile, pPlatform
   local tError
   return oxtSBLcextFileIsZipArchive(pFile, tError) and \
         oxtSBLcextExternalHasFolder(pFile, pPlatform)
end revSBLcextFileIsMobileExternal

private function __FilterExternalsForMobile pList, pPlatform
   local tLcext
   filter pList with "*.lcext" into tLcext
   
   local tLcextd
   filter pList with "*.lcextd/" into tLcextd
   
   local tList, tError
   repeat for each line tLine in tLcext
      -- look inside the lcext zip to see if the platform is supported (in any architecture)
      if revSBLcextFileIsMobileExternal(tLine, pPlatform) then
         if tList is empty then
            put tLine into tList
         else
            put return & tLine after tList
         end if
      end if
   end repeat
   
   repeat for each line tLine in tLcextd
      if there is a folder (tLine & pPlatform) then
         delete the last char of tLine
         if tList is empty then
            put tLine into tList
         else
            put return & tLine after tList
         end if
      end if
   end repeat
   
   return tList
end __FilterExternalsForMobile

-- filter file (and folder!) list by expected file extension
private function __FilterExternalsForDesktop pList, pPlatform
   local tExtension
   switch pPlatform
      case "MacOSX" 
         -- .bundles are folders
         put "bundle/" into tExtension
         break
      case "Windows"
         put "dll" into tExtension
         break
      case "Linux"
         put "so" into tExtension
         break
   end switch
   filter pList with "*." & tExtension
   
   return pList
end __FilterExternalsForDesktop

function revSBExternalNameFromFile pPlatform, pFile
   local tName
   set the itemdel to "."
   put item 1 of pFile into tName
   
   local tArch
   __ExternalArchitecture pPlatform, tName, tArch
   
   return tName
end revSBExternalNameFromFile

-- This is currently just used for externals that are present in the
-- 'Ext' folder in the app bundle or equivalent
local sExternalsLocationA
function revSBAdditionalExternalsList pPlatform
   if sExternalsLocationA[pPlatform] is empty then
      local tFolders
      put revSBAdditionalExternalFolders() into tFolders
      
      -- For these externals we have to go by the file extensions that exist
      -- to check if the platform is supported
      repeat for each line tFolder in tFolders
         local tExternalFolder
         repeat for each line tExternalFolder in folders(tFolder)
            if tExternalFolder begins with "." then next repeat
            
            if there is a file (tFolder & slash & tExternalFolder & slash & "ide_only") then
               next repeat
            end if
            
            local tContents
            put __EnumerateFolder(tFolder & slash & tExternalFolder, tFolder & slash & tExternalFolder & slash, false) into tContents
            
            local tRawList
            switch pPlatform
               case "ios"
               case "android"
                  put __FilterExternalsForMobile(tContents, pPlatform) into tRawList
                  break
               case "windows"
               case "macosx"
               case "linux"
                  put __FilterExternalsForDesktop(tContents, pPlatform) into tRawList
                  break
               default
                  put empty into tRawList
                  break
            end switch
            
            split tRawList by return
            set the itemdelimiter to "."
            set the linedelimiter to slash
            repeat for each element tExtPath in tRawList
               local tExtension, tExternalName
               put item -1 of line -1 of tExtPath into tExtension
               put item 1 to -2 of line -1 of tExtPath into tExternalName
               
               set the itemDelimiter to comma
               local tArchitectures
               if pPlatform is among the items of kAdditionalTargets then
                  put pPlatform into tArchitectures
               else
                  __ExternalArchitecture pPlatform, tExternalName, tArchitectures
               end if
               
               local tArchitecture
               repeat for each item tArchitecture in tArchitectures
                  put tExtPath into sExternalsLocationA[pPlatform][tExternalName][tArchitecture]
               end repeat
               
               set the itemDelimiter to "."
            end repeat
            set the linedelimiter to return
         end repeat
      end repeat
   end if
   return the keys of sExternalsLocationA[pPlatform]
end revSBAdditionalExternalsList

-- Ensure the name used for platforms is consistent
constant kMacPlatform = "MacOSX"
constant kWindowsPlatform = "Windows"
constant kLinuxPlatform = "Linux"
constant kiOSPlatform = "iOS"
constant kAndroidPlatform = "Android"
constant kEmscriptenPlatform = "Emscripten"

function revSBAllPlatforms
   return kMacPlatform & comma & \
         kWindowsPlatform & comma & \
         kLinuxPlatform & comma & \
         kiOSPlatform & comma & \
         kAndroidPlatform & comma & \
         kEmscriptenPlatform
end revSBAllPlatforms

function revSBAllDesktopPlatforms
   return kMacPlatform & comma & \
         kWindowsPlatform & comma & \
         kLinuxPlatform
end revSBAllDesktopPlatforms

function revSBAllMobilePlatforms
   return kiOSPlatform & comma & \
         kAndroidPlatform
end revSBAllMobilePlatforms

function revSBNormalizePlatforms pOS, pPlatforms
   local tPlatformList
   if pOS is empty then
      if pPlatforms contains "mobile" then
         put revSBAllMobilePlatforms() & comma after tPlatformList
      end if
      if pPlatforms contains "desktop" or pPlatforms contains "server" then
         put revSBAllDesktopPlatforms() & comma after tPlatformList
      end if
   else
      if pOS contains "mac" then
         put kMacPlatform & comma after tPlatformList
      end if
      if pOS contains "win" then
         put kWindowsPlatform & comma after tPlatformList
      end if
      if pOS contains "linux" then
         put kLinuxPlatform & comma after tPlatformList
      end if
      if pOS contains "ios" then
         put kiOSPlatform & comma after tPlatformList
      end if
      if pOS contains "android" then
         put kAndroidPlatform & comma after tPlatformList
      end if
      if pOS contains "html5" then
         put kEmscriptenPlatform & comma after tPlatformList
      end if
   end if
   if tPlatformList is empty then
      put revSBAllPlatforms() into tPlatformList
   else
      delete char -1 of tPlatformList
   end if
   return tPlatformList
end revSBNormalizePlatforms

private command addToList pElement, @xArray
   put pElement into xArray[the number of elements in xArray + 1]
end addToList

private function revSBAvailableWidgets
   return revSBAvailableExtensions("widget")
end revSBAvailableWidgets

private function revSBAvailableLibraries
   return revSBAvailableExtensions("library")
end revSBAvailableLibraries

-- LCB Extensions
private function revSBAvailableExtensions pType
   local tExtensions, tInclusions
   put oxtIDEExtensions(pType, "installed") into tExtensions
   repeat for each key tID in tExtensions
      local tExtension, tOS, tPlatforms
      put tExtensions[tID]["os"] into tOS
      put tExtensions[tID]["platforms"] into tPlatforms
      if tOS is empty and tPlatforms is empty then
         -- LCB extensions are available on all platforms by default
         put revSBAllPlatforms() into tExtension["platforms"]
      else
         put revSBNormalizePlatforms(tOS, tPlatforms) into tExtension["platforms"]
      end if
      put pType into tExtension["type"]
      put tExtensions[tID]["title"] into tExtension["title"]
      put tID into tExtension["id"]
      addToList tExtension, tInclusions
   end repeat
   return tInclusions
end revSBAvailableExtensions

private command __InitialiseScriptLibraries
   local tLibraries
   put __ScriptLibraries() into tLibraries
   repeat for each line tLine in tLibraries
      revSBAddAvailableLibrary oxtSBStackNameFromScriptLibraryName(tLine), tLine
   end repeat
end __InitialiseScriptLibraries

private function __AvailableScriptLibraries
   if sScriptLibraries is not an array then
      __InitialiseScriptLibraries
   end if
   return sScriptLibraries
end __AvailableScriptLibraries

command revSBAddAvailableLibrary pID, pTitle, pSettingsA
   local tLibrary
   put pID into tLibrary["id"]
   put pTitle into tLibrary["title"]
   put pSettingsA into tLibrary["settings"]
   put "script library" into tLibrary["type"]
   
   -- liburl and the datagrid are supported on all platforms
   -- until we have meta data associated with each lib (that includes platforms supported)
   -- just handle the special cases directly 
   if pTitle is among the items of "Internet,DataGrid" then
      put revSBAllPlatforms() into tLibrary["platforms"]
   else
      put revSBAllDesktopPlatforms() & comma & \
            revSBAllMobilePlatforms() into tLibrary["platforms"]
   end if
   
   addToList tLibrary, sScriptLibraries
end revSBAddAvailableLibrary

constant kResources = "Cursors|cursors,Answer Dialog|answerDialog,Ask Dialog|askDialog,Brushes|brushes,Magnify|magnify,PDF Printer|pdfPrinter,Print Dialogs|revolutionPrintDialogs"
private function revSBAvailableResources
   local tInclusions, tResources
   put kResources into tResources
   split tResources by "," and "|"
   
   repeat for each key tTitle in tResources
      local tInclusion
      put tResources[tTitle] into tInclusion["id"]
      put tTitle into tInclusion["title"]
      put "resource" into tInclusion["type"]
      put revSBAllDesktopPlatforms() into tInclusion["platforms"]
      if tTitle is "PDF Printer" then
         put comma & kiOSPlatform & comma & kAndroidPlatform after tInclusion["platforms"]
      end if
      addToList tInclusion, tInclusions
   end repeat
   return tInclusions
end revSBAvailableResources

-- Additional in-IDE external paths can be added here
private function revSBAdditionalExternalFolders
   return oxtEnvironmentExtPath()
end revSBAdditionalExternalFolders

-- Use the specified getter to fetch all the data about the inclusions
-- of the given type for each platform.
-- pGetter must take the platform as an argument.
private function revSBAvailablePerPlatformInclusions pGetter, pType
   local tList, tInclusions
   repeat for each item tPlatform in revSBAllPlatforms()
      local tPlatformList
      dispatch function pGetter to me with tPlatform 
      put the result into tPlatformList
      
      repeat for each line tTitle in tPlatformList
         if tList[tTitle] is empty then
            local tInclusion
            put tTitle into tInclusion["id"]
            put tTitle into tInclusion["title"]
            put pType into tInclusion["type"]
            put tPlatform into tInclusion["platforms"]
            put tInclusion into tList[tTitle]
         else
            put comma & tPlatform after tList[tTitle]["platforms"]
         end if
      end repeat
   end repeat
   
   repeat for each element tInclusion in tList
      addToList tInclusion, tInclusions
   end repeat
   
   return tInclusions
end revSBAvailablePerPlatformInclusions

private function revSBAdditionalExternals
   return revSBAvailablePerPlatformInclusions("revSBAdditionalExternalsList", "external")
end revSBAdditionalExternals

private function revSBAvailableBuiltinInclusions
   return revSBAvailablePerPlatformInclusions("oxtSBBuiltinInclusions", "inclusion")
end revSBAvailableBuiltinInclusions

private function revSBAvailableDatabaseDrivers
   return revSBAvailablePerPlatformInclusions("oxtSBDatabaseDriversList", "database driver")
end revSBAvailableDatabaseDrivers

/**
Summary: Returns an array of inclusions in the order of their titles

pInclusions: A numerically keyed array of inclusions, as
oxtSBAvailableInclusions returns.

Returns: The same elements, keyed 1 to N in the alphabetical order of their
"title" (ignoring case), then of their "type" and "id", so that two runs
list them in the same order.

Description:
OXT-Beyond: oxtSBAvailableInclusions collects the extensions with
`repeat for each`, so their order followed the order the extensions were
loaded in and changed from run to run. The Standalone Settings' Inclusions
pane shows its rows in this order; what it saves does not depend on it.
*/
function oxtSBInclusionsByTitle pInclusions
   local tLines, tLine, tIndex, tSorted, tCount
   repeat for each key tIndex in pInclusions
      put pInclusions[tIndex]["title"] & tab & pInclusions[tIndex]["type"] \
            & tab & pInclusions[tIndex]["id"] & tab & tIndex & return after tLines
   end repeat
   delete the last char of tLines
   set the itemDelimiter to tab
   -- each sort is stable, so the last one decides first
   sort lines of tLines ascending numeric by item -1 of each
   sort lines of tLines ascending text by item -2 of each
   sort lines of tLines ascending text by item -3 of each
   sort lines of tLines ascending text by item 1 to -4 of each
   put 0 into tCount
   repeat for each line tLine in tLines
      add 1 to tCount
      put pInclusions[item -1 of tLine] into tSorted[tCount]
   end repeat
   return tSorted
end oxtSBInclusionsByTitle

/**
Summary: Returns an array of available inclusions

Returns: A numerically keyed array.
Each element is an array with the following keys:
- "title" : The display name of the extension
- "type" : One of "widget", "library", "external", "script library", "inclusion", "database driver"
- "platforms" : A comma-delimited list of the available platforms
- "id" : A unique identifier for the inclusion. This is used to actually find the resource
when including in a standalone. Where the id is the same as the title, it is expected
that the mapping is resolved later on.
*/
function oxtSBAvailableInclusions
   local tInclusions
   repeat for each element tInclusion in revSBAvailableWidgets()
      addToList tInclusion, tInclusions
   end repeat
   
   repeat for each element tInclusion in revSBAvailableLibraries()
      addToList tInclusion, tInclusions
   end repeat
   
   repeat for each element tInclusion in __AvailableScriptLibraries()
      addToList tInclusion, tInclusions
   end repeat
   
   repeat for each element tInclusion in revSBAvailableDatabaseDrivers()
      addToList tInclusion, tInclusions
   end repeat
   
   repeat for each element tInclusion in revSBAvailableBuiltinInclusions()
      addToList tInclusion, tInclusions
   end repeat
   
   repeat for each element tInclusion in revSBAvailableResources()
      addToList tInclusion, tInclusions
   end repeat
   
   repeat for each element tInclusion in revSBAdditionalExternals()
      addToList tInclusion, tInclusions
   end repeat
   
   return tInclusions
end oxtSBAvailableInclusions

private command inclusionKeyAndIdentifier pElement, @rKey, @rId
   switch pElement["type"]
      case "widget"
      case "library"
         put "extensions" into rKey
         put pElement["id"] into rId
         break
      case "script library"
         put "scriptLibraries" into rKey
         put pElement["title"] into rId
         break
      case "external"
         put "externals" into rKey
         put pElement["id"] into rId
         break
      case "database driver"
         put "databaseDrivers" into rKey
         put pElement["id"] into rId
         break
      case "resource"
         put pElement["id"] into rKey
         put true into rId
         break
         -- at the moment all other inclusions go through the scriptLibraries key
      case "inclusion"
         put "scriptLibraries" into rKey
         put pElement["id"] into rId
         break
   end switch
end inclusionKeyAndIdentifier

command oxtSBUpdateInclusions pInclusions, pExclusions, pStackName
   local tSettingsKey, tIdentifier, tNewSettings
   
   -- first remove all exclusions
   repeat for each element tElement in pExclusions
      inclusionKeyAndIdentifier tElement, tSettingsKey, tIdentifier
      set the cRevStandaloneSettings[tSettingsKey] of stack pStackName to empty
   end repeat
   
   -- now add all inclusions
   repeat for each element tElement in pInclusions
      inclusionKeyAndIdentifier tElement, tSettingsKey, tIdentifier
      
      if tNewSettings[tSettingsKey] is empty then
         put tIdentifier into tNewSettings[tSettingsKey]
      else
         put return & tIdentifier after tNewSettings[tSettingsKey]
      end if
   end repeat
   
   repeat for each key tKey in tNewSettings
      set the cRevStandaloneSettings[tKey] of stack pStackName to tNewSettings[tKey]
   end repeat
end oxtSBUpdateInclusions

function oxtSBInclusionToMobileKey pName, pType, pPlatform
   local tToInclude
   switch pName
      case "pdfPrinter"
         put "revpdfprinter" into tToInclude
         break
      case "SSL & Encryption"
         put "revsecurity" into tToInclude
         break
      default
         switch pType
            case "database driver"
               local tDBDriverID, tDBDrivers
               put oxtSBDatabaseDriversMapping() into tDBDrivers
               put "db" & word 1 of item itemOffset(pName, tDBDrivers) of tDBDrivers into tToInclude
               break
            case "external"
            default
               local tExternals
               put oxtSBExternalsMapping() into tExternals
               put word 1 of item itemOffset(pName, tExternals) of tExternals into tToInclude
               break
         end switch
         break
   end switch
   
   if tToInclude is not empty then
      return pPlatform & ",include" && tToInclude 
   end if
   
   return empty
end oxtSBInclusionToMobileKey

-- Mobile standalone builders need to use this to convert from new inclusion settings
command oxtSBConvertSettingsForPlatform @xSettings, pPlatform
   -- Sanitise the list of externals and route through copy files mechanism
   local tAvailableExternals
   put revSBAdditionalExternalsList(pPlatform) into tAvailableExternals
   repeat for each line tLine in xSettings["externals"]
      if tLine is among the lines of tAvailableExternals then
         appendToStringList "!" & tLine, xSettings["files"]
      end if
   end repeat
   
   -- Convert from desktop specific keys to mobile
   if xSettings["pdfPrinter"] then
      put "true" into xSettings[oxtSBInclusionToMobileKey("pdfPrinter", "", pPlatform)]
   end if
   
   repeat for each line tLine in xSettings["databaseDrivers"]
      put "true" into xSettings[oxtSBInclusionToMobileKey(tLine, "database driver", pPlatform)]
   end repeat
   
   repeat for each line tLine in xSettings["scriptLibraries"]
      put "true" into xSettings[oxtSBInclusionToMobileKey(tLine, "external", pPlatform)]
   end repeat
end oxtSBConvertSettingsForPlatform

function oxtSBIncludedExternalPath pTarget, pName
   local tPlatform
   put oxtSBTargetToPlatform(pTarget) into tPlatform
   
   if sExternalsLocationA[tPlatform] is empty then
      get oxtSBExternalsList(tPlatform)
   end if
   
   local tArchitecture
   if tPlatform is among the items of kAdditionalTargets then
      put tPlatform into tArchitecture
   else
      put __TargetArchitecture(pTarget) into tArchitecture
   end if
   
   return sExternalsLocationA[tPlatform][pName][tArchitecture]
end oxtSBIncludedExternalPath

private command __ResolveIncludedExternal pTarget, @xFiles, @rHasResources
   local tHasResources
   put false into tHasResources
   
   -- Added to support Ext inclusion
   if xFiles begins with "!" then
      
      local tExtPath
      put oxtSBIncludedExternalPath(pTarget, char 2 to -1 of xFiles) into tExtPath
      -- if the file prefixed with ! was not a named external, treat normally
      if tExtPath is not empty then
         put tExtPath into xFiles
         
         set the itemDelimiter to slash
         
         local tResources
         put item 1 to -2 of tExtPath & slash & "resources" into tResources
         if there is a folder tResources then
            local tContents
            put __EnumerateFolder(tResources, tResources & slash, false) into tContents
            
            local tPlatform
            put oxtSBTargetToPlatform(pTarget) into tPlatform
            if tPlatform is not "iOS" then
               -- remove nib files as we don't need them on anything but iOS
               filter tContents without "*.nib"
            end if
            
            if tContents is not empty then
               appendToStringList tContents, xFiles
               put true into tHasResources
            end if
         end if
         
      end if
   end if
   put tHasResources into rHasResources
end __ResolveIncludedExternal

command oxtSBResolveCopyFilesList pBaseFolder, pTarget, pSettings, @rFileData
   local tComputedFileData
   put pSettings["files_computed"] into tComputedFileData
   
   set the itemDelimiter to slash
   repeat for each line tFile in pSettings["files"]
      local tResolvedFile, tHasResources
      __ResolveIncludedExternal pTarget, tFile, tHasResources
      
      -- tFile may now list multiple files if it was an external with a resources directory
      repeat for each line tResolvedFile in tFile
         local tDataA, tFlattenStructure
         
         if tResolvedFile ends with "/" then
            delete char -1 of tResolvedFile
         end if
         
         if the last item of tResolvedFile is "*" then
            delete the last item of tResolvedFile
         end if
         
         local tIsAbsolute, tName, tRelative
         put tResolvedFile begins with "/" or char 2 to 3 of tResolvedFile is ":/" into tIsAbsolute
         
         # A file keeps its place relative to the stack's folder when it is
         # inside that folder, whether its path is relative or absolute (Bug 19002)
         put empty into tRelative
         if not tIsAbsolute then
            put tResolvedFile into tRelative
         else if tResolvedFile begins with (pBaseFolder & slash) then
            put char ((the number of chars of pBaseFolder) + 2) to -1 of tResolvedFile into tRelative
         end if

         # Flatten structure of external resources, and of files outside the
         # stack's folder (an absolute path elsewhere, or "../shared/data.txt",
         # which would otherwise be copied outside the standalone)
         if tHasResources or tRelative is empty or tRelative begins with "../" \
               or "/../" is in (slash & tRelative) then
            put item -1 of tResolvedFile into tDataA["name"]
         else
            put tRelative into tDataA["name"]
         end if
         
         if not tIsAbsolute then
            put pBaseFolder & slash before tResolvedFile
         end if
         put tResolvedFile into tDataA["resolved"]
         
         addToList tDataA, tComputedFileData
      end repeat
   end repeat
   put tComputedFileData into rFileData
end oxtSBResolveCopyFilesList

private command addToStringList pAppend, pValue, @xList
   if pValue is among the lines of xList then
      exit addToStringList
   end if
   
   if xList is empty then
      put pValue into xList
   else if pAppend then
      put return & pValue after xList
   else
      put pValue & return before xList
   end if
end addToStringList

private command appendToStringList pValue, @xList
   addToStringList true, pValue, xList
end appendToStringList

private command prependToStringList pValue, @xList
   addToStringList false, pValue, xList
end prependToStringList

-- OXT-Beyond: the handlers of the IDE's libraries have names that begin with
-- "oxt" (oxtCopyFile). They answer to the names they had before too, that
-- began with "rev", because the library has the line
--
--    alias "rev*" for "oxt*"
--
-- The engine of a standalone can be an earlier one, that doesn't know this
-- line and has no externals with the new names: LiveCode Community 9.6.3's,
-- which Android apps have unless their settings say otherwise, or that of an
-- earlier runtime for another platform. So a standalone gets the library with
-- the names from before, as in every earlier version, and it answers to the
-- new ones as well where the engine knows the line.
local sStandaloneLibrariesA

-- The file of the library pStackName that goes into a standalone: its own, or
-- a copy with the names from before
function oxtSBStandaloneLibraryFile pStackName
   local tFile, tScript, tCopy
   put the effective filename of stack pStackName into tFile
   if not (tFile ends with ".livecodescript") then return tFile
   put textDecode(url ("binfile:" & tFile), "UTF-8") into tScript
   replace numToChar(13) & return with return in tScript
   if __LibraryAlias("rev", "oxt") is not among the lines of tScript then return tFile
   
   put sStandaloneLibrariesA[tFile] into tCopy
   if tCopy is empty then
      put the tempname into tCopy
      put tCopy into sStandaloneLibrariesA[tFile]
   end if
   put replaceText(tScript, "\boxt(?=[A-Z]|db_)", "rev") into tScript
   replace __LibraryAlias("rev", "oxt") with __LibraryAlias("oxt", "rev") in tScript
   put textEncode(tScript, "UTF-8") into url ("binfile:" & tCopy)
   if the result is not empty then
      throw "Standalone: could not write a copy of the library" && pStackName & ":" && the result
   end if
   return tCopy
end oxtSBStandaloneLibraryFile

private function __LibraryAlias pOther, pName
   return "alias" && quote & pOther & "*" & quote && "for" && quote & pName & "*" & quote
end __LibraryAlias

-- After a build: the copies are of no use any more
command oxtSBDeleteStandaloneLibraryFiles
   local tCopy
   repeat for each element tCopy in sStandaloneLibrariesA
      if there is a file tCopy then delete file tCopy
   end repeat
   put empty into sStandaloneLibrariesA
end oxtSBDeleteStandaloneLibraryFiles

private command __LoadStackOnStartup pStackName, @xAuxStackFiles, @xStartupScript, @xGeneratedStartupScript
   appendToStringList oxtSBStandaloneLibraryFile(pStackName), xAuxStackFiles
   appendToStringList "revInternal__LoadLibrary" && quote & pStackName & quote, xStartupScript
   
   -- allow libraries to generate some additional startup script
   dispatch "extensionStartupScript" to stack pStackName
   if it is "handled" then
      appendToStringList the result, xGeneratedStartupScript
   end if
end __LoadStackOnStartup

private command __AddModuleSources pExtension, pInstallFolder, pTargetFolder, @xSettingsA
   if not oxtEnvironmentEditionProperty("open_source_required") then
      exit __AddModuleSources
   end if
   -- Include main source file, if present
   local tSourceFileData, tSourceFile
   put oxtIDEExtensionProperty(pExtension, "source_file") \
         into tSourceFile
   if there is a file tSourceFile then
      put pInstallFolder & slash & tSourceFile into tSourceFileData["resolved"]
      put pTargetFolder & slash & tSourceFile into tSourceFileData["name"]
      addToList tSourceFileData, xSettingsA["files_computed"]
   end if
   
   -- Include support source files in standalone, if present
   local tSupportFiles
   put oxtIDEExtensionProperty(pExtension, "support_files") \
         into tSupportFiles
   repeat for each line tLine in tSupportFiles
      local tSupportFileData
      put pInstallFolder & slash & tLine into tSupportFileData["resolved"]
      put pTargetFolder & slash & tLine into tSupportFileData["name"]
      addToList tSupportFileData, xSettingsA["files_computed"]
   end repeat
end __AddModuleSources

command oxtSBUpdateSettingsForExtensions pTarget, @xSettingsA
   local tLoadIndex, tDependencyOrder
   put oxtIDEExtensionsOrderByDependency(xSettingsA["extensions"]) \
         into tDependencyOrder
   
   repeat for each line tExtension in tDependencyOrder
      add 1 to tLoadIndex
      
      local tTargetResourceFolder
      put "extension" & tLoadIndex into tTargetResourceFolder
      
      local tExtensionData
      put tExtension into tExtensionData["id"]
      
      local tInstallFolder
      put oxtIDEExtensionProperty(tExtension, "install_path") \
            into tInstallFolder
      
      __AddModuleSources tExtension, tInstallFolder, tTargetResourceFolder, \
            xSettingsA
      
      local tResourcesFolder
      put oxtIDEExtensionProperty(tExtension, "install_path") & \
            slash & "resources" into tResourcesFolder
      if there is a folder tResourcesFolder then
         local tContents
         put __EnumerateFolder(tResourcesFolder, "", true) into tContents
         repeat for each line tLine in tContents
            local tFileData
            put tResourcesFolder & slash & tLine into tFileData["resolved"]

            -- __EnumerateFolder list folders and we only want to add files
            if there is a folder tFileData["resolved"] then
               next repeat
            end if

            put tTargetResourceFolder & slash & tLine into tFileData["name"]
            addToList tFileData, xSettingsA["files_computed"]
         end repeat
         
         # Add resource mappings to the deploy params
         local tPlatform
         put oxtSBTargetToPlatform(pTarget) into tPlatform
         
         oxtSBAddLibraryMapping tPlatform, tExtension & slash & "resources", \
               tTargetResourceFolder, xSettingsA
      end if
      put tExtensionData into xSettingsA["extensions_computed"][tLoadIndex]
   end repeat
end oxtSBUpdateSettingsForExtensions

constant kMappingSeparator = ":"
command oxtSBAddLibraryMapping pPlatform, pName, pLocation, @xSettingsA
   local tMapping
   put pName & kMappingSeparator & "./" & pLocation into tMapping
   appendToStringList tMapping, xSettingsA[pPlatform & ",library"]
end oxtSBAddLibraryMapping

command oxtSBUpdateDeployParams pStack, pTarget, pStandaloneSettings, @xDeployParams
   local tModules, tAuxiliaryStackfiles, tStartupScript
   local tGeneratedStartupScript, tExternals, tLibraryMapping
   
   # AL-2015-02-04: [[ Standalone Resources ]] Add (universal) external names to the deploy parameters
   put pStandaloneSettings["externals"] into tExternals
   
   oxtSBAddInclusion "Common", "scriptLibraries", pStandaloneSettings
   
   if pStandaloneSettings["includeProfiles"] is not empty then 
      oxtSBAddInclusion "Profiles", "scriptLibraries", pStandaloneSettings
   end if
   
   -- auxiliary_stackfiles key might not be empty
   put pStandaloneSettings["auxiliary_stackfiles"] into tAuxiliaryStackfiles
   
   if pTarget is not "emscripten" then
      appendToStringList "revInternal_SetJAVA_HOME", tStartupScript
   end if
   
   if pStandaloneSettings["jarFiles"] is not empty then
      appendToStringList "revInternal_SetCLASSPATH", tStartupScript
   end if
   
   # AL-2015-04-12: [[ Standalone Extensions ]] Add chosen extensions to the standalone inclusions
   # AL-2015-07-21: [[ Standalone Extensions ]] Automatically include dependecies, and load in order
   local tValidExtensionsA
   repeat for each element tExtensionDataA in pStandaloneSettings["extensions_computed"]
      local tExtensionFileDataA
      put oxtIDEExtensionFileData(tExtensionDataA["id"]) into tExtensionFileDataA
      if tExtensionFileDataA["type"] is "lcb" then
         appendToStringList tExtensionFileDataA["file"], tModules
      else if tExtensionFileDataA["type"] is "lcs" then
         __LoadStackOnStartup tExtensionDataA["id"], tAuxiliaryStackFiles, tStartupScript, tGeneratedStartupScript
      else
         oxtStandaloneAddWarning "Extension" && tExtensionDataA["id"] && "not found"
      end if
   end repeat
   
   # Add resource mappings to the deploy params
   local tPlatform
   put oxtSBTargetToPlatform(pTarget) into tPlatform
   put pStandaloneSettings[tPlatform & ",library"] into tLibraryMapping
   
   local tLibraryStack, tIncludeDataGrid
   repeat for each line tLibrary in pStandaloneSettings["scriptLibraries"]
      -- Special-case data grid at the moment, as it is not initialised 
      -- using extensionInitialize
      if tLibrary is "DataGrid" then
         if the cDisableDataGrid of stack "revPreferences" is true then -- don't load datagrid libs if it's disabled (tperry 13-4-24)
            put false into tIncludeDataGrid
         else
            put true into tIncludeDataGrid
         end if
         next repeat
      end if
      # AL-2015-03-05: [[ Bug 14813 ]] Transform script library display name to stack name at deploy time
      put oxtSBStackNameFromScriptLibraryName(tLibrary) into tLibraryStack
      if there is a stack tLibraryStack then
         __LoadStackOnStartup tLibraryStack, tAuxiliaryStackFiles, tStartupScript, tGeneratedStartupScript
      end if
   end repeat
   
   local tLoadedLibraries
   put revInternal__ListLoadedLibraries() into tLoadedLibraries
   split tLoadedLibraries by return as set
   
   repeat for each line tLibrary in pStandaloneSettings["externals"]
      -- check if there are any supporting libraries for the external and add
      local tExtPath
      put oxtSBIncludedExternalPath(pTarget, tLibrary) into tExtPath
      if tExtPath is not empty then
         set the itemDelimiter to slash
         delete the last item of tExtPath
         
         -- only include currently loaded libraries
         repeat for each key tLibrary in tLoadedLibraries
            if there is a stack tLibrary and the filename of stack tLibrary begins with tExtPath then
               __LoadStackOnStartup tLibrary, tAuxiliaryStackFiles, tStartupScript, tGeneratedStartupScript
            end if
         end repeat
      end if
   end repeat
   
   appendToStringList tGeneratedStartupScript, tStartupScript
   
   -- Make sure we include the initialisation library (at the top of the list) if needed
   if tAuxiliaryStackFiles is not empty then
      local tRevInitialisationLibrary
      put the effective filename of stack "revInitialisationLibrary" into tRevInitialisationLibrary
      local tInitScript
      put "insert the script of stack" && quote & "revInitialisationLibrary" & quote && "into back" into tInitScript
      prependToStringList tRevInitialisationLibrary, tAuxiliaryStackFiles
      prependToStringList tInitScript, tStartupScript
   end if
   
   if the cDisableDataGrid of stack "revPreferences" is true then
      -- data grids are disabled (tperry 13-4-24)
   else
      -- If the datagrid is used, then include the library as an aux stack
      if tIncludeDataGrid or "data grid templates" is in the subStacks of stack pStack and there is a stack "revDataGridLibrary" then
         oxtSBAddDataGridToAuxiliaryStackFiles tAuxiliaryStackFiles
      end if
   end if
   
   put tAuxiliaryStackFiles into xDeployParams["auxiliary_stackfiles"]
   put tStartupScript into xDeployParams["startup_script"]
   put tModules into xDeployParams["modules"]
   put tExternals into xDeployParams["externals"]
   put tLibraryMapping into xDeployParams["library"]
end oxtSBUpdateDeployParams

command oxtSBAddDataGridToAuxiliaryStackFiles @xAuxiliaryStackFiles
   if the cDisableDataGrid of stack "revPreferences" is true then exit oxtSBAddDataGridToAuxiliaryStackFiles
   local tStackFiles
   put the stackFiles of stack "revDataGridLibrary" into tStackFiles
   split tStackFiles by return and comma
   repeat for each key tStack in tStackFiles
      appendToStringList the effective filename of stack tStack, xAuxiliaryStackFiles
   end repeat
   appendToStringList the effective filename of stack "revDataGridLibrary", xAuxiliaryStackFiles
end oxtSBAddDataGridToAuxiliaryStackFiles

local sBuiltInInclusions

private command __InitialiseBuiltInInclusions
   oxtSBAddBuiltInInclusion "ios", "scriptLibraries", "Internet"
   oxtSBAddBuiltInInclusion "android", "scriptLibraries", "Internet"
end __InitialiseBuiltInInclusions

command oxtSBAddBuiltInInclusion pPlatform, pInclusionType, pInclusion
   put true into sBuiltInInclusions[pPlatform][pInclusionType][pInclusion]
end oxtSBAddBuiltInInclusion

command oxtSBOverrideBuiltInInclusion pPlatform, pInclusionType, pInclusion
   delete variable  sBuiltInInclusions[pPlatform][pInclusionType][pInclusion]
end oxtSBOverrideBuiltInInclusion

-- OXT-Beyond: whether a build may ask if a library that the platform has
-- built in is wanted all the same. Only the IDE's own "Save as Standalone
-- Application..." says so, for the time of its build: the window with the
-- question was hidden until now, so a script that builds has never been
-- stopped by it, and is not now
local sMayAskAboutInclusions

command oxtSBAskAboutInclusions pMayAsk
   put pMayAsk is true into sMayAskAboutInclusions
end oxtSBAskAboutInclusions

command oxtSBRemoveInclusions pStack, pPlatform, pConfirm, @xSettings
   local tName, tKey
   repeat for each key tKey in sBuiltInInclusions[pPlatform]
      repeat for each key tName in sBuiltInInclusions[pPlatform][tKey]
         
         local tInclude
         put xSettings["overrideInclusions"][tName] into tInclude
         -- OXT-Beyond: asked only about a library that was chosen. Without
         -- an answer it is left out, as it was when nobody saw the question
         if pConfirm and xSettings["overrideInclusions"][tName] is empty and \
               sMayAskAboutInclusions is true and lineOffset(tName, xSettings[tKey]) is not 0 then
            local tSilenceWarning
            put empty into tSilenceWarning
            dispatch "oxtConfirmInclusion" to stack "revStandaloneSettings" with tName, tInclude, tSilenceWarning
            
            if tSilenceWarning then
               local tOverride
               put xSettings["overrideInclusions"] into tOverride
               put tInclude into tOverride[tName]
               set the cRevStandaloneSettings["overrideInclusions"] of stack pStack to tOverride
               oxtIDESetEdited pStack
            end if
         end if
         
         if tInclude is not true then
            local tLineNo
            put lineOffset(tName, xSettings[tKey]) into tLineNo
            if tLineNo is not 0 then
               delete line tLineNo of xSettings[tKey]
            end if
         end if
      end repeat
   end repeat
end oxtSBRemoveInclusions

private command oxtSBListWidgetsOfStack pStack, @xWidgetKindsA
   local tNumCards, tNumWidgets, tKind
   put the number of cards of pStack into tNumCards
   repeat with tCard = 1 to tNumCards
      put the number of widgets of card tCard of pStack into tNumWidgets
      repeat with tWidget = 1 to tNumWidgets
         put the kind of widget tWidget of card tCard of pStack into tKind
         put "" into xWidgetKindsA[tKind]
      end repeat
   end repeat
end oxtSBListWidgetsOfStack

function oxtSBListWidgetsInUse pStack
   local tStackFilesList, tStacksList, tWidgetKindsA
   oxtSBGetStackFilesList pStack, tStackFilesList
   repeat for each line tStackFile in tStackFilesList
      put the short name of stack tStackFile & return \ 
            & the substacks of stack tStackFile into tStacksList
      repeat for each line tStack in tStacksList
         oxtSBListWidgetsOfStack the long id of stack tStack, tWidgetKindsA
      end repeat
   end repeat
   return the keys of tWidgetKindsA
end oxtSBListWidgetsInUse

function oxtSBSuppressDialogs
   if the environment is "development" then
      return oxtTestEnvironment()
   end if
   return true
end oxtSBSuppressDialogs

function oxtSBStandaloneOutputDirectory pName, pCount, pFolder, pPlatform, pMultiple
   # OK-2010-02-17: Bug 8608 - Deploying stack with trailing whitespace in name fails on Windows
   # because the folder created doesn't match the name passed to create folder command.
   local tFolderName
   put pName & pCount into tFolderName
   if the platform is "Win32" or pPlatform is "Windows" then
      put replaceText(tFolderName, "[ \t]+$", empty) into tFolderName
   end if
   
   local tDirectory
   if pMultiple then
      put pFolder & tFolderName & "/" & pPlatform & "/" into tDirectory
   else
      put pFolder & tFolderName & "/" into tDirectory
   end if
   return tDirectory
end oxtSBStandaloneOutputDirectory

command oxtSBAddInclusion pInclusion, pKey, @xSettings
   if pInclusion is among the lines of xSettings[pKey]  then
      exit oxtSBAddInclusion
   end if
   
   if xSettings[pKey] is not empty then put return after xSettings[pKey]
   put pInclusion after xSettings[pKey]
end oxtSBAddInclusion

local sDependencies
private command __InitialiseInclusionDependencies
   // CEF requires revbrowser
   oxtSBAddDependencyForInclusion "scriptLibraries", "Browser (CEF)", "scriptLibraries", "Browser"
   
   // Database drivers require revdb
   local tDBName
   repeat for each item tDatabaseDriver in oxtSBDatabaseDriversMapping()
      put word 2 to -1 of tDatabaseDriver into tDBName
      oxtSBAddDependencyForInclusion "databaseDrivers", tDBName, "scriptLibraries", "Database"
   end repeat
   
   // XMLRPC requires revxml
   oxtSBAddDependencyForInclusion "scriptLibraries", "XMLRPC", "scriptLibraries", "XML"
   
   -- OXT-Beyond: the Remote Client library writes its calls with the JSON
   -- Codec library and sends them with "post", to an https address as a
   -- rule. Ticked alone, or found alone, it could not make one call in a
   -- standalone (neville, openxtalk.org, 2026-12-28). On a phone and in a
   -- browser the engine itself posts, so libURL and revsecurity are for the
   -- desktop
   oxtSBAddDependencyForInclusion "extensions", kSBRemoteClientLibrary, "extensions", "com.livecode.library.jsoncodec"
   local tDesktops
   put kMacPlatform & comma & kWindowsPlatform & comma & kLinuxPlatform into tDesktops
   oxtSBAddDependencyForInclusion "extensions", kSBRemoteClientLibrary, "scriptLibraries", "Internet", tDesktops
   oxtSBAddDependencyForInclusion "extensions", kSBRemoteClientLibrary, "scriptLibraries", "SSL & Encryption", tDesktops
end __InitialiseInclusionDependencies

command oxtSBAddDependencyForInclusion pInclusionType, pInclusion, pDependencyType, pDependency, pPlatforms
   if pPlatforms is empty then
      put revSBAllPlatforms() into pPlatforms
   end if
   repeat for each item tPlatform in pPlatforms
      put true into sDependencies[pInclusionType][pInclusion][pDependencyType][pDependency][tPlatform]
   end repeat
end oxtSBAddDependencyForInclusion

command oxtSBRemoveDependencyForInclusion pInclusionType, pInclusion, pDependencyType, pDependency
   delete variable sDependencies[pInclusionType][pInclusion][pDependencyType][pDependency]
end oxtSBRemoveDependencyForInclusion

command oxtSBUpdateForDependencies pPlatform, pArchs, pSDK, @xSettings
   local tDependencies
   repeat for each key tDependentKey in sDependencies
      repeat for each key tDependent in sDependencies[tDependentKey]
         if tDependent is among the lines of xSettings[tDependentKey] then
            put sDependencies[tDependentKey][tDependent] into tDependencies
            repeat for each key tRequiredKey in tDependencies
               repeat for each key tRequired in tDependencies[tRequiredKey]
                  if tDependencies[tRequiredKey][tRequired][pPlatform] then
                     oxtSBAddInclusion tRequired, tRequiredKey, xSettings
                  end if
               end repeat
            end repeat
         end if
      end repeat
   end repeat
   
   -- Update the settings with any additional extension dependencies.
   -- OXT-Beyond: and for the extensions the chosen ones require, which go
   -- into the standalone with them (oxtSBUpdateSettingsForExtensions), so
   -- that their native code and Android settings go with them too:
   -- tsNetCompat ticked alone brought the curlxt module into a standalone
   -- without its curlxt library, and every call into it failed there
   -- (neville, openxtalk.org, 2026-12-08). The chosen ones come first, in
   -- their order, as before (oxtSBExtensionsWithRequired)
   repeat for each line tExtension in oxtSBExtensionsWithRequired(xSettings["extensions"])
      local tAndroidMetadataA
      put oxtIDEExtensionProperty(tExtension, "android") into tAndroidMetadataA
      repeat for each item tPermission in tAndroidMetadataA["permissions"]
         put true into xSettings["android,application permissions"][tPermission]
      end repeat
      repeat for each item tFeature in tAndroidMetadataA["features"]
         local tRequiredMetadata
         put tFeature & ".required" into tRequiredMetadata
         split tRequiredMetadata by "."
         put tAndroidMetadataA[tRequiredMetadata] into \
               xSettings["android,device capabilities"][tFeature]
      end repeat
      
      local tPlayVersion
      put tAndroidMetadataA["play"]["version"]into tPlayVersion
      repeat for each item tPlayDep in tAndroidMetadataA["play"]["deps"]
         appendToStringList tPlayDep & "-" & tPlayVersion, xSettings["android,play dependencies"]
      end repeat
      
      oxtSBUpdateExtensionCodeInclusions tExtension, pPlatform, pArchs, pSDK, xSettings
      oxtSBUpdatePerExtensionSettings tExtension, pPlatform, xSettings
   end repeat
end oxtSBUpdateForDependencies

-- OXT-Beyond: pExtensions (one a line, in their order), then each
-- extension they require that is not among them, directly or through
-- another (oxtIDEExtensionsOrderByDependency, which leaves the engine's
-- built-in modules out), each once
function oxtSBExtensionsWithRequired pExtensions
   local tList, tSeenA
   repeat for each line tExtension in pExtensions
      if tExtension is empty or tSeenA[tExtension] then next repeat
      put true into tSeenA[tExtension]
      put tExtension & return after tList
   end repeat
   repeat for each line tExtension in oxtIDEExtensionsOrderByDependency(pExtensions)
      if tExtension is empty or tSeenA[tExtension] then next repeat
      put true into tSeenA[tExtension]
      put tExtension & return after tList
   end repeat
   delete the last char of tList
   return tList
end oxtSBExtensionsWithRequired

-- Merge any settings under cRevStandaloneSettings[<ext id>]
command oxtSBUpdatePerExtensionSettings pExtension, pPlatform, @xSettings
   repeat for each key tKey in xSettings[pExtension]
      if xSettings[tKey] is not empty then
         put return & xSettings[pExtension][tKey] after xSettings[tKey]
      else
         put xSettings[pExtension][tKey] into xSettings[tKey]
      end if
   end repeat
end oxtSBUpdatePerExtensionSettings

command oxtSBEnsurePerExtensionSettings pPlatform, pSettings
   local tMissingA
   repeat for each line tExtension in pSettings["extensions"]
      local tInfoA, tRequiredForPlatform
      put oxtIDEExtensionStandaloneSettingsInfo(tExtension) into tInfoA
      repeat for each key tKey in tInfoA
         set the itemdelimiter to ","
         put (pPlatform is among the items of tInfoA[tKey]["required"]) \
               into tRequiredForPlatform
         
         if not tRequiredForPlatform then
            next repeat
         end if
         
         set the itemdelimiter to ";"
         repeat for each item tItem in tKey
            if pSettings[tExtension][tItem] is empty then
               addToList tInfoA[tKey]["label"], tMissingA[tExtension]
               exit repeat
            end if
         end repeat
      end repeat
   end repeat
   
   local tMissing
   repeat for each key tKey in tMissingA
      appendToStringList "Missing standalone settings for" && tKey & ":", tMissing
      repeat for each element tElement in tMissingA[tKey]
         appendToStringList tab & tElement, tMissing
      end repeat
   end repeat
   
   if tMissing is not empty then
      appendToStringList "Please set on standalone inclusions pane", tMissing
   end if
   return tMissing
end oxtSBEnsurePerExtensionSettings

command oxtSBUpdateExtensionCodeInclusions pExtension, pPlatform, pArchs, pSDK, @xSettings
   local tExtCodeFolder, tCodeFolders
   put oxtIDEExtensionProperty(pExtension, "install_path") & \
         slash & "code" into tExtCodeFolder
   
   put folders(tExtCodeFolder) into tCodeFolders
   filter tCodeFolders without ".*"
   
   repeat for each line tCodeFolder in tCodeFolders
      __UpdateSettingsFromCodeFolder tExtCodeFolder, tCodeFolder, pPlatform, pArchs, pSDK, xSettings
   end repeat
   
   if not oxtEnvironmentIsInstalled() and \
         tExtCodeFolder begins with oxtEnvironmentExtensionsPath() then
      -- include builds for other platforms
      local tPlatforms
      if pPlatform is "android" then
         repeat for each item tItem in pArchs
            appendToStringList pPlatform && tItem, tPlatforms
         end repeat
      else
         put pPlatform into tPlatforms
      end if
      
      repeat for each line tPlatform in tPlatforms
         local tNonNativeExtCodeFolder
         put oxtEnvironmentNonNativeBinariesPath(tPlatform, pSDK) & \
               "/packaged_extensions/" & pExtension & "/code" into tNonNativeExtCodeFolder
         if tNonNativeExtCodeFolder is not tExtCodeFolder and \
               there is a folder tNonNativeExtCodeFolder then
            put folders(tNonNativeExtCodeFolder) into tCodeFolders
            filter tCodeFolders without ".*"
            
            repeat for each line tCodeFolder in tCodeFolders
               __UpdateSettingsFromCodeFolder tNonNativeExtCodeFolder, tCodeFolder, pPlatform, pArchs, pSDK, xSettings
            end repeat
         end if
      end repeat
   end if
end oxtSBUpdateExtensionCodeInclusions

private command __UpdateSettingsFromCodeFolder pPath, pCodeFolderName, pPlatform, pArchs, pSDK, @xSettings
   local tFiles, tFolderPath
   put pPath & slash & pCodeFolderName into tFolderPath
   put files(tFolderPath) into tFiles
   filter tFiles without ".*"
   switch pCodeFolderName
      case "jvm-android"
         local tAndroidJarFiles, tAndroidAarFiles
         put tFiles into tAndroidJarFiles
         filter tAndroidJarFiles with "*.jar"
         put tFiles into tAndroidAarFiles
         filter tAndroidAarFiles with "*.aar"
         if pPlatform is "android" then
            repeat for each line tLine in tAndroidJarFiles
               appendToStringList tFolderPath & slash & tLine, xSettings["jarFiles"]
            end repeat
            repeat for each line tLine in tAndroidAarFiles
               appendToStringList tFolderPath & slash & tLine, xSettings["aarFiles"]
            end repeat
            if there is a file (tFolderPath & slash & "AndroidManifest.xml") then
               appendToStringList tFolderPath & slash & "AndroidManifest.xml", xSettings["androidManifests"]
            end if
         end if
         break
      case "jvm"
         repeat for each line tLine in tFiles
            appendToStringList tFolderPath & slash & tLine, xSettings["jarFiles"]
         end repeat
         break
      default
         replace comma with return in pArchs
         replace "-" with "_" in pArchs
         replace "i386" with "x86" in pArchs
         replace "x64" with "x86_64" in pArchs
         
         if pPlatform is "MacOSX" then
            put "mac" into pPlatform
         else if pPlatform is "Windows" then
            put "win32" into pPlatform
         end if
         
         if pPlatform is among the items of "mac,ios" then
            if the last char of pArchs is not return then
               put return after pArchs
            end if
            put "universal" after pArchs
         end if
         
         -- on iOS we first look for an exact SDK match for device and simulator
         -- then fallback to a universal binary covering both device and simulator
         -- then fallback to a universal binary compiled against an unknown SDK
         set the itemDelimiter to "-"
         if pPlatform is "ios" and item 3 of pCodeFolderName is not pSDK then
            repeat for each word  tOS in "iphoneos iphonesimulator"
               if pSDK begins with tOS then
                  delete char 1 to length(tOS) of pSDK
               end if
            end repeat
            if item 3 of pCodeFolderName is not empty and  \
                  item 3 of pCodeFolderName is not "sdk" & pSDK then
               break
            end if
         end if
         
         if item 2 of pCodeFolderName is pPlatform and \
               item 1 of pCodeFolderName is among the lines of pArchs then
            repeat for each line tLine in tFiles
               if tLine is empty then
                  next repeat
               end if
               appendToStringList tFolderPath & slash & tLine, xSettings["extension_code_resources"]
            end repeat
            
            if pPlatform is among the words of "mac ios" then
               local tFolders
               put folders(tFolderPath) into tFolders
               filter tFolders without ".*"
               repeat for each line tLine in tFolders
                  if tLine is empty then
                     next repeat
                  end if
                  appendToStringList tFolderPath & slash & tLine, xSettings["extension_code_resources"]
               end repeat
            end if
         end if
         break
   end switch
end __UpdateSettingsFromCodeFolder

command oxtSBSanitiseExternalsList pTarget, @xExternals
   local tAvailableExternals, tFixedExternals, tValidExternals, tPlatform
   put oxtSBTargetToPlatform(pTarget) into tPlatform
   put revSBAdditionalExternalsList(tPlatform) into tAvailableExternals
   put oxtSBExternalsMapping() into tFixedExternals
   split tFixedExternals by comma and space
   put the keys of tFixedExternals into tFixedExternals
   
   local tValid
   repeat for each line tAddedExternal in xExternals
      put false into tValid
      if tAddedExternal is among the lines of tAvailableExternals then
         put true into tValid
      end if
      
      if tAddedExternal is among the lines of tFixedExternals then
         put true into tValid
      end if
      
      if tValid then
         if tValidExternals is empty then
            put tAddedExternal into tValidExternals
         else
            put return & tAddedExternal after tValidExternals
         end if
      end if
   end repeat
   put tValidExternals into xExternals
end oxtSBSanitiseExternalsList

------------------- SMART CHECKING --------------------

local sPatternsA, sSearchInitialised
on initialiseSearchForInclusions
   if sSearchInitialised then
      exit initialiseSearchForInclusions
   end if
   # AL-2015-01-29: [[ Scriptify revSaveAsStandalone ]] The library autodetection uses various patterns to find library handlers being used.
   # Geometry
   put "cRevGeometry" into sPatternsA["Geometry"]["Property"]
   put "scriptLibraries" into sPatternsA["Geometry"]["Key"]
   
   # Animation
   put "cRevAnimation" into sPatternsA["Animation"]["Property"]
   put "scriptLibraries" into sPatternsA["Animation"]["Key"]
   
   # Table
   put "cRevTable" into sPatternsA["Table"]["Property"]
   put "scriptLibraries" into sPatternsA["Table"]["Key"]
   
   # Database
   put "cRevDatabase" into sPatternsA["Database"]["Property"]
   put "revDatabase,revdb_" into sPatternsA["Database"]["Root"]
   put "revCloseCursor,revCloseDatabase,revCommitDatabase,revCurrentRecord,revDataFromQuery,revExecuteSQL,revMoveToFirstRecord,revMoveToLastRecord,revMoveToNextRecord,revMoveToPreviousRecord,revNumberOfRecords,revOpenDatabase,revQueryDatabase,revQueryDatabaseBLOB,revQueryResult,revRollBackDatabase" into sPatternsA["Database"]["Script"]
   put "scriptLibraries" into sPatternsA["Database"]["Key"]
   
   # Internet
   put "libUrl" into sPatternsA["Internet"]["Root"]
   put "URL,resetAll" into sPatternsA["Internet"]["Script"]
   put "scriptLibraries" into sPatternsA["Internet"]["Key"]
   
   # XML
   put "revXML" into sPatternsA["XML"]["Root"]
   put "revSetDatabaseDriverPath,revAddXMLNode,revAppendXML,revCreateXMLTree,revCreateXMLTreeFromFile,revDeleteAllXMLTrees,revDeleteXMLNode,revDeleteXMLTree,revPutIntoXMLNode,revSetXMLAttribute" into sPatternsA["XML"]["Script"]
   put "scriptLibraries" into sPatternsA["XML"]["Key"]
   
    # XMLRPC
   put "revXMLRPC_" into sPatternsA["XMLRPC"]["Root"]
   put "scriptLibraries" into sPatternsA["XMLRPC"]["Key"]
   
   # Speech
   put "revIsSpeaking,revSetSpeechPitch,revSetSpeechSpeed,revSetSpeechVoice,revSpeak,revSpeechVoices,revStopSpeech,revUnloadSpeech" into sPatternsA["Speech"]["Script"]
   put "scriptLibraries" into sPatternsA["Speech"]["Key"]
   
   # Video Grabber
   put "revCloseVideoGrabber,revInitializeVideoGrabber,revPreviewVideo,revRecordVideo,revSetVideoGrabberRect,revSetVideoGrabSettings,revStopPreviewingVideo,revStopRecordingVideo,revVideoFrameImage,revVideoGrabDialog,revVideoGrabIdle,revVideoGrabSettings" into sPatternsA["Video Grabber"]["Script"]
   put "scriptLibraries" into sPatternsA["Video Grabber"]["Key"]
   
   # SSL & Encryption 
   // AL-2015-04-28: [[ Bug 15288 ]] 'https' requires revsecurity.
   put "secure,encrypt,decrypt,cipherNames,randomBytes,https" into sPatternsA["SSL & Encryption"]["Script"]
   put "scriptLibraries" into sPatternsA["SSL & Encryption"]["Key"]
   
   # Printing
   put "revPrintField,revPrintText,revShowPrintDialog" into sPatternsA["Printing"]["Script"]
   put "scriptLibraries" into sPatternsA["Printing"]["Key"]
   
   # Browser
   put "revBrowser,xBrowser" into sPatternsA["Browser"]["Script"]
   put "scriptLibraries" into sPatternsA["Browser"]["Key"]
   
   # revZip
   put "revZip" into sPatternsA["Revolution Zip"]["Script"]
   put "scriptLibraries" into sPatternsA["Revolution Zip"]["Key"]
   
   repeat for each item tDBDriver in oxtSBDatabaseDriversMapping()
      local tDBName, tDB
      put word 1 of tDBDriver into tDB
      put word 2 to -1 of tDBDriver into tDBName
      put "revOpenDatabase.*\(.*" & quote & tDB & quote & comma \
            & "revdb_connect.*\(.*" & quote & tDB & quote into sPatternsA[tDBName]["Regex"]
      put "databaseDrivers" into sPatternsA[tDBName]["Key"]
   end repeat
   
   # The handlers answer to a name that begins with oxt too
   local tLib, tKind, tPattern
   repeat for each line tLib in the keys of sPatternsA
      repeat for each item tKind in "Root,Script,Regex"
         repeat for each item tPattern in sPatternsA[tLib][tKind]
            if tPattern begins with "rev" then
               put comma & "oxt" & char 4 to -1 of tPattern after sPatternsA[tLib][tKind]
            end if
         end repeat
      end repeat
   end repeat
   
   put true into sSearchInitialised
end initialiseSearchForInclusions

command oxtSBSearchForInclusions pStack, @xSettings
   -- Ensure all properties and patterns are initialised
   initialiseSearchForInclusions
   local tStackFilesList
   oxtSBGetStackFilesList pStack, tStackFilesList
   
   oxtSmartChecking tStackFilesList, xSettings
end oxtSBSearchForInclusions

-- OXT-Beyond: the installed widgets, and the handlers of the libraries
-- whose finding is kept, for one search for inclusions
-- (oxtSmartChecking). For every object with a script, oxtCheckObject
-- asked the IDE for the list of installed widgets and of installed
-- libraries (oxtIDEExtensions, which walks every extension the IDE knows
-- each time) and for each library's handlers, and looked for each
-- handler in the script with lineOffset. OXT-Beyond has many more of
-- them than LiveCode had (some 1,600 handlers in its 48 libraries, most
-- of them the xTalk Suite's), so a stack with many scripts spent much of
-- its build in "Auto detecting library inclusions..." (openxtalk.org,
-- Richmond, 2026-11-29: a build for Mac Intel, Windows and Linux 64 at
-- once takes a very long time): about 6 ms an object here. Yet a library
-- found there goes into xSettings["extensions"], which oxtSmartChecking
-- writes over at its end, so only the libraries of
-- kSBLibrariesKeptWhenFound were ever included by it; the others' search
-- changed nothing, and is left out. The lists are asked for once a
-- search now, and each handler is looked for with "contains", which
-- finds it in exactly the scripts lineOffset found it in (a handler's
-- name is one line, and an empty one is found in none, as before), so
-- the standalone gets the same inclusions.
local sSBSearchWidgets, sSBSearchLibrariesA, sSBSearchCached = false
-- whether the Remote Client library is installed, for the same search
local sSBSearchRemoteClient = false

private command __SBCacheSearchExtensions
   local tLibrary, tHandler, tHandlers
   put the keys of oxtIDEExtensions("widget","installed", false) into sSBSearchWidgets
   put empty into sSBSearchLibrariesA
   put false into sSBSearchRemoteClient
   repeat for each key tLibrary in oxtIDEExtensions("library","installed", false)
      if tLibrary is kSBRemoteClientLibrary then put true into sSBSearchRemoteClient
      if tLibrary is not among the items of kSBLibrariesKeptWhenFound then next repeat
      put empty into tHandlers
      repeat for each line tHandler in oxtIDEExtensionLibraryHandlers(tLibrary)
         if tHandler is not empty then put tHandler & return after tHandlers
      end repeat
      put tHandlers into sSBSearchLibrariesA[tLibrary]
   end repeat
   put true into sSBSearchCached
end __SBCacheSearchExtensions

private command oxtSmartChecking pStackFilesList, @xSettings
   local tNewSettings
   put xSettings into tNewSettings
   local tPath,tLine,tStack,tList,tHandler,tUserLibs,tStackFile,tCard,tControl,tSave,tStacksList,tDB,tProps,tCardNum,tControlNum,tBg,tEnvironmentIcons, tUserIcons
   local tFiles
   
   lock messages
   
   if tNewSettings["inclusions"] is "search" then
      
      oxtStandaloneProgress "Auto detecting library inclusions..."
      
      put empty into tNewSettings["scriptLibraries"]
      put true into tNewSettings["cursors"]
      put false into tNewSettings["answerDialog"]
      put false into tNewSettings["askDialog"]
      put false into tNewSettings["brushes"]   --LG-2007-12-13: Bug 4370
      put false into tNewSettings["Magnify"]  -- PM-2015-06-24: [[ Bug 15535 ]] Make possible to include magnify palette in standalones
      put false into tNewSettings["pdfPrinter"]
      
      # OK-2007-11-13 : Support for LiveCode print dialogs
      put false into tNewSettings["revolutionPrintDialogs"]
      
      put empty into tNewSettings["databaseDrivers"]
      put empty into tNewSettings["externals"]
      
      put oxtAbsoluteFolderListing(oxtEnvironmentResourcesPath("Script Libraries")) into tEnvironmentIcons
      put oxtAbsoluteFolderListing(oxtEnvironmentUserResourcesPath("Script Libraries")) into tUserIcons
      
   end if
   
   local tExtensionIDs
   put xSettings["extensions"] into tExtensionIDs
   split tExtensionIDs by return as set
   
   -- OXT-Beyond: the extensions once for the whole search (see
   -- sSBSearchCached)
   if tNewSettings["inclusions"] is "search" then
      __SBCacheSearchExtensions
   end if
   
   repeat for each line tStackFile in pStackFilesList
      put the short name of stack tStackFile & return & the substacks of stack tStackFile into tStacksList
      repeat for each line tStack in tStacksList
         if tNewSettings["inclusions"] is "search" then
            # OK-2009-09-07 : Value of password and passkey properties changed, the above test no longer works
            if __ScriptIsLocked(tStack) then
               oxtStandaloneAddWarning "Could not auto-detect inclusions or security categories because stack is password protected"
               put false into sSBSearchCached
               exit oxtSmartChecking
            end if
         end if
         
         oxtCheckObject the long name of stack tStack, tUserLibs, tNewSettings, tExtensionIDs
         put the number of cards of stack tStack into tCardNum
         repeat with tCard=1 to tCardNum
            oxtCheckObject the long id of cd tCard of stack tStack, tUserLibs, tNewSettings, tExtensionIDs
            put the number of controls of cd tCard of stack tStack into tControlNum
            repeat with tControl = 1 to tControlNum
               oxtCheckObject the long id of control tControl of cd tCard of stack tStack, tUserLibs, tNewSettings, tExtensionIDs
            end repeat
         end repeat
         repeat for each line tBg in the backgroundIDs of stack tStack
            oxtCheckObject the long id of bg id tBg of stack tStack, tUserLibs, tNewSettings, tExtensionIDs
         end repeat
      end repeat
   end repeat
   
   put false into sSBSearchCached
   put empty into sSBSearchWidgets
   put empty into sSBSearchLibrariesA
   
   put the keys of tExtensionIDs into tNewSettings["extensions"]
   -- Update the output settings
   put tNewSettings into xSettings
   unlock messages
end oxtSmartChecking

private function __ScriptIsLocked pStack
   try
      get the script of stack pStack
   catch tError
      return true
   end try
   return false
end __ScriptIsLocked

private command oxtCheckObject pObject,pUserLibraries, @xSettings, @xWidgetKinds
   
   if word 1 of pObject is "widget" then
      put true into xWidgetKinds[the kind of pObject]
   end if
   
   if xSettings["inclusions"] is not "search" then
      return empty
   end if
   
   -- Keep the progress indicator updated
   oxtStandaloneProgress "Auto detecting library inclusions..."
   
   # AL-2015-01-29: [[ Scriptify revSaveAsStandalone ]] Use script locals to check for library inclusions
   local tProps, tLib, tProperty
   put the customPropertySets of pObject into tProps
   repeat for each key tLib in sPatternsA
      local tSettingsKey
      put sPatternsA[tLib]["Key"] into tSettingsKey
      
      # AL-2015-01-29: Don't search the script for handlers if this lib is already included
      if tLib is among the lines of xSettings[tSettingsKey]  then
         next repeat
      end if
      
      repeat for each item tProperty in sPatternsA[tLib]["Property"]
         if lineOffset(tProperty, tProps) is not 0 then
            oxtSBAddInclusion tLib, tSettingsKey, xSettings
            # AL-2015-01-29: If we are including this lib then go on to the next one
            exit repeat
         end if
      end repeat
   end repeat
   
   local tScript
   put the script of pObject into tScript
   
   if tScript is not empty then
      
      repeat for each key tLib in sPatternsA
         put sPatternsA[tLib]["Key"] into tSettingsKey
         
         # AL-2015-01-29: Don't search the script for handlers if this lib is already included
         if tLib is among the lines of xSettings[tSettingsKey]  then
            next repeat
         end if
         
         local tHandler
         repeat for each item tHandler in sPatternsA[tLib]["Script"]
            if lineOffset(tHandler,tScript) is not 0 then
               oxtSBAddInclusion tLib, tSettingsKey, xSettings
               # AL-2015-01-29: If we are including this lib then go on to the next one
               exit repeat
            end if
         end repeat
         
         # AL-2015-01-29: Don't search the script for roots if this lib is already included
         if tLib is among the lines of xSettings[tSettingsKey]  then
            next repeat
         end if
         
         local tRoot
         repeat for each item tRoot in sPatternsA[tLib]["Root"]
            if lineOffset(tRoot,tScript) is not 0 then
               oxtSBAddInclusion tLib, tSettingsKey, xSettings
               # AL-2015-01-29: If we are including this lib then go on to the next one
               exit repeat
            end if
         end repeat
         
         # Allow regex search patterns
         local tRegex
         repeat for each item tRegex in sPatternsA[tLib]["Regex"]
            if matchText(tScript,"(?i)"&tRegex) then
               oxtSBAddInclusion tLib, tSettingsKey, xSettings
               # AL-2015-01-29: If we are including this lib then go on to the next one
               exit repeat
            end if
         end repeat
      end repeat
      
      -- OXT-Beyond: the installed extensions as the search found them at
      -- its start (sSBSearchCached), or asked for here as before
      if not sSBSearchCached then
         __SBCacheSearchExtensions
         put false into sSBSearchCached
      end if
      
      -- Detect widgets created in script
      repeat for each line tWidget in sSBSearchWidgets
         if tWidget is empty or xWidgetKinds[tWidget] then
            next repeat
         end if
         
         if tScript contains tWidget then
            put true into xWidgetKinds[tWidget]
         end if
      end repeat
      
      -- OXT-Beyond: detect use of the Remote Client library, by its first
      -- command as a whole word (kSBRemoteClientPattern)
      if sSBSearchRemoteClient and not xWidgetKinds[kSBRemoteClientLibrary] then
         if matchText(tScript, kSBRemoteClientPattern) then
            put true into xWidgetKinds[kSBRemoteClientLibrary]
         end if
      end if
      
      -- Detect use of library extensions
      local tHandlers
      -- OXT-Beyond: a library found here was added to
      -- xSettings["extensions"], which oxtSmartChecking then writes over
      -- with the set it keeps in xWidgetKinds, so no library found by its
      -- handlers was ever included. The libraries of
      -- kSBLibrariesKeptWhenFound (the Mobile Web library) now go into
      -- that set and are kept; every other library is left as it was, so
      -- that the standalones of stacks made before get the inclusions
      -- they got before.
      repeat for each key tLibrary in sSBSearchLibrariesA
         if tLibrary is among the lines of xSettings["extensions"] then
            next repeat
         end if
         
         put sSBSearchLibrariesA[tLibrary] into tHandlers
         repeat for each line tHandler in tHandlers
            if tScript contains tHandler then
               oxtSBAddInclusion tLibrary, "extensions", xSettings
               if tLibrary is among the items of kSBLibrariesKeptWhenFound then
                  put true into xWidgetKinds[tLibrary]
               end if
               exit repeat
            end if
         end repeat
         
      end repeat
   end if
   
   local tInclusion, tSyntax
   repeat for each item tItem in "answerDialog answer,askDialog ask,pdfPrinter open printing to pdf"
      put word 1 of tItem into tInclusion
      put word 2 to -1 of tItem into tSyntax
      if not xSettings[tInclusion] and lineOffset(tSyntax, tScript) is not 0 then
         put true into xSettings[tInclusion]
      end if
   end repeat
   
   # OK-2007-11-13 : Support for LiveCode print dialogs. The dialogs are included if there is any reference to systemPrintSelector in the script,
   # or if we are building for linux. (This might include the files more often than they are required).
   if offset("systemPrintSelector", tScript) is not 0 then
      put true into xSettings["revolutionPrintDialogs"]
   end if
end oxtCheckObject


-- OXT-Beyond: runtime packs. The Components window installs the runtimes
-- of build targets a download left out into the user's own folders,
-- oxtEnvironmentUserRuntimePackPath(), "<user Runtime folder>/<version>",
-- laid out as the program's Runtime folder is. pRelPath is a file or a
-- folder under a Runtime folder ("Windows/x86-64", "Linux/x86-64/Standalone").
-- The answer is the program's Runtime folder when it has the target's
-- runtime, as the builder always used; else the pack folder when that has
-- it; else, by the same order, the first that has pRelPath at all; else
-- the program's Runtime folder again, so that a build with no runtime
-- names the same missing file as before (oxtSBChooseRuntimeRoot)
function oxtSBRuntimeRootFor pRelPath
   local tRoots
   put oxtEnvironmentRuntimePath() & return & oxtEnvironmentUserRuntimePackPath() into tRoots
   return oxtSBChooseRuntimeRoot(pRelPath, tRoots)
end oxtSBRuntimeRootFor

-- The first folder of pRoots (one per line, empty lines skipped) whose
-- target folder has a runtime in it (oxtSBRuntimeIn); else the first that
-- has pRelPath as a file or a folder; else line 1 of pRoots. The target
-- folder is the first two parts of pRelPath ("Windows/x86-32" of
-- "Windows/x86-32/Standalone", "Windows" of "Windows"). A Runtime folder
-- can have a target's folder with no runtime in it: every package keeps
-- the Windows sample icons in Runtime/Windows/<arch>/Support, and a Core
-- download keeps them without the Windows runtimes, so the folder alone
-- would always answer the program's and never the pack's
function oxtSBChooseRuntimeRoot pRelPath, pRoots
   local tPath, tTarget, tRoot
   if pRelPath is empty then
      return line 1 of pRoots
   end if
   set the itemDelimiter to slash
   put item 1 to 2 of pRelPath into tTarget
   repeat for each line tRoot in pRoots
      if tRoot is empty then
         next repeat
      end if
      if oxtSBRuntimeIn(tRoot & slash & tTarget) then
         return tRoot
      end if
   end repeat
   repeat for each line tRoot in pRoots
      if tRoot is empty then
         next repeat
      end if
      put tRoot & slash & pRelPath into tPath
      if there is a file tPath or there is a folder tPath then
         return tRoot
      end if
   end repeat
   return line 1 of pRoots
end oxtSBChooseRuntimeRoot

-- Whether the folder pFolder, or a folder directly in it, has a runtime
-- in it: a file or a folder whose name begins with "Standalone"
-- (Standalone, Standalone.app, Standalone-blank.app, and the web engine's
-- standalone-community-<version>.js)
private function oxtSBRuntimeIn pFolder
   local tSub
   if there is not a folder pFolder then
      return false
   end if
   if oxtSBNamesHaveRuntime(files(pFolder) & return & folders(pFolder)) then
      return true
   end if
   repeat for each line tSub in folders(pFolder)
      if tSub is "." or tSub is ".." then
         next repeat
      end if
      if oxtSBNamesHaveRuntime(files(pFolder & slash & tSub) & return & folders(pFolder & slash & tSub)) then
         return true
      end if
   end repeat
   return false
end oxtSBRuntimeIn

private function oxtSBNamesHaveRuntime pNames
   filter pNames with "Standalone*"
   return pNames is not empty
end oxtSBNamesHaveRuntime

-- The folder under a Runtime folder that holds the runtime oxtSBEnginePath
-- answers for pPlatform (empty for a target it does not know)
private function oxtSBEngineRuntimeFolder pPlatform
   switch pPlatform
      case "MacOSX"
      case "MacOSX PowerPC-32"
      case "MacOSX x86-32"
      case "MacOSX x86-64"
         return "Mac OS X/x86-32"
      case "MacOSX x64-ARM64"
         return "Mac OS X/x64-ARM64"
      case "Windows"
         return "Windows/x86-32"
      case "Windows x86-64"
         return "Windows/x86-64"
      case "Linux"
         return "Linux/x86-32"
      case "Linux x64"
         return "Linux/x86-64"
      case "Linux armv6-hf"
         return "Linux/armv6-hf"
      case "Linux arm64"
         return "Linux/arm64"
   end switch
   return empty
end oxtSBEngineRuntimeFolder

function oxtSBEnginePath pPlatform
   local tEdition
   put the editionType into tEdition
   // SN-2015-07-09: [[ StandaloneDeployment ]] Gypified Standalone-<edition>.app building does not
   //  allow to create broken applications, so that the executable file in it bears the edition.
   if tEdition is not "community" then
      put "Commercial" into tEdition
   end if
   
   -- MW-2013-06-13: [[ CloneAndRun ]] If not installed, then fetch the engine locally.
   if oxtEnvironmentIsInstalled() then
      # MW-2009-06-24: For Mac OS X, engine source is two lines, first is PPC (if any), second
      #   is x86 (if any). Both implies universal build.
      -- MM-2014-03-21: [[ PPC Support Dropped ]] We now only support intel Mac builds. Assume all mac builds to be intel.
      local tRuntimePath
      put oxtEnvironmentRuntimePath() into tRuntimePath
      -- OXT-Beyond: or the runtime pack installed for this version of the
      -- IDE, when the program's Runtime folder has no runtime for the
      -- target (oxtSBRuntimeRootFor; the folder it names is the one each
      -- case below adds to tRuntimePath)
      put oxtSBRuntimeRootFor(oxtSBEngineRuntimeFolder(pPlatform)) into tRuntimePath
      switch pPlatform
         case "MacOSX"
         case "MacOSX PowerPC-32"
         case "MacOSX x86-32"
         case "MacOSX x86-64"
            // SN-2015-07-09: [[ StandaloneDeployment ]] Gypified Standalone-<edition>.app building does not
            //  allow to create broken applications, so that the executable file in it bears the edition.
            put the upper of char 1 of tEdition into char 1 of tEdition
            return tRuntimePath & "/Mac OS X/x86-32/Standalone.app/Contents/MacOS/Standalone-" & tEdition
            break
         case "MacOSX x64-ARM64"
            put the upper of char 1 of tEdition into char 1 of tEdition
            return tRuntimePath & "/Mac OS X/x64-ARM64/Standalone-blank.app/Contents/MacOS/Standalone-" & tEdition
            break
         case "Windows"
            return tRuntimePath & "/Windows/x86-32/Standalone"
            break
         case "Windows x86-64"
            return tRuntimePath & "/Windows/x86-64/Standalone"
            break
         case "Linux"
            return tRuntimePath & "/Linux/x86-32/Standalone"
            break
            -- MW-2013-11-06: [[ LinuxX64 ]] Compute the correct path for 64-bit linux.
         case "Linux x64"
            return tRuntimePath & "/Linux/x86-64/Standalone"
            break
            -- FG-2014-08-19: [[ RPi ]] Compute the correct path for ARMv6 Linux
         case "Linux armv6-hf"
            return tRuntimePath & "/Linux/armv6-hf/Standalone"
            break
         case "Linux arm64"
            return tRuntimePath & "/Linux/arm64/Standalone"
            break
         default
            return "error"
            break
      end switch
   else
      -- Make sure the platform is correct
      // SN-2015-05-15: [[ DeployAllPlatforms ]] Allow the deployment to happen
      //  for another platform, from the repository.
      local tBinariesPath
      
      if pPlatform contains "MacOSX" and the platform is not "macos" or \
            pPlatform contains "Linux" and the platform is not "linux" or \
            pPlatform is "Windows" and the platform is not "win32" then
         put oxtEnvironmentNonNativeBinariesPath(pPlatform) into tBinariesPath
      else
         put oxtEnvironmentBinariesPath() into tBinariesPath
      end if
      
      switch word 1 of pPlatform
         case "MacOSX"
            put the upper of char 1 of tEdition into char 1 of tEdition
            return tBinariesPath & "/Standalone-" & tEdition & ".app/Contents/MacOS/Standalone-" & tEdition
            break;
         case "Windows"
            return tBinariesPath & slash & "standalone-" & tEdition & ".exe"
            break
         case "Linux"
            return tBinariesPath & slash & "standalone-" & toLower(tEdition)
            break
         default
            return empty
            break
      end switch
   end if
end oxtSBEnginePath

function oxtSBLicensedToDeployToTarget pTarget
   -- We can only check the license parameters in development mode,
   -- and they are only set in UI mode. So just return true unless
   -- the mode is development.
   if the environment is not "development" then
      return true
   end if
   
   -- In development mode, check the revLicenseInfo
   local tLicensedTargets
   put line 5 of revLicenseInfo into tLicensedTargets
   
   local tPlatform
   put oxtSBTargetToPlatform(pTarget) into tPlatform
   
   local tLicensePlatform
   switch tPlatform
      case "MacOSX"
         put "Mac OS X" into tLicensePlatform
         break
      case "Emscripten"
         put "HTML5" into tLicensePlatform
         break
      default
         put tPlatform into tLicensePlatform
         break
   end switch
   
   return tLicensePlatform is among the items of tLicensedTargets
end oxtSBLicensedToDeployToTarget

function oxtSBNoPlatforms pSettings
   repeat for each item tTarget in kDesktopTargets, kAdditionalTargets
      if pSettings[tTarget] then
         return false
      end if
   end repeat
   
   return true
end oxtSBNoPlatforms

local sDeployInclusions

command oxtSBAddDeployInclusion pInclusion, pKey
   put empty into sDeployInclusions[pKey][pInclusion]
end oxtSBAddDeployInclusion

command oxtSBRemoveDeployInclusion pInclusion, pKey
   delete variable sDeployInclusions[pKey][pInclusion]
end oxtSBRemoveDeployInclusion

-- Standalone settings are always set on the mainstack
function oxtSBGetSettings pStack, pDeploy
   local tSettingsA
   put the customProperties["cRevStandaloneSettings"] of stack \
         (the mainstack of stack pStack) into tSettingsA
   
   # Set empty values to defaults
   oxtSBDefaultStandaloneSettings pStack, tSettingsA
   
   if pDeploy then
      local tKey, tInclusion
      repeat for each key tKey in sDeployInclusions
         repeat for each key tInclusion in sDeployInclusions[tKey]
            oxtSBAddInclusion tInclusion, tKey, tSettingsA
         end repeat
      end repeat
   end if
   
   # set library requirements
   local tLibraries
   put __AvailableScriptLibraries() into tLibraries
   repeat for each element tLibrary in tLibraries
      if tLibrary["title"] is among the lines of tSettingsA["scriptLibraries"] then
         union tLibrary["settings"] with tSettingsA recursively
         put tLibrary["settings"] into tSettingsA
      end if
   end repeat
   
   return tSettingsA
end oxtSBGetSettings

command oxtSBSetSettings pStack, pSettings
   set the customProperties["cRevStandaloneSettings"] of stack \
         (the mainstack of stack pStack) to pSettings
end oxtSBSetSettings
