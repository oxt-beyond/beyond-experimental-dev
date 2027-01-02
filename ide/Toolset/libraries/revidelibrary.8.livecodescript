script "revidelibrary"
-- Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
-- (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
-- Seth Morrow (2026), Terry Little (2023), Tom Perry (2023-2026),
-- docmeth02 (2026), Emily-Elizabeth Howard (2026), Stam Kapetanakis (2026)
-- and Mark Wieder (2026); its Git history and CHANGELOG.md say what
-- changed.

/**
Main IDE library providing functionality for palettes and other IDE add-ons.

Name: ideNewControl
Type: message
Syntax: on ideNewControl
Summary: Sent when a control is created in the IDE

Description:
Handle the <ideNewControl> message to respond to the creation of controls using one of the
IDE palettes, or the create command.

>*Note:* The <ideNewControl> message is only sent to objects which have subscribed to it.
See the <oxtIDESubscribe> command for more details.

References: oxtIDESubscribe (command)
**/

-- (older scripts call the handlers by names that begin with "rev")
alias "rev*" for "oxt*"

/**
Called when loading the IDE library
**/
on extensionInitialize
   if the target is not me then
      pass extensionInitialize
   end if
   
   insert the script of me into back
   oxtIDEInitialiseIDELibrary
end extensionInitialize

on extensionFinalize
   if the target is not me then
      pass extensionFinalize
   end if
    
   remove the script of me from back
   oxtIDEFinaliseIDELibrary
end extensionFinalize

#############
# Internal functions
#############

# Reads in all the tool data
local sToolDefinition
private on __toolDefinitionsRead
   put empty into sToolDefinition
   
   # Set to folder to the path where the object definition files for classic controls are stored
   local tToolDefinitionPath
   put oxtIDESpecialFolderPath("Tool Definitions") into tToolDefinitionPath
   oxtIDEPushDefaultFolder tToolDefinitionPath
   
   # Read in each file and build an array
   local tDefinitionData, tToolSection
   repeat for each line tFile in the files
      if char 1 of tFile is "." then next repeat
      set the itemdel to "."
      put item 1 of tFile into tToolSection
      put URL ("file:" & tToolDefinitionPath & slash & tFile) into tDefinitionData
      
      local tToolID, tCount
      put 1 into tCount
      set the itemdel to ","
      repeat for each line tToolDescription in tDefinitionData
         put item 1 of tToolDescription into tToolID
         put item 2 of tToolDescription into sToolDefinition[tToolSection][tCount]["label"]
         put item 3 of tToolDescription into sToolDefinition[tToolSection][tCount]["icon"]
         
         local tCount2, tPropertyName, tPropertyValue
         put 1 into tCount2
         repeat for each item tProperty in item 4 of tToolDescription
            set the itemdel to ":"
            put item 1 of tProperty into tPropertyName
            put item 2 of tProperty into tPropertyValue
            put tPropertyValue into sToolDefinition[tToolSection][tCount]["properties"][tCount2][tPropertyName]
            add 1 to tCount2
         end repeat
         
         add 1 to tCount
      end repeat
   end repeat
   
   oxtIDEPopDefaultFolder
end __toolDefinitionsRead

private on __resolvePopupData @xInfo, pData
   if not xInfo["options"] begins with "popup:" then
      exit __resolvePopupData
   end if
   local tOptions
   set the itemdel to ":"
   put item 2 to -1 of xInfo["options"] into tOptions
   set the itemdel to ","
   local tCount, tProp
   repeat for each item tPopup in tOptions
      add 1 to tCount
      put pData[tPopup] into tProp
      __resolvePopupData tProp, pData
      put tProp into xInfo["popup"][tPopup]
      put tCount into xInfo["popup"][tPopup]["group_order"]
      put empty into xInfo["options"]
   end repeat
end __resolvePopupData

private function __propertyDataMapping
   local tMapping 
   put "name:1,label:2,section:3,editor:4,user_visible:5,read_only:6,group:7,default:8,options:9,subsection:10,min:11,max:12,step:13" into tMapping
   split tMapping by comma and ":"
   return tMapping
end __propertyDataMapping

# Processes the data
private function __propertyDataProcessLine pLine
   local tLineDataA, tMappingA
   put __propertyDataMapping() into tMappingA
   
   repeat for each key tDataName in tMappingA
      local tItemNumber, tPreProcessed
      put tMappingA[tDataName] into tItemNumber
      set the itemdelimiter to tab
      put item tItemNumber of pLine into tPreProcessed
      set the itemdelimiter to comma
      
      switch tDataName
         case "name"
            # Properties can use custom getters and setters.
            # Default getter is revIDEPropertyOfObject
            # Default setter is oxtIDESetPropertyOfObject
            set the itemdelimiter to ":"
            put item 1 of tPreProcessed into tLineDataA["name"]
            put item 2 of tPreProcessed into tLineDataA["getter"]
            put item 3 of tPreProcessed into tLineDataA["setter"]
            set the itemdelimiter to comma
            break
         case "default"
            set the itemdelimiter to ":"
            if item 1 of tPreProcessed is "execute" then
               do item 2 of tPreProcessed
               put it into tPreProcessed
            end if
            set the itemdelimiter to comma
            put __unescapeString(tPreProcessed) into tLineDataA["default"]
            break
         case "options"
            # Get any popup info
            set the itemdelimiter to ":" 
            if tPreProcessed begins with "popup:" then
               put true into tLineDataA["popup"]
            else
               replace comma with return in tPreProcessed
            end if
            set the itemdelimiter to comma
            put tPreProcessed into tLineDataA["options"]
            break
         default
            put tPreProcessed into tLineDataA[tDataName]
            break
      end switch
   end repeat
   return tLineDataA
end __propertyDataProcessLine

private function __propertyDataFromInfoFile pFileName
   local tPropertyInfo
   put URL ("file:" & pFileName) into tPropertyInfo
   
   local tDataStart, tDataA, tPropName
   put false into tDataStart
   
   local tCountsA, tGroupCountsA, tPopupsToResolve
   repeat for each line tLine in tPropertyInfo
      if tLine begins with "-----" then
         put true into tDataStart
         next repeat
      end if
      
      if not tDataStart then
         next repeat
      end if
      
      if token 1 of tLine is empty then
         next repeat
      end if
      
      local tLineDataA
      put __propertyDataProcessLine(tLine) into tLineDataA
      
      put tLineDataA["name"] into tPropName
      put tLineDataA into tDataA[tPropName]
      
      local tGroupName
      put tLineDataA["group"] into tGroupName
      if tGroupName is empty then
         put tDataA[tPropName]["label"] into tGroupName
      end if
      if tGroupName is empty then
         put tPropName into tGroupName
      end if
      put tGroupName into tDataA[tPropName]["group"]
      
      local tSection
      put tLineDataA["section"] into tSection
      if tGroupCountsA[tSection][tGroupName] is empty then
         add 1 to tCountsA[tSection]["count"]
         put tCountsA[tSection]["count"] into tGroupCountsA[tSection][tGroupName]
      end if
      put tGroupCountsA[tSection][tGroupName] into tDataA[tPropName]["group_order"]
      
      add 1 to tCountsA[tSection][tGroupName]["count"]
      put tCountsA[tSection][tGroupName]["count"] into tDataA[tPropName]["order"]
      
      if tLineDataA["popup"] is true then
         put true into tPopupsToResolve[tPropName]
      end if
   end repeat
   
   repeat for each key tKey in tPopupsToResolve 
      local tPropData
      put tDataA[tKey] into tPropData
      __resolvePopupData tPropData, tDataA
      put tPropData into tDataA[tKey]
   end repeat
   
   return tDataA
end __propertyDataFromInfoFile

private function __organisePropertyInfo pInfoA, pPopup
   local tOrganisedA
   repeat for each key tKey in pInfoA
      local tSection
      put pInfoA[tKey]["section"] into tSection
      
      local tGroupLabel
      put pInfoA[tKey]["group"] into tGroupLabel
      
      local tGroupData
      put empty into tGroupData
      
      # The groups are ordered by their appearance in the spec file
      put pInfoA[tKey]["group_order"] into tGroupData["order"]
      put pInfoA[tKey]["subsection"] into tGroupData["subsection"]
      
      # Carry over the generic prop information into the object prop info array
      put pInfoA[tKey] into tGroupData["proplist"][tKey]
      
      # Organise the popup data if there is any
      local tPopupData
      if pInfoA[tKey]["popup"] is not empty then
         put __organisePropertyInfo(pInfoA[tKey]["popup"], true) into tGroupData["proplist"][tKey]["popup"] 
      end if 
      if pPopup then
         union tOrganisedA["grouplist"][tGroupLabel] with tGroupData recursively
      else
         union tOrganisedA[tSection]["grouplist"][tGroupLabel] with tGroupData recursively
      end if
   end repeat
   return tOrganisedA
end __organisePropertyInfo

local sClassicObjectProperties, sClassicObjectPropertiesInfo, sClassicPropertiesInfo
-- Use this accessor instead of the array directly to ensure inherited props
-- are also included, eg control level defined props.
private function __classicObjectProperties pObjID
   local tType
   put ideObjectTypeFromObject(pObjID) into tType
   
   return __classicObjectPropertiesFromType(tType)
end __classicObjectProperties

private function __classicObjectPropertiesFromType pType
   set the itemdel to "."
   switch the last item of pType
      case "Card"
      case "Stack"
      case "Substack"
         return sClassicObjectProperties[pType]
      default
         if not (pType begins with "com.livecode.interface.classic") then
            put "com.livecode.interface.classic.widget" into pType
         end if
         local tPropsA
         put sClassicObjectProperties[pType] into tPropsA
         union tPropsA with sClassicObjectProperties["com.livecode.interface.Control"] recursively
         return tPropsA
   end switch
end __classicObjectPropertiesFromType

private on  __setPropertyDataOfObjectFromFile pObjectType, pFile, pPropInfoA
   local tObjectData
   
   # Get the data from the file
   put URL ("file:" & pFile) into tObjectData
   
   # Parse the file into a structure array
   local tObjectPropertiesA, tCountsA, tGroupCountsA
   set the itemdel to tab
   
   local tDataStart, tDataA
   put false into tDataStart
   repeat for each line tLine in tObjectData
      if tLine is empty then next repeat
      
      if tLine begins with "-----" then
         put true into tDataStart
         next repeat
      end if
      
      local tLineDataA
      put __propertyDataProcessLine(tLine) into tLineDataA
      
      if tLineDataA["name"] is "type" then
         put tLineDataA["label"] into sClassicObjectProperties[pObjectType]["type"]
         next repeat
      end if
      # Allow 'display title' of classic controls to be specified in property definition file
      if tLineDataA["name"] is "title" and not tDataStart then
         put tLineDataA["label"] into sClassicObjectProperties[pObjectType]["title"]
         next repeat
      end if
      
      if tDataStart is false then
         next repeat
      end if
      
      local tPropertyName
      put tLineDataA["name"] into tPropertyName

      -- OXT-Beyond: the Linux player (player-legacy) has no mirrored
      -- property, so setting it to its default made every new player fail
      -- to be created, and the inspector could not show or set it. The web
      -- engine's player (em-player.cpp) is player-legacy too
      if tPropertyName is "mirrored" and pObjectType is "com.livecode.interface.classic.Player" and \
            (the platform is "Linux" or the platform is "HTML5") then
         next repeat
      end if

      repeat for each key tOverride in tLineDataA
         if tLineDataA[tOverride] is not empty then
            put tLineDataA[tOverride] into pPropInfoA[tPropertyName][tOverride]
         end if
      end repeat
      
      # Default can override to empty if it is the string "empty"
      if tLineDataA["default"] is not empty then
         if tLineDataA["default"] is "empty" then
            put empty into tLineDataA["default"]
         end if
         put tLineDataA["default"] into pPropInfoA[tPropertyName]["default"]
      end if
      
      local tGroupLabel
      put pPropInfoA[tPropertyName]["group"] into tGroupLabel
      if tGroupLabel is empty then
         put pPropInfoA[tPropertyName]["label"] into tGroupLabel
      end if
      if tGroupLabel is empty then
         put tPropertyName into tGroupLabel
      end if
      put tGroupLabel into pPropInfoA[tPropertyName]["group"]
      
      local tSection
      put pPropInfoA[tPropertyName]["section"] into tSection
      
      # The groups are ordered by their appearance in the spec file
      if tGroupCountsA[tSection][tGroupLabel] is empty then
         add 1 to tCountsA[tSection]["count"]
         put tCountsA[tSection]["count"] into tGroupCountsA[tSection][tGroupLabel]
      end if
      put tGroupCountsA[tSection][tGroupLabel] into pPropInfoA[tPropertyName]["group_order"]
      
      add 1 to tCountsA[tSection][tGroupLabel]["count"]
      put tCountsA[tSection][tGroupLabel]["count"] into pPropInfoA[tPropertyName]["order"]
      -- Put 'control properties' last
      -- TODO: there should be a more transparent way of ordering these
      if pObjectType is "com.livecode.interface.Control" then
         add 1000 to pPropInfoA[tPropertyName]["group_order"]
      end if
      
      put pPropInfoA[tPropertyName] into sClassicObjectProperties[pObjectType]["properties"][tPropertyName]
      put pPropInfoA[tPropertyName] into tObjectPropertiesA[tPropertyName]
   end repeat
   
   put __organisePropertyInfo(tObjectPropertiesA) into sClassicObjectPropertiesInfo[pObjectType]
end __setPropertyDataOfObjectFromFile

private function __propertyInfoFilename
   return "propertyInfo.tsv"
end __propertyInfoFilename

private function __classicToolsOrderFilename
   -- this is the file the IDE reads to determine the list of 'classic tools'
   return "classicToolsOrder.tsv"
end __classicToolsOrderFilename 

private on __orderClassicTools
   local tToolsToLoad
   local tToolsOrderFile
   put oxtIDESpecialFolderPath("Object Property Definitions") & slash & __classicToolsOrderFilename() into tToolsOrderFile
   
   local tOrder
   -- modular 'classic tools' loading (tperry 13-4-2024)
   -- also see function "oxtIDEAvailableControls"
   put url ("file:" & tToolsOrderFile) into tToolsToLoad -- we store this in a variable, makes the next part easier
   -- OXT-Beyond: every tool has its place, the Player too when its tool is
   -- turned off: oxtIDEClassicControls leaves it out then (__playerToolHidden)
   -- OXT-Beyond: the shapes and the vector tools have theirs in the file
   -- too (oxtIDEGraphics, oxtIDEGraphicTools). They had none, so the Tools
   -- palette showed them as the keys of their array came, which follows the
   -- order the disk lists their definitions in: on some Linux disks
   -- Rectangle and Speech Bubble stood in each other's place
   
   repeat for each line tTool in tToolsToLoad
      add 1 to tOrder
      put tOrder into sClassicObjectProperties[tTool]["order"]
   end repeat
   
end __orderClassicTools

-- OXT-Beyond: whether Preferences > Compatibility turns the Player tool
-- off. It is read when it is asked for, so turning the tool on or off
-- shows or hides it the next time the Tools palette is drawn
private function __playerToolHidden
   if there is not a stack "revPreferences" then return false
   return the cDisablePlayerTool of stack "revPreferences" is true
end __playerToolHidden

# Reads in the basic property data for classic controls
private on __objectPropertiesRead
   put empty into sClassicObjectProperties
   put empty into sClassicObjectPropertiesInfo
   put empty into sClassicPropertiesInfo
   
   # Set to folder to the path where the object definition files for classic controls are stored
   local tObjectDefinitionsPath
   put oxtIDESpecialFolderPath("Object Property Definitions") into tObjectDefinitionsPath
   
   local tPropertiesInfo
   put __propertyDataFromInfoFile(tObjectDefinitionsPath & slash & __propertyInfoFilename()) into tPropertiesInfo
   oxtIDEPushDefaultFolder tObjectDefinitionsPath
   
   # Read in each file and build an array
   local tObjectType
   
   repeat for each line tFile in the files
      if not (tFile begins with "com.livecode.interface") then next repeat
      if char 1 of tFile is "." then next repeat
      
      put tFile into tObjectType
      # Get the name of the object
      set the itemdel to "."
      if the last item of tObjectType is "tsv" then delete the last item of tObjectType
      -- OXT-Beyond: the player's properties are read when its tool is
      -- turned off too (__playerToolHidden). On Linux they were left out
      -- then (tperry, 21-11-2023, while the Linux player did not work), so
      -- a player made by script showed only what every control has in the
      -- Inspector, with no Source, and turning the tool on again could not
      -- make one until the IDE was started again (forum, rc.6.3)
      if tObjectType is empty then next repeat
      
      __setPropertyDataOfObjectFromFile tObjectType, tObjectDefinitionsPath & slash & tFile, tPropertiesInfo
   end repeat
   
   __orderClassicTools
   
   put tPropertiesInfo into sClassicPropertiesInfo
   
   oxtIDEPopDefaultFolder
end __objectPropertiesRead

private function __orderPropSubArray pSectionA, pIsGroupList
   local tSubKey
   if pIsGroupList then
      put "grouplist" into tSubKey
   else
      put "proplist" into tSubKey
   end if
   
   local tPropKeys, tWidgetPropKeys
   repeat for each key tKey in pSectionA[tSubKey]
      if pSectionA[tSubKey][tKey]["widget_prop"] then
         if tWidgetPropKeys is empty then
            put tKey into tWidgetPropKeys
         else
            put return & tKey after tWidgetPropKeys
         end if
      else
         if tPropKeys is empty then
            put tKey into tPropKeys
         else
            put return & tKey after tPropKeys
         end if
      end if
   end repeat
   
   sort lines of tPropKeys ascending numeric by pSectionA[tSubKey][each]["order"]
   sort lines of tWidgetPropKeys ascending numeric by pSectionA[tSubKey][each]["order"]
   
   local tKeys, tCount
   put 1 into tCount
   put tPropKeys into tKeys
   if tWidgetPropKeys is not empty then
      if tKeys is empty then
         put tWidgetPropKeys into tKeys
      else
         put return & tWidgetPropKeys after tKeys
      end if
   end if
   local tOrderedA
   repeat for each line tProp in tKeys
      if pIsGroupList then
         put tProp into tOrderedA[tCount]["label"]
         put pSectionA[tSubKey][tProp]["subsection"] into tOrderedA[tCount]["subsection"]
         put __orderPropSubArray(pSectionA[tSubKey][tProp], false) into tOrderedA[tCount]["proplist"]
         # Inherit the prop label if there is only one
         if the number of elements in tOrderedA[tCount]["proplist"] is 1 then
            put tOrderedA[tCount]["proplist"][1]["label"] into tOrderedA[tCount]["label"]
         end if
      else
         if pSectionA[tSubKey][tProp]["popup"] is not empty then
            put __orderPropSubArray(pSectionA[tSubKey][tProp]["popup"], true) into pSectionA[tSubKey][tProp]["popup"]
         end if
         put pSectionA[tSubKey][tProp] into tOrderedA[tCount]
         put tProp into tOrderedA[tCount]["property_name"]
      end if
      add 1 to tCount
   end repeat
   
   return tOrderedA
end __orderPropSubArray

private function __orderPropArray pPropsA, pSections
   local tOrderedPropsA,x
   
   local tCount
   put 1 into tCount
   repeat for each item tSection in pSections
      if pPropsA[tSection] is empty then next repeat
      put __orderPropSubArray(pPropsA[tSection], true) into tOrderedPropsA[tCount]["grouplist"]
      put tSection into tOrderedPropsA[tCount]["label"]
      add 1 to tCount
   end repeat
   return tOrderedPropsA
end __orderPropArray

private function __objectPropertiesInfo pObjectType, pOrganiseInSections, pOptionalSection
   local tPropertiesArray, tClassicObjectType
   if not (pObjectType begins with "com.livecode.interface.classic") then
      # This is not a classic object, so fetch the 'extension' properties.
      put oxtIDEExtensionPropertiesInfo(pObjectType, pOrganiseInSections) into tPropertiesArray
      # Currently this must be a widget, so get the universal widget property info 
      # that has been parsed from the definitions file
      put "com.livecode.interface.classic.widget" into tClassicObjectType
   else
      put pObjectType into tClassicObjectType
   end if
   
   if pOrganiseInSections then
      # Add the object properties for this object type
      union tPropertiesArray with sClassicObjectPropertiesInfo[tClassicObjectType] recursively
      # Restrict to group, if present
      if pOptionalSection is not empty then
         local tSectionProps
         put tPropertiesArray[pOptionalSection] into tSectionProps[pOptionalSection]
         put tSectionProps into tPropertiesArray
      end if
   else
      union tPropertiesArray with sClassicObjectProperties[tClassicObjectType] recursively
   end if
   return tPropertiesArray
end __objectPropertiesInfo

private function __objectPropertiesShared pObjectTypeList, pOrganiseInSections, pOptionalSection
   local tPropertiesArray,tPropertiesArray2, tPropertiesArray3,x, tSectionProps, tAllControls
   put pObjectTypeList is not empty into tAllControls
   
   repeat for each line tObjectType in pObjectTypeList
      if not __objectTypeIsControl(tObjectType) then
         put false into tAllControls  
      end if
      if tPropertiesArray is empty then
         put __objectPropertiesInfo(tObjectType, pOrganiseInSections, pOptionalSection) into tPropertiesArray
      else
         intersect tPropertiesArray with __objectPropertiesInfo(tObjectType, pOrganiseInSections, pOptionalSection) recursively
      end if
   end repeat
   
   if tAllControls then
      union tPropertiesArray with sClassicObjectPropertiesInfo["com.livecode.interface.Control"] recursively
   end if
   
   if pOptionalSection is not empty then
      return tPropertiesArray[pOptionalSection]
   else
      return tPropertiesArray
   end if
end __objectPropertiesShared

/**
Information pertaining to the property <pPropName>.

Parameters:
pPropName (string): One of the IDE canonical object property names.

Returns (array): An array of information pertaining to the given property.

Description:
This function returns the information pertaining to the object property <pPropName>,
parsed from the file Toolset/resources/supporting_files/property_definitions.

Information about synonyms is not returned by this function. For a list of the canonical
property names which are valid inputs to this function, see the <idePropertyNames>
function.

References: idePropertyNames (function)

**/
function oxtIDEPropertyInfo pPropName
   if sClassicPropertiesInfo is empty then
      __objectPropertiesRead
   end if
   return sClassicPropertiesInfo[pPropName]
end oxtIDEPropertyInfo

/**
A list of the object property names considered canonical by the IDE

Parameters:
pObjectType (optional string): One of the IDE's object type IDs

Returns (string): A list of the object property names, one per line.

Description:
This function returns a list of the object property names considered canonical by
the IDE, as parsed from the file Toolset/resources/supporting_files/property_definitions.txt.

If the <pObjectType> parameter is used, this returns a list of the properties specific to
that object type, as parsed from the files in Toolset/resources/supporting_files/.

For a list of the object type IDs which are valid inputs to this function, see the <ideObjectTypes>
function.

References: ideObjectTypes (function)
**/
function idePropertyNames pObjectType
   if sClassicPropertiesInfo is empty or sClassicObjectPropertiesInfo is empty then
      __objectPropertiesRead
   end if
   
   local tProps
   if pObjectType is empty then
      put the keys of sClassicPropertiesInfo into tProps
   else
      put the keys of sClassicObjectPropertiesInfo[pObjectType] into tProps
   end if
   sort tProps
   return tProps
end idePropertyNames

on ideResumeStack
   pass ideResumeStack -- this is to prevent recursive error (tperry 30-11-24)
end ideResumeStack

/**
A list of the object types, in 'type ID' form

Returns (string): A list of the object types, one per line.

Description:
This function returns a list of the object types in the form used by the IDE.
**/
function ideObjectTypes
   if sClassicObjectPropertiesInfo is empty then
      __objectPropertiesRead
   end if
   
   local tTypes
   put the keys of sClassicObjectPropertiesInfo into tTypes
   sort tTypes
   return tTypes
end ideObjectTypes

/**
Information pertaining to the property <pPropName> in the context of <pObjectType>.

Parameters:
pPropName (string): One of the IDE canonical object property names.
pObjectType (string): One of the IDE's object types.

Returns (array): An array of information pertaining to the given property.

Description:
This function returns the information pertaining to the object property <pPropName>,
parsed from the files in Toolset/resources/supporting_files/. In some cases an individual
property's data can be overridden for a particular object type.

For a list of the canonical property names which are valid inputs to this function, see the
<idePropertyNames> function. For a list of the object type IDs which are valid inputs
to this function, see the <ideObjectTypes> function.

References: idePropertyNames (function), ideObjectTypes (function)

**/
function oxtIDEObjectPropertyInfo pObjectType, pPropName
   if sClassicObjectPropertiesInfo is empty then
      __objectPropertiesRead
   end if
   return sClassicObjectPropertiesInfo[pObjectType][pPropName]
end oxtIDEObjectPropertyInfo

/**
A list of the IDE object types corresponding to the list of objects given

Parameters:
pObjectIDs: A list, one per line, of object IDs

Returns: A list, one per line, of the IDE object types associated with
the objects in <pObjectIDs>
**/
function ideObjectTypesFromObjectList pObjectIDs
   local tObjectTypeList, tObjectType
   repeat for each line tObjectID in pObjectIDs
      put ideObjectTypeFromObject(tObjectID) into tObjectType
      if tObjectType is not among the lines of tObjectTypeList then
         put tObjectType & return after tObjectTypeList
      end if
   end repeat
   delete the last char of tObjectTypeList
   return tObjectTypeList
end ideObjectTypesFromObjectList

/**
The IDE object type corresponding to the given object

Parameters:
pObjectID: An object ID

Returns: The IDE object type associated with the objects <pObjectID>

Example:
create field
put ideObjectTypeFromObject(it)  -- outputs com.livecode.interface.classic.Field
set the listBehavior of it to true
put ideObjectTypeFromObject(it)  -- outputs com.livecode.interface.classic.ListField

Description:
>*Note:* The type returned by <ideObjectTypeFromObject> can depend
on the values of the object's properties.
   **/
function ideObjectTypeFromObject pObjectID
   switch oxtIDETypeOfObject(the name of pObjectID)
      case "stack"
         if word 4 of pObjectID is "stack" then
            return "com.livecode.interface.classic.Substack"
         else
            return "com.livecode.interface.classic.Stack"
         end if
      case "card"
         return "com.livecode.interface.classic.Card"
      case "group"
         if the dgProps["control type"] of pObjectID is "Data Grid" then
            if the dgProps["style"] of pObjectID is "Table" then
               return "com.livecode.interface.classic.DataGrid"
            else
               return "com.livecode.interface.classic.DataGridForm"
            end if
         else
            return "com.livecode.interface.classic.Group"
         end if
         break
      case "field"
         if oxtIDEGetTableProperty(pObjectID, "basicTableObject") then
            return "com.livecode.interface.classic.TableField"
         else if the listbehavior of pObjectID is true then
            return "com.livecode.interface.classic.ListField"
         else if the vscrollbar of pObjectID is true then
            return "com.livecode.interface.classic.TextArea"
         else
            return "com.livecode.interface.classic.Field"
         end if
         break
      case "button"
         if the menumode of pObjectID is "combobox" then return "com.livecode.interface.classic.ComboBox"
         
         switch the style of pObjectID
            case "radiobutton"
               return "com.livecode.interface.classic.RadioButton"
               break
            case "checkbox"
               return "com.livecode.interface.classic.Checkbox"
               break
            case "menu"
               switch the menumode of pObjectID
                  case "combobox"
                     return "com.livecode.interface.classic.ComboBox"
                     break
                  case "option"
                     return "com.livecode.interface.classic.OptionMenu"
                     break
                  case "pulldown"
                     return "com.livecode.interface.classic.PulldownMenu"
                     break
                  case "tabbed"
                     return "com.livecode.interface.classic.TabPanel"
                     break
                  case "popup"
                  case "cascade"
                  default
                     return "com.livecode.interface.classic.PopupMenu"
                     break
               end switch
            case "rectangle"
               return "com.livecode.interface.classic.RectangleButton"
               break
            default
               if the default of pObjectID is true then
                  return "com.livecode.interface.classic.DefaultButton"
               else
                  return "com.livecode.interface.classic.Button"
               end if
               break
         end switch
      case "scrollbar"
         switch the style of pObjectID
            case "scale"
               return "com.livecode.interface.classic.Slider"
               break
            case "progress"
               return "com.livecode.interface.classic.ProgressBar"
               break
            case "scrollbar"
               if the height of pObjectID > the width of pObjectID and the height of pObjectID < 54 then
                  return "com.livecode.interface.classic.LittleArrows"
               else
                  return "com.livecode.interface.classic.Scrollbar"
               end if
               break
         end switch
         break
      case "image"
         return "com.livecode.interface.classic.Image"
         break
      case "player"
         return "com.livecode.interface.classic.Player"
      case "widget"
         return the kind of pObjectID
         break
      case "graphic"
         switch the style of pObjectID
            case "text"
            case "rectangle"
               return "com.livecode.interface.classic.RectangleGraphic"
               break
            case "roundrect"
               return "com.livecode.interface.classic.RoundRectGraphic"
               break
            case "line"
               return "com.livecode.interface.classic.LineGraphic"
               break
            case "arc"
            case "oval"
               return "com.livecode.interface.classic.OvalGraphic"
               break
            case "curve"
               return "com.livecode.interface.classic.CurveGraphic"
               break
            case "polygon"
               return "com.livecode.interface.classic.PolygonGraphic"
               break
            case "regular"
               return "com.livecode.interface.classic.RegularGraphic"
               break
         end switch
         break
   end switch
end ideObjectTypeFromObject

-- The types of the controls whose names the engine begins with "card" or
-- "bkgnd" in a stack whose hcAddressing is true (oxtIDETypeOfObject)
constant kHCAddressedTypes = "button,field,image,graphic,scrollbar,player,widget,EPS,colorPalette,magnify"

/**
The type of an object, from its name or its long id

Parameters:
pObject: The name, the long name or the long id of an object, as the
engine gives them

Returns: The type of the object, such as button, field, image, card or
stack

Example:
put oxtIDETypeOfObject(the long id of button 1)  -- outputs button

Description:
The type of an object is the first word of its name, but in a stack
whose hcAddressing is true, as every stack imported from HyperCard is,
the engine names a control as HyperCard did: card button "OK", or bkgnd
field id 12 of group id 3 of card id 1002 of stack "Address" for a
control of a background. The type is then the word after card or bkgnd.
A card's name and long id (card "Index", card id 1002 of ...) never have
a control's type after the word card, and a group's never begin with
card or bkgnd.
**/
function oxtIDETypeOfObject pObject
   if word 1 of pObject is among the items of "card,bkgnd" and \
         word 2 of pObject is among the items of kHCAddressedTypes then
      return word 2 of pObject
   end if
   return word 1 of pObject
end oxtIDETypeOfObject

private function __dumpArrayRecurse pArray, pLevel, @pCounter, @pList
   local tOrderedKeys
   put the keys of pArray into tOrderedKeys
   sort lines of tOrderedKeys numeric
   repeat for each line tKey in tOrderedKeys
      
      add 1 to pCounter
      
      repeat for pLevel
         put tab after line pCounter of pList
      end repeat
      put (tKey && "= ") after line pCounter of pList
      
      if (the keys of pArray[tKey]) is empty then
         put line 1 of pArray[tKey] after line pCounter of pList
      else
         put __dumpArrayRecurse(pArray[tKey], (pLevel + 1), pCounter, pList) into pList
      end if
      
   end repeat
   
   return pList
end __dumpArrayRecurse

function __revIDEError pMessage
   global gRevDevelopment
   
   local tErrorContext, tErrorText, tLockedMessages
   put line -2 of the executioncontexts into tErrorContext
   
   # Unlock messages to ensure the errors get through to the message box
   put the lockmessages into  tLockedMessages
   unlock messages
   
   put "ERROR:" && pMessage & return & "line:" && item 3 of tErrorContext & return & "handler:" && item 2 of tErrorContext & return & "script object:" && item 1 of tErrorContext into tErrorText
   
   # If in IDE development mode output the error to the Message Box
   if gRevDevelopment is true then
      put return & tErrorText after msg
   end if
   
   # if the messages were locked, lock them again
   if tLockedMessages is true then
      lock messages
   end if
   
   return tErrorText
end __revIDEError

on ideThrow pMessage, pResult
   throw __revIDEError(pMessage & return & pResult)
end ideThrow

local sControlPropertiesToRead, sCardPropertiesToRead, sStackPropertiesToRead

function __readStructureOfStackForDataView @pData, pParent, pLevel, pIndex
   local tStackIndex
   # 1) Get desired properties for the current stack
   dispatch function "__readPropertiesOfControlForDataView" to the target with sStackPropertiesToRead, pData,pParent, pLevel, pIndex
   put the result into tStackIndex
   
   --   # 2) Process any cards
   --   local tChildCardIDs
   --   put empty into tChildCardIDs
   --   repeat with x = 1 to the number of cards of the target
   --      # a) Get basic properties for the card
   --      dispatch function "__readPropertiesOfControlForDataView" to card x of the target with sCardPropertiesToRead, pData, tStackIndex, pLevel + 1
   --      local tCardIndex
   --      put the result into tCardIndex
   
   --      if tChildCardIDs is empty then
   --         put tCardIndex into tChildCardIDs
   --      else
   --         put comma & tCardIndex after tChildCardIDs
   --      end if
   
   --      # b) Process the card container for all its controls
   
   --      dispatch function "__readStructureOfContainerForDataView" to card x of the target with pData, tCardIndex, pLevel + 1
   --      put the result into pData[tCardIndex]["children"]
   --      put false into pData[tCardIndex]["expanded"]
   --      put "container" into pData[tCardIndex]["style"]
   --      put "card" into pData[tCardIndex]["type"]
   --   end repeat
   
   --   # 3) Process any subsctacks
   --   repeat for each line tSubstack in the substacks of the target
   --      if tChildCardIDs is empty then
   --         put the number of elements of pData + 1 into tChildCardIDs
   --      else
   --         put comma & the number of elements of pData + 1 after tChildCardIDs
   --      end if
   --      dispatch function "__readStructureOfStackForDataView" to stack tSubstack with pData,tStackIndex, pLevel + 1
   --   end repeat
   
   --   put tChildCardIDs into pData[tStackIndex]["children"]
   
   --put the number of cards of the target into pData[tStackIndex]["childCount"]
   put the number of cards of the target & the number of lines in the substacks of the target into pData[tStackIndex]["childCount"]
   put false into pData[tStackIndex]["expanded"]
   put "container" into pData[tStackIndex]["style"]
   put "stack" into pData[tStackIndex]["type"]
end __readStructureOfStackForDataView


--function __readStructureOfStackForDataView @pData, pParent, pLevel
--   # 1) Get desired properties for the current stack
--   dispatch function "__readPropertiesOfControlForDataView" to the target with sStackPropertiesToRead, pData,pParent, pLevel
--   local tStackIndex
--   put the result into tStackIndex

--   # 2) Process any cards
--   local tChildCardIDs
--   put empty into tChildCardIDs
--   repeat with x = 1 to the number of cards of the target
--      # a) Get basic properties for the card
--      dispatch function "__readPropertiesOfControlForDataView" to card x of the target with sCardPropertiesToRead, pData, tStackIndex, pLevel + 1
--      local tCardIndex
--      put the result into tCardIndex

--      if tChildCardIDs is empty then
--         put tCardIndex into tChildCardIDs
--      else
--         put comma & tCardIndex after tChildCardIDs
--      end if

--      # b) Process the card container for all its controls

--      dispatch function "__readStructureOfContainerForDataView" to card x of the target with pData, tCardIndex, pLevel + 1
--      put the result into pData[tCardIndex]["children"]
--      put false into pData[tCardIndex]["expanded"]
--      put "container" into pData[tCardIndex]["style"]
--      put "card" into pData[tCardIndex]["type"]
--   end repeat

--   # 3) Process any subsctacks
--   repeat for each line tSubstack in the substacks of the target
--      if tChildCardIDs is empty then
--         put the number of elements of pData + 1 into tChildCardIDs
--      else
--         put comma & the number of elements of pData + 1 after tChildCardIDs
--      end if
--      dispatch function "__readStructureOfStackForDataView" to stack tSubstack with pData,tStackIndex, pLevel + 1
--   end repeat

--   put tChildCardIDs into pData[tStackIndex]["children"]
--   put false into pData[tStackIndex]["expanded"]
--   put "container" into pData[tStackIndex]["style"]
--   put "stack" into pData[tStackIndex]["type"]
--end __readStructureOfStackForDataView

function __readStructureOfContainerForDataView @pData, pParentIndex, pLevel
   # 1) Repeat for each control in the container
   local tChildIDs, tChildCount
   
   //repeat with x = 1 to the number of controls of the target
   --repeat for each line tControlId in the childcontrolIDs of the target
   put the number of lines in the childcontrolIDs of the target into tChildCount
   repeat with x = 1 to the number of lines in the childcontrolIDs of the target
      local tControlId
      if oxtIDEGetPreference("ideProjectBrowser_sortOrder") is "bottom to top" then
         put line x of the childcontrolIDs of the target into tControlId
      else
         put line (tChildCount -x) + 1 of the childcontrolIDs of the target into tControlId
      end if
      
      # read the properties of the control
      local tIndex
      dispatch function "__readPropertiesOfControlForDataView" to control ID tControlID of the target with sControlPropertiesToRead, pData, pParentIndex, pLevel + 1
      put the result into tIndex
      if tChildIDs is empty then
         put tIndex into tChildIDs
      else
         put comma & tIndex after tChildIDs
      end if
      
      #  if the control is a group
      if the name of control ID tControlID of the target begins with "group" then
         local tIndexStart
         put the number of elements of pData into tIndexStart
         
         dispatch function "__readStructureOfContainerForDataView" to control ID tControlID of the target with pData, tIndex, pLevel + 1
         
         put the result into pData[tIndex]["children"]
         --add the number of elements of pData - tIndexStart to x
         put false into pData[tIndex]["expanded"]
         put "group" into pData[tIndex]["style"]
      else
         put "control" into pData[tIndex]["style"]
      end if
   end repeat
   return tChildIDs
end __readStructureOfContainerForDataView

# Used internall but not private. This function is dispatched to the object and reads the properties
# In the list. Sending it to the object allows the use of the target which reduces the lookup time
# for each of the properties
function __readPropertiesOfControlForDataView pList, @pData, pParentIndex, pLevel,pIndex
   local tIndex
   put pIndex + the number of elements of pData + 1 into tIndex
   
   put pParentIndex into pData[tIndex]["parent"]
   --put empty into pList
   repeat for each line tProp in pList
      try
         switch tProp
            case "short name"
               put the short name of the target into pData[tIndex][tProp]
               break
            case "scriptlines"
               put the number of lines of the script of the target into pData[tIndex][tProp]
               break
            case "scriptstatus"
               put the scriptstatus of the target into pData[tIndex][tProp]
               break
            case "behavior scriptlines"
               put the number of lines of the script of the behavior of the target into pData[tIndex][tProp]
               break
            case "long id"
               put the long id of the target into pData[tIndex][tProp]
               break
            case "owner"
               put the long id of the owner of the target into pData[tIndex][tProp]
               break
            case "type"
               put word 1 of the name of the target into pData[tIndex]["type"]
               break
            default
               put the tProp of the Target into pData[tIndex][tProp]
               break
         end switch
         put the short name of the target into pData[tIndex]["name"]
         put false into pData[tIndex]["expanded"]
         put pLevel into pData[tIndex]["level"]
      end try
   end repeat
   return tIndex
end __readPropertiesOfControlForDataView

function __readStructureOfStack @pData
   # 1) Get desired properties for the current stack
   dispatch function "__readPropertiesOfControl" to the target with sStackPropertiesToRead, pData
   
   # 2) Process any cards
   repeat with x = 1 to the number of cards of the target
      # a) Get basic properties for the card
      dispatch function "__readPropertiesOfControl" to card x of the target with sCardPropertiesToRead, pData["cards"][x]
      
      # b) Process the card container for all its controls
      dispatch function "__readStructureOfContainer" to card x of the target with pData["cards"][x]["controls"]
   end repeat
   
   # 3) Process any subsctacks
   repeat for each line tSubstack in the substacks of the target
      dispatch function "__readStructureOfStack" to stack tSubstack with pData["substacks"][x]
   end repeat
end __readStructureOfStack

function __readStructureOfContainer @pData
   local tControlsProcessedInContainer
   
   # 1) Repeat for each control in the container
   repeat with x = 1 to the number of controls of the target
      # read the properties of the control
      dispatch function "__readPropertiesOfControl" to control x of the target with sControlPropertiesToRead, pData[x]
      
      --local tName
      --put the name of control x of the target into tName
      
      #  if the control is a group
      if the name of control x of the target begins with "group" then
         
         dispatch function "__readStructureOfContainer" to control x of the target with pData[x]["controls"]
         put the result into tControlsProcessedInContainer
         add the number of elements of pData[x]["controls"] to tControlsProcessedInContainer
         add tControlsProcessedInContainer to x
      end if
   end repeat
   
   return tControlsProcessedInContainer
end __readStructureOfContainer

on __readGroupedPropertiesOfControl pGroupsA, @pDataA
   local tPropMappingA, tProp
   repeat for each key tGroup in pGroupsA
      repeat for each key tProp in pGroupsA[tGroup]["proplist"]
         put tGroup into tPropMappingA[tProp]["group"]
      end repeat
   end repeat
   
   local tDataA
   set the itemdelimiter to ";"
   repeat for each key tKey in tPropMappingA
      if the number of items in tKey > 1 then
         repeat for each item tRealProp in tKey
            __fetchPropertyOfControl tRealProp, tDataA[tKey]
         end repeat
      else
         __fetchPropertyOfControl tKey, tDataA
      end if
   end repeat
   
   local tValue, tEffective
   set the itemdelimiter to ":"
   repeat for each key tKey in tDataA
      if tKey begins with "effective" then next repeat
      put false into tEffective
      put tDataA[tKey] into tValue
      put tPropMappingA[tKey]["group"] into tGroup
      if tValue is empty and tDataA["effective" && tKey] is not empty then
         put tDataA["effective" && tKey] into tValue
         put true into tEffective
      end if
      if pDataA[tGroup][tKey] is empty then
         put pGroupsA[tGroup]["proplist"][tKey] into pDataA[tGroup][tKey]
      end if
      put tValue into pDataA[tGroup][tKey]["value"][the long id of the target]
      put tEffective into pDataA[tGroup][tKey]["effective"][the long id of the target]
   end repeat
end __readGroupedPropertiesOfControl

private command __fetchPropertyCustomGetter pGetter, pObject, pProperty, @xPropArray
   local tEffective, tValue
   dispatch function pGetter with pObject, pProperty, tEffective
   put the result into tValue
   if tEffective then
      put tValue into xPropArray["effective" && pProperty]
      put empty into xPropArray[pProperty]
   else
      put tValue into xPropArray[pProperty]
   end if
end __fetchPropertyCustomGetter

private on __fetchPropertyOfControl pProp, @xData
   local tError
   put empty into tError
   
   local tObjID
   put the long id of the target into tObjID
   
   local tProperties
   put __classicObjectProperties(tObjID) into tProperties
   
   if tProperties["properties"][pProp]["getter"] is not empty then
      __fetchPropertyCustomGetter tProperties["properties"][pProp]["getter"], \
            tObjId, pProp, xData
      exit __fetchPropertyOfControl
   end if
   
   try
      switch pProp
         case "short name"
            put the short name of the target into xData[pProp]
            break
         case "scriptlines"
            put the number of lines of the script of the target into xData[pProp]
            break
         case "scriptstatus"
            put the scriptStatus of the target into xData[pProp]
            break
         case "behavior scriptlines"
            put the number of lines of the script of the behavior of the target into xData[pProp]
            break
         case "long id"
            put the long id of the target into xData[pProp]
            break
         case "owner"
            put the long id of the owner of the target into xData[pProp]
            break
         case "type"
            put word 1 of the name of the target into xData["type"]
            break
         case "custom control"
            if the the cIDEProperties["cCustomControl"] of the Target is "true" then
               put "true" into xData["custom control"]
            else if the dgProp["control type"] of the target is "Data Grid" then
               put "true" into xData["custom control"]            
            else
               put "false" into xData["custom control"]
            end if
            break
         default
            put the pProp of the Target into xData[pProp]
            break
      end switch
      put the short name of the target into xData["name"]
   catch tError
   end try
   
   # AL-2015-07-15: Remove 'do' construction, as evaluating the target as a string
   #  causes incorrect object references when obejcts have the same name
   if xData[pProp] is empty then
      try
         local tEffective
         put the effective pProp of the target into tEffective
         if tEffective is not empty then
            put tEffective into xData["effective" && pProp]
         end if
      catch tError
      end try
   end if
end __fetchPropertyOfControl

# Used internall but not private. This function is dispatched to the object and reads the properties
# In the list. Sending it to the object allows the use of the target which reduces the lookup time
# for each of the properties
function __readPropertiesOfControl pList, @pData
   local tError
   set the itemdelimiter to ";"
   repeat for each line tProp in pList
      -- If this pseudo-property is actually multiple properties,
      -- the value is an array with keys the real property names
      if the number of items in tProp > 1 then
         repeat for each item tRealProp in tProp
            __fetchPropertyOfControl tRealProp, pData[tRealProp]
         end repeat
      else
         __fetchPropertyOfControl tProp, pData
      end if
   end repeat
end __readPropertiesOfControl

private function __readControlPropertiesForDataView pList
   local tData
   repeat for each line tProp in pList
      try
         switch tProp
            case "short name"
               put the short name of the target into tData[tProp]
               break
            case "scriptlines"
               put the number of lines of the script of the target into tData[tProp]
               break
            case "scriptstatus"
               put the scriptStatus of the target into tData[tProp]
               break
            case "behavior scriptlines"
               put the number of lines of the script of the behavior of the target into tData[tProp]
               break
            case "long id"
               put the long id of the target into tData[tProp]
               break
            case "owner"
               put the long owner of the target into tData[tProp]
               break
            case "type"
               put word 1 of the name of the target into tData["type"]
               break
            default
               put the tProp of the Target into tData[tProp]
               break
         end switch
      end try
   end repeat
   put the short name of the target into tData["name"]
   return tData
end __readControlPropertiesForDataView

function __customPropertyValue pLongID
   local tArray, tSets, tProps, tOldPropertySet
   put the customPropertySet of pLongID into tOldPropertySet
   put the customPropertySets of pLongID into tSets
   if tSets is empty then
      put the customProperties of pLongID into tArray[""]--["customKeys"]
   else
      set the customPropertySet of pLongID to empty
      get the customProperties of pLongID
      put it into tArray[""]--["customKeys"]
      repeat for each line tSet in tSets
         set the customPropertySet of pLongID to tSet
         get the customProperties of pLongID
         put it into tArray[tSet]--["customKeys"]
      end repeat
      set the customPropertySet of pLongID to empty
   end if
   set the customPropertySet of pLongID to tOldPropertySet
   return tArray
end __customPropertyValue

function __unescapeString pString
   --if pString contains "\n" then breakpoint
   replace "\n" with return in pString
   return pString
end __unescapeString

on oxtIDEFinaliseIDELibrary
   oxtIDEUnsubscribeAll
end oxtIDEFinaliseIDELibrary

on oxtIDEInitialiseIDELibrary
   # Load fonts
   local tFonts
   put files(oxtIDESpecialFolderPath("fonts")) into tFonts
   filter lines of tFonts with "*.ttf"
   repeat for each line tFont in tFonts
      start using font file (oxtIDESpecialFolderPath("fonts") & slash & tFont)
   end repeat
   
   # Setup the default lists of properties to read from objects when reading the structure of a stack
   put "name" & return & "visible" & return & "cantselect" & return & "layer" & return & "long id" & return & "label" & return & "behavior" & return & "scriptlines" & return & "scriptstatus" & return & "short name" & return & "owner" & return & "behavior" & return & "behavior scriptlines" & return & "type" & return & "custom control" into sControlPropertiesToRead
   put "scriptlines" & return & "scriptstatus" & return & "short name" & return & "owner" & return & "behavior" & return & "behavior scriptlines" & return & "long id" into sCardPropertiesToRead
   put "scriptlines" & return & "scriptstatus" & return & "short name" & return & "behavior" & return & "behavior scriptlines" & return & "long id" into sStackPropertiesToRead
   
   ## Load Extensions
   revInternal__LoadLibrary "revideextensionlibrary"
   
   ## Regenerate dictionary data
   revInternal__LoadLibrary "revDatabaseLibrary"
   oxtIDERegenerateBuiltDictionaryData
   
   ## Initialise property library
   oxtIDEPropertyLibraryInitialise
   
   ideSubscribe "ideExtensionsChanged"
   ideSubscribe "ideDesktopChanged"
end oxtIDEInitialiseIDELibrary

on ideExtensionsChanged
   oxtIDERegenerateBuiltDictionaryData
end ideExtensionsChanged

#############
# Subscription
#############
# Stores subscriptions in the following format
# sSubscriptions[message][callback targets] = List of object ID's
local sSubscriptions

private on __ideAddSubscription pMessage, pCallingObject
   if sSubscriptions[pMessage]["callback targets"] is empty then
      put pCallingObject into sSubscriptions[pMessage]["callback targets"]
   else if pCallingObject is not among the lines of sSubscriptions[pMessage]["callback targets"] then
      put return & pCallingObject after sSubscriptions[pMessage]["callback targets"]
   else
      return "Already subscribed"
   end if
end __ideAddSubscription

/**
Subscribes the calling object to receive the specified IDE message

pMessage (string): The message to subscribe to.

pObjectList (optional string): 
A list of objects, one per line, determining which calling objects the message should be restricted to.

Example:
on preOpenStack
   ideSubscribe "ideSelectedObjectsChanged"
end preOpenStack

on ideSelectedObjectsChanged
   # Handle the notification
end ideSelectedObjectsChanged

Example:
-- When the selection changes, subscribe to the idePropertyChanged message for the newly selected objects
on ideSelectedObjectsChanged
   ideSubscribe "idePropertyChanged", oxtIDESelectedObjects()
end ideSelectedObjectsChanged

Description:
Subscribe to messages to have a notification sent for particular IDE actions.

**/
on ideSubscribe pMessage, pObjectList
   # Validate input
   if not oxtIDEMessageIsValid(pMessage) then
      return __revIDEError("The message ("&pMessage&") that you are trying to subscribe to is not valid. Please check the documentation for which messages you can subscribe to.")
   end if
   
   # Get the log ID of the calling object
   local tCallingObjectID
   put the long ID of the target into tCallingObjectID
   
   # Special case propertyChanged where we have to register for listeners for obejcts
   if pMessage is "idePropertyChanged" then
      repeat for each line tObject in pObjectList
         oxtIDEPropertyRegisterListenerForObject tObject
         __ideAddSubscription pMessage & "," & tObject, tCallingObjectID
      end repeat
   else if pObjectList is not empty then
      repeat for each line tObject in pObjectList
         __ideAddSubscription pMessage & "," & tObject, tCallingObjectID
      end repeat
   else
      __ideAddSubscription pMessage, tCallingObjectID
   end if
   
   if the result is not empty then
      return the result
   end if
   
   return empty
end ideSubscribe

on oxtIDESubscribe pMessage, pObjectList
   ideSubscribe pMessage, pObjectList
end oxtIDESubscribe

/**
Unsubscribes the calling object from the given message

pMessage (enum): The message to unsubscribe from. 
pObject (String): The long ID of the object you wish to unsubscribe from the message. This is an optional parameter, if not specified, the calling object will be used.
pObjectList (optional string): A list of objects, one per line.
**/
on oxtIDEUnsubscribe pMessage, pObject, pObjectList
   local tStacksChecked, tInMemory
   # If not object is specified, get the long ID of the calling object
   if pObject is empty then
      put the long ID of the target into pObject
   end if
   
   # Special case propertyChanged where we have to register for listeners for obejcts
   if pMessage is "idePropertyChanged" then
      repeat for each line tObject in pObjectList
         delete line lineoffset(pObject, sSubscriptions[pMessage & "," & tObject]["callback targets"]) of sSubscriptions[pMessage & "," & tObject]["callback targets"]
         # If the object is no longer needed, unlisten.
         if sSubscriptions[pMessage & "," & tObject]["callback targets"] is empty then
            -- OXT-Beyond: unless its stack is no longer in memory. The engine
            -- drops the listener of an object once it is deleted, so there is
            -- nothing to cancel, and exists() of the object, to cancel it,
            -- read the stack from its file again: the Inspector, moving off
            -- an object of a saved stack just removed from memory or
            -- deleted, brought the stack back (openxtalk.org p=25429)
            __ideObjectStackInMemory tObject, tStacksChecked, tInMemory
            if tInMemory then
               oxtIDEPropertyDeregisterListenerForObject tObject
            end if
         end if
      end repeat
   else if pMessage is "ideMoveStack" then
      repeat for each line tObject in pObjectList
         delete line lineoffset(pObject, sSubscriptions[pMessage & "," & tObject]["callback targets"]) of sSubscriptions[pMessage & "," & tObject]["callback targets"]
      end repeat
   else
      # Delete the calling object from the message: sSubscriptions[pMessage]["callback targets"]
      if lineoffset(pObject, sSubscriptions[pMessage]["callback targets"]) > 0 then
         delete line lineoffset(pObject, sSubscriptions[pMessage]["callback targets"]) of sSubscriptions[pMessage]["callback targets"]
      end if
   end if
end oxtIDEUnsubscribe

-- OXT-Beyond: whether the main stack that the long id pObject names is in
-- memory, into rInMemory. It is false only when that is certain: no main
-- stack has that name or that stack file, and no substack that name, which
-- is where the engine looks before it reads a stack from its file. It
-- loads nothing, and calls no function handler, so that it leaves the
-- result as it was. xChecked keeps the answer for each stack, for the
-- other objects of the same stack
private command __ideObjectStackInMemory pObject, @xChecked, @rInMemory
   local tStack, tMainStack
   put true into rInMemory
   -- A long id ends with its main stack, as stack "<name or stack file>"
   if word -2 of pObject is not "stack" then
      exit __ideObjectStackInMemory
   end if
   put word -1 of pObject into tStack
   if the number of chars of tStack < 3 or char 1 of tStack is not quote \
         or char -1 of tStack is not quote then
      exit __ideObjectStackInMemory
   end if
   put char 2 to -2 of tStack into tStack
   -- The engine can take a number for the number of a substack, and a name
   -- with a quote or a return in it is left to the engine as before
   if tStack is a number or quote is in tStack or return is in tStack then
      exit __ideObjectStackInMemory
   end if
   if tStack is among the keys of xChecked then
      put xChecked[tStack] into rInMemory
      exit __ideObjectStackInMemory
   end if
   -- The quick answers first: a main stack of that name, or an open one
   -- from that stack file
   if tStack is not among the lines of the mainStacks \
         and tStack is not among the lines of the stacks then
      put false into rInMemory
      repeat for each line tMainStack in the mainStacks
         if the filename of stack tMainStack is tStack \
               or tStack is among the lines of the substacks of stack tMainStack then
            put true into rInMemory
            exit repeat
         end if
      end repeat
   end if
   put rInMemory into xChecked[tStack]
end __ideObjectStackInMemory

/**
Unsubscribes the object from all messages

pObject (String): The long ID of the object you wish to unsubscribe from all message. This is an optional parameter, if not specified, the calling object will be used.
**/
on oxtIDEUnsubscribeAll pObject
   # If not object is specified, get the long ID of the calling object
   if pObject is empty then
      put the long ID of the target into pObject
   end if
   
   # Loop through messages and unsubscribe
   repeat for each key tMessage in sSubscriptions
      oxtIDEUnsubscribe tMessage, pObject
   end repeat
end oxtIDEUnsubscribeAll

/**
Use to find out which messages the calling object is subscribed to.

returns (string): Return delimited list of messages, 1 per line.
**/
function oxtIDESubscriptions
   # Get the log ID of the calling object
   local tCallingObjectID
   put the long ID of the target into tCallingObjectID
   
   # Build a list of all the message names the calling object is subscribed to
   local tSubscriptions
   repeat for each key tMessage in sSubscriptions
      if tCallingObjectID is among the lines of sSubscriptions[tMessage]["callback targets"] then
         put tMessage & return after tSubscriptions
      end if
   end repeat
   delete the last char of tSubscriptions
   
   return tSubscriptions
end oxtIDESubscriptions

/**
Use to find out which objects are subscribed to a given message

pMessage (String): The name of the message.

returns (string): Return delimited list of object ID's, 1 per line.
**/
function oxtIDESubscribedObjects pMessage
   # Validate input
   if not oxtIDEMessageIsValid(pMessage) then
      return __revIDEError("The message ("&pMessage&") you are enquiring about is not valid. Please check the documentation for which messages you can subscribe to.")
   end if
   
   return sSubscriptions[pMessage]["callback targets"]
end oxtIDESubscribedObjects

/**
Use to get a list of all the messages that the IDE allows subscriptions for

returns (string): Return delimited list of message names, 1 per line.

references: oxtIDESubscribedObjects (function), oxtIDESubscriptions (function), oxtIDEUnsubscribe (command), oxtIDESubscribe (command)
**/
function oxtIDEMessages
   return ( \
         "ideAnswerDialogClosed,ideControlDeleted,ideCardDeleted,ideEditScript,ideExtensionLog,ideExtensionsChanged,ideExtensionStatusChanged,ideFindMoreWidgets," \
         & "ideInspectedObjectsChanged,ideLibraryStack,ideNewCard,ideNewStack,ideNewControl,revIDENameChanged,ideObjectSelectionStarted,ideOpenStack," \
         & "idePluginsChanged,idePreferenceChanged,idePropertyChanged,ideReleaseStack,ideResumeStack,ideSelectedObjectChanged,ideStackDeleted,ideToolChanged," \
         & "ideTutorialProgressChanged,ideWindowsChanged,ideDesktopChanged,ideSystemAppearanceChanged,ideLookColorChanged" \
         )
end oxtIDEMessages

private function oxtIDEMessageIsValid pMessage
   return true
   return (pMessage is among the items of oxtIDEMessages() \
         or pMessage begins with "idePreferenceChanged" \
         or pMessage begins with "ideInspectObjects" \
         or pMessage begins with "ideToggleChanged")
end oxtIDEMessageIsValid

/**
Sends the given message to all subscribed objects.

Parameters:
pMessage (string): The message to send

pTriggeringObjects (optional string):
A list, one per line, of the long ids of the objects triggering the message.
This is used for example with the <idePropertyChanged> message to
convey which objects had properties changed.

pParamsArray (array): 
A numerically keyed aray (starting at 1) of the parameters to pass along with the message.

Description:
Sends <pMessage> to all objects which have subscribed to it using
<oxtIDESubscribe>.

References: ideSubscribe (command), idePropertyChanged (message)
**/
on ideMessageSendWithParameters pMessage, pTriggeringObjects, pParamsArray
   lock screen
   
   # Validate input
   if not oxtIDEMessageIsValid(pMessage) then
      return __revIDEError("The message ("&pMessage&") you have requested to be sent is not a valid IDE message. Please check the documentation for which messages you can subscribe to.")
   end if
   
   # If in run mode don't send any updates
   //if the tool is not "pointer tool" then exit ideMessageSendWithParameters
   
   local tSubscriptionList, tTargetsA, tSubscription
   # Add all universal subscribers to the subscription list
   put sSubscriptions[pMessage]["callback targets"] into tSubscriptionList
   
   # Add any per-object subscriptions
   repeat for each line tLine in pTriggeringObjects
      put pMessage & "," & tLine into tSubscription
      repeat for each line tTarget in sSubscriptions[tSubscription]["callback targets"]
         if tSubscriptionList is empty then
            put tTarget into tSubscriptionList
         else
            put return & tTarget after tSubscriptionList
         end if
      end repeat
   end repeat
   
   # Send the message!
   set the itemdel to ":"
   local tMessage
   put item 1 of pMessage into tMessage
   
   # Construct a dispatch command with all the desired parameters
   local tDoString, tParams, tErrors
   put "dispatch tMessage to tObjectID" into tDoString
   
   # If this is a parameterised message, add the parameter as the first arg
   if the number of items of pMessage > 1 then
      put " with item 2 of pMessage" into tParams
   end if
   
   repeat with tParam = 1 to the number of elements in pParamsArray
      if tParams is empty then
         put " with pParamsArray[" & tParam & "]" into tParams
      else
         put ", pParamsArray[" & tParam & "]" after tParams
      end if
   end repeat
   put tParams after tDoString
   
   repeat for each line tObjectID in tSubscriptionList
      # if the callback object doesn't exist, don't send message
      if not exists(tObjectID) then
         oxtIDEUnsubscribeAll tObjectID
         next repeat
      end if
      
      # Ensure any error doesn't prevent subsequent subscribers from receiving messages
      try
         do tDoString
      catch tError
         if tErrors is empty then
            put tError into tErrors
         else
            put return & tError after tErrors
         end if
      end try
   end repeat
   unlock screen
   
   if tErrors is not empty then
      return __revIDEError("Error when sending message" && pMessage & ":" & return & tErrors)
   end if
   
   return empty
end ideMessageSendWithParameters

-- 0 or 1 param special case
on ideMessageSend pMessage, pParam
   local tParam, tTarget, tError
   if pParam is not empty then
      put pParam into tParam[1]
   end if
   -- OXT-Beyond: a control can be gone before its handler is done: a window
   -- that makes its controls anew when it hears of a change does that. There
   -- was an error then, and nobody was told.
   try
      put the long id of the target into tTarget
   catch tError
      put empty into tTarget
   end try
   ideMessageSendWithParameters pMessage, tTarget, tParam
end ideMessageSend

on ideMessageSendWithTrigger pMessage, pTriggeringObjects, pParam
   local tParam
   if pParam is not empty then
      put pParam into tParam[1]
   end if
   ideMessageSendWithParameters pMessage, pTriggeringObjects, tParam
end ideMessageSendWithTrigger

on oxtIDEMessageSend pMessage, pTriggeringObjects
   local tParamsArray
   put pTriggeringObjects into tParamsArray[1]
   ideMessageSendWithParameters pMessage, pTriggeringObjects, tParamsArray
end oxtIDEMessageSend

#############
# Data
#############

/**
Returns information about the predefined graphic objects.

Returns: an array, keyed by the predefined graphic object types that
appear in the Tools palette, of properties associated with each of those
graphic objects.

**/
function oxtIDEGraphics
   if sClassicObjectProperties is empty then __objectPropertiesRead
   
   local tReturnData
   repeat for each key tIndex in sClassicObjectProperties
      if sClassicObjectProperties[tIndex]["type"] is "graphic" then
         put sClassicObjectProperties[tIndex] into tReturnData[tIndex]
      end if
   end repeat
   return tReturnData
end oxtIDEGraphics

/**
Returns information about the graphic creation tools.

Returns: an array, keyed by the graphic creation tool types that appear
in the Tools palette, of properties associated with the objects created
by each of those graphic creation tools.

**/
function oxtIDEGraphicTools
   if sClassicObjectProperties is empty then __objectPropertiesRead
   
   local tReturnData
   repeat for each key tIndex in sClassicObjectProperties
      if sClassicObjectProperties[tIndex]["type"] is "graphic tool" then
         put sClassicObjectProperties[tIndex] into tReturnData[tIndex]
      end if
   end repeat
   return tReturnData
end oxtIDEGraphicTools

function oxtIDEGraphicToolControllers
   local tTooltip, tName, tCount, tReturnData
   add 1 to tCount
   put "com.livecode.tool.FillColor" into tName
   put "Set graphic fill color" into tTooltip
   updateOptionArray tName, "graphic fill color tool", tTooltip, tCount, tReturnData
   
   add 1 to tCount
   put "com.livecode.tool.LineColor" into tName
   put "Set graphic line color" into tTooltip
   updateOptionArray tName, "graphic line color tool", tTooltip, tCount, tReturnData
   
   add 1 to tCount
   put "com.livecode.tool.LineSize" into tName
   put "Set graphic line size" into tTooltip
   updateOptionArray tName, "graphic line size tool", tTooltip, tCount, tReturnData
   
   return tReturnData
end oxtIDEGraphicToolControllers

private command updatePaintToolArray pName, pTool, pTooltip, pOrder, @xArray
   put "paint tool" into xArray[pName]["type"]
   put pTool into xArray[pName]["tool"]
   put pTooltip into xArray[pName]["tooltip"]
   put pOrder into xArray[pName]["order"]
end updatePaintToolArray

private command updateOptionArray pName, pTool, pTooltip, pOrder, @xArray
   put "option" into xArray[pName]["type"]
   put pTool into xArray[pName]["tool"]
   put pTooltip into xArray[pName]["tooltip"]
   put pOrder into xArray[pName]["order"]
end updateOptionArray

/**
Returns information about the paint tools.

Returns: an array, keyed by the paint tool types that appear
in the Tools palette, of properties associated with each of
those paint tools.

**/
function oxtIDEPaintTools
   local tDataA
   
   local tTooltip, tName, tCount
   
   add 1 to tCount
   put "com.livecode.tool.Pencil" into tName
   put "Pencil Tool - Draw a freehand line on an image" into tTooltip
   updatePaintToolArray tName, "pencil tool", tTooltip, tCount, tDataA
   
   add 1 to tCount
   put "com.livecode.tool.Brush" into tName
   put "Brush Tool - Draw freehand brush strokes on an image" into tTooltip
   updatePaintToolArray tName, "brush tool", tTooltip, tCount, tDataA
   
   add 1 to tCount
   put "com.livecode.tool.Bucket" into tName
   put "Bucket Tool - Fill on outline in an image" into tTooltip
   updatePaintToolArray tName, "bucket tool", tTooltip, tCount, tDataA
   
   add 1 to tCount
   put "com.livecode.tool.SprayCan" into tName
   put "Spray Can Tool - Draw airbrush strokes on an image" into tTooltip
   updatePaintToolArray tName, "spray tool", tTooltip, tCount, tDataA
   
   add 1 to tCount
   put "com.livecode.tool.Polygon" into tName
   put "Polygon Tool - Click to set each point on the polygon, double click to close the polygon" into tTooltip
   updateOptionArray tName, "paint polygon shape tool", tTooltip, tCount, tDataA
   
   add 1 to tCount
   put "com.livecode.tool.Curve" into tName
   put "Curve Tool - Draws a curved line on an image" into tTooltip
   updatePaintToolArray tName, "curve tool", tTooltip, tCount, tDataA
   
   add 1 to tCount
   put "com.livecode.tool.Select" into tName
   put "Select Tool - Select a rectangle area of an image" into tTooltip
   updatePaintToolArray tName, "select tool", tTooltip, tCount, tDataA
   
   add 1 to tCount
   put "com.livecode.tool.Eraser" into tName
   put "Eraser Tool - Erase an area in an image" into tTooltip
   updatePaintToolArray tName, "eraser tool", tTooltip, tCount, tDataA
   
   return tDataA
end oxtIDEPaintTools

function oxtIDEPaintToolControllers
   local tDataA
   
   local tTooltip, tName, tCount
   add 1 to tCount
   put "com.livecode.tool.FillColor" into tName
   put "Set paint fill color" into tTooltip
   updateOptionArray tName, "paint fill color tool", tTooltip, tCount, tDataA
   
   add 1 to tCount
   put "com.livecode.tool.LineColor" into tName
   put "Set paint line color" into tTooltip
   updateOptionArray tName, "paint line color tool", tTooltip, tCount, tDataA
   
   add 1 to tCount
   put "com.livecode.tool.LineSize" into tName
   put "Set paint line size" into tTooltip
   updateOptionArray tName, "paint line size tool", tTooltip, tCount, tDataA
   
   add 1 to tCount
   put "com.livecode.tool.BrushPattern" into tName
   put "Set paint brush pattern" into tTooltip
   updateOptionArray tName, "paint brush pattern tool", tTooltip, tCount, tDataA
   
   add 1 to tCount
   put "com.livecode.tool.PolygonSides" into tName
   put "Set number of paint polygon sides" into tTooltip
   updateOptionArray tName, "paint polygon sides tool", tTooltip, tCount, tDataA
   
   add 1 to tCount
   put "com.livecode.tool.RoundRadius" into tName
   put "Set corner radius for RoundRect tool" into tTooltip
   updateOptionArray tName, "paint polygon radius tool", tTooltip, tCount, tDataA
   
   return tDataA
end oxtIDEPaintToolControllers

/**
Returns information about the run and edit tools.

Returns: an array, keyed by the run and edit tool type IDs, 
of properties associated with each of those tools.

**/
function oxtIDERunEditTools
   local tReturnData
   put "tool" into tReturnData["com.livecode.tool.Browse"]["type"]
   put "browse tool" into tReturnData["com.livecode.tool.Browse"]["tool"]
   put "Browse Tool - Your stack is running and can be interacted with" into tReturnData["com.livecode.tool.Browse"]["tooltip"]
   put 1 into tReturnData["com.livecode.tool.Browse"]["order"]
   
   put "tool" into tReturnData["com.livecode.tool.Pointer"]["type"]
   put "pointer tool" into tReturnData["com.livecode.tool.Pointer"]["tool"]
   put "Pointer Tool - Select and edit objects" into tReturnData["com.livecode.tool.Pointer"]["tooltip"]
   put 2 into tReturnData["com.livecode.tool.Pointer"]["order"]
   
   return tReturnData
end oxtIDERunEditTools

/**
Returns information about the classic control tools.

Returns: an array, keyed by the classic control tool types that appear
in the Tools palette, of properties associated with each of those classic 
control tools.

**/
function oxtIDEClassicControls
   if sClassicObjectProperties is empty then __objectPropertiesRead
   
   local tReturnData
   repeat for each key tIndex in sClassicObjectProperties
      if tIndex is "com.livecode.interface.classic.widget" then next repeat
      if tIndex is "com.livecode.interface.classic.Player" and __playerToolHidden() then next repeat
      if sClassicObjectProperties[tIndex]["type"] is among the items of "button,field,scrollbar,player,image,data grid" then
         put sClassicObjectProperties[tIndex] into tReturnData[tIndex]
      end if
   end repeat
   return tReturnData
end oxtIDEClassicControls

function oxtIDEWidgets
   return oxtIDEExtensions("widget","installed", true)
end oxtIDEWidgets

/**
For a given list of objects, returns a structured array of properties, values and other meta data.

pObjects (string list): A list of IDs of the objects to obtain the properties for.

Return (Array): An array of data about the objects' properties.

Example:
local tPropsArray
create button
put oxtIDEGetPropertiesOfObjects(it) into tPropsArray

# Get a list of the sections needed to display this object's property inspector
local tSections
put the keys of tPropsArray into tSections

Description:
<oxtIDEGetPropertiesOfObjects> returns an array of data about the given objects'
shared properties, in a form used by the property inspector. The array has a sub-array
for each section of the inspector in which one of the shared properties falls. Each of
these sub-arrays has a sub-array for each group within the section in which one of the
shared properties falls, each of which in turn has a sub-array for each property,
containing the values and metadata associated with it.
**/
function oxtIDEGetPropertiesOfObjects pObjects
   # Validation that all the objects in the list exist
   repeat for each line tObject in pObjects
      if not exists(tObject) then return __revIDEError("Not all objects in the list provided exist")
   end repeat
   
   # Work out the type of the selected objects
   local tObjectTypeList
   put ideObjectTypesFromObjectList(pObjects) into  tObjectTypeList
   
   # Get this list of all the properties to read for the given type list
   local tSharedProperties
   put __objectPropertiesShared(tObjectTypeList, true) into tSharedProperties
   
   # Generate a list of the properties we want to retreive
   local tPropertyValues
   repeat for each line tObject in pObjects
      dispatch function "__readPropertiesOfControl" to tObject with the keys of tSharedProperties, tPropertyValues
      
      repeat for each key tPropertyName in tPropertyValues
         if tPropertyName begins with "effective" then next repeat
         if tPropertyValues["effective" && tPropertyName] is not empty then
            put tPropertyValues["effective" && tPropertyName] into tSharedProperties[tPropertyName]["effective value"][tObject]
         end if
         put tPropertyValues[tPropertyName] into tSharedProperties[tPropertyName]["value"][tObject]
      end repeat
   end repeat
   
   //put the executioncontexts & return & the milliseconds & return & return & return after msg
   
   return tSharedProperties
end oxtIDEGetPropertiesOfObjects

function oxtIDEGetPropertyOfObject pObject, pProperty
   return the pProperty of pObject
end oxtIDEGetPropertyOfObject

/**
Use to get a complete list of all editable stacks in the IDE.

returns (String): A return delimited list of stack names
**/
function oxtIDEEditableStacks
   local tEditableStacks
   repeat for each line tStack in the openstacks
      if the mode of stack tStack is 1 and \
            the visible of stack tStack is true then
         if tEditableStacks is empty then
            put tStack into tEditableStacks
         else
            put return & tStack after tEditableStacks
         end if
      end if
   end repeat
   return tEditableStacks
end oxtIDEEditableStacks

/**
Use to get a list of of all the global variables.

returns (list): A comma delimited list of global variable names
**/
function oxtIDEGlobalVariables
   if oxtIDEGetPreference("cShowRevolutionStacks") is true then return the globals
   
   local tGlobalList
   repeat for each item tGlobalName in the globals
      if tGlobalName begins with "gREV" then next repeat
      if tGlobalList is empty then
         put tGlobalName into tGlobalList
      else
         put comma & tGlobalName after tGlobalList
      end if
   end repeat
   sort items of tGlobalList
   
   return tGlobalList
end oxtIDEGlobalVariables

function oxtIDEGlobalProperties
   return URL("file:" & oxtIDESpecialFolderPath("globals") & slash & "globalProperties.txt")
end oxtIDEGlobalProperties

local sRangeArray
function oxtIDEGlobalPropertyRange pProperty
   if sRangeArray is empty then
      local tRangeArray, tLine
      put URL("file:" & oxtIDESpecialFolderPath("globals") & slash & "rangeArray.txt") into tRangeArray
      set the itemdel to tab
      
      repeat for each line tLine in tRangeArray
         replace comma with return in item 2 of tLine
         put item 2 of tLine into sRangeArray[item 1 of tLine]
      end repeat
   end if
   return sRangeArray[pProperty]
end oxtIDEGlobalPropertyRange

local sContinuousRangeArray
function oxtIDEGlobalPropertyContinuousRange pProperty
   if sContinuousRangeArray is empty then
      local tContinuousArray, tLine
      put URL("file:" & oxtIDESpecialFolderPath("globals") & slash & "continuousArray.txt") into tContinuousArray
      set the itemdel to tab
      
      repeat for each line tLine in tContinuousArray
         replace comma with return in item 2 of tLine
         put item 2 of tLine into sContinuousRangeArray[item 1 of tLine]
      end repeat
   end if
   return sContinuousRangeArray[pProperty]
end oxtIDEGlobalPropertyContinuousRange

/**
Used by the PI to make a substack into a mainstack
**/
command oxtIDEMakeSubstackMainstack pObj
   set the mainstack of pObj to the short name of pObj
end oxtIDEMakeSubstackMainstack

/**
A list of the current mainstacks

Returns: A list of the names of the mainstacks currently in memory, one per line

Description:
Use the <ideMainStacks> function to retrieve a list of the names of the mainstacks
in memory, taking into account the Show IDE Stacks preference.
**/
function ideMainStacks
   local tShowIDEStacks
   put oxtIDEGetPreference("cShowRevolutionStacks") into tShowIDEStacks
   
   if tShowIDEStacks then
      return the mainstacks
   else
      return ideUserMainStacks()
   end if
end ideMainStacks

/**
A list of the current user mainstacks

Returns: A list of the names of the user mainstacks currently in memory, one per line

Description:
Use the <ideUserMainStacks> function to retrieve a list of the names of the mainstacks
in memory, excluding those which are part of the IDE.

See the <oxtIDEStackNameIsIDEStack> function for details of when a stack is considered
part of the IDE.

References: oxtIDEStackNameIsIDEStack (function)
**/
function ideUserMainStacks
   return __ideRemoveIDEStackNamesFromList(the mainstacks)
end ideUserMainStacks

private function __ideRemoveIDEStackNamesFromList pStackNames
   local tFiltered
   repeat for each line tName in pStackNames
      if oxtIDEStackNameIsIDEStack(tName) then next repeat
      if tFiltered is empty then
         put tName into tFiltered
      else
         put return & tName after tFiltered
      end if
   end repeat
   return tFiltered
end __ideRemoveIDEStackNamesFromList

private function __ideFilterStackNameListWithPreference pStackNames
   # Are IDE stacks required
   local tShowIDEStacks
   put oxtIDEGetPreference("cShowRevolutionStacks") into tShowIDEStacks
   
   if tShowIDEStacks then
      return pStackNames
   end if
   
   return __ideRemoveIDEStackNamesFromList(pStackNames)
end __ideFilterStackNameListWithPreference

private function __ideRemoveIDEObjectIDsFromList pObjectList
   local tFiltered
   repeat for each line tID in pObjectList
      if oxtIDEObjectIsOnIDEStack(tID) then next repeat
      if tFiltered is empty then
         put tID into tFiltered
      else
         put return & tID after tFiltered
      end if
   end repeat
   return tFiltered
end __ideRemoveIDEObjectIDsFromList

private function __ideFilterObjectIDListWithPreference pObjectList
   # Are IDE stacks required
   local tShowIDEStacks
   put oxtIDEGetPreference("cShowRevolutionStacks") into tShowIDEStacks
   
   if tShowIDEStacks then
      return pObjectList
   end if
   
   return __ideRemoveIDEObjectIDsFromList(pObjectList)
end __ideFilterObjectIDListWithPreference

function oxtIDEStacksForDataView pIndex
   local tSortType, tSortOrder
   oxtIDEGetPBSortPreferences "pb_stackSort", tSortType, tSortOrder
   
   # Get list of stacks to display
   local tMainStacks, tInvertedMainStacks
   
   put ideMainStacks() into tMainStacks
   -- OXT-Beyond: the stacks chosen under the Project Browser's Hide stacks
   -- (pb_hiddenStacks, one name a line, empty until one is chosen) are
   -- left out of its list
   local tHidden, tShown
   put oxtIDEGetPreference("pb_hiddenStacks") into tHidden
   if tHidden is not empty then
      set the wholeMatches to true
      repeat for each line tStack in tMainStacks
         if tStack is not among the lines of tHidden then put tStack & return after tShown
      end repeat
      delete the last char of tShown
      put tShown into tMainStacks
   end if
   if tSortType is "name" then
      if tSortOrder is "ascending" then
         sort lines of tMainStacks ascending
      else
         sort lines of tMainStacks descending
      end if
   else
      if tSortOrder is "ascending" then
         ## No nothing this is the correct order
      else 
         repeat with x = the number of lines in tMainStacks down to 1
            put line x of tMainStacks & return after tInvertedMainStacks
         end repeat
         delete the last line of tMainStacks
         put tInvertedMainStacks into tMainStacks
      end if
   end if
   
   # Recurse through the stacks to get their data
   local tStacksData, tCount
   repeat for each line tStack in tMainStacks
      dispatch function "__readStructureOfStackForDataView" to stack tStack with tStacksData,, 1,pIndex
   end repeat
   return tStacksData
end oxtIDEStacksForDataView

/*
Gets the data associated with a stack. It recurses through the cards, containers and objects getting the property data associated with each.

returns (array): An array representing a tree structure of controls and their properties.
*/
function oxtIDEStacks pExpandedStackList
   # Get list of stacks to display
   local tMainStacks
   put __ideFilterStackNameListWithPreference(the mainstacks) into tMainStacks
   
   # Recurse through the stacks to get their data
   local tStacksData, tCount
   put 1 into tCount
   repeat for each line tStack in tMainStacks
      put empty into tStacksData[tCount]
      dispatch function "__readStructureOfStack" to stack tStack with tStacksData[tCount]
      add 1 to tCount
   end repeat
   return tStacksData
end oxtIDEStacks

/*
Gets the data associated with all the frontscripts.

returns (array): A numerically keyed (for ordering) array with property:value pairs for each key.
*/
function oxtIDEFrontScripts
   # Get the list of frontscripts
   # If IDE elements are on not showing, filter the list for rev stacks
   local tFrontScripts
   put __ideFilterObjectIDListWithPreference(the frontscripts) into tFrontScripts
   
   # Create the list of properties to retrieve
   local tProperties
   put "short name" & return & "scriptlines" & return & "scriptstatus" & return & "long id" into tProperties
   
   # Loop through the frontscripts getting the required properties
   # and build the return array
   local tCount, tData
   put 1 into tCount
   repeat for each line tFrontScriptObject in tFrontScripts
      dispatch function "__readPropertiesOfControl" to tFrontScriptObject with tProperties, tData[tCount]
      add 1 to tCount
   end repeat
   
   return tData
end oxtIDEFrontScripts

/*
Gets the data associated with all backscrips.

returns (array): A numerically keyed (for ordering) array with property:value pairs for each key.
*/
function oxtIDEBackScripts
   # Get the list of backscripts
   # If IDE elements are on not showing, filter the list for rev stacks
   local tBackScripts
   put __ideFilterObjectIDListWithPreference(the backscripts) into tBackScripts
   
   # Create the list of properties to retrieve
   local tProperties
   put "short name" & return & "scriptlines" & return & "scriptstatus" & return & "long id" into tProperties
   
   # Loop through the frontscripts getting the required properties
   # and build the return array
   local tCount, tData
   put 1 into tCount
   repeat for each line tBackScriptObject in tBackScripts
      dispatch function "__readPropertiesOfControl" to tBackScriptObject with tProperties, tData[tCount]
      add 1 to tCount
   end repeat
   
   return tData
end oxtIDEBackScripts

/*
Gets the data associated with all the stacks in use.

returns (array): A numerically keyed (for ordering) array with property:value pairs for each key.
*/
function oxtIDEStacksInUse
   # Get the list of frontscripts
   local tStacksInUse
   put __ideFilterStackNameListWithPreference(the stacksInUse) into tStacksInUse
   
   # Create the list of properties to retrieve
   local tProperties
   put "short name" & return & "scriptstatus" & return & "scriptlines" into tProperties
   
   # Loop through the stacks in use getting the required properties
   # and build the return array
   local tCount, tData
   put 1 into tCount
   repeat for each line tStack in tStacksInUse
      dispatch function "__readPropertiesOfControl" to stack tStack with tProperties, tData[tCount]
      put "stack" && quote & tStack & quote into tData[tCount]["long id"]
      add 1 to tCount
   end repeat
   
   return tData
end oxtIDEStacksInUse

function oxtIDEStackIsIDEWindow pStackName
   if pStackName begins with oxtIDEScriptEditorPrefix() or pStackName is "revDictionary" \
         or pStackName is "revResourceCenter" or pStackName is "revOnline" then
      return true
   end if
   
   return false
end oxtIDEStackIsIDEWindow

function oxtIDEAPIFilters
end oxtIDEAPIFilters

function oxtIDEAPIFilter pFilters
end oxtIDEAPIFilter

function oxtIDEAPI pType, pName
end oxtIDEAPI

function oxtIDELocalisedString
end oxtIDELocalisedString

/*
Sets a preference.

pPreferenceName (String): The name of the preference to set
pValue (Any): The value to set the preference to
tags: preferences
Example: set oxtIDEGetPreference("text size") to 12
Returns (Any): The value of the preference
*/
on oxtIDESetPreference pPreferenceName, pValue
   if the pPreferenceName of stack "revpreferences" is not pValue then
      set the pPreferenceName of stack "revpreferences" to pValue
      oxtInternal__SavePreferences
      ideMessageSend "idePreferenceChanged:" & pPreferenceName,pValue
   end if
end oxtIDESetPreference

-- OXT-Beyond Experimental: the colour the IDE is drawn in, which was chosen
-- here for Home, Learn and the windows in their look (oxtIDELookAccent,
-- oxtIDESetLookAccent, oxtIDELookAccentColor), is the library
-- oxtIDEColors' now, for the whole IDE.

-- OXT-Beyond: the size of the words of the Answer and Ask dialogs in the
-- IDE, chosen in Preferences > Appearance (LittleNemo, openxtalk.org
-- p=27667): the dialogs gave them 12 or 13 points however large the rest
-- of the IDE was. "Default", or no choice, is the platform's size as it
-- was, so nothing changes until a size is picked. The dialogs read the
-- preference cDialogTextSize themselves as they open (their
-- oxtAnswerDialogTextSize and oxtAskDialogTextSize), where the
-- dialogTextSize a script gives their stack comes first; a standalone has
-- no preferences, so it draws them as a script asks or at the platform's
-- size.
constant kIDEDialogTextSizes = "Default,12,13,14,16,18,20,24"

function oxtIDEDialogTextSizes
   return kIDEDialogTextSizes
end oxtIDEDialogTextSizes

-- The size chosen, a number from 6 to 72, or "Default"
function oxtIDEDialogTextSize
   local tSize
   put oxtIDEGetPreference("cDialogTextSize") into tSize
   if tSize is an integer and tSize >= 6 and tSize <= 72 then return tSize + 0
   return "Default"
end oxtIDEDialogTextSize

-- Returns empty, or why the size was refused
command oxtIDESetDialogTextSize pSize
   if pSize is empty or pSize is "Default" then
      oxtIDESetPreference "cDialogTextSize", empty
      return empty
   end if
   if not (pSize is an integer and pSize >= 6 and pSize <= 72) then
      return "not a text size from 6 to 72:" && pSize
   end if
   oxtIDESetPreference "cDialogTextSize", pSize + 0
   return empty
end oxtIDESetDialogTextSize

-- OXT-Beyond: the size of the text in the Script Editor, changed at once
-- in every open one, and kept as the preference the Preferences window
-- shows (OpenXTalkPaul, openxtalk.org p=26645). The scriptTextSize
-- command and the Script Editor's Edit > Text Size menu both come here.
-- Returns empty, or why the size was refused (nothing is changed then).
constant kIDEScriptTextSizeMin = 6
constant kIDEScriptTextSizeMax = 144
command oxtIDESetScriptEditorTextSize pSize
   if pSize is not an integer or pSize < kIDEScriptTextSizeMin \
         or pSize > kIDEScriptTextSizeMax then
      return "the size must be a whole number from" && kIDEScriptTextSizeMin \
            && "to" && kIDEScriptTextSizeMax
   end if
   put pSize + 0 into pSize
   
   -- The engine's own property, which HyperCard had and nothing reads
   set the scriptTextSize to pSize
   
   -- Options ticked in an open editor are kept in memory until it closes;
   -- save them first, because the update below reads every preference
   -- again from the preferences stack
   local tMain
   put oxtScriptEditorMain() into tMain
   if tMain is not empty and exists(tMain) and oxtListScriptEditors() is not empty then
      dispatch "sePrefSave" to tMain
   end if
   oxtIDESetPreference "cScriptEditor,editor,fontsize", pSize
   if tMain is not empty and exists(tMain) then
      dispatch "oxtSEUpdateEditors" to tMain with true
   end if
   -- (Preferences, when it is open, hears of it: it subscribes to this)
   return empty
end oxtIDESetScriptEditorTextSize

function oxtIDEScriptEditorTextSize
   return oxtIDEGetPreference("cScriptEditor,editor,fontsize")
end oxtIDEScriptEditorTextSize

command oxtIDESetPreferenceOfSet pSetName, pPreferenceName, pValue
   local tProps
   put the customproperties[pSetName] of stack "revpreferences" into tProps
   put pValue into tProps[pPreferenceName]
   set the customproperties[pSetName] of stack "revpreferences" to tProps
   oxtInternal__SavePreferences
   local tParams
   put pSetName into tParams[1]
   put pPreferenceName into tParams[2]
   put pValue into tParams[3]
   ideMessageSendWithParameters "idePreferenceOfSetChanged", "", tParams
end oxtIDESetPreferenceOfSet

command oxtIDEDeletePreferenceSet pSetName
   local tSets, tLineOffset
   put the custompropertysets of stack "revpreferences" into tSets
   put lineOffset(pSetName, tSets) into tLineOffset
   if tLineOffset is not 0 then
      delete line tLineOffset of tSets
      set the customPropertySets of stack "revpreferences" to tSets
      oxtInternal__SavePreferences
   end if
end oxtIDEDeletePreferenceSet

/**
Gets a preference.

pPreferenceName (String): The name of the preference
tags: preferences
Example: set the textsize of field 1 to oxtIDEGetPreference("text size")
Returns (Any): The value of the preference
*/
function oxtIDEGetPreference pPreferenceName
   local tValue
   
   -- OXT-Beyond: a saved preference wins. Run from a clone (not
   -- installed), __DevPreference gives the IDE developers' defaults
   -- (strict compilation on, for example), but it used to override the
   -- saved value too, so Strict Compilation Mode could not be turned off
   -- there and came back on whenever a script editor reloaded its
   -- preferences (bwmilby, openxtalk.org p=27489). Installed, nothing
   -- changes: __DevPreference gives nothing there.
   if there is a stack "revPreferences" then
      put the pPreferenceName of stack "revPreferences" into tValue
   end if
   
   if tValue is empty then
      __DevPreference pPreferenceName, tValue
   end if
   
   if pPreferenceName is "cScriptEditor,editor,font" and \
         tValue is empty and \
         "Source Code Pro" is among the lines of the fontNames then
      return "Source Code Pro"
   end if
   
   return tValue
end oxtIDEGetPreference

function oxtIDEGetPreferenceOfSet pSetName, pPreferenceName
   local tProps
   put the customproperties[pSetName] of stack "revpreferences" into tProps
   return tProps[pPreferenceName]
end oxtIDEGetPreferenceOfSet

command __DevPreference pPreferenceName, @rValue
   if not oxtEnvironmentIsInstalled() then
      switch pPreferenceName
         case "cScriptEditor,explicitVariables"
         case "cScriptEditor,preserveVariables"
            put true into rValue
            break
         case "cScriptEditor,editor,commentchar"
            put "--" into rValue
            break
         case "cScriptEditor,editor,tabdepth"
            put 3 into rValue
            break
      end switch
      
   end if
end __DevPreference

function oxtIDEPreferences
   return the customproperties of stack "revpreferences"
end oxtIDEPreferences

function oxtIDEPreferenceNames
   local tPreferenceNames
   repeat for each key tKey in (the customproperties of stack "revpreferences")
      if tPreferenceNames is empty then
         put tKey into tPreferenceNames
      else
         put return & tKey after tPreferenceNames
      end if
   end repeat
   return tPreferenceNames
end oxtIDEPreferenceNames

/*
The IDE has a repository of icon images which are used for ui elements in the IDE. The oxtIDEIconID function converts a "name-size" tag into a LiveCode ID suitable for direct use.

pIcon (String): The "name-size" tag for the given icon. The name is the name of the icon. The size is the size of the icon and should be one of 16, 24, 32, 64, 128
tags:icons
Example: set the icon of button 1 to oxtIDEIconID("help-32")
Returns (integer): The id of the image object on the revIconsNew stack.
*/
function oxtIDEIconID pIcon
   if not exists(image pIcon of card 1 of stack "reviconsnew") then return pIcon && " does not exist"
   return the ID of image pIcon of card 1 of stack "reviconsnew"
end oxtIDEIconID

/*
The IDE uses a number of referenced images as icons, to ensure these images do not clash with user images IDs in the reserved range are assigned. The reserved range is 101000 to 103000

Returns (integer): The next available ID in the reserved range.
*/

constant kFirstReservedIconID = 101000

function oxtIDENewIconID
   local tNextIconID, tIDList
   
   put the ID stack "revTools" & comma into tIDList
   put the ID of stack "revMenubar" & comma after tIDList
   put the ID of stack "revIDELibrary" & comma after tIDList
   put kFirstReservedIconID after tIDList
   
   put max(tIDList) + 1 into tNextIconID
   return tNextIconID
end oxtIDENewIconID

function oxtIDEThemePath
   # Get the platform and system version
   local tPlatformName, tSystemVersion
   put oxtIDEPlatform() into tPlatformName
   put oxtIDEPlatformVersion() into tSystemVersion
   
   # Find nearest theme version for the given platform
   oxtIDEPushDefaultFolder oxtIDESpecialFolderPath("themes")
   
   local tClosestThemeNumber, tHighestThemeNumber
   repeat for each line tThemeFolder in the folders
      if char 1 of tThemeFolder is "." then next repeat
      
      local tThemeFolderStart
      put "com.livecode.theme." & tPlatformName into tThemeFolderStart
      
      if tThemeFolder begins with tThemeFolderStart then
         delete char 1 to the number of chars of tThemeFolderStart + 1 of tThemeFolder
         
         if highestVersionNumber(tSystemVersion,tThemeFolder) < 2 and highestVersionNumber(tClosestThemeNumber,tThemeFolder) is 2 then
            --if tThemeFolder <= tSystemVersion and tThemeFolder > tClosestThemeNumber then
            put tThemeFolder into tClosestThemeNumber
         end if
         
         # keep track of the highest number
         if highestVersionNumber(tHighestThemeNumber,tThemeFolder) is 2 then
            put tThemeFolder into tHighestThemeNumber
         end if
      end if
   end repeat
   
   # Build the path to the theme
   local tThemeName
   if tClosestThemeNumber is empty then
      if tHighestThemeNumber is not empty then
         put "com.livecode.theme." & tPlatformName & "." & tHighestThemeNumber into tThemeName
      else
         put "com.livecode.theme." & tPlatformName into tThemeName
      end if
   else
      put "com.livecode.theme." & tPlatformName & "." & tClosestThemeNumber into tThemeName
   end if
   
   oxtIDEPopDefaultFolder
   
   return oxtIDESpecialFolderPath("themes") & slash & tThemeName
end oxtIDEThemePath

function highestVersionNumber pVersionNumber1, pVersionNumber2
   set the itemdel to "."
   local tCount
   put max(the number of items of pVersionNumber1,the number of items of pVersionNumber2) into tCount
   repeat with x = 1 to tCount
      if item x of pVersionNumber1 > item x of pVersionNumber2 then return 1
      else if item x of pVersionNumber1 < item x of pVersionNumber2 then return 2
   end repeat
   return 0
end highestVersionNumber

function oxtIDEPlatform
   if the platform begins with "mac" then return "mac"
   else if the platform begins with "win" then return "win"
   else if the platform begins with "linux" then return "linux"
   else if the platform begins with "iphone" then return "ios"
   else if the platform begins with "android" then return "android"
   -- OXT-Beyond: the web IDE (whose platform is HTML5) wears the Linux
   -- theme, as oxtEnvironmentPlatform calls its platform Linux
   else if oxtEnvironmentIsWeb() then return "linux"
   return __revIDEError("Unknown Platform")
end oxtIDEPlatform

function oxtIDEPlatformVersion
   local tSystemVersion
   put the systemVersion into tSystemVersion
   
   if tSystemVersion begins with "Windows" or tSystemVersion begins with "NT"   then return the last word of tSystemVersion
   return tSystemVersion
end oxtIDEPlatformVersion

-- OXT-Beyond: the colour for the text of a list row that is hilited in
-- pHiliteColor (the row's background), for the Project Browser's rows. On
-- Linux the hilite is the GTK theme's selection colour, which can be
-- light or dark whatever the desktop (Ubuntu's yellow in its dark theme,
-- its purple in the light one), and the accentColor as the text was
-- unreadable on it (bwmilby, openxtalk.org p=25550): black or white,
-- whichever stands out more (the WCAG relative luminance of the hilite).
-- In the web IDE, and on macOS and Windows, it is white, as LiveCode drew
-- it (its oxtIDEColor("dataView_TextHiliteColor") was "255,255,255"):
-- OpenXTalk made it the accentColor, a blue on each of them (macOS's
-- controlAccentColor, the hiliteColor on Windows and the web), and the
-- names were blue on the blue hilite, the same in the light and dark
-- appearances (bwmilby, openxtalk.org p=26171; littlenemo, p=26169; seth's
-- decision of 2026-11-08 for the web, 0.2.7-rc.6.19). On a light hilite,
-- as the grey (212,212,212) of a list that does not have the focus, where
-- white would hardly show, it is black. A colour given by name answers
-- white in the web IDE and oxtIDEColor("dataView_TextHiliteColor") on a
-- desktop, as before. pWeb true answers as the web IDE does, false as a
-- desktop does; empty asks oxtEnvironmentIsWeb. pPlatform answers for that
-- platform (as the platform names it); empty is this one.
function oxtIDEHilitedTextColor pHiliteColor, pWeb, pPlatform
   local tLuminance, tChannel, tValue, tByName
   if pWeb is not among the items of "true,false" then
      put oxtEnvironmentIsWeb() is true into pWeb
   end if
   if pPlatform is empty then
      put the platform into pPlatform
   end if
   put the number of items of pHiliteColor is not 3 into tByName
   if not tByName then
      put 0 into tLuminance
      repeat with tChannel = 1 to 3
         put item tChannel of pHiliteColor into tValue
         if tValue is not an integer or tValue < 0 or tValue > 255 then
            put true into tByName
            exit repeat
         end if
         put tValue / 255 into tValue
         if tValue <= 0.03928 then
            put tValue / 12.92 into tValue
         else
            put ((tValue + 0.055) / 1.055) ^ 2.4 into tValue
         end if
         add tValue * item tChannel of "0.2126,0.7152,0.0722" to tLuminance
      end repeat
   end if
   if tByName then
      if pWeb then return "255,255,255"
      return oxtIDEColor("dataView_TextHiliteColor")
   end if
   if pPlatform is "Linux" and not pWeb then
      -- black on it, (L + 0.05) / 0.05, against white on it, 1.05 / (L + 0.05)
      if tLuminance > 0.179 then return "0,0,0"
      return "255,255,255"
   end if
   -- white, unless it would read below about 1.9 to 1 (and black above 11)
   if tLuminance > 0.5 then return "0,0,0"
   return "255,255,255"
end oxtIDEHilitedTextColor

-- OXT-Beyond: true when the desktop is dark, as the Tools palette and
-- Learn's kit read it (revTools' tmGenerate, revLearnKit's
-- lkReadAppearance): the systemAppearance on macOS and Windows, and on
-- Linux, where the systemAppearance is always light, how dark the GTK
-- theme's window colour is (the effective colour of a stack that sets
-- none). For the IDE's windows that draw their own colours.
function oxtIDEAppearanceIsDark
   local tSum, tSaved, tError
   try
      if the platform contains "linux" then
         put the backgroundColor of me into tSaved
         lock screen
         set the backgroundColor of me to empty
         put the effective backgroundColor of me into tSum
         set the backgroundColor of me to tSaved
         unlock screen
         if item 1 of tSum is a number and item 3 of tSum is a number then
            return item 1 of tSum + item 2 of tSum + item 3 of tSum < 234
         end if
         return false
      end if
      return the systemAppearance is "dark"
   catch tError
      -- (an engine without the property: light, as before)
   end try
   return false
end oxtIDEAppearanceIsDark

function oxtIDEColor pTag
   local tAppearance
   
   --# Added by skids 7 Dec 2025.
   put the SystemAppearance into tAppearance
   --
   -- OXT-Beyond: on Linux the systemAppearance is always light, so under a
   -- dark GTK theme the text and rows below were the light appearance's
   -- (the Project Browser's light rows, inverted to look dark, had a brown
   -- selection and tan script counts). There the theme's own window colour
   -- says whether the IDE is dark, as it does for the Tools palette.
   if tAppearance is not "dark" and the platform contains "linux" then
      switch pTag
         case "text_1"
         case "text_2"
         case "text_3"
         case "dataView_themedRowColor"
         case "dataView_themedRowAlternateColor"
         case "dataView_disclosureIconColor"
            if oxtIDEAppearanceIsDark() then put "dark" into tAppearance
            break
      end switch
   end if
   
   -- OXT-Beyond Experimental: a colour that is the IDE's own, and not the
   -- appearance's, is a shade of the one chosen for it (oxtIDEColors), and
   -- what it is here when none is
   if pTag is "edition_color" then
      return oxtIDELookColor("mark", empty, oxtEnvironmentEditionProperty("color"))
   end if
   
   -- Change by Skids, 7 Dec 2025, added colour switching to text based on systemappearance 
   -- which is stored in var tAppearance. First 3 case clauses have been modified with the
   -- original code commented out.
   
   switch pTag
      --case "text_1"
      --return "0,0,0"
      --break
      --case "text_2"
      --return "125,125,125"
      --break
      --case "text_3"
      -- return "255,255,255"
      --break
      
      -- Colour switching added by Skids 7 Dec 2025 first 3 clause
      case "text_1"
         if tAppearance is "dark" then
            return "255,255,255"
         else
            return "0,0,0"
         end if
         break
      case "text_2"
         if tAppearance is "dark" then
            return "201,201,201"
         else
            return "125,125,125"
         end if
         break
      case "text_3"
         if tAppearance is "dark" then
            return "255,255,255"  --white
         else
            return "0,0,0"
         end if
         break
      case "dataView_rowColor"
         return "255,255,255"
         break
      case "dataView_rowAlternateColor"
         return "238,238,238"
         break
      -- OXT-Beyond: the rows of a list whose text follows the appearance
      -- (text_1, text_2 and text_3 above): the Project Browser and the
      -- Message Box. The two above stay light in both appearances, for
      -- the lists whose text is dark in both (the Extension Manager's).
      -- Before, the Project Browser's rows were white and light grey in
      -- the dark appearance too, under white text.
      case "dataView_themedRowColor"
         if tAppearance is "dark" then
            return "30,30,30"
         else
            return "255,255,255"
         end if
         break
      case "dataView_themedRowAlternateColor"
         if tAppearance is "dark" then
            return "42,42,42"
         else
            return "238,238,238"
         end if
         break
      case "dataView_hiliteColor"
         return oxtIDELookColor("selection", false, "48,160,209")
         break
      case "dataView_alternateHiliteColor"
         return oxtIDELookColor("selection", false, "34,154,206")
         break
      case "dataView_TextHiliteColor"
         return the accentColor
         break
      -- OXT-Beyond: keep script badges contrast-safe in both appearances
      -- and selection states; all Project Browser row types use this pair.
      case "dataView_scriptBadgeTextColor"
         return "255,255,255"
      case "dataView_scriptBadgeBackgroundColor"
         return oxtIDELookColor("badge", false, "36,83,128")
      case "dataView_scriptBadgeErrorBackgroundColor"
         return "160,32,32"
      case "dataView_scriptBackgroundColor"
         return oxtIDELookColor("badge", false, "34,154,206")
         break
      case "dataView_scriptErrorBackgroundColor"
         return "255,0,0"
         break
      -- OXT-Beyond: the marks that fold a row of the Project Browser and the
      -- lines between them, on its dark rows too (99,99,99 was dim there)
      case "dataView_disclosureIconColor"
         if tAppearance is "dark" then
            return "160,160,160"
         else
            return "99,99,99"
         end if
         break         
      case "dataView_disclosureIconHiliteColor"
         return "216,216,216"
         break 
      case "palette_background"
         if the platform is "Win32" then
            return "240,240,240"
         else
            return the effective backgroundColor of this stack
         end if
         break
      case "propertyInspector_multiValueBackground"
         return "200,206,215"
         break
   end switch
   
   return ideColorGet(pTag)
end oxtIDEColor

-- OXT-Beyond: gives the tree view widget pTree (its long id), in one of
-- the IDE's windows, the colours of the appearance: the Script Editor's
-- variables, and the Property Inspector's custom properties and arrays. In
-- the dark one its rows are those of the IDE's other lists (kDarkRow, the
-- dark appearance's oxtIDEColor "dataView_themedRowColor").
-- Of its own the widget is dark only where the systemAppearance is, and on
-- Linux that is always light, so its rows were near white in a dark
-- window; and where it is dark, a chosen row had dark grey words on blue
-- (paintText in treeview.lcb draws them in the rows' colour). In the light
-- appearance the tree has the widget's defaults, as before, and
-- pLightBorder for its lines when it is given. pDark, true or false,
-- answers for that appearance; empty is the desktop's. OXT-Beyond
-- Experimental: with a colour chosen for the IDE the chosen row is a tint of
-- that, which the rows' words can be read on.
constant kDarkRow = "30,30,30"
command oxtIDEColorTreeView pTree, pLightBorder, pDark
   if pDark is empty then put oxtIDEAppearanceIsDark() into pDark
   if pDark then
      set the foregroundColor of pTree to "220,220,220"
      set the backgroundColor of pTree to kDarkRow
      set the hiliteColor of pTree to oxtIDELookColor("row", true, oxtIDEColor("dataView_hiliteColor"))
      set the borderColor of pTree to "120,120,120"
   else
      if pLightBorder is empty then put "109,109,109" into pLightBorder
      set the foregroundColor of pTree to "50,50,50"
      set the backgroundColor of pTree to "244,244,244"
      set the hiliteColor of pTree to oxtIDELookColor("row", false, "10,95,244")
      set the borderColor of pTree to pLightBorder
   end if
end oxtIDEColorTreeView

-- OXT-Beyond: the colour behind the rows of one of the IDE's lists (its
-- viewProp "background color"), seen where there are no rows: empty, as
-- before, so what is there is the window's, but on macOS in the dark
-- appearance. There the engine fills an object that sets no colour with a
-- grey lighter than the window and than the rows (61,61,61), so it is the
-- colour of the window pWindow, a stack's long id. pDark and pPlatform
-- answer for that appearance and system; empty is this desktop's.
function oxtIDEListGround pWindow, pDark, pPlatform
   if pPlatform is empty then put the platform into pPlatform
   if pPlatform is not "MacOS" then return empty
   if pDark is empty then put oxtIDEAppearanceIsDark() into pDark
   if not pDark then return empty
   return the effective backgroundColor of pWindow
end oxtIDEListGround

-- OXT-Beyond: a plain grey frame, on macOS, for the fields of the window
-- pWindow (a stack's long id) that have a sunken one of one pixel. The
-- engine draws such a frame in two colours, black at the left and top and
-- white at the right and bottom: in the light appearance half of it was
-- white on white, and in the dark one the other half was black on nearly
-- black. The grey is seen in both. (A frame of two pixels is the system's
-- own.) Windows and Linux have colours of their own for the two halves, and
-- there nothing changes. pPlatform answers for that system; empty is this
-- one.
command oxtIDEPlainFieldFrames pWindow, pPlatform
   local tField, i, j
   if pPlatform is empty then put the platform into pPlatform
   if pPlatform is not "MacOS" then exit oxtIDEPlainFieldFrames
   repeat with i = 1 to the number of cards of pWindow
      repeat with j = 1 to the number of fields of card i of pWindow
         put the long id of field j of card i of pWindow into tField
         if the threeD of tField and the showBorder of tField and the borderWidth of tField is 1 then
            set the threeD of tField to false
            set the borderColor of tField to "128,128,128"
         end if
      end repeat
   end repeat
end oxtIDEPlainFieldFrames

-- OXT-Beyond: a plain grey frame, in light and dark, for the groups of the
-- window pWindow (a stack's long id) that have the system's (threeD, two
-- pixels). On macOS the system draws nothing there any more, so that a
-- group's name stood over nothing; and on Linux the frame of a group that
-- does not show its name was a black line at the left and top alone. Around
-- a name Linux's is a good one, as Windows's always is, and those stay. The
-- engine leaves the room for the name in the plain frame too. pPlatform
-- answers for that system; empty is this one.
command oxtIDEPlainGroupFrames pWindow, pPlatform
   local tGroup, i, j
   if pPlatform is empty then put the platform into pPlatform
   if pPlatform is not among the items of "MacOS,Linux" then exit oxtIDEPlainGroupFrames
   repeat with i = 1 to the number of cards of pWindow
      repeat with j = 1 to the number of groups of card i of pWindow
         put the long id of group j of card i of pWindow into tGroup
         if not (the threeD of tGroup and the showBorder of tGroup and the borderWidth of tGroup is 2) then next repeat
         if pPlatform is "Linux" and the showName of tGroup then next repeat
         set the threeD of tGroup to false
         set the borderWidth of tGroup to 1
         set the borderColor of tGroup to "128,128,128"
      end repeat
   end repeat
end oxtIDEPlainGroupFrames

-- OXT-Beyond: draws pObject (the long id of an image, or of a button that
-- is only its picture) light in the dark appearance: a picture of dark
-- lines, in a row of one of the IDE's lists, could hardly be seen there. In
-- the light one it is as it was. pDark, true or false, answers for that
-- appearance; empty is the desktop's.
command oxtIDELightenPicture pObject, pDark
   if pDark is empty then put oxtIDEAppearanceIsDark() into pDark
   if pDark then
      set the colorOverlay["color"] of pObject to "210,210,210"
      set the colorOverlay["opacity"] of pObject to 150
   else
      set the colorOverlay of pObject to empty
   end if
end oxtIDELightenPicture

-- OXT-Beyond: pictures of the IDE's buttons that are drawn for a light
-- window. In a dark one the small ones, which are all dark lines, could
-- hardly be seen: arrows, a trash can, a plus, a line that wraps, a grid, a
-- folder, a wand and a pencil, and what some of them show while the button
-- is pressed (revIcons). So could those of the Inclusions and Mac pages of
-- the Standalone Settings (that stack's own). And the pictures of a
-- Windows, a Mac and a Linux window (revGeneralIcons) were white in it, and
-- the two warning signs of the Error window stood on a white square, as did
-- the cross that empties a field (Preferences, Standalone Settings). The
-- rulers, in pixels, centimeters and inches, were two white strips. And of
-- the Script Editor's toolbar, Undo and Redo were a dark blue, darker than
-- when there is nothing to undo, and Step Into, Step Over and Step Out had
-- lost the lines beside their arrows. The window beside the name of the
-- stack in the Message Box (that stack's own) was a dark grey too, and so
-- were the arrows of the Menu Builder. Of Replicate's three pictures the
-- arrow beside the turned square was black.
constant kIconsForLight = "202696,202697,205493,200888,202662,202663,202667,202668,202669,202670,202672,202706,202707,202708,202709,202710,202711,22781,3729,210116,210117,210118,200705,200708,200709,200711,200712,200713,205000,205001,205002,205006,205007,205132,205138,205141,205144,205150,172079,172080,172081,203281,203282,203283,203284,203285,203286,203287,203288,203289,203290,200721"
constant kIconStacks = "revIcons,revGeneralIcons,Message Box"
constant kIconsOnWhite = "202696,202697,205493"
constant kIconsBlue = "205000,205001,205002,205006,205007"
constant kIconsDisabled = "205132,205138,205141,205144,205150"
constant kIconsInColour = "200721"
constant kDarkIconOffset = 1000000
local sIconWindows

-- OXT-Beyond: gives the buttons of pObject (the long id of a button, or of
-- a group or card in one of the IDE's windows) the pictures of the
-- appearance: in the dark one copies of those of kIconsForLight that can be
-- seen there, in the light one the pictures themselves again. A button with
-- any other picture is left alone. The window is remembered, and follows
-- when the desktop switches between light and dark while it is open
-- (oxtIDEIconsAppearanceChanged). pDark, true or false, answers for that
-- appearance; empty is the desktop's.
command oxtIDEIconsForAppearance pObject, pDark
   local tButtons, tButton, tProperty, tIcon, tShown, i
   put empty into sIconWindows[oxtIDEStackOfObject(pObject)]
   if word 1 of pObject is "button" then
      put pObject into tButtons
   else
      repeat with i = 1 to the number of buttons of pObject
         put the long id of button i of pObject & return after tButtons
      end repeat
   end if
   repeat for each line tButton in tButtons
      repeat for each item tProperty in "icon,hiliteIcon,disabledIcon"
         put the tProperty of tButton into tShown
         put oxtIDEIconForAppearance(tShown, pDark) into tIcon
         if tIcon is not tShown then set the tProperty of tButton to tIcon
      end repeat
   end repeat
end oxtIDEIconsForAppearance

-- OXT-Beyond: the id of the picture pIcon (its id, or its copy's) for the
-- appearance: for a button's icon, or for the picture in a line of a field
function oxtIDEIconForAppearance pIcon, pDark
   local tIcon
   put pIcon into tIcon
   if tIcon > kDarkIconOffset then subtract kDarkIconOffset from tIcon
   if tIcon is not among the items of kIconsForLight then return pIcon
   if pDark is empty then put oxtIDEAppearanceIsDark() into pDark
   if pDark then return ideDarkIcon(tIcon)
   return tIcon
end oxtIDEIconForAppearance

-- OXT-Beyond: the desktop switched between light and dark: the windows that
-- oxtIDEIconsForAppearance has seen, and that are still there, get the
-- pictures of the new appearance (sent by systemAppearanceChanged of
-- revIDEMessageHandlerLibrary)
command oxtIDEIconsAppearanceChanged pDark
   local tWindow, i
   repeat for each line tWindow in the keys of sIconWindows
      if there is a tWindow then
         repeat with i = 1 to the number of cards of tWindow
            oxtIDEIconsForAppearance the long id of card i of tWindow, pDark
         end repeat
      else
         delete variable sIconWindows[tWindow]
      end if
   end repeat
   if "revRulersH" is among the lines of the openStacks then oxtIDEColorRulers pDark
end oxtIDEIconsAppearanceChanged

-- OXT-Beyond: the rulers beside a stack (View > Rulers) in the colors of
-- the appearance: the pictures of their scales, the little that shows
-- behind them, and the lines that mark the selected object and the end of
-- the stack; the red one, the pointer's place, is seen on both. pDark, true
-- or false, answers for that appearance; empty is the desktop's.
command oxtIDEColorRulers pDark
   local tRuler, tPaper, tMarks, tEnd, tMark
   if pDark is empty then put oxtIDEAppearanceIsDark() into pDark
   if pDark then
      put "40,40,40" into tPaper
      put "130,170,255" into tMarks
      put "200,200,200" into tEnd
   else
      put "white" into tPaper
      put "blue" into tMarks
   end if
   repeat for each item tRuler in "revRulersH,revRulersV"
      oxtIDEIconsForAppearance the long id of card 1 of stack tRuler, pDark
   end repeat
   set the backgroundColor of stack "revRulersV" to tPaper
   set the foregroundColor of graphic id 1008 of card 1 of stack "revRulersH" to tPaper
   repeat for each item tMark in "left marker,right marker"
      set the foregroundColor of graphic tMark of card 1 of stack "revRulersH" to tMarks
   end repeat
   repeat for each item tMark in "top marker,bottom marker"
      set the foregroundColor of graphic tMark of card 1 of stack "revRulersV" to tMarks
   end repeat
   set the foregroundColor of graphic "end marker" of card 1 of stack "revRulersH" to tEnd
end oxtIDEColorRulers

-- The id of the copy of the icon pIcon for a dark window, or pIcon when
-- there is no such picture. The copy is an image of this library, which is
-- never saved, made when it is first asked for: black becomes nearly white
-- and white a dark grey (40,40,40). What has a colour stays (a Mac window's three
-- buttons), and so does what is dark in the picture of a Linux window, its
-- title bar. Of a picture that is drawn on white (kIconsOnWhite) only the
-- white around it goes. The toolbar's blue arrows (kIconsBlue) become a
-- lighter blue, and what they are when they cannot be pressed
-- (kIconsDisabled), a lighter blue already, is seen through by half. A
-- picture in colours with black lines around them (kIconsInColour) keeps
-- both: only what is black beside it becomes light.
private function ideDarkIcon pIcon
   local tIcon, tStack, tCopy, tData, tPixel, tNew, tMade
   local tAlphas, tRed, tGreen, tBlue, tGrey, tColour, tFaint, tLocked, i
   if there is an image id (kDarkIconOffset + pIcon) of me then
      return kDarkIconOffset + pIcon
   end if
   repeat for each item tStack in kIconStacks
      if there is an image id pIcon of stack tStack then
         put the long id of image id pIcon of stack tStack into tIcon
         exit repeat
      end if
   end repeat
   if tIcon is empty then return pIcon
   put the imageData of tIcon into tData
   put the alphaData of tIcon into tAlphas
   -- (a pixel is four bytes: nothing, red, green and blue; most are like
   -- one before them, and what that became is kept. As text a byte can be a
   -- letter, and a capital is not the small one.)
   set the caseSensitive to true
   if pIcon is among the items of kIconsOnWhite then
      put tData into tMade
      ideClearAround tMade, tAlphas, the width of tIcon
      put empty into tData
   else if pIcon is among the items of kIconsDisabled then
      repeat for each byte tPixel in tAlphas
         put numToByte(byteToNum(tPixel) div 2) after tFaint
      end repeat
      put tFaint into tAlphas
      put tData into tMade
      put empty into tData
   else if pIcon is among the items of kIconsInColour then
      put tData into tMade
      ideLightenAside tMade, tAlphas, the width of tIcon
      put empty into tData
   end if
   repeat with i = 1 to the number of bytes of tData step 4
      put byte i to i + 3 of tData into tPixel
      if tNew[tPixel] is empty then
         put byteToNum(byte 2 of tPixel) into tRed
         put byteToNum(byte 3 of tPixel) into tGreen
         put byteToNum(byte 4 of tPixel) into tBlue
         put (tRed * 299 + tGreen * 587 + tBlue * 114) / 1000 into tGrey
         put max(tRed, tGreen, tBlue) - min(tRed, tGreen, tBlue) into tColour
         if tColour > 12 and pIcon is among the items of kIconsBlue then
            put numToByte(0) & numToByte(102 + round(tRed * 0.6)) & numToByte(102 + round(tGreen * 0.6)) & \
                  numToByte(102 + round(tBlue * 0.6)) into tNew[tPixel]
         else if tColour > 40 or (pIcon is 210118 and tGrey < 200) then
            put tPixel into tNew[tPixel]
         else
            put numToByte(40 + round((255 - tGrey) * 0.8)) into tGrey
            put numToByte(0) & tGrey & tGrey & tGrey into tNew[tPixel]
         end if
      end if
      put tNew[tPixel] after tMade
   end repeat
   -- (nobody is told of the new image)
   put the lockMessages into tLocked
   lock messages
   create invisible image in card 1 of me
   put it into tCopy
   set the rect of tCopy to the rect of tIcon
   set the imageData of tCopy to tMade
   set the alphaData of tCopy to tAlphas
   set the id of tCopy to kDarkIconOffset + pIcon
   set the lockMessages to tLocked
   return kDarkIconOffset + pIcon
end ideDarkIcon

-- Makes light what is black in a picture in colours, pWidth pixels wide, and
-- touches none of them. (xPixels is an imageData, pAlphas its alphaData.)
private command ideLightenAside @xPixels, pAlphas, pWidth
   local tKind, tTouches, tPixel, tNear, tRed, tGreen, tBlue, i
   repeat with i = 1 to the number of bytes of pAlphas
      if byteToNum(byte i of pAlphas) < 128 then next repeat
      put byteToNum(byte 4 * i - 2 of xPixels) into tRed
      put byteToNum(byte 4 * i - 1 of xPixels) into tGreen
      put byteToNum(byte 4 * i of xPixels) into tBlue
      if max(tRed, tGreen, tBlue) - min(tRed, tGreen, tBlue) > 40 then
         put "colour" into tKind[i]
      else if max(tRed, tGreen, tBlue) < 64 then
         put "black" into tKind[i]
      end if
   end repeat
   repeat for each key tPixel in tKind
      if tKind[tPixel] is not "black" then next repeat
      put false into tTouches
      repeat for each item tNear in "-1,0,1"
         repeat for each item i in "-1,0,1"
            if tKind[tPixel + tNear * pWidth + i] is "colour" then put true into tTouches
         end repeat
      end repeat
      if tTouches then next repeat
      put numToByte(0) & numToByte(210) & numToByte(210) & numToByte(210) into byte 4 * tPixel - 3 to 4 * tPixel of xPixels
   end repeat
end ideLightenAside

-- Takes away the white around a picture that is pWidth pixels wide, from
-- both ends of every row of pixels and from the foot of every column: what
-- is white becomes clear, and a pixel between the white and the picture has
-- the picture's colour, as strong as it was dark. On white it looks as it
-- did. A faint speck in the white, as a picture cut out of a screenshot has
-- in its corners, is not where the picture starts, and goes too. (xPixels
-- is an imageData, xAlphas its alphaData.)
private command ideClearAround @xPixels, @xAlphas, pWidth
   local tDepth, tLines, tLine, tAt, tStep, tPassed, tPixel, tHeight, tMost, i
   put (the number of bytes of xAlphas) / pWidth into tHeight
   repeat with i = 1 to the number of bytes of xAlphas
      put 255 - min(byteToNum(byte 4 * i - 2 of xPixels), byteToNum(byte 4 * i - 1 of xPixels), \
            byteToNum(byte 4 * i of xPixels)) into tDepth[i]
   end repeat
   -- where each line starts, the way to the next pixel, and how many
   repeat with i = 1 to tHeight
      put (i - 1) * pWidth + 1, 1, pWidth & return & i * pWidth, -1, pWidth & return after tLines
   end repeat
   repeat with i = 1 to pWidth
      put (tHeight - 1) * pWidth + i, 0 - pWidth, tHeight & return after tLines
   end repeat
   repeat for each line tLine in tLines
      put item 1 of tLine into tAt
      put item 2 of tLine into tStep
      put empty into tPassed
      repeat item 3 of tLine - 1 times
         if tDepth[tAt] > 24 and tDepth[tAt + tStep] <= tDepth[tAt] then exit repeat
         put tAt & comma before tPassed
         add tStep to tAt
      end repeat
      -- from the picture outwards: nothing comes after the white
      put 255 into tMost
      repeat for each item tPixel in tPassed
         put 0 into i
         if tDepth[tAt] > 0 then put min(tMost, round(255 * tDepth[tPixel] / tDepth[tAt])) into i
         put i into tMost
         if i >= byteToNum(byte tPixel of xAlphas) then next repeat
         put numToByte(i) into byte tPixel of xAlphas
         put byte 4 * tAt - 3 to 4 * tAt of xPixels into byte 4 * tPixel - 3 to 4 * tPixel of xPixels
      end repeat
   end repeat
end ideClearAround

function oxtIDETextSize
   return 12
end oxtIDETextSize

function oxtIDECardOfObject pLongID
   local tOffset
   repeat for each word tWord in pLongID
      if tWord is "card" then
         add 1 to tOffset
         exit repeat
      else
         add 1 to tOffset
      end if
   end repeat
   return word tOffset to -1 of pLongID
end oxtIDECardOfObject

/**
The parent stack of an object

pLongID: The long id of an object
Returns: the long id of the parent stack of <pLongID>

Description:
Returns the long id of the (immediate) parent stack of the object with long id <pLongID>.
To retrieve the mainstack of an object, use the <ideMainStackOfObject> function.

References: ideMainStackOfObject (function)
**/
function ideStackOfObject pLongID
   local tOffset
   put wordOffset("stack",pLongID) into tOffset
   return word tOffset to -1 of pLongID
end ideStackOfObject

/**
The mainstack containing an object

pLongID: The long id of an object
Returns: the long id of the mainstack containing <pLongID>

Description:
Returns the long id of the mainstack of the object with long id <pLongID>.
To retrieve the immediate parent stack of an object which may be a substack, 
use the <ideStackOfObject> function.

References: ideStackOfObject (function)
**/
function ideMainStackOfObject pLongID
   local tStack
   put ideStackOfObject(pLongID) into tStack
   if word 4 of tStack is "stack" then
      put ideMainStackOfObject(word 4 to -1 of tStack) into tStack
   end if
   return tStack
end ideMainStackOfObject

function oxtIDEStackOfObject pLongID
   return ideStackOfObject(pLongID)
end oxtIDEStackOfObject

on oxtIDEMoveControl pControl, pNewCard, pLayerNumber
   local tNewControl
   lock messages
   copy pControl to pNewCard
   put the long id of it into tNewControl
   
   delete pControl
   
   try
      oxtIDESetPropertyOfObject tNewControl, "layer", pLayerNumber
   catch pError
   end try
   unlock messages
   return tNewControl
end oxtIDEMoveControl

command oxtIDEUpdatePBPreferences
   ## Map pre LC8 preferences to LC8 preferences
   if oxtIDEGetPreference("pb_indicator") is empty then
      oxtIDESetPreference "pb_indicator","icon"
   end if
   
   if oxtIDEGetPreference("pb_sections") is empty then
      oxtIDESetPreference "pb_sections","Stacks"
   end if
   
   local tOldSortType,tOldSortOrder
   put oxtIDEGetPreference("ideProjectBrowser_sort") into tOldSortType
   put oxtIDEGetPreference("ideProjectBrowser_sortOrder") into tOldSortOrder
   if tOldSortOrder is empty then put "bottom to top" into tOldSortOrder
   
   local tSortOrder
   if tOldSortOrder is "bottom to top" then
      put "Ascending" into tSortOrder
   else
      put "Descending" into tSortOrder
   end if
   
   local tSortType
   if tOldSortType is empty then
      put "Name" into tSortType
   else
      put tOldSortType into tSortType
   end if
   
   if oxtIDEGetPreference("pb_stackSort") is empty then
      ## We can assume none of the new Project Browser prefs are set      
      oxtIDESetPBSortPreferences "pb_stackSort", tSortType, tSortOrder
   end if
   
   -- Layer should be default for cards and controls
   if tOldSortType is empty then
      put "Layer" into tSortType
   end if
   
   if oxtIDEGetPreference("pb_cardSort") is empty then
      ## We can assume none of the new Project Browser prefs are set      
      oxtIDESetPBSortPreferences "pb_cardSort", tSortType, tSortOrder
   end if
   
   if oxtIDEGetPreference("pb_controlSort") is empty then
      ## We can assume none of the new Project Browser prefs are set      
      oxtIDESetPBSortPreferences "pb_controlSort", tSortType, tSortOrder
   end if
   
   if oxtIDEGetPreference("pb_textSize") is empty then
      oxtIDESetPreference "pb_textSize", "default"
   end if
end oxtIDEUpdatePBPreferences

command oxtIDEGetPBSortPreferences pPref, @rSortType, @rSortOrder
   local tPreference
   put oxtIDEGetPreference(pPref) into tPreference
   if tPreference is empty then
      oxtIDEUpdatePBPreferences
      put oxtIDEGetPreference(pPref) into tPreference
   end if
   
   put word 1 of tPreference into rSortType
   put word -1 of tPreference into rSortOrder
end oxtIDEGetPBSortPreferences

command oxtIDESetPBSortPreferences pPref, pSortType, pSortOrder
   oxtIDESetPreference pPref, pSortType && "-" && pSortOrder
end oxtIDESetPBSortPreferences

function oxtIDEStackProperties pStackID, pLevel
   if not exists(pStackID) then return __revIDEError("You must specify an object to read from." &&  quote & pStackID & quote && "is not an object")
   
   local tStackArray
   
   dispatch function "__readPropertiesOfControl" to pStackID with sStackPropertiesToRead, tStackArray
   --put the result into tStackArray
   if word 3 of pStackID is "of" then
      put "substack" into tStackArray["type"]
   else
      put "stack" into tStackArray["type"]
   end if
   put "container" into tStackArray["style"]
   put pLevel into tStackArray["level"]
   put the number of lines in the cardIDs of pStackID into tStackArray["childCount"]
   if tStackArray["childCount"] is 0 then put 1 into tStackArray["childCount"]
   return tStackArray
end oxtIDEStackProperties

function oxtIDECardPropertiesOfStack pStackID, pLevel
   local tCardID, tCardArray, tIndex,tCardIDs
   local tSubStackIDs, tSubstack, tSortedChildControlListIndexA
   local tSortType, tSortOrder
   
   oxtIDEGetPBSortPreferences "pb_cardSort", tSortType, tSortOrder
   
   put the cardIDs of stack pStackID into tCardIDs
   
   put  __createSortedControlsArray (pStackID, tCardIDs, tSortType, tSortOrder) into tSortedChildControlListIndexA
   
   repeat with x = 1 to the number of elements of tSortedChildControlListIndexA
      put tSortedChildControlListIndexA[x]["controlID"] into tCardID
      add 1 to tIndex
      dispatch function "__readPropertiesOfControl" to card id tCardID of pStackID with sCardPropertiesToRead, tCardArray[tIndex]
      put "card" into tCardArray[tIndex]["type"]
      put "container" into tCardArray[tIndex]["style"]
      put pLevel+1 into tCardArray[tIndex]["level"]
      put the number of lines in the childControlIDs of card id tCardID of pStackID into tCardArray[tIndex]["childCount"]
   end repeat
   
   ## Substacks
   local tSubStacks, tSubstacksList, tStackName
   
   ## Sort the substacks as per preferences
   oxtIDEGetPBSortPreferences "pb_stackSort", tSortType, tSortOrder
   
   set the itemDel to tab
   put the substacks of stack pStackID into tSubStacks
   repeat with x = 1 to the number of lines in tSubStacks
      put x & tab & line x of tSubStacks & return after tSubStacksList
   end repeat
   delete the last character of tSubStacks
   
   if tSortType is "name" then
      if tSortOrder is "ascending" then
         sort lines of tSubStacksList ascending by item 2 of each
      else
         sort lines of tSubStacksList descending by item 2 of each
      end if
   else
      if tSortOrder is "ascending" then
         sort lines of tSubStacksList ascending numeric by item 1 of each
      else
         sort lines of tSubStacksList descending numeric by item 1 of each
      end if
   end if
   
   repeat for each line tSubStack in tSubStacksList
      add 1 to tIndex
      put item 2 of tSubStack into tStackName
      
      dispatch function "__readPropertiesOfControl" to stack tStackName of pStackID with sStackPropertiesToRead, tCardArray[tIndex]
      put "substack" into  tCardArray[tIndex]["type"]
      put "container" into  tCardArray[tIndex]["style"]
      put pLevel+1 into  tCardArray[tIndex]["level"]
      put the number of lines in the cardIDs of stack tStackName of pStackID into  tCardArray[tIndex]["childCount"]
      if  tCardArray[tIndex]["childCount"] is 0 then put 1 into  tCardArray[tIndex]["childCount"]
   end repeat
   
   return tCardArray
end oxtIDECardPropertiesOfStack

function __createSortedControlsArray pParentObject, pChildControls, pSortType, pSortOrder
   local tChildCount, tChildControlListA, tChildControlListIndexA, tNextIndex, tSortedChildControlListIndexA
   -- create the array
   put 1 into tChildCount
   
   if pParentObject begins with "stack" then
      repeat with x = 1 to the number of cards of stack pParentObject
         put x into tChildControlListA["layer"]
         put the short name of card x of stack pParentObject into tChildControlListA["short name"]
         put the id of card x of stack pParentObject into tChildControlListA["controlID"]
         put tChildControlListA into tChildControlListIndexA[tChildCount]
         add 1 to tChildCount
      end repeat
   else -- parent is a card or a group
      repeat for each line tControlID in pChildControls
         put the layer of control id tControlID of pParentObject into tChildControlListA["layer"]
         put the short name of control id tControlID of pParentObject into tChildControlListA["short name"]
         put tControlID into tChildControlListA["controlID"]
         put tChildControlListA into tChildControlListIndexA[tChildCount]
         add 1 to tChildCount
      end repeat
   end if
   
   -- sort the array
   get the keys of tChildControlListIndexA
   if pSortType is "name" then
      if pSortOrder is "ascending" then
         sort lines of it ascending by tChildControlListIndexA[each]["short name"]
      else
         sort lines of it descending by tChildControlListIndexA[each]["short name"]
      end if
   else --tSortType is "layer"
      if pSortOrder is "ascending" then
         sort lines of it ascending numeric by tChildControlListIndexA[each]["layer"]
      else
         sort lines of it descending numeric by tChildControlListIndexA[each]["layer"]
      end if
   end if
   split it by return
   put 1 into tNextIndex
   repeat for each element tIndex in it
      put tChildControlListIndexA[tIndex] into tSortedChildControlListIndexA[tNextIndex]
      add 1 to tNextIndex
   end repeat
   
   return tSortedChildControlListIndexA
end __createSortedControlsArray

function oxtIDEControlPropertiesOfCard pCardID, pLevel
   local tChildControls, tControlArray, tIndex, tFullArray
   local tSortedChildControlListIndexA, tControlID
   local tSortType,tSortOrder
   
   ## Sort controls as per preferences
   oxtIDEGetPBSortPreferences "pb_controlSort", tSortType, tSortOrder
   
   -- If controls are sorted by name, present them as a flat list
   if tSortType is name then
      put the controlIDs of pCardID into tChildControls
   else
      put the childcontrolIDs of pCardID into tChildControls
   end if
   
   put  __createSortedControlsArray (pCardID, tChildControls, tSortType, tSortOrder) into tSortedChildControlListIndexA
   
   repeat with x = 1 to the number of elements of tSortedChildControlListIndexA
      put tSortedChildControlListIndexA[x]["controlID"] into tControlID
      
      add 1 to tIndex
      put empty into tControlArray
      dispatch function "__readPropertiesOfControl" to control id tControlID of pCardID with sControlPropertiesToRead, tControlArray
      
      put tControlArray["type"] && "id" && tControlID && "of" && pCardID into tControlArray["long id"]
      
      if tControlArray["type"] is "group" then
         if tControlArray["custom control"] is true then
            put "control" into tControlArray["style"]
            put "Custom control" into tControlArray["type"]
         else
            if tSortType is "name" then
               put 0 into tControlArray["childCount"]
               put "control" into tControlArray["style"]
            else
               put "group" into tControlArray["style"]
               put the number of controls of control id tControlID of pCardID into tControlArray["childCount"]
            end if
         end if
      else
         put "control" into tControlArray["style"]
      end if
      
      put pLevel+1 into tControlArray["level"]
      put tControlArray into tFullArray[tIndex]
   end repeat
   return tFullArray
end oxtIDEControlPropertiesOfCard

function oxtIDEControlPropertiesOfGroup pGroupID, pLevel
   local tControlArray, tIndex, tControlID
   local tChildControls, tSortedChildControlListIndexA
   local tSortType,tSortOrder
  
  ## Sort controls as per preferences
   oxtIDEGetPBSortPreferences "pb_controlSort", tSortType, tSortOrder
   
   put  the childcontrolIDs of pGroupID into tChildControls
   
   put  __createSortedControlsArray (pGroupID, tChildControls, tSortType, tSortOrder) into tSortedChildControlListIndexA
  
   repeat with x = 1 to the number of elements of tSortedChildControlListIndexA
      put tSortedChildControlListIndexA[x]["controlID"] into tControlID
      add 1 to tIndex
      dispatch function "__readPropertiesOfControl" to control id tControlID of pGroupID with sControlPropertiesToRead, tControlArray[tIndex]
      
      if tControlArray[tIndex]["type"] is "group" then
         put "group" into tControlArray[tIndex]["style"]
         put the number of controls of control id tControlID of pGroupID into tControlArray[tIndex]["childCount"]
      else
         put "control" into tControlArray[tIndex]["style"]
      end if
      
      put tControlArray[tIndex]["type"] && "id" && tControlID && "of" && pGroupID into tControlArray[tIndex]["long id"]
      
      put pLevel+1 into tControlArray[tIndex]["level"]
   end repeat
   return tControlArray
end oxtIDEControlPropertiesOfGroup

function oxtIDEControlProperties pControl, pLevel
   local tData
   dispatch function "__readPropertiesOfControl" to pControl with sControlPropertiesToRead, tData
   put pLevel into tData["level"]
   put "control" into tData["style"]
   return tData
end oxtIDEControlProperties

function oxtIDEGroupProperties pControl, pLevel
   local tData
   dispatch function "__readPropertiesOfControl" to pControl with sControlPropertiesToRead, tData
   put pLevel into tData["level"]
   put "group" into tData["style"]
   return tData
end oxtIDEGroupProperties

function oxtIDECardProperties pCard, pLevel
   local tData
   dispatch function "__readPropertiesOfControl" to pCard with sCardPropertiesToRead, tData

   put pLevel into tData["level"]
   put "container" into tData["style"]
   put "card" into tData["type"]
   return tData
end oxtIDECardProperties

function oxtIDEStackAudioClips pStack
   local tAudioClipCount, tAudioClipArray, tScriptLines, tBehavior, tBehaviorScriptLines

   -- MM-2013-09-16: [[ Bug 11280 ]] as a result of the fix for bug 11068, the engine is more strict in the way it processes references.
   -- Removed unecessary "stack" keywords.
   put the num of Audioclips in pStack into tAudioClipCount
   repeat with tClip = 1 to tAudioClipCount
      put "audioclip" into tAudioClipArray[tClip]["type"]
      put the short name of Audioclip tClip of pStack into tAudioClipArray[tClip]["name"]
      put the long id of Audioclip tClip of pStack into tAudioClipArray[tClip]["long id"]
      put 3 into tAudioClipArray[tClip]["level"]

      // Script
      try
         put the number of lines in  the script of Audioclip tClip of pStack into tScriptLines
      catch tError
         put "pwd" into tScriptLines
      end try
      put tScriptLines into tAudioClipArray[tClip]["scriptlines"]
      put the scriptStatus of Audioclip tClip of pStack into tAudioClipArray[tClip]["scriptstatus"] 

      // Behavior
      if the behavior of Audioclip tClip of pStack is not empty then
         if there is a (the behavior of Audioclip tClip of pStack) then
            try
               put the behavior of Audioclip tClip of pStack into tBehavior
            catch pError
               put "pwd" into tBehavior
            end try

            if tBehavior is not "pwd" then
               put the number of lines in the script of tBehavior into tBehaviorScriptLines
            else
               put "pwd" into tBehaviorScriptLines
            end if
         end if
         put tBehavior into tAudioClipArray[tClip]["behavior"]
         put tBehaviorScriptLines into tAudioClipArray[tClip]["behavior scriptlines"]
      else
         put empty into tAudioClipArray[tClip]["behavior scriptlines"]
      end if
   end repeat
   return tAudioClipArray
end oxtIDEStackAudioClips

function oxtIDEStackVideoClips pStack
   local tVideoClipCount, tVideoClipArray, tScriptLines, tBehavior, tBehaviorScriptLines, tAudioClipArray
   
   -- MM-2013-09-16: [[ Bug 11280 ]] as a result of the fix for bug 11068, the engine is more strict in the way it processes references.
   -- Removed unecessary "stack" keywords.
   put the num of videoclips in pStack into tVideoClipCount
   repeat with tClip = 1 to tVideoClipCount
      put "videoclip" into tVideoClipArray[tClip]["type"]
      put the short name of videoclip tClip of pStack into tVideoClipArray[tClip]["name"]
      put the number of lines in  the script of videoclip tClip of pStack into tVideoClipArray[tClip]["scriptlines"]
      put the scriptStatus of videoclip tClip of pStack into tVideoClipArray[tClip]["scriptstatus"]
      put the long id of videoclip tClip of pStack into tVideoClipArray[tClip]["long id"]
      put 3 into tVideoClipArray[tClip]["level"]
      
      // Script
      try
         put the number of lines in  the script of videoclip tClip of pStack into tScriptLines
      catch tError
         put "pwd" into tScriptLines
      end try
      put tScriptLines into tVideoClipArray[tClip]["scriptlines"]

      // Behavior
      if the behavior of videoclip tClip of pStack is not empty then
         if there is a (the behavior of videoclip tClip of pStack) then
            try
               put the behavior of videoclip tClip of pStack into tBehavior
            catch pError
               put "pwd" into tBehavior
            end try

            if tBehavior is not "pwd" then
               put the number of lines in the script of tBehavior into tBehaviorScriptLines
            else
               put "pwd" into tBehaviorScriptLines
            end if
         end if
         put tBehavior into tVideoClipArray[tClip]["behavior"]
         put tBehaviorScriptLines into tVideoClipArray[tClip]["behavior scriptlines"]
      else
         put empty into tVideoClipArray[tClip]["behavior scriptlines"]
      end if
   end repeat
   return tVideoClipArray
end oxtIDEStackVideoClips

function oxtIDERelativeStackPath pStack, pPath
   local tMainStackPath
   set the itemDel to "/"
   put item 1 to -2 of the effective filename of pStack & "/" into tMainStackPath
   local tCharCount
   put the number of chars of tMainStackPath into tCharCount
   if char 1 to tCharCount of pPath is tMainStackPath then
      delete char 1 to tCharCount of pPath
   end if
   return pPath
end oxtIDERelativeStackPath

/*
Returns A return sepearetd list of the long ids of the selected objects
*/
function oxtIDESelectedObjects
   local tSelobj
   put the selobj into tSelobj
   switch
      case the cREVLinked of this stack is not empty
         return the cREVLinked of this stack
         break
      case tSelobj is empty
         if the mode of the topStack is 1
         then return the long name of the topStack
         else return empty
         break
      default
         return tSelobj
         break
   end switch
end oxtIDESelectedObjects

#############
# Actions
#############
local sDownloadData, sDownloadStatus, sDownloadQueue
on oxtIDEDownloadFile pURL, pTargetDirectory, pCallbackTarget, pProgressMessageName, pCompleteMessageName
   if char 1 to 3 of pURL is not among the items of "htt,ftp" then return __revIDEError("Cannot download file" && quote & pURL & quote & ". It is not a valid URL.")
   if there is not a folder pTargetDirectory then return __revIDEError("Cannot download file. Target directory" && quote & pTargetDirectory & quote && "does not exist")
   if pURL is among the lines of sDownloadQueue then return "File already in download queue"

   # Store data in download queue
   set the itemdel to "/"
   put pTargetDirectory & slash & the last item of pURL into sDownloadData[pURL]["file"]
   put pCallbackTarget into sDownloadData[pURL]["callback_target"]
   put pProgressMessageName into sDownloadData[pURL]["callback_progress_message"]
   put pCompleteMessageName into sDownloadData[pURL]["callback_complete_message"]

   if sDownloadQueue is empty then
      put pURL into sDownloadQueue
   else
      put return & pURL after sDownloadQueue
   end if

   send "__downloadNextFile" to me in 0 milliseconds
end oxtIDEDownloadFile

on __downloadNextFile
   if sDownloadQueue is empty then exit __downloadNextFile

   # First update the data based on status of current download if any
   local tFirstURL
   put line 1 of sDownloadQueue into tFirstURL
   put URLStatus(tFirstURL)
   switch item 1 of URLStatus(tFirstURL)
      case "queued"
      case "contacted"
      case "requested"
      case "loading"
      case "uploading"
         # First URL download in progress
         exit __downloadNextFile
         break
      case "downloaded"
      case "uploaded"
      case "cached"
         put URL tFirstURL into URL ("binfile:" & sDownloadData[tFirstURL]["file"])
         put the result
         # First URL download complete
         if exists(sDownloadData[tFirstURL]["callback_target"]) and sDownloadData[tFirstURL]["callback_complete_message"] is not empty then
            dispatch sDownloadData[tFirstURL]["callback_complete_message"] to sDownloadData[tFirstURL]["callback_target"] with tFirstURL
         end if
         __downloadRemove tFirstURL
         break
      case "error"
      case "timeout"
         # First URL download error
         add 1 to sDownloadData[tFirstURL]["error"]
         if sDownloadData[tFirstURL]["error"] > 2 then
            __downloadRemove tFirstURL
         end if
         break
   end switch

   # First item might have been removed so check is not empty and fetch the first URL to act on
   if sDownloadQueue is empty then exit __downloadNextFile
   put line 1 of sDownloadQueue into tFirstURL

   //load url tFirstURL with message "oxtIDEDownloadProgressUpdate"
   libURLDownloadToFile tFirstURL, sDownloadData[tFirstURL]["file"], "oxtIDEDownloadFinished"
   libURLSetStatusCallback "oxtIDEDownloadProgressUpdate", the long ID of me
end __downloadNextFile

private on __downloadRemove pURL
   # Remove URL from queue and wipe data in sDownloadData
   repeat with x = 1 to the number of lines of sDownloadQueue
      if line x of sDownloadQueue is pURL then
         delete line x of sDownloadQueue
         delete variable sDownloadData[pURL]
      end if
   end repeat
end __downloadRemove

function oxtIDEQueuedDownloads
   return sDownloadQueue
end oxtIDEQueuedDownloads

on oxtIDEDownloadProgressUpdate pURL, pStatus
   # Send callback if requests
   if exists(sDownloadData[pURL]["callback_target"]) and sDownloadData[pURL]["callback_progress_message"] is not empty then
      dispatch sDownloadData[pURL]["callback_progress_message"] to sDownloadData[pURL]["callback_target"] with pURL, pStatus
   end if
end oxtIDEDownloadProgressUpdate

on oxtIDEDownloadFinished pURL
   __downloadNextFile  
end oxtIDEDownloadFinished

on oxtIDEActionCreateObject pObjectTypeID
   oxtIDECreateObject pObjectTypeID, the topStack, the loc of this card of the topStack
end oxtIDEActionCreateObject

private command __setPropertiesToDefaults pObjectID, pPropsInfoA
   # Set all the properties to their default
   if pPropsInfoA["style"]["default"] is not empty and pPropsInfoA["style"]["default"] is not "no_default" then
      oxtIDESetPropertyOfObject pObjectID, "style", pPropsInfoA["style"]["default"] 
   end if
   
   local tPropInfoA
   repeat for each key tProperty in pPropsInfoA
      put pPropsInfoA[tProperty] into tPropInfoA
      if "default" is not among the keys of tPropInfoA then next repeat
      if tPropInfoA["default"] is "no_default" then next repeat
      if tPropInfoA["read_only"] is true then next repeat
      __setPropertyOfObject pObjectID, tProperty, tPropInfoA["default"]
   end repeat
end __setPropertiesToDefaults

private command  __setSizeToPreference pObjectID, pObjectType  
   local tWidthPref, tHeightPref
   switch pObjectType 
      case "com.livecode.interface.classic.Button"
      case "com.livecode.interface.classic.DefaultButton"
      case "com.livecode.interface.classic.RectangleButton"
         put "cButtonWidth" into tWidthPref
         put "cButtonHeight" into tHeightPref
         break
      case "com.livecode.interface.classic.TabPanel"
         put "cTabButtonWidth" into tWidthPref
         put "cTabButtonHeight" into tHeightPref
         break
      case "com.livecode.interface.classic.TableField"
      case "com.livecode.interface.classic.ListField"
      case "com.livecode.interface.classic.TextArea"
         put "cFieldWidth" into tWidthPref
         put "cFieldHeight" into tHeightPref
         break
      case "com.livecode.interface.classic.Field"
      case "com.livecode.interface.classic.LabelField"
         put "cLabelFieldWidth" into tWidthPref
         put "cLabelFieldHeight" into tHeightPref
         break
      case "com.livecode.interface.classic.OptionMenu"
      case "com.livecode.interface.classic.PulldownMenu"
      case "com.livecode.interface.classic.ComboBox"
      case "com.livecode.interface.classic.PopupMenu"
         put "cMenuWidth" into tWidthPref
         put "cMenuHeight" into tHeightPref
         break
      case "com.livecode.interface.classic.RegularGraphic"
      case "com.livecode.interface.classic.OvalGraphic"
      case "com.livecode.interface.classic.RoundRectGraphic"
      case "com.livecode.interface.classic.RectangleGraphic"
         put "cREVGraphicWidth" into tWidthPref
         put "cREVGraphicHeight" into tHeightPref
         break
      case "com.livecode.interface.classic.Image"
         put "cREVImageWidth" into tWidthPref
         put "cREVImageHeight" into tHeightPref
         break
      case "com.livecode.interface.classic.Player"
         put "cREVPlayerWidth" into tWidthPref
         put "cREVPlayerHeight" into tHeightPref
         break
      case "com.livecode.interface.classic.Progressbar"
         if the platform is "MacOS" then         
            put "cScrollbarWidth" into tWidthPref
            put "cMacOSProgressScrollbarHeight" into tHeightPref
         else
            put "cScrollbarWidth" into tWidthPref
            put "cScrollbarHeight" into tHeightPref
         end if
         break
      case "com.livecode.interface.classic.Slider"
         put "cScrollbarWidth" into tWidthPref
         put "cScrollbarHeight" into tHeightPref
         break
      case "com.livecode.interface.classic.Scrollbar"
         if the platform is "MacOS" then
            put "cScrollbarWidth" into tWidthPref
            put "cMacOSScrollbarHeight" into tHeightPref
         else
            put "cScrollbarWidth" into tWidthPref
            put "cScrollbarHeight" into tHeightPref
         end if
         break
      default
         ## For any other controls the defaults are used
         break
   end switch
   
   local tHeight, tWidth
   if tWidthPref is not empty then
      put oxtIDEGetPreference(tWidthPref) into tWidth
   end if
   if tHeightPref is not empty then
      put oxtIDEGetPreference(tHeightPref) into tHeight
   end if
   
   if tWidth is a number then
      set the width of pObjectID to tWidth
   end if
   if tHeight is a number then
      set the height of pObjectID to tHeight
   end if
end __setSizeToPreference

private function __objectTypeIsControl pObjectTypeID
   switch pObjectTypeID
      case "com.livecode.interface.classic.Stack"
      case "com.livecode.interface.classic.Substack"
      case "com.livecode.interface.classic.Card"
         return false
      default
         return true
   end switch
end __objectTypeIsControl

on oxtIDECreateObject pObjectTypeID, pTarget, pLoc
   if not __objectTypeIsControl(pObjectTypeID) then
      return __revIDEError("Object must be a control")
   end if
   
   if not exists(pTarget) then return __revIDEError("Cannot create object. Target does not exist: " && pTarget)
   -- if not pObjectTypeID begins with "com.livecode" then return __revIDEError("No such object type ID: " && pTarget) -- commented out to allow 3rd party widgets (tperry 20-1-2024)
   
   if sClassicObjectProperties is empty then __objectPropertiesRead
   # Set the default stack to the target we're creating the object on
   set the defaultstack to oxtIDEStackOfObject(pTarget)
   
   if pLoc is empty then
      put the loc of this card of the defaultStack into pLoc
   end if
   
   # Create the object
   lock screen
   lock messages
   
   local tPropInfoA, tObjPropsA
   # Get the engine control type
   if pObjectTypeID begins with "com.livecode.interface.classic" then
      local tCreatedControlID
      # Create data grid
      if pObjectTypeID begins with "com.livecode.interface.classic.DataGrid" then
         -- data grid library expects a rect rather than a loc
         local tCreateRect
         put round(the cTabButtonWidth of stack "revPreferences" / 2), round(the cTabButtonHeight of stack "revPreferences" / 2) into tCreateRect
         put item 1 of tCreateRect + the cTabButtonWidth of stack "revPreferences" into item 3 of tCreateRect
         put item 2 of tCreateRect + the cTabButtonHeight of stack "revPreferences" into item 4 of tCreateRect
         
         local lDataGrid
         put true into lDataGrid -- select data grid at end not single control
         
         unlock messages
         # tObjectId is passed by reference and will have the data grid group id placed into it
         addDataGridToStack the short name of this stack, tCreateRect, empty, empty, tCreatedControlID
         local tCount
         put 0 into tCount
         repeat with i = 1 to the number of groups
            if the dgProps["control type"] of group i is "Data Grid" then
               add 1 to tCount
            end if
         end repeat
         set the name of tCreatedControlID to (the short name of tCreatedControlID && tCount)
         lock messages
      else
         local tObjectType
         put sClassicObjectProperties[pObjectTypeID]["type"] into tObjectType
         
         if tObjectType is empty then return __revIDEError("Invalid classic control type ID: " && pTarget)
         
         # A classic control
         do "create" && tObjectType
         put the long ID of the last control into tCreatedControlID
      end if
      
      put sClassicObjectProperties[pObjectTypeID]["properties"] into tObjPropsA
   else
      # Not a classic control
      try
         if pObjectTypeID is "com.livecode.widget.native.map" and the platform is "MacOS" and (oxtIDEPlatformVersion() begins with "10.9" or oxtIDEPlatformVersion() begins with "10.10") then
            local tMessage
            put "The Mac MapKit API is supported from OS X 10.9 onwards, but Apple restricts use of the API on 10.9 and 10.10 to apps which are distributed from the Mac AppStore with an appropriate entitlement. " & \
                  "Due to this, general use of the Map widget only supports OS X 10.11 onwards. " & CR & CR & \  
                  "However, you can still create a standalone with the Map widget on OSX 10.9 or 10.10 (of course you will see an empty grid rather than the actual map), " & \
                  " BUT this standalone will run as expected on OSX 10.11 and above." into tMessage
            
            answer warning oxtIDELocalise(tMessage) with "Cancel" and "Continue"
            if it is "Cancel" then exit oxtIDECreateObject
         end if
         
         create widget as pObjectTypeID
         put the long id of the last control into tCreatedControlID
         
         put oxtIDEExtensionProperties(pObjectTypeID, false) into tObjPropsA
         union tObjPropsA with sClassicObjectProperties["com.livecode.interface.classic.widget"]["properties"]
         
         local tSize
         put oxtIDEExtensionProperty(pObjectTypeID, "preferredsize") into tSize
         if tSize is not empty then
            put item 1 of tSize into tObjPropsA["width"]["default"]
            put item 2 of tSize into tObjPropsA["height"]["default"]
         end if
      catch tError
         return false
      end try
   end if
   
   __setPropertiesToDefaults tCreatedControlID, tObjPropsA
   
   ## Set the size of the object to the size set in the Preferences
   __setSizeToPreference tCreatedControlID, pObjectTypeID
   
   set the loc of tCreatedControlID to pLoc
   
   unlock messages
   unlock screen
   
   ## Prevent passing of ideNewControl message for objects created on IDE stacks
   if oxtIDEObjectIsOnIDEStack(tCreatedControlID) is false then
      // AL-2015-04-08: [[ Bug 14822 ]] Ensure 'edited' status of stack is set
      oxtIDESetEdited the short name of this stack
      ideMessageSend "ideNewControl", tCreatedControlID
   end if
   
   return tCreatedControlID
end oxtIDECreateObject

on oxtIDECloneObject pLongID
   if not exists(pLongID) then return __revIDEError("Cannot create object. Target does not exist:" && pLongID)
   
   if oxtIDETypeOfObject(pLongID) is among the items of "card,stack" then
      clone pLongID
   else
      local tTarget, tLoc, tControlType
      local tCreatedControlID
      
      put the loc of pLongID into tLoc
      add 20 to item 1 of tLoc
      add 20 to item 2 of tLoc
            
      clone pLongID
      put it into tCreatedControlID
      set the loc of tCreatedControlID to tLoc
   end if
end oxtIDECloneObject

on oxtIDECloneObjectWithDefaults pLongID
   local tTarget, tLoc, tControlType

   put the loc of pLongID into tLoc
   add 20 to item 1 of tLoc
   add 20 to item 2 of tLoc

   put oxtIDECardOfObject(pLongID) into tTarget
   if not exists(tTarget) then return __revIDEError("Cannot create object. Target does not exist:" && tTarget)

   local tOriginalObjectType
   put ideObjectTypeFromObject(pLongID) into  tOriginalObjectType
   # Get the engine control type
   local tObjectType
   put sClassicObjectProperties[tOriginalObjectType]["type"] into tObjectType
   if tObjectType is empty then return __revIDEError("Cannot create object. The engine type of classic control" && pLongID && "could not be determined. Please check the object definition file and ensure that a type has been defined.")

   # Set the default stack to the target we're creating the object on
   set the defaultstack to the owner of tTarget

   # Create the object
   lock screen
   --lock messages

   local tCreatedControlID
   do "create" && tObjectType
   put the long ID of the last control into tCreatedControlID

   # Set all the properties to their default
   repeat for each key tProperty in sClassicObjectProperties[tOriginalObjectType]["properties"]
      if sClassicObjectProperties[tOriginalObjectType]["properties"][tProperty]["default"] is "no_default" then next repeat
      if sClassicObjectProperties[tOriginalObjectType]["properties"][tProperty]["read_only"] is true then next repeat
      oxtIDESetPropertyOfObject tCreatedControlID, tProperty, sClassicObjectProperties[tOriginalObjectType]["properties"][tProperty]["default"]
   end repeat
   set the loc of tCreatedControlID to tLoc

   --unlock messages
   unlock screen
end oxtIDECloneObjectWithDefaults

on oxtIDEDeleteObjects pObjectIDs
   lock screen
   local tGroupID
   repeat for each line tControlID in pObjectIDs
      delete tControlID
   end repeat
   unlock screen
end oxtIDEDeleteObjects

on oxtIDEActionGroupObjects
   local tSelobj
   put the selobj into tSelobj
   
   if tSelobj is empty then
      exit oxtIDEActionGroupObjects
   end if
   
   oxtIDEGroupObjects tSelobj
   
   if the result is empty and exists(it) then
      select it
   else
      beep
   end if
end oxtIDEActionGroupObjects

/**

Name: oxtIDEGroupObjects

Type: command

Syntax: oxtIDEGroupObjects <objectList>

Summary: Group a list of objects in their layer order

Description:
Group a list of objects in the order they are layered in

Parameters:
objectList (string): A return delimited list of long object IDs

The result:
An error string

It:
The new group long ID or empty in the case the group could not be created

**/
on oxtIDEGroupObjects pObjectIDs
   filter lines of pObjectIDs without empty
   
   if pObjectIDs is empty then
      return "No objects" for error
   end if
   
   local tObject
   repeat for each line tObject in pObjectIDs
      if not exists(tObject) then
         return "Object does not exist" for error
      end if
   end repeat
   
   sort lines of pObjectIDs numeric by the layer of each
   
   lock screen
   
   replace return with " and " in pObjectIDs
   
   local tError
   try
      do "group " & pObjectIDs
   catch tError
      return "Could not group objects" for error
   end try
   
   unlock screen
   
   return it for value
end oxtIDEGroupObjects

on oxtIDEActionUngroup
   oxtIDEUngroup the selobj
end oxtIDEActionUngroup

on oxtIDEActionUnlock
   -- tperry 07-05-2026 (fed up with having to unlock and remove drop shadows manually!)
   local allMyObjects
   local myObjectNow
   local tCount
   local myEffects
   local myEffectProc
   local myCmd
   -- what a pain it is having to declare all that junk!
   put the selectedObjects into allMyObjects
   put 1 into tCount
   repeat the number of lines in allMyObjects
      put line tCount of allMyObjects into myObjectNow
      set the lockLoc of myObjectNow to false
      -- fx
      put "dropShadow,innerShadow,outerGlow,innerGlow,colorOverlay" into myEffects
      repeat the number of items in myEffects
         try
            put item 1 of myEffects into myEffectProc
            delete item 1 of myEffects
            put "set the " & myEffectProc & " of " & myObjectNow & " to empty" into myCmd
            do myCmd
         catch e
         end try
      end repeat
      add 1 to tCount
   end repeat
end oxtIDEActionUnlock

on oxtIDEUngroup pGroup
   if word 1 of pGroup is not "group" then
      exit oxtIDEUngroup
   end if
   oxtIDESelectObjects pGroup
   ungroup
end oxtIDEUngroup


/*
Sets the tool.

pTool (enum): One of the following
pointer - Sets the tool to "pointer" mode causing the application to run as if a standalone
browse - Sets the tool to "browse" mode allowing you to select object
*/
on oxtIDESetTool pTool
   do "choose" && pTool
end oxtIDESetTool

/*
Sets the property of each object in the list to the value specified

pObjects (String): A list, one per line, of the long IDs of the target objects
pProperty (String): The name of the property to set
pValue (Any): The value to set the property to

Example: oxtIDESetPropertyOfObject the long ID of button 1, "label", "Go Next Card"
*/
on oxtIDESetPropertyOfObject pObjects, pProperty, pValue
   if pProperty is empty then return __revIDEError("You must specify a property name")

   lock screen
   repeat for each line tObject in pObjects
      if not exists(tObject) then return __revIDEError("Cannot set property '"&tObject&"' because object does not exist")

      try
         if pProperty contains "[" then
            ## An array property
            do ("set" && pProperty && "of" && tObject && "to" && pValue)
         else
            set pProperty of tObject to pValue
         end if
      catch tError
         if the number of elements of pValue > 0 then put oxtFormatArrayForDisplay(pValue) into pValue
         return __revIDEError(tError & return & "Property:" & pProperty & return & "Value:" & pValue & return & "Object:" & tObject)
      end try
   end repeat
   unlock screen
end oxtIDESetPropertyOfObject

command oxtIDEInspectObjects pObjects
   lock screen
   
     oxtIDEOpenPalette "inspector"
     ideMessageSend "ideInspectObjects", pObjects

   -- tperry 28-11-23 (added this behaviour for my Properties Inspector)
     if there is a window "Properties Inspector" then
       if there is a fld "tObj" of cd 1 of wd "Properties Inspector" then
         if exists (pObjects) then
           if not (the pendingmessages contains "tGetSelectedObj") then send tGetSelectedObj to stack "Properties Inspector"
           end if
       end if
     end if 
   
   unlock screen
end oxtIDEInspectObjects

function oxtIDEInspectorForObject pObjectId
   local tInspectorName
   dispatch function "inspectorForObject" to stack oxtIDEPaletteToStackName("inspector") with pObjectID
   put the result into tInspectorName
   if there is a stack tInspectorName then
      return the long id of stack tInspectorName
   end if
   return empty
end oxtIDEInspectorForObject

local sScriptEditingObjects
on oxtIDEStartEditingScript pObject
   put true into sScriptEditingObjects[the long id of pObject]
end oxtIDEStartEditingScript

on oxtIDEStopEditingScriptOfObjects pObjects
   repeat for each line tObject in pObjects
      delete variable sScriptEditingObjects[the long id of tObject]
   end repeat
end oxtIDEStopEditingScriptOfObjects

function oxtIDEScriptEditingObjects
   return the keys of sScriptEditingObjects
end oxtIDEScriptEditingObjects

on oxtIDEEditScriptOfObjects pObjectList
   repeat for each line tObject in pObjectList
      oxtIDEEditScriptOfObject tObject
   end repeat
end oxtIDEEditScriptOfObjects

on oxtIDEEditScriptOfObject pObject
   local tFilename, tFolderpath, tAbsFilename, tRetrieveScript, tOXTLibStack
   # Don't try and edit the script of non-existent objects 
   if not exists(pObject) then
      exit oxtIDEEditScriptOfObject
   end if
   
   if the cExternalScriptEditor of stack "revPreferences" is true then
      -- prepare our script editor for external script editing
      put pObject into tFilename
      replace " " with "_" in tFilename
      replace QUOTE with "" in tFilename
      replace slash with return in tFilename
      if line 1 of tFilename is "stack_" then
         put last line of tFilename into tFilename
      else
         put line 1 of tFilename into tFilename
      end if
      -- OXT-Beyond: keep the copies in OXT-Beyond's own cache folder
      -- (%LOCALAPPDATA%\OXT-Beyond\Cache on Windows) instead of
      -- Documents/IDEScriptEdits, which OpenXTalk Lite also uses; the files are
      -- named after the object, so two IDEs could overwrite each other's copies.
      -- The external editors plugin reads the folder from cFolderpath (below).
      -- OXT-Beyond: the copy is a .livecodescript file, so that the editor
      -- knows the language from its name: a stack named "Foo.rev" gave a
      -- file "Foo.rev", which no editor coloured as a script (bwmilby,
      -- openxtalk.org p=27821)
      if tFilename is not empty and not (tFilename ends with ".livecodescript") then
         put tFilename & ".livecodescript" into tFilename
      end if
      put oxtEnvironmentUserCachePath() & slash & "IDEScriptEdits" into tFolderpath
      create folder tFolderpath
      put tFolderpath & slash & tFilename into tAbsFilename 
      put the script of pObject into tRetrieveScript
      delete file tAbsFilename
      open file tAbsFilename
      write tRetrieveScript to file tAbsFilename
      close file tAbsFilename
      -- we add this to the list of things being tracked for edits
      put "community.openxtalk.plugin.oxtlite" into tOXTLibStack
      if there is a stack (tOXTLibStack) then
         if not (there is a fld "pendingEdits" of card 1 of stack tOXTLibStack) then
            create fld "pendingEdits" in card 1 of stack tOXTLibStack
         end if
         set the cFolderpath of fld "pendingEdits" of cd 1 of stack tOXTLibStack to tFolderpath
         if not (fld "pendingEdits" of cd 1 of stack tOXTLibStack contains pObject) then
            put pObject into line (the number of lines in fld "pendingEdits" of cd 1 of stack tOXTLibStack) +1 of fld  "pendingEdits" of cd 1 of stack tOXTLibStack
         end if
         set the cEditingNow of fld "pendingEdits" of cd 1 of stack tOXTLibStack to tFilename
         set the cEditTarget of fld "pendingEdits" of cd 1 of stack tOXTLibStack to pObject
         -- OXT-Beyond: the script as it was written to the file, so that a
         -- change made in the IDE meanwhile is not lost without a word when
         -- the file is read back (p=27821; oxtExternalEditChangedInIDE)
         set the cExportedScript of fld "pendingEdits" of cd 1 of stack tOXTLibStack to tRetrieveScript
         send "ideCheckExternalEditors" to stack tOXTLibStack in 1 millisecond
      end if
      
   else
      -- we edit with the built in script editor
      # Send the ideEditScript message
      send "ideMessageSend ideEditScript","pObject" to stack "revIDELibrary" in 0 milliseconds
      
      # First obtain a correct object reference. The reason for this is edit group mode
      local tObject
      put oxtRuggedId(pObject) into tObject
      
      # Update the currently editing objects
      oxtIDEStartEditingScript pObject
      
      # OK-2008-08-19 : Bug 6957
      # Dispatch the "revEditScript" message to any plugins that require it.
      global gREVMessageDispatch
      repeat for each line tPlugin in gREVMessageDispatch["revEditScript"]
         try
            send "revEditScript tObject" to this card of stack tPlugin
         end try
      end repeat
      
      # Search for existing editor first.
      local tExistingEditor
      put oxtScriptEditor(tObject) into tExistingEditor
      if tExistingEditor is not empty then
         send "oxtSESetCurrentObject tObject" to stack tExistingEditor
         toplevel stack tExistingEditor
         exit oxtIDEEditScriptOfObject
      end if
      
      # MW-2012-02-21: If we are editing the "Template Stack" behavior then we create a new
      #   window in 'special' mode.
      if oxtRuggedId(the long id of stack oxtIDEScriptEditorBehavior("stack")) is tObject then
         oxtEditScriptInNewWindow pObject, true
         exit oxtIDEEditScriptOfObject
      end if
      
      # If the preference is to use tabs, then we find the topmost script editor
      # and add the specified object as a tab to it.
      local tUseTabs
      
      local tUseTabsString
      put "useTabs" into tUseTabsString
      
      send "oxtSEGetPreference tUseTabsString" to oxtScriptEditorMain()
      put the result into tUseTabs
      
      if tUseTabs then
         local tEditor
         put oxtTopMostScriptEditor() into tEditor
         
         # Do not allow a script editor to edit its own objects, force a new window
         # this makes debugging the script editor easier.
         local tStack
         put oxtTargetStack(tObject) into tStack
         if tEditor is empty then
            oxtEditScriptInNewWindow pObject
         else if tStack is the short name of tEditor then
            oxtEditScriptInNewWindow pObject
         else
            # OK-2008-07-24 : Use call instead of send here to prevent problems with the defaultStack changing.
            # Specifically this fixes an issue when debugging, if the user steps into a handler located in a script that
            # is not being edited, the script gets added to the editor, which causes the the defaultStack to change
            # and potentially breaks the debug being run in the debugger.
            call "oxtSEAddTargetObject tObject" to tEditor
            call "oxtSESetCurrentObject tObject" to tEditor
            oxtGoScriptEditor tEditor
         end if
      else
         # If the preference is not to use tabs, then we create a new script editor for the object.
         oxtEditScriptInNewWindow tObject
      end if
   end if
end oxtIDEEditScriptOfObject

on oxtIDEShowInProjectBrowser pObjects
   lock screen
   if the mode of stack oxtIDEPaletteToStackName("project browser") is 0 then
      oxtIDEOpenPalette("project browser")
   end if
   oxtIDEMessageSend "ideShowInProjectBrowser", pObjects
   unlock screen
end oxtIDEShowInProjectBrowser

/*
Generates API documentation for a giver object and launched it in the system browser.

Example: oxtIDELoadAPIForScript the long id of button 1
*/
on oxtIDELoadAPIForScript pObjectID
   revDocsPreviewObjectScriptInDocsViewer pObjectID
end oxtIDELoadAPIForScript

--on oxtIDERelayerControl pControl, pLayerNumber
--   oxtIDESetPropertyOfObject pControl, "layer", pLayerNumber
--end oxtIDERelayerControl

on oxtIDERelayerControl pControl, pLayerNumber, pCard
   local tObjectID, tName
   --put pControl && "of" && pCard into tObjectID
   put pControl into tObjectID
   put the name of tObjectID && "of" && pCard into tName
   if not exists(tObjectID) then return __revIDEError(tObjectID && "is not a control")

   oxtIDESetPropertyOfObject pControl, "layer", pLayerNumber
   return the long id of tName
end oxtIDERelayerControl

on oxtIDEMoveCard pCard, pNewStack
   local tNewCard
   lock messages
   copy pCard to pNewStack
   put the long id of it into tNewCard

   delete pCard
   unlock messages
   return tNewCard
end oxtIDEMoveCard

on oxtIDEMoveSubstack pSubstack, pNewStack
   local tNewSubstack
   lock messages
   set the mainstack of pSubstack to pNewStack
   unlock messages
end oxtIDEMoveSubstack

on  oxtIDERenumberCard pCardID,pNewNumber
   oxtIDESetPropertyOfObject pCardID, "number", pNewNumber
end oxtIDERenumberCard

command oxtIDESelectObjects pObjects
   local tOldLockMessages
   put the lockMessages into tOldLockMessages
   lock messages
   try
      replace return with " AND " in pObjects
      do "select" && pObjects
   catch tError
      
   end try
   set the lockMessages to tOldLockMessages
   
   send "ideMessageSend" && "ideSelectedObjectChanged" to me in 0 milliseconds
   
   -- tperry 28-11-23 (added this behaviour for my Properties Inspector)
     if there is a window "Properties Inspector" then
       if there is a fld "tObj" of cd 1 of wd "Properties Inspector" then
         if exists (pObjects) then
           if not (the pendingmessages contains "tGetSelectedObj") then send tGetSelectedObj to stack "Properties Inspector"
           end if
       end if
     end if 
     
end oxtIDESelectObjects

command oxtIDERefreshProjectBrowser
   dispatch "updateProjectView" to stack "revIDEProjectBrowser"
end oxtIDERefreshProjectBrowser

on oxtIDEAlignControls pControls, pPosition
   local tInitialControl, tInitialValue
   
   put line 1 of pControls into tInitialControl
   
   if pPosition is "left" then
      put the left of tInitialControl into tInitialValue
   else if pPosition is "top" then
      put the top of tInitialControl into tInitialValue
   else if pPosition is "right" then
      put the right of tInitialControl into tInitialValue
   else if pPosition is "bottom" then
      put the bottom of tInitialControl into tInitialValue
   else if pPosition is "height" then
      put the height of tInitialControl into tInitialValue
   else if pPosition is "width" then
      put the width of tInitialControl into tInitialValue
   end if
   
   repeat with x = 2 to the number of lines in pControls
      oxtIDESetPropertyOfObject line x of pControls, pPosition, tInitialValue
   end repeat
end oxtIDEAlignControls

on oxtIDEAlignControlsFromPI pObjects, pProperty, pValue
   switch pProperty
      case "equalize"
         oxtIDEEqualizeControls pObjects, pValue
         break
      case "align"
         oxtIDEAlignControls pObjects, pValue
         break
      case "alignCenter"
         oxtIDECenterControls pObjects, pValue
         break
      case "distribute"
         oxtIDEDistributeControls pObjects, pValue["isHorizontal"], pValue["type"]
         break
      case "nudge"
         oxtIDENudgeControls pObjects, pValue["direction"], pValue["increment"]
         break
      case "relayer"
         oxtIDERelayerControls pObjects, pValue
         break
   end switch
end oxtIDEAlignControlsFromPI

on oxtIDEDistributeControls pObjects, pHorizontally, pType
   local tNumberOfObjects
   put the number of lines in pObjects into tNumberOfObjects
   
   local tSize
   put 0 into tSize
   
   local tPerSpace, tOffset
   switch pType
      case "First to last selected"
         if tNumberOfObjects < 3 then exit to top
         repeat with i = 2 to tNumberOfObjects -1
            get line i of pObjects 
            if pHorizontally then
               add the width of it to tSize
            else
               add the height of it to tSize
            end if
         end repeat
         local tFirstObj, tLastObj
         put line 1 of pObjects into tFirstObj
         put line tNumberOfObjects of pObjects into tLastObj
         
         local tStartCoord, tEndCoord
         if pHorizontally then
            put the right of tFirstObj into tStartCoord
            put the left of tLastObj into tEndCoord
         else
            put the bottom of tFirstObj into tStartCoord
            put the top of tLastObj into tEndCoord
         end if 
         put (tEndCoord - tStartCoord - tSize) / (tNumberOfObjects -1) into tPerSpace
         put tStartCoord + tPerSpace into tOffset
         repeat with i = 2 to tNumberOfObjects -1
            get line i of pObjects
            if pHorizontally then
               set the left of it to round(tOffset)
               add the width of it + tPerSpace to tOffset
            else 
               set the top of it to round(tOffset)
               add the height of it + tPerSpace to tOffset
            end if
            send "revCacheGeometry true" to it
         end repeat
         break
      case "Across card"
         if tNumberOfObjects < 1 then exit to top
         repeat with i = 1 to tNumberOfObjects
            get line i of pObjects
            if pHorizontally then
               add the width of it to tSize
            else
               add the height of it to tSize
            end if
         end repeat
         get line 1 of pObjects
         local tCardName, tCardSize
         put word 5 to (the number of words in it) of it into tCardName
         if pHorizontally then
            put the width of tCardName into tCardSize
         else
            put the height of tCardName into tCardSize
         end if
         put (tCardSize - tSize) / (tNumberOfObjects + 1) into tPerSpace
         put tPerSpace into tOffset
         repeat with i = 1 to tNumberOfObjects
            get line i of pObjects
            if pHorizontally then
               set the left of it to round(tOffset)
               add the width of it + tPerSpace to tOffset
            else 
               set the top of it to round(tOffset)
               add the height of it + tPerSpace to tOffset
            end if
            send "revCacheGeometry true" to it
         end repeat
         break
      case "Edge to edge"
         if tNumberOfObjects < 2 then exit to top
         local tPrevObj, tNextObj
         repeat with i = 2 to tNumberOfObjects
            put line i of pObjects into tNextObj
            put line (i - 1) of pObjects into tPrevObj
            if pHorizontally then
               set the left of tNextObj to the right of tPrevObj
            else             
               set the top of tNextObj to the bottom of tPrevObj
            end if
            send "revCacheGeometry true" to tNextObj
         end repeat
         break
   end switch
end oxtIDEDistributeControls

on oxtIDEActionDistributeControls pHorizontally, pType
   oxtIDEDistributeControls the selobj, pHorizontally, pType
end oxtIDEActionDistributeControls

on oxtIDECenterControls pControls, pPosition
   local tInitialControl,tInitialLoc, tPositionValue, tNewLoc, tObject, tObjectLoc

   put line 1 of pControls into tInitialControl
   put value("the loc of me", tInitialControl) into tInitialLoc

   if pPosition is "vertical" then
      put item 1 of tInitialLoc into tPositionValue

      repeat with x = 2 to the number of lines in pControls
         put line x of pControls into tObject
         put value("the loc of me", tObject) into tObjectLoc
         put tPositionValue, item 2 of tObjectLoc into tNewLoc
         oxtIDESetPropertyOfObject tObject, "location", tNewLoc
      end repeat

   else if pPosition is "horizontal" then
      put item 2 of tInitialLoc into tPositionValue

      repeat with x = 2 to the number of lines in pControls
         put line x of pControls into tObject
         put value("the loc of me", tObject) into tObjectLoc
         put item 1 of tObjectLoc, tPositionValue into tNewLoc
         oxtIDESetPropertyOfObject tObject , "location", tNewLoc
      end repeat
   end if
end oxtIDECenterControls

on oxtIDEEqualizeControls pControls, pPosition
   local tInitialControl, tInitialValue, tObject
   local tInitialWidth, tInitialHeight

   put line 1 of pControls into tInitialControl

   if pPosition is "width" then
      put the width of tInitialControl into tInitialValue
      repeat with x = 2 to the number of lines in pControls
         put line x of pControls into tObject
         oxtIDESetPropertyOfObject tObject, "width", tInitialValue
      end repeat
   else if pPosition is "height" then
      put the height of tInitialControl into tInitialValue
      repeat with x = 2 to the number of lines in pControls
         put line x of pControls into tObject
         oxtIDESetPropertyOfObject tObject, "height", tInitialValue
      end repeat

   else if pPosition is "rect" then
      put the width of tInitialControl into tInitialWidth
      put the height of tInitialControl into tInitialHeight
      repeat with x = 2 to the number of lines in pControls
         put line x of pControls into tObject
         oxtIDESetPropertyOfObject tObject, "width", tInitialWidth
         oxtIDESetPropertyOfObject tObject, "height", tInitialHeight
      end repeat
   end if
end oxtIDEEqualizeControls

on oxtIDENudgeControls pObjectList, pDirection, pAmount
   local tObj, tLoc
   repeat for each line tObj in pObjectList
      put the loc of tObj into tLoc
      switch pDirection
         case "up"
            put item 2 of tLoc - pAmount into item 2 of tLoc
            break
         case "down"
            put item 2 of tLoc + pAmount into item 2 of tLoc
            break
         case "left"
            put item 1 of tLoc - pAmount into item 1 of tLoc
            break
         case "right"
            put item 1 of tLoc + pAmount into item 1 of tLoc
            break
      end switch
      set the loc of tObj to tLoc
   end repeat
end oxtIDENudgeControls

#############
# Utility
#############
/*
Similar in functionality to specialFolderPath, it returns paths the folders with the IDE structure.

pKey (enum): The key for the folder you wish the retrieve.
- IDE: Returns the path the base IDE folder
- Object Property Definitions: Returns the path to the folder containing the object property definition files

returns (string): the folder on the local file system where the IDE is stored.

Example:
local tIDEFolder
put oxtIDESpecialFolderPath("IDE") into tIDEFolder
*/
function oxtIDESpecialFolderPath pKey, pParam
   local tPath
   set the itemdel to "/"
   switch pKey
      case "IDE"
         return item 1 to -3 of the filename of stack "home"
         break
      case "Toolset"
         return item 1 to -3 of the filename of stack "home" & "/Toolset"
         break
      case "Toolchain"
         if oxtEnvironmentIsInstalled() then
            return item 1 to -3 of the filename of stack "home" & "/Toolchain"
         else
            return oxtEnvironmentBinariesPath()
         end if
         break
      case "Object Property Definitions"
         return item 1 to -3 of the filename of stack "home" & "/Toolset/resources/supporting_files/property_definitions"
         break
      case "Object Default Scripts"
         return item 1 to -3 of the filename of stack "home" & "/Toolset/resources/supporting_files/default_scripts"
         break
      case "Standalone Settings Definitions"
         return item 1 to -3 of the filename of stack "home" & "/Toolset/resources/supporting_files/standalone_settings"
         break
      case "Tool Definitions"
         return item 1 to -3 of the filename of stack "home" & "/Toolset/resources/supporting_files/tool_definitions"
         break
      case "fonts"
         return item 1 to -3 of the filename of stack "home" & "/Toolset/resources/supporting_files/fonts"
         break
      case "themes"
         return item 1 to -3 of the filename of stack "home" & "/Toolset/resources/supporting_files/themes"
         break
      case "images"
         return item 1 to -3 of the filename of stack "home" & "/Toolset/resources/supporting_files/images"
         break
      case "extensions"
         put  oxtEnvironmentExtensionsPath() into tPath
         oxtIDEEnsurePath tPath
         return tPath
         break
      case "user extensions"
         put oxtEnvironmentUserExtensionsPath() into tPath
         oxtIDEEnsurePath tPath
         return tPath
         break
      case "temp extensions"
         put oxtEnvironmentUserExtensionsPath() & "/temp" into tPath
         oxtIDEEnsurePath tPath
         return tPath    
         break
      case "downloading extensions"
         put oxtEnvironmentUserExtensionsPath() & "/downloading" into tPath
         oxtIDEEnsurePath tPath
         return tPath
         break
      case "uninstalled extensions"
         put oxtEnvironmentUserExtensionsPath() & "/uninstalled" into tPath
         oxtIDEEnsurePath tPath
         return tPath
         break
      case "documentation"
         put item 1 to -3 of the filename of stack "home" & "/Documentation" into tPath
         return tPath
         break
      case "documentation cache"
         put oxtEnvironmentUserDocsPath() & slash & "IDE" into tPath
         oxtIDEEnsurePath tPath
         return tPath
         break
      case "api"
      case "guide"
         if pParam is not empty then
            put "_" & pParam after pKey
         end if
         put item 1 to -3 of the filename of stack "home" & "/Documentation/html_viewer/resources/data/" & tolower(pKey) into tPath
         if not oxtEnvironmentIsInstalled() then
            oxtIDEEnsurePath tPath
         end if
         return tPath
         break
      case "examples"
         put  item 1 to -3 of the filename of stack "home" & "/Examples" into tPath
         return tPath
         break
      case "tutorial"
         return item 1 to -3 of the filename of stack "home" & "/Toolset/palettes/tutorial"
         break
      case "user tutorial"
         return oxtEnvironmentCustomizationPath() & "/Interactive Tutorials"
         break
      case "globals"
         return item 1 to -3 of the filename of stack "home" & "/Toolset/resources/supporting_files/global_properties"
         break
      case "ide guides"
         return item 1 to -3 of the filename of stack "home" & "/Documentation/guides" into tPath
         break
      case "repo guides"
         return oxtEnvironmentRepositoryPath() & "/docs/guides" into tPath
         break
   end switch
end oxtIDESpecialFolderPath

on oxtIDEEnsurePath pPath
   if there is a folder pPath then exit oxtIDEEnsurePath

   local tPath
   set the itemdel to "/"
   repeat for each item tFolder in pPath

      if tFolder contains ":" then
         put tFolder after tPath
      else
         put slash & tFolder after tPath
      end if

      if tPath is empty then next repeat
      if there is a folder (quote & tPath & quote) then next repeat

      create folder tPath
   end repeat
end oxtIDEEnsurePath

/*
Returns the URL to a web page

pKey (enum): The key for the page you wish the retrieve.

returns (string): an http url to a wb page

Example:
local tExtensionSearchPage
put oxtIDEWebPageURL("extensionsSearch") into tExtensionSearchPage
*/
function oxtIDEWebPageURL pKey
   switch pKey
      case "extensions"
         return "http://www.livecode.com/products/extensions/"
         break
   end switch
end oxtIDEWebPageURL

function oxtIDEFrameBehavior
   return the long ID of stack "revPaletteBehavior"
end oxtIDEFrameBehavior

function oxtIDEInspectorBehavior
   return the long ID of stack "revInspectorBehavior"
end oxtIDEInspectorBehavior

function oxtIDEDataViewBehavior
   return the long ID of button "DataView Behavior" of stack "revDataViewControl" of stack "revCore"
end oxtIDEDataViewBehavior

local sMilliseconds
on oxtIDEStartTiming
   put the milliseconds into sMilliseconds
end oxtIDEStartTiming

on oxtIDEEndTiming
   return the milliseconds - sMilliseconds
end oxtIDEEndTiming

on oxtIDESetCursor pCursor
   lock cursor
   if pCursor is among the items of "busy,watch,array,cross,hand,ibeam,plus,help" then
      do "set the cursor to" && pCursor
   end if

   lock messages
   local tDefaultStack
   put the defaultstack into tDefaultStack
   set the defaultstack to "revidelibrary"

   # Load the image for the cursor if it doesn't exists
   if there is not an image pCursor of me then
      local tImagePath
      put oxtIDEThemePath() & slash & pCursor & ".png" into tImagePath

      if there is not a file tImagePath then exit oxtIDESetCursor
      set the filename of the templateimage to tImagePath
      set the visible of the templateimage to false
      create image pCursor
      set the id of it to oxtIDENewIconID()
      reset the templateimage
   end if

   if there is an image pCursor then
      set the cursor to the ID of image pCursor
   end if

   set the defaultstack to tDefaultStack
   unlock messages
end oxtIDESetCursor

on oxtIDEResetCursor
   unlock cursor
end oxtIDEResetCursor

/*
Use to tell the IDE that an action being performed is running slowly. The IDE will change the cursor and display the message as appropriate.
pMessage (String): A optional message that will be displayed when slow tasks are running
tag:affordances
*/
on oxtIDEShowLoading pMessage
   lock cursor
   set the cursor to watch
end oxtIDEShowLoading

/*
Use along with [oxtIDEShowLoading] to instruct the IDE when a task is running slowly. Once the task is complete, call oxtIDEHideLoading to reset the IDE to its normal mode
tag:affordances
*/
on oxtIDEHideLoading
   unlock cursor
end oxtIDEHideLoading

local sDefaultFolderList
/**
Stores the current default folder.

Parameters:
pFolder (optional string): The new defaultFolder

Related: oxtIDEPopDefaultFolder

Example:
on myHandler
   oxtIDEPushDefaultFolder "/"
   repeat for each line tLine in the files
      # Do something to the files
   end repeat
   oxtIDEPopDefaultFolder
end myHandler

Description:
Pushes the current defaultFolder onto a list of defaultFolders.
If <pFolder> is specified, then the defaultFolder is set to <pFolder>.
oxtIDEPopDefaultFolder then pops the list and sets the 
default folder to the popped value.
**/
on oxtIDEPushDefaultFolder pFolder
   put the defaultfolder into sDefaultFolderList[the number of elements in sDefaultFolderList + 1]
   
   local tError
   if pFolder is not empty then
      set the defaultFolder to pFolder
      
      if the result is not empty then
         put __revIDEError("Invalid default folder:" && pFolder) into tError
      end if
   end if
   
   return tError
end oxtIDEPushDefaultFolder

/**
Restores the default folder to the last saved path.

Related: oxtIDEPushDefaultFolder

Example:
on myHandler
   oxtIDEPushDefaultFolder
   set the defaultfolder to "/"
   repeat for each line tLine in the files
      # Do something to the files
   end repeat
   oxtIDEPopDefaultFolder
end myHandler

Description:
Pops the last stored defaultFolder and sets the 
default folder to the popped value.
   **/
on oxtIDEPopDefaultFolder
   local tToPop
   put the number of elements in sDefaultFolderList into tToPop
   if tToPop is 0 then return __revIDEError("Mismatched default folder store / restore")
   
   set the defaultfolder to sDefaultFolderList[tToPop]
   local tError
   if the result is not empty then
      put __revIDEError("Folder to restore no longer exists") into tError
   end if
   delete variable sDefaultFolderList[tToPop]
   return tError  
end oxtIDEPopDefaultFolder

/*
summary: Outputs a flat version of an array to the messagebox.
pArray (Array): The array you which to convert
returns (String): A text representation of the array with indented with the tab character for readability
*/  
on oxtPutArray pArray
   if the number of elements of pArray is 0 then
      put "not an array"
      exit oxtPutArray
   end if
   put oxtFormatArrayForDisplay(pArray)
end oxtPutArray

/*
summary: Converts an array into a human readable format that can be output to the message box when debugging.
pArray (Array): The array you which to convert
returns (String): A text representation of the array with indented with the tab character for readability
*/
function oxtFormatArrayForDisplay pArray
   if (the keys of pArray) is empty then
      put "not an array"
      exit oxtFormatArrayForDisplay
   end if

   local pLevel, pCounter, pList

   put 0 into pLevel
   put 0 into pCounter
   put empty into pList

   put __dumpArrayRecurse(pArray, pLevel, pCounter, pList) into pList

   return pList
end oxtFormatArrayForDisplay

on oxtIDEResizeImageInBounds tImageID, tDesiredWidth,tDesiredHeight
   if not exists(tImageID) then exit oxtIDEResizeImageInBounds
   if the width of tImageID < tDesiredWidth and the height of tImageID < tDesiredHeight then exit oxtIDEResizeImageInBounds

   local tCurrentWidth, tCurrentHeight
   put the width of tImageID into tCurrentWidth
   put the height of tImageID into tCurrentHeight

   local tscaleFactor
   put min(tDesiredWidth/tCurrentWidth,tDesiredHeight/tCurrentHeight) into tscaleFactor

   lock screen
   lock messages
   set the lockloc of tImageID to true
   set the width of tImageID to the width of tImageID * tscaleFactor
   set the height of tImageID to the height of tImageID * tscaleFactor
   unlock messages
   unlock screen
end oxtIDEResizeImageInBounds

/*
Returns a list of all the display names of stacks recognised by the IDE as a palette.
*/
function oxtIDEAvailablePalettes
   return "Menubar,Tools,Inspector,Message Box,Project Browser,Extension Manager,Extension Builder,Start Center,Welcome,Menu Builder,Message Watcher,Plugin Preferences," \
   & "Standalone Settings,About,Dictionary,Guide,Resource Center,Preferences,Search,Snippet Viewer,Recent Stacks"
end oxtIDEAvailablePalettes

function oxtIDEPaletteToStackName pPalette
   # This abstraction is here because other aspects of the IDE need to know the avaiable palettes.
   # For example, the view menu listing all the available palettes and their state. Leaving this check 
   # in, rather than having a default in the switch forces developers to add any new palettes to oxtIDEAvailablePalettes()
   if pPalette is not among the items of oxtIDEAvailablePalettes() then
      return __revIDEError("No available palette with name" && pPalette)
   end if
   
   switch pPalette
      case "menubar"
         return "revMenuBar"
      case "tools"
         return "revTools"
      case "inspector"
         return "revInspector"
      case "message box"
         return "Message Box"
      case "project browser"
         return "revIDEProjectBrowser"
      case "extension manager"
         return "revIDEExtensionManager"
      case "start center"
         return "revStartCenter"
      case "welcome"
         return "revWelcome"
      case "search"
         return "revSearch"
      case "preferences"
         return "revPreferencesGUI"
      case "menu builder"
         return "revMenuManager"
      case "extension builder"
         return "revExtensionBuilder"
      case "standalone settings"
         return "revStandaloneSettings"
      case "message watcher"
         return  "revMessageWatcher"
      case "plugin preferences"
         return "revPlugInEditor"
      case "about"
         if there is a stack "revMenubar" then send "mbOpenAbout" to stack "revMenubar" in 1 tick -- don't make a palette, just open
         break
      case "dictionary"
      case "guide"
         return "revDictionary"
      case "resource center"
         return "revResourceCenter"
      case "snippet viewer"
         return "revIDESnippetViewer"
      case "recent stacks"
         return "revRecentStacks"
   end switch
end oxtIDEPaletteToStackName

/*
Summary: Move an IDE stack's window whole onto the screen it is on

Parameters:
pStackName (string): The name of a stack

Description:
Moves the window, its title bar included, into the working area of its
screen (the screen less the taskbar, the Dock and the menu bar) when part of
it is outside: a palette left where a screen no longer is, or a dialog that
the engine placed above the top of the screen. A window that fits is not
moved. In the web IDE the page below the menu bar is the screen, and a
window that is larger is made to fit it (oxtWebIDEKeepOnPage). Where the
window is then is kept as its palette's place (palette_rect_ and its name).

The back script calls it as each IDE stack opens (preOpenStack), so a
stack whose own preOpenStack does not pass the message is left where the
engine put it.
*/
on oxtIDEEnsureOnscreen pStackName
   # Ensure the stack exists
   if there is not a stack pStackName then return __revIDEError("No such stack:" && pStackName)
   
   -- OXT-Beyond: in the web IDE the page is the screen, and no window
   -- manager keeps a window on it: a palette wider or taller than the page
   -- is made to fit, below the menu bar (revWebIDELibrary)
   if oxtEnvironmentIsWeb() then
      oxtWebIDEKeepOnPage pStackName
      oxtIDESetPaletteRectPreference pStackName
      exit oxtIDEEnsureOnscreen
   end if

   local tScreenRect
   put line (the screen of stack pStackName) of the working screenrects into tScreenRect
   
   local tScreenHeight, tScreenWidth
   put item 4 of tScreenRect - item 2 of tScreenRect into tScreenHeight
   put item 3 of tScreenRect - item 1 of tScreenRect into tScreenWidth
   
   if the left of stack pStackName < item 1 of tScreenRect then
      set the left of stack pStackName to item 1 of tScreenRect
   else if the right of stack pStackName > item 3 of tScreenRect and the width of stack pStackName < tScreenWidth then
      set the right of stack pStackName to item 3 of tScreenRect
   end if
   
   if the effective top of stack pStackName < item 2 of tScreenRect then
      set the top of stack pStackName to (item 2 of tScreenRect + abs(the top of stack pStackName - the effective top of stack pStackName))
   else if the bottom of stack pStackName > item 4 of tScreenRect and the height of stack pStackName < tScreenHeight then
      set the bottom of stack pStackName to item 4 of tScreenRect
   end if
   
   oxtIDESetPaletteRectPreference pStackName
end oxtIDEEnsureOnscreen

/*
Positions the palette.

If the user has set a previous moved a palette, the palette is returned to that position. 
If the palette is being opened for the first time, it is placed in a predetermined position
*/
on oxtIDEPositionPalette pStackName
   if there is not a stack pStackName then exit oxtIDEPositionPalette
   
   local tRect
   put oxtIDEGetPaletteRectPreference(pStackName) into tRect
   
   if __isRect(tRect) then
      # A previous stored rect was found for the stack. Restore is position if possible.
      switch pStackName
         case "revMenuBar"
         case "revTools"
            set the topleft of stack pStackName to item 1 of tRect, item 2 of tRect
            break
         case "message box"
         case "revDictionary"
         default
            set the rect of stack pStackName to tRect
            break
      end switch
   else
      # If no sizing information can be found then position the stack in the 
      # default location. Only do this for specified stacks.
      switch pStackName
         case "revMenuBar"
         case "message box"
         case "revDictionary"
            oxtIDEPositionPaletteDefault pStackName
            break
         case "revTools"
            local tOldPref
            put oxtIDEGetPreference("cToolsTopLeft") into tOldPref
            if tOldPref is not empty then
               set the topleft of stack pStackName to tOldPref
            else
               oxtIDEPositionPaletteDefault pStackName
            end if
         default
            if pStackName begins with oxtIDEScriptEditorPrefix() then
               oxtIDEPositionPaletteDefault pStackName
            end if
            break
      end switch
   end if
   
   -- OXT-Beyond: the Tools palette's modern look is as tall as there is
   -- room for below its top, and it took its first height at the place in
   -- its stack's file. That is higher up than the place it has now, so it
   -- was too tall for it and was moved up below, where a tall title bar
   -- (KDE's is 40) covered the lower edge of the menu bar
   if pStackName is "revTools" then dispatch "toolsFitPlace" to stack pStackName
   
   # AL-2015-09-15: [[ Bug 15745 ]] Ensure palettes don't get placed off screen
   oxtIDEEnsureOnscreen pStackName
   
end oxtIDEPositionPalette

constant kToolsMenubarGap = 25
on oxtIDEPositionPaletteDefault pStackName
   # No previous rect was found for stack to calculate the appropriate position for the stack
   local tScreenHeight, tScreenWidth, tScreenRect
   put oxtIDEStackScreenRect(pStackName, true) into tScreenRect
   put item 4 of tScreenRect - item 2 of tScreenRect into tScreenHeight
   put item 3 of tScreenRect - item 1 of tScreenRect into tScreenWidth
   
   switch pStackName
      case "revMenuBar"
         set the topleft of stack pStackName to item 1 to 2 of tScreenRect
         break
      case "revTools"
         local tMenuBar
         put oxtIDEPaletteToStackName("menubar") into tMenuBar
         local tTop
         put the bottom of stack tMenuBar into tTop
         add kToolsMenubarGap to tTop
         set the topleft of stack pStackName to the left of stack tMenuBar,tTop
         break
      case "message box"
         set rect of stack pStackName to item 1 of tScreenRect,item 2 of tScreenRect+tScreenHeight * 0.75, item 1 of tScreenRect+tScreenWidth * 0.3,item 2 of tScreenRect+ tScreenHeight
         break
      case "revDictionary"
         set the rect of stack pStackName to item 1 of tScreenRect+tScreenWidth * 0.5, item 2 of tScreenRect+100, item 1 of tScreenRect+tScreenWidth * 0.9, item 2 of tScreenRect+tScreenHeight * 0.9
         break
      default 
         # If no sizing information can be found position the stack in the center of the 
         # default screen
         
         ## If the stack is a Script Editor ensure it will fit on screen
         if pStackName begins with oxtIDEScriptEditorPrefix() then 
            -- OXT-Beyond: no smaller than the editor's minWidth and
            -- minHeight (500 by 250), as far as the screen allows. On a
            -- screen under 1250 wide the middle 40% was narrower than the
            -- minWidth; the engine keeps a rect a script sets, but Windows
            -- sometimes made the window its minimum width as it showed, and
            -- that rect was then kept, so the editor opened 410 wide one
            -- time and 500 the next on a 1024 screen
            local tSELeft, tSETop, tSEWidth, tSEHeight
            put max(round(tScreenWidth * 0.4), the minWidth of stack pStackName) into tSEWidth
            put max(round(tScreenHeight * 0.6), the minHeight of stack pStackName) into tSEHeight
            put min(tSEWidth, tScreenWidth) into tSEWidth
            put min(tSEHeight, tScreenHeight) into tSEHeight
            put item 1 of tScreenRect + round(tScreenWidth * 0.3) into tSELeft
            put item 2 of tScreenRect + round(tScreenHeight * 0.2) into tSETop
            put min(tSELeft, item 3 of tScreenRect - tSEWidth) into tSELeft
            put min(tSETop, item 4 of tScreenRect - tSEHeight) into tSETop
            set the rect of stack pStackName to tSELeft, tSETop, tSELeft + tSEWidth, tSETop + tSEHeight
         else
            set the loc of stack pStackName to item 1 of tScreenRect+ tScreenWidth * 0.5, item 2 of tScreenRect+tScreenHeight * 0.5
         end if
         break
   end switch
   
end oxtIDEPositionPaletteDefault

function __isRect pRect
   # Check it has 4 items
   if the number of items of pRect is not 4 then return false
   
   # Check all the items are numbers
   repeat for each item tNumber in pRect
      if tNumber is not a number then
         return false
      end if
   end repeat
   
   # Check the rect has width
   if item 3 of pRect - item 1 of pRect < 0 then return false
   
   # Check the rect has height
   if item 4 of pRect - item 2 of pRect < 0 then return false
   
   # Passed all the tests
   return true
end __isRect

on oxtIDESetPaletteRectPreference pStackName
   # If the stack is iconic its topleft is -32000,-32000, so don't store the rect
   if the iconic of stack pStackName then
      exit oxtIDESetPaletteRectPreference
   end if
   -- OXT-Beyond: nor for a stack named by a file in the temporary folder
   -- (a stack with no name of its own takes its file's path as its name):
   -- each one left a palette_rect_ preference of its own that nothing
   -- would ever read again, and the preferences file grew with every run.
   -- From Mark Wieder's HyperXTalk pull request #623, which skips names
   -- that begin with /tmp; this skips any OS's temporary folder.
   if oxtIDEStackNameIsTempPath(pStackName) then
      exit oxtIDESetPaletteRectPreference
   end if
   
   local tRect
   put the rect of stack pStackName into tRect
   replace " " with "_" in pStackName
   oxtIDESetPreference "palette_rect_" & pStackName, tRect
end oxtIDESetPaletteRectPreference

function oxtIDEGetPaletteRectPreference pStackName
   local tRect
   replace " " with "_" in pStackName
   put oxtIDEGetPreference("palette_rect_" & pStackName) into tRect
   # If the palette rect was stored when it was iconic, return empty
   if item 1 to 2 of tRect is "-32000,-32000" then
      return empty
   end if
   
   return tRect
end oxtIDEGetPaletteRectPreference

on oxtIDEClearPaletteRects
   local tPreferenceNames
   put oxtIDEPreferenceNames() into tPreferenceNames
   repeat for each line tPreference in tPreferenceNames
      if tPreference begins with "palette_rect_" then
         oxtIDESetPreference tPreference, "0" 
      end if
   end repeat
end oxtIDEClearPaletteRects

-- OXT-Beyond: whether pStackName is the path of a file in the temporary
-- folder (/tmp, or the OS's own: specialFolderPath("temporary")), with
-- either kind of slash. Spaces count as underscores, so a name read back
-- from a palette_rect_ preference (oxtIDESetPaletteRectPreference makes
-- them underscores) is recognised as well.
function oxtIDEStackNameIsTempPath pStackName
   local tName, tTemp, tTemps
   put pStackName into tName
   replace backslash with slash in tName
   replace space with "_" in tName
   put "/tmp/" into tTemps
   put specialFolderPath("temporary") into tTemp
   replace backslash with slash in tTemp
   replace space with "_" in tTemp
   if tTemp is not empty and tTemp is not slash then
      if the last char of tTemp is not slash then
         put slash after tTemp
      end if
      put return & tTemp after tTemps
      -- (on macOS /var is a link to /private/var, and a path may be either)
      if tTemp begins with "/var/" then
         put return & "/private" & tTemp after tTemps
      end if
   end if
   repeat for each line tTemp in tTemps
      if tName begins with tTemp then
         return true
      end if
   end repeat
   return false
end oxtIDEStackNameIsTempPath

-- OXT-Beyond: takes out the palette_rect_ preferences that earlier
-- versions stored for stacks named by a temporary file (see
-- oxtIDESetPaletteRectPreference), once, as the IDE starts. Returns how
-- many it took out; the preferences are saved only if it took any.
function oxtIDEForgetTempPaletteRects
   local tProps, tKey, tCount
   put 0 into tCount
   if there is not a stack "revPreferences" then
      return tCount
   end if
   put the customProperties of stack "revPreferences" into tProps
   repeat for each key tKey in tProps
      if tKey begins with "palette_rect_" and \
            oxtIDEStackNameIsTempPath(char (length("palette_rect_") + 1) to -1 of tKey) then
         delete variable tProps[tKey]
         add 1 to tCount
      end if
   end repeat
   if tCount > 0 then
      set the customProperties of stack "revPreferences" to tProps
      oxtInternal__SavePreferences
   end if
   return tCount
end oxtIDEForgetTempPaletteRects

private function oxtIDEPaletteBarHeight pStackID
   return the effective height of pStackID - the height of pStackID
end oxtIDEPaletteBarHeight

-- OXT-Beyond: the browser widget works unless Preferences > Compatibility
-- turns it off (cDisableBrowserWidget, which also keeps it from loading) or,
-- on Linux, the launcher turned it off (LIVECODE_USE_CEF=0: CEF is missing or
-- lacks a library, and WebKitGTK cannot stand in either;
-- Installer/linux/oxt-beyond).
-- LiveCode's test, ($LIVECODE_USE_CEF is 0), is also true when the variable
-- is not set, so that the dictionary and the guides opened in the system's
-- browser on Linux even with the browser widget working.
function oxtIDEBrowserWidgetUnavailable
   if the cDisableBrowserWidget of stack "revPreferences" is true then return true
   return (the platform is "Linux") and ($LIVECODE_USE_CEF is not empty) and ($LIVECODE_USE_CEF is 0)
end oxtIDEBrowserWidgetUnavailable

/*
Opens OXT-Beyond Home (palettes/home/revhub.livecodescript), the one window
of the IDE's welcome, the xTalk Academy, the how-to lessons, the guides and
the examples, at a place ("home", "academy", "howto", "guides" or
"examples", or a name the IDE used before for one, such as "lessons" or
"demos") and a page of it. Returns false when the IDE has no Home.

pPlace (String): The place
pPage (String): The page, or empty
*/
function oxtIDEOpenHome pPlace, pPage
   local tPath, tError
   put oxtIDESpecialFolderPath("Toolset") & "/palettes/home/revhub.livecodescript" into tPath
   if there is no file tPath then
      return false
   end if
   try
      dispatch "oxtHubShow" to stack tPath with pPlace, pPage
   catch tError
      return false
   end try
   return it is "handled"
end oxtIDEOpenHome

/*
Opens an IDE stack as a palette. In the future this should be changed so that
palettes can decide what mode they ought to be opened in, i.e. this logic should
be removed from the IDE library and be specific to the stack rather than the 
palette name.

pPaletteName (String):The readable name of the palette to be opened
pAsModeless (Boolean): Optional. True opens the Message Box, the Tools
palette and the other stacks opened as palettes as modeless windows instead
(oxtIDETogglePalette, for the Linux desktops where it keeps them modeless),
so that the window is opened once, in the mode it keeps.
example: oxtIDEOpenPalette "inspector"
*/
command oxtIDEOpenPalette pPaletteName, pAsModeless
   local tExistingPalette, tPalette, tPaletteID
   
   local tStackName
   put oxtIDEPaletteToStackName(pPaletteName) into tStackName
   
   -- OXT-Beyond: LiveCode's Start Center and Welcome stacks are not
   -- installed (OXT-Beyond Home took their place: palettes/home). Asked
   -- for, Home opens at its welcome, so a script or a plugin that opened
   -- them still opens a welcome.
   if (pPaletteName is "start center" or pPaletteName is "welcome") and there is not a stack tStackName then
      if oxtIDEOpenHome("home") then
         return empty
      end if
   end if
   
   if there is not a stack tStackName then return __revIDEError("No such palette:" && pPaletteName)
   
   hide stack tStackName
   switch pPaletteName
      case "Start Center"
         set the cMode of stack tStackName to "run"
         modeless stack tStackName
         break
      case "Welcome"
         local tStartCenter
         put oxtIDEPaletteToStackName("start center") into tStartCenter
         if the visible of stack tStartCenter is true then
            close stack tStartCenter
         end if
         modeless stack tStackName
         break
      case "message box"
         -- The message box needs to be brought to the front as it takes keyboard focus
         if pAsModeless is true then
            modeless stack tStackName
         else
            palette stack tStackName
         end if
         go stack tStackName
         break
      case "standalone settings"
      case "message watcher"
      case "tools"
      case "snippet viewer"
         if pAsModeless is true then
            modeless stack tStackName
         else
            palette stack tStackName
         end if
         break
      case "search"
      case "preferences"
      case "project browser"
      case "extension manager"
      case "menu builder"
      case "extension builder"
      case "plugin preferences"
      case "about"
      case "resource center"
      case "recent stacks"
         modeless stack tStackName
         break
      case "dictionary"
      case "guide"
         if oxtIDEBrowserWidgetUnavailable() then
            local tWhich
            if pPaletteName is "dictionary" then
               put "api" into tWhich
            else
               put "guide" into tWhich
            end if
            
            oxtIDEGenerateDictionaryHTML tWhich
            launch url ("file:" & oxtIDEGetDictionaryUrl(tWhich))
         else
            toplevel stack tStackName
         end if
         break
      case "inspector"
         # The inspector stack is now a manager for property inspectors, 
         # and does not need to be visible.
         go invisible stack tStackName as palette
         return empty
      default
         return __revIDEError("No such palette:" && pPaletteName)
   end switch
   show stack tStackName
   oxtIDEMessageSend "ideOpenPalette", pPaletteName
end oxtIDEOpenPalette

function oxtIDEPaletteIsVisible pPaletteName
   local tStackName
   put oxtIDEPaletteToStackName(pPaletteName) into tStackName
   return the mode of stack tStackName is not 0 and the visible of stack tStackName
end oxtIDEPaletteIsVisible

on oxtIDEOpenInspectorForObjects pObjects
   lock screen
   oxtIDEInspectObjects pObjects
   unlock screen
end oxtIDEOpenInspectorForObjects

/*
Returns a list of all the open Property Inspectors
*/
function oxtIDEOpenPalettes pType
   local tStackList
   put the mainStacks into tStackList
   switch pType
      case "inspector"
         filter tStackList with "revIDEPropertyInspector_*"
         return tStackList
         break
   end switch

   return __revIDEError("Not a valid palette type")
end oxtIDEOpenPalettes

/**
Determines whether an object is considered part of the IDE

pLongID: The long id of the object.
Returns (boolean):

Description:
Use the <oxtIDEObjectIsOnIDEStack> function to determine whether an object is
considered part of the IDE, that is if it is on a stack whose mainstack is part
of the IDE, according to the <oxtIDEStackIsIDEStack> function.

References: oxtIDEStackIsIDEStack (function)
**/
function oxtIDEObjectIsOnIDEStack pLongID
   if not exists(pLongID) then return false
   
   local tMainStack
   put ideMainStackOfObject(pLongID) into tMainStack
   
   return oxtIDEStackIsIDEStack(tMainStack)
end oxtIDEObjectIsOnIDEStack

/**
Determines whether a stack is considered part of the IDE

pLongID: The long id of the stack.
Returns (boolean):

Description:
Use the <oxtIDEStackIsIDEStack> function to determine whether a stack is
considered part of the IDE.

A stack is considered part of the IDE if it exists, and
* Its name begins with "rev"
* Its name begins with "com.livecode."
* Its name is "message box, answer dialog, ask dialog, or home"

>*Note:* If the name of the stack is already available, it is more efficient to
use the <oxtIDEStackNameIsIDEStack> function.

References: oxtIDEStackNameIsIDEStack (function)
**/
function oxtIDEStackIsIDEStack pLongID
   if not exists(pLongID) then return false
   return oxtIDEStackNameIsIDEStack(the short name of pLongID)
end oxtIDEStackIsIDEStack

/**
Determines whether a stack is considered part of the IDE

pStackName: The short name of the stack
Returns (boolean):

Description:
Use the <oxtIDEStackNameIsIDEStack> function to determine whether a stack is
considered part of the IDE, according to the name of the stack.

A stack is considered part of the IDE if any of the following are satisfied:
* Its name begins with "rev"
* It was loaded by the initialisation library
* Its name begins with "com.livecode."
* Its name is "message box, answer dialog, ask dialog, or home"
* Its _ideoverride property is true
**/
function oxtIDEStackNameIsIDEStack pStackName
   -- call oxtStackNameIsIDEStack in revcommonlibrary
   return oxtStackNameIsIDEStack(pStackName)
end oxtIDEStackNameIsIDEStack

function oxtIDEItemiseArray pArray
   if (the keys of pArray) is empty then
      put "not an array"
      exit oxtIDEItemiseArray
   end if

   local pLevel, pCounter, pList, pParent

   put 0 into pLevel
   put 0 into pCounter
   put empty into pParent
   put empty into pList

   put arrayRecurse(pArray, pLevel, pCounter, pList, pParent) into pList

   ## Add in all the parentLastSibling stuff into the array
   ## Was the parent a last sibling
   local tChildren
   repeat for each key tKey in pList
      put pList[tKey]["children"] into tChildren
      if tChildren is not empty then
         repeat for each item tChild in tChildren
            if pList[tKey]["lastSibling"] is true then
               put true into pList[tChild]["parentLastSibling"]
            end if
         end repeat
      end if
   end repeat

   return pList
end oxtIDEItemiseArray

function arrayRecurse pArray, pLevel, @pCounter, @pList, pParent
   local tKeys, tOrderedKeys, tChildren, tSingleKeys, tArrayKeys
   local tNewKey, tNewSet

   put the keys of pArray into tKeys
   --sort lines of tKeys numeric
   sort lines of tKeys

   ## Put single elements first
   repeat for each line tKey in tKeys
      if pArray[tKey] is an array then
         --if tKey is "new set" then
         --put true into tNewSet
         --else
         put tKey & return after tArrayKeys
         --end if
      else
         if tKey is "new key" then
            put true into tNewKey
         else if tKey is "new set" then
            put true into tNewSet
         else
            put tKey & return after tSingleKeys
         end if
      end if
   end repeat

   if the last char of tArrayKeys is return then delete the last char of tArrayKeys
   if the last char of tSingleKeys is return then delete the last char of tSingleKeys

   if tNewKey then
      if tSingleKeys is empty then put "new key" into tSingleKeys
      else put return & "new key" after tSingleKeys
   end if

   if tNewSet then
      if tArrayKeys is empty then put "new set" into tArrayKeys
      else put return & "new set" after tArrayKeys
   end if

   --if tNewSet then put return & "new set" after tArrayKeys

   ## Move "newKey" to the end
   put tSingleKeys & return & tArrayKeys into tOrderedKeys

   repeat for each line tKey in tOrderedKeys
      add 1 to pCounter
      put pCounter & comma after tChildren
      put pParent into pList[pCounter]["parent"]
      put pLevel + 1 into pList[pCounter]["level"]
      put tKey into pList[pCounter]["key"]

      if (the keys of pArray[tKey]) is empty then
         put "false" into pList[pCounter]["expanded"]
         put "element" into pList[pCounter]["type"]
         put pArray[tKey] into pList[pCounter]["value"]
      else
         put "false" into pList[pCounter]["expanded"]
         put "array" into pList[pCounter]["type"]
         put arrayRecurse(pArray[tKey], (pLevel + 1), pCounter, pList, pCounter) into pList
      end if
   end repeat
   delete the last char of tChildren
   put "true" into pList[the last item of tChildren]["lastSibling"]

   if pParent is not empty then
      put tChildren into pList[pParent]["children"]
   end if
   return pList
end arrayRecurse

private function __escapeStringAndConvertLineEndings pString
   replace "\" with "\\" in pString
   replace quote with ("\" & quote) in pString
   replace CRLF with "\n" in pString
   replace numToCodepoint(13) with "\n" in pString
   replace LF with "\n" in pString
   return (quote & pString & quote)
end __escapeStringAndConvertLineEndings

/*
Install the given extension's user guide
*/
on oxtIDEInstallUserGuide pGuideFolder, pExtensionName, pAuthor
   local tGuideFile
   put pGuideFolder & slash & "guide.md" into tGuideFile
   
   # Convert the user guide to a JSON array to append to user guide data
   local tGuide
   put oxtIDEUTF8FileContents(tGuideFile) into tGuide
   if tGuide is empty then
      return "no user guide data"
   end if
   
   local tGuideJSON
   put "{" & CR after tGuideJSON
   put tab & quote & "guide" & quote & ":" && quote & pExtensionName & quote & comma & CR after tGuideJSON
   put quote & "data" & quote & ":" & __escapeStringAndConvertLineEndings(tGuide) & CR after tGuideJSON
   put "}" after tGuideJSON
   
   oxtIDESetUTF8FileContents pGuideFolder & slash & "guide.js", tGuideJSON
   
   # Now regenerate the built guides
   oxtIDERegenerateBuiltGuides
end oxtIDEInstallUserGuide

/*
Install the given extension's API
*/
on oxtIDEInstallAPI pAPIFolder, pExtensionName, pAuthor
   
   local tAPIFile
   put pAPIFolder & slash & "api.lcdoc" into tAPIFile
   
   # Convert the new API to a JSON array to append to API data
   local tAPIJSON
   dispatch function "oxtDocsFormatAPIAsJSON" to stack "revDocsParser" with pExtensionName, pAuthor, tAPIFile
   put the result into tAPIJSON
   if tAPIJSON is empty then
      return "no documentation found"
   end if
   
  oxtIDESetUTF8FileContents pAPIFolder & slash & "api.js", tAPIJSON
   
   # Now regenerate the built APIs
   oxtIDERegenerateBuiltAPIs
end oxtIDEInstallAPI

on oxtIDEGoToLCSDictionaryEntry pTag, pType
   oxtIDEGoToDictionaryEntry "livecode_script", pTag, pType
end oxtIDEGoToLCSDictionaryEntry

on oxtIDEGoToDictionaryEntry pLibrary, pTag, pType
   if oxtIDEBrowserWidgetUnavailable() then
      oxtIDEEnsureBrowserDictionary "api"
      oxtIDEGenerateDictionaryHTML "api", pLibrary, pTag, pType
      launch url ("file:" & oxtIDEGetDictionaryUrl("api"))
   else
      send "goToEntry pLibrary, pTag, pType" to stack oxtIDEPaletteToStackName("dictionary") 
   end if
   oxtIDEMessageSend "ideOpenPalette", "dictionary"
end oxtIDEGoToDictionaryEntry

command oxtIDEGoToExtensionAPI pKind
   local tType
   put oxtIDEExtensionProperty(pKind, "type") into tType
   __GoToExtensionAPI pKind, tType
end oxtIDEGoToExtensionAPI

private command __GoToExtensionAPI pKind, pType
   local tName, tLibrary
   put oxtIDEExtensionProperty(pKind, "title") into tName
   put tolower(pKind) into tLibrary
   oxtIDEGoToDictionaryEntry tLibrary, tName, pType
end __GoToExtensionAPI

command oxtIDEGoToWidgetAPI pKind
   __GoToExtensionAPI pKind, "widget"
end oxtIDEGoToWidgetAPI

on oxtIDEGoToObjectAPI pObjectID
   local tType
   put word 1 of pObjectID into tType
   if tType is "widget" then
      oxtIDEGoToWidgetAPI the kind of pObjectID
   else
      oxtIDEGoToDictionaryEntry "livecode_script", tType, "object"
   end if
end oxtIDEGoToObjectAPI

#############
# Properties API
#############

local sLockUpdates, sThrottleTime
private command __LockPropertyUpdates pThrottleTime
   if pThrottleTime is empty then
      put 10 into pThrottleTime
   end if
   put true into sLockUpdates
   put pThrottleTime into sThrottleTime
end __LockPropertyUpdates

private command __UnlockPropertyUpdates
   put false into sLockUpdates
end __UnlockPropertyUpdates

on oxtIDEPropertyLibraryInitialise
   __UnlockPropertyUpdates
end oxtIDEPropertyLibraryInitialise

## Register new listeners for objects
on oxtIDEPropertyRegisterListenerForObject pObject
   if exists(pObject) then
      _internal listen to pObject
   end if
end oxtIDEPropertyRegisterListenerForObject

## Deregister listeners for objects
on oxtIDEPropertyDeregisterListenerForObject pObject
   if exists(pObject) then
      _internal cancel listener for pObject
   end if
end oxtIDEPropertyDeregisterListenerForObject

## Cancel all object listeners
on oxtIDEPropertyCancelAllListeners
   local tOldListeners
   put the revObjectListeners into tOldListeners
   repeat for each line tTarget in tOldListeners
      _internal cancel listener for tTarget
   end repeat
end oxtIDEPropertyCancelAllListeners

local sObjListA
on oxtIDEUnlockPropertyUpdates
   __UnlockPropertyUpdates
   oxtIDESendPropertyChanged the keys of sObjListA
   put empty into sObjListA
end oxtIDEUnlockPropertyUpdates

on oxtIDESendPropertyChanged pObjectList
   repeat for each line tObject in pObjectList
      ideMessageSendWithTrigger "idePropertyChanged", tObject, tObject
   end repeat
end oxtIDESendPropertyChanged

local sPropertyChangedMsgID
on oxtIDEPropertyChanged pObjectList
   if sLockUpdates is true then
      -- Accumulate a list of objects whose property changes were locked
      -- from triggering an ide message.
      repeat for each line tObj in pObjectList
         put true into sObjListA[tObj]
      end repeat  
      
      if "oxtIDEUnlockPropertyUpdates" is in the pendingMessages then
         cancel sPropertyChangedMsgID
      end if
      
      -- Postpone update until sThrottleTime millisecs has passed
      send "oxtIDEUnlockPropertyUpdates" to me in sThrottleTime millisecs
      put the result into sPropertyChangedMsgID
      exit oxtIDEPropertyChanged
   end if
   
   oxtIDESendPropertyChanged pObjectList
end oxtIDEPropertyChanged

on oxtIDEHideProperty pProperty

end oxtIDEHideProperty

on oxtIDEShowProperty pProperty

end oxtIDEShowProperty

function oxtIDEPropertiesInfo pObjectList
   return oxtIDEPropertiesInfoOfSection(pObjectList)
end oxtIDEPropertiesInfo

function __revIDEPropertiesInfoOfSection pObjectList, pSection
   repeat for each line tObject in pObjectList
      if not exists(tObject) then return __revIDEError("Not all objects in the list provided exist")
   end repeat
   
   # Work out the type of the selected objects
   local tObjectTypeList
   put ideObjectTypesFromObjectList(pObjectList) into tObjectTypeList

   # Return this list of all the properties to read for the given type list
   local tProperties
   put __objectPropertiesShared(tObjectTypeList, true, pSection) into tProperties
   
   # Include multiple object properties if required
   if the number of lines in pObjectList > 1 then
      if pSection is empty then
         union tProperties with sClassicObjectPropertiesInfo["com.livecode.interface.MultipleObjects"] recursively
      else
         union tProperties with sClassicObjectPropertiesInfo["com.livecode.interface.MultipleObjects"][pSection] recursively
      end if
   end if
   return tProperties
end __revIDEPropertiesInfoOfSection

function oxtIDEPropertiesInfoOfSection pObjectList, pSection
   local tSharedPropertiesA
   put __revIDEPropertiesInfoOfSection(pObjectList, pSection) into tSharedPropertiesA

   # Return ordered list
   if pSection is empty then
      return __orderPropArray(tSharedPropertiesA, oxtIDEPropertySections())
   else
      -- OXT-Beyond: one section's rows, ordered as that section is in the
      -- whole list (its "grouplist" there). This called __orderPropSection,
      -- a handler no version of the library has, so any call with a section
      -- stopped with "can't find handler". __revIDEPropertiesInfoOfSection
      -- gives the section itself (its "grouplist"), which __orderPropArray
      -- hands __orderPropSubArray for each section of the whole list
      return __orderPropSubArray(tSharedPropertiesA, true)
   end if
end oxtIDEPropertiesInfoOfSection

private on __setPropertyOfObject pObject, pProperty, pValue
   if pProperty is "customProperties" then
      put true into sLockUpdates
   end if
   
   local tProperties
   put __classicObjectProperties(pObject) into tProperties
   
   if tProperties["properties"][pProperty]["setter"] is not empty then
      dispatch tProperties["properties"][pProperty]["setter"] with pObject, pProperty, pValue
   else
      set the pProperty of pObject to pValue
   end if
   
end __setPropertyOfObject

function ideCheckStackName pName
   local tOpenStacksList
   -- tperry, stop the error if I try to pick a name of a stack already in use
   put the openStacks into tOpenStacksList
   if tOpenStacksList contains pName then
      answer error oxtIDELocalise("This stack name is already in use. Please choose a different name.")
      return false
   end if
   if char 1 to 3 of pName is "rev" then
      answer warning oxtIDELocalise("Using rev in the first three characters of a stack name is reserved for use by the OXT-Beyond development environment and advanced users creating Plug-ins. If you use these characters, your stack may not behave as expected.") with oxtIDELocalise("OK") and oxtIDELocalise("Cancel")
      if it is oxtIDELocalise("Cancel") then
         return false
      end if
   end if
   if pName is a number then
      beep
      answer error oxtIDELocalise("You cannot set the name of a stack to a number.")
      return false
   end if
   if pName contains quote then 
      beep
      answer error oxtIDELocalise("The name of the stack cannot contain quotes")
      return false
   end if 
   
   return true
end ideCheckStackName

on oxtIDEPropertySet pObjectList, pProperty, pValue, pLockUpdates
   local tThrottlePropertyChanged
   put false into tThrottlePropertyChanged
   if the number of lines in pObjectList > 1 then
      put true into tThrottlePropertyChanged
   end if
   
   if tThrottlePropertyChanged or pLockUpdates then
      __LockPropertyUpdates 10
   end if
   
   lock screen
   # Set stack edited before property change
   local tStacksListA, tStackShortNamesListA, tStack, tStackName
   repeat for each line tObject in pObjectList
      put oxtIDEStackOfObject(tObject) into tStack
      if not tStacksListA[tStack] then
         put true into tStacksListA[tStack]
         
         # If stack name is changed, use new name when setting edited
         if tStack is tObject and pProperty is "name" then
            
            if not ideCheckStackName(pValue) then
               local tOldName
               put the short name of tStack into tOldName
               set the name of tStack to tOldName
               exit oxtIDEPropertySet
            end if
            
            put pValue into tStackName
         else
            put the short name of tStack into tStackName
         end if
         put true into tStackShortNamesListA[tStackName]
      end if
   end repeat
   
   repeat for each key tStackName in tStackShortNamesListA
      oxtIDESetEdited tStackName
   end repeat
   
   # Multi-object properties require the object list to be passed
   local tMultiObjectSetter
   put sClassicObjectProperties["com.livecode.interface.MultipleObjects"]["properties"][pProperty]["setter"] into tMultiObjectSetter
   if tMultiObjectSetter is not empty then
      dispatch tMultiObjectSetter with pObjectList, pProperty, pValue
   else
      repeat for each line tObject in pObjectList
         __setPropertyOfObject tObject, pProperty, pValue
      end repeat
   end if
   
   unlock screen
end oxtIDEPropertySet

local sStoredPropsA
on oxtIDEPropertyStore pObjectList, pProperty, pValue
   put pValue into sStoredPropsA[pObjectList][pProperty]
end oxtIDEPropertyStore

function oxtIDEPropertyRetrieveStored pObjectList, pProperty
   return sStoredPropsA[pObjectList][pProperty]
end oxtIDEPropertyRetrieveStored

function oxtIDECustomPropertiesGet pObjectID, pProperty
   return __customPropertyValue(pObjectID)
end oxtIDECustomPropertiesGet

on oxtIDECustomPropertiesSet pObject, pProperty, pValue
   local tOldPropertySet
   put the custompropertyset of pObject into tOldPropertySet
   set the custompropertysets of pObject to empty
   if pValue is not empty then
      repeat for each key tKey in pValue
         set the custompropertyset of pObject to tKey
         set the customKeys of pObject to the keys of pValue[tKey]
         set the customProperties of pObject to pValue[tKey]
      end repeat
   else
      set the custompropertyset of pObject to empty
      set the customKeys of pObject to empty
   end if
   set the custompropertyset of pObject to tOldPropertySet
end oxtIDECustomPropertiesSet

private on __populatePropertyArray pObject, pPropertyValues, @xPropertiesA
   repeat for each key tPropertyName in pPropertyValues
      if tPropertyName begins with "effective" then next repeat
      if pPropertyValues["effective" && tPropertyName] is not empty then
         put pPropertyValues["effective" && tPropertyName] into xPropertiesA[tPropertyName]["effective value"][pObject]
      end if
      put pPropertyValues[tPropertyName] into xPropertiesA[tPropertyName]["value"][pObject]
   end repeat
end __populatePropertyArray

private function __revIDEPropertiesOfObjectsWithList pObjectList, pPropertiesList, pSharedProperties
   # Generate a list of the properties we want to retreive
   local tResultA, tNewList
   repeat for each line tLine in pPropertiesList
      if pSharedProperties[tLine] is not empty then
         put tLine & CR after tNewList
      end if
   end repeat
   delete the last char of tNewList

   local tPropertyValues
   repeat for each line tObject in pObjectList
      dispatch function "__readPropertiesOfControl" to tObject with tNewList, tPropertyValues
   end repeat

   return tPropertyValues
end __revIDEPropertiesOfObjectsWithList

private function __revIDEPropertiesOfObjectsInSection pObjectList, pSectionInfoA
   # Generate a list of the properties we want to retreive
   local tPropertyValuesA
   repeat for each line tObject in pObjectList
      dispatch "__readGroupedPropertiesOfControl" to tObject with pSectionInfoA, tPropertyValuesA
   end repeat
   return tPropertyValuesA
end __revIDEPropertiesOfObjectsInSection

function oxtIDEPropertiesOfObjects pObjectList, pPropertyList
   local tSharedProperties
   put oxtIDEPropertiesInfo(pObjectList) into tSharedProperties
   # Error if we didn't get an array back
   if tSharedProperties is not an array then
      return tSharedProperties
   end if

   return __revIDEPropertiesOfObjectsWithList(pObjectList, pPropertyList, tSharedProperties)
end oxtIDEPropertiesOfObjects

function oxtIDEPropertiesOfSection pObjectList, pSection
   local tSharedProperties
   put __revIDEPropertiesInfoOfSection(pObjectList, pSection) into tSharedProperties
   # Error if we didn't get an array back
   if tSharedProperties is not an array then
      return tSharedProperties
   end if

   return __revIDEPropertiesOfObjectsInSection(pObjectList, tSharedProperties["grouplist"])
end oxtIDEPropertiesOfSection

function oxtIDEProperty pObjectList, pProperty
   return revIDEPropertiesOfObjectsWithList(pObjectList, pProperty)
end oxtIDEProperty

on oxtIDEPropertyReset pObjectList, pProperty
end oxtIDEPropertyReset

function oxtIDEPropertySections
	// AL-2015-03-03: [[ Bug 14769 ]] Add 'Table' section to the property inspector
   return "Basic,Stack Files,Data Grid,Contents,Columns,Custom,Table,Colors,Effects,Icons,Position,Text,Advanced,Geometry Manager,Align Controls"
end oxtIDEPropertySections

function oxtIDEPropertySectionNameToIconName pName
   switch pName
      case "basic"
         return "home"
         break
      case "color"
      case "colour"
      case "colors"
      case "colours"
         return "pencil"
         break
      case "image"
      case "icons"
         return "picture"
         break
      case "font"
      case "text"
         return "font"
         break
      case "position"
         return "move"
         break
      case "effects"
      case "effect"
         return "magic"
         break
      case "custom"
         return "database"
         break
	  // AL-2015-03-03: [[ Bug 14769 ]] Add 'Table' section icon for the property inspector
      case "table"
         return "table"
         break
      case "data grid"
         return "list alt"
         break
      case "columns"
         return "columns"
         break
      case "advanced"
         return "cogs"
         break
      case "align controls"
         return "object align left"
      case "geometry manager"
         return "object justify both"
      case "stack files"
         return "files alt"
      case "contents"
         return "list"
      default
         return "remove"
         break
   end switch
end oxtIDEPropertySectionNameToIconName

function oxtIDEPaletteResourcePath pFilename, pTarget
   if pTarget is empty then put the long ID of the target into pTarget
   local tPalettePath
   set the itemdel to slash
   put item 1 to -2 of the filename of oxtIDEStackOfObject(pTarget) into tPalettePath
   if there is not a file tPalettePath & slash  & pFilename then
      return "file not found"
   end if

   return  tPalettePath & slash  & pFilename
end oxtIDEPaletteResourcePath

function oxtIDELastModifiedTimeOfFile pFolder, pFile
   local tDetailedFiles
   oxtIDEPushDefaultFolder pFolder
   put the detailed files into tDetailedFiles
   oxtIDEPopDefaultFolder
   return item 5 of line lineOffset(urlEncode(pFile), tDetailedFiles) of tDetailedFiles
end oxtIDELastModifiedTimeOfFile

function oxtIDELastModifiedTimeOfFilesInFolder pFolder, pRecursive
   local tDetailedFiles, tMax
   oxtIDEPushDefaultFolder pFolder
   put the detailed files into tDetailedFiles
   sort tDetailedFiles descending numeric by item 5 of each
   put item 5 of line 1 of tDetailedFiles into tMax
   if tMax is not a number then put 0 into tMax
   if pRecursive then
      repeat for each line tFolder in the folders
         if tFolder is ".." then next repeat
         put max(oxtIDELastModifiedTimeOfFilesInFolder(pFolder & slash & tFolder, pRecursive), tMax) into tMax
      end repeat
   end if
   oxtIDEPopDefaultFolder
   return tMax
end oxtIDELastModifiedTimeOfFilesInFolder

function oxtIDEExtensionFolders
   local tFoldersA
   put oxtIDESpecialFolderPath("user extensions") into tFoldersA["user"]
   
   local tCount = 0
   repeat for each line tFolder in oxtEnvironmentExtensionsPaths()
      add 1 to tCount
      put tFolder into tFoldersA["ide" && tCount]
   end repeat
   return tFoldersA
end oxtIDEExtensionFolders

function oxtIDEDefaultExtensionIcon pType, pRetina
   switch pType
      case "library"
         if pRetina is true then
            return oxtIDESpecialFolderPath("images") & slash & "extension-library@extra-high.png"
         else
            return oxtIDESpecialFolderPath("images") & slash & "extension-library.png"
         end if
      case "widget"
      default
         if pRetina is true then
            return oxtIDESpecialFolderPath("images") & slash & "extension-widget@extra-high.png"
         else
            return oxtIDESpecialFolderPath("images") & slash & "extension-widget.png"
         end if
   end switch
end oxtIDEDefaultExtensionIcon

function oxtIDEDefaultScript pObject, pHandler
   local tDefaultScript, tType
   put ideObjectTypeFromObject(pObject) into tType
   if oxtIDETypeOfObject(the name of pObject) is "widget" then
      put oxtIDEWidgetDefaultScript(tType) into tDefaultScript
   else
      put oxtIDEClassicObjectDefaultScript(tType) into tDefaultScript
   end if
   
   lock screen
   lock messages
   create invisible stack "revDefaultScriptHolder"
   try
      set the script of it to tDefaultScript
   catch tError
   end try
   local tHandlers
   put the revAvailableHandlers of it into tHandlers
   delete stack "revDefaultScriptHolder"
   local tHandlerStart, tHandlerEnd, tHandlerInfo, tHandlerInfoLine
   set the wholematches to false
   -- Ensure we don't accidentally match a substring by putting
   -- spaces around the handler name
   put lineOffset(" " & pHandler & " ", tHandlers) into tHandlerInfoLine
   put line tHandlerInfoLine of tHandlers into tHandlerInfo
   -- We want to include any comments before the handler declaration
   -- so find the previous handler 
   put word 3 of tHandlerInfo into tHandlerStart
   put word 4 of tHandlerInfo into tHandlerEnd
   repeat while word 1 of line tHandlerStart of tDefaultScript is not empty
      subtract 1 from tHandlerStart
   end repeat
   unlock messages
   unlock screen
   return line tHandlerStart to tHandlerEnd of tDefaultScript
end oxtIDEDefaultScript

function oxtIDEClassicObjectDefaultScript pType
   local tFolder
   put oxtIDESpecialFolderPath("Object Default Scripts") into tFolder
   if there is a stack (tFolder & slash & pType & ".livecodescript") then
      return the script of stack (tFolder & slash & pType & ".livecodescript")
   end if
   return empty
end oxtIDEClassicObjectDefaultScript

function oxtIDEWidgetDefaultScript pKind
   return oxtIDEExtensionProperty(pKind, "defaultScript")
end oxtIDEWidgetDefaultScript

function oxtIDEScriptEditorBehavior pWhich
   local tPathToBehaviors
   put oxtIDESpecialFolderPath("Toolset") & slash & "palettes" & slash & "script editor" & slash & "behaviors" into tPathToBehaviors
   switch pWhich
      case "common editor"
         return tPathToBehaviors & slash & "revsecommoneditorbehavior.livecodescript"
      case "editor"
         return tPathToBehaviors & slash & "revseeditorbehavior.livecodescript"
      case "handlerlist"
         return tPathToBehaviors & slash & "revsehandlerlistbehavior.livecodescript"
      case "menubar"
         return tPathToBehaviors & slash & "revsemenubarbehavior.livecodescript"
      case "scripttabs"
         return tPathToBehaviors & slash & "revsescripttabsbehavior.livecodescript"
      case "toolbar"
         return tPathToBehaviors & slash & "revsetoolbarbehavior.livecodescript"
      case "leftbar"
         return tPathToBehaviors & slash & "revseleftbarbehavior.livecodescript"
      case "variablespane"
         return tPathToBehaviors & slash & "revsevariablespanebehavior.livecodescript"
      case "documentationpane"
         return tPathToBehaviors & slash & "revsedocumentationpanebehavior.livecodescript"
      case "breakpointpane"
         return tPathToBehaviors & slash & "revsebreakpointpanebehavior.livecodescript"
      case "errorspane"
         return tPathToBehaviors & slash & "revseerrorspanebehavior.livecodescript"	
      case "filterfield"
         return tPathToBehaviors & slash & "revsefilterfieldbehavior.livecodescript"
      case "variablescheckbox"
         return tPathToBehaviors & slash & "revsevariablescheckboxbehavior.livecodescript"
      case "stack"
         return tPathToBehaviors & slash & "revsestackbehavior.livecodescript"
      case "utilities"
         return tPathToBehaviors & slash & "revseutilities.livecodescript"
      case "gutter"
         return tPathToBehaviors & slash & "revsegutterbehavior.livecodescript"
      case "interactive find"
         return tPathToBehaviors & slash & "revseinteractivefindbehavior.livecodescript"
      case "variable visualizer"
         return tPathToBehaviors & slash & "revsevariablevisualizerstackbehavior.livecodescript"
      case "edit breakpoint"
         return tPathToBehaviors & slash & "revseeditbreakpointstackbehavior.livecodescript"
      case "error template"
         return tPathToBehaviors & slash & "revseerrortemplatebehavior.livecodescript"
      case "find main card"
         return tPathToBehaviors & slash & "revsefindmaincardbehavior.livecodescript"
      default
         return empty
   end switch
end oxtIDEScriptEditorBehavior

function oxtIDEMessageBoxBehavior pWhich
   local tPathToBehaviors
   put oxtIDESpecialFolderPath("Toolset") & slash & "palettes" & slash & "message box" & slash & "behaviors" into tPathToBehaviors
   switch pWhich
      case "single line message"
         return tPathToBehaviors & slash & "revmessageboxsinglelinemessagebehavior.livecodescript"
      case "single line card"
         return tPathToBehaviors & slash & "revmessageboxsinglelinecardbehavior.livecodescript"
      case "multiple lines message"
         return tPathToBehaviors & slash & "revmessageboxmultiplelinesmessagebehavior.livecodescript"
      case "multiple lines card"
         return tPathToBehaviors & slash & "revmessageboxmultiplelinescardbehavior.livecodescript"
      default
         return empty  
   end switch
end oxtIDEMessageBoxBehavior

on oxtIDEAnswerDialogClosed
   local tPopupSource
   put item 1 of line 1 of the executionContexts into tPopupSource
   ideMessageSend "ideAnswerDialogClosed", tPopupSource
end oxtIDEAnswerDialogClosed

function oxtIDEAbsoluteRectOfPaletteObject pPaletteName, pObjectData
   local tPaletteID
   put the long id of stack oxtIDEPaletteToStackName(pPaletteName) into tPaletteID
   return oxtIDEAbsoluteRectOfObject(tPaletteID, pObjectData)
end oxtIDEAbsoluteRectOfPaletteObject

function oxtIDEAbsoluteRectOfObject pStackID, pObjectData
   dispatch function "absoluteRectOfObject" to stack pStackID with pObjectData
   return the result
end oxtIDEAbsoluteRectOfObject

function oxtIDERelativeRectToAbsolute pRect, pStack
   
   if the short name of pStack begins with oxtIDEScriptEditorPrefix() and the platform is "macos" then
      put item 1 of pRect + the effective left of pStack into item 1 of pRect
      put item 3 of pRect + the effective left of pStack into item 3 of pRect
      
      put item 2 of pRect + the effective top of pStack into item 2 of pRect
      put item 4 of pRect + the effective top of pStack into item 4 of pRect
   else
      put item 1 of pRect + the left of pStack into item 1 of pRect
      put item 3 of pRect + the left of pStack into item 3 of pRect
      
      put item 2 of pRect + the top of pStack into item 2 of pRect
      put item 4 of pRect + the top of pStack into item 4 of pRect
   end if
   return pRect
end oxtIDERelativeRectToAbsolute

on oxtIDEHighlightPaletteObject pPaletteName, pObjectData
   local tPaletteID
   put the long id of stack oxtIDEPaletteToStackName(pPaletteName) into tPaletteID
   oxtIDEHighlightObject tPaletteID, pObjectData
end oxtIDEHighlightPaletteObject

on oxtIDEHighlightObject pStackID, pObjectData
   dispatch "highlightObject" to pStackID with pObjectData
end oxtIDEHighlightObject

#############
# Data grid
#############

constant kResourceStack = "revDataGridLibrary"
constant kTemplateStack = "Data Grid Templates"
constant kDefaultRect = "0,0,300,500"

## pDataGridControl is long id of data grid control (default is "DataGrid" in revDataGridLibrary stack to copy to pStack (short name).
## pTemplateGroupSource is optional.
command AddDataGridToStack pStack, pRect, pDataGridControl, pTemplateGroupSource, @rGroupId
   if there is not a stack pStack then put the short name of the topstack into pStack
   if pRect is not a rect then put kDefaultRect into pRect
   if there is not a pDataGridControl then put the long id of group "DataGrid" of group "Templates" of stack kResourceStack into pDataGridControl

   local theError
   ConfirmPresenceOfTemplateStack pStack
   put the result into theError

   if theError is empty then
      local theDataGridGroup
      copy pDataGridControl to stack pStack
      put it into theDataGridGroup
      set the rect of theDataGridGroup to pRect

      if pTemplateGroupSource is empty and pStack is not "revDragControl" then
         CreateTemplateForControl pStack
         put the result into pTemplateGroupSource
      end if

      set the visible of theDataGridGroup to true
      ## behaviors are already set in templates
      -- set the parentscript of theDataGridGroup to the long id of button id 1005 of stack kResourceStack
      -- set the parentscript of button "TrackDragDrop" of theDataGridGroup to the long id of button id 1006 of stack kResourceStack

      set the dgProps["record template"] of theDataGridGroup to pTemplateGroupSource
      send "ResetControl" to theDataGridGroup
   end if

   put theDataGridGroup into rGroupId
   return theError
end AddDataGridToStack

## Assumes resource stack already exists
command ConfirmPresenceOfTemplateStack pStack
   -----
   local theLineNo
   local theSubstack, tStackName
   local tUnique
   -----

   local theMainStack
   put the mainstack of stack pStack into theMainStack

   local i
   repeat for each line theSubstack in the substacks of stack theMainStack
      add 1 to i
      if theSubstack begins with kTemplateStack then
         put i into theLineNo
         exit repeat
      end if
   end repeat

   -- put the executioncontexts
   -- answer pStack & cr & theLineNo

   local msgsAreLocked
   put the lockmessages into msgsAreLocked
   lock messages

   if theLineNo < 1 then
      lock screen

      put the milliseconds into tUnique
      put kTemplateStack && tUnique into tStackName
      set the topleft of the templatestack to -1000,-1000
      create stack tStackName
      reset the templatestack
      close stack tStackName
      set the mainstack of stack tStackName to the mainstack of stack pStack

      set the width of stack tStackName to 600
      set the height of stack tStackName to 400
      set the topleft of stack tStackName to 180,180

      unlock screen

   else
      put line theLineNo of the substacks of stack theMainStack into tStackName
   end if

   local theRestoreStack
   put the defaultstack into theRestoreStack
   set the defaultstack to tStackName

   ## Make sure we have an instructions background
   if there is not a background "_DataGridTemplateInstructions_" of stack tStackName then
      copy group "_DataGridTemplateInstructions_" of stack kResourceStack to card 1 of stack tStackName
      -- MW-2011-03-16: Make sure the instructions is actually a background.
      set the backgroundBehavior of group "_DataGridTemplateInstructions_" of card 1 of stack tStackName to true
   end if

   ## Make sure it appears on every card
   repeat with i = 1 to the number of cards of stack tStackName
      if there is not a group "_DataGridTemplateInstructions_" of card i of stack tStackName then
         place background "_DataGridTemplateInstructions_" onto card i
         set the bottomleft of group "_DataGridTemplateInstructions_" of card i to 0, the height of card i
      end if
   end repeat

   set the defaultstack to theRestoreStack

   set the lockmessages to msgsAreLocked

   return empty
end ConfirmPresenceOfTemplateStack


## Assumes presence of template stack in memory
command CreateTemplateForControl pStack
   -----
   local theLineNo
   local theSubstack, tStackName
   local theTemplateGroup
   local tRestore
   -----
   put the defaultstack into tRestore
   lock screen

   local msgsAreLocked
   put the lockmessages into msgsAreLocked
   lock messages

   local theMainStack
   put the mainstack of stack pStack into theMainStack

   local i
   repeat for each line theSubstack in the substacks of stack theMainStack
      add 1 to i
      if theSubstack begins with kTemplateStack then
         put i into theLineNo
         exit repeat
      end if
   end repeat
   put line theLineNo of (the substacks of stack theMainStack) into tStackName

   set the topleft of stack tStackname to -1000,-1000
   hide stack tStackName
   toplevel stack tStackName
   set the defaultstack to tStackName
   if the number of controls on this card > 0 then
      create card
   end if

   copy group "Default Row Template" of group "Templates" of stack kResourceStack to the current card of the defaultstack
   put it into theTemplateGroup
   set the name of theTemplateGroup to "Row Template"
   set the topleft of theTemplateGroup to 0,0

   create button "Behavior Script"
   set the visible of it to false

   set the script of it to the uDefaultScript of button "Default Script" of stack kResourceStack

   set the parentscript of theTemplateGroup to it

   ## Provide instructions
   set the bottomleft of group "_DataGridTemplateInstructions_" of card 1 to the bottomleft of the current card of the defaultstack

   close stack tStackName
   show stack tStackName
   set the topleft of stack tStackName to 180,180

   set the defaultstack to tRestore

   set the lockmessages to msgsAreLocked
   unlock screen

   return theTemplateGroup
end CreateTemplateForControl

on oxtIDEDataGridAction pObj, pProperty
   switch pProperty 
      case "row template"
         local tTemplate
         put the dgProps["row template"] of pObj into tTemplate
         set the itemdel to "card"
         local tCard
         put "card" && item 2 to -1 of tTemplate into tCard
         if exists(tCard) then
            go tCard
         end if
         break
      case "refresh"
         dispatch "ResetList" to pObj
         break
   end switch
end oxtIDEDataGridAction

local sFirstRowHeaders
on oxtIDESetDataGridProperty pObj, pProperty, pValue
   switch pProperty 
      case "text"
         if sFirstRowHeaders[pObj] then
            set the dgText[true] of pObj to pValue
         else
            set the dgText of pObj to pValue
         end if
         break
      case "first row header"
         local tText
         if sFirstRowHeaders[pObj] then
            put the dgText[true] of pObj into tText
         else
            put the dgText of pObj into tText
         end if
         put pValue into sFirstRowHeaders[pObj]
         oxtIDESetDataGridProperty pObj, "text", tText
         break
      default
         set the dgProps[pProperty] of pObj to pValue
         break
   end switch
end oxtIDESetDataGridProperty

private function __DataGridTextProperty pObject, pProperty, @rEffective
   local tRealProperty
   switch pProperty
      case "text font"
      case "header text font"
         put "textFont" into tRealProperty
         break
      case "text size"
      case "header text size"
         put "textSize" into tRealProperty
         break
      case "text style"
      case "header text style"
         put "textStyle" into tRealProperty
         break
   end switch
   local tValue
   put the dgProps[pProperty] of pObject into tValue
   if tValue is empty then
      put the effective tRealProperty of pObject into tValue
      put true into rEffective
   end if
   return tValue
end __DataGridTextProperty

function oxtIDEGetDataGridProperty pObject, pProperty, @rEffective
   switch pProperty 
      case "row behavior"
         local tTemplate
         put the dgProps["row template"] of pObject into tTemplate
         set the itemdel to "card"
         return "button" && quote & "Behavior Script" & quote && "card" && item 2 to -1 of tTemplate
         break
      case "text"
         if sFirstRowHeaders[pObject] then
            return the dgText[true] of pObject
         else
            return the dgText of pObject
         end if
         break
      case "first row header"
         return sFirstRowHeaders[pObject] is true
         break
      case "text font"
      case "text size"
      case "text style"
      case "header text font"
      case "header text size"
      case "header text style"
         return __DataGridTextProperty(pObject, pProperty, rEffective)
      case "header background color"
      case "header background hilite color"
         -- Special case these as their default values are two-color gradients
         local tColor
         put the dgProps[pProperty] of pObject into tColor
         if the number of lines in tColor is 2 then
            put true into rEffective
            return line 1 of tColor
         end if
         return tColor
      default
         return the dgProps[pProperty] of pObject
         break
   end switch
end oxtIDEGetDataGridProperty

local sCurrentColumn
on oxtIDESetDataGridColumns pObject, pProperty, pValue
   local tColumns, tCurrentColumn
   repeat with x = 1 to the number of elements in pValue
      if tColumns is empty then
         put pValue[x]["name"] into tColumns
      else
         put return & pValue[x]["name"] after tColumns
      end if
      
      if pValue[x]["current"] then
         put pValue[x]["name"] into tCurrentColumn
      end if
   end repeat
   if tCurrentColumn is empty then
      put pValue[1]["name"] into tCurrentColumn
   end if
   put tCurrentColumn into sCurrentColumn
   
   set the dgProps["columns"] of pObject to tColumns
end oxtIDESetDataGridColumns

function oxtIDEGetDataGridColumns pObject, pProperty
   local tArray, tColumns, tCount
   put the dgProps["columns"] of pObject into tColumns
   repeat for each line tColumn in tColumns
      add 1 to tCount
      if tColumn is sCurrentColumn then
         put true into tArray[tCount]["current"]
      end if
      put tColumn into tArray[tCount]["name"]
   end repeat
   return tArray
end oxtIDEGetDataGridColumns

on oxtIDESetDataGridColumnProperty pObject, pProperty, pValue
   if sCurrentColumn is empty then
      exit oxtIDESetDataGridColumnProperty
   end if
   
   switch pProperty
      case "column name"
         set the dgColumnName[sCurrentColumn] of pObject to pValue
         break
      case "column label"
         set the dgColumnLabel[sCurrentColumn] of pObject to pValue
         break
      case "column visible"
         set the dgColumnIsVisible[sCurrentColumn] of pObject to pValue
         break
      case "column width"
         set the dgColumnWidth[sCurrentColumn] of pObject to pValue
         break
      case "column min width"
         set the dgColumnMinWidth[sCurrentColumn] of pObject to pValue
         break
      case "column max width"
         set the dgColumnMaxWidth[sCurrentColumn] of pObject to pValue
         break
      case "column align"
         set the dgColumnAlignment[sCurrentColumn] of pObject to pValue
         break
      case "sort by column"
         if pValue then
            set the dgProps["sort by column"] of pObject to sCurrentColumn
         else if the dgProps["sort by column"] of pObject is sCurrentColumn then
            set the dgProps["sort by column"] of pObject to empty
         end if
         break
      case "column drag to resize"
         set the dgColumnIsResizable[sCurrentColumn] of pObject to pValue
         break
      case "column sort direction"
         set the dgColumnSortDirection[sCurrentColumn] of pObject to pValue
         break
      case "column sort type"
         set the dgColumnSortType[sCurrentColumn] of pObject to pValue
         break
      case "column case sensitive"
         set the dgColumnSortIsCaseSensitive[sCurrentColumn] of pObject to pValue
         break
      case "column behavior"
         oxtIDENewDataGridColumnBehavior pObject
         break
   end switch
   oxtIDEPropertyChanged pObject
end oxtIDESetDataGridColumnProperty

function oxtIDEGetDataGridColumnProperty pObject, pProperty
   switch pProperty
      case "column name"
         return sCurrentColumn
         break
      case "column label"
         return the dgColumnLabel[sCurrentColumn] of pObject
         break
      case "column visible"
         return the dgColumnIsVisible[sCurrentColumn] of pObject is not false
         break
      case "column width"
         return the dgColumnWidth[sCurrentColumn] of pObject
         break
      case "column min width"
         return the dgColumnMinWidth[sCurrentColumn] of pObject
         break
      case "column max width"
         return the dgColumnMaxWidth[sCurrentColumn] of pObject
         break
      case "column align"
         local tAlign
         put the dgColumnAlignment[sCurrentColumn] of pObject into tAlign
         if tAlign is empty then
            put "left" into tAlign
         end if
         return tAlign
         break
      case "sort by column"
         return the dgProps["sort by column"] of pObject is sCurrentColumn
         break
      case "column drag to resize"
         return the dgColumnIsResizable[sCurrentColumn] of pObject is not false
         break
      case "column case sensitive"
         return the dgColumnSortIsCaseSensitive[sCurrentColumn] of pObject is true
         break
      case "column sort direction"
         local tSortDir
         put the dgColumnSortDirection[sCurrentColumn] of pObject into tSortDir
         if tSortDir is empty then
            put "ascending" into tSortDir
         end if
         return tSortDir
         break
      case "column sort type"
         local tSortType
         put the dgColumnSortType[sCurrentColumn] of pObject into tSortType
         if tSortType is empty then
            put "text" into tSortType
         end if
         return tSortType
         break
      case "column behavior"
         return the dgColumnTemplate[sCurrentColumn] of pObject
         break
   end switch
end oxtIDEGetDataGridColumnProperty

command oxtIDENewDataGridColumnBehavior pObject
   local tDefault
   put the defaultStack into tDefault
   
   local tTemplate, tTemplateCard, tStackWord
   put the dgProps["row template"] of pObject into tTemplate
   put wordoffset("card",tTemplate) into tStackWord
   put word tStackWord to -1 of tTemplate into tTemplateCard
   reset the templateButton
   set the visible of the templateButton to false
   set the width of the templateButton to 140
   
   local tTopLeft
   put the topLeft of last group of tTemplateCard into tTopLeft
   add 100 to item 1 of tTopLeft
   
   local tGroupRef
   copy group "default column template" of stack "revdatagridlibrary" to tTemplate
   put it into tGroupRef
   set the name of tGroupRef to sCurrentColumn
   set the topLeft of tGroupRef to tTopLeft
   put sCurrentColumn into field 1 of tGroupRef
   
   local tStack
   put the long id of the owner of tTemplate into tStack
   set the name of the templateButton to sCurrentColumn && "Behavior"
   go inv stack tTemplateCard
   put wordoffset("stack",tTemplate) into tStackWord
   put word tStackWord to -1 of tTemplate into tTemplate
   set the title of stack tTemplate to "Editing template"
   set the defaultStack to tTemplate
   local tOpen
   put the mode of stack tTemplate is not 0 into tOpen
   lock messages
   local tButton
   put the number of card buttons into tButton
   if tButton is 0 then
      put 4,200 into tTopLeft
   else
      put the topLeft of btn tButton of this card into tTopLeft
      add 40 to item 2 of tTopLeft
   end if
   set the topLeft of the templateButton to tTopLeft
   local tButtonRef
   create button
   put it into tButtonRef
   set the script of tButtonRef to the uDefaultScript of button "Default Column Script" of stack "revDataGridLibrary"
   set the parentScript of tGroupRef to it
   reset the templateGroup
   reset the templateButton
   if not tOpen then close stack tTemplate
   show stack tTemplate
   set the defaultStack to tDefault
   unlock messages
   
   send "resetList" to pObject
end oxtIDENewDataGridColumnBehavior

on oxtIDESetTableProperty pObject, pProperty, pValue
   local tWasTableObject
   put the cREVGeneral["table"] of pObject into tWasTableObject
   switch pProperty
      case "celledit"
         set the cRevTable[pProperty] of pObject to pValue
         if tWasTableObject then
         set the locktext of pObject to pValue
         end if
         break
      case "basicTableObject"
         set the cREVGeneral["table"] of pObject to pValue
         if pValue then
            local tReturned
            put the cREVDatabase["returnedview"] of pObject into tReturned
            if tReturned is not empty then
               set the cREVTable["currentview"] of pObject to tReturned
            else
               set the cREVTable["currentview"] of pObject to the text of pObject
            end if
         end if
         
         # Only change the contents if this was a table or is becoming one
         if pValue or tWasTableObject then
         oxtDisplayFormattedData pObject
         end if
         
         if pValue then
            set the vScrollbar of pObject to true
         end if
         break
      case "cellformat"
      case "maxColumnCount"
         set the cRevTable[pProperty] of pObject to pValue
         break
   end switch
end oxtIDESetTableProperty

function oxtIDEGetTableProperty pObject, pProperty
   switch pProperty
      case "basicTableObject"
         return the cREVGeneral["table"] of pObject
         break
      case "cellformat"
      case "celledit"
      case "maxColumnCount"
         return the cRevTable[pProperty] of pObject
         break
   end switch
end oxtIDEGetTableProperty


constant kGradientSetOrder = "type,ramp,quality,repeat,mirror,wrap"
on oxtIDESetGradientProperty pObject, pProperty, pValue
   local tOldValue
   put the pProperty of pObject into tOldValue
   
   if tOldValue is empty or pValue is empty then
      set the pProperty of pObject to pValue
      exit oxtIDESetGradientProperty
   end if
   
   # Find out which keys have changed
   local tChanged
   repeat for each item tKey in kGradientSetOrder
      if pValue[tKey] is empty then
         next repeat
      end if
      if pValue[tKey] is not tOldValue[tKey] then
         if tChanged is empty then
            put tKey into tChanged
         else
            put return & tKey after tChanged
         end if
      end if
   end repeat
   
   # Avoid overwriting primary and secondary gradient props
   # by setting array prop values one by one
   local tLast
   put line -1 of tChanged into tLast
   lock messages
   repeat for each line tKey in tChanged
      if tKey is tLast then
         unlock messages
      end if
      switch pProperty
         case "fillGradient"
            set the fillgradient[tKey] of pObject to pValue[tKey]
            break
         case "strokeGradient"
            set the strokeGradient[tKey] of pObject to pValue[tKey]
            break
      end switch
   end repeat
end oxtIDESetGradientProperty

private function __resolveStackFilePath pBasePath, pOtherPath
   set the itemdelimiter to "/"
   put __resolveRelativeFilenameReference(pOtherPath, item 1 to -2 of pBasePath) into pOtherPath
   
   -- At this point pOtherPath should be absolute, so if its
   -- (component-wise) prefix is pBasePath we relativize again.
   local tBasePathFolder
   put item 1 to -2 of pBasePath into tBasePathFolder
   put __makePathRelative(pOtherPath, tBasePathFolder) into pOtherPath
   
   return pOtherPath
end __resolveStackFilePath

private function __resolveRelativeFilenameReference pFilename, pRootFolder
   local tNewFilename
   
   set the itemdelimiter to "/"
   
   if not (pFilename begins with "../") then
      if pFilename begins with "/" or item 1 of pFilename contains ":" then
         return pFilename
      else
         return pRootFolder & "/" & pFilename
      end if
   end if
   
   put pFilename into tNewFilename
   
   repeat while tNewFilename begins with "../"
      if pRootFolder is empty then
         return "out of bounds" for error
      else
         delete the last item of pRootFolder
         delete char 1 to 3 of tNewFilename
      end if
   end repeat
   
   if tNewFilename is empty then
      return pRootFolder for value
   else
      return pRootFolder & "/" & tNewFilename for value
   end if
end __resolveRelativeFilenameReference

private function __makePathRelative pFilename, pRootFolder
   local tIndex
   local tMatchCount = 0
   local tNonMatchCount =0

   # Normalize
   if char 1 of pFilename is slash then delete char 1 of pFilename
   if char 1 of pRootFolder is slash then delete char 1 of pRootFolder
   if the last char of pFilename is slash then delete the last char of pFilename
   if the last char of pRootFolder is slash then delete the last char of pRootFolder
   set the itemdelimiter to slash

   if pFilename is empty then return empty
   if pRootFolder is empty then return pFilename

   # Is pFilename a child directory of pRootFolder?
   if pRootFolder is item 1 to (the number of items of pRootFolder) of pFilename then
      delete char 1 to length(pRootFolder) + 1 of pFilename
   else if pFilename is char 1 to length(pFilename) of pRootFolder then
      delete char 1 to length(pFilename) + 1 of pRootFolder
      put empty into pFilename
      repeat with tIndex = 1 to the number of items of pRootFolder
         put "../" after pFilename
      end repeat
   else
      # determine where paths diverge
      repeat with tIndex = 1 to the number of items of pFilename
         if item tIndex of pFilename is not item tIndex of pRootFolder then
            put tIndex - 1 into tMatchCount
            put the number of items of pRootFolder - tIndex + 1 into tNonMatchCount
            exit repeat
         end if
      end repeat

      if tMatchCount > 0 then
         delete item 1 to tMatchCount of pFilename
      end if

      repeat with tIndex = 1 to tNonMatchCount
         put "../" before pFilename
      end repeat
   end if

   return pFilename
end __makePathRelative

command oxtIDESetStackFilesProperty pObject, pProperty, pValue
   local tProcessedValue
   put empty into tProcessedValue
   
   -- If the stack in question has a filename then we process.
   local tBaseFilename
   put the effective filename of pObject into tBaseFilename
   if tBaseFilename is not empty then
      repeat for each line tEntry in pValue
         local tStackName, tStackPath
         put item 1 of tEntry into tStackName
         put item 2 to -1 of tEntry into tStackPath
         
         -- Attempt to resolve the referenced stack's path relative to
         -- the base path. This will have no effect if the stack path cannot
         -- be resolved.
         local tResolvedStackPath
         put __resolveStackFilePath(tBaseFilename, tStackPath) into tStackPath
         
         put tStackName & comma & tStackPath & return after tProcessedValue
      end repeat
      delete the last char of tProcessedValue
   else
      put pValue into tProcessedValue
   end if
   
   -- Set the stackFile property to the processed stackFile list
   set the stackFiles of pObject to tProcessedValue
end oxtIDESetStackFilesProperty

local sResizeA
command oxtIDESetRectProperty pObject, pProperty, pValue
   switch pProperty
      case "width"
         if pValue is "fit" then
            set the width of pObject to the formattedwidth of pObject
         else if pValue is a number then
            set the width of pObject to pValue
         end if
         break
      case "height"
         if pValue is "fit" then
            set the height of pObject to the formattedheight of pObject
         else if pValue is a number then
            set the height of pObject to pValue
         end if
         break
      case "resize"
         put pValue into sResizeA[pObject]
         break
      case "left"
         if sResizeA[pObject] then
            set the width of pObject to (the width of pObject + the left of pObject - pValue)
         end if
         set the left of pObject to pValue
         break
      case "right"
         if sResizeA[pObject] then
            set the width of pObject to (the width of pObject + pValue - the right of pObject)
         end if
         set the right of pObject to pValue
         break
      case "top"
         if sResizeA[pObject] then
            set the height of pObject to (the height of pObject + the top of pObject - pValue)
         end if
         set the top of pObject to pValue
         break
      case "bottom"
         if sResizeA[pObject] then
            set the height of pObject to (the height of pObject + pValue - the bottom of pObject)
         end if
         set the bottom of pObject to pValue
         break
   end switch
end oxtIDESetRectProperty

function oxtIDEGetRectProperty pObject, pProperty
   switch pProperty
      case "resize"
         return sResizeA[pObject]
   end switch
end oxtIDEGetRectProperty

-- OXT-Beyond: a field's Scrollbar width in the Inspector, 12 or Standard.
-- The engine takes a field's scrollbar width of 16 or 20 as the standard
-- width of the look it draws in: 16 on macOS, and on Windows and in the
-- web IDE (the Windows look takes the 2-point border off both sides of a
-- field's 20-point scrollbar when it first lays it out,
-- MCScrollbar::setborderwidth), the GTK theme's on Linux (13 with
-- Adwaita), and 20 in the Motif and Macintosh looks, which the engine
-- draws itself. A field opened with either one gets the standard width
-- (MCScrollbar::open, MCField::setsbrects), and a field whose scrollbar is
-- 16 or 20 wide keeps its width when it is set to the other (on Linux it
-- takes the theme's). So the Inspector's 16 and 20 were one width, and
-- choosing the other did nothing: on macOS (openxtalk.org,
-- October 2026) and on Windows 20 went back to 16, and on Linux both gave
-- 13, or stuck until the stack was opened again. Standard sets 12, then
-- the look's 16 or 20, then the other one, which the engine turns into the
-- standard width as it does when the stack is opened, so the field shows
-- the width it will have then. A field with no scrollbar keeps what it is
-- set to, so it gets the look's 16 or 20 back, which it turns into the
-- standard width when it shows a scrollbar. Any other value is set as a
-- script sets it.
command oxtIDESetScrollbarWidthProperty pObject, pProperty, pValue
   local tStandard, tOther
   if pValue is not "standard" then
      set the scrollbarWidth of pObject to pValue
      exit oxtIDESetScrollbarWidthProperty
   end if
   if the lookAndFeel is "Motif" or the lookAndFeel is "Macintosh" then
      put 20 into tStandard
      put 16 into tOther
   else
      put 16 into tStandard
      put 20 into tOther
   end if
   set the scrollbarWidth of pObject to 12
   set the scrollbarWidth of pObject to tStandard
   set the scrollbarWidth of pObject to tOther
   if the scrollbarWidth of pObject is tOther then
      set the scrollbarWidth of pObject to tStandard
   end if
end oxtIDESetScrollbarWidthProperty

-- The Inspector's Orientation of a scrollbar (a slider and a progress bar
-- are scrollbars too). The engine has no setter for it: a scrollbar is
-- horizontal when it is wider than it is tall, and vertical otherwise, as
-- it reads its rect when it is drawn (scrollbardraw.cpp). So the Inspector
-- showed it read only, and the only way to turn a scrollbar round was to
-- drag its handles (TerryL, openxtalk.org p=25821). Choosing the other
-- orientation swaps its width and height about its centre; a square one,
-- which is vertical, is made a pixel wider to turn horizontal. Choosing the
-- orientation it has changes nothing, and so does a value that is neither.
-- An object that is not a scrollbar has its orientation set as a script
-- sets it.
--
-- The Inspector reads the orientation through
-- oxtIDEGetScrollbarOrientationProperty, from the rect as the engine works
-- it out, because the orientation property catches up only when the
-- scrollbar is next drawn: on macOS that is after the script has finished,
-- so straight after a change the Inspector would show the old one.
function oxtIDEGetScrollbarOrientationProperty pObject, pProperty
   if word 1 of the name of pObject is not "scrollbar" then
      return the pProperty of pObject
   end if
   if the width of pObject > the height of pObject then
      return "horizontal"
   end if
   return "vertical"
end oxtIDEGetScrollbarOrientationProperty

command oxtIDESetScrollbarOrientationProperty pObject, pProperty, pValue
   local tWidth, tHeight, tLoc
   if word 1 of the name of pObject is not "scrollbar" then
      set the pProperty of pObject to pValue
      exit oxtIDESetScrollbarOrientationProperty
   end if
   if pValue is not among the items of "horizontal,vertical" then
      exit oxtIDESetScrollbarOrientationProperty
   end if
   put the width of pObject into tWidth
   put the height of pObject into tHeight
   if (pValue is "horizontal") is (tWidth > tHeight) then
      exit oxtIDESetScrollbarOrientationProperty
   end if
   put the loc of pObject into tLoc
   lock screen
   if tWidth = tHeight then
      set the width of pObject to tWidth + 1
   else
      set the width of pObject to tHeight
      set the height of pObject to tWidth
   end if
   set the loc of pObject to tLoc
   unlock screen
end oxtIDESetScrollbarOrientationProperty

command oxtIDESetImageFilename pObjectID, pProperty, pFilename
   if oxtIDEGetPreference("cImageFileRelative") is not false then
      local tStackPath, tFilePath
      set the itemDelimiter to "/"
      put item 1 to -2 of the filename of stack oxtTargetStack(pObjectID) into tStackPath
      if tStackPath is not empty then
         put oxtCalculateRelativePath(tStackPath, pFilename) into tFilePath
         if tFilePath begins with "./" then delete char 1 to 2 of tFilePath
         if tFilePath ends with pFilename then
            --full path contained in relative path, likely a different volume
            --in any case, need to return absolute path
         else if there is a file (tStackPath & slash & tFilePath) then
            put tFilePath into pFilename
         end if
      end if
   end if
   set the filename of pObjectID to pFilename
end oxtIDESetImageFilename

#############
# Standalone Settings
#############

on oxtIDEStandaloneSettingsForStack pStackID
   send "revStandaloneSettings" && quote & the short name of pStackID & quote to stack "revStandaloneSettings"
end oxtIDEStandaloneSettingsForStack

private function __standaloneSettingsInfoFilename
   return "standaloneSettings.tsv"
end __standaloneSettingsInfoFilename

function oxtIDEStandaloneSettings pStack, pSection
   local tInfo
   put oxtIDEStandaloneSettingsInfoOfSection(pSection) into tInfo
   
   return __revIDEStandaloneSettingsOfStackForExtension(pStack, tInfo)
end oxtIDEStandaloneSettings

function oxtIDEStandaloneSettingsInfoOfSection pSection
   local tStandaloneDefinitionsPath
   put oxtIDESpecialFolderPath("Standalone Settings Definitions") into tStandaloneDefinitionsPath
   
   local tInfoA
   put __propertyDataFromInfoFile(tStandaloneDefinitionsPath & slash & __standaloneSettingsInfoFilename()) into tInfoA
   
   local tOrganisedA
   put __organisePropertyInfo(tInfoA) into tOrganisedA
   
   return __orderPropSubArray(tOrganisedA[pSection], true)
end oxtIDEStandaloneSettingsInfoOfSection

function oxtIDEStandaloneSettingsInfoOfExtension pKind
   local tInfoA
   put oxtIDEExtensionStandaloneSettingsInfo(pKind, true) into tInfoA
   
   local tSectionList
   -- At the moment all per-extension standalone settings are in
   -- the 'basic' section
   put __orderPropArray(tInfoA, "Basic") into tSectionList
   return tSectionList[1]["grouplist"]
end oxtIDEStandaloneSettingsInfoOfExtension

function oxtIDEStandaloneSettingsOfExtension pStack, pKind
   local tInfoA
   put oxtIDEStandaloneSettingsInfoOfExtension(pKind) into tInfoA
   
   return __revIDEStandaloneSettingsOfStackForExtension(pStack, tInfoA, pKind)
end oxtIDEStandaloneSettingsOfExtension

private function __revIDEStandaloneSettingsOfStackForExtension pStack, pInfoA, pExtension
   local tSettings
   if pExtension is not empty then
      put the cRevStandaloneSettings[pExtension] of pStack into tSettings
   else
      put the customProperties["cRevStandaloneSettings"] of pStack into tSettings
   end if
   
   local tPropsA, tPropName
   set the itemdelimiter to ";"
   repeat for each element tGroup in pInfoA
      repeat for each element tProp in tGroup["proplist"]
         put tProp["property_name"] into tPropName
         put tProp into tPropsA[tGroup["label"]][tPropName]
         if the number of items in tPropName > 1 then
            repeat for each item tRealProp in tPropName
               put tSettings[tRealProp] into \
                     tPropsA[tGroup["label"]][tPropName]["value"][pStack][tRealProp]
            end repeat
         else
            put tSettings[tPropName] into \
                  tPropsA[tGroup["label"]][tPropName]["value"][pStack]
         end if
      end repeat
   end repeat
   return tPropsA
end __revIDEStandaloneSettingsOfStackForExtension

function oxtIDEStandaloneSettingsInfo
   local tStandaloneDefinitionsPath
   put oxtIDESpecialFolderPath("Standalone Settings Definitions") into tStandaloneDefinitionsPath

   local tInfoA
   put __propertyDataFromInfoFile(tStandaloneDefinitionsPath & slash & __standaloneSettingsInfoFilename()) into tInfoA

   return __orderPropArray(__organisePropertyInfo(tInfoA), oxtIDEStandaloneSections())
end oxtIDEStandaloneSettingsInfo

on oxtIDEStandaloneSettingsSet pStack, pProperty, pValue
   set the cRevStandaloneSettings[pProperty] of pStack to pValue
end oxtIDEStandaloneSettingsSet

function oxtIDEStandaloneSections
	// AL-2015-03-03: [[ Bug 14769 ]] Add 'Table' section to the property inspector
   return "General,Stacks,Copy Files,Mac,Windows,Linux,iOS,Android,Bug Reports"
end oxtIDEStandaloneSections

function oxtIDEStandaloneSectionNameToIconName pName
   switch pName
      default
         return "remove"
         break
   end switch
end oxtIDEStandaloneSectionNameToIconName

on oxtIDEOpenStack pFilePath
   local tError, tStackName
   
   if there is not a file pFilePath then return __revIDEError("Specified file does not exist")

   put empty into tError
   set the cursor to watch
   go stack pFilePath
   if the result is not empty then
      put the result into tError
   end if
   if tError is not empty then
      answer error "There was a problem opening stack:" && pFilePath & cr & tError
      set the cursor to 1
   else
      oxtIDEAddRecentStack pFilePath
      
      # AL-2015-06-09: [[ Bug 14831 ]] If stack is script only, open in script editor
      if the scriptOnly of stack pFilePath then
         oxtIDEEditScriptOfObject the long id of stack pFilePath
      end if
   end if
end oxtIDEOpenStack

on oxtIDEHelpKeyPressed
   --send "menuPick" && quote & "Help Contents" & quote to btn "Help" of stack "revMenuBar"
end oxtIDEHelpKeyPressed

on oxtIDETogglePaletteView
   global gRevPalettes
   local tOpenStacks
   put the openStacks into tOpenStacks
   lock screen
   if gREVPalettes is empty then
      repeat for each line tStack in tOpenStacks
         if tStack is oxtIDEPaletteToStackName("menubar") or not oxtIDEStackNameIsIDEStack(tStack) then next repeat
         if the mode of stack tStack is 4 and the visible of stack tStack then
            hide stack tStack
            put tStack & comma & lineOffset(tStack, tOpenStacks) & return after gREVPalettes
         end if
      end repeat
      delete last char of gREVPalettes
   else
      sort lines of gREVPalettes descending by item 2 of each
      lock messages
      repeat for each line tPaletteName in gREVPalettes
         local tPalette
         put item 1 of tPaletteName into tPalette
         if the mode of stack tPalette is 4 and not the visible of stack tPalette then
            show stack tPalette
         else if the platform is not in "MacOS,Win32" and the mode of stack tPalette is 0 then
            show stack tPalette
            palette tPalette
            lock messages
         end if
      end repeat
      put empty into gREVPalettes
   end if
   unlock screen
end oxtIDETogglePaletteView

/**
Lists the plugin stacks of the IDE.

Example:
put oxtIDEGetAllPlugins() -- the plugin stacks, one per line

Returns: The full paths of the stacks in the plugins folders of the IDE and
of the user, and in the development plugins folder when there is one, one
per line.

References: oxtIDEPlugins (function)
*/
function oxtIDEGetAllPlugins
   local tUserPlugins
   put oxtAbsoluteFolderListing(oxtEnvironmentUserPluginsPath()) into tUserPlugins
   
   local tEnvironmentPlugins
   put oxtAbsoluteFolderListing(oxtEnvironmentPluginsPath()) into tEnvironmentPlugins
   
   local tFinal
   put oxtCombineFilePaths(tUserPlugins,tEnvironmentPlugins) into tFinal
   
   local tDevelopmentPlugins
   put oxtAbsoluteFolderListing(oxtEnvironmentDevelopmentPluginsPath()) into tDevelopmentPlugins
   
   if tDevelopmentPlugins is not empty then
      put oxtCombineFilePaths(tFinal,tDevelopmentPlugins) into tFinal
   end if
   return tFinal
end oxtIDEGetAllPlugins
   
on oxtIDEPopupContextualMenu pTargets
   dispatch "oxtMenubarPopupContextualMenu" to stack oxtIDEPaletteToStackName("menubar") with pTargets
end oxtIDEPopupContextualMenu

local sPluginsA
on oxtIDEUpdatePlugins
   global gREVStartupList, gREVShutdownlist, gREVDontLoadMenus
   
   local tFinal
   put oxtIDEGetAllPlugins() into tFinal
   
   put empty into gREVStartupList
   put empty into gREVShutdownList
   
   local tPluginsA, tName
   -- OXT-Beyond: what was in memory before stays there: a stack that is
   -- closed can have changes that are not saved yet
   local tLoaded
   put the mainStacks into tLoaded
   lock messages
   repeat for each line tStack in tFinal
      if there is a stack tStack then
         -- OXT-Beyond: another stack with the plugin's name is in memory, and
         -- the engine gives that one for the plugin's file. So nothing can be
         -- read of the plugin now: what is known of it stays as it is.
         if not oxtIDEIsStackOfFile(tStack, tStack) then
            put the short name of stack tStack into tName
            if sPluginsA[tName]["path"] is tStack then
               put sPluginsA[tName] into tPluginsA[tName]
            else if tPluginsA[tName] is empty then
               put tStack into tPluginsA[tName]["path"]
               put true into tPluginsA[tName]["menu"]
            end if
            if tPluginsA[tName]["path"] is tStack and tPluginsA[tName]["shutdown"] is true then
               put tStack & return after gREVShutDownList
            end if
            next repeat
         end if
         -- OXT-Beyond: with the settings kept in the user's preferences
         -- when the plugin's stack could not be saved
         oxtIDEApplyPluginSettings tStack
         put the short name of stack tStack into tName
         put tStack into tPluginsA[tName]["path"]
         if the cREVLoadInfo["load"] of stack tStack is "chosen" or the cREVLoadInfo["load"] of stack tStack is empty or the cREVLoadInfo["inMenu"] of stack tStack is true then
            put true into tPluginsA[tName]["menu"] -- appears in menu
         end if
         if the cREVLoadInfo["load"] of stack tStack is "startup" then
            put true into tPluginsA[tName]["startup"]
         else if the cREVLoadInfo["load"] of stack tStack is "shutdown" then
            put true into tPluginsA[tName]["shutdown"]
            -- OXT-Beyond: the list that oxtCheckQuit opens them from. It
            -- stayed empty, so that none of them opened.
            put tStack & return after gREVShutDownList
         end if
         # See bug 2031
         # The closeStack handler in the plugin settings dialog calls this handler
         # So only those stacks which weren't already open should be removed from memory
         if the mode of stack tStack is 0 and tName is not among the lines of tLoaded then
            # See bug 10710
            # cantDelete has been changed and was causing an error
            set the cantDelete of stack tStack to false
            delete stack tStack
         end if
      end if
   end repeat
   
   unlock messages
   
   # Only send the plugins changed message when the details of the plugins change
   local tPluginsChanged
   put false into tPluginsChanged
   if sPluginsA is empty or tPluginsA is not sPluginsA then
      put true into tPluginsChanged
   end if
   
   put tPluginsA into sPluginsA
   
   if tPluginsChanged then
      ideMessageSend "idePluginsChanged"
   end if
end oxtIDEUpdatePlugins

/**
Information about the plugins of the IDE.

Example:
put the keys of oxtIDEPlugins() -- the names of the plugins

Returns: An array with an element for each plugin

Description:
The array that <oxtIDEPlugins> returns is keyed by the names of the
plugin stacks. The element of a plugin has the "path" of its stack, and
true in "menu" when it is in the Plugins menu, in "startup" when it opens
when the IDE starts and in "shutdown" when it opens when the IDE quits.

References: oxtIDEGetAllPlugins (function)
*/
function oxtIDEPlugins
   return sPluginsA
end oxtIDEPlugins

/*
OXT-Beyond: the name of the open Application Browser, for the IDE's
messages that keep its lists up to date, or empty when it is not open.

Returns (string): "App Browser" (the plugin, Plugins/App Browser.livecode)
or "revApplicationOverview" (the stack it was once called) when that stack
is open; else empty.

Description:
The back and front scripts sent their updates (a new card, a new stack, a
stack deleted, a name changed, the controls changed) to the stack
"revApplicationOverview", the Application Browser's name before it became
the App Browser plugin, so the plugin was never told: a stack removed from
memory stayed in its list until Refresh. They now send them to the stack
this names. Only an open browser gets them, as the old one got most of
them, and only the plugin's own stack (by its file) is taken for it, not a
user's stack of the same name. Asking loads no stack: it reads the
mainStacks and the openStacks.

References: oxtIDEAppBrowserAppearance (command)
*/
function oxtIDEAppBrowserStack
   if "App Browser" is among the lines of the openStacks then
      if the effective filename of stack "App Browser" ends with "/App Browser.livecode" then
         return "App Browser"
      end if
   end if
   if "revApplicationOverview" is among the lines of the openStacks then
      return "revApplicationOverview"
   end if
   return empty
end oxtIDEAppBrowserStack

-- OXT-Beyond: the stacks pStacks (a main stack and its substacks, by
-- name, a line each), just removed from memory, leave the open
-- Application Browser's list. The stacks are gone, so they are named, never
-- asked about: asking about a stack that is not in memory reads it from
-- its file
command oxtIDEAppBrowserStacksRemoved pStacks
   local tBrowser, tError
   put oxtIDEAppBrowserStack() into tBrowser
   if tBrowser is empty or pStacks is empty then
      exit oxtIDEAppBrowserStacksRemoved
   end if
   try
      send "revAODeleteStack line 1 of pStacks, pStacks" to stack tBrowser
   catch tError
   end try
end oxtIDEAppBrowserStacksRemoved

/*
OXT-Beyond: the open Application Browser's names (its tree's links) in a
grey that reads on a dark window, and in a dark grey on a light one.

Description:
The App Browser plugin shows the names of stacks, cards and controls as
links in mid grey (127,127,127), which hardly reads on a dark window and
is only 4 to 1 against its light one, under the 4.5 to 1 that text needs
(richmond62 asked for clearer text, openxtalk.org p=26048). With the
desktop dark (oxtIDEAppearanceIsDark), its stack's linkColor is a light
grey (208,208,208); light, a dark grey (64,64,64), 10 to 1 against white.
A linkColor that is none of the three (set by hand) is kept. It is run
when the plugin opens and when the system's appearance changes. The
plugin's file is not changed and it is not marked as edited.

Parameters:
pDark (boolean): true for a dark window, false for a light one; empty asks
oxtIDEAppearanceIsDark

References: oxtIDEAppBrowserStack (function)
*/
command oxtIDEAppBrowserAppearance pDark
   local tBrowser
   put oxtIDEAppBrowserStack() into tBrowser
   if tBrowser is not "App Browser" then
      exit oxtIDEAppBrowserAppearance
   end if
   if pDark is not among the items of "true,false" then
      put oxtIDEAppearanceIsDark() into pDark
   end if
   if pDark then
      if the linkColor of stack tBrowser is among the lines of ("127,127,127" & return & "64,64,64") then
         set the linkColor of stack tBrowser to "208,208,208"
      end if
   else if the linkColor of stack tBrowser is among the lines of ("127,127,127" & return & "208,208,208") then
      set the linkColor of stack tBrowser to "64,64,64"
   end if
   -- OXT-Beyond: its drawn icons in the ink of the window it now has
   oxtIDEAppBrowserIcons tBrowser, pDark
end oxtIDEAppBrowserAppearance

/*
OXT-Beyond: the Application Browser's lists in bigger text.

Description:
The App Browser plugin lists stacks, cards, controls and clips in
11-point text, which richmond62 asked to be larger (openxtalk.org
p=26048). Before the plugin opens, its four lists (the fields "Cards",
"Controls", "AudioClips" and "Videoclips") are put in 13-point text, and
so is the field it measures their columns with ("measure width", 12
points), so that a column still fits its widest name. Their rows are 24
pixels high instead of the plugin's 22, for its larger icons
(oxtIDEAppBrowserIcons, 0.2.7-rc.6.18); the plugin sets its 22 as it
first opens, so this is run again once it is open. A list whose size or
row height is not the plugin's own (set by hand) is kept. A list that
the taller rows make overflow gets its scroll bar, as the plugin gives
one (its oxtSetVScrollbar). The plugin's file is not changed and it is
not marked as edited.

Parameters:
pStack: the App Browser plugin's stack, by its name or its file; any other
stack is left as it is

References: oxtIDEAppBrowserAppearance (command)
*/
command oxtIDEAppBrowserText pStack
   local tCard, tField, tTaller, tLine, tTabs, tError
   if there is not a stack pStack then
      exit oxtIDEAppBrowserText
   end if
   if the short name of stack pStack is not "App Browser" or \
         not (the effective filename of stack pStack ends with "/App Browser.livecode") then
      exit oxtIDEAppBrowserText
   end if
   lock messages
   repeat with tCard = 1 to the number of cards of stack pStack
      repeat for each item tField in "Cards,Controls,AudioClips,Videoclips"
         if there is a field tField of card tCard of stack pStack then
            if the textSize of field tField of card tCard of stack pStack is 11 then
               set the textSize of field tField of card tCard of stack pStack to 13
               set the textHeight of field tField of card tCard of stack pStack to 22
            end if
            -- rows 24 pixels high, for the larger icons
            -- (oxtIDEAppBrowserIcons): the plugin sets its own 22 as it
            -- first opens, so this is run again once it is open
            if the textSize of field tField of card tCard of stack pStack is 13 and \
                  the textHeight of field tField of card tCard of stack pStack is 22 then
               set the textHeight of field tField of card tCard of stack pStack to 24
               put the long id of field tField of card tCard of stack pStack & return after tTaller
            end if
         end if
      end repeat
      if there is a field "measure width" of card tCard of stack pStack then
         if the textSize of field "measure width" of card tCard of stack pStack is empty then
            set the textSize of field "measure width" of card tCard of stack pStack to 13
         end if
      end if
   end repeat
   unlock messages
   -- taller rows can overflow a list that fitted: the plugin's
   -- oxtSetVScrollbar shows its scroll bar (and fits its column
   -- headings beside it) as the plugin does when it fills a list, so that
   -- its last rows are not cut off with no scroll bar until a resize
   repeat for each line tLine in tTaller
      switch the short name of tLine
         case "Cards"
            put "Card Tabs" into tTabs
            break
         case "Controls"
            put "Control Tabs" into tTabs
            break
         case "AudioClips"
            put "Audioclip Tabs" into tTabs
            break
         default
            put "Videoclip Tabs" into tTabs
      end switch
      put the short id of oxtIDEAppBrowserCardOf(tLine) into tCard
      if there is a group tTabs of card id tCard of stack pStack then
         try
            dispatch "revSetVScrollbar" to stack pStack with tLine, \
                  the long id of group tTabs of card id tCard of stack pStack
         catch tError
         end try
      end if
   end repeat
end oxtIDEAppBrowserText

/*
OXT-Beyond: white names on the App Browser's selected rows, in the web
IDE.

Description:
The App Browser plugin paints the names of the selected rows of its
controls, audio clips and video clips black while its window is
suspended (its cSuspended, its oxtHiliteControlLine), so that they read
on the grey it gives an inactive window on Windows. Only Windows sets
and clears cSuspended (its suspendStack and resumeStack), and the
plugin's file was saved with it true, so on every other platform each
selected row's name was black on the blue hilite. In the web IDE
(littlenemo, openxtalk.org p=26169; seth's decision of 2026-11-08) it is
set false as the plugin opens, so the engine draws the selected names
in the list's background colour, white, as the stacks list already
does (the plugin's oxtSelectLine). In memory only: the plugin's file is
not changed and it is not marked as edited. The desktops are left as
they were.

Parameters:
pStack: the App Browser plugin's stack, by its name or its file; any other
stack is left as it is
pWeb (boolean): true to act as in the web IDE, false as on a desktop;
empty asks oxtEnvironmentIsWeb

References: oxtIDEOpenPlugin (command), oxtIDEHilitedTextColor (function)
*/
command oxtIDEAppBrowserHilitedNames pStack, pWeb
   if pWeb is not among the items of "true,false" then
      put oxtEnvironmentIsWeb() is true into pWeb
   end if
   if not pWeb then
      exit oxtIDEAppBrowserHilitedNames
   end if
   if there is not a stack pStack then
      exit oxtIDEAppBrowserHilitedNames
   end if
   if the short name of stack pStack is not "App Browser" or \
         not (the effective filename of stack pStack ends with "/App Browser.livecode") then
      exit oxtIDEAppBrowserHilitedNames
   end if
   if the cSuspended of stack pStack is true then
      lock messages
      set the cSuspended of stack pStack to false
      unlock messages
   end if
end oxtIDEAppBrowserHilitedNames

-- The long id of the card the control pControl (a long id) is on
function oxtIDEAppBrowserCardOf pControl
   local tOwner
   put pControl into tOwner
   repeat while word 1 of tOwner is not "card"
      put the long id of the owner of tOwner into tOwner
   end repeat
   return tOwner
end oxtIDEAppBrowserCardOf

/*
OXT-Beyond: the Application Browser's icons, larger and drawn.

Description:
The App Browser plugin shows a picture beside each stack, card, clip and
control, and a box or a triangle to open and close a stack, all from the
IDE's icon stacks: bitmaps 9 to 14 points high, made for the 11-point
lists of LiveCode's IDE. richmond62 asked for larger icons (openxtalk.org
p=26048). Before the plugin opens, each is drawn again, larger: 20
points for a stack, card, clip or control, in rows 24 high instead of 22
(oxtIDEAppBrowserText); 12 for the triangles that open and close a stack
(on every platform; Windows and Linux had a box with a plus or a minus);
14 for a tick and the lock of a password. They are drawn as the modern
Tools palette draws its icons, from SVG, so that they are sharp at any
size and on a Retina screen: the controls as the Tools palette draws
them, the rest Lucide's. They are images in a hidden group
("oxtAppBrowserIcons") of the plugin's stack, and the plugin's custom
properties that name its icons (cMainStackIcon and the others) name
those images, in memory only: the plugin's file is not changed and it is
not marked as edited. They are inked as the names are, dark grey on a
light window and light grey on a dark one, and inked again when the
system's appearance changes (oxtIDEAppBrowserAppearance). Run again, it
draws on the images it made.

Parameters:
pStack: the App Browser plugin's stack, by its name or its file; any other
stack is left as it is
pDark (boolean): true for a dark window, false for a light one; empty asks
oxtIDEAppearanceIsDark

References: oxtIDEAppBrowserText (command), oxtIDEAppBrowserAppearance (command)
*/
command oxtIDEAppBrowserIcons pStack, pDark
   local tInk, tHex, tProp, tSvg, tSize, tGroup, tImage, tCard, tError, tDefault, tId
   if there is not a stack pStack then
      exit oxtIDEAppBrowserIcons
   end if
   if the short name of stack pStack is not "App Browser" or \
         not (the effective filename of stack pStack ends with "/App Browser.livecode") then
      exit oxtIDEAppBrowserIcons
   end if
   if pDark is not among the items of "true,false" then
      put oxtIDEAppearanceIsDark() into pDark
   end if
   if pDark then
      put "208,208,208" into tInk
   else
      put "64,64,64" into tInk
   end if
   put "#" & format("%02x%02x%02x", item 1 of tInk, item 2 of tInk, item 3 of tInk) into tHex
   put the defaultStack into tDefault
   put the short name of stack pStack into pStack
   lock screen
   lock messages
   try
      set the defaultStack to pStack
      -- the group the images are in, on whichever card it was made on:
      -- a stack's images are found by their IDs on any of its cards
      repeat with tCard = 1 to the number of cards of stack pStack
         if there is a group "oxtAppBrowserIcons" of card tCard of stack pStack then
            put the long id of group "oxtAppBrowserIcons" of card tCard of stack pStack into tGroup
            exit repeat
         end if
      end repeat
      if tGroup is empty then
         create invisible group "oxtAppBrowserIcons"
         put it into tGroup
      end if
      repeat for each item tProp in oxtIDEAppBrowserIconProps()
         put oxtIDEAppBrowserIconSvg(tProp) into tSvg
         if tSvg is empty then next repeat
         put oxtIDEAppBrowserIconSize(tProp) into tSize
         replace "@ink" with tHex in tSvg
         put "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='" & tHex & \
               "' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'>" & \
               tSvg & "</svg>" into tSvg
         -- the image made before, which the property names, or a new one
         put empty into tImage
         put the tProp of stack pStack into tId
         if tId is an integer and tId > 0 then
            if there is an image id tId of stack pStack then
               if the short name of image id tId of stack pStack is ("oxt" & tProp) then
                  put the long id of image id tId of stack pStack into tImage
               end if
            end if
         end if
         if tImage is empty then
            do "create invisible image" && quote & "oxt" & tProp & quote && "in" && tGroup
            put it into tImage
         end if
         set the text of tImage to drawingSvgCompile(tSvg)
         set the lockLoc of tImage to true
         set the rect of tImage to 0, 0, tSize, tSize
         set the tProp of stack pStack to the short id of tImage
      end repeat
   catch tError
   end try
   set the defaultStack to tDefault
   unlock messages
   unlock screen
end oxtIDEAppBrowserIcons

-- The App Browser plugin's custom properties that name its icons, which
-- oxtIDEAppBrowserIcons draws again: its stacks, cards and clips, the
-- triangles that open and close a stack (the Mac's, OS X and classic, and
-- the box of Windows and Linux), a tick, the lock of a password, and its
-- controls by their types (its oxtTreeHtml: "c" & the type & "Icon").
-- cUnTickIcon names no image (nothing is drawn for false), and is left so
function oxtIDEAppBrowserIconProps
   return "cMainStackIcon,cSubstackIcon,cCardIcon,cAudioclipIcon,cVideoclipIcon," & \
         "cOSXInIcon,cOSXOutIcon,cClassicInIcon,cClassicOutIcon,cWindowsInIcon,cWindowsOutIcon," & \
         "cTickIcon,cPasswordIcon," & \
         "cButtonIcon,cFieldIcon,cGraphicIcon,cGroupIcon,cImageIcon,cScrollbarIcon,cPlayerIcon,cWidgetIcon"
end oxtIDEAppBrowserIconProps

-- The size an icon of the App Browser is drawn at, in points
function oxtIDEAppBrowserIconSize pProp
   switch pProp
      case "cOSXInIcon"
      case "cOSXOutIcon"
      case "cClassicInIcon"
      case "cClassicOutIcon"
      case "cWindowsInIcon"
      case "cWindowsOutIcon"
         return 12
      case "cTickIcon"
      case "cPasswordIcon"
         return 14
   end switch
   return 20
end oxtIDEAppBrowserIconSize

-- An icon of the App Browser as the inside of an <svg> of 24 by 24 drawn
-- with a stroke of 2, as Lucide's icons (ISC licence, see
-- THIRD-PARTY-NOTICES.md) and the modern Tools palette's are; "@ink" is the
-- ink, for a part filled with it. The controls are drawn as the Tools
-- palette draws them (revtools.livecodescript, tmDrawnIconSvg); the stacks
-- are Lucide's layers (a substack one layer fewer), a card its
-- app-window, the clips its volume-2 and film, a graphic its shapes, a
-- group its group, a widget its puzzle, the tick its check, the password
-- its lock. Empty for a property it does not draw
function oxtIDEAppBrowserIconSvg pProp
   switch pProp
      case "cMainStackIcon"
         return "<path d='m12.83 2.18a2 2 0 0 0-1.66 0L2.6 6.08a1 1 0 0 0 0 1.83l8.58 3.91a2 2 0 0 0 1.66 0l8.58-3.9a1 1 0 0 0 0-1.83Z'/>" & \
               "<path d='m22 17.65-9.17 4.16a2 2 0 0 1-1.66 0L2 17.65'/><path d='m22 12.65-9.17 4.16a2 2 0 0 1-1.66 0L2 12.65'/>"
      case "cSubstackIcon"
         return "<path d='M13 13.74a2 2 0 0 1-2 0L2.5 8.87a1 1 0 0 1 0-1.74L11 2.26a2 2 0 0 1 2 0l8.5 4.87a1 1 0 0 1 0 1.74z'/>" & \
               "<path d='m20 14.285 1.5.845a1 1 0 0 1 0 1.74L13 21.74a2 2 0 0 1-2 0l-8.5-4.87a1 1 0 0 1 0-1.74l1.5-.845'/>"
      case "cCardIcon"
         return "<rect x='2' y='4' width='20' height='16' rx='2'/><path d='M2 8h20'/><path d='M6 4v4'/><path d='M10 4v4'/>"
      case "cAudioclipIcon"
         return "<path d='M11 4.702a.705.705 0 0 0-1.203-.498L6.413 7.587A1.4 1.4 0 0 1 5.416 8H3a1 1 0 0 0-1 1v6a1 1 0 0 0 1 1h2.416a1.4 1.4 0 0 1 .997.413l3.383 3.384A.705.705 0 0 0 11 19.298z'/>" & \
               "<path d='M16 9a5 5 0 0 1 0 6'/><path d='M19.364 18.364a9 9 0 0 0 0-12.728'/>"
      case "cVideoclipIcon"
         return "<rect x='3' y='3' width='18' height='18' rx='2'/><path d='M7 3v18'/><path d='M3 7.5h4'/><path d='M3 12h18'/>" & \
               "<path d='M3 16.5h4'/><path d='M17 3v18'/><path d='M17 7.5h4'/><path d='M17 16.5h4'/>"
      -- (closed: a triangle pointing right; open: pointing down, as the
      -- Mac's are, on every platform)
      case "cOSXInIcon"
      case "cClassicInIcon"
      case "cWindowsInIcon"
         return "<path d='M8 4v16l11-8z' fill='@ink' stroke='none'/>"
      case "cOSXOutIcon"
      case "cClassicOutIcon"
      case "cWindowsOutIcon"
         return "<path d='M4 7h16L12 19z' fill='@ink' stroke='none'/>"
      case "cTickIcon"
         return "<path d='M20 6 9 17l-5-5' stroke-width='2.5'/>"
      case "cPasswordIcon"
         return "<rect x='3' y='11' width='18' height='11' rx='2'/><path d='M7 11V7a5 5 0 0 1 10 0v4'/>"
      case "cButtonIcon"
         return "<rect x='1.5' y='5.5' width='21' height='13' rx='3.5' fill='@ink' fill-opacity='0.15'/>" & \
               "<ellipse cx='8.75' cy='12' rx='2.25' ry='3' stroke-width='1.75'/>" & \
               "<path d='M14 9v6M17.5 9 14 12.4M15.4 11l2.3 4' stroke-width='1.75'/>"
      case "cFieldIcon"
         return "<rect x='2' y='6' width='20' height='12' rx='2'/><path d='M6.5 9v6'/>"
      case "cGraphicIcon"
         return "<path d='M8.3 10a.7.7 0 0 1-.626-1.079L11.4 3a.7.7 0 0 1 1.198-.043L16.3 8.9a.7.7 0 0 1-.572 1.1Z'/>" & \
               "<rect x='3' y='14' width='7' height='7' rx='1'/><circle cx='17.5' cy='17.5' r='3.5'/>"
      case "cGroupIcon"
         return "<path d='M3 7V5c0-1.1.9-2 2-2h2'/><path d='M17 3h2c1.1 0 2 .9 2 2v2'/>" & \
               "<path d='M21 17v2c0 1.1-.9 2-2 2h-2'/><path d='M7 21H5c-1.1 0-2-.9-2-2v-2'/>" & \
               "<rect x='7' y='7' width='7' height='5' rx='1'/><rect x='10' y='12' width='7' height='5' rx='1'/>"
      case "cImageIcon"
         return "<rect x='3' y='3' width='18' height='18' rx='2'/><circle cx='9' cy='9' r='2'/>" & \
               "<path d='m21 15-3.086-3.086a2 2 0 0 0-2.828 0L6 21'/>"
      case "cScrollbarIcon"
         return "<rect x='2' y='8' width='20' height='8' rx='2'/>" & \
               "<path d='M6 10.5 4.5 12 6 13.5'/><path d='m18 10.5 1.5 1.5-1.5 1.5'/>" & \
               "<path d='M10 12h4' stroke-width='3'/>"
      case "cPlayerIcon"
         return "<rect x='3' y='3' width='18' height='18' rx='2'/><path d='M3 16h18'/>" & \
               "<path d='M10 6.5v6l5-3z' fill='@ink' stroke-width='1.5'/>" & \
               "<path d='M6.5 18.5h5' stroke-width='2.5'/>"
      case "cWidgetIcon"
         return "<path d='M15.39 4.39a1 1 0 0 0 1.68-.474 2.5 2.5 0 1 1 3.014 3.015 1 1 0 0 0-.474 1.68l1.683 1.682a2.414 2.414 0 0 1 0 3.414L19.61 15.39a1 1 0 0 1-1.68-.474 2.5 2.5 0 1 0-3.014 3.015 1 1 0 0 1 .474 1.68l-1.683 1.682a2.414 2.414 0 0 1-3.414 0L8.61 19.61a1 1 0 0 0-1.68.474 2.5 2.5 0 1 1-3.014-3.015 1 1 0 0 0 .474-1.68l-1.683-1.682a2.414 2.414 0 0 1 0-3.414L4.39 8.61a1 1 0 0 1 1.68.474 2.5 2.5 0 1 0 3.014-3.015 1 1 0 0 1-.474-1.68l1.683-1.682a2.414 2.414 0 0 1 3.414 0z'/>"
   end switch
   return empty
end oxtIDEAppBrowserIconSvg

/**
The file that a path leads to, as the engine gives it for a stack.

Parameters:
pPath (string): the path of a file

Returns (string): the file that a symbolic link points to, or the path
itself when it is no link.

Description:
On macOS and Linux the <filename> of a stack that was opened through a
symbolic link is the file that the link points to. So that it is the stack
of a path has to be asked with <oxtIDEIsStackOfFile>, or with what this
gives for the path.

References: oxtIDEIsStackOfFile (function), filename (property)
*/
function oxtIDELinkedFile pPath
   local tByte, tBytes, tFile
   if pPath is empty or the platform is not among the items of "MacOS,Linux" then
      return pPath
   end if
   -- (the aliasReference follows no symbolic link on macOS. The path goes to
   -- the shell as numbers, whatever characters are in it)
   repeat for each byte tByte in textEncode(pPath, "UTF-8")
      put "\0" & format("%03o", byteToNum(tByte)) after tBytes
   end repeat
   put "p=$(printf '%b' '" & tBytes & "'); [ -L " & quote & "$p" & quote & " ] || exit 0; n=0;" && \
         "while [ -L " & quote & "$p" & quote & " ] && [ $n -lt 40 ]; do t=$(readlink " & quote & "$p" & quote & ");" && \
         "case " & quote & "$t" & quote & " in /*) p=$t;; *) p=${p%/*}/$t;; esac; n=$((n+1)); done;" && \
         "[ -e " & quote & "$p" & quote & " ] && cd -P " & quote & "${p%/*}/" & quote & " && printf '%s/%s' " & quote & "$(pwd -P)" & quote && quote & "${p##*/}" & quote into tFile
   put textDecode(textEncode(shell(tFile), "native"), "UTF-8") into tFile
   if char 1 of tFile is not slash then
      return pPath
   end if
   if char 1 to 2 of tFile is "//" then
      delete char 1 of tFile
   end if
   return tFile
end oxtIDELinkedFile

/**
Whether a stack is the one in a file.

Parameters:
pStack (string): a reference to a stack
pPath (string): the path of the file, which can be a symbolic link

Returns (boolean): True when the stack came from that file.

References: oxtIDELinkedFile (function)
*/
function oxtIDEIsStackOfFile pStack, pPath
   local tFile
   put the filename of stack pStack into tFile
   if tFile is pPath then
      return true
   end if
   return tFile is not empty and tFile is oxtIDELinkedFile(pPath)
end oxtIDEIsStackOfFile

-- OXT-Beyond: whether a stack is in memory that has this name and is not the
-- one in this file
private function stackOfOtherFile pName, pFile
   return pName is among the lines of the mainStacks and not oxtIDEIsStackOfFile(pName, pFile)
end stackOfOtherFile

on oxtIDEOpenPlugin pName
   local tStackPath
   put sPluginsA[pName]["path"] into tStackPath
   
   -- OXT-Beyond: another stack with the plugin's name is in memory. Then the
   -- first look at the plugin's file has the IDE ask what to do with that
   -- one (reloadStack). If it stays, the plugin does not open: each look
   -- after that would ask the same again.
   if stackOfOtherFile(pName, tStackPath) then
      get there is a stack tStackPath
      if stackOfOtherFile(pName, tStackPath) then
         exit oxtIDEOpenPlugin
      end if
   end if
   
   if there is not a stack tStackPath then
      delete variable sPluginsA[pName]
      exit oxtIDEOpenPlugin
   end if
   
   -- OXT-Beyond: with the settings kept in the user's preferences when
   -- the plugin's stack could not be saved
   oxtIDEApplyPluginSettings tStackPath
   
   local tMode
   if the cREVLoadInfo["mode"] of stack tStackPath is not empty then 
      put the cREVLoadInfo["mode"] of stack tStackPath into tMode
   else 
      put "palette" into tMode
   end if
   
   -- OXT-Beyond: the App Browser's lists in bigger text, and its icons
   -- larger, before it draws them; in the web IDE, white names on its
   -- selected rows
   if pName is "App Browser" then
      oxtIDEAppBrowserText tStackPath
      oxtIDEAppBrowserIcons tStackPath
      oxtIDEAppBrowserHilitedNames tStackPath
   end if
   if tMode is "invisible" then
      go invisible stack tStackPath
   else 
      do "go stack" && quote &  tStackPath & quote && "as" && tMode
   end if
   if pName is "App Browser" then
      oxtIDEAppBrowserText tStackPath
      oxtIDEAppBrowserAppearance
   end if
end oxtIDEOpenPlugin

/*
OXT-Beyond: Plugin Settings in an install for all users. A plugin's
settings (when it opens, in which mode, whether it is in the Plugins menu
and the messages it gets: its cREVLoadInfo) are kept in the plugin's own
stack, and Plugin Settings saved them by saving that stack. In an install
for all users the program folder is read-only to a standard user, so the
save failed and the settings were lost. Now, only when the save fails,
they are kept in the user's preferences instead, under the plugin's path,
and put back into the plugin's stack each time the IDE loads it. Where the
plugin's stack can be saved, nothing changes: it is saved, as before, and
any settings kept in the preferences for it are dropped.
*/
constant kPluginSettingsSet = "cOXTPluginSettings"

/**
The settings of a plugin kept in the user's preferences.

Returns (array): the plugin's cREVLoadInfo as it was when its stack could
not be saved, or empty when the plugin's own stack holds its settings.
*/
function oxtIDEPluginSettingsSaved pStackPath
   local tEncoded
   put oxtIDEGetPreferenceOfSet(kPluginSettingsSet, pStackPath) into tEncoded
   if tEncoded is empty then
      return empty
   end if
   local tSettings
   try
      put arrayDecode(tEncoded) into tSettings
   catch tError
      put empty into tSettings
   end try
   return tSettings
end oxtIDEPluginSettingsSaved

/**
Puts a plugin's settings kept in the user's preferences into its stack.

Description:
Does nothing when the preferences keep no settings for the plugin, as
they do not where the plugin's stack can be saved.
*/
command oxtIDEApplyPluginSettings pStackPath
   local tSettings
   put oxtIDEPluginSettingsSaved(pStackPath) into tSettings
   if tSettings is not an array then
      exit oxtIDEApplyPluginSettings
   end if
   -- (while another stack with its name is in memory the engine gives that one
   -- for the plugin's file, and would have the IDE ask what to do with it)
   local tLocked
   put the lockMessages into tLocked
   lock messages
   if there is a stack pStackPath and oxtIDEIsStackOfFile(pStackPath, pStackPath) \
         and the customProperties["cREVLoadInfo"] of stack pStackPath is not tSettings then
      set the customProperties["cREVLoadInfo"] of stack pStackPath to tSettings
   end if
   set the lockMessages to tLocked
end oxtIDEApplyPluginSettings

-- OXT-Beyond: the textSize File > New Stack gives a stack, which its
-- controls inherit: the preference cNewStackTextSize (Preferences >
-- Object Sizes), or 16, the size every new stack has had since OXT Lite,
-- when none was chosen or it is not a size (micmac, openxtalk.org p=27029)
function oxtIDENewStackTextSize
   local tSize
   put oxtIDEGetPreference("cNewStackTextSize") into tSize
   if tSize is an integer and tSize >= 6 and tSize <= 144 then return tSize + 0
   return 16
end oxtIDENewStackTextSize

/**
Saves a plugin's settings, as Plugin Settings does when it closes.

Returns: empty when the plugin's stack was saved; "preferences" when it
could not be, and its settings were kept in the user's preferences.

Description:
The plugin's stack is saved in its own file format, as it always was.
When that fails (the program folder of an install for all users is
read-only), its cREVLoadInfo is kept in the user's preferences instead,
and <oxtIDEApplyPluginSettings> puts it back when the IDE loads the
plugin again. So are the settings of a plugin that is a script-only stack:
its file has the script and nothing else.
*/
command oxtIDESavePluginSettings pStackPath
   local tSavedStackVersion, tResult, tError
   if the scriptOnly of stack pStackPath is true then
      put "script only" into tResult
   else
      put the stackFileVersion into tSavedStackVersion
      set the stackFileVersion to revIDEStackFileVersion(pStackPath)
      try
         save stack pStackPath
         put the result into tResult
      catch tError
      end try
      set the stackFileVersion to tSavedStackVersion
   end if
   
   if tResult is empty and tError is empty then
      if oxtIDEGetPreferenceOfSet(kPluginSettingsSet, pStackPath) is not empty then
         oxtIDESetPreferenceOfSet kPluginSettingsSet, pStackPath, empty
      end if
      return empty
   end if
   
   local tSettings
   put the customProperties["cREVLoadInfo"] of stack pStackPath into tSettings
   oxtIDESetPreferenceOfSet kPluginSettingsSet, pStackPath, arrayEncode(tSettings)
   return "preferences"
end oxtIDESavePluginSettings

/**
Makes a stack a plugin.

Parameters:
pFile (string): the stack's file

Returns: Empty when it is a plugin now; if not, why, in words for the user.

Description:
Copies the file into the folder of the user's plugins, in the place of one
that has its name, so that Development > Plugins lists it. A plugin that it
takes the place of is closed.

References: oxtIDEPlugins (function), oxtIDEGetAllPlugins (function)
*/
command oxtIDEAddPlugin pFile
   local tFolder, tName, tStack, tIsStack, tLoaded, tLocked, tData, tProblem, tTo, tToFile
   if there is no file pFile then
      return "There is no such file:" && pFile
   end if
   set the itemDelimiter to slash
   put the last item of pFile into tName
   
   -- a stack at all? (read without a message, and taken out again)
   put the lockMessages into tLocked
   lock messages
   put the mainStacks into tLoaded
   put there is a stack pFile into tIsStack
   if tIsStack then
      put the short name of stack pFile into tStack
      if tStack is not among the lines of tLoaded then
         set the cantDelete of stack pFile to false
         delete stack pFile
      end if
   end if
   set the lockMessages to tLocked
   if not tIsStack then
      return tName && "is not a stack that the IDE can open."
   end if
   
   put oxtEnvironmentUserPluginsPath() into tFolder
   if there is no folder (item 1 to -2 of tFolder) then
      create folder (item 1 to -2 of tFolder)
   end if
   if there is no folder tFolder then
      create folder tFolder
   end if
   put tFolder & slash & tName into tTo
   -- (the file in the folder can be a link to this one)
   put oxtIDELinkedFile(tTo) into tToFile
   if pFile is not tTo and oxtIDELinkedFile(pFile) is not tToFile then
      put url ("binfile:" & pFile) into tData
      put the result into tProblem
      if tProblem is empty then
         -- (the plugin that had this name goes out of memory: it would be
         -- saved over the new one with the next setting)
         repeat for each line tStack in the mainStacks
            if the filename of stack tStack is among the lines of (tTo & return & tToFile) then
               close stack tStack
               if there is a stack tStack then
                  __ideRemoveFromMemory the long id of stack tStack
               end if
               exit repeat
            end if
         end repeat
         put tData into url ("binfile:" & tTo)
         put the result into tProblem
      end if
      if tProblem is not empty then
         return tName && "could not be copied into" && tFolder & ":" && tProblem
      end if
   end if
   oxtIDEUpdatePlugins
   return empty
end oxtIDEAddPlugin

function oxtIDELocalise pString, pSubstitutions
   repeat for each key tKey in pSubstitutions
      replace ("%" & tKey) with pSubstitutions[tKey] in pString
   end repeat
   --return pString && "(Localised String)"
   return pString
end oxtIDELocalise

########################
# Standard IDE Library actions
########################

/*
Creates a new mainstack in the default location

Associations: stack

pWidth (optional number): The width of the newly created stack. If left empty, 400 is used
pHeight (optional number): The height of the newly created stack. If left empty, 400 is used

Example:
oxtIDENewMainstack

oxtIDENewMainstack 100,100

Tags: ide
*/
on oxtIDENewMainstack pWidth, pHeight
   # Set the width and height of the template stack
   
   # Generate a unique name for the stack
   local tNumber
   put 1 into tNumber
   repeat
      if there is a stack ("Untitled" && tNumber) then  add 1 to tNumber
      else exit repeat
   end repeat
   
   # Setup the template stack
   set the name of the templateStack to "Untitled" && tNumber
   set the visible of the templateStack to false
   -- OXT-Beyond: 16 unless Preferences > New Objects names another size
   set the textSize of the templateStack to oxtIDENewStackTextSize()  --tl 26-5, new stack textSize 16
   if pWidth > 100 then
      set the width of the templateStack to pWidth
   else
      set the width of the templateStack to 400
   end if
   if pHeight > 100 then
      set the height of the templateStack to pHeight
   else
      set the height of the templateStack to 400
   end if
   if oxtIDEGetPreference("cDestroyStack") then
      set the destroyStack of the templateStack to true
      set the destroyWindow of the templateStack to true
   end if
   
   local tToolsRight
   put the right of stack oxtIDEPaletteToStackName("tools") into tToolsRight
   
   local tLeft, tScreenRect
   put oxtIDEStackScreenRect(oxtIDEPaletteToStackName("tools"), true) into tScreenRect
   if tToolsRight < (item 3 of tScreenRect / 2) then put tToolsRight + 20 into tLeft
   else put item 1 of tScreenRect + 20 into tLeft
   set the topLeft of the templateStack to tLeft,(the bottom of stack oxtIDEPaletteToStackName("menubar") + 40)
   
   # Create the new stack
   lock messages
   create stack
   show stack it
   unlock messages
   
   # Final items
   reset the templateStack
   
   # Send the 'ideNewStack' message
   ideMessageSend "ideNewStack", it
   
   # Update the active stacks
   ideMessageSend "ideActiveStacksChanged"
   
   # Return the created stack long id
   return it
end oxtIDENewMainstack

/*
Summary: Get the screenLoc for a stack based on the screen the stack is on

Parameters:
pStackName (string): The name of a stack
pWorking (boolean): If true return the loc relative to OS screen furniture rather than the full screen

Returns: The screenLoc of the screen the stack is on
*/
function oxtIDEStackScreenLoc pStackName, pWorking
   local tScreenRect
   put oxtIDEStackScreenRect(pStackName, pWorking) into tScreenRect
   
   local tScreenWidth
   put item 3 of tScreenRect - item 1 of tScreenRect into tScreenWidth
   
   local tScreenHeight
   put item 4 of tScreenRect - item 2 of tScreenRect into tScreenHeight
   
   return item 1 of tScreenRect + (tScreenWidth div 2),item 2 of tScreenRect + (tScreenHeight div 2)
end oxtIDEStackScreenLoc

/*
Summary: Move a stack's window so that its title bar can be reached

Parameters:
pStack (string): The long id of a stack

Description:
When a stack has opened with its title bar outside every screen's working
area (above the top of the screen, or too far to a side to grab), moves the
window just far enough onto the screen it is on that the title bar can be
dragged. A window whose title bar can be reached is left where it is, and
its size never changes.

The front script sends it as each stack that is not the IDE's opens
(preOpenStack, run once the stack's own openStack is done), and the
HyperCard import as the stack it imported opens. The engine keeps a new
window below the top of the screen, but allows 16 pixels for a title bar
that is twice that (and twice again on a scaled Linux screen), and does not
look at all when a script has placed the stack: a HyperCard stack is at
0,0, and its scripts often move the card window to where it sat on a Mac.

OXT-Beyond: the move is made with messages locked, so the stack's
scripts see no moveStack they did not see before, and it does not mark the
stack as changed. It is the IDE's only: a standalone opens its windows
where the engine always has.
*/
on oxtIDEKeepTitleBarOnScreen pStack
   local tWasLocked, tDecorations, tRect, tFrame, tTitle, tEdge, tGrip
   local tArea, tReachable, tLeft, tTop, tWidth, tHeight
   if pStack is empty or not exists(pStack) then exit oxtIDEKeepTitleBarOnScreen
   -- Only a window with a title bar to grab: one that shows, of a mode
   -- the user moves (not a menu, sheet or drawer), not full screen or shaped
   if not the visible of pStack or the mode of pStack < 1 or the mode of pStack > 5 then
      exit oxtIDEKeepTitleBarOnScreen
   end if
   if the fullScreen of pStack or (the windowShape of pStack is not empty and the windowShape of pStack is not 0) then
      exit oxtIDEKeepTitleBarOnScreen
   end if
   put the decorations of pStack into tDecorations
   if tDecorations is not "default" and "title" is not among the items of tDecorations then
      exit oxtIDEKeepTitleBarOnScreen
   end if

   put the rect of pStack into tRect
   -- The frame: the title bar above the card and the border round it, at
   -- least what the platforms draw while the window manager has not said
   put the effective rect of pStack into tFrame
   put max(32, item 2 of tRect - item 2 of tFrame) into tTitle
   put max(8, item 1 of tRect - item 1 of tFrame) into tEdge
   put item 3 of tRect - item 1 of tRect into tWidth
   put item 4 of tRect - item 2 of tRect into tHeight
   -- enough of the title bar to take hold of, or all of a narrow one
   put min(64, tWidth + 2 * tEdge) into tGrip

   -- Reachable on any screen: the whole height of the title bar inside
   -- its working area, and tGrip of its width
   put false into tReachable
   repeat for each line tArea in the working screenRects
      if item 2 of tRect - tTitle >= item 2 of tArea and item 2 of tRect <= item 4 of tArea \
            and min(item 3 of tRect + tEdge, item 3 of tArea) - max(item 1 of tRect - tEdge, item 1 of tArea) >= tGrip then
         put true into tReachable
         exit repeat
      end if
   end repeat
   if tReachable then exit oxtIDEKeepTitleBarOnScreen

   put line (the screen of pStack) of the working screenRects into tArea
   if tArea is empty then put line 1 of the working screenRects into tArea
   if item 3 of tArea <= item 1 of tArea or item 4 of tArea <= item 2 of tArea then
      exit oxtIDEKeepTitleBarOnScreen
   end if
   put item 1 of tRect into tLeft
   put item 2 of tRect into tTop
   if tTop - tTitle < item 2 of tArea then
      put item 2 of tArea + tTitle into tTop
   else if tTop > item 4 of tArea - tTitle then
      put max(item 2 of tArea + tTitle, item 4 of tArea - tHeight - tEdge) into tTop
   end if
   if tLeft + tWidth + tEdge < item 1 of tArea + tGrip then
      put item 1 of tArea + tEdge into tLeft
   else if tLeft - tEdge > item 3 of tArea - tGrip then
      put max(item 1 of tArea + tEdge, item 3 of tArea - tWidth - tEdge) into tLeft
   end if
   if tLeft is not item 1 of tRect or tTop is not item 2 of tRect then
      put the lockMessages into tWasLocked
      lock messages
      set the topLeft of pStack to tLeft, tTop
      set the lockMessages to tWasLocked
   end if
end oxtIDEKeepTitleBarOnScreen

/*
Summary: Get the screenRect for a stack based on the screen the stack is on

Parameters:
pStackName (string): The name of a stack
pWorking (boolean): If true return the loc relative to OS screen furniture rather than the full screen

Returns: The screenRect of the screen the stack is on
*/
function oxtIDEStackScreenRect pStackName, pWorking
   local tRect
   if pWorking then
      put line (the screen of stack pStackName) of the working screenRects into tRect
   else
      put line (the screen of stack pStackName) of the screenRects into tRect
   end if
   if tRect is empty then
      return 0,0,0,0
   end if
   
   return tRect
end oxtIDEStackScreenRect

on oxtIDEActionNewMainstack pStackType
   local tNewLongID
   if  pStackType is "default" then
      oxtIDENewMainstack
   else if pStackType is "script only" then
      oxtIDEActionNewScriptOnlyStack
   else
      # Parse the tag to look for size
      set the itemdel to "("
      delete item 1 of pStackType
      delete the last char of pStackType
      set the itemdel to "x"
      
      # Check that the width and height are valid numbers
      if item 1 of pStackType is a number and item 2 of pStackType is a number then
         oxtIDENewMainstack item 1 of pStackType, item 2 of pStackType
      else
         oxtIDENewMainstack
      end if
   end if
   
   # name the new stack & Return the created stack long id (tperry 23-12-24)
   put the result into tNewLongID
  if the cAskForNewStackRename of stack "revPreferences" is true then send tNameNewStack(tNewLongID) to me in 10 ticks
   return tNewLongID
end oxtIDEActionNewMainstack

on oxtIDEActionNewCard
   local tFilterStack
   put the short name of the topStack into tFilterStack
   if oxtFilterStacksList(tFilterStack) is empty then 
      oxtIDEActionNewMainstack "default"
   end if
   set the defaultStack to the topStack 
   local tCardID
   create card
   put the long id of it into tCardID
   oxtIDESetEdited the short name of this stack
   ideMessageSend "ideNewCard tCardID"
   
   # Return the card id
   return tCardID
end oxtIDEActionNewCard

on oxtIDEActionDeleteCard
   oxtIDEDeleteCard the long id of this card of the topStack
end oxtIDEActionDeleteCard

on oxtIDEDeleteCard pLongID
   answer error "Are you sure you want to delete" && the long name of pLongID & "?" with "Yes" or "No"
   if it is not "yes" then exit oxtIDEDeleteCard
   delete pLongID
   
  oxtIDESetEdited the short name of ideStackOfObject(pLongID)
end oxtIDEDeleteCard

/*
Creates a new script only stack in memory.

Associations: stack

pName (String): The name of the script only stack.

Example:
oxtIDENewScriptOnlyStack "MyNewScriptOnlyStack"

Tags: ide
*/
on oxtIDENewScriptOnlyStack pName
   oxtIDENewScriptOnlyStackWithScript pName
   if the result is empty then
      return it for value
   else
      return the result for error
   end if
end oxtIDENewScriptOnlyStack

/*
Creates a new script only stack in memory with a given script.

Associations: stack

pName (String): The name of the script only stack.
pScript (String): The script of the stack.

Example:
oxtIDENewScriptOnlyStack "MyNewScriptOnlyStack"

The result:
An error string if the stack could not be created

It:
The long id of the newly created stack

Tags: ide
*/
on oxtIDENewScriptOnlyStackWithScript pName, pScript
   if pName is empty then return __revIDEError("Script only stacks cannot be created without a name") for error
   if there is a stack pName then return "A stack with that name already exists" for error
   
   local tLongID
   create script only stack pName
   put it into tLongID
   
   set the script of tLongID to pScript
   
   edit the script of tLongID
   return tLongID for value
end oxtIDENewScriptOnlyStackWithScript

on oxtIDEActionNewScriptOnlyStack
   # Get the name of the stack
   ask oxtIDELocalise("Please enter a name for the script only stack")
   if the result is "cancel" then exit oxtIDEActionNewScriptOnlyStack
   if it is empty then exit oxtIDEActionNewScriptOnlyStack

   # Create script only
   oxtIDENewScriptOnlyStack it

   # If an error occurred, tell the user
   if the result is not empty then
      answer the result
   end if
end oxtIDEActionNewScriptOnlyStack

on oxtIDENewSubstack
   # Get the current stack
   local tCurrentStack
   put the short name of the topStack into tCurrentStack
   oxtIDENewSubstackOfStack tCurrentStack
end oxtIDENewSubstack

/*
Creates a new substack.

Associations: stack

pStack (String): The long ID of the stack to attach the substack to.

Example:
oxtIDENewSubstackOfStack the long ID of the topstack

Tags: ide
*/
on oxtIDENewSubstackOfStack pStack
   lock screen
   if the mainStack of stack pStack is not pStack then put the mainStack of stack pStack into pStack
   
   # Create a new stack
   oxtIDENewMainstack
   
   # Make the new stack a substack of the current stack
   set the mainStack of the topStack to pStack
   unlock screen
end oxtIDENewSubstackOfStack

on oxtIDEActionOpenStack
   # Popup a file choose
   oxtIDEAnswerFileWithTypes "stack,all"
   
   # Get the path of to the file
   local tStackFilePaths
   put the result into tStackFilePaths
   
   repeat for each line tStackFilePath in tStackFilePaths
      # Check the stack exists
      if there is not a file tStackFilePath then exit oxtIDEActionOpenStack
      
      -- OXT-Beyond: the web IDE keeps the stack in the browser's storage,
      -- where saving it keeps it (revWebIDELibrary)
      if oxtEnvironmentIsWeb() then put oxtWebIDEKeepFile(tStackFilePath) into tStackFilePath
      
      # Open the stack
      -- tperry 21-1-25 -- caution prompt when opening stacks
      if the cDontUseCaution of stack "revPreferences" is true then
         -- we aren't using caution prompt
         oxtIDEOpenStack tStackFilePath
      else if oxtIDECautionBeforeOpening(tStackFilePath) then
         -- OXT-Beyond: the warning in the look of Learn (revKitDialog),
         -- which asked and opened the stack if the user chose to
      else
         -- we use caution prompt (default)
         local tOldDelim
         local tCautionStack
         put the itemdelimiter into tOldDelim
         set the itemdelimiter to slash
         put item 1 to -3 of the filename of stack "revMenubar" & "/cautionUponOpening.oxtstack" into tCautionStack
         open stack tCautionStack
         if there is a fld "infotext" of cd 1 of stack tCautionStack then
            set the cfilename of stack tCautionStack to tStackFilePath
            put the last item of tStackFilePath into line 4 of fld "infotext" of cd 1 of stack tCautionStack
         end if
         set the itemdelimiter to tOldDelim
      end if
   end repeat
   
   -- we should create a thumbnail for it
   send "generateThumbOfStack" to stack "revIDElibrary"
end oxtIDEActionOpenStack

-- OXT-Beyond: the warning before a stack opens (Preferences, "Use caution
-- when opening stacks"), in the look of Learn: the classic window's text,
-- its Peek and its Continue to open, with a Cancel. True when it was
-- shown, whatever the user chose; false when the classic window
-- (cautionUponOpening.oxtstack) is to be shown instead: with the Option
-- (Alt) key down, in the web IDE, or when the dialog cannot open. As the
-- classic window's button does, Continue to open opens the stack with
-- open stack.
private function oxtIDECautionBeforeOpening pStackFilePath
   local tSpec, tChoice, tName, tError
   if the optionKey is down or oxtEnvironmentIsWeb() then
      return false
   end if
   set the itemDelimiter to slash
   put the last item of pStackFilePath into tName
   set the itemDelimiter to comma
   put "Before the stack opens" into tSpec["title"]
   put "Open this stack?" into tSpec["heading"]
   put tName into tSpec["subheading"]
   put "triangle-alert" into tSpec["icon"]
   put "amber" into tSpec["tone"]
   put "Opening a stack starts its scripts, and they can do anything a program on this computer can do." into tSpec["callout"]
   put "caution" into tSpec["calloutKind"]
   put "If you are not sure you trust the scripts in this stack, press Peek. It reads the stack's file as text, to give you an idea of the scripts it contains, and runs none of them." & return & return & \
         "Once you are happy, press Continue to open: the stack opens as usual, and its scripts run." into tSpec["text"]
   put pStackFilePath into tSpec["peek"]
   put "Cancel" & return & "Continue to open" into tSpec["buttons"]
   put "Cancel" into tSpec["cancel"]
   if not oxtIDEKitDialog(tSpec, tChoice) then
      return false
   end if
   if tChoice is "Continue to open" then
      if there is a file pStackFilePath then
         try
            open stack pStackFilePath
         catch tError
         end try
      else
         answer error "Sorry, the stack to be opened no longer exists at the expected location." with "Cancel"
      end if
   end if
   return true
end oxtIDECautionBeforeOpening

/*
Asks the user something in a dialog in the look of Learn, Home and the
About window.

pSpec (array): What the dialog shows: its "title", "heading",
"subheading", "icon", "tone", "callout", "text", "code", "detail",
"choices", "buttons" and "cancel", with the others described at the top of
Toolset/palettes/kitdialog/revkitdialog.livecodescript).

rChoice: The label of the button pressed, or the value of the choice
chosen; the "cancel" of pSpec when the window was closed or Escape
pressed.

Example:
local tSpec, tChoice
put "Save the changes?" into tSpec["heading"]
put "Don't Save" & return & "Save" into tSpec["buttons"]
if oxtIDEKitDialog(tSpec, tChoice) then
   -- tChoice is "Don't Save" or "Save"
end if

Returns (boolean): True when the dialog was shown and the user chose;
false when it was not shown, and the caller asks the way it did before
(with answer): when the dialog's file is missing or it cannot open, and in
the web IDE.

Description:
The dialog is modal. It changes nothing of answer, which a user's stack
calls: it is for the IDE's own questions, each of which keeps its answer
dialog for when this one is not shown.

References: answer (command)

Tags: ide
*/
function oxtIDEKitDialog pSpec, @rChoice
   local tFile, tError
   put empty into rChoice
   if oxtEnvironmentIsWeb() then
      return false
   end if
   put oxtIDESpecialFolderPath("Toolset") & "/palettes/kitdialog/revkitdialog.livecodescript" into tFile
   if there is no file tFile then
      return false
   end if
   try
      dispatch "oxtKitDialogAsk" to stack tFile with pSpec
      if it is not "handled" then
         return false
      end if
      put the result into rChoice
   catch tError
      return false
   end try
   return true
end oxtIDEKitDialog

/*
Packs a stack for the OXT Community Stacks, the gallery of stacks that
anybody can play in a web browser (File > Share Stack...).

pStack (optional): A reference to the stack, or to one of its substacks:
the stack's whole file is packed. The topStack when empty.

pFolder (optional): The folder the package is written to. The Desktop
when empty.

Example:
oxtIDEActionShareStack the long id of stack "Beat Box"

Description:
Asks for what the gallery shows about the stack (a title, the author's
name, what it does, a licence), takes a picture of its current card, and
writes one .zip to the Desktop: the stack's file as it was last saved,
with a listing and the picture. The author attaches that file to a post
on the forum, and an admin of the gallery adds it.

Nothing of the stack is changed, and nothing is sent anywhere: the window
is Toolset/palettes/share/revsharestack.livecodescript, and it opens the
forum, in the browser, only when the user presses Open the Forum.

A stack with changes that are not saved is offered a Save first. A stack
the gallery would refuse (one with a password, one that loads externals
of its own) is not packed, and the user is told why.

The result is the package's path, or empty when none was made.

Tags: ide
*/
command oxtIDEActionShareStack pStack, pFolder
   local tFile, tMain, tName, tSpec, tChoice, tResult, tError, tAsked, tHadFile, tSaved
   if oxtEnvironmentIsWeb() then
      return empty
   end if
   put oxtIDESpecialFolderPath("Toolset") & "/palettes/share/revsharestack.livecodescript" into tFile
   if there is no file tFile then
      answer error "Share Stack is missing from this copy of OXT-Beyond." with "OK"
      return empty
   end if
   if pStack is empty then
      put the long id of the topStack into pStack
   end if
   if not exists(pStack) then
      return empty
   end if
   put the long id of stack (the mainStack of pStack) into tMain
   put the short name of tMain into tName

   -- The package holds the stack's file as it is on the disk, so changes
   -- that are not saved would stay behind
   if the effective filename of tMain is empty or __shareStackIsEdited(tMain) then
      put "Share Stack" into tSpec["title"]
      put "Save your stack first?" into tSpec["heading"]
      put tName into tSpec["subheading"]
      put "hard-drive" into tSpec["icon"]
      put "violet" into tSpec["tone"]
      if the effective filename of tMain is empty then
         put "This stack has not been saved yet. Share Stack packs the stack's file, so it needs one." into tSpec["text"]
         put "Cancel" & return & "Save and Continue" into tSpec["buttons"]
      else
         put "This stack has changes that are not saved. Share Stack packs the stack's file as it was last saved, so they would be left out." into tSpec["text"]
         put "Cancel" & return & "Share As Last Saved" & return & "Save and Continue" into tSpec["buttons"]
      end if
      put "Cancel" into tSpec["cancel"]
      put oxtIDEKitDialog(tSpec, tChoice) into tAsked
      if not tAsked then
         if the effective filename of tMain is empty then
            answer question tSpec["text"] with "Cancel" or "Save and Continue"
         else
            answer question tSpec["text"] with "Cancel" or "Share As Last Saved" or "Save and Continue"
         end if
         put it into tChoice
      end if
      if tChoice is "Save and Continue" then
         put the effective filename of tMain is not empty into tHadFile
         oxtIDESaveStack tMain
         put the result into tSaved
         -- (a save that failed, or that the user gave up at its question
         -- about the file's format, says so in its result, and has told
         -- the user: the file on the disk is still the old one, and the
         -- user asked for the changes to go with the stack)
         if tHadFile and tSaved is not empty then
            return empty
         end if
         -- (a stack saved for the first time is named after its file)
         if not exists(tMain) then
            put the long id of the topStack into tMain
            put the long id of stack (the mainStack of tMain) into tMain
         end if
         if the effective filename of tMain is empty then
            return empty
         end if
      else if tChoice is not "Share As Last Saved" then
         return empty
      end if
   end if

   try
      dispatch "oxtShareStackShow" to stack tFile with tMain, pFolder
      put the result into tResult
      if it is not "handled" then
         put "error: Share Stack could not open." into tResult
      end if
   catch tError
      put "error: Share Stack could not open." into tResult
   end try
   if tResult is empty then
      return empty
   end if
   if tResult begins with "error:" then
      put word 2 to -1 of tResult into tResult
      put empty into tSpec
      put "Share Stack" into tSpec["title"]
      put "This stack cannot be shared yet" into tSpec["heading"]
      put tName into tSpec["subheading"]
      put "info" into tSpec["icon"]
      put "amber" into tSpec["tone"]
      put tResult into tSpec["text"]
      put "OK" into tSpec["buttons"]
      put "OK" into tSpec["cancel"]
      if not oxtIDEKitDialog(tSpec, tChoice) then
         answer information tResult with "OK"
      end if
      return empty
   end if

   -- Packed: what to do with the file, until the user is done
   __shareStackPacked tResult
   return tResult
end oxtIDEActionShareStack

-- True when the stack pMain, or one of its substacks, has changes the
-- IDE knows are not saved
private function __shareStackIsEdited pMain
   local tStack
   if oxtIDEStackIsEdited(the short name of pMain) then
      return true
   end if
   repeat for each line tStack in the substacks of pMain
      if oxtIDEStackIsEdited(tStack) then
         return true
      end if
   end repeat
   return false
end __shareStackIsEdited

-- Tells the user that the package pPackage is made and how to share it,
-- with buttons that show the file and open the forum; it stays until the
-- user presses Done
private command __shareStackPacked pPackage
   local tSpec, tChoice, tFileName, tFolder, tWhere
   set the itemDelimiter to slash
   put the last item of pPackage into tFileName
   put item 1 to -2 of pPackage into tFolder
   set the itemDelimiter to comma
   if tFolder is specialFolderPath("desktop") then
      put "on your Desktop" into tWhere
   else
      put "in" && tFolder into tWhere
   end if
   put "Share Stack" into tSpec["title"]
   put "Your stack is packed" into tSpec["heading"]
   put tFileName into tSpec["subheading"]
   put "package" into tSpec["icon"]
   put "emerald" into tSpec["tone"]
   put "The file" && tFileName && "is" && tWhere & ". It holds your stack, its picture and what you said about it." & return & return & \
         "To share it:" & return & \
         "- Press Open the Forum, and start a new post." & return & \
         "- Attach the file to your post, and say that you would like it in the community stacks." & return & \
         "- Somebody who looks after the gallery checks it and adds it. Nothing is published before that." into tSpec["text"]
   put "Nothing has been sent anywhere. The file stays on this computer until you post it." into tSpec["callout"]
   put "note" into tSpec["calloutKind"]
   put "Show the File" & return & "Open the Forum" & return & "Done" into tSpec["buttons"]
   put "Done" into tSpec["cancel"]
   repeat
      if not oxtIDEKitDialog(tSpec, tChoice) then
         answer information "Your stack is packed: the file" && tFileName && "is" && tWhere & "." & return & return & \
               "To share it, attach it to a post on the OpenXTalk forum and say that you would like it in the community stacks." \
               with "Show the File" or "Open the Forum" or "Done"
         put it into tChoice
      end if
      switch tChoice
         case "Show the File"
            __shareStackReveal pPackage
            break
         case "Open the Forum"
            launch url "https://openxtalk.org/forum/"
            break
         default
            exit repeat
      end switch
   end repeat
end __shareStackPacked

-- Shows the file pFile in the desktop's file manager: selected, where the
-- desktop has a way to (the Finder, the Explorer), else its folder
private command __shareStackReveal pFile
   local tFolder, tPath, tSaved, tError
   set the itemDelimiter to slash
   put item 1 to -2 of pFile into tFolder
   set the itemDelimiter to comma
   try
      switch the platform
         case "MacOS"
            put pFile into tPath
            replace "'" with "'\''" in tPath
            get shell("open -R '" & tPath & "'")
            break
         case "Win32"
            put pFile into tPath
            replace slash with "\" in tPath
            put the hideConsoleWindows into tSaved
            set the hideConsoleWindows to true
            get shell("explorer.exe /select," & quote & tPath & quote)
            set the hideConsoleWindows to tSaved
            break
         default
            launch document tFolder
      end switch
   catch tError
      launch document tFolder
   end try
end __shareStackReveal

/*
Opens the Community Stacks window, the gallery of stacks that people
share, in the IDE (File > Community Stacks...).

pSite (optional): The gallery's site. The OXT Community Stacks' own when
empty, which is what the menu gives.

pPublicKey (optional): The key the gallery's list is checked with. The
OXT Community Stacks' own when empty.

pMode (optional): "libraries" to show the gallery's script libraries;
its stacks otherwise.

Example:
oxtIDEActionCommunityStacks

Description:
The window (Toolset/palettes/community/revcommunitystacks.livecodescript)
asks the gallery's site for its list of stacks and shows it only when the
list carries the gallery's signature. Each stack can be played in the
browser, on the gallery's site, where it runs in a box that keeps it away
from the computer; its scripts can be read there; and a copy of it can be
brought to this computer (<oxtIDECommunityStacksGetCopy>).

The gallery's script libraries are listed in the same window, under
Libraries: each can be read there and installed
(<oxtIDECommunityLibraryInstall>). pMode "libraries" opens the window
on them.

It opens nothing of a stack by itself and sends nothing but requests for
the gallery's files. Not in the web IDE, where the gallery is a page
away.

The result is empty, or "error: " and why the window did not open.

References: oxtIDECommunityStacksGetCopy (command), oxtIDECommunityLibraryInstall (command), oxtIDEActionShareStack (command)

Tags: ide
*/
command oxtIDEActionCommunityStacks pSite, pPublicKey, pMode
   local tFile, tError
   if oxtEnvironmentIsWeb() then
      return empty
   end if
   put __communityStacksFile() into tFile
   try
      if there is no file tFile then
         throw "missing"
      end if
      dispatch "oxtCommunityStacksShow" to stack tFile with pSite, pPublicKey, pMode
      if it is not "handled" then
         throw "unhandled"
      end if
   catch tError
      answer error "The Community Stacks window could not open." with "OK"
      return "error: The Community Stacks window could not open."
   end try
   return empty
end oxtIDEActionCommunityStacks

private function __communityStacksFile
   return oxtIDESpecialFolderPath("Toolset") & "/palettes/community/revcommunitystacks.livecodescript"
end __communityStacksFile

/*
Brings a copy of a stack of the Community Stacks to this computer, after
asking, and offers to open it for looking at (the window's Get a Copy).

pEntry (array): The stack, as the gallery's list gives it
(oxtCommunityStacksParse).

pSite (optional): The gallery's site; the OXT Community Stacks' own when
empty.

pFolder (optional): The folder copies are kept in; the folder OXT
Community Stacks in Documents when empty.

Description:
A stack is a program, and this is where the user is told so: the first
dialog says what a copy is and that the browser is the safe place to try
a stack, and nothing is fetched unless Get a Copy is pressed there.

The copy is then fetched and checked: the download and every file in it
must be the bytes that the gallery's signed list names, and only the
files it names are written, into a folder of their own. A copy the user
has changed is never written over.

The last dialog shows where the copy is, and opens it when asked: Open It
to Look opens it with the pointer tool, and without running any of its
opening scripts. That is no promise about what the stack does once it is
used; the dialog says that too. Open and Run opens it as File > Open
does, with the browse tool, its opening scripts running: a stack that
draws what it shows as it opens shows its cards bare when it is opened to
look at (richmond62, openxtalk.org p=26654), and the dialog says that.

The result is the path of the copy's main file, empty when the user
chose not to, or "error: " and why there is no copy.

References: oxtIDEActionCommunityStacks (command)

Tags: ide
*/
command oxtIDECommunityStacksGetCopy pEntry, pSite, pFolder
   local tFile, tSpec, tChoice, tResult, tError, tFileName, tFolder, tOpened
   if oxtEnvironmentIsWeb() or pEntry is not an array then
      return empty
   end if
   put __communityStacksFile() into tFile

   -- Ask first: what a copy is
   put "Community Stacks" into tSpec["title"]
   put "Get a copy of this stack?" into tSpec["heading"]
   put pEntry["title"] && "by" && pEntry["author"] into tSpec["subheading"]
   put "copy" into tSpec["icon"]
   put "violet" into tSpec["tone"]
   put "Its file is brought to this computer, into the folder OXT Community Stacks in your Documents, " & \
         "and checked: it must be exactly the file that the gallery lists." & return & return & \
         "A copy is for reading how a stack is made, and for learning from it." into tSpec["text"]
   put "A stack is a program. The gallery's checker and a person read this one before it was listed, " & \
         "but nobody can promise what a program does. To try a stack, play it in your browser: " & \
         "there it cannot reach your computer." into tSpec["callout"]
   put "note" into tSpec["calloutKind"]
   put "Cancel" & return & "Get a Copy" into tSpec["buttons"]
   put "Cancel" into tSpec["cancel"]
   if not oxtIDEKitDialog(tSpec, tChoice) then
      answer information "Get a copy of" && pEntry["title"] & "?" & return & return & \
            "A stack is a program. To try one, play it in your browser, where it cannot reach your computer. " & \
            "A copy is for reading how it is made." with "Cancel" or "Get a Copy"
      put it into tChoice
   end if
   if tChoice is not "Get a Copy" then
      return empty
   end if

   -- Fetch it and check it
   lock cursor
   set the cursor to watch
   try
      dispatch "oxtCommunityStacksGet" to stack tFile with pEntry, pFolder, pSite
      put the result into tResult
      if it is not "handled" then
         put "error: The copy could not be fetched." into tResult
      end if
   catch tError
      put "error: The copy could not be fetched." into tResult
   end try
   unlock cursor
   if tResult begins with "error:" then
      __communityStacksSay "No copy was made", pEntry["title"], word 2 to -1 of tResult
      return tResult
   end if

   -- The copy is there: what to do with it, until the user is done
   set the itemDelimiter to slash
   put the last item of tResult into tFileName
   put item 1 to -2 of tResult into tFolder
   set the itemDelimiter to comma
   put empty into tSpec
   put "Community Stacks" into tSpec["title"]
   put "Your copy is ready" into tSpec["heading"]
   put tFileName into tSpec["subheading"]
   put "check" into tSpec["icon"]
   put "emerald" into tSpec["tone"]
   put "It is in" && tFolder & ", and it is exactly the file that the gallery lists." & return & return & \
         "Open It to Look opens it with the pointer tool, the one for looking and changing, " & \
         "and runs none of its opening scripts, so a stack that draws its screen as it opens shows its cards bare." & return & return & \
         "Open and Run opens it as File > Open does, with the browse tool: its opening scripts run, as your own stacks' do." into tSpec["text"]
   put "Once it is open it is a stack like any other of yours: its scripts run when you choose the browse tool and use it." into tSpec["callout"]
   put "note" into tSpec["calloutKind"]
   put "Show the Folder" & return & "Done" & return & "Open and Run" & return & "Open It to Look" into tSpec["buttons"]
   put "Done" into tSpec["cancel"]
   repeat
      if not oxtIDEKitDialog(tSpec, tChoice) then
         answer information "Your copy is ready:" && tResult & return & return & \
               "Open It to Look opens it with the pointer tool and runs none of its opening scripts. " & \
               "Its scripts run once you choose the browse tool and use it. " & \
               "Open and Run opens it as File > Open does, its opening scripts running." \
               with "Show the Folder" or "Done" or "Open and Run" or "Open It to Look"
         put it into tChoice
      end if
      switch tChoice
         case "Show the Folder"
            __shareStackReveal tResult
            break
         case "Open It to Look"
            try
               dispatch "oxtCommunityStacksOpenToRead" to stack tFile with tResult
               put the result into tOpened
            catch tError
               put "error: The copy could not be opened." into tOpened
            end try
            __communityStacksOpened tOpened, tResult, tFileName
            exit repeat
            break
         case "Open and Run"
            -- (sent, not called: see oxtIDECommunityStacksRunCopy)
            send "oxtIDECommunityStacksRunCopy tResult, tFileName" to me in 0 milliseconds
            exit repeat
            break
         default
            exit repeat
      end switch
   end repeat
   return tResult
end oxtIDECommunityStacksGetCopy

/*
Opens a copy of a stack of the Community Stacks to run it: Open and Run in
the dialog after Get a Copy (oxtIDECommunityStacksGetCopy).

pFile (string): The path of the copy's main file

pFileName (string): Its name, as the dialog showed it

Description:
The copy opens as File > Open opens a stack, with the browse tool and its
opening scripts running, unless it is one the IDE would take for a part
of itself (oxtCommunityStacksOpenToRun says why, and the user is told).
oxtIDECommunityStacksGetCopy sends this, and does not call it: what
called that (the Community Stacks window's Get a Copy) waits with a try
around it, and while a try is waiting the engine shows no error. So an
error of the copy's own opening scripts would be lost there; here nothing
waits under it, and the IDE shows it as it shows any stack's (Codex
review of #617).

References: oxtIDECommunityStacksGetCopy (command)

Tags: ide
*/
command oxtIDECommunityStacksRunCopy pFile, pFileName
   local tOpened
   if oxtEnvironmentIsWeb() or pFile is empty then
      exit oxtIDECommunityStacksRunCopy
   end if
   dispatch "oxtCommunityStacksOpenToRun" to stack __communityStacksFile() with pFile
   put the result into tOpened
   __communityStacksOpened tOpened, pFile, pFileName
end oxtIDECommunityStacksRunCopy

-- After a copy was opened (pOpened is empty), or was not (pOpened is
-- "error: " and why): the copy's file pFile among the recent stacks, or
-- the user told why it is not open
private command __communityStacksOpened pOpened, pFile, pFileName
   local tError
   if pOpened begins with "error:" then
      __communityStacksSay "The copy was not opened", pFileName, word 2 to -1 of pOpened
   else
      try
         oxtIDEAddRecentStack pFile
      catch tError
      end try
   end if
end __communityStacksOpened

/*
Installs a script library of the Community Stacks' gallery, after asking
(the Community Stacks window's Install, with Libraries in front).

pEntry (array): The library, as the gallery's list gives it
(oxtCommunityLibrariesParse).

pSite (optional): The gallery's site; the OXT Community Stacks' own when
empty.

pFolder (optional): The folder the package is fetched into before it is
installed; a folder of the temporary folder when empty. The package is
deleted from it once it is installed.

Description:
A library has no box around it: once installed it runs as the user's own
scripts do, for every stack. The first dialog says so, and nothing is
fetched unless Install is pressed there.

The package is then fetched and checked: it must be the bytes that the
gallery's signed list names, with every file the list names in it, and
a manifest that names the library the list does. Only then is it given
to the Extension Manager (oxtIDEExtensionInstall), which installs it
as it installs any extension, in place of an older version of it, and
which lists it and uninstalls it afterwards.

The result is "installed", empty when the user chose not to, or
"error: " and why it was not installed.

References: oxtIDEActionCommunityStacks (command)

Tags: ide
*/
command oxtIDECommunityLibraryInstall pEntry, pSite, pFolder
   local tFile, tSpec, tChoice, tResult, tError, tStatus, tVersion
   if oxtEnvironmentIsWeb() or pEntry is not an array then
      return empty
   end if
   put __communityStacksFile() into tFile

   -- Ask first: what installing a library means
   put "Community Stacks" into tSpec["title"]
   put "Install this library?" into tSpec["heading"]
   put pEntry["title"] && "by" && pEntry["author"] & ", version" && pEntry["version"] into tSpec["subheading"]
   put "package" into tSpec["icon"]
   put "violet" into tSpec["tone"]
   put "It is added to OXT-Beyond as the Extension Manager adds any extension, and it loads each time " & \
         "OXT-Beyond starts. Its commands and functions are then there for every stack you open. " & \
         "The Extension Manager lists it, and uninstalls it." & return & return & \
         "Its package is checked first: it must be exactly the one that the gallery lists." into tSpec["text"]
   put "A library runs on this computer as your own scripts do: there is no box around it. " & \
         "The gallery's checker and a person read every line of it before it was listed, " & \
         "but nobody can promise what a program does. Install libraries only from people you trust." into tSpec["callout"]
   put "caution" into tSpec["calloutKind"]
   put "Cancel" & return & "Install" into tSpec["buttons"]
   put "Cancel" into tSpec["cancel"]
   if not oxtIDEKitDialog(tSpec, tChoice) then
      answer warning "Install" && pEntry["title"] & "?" & return & return & \
            "A library runs on this computer as your own scripts do: there is no box around it. " & \
            "Install libraries only from people you trust." with "Cancel" or "Install"
      put it into tChoice
   end if
   if tChoice is not "Install" then
      return empty
   end if

   -- Fetch it and check it
   lock cursor
   set the cursor to watch
   try
      dispatch "oxtCommunityLibrariesGet" to stack tFile with pEntry, pFolder, pSite
      put the result into tResult
      if it is not "handled" then
         put "error: The library could not be fetched." into tResult
      end if
   catch tError
      put "error: The library could not be fetched." into tResult
   end try
   unlock cursor
   if tResult begins with "error:" then
      __communityStacksSay "The library was not installed", pEntry["title"], word 2 to -1 of tResult
      return tResult
   end if

   -- The Extension Manager installs it (and says itself what went wrong)
   try
      oxtIDEExtensionInstall tResult
   catch tError
   end try
   if there is a file tResult then
      delete file tResult
   end if
   put oxtIDEExtensionProperty(pEntry["name"], "status") into tStatus
   put oxtIDEExtensionProperty(pEntry["name"], "version") into tVersion
   if tStatus is not "installed" or tVersion is not pEntry["version"] then
      __communityStacksSay "The library was not installed", pEntry["title"], \
            "The Extension Manager could not install its package."
      return "error: The Extension Manager could not install its package."
   end if

   put empty into tSpec
   put "Community Stacks" into tSpec["title"]
   put "The library is installed" into tSpec["heading"]
   put pEntry["title"] && "by" && pEntry["author"] & ", version" && pEntry["version"] into tSpec["subheading"]
   put "check" into tSpec["icon"]
   put "emerald" into tSpec["tone"]
   put "Its commands and functions are ready for your stacks now, and each time OXT-Beyond starts." & return & return & \
         "The Extension Manager (Tools > Extension Manager) lists it as" && pEntry["name"] & ", and uninstalls it." into tSpec["text"]
   put "OK" into tSpec["buttons"]
   put "OK" into tSpec["cancel"]
   if not oxtIDEKitDialog(tSpec, tChoice) then
      answer information "The library" && pEntry["title"] && "is installed." with "OK"
   end if
   return "installed"
end oxtIDECommunityLibraryInstall

-- Tells the user something of the Community Stacks that went wrong
private command __communityStacksSay pHeading, pSubheading, pText
   local tSpec, tChoice
   put "Community Stacks" into tSpec["title"]
   put pHeading into tSpec["heading"]
   put pSubheading into tSpec["subheading"]
   put "info" into tSpec["icon"]
   put "amber" into tSpec["tone"]
   put pText into tSpec["text"]
   put "OK" into tSpec["buttons"]
   put "OK" into tSpec["cancel"]
   if not oxtIDEKitDialog(tSpec, tChoice) then
      answer information pHeading & return & return & pText with "OK"
   end if
end __communityStacksSay

-- The stack the last oxtIDEImportHyperCardStack imported
local sHyperCardImported

/*
Asks for a HyperCard stack and imports it (File > Import Stack >
HyperCard Stack...).

Example:
oxtIDEActionImportHyperCardStack

Description:
HyperCard stacks have no file extension and, outside macOS, no file
type, so the dialog lists all files; on macOS it lists the files of type
STAK first. The stack is imported by <oxtIDEImportHyperCardStack>.
A Mac disk image (a floppy or CD image with an HFS volume) can be chosen
too: a second dialog lists the stacks on it, and the one chosen is
imported with its resource fork by <oxtIDEImportHyperCardFromDiskImage>.
A disk image whose stacks cannot be read, an HFS+ volume or a compressed
.dmg, is named as one (oxtHyperCardImageProblem), not called "not a
HyperCard stack".

References: oxtIDEImportHyperCardStack (command), oxtIDEImportHyperCardFromDiskImage (command), oxtIDEActionOpenStack (command)

Tags: ide
*/
on oxtIDEActionImportHyperCardStack
   local tTypesA
   if the platform is "MacOS" then
      put oxtIDELocalise("HyperCard Stacks") & "||STAK|" into tTypesA[1]
      put __answerGetTypeString("all") into tTypesA[2]
   else
      put __answerGetTypeString("all") into tTypesA[1]
   end if
   oxtIDEAnswerFile "", oxtIDELocalise("Please select a HyperCard stack or a disk image"), "", tTypesA, true

   local tFilePath
   put line 1 of the result into tFilePath
   if tFilePath is empty or there is not a file tFilePath then exit oxtIDEActionImportHyperCardStack
   -- OXT-Beyond: a disk image holding stacks
   put empty into sHyperCardImported
   if oxtHyperCardIsDiskImage(tFilePath) then
      oxtIDEImportHyperCardFromDiskImage tFilePath
   else if not __revIDEIsHyperCardFile(tFilePath) and oxtHyperCardImageProblem(tFilePath) is not empty then
      -- OXT-Beyond: a disk image the library knows but does not read (an
      -- HFS+ volume, a compressed .dmg) is not "not a HyperCard stack"
      answer error oxtIDELocalise("This disk image cannot be read:") && tFilePath & cr & \
            oxtHyperCardImageProblem(tFilePath)
   else
      oxtIDEImportHyperCardStack tFilePath
   end if
   -- OXT-Beyond: what came in and what is missing, unless turned off (the
   -- preference cHyperCardImportSummary set to false)
   if the result is empty and sHyperCardImported is not empty and there is a sHyperCardImported \
         and oxtIDEGetPreference("cHyperCardImportSummary") is not false then
      send "__revIDEShowHyperCardSummary sHyperCardImported, the hcImportStat" to me in 100 milliseconds
   end if
end oxtIDEActionImportHyperCardStack

-- A window with oxtHyperCardImportSummary's text for the stack just
-- imported, which a person can read, copy and close
command __revIDEShowHyperCardSummary pStack, pImportLog
   local tText, tName, tDefault
   try
      put oxtHyperCardImportSummary(pStack, pImportLog) into tText
   catch tError
      exit __revIDEShowHyperCardSummary
   end try
   if tText is empty then exit __revIDEShowHyperCardSummary
   put "revHyperCardImportSummary" into tName
   put the defaultStack into tDefault
   lock messages
   if there is not a stack tName then
      create invisible stack tName
      set the width of stack tName to 520
      set the height of stack tName to 360
      set the resizable of stack tName to false
      set the defaultStack to tName
      create field "Summary"
      set the rect of field "Summary" to 10, 10, 510, 312
      set the lockText of field "Summary" to true
      set the vScrollbar of field "Summary" to true
      set the dontWrap of field "Summary" to false
      set the threeD of field "Summary" to false
      create button "Close"
      set the rect of button "Close" to 420, 322, 510, 348
      set the script of button "Close" to "on mouseUp" & return & "close this stack" & return & "end mouseUp"
   end if
   set the title of stack tName to oxtIDELocalise("HyperCard Import:") && the short name of pStack
   set the text of field "Summary" of stack tName to tText
   -- OXT-Beyond: made open and invisible, the window stayed invisible, as
   -- modeless does not show an invisible stack: it is closed (still in
   -- memory) and made visible, and opens in the middle of the screen
   if the mode of stack tName is not 0 then close stack tName
   set the visible of stack tName to true
   set the loc of stack tName to the screenLoc
   set the defaultStack to tDefault
   unlock messages
   modeless stack tName
end __revIDEShowHyperCardSummary

/*
Imports a HyperCard stack from a Mac disk image, with its resource fork.

pImage (String): The path of the disk image: a raw HFS volume (a floppy
image), a DiskCopy 4.2 image, or a disk or CD image with an Apple
partition map (as Toast writes).

pStackPath (String): The stack's HFS path on the volume, for example
"HyperStacks:Games:Home", as oxtHyperCardImageStacks lists them; several,
one per line, are each imported. When empty, a dialog lists the stacks on
the image to choose from.

Example:
oxtIDEImportHyperCardFromDiskImage "/Users/me/HyperCard-Stacks.img", "HyperStacks:Home"

Returns: Empty, or an error when the image cannot be read or the import
fails.

Description:
The stack's data fork and resource fork are copied out of the image to a
temporary folder, imported from there by <oxtIDEImportHyperCardStack>
(with messages locked, as it does), and deleted. The image is only read.
HFS+ volumes are not read. Of several stacks, the first in the list is
imported last, so that it is the one in front; one that cannot be
imported does not stop the others, and a stack of the same name as one
just imported from the list, or as one already open, is left out, the
user being told which.

References: oxtIDEImportHyperCardStack (command), oxtIDEActionImportHyperCardStack (command)

Tags: ide
*/
on oxtIDEImportHyperCardFromDiskImage pImage, pStackPath
   local tError, tResult, tName, tImported, tLeftOut, i

   if there is not a file pImage then return __revIDEError("Specified file does not exist")
   if pStackPath is empty then
      put oxtHyperCardImageChoose(pImage) into pStackPath
      put the result into tError
      if tError is empty and pStackPath is empty then return empty
   end if
   if tError is not empty then
      answer error oxtIDELocalise("There was a problem reading the disk image:") && pImage & cr & tError
      return __revIDEError(tError)
   end if
   if the number of lines of pStackPath < 2 then
      __revIDEImportHyperCardFromImage pImage, pStackPath
      return the result
   end if

   -- OXT-Beyond: several, as a set of stacks that go to each other
   put empty into tError
   repeat with i = the number of lines of pStackPath down to 1
      put __revIDEHyperCardImageName(line i of pStackPath) into tName
      if __revIDEHyperCardNameTaken(tName) then
         put return & line i of pStackPath after tLeftOut
         next repeat
      end if
      put empty into sHyperCardImported
      __revIDEImportHyperCardFromImage pImage, line i of pStackPath
      put the result into tResult
      if tResult is not empty and tError is empty then put tResult into tError
      if tResult is empty and sHyperCardImported is not empty then
         put sHyperCardImported into tImported
      end if
   end repeat
   put tImported into sHyperCardImported
   if tLeftOut is not empty then
      answer information oxtIDELocalise("Left out, as a stack of that name is open:") & tLeftOut
   end if
   return tError
end oxtIDEImportHyperCardFromDiskImage

-- The name a stack of that HFS path takes here (on Windows, a name its
-- files cannot have is given back: __revIDEImportHyperCardFromImage)
private function __revIDEHyperCardImageName pStackPath
   local tName
   set the itemDelimiter to colon
   put the last item of pStackPath into tName
   replace slash with "-" in tName
   replace comma with "_" in tName
   return tName
end __revIDEHyperCardImageName

-- Whether a stack in memory has that name. "there is a stack" would also
-- open a stack file of that name it found on disk
private function __revIDEHyperCardNameTaken pName
   local tStack
   repeat for each line tStack in the mainStacks
      if tStack is pName or pName is among the lines of the subStacks of stack tStack then return true
   end repeat
   return false
end __revIDEHyperCardNameTaken

-- Imports one stack for oxtIDEImportHyperCardFromDiskImage
private command __revIDEImportHyperCardFromImage pImage, pStackPath
   local tError, tFolder, tPath, tResult

   put the temporary folder & "/oxt-hypercard-" & the milliseconds into tFolder
   create folder tFolder
   put oxtHyperCardImageExtract(pImage, pStackPath, tFolder) into tPath
   put the result into tError
   if tError is not empty then
      answer error oxtIDELocalise("There was a problem reading the disk image:") && pImage & cr & tError
      if tFolder is not empty then __revIDEDeleteHyperCardCopy tFolder
      return __revIDEError(tError)
   end if

   oxtIDEImportHyperCardStack tPath, pImage, pStackPath
   put the result into tResult
   __revIDEDeleteHyperCardCopy tFolder
   -- OXT-Beyond: a name Windows refuses for a file ("WhatIsIt?") was
   -- copied out under another (oxtHyperCardImageExtract), and the
   -- importer names the stack after its file: give it back its name
   if tResult is empty and the platform is "Win32" and sHyperCardImported is not empty \
         and there is a sHyperCardImported then
      local tName
      put __revIDEHyperCardImageName(pStackPath) into tName
      if the short name of sHyperCardImported is not tName then
         local tWasLocked
         put the lockMessages into tWasLocked
         lock messages
         set the name of sHyperCardImported to tName
         put the long id of stack tName into sHyperCardImported
         set the lockMessages to tWasLocked
      end if
   end if
   return tResult
end __revIDEImportHyperCardFromImage

-- Delete the folder oxtIDEImportHyperCardFromDiskImage copied a stack to
private command __revIDEDeleteHyperCardCopy pFolder
   local tFile
   repeat for each line tFile in files(pFolder)
      delete file (pFolder & slash & tFile)
   end repeat
   delete folder pFolder
end __revIDEDeleteHyperCardCopy

/*
Imports a HyperCard stack without running its scripts.

pFilePath (String): The path of a HyperCard stack: the stack itself, or
a MacBinary or BinHex copy of it.

pImage (String): For a stack copied out of a disk image, the path of the
image (optional).

pImagePath (String): For a stack copied out of a disk image, its HFS path
on the image (optional).

Example:
oxtIDEImportHyperCardStack "/Users/me/Stacks/Home"

Returns: Empty, or an error when the file is not a HyperCard stack or
the import fails.

Description:
Open Stack converts a HyperCard stack too, but runs its scripts as it
opens, the same as any stack's. Many of the HyperCard stacks still
around carry a HyperTalk virus (MerryXmas and its clones) that runs
from those scripts, so this command opens the stack with messages
locked: none of its handlers, openStack and openCard included, run
while it is imported. They run as usual once you use the stack.

An imported stack has no file name, as with Open Stack, so File > Save
asks where to save it and the HyperCard file is not overwritten.

Unless File > Import Stack > HyperCard Message Order is turned off (the
preference cHyperCardMessageOrder set to false), the stack's
hyperTalkCompatible is set to true, so that its messages go where
HyperCard sent them: a background part's to the card before the
background, and doMenu to the stack's handlers before the menu item
runs.

Its MACE sounds, which the engine's importer leaves out, are then
decoded from its resource fork and added as audio clips by
<oxtHyperCardConvertMACESounds>.

Unless the preference cHyperCardClassicLook is false, the stack is then
given HyperCard's look by <oxtHyperCardClassicLook>: white cards, black
ink, and flat black-and-white buttons and fields.

Unless File > Import Stack > Mac Font Look-alikes is turned off (the
preference cHyperCardMacFonts set to false), the Mac fonts the stack
names that this system does not have are then shown in look-alikes by
<oxtHyperCardMacFonts>: Chicago in ChicagoFLF (public domain, shipped
with the IDE and loaded only for imported stacks), and Geneva, New York,
Monaco and Palatino in faces of their kind.

Unless File > Import Stack > Make HyperTalk Scripts Compile is turned off
(the preference cHyperCardFixScripts set to false), the stack's scripts
that do not compile here are then rewritten by
<oxtHyperCardFixScripts>: HyperTalk let a variable be called "group" or a
handler "doMenu", and took forms this engine's parser refuses. The
HyperTalk of each script that changes is kept in the custom property
uHyperCard["script"] of its object, and the import log (the
hcImportStat) says how many changed. Open Stack does not do this.

The stack's uHyperCard["file"] (or, from a disk image, its
uHyperCard["image"] and uHyperCard["imagepath"]) says where it came
from, so that a "go" to another stack finds one beside it.

References: oxtIDEActionImportHyperCardStack (command), oxtIDEOpenStack (command), oxtHyperCardFixScripts (function), oxtHyperCardMacFonts (command)

Tags: ide
*/
on oxtIDEImportHyperCardStack pFilePath, pImage, pImagePath
   local tError, tStack, tWasLocked, tMACEError

   if there is not a file pFilePath then return __revIDEError("Specified file does not exist")
   if not __revIDEIsHyperCardFile(pFilePath) then
      answer error oxtIDELocalise("This file is not a HyperCard stack:") && pFilePath
      return __revIDEError("File is not a HyperCard stack")
   end if

   set the cursor to watch
   -- a caller that locked messages keeps them locked
   put the lockMessages into tWasLocked
   lock messages
   go stack pFilePath
   put the result into tError
   if tError is empty then put the long id of the defaultStack into tStack
   -- OXT-Beyond: this engine's stack names have no commas (a name set by
   -- script has each made "_"), and a stack named with one ("Yes/No,T/F
   -- Scorer") is not found by it: the stack takes the name this engine
   -- gives it
   if tError is empty and the short name of tStack contains comma then
      set the name of tStack to the short name of tStack
      put the long id of the defaultStack into tStack
   end if
   -- OXT-Beyond: where it came from, so that a "go" to a stack beside it
   -- finds that stack (the HyperCard Library's hcStackName)
   if tError is empty then
      if pImage is empty then
         set the uHyperCard["file"] of tStack to pFilePath
      else
         set the uHyperCard["image"] of tStack to pImage
         set the uHyperCard["imagepath"] of tStack to pImagePath
      end if
   end if
   -- OXT-Beyond: HyperCard's message order (a background part's messages
   -- reach the card first, doMenu is a message before it runs), unless
   -- turned off; before the scripts are fixed, which may compile them
   if tError is empty and oxtIDEGetPreference("cHyperCardMessageOrder") is not false then
      set the hyperTalkCompatible of tStack to true
   end if
   -- OXT-Beyond: HyperTalk that compiles here, unless turned off
   if tError is empty and oxtIDEGetPreference("cHyperCardFixScripts") is not false then
      get oxtHyperCardFixScripts(tStack)
   end if
   -- OXT-Beyond: the MACE sounds the engine's importer leaves out,
   -- decoded from the stack's resource fork (revHyperCardMACELibrary)
   if tError is empty then
      try
         get oxtHyperCardConvertMACESounds(tStack, pFilePath)
      catch tMACEError
      end try
   end if
   -- OXT-Beyond: HyperCard's white paper and flat black-and-white
   -- buttons, unless turned off
   if tError is empty and oxtIDEGetPreference("cHyperCardClassicLook") is not false then
      oxtHyperCardClassicLook tStack
   end if
   -- OXT-Beyond: the Mac fonts it names (Chicago, Geneva, New York,
   -- Monaco, Palatino) shown in look-alikes this system has, unless
   -- turned off; never an error the import stops for
   if tError is empty and oxtIDEGetPreference("cHyperCardMacFonts") is not false then
      try
         oxtHyperCardUseMacFonts
         oxtHyperCardMacFonts tStack
      catch tMACEError
      end try
   end if
   if tError is empty then put tStack into sHyperCardImported
   set the lockMessages to tWasLocked

   if tError is not empty then
      answer error oxtIDELocalise("There was a problem importing the HyperCard stack:") && pFilePath & cr & tError
      set the cursor to 1
      return __revIDEError(tError)
   end if

   -- OXT-Beyond: it opened with messages locked, so the front script did
   -- not see it: a HyperCard stack is at 0,0, its title bar off the screen
   send "oxtIDEKeepTitleBarOnScreen tStack" to me in 0 milliseconds
   ideMessageSend "ideOpenStack", tStack
   return empty
end oxtIDEImportHyperCardStack

# The tests hc_import (engine/src/hc.cpp) makes of the first bytes of a
# file: a HyperCard data fork (STAK at offset 4), an AppleSingle file
# (magic 00 05 16 00, both forks in one file), a MacBinary file whose
# type is STAK, or a BinHex file.
private function __revIDEIsHyperCardFile pFilePath
   local tHeader
   open file pFilePath for binary read
   if the result is not empty then return false
   read from file pFilePath for 256
   put it into tHeader
   close file pFilePath

   if byte 5 to 8 of tHeader is "STAK" then return true
   -- OXT-Beyond: AppleSingle; the engine checks that its data fork is a stack
   if byte 1 to 4 of tHeader is (numToByte(0) & numToByte(5) & numToByte(22) & numToByte(0)) then
      return true
   end if
   if byteToNum(byte 1 of tHeader) is 0 and byteToNum(byte 75 of tHeader) is 0 \
         and byteToNum(byte 83 of tHeader) is 0 then
      return byte 66 to 69 of tHeader is "STAK"
   end if
   return "BinHex" is in tHeader
end __revIDEIsHyperCardFile

/*
Closes an stack.

Associations: stack

pStackID (String): The long ID of the stack to close
pDestroy (Optional Boolean): True if the stack should be deleted from memory

Example:
# Close the stack be keep in memory
oxtIDECloseStack the long ID of the topstack

# Close the stack completely removing it from memory
oxtIDECloseStack the long ID of the topstack, true

Tags: ide
*/
on oxtIDECloseStack pStackID, pDestroy
   if not exists(pStackID) then return oxtIDELocalise("Cannot close stack, it doesn't exist")

   if oxtSaveCheck(pStackID) is not false then
      if pDestroy is true then
         oxtIDERemoveFromMemory pStackID
      else
         close stack pStackID
      end if
   end if
end oxtIDECloseStack

private on __ideRemoveFromMemory pStackID
   # OK-2008-08-18: Bug 6932 - Update the script editor here as messages is locked when deleting the stack
   oxtIDEHandleObjectDeleted pStackID
   
   local tSubstacks
   put the subStacks of stack pStackID into tSubstacks
   
   lock messages -- prevent user stack saving during the close, erasing substacks
   repeat for each line tSubStack in tSubstacks
      close stack tSubStack
   end repeat
   delete stack pStackID
   unlock messages
end __ideRemoveFromMemory

on oxtIDERemoveFromMemory pStackID
   local tMainstack
   put the mainStack of stack pStackID into tMainstack
   
   local tSubstacks
   put the subStacks of stack pStackID into tSubstacks
   
   local tStacks 
   put tMainStack & cr & tSubstacks into tStacks
   
   -- add option to close and remove from memory without asking (tperry 5-9-24)
   if the cCloseNoWarn of stack "revPreferences" is true then
      __ideRemoveFromMemory the long id of stack tMainstack
   else
      answer warning "Really remove the stack file" && pStackID && "from memory?" & cr & "Any changes made since saving will be lost from the following stacks:" & cr & cr & tStacks with "Cancel" or "OK" as sheet
      if it is "Cancel" then 
         exit oxtIDERemoveFromMemory
      end if
      if it is "Ok" then
         __ideRemoveFromMemory the long id of stack tMainstack
      end if
   end if
   
   # Send the 'ideDestroyStack' message
   ideMessageSend "ideDestroyStack", pStackID
   
   -- OXT-Beyond: the stack was deleted with messages locked, so the
   -- Application Browser heard nothing of it
   if tMainstack is not among the lines of the mainStacks then
      oxtIDEAppBrowserStacksRemoved tStacks
   end if
end oxtIDERemoveFromMemory

on oxtIDEActionCloseStack
   # Can't close revMenuBar
   if the short name of the topStack is "revMenuBar" then exit oxtIDEActionCloseStack

   # Validate the stack you are closing
   if the mode of the topStack is not among the items of "1,2,3" then
      exit oxtIDEActionCloseStack
   end if

   local tStackList
   put the windows into tStackList
   repeat for each line tStack in tStackList
      if tStack is "revMenuBar" then next repeat
      if the mode of stack tStack is among the items of "1,2,3" then
         exit repeat
      end if
   end repeat
   set the defaultStack to tStack
   if word 1 of the short name of this stack is "revScriptEditor" then
      close this stack
      exit oxtIDEActionCloseStack
   end if

   oxtIDECloseStack the long ID of stack tStack, false
end oxtIDEActionCloseStack

on oxtIDEDeleteSubstack pSubstackID
   if the mainstack of pSubstackID is the short name of pSubstackID then
      # Not a substack
      exit oxtIDEDeleteSubstack
   end if
   
   if oxtSaveCheck(pSubstackID) is not false then
      answer warning "Really remove the stack file" && pSubstackID && "from memory?" & cr & "Any changes made since saving will be lost" with "Cancel" or "OK" as sheet
      if it is "Cancel" then 
         exit oxtIDEDeleteSubstack
      end if
      
      # Detach from mainstack
      local tStackName
      lock messages
      put the short name of pSubstackID into tStackName
      set the mainstack of pSubstackID to tStackName
      unlock messages
      # Close and remove from memory
      __ideRemoveFromMemory the long id of stack tStackName
      
      # Send the 'ideDestroyStack' message
      ideMessageSend "ideDestroyStack", pSubstackID
   end if
end oxtIDEDeleteSubstack

/*
Returns a list control types that can be imported by LiveCode.

Associations: controls

Returns: A return delimeted list of control types that can be imported

Example:
local tImportableControls
put oxtIDEImportableControls() into tImportableControls

# put oxtIDEImportableControls
# image
# video
# audio

Tags: ide
*/
function oxtIDEImportableControls
   return "image,video,audio,text,graph"
end oxtIDEImportableControls

function oxtIDELiveCodeFileExtensions
   return oxtIDEAcceptedTypes("stack")
end oxtIDELiveCodeFileExtensions

function oxtIDEFileHasStackfileExtension pFile
   local tExtensions
   put oxtIDELiveCodeFileExtensions() into tExtensions
   set the linedelimiter to "."
   return line -1 of pFile is among the items of tExtensions
end oxtIDEFileHasStackfileExtension

function oxtIDEAcceptedTypes pType
   local tTypes
   switch pType
      case "image"
         return "jpg,jpeg,jfif,gif,png,bitmap,bmp,dib,vga,pict,pict2,pic,svg"
      case "video"
         put "mp4,mpg,mpeg,mov" into tTypes 
         if the platform is "win32" then
            put ",wmv,avi" after tTypes
         end if 
         return tTypes
      case "audio"
         put "au,aiff,aifc,aif,wav,mp3,aac,m4a" into tTypes
         if the platform is "win32" then
            put ",wma" after tTypes
         end if
         return tTypes
      case "media"
         return oxtIDEAcceptedTypes("audio") & comma & oxtIDEAcceptedTypes("video")
      case "stack"
      -- this bit makes OpenXTalk Lite aware of oxtfiles in the file > open dialog (added by tperry 24-09-2023)
         return "livecode,rev,lc,livecodescript,mc,oxtstack,oxtscript,stk" -- (nicked this from the RC3 appimage, by Paul McClernan 23-9-2021)
      case "text"
         return "txt"
      case "graph"
         return "csv"
      case "all"
      default
         return ""
   end switch
end oxtIDEAcceptedTypes

on oxtIDEActionImportControl pType, pReferenced
   if pType is not among the items of oxtIDEImportableControls() then exit oxtIDEActionImportControl
   
   # Ask the user to pick a file of the given type
   oxtIDEAnswerFile pType
   
   # User has not chosen a file
   if the result is "cancel" then exit oxtIDEActionImportControl
   
   local tFiles
   put the result into tFiles
   lock screen
   lock messages
   repeat for each line tFile in tFiles
      if there is not a file tFile then next repeat
      # Import the control
      if pReferenced is true then
         oxtIDEImportControl pType, tFile, true
      else
         oxtIDEImportControl pType, tFile
      end if
   end repeat
   unlock messages
   unlock screen
end oxtIDEActionImportControl

on oxtIDEActionImportControlFromFolder pType, pReference
   answer folder oxtIDELocalise("Please select a folder to import from")
   
   if the result is "cancel" then exit oxtIDEActionImportControlFromFolder
   local tFolderPath
   put it into tFolderPath
   
   local tAcceptedTypes
   put oxtIDEAcceptedTypes(pType) into tAcceptedTypes
   replace "," with "." in tAcceptedTypes
   
   # Store the current default folder
   oxtIDEPushDefaultFolder tFolderPath
   set the itemdel to "."
   lock screen
   lock messages
   repeat for each line tFile in the files
      if char 1 of tFile is "." then next repeat
      if the last item of tFile is not among the items of tAcceptedTypes then next repeat
      
      oxtIDEImportControl pType, tFolderPath & slash & tFile, pReference
   end repeat
   unlock messages
   unlock screen
   
   # Restore the previous defaul folder 
   oxtIDEPopDefaultFolder
end oxtIDEActionImportControlFromFolder

on oxtIDEImportControl pType, pFileName, pReferenced
   if pType is not among the items of oxtIDEImportableControls() then return __revIDEError("Cannot import that type of control")
   if there is not a file pFileName then exit oxtIDEImportControl
   
   local tTargetStack, tCreatedControlLocation
   put the long ID of the topstack into tTargetStack
   put the loc of card 1 of the topstack into tCreatedControlLocation
   
   local tCreatedControlID, tFileContents
   lock screen
   lock messages
   set the defaultStack to tTargetStack
   switch pType
      case "image"
         if pFileName ends with ".svg" then
            -- SVG files can't be referenced. "all": every compile option
            -- (the colours of the SVG's style sheet, its opacity, and ids
            -- such as "grad-1"), which the compiler leaves out unless
            -- asked, so an SVG saved by Illustrator, Inkscape or a minifier
            -- does not come in black or opaque
            oxtIDECreateObject "com.livecode.interface.classic.image", tTargetStack, tCreatedControlLocation
            put the long id of the last control into tCreatedControlID
            set the text of tCreatedControlID to drawingSvgCompileFile(pFileName, "all")
         else if pReferenced is true then
            ## Create a classic image control with default properties
            ## Set the filename of the new image control to the referenced image
            oxtIDECreateObject "com.livecode.interface.classic.image", tTargetStack, tCreatedControlLocation
            put the long id of the last control into tCreatedControlID
            set the filename of tCreatedControlID to pFileName
         else
            ## Create an image control by importing the image file onto the stack
            ## Importing a paint file preserves the image file properties
            ## In particualar the repeatCount property is set to -1 for animated gifs and 0 for other images
            import paint from file pFileName
            put the long id of the last image into tCreatedControlID
         end if
         set the borderWidth of tCreatedControlID to 0
         select tCreatedControlID
         break
      case "audio"
         import AudioClip from file pFileName
         put the long id of the last audioclip into tCreatedControlID
         break
      case "video"
         if pReferenced is true then
            oxtIDECreateObject "com.livecode.interface.classic.player", tTargetStack, tCreatedControlLocation
            put the result into tCreatedControlID
            set the filename of tCreatedControlID to pFileName
         else
            import videoclip from file pFileName
            put the long id of the last videoclip into tCreatedControlID
         end if
         break
      case "text"
         oxtIDECreateObject "com.livecode.interface.classic.field", tTargetStack, tCreatedControlLocation
         put the result into tCreatedControlID
         put oxtIDEUTF8FileContents(pFileName) into tFileContents
         set the text of tCreatedControlID to tFileContents
         select tCreatedControlID
         break
      case "graph"
         oxtIDECreateObject "com.livecode.widget.lineGraph", tTargetStack, tCreatedControlLocation
         put the result into tCreatedControlID
         put oxtIDEUTF8FileContents(pFileName) into tFileContents
         set the graphData of tCreatedControlID to tFileContents
         select tCreatedControlID
         break
   end switch
   
   set the itemdel to slash
   set the name of tCreatedControlID to the last item of pFileName
   unlock messages
   unlock screen
   return tCreatedControlID
end oxtIDEImportControl

##################################################
#
#          SVG IMAGES AS GRAPHICS
#
##################################################

-- Whether the image pImage (any reference) shows a drawing, an SVG compiled
-- by the drawing library, rather than a picture: its text then begins with
-- the drawing's mark, LCD
function oxtIDEImageIsDrawing pImage
   if pImage is empty or not exists(pImage) then return false
   if word 1 of the name of pImage is not "image" then return false
   if the fileName of pImage is not empty then return false
   return byte 1 to 3 of the text of pImage is "LCD"
end oxtIDEImageIsDrawing

-- Convert to Graphics, on the context menu of an image made from an SVG
-- (richmond62, openxtalk.org p=25843): a group of polygon graphics, one for
-- each shape of the image's drawing, over the image and the same size, with
-- the shapes' colours, gradients, line widths, line styles and opacity.
-- Curves, arcs and circles become polygons of short lines (the drawing
-- library's drawingFlatten, and __revIDEDrawingWholePixels), which can then
-- be reshaped like any polygon. A shape whose fill and line have different
-- opacities becomes two graphics, its fill under its line, since a graphic
-- has one blendLevel.
-- The image is left as it was, under the group. Returns the long id of the
-- group, or empty with the result set to what went wrong
function oxtIDEConvertDrawingToGraphics pImage
   local tFlat, tRect, tScaleX, tScaleY, tScale, tShape, tGroup, tCount, tName
   if not oxtIDEImageIsDrawing(pImage) then
      return "not an image made from an SVG" for error
   end if
   put the long id of pImage into pImage
   put the rect of pImage into tRect
   put drawingDecode(the text of pImage) into tFlat
   if the result is not empty then return the result for error
   if tFlat["width"] <= 0 or tFlat["height"] <= 0 then return "the drawing has no size" for error
   put (item 3 of tRect - item 1 of tRect) / tFlat["width"] into tScaleX
   put (item 4 of tRect - item 2 of tRect) / tFlat["height"] into tScaleY
   put sqrt(abs(tScaleX * tScaleY)) into tScale
   if tScale is 0 then
      put 1 into tScale
   end if
   -- to a twentieth of a pixel at the image's size, from which
   -- __revIDEDrawingWholePixels takes the points
   put drawingFlatten(the text of pImage, 0.05 / tScale) into tFlat
   if the result is not empty then return the result for error

   put the short name of pImage into tName
   local tDefault, tOwner
   put the defaultStack into tDefault
   put the long id of the owner of pImage into tOwner
   lock screen
   lock messages
   try
      -- made where the image is: in its group, or on its card, which is
      -- the card on show when its context menu is
      set the defaultStack to oxtTargetStack(pImage)
      if word 1 of tOwner is "group" then
         create group (tName && "graphics") in tOwner
      else
         create group (tName && "graphics")
      end if
      put the long id of it into tGroup
      put 0 into tCount
      -- a shape under a clip path goes in a group with lockLoc set, which
      -- shows only what is inside its rect: the clip path's bounds, which
      -- is the clip itself for a rectangle (a flag's edges) and the box
      -- about it for any other shape
      local tIndex, tClipKey, tClipGroup, tTarget
      repeat with tIndex = 1 to the number of elements in tFlat["shapes"]
         put tFlat["shapes"][tIndex] into tShape
         put tGroup into tTarget
         if tShape["clip"] is not empty then
            if tShape["clip"] is not tClipKey then
               put tShape["clip"] into tClipKey
               put __revIDEDrawingClipGroup(tFlat, tClipKey, tGroup, item 1 of tRect, item 2 of tRect, tScaleX, tScaleY) into tClipGroup
            end if
            -- a clip with nothing in it hides the shape
            if tClipGroup is empty then
               next repeat
            end if
            put tClipGroup into tTarget
         else
            put empty into tClipKey
         end if
         __revIDEDrawingShapeToGraphics tShape, tTarget, item 1 of tRect, item 2 of tRect, tScaleX, tScaleY, pImage, tCount
      end repeat
   catch tError
      if tGroup is not empty and exists(tGroup) then delete tGroup
      set the defaultStack to tDefault
      unlock messages
      unlock screen
      return "could not make the graphics:" && line 1 of tError for error
   end try
   set the defaultStack to tDefault
   unlock messages
   unlock screen
   return tGroup for value
end oxtIDEConvertDrawingToGraphics

-- The graphics of the flattened shape pShape (drawingFlatten's) in the
-- group pGroup, its points mapped from the drawing to the image's rect by
-- pLeft, pTop, pScaleX and pScaleY. xCount counts the graphics made
private command __revIDEDrawingShapeToGraphics pShape, pGroup, pLeft, pTop, pScaleX, pScaleY, pImage, @xCount
   local tPoints, tFillOpacity, tStrokeOpacity, tHasFill, tHasStroke
   put __revIDEDrawingWholePixels(pShape["points"], pLeft, pTop, pScaleX, pScaleY) into tPoints
   if tPoints is empty then exit __revIDEDrawingShapeToGraphics

   put pShape["fill"]["type"] is not "none" into tHasFill
   put pShape["stroke"]["type"] is not "none" and pShape["stroke-width"] > 0 into tHasStroke
   put __revIDEDrawingOpacity(pShape["fill"], pShape["fill-opacity"]) into tFillOpacity
   put __revIDEDrawingOpacity(pShape["stroke"], pShape["stroke-opacity"]) into tStrokeOpacity
   if tHasFill and tFillOpacity <= 0 then put false into tHasFill
   if tHasStroke and tStrokeOpacity <= 0 then put false into tHasStroke
   if not tHasFill and not tHasStroke then exit __revIDEDrawingShapeToGraphics

   if tHasFill and tHasStroke and abs(tFillOpacity - tStrokeOpacity) > 0.004 then
      -- the fill, then the line over it
      __revIDEDrawingGraphic pShape, tPoints, pGroup, pScaleX, pScaleY, pImage, true, false, tFillOpacity, xCount
      __revIDEDrawingGraphic pShape, tPoints, pGroup, pScaleX, pScaleY, pImage, false, true, tStrokeOpacity, xCount
   else if tHasFill then
      __revIDEDrawingGraphic pShape, tPoints, pGroup, pScaleX, pScaleY, pImage, true, tHasStroke, tFillOpacity, xCount
   else
      __revIDEDrawingGraphic pShape, tPoints, pGroup, pScaleX, pScaleY, pImage, false, true, tStrokeOpacity, xCount
   end if
end __revIDEDrawingShapeToGraphics

-- The points pPoints of a shape (drawingFlatten's, with an empty line between
-- its runs) on the card, mapped as above, as whole pixels, the only points
-- that a graphic can have. A corner of the shape is the pixel nearest to it.
-- A curve has no points that must be there, so it gets those where it passes
-- closest to a pixel. (Points taken at even distances along it and rounded
-- strayed up to 0.7 of a pixel to either side of it: a circle looked like
-- the polygon that it is.)
private function __revIDEDrawingWholePixels pPoints, pLeft, pTop, pScaleX, pScaleY
   local tLine, tX, tY, tCount, tNextX, tNextY, tResult
   put 0 into tCount
   repeat for each line tLine in pPoints
      if tLine is empty then
         put __revIDEDrawingRunPixels(tX, tY, tCount) & return & return after tResult
         put 0 into tCount
         next repeat
      end if
      put pLeft + item 1 of tLine * pScaleX into tNextX
      put pTop + item 2 of tLine * pScaleY into tNextY
      if tCount is 0 or tNextX is not tX[tCount] or tNextY is not tY[tCount] then
         add 1 to tCount
         put tNextX into tX[tCount]
         put tNextY into tY[tCount]
      end if
   end repeat
   if tCount > 0 then
      put __revIDEDrawingRunPixels(tX, tY, tCount) after tResult
   end if
   return tResult
end __revIDEDrawingWholePixels

-- The whole pixels for one run of pCount points pX[n],pY[n], a line each. A
-- run whose last point is its first is closed.
--
-- A straight line between two places on a curve strays from it by an eighth
-- of the way between them along the curve, times the angle in radians by
-- which the curve turns there (exactly so for an arc). So the curve is
-- followed from each point as far as a line stays within a fifth of a pixel
-- of it, and the next point is the best place in the farther half of that way
private function __revIDEDrawingRunPixels pX, pY, pCount
   constant kStray = 0.2
   -- a run that turns by more than this (radians) at one point has a corner
   -- there: a curve in short lines turns by less at each
   constant kCorner = 0.6

   local tClosed, tSides, tSide, tPoint, tLength, tAngle, tTurn
   if pCount is 1 then
      return round(pX[1]) & comma & round(pY[1])
   end if
   put pCount > 2 and pX[1] is pX[pCount] and pY[1] is pY[pCount] into tClosed
   put pCount - 1 into tSides
   repeat with tSide = 1 to tSides
      put sqrt((pX[tSide + 1] - pX[tSide]) ^ 2 + (pY[tSide + 1] - pY[tSide]) ^ 2) into tLength[tSide]
      put atan2(pY[tSide + 1] - pY[tSide], pX[tSide + 1] - pX[tSide]) into tAngle[tSide]
   end repeat
   if tClosed then
      -- the last side comes before the first
      put tAngle[tSides] into tAngle[0]
      put tAngle[1] into tAngle[pCount]
   end if
   repeat with tPoint = 1 to pCount
      if tAngle[tPoint - 1] is empty or tAngle[tPoint] is empty then
         -- an end of an open run
         put pi into tTurn[tPoint]
      else
         put abs((tAngle[tPoint] - tAngle[tPoint - 1] + 3 * pi) mod (2 * pi) - pi) into tTurn[tPoint]
      end if
   end repeat

   -- places along the run, a pixel apart or, on a long side, a sixteenth of
   -- it: the whole pixel at each, how far that is from the run, the way to
   -- the place, by how much the run turns before it, and if it is a corner
   local tPlaces, tPlace, tPixel, tOff, tWay, tTurned, tCorner, tSteps, tStep, tFar, tAll
   local tRunX, tRunY, tPlaceX, tPlaceY, tPixelX, tPixelY
   put 0 into tPlaces
   put 0 into tFar
   put 0 into tAll
   repeat with tSide = 1 to tSides
      if tTurn[tSide] > kCorner and tTurn[tSide + 1] > kCorner then
         -- from corner to corner nothing is in question
         put 1 into tSteps
      else
         put min(16, trunc(tLength[tSide]) + 1) into tSteps
      end if
      put pX[tSide + 1] - pX[tSide] into tRunX
      put pY[tSide + 1] - pY[tSide] into tRunY
      repeat with tStep = 0 to tSteps - 1
         add 1 to tPlaces
         put pX[tSide] + tRunX * tStep / tSteps into tPlaceX
         put pY[tSide] + tRunY * tStep / tSteps into tPlaceY
         put round(tPlaceX) into tPixelX
         put round(tPlaceY) into tPixelY
         put tPixelX & comma & tPixelY into tPixel[tPlaces]
         put abs((tPixelX - tPlaceX) * tRunY - (tPixelY - tPlaceY) * tRunX) / tLength[tSide] into tOff[tPlaces]
         put tFar + tLength[tSide] * tStep / tSteps into tWay[tPlaces]
         put tAll into tTurned[tPlaces]
         put tStep is 0 and tTurn[tSide] > kCorner into tCorner[tPlaces]
         if tStep is 0 then
            add tTurn[tSide] to tAll
         end if
      end repeat
      add tLength[tSide] to tFar
   end repeat
   add 1 to tPlaces
   put round(pX[pCount]) & comma & round(pY[pCount]) into tPixel[tPlaces]
   put tFar into tWay[tPlaces]
   put tAll into tTurned[tPlaces]
   put true into tCorner[tPlaces]

   -- a closed run without a corner at its first point need not begin there:
   -- it begins, and ends, at the best place near it
   local tFrom
   put 1 into tFrom
   if tClosed and not tCorner[1] then
      repeat with tPlace = 2 to min(8, tPlaces - 1)
         if tCorner[tPlace] then
            put tPlace into tFrom
            exit repeat
         end if
         if tOff[tPlace] < tOff[tFrom] then
            put tPlace into tFrom
         end if
      end repeat
      put tOff[1] into tOff[tPlaces]
      put tFrom is 1 into tCorner[tPlaces]
      repeat with tPlace = 2 to tFrom
         add 1 to tPlaces
         put tPixel[tPlace] into tPixel[tPlaces]
         put tOff[tPlace] into tOff[tPlaces]
         put tFar + tWay[tPlace] into tWay[tPlaces]
         put tAll + tTurned[tPlace] into tTurned[tPlaces]
         put tPlace is tFrom into tCorner[tPlaces]
      end repeat
   end if

   local tResult, tLast, tNext, tHalf, tWorth, tLeast
   put tPixel[tFrom] into tLast
   put tLast into tResult
   repeat while tFrom < tPlaces
      put tFrom + 1 into tNext
      repeat while not tCorner[tNext] and \
            (tWay[tNext + 1] - tWay[tFrom]) * (tTurned[tNext + 1] - tTurned[tFrom + 1]) / 8 <= kStray
         add 1 to tNext
      end repeat
      if not tCorner[tNext] then
         -- (a place nearer to here is one point more in the end, so it must
         -- be the better one by up to a twentieth of a pixel)
         put tNext into tPlace
         put (tWay[tNext] - tWay[tFrom]) / 2 into tHalf
         put 1 into tLeast
         repeat while tPlace > tFrom and tWay[tPlace] - tWay[tFrom] >= tHalf
            put tOff[tPlace] + 0.1 * (tWay[tNext] - tWay[tPlace]) / (2 * tHalf) into tWorth
            if tWorth < tLeast then
               put tWorth into tLeast
               put tPlace into tStep
            end if
            subtract 1 from tPlace
         end repeat
         put tStep into tNext
      end if
      put tNext into tFrom
      if tPixel[tFrom] is not tLast or tFrom is tPlaces then
         put tPixel[tFrom] into tLast
         put return & tLast after tResult
      end if
   end repeat
   return tResult
end __revIDEDrawingRunPixels

-- A group in pGroup with lockLoc set and the rect of the clip paths pClips
-- (drawingFlatten's clip numbers, a comma list, each inside the one before)
-- on the card, or empty when they leave nothing to show
private function __revIDEDrawingClipGroup pFlat, pClips, pGroup, pLeft, pTop, pScaleX, pScaleY
   local tClip, tShape, tLine, tLeft, tTop, tRight, tBottom, tBox, tGroup
   put empty into tBox
   repeat for each item tClip in pClips
      put empty into tLeft
      repeat for each element tShape in pFlat["clips"][tClip]["shapes"]
         repeat for each line tLine in tShape["points"]
            if tLine is empty then
               next repeat
            end if
            if tLeft is empty then
               put item 1 of tLine into tLeft
               put item 1 of tLine into tRight
               put item 2 of tLine into tTop
               put item 2 of tLine into tBottom
            else
               put min(tLeft, item 1 of tLine) into tLeft
               put max(tRight, item 1 of tLine) into tRight
               put min(tTop, item 2 of tLine) into tTop
               put max(tBottom, item 2 of tLine) into tBottom
            end if
         end repeat
      end repeat
      if tLeft is empty then
         return empty
      end if
      if tBox is empty then
         put tLeft & comma & tTop & comma & tRight & comma & tBottom into tBox
      else
         put max(item 1 of tBox, tLeft) & comma & max(item 2 of tBox, tTop) & comma & \
               min(item 3 of tBox, tRight) & comma & min(item 4 of tBox, tBottom) into tBox
      end if
   end repeat
   put round(pLeft + item 1 of tBox * pScaleX) & comma & round(pTop + item 2 of tBox * pScaleY) & comma & \
         round(pLeft + item 3 of tBox * pScaleX) & comma & round(pTop + item 4 of tBox * pScaleY) into tBox
   if item 3 of tBox <= item 1 of tBox or item 4 of tBox <= item 2 of tBox then
      return empty
   end if
   create group "clip" in pGroup
   put the long id of it into tGroup
   set the lockLoc of tGroup to true
   set the margins of tGroup to 0
   set the showBorder of tGroup to false
   set the rect of tGroup to tBox
   return tGroup
end __revIDEDrawingClipGroup

-- The opacity of a paint pPaint with the opacity pOpacity: a colour's own
-- alpha is part of it
private function __revIDEDrawingOpacity pPaint, pOpacity
   if pOpacity is not a number then put 1 into pOpacity
   if pPaint["type"] is "color" and item 4 of pPaint["color"] is a number then
      multiply pOpacity by item 4 of pPaint["color"]
   end if
   return max(0, min(1, pOpacity))
end __revIDEDrawingOpacity

private command __revIDEDrawingGraphic pShape, pPoints, pGroup, pScaleX, pScaleY, pImage, pFill, pStroke, pOpacity, @xCount
   local tGraphic, tScale, tWidth, tDash, tValue, tDashes
   add 1 to xCount
   create graphic ("shape" && xCount) in pGroup
   put the long id of it into tGraphic
   set the style of tGraphic to "polygon"
   set the antialiased of tGraphic to true
   set the points of tGraphic to pPoints
   set the blendLevel of tGraphic to round((1 - pOpacity) * 100)
   if pShape["fill-rule"] is "evenodd" then
      set the fillRule of tGraphic to "evenodd"
   else
      set the fillRule of tGraphic to "nonzero"
   end if
   put sqrt(abs(pScaleX * pScaleY)) into tScale
   if pFill then
      set the filled of tGraphic to true
      __revIDEDrawingPaint tGraphic, "fill", pShape["fill"], pScaleX, pScaleY, pImage
   else
      set the filled of tGraphic to false
   end if
   if pStroke then
      put max(1, round(pShape["stroke-width"] * tScale)) into tWidth
      set the lineSize of tGraphic to tWidth
      __revIDEDrawingPaint tGraphic, "stroke", pShape["stroke"], pScaleX, pScaleY, pImage
      if pShape["stroke-linejoin"] is among the items of "round,bevel,miter" then
         set the joinStyle of tGraphic to pShape["stroke-linejoin"]
      end if
      if pShape["stroke-linecap"] is "square" then
         set the capStyle of tGraphic to "square"
      else if pShape["stroke-linecap"] is "round" then
         set the capStyle of tGraphic to "round"
      else
         set the capStyle of tGraphic to "butt"
      end if
      if pShape["stroke-miterlimit"] is a number then
         set the miterLimit of tGraphic to pShape["stroke-miterlimit"]
      end if
      if pShape["stroke-dasharray"] is not empty then
         repeat for each item tValue in pShape["stroke-dasharray"]
            put max(1, round(tValue * tScale)) & comma after tDashes
         end repeat
         delete the last char of tDashes
         set the dashes of tGraphic to tDashes
      end if
   else
      set the lineSize of tGraphic to 0
   end if
end __revIDEDrawingGraphic

-- Sets the fill or the line (pWhich) of pGraphic to the paint pPaint: a
-- colour, the image's foreground colour for SVG's currentColor, or a
-- gradient, whose unit line (or circle) is mapped to the card
private command __revIDEDrawingPaint pGraphic, pWhich, pPaint, pScaleX, pScaleY, pImage
   local tColor, tGradient, tMatrix, tStop, tRamp, tLeft, tTop
   switch pPaint["type"]
      case "color"
         put round(item 1 of pPaint["color"] * 255) & comma & round(item 2 of pPaint["color"] * 255) & comma & \
               round(item 3 of pPaint["color"] * 255) into tColor
         break
      case "current"
         put the effective foregroundColor of pImage into tColor
         break
      case "linear"
      case "radial"
      case "conical"
         put pPaint["transform"] into tMatrix
         put item 1 of the rect of pImage into tLeft
         put item 2 of the rect of pImage into tTop
         if pPaint["type"] is "linear" then
            put "linear" into tGradient["type"]
         else
            put "radial" into tGradient["type"]
         end if
         put __revIDEDrawingPoint(tMatrix, 0, 0, tLeft, tTop, pScaleX, pScaleY) into tGradient["from"]
         put __revIDEDrawingPoint(tMatrix, 1, 0, tLeft, tTop, pScaleX, pScaleY) into tGradient["to"]
         put __revIDEDrawingPoint(tMatrix, 0, 1, tLeft, tTop, pScaleX, pScaleY) into tGradient["via"]
         repeat for each line tStop in pPaint["stops"]
            put item 1 of tStop & comma & round(item 2 of tStop * 255) & comma & round(item 3 of tStop * 255) & comma & \
                  round(item 4 of tStop * 255) & comma & round(item 5 of tStop * 255) & return after tRamp
         end repeat
         delete the last char of tRamp
         put tRamp into tGradient["ramp"]
         put "good" into tGradient["quality"]
         put pPaint["spread"] is not "pad" into tGradient["wrap"]
         put pPaint["spread"] is "reflect" into tGradient["mirror"]
         put 1 into tGradient["repeat"]
         -- the first stop's colour, for anything that cannot show a gradient
         put item 2 to 4 of line 1 of tRamp into tColor
         break
   end switch
   if tColor is not empty then
      if pWhich is "fill" then
         set the backgroundColor of pGraphic to tColor
      else
         set the foregroundColor of pGraphic to tColor
      end if
   end if
   if tGradient is an array then
      if pWhich is "fill" then
         set the fillGradient of pGraphic to tGradient
      else
         set the strokeGradient of pGraphic to tGradient
      end if
   end if
end __revIDEDrawingPaint

-- The card point of the drawing point pX,pY under the gradient transform
-- pMatrix (a,b,c,d,e,f)
private function __revIDEDrawingPoint pMatrix, pX, pY, pLeft, pTop, pScaleX, pScaleY
   local tX, tY
   put item 1 of pMatrix * pX + item 3 of pMatrix * pY + item 5 of pMatrix into tX
   put item 2 of pMatrix * pX + item 4 of pMatrix * pY + item 6 of pMatrix into tY
   return round(pLeft + tX * pScaleX) & comma & round(pTop + tY * pScaleY)
end __revIDEDrawingPoint

-- OXT-Beyond: what to tell the user about a snapshot of the screen that lacks
-- what other programs show, by the result of "import snapshot": macOS and
-- Linux desktops that use Wayland leave it to the user whether a program sees
-- the whole screen. Empty when nothing is missing
function oxtIDESnapshotWarning pResult
   local tText
   switch pResult
      case "screen not allowed"
         put "Parts of this snapshot are missing, because OXT-Beyond is not allowed to see the whole screen." into tText
         if the platform is "MacOS" then
            put return & return & "To allow it, open System Settings > Privacy & Security > Screen & System Audio Recording, turn OXT-Beyond on there, and start it again." after tText
         else
            put return & return & "You can allow it in the settings of your desktop." after tText
         end if
         return oxtIDELocalise(tText)
      case "screen not available"
         return oxtIDELocalise("Parts of this snapshot are missing, because your desktop does not give OXT-Beyond a picture of the whole screen.")
   end switch
   return empty
end oxtIDESnapshotWarning

on oxtIDEImportSnapshot pScope, pObjectID
   local tError, tWarning
   if pScope is not among the items of "screen,object" then put "screen" into pScope
   
   set the defaultstack to the topstack
   switch pScope
      case "screen"
         try
            import snapshot
         catch tError
            -- OXT-Beyond: no picture was wanted when the user presses Escape
            -- in place of drawing the area (EE-0903)
            if item 1 of line 1 of tError is 903 then exit oxtIDEImportSnapshot
            throw tError
         end try
         put oxtIDESnapshotWarning(the result) into tWarning
         if tWarning is not empty then answer warning tWarning
         break
      case "object"
         if pObjectID is empty then exit oxtIDEImportSnapshot
         
         if word 1 of pObjectID is "stack" then 
            import snapshot from rect (the rect of pObjectID)
         else
            import snapshot from the selObj
         end if
         select the last image
         break
   end switch 
end oxtIDEImportSnapshot

/*
Launches the standard ask dialog and returns the users selection.

pType (String): The type of file the be selected. If pType is not empty and not among the options below, it is assumed to be a custom filter in the form required by the ask command.
- image: Launches an ask dialog filtering for the following image file types: JPEG, GIF, PNG.
- stack: Launches an ask dialog filtering for the following stack file  types: lc, livecodescript, livecode, oxtstack.
- audio: Launches an ask dialog filtering for the following audio file types: mp3, aiif, wav.
- video: Launches an ask dialog filtering for the following audio file types: mov, mp4.
 pBasePath (Optional String): The default path that the ask dialog should point to when opened. If pBasePath is not specified, the "defaultFolder" is used.
 pInstructions (Optional String): The instructions to place in the title of the ask dialog. If not instructions are defined, default messages for each type are displayed.

 References:ask,defaultfolder

 Returns: The path to the selected file.

 The result: Sets the result to "cancel" if the user cancels the ask dialog.

Example:
oxtIDEAsk "image"

oxtIDEAsk "image", "/Users/xxx/Desktop/"

oxtIDEAsk "image", "/Users/xxx/Desktop/", "Please choose the video you would like to load"

oxtIDEAsk "image", "", "Please choose the video you would like to load"

Tags: ide
*/
function oxtIDEAsk pType, pBasePath, pInstructions
   # validate pType, pBasePath, pInstructions
   # pop up ask dialog
   # validate response
   # return response
end oxtIDEAsk

/*
Launches the standard ask dialog and returns the users selection.

pType (String): The type of file the be selected. If pType is not empty and not among the options below, it is assumed to be a custom filter in the form required by the ask command.
- image: Launches an ask dialog filtering for the following image file types: JPEG, GIF, PNG.
- stack: Launches an ask dialog filtering for the following stack file  types: lc, livecodescript, livecode, oxtstack.
- audio: Launches an ask dialog filtering for the following audio file types: mp3, aiif, wav.
- video: Launches an ask dialog filtering for the following audio file types: mov, mp4.
 pBasePath (Optional String): The default path that the ask dialog should point to when opened. If pBasePath is not specified, the "defaultFolder" is used.
 pInstructions (Optional String): The instructions to place in the title of the ask dialog. If not instructions are defined, default messages for each type are displayed.

 References:ask,defaultfolder

 Returns: The path to the selected file.

 The result: Sets the result to "cancel" if the user cancels the ask dialog.

Example:
oxtIDEAsk "image"

oxtIDEAsk "image", "/Users/xxx/Desktop/"

oxtIDEAsk "image", "/Users/xxx/Desktop/", "Please choose the video you would like to load"

oxtIDEAsk "image", "", "Please choose the video you would like to load"

Tags: ide
*/
on oxtIDEAskFile pType, pInstructions, pBasePath
   # validate pType, pBasePath, pInstructions
   # pop up ask dialog
   # validate response
   # return response
end oxtIDEAskFile

/*
A version of oxtIDEAnswerFile with a higher level notion of 'type'.

pTypes: a comma delimited list of types, which can be any of the following:
- "stack": select a stackfile
- "image": select an image file
- "video": select a video file
- "audio": select an audio file
- "media": select an audio or video file
- "text": select a text file
- "all": select any file

pInstructions (optional string): the text to use as the file selection prompt.
pBasePath (optional string): the default path to open the dialog at.
pSingleFile (optional boolean): whether to restrict the selection to a single file or not 
*/
on oxtIDEAnswerFileWithTypes pTypes, pInstructions, pBasePath, pSingleFile
   local tTypesA
   repeat with x = 1 to the number of items in pTypes
      put __answerGetTypeString(item x of pTypes) into tTypesA[x]
   end repeat
   if pInstructions is empty then
      put __answerGetDefaultInstructions(item 1 of pTypes) into pInstructions
   end if
   oxtIDEAnswerFile "", pInstructions, pBasePath, tTypesA, pSingleFile
end oxtIDEAnswerFileWithTypes
   
private function __answerGetTypeString pType
   local tTagString
   switch pType
      case "stack"
         put oxtIDELocalise("OpenXTalk and Livecode Stacks") into tTagString -- (tperry 24-09-2023) -- changed to show we can open both formats in stack open dialog.
         break
      case "image"
         put oxtIDELocalise("Images") into tTagString
         break
      case "video"
         put oxtIDELocalise("Videos") into tTagString
         break
      case "text"
         put oxtIDELocalise("Text Files") into tTagString
         break
      case "audio"
         put oxtIDELocalise("Audio Files") into tTagString
         break
      case "media"
         put oxtIDELocalise("All Media Files") into tTagString
         break
      case "graph"
         put oxtIDELocalise("All CSV Files") into tTagString
         break
      case "all"
      default
         put oxtIDELocalise("All Files") into tTagString
         break
   end switch
   
   return tTagString & "|" & oxtIDEAcceptedTypes(pType) & "|"
end __answerGetTypeString

private function __answerGetDefaultInstructions pType
   switch pType
      case "stack"
         return oxtIDELocalise("Please select an OpenXTalk stack") 
      case "image"
         return oxtIDELocalise("Please select an image") 
      case "video"
         return oxtIDELocalise("Please select a video")
      case "text"
         return oxtIDELocalise("Please select the file containing the text to import")
      case "audio"
         return oxtIDELocalise("Please select an audio file")
      case "media"
         return oxtIDELocalise("Please select a media file")
      case "graph"
         return oxtIDELocalise("Please select a csv file")
      case "all"
      default
         return oxtIDELocalise("Please select a file")
   end switch
end __answerGetDefaultInstructions

on oxtIDEAnswerFile pType, pInstructions, pBasePath, pTypesA, pSingleFile
   local tInstructions
   if pInstructions is empty then
      put __answerGetDefaultInstructions(pType) into pInstructions
   else
      put pInstructions into tInstructions
   end if
   
   local tTypesA
   if pTypesA is empty then
      put __answerGetTypeString(pType) into tTypesA[1]
   else
      put pTypesA into tTypesA
   end if
   
   # Build the answer string from the various components
   local tAnswerString
   put "answer file" into tAnswerString
   if not pSingleFile then
      put "s" after tAnswerString
   end if
   put " pInstructions" after tAnswerString
   
   # If there is a tutorial in progress, open dialog browsing tutorial resource folder
   local tTutorial
   put oxtIDETutorialInProgress() into tTutorial
   if tTutorial is not empty then
      put " with" && quote & oxtIDETutorialResourcePath(tTutorial) & quote after tAnswerString
   end if
   
   # Add any types defined in the type array
   local tTypeString
   repeat with x  = 1 to the number of elements of tTypesA
      if tTypeString is empty then
         put " with type" && quote & tTypesA[x] & quote into tTypeString
      else
         put " or type" && quote & tTypesA[x] & quote after tTypeString
      end if
   end repeat
   put tTypeString after tAnswerString
   
   # Do the answer file
   -- OXT-Beyond: on Linux the engine makes the file dialog transient for
   -- the defaultStack's window, and GNOME's window manager (Mutter, with
   -- its attach-modal-dialogs on, as Ubuntu has it) fixes a modal dialog to
   -- that window: dragging the dialog drags the window. Chosen from the
   -- menu bar, File > Open Stack... made it the menu bar's, so dragging the
   -- dialog dragged the menu bar, and the menu bar kept the place it was
   -- dragged to (forum, bwmilby, beyond-experimental #144). The dialog now
   -- belongs to the user's frontmost stack when the defaultStack is one of
   -- the IDE's; with no user stack on the screen it stays as it was.
   local tOldDefaultStack, tDialogStack
   put oxtIDEAnswerDialogStack(the platform, the defaultStack, the openStacks) into tDialogStack
   if tDialogStack is not empty then
      put the defaultStack into tOldDefaultStack
      set the defaultStack to tDialogStack
   end if
   
   local tResult, tIt
   try
      do tAnswerString
      put the result into tResult
      put it into tIt
   finally
      if tOldDefaultStack is not empty and there is a stack tOldDefaultStack then
         set the defaultStack to tOldDefaultStack
      end if
   end try
   
   if tResult is "cancel" then
      return "cancel"
   else
      return tIt
   end if
end oxtIDEAnswerFile

/**
The stack a file dialog of the IDE should belong to, on Linux

pPlatform: The platform, as the platform gives it
pDefaultStack: The name of the defaultStack
pOpenStacks: The openStacks, frontmost first

Returns: The name of the frontmost visible stack of pOpenStacks that is
not one of the IDE's, when pPlatform is "Linux" and pDefaultStack is one of
the IDE's; otherwise empty, and the dialog belongs to the defaultStack as
before.

Description:
On Linux the engine makes a file dialog transient for the defaultStack's
window, and a window manager that fixes a modal dialog to its window
(GNOME's Mutter) moves that window with the dialog. <oxtIDEAnswerFile>
uses this so that a dialog opened from the menu bar does not move the menu
bar.
**/
function oxtIDEAnswerDialogStack pPlatform, pDefaultStack, pOpenStacks
   if pPlatform is not "Linux" then return empty
   if pDefaultStack is empty or not oxtIDEStackNameIsIDEStack(pDefaultStack) then
      return empty
   end if
   local tStack
   repeat for each line tStack in pOpenStacks
      if tStack is empty or oxtIDEStackNameIsIDEStack(tStack) then next repeat
      if there is not a stack tStack then next repeat
      if not the visible of stack tStack then next repeat
      return tStack
   end repeat
   return empty
end oxtIDEAnswerDialogStack

/**
Whether the IDE opens its palettes as modeless windows on this desktop

pPlatform: The platform, as the platform gives it
pSessionWM: The value of $DESKTOP_SESSION_WM
pSession: The value of $DESKTOP_SESSION

Returns: True on Linux when pSessionWM or pSession is "icewm", "xubuntu",
"ubuntu" or "xfce"; otherwise false.

Description:
On those desktops a palette does not take the keyboard, so the IDE makes
the Tools palette, the Message Box and the Inspector modeless windows:
<oxtIDETogglePalette> opens them so, and the front script's mouseDown makes
any of them that is still a palette modeless at the first click.
**/
function oxtIDEModelessPaletteSession pPlatform, pSessionWM, pSession
   if pPlatform is not "Linux" then return false
   local tSessions
   put "icewm,xubuntu,ubuntu,xfce" into tSessions
   set the itemDelimiter to comma
   return (pSessionWM is not empty and pSessionWM is among the items of tSessions) \
         or (pSession is not empty and pSession is among the items of tSessions)
end oxtIDEModelessPaletteSession

/**
Whether a session is one of Xfce's

pPlatform: The platform, as the platform gives it
pDesktop: The value of $XDG_CURRENT_DESKTOP
pSession: The value of $DESKTOP_SESSION

Returns: True on Linux when pDesktop names Xfce ("XFCE") or pSession is
one of its sessions ("xfce", "xubuntu"); otherwise false.
**/
function oxtIDEXfceSession pPlatform, pDesktop, pSession
   if pPlatform is not "Linux" then return false
   return pDesktop contains "xfce" or pSession contains "xfce" or pSession is "xubuntu"
end oxtIDEXfceSession

local sRaisedWindowTakesKeyboard

/**
Whether a window that the IDE raises gets the keyboard too on this desktop

Returns: True in a session of Xfce (<oxtIDEXfceSession>), and anywhere else
once <oxtIDESetRaisedWindowTakesKeyboard> has said so; otherwise false.

Description:
Xfce's window manager (xfwm4) gives the keyboard to a window that its
program raises, unless that window was the last one raised. Each time one of
the IDE's stacks gets the keyboard, the menu bar raises the Script Editor,
the Inspector and the Tools palette (mbFixUpRestoreState), and the Inspector
raises itself as it follows the selection. Where this is true both leave a
window that shows already where it is: the stack that was clicked lost the
keyboard to it.
**/
function oxtIDERaisedWindowTakesKeyboard
   if sRaisedWindowTakesKeyboard is empty then
      put oxtIDEXfceSession(the platform, $XDG_CURRENT_DESKTOP, $DESKTOP_SESSION) \
            into sRaisedWindowTakesKeyboard
   end if
   return sRaisedWindowTakesKeyboard
end oxtIDERaisedWindowTakesKeyboard

/**
Says whether a window that the IDE raises gets the keyboard too

pTakesKeyboard: True or false, or empty to go by the session again

Description:
The menu bar's mbNoticeRaiseCircle calls this when it sees that this desktop
does what <oxtIDERaisedWindowTakesKeyboard> is about.
**/
command oxtIDESetRaisedWindowTakesKeyboard pTakesKeyboard
   put pTakesKeyboard into sRaisedWindowTakesKeyboard
end oxtIDESetRaisedWindowTakesKeyboard

/**
Shows the Tools palette when the IDE has started

pStackName: The name of the Tools palette's stack, hidden

Description:
Opens pStackName as a palette, or as a modeless window where
<oxtIDEModelessPaletteSession> is true. There its style is made modeless
first, while it is hidden: setting the style of a stack on the screen makes
its window again, and the front script's mouseDown did that at the IDE's
first click, so on Ubuntu the Tools palette went and came back the first
time a menu was opened, the IDE's or a plugin's (forum, bwmilby, 0.2.9 and
experimental.6). It ends as before: a modeless window there, a palette
elsewhere.
**/
command oxtIDEShowToolsAfterStartup pStackName
   if there is not a stack pStackName then exit oxtIDEShowToolsAfterStartup
   if oxtIDEModelessPaletteSession(the platform, $DESKTOP_SESSION_WM, $DESKTOP_SESSION) then
      if the style of stack pStackName is not "modeless" then
         set the style of stack pStackName to "modeless"
      end if
      modeless stack pStackName
   else
      palette stack pStackName
   end if
end oxtIDEShowToolsAfterStartup

-- Where the menu bar was before it moved, while no Tools palette is shown;
-- where the palette was before the bar moved over it, and where it was moved
-- to
local sMenubarBefore, sToolsMovedFrom, sToolsMovedTo

/**
Summary: Moves the Tools palette down when its title bar is over the menu bar

Parameters:
pBarBefore: The menu bar's rect before it was moved, or empty when it was
not. While the palette is not shown it is remembered for the call that is
made when it is
pScreenBottom: The lower end of the screen, for a test, which has no screen.
Empty for that of the screen the palette is on

Description:
The Tools palette stands below the menu bar, with room for a title bar 25
points high (oxtIDEPositionPaletteDefault). A window manager's can be
higher: GNOME's has 37, and it lay over the lower edge of the menu bar when
the IDE had started. And when the menu bar becomes a window with a title bar
of its own (Preferences: Show the menu bar in a window), its contents come
down over the palette. The palette is moved just below the bar then, and its
place is kept. A palette that would go off the lower end of the screen is
made as much lower when it can be sized, as the modern one can; else it
stays where it is, as does one that the user put on the bar, beside it or
above it. When it was the bar that moved, <oxtIDEGiveToolsTheirPlaceBack>
can undo it.
**/
command oxtIDEKeepToolsBelowMenubar pBarBefore, pScreenBottom
   local tTools, tBar, tTop, tRect, tFrame, tBottom, tBarMoved
   -- (the web IDE keeps its windows below its menu bar itself)
   if oxtEnvironmentIsWeb() then exit oxtIDEKeepToolsBelowMenubar
   put oxtIDEPaletteToStackName("tools") into tTools
   put oxtIDEPaletteToStackName("menubar") into tBar
   if there is not a stack tTools or there is not a stack tBar then exit oxtIDEKeepToolsBelowMenubar
   if pBarBefore is not empty then put pBarBefore into sMenubarBefore
   if the mode of stack tTools is 0 or not the visible of stack tTools then exit oxtIDEKeepToolsBelowMenubar
   if the mode of stack tBar is 0 or not the visible of stack tBar then exit oxtIDEKeepToolsBelowMenubar
   put sMenubarBefore is not empty into tBarMoved
   if tBarMoved then put sMenubarBefore into pBarBefore
   else put the rect of stack tBar into pBarBefore
   put empty into sMenubarBefore
   put the rect of stack tTools into tRect
   put the effective rect of stack tTools into tFrame
   if item 2 of tRect < item 4 of pBarBefore then exit oxtIDEKeepToolsBelowMenubar

   put oxtIDEToolsTopBelowMenubar(item 2 of tRect, tFrame, the effective rect of stack tBar) into tTop
   if tTop is item 2 of tRect then exit oxtIDEKeepToolsBelowMenubar
   add tTop - item 2 of tRect to item 4 of tRect
   put tTop into item 2 of tRect
   -- the lower end of the screen, less the window's lower border
   put pScreenBottom into tBottom
   if tBottom is empty then put item 4 of line (the screen of stack tTools) of the working screenRects into tBottom
   if tBottom is a number then
      subtract max(0, item 4 of tFrame - the bottom of stack tTools) from tBottom
      if item 4 of tRect > tBottom then
         if not the resizable of stack tTools or tBottom - tTop < the minHeight of stack tTools then
            exit oxtIDEKeepToolsBelowMenubar
         end if
         put tBottom into item 4 of tRect
      end if
   end if
   -- (the place it had before the bar moved, though it is moved twice)
   if tBarMoved then
      if the rect of stack tTools is not sToolsMovedTo then put the rect of stack tTools into sToolsMovedFrom
      put tRect into sToolsMovedTo
   end if
   set the rect of stack tTools to tRect
   oxtIDESetPaletteRectPreference tTools
end oxtIDEKeepToolsBelowMenubar

/**
Summary: Moves the Tools palette back to where it was before the menu bar
became a window

Description:
The menu bar calls this when it is no window any more. The palette goes back
to the rect it had before <oxtIDEKeepToolsBelowMenubar> moved it, unless the
user has moved or sized it since.
**/
command oxtIDEGiveToolsTheirPlaceBack
   local tTools
   put oxtIDEPaletteToStackName("tools") into tTools
   if sToolsMovedFrom is a rect and there is a stack tTools and the rect of stack tTools is sToolsMovedTo then
      set the rect of stack tTools to sToolsMovedFrom
      oxtIDESetPaletteRectPreference tTools
   end if
   put empty into sToolsMovedFrom
   put empty into sToolsMovedTo
   put empty into sMenubarBefore
end oxtIDEGiveToolsTheirPlaceBack

/**
Summary: The top of the Tools palette at which its title bar is below the
menu bar

Parameters:
pTop: The top of the palette's contents
pFrame: The effective rect of its window, with its title bar
pBar: The effective rect of the menu bar's window

Returns:
The top at which the palette's window begins where pBar ends, when the two
lie over each other, else pTop. A window that begins 100 points or more
above its contents, or below them, is not the palette's: no title bar is
that high.
**/
function oxtIDEToolsTopBelowMenubar pTop, pFrame, pBar
   local tTitleBar
   if pTop is not an integer or pFrame is not a rect or pBar is not a rect then return pTop
   put pTop - item 2 of pFrame into tTitleBar
   if tTitleBar < 0 or tTitleBar >= 100 then return pTop
   if item 3 of pFrame <= item 1 of pBar or item 1 of pFrame >= item 3 of pBar then return pTop
   if item 4 of pFrame <= item 2 of pBar or item 2 of pFrame >= item 4 of pBar then return pTop
   return item 4 of pBar + tTitleBar
end oxtIDEToolsTopBelowMenubar

function oxtIDESnapshotScreenImageData
   # Take a snapshot of the screen
   # Return the image data
end oxtIDESnapshotScreenImageData

on oxtIDESnapshopScreen
   # get screen image data
   # create image
   # set data of image
end oxtIDESnapshopScreen

function oxtIDESnapshotSelectedObjectsImageData
   # Take a snapshot of the selected objects
   # Return the image data
end oxtIDESnapshotSelectedObjectsImageData

on oxtIDESnapshotSelectedObjects
   # get image data for selected objects
   # create image
   # set data of image
end oxtIDESnapshotSelectedObjects

function revIDEStackFileVersion pStackFile
   open file pStackFile for binary read
   read from file pStackFile for 8
   close file pStackFile
   if it begins with "REVO" then
      delete byte 1 to 4 of it
      if it mod 100 is 0 then
         return it div 1000 & "." & it mod 1000 div 100
      else
         -- just in case
         return it div 1000 & "." & it mod 1000 div 100 & "." & it mod 100 div 10
      end if
   else
      return "2.4"
   end if
end revIDEStackFileVersion

function oxtIDEStackFileIsScriptOnly pStackFile
   open file pStackFile for text read
   read from file pStackFile for 1 line
   close file pStackFile
   return matchText(it, "script \".*\"")
end oxtIDEStackFileIsScriptOnly

-- The oxtIDESaveStack and oxtIDESaveStackAs handlers use the "save"
-- command with messages locked, which prevents the "saveStackRequest"
-- message from being sent to the stack being operated on.  However,
-- stacks may want to do work in "saveStackRequest", or even try block
-- saving entirely by handling the message rather than passing it.
--
-- This function synthesizes a "saveStackRequest" message to the stack
-- <tStackName>.  If the message was handled by the stack, but not
-- passed, it returns "handled"; otherwise, it returns "passed" or
-- "unhandled".
--
-- In order to prevent "saveStackRequest" from being intercepted by
-- revfrontscriptlibrary, this function sets the magical global
-- variable gREVAllowSaveStackRequest.
--
-- See bug 5569, bug 5890 and bug 16992
private function ideDispatchSaveStackRequest pStackName
   local tDispatchStatus, tDefaultStack
   global gREVAllowSaveStackRequest

   put true into gREVAllowSaveStackRequest
   put the defaultStack into tDefaultStack
   put "unhandled" into tDispatchStatus

   try
      set the defaultStack to pStackName
      dispatch "saveStackRequest" to this card of stack pStackName
      put it into tDispatchStatus
   end try

   put false into gREVAllowSaveStackRequest
   set the defaultStack to tDefaultStack

   return tDispatchStatus
end ideDispatchSaveStackRequest

local sStackEdited
command oxtIDESetEdited pStackName
   # Don't set edited on a transient IDE stack (i.e. SE or PI generated)
   if there is a stack pStackName and  \
         the cIDETransient of stack pStackName then
      exit oxtIDESetEdited
   end if
   
   # Don't set edited on a stack if it is currently saving
   if pStackName is "revSaving" or the mode of stack "revSaving" is 0 then 
      put true into sStackEdited[pStackName]
   end if
end oxtIDESetEdited

command oxtIDESetUnedited pStackName
   put false into sStackEdited[pStackName]
end oxtIDESetUnedited

function oxtIDEStackIsEdited pStackName
   if oxtIDEStackNameIsIDEStack(pStackName) then
      global gRevDevelopment
      # Ignore status of IDE stacks if gRevDevelopment is false
      if not gRevDevelopment then
         return false
      end if
      
      # Ignore status of IDE stacks that are not toplevel
      if the mode of stack pStackName is not 1 then
         return false
      end if
   end if
   
   return sStackEdited[pStackName] is true
end oxtIDEStackIsEdited

on oxtIDESaveStack pStackID
   local tStackFullPath, tOldDelim
   local tDefaultStack
   put the defaultStack into tDefaultStack
   
   local tStackName
   put the short name of pStackID into tStackName
   put the effective filename of stack tStackName into tStackFullPath
   
   # Old style message handling. Queue of stacks to save are being notified to save
   global gREVMessageDispatch
   repeat for each line tStack in gREVMessageDispatch["revSaveStackRequest"]
      send "revSaveStackRequest" to this card of stack tStack
   end repeat
   
   # Check if the stack has a filename. IF not, redirect to save as
   if the effective filename of stack tStackName is empty then
      oxtIDEActionSaveStackAs the long ID of stack tStackName
      -- terryL's script for renaming the stack on save
      put the itemDelimiter into tOldDelim
      set the itemDelimiter to slash
      get item -1 of the effective filename of stack tStackName  --short name.extention
      if it <> empty then  --user entered a name
         set the itemDel to "."
         if the title of stack tStackName is "" then set the title of stack tStackName to item 1 of it
         set the name of stack tStackName to item 1 of it  --short name
      end if
      set the itemDelimiter to tOldDelim
      -- end terryL's script (28-12-24)
      exit oxtIDESaveStack
   end if
   
   set the defaultStack to "revSaving"
   
   local tMainStack
   put the mainStack of stack tStackName into tMainStack
   
   local tSubStacks
   put the substacks of stack tMainStack into tSubStacks
   
   local tSubTabbed
   repeat for each line tStack in tSubStacks
      put tab & tStack & return after tSubTabbed
   end repeat
   delete last char of tSubTabbed
   put tSubTabbed into tSubStacks
   
   local tStacksList
   local tFinal
   put tStackName into tFinal
   put the mainstack of stack tStackName into tStacksList
   
   local tResultLog
   
   set the visible of stack "revSaving" to false
   palette "revSaving"
   set the cSavingStack of card 1 of stack "revSaving" to tStackName
   show stack "revSaving"
   
   local tSelectedList
   put (the selObj) into tSelectedList
   select empty
   compact stack tStackName
   
   -- Dispatch the pre-save hook, just before we lock messages and do the save.
   dispatch "revHookPreSaveStack" to me with pStackID
   
   lock messages
   
   local tStackFilename
   put the effective filename of stack tStackName into tStackFilename
   
   local tStackFileVersion
   
   if oxtIDEGetPreference("cPreserveStackVersion") is true and the scriptOnly of stack tMainStack is false then
      put revIDEStackFileVersion(tStackFilename) into tStackFileVersion
      
      local tFileVersions
      put tStackFileVersion into tFileVersions[1]
      put the minStackFileVersion of stack tStackName into tFileVersions[2]
      if highestVersionNumber(tStackFileVersion, tFileVersions[2]) is 2 then
         answer oxtIDELocalise("The preference to preserve stack file formats is set," && \
               "however, saving this stack file as version %1 will result in data loss." && \
               "The minimum stack file version for this stack is %2.", tFileVersions) \
               with oxtIDELocalise("Save as %1", tFileVersions) and  oxtIDELocalise("Save as %2", tFileVersions) and oxtIDELocalise("Cancel")
         if it is oxtIDELocalise("Cancel") then
            oxtIDESetEdited tStackName
            close stack "revSaving"
            return "Cancelled"
         else if it is oxtIDELocalise("Save as %2", tFileVersions) then
            put tFileVersions[2] into tStackFileVersion
         end if
      end if
   end if
   
   local tStackFileIsScriptOnly
   put oxtIDEStackFileIsScriptOnly(tStackFilename) into tStackFileIsScriptOnly
   
   if the scriptOnly of stack tMainStack and not tStackFileIsScriptOnly then
      answer oxtIDELocalise("Saving in script only format will result in loss of data as only the script will be saved." && \
            "Are you sure you wish to continue?") with oxtIDELocalise("No") and oxtIDELocalise("Yes")
      if it is not oxtIDELocalise("Yes") then
         oxtIDESetEdited tStackName
         close stack "revSaving"
         return "Cancelled"
      end if
   end if
   
   if the scaleFactor of stack tStackName is a number then
      set the cREVGeneral["scalefactor"] of stack tStackName to the scalefactor of stack tStackName
   end if
   
   local tOldStackFileType
   put the stackFileType into tOldStackFileType
   if the cPreserveStackCreator of stack "revPreferences" is true then
      local tOldFolder
      put the folder into tOldFolder
      
      if there is a file tStackFilename then
         set the itemDelimiter to "/"
         set the folder to item 1 to -2 of tStackFilename
         
         local tStackFileDetails
         put the detailed files into tStackFileDetails
         
         local tStackFileLeaf
         put the urlEncode of the last item of tStackFilename into tStackFileLeaf
         set the itemDelimiter to comma
         get item 11 of line lineOffset(tStackFileLeaf, tStackFileDetails) of tStackFileDetails
         if char 1 to 4 of it is not "????" then
            set the stackFileType to char 1 to 4 of it & "RSTK"
         end if
      end if
      
      set the folder to tOldFolder
   end if
   
   local tSaveResult
   
   -- Synthesize a "saveStackRequest" message
   if ideDispatchSaveStackRequest(tStackName) is "handled" then
      put empty into tSaveResult
      
   else
      if tStackFileVersion is not empty then
         save stack tStackName with format tStackFileVersion
      else
         save stack tStackName with newest format
      end if
      put the result into tSaveResult
   end if
   
   ## MJ - 17/07/2006 : Bug 3722, it appears these two lines here override the result...
   ## Hence the introduction of the above variable.
   set the stackFileType to tOldStackFileType
   
   unlock messages
   
   local tResult
   if tSaveResult is not empty then
      put tSaveResult & return after tResultLog
      if "backup" is in tSaveResult then put tSaveResult & return & "Check the file path, and make sure you have sufficient permissions." into tResult
      else put tSaveResult into tResult
      answer "Can't save stack" && tStackName && "due to an error:" & return & tResult
      close stack "revSaving"
   else
      -- Dispatch the post-save hook, straight after the save, but only if it succeeded.
      dispatch "revHookPostSaveStack" to me with pStackID
      
      oxtIDESetUnedited tStackName
      
      local tMainStackList
      put the mainStack of stack tStackName into tMainStackList
      put return & the substacks of stack tStackName after tMainStackList
      repeat for each line tStack in tMainStackList
         if tStack is empty then next repeat
         oxtIDESetUnedited tStack
      end repeat
      oxtUpdateRecentFiles tStackName
   end if
   
   repeat for each line tSelectedObject in tSelectedList
      set the selected of tSelectedObject to true
   end repeat
   
   delete last char of tResultLog
   put oxtIDELocalise("Save complete - click to continue") into line -1 of field 1 of stack "revSaving"
   
   -- MW-2012-09-17: [[ Bug 10388 ]] Flush events to stop bunching.
   get flushEvents("all")
   
   -- improve speed KM oct 07 4932
   local tTime
   put the milliseconds into tTime
   repeat
      if the milliseconds - tTime > 400 then exit repeat
      if the mouseClick then exit repeat
   end repeat
   
   --
   -- do we save custom icon?
   if the cMacCustomStackIcon of stack "revPreferences" is true then
      set cursor to watch
      if tStackFullPath contains "toolset" or tStackFullPath contains ".app" then
         -- we don't save a custom icon, because this is an IDE stack!
      else
         put oxtIDELocalise("Saving custom icon...") into line -1 of field 1 of stack "revSaving"
         set the pStackCustIcon of stack "revSaving" to tStackFullPath
         send "saveCustomIcon" to card 1 of stack "revSaving"
      end if
   end if
   
   --
   close stack "revSaving"
   set the defaultStack to tStackName
   
   return tResultLog
end oxtIDESaveStack

on oxtIDERevertToSavedStack pStackID
   set the defaultStack to pStackID
   
   local tLocalData
   put the topStack into tLocalData[1]
   answer warning oxtIDELocalise("Are you sure you want to revert to the last version saved?  All changes to stack %1 will be lost.", tLocalData)  with oxtIDELocalise("No") or oxtIDELocalise("Yes")
   if it is oxtIDELocalise("Yes") then
      revert
   end if
end oxtIDERevertToSavedStack

on oxtIDEActionSaveStack pStackID
   -- OXT-Beyond: in the web IDE a stack whose file is in the uploads
   -- folder, which the browser does not keep, is saved into the stacks
   -- folder, which it does (revWebIDELibrary)
   if oxtEnvironmentIsWeb() and exists(pStackID) then
      -- (the stack's long id names its file, which moves)
      oxtWebIDEKeepStack pStackID
      put the result into pStackID
   end if
   if there is a file the filename of pStackID then
      oxtIDESaveStack pStackID
   else
      oxtIDEActionSaveStackAs pStackID
   end if
end oxtIDEActionSaveStack

on oxtIDESaveStackAs pStackID, pFileName, pVersion
   if not exists (pStackID) then return __revIDEError("Target stack does not exist")
   if pFileName is empty then return __revIDEError("No path provided to save to")

   if pVersion is not empty then
      save pStackID as pFileName with format pVersion
   else
      save pStackID as pFileName with newest format
   end if
   
   local tShortName, tResult
   put the short name of pStackID into tShortName
   put the result into tResult
   if tResult is not empty then
      local tLocaliseSubstitutions
      put tShortName into tLocaliseSubstitutions[1]
      answer oxtIDELocalise("Can't save stack %1 with error:", tLocaliseSubstitutions) & return & tResult
      close stack "revSaving"
   else
      oxtIDESetUnedited tShortName
      
      local tMainStackList
      put the mainStack of pStackID into tMainStackList
      put return & the substacks of pStackID after tMainStackList
      repeat for each line tStack in tMainStackList
         if tStack is empty then next repeat
         oxtIDESetUnedited tStack
      end repeat
      oxtUpdateRecentFiles the short name of pStackID
   end if
end oxtIDESaveStackAs

on oxtIDEActionSaveStackAs pStackID, pSubstackOnly
   if not exists(pStackID) then __revIDEError("Target stack does not exist")
   
   local tMakeMainStack, tMainStackName, tStackName, tShortName
   put the short name of pStackID into tShortName
   
   global gREVMessageDispatch
   repeat for each line tStack in gREVMessageDispatch["revSaveStackRequest"]
      send "revSaveStackRequest" to this cd of stack tStack
   end repeat
   
   local tDefaultStackBackup
   put the defaultStack into tDefaultStackBackup
   
   # Saving if a substack
   put true into tMakeMainStack
   put the mainStack of stack tShortName into tMainStackName
   if tMainStackName is not tShortName and tMainStackName is not "Home" then
      if not pSubStackOnly then
         put false into tMakeMainStack
         put tMainStackName into tShortName
      end if
   end if
   
   put oxtFixPath(tShortName) into tStackName
   
   // MM-2012-03-09: Added new 5.5 stack file format to drop down.
   local tStackFileType
   local tStackFileIsScriptOnly = true
   
   if there is a file the filename of stack tShortName then 
      put oxtStackFileVersion(the filename of stack tShortName) into tStackFileType
      put oxtIDEStackFileIsScriptOnly(the filename of stack tShortName) into tStackFileIsScriptOnly
   end if
   
   # Prepare substitutions for localisation
   local tSubstitutions
   put tShortName into tSubstitutions[1]
   
   local tStackFilter, tStack24Filter, tStack27Filter, tStack55Filter, tStack70Filter, tStack80Filter
   put (oxtIDELocalise("OpenXTalk Stack") & "|oxtstack,livecode,rev|STAK|RSTK") into tStackFilter
   put (oxtIDELocalise("Legacy LiveCode Stack (2.4)") & "|livecode,rev|RSTK") into tStack24Filter
   put (oxtIDELocalise("Legacy LiveCode Stack (2.7)") & "|livecode,rev|RSTK") into tStack27Filter
   put (oxtIDELocalise("Legacy LiveCode Stack (5.5)") & "|livecode,rev|RSTK") into tStack55Filter
   put (oxtIDELocalise("Legacy LiveCode Stack (7.0)") & "|livecode,rev|RSTK") into tStack70Filter
   put (oxtIDELocalise("Legacy LiveCode Stack (8.0)") & "|livecode,rev|RSTK") into tStack80Filter
   
   replace "livecode" with "oxtstack" in tStackName -- (tperry) this part gives us the 'oxtstack' extension as default!
   local tVersion
   switch 
      default
         ask file oxtIDELocalise("Save stack %1 as:", tSubstitutions) with tStackName with type tStackFilter or type tStack80Filter or type tStack70Filter or type tStack55Filter or type tStack27Filter or type tStack24Filter
         break
      case the scriptOnly of stack tShortName
         put "script" after tStackName
         ask file oxtIDELocalise("Save script only stack %1 as:", tSubstitutions) with tStackName with type (oxtIDELocalise("OpenXTalk Script Only Stack") & "|livecodescript|RSTK")
         break
      case tStackFileType is 8.0
         ask file oxtIDELocalise("Save stack %1 as:", tSubstitutions) with tStackName with type tStack80Filter or type tStackFilter or type tStack70Filter or type tStack55Filter or type tStack27Filter or type tStack24Filter
         break
      -- OXT-Beyond: a 7.0 stack is offered 7.0 first, as LiveCode
      -- Community offered it, so that Save As keeps it in the format it
      -- came in and LiveCode 7 still opens it. OpenXTalk Lite (1.02) put
      -- the OpenXTalk (8.0) type first here, so Save As turned every 7.0
      -- stack into an 8.0 one unless the type was changed by hand.
      case tStackFileType is 7.0
         ask file oxtIDELocalise("Save stack %1 as:", tSubstitutions) with tStackName with type tStack70Filter or type tStackFilter or type tStack80Filter or type tStack55Filter or type tStack27Filter or type tStack24Filter
         break
      case tStackFileType is 5.5
         ask file oxtIDELocalise("Save stack %1 as:", tSubstitutions) with tStackName with type tStack55Filter or type tStackFilter or type tStack80Filter or type tStack70Filter or type tStack27Filter or type tStack24Filter
         break
      case tStackFileType is 2.7
         ask file oxtIDELocalise("Save stack %1 as:", tSubstitutions) with tStackName with type tStack27Filter or type tStackFilter or type tStack80Filter or type tStack70Filter or type tStack55Filter or type tStack24Filter
         break
      case tStackFileType is 2.4
         ask file oxtIDELocalise("Save stack %1 as:", tSubstitutions) with tStackName with type tStack24Filter or type tStackFilter or type tStack80Filter or type tStack70Filter or type tStack55Filter or type tStack27Filter
         break
   end switch
   put the result into tVersion
   
   switch tVersion
      case oxtIDELocalise("OpenXTalk Stack")
         put 8.0 into tVersion
         break
      case oxtIDELocalise("Legacy LiveCode Stack (8.0)")
         put 8.0 into tVersion
         break
      case oxtIDELocalise("Legacy LiveCode Stack (7.0)")
         put 7.0 into tVersion
         break
      case oxtIDELocalise("Legacy LiveCode Stack (5.5)")
         put 5.5 into tVersion
         break
      case oxtIDELocalise("Legacy LiveCode Stack (2.7)")
         put 2.7 into tVersion
         break
      case oxtIDELocalise("Legacy LiveCode Stack (2.4)")
         put 2.4 into tVersion
         break
      default
         put empty into tVersion
         break
   end switch
   
   # User cancelled the the ask dialog
   if it is empty then
      oxtIDESetEdited tShortName
      return "Cancelled"
   end if
   
   -- OXT-Beyond: the web IDE keeps the stack in the browser's storage, not
   -- in the downloads folder that ask file answers (revWebIDELibrary)
   if oxtEnvironmentIsWeb() then get oxtWebIDESavePath(it)
   
   # MacOS Auotmatically appends the filetype to the filename
   local tFilePath
   put oxtIDESaveAsFilePath(it, the scriptOnly of stack tShortName, the platform) into tFilePath
   
   local tFileVersions
   put tVersion into tFileVersions[1]
   put the minStackFileVersion of stack tShortName into tFileVersions[2]
   if tVersion is not empty and highestVersionNumber(tVersion, tFileVersions[2]) is 2 then
      answer oxtIDELocalise("Saving this stack file as version %1 will result in data loss." && \
            "The minimum stack file version for this stack is %2.", tFileVersions) \
            with oxtIDELocalise("Save as %1", tFileVersions) and  oxtIDELocalise("Save as %2", tFileVersions) and oxtIDELocalise("Cancel")
      if it is oxtIDELocalise("Cancel") then
         oxtIDESetEdited tShortName
         return "Cancelled"
      else if it is oxtIDELocalise("Save as %2", tFileVersions) then
         put tFileVersions[2] into tVersion
      end if
   end if
   
   # Display warning if user has not selected the latest file format
   if the scriptOnly of stack tShortName and not tStackFileIsScriptOnly then
      answer oxtIDELocalise("Saving in script only format will result in loss of data as only" & \
            " the script will be saved. Are you sure you wish to continue?") with oxtIDELocalise("No") and oxtIDELocalise("Yes")
      if it is not oxtIDELocalise("Yes") then
         oxtIDESetEdited tShortName
         return "Cancelled"
      end if
   end if
   
   # Window and Mac automatically present overwrite dialog
   if the platform is not in "Win32,MacOS" and there is a file tFilePath then
      answer warning oxtIDELocalise("File exists. Overwrite?") with oxtIDELocalise("Cancel") or oxtIDELocalise("OK")
      if it is oxtIDELocalise("Cancel") then
         return "Cancelled"
      end if
   end if
   
   # When making a substack a mainstack, it must clone default colors set on mainstack to substack
   # so that inherited values are preserved.
   local tStackColors, tHomeColors
   if tMakeMainStack and tShortName is not tMainStackName then
      put the colors of stack tShortName into tStackColors
      put the colors of stack "Home" into tHomeColors
      repeat with i = 1 to 8
         if line i of tStackColors is empty
         then put line i of tHomeColors into line i of tStackColors
      end repeat
      set the colors of stack tShortName to tStackColors
      set mainStack stack tShortName to tShortName
      set the cursor to watch
      -- remove revOnline fingerprint
      oxtRemoveRevOnlineKey "fingerprint",tMainStackName
      oxtIDESaveStack tMainStackName
   end if
   
   
   set the cursor to watch
   lock messages
   
   # RevOnline fingerprint enables the revOnline uploader automatically overwrite the stack if already uploaded.
   # Because you're saving as a new stack, this fingerprint should be removed.
   oxtRemoveRevOnlineKey "fingerprint",tShortName
   
   -- Synthesize a "saveStackRequest" message
   if ideDispatchSaveStackRequest(tShortName) is not "handled" then
      oxtIDESaveStackAs the long id of stack tShortName, tFilePath, tVersion
   end if
   
   unlock messages
   
   return empty
end oxtIDEActionSaveStackAs

-- OXT-Beyond: the file Save As writes, from the path the ask file dialog
-- answered. Outside macOS (whose dialog adds the type's extension itself)
-- a path with none of a stack's extensions is given one: .oxtstack for a
-- stack, .livecodescript for a script only stack, as LiveCode Community
-- gave .livecode and .livecodescript. OpenXTalk Lite (0.91) accepted only
-- .rev, .oxtstack and .livecodescript, so a stack saved as "x.livecode"
-- became "x.livecode.oxtstack" and "x.oxtscript" "x.oxtscript.oxtstackscript",
-- and gave a script only stack typed without an extension ".oxtstackscript",
-- which nothing opens as a script only stack.
function oxtIDESaveAsFilePath pPath, pScriptOnly, pPlatform
   local tExtension
   if pPath is empty or pPlatform is "MacOS" then return pPath
   repeat for each item tExtension in ".oxtstack,.livecode,.rev,.livecodescript,.oxtscript"
      if pPath ends with tExtension then return pPath
   end repeat
   if pScriptOnly then return pPath & ".livecodescript"
   return pPath & ".oxtstack"
end oxtIDESaveAsFilePath

on oxtIDEMoveSubstackToFile pStackID
   # Validate stack exists
   # Validate stack has a parent
   # Ask for the file to move it for
   # Set filename of stack / remove parent link
end oxtIDEMoveSubstackToFile

on oxtIDESaveAsStandalone pTarget
   local tStack
   if exists(pTarget) then
      put the short name of pTarget into tStack
   end if
   # Don't want the build process to be interruptable.
   set the allowInterrupts to false
   //ideMessagesSupressSet "true" - This was in the old message library. In 8.0 messages can't be supressed. Might want to add this in ideMessageSend
   try
      -- OXT-Beyond: somebody is here who can answer the builder's question
      -- about a library that Android has built in
      dispatch "oxtSBAskAboutInclusions" with true
      revSaveAsStandalone tStack
   finally
      dispatch "oxtSBAskAboutInclusions" with false
      # Bug 5111: Standalone has been built, process should now be interruptable.
      set the allowInterrupts to true
      //ideMessagesSupressSet "false"
   end try
end oxtIDESaveAsStandalone

on oxtIDEPrintPageSetup
   answer page setup
end oxtIDEPrintPageSetup

on oxtIDEPrintCurrentCard
   local tResult
   set the defaultStack to the topstack
   answer printer
   put the result into tResult
   if tResult is not "cancel" then
      open printing
      print this card
      close printing
   end if
end oxtIDEPrintCurrentCard

on oxtIDEPrintField pFieldID
   if not exists(pFieldID) then exit oxtIDEPrintField
   local tStackName, tLabel
   put oxtIDEStackOfObject(pFieldID) into tStackName
   put the label of stack tStackName into tLabel
   if tLabel is not empty then
      set the printTitle to tLabel
   else
      set the printTitle to tStackName
   end if
   
   oxtShowPrintDialog false,true
   oxtPrintField line 1 of pFieldID
end oxtIDEPrintField

on oxtIDEUndo
   # Check the IDE undo list (cached object rects)
   global gRevUndoList
   if gREVUndoList is not empty then
      # If it is not empty, restore all the objects' rects
      if line -1 of gREVUndoList is "width" then
         delete last line of gREVUndoList

         local tObject
         repeat for each line tLine in gREVUndoList
            put item 1 to -2 of tLine into tObject
            if there is a tObject then
               set the width of tObject to item -1 of tLine
            end if
            send "revCacheGeometry true" to tObject
         end repeat
      else if line -1 of gREVUndoList is "height" then
         delete last line of gREVUndoList
         repeat for each line l in gREVUndoList
            put item 1 to -2 of l into tObject
            if there is a tObject then set the height of tObject to item -1 of l
            send "revCacheGeometry true" to tObject
         end repeat
      else if line -1 of gREVUndoList is "rect" then
         delete last line of gREVUndoList
         repeat for each line l in gREVUndoList
            put item 1 to -5 of l into tObject
            if there is a tObject then set the rect of tObject to item -4 to -1 of l
            send "revCacheGeometry true" to tObject
         end repeat
      end if
      put empty into gREVUndoList
   else
      # Otherwise just use engine undo, and cache all the selected object rects
      undo
      repeat for each line l in the selObj
         send "revCacheGeometry true" to l
      end repeat
   end if

   # The selected object may change after undo
   ideMessageSend "ideSelectedObjectChanged"
end oxtIDEUndo

on oxtIDECut
   # Don't try and cut from a field with lockText true
   if the selectedField is not empty and the lockText of the selectedField then
      exit oxtIDECut
   end if
   
   lock screen
   
   if the selectedImage is not empty then
      # If the there is a selection in an image using the image selection tool
      # Then make sure no text is selected before doing the cut
      if the selectedText is not empty then 
         lock messages
         select empty
         unlock messages
      end if
      set the defaultStack to oxtTargetStack(the long id of the selectedImage)
      cut
      unlock screen
      exit oxtIDECut
   end if
   
   # Ensure the user is aware of the consequences of the cut wrt groups
   if oxtCheckGroupDelete() then
      cut
   end if
   
   unlock screen
   
   ideMessageSend "ideSelectedObjectChanged"
end oxtIDECut

on oxtIDECutText pTextChunk
   select pTextChunk
   oxtIDECut
end oxtIDECutText

on oxtIDECutObjects pObjectList
   oxtIDESelectObjects pObjectList
   oxtIDECut
end oxtIDECutObjects

on oxtIDECopy
   # If the there is a selection in an image using the image selection tool
   # Then make sure no text is selected before doing the copy
   if the selectedImage is not empty then
      if the selectedText is not empty then
         select empty
      end if
      set the defaultStack to oxtTargetStack(the long id of the selectedImage)
   end if
   copy
end oxtIDECopy

on oxtIDECopyText pTextChunk
   select pTextChunk
   oxtIDECopy
end oxtIDECopyText

on oxtIDECopyObjects pObjectList
   oxtIDESelectObjects pObjectList
   oxtIDECopy
end oxtIDECopyObjects

on oxtIDEPaste
   lock messages
   set the defaultStack to the topStack
   # Can't paste onto an IDE stack or a stack with cantModify set to true
   if the clipBoard is not text and (the mode of the topStack is not 1 or the cantModify of the topStack) then
      beep
      exit oxtIDEPaste
   end if
   
   
   # If we have image data in the clipboard but there is no image selection
   # the create a new image object and set the imageData
   if the clipBoard is "image" and the selectedImage is empty then
      lock messages
      lock screen
      create image
      put the clipBoardData["image"] into last image
      unlock messages
      unlock screen
      local tObjects
      put true into tObjects
      choose pointer tool
      select last image
   else
      -- MW-2012-02-10: [[ Bug ]] Make sure the IDE doesn't interfere with the textChanged
      --   message.
      unlock messages
      lock screen
      paste
      unlock screen
      lock messages
   end if
   
   # If objects have been pasted, assign them IDs for geometry caching
   if the clipBoard is "objects" or tObjects then
      local tMilliseconds
      put the milliseconds into tMilliseconds
      repeat for each line l in the selObj
         set the cREVGeneral["revUniqueID"] of l to tMilliseconds
         add 1 to tMilliseconds
      end repeat
   end if
   unlock messages
   
   # Pasting an object will cause the selection to change
   if the clipboard is "objects" or tObjects then
      ideMessageSend "ideSelectedObjectChanged"
   end if
end oxtIDEPaste

on oxtIDEPasteOntoStack pStack
   if not pStack begins with "stack" then
      exit oxtIDEPasteOntoStack
   end if
   
   lock screen
   lock messages
   set the defaultStack to pStack
   paste
   
   local tSelObj
   put the selobj into tSelObj
   
   local tMessage
   if tSelObj is empty then
      put the long id of this card into tSelObj
      put "ideNewCard" into tMessage
   else
      put "ideNewControl" into tMessage
   end if
   unlock messages
   unlock screen
   
   repeat for each line tObj in tSelObj
      oxtIDEMessageSend tMessage, tObj
   end repeat
end oxtIDEPasteOntoStack

on oxtIDEActionPasteUnformatted
   put the clipBoardData["text"] into the selection
end oxtIDEActionPasteUnformatted

on oxtIDEActionClearObjects pObjects
   oxtIDESelectObjects pObjects
   oxtIDEActionClear
end oxtIDEActionClearObjects

function oxtIDECheckClear pObjectList
   local tNames, tWarning
   put empty into tNames
   repeat for each line tControl in pObjectList
      if word 1 of tControl is "group" and the number of lines in the cardNames of tControl > 1 then
         answer warning "This group is placed on multiple cards," & cr & "really delete it?" with "Yes" or "No"
         if it is "No" then return false
      end if
      if word 1 of tControl is "group" and the dgProps["control type"] of tControl is "Data Grid" then
         answer warning "Would you like to delete the record template associated with this data grid? This action cannot be undone." with "Yes" or "No"
         if it is "Yes" then 
            local tTemplate
            put the dgProps["row template"] of tControl into tTemplate
            
            local tCardWord
            put wordoffset("card",tTemplate) into tCardWord
            
            local tTemplateCard
            put word tCardWord to -1 of tTemplate into tTemplateCard
            
            local tStackWord
            put wordoffset("stack",tTemplate) into tStackWord
            
            local tTemplateStack
            put word tStackWord to -1 of tTemplate into tTemplateStack
            if the number of cards in stack tTemplateStack is 2 then delete stack tTemplateStack
            else 
               delete tTemplateCard
            end if
         end if
      end if
      
      put the name of tControl & cr after tNames
   end repeat
   delete last char of tNames
   put "Are you sure you want to delete the following controls?" & cr & cr & tNames into tWarning
   answer warning tWarning with "No" or "Yes"
   return the result is "Yes"
end oxtIDECheckClear

on oxtIDEActionClear
   lock screen
   lock messages
   # Clear the selection in image selection context
   if the selectedImage is not empty then
      set the defaultStack to oxtTargetStack(the long id of the selectedImage)
      delete
      exit oxtIDEActionClear
   end if
   
   # Can't clear locked text
   if the selectedField is not empty and the lockText of the selectedField then
      exit oxtIDEActionClear
   end if
   
   # Otherwise delete objects or text
   set the defaultStack to the topStack
   local tSelObj
   put the selobj into tSelObj
   
   delete
   
   unlock messages
   repeat for each line tObj in tSelObj
      oxtIDEMessageSend "ideControlDeleted", tObj
   end repeat
   
   ideMessageSend "ideSelectedObjectChanged"
   unlock screen
end oxtIDEActionClear

on oxtIDEActionDuplicate
   lock screen
   if the selObj is not empty then
      set the defaultStack to oxtIDEStackOfObject(line 1 of (the selobj))
      
      # OK-2007-07-31 : Bug 4917. Instead of assuming that the duplicated controls will have the highest layer
      # numbers, we make certain that we select the correct objects by saving a list of each newly created control
      local tCreatedObjects, tID
      put the milliseconds into tID
      repeat for each line tObject in the selObj
         clone tObject
         if tCreatedObjects is empty then
            put the long id of it into tCreatedObjects
         else
            put return & the long id of it after tCreatedObjects
         end if
         
         if the right of last control > the right of this cd or the bottom of last control > the bottom of this cd then
            set the topLeft of the last control to 10, 10
         end if
         if word 1 of the name of tObject is not "group" then
            set the cREVGeneral["revUniqueID"] of last control to tID
            add 1 to tID
         else
            set the cREVGeneral["revUniqueID"] of last control to tID
            add 1 to tID

            repeat with tGroupedControl = 1 to the number of controls of the last group
               set the cREVGeneral["revUniqueID"] of control tGroupedControl of the last group to tID
               add 1 to tID
            end repeat
         end if
      end repeat
      select empty

      repeat for each line tCreatedObject in tCreatedObjects
         set the selected of tCreatedObject to true
      end repeat

      ideMessageSend "ideSelectedObjectChanged"
   end if
   unlock screen
   return tCreatedObjects
end oxtIDEActionDuplicate

on oxtIDEDuplicateCard
   local tStoreDefaultStack  --tl 26-5, restore clone card
   lock screen; lock messages
   put the defaultStack into tStoreDefaultStack
   set the defaultStack to the topStack
   clone this card
   set the defaultStack to tStoreDefaultStack
   unlock screen; unlock messages
end oxtIDEDuplicateCard

on oxtIDESelectAll
   # Can't select all objects on IDE stacks, but can in theory select text
   if the mode of the topStack is not 1 and the selectedField is empty then
      beep
      exit oxtIDESelectAll
   end if

   # In image selection context, select all creates a selection around the entire rect of the image
   if the selectedImage is not empty then
      lock screen
      set the defaultStack to oxtTargetStack(the long id of the selectedImage)
      local tRect
      put the rect of the selectedImage into tRect
      choose select tool
      drag from item 1 to 2 of tRect to item 3 to 4 of tRect
      unlock screen
      exit oxtIDESelectAll
   end if

   # In text selection context, ensure the target field is the focused one
   if the selectedField is not empty \
         and oxtTargetStack(the focusedObject) is oxtTargetStack(the long id of the selectedField) then
      if the lockText of the selectedField then exit to top
      select text of the selectedField
   else
      if the cantModify of the topStack then
         answer "This stack can't be modified"
         exit to top
      end if
      if the tool is not "pointer tool" then
         beep
         exit oxtIDESelectAll
      end if

      # Select all objects that can be selected
      lock screen
      lock messages
      set the defaultStack to the topStack
      repeat with i = 1 to the number of layers
         if the visible of control i or the showInvisibles then
            if not the cantSelect of control i then
               if the selectGroupedControls and (word 1 of the name of control i is "group" and the selectGroupedControls of control i is true) then
                  if word 1 of the name of control i is not "group" then
                     set the selected of control i to true
                  end if
               else
                  set the selected of control i to true
                  add the number of layers in control i to i
               end if
            else
               add the number of layers in control i to i
            end if
         end if
      end repeat
      unlock screen
      unlock messages
      ideMessageSend "ideSelectedObjectChanged"
   end if
end oxtIDESelectAll

on oxtIDEDeselectAll
   select empty
   ideMessageSend "ideSelectedObjectChanged"
end oxtIDEDeselectAll

on oxtIDEInvertObjectSelection
   # Can't select objects on IDE stacks
   if the mode of the topStack is not 1 then
      beep
      exit oxtIDEInvertObjectSelection
   end if
   lock screen
   lock messages
   set the defaultStack to the topStack
   repeat with i = 1 to the number of controls
      if (the visible of control i or the showInvisibles) and (not the selectGroupedControls or (the selectGroupedControls and word 1 of the name of control i is not "group")) then
         set the selected of control i to not the selected of control i
      end if
      if not the selectGroupedControls then add the number of layers in control i to i
   end repeat
   unlock screen
   unlock messages
   ideMessageSend "ideSelectedObjectChanged"
end oxtIDEInvertObjectSelection

on oxtIDEChooseBrowseTool
   oxtIDESetTool "browse"
end oxtIDEChooseBrowseTool

on oxtIDEChoosePointerTool
   oxtIDESetTool "pointer"
end oxtIDEChoosePointerTool

private function ideUserCanStyleText pObject
   if the owner of pObject is not empty then
      if the short name of the owner of pObject is "styledText" then
         return true
      end if
   end if
   
   return false
end ideUserCanStyleText

on ideActionStyleText pWhich, pValue
   local tSelectedObjects, tSelectedChunk, tIsField
   if the selectedField is not empty then
      put the long id of the selectedField into tSelectedObjects
      put true into tIsField
   else if the selectedObject is not empty then
      put oxtIDESelectedObjects() into tSelectedObjects
   end if
   
   put the selectedChunk into tSelectedChunk
   
   local tTargetStack, tIDEStack
   put oxtIDEStackOfObject(line 1 of tSelectedObjects) into tTargetStack
   put oxtIDEStackIsIDEStack(tTargetStack) into tIDEStack
   repeat for each line tSelectedObject in tSelectedObjects
      if tIDEStack then
         // Allow IDE stacks to handle whether user text style actions are valid on the target
         dispatch "ideStyleTextRequest" to tTargetStack with pWhich, pValue, tSelectedChunk, tSelectedObject
      else
         ideStyleText tSelectedChunk, tSelectedObject, tIsField, pWhich, pValue
      end if
   end repeat
end ideActionStyleText

-- The Text menu's Yellow Hilite (ideStyleText), which Use Owner's Color
-- takes off again
constant kIDEYellowHilite = "255,255,170"

-- Takes the Yellow Hilite off chars pFrom to pTo of field pField (a
-- reference), run by run, and leaves any other background colour there.
-- A selection whose chars have more than one background colour, the
-- hilite on one word and none on the rest, say, reports "mixed", so the
-- selection's own backColor cannot say where the hilite is
private command ideClearYellowHilite pField, pFrom, pTo
   local tRunStart, tChunk, tChar
   if pFrom is not an integer or pTo is not an integer or pFrom > pTo then
      exit ideClearYellowHilite
   end if
   put "char" && pFrom && "to" && pTo && "of" && pField into tChunk
   if the backColor of tChunk is kIDEYellowHilite then
      set the backColor of tChunk to empty
      exit ideClearYellowHilite
   end if
   repeat with tChar = pFrom to pTo + 1
      put "char" && tChar && "of" && pField into tChunk
      if tChar <= pTo and the backColor of tChunk is kIDEYellowHilite then
         if tRunStart is empty then
            put tChar into tRunStart
         end if
      else if tRunStart is not empty then
         put "char" && tRunStart && "to" && tChar - 1 && "of" && pField into tChunk
         set the backColor of tChunk to empty
         put empty into tRunStart
      end if
   end repeat
end ideClearYellowHilite

on ideStyleText pSelectedChunk, pSelectedObject, pIsField, pWhich, pValue
   local tSelectedObject, tSelectedChunk, tTarget, tTargetStack, tFieldVScrollPosition, tFieldHScrollPosition,
   
   if pSelectedChunk is empty and pSelectedObject is empty then
      exit ideStyleText
   end if
   
   if pIsField then
      put the vScroll of pSelectedObject into tFieldVScrollPosition
      put the hScroll of pSelectedObject into tFieldHScrollPosition
      if pSelectedChunk is not empty then
         put pSelectedChunk into tSelectedChunk
         put word 1 to 4 of tSelectedChunk & " " & pSelectedObject into tTarget
      end if
   else
      put the long ID of pSelectedObject into tSelectedObject
      put tSelectedObject into tTarget
   end if
   
   switch pWhich 
      case "plain"
         set the textStyle of tTarget to empty
         break
      case "bold"
      case "italic"
      case "underline"
      case "strikeout"
      case "box"
      case "link"
      case "condensed"
      case "expanded"
      case "threeDbox"
         if the textStyle[pWhich] of tTarget is true then
            set the textStyle[pWhich] of tTarget to false
         else
            set the textStyle[pWhich] of tTarget to true
         end if
         break
         
      case "subscript"
      case "superscript"
         local tTextShiftAmount
         
         if pWhich is "superscript" then put -4 into tTextShiftAmount
         else put 4 into tTextShiftAmount
         -- OXT-Beyond: the item is a toggle of its own direction only.
         -- Before, any shift at all made either item take the shift off,
         -- so Subscript on superscript text (or the other way round) did
         -- nothing that could be seen until it was chosen a second time,
         -- in LiveCode Community too. Text shifted the item's way loses
         -- its shift, as before; anything else gets the item's shift.
         local tTextShiftNow
         put the textShift of tTarget into tTextShiftNow
         if tTextShiftNow is a number and \
               ((tTextShiftNow < 0 and tTextShiftAmount < 0) or (tTextShiftNow > 0 and tTextShiftAmount > 0)) then
            put 0 into tTextShiftAmount
         end if
         
         set the textShift of tTarget to tTextShiftAmount
         break
      case "font"
         if pValue is "Use Owner's Font" then set the textFont of tTarget to empty
         else set the textFont of tTarget to pValue
         break
      case "size"
         if pValue is "Use Owner's Size" then
            set the textSize of tTarget to empty
         else if pValue is a number then
            set textSize of tTarget to pValue
         else if pValue contains "smaller" then -- added smaller and bigger options to text size menu (tperry 30-12-23)
            put tMakeObjTextSmaller(tTarget) into pValue
            set the textSize of tTarget to pValue
         else if pValue contains "bigger" then -- added smaller and bigger options to text size menu (tperry 30-12-23)
            put tMakeObjTextBigger(tTarget) into pValue
            set the textSize of tTarget to pValue
         else if pValue is "Other..." then
            ask "Choose the text size"
            if it is empty then
               exit ideStyleText
            else
               set textSize of tTarget to it
            end if
         end if
         break
         --case "color"
         --if pValue is "Use Owner's Color" then set the textColor of tTarget to empty
         --else if pValue is "Pen Color" then set textColor of tTarget to the penColor
         --else set textColor of tTarget to pValue
         --break
      case "color"
         if pValue is "Use Owner's Color" then
            set the textColor of tTarget to empty  --remove text color
            -- OXT-Beyond: and the Yellow Hilite below, where the text has
            -- it. OpenXTalk Lite (.91) emptied the backColor of whatever was
            -- selected, so with an object selected (a button, a field, a
            -- graphic) this item also took away the object's own background
            -- colour; LiveCode Community changed only the text colour.
            if pIsField and pSelectedChunk is not empty then
               ideClearYellowHilite pSelectedObject, word 2 of pSelectedChunk, word 4 of pSelectedChunk  --remove hilite
            end if
         else if pValue is "Pen Color" then set the textColor of tTarget to the penColor
         else if pValue is "Yellow Hilite" then
            set the backColor of tTarget to kIDEYellowHilite  --lite yellow hilite
            set the textColor of tTarget to "0,0,0"  -- explicitly set to black
         else set the textColor of tTarget to pValue
         break
      case "align"
         // If there is a selection we want to sent the alignment of the paragraph(s) in question
         if pSelectedChunk is not empty then
            local tStartChar, tEndChar, tStartPara, tEndPara, tParaFirstChar, tParaLastChar
            put word 2 of pSelectedChunk into tStartChar
            put word 4 of pSelectedChunk into tEndChar
            
            put the lineIndex of char tStartChar of tTarget into tStartPara
            put the lineIndex of char tEndChar of tTarget into tEndPara
            
            repeat with x = tStartPara to tEndPara
               put the charindex of line x of tTarget into tParaFirstChar
               put the charindex of line x of tTarget + the length of line x of tTarget - 1 into tParaLastChar
               set the textAlign of char tParaFirstChar to tParaLastChar of tTarget to pValue
            end repeat
            
         else
            set textAlign of tTarget to pValue
         end if
         break
   end switch
   
   if pIsField then
      set the vScroll of pSelectedObject to tFieldVScrollPosition
      set the hScroll of pSelectedObject to tFieldHScrollPosition
   end if
end ideStyleText

on oxtIDEStyleTextPlain
   ideActionStyleText "plain"
end oxtIDEStyleTextPlain

on oxtIDEStyleTextBold
      ideActionStyleText "bold"
end oxtIDEStyleTextBold

on oxtIDEStyleTextItalic
      ideActionStyleText "italic"
end oxtIDEStyleTextItalic

on oxtIDEStyleTextUnderline
      ideActionStyleText "underline"
end oxtIDEStyleTextUnderline

on oxtIDEStyleTextStrikeOut
      ideActionStyleText "strikeout"
end oxtIDEStyleTextStrikeOut

on oxtIDEStyleTextBox
      ideActionStyleText "box"
end oxtIDEStyleTextBox

on oxtIDEStyleText3DBox
      ideActionStyleText "threedbox"
end oxtIDEStyleText3DBox

on oxtIDEStyleTextLink
      ideActionStyleText "link"
end oxtIDEStyleTextLink

on oxtIDEStyleTextSubscript
      ideActionStyleText "subscript"
end oxtIDEStyleTextSubscript

on oxtIDEStyleTextSuperscript
      ideActionStyleText "superscript"
end oxtIDEStyleTextSuperscript

on oxtIDESetTextFont pFont
   local tCapChar
   -- adding part 2 of TerryL's "Frequent Fonts" script here 7-11-24 (tperry)
   local tSkipAddFont
   local tFreqFonts
   local pPick
   local tWdCount
   local tWord
   put false into tSkipAddFont
   put the cFreqFonts of stack "revMenubar" into tFreqFonts
   filter lines of tFreqFonts without empty -- we ignore empty lines in frequent fonts
   put pFont into pPick
   if char 1 of pPick is "(" then put true into tSkipAddFont -- we don't want to add things with the "(" character
   if pPick contains "use Owner's font" then put true into tSkipAddFont -- we don't want duplicates of "use owner's font"
   if pPick contains "rebuild font menu" then 
      put true into tSkipAddFont -- we skip & exit if this is chosen
      exit oxtIDESetTextFont
   end if
   if pPick contains "Clear recent fonts list" then 
      put true into tSkipAddFont -- we skip & exit if this is chosen
      exit oxtIDESetTextFont
   end if
   --
   if tSkipAddFont is false then
      replace "|" with space in pPick  --reconstruct font full name if submenu
      get lineOffset(cr& pPick &cr, cr& tFreqFonts &cr)  --line # where string = line
      if it <> "0" then delete line it of tFreqFonts  --already in list
      -- we sort out capitalisation
      put 0 into tWdCount
      repeat the number of words in pPick
         add 1 to tWdCount
         put word tWdCount of pPick into tWord
         put toUpper(char 1 of tWord) into tCapChar
         put tCapChar into char 1 of word tWdCount of pPick
      end repeat
      -- end sort capitalisation
      put pPick &cr before tFreqFonts  --add pPick to top of list, no sort
      if number(lines in tFreqFonts) > "10" then put line 1 to 10 of tFreqFonts into tFreqFonts  --max 10 fonts, discard last oldest font
      set the cFreqFonts of stack "revMenubar" to tFreqFonts  --update list (custom property)
      set the cRecentFontsList of stack "revPreferences" to tFreqFonts -- save it to prefs
      send "setupTextMenu" to stack "revMenubar" in 1 millisecond -- need to trigger font menu rebuild
   end if
   ideActionStyleText "font", pFont
end oxtIDESetTextFont

on oxtIDESetTextSize pSize
      ideActionStyleText "size", pSize
end oxtIDESetTextSize

on oxtIDESetTextColor pColor
      ideActionStyleText "color", pColor
end oxtIDESetTextColor

on oxtIDESetTextAlign pAlign
      ideActionStyleText "align", pAlign
end oxtIDESetTextAlign

on oxtIDEActionClearAllBreakpoints
   answer warning "Really clear all breakpoints from all open stacks?  This operation cannot be undone." with "Don't Clear" or "Clear"
   if it is "Clear" then 
      oxtDebuggerClearAllBreakpoints
   end if
end oxtIDEActionClearAllBreakpoints

function oxtIDETestTargets
   return oxtIDEDeployListTargets()
end oxtIDETestTargets

function oxtIDETestTarget
   return oxtIDEDeployGetTarget()
end oxtIDETestTarget

function oxtIDETestCanDeployToTarget pTarget
   return oxtIDEDeployIsPossible(pTarget)
end oxtIDETestCanDeployToTarget

on oxtIDESetTestTarget pTarget
   oxtIDEDeploySetTarget pTarget
end oxtIDESetTestTarget

on oxtIDEActionTest
   oxtIDEDeployAction
end oxtIDEActionTest

local sRestoreState
on oxtIDEToggle pProperty
   local tToggleMessage
   switch pProperty
      case "Suppress Messages"
         global gRevSuppressMessages
         put "suppressMessages" into tToggleMessage
         
         local tLine
         if not gREVSuppressMessages then
            -- ask for confirmation?
            if the cPromptToggleMsgSuppress of stack "revPreferences" is true then
               Answer "<b>Are you sure you want to suppress messages?</b> <br><br>" & return &¬
               "Suppressing IDE Messages is likely to prevent parts of the IDE working properly. It's best to leave this alone if you are unsure.<br> <br>" &¬
               "You can turn off this warning in the 'General' section of the preferences." with "Suppress" or "Cancel"
               if it is "Cancel" then
                  exit oxtIDEToggle
               end if
            end if
            --- end confirmation
            put true into gREVSuppressMessages
            # Send the suppress messages toggle message before actually suppressing messages
            ideMessageSend "ideToggleChanged:" & tToggleMessage
            set the lockCursor to false
            repeat for each line tLine in the pendingMessages
               if not oxtIDEObjectIsOnIDEStack(item 4 to -1 of tLine) then
                  cancel (item 1 of tLine)
               end if
            end repeat
            repeat for each line tLine in the frontScripts
               if not oxtIDEObjectIsOnIDEStack(tLine) then
                  put tLine & cr after sRestoreState["front"]
                  remove script of tLine from front
               end if
            end repeat
            repeat for each line tLine in the backScripts
               if not oxtIDEObjectIsOnIDEStack(tLine) then
                  put tLine & cr after sRestoreState["back"]
                  remove script of tLine from back
               end if
            end repeat
            repeat for each line tLine in the stacksInUse
               if not oxtIDEObjectIsOnIDEStack(tLine) then
                  put tLine & cr after sRestoreState["inUse"]
                  stop using stack tLine
               end if
            end repeat
            revInternal__LoadLibrary "revNoMessagesLibrary"
            exit oxtIDEToggle
         else
            revInternal__UnloadLibrary "revNoMessagesLibrary"
            put false into gREVSuppressMessages
            repeat for each line tLine in sRestoreState["front"]
               insert script of tLine into front
            end repeat
            repeat for each line tLine in sRestoreState["back"]
               insert script of tLine into back
            end repeat
            repeat for each line tLine in sRestoreState["inUse"]
               start using stack tLine
            end repeat
            delete variable sRestoreState
         end if
         break
      case "Suppress Errors"
         global gRevSuppressErrors
         if not gREVSuppressErrors or gREVSuppressErrors is empty then
            put true into gREVSuppressErrors
         else
            put false into gREVSuppressErrors
         end if
         put "suppressErrors" into tToggleMessage
         break
      case "Select Grouped Controls"
         set the selectGroupedControls to not (the selectGroupedControls)
         if the selectGroupedControls and word 1 of (the selObj) is "group" then
            select empty
            ideMessageSend "ideSelectedObjectChanged"
         end if
         put "selectGrouped" into tToggleMessage
         break
      case "Intersected Selections"
         if the selectionMode is "intersect" then
            set the selectionMode to "surround"
         else
            set the selectionMode to "intersect"
         end if
         put "selectionMode" into tToggleMessage
         break
      case "Script Debug Mode"
         oxtIDESetPreference "cREVScriptDebugMode", not oxtIDEGetPreference("cREVScriptDebugMode")
         put "scriptDebugMode" into tToggleMessage
         break
      case "Show IDE Stacks In Lists"
         put "ideStacksInLists" into tToggleMessage
         oxtIDEToggleShowIDEStacksInLists
         break
      case "Show Invisible Objects"
         put "showInvisibles" into tToggleMessage
         set the showInvisibles to not (the showInvisibles)
         break
      case "Rulers"
         put "rulers" into tToggleMessage
         if the mode of stack "revRulersH" is not 0 then
            revInternal__UnloadLibrary "revRulersScriptLibrary"
            lock messages
            close stack "revRulersH"
            close stack "revRulersV"
            unlock messages
         else
            lock messages
            oxtCalculateRulers
            if the mode of the topStack is 1 then
               palette "revRulersH"
               palette "revRulersV"
            end if
            unlock messages
         end if
         break
      case "Layout Guides" -- tperry, nicked this from RC4 version. Thanks to Paul for this!
         if the cLayoutGuides of stack "revPreferences" is true then
            -- the guides are on so turn them off
            lock screen
            send "extensionFinalize" to stack "community.ferruslogic.plugin.devguides" in 50 millisecs
            revInternal__UnloadLibrary "community.ferruslogic.plugin.devguides"
            -- lock messages
            close stack "community.ferruslogic.plugin.devguides"
            oxtIDESetPreference "cLayoutGuides", false
            -- unlock messages
            unlock screen
         else -- the guides are off so turn them on
            lock screen
            send "extensionInitialize" to stack "community.ferruslogic.plugin.devguides" in 50 millisecs
            revInternal__LoadLibrary "community.ferruslogic.plugin.devguides"
            -- lock messages
            open stack "community.ferruslogic.plugin.devguides"
            oxtIDESetPreference "cLayoutGuides", true
            -- unlock messages
            unlock screen
         end if
         # No need to send toggle message as idePreferenceChanged will be sent
         exit oxtIDEToggle
         break
      case "Backdrop"
         if the backDrop is "none" then
            set the backDrop to oxtIDEGetPreference("cBackDropColor")
            oxtIDESetPreference "cBackDrop", the backDrop
         else
            set the backDrop to "none"
            oxtIDESetPreference "cBackDrop", "none"
         end if
         # No need to send toggle message as idePreferenceChanged will be sent
         exit oxtIDEToggle
      case "Grid"
         if the grid is false then
            set the grid to true
            oxtIDESetPreference "cGrid", true
         else
            set the grid to false
            oxtIDESetPreference "cGrid", false
         end if
         # No need to send toggle message as idePreferenceChanged will be sent
         exit oxtIDEToggle
   end switch
   # Invisible objects
   # Ruler
   ideMessageSend "ideToggleChanged:" & tToggleMessage
end oxtIDEToggle

on oxtIDEToggleToolbar pWhich
   local tCurrentPref
   if pWhich is "Toolbar Text" then
      put oxtIDEGetPreference("cToolbarText") is true into tCurrentPref
      oxtIDESetPreference "cToolbarText", not tCurrentPref
   else if pWhich is "Toolbar Icons" then
      put oxtIDEGetPreference("cToolbarIcons") is true into tCurrentPref
      oxtIDESetPreference "cToolbarIcons", not tCurrentPref
   end if
   
   -- respect the new OXT Lite icon spacing (tperry 30-11-23)
   -- move location of dictionary button (tperry)
   set the topleft of cd btn "Dictionary" of card 1 of wd "revMenuBar" to the left of cd btn "errors" of cd 1 of wd "revMenuBar" + 80, the top of cd btn "errors" of cd 1 of wd "revMenuBar"
   send "mbAdjustWindowSize" to stack "revMenuBar"
   set the left of group "toolbar" of stack "revMenubar" to the left of stack "revMenubar" +12 -- position toolbar group to the right-hand edge of wd (tperry)   
end oxtIDEToggleToolbar

-- View > Show IDE Stacks In Lists. Adapted from HyperXTalk 084195cbe and
-- e02b2627d (Emily-Elizabeth Howard): the preference is toggled here
-- instead of through the checkbox of the Preferences stack. The old way
-- sent oxtToggleShowStacks to that checkbox, which, the first time in a
-- session, loaded revPreferencesGUI, whose opening reset the checkbox
-- before it was read, so the menu item took several clicks. The Project
-- Browser and the Message Box subscribe to idePreferenceChanged:
-- cShowRevolutionStacks, as Preferences does; the other lists are refreshed
-- here.
on oxtIDEToggleShowIDEStacksInLists
   global gREVShowStacks
   local tShow
   put oxtIDEGetPreference("cShowRevolutionStacks") is not true into tShow
   put tShow into gREVShowStacks
   lock screen
   oxtIDESetPreference "cShowRevolutionStacks", tShow
   if the mode of stack "revSearch" is not 0 then
      send "oxtFeedBack" to stack "revSearch"
   end if
   oxtUpdateAB
   repeat for each line tPalette in oxtPalettesList()
      send "revUpdatePalette" to this card of stack tPalette
   end repeat
   unlock screen
end oxtIDEToggleShowIDEStacksInLists

-- OXT-Beyond: the IDE's windows that are script-only stacks have their look
-- and their controls from a kit, which is their behavior: revToolKit for a
-- tool window, revSettingsKit for one of settings. Each of the kits is the
-- behavior of the next. They are loaded here, in that order, as the engine
-- does not look for a behavior that is not in memory; and one that had gone
-- and is loaded again is set again, as it is not found again by itself.
command oxtIDEUseKit pStack, pKit
   local tFolder, tName, tBefore, tFresh
   put oxtEnvironmentToolsetPath() & "/palettes/" into tFolder
   put false into tFresh
   repeat for each item tName in "revLearnKit,revToolKit,revSettingsKit"
      if tName is not among the lines of the mainStacks then
         -- (naming a stack's file loads the stack)
         if tName is "revLearnKit" then
            get the short name of stack (tFolder & "learn/revlearnkit.livecodescript")
         else
            get the short name of stack (tFolder & "toolkit/" & toLower(tName) & ".livecodescript")
         end if
         put true into tFresh
      end if
      if tFresh and tBefore is not empty then
         set the behavior of stack tName to the long id of stack tBefore
      end if
      if tName is pKit then
         exit repeat
      end if
      put tName into tBefore
   end repeat
   if tFresh or the behavior of pStack is empty then
      set the behavior of pStack to the long id of stack pKit
   end if
end oxtIDEUseKit

-- OXT-Beyond: a drawing, in the words of SVG, as the text of an image takes
-- it. To compile one takes a few milliseconds, and a window has the same
-- icon on many of its buttons, in the same colour, and again the next time
-- it opens: each is compiled once. (The M of a path is not its m.)
local sDrawings
constant kMostDrawings = 600

function oxtIDEDrawing pSvg
   set the caseSensitive to true
   if sDrawings[pSvg] is empty then
      if the number of elements of sDrawings >= kMostDrawings then
         put empty into sDrawings
      end if
      put drawingSvgCompile(pSvg) into sDrawings[pSvg]
   end if
   return sDrawings[pSvg]
end oxtIDEDrawing

-- OXT-Beyond: the Release Notes, for the Help menu, About and Preferences:
-- the window with the changelog, or the classic stack with the Option (Alt)
-- key down or when the window cannot open. (This was on a card of the
-- classic Preferences, which had to be loaded for it.)
command oxtIDEShowReleaseNotes
   local tFolder, tHow, tError
   put oxtEnvironmentToolsetPath() & "/palettes/updates/" into tFolder
   if the optionKey is not down and there is a file (tFolder & "revreleasenotes.livecodescript") then
      try
         dispatch "oxtReleaseNotesShow" to stack (tFolder & "revreleasenotes.livecodescript")
         put it into tHow
      catch tError
         put empty into tHow
      end try
      if tHow is "handled" then
         exit oxtIDEShowReleaseNotes
      end if
   end if
   open stack (tFolder & "ReleaseNotes.oxtstack")
end oxtIDEShowReleaseNotes

on oxtIDETogglePalette pPaletteName
   local tChangeWDMode, tFixDistros
   local tStackName
   put oxtIDEPaletteToStackName(pPaletteName) into tStackName
   --
   lock screen
   lock messages
   put false into tChangeWDMode
   if the mode of stack tStackName is 0 or the visible of stack tStackName is false then
      -- it's not visible, so show it
      if the platform contains "linux" then -- check to see if we are linux
         put "icewm,xubuntu,ubuntu,xfce" into tFixDistros -- these are the distros (sessions) to adjust
         set the itemdelimiter to ","
         -- OXT-Beyond: either variable named among them, as in the front
         -- script. OpenXTalk Lite (1.06) never looked $DESKTOP_SESSION_WM up
         if $DESKTOP_SESSION_WM is among the items of tFixDistros \
               or $DESKTOP_SESSION is among the items of tFixDistros then put true into tChangeWDMode
      end if -- not linux
      if tChangeWDMode is true then -- we should change the mode
         -- OXT-Beyond: the window is opened modeless at once. It was opened
         -- as a palette and then made modeless, and setting the style of an
         -- open stack makes its window again: on Ubuntu the Message Box
         -- (Ctrl+M) and the Tools palette (Ctrl+T) came up twice, zooming in
         -- and painting more than once, and with the backdrop shown the
         -- window manager could leave the keyboard in the backdrop between
         -- the two. The style is set first, while the window is not on the
         -- screen, so the stack keeps the style it was given before.
         if the style of stack tStackName is not "modeless" then
            set the style of stack tStackName to "modeless"
         end if
         oxtIDEOpenPalette pPaletteName, true
         -- a palette oxtIDEOpenPalette opens in another mode is still made
         -- modeless, as before
         if the mode of stack tStackName is not 3 then
            set the style of stack tStackName to "modeless" -- mode of this stack
         end if
      else
         oxtIDEOpenPalette pPaletteName -- open the wd as palette
      end if
      -- OXT-Beyond: a palette shown from its menu item is seen. One that
      -- opened while the IDE still took itself to be starting got the
      -- start-up's blendLevel of 99 (its preOpenStack), so it was ticked
      -- in the Tools menu and could not be seen, however often it was
      -- picked (richmond62, openxtalk.org p=26724). Only the IDE's
      -- palettes take that blendLevel; one a script gave its own is kept
      if there is a stack tStackName and the blendLevel of stack tStackName is 99 and \
            the visible of stack tStackName and not oxtIDEStartupSplashIsOpen() then
         set the blendLevel of stack tStackName to 0
      end if
   else
      -- it was visible, so close it
      close stack tStackName
   end if
   unlock messages
   unlock screen
end oxtIDETogglePalette

-- OXT-Beyond: true while the start-up's splash is on the screen, the
-- time the IDE's palettes are kept at a blendLevel of 99 for
function oxtIDEStartupSplashIsOpen
   return there is a stack "revSplash" and the mode of stack "revSplash" is not 0
end oxtIDEStartupSplashIsOpen

on oxtIDETogglePaintAndDrawTools
   local tToolsOnShow
   put oxtIDEGetPreference("revTools_show") into tToolsOnShow
   if "paint" is among the items of tToolsOnShow then
      delete item itemoffset("paint", tToolsOnShow) of tToolsOnShow
   else
      if tToolsOnShow is empty then
         put "paint" into tToolsOnShow
      else
         put comma & "paint" after tToolsOnShow
      end if
   end if
   oxtIDESetPreference "revTools_show", tToolsOnShow
end oxtIDETogglePaintAndDrawTools

function oxtIDEAvailablePaletteState
   # return palette name & visibility
   local tState
   repeat for each item tPalette in oxtIDEAvailablePalettes()
      if tState is empty then
         put tPalette & comma & oxtIDEPaletteIsVisible(tPalette) into tState
      else
         put return & tPalette & comma & oxtIDEPaletteIsVisible(tPalette) after tState
      end if
   end repeat
   return tState
end oxtIDEAvailablePaletteState

on oxtIDEDocumentationLoad pSection, pItem, pExtra
   # For now, just open the dictionary
   oxtIDEOpenPalette "dictionary"
end oxtIDEDocumentationLoad

on oxtIDELaunchResource pName
   switch pName
      case "Buy"
         launch url "https://livecode.com/products/livecode-platform/pricing/"
         break
      case "Support"
         launch url "https://livecode.com/resources/support/"
         break
      case "License Agreement"
         launch document (oxtEnvironmentToolsPath() & slash & "License Agreement.txt")
         break
      case "Release Notes"
         launch document (oxtEnvironmentToolsPath() & slash & "Release Notes.pdf")
         break
      case "User Guide"
         set the itemdelimiter to "/"
         put item 1 to -3 of the filename of stack "home" into tPDFPath
         launch document (tPDFPath & "/Documentation/PDF/" & "User Guide.pdf") -- changed for specific MacOS support 24-12-23 (tperry)
         break
      case "Data Grid Guide"
         set the itemdelimiter to "/"
         put item 1 to -3 of the filename of stack "home" into tPDFPath
         launch document (tPDFPath & "/Documentation/PDF/" & "Data Grid Guide.pdf") -- changed for specific MacOS support 19-1-24 (tperry)
         -- launch document (specialFolderPath("engine") & "/Documentation/PDF/" & "Data Grid Guide.pdf")
         break
      case "Tutorials"
         answer file "Please select a tutorial stack..." with (specialFolderPath("engine") & "/Resources/Examples/")
         if it = empty then exit to top
         open stack it
         break
      case "Forums"
         launch url "https://www.openxtalk.org/forum"
         break
      case "Sample Stacks"
         launch url "https://livecodeshare.runrev.com/"
         break
      case "Lessons"
         launch url "https://lessons.livecode.com/m/4071"
         break
      case "Donate"
         answer "OpenXTalk.org is a volunteer non-profit project." &cr& \
               "Donations are not yet being accepted." with "Cancel" or "OK" titled "Thank You"
         if it = "Cancel" then exit to top
         --launch url "https://www.xxx.com"  --goFundMe?
         break
      case "Sample Scripts"
         launch url "http://lessons.runrev.com/m/2592"
         break
      case "Beginners Guide"
         launch url "https://livecode.com/resources/guides/beginners-guide/"
         break
         --case "Tutorials"
         launch url "http://livecode.com/links/livecode/tutorials"
         break
      case "All Guides"
         launch url "http://livecode.com/links/livecode/guides"
         break
         --case "Forums"
         launch url "http://livecode.com/links/livecode/forum"
         break
      case "Technical Questions"
         launch url "http://livecode.com/links/stackoverflow"
         break
      case "Discussion List"
         launch url "http://livecode.com/links/lists"
         break
      case "Newsletters"
         launch url "http://livecode.com/links/livecode/newsletters"
         break
      case "Resources"
         launch document oxtEnvironmentToolsPath() & slash & "Resources"
         break
   end switch
end oxtIDELaunchResource

on oxtIDEActionRelicense
   answer question "Are you sure you want to re-license? Clicking " & quote & "Ok" & quote & " will restart LiveCode and you will be asked re-activate." with "Cancel" or "OK"
   if it is "OK" then
      oxtIDERelicense
   end if
end oxtIDEActionRelicense

on oxtIDERelicense
   revReLicense
end oxtIDERelicense

on oxtIDEQuit
   quit
end oxtIDEQuit

on oxtIDEErrorDialog pExecutionError, pScriptError
   set the executionError of stack "revErrorDisplay" to pExecutionError
   set the scriptError of stack "revErrorDisplay" to pScriptError
   local tObject
   put empty into tObject
   repeat for each line l in pExecutionError
      if item 1 of l is 353 then
         put item -1 of l into tObject
         exit repeat
      end if
   end repeat
   if tObject is empty then
      put the long id of the target into tObject
   end if
   set the errorObject of stack "revErrorDisplay" to tObject
   if the mode of stack "revErrorDisplay" is not 0 then
      send "openStack" to stack "revErrorDisplay"
      send "preOpenCard" to stack "revErrorDisplay"
      send "opencard" to stack "revErrorDisplay"
   else
      modeless "revErrorDisplay"
   end if
end oxtIDEErrorDialog

on oxtIDEToggleLockLocationOfObjects pObjects
   repeat for each line tObject in pObjects
      set the lockLoc of tObject to not (the lockLoc of tObject)
   end repeat
end oxtIDEToggleLockLocationOfObjects

on oxtIDEActionEditGroup
   oxtIDEEditGroup the selobj
end oxtIDEActionEditGroup

on oxtIDEEditGroup pGroup
   set the defaultStack to the topStack
   if word 1 of pGroup is "group" then
      if oxtMenuManagerGroup(pGroup) then
         answer error "Can't edit group that is in use by the Menu Manager.  To edit this group close the Menu Manager."
         exit oxtIDEEditGroup
      end if
      start editing pGroup
   else if the editBg then
      set the editBg to false
   end if
end oxtIDEEditGroup

on oxtIDEStopEditingGroup
   # TS-2015-09-02: [[ Bug 15854 ]] Set the defaultStack before executing the "stop editing" command.
   set the defaultStack to the topStack
   stop editing
end oxtIDEStopEditingGroup

on oxtIDEPasteIntoGroup pGroup
   lock screen
   start editing pGroup
   choose pointer tool
   set the defaultStack to the topStack
   paste
   stop editing
   unlock screen
end oxtIDEPasteIntoGroup

on oxtIDEEditImage pImages
   # Make sure we have an image
   if oxtIDETypeOfObject(line 1 of pImages) is not "image" then
      exit oxtIDEEditImage
   end if
   local tImageEditor
   put oxtIDEGetPreference("cEditorPath") into tImageEditor
   
   local tAppExists
   put false into tAppExists
   if there is a file tImageEditor then
      put true into tAppExists
   else if the platform is "macos" and there is a folder tImageEditor then
      put true into tAppExists
   end if
   
   if tImageEditor is empty or not tAppExists then
      answer warning "You haven't selected an external image editor application, or I couldn't find the editor selected.  Would you like to select one?  (Note the editor you select must be able to handle PNG format images.)" with "Cancel" or "Select now"
      if it is "Cancel" then exit oxtIDEEditImage
      if it is "select now" then
         if the platform is "MacOS"
         then answer file "Select an image editor:" with filter "APPL"
         else answer file "Select an image editor:"
         if it is empty then exit oxtIDEEditImage
         put it into tImageEditor
         oxtIDESetPreference "cEditorPath", tImageEditor
      end if
   end if
   
   set the defaultStack to the topStack	

   local tNumber, tImagePath, tLineNo, tTempFiles, tNumbersUsed
   put 0 into tLineNo
   repeat for each line tImage in pImages
      # The image itself, not "image tNumber": in a stack whose
      # hcAddressing is true, the number of a background's image counts
      # the background's images, and image tNumber is a card's
      put the number of tImage into tNumber
      # Each image its own temporary file: temp<N>.png, as always, for
      # the first image of a number, and temp<N>-<line>.png for another
      # of the same number (a card's and a background's image in such a
      # stack), which used to share the first one's file, so that Update
      # gave the first image the second's picture and emptied the second
      add 1 to tLineNo
      if tNumbersUsed[tNumber] is true then
         put "temp" & tNumber & "-" & tLineNo & ".png" into tTempFiles[tLineNo]
      else
         put "temp" & tNumber & ".png" into tTempFiles[tLineNo]
         put true into tNumbersUsed[tNumber]
      end if
      if the fileName of tImage is not empty then
         put the fileName of tImage into tImagePath
         local tEditFileName
         put true into tEditFileName
      else
         local tReturn 
         put the fileType into tReturn
         set the fileType to "PNGf????"
         try
            export tImage to file tTempFiles[tLineNo] as png
         catch tError
            answer error line (item 1 of line 1 of tError) of the cErrorsList \
                  of cd 1 of stack "revErrorDisplay"
            exit oxtIDEEditImage
         end try
         set the fileType to tReturn
         put the directory & "/" & tTempFiles[tLineNo] into tImagePath
      end if
      
      if tImageEditor is among the lines of the openProcesses then 
         kill process tImageEditor
      end if
      launch tImagePath with tImageEditor
      if the result is not empty then
         answer error "There was a problem launching the editor." & cr & the result with "Cancel"
         exit oxtIDEEditImage
      end if
   end repeat
   
   if tEditFileName then  
      answer "Now launching image editor.  Use the editor to make changes to the image, then save the image and close the editor."
      else 
         answer "Now launching image editor.  Use the editor to make changes to the image, then save the image and close the editor.  Then click Update to update the image." with "Cancel" or "Update"
      end if
      
      if it is "OK" then
         repeat for each line tImage in pImages
            put the number of tImage into tNumber
            
            local tFileName
            put the fileName of tImage into tFileName
            set the fileName of tImage to empty
            set the fileName of tImage to tFileName
         end repeat
         exit oxtIDEEditImage
      end if
      if it is "cancel" then
         repeat with tLineNo = 1 to the number of lines of pImages
            delete file tTempFiles[tLineNo]
         end repeat
      else
         put 0 into tLineNo
         repeat for each line tImage in pImages
            add 1 to tLineNo
            set the text of tImage to URL ("binfile:" & tTempFiles[tLineNo])
            delete file tTempFiles[tLineNo]
         end repeat
      end if
end oxtIDEEditImage

on oxtIDEToggleMagnifyOfImage pImage
   # Make sure we have an image
   if oxtIDETypeOfObject(pImage) is not "image" then
      exit oxtIDEToggleMagnifyOfImage
   end if
   
   set the magnify of pImage to not (the magnify of pImage)
   if the magnify of pImage then
      if the tool is "pointer tool" or the tool is "browse tool" then 
         oxtIDESetTool "select tool"
      end if
   end if
end oxtIDEToggleMagnifyOfImage

on oxtIDEMakeImageOriginalSize pImage
   # Make sure we have an image
   if oxtIDETypeOfObject(pImage) is not "image" then
      exit oxtIDEMakeImageOriginalSize
   end if
   
   set the width of pImage to the formattedWidth of pImage
   set the height of pImage to the formattedHeight of pImage
end oxtIDEMakeImageOriginalSize

on oxtIDEActionPasteTextIntoField pField
   # Make sure we have an field
   if oxtIDETypeOfObject(pField) is not "field" then
      exit oxtIDEActionPasteTextIntoField
   end if
   lock screen
   lock messages
   local tLockText, tTraversalOn
   put the lockText of pField into tLockText
   put the traversalOn of pField into tTraversalOn
   set the lockText of pField to false
   set the traversalOn of pField to true
   if the selection is not empty and the long id of the selectedField is pField then
      paste
   else
      select after text of pField
      paste
   end if
   set the lockText of pField to tLockText
   set the traversalOn of pField to tTraversalOn
   unlock messages
   unlock screen
end oxtIDEActionPasteTextIntoField

on oxtIDEToggleLockTextOfField pField
   # Make sure we have an field
   if oxtIDETypeOfObject(pField) is not "field" then
      exit oxtIDEToggleLockTextOfField
   end if
   
   set the lockText of pField to not (the lockText of pField)
end oxtIDEToggleLockTextOfField

on oxtIDEToggleTraversalOnOfField pField
   # Make sure we have an field
   if oxtIDETypeOfObject(pField) is not "field" then
      exit oxtIDEToggleTraversalOnOfField
   end if
   
   set the traversalOn of pField to not (the traversalOn of pField)
end oxtIDEToggleTraversalOnOfField

on oxtIDEStartPlayingPlayer pPlayer
   # Make sure we have an player
   if oxtIDETypeOfObject(pPlayer) is not "player" then
      exit oxtIDEStartPlayingPlayer
   end if
   
   start playing pPlayer 
end oxtIDEStartPlayingPlayer

on oxtIDEStopPlayingPlayer pPlayer
   # Make sure we have an player
   if oxtIDETypeOfObject(pPlayer) is not "player" then
      exit oxtIDEStopPlayingPlayer
   end if
   
   stop playing pPlayer 
end oxtIDEStopPlayingPlayer

on oxtIDETogglePausedOfPlayer pPlayer
   # Make sure we have an player
   if oxtIDETypeOfObject(pPlayer) is not "player" then
      exit oxtIDETogglePausedOfPlayer
   end if

   set the paused of pPlayer to not the paused of pPlayer
end oxtIDETogglePausedOfPlayer

on oxtIDESendMessageToObject pMessage, pTarget
   # Make sure message is not handled by a frontscript
   local tScriptsList
   put the frontScripts into tScriptsList
   
   local tRemoveFrontList
   repeat for each line tScript in tScriptsList
      # AL-2015-07-28: [[ Bug 14971 ]] Don't remove the debugger from the frontscripts when sending message
      if char 1 to 3 of the short name of tScript is "rev" and the short name of tScript is not "revDebuggerLibrary" then
         if tRemoveFrontList is empty then
            put tScript into tRemoveFrontList
         else
            put return & tScript after tRemoveFrontList
         end if
         remove script of tScript from front
      end if
   end repeat

   send pMessage to pTarget 
   
   # Restore frontscripts
   repeat for each line tScript in tRemoveFrontList
      insert script of tScript into front
   end repeat
end oxtIDESendMessageToObject

on oxtIDEActionInspectCard
   oxtIDEOpenInspectorForObjects the long id of this card of the topStack
end oxtIDEActionInspectCard

on oxtIDEActionInspectStack
   oxtIDEOpenInspectorForObjects the topStack
end oxtIDEActionInspectStack

on oxtIDEActionInspectObjects
   oxtIDEOpenInspectorForObjects the selobj
end oxtIDEActionInspectObjects

on oxtIDEActionEditScriptOfObjects
   oxtIDEEditScriptOfObjects the selobj
end oxtIDEActionEditScriptOfObjects

on oxtIDEActionEditScriptOfCard
   oxtIDEEditScriptOfObject the long ID of this card of the topstack
end oxtIDEActionEditScriptOfCard

on oxtIDEActionEditScriptOfStack
   oxtIDEEditScriptOfObject the topStack
end oxtIDEActionEditScriptOfStack

/*
Returns an array with keys the object types and values the corresponding 'kinds'
*/
function oxtIDEAvailableControls
   -- tperry 13-4-24 (this needs to be modular)
   local tObjectsA, tType, tTitle
   repeat for each key tTypeID in sClassicObjectProperties
      put sClassicObjectProperties[tTypeID]["type"] into tType
      if tType is "card" or tType is "stack" or tType is "group" then
         next repeat
      end if
      -- OXT-Beyond: as the Tools palette (oxtIDEClassicControls)
      if tTypeID is "com.livecode.interface.classic.Player" and __playerToolHidden() then
         next repeat
      end if
      put sClassicObjectProperties[tTypeID]["title"] into tTitle
      if tTitle is empty then
         next repeat
      end if
      put tTypeID into tObjectsA[tTitle]["kind"]
      put tType into tObjectsA[tTitle]["type"]
   end repeat
   return tObjectsA
end oxtIDEAvailableControls

function oxtIDEAvailableWidgets
   local tWidgetsA, tType, tTitle, tDataA
   put oxtIDEExtensions("widget", "installed", true) into tDataA
   repeat for each key tTypeID in tDataA
      put tDataA[tTypeID]["title"] into tTitle
      if tTitle is empty then
         next repeat
      end if
      put tTypeID into tWidgetsA[tTitle]["kind"]
   end repeat 
   return tWidgetsA
end oxtIDEAvailableWidgets

on oxtIDEToggleReshapeGraphic
   if "revReshapeLibrary" is not among the lines of revInternal__ListLoadedLibraries() then
      choose pointer tool
      revInternal__LoadLibrary "revReshapeLibrary"
      oxtSetMarkers
   else
      oxtSetMarkers "true"

      revInternal__UnloadLibrary "revReshapeLibrary"
   end if
end oxtIDEToggleReshapeGraphic

on oxtIDEPlaceGroupOnCard pGroupID
   # OK-2009-10-02 : Code was breaking with groups named "Background", and seemed to be overcomplicated.
   set the defaultStack to the topStack
   if pGroupID is not empty then
      place background id pGroupID onto this card
      if the tool is "pointer tool" then
         do ("select background id" & quote & pGroupID & quote)
      end if
   end if
end oxtIDEPlaceGroupOnCard

on oxtIDEActionRemoveGroupFromCard
   set the defaultStack to the topStack
   
   if the editBg of this stack then
      answer error "This group is nested and cannot be removed separately from its owner group."
      exit oxtIDEActionRemoveGroupFromCard
   end if
   
   repeat for each line tObject in (the selobj)
      if word 1 of the owner of tObject is among the items of "background,group" then
         answer error "This group is nested and cannot be removed separately from its owner group."
         exit oxtIDEActionRemoveGroupFromCard
      end if
   end repeat
   
   repeat for each line tObject in (the selobj)
      if word 1 of tObject is "group" then
         remove tObject from this cd
      end if
   end repeat
end oxtIDEActionRemoveGroupFromCard

on oxtIDEActionAlign pAlignment
   oxtIDEAlignControls the selobj, pAlignment
end oxtIDEActionAlign

on oxtIDERelayerControls pObjectList, pMode
   #maintain the layer order of the target objects
   local tObjectArray
   repeat for each line tObject in pObjectList
      put tObject into tObjectArray[the layer of tObject]    
   end repeat
   
   local tLayers
   put keys(tObjectArray) into tLayers
   
   local tRelayerGrouped
   put the relayerGroupedControls into tRelayerGrouped
   
   set the relayerGroupedControls to true
   switch pMode
      case "send to back"
         sort lines of tLayers numeric descending
         repeat for each line tLayer in tLayers
            relayer tObjectArray[tLayer] to back of owner
         end repeat
         break
      case "bring to front"
         sort lines of tLayers numeric ascending
         repeat for each line tLayer in tLayers
            relayer tObjectArray[tLayer] to front of owner
         end repeat
         break
      case "move forward"
         sort lines of tLayers numeric descending
         repeat for each line tLayer in tLayers
            set the layer of tObjectArray[tLayer] to tLayer +1 
         end repeat
         break
      case "move backward"
         sort lines of tLayers numeric ascending
         repeat for each line tLayer in tLayers
            set the layer of tObjectArray[tLayer] to tLayer -1 
         end repeat
         break
   end switch
   set the relayerGroupedControls to tRelayerGrouped
end oxtIDERelayerControls

on oxtIDEActionSendToBack
   oxtIDESendToBack the selobj
end oxtIDEActionSendToBack

on oxtIDESendToBack pObjectList
   oxtIDERelayerControls pObjectList, "send to back"
end oxtIDESendToBack

on oxtIDEActionBringToFront
   oxtIDEBringToFront the selobj
end oxtIDEActionBringToFront

on oxtIDEBringToFront pObjectList
   oxtIDERelayerControls pObjectList, "bring to front"
end oxtIDEBringToFront

on oxtIDEActionMoveBackward
   oxtIDEMoveBackward the selobj
end oxtIDEActionMoveBackward

on oxtIDEMoveBackward pObjectList
   oxtIDERelayerControls pObjectList, "move backward"
end oxtIDEMoveBackward

on oxtIDEActionMoveForward
   oxtIDEMoveForward the selobj
end oxtIDEActionMoveForward

on oxtIDEMoveForward pObjectList
   oxtIDERelayerControls pObjectList, "move forward"
end oxtIDEMoveForward

-- OXT-Beyond: true when the Object menu may flip or rotate the images
-- pImages (pAction is "Flip" or "Rotate"), after asking when any of them
-- is an animated GIF stored in its stack. The flip and rotate commands
-- edit an image's pixels, and the pixels of an animated GIF are those of
-- the frame it shows: the engine keeps that frame and drops the others
-- (MCImage::convert_to_mutable), and Undo gives back that one frame
-- (openxtalk.org p=25392). So the menu asks first, as
-- OpenXTalkPaul suggested (p=25417). A referenced image is not asked
-- about: flip draws it flipped from its file, and rotate refuses it. The
-- commands themselves, and oxtIDEFlipImages and oxtIDERotateImages, ask
-- nothing, as before.
private function framesLostAgreed pImages, pAction
   local tImage, tList, tDoing, tMessage, tSubstitutions
   if not oxtIDEEnsureControlsOfType(pImages, "image") then return true
   repeat for each line tImage in pImages
      if the filename of tImage is empty and the frameCount of tImage > 1 then
         put the name of tImage & ":" && the frameCount of tImage && "frames" & return after tList
      end if
   end repeat
   if tList is empty then return true
   delete the last char of tList
   if pAction is "Flip" then
      put "Flipping" into tDoing
   else
      put "Rotating" into tDoing
   end if
   put tDoing into tSubstitutions[1]
   put tList into tSubstitutions[2]
   put oxtIDELocalise("%1 an animated image keeps only the frame it is showing. Its other frames will be lost, and Undo can't bring them back." & return & return & "%2", tSubstitutions) into tMessage
   answer warning tMessage with oxtIDELocalise("Cancel") or oxtIDELocalise(pAction)
   return it is oxtIDELocalise(pAction)
end framesLostAgreed

on oxtIDEActionFlipImage pOrientation
   if not framesLostAgreed(the selobj, "Flip") then exit oxtIDEActionFlipImage
   oxtIDEFlipImages the selobj, pOrientation
end oxtIDEActionFlipImage

on oxtIDEActionFlipGraphic pOrientation
   oxtIDEFlipGraphics the selobj, pOrientation
end oxtIDEActionFlipGraphic

on oxtIDEFlipGraphics pGraphics, pOrientation
   # Make sure targets are all graphics
   if not oxtIDEEnsureControlsOfType(pGraphics, "graphic") then
      exit oxtIDEFlipGraphics
   end if
   
   repeat for each line tGraphic in pGraphics
      local tPoints, tNewPoints
      put the points of tGraphic into tPoints
      
      if pOrientation is "Horizontal" then
         ## 2014-08-20 EJB [[Bug 13191]]
         --flip graphic horizontally
         local tLeft, tRight
         put the left of tGraphic into tLeft
         put the right of tGraphic into tRight
         
         repeat for each line tPoint in tPoints
            -- added BN in case a line is empty
            if tPoint is empty then
               put cr after tNewPoints
               next repeat
            end if
            
            put tLeft + tRight - item 1 of tPoint, item 2 of tPoint & cr after tNewPoints
         end repeat
      else
         --flip graphic vertically
         local tTop, tBottom
         put the top of tGraphic into tTop
         put the bottom of tGraphic into tBottom
         repeat for each line tPoint in tPoints
            -- added BN in case a line is empty
            if tPoint is empty then
               put cr after tNewPoints
               next repeat
            end if
            
            put item 1 of tPoint, tTop + tBottom - item 2 of tPoint & cr after tNewPoints
         end repeat
      end if
      set the points of tGraphic to tNewPoints
   end repeat
end oxtIDEFlipGraphics

on oxtIDEFlipImages pImages, pOrientation
   # Make sure targets are all images
   if not oxtIDEEnsureControlsOfType(pImages, "image") then
      exit oxtIDEFlipImages
   end if
   
   lock screen
   repeat for each line tImage in pImages
      # Flip command can parse arbitrary image chunk expressions as of 6.7.8
      local tImageLongID
      put the long id of tImage into tImageLongID
      if pOrientation is "Horizontal" then
         flip tImageLongID horizontal
      else
         flip tImageLongID vertical
      end if
   end repeat
   unlock screen
end oxtIDEFlipImages

on oxtIDEActionRotateImageBy
   modal "revRotate"
   if the cRotateImage of stack "revRotate" is empty then exit oxtIDEActionRotateImageBy
   
   local tRotateImage
   put the cRotateImage of stack "revRotate" into tRotateImage
   
   oxtIDEActionRotateImage tRotateImage
end oxtIDEActionRotateImageBy

on oxtIDEActionRotateImage pAngle
   if not framesLostAgreed(the selobj, "Rotate") then exit oxtIDEActionRotateImage
   oxtIDERotateImages the selobj, pAngle
end oxtIDEActionRotateImage

private command rotateImageByLongID pLongID, pAngle
   # Force the image reference to begin with the explicit token 'image'
   local tStack
   put oxtIDEStackOfObject(pLongID) into tStack
   
   local tImageID
   put the id of pLongID into tImageID
   rotate image id tImageID of stack tStack by pAngle
end rotateImageByLongID

on oxtIDERotateImages pImages, pAngle
   # Make sure targets are all images
   if not oxtIDEEnsureControlsOfType(pImages, "image") then
      exit oxtIDERotateImages
   end if
   
   lock screen
   local tPreviousImageQualitySetting
   repeat for each line tImage in pImages
      local tImageLongID
      put the long id of tImage into tImageLongID
      put the resizeQuality of tImageLongID into tPreviousImageQualitySetting
      set the resizeQuality of tImageLongID to "best"
      # Arbitrary chunk expressions do not work with rotate command
      rotateImageByLongID tImageLongID, pAngle
      set the resizeQuality of tImageLongID to tPreviousImageQualitySetting
   end repeat
   oxtIDESetTool "pointer"
   unlock screen
end oxtIDERotateImages

on oxtIDEActionRotateGraphicBy
   modal "revRotate"
   if the cRotateGraphic of stack "revRotate" is empty then exit oxtIDEActionRotateGraphicBy
   
   local tRotateGraphic
   put the cRotateGraphic of stack "revRotate" into tRotateGraphic
   
   oxtIDEActionRotateGraphic tRotateGraphic
end oxtIDEActionRotateGraphicBy

on oxtIDEActionRotateGraphic pAngle
   oxtIDERotateGraphics the selobj, pAngle
end oxtIDEActionRotateGraphic

on oxtIDERotateGraphics pGraphics, pAngle
   # Make sure targets are all graphics
   if not oxtIDEEnsureControlsOfType(pGraphics, "graphic") then
      exit oxtIDERotateGraphics
   end if
   
   lock screen
   repeat for each line tLine in pGraphics
      oxtRotatePoly tLine, pAngle
   end repeat
   oxtIDESetTool "pointer"
   unlock screen
end oxtIDERotateGraphics

function oxtIDEEnsureControlsOfType pControls, pType
   repeat for each line tControl in pControls
      if word 1 of tControl is not pType then
         return false
      end if
   end repeat
   return true
end oxtIDEEnsureControlsOfType

on oxtIDESetModeOfStack pStack, pMode
   switch pMode
      case "modeless"
         modeless pStack
         break
      case "palette"
         palette pStack
         break
      case "toplevel"
         toplevel pStack
         break
      case "modal"
         modal pStack
         break
   end switch
end oxtIDESetModeOfStack

////////////////////////////////////////////////////////////////////////////////

# Parameters
#   pModeNumber : the value of the "mode" property of an open stack
# Returns
#   What style that mode corresponds to.
private function stackModeName pModeNumber
   switch pModeNumber
      case 1
      case 2
         return "toplevel"
         break
      case 3
         return "modeless"
         break
      case 4
         return "palette"
         break
      case 5
         return "modal"
         break
   end switch
end stackModeName

-- Suspend Development Tools
--   Removes all IDE related backscripts and stacks so that an application can
--   run as if almost built as a standalone.
--   This affects:
--     - the frontscripts
--     - the backscripts
--     - the openstacks
--     - the current tool
--     - the windowBoundingRect
--     - the script debug mode
--
--  Note at present, holding down shift will cause *all* back and front
--  scripts to be removed including library scripts such as Table, PrintBack etc.
--
command oxtIDESuspendDevelopmentTools
   global gREVRestore
   
   -- Store the old setting of scriptdebugmode and disable it
   put oxtIDEGetPreference("cREVScriptDebugMode") into gREVRestore["scriptdebugmode"]
   
   oxtIDESetPreference "cREVScriptDebugMode",false
   
   # OK-2008-05-23 : Suspend any script editors.
   send "oxtSESuspendEditors" to oxtScriptEditorMain()
   
   -- Remove front and back scripts that pertain to the IDE
   -- If the shift-key is down, we remove *all* 'rev' front and back scripts, including
   -- the library scripts.
   local tScriptsList, tRemoveFrontList, tRemoveBackList, tLine
   select empty
   if the shiftKey is down then
      put the frontScripts into tScriptsList
      repeat for each line tLine in tScriptsList
         if oxtIDEObjectIsOnIDEStack(tLine) then
            put tLine & cr after tRemoveFrontList
            remove script of tLine from front
         end if
      end repeat
      put the backScripts into tScriptsList
      repeat for each line tLine in tScriptsList
         if oxtIDEObjectIsOnIDEStack(tLine) then
            put tLine & cr after tRemoveBackList
            remove script of tLine from back
         end if
      end repeat
   else
      put the frontScripts into tScriptsList
      repeat for each line tLine in tScriptsList
         if the short name of tLine is among the items of "revFrontScriptLibrary,revDebuggerLibrary,revShortCutsLibrary" then
            put tLine & cr after tRemoveFrontList
            remove script of tLine from front
         end if
      end repeat
      put the backScripts into tScriptsList
      repeat for each line tLine in tScriptsList
         if the short name of tLine is "revBackScriptLibrary,revShortCutsLibrary" then
            put tLine & cr after tRemoveBackList
            remove script of tLine from back
         end if
      end repeat
   end if
   delete last char of tRemoveBackList
   delete last char of tRemoveFrontList
   
   -- Close all Revolution IDE stacks
   local tList, tMode, tClosedStacksList
   put the openStacks into tList
   lock messages
   repeat for each line tStack in tList
      if oxtIDEStackNameIsIDEStack(tStack) then
         # OK-2008-05-23 : Compare the stack's mode to its style. If they are equal then we don't need to store the mode, as opening the 
         # stack will result in the default mode being that which matches its style.
         local tModeName
         put stackModeName(the mode of stack tStack) into tModeName
         if tModeName is the style of stack tStack then
            put empty into tMode
         else
            put tModeName into tMode
         end if
         close stack tStack
         put tStack,tMode & return after tClosedStacksList
      end if
   end repeat
   delete last char of tClosedStacksList
   
   -- Switch to browser tool
   put the tool into gREVRestore["tool"]
   choose browse tool
   
   put tRemoveBackList into gREVRestore["backscripts"]
   put tRemoveFrontList into gREVRestore["frontScripts"]
   put tClosedStacksList into gREVRestore["stacks"]
   
   -- Reset the windowBoundingRect
   local tWindowRect
   put oxtIDEStackScreenRect(the short name of the topStack, true) into tWindowRect
   set the windowBoundingRect to tWindowRect
   
   -- Show the restore dialog
   lock recent
   palette "revRestore"
   unlock recent
   
   -- Setup the default menubar to one specific to this mode
   set the defaultMenuBar to the long id of group "Restore Development Tools" of stack "revRestore"
   
   unlock messages
end oxtIDESuspendDevelopmentTools

-- Restore Development Tools
--
-- Reverts the IDE to the state it was before 'Suspend Development Tools' was called.
--
command oxtIDERestoreDevelopmentTools
   global gREVRestore, gREVDontLoadMenus, gREVDontError
   lock messages
   repeat for each line l in gREVRestore["backscripts"]
      insert script of l into back
   end repeat
   repeat for each line l in gREVRestore["frontScripts"]
      insert script of l into front
   end repeat
   put true into gREVDontLoadMenus
   put true into gREVDontError
   
   local tMode, tStackName
   repeat for each line tStack in gREVRestore["stacks"]
      put item 2 of tStack into tMode
      put item 1 of tStack into tStackName
      
      --      put item tMode of "toplevel,toplevel,modeless,palette,modal" into tMode
      --    do "go stack" && quote & (item 1 of l) & quote && "as" && tMode
      
      # OK-2008-08-25 : Bug 7022 - If plugins throw errors when opened, this wil fail, so we catch
      # the errors with a try here, and disregard them.
      try
         
         # OK-2008-05-23 : If tMode is empty, it means that the stack's mode matched its style at the time of closing
         # and this means that no mode change is required.
         lock messages
         switch tMode
            case "toplevel"
               go stack tStackName as toplevel
               break
            case "modeless"
               go stack tStackName as modeless
               break
            case "palette"
               go stack tStackName as palette
               break
            case "modal"
               go stack tStackName as modal
               break
            default
               go stack tStackName
         end switch
         
      end try
   end repeat
   close stack "revRestore"
   set the defaultMenuBar to the long id of group "revMenuBar" of stack oxtIDEPaletteToStackName("menubar")
   set the width of stack "revMenuBar" to the width of stack "revMenuBar" + 1 -- bug 1806
   set the width of stack "revMenuBar" to the width of stack "revMenuBar" - 1
   ideSetWindowBoundingRect
   choose gREVRestore["tool"]
   
   -- Restore the script debug mode
   oxtIDESetPreference "cREVScriptDebugMode", gREVRestore["scriptdebugmode"]
   
   # OK-2008-05-23 : Restore any script editors.
   send "oxtSERestoreEditors" to oxtScriptEditorMain()
   
   unlock messages
end oxtIDERestoreDevelopmentTools

command oxtIDECheckForUpdates
   -- OXT-Beyond: LiveCode ran its own installer here (.setup.exe install
   -- -foregroundupdate), which OXT-Beyond does not ship. Check this project's
   -- GitHub Releases instead; the oxtBeyondUpdater library only reports new
   -- releases and links to them, it does not download or install anything.
   dispatch "oxtBeyondCheckForUpdates" to stack "oxtBeyondUpdater" with true
end oxtIDECheckForUpdates

# OK-2009-10-07 : Noticed that View -> Go Prev wasn't working, decided to rewrite code
# as it depended on the state that the menubar was saved in, and was duplicated.
local sMoveBuffers
constant kMoveBufferSize = 20

# OK-2009-10-07 : This command does "go pMoveSpecifier" with a buffering effect to prevent it
# getting carried out more frequently than every kMoveBufferSize milliseconds
on oxtIDEGoCard pMoveSpecifier
   if the milliseconds - sMoveBuffers[pMoveSpecifier] < kMoveBufferSize then
      exit oxtIDEGoCard
   end if
   
   set the defaultStack to the topStack
   local tCommand
   put "go " & pMoveSpecifier into tCommand
   do tCommand
   put the milliseconds into sMoveBuffers[pMoveSpecifier]
end oxtIDEGoCard

function oxtIDEScriptEditorPrefix
   return "revNewScriptEditor "
end oxtIDEScriptEditorPrefix

/*
User stacks, script editors, the dictionary and resource center are considered windows 
from the point of view of the menubar
*/
function oxtIDEStackIsWindow pStackName
   if oxtIDEStackIsIDEWindow(pStackName) then
      return true
   end if
   
   return not oxtIDEStackNameIsIDEStack(pStackName)
end oxtIDEStackIsWindow

local sWindowList
on oxtIDEUpdateWindowList
   local tOpenstacks
   put the openStacks into tOpenstacks
   
   local tStacks, tName
   repeat for each line tStackName in tOpenstacks
      if oxtIDEStackIsWindow(tStackName) then
         put the name of stack tStackName into tName
         if tStacks is empty then 
            put tName into tStacks
         else
            put return & tName after tStacks
         end if
      end if
   end repeat
   
   if tStacks is not empty then
      local tTopMostStack
      put line 1 of tStacks into tTopMostStack
      
      local tOtherstacks
      put line 2 to -1 of tStacks into tOtherstacks
      sort tOtherstacks
      
      put tTopMostStack & return & tOtherstacks into tStacks
   end if
   
   if tStacks is not sWindowList then
      put tStacks into sWindowList
      if there is a stack "revmenubar" then 
         local tTrimStackNames 
         put tStacks into tTrimStackNames
         replace ("stack " & quote) with "" in tTrimStackNames
         replace quote with "" in tTrimStackNames
         set the cWindowList of stack "revmenubar" to tTrimStackNames -- keep track of wds with custom prop (tperry 15-11-24)
      end if
   end if
end oxtIDEUpdateWindowList

# Returns the list of the open stack names which should be included in a window menu. 
function oxtIDEWindowList
   return sWindowList
end oxtIDEWindowList

/*
Sends the current top window to the back
*/
on oxtIDESendCurrentWindowToBack
   lock messages
   
   local tWindowsList
   put the windows into tWindowsList
   
   local tWindows, tWindows2
   repeat for each line l in tWindowsList
      if the mode of stack l is among the items of "1,2" then
         put l & return after tWindows
      else if the mode of stack l is "3" then
         put l & return after tWindows2
      end if
   end repeat
   if char -1 of tWindows2 is return then delete char -1 of tWindows2
   if char -1 of tWindows is return then delete char -1 of tWindows
   
   local tCurrentStackName
   put char 3 to -1 of line (lineOffset("!c",the text of menu "Window")) of the text of menu "Window" into tCurrentStackName
   delete line lineOffset(tCurrentStackName,tWindows) of tWindows
   
   if the num of lines in tWindows2 is not 0 
   then put tWindows2 & return & tWindows into tWindows
   
   repeat for each line l in tWindows
      -- delete char 1 to 2 of l
      if the mode of stack l is 1 or the mode of stack l is 2 then toplevel l
      else if the mode of stack l is 3 then modeless l
      show stack l
   end repeat
   unlock messages
end oxtIDESendCurrentWindowToBack

/*
Brings the specified window to the front
*/
on oxtIDESendWindowToFront pStackID
   go pStackID
   show pStackID
end oxtIDESendWindowToFront

/*
Returns an array describing the recently opened stacks.

Returns: A numerically keyed array of recent stack labels and filename

Example:
local tRecentStacks, tRecentList
put revIDERecentFiles() into tRecentStacks
local tStackInfo
repeat with x = 1 to the number of elements in tRecentStacks
   put tRecentStacks[x] into tStackInfo
   put tStackInfo["label"] & "|" tStackInfo["filename"] & return after tRecentList
end repeat
delete the last char of tRecentList
put tRecentList
# stack title|file path
# stack title|file path
# stack title|file path
# ...

Tags: ide
*/
function oxtIDERecentStacks
   # Get recent paths from preferences
   local tRecentPaths
   put oxtIDEGetPreference("cRecentStackPaths") into tRecentPaths
   
   # If users have preference to sort recent list alphabetic, sort.
   if oxtIDEGetPreference("cRecentSort") is "alphabetically" then
      set the itemdel to "/"
      sort lines of tRecentPaths by last item of each 
   end if
   
   # ensure preferences take effect immediately
   __trimRecentStacks tRecentPaths
   
   # Split list into array
   local tRecentPathData
   put tRecentPaths into tRecentPathData
   split tRecentPathData by return
   
   # Generate labels for the stacks. The label is the filename without the file extension
   # If two stacks have the same filename, the minimum path is added to the label to
   # distinguish the entries
   repeat with x = 1 to the number of elements in tRecentPathData
      put tRecentPathData[x] into tRecentPathData[x]["filename"]
      put oxtIDEFilepathUniqueLabel(tRecentPaths,tRecentPathData[x]["filename"]) into tRecentPathData[x]["label"] 
      
   end repeat
   
   return tRecentPathData
end oxtIDERecentStacks

/*
Adds an entry to the recent file paths
*/
on oxtIDEAddRecentStack pFilePath
   # Validate parameters
   if there is not a file pFilePath then exit oxtIDEAddRecentStack
   
   # Get recent paths preferences 
   local tRecentPaths
   put oxtIDEGetPreference("cRecentStackPaths") into tRecentPaths
   
   if tRecentPaths is empty then 
      put pFilePath into tRecentPaths
   else
      put pFilePath & return & tRecentPaths into tRecentPaths
      put oxtIDECleanRecentStackList(tRecentPaths) into tRecentPaths
   end if
   
   __trimRecentStacks tRecentPaths
   
   #Set the preference
   oxtIDESetPreference "cRecentStackPaths", tRecentPaths
   
   # Notify registered stack of the change by sending an ideRecentStacksChanged message
   -- BB needs to be implemented? Question. The general message sending in the IDE does not have "lock ide messages" option
   -- So calling oxtIDEAddRecentStack is quick succession.. lets say in an "openAllStacks" handler is going to cause this message 
   -- fire multiple times in quick succession. lock ide messages could prevent the sending of messages and stack/replace them 
   -- and flush the queue on unlock ide messages.. resulting in just one version of the message being sent. 
   ideMessageSend "ideRecentFilesChanged"
end oxtIDEAddRecentStack

/*
Trims the recent files to the user's preferred number
*/
private command __trimRecentStacks @xStackFiles
   local tNumRecent
   put oxtIDEGetPreference("cNumRecent") into tNumRecent
   
   if tNumRecent is not an integer then
      oxtIDESetPreference "cNumRecent",15
      put 15 into tNumRecent
   end if
   
   delete line tNumRecent+1 to -1 of xStackFiles
end __trimRecentStacks

/*
Given a list of filenames and a filename from the list, a unique minimal lable is returned. For example:

/Desktop/test1/ben.livecode
/Desktop/test2/ben.livecode
/Desktop/test3/myProject.livecode

Calling this function for each of these inputs in turn would return

test1/ben.livecode
test2/ben.livecode
myProject.livecode
*/
private function oxtIDEFilepathUniqueLabel pFilepaths, pFilepath
   set the itemdel to "/"
   local tItemIsUnique, tLabel
   
   # Repeat backward through the items of the filepath we're generating the label for
   repeat with x = 1 to the number of items of pFilepath
      put true into tItemIsUnique
      
      # Repeat through the list of filepaths looking for items that match
      repeat for each line tPathInList in pFilepaths
         # Ignore the exact filename in the list
         if tPathInList is pFilepath then next repeat
         if the number of items of tPathInList < x then next repeat
         
         if item -x of tPathInList is item -x of pFilepath then
            put false into tItemIsUnique
         end if
      end repeat
      
      # If unique, add to the label and exit seach
      if tLabel is empty then
         put item -x of pFilepath into tLabel
      else
         put item -x of pFilepath & slash before tLabel
      end if
      
      if tItemIsUnique is true then
         exit repeat
      end if
   end repeat
   
   return tLabel
end oxtIDEFilepathUniqueLabel

/*
Cleans the list of recent file paths. Removes broken links (Stacks that have been subsequently removed), 
removed duplicates and resolves the label when two stack have the same name but stored in different paths.
*/
function oxtIDECleanRecentStackList pRecentStackList
   local tCleanList
   
   repeat for each line tRecentStack in pRecentStackList
      # Ignore broken links
      if there is not a file tRecentStack then next repeat
      # Ignore duplicates
      if tRecentStack is among the lines of tCleanList then next repeat
      
      # Add to clean list
      if tCleanList is empty then
         put tRecentStack into tCleanList
      else
         put return & tRecentStack after tCleanList
      end if
   end repeat
   
   return tCleanList
end oxtIDECleanRecentStackList

// Keep track of the current transient text field
local sTransientTextField

/*
Adds a text field (usually to the property inspector) at a specified rect pRect, which, when its text is changed, dispatches 
a callback pCallback to the specified target and deletes the text field. pCallbackParams is sent to the callback target as a parameter
*/
on oxtIDECreateTransientTextField pRect, pCallback, pCallbackParams, pCurrentText
   if sTransientTextField is not empty then
      oxtIDERemoveTransientTextField
   end if
   
   lock screen
   lock messages
   local tLongID
   create field
   put the long id of it into tLongID
   put tLongID into sTransientTextField["id"]
   put pCallbackParams into sTransientTextField["callback_params"]
   put pCallback into sTransientTextField["callback"]
   set the rect of tLongID to pRect
   
   -- Preserve the requested left and vertical centering of the field
   local tLoc, tLeft
   put the loc of tLongID into tLoc
   put the left of tLongID into tLeft
   
   local tScript
   put "on closeField;oxtIDETransientTextChanged;end closeField" into tScript
   put ";on returnInField; oxtIDETransientTextChanged;end returnInField" after tScript
   put ";on exitField;oxtIDETransientTextChanged;end exitField" after tScript
   set the script of tLongID to tScript
   set the text of tLongID to pCurrentText
   
   -- Ensure the text fits
   if the formattedWidth of tLongID > the width of tLongID then
      set the width of tLongID to the formattedWidth of tLongID
   end if
   set the height of tLongID to the formattedHeight of tLongID
   set the loc of tLongID to tLoc
   set the left of tLongID to tLeft
   
   local tTargetLongID
   put the long id of the target into tTargetLongID
   put tTargetLongID into sTransientTextField["callback_target"]
   get the textAlign of tTargetLongID 
   if it is not empty then
      set the textAlign of tLongID to it
   end if
   focus on tLongID
   select char 1 to -1 of tLongID
   unlock messages
   unlock screen
end oxtIDECreateTransientTextField

/*
Deletes the transient text field
*/
on oxtIDERemoveTransientTextField pTarget
   lock screen
   lock messages
   if pTarget is empty then
      exit oxtIDERemoveTransientTextField
   end if
   delete pTarget
   unlock messages
   unlock screen
end oxtIDERemoveTransientTextField

/*
Sends the callback with params as specified by prior call to revIDEAddTransientTextField
Called by transient text fields on closeField, returnInField or exitField
*/
on oxtIDETransientTextChanged
   lock screen
   lock messages
   if sTransientTextField is empty then
      exit oxtIDETransientTextChanged
   end if
   local tCallbackInfo, tValue, tField
   put sTransientTextField["id"] into tField
   put the text of tField into tValue
   put sTransientTextField into tCallbackInfo
   put empty into sTransientTextField
   unlock messages
   send "oxtIDERemoveTransientTextField tField" to me in 0 millisecs
   dispatch tCallbackInfo["callback"] to tCallbackInfo["callback_target"] with tValue, tCallbackInfo["callback_params"]
   unlock screen
end oxtIDETransientTextChanged

/*
Simply delete the transient text field without sending the text changed callback.
*/
on oxtIDEDismissTransient
   lock screen
   lock messages
   if sTransientTextField is empty then
      exit oxtIDEDismissTransient
   end if
   local tCallbackInfo, tValue, tField
   put sTransientTextField["id"] into tField
   put empty into sTransientTextField
   unlock messages
   send "oxtIDERemoveTransientTextField tField" to me in 0 millisecs
   unlock screen
end oxtIDEDismissTransient

function oxtIDEFolderListing pFolder, pListFiles
   if there is not a folder pFolder then
      return empty
   end if
   
   oxtIDEPushDefaultFolder pFolder
   
   local tList
   if pListFiles then
      put the files into tList
   else
      put the folders into tList
   end if
   
   filter tList without ".*"
   oxtIDEPopDefaultFolder
   return tList
end oxtIDEFolderListing

#############
# Tutorial support
#############

local sTutorialInfo
on oxtIDETutorialInfoSet pCourse, pTutorial, pLesson, pLocation
   put pLesson into sTutorialInfo["lesson"]
   put pTutorial into sTutorialInfo["tutorial"]
   put pCourse into sTutorialInfo["course"]
   if pLocation is empty then
      put oxtIDESpecialFolderPath("tutorial") into pLocation
   end if
   put pLocation into sTutorialInfo["location"]
end oxtIDETutorialInfoSet

on oxtIDETutorialInfoSetEmpty
   put empty into sTutorialInfo
end oxtIDETutorialInfoSetEmpty

private function __tutorialLocations
   return (oxtIDESpecialFolderPath("tutorial") & return & \
         oxtIDESpecialFolderPath("user tutorial"))
end __tutorialLocations

private function __findTutorialLocation pCourse, pTutorial, pLesson
   local tLocation 
   repeat for each line tLocation in __tutorialLocations()
      local tLessonPath
      put oxtIDETutorialLessonPath(pCourse, pTutorial, pLesson, tLocation) into tLessonPath
      if there is a file tLessonPath then
         return tLocation
      end if
   end repeat
   
   return __revIDEError("tutorial not found" && pCourse && "-" && pTutorial && "-" && pLesson) for error
end __findTutorialLocation

on oxtIDEStartTutorial pCourse, pTutorial, pLesson
   local tLocation
   put __findTutorialLocation(pCourse, pTutorial, pLesson) into tLocation
   if tLocation is empty then
      exit oxtIDEStartTutorial
   end if
   
   oxtIDETutorialInfoSet pCourse, pTutorial, pLesson, tLocation
   dispatch "revTutorialStart" to stack "revTutorial"
   oxtIDETutorialProgressChanged
end oxtIDEStartTutorial

on oxtIDEStopTutorial   
   dispatch "revTutorialStop" to stack "revTutorial"
   oxtIDETutorialProgressChanged
   close stack "revTutorial"
end oxtIDEStopTutorial

function oxtIDETutorialInProgress
   exit oxtIDETutorialInProgress -- not using
   return sTutorialInfo
end oxtIDETutorialInProgress

function oxtIDETutorialResourcePath pTutorialInfo
   local tTutorialPath
   put oxtIDETutorialPath(pTutorialInfo["course"], pTutorialInfo["tutorial"], \
         pTutorialInfo["location"]) & "/resources" into tTutorialPath
   if there is a folder tTutorialPath then
      return tTutorialPath
   end if
   return __revIDEError("Tutorial resource path not found") 
end oxtIDETutorialResourcePath

function oxtIDETutorialInternalResource pRelativePath
   -- first check to see if there is a platform-specific version
   local tPlatformFolder
   switch the platform
      case "win32"
         put "windows" into tPlatformFolder
         break
      case "macos"
         put "mac" into tPlatformFolder
         break
      case "linux"
         put "linux" into tPlatformFolder
         break
      default
         break
   end switch
   
   local tInternalResourceBase
   put oxtIDETutorialPath(sTutorialInfo["course"], sTutorialInfo["tutorial"], \ 
         sTutorialInfo["location"]) & "/_resources/" into tInternalResourceBase
   
   local tCandidateFile
   if tPlatformFolder is not empty then
      put tInternalResourceBase & slash & tPlatformFolder & slash & pRelativePath into tCandidateFile
      if there is a file tCandidateFile then
         return tCandidateFile
      end if
   end if
   
   put tInternalResourceBase & slash & pRelativePath into tCandidateFile
   if there is a file tCandidateFile then
      return tCandidateFile
   end if
   
   return empty
end oxtIDETutorialInternalResource

function oxtIDETutorialUserStackPath pStackTag
   return (oxtIDESpecialFolderPath("user tutorial") & slash & "Tutorial Data" & slash & sTutorialInfo["course"] & slash & sTutorialInfo["tutorial"] & slash & sTutorialInfo["lesson"] & "-" & pStackTag &".livecode")
end oxtIDETutorialUserStackPath

on oxtIDETutorialSave pTaggedObjects, pStepName
   if sTutorialInfo is empty then
      return __revIDEError("No tutorial in progress")
   end if
   
   lock messages
   # Store all the tags for tagged objects as custom properties
   repeat for each element tTagged in pTaggedObjects
      repeat for each key tTag in tTagged
         if exists(tTagged[tTag]) then
            set the cTutorialTag of tTagged[tTag] to tTag
         end if
      end repeat
   end repeat
   
   # Ensure there is a suitable folder to save the stacks
   if pTaggedObjects["stack"] is not empty then
      set the itemdelimiter to slash
      local tUserTutorialFolder
      put item 1 to -2 of oxtIDETutorialUserStackPath() into tUserTutorialFolder
      oxtIDEEnsurePath tUserTutorialFolder
   end if
   
   # Save a copy of the current tagged stacks to the user data folder
   local tOldFilename, tFilename, tMainstack, tStackTags
   repeat for each key tStackTag in pTaggedObjects["stack"]
      put pTaggedObjects["stack"][tStackTag] into tMainstack
      put the filename of tMainstack into tOldFilename
      put oxtIDETutorialUserStackPath(tStackTag) into tFilename
      save stack tMainstack as tFilename with newest format
      set the filename of tMainstack to tOldFilename
      
      if tStackTags is empty then
         put tStackTag into tStackTags
      else
         put return & tStackTag after tStackTags
      end if
   end repeat
   unlock messages
   
   # Update the stored course data
   local tCourseDataA
   put oxtIDETutorialSavedCourseProgress(sTutorialInfo["course"]) into tCourseDataA
   
   local tLessonDataA
   put tCourseDataA[sTutorialInfo["tutorial"]][sTutorialInfo["lesson"]] into tLessonDataA
   
   put oxtIDETutorialDonePercentage() into tLessonDataA["progress"]
   put pStepName into tLessonDataA["step"]
   put tStackTags into tLessonDataA["stacks"]
   
   put tLessonDataA into tCourseDataA[sTutorialInfo["tutorial"]][sTutorialInfo["lesson"]]
   
   oxtIDETutorialSaveCourseProgress sTutorialInfo["course"], tCourseDataA
end oxtIDETutorialSave

private function __fetchAndRemoveTags pStack
   local tTags
   put the name of pStack into tTags["stack"][the cTutorialTag of pStack]
   
   local tCardLongID
   repeat for each line tLine in the cardIDs of pStack
      put the long id of card id tLine of pStack into tCardLongID
      get the cTutorialTag of tCardLongID
      if it is not empty then
         put tCardLongID into tTags["card"][it]
      end if
      union tTags with __fetchAndRemoveControlTags(tCardLongID)
   end repeat
   return tTags
end __fetchAndRemoveTags

private function __fetchAndRemoveControlTags pCard
   local tControlLongID, tTags
   repeat for each line tLine in the controlIDs of pCard
      put the long id of control id tLine of pCard into tControlLongID
      get the cTutorialTag of tControlLongID
      if it is not empty then
         put tControlLongID into tTags[word 1 of tControlLongID][it]
      end if
   end repeat
   return tTags
end __fetchAndRemoveControlTags

command oxtIDETutorialUpdateAndRemoveTags pStackName, @xTags
      union xTags with __fetchAndRemoveTags(pStackName)
end oxtIDETutorialUpdateAndRemoveTags

on oxtIDETutorialLoad pCourse, pTutorial, pLesson
   local tLocation
   put __findTutorialLocation(pCourse, pTutorial, pLesson) into tLocation
   
   if tLocation is empty then
      exit oxtIDETutorialLoad
   end if

   oxtIDETutorialInfoSet pCourse, pTutorial, pLesson, tLocation
   
   local tCourseProgressA, tLessonDataA
   put oxtIDETutorialSavedCourseProgress(pCourse) into tCourseProgressA
   put tCourseProgressA[pTutorial][pLesson] into tLessonDataA
   
   # Get all the tagged mainstacks and all object tags
   local tStackList, tTags, tStackName
   repeat for each line tStackTag in tLessonDataA["stacks"]
      put the name of stack oxtIDETutorialUserStackPath(tStackTag) into tStackName
      go invisible stack oxtIDETutorialUserStackPath(tStackTag)
      set the filename of stack tStackName to empty
      if tStackList is empty then
         put tStackName into tStackList
      else
         put return & tStackName after tStackList
      end if
      
      oxtIDETutorialUpdateAndRemoveTags tStackName, tTags
   end repeat
   
   dispatch "revTutorialResume" to stack "revTutorial" with tStackList, tTags, tLessonDataA["step"]
end oxtIDETutorialLoad

/* 
Returns the preference name corresponding to the given course
*/
function oxtIDETutorialCoursePreferenceName pName
   replace " " with "_" in pName
   return "c" & pName & "Info"
end oxtIDETutorialCoursePreferenceName

/*
Returns the course progress data stored in the preferences for the given course
*/
function oxtIDETutorialSavedCourseProgress pName
   return oxtIDEGetPreference(oxtIDETutorialCoursePreferenceName(pName))
end oxtIDETutorialSavedCourseProgress

/*
Stores the course progress data for the given course in the preferences
*/
on oxtIDETutorialSaveCourseProgress pCourse, pData
   oxtIDESetPreference oxtIDETutorialCoursePreferenceName(pCourse), pData
end oxtIDETutorialSaveCourseProgress

/*
Returns the percentage of the currently open tutorial lesson that is finished
*/
function oxtIDETutorialDonePercentage
   if sTutorialInfo is empty then
      return 0
   end if
   
   dispatch function "revTutorialDonePercentage" to stack "revTutorial"
   return the result
end oxtIDETutorialDonePercentage

/*
Lists the courses in the IDE tutorial folder
*/
function oxtIDETutorialListCourses
   return oxtIDEFolderListing(oxtIDESpecialFolderPath("tutorial") & "/courses", false)
end oxtIDETutorialListCourses

/*
Returns the path to the folder containing the given course
*/
function oxtIDETutorialCoursePath pCourse, pLocation
   return pLocation & "/courses/" & pCourse
end oxtIDETutorialCoursePath

/*
Returns the description of the given course
*/
function oxtIDETutorialCourseDescription pCourse, pLocation
   return oxtIDEUTF8FileContents(oxtIDETutorialCoursePath(pCourse, pLocation) \ 
         & slash & "description.txt")
end oxtIDETutorialCourseDescription

/*
Lists the tutorials in the folder for the given course
*/
function oxtIDETutorialListTutorials pCourse
   return oxtIDEFolderListing(oxtIDETutorialCoursePath(pCourse, \ 
         oxtIDESpecialFolderPath("tutorial")) & slash & "tutorials", false)
end oxtIDETutorialListTutorials

/*
Returns the path to the folder containing the given tutorial
*/
function oxtIDETutorialPath pCourse, pTutorial, pLocation
   return oxtIDETutorialCoursePath(pCourse, pLocation) & "/tutorials/" & pTutorial
end oxtIDETutorialPath

/*
Returns the description of the given tutorial
*/
function oxtIDETutorialDescription pCourse, pTutorial, pLocation
   return oxtIDEUTF8FileContents(oxtIDETutorialPath(pCourse, pTutorial, pLocation) \ 
         & slash & "description.txt")
end oxtIDETutorialDescription

/*
Lists the lessons in the folder for the given tutorial of the given course
*/
function oxtIDETutorialListLessons pCourse, pTutorial, pLocation
   local tFiles
   put oxtIDEFolderListing(oxtIDETutorialPath(pCourse, pTutorial, pLocation) \ 
         & slash & "lessons", true) into tFiles
   replace ".txt" with empty in tFiles
   return tFiles
end oxtIDETutorialListLessons

/*
Returns the path to the specified lesson
*/
function oxtIDETutorialLessonPath pCourse, pTutorial, pLesson, pLocation
   return oxtIDETutorialPath(pCourse, pTutorial, pLocation) \ 
         & slash &"lessons" & slash & pLesson & ".txt"
end oxtIDETutorialLessonPath

/*
Returns the content of the specified lesson
*/
function oxtIDETutorialLessonContent pCourse, pTutorial, pLesson, pLocation
   return oxtIDEUTF8FileContents(oxtIDETutorialLessonPath(pCourse, pTutorial, pLesson, pLocation))
end oxtIDETutorialLessonContent

/*
Lists the courses that are always present in the order they should display
*/
function oxtIDETutorialFixedCourses
   return "Welcome,Getting Started,General Tutorials"
end oxtIDETutorialFixedCourses

/*
Returns a structured array representing the info of all of the currently available courses
*/
function oxtIDETutorialCourseInfo
   local tCourseList
   put oxtIDETutorialListCourses() into tCourseList
   
   local tFixedCourses
   put oxtIDETutorialFixedCourses() into tFixedCourses
   repeat for each item tItem in tFixedCourses
      delete line lineoffset(tItem, tCourseList) of tCourseList
   end repeat
   
   replace comma with return in tFixedCourses
   if tCourseList is empty then
      put tFixedCourses into tCourseList
   else
      put tFixedCourses & return before tCourseList
   end if
   
   local tCourseDataA, tCount, tCourseProgress, tPercentage
   repeat for each line tCourse in tCourseList
      add 1 to tCount
      put oxtIDETutorialInfo(tCourse) into tCourseDataA[tCount]["tutorials"]
      put tCourse into tCourseDataA[tCount]["name"]
      put oxtIDETutorialCourseDescription(tCourse) into tCourseDataA[tCount]["description"]
      put 0 into tPercentage
      repeat for each element tTutorial in tCourseDataA[tCount]["tutorials"]
         add tTutorial["progress"] to tPercentage
      end repeat
      divide tPercentage by the number of elements in tCourseDataA[tCount]["tutorials"]
      put tPercentage into tCourseDataA[tCount]["progress"]
   end repeat
   
   return tCourseDataA
end oxtIDETutorialCourseInfo

/*
Returns a structured array representing the info of all of the currently available tutorials in the given course
*/
function oxtIDETutorialInfo pCourse
   local tTutorialList
   put oxtIDETutorialListTutorials(pCourse) into tTutorialList
   
   sort tTutorialList ascending numeric
   
   local tTutorialDataA, tCount, tPercentage
   repeat for each line tTutorial in tTutorialList
      add 1 to tCount
      put oxtIDETutorialLessonInfo(pCourse, tTutorial) into tTutorialDataA[tCount]["lessons"]
      put tTutorial into tTutorialDataA[tCount]["name"]
      put oxtIDETutorialDescription(pCourse, tTutorial) into tTutorialDataA[tCount]["description"]
      put 0 into tPercentage
      
      if tTutorialDataA[tCount]["lessons"] is not empty then
         repeat for each element tLesson in tTutorialDataA[tCount]["lessons"]
            add tLesson["progress"] to tPercentage
         end repeat
         divide tPercentage by the number of elements in tTutorialDataA[tCount]["lessons"]
      end if
      put tPercentage into tTutorialDataA[tCount]["progress"]
   end repeat
   
   return tTutorialDataA
end oxtIDETutorialInfo

/*
Returns a structured array representing the info of all of the currently available lessons in the given tutorial of the given course
*/
function oxtIDETutorialLessonInfo pCourse, pTutorial
   local tLessonList
   put oxtIDETutorialListLessons(pCourse, pTutorial) into tLessonList
   
   local tProgressInfoA
   put oxtIDETutorialSavedCourseProgress(pCourse) into tProgressInfoA
   
   local tLessonDataA, tCount
   repeat for each line tLesson in tLessonList
      add 1 to tCount     
      put tProgressInfoA[pTutorial][tLesson]["progress"] + 0 into tLessonDataA[tCount]["progress"]      
      put tLesson into tLessonDataA[tCount]["name"]
   end repeat
   
   return tLessonDataA
end oxtIDETutorialLessonInfo

/*
Called when the tutorial starts a new step
*/
on oxtIDETutorialProgressChanged
   # Save the current progress
   if sTutorialInfo is not empty then
       dispatch "revTutorialSaveProgress" to stack "revTutorial"
   end if
   
   # Notify any subscribed objects
   ideMessageSend "ideTutorialProgressChanged"
end oxtIDETutorialProgressChanged

on oxtIDETutorialSkipToNextSkipPoint
   dispatch "revTutorialSkip" to stack "revTutorial"
end oxtIDETutorialSkipToNextSkipPoint

##################################################
#
#          IDE DOCS FUNCTIONS
#
##################################################

-- I made this conditional 24-7-24 because there's no point loading all
-- this if you aren't generating the dictionary using the old method.
-- commenting ends at line 11481 something (tperry)

-- OXT-Beyond: the handlers below make LiveCode's Dictionary (the browser
-- one) and do nothing while Preferences > Dictionary chooses the text
-- dictionary, so a start-up spends no time on them (bar the extensions'
-- docs, which go into the docs database all the same:
-- oxtIDEUpdateExtensionDocsDatabase). The browser
-- Dictionary still opens with that choice (Help > Dictionary with Shift,
-- the Script Editor's and the inspector's links to an entry), and it was
-- blank: its page and data had never been made. oxtIDEEnsureBrowserDictionary,
-- which the Dictionary palette calls, turns them on for the rest of the
-- session and makes what is missing.
local sBrowserDictionaryWanted

private function __browserDictionaryOff
   return the cDictionaryDisplayMethod of stack "revPreferences" is true \
         and sBrowserDictionaryWanted is not true
end __browserDictionaryOff

command oxtIDEEnsureBrowserDictionary pWhich
   local tCache
   put oxtIDESpecialFolderPath("documentation cache") into tCache
   if __browserDictionaryOff() then
      -- the start-up skipped the data: make it now
      put true into sBrowserDictionaryWanted
      oxtIDERegenerateBuiltDictionaryData
   else if there is not a file (tCache & slash & "built_api.js") \
         or there is not a file (tCache & slash & "built_guide.js") then
      oxtIDERegenerateBuiltDictionaryData
   end if
   oxtIDEEnsureDictionaryUrl pWhich
end oxtIDEEnsureBrowserDictionary

private function escape pString, pConvertLineEndings
   -- do not generate if this is turned off
   if __browserDictionaryOff() then exit escape -- we exit this handler if not using it (tperry 24-7-24)
   --
   replace "\" with "\\" in pString
   replace quote with ("\" & quote) in pString
   
   if pConvertLineEndings is true then
      replace CRLF with "\n" in pString
      replace numToCodepoint(13) with "\n" in pString
   end if
   replace LF with "\n" in pString
   replace numToCodepoint(13) with "\r" in pString
   //replace "<" with "&lt;" in pString
   //replace ">" with "&gt;" in pString
   replace tab with "\t" in pString
   return (quote & pString & quote)
end escape

private function __getLCBSourceFile pFolder
   -- do not generate if this is turned off
   if __browserDictionaryOff() then exit __getLCBSourceFile -- we exit this handler if not using it (tperry 24-7-24)
   --
   oxtIDEPushDefaultFolder pFolder
   # Isolate the source file
   local tSource
   put the files into tSource
   filter tSource with "*.lcb"
   oxtIDEPopDefaultFolder
   return tSource
end __getLCBSourceFile

private function oxtIDEGetBaseDocsData pWhich
   -- do not generate if this is turned off
   if __browserDictionaryOff() then exit oxtIDEGetBaseDocsData -- we exit this handler if not using it (tperry 24-7-24)
   --
   local tData
   
   local tAPIPath, tLibs
   put oxtIDESpecialFolderPath("api", pWhich) into tAPIPath
   put files(tAPIPath) into tLibs
   filter tLibs with "*.js"
   local tDoc
   repeat for each line tLibraryJS in tLibs
      put oxtIDEUTF8FileContents(tAPIPath & slash & tLibraryJS) into tDoc
      if tData is empty then
         put tDoc into tData
      else
         put comma & tDoc after tData
      end if
   end repeat
   
   return tData
end oxtIDEGetBaseDocsData 

-- OXT-Beyond: on the web the engine unpacks the IDE into /boot at every
-- start, so every file there is newer than the docs cache made on the last
-- visit, and each extension's docs were parsed again, and the dictionary's
-- database rewritten, at every start (some seconds before the IDE opens).
-- So on the web an extension's cached docs are kept while what they were
-- made from has the same content: kWebDocsInputsFile, in the extension's
-- cache folder, holds __webDocsInputsKey of the inputs the cache was made
-- from. The desktop goes by the files' dates, as before.
constant kWebDocsInputsFile = "inputs.md5"

private function __webDocsInputsKey pInputs, pSourceAPI, pExtensionData
   local tData, tHex, i
   repeat with i = 1 to the number of elements in pInputs
      put pInputs[i] & return & url ("binfile:" & pInputs[i]) & return after tData
   end repeat
   if there is a file pSourceAPI then
      put pSourceAPI & return & url ("binfile:" & pSourceAPI) & return after tData
   end if
   -- the parser, which the installed IDE does not count as an input
   put url ("binfile:" & the effective filename of stack "revDocsParser") after tData
   put return & pExtensionData["title"] & return & pExtensionData["author"] after tData
   get binaryDecode("H*", md5Digest(textEncode(tData, "UTF-8")), tHex)
   return tHex
end __webDocsInputsKey

-- OXT-Beyond: the docs of the externals in the user's Externals folder
-- (ideDocsUserExternalsDocs in revIDEDocumentationLibrary), added to
-- xDataA as installed extensions' docs are (oxtIDEExtensionDocsData), for
-- the xTalk Script API. Each .lcdoc is its own source, so it is read again
-- when it changes, with no need to empty the docs cache, and its docs leave
-- the cache with it (ideDocsNoteUserExternalsDocs). Without a .lcdoc there,
-- nothing is added. Nothing here stops the docs of the extensions
private command __addUserExternalsDocsData pAPI, @xDataA
   if pAPI is not empty and pAPI is not "livecode_script" then
      exit __addUserExternalsDocsData
   end if
   if oxtEnvironmentIsWeb() then
      exit __addUserExternalsDocsData
   end if
   try
      local tDocsA, tKeepTitles, tCount, tIndex, tExtension
      put ideDocsUserExternalsDocs(oxtEnvironmentUserExternalsPath()) into tDocsA
      repeat for each element tExtension in oxtIDEExtensionDocsData()
         put tExtension["title"] & return after tKeepTitles
      end repeat
      ideDocsNoteUserExternalsDocs oxtEnvironmentUserDocsPath() & "/Externals", \
            tDocsA, tKeepTitles

      put the number of elements of xDataA into tCount
      set the itemDelimiter to slash
      repeat with tIndex = 1 to the number of elements of tDocsA
         add 1 to tCount
         put item 1 to -2 of tDocsA[tIndex]["file"] into xDataA[tCount]["folder"]
         put item -1 of tDocsA[tIndex]["file"] into xDataA[tCount]["source_file"]
         put tDocsA[tIndex]["file"] into xDataA[tCount]["api_file"]
         put tDocsA[tIndex]["title"] into xDataA[tCount]["title"]
         put "Externals/" & tDocsA[tIndex]["key"] into xDataA[tCount]["name"]
      end repeat
   catch tError
   end try
end __addUserExternalsDocsData

-- (OXT-Beyond: with pDatabaseOnly true, the docs database is brought up to
-- date while the browser Dictionary is off: oxtIDEUpdateExtensionDocsDatabase)
private function oxtIDEGetExtensionDocsData pAPI, pDatabaseOnly
   -- do not generate if this is turned off
   if __browserDictionaryOff() and pDatabaseOnly is not true then exit oxtIDEGetExtensionDocsData -- we exit this handler if not using it (tperry 24-7-24)
   --
   local tExtensionDocsDataA
   put oxtIDEExtensionDocsData(pAPI) into tExtensionDocsDataA
   -- OXT-Beyond: and the docs of the externals the user added
   __addUserExternalsDocsData pAPI, tExtensionDocsDataA

   local tFolder, tCachedDataFolder
   set the itemdelimiter to slash

   local tData
   repeat for each element tExtensionData in tExtensionDocsDataA
      local tExtensionAPI
      put tExtensionData["folder"] into tFolder
      
      local tSource
      put tExtensionData["source_file"] into tSource
      
      # Check if the lcdoc file is out of date
      put oxtEnvironmentUserDocsPath() & slash & tExtensionData["name"] into tCachedDataFolder
      oxtIDEEnsurePath tCachedDataFolder
      
      local tInputs
      put empty into tInputs
      if tSource is not empty then
         put tFolder & slash & tSource into tInputs[1]
      end if
      
      # If we are running from source, also add the docs parser as an input 
      # dependency of the docs files
      if not oxtEnvironmentIsInstalled() then
         put the effective filename of stack "revDocsParser" into \
               tInputs[the number of elements in tInputs + 1]
      end if
      
      local tNeedUpdate, tError, tAPIDoc
      put tCachedDataFolder & slash & "api.lcdoc" into tAPIDoc
      
      local tSourceAPI
      put tFolder & slash & "api.lcdoc" into tSourceAPI
      -- (an external's .lcdoc is its own source: __addUserExternalsDocsData)
      if tExtensionData["api_file"] is not empty then
         put tExtensionData["api_file"] into tSourceAPI
      end if
      
      local tAPIJS
      put tCachedDataFolder & "/api.js" into tAPIJS
      
      -- OXT-Beyond: on the web, keep a cache made from these same inputs
      local tWebKey, tWebKeyFile
      put empty into tWebKey
      if oxtEnvironmentIsWeb() then
         put tCachedDataFolder & slash & kWebDocsInputsFile into tWebKeyFile
         put __webDocsInputsKey(tInputs, tSourceAPI, tExtensionData) into tWebKey
         if there is a file tAPIJS and there is a file tWebKeyFile and \
               url ("binfile:" & tWebKeyFile) is tWebKey then
            put oxtIDEUTF8FileContents(tAPIJS) into tExtensionAPI
            if tExtensionAPI is not empty then
               if tData is not empty then
                  put comma & tExtensionAPI after tData
               else
                  put tExtensionAPI into tData
               end if
            end if
            next repeat
         end if
      end if
      
      put oxtIDEIsFilesetStale(tInputs, tAPIDoc, false, tError) \
            into tNeedUpdate
      
      # If there is an up-to-date api.lcdoc in the source folder, just copy that across
      if there is a file tSourceAPI then
         if tSource is empty then
            put false into tNeedUpdate
            if there is no file tAPIDoc then
               oxtIDESetUTF8FileContents tAPIDoc, oxtIDEUTF8FileContents(tSourceAPI)
            end if
         else if tNeedUpdate then
            if oxtIDEIsFilesetStale(tInputs, tSourceAPI, false, tError) \
                  is false then 
               
               oxtIDESetUTF8FileContents tAPIDoc, oxtIDEUTF8FileContents(tSourceAPI)
               put false into tNeedUpdate
            end if 
         end if
      end if
      # Regenerate the lcdoc file if required
      if tNeedUpdate is true then
         # Generate the docs text in lcdoc format 
         local tDoc
         if tExtensionData["source_type"] is "lcb" then
            dispatch function "oxtDocsGenerateDocsFileFromModularFile" to stack "revDocsParser" with \
                  tFolder & slash & tSource
            put the result into tDoc
         else if tExtensionData["source_type"] is "lcs" then
            local tStack, tPassword
            try
               put the long id of stack (tFolder & slash & tSource) into tStack
               put the password of tStack into tPassword
            end try
            if tStack is not empty and tPassword is empty then
               dispatch function "oxtDocsGenerateDocsFileFromText" \
                     to stack "revDocsParser" with \
                     the script of tStack, tStack
               put the result into tDoc
            end if
         end if
         if tDoc is not empty then
            # Output the lcdoc file
            oxtIDESetUTF8FileContents tAPIDoc, tDoc
         end if
      end if
      
      # Check if the .js is out of date
      if tNeedUpdate is not true then
         put tAPIDoc into tInputs[1]
         put oxtIDEIsFilesetStale(tInputs, tAPIJS , false, tError) \
               into tNeedUpdate
      end if
      
      if tNeedUpdate is false then
         put oxtIDEUTF8FileContents(tAPIJS) into tExtensionAPI
      else if tNeedUpdate is true then
         local tLibraryArray, Lcdoc
         dispatch function "oxtDocsParseDocFileToLibraryArray" to stack "revDocsParser" \ 
               with tAPIDoc, tExtensionData["title"], \ 
               tExtensionData["author"]
         put the result into tLibraryArray
         
         dispatch function "oxtDocsFormatLibraryDocArrayAsJSON" to stack "revDocsParser" \
               with tLibraryArray
         put the result into tExtensionAPI
         
         # Update the dictionary database
         ideDocsUpdateDatabase pAPI, tLibraryArray, false
         
         oxtIDESetUTF8FileContents tAPIJS, tExtensionAPI
      end if
      
      -- OXT-Beyond: on the web, note what this cache was made from
      if tWebKey is not empty and tNeedUpdate is a boolean and \
            there is a file tAPIJS then
         put tWebKey into url ("binfile:" & tWebKeyFile)
      end if
      
      if tExtensionAPI is not empty then
         if tData is not empty then
            put comma & tExtensionAPI after tData
         else
            put tExtensionAPI into tData
         end if
      end if
   end repeat
   return tData
end oxtIDEGetExtensionDocsData

private function oxtIDEGetDocsAPIData pWhich
   -- do not generate if this is turned off
   if __browserDictionaryOff() then exit oxtIDEGetDocsAPIData -- we exit this handler if not using it (tperry 24-7-24)
   --
   local tData, tExtensions
   put oxtIDEGetBaseDocsData(pWhich) into tData
   put oxtIDEGetExtensionDocsData(pWhich) into tExtensions
   if tExtensions is not empty then
      put comma & tExtensions after tData
   end if
   return tData
end oxtIDEGetDocsAPIData 

private function oxtIDEGetDocsGuideData
   -- do not generate if this is turned off
   if __browserDictionaryOff() then exit oxtIDEGetDocsGuideData -- we exit this handler if not using it (tperry 24-7-24)
   --
   local tData
   
   local tGuidePath
   put oxtIDESpecialFolderPath("guide") into tGuidePath
   put oxtIDEUTF8FileContents(tGuidePath & slash & "distributed_guide.js") into tData
   
   local tExtensionDocsDataA
   put oxtIDEExtensionDocsData() into tExtensionDocsDataA
   
   local tFolder, tCachedDataFolder
   set the itemdelimiter to slash
   repeat for each element tExtensionData in tExtensionDocsDataA
      local tExtensionGuide, tGuideFile
      put empty into tExtensionGuide
      put tExtensionData["folder"] into tFolder
      put oxtEnvironmentUserDocsPath() & slash & \ 
            tExtensionData["name"] into tCachedDataFolder
      put tFolder & slash & "guide.md" into tGuideFile
      if there is not a file tGuideFile then
         -- User widgets have the guide.md in docs/guide/
         put "/docs/guide" after tFolder
         put tFolder & slash & "guide.md" into tGuideFile
      end if
      if there is not a file tGuideFile then next repeat
      oxtIDEEnsurePath tCachedDataFolder
      
      # Check if the .js is out of date
      local tNeedUpdate, tError, tGuideJS
      put tCachedDataFolder & "/guide.js" into tGuideJS
      put oxtIDEIsFilesetStale(tGuideFile, tGuideJS, false, tError) \
            into tNeedUpdate
      
      if tNeedUpdate is false then
         put oxtIDEUTF8FileContents(tGuideJS) into tExtensionGuide
      else if tNeedUpdate is true then
         local tGuide
         put oxtIDEUTF8FileContents(tGuideFile) into tGuide
         
         if tGuide is not empty then
            put "{" & CR after tExtensionGuide
            put tab & quote & "name" & quote & ":" && quote & tExtensionData["name"] & quote & comma & CR after tExtensionGuide
            put tab & quote & "display name" & quote & ":" && quote & tExtensionData["title"] & quote & comma & CR after tExtensionGuide
            put tab & quote & "group" & quote & ":" && quote & "Extensions" & quote & comma & CR after tExtensionGuide
            put tab & quote & "location" & quote & ":" && quote & tFolder & quote & comma & CR after tExtensionGuide
            put quote & "data" & quote & ":" & escape(tGuide, true) & CR after tExtensionGuide
            put "}" after tExtensionGuide
            
            oxtIDESetUTF8FileContents tGuideJS, tExtensionGuide
         end if
      else
         -- FIXME There is some inconsistency in the guide's files that we
         -- can't cope with
      end if
      
      if tExtensionGuide is not empty then
         put comma & tExtensionGuide after tData
      end if
   end repeat
   
   return tData
end oxtIDEGetDocsGuideData

on oxtIDERegenerateBuiltGuides
   -- do not generate if this is turned off
   if __browserDictionaryOff() then exit oxtIDERegenerateBuiltGuides -- we exit this handler if not using it (tperry 24-7-24)
   --
   local tData
   
   # Get the location of the distributed guide
   local tGuidePath
   put oxtIDESpecialFolderPath("guide") into tGuidePath
   
   put "var tUserGuideData =" & CR & "{" & CR & tab & quote & "guides" & quote & ":[" into tData
   
   put oxtIDEGetDocsGuideData() after tData
   
   put CR & tab & "]" & CR & "}" after tData
   
   local tDocsCache
   put oxtIDESpecialFolderPath("documentation cache") into tDocsCache
   oxtIDESetUTF8FileContents tDocsCache & slash & "built_guide.js", tData
end oxtIDERegenerateBuiltGuides

-- (OXT-Beyond: the names the dictionary's API menu shows, as the text
-- dictionary and the guides name the languages)
constant kAPIs = "xTalk Script,livecode_script|xTalk Builder,livecode_builder|IDE,livecode_ide"
on oxtIDERegenerateBuiltAPIs
   -- do not generate if this is turned off
   if __browserDictionaryOff() then exit oxtIDERegenerateBuiltAPIs -- we exit this handler if not using it (tperry 24-7-24)
   --
   local tData, tAPIData
   set the lineDelimiter to "|"
   repeat for each line tAPI in kAPIs
      -- For now, the IDE API is BFS only
      if item 2 of tAPI is "livecode_ide" and oxtEnvironmentIsInstalled() then
         next repeat
      end if
      
      put oxtIDEGetDocsAPIData(item 2 of tAPI) into tAPIData
      dispatch function "oxtDocsCreateAPIJSON" to stack "revDocsParser" \
            with item 1 of tAPI, item 2 of tAPI, "", tAPIData
      if tData is empty then
         put the result into tData
      else
         put comma & the result after tData
      end if
   end repeat
   
   local tDictionaryData
   put "var dictionary_data =" & return & "{" & return & \
         tab & quote & "docs" & quote & ":[" & \
         tData & return & tab & "]" & return & "}" \
         into tDictionaryData
   
   local tDocsCache
   put oxtIDESpecialFolderPath("documentation cache") into tDocsCache
   oxtIDESetUTF8FileContents tDocsCache & slash & "built_api.js", tDictionaryData
end oxtIDERegenerateBuiltAPIs

on oxtIDERegenerateBuiltDictionaryData
   -- do not generate if this is turned off
   if __browserDictionaryOff() then
      oxtIDEUpdateExtensionDocsDatabase
      exit oxtIDERegenerateBuiltDictionaryData -- we exit this handler if not using it (tperry 24-7-24)
   end if
   --
   oxtIDERegenerateBuiltAPIs
   oxtIDERegenerateBuiltGuides
end oxtIDERegenerateBuiltDictionaryData

-- OXT-Beyond: the Script Editor's documentation, the xTalk Assistant and
-- the MCP bridge look entries up in the docs database (api.sqlite in the
-- documentation cache: revIDEDocumentationLibrary). It starts as a copy of
-- the distributed one, which has the xTalk dictionary alone, and an
-- extension's docs go into it as the browser Dictionary's data is made,
-- when they have changed (oxtIDEGetExtensionDocsData). With the text
-- dictionary chosen in Preferences that data is never made, so the docs of
-- an extension the user installed never got there (bwmilby, openxtalk.org
-- p=25441), nor, in a new docs cache, those of the extensions the IDE
-- ships. They go there then too, as the IDE starts and whenever the
-- extensions change, as they would with the browser Dictionary; the
-- browser Dictionary's own data is still not made. Only the docs that
-- changed are read again, as there. Nothing that fails here stops the IDE,
-- which made none of this with that choice before
private command oxtIDEUpdateExtensionDocsDatabase
   set the lineDelimiter to "|"
   repeat for each line tAPI in kAPIs
      if item 2 of tAPI is "livecode_ide" and oxtEnvironmentIsInstalled() then
         next repeat
      end if
      try
         get oxtIDEGetExtensionDocsData(item 2 of tAPI, true)
      catch tError
      end try
   end repeat
end oxtIDEUpdateExtensionDocsDatabase

on oxtIDEGenerateDistributedDocs
   -- do not generate if this is turned off
   if __browserDictionaryOff() then exit oxtIDEGenerateDistributedDocs -- we exit this handler if not using it (tperry 24-7-24)
   --
   start using stack (oxtEnvironmentRepositoryPath() & slash & "ide-support" & slash & "revdocsparser.livecodescript")
   oxtIDEGenerateDistributedGuide
   oxtIDEGenerateDistributedAPI
   oxtIDERegenerateBuiltDictionaryData
end oxtIDEGenerateDistributedDocs

private on oxtIDEGenerateDistributedGuide
   -- do not generate if this is turned off
   if __browserDictionaryOff() then exit oxtIDEGenerateDistributedGuide -- we exit this handler if not using it (tperry 24-7-24)
   --
   # Set the default folder to where the guide markdown files are stored in the IDE
   local tGuideFoldersWithLocationA
   put oxtIDESpecialFolderPath("ide guides") into tGuideFoldersWithLocationA[1]["folder"]
   put "ide" into tGuideFoldersWithLocationA[1]["location"]
   
   if not oxtEnvironmentIsInstalled() then
      
      put oxtIDESpecialFolderPath("repo guides") into tGuideFoldersWithLocationA[2]["folder"]
      put "repo" into tGuideFoldersWithLocationA[2]["location"]
   end if
   
   local tGuideJSONFile
   put oxtIDESpecialFolderPath("guide") & slash & "distributed_guide.js" \
         into tGuideJSONFile
   
   # Check if the distributed guide is out of date
   local tKey, tInputFiles, tNeedUpdate, tError
   repeat for each key tKey in tGuideFoldersWithLocationA
      put tGuideFoldersWithLocationA[tKey]["folder"] into tInputFiles[tKey]
   end repeat
   put oxtIDEIsFilesetStale(tInputFiles, tGuideJSONFile, true, tError) \
         into tNeedUpdate
   
   # If we don't need to regenerate, exit
   if tNeedUpdate is not true then
      exit oxtIDEGenerateDistributedGuide
   end if
   
   local tOrderedGuidesA, tOrderFolder
   put oxtIDESpecialFolderPath("ide guides") into tOrderFolder
   put oxtDocsOrderedGuideData(tGuideFoldersWithLocationA, tOrderFolder) into tOrderedGuidesA
   
   local tGuideData
   repeat for each element tGuideA in tOrderedGuidesA
      put tab & "{" after tGuideData
      put return & oxtDocsFormatGuideDataAsJSON(tGuideA) after tGuideData
      put return & tab & "}," after tGuideData
   end repeat
   delete the last char of tGuideData
   
   # Write out to apropriate location
   oxtIDESetUTF8FileContents tGuideJSONFile, tGuideData
end oxtIDEGenerateDistributedGuide

private command oxtIDEGenerateDistributedAPI
   -- do not generate if this is turned off
   if __browserDictionaryOff() then exit oxtIDEGenerateDistributedAPI -- we exit this handler if not using it (tperry 24-7-24)
   --
   local tRepoPath
   put oxtEnvironmentRepositoryPath() into tRepoPath
   
   local tDocsFolder
   put tRepoPath & slash & "docs" into tDocsFolder
   if there is not a folder tDocsFolder then
      answer "No dictionary data found at" && tDocsFolder
   end if
   
   # Check to see if we need to regenerate the script dictionary
   local tNeedUpdate, tInputs, tError, tOutput
   put the effective filename of stack "revDocsParser" into tInputs[0]
   put tDocsFolder & slash & "dictionary" into tInputs[1]
   put tDocsFolder & slash & "glossary" into tInputs[2]
   put oxtIDESpecialFolderPath("api", "livecode_script") & slash & "script.js" into tOutput
   
   put oxtIDEIsFilesetStale(tInputs, tOutput, true, tError) into tNeedUpdate
   
   # Regenerate dictionary if necessary
   if tNeedUpdate then      
      local tScriptA
      put "LiveCode Script" into tScriptA["display name"]
      put oxtDocsModifyForURL(tScriptA["display name"]) into tScriptA["name"]
      put "LiveCode" into tScriptA["author"]
      put "dictionary" into tScriptA["type"]
      # Parse the dictionary files into a structured array
      put oxtDocsParseDictionaryToLibraryArray(tDocsFolder) into tScriptA["doc"]
      
      # Update the database
      ideDocsUpdateDatabase "livecode_script", tScriptA, true
      
      local tJSON
      put oxtDocsFormatLibraryDocArrayAsJSON(tScriptA) into tJSON
      oxtIDESetUTF8FileContents oxtIDESpecialFolderPath("api", "livecode_script") & slash & "script.js", \
            tJSON
   end if
   
   # Check to see if we need to regenerate the builder dictionary
   local tModuleList
   put oxtDocsGetBuiltinModuleList(oxtEnvironmentBinariesPath() & slash & "modules" & slash & "lci", tRepoPath) into tModuleList
   
   set the itemdelimiter to slash
   put empty into tInputs
   put oxtIDESpecialFolderPath("api", "livecode_builder") & slash & "builder.js" into tOutput
   put the effective filename of stack "revDocsParser" into tInputs[0]
   local tCount
   put 1 into tCount
   repeat for each line tLine in tModuleList
      put tLine into tInputs[tCount]
      add 1 to tCount
   end repeat
   
   put oxtIDEIsFilesetStale(tInputs, tOutput, false, tError) into tNeedUpdate
   
   # Regenerate dictionary if necessary
   if tNeedUpdate then
      local tModularA, tModularCount, tBlocksA, tParsedA
      put 1 into tModularCount
      set the itemdelimiter to "."
      repeat for each line tLine in tModuleList
         if item -1 of tLine is "lcdoc" then
            get url("file:" & tLine)
         else
            get oxtDocsGenerateDocsFileFromModularFile(tLine)
         end if
         if it is not empty then
            put it into tModularA[tModularCount]
            add 1 to tModularCount
         end if
      end repeat
      
      local tBuilderA
      put 1 into tModularCount
      repeat for each element tElement in tModularA
         put oxtDocsParseDocText(tElement) into tParsedA
         repeat for each key tEntry in tParsedA["doc"]
            put tParsedA["doc"][tEntry] into tBuilderA["doc"][tModularCount]
            add 1 to tModularCount
         end repeat
         put empty into tParsedA
      end repeat
      put "LiveCode Builder" into tBuilderA["display name"]
      put oxtDocsModifyForURL(tBuilderA["display name"]) into tBuilderA["name"]
      put "LiveCode" into tBuilderA["author"]
      put "dictionary" into tBuilderA["type"]
      
      # Update the database
      ideDocsUpdateDatabase "livecode_builder", tBuilderA, true
      
      put oxtDocsFormatLibraryDocArrayAsJSON(tBuilderA) into tJSON
      oxtIDESetUTF8FileContents oxtIDESpecialFolderPath("api", "livecode_builder") & slash & "builder.js", \
            tJSON
   end if
   
   # Check to see if we need to regenerate the datagrid docs
   put empty into tInputs
   put oxtIDESpecialFolderPath("api", "livecode_script") & slash & "dg.js" into tOutput
   put the effective filename of stack "revDocsParser" into tInputs[0]
   local tDatagridDoc, tFolder
   put oxtIDESpecialFolderPath("Documentation") &"/dictionary" into tFolder
   put tFolder & slash & "datagrid.lcdoc" into tInputs[1]
   put oxtIDEIsFilesetStale(tInputs, tOutput, false, tError) into tNeedUpdate
   # Regenerate if necessary   
   if tNeedUpdate then
      local tLibA
      put oxtDocsParseDocFileToLibraryArray(tFolder & slash & "datagrid.lcdoc", "DataGrid", "LiveCode") into tLibA
      
      # Update the database
      ideDocsUpdateDatabase "livecode_script", tLibA, true
      put oxtDocsFormatLibraryDocArrayAsJSON(tLibA) into tJSON
      oxtIDESetUTF8FileContents oxtIDESpecialFolderPath("api", "livecode_script") & slash & "dg.js", \
            tJSON
   end if
   
   local tIDELibsFolder, tIdeSupportFolder
   put tRepoPath & "/ide-support" into tIdeSupportFolder
   put tRepoPath & "/ide/Toolset/libraries" into tIDELibsFolder
   
   # Check to see if we need to regenerate the ide dictionary
   put empty into tInputs
   put the effective filename of stack "revDocsParser" into tInputs[0]
   put tIdeSupportFolder into tInputs[1]
   put tIDELibsFolder into tInputs[2]
   put oxtIDESpecialFolderPath("api", "livecode_ide") & slash & "ide.js" into tOutput
   
   put oxtIDEIsFilesetStale(tInputs, tOutput, true, tError) into tNeedUpdate
   # Regenerate dictionary if necessary
   if tNeedUpdate then
      local tIDELibs, tIDEA, tIDECount, tIDEParsedA
      put 1 into tIDECount
      put the stackfiles of stack "home" into tIDELibs
      split tIDELibs by return and comma
      repeat for each key tStackName in tIDELibs
         local tStack, tPassword, tDoc
         try
            put the long id of stack tStackName into tStack
            put the password of tStack into tPassword
         end try
         if tStack is not empty and tPassword is empty then
            put oxtDocsGenerateDocsFileFromText(the script of tStack, \ 
                  tStack) into tDoc
         end if
         if tDoc is not empty then
            put tDoc into tIDEA[tIDECount]
            add 1 to tIDECount
         end if
      end repeat
      
      local tIDELibraryA
      put 1 into tIDECount
      repeat for each element tElement in tIDEA
         put oxtDocsParseDocText(tElement) into tIDEParsedA
         repeat for each key tEntry in tIDEParsedA["doc"]
            put tIDEParsedA["doc"][tEntry] into tIDELibraryA["doc"][tIDECount]
            add 1 to tIDECount
         end repeat
         put empty into tIDEParsedA
      end repeat
      put "LiveCode IDE" into tIDELibraryA["display name"]
      put oxtDocsModifyForURL(tIDELibraryA["display name"]) into tIDELibraryA["name"]
      put "LiveCode" into tIDELibraryA["author"]
      put "dictionary" into tIDELibraryA["type"]
      
      # Update the database
      ideDocsUpdateDatabase "livecode_ide", tIDELibraryA, true
      
      put oxtDocsFormatLibraryDocArrayAsJSON(tIDELibraryA) into tJSON
      oxtIDESetUTF8FileContents oxtIDESpecialFolderPath("api", "livecode_ide") & slash & "ide.js", \
            tJSON
   end if
   
   local tExtractedDocsFolder
   put oxtEnvironmentBinariesPath() & slash & "extracted_docs" into tExtractedDocsFolder
   
   local tFiles
   put files(tExtractedDocsFolder) into tFiles
   filter tFiles with "*.lcdoc"
   
   set the itemDelimiter to "."
   local tFile
   repeat for each line tFile in tFiles
      # Check to see if we need to regenerate the docs
      put empty into tInputs
      put oxtIDESpecialFolderPath("api", "livecode_script") & slash & toLower(item 1 to -2 of tFile) & ".js" into tOutput
      put the effective filename of stack "revDocsParser" into tInputs[0]
      put tExtractedDocsFolder & slash & tFile into tInputs[1]
      put oxtIDEIsFilesetStale(tInputs, tOutput, false, tError) into tNeedUpdate
      # Regenerate if necessary
      if tNeedUpdate then
         put oxtDocsParseDocFileToLibraryArray(tExtractedDocsFolder & slash & tFile, item -2 of tFile, "LiveCode") into tLibA
         # Update the database
         ideDocsUpdateDatabase "livecode_script", tLibA, true
         put oxtDocsFormatLibraryDocArrayAsJSON(tLibA) into tJSON
         oxtIDESetUTF8FileContents tOutput, tJSON
      end if
   end repeat
end oxtIDEGenerateDistributedAPI

on oxtIDEEnsureDictionaryUrl pWhich
   -- do not generate if this is turned off
   if __browserDictionaryOff() then exit oxtIDEEnsureDictionaryUrl -- we exit this handler if not using it (tperry 24-7-24)
   --
   local tInput, tOutput
   put oxtIDEGetDictionaryHTMLTemplate(pWhich) into tInput
   put oxtIDEGetDictionaryUrl(pWhich) into tOutput
   
   local tNeedUpdate, tError
   put oxtIDEIsFilesetStale(oxtIDEGetDictionaryHTMLTemplate(pWhich), \
         oxtIDEGetDictionaryUrl(pWhich), false, tError) into tNeedUpdate
   
   -- OXT-Beyond: the page is kept with the preferences and names its style
   -- sheets and scripts by their full paths, in the folder of the IDE that
   -- made it. After that folder was moved, or a newer version was put in
   -- another one, the page found none of them and stayed white
   if tNeedUpdate is false then
      put not __dictionaryPageIsOurs(tOutput) into tNeedUpdate
   end if
   
   if tNeedUpdate is true then
      oxtIDEGenerateDictionaryHTML pWhich
   end if
end oxtIDEEnsureDictionaryUrl

-- OXT-Beyond: whether the page of the Dictionary in the file pPage takes its
-- style sheets from this IDE's folder (oxtIDEGenerateDictionaryHTML)
-- OXT-Beyond Experimental: the last of them, the one with the colour chosen
-- for the IDE: a page that an earlier version made in this same folder has
-- the others and not that one
private function __dictionaryPageIsOurs pPage
   set the caseSensitive to true
   return (quote & oxtIDESpecialFolderPath("documentation") & "/html_viewer/css/oxt-accent.css" & quote) \
         is in oxtIDEUTF8FileContents(pPage)
end __dictionaryPageIsOurs

function oxtIDEGetDictionaryUrl pWhich
   -- do not generate if this is turned off
   if __browserDictionaryOff() then exit oxtIDEGetDictionaryUrl -- we exit this handler if not using it (tperry 24-7-24)
   --
   return oxtEnvironmentUserDocsPath() & slash & pWhich & ".html"
end oxtIDEGetDictionaryUrl

function oxtIDEGetDictionaryHTMLTemplate pWhich
   -- do not generate if this is turned off
   if __browserDictionaryOff() then exit oxtIDEGetDictionaryHTMLTemplate -- we exit this handler if not using it (tperry 24-7-24)
   --
   return oxtIDESpecialFolderPath("documentation") & slash & "html_viewer" & slash & pWhich & ".html.template"
end oxtIDEGetDictionaryHTMLTemplate

on oxtIDEGenerateDictionaryHTML pWhich, pInitialLibrary, pInitialEntryName, pInitialEntryType
   -- do not generate if this is turned off
  if __browserDictionaryOff() then exit oxtIDEGenerateDictionaryHTML -- we exit this handler if not using it (tperry 24-7-24)
   --
   local tGeneratedHTMLFile
   put oxtIDEGetDictionaryUrl(pWhich) into tGeneratedHTMLFile
   
   local tLibraryName, tEntryName, tEntryType
   put pInitialLibrary into tLibraryName
   put pInitialEntryName into tEntryName
   put pInitialEntryType into tEntryType
   
   local tDocsBase
   put oxtIDESpecialFolderPath("documentation") & slash & "html_viewer" into tDocsBase
   
   local tDocsCSSFolder, tDocsJSFolder, tDataPath
   put tDocsBase & slash & "css" into tDocsCSSFolder
   put tDocsBase & slash & "js" into tDocsJSFolder
   put oxtIDESpecialFolderPath("documentation cache") & slash & "built_" & pWhich & ".js" into tDataPath
   
   local tIDEGuidesFolder, tRepoGuidesFolder
   put oxtIDESpecialFolderPath("ide guides") into tIDEGuidesFolder
   put oxtIDESpecialFolderPath("repo guides") into tRepoGuidesFolder
   
   local tTemplate
   put oxtIDEUTF8FileContents(oxtIDEGetDictionaryHTMLTemplate(pWhich)) into tTemplate
   put merge(tTemplate) into tTemplate
   oxtIDESetUTF8FileContents tGeneratedHTMLFile, tTemplate
end oxtIDEGenerateDictionaryHTML

*/
##################################################
#
#          COLORS
#
##################################################

local sNamesToColorsA, sColorsToNamesA

private on __fetchNamesToColors
   local tColorRGB, tSavedOverlay
   
   -- OXT-Beyond: the engine turns colour names into RGB through the
   -- templateGraphic's colorOverlay, which setting its color switches on.
   -- It was left on, set to the last name in the list, so every graphic
   -- made after the first call came out under a yellow-green overlay.
   -- The template's own overlay (none, unless a script set one) is put
   -- back. Found by Stam Kapetanakis (HyperXTalk pull request #620).
   put the colorOverlay of the templateGraphic into tSavedOverlay
   repeat for each line tColorName in the colorNames
   	  set the colorOverlay["color"] of the templateGraphic to tColorName
   	  put the colorOverlay["color"] of the templateGraphic into tColorRGB
  		put tColorRGB into sNamesToColorsA[tColorName]
   end repeat
   set the colorOverlay of the templateGraphic to tSavedOverlay
end __fetchNamesToColors

private on __fetchColorsToNames
    repeat for each line tColor in the colorNames
  	   put tColor into sColorsToNamesA[oxtIDENamedColorToRGB(tColor)]
	end repeat
end __fetchColorsToNames

function oxtIDENamedColorToRGB pName
   if sNamesToColorsA is empty then
      __fetchNamesToColors
   end if
   
   return sNamesToColorsA[pName]
end oxtIDENamedColorToRGB

function oxtIDERGBToNamedColor pColor
   if sColorsToNamesA is empty then
      __fetchColorsToNames
   end if
   
   return sColorsToNamesA[pColor]
end oxtIDERGBToNamedColor

##################################################
#
#          GRAPHICS AS SVG
#
##################################################

-- The Object menu's Copy Graphics as SVG Paths: the clipboard's text
-- becomes an SVG document with a path for each graphic of pObjects (an
-- object a line, as the selObj gives them). The item is from
-- OpenXTalkPaul's DPE IDE and came to OXT-Beyond with OpenXTalk Lite 1.01,
-- which added the item and its call to this command, never the command,
-- so the item did nothing (OpenXTalkPaul, openxtalk.org p=25819).
--
-- The same document also goes on the clipboard, in UTF-8, under the types
-- Adobe Illustrator reads (kSVGClipboardTypes), so it pastes as vector
-- paths into Illustrator or VectorCraft, as DPE's does (p=25820). The text
-- is set first, which clears the clipboard, so the types join it as one
-- item. Should the engine refuse a type, the text is still copied: the
-- try keeps the clipboard from staying locked
constant kSVGClipboardTypes = "com.adobe.illustrator.svg,com.adobe.illustrator.svgm,com.adobe.svg"

command oxtOXTIDEGraphicPointsToSVGPath pObjects
   local tSVG, tData, tType, tError
   put oxtOXTIDEGraphicsToSVG(pObjects) into tSVG
   if tSVG is empty then
      exit oxtOXTIDEGraphicPointsToSVGPath
   end if
   put textEncode(tSVG, "UTF-8") into tData
   lock the clipboard
   set the clipboardData["text"] to tSVG
   try
      repeat for each item tType in kSVGClipboardTypes
         set the rawClipboardData[tType] to tData
      end repeat
   catch tError
   end try
   unlock the clipboard
end oxtOXTIDEGraphicPointsToSVGPath

-- An SVG document with a path for each graphic of pObjects (an object a
-- line; any other object is left out), in card coordinates: an oval, an
-- arc of one or a rounded rectangle is the curves the engine draws for it
-- (__revOXTIDESVGCurves), any other graphic its effective points. Its box
-- holds every graphic's rect and half its line beyond, where SVG draws the
-- line of a rectangle's edge. Empty when there is no graphic
function oxtOXTIDEGraphicsToSVG pObjects
   local tObject, tPaths, tRect, tPad, tLeft, tTop, tRight, tBottom
   repeat for each line tObject in pObjects
      if tObject is empty or not exists(tObject) then next repeat
      put the long id of tObject into tObject
      if word 1 of tObject is not "graphic" then next repeat
      put __revOXTIDEGraphicToSVGPath(tObject) & return after tPaths
      put the rect of tObject into tRect
      put (the lineSize of tObject + 1) div 2 into tPad
      put item 1 of tRect - tPad, item 2 of tRect - tPad, item 3 of tRect + tPad, item 4 of tRect + tPad into tRect
      if tLeft is empty then
         put item 1 of tRect into tLeft
         put item 2 of tRect into tTop
         put item 3 of tRect into tRight
         put item 4 of tRect into tBottom
      else
         put min(tLeft, item 1 of tRect) into tLeft
         put min(tTop, item 2 of tRect) into tTop
         put max(tRight, item 3 of tRect) into tRight
         put max(tBottom, item 4 of tRect) into tBottom
      end if
   end repeat
   if tPaths is empty then return empty
   return "<svg xmlns=" & quote & "http://www.w3.org/2000/svg" & quote && \
         "width=" & quote & tRight - tLeft & quote && "height=" & quote & tBottom - tTop & quote && \
         "viewBox=" & quote & tLeft && tTop && tRight - tLeft && tBottom - tTop & quote & ">" & return & \
         tPaths & "</svg>" & return
end oxtOXTIDEGraphicsToSVG

-- A path element for the graphic pGraphic (its long id). A rectangle,
-- rounded rectangle, regular polygon, oval, or filled arc is closed; a
-- polygon, line or curve is open, as the engine draws it, except for each
-- run of its points (an empty line between runs) that ends where it starts.
-- An oval, an arc or a rounded rectangle is its curves when it has them
private function __revOXTIDEGraphicToSVGPath pGraphic
   local tStyle, tClosed, tData, tRun, tPoint, tAttributes
   put __revOXTIDESVGCurves(pGraphic) into tData
   if tData is empty then
      put the style of pGraphic into tStyle
      put tStyle is among the items of "rectangle,roundrect,regular" or \
            (tStyle is "oval" and (the arcAngle of pGraphic >= 360 or the filled of pGraphic)) into tClosed
      repeat for each line tPoint in the effective points of pGraphic
         if tPoint is empty then
            put __revOXTIDESVGRun(tRun, tClosed) after tData
            put empty into tRun
         else
            put tPoint & return after tRun
         end if
      end repeat
      put __revOXTIDESVGRun(tRun, tClosed) after tData
   end if
   if the filled of pGraphic then
      put "fill=" & quote & __revOXTIDESVGColor(the effective backgroundColor of pGraphic, "255,255,255") & quote into tAttributes
      if the fillRule of pGraphic is "evenodd" then
         put " fill-rule=" & quote & "evenodd" & quote after tAttributes
      end if
   else
      put "fill=" & quote & "none" & quote into tAttributes
   end if
   if the lineSize of pGraphic > 0 then
      put " stroke=" & quote & __revOXTIDESVGColor(the effective foregroundColor of pGraphic, "0,0,0") & quote & \
            " stroke-width=" & quote & the lineSize of pGraphic & quote after tAttributes
   else
      put " stroke=" & quote & "none" & quote after tAttributes
   end if
   if the blendLevel of pGraphic > 0 then
      put " opacity=" & quote & (100 - the blendLevel of pGraphic) / 100 & quote after tAttributes
   end if
   return "<path d=" & quote & word 1 to -1 of tData & quote && tAttributes & "/>"
end __revOXTIDEGraphicToSVGPath

-- The path data of the graphic pGraphic (its long id) as the curves the
-- engine draws (engine/src/graphicscontext.cpp), so that it pastes as an
-- oval, an arc or a rounded rectangle and not as the polygon of its
-- effective points (OpenXTalkPaul, openxtalk.org p=25837): cubic Beziers
-- (C) in its rect, the box a rectangle's path has. An oval with an
-- arcAngle under 360 is the arc from its startAngle, counterclockwise from
-- 3 o'clock, closed through its centre when it is filled (a wedge, as the
-- engine fills and draws it) and open when not. A rounded rectangle's
-- corners are quarters of half its roundRadius, at most half its width
-- and height, as the engine draws them (its effective points take the
-- whole roundRadius). Empty for any other graphic, an oval whose arcAngle
-- is 0, which the engine does not draw, a rounded rectangle whose
-- roundRadius is 0, or an empty rect: their path is the effective points,
-- as it was before 0.2.7-rc.6.12
private function __revOXTIDESVGCurves pGraphic
   local tStyle, tRect, tWidth, tHeight, tRadius, tRX, tRY, tK, tHK, tVK
   local tLeft, tTop, tRight, tBottom, tL, tR, tT, tB, tCX, tCY, tArc, tData
   put the style of pGraphic into tStyle
   if tStyle is not among the items of "oval,roundrect" then return empty
   put the rect of pGraphic into tRect
   put item 3 of tRect - item 1 of tRect into tWidth
   put item 4 of tRect - item 2 of tRect into tHeight
   if tWidth <= 0 or tHeight <= 0 then return empty
   put item 1 of tRect into tLeft
   put item 2 of tRect into tTop
   put item 3 of tRect into tRight
   put item 4 of tRect into tBottom
   if tStyle is "roundrect" then
      put the roundRadius of pGraphic into tRadius
      if tRadius <= 0 then return empty
      put min(tWidth, tRadius) / 2 into tRX
      put min(tHeight, tRadius) / 2 into tRY
      put 4 / 3 * tan(pi / 8) into tK
      put tRX * tK into tHK
      put tRY * tK into tVK
      -- the corners' centres; an edge between two is left out when they
      -- meet, as when the roundRadius is the width or more
      put tLeft + tRX into tL
      put tRight - tRX into tR
      put tTop + tRY into tT
      put tBottom - tRY into tB
      put " M" & __revOXTIDESVGPoint(tR, tTop) & " C" & __revOXTIDESVGPoint(tR + tHK, tTop) && \
            __revOXTIDESVGPoint(tRight, tT - tVK) && __revOXTIDESVGPoint(tRight, tT) into tData
      if tB > tT then put " L" & __revOXTIDESVGPoint(tRight, tB) after tData
      put " C" & __revOXTIDESVGPoint(tRight, tB + tVK) && __revOXTIDESVGPoint(tR + tHK, tBottom) && \
            __revOXTIDESVGPoint(tR, tBottom) after tData
      if tL < tR then put " L" & __revOXTIDESVGPoint(tL, tBottom) after tData
      put " C" & __revOXTIDESVGPoint(tL - tHK, tBottom) && __revOXTIDESVGPoint(tLeft, tB + tVK) && \
            __revOXTIDESVGPoint(tLeft, tB) after tData
      if tB > tT then put " L" & __revOXTIDESVGPoint(tLeft, tT) after tData
      put " C" & __revOXTIDESVGPoint(tLeft, tT - tVK) && __revOXTIDESVGPoint(tL - tHK, tTop) && \
            __revOXTIDESVGPoint(tL, tTop) & " Z" after tData
      return tData
   end if
   put the arcAngle of pGraphic into tArc
   if tArc <= 0 then return empty
   put tWidth / 2 into tRX
   put tHeight / 2 into tRY
   put tLeft + tRX into tCX
   put tTop + tRY into tCY
   put __revOXTIDESVGArc(tCX, tCY, tRX, tRY, the startAngle of pGraphic, min(tArc, 360)) into tData
   if tArc >= 360 then
      put " Z" after tData
   else if the filled of pGraphic then
      put " L" & __revOXTIDESVGPoint(tCX, tCY) & " Z" after tData
   end if
   return tData
end __revOXTIDESVGCurves

-- The path data of the arc of pAngle degrees (1 to 360) of the ellipse
-- centred on pCX,pCY with the radii pRX and pRY, from pStart degrees,
-- counterclockwise from 3 o'clock, as the engine draws it
-- (add_legacy_arc): a move to its first point, then a cubic for each part
-- up to the next multiple of 90 degrees, with its control points along
-- the tangents 4/3 tan(a/4) of the radius from its ends for a part of a
-- degrees
private function __revOXTIDESVGArc pCX, pCY, pRX, pRY, pStart, pAngle
   local tFrom, tTo, tDelta, tK, tHK, tVK, tCA, tSA, tCB, tSB, tData
   put pStart mod 360 into tFrom
   put " M" & __revOXTIDESVGPoint(pCX + pRX * cos(pi * tFrom / 180), pCY - pRY * sin(pi * tFrom / 180)) into tData
   repeat while pAngle > 0
      put min(90 - tFrom mod 90, pAngle) into tDelta
      put tFrom + tDelta into tTo
      put 4 / 3 * tan(pi * tDelta / 720) into tK
      put pRX * tK into tHK
      put pRY * tK into tVK
      put cos(pi * tFrom / 180) into tCA
      put sin(pi * tFrom / 180) into tSA
      put cos(pi * tTo / 180) into tCB
      put sin(pi * tTo / 180) into tSB
      put " C" & __revOXTIDESVGPoint(pCX + pRX * tCA - tHK * tSA, pCY - pRY * tSA - tVK * tCA) && \
            __revOXTIDESVGPoint(pCX + pRX * tCB + tHK * tSB, pCY - pRY * tSB + tVK * tCB) && \
            __revOXTIDESVGPoint(pCX + pRX * tCB, pCY - pRY * tSB) after tData
      subtract tDelta from pAngle
      put tTo into tFrom
   end repeat
   return tData
end __revOXTIDESVGArc

-- A point of a path's data: pX,pY to the hundredth
private function __revOXTIDESVGPoint pX, pY
   return round(pX, 2) & "," & round(pY, 2)
end __revOXTIDESVGPoint

-- The path data of the points pRun (a point a line): from the first to
-- each in turn, and closed (Z) when pClosed or when the last is the first
-- again, which is then left out
private function __revOXTIDESVGRun pRun, pClosed
   local tCount, tData, i
   put the number of lines of pRun into tCount
   if tCount is 0 then return empty
   if tCount > 1 and line tCount of pRun is line 1 of pRun then
      put true into pClosed
      subtract 1 from tCount
   end if
   repeat with i = 1 to tCount
      if i is 1 then
         put " M" & line i of pRun after tData
      else
         put " L" & line i of pRun after tData
      end if
   end repeat
   if pClosed then put " Z" after tData
   return tData
end __revOXTIDESVGRun

-- A colour of an object (as r,g,b, #rrggbb or a name) as SVG writes it;
-- pDefault (r,g,b) when it is empty
private function __revOXTIDESVGColor pColor, pDefault
   local tRGB
   if pColor is empty then put pDefault into pColor
   if char 1 of pColor is "#" then return pColor
   if the number of items of pColor >= 3 then return "rgb(" & item 1 to 3 of pColor & ")"
   put oxtIDENamedColorToRGB(pColor) into tRGB
   if the number of items of tRGB >= 3 then return "rgb(" & item 1 to 3 of tRGB & ")"
   return pColor
end __revOXTIDESVGColor

on ideCorePropertyInspectorRefreshPropertyLabels
   oxtIDESetPreference "idePropertyInspector_labels", the cLanguageNames of cd 1 of stack "revPreferences"
end ideCorePropertyInspectorRefreshPropertyLabels

##################################################
#
#          GEOMETRY
#
##################################################

on oxtIDESetGeometry pObject, pProperty, pGeometryArray
   oxtSetGeometryObject pObject
   repeat for each key tKey in pGeometryArray["geometry"]
      oxtSetGeometry tKey, pGeometryArray["geometry"][tKey]
   end repeat
   oxtClearExtraGeometrySettings
end oxtIDESetGeometry

function oxtIDEGetGeometry pObject, pProperty
   local tValue

   oxtSetGeometryObject pObject
   put pObject into tValue["object"]
   put oxtGetGeometry() into tValue["geometry"]
   return tValue
end oxtIDEGetGeometry

##################################################
#
#          Message box utilities
#
##################################################

private function __publicScriptHandlers pObject
   local tScript, tHandlers
   repeat while pObject is not empty
   try
         put the script of pObject & return after tScript
         put the owner of pObject into pObject
   catch tError
         exit repeat
   end try
   end repeat
   
   if tScript is empty then
      return empty
   end if
   
   repeat for each line tLine in tScript
      if token 1 of tLine is among the items of "on,command" then
         put "M" && token 2 of tLine & return after tHandlers
      else if token 1 of tLine is "function" then
         put "F" && token 2 of tLine & return after tHandlers
      end if
   end repeat
   delete the last char of tHandlers
   return tHandlers
end __publicScriptHandlers

-- OXT-Beyond: the name that the handler which pName calls is written with. A
-- script can give its handlers other names (alias "rev*" for "oxt*"), which
-- pHandlers, the effective revAvailableHandlers of pObject, does not have
private function __HandlerNamed pObject, pName, pHandlers
   if pHandlers contains (space & pName & space) or \
         pName is among the lines of the commandNames then
      return pName
   end if
   local tDescriptions, tCount
   put the effective revScriptDescription of pObject into tDescriptions
   repeat with tCount = 1 to the number of elements of tDescriptions
      get tDescriptions[tCount]["description"]["aliases"][pName]
      if it is not empty then
         return it
      end if
   end repeat
   return pName
end __HandlerNamed

private command __TryToAutocompleteScript pObject, pScript, @rNewScript
   if pObject is empty then
      return empty
   end if
   
   local tHandlerList, tDevelopment
   -- OXT-Beyond: it is "development command line" in the IDE's tests, which
   -- took the other branch
   put word 1 of the environment is "development" into tDevelopment
   if tDevelopment then
      put the effective revAvailableHandlers of pObject into tHandlerList
   else
      -- implementation for testing purposes
      put __publicScriptHandlers(pObject) into tHandlerList
   end if
   -- revAvailableHandlers returns a list of handlers in the form
   -- <handlerType>  <handlerName> <startLine> <endLine>
   -- Check to see if any handler in the message path matches the executed script
   
   local tTargetHandler, tIsPutOrGet
   put token 1 of pScript into tTargetHandler
   put false into tIsPutOrGet
   if tTargetHandler is among the items of "put,get" then
      put true into tIsPutOrGet
      if token 2 of pScript is "the" then
         put token 3 of pScript into tTargetHandler
      else
         put token 2 of pScript into tTargetHandler
      end if
   else if tDevelopment then
      put __HandlerNamed(pObject, tTargetHandler, tHandlerList) into tTargetHandler
   end if
   
   local tDoScript, tFound
   put false into tFound
   put pScript into tDoScript
   repeat for each line tLine in tHandlerList
      local tHandlerName, tHandlerType
      put segment 1 of tLine into tHandlerType
      put segment 2 of tLine into tHandlerName
      if tHandlerName is not tTargetHandler then
         next repeat
      end if
      
      local tParams
      if not tIsPutOrGet and tHandlerType is "M" then
         -- If this is a command that matches, just send the message
         put pScript into tDoScript
         put true into tFound
         exit repeat
      else if tHandlerType is "F" then
         -- otherwise this is a function that matches
         if tIsPutOrGet then
            put pScript into tDoScript
         else
            -- autocomplete the 'put' if necessary
            put "put" && pScript into tDoScript
         end if
         put true into tFound
         exit repeat
      end if
   end repeat

   put tDoScript into rNewScript
   return tFound
end __TryToAutocompleteScript

command ideExecuteScript pScript, pObject, pDebugMode, @rValidScript
   local tDefaultStack
   put the defaultStack into tDefaultStack
   
   if pScript is empty then exit ideExecuteScript
   
   if pObject is empty then
      put the long id of this card of the defaultStack into pObject
   else 
      set the defaultStack to the short name of ideStackOfObject(pObject)
   end if
   
   -- Need to target 'this card' if a stack is selected
   if word 1 of pObject is "stack" then
      put the long id of this card of pObject into pObject
   end if
   
   -- check if word 1 of pScript is a handler in the intelligence object's script or the default stack's script
   local tScript, tValidScript, tCompileError, tOriginalCompileError
   ideCompileCheck pScript
   put the result into tOriginalCompileError
   
   __TryToAutocompleteScript pObject, pScript, tScript
   -- If we found a handler already, just execute the script
   if the result is true then
      ideCompileCheck tScript
      put the result into tCompileError
      if tCompileError is empty then
         put tScript into tValidScript
      end if
   end if
   
   # Try executing as a command
   if tValidScript is empty and \ 
         word 1 of tScript is among the lines of the commandNames then
      ideCompileCheck tScript
      put the result into tCompileError
      if tCompileError is empty then
         put tScript into tValidScript
      end if
   end if
   
   --deals with the put command, if the put command cannot be executed as is then:
   --the message box will attempt to auto complete the typing of a name of an object property and the contents of that property into the results area
   --where the intelligence object has been set in the preferences (currently selected object or the object directly underneath the mouse) ;s
   lock screen
   
   if tValidScript is empty and not (token 1 of tScript is "get") then
      # Try executing as a function or property
      local tTryProperty
      
      # Build the string so that it starts with "put the"
      if not (token 1 of tScript is "the") then
         put "the" && tScript into tTryProperty 
      else
         put tScript into tTryProperty
      end if
      if not (token 1 of tTryProperty is "put ") then
         put "put " before tTryProperty 
      end if
      
      set the wholeMatches to true
      local tIsProperty, tToken
      put word 3 of tTryProperty into tToken
      put tToken is among the lines of the propertyNames into tIsProperty
      
      # Try as a function or global property
      if tIsProperty or tToken is among the lines of the functionNames then
         ideCompileCheck tTryProperty
         put the result into tCompileError
         if tCompileError is empty then
            put tTryProperty into tValidScript
         end if
      end if
      
      # If it wasn't valid as an object property of the intelligence object
      # then try as an object property of the intelligence object
      if tValidScript is empty and tIsProperty and pObject is not empty then
         ideCompileCheck tTryProperty && "of" && pObject
         put the result into tCompileError
         if tCompileError is empty then
            local tName
            # pIntelligence object may be a bad reference or no longer exist
            try
               put the name of pObject into tName
            catch tError
            end try
            if tError is empty then
               put tTryProperty && "of" && tName into tValidScript
            end if
         end if
      end if
      
      ## If not a function, global property or object property then
      ## try as a boolean expression
      if tValidScript is empty then     
      local tBooleanExpression
      # Build the string so that it starts with "put"
         put "put" && tScript into tBooleanExpression 
         ideCompileCheck tBooleanExpression
         put the result into tCompileError
         if tCompileError is empty then
            put tBooleanExpression into tValidScript
         end if
      end if
   end if
   
   if tValidScript is empty then
      if tOriginalCompileError is not empty then
         return tOriginalCompileError for error
      else
         put pScript into tValidScript
      end if
   end if
   unlock screen
   
   local tResult
   put tValidScript into rValidScript
   ideDoMessage tValidScript, pDebugMode, pObject
   put the result into tResult
   set the defaultStack to tDefaultStack
   return tResult for value
end ideExecuteScript

/** 
Attempts to compile the target script

The result: If the compilation fails, the result is set to the description of the compile error
**/
on ideCompileCheck pScript
   local tCompileTest, tCompileResult
   --checks to see if the message compiles
   lock messages
   create script only stack "ideCompilationTest"
   put "on compileTest" & cr & pScript & cr & "end compileTest" into tCompileTest
   set the script of stack "ideCompilationTest" to tCompileTest
   put the result into tCompileResult
   delete stack "ideCompilationTest"
   unlock messages
   repeat for each line tError in tCompileResult
      if item 2 of tError is not 0 then
         return tError
      end if
   end repeat

   return empty
end ideCompileCheck

function ideIsDebugging
   return oxtTopMostScriptEditor("debug") is not empty
end ideIsDebugging

private command __removeMessageBoxFromDebugContexts @xContexts
   local tTarget
   put the long id of the target into tTarget
   local tFirst, tLast, tCount, tObject
   put 1 into tFirst
   put 0 into tLast
   repeat for each line tLine in xContexts
      add 1 to tCount
      put item 2 of tLine into tObject
      if tObject is not empty then
         put the long id of tObject into tObject
      end if
      -- Message box execution always begins with 'returnInField' from the target
      if item 3 of tLine is "returnInField" and \ 
            tObject is tTarget then
         put tCount into tLast
      end if
   end repeat
   
   delete line tFirst to tLast of xContexts
end __removeMessageBoxFromDebugContexts

function ideDeclaredGlobalVariables
   -- Return globals without 'each' or any of the env vars
   local tGlobals
   put the globals into tGlobals
   replace comma with return in tGlobals
   filter tGlobals without "$*"
   filter tGlobals without "each"
   return tGlobals
end ideDeclaredGlobalVariables

command ideDoMessage pScript, pDebugMode, pObject
   local tScriptError, tGlobals
   put ideDeclaredGlobalVariables() into tGlobals
   replace return with comma in tGlobals
   put "global" && tGlobals & return before pScript
   
   try
      if pDebugMode then
         local tContext, tScriptEditor
         put oxtTopMostScriptEditor("debug") into tScriptEditor
         -- Ensure a user-selected debug context in the script editor is the first
         -- option for execution context in the message box
         if tScriptEditor is not empty then
            dispatch function "seGetSelectedDebugContext" to tScriptEditor
            put the result into tContext
         end if
         -- Otherwise, remove the chain of message box execution contexts
         -- from the list, and take the next one.
         if tContext is empty then
            local tContexts
            put oxtDebuggerContexts() into tContexts
            __removeMessageBoxFromDebugContexts tContexts
            put line 1 of tContexts into tContext
         end if
         local tResult
         oxtDebuggerDo pScript, tContext
         put the result into tResult
         put line 2 to -1 of tResult into tScriptError
         put line 1 of tResult into tResult
         
      else
         if pObject is empty then
            put the long id of this card of this stack into pObject
         end if
         send script pScript to pObject
      end if
   catch tScriptError
   end try
   
   return tScriptError
end ideDoMessage

private function menuitemEscape pItem, pFirst
   -- MW-2011-04-08: [[ Bug 9496 ]] Make sure we escape '!!' properly.
   replace "!" with "!!" in pItem
   replace "&" with "&&" in pItem
   replace "(" with "((" in pItem
   return pItem
end menuitemEscape

private function shouldShow pType, pFilter
   if pFilter is empty then return true
   return pType is among the items of pFilter
end shouldShow

function oxtIDEObjectSelectionMenu pTargetObjects, pTypeFilter
   local tStack, tDefaultStack
   local tStacks,tCards,tControls,tStackList
   local tNumControls, tNumCards
   local tCheck, tControlsArray
   local tList,tControlsList
   
   if pTargetObjects is not empty then
      put ideStackOfObject(line 1 of pTargetObjects) into tStack
   else
      put the long id of the topStack into tStack
   end if
   put the defaultStack into tDefaultStack
   
   # Generate the inspect 
   set the defaultStack to tStack
   put the num of controls into tNumControls
   if tNumControls > 1000 then 
      put tab & "(Too many controls to display" && "[" & tNumControls & "]" after tControls
   else
      repeat with i = 1 to tNumControls
         local tLongID, tType
         put the long id control i into tLongID
         put word 1 of tLongID into tType
         if not shouldShow(tType, pTypeFilter) then
            next repeat
         end if
         if tLongID is among the lines of pTargetObjects 
         then put "!c" into tCheck
         else put "!n" into tCheck
         put tCheck & tab & menuitemEscape(the name of control i, false) && "[" & i & "]" & "/|" & tLongID & cr after tControls
      end repeat
      delete last char of tControls
      set the itemDel to tab
      sort lines of tControls numeric by item 2 of each
      if the number of lines in tControls > 20 then
         repeat for each line l in tControls -- sort into individual object types
            put tab & tab & l & cr after tControlsArray[word 2 of l]
         end repeat
         put keys(tControlsArray) into tList
         sort lines of tList
         repeat for each line l in tList
            delete last char of tControlsArray[l] -- trailing return in each element
            put tab & l & "s" & cr & tControlsArray[l] & cr after tControlsList
         end repeat
      end if
   end if
   
   if shouldShow("card", pTypeFilter) then
      put empty into tCards
      put the num of cards in this stack into tNumCards
      repeat with i = 1 to tNumCards
         put the long id of cd i into tLongID
         if tLongID is among the lines of pTargetObjects
         then put "!c" into tCheck
         else put "!n" into tCheck
         put tCheck & tab & tab & menuitemEscape(the short name of card i, false) && "[" & i & "]" & "/|" & tLongID & cr after tCards
      end repeat
      delete last char of tCards
      sort lines of tCards by item 2 of each
      
      put tab & "Card" & cr before tCards
   end if
   set the defaultStack to tDefaultStack
   
   if shouldShow("stack", pTypeFilter) then
      local tMainstack
      repeat for each line tMainStack in the mainstacks
         local tSubstacks
         put the substacks of stack tMainstack into tSubstacks
         if tStackList is not empty then
            put return after tStackList
         end if
         put tMainstack after tStackList
         if tSubstacks is not empty then
            put return & tSubstacks after tStackList
         end if
      end repeat
      
      global gRevShowStacks
      if not gREVShowStacks then 
         put oxtFilterStacksList(tStackList) into tStackList
      end if
      put empty into tStacks
      repeat for each line l in tStackList
         put the long id of stack l into tLongID
         if tLongID is among the lines of pTargetObjects
         then put "!c" into tCheck
         else put "!n" into tCheck
         put tCheck & tab & tab & menuitemEscape(l, false) & "/|" & tLongID & cr after tStacks
      end repeat
      delete last char of tStacks
      sort lines of tStacks by item 2 of each
      if tStacks is empty then put "(" & tab & "Stack" into tStacks
      else put tab & "Stack" & cr before tStacks
   end if
   
   local tMenu
   if the number of lines in tControls > 20 then 
      replace cr with cr & tab & tab in tCards
      replace cr with cr & tab & tab in tStacks
      put tControlsList into tMenu
   else if tControls is not empty then
      put tControls & cr into tMenu  
   end if
   
   if tCards is not empty then
      put tab & "-" & cr & tCards & cr after tMenu
   end if
   
   if tStacks is not empty then
      put tab & "-" & cr & tStacks & cr after tMenu
   end if
   
   delete the last char of tMenu
   return tMenu
end oxtIDEObjectSelectionMenu

# OK-2007-07-06 : Reworked recent paths system
command oxtUpdateRecentFiles pStack
   if there is no stack pStack then
      exit oxtUpdateRecentFiles
   end if

   if oxtIDEStackNameIsIDEStack(pStack) then
      exit oxtUpdateRecentFiles
   end if

   if the effective filename of stack pStack is empty then
      exit oxtUpdateRecentFiles
   end if

   oxtIDEAddRecentStack the effective filename of stack pStack
end oxtUpdateRecentFiles

/*
Returns the number of lines in the script of an object
If  the object is on a password protected stack "pwd" is returned
*/
function oxtIDEObjectScriptLines pObject
   local tScriptLines
   try
      put the number of lines in the script of pObject into tScriptLines      
   catch pError
      put "pwd" into tScriptLines
   end try
   return tScriptLines
end oxtIDEObjectScriptLines

/* 
Returns true if the object is currently open, i.e. determines
- if the object is a stack, whether the mode is not 0
- if the object is a card, whether it is the current card of an open stack
- if the object is a control, whether it is on the current card of an open stack
*/
function oxtIDEObjectIsOpen pLongID
   local tStack
   put oxtIDEStackOfObject(pLongID) into tStack
   
   if the mode of tStack is 0 then
      return false
   end if
   
   if word 1 of pLongID is "stack" then
      return true
   end if
   
   local tCard
   put oxtIDECardOfObject(pLongID) into tCard
   
   if tCard is not the long id of this card of tStack then
      return false
   end if
   
   if word 1 of pLongID is "card" then
      return true
   end if
   
   return exists(pLongID)
end oxtIDEObjectIsOpen

constant kExtensionErrorCode = 863
constant kExternalHandlerErrorCode = 634
/**
Returns the error description associated with the given 
error code.

pType : either "compilation", "execution" or "warning"
pCode : the id of the error as returned by the engine.
Returns : The description of the specified error. 

>*Note:* if <pType> is "warning", this function will currently return 
empty.
*/
function oxtIDELookupError pType, pError
   local tCode
   put item 1 of line 1 of pError into tCode
   if pType is "compilation" then
      return line tCode of the scriptParsingErrors
   else if pType is "execution" then
      if tCode is kExtensionErrorCode then
         local tLine, tFile, tDesc
         put item 4 to -1 of line 2 of pError into tDesc
         put item 4 to -1 of line 3 of pError into tFile
         put item 4 to -1 of line 4 of pError into tLine
         return merge("LCB Error in file [[tFile]] at line [[tLine]]: [[tDesc]]")
      else if tCode is kExternalHandlerErrorCode then
         return "External handler execution error:" && item 4 to -1 of line 1 of pError
      end if
      
      if tCode is an integer then
         get line tCode of the scriptExecutionErrors
         if it is not empty then
            return it
         end if
      end if
      return tCode
   else if pType is "warning" then
      return empty
   end if
end oxtIDELookupError

function oxtIDEExternalsMapping
   dispatch function "oxtSBExternalsMapping" to stack "revSBLibrary"
   return the result
end oxtIDEExternalsMapping

function oxtIDEDatabaseDriversMapping
   dispatch function "oxtSBDatabaseDriversMapping" to stack "revSBLibrary"
   return the result
end oxtIDEDatabaseDriversMapping

----------------------------------------------------------------
-- Dependency management functions
----------------------------------------------------------------

/**
Summary: Compute whether derived files are up-to-date

Syntax: oxtIDEIsFilesetStale(pInputs, pOutputs, pRecursive, rError)

Parameters:
pInputs: A numerically-keyed array of filenames, or a filename
pOutputs: A numerically-keyed array of filenames, or a filename
pRecursive: True if folders should be checked recursively
rError: Set to a string describing an error, if necessary.

Description:
Checks whether the <pOutputs> are up-to-date relative to the
<pInputs>, by checking the modification times on the files.  Returns
true if any of the <pInputs> are newer than any of the <pOutputs>, or
if any of the <pOutputs> are missing.  Returns false if all of the
<pOutputs> are up-to-date.

If an error occurs, returns empty and sets <rError> to a descriptive
string.

The <pInputs> and the <pOutputs> are file sets, and can either be a
single filename as a string, or a numerically-keyed array of filenames.
It is an error for either file set is an array with non-numeric keys, or
for any filename to be the empty string.

If either file set is empty, the return value is true.  It is an error
for any of the input filenames to be missing.

If <pRecursive> is true, any filename in the <pInputs> or <pOutputs>
that is a directory is scanned recursively and its files are added to
the fileset.  If <pRecursive> is false, it is an error for either file
set to contain directories.
*/
function oxtIDEIsFilesetStale pInputs, pOutputs, pRecursive, @rError
   local tError
   try
      if pRecursive is empty then
         put false into pRecursive
      end if
   
      -- Make sure both filesets are non-empty arrays
      local tInputs, tOutputs
      put __CheckFileset(pInputs) into tInputs
      put __CheckFileset(pOutputs) into tOutputs
      if (tInputs is false) or (tOutputs is false) then
         return false -- consider everything to be up-to-date
      end if
   
      -- Gather dates from each fileset
      local tInputTimes, tOutputTimes
      put __ScanFilesetMTimes(tOutputs, pRecursive, true) into tOutputTimes
      if (tOutputTimes is false) then
         return true -- an output file is missing, so update is required
      end if
   
      put __ScanFilesetMTimes(tInputs, pRecursive, false) into tInputTimes
   
      if (tInputTimes is not an array or tOutputTimes is not an array) then
         throw "This should never happen"
      end if
      
      if tOutputTimes["min"] is empty then
         return false
      end if
      
      return tInputTimes["max"] > tOutputTimes["min"]
   catch tError
      put tError into rError
      return empty
   end try
end oxtIDEIsFilesetStale

-- Converts pFileset to an array of at least one element and returns it.
-- Return false if pFileset is an empty array or the empty string.
function __CheckFileset pFileset
   if pFileset is an array then
      if the number of elements in pFileset is 0 then
         return false
      else
         return pFileset
      end if
   end if

   local tFileset
   if pFileset is empty then
      return false
   else
      put pFileset into tFileset[1]
      return tFileset
   end if
end __CheckFileset

-- Scan pFileset, returning the minimum and maximum modification
-- times found as an array with "min" and "max" keys.
--
-- If pRecursive is true, scan directories in pFileset for the
-- modification times of each file they contain; otherwise,
-- encountering a directory is an error.
--
-- If pAllowMissing is true, return false on encountering a missing
-- file; otherwise, it is an error for pFileset to contain a
-- missing file.
private function __ScanFilesetMTimes pFileset, pRecursive, pAllowMissing
   local tResult
   put empty into tResult["min"]
   put 0 into tResult["max"]

   if pFileset is not an array then
      throw "Fileset is not an array"
   end if

   local tFilename
   repeat for each element tFilename in pFileset
      if not __ScanFileMTime(tFilename, pRecursive, pAllowMissing, \
            tResult["min"], tResult["max"]) then
         return false
      end if
   end repeat
   
   return tResult
end __ScanFilesetMTimes

private function __ScanFileMTime pFilename, pRecursive, pAllowMissing, \
      @xMin, @xMax
   
   local tDirname, tBasename
   
   set the itemdelimiter to slash
   put item 1 to -2 of pFilename into tDirname
   put item -1 of pFilename into tBasename
   if tDirname is empty then
      put "." into tDirname
   end if
   
   if tBasename is empty then
      throw "Failed to check modification time: invalid filename" && pFilename
   end if
   
   -- Regular file
   local tMTime
   if there is a file pFilename then
      put oxtIDELastModifiedTimeOfFile(tDirname, tBasename) into tMTime
      if tMTime is empty then
         throw "Failed to check modification time for file" && pFilename
      end if
      if xMin is empty or tMTime < xMin then
         put tMTime into xMin
      end if
      if tMTime > xMax then
         put tMTime into xMax
      end if
      return true
   end if
   
   -- Directory
   local tContents, tInnerFilename
   if there is a folder pFilename then
      if pRecursive then
         
         -- List directory contents
         oxtIDEPushDefaultFolder pFilename
         if the result is not empty then
            throw "Failed to set default folder" && pFilename
         end if
         
         put files() & return & folders() into tContents
         filter tContents without ".."
         filter tContents without empty
         
         oxtIDEPopDefaultFolder pFilename
         if the result is not empty then
            throw "Failed to set default folder" && pFilename
         end if
         
         if tContents is empty then
            return true
         end if
         
         -- Recursively scan files & folders
         repeat for each line tInnerFilename in tContents
            put pFilename & slash before tInnerFilename
            if not __ScanFileMTime(tInnerFilename, pRecursive, pAllowMissing, xMin, xMax) then
               return false
            end if
         end repeat
         
         return true
      else
         throw "Failed to check modification time: unexpected folder" && pFilename
      end if
   end if
   
   -- Missing
   if pAllowMissing then
      return false
   else
      throw "Failed to check modification time: missing file" && pFilename
   end if
end __ScanFileMTime

private command __removeByteOrderMark @xData
   if byte 1 of xData is numToByte(0xef) and \
         byte 2 of xData is numToByte(0xbb) and \
         byte 3 of xData is numToByte(0xbf) then
      delete byte 1 to 3 of xData
   end if
end __removeByteOrderMark

function oxtIDEUTF8FileContents pFile
   local tContents
   put url("binfile:" & pFile) into tContents
   
   -- Remove byte-order mark if there is one
   __removeByteOrderMark tContents
   
   return textDecode(tContents, "utf-8")
end oxtIDEUTF8FileContents

command oxtIDESetUTF8FileContents pFile, pContents
   put textEncode(pContents, "utf-8") into url("binfile:" & pFile)
end oxtIDESetUTF8FileContents

/**

Determine if a list of objects are selectable using
the select command

Parameters:
pObjects (String): A return delimited list of object references

Description:
Returns true if all objects exist, are on an editable open stack and
have the same owner.

Returns: True if the objects can be selected

*/

function oxtIDEObjectsAreSelectable pObjects
   local tOwner, tObject
   split pObjects by return
   
   if there is a pObjects[1] then
      put the long owner of pObjects[1] into tOwner
   else
      return false
   end if
   
   if word 1 of tOwner is among the words of "group bkgnd background" then
      if not the selectGroupedControls or not the selectGroupedControls of tOwner then
         return false
      end if
   end if
   
   repeat for each element tObject in pObjects
      
      if there is not a tObject then
         return false
      end if
      
      local tStack
      put oxtIDEStackOfObject(tObject) into tStack
      if the mode of tStack is not 1 then
         return false
      end if
      
      if the long owner of tObject is not tOwner then
         return false
      end if
      
      if word 1 of tObject is not among the words of "card stack" then
         if oxtIDECardOfObject(tObject) is not the long id of this card of tStack then
            return false
         end if
      end if
   end repeat
   
   return true
end oxtIDEObjectsAreSelectable

on oxtIDEFindMoreWidgets
   lock screen
   oxtIDEOpenPalette "extension manager"
   send "showExtensionStore" to \ 
         stack oxtIDEPaletteToStackName("extension manager")
   unlock screen
end oxtIDEFindMoreWidgets

command ideShowUpgradeOptions
   -- OXT-Beyond: the "OpenXTalk" pill of the menubar's toolbar opens the
   -- OpenXTalk forum. It was LiveCode's "upgrade" button: it fetched
   -- http://google.com/ to see whether there was a connection, then
   -- opened LiveCode Ltd's page for its paid Community Plus edition, in
   -- the Start Center (not installed since 0.2.7-rc.6.12) or the browser
   if ideShouldShowUpgradeOptions() then
      launch url oxtEnvironmentEditionProperty("upgrade_url")
   end if
end ideShowUpgradeOptions

function ideShouldShowUpgradeOptions
   return \
         oxtEnvironmentEditionProperty("upgrade_mini_url") is not empty \
         and oxtEnvironmentEditionProperty("upgrade_edition") is not empty
end ideShouldShowUpgradeOptions

on ideDesktopChanged
   ideSetWindowBoundingRect
end ideDesktopChanged

/**

Update the window bounding rect for the current IDE palette layout

*/

command ideSetWindowBoundingRect
   local tMenuBar
   put oxtIDEPaletteToStackName("menubar") into tMenuBar
   
   local tTools
   put oxtIDEPaletteToStackName("tools") into tTools
   
   local tToolsSlop
   put the width of stack tTools + 50 into tToolsSlop
   
   local tWindowRect
   put oxtIDEStackScreenRect(tMenuBar, true) into tWindowRect
   if tWindowRect is not empty then
      if the screen of stack tTools is the screen of stack tMenubar then
         if the right of stack tTools < (item 1 of tWindowRect + tToolsSlop) then 
            put the right of stack tTools + 5 into item 1 of tWindowRect
         else if the left of stack tTools > (item 3 of tWindowRect - tToolsSlop) then
            put the left of stack tTools - 5 into item 3 of tWindowRect
         end if
      end if
      
      -- revMenubar may not be visible on macOS with text and icons off
      if the visible of stack tMenubar then
         put the bottom of stack tMenuBar + 5 into item 2 of tWindowRect
      end if
      set the windowBoundingRect to tWindowRect
   end if
end ideSetWindowBoundingRect

function tMakeObjTextSmaller tThisObject
   local tCurSize
   -- makes text of selected object smaller (text menu > size > smaller)
   put the textSize of tThisObject into tCurSize
   if not (isNumber(tCurSize)) then put "14" into tCurSize
   subtract 2 from tCurSize
   if tCurSize <1 then put 1 into tCurSize
   return tCurSize
end tMakeObjTextSmaller

function tMakeObjTextBigger tThisObject
   local tCurSize
   -- makes text of selected object bigger (text menu > size > bigger)
   put the textSize of tThisObject into tCurSize
   if not (isNumber(tCurSize)) then put "14" into tCurSize
   add 2 to tCurSize
   return tCurSize
end tMakeObjTextBigger

function tNameNewStack tStackID
   local tExistsAlready
   local tResponse
   local tRandomName
   put false into tExistsAlready
   -- clean up stack name
   if word 1 of tStackID is "stack" then delete word 1 of tStackID
   replace "'" with "" in tStackID
   replace QUOTE with "" in tStackID
   put tRandName() into tRandomName
   put ("Stack_" & tRandomName) into tRandomName
   if the last char of tRandomName is "_" then delete last char of tRandomName
   ask "<b>Please rename this stack</b><BR><br>Old name: " & tStackID & "<br><br>" & "New name: " with tRandomName
   put it into tResponse
   if there is a stack (tResponse) then put true into tExistsAlready
   if tResponse is empty or tResponse is "cancel" or tResponse is tStackID or (tExistsAlready is true) then
      -- not acceptable. We ask again
      Answer "You need to pick a unique stack name."
      send tNameNewStack(tStackID) to me in 10 ticks
   else
      set the title of stack (tStackID) to it
      set the name of stack (tStackID) to it
   end if 
end tNameNewStack

function tRandName
   local tRandNames
   local tOldDelim
   local tRandTotals
   local tSecs
   local tDateForm
   put the itemdelimiter into tOldDelim
   set the itemdelimiter to ","
   put "" into tDateForm
   if the cRenameWithDateStamp of stack "revPreferences" is true then
      put the seconds into tSecs
      convert tSecs to dateItems
      put item 3 of tSecs into tDateForm -- Day
      put "_" & item 2 of tSecs after tDateForm -- Month
      put "_" & item 1 of tSecs & "_" after tDateForm -- Year
   end if
   --
   put "" into tRandNames
   if the cRenameWithRandChars of stack "revPreferences" is true then
      put "BSDs,Bern,Bret,Clay,Cote,Dare,East,Edna,Eris,Etna,Evan,Giza,Grus,Head,Irma,Jess,Juno,Kern,Lily,Lulu,Moss,Oahu,Roeg,STOL,Suva,Togo,Wasp,Watt,Webb,Yule,aced,ares,auto,beak,boat,bode,bold,bosh,bugs,burs,cape,cord,dabs,dams,dots,ease,else,ergs,excl,feud,flag,frat,from,geez,glow,gnus,gunk,hats,haws,hurl,iffy,imps,jeer,join,junk,just,lash,lees,lent,lint,lorn,loth,mean,mite,moth,nite,nose,pace,pant,pays,pine,pray,rate,root,rosy,scar,shim,side,sots,spit,spot,sulk,swan,teak,tell,thud,urea,wary,wive,yack" into tRandNames
      put the number of items in tRandNames into tRandTotals
      -- reusing var names here
      put random(tRandTotals) into tRandTotals
      put item tRandTotals of tRandNames into tRandNames
      put the number of chars in tRandNames into tRandTotals
      put random(tRandTotals) into tRandTotals
      put random(9) into char tRandTotals of tRandNames
   end if
   put tDateForm & tRandNames into tRandNames
   set the itemdelimiter to tOldDelim
   if the last char of tRandNames is "_" then delete last char of tRandNames
   return tRandNames
end tRandName


function fixthemebtn tid tStackName
   local tDarkGrey, tLightGrey, tDefaultBtnColour, tMacBtnCol
   -- support theming of btns (to make up for shortcoming of engine)
   -- tperry 13-09-2025
   put "50,50,50" into tDarkGrey-- very dark grey
   put "225,225,255" into tLightGrey-- very light grey
   put "48,113,250" into tDefaultBtnColour -- MacOS blue default colour
   put "86,84,93" into tMacBtnCol -- MacOS dark background for button
   
   if the cUseThemeDark of stack "revPreferences" is true then
      -- dark mode
      if there is a btn tid of stack tStackName then
         set the foregroundColor of btn id tID of stack tStackName to "black" -- black text
         if the platform contains "mac" then
            if the height of btn id tID of stack tStackName <50 then 
               set the backgroundColor of btn id tID of stack tStackName to tMacBtnCol
               set the style of btn id tID of stack tStackName to "roundRect"
               set the borderWidth of btn id tID of stack tStackName to 0
               set the foregroundColor of btn id tID of stack tStackName to "white"
               if the default of btn id tID of stack tStackName is true then set the backgroundColor of btn id tID of stack tStackName to tDefaultBtnColour
            end if
         else
            -- not mac, but dark mode on another platform
            if the height of btn id tID of stack tStackName <50 then 
               set the backgroundColor of btn id tID of stack tStackName to ""
               set the style of btn id tID of stack tStackName to "roundRect"
               set the borderWidth of btn id tID of stack tStackName to 0
               set the foregroundColor of btn id tID of stack tStackName to ""
            end if
         end if
      else
         -- light mode
         
         set the foregroundColor of btn id tID of stack tStackName to ""
         set the backgroundColor of btn id tID of stack tStackName to ""
         if the height of btn id tID of stack tStackName <40 then set the borderWidth of btn id tID of stack tStackName to 2
         if the height of btn id tID of stack tStackName <40 then set the style of btn id tID of stack tStackName to "standard"
         
      end if
   end if
end fixthemebtn

on generateThumbOfStack
   local myThumbFolder, myStackFilename, myStackExtension, myStackShortFilename
   try
      put specialFolderPath("Documents") & slash & "OXTRecentStacks" into myThumbFolder
      create folder myThumbFolder
      put the long name of the topStack into myStackFilename
      replace QUOTE with "" in myStackFilename
      set the itemdelimiter to "."
      put the last item of myStackFilename into myStackExtension
      replace "livecode" with "png" in myStackExtension
      replace "oxtstack" with "png" in myStackExtension
      replace "rev" with "png" in myStackExtension
      --
      put myStackExtension into the last item of myStackFilename
      set the itemdelimiter to slash
      put the last item of myStackFilename into myStackShortFilename
      set the itemdelimiter to ","
      --
      export snapshot from card 1 of the topstack to file myThumbFolder & slash & myStackShortFilename as png
   catch e
   end try
end generateThumbOfStack
