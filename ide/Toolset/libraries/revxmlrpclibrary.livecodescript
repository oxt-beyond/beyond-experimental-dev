script "revxmlrpclibrary"
-- Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
-- (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
-- Seth Morrow (2026); its Git history and CHANGELOG.md say what changed.

-- The names the handlers of this library had before go on working
alias "rev*" for "oxt*"

on extensionInitialize
   if the target is me then
      insert the script of me into back
   end if
end extensionInitialize

on extensionFinalize
   if the target is me then
      remove the script of me from back
   end if
end extensionFinalize

----- LiveCode XML-RPC library ------

/*
* Version history :
* -----------------
* 
* Date      Who  Version  Comments
* --------  ---  -------  ------------------------------------------------------------------
* 20040516  js   2.3a3    first alpha version of the library
* 20040615  js   2.3a4    fixed a few issues upon code review
* 20040802  js   2.3b2    fixed a few issues ; improved error checking
*                         added GetHost, GetPort, GetPath, GetProtocol, GetMethod, GetSocket,
*                               GetResponse, GetRequest, GetHeaders functions
*                         added SetPort, DeleteDocument and DeleteAllDocuments handlers
* 20040803  js   2.3b2    added Documents function
* 20110523 mw 4.6.1-dp-1    changed Revolution to LiveCode
* 
*/

constant kXMLRPC_SimpleTypes = "base64,boolean,dateTime.iso8601,double,i4,int,string"
constant kXMLRPC_ComplexTypes = "array,struct"
constant kXMLRPC_DefaultHost = "localhost"
constant kXMLRPC_DefaultPort = "80"
constant kXMLRPC_DefaultPath = "RPC2"
constant kXMLRPC_DefaultProtocol = "http"

local sXMLRPC_Data

function oxtXMLRPC_CreateRequest pHost, pPort, pPath, pProtocol
  local tXMLText,tXMLTree
  put "<?xml version=" & quote & "1.0" & quote & "?>" & return & \
      "<methodCall><methodName /><params /></methodCall>" into tXMLText
  put oxtCreateXMLTree(tXMLText,false,true,false) into tXMLTree
  -- save the XML tree ID in the local data variable
  put tXMLTree into sXMLRPC_Data[tXMLTree,"id"]
  -- now set the additional information if extra params are sent
  if pHost is not empty then put pHost into sXMLRPC_Data[tXMLTree,"host"]
  if pPort is not empty then put pPort into sXMLRPC_Data[tXMLTree,"port"]
  if pPath is not empty then put pPath into sXMLRPC_Data[tXMLTree,"path"]
  if pProtocol is not empty then put pProtocol into sXMLRPC_Data[tXMLTree,"protocol"]
  return tXMLTree
end oxtXMLRPC_CreateRequest

on oxtXMLRPC_DeleteDocument pXMLRPCDocID
  if sXMLRPC_Data[pXMLRPCDocID,"id"] is empty then return "xmlrpcerr : bad document id" && pXMLRPCDocID
  ## introduced this as prefered synonym for oxtXMLRPC_Free in 2.5b2 for consistency with XML-library
  local tKeys, tKey
  -- clean up the local variables
  put the keys of sXMLRPC_Data into tKeys
  filter tKeys with (pXMLRPCDocID & ",*")
  repeat for each line tKey in tKeys
    delete local sXMLRPC_Data[tKey]
  end repeat
  -- delete the xml tree
  oxtDeleteXMLTree pXMLRPCDocID
end oxtXMLRPC_DeleteDocument

on oxtXMLRPC_DeleteAllDocuments
  ## introduced this call in 2.5b2 for ease of use
  local tDocuments, tDocument
  -- clean up all documents
  put oxtXMLRPC_Documents() into tDocuments
  repeat for each line tDocument in tDocuments
    oxtXMLRPC_DeleteDocument tDocument
  end repeat
end oxtXMLRPC_DeleteAllDocuments

on oxtXMLRPC_Free pXMLRPCDocID
  if sXMLRPC_Data[pXMLRPCDocID,"id"] is empty then return "xmlrpcerr : bad document id" && pXMLRPCDocID
  ## reworked this to a synonym for oxtXMLRPC_DeleteDocument in 2.5b2 for consistency with XML-library
  oxtXMLRPC_DeleteDocument pXMLRPCDocID
end oxtXMLRPC_Free

on oxtXMLRPC_FreeAll
  ## introduced this synonym to oxtXMLRPC_DeleteAllDocuments call in 2.5b2 for ease of use
  oxtXMLRPC_DeleteAllDocuments
end oxtXMLRPC_FreeAll

function oxtXMLRPC_Documents
  ## introduced this call in 2.5b2 for ease of use
  local tKeys, tKey, tDocuments
  put the keys of sXMLRPC_Data into tKeys
  filter tKeys with ("*,id")
  repeat for each line tKey in tKeys
    put sXMLRPC_Data[tKey] & return after tDocuments
  end repeat
  return char 1 to -2 of tDocuments -- without the trailing return
end oxtXMLRPC_Documents

on oxtXMLRPC_AddParam pXMLRPCDocID, pParamType, pParamValue
  if sXMLRPC_Data[pXMLRPCDocID,"id"] is empty then return "xmlrpcerr : bad document id" && pXMLRPCDocID
  ## if it is a valid doc ID, proceed
  local tHiType,tLoType,tParamData,tKeys,tKey
  local tParamsNode
  set the itemDelimiter to ":"
  put item 1 of pParamType into tHiType
  put item 2 of pParamType into tLoType
  set the itemDelimiter to comma
  switch tHiType
  case "array"
    -- open the value, array and data tags
    put "<value><array><data>" into tParamData
    -- default data type in arrays is string
    if tLoType is empty then put "string" into tLoType
    if tLoType is not among the items of kXMLRPC_SimpleTypes
    then return "xmlrpcerr : received unknown parameter type" && pParamType
    -- add all the values
    put the keys of pParamValue into tKeys
    sort lines in tKeys numeric
    repeat for each line tKey in tKeys
      put "<value><" & tLoType & ">" & pParamValue[tKey] & "</" & tLoType & "></value>" after tParamData
    end repeat
    -- close the value, array and data tags
    put "</data></array></value>" after tParamData
    break
  case "xml"
    -- the parameter is raw xml ; surround with value tag
    put "<value>" & pParamValue & "</value>" into tParamData
    break
  default
    if tHiType is among the items of kXMLRPC_SimpleTypes
    then put "<value><" & tHiType & ">" & pParamValue & "</" & tHiType & "></value>" into tParamData
    else return "xmlrpcerr : received unknown parameter type" && pParamType
    break
  end switch
  -- add the data into the xml tree, and pass any error if applicable
  put "/" & oxtXMLRootNode(pXMLRPCDocID) & "/params" into tParamsNode
  oxtAppendXML pXMLRPCDocID, tParamsNode, "<param>" & tParamData & "</param>"
  if the result is not empty then return the result
end oxtXMLRPC_AddParam

on oxtXMLRPC_DeleteParam pXMLRPCDocID, pParamNumber
  if sXMLRPC_Data[pXMLRPCDocID,"id"] is empty then return "xmlrpcerr : bad document id" && pXMLRPCDocID
  ## if it is a valid doc ID, proceed
  local tParamNode
  put "/" & oxtXMLRootNode(pXMLRPCDocID) & "/params/param[" & pParamNumber & "]" into tParamNode
  -- delete the param node from the xml tree, and pass any error if applicable
  oxtDeleteXMLNode pXMLRPCDocID, tParamNode
  if the result is not empty then return the result
end oxtXMLRPC_DeleteParam

function oxtXMLRPC_GetParamCount pXMLRPCDocID
  if sXMLRPC_Data[pXMLRPCDocID,"id"] is empty then return "xmlrpcerr : bad document id" && pXMLRPCDocID
  ## if it is a valid doc ID, proceed
  local tParamsNode
  put "/" & oxtXMLRootNode(pXMLRPCDocID) & "/params" into tParamsNode
  return oxtXMLNumberOfChildren(pXMLRPCDocID, tParamsNode,,0)
end oxtXMLRPC_GetParamCount

function oxtXMLRPC_GetParam pXMLRPCDocID, pParamNumber, pType
  if sXMLRPC_Data[pXMLRPCDocID,"id"] is empty then return "xmlrpcerr : bad document id" && pXMLRPCDocID
  ## if it is a valid doc ID, proceed
  local tParamCount, tValueNode, tValueType, tDataNode
  put oxtXMLRPC_GetParamCount(pXMLRPCDocID) into tParamCount
  if pParamNumber > tParamCount then return "xmlrpcerr : there are only" && tParamCount && "params"
  put "/" & oxtXMLRootNode(pXMLRPCDocID) & "/params/param[" & pParamNumber & "]/value" into tValueNode
  put oxtXMLChildNames(pXMLRPCDocID,tValueNode,return,,false) into tValueType
  put tValueNode & "/" & tValueType into tDataNode
  
  local tParamData
  if pType is "xml" or pType is empty then
    put oxtXMLText(pXMLRPCDocID,tDataNode) into tParamData
  else if pType is not tValueType then
    put "xmlrpcerr : requested type" && pType && "does not match the value type" && tValueType into tParamData
  else if pType is among the items of kXMLRPC_ComplexTypes then
    put oxtXMLText(pXMLRPCDocID,tDataNode) into tParamData
  else if pType is among the items of kXMLRPC_SimpleTypes then
    put oxtXMLNodeContents(pXMLRPCDocID,tDataNode) into tParamData
  else -- if we got all the way here, it is an unkown data type
    put "xmlrpcerr : encountered unknown data type" && tValueType && "while parsing response data" into tParamData
  end if
  return tParamData
end oxtXMLRPC_GetParam

function oxtXMLRPC_GetParamType pXMLRPCDocID, pParamNumber
  if sXMLRPC_Data[pXMLRPCDocID,"id"] is empty then return "xmlrpcerr : bad document id" && pXMLRPCDocID
  ## if it is a valid doc ID, proceed
  local tParamCount, tValueNode
  put oxtXMLRPC_GetParamCount(pXMLRPCDocID) into tParamCount
  if pParamNumber > tParamCount then return "xmlrpcerr : there are only" && tParamCount && "params"
  put "/" & oxtXMLRootNode(pXMLRPCDocID) & "/params/param[" & pParamNumber & "]/value" into tValueNode
  return oxtXMLChildNames(pXMLRPCDocID,tValueNode,return,,false)
end oxtXMLRPC_GetParamType

function oxtXMLRPC_GetParamNode pXMLRPCDocID, pParamNumber
  if sXMLRPC_Data[pXMLRPCDocID,"id"] is empty then return "xmlrpcerr : bad document id" && pXMLRPCDocID
  ## if it is a valid doc ID, proceed
  local tParamCount, tValueNode
  put oxtXMLRPC_GetParamCount(pXMLRPCDocID) into tParamCount
  if pParamNumber > tParamCount then return "xmlrpcerr : there are only" && tParamCount && "params"
  return "/" & oxtXMLRootNode(pXMLRPCDocID) & "/params/param[" & pParamNumber & "]"
end oxtXMLRPC_GetParamNode

on oxtXMLRPC_SetMethod pXMLRPCDocID, pMethodName
  if sXMLRPC_Data[pXMLRPCDocID,"id"] is empty then return "xmlrpcerr : bad document id" && pXMLRPCDocID
  ## if it is a valid doc ID, proceed
  oxtPutIntoXMLNode pXMLRPCDocID, "/methodCall/methodName", pMethodName
end oxtXMLRPC_SetMethod

function oxtXMLRPC_GetMethod pXMLRPCDocID
  if sXMLRPC_Data[pXMLRPCDocID,"id"] is empty then return "xmlrpcerr : bad document id" && pXMLRPCDocID
  ## if it is a valid doc ID, proceed
  return oxtXMLNodeContents(pXMLRPCDocID, "/methodCall/methodName")
end oxtXMLRPC_GetMethod

on oxtXMLRPC_SetHost pXMLRPCDocID, pHost, pPort
  if sXMLRPC_Data[pXMLRPCDocID,"id"] is empty then return "xmlrpcerr : bad document id" && pXMLRPCDocID
  ## if it is a valid doc ID, proceed
  put pHost into sXMLRPC_Data[pXMLRPCDocID,"host"]
  put pPort into sXMLRPC_Data[pXMLRPCDocID,"port"]
end oxtXMLRPC_SetHost

on oxtXMLRPC_SetPort pXMLRPCDocID, pPort
  if sXMLRPC_Data[pXMLRPCDocID,"id"] is empty then return "xmlrpcerr : bad document id" && pXMLRPCDocID
  ## if it is a valid doc ID, proceed
  put pPort into sXMLRPC_Data[pXMLRPCDocID,"port"]
end oxtXMLRPC_SetPort

function oxtXMLRPC_GetHost pXMLRPCDocID
  if sXMLRPC_Data[pXMLRPCDocID,"id"] is empty then return "xmlrpcerr : bad document id" && pXMLRPCDocID
  ## if it is a valid doc ID, proceed
  return sXMLRPC_Data[pXMLRPCDocID,"host"]
end oxtXMLRPC_GetHost

function oxtXMLRPC_GetPort pXMLRPCDocID
  if sXMLRPC_Data[pXMLRPCDocID,"id"] is empty then return "xmlrpcerr : bad document id" && pXMLRPCDocID
  ## if it is a valid doc ID, proceed
  return sXMLRPC_Data[pXMLRPCDocID,"port"]
end oxtXMLRPC_GetPort

on oxtXMLRPC_SetPath pXMLRPCDocID, pPath
  if sXMLRPC_Data[pXMLRPCDocID,"id"] is empty then return "xmlrpcerr : bad document id" && pXMLRPCDocID
  ## if it is a valid doc ID, proceed
  put pPath into sXMLRPC_Data[pXMLRPCDocID,"path"]
end oxtXMLRPC_SetPath

function oxtXMLRPC_GetPath pXMLRPCDocID
  if sXMLRPC_Data[pXMLRPCDocID,"id"] is empty then return "xmlrpcerr : bad document id" && pXMLRPCDocID
  ## if it is a valid doc ID, proceed
  return sXMLRPC_Data[pXMLRPCDocID,"path"]
end oxtXMLRPC_GetPath

on oxtXMLRPC_SetProtocol pXMLRPCDocID, pProtocol
  if sXMLRPC_Data[pXMLRPCDocID,"id"] is empty then return "xmlrpcerr : bad document id" && pXMLRPCDocID
  ## if it is a valid doc ID, proceed
  put pProtocol into sXMLRPC_Data[pXMLRPCDocID,"protocol"]
end oxtXMLRPC_SetProtocol

function oxtXMLRPC_GetProtocol pXMLRPCDocID
  if sXMLRPC_Data[pXMLRPCDocID,"id"] is empty then return "xmlrpcerr : bad document id" && pXMLRPCDocID
  ## if it is a valid doc ID, proceed
  return sXMLRPC_Data[pXMLRPCDocID,"protocol"]
end oxtXMLRPC_GetProtocol

on oxtXMLRPC_SetSocket pXMLRPCDocID, pSocket
  if sXMLRPC_Data[pXMLRPCDocID,"id"] is empty then return "xmlrpcerr : bad document id" && pXMLRPCDocID
  ## if it is a valid doc ID, proceed
  if pSocket is not among the lines of the openSockets
  then return "xmlrpcerr :" && pSocket && "is not an open socket"
  put pSocket into sXMLRPC_Data[pXMLRPCDocID,"socket"]
end oxtXMLRPC_SetSocket

function oxtXMLRPC_GetSocket pXMLRPCDocID
  if sXMLRPC_Data[pXMLRPCDocID,"id"] is empty then return "xmlrpcerr : bad document id" && pXMLRPCDocID
  ## if it is a valid doc ID, proceed
  return sXMLRPC_Data[pXMLRPCDocID,"socket"]
end oxtXMLRPC_GetSocket

function oxtXMLRPC_Execute pXMLRPCDocID
  if sXMLRPC_Data[pXMLRPCDocID,"id"] is empty then return "xmlrpcerr : bad document id" && pXMLRPCDocID
  if sXMLRPC_Data[pXMLRPCDocID,"request"] is not empty then return "xmlrpcerr : document id" && pXMLRPCDocID && "is a response"
  ## if it is a valid doc ID, proceed
  local tPath, tSocket, tHost, tPort, tURL, tProtocol
  local tPayload, tHTTPHeaders, tResponseData, tResponseID
  -- collect the host, port, path and protocol information
  put sXMLRPC_Data[pXMLRPCDocID,"host"] into tHost
  put sXMLRPC_Data[pXMLRPCDocID,"port"] into tPort
  put sXMLRPC_Data[pXMLRPCDocID,"path"] into tPath
  put sXMLRPC_Data[pXMLRPCDocID,"protocol"] into tProtocol
  -- insert defaults where applicable
  if tHost is empty then put kXMLRPC_DefaultHost into tHost
  if tPort is empty then put kXMLRPC_DefaultPort into tPort
  if tPath is empty then put kXMLRPC_DefaultPath into tPath
  if tProtocol is empty then put kXMLRPC_DefaultProtocol into tProtocol
  -- prepare the POST payload and HTTP headers
  put oxtXMLText(pXMLRPCDocID) into tPayload
  put "User-Agent: LiveCode/" & oxtAppVersion() && "(" & the platform & ")" & return & \
      "Host:" && tHost & return & \
      "Content-Type: text/xml" & return & \
      "Content-Length:" && length(tPayload) into tHTTPHeaders
  ## now fork depending on whether using an existing socket or not
  put sXMLRPC_Data[pXMLRPCDocID,"socket"] into tSocket
  if tSocket is not empty then
    -- use the existing connection
    if tSocket is not among the lines of the openSockets
    then return "xmlrpcerr :" && tSocket && "is not an open socket"
    -- make sure the connection stays open
    put return & "Connection: Keep-Alive" after tHTTPHeaders
    replace return with CRLF in tHTTPHeaders
    write "POST /" & tPath && toUpper(tProtocol) &"/1.1" & CRLF & \
        tHTTPHeaders & CRLF & CRLF & tPayload to socket tSocket
    read from socket tSocket until CRLF
    -- save the response and check the server status code
    local tServerResponse
    put it into tServerResponse
    if word 2 of line 1 of tServerResponse is not "200" then
      -- make sure to read all the data, even if we ignore it
      read from socket tSocket until empty
      put "xmlrpcerr :" && word 2 to -1 of tServerResponse into sXMLRPC_Data[pXMLRPCDocID,"error"]
      return sXMLRPC_Data[pXMLRPCDocID,"error"]
    end if
    -- read the headers
    read from socket tSocket until (CRLF & CRLF)
    local tSRHTTPHeaders
    put it into tSRHTTPHeaders
    replace CRLF with return in tSRHTTPHeaders
    if line -1 of tSRHTTPHeaders is empty then delete line -1 of tSRHTTPHeaders
    -- read the response data for parsing
    read from socket tSocket until empty
    put it into tResponseData
  else
    -- use POST command from libURL
    put toLower(tProtocol) & "://" & tHost & ":" & tPort & "/" & tPath into tURL
    -- now post the payload to the URL
    local tSaveHTTPHeaders
    put the httpHeaders into tSaveHTTPHeaders #mf 03/08/2005 Bug 2444
    set the httpHeaders to tHTTPHeaders
    post tPayload to URL tURL
    -- save the response and check the result
    put it into tResponseData
    if the result is not empty then
       put the result into sXMLRPC_Data[pXMLRPCDocID,"error"]
       
       # OK-2009-06-19 : Bug 8121 - Ensure httpHeaders global property is not changed by failed execution
       set the httpheaders to tSaveHTTPHeaders
       
      return sXMLRPC_Data[pXMLRPCDocID,"error"]
    end if
    -- don't forget to fetch the remote HTTP headers
    put libURLLastRHHeaders() into tSRHTTPHeaders
    set the httpHeaders to tSaveHTTPHeaders #mf 03/08/2005 Bug 2444
  end if
  -- parse the response
  put oxtCreateXMLTree(tResponseData,true,true,false) into tResponseID
  if tResponseID is not a number then
    put tResponseID into sXMLRPC_Data[pXMLRPCDocID,"error"]
    return sXMLRPC_Data[pXMLRPCDocID,"error"]
  end if
  put tResponseID into sXMLRPC_Data[tResponseID,"id"]
  -- save the related information with the response tree
  put pXMLRPCDocID into sXMLRPC_Data[tResponseID,"request"]
  -- copy the necessary connection information
  if tSocket is not empty then
    put tSocket into sXMLRPC_Data[tResponseID,"socket"]
  else
    put tHost into sXMLRPC_Data[tResponseID,"host"]
    put tPort into sXMLRPC_Data[tResponseID,"port"]
  end if
  put tPath into sXMLRPC_Data[tResponseID,"path"]
  -- save the response HTTP-headers
  put tSRHTTPHeaders into sXMLRPC_Data[tResponseID,"headers"]
  -- save a link to the response tree with the request information
  put tResponseID into sXMLRPC_Data[pXMLRPCDocID,"response"]
  -- finally return the response tree
  return tResponseID
end oxtXMLRPC_Execute

function oxtXMLRPC_Error pXMLRPCDocID
  if sXMLRPC_Data[pXMLRPCDocID,"id"] is empty then return "xmlrpcerr : bad document id" && pXMLRPCDocID
  ## if it is a valid doc ID, proceed
  return sXMLRPC_Data[pXMLRPCDocID,"error"]
end oxtXMLRPC_Error

function oxtXMLRPC_GetResponse pXMLRPCDocID
  if sXMLRPC_Data[pXMLRPCDocID,"id"] is empty then return "xmlrpcerr : bad document id" && pXMLRPCDocID
  ## if it is a valid doc ID, proceed
  return sXMLRPC_Data[pXMLRPCDocID,"response"]
end oxtXMLRPC_GetResponse

function oxtXMLRPC_GetRequest pXMLRPCDocID
  if sXMLRPC_Data[pXMLRPCDocID,"id"] is empty then return "xmlrpcerr : bad document id" && pXMLRPCDocID
  ## if it is a valid doc ID, proceed
  return sXMLRPC_Data[pXMLRPCDocID,"request"]
end oxtXMLRPC_GetRequest

function oxtXMLRPC_GetHeaders pXMLRPCDocID
  if sXMLRPC_Data[pXMLRPCDocID,"id"] is empty then return "xmlrpcerr : bad document id" && pXMLRPCDocID
  ## if it is a valid doc ID, proceed
  return sXMLRPC_Data[pXMLRPCDocID,"headers"]
end oxtXMLRPC_GetHeaders

--
