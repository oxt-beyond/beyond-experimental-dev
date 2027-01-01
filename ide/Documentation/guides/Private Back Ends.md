---
group: deployment
---
# Private Back Ends

## Introduction

A standalone carries its scripts. Anyone who has the standalone has
them, and a password on a stack does not change that: OXT-Beyond is
free software under the GPL, and what you give out with its engine is
under the GPL too.

A script that runs on **your own server** is another matter. Nobody is
given a copy of it. Your users see a front end, a web page or a stack,
and the front end asks the server to run a handler and gets the answer
back: a price, a report, a yes or a no. How the answer was worked out
stays on the server.

**Beyond Remote** is the kit for building an application this way. It
is experimental: its names and its protocol may still change.

- The **back end** is a script-only stack of yours, run by OXT-Beyond
  Server behind a web server such as Apache, nginx, Caddy or IIS.
- A **web page** calls it with `beyond-remote.js`, a small file under
  the MIT licence, so the page can be under any licence.
- A **stack** calls it with the Remote Client library, which the IDE
  loads and a standalone can include.
- A **Python program** calls it with `beyond_remote.py`, one file under
  the MIT licence, in the kit's `python-client` folder.

## Your first back end in ten minutes

You need Python 3, the Beyond Remote kit and the OXT-Beyond Server zip
for your computer, unzipped. Both are among the Assets of each
[nightly build](https://github.com/SethMorrowSoftware/beyond-experimental/releases?q=nightly&expanded=true):
the kit is `OXT-Beyond-<version>-remote-kit.zip` (no release has it
yet), and the IDE carries the same kit (see "Deploy to Server"). In the
kit's folder:

    python3 remote_kit.py new --out ~/my-app --name "Stock Desk"
    python3 remote_kit.py deploy --app ~/my-app --out ~/my-app-deployed
    python3 remote_kit.py serve --kit ~/my-app-deployed --engine /path/to/oxt-beyond-server

1. **new** writes a small application of your own: `private/` holds its
   script (a call anyone may make, a rule that stays on the server,
   accounts, and something each user keeps) and `site/` the page
   clients call and a web page that calls it.
2. **deploy** lays it out as a deployment, with the kit's libraries and
   the settings for a web server, and checks that nothing private could
   be served.
3. **serve** runs it on this computer. Open the address it prints in a
   browser: the page says hello, asks a price, makes an account and
   counts.

Now make it yours. Open `~/my-app/private/stock-desk-app.livecodescript`
in any editor, add a function, name it in `~/my-app/site/remote.lc`
(`remoteExpose`, and `remoteParams` for what it takes), deploy into a
new folder and serve again. The **Deploy to Server** window below does
the same from the IDE, without Python.

When it does what you want, put it on a server: "The web server" below
for a server of your own, `remote_kit.py shared` for a shared host, and
`remote_kit.py probe` to look at the result from outside.

## A showcase: the Members' Club

To see what a private back end does before you write one, run the
Members' Club. It is one small web application, in the kit's `members`
folder, that uses the parts a real one needs, each in a few lines:

- accounts, the first member the admin, and wrong passwords counted;
- two-step sign-in with any authenticator app, and recovery codes;
- an address confirmed by a mailed code, and a forgotten password set
  again by one;
- each member's own notes, which no other member can reach, and a rule
  of how many they keep that no browser can change;
- roles: a call only Pro members may make, and calls only admins may;
- Pro bought at Stripe's Checkout, where a signed request from Stripe,
  never the browser, makes a member Pro;
- where a member is signed in, and an admin's list of the members and
  the sales.

Its page lists every call it makes **on the wire**, with what the
server did for it, and has buttons that try to cheat. In the kit's
folder, with the curl extension of your OXT-Beyond's `Extensions`
folder:

    python3 remote_kit.py deploy --app members --out ~/club --with /path/to/Extensions/org.openxtalk.library.curl
    python3 remote_kit.py serve --kit ~/club --engine /path/to/oxt-beyond-server

and open the address it prints. Letters are written to
`private/letters.txt` instead of being sent. The kit's stand-in for
Stripe (`remote_kit.py provider`) takes the payment with no account
anywhere and no money moved. `members/README.md` in the kit is the
walkthrough: how to set up the payments, a tour of eight steps to show
it to someone, and how to put it online with real mail and Stripe's
test mode. It has been run against the stand-in, not against Stripe
itself: try it in Stripe's test mode before it takes real money.

## What stays private, and what does not

- Everything in the deployment's `private` folder runs on your server
  and is given to nobody. The GPL places no condition on running a
  program, and using a program over a network is not being given a
  copy of it.
- A **stack** front end built into a standalone is given out with the
  engine and is under the GPL like any standalone, with its scripts.
  Only what it calls on the server stays private. Put nothing in it
  that you want kept.
- Do **not** send stacks or scripts from the server for a client's
  engine to run (`go stack URL`, `do` of downloaded text). That hands
  the script to the user.
- Giving someone else the server itself (the `private` folder with the
  engine, to run on their own machines) is giving out a copy. Ask a
  lawyer first.

This guide is not legal advice.

## The back end

The back end is an ordinary script: functions and commands. Mark it as
one that stays on the server with this line, on a line of its own:

    -- beyond-remote: server-only

The Standalone Builder refuses to build a standalone that would hold a
script with that line, as a stack file or among the Copy Files, and
names the file. A script without the line builds as it always has.

    script "QuoteApp"
    -- beyond-remote: server-only

    constant kMargin = 1.37

    function quoteFor pQuantity, pFinish
       if pQuantity is not an integer or pQuantity < 1 then
          remoteFail "bad_quantity", "The quantity must be a whole number."
       end if
       return qaPrice(pQuantity, pFinish)
    end quoteFor

    function signIn pName, pPassword
       if not myPasswordIsRight(pName, pPassword) then
          remoteFail "sign_in_failed", "That name and password do not match."
       end if
       remoteSignIn pName
       return pName
    end signIn

    private function qaPrice pQuantity, pFinish
       ...
    end qaPrice

What a handler returns goes back to the caller: a number, a text, or
an array. `remoteFail` ends the call with a code and a sentence for
the user. Any other error is written to the server's log with a
reference, and the caller is told only that the call could not be
completed, with that reference.

## The page that clients call

One small `.lc` page names the script and says which of its handlers
may be called. Nothing else in the script can be reached from outside.

    <?lc
    set the errorMode to "stderr"
    start using stack "../private/jsoncodec.livecodescript"
    start using stack "../private/beyond-remote-server.livecodescript"

    remoteApp "../private/quote-app.livecodescript"
    remoteExpose "quoteFor,signIn"
    remoteExpose "loyaltyQuote,signOut", "signedIn"
    remoteLimit "signIn", 5, 300
    remoteServe
    ?>

- Nothing goes before `<?lc` or after `?>`: whatever is outside them
  is sent with every answer. A line end after `?>` saved by a Windows
  editor (CR LF) ends every answer and every file a link gives out, and
  a byte-order mark before `<?lc` loses the page's headers.
  `remote_kit.py check` says so of a page that has either.
- The first line sends the page's own errors to the server's log and
  shows a caller none of them. (From the line that uses the library it
  is so whether the page says it or not; said first, it holds for
  those lines too.)
- `remoteExpose` with a list of names lets anyone call them. With
  `"signedIn"`, only a caller who has signed in.
- `remoteLimit` counts calls: here five tries at `signIn` in five
  minutes from one address. A call in which the back end signs the
  caller in (`remoteSignIn`) is not counted as a try. With `"user"`
  as a fourth parameter it counts for each signed-in user.
- `remoteSignIn`, `remoteSignOut` and `remoteUser()` are for the
  back end's own handlers, and `remoteSignOutEverywhere` ends every
  session and token of a user (after a password change, say). `remotePasswordHash` and
  `remotePasswordMatches` keep and check passwords without storing
  them.

## Keeping data: the store

A call is a new run of the engine, so a variable does not last to the
next call. The server library keeps values for you, in files under
`private/state` that no web server hands out:

    remoteStorePut "orders", tOrderId, tOrder        -- text or an array
    put remoteStoreGet("orders", tOrderId) into tOrder
    put remoteStoreKeys("orders") into tIds          -- a line each
    put remoteStoreAll("orders") into tOrders        -- an array by key
    put remoteStoreAdd("notes", tNote) into tNewKey  -- a record with a key of its own
    remoteStoreDelete "orders", tOrderId

A store's name and a key are any short text. Neither is ever part of a
path, so a key can be what a client sent. `remoteMine("quotes")` is the
name of a store that belongs to whoever is signed in and nobody else.
(`remoteStoreFor("quotes", tUser)` names the same store for any user,
for what an admin does on a user's behalf.)

What is a user's own goes with the user: `remoteUserRemove` removes
every store and file that `remoteMine` named for them, and whoever
takes the name afterwards is another user who starts with nothing.
`remoteForgetUserData tUser` does the same for a user who stays (a
"delete my data" button). What your script keeps for a user under a
store's name of its own making is yours to remove.

A value is written whole or not at all. To read a value, change it and
write it back with no other call between (a counter, a list that
grows), hold the store's lock:

    remoteStoreLock "counters"
    put remoteStoreGet("counters", "orders") + 1 into tNumber
    remoteStorePut "counters", "orders", tNumber
    remoteStoreUnlock "counters"

The lock is let go at the end of the request whatever happens. The
store is made for the thousands of records of a small application; for
more, or to ask questions of the data, use a database (`oxtOpenDatabase`
works in a server script as it does anywhere).

## Users and roles

The library keeps users too, with what `remotePasswordHash` makes of a
password and never the password:

    function signUp pName, pPassword
       remoteUserAdd pName, pPassword
       if the result is not empty then remoteFail the result, remoteUserProblem(the result)
       return true
    end signUp

    function signIn pName, pPassword
       if not remoteUserSignIn(pName, pPassword) then
          remoteFail "sign_in_failed", "That name and password do not match."
       end if
       return remoteUser()
    end signIn

`remoteUserSetPassword` (which signs the user out everywhere),
`remoteUserDisable`, `remoteUserEnable`, `remoteUserRemove`,
`remoteUserSetRoles`, `remoteUserRoles`, `remoteUserInfo`,
`remoteUserNames`, `remoteUserExists` and `remoteUserCheck` do what
they say. The commands leave empty in `the result`, or one word
(`bad_name`, `weak_password`, `name_taken`, `no_user`, `bad_roles`)
that `remoteUserProblem` turns into a sentence. `remoteUserId(tName)`
is sixteen letters and digits that no other user has or will have, the
next one to take the same name included: what to keep in records of
your own (an order's buyer, a row of a database) in place of a name.

A new user's id begins with a letter. One made by an older version of
the library can be digits alone, or digits with one `e` among them
(`12345678901234e5`). JSON writes that as a number, and a web page
rounds it, so a handler that gives such ids to a web page says that
they are text. When the id is all it returns, that is
`remoteResultShape "string"`. When the id is one part of an array:

    put remoteUserId(tBuyer) into tOrder["buyer"]
    jsonSetKind tShape, "buyer", "string"
    remoteResultShape tShape
    return tOrder

The wrong passwords tried at one name are counted, from whatever
addresses they come: after twenty in fifteen minutes the next are
answered false, unchecked, until the time is over
(`remoteSetOption "signInTries", "20/900"` is what holds until you set
another; `"0"` counts none). A right password is taken out of the
count, who is signed in stays signed in, and a mailed reset code works
throughout: a password that is set anew starts the count again.
`remoteUserTriesWait(tName)` is the seconds left, for a handler that
tells its user so:

    function signIn pName, pPassword
       if not remoteUserSignIn(pName, pPassword) then
          if remoteUserTriesWait(pName) > 0 then
             remoteFail "too_many_tries", "Too many wrong passwords. Try again in a quarter of an hour."
          end if
          remoteFail "sign_in_failed", "That name and password do not match."
       end if
       return remoteUser()
    end signIn

It answers the same for a name there is no user of, so it tells nobody
which names there are. Anyone can run a name's count up and so keep
its owner from signing in for as long: that is the price of a password
that cannot be guessed at from a thousand addresses.

A role is any word. A handler exposed for a role runs only for a
signed-in user who has it; anyone else is answered 403 before the
handler is reached:

    remoteExpose "listOrders,refund", "role:admin"

In a handler, `remoteHasRole("admin")` asks the same of the caller.
The first admin is made by a script you run once on the server, or by a
sign-up handler that gives the role to the first user there is.

A limit of tries (`remoteLimit "signUp", 5, 3600`) counts the calls
that fail: one that signs its caller in is taken out of the count, so
that nobody is shut out by their own sign-ins. To count the accounts
one address makes, count them in the handler with
`remoteTooMany("accounts made from" && remoteAddress(), 5, 3600)`;
`remoteAddress()` is the caller's address as the library counts it.

A password is kept as what PBKDF2 makes of it, which the library works
out in script: about a second of the server's time at each sign-in. A
deployment that carries the sodium extension (see "Extensions" below)
can keep it as Argon2id instead, which costs whoever stole the users'
file far more for each guess, and the server a small part of the time
(some 60 milliseconds where PBKDF2 took over a second, on the machine
the check runs on):

    remoteSetOption "passwordScheme", "argon2id"

Nobody's password is asked for again. A hash of the other kind still
matches, and is made anew in the page's kind when its user next signs
in; until then that user's sign-in takes as long as it did. Taking the
line out goes back the same way, one sign-in at a time, for as long as
the deployment carries the extension: an Argon2id hash cannot be
checked without it, and its user is then answered as for a wrong
password, with a line in the log. One thing changes while hashes of
both kinds are kept: a wrong password takes as long as the kind of the
name's hash takes, and a name nobody has as long as the page's kind,
so that the time of a failed sign-in tells an account that has not
signed in since the change from no account. It ends, for each user,
at that user's next sign-in.

The sample `sample/notes` in the kit's source is a whole application of
these parts in some 180 lines of script: accounts anyone can make, the
first of them the admin, notes that each user alone can read, an admin
who sees who there is (and no note) and can shut a user out, a password
changed and an account closed. Try it as the first sample is tried:

    python3 tools/remote/remote_kit.py deploy --app tools/remote/sample/notes --out ~/notes-try
    python3 tools/remote/remote_kit.py serve --kit ~/notes-try --engine /path/to/oxt-beyond-server

## Two-step sign-in

A user can ask for a code from their phone as well as the password, so
that whoever learns the password alone cannot sign in. The codes are
the six digits an authenticator app shows (Google Authenticator,
Microsoft Authenticator, 1Password, Aegis: any of them), a new one
every thirty seconds.

    function twoStepBegin
       return remoteUserTwoStepBegin(remoteUser(), "My App")
    end twoStepBegin

    function twoStepConfirm pCode
       local tCodes
       put remoteUserTwoStepConfirm(remoteUser(), pCode) into tCodes
       if tCodes is empty then remoteFail "bad_code", "That code is not right. Try the newest one."
       return tCodes
    end twoStepConfirm

    function signIn pName, pPassword, pCode
       if remoteUserSignIn(pName, pPassword, pCode) then return remoteUser()
       if remoteUserCodeWanted() then
          remoteFail "code_wanted", "Enter the code your app shows."
       end if
       remoteFail "sign_in_failed", "That name and password do not match."
    end signIn

`remoteUserTwoStepBegin` gives a key to type into the app (`shown`)
and a link a phone opens in the app (`uri`). It is turned on once
`remoteUserTwoStepConfirm` is given a code the app shows, which answers
with ten recovery codes to keep somewhere safe: each signs in once in
place of a code. From then on `remoteUserSignIn` wants the code as its
third parameter, and `remoteUserCodeWanted()` says when the password
was right and the code is missing or wrong. Each code is taken once,
and a wrong one is counted with the wrong passwords. Nothing changes
for a user who has not turned it on.

`remoteUserTwoStepCheck` asks for a code again, `remoteUserRecoveryCodes`
makes new recovery codes, `remoteUserTwoStepOff` turns it off (an
admin does it from the user's screen for someone who lost their phone),
and the admin screens offer it to admins themselves.

## Keys for programs

A user who wants a script or another server to call your back end as
them makes a key for it instead of giving it their password. The
program sends the key in the `X-Beyond-Token` header, and each call it
makes is the user's.

    function makeKey pLabel
       local tKey
       put remoteUserApiKeyMake(remoteUser(), pLabel, "listOrders,addOrder", 365) into tKey
       if tKey is not an array then remoteFail tKey, "That key could not be made."
       return tKey["key"]
    end makeKey

The key is shown that once (only its hash is kept). It can be held to
some calls and some days, never opens the admin screens, and cannot
make another key; `remoteApiKey()` tells a handler that a call came
with one, to refuse what a key should not do. `remoteUserApiKeys`
lists a user's keys, and `remoteUserApiKeyEnd` and
`remoteUserApiKeysEnd` end them. Signing out and a new password leave
keys as they are; a disabled user's are refused and a removed user's
end.

## Where a user is signed in

Every sign-in is kept in a list of its user's: when, from what address
and with what program, and when it was last used. A user who sees a
place they do not know ends that one sign-in and keeps the rest.

    function mySignIns
       return remoteSignIns(remoteUser())
    end mySignIns

    function endSignIn pId
       remoteSignInEnd remoteUser(), pId
       if the result is not empty then remoteFail the result, "There is no such sign-in."
       return true
    end endSignIn

Each sign-in has an `id`, a `kind` (`session` or `token`), `at` and
`seen`, an `address`, an `agent` and `current`, true for the one the
call came with. Ending one signs that browser out, or takes that
app's token away. The list keeps no token or session id, keeps itself
short (a sign-out, signing out everywhere, a session past its
lifetime, fifty at most), and leaves alone a sign-in made before it
was kept. The admin screens show it on a user's screen.

## Teams

A team is several users who share what they keep: each has a role in
it, and the team has data of its own.

    function newTeam pLabel
       return remoteTeamMake(pLabel, remoteUser())
    end newTeam

    function teamNotes pTeam
       if not remoteTeamAllows(pTeam) then remoteFail "forbidden", "You are not in that team."
       return remoteStoreAll(remoteTeamStore("notes", pTeam))
    end teamNotes

The maker is the team's owner, and a team keeps one owner at least.
Check `remoteTeamAllows(tTeam, tRoles)` in every handler that takes a
team. `remoteTeamAdd`, `remoteTeamSetRole` and `remoteTeamRemove`
change who is in it; `remoteTeamInvite` makes a code that
`remoteTeamJoin` takes once; `remoteTeamMembers` and
`remoteUserTeams` list; `remoteTeamDelete` removes a team with its
data. A removed user leaves every team.

## Signing in with Microsoft, Google, GitHub or Apple

Users can sign in with an account they have already. A page of its
own does it, and answers with redirects:

    <?lc
    start using stack "../private/jsoncodec.livecodescript"
    start using stack "../private/beyond-remote-server.livecodescript"
    remoteApp "../private/my-app.livecodescript"
    remoteSetOption "signInAddress", "https://example.org/signin.lc"
    remoteSetOption "signInReturn", "/app/"
    remoteSignInProvider "google", "1234.apps.googleusercontent.com", remoteSecret("google")
    remoteServeSignIn
    ?>

A link to `signin.lc?with=google` begins it; the browser comes back
to `signInReturn` with `?signin=ok` (or `no_account`, `cancelled`,
`failed`, ...). Register the page's address with each provider, which
gives you the client id and the secret; the deployment needs the curl
extension. The providers are `google`, `microsoft` (with a `tenant`),
`github`, `apple`, and any other OpenID Connect provider by its
`issuer`, `authorize` and `token` addresses.

An account signs in as the user it is linked to
(`remoteUserLinkAccount`, or `signin.lc?with=google&link=1` for
whoever is signed in), or as the user your function names when the
`signInWithHandler` option names one: it is given the provider, the
subject, the email, whether the provider checked it, and the name.

A user with two-step sign-in, and an app that began a sign-in with
`&app=` and its PKCE challenge, come back with
`?signin=pending&handover=...`, and a handler signs them in with
`remoteSignInHandOver(tHandOver, tCode, tVerifier)`. The library ties
each sign-in to the browser that began it, takes the code with the
secret and the verifier from the server, and holds the ID token to its
issuer, your client id, its time and its nonce.

## Mail: a forgotten password, a confirmed address

Sooner or later a user forgets a password, and the only safe way back
in is a letter to an address they gave. The library sends plain-text
mail through the server's own mailer (`sendmail`, which nearly every
Linux host has, shared ones too) and makes the one-time codes that go
in it. Nothing is sent until the page says who the mail is from:

```
remoteSetOption "mailFrom", "no-reply@example.org"
remoteSetOption "mailName", "My Shop"
```

Use an address of your own domain, or the letters will be taken for
spam. Then, in the application script:

```
function setEmail pEmail, pPassword
   if not remoteUserCheck(remoteUser(), pPassword) then remoteFail "sign_in_failed", "That is not your password."
   remoteUserSetEmail remoteUser(), pEmail
   if the result is not empty then remoteFail the result, remoteUserProblem(the result)
   remoteUserSendConfirm remoteUser()      -- mails a code
   return true
end setEmail

function confirmEmail pCode
   remoteUserConfirmEmail remoteUser(), pCode
   if the result is not empty then remoteFail the result, remoteUserProblem(the result)
   return true
end confirmEmail

function forgot pName
   if remoteUserEmailConfirmed(pName) then remoteUserSendReset pName
   return true                             -- the same answer for everyone
end forgot

function resetPassword pName, pCode, pNew
   remoteUserResetPassword pName, pCode, pNew
   if the result is not empty then remoteFail the result, remoteUserProblem(the result)
   return true
end resetPassword
```

`forgot` and `resetPassword` are exposed to anyone, the other two to
whoever is signed in. What the library sees to:

- **A code** is ten characters a person can read off a letter
  (`K7MWP-2XHNQ`), works once, for an hour (`codeLifetime`), and the
  fifth wrong try ends it. Only its hash is kept. A new code ends the
  one before it, and so does a password set any other way.
- **A new password by a code** signs the user out everywhere, as
  `remoteUserSetPassword` does.
- **`remoteUserSendReset` answers the same** for a user, for a name
  nobody has and for a user with no address, so that the answer never
  says who has an account. Keep to that in your own handler.
- **One address gets six letters an hour** at most (`mailLimit`), so a
  page that anyone can ask a letter of cannot fill a stranger's
  mailbox. Count the asking too, as the sample does, with
  `remoteTooMany("codes asked from" && remoteAddress(), 5, 3600)`.
- **Nothing a caller wrote can become a header**: an address or a
  subject with a line break is refused (`bad_address`, `bad_subject`),
  and the letter reaches the mailer on its standard input, never on
  its command line.

`remoteMail pTo, pSubject, pBody` sends any other letter (a receipt, a
notice) under the same rules; the result is empty when the mailer took
it, else one word (`no_sender`, `bad_address`, `bad_subject`,
`bad_body`, `mail_limit`, `no_mailer`, `mail_failed`).
`remoteMailReady()` says whether mail is set up, so that a page can
hide what needs it.

To try an application out with no mailer, and on Windows, where there
is none, set `mailFile` to a file: every letter is appended to it and
none is sent.

```
remoteSetOption "mailFile", "/home/you/letters.txt"
```

A host with no mailer of its own, or one whose letters are taken for
spam, hands the letter to a mail server instead: your mail provider's,
or a service that sends mail. It needs the curl extension in the
deployment (see "Extensions" below):

```
remoteSetOption "mailServer", "smtps://smtp.example.org"
remoteSetOption "mailUser", "no-reply@example.org"
remoteSetOption "mailPassword", remoteSecret("mail")
```

`smtps://` is TLS from the first byte (port 465). `smtp://host:587`
starts in the clear and must turn to TLS before the name, the password
or the letter is said: a server that offers none is told nothing, and
`remoteMail` answers `mail_failed` with the reason in the log. The
server's certificate must be one the machine trusts, for that name.
All of the above holds as before (the limit, the refused line breaks),
and `mailFile`, when it is set, still takes every letter in place of
any sending.

The Notes sample has all of it: an address kept and confirmed under
"Email, for a forgotten password", and "Forgot your password?" at the
sign-in form. Its page comes with the two `mailFrom` lines commented
out; take the dashes off to turn it on.

### Signing in by a mailed code, with no password

For an application used too seldom for anyone to remember a password,
the user gives their name, is mailed a code, and signs in with it:

```
function askCode pName
   if remoteTooMany("codes asked from" && remoteAddress(), 5, 3600) > 0 then remoteFail "slow_down", "Try again later."
   remoteUserSendSignInCode pName, "My App"
   return true                             -- the same answer for everyone
end askCode

function signInByCode pName, pCode, pAppCode
   if remoteUserSignInByCode(pName, pCode, pAppCode) then return remoteUser()
   if remoteUserCodeWanted() then remoteFail "code_wanted", "Enter the code your app shows as well."
   remoteFail "bad_code", "That code is wrong, used or too old. Ask for a new one."
end signInByCode
```

A code goes only to an address the user has confirmed, so that one
that was mistyped is never sent a way into the account; the answer is
the same for every name. It works once, for a quarter of an hour (or
`codeLifetime` when that is shorter), and the fifth wrong try ends it.
For a user who has two-step sign-in on, the code of their app is
wanted as well: `remoteUserCodeWanted()` says so, and the mailed code
is kept to be sent again with it. `remoteUserSignInCode(pName)` makes
a code without sending it, for an application that sends its letters
its own way.

## Saying what a handler takes

One line in the page describes a handler's parameters, and the server
refuses anything else (422, `bad_params`, with a sentence fit to show a
user) before the handler runs:

    remoteParams "quoteFor", "integer 1 100000", "oneOf plain,silver,gold"
    remoteParams "addNote", "text 2000", "optional boolean"

The kinds are `integer [least [most]]`, `number [least [most]]`,
`text [most characters]`, `oneOf a,b,c`, `boolean`, `array` and `any`;
`optional` before a kind lets the parameter be left out. A handler that
`remoteParams` was never called for takes what it always took.

## Files: pictures and documents

A handler takes a file as a parameter, and can keep it and give it back.
The page says which parameter is a file, how large it may be and, when it
matters, which kinds it may be:

    remoteParams "savePortrait", "file 2000000 png,jpeg"
    remoteSetOption "maxRequestBytes", "3000000"

The handler is given the file's bytes, already held to that size and to
those kinds. A kind is read from the file's own first bytes (`png`,
`jpeg`, `gif`, `webp`, `pdf`, `zip`), never from the name it came with.
Anything else is refused before the handler runs, with a sentence for the
user. A file travels as base64 inside the call, a third larger than it
is, so the page's `maxRequestBytes` must have room for it (or as it is,
after the call: see Uploads, below).

Files are kept beside the store, in the state folder, under a store's
name and a key:

    function savePortrait pBytes
       remoteFilePut remoteMine("pictures"), "portrait", pBytes, "image/" & remoteFileKind(pBytes)
       return true
    end savePortrait

    function portrait
       return remoteFileAnswer(remoteFileGet(remoteMine("pictures"), "portrait"), "portrait", "image/png")
    end portrait

`remoteFileInfo` tells a file's size, type, kind and when it was kept,
`remoteFileKeys` lists a store's files and `remoteFileDelete` removes one.
With `remoteMine` each signed-in user has files of their own.

A web page sends and reads a file with the client's helpers, and a stack
with its own:

    await remote.call('savePortrait', await BeyondRemote.fileParam(input.files[0]));
    image.src = URL.createObjectURL(BeyondRemote.fileBlob(await remote.call('portrait')));

    get remoteCall("savePortrait", remoteFileParam(url ("binfile:" & tPath)))
    put remoteFileData(remoteCall("portrait")) into url ("binfile:" & tPath)

This is for the pictures and documents of an application: 16 MB a file at
the very most, and less wherever the page says so. A file a user sent is
that user's own data: show a picture as a picture, and never put a file's
bytes into a page as HTML.

## Uploads: a file sent as it is, with word of how far it has come

A file inside a call is base64 text: a third larger than the file, and
work for the server, which reads it as text and decodes it. Past a few
hundred kilobytes both show, and a page cannot tell its user how far a
file has come. An upload is the same call with the file sent as it is,
after the call. Nothing changes for the page or the handler: the
parameter is described as a file (`remoteParams`), which says how large
it may be and of what kinds, and the handler is given the bytes.

    await remote.upload('addPhoto', ['holiday', input.files[0]], {
      onProgress: (sent, total) => { bar.value = sent / total; },
      signal: stop.signal
    });

    put remoteUpload(2, "addPhoto", "holiday", url ("binfile:" & tPath)) into tPhoto

In the web client the file is a File or a Blob, an ArrayBuffer or a
Uint8Array anywhere among the parameters, and there is one; others go
with `fileParam` as before. `onProgress` is told as the file goes in a
browser (where the connection keeps its sign-in as a cookie, which is
the default), and once, when it has gone, elsewhere. `signal`, an
`AbortSignal`, stops it (the code is then `aborted`), and `once` is a key
as `callOnce` takes one. In a browser the connection's `timeout` is how
long nothing may move, so a large file on a slow line is not given up
while it is still going. In a stack, the first parameter of
`remoteUpload` says which of the handler's parameters is the file: 1 for
the first after its name.

The first upload of a connection asks the server whether it takes them.
A server from before there were uploads says it takes JSON alone, and is
then sent the file inside the call as before: a page can use `upload`
whichever server it speaks to.

A file of 16 MB was taken in a fifth of the time it took inside a call
(0.23 seconds against 1.26, on one machine). The page's
`maxRequestBytes` must have room for the file and the call, and so must
the web server's own limit: the kit's settings take a megabyte, and a
site that takes larger files raises `LimitRequestBody` (Apache),
`client_max_body_size` (nginx), `max_size` (Caddy) or
`maxAllowedContentLength` (IIS) with it.

## Links to files: a picture in a page, a download

A file inside a call's answer is right for a script that asks for it. It
is wrong for the places where a call cannot go: the `src` of an `<img>`
or a `<video>`, a download that the browser saves by itself, an address
in a letter. For those a handler makes a link:

    function portraitLink
       return remoteFileLink(remoteMine("pictures"), "portrait", 600)
    end portraitLink

`remoteFileLink` takes the store, the key and how many seconds the link
is good for (300 when none are given, a week at most). It returns the
page's own name and a signed text, `remote.lc?l=...`, or empty when there
is no such file. The clients make an address of it, beside the server's
own address:

    image.src = remote.linkUrl(await remote.call('portraitLink'));

    put remoteLinkUrl(remoteCall("portraitLink")) into tAddress
    put url tAddress into image "Portrait"

The page that calls `remoteServe` answers a GET for that address with the
file. **Whoever has the link has the file until the link runs out**: there
is no sign-in in it and no session, which is what lets a browser fetch it
for an `<img>`. So a link is given out as the file itself would be: by a
handler that has checked who is asking, and for no longer than it is
needed. A web server writes the addresses it is asked for in its access
log, links among them; they run out there as everywhere.

- **A link cannot be changed.** It says when it ends, which record it is
  for (two digests: not the store's name, not the key, not the user's
  name), the name to save the file under, and an HMAC-SHA256 of all that
  under a key that is made on the server and never leaves its state
  folder. A later end, another file or "show it" for "save it" is another
  text, and gets "There is no such link." A link that has run out gets
  "This link has run out."
- **What is served is decided by the file's own first bytes.** A png, a
  jpeg, a gif or a webp is shown as that picture. Everything else is
  handed over as a download, with `X-Content-Type-Options: nosniff` and a
  `Content-Security-Policy` that lets nothing run: a page of HTML or an
  SVG that a user sent is never shown as a page of your site, whatever
  it was called when it was kept. Sound and film keep the type the
  application gave them (`audio/...`, `video/...`), so a `<video>` plays
  them, and a part of a file is served when a part is asked for
  (`Range`), so a player can seek and a download can be taken up again.
- **The options**, an array as the fourth parameter: `download` (true:
  the browser saves a picture too), `name` (the name the file is saved
  under: letters, digits, spaces, `.`, `_` and `-`) and `page` (see
  below).
- **A browser may keep what it was sent**, for as long as the link lasts
  and an hour at most, and asks with the file's tag after that
  (`ETag`): bytes it has are not sent again. A file kept anew under the
  same key is what a link gives from then on.
- **`remoteForgetLinks` ends every link at once**: the key is thrown
  away for a new one. For a link that got where it should not have. (A
  backup holds the key of its moment: after a restore, links made before
  the backup are good again until they run out.)
- **The server's limits hold.** A link counts against the address's
  `rateLimit`, is a line of the `auditFile` (as the call `link`), and a
  refused one is written in the log with why. A listed site
  (`allowedOrigins`) may read one with `fetch`.
- **A server that makes no link answers as it always did.** Until a
  handler has made the first link there is no key, and a GET of the page
  is refused as before (405), whatever its address says.

A webhook's page answers no link and a job has no page, so a link made in
a webhook's handler or in a job names the page that clients call:

    put "remote.lc" into tOptions["page"]
    put remoteFileLink("invoices", tOrder, 86400, tOptions) into tLink

The engine holds a file whole in memory while it sends it, so this is for
the pictures and documents of an application (16 MB a file at the very
most), not for a film of an hour. Through Apache 2.4.59 and later the
length of the file reaches the browser because the kit's
`webserver/apache-site.conf` says it may; on a shared host with
`.htaccess` alone the file comes whole with no length said before it.

## Backups

Everything an application keeps through the library (its stores, its
users with their password hashes, its files) goes into one file and comes
back from it. From a shell on the server:

    python3 remote_kit.py backup --state /path/to/private/state --out notes.brbackup
    python3 remote_kit.py restore --state /path/to/private/state --from notes.brbackup

Where there is no shell, as on many shared hosts, two handlers of your
own give an admin the same file through the application:

    function backup      -- remoteExpose "backup,restore", "role:admin"
       return remoteFileAnswer(remoteBackupData(), "backup.brbackup")
    end backup

    function restore pBytes      -- remoteParams "restore", "file 1000000"
       return remoteRestoreData(pBytes)
    end restore

The Notes sample has both, with buttons for its admin. A restore puts the
backup's records back and keeps what was written since under other keys;
`restore --replace`, or `true` as `remoteRestoreData`'s second parameter,
removes what the backup does not hold (the tool first writes a backup of
what was there into the state folder). A file that is not a whole backup
changes nothing: every record in one is summed, and so is the file.

Sessions, sign-in tokens and the counts of the limits are not in a
backup. Each record in one is whole, but records written while it is made
may be of before or after, so take one at a quiet moment when it must be
of a single moment. A backup holds everyone's data: whoever may call a
handler that gives one out, or takes one in, may read and replace
everything, so expose such handlers to a role and never to all.

## A database

The server engine comes with the database library and its SQLite
driver, and the back end's library makes a database short to keep:

    function addItem pName, pCount
       local tDb, tSteps
       put remoteDb("shop") into tDb
       put "CREATE TABLE items (id INTEGER PRIMARY KEY, name TEXT NOT NULL, count INTEGER NOT NULL)" into tSteps[1]
       remoteSqlMigrate tDb, tSteps
       remoteSqlRun tDb, "INSERT INTO items (name, count) VALUES (:1, :2)", pName, pCount
       return remoteSqlLastId(tDb)
    end addItem

    function items
       return remoteSqlRows(remoteDb("shop"), "SELECT id, name, count FROM items ORDER BY name")
    end items

`remoteDb("shop")` is the file `shop.sqlite` in the data folder, for
the server's user alone (`shop.1.sqlite` once a backup has been put
back). Each value after the SQL is `:1`, `:2` and
so on, and goes to the database as a value, never as words of the SQL;
text goes in and comes out as UTF-8. `remoteSqlRows` answers the rows
by column name, `remoteSqlRow` the first, `remoteSqlValue` one value,
and `remoteSqlRun` how many rows it changed. `remoteSqlBegin`,
`remoteSqlCommit` and `remoteSqlRollback` make a transaction, undone by
an error or a request that ends without a commit. `remoteSqlMigrate`
runs each step of the tables once, in order; `remoteDbBackup` and
`remoteDbRestore` back one up while it is used, and put it back while
it is used too, the one replaced kept beside it until the next.

**On macOS, a server engine unzipped in the Finder** may load no
driver at all: a downloaded zip gives every file in it the quarantine
mark, and a library a web server loads with that mark is refused
without a word. The pages run and the first query fails, with
`remoteDb` saying in the log that the SQLite driver could not be
loaded (a 500 to the caller). Take the mark off the server's folder
once after unzipping, with
`xattr -dr com.apple.quarantine /path/to/the/server/folder`, as its
`README.txt` says.

The database library can be used directly too. `remoteDataFolder()`
gives a folder for that inside the state folder, for the server's user
alone and outside what the web server serves:

    put oxtOpenDatabase("sqlite", remoteDataFolder() & "/stock.sqlite", , , ) into tDb
    oxtExecuteSQL tDb, "PRAGMA busy_timeout = 5000"

The sample `sample/stock` in the kit's source is a stock list kept this
way, with a page that finds, adds, takes and removes:

    python3 tools/remote/remote_kit.py deploy --app tools/remote/sample/stock --out ~/stock-try
    python3 tools/remote/remote_kit.py serve --kit ~/stock-try --engine /path/to/oxt-beyond-server

Three things in its script are worth copying:

- **Values, never SQL.** Everything a client sent reaches the database as
  a parameter (`:1`, `:2`), never as part of the SQL text, and the page's
  `remoteParams` has refused what is not a number before that.
- **One statement for a change that depends on what is there.** Each
  request is a process of its own. "Take 3" is an `UPDATE` that only
  matches while 3 are left, so two requests cannot both take the last.
  The busy timeout makes a request wait for another's write.
- **Text as UTF-8.** `textEncode(tName, "UTF-8")` on the way in and
  `textDecode` on the way out keep a name in any writing as it was typed.

The same sample keeps its list in **MySQL (or MariaDB) or PostgreSQL**
instead, with the drivers the server engine also comes with, when a
file `stock-database.txt` in its private folder says where:

```
kind: mysql
host: localhost
database: stock
user: stock
password: the password
```

(`kind: postgresql` for the other; `host:port` for a port that is not
the usual one.) The password is in that one file, in the folder that is
never served, and nowhere in the script. Give the database's user the
rights to that one database and no other; the script makes its table
the first time it is wanted. Most shared hosts give you a MySQL
database and a user for it in their control panel, and that is all this
needs. The script has the few places where the three databases want
different words (a whole number from a parameter, a search whatever the
capitals, a name that is there once) in five small functions at its
end, and every value still goes as a parameter in all three.

A database file is the application's own to back up: `remoteBackupData`
holds the library's stores, users and files, not the data folder. A list kept in
MySQL or PostgreSQL is backed up with that database's own tools.

## Jobs by the clock

Work that is done by the clock and not for a caller (a tidy-up each
night, a report each week) is a handler of your application script like
any other. A small script in the `private` folder runs it:

    <?lc
    start using stack "jsoncodec.livecodescript"
    start using stack "beyond-remote-server.livecodescript"
    remoteApp "my-app.livecodescript"
    remoteJob "nightlyTidy"
    ?>

and cron, or the host's "Cron Jobs" page, starts it as the web server's
user:

    15 3 * * *  cd /path/to/private && /path/to/oxt-beyond-server jobs.lc

`remoteJob` runs the handler with the parameters given after its name.
It runs one at a time: while an earlier run of the same job has not
ended, a new one does nothing and `the result` is `running`. A handler
that throws leaves `failed` there and its error in the log, as a call's
would be. What the handler returns is written out, which cron can mail
to you. `remoteTidy`, called from a job, clears away sign-in tokens that
have ended and counts whose time has passed.

A job is never run for a request. Keep its script in `private`; should
it land where the web server runs it, `remoteJob` refuses.

## Work for later: the queue

A call that would keep its caller waiting for slow work (a letter to
each of five hundred people, a report, a message to a service that may
be down) can put the work in the queue and answer at once:

    command placeOrder pItems
       ...
       remoteQueueAdd "sendReceipt", tOrder
    end placeOrder

    command sendReceipt pOrder, pTask
       remoteMail pOrder["email"], "Your order", ...
    end sendReceipt

The handler is given the value (a text or an array) and an array about
the task: `id`, `try`, `added` and `user` (who was signed in to the call
that added it; nobody is signed in while a task runs). A third
parameter of `remoteQueueAdd` puts the task off, in seconds. Name the
handler in your script, never from what a caller sent.

A small script in `private` runs the tasks, started by cron each
minute:

    <?lc
    start using stack "jsoncodec.livecodescript"
    start using stack "beyond-remote-server.livecodescript"
    remoteApp "my-app.livecodescript"
    remoteQueueRun
    ?>

    * * * * *  cd /path/to/private && /path/to/oxt-beyond-server queue.lc

A host with no cron can have calls run it: with
`remoteSetOption "queueAfterRequests", 2` one call in a minute runs
what is due for up to 2 seconds after its own work, and its caller
waits that much longer.

A task added by a call that then failed is thrown away. Each task runs
once, however many runners start together. One that throws is tried
again later each time (1, 2, 4 ... minutes, 8 tries), then kept among the
failed until `remoteQueueRetry` or `remoteQueueForget`; one that calls
`remoteFail` is given up at once. `remoteQueueStatus()` and
`remoteQueueTasks("failed")` say how the queue stands.

## Running the deployment: the admin screens

One line on the page, `remoteAdmin`, gives whoever runs the server
screens to run it from, in the screen player (a stack, or a web page
with `beyond-screens.js`). Start the player with `remoteAdminHome`.
Someone not signed in with the `admin` role sees only a screen to sign
in on; an admin sees:

- **Users**: find, give roles, disable, enable, sign out everywhere,
  mail a reset code, turn two-step sign-in off, end their keys for
  programs, remove (once a box that says so is ticked); and where they
  are signed in, and their teams.
- **The queue**: the tasks given up, with their errors, and those
  waiting; try one again or forget it.
- **Errors**: the end of the log, and everything it says of the
  reference a user was given (it needs the `logFile` option).
- **Requests**: the end of the `auditFile`.
- **Two-step sign-in**: the admin's own, turned on and off with a code
  from an authenticator app; with it on, signing in asks for the code.

`remoteAdmin "role:staff"` asks for another role. The sign-in screen
allows five tries in five minutes from an address and gives the same
answer for a wrong password as for a user without the role. What an
admin changes is written to the log with their name, and an admin
cannot take away their own role, disable or remove themselves there.
The calls are the library's own: the page cannot expose a handler of
one of their names while they are on.

## Extensions: what the engine does not do by itself

The server engine comes with none of OXT-Beyond's extensions, and it
loads them all the same: libsodium, curl and the others of the
`Extensions` folder of an installed OXT-Beyond (inside the application,
under `Contents/Tools`, on a Mac). A deployment carries the ones its
application uses:

    python3 remote_kit.py deploy --app ~/my-app --out ~/my-deployment \
        --with /opt/oxt-beyond/Extensions/org.openxtalk.library.sodium \
        --with /opt/oxt-beyond/Extensions/org.openxtalk.library.curl

Each goes into `private/extensions/` under its folder's own name: the
module, its licences and its native libraries for Linux, macOS and
Windows, so that a deployment made on one kind of computer runs on a
server of another. `remote_kit.py extension --kit ~/my-deployment
--from FOLDER` adds one to a deployment that is there already, in place
of the copy it had. The page, or the handler that needs it, then says
which it uses:

    remoteUseExtension "org.openxtalk.library.sodium"
    put sxVersion() into tVersion

and the extension's handlers are called like any others, for that
request. Loading one a second time does nothing, and a call that needs
none loads none. `remoteHasExtension(tName)` says whether the
deployment carries one, for a script that can do without.

- **The name is the folder's, never a request's.** Letters, digits and
  `. _ -`. Do not hand `remoteUseExtension` a text a caller sent.
- **An extension is code that runs as the web server's user**, with all
  that user can reach. Carry what you would run yourself, from an
  OXT-Beyond you installed yourself.
- **`check` reads the scripts for what they ask for.** A page or a
  private script that names an extension the deployment does not carry
  is reported before anything goes to the server, and so is the
  `passwordScheme` `argon2id`, `remoteFetch` or the `mailServer` option
  without the extension it needs.
- **Not every extension has work to do on a server.** One that draws a
  window or plays a sound has none. The check loads sodium, curl and a
  script library and uses them; the others load by the same two lines
  of the engine and have not been tried one by one.

An extension's licence files are copied with it: they say whose work
it is and on what terms.

## Secrets: a key that no client is told

The key of another service (a payment provider's, a model's, a mail
server's password) belongs neither in the application script, which is
copied about and kept under version control, nor in anything a client
is given. A deployment keeps it in one file, `private/remote-secrets.txt`,
which the tool writes for its owner alone:

    python3 remote_kit.py secret --kit ~/my-deployment --name payments
    python3 remote_kit.py secret --kit ~/my-deployment --list

The value is asked for and not shown, or read from the standard input
when that is no terminal (`... --name payments < key.txt`); it is never
given on the command line, where the shell's history would keep it.
`--list` prints the names and no value, and `--remove` takes one out.
The file is a name and a value on a line
(`payments = the-key-the-provider-gave-you`), so it can be written by
hand as well; a line that starts with `#` is a comment. Run the tool
on the server as the web server's user, or give the file to that user
afterwards (`chown`). A handler asks by name:

    put "Bearer" && remoteSecret("payments") into tOptions["headers"]["Authorization"]

- **`remoteSecret` throws when there is no secret of the name**, so
  that the call ends as an error in the log and not as a request to the
  other service without its key. `remoteHasSecret(tName)` asks first.
- **An answer that holds a secret is not sent.** When what a handler
  returns has in it the value of a secret the request asked for, as it
  is or as JSON writes it, the caller gets the code `internal` and the
  log says which secret it was (its name, never its value). That is a
  net under a mistake, not a wall: it does not know a secret that was
  cut in two, encoded or under eight characters long.
- **`deploy` never copies the file.** The secrets of the computer you
  write on do not travel in a deployment; they are set where it runs.
- **`check` looks for it.** A secrets file in `site` or `client`, one
  that other users of the server can read, and a secret's value found
  in a file that is given out are each reported. The library refuses a
  secrets file under the document root.

Keep the file out of version control, and out of a backup that goes
where the keys should not.

## Calling another service

A handler that needs another service asks it from the server, where
the service's key is, and gives its client the answer alone. It needs
the curl extension in the deployment (`--with` the folder
`org.openxtalk.library.curl`; `remoteFetch` loads it), and the page
names the hosts that may be asked:

    remoteSetOption "fetchHosts", "api.example.com"

    function placeOrder pOrder
       local tOptions, tAnswer
       put "Bearer" && remoteSecret("payments") into tOptions["headers"]["Authorization"]
       put pOrder into tOptions["json"]
       put remoteFetch("https://api.example.com/v1/orders", tOptions) into tAnswer
       if not tAnswer["ok"] then remoteFail "upstream", "The order could not be placed."
       return tAnswer["json"]["id"]
    end placeOrder

The options, all of which can be left out: `method` (GET, or POST when
there is something to send; HEAD, PUT, PATCH and DELETE also),
`headers` (an array, a header's name to its value), one of `json` (a
value sent as JSON), `form` (an array sent as a web form's fields) and
`body` (bytes sent as they are; say what they are in a `Content-Type`
header), `timeout` (seconds) and `maxBytes`.

The answer is an array. When the server answered: `status` (its
number), `ok` (true for 200 to 299), `headers` (an array, each name in
small letters), `body` (the bytes), `text` (the body as text, when it
is UTF-8) and `json` (the body's value, when the server said it is JSON
and it is). When there was no answer, `ok` is false, `status` is 0 and
`error` is one of `timeout`, `no_connection`, `no_such_host`,
`not_trusted` (its certificate), `too_long` and `failed`.
`milliseconds` says how long it took. What the library sees to:

- **Only a listed host is asked.** `fetchHosts` has a line for each:
  `api.example.com` (over https, on its usual port), `*.example.com`
  (any name under it, not `example.com` itself), or with everything
  said, `http://127.0.0.1:8080`. There is no "any host". A handler that
  was handed an address by a caller cannot be made to ask the machines
  beside the server, and one that asks a host the page did not list
  ends as an error in the log.
- **https, unless the page listed the host with `http://`.** The
  certificate must be one the machine trusts, for that name (the
  `caFile` option names a file of certificates to trust instead, for a
  service of your own network).
- **No redirect is followed.** One that comes is the answer (status
  301, 302, 303, 307 or 308, with a `location` header), so that a key
  in a header goes where the handler sent it and nowhere else.
- **It ends.** After the timeout (15 seconds until said, 120 at most),
  and when the answer is longer than `maxBytes` (a megabyte until
  said).

The call waits for the other service, and its caller waits with it: a
handler that asks a slow service is a slow handler. The list is of
names, and where a name leads is its name server's to say: list hosts
you trust.

## Calls that must not happen twice

A call whose answer is lost on the way back was carried out, and its
client does not know. Sent again, an order is placed twice. For a
handler where that matters the page says so:

    remoteExpose "placeOrder", "signedIn"
    remoteOnce "placeOrder"

and the client sends a key with the call: a text of its own making,
the same whenever it sends that call again. The first call with a key
runs the handler, and its answer is kept. Every later call with the
key, from the same signed-in user, is given that answer again, and the
handler is not run.

In a stack:

    put remoteNewKey() into tKey     -- kept with the order until the answer is in
    put remoteCallOnce(tKey, "placeOrder", tOrder) into tReceipt

In a web page:

    const key = BeyondRemote.newKey();
    const receipt = await remote.callOnce(key, 'placeOrder', order);

With retries on (`remoteSetRetries` in a stack, the `retries` option of
`connect` in a page) the client library makes the key itself for every
call it may send again, and sends it the same each time: a plain
`remoteCall("placeOrder", tOrder)` with retries is safe for a handler
named with `remoteOnce`. A key of your own is for a try that outlives
the library's: the user presses the button again, or the app was
closed and opened in between.

What the library sees to:

- **One run for a key.** Two calls with one key that arrive at the same
  moment run the handler once: the second waits for the first's answer
  (eight seconds, and is then told `once_running`, which the client
  libraries ask again while they have retries left).
- **Whatever the answer was.** A result, a refusal of `remoteFail`, an
  error: the same again, with `"again": true` beside it. A call that
  was refused before the handler (not signed in, a limit, parameters
  the handler does not take) keeps nothing, and can come again with the
  same key.
- **A key is one call's.** With another handler or other parameters it
  is refused (`once_mismatch`).
- **One user's key is never another's.** The same key from two users is
  two calls. Calls from nobody signed in are told apart by the key
  alone: use keys that cannot be guessed, as the client libraries
  make them.
- **For a day.** `remoteSetOption "onceLifetime", 3600` keeps answers
  an hour (a minute at least, thirty days at most). After that the key
  is a new key.
- **A request that died says so.** When the server stopped under the
  handler, later calls with the key are answered `once_unfinished`:
  whether the order was placed is not known, and nothing is run again.
  Look, and send what is still wanted under a new key.
- **A sign-in is not given twice.** The answer of a handler that signed
  someone in or out is not kept, and neither is one longer than 256 KB:
  a second call is told `once_done`, and nothing is run.
- **Nothing is run where nothing can be kept.** Without a state folder
  that can be written to, a call with a key for such a handler is
  refused, and the log says why.

A handler not named with `remoteOnce` runs every time, key or no key,
as it did before there were keys.

The key covers the handler's run on this server. What the handler asks
of another service is done once only when that service is told as
well: `remoteCallKey()` gives the handler a text that stands for the
key and its caller (64 letters and digits, the same every time the
call comes), to hand on to a service that takes such a key itself:

    put remoteCallKey() into tOptions["headers"]["Idempotency-Key"]

`remoteTidy` clears the kept answers whose time is over, and a user who
is removed takes theirs along.

## Several calls in one request

A screen that needs five things when it opens can ask for them in one
request, and wait once. In a stack:

    remoteBatchAdd "account"
    remoteBatchAdd "savedQuotes", 10
    remoteBatchAdd "priceLadder"
    put remoteBatchSend() into tAnswers
    if tAnswers[1]["ok"] then put tAnswers[1]["value"] into tAccount

(`tAnswers[2]["code"]` and `["message"]` say why a call failed;
`remoteBatchAddOnce` adds a call under a key.) In a web page:

    const [account, quotes] = await remote.batch([['account'], ['savedQuotes', 10]]);
    if (account.status === 'fulfilled') show(account.value);
    else say(account.reason.message);

The page of the server needs nothing for it. What the library sees to:

- **Each call is answered as it would be alone.** In its order, with
  its own result, refusal or error; one that fails holds up none of the
  others. They run one after another.
- **Each goes through everything one call does.** Its sign-in, its
  role, its parameters, its limits: each call counts as a call.
- **Ten at most**, or what the page says:
  `remoteSetOption "batchCalls", 25` (fifty at most; `0` takes none,
  and such a request is refused as it was before there were any). A
  request with more is refused whole, and nothing of it is run.
- **After a sign-in or a sign-out the rest are not run** (`not_run`):
  they were sent by who was calling before. Send them again.
- **It is not all or nothing.** A call that fails undoes nothing of the
  calls before it.

The web server's time limit is for the whole request: several slow
calls are better sent apart.

## Webhooks: when another service calls you

A payment provider tells your server that a payment went through, a
code host that something was pushed, a mail service that a letter came
back. Such a request is no call of a client: it comes with no session,
in the service's own shape, and what says that it is the service's is
a signature made with a secret that only the service and your server
have. It gets a page of its own, beside the page that clients call:

    <?lc
    start using stack "../private/jsoncodec.livecodescript"
    start using stack "../private/beyond-remote-server.livecodescript"
    remoteApp "../private/shop-app.livecodescript"
    remoteServeHook "paymentEvent", "payments-hook", "stripe"
    ?>

`paymentEvent` is a handler of the application script, `payments-hook`
the name of the secret the service showed you when you gave it the
page's address (`remote_kit.py secret --name payments-hook` keeps it),
and `stripe` how the service signs. The handler is given the event:

    on paymentEvent pEvent
       if pEvent["json"]["type"] is "payment_intent.succeeded" then
          remoteStorePut "paid", pEvent["json"]["data"]["object"]["id"], the seconds
       end if
    end paymentEvent

`pEvent` is an array: `json` (the body's value, when the service says
it is JSON and it is), `form` (its fields, when it is a web form's),
`text`, `body` (the bytes as they came), `headers` (an array, each name
in small letters), `id` (the delivery's id, where it has one),
`timestamp` (the time that was signed, where one was) and `scheme`. Do
not expose the handler to clients with `remoteExpose`: a client could
then tell it of a payment.

How a service signs is the third parameter:

- **`stripe`**, for Stripe: the `Stripe-Signature` header, the time
  signed with the body, no older than five minutes. The event's own
  `id` is the delivery's.
- **`github`**, for GitHub: the `X-Hub-Signature-256` header, the body
  signed. `X-GitHub-Delivery` is the delivery's id.
- **`standard`**, for the many services that follow Standard Webhooks
  (their secrets begin `whsec_`): the `webhook-id`,
  `webhook-timestamp` and `webhook-signature` headers, the id and the
  time signed with the body, no older than five minutes.
- **`hmac`**, for any other service that signs with HMAC-SHA256: a
  fourth parameter says how, below.
- **`token`**, for a service that signs nothing and sends a secret of
  your choosing in a header (GitLab's `X-Gitlab-Token`, Telegram's
  `X-Telegram-Bot-Api-Secret-Token`): a fourth parameter names the
  header.

For `hmac`, an array says where the signature is and what was signed.
A shop that sends the body's signature in base64, and the delivery's
id in a header beside it:

    put "X-Shopify-Hmac-Sha256" into tHow["header"]
    put "base64" into tHow["encoding"]
    put "X-Shopify-Webhook-Id" into tHow["idHeader"]
    remoteServeHook "orderEvent", "shop-hook", "hmac", tHow

The options: `header` (it must be given), `encoding` (`hex` until
said, or `base64`), `prefix` (what stands before the signature in the
header, such as `sha256=`), `signed` (what was signed, where that is
more than the body: a text with `{body}` in it once, and `{timestamp}`,
`{id}` and `{url}` where they belong, as Slack's
`v0:{timestamp}:{body}`), `timestampHeader` and `idHeader` (the headers
the time and the id come in), `idField` (the id's place in a JSON body:
`id`, or `event.id`), `url` (the page's address as the service knows
it, for `{url}`), `secretEncoding` (`base64` or `hex`, when the secret
is written so and its bytes are the key) and `tolerance` (the seconds
a signed time may be old: 300). The `token` scheme takes `header`, and
`idHeader` or `idField`; `stripe` and `standard` take `tolerance`.

What the library sees to:

- **A request that is not signed right runs nothing.** It is answered
  401 (`bad_signature`), and nothing of it is looked at before the
  signature is: not its JSON, not its id. Who sent it is told no more
  than that. Why is in the log (no such header, a signature the secret
  does not make, a time too old), for whoever sets the service up.
  Signatures are compared in a time that tells nothing of them.
- **A signed time must be near the server's.** Where the scheme signs
  the time, a delivery that someone kept cannot be sent again later.
- **A delivery is handled once.** A service sends a delivery again
  when it is not sure that it arrived, and now and then twice anyway.
  One that has an id and was handled is answered as it was, and the
  handler is not run again, for a day (the `onceLifetime` option). Two
  that come at the same moment run it once. In the handler,
  `remoteCallKey()` is a text that stands for the delivery, to give on
  to a service that takes an idempotency key. A delivery with no id is
  handled each time it comes. It needs the state folder; without one a
  delivery with an id is answered 500 and not handled.
- **A delivery whose handler failed is handled when it comes again.**
  An error answers 500 and `remoteFail` 422, nothing is kept, and the
  service sends the delivery again, as services do for any answer that
  is not a 2xx; the error is in the log. A request that died under its
  handler is taken over when the delivery next comes after five
  minutes; until then it is answered 409.
- **The answer is a plain "handled"** (`{"v":1,"ok":true}`, status 200)
  for a handler written with `on`. A service that wants an answer of
  its own, as Slack wants its challenge back, gets it from a handler
  written as a `function`: an array it returns is the answer as JSON,
  a text is the answer as text. End such a function with a `return`:
  without one the engine leaves in its place what the last handler it
  called returned.
- **Nobody is signed in.** `remoteUser()` is empty and `remoteSignIn`
  throws, whatever cookie came along. Whose the event is, the handler
  reads in the event.
- **Two secrets while one is changed for another.**
  `"payments-hook, payments-hook-new"` takes a delivery signed with
  either. The secret is never in an answer: one that holds it is not
  sent.
- **The page is held to what any page is.** `rateLimit` counts its
  requests and `maxRequestBytes` bounds them; only POST is taken. A
  page that is written wrong (a scheme, an option, a handler or a
  secret there is not) answers 500 and runs nothing, and the log says
  what to put right.
- **`check` reads the page too.** It reports a webhook's handler that
  a page also exposes to clients, and warns of a secret the deployment
  does not have yet (`deploy` never copies one: set it on the server)
  and of a handler written as a function that never says `return`.

Try a handler out before the service is pointed at it:

    python3 tools/remote/remote_kit.py hook http://127.0.0.1:8088/payments.lc \
        --kit ~/my-deployment --secret payments-hook --scheme stripe

sends a small event signed with the deployment's secret, as the
service would, and prints the answer. `--body FILE` sends an event you
saved from the service's own pages, and the same `--id` given twice
shows a delivery handled once.

A service waits a few seconds for the answer and then gives up: do
what must be done in the handler (note the payment) and leave long
work to a job. To sign something of your own (a link that runs out, a
request to a service that wants one signed),
`remoteHmac(tData, tKey)` gives the HMAC-SHA256 as hex, and as
`"base64"` or `"bytes"` with a third parameter. A service that signs
with a public key (PayPal, Discord) or with another digest cannot be
checked this way yet.

## A note in the log

A webhook's handler has nobody to tell when something is odd, and a
handler that says "The payment could not be started" to its caller
knows more than it says. The rest goes to the server's log, where the
library's own lines go (standard error, which a web server writes to
its error log, or the `logFile` option):

    remoteLog "the provider made no checkout for order" && tOrder["id"] & ": status" && tAnswer["status"]

- **One line, which says which call wrote it.** Returns in the text
  become ` / ` and other control characters spaces, and a text longer
  than 2000 characters is cut, so that nothing a caller sent can write
  what looks like another line of the log.
- **A secret is not written.** A text that holds the value of a secret
  the request asked for is left out, and the line says which secret it
  was. The same net as under an answer, with the same holes.
- **Write what puts something right.** The log is read by whoever runs
  the server: an order's id, a status, the other service's own
  sentence. What a user typed that nobody should keep (a password, a
  card's number) does not belong in it.

## Taking payments: the shop sample

Money is where the pieces above meet: the provider's key is a secret,
the provider is asked with `remoteFetch`, an order is a call that must
not happen twice, and "it was paid" arrives as a webhook. The sample
`sample/shop` in the kit's source is a small shop that does it with
Stripe's Checkout, where the customer pays on a page of the provider's
and no card number comes near your server:

1. The page sends what the customer picked (`startOrder`). **The
   prices are the server's**: nothing a client says about money is
   believed. The order is kept, and the provider is asked for a
   checkout of that sum.
2. The customer pays on the provider's page, or does not.
3. The provider tells the server with a signed request, the webhook
   (`payment-hook.lc`, which runs `paymentEvent`). **That request, and
   nothing a browser says, marks the order paid**: a browser can be
   closed before it comes back, and can be made to say anything.
4. The customer comes back to the shop's page, which asks the server
   how the order stands (`orderStatus`).

Try it with no account anywhere. The kit has a stand-in for the
provider, which makes the checkouts and sends the signed events as
Stripe's documentation describes them, takes no card and moves no
money:

    python3 tools/remote/remote_kit.py deploy --app tools/remote/sample/shop --out ~/shop-try \
        --with /opt/oxt-beyond/Extensions/org.openxtalk.library.curl
    python3 tools/remote/remote_kit.py secret --kit ~/shop-try --name payments-key
    python3 tools/remote/remote_kit.py secret --kit ~/shop-try --name payments-hook
    python3 tools/remote/remote_kit.py serve --kit ~/shop-try --engine /path/to/oxt-beyond-server
    python3 tools/remote/remote_kit.py provider --kit ~/shop-try --hook http://127.0.0.1:8088/payment-hook.lc

(For the stand-in the two secrets are any text of your own; the last
two commands each keep running, in a terminal of their own.) `provider`
prints two lines, `site:` and `provider:`; write them into
`~/shop-try/private/shop-settings.txt` and open
`http://127.0.0.1:8088/`. The stand-in's page has a button for each
thing that can happen to a checkout: paid, paid by a transfer that
arrives later (and then does or does not), left, expired.

What its script (`private/shop-app.livecodescript`) does that is worth
copying:

- **The sum is checked twice.** It is worked out from the server's
  prices when the order is made, and compared again when the provider
  says "paid": an order is marked paid only for the sum and the
  currency it was made for, and only by the checkout it was made with.
- **Paid is one step, handing over another.** The order is written
  down as paid, then fulfilled, then written down as fulfilled. A
  request that dies in between leaves an order that the next look at
  it finishes, so fulfilling must be safe to do twice (the sample
  writes one record under the order's id).
- **One at a time.** Whatever changes an order holds the orders' lock
  (`remoteStoreLock`), reads the order, decides and writes. A provider
  sends two events at once, and the customer's page asks in the same
  moment.
- **A paid order stays paid**, whatever arrives after it, and an event
  for an order the shop does not have, or of a kind it has no use for,
  is taken and noted (`remoteLog`) so that the provider stops sending
  it.
- **The customer does not wait for the webhook.** While a payment is
  awaited, `orderStatus` asks the provider itself, at most every three
  seconds for an order, and takes the answer by the same rules as an
  event.
- **One press, one order, one checkout.** `startOrder` is a
  `remoteOnce` call, the page sends it with `callOnce`, and the key
  goes on to the provider as its `Idempotency-Key`.
- **When the provider cannot be asked**, the customer reads "nothing
  was charged, try again", the order is kept as failed, and the
  provider's own words are in the log, without the key.

With Stripe: put your test key (`sk_test_...`) in `payments-key`, give
Stripe the address of `payment-hook.lc` as a webhook endpoint for the
events `checkout.session.completed`,
`checkout.session.async_payment_succeeded`,
`checkout.session.async_payment_failed` and `checkout.session.expired`,
put the signing secret it shows (`whsec_...`) in `payments-hook`, and
leave the `provider:` line out of `shop-settings.txt` (`site:` is the
address of the shop's page, which must be one Stripe can send a browser
back to; `currency:` is `eur` until said). **The sample was written
from Stripe's documentation as it stood in December 2026 and has been
run against the kit's stand-in, not against Stripe.** Run it in
Stripe's test mode before you trust it with money, and read Stripe's
own page on fulfilling orders. It leaves out, to stay short: refunds,
stock that runs out, users (an order is found by its id alone, which
is long and made by chance), taxes, postage and a letter to the
customer.

Another provider that works the same way (a checkout page of its own,
then a signed webhook) fits the same script: its address, the fields of
the request that makes a checkout, the names of its events, and the
scheme `remoteServeHook` checks its signature by.

## Deploy to Server

Choose **File > Deploy to Server (Experimental)...** in the IDE. That
is the **Deploy to Server** window, and it comes with the kit it needs.

The kit is a folder: the server library, the web client, settings for
Apache, nginx, Caddy and IIS, a Dockerfile, a sample, and the window itself,
`ide/remote-deploy.livecodescript`. The IDE carries one, in the
`Toolset/remote-kit` folder of the program, and each nightly build has
it as a zip of its own (`OXT-Beyond-<version>-remote-kit.zip`). The
window opened from the menu fills in the IDE's kit; a window opened
from another kit fills in that one.

That stack is a script-only stack, so File > Open Stack shows its script
and not its window. To open the window of a kit you unzipped, use the
Message Box:

    go stack "/path/to/kit/ide/remote-deploy.livecodescript"

The kit's sample stack and the screen player open the same way.

1. Choose your application script, or press **New...** to start one
   (see below). The window lists its handlers.
2. Click a handler to say who may call it: nobody, anyone, or
   signed-in users only. A new handler starts as "not callable".
   **Role...** keeps a handler for signed-in users with a role, such
   as `admin`.
3. **Takes...** says what a handler takes, a parameter at a time with
   semicolons between them (`integer 1 100; text 2000; optional
   boolean`), or `none`. The server then refuses any other call
   (`bad_params`) before your handler runs. The window checks what you
   type against what the server library takes.
4. Name the handlers to limit as sign-ins, if there are any, with
   commas (`signIn,signUp`): five tries in five minutes from one
   address, each.
5. Choose an empty folder and press **Deploy**.

What you chose for a script is kept, in your own settings folder and
never beside the script, and is back the next time you open it.

The folder then holds the deployment:

- `site/` is what the web server serves: the page that clients call
  and `beyond-remote.js`.
- `private/` is what it must never serve: your script, the libraries,
  and `state/`, where sessions and counts are kept. Give `state/` to
  the web server's user alone.
- `webserver/` has the settings for Apache, nginx, Caddy and IIS
  (`iis-web.config`, which goes into `site\` as `web.config`; its first
  lines say what the server needs once), and the Dockerfile.

The copy of your script in `private/` is marked as server-only, so the
Standalone Builder will not build it into an app; nothing is written
when anything is wrong.

The window carries no extensions and keeps no secrets yet. Add them to
the folder it wrote with the kit's tool (see "Extensions" and
"Secrets" above):

    python3 remote_kit.py extension --kit FOLDER --from EXTENSION-FOLDER
    python3 remote_kit.py secret --kit FOLDER --name NAME

### Publishing with a way back

On a server of your own (Linux or macOS), the kit's `remote_kit.py
publish --app FOLDER --to /srv/my-app` keeps each version you put up as
a release beside the others, and `remote_kit.py rollback --to
/srv/my-app` goes back to the one before. The web server serves
`/srv/my-app/current/site`; `current` is moved from one release to the
next in one rename, so no request is answered by a mix of two. Every
release shares one state folder and one secrets file, so users, stores
and databases stay as they were. With `--probe` and the page's address,
a release that answers wrong, or cannot be reached, is not left
current. Files go back and
data does not: take a backup before publishing a release that changes
a database's tables.

### A site you have already

A back end does not need a site, or a virtual host, of its own. Its
page can be in any folder of a site that runs `.lc` pages with
OXT-Beyond Server, under any name that ends in `.lc`, and a site can
have as many as you like. Where the site runs `.lc` pages already, there
is nothing to set up in the web server:

1. **Deploy** into an empty folder on your computer, as above.
2. Upload what is in its `private/` to a new folder beside the document
   root, `private/getdata/` say, and let the web server's user write in
   the `state` folder there.
3. Upload `remote.lc` from its `site/` to a folder of the site,
   `getdata/` say, and change the paths in it (the first point below).
4. Open the page's address in a browser. `Calls are sent with POST.`
   means that it works, and `remoteConnect` takes the same address.

So a site with two back ends has:

    DocumentRoot/getdata/remote.lc
    DocumentRoot/stock/remote.lc
    private/getdata/     (beside the document root, not in it)
    private/stock/

- **The paths in a page start from the page's own folder.** One folder
  down, a page says `../../private/getdata/` where the page of a site of
  its own says `../private/`, in all three places: the two
  `start using` lines and `remoteApp`. A whole path from `/` works too.
- **`private` stays outside the document root**, wherever the page is.
  The library refuses to run an application script that is inside it (a
  call then fails as `internal`, and the server's log says why).
- **Give each back end a private folder of its own**, with its own copy
  of the two libraries. Its users, sessions and stores are in `state`
  beside its script, and two back ends that share the folder share them
  all. The web server's user must be able to write in `state`.
- A web page that calls one of several back ends on a site needs a
  session cookie of its own: `set the sessionCookieName to
  "GETDATASESSION"` in the page, before `remoteServe`, with another name
  in each. A stack keeps the cookies of each connection apart.
- The engine must not answer by its own address: asked for that way, it
  prints any file of the site. Where it is a file in a `cgi-bin` you
  share with other programs, an `.htaccess` there that names it is
  enough, if the host allows the setting:

        <Files "oxt-beyond-server">
            Require env REDIRECT_STATUS
        </Files>

- **Some servers run a program only when its name ends in `.cgi`**:
  Apache as it comes on a Mac, and shared Linux hosts such as DreamHost,
  where it has to be in the site's `cgi-bin` folder as well. Rename the
  engine there, to `oxt-beyond-server.cgi` say, leave the files and
  folders that came with it beside it, and use the new name wherever the
  web server's settings name the engine, in the `<Files>` lines above
  too.
- **A service in front of the site**, such as Cloudflare, can answer in
  the back end's place, with a page that checks for a browser. A stack
  cannot pass that check, so its calls fail while the page opens in a
  browser. Add a rule in the service's settings that leaves the page's
  address out of the check, and out of its cache.

`beyond-remote.js` is for web pages alone. A back end that only stacks
call does not need it.

### A shared host, with `.htaccess` alone

On a shared host (cPanel and the like, on Apache or LiteSpeed) the web
server's own settings are not yours to change, so the settings files
in `webserver/` cannot be used. A `.htaccess` file is enough. The kit's
tool lays a deployment out for such a host:

    python3 remote_kit.py shared --kit FOLDER --out NEW-FOLDER \
        --web-path /app \
        --private-path /home/you/beyond-remote/app \
        --engine-path /home/you/oxt-beyond-server

It writes `web/` for your web folder, `outside-web/` for a folder
outside it, and `SHARED-HOSTING.txt` with the steps and your paths in
them. It uploads nothing.

- **The engine is yours to bring.** Unzip OXT-Beyond Server into a
  folder of your home folder; the host does not have to offer it, and
  an engine the host has installed is not used. What the host must
  allow is a CGI program started from `.htaccess`. Beyond Remote is
  made for and checked on OXT-Beyond Server; it is not checked on
  LiveCode Community Server 9.6.3 or any other engine.
- `web/` has your pages, the web client, a `.htaccess` and `lc.cgi`: a
  few lines of shell that start the engine for your `.lc` pages, by
  name, and answer "Not found" to every other address.
- **`.htaccess` is easy to leave behind.** A name that starts with a
  dot is hidden by the Finder, most file managers and many FTP
  programs, so a folder can look complete without it. Show hidden
  files before you upload `web/` (in the Finder, Command-Shift-period;
  in cPanel's File Manager, Settings, "Show Hidden Files"), and check
  that `.htaccess` arrived. Without it the host does not send your
  `.lc` pages to `lc.cgi`, so they do not run, and `probe` says how far
  a request gets. The file is not shipped under another name to be
  renamed on the server: a folder where the other name was kept would
  have none of its rules, and the host would hand that file to anyone
  who asks for it.
- The `.lc` pages and everything private go to `outside-web/`, so
  nothing in the web folder is a page or a script.
- A host whose C library is older than the engine needs can still run
  it: `SHARED-HOSTING.txt` says where to put a newer set beside the
  engine. The host's own libraries are not touched.
- **When the page answers with the host's error page (status 500)**,
  run `remote_kit.py probe` on its address. `lc.cgi` says in a line
  what is not in its place (the engine, its mode, a C library the
  engine needs, the page), and the probe shows the line, or says that
  `lc.cgi` itself is not run (its mode must be 755, with Unix line
  ends) or that the host refuses a line of `.htaccess`.
  `SHARED-HOSTING.txt` has the list.

The demos at openxtalk.org/remote/ run this way, on a shared host with
LiteSpeed. Look at the result from outside with `remote_kit.py probe`.

### Starting a new application

**New...** writes a new application that works as it is, in two files:
the script that stays on the server, and beside it
(`name-client.livecodescript`) a stack that calls it. **Simple** has two
handlers anyone may call. **With accounts** has sign-up (the first user
is the admin), sign-in and sign-out, notes that each user alone can
read, and a list of the users for the admin. Its handlers are chosen
for you, with what each takes and sign-up and sign-in limited: press
**Deploy**, then **Try it here...**, then open the client stack and give
it the address the Try Out window shows. Both scripts are short and
meant to be read and changed. A file that is there is never written
over.

### Try it on this computer

**Try it here...** opens the Try Out window on the folder just written.
Choose the server engine (`oxt-beyond-server`, from the OXT-Beyond
Server zip for your computer; `livecode-community-server` in a zip from
before that name) and press **Start**: the kit's
try-out server runs the deployment on a free port that only this
computer can reach. It needs Python 3. Then type a handler's name and
its parameters, separated by commas, and press **Call**: the answer, or
the error the server gave, shows below, and the log shows what the
server and the engine said. A handler you did not choose is refused,
as it would be on the server. **Stop**, or closing the window, ends
the server. **Open in browser** opens the site's page, when it has one.
**Recent calls...** makes one of the last calls again, or copies the
last one as a line of script for your stack
(`put remoteCall("quoteFor", 250, "gold") into tAnswer`). A list or a
dictionary that comes back is shown a value a line.

### Users without code

**Users...** in the Try Out window opens the Users window on the same
folder: the accounts the server library keeps for it. It lists them
with their roles, adds one (the password is asked for twice, and only
what `remotePasswordHash` makes of it is kept), gives one other roles
or another password, and disables, enables or removes one. It is the
way to make the first admin before the folder goes to the server. The
work is done by the deployment's own copy of the library, so what it
writes is what that server reads.

## Calling from a stack

The Remote Client library is loaded in the IDE. A standalone gets it
when **Search for required inclusions** is chosen in the Inclusions pane
of the Standalone Application Settings and a script of the stack calls
`remoteConnect`. If you select the inclusions yourself, tick **Remote
Client Library**. What it needs goes in with it either way: **JSON Codec
Library**, and on the desktop the Internet and the SSL & Encryption
libraries. The curlxt library is not needed.

    remoteConnect "https://example.org/app/remote.lc"

    put remoteCall("quoteFor", 250, "gold") into tQuote
    if remoteError() is not empty then
       answer remoteErrorMessage()
    end if

`remoteCall` waits for the answer. For a window that must stay alive
during a slow call, `remoteCallAsync` sends a message with the answer
instead:

    remoteCallAsync "quoteFor", "quoteCame", the long id of me, 250, "gold"

    on quoteCame pId, pValue, pError, pMessage
       if pError is not empty then
          put pMessage into field "status"
       else
          put pValue["total"] into field "total"
       end if
    end quoteCame

The library keeps the session, so a call to a sign-in handler signs
the stack in for the calls that follow. On a phone or a desktop,
`remoteConnect` with `"token"` as its second parameter uses a sign-in
token instead of a cookie; `remoteSignInToken()` gives it to keep
between runs, and `remoteSetSignInToken` gives it back. A token lasts
thirty days from its sign-in; with `remoteSetOption "tokenRenew", true`
on the server's page it lasts on while the app is used.

A call is never led on by a redirect: an address that answers with one
fails the call with the error `redirect`, and the sign-in token is not
sent to where the redirect leads. Connect to the `https://` address
itself. (So in a desktop app; a phone's own networking follows
redirects by its own rules.)

Stacks open in one engine share one connection unless one names its
own: `remoteConnect tUrl, "token", "shop"` makes the connection "shop",
and `remoteUseConnection "shop"` chooses it again before that stack's
calls, so another stack calling another server does not take them.

`remoteSetTimeout 30` lets a call wait 30 seconds for a silent server
before it fails with the error `timeout`. `remoteSetRetries 2, 500,
"quoteFor"` sends a call that got no answer at all again, up to twice;
name only calls that do no harm when they run twice, or whose handlers
the server's page names with `remoteOnce` (see "Calls that must not
happen twice"). Neither is set unless you set it.

The same stack works as an HTML5 standalone, served from the same site
as the page it calls. The browser keeps the session there.

Each handler has an entry in the Dictionary, under **Remote Client
Library**.

### When a call fails

`remoteError()` is a short code, empty when the call worked, and
`remoteErrorMessage()` what to tell the user. While you set a server
up, `put remoteError() && remoteErrorMessage()` straight after a call
says where to look:

- `network`: no web server answered, so your page did not run. The
  words in brackets say more: `no answer from` and an address (nothing
  listens at that address and port, or the connection was closed),
  or a certificate the computer does not trust (one you made yourself
  for `https://localhost`, say).
- `timeout`: it was reached, and said nothing in the time
  `remoteSetTimeout` allows.
- `bad_answer`: something answered that is not Beyond Remote. The
  address is wrong (a 404), the server does not run `.lc` pages in that
  folder, a service in front of the site answered with a page of its own
  (a 403 from Cloudflare, say; see "A site you have already"), or the
  page stopped with an error (a 500, often a wrong path in a `start
  using` line; the web server's error log names the line).
  `put remoteErrorInfo()["answer"]` shows what came, as the server sent
  it (its first 2000 characters), and `put remoteErrorInfo()["status"]`
  its HTTP status. In an Android app and on a web page an HTTP error is
  `network` instead, with no `answer`: the `status` and the words in
  brackets say which it was (`403 Forbidden`).
- `redirect`: connect to the address it leads to.
- `no_such_call`: the page does not name the handler in `remoteExpose`.
- `internal`: the page ran and the call could not be completed. The
  web server's error log has the reason, beside the reference that
  `remoteErrorInfo()` gives as `ref`.

Opening the page's address in a browser is a quick test: a page that
works answers `Calls are sent with POST.`

## An app for a phone

The Notes sample has a second front end beside its web page:
`sample/notes/client/notes-pocket.livecodescript`, a stack the shape of
a phone that uses the same accounts and the same notes. It runs as it
is on a desktop, and builds for Android or iOS with the Internet
library, JSON Codec and the Beyond Remote Client included. A deployment
of the sample has it in its `client` folder with the two libraries
beside it:

```
python3 tools/remote/remote_kit.py deploy --app tools/remote/sample/notes --out ~/notes-try
python3 tools/remote/remote_kit.py serve --kit ~/notes-try --engine /path/to/oxt-beyond-server
```

```
go stack "/home/you/notes-try/client/notes-pocket.livecodescript"
```

It does three things an app on a phone needs and a page in a browser
does not, each in a few lines that are worth copying:

- **It stays signed in.** The connection is in the mode `"token"`
  (`remoteConnect tServer, "token", "NotesPocket"`). The app keeps
  `remoteSignInToken()` in a file of its own and gives it back with
  `remoteSetSignInToken` at its next start. No password is ever kept,
  and a token is never sent to any server but the one that gave it.
- **It works with no network.** The notes last fetched are kept and
  shown. A note written with no network waits in the app and is sent,
  oldest first, when Sync next reaches the server. A waiting note
  leaves the queue only on the server's own answer, so none is lost and
  none is sent twice.
- **It never waits.** Every call is `remoteCallAsync`, so the window
  stays alive while an answer is on its way, and an error of the network
  (`network`, `timeout`) is told apart from an answer of the server's.

None of the application is in it: who may sign up, how many notes a
user may keep and who may read them are decided by the script on the
server, as for the web page.

## Calling from a web page

    <script src="beyond-remote.js"></script>
    <script>
    const remote = BeyondRemote.connect('remote.lc');
    remote.call('quoteFor', 250, 'gold').then(function (quote) {
      document.querySelector('#total').textContent = quote.total;
    }).catch(function (error) {
      document.querySelector('#status').textContent = error.message;
    });
    </script>

`beyond-remote.js` is one file for a `<script>` element. The kit's
`web-client` folder has the same as an ES module, `beyond-remote.mjs`,
the TypeScript types of both and a `package.json`, for a project that
has a bundler. Its own README says more.

    import { connect, RemoteError } from './beyond-remote/beyond-remote.mjs';
    const remote = connect('/remote.lc');

A page that the server's own site serves is signed in by the session
cookie, which no script can read, and needs nothing more. Where a
cookie does not serve (a page of another site, for which browsers keep
fewer and fewer cookies; a browser extension; a worker; node), the
client signs in for a token, as a stack does:

    const remote = BeyondRemote.connect('https://api.example.org/remote.lc', {
      mode: 'token',
      token: sessionStorage.getItem('signIn'),          // one kept from before, or null
      onToken: function (token) {                       // the new one, or null once it is over
        if (token) sessionStorage.setItem('signIn', token);
        else sessionStorage.removeItem('signIn');
      }
    });

The answer to a sign-in brings the token. The connection keeps it,
sends it with each call and sends no cookie, and calls `onToken`
whenever it changes. Nothing changes in the application script for it:
a handler that calls `remoteSignIn` gives a token to a client that asks
for one. A page of another site must be listed by the server
(`remoteSetOption "allowedOrigins", "https://app.example.com"`).

- **A token is the sign-in.** Whatever script can read it is signed in
  as its user: the cookie is kept from every script, and a token cannot
  be. On a page of the server's own site stay with the cookie.
- **It is never sent on.** In token mode a call to an address that
  answers with a redirect fails with the code `redirect`, and nothing
  goes to where the redirect leads.
- **A token the server no longer knows is forgotten.** After a call
  answered `sign_in`, `onToken` is called with `null`.

## An application with no front end of its own

The kit also has a **screen player**,
`client/beyond-remote-player.livecodescript`. It is one open stack,
the same for every application. Give it the address of a server's
page, and it asks the server for a screen, draws it, and sends what
the user entered back when a button is pressed. Your users then
receive nothing that is yours: the player is the whole front end.

A handler of the back end returns a screen as an array:

    function screenStart
       local tScreen
       put 1 into tScreen["screens"]
       put "Order" into tScreen["title"]
       put "field" into tScreen["controls"][1]["type"]
       put "quantity" into tScreen["controls"][1]["name"]
       put "Quantity" into tScreen["controls"][1]["label"]
       put "label" into tScreen["controls"][2]["type"]
       put "total" into tScreen["controls"][2]["name"]
       put "button" into tScreen["controls"][3]["type"]
       put "quote" into tScreen["controls"][3]["name"]
       put "Quote" into tScreen["controls"][3]["text"]
       put "screenQuote" into tScreen["controls"][3]["call"]
       return tScreen
    end screenStart

    function screenQuote pValues
       local tAnswer
       put 1 into tAnswer["screens"]
       put "Total:" && myPrice(pValues["quantity"]) into tAnswer["set"]["total"]
       return tAnswer
    end screenQuote

The kinds of control are heading, label, field, area, password,
checkbox, list and button, and in the player of this release also
radio (one of a few choices), table (columns and rows; the user can
choose a row) and image (a PNG, JPEG or GIF in base64). A pressed button
calls the handler it names with the values of the screen's fields,
lists, checkboxes, radio controls and tables, by name. The answer
either replaces the screen (`controls`), changes some of its controls
(`set`), or shows a line (`message`). An input control can have a
`hint` and an `error` under it, and an answer with `errors` (name: what
is wrong) puts errors under the controls named and keeps what the user
entered. An older player refuses a screen with the newer kinds whole.

What the server sends is data, never script, and the player runs
nothing it is sent. A screen with anything the player does not know is
refused whole. The sample `sample/screens` in the kit's source is a
whole application made this way.

The same screens play in any web browser, with nothing to download:
`web-client/beyond-screens.js` in the kit is the screen player for a
web page, beside the web client, and `beyond-screens.css` its look.
The screens sample has its page, `play.html`:

    <link rel="stylesheet" href="beyond-screens.css">
    <div id="app"></div>
    <script src="beyond-remote.js"></script>
    <script src="beyond-screens.js"></script>
    <script>
      BeyondScreens.play(document.getElementById('app'), BeyondRemote.connect('remote.lc'), 'screenStart');
    </script>

It keeps the stack player's rules: every text is shown as text, never
as HTML; a picture must be a PNG, JPEG or GIF; a screen it does not
understand is refused whole, in the same words. A password is typed
into a password box of the page, where the stack player asks for it in
a dialog.

The library also makes screens for you, in a few lines:

    function screenOrder
       local tScreen
       put remoteScreen("Order") into tScreen
       remoteScreenAdd tScreen, "field", "quantity", empty, "Quantity", 250
       remoteScreenSet tScreen, "quantity", "hint", "From 1 to 10,000."
       remoteScreenButton tScreen, "quote", "Quote", "screenQuote"
       return remoteScreenAnswer(tScreen)
    end screenOrder

`remoteScreenAdd` adds a control (its kind, name, text, label and
value), `remoteScreenButton` a button that calls a handler,
`remoteScreenChoices` gives a list or radio control its choices,
`remoteScreenTable` adds a table, `remoteScreenSet` sets a control's
hint or error, and `remoteScreenSay` answers with a line alone.
`remoteScreenAnswer` writes every text as text, so that "007" or
"12.50" is never taken for a number.

## Starters: four small applications to begin from

Beside the samples, the kit's source has four starters to copy and
change:

- `sample/quiz`, a classroom quiz whose answers stay on the server:
  the students get the screen player and nothing else, and the marks
  are worked out on the server.
- `sample/scores`, high scores and saved games: a score is taken only
  for a game the server saw start, and no higher than its time allows.
- `sample/keyproxy`, a paid service (Claude, through Anthropic's
  Messages API) asked with a key that stays on the server, for users
  who are signed in, each with a share a day. It was written from the
  service's documentation as it stood in December 2026 and run against
  a stand-in, not against the service: try it yourself before you give
  it to users.
- `sample/contact`, a contact form and a survey, whose messages are
  kept and mailed to the site's owner alone, with no puzzle for the
  person who writes: a message is taken only from an address the form
  was shown to a moment before.

## Checking a deployment

The kit's tool, `remote_kit.py`, needs Python 3 and nothing else.

    python3 remote_kit.py check --kit FOLDER

looks through a deployment on your computer: a script in the folder
the web server serves, a line of a private script copied into a file
that is given out, a file an editor left behind, an extension that a
script asks for and the folder does not carry, a secret where a
client could read it.

    python3 remote_kit.py serve --kit FOLDER --engine SERVER-ENGINE

serves it on your own computer, to try it before it goes anywhere.

    python3 remote_kit.py shared --kit FOLDER --out NEW-FOLDER --web-path /app --private-path /home/you/beyond-remote/app --engine-path /home/you/oxt-beyond-server

lays it out for a shared host, where you have a web folder and a home
folder and cannot change the web server's settings: what goes into the
web folder, what goes outside it, and a text file with the steps. The
kit's README says more under "A shared host".

    python3 remote_kit.py probe https://example.org/app/remote.lc

looks at the running deployment from outside, as anyone on the network
can: that the page answers as it should, and that no private file, no
script and no folder listing is handed out. It signs nobody in and
changes nothing. Run it after every change to the web server's
settings.

## What to keep in mind

- The server is yours to keep safe and up to date. What Beyond Remote
  checks is that the kit does not give your script away; it cannot
  check the machine it runs on.
- Every call starts the engine as a process of its own. That costs a
  few hundredths of a second a call: plenty for forms and business
  rules, too slow for a game's every frame.
- Treat every parameter as written by a stranger. A handler that may
  be called by anyone will be.
- The front end shows what the back end returns. Return the answer,
  not the data it was worked out from.
