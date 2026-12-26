# Beyond Remote (experimental)

Programs whose logic stays on the server. The application's script runs
on OXT-Beyond Server and is never given to anybody; the front end (a web
page, a stack, an app made with another tool) only calls the handlers the
server names, over HTTPS.

**Experimental.** This lives in the experimental repository and is in
no OXT-Beyond release yet: the Experimental IDE carries it, and each
nightly has the kit as a zip ("Without a checkout" says where). Names,
the protocol and the files' places may all change. [PLAN.md](PLAN.md)
says what is done, what is not, and what must be tested before any of
it goes to OXT-Beyond's main branch.

**Not legal advice.** The notes on licences below are an engineer's
reading of the GPL. PLAN.md lists what a lawyer should confirm.

## What it is

```
tools/remote/
  server/beyond-remote-server.livecodescript   the server library
  client/beyond-remote.js                      the client for web pages (MIT); beside it the same as an
                                               ES module, their TypeScript types and a package.json
  python-client/beyond_remote.py               the client for Python programs (MIT)
  (extensions/script-libraries/remoteclient/   the client for stacks (GPL), a script library built into
                                               the IDE; a deployment's copy is client/beyond-remote-client.livecodescript)
  sample/quote/                                a sample: site/ and private/
  sample/screens/                              a second sample, with no front end of its own
  sample/notes/, sample/stock/, sample/shop/   three more: many users, a database, payments
  sample/members/                              the showcase: accounts, two-step sign-in, mail, roles and
                                               Pro paid at Stripe, in one application, with a walkthrough
  player/remote-player.livecodescript          the screen player: draws what a server describes (GPL)
  ide/remote-deploy.livecodescript             the IDE's Deploy to Server window
  ide/remote-tryout.livecodescript             its Try Out window: a deployment run on this computer, its handlers called
  ide/remote-users.livecodescript              its Users window: the accounts and roles of a deployment, no code needed
  webserver/                                   settings for Apache and for nginx (both run by the check)
  remote_kit.py                                lays a deployment out; serves one to try it
```

A deployment is two folders:

```
site/      what the web server serves (its document root)
  remote.lc            the one page clients call
  index.html, beyond-remote.js, ...
private/   what it must never serve
  your-app.livecodescript
  beyond-remote-server.livecodescript, jsoncodec.livecodescript
  state/               the library's counts and sessions
  extensions/          the extensions of OXT-Beyond the application uses, if any
  remote-secrets.txt   the keys of other services, if any
```

`remote.lc` is the whole public face of the application:

```
<?lc
set the errorMode to "stderr"
start using stack "../private/jsoncodec.livecodescript"
start using stack "../private/beyond-remote-server.livecodescript"

remoteApp "../private/quote-app.livecodescript"
remoteExpose "quoteFor,signIn"
remoteExpose "loyaltyQuote,signOut", "signedIn"
remoteServe
?>
```

Start the page with `<?lc` and end it with `?>`, with nothing before
or after. Whatever is outside goes out with every answer: after `?>`,
at the end of every answer and of every file a link gives out (the
engine leaves out an LF there, but not the CR LF of a page saved with
Windows line ends); before `<?lc`, ahead of the headers the page sets,
which are then lost (a byte-order mark, from an editor that saves
"UTF-8 with BOM", is enough). The kit's pages end at `?>`, and
`remote_kit.py check` refuses a page that sends something before its
code and warns of one that sends something after it.

The application script is an ordinary script-only stack. Its handlers
take parameters and return values; they never `put` to the page.

```
function quoteFor pQuantity, pFinish
   if pQuantity is not an integer then
      remoteFail "bad_quantity", "The quantity must be a whole number."
   end if
   ...
   return tQuote   -- text, a number, or an array
end quoteFor
```

A web page calls it with `beyond-remote.js`:

```js
const remote = BeyondRemote.connect('remote.lc');
const quote = await remote.call('quoteFor', 250, 'gold');
```

and a stack with the client library:

```
remoteConnect "https://example.org/remote.lc"
put remoteCall("quoteFor", 250, "gold") into tQuote
if remoteError() is not empty then answer remoteErrorMessage()
```

and a Python program with `beyond_remote.py`:

```python
remote = beyond_remote.connect('https://example.org/remote.lc')
quote = remote.call('quoteFor', 250, 'gold')
```

A window that must not wait asks without waiting, and is sent a
message when the answer is in:

```
remoteCallAsync "quoteFor", "quoteArrived", the long id of me, 250, "gold"

on quoteArrived pId, pValue, pErrorCode, pErrorMessage
   if pErrorCode is empty then put pValue["total"] into field "total"
end quoteArrived
```

Such calls are sent one at a time, in the order they were made (the
engine's libURL sends one request to a server at a time); a call made
with `remoteCall` while another is on its way answers the error `busy`.
`remoteCancel(id)` takes back a call that has not been sent, and
`remotePending()` counts the ones not answered.

Every stack that calls `remoteConnect` with an address and a mode
shares one connection: the last one named is the server for all of
them. A stack that keeps its own server and sign-in beside others in
the same engine names a connection of its own, and chooses it before
its calls:

```
remoteConnect "https://example.org/shop/remote.lc", "token", "shop"
-- later, before this stack's calls:
remoteUseConnection "shop"
```

A call of `remoteCallAsync` goes on the connection in use when it was
made. `remoteConnection()` names the one in use, `remoteConnections()`
lists the named ones, and `remoteDisconnect` forgets one. The Beyond
Remote Player and the Quote Desk sample keep their own, so both can be
open at once, each calling its own server.

A connection can also be given a limit and a second chance:
`remoteSetTimeout 30` lets a slow call wait 30 seconds for a silent
server (it then fails with the error `timeout`), and
`remoteSetRetries 2, 500, "quoteFor,priceLadder"` sends those calls
again, up to twice, when they got no answer at all. Name only calls that
do no harm when they run twice, or whose handlers the server's page
names with `remoteOnce`: a call lost on the way back may have been
done (see "Calls that must not happen twice"). Neither is set unless a
script sets it.

## Your first back end in ten minutes

You need Python 3, the Beyond Remote kit and the OXT-Beyond Server zip
for your computer, unzipped. In the kit's folder:

```
python3 remote_kit.py new --out ~/my-app --name "Stock Desk"
python3 remote_kit.py deploy --app ~/my-app --out ~/my-app-deployed
python3 remote_kit.py serve --kit ~/my-app-deployed --engine /path/to/oxt-beyond-server
```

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

## The showcase: a members' club

`sample/members` (in the kit's zip, `members`) is one small application
that shows the parts of this README working together, for trying the
kit and for showing it to someone: accounts with the first member the
admin, two-step sign-in, an address confirmed and a password reset by
mailed codes, each member's own notes under a rule the server keeps
(three free, a hundred for Pro), calls for `role:pro` and `role:admin`
alone, Pro bought at Stripe's Checkout and given by the signed webhook,
the list of a member's sign-ins, and an admin's view of the members and
the sales. Its page shows every call **on the wire** with a sentence on
what the server did, and has buttons that try to cheat.

```sh
python3 tools/remote/remote_kit.py deploy --app tools/remote/sample/members --out ~/club \
    --with /opt/oxt-beyond/Extensions/org.openxtalk.library.curl
python3 tools/remote/remote_kit.py serve --kit ~/club --engine /path/to/oxt-beyond-server
```

Letters go to `~/club/private/letters.txt` instead of the mail. To buy
Pro with no account anywhere, set the two secrets and run the kit's
stand-in for the provider as for the shop below.
[sample/members/README.md](sample/members/README.md) is the
walkthrough: the setup, a tour of eight steps, and what to change to put
it online. It was run with the experimental nightly's server engine
against the stand-in (`remote_check.py`, check_members), not against
Stripe.

## Without a checkout

The IDE carries the kit (in its `Toolset/remote-kit` folder), and
File > Deploy to Server (Experimental)... opens its Deploy window, which
finds the kit it sits in. Each nightly also has it as one zip,
`OXT-Beyond-<version>-remote-kit.zip` (a release does not yet): take it
from the Assets of the newest
[nightly](https://github.com/SethMorrowSoftware/beyond-experimental/releases?q=nightly&expanded=true),
beside the server zips.
`python3 tools/remote/remote_kit.py pack --out OXT-Beyond-Remote-Kit.zip`
writes the same zip from a checkout. Unzipped, its
`ide/remote-deploy.livecodescript` opens in the IDE as the Deploy to
Server window and finds the kit it sits in, and the `remote_kit.py` in
it checks, serves and probes as here. Some unzip tools leave
`private/state` readable by others: `check` says so, and `chmod 700`
mends it. The licences are at its top: `LICENSE` (the GNU GPL version 3)
with `LICENSE-EXCEPTION.md` and `ADDITIONAL-TERMS.md` is the licence of
every file in it but the web client and the Python client, which are MIT
and have their own beside them. All of it is source, as it is in
[beyond-experimental](https://github.com/SethMorrowSoftware/beyond-experimental). The guide "Private Back Ends" walks through all of it. In
the Experimental IDE it is in Help > Dictionary, on the Dictionary's
Guide tab, in the Deployment group (Help > Guides opens the xTalk user
guide, which does not have it), and no release's IDE has it yet;
outside the IDE it is
[`ide/Documentation/guides/Private Back Ends.md`](../../ide/Documentation/guides/Private%20Back%20Ends.md).
The stack client's handlers are in the Dictionary under "Remote Client
Library".

## Try the sample

With a server engine (the `oxt-beyond-server` of an OXT-Beyond Server
zip; a zip from before that name has it as `livecode-community-server`):

```sh
python3 tools/remote/remote_kit.py make --out ~/quote-kit
python3 tools/remote/remote_kit.py serve --kit ~/quote-kit --engine /path/to/oxt-beyond-server
```

and open the address it prints. The page is what a visitor to a shop
that keeps its prices to itself would see:

- **A price as you type.** Every change of quantity or finish is a call
  to `quoteFor`; the figure on the page is the server's answer.
- **A ladder of prices** (`priceLadder`): what a few quantities cost,
  with nothing of where the breaks are or why.
- **An account.** Sign in (ada, lovelace-1843) and the price is the
  loyalty price, worked out on the server for whoever the session says
  is signed in (`loyaltyQuote`, `account`).
- **Saved quotes** (`saveQuote`, `savedQuotes`, `forgetQuote`): data
  kept on the server, in `private/saved`, never in the browser. Sign in
  from the stack front end and the same quotes are there. (The server's
  user must be able to write to `private/`; when it cannot, saving says
  so and the rest works.)
- **On the wire**: every call the page makes and every answer, as they
  happen, with the password as dots.
- **Try to get in**: call any handler name you like, make the script
  fail, fetch the script file. The page shows what the server says to
  each, which is nothing of the script.

View the page's source: it holds the names of nine calls and no more of
the application. The same application has a stack for a
front end: open `~/quote-kit/client/quote-desk.livecodescript` in the
IDE while the try-out server runs (a script-only stack that builds its
window when it opens, and holds nothing of how a quote is priced). It
gets a quote as the quantity is typed, shows the server's price ladder
and, signed in, the customer's account and the quotes saved for them on
the server. With a server that lacks those newer calls it says so and
does the rest. The try-out server listens on this
computer only and is not a web server for the internet. For a real one,
set OXT-Beyond Server up as its README says and point the document root
at `site/`.

A stack front end also works as a web standalone: put the standalone's
files into `site/` beside `remote.lc` and the stack calls
`remoteConnect` with the address of the page beside it (the result of
`do "window.location.origin" as "JavaScript"`, then `/remote.lc`).
The browser keeps the session cookie for it. Tick Remote Client Library
and JSON Codec Library in the standalone's Inclusions, and include
nothing from `private/`.

The kit's stacks (`quote-desk`, the player, and the Deploy to Server,
Try Out and Users windows) are script-only stacks that build their
windows when they open. Deploy to Server's **New...** starts an
application of your own, both halves, from `ide/templates`; the IDE's
guide "Private Back Ends" walks through the windows. File > Open Stack shows such a stack's script in the Script
Editor and not its window. To open the window, type in the Message Box:

```
go stack "/path/to/quote-kit/client/quote-desk.livecodescript"
```

## Keeping data: the store

A call is a new run of the engine, so a variable does not last to the
next call. The server library keeps values for you, in files under
`private/state` that no web server hands out:

```
remoteStorePut "orders", tOrderId, tOrder        -- text or an array
put remoteStoreGet("orders", tOrderId) into tOrder
put remoteStoreKeys("orders") into tIds          -- a line each
put remoteStoreAll("orders") into tOrders        -- an array by key
put remoteStoreAdd("notes", tNote) into tNewKey  -- a record with a key of its own
remoteStoreDelete "orders", tOrderId
```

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

```
remoteStoreLock "counters"
put remoteStoreGet("counters", "orders") + 1 into tNumber
remoteStorePut "counters", "orders", tNumber
remoteStoreUnlock "counters"
```

The lock is let go at the end of the request whatever happens. The
store is made for the thousands of records of a small application; for
more, or to ask questions of the data, use a database (`revOpenDatabase`
works in a server script as it does anywhere).

## Users and roles

The library keeps users too, with what `remotePasswordHash` makes of a
password and never the password:

```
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
```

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

```
put remoteUserId(tBuyer) into tOrder["buyer"]
jsonSetKind tShape, "buyer", "string"
remoteResultShape tShape
return tOrder
```

The wrong passwords tried at one name are counted, from whatever
addresses they come: after twenty in fifteen minutes the next are
answered false, unchecked, until the time is over
(`remoteSetOption "signInTries", "20/900"` is what holds until you set
another; `"0"` counts none). A right password is taken out of the
count, who is signed in stays signed in, and a mailed reset code works
throughout: a password that is set anew starts the count again.
`remoteUserTriesWait(tName)` is the seconds left, for a handler that
tells its user so:

```
function signIn pName, pPassword
   if not remoteUserSignIn(pName, pPassword) then
      if remoteUserTriesWait(pName) > 0 then
         remoteFail "too_many_tries", "Too many wrong passwords. Try again in a quarter of an hour."
      end if
      remoteFail "sign_in_failed", "That name and password do not match."
   end if
   return remoteUser()
end signIn
```

It answers the same for a name there is no user of, so it tells nobody
which names there are. Anyone can run a name's count up and so keep
its owner from signing in for as long: that is the price of a password
that cannot be guessed at from a thousand addresses.

A role is any word. A handler exposed for a role runs only for a
signed-in user who has it; anyone else is answered 403 before the
handler is reached:

```
remoteExpose "listOrders,refund", "role:admin"
```

In a handler, `remoteHasRole("admin")` asks the same of the caller.
The first admin is made by a script you run once on the server, by a
sign-up handler that gives the role to the first user there is, or with
no code at all in the IDE: the kit's `ide/remote-users.livecodescript`
(the Users... button of the Try Out window) lists the users of a folder
Deploy to Server wrote, and adds, gives roles to, disables, enables and
removes them, with the deployment's own copy of the library. Make the
first users before the folder goes to the server; on the server, give
`private/state` to the web server's user as for the rest of it.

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

```
remoteSetOption "passwordScheme", "argon2id"
```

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
these parts in some 250 lines of script: accounts anyone can make, the
first of them the admin, notes that each user alone can read, an admin
who sees who there is (and no note) and can shut a user out, a password
changed, or forgotten and set again by a mailed code, and an account
closed. Try it as the first sample is tried:

```
python3 tools/remote/remote_kit.py deploy --app tools/remote/sample/notes --out ~/notes-try
python3 tools/remote/remote_kit.py serve --kit ~/notes-try --engine /path/to/oxt-beyond-server
```

## Two-step sign-in: a code from a phone as well as the password

A password can be guessed, reused from another site or read over a
shoulder. With two-step sign-in a user signs in with their password
and a code of six digits that an authenticator app on their phone
shows (Google Authenticator, Microsoft Authenticator, 1Password, Aegis
and the rest all make the same codes, RFC 6238's), a new one every
thirty seconds: whoever learns the password alone cannot sign in.
It is each user's to turn on; nothing changes for a user who has not.

```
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
```

`remoteUserTwoStepBegin` makes a new key and answers with it three
ways: `secret` (base32, what an app is given), `shown` (the same in
groups of four, for a person to type in) and `uri` (an `otpauth://`
link with it, which a phone opens straight in its authenticator app,
and which a QR code can carry). The second parameter names your
application in the app's list (the `mailName` option when it is left
out). Nothing changes until `remoteUserTwoStepConfirm` is given a code
the app shows for that key, within the hour (`codeLifetime`); its
answer is the user's ten recovery codes, a line each, shown to them
that once: each signs in once in place of a code, for the day the
phone is lost. Only their hashes are kept. The fifth wrong code ends
the key that waits, and a user who has two-step on already keeps their
old key until a new one is confirmed (a new phone).

`remoteUserSignIn` takes the code as its third parameter. For a user
who has two-step on, the password is not enough: the code must be one
their app shows, or one of their recovery codes (in any case, with or
without its dash). `remoteUserCodeWanted()` is true when the password
was right and the code missing or wrong, so that the client asks for
the code and sends the name, the password and the code again. The
answer for a wrong password is the same whether the user has two-step
on or not, so nobody who does not know the password learns who has it.
A code is taken once: the same code a second time is refused, and so
is the code of a step before the last one taken. The code of the step
before the present one and of the step after are taken too (a phone's
clock is seldom right to the second). A wrong code is counted with the
wrong passwords (`signInTries`), and a right one is taken out of the
count again.

For a user who has it off, nothing has changed: `remoteUserSignIn`
with two parameters, or a third, signs them in with the password, as
it always did. For a user who has it on, the two-parameter call of an
application written before answers false: the code is never passed by.

`remoteUserTwoStepCheck(tName, tCode)` asks for a code again before
something that matters (counted as a sign-in's code is);
`remoteUserRecoveryCodes(tName)` makes ten new recovery codes and ends
the old ones; `remoteUserRecoveryLeft(tName)` says how many are left;
`remoteUserHasTwoStep(tName)` whether it is on; and
`remoteUserTwoStepOff tName` turns it off, for a user who gave a code
(or their password) again, or for an admin helping one who lost their
phone and their recovery codes. `remoteUserInfo` says `twoStep` is
true for a user who has it on, and never tells the key, which is kept
in the users' store as a password's hash is. `remoteTwoStepCode(tKey,
tSeconds)` makes the code an app would show, for a test.

The admin screens have it already: an admin turns their own on from
"Two-step sign-in" on the first screen, and turns a user's off from
the user's screen.

## Keys for programs: a script that calls as a user

A user who wants a script, a spreadsheet or another server to call
your back end as them makes a key for it, instead of giving it their
password. The program sends the key in the `X-Beyond-Token` header, as
a sign-in token is sent, and each call it makes is the user's:
`remoteUser()` is their name, and their roles and limits hold.

```
function makeKey pLabel
   local tKey
   put remoteUserApiKeyMake(remoteUser(), pLabel, "listOrders,addOrder", 365) into tKey
   if tKey is not an array then remoteFail tKey, "That key could not be made."
   return tKey["key"]
end makeKey
```

```sh
curl -s https://example.org/remote.lc -H 'X-Beyond-Remote: 1' -H 'Content-Type: application/json' \
     -H 'X-Beyond-Token: brk_k3f...' -d '{"v":1,"call":"listOrders","params":[]}'
```

`remoteUserApiKeyMake(tName, tLabel, tCalls, tDays)` answers with an
array of `key` (shown this once: only its SHA-256 is kept), `id` (what
it is listed and ended by), `label`, `calls` and `until`, or with one
word when it cannot: `no_user` (or a disabled one), `too_many_keys`
(fifty a user), `bad_calls`, `bad_days`, `not_with_a_key`. `tCalls`
holds a key to those calls (empty: any the user may make), and `tDays`
to so many days (empty: until it is ended). A key never makes a call
of the admin screens, which are for a person, and a call that came
with one makes no key. `remoteApiKey()` is the id of the key a call
came with (empty for a session or a sign-in token): a handler that a
key must not reach (a new password, a closed account) refuses when it
is not empty.

`remoteUserApiKeys(tName)` lists a user's keys, newest first, with
when each was made, last used (to the minute) and runs out, and never
the key. `remoteUserApiKeyEnd tName, tId` ends one, and
`remoteUserApiKeysEnd tName` every one. A key is not a sign-in:
signing out, signing out everywhere and a new password leave it as it
is; for an account that may have been taken over, end its keys as well
as its sessions. A disabled user's keys are refused while they are,
and a removed user's end with them: whoever takes the name afterwards
is not the user they were made for. The auditFile says which key a
call came with (`ann (key k3f...)`), and the admin screens count a
user's keys and end them all.

## Where a user is signed in: the list, and ending one

Every sign-in is kept in a list of its user's: when, from what address
and with what program, and when it was last used. A user who sees a
place they do not know ends that one sign-in, and keeps the rest:

```
function mySignIns
   return remoteSignIns(remoteUser())
end mySignIns

function endSignIn pId
   remoteSignInEnd remoteUser(), pId
   if the result is not empty then remoteFail the result, "There is no such sign-in."
   return true
end endSignIn
```

`remoteSignIns(tUser)` answers with the user's sign-ins, the one used
last first, each an array of `id`, `kind` (`session` for a browser's
cookie, `token` for an app's sign-in token), `at` and `seen` (in
seconds: when it signed in, and when it was last used, to five
minutes), `address`, `agent` (what the program said it was, 200
characters at most) and `current` (true for the one the call came
with; `remoteSignInId()` is its id). `remoteSignInEnd tUser, tId` ends
one: a session is signed in no longer, a token is taken away, and when
it is the one the call came with, the call is signed out as well. The
result is empty, or `no_sign_in` for an id that is not one of that
user's.

What the library sees to:

- **Nothing in the list is a way in.** It keeps no token and no
  session id, only a token's SHA-256, in the state folder with the
  rest, where no application can read it.
- **It keeps itself short.** A sign-out takes its sign-in off, so does
  a browser or an app that signs in again, and signing out everywhere
  (a new password, a disabled or removed user) empties it. A session
  unused for longer than a session lasts (`sessionLifetime`) goes, and
  a token when it ends. A user has fifty at most: the fifty-first ends
  the one unused longest.
- **Old sign-ins are left as they were.** A session or token made
  before the list was kept is in none, and works on until it ends, or
  until the user signs out everywhere.
- **A key for programs is not a sign-in**: it is in the list of keys
  (see "Keys for programs"), not this one.

`remoteSignIn` takes any text for a user; the list is kept for any
that is one line of 300 characters at most. The admin screens show a
user's list on their screen.

## Teams: an account of several users

A business, a class or a club is several people who share what they
keep in an application. A team is that: users, each with a role in
it, and data that is the team's own rather than any one user's. A
user may be in many teams, with a role in each.

```
function newTeam pLabel
   return remoteTeamMake(pLabel, remoteUser())   -- the maker is its owner
end newTeam

function teamNotes pTeam
   if not remoteTeamAllows(pTeam) then remoteFail "forbidden", "You are not in that team."
   return remoteStoreAll(remoteTeamStore("notes", pTeam))
end teamNotes

function invite pTeam, pRole
   if not remoteTeamAllows(pTeam, "owner,admin") then remoteFail "forbidden", "Only its owners and admins invite."
   return remoteTeamInvite(pTeam, pRole, 7)      -- a code, for seven days
end invite

function join pCode
   local tTeam
   put remoteTeamJoin(pCode) into tTeam
   if tTeam is empty then remoteFail "bad_code", "That invitation is wrong, used or too old."
   return tTeam
end join
```

A team is known by its id (`t` and fifteen letters and digits), which
a client sends with each call that is about it. **Check
`remoteTeamAllows(tTeam, tRoles)` in every such handler**: it is true
when whoever is signed in is in the team, with one of the roles
(with commas) when you name some. A role is any word you choose
(`owner`, `admin`, `member`, `teacher`); `owner` is the one the
library knows: the maker of a team is its owner, and a team keeps one
at least, so its one owner can neither leave nor take another role
until someone else is an owner (`last_owner`).

- `remoteTeamMake(tLabel, tUser)`: the new team's id, or `bad_label`,
  `no_user`, `too_many_teams` (a user is in a hundred at most).
- `remoteTeamAdd tTeam, tUser, tRole` adds a member, or gives one a
  role; `remoteTeamSetRole` only gives a role (`not_member`);
  `remoteTeamRemove tTeam, tUser` takes one out. The result is empty,
  or `no_team`, `no_user`, `bad_role`, `not_member`, `last_owner`.
- `remoteTeamRole(tTeam, tUser)` is a user's role, or empty;
  `remoteTeamMembers(tTeam)` lists name, role and since, by name;
  `remoteUserTeams(tUser)` lists id, label and role, by label;
  `remoteTeamInfo(tTeam)` and `remoteTeamRename tTeam, tLabel`.
- `remoteTeamStore(tStore, tTeam)` is the name of a store that is the
  team's own, as `remoteMine` names a user's: for the team and no
  other, and removed with it.
- `remoteTeamInvite(tTeam, tRole, tDays)` makes a code of twenty
  letters and digits (`K7MWP-2XHNQ-...`) that puts whoever is signed in
  and gives it to `remoteTeamJoin` in the team with that role, once,
  for 1 to 90 days. Only its hash is kept; `remoteTeamInvites` lists
  those waiting by an id, and `remoteTeamInviteEnd` ends one. A team
  has fifty waiting at most. Send a code as you like: in a link, or
  with `remoteMail`.
- `remoteTeamDelete tTeam` removes a team, its members' places in it,
  its invitations and every store and file `remoteTeamStore` named
  for it.

A removed user (`remoteUserRemove`) is taken out of every team, and a
new user who takes the name afterwards is in none of the first's. A
team whose one owner was removed keeps its other members, and has no
owner until one is given the role. The admin screens show a user's
teams on their screen.

## Signing in with Microsoft, Google, GitHub or Apple

Users can sign in with an account they have already, instead of a
password of yours (or beside one). The library does the whole of it
on a page of its own, which answers with redirects rather than JSON:

```
<?lc
start using stack "../private/jsoncodec.livecodescript"
start using stack "../private/beyond-remote-server.livecodescript"
remoteApp "../private/my-app.livecodescript"
remoteSetOption "signInAddress", "https://example.org/signin.lc"
remoteSetOption "signInReturn", "/app/"
remoteSignInProvider "google", "1234.apps.googleusercontent.com", remoteSecret("google")
remoteSignInProvider "microsoft", "8a1f0c2e-...", remoteSecret("microsoft")
remoteSignInProvider "github", "Iv1.5f3b...", remoteSecret("github")
remoteServeSignIn
?>
```

A link to `signin.lc?with=google` is the whole button. The browser
goes to Google, comes back to `signin.lc`, and goes on to
`signInReturn` with `?signin=` and one word: `ok` (signed in, as
`remoteSignIn` signs in), `linked`, `pending`, `no_account`, `taken`,
`cancelled`, `expired` or `failed`. Your page shows what it means.

- **Each provider is told your page's address** when you register the
  application with it (Google Cloud's credentials page, Microsoft
  Entra's app registrations, GitHub's OAuth apps, Apple's Services
  IDs), and gives you a client id and a secret. `signInAddress` is
  that address, exactly, over https. Keep the secret with
  `remoteSecret`. The deployment needs the curl extension: the library
  takes the code to the provider from the server.
- **`microsoft`** takes the option `tenant`: `common` (any account,
  the default), `organizations`, `consumers`, or one organization's
  tenant id, and then no other organization's token is taken. **`apple`**
  answers by POST from its own site, which works over https alone, and
  its secret is a JWT you make from the key Apple gives you (Apple's
  developer pages say how), good for six months: make a new one before
  then. Apple says a user's name the first time only, and the library
  passes it on. Any other OpenID Connect provider is a name of your own
  with the options `issuer`, `authorize` and `token`.

Which user an account is comes one of two ways:

- **Linked accounts.** `remoteUserLinkAccount tUser, "google",
  tSubject, tEmail` links one, and so does a signed-in user who goes to
  `signin.lc?with=google&link=1`, which links the account they then sign
  in with to themselves (`linked`, or `taken` when it is another
  user's). An account then signs in as its user. A user has one of each
  provider; `remoteUserLinks(tUser)` lists them and `remoteUserUnlink
  tUser, "google"` ends one. A removed user's links go with them.
- **Your own function**, named by `remoteSetOption
  "signInWithHandler", "accountUser"`, is given the account (an array
  of `provider`, `subject`, `email`, `emailVerified`, `name`) and
  answers the name of its user, perhaps one it makes then, or empty to
  refuse it:

  ```
  function accountUser pAccount
     local tName
     -- an address of example.org that the provider says is theirs
     if pAccount["emailVerified"] is not true then return empty
     if not matchText(pAccount["email"], "^([a-z0-9]+)@example\.org$", tName) then return empty
     if not remoteUserExists(tName) then
        -- (a password nobody knows: they sign in with the account)
        remoteUserAdd tName, base64Encode(randomBytes(24))
     end if
     return tName
  end accountUser
  ```

  The `subject` is the provider's own id for the account and never
  changes; an address can. Take an address as the user's own only when
  `emailVerified` is true.

A disabled user is `no_account` either way.

**A user with two-step sign-in** still gives a code. The sign-in
waits: `?signin=pending&handover=...` comes back, your page asks for
the code, and a handler takes it:

```
function finishSignIn pHandOver, pCode
   if not remoteSignInHandOver(pHandOver, pCode, empty) then
      remoteFail "bad_code", "That code is wrong, or the sign-in took too long."
   end if
   return remoteUser()
end finishSignIn
```

**An app** (a phone's or a desktop's) opens
`signin.lc?with=google&app=<challenge>&return=<its address>` in the
system's browser, where `<challenge>` is the base64url SHA-256 of a
random verifier the app keeps (PKCE), and `<its address>` is one the
page lists in `signInAppReturns`, a line each. The app is sent back to
its address with `?signin=pending&handover=...`, never a token, and
calls `remoteSignInHandOver(tHandOver, empty, tVerifier)` (with the
code too, for two-step sign-in) to sign in for a token. A hand-over is
good once, for five minutes, and with an app's only with its verifier.

What the library sees to:

- A sign-in begun is tied to the browser that began it, by a cookie of
  its own, and to a state the server keeps, once, for ten minutes: no
  page elsewhere can sign a browser in as another account.
- The code the provider sends back is taken from the server, with the
  secret and the PKCE verifier (S256): it is worth nothing to anyone
  else who reads it.
- An OpenID Connect provider's ID token comes straight from it, over
  https, and is held to its issuer, your client id, its time and the
  nonce of this sign-in (OpenID Connect Core 3.1.3.7, under which its
  signature is the provider's TLS). A Microsoft token's issuer is its
  tenant's. GitHub's account is its user's id, and the address its
  primary one when GitHub has checked it.
- Why a sign-in failed is in the log; no secret, code or token is.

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

Some applications are used too seldom for anyone to remember a
password, or by people who would rather not have one. The user gives
their name, is mailed a code, and signs in with it:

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

Both are exposed to anyone. What the library sees to:

- **Only to a confirmed address.** A code goes only to an address the
  user has confirmed (`remoteUserConfirmEmail`): one that was mistyped
  must never be sent a way into the account. A user with none, a name
  nobody has and a disabled user all get the same answer, and no
  letter.
- **For a quarter of an hour**, or `codeLifetime` when that is
  shorter, once, and the fifth wrong try ends it, like every other
  code. A new code ends the one before.
- **Two-step sign-in still holds.** For a user who has it on, the code
  of their app is wanted as well (the third parameter):
  `remoteUserCodeWanted()` is true when it is missing or wrong, and
  the mailed code is kept, to be sent again with it. A wrong mailed
  code never says whether the user has two-step sign-in.
- **The answer of `remoteUserSendSignInCode`** is empty whatever
  became of the letter, so that it never says who has an account; only
  a deployment with no sender (`no_sender`) or no mailer (`no_mailer`)
  is told. Count the asking, as above: one address gets six letters
  an hour at most, but a page anyone can ask of is still a page anyone
  can ask of.

`remoteUserSignInCode(pName)` makes a code without sending it, for an
application that sends its letters its own way.

## Saying what a handler takes

One line in the page describes a handler's parameters, and the server
refuses anything else (422, `bad_params`, with a sentence fit to show a
user) before the handler runs:

```
remoteParams "quoteFor", "integer 1 100000", "oneOf plain,silver,gold"
remoteParams "addNote", "text 2000", "optional boolean"
```

The kinds are `integer [least [most]]`, `number [least [most]]`,
`text [most characters]`, `oneOf a,b,c`, `boolean`, `array` and `any`;
`optional` before a kind lets the parameter be left out. A handler that
`remoteParams` was never called for takes what it always took.

## Files: pictures and documents

A handler takes a file as a parameter, and can keep it and give it back.
The page says which parameter is a file, how large it may be and, when it
matters, which kinds it may be:

```
remoteParams "savePortrait", "file 2000000 png,jpeg"
remoteSetOption "maxRequestBytes", "3000000"
```

The handler is given the file's bytes, already held to that size and to
those kinds. A kind is read from the file's own first bytes (`png`,
`jpeg`, `gif`, `webp`, `pdf`, `zip`), never from the name it came with.
Anything else is refused before the handler runs, with a sentence for the
user. A file travels as base64 inside the call, a third larger than it
is, so the page's `maxRequestBytes` must have room for it (or as it is,
after the call: see Uploads, below).

Files are kept beside the store, in the state folder, under a store's
name and a key:

```
function savePortrait pBytes
   remoteFilePut remoteMine("pictures"), "portrait", pBytes, "image/" & remoteFileKind(pBytes)
   return true
end savePortrait

function portrait
   return remoteFileAnswer(remoteFileGet(remoteMine("pictures"), "portrait"), "portrait", "image/png")
end portrait
```

`remoteFileInfo` tells a file's size, type, kind and when it was kept,
`remoteFileKeys` lists a store's files and `remoteFileDelete` removes one.
With `remoteMine` each signed-in user has files of their own.

A web page sends and reads a file with the client's helpers, and a stack
with its own:

```
await remote.call('savePortrait', await BeyondRemote.fileParam(input.files[0]));
image.src = URL.createObjectURL(BeyondRemote.fileBlob(await remote.call('portrait')));
```

```
get remoteCall("savePortrait", remoteFileParam(url ("binfile:" & tPath)))
put remoteFileData(remoteCall("portrait")) into url ("binfile:" & tPath)
```

This is for the pictures and documents of an application: 16 MB a file at
the very most, and less wherever the page says so. A file a user sent is
that user's own data: show a picture as a picture, and never put a file's
bytes into a page as HTML.

## Uploads: a file sent as it is, with word of how far it has come

A file inside a call is base64 text: a third larger than the file, and
work for the server, which reads it as text and decodes it. Past a few
hundred kilobytes both show, and a page cannot tell its user how far a
file has come. An **upload** is the same call with the file sent as it
is, after the call. Nothing changes for the page or the handler: the
parameter is described as a file (`remoteParams`), which says how large
it may be and of what kinds, and the handler is given the bytes.

```
await remote.upload('addPhoto', ['holiday', input.files[0]], {
  onProgress: (sent, total) => { bar.value = sent / total; },
  signal: stop.signal
});
```

```
put remoteUpload(2, "addPhoto", "holiday", url ("binfile:" & tPath)) into tPhoto
```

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

Measured on one machine, through the try-out server: a file of 1 MB
was taken in 0.06 seconds as an upload and 0.11 inside a call, 8 MB in
0.13 and 0.64, and 16 MB in 0.23 and 1.26. The page's `maxRequestBytes`
must have room for the file and the call (no longer a third more), and so
must the web server's own limit: the kit's settings take a megabyte, and
a site that takes larger files raises `LimitRequestBody` (Apache) or
`client_max_body_size` (nginx) with it.

## Links to files: a picture in a page, a download

A file inside a call's answer is right for a script that asks for it. It
is wrong for the places where a call cannot go: the `src` of an `<img>`
or a `<video>`, a download that the browser saves by itself, an address
in a letter. For those a handler makes a link:

```
function portraitLink
   return remoteFileLink(remoteMine("pictures"), "portrait", 600)
end portraitLink
```

`remoteFileLink` takes the store, the key and how many seconds the link
is good for (300 when none are given, a week at most). It returns the
page's own name and a signed text, `remote.lc?l=...`, or empty when there
is no such file. The clients make an address of it, beside the server's
own address:

```
image.src = remote.linkUrl(await remote.call('portraitLink'));
```

```
put remoteLinkUrl(remoteCall("portraitLink")) into tAddress
put url tAddress into image "Portrait"
```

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

```
put "remote.lc" into tOptions["page"]
put remoteFileLink("invoices", tOrder, 86400, tOptions) into tLink
```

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

```
python3 remote_kit.py backup --state /path/to/private/state --out notes.brbackup
python3 remote_kit.py restore --state /path/to/private/state --from notes.brbackup
```

Where there is no shell, as on many shared hosts, two handlers of your
own give an admin the same file through the application:

```
function backup      -- remoteExpose "backup,restore", "role:admin"
   return remoteFileAnswer(remoteBackupData(), "backup.brbackup")
end backup

function restore pBytes      -- remoteParams "restore", "file 1000000"
   return remoteRestoreData(pBytes)
end restore
```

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
driver, so an application can keep its data in a database of its own.
The library makes that short:

```
-- the tables, by steps: each runs once, in order
constant kStep1 = "CREATE TABLE items (id INTEGER PRIMARY KEY, name TEXT NOT NULL UNIQUE, count INTEGER NOT NULL CHECK (count >= 0))"
constant kStep2 = "ALTER TABLE items ADD COLUMN note TEXT"

private function shop
   local tDb, tSteps
   put remoteDb("shop") into tDb
   put kStep1 into tSteps[1]
   put kStep2 into tSteps[2]
   remoteSqlMigrate tDb, tSteps
   return tDb
end shop

function addItem pName, pCount
   local tDb, tError
   put shop() into tDb
   try
      remoteSqlRun tDb, "INSERT INTO items (name, count) VALUES (:1, :2)", pName, pCount
   catch tError
      if tError contains "UNIQUE constraint failed" then remoteFail "exists", "There is an item of that name."
      throw tError
   end try
   return remoteSqlLastId(tDb)
end addItem

function items
   return remoteSqlRows(shop(), "SELECT id, name, count FROM items ORDER BY name")
end items

function take pId, pCount
   -- one statement: two requests at once cannot both take the last
   remoteSqlRun shop(), "UPDATE items SET count = count - :2 WHERE id = :1 AND count >= :2", pId, pCount
   return the result is 1
end take
```

- **`remoteDb(tName)`** is the database `tName.sqlite` in the data
  folder (`tName.1.sqlite`, then `tName.2.sqlite`, once backups have
  been put back), made the first time, for the server's user alone. It is opened
  once a request, waits up to five seconds for another request's write
  instead of failing, and has write-ahead logging and foreign keys on.
- **Values, never SQL.** `:1` is the first value given after the SQL,
  `:2` the next (or the elements of an array given there, by number).
  A value goes to the database as a value, whatever quotes and words
  it holds. In `LIKE` a value's `%` and `_` are still wildcards: to
  find text as it is, `instr(name, :1) > 0`.
- **Text in any writing** goes in and comes back as UTF-8, as it was
  typed. Keep text and numbers in a database, and bytes (pictures,
  documents) with `remoteFilePut`, their names in the database.
- **`remoteSqlRows`** answers the rows as an array by number of arrays
  by column name (NULL is empty), which a handler can return as it is;
  `remoteSqlRow` the first row or empty; `remoteSqlValue` the first
  column of the first row (a count); `remoteSqlRun` changes and answers
  how many rows it changed; `remoteSqlLastId` the id an `INSERT` made.
- **What goes wrong throws**, with SQLite's words: into the log, with
  a reference for the caller, unless the handler catches it, as above,
  to answer in words. The caller is never told the SQL or its error.
- **On macOS, a server engine unzipped in the Finder** may load no
  driver at all: a downloaded zip gives every file in it the
  quarantine mark, and a library a web server loads with that mark is
  refused without a word. The pages run and the first query fails,
  with `remoteDb` saying in the log that the SQLite driver could not
  be loaded (a 500 to the caller). Take the mark off the server's
  folder once after unzipping, with
  `xattr -dr com.apple.quarantine /path/to/the/server/folder`, as its
  `README.txt` says.
- **`remoteSqlBegin`, `remoteSqlCommit`, `remoteSqlRollback`**: what is
  done between is done whole or not at all, and no other request
  writes between (so a count read and then written is safe inside one).
  An error, a `remoteFail` or a request that ends without a commit
  undoes it.
- **`remoteSqlMigrate tDb, tSteps`** brings the tables to what the
  script needs: each step (some SQL, several statements if you like)
  runs once, in order, in a transaction of its own, kept as run in the
  table `remote_migrations`. Requests that come at once run each step
  once between them. A step that fails changes nothing and the steps
  after it wait until it is mended. A step that ran is never changed
  (that is refused: add a step instead), and a database that ran more
  steps than the script has, a later script's, is refused too. When
  every step has run it is one read.
- **`remoteDbBackup(tName)`** is the database at one moment, as the
  bytes of an SQLite file, taken while requests go on;
  `remoteDbRestore tName, tBytes` puts one back, after checking that it
  is a whole database (nothing changes when it is not), while requests
  go on: each works with the database before or the one put back, never
  a mix. (SQLite cannot have a file replaced under a request that has
  it open, so the one put back is a new file under the next number, and
  the one it replaced stays beside it until the next restore: a way
  back from a wrong one. An older file a request still has open is
  left until a later restore finds it closed.) Who may call a handler that gives a backup
  out, or takes one in, may read or replace all of it.

`remoteDataFolder()` is the folder the databases are in, inside the
state folder, for the server's user alone and outside what the web
server serves. The database library can be used directly too:

```
put revOpenDatabase("sqlite", remoteDataFolder() & "/stock.sqlite", , , ) into tDb
revExecuteSQL tDb, "PRAGMA busy_timeout = 5000"
```

The sample `sample/stock` in the kit's source is a stock list kept this
way, with a page that finds, adds, takes and removes:

```
python3 tools/remote/remote_kit.py deploy --app tools/remote/sample/stock --out ~/stock-try
python3 tools/remote/remote_kit.py serve --kit ~/stock-try --engine /path/to/oxt-beyond-server
```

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
holds the library's stores, users and files, not the data folder, and
`remoteDbBackup` is the way for a database `remoteDb` opens, and
`remoteDbRestore` for putting one back (a file a script opens itself is
its own to put back). A list kept in
MySQL or PostgreSQL is backed up with that database's own tools.

## Jobs by the clock

Work that is done by the clock and not for a caller (a tidy-up each
night, a report each week) is a handler of your application script like
any other. A small script in the `private` folder runs it:

```
<?lc
start using stack "jsoncodec.livecodescript"
start using stack "beyond-remote-server.livecodescript"
remoteApp "my-app.livecodescript"
remoteJob "nightlyTidy"
?>
```

and cron, or the host's "Cron Jobs" page, starts it as the web server's
user:

```
15 3 * * *  cd /path/to/private && /path/to/oxt-beyond-server jobs.lc
```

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

```
command placeOrder pItems
   ...
   remoteQueueAdd "sendReceipt", tOrder
end placeOrder

command sendReceipt pOrder, pTask
   remoteMail pOrder["email"], "Your order", ...
end sendReceipt
```

A task is a handler of your application script and a value for it (a
text or an array, 256 KiB at most). The handler is given that value and
an array about the task: `id`, `try` (1 the first time), `added` (the
seconds when it was added) and `user` (who was signed in to the call
that added it; nobody is signed in while a task runs). `the result` of
`remoteQueueAdd` is the task's id. A third parameter puts it off, in
seconds (thirty days at most). Name the handler in your script: a
caller who could name it could run any handler you have.

The tasks run later, from a small script in the `private` folder:

```
<?lc
start using stack "jsoncodec.livecodescript"
start using stack "beyond-remote-server.livecodescript"
remoteApp "my-app.livecodescript"
remoteQueueRun
?>
```

started by cron each minute, as the web server's user:

```
* * * * *  cd /path/to/private && /path/to/oxt-beyond-server queue.lc
```

`remoteQueueRun` runs what is due for 50 seconds at most (give it other
seconds as its parameter), and `the result` says what it did: `3 done,
1 to try again, 0 given up`. A host with no cron can have calls run the
queue instead: with `remoteSetOption "queueAfterRequests", 2` on the
page, one call in a minute runs what is due for up to 2 seconds (1 to
10) after its own work. The engine sends an answer when its page ends,
so that one caller waits that much longer.

What the library sees to:

- **A task is added only by a call that ended well.** What a call, a
  webhook's handler, a job or another task adds waits until it has
  ended, and is thrown away when it failed: a refused order sends no
  receipt, and a webhook the service sends again adds its task once.
- **Each task runs once**, whatever number of runners start at the
  same time.
- **A task that throws is tried again**, 1, 2, 4, 8 ... minutes later,
  6 hours apart at most, 8 times in all (the options
  `queueRetrySeconds` and `queueTries`). Then it is given up and kept
  among the failed, with the reference of its error in the log, until
  you put it back (`remoteQueueRetry id`) or take it out
  (`remoteQueueForget id`). A task that calls `remoteFail` is given up
  at once: what it said will not change by trying again.
- **A task whose run never ended** (its runner was stopped) is tried
  again after an hour, so no task should run that long.
- **`remoteCallKey` in a task** is the same text at every try of it:
  give it to a service that takes such a key (a payment provider's
  `Idempotency-Key`) so that a try that died half way does not do
  twice what it asked for.
- **At most 10000 tasks wait** (`queueMost`); a call that would add more
  fails.

A task writes nothing: what it puts or returns goes nowhere.
`remoteQueueStatus()` tells how the queue stands (`due`, `waiting`,
`running`, `failed`, `oldestDue` in seconds, `lastRun` in seconds ago),
and `remoteQueueTasks("failed")` lists tasks with their handler, tries,
times and last error, never their data: for a page of your own for the
people who run the server. A backup holds no tasks.

## Running the deployment: the admin screens

One line on the page gives whoever runs the server a set of screens to
run it from, in the screen player (the stack player, or a web page with
the web player), wherever they are:

```
remoteAdmin
```

Start a player with `remoteAdminHome`. Someone who is not signed in
with the `admin` role is shown a screen to sign in on, and nothing
else; once signed in they have:

- **Users**: every user, with roles, email and whether they can sign
  in, and a box to find a name. A user's screen sets their roles,
  disables them (which signs them out everywhere) and enables them,
  signs them out everywhere, mails them a reset code (when mail is set
  up and they gave an address), turns their two-step sign-in off (a
  lost phone), ends their keys for programs and removes them, once a
  box that says so is ticked. It lists where the user is signed in,
  the place used last first, and the teams they are in.
- **The queue**: the tasks given up, with their errors, and the tasks
  waiting. A task is tried again or forgotten from its own screen.
- **Errors**: the last hundred lines of the log, the newest first, and
  everything it says of a reference: the one a user was given with
  "The server could not complete the call" finds what went wrong. It
  needs the `logFile` option, as the web server's own error log is not
  for a page to read.
- **Requests**: the last hundred lines of the `auditFile`: when, from
  where, which call, who, the status and how long it took.
- **Two-step sign-in**: the admin's own (see "Two-step sign-in"): a
  key for an authenticator app, the recovery codes, new ones, and
  turning it off, each with a code. With it on, the sign-in screen
  asks for the code as well as the password.

`remoteAdmin "role:staff"` asks for another role. The calls are the
library's own (`remoteAdminHome`, `remoteAdminUsers` and the others of
that name), never your script's: the page cannot expose a handler of
one of those names while they are on. Each is refused to anyone
without the role, but the home screen and the sign-in screen, whose
password is tried five times in five minutes from one address at most,
and which says the same thing for a wrong password as for a user
without the role. What an admin changes is written to the log with
their name (`admin ann: disabled bob`). An admin cannot take their own
role away, disable themselves or remove themselves here, so the last
admin cannot lock everyone out. The first admin is made as any is (see
"Users and roles": the IDE's Users... button does it with no code).

On a web page:

```html
<link rel="stylesheet" href="beyond-screens.css">
<div id="admin"></div>
<script src="beyond-remote.js"></script>
<script src="beyond-screens.js"></script>
<script>
  BeyondScreens.play(document.getElementById('admin'), BeyondRemote.connect('remote.lc'), 'remoteAdminHome');
</script>
```

## Extensions: what the engine does not do by itself

The server engine comes with none of OXT-Beyond's extensions, and it
loads them all the same: libsodium, curl and the others of the
`Extensions` folder of an installed OXT-Beyond (inside the application,
under `Contents/Tools`, on a Mac). A deployment carries the ones its
application uses:

```sh
python3 tools/remote/remote_kit.py deploy --app ~/my-app --out ~/my-deployment \
    --with /opt/oxt-beyond/Extensions/org.openxtalk.library.sodium \
    --with /opt/oxt-beyond/Extensions/org.openxtalk.library.curl
```

Each goes into `private/extensions/` under its folder's own name: the
module, its licences and its native libraries for Linux, macOS and
Windows, so that a deployment made on one kind of computer runs on a
server of another. `remote_kit.py extension --kit ~/my-deployment
--from FOLDER` adds one to a deployment that is there already, in place
of the copy it had. The page, or the handler that needs it, then says
which it uses:

```
remoteUseExtension "org.openxtalk.library.sodium"
put sxVersion() into tVersion
```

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

```sh
python3 tools/remote/remote_kit.py secret --kit ~/my-deployment --name payments
python3 tools/remote/remote_kit.py secret --kit ~/my-deployment --list
```

The value is asked for and not shown, or read from the standard input
when that is no terminal (`... --name payments < key.txt`); it is never
given on the command line, where the shell's history would keep it.
`--list` prints the names and no value, and `--remove` takes one out.
The file is a name and a value on a line
(`payments = the-key-the-provider-gave-you`), so it can be written by
hand as well; a line that starts with `#` is a comment. Run the tool
on the server as the web server's user, or give the file to that user
afterwards (`chown`). A handler asks by name:

```
put "Bearer" && remoteSecret("payments") into tOptions["headers"]["Authorization"]
```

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

```
remoteSetOption "fetchHosts", "api.example.com"
```

```
function placeOrder pOrder
   local tOptions, tAnswer
   put "Bearer" && remoteSecret("payments") into tOptions["headers"]["Authorization"]
   put pOrder into tOptions["json"]
   put remoteFetch("https://api.example.com/v1/orders", tOptions) into tAnswer
   if not tAnswer["ok"] then remoteFail "upstream", "The order could not be placed."
   return tAnswer["json"]["id"]
end placeOrder
```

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

```
remoteExpose "placeOrder", "signedIn"
remoteOnce "placeOrder"
```

and the client sends a key with the call: a text of its own making,
the same whenever it sends that call again. The first call with a key
runs the handler, and its answer is kept. Every later call with the
key, from the same signed-in user, is given that answer again, and the
handler is not run.

In a stack:

```
put remoteNewKey() into tKey     -- kept with the order until the answer is in
put remoteCallOnce(tKey, "placeOrder", tOrder) into tReceipt
```

In a web page:

```js
const key = BeyondRemote.newKey();
const receipt = await remote.callOnce(key, 'placeOrder', order);
```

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

```
put remoteCallKey() into tOptions["headers"]["Idempotency-Key"]
```

`remoteTidy` clears the kept answers whose time is over, and a user who
is removed takes theirs along.

## Several calls in one request

A screen that needs five things when it opens can ask for them in one
request, and wait once. In a stack:

```
remoteBatchAdd "account"
remoteBatchAdd "savedQuotes", 10
remoteBatchAdd "priceLadder"
put remoteBatchSend() into tAnswers
if tAnswers[1]["ok"] then put tAnswers[1]["value"] into tAccount
```

(`tAnswers[2]["code"]` and `["message"]` say why a call failed;
`remoteBatchAddOnce` adds a call under a key.) In a web page:

```js
const [account, quotes] = await remote.batch([['account'], ['savedQuotes', 10]]);
if (account.status === 'fulfilled') show(account.value);
else say(account.reason.message);
```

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

```
<?lc
start using stack "../private/jsoncodec.livecodescript"
start using stack "../private/beyond-remote-server.livecodescript"
remoteApp "../private/shop-app.livecodescript"
remoteServeHook "paymentEvent", "payments-hook", "stripe"
?>
```

`paymentEvent` is a handler of the application script, `payments-hook`
the name of the secret the service showed you when you gave it the
page's address (`remote_kit.py secret --name payments-hook` keeps it),
and `stripe` how the service signs. The handler is given the event:

```
on paymentEvent pEvent
   if pEvent["json"]["type"] is "payment_intent.succeeded" then
      remoteStorePut "paid", pEvent["json"]["data"]["object"]["id"], the seconds
   end if
end paymentEvent
```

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

```
put "X-Shopify-Hmac-Sha256" into tHow["header"]
put "base64" into tHow["encoding"]
put "X-Shopify-Webhook-Id" into tHow["idHeader"]
remoteServeHook "orderEvent", "shop-hook", "hmac", tHow
```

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

```sh
python3 tools/remote/remote_kit.py hook http://127.0.0.1:8088/payments.lc \
    --kit ~/my-deployment --secret payments-hook --scheme stripe
```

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
its error log, or the `logFile` option; under IIS, which would send
standard error to the browser, `private/state/remote.log` unless
`logFile` names another file):

```
remoteLog "the provider made no checkout for order" && tOrder["id"] & ": status" && tAnswer["status"]
```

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

```sh
python3 tools/remote/remote_kit.py deploy --app tools/remote/sample/shop --out ~/shop-try \
    --with /opt/oxt-beyond/Extensions/org.openxtalk.library.curl
python3 tools/remote/remote_kit.py secret --kit ~/shop-try --name payments-key
python3 tools/remote/remote_kit.py secret --kit ~/shop-try --name payments-hook
python3 tools/remote/remote_kit.py serve --kit ~/shop-try --engine /path/to/oxt-beyond-server
python3 tools/remote/remote_kit.py provider --kit ~/shop-try --hook http://127.0.0.1:8088/payment-hook.lc
```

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

## Starters: four small applications to begin from

Beside the samples, the kit's source has four starters, each a whole
application of a few hundred lines to copy and change. Deploy one as
any sample (`remote_kit.py deploy --app tools/remote/sample/NAME --out
DIR`), serve it and open its page.

- **`sample/quiz`, a classroom quiz.** A quiz stack handed to students
  holds its answers, and anyone can read them out of it; here the
  students are given the screen player (a stack, or `play.html` in a
  browser) and nothing else. The first person to join is the teacher,
  who sets a class code, writes quizzes in plain text (a question on a
  line, its answers under it, `*` before the right one) and reads the
  marks, as a table and as lines for a spreadsheet. The questions go
  to the students without their answers, the marks are worked out on
  the server, and each student hands each quiz in once.
- **`sample/scores`, high scores and saved games.** A game that keeps
  its own high-score table can be given any score by anyone who edits
  its file or its request. Here a score is taken only for a game the
  server saw start, from the player who started it, once, and no
  higher than the time since it started allows; each player's saved
  game is theirs alone (`remoteMine`). Its page is a small game, Dot
  rush.
- **`sample/keyproxy`, a paid service asked with the server's key.** A
  stack or a page that holds a service's key gives it to everyone who
  has a copy. Here the key is a secret of the server (`ai-key`), a user
  must be signed in to ask, and each user has a share a day, counted
  from what the service says each answer used. It is written for
  Anthropic's Messages API (a question to Claude, `claude-opus-5-5`
  until `keyproxy-settings.txt` names another model), and the same
  shape fits any service paid for by a key: the address, the headers
  and what is read from the answer. Deploy it `--with` the curl
  extension and write the key with `remote_kit.py secret --name
  ai-key`. The service's own words about an error go to the log, never
  to the user. **It was written from Anthropic's documentation as it
  stood in December 2026 and has been run against a stand-in in the
  kit's check, not against the service**: ask it once yourself before
  you give it to users.
- **`sample/contact`, a contact form and a survey.** A form drawn by
  the web screen player, whose messages are kept on the server and
  mailed to the site's owner alone (the addresses are in
  `contact-settings.txt`), with one question of a survey beside them.
  Programs that fill in every form they find are kept out without
  asking a person to prove anything: a message is taken only from an
  address the form was shown to at least three seconds before, an
  address sends five an hour at most, and a message holds two web
  addresses at most. The owner (a user with the role `owner`) signs in
  on `owner.html` to read the messages, a hundred to a page, mark them
  answered, see how the survey stands and copy everything into a
  spreadsheet, in parts the screen players can show when there is
  much of it; a cell that a spreadsheet would run as a formula is
  given an apostrophe first.

## The web client: a module, its types, and a page of another site

`beyond-remote.js` is one file for a `<script>` element. The folder it
comes from (`tools/remote/client` here, `web-client` in the kit) has
the same as an ES module, `beyond-remote.mjs`, the TypeScript types of
both and a `package.json`, for a project that has a bundler. Its own
README says more.

```js
import { connect, RemoteError } from './beyond-remote/beyond-remote.mjs';
const remote = connect('/remote.lc');
```

A page that the server's own site serves is signed in by the session
cookie, which no script can read, and needs nothing more. Where a
cookie does not serve (a page of another site, for which browsers keep
fewer and fewer cookies; a browser extension; a worker; node), the
client signs in for a token, as a stack does:

```js
const remote = BeyondRemote.connect('https://api.example.org/remote.lc', {
  mode: 'token',
  token: sessionStorage.getItem('signIn'),          // one kept from before, or null
  onToken: function (token) {                       // the new one, or null once it is over
    if (token) sessionStorage.setItem('signIn', token);
    else sessionStorage.removeItem('signIn');
  }
});
```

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

## A program in Python

`beyond_remote.py` (`tools/remote/python-client` here, `python-client`
in the kit) calls the same handlers from a Python program: a job, a
script that fills a spreadsheet, another server. It is one file for
Python 3.8 or later that needs nothing beyond Python's own library,
under the MIT licence; its README says the whole of it.

```python
import os, beyond_remote

remote = beyond_remote.connect('https://example.org/remote.lc', key=os.environ['QUOTES_KEY'], retries=3)
for order in remote.call('listOrders'):
    print(order['number'], order['total'])
```

A program that runs for a user is best given a key for programs (see
"Keys for programs"), which the user can end on their own without a new
password. It can also sign in as a page does, keeping the session
cookie (the default) or a token (`mode='token'`). Calls sent again,
calls under a key, several calls in one request, uploads and links to
files are as in the web client, under Python's names (`call_once`,
`batch`, `upload`, `link_url`), and a refusal is a
`beyond_remote.RemoteError` with the same codes.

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

## Screens the server describes

The second sample, `sample/screens`, gives its users no file of its
own. Its front end is the **screen player**,
`player/remote-player.livecodescript` (in a kit:
`client/beyond-remote-player.livecodescript`): one open stack, the same
for every application. It asks the server for a screen, draws what the
answer describes, and sends what the user entered back with the next
call. Deploy the sample (`remote_kit.py deploy --app
tools/remote/sample/screens --out DIR`), serve it, open the player in
the IDE and give it the address of `remote.lc`. Start it with
`screenWelcome` for the shop tour (a catalogue, an order priced on the
server, a review, a confirmation, a sign-in and an account only a
signed-in user may open), with `screenShowcase` for the newer controls
(a table of products, radio buttons, a picture, hints, and errors the
server puts beside the fields; the player of this release), or with
`screenStart` for the one-screen order form. Whichever you start
with, its buttons lead to the other two.

A screen is the value a handler returns, and it is data:

```json
{ "screens": 1, "title": "Order",
  "controls": [
    { "type": "field",  "name": "quantity", "label": "Quantity", "value": "250" },
    { "type": "list",   "name": "finish", "choices": ["plain", "gold"], "value": "gold" },
    { "type": "label",  "name": "total", "text": "" },
    { "type": "button", "name": "quote", "text": "Quote", "call": "screenQuote" } ] }
```

The kinds are `heading`, `label`, `field`, `area`, `password`,
`checkbox`, `list` and `button`. A button with `"call"` calls that
handler with one parameter, an array of the values of the screen's
input controls by name (or of those its `"send"` lists). The answer is
what to show next: `"controls"` replaces the screen, `"set"` (name:
new text) changes the controls named, `"message"` goes to the status
line.

A player from this release also knows:

- `radio`: one of its `"choices"` (up to 20), shown as radio buttons;
  its value is the choice's text.
- `table`: `"columns"` (1 to 12 headings) and `"rows"` (up to 500, each
  a list of one-line cells, no tabs); the user can choose a row, and
  its value is the row's number.
- `image`: `"data"`, a PNG, JPEG or GIF picture in base64 (up to about
  384 KB), shown no wider than the window; its `"text"` is shown when
  the pointer rests on it. Only a new screen changes an image.
- `"hint"` and `"error"` on an input control: a line of help, and a
  line in red saying what is wrong with its value, under it.
- `"errors"` beside `"set"` and `"message"`: names and lines of what is
  wrong, put under the controls named (and taken away from the
  others), the values the user entered kept:

```json
{ "screens": 1, "errors": { "quantity": "Enter a number from 1 to 10,000." },
  "message": "Please check the order." }
```

An older player refuses a screen with any of these whole and keeps the
one before it, so give them to users of the new player; every screen an
older player shows, this one shows as it did.

What the player promises, and the check holds it to
(`remote_check.py`, the screens leg, with a hostile server; the rules
in its text by `test_remote_kit.py`):

- **It runs nothing it is sent.** No text of the server's is handed to
  the engine to run, to work out or to send as a message, and no
  control it makes has a script or a behavior. This is the line that
  keeps the design inside the GPL without argument: what crosses the
  network is data for a published program, never a program.
- It draws only the kinds above, sets only the properties written out
  in its `rpDraw`, and puts every text in as plain text: markup shows
  as it was written, and a list's lines are lines whatever they start
  with.
- A screen it does not understand whole is refused whole (a kind or a
  key it does not know, a name that is not a plain name or is one of
  its own, two controls of one name, more than 200 controls, too long
  a text, a call that is not a handler's name), and the screen before
  it stays.
- A button can only call a handler of the server by name. Which
  handlers can be called is the server's list (`remoteExpose`).
- A password is asked for in the engine's own dialog and never put in
  a field.

The player also runs as a web standalone, as it is: build one from
it with Remote Client Library and JSON Codec Library included, and
serve it from the site of the page it calls.

### The screen player for a web page

`client/beyond-screens.js` (in a kit: `web-client/beyond-screens.js`)
plays the same screens in any browser, with no standalone to
download: one MIT file beside `beyond-remote.js`, and a stylesheet,
`beyond-screens.css`, in OXT-Beyond's colours (dark too, when the
browser is), which a page may leave out or replace. The sample has its
page, `site/play.html`: deploy the sample, serve it and open
`play.html` (`#screenWelcome`, `#screenShowcase` or `#screenStart`
chooses where it starts).

```html
<link rel="stylesheet" href="beyond-screens.css">
<div id="app"></div>
<script src="beyond-remote.js"></script>
<script src="beyond-screens.js"></script>
<script>
  BeyondScreens.play(document.getElementById('app'), BeyondRemote.connect('remote.lc'), 'screenStart');
</script>
```

`deploy` puts the kit's copies in place of the files a site has of
those names, as it does `beyond-remote.js`. `play` gives back the
player: `ask(call, values)`, `show(screen)`, `press(name)`,
`value(name)`, `values()`, `controls()`, `status()` and `close()`;
`BeyondScreens.problem(screen)` says why a screen would be refused.

It is held to the stack player's rules, by the same limits and in the
same words, and the check sends it every screen the stack player must
refuse (`remote_check.py`, the screens leg with node, and in a real
browser the browser leg):

- **No text of the server's becomes HTML**, a script, a style, an
  address or the name of an element or an attribute. Every text goes
  in as text or as a field's value: markup shows as it was written. The
  ids are the player's own, never a control's name.
- A picture is shown from a `data:` address the player writes from the
  picture's own bytes, and only when they begin as a PNG, a JPEG or a
  GIF does (never SVG, which can hold script). A page whose
  Content-Security-Policy names `img-src` lets `data:` in for it.
- A list is a list box, a radio control radio buttons, a table a table
  whose rows are chosen with a radio button each (by keyboard too), and
  a password is typed into a password box of the page, which password
  managers know, where the stack player asks in a dialog. That is the
  one difference.
- Return in a one-line field presses the first button that calls, and
  a second press while an answer is on its way sends nothing for thirty
  seconds, as in the stack player. A new screen puts the keyboard's and
  a screen reader's place on its title; hints and errors are tied to
  their controls (`aria-describedby`, `aria-invalid`), and the status
  line is read out as it changes.

What it is not: a way to send stacks or script to a client. If an
application needs a control the player does not have, the control is
added to the player, in the open, for every application.

### Screens made in a few lines

A screen is an array, and the library has helpers that make one, so a
handler need not spell out its keys:

```
function screenOrder
   local tScreen
   put remoteScreen("Order") into tScreen
   remoteScreenAdd tScreen, "field", "quantity", empty, "Quantity", 250
   remoteScreenAdd tScreen, "list", "finish", empty, "Finish", "gold"
   remoteScreenChoices tScreen, "finish", "plain" & return & "gold"
   remoteScreenSet tScreen, "quantity", "hint", "From 1 to 10,000."
   remoteScreenButton tScreen, "quote", "Quote", "screenQuote"
   return remoteScreenAnswer(tScreen)
end screenOrder
```

`remoteScreen(title)` starts a screen with its title as a heading;
`remoteScreenAdd` adds a control (its kind, name, text, label and
value); `remoteScreenButton` a button that calls a handler with the
values of the controls it names (all of them when it names none);
`remoteScreenChoices` gives a list or radio control its choices;
`remoteScreenTable` adds a table from an array or from lines of cells
with tabs; `remoteScreenSet` sets one key of a control (a hint, an
error); `remoteScreenSay(message)` answers with a line on the status
line alone. `remoteScreenAnswer` is what a handler returns: it has every
text of the screen written as a JSON text, so that a name of digits, a
code like "007" or a price like "12.50" is never taken for a number. A
handler that answers `"errors"` puts them in the array itself and
returns it through `remoteScreenAnswer` too. The admin screens and the
quiz and contact starters are made this way.

## Keeping a private script out of what you give out

Two tools look for the mistake that undoes all of the above: a private
script that ends up where a client can read it.

**The mark.** Put this line, on its own, in every script that stays on
the server (the sample's `quote-app.livecodescript` has it):

```
-- beyond-remote: server-only
```

The IDE's Standalone Builder then refuses to build a standalone that
would hold that script: as the script of the stack or a substack, in
the stack's saved file, as one of its stack files, or among the Copy
Files of the Standalone Settings (a folder listed there is looked
through). It says which script and builds nothing. A stack with no such
line builds exactly as before. What it does not see: a script changed
but not saved in a card or a control, a file over 32 MB, a build sent
straight to a device with Test, and a script from which the line was
taken out.

**The check.** For your own application, shaped as the sample is
(`site/`, `private/` and, if you have a stack front end, `client/`):

```sh
python3 tools/remote/remote_kit.py deploy --app ~/my-app --out ~/my-deployment \
    --site-path /srv/my-app/site --engine-path /opt/oxt-beyond-server
python3 tools/remote/remote_kit.py check --kit ~/my-deployment
```

`deploy` writes a deployment (your files, the kit's libraries, the
extensions named with `--with`, an empty `private/state`, web server
settings with your paths) and checks it,
leaving nothing behind if something is wrong; `check` looks through one
that exists. Reported as wrong: `private` inside `site`; a script, a
stack or an editor's leftover file in `site`; a marked file in `site`
or `client`; a line of a private script found word for word in a file
that is given out; a page that loads a script from inside `site`; a
state folder other users of the server can read; an extension that a
script asks for and the deployment does not carry; a secrets file
where clients can get it, or that other users of the server can read;
a secret's value in a file that is given out; a page that serves calls
and sends something before its `<?lc` (its headers are lost). It warns
of a page that sends something after its last `?>`, such as the line
end of a page saved with Windows line ends. It reads files and
runs nothing, and it cannot find a rule you restated in other words in
a client, or a web server set up differently by hand.

**From the IDE.** `ide/remote-deploy.livecodescript` (in the kit's `ide`
folder) is a stack that does the same for one application script
without the command line: open it in the IDE (`go stack` and its path
in the Message Box, as above),
choose your script, a kit folder and an empty folder to write to, and
click each handler that a client may call (once for anyone, twice for
signed-in users only). Deploy writes `site/remote.lc` with those
handlers, your script in `private/` with the mark added to the copy,
the libraries, the web server settings and an empty state folder. Your
script is read as text and never run, and nothing is written outside
the folder you chose.

**The look from outside.** Once the deployment is on your server, look
at it as anyone on the network can:

```sh
python3 tools/remote/remote_kit.py probe https://example.org/remote.lc --kit ~/my-deployment
```

It sends a few dozen requests that sign nobody in and change
nothing, and says what is wrong: an address that is not https, a page
that the web server hands out as text in place of running it, a
request that is not a call or comes from another site's page and is
answered all the same, a session cookie a script could read, and above
all a private file that can be fetched (it tries each file name of
your `private/`, the secrets file among them, beside the page, in a
`private` folder beside and above it and at the top, with `..` as an
attacker would send it) or a private folder that lists its files. This is the check that sees a web server
set up by hand. Run it against your own server only.

## What the server library promises

Each line has a check in `tools/ci/remote_check.py`.

- **Only named handlers can be called.** A request's handler name is
  looked up in the list `remoteExpose` made. Nothing a request sends
  reaches `do`, `value` or `send`.
- **A script error says nothing about the script.** The client gets
  "The server could not complete the call." and a reference; the error
  stack goes to the server's log (standard error, or the `logFile`
  option; under IIS `private/state/remote.log` unless `logFile` names
  another file) under that reference. `remoteFail` is for errors the
  user is meant to read.
- **A page's own errors go to the log too.** From the line that uses
  the library the engine's `errorMode` is `"stderr"`, unless the page
  had set one before it: a page that fails before `remoteServe` (a
  mistyped line, a file that is not there) shows its caller nothing of
  the server. To see such an error on the page while you write it,
  `set the errorMode to "inline"` after the line that uses the library.
  Under IIS, which sends standard error on to the browser, it is
  `"quiet"` instead (where the page had left it `"inline"` or set
  `"stderr"`), and such an error is kept nowhere: run the page with
  `remote_kit.py try` to see it.
- **The application script must be out of the web server's reach.**
  When it is under the document root, `remoteServe` answers every call
  with an error and logs why.
- **A task in the queue is added only by a call that ended well, and
  runs once.** What a call, a webhook's handler, a job or a task puts in
  the queue is thrown away when it fails; a task is taken by one runner
  of however many, tried again after it throws, later each time, and
  given up after its tries. Nobody is signed in while one runs.
- **The admin screens show nothing to anyone without their role.**
  With `remoteAdmin` on, every admin call but the sign-in screen and
  the home screen (which shows the sign-in screen to anyone else) is
  refused to a caller without the role, as any call exposed for a role
  is; the screens' calls go to the library's own handlers, never along
  the message path, and a page cannot expose a handler of theirs. An
  admin's changes are written to the log with their name.
- **A webhook's handler runs only for a request that is signed
  right, and once for a delivery.** `remoteServeHook` looks at nothing
  of a request before its signature, compares it in a time that tells
  nothing, and holds a signed time to five minutes of the server's. A
  delivery with an id that was handled is answered as it was; one
  whose handler failed is handled when it is sent again. No client can
  call the handler: it is not in the list `remoteExpose` made.
- **A handler's note is one line of the log, without a secret.**
  `remoteLog` writes whatever text it is given as a single line, 2000
  characters of it at most, and leaves out a text that holds a secret
  the request asked for.
- **A link gives one file, whole or not at all, and never as a page of
  the site.** A link made with `remoteFileLink` is answered only while
  its signature is this server's and its time is not over; nothing in
  it can be changed without that showing. A file is served as what its
  own first bytes say: only a picture is shown, and everything goes out
  with `nosniff` and a `Content-Security-Policy` under which nothing
  runs. A server whose handlers have made no link answers a GET as it
  did before there were links.
- **Signed-in calls need a session and its token.** `remoteSignIn`
  marks the session; a handler exposed as `"signedIn"` then runs only
  with the session's cookie and the token the server gave (the
  `X-Beyond-CSRF` header, which both clients send by themselves).
  Sessions start in `the sessionStrictMode`, with an HttpOnly,
  SameSite=Lax cookie that is Secure over https.
- **A sign-in gives the session a new id**, and so does a sign-out. A
  session that was open before (whose id someone else may have seen,
  or put into the browser) is ended; what your script kept in
  `$_SESSION` moves to the new one at a sign-in and is dropped at a
  sign-out.
- **A sign-in is not held to an address.** A phone that goes from one
  network to another stays signed in, by cookie and by token: what
  holds a session is its cookie and its token, and what ends one is a
  sign-out, its lifetime, or `remoteSignOutEverywhere`. (Calls are
  counted by address; sign-ins are not kept by it.)
- **Other sites' pages are refused** unless their origin is listed
  (`remoteSetOption "allowedOrigins", ...`).
- **A handler named with `remoteOnce` runs once for a key.** However
  often and however close together the call arrives, for as long as
  the key is kept; where the key cannot be kept, the call is not run.
  One user's key is never another's, and the answer that is given
  again was looked through for secrets like any.
- **Several calls in one request are each a call.** Each goes through
  its own sign-in, role, parameters and limits, and is counted; a list
  that is not all calls runs none of them; after a sign-in or a
  sign-out the rest are not run.

- **An address may call so often and no more.** 600 calls a minute
  until `remoteSetOption "rateLimit", "count/seconds"` says otherwise,
  and `remoteLimit "signIn", 5, 300` for a handler that must not be
  tried often (a call in which the application signs the caller in,
  `remoteSignIn`, is not counted against that handler's limit: a
  sign-in that works is no try at a password). Past that the answer is
  429 with `Retry-After`. Behind a
  proxy, name the header it puts the caller's address in
  (`clientAddressHeader`), or every caller counts as the proxy.
  An IPv6 address is counted by its network (its first four groups, a
  /64), since one subscriber has all of one.
- **A request is short and shallow.** A body over 64 KB is refused
  (`remoteSetOption "maxRequestBytes", ...` for a page that takes
  more: reading JSON costs the engine time, about half a minute for a
  megabyte), and so is one with lists more than 32 deep.
- **An exposed handler says `return`.** One that ends without it
  answers with whatever the engine's `the result` held last, which can
  be the words of a failed `open file` or a database error. Return a
  value, or `return empty`.
- **A signed-in user may call so often, when you say so.**
  `remoteLimit "report", 10, 3600, "user"` counts a handler's calls for
  each user, from whatever addresses they come, and
  `remoteSetOption "userRateLimit", "count/seconds"` counts all of a
  user's signed-in calls. Nothing is counted for a user until the page
  asks.
- **An account's password may be tried so often and no more.** Twenty
  wrong passwords for one name in fifteen minutes, from whatever
  addresses, and `remoteUserCheck` and `remoteUserSignIn` answer false
  unchecked until the time is over (the `signInTries` option;
  `remoteUserTriesWait` says how long). No password is worked out for
  a refused try, so the tries cost the server nothing. A wrong code of
  two-step sign-in is counted with them.
- **A user who has two-step sign-in on needs a code as well.**
  `remoteUserSignIn` answers false for the password alone, by its old
  two-parameter call too, and each code is taken once.
- **A key for programs is no more than its user, and often less.** It
  makes the calls it was made for, for the days it was made for, never
  an admin screen's and never another key; it is kept as a hash, and
  is refused while its user is disabled and once they are removed.
- **A user can see where they are signed in, and end one.**
  `remoteSignIns` lists a user's sign-ins with where and with what,
  never a token or a session id, and `remoteSignInEnd` ends one; it
  keeps itself short, and leaves alone a sign-in from before it.
- **What is a team's own is the team's alone.** `remoteTeamStore`
  names a store for one team, `remoteTeamAllows` says who is in it,
  an invitation works once and is kept as a hash, a team keeps an
  owner, and a removed user or team takes its places with it.
- **A sign-in code is mailed to a confirmed address alone.**
  `remoteUserSendSignInCode` sends one to no other, answers the same
  for every name, and the code works once, for a quarter of an hour at
  most, with two-step sign-in still asked for.
- **A value is never SQL.** `remoteSqlRun` and the rest give the
  database each value apart from the SQL, as UTF-8; a transaction a
  request leaves open is undone; and a migration's step runs once,
  whatever requests come at once, and is never changed after.
- **Another account signs in only the browser that began it.** A
  sign-in with Microsoft, Google, GitHub or Apple is tied to its
  browser and to a state kept once for ten minutes, its code is taken
  from the server with PKCE, its ID token is held to its issuer, client,
  time and nonce, and an app is handed over to with its verifier
  alone, never a token in an address.
- **Your script can count for everyone together.**
  `remoteTooMany("sign-in" && tName, 20, 900)` counts one more and
  returns 0, or the seconds to wait once there have been more than 20
  in 15 minutes, whatever addresses they came from: what holds when
  one account's password is tried from many addresses at once. Decide
  what to do with it with care: anyone can run a name's count up, and
  refusing on it keeps the name's owner out for as long.
- **A user can be signed out everywhere.**
  `remoteSignOutEverywhere tUser` ends every session and every sign-in
  token of that user, wherever they were made: for a password that was
  changed or an account that was closed. The caller is signed out with
  the rest; `remoteSignIn tUser` after it keeps that one signed in.
- **What is a user's own goes with the user.** `remoteUserRemove`
  removes the stores and files `remoteMine` named for the user, and a
  user's record has an id of its own in those stores' names: the next
  user of a removed user's name never comes upon what the first kept.
- **On a server you share, give the files to the web server's user.**
  A kit is written so that it can be copied: the files under
  `private/` are readable by every user of the computer until you
  `chown` them to the web server's user and `chmod -R go-rwx private`.
  `private/state` is made for its user alone, and `check` says when
  it is not, and warns of scripts under `private/` that every user of
  the computer can read where the state folder is another account's
  (the web server's user's).
- **A stack's call is not led on by a redirect.** A call to an address
  that answers with a redirect fails with the code `redirect`, and
  neither its sign-in token nor its session's cookie is sent to where
  the redirect leads. Connect to the `https://` address itself, not to
  one that redirects to it. (So in a desktop app, where libURL makes
  the request. A phone's and a browser's own networking follow
  redirects by their own rules, which script cannot change.)

- **A password is never kept.** `remotePasswordHash` gives the text to
  keep in its place (salted PBKDF2-HMAC-SHA256, 600000 rounds), and
  `remotePasswordMatches` checks a password against it.
- **A password can be kept as Argon2id.** With the sodium extension in
  the deployment and `remoteSetOption "passwordScheme", "argon2id"`,
  `remotePasswordHash` gives libsodium's own text
  (`$argon2id$v=19$m=65536,t=2,p=1$...`). Hashes of both kinds match
  whatever the option says, and a user's is made anew in the page's
  kind at the next sign-in. A hash that asks for more than a gigabyte
  of memory or ten passes is answered false, unworked.
- **An app that is no browser signs in for a token.** A stack that
  connects with `remoteConnect tUrl, "token"` gets a token from the
  sign-in in place of the cookie and sends it with each call
  (`remoteSignInToken()` to keep it between runs,
  `remoteSetSignInToken` to give it back). The server keeps the
  token's digest and when it runs out (`tokenLifetime`, thirty days),
  never the token. With `remoteSetOption "tokenRenew", true` a token
  that is used lasts on: one with less than half its lifetime left is
  given a whole lifetime again by a call that comes with it, so an app
  in use stays signed in and one left alone for a lifetime does not.
- **An extension is loaded by a name the page or the script wrote.**
  `remoteUseExtension` takes a folder's name of letters, digits and
  `. _ -` from `private/extensions`, and nothing a request sends
  reaches it unless your handler hands it there.
- **A call out goes only where the page said.** `remoteFetch` asks a
  host of the `fetchHosts` option and no other, over https unless the
  page wrote `http://`, follows no redirect, and ends at its timeout
  and at its size. Asked for any other host it throws before a byte
  leaves.
- **An answer does not carry a secret.** One that holds the value of a
  secret the request read with `remoteSecret` is replaced by the code
  `internal`, and the log names the secret. A net under a mistake: it
  knows the value as it is and as JSON writes it.
- **A letter goes to a mail server over TLS or not at all.** With the
  `mailServer` option, neither the name, the password nor the letter is
  said to a server that has not turned to TLS with a certificate the
  machine trusts.
- **An audit file, when asked for** (`auditFile`): a line for every
  request with the time, the address, the call, the user, the status
  and how long it took.

The library keeps its counts, tokens and the session files in `private/state`,
which the web server's user must be able to write to and nobody else
(`chown www-data private/state`; `remote_kit.py make` creates it with
mode 700).

What it does **not** do yet: keep anything in memory between calls
(each call is a new process), or keep your users for you (that is your
application's database). PLAN.md has the list.

## The web server

`webserver/apache-site.conf` is the settings of a site for Apache 2.4,
and the check runs through an Apache set up with that very file.
`webserver/nginx-site.conf` is the same for nginx with fcgiwrap, and the
check runs through those two as well. `webserver/caddy-site.conf` is the
same for Caddy 2 with fcgiwrap, imported inside the site's block (Caddy
gets the certificate itself), and the check runs through a Caddy too, over
http and https. Caddy follows a link inside `site/` and has no setting
that refuses one; the kit's check refuses a link that leads out of it.
`webserver/iis-web.config` is the same for IIS on Windows with its CGI
module: copy it into `site\` as `web.config` (`deploy --engine-path
C:\oxt-beyond-server` writes the engine's path into it), and its first
lines say what a server needs once: the CGI feature, the engine allowed
as a CGI program, and the rights of IIS's anonymous user, IUSR, which
runs the pages. IIS takes what a CGI program writes to its error output
into its answer, ahead of the page's headers (a line shaped like a
header reaches the browser as one; any other spoils the answer), where
other servers keep it in their error log: under IIS the library never
writes there.
Its log goes to `private\state\remote.log` unless `remoteSetOption
"logFile"` names another file, and a page's `errorMode` is `"quiet"`
rather than `"stderr"`, so a page's own errors are seen by running it
with `remote_kit.py try`. The check runs through an IIS site set up with
that very file on the Windows build. Every one of them names the engine
`oxt-beyond-server`, its name in a server zip; a zip from before that
name has it as `livecode-community-server` alone, so name that instead
for one of those (the container and a shared host's `lc.cgi` take
either). Three things matter whatever the server:

- Its document root is `site/`. `private/` is beside it, never in it.
- **The engine must be reachable through a `.lc` page only.** Named by
  its own address (`/oxt-server-cgi/oxt-beyond-server/any/file`)
  the engine runs any file of the site as a page and prints one that is
  no page as it is. The Apache file refuses that with
  `Require env REDIRECT_STATUS`.
- HTTPS only, and a limit on the size of a request.

### Publishing with a way back

On a server of your own (Linux or macOS), `publish` keeps each version
you put up as a release beside the others, and `rollback` goes back to
the one before in a moment:

    python3 remote_kit.py publish --app ~/my-app --to /srv/my-app \
        --engine-path /opt/oxt-beyond-server --probe https://example.org/remote.lc
    python3 remote_kit.py rollback --to /srv/my-app
    python3 remote_kit.py releases --to /srv/my-app

```
/srv/my-app/releases/20261216-021500/   a release, laid out as "deploy" lays one out
/srv/my-app/shared/private/state/       what every release keeps: stores, users,
                                        files, databases, sessions
/srv/my-app/shared/private/remote-secrets.txt
/srv/my-app/current -> releases/20261216-021500
```

- **The web server serves `current/site`**, and the settings in each
  release's `webserver/` already say so. `publish` checks a release as
  `deploy` does before anything changes, then moves `current` onto it
  in one rename: each request is answered by the old release or the
  new one, never by a mix of their files, and none waits. nginx
  follows the `current` link and no link inside `site/`; so does
  Apache, as long as the server's own `<Directory />` follows links
  (Apache's default, and Debian's and Ubuntu's, do). Caddy follows it.
- **What the application keeps is shared.** Each release's
  `private/state` and `private/remote-secrets.txt` are links into
  `shared/`, so users, stores, files and databases are there in the
  next release as they were. `secret --kit /srv/my-app/current` keeps
  a secret for them all; `backup --state /srv/my-app/shared/private/state`
  backs them up.
- **`--probe` looks before it leaves it**: once the release is
  current, its page is looked at as `probe` does, and when anything is
  wrong `current` goes back to the release before, at once, and the
  release that answered wrong is removed: no rollback leads to it. A
  page that cannot be reached at all (refused, timed out, a
  certificate that is not good) counts as wrong.
- **`rollback`** leads `current` to the release before it, or to the
  one `--release` names (forward again, say). Five releases are kept
  (`--keep`), and always the current one and the one before it.
- **Files go back; data does not.** What a newer release wrote stays
  when you roll back, and the older script must be able to read it. A
  release that changes a database's tables (a new step for
  `remoteSqlMigrate`) is refused by the script before it (`it is of a
  later script`), so take a backup (`remoteDbBackup`) before
  publishing it, and put it back with the rollback if you must.
- Give `/srv/my-app` to the account you publish as, and
  `shared/private` to the web server's user as for any deployment.
  Windows gives links between folders to few accounts: there, `deploy`
  into a new folder and point the web server at it.

### A site you have already

A back end does not need a site, or a virtual host, of its own. Its
page can be in any folder of a site that runs `.lc` pages with
OXT-Beyond Server, under any name that ends in `.lc`, and a site can
have as many as you like:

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

  ```
  <Files "oxt-beyond-server">
      Require env REDIRECT_STATUS
  </Files>
  ```

`beyond-remote.js` is for web pages alone. A back end that only stacks
call does not need it.

### A shared host

On a shared host (cPanel and the like, on Apache or LiteSpeed) you have
a web folder and a home folder, and the web server's own settings are
not yours to change, so neither settings file above can be used. The
tool lays a deployment out for such a host:

    python3 remote_kit.py shared --kit FOLDER --out NEW-FOLDER \
        --web-path /app \
        --private-path /home/you/beyond-remote/app \
        --engine-path /home/you/oxt-beyond-server

It writes `web/` for the web folder, `outside-web/` for a folder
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
  name, and answer "Not found" to every other address. That keeps the
  rule above: the engine is reached through a page only.
- The `.lc` pages themselves go to `outside-web/site/`, beside
  `private/`. Nothing in the web folder is a page or a script.
- **When the page answers with the host's error page (status 500)**,
  run `remote_kit.py probe` on its address. `lc.cgi` says in a line
  what is not in its place (the engine, its mode, a C library the
  engine needs, the page), and the probe shows the line, or says that
  `lc.cgi` itself is not run (its mode must be 755, with Unix line
  ends) or that the host refuses a line of `.htaccess`.
  `SHARED-HOSTING.txt` has the list.
- The paths are written into `lc.cgi` as they are, so they may hold
  letters, digits, `.`, `_`, `-` and `/` only. Anything else is refused.
- A host whose C library is older than the engine needs can still run
  it: `SHARED-HOSTING.txt` says where to put a newer set, which
  `lc.cgi` then starts the engine through. The host's own libraries
  are not touched.

The live demo at openxtalk.org/remote/ runs this way, on LiteSpeed. The
check lays the sample out so, runs its `lc.cgi` as a web server does
(Linux and macOS), and asks a real Apache that reads its `.htaccess`.
An `.htaccess` made by a kit of December 2026 refuses every page with a
403 on Apache: make the files again and upload the new one.

`webserver/Dockerfile` makes a deployment a container image: Debian's
Apache with the same settings file, the engine from the Linux server
zip (unzipped into a folder named `server` inside the deployment),
`site/` and `private/` as root's, and `private/state` as a volume that
is the web server's user's alone. Its first lines say how to build and
run it; the check builds it and runs through the container too. The
image holds your private scripts: keep it where you would keep them.

## The protocol

One `POST` to the page, `Content-Type: application/json`, with the
header `X-Beyond-Remote: 1`:

```json
{"v": 1, "call": "quoteFor", "params": [250, "gold"]}
```

`params` is an array of up to eight parameters, or any other JSON value
as the one parameter. The answer:

```json
{"v": 1, "ok": true, "result": {"total": 2374.24, "each": 9.5}}
{"v": 1, "ok": false, "error": {"status": 404, "code": "no_such_call", "message": "There is no such call."}}
```

with the HTTP status of the error (400, 401, 403, 404, 405, 409, 413,
415, 422, 429, 500), or always 200 when the request has
`X-Beyond-Remote-Errors: body` (the stack client sends it, since not
every engine gives a script the body of an error answer). An answer that
a session had a part in also carries `"csrf"`, the token for the next
call. `remote.hello` is the one call the library answers itself: it
starts the session and says who is signed in.

A client that sends `X-Beyond-Remote-Auth: token` gets no cookie: its
sign-in's answer carries `"token"`, which it sends back as
`X-Beyond-Token` with later calls, and no `X-Beyond-CSRF` is needed.
A key for programs (`brk_` and 64 more letters and digits) goes in the
same header, and the call is then its user's (see "Keys for
programs").

A call can bring a key, `"once"`: 16 to 128 letters, digits, `-` and
`_`. For a handler the page named with `remoteOnce`, the first call
with a key is run and its answer kept, and a later one is answered
with it, `"again": true` beside `"ok"`; for any other handler the key
is not looked at.

```json
{"v": 1, "call": "placeOrder", "params": [{"tea": 2}], "once": "5f0c1d7e9a3b4c2d8e6f1a0b9c7d5e3f"}
```

The errors of a key have the status 409 (`once_running`, with a
`Retry-After` header; `once_unfinished`; `once_done`) and 422
(`once_mismatch`).

A request with `"calls"`, a list of calls, in place of `"call"` is
answered with a list of answers in the same order, each the answer its
call would have had alone, its `"status"` inside it when it is an
error:

```json
{"v": 1, "calls": [{"call": "account"}, {"call": "savedQuotes", "params": [10]}]}
{"v": 1, "ok": true, "results": [{"v": 1, "ok": true, "result": {"name": "ada"}},
                                {"v": 1, "ok": false, "error": {"status": 401, "code": "sign_in", "message": "Sign in first."}}]}
```

The status of that answer is 200 whatever became of each call; a
request that is refused whole (too many calls, a list that is not all
calls) is answered as one call is. `"csrf"` and `"token"` stand beside
`"results"`. A call that was not run because one before it signed
someone in or out has the code `not_run` (409).

A webhook's page (`remoteServeHook`) speaks the service's protocol and
not this one: any `POST`, whatever its content type, with the
signature its scheme names, and no `X-Beyond-Remote` header. Its
refusals are written as errors are above, with their HTTP status
always: 401 `bad_signature`, 405 `method` (with `Allow: POST`), 411
`length`, 413 `too_large`, 429 `too_many`, 409 `once_running` and
`once_unfinished` for a delivery that is being handled or was left by
a request that died, 422 with the code `remoteFail` gave, and 500
`internal`. A delivery that was handled is answered 200 with
`{"v":1,"ok":true}`, or with what its handler returned.

An upload is a call whose file comes after it, as it is: `Content-Type:
application/octet-stream` and the same `X-Beyond-Remote: 1`, and a body
of the call's length in bytes (digits, no sign and no nought before
them), a line's end (one byte, 10), the call, and the file's bytes to
the end of the request. The call is one call, written as above, with
`"params"` a list in which the file's place is `null`, and `"file"`:
that place, 1 for the first:

```
60
{"v":1,"call":"addPhoto","params":["holiday",null],"file":2}<the bytes of the file>
```

It is answered as the call would be, and in everything else it is a call
(the session's token, a sign-in token, the limits, a key). The bytes go
only to a parameter the page described as a file (422, `bad_params`,
otherwise), and a body that is not made so is refused (400,
`bad_request`). A server from before uploads answers any request of
that type 415 `content_type`, which is how a client tells: it asks with
`remote.hello` sent as an upload, `"params": [null]`, `"file": 1` and
no bytes.

A link to a file (`remoteFileLink`) is no call either: a `GET` or a
`HEAD` of the page with `l=` in its address, answered with the file and
not with JSON. 200 with the file, 206 with the part a `Range` header
asked for, 304 when `If-None-Match` names the file's `ETag`, 416 for a
part that is not there; and in plain words for whoever followed it, 404
for a link that is not this server's or whose file is gone, 410 for one
that has run out, 429 past the address's limit. The text after `l=` is
`<when it ends>.<"-" or "d">.<the record, 80 hex digits>.<a name, base64url>.<an HMAC-SHA256, base64url>`;
it is made and read by the server alone, and a client passes it on as
it came.

## Licences: what stays private, what does not

- The **application script** and everything else in `private/` runs on
  your server and is given to nobody. The GPL places no condition on
  running a program, and "mere interaction with a user through a
  computer network, with no transfer of a copy, is not conveying"
  (section 0). OXT-Beyond is GPL version 3, not the Affero GPL.
- **`beyond-remote.js`** is under the MIT licence so that a web page of
  any licence can include it. It holds no engine code. So is
  **`beyond_remote.py`**, for a Python program of any licence.
- A **stack** that calls the server, built into a standalone, is
  distributed with the engine and is under the GPL like any standalone,
  with its scripts. Only what it calls stays private.
- Do **not** send stacks or scripts from the server to an engine client
  to run (`go stack URL`, `do` of downloaded text): that hands the
  script to the user, and treat it as under the GPL.
- Giving someone else the server (an "on-premises" copy of `private/`
  with the engine) is distributing it. Ask a lawyer first.
