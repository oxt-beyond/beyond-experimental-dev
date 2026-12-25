script "BeyondRemoteServer"
/*
Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

-- Beyond Remote, the server half (EXPERIMENTAL; tools/remote/README.md).
--
-- A page of OXT-Beyond Server uses this stack, says which handlers of an
-- application script a client may call, and calls remoteServe:
--
--    start using stack "../private/beyond-remote-server.livecodescript"
--    remoteApp "../private/quote-app.livecodescript"
--    remoteExpose "quoteFor"
--    remoteExpose "myOrders,saveOrder", "signedIn"
--    remoteServe
--
-- The rules this file keeps, each with a check in tools/ci/remote_check.py:
--
--  * A request names a handler; it is called only when remoteExpose named
--    it first. No text of a request ever reaches do, value or send, and
--    the name is looked up in the list, never matched by pattern.
--  * What goes back is the handler's value, or a code and a short message.
--    The error stack of a script error (handler names, line numbers, the
--    path of the application script) goes to the server's log with a
--    reference; the client gets the reference alone.
--  * The application script must not be a file the web server would hand
--    out: remoteServe refuses to serve when it is under the document root.
--  * A handler marked "signedIn" runs only in a session that remoteSignIn
--    marked, and only with the session's token in the X-Beyond-CSRF
--    header. Sessions start in the sessionStrictMode with an HttpOnly,
--    SameSite cookie, Secure when the request came over https.
--  * A request from a web page of another site is refused unless its
--    Origin is listed in the allowedOrigins.
--  * A client that is no browser can sign in for a token in place of the
--    cookie (it asks with X-Beyond-Remote-Auth: token). The server keeps
--    a digest of the token, never the token.
--  * An address may call so often and no more (the rateLimit option, and
--    remoteLimit for single handlers such as a sign-in); past that the
--    answer is 429 until the window ends.
--
-- Nothing here changes the engine: a server page that does not use this
-- stack is as it was.

-- Links to files (remoteFileLink): the store of the library's own that
-- holds the key they are signed with, how long one lasts when the
-- handler does not say, and the longest one may
constant kLinkStore = "remote.link"
constant kLinkSeconds = 300
constant kLinkMostSeconds = 604800
constant kLinkContext = "beyond-remote link 1"

constant kProtocol = 1
constant kMaxParams = 8
-- the largest file kept or taken as a parameter, in bytes: a request and
-- a record are each held whole in memory
constant kMaxFileBytes = 16777216
-- the kinds of file told by their first bytes (remoteFileKind)
constant kFileKinds = "png,jpeg,gif,webp,pdf,zip"
-- The longest request body taken when the page names none. A call is a
-- name and a few values; reading a megabyte of JSON in script took the
-- engine half a minute (a security review, 2026-12-11), which anyone
-- could ask of it. A page that takes more says so (maxRequestBytes).
constant kDefaultRequestBytes = 65536
-- Lists inside lists, deeper than this, are not a call: a hundred
-- thousand of them ended the engine (the same review).
constant kMaxDepth = 32
constant kFailMark = "beyondremote.fail"
constant kSessionUser = "beyondRemote.user"
constant kSessionToken = "beyondRemote.csrf"
constant kSessionSince = "beyondRemote.since"
constant kSessionSignIn = "beyondRemote.signIn"
constant kPasswordScheme = "pbkdf2-sha256"
constant kPasswordIterations = 600000
-- The first line of every record of the store.
constant kStoreMark = "beyond-remote-store 1"
-- the first line of a backup (remoteBackupData)
constant kBackupMark = "BeyondRemoteBackup 1"
-- Where the users are kept; no application may name a store "remote."
-- and more.
constant kUsersStore = "remote.users"
-- The names of the stores that users have had of their own (remoteMine,
-- remoteStoreFor), so that a user's can be found and removed with them.
constant kOwnedStore = "remote.owned"
-- Tries at one account's password, from whatever addresses, before the
-- next are refused unchecked (the signInTries option).
constant kDefaultSignInTries = "20/900"
-- A lock older than this was left by a request that died.
constant kLockStaleSeconds = 60
-- A job's lock that is older was left by a run that died (remoteJob).
constant kJobStaleSeconds = 21600
-- Mail: the longest subject (characters) and body (bytes of UTF-8).
constant kMaxMailSubject = 200
constant kMaxMailBytes = 100000
-- A code's alphabet has no 0 and O, 1 and I: thirty-two that a person
-- can read off a letter. The fifth wrong try ends a code.
constant kCodeLetters = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"
constant kCodeTries = 5
-- Two-step sign-in (RFC 6238): a key of twenty bytes written in base32,
-- six digits a code, a new code every thirty seconds, and ten recovery
-- codes that each work once in place of one
constant kBase32Letters = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567"
constant kTwoStepPeriod = 30
constant kRecoveryCodes = 10
-- Keys for programs: "brk_", the key's id ("k" and 15 hex digits: never
-- read as a number) and 48 hex digits more; fifty a user at most; when one was last used is written at
-- most once a minute
-- A code mailed to sign in with holds a quarter of an hour at most
constant kSignInCodeSeconds = 900
constant kApiKeysStore = "remote.apikeys"
constant kApiKeyMost = 50
constant kApiKeyUsedEvery = 60
-- where a user is signed in (remoteSignIns): a store of its own, so
-- many sign-ins each, and how often a sign-in's last use is written
constant kSignInsStore = "remote.signins"
constant kSignInsMost = 50
constant kSignInSeenEvery = 300
-- teams (remoteTeamMake): the teams, who is in which, the invitations
-- waiting, the stores that are a team's own; how many teams a user is
-- in, and invitations a team has waiting, at most
constant kTeamsStore = "remote.teams"
constant kTeamsOfStore = "remote.teamsof"
constant kTeamInvitesStore = "remote.teaminvites"
constant kTeamStoresStore = "remote.teamstores"
constant kTeamsMost = 100
constant kTeamInvitesMost = 50
-- signing in with another account (remoteServeSignIn): the sign-ins
-- begun and the hand-overs waiting, the accounts linked to users, how
-- long a sign-in begun may take, how long a hand-over waits, the cookie
-- that ties a sign-in to the browser that began it
constant kSignInWithStore = "remote.signinwith"
constant kLinksStore = "remote.links"
constant kSignInWithSeconds = 600
constant kHandOverSeconds = 300
constant kSignInWithCookie = "beyondRemoteSignIn"
-- databases (remoteDb): the lock one restore holds at a time
constant kDbRestoreStore = "remote.dbrestore"
-- Checked for a name there is no user of, so that the answer takes as
-- long as for one there is. (It matches no password.)
constant kNoUserHash = "pbkdf2-sha256$600000$00000000000000000000000000000000$0000000000000000000000000000000000000000000000000000000000000000"
-- The same for a page that keeps passwords as Argon2id: the hash of
-- thirty-two random bytes that were kept nowhere.
constant kNoUserArgon = "$argon2id$v=19$m=65536,t=2,p=1$Ky0otkpqkynalDW5+PCnEg$jFJp4J7ArNw4vF2FkQW2ZtzRj8IrOoPrBqUf/HgrnkE"
constant kArgonScheme = "argon2id"
-- The most memory a kept Argon2id hash may ask for, in kibibytes (a
-- gibibyte), and the most passes.
constant kArgonMostMemory = 1048576
constant kArgonMostPasses = 10
-- The two extensions the library itself has a use for
-- (remoteUseExtension).
constant kSodiumExtension = "org.openxtalk.library.sodium"
constant kCurlExtension = "org.openxtalk.library.curl"
-- remoteFetch: the seconds a call out may take when none are said, the
-- most that can be said, and the longest answer taken when none is said.
constant kFetchSeconds = 15
constant kFetchMostSeconds = 120
constant kFetchBytes = 1048576
-- A call that came with a key (remoteOnce): how its record begins, how
-- long the answer is kept when the page says nothing, how old a claim
-- with no answer is before it counts as a try that died, how long a
-- second request with the key waits for the first one's answer, and
-- the longest answer that is kept
constant kOnceMark = "beyond-remote-once 1"
constant kOnceLifetime = 86400
constant kOnceRunSeconds = 300
constant kOnceWaitSeconds = 8
constant kOnceOldSeconds = 60
constant kOnceMostBytes = 262144
-- Several calls in one request: how many when the page says nothing,
-- and the most a page can ask for
constant kBatchCalls = 10
constant kBatchMost = 50
-- A webhook: how old or how early a signed time may be when the page
-- says nothing (seconds), and the most signatures of one request that
-- are looked at
constant kHookTolerance = 300
constant kHookMostSignatures = 8
-- The queue (remoteQueueAdd): how a task's file begins, the most bytes
-- of one, the most tasks that may wait when the page says nothing, the
-- tries a task has when it says nothing, the seconds before the first
-- try again (twice as long each time after) and the longest of those
-- waits, the seconds remoteQueueRun goes on for when it is given none,
-- the most a task may be put off, how long a task may run (or be held
-- by a call that has not ended) before it is taken to have died with
-- its request, and how often and how long calls run the queue when
-- the page asks them to (the queueAfterRequests option)
constant kTaskMark = "beyond-remote-task 1"
constant kQueueMostBytes = 262144
constant kQueueMost = 10000
constant kQueueTries = 8
constant kQueueRetrySeconds = 60
constant kQueueLongestWait = 21600
constant kQueueRunSeconds = 50
constant kQueueMostDelay = 2592000
constant kQueueStaleSeconds = 3600
constant kQueueAfterEvery = 60
constant kQueueAfterMost = 10

local sExposed       -- [handler name]["access"] = "public" | "signedIn"
                     -- [handler name]["limit"] = "count/seconds", or empty
local sAppStack      -- the short name of the application stack
local sAppFile       -- its file
local sOptions       -- see remoteSetOption
local sSessionOn     -- true once this request has started its session
local sResultShape   -- a jsoncodec shape for the value being returned
local sErrorsInBody  -- the client asked for every answer as status 200
local sWantsToken    -- the client asked to sign in for a token, not a cookie
local sTokenUser     -- the user of the token this request came with
local sTokenFile     -- that token's file
local sNewToken      -- a token made in this request, for its answer
local sCall          -- the call this request named, once it is known to be one
local sBodyRead      -- true once the request's body has been read
local sTryFile       -- where this call was counted against its handler's limit by address
local sLocks         -- [a store's lock folder] = true while this request holds it
local sUserIds       -- [a user's name] = the id of their record, "-" for none, once read in this request
local sOwnedSeen     -- [a digest] = true once a store's name is known to be among the owned ones
local sCountFile     -- where the last count that was within its limit was kept (brOverLimit)
local sExtensions    -- [an extension's name] = true once it is loaded (remoteUseExtension)
local sSecrets       -- [a secret's name] = its value, once the secrets' file was read
local sSecretsRead   -- true once it was
local sSecretsAsked  -- [a secret's name] = true once a handler asked for it in this request
local sCurlReady     -- true once the curl extension is loaded and holds its one hold
local sOnceKey       -- what remoteCallKey gives the handler that is running
local sOnceFile      -- where the answer of the call that is running will be kept (remoteOnce)
local sOnceHead      -- the lines that record begins with, bar its status
local sOnceWas       -- the fourth line of the record a call was answered from
local sSignChanged   -- true once the call that is running signed someone in or out
local sAudits        -- for a request of several calls: a line of the auditFile for each
local sInHook        -- true while a webhook's handler is being run (remoteServeHook)
local sLinkKey       -- the key the links to files are signed with, once it was read
local sUploadPlace   -- for an upload: which parameter of its call the request's own bytes are
local sUploadData    -- those bytes
local sInTask        -- true while a task of the queue is being run (remoteQueueRun)
local sAdminRole     -- the role the admin screens ask for (remoteAdmin); empty while they are off
local sCodeWanted    -- true when the last remoteUserSignIn found the password right and wants a code of two-step sign-in
local sApiKeyId      -- the id of the key for programs this request came with (remoteApiKey), else empty
local sApiKeyCalls   -- the calls that key may make, with commas; empty for any
local sSignInId      -- the sign-in this request came with or made (remoteSignInId), else empty
local sProviders     -- [a name] = what remoteSignInProvider said of another account's provider
local sFetchAlso     -- a host the library itself asks for this sign-in (remoteServeSignIn), as scheme://host:port
local sQueueHolding  -- true while a call, a webhook's handler, a job or a task runs: the tasks it adds wait until it has ended well
local sQueueHeld     -- those tasks: [their name] = true
local sDbs           -- [a database's name] = its connection (remoteDb), for this request

----------------------------------------------------------------------
-- What the page calls

-- A page that says nothing of its errors would show them: the engine's
-- errorMode is "inline" for a request until a page sets it, and an
-- error before remoteServe (a remoteApp that finds no file, a
-- remoteExpose with a wrong word) then goes to the caller with the
-- server's paths in it. From the moment a page uses this stack its
-- errors go to the web server's log instead. A page that wants them
-- shown while it is being written sets the errorMode after the line
-- that uses this stack; one that set "stderr", "quiet" or "debugger"
-- before it keeps what it set. Under IIS, which sends what a CGI
-- program writes to its standard error on to the browser, ahead of the
-- page's headers, "stderr" would show them too: there the errorMode is
-- "quiet" instead, and a page's own errors are seen by running it
-- elsewhere (remote_kit.py try).
on libraryStack
   if the long id of the target is the long id of me then
      if brUnderIIS() and the errorMode is among the items of "inline,stderr" then
         set the errorMode to "quiet"
      else if the errorMode is "inline" then
         set the errorMode to "stderr"
      end if
   end if
   pass libraryStack
end libraryStack

-- The application script: a script-only stack file. A relative path is
-- taken from the folder of the page.
command remoteApp pFile
   local tFile
   put brAbsolutePath(pFile) into tFile
   if there is no file tFile then
      throw "remoteApp: no file" && pFile
   end if
   put tFile into sAppFile
   put the short name of stack tFile into sAppStack
end remoteApp

-- Lets clients call handlers of the application script. pHandlers is a
-- list with commas or lines; pAccess is "public" (the default),
-- "signedIn", or "role:" and a role's name ("role:admin"): signed in as
-- a user of the users below (remoteUserAdd) who has that role.
command remoteExpose pHandlers, pAccess
   local tName
   if pAccess is empty then put "public" into pAccess
   if pAccess is not among the items of "public,signedIn" and not matchText(pAccess, "^role:[A-Za-z0-9_-]+\z") then
      throw "remoteExpose: access must be public, signedIn or role: and a role's name, not" && pAccess
   end if
   replace return with comma in pHandlers
   repeat for each item tName in pHandlers
      put word 1 to -1 of tName into tName
      if tName is empty then next repeat
      if not brIsHandlerName(tName) then
         throw "remoteExpose: not a handler name:" && tName
      end if
      if sExposed[tName]["admin"] is true then
         throw "remoteExpose:" && tName && "is a call of the admin screens (remoteAdmin)"
      end if
      put pAccess into sExposed[tName]["access"]
   end repeat
end remoteExpose

-- Limits how often one address may call the handlers named: pCount
-- times in pSeconds, each handler counted by itself, besides the
-- rateLimit that counts every call. For what must not be tried often,
-- such as a sign-in. The handlers must have been exposed.
-- With pPer "user" the calls of each signed-in user are counted
-- instead, from whatever addresses they come: for what costs something
-- each time, such as a report. Those handlers must be exposed as
-- "signedIn". (A handler can have one limit of each kind.)
command remoteLimit pHandlers, pCount, pSeconds, pPer
   local tName, tKey
   if pCount is not an integer or pCount < 1 or pSeconds is not an integer or pSeconds < 1 then
      throw "remoteLimit: a count and a number of seconds, each 1 or more"
   end if
   if pPer is empty then put "address" into pPer
   if pPer is not among the items of "address,user" then
      throw "remoteLimit: counted for each" && quote & "address" & quote && "or" && quote & "user" & quote
   end if
   if pPer is "user" then
      put "userLimit" into tKey
   else
      put "limit" into tKey
   end if
   replace return with comma in pHandlers
   repeat for each item tName in pHandlers
      put word 1 to -1 of tName into tName
      if tName is empty then next repeat
      if tName is not among the keys of sExposed then
         throw "remoteLimit: not exposed:" && tName
      end if
      if pPer is "user" and sExposed[tName]["access"] is "public" then
         throw "remoteLimit: counted for each user, but not exposed as signedIn:" && tName
      end if
      put pCount & "/" & pSeconds into sExposed[tName][tKey]
   end repeat
end remoteLimit

-- Names handlers that are run once for a key, however often the call
-- arrives: for what must not happen twice (an order placed, a payment
-- taken, a letter sent) when a client sends a call again because no
-- answer reached it. The handlers must have been exposed.
--
--    remoteExpose "placeOrder", "signedIn"
--    remoteOnce "placeOrder"
--
-- A client sends a key of its own making with the call ("once" in the
-- request: 16 to 128 letters, digits, - and _; the client libraries
-- make one). The first call with a key runs the handler and its answer
-- is kept, whatever it was: a result, a refusal of remoteFail, an
-- error. Every later call with that key, from the same signed-in user,
-- is answered with the answer kept and the handler is not run: for a
-- day, or the seconds of the onceLifetime option. In its place the
-- caller is told
--   once_mismatch     the key came before, with another call or other
--                     parameters
--   once_running      the first call is still being worked on
--   once_unfinished   the first call never gave an answer (the server
--                     stopped under it): whether it was carried out is
--                     not known, and the key runs nothing again
--   once_done         the call was carried out, and its answer was not
--                     kept: it signed someone in or out, or was longer
--                     than 256 KB
-- A call that comes without a key runs as any call does, and so does
-- one for a handler not named here, key or no key. Calls refused
-- before the handler (not signed in, a limit, bad parameters) keep
-- nothing: the same key can come again.
command remoteOnce pHandlers
   local tName
   replace return with comma in pHandlers
   repeat for each item tName in pHandlers
      put word 1 to -1 of tName into tName
      if tName is empty then next repeat
      if tName is not among the keys of sExposed then
         throw "remoteOnce: not exposed:" && tName
      end if
      put true into sExposed[tName]["once"]
   end repeat
end remoteOnce

-- Options, all with safe values until set:
--   maxRequestBytes   the longest request body taken (default 65536)
--   allowedOrigins    origins of other sites whose pages may call, one a
--                     line, as a browser sends them (https://app.example)
--   secureCookies     "auto" (the default: Secure when the request came
--                     over https), true or false
--   sameSite          the session cookie's SameSite: "Lax" (the default),
--                     "Strict" or "None"
--   sessionSavePath   a folder for the session files (default:
--                     "sessions" in the statePath, or the engine's own
--                     when that cannot be written)
--   sessionLifetime   seconds (default: the engine's)
--   rateLimit         how often one address may call, as "count/seconds"
--                     (default "600/60"); "0" counts nothing
--   userRateLimit     how often one signed-in user may call the
--                     signed-in handlers, from whatever addresses, as
--                     "count/seconds" (default "0": not counted)
--   statePath         a folder the server's user can write to, for the
--                     counts and the session files (default: "state"
--                     beside the application script, made when missing)
--   clientAddressHeader   the header a proxy in front of the server puts
--                     the caller's address in, such as "X-Forwarded-For";
--                     its last address is counted in place of the
--                     proxy's. Set it only when every request comes
--                     through that proxy: a caller can write the header
--                     too
--   tokenLifetime     seconds a sign-in token lasts (default 2592000,
--                     thirty days)
--   tokenRenew        true lets a token that is used last on: one with
--                     less than half its lifetime left is given a whole
--                     lifetime again when a call comes with it, so that
--                     an app in use stays signed in and one left alone
--                     for a lifetime does not (default false: a token
--                     ends a lifetime after its sign-in, used or not)
--   signInTries       how many wrong passwords one account takes, from
--                     whatever addresses, as "count/seconds" (default
--                     "20/900"); past that remoteUserCheck and
--                     remoteUserSignIn answer false unchecked until the
--                     time is over. "0" counts nothing
--   passwordRounds    the rounds remotePasswordHash uses (default 600000,
--                     never fewer than 100000); a hash says its own, so
--                     old ones still match
--   passwordMinLength the fewest characters remoteUserAdd and
--                     remoteUserSetPassword take for a password
--                     (default 8)
--   passwordScheme    how remotePasswordHash keeps a password:
--                     "pbkdf2-sha256" (the default, worked out by this
--                     script) or "argon2id" (by the sodium extension,
--                     which the deployment must then carry). A hash of
--                     the other kind still matches, and is made anew
--                     in this kind when its user next signs in
--   mailFrom          the address remoteMail sends from; until it is
--                     set, no letter is sent (default: none)
--   mailName          a name shown beside that address: letters,
--                     digits, spaces and . _ - (default: none)
--   mailCommand       the mailer the letter is handed to on its
--                     standard input (default /usr/sbin/sendmail -t -i)
--   mailFile          a file every letter is appended to INSTEAD of
--                     being sent: for trying out (default: none)
--   mailLimit         the most letters to one address in an hour
--                     (default 6; 0 for no limit)
--   mailServer        a mail server the letter is handed to in place
--                     of the machine's mailer, as "smtps://host" (port
--                     465) or "smtp://host:587" (which must turn to
--                     TLS before anything is said, or nothing is
--                     sent). Needs the curl extension in the
--                     deployment (default: none)
--   mailUser, mailPassword   what the mail server asks for; keep the
--                     password as a secret (remoteSecret)
--   extensionsPath    the folder the extensions are in (default:
--                     "extensions" beside this library)
--   secretsFile       the file the secrets are in (default:
--                     "remote-secrets.txt" beside this library)
--   fetchHosts        the hosts remoteFetch may ask, a line each
--                     (default: none, and nothing is asked)
--   caFile            a file of certificates to trust, in place of
--                     the machine's own, for remoteFetch and the
--                     mailServer: for a service of your own network
--                     (default: the machine's)
--   codeLifetime      seconds a reset or confirm code works (default
--                     3600, an hour; never under 60)
--   auditFile         a file that gets a line for every request: the
--                     time, the address, the call, the user, the status
--                     and the milliseconds it took (default: none)
--   logFile           a file the errors are appended to (default: the
--                     standard error, which a web server writes to its
--                     error log)
--   onceLifetime      seconds the answer of a call that came with a key
--                     is kept (remoteOnce; default 86400, a day; from
--                     60 to 2592000)
--   batchCalls        the most calls one request may bring (default 10,
--                     50 at most); 0 takes one call a request, as
--                     before there were such requests
--   allowAppInDocumentRoot   true serves even when the application script
--                     is under the document root (default false)
--   signInAddress     the address of the page that serves signing in
--                     with another account (remoteServeSignIn), as the
--                     providers were told it (default: none)
--   signInReturn      where a browser goes when it has signed in so, a
--                     path or an address of this site (default "/")
--   signInAppReturns  the addresses an app may be sent back to, a line
--                     each, such as myapp://signed-in (default: none)
--   signInWithHandler the application's function that says which user
--                     an account is (default: none, and the accounts
--                     linked with remoteUserLinkAccount are used)
-- Says what a handler takes, so that the server refuses anything else
-- (422, "bad_params", and a sentence a user can be shown) before the
-- handler runs. After the handler's name comes one text for each of
-- its parameters, in order:
--
--    remoteParams "quoteFor", "integer 1 100000", "oneOf plain,silver,gold"
--    remoteParams "addNote", "text 2000", "optional boolean"
--
--   integer [min [max]]   a whole number, with the least and the most
--   number [min [max]]    any number
--   text [most]           text, of so many characters at most (10000
--                         when none is given); never a list
--   oneOf a,b,c           one of the texts listed
--   boolean               true or false
--   array                 a list or a dictionary
--   file [most [kinds]]   a file, sent as base64 text (the clients have
--                         a call that makes it), or as it is after the
--                         call (an upload: brUploadParts): of so many bytes at
--                         most (1000000 when none is given), and when
--                         kinds are listed with commas, one of them by
--                         its own first bytes, whatever name it came
--                         with: png, jpeg, gif, webp, pdf, zip. The
--                         handler is given the file's bytes. The page's
--                         maxRequestBytes must have room for it: a file
--                         takes a third more as base64, and its own length
--                         as an upload.
--   any                   whatever is sent
--
-- "optional" before a kind lets the parameter be left out or empty. A
-- call with more parameters than were described is refused. A handler
-- that remoteParams was never called for takes what it took before.
-- The handler must have been exposed.
command remoteParams pHandler
   local tIndex, tSpec, tKinds, tWords, tKind, tRule, tKindOfFile
   put word 1 to -1 of pHandler into pHandler
   if pHandler is not among the keys of sExposed then
      throw "remoteParams: not exposed:" && pHandler
   end if
   if the paramCount - 1 > kMaxParams then
      throw "remoteParams: a call takes at most" && kMaxParams && "parameters"
   end if
   put empty into tKinds
   repeat with tIndex = 2 to the paramCount
      put param(tIndex) into tSpec
      put empty into tRule
      put false into tRule["optional"]
      if word 1 of tSpec is "optional" then
         put true into tRule["optional"]
         delete word 1 of tSpec
      end if
      put word 1 of tSpec into tKind
      put word 2 to -1 of tSpec into tWords
      switch tKind
         case "integer"
         case "number"
            if the number of words of tWords > 2 or (word 1 of tWords is not empty and word 1 of tWords is not a number) \
                  or (word 2 of tWords is not empty and word 2 of tWords is not a number) then
               throw "remoteParams: after" && tKind && "come the least and the most, as numbers:" && param(tIndex)
            end if
            put word 1 of tWords into tRule["min"]
            put word 2 of tWords into tRule["max"]
            break
         case "text"
            if tWords is empty then put 10000 into tWords
            if tWords is not an integer or tWords < 1 then
               throw "remoteParams: after text comes the most characters:" && param(tIndex)
            end if
            put tWords into tRule["max"]
            break
         case "oneOf"
            if tWords is empty then
               throw "remoteParams: after oneOf come the texts, with commas:" && param(tIndex)
            end if
            put tWords into tRule["choices"]
            break
         case "file"
            if word 1 of tWords is empty then put 1000000 into word 1 of tWords
            if the number of words of tWords > 2 or word 1 of tWords is not an integer or word 1 of tWords < 1 \
                  or word 1 of tWords > kMaxFileBytes then
               throw "remoteParams: after file come the most bytes (" & kMaxFileBytes && "at most) and the kinds, with commas:" && param(tIndex)
            end if
            put word 1 of tWords into tRule["max"]
            put the toLower of word 2 of tWords into tRule["kinds"]
            repeat for each item tKindOfFile in tRule["kinds"]
               if tKindOfFile is not among the items of kFileKinds then
                  throw "remoteParams: not a kind of file (" & kFileKinds & "):" && param(tIndex)
               end if
            end repeat
            break
         case "boolean"
         case "array"
         case "any"
            if tWords is not empty then
               throw "remoteParams: nothing comes after" && tKind & ":" && param(tIndex)
            end if
            break
         default
            throw "remoteParams: not a kind of parameter:" && param(tIndex)
      end switch
      put the toLower of tKind into tRule["kind"]
      put tRule into tKinds[tIndex - 1]
   end repeat
   if tKinds is empty then put "none" into tKinds[0]["kind"]
   put tKinds into sExposed[pHandler]["params"]
end remoteParams

command remoteSetOption pName, pValue
   if pName is not among the items of "maxRequestBytes,allowedOrigins,secureCookies,sameSite,sessionSavePath,sessionLifetime,rateLimit,userRateLimit,statePath,clientAddressHeader,tokenLifetime,tokenRenew,signInTries,passwordRounds,passwordMinLength,passwordScheme,logFile,auditFile,allowAppInDocumentRoot,mailFrom,mailName,mailCommand,mailFile,mailLimit,mailServer,mailUser,mailPassword,codeLifetime,extensionsPath,secretsFile,fetchHosts,caFile,onceLifetime,batchCalls,queueMost,queueTries,queueRetrySeconds,queueAfterRequests,signInAddress,signInReturn,signInAppReturns,signInWithHandler" then
      throw "remoteSetOption: unknown option" && pName
   end if
   put pValue into sOptions[pName]
end remoteSetOption

-- Answers the request. Call it last: it writes the whole answer.
command remoteServe
   local tStatus, tBody, tHeaders, tStarted, tUser, tLeaked
   put the milliseconds into tStarted
   put false into sErrorsInBody
   put false into sWantsToken
   put empty into sResultShape
   put empty into sTokenUser
   put empty into sTokenFile
   put empty into sApiKeyId
   put empty into sApiKeyCalls
   put empty into sSignInId
   put empty into sNewToken
   put empty into sCall
   put false into sBodyRead
   put empty into sOnceKey
   put empty into sOnceFile
   put false into sSignChanged
   put empty into sAudits
   -- a GET for a link to a file (remoteFileLink) is no call: it is
   -- answered with the file, or as any GET is where no link was ever made
   if brLinkAsked() then
      brServeLink tStarted
      exit remoteServe
   end if
   try
      brHandle tStatus, tBody, tHeaders
   catch tError
      brAnswerError 500, "internal", "The server could not complete the call.", brLog("remoteServe", tError), tStatus, tBody
   end try
   -- an answer that holds a secret the handler asked for is not sent
   -- (remoteSecret)
   put brSecretIn(tBody) into tLeaked
   if tLeaked is not empty then
      brAnswerError 500, "internal", "The server could not complete the call.", brLog(sCall, "refused: the answer held the secret" && tLeaked), tStatus, tBody
      put empty into sNewToken
   end if
   -- (a handler that failed between remoteStoreLock and remoteStoreUnlock
   -- holds nobody up)
   brStoreUnlockAll
   if sNewToken is not empty and tStatus is 200 and the last char of tBody is "}" then
      put "," & quote & "token" & quote & ":" & brJSON(sNewToken, "string") & "}" into the last char of tBody
   end if
   put sTokenUser into tUser
   if sSessionOn is true then
      if tUser is empty then put $_SESSION[kSessionUser] into tUser
      -- a session's token goes back with every answer it has a part in,
      -- so that a client holds the new one after a sign-in or sign-out
      if tStatus is 200 and $_SESSION[kSessionToken] is not empty and the last char of tBody is "}" then
         put "," & quote & "csrf" & quote & ":" & brJSON($_SESSION[kSessionToken], "string") & "}" into the last char of tBody
      end if
      stop session
      put false into sSessionOn
   end if
   brReadBodyOut
   brSend tStatus, tBody, tHeaders
   if sOptions["auditFile"] is not empty then
      if sAudits is not empty then
         -- (several calls in one request: a line for each, as if each
         -- had come by itself)
         brAuditCalls
      else
         brAudit tStatus, tUser, the milliseconds - tStarted
      end if
   end if
   brQueueAfter
end remoteServe

-- Answers a webhook: a request that another service sends when
-- something happened there (a payment went through, code was pushed,
-- a message came). It is no call of a client: it comes with no
-- session and no sign-in, in the service's own shape, and what says
-- that it is the service's is a signature made with a secret that only
-- the service and this server have.
--
-- A page of its own, beside the page that clients call, names the
-- handler, the secret and the way of signing, and nothing else:
--
--    <?lc
--    start using stack "../private/jsoncodec.livecodescript"
--    start using stack "../private/beyond-remote-server.livecodescript"
--    remoteApp "../private/shop-app.livecodescript"
--    remoteServeHook "paymentEvent", "payments-hook", "stripe"
--    ?>
--
-- pHandler is a handler of the application script (it need not be, and
-- should not be, exposed to clients). pSecret names the secret in the
-- secrets' file (remote_kit.py secret; several names with commas
-- between, while a secret is being changed for a new one: any of them
-- is taken). pScheme is how the service signs:
--
--   stripe     Stripe: the Stripe-Signature header, the time signed
--              with the body, no older than five minutes
--   github     GitHub: the X-Hub-Signature-256 header
--   standard   Standard Webhooks (webhook-id, webhook-timestamp and
--              webhook-signature headers; a secret that begins whsec_),
--              which many services follow
--   hmac       any other service that signs with HMAC-SHA256: pOptions
--              says how
--   token      a service that signs nothing and sends the secret
--              itself in a header, which pOptions names
--
-- pOptions is an array. For hmac: "header" (the header the signature
-- comes in; it must be given), "encoding" ("hex", or "base64"),
-- "prefix" (what stands before the signature in the header, such as
-- "sha256="), "signed" (what was signed, where it is more than the
-- body: a text with {body} in it once, and {timestamp}, {id} and {url}
-- where they belong, as in "v0:{timestamp}:{body}"), "timestampHeader"
-- and "idHeader" (the headers the time and the delivery's id come in),
-- "idField" (the id's place in a JSON body, as "id" or "event.id"),
-- "url" (this page's address as the service knows it, for {url}),
-- "secretEncoding" ("text", or "base64" or "hex" when the secret is
-- written so and its bytes are the key) and "tolerance" (the seconds a
-- signed time may be old; 300). For token: "header", and "idHeader" or
-- "idField". For stripe and standard: "tolerance".
--
-- The handler is given one parameter, an array: "body" (the bytes as
-- they came), "text" (when they are UTF-8 text), "json" (their value,
-- when the service says they are JSON and they are), "form" (the
-- fields, when they are a web form's), "headers" (an array, each name
-- in small letters), "id" (the delivery's id, where the scheme has
-- one) and "scheme". It is run only when the signature is right.
--
-- What the library sees to:
--   - a request that is not signed right is answered 401 and runs
--     nothing; a time that is signed must be near the server's;
--   - a delivery that has an id is handled once: sent again after it
--     was handled, it is answered as it was and the handler is not
--     run (for the time of the onceLifetime option, a day);
--   - a handler that fails is answered 500, or 422 for remoteFail, and
--     nothing is kept, so the service sends the delivery again and it
--     is handled then; the error goes to the log;
--   - a handler written with "on" or "command" is answered a plain
--     "handled", which is all that most services look for. One that
--     wants an answer of its own gets it from a handler written as a
--     function: an array it returns is the answer as JSON, a text as
--     text, and nothing the plain "handled". (Such a function ends
--     with a return: without one, the engine leaves in its place what
--     the last handler it called returned.)
-- Call it last: it writes the whole answer.
command remoteServeHook pHandler, pSecret, pScheme, pOptions
   local tStatus, tBody, tHeaders, tStarted, tLeaked, tType, tError
   put the milliseconds into tStarted
   put false into sErrorsInBody
   put false into sWantsToken
   put empty into sResultShape
   put empty into sTokenUser
   put empty into sTokenFile
   put empty into sApiKeyId
   put empty into sApiKeyCalls
   put empty into sSignInId
   put empty into sNewToken
   put empty into sCall
   put false into sBodyRead
   put empty into sOnceKey
   put empty into sOnceFile
   put false into sSignChanged
   put empty into sAudits
   put "json" into tType
   brQueueHold
   try
      brHook pHandler, pSecret, pScheme, pOptions, tStatus, tBody, tHeaders, tType
   catch tError
      put "json" into tType
      brAnswerError 500, "internal", "The server could not complete the call.", brLog("remoteServeHook", tError), tStatus, tBody
   end try
   put false into sInHook
   -- an answer that holds a secret is not sent, and not kept either
   put brSecretIn(tBody) into tLeaked
   if tLeaked is not empty then
      put "json" into tType
      brAnswerError 500, "internal", "The server could not complete the call.", brLog(sCall, "refused: the answer held the secret" && tLeaked), tStatus, tBody
   end if
   -- (what its handler put in the queue goes there when it was handled)
   brQueueLetGo (tStatus is 200)
   -- a delivery that was handled is kept under its id; one that was not
   -- is handled when the service sends it again
   if tStatus is 200 then
      if sOnceFile is not empty then
         -- (no session is in a webhook's answer: one that ended a user's
         -- sign-ins is kept like any)
         put false into sSignChanged
         if the number of bytes in textEncode(tBody, "UTF-8") > kOnceMostBytes then
            put line 1 to 3 of sOnceHead & return & "hook json" into sOnceHead
            brOnceFinish 200, "{" & quote & "v" & quote & ":" & kProtocol & "," & quote & "ok" & quote & ":true}"
         else
            put line 1 to 3 of sOnceHead & return & "hook" && tType into sOnceHead
            brOnceFinish tStatus, tBody
         end if
      end if
   else
      brOnceAbandon
   end if
   put empty into sOnceKey
   brStoreUnlockAll
   if sSessionOn is true then
      stop session
      put false into sSessionOn
   end if
   brReadBodyOut
   brSend tStatus, tBody, tHeaders, tType
   if sOptions["auditFile"] is not empty then
      brAudit tStatus, empty, the milliseconds - tStarted
   end if
   brQueueAfter
end remoteServeHook

-- The HMAC-SHA256 of pData under the key pKey: what most services sign
-- a request with, and what a handler signs with what it sends to one.
-- A text is taken as its UTF-8, bytes as they are. The answer is
-- written as "hex" (small letters; so when pEncoding is empty), as
-- "base64", or left as its 32 "bytes".
function remoteHmac pData, pKey, pEncoding
   local tMac, tHex
   if pData is an array or pKey is an array or pKey is empty then
      throw "remoteHmac: the data and the key are texts or bytes, and the key is not empty"
   end if
   if not (pData is strictly a binary string) then put textEncode(pData, "UTF-8") into pData
   if not (pKey is strictly a binary string) then put textEncode(pKey, "UTF-8") into pKey
   put brHmac(pKey, pData) into tMac
   switch pEncoding
      case "bytes"
         return tMac
      case "base64"
         return base64Encode(tMac)
      case "hex"
      case empty
         get binaryDecode("H*", tMac, tHex)
         return tHex
   end switch
   throw "remoteHmac: the encoding is hex, base64 or bytes"
end remoteHmac

----------------------------------------------------------------------
-- What an application handler calls

-- Marks the session as signed in as pUser (any text that is not empty:
-- an id, a name). The session's id is the server's own, never one a
-- request chose, and a new one from here on: a session that was open
-- before the sign-in (whose id someone else may have seen, or put into
-- this browser) is ended, and what the application kept in it is moved
-- to the new one.
command remoteSignIn pUser
   if pUser is empty then
      throw "remoteSignIn: no user"
   end if
   -- (who sends a webhook is a service, with nobody to sign in; a task
   -- of the queue runs for nobody)
   if sInHook is true then
      throw "remoteSignIn: not in the handler of a webhook"
   end if
   if sInTask is true then
      throw "remoteSignIn: not in a task of the queue"
   end if
   put true into sSignChanged
   brTryWorked
   if sWantsToken is true then
      brNewSignInToken pUser
      put brSignInAdd(pUser, "token", sTokenFile) into sSignInId
      exit remoteSignIn
   end if
   local tOldUser, tOldId
   brFreshSession true
   -- (a sign-in made earlier in this same request is in the session
   -- still: it goes, as the one of a session before it went with it)
   put $_SESSION[kSessionUser] into tOldUser
   put $_SESSION[kSessionSignIn] into tOldId
   put pUser into $_SESSION[kSessionUser]
   -- (later than any signing out everywhere there has been, the one
   -- of this same request too)
   put max(the milliseconds, brSignedOutAt(pUser) + 1) into $_SESSION[kSessionSince]
   put brNewToken() into $_SESSION[kSessionToken]
   if tOldId is not empty then brSignInForget tOldUser, tOldId
   put brSignInAdd(pUser, "session", empty) into sSignInId
   if sSignInId is not empty then put sSignInId into $_SESSION[kSessionSignIn]
end remoteSignIn

command remoteSignOut
   -- (nobody is signed in in the handler of a webhook, or in a task)
   if sInHook is true or sInTask is true then exit remoteSignOut
   put true into sSignChanged
   if sTokenFile is not empty then
      delete file sTokenFile
      if sSignInId is not empty then brSignInForget sTokenUser, sSignInId
      put empty into sSignInId
      put empty into sTokenFile
      put empty into sTokenUser
      exit remoteSignOut
   end if
   -- (a key for programs is not ended by a sign-out: remoteUserApiKeyEnd
   -- ends it. The rest of the call is nobody's.)
   if sApiKeyId is not empty then
      put empty into sTokenUser
      exit remoteSignOut
   end if
   -- the signed-in session is ended, and nothing of it kept
   local tUser, tId
   brFreshSession false
   put $_SESSION[kSessionUser] into tUser
   put $_SESSION[kSessionSignIn] into tId
   delete variable $_SESSION[kSessionUser]
   delete variable $_SESSION[kSessionSignIn]
   put brNewToken() into $_SESSION[kSessionToken]
   if tId is not empty then brSignInForget tUser, tId
   put empty into sSignInId
end remoteSignOut

-- Signs pUser out of every session and ends every token there is for
-- them, on every device: for a password that was changed, an account
-- that was closed, a "sign out everywhere" button. The request that
-- calls it is signed out with the rest; call remoteSignIn after it to
-- keep that one caller signed in. The sessions end as each is next
-- used: a time is kept for the user (in the state folder), and a
-- session that signed in before it is no longer signed in.
command remoteSignOutEverywhere pUser
   local tFile, tFolder, tName, tData, tUmask
   if pUser is empty then
      throw "remoteSignOutEverywhere: no user"
   end if
   put brSignedOutFile(pUser) into tFile
   if tFile is empty then
      throw "remoteSignOutEverywhere: no state folder that can be written (the statePath option)"
   end if
   put brPrivateMask() into tUmask
   put the milliseconds into url ("binfile:" & tFile)
   brRestoreMask tUmask
   if there is no file tFile then
      throw "remoteSignOutEverywhere: the time could not be kept"
   end if
   put brStateFolder("tokens") into tFolder
   if tFolder is not empty then
      repeat for each line tName in files(tFolder)
         put url ("binfile:" & tFolder & "/" & tName) into tData
         if textDecode(line 2 to -1 of tData, "UTF-8") is pUser then
            delete file (tFolder & "/" & tName)
         end if
      end repeat
   end if
   brSignInsDrop pUser
   if sTokenUser is pUser then
      put empty into sTokenUser
      put empty into sTokenFile
      put empty into sSignInId
      put true into sSignChanged
   end if
   if sSessionOn is true and $_SESSION[kSessionUser] is pUser then
      delete variable $_SESSION[kSessionUser]
      delete variable $_SESSION[kSessionSignIn]
      put brNewToken() into $_SESSION[kSessionToken]
      put empty into sSignInId
      put true into sSignChanged
   end if
end remoteSignOutEverywhere

-- The user remoteSignIn named for this session or token, or empty.
function remoteUser
   -- (a webhook comes from a service: whatever cookie came with it,
   -- nobody is signed in; nor in a task of the queue, which a call may
   -- run after its answer)
   if sInHook is true or sInTask is true then return empty
   if sTokenUser is not empty then return sTokenUser
   if sWantsToken is true then return empty
   if $_COOKIE[brCookieName()] is empty and sSessionOn is not true then
      return empty
   end if
   brStartSession
   return $_SESSION[kSessionUser]
end remoteUser

----------------------------------------------------------------------
-- Where a user is signed in
--
-- Every sign-in (remoteSignIn) is kept in a list of its user's: when,
-- from what address and with what program, and when it was last used,
-- so that a user can see where they are signed in and end a sign-in
-- they do not know. A session's goes from the list once the session
-- would have ended unused (the sessionLifetime), a token's when the
-- token ends, and a user's fiftieth sign-in ends the one unused
-- longest. A sign-in made before this list was kept is in none: it is
-- left as it was, and remoteSignOutEverywhere ends it.

-- The sign-ins of pUser (as remoteSignIn named them), the one used last
-- first: an array by number of arrays of "id", "kind" ("session" for a
-- browser's cookie, "token" for an app's), "at" and "seen" (in seconds:
-- when it signed in, and when it was last used, to five minutes),
-- "address", "agent" (what the program said it was, 200 characters at
-- most) and "current" (true for the one this request came with).
function remoteSignIns pUser
   local tList, tId, tOrder, tLine, tRows, tCount, tCurrent
   if not brSignInsKept(pUser) then return empty
   put remoteSignInId() into tCurrent
   put brSignInsLive(pUser) into tList
   repeat for each key tId in tList
      put tList[tId]["seen"] & tab & tList[tId]["at"] & tab & tId & return after tOrder
   end repeat
   set the itemDelimiter to tab
   sort lines of tOrder descending numeric by item 2 of each
   sort lines of tOrder descending numeric by item 1 of each
   put 0 into tCount
   repeat for each line tLine in tOrder
      put item 3 of tLine into tId
      if tId is empty then next repeat
      add 1 to tCount
      put tId into tRows[tCount]["id"]
      put tList[tId]["kind"] into tRows[tCount]["kind"]
      put tList[tId]["at"] into tRows[tCount]["at"]
      put tList[tId]["seen"] into tRows[tCount]["seen"]
      put tList[tId]["address"] into tRows[tCount]["address"]
      put tList[tId]["agent"] into tRows[tCount]["agent"]
      put (tId is tCurrent) into tRows[tCount]["current"]
   end repeat
   return tRows
end remoteSignIns

-- The id of the sign-in this request came with (or made), as
-- remoteSignIns lists it; empty for nobody signed in, for a sign-in
-- from before the list was kept, and for a key for programs.
function remoteSignInId
   if remoteUser() is empty then return empty
   return sSignInId
end remoteSignInId

-- Ends one sign-in of pUser: a session is signed in no longer, and a
-- token is taken away. When it is the one this request came with, the
-- request is signed out as well. The result is empty, or no_sign_in
-- for an id that is not one of pUser's.
command remoteSignInEnd pUser, pId
   local tList, tHex, tFolder
   if pId is an array or not matchText(pId, "^s[0-9a-f]{15}\z") or not brSignInsKept(pUser) then return "no_sign_in"
   brStoreLock kSignInsStore, empty, "remoteSignInEnd"
   put brSignInsGet(pUser, "remoteSignInEnd") into tList
   if tList[pId] is not an array then
      brStoreUnlock kSignInsStore, "remoteSignInEnd"
      return "no_sign_in"
   end if
   put tList[pId]["file"] into tHex
   delete variable tList[pId]
   brSignInsPut pUser, tList, "remoteSignInEnd"
   brStoreUnlock kSignInsStore, "remoteSignInEnd"
   if matchText(tHex, "^[0-9a-f]{64}\z") then
      put brStateFolder("tokens") into tFolder
      if tFolder is not empty and there is a file (tFolder & "/" & tHex) then delete file (tFolder & "/" & tHex)
   end if
   if pId is sSignInId then
      put true into sSignChanged
      put empty into sSignInId
      if sTokenFile is not empty then
         put empty into sTokenFile
         put empty into sTokenUser
      else if sSessionOn is true then
         delete variable $_SESSION[kSessionUser]
         delete variable $_SESSION[kSessionSignIn]
         put brNewToken() into $_SESSION[kSessionToken]
      end if
   end if
   return empty
end remoteSignInEnd

-- Whether sign-ins of pUser can be kept: a name the store can key, and
-- a state folder to keep them in.
private function brSignInsKept pUser
   if pUser is empty or pUser is an array or the number of chars of pUser > 300 or matchText(pUser, "[\x00-\x1f]") then return false
   return brStateFolder("store") is not empty
end brSignInsKept

private function brSignInsGet pUser, pWho
   local tList, tFound
   put brStoreGet(kSignInsStore, pUser, tFound, pWho) into tList
   if not tFound or tList is not an array then return empty
   return tList
end brSignInsGet

private command brSignInsPut pUser, pList, pWho
   if pList is an array then
      brStorePut kSignInsStore, pUser, pList, pWho
   else
      brStoreDelete kSignInsStore, pUser, pWho
   end if
end brSignInsPut

-- The seconds a session lasts unused: the page's sessionLifetime, else
-- the engine's.
private function brSessionSeconds
   local tSeconds
   put sOptions["sessionLifetime"] into tSeconds
   if tSeconds is not an integer then put the sessionLifetime into tSeconds
   if tSeconds is not an integer or tSeconds < 60 then put 1440 into tSeconds
   return tSeconds
end brSessionSeconds

-- pUser's sign-ins less those that have ended: a session unused for
-- longer than a session lasts (and the five minutes its last use may
-- lag), a token whose file is gone.
private function brSignInsLive pUser
   local tList, tId, tFolder, tOld
   put brSignInsGet(pUser, "remoteSignIns") into tList
   if tList is not an array then return empty
   put the seconds - brSessionSeconds() - kSignInSeenEvery into tOld
   put brStateFolder("tokens") into tFolder
   repeat for each key tId in tList
      if tList[tId]["kind"] is "token" then
         if tFolder is empty or not matchText(tList[tId]["file"], "^[0-9a-f]{64}\z") or there is no file (tFolder & "/" & tList[tId]["file"]) then
            delete variable tList[tId]
         end if
      else if tList[tId]["seen"] is not an integer or tList[tId]["seen"] < tOld then
         delete variable tList[tId]
      end if
   end repeat
   return tList
end brSignInsLive

-- Keeps a new sign-in of pUser and returns its id; empty when it could
-- not be kept (the sign-in holds all the same, as one from before the
-- list did). pFile is a token's file.
private function brSignInAdd pUser, pKind, pFile
   local tList, tId, tAgent, tOldest, tKey, tHex, tFolder
   if not brSignInsKept(pUser) then return empty
   if pFile is not empty then
      set the itemDelimiter to "/"
      put the last item of pFile into tHex
   end if
   put "s" & char 1 to 15 of brNewToken() into tId
   put char 1 to 200 of replaceText($_SERVER["HTTP_USER_AGENT"], "[\x00-\x1f\x7f]", " ") into tAgent
   try
      brStoreLock kSignInsStore, empty, "remoteSignIn"
      put brSignInsLive(pUser) into tList
      -- (the fiftieth ends the one unused longest)
      repeat while the number of elements of tList >= kSignInsMost
         put empty into tOldest
         repeat for each key tKey in tList
            if tOldest is empty or tList[tKey]["seen"] < tList[tOldest]["seen"] then put tKey into tOldest
         end repeat
         if matchText(tList[tOldest]["file"], "^[0-9a-f]{64}\z") then
            put brStateFolder("tokens") into tFolder
            if tFolder is not empty and there is a file (tFolder & "/" & tList[tOldest]["file"]) then
               delete file (tFolder & "/" & tList[tOldest]["file"])
            end if
         end if
         delete variable tList[tOldest]
      end repeat
      put pKind into tList[tId]["kind"]
      put the seconds into tList[tId]["at"]
      put the seconds into tList[tId]["seen"]
      put brClientAddress() into tList[tId]["address"]
      put tAgent into tList[tId]["agent"]
      put tHex into tList[tId]["file"]
      brSignInsPut pUser, tList, "remoteSignIn"
      brStoreUnlock kSignInsStore, "remoteSignIn"
   catch tError
      brStoreUnlock kSignInsStore, "remoteSignIn"
      get brLog("remoteSignIn", "the sign-in was not listed:" && tError)
      return empty
   end try
   return tId
end brSignInAdd

-- True when the sign-in pId of pUser (or, with pId empty, the one of
-- the token file pFile) is listed; it is then this request's, and its
-- last use is written when the one kept is five minutes old. A token
-- of no listed sign-in is one from before the list.
private function brSignInSeen pUser, pId, pFile
   local tList, tHex, tKey
   if not brSignInsKept(pUser) then return false
   put brSignInsGet(pUser, "a sign-in") into tList
   if pId is empty then
      set the itemDelimiter to "/"
      put the last item of pFile into tHex
      if tHex is empty then return false
      repeat for each key tKey in tList
         if tList[tKey]["file"] is tHex then
            put tKey into pId
            exit repeat
         end if
      end repeat
      if pId is empty then return false
   end if
   if tList[pId] is not an array then return false
   -- (a session unused for longer than a session lasts has ended, and is
   -- listed no longer: it is not brought back)
   if tList[pId]["kind"] is "session" and (tList[pId]["seen"] is not an integer \
         or tList[pId]["seen"] < the seconds - brSessionSeconds() - kSignInSeenEvery) then return false
   put pId into sSignInId
   if tList[pId]["seen"] is an integer and the seconds - tList[pId]["seen"] < kSignInSeenEvery then return true
   try
      brStoreLock kSignInsStore, empty, "a sign-in"
      put brSignInsGet(pUser, "a sign-in") into tList
      if tList[pId] is an array then
         put the seconds into tList[pId]["seen"]
         put brClientAddress() into tList[pId]["address"]
         brSignInsPut pUser, tList, "a sign-in"
      end if
      brStoreUnlock kSignInsStore, "a sign-in"
   catch tError
      brStoreUnlock kSignInsStore, "a sign-in"
   end try
   return true
end brSignInSeen

-- Takes one sign-in of pUser off the list (its session or token was
-- ended by the caller).
private command brSignInForget pUser, pId
   local tList
   if pId is empty or not brSignInsKept(pUser) then exit brSignInForget
   try
      brStoreLock kSignInsStore, empty, "remoteSignOut"
      put brSignInsGet(pUser, "remoteSignOut") into tList
      if tList[pId] is an array then
         delete variable tList[pId]
         brSignInsPut pUser, tList, "remoteSignOut"
      end if
      brStoreUnlock kSignInsStore, "remoteSignOut"
   catch tError
      brStoreUnlock kSignInsStore, "remoteSignOut"
   end try
end brSignInForget

-- Takes every sign-in of pUser off the list (remoteSignOutEverywhere).
private command brSignInsDrop pUser
   if not brSignInsKept(pUser) then exit brSignInsDrop
   brStoreLock kSignInsStore, empty, "remoteSignOutEverywhere"
   brStoreDelete kSignInsStore, pUser, "remoteSignOutEverywhere"
   brStoreUnlock kSignInsStore, "remoteSignOutEverywhere"
end brSignInsDrop

-- For a handler named with remoteOnce, while it runs for a call that
-- came with a key: a text that stands for that key and its caller, 64
-- letters and digits, the same every time the call is sent and never
-- another caller's. Empty for a call with no key. Give it on to a
-- service that takes such a key itself (a payment provider's
-- "Idempotency-Key"), so that what this handler asks of it is done
-- once as well.
function remoteCallKey
   return sOnceKey
end remoteCallKey

-- Counts one more of pWhat (any text: "sign-in ada") and returns 0, or
-- once there have been more than pCount in pSeconds, the seconds until
-- the count starts again. Counted for everyone together, not for each
-- address: for what must hold against many addresses at once, such as
-- the tries at one account's password. Think before refusing on it:
-- anyone can run the count of a name up, and so keep its owner out for
-- as long. The application script calls it.
function remoteTooMany pWhat, pCount, pSeconds
   if pWhat is empty or pCount is not an integer or pCount < 1 or pSeconds is not an integer or pSeconds < 1 then
      throw "remoteTooMany: what is counted, a count and a number of seconds, each 1 or more"
   end if
   return brOverLimit("app" & return & pWhat, pCount & "/" & pSeconds, "everyone")
end remoteTooMany

-- The address the call came from, as the library counts it: the web
-- server's, or with the clientAddressHeader option the one a proxy in
-- front of it names. For an application's own counts with
-- remoteTooMany ("accounts made from" && remoteAddress()).
function remoteAddress
   return brClientAddress()
end remoteAddress

-- What to keep in place of a password: a salted PBKDF2-HMAC-SHA256 of
-- it, 600000 rounds, as text that says so
-- ("pbkdf2-sha256$600000$<salt>$<hash>"). Keep that; never the password.
--
-- A page that sets the passwordScheme option to "argon2id" keeps
-- Argon2id instead, as libsodium writes it ("$argon2id$v=19$m=65536,
-- t=2,p=1$<salt>$<hash>"): made to cost whoever guesses memory as well
-- as time, and some twenty times quicker to check here than the PBKDF2
-- this script works out by itself. It needs the sodium extension in
-- the deployment ("remote_kit.py deploy --with" the folder
-- org.openxtalk.library.sodium), which is loaded when it is needed.
function remotePasswordHash pPassword
   local tSalt, tSaltHex, tHashHex, tRounds
   if brPasswordScheme() is kArgonScheme then
      brNeedSodium "remotePasswordHash"
      return textDecode(sxPwHashStr(textEncode(pPassword, "UTF-8"), "2", sxPwMemInteractive()), "ASCII")
   end if
   put sOptions["passwordRounds"] into tRounds
   if tRounds is not an integer or tRounds < 100000 or tRounds > 5000000 then put kPasswordIterations into tRounds
   put randomBytes(16) into tSalt
   get binaryDecode("H*", tSalt, tSaltHex)
   get binaryDecode("H*", brPBKDF2(textEncode(pPassword, "UTF-8"), tSalt, tRounds), tHashHex)
   return kPasswordScheme & "$" & tRounds & "$" & tSaltHex & "$" & tHashHex
end remotePasswordHash

-- True when pPassword is the one pStored (of remotePasswordHash) was
-- made from. False for anything that is not such a text. A text says
-- its own kind, so one of either kind is checked whatever the
-- passwordScheme option says now (an Argon2id one, where the
-- deployment has the sodium extension; where it has not, the answer is
-- false and the log says why).
function remotePasswordMatches pPassword, pStored
   local tRounds, tSaltHex, tHashHex, tGotHex
   if pStored is not an array and pStored begins with "$argon2id$" then return brArgonMatches(pPassword, pStored)
   set the itemDelimiter to "$"
   if the number of items of pStored is not 4 or item 1 of pStored is not kPasswordScheme then return false
   put item 2 of pStored into tRounds
   put item 3 of pStored into tSaltHex
   put item 4 of pStored into tHashHex
   -- a stored text names its own rounds; one that names too many must
   -- not keep the server busy
   if tRounds is not an integer or tRounds < 1 or tRounds > 5000000 then return false
   if not matchText(tSaltHex, "^([0-9a-f]{2})+\z") or not matchText(tHashHex, "^[0-9a-f]{64}\z") then return false
   get binaryDecode("H*", brPBKDF2(textEncode(pPassword, "UTF-8"), binaryEncode("H*", tSaltHex), tRounds), tGotHex)
   return brSameText(tGotHex, tHashHex)
end remotePasswordMatches

private function brArgonMatches pPassword, pStored
   local tMemory, tPasses, tRight, tWhy
   if pPassword is an array then return false
   -- a stored text names its own cost; one that names too much must
   -- not keep the server busy
   if not matchText(pStored, "^\$argon2id\$v=19\$m=([0-9]{1,7}),t=([0-9]{1,2}),p=1\$[A-Za-z0-9+/]{11,86}\$[A-Za-z0-9+/]{22,86}\z", tMemory, tPasses) then return false
   if tMemory > kArgonMostMemory or tPasses > kArgonMostPasses then return false
   try
      remoteUseExtension kSodiumExtension
      put sxPwHashStrVerify(pStored, textEncode(pPassword, "UTF-8")) into tRight
   catch tWhy
      get brLog("remotePasswordMatches", "a password kept as argon2id could not be checked (the deployment needs the extension" && kSodiumExtension & "):" && tWhy)
      return false
   end try
   return tRight is true
end brArgonMatches

-- The kind of hash the page asks for: the passwordScheme option.
private function brPasswordScheme
   local tScheme
   put the toLower of brOption("passwordScheme", kPasswordScheme) into tScheme
   if tScheme is not kPasswordScheme and tScheme is not kArgonScheme then
      throw "the passwordScheme option is" && kPasswordScheme && "or" && kArgonScheme
   end if
   return tScheme
end brPasswordScheme

-- The kind a kept hash is of.
private function brHashScheme pStored
   if pStored is an array then return empty
   if pStored begins with "$argon2id$" then return kArgonScheme
   set the itemDelimiter to "$"
   return item 1 of pStored
end brHashScheme

private command brNeedSodium pWho
   local tWhy
   try
      remoteUseExtension kSodiumExtension
   catch tWhy
      throw pWho & ": the passwordScheme option is argon2id, which needs the sodium extension (remote_kit.py deploy --with the folder" && kSodiumExtension & "):" && tWhy
   end try
end brNeedSodium

-- Ends the call with an error for the client: a code (letters, digits
-- and _) and a message it may show. Use it for what the user did wrong;
-- a script error is logged and answered without its text.
command remoteFail pCode, pMessage
   if not matchText(pCode, "^[A-Za-z][A-Za-z0-9_]*\z") then
      put "failed" into pCode
   end if
   throw kFailMark & tab & pCode & tab & pMessage
end remoteFail

-- Writes a line to the server's log, where the library's own lines go
-- (the logFile option, or the web server's error log): for what the
-- owner of the server should know and no client is told, such as a
-- payment for an order nobody has. The line says which call it was
-- written in. A text of more than one line is written as one, and at
-- most 2000 characters of it. A text that holds a secret this request
-- asked for is not written: the line names the secret in its place.
command remoteLog pText
   local tLeaked
   if pText is an array then throw "remoteLog: a text"
   -- (looked for in all of the text, before it is cut: a secret that
   -- the cut went through would be written in part; and once more in
   -- the line as it will be written)
   put brSecretIn(pText) into tLeaked
   put replaceText(char 1 to 2000 of pText, "[\x00-\x09\x0B-\x1F\x7F]", " ") into pText
   if tLeaked is empty then put brSecretIn(pText) into tLeaked
   if tLeaked is not empty then
      put "(a line that held the secret" && tLeaked && "was not written)" into pText
   end if
   get brLog(sCall, "note:" && pText)
end remoteLog

-- Says how the value the handler returns is to be written as JSON, as a
-- shape of the JSON Codec library (jsonSetKind makes one). Without it
-- the value's JSON is guessed, as jsonEncode guesses.
command remoteResultShape pShape
   put pShape into sResultShape
end remoteResultShape

----------------------------------------------------------------------
-- The store: what an application keeps between calls
--
-- A call is a new run of the engine, so nothing an application script
-- puts into a variable is there for the next call. The store keeps
-- values by name, in files of the state folder that no web server hands
-- out and only the server's own user can read:
--
--    remoteStorePut "orders", tOrderId, tOrder     -- text or an array
--    put remoteStoreGet("orders", tOrderId) into tOrder
--    put remoteStoreKeys("orders") into tIds       -- a line each
--    remoteStoreDelete "orders", tOrderId
--
-- A store's name and a key are any short text; neither is ever part of
-- a path (a file is named by a digest), so a key can be what a client
-- sent. Keys are told apart as xTalk tells texts apart: "Ada" is "ada".
--
-- For what belongs to whoever is signed in, remoteMine makes a store's
-- name theirs alone:
--
--    remoteStorePut remoteMine("quotes"), tId, tQuote
--
-- A value is written whole or not at all: a call that reads while
-- another writes gets the old value or the new, never a part. To read a
-- value, change it and write it back with no other call coming between
-- (a counter, a list that grows), hold the store's lock:
--
--    remoteStoreLock "counters"
--    put remoteStoreGet("counters", "orders") + 1 into tNumber
--    remoteStorePut "counters", "orders", tNumber
--    remoteStoreUnlock "counters"
--
-- It is made for the thousands of records of a small application. One
-- with more, or that asks questions of its data, uses a database
-- (revOpenDatabase works in a server script as anywhere).

-- Keeps pValue (text, or an array) as pKey of the store pStore.
command remoteStorePut pStore, pKey, pValue
   brStoreCheckName pStore, "remoteStorePut"
   brStorePut pStore, pKey, pValue, "remoteStorePut"
end remoteStorePut

-- Keeps pValue under a new key of the store pStore, and returns the
-- key: for records that have no name of their own (an order, a note).
-- Keys made so sort in the order they were made.
function remoteStoreAdd pStore, pValue
   local tKey
   brStoreCheckName pStore, "remoteStoreAdd"
   put the milliseconds & "-" & char 1 to 8 of brNewToken() into tKey
   brStorePut pStore, tKey, pValue, "remoteStoreAdd"
   return tKey
end remoteStoreAdd

-- What was kept as pKey of the store pStore, or empty.
function remoteStoreGet pStore, pKey
   local tFound
   brStoreCheckName pStore, "remoteStoreGet"
   return brStoreGet(pStore, pKey, tFound, "remoteStoreGet")
end remoteStoreGet

-- True when the store pStore has a pKey (whose value may be empty).
function remoteStoreHas pStore, pKey
   local tFound
   brStoreCheckName pStore, "remoteStoreHas"
   get brStoreGet(pStore, pKey, tFound, "remoteStoreHas")
   return tFound
end remoteStoreHas

-- The keys of the store pStore, a line each, in order.
function remoteStoreKeys pStore
   brStoreCheckName pStore, "remoteStoreKeys"
   return brStoreKeys(pStore, "remoteStoreKeys")
end remoteStoreKeys

-- Everything in the store pStore: an array of its values by their keys.
function remoteStoreAll pStore
   local tKey, tAll, tFound, tValue
   brStoreCheckName pStore, "remoteStoreAll"
   repeat for each line tKey in brStoreKeys(pStore, "remoteStoreAll")
      put brStoreGet(pStore, tKey, tFound, "remoteStoreAll") into tValue
      if tFound then put tValue into tAll[tKey]
   end repeat
   return tAll
end remoteStoreAll

-- Forgets pKey of the store pStore. Nothing happens when there is none.
command remoteStoreDelete pStore, pKey
   brStoreCheckName pStore, "remoteStoreDelete"
   brStoreDelete pStore, pKey, "remoteStoreDelete"
end remoteStoreDelete

-- Holds the store pStore for this request: another request that asks
-- for the same lock waits (pSeconds at most, 10 when none is given,
-- then an error) until remoteStoreUnlock or the end of this request.
-- Reading and writing do not need it and do not wait for it: it is for
-- the calls that agree to take it.
command remoteStoreLock pStore, pSeconds
   brStoreCheckName pStore, "remoteStoreLock"
   brStoreLock pStore, pSeconds, "remoteStoreLock"
end remoteStoreLock

command remoteStoreUnlock pStore
   brStoreCheckName pStore, "remoteStoreUnlock"
   brStoreUnlock pStore, "remoteStoreUnlock"
end remoteStoreUnlock

----------------------------------------------------------------------
-- Files: bytes an application keeps, and takes from and gives to clients
--
-- A picture, a PDF, a document: bytes, where the store above keeps text
-- and arrays. They are kept as the store's values are (whole or not at
-- all, in the state folder, named by a digest), under a store's name
-- and a key of their own; a store's files and its values do not see
-- each other.
--
--    remoteFilePut remoteMine("pictures"), "portrait", tBytes, "image/png"
--    put remoteFileGet(remoteMine("pictures"), "portrait") into tBytes
--    put remoteFileInfo(remoteMine("pictures"), "portrait") into tInfo  -- size, type, kind, seconds
--    put remoteFileKeys(remoteMine("pictures")) into tKeys
--    remoteFileDelete remoteMine("pictures"), "portrait"
--
-- A client sends a file as a parameter the page describes with "file"
-- (remoteParams), and the handler is given its bytes, already held to
-- the size and the kinds the page allows. A handler gives one back with
-- remoteFileAnswer, which the clients turn into bytes again:
--
--    function portrait
--       return remoteFileAnswer(remoteFileGet(remoteMine("pictures"), "portrait"), "portrait.png", "image/png")
--    end portrait
--
-- A file travels inside the call and its answer, so it is for the
-- pictures and documents of an application (16 MB at the very most,
-- and no more than the page's maxRequestBytes lets in), not for video.

-- Keeps the bytes pData as the file pKey of the store pStore. pType is
-- what the application calls its kind (a media type such as
-- "image/png"), kept with it and given back by remoteFileInfo; a short
-- text of one line, or empty.
command remoteFilePut pStore, pKey, pData, pType
   local tRecord
   brStoreCheckName pStore, "remoteFilePut"
   if pData is an array then
      throw "remoteFilePut: a file is bytes, not an array"
   end if
   if the number of bytes of pData > kMaxFileBytes then
      throw "remoteFilePut: a file is" && kMaxFileBytes && "bytes at most"
   end if
   if pType is an array or the number of chars of pType > 200 or matchText(pType, "[\x00-\x1f]") then
      throw "remoteFilePut: a file's type is a short text of one line"
   end if
   -- (kept as bytes whatever the value was made of)
   if pData is strictly a binary string then
      put pData into tRecord["data"]
   else
      put textEncode(pData, "native") into tRecord["data"]
   end if
   put pType into tRecord["type"]
   put the seconds into tRecord["seconds"]
   brStorePut brFileStore(pStore), pKey, tRecord, "remoteFilePut"
end remoteFilePut

-- The bytes of the file pKey of the store pStore, or empty.
function remoteFileGet pStore, pKey
   local tFound, tRecord
   brStoreCheckName pStore, "remoteFileGet"
   put brStoreGet(brFileStore(pStore), pKey, tFound, "remoteFileGet") into tRecord
   if tRecord is not an array then return empty
   return tRecord["data"]
end remoteFileGet

-- What is known of the file pKey of the store pStore: an array of its
-- size in bytes, its type as remoteFilePut was given it, its kind by
-- its first bytes (remoteFileKind) and the seconds it was kept at.
-- Empty when there is no such file.
function remoteFileInfo pStore, pKey
   local tFound, tRecord, tInfo
   brStoreCheckName pStore, "remoteFileInfo"
   put brStoreGet(brFileStore(pStore), pKey, tFound, "remoteFileInfo") into tRecord
   if tRecord is not an array then return empty
   put the number of bytes of tRecord["data"] into tInfo["size"]
   put tRecord["type"] into tInfo["type"]
   put remoteFileKind(tRecord["data"]) into tInfo["kind"]
   put tRecord["seconds"] into tInfo["seconds"]
   return tInfo
end remoteFileInfo

-- The keys of the files of the store pStore, a line each, in order.
function remoteFileKeys pStore
   brStoreCheckName pStore, "remoteFileKeys"
   return brStoreKeys(brFileStore(pStore), "remoteFileKeys")
end remoteFileKeys

-- Forgets the file pKey of the store pStore. Nothing happens when there
-- is none.
command remoteFileDelete pStore, pKey
   brStoreCheckName pStore, "remoteFileDelete"
   brStoreDelete brFileStore(pStore), pKey, "remoteFileDelete"
end remoteFileDelete

-- What the bytes pData are by their own first bytes, whatever they were
-- named: png, jpeg, gif, webp, pdf or zip (which a .docx, an .xlsx and
-- an .odt are too), or empty for anything else. It says what a file
-- starts as, which is what a program that opens it goes by; it is no
-- promise that the rest of the file is sound.
function remoteFileKind pData
   if pData is an array then return empty
   if byte 1 to 8 of pData is numToByte(137) & "PNG" & numToByte(13) & numToByte(10) & numToByte(26) & numToByte(10) then return "png"
   if byte 1 to 3 of pData is numToByte(255) & numToByte(216) & numToByte(255) then return "jpeg"
   if byte 1 to 6 of pData is "GIF87a" or byte 1 to 6 of pData is "GIF89a" then return "gif"
   if byte 1 to 4 of pData is "RIFF" and byte 9 to 12 of pData is "WEBP" then return "webp"
   if byte 1 to 5 of pData is "%PDF-" then return "pdf"
   if byte 1 to 4 of pData is "PK" & numToByte(3) & numToByte(4) then return "zip"
   return empty
end remoteFileKind

-- A handler's answer that is a file: the bytes pData, with the name
-- pName a client may save it under and the type pType (a media type)
-- it is to be taken as. The clients turn it into bytes again
-- (remoteFileData in a stack, BeyondRemote.fileBlob in a page). The name
-- is kept to letters, digits, ".", "_", "-" and spaces, so that it is a
-- file's name and no path wherever it is saved.
function remoteFileAnswer pData, pName, pType
   local tAnswer, tChar, tName
   if pData is an array or the number of bytes of pData > kMaxFileBytes then
      throw "remoteFileAnswer: a file is bytes," && kMaxFileBytes && "at most"
   end if
   repeat for each char tChar in char 1 to 120 of pName
      if matchText(tChar, "[A-Za-z0-9._ -]") then put tChar after tName
      else put "_" after tName
   end repeat
   repeat while char 1 of tName is "."
      delete char 1 of tName
   end repeat
   if tName is empty then put "file" into tName
   if pType is empty or not matchText(pType, "^[A-Za-z0-9][A-Za-z0-9!#$&^_.+-]{0,60}/[A-Za-z0-9][A-Za-z0-9!#$&^_.+-]{0,60}\z") then
      put "application/octet-stream" into pType
   end if
   put base64Encode(pData) into tAnswer["base64"]
   replace return with empty in tAnswer["base64"]
   put tName into tAnswer["name"]
   put the toLower of pType into tAnswer["type"]
   put the number of bytes of pData into tAnswer["size"]
   put true into tAnswer["beyondRemoteFile"]
   return tAnswer
end remoteFileAnswer

-- A link to the file pKey of the store pStore, for whoever has it and
-- for pSeconds (300 when none is given; a week at most): where a call
-- cannot go. A picture in a page (<img src>), a download the browser
-- saves by itself, a link in a letter.
--
--    function portraitLink
--       return remoteFileLink(remoteMine("pictures"), "portrait", 600)
--    end portraitLink
--
-- The link is the page's own name and a signed text, "remote.lc?l=...",
-- to be read from where the page is (the clients do that:
-- remote.linkUrl in a page, remoteLinkUrl in a stack; in a letter, put
-- the site's address before it). The page that calls remoteServe
-- answers a GET for it with the file: no sign-in and no session, so
-- whoever is given the link has the file until the time is over. Give
-- one out as you would the file. Empty when there is no such file.
--
-- pOptions, an array, all of which can be left out: "download" (true:
-- the browser saves the file, where it would show a picture), "name"
-- (the name it is saved under) and "page" (the page's name, for a link
-- made where remoteServe is not what the page calls: a webhook's page,
-- a job's).
--
-- What is served is decided by the file's own first bytes: a png, a
-- jpeg, a gif or a webp is shown as that picture, and everything else
-- is handed over as a download, never as a page of this site.
function remoteFileLink pStore, pKey, pSeconds, pOptions
   local tFile, tOption, tFlags, tName, tPage, tText
   brStoreCheckName pStore, "remoteFileLink"
   if pSeconds is empty then put kLinkSeconds into pSeconds
   if pSeconds is not an integer or pSeconds < 1 or pSeconds > kLinkMostSeconds then
      throw "remoteFileLink: a link lasts from 1 to" && kLinkMostSeconds && "seconds (a week)"
   end if
   if pOptions is not empty and pOptions is not an array then
      throw "remoteFileLink: the options are an array"
   end if
   repeat for each key tOption in pOptions
      if tOption is not among the items of "download,name,page" then
         throw "remoteFileLink: no such option:" && tOption
      end if
   end repeat
   put brStoreThere(brFileStore(pStore), pKey, "remoteFileLink") into tFile
   if tFile is empty then return empty
   put "-" into tFlags
   if pOptions["download"] is true then put "d" into tFlags
   put brLinkName(pOptions["name"]) into tName
   put pOptions["page"] into tPage
   if tPage is empty then
      -- (a webhook's page answers no link, and a job or a task has no page)
      if sInHook is true or sInTask is true or brPageName() is empty then
         throw "remoteFileLink: in a webhook's handler, a job or a task, name the page that clients call (the page option)"
      end if
      put brPageName() into tPage
   end if
   if tPage is an array or not matchText(tPage, "^[A-Za-z0-9][A-Za-z0-9._-]{0,99}\z") then
      throw "remoteFileLink: the page is a file's name, as remote.lc"
   end if
   -- (the record's place in the state folder says which file, in
   -- place of the store's name and the key: a store of a user's own
   -- is named with the user)
   set the itemDelimiter to "/"
   put (the seconds + pSeconds) & "." & tFlags & "." & item -2 of tFile & char 1 to -5 of item -1 of tFile \
         & "." & brBase64Url(textEncode(tName, "UTF-8")) into tText
   return tPage & "?l=" & tText & "." & brBase64Url(brLinkMac(tText, brLinkKey(true)))
end remoteFileLink

-- Ends every link remoteFileLink has given out, at once: the key they
-- were signed with is thrown away for a new one, and whoever follows
-- an old link is told there is no such link. For a link that got
-- where it should not have.
command remoteForgetLinks
   local tKey
   brStoreLock kLinkStore, 10, "remoteForgetLinks"
   get binaryDecode("H*", randomBytes(32), tKey)
   brStorePut kLinkStore, "key", tKey, "remoteForgetLinks"
   brStoreUnlock kLinkStore, "remoteForgetLinks"
   put tKey into sLinkKey
end remoteForgetLinks

-- Backups. Everything the application keeps through this library (its
-- stores, its users, its files) as one value of bytes, and back again.
--
--    function backup      -- exposed as "role:admin"
--       return remoteFileAnswer(remoteBackupData(), "backup.brbackup")
--    end backup
--
--    function restore pBytes      -- a "file" parameter, "role:admin"
--       return remoteRestoreData(pBytes)
--    end restore
--
-- The kit's tool reads and writes the same bytes from a shell
-- ("remote_kit.py backup", "restore"), which is the way for more than a
-- call can carry. Sessions, sign-in tokens and the counts of the limits
-- are not in a backup. Each record in one is whole; records written
-- while it is made may be of before or after, so take a backup that
-- must be of one moment at a quiet one, as a restore must be.
--
-- A backup holds every user's data and the password hashes: who may
-- call a handler that gives one out, or takes one in, is who may read
-- and replace everything.
function remoteBackupData
   local tRoot, tStore, tFolder, tName, tData, tFound, tKey, tHex, tOut, tCount
   put brStateFolder("store") into tRoot
   if tRoot is empty then
      throw "remoteBackupData: no state folder that can be read (the statePath option)"
   end if
   put textEncode(kBackupMark & return & "made" && the seconds & return, "UTF-8") into tOut
   put 0 into tCount
   repeat for each line tStore in folders(tRoot)
      if not matchText(tStore, "^[0-9a-f]{40}\z") then next repeat
      put tRoot & "/" & tStore into tFolder
      repeat for each line tName in files(tFolder)
         if not matchText(tName, "^[0-9a-f]{40}\.rec\z") then next repeat
         put brReadFile(tFolder & "/" & tName) into tData
         get brStoreRead(tData, tFound, tKey)
         if not tFound then next repeat
         get binaryDecode("H*", sha1Digest(tData), tHex)
         put textEncode("record" && tStore && char 1 to 40 of tName && the number of bytes of tData && tHex & return, "UTF-8") \
               & tData & numToByte(10) after tOut
         add 1 to tCount
      end repeat
   end repeat
   -- the last line says how many records, and sums all before it
   get binaryDecode("H*", sha1Digest(tOut), tHex)
   put textEncode("end" && tCount && tHex & return, "UTF-8") after tOut
   return tOut
end remoteBackupData

-- Puts back what a backup holds, and returns how many records that was.
-- Nothing is written unless all of pData is a backup that is whole.
-- What was kept since under other keys stays, unless pReplace is true:
-- then what the backup does not hold is removed, users among it.
function remoteRestoreData pData, pReplace
   local tRoot, tLF, tAt, tEnd, tLine, tRecords, tCount, tBytes, tHex, tFound, tKey, tStore, tName, tUmask, tKept, tHead
   if pData is an array or pData is empty then
      throw "remoteRestoreData: not a backup"
   end if
   put brStateFolder("store") into tRoot
   if tRoot is empty then
      throw "remoteRestoreData: no state folder that can be written (the statePath option)"
   end if
   put numToByte(10) into tLF
   put textEncode(kBackupMark, "UTF-8") & tLF into tHead
   if byte 1 to the number of bytes of tHead of pData is not tHead then
      throw "remoteRestoreData: not a backup"
   end if
   put the number of bytes of tHead + 1 into tAt
   put 0 into tCount
   put false into tKept
   repeat forever
      put byteOffset(tLF, pData, tAt - 1) into tEnd
      if tEnd is 0 or tEnd > 200 then
         throw "remoteRestoreData: the backup is not whole"
      end if
      put textDecode(byte tAt to tAt + tEnd - 2 of pData, "UTF-8") into tLine
      add tEnd to tAt
      if word 1 of tLine is "made" and tCount is 0 and matchText(tLine, "^made [0-9]{1,12}\z") then next repeat
      if word 1 of tLine is "end" then
         get binaryDecode("H*", sha1Digest(byte 1 to tAt - tEnd - 1 of pData), tHex)
         if tLine is not ("end" && tCount && tHex) or tAt is not the number of bytes of pData + 1 then
            throw "remoteRestoreData: the backup is not whole"
         end if
         put true into tKept
         exit repeat
      end if
      if not matchText(tLine, "^record [0-9a-f]{40} [0-9a-f]{40} [0-9]{1,9} [0-9a-f]{40}\z") then
         throw "remoteRestoreData: the backup is not whole"
      end if
      put byte tAt to tAt + word 4 of tLine - 1 of pData into tBytes
      if the number of bytes of tBytes is not word 4 of tLine or byte tAt + word 4 of tLine of pData is not tLF then
         throw "remoteRestoreData: the backup is not whole"
      end if
      add word 4 of tLine + 1 to tAt
      get binaryDecode("H*", sha1Digest(tBytes), tHex)
      if tHex is not word 5 of tLine then
         throw "remoteRestoreData: the backup is not whole"
      end if
      -- a record is one this library wrote, kept where its own key puts it
      get brStoreRead(tBytes, tFound, tKey)
      if tFound then
         get binaryDecode("H*", sha1Digest(textEncode(the toLower of tKey, "UTF-8")), tHex)
      end if
      if not tFound or tHex is not word 3 of tLine then
         throw "remoteRestoreData: the backup is not whole"
      end if
      add 1 to tCount
      put tBytes into tRecords[word 2 of tLine][word 3 of tLine]
   end repeat
   if not tKept then
      throw "remoteRestoreData: the backup is not whole"
   end if

   repeat for each key tStore in tRecords
      if there is no folder (tRoot & "/" & tStore) then
         put brPrivateMask() into tUmask
         create folder (tRoot & "/" & tStore)
         brRestoreMask tUmask
      end if
      if there is no folder (tRoot & "/" & tStore) then
         throw "remoteRestoreData: the store could not be made in the state folder"
      end if
      repeat for each key tName in tRecords[tStore]
         brStoreWrite tRoot & "/" & tStore & "/" & tName & ".rec", tRecords[tStore][tName], "remoteRestoreData"
      end repeat
   end repeat
   if pReplace is true then
      repeat for each line tStore in folders(tRoot)
         if not matchText(tStore, "^[0-9a-f]{40}\z") then next repeat
         repeat for each line tName in files(tRoot & "/" & tStore)
            if not matchText(tName, "^[0-9a-f]{40}\.rec\z") then next repeat
            if tRecords[tStore][char 1 to 40 of tName] is empty then
               delete file (tRoot & "/" & tStore & "/" & tName)
            end if
         end repeat
      end repeat
   end if
   -- (what this request read of the users before is no longer so)
   put empty into sUserIds
   put empty into sOwnedSeen
   return tCount
end remoteRestoreData

-- A folder of the application's own inside the state folder, for what
-- it keeps by itself, such as a database's file. Made for the server's
-- user alone, outside what the web server serves. What is put there is
-- the application's to back up: remoteBackupData holds the library's
-- stores, not this folder.
function remoteDataFolder
   local tFolder
   put brStateFolder("data") into tFolder
   if tFolder is empty then
      throw "remoteDataFolder: no state folder that can be written (the statePath option)"
   end if
   return tFolder
end remoteDataFolder

----------------------------------------------------------------------
-- Databases: SQLite in the data folder, the values apart from the SQL
--
--    function addItem pName, pCount
--       local tDb
--       put remoteDb("shop") into tDb
--       remoteSqlRun tDb, "INSERT INTO items (name, count) VALUES (:1, :2)", pName, pCount
--       return remoteSqlLastId(tDb)
--    end addItem
--
--    function items
--       return remoteSqlRows(remoteDb("shop"), "SELECT id, name, count FROM items ORDER BY name")
--    end items
--
-- A value goes to the database as a value, never as words of the SQL:
-- :1 is the first given after the SQL, :2 the next (or the elements of
-- an array given there, by number). Text goes in and comes out as
-- UTF-8, so a name in any writing is kept as it was typed. A row comes
-- back as an array by its columns' names (NULL is empty), the rows as
-- an array by number: an answer as it stands. What goes wrong throws,
-- with SQLite's words, into the log: "UNIQUE constraint failed" and the
-- like are found with a try. Keep text and numbers in a database, and
-- bytes (pictures, documents) in remoteFilePut, with their names here.
--
-- A request's databases are closed when it ends, and a transaction it
-- began and did not end is undone: an error midway changes nothing.

-- The database pName (a small word): the file pName.sqlite in the data
-- folder, made the first time (pName.2.sqlite once two backups have
-- been put back: see remoteDbRestore). Opened once a request, waiting
-- for another request's write rather than failing (five seconds), with
-- write-ahead logging and foreign keys on.
--
-- Restores may come while it is opened: the file whose number was read
-- can be tidied away by the second restore after it before SQLite
-- holds it (once SQLite holds it, the tidy sees that and leaves it:
-- brDbUnused). So the number is read again once the file is open, and
-- a file two or more behind it, or one that failed to open while a
-- newer came, is closed and the newest opened instead.
function remoteDb pName
   local tDb, tFile, tUmask, tNumber, tTry, tError, tReadOnly, tReadOnlyTries
   if pName is an array or not matchText(pName, "^[a-z][a-z0-9_-]{0,31}\z") then
      throw "remoteDb: a database's name is a small word (a to z, 0 to 9, _ and -)"
   end if
   if sDbs[pName] is not empty then return sDbs[pName]
   put 0 into tTry
   put 0 into tReadOnlyTries
   repeat
      add 1 to tTry
      if tTry > 8 then exit repeat
      put false into tReadOnly
      put brDbNow(pName) into tNumber
      put brDbNumbered(pName, tNumber) into tFile
      put empty into tError
      -- (its files for the server's user alone, like the folder they are in)
      put brPrivateMask() into tUmask
      put revOpenDatabase("sqlite", tFile, , , ) into tDb
      if tDb is not an integer then
         put "remoteDb: the database" && pName && "could not be opened:" && tDb into tError
         -- (revDB's words when the driver itself would not load, which
         -- says nothing of why: on macOS, a quarantined download)
         if tDb contains "invalid database type" then
            put " (the SQLite driver, drivers/dbsqlite beside the server engine, could not be loaded:" && \
                  "on macOS, take the quarantine off the server's folder, as its README.txt says)" after tError
         end if
         put empty into tDb
      else
         try
            brDbDo tDb, "PRAGMA busy_timeout = 5000"
            brDbWal tDb
            brDbDo tDb, "PRAGMA synchronous = NORMAL"
            brDbDo tDb, "PRAGMA foreign_keys = ON"
            put not brDbWritable(tDb) into tReadOnly
         catch tError
            -- (turning the log on is a write: refused the same way)
            if tError contains "readonly" then put true into tReadOnly
         end try
      end if
      brRestoreMask tUmask
      -- (On Windows, SQLite that meets the file while another process
      -- holds it, as a restore renaming it into place does, opens it
      -- read-only and says nothing until the first write: "attempt to
      -- write a readonly database", seen on 2026-12-20. Opened again,
      -- three times at most, 70 milliseconds in all; a file that stays
      -- read-only goes on as it did before.)
      if tReadOnly and tReadOnlyTries < 3 then
         add 1 to tReadOnlyTries
         subtract 1 from tTry
         if tDb is not empty then
            try
               revCloseDatabase tDb
            end try
            put empty into tDb
         end if
         wait 10 * 2 ^ (tReadOnlyTries - 1) milliseconds
         next repeat
      end if
      -- (the database, or the one just before it, which no restore
      -- deletes: kept; an error with no restore between: thrown)
      if tError is empty and brDbNow(pName) <= tNumber + 1 then exit repeat
      if tDb is not empty then
         try
            revCloseDatabase tDb
         end try
         put empty into tDb
      end if
      if tError is not empty and brDbNow(pName) is tNumber then throw tError
      -- (what SQLite left of a file deleted under it)
      if there is no file tFile then brDbForget tFile
   end repeat
   if tDb is empty then throw "remoteDb: the database" && pName && "was put back too many times while it was opened"
   put tDb into sDbs[pName]
   return tDb
end remoteDb

-- Runs a statement that changes something: the result is how many rows
-- it changed. The values for :1, :2 ... follow the SQL.
command remoteSqlRun pDb, pSql
   local tArgs, tDone, tIndex
   if the paramCount >= 3 and param(3) is an array then
      put param(3) into tArgs
   else
      repeat with tIndex = 3 to the paramCount
         put param(tIndex) into tArgs[tIndex - 2]
      end repeat
   end if
   put brDbValues(tArgs) into tArgs
   brDbCheck pDb, pSql, "remoteSqlRun"
   if tArgs is an array then
      revExecuteSQL pDb, pSql, "tArgs"
   else
      revExecuteSQL pDb, pSql
   end if
   put the result into tDone
   if tDone is not an integer then throw "remoteSqlRun:" && tDone
   return tDone
end remoteSqlRun

-- The rows a query finds: an array by number of arrays by column name.
function remoteSqlRows pDb, pSql
   local tArgs, tIndex
   if the paramCount >= 3 and param(3) is an array then
      put param(3) into tArgs
   else
      repeat with tIndex = 3 to the paramCount
         put param(tIndex) into tArgs[tIndex - 2]
      end repeat
   end if
   put brDbValues(tArgs) into tArgs
   brDbCheck pDb, pSql, "remoteSqlRows"
   return brDbRows(pDb, pSql, tArgs, 0, "remoteSqlRows")
end remoteSqlRows

-- The first row a query finds, or empty.
function remoteSqlRow pDb, pSql
   local tArgs, tRows, tIndex
   if the paramCount >= 3 and param(3) is an array then
      put param(3) into tArgs
   else
      repeat with tIndex = 3 to the paramCount
         put param(tIndex) into tArgs[tIndex - 2]
      end repeat
   end if
   put brDbValues(tArgs) into tArgs
   brDbCheck pDb, pSql, "remoteSqlRow"
   put brDbRows(pDb, pSql, tArgs, 1, "remoteSqlRow") into tRows
   return tRows[1]
end remoteSqlRow

-- The first column of the first row a query finds, or empty: a count,
-- a name.
function remoteSqlValue pDb, pSql
   local tArgs, tRows, tIndex
   if the paramCount >= 3 and param(3) is an array then
      put param(3) into tArgs
   else
      repeat with tIndex = 3 to the paramCount
         put param(tIndex) into tArgs[tIndex - 2]
      end repeat
   end if
   put brDbValues(tArgs) into tArgs
   brDbCheck pDb, pSql, "remoteSqlValue"
   put brDbRows(pDb, pSql, tArgs, 1, "remoteSqlValue", true) into tRows
   return tRows[1][1]
end remoteSqlValue

-- The id of the row this request's last INSERT into pDb made.
function remoteSqlLastId pDb
   local tRows
   brDbCheck pDb, "-", "remoteSqlLastId"
   put brDbRows(pDb, "SELECT last_insert_rowid()", empty, 1, "remoteSqlLastId", true) into tRows
   return tRows[1][1]
end remoteSqlLastId

-- A transaction: what is done between remoteSqlBegin and remoteSqlCommit
-- is done whole or not at all, and no other request writes between.
-- remoteSqlRollback undoes it; so does an error, and the end of the
-- request without a commit.
command remoteSqlBegin pDb
   brDbCheck pDb, "-", "remoteSqlBegin"
   brDbDo pDb, "BEGIN IMMEDIATE"
end remoteSqlBegin

command remoteSqlCommit pDb
   brDbCheck pDb, "-", "remoteSqlCommit"
   brDbDo pDb, "COMMIT"
end remoteSqlCommit

command remoteSqlRollback pDb
   brDbCheck pDb, "-", "remoteSqlRollback"
   brDbDo pDb, "ROLLBACK"
end remoteSqlRollback

-- Brings the database's tables to what the application needs, by steps:
-- pSteps is an array by number of SQL texts (a step may be several
-- statements). Each step runs once, in order, in a transaction of its
-- own, and is kept as run in the table remote_migrations; a request
-- that comes while another runs one waits for it. A step that ran is
-- never changed (that is refused, so add a step instead), and a
-- database that ran more steps than pSteps has (a later script's) is
-- refused too. Call it at the start of the handlers that use the
-- database: when every step has run it reads one table. The result is
-- how many steps ran now.
command remoteSqlMigrate pDb, pSteps
   local tCount, tStep, tHash, tDone, tRan, tMost
   brDbCheck pDb, "-", "remoteSqlMigrate"
   if pSteps is not an array then throw "remoteSqlMigrate: the steps are an array, by number"
   put the number of elements of pSteps into tCount
   repeat with tStep = 1 to tCount
      if pSteps[tStep] is empty or pSteps[tStep] is an array then
         throw "remoteSqlMigrate: the steps are an array by number, from 1, each the SQL of one step"
      end if
   end repeat
   brDbDo pDb, "CREATE TABLE IF NOT EXISTS remote_migrations (step INTEGER PRIMARY KEY, sha TEXT NOT NULL, at INTEGER NOT NULL)"
   -- (most often all have run: one read, no lock)
   put brDbRows(pDb, "SELECT COUNT(*), COALESCE(MAX(step), 0) FROM remote_migrations", empty, 1, "remoteSqlMigrate", true) into tDone
   if tDone[1][1] is tCount and tDone[1][2] is tCount then
      put brDbRows(pDb, "SELECT step, sha FROM remote_migrations ORDER BY step", empty, 0, "remoteSqlMigrate", true) into tDone
      repeat with tStep = 1 to tCount
         if tDone[tStep][2] is not brDbStepHash(pSteps[tStep]) then
            throw "remoteSqlMigrate: step" && tStep && "is not the step that ran: a step that ran is never changed (add one instead)"
         end if
      end repeat
      return 0
   end if
   put 0 into tRan
   repeat with tStep = 1 to tCount
      put brDbStepHash(pSteps[tStep]) into tHash
      brDbDo pDb, "BEGIN IMMEDIATE"
      try
         put brDbRows(pDb, "SELECT COALESCE(MAX(step), 0) FROM remote_migrations", empty, 1, "remoteSqlMigrate", true) into tMost
         put tMost[1][1] into tMost
         if tMost > tCount then
            throw "remoteSqlMigrate: the database ran" && tMost && "steps, and this script has" && tCount && "(it is of a later script)"
         end if
         put brDbRows(pDb, "SELECT sha FROM remote_migrations WHERE step = " & tStep, empty, 1, "remoteSqlMigrate", true) into tDone
         if tDone[1][1] is not empty then
            if tDone[1][1] is not tHash then
               throw "remoteSqlMigrate: step" && tStep && "is not the step that ran: a step that ran is never changed (add one instead)"
            end if
         else
            if tMost is not tStep - 1 then throw "remoteSqlMigrate: the steps that ran are not 1 to" && tMost
            revExecuteSQL pDb, pSteps[tStep]
            if the result is not an integer then throw "remoteSqlMigrate: step" && tStep & ":" && the result
            revExecuteSQL pDb, "INSERT INTO remote_migrations (step, sha, at) VALUES (" & tStep & ", '" & tHash & "', " & the seconds & ")"
            if the result is not an integer then throw "remoteSqlMigrate: step" && tStep & ":" && the result
            add 1 to tRan
         end if
         brDbDo pDb, "COMMIT"
      catch tError
         revExecuteSQL pDb, "ROLLBACK"
         throw tError
      end try
   end repeat
   return tRan
end remoteSqlMigrate

-- The database pName at one moment, as bytes: a backup of it, made
-- while requests go on (SQLite's VACUUM INTO). The bytes are an SQLite
-- file. Who may call a handler that gives one out may read all of it.
function remoteDbBackup pName
   local tDb, tFile, tData, tUmask
   put remoteDb(pName) into tDb
   put remoteDataFolder() & "/." & pName & "-backup-" & char 1 to 16 of brNewToken() & ".sqlite" into tFile
   put tFile into tData
   replace "'" with "''" in tData
   put brPrivateMask() into tUmask
   try
      brDbDo tDb, "VACUUM INTO '" & tData & "'"
   catch tError
      brRestoreMask tUmask
      if there is a file tFile then delete file tFile
      throw tError
   end try
   brRestoreMask tUmask
   put brReadFile(tFile) into tData
   delete file tFile
   if byte 1 to 16 of tData is not ("SQLite format 3" & numToByte(0)) then
      throw "remoteDbBackup: the copy of" && pName && "could not be read"
   end if
   return tData
end remoteDbBackup

-- Puts back a database from what remoteDbBackup gave, in place of the
-- one there: the bytes are checked to be a whole SQLite file first,
-- and nothing is changed when they are not. Requests may go on while
-- it is done: each works with the database before or the one put back,
-- whole, never a mix of the two.
--
-- A database's file is never replaced under a request that has it
-- open, which SQLite does not survive (a request that opened the old
-- file goes on writing a log beside the new one). The one put back is
-- moved in under the next number instead, pName.1.sqlite, then
-- pName.2.sqlite, and that move is the one moment remoteDb's answer
-- changes; a request that opened the one before finishes with it (so
-- what it writes then is gone with it, as a write a moment before the
-- restore would be). The number is written down in pName.now for the
-- requests after. The database it replaced stays beside it until the
-- next restore: a way back from a wrong one. The ones before that are
-- deleted then, each only when no request has it open (brDbUnused): a
-- file deleted under a request answers it with an error, and one in
-- use is left for a later restore.
command remoteDbRestore pName, pData
   local tDb, tTemp, tCheck, tUmask, tNumber, tNew, tOld
   if pName is an array or not matchText(pName, "^[a-z][a-z0-9_-]{0,31}\z") then
      throw "remoteDbRestore: a database's name is a small word (a to z, 0 to 9, _ and -)"
   end if
   if pData is an array or byte 1 to 16 of pData is not ("SQLite format 3" & numToByte(0)) then
      throw "remoteDbRestore: not an SQLite database"
   end if
   put remoteDataFolder() & "/." & pName & "-restore-" & char 1 to 16 of brNewToken() & ".sqlite" into tTemp
   put brPrivateMask() into tUmask
   put pData into url ("binfile:" & tTemp)
   brRestoreMask tUmask
   -- (whole, before anything is changed)
   put revOpenDatabase("sqlite", tTemp, , , ) into tDb
   if tDb is not an integer then
      brDbForget tTemp
      throw "remoteDbRestore: not an SQLite database"
   end if
   try
      put brDbRows(tDb, "PRAGMA integrity_check", empty, 1, "remoteDbRestore", true) into tCheck
      put tCheck[1][1] into tCheck
      -- (one file, its log in it, until remoteDb opens it)
      revExecuteSQL tDb, "PRAGMA journal_mode = DELETE"
   catch tError
      -- (a file cut short is not even read)
      put tError into tCheck
   end try
   revCloseDatabase tDb
   if tCheck is not "ok" then
      brDbForget tTemp
      throw "remoteDbRestore: the database is not whole:" && tCheck
   end if
   -- one restore at a time, so that two never take one number
   try
      brStoreLock kDbRestoreStore, 30, "remoteDbRestore"
   catch tError
      brDbForget tTemp
      throw tError
   end try
   put brDbNow(pName) into tOld
   put tOld + 1 into tNumber
   put brDbNumbered(pName, tNumber) into tNew
   -- (this request's own way into the one before: closed, so that
   -- remoteDb opens the one put back)
   if sDbs[pName] is not empty then
      try
         revExecuteSQL sDbs[pName], "ROLLBACK"
         revCloseDatabase sDbs[pName]
      end try
      delete variable sDbs[pName]
   end if
   if there is a file tNew or not brQueueMove(tTemp, tNew) then
      brDbForget tTemp
      brStoreUnlock kDbRestoreStore, "remoteDbRestore"
      throw "remoteDbRestore: the database could not be put in its place"
   end if
   -- Put back. What follows only tidies: the number written down (a
   -- request that finds it missing or behind goes by the files), then
   -- the files before the one replaced, once the number is there.
   try
      brStoreWrite remoteDataFolder() & "/" & pName & ".now", tNumber, "remoteDbRestore"
      repeat for each line tOld in brDbNumbers(pName)
         if tOld < tNumber - 1 and brDbUnused(brDbNumbered(pName, tOld)) then brDbForget brDbNumbered(pName, tOld)
      end repeat
      -- (the one replaced is kept, as one file: the log SQLite left
      -- beside it, when the last two requests closed it at one moment
      -- or one died with it open, is folded into it once no request
      -- has it open. Left as it was, the two log files stayed beside a
      -- file nothing opens again: seen on Linux arm64, 2026-12-19.)
      get brDbUnused(brDbNumbered(pName, tNumber - 1))
   end try
   brStoreUnlock kDbRestoreStore, "remoteDbRestore"
end remoteDbRestore

-- The number of the database pName's file now (0: pName.sqlite): what
-- pName.now says, and any put back since, one by one. When it says
-- nothing that is there (no restore yet, or one writing it at this
-- moment), the files in the folder say.
private function brDbNow pName
   local tPrefix, tNumber
   put remoteDataFolder() & "/" & pName into tPrefix
   if there is a file (tPrefix & ".now") then
      put line 1 of brReadFile(tPrefix & ".now") into tNumber
   else if there is a file (tPrefix & ".sqlite") then
      put 0 into tNumber
   end if
   if not matchText(tNumber, "^(0|[1-9][0-9]{0,8})\z") then
      put empty into tNumber
   else if there is no file (brDbNumbered(pName, tNumber)) then
      put empty into tNumber
   end if
   if tNumber is empty then
      put the last line of brDbNumbers(pName) into tNumber
      if tNumber is empty then put 0 into tNumber
   end if
   repeat while there is a file (brDbNumbered(pName, tNumber + 1))
      add 1 to tNumber
   end repeat
   return tNumber
end brDbNow

private function brDbNumbered pName, pNumber
   if pNumber is 0 then return remoteDataFolder() & "/" & pName & ".sqlite"
   return remoteDataFolder() & "/" & pName & "." & pNumber & ".sqlite"
end brDbNumbered

-- The numbers of the database pName's files in the folder, smallest
-- first, a line each.
private function brDbNumbers pName
   local tName, tNumbers, tNumber
   repeat for each line tName in files(remoteDataFolder())
      if tName is (pName & ".sqlite") then
         put 0 & return after tNumbers
      else if tName begins with (pName & ".") and tName ends with ".sqlite" then
         put char (the number of chars of pName) + 2 to -8 of tName into tNumber
         if matchText(tNumber, "^[1-9][0-9]{0,8}\z") then put tNumber & return after tNumbers
      end if
   end repeat
   sort lines of tNumbers numeric
   return tNumbers
end brDbNumbers

-- Whether no request has the database file pFile open, so that it can
-- be deleted: a request that has (remoteDb's write-ahead logging) holds
-- a lock on it while it is open, and the log cannot be turned off
-- under that lock. A file in use is left for a later restore to tidy.
private function brDbUnused pFile
   local tDb, tUmask, tMode
   if there is no file pFile then return false
   put brPrivateMask() into tUmask
   put revOpenDatabase("sqlite", pFile, , , ) into tDb
   brRestoreMask tUmask
   if tDb is not an integer then return false
   try
      brDbDo tDb, "PRAGMA busy_timeout = 0"
      put brDbRows(tDb, "PRAGMA journal_mode = DELETE", empty, 1, "remoteDbRestore", true) into tMode
      put tMode[1][1] into tMode
   catch tMode
   end try
   revCloseDatabase tDb
   return tMode is "delete"
end brDbUnused

-- Deletes a database file the library made for a moment, with the
-- files SQLite keeps beside one.
private command brDbForget pFile
   local tEnd
   repeat for each item tEnd in ",-journal,-wal,-shm"
      if there is a file (pFile & tEnd) then delete file (pFile & tEnd)
   end repeat
end brDbForget

-- The values for :1, :2 ... as the database is given them: an array by
-- number, each text as UTF-8; empty for none. (A value that is itself
-- an array is no value: refused.)
private function brDbValues pArgs
   local tKey, tOut
   if pArgs is not an array then return empty
   repeat for each key tKey in pArgs
      if tKey is not an integer or tKey < 1 then throw "remoteSql: the values are given by number, from 1"
      if pArgs[tKey] is an array then throw "remoteSql: a value is a text or a number, not an array"
      put textEncode(pArgs[tKey], "UTF-8") into tOut[tKey]
   end repeat
   return tOut
end brDbValues

private command brDbCheck pDb, pSql, pWho
   if pDb is an array or pDb is not among the lines of brDbOpen() then
      throw pWho & ": not a database remoteDb opened in this request"
   end if
   if pSql is empty or pSql is an array then throw pWho & ": no SQL"
end brDbCheck

private function brDbOpen
   local tName, tOpen
   repeat for each key tName in sDbs
      put sDbs[tName] & return after tOpen
   end repeat
   return tOpen
end brDbOpen

-- Turns write-ahead logging on. A file in the other mode is turned by
-- the first request alone, and SQLite answers "database is locked" to
-- requests that open it at that moment without the busy timeout's
-- wait (eight that migrate a new database at once met it): they wait
-- here instead, five seconds at most in all, as for any write. (A try
-- that met another's lock would itself wait out the busy timeout, so
-- that is off while it tries, and the five seconds are the clock's.)
private command brDbWal pDb
   local tUntil, tResult
   brDbDo pDb, "PRAGMA busy_timeout = 0"
   put the milliseconds + 5000 into tUntil
   repeat forever
      revExecuteSQL pDb, "PRAGMA journal_mode = WAL"
      put the result into tResult
      if tResult is an integer then
         brDbDo pDb, "PRAGMA busy_timeout = 5000"
         exit brDbWal
      end if
      if not (tResult contains "locked" or tResult contains "busy") then exit repeat
      if the milliseconds >= tUntil then exit repeat
      wait 20 milliseconds
   end repeat
   throw "remoteDb: PRAGMA journal_mode = WAL:" && tResult
end brDbWal

-- Whether SQLite opened pDb for writing. A connection opened read-only
-- begins a write transaction as any other, and refuses the first
-- write in it: the database's own user_version, set to what it is in a
-- transaction undone at once, changes nothing. (A write of another
-- request in the way, with no wait for it here, says it can write.)
private function brDbWritable pDb
   local tVersion, tResult
   put brDbRows(pDb, "PRAGMA user_version", empty, 1, "remoteDb", true) into tVersion
   put tVersion[1][1] into tVersion
   if tVersion is not an integer then return true
   brDbDo pDb, "PRAGMA busy_timeout = 0"
   revExecuteSQL pDb, "BEGIN IMMEDIATE"
   put the result into tResult
   if tResult is an integer then
      revExecuteSQL pDb, "PRAGMA user_version = " & tVersion
      put the result into tResult
      revExecuteSQL pDb, "ROLLBACK"
   end if
   brDbDo pDb, "PRAGMA busy_timeout = 5000"
   return not (tResult contains "readonly")
end brDbWritable

-- Runs SQL of the library's own (no values), and throws when it fails.
private command brDbDo pDb, pSql
   revExecuteSQL pDb, pSql
   if the result is not an integer then throw "remoteDb:" && pSql & ":" && the result
end brDbDo

-- The rows of a query: by column name, or by number when pByNumber is
-- true (or the names cannot be told apart); pMost rows at most (0: all).
private function brDbRows pDb, pSql, pArgs, pMost, pWho, pByNumber
   local tCursor, tRows, tCount, tColumns, tNames, tColumn, tValue, tKey
   if pArgs is an array then
      put revQueryDatabase(pDb, pSql, "pArgs") into tCursor
   else
      put revQueryDatabase(pDb, pSql) into tCursor
   end if
   if tCursor is not an integer then throw pWho & ":" && tCursor
   try
      put revDatabaseColumnCount(tCursor) into tColumns
      put revDatabaseColumnNames(tCursor) into tNames
      if the number of items of tNames is not tColumns then put true into pByNumber
      put 0 into tCount
      repeat until revQueryIsAtEnd(tCursor)
         add 1 to tCount
         repeat with tColumn = 1 to tColumns
            if pByNumber is true then
               put tColumn into tKey
            else
               put item tColumn of tNames into tKey
            end if
            put revDatabaseColumnNumbered(tCursor, tColumn) into tValue
            if tValue is not empty then put textDecode(tValue, "UTF-8") into tValue
            put tValue into tRows[tCount][tKey]
         end repeat
         if pMost > 0 and tCount >= pMost then exit repeat
         revMoveToNextRecord tCursor
      end repeat
   catch tError
      revCloseCursor tCursor
      throw pWho & ":" && tError
   end try
   revCloseCursor tCursor
   return tRows
end brDbRows

-- A step's SQL as remoteSqlMigrate keeps it: its SHA-256, as hex.
private function brDbStepHash pSql
   local tHex
   get binaryDecode("H*", messageDigest(textEncode(pSql, "UTF-8"), "sha-256"), tHex)
   return tHex
end brDbStepHash

-- Closes this request's databases (brStoreUnlockAll): a transaction
-- left open is undone.
private command brDbCloseAll
   local tName
   if sDbs is not an array then exit brDbCloseAll
   repeat for each key tName in sDbs
      try
         revExecuteSQL sDbs[tName], "ROLLBACK"
         revCloseDatabase sDbs[tName]
      end try
   end repeat
   put empty into sDbs
end brDbCloseAll

-- Jobs. Work that is done by the clock and not for a caller (a tidy-up
-- each night, a report each week) is a handler of the application
-- script like any other, run from a shell or by cron through a small
-- script of its own that is kept in the private folder:
--
--    <?lc
--    start using stack "jsoncodec.livecodescript"
--    start using stack "beyond-remote-server.livecodescript"
--    remoteApp "my-app.livecodescript"
--    remoteJob "nightlyTidy"
--    ?>
--
-- and in the crontab of the web server's user:
--
--    15 3 * * *  cd /path/to/private && /path/to/oxt-beyond-server jobs.lc
--
-- remoteJob runs the handler (with the parameters given after its name)
-- and leaves in the result: empty when it ran, "running" when an
-- earlier run of the same job has not ended (nothing is run then), or
-- "failed" when the handler threw (the error is logged as a call's is).
-- What the handler returns is written to the standard output. It is
-- never run for a request: a script that calls it through a web server
-- gets an error.
command remoteJob pHandler
   local tKind, tLock, tUmask, tWhy, tP, tIndex, tValue, tHow
   if the keys of $_SERVER is not empty then
      throw "remoteJob: a job is run from a shell or by cron, never for a request"
   end if
   if sAppFile is empty then
      throw "remoteJob: remoteApp first"
   end if
   if not brIsHandlerName(pHandler) then
      throw "remoteJob: not a handler name:" && pHandler
   end if
   put brAppHandlerKind(pHandler) into tKind
   if tKind is empty then
      throw "remoteJob: the application script has no handler" && pHandler
   end if
   put brJobLock(pHandler) into tLock
   if tLock is empty then
      throw "remoteJob: no state folder that can be written (the statePath option)"
   end if
   put brPrivateMask() into tUmask
   create folder tLock
   put the result into tWhy
   brRestoreMask tUmask
   if tWhy is not empty or there is no folder tLock then
      -- (a run that died left its lock: after kJobStaleSeconds it is
      -- taken away, and the run after that one works again)
      if brStoreLockAge(tLock) > kJobStaleSeconds then delete folder tLock
      return "running"
   end if
   repeat with tIndex = 2 to min(the paramCount, kMaxParams + 1)
      put param(tIndex) into tP[tIndex - 1]
   end repeat
   brQueueHold
   try
      if tKind is "function" then
         dispatch function pHandler to stack sAppStack with tP[1], tP[2], tP[3], tP[4], tP[5], tP[6], tP[7], tP[8]
      else
         dispatch command pHandler to stack sAppStack with tP[1], tP[2], tP[3], tP[4], tP[5], tP[6], tP[7], tP[8]
      end if
      put it into tHow
      put the result into tValue
   catch tError
      if tError begins with kFailMark & tab then
         set the itemDelimiter to tab
         put item 2 of tError & ":" && item 3 to -1 of tError into tError
      end if
      get brLog("job" && pHandler, tError)
      brQueueLetGo false
      brStoreUnlockAll
      delete folder tLock
      return "failed"
   end try
   -- (what it put in the queue goes there now it has ended well)
   brQueueLetGo true
   brStoreUnlockAll
   delete folder tLock
   if tValue is not empty and tValue is not an array then
      write tValue & return to stdout
   end if
   return empty
end remoteJob

-- Clears away what the library no longer needs: sign-in tokens that
-- have ended, the counts of limits whose time has passed and the
-- answers kept for calls with keys (remoteOnce) past their time. The
-- library does each by itself now and then; a job that calls this does
-- it by the clock. Returns nothing.
command remoteTidy
   local tFolder
   brSweepTokens
   put brStateFolder("rate") into tFolder
   if tFolder is not empty then brSweepRateFolder tFolder
   put brStateFolder("mail") into tFolder
   if tFolder is not empty then brSweepRateFolder tFolder
   brSweepOnce
end remoteTidy

-- The folder that is a job's lock: state/jobs/<a digest of its name>/lock.
private function brJobLock pHandler
   local tFolder, tHex, tUmask
   put brStateFolder("jobs") into tFolder
   if tFolder is empty then return empty
   get binaryDecode("H*", sha1Digest(textEncode(the toLower of pHandler, "UTF-8")), tHex)
   put "/" & tHex after tFolder
   if there is no folder tFolder then
      put brPrivateMask() into tUmask
      create folder tFolder
      brRestoreMask tUmask
   end if
   if there is no folder tFolder then return empty
   return tFolder & "/lock"
end brJobLock

----------------------------------------------------------------------
-- The queue: work a call leaves for later
--
-- A call that would make its caller wait for slow work (a letter to
-- each of five hundred people, a report, a message to another service
-- that may be down) puts the work in the queue and answers at once:
--
--    command placeOrder pItems
--       ...
--       remoteQueueAdd "sendReceipt", tOrder
--    end placeOrder
--
--    command sendReceipt pOrder, pTask
--       remoteMail pOrder["email"], "Your order", ...
--    end sendReceipt
--
-- A task is a handler of the application script and a value (a text or
-- an array) it is given, with an array about the task after it: "id",
-- "try" (1 the first time), "added" (the seconds when it was added)
-- and "user" (who was signed in to the call that added it; nobody is
-- signed in while it runs). It runs later, from a shell or by cron,
-- through a small page in the private folder:
--
--    <?lc
--    start using stack "jsoncodec.livecodescript"
--    start using stack "beyond-remote-server.livecodescript"
--    remoteApp "my-app.livecodescript"
--    remoteQueueRun
--    ?>
--
-- and in the crontab of the web server's user, once a minute:
--
--    * * * * *  cd /path/to/private && /path/to/oxt-beyond-server queue.lc
--
-- A host with no cron can have calls run it instead: with the option
-- queueAfterRequests set to some seconds (1 to 10), one call in a
-- minute runs what is due for that long once its answer is written.
-- The engine sends an answer when the page ends, so that caller waits
-- that much longer.
--
-- What the library sees to:
--   - a task added by a call, a webhook's handler, a job or another
--     task waits until that has ended, and is thrown away when it
--     failed: a call that was refused leaves no letter to be sent, and
--     a webhook the service sends again adds its task once;
--   - each task is run by one runner, of however many run at once;
--   - a task whose handler throws is tried again later, 1, 2, 4 ...
--     minutes later (the option queueRetrySeconds, 60, is the first
--     wait; six hours at most), up to its tries (queueTries, 8), and
--     then given up: it is kept among the failed, with its error's
--     reference in the log, until remoteQueueRetry or remoteQueueForget;
--   - a handler that calls remoteFail is given up at once: what it said
--     will not change by trying again;
--   - a task whose run has not ended after an hour is taken to have died
--     with its runner and is tried again (so a task must not run longer);
--   - remoteCallKey, in a task, is the same at every try of it, for a
--     service that takes such a key (a payment provider's
--     "Idempotency-Key"), so that what a try that died half way asked of
--     it is not done twice;
--   - at most queueMost tasks (10000) wait at once; a call that would
--     add more fails, as it does for data over 256 KiB.
-- A task writes nothing: what it puts or returns goes nowhere.

-- Puts a task in the queue: the handler pHandler of the application
-- script, run later with pData (a text or an array) and an array about
-- the task. pSeconds puts it off (0, the most thirty days). The id of
-- the task is in the result.
command remoteQueueAdd pHandler, pData, pSeconds
   local tWaiting, tWhere, tCount, tData, tId, tName, tUser
   if sAppFile is empty then
      throw "remoteQueueAdd: remoteApp first"
   end if
   if not brIsHandlerName(pHandler) then
      throw "remoteQueueAdd: not a handler name:" && pHandler
   end if
   if brAppHandlerKind(pHandler) is empty then
      throw "remoteQueueAdd: the application script has no handler" && pHandler
   end if
   if pSeconds is empty then put 0 into pSeconds
   if pSeconds is not an integer or pSeconds < 0 or pSeconds > kQueueMostDelay then
      throw "remoteQueueAdd: the seconds to put a task off are a whole number from 0 to" && kQueueMostDelay && "(thirty days)"
   end if
   put brQueueFolder("waiting") into tWaiting
   if tWaiting is empty then
      throw "remoteQueueAdd: no state folder that can be written (the statePath option)"
   end if
   put brQueueCount(tWaiting) into tCount
   if sQueueHolding is true then
      put brQueueFolder("held") into tWhere
      if tWhere is empty then
         throw "remoteQueueAdd: no state folder that can be written (the statePath option)"
      end if
      add brQueueCount(tWhere) to tCount
   else
      put tWaiting into tWhere
   end if
   if tCount >= brQueueOption("queueMost", kQueueMost, 1, 1000000) then
      throw "remoteQueueAdd: the queue holds as many tasks as it may (the queueMost option)"
   end if
   if sInTask is not true and sInHook is not true then put remoteUser() into tUser
   put brTaskBytes(pHandler, 0, the seconds, tUser, empty, pData) into tData
   if the number of bytes in tData > kQueueMostBytes then
      throw "remoteQueueAdd: a task's data is at most" && kQueueMostBytes && "bytes"
   end if
   put brNewId(24) into tId
   put brQueueTime(the milliseconds + pSeconds * 1000) & "-" & tId into tName
   brStoreWrite tWhere & "/" & tName & ".task", tData, "remoteQueueAdd"
   if sQueueHolding is true then put true into sQueueHeld[tName]
   return tId
end remoteQueueAdd

-- Runs the tasks that are due, one after another, for pSeconds at most
-- (50 when it is given none: a cron line that starts it each minute
-- never has two at once for long; a task already begun is run to its
-- end). From a shell or by cron, never for a request. The result says
-- what was done: "3 done, 1 to try again, 0 given up".
command remoteQueueRun pSeconds
   local tDone, tAgain, tGaveUp
   if the keys of $_SERVER is not empty then
      throw "remoteQueueRun: the queue is run from a shell or by cron, never for a request (calls run it with the queueAfterRequests option)"
   end if
   if sAppFile is empty then
      throw "remoteQueueRun: remoteApp first"
   end if
   if pSeconds is empty then put kQueueRunSeconds into pSeconds
   if pSeconds is not an integer or pSeconds < 1 or pSeconds > 3600 then
      throw "remoteQueueRun: the seconds to run for are a whole number from 1 to 3600"
   end if
   if brQueueFolder("running") is empty then
      throw "remoteQueueRun: no state folder that can be written (the statePath option)"
   end if
   brQueueRun pSeconds, tDone, tAgain, tGaveUp
   return tDone && "done," && tAgain && "to try again," && tGaveUp && "given up"
end remoteQueueRun

-- How the queue stands, for a page of the people who run the server:
-- an array of "due" (tasks that could run now), "waiting" (put off, or
-- waiting to be tried again), "running", "failed" (given up),
-- "oldestDue" (the seconds the task that has been due longest has
-- waited; 0 when none is due) and "lastRun" (the seconds since the
-- queue was last run, by cron or by a call; empty when never).
function remoteQueueStatus
   local tStatus, tFolder, tName, tNow, tOldest, tWhen
   put 0 into tStatus["due"]
   put 0 into tStatus["waiting"]
   put 0 into tStatus["running"]
   put 0 into tStatus["failed"]
   put 0 into tStatus["oldestDue"]
   put empty into tStatus["lastRun"]
   put brQueueFolder(empty) into tFolder
   if tFolder is empty then return tStatus
   put the milliseconds into tNow
   put tNow into tOldest
   repeat for each line tName in brQueueNames(tFolder & "/waiting")
      put char 1 to 15 of tName into tWhen
      if tWhen <= tNow then
         add 1 to tStatus["due"]
         put min(tOldest, tWhen) into tOldest
      else
         add 1 to tStatus["waiting"]
      end if
   end repeat
   put round((tNow - tOldest) / 1000) into tStatus["oldestDue"]
   put brQueueCount(tFolder & "/running") into tStatus["running"]
   put brQueueCount(tFolder & "/failed") into tStatus["failed"]
   put brQueueLastRun() into tStatus["lastRun"]
   return tStatus
end remoteQueueStatus

-- The tasks that are "waiting" (due or not), "running" or "failed",
-- oldest first, pMost of them (100 when it is given none): a list of
-- arrays of "id", "handler", "tries", "added", "at" (the seconds when
-- it is due, when it began, when it was given up), "error" (the last
-- try's: a reference into the log, or what remoteFail said) and
-- "user". What the task was given is not in them.
function remoteQueueTasks pWhich, pMost
   local tFolder, tName, tTasks, tTask, tCount
   if pWhich is not among the items of "waiting,running,failed" then
      throw "remoteQueueTasks: which tasks: waiting, running or failed"
   end if
   if pMost is empty then put 100 into pMost
   if pMost is not an integer or pMost < 1 then
      throw "remoteQueueTasks: how many is a whole number, 1 or more"
   end if
   put brQueueFolder(pWhich) into tFolder
   if tFolder is empty then return empty
   put 0 into tCount
   repeat for each line tName in brQueueNames(tFolder)
      if not brTaskRead(brReadFile(tFolder & "/" & tName & ".task"), tTask) then next repeat
      add 1 to tCount
      put char 17 to -1 of tName into tTasks[tCount]["id"]
      put tTask["handler"] into tTasks[tCount]["handler"]
      put tTask["tries"] into tTasks[tCount]["tries"]
      put tTask["added"] into tTasks[tCount]["added"]
      put (char 1 to 15 of tName) div 1000 into tTasks[tCount]["at"]
      put tTask["error"] into tTasks[tCount]["error"]
      put tTask["user"] into tTasks[tCount]["user"]
      if tCount >= pMost then exit repeat
   end repeat
   return tTasks
end remoteQueueTasks

-- Puts a task that was given up back in the queue, due now, with all
-- its tries again. The result is empty, or "no such task".
command remoteQueueRetry pId
   local tFolder, tName, tTask, tWaiting, tFile, tWhy
   put brQueueFind("failed", pId) into tName
   if tName is empty then return "no such task"
   put brQueueFolder("failed") & "/" & tName & ".task" into tFile
   if not brTaskRead(brReadFile(tFile), tTask) then return "no such task"
   put brQueueFolder("waiting") into tWaiting
   if tWaiting is empty then
      throw "remoteQueueRetry: no state folder that can be written (the statePath option)"
   end if
   brStoreWrite tFile, brTaskBytes(tTask["handler"], 0, tTask["added"], tTask["user"], tTask["error"], tTask["data"]), "remoteQueueRetry"
   if not brQueueMove(tFile, tWaiting & "/" & brQueueTime(the milliseconds) & "-" & pId & ".task") then
      throw "remoteQueueRetry: the task could not be put back"
   end if
   return empty
end remoteQueueRetry

-- Takes a task that waits or was given up out of the queue for good.
-- The result is empty, or "no such task" (one that is running is not
-- taken out).
command remoteQueueForget pId
   local tWhich, tName, tFolder
   repeat for each item tWhich in "waiting,failed"
      put brQueueFind(tWhich, pId) into tName
      if tName is empty then next repeat
      put brQueueFolder(tWhich) into tFolder
      delete file (tFolder & "/" & tName & ".task")
      if there is no file (tFolder & "/" & tName & ".task") then return empty
   end repeat
   return "no such task"
end remoteQueueForget

-- The folder of the queue, or one of its parts (held, waiting, running,
-- failed), made when it is not there; empty when it cannot be.
private function brQueueFolder pPart
   local tFolder, tUmask
   put brStateFolder("queue") into tFolder
   if tFolder is empty or pPart is empty then return tFolder
   put "/" & pPart after tFolder
   if there is no folder tFolder then
      put brPrivateMask() into tUmask
      create folder tFolder
      brRestoreMask tUmask
   end if
   if there is no folder tFolder then return empty
   return tFolder
end brQueueFolder

-- A task's file is named by a time (when it is due, when its run
-- began, when it was given up: milliseconds, fifteen digits, so that
-- names sort by it) and its id. The names of a folder's tasks, without
-- ".task", oldest first; files that are being written are not tasks.
private function brQueueNames pFolder
   local tName, tNames
   if there is no folder pFolder then return empty
   repeat for each line tName in files(pFolder)
      if not (tName ends with ".task") or the number of chars of tName is not 45 then next repeat
      if char 1 to 15 of tName is not an integer then next repeat
      put char 1 to -6 of tName & return after tNames
   end repeat
   delete the last char of tNames
   sort lines of tNames
   return tNames
end brQueueNames

private function brQueueCount pFolder
   return the number of lines of brQueueNames(pFolder)
end brQueueCount

private function brQueueTime pMilliseconds
   return char -15 to -1 of ("000000000000000" & pMilliseconds)
end brQueueTime

-- The name of the task pId in a part of the queue, or empty.
private function brQueueFind pWhich, pId
   local tName
   if pId is an array or not matchText(pId, "^[0-9a-f]{24}\z") then return empty
   repeat for each line tName in brQueueNames(brQueueFolder(pWhich))
      if char 17 to -1 of tName is pId then return tName
   end repeat
   return empty
end brQueueFind

-- A whole number option of the queue's, from pLeast to pMost.
private function brQueueOption pName, pDefault, pLeast, pMost
   local tValue
   put sOptions[pName] into tValue
   if tValue is empty then return pDefault
   if tValue is not an integer or tValue < pLeast or tValue > pMost then
      throw "remoteSetOption:" && pName && "is a whole number from" && pLeast && "to" && pMost
   end if
   return tValue
end brQueueOption

-- A task's bytes: six lines (the mark, the handler, the tries so far,
-- when it was added, the user, the last try's error), "text" or
-- "array", and then its value.
private function brTaskBytes pHandler, pTries, pAdded, pUser, pError, pData
   local tHead
   put kTaskMark & return & pHandler & return & pTries & return & pAdded & return & \
         urlEncode(textEncode(pUser, "UTF-8")) & return & urlEncode(textEncode(char 1 to 500 of pError, "UTF-8")) & return into tHead
   if pData is an array then
      return textEncode(tHead & "array" & return, "UTF-8") & arrayEncode(pData)
   end if
   return textEncode(tHead & "text" & return, "UTF-8") & textEncode(pData, "UTF-8")
end brTaskBytes

-- Reads a task's bytes into rTask ("handler", "tries", "added", "user",
-- "error", "data"); false when they are no task.
private function brTaskRead pBytes, @rTask
   local tLF, tAt, tNext, tLine, tIndex, tError
   put empty into rTask
   put numToByte(10) into tLF
   put 0 into tAt
   repeat with tIndex = 1 to 7
      put byteOffset(tLF, pBytes, tAt) into tNext
      if tNext is 0 then return false
      put byte tAt + 1 to tAt + tNext - 1 of pBytes into tLine[tIndex]
      add tNext to tAt
   end repeat
   if tLine[1] is not kTaskMark or not brIsHandlerName(tLine[2]) then return false
   if tLine[3] is not an integer or tLine[4] is not an integer then return false
   put tLine[2] into rTask["handler"]
   put tLine[3] into rTask["tries"]
   put tLine[4] into rTask["added"]
   put textDecode(urlDecode(tLine[5]), "UTF-8") into rTask["user"]
   put textDecode(urlDecode(tLine[6]), "UTF-8") into rTask["error"]
   if tLine[7] is "array" then
      try
         put arrayDecode(byte tAt + 1 to -1 of pBytes) into rTask["data"]
      catch tError
         return false
      end try
   else if tLine[7] is "text" then
      put textDecode(byte tAt + 1 to -1 of pBytes, "UTF-8") into rTask["data"]
   else
      return false
   end if
   return true
end brTaskRead

-- Moves a task's file; false when it could not be (another runner took
-- it first). (Windows refuses for a moment while another request has
-- the file open.)
private function brQueueMove pFrom, pTo
   local tTry, tWhy
   repeat with tTry = 1 to 50
      rename file pFrom to pTo
      put the result into tWhy
      if tWhy is empty or the platform is not "win32" or there is no file pFrom then exit repeat
      wait 20 milliseconds
   end repeat
   return tWhy is empty and there is a file pTo and there is no file pFrom
end brQueueMove

-- From the start of a call (a webhook's handler, a job, a task) to its
-- end, the tasks it adds are held back.
private command brQueueHold
   put true into sQueueHolding
   put empty into sQueueHeld
end brQueueHold

-- At its end they go into the queue when it ended well (pKept), and
-- are thrown away when it did not.
private command brQueueLetGo pKept
   local tName, tHeld, tWaiting, tFile
   put false into sQueueHolding
   if sQueueHeld is not an array then exit brQueueLetGo
   put brQueueFolder("held") into tHeld
   put brQueueFolder("waiting") into tWaiting
   repeat for each key tName in sQueueHeld
      put tHeld & "/" & tName & ".task" into tFile
      if pKept is true and tWaiting is not empty then
         if not brQueueMove(tFile, tWaiting & "/" & tName & ".task") then
            get brLog(sCall, "a task it added could not be put in the queue:" && char 17 to -1 of tName)
         end if
      else if there is a file tFile then
         delete file tFile
      end if
   end repeat
   put empty into sQueueHeld
end brQueueLetGo

-- The seconds since the queue was last run, or empty.
private function brQueueLastRun
   local tFile, tWhen
   put brQueueFolder(empty) into tFile
   if tFile is empty then return empty
   put tFile & "/last-run" into tFile
   if there is no file tFile then return empty
   put brReadFile(tFile) into tWhen
   if tWhen is not an integer then return empty
   return max(0, the seconds - tWhen)
end brQueueLastRun

private command brQueueRan
   local tFile, tUmask
   put brQueueFolder(empty) into tFile
   if tFile is empty then exit brQueueRan
   put tFile & "/last-run" into tFile
   put brPrivateMask() into tUmask
   put the seconds into url ("binfile:" & tFile)
   brRestoreMask tUmask
end brQueueRan

-- Runs what is due for pSeconds at most.
private command brQueueRun pSeconds, @rDone, @rAgain, @rGaveUp
   local tUntil, tWaiting, tRunning, tNames, tName, tFile, tOutcome, tTaking, tClaim, tTook
   put 0 into rDone
   put 0 into rAgain
   put 0 into rGaveUp
   put the milliseconds + pSeconds * 1000 into tUntil
   -- (an option that is wrong stops the run before it takes a task)
   get brQueueOption("queueTries", kQueueTries, 1, 100)
   get brQueueOption("queueRetrySeconds", kQueueRetrySeconds, 1, kQueueLongestWait)
   brQueueRan
   brQueueRecover rAgain, rGaveUp
   put brQueueFolder("waiting") into tWaiting
   put brQueueFolder("running") into tRunning
   if tWaiting is empty or tRunning is empty then exit brQueueRun
   put brQueueFolder("taking") into tTaking
   repeat while the milliseconds < tUntil
      put brQueueDue(tWaiting) into tNames
      if tNames is empty then exit repeat
      put false into tTook
      repeat for each line tName in tNames
         if the milliseconds >= tUntil then exit repeat
         -- the task is this runner's once it has made the folder of its
         -- taking and then moved it: of two that try, one does. (Moved
         -- alone, a task ran twice on Windows, where two runners can
         -- each be told that their move of one file was the one that
         -- happened: one of thirty tasks that three runners found, in
         -- the Windows build's check, 2026-12-19. brQueueRecover was
         -- given the same folder for the same reason on 2026-12-16.)
         put empty into tClaim
         if tTaking is not empty then
            put tTaking & "/" & tName into tClaim
            create folder tClaim
            if the result is not empty then next repeat
         end if
         put tRunning & "/" & brQueueTime(the milliseconds) & "-" & char 17 to -1 of tName & ".task" into tFile
         if not brQueueMove(tWaiting & "/" & tName & ".task", tFile) then
            if tClaim is not empty then delete folder tClaim
            next repeat
         end if
         if tClaim is not empty then delete folder tClaim
         put true into tTook
         brQueueRunOne tFile, tOutcome
         if tOutcome is "done" then
            add 1 to rDone
         else if tOutcome is "again" then
            add 1 to rAgain
         else
            add 1 to rGaveUp
         end if
      end repeat
      -- (what is due and was not taken is another runner's, or one's
      -- that died, whose folder stays an hour: the run ends here, and
      -- does not ask again and again until its seconds are over)
      if not tTook then exit repeat
   end repeat
end brQueueRun

-- The names of the tasks that are due, oldest first.
private function brQueueDue pFolder
   local tName, tNames, tNow
   put the milliseconds into tNow
   repeat for each line tName in brQueueNames(pFolder)
      if char 1 to 15 of tName > tNow then exit repeat
      put tName & return after tNames
   end repeat
   delete the last char of tNames
   return tNames
end brQueueDue

-- Runs the task in pFile (in the running part of the queue) and leaves
-- in rOutcome what became of it: "done", "again" or "gaveUp".
private command brQueueRunOne pFile, @rOutcome
   local tId, tTask, tKind, tInfo, tHow, tError, tFailed
   set the itemDelimiter to "/"
   put char 17 to -6 of item -1 of pFile into tId
   set the itemDelimiter to comma
   if not brTaskRead(brReadFile(pFile), tTask) then
      get brLog("queue", "a task that could not be read was given up:" && tId)
      get brQueueMove(pFile, brQueueFolder("failed") & "/" & brQueueTime(the milliseconds) & "-" & tId & ".task")
      put "gaveUp" into rOutcome
      exit brQueueRunOne
   end if
   put "task" && tTask["handler"] into sCall
   -- (counted before it runs: a try whose runner dies was a try)
   add 1 to tTask["tries"]
   try
      brStoreWrite pFile, brTaskBytes(tTask["handler"], tTask["tries"], tTask["added"], tTask["user"], tTask["error"], tTask["data"]), "remoteQueueRun"
   catch tError
      put brLog(sCall, tError) into tError
      brQueueAgain pFile, tTask, "reference" && tError, rOutcome
      exit brQueueRunOne
   end try
   put brAppHandlerKind(tTask["handler"]) into tKind
   if tKind is empty then
      put brLog(sCall, "the application script has no handler" && tTask["handler"]) into tError
      brQueueGiveUp pFile, tTask, "reference" && tError
      put "gaveUp" into rOutcome
      exit brQueueRunOne
   end if
   put tId into tInfo["id"]
   put tTask["tries"] into tInfo["try"]
   put tTask["added"] into tInfo["added"]
   put tTask["user"] into tInfo["user"]
   get binaryDecode("H*", messageDigest(textEncode("task" & return & tId, "UTF-8"), "sha-256"), sOnceKey)
   put empty into tError
   put true into sInTask
   brQueueHold
   try
      if tKind is "function" then
         dispatch function tTask["handler"] to stack sAppStack with tTask["data"], tInfo
      else
         dispatch command tTask["handler"] to stack sAppStack with tTask["data"], tInfo
      end if
      put it into tHow
   catch tError
      if tError is empty then put "an error with no words" into tError
   end try
   put false into sInTask
   put empty into sOnceKey
   brStoreUnlockAll
   if tError is empty and tHow is not "handled" then
      put "the application script has no handler" && tTask["handler"] into tError
   end if
   brQueueLetGo (tError is empty)
   if tError is empty then
      delete file pFile
      put "done" into rOutcome
   else if tError begins with kFailMark & tab then
      -- (remoteFail: what it said will not change by trying again)
      set the itemDelimiter to tab
      put item 2 of tError & ":" && item 3 to -1 of tError into tFailed
      set the itemDelimiter to comma
      get brLog(sCall, "given up:" && tFailed)
      brQueueGiveUp pFile, tTask, tFailed
      put "gaveUp" into rOutcome
   else
      brQueueAgain pFile, tTask, "reference" && brLog(sCall, tError), rOutcome
   end if
end brQueueRunOne

-- A try that failed: the task waits to be tried again, or is given up
-- after its last try.
private command brQueueAgain pFile, pTask, pError, @rOutcome
   local tWait
   if pTask["tries"] >= brQueueOption("queueTries", kQueueTries, 1, 100) then
      brQueueGiveUp pFile, pTask, pError
      put "gaveUp" into rOutcome
      exit brQueueAgain
   end if
   put min(brQueueOption("queueRetrySeconds", kQueueRetrySeconds, 1, kQueueLongestWait) * 2 ^ (pTask["tries"] - 1), kQueueLongestWait) into tWait
   brQueueSetError pFile, pTask, pError
   set the itemDelimiter to "/"
   get brQueueMove(pFile, brQueueFolder("waiting") & "/" & brQueueTime(the milliseconds + round(tWait * 1000)) & "-" & char 17 to -6 of item -1 of pFile & ".task")
   set the itemDelimiter to comma
   put "again" into rOutcome
end brQueueAgain

private command brQueueGiveUp pFile, pTask, pError
   brQueueSetError pFile, pTask, pError
   set the itemDelimiter to "/"
   get brQueueMove(pFile, brQueueFolder("failed") & "/" & brQueueTime(the milliseconds) & "-" & char 17 to -6 of item -1 of pFile & ".task")
   set the itemDelimiter to comma
end brQueueGiveUp

private command brQueueSetError pFile, pTask, pError
   local tError
   try
      brStoreWrite pFile, brTaskBytes(pTask["handler"], pTask["tries"], pTask["added"], pTask["user"], pError, pTask["data"]), "remoteQueueRun"
   catch tError
      get brLog("queue", tError)
   end try
end brQueueSetError

-- What a run that died left: a task whose run began more than an hour
-- ago is tried again (or given up after its last try), and a task held
-- for a call that has not ended in an hour is thrown away with it.
private command brQueueRecover @rAgain, @rGaveUp
   local tFolder, tName, tTask, tLine, tFile, tCut, tPart, tOutcome, tTaking, tClaim
   put the milliseconds - kQueueStaleSeconds * 1000 into tCut
   put brQueueFolder("running") into tFolder
   put brQueueFolder("taking") into tTaking
   if tFolder is not empty and tTaking is not empty then
      -- (the folder of a taking whose runner died is taken away after an
      -- hour, and the task it was of is then taken back)
      repeat for each line tLine in folders(tTaking, "detailed")
         put urlDecode(item 1 of tLine) into tName
         if tName is ".." or tName is "." then next repeat
         if item 5 of tLine is a number and the seconds - item 5 of tLine > kQueueStaleSeconds then
            delete folder (tTaking & "/" & tName)
         end if
      end repeat
      repeat for each line tName in brQueueNames(tFolder)
         if char 1 to 15 of tName > tCut then exit repeat
         -- the task is this runner's once it has made the folder of its
         -- taking, which of two runners that find it one makes, on every
         -- system, and then moved it to a name of now. (Read first, it
         -- was taken back by both, and ran twice. Moved alone, it was
         -- too on Windows: one of thirty tasks that three runners found,
         -- in two runs of the Windows build's check, 2026-12-16.)
         put tTaking & "/" & tName into tClaim
         create folder tClaim
         if the result is not empty then next repeat
         put tFolder & "/" & brQueueTime(the milliseconds) & "-" & char 17 to -1 of tName & ".task" into tFile
         if not brQueueMove(tFolder & "/" & tName & ".task", tFile) then
            delete folder tClaim
            next repeat
         end if
         if not brTaskRead(brReadFile(tFile), tTask) then
            get brLog("queue", "a task that could not be read was given up:" && char 17 to -1 of tName)
            get brQueueMove(tFile, brQueueFolder("failed") & "/" & brQueueTime(the milliseconds) & "-" & char 17 to -1 of tName & ".task")
            add 1 to rGaveUp
         else
            get brLog("task" && tTask["handler"], "its run of an hour ago has not ended; taken to have died")
            brQueueAgain tFile, tTask, "its run did not end", tOutcome
            if tOutcome is "again" then
               add 1 to rAgain
            else
               add 1 to rGaveUp
            end if
         end if
         delete folder tClaim
      end repeat
   end if
   -- (a task held for a call that has not ended in an hour is thrown
   -- away with it, and so are the halves of files a write that died left)
   repeat for each item tPart in "held,waiting,running,failed"
      put brQueueFolder(tPart) into tFolder
      if tFolder is empty then next repeat
      repeat for each line tLine in files(tFolder, "detailed")
         put urlDecode(item 1 of tLine) into tFile
         if not (tFile ends with ".new" or (tPart is "held" and tFile ends with ".task")) then next repeat
         if item 5 of tLine is a number and the seconds - item 5 of tLine > kQueueStaleSeconds then
            delete file (tFolder & "/" & tFile)
         end if
      end repeat
   end repeat
end brQueueRecover

-- After a call's answer is written: with the queueAfterRequests option,
-- one call in a minute runs what is due, for that many seconds.
private command brQueueAfter
   local tSeconds, tLast, tLock, tUmask, tWhy, tHeld, tDone, tAgain, tGaveUp, tError
   put sOptions["queueAfterRequests"] into tSeconds
   if tSeconds is empty or tSeconds is 0 or tSeconds is false then exit brQueueAfter
   put false into tHeld
   try
      if tSeconds is not an integer or tSeconds < 1 or tSeconds > kQueueAfterMost then
         throw "remoteSetOption: queueAfterRequests is a whole number of seconds from 1 to" && kQueueAfterMost
      end if
      put brQueueLastRun() into tLast
      if (tLast is empty or tLast >= kQueueAfterEvery) and brQueueFolder("running") is not empty then
         put brQueueFolder(empty) & "/after" into tLock
         put brPrivateMask() into tUmask
         create folder tLock
         put the result into tWhy
         brRestoreMask tUmask
         if tWhy is empty and there is a folder tLock then
            put true into tHeld
            brQueueRun tSeconds, tDone, tAgain, tGaveUp
         else if brStoreLockAge(tLock) > kQueueStaleSeconds then
            delete folder tLock
         end if
      end if
   catch tError
      get brLog("queue", tError)
   end try
   put false into sInTask
   put false into sQueueHolding
   put empty into sQueueHeld
   brStoreUnlockAll
   if tHeld then delete folder tLock
end brQueueAfter

----------------------------------------------------------------------
-- Screens for the screen player, made in a few lines
--
-- A handler that answers with a screen returns an array the player
-- reads (README, "Screens the server describes"). These make one
-- without writing its keys out:
--
--    function screenOrder
--       local tScreen
--       put remoteScreen("Order") into tScreen
--       remoteScreenAdd tScreen, "field", "quantity", empty, "Quantity", 250
--       remoteScreenAdd tScreen, "radio", "finish", empty, "Finish", "plain"
--       remoteScreenChoices tScreen, "finish", "plain" & return & "gold"
--       remoteScreenButton tScreen, "quote", "Quote", "screenQuote"
--       return remoteScreenAnswer(tScreen)
--    end screenOrder
--
-- remoteScreenAnswer has every text of the screen written as a JSON
-- text, so that a name of digits, a code like "007" or a price like
-- "12.50" is never guessed a number. The player still checks every
-- screen it is given, whoever made it.

-- A new screen, its title shown as its heading (named "top").
function remoteScreen pTitle
   local tScreen
   put 1 into tScreen["screens"]
   put pTitle into tScreen["title"]
   remoteScreenAdd tScreen, "heading", "top", pTitle
   return tScreen
end remoteScreen

-- Adds a control to rScreen: its kind (heading, label, field, area,
-- password, checkbox, list, radio, table, image, button), its name,
-- its text (heading, label, button, checkbox, image), its label (an
-- input control or a table) and its value (an input control).
command remoteScreenAdd @rScreen, pType, pName, pText, pLabel, pValue
   local tIndex
   put the number of elements of rScreen["controls"] + 1 into tIndex
   put pType into rScreen["controls"][tIndex]["type"]
   put pName into rScreen["controls"][tIndex]["name"]
   if pText is not empty then put pText into rScreen["controls"][tIndex]["text"]
   if pLabel is not empty then put pLabel into rScreen["controls"][tIndex]["label"]
   if pValue is not empty then put pValue into rScreen["controls"][tIndex]["value"]
end remoteScreenAdd

-- Adds a button that calls pCall (a handler the page exposes) with the
-- values pSend names, with commas (empty: every input of the screen).
command remoteScreenButton @rScreen, pName, pText, pCall, pSend
   local tIndex, tItem, tCount
   remoteScreenAdd rScreen, "button", pName, pText
   put the number of elements of rScreen["controls"] into tIndex
   put pCall into rScreen["controls"][tIndex]["call"]
   repeat for each item tItem in pSend
      add 1 to tCount
      put word 1 to -1 of tItem into rScreen["controls"][tIndex]["send"][tCount]
   end repeat
end remoteScreenButton

-- Gives the control named pName (a list or a radio control) its
-- choices: lines of text, or an array of them by number.
command remoteScreenChoices @rScreen, pName, pChoices
   local tIndex, tLine, tCount
   put brScreenControl(rScreen, pName) into tIndex
   if tIndex is 0 then throw "remoteScreenChoices: the screen has no control named" && pName
   delete variable rScreen["controls"][tIndex]["choices"]
   if pChoices is an array then
      repeat with tCount = 1 to the number of elements of pChoices
         put pChoices[tCount] into rScreen["controls"][tIndex]["choices"][tCount]
      end repeat
   else
      put 0 into tCount
      repeat for each line tLine in pChoices
         add 1 to tCount
         put tLine into rScreen["controls"][tIndex]["choices"][tCount]
      end repeat
   end if
end remoteScreenChoices

-- Adds a table: pColumns its headings with commas, pRows its rows (an
-- array of arrays of cells by number, or lines of cells with tabs).
command remoteScreenTable @rScreen, pName, pLabel, pColumns, pRows
   local tIndex, tItem, tCount, tLine, tRow
   remoteScreenAdd rScreen, "table", pName, empty, pLabel
   put the number of elements of rScreen["controls"] into tIndex
   repeat for each item tItem in pColumns
      add 1 to tCount
      put tItem into rScreen["controls"][tIndex]["columns"][tCount]
   end repeat
   if pRows is an array then
      put pRows into rScreen["controls"][tIndex]["rows"]
   else if pRows is not empty then
      set the itemDelimiter to tab
      put 0 into tRow
      repeat for each line tLine in pRows
         add 1 to tRow
         put 0 into tCount
         repeat for each item tItem in tLine
            add 1 to tCount
            put tItem into rScreen["controls"][tIndex]["rows"][tRow][tCount]
         end repeat
      end repeat
   end if
end remoteScreenTable

-- Sets pKey of the control named pName (its hint, its error, its
-- value, its text ...) to pValue.
command remoteScreenSet @rScreen, pName, pKey, pValue
   local tIndex
   put brScreenControl(rScreen, pName) into tIndex
   if tIndex is 0 then throw "remoteScreenSet: the screen has no control named" && pName
   put pValue into rScreen["controls"][tIndex][pKey]
end remoteScreenSet

-- An answer that only says pMessage on the player's status line and
-- leaves its screen as it is.
function remoteScreenSay pMessage
   local tScreen
   put 1 into tScreen["screens"]
   put pMessage into tScreen["message"]
   return remoteScreenAnswer(tScreen)
end remoteScreenSay

-- The screen, or an answer of set, errors and message, as the call's
-- answer: every text in it is written as a JSON text.
function remoteScreenAnswer pScreen
   brScreenShape pScreen
   return pScreen
end remoteScreenAnswer

-- The number of the control named pName, or 0.
private function brScreenControl pScreen, pName
   local tIndex
   repeat with tIndex = 1 to the number of elements of pScreen["controls"]
      if pScreen["controls"][tIndex]["name"] is pName then return tIndex
   end repeat
   return 0
end brScreenControl

-- Every text of a screen goes as a JSON text: a name of digits, a role,
-- an error are never guessed a number.
private command brScreenShape pScreen
   local tShape, tIndex, tRow, tCell, tKey, tPath
   put jsonGuessShape(pScreen) into tShape
   repeat with tIndex = 1 to the number of elements of pScreen["controls"]
      put "controls" & return & tIndex & return into tPath
      repeat for each item tKey in "text,label,name,hint,error,call"
         if tKey is among the keys of pScreen["controls"][tIndex] then jsonSetKind tShape, tPath & tKey, "string"
      end repeat
      if pScreen["controls"][tIndex]["type"] is not "checkbox" and "value" is among the keys of pScreen["controls"][tIndex] then
         jsonSetKind tShape, tPath & "value", "string"
      end if
      repeat with tCell = 1 to the number of elements of pScreen["controls"][tIndex]["choices"]
         jsonSetKind tShape, tPath & "choices" & return & tCell, "string"
      end repeat
      repeat with tCell = 1 to the number of elements of pScreen["controls"][tIndex]["columns"]
         jsonSetKind tShape, tPath & "columns" & return & tCell, "string"
      end repeat
      repeat with tCell = 1 to the number of elements of pScreen["controls"][tIndex]["send"]
         jsonSetKind tShape, tPath & "send" & return & tCell, "string"
      end repeat
      repeat with tRow = 1 to the number of elements of pScreen["controls"][tIndex]["rows"]
         repeat with tCell = 1 to the number of elements of pScreen["controls"][tIndex]["rows"][tRow]
            jsonSetKind tShape, tPath & "rows" & return & tRow & return & tCell, "string"
         end repeat
      end repeat
   end repeat
   if "title" is among the keys of pScreen then jsonSetKind tShape, "title", "string"
   if "message" is among the keys of pScreen then jsonSetKind tShape, "message", "string"
   repeat for each key tKey in pScreen["set"]
      jsonSetKind tShape, "set" & return & tKey, "string"
   end repeat
   repeat for each key tKey in pScreen["errors"]
      jsonSetKind tShape, "errors" & return & tKey, "string"
   end repeat
   remoteResultShape tShape
end brScreenShape

----------------------------------------------------------------------
-- The admin screens: the deployment run from a screen player
--
-- remoteAdmin, in the page, turns on screens for the screen player (the
-- stack player, or the web one) that run the deployment from wherever
-- its admin is: the users (their roles, disabled and enabled, signed
-- out everywhere, mailed a reset code, removed), the queue (a task
-- looked at, tried again or forgotten), the errors of the log found by
-- the reference a user was told, and the requests of the auditFile.
-- Start a player with remoteAdminHome. A caller who is not signed in
-- with the role is shown a screen to sign in on there, and nothing
-- else.
--
--    remoteAdmin "role:admin"
--
-- The calls are the library's own, by the names of kAdminCalls: each
-- is refused to anyone without the role but remoteAdminHome and
-- remoteAdminSignIn, and the application cannot expose a handler of
-- one of those names once they are on (nor turn them on over one it
-- exposes). What an admin changes is written to the log with the
-- admin's name. An admin cannot take their own role away, disable
-- themselves or remove themselves here: the console would lock its
-- only admin out.

constant kAdminCalls = "remoteAdminHome,remoteAdminSignIn,remoteAdminSignOut,remoteAdminUsers,remoteAdminUser,remoteAdminSetRoles,remoteAdminDisable,remoteAdminEnable,remoteAdminUserSignOut,remoteAdminSendReset,remoteAdminRemove,remoteAdminQueue,remoteAdminTask,remoteAdminTaskRetry,remoteAdminTaskForget,remoteAdminErrors,remoteAdminRequests,remoteAdminUserTwoStepOff,remoteAdminTwoStep,remoteAdminTwoStepBegin,remoteAdminTwoStepConfirm,remoteAdminTwoStepCodes,remoteAdminTwoStepOff,remoteAdminUserKeysEnd"
constant kAdminPublic = "remoteAdminHome,remoteAdminSignIn"
-- rows a table of the admin screens shows; what is read of the end of a
-- log to find them
constant kAdminRows = 100
constant kAdminTail = 262144
-- users whose records are read to count the disabled ones
constant kAdminCountMost = 2000

-- Turns the admin screens on, for signed-in users with the role of
-- pAccess ("role:" and a role's name; default "role:admin").
command remoteAdmin pAccess
   local tName
   if pAccess is empty then put "role:admin" into pAccess
   if not matchText(pAccess, "^role:[A-Za-z0-9_-]+\z") then
      throw "remoteAdmin: the access is role: and a role's name (role:admin), not" && pAccess
   end if
   repeat for each item tName in kAdminCalls
      if tName is among the keys of sExposed and sExposed[tName]["admin"] is not true then
         throw "remoteAdmin: the application exposes" && tName & ", a name of the admin screens"
      end if
   end repeat
   repeat for each item tName in kAdminCalls
      if tName is among the items of kAdminPublic then
         put "public" into sExposed[tName]["access"]
      else
         put pAccess into sExposed[tName]["access"]
      end if
      put true into sExposed[tName]["admin"]
   end repeat
   put char 6 to -1 of pAccess into sAdminRole
   -- five tries at a password in five minutes from one address
   put "5/300" into sExposed["remoteAdminSignIn"]["limit"]
end remoteAdmin

-- The screen of an admin call (brOneCall has checked who may make it).
private function brAdminCall pCall, pValues
   local tValues, tScreen
   if pValues is an array then put pValues into tValues
   switch pCall
      case "remoteAdminHome"
         put brAdminHome(empty) into tScreen
         break
      case "remoteAdminSignIn"
         put brAdminSignIn(tValues) into tScreen
         break
      case "remoteAdminSignOut"
         remoteSignOut
         put brAdminSignInScreen("Signed out.") into tScreen
         break
      case "remoteAdminUsers"
         put brAdminUsers(brAdminLine(tValues["find"]), empty) into tScreen
         break
      case "remoteAdminUser"
         put brAdminOpenUser(tValues) into tScreen
         break
      case "remoteAdminSetRoles"
      case "remoteAdminDisable"
      case "remoteAdminEnable"
      case "remoteAdminUserSignOut"
      case "remoteAdminSendReset"
      case "remoteAdminRemove"
      case "remoteAdminUserTwoStepOff"
      case "remoteAdminUserKeysEnd"
         put brAdminChangeUser(pCall, tValues) into tScreen
         break
      case "remoteAdminTwoStep"
         put brAdminTwoStep(empty) into tScreen
         break
      case "remoteAdminTwoStepBegin"
      case "remoteAdminTwoStepConfirm"
      case "remoteAdminTwoStepCodes"
      case "remoteAdminTwoStepOff"
         put brAdminChangeTwoStep(pCall, tValues) into tScreen
         break
      case "remoteAdminQueue"
         put brAdminQueue(empty) into tScreen
         break
      case "remoteAdminTask"
         put brAdminOpenTask(tValues) into tScreen
         break
      case "remoteAdminTaskRetry"
      case "remoteAdminTaskForget"
         put brAdminChangeTask(pCall, tValues) into tScreen
         break
      case "remoteAdminErrors"
         put brAdminErrors(brAdminLine(tValues["ref"])) into tScreen
         break
      case "remoteAdminRequests"
         put brAdminRequests() into tScreen
         break
      default
         throw "brAdminCall: no admin screen" && pCall
   end switch
   brScreenShape tScreen
   return tScreen
end brAdminCall

-- True when the caller is signed in with the role of the admin screens.
private function brAdminIsAdmin
   if sAdminRole is empty or remoteUser() is empty then return false
   return remoteHasRole(sAdminRole)
end brAdminIsAdmin

-- A value a screen sent, as one line of text (never an array).
private function brAdminLine pValue
   if pValue is an array then return empty
   replace return with space in pValue
   replace numToCodepoint(13) with space in pValue
   put char 1 to 300 of pValue into pValue
   return word 1 to -1 of pValue
end brAdminLine

-- A text for a cell of a table: one line, no tab, not too long.
private function brAdminCell pText
   if pText is an array then return empty
   put replaceText(pText, "[\x00-\x1F\x7F]", " ") into pText
   if the number of chars of pText > 120 then put char 1 to 117 of pText & "..." into pText
   return pText
end brAdminCell

private function brAdminWhen pSeconds
   if pSeconds is empty or pSeconds is not a number then return "-"
   put round(pSeconds) into pSeconds
   convert pSeconds from seconds to internet date
   return pSeconds
end brAdminWhen

-- A one-line control whose one value cannot be changed: a radio of one
-- choice, chosen, which every press sends (the user or the task a
-- screen is of: what is seen is what is acted on).
private command brAdminThis @rScreen, pName, pLabel, pValue
   local tIndex
   remoteScreenAdd rScreen, "radio", pName, empty, pLabel, pValue
   put the number of elements of rScreen["controls"] into tIndex
   put pValue into rScreen["controls"][tIndex]["choices"][1]
end brAdminThis

-- An answer that only says something, and leaves the screen as it is.
private function brAdminSay pMessage
   local tScreen
   put 1 into tScreen["screens"]
   put pMessage into tScreen["message"]
   return tScreen
end brAdminSay

-- Writes what an admin changed to the log, with the admin's name.
private command brAdminNote pWhat
   get brLog(sCall, "admin" && remoteUser() & ":" && pWhat)
end brAdminNote

----------------------------------------------------------------------
-- Signing in, and the first screen

private function brAdminSignInScreen pMessage
   local tScreen
   put remoteScreen("Sign in") into tScreen
   remoteScreenAdd tScreen, "label", "why", "Sign in as a user who may run this server."
   remoteScreenAdd tScreen, "field", "name", empty, "Name"
   remoteScreenAdd tScreen, "password", "password", empty, "Password"
   remoteScreenAdd tScreen, "field", "code", empty, "Code from your app (if you use two-step sign-in)"
   remoteScreenButton tScreen, "signIn", "Sign in", "remoteAdminSignIn", "name,password,code"
   if pMessage is not empty then put pMessage into tScreen["message"]
   return tScreen
end brAdminSignInScreen

private function brAdminSignIn pValues
   local tName, tPassword
   if brAdminIsAdmin() then return brAdminHome(empty)
   put brAdminLine(pValues["name"]) into tName
   put pValues["password"] into tPassword
   if tPassword is an array then put empty into tPassword
   -- (the password is checked first, and its tries counted, for a user
   -- without the role as for one with it: the answer is the same)
   if tName is empty or not remoteUserCheck(tName, tPassword) or not remoteHasRole(sAdminRole, brUserName(tName)) then
      return brAdminSay("That name and password do not match, or that user may not run this server.")
   end if
   -- (an admin who has two-step sign-in on gives a code as well)
   if not brSecondStep(tName, pValues["code"]) then
      return brAdminSay("Enter the code your authenticator app shows now, or a recovery code.")
   end if
   remoteSignIn brUserName(tName)
   return brAdminHome("Signed in as" && brUserName(tName) & ".")
end brAdminSignIn

private function brAdminHome pMessage
   local tScreen, tNames, tName, tRecord, tCount, tDisabled, tStatus, tLog
   if not brAdminIsAdmin() then return brAdminSignInScreen(pMessage)
   put remoteScreen("Administration") into tScreen
   remoteScreenAdd tScreen, "label", "you", "Signed in as" && remoteUser() & "."
   put remoteUserNames() into tNames
   put 0 into tCount
   put 0 into tDisabled
   repeat for each line tName in tNames
      if tName is empty then next repeat
      add 1 to tCount
      if tCount > kAdminCountMost then next repeat
      put brUserRecord(tName) into tRecord
      if tRecord["disabled"] is true then add 1 to tDisabled
   end repeat
   if tCount > kAdminCountMost then
      remoteScreenAdd tScreen, "label", "users", "Users:" && tCount & "."
   else
      remoteScreenAdd tScreen, "label", "users", "Users:" && tCount & "," && tDisabled && "of them disabled."
   end if
   put remoteQueueStatus() into tStatus
   remoteScreenAdd tScreen, "label", "queue", "The queue:" && tStatus["due"] && "due," && tStatus["waiting"] && "waiting for their time," \
         && tStatus["running"] && "running," && tStatus["failed"] && "given up." \
         && brAdminLastRun(tStatus["lastRun"])
   put brLogFile() into tLog
   if tLog is empty then
      remoteScreenAdd tScreen, "label", "log", "Errors go to the web server's error log (the logFile option is not set)."
   else
      remoteScreenAdd tScreen, "label", "log", "Errors are written to" && tLog & "."
   end if
   remoteScreenButton tScreen, "openUsers", "Users", "remoteAdminUsers"
   remoteScreenButton tScreen, "openQueue", "The queue", "remoteAdminQueue"
   remoteScreenButton tScreen, "openErrors", "Errors", "remoteAdminErrors"
   remoteScreenButton tScreen, "openRequests", "Requests", "remoteAdminRequests"
   remoteScreenButton tScreen, "openTwoStep", "Two-step sign-in", "remoteAdminTwoStep"
   remoteScreenButton tScreen, "signOut", "Sign out", "remoteAdminSignOut"
   if pMessage is not empty then put pMessage into tScreen["message"]
   return tScreen
end brAdminHome

private function brAdminLastRun pSeconds
   if pSeconds is empty or pSeconds is not a number then return "It has not run yet."
   return "It last ran" && brAdminWhen(pSeconds) & "."
end brAdminLastRun

----------------------------------------------------------------------
-- Users

-- The names of the users that have pFind in them, sorted.
private function brAdminUserList pFind
   local tNames, tName, tFound
   put remoteUserNames() into tNames
   sort lines of tNames
   repeat for each line tName in tNames
      if tName is empty then next repeat
      if pFind is empty or tName contains pFind then put tName & return after tFound
   end repeat
   delete the last char of tFound
   return tFound
end brAdminUserList

private function brAdminUsers pFind, pMessage
   local tScreen, tNames, tName, tRecord, tRows, tCount, tState, tTotal
   put remoteScreen("Users") into tScreen
   remoteScreenAdd tScreen, "field", "find", empty, "Find a name", pFind
   put brAdminUserList(pFind) into tNames
   put the number of lines of tNames into tTotal
   put 0 into tCount
   repeat for each line tName in tNames
      add 1 to tCount
      if tCount > kAdminRows then exit repeat
      put brUserRecord(tName) into tRecord
      if tRecord["disabled"] is true then
         put "disabled" into tState
      else
         put "can sign in" into tState
      end if
      put brAdminCell(tName) into tRows[tCount][1]
      put brAdminCell(tRecord["roles"]) into tRows[tCount][2]
      put brAdminCell(tRecord["email"]) into tRows[tCount][3]
      put tState into tRows[tCount][4]
   end repeat
   remoteScreenTable tScreen, "users", "Users", "Name,Roles,Email,State", tRows
   remoteScreenButton tScreen, "search", "Find", "remoteAdminUsers", "find"
   remoteScreenButton tScreen, "open", "Open the user chosen", "remoteAdminUser", "find,users"
   remoteScreenButton tScreen, "home", "Back", "remoteAdminHome", "find"
   if pMessage is not empty then
      put pMessage into tScreen["message"]
   else if tTotal is 0 then
      put "No user has that in their name." into tScreen["message"]
   else if tTotal > kAdminRows then
      put "The first" && kAdminRows && "of" && tTotal && "users: find a name to see others." into tScreen["message"]
   end if
   return tScreen
end brAdminUsers

-- The user chosen on the users screen (the row of the list it showed,
-- found again), or the one a user screen is of.
private function brAdminOpenUser pValues
   local tRow, tName
   put brAdminLine(pValues["users"]) into tRow
   if tRow is an integer and tRow >= 1 then
      put line tRow of brAdminUserList(brAdminLine(pValues["find"])) into tName
   else
      put brAdminLine(pValues["user"]) into tName
   end if
   if tName is empty then return brAdminSay("Choose a user in the table first.")
   return brAdminUser(tName, empty)
end brAdminOpenUser

private function brAdminUser pName, pMessage
   local tScreen, tInfo, tKeys, tSignIns, tRows, tIndex, tTeams, tTeamRows
   put remoteUserInfo(pName) into tInfo
   if tInfo is not an array then return brAdminSay("There is no user" && brAdminCell(pName) & ".")
   put brUserName(pName) into pName
   put remoteScreen(pName) into tScreen
   put "User:" && pName into tScreen["title"]
   brAdminThis tScreen, "user", "User", pName
   if tInfo["disabled"] is true then
      remoteScreenAdd tScreen, "label", "state", "Disabled: cannot sign in."
   else
      remoteScreenAdd tScreen, "label", "state", "Can sign in."
   end if
   if tInfo["email"] is empty then
      remoteScreenAdd tScreen, "label", "mail", "No email address."
   else if tInfo["emailConfirmed"] is true then
      remoteScreenAdd tScreen, "label", "mail", "Email:" && tInfo["email"] && "(confirmed)"
   else
      remoteScreenAdd tScreen, "label", "mail", "Email:" && tInfo["email"] && "(not confirmed)"
   end if
   remoteScreenAdd tScreen, "label", "dates", "Added" && brAdminWhen(tInfo["created"]) & "; changed" && brAdminWhen(tInfo["changed"]) & "."
   if tInfo["twoStep"] is true then
      remoteScreenAdd tScreen, "label", "twoStep", "Two-step sign-in is on;" && brAdminRecoveryWords(remoteUserRecoveryLeft(pName)) && "left."
   else
      remoteScreenAdd tScreen, "label", "twoStep", "Two-step sign-in is off."
   end if
   put the number of elements of remoteUserApiKeys(pName) into tKeys
   if tKeys is 1 then
      remoteScreenAdd tScreen, "label", "keys", "1 key for programs."
   else
      remoteScreenAdd tScreen, "label", "keys", tKeys && "keys for programs."
   end if
   -- where the user is signed in, the place used last first
   put remoteSignIns(pName) into tSignIns
   if tSignIns is an array then
      repeat with tIndex = 1 to min(the number of elements of tSignIns, kAdminRows)
         put brAdminWhen(tSignIns[tIndex]["at"]) into tRows[tIndex][1]
         put brAdminWhen(tSignIns[tIndex]["seen"]) into tRows[tIndex][2]
         put brAdminCell(tSignIns[tIndex]["address"]) into tRows[tIndex][3]
         put brAdminCell(tSignIns[tIndex]["agent"]) into tRows[tIndex][4]
      end repeat
      remoteScreenTable tScreen, "signIns", "Signed in, the place used last first", "Since,Last used,From,Program", tRows
   else
      remoteScreenAdd tScreen, "label", "signIns", "Signed in nowhere that is listed."
   end if
   put remoteUserTeams(pName) into tTeams
   if tTeams is an array then
      repeat with tIndex = 1 to min(the number of elements of tTeams, kAdminRows)
         put brAdminCell(tTeams[tIndex]["label"]) into tTeamRows[tIndex][1]
         put brAdminCell(tTeams[tIndex]["role"]) into tTeamRows[tIndex][2]
      end repeat
      remoteScreenTable tScreen, "teams", "Teams", "Team,Role", tTeamRows
   else
      remoteScreenAdd tScreen, "label", "teams", "In no team."
   end if
   remoteScreenAdd tScreen, "field", "roles", empty, "Roles, with commas", tInfo["roles"]
   remoteScreenButton tScreen, "saveRoles", "Save the roles", "remoteAdminSetRoles", "user,roles"
   if tInfo["disabled"] is true then
      remoteScreenButton tScreen, "enable", "Enable", "remoteAdminEnable", "user"
   else
      remoteScreenButton tScreen, "disable", "Disable", "remoteAdminDisable", "user"
   end if
   remoteScreenButton tScreen, "signOutEverywhere", "Sign out everywhere", "remoteAdminUserSignOut", "user"
   if tInfo["twoStep"] is true then
      remoteScreenButton tScreen, "twoStepOff", "Turn two-step sign-in off", "remoteAdminUserTwoStepOff", "user"
   end if
   if tKeys > 0 then
      remoteScreenButton tScreen, "keysEnd", "End every key for programs", "remoteAdminUserKeysEnd", "user"
   end if
   if tInfo["email"] is not empty and remoteMailReady() then
      remoteScreenButton tScreen, "sendReset", "Mail a reset code", "remoteAdminSendReset", "user"
   end if
   remoteScreenAdd tScreen, "checkbox", "sure", "Yes, remove" && pName && "and what was kept as theirs", empty, false
   remoteScreenButton tScreen, "remove", "Remove", "remoteAdminRemove", "user,sure"
   remoteScreenButton tScreen, "back", "Back to the users", "remoteAdminUsers", "user"
   if pMessage is not empty then put pMessage into tScreen["message"]
   return tScreen
end brAdminUser

private function brAdminChangeUser pCall, pValues
   local tName, tRoles, tWhy, tSelf
   put brAdminLine(pValues["user"]) into tName
   if not remoteUserExists(tName) then return brAdminSay("There is no user" && brAdminCell(tName) & ".")
   put brUserName(tName) into tName
   put brSameText(tName, remoteUser()) into tSelf
   switch pCall
      case "remoteAdminSetRoles"
         put brAdminLine(pValues["roles"]) into tRoles
         if tSelf and not (sAdminRole is among the items of brRoles(tRoles)) then
            return brAdminSay("You cannot take your own" && sAdminRole && "role away here.")
         end if
         remoteUserSetRoles tName, tRoles
         if the result is "bad_roles" then
            return brAdminSay("A role is a name of letters, digits, - and _; give them with commas.")
         end if
         brAdminNote "set the roles of" && tName && "to" && brRoles(tRoles)
         return brAdminUser(tName, "The roles are saved.")
      case "remoteAdminDisable"
         if tSelf then return brAdminSay("You cannot disable yourself here.")
         remoteUserDisable tName
         brAdminNote "disabled" && tName
         return brAdminUser(tName, tName && "is disabled, and signed out everywhere.")
      case "remoteAdminEnable"
         remoteUserEnable tName
         brAdminNote "enabled" && tName
         return brAdminUser(tName, tName && "can sign in again.")
      case "remoteAdminUserSignOut"
         remoteSignOutEverywhere tName
         -- (the admin who signs themselves out everywhere stays signed
         -- in here)
         if tSelf then remoteSignIn tName
         brAdminNote "signed" && tName && "out everywhere"
         return brAdminUser(tName, tName && "is signed out everywhere.")
      case "remoteAdminSendReset"
         if remoteUserEmail(tName) is empty then return brAdminSay(tName && "has no email address.")
         remoteUserSendReset tName
         put the result into tWhy
         if tWhy is not empty then return brAdminSay("Mail is not set up on this server (the mailFrom option).")
         brAdminNote "mailed a reset code to" && tName
         return brAdminUser(tName, "A reset code was mailed to" && remoteUserEmail(tName) & ".")
      case "remoteAdminRemove"
         if tSelf then return brAdminSay("You cannot remove yourself here.")
         if pValues["sure"] is not true then
            put 1 into tWhy["screens"]
            put "Tick this to remove the user." into tWhy["errors"]["sure"]
            return tWhy
         end if
         remoteUserRemove tName
         brAdminNote "removed" && tName
         return brAdminUsers(empty, tName && "is removed.")
      case "remoteAdminUserTwoStepOff"
         -- (one's own is turned off on its own screen, with a code: who
         -- has an admin's session alone does not take it away)
         if tSelf then return brAdminSay("Turn your own two-step sign-in off on its own screen, with a code.")
         remoteUserTwoStepOff tName
         brAdminNote "turned two-step sign-in off for" && tName
         return brAdminUser(tName, "Two-step sign-in is off for" && tName & ": their password alone signs them in.")
      case "remoteAdminUserKeysEnd"
         remoteUserApiKeysEnd tName
         brAdminNote "ended every key for programs of" && tName
         return brAdminUser(tName, "Every key for programs of" && tName && "is ended.")
   end switch
   return brAdminSay("That is not a change of a user.")
end brAdminChangeUser

----------------------------------------------------------------------
-- The admin's own two-step sign-in

private function brAdminRecoveryWords pCount
   if pCount is 1 then return "1 recovery code"
   return pCount && "recovery codes"
end brAdminRecoveryWords

private function brAdminTwoStep pMessage
   local tScreen
   put remoteScreen("Two-step sign-in") into tScreen
   if remoteUserHasTwoStep(remoteUser()) then
      remoteScreenAdd tScreen, "label", "state", "Two-step sign-in is on: you sign in with your password and a code from your authenticator app." \
            && brAdminRecoveryWords(remoteUserRecoveryLeft(remoteUser())) && "left."
      remoteScreenAdd tScreen, "field", "code", empty, "A code from your app, or a recovery code"
      remoteScreenButton tScreen, "newCodes", "New recovery codes", "remoteAdminTwoStepCodes", "code"
      remoteScreenButton tScreen, "turnOff", "Turn it off", "remoteAdminTwoStepOff", "code"
   else
      remoteScreenAdd tScreen, "label", "state", "Two-step sign-in is off: your password alone signs you in. With it on, a code from an authenticator app on your phone is asked for as well."
      remoteScreenButton tScreen, "begin", "Turn it on", "remoteAdminTwoStepBegin"
   end if
   remoteScreenButton tScreen, "home", "Back", "remoteAdminHome"
   if pMessage is not empty then put pMessage into tScreen["message"]
   return tScreen
end brAdminTwoStep

-- The screens of the steps of the admin's own two-step sign-in.
private function brAdminChangeTwoStep pCall, pValues
   local tScreen, tKey, tCodes, tCode, tMe
   put remoteUser() into tMe
   put brAdminLine(pValues["code"]) into tCode
   switch pCall
      case "remoteAdminTwoStepBegin"
         put remoteUserTwoStepBegin(tMe, brOption("mailName", "Beyond Remote")) into tKey
         if tKey is not an array then return brAdminSay("That could not be done.")
         put remoteScreen("Two-step sign-in") into tScreen
         remoteScreenAdd tScreen, "label", "how", "In your authenticator app, add an account and type this key (or open the link below on the phone). Then enter the code the app shows."
         remoteScreenAdd tScreen, "label", "key", "Key:" && tKey["shown"]
         remoteScreenAdd tScreen, "label", "link", tKey["uri"]
         remoteScreenAdd tScreen, "field", "code", empty, "The code the app shows"
         remoteScreenButton tScreen, "confirm", "Turn it on", "remoteAdminTwoStepConfirm", "code"
         remoteScreenButton tScreen, "home", "Back", "remoteAdminHome"
         return tScreen
      case "remoteAdminTwoStepConfirm"
         put remoteUserTwoStepConfirm(tMe, tCode) into tCodes
         if tCodes is empty then
            return brAdminSay("That code is not right, or the key is too old: enter the newest code, or begin again.")
         end if
         brAdminNote "turned two-step sign-in on"
         return brAdminRecoveryScreen(tCodes, "Two-step sign-in is on.")
      case "remoteAdminTwoStepCodes"
         if not remoteUserTwoStepCheck(tMe, tCode) then return brAdminSay("That code is not right.")
         put remoteUserRecoveryCodes(tMe) into tCodes
         brAdminNote "made new recovery codes"
         return brAdminRecoveryScreen(tCodes, "These are new recovery codes: the ones before them no longer work.")
      case "remoteAdminTwoStepOff"
         if not remoteUserTwoStepCheck(tMe, tCode) then return brAdminSay("That code is not right.")
         remoteUserTwoStepOff tMe
         brAdminNote "turned two-step sign-in off"
         return brAdminTwoStep("Two-step sign-in is off.")
   end switch
   return brAdminSay("That is not a step of two-step sign-in.")
end brAdminChangeTwoStep

private function brAdminRecoveryScreen pCodes, pMessage
   local tScreen
   put remoteScreen("Recovery codes") into tScreen
   remoteScreenAdd tScreen, "label", "how", "Keep these somewhere safe, away from your phone. Each one signs you in once in place of a code, if the phone is lost. They are not shown again."
   remoteScreenAdd tScreen, "area", "codes", empty, "Recovery codes", pCodes
   remoteScreenButton tScreen, "home", "Done", "remoteAdminHome"
   put pMessage into tScreen["message"]
   return tScreen
end brAdminRecoveryScreen

----------------------------------------------------------------------
-- The queue

private function brAdminQueue pMessage
   local tScreen, tStatus, tTasks, tRows, tIndex
   put remoteScreen("The queue") into tScreen
   put remoteQueueStatus() into tStatus
   remoteScreenAdd tScreen, "label", "status", tStatus["due"] && "due," && tStatus["waiting"] && "waiting for their time," \
         && tStatus["running"] && "running," && tStatus["failed"] && "given up." && brAdminLastRun(tStatus["lastRun"])
   put remoteQueueTasks("failed", kAdminRows) into tTasks
   repeat with tIndex = 1 to the number of elements of tTasks
      put brAdminWhen(tTasks[tIndex]["at"]) into tRows[tIndex][1]
      put brAdminCell(tTasks[tIndex]["handler"]) into tRows[tIndex][2]
      put brAdminCell(tTasks[tIndex]["tries"]) into tRows[tIndex][3]
      put brAdminCell(tTasks[tIndex]["error"]) into tRows[tIndex][4]
   end repeat
   remoteScreenTable tScreen, "failed", "Given up", "Given up,Handler,Tries,Error", tRows
   put empty into tRows
   put remoteQueueTasks("waiting", kAdminRows) into tTasks
   repeat with tIndex = 1 to the number of elements of tTasks
      put brAdminWhen(tTasks[tIndex]["at"]) into tRows[tIndex][1]
      put brAdminCell(tTasks[tIndex]["handler"]) into tRows[tIndex][2]
      put brAdminCell(tTasks[tIndex]["tries"]) into tRows[tIndex][3]
      put brAdminCell(tTasks[tIndex]["user"]) into tRows[tIndex][4]
   end repeat
   remoteScreenTable tScreen, "waiting", "Waiting, the next first", "Due,Handler,Tries,User", tRows
   remoteScreenButton tScreen, "openFailed", "Open the task given up", "remoteAdminTask", "failed"
   remoteScreenButton tScreen, "openWaiting", "Open the task waiting", "remoteAdminTask", "waiting"
   remoteScreenButton tScreen, "refresh", "Look again", "remoteAdminQueue", "failed"
   remoteScreenButton tScreen, "home", "Back", "remoteAdminHome", "failed"
   if pMessage is not empty then put pMessage into tScreen["message"]
   return tScreen
end brAdminQueue

private function brAdminOpenTask pValues
   local tWhich, tRow, tTasks
   if "failed" is among the keys of pValues then
      put "failed" into tWhich
   else
      put "waiting" into tWhich
   end if
   put brAdminLine(pValues[tWhich]) into tRow
   if tRow is an integer and tRow >= 1 then
      put remoteQueueTasks(tWhich, kAdminRows) into tTasks
      if tRow <= the number of elements of tTasks then return brAdminTask(tTasks[tRow]["id"], empty)
      return brAdminSay("That task is no longer there: look again.")
   end if
   if brAdminLine(pValues["task"]) is not empty then return brAdminTask(brAdminLine(pValues["task"]), empty)
   return brAdminSay("Choose a task in the table first.")
end brAdminOpenTask

-- A task by its id, and which part of the queue it is in.
private function brAdminFindTask pId, @rTask
   local tWhich, tTasks, tIndex
   if not matchText(pId, "^[0-9a-f]{24}\z") then return empty
   repeat for each item tWhich in "failed,waiting,running"
      put remoteQueueTasks(tWhich, 10000) into tTasks
      repeat with tIndex = 1 to the number of elements of tTasks
         if tTasks[tIndex]["id"] is pId then
            put tTasks[tIndex] into rTask
            return tWhich
         end if
      end repeat
   end repeat
   return empty
end brAdminFindTask

private function brAdminTask pId, pMessage
   local tScreen, tTask, tWhich
   put brAdminFindTask(pId, tTask) into tWhich
   if tWhich is empty then return brAdminQueue("That task is no longer in the queue.")
   put remoteScreen("A task of the queue") into tScreen
   brAdminThis tScreen, "task", "Task", pId
   remoteScreenAdd tScreen, "label", "handler", "Handler:" && tTask["handler"]
   switch tWhich
      case "failed"
         remoteScreenAdd tScreen, "label", "state", "Given up" && brAdminWhen(tTask["at"]) && "after" && tTask["tries"] && "tries."
         break
      case "running"
         remoteScreenAdd tScreen, "label", "state", "Running since" && brAdminWhen(tTask["at"]) & "."
         break
      default
         remoteScreenAdd tScreen, "label", "state", "Due" && brAdminWhen(tTask["at"]) & "; tried" && tTask["tries"] && "times so far."
   end switch
   if tTask["user"] is empty then
      remoteScreenAdd tScreen, "label", "added", "Added" && brAdminWhen(tTask["added"]) && "by a call of nobody signed in."
   else
      remoteScreenAdd tScreen, "label", "added", "Added" && brAdminWhen(tTask["added"]) && "by a call of" && tTask["user"] & "."
   end if
   if tTask["error"] is not empty then
      remoteScreenAdd tScreen, "label", "error", "Its last try:" && char 1 to 2000 of tTask["error"]
   end if
   if tWhich is "failed" then remoteScreenButton tScreen, "retry", "Try it again", "remoteAdminTaskRetry", "task"
   if tWhich is not "running" then
      remoteScreenAdd tScreen, "checkbox", "sure", "Yes, forget this task: it will not run", empty, false
      remoteScreenButton tScreen, "forget", "Forget it", "remoteAdminTaskForget", "task,sure"
   end if
   remoteScreenButton tScreen, "back", "Back to the queue", "remoteAdminQueue", "task"
   if pMessage is not empty then put pMessage into tScreen["message"]
   return tScreen
end brAdminTask

private function brAdminChangeTask pCall, pValues
   local tId, tWhy
   put brAdminLine(pValues["task"]) into tId
   if pCall is "remoteAdminTaskRetry" then
      remoteQueueRetry tId
      if the result is not empty then return brAdminQueue("That task is no longer given up.")
      brAdminNote "put task" && tId && "back in the queue"
      return brAdminQueue("The task is back in the queue, due now.")
   end if
   if pValues["sure"] is not true then
      put 1 into tWhy["screens"]
      put "Tick this to forget the task." into tWhy["errors"]["sure"]
      return tWhy
   end if
   remoteQueueForget tId
   if the result is not empty then return brAdminQueue("That task is no longer in the queue, or is running.")
   brAdminNote "forgot task" && tId
   return brAdminQueue("The task is forgotten.")
end brAdminChangeTask

----------------------------------------------------------------------
-- The log and the auditFile

-- The end of the file an option names (logFile, auditFile):
-- kAdminTail bytes at most, whole lines, each ending in a line feed
-- whatever wrote it. (The library writes both files opened for text,
-- which the engine ends with the platform's line ends: on macOS a
-- carriage return, on Windows both. Found by the macOS run of
-- check_admin, whose lines all ran together.)
private function brAdminTail pOption
   local tFile, tData, tWhy, tAt
   if pOption is "logFile" then
      put brLogFile() into tFile
   else
      put sOptions[pOption] into tFile
   end if
   if tFile is empty or there is no file tFile then return empty
   put 0 - kAdminTail into tAt
   try
      open file tFile for binary read
      read from file tFile at tAt until eof
      put it into tData
      put the result into tWhy
      close file tFile
   catch tError
      put "error" into tWhy
   end try
   if tWhy is not empty and tWhy is not "eof" then
      -- a file shorter than that: all of it
      return brAdminLines(brReadFile(tFile))
   end if
   put brAdminLines(tData) into tData
   -- (the first line was most likely cut in two)
   delete line 1 of tData
   return tData
end brAdminTail

-- pData with every CR and LF, and every CR alone, a LF.
private function brAdminLines pData
   replace numToChar(13) & numToChar(10) with numToChar(10) in pData
   replace numToChar(13) with numToChar(10) in pData
   return pData
end brAdminLines

private function brAdminErrors pRef
   local tScreen, tFile, tLines, tLine, tRows, tCount, tFound, tAt, tRest, tColon
   put remoteScreen("Errors") into tScreen
   remoteScreenAdd tScreen, "field", "ref", empty, "A reference, as a user was given it", pRef
   remoteScreenButton tScreen, "search", "Find", "remoteAdminErrors", "ref"
   remoteScreenButton tScreen, "home", "Back", "remoteAdminHome", "ref"
   put brLogFile() into tFile
   if tFile is empty then
      remoteScreenAdd tScreen, "label", "where", "Errors go to the web server's error log, where this screen cannot read them: set the logFile option to keep them in a file of their own."
      return tScreen
   end if
   put brAdminTail("logFile") into tLines
   put 0 into tCount
   repeat with tAt = the number of lines of tLines down to 1
      put line tAt of tLines into tLine
      if word 1 of tLine is not "beyond-remote" then next repeat
      if pRef is not empty and word 2 of tLine is pRef then put tLine & return after tFound
      if tCount >= kAdminRows then next repeat
      add 1 to tCount
      put brAdminCell(word 2 of tLine) into tRows[tCount][1]
      put brAdminCell(word 3 to 8 of tLine) into tRows[tCount][2]
      -- "call <name>: <what>"
      put word 10 to -1 of tLine into tRest
      put offset(": ", tRest) into tColon
      if tColon > 0 then
         put brAdminCell(char 1 to tColon - 1 of tRest) into tRows[tCount][3]
         put brAdminCell(char tColon + 2 to -1 of tRest) into tRows[tCount][4]
      else
         put "-" into tRows[tCount][3]
         put brAdminCell(tRest) into tRows[tCount][4]
      end if
   end repeat
   if pRef is not empty then
      if tFound is empty then
         put "Nothing in the end of the log has that reference." into tScreen["errors"]["ref"]
      else
         remoteScreenAdd tScreen, "area", "found", empty, "What the log says of" && pRef, char 1 to 20000 of tFound
      end if
   end if
   remoteScreenTable tScreen, "lines", "The last" && kAdminRows && "lines of the log, the newest first", "Reference,When,Call,What", tRows
   return tScreen
end brAdminErrors

private function brAdminRequests
   local tScreen, tFile, tLines, tLine, tRows, tCount, tAt, tItem
   put remoteScreen("Requests") into tScreen
   remoteScreenButton tScreen, "refresh", "Look again", "remoteAdminRequests"
   remoteScreenButton tScreen, "home", "Back", "remoteAdminHome"
   put sOptions["auditFile"] into tFile
   if tFile is empty then
      remoteScreenAdd tScreen, "label", "where", "No requests are written down: set the auditFile option to keep a line for each."
      return tScreen
   end if
   put brAdminTail("auditFile") into tLines
   set the itemDelimiter to tab
   put 0 into tCount
   repeat with tAt = the number of lines of tLines down to 1
      put line tAt of tLines into tLine
      if the number of items of tLine < 6 then next repeat
      add 1 to tCount
      repeat with tItem = 1 to 6
         put brAdminCell(item tItem of tLine) into tRows[tCount][tItem]
      end repeat
      if tCount >= kAdminRows then exit repeat
   end repeat
   remoteScreenTable tScreen, "requests", "The last" && kAdminRows && "requests, the newest first", "When,Address,Call,User,Status,ms", tRows
   return tScreen
end brAdminRequests

----------------------------------------------------------------------
-- Extensions: what the engine does not do by itself
--
-- The application script can use an extension of OXT-Beyond (a library
-- written in LiveCode Builder, with or without a native library of its
-- own, or a script library) when the deployment carries it, in the
-- folder "extensions" beside this library. "remote_kit.py deploy
-- --with FOLDER" puts one there, from the Extensions folder of an
-- installed OXT-Beyond.
--
--    remoteUseExtension "org.openxtalk.library.sodium"
--
-- loads it for this request; its handlers are then called like any
-- others. The page says it, or the handler that needs it (a call that
-- needs none then loads none). The name is the folder's, and is never
-- a text of a request. An extension is code that runs as the server's
-- user, with everything that user can reach: carry only what you would
-- run yourself. Loading one twice does nothing.
command remoteUseExtension pName
   local tFolder, tFile, tCode, tPart, tLibrary, tScripts, tFound, tSaid
   if pName is an array or not matchText(pName, "^[A-Za-z0-9][A-Za-z0-9._-]{0,99}\z") or pName contains ".." then
      throw "remoteUseExtension: not the name of an extension's folder"
   end if
   if sExtensions[pName] is true then exit remoteUseExtension
   put brExtensionsFolder() & "/" & pName into tFolder
   if there is no folder tFolder then
      throw "remoteUseExtension: the deployment has no extension" && pName && "(remote_kit.py deploy --with FOLDER puts one into" && brExtensionsFolder() & ")"
   end if
   put tFolder & "/module.lcm" into tFile
   if there is a file tFile then
      -- Its native libraries, those made for this machine. The engine
      -- looks one up by its name when a handler of the module first
      -- needs it.
      if there is a folder (tFolder & "/code") then
         put false into tFound
         repeat for each line tPart in brCodeFolders()
            put tFolder & "/code/" & tPart into tCode
            if there is no folder tCode then next repeat
            repeat for each line tLibrary in files(tCode)
               if tLibrary begins with "." then next repeat
               set the itemDelimiter to "."
               if the number of items of tLibrary > 1 then delete the last item of tLibrary
               if tLibrary is empty then next repeat
               set the revLibraryMapping[tLibrary] to tCode & "/" & tLibrary
               put true into tFound
            end repeat
         end repeat
         if not tFound then
            throw "remoteUseExtension:" && pName && "has no native library for this machine (" & line 1 of brCodeFolders() & "); deploy it with that platform's"
         end if
      end if
      load extension from file tFile with resource path tFolder
      put the result into tSaid
      if tSaid is not empty and tSaid is not "module already loaded" then
         throw "remoteUseExtension:" && pName & ":" && tSaid
      end if
   else
      put files(tFolder) into tScripts
      filter tScripts with "*.livecodescript"
      if the number of lines of tScripts is not 1 then
         throw "remoteUseExtension:" && pName && "has neither a module.lcm nor one script library"
      end if
      put tFolder & "/" & tScripts into tFile
      start using stack tFile
   end if
   put true into sExtensions[pName]
end remoteUseExtension

-- True when the deployment carries the extension pName.
function remoteHasExtension pName
   if pName is an array or not matchText(pName, "^[A-Za-z0-9][A-Za-z0-9._-]{0,99}\z") or pName contains ".." then return false
   return there is a folder (brExtensionsFolder() & "/" & pName)
end remoteHasExtension

-- Where the extensions are: the extensionsPath option, or "extensions"
-- beside this library.
private function brExtensionsFolder
   local tFolder
   put sOptions["extensionsPath"] into tFolder
   if tFolder is not empty then return brAbsolutePath(tFolder)
   return brOwnFolder() & "/extensions"
end brExtensionsFolder

-- The folder this library is in.
private function brOwnFolder
   local tFile
   put brAbsolutePath(the filename of me) into tFile
   set the itemDelimiter to "/"
   return item 1 to -2 of tFile
end brOwnFolder

-- The names a folder of native libraries for this machine has, as an
-- extension's "code" folder names them: the processor, then the
-- platform ("x86_64-linux"); on a Mac the one made for both also.
private function brCodeFolders
   local tPlatform, tNames
   switch the platform
      case "MacOS"
         put "mac" into tPlatform
         break
      case "Win32"
         put "win32" into tPlatform
         break
      default
         put the toLower of the platform into tPlatform
   end switch
   put the processor & "-" & tPlatform into tNames
   if tPlatform is "mac" then put return & "universal-mac" after tNames
   return tNames
end brCodeFolders

----------------------------------------------------------------------
-- Secrets: what the server knows and no client is told
--
-- The key of another service (a payment provider's, a model's, a mail
-- server's password) belongs neither in the application script, which
-- is copied about and kept under version control, nor in anything a
-- client is given. It is kept in one file beside this library,
-- "remote-secrets.txt" (the secretsFile option names another), a name
-- and a value on a line:
--
--    payments = the-key-the-provider-gave-you
--    # a line that starts with # is for whoever reads the file
--
-- which only the server's user should be able to read ("remote_kit.py
-- secret" writes it so, and "deploy" never copies it). A handler asks
-- by name:
--
--    put "Bearer" && remoteSecret("payments") into tOptions["headers"]["Authorization"]
--
-- remoteSecret throws when there is no secret of the name, so that the
-- call ends as an error in the log and not as a request to the other
-- service without its key. An answer that holds a secret this request
-- asked for is not sent: the caller gets the code "internal", and the
-- log says which secret it was. That is a net under a mistake, which
-- knows the value as it is and as JSON writes it; it is no wall.
function remoteSecret pName
   local tName
   put brSecretName(pName) into tName
   if tName is empty then throw "remoteSecret: a secret's name is letters, digits and . _ -, and starts with a letter"
   brReadSecrets
   if tName is not among the keys of sSecrets then
      throw "remoteSecret: there is no secret named" && tName && "(remote_kit.py secret writes one)"
   end if
   put true into sSecretsAsked[tName]
   return sSecrets[tName]
end remoteSecret

-- True when there is a secret of the name.
function remoteHasSecret pName
   local tName
   put brSecretName(pName) into tName
   if tName is empty then return false
   brReadSecrets
   return tName is among the keys of sSecrets
end remoteHasSecret

private function brSecretName pName
   if pName is an array then return empty
   put the toLower of word 1 to -1 of pName into pName
   if not matchText(pName, "^[a-z][a-z0-9._-]{0,63}\z") then return empty
   return pName
end brSecretName

-- Reads the secrets' file, once for a request. No file is no secrets;
-- a file where the web server would hand it out is an error.
private command brReadSecrets
   local tFile, tData, tLine, tName, tAt, tRoot
   if sSecretsRead is true then exit brReadSecrets
   put empty into sSecrets
   put sOptions["secretsFile"] into tFile
   if tFile is empty then
      put brOwnFolder() & "/remote-secrets.txt" into tFile
   else
      put brAbsolutePath(tFile) into tFile
   end if
   put $_SERVER["DOCUMENT_ROOT"] into tRoot
   if tRoot is not empty then
      put brTidyPath(tRoot) into tRoot
      replace "\" with "/" in tRoot
      if (tFile & "/") begins with (tRoot & "/") then
         throw "remoteSecret: refused: the secrets' file is under the document root, where the web server would hand it out"
      end if
   end if
   put true into sSecretsRead
   if there is no file tFile then exit brReadSecrets
   put url ("binfile:" & tFile) into tData
   if the result is not empty then throw "remoteSecret: the secrets' file cannot be read"
   put textDecode(tData, "UTF-8") into tData
   replace numToChar(13) & numToChar(10) with numToChar(10) in tData
   replace numToChar(13) with numToChar(10) in tData
   repeat for each line tLine in tData
      put word 1 to -1 of tLine into tLine
      if tLine is empty or char 1 of tLine is "#" then next repeat
      put offset("=", tLine) into tAt
      if tAt < 2 then next repeat
      put brSecretName(char 1 to tAt - 1 of tLine) into tName
      if tName is empty then next repeat
      put word 1 to -1 of (char tAt + 1 to -1 of tLine) into sSecrets[tName]
   end repeat
end brReadSecrets

-- The name of a secret this request asked for that pBody holds, as it
-- is or as JSON writes it; empty when it holds none. A value of fewer
-- than eight characters is not looked for: it would be found by chance.
private function brSecretIn pBody
   local tName, tValue, tWritten
   set the caseSensitive to true
   repeat for each key tName in sSecretsAsked
      put sSecrets[tName] into tValue
      if the number of chars of tValue < 8 then next repeat
      if pBody contains tValue then return tName
      put brJSON(tValue, "string") into tWritten
      if pBody contains (char 2 to -2 of tWritten) then return tName
   end repeat
   return empty
end brSecretIn

----------------------------------------------------------------------
-- Calls out: asking another server
--
-- A handler that needs another service (a payment provider, a model, a
-- price list) asks it from here, where the service's key is, and gives
-- its client the answer alone:
--
--    remoteSetOption "fetchHosts", "api.example.com"       -- in the page
--
--    put "Bearer" && remoteSecret("example") into tOptions["headers"]["Authorization"]
--    put tOrder into tOptions["json"]
--    put remoteFetch("https://api.example.com/v1/orders", tOptions) into tAnswer
--    if not tAnswer["ok"] then remoteFail "upstream", "The order could not be placed."
--    return tAnswer["json"]["id"]
--
-- It needs the curl extension in the deployment ("remote_kit.py deploy
-- --with" the folder org.openxtalk.library.curl); remoteFetch loads it.
--
-- The rules it keeps:
--
--  * It goes only to a host the page named in the fetchHosts option, a
--    line each: "api.example.com" (over https, on its usual port),
--    "*.example.com" (any name under it, not example.com itself), or
--    with all said, "http://127.0.0.1:8080". There is no "any host":
--    a handler that was handed an address by a caller cannot be made
--    to ask the machines beside the server.
--  * https, unless the page listed the host with "http://".
--  * No redirect is followed. One that comes is the answer (status
--    301, 302, 303, 307 or 308, with a "location" header), so that a
--    key in a header goes where the handler sent it and nowhere else.
--  * It ends: after the timeout (15 seconds until said, 120 at most),
--    and when the answer is longer than maxBytes (a megabyte until
--    said).
--
-- The options, all of which can be left out: "method" (GET, or POST
-- when there is something to send; HEAD, PUT, PATCH and DELETE also),
-- "headers" (an array, a header's name to its value), one of "body"
-- (the bytes to send as they are; textEncode a text, and say what they
-- are in a Content-Type header), "json" (a value sent as JSON) and
-- "form" (an array sent as a web form's fields), "timeout" (seconds)
-- and "maxBytes".
--
-- The answer is an array. When the server answered: "status" (its
-- number), "ok" (true for 200 to 299), "headers" (an array, each name
-- in small letters), "body" (the bytes), "text" (the body as text,
-- when it is text of UTF-8) and "json" (the body's value, when the
-- server said it is JSON and it is). When there was no answer: "ok" is
-- false, "status" is 0 and "error" is one of timeout, no_connection,
-- no_such_host, not_trusted (its certificate), too_long, failed.
-- "milliseconds" says how long it took.
--
-- What is wrong in the page or the handler (no host listed, a host
-- that is not listed, an option that is no option) is thrown, and so
-- ends the call with an error in the log.
function remoteFetch pAddress, pOptions
   local tParts, tMethod, tHeaders, tName, tValue, tBody, tHasBody, tSeconds, tMost, tGiven, tRequest
   local tAnswer, tStarted, tWaited, tResult, tLine, tAt, tType, tText, tError, tKey, tSent, tWhy
   if pAddress is an array then throw "remoteFetch: the address is a text"
   if pOptions is not empty and pOptions is not an array then throw "remoteFetch: the options are an array"
   put brFetchAddress(pAddress) into tParts
   if tParts is not an array then throw "remoteFetch: not an address that can be asked (http or https, a host, no name and password, no spaces)"
   brFetchAllowed tParts

   repeat for each key tKey in pOptions
      if tKey is not among the items of "method,headers,body,json,form,timeout,maxBytes" then
         throw "remoteFetch: not an option:" && tKey
      end if
   end repeat
   put 0 into tGiven
   repeat for each item tKey in "body,json,form"
      if tKey is among the keys of pOptions then add 1 to tGiven
   end repeat
   if tGiven > 1 then throw "remoteFetch: one of body, json and form"
   put (tGiven is 1) into tHasBody

   put the toUpper of pOptions["method"] into tMethod
   if tMethod is empty then
      if tHasBody then
         put "POST" into tMethod
      else
         put "GET" into tMethod
      end if
   end if
   if tMethod is not among the items of "GET,HEAD,POST,PUT,PATCH,DELETE" then
      throw "remoteFetch: the method is GET, HEAD, POST, PUT, PATCH or DELETE"
   end if
   if tHasBody and tMethod is among the items of "GET,HEAD" then throw "remoteFetch: a" && tMethod && "sends nothing"

   put pOptions["timeout"] into tSeconds
   if tSeconds is empty then put kFetchSeconds into tSeconds
   if tSeconds is not a number or tSeconds < 1 or tSeconds > kFetchMostSeconds then
      throw "remoteFetch: the timeout is seconds, from 1 to" && kFetchMostSeconds
   end if
   put pOptions["maxBytes"] into tMost
   if tMost is empty then put kFetchBytes into tMost
   if tMost is not an integer or tMost < 1 or tMost > kMaxFileBytes then
      throw "remoteFetch: maxBytes is a whole number, from 1 to" && kMaxFileBytes
   end if

   -- what is sent
   put empty into tBody
   put empty into tType
   if "json" is among the keys of pOptions then
      put textEncode(brJSON(pOptions["json"], empty), "UTF-8") into tBody
      put "application/json" into tType
   else if "form" is among the keys of pOptions then
      if pOptions["form"] is not an array then throw "remoteFetch: form is an array, a field's name to its value"
      put brFetchForm(pOptions["form"]) into tBody
      put "application/x-www-form-urlencoded" into tType
   else if tHasBody then
      if pOptions["body"] is an array then throw "remoteFetch: body is the bytes to send"
      put pOptions["body"] into tBody
      -- (bytes whose kind the handler did not say are said to be bytes:
      -- curl would call them a web form)
      put "application/octet-stream" into tType
   end if

   -- the headers: a name and a value that can be no second header
   put empty into tHeaders
   put false into tSent
   if pOptions["headers"] is not empty and pOptions["headers"] is not an array then
      throw "remoteFetch: headers is an array, a header's name to its value"
   end if
   repeat for each key tName in pOptions["headers"]
      put pOptions["headers"][tName] into tValue
      if not matchText(tName, "^[A-Za-z0-9][A-Za-z0-9-]{0,63}\z") or tValue is an array or matchText(tValue, "[\x00-\x1F\x7F]") then
         throw "remoteFetch: not a header that can be sent:" && tName
      end if
      if the toLower of tName is among the items of "host,content-length,transfer-encoding,connection,expect" then
         throw "remoteFetch: the header" && tName && "is not for a handler to set"
      end if
      if the toLower of tName is "content-type" then put true into tSent
      put tName & ":" && tValue & return after tHeaders
   end repeat
   if tType is not empty and not tSent then put "Content-Type:" && tType & return after tHeaders

   brCurlNeeded "remoteFetch"
   put the milliseconds into tStarted
   put false into tAnswer["ok"]
   put 0 into tAnswer["status"]
   put cuRequestNew(tMethod, tParts["address"]) into tRequest
   if tRequest < 1 then throw "remoteFetch: curl made no request:" && cuLastError()
   try
      repeat for each line tLine in tHeaders
         if cuSetHeader(tRequest, tLine) < 0 then throw "a header was refused:" && cuLastError()
      end repeat
      -- (an empty Expect: no "100-continue" pause before a PUT's body)
      get cuSetHeader(tRequest, "Expect:")
      if cuSetOption(tRequest, "followRedirects", 0) < 0 or cuSetOption(tRequest, "timeout", round(tSeconds * 1000)) < 0 \
            or cuSetOption(tRequest, "connectTimeout", round(min(tSeconds, 10) * 1000)) < 0 \
            or cuSetOption(tRequest, "maxBodyBytes", tMost) < 0 then
         throw "an option was refused:" && cuLastError()
      end if
      if cuSetTextOption(tRequest, "userAgent", "OXT-Beyond-Remote/" & kProtocol) < 0 then throw "an option was refused:" && cuLastError()
      if sOptions["caFile"] is not empty then
         if cuSetTextOption(tRequest, "caFile", brAbsolutePath(sOptions["caFile"])) < 0 then throw "the caFile option was refused:" && cuLastError()
      end if
      if tHasBody or tMethod is among the items of "POST,PUT,PATCH" then
         if cuSetBody(tRequest, tBody) < 0 then throw "the body was refused:" && cuLastError()
      end if
      if cuStart(tRequest) < 0 then throw "the request did not start:" && cuLastError()
      put cuWait(tRequest, round(tSeconds * 1000) + 2000) into tWaited
      if tWaited is not 1 then
         get cuCancel(tRequest)
         put 28 into tResult
      else
         put cuInfo(tRequest, "result") into tResult
      end if
      if tResult is 0 then
         put cuInfo(tRequest, "responseCode") into tAnswer["status"]
         put (tAnswer["status"] >= 200 and tAnswer["status"] <= 299) into tAnswer["ok"]
         put brFetchHeaders(cuText(tRequest, "headers")) into tAnswer["headers"]
         put cuBody(tRequest) into tAnswer["body"]
      else
         put brFetchError(tResult, cuText(tRequest, "error")) into tAnswer["error"]
      end if
   catch tWhy
      get cuFree(tRequest)
      throw "remoteFetch:" && tWhy
   end try
   get cuFree(tRequest)
   put the milliseconds - tStarted into tAnswer["milliseconds"]

   if tAnswer["status"] > 0 and tAnswer["body"] is not empty then
      put tAnswer["headers"]["content-type"] into tType
      put brUTF8Text(tAnswer["body"]) into tText
      if tText is not empty then
         put tText into tAnswer["text"]
         if tType contains "json" then
            try
               put jsonDecode(tText) into tAnswer["json"]
            catch tError
               delete variable tAnswer["json"]
            end try
         end if
      end if
   end if
   return tAnswer
end remoteFetch

-- An address as its parts, or empty when it is none that is asked:
-- "scheme", "host" (small letters), "port" and "address" (the whole,
-- as it goes to curl).
private function brFetchAddress pAddress
   local tParts, tScheme, tHost, tPort, tRest
   if matchText(pAddress, "[\x00-\x20\x7F\\]") or the number of chars of pAddress > 8192 then return empty
   if not matchText(pAddress, "^([A-Za-z]+)://([A-Za-z0-9.-]+)(?::([0-9]{1,5}))?([/?#].*)?\z", tScheme, tHost, tPort, tRest) then return empty
   put the toLower of tScheme into tScheme
   if tScheme is not among the items of "http,https" then return empty
   put the toLower of tHost into tHost
   if tHost begins with "." or tHost ends with "." or tHost contains ".." or tHost begins with "-" then return empty
   if tPort is empty then
      if tScheme is "https" then
         put 443 into tPort
      else
         put 80 into tPort
      end if
   end if
   if tPort < 1 or tPort > 65535 then return empty
   put tScheme into tParts["scheme"]
   put tHost into tParts["host"]
   put tPort + 0 into tParts["port"]
   put pAddress into tParts["address"]
   return tParts
end brFetchAddress

-- Throws unless the page listed the address's host (the fetchHosts
-- option).
private command brFetchAllowed pParts
   local tList, tEntry, tScheme, tHost, tPort, tAny
   -- (the provider of another account, asked by the library itself
   -- while it signs someone in: remoteServeSignIn)
   if sFetchAlso is not empty and pParts["scheme"] & "://" & pParts["host"] & ":" & pParts["port"] is among the lines of sFetchAlso then
      exit brFetchAllowed
   end if
   put sOptions["fetchHosts"] into tList
   replace comma with return in tList
   put false into tAny
   repeat for each line tEntry in tList
      put the toLower of word 1 to -1 of tEntry into tEntry
      if tEntry is empty then next repeat
      put true into tAny
      put "https" into tScheme
      if tEntry begins with "https://" then
         delete char 1 to 8 of tEntry
      else if tEntry begins with "http://" then
         put "http" into tScheme
         delete char 1 to 7 of tEntry
      end if
      if not matchText(tEntry, "^((?:\*\.)?[a-z0-9.-]+)(?::([0-9]{1,5}))?/?\z", tHost, tPort) then
         throw "remoteFetch: the fetchHosts option has a line that names no host:" && tEntry
      end if
      if tPort is empty then
         if tScheme is "https" then
            put 443 into tPort
         else
            put 80 into tPort
         end if
      end if
      if tScheme is not pParts["scheme"] or tPort + 0 is not pParts["port"] then next repeat
      if tHost begins with "*." then
         -- any name under it; not the name itself
         if pParts["host"] ends with (char 2 to -1 of tHost) and the number of chars of pParts["host"] > the number of chars of tHost - 1 then
            exit brFetchAllowed
         end if
      else if tHost is pParts["host"] then
         exit brFetchAllowed
      end if
   end repeat
   if not tAny then throw "remoteFetch: no host may be asked until the page names it (the fetchHosts option)"
   throw "remoteFetch: the page did not name this host (the fetchHosts option):" && pParts["scheme"] & "://" & pParts["host"] & ":" & pParts["port"]
end brFetchAllowed

-- An array as the fields of a web form: UTF-8, percent-encoded, the
-- names in order.
private function brFetchForm pFields
   local tOut, tName, tNames
   put the keys of pFields into tNames
   sort lines of tNames
   repeat for each line tName in tNames
      if pFields[tName] is an array then throw "remoteFetch: a field of form is a text:" && tName
      if tOut is not empty then put "&" after tOut
      put brPercent(tName) & "=" & brPercent(pFields[tName]) after tOut
   end repeat
   return tOut
end brFetchForm

private function brPercent pText
   local tOut, tByte, tCode, tHex
   repeat for each byte tByte in textEncode(pText, "UTF-8")
      put byteToNum(tByte) into tCode
      if (tCode >= 48 and tCode <= 57) or (tCode >= 65 and tCode <= 90) or (tCode >= 97 and tCode <= 122) \
            or tCode is 45 or tCode is 46 or tCode is 95 or tCode is 126 then
         put numToChar(tCode) after tOut
      else
         get binaryDecode("H2", tByte, tHex)
         put "%" & the toUpper of tHex after tOut
      end if
   end repeat
   return tOut
end brPercent

-- The headers of an answer as an array, each name in small letters. A
-- header that came twice has its values a line each.
private function brFetchHeaders pBlock
   local tHeaders, tLine, tAt, tName, tValue
   replace numToChar(13) with empty in pBlock
   repeat for each line tLine in pBlock
      put offset(":", tLine) into tAt
      if tAt < 2 then next repeat
      put the toLower of char 1 to tAt - 1 of tLine into tName
      put word 1 to -1 of (char tAt + 1 to -1 of tLine) into tValue
      if tName is among the keys of tHeaders then
         put return & tValue after tHeaders[tName]
      else
         put tValue into tHeaders[tName]
      end if
   end repeat
   return tHeaders
end brFetchHeaders

-- A word for why no answer came, from curl's number for it. What curl
-- said in words goes to nobody: it can name a path of the server.
private function brFetchError pCode, pSaid
   switch pCode
      case 28
         return "timeout"
      case 7
         return "no_connection"
      case 5
      case 6
         return "no_such_host"
      case 35
      case 51
      case 53
      case 54
      case 58
      case 59
      case 60
      case 64
      case 66
      case 77
      case 80
      case 82
      case 83
      case 90
      case 91
         return "not_trusted"
      case 23
      case 63
         return "too_long"
   end switch
   return "failed"
end brFetchError

-- pData as text when it is text of UTF-8, else empty.
private function brUTF8Text pData
   local tText
   if pData contains numToByte(0) then return empty
   put textDecode(pData, "UTF-8") into tText
   if textEncode(tText, "UTF-8") is not pData then return empty
   return tText
end brUTF8Text

-- Loads the curl extension and takes its one hold for this request.
private command brCurlNeeded pWho
   local tWhy
   if sCurlReady is true then exit brCurlNeeded
   try
      remoteUseExtension kCurlExtension
      if cuInitialize() < 1 then throw cuLastError()
   catch tWhy
      throw pWho & ": the curl extension is needed (remote_kit.py deploy --with the folder" && kCurlExtension & "):" && tWhy
   end try
   put true into sCurlReady
end brCurlNeeded

-- The store a store's files are kept in: a name of the library's own,
-- which no application's store can have (brStoreCheckName).
private function brFileStore pStore
   return "remote.files" & return & pStore
end brFileStore

-- The name of a store that is the signed-in user's own: pStore for
-- them and nobody else. An error when nobody is signed in, so expose
-- the handlers that use it as "signedIn".
function remoteMine pStore
   local tUser
   put remoteUser() into tUser
   if tUser is empty then
      throw "remoteMine: nobody is signed in"
   end if
   return remoteStoreFor(pStore, tUser)
end remoteMine

-- The name of the store that is pUser's own pStore, whoever is calling:
-- what remoteMine gives that user. For what is done for a user by
-- someone else (an admin's list), so never with a name a client sent to
-- a handler anyone may call.
--
-- For a user of the users below the name holds the id of their record
-- (remoteUserId) as well as their name. A user who is removed, and
-- another who later takes the same name, are two users with two ids:
-- the second never comes upon what was kept for the first. (A user
-- added before records had ids, and a name the application signs in by
-- itself with remoteSignIn, have the name alone, as they always had.)
function remoteStoreFor pStore, pUser
   if pUser is empty or pUser is an array then
      throw "remoteStoreFor: no user"
   end if
   brStoreCheckName pStore, "remoteStoreFor"
   brOwnedNote pStore, "remoteStoreFor"
   return brOwnStore(pStore, pUser, brUserId(pUser))
end remoteStoreFor

-- Removes everything kept as pUser's own: every store and every file
-- that remoteMine named for them, or remoteStoreFor with their name.
-- remoteUserRemove does it for a user it removes; this is for a user
-- who stays (a "delete my data" button), and for an application that
-- signs its users in by itself and keeps no users here. What was kept
-- for the user under any other store's name is the application's own
-- to remove.
command remoteForgetUserData pUser
   if pUser is empty or pUser is an array then
      throw "remoteForgetUserData: no user"
   end if
   brForgetOwned pUser, brUserId(pUser), "remoteForgetUserData"
   brForgetOnce pUser
end remoteForgetUserData

private function brOwnStore pStore, pUser, pId
   if pId is empty then return pStore & return & "of" & return & the toLower of pUser
   return pStore & return & "of" & return & the toLower of pUser & return & pId
end brOwnStore

-- The id in the record of the user pUser, or empty: for no such user,
-- and for one whose record is from before records had ids. Read once a
-- request.
private function brUserId pUser
   local tName, tRecord, tId
   put brUserName(pUser) into tName
   if tName is empty then return empty
   if sUserIds[tName] is empty then
      put brUserRecord(tName) into tRecord
      put "-" into sUserIds[tName]
      if tRecord is an array and matchText(tRecord["id"], "^[0-9a-f]{16}\z") then
         put tRecord["id"] into sUserIds[tName]
      end if
   end if
   put sUserIds[tName] into tId
   if tId is "-" then return empty
   return tId
end brUserId

-- Notes pStore among the stores that users have of their own, once:
-- every name remoteStoreFor was asked for (and so remoteMine).
-- brForgetOwned goes by that list, for a user's own stores cannot be
-- found by looking: a store's folder is named by a digest. Noted when
-- the name is asked for, not when something is kept under it, so that
-- what a user kept before there was this list is found from the first
-- time anybody uses the same store. Nothing here can fail a call.
private command brOwnedNote pStore, pWho
   local tHex, tFile, tError
   if pStore is empty or pStore is an array or the number of chars of pStore > 300 then exit brOwnedNote
   get binaryDecode("H*", sha1Digest(textEncode(the toLower of pStore, "UTF-8")), tHex)
   if sOwnedSeen[tHex] is true then exit brOwnedNote
   put true into sOwnedSeen[tHex]
   try
      put brStoreFile(kOwnedStore, tHex, true, pWho) into tFile
      if there is no file tFile then
         brStorePut kOwnedStore, tHex, pStore, pWho
      end if
   catch tError
      get brLog(pWho, "a user's own store could not be noted as one:" && tError)
   end try
end brOwnedNote

-- Removes the stores and the files that are pUser's own (pId: the id of
-- their record, or empty), by every store's name that was ever noted
-- as owned.
private command brForgetOwned pUser, pId, pWho
   local tKey, tBase, tFound, tStore
   repeat for each line tKey in brStoreKeys(kOwnedStore, pWho)
      put brStoreGet(kOwnedStore, tKey, tFound, pWho) into tBase
      if not tFound or tBase is empty or tBase is an array then next repeat
      put brOwnStore(tBase, pUser, pId) into tStore
      brStoreDrop tStore, pWho
      brStoreDrop brFileStore(tStore), pWho
   end repeat
end brForgetOwned

-- An application's stores are not the library's own.
private command brStoreCheckName pStore, pWho
   if pStore begins with "remote." then
      throw pWho & ": a store's name does not begin with" && quote & "remote." & quote
   end if
end brStoreCheckName

-- The folder of a store, made when pMake is true; empty when it is not
-- there (and was not to be made).
private function brStoreFolder pStore, pMake, pWho
   local tFolder, tHex, tUmask
   if pStore is empty or pStore is an array or the number of chars of pStore > 300 then
      throw pWho & ": a store's name is a short text"
   end if
   put brStateFolder("store") into tFolder
   if tFolder is empty then
      throw pWho & ": no state folder that can be written (the statePath option)"
   end if
   get binaryDecode("H*", sha1Digest(textEncode(the toLower of pStore, "UTF-8")), tHex)
   put "/" & tHex after tFolder
   if there is no folder tFolder then
      if pMake is not true then return empty
      put brPrivateMask() into tUmask
      create folder tFolder
      brRestoreMask tUmask
      if there is no folder tFolder then
         throw pWho & ": the store could not be made in the state folder"
      end if
   end if
   return tFolder
end brStoreFolder

private function brStoreFile pStore, pKey, pMake, pWho
   local tFolder, tHex
   if pKey is empty or pKey is an array or the number of chars of pKey > 300 or matchText(pKey, "[\x00-\x1f]") then
      throw pWho & ": a key is a short text of one line"
   end if
   put brStoreFolder(pStore, pMake, pWho) into tFolder
   if tFolder is empty then return empty
   get binaryDecode("H*", sha1Digest(textEncode(the toLower of pKey, "UTF-8")), tHex)
   return tFolder & "/" & tHex & ".rec"
end brStoreFile

-- A record is three lines (the mark, "text" or "array", the key) and
-- then the value. It is written beside its place and moved into it, so
-- that no reader finds half of one.
private command brStorePut pStore, pKey, pValue, pWho
   local tFile, tData
   put brStoreFile(pStore, pKey, true, pWho) into tFile
   if pValue is an array then
      put textEncode(kStoreMark & return & "array" & return & urlEncode(textEncode(pKey, "UTF-8")) & return, "UTF-8") \
            & arrayEncode(pValue) into tData
   else
      put textEncode(kStoreMark & return & "text" & return & urlEncode(textEncode(pKey, "UTF-8")) & return, "UTF-8") \
            & textEncode(pValue, "UTF-8") into tData
   end if
   brStoreWrite tFile, tData, pWho
end brStorePut

-- Writes a record's bytes beside its place and moves them into it.
private command brStoreWrite pFile, pData, pWho
   local tTemp, tUmask, tWhy, tTry
   put char 1 to -5 of pFile & "." & char 1 to 12 of brNewToken() & ".new" into tTemp
   put brPrivateMask() into tUmask
   put pData into url ("binfile:" & tTemp)
   put the result into tWhy
   brRestoreMask tUmask
   if tWhy is empty then
      repeat with tTry = 1 to 50
         rename file tTemp to pFile
         put the result into tWhy
         if tWhy is not empty and there is a file pFile then
            -- (Windows does not move a file onto another)
            delete file pFile
            rename file tTemp to pFile
            put the result into tWhy
         end if
         -- (... and refuses the move and the delete while another
         -- request has the record open, or has just put its own there:
         -- requests that write one key at once, without the lock, each
         -- try again for up to a second. Found on Windows, 2026-12-12.)
         if tWhy is empty or the platform is not "win32" then exit repeat
         wait 20 milliseconds
      end repeat
   end if
   if tWhy is not empty then
      if there is a file tTemp then delete file tTemp
      throw pWho & ": the value could not be kept (" & tWhy & ")"
   end if
end brStoreWrite

private function brStoreGet pStore, pKey, @rFound, pWho
   local tFile, tKey
   put false into rFound
   put brStoreFile(pStore, pKey, false, pWho) into tFile
   if tFile is empty then return empty
   if there is no file tFile then
      if the platform is not "win32" then return empty
      -- On Windows a writer takes the old record away before it moves the
      -- new one in (see brStorePut). While one is at it, wait for it.
      repeat 50 times
         if not brStoreBeingWritten(tFile) then exit repeat
         wait 10 milliseconds
         if there is a file tFile then exit repeat
      end repeat
      if there is no file tFile then return empty
   end if
   return brStoreRead(brReadFile(tFile), rFound, tKey)
end brStoreGet

-- The bytes of a file. A file that is there and cannot be opened is
-- tried again, for up to a second. Found on Windows, 2026-12-15: of
-- six requests at once with one webhook delivery, one was told at
-- once that its call had not finished, in two builds running, which
-- this library answers at once only for a kept answer that could not
-- be read. (Inferred, not seen: the engine moves a file into its place
-- with MoveFileEx, written through to the disk, and a request that
-- opens the file before the move has let go of it is refused.) Read
-- at such a moment, a record was taken for none as well.
private function brReadFile pFile
   local tData, tWhy, tTry
   put url ("binfile:" & pFile) into tData
   put the result into tWhy
   repeat with tTry = 1 to 50
      if tWhy is empty or there is no file pFile then exit repeat
      wait 20 milliseconds
      put url ("binfile:" & pFile) into tData
      put the result into tWhy
   end repeat
   return tData
end brReadFile

-- Whether a request is writing the record pFile now: its new bytes are
-- beside it, under the record's name and ".new".
private function brStoreBeingWritten pFile
   local tFolder, tStart, tName
   set the itemDelimiter to "/"
   put item 1 to -2 of pFile into tFolder
   put char 1 to -5 of item -1 of pFile & "." into tStart
   repeat for each line tName in files(tFolder)
      if tName begins with tStart and tName ends with ".new" then return true
   end repeat
   return false
end brStoreBeingWritten

-- The value of a record's bytes; rFound says whether they were a
-- record at all, rKey its key as it was first written.
private function brStoreRead pData, @rFound, @rKey
   local tLF, tOne, tTwo, tThree, tKind, tValue
   put false into rFound
   put numToByte(10) into tLF
   put byteOffset(tLF, pData) into tOne
   if tOne is 0 then return empty
   if byte 1 to tOne - 1 of pData is not kStoreMark then return empty
   put byteOffset(tLF, pData, tOne) into tTwo
   if tTwo is 0 then return empty
   put byte tOne + 1 to tOne + tTwo - 1 of pData into tKind
   put byteOffset(tLF, pData, tOne + tTwo) into tThree
   if tThree is 0 then return empty
   put textDecode(urlDecode(byte tOne + tTwo + 1 to tOne + tTwo + tThree - 1 of pData), "UTF-8") into rKey
   put byte tOne + tTwo + tThree + 1 to -1 of pData into tValue
   if tKind is "array" then
      try
         put arrayDecode(tValue) into tValue
      catch tError
         return empty
      end try
   else if tKind is "text" then
      put textDecode(tValue, "UTF-8") into tValue
   else
      return empty
   end if
   put true into rFound
   return tValue
end brStoreRead

private function brStoreKeys pStore, pWho
   local tFolder, tName, tKeys, tFound, tKey
   put brStoreFolder(pStore, false, pWho) into tFolder
   if tFolder is empty then return empty
   repeat for each line tName in files(tFolder)
      if not (tName ends with ".rec") then next repeat
      get brStoreRead(brReadFile(tFolder & "/" & tName), tFound, tKey)
      if tFound then put tKey & return after tKeys
   end repeat
   delete the last char of tKeys
   sort lines of tKeys
   return tKeys
end brStoreKeys

private command brStoreDelete pStore, pKey, pWho
   local tFile
   put brStoreFile(pStore, pKey, false, pWho) into tFile
   if tFile is empty then exit brStoreDelete
   if there is a file tFile then delete file tFile
end brStoreDelete

-- Removes a store whole: its records, a lock left in it, its folder.
-- Nothing happens when there is no such store.
private command brStoreDrop pStore, pWho
   local tFolder, tName
   put brStoreFolder(pStore, false, pWho) into tFolder
   if tFolder is empty then exit brStoreDrop
   repeat for each line tName in files(tFolder)
      delete file (tFolder & "/" & tName)
   end repeat
   if there is a folder (tFolder & "/lock") then delete folder (tFolder & "/lock")
   delete folder tFolder
end brStoreDrop

-- The lock is a folder: making one is the one thing two requests
-- cannot both do.
private command brStoreLock pStore, pSeconds, pWho
   local tLock, tUntil, tUmask, tWhy
   put brStoreFolder(pStore, true, pWho) & "/lock" into tLock
   if sLocks[tLock] is true then exit brStoreLock
   if pSeconds is empty then put 10 into pSeconds
   if pSeconds is not a number or pSeconds < 0 then
      throw pWho & ": the seconds to wait are a number"
   end if
   put the milliseconds + pSeconds * 1000 into tUntil
   repeat forever
      put brPrivateMask() into tUmask
      create folder tLock
      put the result into tWhy
      brRestoreMask tUmask
      if tWhy is empty and there is a folder tLock then exit repeat
      if brStoreLockAge(tLock) > kLockStaleSeconds then
         delete folder tLock
         next repeat
      end if
      if the milliseconds >= tUntil then
         throw pWho & ": the store is held by another request"
      end if
      wait 20 milliseconds
   end repeat
   put true into sLocks[tLock]
end brStoreLock

private command brStoreUnlock pStore, pWho
   local tLock
   put brStoreFolder(pStore, false, pWho) & "/lock" into tLock
   if sLocks[tLock] is not true then exit brStoreUnlock
   if there is a folder tLock then delete folder tLock
   delete variable sLocks[tLock]
end brStoreUnlock

private command brStoreUnlockAll
   local tLock
   -- (the end of a request, a job or a task: its databases are closed
   -- with it, and a transaction it left open is undone)
   brDbCloseAll
   if sLocks is not an array then exit brStoreUnlockAll
   repeat for each key tLock in sLocks
      if there is a folder tLock then delete folder tLock
   end repeat
   put empty into sLocks
end brStoreUnlockAll

-- The seconds since a lock was made; 0 when it cannot be told.
private function brStoreLockAge pLock
   local tParent, tLine
   put pLock into tParent
   set the itemDelimiter to "/"
   delete the last item of tParent
   set the itemDelimiter to comma
   repeat for each line tLine in folders(tParent, "detailed")
      if urlDecode(item 1 of tLine) is "lock" and item 5 of tLine is a number then
         return the seconds - item 5 of tLine
      end if
   end repeat
   return 0
end brStoreLockAge

----------------------------------------------------------------------
-- Users: accounts an application does not have to write
--
-- Kept in the store, with what remotePasswordHash makes of a password
-- and never the password. A name is letters, digits, and . _ - @,
-- sixty-four at most, told apart without regard to case. A user has
-- roles, any words the application likes ("admin", "staff"), and a
-- handler exposed as "role:admin" runs only for a signed-in user who
-- has that one.
--
--    function signUp pName, pPassword
--       remoteUserAdd pName, pPassword
--       if the result is not empty then remoteFail the result, remoteUserProblem(the result)
--       return true
--    end signUp
--
--    function signIn pName, pPassword
--       if not remoteUserSignIn(pName, pPassword) then
--          remoteFail "sign_in_failed", "That name and password do not match."
--       end if
--       return remoteUser()
--    end signIn
--
-- The commands leave empty in the result when they did what was asked,
-- else one word: bad_name, weak_password, name_taken, no_user,
-- bad_roles. remoteUserProblem makes a sentence of it for a user.

-- Adds a user. pRoles is a list with commas, or empty.
command remoteUserAdd pName, pPassword, pRoles
   local tName, tRecord, tFound, tHash
   put brUserName(pName) into tName
   if tName is empty then return "bad_name"
   if brWeakPassword(pPassword) then return "weak_password"
   put brRoles(pRoles) into pRoles
   if pRoles is "!" then return "bad_roles"
   -- (a name that is taken is said at once, as it was; a free one's
   -- password is hashed BEFORE the users are held: the hash takes a
   -- second or two, and with it under the lock a dozen people who
   -- signed up at once waited for each other until the lock gave up,
   -- "the store is held by another request", a 500 to each)
   get brStoreGet(kUsersStore, tName, tFound, "remoteUserAdd")
   if tFound then return "name_taken"
   put remotePasswordHash(pPassword) into tHash
   brStoreLock kUsersStore, empty, "remoteUserAdd"
   get brStoreGet(kUsersStore, tName, tFound, "remoteUserAdd")
   if tFound then
      brStoreUnlock kUsersStore, "remoteUserAdd"
      return "name_taken"
   end if
   put tName into tRecord["name"]
   -- an id that no user before had and none after will have: what a
   -- user's own stores are named by (remoteStoreFor), so that a name
   -- taken again is another user
   put brNewId(16) into tRecord["id"]
   put tHash into tRecord["hash"]
   put pRoles into tRecord["roles"]
   put false into tRecord["disabled"]
   put the seconds into tRecord["created"]
   put the seconds into tRecord["changed"]
   brStorePut kUsersStore, tName, tRecord, "remoteUserAdd"
   brStoreUnlock kUsersStore, "remoteUserAdd"
   delete variable sUserIds[tName]
   return empty
end remoteUserAdd

-- True when pName is a user who is not disabled and pPassword is
-- theirs. It takes as long for a name there is no user of.
--
-- The wrong passwords tried at one name are counted, from whatever
-- addresses they come (the signInTries option, twenty in fifteen
-- minutes until set). Past that the answer is false, unchecked and at
-- once, until the time is over: a password is not guessed at from a
-- thousand addresses, and the guessing costs the server nothing. A
-- right password is taken out of the count. remoteUserTriesWait says
-- when a name is in that state, for a handler that wants to tell its
-- user so; who is signed in already stays signed in, a reset code
-- (remoteUserResetPassword) works throughout, and a password that is
-- set anew starts the count again.
function remoteUserCheck pName, pPassword
   local tRecord, tCounted, tRight
   if pName is an array or pPassword is an array then return false
   if brTriesOver(pName, true) > 0 then return false
   put sCountFile into tCounted
   put brUserRecord(pName) into tRecord
   if tRecord is not an array then
      if brPasswordScheme() is kArgonScheme then
         get remotePasswordMatches(pPassword, kNoUserArgon)
      else
         get remotePasswordMatches(pPassword, kNoUserHash)
      end if
      return false
   end if
   put remotePasswordMatches(pPassword, tRecord["hash"]) into tRight
   if not tRight then return false
   brUncount tCounted
   -- a hash of the other kind is made anew in the kind the page asks
   -- for, now that the password is at hand
   if brHashScheme(tRecord["hash"]) is not brPasswordScheme() then
      brRenewHash tRecord["name"], tRecord["hash"], pPassword
   end if
   return tRecord["disabled"] is not true
end remoteUserCheck

-- Keeps pPassword's hash in the kind the page asks for, in place of
-- pOld, when pOld is still what is kept. Nothing else of the record
-- changes: the user changed nothing. What stops it (the sodium
-- extension is not there) is logged, and the user is signed in all the
-- same.
private command brRenewHash pName, pOld, pPassword
   local tNew, tRecord, tWhy
   try
      put remotePasswordHash(pPassword) into tNew
   catch tWhy
      get brLog("remoteUserCheck", "a password's hash was left as it was:" && tWhy)
      exit brRenewHash
   end try
   brStoreLock kUsersStore, empty, "remoteUserCheck"
   put brUserRecord(pName) into tRecord
   set the caseSensitive to true
   if tRecord is an array and tRecord["hash"] is pOld then
      put tNew into tRecord["hash"]
      brStorePut kUsersStore, tRecord["name"], tRecord, "remoteUserCheck"
   end if
   brStoreUnlock kUsersStore, "remoteUserCheck"
end brRenewHash

-- The seconds until a password is checked again for pName, or 0 when
-- one would be checked now (see remoteUserCheck). The same for a name
-- there is a user of and for one there is none of.
function remoteUserTriesWait pName
   if pName is an array then return 0
   return brTriesOver(pName, false)
end remoteUserTriesWait

-- The tries at pName's password against the signInTries option: with
-- pCount one more is counted. Returns 0, or the seconds to wait.
private function brTriesOver pName, pCount
   local tLimit, tWho
   put empty into sCountFile
   put brOption("signInTries", kDefaultSignInTries) into tLimit
   if tLimit is "0" or tLimit is empty then return 0
   if not matchText(tLimit, "^[1-9][0-9]{0,8}/[1-9][0-9]{0,8}\z") then
      throw "the signInTries option is" && quote & "count/seconds" & quote && "or 0"
   end if
   -- (a name as it would be kept when it can be one, else its text: a
   -- name that can be nobody's is counted all the same, or a caller
   -- would learn from the wait which names can be)
   put brUserName(pName) into tWho
   if tWho is empty then put the toLower of char 1 to 300 of pName into tWho
   if pCount is true then return brOverLimit("tries" & return & tWho, tLimit, "everyone")
   return brLimitWait("tries" & return & tWho, tLimit, "everyone")
end brTriesOver

-- The tries counted at pName's password are forgotten (for a password
-- that was set anew). Nothing here can fail a call.
private command brTriesForget pName
   local tLimit, tFile, tError
   put brOption("signInTries", kDefaultSignInTries) into tLimit
   try
      put brCountFile("tries" & return & pName, tLimit, "everyone") into tFile
      if tFile is not empty and there is a file tFile then delete file tFile
   catch tError
      get brLog("rate limit", "the tries at a password could not be forgotten:" && tError)
   end try
end brTriesForget

-- remoteUserCheck, and remoteSignIn when it is true. Returns whether
-- the caller is now signed in; remoteUser() is then the user's name.
--
-- For a user who has two-step sign-in on (remoteUserTwoStepBegin), the
-- password is not enough: pCode must be the code their authenticator
-- app shows, or one of their recovery codes, and remoteUserCodeWanted()
-- is true when the password was right and the code missing or wrong.
-- For any other user pCode is not looked at, and the call is what it
-- always was.
function remoteUserSignIn pName, pPassword, pCode
   put false into sCodeWanted
   if not remoteUserCheck(pName, pPassword) then return false
   if not brSecondStep(pName, pCode) then return false
   remoteSignIn brUserName(pName)
   return true
end remoteUserSignIn

----------------------------------------------------------------------
-- Two-step sign-in: a code from an app as well as the password
--
-- An authenticator app (Google Authenticator, Microsoft Authenticator,
-- 1Password, Aegis, ...) is given a key once, and shows a new code of
-- six digits every thirty seconds (RFC 6238, as every one of them
-- makes it). A user who has it on signs in with their password and the
-- code; who learns the password alone cannot. Ten recovery codes, each
-- good once in place of a code, are for the day the phone is lost.
--
--    function twoStepBegin
--       return remoteUserTwoStepBegin(remoteUser(), "My App")
--    end twoStepBegin
--
--    function twoStepConfirm pCode
--       local tCodes
--       put remoteUserTwoStepConfirm(remoteUser(), pCode) into tCodes
--       if tCodes is empty then remoteFail "bad_code", "That code is not right. Try the newest one."
--       return tCodes
--    end twoStepConfirm
--
--    function signIn pName, pPassword, pCode
--       if remoteUserSignIn(pName, pPassword, pCode) then return remoteUser()
--       if remoteUserCodeWanted() then
--          remoteFail "code_wanted", "Enter the code your app shows."
--       end if
--       remoteFail "sign_in_failed", "That name and password do not match."
--    end signIn
--
-- The key is kept in the users' store, as a password's hash is: the
-- state folder is the server's own. A code is taken once (the same code
-- a second time is refused), the one before and the one after the
-- present one are taken too (a phone's clock is seldom right to the
-- second), and a wrong code is counted with the wrong passwords
-- (signInTries). Who has two-step on is not told to anyone who does
-- not know the password.

-- Starts two-step sign-in for pName: an array of "secret" (the key, in
-- base32, for an app to be given), "shown" (the same in groups of
-- four, for a person to type) and "uri" (an otpauth:// link with it,
-- which a phone opens in its authenticator app and a QR code can
-- carry). pIssuer names the application in the app's list (default:
-- the mailName option). Nothing changes until remoteUserTwoStepConfirm
-- takes a code of the new key, within the hour (the codeLifetime
-- option); a user who has two-step on already keeps their old key
-- until then. Empty for no user or a disabled one.
function remoteUserTwoStepBegin pName, pIssuer
   local tRecord, tSecret, tAnswer, tIssuer, tLabel, tIndex
   put brBase32Encode(randomBytes(20)) into tSecret
   brStoreLock kUsersStore, empty, "remoteUserTwoStepBegin"
   put brUserRecord(pName) into tRecord
   if tRecord is not an array or tRecord["disabled"] is true then
      brStoreUnlock kUsersStore, "remoteUserTwoStepBegin"
      return empty
   end if
   put tSecret into tRecord["twoStepNew"]["secret"]
   put the seconds + brCodeSeconds() into tRecord["twoStepNew"]["until"]
   put 0 into tRecord["twoStepNew"]["tries"]
   brStorePut kUsersStore, tRecord["name"], tRecord, "remoteUserTwoStepBegin"
   brStoreUnlock kUsersStore, "remoteUserTwoStepBegin"
   put tSecret into tAnswer["secret"]
   -- (a repeat with a step goes a step past its end: counted instead)
   repeat with tIndex = 0 to (the number of chars of tSecret div 4) - 1
      put char tIndex * 4 + 1 to tIndex * 4 + 4 of tSecret & space after tAnswer["shown"]
   end repeat
   delete the last char of tAnswer["shown"]
   put brAppWord(pIssuer) into tIssuer
   if tIssuer is "your account" then put empty into tIssuer
   put brUriText(tRecord["name"]) into tLabel
   if tIssuer is not empty then put brUriText(tIssuer) & ":" before tLabel
   put "otpauth://totp/" & tLabel & "?secret=" & tSecret into tAnswer["uri"]
   if tIssuer is not empty then put "&issuer=" & brUriText(tIssuer) after tAnswer["uri"]
   put "&algorithm=SHA1&digits=6&period=" & kTwoStepPeriod after tAnswer["uri"]
   return tAnswer
end remoteUserTwoStepBegin

-- Turns two-step sign-in on with the key remoteUserTwoStepBegin gave,
-- when pCode is a code the app shows for it: the answer is the user's
-- ten recovery codes, a line each, which are shown to them this once
-- (only their hashes are kept). Empty when the code is wrong, or no
-- key is waiting; the fifth wrong code ends the key. A key that
-- replaces an older one ends the older one's recovery codes too.
function remoteUserTwoStepConfirm pName, pCode
   local tRecord, tText, tStep, tCodes, tHashes, tWaiting
   put brCodeText(pCode) into tText
   brStoreLock kUsersStore, empty, "remoteUserTwoStepConfirm"
   put brUserRecord(pName) into tRecord
   if tRecord is not an array or tRecord["disabled"] is true or tRecord["twoStepNew"] is not an array then
      brStoreUnlock kUsersStore, "remoteUserTwoStepConfirm"
      return empty
   end if
   put tRecord["twoStepNew"] into tWaiting
   put empty into tStep
   if tWaiting["until"] is an integer and tWaiting["until"] >= the seconds and matchText(tText, "^[0-9]{6}\z") then
      put brTwoStepStep(tWaiting["secret"], tText, 0) into tStep
   end if
   if tStep is empty then
      if tWaiting["until"] is not an integer or tWaiting["until"] < the seconds or tWaiting["tries"] >= kCodeTries - 1 then
         delete variable tRecord["twoStepNew"]
      else
         add 1 to tRecord["twoStepNew"]["tries"]
      end if
      brStorePut kUsersStore, tRecord["name"], tRecord, "remoteUserTwoStepConfirm"
      brStoreUnlock kUsersStore, "remoteUserTwoStepConfirm"
      return empty
   end if
   put brRecoveryMake(tRecord["name"], tHashes) into tCodes
   delete variable tRecord["twoStep"]
   put tWaiting["secret"] into tRecord["twoStep"]["secret"]
   put tStep into tRecord["twoStep"]["last"]
   put tHashes into tRecord["twoStep"]["recovery"]
   put the seconds into tRecord["twoStep"]["since"]
   delete variable tRecord["twoStepNew"]
   put the seconds into tRecord["changed"]
   brStorePut kUsersStore, tRecord["name"], tRecord, "remoteUserTwoStepConfirm"
   brStoreUnlock kUsersStore, "remoteUserTwoStepConfirm"
   return tCodes
end remoteUserTwoStepConfirm

-- Turns two-step sign-in off for a user (and ends a key that waits for
-- its first code): their password alone signs them in again. For an
-- admin to help a user who lost their phone and their recovery codes,
-- or for a user who gave a code or their password again. The result:
-- empty or no_user.
command remoteUserTwoStepOff pName
   local tRecord
   brStoreLock kUsersStore, empty, "remoteUserTwoStepOff"
   put brUserRecord(pName) into tRecord
   if tRecord is not an array then
      brStoreUnlock kUsersStore, "remoteUserTwoStepOff"
      return "no_user"
   end if
   if tRecord["twoStep"] is an array or tRecord["twoStepNew"] is an array then
      delete variable tRecord["twoStep"]
      delete variable tRecord["twoStepNew"]
      put the seconds into tRecord["changed"]
      brStorePut kUsersStore, tRecord["name"], tRecord, "remoteUserTwoStepOff"
   end if
   brStoreUnlock kUsersStore, "remoteUserTwoStepOff"
   return empty
end remoteUserTwoStepOff

-- True when the user has two-step sign-in on.
function remoteUserHasTwoStep pName
   local tRecord
   put brUserRecord(pName) into tRecord
   if tRecord is not an array then return false
   return tRecord["twoStep"] is an array and tRecord["twoStep"]["secret"] is not empty
end remoteUserHasTwoStep

-- True when pCode is a code of the user's two-step sign-in (from their
-- app, or a recovery code, which is then used up), for a handler that
-- asks for one again before something that matters: turning two-step
-- off, new recovery codes. Counted with the wrong passwords as a
-- sign-in's code is. False for a user who has two-step off.
function remoteUserTwoStepCheck pName, pCode
   local tCounted
   if pName is an array or not remoteUserHasTwoStep(pName) then return false
   if pCode is an array or brCodeText(pCode) is empty then return false
   if brTriesOver(pName, true) > 0 then return false
   put sCountFile into tCounted
   if not brTwoStepTake(pName, pCode) then return false
   brUncount tCounted
   return true
end remoteUserTwoStepCheck

-- Ten new recovery codes for a user who has two-step on, a line each;
-- the ones before them end. Empty for a user who has it off.
function remoteUserRecoveryCodes pName
   local tRecord, tCodes, tHashes
   brStoreLock kUsersStore, empty, "remoteUserRecoveryCodes"
   put brUserRecord(pName) into tRecord
   if tRecord is not an array or tRecord["twoStep"] is not an array then
      brStoreUnlock kUsersStore, "remoteUserRecoveryCodes"
      return empty
   end if
   put brRecoveryMake(tRecord["name"], tHashes) into tCodes
   put tHashes into tRecord["twoStep"]["recovery"]
   brStorePut kUsersStore, tRecord["name"], tRecord, "remoteUserRecoveryCodes"
   brStoreUnlock kUsersStore, "remoteUserRecoveryCodes"
   return tCodes
end remoteUserRecoveryCodes

-- How many of the user's recovery codes are left unused (0 when
-- two-step is off).
function remoteUserRecoveryLeft pName
   local tRecord
   put brUserRecord(pName) into tRecord
   if tRecord is not an array or tRecord["twoStep"] is not an array then return 0
   if tRecord["twoStep"]["recovery"] is empty then return 0
   return the number of lines of tRecord["twoStep"]["recovery"]
end remoteUserRecoveryLeft

-- True when the last remoteUserSignIn of this call found the password
-- right, and the user has two-step on, and the code was missing or
-- wrong: the client is to ask for the code and send it with the name
-- and password again.
function remoteUserCodeWanted
   return sCodeWanted is true
end remoteUserCodeWanted

-- The code an authenticator app shows for the key pSecret (base32) at
-- pSeconds (default: now). For a test, or a client that keeps the key
-- itself; a server has no need of it.
function remoteTwoStepCode pSecret, pSeconds
   local tKey
   put brBase32Decode(pSecret) into tKey
   if tKey is empty then
      throw "remoteTwoStepCode: the key is base32: the letters A to Z and the digits 2 to 7"
   end if
   if pSeconds is empty then put the seconds into pSeconds
   if pSeconds is an array or pSeconds is not a number or pSeconds < 0 then
      throw "remoteTwoStepCode: the time is seconds since 1970"
   end if
   return brTotp(tKey, trunc(pSeconds) div kTwoStepPeriod)
end remoteTwoStepCode

----------------------------------------------------------------------
-- Keys for programs: a script, a spreadsheet, another server calling
-- as a user, with no password
--
-- A user makes a key (in a handler of yours, from a screen of theirs),
-- is shown it once, and gives it to the program, which sends it in the
-- X-Beyond-Token header as a sign-in token is sent (with
-- X-Beyond-Remote-Auth: token). Each call it makes is that user's:
-- remoteUser() is their name, their roles and limits hold. A key may be
-- held to some calls, and to some days; it never makes a call of the
-- admin screens, nor another key. It is kept as its SHA-256 alone.
--
--    function makeKey pLabel
--       local tKey
--       put remoteUserApiKeyMake(remoteUser(), pLabel, "listOrders,addOrder", 365) into tKey
--       if tKey is not an array then remoteFail tKey, "That key could not be made."
--       return tKey["key"]
--    end makeKey
--
-- A key is not a sign-in: signing out, signing out everywhere and a
-- new password leave it as it is. remoteUserApiKeyEnd ends one,
-- remoteUserApiKeysEnd every one of a user's (do that, with
-- remoteSignOutEverywhere, for an account that may have been taken
-- over). A disabled user's keys are refused while they are, and a
-- removed user's are ended with them.

-- Makes a key for pName: an array of "key" (the text the program
-- sends, shown this once: only its hash is kept), "id" ("k" and 15 hex
-- digits, what it is listed and ended by), "label", "calls" and "until". pLabel
-- is a line that says what it is for (100 characters at most); pCalls
-- the calls it may make, with commas (empty: any the user may); pDays
-- how many days it holds (empty: until it is ended). Not an array but
-- a word when it cannot be made: no_user (or a disabled one),
-- too_many_keys (fifty), bad_calls, bad_days, or not_with_a_key (a call
-- that came with a key makes none).
function remoteUserApiKeyMake pName, pLabel, pCalls, pDays
   local tUser, tId, tKey, tRecord, tCall, tCalls, tAnswer, tLive
   if sApiKeyId is not empty then return "not_with_a_key"
   if pLabel is an array or pCalls is an array or pDays is an array then return "bad_calls"
   put line 1 of pLabel into pLabel
   put word 1 to -1 of pLabel into pLabel
   put char 1 to 100 of pLabel into pLabel
   repeat for each item tCall in pCalls
      put word 1 to -1 of tCall into tCall
      if tCall is empty then next repeat
      if not brIsHandlerName(tCall) then return "bad_calls"
      if not (tCall is among the items of tCalls) then put tCall & comma after tCalls
   end repeat
   delete the last char of tCalls
   if pDays is not empty and (not matchText(pDays, "^[0-9]{1,4}\z") or pDays < 1) then return "bad_days"
   put "k" & char 1 to 15 of brNewToken() into tId
   put "brk_" & tId & char 1 to 48 of brNewToken() into tKey
   brStoreLock kUsersStore, empty, "remoteUserApiKeyMake"
   put brUserRecord(pName) into tUser
   if tUser is not an array or tUser["disabled"] is true then
      brStoreUnlock kUsersStore, "remoteUserApiKeyMake"
      return "no_user"
   end if
   -- (the ids of keys that have run out, or were ended, are let go)
   put brApiKeysLive(tUser) into tLive
   if the number of lines of tLive >= kApiKeyMost then
      brStoreUnlock kUsersStore, "remoteUserApiKeyMake"
      return "too_many_keys"
   end if
   put tUser["name"] into tRecord["user"]
   put tUser["id"] into tRecord["userId"]
   put brApiKeyHash(tKey) into tRecord["hash"]
   put pLabel into tRecord["label"]
   put tCalls into tRecord["calls"]
   put the seconds into tRecord["created"]
   if pDays is not empty then put the seconds + pDays * 86400 into tRecord["until"]
   brStorePut kApiKeysStore, tId, tRecord, "remoteUserApiKeyMake"
   if tLive is empty then
      put tId into tUser["apiKeys"]
   else
      put tLive & return & tId into tUser["apiKeys"]
   end if
   brStorePut kUsersStore, tUser["name"], tUser, "remoteUserApiKeyMake"
   brStoreUnlock kUsersStore, "remoteUserApiKeyMake"
   put tKey into tAnswer["key"]
   put tId into tAnswer["id"]
   put pLabel into tAnswer["label"]
   put tCalls into tAnswer["calls"]
   put tRecord["until"] into tAnswer["until"]
   return tAnswer
end remoteUserApiKeyMake

-- A user's keys that hold, newest first: an array by number, each of
-- "id", "label", "calls" (empty: any), "created", "used" (when last
-- used, to the minute; empty when never) and "until" (empty: until it
-- is ended). Never a key's text, which is not kept.
function remoteUserApiKeys pName
   local tUser, tId, tRecord, tFound, tKeys, tCount, tList
   put brUserRecord(pName) into tUser
   if tUser is not an array then return empty
   put tUser["apiKeys"] into tList
   put 0 into tCount
   repeat with tId = the number of lines of tList down to 1
      put brStoreGet(kApiKeysStore, line tId of tList, tFound, "remoteUserApiKeys") into tRecord
      if not tFound or tRecord is not an array or not brSameText(tRecord["user"], tUser["name"]) then next repeat
      if tRecord["until"] is an integer and tRecord["until"] <= the seconds then next repeat
      add 1 to tCount
      put line tId of tList into tKeys[tCount]["id"]
      put tRecord["label"] into tKeys[tCount]["label"]
      put tRecord["calls"] into tKeys[tCount]["calls"]
      put tRecord["created"] into tKeys[tCount]["created"]
      put tRecord["used"] into tKeys[tCount]["used"]
      put tRecord["until"] into tKeys[tCount]["until"]
   end repeat
   return tKeys
end remoteUserApiKeys

-- Ends one of a user's keys, by its id: the next call that comes with
-- it is nobody's. The result: empty, or no_key.
command remoteUserApiKeyEnd pName, pId
   local tUser, tRecord, tFound, tLine, tLeft
   if pId is an array or not matchText(pId, "^k[0-9a-f]{15}\z") then return "no_key"
   brStoreLock kUsersStore, empty, "remoteUserApiKeyEnd"
   put brUserRecord(pName) into tUser
   if tUser is not an array or not (pId is among the lines of tUser["apiKeys"]) then
      brStoreUnlock kUsersStore, "remoteUserApiKeyEnd"
      return "no_key"
   end if
   put brStoreGet(kApiKeysStore, pId, tFound, "remoteUserApiKeyEnd") into tRecord
   if tFound then brStoreDelete kApiKeysStore, pId, "remoteUserApiKeyEnd"
   repeat for each line tLine in tUser["apiKeys"]
      if tLine is not pId and tLine is not empty then put tLine & return after tLeft
   end repeat
   delete the last char of tLeft
   put tLeft into tUser["apiKeys"]
   brStorePut kUsersStore, tUser["name"], tUser, "remoteUserApiKeyEnd"
   brStoreUnlock kUsersStore, "remoteUserApiKeyEnd"
   if pId is sApiKeyId then
      put empty into sTokenUser
      put empty into sApiKeyId
   end if
   if not tFound then return "no_key"
   return empty
end remoteUserApiKeyEnd

-- Ends every key of a user. The result: empty, or no_user.
command remoteUserApiKeysEnd pName
   local tUser, tList
   brStoreLock kUsersStore, empty, "remoteUserApiKeysEnd"
   put brUserRecord(pName) into tUser
   if tUser is not an array then
      brStoreUnlock kUsersStore, "remoteUserApiKeysEnd"
      return "no_user"
   end if
   put tUser["apiKeys"] into tList
   delete variable tUser["apiKeys"]
   brStorePut kUsersStore, tUser["name"], tUser, "remoteUserApiKeysEnd"
   brStoreUnlock kUsersStore, "remoteUserApiKeysEnd"
   brApiKeysForget tList
   if sApiKeyId is not empty and brSameText(sTokenUser, tUser["name"]) then
      put empty into sTokenUser
      put empty into sApiKeyId
   end if
   return empty
end remoteUserApiKeysEnd

-- The id of the key for programs this call came with, or empty for a
-- call that came with a session or a sign-in token: for a handler that
-- a key must not reach (a new password, a closed account) even when
-- the key may make any call.
function remoteApiKey
   if sTokenUser is empty then return empty
   return sApiKeyId
end remoteApiKey

-- Who a key for programs is, when it holds: sTokenUser and the calls
-- it may make. A key that is not one, has run out, is a removed user's
-- (or one of the name's before them), or a disabled user's is nobody.
private command brReadApiKey pKey
   local tId, tRecord, tFound, tUser
   put char 5 to 20 of pKey into tId
   put brStoreGet(kApiKeysStore, tId, tFound, "a key") into tRecord
   if not tFound or tRecord is not an array then exit brReadApiKey
   if not brSameText(brApiKeyHash(pKey), tRecord["hash"]) then exit brReadApiKey
   if tRecord["until"] is an integer and tRecord["until"] <= the seconds then exit brReadApiKey
   put brUserRecord(tRecord["user"]) into tUser
   if tUser is not an array or tUser["disabled"] is true or tUser["id"] is not tRecord["userId"] then exit brReadApiKey
   if not (tId is among the lines of tUser["apiKeys"]) then exit brReadApiKey
   put tUser["name"] into sTokenUser
   put tId into sApiKeyId
   put tRecord["calls"] into sApiKeyCalls
   if tRecord["used"] is not an integer or the seconds - tRecord["used"] >= kApiKeyUsedEvery then
      brApiKeyUsed tId
   end if
end brReadApiKey

-- Writes when a key was used. Nothing here can fail a call.
private command brApiKeyUsed pId
   local tRecord, tFound, tError
   try
      brStoreLock kApiKeysStore, empty, "a key"
      put brStoreGet(kApiKeysStore, pId, tFound, "a key") into tRecord
      if tFound and tRecord is an array then
         put the seconds into tRecord["used"]
         brStorePut kApiKeysStore, pId, tRecord, "a key"
      end if
      brStoreUnlock kApiKeysStore, "a key"
   catch tError
      get brLog("a key", "when it was used could not be written:" && tError)
   end try
end brApiKeyUsed

private function brApiKeyHash pKey
   local tHex
   get binaryDecode("H*", messageDigest(textEncode(pKey, "UTF-8"), "sha-256"), tHex)
   return tHex
end brApiKeyHash

-- The ids of a user's keys that still hold (their records there, and
-- not run out); the others' records are removed.
private function brApiKeysLive pUser
   local tId, tRecord, tFound, tLive
   repeat for each line tId in pUser["apiKeys"]
      if tId is empty then next repeat
      put brStoreGet(kApiKeysStore, tId, tFound, "a key") into tRecord
      if not tFound or tRecord is not an array then next repeat
      if tRecord["until"] is an integer and tRecord["until"] <= the seconds then
         brStoreDelete kApiKeysStore, tId, "a key"
         next repeat
      end if
      put tId & return after tLive
   end repeat
   delete the last char of tLive
   return tLive
end brApiKeysLive

-- Removes the records of keys, by their ids (a line each).
private command brApiKeysForget pIds
   local tId, tFound
   repeat for each line tId in pIds
      if not matchText(tId, "^k[0-9a-f]{15}\z") then next repeat
      get brStoreGet(kApiKeysStore, tId, tFound, "a key")
      if tFound then brStoreDelete kApiKeysStore, tId, "a key"
   end repeat
end brApiKeysForget

-- True when pName has two-step off, or pCode is a code of it (and the
-- caller has given the right password: see remoteUserSignIn). A code
-- missing or wrong leaves sCodeWanted true; a wrong one is counted
-- with the wrong passwords.
private function brSecondStep pName, pCode
   if not remoteUserHasTwoStep(pName) then return true
   put true into sCodeWanted
   if not remoteUserTwoStepCheck(pName, pCode) then return false
   put false into sCodeWanted
   return true
end brSecondStep

-- Takes a code of the user's two-step sign-in: six digits from their
-- app, for a time step after the last one taken, or one of their
-- recovery codes, which is used up.
private function brTwoStepTake pName, pCode
   local tRecord, tText, tStep, tHash, tLine, tLeft, tFound
   put brCodeText(pCode) into tText
   if tText is empty then return false
   brStoreLock kUsersStore, empty, "two-step sign-in"
   put brUserRecord(pName) into tRecord
   if tRecord is not an array or tRecord["disabled"] is true or tRecord["twoStep"] is not an array then
      brStoreUnlock kUsersStore, "two-step sign-in"
      return false
   end if
   put false into tFound
   if matchText(tText, "^[0-9]{6}\z") then
      put brTwoStepStep(tRecord["twoStep"]["secret"], tText, tRecord["twoStep"]["last"]) into tStep
      if tStep is not empty then
         put tStep into tRecord["twoStep"]["last"]
         put true into tFound
      end if
   else if the number of chars of tText is 10 then
      put brCodeHash(tRecord["name"], "recovery", tText) into tHash
      repeat for each line tLine in tRecord["twoStep"]["recovery"]
         if not tFound and brSameText(tLine, tHash) then
            put true into tFound
         else
            put tLine & return after tLeft
         end if
      end repeat
      if tFound then
         delete the last char of tLeft
         put tLeft into tRecord["twoStep"]["recovery"]
      end if
   end if
   if tFound then brStorePut kUsersStore, tRecord["name"], tRecord, "two-step sign-in"
   brStoreUnlock kUsersStore, "two-step sign-in"
   return tFound
end brTwoStepTake

-- The time step pCode is the code of under the key pSecret: the
-- present step, the one before or the one after, and later than
-- pLast. Empty when it is none of them.
private function brTwoStepStep pSecret, pCode, pLast
   local tKey, tNow, tStep
   put brBase32Decode(pSecret) into tKey
   if tKey is empty then return empty
   if not matchText(pLast, "^[0-9]{1,15}\z") then put 0 into pLast
   put the seconds div kTwoStepPeriod into tNow
   repeat with tStep = tNow - 1 to tNow + 1
      if tStep > pLast and brSameText(brTotp(tKey, tStep), pCode) then return tStep
   end repeat
   return empty
end brTwoStepStep

-- The code of six digits for the key pKey (bytes) at the time step
-- pStep (RFC 4226's HOTP with HMAC-SHA1, as RFC 6238 counts the steps).
private function brTotp pKey, pStep
   local tCounter, tIndex, tMac, tAt, tCode
   repeat with tIndex = 1 to 8
      put numToByte(pStep mod 256) before tCounter
      put pStep div 256 into pStep
   end repeat
   put brHmacWith(pKey, tCounter, "sha-1") into tMac
   put byteToNum(byte 20 of tMac) bitAnd 15 into tAt
   put (byteToNum(byte tAt + 1 of tMac) bitAnd 127) * 16777216 + byteToNum(byte tAt + 2 of tMac) * 65536 \
         + byteToNum(byte tAt + 3 of tMac) * 256 + byteToNum(byte tAt + 4 of tMac) into tCode
   put "000000" & (tCode mod 1000000) into tCode
   return char -6 to -1 of tCode
end brTotp

-- Ten recovery codes, a line each, shown as XXXXX-XXXXX; their hashes,
-- a line each, into rHashes.
private function brRecoveryMake pName, @rHashes
   local tCodes, tCode, tCount
   put empty into rHashes
   repeat with tCount = 1 to kRecoveryCodes
      put brNewCode() into tCode
      put brCodeHash(pName, "recovery", tCode) & return after rHashes
      put char 1 to 5 of tCode & "-" & char 6 to 10 of tCode & return after tCodes
   end repeat
   delete the last char of rHashes
   delete the last char of tCodes
   return tCodes
end brRecoveryMake

-- Bytes written in base32 (RFC 4648), with no "=" after them.
private function brBase32Encode pBytes
   local tBits, tIndex, tText, tValue
   repeat with tIndex = 1 to the number of bytes of pBytes
      put char -8 to -1 of ("0000000" & baseConvert(byteToNum(byte tIndex of pBytes), 10, 2)) after tBits
   end repeat
   repeat while the number of chars of tBits mod 5 is not 0
      put "0" after tBits
   end repeat
   repeat with tIndex = 0 to (the number of chars of tBits div 5) - 1
      put baseConvert(char tIndex * 5 + 1 to tIndex * 5 + 5 of tBits, 2, 10) + 1 into tValue
      put char tValue of kBase32Letters after tText
   end repeat
   return tText
end brBase32Encode

-- The bytes of a base32 text (any case, spaces and "=" left out), or
-- empty when it is not one.
private function brBase32Decode pText
   local tBits, tChar, tBytes, tIndex
   if pText is an array then return empty
   replace space with empty in pText
   replace "=" with empty in pText
   put the toUpper of pText into pText
   if not matchText(pText, "^[A-Z2-7]{1,200}\z") then return empty
   repeat for each char tChar in pText
      put char -5 to -1 of ("0000" & baseConvert(offset(tChar, kBase32Letters) - 1, 10, 2)) after tBits
   end repeat
   -- (the bits left over, fewer than eight, are no byte)
   repeat with tIndex = 0 to (the number of chars of tBits div 8) - 1
      put numToByte(baseConvert(char tIndex * 8 + 1 to tIndex * 8 + 8 of tBits, 2, 10)) after tBytes
   end repeat
   return tBytes
end brBase32Decode

-- A text as it goes into a link (%20 for a space, not +).
private function brUriText pText
   put urlEncode(textEncode(pText, "UTF-8")) into pText
   replace "+" with "%20" in pText
   return pText
end brUriText

-- Gives a user another password, and signs them out everywhere: the
-- sessions and tokens of the old password end.
command remoteUserSetPassword pName, pPassword
   local tRecord
   if brWeakPassword(pPassword) then return "weak_password"
   brStoreLock kUsersStore, empty, "remoteUserSetPassword"
   put brUserRecord(pName) into tRecord
   if tRecord is not an array then
      brStoreUnlock kUsersStore, "remoteUserSetPassword"
      return "no_user"
   end if
   put remotePasswordHash(pPassword) into tRecord["hash"]
   delete variable tRecord["codes"]["reset"]
   put the seconds into tRecord["changed"]
   brStorePut kUsersStore, tRecord["name"], tRecord, "remoteUserSetPassword"
   brStoreUnlock kUsersStore, "remoteUserSetPassword"
   remoteSignOutEverywhere tRecord["name"]
   -- (the tries at the old password were no tries at this one: who set
   -- a new one because the old was forgotten signs in with it at once)
   brTriesForget tRecord["name"]
   return empty
end remoteUserSetPassword

-- Gives a user these roles and no others (a list with commas, or
-- empty). They hold from the user's next call.
command remoteUserSetRoles pName, pRoles
   put brRoles(pRoles) into pRoles
   if pRoles is "!" then return "bad_roles"
   brUserChange pName, "roles", pRoles, "remoteUserSetRoles"
   return the result
end remoteUserSetRoles

-- A disabled user cannot sign in, and is signed out everywhere.
command remoteUserDisable pName
   brUserChange pName, "disabled", true, "remoteUserDisable"
   if the result is not empty then return the result
   remoteSignOutEverywhere brUserName(pName)
   return empty
end remoteUserDisable

command remoteUserEnable pName
   brUserChange pName, "disabled", false, "remoteUserEnable"
   return the result
end remoteUserEnable

-- Removes a user, signs them out everywhere, and removes what was kept
-- as their own: every store and file that remoteMine named for them
-- (remoteForgetUserData). Whoever takes the name afterwards is another
-- user and starts with nothing. What the application kept for the user
-- under a store's name of its own making is the application's to
-- remove, before or after.
command remoteUserRemove pName
   local tName, tRecord, tId
   put brUserName(pName) into tName
   if tName is empty then return "no_user"
   brStoreLock kUsersStore, empty, "remoteUserRemove"
   put brUserRecord(tName) into tRecord
   if tRecord is not an array then
      brStoreUnlock kUsersStore, "remoteUserRemove"
      return "no_user"
   end if
   if matchText(tRecord["id"], "^[0-9a-f]{16}\z") then put tRecord["id"] into tId
   brStoreDelete kUsersStore, tName, "remoteUserRemove"
   brStoreUnlock kUsersStore, "remoteUserRemove"
   brApiKeysForget tRecord["apiKeys"]
   delete variable sUserIds[tName]
   remoteSignOutEverywhere tName
   brForgetOwned tName, tId, "remoteUserRemove"
   brForgetOnce tName
   brTeamsForget tName
   brLinksForget tRecord["links"]
   return empty
end remoteUserRemove

function remoteUserExists pName
   return brUserRecord(pName) is an array
end remoteUserExists

-- What is kept of a user, but for the password's hash, the codes and
-- the id: name, roles, disabled, created and changed (the seconds), and
-- email and emailConfirmed once an address was given. Empty for no user.
function remoteUserInfo pName
   local tRecord
   put brUserRecord(pName) into tRecord
   if tRecord is not an array then return empty
   delete variable tRecord["hash"]
   delete variable tRecord["codes"]
   delete variable tRecord["id"]
   -- (never the key of two-step sign-in: only that it is on; the keys
   -- for programs are remoteUserApiKeys')
   delete variable tRecord["apiKeys"]
   delete variable tRecord["twoStepNew"]
   delete variable tRecord["links"]
   if tRecord["twoStep"] is an array then
      delete variable tRecord["twoStep"]
      put true into tRecord["twoStep"]
   end if
   return tRecord
end remoteUserInfo

-- The id of a user's record: sixteen letters and digits that no other
-- user has or will have, the next one to take the same name included.
-- For what an application keeps about a user in records of its own (an
-- order's buyer, a row of a database), where a name that is taken again
-- must not be taken for the same person. Empty for no user, and for a
-- user added before records had ids. A new user's begins with a letter.
-- An older one may be digits alone, or digits with one e among them,
-- which JSON writes as a number: a handler that returns an id by itself
-- sends every one as text after remoteResultShape "string".
function remoteUserId pName
   return brUserId(pName)
end remoteUserId

-- The names of the users, a line each.
function remoteUserNames
   return brStoreKeys(kUsersStore, "remoteUserNames")
end remoteUserNames

-- The roles of a user who is not disabled, with commas; else empty.
function remoteUserRoles pName
   local tRecord
   put brUserRecord(pName) into tRecord
   if tRecord is not an array or tRecord["disabled"] is true then return empty
   return tRecord["roles"]
end remoteUserRoles

-- True when the signed-in user (or pUser, when given) has the role.
function remoteHasRole pRole, pUser
   if pUser is empty then put remoteUser() into pUser
   if pUser is empty or pRole is empty then return false
   return pRole is among the items of remoteUserRoles(pUser)
end remoteHasRole

----------------------------------------------------------------------
-- Mail, and the codes that go by it
--
-- A password that was forgotten, and an address that is to be shown
-- to be its owner's, both need a letter. remoteMail sends one, as text,
-- through the machine's own mailer (the mailCommand option; sendmail
-- is on nearly every Linux host, shared ones too). Nothing is sent
-- until the page sets mailFrom.
--
--    remoteSetOption "mailFrom", "no-reply@example.org"
--    remoteSetOption "mailName", "Notes"
--
-- The commands leave empty in the result when the letter was handed
-- to the mailer, else one word: no_sender, bad_address, bad_subject,
-- bad_body, mail_limit, no_mailer, mail_failed.
--
-- A host with no mailer of its own (a Windows server, a container, a
-- host that sends through a provider) names a mail server instead, and
-- carries the curl extension:
--
--    remoteSetOption "mailServer", "smtps://smtp.example.org"
--    remoteSetOption "mailUser", "no-reply@example.org"
--    remoteSetOption "mailPassword", remoteSecret("mail")
--
-- Sets mailFile instead, and every letter is appended to that file and
-- none is sent: for trying an application out, and for its checks.

-- Sends pBody, as plain text, to one address.
command remoteMail pTo, pSubject, pBody
   local tFrom, tName, tMessage, tFile, tFolder, tUmask, tCommand, tSaid, tDomain, tHex, tLimit, tWhy
   put brOption("mailFrom", empty) into tFrom
   if tFrom is empty then return "no_sender"
   if not brIsAddress(tFrom) then throw "remoteMail: the mailFrom option is not an address"
   put brOption("mailName", empty) into tName
   if tName is not empty and not matchText(tName, "^[A-Za-z0-9][A-Za-z0-9 ._-]{0,59}\z") then
      throw "remoteMail: the mailName option is letters, digits, spaces and . _ -, sixty at most"
   end if
   if pTo is an array then return "bad_address"
   put word 1 to -1 of pTo into pTo
   if not brIsAddress(pTo) then return "bad_address"
   if pSubject is an array or pSubject is empty or the number of chars of pSubject > kMaxMailSubject \
         or matchText(pSubject, "[\x00-\x1F\x7F]") then return "bad_subject"
   if pBody is an array then return "bad_body"
   put textEncode(pBody, "UTF-8") into pBody
   if the number of bytes of pBody > kMaxMailBytes or pBody contains numToByte(0) then return "bad_body"
   -- So many letters to one address in an hour, and no more: a page
   -- that anyone can ask a letter of must not be a way to fill a
   -- stranger's mailbox.
   put brOption("mailLimit", 6) into tLimit
   if tLimit is not an integer or tLimit < 0 then throw "remoteMail: the mailLimit option is a whole number, 0 for no limit"
   if tLimit > 0 and not brMailCount(pTo, tLimit) then return "mail_limit"
   set the itemDelimiter to "@"
   put item 2 of tFrom into tDomain
   get binaryDecode("H*", randomBytes(16), tHex)
   if tName is empty then
      put "From:" && tFrom & return into tMessage
   else
      put "From:" && quote & tName & quote && "<" & tFrom & ">" & return into tMessage
   end if
   put "To:" && pTo & return after tMessage
   put "Subject:" && brMailWord(pSubject) & return after tMessage
   put "Date:" && the internet date & return after tMessage
   put "Message-ID: <" & tHex & "@" & tDomain & ">" & return after tMessage
   put "MIME-Version: 1.0" & return after tMessage
   put "Content-Type: text/plain; charset=UTF-8" & return after tMessage
   put "Content-Transfer-Encoding: base64" & return after tMessage
   put "Auto-Submitted: auto-generated" & return & return after tMessage
   put base64Encode(pBody) & return after tMessage
   put brOption("mailFile", empty) into tFile
   if tFile is not empty then
      put brPrivateMask() into tUmask
      try
         open file tFile for binary append
         write "From beyond-remote" && the seconds & numToByte(10) & tMessage & numToByte(10) to file tFile
         close file tFile
      catch tWhy
         brRestoreMask tUmask
         return "mail_failed"
      end try
      brRestoreMask tUmask
      return empty
   end if
   if brOption("mailServer", empty) is not empty then
      return brMailByServer(brOption("mailServer", empty), tFrom, pTo, tMessage)
   end if
   if the platform is "win32" then return "no_mailer"
   put brStateFolder("mail") into tFolder
   if tFolder is empty then return "mail_failed"
   put tFolder & "/letter-" & tHex into tFile
   put brPrivateMask() into tUmask
   put tMessage into url ("binfile:" & tFile)
   brRestoreMask tUmask
   if there is no file tFile then return "mail_failed"
   put brOption("mailCommand", "/usr/sbin/sendmail -t -i") into tCommand
   -- The letter goes in by the standard input, so nothing a caller
   -- wrote is ever part of the command; the file's name is ours.
   put shell("(" & tCommand && "<" && brShellQuote(tFile) & ") 2>&1; echo beyondremotemail=$?") into tSaid
   delete file tFile
   if the last line of tSaid is not "beyondremotemail=0" then
      get brLog("remoteMail", "the mailer refused:" && tSaid)
      return "mail_failed"
   end if
   return empty
end remoteMail

-- True when a letter can be sent: mailFrom is set, and there is a
-- mailer (or a mailFile, or a mailServer) to take it.
function remoteMailReady
   if brOption("mailFrom", empty) is empty then return false
   if brOption("mailServer", empty) is not empty then return true
   return brOption("mailFile", empty) is not empty or the platform is not "win32"
end remoteMailReady

-- Hands a letter to the mail server of the mailServer option, by the
-- curl extension: empty when the server took it, else "mail_failed"
-- (and the log says what the server said). The letter is sent over TLS
-- or not at all: "smtps://" is TLS from the first byte, and "smtp://"
-- must turn to it (STARTTLS) before the name and password are said.
private function brMailByServer pServer, pFrom, pTo, pMessage
   local tRequest, tResult, tWhy, tSaid, tUser
   if not matchText(pServer, "^smtps?://[A-Za-z0-9]([A-Za-z0-9.-]*[A-Za-z0-9])?(:[0-9]{1,5})?/?\z") then
      throw "remoteMail: the mailServer option is smtps://host or smtp://host, with :port after the host when it is not the usual one"
   end if
   put brOption("mailUser", empty) into tUser
   if tUser is an array or brOption("mailPassword", empty) is an array or matchText(tUser & brOption("mailPassword", empty), "[\x00-\x1F\x7F]") then
      throw "remoteMail: the mailUser and mailPassword options are each a line of text"
   end if
   brCurlNeeded "remoteMail"
   replace numToChar(13) with empty in pMessage
   replace numToChar(10) with numToChar(13) & numToChar(10) in pMessage
   put cuRequestNew("PUT", pServer) into tRequest
   if tRequest < 1 then throw "remoteMail: curl made no request:" && cuLastError()
   put empty into tSaid
   try
      if cuSetTextOption(tRequest, "mailFrom", pFrom) < 0 or cuSetTextOption(tRequest, "mailRcpt", pTo) < 0 \
            or cuSetOption(tRequest, "useSsl", 3) < 0 or cuSetOption(tRequest, "timeout", 30000) < 0 \
            or cuSetOption(tRequest, "connectTimeout", 10000) < 0 then
         throw "an option was refused:" && cuLastError()
      end if
      if tUser is not empty then
         if cuSetTextOption(tRequest, "username", tUser) < 0 or cuSetTextOption(tRequest, "password", brOption("mailPassword", empty)) < 0 then
            throw "the name and password were refused:" && cuLastError()
         end if
      end if
      if sOptions["caFile"] is not empty then
         if cuSetTextOption(tRequest, "caFile", brAbsolutePath(sOptions["caFile"])) < 0 then throw "the caFile option was refused:" && cuLastError()
      end if
      if cuSetBody(tRequest, pMessage) < 0 then throw "the letter was refused:" && cuLastError()
      if cuStart(tRequest) < 0 then throw "the request did not start:" && cuLastError()
      if cuWait(tRequest, 32000) is not 1 then
         get cuCancel(tRequest)
         put 28 into tResult
      else
         put cuInfo(tRequest, "result") into tResult
      end if
      if tResult is not 0 then put "curl" && tResult & ":" && cuText(tRequest, "error") into tSaid
   catch tWhy
      get cuFree(tRequest)
      throw "remoteMail:" && tWhy
   end try
   get cuFree(tRequest)
   if tSaid is not empty then
      get brLog("remoteMail", "the mail server did not take the letter:" && tSaid)
      return "mail_failed"
   end if
   return empty
end brMailByServer

-- True when pText has the form of one address, and nothing else.
function remoteIsAddress pText
   return brIsAddress(pText)
end remoteIsAddress

private function brIsAddress pText
   if pText is an array then return false
   if the number of chars of pText > 254 then return false
   if char 1 of pText is among the chars of "-." then return false
   return matchText(pText, "^[A-Za-z0-9._%+-]{1,64}@[A-Za-z0-9]([A-Za-z0-9-]*[A-Za-z0-9])?(\.[A-Za-z0-9]([A-Za-z0-9-]*[A-Za-z0-9])?)+\z")
end brIsAddress

-- A subject as a header can carry it: as it is when it is plain, else
-- in words of base64 that are short enough for a line (RFC 2047).
private function brMailWord pText
   local tOut, tPiece, tBytes, tChar
   if matchText(pText, "^[\x20-\x7E]*\z") and not (pText contains "=?") then return pText
   repeat for each char tChar in pText
      put textEncode(tChar, "UTF-8") into tBytes
      if the number of bytes of tPiece + the number of bytes of tBytes > 42 then
         put "=?UTF-8?B?" & base64Encode(tPiece) & "?=" & return & space after tOut
         put empty into tPiece
      end if
      put tBytes after tPiece
   end repeat
   put "=?UTF-8?B?" & base64Encode(tPiece) & "?=" after tOut
   return tOut
end brMailWord

private function brShellQuote pText
   replace "'" with "'\''" in pText
   return "'" & pText & "'"
end brShellQuote

-- Counts a letter to an address in this hour; false when there have
-- been pLimit already.
private function brMailCount pTo, pLimit
   local tFolder, tFile, tHex, tUmask
   put brStateFolder("mail") into tFolder
   if tFolder is empty then return true
   get binaryDecode("H*", messageDigest(textEncode(the toLower of pTo, "UTF-8"), "sha-1"), tHex)
   put tFolder & "/" & tHex & "-3600-" & (the seconds div 3600) into tFile
   if there is a file tFile and the number of bytes of url ("binfile:" & tFile) >= pLimit then return false
   put brPrivateMask() into tUmask
   try
      open file tFile for binary append
      write "1" to file tFile
      close file tFile
   end try
   brRestoreMask tUmask
   return true
end brMailCount

-- Keeps an address for a user (empty takes it away). A new address is
-- not confirmed. The result: empty, bad_address or no_user.
command remoteUserSetEmail pName, pEmail
   local tRecord
   if pEmail is an array then return "bad_address"
   put word 1 to -1 of pEmail into pEmail
   if pEmail is not empty and not brIsAddress(pEmail) then return "bad_address"
   brStoreLock kUsersStore, empty, "remoteUserSetEmail"
   put brUserRecord(pName) into tRecord
   if tRecord is not an array then
      brStoreUnlock kUsersStore, "remoteUserSetEmail"
      return "no_user"
   end if
   if tRecord["email"] is not pEmail then
      put pEmail into tRecord["email"]
      put false into tRecord["emailConfirmed"]
      delete variable tRecord["codes"]["confirm"]
      put the seconds into tRecord["changed"]
      brStorePut kUsersStore, tRecord["name"], tRecord, "remoteUserSetEmail"
   end if
   brStoreUnlock kUsersStore, "remoteUserSetEmail"
   return empty
end remoteUserSetEmail

-- The address kept for a user, or empty.
function remoteUserEmail pName
   local tRecord
   put brUserRecord(pName) into tRecord
   if tRecord is not an array then return empty
   return tRecord["email"]
end remoteUserEmail

-- True when the user has shown the address to be theirs
-- (remoteUserConfirmEmail).
function remoteUserEmailConfirmed pName
   local tRecord
   put brUserRecord(pName) into tRecord
   if tRecord is not an array then return false
   return tRecord["email"] is not empty and tRecord["emailConfirmed"] is true
end remoteUserEmailConfirmed

-- A code that lets pName choose a new password, once, within the hour
-- (the codeLifetime option). Only its hash is kept. Empty when there is
-- no such user or the user is disabled: tell the caller the same thing
-- either way, or the answer says who has an account. A new code ends
-- the one before it.
function remoteUserResetCode pName
   return brCodeMake(pName, "reset")
end remoteUserResetCode

-- Sets a new password for the holder of a reset code, and signs the
-- user out everywhere. The result: empty, weak_password (the code
-- still holds) or bad_code (wrong, used, too old, or no such user).
-- The fifth wrong code ends the code.
command remoteUserResetPassword pName, pCode, pPassword
   local tWhy
   if brWeakPassword(pPassword) then return "weak_password"
   if not brCodeTake(pName, "reset", pCode) then return "bad_code"
   remoteUserSetPassword pName, pPassword
   put the result into tWhy
   if tWhy is "no_user" then return "bad_code"
   return tWhy
end remoteUserResetPassword

-- A code that shows the user's address to be theirs. Empty when there
-- is no such user, or no address is kept for them.
function remoteUserConfirmCode pName
   if remoteUserEmail(pName) is empty then return empty
   return brCodeMake(pName, "confirm")
end remoteUserConfirmCode

-- Takes a confirm code. The result: empty, or bad_code.
command remoteUserConfirmEmail pName, pCode
   if not brCodeTake(pName, "confirm", pCode) then return "bad_code"
   brUserChange pName, "emailConfirmed", true, "remoteUserConfirmEmail"
   if the result is not empty then return "bad_code"
   return empty
end remoteUserConfirmEmail

-- Mails the user a reset code, with a few words about it; pApp names
-- the application in them (default: the mailName option). The result
-- is the same for a user there is none of, and for one with no
-- address, as for a letter that went: empty. Only what is wrong with
-- the set-up is told: no_sender, no_mailer.
command remoteUserSendReset pName, pApp
   local tCode, tTo, tWhy
   if brOption("mailFrom", empty) is empty then return "no_sender"
   if brOption("mailFile", empty) is empty and the platform is "win32" then return "no_mailer"
   put remoteUserEmail(pName) into tTo
   if tTo is empty then return empty
   put remoteUserResetCode(pName) into tCode
   if tCode is empty then return empty
   put brAppWord(pApp) into pApp
   remoteMail tTo, "Your" && pApp && "code", "Someone, we hope you, asked to choose a new password for" && brUserName(pName) && "at" && pApp & "." \
         & return & return & "The code is:" && tCode & return & return \
         & "It works once, for" && brCodeMinutes() && "minutes. If it was not you who asked, do nothing: your password is as it was." & return
   put the result into tWhy
   if tWhy is not empty and tWhy is not "mail_limit" then get brLog("remoteUserSendReset", tWhy)
   return empty
end remoteUserSendReset

-- Mails the user a code that confirms their address. The result:
-- empty, no_sender, no_mailer, no_address, or a word of remoteMail's.
command remoteUserSendConfirm pName, pApp
   local tCode, tTo
   if brOption("mailFrom", empty) is empty then return "no_sender"
   if brOption("mailFile", empty) is empty and the platform is "win32" then return "no_mailer"
   put remoteUserEmail(pName) into tTo
   if tTo is empty then return "no_address"
   put remoteUserConfirmCode(pName) into tCode
   if tCode is empty then return "no_address"
   put brAppWord(pApp) into pApp
   remoteMail tTo, "Confirm your address for" && pApp, "This address was given for" && brUserName(pName) && "at" && pApp & "." \
         & return & return & "The code is:" && tCode & return & return \
         & "It works once, for" && brCodeMinutes() && "minutes. If it was not you, do nothing." & return
   return the result
end remoteUserSendConfirm

-- Signing in by a mailed code, with no password: the user gives their
-- name, is mailed a code, and signs in with it. Only to an address the
-- user has confirmed (remoteUserConfirmEmail): one that was mistyped
-- must never be sent a way into the account.
--
--    function askCode pName
--       remoteUserSendSignInCode pName, "My App"
--       return true
--    end askCode
--
--    function signInByCode pName, pCode
--       if remoteUserSignInByCode(pName, pCode) then return remoteUser()
--       if remoteUserCodeWanted() then remoteFail "code_wanted", "Enter the code your app shows as well."
--       remoteFail "bad_code", "That code is wrong, used or too old. Ask for a new one."
--    end signInByCode

-- A code that signs pName in once, within a quarter of an hour (or the
-- codeLifetime option, when that is shorter). Only its hash is kept,
-- and a new one ends the one before. Empty when there is no such user,
-- the user is disabled, or has no confirmed address: tell the caller
-- the same thing either way.
function remoteUserSignInCode pName
   if not remoteUserEmailConfirmed(pName) then return empty
   return brCodeMake(pName, "signin")
end remoteUserSignInCode

-- Mails the user a sign-in code. The result is the same for a user
-- there is none of, and for one with no confirmed address, as for a
-- letter that went: empty. Only what is wrong with the set-up is told:
-- no_sender, no_mailer.
command remoteUserSendSignInCode pName, pApp
   local tCode, tTo, tWhy, tMinutes
   if brOption("mailFrom", empty) is empty then return "no_sender"
   if brOption("mailFile", empty) is empty and the platform is "win32" then return "no_mailer"
   put remoteUserSignInCode(pName) into tCode
   if tCode is empty then return empty
   put remoteUserEmail(pName) into tTo
   put brAppWord(pApp) into pApp
   put brCodeSlotSeconds("signin") div 60 into tMinutes
   remoteMail tTo, "Your" && pApp && "sign-in code", "Someone, we hope you, asked to sign in as" && brUserName(pName) && "at" && pApp && "with a code." \
         & return & return & "The code is:" && tCode & return & return \
         & "It works once, for" && tMinutes && "minutes. If it was not you who asked, do nothing: nobody can sign in without the code." & return
   put the result into tWhy
   if tWhy is not empty and tWhy is not "mail_limit" then get brLog("remoteUserSendSignInCode", tWhy)
   return empty
end remoteUserSendSignInCode

-- Signs in the holder of a sign-in code: true when pCode is pName's
-- code (which is then used up), the user is not disabled, and, for a
-- user who has two-step sign-in on, pTwoStepCode is a code of it as
-- well (remoteUserCodeWanted says when it is missing or wrong; the
-- mailed code then holds, to be sent again with it). The fifth wrong
-- code ends the code.
function remoteUserSignInByCode pName, pCode, pTwoStepCode
   put false into sCodeWanted
   if pName is an array or not brCodeTake(pName, "signin", pCode, true) then return false
   if not brSecondStep(pName, pTwoStepCode) then return false
   -- (taken now: of two calls with it at once, one signs in)
   if not brCodeTake(pName, "signin", pCode) then return false
   remoteSignIn brUserName(pName)
   return true
end remoteUserSignInByCode

private function brAppWord pApp
   if pApp is an array or pApp is empty then put brOption("mailName", empty) into pApp
   if not matchText(pApp, "^[A-Za-z0-9][A-Za-z0-9 ._-]{0,59}\z") then return "your account"
   return pApp
end brAppWord

private function brCodeSeconds
   local tSeconds
   put brOption("codeLifetime", 3600) into tSeconds
   if tSeconds is not an integer or tSeconds < 60 then put 3600 into tSeconds
   return tSeconds
end brCodeSeconds

private function brCodeMinutes
   return brCodeSeconds() div 60
end brCodeMinutes

-- How long a code of a kind holds: a sign-in code a quarter of an hour
-- at most (it is a sign-in, where a reset code is a new password and a
-- confirm code an address), the others codeLifetime.
private function brCodeSlotSeconds pSlot
   if pSlot is "signin" then return min(brCodeSeconds(), kSignInCodeSeconds)
   return brCodeSeconds()
end brCodeSlotSeconds

-- A code as it is compared: capitals, without the spaces and dashes a
-- person copies with it.
private function brCodeText pCode
   if pCode is an array then return empty
   replace space with empty in pCode
   replace "-" with empty in pCode
   replace tab with empty in pCode
   replace return with empty in pCode
   if the number of chars of pCode > 32 then return empty
   return the toUpper of pCode
end brCodeText

private function brCodeHash pName, pSlot, pCode
   local tHex
   get binaryDecode("H*", messageDigest(textEncode(pSlot & return & pName & return & pCode, "UTF-8"), "sha-256"), tHex)
   return tHex
end brCodeHash

-- Makes and keeps a code for a user: ten characters of an alphabet
-- with no two that look alike, shown as XXXXX-XXXXX.
private function brCodeMake pName, pSlot
   local tRecord, tCode
   put brNewCode() into tCode
   brStoreLock kUsersStore, empty, "a code"
   put brUserRecord(pName) into tRecord
   if tRecord is not an array or tRecord["disabled"] is true then
      brStoreUnlock kUsersStore, "a code"
      return empty
   end if
   put brCodeHash(tRecord["name"], pSlot, tCode) into tRecord["codes"][pSlot]["hash"]
   put the seconds + brCodeSlotSeconds(pSlot) into tRecord["codes"][pSlot]["until"]
   put 0 into tRecord["codes"][pSlot]["tries"]
   brStorePut kUsersStore, tRecord["name"], tRecord, "a code"
   brStoreUnlock kUsersStore, "a code"
   return char 1 to 5 of tCode & "-" & char 6 to 10 of tCode
end brCodeMake

-- Ten characters of kCodeLetters, at random.
private function brNewCode
   local tBytes, tIndex, tCode
   put randomBytes(10) into tBytes
   repeat with tIndex = 1 to 10
      put char (byteToNum(byte tIndex of tBytes) mod 32) + 1 of kCodeLetters after tCode
   end repeat
   return tCode
end brNewCode

-- True when pCode is the user's code of that kind, which is then used
-- up (unless pKeep is true: a code looked at before something else is
-- asked for). A wrong one is counted, and the fifth ends the code.
private function brCodeTake pName, pSlot, pCode, pKeep
   local tRecord, tKept, tRight
   put brCodeText(pCode) into pCode
   brStoreLock kUsersStore, empty, "a code"
   put brUserRecord(pName) into tRecord
   if tRecord is not an array or tRecord["disabled"] is true or tRecord["codes"][pSlot] is not an array then
      brStoreUnlock kUsersStore, "a code"
      return false
   end if
   put tRecord["codes"][pSlot] into tKept
   put false into tRight
   if tKept["until"] is an integer and tKept["until"] >= the seconds and pCode is not empty then
      put brSameText(brCodeHash(tRecord["name"], pSlot, pCode), tKept["hash"]) into tRight
   end if
   if tRight and pKeep is true then
      -- (looked at, and left as it was)
      brStoreUnlock kUsersStore, "a code"
      return true
   end if
   if tRight or tKept["until"] is not an integer or tKept["until"] < the seconds or tKept["tries"] >= kCodeTries - 1 then
      delete variable tRecord["codes"][pSlot]
   else
      add 1 to tRecord["codes"][pSlot]["tries"]
   end if
   brStorePut kUsersStore, tRecord["name"], tRecord, "a code"
   brStoreUnlock kUsersStore, "a code"
   return tRight
end brCodeTake

-- A sentence for a user, of a word the commands above left in the
-- result.
function remoteUserProblem pCode
   switch pCode
      case "bad_name"
         return "A name is letters, digits, and . _ - @, sixty-four at most."
      case "weak_password"
         return "A password has at least" && brOption("passwordMinLength", 8) && "characters."
      case "name_taken"
         return "That name is taken."
      case "no_user"
         return "There is no such user."
      case "bad_roles"
         return "A role is letters, digits, _ and -."
      case "bad_address"
         return "That is not an email address."
      case "bad_code"
         return "That code is wrong, used or too old. Ask for a new one."
      case "no_address"
         return "There is no email address for that user."
      case "mail_limit"
         return "Too many letters have gone to that address. Try again in an hour."
      case "no_sender"
      case "no_mailer"
      case "mail_failed"
         return "The letter could not be sent."
   end switch
   return "That could not be done."
end remoteUserProblem

-- A name as it is kept, or empty when it is not one.
private function brUserName pName
   if pName is an array then return empty
   put the toLower of word 1 to -1 of pName into pName
   if not matchText(pName, "^[a-z0-9][a-z0-9._@-]{0,63}\z") then return empty
   return pName
end brUserName

private function brUserRecord pName
   local tName, tRecord, tFound
   put brUserName(pName) into tName
   if tName is empty then return empty
   put brStoreGet(kUsersStore, tName, tFound, "the users") into tRecord
   if not tFound or tRecord is not an array then return empty
   return tRecord
end brUserRecord

private command brUserChange pName, pWhat, pValue, pWho
   local tRecord
   brStoreLock kUsersStore, empty, pWho
   put brUserRecord(pName) into tRecord
   if tRecord is not an array then
      brStoreUnlock kUsersStore, pWho
      return "no_user"
   end if
   put pValue into tRecord[pWhat]
   put the seconds into tRecord["changed"]
   brStorePut kUsersStore, tRecord["name"], tRecord, pWho
   brStoreUnlock kUsersStore, pWho
   return empty
end brUserChange

private function brWeakPassword pPassword
   local tLeast
   if pPassword is an array then return true
   put brOption("passwordMinLength", 8) into tLeast
   if tLeast is not an integer or tLeast < 1 then put 8 into tLeast
   return the number of chars of pPassword < tLeast
end brWeakPassword

-- Roles as they are kept: with commas and no spaces; "!" when one is
-- not a role's name.
private function brRoles pRoles
   local tRole, tKept
   if pRoles is an array then return "!"
   replace return with comma in pRoles
   repeat for each item tRole in pRoles
      put word 1 to -1 of tRole into tRole
      if tRole is empty then next repeat
      if not matchText(tRole, "^[A-Za-z0-9_-]+\z") then return "!"
      if tRole is not among the items of tKept then put tRole & comma after tKept
   end repeat
   delete the last char of tKept
   return tKept
end brRoles

----------------------------------------------------------------------
-- What remoteParams said a handler takes, held against a call

-- Empty when the pCount values of pValues are what pRules allow, else
-- a sentence for the user. A file among them, sent as base64 text, is
-- its bytes in pValues afterwards.
private function brParamsProblem pRules, @pValues, pCount, pUploaded
   local tMost, tIndex, tRule, tValue, tChoice, tFound, tRange, tBytes, tKinds
   put 0 into tMost
   repeat while pRules[tMost + 1] is an array
      add 1 to tMost
   end repeat
   if pCount > tMost then
      if tMost is 0 then return "This call takes no parameters."
      if tMost is 1 then return "This call takes one parameter."
      return "This call takes at most" && tMost && "parameters."
   end if
   repeat with tIndex = 1 to tMost
      put pRules[tIndex] into tRule
      put pValues[tIndex] into tValue
      if tIndex > pCount or tValue is empty then
         if tRule["optional"] is true or tRule["kind"] is "any" then next repeat
         return "Parameter" && tIndex && "is missing."
      end if
      switch tRule["kind"]
         case "integer"
         case "number"
            put empty into tRange
            if tRule["min"] is not empty and tRule["max"] is not empty then
               put " from" && tRule["min"] && "to" && tRule["max"] into tRange
            else if tRule["min"] is not empty then
               put " of" && tRule["min"] && "or more" into tRange
            end if
            put tValue is not an array into tFound
            if tFound and tRule["kind"] is "integer" then put tValue is an integer into tFound
            if tFound and tRule["kind"] is "number" then put tValue is a number into tFound
            if tFound and tRule["min"] is not empty then put tValue >= tRule["min"] into tFound
            if tFound and tRule["max"] is not empty then put tValue <= tRule["max"] into tFound
            if not tFound then
               if tRule["kind"] is "integer" then return "Parameter" && tIndex && "must be a whole number" & tRange & "."
               return "Parameter" && tIndex && "must be a number" & tRange & "."
            end if
            break
         case "text"
            if tValue is an array or the number of chars of tValue > tRule["max"] then
               return "Parameter" && tIndex && "must be text of at most" && tRule["max"] && "characters."
            end if
            break
         case "oneof"
            put false into tFound
            if tValue is not an array then
               repeat for each item tChoice in tRule["choices"]
                  if word 1 to -1 of tChoice is tValue then put true into tFound
               end repeat
            end if
            if not tFound then
               replace comma with ", " in tRule["choices"]
               return "Parameter" && tIndex && "must be one of:" && tRule["choices"] & "."
            end if
            break
         case "boolean"
            if tValue is an array or tValue is not among the items of "true,false" then
               return "Parameter" && tIndex && "must be true or false."
            end if
            break
         case "array"
            if tValue is not an array then
               return "Parameter" && tIndex && "must be a list."
            end if
            break
         case "file"
            if tIndex is pUploaded then
               -- (an upload: the request's own bytes, with nothing to
               -- decode)
               if the number of bytes of tValue > tRule["max"] then
                  return "Parameter" && tIndex && "must be a file of at most" && tRule["max"] && "bytes."
               end if
            else
               -- (base64 as the clients write it: its letters only, in
               -- fours. What it would be as bytes is counted before any of
               -- it is decoded.)
               if tValue is an array or the number of chars of tValue mod 4 is not 0 \
                     or not matchText(tValue, "^[A-Za-z0-9+/]+={0,2}\z") then
                  return "Parameter" && tIndex && "must be a file."
               end if
               put the number of chars of tValue div 4 * 3 into tBytes
               if char -1 of tValue is "=" then subtract 1 from tBytes
               if char -2 of tValue is "=" then subtract 1 from tBytes
               if tBytes > tRule["max"] then
                  return "Parameter" && tIndex && "must be a file of at most" && tRule["max"] && "bytes."
               end if
               put base64Decode(tValue) into tValue
               if the number of bytes of tValue is not tBytes then
                  return "Parameter" && tIndex && "must be a file."
               end if
            end if
            if tRule["kinds"] is not empty and remoteFileKind(tValue) is not among the items of tRule["kinds"] then
               put tRule["kinds"] into tKinds
               replace comma with ", " in tKinds
               return "Parameter" && tIndex && "must be a file of one of these kinds:" && tKinds & "."
            end if
            put tValue into pValues[tIndex]
            break
      end switch
   end repeat
   return empty
end brParamsProblem

----------------------------------------------------------------------
-- Links to files
--
-- A link is "<seconds it ends at>.<flags>.<which record>.<name>.<mac>":
-- the record by its place in the state folder (the two digests the
-- store names it by), the name in base64 as addresses take it, and
-- the HMAC-SHA256 of all that comes before it under a key that never
-- leaves the state folder. Nothing in it is secret but nothing in it
-- can be changed: another file, a later time or "show it" for "save
-- it" is another text, with another MAC.

-- The path of the record pKey of the store pStore when it is there,
-- or empty. (On Windows a writer takes the old record away before it
-- moves the new one in: while one is at it, it is waited for.)
private function brStoreThere pStore, pKey, pWho
   local tFile
   put brStoreFile(pStore, pKey, false, pWho) into tFile
   if tFile is empty then return empty
   if there is no file tFile and the platform is "win32" then
      repeat 50 times
         if not brStoreBeingWritten(tFile) then exit repeat
         wait 10 milliseconds
         if there is a file tFile then exit repeat
      end repeat
   end if
   if there is no file tFile then return empty
   return tFile
end brStoreThere

-- The key the links are signed with: 32 bytes made by chance, kept as
-- hex in a store of the library's own. pMake: make one when there is
-- none (under the store's lock, so that two requests do not each make
-- one); without it, empty when there is none.
private function brLinkKey pMake
   local tKey, tFound
   if sLinkKey is not empty then return sLinkKey
   put brStoreGet(kLinkStore, "key", tFound, "remoteFileLink") into tKey
   if not matchText(tKey, "^[0-9a-f]{64}\z") then
      if pMake is not true then return empty
      brStoreLock kLinkStore, 10, "remoteFileLink"
      put brStoreGet(kLinkStore, "key", tFound, "remoteFileLink") into tKey
      if not matchText(tKey, "^[0-9a-f]{64}\z") then
         get binaryDecode("H*", randomBytes(32), tKey)
         brStorePut kLinkStore, "key", tKey, "remoteFileLink"
      end if
      brStoreUnlock kLinkStore, "remoteFileLink"
   end if
   put tKey into sLinkKey
   return tKey
end brLinkKey

private function brLinkMac pText, pKey
   return remoteHmac(textEncode(kLinkContext & numToChar(10) & pText, "UTF-8"), textEncode(pKey, "UTF-8"), "bytes")
end brLinkMac

-- Bytes in base64 as an address takes it: "-" and "_" for "+" and "/",
-- and nothing at the end.
private function brBase64Url pBytes
   local tText
   put base64Encode(pBytes) into tText
   replace return with empty in tText
   replace "=" with empty in tText
   replace "+" with "-" in tText
   replace "/" with "_" in tText
   return tText
end brBase64Url

private function brFromBase64Url pText
   if not matchText(pText, "^[A-Za-z0-9_-]*\z") or the number of chars of pText mod 4 is 1 then return empty
   replace "-" with "+" in pText
   replace "_" with "/" in pText
   repeat while the number of chars of pText mod 4 is not 0
      put "=" after pText
   end repeat
   return base64Decode(pText)
end brFromBase64Url

-- A name a file is saved under: letters, digits, ".", "_", "-" and
-- spaces, 120 at most, and none that begins with a dot (as
-- remoteFileAnswer's). Empty for none.
private function brLinkName pName
   local tChar, tName
   if pName is an array then return empty
   repeat for each char tChar in char 1 to 120 of pName
      if matchText(tChar, "[A-Za-z0-9._ -]") then
         put tChar after tName
      else
         put "_" after tName
      end if
   end repeat
   repeat while char 1 of tName is "."
      delete char 1 of tName
   end repeat
   return word 1 to -1 of tName
end brLinkName

-- The name of the page that is being run, as "remote.lc".
private function brPageName
   set the itemDelimiter to "/"
   return item -1 of brPagePath()
end brPageName

-- The signed text of a request that asks for a link (a GET or a HEAD
-- with "l=" in its address), or empty.
private function brLinkText
   local tText
   if the toUpper of $_SERVER["REQUEST_METHOD"] is not among the items of "GET,HEAD" then return empty
   if not matchText($_SERVER["QUERY_STRING"], "(?:^|&)l=([A-Za-z0-9._-]{1,700})(?:&|\z)", tText) then return empty
   return tText
end brLinkText

-- Whether this request is one for a link, on a server that has ever
-- made one. Where none was made there is no key, no link can be
-- right, and the request is answered as any GET is (405, by brHandle).
private function brLinkAsked
   local tError
   if brLinkText() is empty then return false
   try
      return brLinkKey(false) is not empty
   catch tError
      return false
   end try
end brLinkAsked

-- Answers a request for a link: the file, a part of it (Range), "not
-- changed" (If-None-Match), or why not, in words for a person, since a
-- person may be looking at it. Nothing here starts a session or reads
-- a cookie.
private command brServeLink pStarted
   local tStatus, tHeaders, tBody, tType, tWhy, tError, tWait, tOrigin
   put "link" into sCall
   put 200 into tStatus
   try
      put brOverLimit("all", brOption("rateLimit", "600/60")) into tWait
      if tWait > 0 then
         put 429 into tStatus
         put "Retry-After:" && tWait into tHeaders
         put "Too many requests; try again in" && tWait && "seconds." into tBody
      else
         brLinkFile brLinkText(), tStatus, tHeaders, tBody, tType, tWhy
      end if
   catch tError
      put 500 into tStatus
      put empty into tHeaders
      put empty into tType
      put "The server could not answer." into tBody
      get brLog("link", tError)
   end try
   if tWhy is not empty then get brLog("link", "refused:" && tWhy)
   -- a page of another site that the back end lists may read it with fetch
   put $_SERVER["HTTP_ORIGIN"] into tOrigin
   if tOrigin is not empty and not brSameOrigin(tOrigin) and tOrigin is among the lines of sOptions["allowedOrigins"] then
      put "Access-Control-Allow-Origin:" && tOrigin & return & "Vary: Origin" into line (the number of lines of tHeaders + 1) of tHeaders
   end if
   put header "Status:" && tStatus && brStatusText(tStatus)
   if tType is empty then
      -- (words for whoever followed the link)
      put "text/plain; charset=utf-8" into tType
      put textEncode(tBody, "UTF-8") into tBody
      put "Cache-Control: no-store" into line (the number of lines of tHeaders + 1) of tHeaders
   end if
   put header "Content-Type:" && tType
   put header "X-Content-Type-Options: nosniff"
   put header "Content-Security-Policy: sandbox; default-src 'none'"
   put header "Referrer-Policy: no-referrer"
   repeat for each line tError in tHeaders
      if tError is not empty then put header tError
   end repeat
   -- (a HEAD is told how long the answer to a GET would be, and is
   -- sent none of it)
   if tStatus is not 304 then put header "Content-Length:" && the number of bytes of tBody
   if the toUpper of $_SERVER["REQUEST_METHOD"] is "HEAD" or tStatus is 304 then put empty into tBody
   put binary tBody
   if sOptions["auditFile"] is not empty then
      brAudit tStatus, empty, the milliseconds - pStarted
   end if
end brServeLink

-- The answer to the link pText: rStatus, rHeaders (a line each), rBody
-- and rType (empty when the body is words about why not, which rWhy
-- says for the log in more words than the caller is given).
private command brLinkFile pText, @rStatus, @rHeaders, @rBody, @rType, @rWhy
   local tUntil, tFlags, tWhich, tName, tMac, tSigned, tFile, tData, tFound, tKey, tRecord, tKind, tShown
   local tSize, tTag, tLeft, tFirst, tLast, tRange, tGiven, tSecret
   put empty into rType
   put empty into rWhy
   put 404 into rStatus
   put "There is no such link." into rBody
   set the itemDelimiter to "."
   if the number of items of pText is not 5 then
      put "not a link's text" into rWhy
      exit brLinkFile
   end if
   put item 1 of pText into tUntil
   put item 2 of pText into tFlags
   put item 3 of pText into tWhich
   put item 4 of pText into tName
   put item 5 of pText into tMac
   put item 1 to 4 of pText into tSigned
   -- the MAC first, in a time that tells nothing of it; nothing of the
   -- text is gone by before it is known to be this server's
   put brLinkKey(false) into tSecret
   if tSecret is empty then
      -- (thrown away since this request began: remoteForgetLinks)
      put "the links were forgotten" into rWhy
      exit brLinkFile
   end if
   -- (as the text this server writes, and not as the bytes it reads as:
   -- the last of 43 letters of base64 holds two bits that no byte
   -- reads, so four texts read as one signature, and a link changed in
   -- that letter was taken)
   if not brSameText(tMac, brBase64Url(brLinkMac(tSigned, tSecret))) then
      put "the signature is not this server's (a link changed on the way, or made before remoteForgetLinks)" into rWhy
      exit brLinkFile
   end if
   if not matchText(tUntil, "^[0-9]{1,12}\z") or not matchText(tWhich, "^[0-9a-f]{80}\z") or tFlags is not among the items of "-.d" then
      put "a signed link of a shape this version does not make" into rWhy
      exit brLinkFile
   end if
   if the seconds > tUntil then
      put 410 into rStatus
      put "This link has run out." into rBody
      exit brLinkFile
   end if
   put brStateFolder("store") & "/" & char 1 to 40 of tWhich & "/" & char 41 to 80 of tWhich & ".rec" into tFile
   if there is no file tFile and the platform is "win32" then
      repeat 50 times
         if not brStoreBeingWritten(tFile) then exit repeat
         wait 10 milliseconds
         if there is a file tFile then exit repeat
      end repeat
   end if
   if there is a file tFile then
      put brStoreRead(brReadFile(tFile), tFound, tKey) into tRecord
   end if
   if tRecord is not an array or "data" is not among the keys of tRecord then
      -- (the file was deleted since the link was made; or the record
      -- is no file's, which no link of remoteFileLink's is for)
      put "The file this link was for is no longer there." into rBody
      exit brLinkFile
   end if
   put tRecord["data"] into tData
   put the number of bytes of tData into tSize

   -- what it is, by its own first bytes; what the application called
   -- it only where that can do no harm
   put remoteFileKind(tData) into tKind
   put false into tShown
   switch tKind
      case "png"
      case "jpeg"
      case "gif"
      case "webp"
         put "image/" & tKind into rType
         put (tFlags is not "d") into tShown
         break
      case "pdf"
         put "application/pdf" into rType
         break
      case "zip"
         put "application/zip" into rType
         break
      default
         put the toLower of tRecord["type"] into rType
         if rType is "text/plain" then
            put "text/plain; charset=utf-8" into rType
         else if not matchText(rType, "^(audio|video)/[a-z0-9][a-z0-9.+-]{0,60}\z") then
            put "application/octet-stream" into rType
         end if
   end switch
   put textDecode(brFromBase64Url(tName), "UTF-8") into tName
   put brLinkName(tName) into tName
   if tName is empty then
      put "file" into tName
      if tKind is "jpeg" then
         put ".jpg" after tName
      else if tKind is not empty then
         put "." & tKind after tName
      end if
   end if
   if tShown then
      put "Content-Disposition: inline; filename=" & quote & tName & quote into rHeaders
   else
      put "Content-Disposition: attachment; filename=" & quote & tName & quote into rHeaders
   end if

   -- a browser that has these bytes already is told so, and sent none
   get binaryDecode("H*", sha1Digest(tData), tTag)
   put quote & char 1 to 32 of tTag & quote into tTag
   put tUntil - the seconds into tLeft
   if tLeft > 3600 then put 3600 into tLeft
   put return & "ETag:" && tTag & return & "Cache-Control: private, max-age=" & tLeft & return & "Accept-Ranges: bytes" after rHeaders
   put $_SERVER["HTTP_IF_NONE_MATCH"] into tGiven
   if tGiven is not empty and (tGiven is "*" or tGiven contains tTag) then
      put 304 into rStatus
      put empty into rBody
      exit brLinkFile
   end if

   -- one part of it, for a player that seeks and a download taken up
   -- again ("bytes=0-99", "bytes=100-", "bytes=-100"); anything else
   -- asked for (several parts, a part that ends before it begins) is
   -- answered with the whole, as is a part asked for of bytes that
   -- have changed since (If-Range)
   put 200 into rStatus
   put tData into rBody
   put $_SERVER["HTTP_RANGE"] into tRange
   put $_SERVER["HTTP_IF_RANGE"] into tGiven
   if tGiven is not empty and tGiven is not tTag then exit brLinkFile
   if not matchText(tRange, "^bytes=([0-9]{0,15})-([0-9]{0,15})\z", tFirst, tLast) then exit brLinkFile
   if tFirst is empty and tLast is empty then exit brLinkFile
   if tFirst is empty then
      -- (the last so many bytes)
      put max(1, tSize - tLast + 1) into tFirst
      put tSize into tLast
   else
      if tLast is not empty and tLast < tFirst then exit brLinkFile
      add 1 to tFirst
      if tLast is empty or tLast + 1 > tSize then
         put tSize into tLast
      else
         add 1 to tLast
      end if
   end if
   if tFirst < 1 or tFirst > tSize then
      put 416 into rStatus
      put empty into rType
      put "Content-Range: bytes */" & tSize into rHeaders
      put "That part of the file is not there." into rBody
      exit brLinkFile
   end if
   put 206 into rStatus
   put byte tFirst to tLast of tData into rBody
   put return & "Content-Range: bytes" && (tFirst - 1) & "-" & (tLast - 1) & "/" & tSize after rHeaders
end brLinkFile

----------------------------------------------------------------------
-- The request

-- An upload is a call and a file in one request, the file as it is
-- and not as base64 text inside the call: the length of the call in
-- bytes as a number, a line's end, the call (written as any call is,
-- with "file": the place among its parameters where the file goes, and
-- null in that place), and then the file's bytes to the request's end.
--
--    60
--    {"v":1,"call":"addPhoto","params":["holiday",null],"file":2}...
--
-- It comes as application/octet-stream and is in everything else a
-- call: the X-Beyond-Remote header, the session's token, the limits,
-- what the page said of the handler's parameters, a key (remoteOnce).
-- The bytes go only to a parameter the page described as a file, which
-- says how large they may be and of what kinds. Takes the request's
-- body in xRaw and leaves the call there, with the file in rData;
-- false when the body is not made so.
private function brUploadParts @xRaw, @rData
   local tEnd, tLength, tStart
   put byteOffset(numToByte(10), byte 1 to 8 of xRaw) into tEnd
   if tEnd < 2 then return false
   put byte 1 to tEnd - 1 of xRaw into tLength
   if not matchText(tLength, "^[1-9][0-9]{0,6}\z") then return false
   put tEnd into tStart
   if tStart + tLength > the number of bytes in xRaw then return false
   put byte tStart + tLength + 1 to -1 of xRaw into rData
   put byte tStart + 1 to tStart + tLength of xRaw into xRaw
   return true
end brUploadParts

private command brHandle @rStatus, @rBody, @rHeaders
   local tMethod, tOrigin, tCors, tLength, tMax, tRaw, tRequest, tShape, tWait, tType, tUpload

   put empty into sUploadPlace
   put empty into sUploadData
   put (the toLower of $_SERVER["HTTP_X_BEYOND_REMOTE_ERRORS"] is "body") into sErrorsInBody
   put (the toLower of $_SERVER["HTTP_X_BEYOND_REMOTE_AUTH"] is "token") into sWantsToken
   put the toUpper of $_SERVER["REQUEST_METHOD"] into tMethod

   -- another site's page: only from a listed origin
   put $_SERVER["HTTP_ORIGIN"] into tOrigin
   if tOrigin is not empty and not brSameOrigin(tOrigin) then
      if tOrigin is not among the lines of sOptions["allowedOrigins"] then
         brAnswerError 403, "origin_refused", "This site may not call the server.", empty, rStatus, rBody
         exit brHandle
      end if
      put "Access-Control-Allow-Origin:" && tOrigin & return & \
            "Access-Control-Allow-Credentials: true" & return & \
            "Vary: Origin" into rHeaders
      put true into tCors
   end if

   if tMethod is "OPTIONS" then
      if tCors is true then
         put return & "Access-Control-Allow-Methods: POST" & return & \
               "Access-Control-Allow-Headers: Content-Type, X-Beyond-Remote, X-Beyond-CSRF, X-Beyond-Remote-Errors, X-Beyond-Remote-Auth, X-Beyond-Token" & return & \
               "Access-Control-Max-Age: 600" after rHeaders
      end if
      put 204 into rStatus
      put empty into rBody
      exit brHandle
   end if

   if tMethod is not "POST" then
      put "Allow: POST" into rHeaders
      brAnswerError 405, "method", "Calls are sent with POST.", empty, rStatus, rBody
      exit brHandle
   end if
   -- a header a plain form of another site cannot send
   if $_SERVER["HTTP_X_BEYOND_REMOTE"] is not kProtocol then
      brAnswerError 400, "not_a_call", "The X-Beyond-Remote header is missing.", empty, rStatus, rBody
      exit brHandle
   end if
   put brOverLimit("all", brOption("rateLimit", "600/60")) into tWait
   if tWait > 0 then
      put "Retry-After:" && tWait into line (the number of lines of rHeaders + 1) of rHeaders
      brAnswerError 429, "too_many", "Too many calls; try again in" && tWait && "seconds.", empty, rStatus, rBody
      exit brHandle
   end if
   -- (an upload is a call whose file comes as the request's own bytes,
   -- after the call: brUploadParts)
   put the toLower of $_SERVER["CONTENT_TYPE"] into tType
   put (tType begins with "application/octet-stream") into tUpload
   if not tUpload and not (tType begins with "application/json") then
      brAnswerError 415, "content_type", "Calls are sent as application/json.", empty, rStatus, rBody
      exit brHandle
   end if

   put sOptions["maxRequestBytes"] into tMax
   if tMax is not an integer or tMax < 1 then put kDefaultRequestBytes into tMax
   put $_SERVER["CONTENT_LENGTH"] into tLength
   if tLength is not an integer or tLength < 0 then
      brAnswerError 411, "length", "The request has no length.", empty, rStatus, rBody
      exit brHandle
   end if
   if tLength > tMax then
      brAnswerError 413, "too_large", "The request is too large.", empty, rStatus, rBody
      exit brHandle
   end if
   put $_POST_RAW into tRaw
   put true into sBodyRead
   if the number of bytes in tRaw > tMax then
      brAnswerError 413, "too_large", "The request is too large.", empty, rStatus, rBody
      exit brHandle
   end if
   if tUpload then
      -- (the call is what is read from here on, as of any request)
      if not brUploadParts(tRaw, sUploadData) then
         brAnswerError 400, "bad_request", "The request is not an upload.", empty, rStatus, rBody
         exit brHandle
      end if
   end if

   if brTooDeep(tRaw) then
      brAnswerError 400, "bad_request", "The request is not a call.", empty, rStatus, rBody
      exit brHandle
   end if
   try
      put jsonDecodeWithShape(textDecode(tRaw, "UTF-8"), tShape) into tRequest
   catch tError
      put empty into tRequest
   end try
   if tUpload then
      -- one call, its parameters a list, with "file": the place in the
      -- list that the call left empty (null) for the request's bytes
      if tRequest is not an array or jsonKindOf(tShape, empty) is not "dictionary" \
            or jsonKindOf(tShape, "call") is not "string" or jsonKindOf(tShape, "file") is not "number" \
            or not matchText(tRequest["file"], "^[1-9][0-9]{0,2}\z") or jsonKindOf(tShape, "params") is not "sequence" then
         brAnswerError 400, "bad_request", "The request is not an upload.", empty, rStatus, rBody
         exit brHandle
      end if
      if tRequest["file"] > kMaxParams then
         brAnswerError 400, "bad_request", "A call takes at most" && kMaxParams && "parameters.", empty, rStatus, rBody
         exit brHandle
      end if
      if jsonKindOf(tShape, "params" & return & tRequest["file"]) is not "null" then
         brAnswerError 400, "bad_request", "The request is not an upload.", empty, rStatus, rBody
         exit brHandle
      end if
      put tRequest["file"] into sUploadPlace
   end if
   -- several calls in one request ("calls", a list of them, where one
   -- call has "call"): each is answered as it would be alone
   if tRequest is an array and jsonKindOf(tShape, empty) is "dictionary" and jsonKindOf(tShape, "call") is not "string" \
         and jsonKindOf(tShape, "calls") is "sequence" and brBatchMost() > 0 then
      brBatch tRequest, tShape, rStatus, rBody
      exit brHandle
   end if
   if tRequest is not an array or jsonKindOf(tShape, empty) is not "dictionary" \
         or jsonKindOf(tShape, "call") is not "string" then
      brAnswerError 400, "bad_request", "The request is not a call.", empty, rStatus, rBody
      exit brHandle
   end if

   -- a token the request came with says who is calling; one that is
   -- unknown or has run out says nobody
   if $_SERVER["HTTP_X_BEYOND_TOKEN"] is not empty then
      put true into sWantsToken
      brReadSignInToken $_SERVER["HTTP_X_BEYOND_TOKEN"]
   end if
   brRunCall tRequest, tShape, empty, rStatus, rBody, rHeaders
end brHandle

-- One call of a request, from its name to its answer, with what is
-- done after every call whatever became of it. pRequest is the call
-- ("call", "params", "once"), pShape the shape of the whole request
-- and pPath where in it the call is: empty, or for one of several
-- "calls", its number and a line's end.
private command brRunCall pRequest, pShape, pPath, @rStatus, @rBody, @rHeaders
   local tError, tLeaked
   put empty into sResultShape
   put empty into sCall
   put empty into sTryFile
   put empty into sOnceKey
   put empty into sOnceFile
   put false into sSignChanged
   brQueueHold
   try
      brOneCall pRequest, pShape, pPath, rStatus, rBody, rHeaders
   catch tError
      brAnswerError 500, "internal", "The server could not complete the call.", brLog("remoteServe", tError), rStatus, rBody
   end try
   -- an answer that holds a secret the handler asked for is not sent
   -- (remoteSecret), and is not what is kept for the call's key either
   put brSecretIn(rBody) into tLeaked
   if tLeaked is not empty then
      brAnswerError 500, "internal", "The server could not complete the call.", brLog(sCall, "refused: the answer held the secret" && tLeaked), rStatus, rBody
      put empty into sNewToken
   end if
   brOnceFinish rStatus, rBody
   put empty into sOnceKey
   -- (what it put in the queue goes there when it ended well)
   brQueueLetGo (rStatus is 200)
   -- (a handler that failed between remoteStoreLock and remoteStoreUnlock
   -- holds nobody up, the next call of the same request neither)
   brStoreUnlockAll
end brRunCall

private command brOneCall pRequest, pShape, pPath, @rStatus, @rBody, @rHeaders
   local tCall, tKind, tValue, tHow, tAccess, tIndex, tP, tWait, tRole, tCount, tWhy, tKey

   put pRequest["call"] into tCall

   -- the calls the library answers itself
   if tCall is "remote.hello" then
      brHello rStatus, rBody
      exit brOneCall
   end if

   if not brIsHandlerName(tCall) or tCall is not among the keys of sExposed then
      brAnswerError 404, "no_such_call", "There is no such call.", empty, rStatus, rBody
      exit brOneCall
   end if
   put tCall into sCall
   if sAppStack is empty then
      brAnswerError 500, "internal", "The server could not complete the call.", brLog(tCall, "remoteServe before remoteApp"), rStatus, rBody
      exit brOneCall
   end if
   if brAppIsServed() then
      brAnswerError 500, "internal", "The server could not complete the call.", \
            brLog(tCall, "refused: the application script" && sAppFile && "is under the document root, where the web server would hand it out; move it, or set allowAppInDocumentRoot"), rStatus, rBody
      exit brOneCall
   end if
   -- a key for programs makes the calls it was made for, and never one
   -- of the admin screens, which are for a person
   if sApiKeyId is not empty and sTokenUser is not empty then
      if sExposed[tCall]["admin"] is true or (sApiKeyCalls is not empty and not (tCall is among the items of sApiKeyCalls)) then
         brAnswerError 403, "forbidden", "This key may not make that call.", empty, rStatus, rBody
         exit brOneCall
      end if
   end if

   put brOverLimit(the toLower of tCall, sExposed[tCall]["limit"], empty, true) into tWait
   if tWait > 0 then
      put "Retry-After:" && tWait into line (the number of lines of rHeaders + 1) of rHeaders
      -- (a limit on one handler is a limit on tries, at a password
      -- mostly: said so, where "too many calls" reads as a busy server)
      brAnswerError 429, "too_many", "Too many tries; try again in" && tWait && "seconds.", empty, rStatus, rBody
      exit brOneCall
   end if

   put sExposed[tCall]["access"] into tAccess
   put empty into tRole
   if tAccess begins with "role:" then
      -- a role is asked of a signed-in user: all that holds for
      -- "signedIn" holds, and then the role
      put char 6 to -1 of tAccess into tRole
      put "signedIn" into tAccess
   end if
   if tAccess is "signedIn" and sWantsToken is true then
      -- a token is sent by the client's own script, never by a browser
      -- for another site's page, so it needs no second token
      if sTokenUser is empty then
         brAnswerError 401, "sign_in", "Sign in first.", empty, rStatus, rBody
         exit brOneCall
      end if
   else if tAccess is "signedIn" then
      if $_COOKIE[brCookieName()] is empty then
         brAnswerError 401, "sign_in", "Sign in first.", empty, rStatus, rBody
         exit brOneCall
      end if
      brStartSession
      if $_SESSION[kSessionUser] is empty then
         brAnswerError 401, "sign_in", "Sign in first.", empty, rStatus, rBody
         exit brOneCall
      end if
      if not brSameText($_SERVER["HTTP_X_BEYOND_CSRF"], $_SESSION[kSessionToken]) then
         brAnswerError 403, "csrf", "The session token is missing or old.", empty, rStatus, rBody
         exit brOneCall
      end if
   end if

   if tRole is not empty then
      if not remoteHasRole(tRole) then
         brAnswerError 403, "forbidden", "You may not do that.", empty, rStatus, rBody
         exit brOneCall
      end if
   end if

   -- a signed-in user's own counts, from whatever addresses
   if tAccess is "signedIn" then
      put brOverLimit("user-all", brOption("userRateLimit", "0"), "user" & return & remoteUser()) into tWait
      if tWait <= 0 then
         put brOverLimit("user" & return & the toLower of tCall, sExposed[tCall]["userLimit"], "user" & return & remoteUser()) into tWait
      end if
      if tWait > 0 then
         put "Retry-After:" && tWait into line (the number of lines of rHeaders + 1) of rHeaders
         brAnswerError 429, "too_many", "Too many calls; try again in" && tWait && "seconds.", empty, rStatus, rBody
         exit brOneCall
      end if
   end if

   -- the parameters: a JSON array gives them in order (eight at most),
   -- anything else is the one parameter
   put jsonKindOf(pShape, pPath & "params") into tKind
   if tKind is "sequence" then
      if the number of elements of pRequest["params"] > kMaxParams then
         brAnswerError 400, "bad_request", "A call takes at most" && kMaxParams && "parameters.", empty, rStatus, rBody
         exit brOneCall
      end if
      repeat with tIndex = 1 to kMaxParams
         put pRequest["params"][tIndex] into tP[tIndex]
      end repeat
      put the number of elements of pRequest["params"] into tCount
   else if "params" is among the keys of pRequest then
      put pRequest["params"] into tP[1]
      put 1 into tCount
   else
      put 0 into tCount
   end if

   -- an upload: the request's own bytes are the parameter the call
   -- left empty for them, and only where the page said a file goes
   -- (which says how large one may be, too)
   if sUploadPlace is not empty then
      if sExposed[tCall]["params"][sUploadPlace]["kind"] is not "file" then
         brAnswerError 422, "bad_params", "Parameter" && sUploadPlace && "is not a file.", empty, rStatus, rBody
         exit brOneCall
      end if
      put sUploadData into tP[sUploadPlace]
   end if

   -- what the page said the handler takes (remoteParams), checked
   -- before the handler sees any of it
   if sExposed[tCall]["params"] is an array then
      put brParamsProblem(sExposed[tCall]["params"], tP, tCount, sUploadPlace) into tWhy
      if tWhy is not empty then
         brAnswerError 422, "bad_params", tWhy, empty, rStatus, rBody
         exit brOneCall
      end if
   end if

   -- A handler of the application script itself, and no other: a name
   -- the script does not have would go on along the message path to a
   -- handler of that name in a library in use, this one among them
   -- (remoteSignIn, exposed by mistake, would sign a caller in as anyone).
   -- The admin screens' calls (remoteAdmin) are this library's own, and
   -- go to brAdminCall by their names, never along the message path.
   if sExposed[tCall]["admin"] is true then
      put "admin" into tKind
   else
      put brAppHandlerKind(tCall) into tKind
   end if
   if tKind is empty then
      brAnswerError 500, "internal", "The server could not complete the call.", \
            brLog(tCall, "exposed, but the application script has no such handler"), rStatus, rBody
      exit brOneCall
   end if

   -- a call that came with a key, for a handler the page named with
   -- remoteOnce: run for the first of them, answered from what was
   -- kept for the others. (For any other handler a key is not looked
   -- at, as it was not before there were keys.)
   if sExposed[tCall]["once"] is true and jsonKindOf(pShape, pPath & "once") is not among the items of ",null" then
      put pRequest["once"] into tKey
      if jsonKindOf(pShape, pPath & "once") is not "string" or not matchText(tKey, "^[A-Za-z0-9_-]{16,128}\z") then
         brAnswerError 400, "bad_request", "A call's key is 16 to 128 letters, digits, - or _.", empty, rStatus, rBody
         exit brOneCall
      end if
      if not brOnceBegin(tCall, tKey, tP, tCount, rStatus, rBody, rHeaders) then
         exit brOneCall
      end if
   end if

   try
      if tKind is "admin" then
         put brAdminCall(tCall, tP[1]) into tValue
         put "handled" into tHow
      else
         if tKind is "function" then
            dispatch function tCall to stack sAppStack with tP[1], tP[2], tP[3], tP[4], tP[5], tP[6], tP[7], tP[8]
         else
            dispatch command tCall to stack sAppStack with tP[1], tP[2], tP[3], tP[4], tP[5], tP[6], tP[7], tP[8]
         end if
         put it into tHow
         put the result into tValue
      end if
   catch tError
      if tError begins with kFailMark & tab then
         set the itemDelimiter to tab
         brAnswerError 422, item 2 of tError, item 3 to -1 of tError, empty, rStatus, rBody
      else
         brAnswerError 500, "internal", "The server could not complete the call.", brLog(tCall, tError), rStatus, rBody
      end if
      exit brOneCall
   end try
   if tHow is not "handled" then
      brAnswerError 500, "internal", "The server could not complete the call.", \
            brLog(tCall, "exposed, but the application script has no such handler"), rStatus, rBody
      exit brOneCall
   end if

   try
      put "{" & quote & "v" & quote & ":" & kProtocol & "," & quote & "ok" & quote & ":true," & quote & "result" & quote & ":" & \
            brJSON(tValue, sResultShape) & "}" into rBody
      put 200 into rStatus
   catch tError
      brAnswerError 500, "internal", "The server could not complete the call.", brLog(tCall, "the result could not be written as JSON:" && tError), rStatus, rBody
   end try
end brOneCall

----------------------------------------------------------------------
-- Several calls in one request
--
-- A request with "calls", a list of calls, in place of "call":
--
--    {"v":1,"calls":[{"call":"quoteFor","params":[250,"gold"]},
--                    {"call":"priceLadder"}]}
--
-- is answered with a list of answers in the same order, each what its
-- call would have been answered alone, a refusal or an error too:
--
--    {"v":1,"ok":true,"results":[{"v":1,"ok":true,"result":412.5},
--                                {"v":1,"ok":false,"error":{...}}]}
--
-- The calls are run one after another, each through everything one
-- call goes through, and each counts as a call against the limits.
-- After a call that signed someone in or out the rest are not run
-- ("not_run"): they came with what stood for the caller before. A
-- request that is not a list of calls, or has more than the page takes
-- (the batchCalls option), is refused whole, and nothing of it is run.

private function brBatchMost
   local tMost
   put sOptions["batchCalls"] into tMost
   if tMost is not an integer or tMost < 0 then return kBatchCalls
   return min(tMost, kBatchMost)
end brBatchMost

private command brBatch pRequest, pShape, @rStatus, @rBody
   local tMost, tCount, tIndex, tPath, tStatus, tBody, tDropped, tStopped, tWait, tStarted, tAll
   put brBatchMost() into tMost
   put the number of elements of pRequest["calls"] into tCount
   if tCount < 1 or tCount > tMost then
      brAnswerError 400, "bad_request", "A request brings from 1 to" && tMost && "calls.", empty, rStatus, rBody
      exit brBatch
   end if
   repeat with tIndex = 1 to tCount
      put "calls" & return & tIndex into tPath
      if jsonKindOf(pShape, tPath) is not "dictionary" or jsonKindOf(pShape, tPath & return & "call") is not "string" then
         brAnswerError 400, "bad_request", "The request is not a call.", empty, rStatus, rBody
         exit brBatch
      end if
   end repeat

   -- a token the request came with says who is calling; one that is
   -- unknown or has run out says nobody
   if $_SERVER["HTTP_X_BEYOND_TOKEN"] is not empty then
      put true into sWantsToken
      brReadSignInToken $_SERVER["HTTP_X_BEYOND_TOKEN"]
   end if

   put false into tStopped
   repeat with tIndex = 1 to tCount
      put the milliseconds into tStarted
      put empty into sCall
      -- (what one call's answer would say in a header, when to ask
      -- again, has no place in an answer to several)
      put empty into tDropped
      put 0 into tWait
      if tStopped then
         brAnswerError 409, "not_run", "Not run: a call before it in the request signed someone in or out.", empty, tStatus, tBody
      else
         -- (the first was counted when the request came)
         if tIndex > 1 then put brOverLimit("all", brOption("rateLimit", "600/60")) into tWait
         if tWait > 0 then
            brAnswerError 429, "too_many", "Too many calls; try again in" && tWait && "seconds.", empty, tStatus, tBody
         else
            brRunCall pRequest["calls"][tIndex], pShape, "calls" & return & tIndex & return, tStatus, tBody, tDropped
            if sSignChanged is true then put true into tStopped
         end if
      end if
      if tIndex > 1 then put "," after tAll
      put tBody after tAll
      brAuditNote tStatus, the milliseconds - tStarted
   end repeat
   put "{" & quote & "v" & quote & ":" & kProtocol & "," & quote & "ok" & quote & ":true," & quote & "results" & quote & ":[" & tAll & "]}" into rBody
   put 200 into rStatus
end brBatch

----------------------------------------------------------------------
-- Webhooks (remoteServeHook)

private command brHookWrong pWhy, @rStatus, @rBody
   brAnswerError 500, "internal", "The server could not complete the call.", brLog("remoteServeHook", pWhy), rStatus, rBody
end brHookWrong

private command brHook pHandler, pSecret, pScheme, pOptions, @rStatus, @rBody, @rHeaders, @rType
   local tHow, tWhy, tKind, tWait, tMax, tLength, tRaw, tEvent, tId, tTime, tName, tText, tKey, tHeader
   local tHandled, tValue, tError, tPart, tCount

   -- what the page said: where that is wrong the service is told to
   -- come again, and the log says what to put right
   if sAppStack is empty then
      brHookWrong "remoteServeHook before remoteApp", rStatus, rBody
      exit brHook
   end if
   if brAppIsServed() then
      brHookWrong "refused: the application script" && sAppFile && "is under the document root, where the web server would hand it out; move it, or set allowAppInDocumentRoot", rStatus, rBody
      exit brHook
   end if
   if pHandler is an array or not brIsHandlerName(pHandler) then
      brHookWrong "the first parameter is the name of a handler", rStatus, rBody
      exit brHook
   end if
   put brAppHandlerKind(pHandler) into tKind
   if tKind is empty then
      brHookWrong "the application script has no handler" && pHandler, rStatus, rBody
      exit brHook
   end if
   put "hook" && pHandler into sCall
   if pSecret is an array or pSecret is empty then
      brHookWrong "the second parameter is the name of a secret", rStatus, rBody
      exit brHook
   end if
   replace return with comma in pSecret
   put 0 into tCount
   repeat for each item tPart in pSecret
      put word 1 to -1 of tPart into tPart
      if tPart is empty then next repeat
      if not remoteHasSecret(tPart) then
         brHookWrong "there is no secret named" && tPart && "(remote_kit.py secret writes one)", rStatus, rBody
         exit brHook
      end if
      add 1 to tCount
   end repeat
   if tCount is 0 then
      brHookWrong "the second parameter is the name of a secret", rStatus, rBody
      exit brHook
   end if
   put brHookHow(pScheme, pOptions, tHow) into tWhy
   if tWhy is not empty then
      brHookWrong tWhy, rStatus, rBody
      exit brHook
   end if

   if the toUpper of $_SERVER["REQUEST_METHOD"] is not "POST" then
      put "Allow: POST" into rHeaders
      brAnswerError 405, "method", "A webhook is sent with POST.", empty, rStatus, rBody
      exit brHook
   end if
   put brOverLimit("all", brOption("rateLimit", "600/60")) into tWait
   if tWait > 0 then
      put "Retry-After:" && tWait into line (the number of lines of rHeaders + 1) of rHeaders
      brAnswerError 429, "too_many", "Too many calls; try again in" && tWait && "seconds.", empty, rStatus, rBody
      exit brHook
   end if
   put sOptions["maxRequestBytes"] into tMax
   if tMax is not an integer or tMax < 1 then put kDefaultRequestBytes into tMax
   put $_SERVER["CONTENT_LENGTH"] into tLength
   if tLength is not an integer or tLength < 0 then
      brAnswerError 411, "length", "The request has no length.", empty, rStatus, rBody
      exit brHook
   end if
   if tLength > tMax then
      brAnswerError 413, "too_large", "The request is too large.", empty, rStatus, rBody
      exit brHook
   end if
   put $_POST_RAW into tRaw
   put true into sBodyRead
   if the number of bytes in tRaw > tMax then
      brAnswerError 413, "too_large", "The request is too large.", empty, rStatus, rBody
      exit brHook
   end if

   -- is it the service's? Nothing of the request is looked at before
   put brHookProblem(tHow, pSecret, tRaw, tId, tTime) into tWhy
   if tWhy begins with "!" then
      brHookWrong char 2 to -1 of tWhy, rStatus, rBody
      exit brHook
   end if
   if tWhy is not empty then
      -- (why goes to the log, for whoever sets the service up; who
      -- sent it is told no more than that it was refused)
      get brLog(sCall, "refused:" && tWhy)
      brAnswerError 401, "bad_signature", "The request is not signed as this server expects.", empty, rStatus, rBody
      exit brHook
   end if

   -- the event, as the handler is given it
   put tRaw into tEvent["body"]
   put brUTF8Text(tRaw) into tText
   if tText is not empty then
      put tText into tEvent["text"]
      if the toLower of $_SERVER["CONTENT_TYPE"] contains "json" and not brTooDeep(tRaw) then
         try
            put jsonDecode(tText) into tEvent["json"]
         catch tError
            delete variable tEvent["json"]
         end try
      else if the toLower of $_SERVER["CONTENT_TYPE"] begins with "application/x-www-form-urlencoded" then
         put brHookForm(tRaw) into tEvent["form"]
      end if
   end if
   repeat for each key tKey in $_SERVER
      if not (tKey begins with "HTTP_") then next repeat
      put the toLower of char 6 to -1 of tKey into tHeader
      replace "_" with "-" in tHeader
      put $_SERVER[tKey] into tEvent["headers"][tHeader]
   end repeat
   put $_SERVER["CONTENT_TYPE"] into tEvent["headers"]["content-type"]
   -- (the secret itself is not handed on)
   if tHow["token"] is true then delete variable tEvent["headers"][the toLower of tHow["header"]]
   put tHow["scheme"] into tEvent["scheme"]
   if tHow["idField"] is not empty then
      -- (the id's place in the body, which was signed)
      put tEvent["json"] into tValue
      repeat for each item tPart in replaceText(tHow["idField"], "\.", comma)
         if tValue is not an array then exit repeat
         put tValue[tPart] into tValue
      end repeat
      if tValue is not an array and tValue is not empty then put brHookId(tValue) into tId
   end if
   if tId is not empty then put tId into tEvent["id"]
   if tTime is not empty then put tTime into tEvent["timestamp"]

   -- a delivery with an id is handled once
   if tId is not empty then
      get binaryDecode("H*", messageDigest(textEncode("hook" & return & the toLower of pHandler & return & tId, "UTF-8"), "sha-256"), tName)
      if not brOnceClaim("hook", tName, "hook", "hook json", sCall, true, rStatus, rBody, rHeaders) then
         if sOnceWas is "hook text" then put "text" into rType
         exit brHook
      end if
   end if

   put true into sInHook
   try
      if tKind is "function" then
         dispatch function pHandler to stack sAppStack with tEvent
         put it into tHandled
         put the result into tValue
      else
         -- (a command answers the plain "handled" whatever it leaves in
         -- the result: with no "return" of its own, that is what the
         -- last handler it called returned, and none of the service's
         -- business)
         dispatch command pHandler to stack sAppStack with tEvent
         put it into tHandled
         put empty into tValue
      end if
   catch tError
      put false into sInHook
      if tError begins with kFailMark & tab then
         set the itemDelimiter to tab
         brAnswerError 422, item 2 of tError, item 3 to -1 of tError, empty, rStatus, rBody
      else
         brAnswerError 500, "internal", "The server could not complete the call.", brLog(sCall, tError), rStatus, rBody
      end if
      exit brHook
   end try
   put false into sInHook
   if tHandled is not "handled" then
      brHookWrong "the application script has no handler" && pHandler, rStatus, rBody
      exit brHook
   end if

   -- what the handler returned is the answer
   if tValue is an array then
      try
         put brJSON(tValue, sResultShape) into rBody
      catch tError
         brAnswerError 500, "internal", "The server could not complete the call.", brLog(sCall, "the result could not be written as JSON:" && tError), rStatus, rBody
         exit brHook
      end try
   else if tValue is empty then
      put "{" & quote & "v" & quote & ":" & kProtocol & "," & quote & "ok" & quote & ":true}" into rBody
   else
      put tValue into rBody
      put "text" into rType
   end if
   put 200 into rStatus
end brHook

-- How a service signs, from the scheme's name and the page's options,
-- in rHow. Returns what is wrong with them, or empty.
private function brHookHow pScheme, pOptions, @rHow
   local tKey, tAllowed, tText
   put empty into rHow
   if pScheme is an array then return "the third parameter is a scheme's name: stripe, github, standard, hmac or token"
   put the toLower of word 1 to -1 of pScheme into pScheme
   if pOptions is not empty and pOptions is not an array then return "the fourth parameter is an array of options"
   switch pScheme
      case "stripe"
         put "Stripe-Signature" into rHow["header"]
         put "stripe" into rHow["list"]
         put "hex" into rHow["encoding"]
         put "{timestamp}.{body}" into rHow["signed"]
         put "id" into rHow["idField"]
         put "tolerance" into tAllowed
         break
      case "github"
         put "X-Hub-Signature-256" into rHow["header"]
         put "sha256=" into rHow["prefix"]
         put "hex" into rHow["encoding"]
         put "{body}" into rHow["signed"]
         put "X-GitHub-Delivery" into rHow["idHeader"]
         break
      case "standard"
         put "webhook-signature" into rHow["header"]
         put "standard" into rHow["list"]
         put "base64" into rHow["encoding"]
         put "{id}.{timestamp}.{body}" into rHow["signed"]
         put "webhook-id" into rHow["idHeader"]
         put "webhook-timestamp" into rHow["timestampHeader"]
         put "base64" into rHow["secretEncoding"]
         put "tolerance" into tAllowed
         break
      case "hmac"
         put "hex" into rHow["encoding"]
         put "{body}" into rHow["signed"]
         put "header,encoding,prefix,signed,timestampHeader,idHeader,idField,tolerance,secretEncoding,url" into tAllowed
         break
      case "token"
         put true into rHow["token"]
         put "header,idHeader,idField" into tAllowed
         break
      default
         return "the third parameter is a scheme's name: stripe, github, standard, hmac or token"
   end switch
   put pScheme into rHow["scheme"]
   put kHookTolerance into rHow["tolerance"]
   if rHow["secretEncoding"] is empty then put "text" into rHow["secretEncoding"]
   repeat for each key tKey in pOptions
      if tKey is not among the items of tAllowed then return "the scheme" && pScheme && "has no option" && tKey
      if pOptions[tKey] is an array then return "the option" && tKey && "is a text"
      put pOptions[tKey] into rHow[tKey]
   end repeat
   repeat for each item tKey in "header,timestampHeader,idHeader"
      if rHow[tKey] is not empty and not matchText(rHow[tKey], "^[A-Za-z][A-Za-z0-9-]{0,63}\z") then
         return "the option" && tKey && "is the name of a header"
      end if
   end repeat
   if rHow["header"] is empty then return "the scheme" && pScheme && "needs the option header: the header the signature comes in"
   if rHow["idField"] is not empty and not matchText(rHow["idField"], "^[A-Za-z0-9_-]{1,64}(\.[A-Za-z0-9_-]{1,64}){0,7}\z") then
      return "the option idField is a field's name, or the names on the way to it with dots between"
   end if
   if rHow["token"] is true then return empty
   if rHow["encoding"] is not among the items of "hex,base64" then return "the option encoding is hex or base64"
   if rHow["secretEncoding"] is not among the items of "text,base64,hex" then return "the option secretEncoding is text, base64 or hex"
   if rHow["tolerance"] is not an integer or rHow["tolerance"] < 1 or rHow["tolerance"] > 86400 then
      return "the option tolerance is seconds, from 1 to 86400"
   end if
   -- what was signed: the body once, and nothing the request cannot give
   put rHow["signed"] into tText
   replace "{body}" with empty in tText
   if the number of chars of rHow["signed"] - the number of chars of tText is not 6 then return "the option signed has {body} in it once"
   if tText contains "{timestamp}" and rHow["timestampHeader"] is empty and rHow["list"] is not "stripe" then
      return "the option signed has {timestamp}: the option timestampHeader names the header it comes in"
   end if
   if not (tText contains "{timestamp}") and rHow["timestampHeader"] is not empty then
      return "the option timestampHeader is of use only where the option signed has {timestamp}: a time that was not signed says nothing"
   end if
   if tText contains "{id}" and rHow["idHeader"] is empty then return "the option signed has {id}: the option idHeader names the header it comes in"
   if tText contains "{url}" and rHow["url"] is empty then return "the option signed has {url}: the option url is this page's address as the service knows it"
   replace "{timestamp}" with empty in tText
   replace "{id}" with empty in tText
   replace "{url}" with empty in tText
   if tText contains "{" or tText contains "}" then return "the option signed knows {body}, {timestamp}, {id} and {url}"
   return empty
end brHookHow

private function brHookHeader pName
   replace "-" with "_" in pName
   return $_SERVER["HTTP_" & the toUpper of pName]
end brHookHeader

-- Empty when the request is signed as pHow says, with one of the
-- secrets pSecret names; else why not, for the log ("!" first when it
-- is the page or the secrets' file that is wrong, not the request).
-- rId is the delivery's id where a header brings it, rTime the time
-- that was signed.
private function brHookProblem pHow, pSecret, pRaw, @rId, @rTime
   local tGiven, tSigs, tLine, tAt, tBefore, tAfter, tSigned, tName, tSecret, tKey, tMac, tSig, tBytes, tOk, tCount, tAge
   put empty into rId
   put empty into rTime
   put brHookHeader(pHow["header"]) into tGiven
   if tGiven is empty then return "no" && pHow["header"] && "header came"
   if the number of chars of tGiven > 4096 then return "the" && pHow["header"] && "header is too long"

   if pHow["token"] is true then
      -- the secret itself, compared in a time that tells nothing of it
      put false into tOk
      repeat for each item tName in pSecret
         if word 1 to -1 of tName is empty then next repeat
         put remoteSecret(tName) into tSecret
         if brSameText(textEncode(tGiven, "UTF-8"), textEncode(tSecret, "UTF-8")) then put true into tOk
      end repeat
      if not tOk then return "the" && pHow["header"] && "header does not hold the secret"
      if pHow["idHeader"] is not empty then put brHookId(brHookHeader(pHow["idHeader"])) into rId
      return empty
   end if

   if pHow["idHeader"] is not empty then
      put brHookId(brHookHeader(pHow["idHeader"])) into rId
      if rId is empty and pHow["signed"] contains "{id}" then return "no" && pHow["idHeader"] && "header came, or none that is an id"
   end if
   if pHow["timestampHeader"] is not empty then put word 1 to -1 of brHookHeader(pHow["timestampHeader"]) into rTime

   -- the signatures the request offers
   switch pHow["list"]
      case "stripe"
         -- t=...,v1=...,v1=...: the time, and a signature for each
         -- secret the service holds; whatever else is there is not looked at
         replace comma with return in tGiven
         repeat for each line tLine in tGiven
            put word 1 to -1 of tLine into tLine
            put offset("=", tLine) into tAt
            if tAt < 2 then next repeat
            if char 1 to tAt - 1 of tLine is "t" then
               put char tAt + 1 to -1 of tLine into rTime
            else if char 1 to tAt - 1 of tLine is "v1" then
               put char tAt + 1 to -1 of tLine & return after tSigs
            end if
         end repeat
         break
      case "standard"
         -- v1,... v1,...: with a space between
         repeat for each word tLine in tGiven
            if tLine begins with "v1," then put char 4 to -1 of tLine & return after tSigs
         end repeat
         break
      default
         if pHow["prefix"] is not empty then
            if not (tGiven begins with pHow["prefix"]) then return "the" && pHow["header"] && "header does not begin with" && pHow["prefix"]
            delete char 1 to (the number of chars of pHow["prefix"]) of tGiven
         end if
         put word 1 to -1 of tGiven into tSigs
   end switch
   if tSigs is empty then return "the" && pHow["header"] && "header has no signature in it"
   if pHow["signed"] contains "{timestamp}" and not matchText(rTime, "^[0-9]{1,16}\z") then
      return "no time came with the signature"
   end if

   -- what was signed: the body as it came, with what stands around it
   put offset("{body}", pHow["signed"]) into tAt
   put brHookFill(char 1 to tAt - 1 of pHow["signed"], rTime, rId, pHow["url"]) into tBefore
   put brHookFill(char tAt + 6 to -1 of pHow["signed"], rTime, rId, pHow["url"]) into tAfter
   put textEncode(tBefore, "UTF-8") & pRaw & textEncode(tAfter, "UTF-8") into tSigned

   put false into tOk
   repeat for each item tName in pSecret
      if word 1 to -1 of tName is empty then next repeat
      put remoteSecret(tName) into tSecret
      switch pHow["secretEncoding"]
         case "base64"
            if tSecret begins with "whsec_" then delete char 1 to 6 of tSecret
            if not matchText(tSecret, "^[A-Za-z0-9+/]+={0,2}\z") or the number of chars of tSecret mod 4 is not 0 then
               return "!the secret" && tName && "is not base64, as this scheme's secrets are"
            end if
            put base64Decode(tSecret) into tKey
            break
         case "hex"
            if not matchText(tSecret, "^([0-9A-Fa-f]{2})+\z") then return "!the secret" && tName && "is not hex, as the option secretEncoding says"
            put binaryEncode("H*", tSecret) into tKey
            break
         default
            put textEncode(tSecret, "UTF-8") into tKey
      end switch
      put brHmac(tKey, tSigned) into tMac
      put 0 into tCount
      repeat for each line tSig in tSigs
         add 1 to tCount
         if tCount > kHookMostSignatures then exit repeat
         -- (compared as bytes: the case of a letter and a missing "="
         -- then count for nothing)
         if pHow["encoding"] is "hex" then
            if not matchText(tSig, "^[0-9A-Fa-f]{64}\z") then next repeat
            put binaryEncode("H*", tSig) into tBytes
         else
            replace "-" with "+" in tSig
            replace "_" with "/" in tSig
            if not matchText(tSig, "^[A-Za-z0-9+/]{43}=?\z") then next repeat
            if the last char of tSig is not "=" then put "=" after tSig
            put base64Decode(tSig) into tBytes
         end if
         if brSameText(tBytes, tMac) then put true into tOk
      end repeat
   end repeat
   if not tOk then return "the signature is not the one the secret makes (is the secret the one the service shows for this address?)"

   -- signed right: and when?
   if pHow["signed"] contains "{timestamp}" then
      -- (milliseconds, from the services that count in those)
      if the number of chars of rTime > 11 then put rTime div 1000 into rTime
      put abs(the seconds - rTime) into tAge
      if tAge > pHow["tolerance"] then
         return "the signature is right, and its time is" && tAge && "seconds from this server's, more than the" && pHow["tolerance"] && "allowed (a delivery sent again by someone else, or a clock that is wrong)"
      end if
   end if
   return empty
end brHookProblem

-- pText, a part of what the page says was signed, with the time, the
-- id and the address in the places it names. Each place is filled
-- once, and what was put in is not read again: an id that holds
-- "{url}" stays those five letters.
private function brHookFill pText, pTime, pId, pUrl
   local tOut, tAt, tLength
   repeat forever
      put offset("{", pText) into tAt
      if tAt is 0 then exit repeat
      put char 1 to tAt - 1 of pText after tOut
      delete char 1 to tAt - 1 of pText
      if pText begins with "{timestamp}" then
         put pTime after tOut
         put 11 into tLength
      else if pText begins with "{id}" then
         put pId after tOut
         put 4 into tLength
      else if pText begins with "{url}" then
         put pUrl after tOut
         put 5 into tLength
      else
         -- (no page gets here with one: brHookHow refused it)
         put "{" after tOut
         put 1 into tLength
      end if
      delete char 1 to tLength of pText
   end repeat
   return tOut & pText
end brHookFill

-- A delivery's id as a header or the body brought it: one line of no
-- great length, or nothing.
private function brHookId pValue
   put word 1 to -1 of pValue into pValue
   if the number of chars of pValue > 256 or matchText(pValue, "[\x00-\x1F\x7F]") then return empty
   return pValue
end brHookId

-- The fields of a web form's body, as text.
private function brHookForm pRaw
   local tFields, tPair, tAt, tName, tValue, tCount
   replace "&" with return in pRaw
   repeat for each line tPair in pRaw
      add 1 to tCount
      if tCount > 1000 then exit repeat
      if tPair is empty then next repeat
      put offset("=", tPair) into tAt
      if tAt is 0 then
         put tPair into tName
         put empty into tValue
      else
         put char 1 to tAt - 1 of tPair into tName
         put char tAt + 1 to -1 of tPair into tValue
      end if
      put textDecode(urlDecode(tName), "UTF-8") into tName
      if tName is empty then next repeat
      put textDecode(urlDecode(tValue), "UTF-8") into tFields[tName]
   end repeat
   return tFields
end brHookForm

-- HMAC with SHA-256 (RFC 2104): 32 bytes. Checked against RFC 4231's
-- vectors by tools/ci/remote_check.py.
private function brHmac pKey, pData
   return brHmacWith(pKey, pData, "sha-256")
end brHmac

-- HMAC with pDigest, "sha-256" or "sha-1" (whose blocks are both 64
-- bytes). SHA-1 is for two-step sign-in's codes alone, as every
-- authenticator app makes them (RFC 6238's vectors, in
-- tools/ci/remote_check.py).
private function brHmacWith pKey, pData, pDigest
   local tInner, tOuter, tIndex, tCode
   if the number of bytes in pKey > 64 then put messageDigest(pKey, pDigest) into pKey
   repeat while the number of bytes in pKey < 64
      put numToByte(0) after pKey
   end repeat
   repeat with tIndex = 1 to 64
      put byteToNum(byte tIndex of pKey) into tCode
      put numToByte(tCode bitXor 54) after tInner
      put numToByte(tCode bitXor 92) after tOuter
   end repeat
   return messageDigest(tOuter & messageDigest(tInner & pData, pDigest), pDigest)
end brHmacWith

----------------------------------------------------------------------
-- Calls that are run once for a key (remoteOnce)
--
-- A key's record is a file in the state folder's "once", named by the
-- SHA-256 of the signed-in user and the key, so that one user's key is
-- never another's and who reads the folder learns no key. While the
-- first call with a key runs, a folder of that name and ".run" is its
-- claim: making a folder is the one thing two requests cannot both do.
-- The answer is written beside the record and moved into its place,
-- and then the claim is taken away. A claim left with no record is a
-- call that never answered: the key runs nothing again until its time
-- is over.
--
-- The record: this library's mark, the second its time is over, a
-- digest of the call and its parameters, a digest of the user, the
-- status of the answer (0 when the answer was not kept), each a line,
-- and then the answer.

private function brOnceLifetime
   local tSeconds
   put sOptions["onceLifetime"] into tSeconds
   if tSeconds is not an integer then return kOnceLifetime
   return max(60, min(tSeconds, 2592000))
end brOnceLifetime

-- The folder of the records of calls ("once") or of a webhook's
-- deliveries ("hook"), or empty when there is none yet.
private function brOnceFolder pPart
   local tFolder
   put brStateFolder(empty) into tFolder
   if tFolder is empty or there is no folder (tFolder & "/" & pPart) then return empty
   return tFolder & "/" & pPart
end brOnceFolder

-- True when the handler is to run: no call with this key has been
-- here, and this request now holds the key. False when the call was
-- answered here instead, from what was kept or with what stands in
-- the way.
private function brOnceBegin pCall, pKey, pParams, pCount, @rStatus, @rBody, @rHeaders
   local tUser, tName, tUserHex
   put remoteUser() into tUser
   get binaryDecode("H*", messageDigest(textEncode(tUser & return & pKey, "UTF-8"), "sha-256"), tName)
   get binaryDecode("H*", messageDigest(textEncode(the toLower of tUser, "UTF-8"), "sha-256"), tUserHex)
   return brOnceClaim("once", tName, brOnceDigest(pCall, pParams, pCount), tUserHex, pCall, false, rStatus, rBody, rHeaders)
end brOnceBegin

-- Takes the key whose record is pName in the state folder's pPart
-- ("once", or "hook" for a webhook's deliveries) for this request, or
-- answers in its place. pDigest stands for what the key came with, and
-- pOwner is kept in the record (a digest of the user, for a call).
-- With pRetake, a claim that a request left when it died is taken
-- over once it is old, where a call's key would stay unfinished: who
-- sends a webhook sends it again, and it is then to be handled.
private function brOnceClaim pPart, pName, pDigest, pOwner, pCall, pRetake, @rStatus, @rBody, @rHeaders
   local tFolder, tFile, tClaim, tUmask, tWhy, tUntil, tAge, tLifetime, tTime, tBackOff
   put empty into sOnceWas
   put brStateFolder(pPart) into tFolder
   if tFolder is empty then
      -- (a call that must not run twice is not run where that cannot
      -- be kept)
      brAnswerError 500, "internal", "The server could not complete the call.", \
            brLog(pCall, "refused: a call with a key, and no state folder that can be written to keep it by (the statePath option)"), rStatus, rBody
      return false
   end if
   put tFolder & "/" & pName into tFile
   put tFile & ".run" into tClaim
   put brOnceLifetime() into tLifetime
   put the milliseconds + kOnceWaitSeconds * 1000 into tUntil
   put 50 into tBackOff
   repeat forever
      if there is a file tFile then
         if brOnceReplay(tFile, pDigest, pPart is "once", rStatus, rBody) then return false
         -- (a record whose time is over is taken for none: the key is
         -- new again, and the record is written over under the claim)
      end if
      put brPrivateMask() into tUmask
      create folder tClaim
      put the result into tWhy
      brRestoreMask tUmask
      if tWhy is empty and there is a folder tClaim then
         -- ours, unless an answer was kept between the look and the claim
         if there is a file tFile and not brOnceOver(tFile) then
            delete folder tClaim
            next repeat
         end if
         exit repeat
      end if
      -- another request has the key: it is being worked on, or the
      -- request that took it died under it
      put brOnceClaimTime(tFolder, pName & ".run") into tTime
      put 0 into tAge
      if tTime > 0 then put the seconds - tTime into tAge
      if tAge > tLifetime or (pRetake is true and tAge > kOnceRunSeconds) then
         -- a claim whose request is long gone is taken away, by one
         -- request at a time (brOnceTakeAway), and what that leaves
         -- is looked at anew
         if brOnceTakeAway(tFolder, pName & ".run", tTime) then
            next repeat
         end if
         if the milliseconds < tUntil then
            -- (another request is taking it away this moment, or
            -- has since this one looked: the sender is never told
            -- from the age read before that. The waits differ, so
            -- that two that met do not meet again, and each is up to
            -- twice the last, to 1.6 seconds: where a folder is made
            -- and listed slowly (a Windows server's disk, a network
            -- share), six that came at once and waited 30 to 70 ms
            -- each time met every time, and for 8 seconds none went
            -- on. Never past the time this request waits in all.)
            wait min(random(tBackOff), max(1, tUntil - the milliseconds)) milliseconds
            put min(tBackOff * 2, 1600) into tBackOff
            next repeat
         end if
         -- (the wait is over: what is there now is what is told)
         put brOnceClaimAge(tFolder, pName & ".run") into tAge
         if there is no folder tClaim then
            next repeat
         end if
      end if
      if tAge > kOnceRunSeconds then
         brAnswerError 409, "once_unfinished", "An earlier try at this call did not finish. Whether it was carried out is not known.", empty, rStatus, rBody
         return false
      end if
      if the milliseconds >= tUntil then
         if there is no folder tClaim and there is no file tFile then
            brAnswerError 500, "internal", "The server could not complete the call.", \
                  brLog(pCall, "refused: a call with a key, and the key could not be kept in" && tFolder & ":" && tWhy), rStatus, rBody
            return false
         end if
         put "Retry-After: 2" into line (the number of lines of rHeaders + 1) of rHeaders
         brAnswerError 409, "once_running", "This call is still being worked on. Ask again in a moment.", empty, rStatus, rBody
         return false
      end if
      wait 50 milliseconds
   end repeat
   put tFile into sOnceFile
   put pName into sOnceKey
   put kOnceMark & return & (the seconds + tLifetime) & return & pDigest & return & pOwner into sOnceHead
   -- now and then, clear away the records whose time is over
   if random(50) is 1 then
      brSweepOnce
   end if
   return true
end brOnceClaim

-- Answers a call from the record of its key. False when the record's
-- time is over, or it is no longer there.
private function brOnceReplay pFile, pDigest, pSayAgain, @rStatus, @rBody
   local tFile, tData, tStatus
   put pFile into tFile
   put brReadFile(tFile) into tData
   if tData is empty and there is no file tFile then return false
   if line 1 of tData is not kOnceMark or line 2 of tData is not an integer then
      -- (not a record this library wrote whole: nothing is run on it)
      brAnswerError 409, "once_unfinished", "An earlier try at this call did not finish. Whether it was carried out is not known.", \
            brLog(sCall, "a key's record cannot be read:" && tFile), rStatus, rBody
      return true
   end if
   if line 2 of tData <= the seconds then return false
   if line 3 of tData is not pDigest then
      brAnswerError 422, "once_mismatch", "This key came before, with another call. A new call takes a new key.", empty, rStatus, rBody
      return true
   end if
   put line 5 of tData into tStatus
   if tStatus is not an integer or tStatus < 100 then
      brAnswerError 409, "once_done", "This call was carried out before. Its answer was not kept.", empty, rStatus, rBody
      return true
   end if
   put textDecode(line 6 to -1 of tData, "UTF-8") into rBody
   put tStatus into rStatus
   put line 4 of tData into sOnceWas
   -- (said in the answer, for whoever wants to know it is not new)
   if pSayAgain is true and the last char of rBody is "}" then
      put "," & quote & "again" & quote & ":true}" into the last char of rBody
   end if
   return true
end brOnceReplay

-- True when the record in pFile is past its time, or is none.
private function brOnceOver pFile
   local tData, tError, tFile
   -- (a name made here, of a digest: see brOnceFolder)
   put pFile into tFile
   try
      open file tFile for binary read
      read from file tFile for 64
      put it into tData
      close file tFile
   catch tError
      return true
   end try
   if line 1 of tData is not kOnceMark or line 2 of tData is not an integer then return false
   return line 2 of tData <= the seconds
end brOnceOver

-- Keeps the answer of the call that ran under a key, and gives the key
-- back. An answer that could not be kept leaves the claim: the key then
-- runs nothing again, which is the promise. Nothing here can fail a
-- call.
private command brOnceFinish pStatus, pBody
   local tFile, tData, tTemp, tUmask, tWhy, tError, tBytes
   if sOnceFile is empty then exit brOnceFinish
   put sOnceFile into tFile
   put empty into sOnceFile
   try
      put textEncode(pBody, "UTF-8") into tBytes
      if sSignChanged is true or pStatus is not an integer or the number of bytes in tBytes > kOnceMostBytes then
         -- (an answer to a sign-in is of no use a second time: the
         -- session or the token it came with is not in it)
         put sOnceHead & return & 0 & return into tData
      else
         put sOnceHead & return & pStatus & return & tBytes into tData
      end if
      put tFile & ".tmp" into tTemp
      put brPrivateMask() into tUmask
      put tData into url ("binfile:" & tTemp)
      put the result into tWhy
      brRestoreMask tUmask
      if tWhy is empty then
         -- (a record past its time may be in the place; Windows does
         -- not move a file onto another)
         if there is a file tFile then delete file tFile
         rename file tTemp to tFile
         put the result into tWhy
      end if
      if tWhy is not empty or there is no file tFile then
         if there is a file tTemp then delete file tTemp
         get brLog(sCall, "the answer of a call with a key could not be kept (" & tWhy & "); the key runs nothing again until its time is over")
         exit brOnceFinish
      end if
      delete folder (tFile & ".run")
   catch tError
      get brLog(sCall, "the answer of a call with a key could not be kept:" && tError)
   end try
end brOnceFinish

-- Gives the key of the request back with nothing kept, as if it had
-- never been taken: for a webhook's delivery whose handler failed, which
-- is to be handled when it is sent again.
private command brOnceAbandon
   local tFile
   if sOnceFile is empty then exit brOnceAbandon
   put sOnceFile into tFile
   put empty into sOnceFile
   put empty into sOnceKey
   delete folder (tFile & ".run")
end brOnceAbandon

-- A digest of a call as its handler is given it: the name and every
-- parameter, a list's or a dictionary's parts in whatever order they
-- were written.
private function brOnceDigest pCall, pParams, pCount
   local tText, tIndex, tHex
   put the toLower of pCall & return & pCount into tText
   repeat with tIndex = 1 to pCount
      put return & brOnceCanon(pParams[tIndex]) after tText
   end repeat
   get binaryDecode("H*", messageDigest(textEncode(tText, "UTF-8"), "sha-256"), tHex)
   return tHex
end brOnceDigest

private function brOnceCanon pValue
   local tKey, tParts, tBytes, tHex
   if pValue is an array then
      -- (each part by its key and what it holds, the parts in the order
      -- of their digests: the same however the keys were listed)
      repeat for each key tKey in pValue
         put textEncode(tKey, "UTF-8") into tBytes
         get binaryDecode("H*", messageDigest((the number of bytes in tBytes) & ":" & tBytes & brOnceCanon(pValue[tKey]), "sha-256"), tHex)
         put tHex & return after tParts
      end repeat
      sort lines of tParts
      return "A" & the number of lines of tParts & ":" & tParts
   end if
   put textEncode(pValue, "UTF-8") into tBytes
   return "S" & (the number of bytes in tBytes) & ":" & tBytes
end brOnceCanon

-- The seconds since the claim pName was made in pFolder; 0 when it
-- cannot be told, or there is none.
private function brOnceClaimTime pFolder, pName
   local tLine
   repeat for each line tLine in folders(pFolder, "detailed")
      if item 1 of tLine is pName and item 5 of tLine is a number then
         return item 5 of tLine
      end if
   end repeat
   return 0
end brOnceClaimTime

private function brOnceClaimAge pFolder, pName
   local tTime
   put brOnceClaimTime(pFolder, pName) into tTime
   if tTime is 0 then return 0
   return the seconds - tTime
end brOnceClaimAge

-- Take away the claim pClaim in pFolder, made at pTime (the seconds),
-- whose request is long gone. One request at a time does. Each first
-- makes a mark of its own beside the claim, named by the claim's time
-- (<claim>.old-<time>-<sixteen random letters>), and then looks for
-- the marks of others: one that finds another's steps back and comes
-- again. Of two, the one that looked later has seen the other's mark,
-- so two never go on together. The one that goes on deletes the claim
-- only while it is still the claim made at pTime, so the claim a
-- request has made since is never taken away for the old one. No
-- request deletes a mark another made, but one made over a minute
-- ago, by a request that died in this very handler: such a mark counts
-- for nothing by then. Returns true when what the caller saw is gone:
-- the claim taken away, or no longer that claim.
private function brOnceTakeAway pFolder, pClaim, pTime
   local tStem, tMine, tHex, tUmask, tWhy, tLine, tName, tOthers, tLeft, tGone
   put pClaim & ".old-" & pTime & "-" into tStem
   get binaryDecode("H*", randomBytes(8), tHex)
   put tStem & tHex into tMine
   put brPrivateMask() into tUmask
   create folder (pFolder & "/" & tMine)
   put the result into tWhy
   brRestoreMask tUmask
   if tWhy is not empty or there is no folder (pFolder & "/" & tMine) then return false
   put false into tOthers
   repeat for each line tLine in folders(pFolder, "detailed")
      put item 1 of tLine into tName
      if tName is tMine or not (tName begins with tStem) then next repeat
      if item 5 of tLine is a number and the seconds - item 5 of tLine > kOnceOldSeconds then
         put tName & return after tLeft
         next repeat
      end if
      put true into tOthers
      exit repeat
   end repeat
   put false into tGone
   if not tOthers then
      -- (the second look: is it the claim that was seen, still?)
      if brOnceClaimTime(pFolder, pClaim) is pTime then
         delete folder (pFolder & "/" & pClaim)
      end if
      put (brOnceClaimTime(pFolder, pClaim) is not pTime) into tGone
      if tGone then
         -- (the marks of the requests that died at this claim go with it)
         repeat for each line tName in tLeft
            delete folder (pFolder & "/" & tName)
         end repeat
      end if
   end if
   delete folder (pFolder & "/" & tMine)
   return tGone
end brOnceTakeAway

-- Clears away the records whose time is over, each under its key's
-- claim, as a call would hold it; the claims that were left by calls
-- that never answered, once their time is over too; and what a
-- request that died left of a record it was writing. Nothing here can
-- fail a call.
private command brSweepOnce
   brSweepKept "once"
   brSweepKept "hook"
end brSweepOnce

private command brSweepKept pPart
   local tFolder, tLifetime, tLine, tName, tUmask, tWhy, tClaim, tError
   put brOnceFolder(pPart) into tFolder
   if tFolder is empty then exit brSweepKept
   put brOnceLifetime() into tLifetime
   try
      repeat for each line tLine in files(tFolder, "detailed")
         put item 1 of tLine into tName
         if item 5 of tLine is not a number or the seconds - item 5 of tLine <= tLifetime then next repeat
         if tName ends with ".tmp" then
            delete file (tFolder & "/" & tName)
            next repeat
         end if
         if not matchText(tName, "^[0-9a-f]{64}\z") then next repeat
         put tFolder & "/" & tName & ".run" into tClaim
         put brPrivateMask() into tUmask
         create folder tClaim
         put the result into tWhy
         brRestoreMask tUmask
         if tWhy is empty and there is a folder tClaim then
            if brOnceOver(tFolder & "/" & tName) then delete file (tFolder & "/" & tName)
            delete folder tClaim
         end if
      end repeat
      repeat for each line tLine in folders(tFolder, "detailed")
         put item 1 of tLine into tName
         if item 5 of tLine is not a number then next repeat
         if ".run.old-" is in tName then
            -- (the mark of a request that died while it took an old
            -- claim away: brOnceTakeAway)
            if the seconds - item 5 of tLine > kOnceOldSeconds then delete folder (tFolder & "/" & tName)
            next repeat
         end if
         if not (tName ends with ".run") then next repeat
         if the seconds - item 5 of tLine <= tLifetime then next repeat
         -- (as a request takes one away: a call may take the key anew
         -- at this very moment)
         get brOnceTakeAway(tFolder, tName, item 5 of tLine)
      end repeat
   catch tError
      get brLog("remoteOnce", "the records of calls with keys could not be cleared:" && tError)
   end try
end brSweepKept

-- Takes away the answers kept for pUser's calls: they hold what was
-- the user's. Nothing here can fail a call.
private command brForgetOnce pUser
   local tFolder, tName, tHex, tData, tFile, tError
   if pUser is empty or pUser is an array then exit brForgetOnce
   put brOnceFolder("once") into tFolder
   if tFolder is empty then exit brForgetOnce
   get binaryDecode("H*", messageDigest(textEncode(the toLower of pUser, "UTF-8"), "sha-256"), tHex)
   try
      repeat for each line tName in files(tFolder)
         if not matchText(tName, "^[0-9a-f]{64}\z") then next repeat
         put tFolder & "/" & tName into tFile
         open file tFile for binary read
         read from file tFile for 256
         put it into tData
         close file tFile
         if line 1 of tData is kOnceMark and line 4 of tData is tHex then delete file tFile
      end repeat
   catch tError
      get brLog("remoteOnce", "a user's kept answers could not be cleared:" && tError)
   end try
end brForgetOnce

-- "function" or "command" when the application stack's own script has a
-- handler pName that is not private, else empty. (The engine lists a
-- script's handlers a line each: F or M, P before it for a private one,
-- then the name.)
private function brAppHandlerKind pName
   local tLine, tKind
   repeat for each line tLine in the revAvailableHandlers of stack sAppStack
      if word 2 of tLine is not pName then next repeat
      if word 1 of tLine is "F" then put "function" into tKind
      -- (a function of a name wins over a command of it, as before)
      if word 1 of tLine is "M" and tKind is empty then put "command" into tKind
   end repeat
   return tKind
end brAppHandlerKind

-- remote.hello: what a client asks first. Starts the session and gives
-- its token, which signedIn calls need, and says who is signed in.
private command brHello @rStatus, @rBody
   put "remote.hello" into sCall
   if sWantsToken is true then
      -- a client that signs in for tokens gets no session
      put "{" & quote & "v" & quote & ":" & kProtocol & "," & quote & "ok" & quote & ":true," & quote & "result" & quote & ":{" & \
            quote & "protocol" & quote & ":" & kProtocol & "," & \
            quote & "user" & quote & ":" & brJSON(sTokenUser, "string") & "}}" into rBody
      put 200 into rStatus
      exit brHello
   end if
   brStartSession
   if $_SESSION[kSessionToken] is empty then
      put brNewToken() into $_SESSION[kSessionToken]
   end if
   put "{" & quote & "v" & quote & ":" & kProtocol & "," & quote & "ok" & quote & ":true," & quote & "result" & quote & ":{" & \
         quote & "protocol" & quote & ":" & kProtocol & "," & \
         quote & "user" & quote & ":" & brJSON($_SESSION[kSessionUser], "string") & "}}" into rBody
   put 200 into rStatus
end brHello

----------------------------------------------------------------------
-- Teams: an account of several users
--
-- A team is what a business, a class or a club is in an application:
-- several users, each with a role in it, and data that is the team's
-- own (remoteTeamStore) rather than one user's. A user may be in many
-- teams, with a role in each; "owner" is the role that may do
-- everything, and a team keeps one at least.
--
--    function newTeam pLabel
--       return remoteTeamMake(pLabel, remoteUser())
--    end newTeam
--
--    function teamNotes pTeam
--       if not remoteTeamAllows(pTeam) then remoteFail "forbidden", "You are not in that team."
--       return remoteStoreAll(remoteTeamStore("notes", pTeam))
--    end teamNotes
--
--    function invite pTeam, pRole
--       if not remoteTeamAllows(pTeam, "owner,admin") then remoteFail "forbidden", "Only its owners and admins invite."
--       return remoteTeamInvite(pTeam, pRole, 7)
--    end invite
--
--    function join pCode
--       put remoteTeamJoin(pCode) into tTeam
--       if tTeam is empty then remoteFail "bad_code", "That invitation is wrong, used or too old."
--       return tTeam
--    end join

-- Makes a team, with pOwner (as remoteSignIn named them) its owner,
-- and returns its id (a "t" and fifteen letters and digits). Or one
-- word: bad_label (a label is one line of 100 characters at most),
-- no_user, too_many_teams (pOwner is in kTeamsMost already).
function remoteTeamMake pLabel, pOwner
   local tId, tTeam, tWhy
   if not brTeamLabel(pLabel) then return "bad_label"
   if not brTeamMemberName(pOwner) then return "no_user"
   put "t" & char 1 to 15 of brNewToken() into tId
   brStoreLock kTeamsStore, empty, "remoteTeamMake"
   if the number of lines of brTeamsOf(pOwner) >= kTeamsMost then
      brStoreUnlock kTeamsStore, "remoteTeamMake"
      return "too_many_teams"
   end if
   put tId into tTeam["id"]
   put pLabel into tTeam["label"]
   put the seconds into tTeam["created"]
   put the seconds into tTeam["changed"]
   brTeamPutMember tTeam, pOwner, "owner"
   brStorePut kTeamsStore, tId, tTeam, "remoteTeamMake"
   brTeamsOfAdd pOwner, tId
   brStoreUnlock kTeamsStore, "remoteTeamMake"
   return tId
end remoteTeamMake

-- What is kept of a team: id, label, created and changed (seconds),
-- members (how many) and owners (how many). Empty for no such team.
function remoteTeamInfo pTeam
   local tTeam, tInfo, tKey
   put brTeamGet(pTeam) into tTeam
   if tTeam is not an array then return empty
   put tTeam["id"] into tInfo["id"]
   put tTeam["label"] into tInfo["label"]
   put tTeam["created"] into tInfo["created"]
   put tTeam["changed"] into tInfo["changed"]
   put the number of elements of tTeam["members"] into tInfo["members"]
   put 0 into tInfo["owners"]
   repeat for each key tKey in tTeam["members"]
      if tTeam["members"][tKey]["role"] is "owner" then add 1 to tInfo["owners"]
   end repeat
   return tInfo
end remoteTeamInfo

command remoteTeamRename pTeam, pLabel
   local tTeam
   if not brTeamLabel(pLabel) then return "bad_label"
   brStoreLock kTeamsStore, empty, "remoteTeamRename"
   put brTeamGet(pTeam) into tTeam
   if tTeam is not an array then
      brStoreUnlock kTeamsStore, "remoteTeamRename"
      return "no_team"
   end if
   put pLabel into tTeam["label"]
   put the seconds into tTeam["changed"]
   brStorePut kTeamsStore, tTeam["id"], tTeam, "remoteTeamRename"
   brStoreUnlock kTeamsStore, "remoteTeamRename"
   return empty
end remoteTeamRename

-- Adds pUser to the team with the role pRole, or gives a member that
-- role. The result is empty, or one word: no_team, no_user, bad_role
-- (a role is letters, digits, _ and -, 32 at most), too_many_teams,
-- last_owner (the team's one owner would be one no longer).
command remoteTeamAdd pTeam, pUser, pRole
   return brTeamSet(pTeam, pUser, pRole, false)
end remoteTeamAdd

-- Gives a member another role: as remoteTeamAdd, but not_member for
-- one who is not in the team.
command remoteTeamSetRole pTeam, pUser, pRole
   return brTeamSet(pTeam, pUser, pRole, true)
end remoteTeamSetRole

-- Takes pUser out of the team: empty, or no_team, not_member,
-- last_owner (a team keeps an owner: give another the role first, or
-- remove the team).
command remoteTeamRemove pTeam, pUser
   local tTeam, tKey
   brStoreLock kTeamsStore, empty, "remoteTeamRemove"
   put brTeamGet(pTeam) into tTeam
   if tTeam is not an array then
      brStoreUnlock kTeamsStore, "remoteTeamRemove"
      return "no_team"
   end if
   put brTeamMemberKey(tTeam, pUser) into tKey
   if tKey is empty then
      brStoreUnlock kTeamsStore, "remoteTeamRemove"
      return "not_member"
   end if
   if tTeam["members"][tKey]["role"] is "owner" and brTeamOwners(tTeam) is 1 then
      brStoreUnlock kTeamsStore, "remoteTeamRemove"
      return "last_owner"
   end if
   delete variable tTeam["members"][tKey]
   put the seconds into tTeam["changed"]
   brStorePut kTeamsStore, tTeam["id"], tTeam, "remoteTeamRemove"
   brTeamsOfDrop pUser, tTeam["id"]
   brStoreUnlock kTeamsStore, "remoteTeamRemove"
   return empty
end remoteTeamRemove

-- Removes a team: its members are in it no longer, its invitations end,
-- and every store and file that remoteTeamStore named for it goes.
command remoteTeamDelete pTeam
   local tTeam, tKey
   brStoreLock kTeamsStore, empty, "remoteTeamDelete"
   put brTeamGet(pTeam) into tTeam
   if tTeam is not an array then
      brStoreUnlock kTeamsStore, "remoteTeamDelete"
      return "no_team"
   end if
   repeat for each key tKey in tTeam["members"]
      brTeamsOfDrop tTeam["members"][tKey]["name"], tTeam["id"]
   end repeat
   repeat for each key tKey in tTeam["invites"]
      brStoreDelete kTeamInvitesStore, tKey, "remoteTeamDelete"
   end repeat
   brStoreDelete kTeamsStore, tTeam["id"], "remoteTeamDelete"
   brStoreUnlock kTeamsStore, "remoteTeamDelete"
   brTeamForgetStores tTeam["id"]
   return empty
end remoteTeamDelete

-- pUser's role in the team, or empty when they are not in it. A user
-- removed, and another who takes the name afterwards, are two users:
-- the second is in none of the first's teams.
function remoteTeamRole pTeam, pUser
   local tTeam, tKey
   put brTeamGet(pTeam) into tTeam
   if tTeam is not an array then return empty
   put brTeamMemberKey(tTeam, pUser) into tKey
   if tKey is empty then return empty
   return tTeam["members"][tKey]["role"]
end remoteTeamRole

-- True when whoever is signed in is in the team, with one of the roles
-- pRoles (with commas) when it is not empty. For a handler that takes
-- a team: refuse unless it is true.
function remoteTeamAllows pTeam, pRoles
   local tUser, tRole
   put remoteUser() into tUser
   if tUser is empty then return false
   put remoteTeamRole(pTeam, tUser) into tRole
   if tRole is empty then return false
   if pRoles is empty then return true
   return tRole is among the items of pRoles
end remoteTeamAllows

-- The members of a team, by name: an array by number of arrays of
-- name, role and since (seconds). Empty for no such team.
function remoteTeamMembers pTeam
   local tTeam, tKey, tOrder, tLine, tRows, tCount
   put brTeamGet(pTeam) into tTeam
   if tTeam is not an array then return empty
   repeat for each key tKey in tTeam["members"]
      if brTeamMemberKey(tTeam, tTeam["members"][tKey]["name"]) is not tKey then next repeat
      put tKey & return after tOrder
   end repeat
   sort lines of tOrder
   put 0 into tCount
   repeat for each line tLine in tOrder
      add 1 to tCount
      put tTeam["members"][tLine]["name"] into tRows[tCount]["name"]
      put tTeam["members"][tLine]["role"] into tRows[tCount]["role"]
      put tTeam["members"][tLine]["since"] into tRows[tCount]["since"]
   end repeat
   return tRows
end remoteTeamMembers

-- The teams pUser is in, by label: an array by number of arrays of id,
-- label and role.
function remoteUserTeams pUser
   local tId, tTeam, tKey, tOrder, tLine, tRows, tCount
   if not brTeamMemberName(pUser) then return empty
   repeat for each line tId in brTeamsOf(pUser)
      put brTeamGet(tId) into tTeam
      if tTeam is not an array then next repeat
      put brTeamMemberKey(tTeam, pUser) into tKey
      if tKey is empty then next repeat
      put tTeam["label"] & tab & tId & return after tOrder
   end repeat
   set the itemDelimiter to tab
   sort lines of tOrder by item 1 of each
   put 0 into tCount
   repeat for each line tLine in tOrder
      put item -1 of tLine into tId
      put brTeamGet(tId) into tTeam
      add 1 to tCount
      put tId into tRows[tCount]["id"]
      put tTeam["label"] into tRows[tCount]["label"]
      put tTeam["members"][brTeamMemberKey(tTeam, pUser)]["role"] into tRows[tCount]["role"]
   end repeat
   return tRows
end remoteUserTeams

-- The name of a store that is the team's own: pStore for that team and
-- no other, removed with it (remoteTeamDelete). An error for a team
-- there is none of. Check remoteTeamAllows before a caller reaches it.
function remoteTeamStore pStore, pTeam
   local tTeam
   brStoreCheckName pStore, "remoteTeamStore"
   put brTeamGet(pTeam) into tTeam
   if tTeam is not an array then throw "remoteTeamStore: there is no such team"
   brTeamStoreNote pStore
   return brTeamOwnStore(pStore, tTeam["id"])
end remoteTeamStore

-- An invitation into the team with the role pRole, for pDays days (1 to
-- 90; empty: 7): a code of twenty letters and digits that a user
-- signed in gives to remoteTeamJoin, once. Only its hash is kept. Or
-- one word: no_team, bad_role, bad_days, too_many_invites.
function remoteTeamInvite pTeam, pRole, pDays
   local tTeam, tCode, tHash, tInvite
   if not brTeamRole(pRole) then return "bad_role"
   if pDays is empty then put 7 into pDays
   if not matchText(pDays, "^[0-9]{1,2}\z") or pDays < 1 or pDays > 90 then return "bad_days"
   put brNewCode() & brNewCode() into tCode
   put brTeamInviteHash(tCode) into tHash
   brStoreLock kTeamsStore, empty, "remoteTeamInvite"
   put brTeamGet(pTeam) into tTeam
   if tTeam is not an array then
      brStoreUnlock kTeamsStore, "remoteTeamInvite"
      return "no_team"
   end if
   brTeamInvitesLive tTeam
   if the number of elements of tTeam["invites"] >= kTeamInvitesMost then
      brStoreUnlock kTeamsStore, "remoteTeamInvite"
      return "too_many_invites"
   end if
   put pRole into tTeam["invites"][tHash]["role"]
   put the seconds + pDays * 86400 into tTeam["invites"][tHash]["until"]
   put the seconds into tTeam["invites"][tHash]["created"]
   -- (and its place among the team's invitations, for the order of
   -- those made in one second)
   add 1 to tTeam["invitesMade"]
   put tTeam["invitesMade"] into tTeam["invites"][tHash]["made"]
   put remoteUser() into tTeam["invites"][tHash]["by"]
   put tTeam["id"] into tInvite["team"]
   brStorePut kTeamInvitesStore, tHash, tInvite, "remoteTeamInvite"
   brStorePut kTeamsStore, tTeam["id"], tTeam, "remoteTeamInvite"
   brStoreUnlock kTeamsStore, "remoteTeamInvite"
   return char 1 to 5 of tCode & "-" & char 6 to 10 of tCode & "-" & char 11 to 15 of tCode & "-" & char 16 to 20 of tCode
end remoteTeamInvite

-- Puts whoever is signed in into the team an invitation is of, with
-- its role, and ends the invitation; returns the team's id. A member
-- already keeps the role they have. Empty for a code that is wrong,
-- used or too old, for nobody signed in, and for a user in kTeamsMost
-- teams already.
function remoteTeamJoin pCode
   local tUser, tHash, tFound, tInvite, tTeam, tRole
   put remoteUser() into tUser
   if tUser is empty or not brTeamMemberName(tUser) then return empty
   put brCodeText(pCode) into pCode
   if not matchText(pCode, "^[A-Z0-9]{20}\z") then return empty
   put brTeamInviteHash(pCode) into tHash
   brStoreLock kTeamsStore, empty, "remoteTeamJoin"
   put brStoreGet(kTeamInvitesStore, tHash, tFound, "remoteTeamJoin") into tInvite
   if not tFound or tInvite is not an array then
      brStoreUnlock kTeamsStore, "remoteTeamJoin"
      return empty
   end if
   put brTeamGet(tInvite["team"]) into tTeam
   if tTeam is not an array or tTeam["invites"][tHash] is not an array \
         or tTeam["invites"][tHash]["until"] is not an integer or tTeam["invites"][tHash]["until"] <= the seconds then
      if tTeam is an array then
         delete variable tTeam["invites"][tHash]
         brStorePut kTeamsStore, tTeam["id"], tTeam, "remoteTeamJoin"
      end if
      brStoreDelete kTeamInvitesStore, tHash, "remoteTeamJoin"
      brStoreUnlock kTeamsStore, "remoteTeamJoin"
      return empty
   end if
   if brTeamMemberKey(tTeam, tUser) is empty then
      if the number of lines of brTeamsOf(tUser) >= kTeamsMost then
         brStoreUnlock kTeamsStore, "remoteTeamJoin"
         return empty
      end if
      brTeamPutMember tTeam, tUser, tTeam["invites"][tHash]["role"]
      brTeamsOfAdd tUser, tTeam["id"]
   end if
   delete variable tTeam["invites"][tHash]
   put the seconds into tTeam["changed"]
   brStorePut kTeamsStore, tTeam["id"], tTeam, "remoteTeamJoin"
   brStoreDelete kTeamInvitesStore, tHash, "remoteTeamJoin"
   brStoreUnlock kTeamsStore, "remoteTeamJoin"
   return tTeam["id"]
end remoteTeamJoin

-- The invitations of a team waiting, the newest first: an array by
-- number of arrays of id (what remoteTeamInviteEnd takes), role,
-- created, until and by (who made it). Never a code.
function remoteTeamInvites pTeam
   local tTeam, tHash, tOrder, tLine, tRows, tCount
   put brTeamGet(pTeam) into tTeam
   if tTeam is not an array then return empty
   brTeamInvitesLive tTeam
   repeat for each key tHash in tTeam["invites"]
      put tTeam["invites"][tHash]["created"] & tab & (tTeam["invites"][tHash]["made"] + 0) & tab & tHash & return after tOrder
   end repeat
   set the itemDelimiter to tab
   -- newest first, and of those made in one second the last made (a
   -- sort keeps the order of lines it finds equal; the keys of an array
   -- come in no order)
   sort lines of tOrder descending numeric by item 2 of each
   sort lines of tOrder descending numeric by item 1 of each
   put 0 into tCount
   repeat for each line tLine in tOrder
      put item 3 of tLine into tHash
      add 1 to tCount
      put "i" & char 1 to 15 of tHash into tRows[tCount]["id"]
      put tTeam["invites"][tHash]["role"] into tRows[tCount]["role"]
      put tTeam["invites"][tHash]["created"] into tRows[tCount]["created"]
      put tTeam["invites"][tHash]["until"] into tRows[tCount]["until"]
      put tTeam["invites"][tHash]["by"] into tRows[tCount]["by"]
   end repeat
   return tRows
end remoteTeamInvites

-- Ends an invitation that has not been taken: empty, or no_team,
-- no_invite.
command remoteTeamInviteEnd pTeam, pId
   local tTeam, tHash, tFound
   if pId is an array or not matchText(pId, "^i[0-9a-f]{15}\z") then return "no_invite"
   brStoreLock kTeamsStore, empty, "remoteTeamInviteEnd"
   put brTeamGet(pTeam) into tTeam
   if tTeam is not an array then
      brStoreUnlock kTeamsStore, "remoteTeamInviteEnd"
      return "no_team"
   end if
   repeat for each key tHash in tTeam["invites"]
      if "i" & char 1 to 15 of tHash is pId then
         put tHash into tFound
         exit repeat
      end if
   end repeat
   if tFound is empty then
      brStoreUnlock kTeamsStore, "remoteTeamInviteEnd"
      return "no_invite"
   end if
   delete variable tTeam["invites"][tFound]
   brStorePut kTeamsStore, tTeam["id"], tTeam, "remoteTeamInviteEnd"
   brStoreDelete kTeamInvitesStore, tFound, "remoteTeamInviteEnd"
   brStoreUnlock kTeamsStore, "remoteTeamInviteEnd"
   return empty
end remoteTeamInviteEnd

private function brTeamLabel pLabel
   if pLabel is an array or word 1 to -1 of pLabel is empty or the number of chars of pLabel > 100 then return false
   return not matchText(pLabel, "[\x00-\x1f\x7f]")
end brTeamLabel

private function brTeamRole pRole
   if pRole is an array then return false
   return matchText(pRole, "^[A-Za-z0-9_-]{1,32}\z")
end brTeamRole

-- Whether pUser can be a member: a name the store can key.
private function brTeamMemberName pUser
   if pUser is empty or pUser is an array or the number of chars of pUser > 300 then return false
   return not matchText(pUser, "[\x00-\x1f]")
end brTeamMemberName

private function brTeamGet pTeam
   local tTeam, tFound
   if pTeam is an array or not matchText(pTeam, "^t[0-9a-f]{15}\z") then return empty
   put brStoreGet(kTeamsStore, pTeam, tFound, "a team") into tTeam
   if not tFound or tTeam is not an array or tTeam["id"] is not pTeam then return empty
   return tTeam
end brTeamGet

-- The key of pUser among the team's members, or empty when they are
-- not one: the name, and the id of their record when it had one when
-- they joined (a user removed and a new one of the name are two).
private function brTeamMemberKey @rTeam, pUser
   local tKey, tId
   if not brTeamMemberName(pUser) then return empty
   put the toLower of pUser into tKey
   if rTeam["members"][tKey] is not an array then return empty
   put rTeam["members"][tKey]["userId"] into tId
   if tId is not empty and tId is not brUserId(pUser) then return empty
   return tKey
end brTeamMemberKey

private command brTeamPutMember @rTeam, pUser, pRole
   local tKey
   put the toLower of pUser into tKey
   put pUser into rTeam["members"][tKey]["name"]
   put pRole into rTeam["members"][tKey]["role"]
   put brUserId(pUser) into rTeam["members"][tKey]["userId"]
   put the seconds into rTeam["members"][tKey]["since"]
end brTeamPutMember

private function brTeamOwners @rTeam
   local tKey, tCount
   put 0 into tCount
   repeat for each key tKey in rTeam["members"]
      if rTeam["members"][tKey]["role"] is "owner" then add 1 to tCount
   end repeat
   return tCount
end brTeamOwners

-- remoteTeamAdd and remoteTeamSetRole (pMemberOnly true).
private function brTeamSet pTeam, pUser, pRole, pMemberOnly
   local tTeam, tKey
   if not brTeamRole(pRole) then return "bad_role"
   if not brTeamMemberName(pUser) then return "no_user"
   brStoreLock kTeamsStore, empty, "remoteTeamAdd"
   put brTeamGet(pTeam) into tTeam
   if tTeam is not an array then
      brStoreUnlock kTeamsStore, "remoteTeamAdd"
      return "no_team"
   end if
   put brTeamMemberKey(tTeam, pUser) into tKey
   if tKey is empty then
      if pMemberOnly then
         brStoreUnlock kTeamsStore, "remoteTeamAdd"
         return "not_member"
      end if
      if the number of lines of brTeamsOf(pUser) >= kTeamsMost then
         brStoreUnlock kTeamsStore, "remoteTeamAdd"
         return "too_many_teams"
      end if
      brTeamPutMember tTeam, pUser, pRole
      brTeamsOfAdd pUser, tTeam["id"]
   else
      if tTeam["members"][tKey]["role"] is "owner" and pRole is not "owner" and brTeamOwners(tTeam) is 1 then
         brStoreUnlock kTeamsStore, "remoteTeamAdd"
         return "last_owner"
      end if
      put pRole into tTeam["members"][tKey]["role"]
   end if
   put the seconds into tTeam["changed"]
   brStorePut kTeamsStore, tTeam["id"], tTeam, "remoteTeamAdd"
   brStoreUnlock kTeamsStore, "remoteTeamAdd"
   return empty
end brTeamSet

-- The teams pUser was put in, a line each (some may be gone since).
private function brTeamsOf pUser
   local tFound, tList
   if not brTeamMemberName(pUser) then return empty
   put brStoreGet(kTeamsOfStore, pUser, tFound, "a user's teams") into tList
   if not tFound or tList is an array then return empty
   return tList
end brTeamsOf

private command brTeamsOfAdd pUser, pTeam
   local tList
   put brTeamsOf(pUser) into tList
   if pTeam is among the lines of tList then exit brTeamsOfAdd
   if tList is not empty then put return after tList
   put pTeam after tList
   brStorePut kTeamsOfStore, pUser, tList, "a user's teams"
end brTeamsOfAdd

private command brTeamsOfDrop pUser, pTeam
   local tList, tLine, tLeft
   put brTeamsOf(pUser) into tList
   repeat for each line tLine in tList
      if tLine is not pTeam and tLine is not empty then put tLine & return after tLeft
   end repeat
   delete the last char of tLeft
   if tLeft is empty then
      brStoreDelete kTeamsOfStore, pUser, "a user's teams"
   else
      brStorePut kTeamsOfStore, pUser, tLeft, "a user's teams"
   end if
end brTeamsOfDrop

-- Takes a removed user out of every team they were in (remoteUserRemove).
-- A team whose one owner they were keeps its other members, and has
-- no owner until one is given the role.
private command brTeamsForget pUser
   local tId, tTeam, tKey
   if not brTeamMemberName(pUser) then exit brTeamsForget
   brStoreLock kTeamsStore, empty, "remoteUserRemove"
   repeat for each line tId in brTeamsOf(pUser)
      put brTeamGet(tId) into tTeam
      if tTeam is not an array then next repeat
      put the toLower of pUser into tKey
      if tTeam["members"][tKey] is not an array then next repeat
      delete variable tTeam["members"][tKey]
      put the seconds into tTeam["changed"]
      brStorePut kTeamsStore, tTeam["id"], tTeam, "remoteUserRemove"
   end repeat
   brStoreDelete kTeamsOfStore, pUser, "remoteUserRemove"
   brStoreUnlock kTeamsStore, "remoteUserRemove"
end brTeamsForget

-- Drops a team's invitations that have run out.
private command brTeamInvitesLive @rTeam
   local tHash
   repeat for each key tHash in rTeam["invites"]
      if rTeam["invites"][tHash]["until"] is not an integer or rTeam["invites"][tHash]["until"] <= the seconds then
         delete variable rTeam["invites"][tHash]
      end if
   end repeat
end brTeamInvitesLive

private function brTeamInviteHash pCode
   local tHex
   get binaryDecode("H*", messageDigest(textEncode("team invite" & return & pCode, "UTF-8"), "sha-256"), tHex)
   return tHex
end brTeamInviteHash

private function brTeamOwnStore pStore, pTeam
   return pStore & return & "team" & return & pTeam
end brTeamOwnStore

-- Notes pStore as a name a team's stores have, so that a team that is
-- removed takes all of its own with it.
private command brTeamStoreNote pStore
   local tHex, tFile, tError
   get binaryDecode("H*", sha1Digest(textEncode(the toLower of pStore, "UTF-8")), tHex)
   if sOwnedSeen["team" & tHex] is true then exit brTeamStoreNote
   put true into sOwnedSeen["team" & tHex]
   try
      put brStoreFile(kTeamStoresStore, tHex, true, "remoteTeamStore") into tFile
      if there is no file tFile then
         brStorePut kTeamStoresStore, tHex, pStore, "remoteTeamStore"
      end if
   catch tError
      get brLog("remoteTeamStore", "a team's own store could not be noted as one:" && tError)
   end try
end brTeamStoreNote

private command brTeamForgetStores pTeam
   local tKey, tBase, tFound, tStore
   repeat for each line tKey in brStoreKeys(kTeamStoresStore, "remoteTeamDelete")
      put brStoreGet(kTeamStoresStore, tKey, tFound, "remoteTeamDelete") into tBase
      if not tFound or tBase is empty or tBase is an array then next repeat
      put brTeamOwnStore(tBase, pTeam) into tStore
      brStoreDrop tStore, "remoteTeamDelete"
      brStoreDrop brFileStore(tStore), "remoteTeamDelete"
   end repeat
end brTeamForgetStores

----------------------------------------------------------------------
-- Signing in with another account: Microsoft, Google, GitHub, Apple
--
-- A page of its own serves it (it writes redirects, not JSON):
--
--    <?lc
--    start using stack "../private/jsoncodec.livecodescript"
--    start using stack "../private/beyond-remote-server.livecodescript"
--    remoteApp "../private/my-app.livecodescript"
--    remoteSetOption "signInAddress", "https://example.org/signin.lc"
--    remoteSetOption "signInReturn", "/app/"
--    remoteSignInProvider "google", "1234.apps.googleusercontent.com", remoteSecret("google")
--    remoteSignInProvider "microsoft", "8a1f...", remoteSecret("microsoft")
--    remoteServeSignIn
--    ?>
--
-- A link to signin.lc?with=google begins it. The browser goes to the
-- provider, is sent back to this page, and goes on to signInReturn
-- with ?signin= and one word: ok (signed in), linked, pending (with
-- &handover=, see remoteSignInHandOver), no_account, taken, cancelled,
-- expired, failed.
--
-- Which user an account is: an account linked to a user
-- (remoteUserLinkAccount, or signin.lc?with=google&link=1 for whoever
-- is signed in), or what the application's function named by the
-- signInWithHandler option answers when it is given the account: an
-- array of provider, subject (the provider's own id for the account,
-- which never changes), email, emailVerified (true or false), name.
-- Answering empty refuses it; a name it answers is signed in.
--
-- What the library sees to:
--   - a sign-in begun is tied to the browser that began it (a cookie
--     of its own) and to this server (a state kept for ten minutes,
--     once), so that nobody can make a browser sign in as them;
--   - the code the provider sends back is worth nothing to anyone
--     else: PKCE (S256) and the client secret go with it, from this
--     server to the provider's own address, over https;
--   - an OpenID Connect provider's ID token comes straight from it, and
--     is held to its issuer, this application's client id, its time
--     and the nonce of this sign-in (OpenID Connect Core 3.1.3.7: its
--     signature is then the provider's TLS);
--   - a user who has two-step sign-in on still gives a code: the
--     sign-in waits, as a hand-over, until they do;
--   - an app (a phone's or a desktop's) is never handed a token in an
--     address: it is sent back with a hand-over that only the app that
--     began, with its PKCE verifier, can take.

-- Names a provider of accounts for remoteServeSignIn: "google",
-- "microsoft", "github", "apple", or a name of your own for any other
-- OpenID Connect provider. pClientId and pSecret are what the provider
-- gave the application (keep the secret with remoteSecret). pOptions
-- (an array, all of it can be left out): "tenant" (Microsoft: common,
-- organizations, consumers or a tenant's id; common until said),
-- "scopes", "label", "prompt"; and for a provider of your own, or to
-- send a known one elsewhere, "issuer", "authorize", "token", and for
-- GitHub "user" and "emails". Apple's secret is the JWT that Apple's
-- developer pages say how to make from the key they give, good for
-- six months: make a new one before then.
command remoteSignInProvider pName, pClientId, pSecret, pOptions
   local tP, tKey, tTenant
   if pName is an array or not matchText(pName, "^[a-z][a-z0-9_-]{0,31}\z") then
      throw "remoteSignInProvider: a provider's name is a small word"
   end if
   if pClientId is empty or pClientId is an array or pSecret is empty or pSecret is an array then
      throw "remoteSignInProvider: the client id and the secret the provider gave are needed"
   end if
   if pOptions is not empty and pOptions is not an array then throw "remoteSignInProvider: the options are an array"
   repeat for each key tKey in pOptions
      if tKey is not among the items of "tenant,scopes,label,prompt,issuer,authorize,token,user,emails" then
         throw "remoteSignInProvider: not an option:" && tKey
      end if
   end repeat
   put pName into tP["name"]
   put pClientId into tP["clientId"]
   put pSecret into tP["secret"]
   switch pName
      case "google"
         put "oidc" into tP["kind"]
         put "Google" into tP["label"]
         put "https://accounts.google.com/o/oauth2/v2/auth" into tP["authorize"]
         put "https://oauth2.googleapis.com/token" into tP["token"]
         put "https://accounts.google.com" & return & "accounts.google.com" into tP["issuer"]
         put "openid email profile" into tP["scopes"]
         break
      case "microsoft"
         put pOptions["tenant"] into tTenant
         if tTenant is empty then put "common" into tTenant
         if not matchText(tTenant, "^[A-Za-z0-9.-]{1,64}\z") then throw "remoteSignInProvider: a tenant is a name or an id"
         put "oidc" into tP["kind"]
         put "Microsoft" into tP["label"]
         put tTenant into tP["tenant"]
         put "https://login.microsoftonline.com/" & tTenant & "/oauth2/v2.0/authorize" into tP["authorize"]
         put "https://login.microsoftonline.com/" & tTenant & "/oauth2/v2.0/token" into tP["token"]
         put "https://login.microsoftonline.com/{tenantid}/v2.0" into tP["issuer"]
         put "openid email profile" into tP["scopes"]
         break
      case "github"
         put "github" into tP["kind"]
         put "GitHub" into tP["label"]
         put "https://github.com/login/oauth/authorize" into tP["authorize"]
         put "https://github.com/login/oauth/access_token" into tP["token"]
         put "https://api.github.com/user" into tP["user"]
         put "https://api.github.com/user/emails" into tP["emails"]
         put "read:user user:email" into tP["scopes"]
         break
      case "apple"
         put "oidc" into tP["kind"]
         put "Apple" into tP["label"]
         put "https://appleid.apple.com/auth/authorize" into tP["authorize"]
         put "https://appleid.apple.com/auth/token" into tP["token"]
         put "https://appleid.apple.com" into tP["issuer"]
         put "name email" into tP["scopes"]
         -- (Apple sends a sign-in that asked for the name and address
         -- back as a form, by POST)
         put "form_post" into tP["responseMode"]
         break
      default
         put "oidc" into tP["kind"]
         put pName into tP["label"]
         put "openid email profile" into tP["scopes"]
   end switch
   repeat for each item tKey in "scopes,label,prompt,issuer,authorize,token,user,emails"
      if pOptions[tKey] is not empty then put pOptions[tKey] into tP[tKey]
   end repeat
   repeat for each item tKey in "authorize,token,user,emails"
      if tP[tKey] is not empty and not brSignInWithAddress(tP[tKey]) then
         throw "remoteSignInProvider: an address of the provider is https (or http to this machine alone):" && tKey
      end if
   end repeat
   if tP["authorize"] is empty or tP["token"] is empty or (tP["kind"] is "oidc" and tP["issuer"] is empty) then
      throw "remoteSignInProvider: a provider of your own needs its issuer, authorize and token addresses"
   end if
   if tP["kind"] is "github" and tP["user"] is empty then throw "remoteSignInProvider: GitHub needs the user address"
   put tP into sProviders[pName]
end remoteSignInProvider

-- An address a provider is asked at: https, or http to this machine
-- alone (a provider that stands in for one, in a check).
private function brSignInWithAddress pAddress
   local tParts
   put brFetchAddress(pAddress) into tParts
   if tParts is not an array then return false
   if tParts["scheme"] is "https" then return true
   return tParts["host"] is among the items of "127.0.0.1,localhost"
end brSignInWithAddress

-- Serves the page that signs in with another account. Call it last:
-- it writes the whole answer, a redirect.
command remoteServeSignIn
   local tStatus, tBody, tHeaders, tStarted, tError
   put the milliseconds into tStarted
   put false into sErrorsInBody
   put false into sWantsToken
   put empty into sResultShape
   put empty into sTokenUser
   put empty into sTokenFile
   put empty into sApiKeyId
   put empty into sApiKeyCalls
   put empty into sSignInId
   put empty into sNewToken
   put "signin" into sCall
   put false into sBodyRead
   put empty into sOnceKey
   put empty into sOnceFile
   put false into sSignChanged
   put empty into sAudits
   put empty into sFetchAlso
   try
      brSignInWith tStatus, tBody, tHeaders
   catch tError
      put empty into sFetchAlso
      get brLog("remoteServeSignIn", tError)
      brSignInWithEnd "failed", empty, empty, tStatus, tBody, tHeaders
   end try
   put empty into sFetchAlso
   brStoreUnlockAll
   if sSessionOn is true then
      stop session
      put false into sSessionOn
   end if
   brReadBodyOut
   brSend tStatus, tBody, tHeaders, "text"
   if sOptions["auditFile"] is not empty then
      brAudit tStatus, empty, the milliseconds - tStarted
   end if
end remoteServeSignIn

private command brSignInWith @rStatus, @rBody, @rHeaders
   local tWait, tGiven, tKey
   put brOverLimit("all", brOption("rateLimit", "600/60")) into tWait
   if tWait > 0 then
      put 429 into rStatus
      put "Too many requests: try again in" && tWait && "seconds." into rBody
      put "Retry-After:" && tWait into rHeaders
      exit brSignInWith
   end if
   if sAppStack is empty then throw "remoteServeSignIn before remoteApp"
   if brAppIsServed() then throw "refused: the application script" && sAppFile && "is under the document root; move it, or set allowAppInDocumentRoot"
   if not brSignInWithAddress(sOptions["signInAddress"]) then
      throw "the signInAddress option is this page's address, as the providers were told it (https)"
   end if
   -- (a provider sends the answer back by GET, or as a form by POST)
   if the toUpper of $_SERVER["REQUEST_METHOD"] is "POST" then
      repeat for each key tKey in $_POST
         put $_POST[tKey] into tGiven[tKey]
      end repeat
      put true into sBodyRead
   else
      repeat for each key tKey in $_GET
         put $_GET[tKey] into tGiven[tKey]
      end repeat
   end if
   if tGiven["with"] is not empty then
      brSignInWithBegin tGiven, rStatus, rBody, rHeaders
   else if tGiven["state"] is not empty then
      brSignInWithBack tGiven, rStatus, rBody, rHeaders
   else
      brSignInWithEnd "failed", empty, empty, rStatus, rBody, rHeaders
   end if
end brSignInWith

-- signin.lc?with=<provider>[&link=1][&app=<PKCE challenge>&return=<address>]
private command brSignInWithBegin pGiven, @rStatus, @rBody, @rHeaders
   local tP, tState, tBinding, tVerifier, tRecord, tFields, tAddress, tChallenge, tCookie
   put sProviders[pGiven["with"]] into tP
   if pGiven["with"] is an array or tP is not an array then
      brSignInWithEnd "failed", empty, empty, rStatus, rBody, rHeaders
      exit brSignInWithBegin
   end if
   -- an app says where it is sent back to, which the page must list
   if pGiven["app"] is not empty or pGiven["return"] is not empty then
      if not matchText(pGiven["app"], "^[A-Za-z0-9_-]{43}\z") or pGiven["return"] is empty \
            or not (pGiven["return"] is among the lines of sOptions["signInAppReturns"]) then
         brSignInWithEnd "failed", empty, empty, rStatus, rBody, rHeaders
         exit brSignInWithBegin
      end if
      put pGiven["app"] into tRecord["app"]
      put pGiven["return"] into tRecord["return"]
   end if
   -- linking an account to whoever is signed in
   if pGiven["link"] is "1" then
      if remoteUser() is empty then
         brSignInWithEnd "failed", empty, tRecord["return"], rStatus, rBody, rHeaders
         exit brSignInWithBegin
      end if
      put remoteUser() into tRecord["link"]
      put brUserId(remoteUser()) into tRecord["linkId"]
   end if
   put brNewToken() into tState
   put brNewToken() into tBinding
   put brNewToken() & brNewToken() into tVerifier
   put tP["name"] into tRecord["provider"]
   put brNewToken() into tRecord["nonce"]
   put tVerifier into tRecord["verifier"]
   put the seconds + kSignInWithSeconds into tRecord["until"]
   put brSignInWithHash(tBinding) into tRecord["binding"]
   brStorePut kSignInWithStore, "s" & brSignInWithHash(tState), tRecord, "remoteServeSignIn"
   if random(50) is 1 then brSignInWithSweep
   put "code" into tFields["response_type"]
   put tP["clientId"] into tFields["client_id"]
   put sOptions["signInAddress"] into tFields["redirect_uri"]
   put tP["scopes"] into tFields["scope"]
   put tState into tFields["state"]
   put brBase64Url(messageDigest(tVerifier, "sha-256")) into tFields["code_challenge"]
   put "S256" into tFields["code_challenge_method"]
   if tP["kind"] is "oidc" then put tRecord["nonce"] into tFields["nonce"]
   if tP["responseMode"] is not empty then put tP["responseMode"] into tFields["response_mode"]
   if tP["prompt"] is not empty then put tP["prompt"] into tFields["prompt"]
   put tP["authorize"] & "?" & brFetchForm(tFields) into tAddress
   put "Set-Cookie:" && kSignInWithCookie & "=" & tBinding & "; Path=" & brSignInWithPath() & "; Max-Age=" & kSignInWithSeconds \
         & "; HttpOnly" & brSignInWithCookieTail() into tCookie
   put 302 into rStatus
   put empty into rBody
   put tCookie & return & "Location:" && tAddress into rHeaders
end brSignInWithBegin

-- What the provider sends back: ?code=&state= (or ?error=&state=).
private command brSignInWithBack pGiven, @rStatus, @rBody, @rHeaders
   local tKey, tRecord, tFound, tP, tAccount, tUser, tWhy, tHandOver, tEnd, tHandler
   if pGiven["state"] is an array or not matchText(pGiven["state"], "^[0-9a-f]{64}\z") then
      brSignInWithEnd "expired", empty, empty, rStatus, rBody, rHeaders
      exit brSignInWithBack
   end if
   put "s" & brSignInWithHash(pGiven["state"]) into tKey
   brStoreLock kSignInWithStore, empty, "remoteServeSignIn"
   put brStoreGet(kSignInWithStore, tKey, tFound, "remoteServeSignIn") into tRecord
   -- (once: whatever comes of it)
   if tFound then brStoreDelete kSignInWithStore, tKey, "remoteServeSignIn"
   brStoreUnlock kSignInWithStore, "remoteServeSignIn"
   -- the cookie is gone with the answer, whatever it is
   put "Set-Cookie:" && kSignInWithCookie & "=; Path=" & brSignInWithPath() & "; Max-Age=0; HttpOnly" & brSignInWithCookieTail() into tEnd
   if not tFound or tRecord is not an array or tRecord["until"] is not an integer or tRecord["until"] < the seconds \
         or not brSameText(brSignInWithHash($_COOKIE[kSignInWithCookie]), tRecord["binding"]) then
      brSignInWithEnd "expired", empty, empty, rStatus, rBody, rHeaders
      put tEnd & return after rHeaders
      exit brSignInWithBack
   end if
   put sProviders[tRecord["provider"]] into tP
   if tP is not an array or pGiven["error"] is not empty or pGiven["code"] is empty or pGiven["code"] is an array \
         or the number of chars of pGiven["code"] > 4096 or matchText(pGiven["code"], "[\x00-\x20\x7f]") then
      if pGiven["error"] is not empty then
         put "cancelled" into tWhy
      else
         put "failed" into tWhy
      end if
      brSignInWithEnd tWhy, empty, tRecord["return"], rStatus, rBody, rHeaders
      put tEnd & return after rHeaders
      exit brSignInWithBack
   end if
   put brSignInWithAccount(tP, pGiven, tRecord) into tAccount
   if tAccount is not an array then
      get brLog("remoteServeSignIn", tP["name"] & ":" && tAccount)
      brSignInWithEnd "failed", empty, tRecord["return"], rStatus, rBody, rHeaders
      put tEnd & return after rHeaders
      exit brSignInWithBack
   end if
   -- linking it to whoever began it
   if tRecord["link"] is not empty then
      put "linked" into tWhy
      if tRecord["linkId"] is not brUserId(tRecord["link"]) then
         put "failed" into tWhy
      else
         remoteUserLinkAccount tRecord["link"], tAccount["provider"], tAccount["subject"], tAccount["email"]
         if the result is "taken" then put "taken" into tWhy
         if the result is not empty and the result is not "taken" then put "failed" into tWhy
      end if
      brSignInWithEnd tWhy, empty, tRecord["return"], rStatus, rBody, rHeaders
      put tEnd & return after rHeaders
      exit brSignInWithBack
   end if
   -- which user it is
   put brOption("signInWithHandler", empty) into tHandler
   if tHandler is not empty then
      if not brIsHandlerName(tHandler) or brAppHandlerKind(tHandler) is not "function" then
         throw "the signInWithHandler option names no function of the application script"
      end if
      dispatch function tHandler to stack sAppStack with tAccount
      put the result into tUser
      -- (a one-line if before an else would take the else as its own)
      if tUser is an array then
         put empty into tUser
      end if
   else
      put brLinkedUser(tAccount["provider"], tAccount["subject"]) into tUser
   end if
   if tUser is empty or brUserDisabled(tUser) then
      brSignInWithEnd "no_account", empty, tRecord["return"], rStatus, rBody, rHeaders
      put tEnd & return after rHeaders
      exit brSignInWithBack
   end if
   if remoteUserExists(tUser) then put brUserName(tUser) into tUser
   -- an app, or a user who gives a code of two-step sign-in as well:
   -- a hand-over, taken with remoteSignInHandOver
   if tRecord["app"] is not empty or remoteUserHasTwoStep(tUser) then
      put brSignInHandOverMake(tUser, tAccount, tRecord["app"]) into tHandOver
      brSignInWithEnd "pending", tHandOver, tRecord["return"], rStatus, rBody, rHeaders
      put tEnd & return after rHeaders
      exit brSignInWithBack
   end if
   remoteSignIn tUser
   brSignInWithEnd "ok", empty, empty, rStatus, rBody, rHeaders
   put tEnd & return after rHeaders
end brSignInWithBack

-- The redirect a sign-in ends with: to pReturn (an app's), or to the
-- signInReturn option, with ?signin=pWhy (and &handover=).
private command brSignInWithEnd pWhy, pHandOver, pReturn, @rStatus, @rBody, @rHeaders
   local tTo
   put pReturn into tTo
   if tTo is empty then put brOption("signInReturn", "/") into tTo
   if tTo contains "?" then
      put "&" after tTo
   else
      put "?" after tTo
   end if
   put "signin=" & pWhy after tTo
   if pHandOver is not empty then put "&handover=" & pHandOver after tTo
   put 302 into rStatus
   put empty into rBody
   put "Location:" && tTo & return after rHeaders
end brSignInWithEnd

-- The account the code is: an array of provider, subject, email,
-- emailVerified, name; or a sentence of what went wrong, for the log.
private function brSignInWithAccount pP, pGiven, pRecord
   local tOptions, tAnswer, tParts, tClaims, tAccount, tIssuers, tIssuer, tTid, tAud, tOk, tUser, tEmails, tIndex, tToken
   put "authorization_code" into tOptions["form"]["grant_type"]
   put pGiven["code"] into tOptions["form"]["code"]
   put sOptions["signInAddress"] into tOptions["form"]["redirect_uri"]
   put pP["clientId"] into tOptions["form"]["client_id"]
   put pP["secret"] into tOptions["form"]["client_secret"]
   put pRecord["verifier"] into tOptions["form"]["code_verifier"]
   put "application/json" into tOptions["headers"]["Accept"]
   put brSignInWithHost(pP["token"]) into sFetchAlso
   put remoteFetch(pP["token"], tOptions) into tAnswer
   put empty into sFetchAlso
   if not tAnswer["ok"] or tAnswer["json"] is not an array then
      return "the provider did not take the code (" & tAnswer["status"] && tAnswer["error"] & ")"
   end if
   put pP["name"] into tAccount["provider"]
   if pP["kind"] is "github" then
      put tAnswer["json"]["access_token"] into tToken
      if tToken is empty or tToken is an array then return "the provider gave no access token"
      delete variable tOptions
      put "Bearer" && tToken into tOptions["headers"]["Authorization"]
      put "application/vnd.github+json" into tOptions["headers"]["Accept"]
      put "Beyond-Remote" into tOptions["headers"]["User-Agent"]
      put brSignInWithHost(pP["user"]) & return & brSignInWithHost(pP["emails"]) into sFetchAlso
      put remoteFetch(pP["user"], tOptions) into tUser
      if pP["emails"] is not empty then put remoteFetch(pP["emails"], tOptions) into tEmails
      put empty into sFetchAlso
      if not tUser["ok"] or tUser["json"] is not an array or tUser["json"]["id"] is empty or tUser["json"]["id"] is an array then
         return "the provider did not say who the account is (" & tUser["status"] & ")"
      end if
      put tUser["json"]["id"] into tAccount["subject"]
      put tUser["json"]["name"] into tAccount["name"]
      if tAccount["name"] is empty then put tUser["json"]["login"] into tAccount["name"]
      put false into tAccount["emailVerified"]
      if tEmails["ok"] and tEmails["json"] is an array then
         repeat with tIndex = 1 to the number of elements of tEmails["json"]
            if tEmails["json"][tIndex]["primary"] is true and tEmails["json"][tIndex]["verified"] is true then
               put tEmails["json"][tIndex]["email"] into tAccount["email"]
               put true into tAccount["emailVerified"]
            end if
         end repeat
      end if
   else
      -- OpenID Connect: the ID token, straight from the provider
      set the itemDelimiter to "."
      put tAnswer["json"]["id_token"] into tParts
      if tParts is an array or the number of items of tParts is not 3 then return "the provider gave no ID token"
      put brFromBase64Url(item 2 of tParts) into tClaims
      -- (the lists below are of commas: found by check_signinwith,
      -- when "common" was not among the tenants and an account's
      -- words were never cleaned)
      set the itemDelimiter to comma
      if tClaims is empty then return "the ID token could not be read"
      try
         put jsonDecode(textDecode(tClaims, "UTF-8")) into tClaims
      catch tTid
         return "the ID token could not be read"
      end try
      if tClaims is not an array then return "the ID token could not be read"
      -- its issuer
      put pP["issuer"] into tIssuers
      put tClaims["tid"] into tTid
      if tIssuers contains "{tenantid}" then
         if tTid is an array or not matchText(tTid, "^[0-9a-fA-F-]{36}\z") then return "the ID token names no tenant"
         if pP["tenant"] is not empty and not (pP["tenant"] is among the items of "common,organizations,consumers") and pP["tenant"] is not tTid then
            return "the ID token is of another tenant"
         end if
         replace "{tenantid}" with tTid in tIssuers
      end if
      put false into tOk
      repeat for each line tIssuer in tIssuers
         if tClaims["iss"] is tIssuer then put true into tOk
      end repeat
      if not tOk then return "the ID token is not of the issuer"
      -- for this application
      put tClaims["aud"] into tAud
      put false into tOk
      if tAud is an array then
         repeat with tIndex = 1 to the number of elements of tAud
            if tAud[tIndex] is pP["clientId"] then put true into tOk
         end repeat
      else
         put (tAud is pP["clientId"]) into tOk
      end if
      if not tOk then return "the ID token is for another application"
      -- now, and of this sign-in
      if tClaims["exp"] is not a number or tClaims["exp"] < the seconds - 60 then return "the ID token has run out"
      if not brSameText(tClaims["nonce"], pRecord["nonce"]) then return "the ID token is of another sign-in"
      if tClaims["sub"] is empty or tClaims["sub"] is an array then return "the ID token names nobody"
      put tClaims["sub"] into tAccount["subject"]
      put tClaims["email"] into tAccount["email"]
      if tAccount["email"] is empty then put tClaims["preferred_username"] into tAccount["email"]
      put (tClaims["email_verified"] is true or tClaims["email_verified"] is "true") into tAccount["emailVerified"]
      put tClaims["name"] into tAccount["name"]
      -- (Apple says the name once, the first time, beside the code)
      if tAccount["name"] is empty and pGiven["user"] is not empty and pGiven["user"] is not an array then
         try
            put jsonDecode(pGiven["user"]) into tUser
            if tUser is an array and tUser["name"] is an array then
               put word 1 to -1 of (tUser["name"]["firstName"] && tUser["name"]["lastName"]) into tAccount["name"]
            end if
         catch tTid
         end try
      end if
   end if
   repeat for each item tIndex in "subject,email,name"
      if tAccount[tIndex] is an array then put empty into tAccount[tIndex]
      put char 1 to 300 of replaceText(tAccount[tIndex], "[\x00-\x1f\x7f]", " ") into tAccount[tIndex]
   end repeat
   if tAccount["subject"] is empty then return "the provider named nobody"
   return tAccount
end brSignInWithAccount

-- scheme://host:port of an address, as brFetchAllowed compares it.
private function brSignInWithHost pAddress
   local tParts
   put brFetchAddress(pAddress) into tParts
   if tParts is not an array then return empty
   return tParts["scheme"] & "://" & tParts["host"] & ":" & tParts["port"]
end brSignInWithHost

private function brSignInWithHash pText
   local tHex
   if pText is an array then return empty
   get binaryDecode("H*", messageDigest(textEncode(pText, "UTF-8"), "sha-256"), tHex)
   return tHex
end brSignInWithHash

-- The path of the sign-in page (its cookie's), from signInAddress.
private function brSignInWithPath
   local tPath
   if not matchText(sOptions["signInAddress"], "^https?://[^/?#]+(/[^?#]*)", tPath) then return "/"
   if tPath is empty then return "/"
   return tPath
end brSignInWithPath

-- A provider that answers with a form, by POST, comes from its own site:
-- only a cookie that says SameSite=None comes with it, and only over
-- https. (Over http, on this machine, Lax.)
private function brSignInWithCookieTail
   if sOptions["signInAddress"] begins with "https://" then return "; Secure; SameSite=None"
   return "; SameSite=Lax"
end brSignInWithCookieTail

private command brSignInWithSweep
   local tKey, tFound, tRecord
   repeat for each line tKey in brStoreKeys(kSignInWithStore, "remoteServeSignIn")
      put brStoreGet(kSignInWithStore, tKey, tFound, "remoteServeSignIn") into tRecord
      if not tFound or tRecord is not an array or tRecord["until"] is not an integer or tRecord["until"] < the seconds then
         brStoreDelete kSignInWithStore, tKey, "remoteServeSignIn"
      end if
   end repeat
end brSignInWithSweep

-- A hand-over: a sign-in that waits for its user's code of two-step
-- sign-in, or for the app that began it. Thirty-two random bytes as
-- hex, kept as a hash, for five minutes.
private function brSignInHandOverMake pUser, pAccount, pChallenge
   local tHandOver, tRecord
   put brNewToken() into tHandOver
   put pUser into tRecord["user"]
   put brUserId(pUser) into tRecord["userId"]
   put pAccount["provider"] into tRecord["provider"]
   put pChallenge into tRecord["app"]
   put the seconds + kHandOverSeconds into tRecord["until"]
   brStorePut kSignInWithStore, "h" & brSignInWithHash(tHandOver), tRecord, "remoteServeSignIn"
   return tHandOver
end brSignInHandOverMake

-- Takes a hand-over that signing in with another account left
-- (?signin=pending&handover=...): signs its user in and answers true;
-- for this request's way of signing in, a token for an app. pCode is a
-- code of two-step sign-in, for a user who has it on
-- (remoteUserCodeWanted says when it is missing or wrong, and the
-- hand-over then waits for it); pVerifier is the PKCE verifier of the
-- app that began the sign-in, when an app began it. Once, within five
-- minutes.
function remoteSignInHandOver pHandOver, pCode, pVerifier
   local tKey, tRecord, tFound
   put false into sCodeWanted
   if pHandOver is an array or not matchText(pHandOver, "^[0-9a-f]{64}\z") then return false
   put "h" & brSignInWithHash(pHandOver) into tKey
   put brStoreGet(kSignInWithStore, tKey, tFound, "remoteSignInHandOver") into tRecord
   if not tFound or tRecord is not an array or tRecord["until"] is not an integer or tRecord["until"] < the seconds then return false
   if tRecord["app"] is not empty then
      if pVerifier is an array or pVerifier is empty or not brSameText(brBase64Url(messageDigest(pVerifier, "sha-256")), tRecord["app"]) then return false
   end if
   if tRecord["userId"] is not brUserId(tRecord["user"]) then return false
   if not brSecondStep(tRecord["user"], pCode) then return false
   -- (taken now: of two calls with it at once, one signs in)
   brStoreLock kSignInWithStore, empty, "remoteSignInHandOver"
   get brStoreGet(kSignInWithStore, tKey, tFound, "remoteSignInHandOver")
   if tFound then brStoreDelete kSignInWithStore, tKey, "remoteSignInHandOver"
   brStoreUnlock kSignInWithStore, "remoteSignInHandOver"
   if not tFound then return false
   if brUserDisabled(tRecord["user"]) then return false
   remoteSignIn tRecord["user"]
   return true
end remoteSignInHandOver

-- Links an account of a provider (its subject, the provider's id for
-- it) to the user pName, who can then sign in with it. The result is
-- empty, or no_user, taken (linked to another user already), bad_account.
-- A user has one account of each provider: a new one takes the old
-- one's place.
command remoteUserLinkAccount pName, pProvider, pSubject, pEmail
   local tRecord, tKey, tFound, tLink, tOld
   if pProvider is an array or not matchText(pProvider, "^[a-z][a-z0-9_-]{0,31}\z") or pSubject is empty or pSubject is an array \
         or the number of chars of pSubject > 255 or matchText(pSubject, "[\x00-\x1f]") then return "bad_account"
   put brAccountKey(pProvider, pSubject) into tKey
   brStoreLock kUsersStore, empty, "remoteUserLinkAccount"
   put brUserRecord(pName) into tRecord
   if tRecord is not an array or tRecord["disabled"] is true then
      brStoreUnlock kUsersStore, "remoteUserLinkAccount"
      return "no_user"
   end if
   put brStoreGet(kLinksStore, tKey, tFound, "remoteUserLinkAccount") into tLink
   if tFound and tLink is an array and tLink["user"] is not tRecord["name"] \
         and brLinkedUser(pProvider, pSubject) is not empty then
      brStoreUnlock kUsersStore, "remoteUserLinkAccount"
      return "taken"
   end if
   -- (one of each provider: the one before goes)
   put tRecord["links"][pProvider] into tOld
   if tOld is not empty and not brSameSubject(tOld, pSubject) then brStoreDelete kLinksStore, brAccountKey(pProvider, tOld), "remoteUserLinkAccount"
   put tRecord["name"] into tLink["user"]
   put tRecord["id"] into tLink["userId"]
   put char 1 to 300 of replaceText(pEmail, "[\x00-\x1f\x7f]", " ") into tLink["email"]
   put the seconds into tLink["at"]
   brStorePut kLinksStore, tKey, tLink, "remoteUserLinkAccount"
   put pSubject into tRecord["links"][pProvider]
   put the seconds into tRecord["changed"]
   brStorePut kUsersStore, tRecord["name"], tRecord, "remoteUserLinkAccount"
   brStoreUnlock kUsersStore, "remoteUserLinkAccount"
   return empty
end remoteUserLinkAccount

-- The accounts linked to a user, by provider: an array by number of
-- arrays of provider, email (as it was when linked) and at (seconds).
function remoteUserLinks pName
   local tRecord, tProvider, tOrder, tRows, tCount, tFound, tLink
   put brUserRecord(pName) into tRecord
   if tRecord is not an array or tRecord["links"] is not an array then return empty
   put the keys of tRecord["links"] into tOrder
   sort lines of tOrder
   put 0 into tCount
   repeat for each line tProvider in tOrder
      put brStoreGet(kLinksStore, brAccountKey(tProvider, tRecord["links"][tProvider]), tFound, "remoteUserLinks") into tLink
      if not tFound or tLink is not an array then next repeat
      add 1 to tCount
      put tProvider into tRows[tCount]["provider"]
      put tLink["email"] into tRows[tCount]["email"]
      put tLink["at"] into tRows[tCount]["at"]
   end repeat
   return tRows
end remoteUserLinks

-- Unlinks the user's account of pProvider: empty, or no_link.
command remoteUserUnlink pName, pProvider
   local tRecord, tSubject
   brStoreLock kUsersStore, empty, "remoteUserUnlink"
   put brUserRecord(pName) into tRecord
   if tRecord is not an array or pProvider is an array or tRecord["links"][pProvider] is empty then
      brStoreUnlock kUsersStore, "remoteUserUnlink"
      return "no_link"
   end if
   put tRecord["links"][pProvider] into tSubject
   delete variable tRecord["links"][pProvider]
   put the seconds into tRecord["changed"]
   brStorePut kUsersStore, tRecord["name"], tRecord, "remoteUserUnlink"
   brStoreDelete kLinksStore, brAccountKey(pProvider, tSubject), "remoteUserUnlink"
   brStoreUnlock kUsersStore, "remoteUserUnlink"
   return empty
end remoteUserUnlink

-- The user an account is linked to, or empty: never a user removed,
-- or another who took the name since.
private function brLinkedUser pProvider, pSubject
   local tLink, tFound, tRecord
   if pSubject is empty or pSubject is an array then return empty
   put brStoreGet(kLinksStore, brAccountKey(pProvider, pSubject), tFound, "remoteServeSignIn") into tLink
   if not tFound or tLink is not an array then return empty
   put brUserRecord(tLink["user"]) into tRecord
   if tRecord is not an array or tRecord["id"] is not tLink["userId"] then return empty
   if not brSameSubject(tRecord["links"][pProvider], pSubject) then return empty
   return tRecord["name"]
end brLinkedUser

-- The key of a linked account in its store: the provider, and the
-- SHA-256 of the subject. A provider tells its subjects apart by case
-- ("UserA" and "usera" are two accounts), where the store's keys and
-- "is" do not.
private function brAccountKey pProvider, pSubject
   local tHex
   get binaryDecode("H*", messageDigest(textEncode(pSubject, "UTF-8"), "sha-256"), tHex)
   return pProvider & ":" & tHex
end brAccountKey

-- Whether two subjects are one, letter for letter, case and all.
private function brSameSubject pA, pB
   if pA is an array or pB is an array then return false
   return brSameText(textEncode(pA, "UTF-8"), textEncode(pB, "UTF-8"))
end brSameSubject

-- True for a user of the users here who is disabled.
private function brUserDisabled pName
   local tRecord
   put brUserRecord(pName) into tRecord
   return tRecord is an array and tRecord["disabled"] is true
end brUserDisabled

-- A removed user's links go with them (remoteUserRemove).
private command brLinksForget pLinks
   local tProvider
   if pLinks is not an array then exit brLinksForget
   repeat for each key tProvider in pLinks
      brStoreDelete kLinksStore, brAccountKey(tProvider, pLinks[tProvider]), "remoteUserRemove"
   end repeat
end brLinksForget

----------------------------------------------------------------------
-- Sessions

-- The name of the session cookie: the engine's (LCSESSION), or the one
-- the page set with the sessionCookieName before remoteServe.
private function brCookieName
   local tName
   put the sessionCookieName into tName
   if tName is empty then put "LCSESSION" into tName
   return tName
end brCookieName

private command brStartSession
   local tSecure, tSameSite, tPath
   if sSessionOn is true then exit brStartSession

   put sOptions["secureCookies"] into tSecure
   if tSecure is not a boolean then
      put ($_SERVER["HTTPS"] is "on" or $_SERVER["HTTP_X_FORWARDED_PROTO"] is "https") into tSecure
   end if
   put sOptions["sameSite"] into tSameSite
   if tSameSite is empty then put "Lax" into tSameSite

   put sOptions["sessionSavePath"] into tPath
   if tPath is empty then put brStateFolder("sessions") into tPath
   if tPath is not empty then
      set the sessionSavePath to tPath
   end if
   if sOptions["sessionLifetime"] is an integer then
      set the sessionLifetime to sOptions["sessionLifetime"]
   end if
   -- the three properties are OXT-Beyond's (0.2.8 and 0.2.9); an older
   -- engine does not serve signed-in calls at all, rather than serve
   -- them with a session another site could choose
   set the sessionStrictMode to true
   set the sessionCookieSecure to tSecure
   set the sessionCookieSameSite to tSameSite
   start session
   put true into sSessionOn
   -- a user signed out everywhere since this session signed in is not
   -- signed in here either (remoteSignOutEverywhere)
   if $_SESSION[kSessionUser] is not empty then
      local tOutAt
      put brSignedOutAt($_SESSION[kSessionUser]) into tOutAt
      -- (a session from before there was such a time kept has none of
      -- its own, and counts as older)
      if tOutAt > 0 and ($_SESSION[kSessionSince] is not a number or tOutAt >= $_SESSION[kSessionSince]) then
         delete variable $_SESSION[kSessionUser]
         delete variable $_SESSION[kSessionSignIn]
         put brNewToken() into $_SESSION[kSessionToken]
      end if
   end if
   -- ... and one whose sign-in was ended on its own (remoteSignInEnd).
   -- A session signed in before sign-ins were kept has none, and is
   -- left as it was.
   if $_SESSION[kSessionUser] is not empty and $_SESSION[kSessionSignIn] is not empty then
      if brSignInSeen($_SESSION[kSessionUser], $_SESSION[kSessionSignIn], empty) then
         put $_SESSION[kSessionSignIn] into sSignInId
      else
         delete variable $_SESSION[kSessionUser]
         delete variable $_SESSION[kSessionSignIn]
         put brNewToken() into $_SESSION[kSessionToken]
      end if
   end if
end brStartSession

-- Where it is kept when a user was last signed out everywhere, under a
-- digest of the name, and that time in milliseconds (0: never).
private function brSignedOutFile pUser
   local tFolder, tHex
   put brStateFolder("signedout") into tFolder
   if tFolder is empty then return empty
   get binaryDecode("H*", messageDigest(textEncode(pUser, "UTF-8"), "sha-256"), tHex)
   return tFolder & "/" & tHex
end brSignedOutFile

private function brSignedOutAt pUser
   local tFile, tAt
   put brSignedOutFile(pUser) into tFile
   if tFile is empty or there is no file tFile then return 0
   put word 1 of url ("binfile:" & tFile) into tAt
   if tAt is not a number then return 0
   return tAt
end brSignedOutAt

-- A session with an id that nobody has seen yet. A request that came
-- with a session's cookie has that session ended and a new one
-- started; the engine then sends the old cookie's end and the new
-- cookie, in that order. pKeep true moves what the application kept in
-- the old session to the new one (never who was signed in, or the
-- token). A request that came with no cookie has a new id as it is.
private command brFreshSession pKeep
   local tOld, tKey, tOldUser, tOldId
   brStartSession
   if $_COOKIE[brCookieName()] is empty then exit brFreshSession
   put $_SESSION[kSessionUser] into tOldUser
   put $_SESSION[kSessionSignIn] into tOldId
   if pKeep is true then
      repeat for each key tKey in $_SESSION
         if tKey is not kSessionUser and tKey is not kSessionToken and tKey is not kSessionSince and tKey is not kSessionSignIn then
            put $_SESSION[tKey] into tOld[tKey]
         end if
      end repeat
   end if
   delete session
   put false into sSessionOn
   brStartSession
   repeat for each key tKey in tOld
      put tOld[tKey] into $_SESSION[tKey]
   end repeat
   -- the ended session's sign-in goes from its user's list with it
   if tOldId is not empty then brSignInForget tOldUser, tOldId
end brFreshSession

private function brNewToken
   local tHex
   get binaryDecode("H*", randomBytes(32), tHex)
   return tHex
end brNewToken

-- An id of pLength hex digits (64 at most) for an application to keep
-- and give out. Its first is a letter: digits alone, or digits with one
-- e among them (12345678901234e5), are text that JSON writes as a
-- number, and a client is then given a number, with its last digits
-- lost. One id in some 850 of sixteen digits was such a one.
private function brNewId pLength
   local tId
   repeat until matchText(tId, "^[a-f][0-9a-f]*\z")
      put char 1 to pLength of brNewToken() into tId
   end repeat
   return tId
end brNewId

-- Compares two texts in a time that does not depend on where they differ.
private function brSameText pA, pB
   local tDiff, tIndex
   if pA is empty or pB is empty then return false
   if the number of bytes in pA is not the number of bytes in pB then return false
   put 0 into tDiff
   repeat with tIndex = 1 to the number of bytes in pA
      put tDiff bitOr (byteToNum(byte tIndex of pA) bitXor byteToNum(byte tIndex of pB)) into tDiff
   end repeat
   return tDiff is 0
end brSameText

----------------------------------------------------------------------
-- Sign-in tokens
--
-- A token is 32 random bytes, as hex, that the client keeps and sends in
-- the X-Beyond-Token header. The server keeps a file named by the
-- token's SHA-256, holding the user and when the token runs out: who
-- reads the state folder learns no token.

private function brTokenFile pToken
   local tFolder, tHex
   put brStateFolder("tokens") into tFolder
   if tFolder is empty then return empty
   get binaryDecode("H*", messageDigest(pToken, "sha-256"), tHex)
   return tFolder & "/" & tHex
end brTokenFile

-- New files and folders for the server's user alone (umask 077). Not on
-- Windows: who may read a file there is the folder's access list, which
-- the person who installs the app sets, and its C library takes only the
-- read and write bits as a mask.
private function brPrivateMask
   local tMask
   if the platform is "win32" then return empty
   put the umask into tMask
   set the umask to 63
   return tMask
end brPrivateMask

private command brRestoreMask pMask
   if pMask is an integer then set the umask to pMask
end brRestoreMask

private command brNewSignInToken pUser
   local tToken, tFile, tLifetime, tUmask
   put brNewToken() into tToken
   put brTokenFile(tToken) into tFile
   if tFile is empty then
      throw "remoteSignIn: no state folder that can be written (the statePath option)"
   end if
   put sOptions["tokenLifetime"] into tLifetime
   if tLifetime is not an integer or tLifetime < 1 then put 2592000 into tLifetime
   put brPrivateMask() into tUmask
   put (the seconds + tLifetime) & return & textEncode(pUser, "UTF-8") into url ("binfile:" & tFile)
   brRestoreMask tUmask
   if there is no file tFile then
      throw "remoteSignIn: the token could not be kept"
   end if
   -- the token a request came with ends when it signs in again
   if sTokenFile is not empty and sTokenFile is not tFile then
      delete file sTokenFile
   end if
   put tToken into sNewToken
   put pUser into sTokenUser
   put tFile into sTokenFile
   if random(50) is 1 then
      brSweepTokens
   end if
end brNewSignInToken

private command brReadSignInToken pToken
   local tFile, tData
   put empty into sTokenUser
   put empty into sTokenFile
   put empty into sApiKeyId
   put empty into sApiKeyCalls
   put empty into sSignInId
   if matchText(pToken, "^brk_k[0-9a-f]{63}\z") then
      brReadApiKey pToken
      exit brReadSignInToken
   end if
   if not matchText(pToken, "^[0-9a-f]{64}\z") then exit brReadSignInToken
   put brTokenFile(pToken) into tFile
   if tFile is empty or there is no file tFile then exit brReadSignInToken
   put url ("binfile:" & tFile) into tData
   if line 1 of tData is not an integer or line 1 of tData <= the seconds then
      delete file tFile
      exit brReadSignInToken
   end if
   put textDecode(line 2 to -1 of tData, "UTF-8") into sTokenUser
   if sTokenUser is not empty then
      put tFile into sTokenFile
      brRenewToken tFile, line 1 of tData
      -- (a token made before sign-ins were kept has none)
      get brSignInSeen(sTokenUser, empty, tFile)
   end if
end brReadSignInToken

-- With the tokenRenew option, a token that came with a call and has
-- less than half its lifetime left is given a whole lifetime from now:
-- an app that is used stays signed in, and one that is not used for a
-- lifetime is signed out. The token itself stays as it is, so the
-- client has nothing to do.
--
-- Only the time is written, over the time that was there, into the
-- file as it stands: never a new file. A token that was ended while
-- this request ran (a sign-out, remoteSignOutEverywhere) is therefore
-- never brought back by it: at most a file with a time and no user is
-- left, which is nobody's token, and that is taken away here. Nothing
-- here can fail a call.
private command brRenewToken pFile, pUntil
   local tLifetime, tNew, tUmask, tError, tData, tFile
   if sOptions["tokenRenew"] is not true then exit brRenewToken
   put sOptions["tokenLifetime"] into tLifetime
   if tLifetime is not an integer or tLifetime < 1 then put 2592000 into tLifetime
   if pUntil - the seconds >= tLifetime div 2 then exit brRenewToken
   put the seconds + tLifetime into tNew
   -- (a time of as many digits as the one it is written over)
   if not matchText(pUntil, "^[0-9]+\z") or the number of chars of tNew is not the number of chars of pUntil then
      exit brRenewToken
   end if
   put pFile into tFile
   if there is no file tFile then exit brRenewToken
   put brPrivateMask() into tUmask
   try
      open file tFile for binary update
      if the result is empty then
         write tNew to file tFile at 0
         close file tFile
      end if
      put url ("binfile:" & tFile) into tData
      if line 2 to -1 of tData is empty then delete file tFile
   catch tError
      get brLog("sign-in token", "a token could not be renewed:" && tError)
   end try
   brRestoreMask tUmask
end brRenewToken

private command brSweepTokens
   local tFolder, tName, tData
   put brStateFolder("tokens") into tFolder
   if tFolder is empty then exit brSweepTokens
   repeat for each line tName in files(tFolder)
      put url ("binfile:" & tFolder & "/" & tName) into tData
      if line 1 of tData is an integer and line 1 of tData <= the seconds then
         delete file (tFolder & "/" & tName)
      end if
   end repeat
end brSweepTokens

----------------------------------------------------------------------
-- Passwords

-- PBKDF2 with HMAC-SHA256 (RFC 8018), one block: 32 bytes. Checked
-- against RFC 7914's vectors by tools/ci/remote_check.py.
private function brPBKDF2 pPassword, pSalt, pRounds
   local tKey, tInner, tOuter, tIndex, tU
   local tA1, tA2, tA3, tA4, tA5, tA6, tA7, tA8, tB1, tB2, tB3, tB4, tB5, tB6, tB7, tB8
   put pPassword into tKey
   if the number of bytes in tKey > 64 then put messageDigest(tKey, "sha-256") into tKey
   repeat while the number of bytes in tKey < 64
      put numToByte(0) after tKey
   end repeat
   repeat with tIndex = 1 to 64
      put numToByte(byteToNum(byte tIndex of tKey) bitXor 54) after tInner
      put numToByte(byteToNum(byte tIndex of tKey) bitXor 92) after tOuter
   end repeat
   put messageDigest(tOuter & messageDigest(tInner & pSalt & binaryEncode("N", 1), "sha-256"), "sha-256") into tU
   get binaryDecode("M8", tU, tA1, tA2, tA3, tA4, tA5, tA6, tA7, tA8)
   repeat with tIndex = 2 to pRounds
      put messageDigest(tOuter & messageDigest(tInner & tU, "sha-256"), "sha-256") into tU
      get binaryDecode("M8", tU, tB1, tB2, tB3, tB4, tB5, tB6, tB7, tB8)
      put tA1 bitXor tB1 into tA1
      put tA2 bitXor tB2 into tA2
      put tA3 bitXor tB3 into tA3
      put tA4 bitXor tB4 into tA4
      put tA5 bitXor tB5 into tA5
      put tA6 bitXor tB6 into tA6
      put tA7 bitXor tB7 into tA7
      put tA8 bitXor tB8 into tA8
   end repeat
   return binaryEncode("M8", tA1, tA2, tA3, tA4, tA5, tA6, tA7, tA8)
end brPBKDF2

-- For the check of the vectors: the hex of brPBKDF2. Not a call a client
-- can make unless a page exposes a handler that uses it.
function remotePBKDF2Hex pPassword, pSalt, pRounds
   local tHex
   if pRounds is not an integer or pRounds < 1 or pRounds > 5000000 then
      throw "remotePBKDF2Hex: rounds from 1 to 5000000"
   end if
   get binaryDecode("H*", brPBKDF2(pPassword, pSalt, pRounds), tHex)
   return tHex
end remotePBKDF2Hex

----------------------------------------------------------------------
-- Rate limits
--
-- A call is a new process, so the counts are files: one for an address,
-- a scope ("all", or a handler's name) and a window of time, a byte
-- longer for every call. Appending a byte cannot lose a count to another
-- call at the same moment, as reading a number and writing it back could.

private function brOption pName, pDefault
   if sOptions[pName] is empty then return pDefault
   return sOptions[pName]
end brOption

private function brClientAddress
   local tHeader, tValue
   put sOptions["clientAddressHeader"] into tHeader
   if tHeader is not empty then
      replace "-" with "_" in tHeader
      put $_SERVER["HTTP_" & the toUpper of tHeader] into tValue
      put word 1 to -1 of the last item of tValue into tValue
      if tValue is not empty then return tValue
   end if
   return $_SERVER["REMOTE_ADDR"]
end brClientAddress

-- The folder this deployment keeps its counts and sessions in: the
-- statePath option, or "state" beside the application script. Never a
-- folder that other users of the machine can write to, such as /tmp,
-- where one of them could put a link in a count's place. Empty when it
-- is not there and cannot be made.
private function brStateFolder pPart
   local tFolder, tUmask
   put sOptions["statePath"] into tFolder
   if tFolder is empty then
      if sAppFile is empty then return empty
      put sAppFile into tFolder
      set the itemDelimiter to "/"
      put "state" into the last item of tFolder
   end if
   put brPrivateMask() into tUmask
   if there is no folder tFolder then create folder tFolder
   if pPart is not empty then
      put "/" & pPart after tFolder
      if there is no folder tFolder then create folder tFolder
   end if
   brRestoreMask tUmask
   if there is no folder tFolder then return empty
   return tFolder
end brStateFolder

-- True when the JSON of a request body has lists or dictionaries more
-- than kMaxDepth deep, looked for before the body is parsed. Brackets in
-- a string count for nothing. A body with no more than kMaxDepth opening
-- brackets in all cannot be, and is not walked.
private function brTooDeep pRaw
   local tOpen, tByte, tDepth, tInString, tSkip, tCode
   put the number of bytes in pRaw into tOpen
   put pRaw into tByte
   replace "[" with empty in tByte
   replace "{" with empty in tByte
   subtract the number of bytes in tByte from tOpen
   if tOpen <= kMaxDepth then return false
   put 0 into tDepth
   put false into tInString
   put false into tSkip
   repeat for each byte tByte in pRaw
      put byteToNum(tByte) into tCode
      if tInString then
         if tSkip then
            put false into tSkip
         else if tCode is 92 then
            put true into tSkip
         else if tCode is 34 then
            put false into tInString
         end if
      else if tCode is 34 then
         put true into tInString
      else if tCode is 91 or tCode is 123 then
         add 1 to tDepth
         if tDepth > kMaxDepth then
            return true
         end if
      else if tCode is 93 or tCode is 125 then
         subtract 1 from tDepth
      end if
   end repeat
   return false
end brTooDeep

-- Who a caller is counted as: its address, and for an IPv6 address the
-- network it is in (the first four groups, a /64), since one subscriber
-- is given the whole of one and could come from a new address for every
-- call. An address that does not read as IPv6 is counted as it is.
private function brCountedAs pAddress
   local tHead, tTail, tGroups, tCount, tIndex, tGroup, tZone
   if pAddress contains "." or not (pAddress contains ":") then return pAddress
   -- (a zone, "%eth0", is not part of the address)
   set the itemDelimiter to "%"
   put item 1 of pAddress into pAddress
   if not matchText(pAddress, "^[0-9A-Fa-f:]{2,39}\z") then return pAddress
   set the itemDelimiter to ":"
   if pAddress contains "::" then
      put offset("::", pAddress) into tIndex
      put char 1 to tIndex - 1 of pAddress into tHead
      put char tIndex + 2 to -1 of pAddress into tTail
      put (the number of items of tHead) + (the number of items of tTail) into tCount
      if tCount > 7 then return pAddress
      put tHead into tGroups
      repeat 8 - tCount
         if tGroups is not empty then put ":" after tGroups
         put "0" after tGroups
      end repeat
      if tTail is not empty then
         put ":" & tTail after tGroups
      end if
   else
      put pAddress into tGroups
   end if
   if the number of items of tGroups is not 8 then return pAddress
   put empty into tHead
   repeat with tIndex = 1 to 4
      put toLower(item tIndex of tGroups) into tGroup
      repeat while the number of chars of tGroup > 1 and char 1 of tGroup is "0"
         delete char 1 of tGroup
      end repeat
      if tGroup is empty then put "0" into tGroup
      put tGroup & ":" after tHead
   end repeat
   return tHead & ":/64"
end brCountedAs

-- Counts this call in pScope against pLimit ("count/seconds") and
-- returns 0 when it may go on, or the seconds until it may be tried
-- again. Fails open: a count that cannot be kept (no folder, a full
-- disk) is logged and refuses nothing, since refusing every call would
-- hand anyone who can fill the disk the whole service.
-- pWho is who is counted when it is not the caller's address: a user,
-- or "everyone".
-- With pKeep, where the call was counted is kept (sTryFile), so that a
-- sign-in that works can be taken out of the count (brTryWorked).
private function brOverLimit pScope, pLimit, pWho, pKeep
   local tCount, tSeconds, tWindow, tFolder, tHex, tFile, tUmask, tSize, tOld
   put empty into sCountFile
   if pWho is empty then put brCountedAs(brClientAddress()) into pWho
   set the itemDelimiter to "/"
   put item 1 of pLimit into tCount
   put item 2 of pLimit into tSeconds
   if tCount is not an integer or tCount < 1 or tSeconds is not an integer or tSeconds < 1 then
      return 0
   end if
   try
      put brStateFolder("rate") into tFolder
      if tFolder is empty then
         get brLog("rate limit", "no state folder that can be written (the statePath option); nothing is counted")
         return 0
      end if
      put the seconds div tSeconds into tWindow
      get binaryDecode("H*", messageDigest(textEncode(pWho & return & pScope, "UTF-8"), "sha-1"), tHex)
      put tFolder & "/" & char 1 to 24 of tHex & "-" & tSeconds & "-" & tWindow into tFile
      put brPrivateMask() into tUmask
      open file tFile for binary append
      write "x" to file tFile
      close file tFile
      brRestoreMask tUmask
      open file tFile for binary read
      read from file tFile for tCount + 1 bytes
      put the number of bytes in it into tSize
      close file tFile
      if pKeep is true and tSize <= tCount then put tFile into sTryFile
      -- (where a count that may yet be taken back was kept: brUncount)
      if tSize <= tCount then put tFile into sCountFile
      -- now and then, clear away the windows that have ended
      if random(50) is 1 then
         brSweepRateFolder tFolder
      end if
   catch tError
      get brLog("rate limit", "the count could not be kept:" && tError)
      return 0
   end try
   if tSize > tCount then
      return (tWindow + 1) * tSeconds - the seconds
   end if
   return 0
end brOverLimit

-- Where the count of pScope is kept now, as brOverLimit names it:
-- empty for a limit that is none, or when there is no state folder.
private function brCountFile pScope, pLimit, pWho
   local tSeconds, tFolder, tHex
   set the itemDelimiter to "/"
   put item 2 of pLimit into tSeconds
   if item 1 of pLimit is not an integer or item 1 of pLimit < 1 or tSeconds is not an integer or tSeconds < 1 then
      return empty
   end if
   put brStateFolder("rate") into tFolder
   if tFolder is empty then return empty
   get binaryDecode("H*", messageDigest(textEncode(pWho & return & pScope, "UTF-8"), "sha-1"), tHex)
   return tFolder & "/" & char 1 to 24 of tHex & "-" & tSeconds & "-" & (the seconds div tSeconds)
end brCountFile

-- What brOverLimit would answer for one more of pScope, without
-- counting one: 0, or the seconds until the count starts again.
private function brLimitWait pScope, pLimit, pWho
   local tCount, tSeconds, tFile, tSize, tError
   if pWho is empty then put brCountedAs(brClientAddress()) into pWho
   put 0 into tSize
   try
      put brCountFile(pScope, pLimit, pWho) into tFile
      if tFile is empty or there is no file tFile then return 0
      set the itemDelimiter to "/"
      put item 1 of pLimit into tCount
      put item 2 of pLimit into tSeconds
      open file tFile for binary read
      read from file tFile for tCount + 1 bytes
      put the number of bytes in it into tSize
      close file tFile
   catch tError
      return 0
   end try
   if tSize >= tCount then
      return (the seconds div tSeconds + 1) * tSeconds - the seconds
   end if
   return 0
end brLimitWait

-- A sign-in that worked is no try at a password: the call that made it
-- is taken out of the count of its handler's limit, so that a user who
-- signs in and out, or mistypes now and then, is not shut out by their
-- own sign-ins. Wrong tries stay counted. Nothing here can fail a call.
private command brTryWorked
   local tFile
   put sTryFile into tFile
   put empty into sTryFile
   brUncount tFile
end brTryWorked

-- Takes one out of the count kept in pFile (of brOverLimit). Nothing
-- here can fail a call.
private command brUncount pFile
   local tFile, tSize, tUmask, tError
   put pFile into tFile
   if tFile is empty then exit brUncount
   try
      if there is no file tFile then exit brUncount
      open file tFile for binary read
      read from file tFile until EOF
      put the number of bytes in it into tSize
      close file tFile
      if tSize <= 1 then
         delete file tFile
      else
         put brPrivateMask() into tUmask
         open file tFile for binary write
         repeat tSize - 1
            write "x" to file tFile
         end repeat
         close file tFile
         brRestoreMask tUmask
      end if
   catch tError
      get brLog("rate limit", "a sign-in that worked could not be taken out of the count:" && tError)
   end try
end brUncount

private command brSweepRateFolder pFolder
   local tName, tSeconds, tWindow
   set the itemDelimiter to "-"
   repeat for each line tName in files(pFolder)
      put item -2 of tName into tSeconds
      put item -1 of tName into tWindow
      if tSeconds is not an integer or tWindow is not an integer or tSeconds < 1 then next repeat
      if tWindow < the seconds div tSeconds then
         delete file (pFolder & "/" & tName)
      end if
   end repeat
end brSweepRateFolder

----------------------------------------------------------------------
-- Helpers

private function brIsHandlerName pName
   return matchText(pName, "^[A-Za-z_][A-Za-z0-9_]{0,63}\z")
end brIsHandlerName

-- The Origin header against the Host the request named: the same site
-- whatever the scheme, since a proxy that ends TLS shows the server http.
private function brSameOrigin pOrigin
   local tHost
   put pOrigin into tHost
   if tHost contains "://" then
      set the itemDelimiter to "/"
      put item 3 of tHost into tHost
   end if
   return tHost is not empty and tHost is $_SERVER["HTTP_HOST"]
end brSameOrigin

private function brPageFolder
   local tPage
   put brPagePath() into tPage
   if tPage is empty then return the defaultFolder
   set the itemDelimiter to "/"
   return item 1 to -2 of tPage
end brPageFolder

-- The path of the page that is being run, with forward slashes. On
-- Windows $_SERVER holds PATH_TRANSLATED as the web server gave it: for
-- an address with more after the page's name (/remote.lc/x, which IIS
-- runs remote.lc for) that names a file in a folder named for the
-- page, which is not there, and remoteApp looked for the application
-- beside it. The engine found the page by taking parts off the end
-- until a file was there, and so does this. Elsewhere the engine has
-- put the page's own path in $_SERVER already, and it is used as it is.
private function brPagePath
   local tPage, tPath
   put $_SERVER["PATH_TRANSLATED"] into tPage
   if tPage is empty then put $_SERVER["SCRIPT_FILENAME"] into tPage
   replace "\" with "/" in tPage
   put tPage into tPath
   set the itemDelimiter to "/"
   repeat while there is no file tPath and the number of items of tPath > 1
      delete the last item of tPath
   end repeat
   if tPath is not empty and there is a file tPath then return tPath
   return tPage
end brPagePath

private function brAbsolutePath pFile
   replace "\" with "/" in pFile
   if pFile begins with "/" or char 2 of pFile is ":" then
      return brTidyPath(pFile)
   end if
   return brTidyPath(brPageFolder() & "/" & pFile)
end brAbsolutePath

-- Takes the "." and ".." parts out of a path.
private function brTidyPath pPath
   local tOut, tPart, tLead
   set the itemDelimiter to "/"
   if pPath begins with "/" then put "/" into tLead
   repeat for each item tPart in pPath
      if tPart is empty or tPart is "." then next repeat
      if tPart is ".." then
         delete the last item of tOut
         next repeat
      end if
      if tOut is empty then
         put tPart into tOut
      else
         put "/" & tPart after tOut
      end if
   end repeat
   return tLead & tOut
end brTidyPath

-- True when the web server would hand the application script out.
private function brAppIsServed
   local tRoot
   if sOptions["allowAppInDocumentRoot"] is true then return false
   put $_SERVER["DOCUMENT_ROOT"] into tRoot
   if tRoot is empty then return false
   put brTidyPath(tRoot) into tRoot
   replace "\" with "/" in tRoot
   return (sAppFile & "/") begins with (tRoot & "/")
end brAppIsServed

private function brJSON pValue, pShape
   return jsonEncode(pValue, pShape)
end brJSON

private command brAnswerError pStatus, pCode, pMessage, pRef, @rStatus, @rBody
   put "{" & quote & "v" & quote & ":" & kProtocol & "," & quote & "ok" & quote & ":false," & quote & "error" & quote & ":{" & \
         quote & "status" & quote & ":" & pStatus & "," & \
         quote & "code" & quote & ":" & brJSON(pCode, "string") & "," & \
         quote & "message" & quote & ":" & brJSON(pMessage, "string") into rBody
   if pRef is not empty then
      put "," & quote & "ref" & quote & ":" & brJSON(pRef, "string") after rBody
   end if
   put "}}" after rBody
   put pStatus into rStatus
end brAnswerError

-- Writes what went wrong where the server's owner reads it, and returns
-- the reference the client is given.
private function brLog pCall, pWhat
   local tRef, tLine, tFile
   get binaryDecode("H*", randomBytes(6), tRef)
   replace return with " / " in pWhat
   put "beyond-remote" && tRef && the internet date && "call" && pCall & ":" && pWhat & return into tLine
   put brLogFile() into tFile
   try
      if tFile is not empty then
         open file tFile for append
         write tLine to file tFile
         close file tFile
      else if not brUnderIIS() then
         -- (to the web server's error log; never under IIS, which would
         -- send it to the browser)
         write tLine to stderr
      end if
   end try
   return tRef
end brLog

-- The file the log is written to: the logFile option, or under IIS,
-- where standard error goes on to the browser, remote.log in the state
-- folder. Empty: the web server's error log (standard error).
private function brLogFile
   local tFolder
   if sOptions["logFile"] is not empty then return sOptions["logFile"]
   if not brUnderIIS() then return empty
   put brStateFolder() into tFolder
   if tFolder is empty then return empty
   return tFolder & "/remote.log"
end brLogFile

-- True when the page runs under IIS. IIS hands a CGI program's standard
-- error on to the browser with its standard output (ahead of the page's
-- headers, where it spoils them), where other web servers keep it in
-- their error log.
private function brUnderIIS
   return $_SERVER["SERVER_SOFTWARE"] begins with "Microsoft-IIS"
end brUnderIIS

-- One line for the request in the auditFile. The call is written only
-- when it named an exposed handler: what a stranger typed is not.
private command brAudit pStatus, pUser, pMilliseconds
   local tLine, tFile, tCall, tUmask
   put sCall into tCall
   if tCall is empty then put "-" into tCall
   if pUser is empty then put "-" into pUser
   if sApiKeyId is not empty and pUser is not "-" then put pUser && "(key" && sApiKeyId & ")" into pUser
   replace return with " " in pUser
   replace tab with " " in pUser
   -- (the address may be a header's words, clientAddressHeader: one field)
   local tAddress
   put brClientAddress() into tAddress
   replace return with " " in tAddress
   replace tab with " " in tAddress
   put the internet date & tab & tAddress & tab & tCall & tab & pUser & tab & pStatus & tab & pMilliseconds & return into tLine
   put sOptions["auditFile"] into tFile
   try
      put brPrivateMask() into tUmask
      open file tFile for append
      write tLine to file tFile
      close file tFile
      brRestoreMask tUmask
   end try
end brAudit

-- Several calls in one request: a line of the auditFile for each, as
-- brAudit writes one for a request of one call, kept until the answer
-- has gone out.
private command brAuditNote pStatus, pMilliseconds
   local tCall, tUser, tAddress
   if sOptions["auditFile"] is empty then exit brAuditNote
   put sCall into tCall
   if tCall is empty then put "-" into tCall
   put sTokenUser into tUser
   if tUser is empty and sSessionOn is true then put $_SESSION[kSessionUser] into tUser
   if tUser is empty then put "-" into tUser
   if sApiKeyId is not empty and tUser is not "-" then put tUser && "(key" && sApiKeyId & ")" into tUser
   replace return with " " in tUser
   replace tab with " " in tUser
   put brClientAddress() into tAddress
   replace return with " " in tAddress
   replace tab with " " in tAddress
   put the internet date & tab & tAddress & tab & tCall & tab & tUser & tab & pStatus & tab & pMilliseconds & return after sAudits
end brAuditNote

private command brAuditCalls
   local tFile, tUmask
   put sOptions["auditFile"] into tFile
   try
      put brPrivateMask() into tUmask
      open file tFile for append
      write sAudits to file tFile
      close file tFile
      brRestoreMask tUmask
   end try
   put empty into sAudits
end brAuditCalls

private function brStatusText pStatus
   switch pStatus
      case 200
         return "OK"
      case 204
         return "No Content"
      case 206
         return "Partial Content"
      case 302
         return "Found"
      case 303
         return "See Other"
      case 304
         return "Not Modified"
      case 400
         return "Bad Request"
      case 401
         return "Unauthorized"
      case 403
         return "Forbidden"
      case 404
         return "Not Found"
      case 405
         return "Method Not Allowed"
      case 409
         return "Conflict"
      case 410
         return "Gone"
      case 411
         return "Length Required"
      case 413
         return "Content Too Large"
      case 415
         return "Unsupported Media Type"
      case 416
         return "Range Not Satisfiable"
      case 422
         return "Unprocessable Content"
      case 429
         return "Too Many Requests"
   end switch
   return "Internal Server Error"
end brStatusText

-- A request refused before its body was read (no X-Beyond-Remote
-- header, too many calls, another site's page) still has its body
-- taken from the web server before the answer is written: Apache's
-- mod_cgid, the one Debian and Ubuntu turn on, cuts the answer short
-- when the program ends with the body unread, and a client then sees
-- a broken connection in place of the refusal. A body longer than
-- eight megabytes is left: the web server's own limit is for those.
private command brReadBodyOut
   local tLength
   if sBodyRead is true then exit brReadBodyOut
   put true into sBodyRead
   put $_SERVER["CONTENT_LENGTH"] into tLength
   if tLength is an integer and tLength > 0 and tLength <= 8388608 then
      get $_POST_RAW
   end if
end brReadBodyOut

private command brSend pStatus, pBody, pHeaders, pType
   local tLine
   if sErrorsInBody and pStatus is not 204 then
      put header "Status: 200 OK"
   else
      put header "Status:" && pStatus && brStatusText(pStatus)
   end if
   -- (never a page: JSON, or for a webhook's handler that returns a
   -- text, plain text)
   if pType is "text" then
      put header "Content-Type: text/plain; charset=utf-8"
   else
      put header "Content-Type: application/json; charset=utf-8"
   end if
   put header "Cache-Control: no-store"
   put header "X-Content-Type-Options: nosniff"
   repeat for each line tLine in pHeaders
      if tLine is not empty then put header tLine
   end repeat
   -- The body goes out as the bytes of its UTF-8, made here. (Left to
   -- the engine's own UTF-8 output, a character outside the first plane,
   -- an emoji say, went out as its two halves, each encoded by itself,
   -- which is no JSON a client can read. Found 2026-12-12.) "put binary"
   -- writes them as they are on every platform: sent as text under an
   -- output encoding, they were changed on Windows, whose own text
   -- encoding is not the one named.
   set the outputTextEncoding to "UTF-8"
   put binary textEncode(pBody, "UTF-8")
end brSend
