script "revideextensionlibrary"
-- Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
-- (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
-- Seth Morrow (2026), Tom Perry (2023-2024) and Paul McClernan (2026); its
-- Git history and CHANGELOG.md say what changed.

local sExtensions, sExtensionProperties, sModuleVersion

constant kExtensionUtils = "com.livecode.library.extension-utils"

-- (older scripts call the handlers by names that begin with "rev")
alias "rev*" for "oxt*"

private function __PathToExtensionUtils
   set the itemdelimiter to "."
   return oxtIDESpecialFolderPath("extensions") & slash & \
      kExtensionUtils & slash & item -1 of kExtensionUtils & "." & \
      "livecodescript"
end __PathToExtensionUtils

on extensionInitialize
   if the target is not me then
      pass extensionInitialize
   end if
   
   insert script of me into back
   
   # Explicitly load extension utils first
   revInternal__LoadLibrary "extension-utils", __PathToExtensionUtils()

   if the result is not empty then
      throw the result
   end if

   # Load all the extensions ready for use
   __extensionsLoad
end extensionInitialize

on extensionFinalize
   if the target is me then
      remove script of me from back
   end if
end extensionFinalize

private function __ModuleVersion
   if sModuleVersion is empty then
      put extensionLCCompileVersion() into sModuleVersion
   end if
   return sModuleVersion
end __ModuleVersion

function oxtIDEExtensionBytecodeFilename pUseVersion
   if pUseVersion is empty then 
      put true into pUseVersion
   end if
   
   if pUseVersion then
      return "module." & __ModuleVersion() & ".lcm"
   else
      return "module.lcm"
   end if
end oxtIDEExtensionBytecodeFilename

# OXT-Beyond: the bytecode version this engine reads
# (kMCScriptCurrentModuleVersion in libscript/include/libscript/script.h),
# which extension-utils also answers for the web IDE
constant kEngineModuleVersion = 2

# The name of the compiled module that the IDE loads from the extension
# folder pFolder: module.<v>.lcm, where <v> is the version lc-compile
# writes (pVersion, or asked of lc-compile when empty), as before; if there
# is none, module.lcm, as before. OXT-Beyond: if neither is there, the
# engine's own module.2.lcm. When the probe can't compile (extension-utils
# extensionLCCompileVersion), it reads the bytes of a file that isn't there
# and answers 0, so the IDE looked only for module.0.lcm and module.lcm,
# and (on macOS, forum p=25991) an extension shipped with module.2.lcm alone, as the macOS
# Native Tools library is, failed to load ("error" in the Extension
# Manager); the Calendar and Pie Chart widgets carry a copy as module.0.lcm
# for the same reason. Whatever loaded before still loads the same file:
# the fallback is used only where there was no file to load. With none of
# the three, module.lcm is answered, so the error is the one it was.
function oxtIDEExtensionModuleFileInFolder pFolder, pVersion
   local tFile
   if pVersion is empty then
      put oxtIDEExtensionBytecodeFilename(true) into tFile
   else
      put "module." & pVersion & ".lcm" into tFile
   end if
   if there is a file (pFolder & slash & tFile) then
      return tFile
   end if
   put oxtIDEExtensionBytecodeFilename(false) into tFile
   if there is a file (pFolder & slash & tFile) then
      return tFile
   end if
   if there is a file (pFolder & slash & "module." & kEngineModuleVersion & ".lcm") then
      return "module." & kEngineModuleVersion & ".lcm"
   end if
   return tFile
end oxtIDEExtensionModuleFileInFolder

# Called at startup. Loads all the extensions ready for use
on oxtIDEInitialiseExtensions
   # Load all the extensions ready for use
   __extensionsLoad
end oxtIDEInitialiseExtensions

command oxtIDEExtensionDownloadAndInstall pExtensionPath, pType, pCallbackObject, pCallbackMessage
   local tCacheIndex
   __extensionDownloadBegin pExtensionPath, pType, pCallbackObject, pCallbackMessage
   put it into tCacheIndex
   
   if the result is not empty then
      answer error the result
      exit oxtIDEExtensionDownloadAndInstall
   end if
   
   # Download the package and install
   __extensionPropertySet tCacheIndex, "package_url", pExtensionPath
   try
      __extensionDownload tCacheIndex
   catch tError
      answer error tError
   end try
   __extensionsChanged
end oxtIDEExtensionDownloadAndInstall

private function __extensionDependencyExists pExt
   return __extensionCacheID("name", pExt) is a number
end __extensionDependencyExists
   
private command __extensionInstallPackage pPackageLocation
   if there is not a file pPackageLocation then
      throw "No package found at" && pPackageLocation
   end if
   
   local tCacheIndex
   put __extensionCacheID("download_package_path", pPackageLocation) \
         into tCacheIndex
   if tCacheIndex is not a number then
      put __extensionNewCacheIndex() into tCacheIndex
      __extensionPropertySet tCacheIndex, "download_package_path", pPackageLocation
      __extensionUpdateUIWithPackage tCacheIndex, pPackageLocation
   end if
   __extensionPropertySet tCacheIndex, "status", "installing"
   
   local tVerifyResult, tName
   __extensionDownloadVerify tCacheIndex
   put the result into tVerifyResult
   if tVerifyResult is not empty then
      __extensionCacheRemove tCacheIndex
      throw "Error installing extension" && pPackageLocation & return & the result
   end if
   
   put __extensionPropertyGet(tCacheIndex, "name") into tName
   
   # Fetch the dependency list (minus builtin modules) and ensure all
   # are loaded
   local tDeps
   put oxtIDEExtensionsOrderByDependency(tName) into tDeps
   repeat for each line tExtension in tDeps
      # Skip the one we're installing
      if tExtension is tName then
         next repeat
      end if
      # Ensure dependency exists
      if not __extensionDependencyExists(tExtension) then
         throw "Dependency" && tExtension && "not available. Please install before proceeding"
      end if
   end repeat
   __extensionInstall tCacheIndex, pPackageLocation
end __extensionInstallPackage

command oxtIDEExtensionInstall pPackageLocation
   try
      __extensionInstallPackage pPackageLocation
   catch tError
      answer error tError
   end try
   __extensionsChanged
end oxtIDEExtensionInstall

# Uninstalls the extension
command oxtIDEExtensionUninstall pName 
   local tCacheIndex, tName
   # Start the uninstall process
   if pName is a number then
      put __extensionPropertyGet(pName, "name") into tName
      put pName into tCacheIndex
   else
      put __extensionCacheID("name", pName) into tCacheIndex
      put pName into tName
   end if
   
   # Get the path to the package file
   local tExtensionPackageFile, tInstallPath
   put __extensionPropertyGet(tCacheIndex, "download_package_path") into tExtensionPackageFile
   put __extensionPropertyGet(tCacheIndex, "install_path") into tInstallPath
   -- OXT-Beyond: where its docs are in the docs database, read while the
   -- extension is still known
   local tDocsA
   put __extensionDocsKey(tCacheIndex) into tDocsA
   try
      __extensionUninstallCheckInUse tCacheIndex, 10
      __extensionUninstallDeleteFiles tCacheIndex, tName, tInstallPath, 25
      __extensionUninstallDeletePreferences tCacheIndex, tName, 50
      __extensionUnload tCacheIndex, tName, 80
      __extensionUninstallRemoveStacks tInstallPath
      __extensionUninstallDeleteDocs tName, tDocsA
      __extensionUninstallComplete tCacheIndex
   catch tError
      answer error tError
   end try
   __extensionsChanged
end oxtIDEExtensionUninstall

# Returns the extension data
function oxtIDEExtensions pType, pStatus, pWithoutInvisible
   # No type passed so return all extensions
   
   # Repeat over the extension array looking for elements with matching type
   local tExtensions, tExtension
   repeat for each key tCacheId in sExtensions
      put sExtensions[tCacheId] into tExtension
      if tExtension["name"] is empty then 
         __extensionCacheRemove tCacheId
         next repeat
      end if
      if pType is not empty and tExtension["type"] is not pType then 
         next repeat
      end if
      if pStatus is not empty then
         if tExtension["status"] is not pStatus then 
            next repeat
         end if
      end if
      
      if pWithoutInvisible and not tExtension["uservisible"] then
         next repeat
      end if
      
      put tExtension into tExtensions[tExtension["name"]]
   end repeat
   return tExtensions
end oxtIDEExtensions

# Returns the extension data
function oxtIDEExtensionProperties pTypeID
   return sExtensionProperties[pTypeID]
end oxtIDEExtensionProperties

# organise the property info into the structure that the inspectors 
# expect, namely [<section>]["grouplist"][<group>]["proplist"][<prop>]
private function __OrganiseInspectorMetadata pDataA
   local tExtensionPropsInfoA
   repeat for each key tProp in pDataA
      local tSection, tGroup, tOrder, tPropInfoA
      put pDataA[tProp] into tPropInfoA
      put pDataA[tProp]["order"] into tOrder
      put pDataA[tProp]["label"] into tGroup
      put pDataA[tProp]["section"] into tSection
      put tPropInfoA into tExtensionPropsInfoA[tSection]["grouplist"][tGroup]["proplist"][tProp]
      
      put true into tExtensionPropsInfoA[tSection]["grouplist"][tGroup]["widget_prop"]
      put tOrder into tExtensionPropsInfoA[tSection]["grouplist"][tGroup]["order"]
   end repeat
   return tExtensionPropsInfoA
end __OrganiseInspectorMetadata

function oxtIDEExtensionPropertiesInfo pTypeId, pOrganise
   local tPropsA, tExtensionPropsInfoA
   put oxtIDEExtensionProperties(pTypeId) into tPropsA
   
   if pOrganise then
      return __OrganiseInspectorMetadata(tPropsA)
   else
      return tPropsA
   end if
end oxtIDEExtensionPropertiesInfo

function oxtIDEExtensionProperty pKind, pProperty
   local tExtensionID
   put __extensionCacheID("name", pKind) into tExtensionID
   
   if pProperty is "api" then
      return __TypeToAPI(__extensionPropertyGet(tExtensionID, "type"))
   end if
   
   return __extensionPropertyGet(tExtensionID, pProperty)
end oxtIDEExtensionProperty

command oxtIDEExtensionToggleUserVisibility pKind
   local tCacheId
   put __extensionCacheID("name", pKind) into tCacheId
   
   local tUserVisible
   put __extensionPropertyGet(tCacheId, "uservisible") \
         into tUserVisible
   __extensionPropertySet tCacheId, "uservisible", not tUserVisible
   oxtIDESetPreferenceOfSet pKind, "uservisible", not tUserVisible
end oxtIDEExtensionToggleUserVisibility

command oxtIDEExtensionToggleLoadOnStartup pKind
   local tLoadOnStartup
   put oxtIDEGetPreferenceOfSet(pKind, "loadOnStartup") into tLoadOnStartup
   if tLoadOnStartup is empty then
      put true into tLoadOnStartup
   end if
   oxtIDEExtensionSetLoadOnStartup pKind, not tLoadOnStartup
end oxtIDEExtensionToggleLoadOnStartup

command oxtIDEExtensionSetLoadOnStartup pKind, pValue
   oxtIDESetPreferenceOfSet pKind, "loadOnStartup", pValue
end oxtIDEExtensionSetLoadOnStartup

function oxtIDEExtensionGetLoadOnStartup pKind
   return oxtIDEGetPreferenceOfSet(pKind, "loadOnStartup") is not false
end oxtIDEExtensionGetLoadOnStartup

function oxtIDEExtensionStandaloneSettings pID
   # Get the internal cache index
   local tCacheIndex
   put __extensionCacheID("name", pID) into tCacheIndex

   return __extensionPropertyGet(tCacheIndex, "standaloneSettings")
end oxtIDEExtensionStandaloneSettings

function oxtIDEExtensionStandaloneSettingsInfo pTypeId, pOrganise
   local tPropsA, tExtensionPropsInfoA
   put oxtIDEExtensionStandaloneSettings(pTypeId) into tPropsA
   
   if pOrganise then
      return __OrganiseInspectorMetadata(tPropsA)
   else
      return tPropsA
   end if
end oxtIDEExtensionStandaloneSettingsInfo

##############################
# PRIVATE INSTALLATION PROCESS
##############################

private command __extensionDownloadBegin pExtensionUrl, pType, pCallbackObject, pCallbackMessage
   if not (pExtensionUrl begins with "http") then
      # pExtensionPath is not a URL or file on disk
      return "Could not download extension. The extension must be a URL" && \
            "to a valid package:" && pExtensionUrl for error
   end if
   
   # Get the ID of the extension in the cache
   local tCacheIndex
   put __extensionCacheID("package_url",pExtensionUrl) into tCacheIndex
   
   if tCacheIndex is empty then
      put __extensionCacheID("download_package_path",pExtensionUrl) into tCacheIndex
   end if
   
   # If the extension cache ID couldn't be found, generate a new one
   if tCacheIndex is empty then 
      put __extensionNewCacheIndex() into tCacheIndex
   end if
   
   # Add callback data to cache
   __extensionPropertySet tCacheIndex, "callback_target", pCallbackObject
   __extensionPropertySet tCacheIndex, "callback_handler", pCallbackMessage
   __extensionPropertySet tCacheIndex, "name", "New Extension"
   
   # AL-2015-03-06: [[ Bug 14820 ]] Set the type so that the icon is correct while downloading
   __extensionPropertySet tCacheIndex, "type", pType
   return tCacheIndex for value
end __extensionDownloadBegin

private command __extensionUpdateUIWithPackage pCacheIndex, pPath
   # Get initial name from file
   set the itemdel to "."
   local tName
   put pPath into tName
   delete the last item of tName
   repeat while the last item of tName is a number
      delete the last item of tName
   end repeat
   __extensionPropertySet pCacheIndex, "name", tName
   
   # Send update to refresh UI with new package installation
   doExtensionsChanged
end __extensionUpdateUIWithPackage

# Download the extension
private command __extensionDownload pCacheIndex
   # Check the file extension is correct
   local tURL
   put __extensionPropertyGet(pCacheIndex,"package_url") into tURL
   
   set the itemdel to "."
   if the last item of tURL is not "lce" then 
      return __extensionError(pCacheIndex, \
            "The package must have the file extension 'lce':" && tURL)
   end if
   
   local tPackageFilePath
   set the itemdel to "/"
   put the last item of tURL into tPackageFilePath
   
   __extensionPropertySet pCacheIndex, "download_package_path", oxtIDESpecialFolderPath("downloading extensions") & slash & tPackageFilePath
   __extensionPropertySet pCacheIndex, "status", "downloading"
   __extensionPropertySet pCacheIndex, "progress_message", "Downloading"
   __extensionPropertySet pCacheIndex, "progress", 0
   __extensionPropertySet pCacheIndex, "label", tPackageFilePath
   __extensionPropertySet pCacheIndex, "downloaded_from_store", true
   
   __extensionUpdateUIWithPackage pCacheIndex, tPackageFilePath
   
   # Update progress
   __extensionSendProgressUpdate pCacheIndex, "Downloading", 0
   
   # Download the extension to a file
   libURLDownloadToFile tURL, __extensionPropertyGet(pCacheIndex,"download_package_path"), "extensionDownloaded"
end __extensionDownload

on extensionDownloaded pURL, pDownloadStatus
   __extensionDownloaded pURL, pDownloadStatus
end extensionDownloaded

# Dowload complete
private command __extensionDownloaded pURL, pDownloadStatus
   # Get the index of the extension
   local tCacheIndex
   
   put __extensionCacheID("package_url", pURL) into tCacheIndex
   
   # Update progress
   __extensionSendProgressUpdate tCacheIndex, "Download Complete", 100
   
   local tPath
   put __extensionPropertyGet(tCacheIndex,"download_package_path") into tPath
   oxtIDEExtensionInstall tPath
end __extensionDownloaded

# Verify extension package is valid
private command __extensionDownloadVerify pCacheIndex
   # Update progress
   __extensionSendProgressUpdate pCacheIndex, "Verifying extension", 0
   
   # Get the path to the extension
   local tExtensionPath
   put __extensionPropertyGet(pCacheIndex, "download_package_path") into tExtensionPath
   
   # Check the package exists
   if there is not a file tExtensionPath then 
      return __extensionError(pCacheIndex, \
            "Package does not exist: " && tExtensionPath)
   end if
   
   # Check the file extension is valid
   set the itemdel to "."
   if the last item of tExtensionPath is not "lce" then 
      return __extensionError(pCacheIndex, "The package extension '" & \
            the last item of tExtensionPath&"' is not valid." && \
            " Must be 'lce'.")
   end if
   
   # Ensure the zip contains the things we expect
   local tManifestDataA
   extensionValidateLCEPackage tExtensionPath, tManifestDataA
   if the result is not empty then
      return the result
   end if
   
   repeat for each key tKey in tManifestDataA
      __extensionPropertySet pCacheIndex, tKey, tManifestDataA[tKey]
   end repeat
   
   # Build the type ID from the name and version
   __extensionPropertySet pCacheIndex, "type_id", \
         tManifestDataA["name"] & "." & tManifestDataA["version"]
end __extensionDownloadVerify

private command __extensionInstall pCacheIndex, pPackage
   local tName, tTypeId, tInstallPath
   put __extensionPropertyGet(pCacheIndex, "name") into tName
   put __extensionPropertyGet(pCacheIndex, "type_id") into tTypeId
   put oxtIDESpecialFolderPath("user extensions") & slash & tTypeId into tInstallPath
   oxtIDEEnsurePath tInstallPath
   
   __extensionInstallRemoveOlderVersions pCacheIndex, tName, 15
   __extensionInstallExtract pCacheIndex, tInstallPath, tTypeID, pPackage, 30
   __extensionInstallCopyInterfaceFile pCacheIndex, tName, tInstallPath, 50
   __extensionInstallLoad pCacheIndex, tName, tInstallPath, 80
   __extensionInstallFinalise pCacheIndex, tTypeID
end __extensionInstall

on __extensionInstallRemoveOlderVersions pCacheIndex, pName, pProgress
   __extensionSendProgressUpdate pCacheIndex, "Removing older versions", pProgress
   
   repeat for each key tCacheIndex in sExtensions
      if tCacheIndex is pCacheIndex then next repeat
      if sExtensions[tCacheIndex]["name"] is pName then
         oxtIDEExtensionUninstall tCacheIndex
      end if
   end repeat
end __extensionInstallRemoveOlderVersions

private command __extensionPackageExtract pPackage, pTargetFolder
   # Extract the icon,docs and executable module into the folder
   oxtZipOpenArchive pPackage, "read"
   
   # Work out the root of the zip
   local tZipItems, tZipRoot
   put oxtZipEnumerateItems(pPackage) into tZipItems
   if the last char of line 1 of tZipItems is "/" then
      put line 1 of tZipItems into tZipRoot
   else
      put empty into tZipRoot
   end if
   
   # Extract all the files
   local tDirectory
   set the itemdel to slash
   repeat for each line tFile in tZipItems
      put pTargetFolder & slash & item 1 to -2 of tFile into tDirectory
      oxtIDEEnsurePath(tDirectory)
      oxtZipExtractItemToFile pPackage, tFile, pTargetFolder & slash & tFile
   end repeat 
   
   oxtZipCloseArchive pPackage
end __extensionPackageExtract

# Extract the extension files
private command __extensionInstallExtract pCacheIndex, pFinalPath, pTypeId, pPackage, pProgress
   # Update progress
   __extensionSendProgressUpdate pCacheIndex, "Extracting extension", pProgress
   
   __extensionPropertySet pCacheIndex, "install_path", pFinalPath 
   
   # Extract into final directory
   __extensionPackageExtract pPackage, pFinalPath
end __extensionInstallExtract

private command __extensionInstallCopyInterfaceFile pCacheIndex, pName, pInstallFolder, pProgress
   # Update progress
   __extensionSendProgressUpdate pCacheIndex, "Copying interface file", pProgress
   
   # AL-2015-03-15: [[ Bug 15008 ]] Move interface file to interface folder
   local tInterfaceFile, tInterfacePath
   put pName & ".lci" into tInterfaceFile
   put pInstallFolder & slash & tInterfaceFile into tInterfacePath
   
   if there is a file tInterfacePath then
      local tTargetFolder
      put oxtIDESpecialFolderPath("user extensions") & slash & \
            "interface" into tTargetFolder
      oxtIDEEnsurePath tTargetFolder
      oxtCopyFile tInterfacePath, tTargetFolder & slash & tInterfaceFile
   end if
end __extensionInstallCopyInterfaceFile

private command __extensionInstallLoad pCacheIndex, pName, pInstallFolder, pProgress
   local tFolderData
   extensionFindInFolder pInstallFolder, true, false, tFolderData
   if tFolderData is empty then
      throw "extension missing from" && pInstallFolder
   end if
   
   local tDataA
   put tFolderData[pName][pInstallFolder] into tDataA["copies"][1]
   
   -- add any previously cached info
   union tDataA["copies"][1] with sExtensions[pCacheIndex] recursively
   
   local tExisting
   repeat for each key tExtensionID in sExtensions
      if tExtensionID is pCacheIndex then next repeat
      if sExtensions[tExtensionID]["name"] is pName then
         put sExtensions[tExtensionID]["copies"] into tExisting
      end if
   end repeat
   
   repeat for each key tKey in tExisting
      put tExisting[tKey] into tDataA["copies"][tKey + 1]
   end repeat
   
   __extensionLoad pName, tDataA
end __extensionInstallLoad

# Delete installation files and original package
on __extensionInstallFinalise pCacheIndex, pTypeId
   # Delete temp package file
   if __extensionPropertyGet(pCacheIndex, "downloaded_from_store") then
      # Update progress
      __extensionSendProgressUpdate  pCacheIndex, "Removing temp files", 90
      local tTempInstallPackage
      put oxtIDESpecialFolderPath("downloading extensions") & slash & \
            pTypeId & ".lce" into tTempInstallPackage
      if there is a file tTempInstallPackage then
         oxtDeleteFile tTempInstallPackage
      end if
   end if
   
   # Update the cache
   __extensionSendProgressUpdate  pCacheIndex, "Complete", 100
   __extensionPropertySet pCacheIndex, "status", "installed"
   
   # Notify palettes
   __extensionsChanged
end __extensionInstallFinalise

##############################
# PRIVATE UNINSTALL
##############################

# Check if the widget to be uninstalled is in use
private command __extensionUninstallCheckInUse pCacheIndex, pProgress
   # Update progress
   if pCacheIndex is not a number then return __extensionError(pCacheIndex, "Could not remove extension '" & pCacheIndex & "' because it is not a valid index")
   
   __extensionSendProgressUpdate pCacheIndex, "Checking if extension is in use", pProgress
end __extensionUninstallCheckInUse

# Unload the extension
private command __extensionUninstallUnload pCacheIndex, pName, pProgress
   # Update progress
   __extensionSendProgressUpdate pCacheIndex, "Unloading extension", pProgress
   
   oxtIDEExtensionUnload pName
end __extensionUninstallUnload

# Delete the files associated to the extension
private command __extensionUninstallDeleteFiles pCacheIndex, pName, pInstallPath, pProgress
   # Update progress
   __extensionSendProgressUpdate pCacheIndex, "Deleting extension files", pProgress
   
   # Make sure the path contains the folder extension as a check before deleting a folder
   if pInstallPath begins with oxtIDESpecialFolderPath("user extensions") then
      oxtDeleteFolder pInstallPath
   end if
   
   # AL-2015-03-15: [[ Bug 15008 ]] Delete interface file from interface folder
   local tInterfaceFile
   put pName & ".lci" into tInterfaceFile
   if there is a file (oxtIDESpecialFolderPath("user extensions") & slash & "interface" & slash & tInterfaceFile) then
      oxtDeleteFile oxtIDESpecialFolderPath("user extensions") & slash & "interface" & slash & tInterfaceFile
   end if
end __extensionUninstallDeleteFiles

-- OXT-Beyond: the stacks that the extension's folder held are taken out
-- of memory once the extension is unloaded. Unloading a script library
-- tells it to finish (extensionFinalize) and takes it out of use, but its
-- stack stayed in memory after its files were deleted. Installing it
-- again, or a newer version (which uninstalls the older first), then met
-- a stack of the same name already open: the IDE asked whether to save or
-- purge it, and whichever was chosen the library loaded was the old stack
-- in memory, not the new file, until the IDE was started again (bwmilby,
-- forum, 2026-12-05). Only a folder of the user's extensions, whose
-- files the uninstall deletes; messages are locked, as the IDE purges a
-- stack (reloadStack), so nothing of the extension runs as it goes.
private command __extensionUninstallRemoveStacks pInstallPath
   local tStack, tFile, tGone, tLock
   if pInstallPath is empty or \
         not (pInstallPath begins with oxtIDESpecialFolderPath("user extensions") & slash) then
      exit __extensionUninstallRemoveStacks
   end if
   repeat for each line tStack in the mainStacks
      if tStack is empty or there is not a stack tStack then next repeat
      put the effective filename of stack tStack into tFile
      if tFile begins with pInstallPath & slash then
         put tStack & return after tGone
      end if
   end repeat
   put the lockMessages into tLock
   repeat for each line tStack in tGone
      if there is not a stack tStack then next repeat
      dispatch "oxtAOUpdateForDeleteStack" with tStack
      lock messages
      delete stack tStack
      set the lockMessages to tLock
   end repeat
end __extensionUninstallRemoveStacks

private command __extensionUninstallDeletePreferences pCacheIndex, pName, pProgress
   # Update progress
   __extensionSendProgressUpdate pCacheIndex, "Deleting preferences", pProgress
   
   oxtIDEDeletePreferenceSet pName
end __extensionUninstallDeletePreferences

private command __extensionUnload pCacheIndex, pName, pProgress
   # Update progress
   __extensionSendProgressUpdate pCacheIndex, "Unloading extension", pProgress
   
   oxtIDEExtensionUnload pName
end __extensionUnload

private command __extensionUninstallComplete pCacheIndex
   # Notify IDE uninstallation complete
   __extensionSendProgressUpdate pCacheIndex, "Complete", 100
   delete variable sExtensions[pCacheIndex]
end __extensionUninstallComplete

-- OXT-Beyond: the API and library name an extension's docs have in the
-- docs database (oxtIDEGetExtensionDocsData in revidelibrary files them
-- under its API and title), and whether the IDE ships it
private function __extensionDocsKey pCacheIndex
   local tDocsA
   if pCacheIndex is not a number then
      return tDocsA
   end if
   put __TypeToAPI(__extensionPropertyGet(pCacheIndex, "type")) into tDocsA["api"]
   put __extensionPropertyGet(pCacheIndex, "title") into tDocsA["title"]
   if tDocsA["title"] is empty then
      -- (the docs' own name, which is most often the extension's)
      put __extensionPropertyGet(pCacheIndex, "name") into tDocsA["title"]
   end if
   put __extensionPropertyGet(pCacheIndex, "ide") is true into tDocsA["ide"]
   return tDocsA
end __extensionDocsKey

-- OXT-Beyond: the docs of an extension the user installed go into the
-- docs database, which the Script Editor, the xTalk Assistant and the MCP
-- bridge look entries up in, and stayed there after it was uninstalled
-- (openxtalk.org p=25441). They go now, and so do the docs cached for it,
-- so that the extension installed again, or its next version (whose
-- install uninstalls this one first), writes its docs afresh. An extension
-- the IDE ships keeps its entries: its files stay (the uninstall deletes
-- only what is in the user's extensions folder), and it loads again at the
-- next start. Nothing here stops the uninstall
private command __extensionUninstallDeleteDocs pName, pDocsA
   if pName is empty or pDocsA["title"] is empty or pDocsA["ide"] is true then
      exit __extensionUninstallDeleteDocs
   end if
   try
      ideDocsRemoveLibrary pDocsA["api"], pDocsA["title"]
   catch tError
   end try

   -- (the docs cache's folder, "IDE", is beside the extensions')
   local tCacheFolder
   put oxtEnvironmentUserDocsPath() into tCacheFolder
   if tCacheFolder is not empty and pName is not "IDE" and \
         there is a folder (tCacheFolder & slash & pName) then
      try
         oxtDeleteFolder tCacheFolder & slash & pName
      catch tError
      end try
   end if
end __extensionUninstallDeleteDocs

##############################
# PRIVATE SHARED
##############################
private command __ProcessInspectorMetadata @xMetadataA
   repeat for each key tKey in xMetadataA
      local tLabel, tSection
      if xMetadataA[tKey]["section"] is empty then
         put "Basic" into xMetadataA[tKey]["section"]
      end if
      
      if xMetadataA[tKey]["label"] is empty then
         put tKey into xMetadataA[tKey]["label"]
      end if
      
      # Process value options, default and delimiter
      replace comma with return in xMetadataA[tKey]["options"]
      replace "\n" with return in xMetadataA[tKey]["delimiter"]
      if xMetadataA[tKey]["default"] is not empty then
         replace "\n" with return in xMetadataA[tKey]["default"]
      end if
      
      if xMetadataA[tKey]["user_visible"] is empty then
         put true into xMetadataA[tKey]["user_visible"]
      end if
      
      if xMetadataA[tKey]["properties"] is not empty then
         -- If there is a 'properties' value, delete the key
         -- and replace it with that value
         local tInfo, tNewKey
         put xMetadataA[tKey] into tInfo
         put tInfo["properties"] into tNewKey
         delete variable xMetadataA[tKey]
         delete variable tInfo["properties"]
         put tInfo into xMetadataA[tNewKey]
      end if
   end repeat
end __ProcessInspectorMetadata

private function __extensionPropertyInfoFromManifest pId, pManifestPath
   if not there is a file pManifestPath then return empty
   # Create the XML tree
   local tXMLTree, tProperties, tExtensionData, tPropertyNodes
   put oxtXMLCreateTreeFromFile(pManifestPath,true,true,false) into tXMLTree
   
   put oxtXMLChildNames(tXMLTree,"package",return,"property",true) into tPropertyNodes
   
   local tCacheID
   put __extensionCacheID("name", pID) into tCacheId
   
   local tPropertyNames, tPropertyXMLData, tPropNameList, tMaxOrder
   repeat for each line tPropertyNode in tPropertyNodes      
      local tName
      put oxtXMLAttribute(tXMLTree,"package" & "/" & tPropertyNode,"name") into tName
      put __extensionPropertyGet(tCacheId, tName) into tPropertyXMLData[tName]["data"]
      put oxtXMLAttribute(tXMLTree,"package" & "/" & tPropertyNode,"set") into \
            tPropertyXMLData[tName]["set"]
      put oxtXMLAttribute(tXMLTree,"package" & "/" & tPropertyNode,"get") into \
            tPropertyXMLData[tName]["get"]
      put tName into tPropNameList[tPropertyNode]
      put max(tMaxOrder, tPropertyXMLData[tName]["data"]["order"]) into tMaxOrder
   end repeat
   
   -- Sort by ordered props, then by order of appearance
   repeat for each line tPropertyNode in tPropertyNodes
      if tPropertyXMLData[tPropNameList[tPropertyNode]]["data"]["order"] \
            is empty then
         add 1 to tMaxOrder 
         put tMaxOrder into tPropertyXMLData[tPropNameList[tPropertyNode]]["data"]["order"]
      end if
   end repeat
   
   put the keys of tPropertyXMLData into tPropertyNames
   sort tPropertyNames by tPropertyXMLData[each]["data"]["order"]
   
   local tPropertyDataA
   repeat for each line tProperty in tPropertyNames
      local tIDEPropertyInfo, tPropertyInfoA
      put tPropertyXMLData[tProperty]["data"] into tPropertyInfoA
      put oxtIDEPropertyInfo(tProperty) into tIDEPropertyInfo
      if tIDEPropertyInfo is not empty then
         union tPropertyInfoA with tIDEPropertyInfo
         put tPropertyInfoA into tPropertyDataA[tProperty]
      else
         put tPropertyInfoA into tPropertyDataA[tProperty]
      end if
      
      local tReadOnly, tSetter
      put tPropertyXMLData[tProperty]["set"] into tSetter
      if tSetter is empty or tSetter begins with "xmlerr" then
         put true into tReadOnly
      else
         put false into tReadOnly
      end if
      put tReadOnly into tPropertyDataA[tProperty]["read_only"]
      
      if tPropertyDataA[tProperty]["editor"] is empty then
         local tType
         put tPropertyXMLData[tProperty]["get"] into tType
         if tType is "Integer" or tType is "Real" then
            put "com.livecode.pi.number" into tPropertyDataA[tProperty]["editor"]
         else
            put "com.livecode.pi." & tolower(tType) into tPropertyDataA[tProperty]["editor"]
         end if
      end if
      # Tag the property as a widget property, so we can order them 
      # correctly after the built-in props for the given section
      put true into tPropertyDataA[tProperty]["widget_prop"]
   end repeat
   
   # Fetch property override metadata
   local tMetadataValue, tMetadataKey
   local tMetadataNodes, tMetadataA, tDataA
   put oxtXMLChildNames(tXMLTree, "package",return,"metadata",true) into tMetadataNodes
   repeat for each line tMetadata in tMetadataNodes
      put oxtXMLAttribute(tXMLTree,"package" & "/" & tMetadata,"key") into tMetadataKey
      put oxtXMLNodeContents(tXMLTree,"package" & "/" & tMetadata) into tMetadataValue
      if tMetadataValue is empty or tMetadataValue begins with "xmlerr" then
         put empty into tMetadataValue
      end if
      __SetMetadata tMetadataKey, tMetadataValue, tDataA
   end repeat
   
   repeat for each key tProperty in tDataA
      if tPropertyXMLData[tProperty] is not empty then
         next repeat
      end if
      local tIDEPropInfoA
      put oxtIDEPropertyInfo(tProperty) into tIDEPropInfoA
      if tIDEPropInfoA is not empty then
         # if this is a control property that we are overriding,
         # tData might be non-empty for the property even though
         # there was no property node in the XML
         union tPropertyDataA[tProperty] with tDataA[tProperty]
         
         # Now take any default property info that was not specified
         # in the manifest
         union tPropertyDataA[tProperty] with tIDEPropInfoA
      end if
   end repeat
   
   __ProcessInspectorMetadata tPropertyDataA
   
   oxtXMLDeleteTree tXMLTree
   return tPropertyDataA
end __extensionPropertyInfoFromManifest

command oxtIDEExtensionSetInfo pTypeID
   set the itemdelimiter to slash
   
   # Get the internal cache ID
   local tCacheIndex
   put __extensionCacheID("name", pTypeID) into tCacheIndex
   
   # Get the target folder
   local tFolder
   put __extensionPropertyGet(tCacheIndex, "install_path") into tFolder
   
   # Get information from the download package path if the manifest was not found
   if tFolder is empty then
      put item 1 to -2 of __extensionPropertyGet(tCacheIndex, "download_package_path") into tFolder
   end if
   
   local tManifest
   put tFolder & slash & "manifest.xml" into tManifest
   if there is not a file tManifest then 
      exit oxtIDEExtensionSetInfo
   end if
   
   __extensionSetExtensionInfoFromManifest tCacheIndex, tManifest
   __extensionSetPropertyInfoFromManifest pTypeID, tManifest
   
   # Set the default name
   local tTitle
   put __extensionPropertyGet(tCacheIndex, "title") into tTitle
   put tTitle into sExtensionProperties[pTypeID]["name"]["default"]
   
end oxtIDEExtensionSetInfo

private command __extensionSetExtensionInfoFromManifest pCacheIndex, pManifestPath
   local tDataA
   oxtIDEExtensionFetchMetadata pManifestPath, tDataA
   
   repeat for each key tKey in tDataA
      __extensionPropertySet pCacheIndex, tKey, tDataA[tKey]
   end repeat
end __extensionSetExtensionInfoFromManifest

private command __extensionSetPropertyInfoFromManifest pID, pManifest
   local tPropertyInfo
   put __extensionPropertyInfoFromManifest(pId, pManifest) into tPropertyInfo
   put tPropertyInfo into sExtensionProperties[pID]
end __extensionSetPropertyInfoFromManifest

private function __extensionError pCacheIndex, pErrorMessage
   __extensionSendProgressUpdate pCacheIndex, "Error:" && pErrorMessage, 100
   return pErrorMessage
end __extensionError

-- Every extension the IDE loads, unloads, installs or uninstalls comes
-- here, so at start-up it runs once per extension. The notice waits 10
-- milliseconds and a later change cancels it, so one batch of changes
-- sends ideExtensionsChanged once; the dark mode hook below runs with it,
-- once a batch too. It used to run on every call: a theme pass and an
-- IDEToDarkMode or IDEToLightMode waiting for each extension, hundreds
-- of them pending in a slow start (the IDE tour's step
-- extensions-theme-pass counts them)
local sExtensionsChangedMsg, sExtensionsThemeMsg

# Send notication that widget has been added/removed
on doExtensionsChanged
   ideMessageSend "ideExtensionsChanged"
end doExtensionsChanged

-- The end of a batch: the dark mode hook, then the notice
on doExtensionsChangedBatch
   put empty into sExtensionsChangedMsg
   __extensionsThemeHook
   doExtensionsChanged
end doExtensionsChangedBatch

private command __extensionsChanged
   if sExtensionsChangedMsg is not empty then
      cancel sExtensionsChangedMsg
   end if
   send "doExtensionsChangedBatch" to me in 10 millisecs
   put the result into sExtensionsChangedMsg
end __extensionsChanged

-- dark mode hook (Paul McClernan): setAllToDarkMode or setAllToLightMode
-- where a stack in use has it, then IDEToDarkMode or IDEToLightMode, as
-- before; a hook message still waiting from the last batch is not sent
-- twice
private command __extensionsThemeHook
   if sExtensionsThemeMsg is not empty then
      cancel sExtensionsThemeMsg
   end if
   get the cDarkMode of stack "revPreferences"
   if it is true then
      try
         setAllToDarkMode
      end try
      send "IDEToDarkMode" to me in 0 millisecs
   else
      try
         setAllToLightMode
      end try
      send "IDEToLightMode" to me in 0 millisecs
   end if
   put the result into sExtensionsThemeMsg
end __extensionsThemeHook

# Sent progress update on installation of widget
on __extensionSendProgressUpdate pCacheIndex, pMessage, pProgress
   # Get progress information for extension
   __extensionPropertySet pCacheIndex, "progress_message", pMessage
   __extensionPropertySet pCacheIndex, "progress", pProgress
   
   local tName
   put __extensionPropertyGet(pCacheIndex, "name") into tName
   ideMessageSend "ideExtensionStatusChanged", (tName & comma & pMessage & comma & pProgress)
end __extensionSendProgressUpdate

private function __fetchExtensionManifestData pFolder, pExtFile
   local tDataA
   oxtIDEExtensionFetchMetadata pFolder & slash & "manifest.xml", tDataA
   # If we couldn't fetch a type id, or there was no manifest then the result will not be empty
   if the result is not empty then
      put "Invalid manifest" into tDataA["error"]
      put "error" into tDataA["status"]
   end if
   return tDataA
end __fetchExtensionManifestData

private command __extensionAddDependenciesToRequiresArray \
         pExtension, @xRequiresA, @xExtensions

   local tDependentsA
   put oxtIDEExtensionProperty(pExtension, "requires") into tDependentsA

   repeat for each element tElement in tDependentsA
      if tElement is not among the keys of xRequiresA then
         __extensionAddDependenciesToRequiresArray \
               tElement, xRequiresA, xExtensions
      end if
      addToList tElement, xRequiresA[pExtension]
   end repeat

   put empty into xExtensions[pExtension]
end __extensionAddDependenciesToRequiresArray

function oxtIDEExtensionsOrderByDependency pExtensions
   # Accumulate an array of dependencies
   local tRequiresA, tExtensions
   repeat for each line tExtension in pExtensions
      __extensionAddDependenciesToRequiresArray \
            tExtension, tRequiresA, tExtensions
   end repeat
   
   return extensionOrderByDependency(the keys of tExtensions, tRequiresA)
end oxtIDEExtensionsOrderByDependency

private function isUserExtension pData
   if pData["ide"] then 
      return 1
   end if
   return 0
end isUserExtension

private command addToList pElement, @xArray
   put pElement into xArray[the number of elements in xArray + 1]
end addToList

on __extensionsLoad
   local tDataA
   local tDisableExt -- modular 13-4-24 tperry
   # Fetch all the available data about extensions in the search paths
   local tFoldersA, tExtensionFolder
   put oxtIDEExtensionFolders() into tFoldersA
   if (the cDisableBrowserWidget of stack "revPreferences" is true) then put "com.livecode.widget.browser" & return after tDisableExt
   filter lines of tDisableExt without empty
   repeat for each key tKey in tFoldersA
      put tFoldersA[tKey] into tExtensionFolder
      repeat for each line tFolder in folders(tExtensionFolder)
         if tFolder begins with "." then next repeat
         if tDisableExt contains tFolder then next repeat -- don't load if this should be disabled (modular)
         if tFolder is among the items of "downloading,temp,uninstalled" then next repeat
         local tExtFolder
         put tExtensionFolder & slash & tFolder into tExtFolder
         extensionFindInFolder tExtFolder, tKey is "user", true, tDataA
      end repeat
   end repeat
   
   # Now loop through, checking the status of them
   local tExtensionsList, tExtensionsA, tExtensionCount, tExtensionCopyCount, tExtensionDataA
   put the keys of tDataA into tExtensionsList
   sort tExtensionsList
   
   local tToLoadA, tDependentsA, tRequiresA
   set the itemdel to ","
   put 1 into tExtensionCount
   repeat for each line tTypeID in tExtensionsList
      put 1 into tExtensionCopyCount
      local tCopyFolders
      put the keys of tDataA[tTypeID] into tCopyFolders
      -- give priority to user extensions. If there are multiple
      -- then further resolve by alphabetical order of full filename
      sort tCopyFolders
      sort tCopyFolders ascending numeric by isUserExtension(tDataA[tTypeID][each])
      -- OXT-Beyond: walk the sorted list, not the keys of the array (whose
      -- order is arbitrary), so that copy 1, the only one __extensionLoad
      -- loads, is the user-installed copy when there is one. OXT-Beyond ships
      -- extensions built in (the xTalk Suite ones) that users may also have
      -- installed themselves; before this, which copy loaded was random.
      repeat for each line tFolder in tCopyFolders
         put tDataA[tTypeID][tFolder] into tExtensionDataA["copies"][tExtensionCopyCount]
         put tFolder into tExtensionDataA["copies"][tExtensionCopyCount]["install_path"]
         add 1 to tExtensionCopyCount
      end repeat
      put tExtensionDataA into tToLoadA[tTypeID]
      
      put tExtensionDataA["copies"][1]["requires"] into tDependentsA
      repeat for each element tElement in tDependentsA
         addToList tElement, tRequiresA[tTypeId]
      end repeat
      put empty into tExtensionDataA
   end repeat
   
   local tLoadOrder
   put extensionOrderByDependency(tExtensionsList, tRequiresA) into \
         tLoadOrder
   
   repeat for each line tLine in tLoadOrder
      # Extension utils is explicitly loaded
      if tLine is kExtensionUtils then
         next repeat
      end if
      __extensionLoad tLine, tToLoadA[tLine]
   end repeat
end __extensionsLoad

# Calls Weservice and returns updates
function __extensionUpdates
end __extensionUpdates

# Returns the ID of the internal array given the extension typeID
private function __extensionCacheID pPropertyToSearch, pValue
   repeat for each key tExtensionID in sExtensions
      if sExtensions[tExtensionID][pPropertyToSearch] is pValue then
         return tExtensionID
      end if
   end repeat
end __extensionCacheID

# OXT-Beyond: a new entry's index, one past the highest in use. LiveCode
# took "the number of elements of sExtensions + 1", which is the index of
# the newest entry once any entry has been removed (an uninstall, an older
# version replaced, a package installed again from somewhere else): the
# next install then wrote over that entry. Installing the Box2Dxt Kit
# right after Box2D overwrote Box2D's entry, and the Kit was refused with
# "Dependency org.openxtalk.box2dxt not available" (Emily-Elizabeth,
# forum, 2026-11-15). With no gaps the index is the same as before.
private function __extensionNewCacheIndex
   local tMax
   put 0 into tMax
   repeat for each key tExtensionID in sExtensions
      if tExtensionID is an integer and tExtensionID > tMax then
         put tExtensionID into tMax
      end if
   end repeat
   return tMax + 1
end __extensionNewCacheIndex

private command __extensionCacheRemove pIndex
   delete variable sExtensions[pIndex]
end __extensionCacheRemove

# Gets a property from the internal extension cache
function __extensionPropertyGet pCacheIndex, pProperty
   return sExtensions[pCacheIndex][pProperty]
end __extensionPropertyGet

# Sets a property in the internal extension cache
on __extensionPropertySet pCacheIndex, pProperty, pValue
   put pValue into sExtensions[pCacheIndex][pProperty]
end __extensionPropertySet

# Loads an extension
private command __extensionLoad pID, pExtensionDataA
   local tLoadedDataA, tToLoadA
   # Only try to load the first copy in the load order
   put pExtensionDataA["copies"][1] into tToLoadA
   
   local tFolder, tVersion, tStatus, tError, tIDEExtension, tSourceFile, tSourceType
   put tToLoadA["install_path"] into tFolder
   put tToLoadA["version"] into tVersion
   put tToLoadA["status"] into tStatus
   put tToLoadA["error"] into tError
   put tToLoadA["ide"] into tIDEExtension
   put tToLoadA["source_file"] into tSourceFile
   put tToLoadA["source_type"] into tSourceType
   oxtIDEExtensionLoad tSourceType, pID, tFolder, tVersion, tStatus, \
         tError, tIDEExtension, tSourceFile, tToLoadA, true
end __extensionLoad

private command __MapCodeLibraryForIDE pFolder
   local tLibraries
   if oxtEnvironmentIsInstalled() and \
         pFolder begins with oxtEnvironmentToolsPath() and \
         the platform is "MacOS" then
      -- special case bundled extensions must load code from within MacOS dir
      -- the libs to load should be in Contents/MacOS/<extension>/
      local tExtension
      set the itemDelimiter to slash
      put item -2 of pFolder into tExtension
      
      put files(specialFolderPath("engine") & "/" & tExtension) & return & \
            folders(specialFolderPath("engine") & "/" & tExtension) into tLibraries
      filter tLibraries without ".*"
      
      if tLibraries is not empty then
         set the itemDelimiter to "."
         repeat for each line tLibrary in tLibraries
            -- remove extension
            delete the last item of tLibrary
            if tLibrary is not empty then
               set the revLibraryMapping[tLibrary] to "./" & tExtension & "/" & tLibrary
               return empty
            end if
         end repeat
      end if
   end if
   
   -- code folders should be platform ID triples however for the
   -- time being as we have no way to access the data required to 
   -- determine the options section of the platform ID so we filter only
   -- arch and platform and hope for the best. Ideally we would have
   -- access to a build options string and give a complete match precedence.
   local tCodeFolders
   put folders(pFolder) into tCodeFolders
   switch the platform
      case "MacOS"
         filter tCodeFolders with "*-mac*"
         break
      case "Win32"
         filter tCodeFolders with "*-win32*"
         break
      default
         filter tCodeFolders with "*-"& toLower(the platform) & "*"
         break
   end switch
   
   local tFilteredCodeFolders
   filter tCodeFolders with the processor & "-*" into tFilteredCodeFolders
   split tFilteredCodeFolders by return as set
   if the platform is "MacOS" then
      -- explicit processor should take precedence over universal builds but
      -- in the event multiple libraries are included and some are universal
      -- we must merge
      local tUniveralFilteredCodeFolders
      filter tCodeFolders with "universal-*" into tUniveralFilteredCodeFolders
      split tUniveralFilteredCodeFolders by return as set
      union tFilteredCodeFolders with tUniveralFilteredCodeFolders
   end if
   
   repeat for each key tFolder in tFilteredCodeFolders
      put files(pFolder & "/" & tFolder) & return & \
            folders(pFolder & "/" & tFolder) into tLibraries
      filter tLibraries without ".*"
      
      if tLibraries is not empty then
         set the itemDelimiter to "."
         repeat for each line tLibrary in tLibraries
            -- remove extension
            delete the last item of tLibrary
            if tLibrary is not empty then
               set the revLibraryMapping[tLibrary] to pFolder & "/" & tFolder & "/" & tLibrary
            end if
         end repeat
      end if
   end repeat
end __MapCodeLibraryForIDE

private command __LoadExtension pCacheIndex, pExtensionType, pSourceType, \
      pSourceFile, pFolder, pStatus, @xError
   oxtInternal__Log "Message", the params
   if xError is empty then
      local tFileToLoad
      if not __extensionNeedsLoad(pExtensionType) then
         put "installed" into pStatus
      else
         if pSourceType is "lcb" then
            local tResources, tModule, tCode
            put oxtIDEExtensionModuleFileInFolder(pFolder) into tFileToLoad
            put pFolder & slash & tFileToLoad into tModule
            put pFolder & slash & "resources" into tResources
            put pFolder & slash & "code" into tCode
            # map code before loading extension
            if there is a folder tCode then
               __MapCodeLibraryForIDE tCode
            end if
            # If we have a resources folder then load with resource path
            if there is a folder tResources then
               load extension from file tModule with resource path tResources
            else
               load extension from file tModule
            end if
         else
            set the itemdelimiter to "."
            revInternal__LoadLibrary item 1 of pSourceFile, pFolder & slash & pSourceFile
            put pSourceFile into tFileToLoad
         end if
         if the result is not empty then
            put toUpper(char 1 of the result) & \
                  char 2 to -1 of the result into xError
            put "error" into pStatus
         else
            put "installed" into pStatus
         end if
      end if
   end if
   __extensionPropertySet pCacheIndex, "status", pStatus
   __extensionPropertySet pCacheIndex, "error", xError
   __extensionPropertySet pCacheIndex, "file", tFileToLoad
   __extensionsChanged
end __LoadExtension

private command __revIDELCBExtensionLoad pID, pFolder, pVersion, pStatus, \
      pError, pIsIDEExtension, pSourceFile, pAdditionalInfoA, pIsStartup
   # Find entry in the cache if it exists
   local tCacheIndex
   put __extensionCacheID("install_path", pFolder) into tCacheIndex
   
   # If no entry is in the cache, create one
   if tCacheIndex is not a number then
      put __extensionNewCacheIndex() into tCacheIndex
      __extensionPropertySet tCacheIndex, "install_path", pFolder
   end if
   
   local tSupportFiles
   put pAdditionalInfoA["support_files"] into tSupportFiles
   local tLoadOnStartup
   if pError is empty then
      put pAdditionalInfoA["_ide"] is true or \
            oxtIDEExtensionGetLoadOnStartup(pID) into tLoadOnStartup
   end if
   if not pIsStartup or tLoadOnStartup is not false then
      __LoadExtension tCacheIndex, pAdditionalInfoA["type"], "lcb", pSourceFile, \
         pFolder, pStatus, pError
      -- If we have an error loading, try to recompile the extension
      if pError is not empty then
         if not pIsIDEExtension and pSourceFile is not empty then
            oxtIDEExtensionCompile pFolder, pSourceFile, tSupportFiles, pFolder, \
                  oxtIDEExtensionBytecodeFilename(true)
            if the result is empty then
               local tNewError
               __LoadExtension tCacheIndex, pAdditionalInfoA["type"], "lcb", \
                  pSourceFile, pFolder, pStatus, tNewError
               put tNewError into pError
            end if
         end if
      end if
   else
      __extensionPropertySet tCacheIndex, "status", "unloaded" 
   end if
   
   # Update name, status, error, and whether the extension comes with the IDE
   __extensionPropertySet tCacheIndex, "name", pID
   __extensionPropertySet tCacheIndex, "type_id", pID  & "." & pVersion 
   __extensionPropertySet tCacheIndex, "ide", pIsIDEExtension
   __extensionPropertySet tCacheIndex, "source_file", pSourceFile
   __extensionPropertySet tCacheIndex, "source_type", "lcb"
   __extensionPropertySet tCacheIndex, "support_files", tSupportFiles
   
   # Check for sample stacks
   __extensionPropertySet tCacheIndex, "samples", __extensionSampleStacks(pID,pFolder)
   
   # Store the extension's metadata
   oxtIDEExtensionSetInfo pID
   
   local tUserVisiblePref
   put oxtIDEGetPreferenceOfSet(pID, "uservisible") into tUserVisiblePref
   if tUserVisiblePref is not empty then
      __extensionPropertySet tCacheIndex, "uservisible", tUserVisiblePref
   end if
   
   # Deal with the various icon possibilities
   if sExtensionProperties[pID]["svgicon"] is empty then
      local tIconPath
      put pFolder & "/support/icon.png" into tIconPath
      if there is a file tIconPath then
         __extensionPropertySet tCacheIndex, "icon", tIconPath
      end if
   end if
   
   # Load the default script if there is one
   local tDefaultScript
   put oxtIDEExtensionFetchDefaultScript(pFolder, pID, true) into tDefaultScript
   __extensionPropertySet tCacheIndex, "defaultScript", tDefaultScript
   
   # Generate extension API from source if there is not one present in the folder
   # Don't do in an installed IDE as we might not be able to generate the files in the appropriate location
   if not oxtEnvironmentIsInstalled() and not there is a file (pFolder & slash & "api.lcdoc") then
      oxtIDEExtensionUpdateAPI pFolder, pSourceFile
   end if
   
   return pError
end __revIDELCBExtensionLoad

private command addToStringList @xList, pValue, pDel
   if pDel is empty then put return into pDel
   if xList is empty then
      put pValue into xList
   else
      put pDel & pValue after xList
   end if
end addToStringList

private function __UseTypeToKey pUseType
   switch pUseType
      case "android permission"
         return "android.permissions"
      case "android feature"
         return "android.features"
   end switch
end __UseTypeToKey

private function __extensionHasID pType
   switch pType
      case "snippet"
         return false
      default
         return true
   end switch
end __extensionHasID

private function __extensionNeedsLoad pType
   switch pType
      case "snippet"
      case "sample"
         return false
      default
         return true
   end switch
end __extensionNeedsLoad

private command __revIDELCSExtensionLoad pFullPath, pFolder, pVersion, pStatus, \
      pError, pIsIDEExtension, pSourceFile, pAdditionalInfoA, pIsStartup
   
   # Find entry in the cache if it exists
   local tCacheIndex
   put __extensionCacheID("install_path", pFolder) into tCacheIndex
   
   # If no entry is in the cache, create one
   if tCacheIndex is not a number then
      put __extensionNewCacheIndex() into tCacheIndex
      __extensionPropertySet tCacheIndex, "install_path", pFolder
   end if
   
   if pAdditionalInfoA is empty then
      put __fetchExtensionManifestData(pFolder, pSourceFile) into pAdditionalInfoA
   end if
   
   local tType
   put pAdditionalInfoA["type"] into tType
   
   # Update name, status, error, and whether the extension comes with the IDE
   local tId
   if __extensionHasID(tType) then
   try
      put the short name of stack (pFolder & slash & pSourceFile) into tId
   catch pError
   end try
   else
      # The manifest should contain an id
      put pAdditionalInfoA["name"] into tId
   end if
   
   local tLoadOnStartup
   if pError is empty and __extensionNeedsLoad(tType) then
      put oxtIDEExtensionGetLoadOnStartup(tID) into tLoadOnStartup
   end if
   if not pIsStartup or (tLoadOnStartup is not false) then   
      __LoadExtension tCacheIndex, tType, "lcs", pSourceFile, pFolder, pStatus, pError
   else
      __extensionPropertySet tCacheIndex, "status", "unloaded" 
   end if
   
   __extensionPropertySet tCacheIndex, "name", tId
   __extensionPropertySet tCacheIndex, "type_id", tId  & "." & pVersion 
   
   __extensionPropertySet tCacheIndex, "author", pAdditionalInfoA["author"]
   __extensionPropertySet tCacheIndex, "title", pAdditionalInfoA["title"]
   __extensionPropertySet tCacheIndex, "svgicon", pAdditionalInfoA["svgicon"]
   __extensionPropertySet tCacheIndex, "version", pAdditionalInfoA["version"]
   
   repeat for each key tKey in pAdditionalInfoA["uses"]
      local tSettingString
      put empty into tSettingString
      -- store info about settings (android permissions etc)            
      repeat for each element tSetting in pAdditionalInfoA["uses"][tKey]
         addToStringList tSettingString, tSetting, ","
      end repeat
      __extensionPropertySet tCacheIndex, __UseTypeToKey(tKey), tSettingString
   end repeat
   
   __extensionPropertySet tCacheIndex, "source_file", pSourceFile
   __extensionPropertySet tCacheIndex, "ide", pIsIDEExtension
   __extensionPropertySet tCacheIndex, "source_type", "lcs"
   __extensionPropertySet tCacheIndex, "type", pAdditionalInfoA["type"]
   __extensionPropertySet tCacheIndex, "uservisible", true
   __extensionPropertySet tCacheIndex, "support_files", pAdditionalInfoA["support_files"]

   # OXT-Beyond: keep the handlers the manifest names, as an LCB
   # extension's are kept (oxtIDEExtensionSetInfo), so that "Search for
   # required inclusions" finds the library in a stack that calls them
   # (oxtIDEExtensionLibraryHandlers). A script library's manifest names
   # them only when it asks to (extensionGenerateManifestForLCSExtension);
   # for any other, this is empty, as it was before.
   __extensionPropertySet tCacheIndex, "handlers", pAdditionalInfoA["handlers"]

   # OXT-Beyond: keep the extensions the manifest requires, as an LCB
   # extension's are kept (oxtIDEExtensionSetInfo). The standalone builder
   # includes what an included extension requires by them
   # (oxtIDEExtensionsOrderByDependency); without them a script library
   # was included alone. tsNetCompat ticked in the Inclusions pane went
   # into a standalone without curlHelpers and the curlxt library it calls,
   # so tsNetPost failed there and worked in the IDE (neville,
   # openxtalk.org, 2026-12-08). The IDE loads extensions in the order of
   # their requires as before (__extensionsLoad reads the manifest's own)
   __extensionPropertySet tCacheIndex, "requires", pAdditionalInfoA["requires"]

   # Check for sample stacks, as LCB extensions do: without this the
   # Extension Manager could not open a script library's samples
   __extensionPropertySet tCacheIndex, "samples", __extensionSampleStacks(tId,pFolder)

   # Store the extension's property metadata
   --  oxtIDEExtensionSetInfo pID
   
   # Deal with the various icon possibilities
   if sExtensionProperties[tID]["svgicon"] is empty then
      local tIconPath
      put pFolder & "/support/icon.png" into tIconPath
      if there is a file tIconPath then
         __extensionPropertySet tCacheIndex, "icon", tIconPath
      end if
   end if
   
   # If this is not startup, then auto-launch snippet or sample stack
   if not pIsStartup then
      if tType is "snippet" then
         oxtIDEExtensionShowSnippet pFolder & slash & pSourceFile
      else if tType is "sample" then
         revIDEExtensionOpenSample pFolder & slash & pSourceFile
      end if
   end if
   return pError
end __revIDELCSExtensionLoad

command oxtIDEExtensionReload pTypeId
   local tCacheIndex
   put __extensionCacheID("name", pTypeID) into tCacheIndex
   if tCacheIndex is not a number then
      answer error "Can't reload" && pTypeID & ": restart required"
      exit oxtIDEExtensionReload
   end if
   local tError, tDataA
   put sExtensions[tCacheIndex] into tDataA
   __LoadExtension tCacheIndex, tDataA["type"], tDataA["source_type"], \
         tDataA["source_file"], tDataA["install_path"], \
         "", tError
   if tError is not empty then
      answer error tError 
   end if
end oxtIDEExtensionReload

command oxtIDEExtensionLoad pType, pID, pFolder, pVersion, pStatus, pError, \
      pIDEExtension, pSourceFile, pAdditionalInfoA, pIsStartup
   if pType is "lcb" then
      __revIDELCBExtensionLoad pID, pFolder, pVersion, pStatus, pError, \
            pIDEExtension, pSourceFile, pAdditionalInfoA, pIsStartup
   else if pType is "lcs" then
      __revIDELCSExtensionLoad pID, pFolder, pVersion, pStatus, pError, \
            pIDEExtension, pSourceFile, pAdditionalInfoA, pIsStartup
   end if
end oxtIDEExtensionLoad

function oxtIDEExtensionFetchDefaultScript pFolder, pCacheIndex, pValidate
   if there is a stack (pCacheIndex& ".__DefaultScript") then
      return the script of stack (pCacheIndex& ".__DefaultScript")
   end if
   
   local tDefaultScriptPath
   put pFolder & "/support/defaultscript.livecodescript" into tDefaultScriptPath
   
   if there is not a file tDefaultScriptPath then
      return empty
   end if
   
   lock messages
   try
      open stack tDefaultScriptPath
   catch tStackError
      return empty
   end try
   
   local tScript
   if tStackError is empty then
      if pValidate then
         if there is a stack (pCacheIndex& ".__DefaultScript") then
            put the script of stack (pCacheIndex & ".__DefaultScript") into tScript
         end if
      else
         put the script of stack tDefaultScriptPath into tScript
      end if
      delete stack tDefaultScriptPath
   end if
   unlock messages
   
   return tScript
end oxtIDEExtensionFetchDefaultScript

function __extensionSampleStacks pID, pFolder
   local tSampleFolder, tSamples, tSampleArray
   
   # Get the paths to sample satcks in the bundle
   put pFolder & slash & "samples" into tSampleFolder
   if there is a folder tSampleFolder then
      put files(tSampleFolder) into tSamples
      filter tSamples without ".*"
      repeat for each line tStack in tSamples
         put pFolder & slash & "samples/" & tStack into tSampleArray[tStack] 
      end repeat
   end if
   
   return tSampleArray
end __extensionSampleStacks

##############################
# CALLBACKS
##############################

on extensionUpdateDataReceived
end extensionUpdateDataReceived

-- At the moment, if the extension is of type module then assume
-- it provides an LCB API, and otherwise it provides an LCS API.
private function __TypeToAPI pType
   switch pType
      case "module"
         return "livecode_builder"
         break
      case "plugin"
         return "livecode_ide"
         break
      case "library"
      case "widget"
      default
         return "livecode_script"
         break
   end switch
end __TypeToAPI

function oxtIDEExtensionDocsData pForAPI
   local tExtensionsA
   put oxtIDEExtensions("", "installed", true) into tExtensionsA
   local tDataA, tCount
   repeat for each element tExtension in tExtensionsA
      if pForAPI is not empty and \
            __TypeToAPI(tExtension["type"]) is not pForAPI then
         next repeat
      end if
      add 1 to tCount
      put tExtension["install_path"] into tDataA[tCount]["folder"]
      put tExtension["title"] into tDataA[tCount]["title"]
      put tExtension["author"] into tDataA[tCount]["author"]
      put tExtension["source_file"] into tDataA[tCount]["source_file"]      
      put tExtension["source_type"] into tDataA[tCount]["source_type"]
      put tExtension["name"] into tDataA[tCount]["name"]
   end repeat
   return tDataA
end oxtIDEExtensionDocsData

on oxtIDEExtensionUpdateAPI pFolder, pExtensionSource
   if pExtensionSource is empty then
      local tFiles
      put files(pFolder) into tFiles
      filter tFiles with "*.lcb"
      if tFiles is empty then exit oxtIDEExtensionUpdateAPI
      put line 1 of tFiles into pExtensionSource
   end if
   
   # Check timestamps to see if API  is out of date.
   local tNeedUpdate, tError, tSource
   put pFolder & slash & pExtensionSource into tSource
   put oxtIDEIsFilesetStale(tSource, \
         pFolder & slash & "api.lcdoc", false, tError) into tNeedUpdate
   if tNeedUpdate is empty then put true into tNeedUpdate
   
   if tNeedUpdate then
      local tText
      if there is a stack tSource then
         put the long id of stack tSource into tSource
         put the script of stack tSource into tText
      else
         put textDecode(url("binfile:" & tSource), "utf-8") into tText
      end if
      
      local tAPI
      dispatch function "oxtDocsGenerateDocsFileFromText" to stack "revDocsParser" with tText, tSource
      put the result into tAPI 
      put textEncode(tAPI, "utf-8") into url ("binfile:" & pFolder & slash & "api.lcdoc")
      return "updated"
   end if
end oxtIDEExtensionUpdateAPI

command oxtIDEExtensionCompile pFolder, pFile, pSupportFiles, pTargetFolder, pOutputFilename
   // Make file paths full paths
   repeat with tLine = 1 to the number of lines in pSupportFiles
      put pFolder & slash before line tLine of pSupportFiles
   end repeat
   put pFolder & slash before pFile
   
   extensionCompile "", pFile, pSupportFiles, "", \
         oxtIDESpecialFolderPath("user extensions") & slash & \
         "interface", pTargetFolder, pOutputFilename
   
   if the result is not empty then
      return the result for error
   end if
   return it for value
end oxtIDEExtensionCompile

command oxtIDEExtensionMetadata pFolder, pFile, pType, @rDataA
   local tDataA, tResult
   oxtIDEExtensionFetchMetadata pFolder & slash & "manifest.xml", tDataA
   put the result into tResult
   
   put tDataA into rDataA
   return tResult
end oxtIDEExtensionMetadata

private command __SetMetadata pKey, pValue, @xArray
   split pKey by "."
   put pValue into xArray[pKey]
end __SetMetadata

private command oxtIDEExtensionFetchMetadata pManifestPath, @rDataA
   local tDataA
   put extensionFetchMetadata(pManifestPath) into tDataA
   if the result is not empty then
      return the result
   end if
   
   # Make sure 'inspector' style metadata is processed
   __ProcessInspectorMetadata tDataA["standaloneSettings"]
   
   put tDataA into rDataA
   return empty
end oxtIDEExtensionFetchMetadata

function oxtIDEExtensionFileData pID 
   # Get the internal cache index
   local tCacheIndex
   put __extensionCacheID("name", pID) into tCacheIndex
   
   local tSourceType, tFolder, tFile
   put __extensionPropertyGet(tCacheIndex, "install_path") into tFolder
   put __extensionPropertyGet(tCacheIndex, "source_type") into tSourceType
   put __extensionPropertyGet(tCacheIndex, "file") into tFile
   
   local tDataA
   put tSourceType into tDataA["type"]
   put tFolder & slash & tFile into tDataA["file"]
   return tDataA
end oxtIDEExtensionFileData

private command __UnloadExtension pCacheIndex, pSourceType, pSourceFile, pTypeId
   local tError, tStatus
   if pSourceType is "lcb" then
      unload extension pTypeId
   else
      set the itemdelimiter to "."
      revInternal__UnloadLibrary item 1 of pSourceFile
   end if
   if the result is not empty then
      put toUpper(char 1 of the result) & \
            char 2 to -1 of the result into tError
      put "error" into tStatus
   else
      put "unloaded" into tStatus
   end if
   
   __extensionPropertySet pCacheIndex, "status", tStatus
   __extensionPropertySet pCacheIndex, "error", tError
   __extensionsChanged
end __UnloadExtension

command oxtIDEExtensionUnload pKind
   local tCacheIndex
   put __extensionCacheID("name", pKind) into tCacheIndex
   
   local tDataA
   put sExtensions[tCacheIndex] into tDataA
   __UnloadExtension tCacheIndex, tDataA["source_type"], \
         tDataA["source_file"], pKind
end oxtIDEExtensionUnload

function oxtIDEExtensionLibraryHandlers pLibraryID
   local tCacheIndex
   put __extensionCacheID("name", pLibraryID) into tCacheIndex
   
   return __extensionPropertyGet(tCacheIndex, "handlers")
end oxtIDEExtensionLibraryHandlers

command oxtIDEExtensionIconFromType pType, pID, @rIconName, @rIconPath         
   put oxtIDEExtensionProperty(pID, "svgIcon") into rIconPath
   switch pType
      case "widget"
         put "wrench" into rIconName
         break
      case "library"
         put "book" into rIconName
         break
      case "external"
         put "external link" into rIconName
         break
      case "inclusion"
      case "resource"
         put "puzzle piece" into rIconName
         break
      case "database driver"
         put "database" into rIconName
         break
      case "script library"
         put "file text alt" into rIconName
         break
      default
         put "circle" into rIconName
         break
   end switch
end oxtIDEExtensionIconFromType

command oxtIDEExtensionShowSnippet pSourceFile
   local tSnippet
   put oxtIDEUTF8FileContents(pSourceFile) into tSnippet
   lock screen
   oxtIDEOpenPalette("snippet viewer")
   dispatch "oxtIDESnippetViewerSetSnippet" to stack \
      oxtIDEPaletteToStackName("snippet viewer") with tSnippet
   unlock screen
end oxtIDEExtensionShowSnippet

local sOpenedStacksA

-- OXT-Beyond: this library is in the message path, so an ideOpenStack
-- sent to a subscriber with no handler of its own (OXT Lite's functions,
-- DevGuides) ends here on every stack open. The message stops here, as it
-- always has, so nothing further sees it. (It once cleared a sample
-- stack's filename here; oxtIDEExtensionLaunchSampleStack does that before
-- the stack opens now.)
on ideOpenStack pCard
end ideOpenStack

command oxtIDEExtensionLaunchSampleStack pSampleStack
    // Check if the sample stack has already been opened,
    // i.e. if its name is mapped in the array. If so, just
    // open it.
    if there is a stack (sOpenedStacksA[pSampleStack]) then
        open stack sOpenedStacksA[pSampleStack]
        exit oxtIDEExtensionLaunchSampleStack
    end if

    -- OXT-Beyond: the stack is read from its file, its filename cleared
    -- (so that saving it asks where, and the extension's copy is never
    -- overwritten), and only then opened. Its filename was cleared while
    -- the IDE told its subscribers that it had opened, by the long id it
    -- had at its openStack, which names its file: a subscriber told after
    -- that (the Project Browser, which keeps listening once it has been
    -- opened, even closed) asked the engine about that long id, the engine
    -- read the file again for a stack of that name already open, and the
    -- IDE asked "A stack with the same name as the one you are trying to
    -- load is already open". Now every subscriber is told the long id the
    -- stack keeps. The library no longer subscribes to ideOpenStack for
    -- it, either: its unsubscribe removed whichever subscriber the message
    -- had come through (OXT Lite's functions), not the library
    local tName
    put the short name of stack pSampleStack into tName
    put tName into sOpenedStacksA[pSampleStack]
    set the filename of stack tName to empty

    ## Open the sample stack
    open stack tName
end oxtIDEExtensionLaunchSampleStack
