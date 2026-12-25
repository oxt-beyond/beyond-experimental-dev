script "RemoteCheckAccountsApp"
-- An application script of tools/ci/remote_check.py's own
-- (check_accounts): what is a user's own and goes with them when they
-- are removed, the tries at one account's password, and the errorMode a
-- page is left with. Not part of the kit.

function signUp pName, pPassword, pRoles
   local tAnswer
   remoteUserAdd pName, pPassword, pRoles
   if the result is not empty then remoteFail the result, remoteUserProblem(the result)
   put remoteUserId(pName) into tAnswer["id"]
   put remoteUserInfo(pName) into tAnswer["info"]
   return tAnswer
end signUp

-- as an application tells its user that the tries are used up
function signIn pName, pPassword
   local tWait
   if not remoteUserSignIn(pName, pPassword) then
      put remoteUserTriesWait(pName) into tWait
      if tWait > 0 then
         remoteFail "too_many_tries", "Too many wrong passwords. Try again in" && tWait && "seconds."
      end if
      remoteFail "sign_in_failed", "That name and password do not match."
   end if
   return remoteUser()
end signIn

function setPassword pName, pPassword
   remoteUserSetPassword pName, pPassword
   return the result
end setPassword

function checkOnly pName, pPassword
   return remoteUserCheck(pName, pPassword)
end checkOnly

function triesWait pName
   return remoteUserTriesWait(pName)
end triesWait

function userId pName
   return remoteUserId(pName)
end userId

-- the same, said to be text: alone, and as one part of an array
function userIdAsText pName
   remoteResultShape "string"
   return remoteUserId(pName)
end userIdAsText

function orderOf pBuyer
   local tOrder, tShape
   put remoteUserId(pBuyer) into tOrder["buyer"]
   put 12 into tOrder["total"]
   jsonSetKind tShape, "buyer", "string"
   remoteResultShape tShape
   return tOrder
end orderOf

-- the ids of pCount new users, a line each
function manyIds pCount
   local tIds, tIndex
   repeat with tIndex = 1 to pCount
      remoteUserAdd "many" & tIndex, "many-passwords-1"
      if the result is not empty then remoteFail the result, remoteUserProblem(the result)
      put remoteUserId("many" & tIndex) & return after tIds
      remoteUserRemove "many" & tIndex
   end repeat
   return char 1 to -2 of tIds
end manyIds

function userInfo pName
   return remoteUserInfo(pName)
end userInfo

function whoAmI
   return remoteUser()
end whoAmI

-- an application that keeps no users here signs its own in by name
function signInAs pName
   remoteSignIn pName
   return remoteUser()
end signInAs

-- what is the signed-in user's own ------------------------------------

function mine pKey, pValue
   remoteStorePut remoteMine("notes"), pKey, pValue
   return remoteStoreKeys(remoteMine("notes"))
end mine

function mineKeys
   return remoteStoreKeys(remoteMine("notes"))
end mineKeys

function mineOther pKey, pValue
   remoteStorePut remoteMine("drafts"), pKey, pValue
   return remoteStoreKeys(remoteMine("drafts"))
end mineOther

function mineOtherKeys
   return remoteStoreKeys(remoteMine("drafts"))
end mineOtherKeys

function myFile pData
   remoteFilePut remoteMine("files"), "mine", pData, "text/plain"
   return remoteFileKeys(remoteMine("files"))
end myFile

function myFileKeys
   return remoteFileKeys(remoteMine("files"))
end myFileKeys

-- (a store's name has lines; they are sent as bars)
function storeNameFor pStore, pUser
   local tName
   put remoteStoreFor(pStore, pUser) into tName
   replace return with "|" in tName
   return tName
end storeNameFor

function keysFor pStore, pUser
   return remoteStoreKeys(remoteStoreFor(pStore, pUser))
end keysFor

-- something kept under a name of the application's own making, which
-- is the application's to remove
function keepShared pKey, pValue
   remoteStorePut "shared", pKey, pValue
   return remoteStoreKeys("shared")
end keepShared

function sharedKeys
   return remoteStoreKeys("shared")
end sharedKeys

function removeUser pName
   remoteUserRemove pName
   return the result
end removeUser

function forgetData pName
   remoteForgetUserData pName
   return true
end forgetData

function forgetMine
   remoteForgetUserData remoteUser()
   return remoteStoreKeys(remoteMine("notes"))
end forgetMine

-- A user's record as it was before records had ids: the record's file
-- (pFile, which the check finds) is read, its id taken out, and written
-- back as the library writes a record.
function makeOld pFile
   local tData, tLF, tAt, tHead, tRecord
   put url ("binfile:" & pFile) into tData
   put numToByte(10) into tLF
   put 0 into tAt
   repeat 3 times
      add byteOffset(tLF, tData, tAt) to tAt
   end repeat
   put byte 1 to tAt of tData into tHead
   put arrayDecode(byte tAt + 1 to -1 of tData) into tRecord
   if tRecord["id"] is empty then return "no id"
   delete variable tRecord["id"]
   put tHead & arrayEncode(tRecord) into url ("binfile:" & pFile)
   return "made old"
end makeOld

-- everything kept, as one file, and back again ---------------------------

function backupAll
   return remoteFileAnswer(remoteBackupData(), "all.brbackup")
end backupAll

function restoreAll pData, pReplace
   return remoteRestoreData(pData, pReplace)
end restoreAll

-- what the page was left with -----------------------------------------

function errorModeNow
   return the errorMode
end errorModeNow

command signOut
   remoteSignOut
   return true
end signOut
