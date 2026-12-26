script "EnvironmentStackBehavior"
-- Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
-- (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
-- Tom Perry (2026); its Git history and CHANGELOG.md say what changed.

################################################################################

-- OXT-Beyond: the environment stack starts the IDE. It was also LiveCode's
-- activation: it read a licence file from LiveCode's own folder
-- (RunRev/Licenses), wrote one there on every launch, and kept the
-- screens and the handlers that signed in to runrev.com, created an
-- account on livecode.com and activated or deactivated a licence, all
-- over plain http. None of that had run since the licence became the
-- Community one with no limits, so it is gone with its cards and
-- behaviors, and nothing is read from or written to RunRev/Licenses.
-- The licence the engine is given is the one it always had (see
-- licenseUnlock below).

local sTest
local sUnlocked
local sDevelopment

local sToolsPath
local sEnginePath
local sHomePath
local sLogPath
local sRepositoryPath

on startup pTest
   put pTest into sTest
   put false into sUnlocked
   put false into sDevelopment
   
   -- When testing in the IDE we don't do some things that would be annoying...
   if not sTest then
      -- Set up the stack and such
      set the navigationArrows to false
      set the allowInterrupts to false
      reset cursors
      set the loc of me to the screenLoc
   end if
   
   configureFonts the short name of me
   
   -- Configure the appropriate paths
   switch the platform
      case "win32"
         set the itemDelimiter to "/"
         put the effective filename of this stack into sEnginePath
         put item 1 to -2 of sEnginePath into sToolsPath
         break
      case "macos"
         set the itemDelimiter to "/"
         put the effective filename of this stack into sEnginePath
         put item 1 to -3 of sEnginePath & "/Tools" into sToolsPath
         break
      default
         set the itemDelimiter to "/"
         put the effective filename of this stack into sEnginePath
         put item 1 to -2 of sEnginePath into sToolsPath
         break
   end switch
   
   guessRepositoryPath
   
   -- Run things as if the 'REV_TOOLS_PATH' var was set.
   if sRepositoryPath is not empty then
      if there is a folder (sRepositoryPath & "/ide-svn/Toolset") then
         put sRepositoryPath & "/ide-svn" into $REV_TOOLS_PATH
      else
         put sRepositoryPath & "/ide" into $REV_TOOLS_PATH
      end if
   end if
   
   
   if $REV_TOOLS_PATH is not empty then
      put $REV_TOOLS_PATH into sToolsPath
      put sToolsPath & slash & "environment_log.txt" into sLogPath
      put true into sDevelopment
   end if
   
   if there is a file (sToolsPath & "/Startup.rev") then
      put sToolsPath & "/Startup.rev" into sHomePath
   else if  there is a file (sToolsPath & "/mchome.mc") then
      put sToolsPath & "/mchome.mc" into sHomePath
   else if there is a file (sToolsPath & "/Toolset/home.rev") then
      put sToolsPath & "/Toolset/home.rev" into sHomePath
   else if there is a file (sToolsPath & "/Toolset/home.livecodescript") then
      put sToolsPath & "/Toolset/home.livecodescript" into sHomePath
   else
      put the folder & "/Toolset/home.rev" into sHomePath
   end if
   
   log "Engine Path = " & sEnginePath
   log "Repository Path = " & sHomePath
   log "Tools Path = " & sToolsPath
   log "Home Path = " & sHomePath
   
   licenseUnlock
   return sHomePath
end startup

on shutdown
   send "revUnloadLibrary" to stack "revLibURL"
   
   set the allowInterrupts to true
   
   if sUnlocked then
      return sHomePath
   end if
   
   return ""
end shutdown

on log pMessage
   if sDevelopment is true and sLogPath is not empty then
      open file sLogPath for text append
      write pMessage & return to file sLogPath
      close file sLogPath
   end if
end log

command configureFonts pStack
   switch the platform
      case "win32"
         if word 2 of the systemVersion >= 6  and "Segoe UI" is among the lines of the fontNames then
            set the textFont of stack pStack to "Segoe UI"
            set the textSize of stack pStack to 12
         else if word 2 of the systemVersion >= 5 and "Tahoma" is among the lines of the fontNames then
            set the textFont of stack pStack to "Tahoma"
            set the textSize of stack pStack to 11
         else
            set the textFont of stack pStack to "MS Sans Serif"
            set the textSize of stack pStack to 10
         end if
         break
      case "linux"
         set the textFont of stack pStack to "Helvetica"
         set the textSize of stack pStack to 12
         break
      case "macos"
         set the textFont of stack pStack to "Lucida Grande"
         set the textSize of stack pStack to 11
         break
   end switch
end configureFonts

################################################################################

-- This command gives the engine its licence: Community, with no limits,
-- for every platform the IDE builds for. "the revLicenseInfo" shows the
-- name and organization; they are the ones the licence file that
-- LiveCode's activation wrote held ("LiveCode Community User", no
-- organization), which OXT-Beyond read back on every launch but its first
command licenseUnlock
   local tSettings
   put empty into tSettings["token"]
   put "LiveCode Community User" into tSettings["name"]
   put empty into tSettings["organization"]
   put "community" into tSettings["class"]
   put 1 into tSettings["multiplicity"]   
   put "macosx,windows,linux,ios,android,html5" into tSettings["deploy"]
   
   put "0"           into tSettings["scriptlimit"]
   put "0"           into tSettings["dolimit"]
   put "0"           into tSettings["usinglimit"]
   put "0"           into tSettings["insertlimit"]
   
   put true into sUnlocked
   
   do "set the revLicenseLimits to tSettings"   
   return "licensed"
end licenseUnlock

################################################################################

command guessRepositoryPath
   -- Build and package directories
   local tPlatform
   local tProcessor
   local tBuildDir
   local tPackageDir
   local tAltPackageDir
   
   switch the platform
      case "win32"
         put "win" into tPlatform
         break
      case "macos"
         put "mac" into tPlatform
         break
      default
         put the platform into tPlatform
         break
   end switch
   
   switch the processor
      case "i386"
         put "x86" into tProcessor
         break
      default
         put the processor into tProcessor
         break
   end switch
   
   put "build-" & tPlatform & "-" & tProcessor into tBuildDir
   put tPlatform & "-" & tProcessor & "-bin" into tPackageDir
   put tPlatform & "-bin" into tAltPackageDir
   
   -- OXT-Beyond: the Linux build with GTK 3 is made beside the GTK 2 one,
   -- in folders of its own (config.py, "linux-x86_64-gtk3")
   local tGtk3BuildDir, tGtk3PackageDir
   put tBuildDir & "-gtk3" into tGtk3BuildDir
   put tPlatform & "-" & tProcessor & "-gtk3-bin" into tGtk3PackageDir
   
   set the itemDelimiter to "/"
   if tBuildDir is among the items of sEnginePath then
      put item 1 to (itemOffset(tBuildDir,sEnginePath) - 1) of sEnginePath into sRepositoryPath
   else if tPackageDir is among the items of sEnginePath then
      put item 1 to (itemOffset(tPackageDir,sEnginePath) - 1) of sEnginePath into sRepositoryPath
   else if tAltPackageDir is among the items of sEnginePath then
      put item 1 to (itemOffset(tAltPackageDir,sEnginePath) -1) of sEnginePath into sRepositoryPath
   else if tGtk3BuildDir is among the items of sEnginePath then
      put item 1 to (itemOffset(tGtk3BuildDir,sEnginePath) - 1) of sEnginePath into sRepositoryPath
   else if tGtk3PackageDir is among the items of sEnginePath then
      put item 1 to (itemOffset(tGtk3PackageDir,sEnginePath) - 1) of sEnginePath into sRepositoryPath
   else if "_build" is among the items of sEnginePath then
      put item 1 to (itemOffset("_build",sEnginePath) - 1) of sEnginePath into sRepositoryPath
   end if
   
   return sRepositoryPath
end guessRepositoryPath
