# Beyond Remote: implementation plan

Written 2026-12-10. The idea and the licence analysis are in the
project's files, `private-server-apps/private-logic-on-the-server.md`;
this is how it gets built and what must be true before any of it leaves
the experimental repository.

## The rule for this work

All of it stays on the branch `claude/project-thread-oueq2n` of
`beyond-experimental`, in a draft pull request marked **do not merge**.
It goes to the experimental repository's main branch, and later to
OXT-Beyond, only when seth says so after the gates in "Before it may
merge" below are met. Every phase is additive: no engine, IDE or
library behaviour changes for a stack or server page that does not use
the kit.

One file of the IDE is changed, from phase 4 on:
`ide-support/revsaveasstandalone.livecodescript`, where the Standalone
Builder now looks for the server-only mark before it builds. It is
opt-in by the mark: a stack with no script that holds the line
`-- beyond-remote: server-only` on a line of its own builds as before
(the builder reads the stack's file, its stack files and its Copy Files
once more than it did, and changes nothing). The one way an existing
stack could meet it is by already holding that exact line, which no
stack had a reason to. **seth is to be told of this change before any
merge**, as the project's rule for IDE changes asks.

## Where things stand

| Phase | What | State |
| --- | --- | --- |
| 1 | Protocol, server library, the two clients, sample, try-out server, checks | **Built on the branch; checked on Linux with 0.2.9's engines** |
| 2a | Hardening: rate limits, web server settings with an Apache leg in the check, fuzzing, calls at the same moment | **Built on the branch; checked on Linux with 0.2.9's engines, bar the calls at the same moment (below)** |
| 2b | Hardening: token sign-in for apps, password helpers, audit file | **Built on the branch; checked on Linux with 0.2.9's engines** |
| 2c | A new session id at sign-in, counting per user, nginx run by the check, the fuzz under a memory checker | **The new id (in script, no engine change), the per-user counts and the nginx leg built; checked on Linux with 0.2.9's engines. The fuzz under Valgrind built; all checked on Linux with 0.2.9's engines (469 checks)** |
| 3 | Stack clients on every platform: asynchronous calls, a sample stack; HTML5 and Android runs | **Asynchronous calls and the sample stack built; checked on Linux with 0.2.9's engines. The stack client in a web standalone built and checked with 0.2.9's web runtime in Chromium (2026-12-11). Android and the built-in library not started** |
| 4 | Deployment tooling and the leak guard in the Standalone Builder | **The mark, the builder's refusal, `remote_kit.py deploy` and `check` built; checked on Linux with 0.2.9's engines (the refusal through the builder's own script, headless; its dialog not yet seen in an IDE). The IDE's Deploy to Server and the live-site check not started** |
| 5 | A server that stays running (no process per call) | Not started |
| 6 | Guide, dictionary entries, lesson; the lawyer's review; where the MIT client lives | Not started |
| 7 | Server-driven screens (research) | Not started (seth, 2026-12-10: the project's lawyers have said the approach is standard and that following the GPL's terms is what it takes) |
| 8 | What the exploration of 2026-12-14 found: first, what was owed and what was unsafe | **Built on `claude/project-thread-1rpj7u` (2026-12-15); checked on Linux with the nightly of 2026-12-14's engines** |
| 9 | The showcase: one application of the parts together, with a walkthrough (`sample/members`) | **Built on `claude/project-thread-42rufq` (2026-12-17); checked on Linux with the nightly of 2026-12-16's engines against the kit's stand-in for Stripe, and its page driven in Chromium. Not run against Stripe** |

## Phase 1: the core (built)

- `server/beyond-remote-server.livecodescript`: `remoteApp`,
  `remoteExpose`, `remoteSetOption`, `remoteServe` for the page;
  `remoteSignIn`, `remoteSignOut`, `remoteUser`, `remoteFail`,
  `remoteResultShape` for application handlers. The promises it keeps
  are listed in README.md.
- `client/beyond-remote.js` (MIT): `connect`, `call`, `callWith`,
  `hello`, `RemoteError`.
- `extensions/script-libraries/remoteclient/remoteclient.livecodescript`
  (a built-in script library since phase 6; a deployment carries it as
  `client/beyond-remote-client.livecodescript`): `remoteConnect`,
  `remoteCall`, `remoteCallWith`, `remoteHello`, `remoteError`,
  `remoteErrorMessage`, `remoteErrorInfo`. Keeps the session cookie
  itself through libURL's answer headers.
- `sample/quote`: a price quote whose formula is only on the server, a
  sign-in and a signed-in call, with a plain web page as front end.
- `remote_kit.py`: `make` lays the sample deployment out, `serve` runs
  it on the loopback.
- Tests: `tools/ci/remote_check.py` (in the Linux build after the
  server check) and `tools/ci/tests/test_remote_kit.py`.

What was run, and where (the honesty note): on 2026-12-10, in a Linux
x86_64 container, `remote_check.py` passed all of its checks with the
**0.2.9 release's** server engine and standalone engine, with node 22
for the JavaScript client. Not yet run: the experimental branch's own
engines (the pull request's build does that), Apache or nginx in front
(the try-out server stands in), Windows and macOS, a real browser, the
web engine, Android.

What phase 2a added, and where it was run (2026-12-10, the same
container, Apache 2.4.58 installed): `remote_check.py --apache yes`
passed 219 of its 223 checks with the 0.2.9 release's engines. The four
that failed are the two "together" checks (eight calls of one session at
the same moment), on the try-out server and through Apache: with 0.2.9
the calls wait for each other until the web server gives up. That is the
fault OXT-Beyond's #720 fixed in the engine ("two requests of one
session at once no longer hang"), which 0.2.9 does not have and this
branch does; INFERRED, not observed, until the pull request's Linux
build runs the check with its own engine. If it fails there too, the
fault is here.

Phase 2b (the same day): tokens, the password helpers (PBKDF2 against
RFC 7914's vectors) and the audit file, with 24 checks by hand and six
through the xTalk client; 251 of 253 pass with 0.2.9's engines, the two
left being "together" on the try-out server. Those two checks passed in
one run of four and failed in three: with 0.2.9 the outcome depends on
which call gets to the session first, as a hang between two requests
would.

**Seen with this branch's own engines** (2026-12-10, run 48652617415, a
Linux-only dispatch of commit 124c7697, which is phase 2a): the "Beyond
Remote check" step passed 223 of 223 on linux-x86_64 and on linux-arm64,
the "together" checks among them on the try-out server and through
Apache, with node and the build's standalone engine for the clients. So
the hang with 0.2.9 was the engine's, as inferred. Phase 2b's checks
have run with 0.2.9's engines only.

**A finding outside the kit.** The Apache leg showed that the settings
OXT-Beyond Server's README gives (`Require all granted` on the folder of
the engine) let anybody read any file of the site through the engine's
own address: `/livecode-cgi/livecode-community-server/some/file` makes
the engine run `some/file` as a page, and a file that is no page is
printed as it is, whatever `FilesMatch`, `.htaccess` or password rules
the site has for it. The kit's `apache-site.conf` closes it with
`Require env REDIRECT_STATUS` (observed: 200 with the file before, 403
after, pages still served). The server zip's README and `server_check.py`
are not changed by this branch; that is a fix for OXT-Beyond itself, to
be decided by seth.

Known limits of phase 1, each taken up below:

- A call is one CGI process: about a process start per call, and
  nothing kept in memory between calls.
- The engine reads the whole request body before the library can refuse
  its length; the web server's own limit (`LimitRequestBody`,
  `client_max_body_size`, in the kit's settings) is the real one.
- The nginx settings have not been run by anything.
- The stack client is synchronous, and has run on the desktop engine
  only.
- Handlers take at most eight parameters.

## Phase 2: hardening

1. **Rate limits** (built): per address, for all calls (`rateLimit`,
   600 a minute until set) and tighter for chosen handlers
   (`remoteLimit "signIn", 5, 300`), answered 429 with `Retry-After`.
   The counts are files in `private/state/rate`, a byte longer for each
   call, named by a digest; never in a shared temporary folder. Per
   signed-in user too (built 2026-12-11): `remoteLimit ..., "user"` for
   a handler, the `userRateLimit` option for all of a user's signed-in
   calls, both off until asked for, and `remoteTooMany` for a count of
   the application's own that holds for everyone together (the tries
   at one account from many addresses).
2. **Web server settings in the kit** (built for Apache, sketched for
   nginx): the `.lc` handler, the engine reachable through a page only,
   scripts and dot files denied, the body limit, `private/` never
   named. `remote_check.py --apache` runs its checks through an Apache
   set up with the kit's own file. Still to do: run the nginx file
   (nginx and fcgiwrap in the check), a Caddy front for HTTPS, and
   `X-Forwarded-Proto` taken only from a proxy that is named.
3. **Sign-in for apps that are not browsers** (built): a random token
   in the `X-Beyond-Token` header in place of the cookie, kept on the
   server as its SHA-256 with the user and when it runs out, so it can
   be ended at sign-out and nobody who reads the state folder learns
   one. (Not `Authorization`: Apache does not pass that header to a CGI
   program.) Still to do: renewal before a token runs out, and "sign
   out everywhere".
4. **Password helpers** (built): `remotePasswordHash` and
   `remotePasswordMatches`, salted PBKDF2-HMAC-SHA256 at 600000 rounds
   in script over the engine's `messageDigest` (about 1.7 seconds a
   password on the test machine, which is why a sign-in should carry a
   `remoteLimit`). Argon2 through SodiumXT, once the server zip carries
   it, would be better; the stored text names its scheme so that it
   can change.
5. **A new session id at sign-in** (built 2026-12-11, and at sign-out;
   no engine change was needed): the session a request came with is
   ended with `delete session` and another started in the same
   request. The engine then sends three cookies in order, the old one,
   its end and the new one, and a browser keeps the last; what the
   application kept in the old session is copied across at a sign-in.
   Seen with 0.2.9's engine by hand, with node and in Chromium.
6. **An audit line per request** (built): time, address, call, user,
   status, milliseconds, to the `auditFile`, off by default.
7. **The session cookie's name** (built): read from the engine.
8. **Fuzzing** (built): `remote_check.py --fuzz N` sends broken and
   deeply nested JSON, huge numbers, odd Unicode, long values and wrong
   headers from a seed. The engine must end every request normally and
   only a call of an exposed handler may be answered ok. Under
   Valgrind too (built 2026-12-11, `--memcheck`): two dozen fuzzed
   requests and a session through a sign-in, a signed-in call and a
   sign-out, each a whole engine start under memcheck; no read or
   write outside memory with 0.2.9's engine.
9. **Calls at the same moment** (built, not yet seen passing): eight
   calls of one session at once must all be answered.

## Phase 3: stack clients everywhere

1. **Asynchronous calls** (built 2026-12-10): `remoteCallAsync pName,
   pMessage, pTarget, params...`, with `remoteCancel` and
   `remotePending`. libURL has no POST that does not wait, and sends
   one request to a server at a time, so the calls are queued and sent
   one a message with the `post` that waits with messages: the
   caller's handler ends before the first is sent and the window
   handles what the user does in between. A call made while another is
   on its way answers `busy` in place of libURL's own error. A
   transport that does not wait at all (curlxt's tsNet calls, where
   the extension is there) is still open.
2. **HTML5** (built 2026-12-11): `tools/ci/remote_web_check.py` makes
   a web standalone of a probe stack with the client library, puts it
   into the kit's site and opens it in headless Chromium, served by the
   server engine. Nothing in the client had to change for the web
   engine: its `post` sends the httpHeaders and hands back an error
   answer's body, and the browser keeps the session cookie, which a
   script cannot read (HttpOnly). The client now loads as a script
   library (`extensionInitialize`), which is how a standalone's
   libraries start. The check also looks through every file a browser
   is given, the standalone's startup data inflated, for the
   application script's names, and fails when it cannot find the
   probe's own script there (a look that sees nothing is not a pass).
   First run: 0.2.9's web runtime and engines, 20 cases, all passing;
   a standalone made with the private script as a library was caught
   seven times over. In the Linux build's "Web checks" job.
3. **Android**: the same on the emulator job.
4. **A sample stack** for the quote application (built 2026-12-10:
   `sample/quote/client/quote-desk.livecodescript`, laid out in the
   kit's `client/` with the libraries it needs), script-only so that
   it can be read, beside the web page: two front ends, one private
   back end. The check opens it from a kit in a standalone engine with
   -ui and uses it as a user would: buttons pressed, fields read.
5. **Make the client a built-in script library** (Standalone Settings'
   list, dictionary entry) only at this point, once its names are
   settled: adding a library touches the package layout, the gyp list
   and the dictionary gates, and its handler names become ones a legacy
   stack could meet. Check the names against the legacy corpus first.

## Phase 4: deployment and the leak guard

1. **"Server only" mark** (built 2026-12-10): the line
   `-- beyond-remote: server-only`, on a line of its own, anywhere in
   a script. A line of script and not a custom property, because the
   scripts that stay on a server are script-only stacks, which have no
   properties, and because a text line can be found in a file without
   opening it as a stack.
2. **The Standalone Builder refuses** (built 2026-12-10:
   `oxtSBServerOnlyScripts` in the builder's script, asked by
   `revSaveAsStandalone` before anything is touched) to build a marked
   script into a standalone, and says which. It looks at the scripts
   of the stack and its substacks in memory, and reads the stack's own
   file, its stack files and its Copy Files (folders walked) on disk.
   The check runs it with the builder's script as it is, in the IDE's
   engine with -ui: twenty checks, each way to include a script, the
   mark in a sentence or a string (not a mark), a control's script in
   a saved binary stack, and the builder's own entry point refusing
   and leaving the stack as it was. An error in the look itself
   never stops a build (the project's first rule is that a stack that
   built keeps building), so there the guard does not fail closed.
   **Not covered, and said in the
   README:** a card's or control's script changed and not saved, a
   file over 32 MB, a build sent to a device with Test (it does not
   pass through `revSaveAsStandalone`), a stack that `start using`s a
   marked file by a path the settings do not list, and the web and
   mobile builders where they have entry points of their own. The
   refusal's dialog has not been seen in a running IDE: a task in
   `tools/ci/everyday-tasks.livecodescript` should show it.
3. **`remote_kit.py deploy` and `check`** (built 2026-12-10): `deploy`
   lays an application of the author's own (site/, private/, client/)
   out as a deployment with the kit's libraries, an empty state folder
   and web server settings with the paths filled in, and leaves
   nothing behind when `check` finds something wrong. `check` reports
   private inside site, a script or stack or editor's leftover in
   site, a marked file in site or client, a line of a private script
   word for word in a file that is given out, a page that loads a
   script from inside site, and a state folder others can read; it
   warns of an unmarked private script and a missing .htaccess. Unit
   tests hold each with a deployment that does it.
   A **Dockerfile** (built 2026-12-11, `webserver/Dockerfile`, in the
   kit and in every deployment): Debian's Apache with the kit's own
   settings file, the engine from the server zip, the scripts root's
   and the state folder a volume of the web server's user's. The
   check's `--docker` leg builds it and runs the protocol, privacy,
   session, origin and probe checks against the container (83 checks
   with 0.2.9's engine). **It found a fault in the library:** Debian's
   Apache runs CGI programs through mod_cgid, which cuts an answer
   short when the program ends with the request's body unread, so
   every refusal made before the body is read (no header, another
   site's page, too many calls, a wrong content type) reached a client
   as a broken connection. The library now takes the body (up to
   eight megabytes) before it writes any answer. The Apache leg, with
   mod_cgi, never showed it.
   **Deploy to Server for the IDE** (built 2026-12-11,
   `ide/remote-deploy.livecodescript`, a script-only stack given out
   with the kit, opened in the IDE): the application script's handlers
   listed from its text (it is never run), each clicked to "anyone" or
   "signed-in users", and a deployment written to an empty folder with
   the page, the script's copy marked, the libraries and the settings.
   The check runs its handlers, thirteen refusals and its window in a
   standalone engine, then looks through what it wrote with `check`,
   serves it, calls it and probes it (44 checks). Since 2026-12-15 it
   is in the IDE's File menu as Deploy to Server (Experimental)...,
   from the kit the package carries (phase 8).
4. **A look from outside** (built 2026-12-11: `remote_kit.py probe
   URL [--kit DIR]`): a dozen or two requests to a running deployment
   that sign nobody in and change nothing. It reports an http address,
   a page handed out as text, a request answered without the
   X-Beyond-Remote header or from another site's page, a name answered
   that cannot be exposed, a session cookie without HttpOnly, SameSite
   or (over https) Secure, a private file that can be fetched beside
   the page, in private/ beside or above it or at the top (paths sent
   with ".." as written), a private folder that lists its files and a
   script in site/ that can be fetched. The check runs it against the
   try-out server, Apache and nginx (nothing wrong) and against the
   kit's folder served whole as files (everything found); unit tests
   hold each fault alone with a stand-in server.

## Phase 5: a server that stays running

CGI starts the engine for every call. Measured first, as planned
(2026-12-11, `remote_check.py`'s "cost" line, 0.2.9's server engine on
the test machine): **a call as a process of its own takes 26 ms**, the
engine started, the page and the three scripts loaded and the sample's
quote answered. That is some thirty-five calls a second for each
processor core, before the web server's own share.

What was found on the way:

- **The server engine cannot stay running and answer sockets itself.**
  `accept connections` listens, but run from the command line the
  engine never takes a connection: three clients waited in the queue,
  with `wait ... with messages`, with the handlers in a stack, and
  with a loop over `the openSockets`. A server that stays running
  would be the desktop engine without a window (`-ui`), which has no
  `$_SERVER`, no `$_SESSION` and no session cookie of its own.
- So option A (the `httpd` script library behind nginx) means a second
  copy of everything the CGI engine does for the library now: reading
  a request, its limits and time-outs, and above all sessions (ids,
  files, the cookie and its attributes, the strict mode). Option B
  (FastCGI in the server engine) is an engine change.

**Decided by seth, 2026-12-10: not built; each call stays a process of its own.** At 26 ms a call the process
is not what limits a deployment of this kind; a second implementation
of sessions outside the engine would be the riskiest code in the kit,
to save those milliseconds. The measurement stays in the check, so a
change that makes a call slow is seen. Open again if a real
application needs more than CGI gives (then option B, asked first).

## Phase 6: documents and review

1. A guide, "Private back ends and the GPL", in the guides and the
   lessons, with the checklist of what may be closed and what must be
   published. Published only after a lawyer has read it.
   **Done 2026-12-11** as `ide/Documentation/guides/Private Back
   Ends.md` (group deployment), after seth's word that the lawyers have
   cleared the approach: what stays private and what does not, the
   back end and its mark, the page, the Deploy to Server window, calls
   from a stack and from a web page, check, serve and probe. Held to
   the kit by `test_remote_kit.py` (class Guide): it names only
   handlers that exist, its page is the sample's page, and the
   sentences on the GPL are there. No lesson yet.
2. Dictionary entries for every public handler. **Done 2026-12-11 for
   the stack client**, which is now a script library of the build,
   `extensions/script-libraries/remoteclient` (in `extensions.gyp`,
   `Installer/package.txt` and `tools/oxt/layout.py`; not in the
   server zip): the IDE loads it and a standalone ticks "Remote Client
   Library". The IDE's docs parser makes 13 entries of it (the library
   and its 12 handlers; run here with
   `tools/ci/extension_docs.livecodescript`). Its own tests,
   `tests/remoteclient.livecodescript`, run with the engine tests on
   every platform: what it refuses, a call with no server named, and
   the waiting, taking back and answering of `remoteCallAsync`.
   **To tell seth before a merge:** a library the IDE loads puts its
   twelve `remote...` handler names into every stack's message path
   there. A stack with a handler of one of those names keeps its own
   (its own script comes first), but a stack that called a `remote...`
   handler it did not have, and expected an error, now reaches the
   library. The server library is not an extension (it runs under the
   server engine from `private/`), and its handlers are described in
   the guide and README only.
2a. The kit for someone without a checkout: `remote_kit.py pack`
   writes one zip (the sample deployment, the tool, the README, the
   Deploy stack), the same bytes from the same sources, kept by the
   Linux build as the artifact `OXT-Beyond-Remote-Kit`. Since
   2026-12-15 (seth's choice) each nightly carries it as
   `OXT-Beyond-<version>-remote-kit.zip` and a release does not, while
   the kit is experimental; the package carries the same files in
   `Toolset/remote-kit` (phase 8). The Deploy window fills in the kit
   it sits in.
3. The questions for the lawyer (from the exploration write-up): scripts
   sent to an engine as data; a GPL client and a closed server as one
   work; on-premises sales and managed hosting; GPL clients in app
   stores; the MIT client's provenance; the guide's wording.
4. Where `beyond-remote.js` lives for release: the xTalk Suite (MIT
   already) is the proposal, with the kit taking a pinned copy, so that
   an MIT file is not published from a GPL repository's tree.
5. The externals page rule: if any part becomes an extension, it is
   published for HyperXTalk and LiveCode Community users too. The server
   library needs only `the sessionStrictMode` family, which those
   engines lack; say so plainly, and offer the public-call subset there
   if it is wanted.

## Phase 7: server-driven screens

**Built 2026-12-11**, after seth's word that the lawyers find the
approach standard and that the GPL's terms are what must be followed.
The design is the cautious one all the same, so that it needs no
argument: what the server sends is data, and the player is a published
GPL program that runs none of it.

- `player/remote-player.livecodescript` (a kit's
  `client/beyond-remote-player.livecodescript`): one script-only stack
  for every application. Eight kinds of control, a fixed list of keys
  and of properties, plain text only, names held to a pattern, limits
  on counts and lengths, and a screen refused whole when any of it is
  unknown. A button calls a handler by name with the values of the
  screen's inputs; the answer replaces the screen, changes named
  controls, or shows a message. A password is asked for with the
  engine's dialog.
- `sample/screens`: an order form whose every screen comes from the
  server. Its deployment has no `client/` and no JavaScript.
- The check's screens leg (`check_screens`): the sample deployed by
  the kit's tool, checked, served, called and looked at from outside;
  the player opened from a kit in the standalone engine and used as a
  user would; then a hostile server
  (`remote-check/screens-hostile-app.livecodescript`) sends it 36
  screens it must refuse (a script key, a behavior, htmlText, a rect,
  a kind it does not know, names with quotes or spaces or its own
  prefix, a call that is a line of script, 201 controls, lists where
  texts belong) and markup it must show as written. After all of it no
  control has a script or a behavior, the player's script is as it
  was, and no library came or went. 83 checks, all passing here with
  the 0.2.9 engines.
- `test_remote_kit.py`, classes ScreenPlayer and ScreensSample: no
  line of the player hands a text to the engine (`do`, `value(`,
  `send`, `dispatch`, script, behavior, htmlText, url, launch), the
  properties it sets and the objects it creates are the listed ones, a
  screen is examined whole before any of it is drawn, and every kind
  and key the sample sends is one the player knows.

Found on the way: **the sample stack `quote-desk` opened empty** when
opened as a user opens it. Its `openStack` compared the target (the
card) with the stack's own name, which never matched; the desk test
had sent its start message by hand. Mended in both stacks, and both
tests now open their stack with `go`.

Not done, and why: screens have no pictures, tables or menus, and a
tall screen does not scroll (the window stops at 900 pixels). Each is
an addition to the player, made in the open. The player has not run
on a phone.

**In a web standalone (2026-12-11):** `remote_web_check.py` makes a
second standalone whose stack is the player's script as it is, with a
driver for a script library, and runs it in headless Chromium: it
opens by itself, finds the two libraries among the ones included,
draws the sample's screens, and refuses ten of the hostile screens.
22 cases, passing here with the 0.2.9 runtime. This found that **both
stacks looked for the client library among the stacks in use**, where
an included library never is (the IDE and a standalone put it in the
back scripts): in a standalone, or in an IDE with the library built
in, each would have gone looking for a file beside it. They now ask by
calling the library.

## Phase 8: after the exploration (2026-12-15)

On 2026-12-14 seth asked for a look at what could be improved or added
(the document "Beyond Remote: where to improve and expand", in the
project), and then for the work to begin on a branch of its own,
`claude/project-thread-1rpj7u`, in a draft pull request. Its first
wave is what was owed and what was unsafe. Each line has its checks in
`remote_check.py` (the new leg `check_accounts`, and the stack
client's) and in `tests/test_remote_kit.py`.

- **A removed user's data went to the next user of the name.**
  `remoteUserRemove` left the stores and files `remoteMine` had named
  for the user, and those names were made of the user's name alone, so
  whoever signed up with the name afterwards read them. Found by
  reading, then seen: with the released library a new "gone" lists the
  old one's note. Now a user's record has an id (sixteen hex digits,
  `remoteUserId`), a user's own stores are named by name and id,
  `remoteUserRemove` removes them and their files, and
  `remoteForgetUserData` does it for a user who stays. The names of
  the stores users have of their own are kept in a store of the
  library's (`remote.owned`), noted when `remoteStoreFor` is asked for
  one: a store's folder is named by a digest, so a user's cannot be
  found by looking.
  A user from before ids (a record without one) keeps the stores named
  by name alone, and they are removed with that user. What remains: a
  user who was removed BEFORE this version left stores that nothing
  names any more; they are nobody's (the next user of the name has an
  id and never reads them) and stay in the state folder until someone
  clears them by hand. And an application that signs a name in by
  itself (`remoteSignIn`) and later makes a user of the same name with
  `remoteUserAdd` finds that the user starts empty: it reads what it
  wants to keep with `remoteStoreFor` before it adds the user.
- **A password could be tried without end from many addresses**, each
  try a 1.7 s password check. The tries at one name are now counted
  whatever the address (the `signInTries` option, "20/900" until set;
  "0" for none), and past the count `remoteUserCheck` answers false
  without working a password out. A right password is taken out of the
  count; `remoteUserTriesWait` tells a handler the wait. The price is
  the one the README names: anyone can keep a name's owner from signing
  in for as long as they keep trying. Sessions, tokens and reset codes
  are not held up.
- **A page that did not set its `errorMode` showed its errors to the
  caller**, paths and all (the engine's is "inline" for a request). The
  library now sets "stderr" when a page starts using it, unless the
  page had set one; a page sets "inline" after that line to see them.
- **libURL led a call on to where a redirect pointed, token and all**
  (a 303 to a POST). The stack client turns following off for its own
  request and puts back what the application had chosen, which needed
  a way to ask: `libUrlFollowsHttpRedirects()` in
  `ide-support/revliburl.livecodescript` (it says what
  `libUrlFollowHttpRedirects` was last told, and changes nothing). A
  call that meets a redirect fails as `redirect`, not as `network`, and
  is not sent again. Seen: the released client sent the token on to
  the second address; the changed one sends nothing there. Where an
  older libURL cannot be asked, and on a phone or in a browser, nothing
  changes. **seth is to be told of the change to libURL.**
- **A token ended thirty days after its sign-in however much the app
  was used.** `remoteSetOption "tokenRenew", true` gives a token with
  less than half its lifetime left a whole one again when a call comes
  with it. Only the time is written, over the old one, in the file as
  it stands: a token ended meanwhile is never brought back by it.
- **Private scripts readable by every user of a server.** Left as it
  is where a kit is written (the kit's own container reads them as
  another user, and a kit is made to be copied); `check` now warns
  where the state folder is another account's than the one who asks
  (a server with a web server's user, and so with other accounts; a
  first try warned of every deployment that had served, the Deploy
  window's own try-out among them, which the check caught), and the
  shared host's steps say to close `private/` as they did
  `private/state`.

Looked at and left, with the reason:

- "Session and token files are not swept": the engine sweeps the
  session folder at the end of every request that used it
  (`MCSessionCleanup` in `srvcgi.cpp`), and tokens are swept at one
  sign-in in fifty. Nothing to add.
- "An nginx leg" was already in the Linux build (`--nginx yes`); the
  line under phase 1 that says the nginx settings have not been run is
  of before 2026-12-11.
- `X-Forwarded-Proto` is taken from any caller. What it decides is the
  Secure flag of that caller's own cookie; to take it only from a
  named proxy would lose the flag for every deployment behind a proxy
  that has not named one.

Still owed from the first wave: Firefox and WebKit in the browser leg.
Deploy to Server in a menu of the IDE and the kit's zip in the nightly
needed seth's word, as they touch the IDE and the nightly; he chose
both on 2026-12-15, and they are built (the third wave, "Deploy to
Server in the IDE").

### The second wave: the back end's tools (2026-12-15)

What a back end could not do before, however its script was written:
use an extension, keep a key, ask another service, hand a letter to a
mail server. Each line has its checks in `remote_check.py` (the leg
`check_tools`, which a build runs with `--extensions` and the
Extensions folder of its own package) and in `tests/test_remote_kit.py`
(the class `Tools`).

- **Extensions on the server.** Found by trying: the server engine
  ships none and loads them all the same, a module with
  `load extension from file ... with resource path ...` once
  `the revLibraryMapping` names its native libraries, a script library
  with `start using`. `remoteUseExtension` does that for a folder of
  `private/extensions`, by a name the script wrote; `remote_kit.py
  deploy --with` and `extension --from` copy one in with its licences
  and its libraries for Linux, macOS and Windows; `check` reports a
  script that asks for one the deployment does not carry. Loading
  takes no time that could be measured. Tried: sodium, curl and a
  script library, on Linux x86_64. Not tried: any other extension, a
  Mac or a Windows server (their builds run the check without
  `--extensions` so far), and the Deploy to Server window, which
  carries none yet (the tool adds them to the folder it wrote).
- **Argon2id for passwords**, by the sodium extension, when the page
  sets `passwordScheme` to `argon2id`: libsodium's own text at its
  interactive cost (64 MB, 2 passes), 55 to 77 ms a hash on the
  machine this was written on, where the script's PBKDF2 took 1.1 to
  1.7 s. A hash of either kind matches whatever the page says, and is
  made anew in the page's kind at its user's next sign-in (under the
  users' lock, and only if the hash is still the one that was
  checked). A hash that asks for more than a gigabyte or ten passes is
  refused unworked. What remains: while hashes of both kinds are kept,
  the time of a failed sign-in tells an account from before the change
  from a name nobody has (the README says so); and a deployment that
  loses the extension answers its Argon2id users as for a wrong
  password, with a line in the log, until it is back.
- **Secrets.** `remoteSecret` reads `private/remote-secrets.txt`, which
  `remote_kit.py secret` writes for its owner alone (the value never on
  the command line) and `deploy` never copies. An answer that holds a
  secret the request read is replaced by `internal`, with the secret's
  name in the log: a net, which knows the value as it is and as JSON
  writes it and no other way. `check` reports the file in `site` or
  `client`, readable by others, or a value in a file that is given
  out; `probe` asks for the file by name from outside.
- **Calls out.** `remoteFetch` asks another server through the curl
  extension, and only a host of the page's `fetchHosts`; https unless
  the page wrote `http://`; no redirect followed (the answer is the
  redirect); a timeout (15 s, 120 at most) and a size (1 MB until
  said). The engine's own `url` client was looked at and left: it
  follows every redirect and has neither a timeout nor a size nor the
  status of the answer. What it does not do: an address by number in
  IPv6, a list that says "any host", a name held to the addresses it
  had (where a listed name leads is its name server's to say), a body
  streamed to a file, more than one call at a time.
- **Mail through a mail server** (`mailServer`, `mailUser`,
  `mailPassword`), by the curl extension: `smtps://` or `smtp://` that
  must turn to TLS before anything is said. Seen against a server of
  the check's own in each of the three ways: a plain one is told
  neither the name nor the letter. A host without `sendmail`, and
  Windows, can send now.

Seen by breaking the library on purpose, each caught by the leg:
redirects followed (4 checks fail), the net under a secret taken out
(4), TLS asked for and not required (1), the list of hosts not asked
(6), the cap on a hash's memory taken out (1), a space let into an
address (1).

A difference for what exists: `deploy` no longer copies a
`remote-secrets.txt` from an application's `private` folder (it
warns), and `check` has the errors named above, so a deployment that
passed can now be told of an extension it lacks. A page that sets none
of the new options is answered as before.

- **The web client signs in for a token too** (`mode: 'token'`), for
  a page of another site, an extension, a worker and node: the token
  kept by the connection and sent in its header, no cookie sent or
  kept, `onToken` told of every change, a token the server no longer
  knows forgotten (only when it is the one that was refused). In that
  mode a redirect is not followed (`redirect: 'manual'`; the call fails
  as `redirect`); in cookie mode a browser follows as it always did.
  Nothing changed on the server for it. The file is also an ES module
  (`beyond-remote.mjs`, made from the script by `remote_kit.py module`
  and held to it by a test), with TypeScript types for both and a
  `package.json`; the kit's zip has them in `web-client`. Run: under
  node (the script and the module), in Chromium (a page of another
  site that the server lists signs in by token, with no cookie in the
  browser at all; the module imported by a page), and the types with
  tsc 5.9 in three small programs. Broken on purpose in seven ways,
  each caught. Not run: Firefox and WebKit (not installed where this
  was written), and the types on the build's runners, which have no
  tsc: the leg skips there and says so, and a test holds the types to
  the script's names. To compile them there needs seth's word (an npm
  install in a workflow, which no workflow has yet).
- **The try-out server prints nothing for a connection a browser
  ends** (a closed tab, a reload), where Python's printed a traceback.

- **A call that must not happen twice runs once** (`remoteOnce`, and
  a key the client sends as `"once"`). The key's record is a file in
  the state folder named by a digest of the signed-in user and the
  key; the claim while the handler runs is a folder of that name and
  `.run`, since making a folder is the one thing two requests cannot
  both do; the answer is written beside the record and moved into its
  place. Kept a day (`onceLifetime`), whatever the answer was, after it
  was looked through for secrets. Not kept: the answer to a sign-in or
  sign-out and one over 256 KB (`once_done` the second time), and
  anything refused before the handler. A request that died under its
  handler leaves the claim, and the key then runs nothing
  (`once_unfinished`). Without a state folder such a call is refused:
  it fails closed. `remoteCallKey()` is for the handler to hand on.
  `remoteTidy` and one call in fifty clear what is over, and a removed
  user's kept answers go with the user.
- **Several calls in one request** (`"calls"`, a list, where one call
  has `"call"`), each run by the same handler that runs one call and
  answered as it would be alone: ten at most (`batchCalls`, fifty at
  most, `0` for none). Calls after the first each count against the
  limit on all calls; after a sign-in or a sign-out the rest are
  `not_run`; a list that is not all calls runs none. It is not a
  transaction and the docs say so.
- **Both clients send a call again safely.** With retries on, each
  call that may be sent again goes under a key the client makes (the
  system's random numbers; a stack in an engine that has none sends no
  key, as before), the same each time, and `once_running` is asked
  again. `remoteCallOnce`, `remoteCallOnceAsync`, `remoteNewKey` and
  the `remoteBatch...` handlers in the stack client (the gathered
  calls are their connection's); `callOnce`, `batch`, `newKey` and the
  `retries`, `retryWait` and `retryCalls` options in the web client,
  which sent nothing again before.

Run: the leg `check_repeat` (106 checks against the server engine:
eight calls at once under one key, a request killed under its handler,
records past their time, three users and nobody under one key, by
cookie and by token), the web client under node (98) and in Chromium,
the stack client against a server in front that loses answers (74),
its engine tests (19 and 13), the types (tsc 5.9). Broken on purpose:
the server library in 23 ways, the web client in 17, the stack client
in 18, each caught. The answers of the 83 requests of before are the
same with the change (status, error code, result or body; times and
random texts set aside).

Differences for what exists: a request with `"calls"` and no `"call"`
was answered `bad_request` and is now run (`batchCalls "0"` gives the
old answer); a stack with `remoteSetRetries` now sends `"once"` with
the calls it may send again, which a server from before this does not
look at, and asks again on `once_running`; a call a stack sent again
after a refused token is now also sent again when that second try got
no answer. A page that names no handler with `remoteOnce` runs every
call as before, key or no key.

### The third wave: what people ask for (2026-12-15, begun)

- **Webhooks** (`remoteServeHook`, on a page of its own): the request
  another service sends when something happened there. The schemes
  were written from the services' documentation as it read that day:
  Stripe's (`Stripe-Signature`, the time signed with the body, every
  `v1` of the header tried), GitHub's (`X-Hub-Signature-256`, whose own
  example is in the check), the Standard Webhooks signers' (the id,
  the time and the body under a base64 key; the example their
  libraries are tested with is in the check), `hmac` for any other
  service that signs with HMAC-SHA256 (the header, hex or base64, a
  prefix, a template of what was signed) and `token` for one that
  sends a secret. HMAC is RFC 2104 over the engine's SHA-256, in
  script (the engine has none of its own), and `remoteHmac` gives it
  to a handler. Nothing of a request is looked at before its
  signature; a signed time is held to five minutes; at most eight
  signatures of a request are tried. A delivery with an id is handled
  once by the records of the second wave's calls with keys, in
  `state/hook`, with two differences: a delivery whose handler failed
  keeps nothing, so that it is handled when the service sends it
  again, and the claim of a request that died is taken over after
  five minutes, where a call's key stays unfinished (who sends a
  webhook sends it until it is taken; who sent a call must be told
  that nobody knows). A dead request's claim is taken away by one
  request at a time: each makes a mark of its own beside the claim,
  named by the claim's time, and then looks for the marks of others,
  and one that finds another's steps back and comes again. Of two,
  the one that looked later has seen the other's mark, and the one
  that goes on deletes the claim only while it is still the claim it
  saw, so no request ever deletes what another has made since. (The
  first shape, one mark for a claim that whoever found it old would
  delete, went wrong about one run in five when four tries came at
  once with an old mark in the way: a request that lost the claim to
  another answered "unfinished" from the age it had read before. The
  check found it; six rounds of six tries are in it since.) In a
  webhook's handler nobody is signed in and nobody can be.
  A handler written as a command is answered a plain "handled"
  whatever it leaves in `the result`; found by the check's first run,
  where the engine had left there what the last handler it called
  returned, and that went out as the answer. `remote_kit.py hook`
  sends a signed delivery to a page, for trying a handler out.

Run: the leg `check_hooks` (154 checks against the server engine),
and nine of them again through a real Apache and a real nginx (a
signed delivery, bytes that are no text, a web form, the Standard
Webhooks headers, three refusals). Broken on purpose: see the pull
request for how many ways, and for the ones the leg did not catch;
the second look at the claim is held by a unit test, since only a
race of microseconds would show it.

Not done: a service that signs with a public key (PayPal, Discord) or
with HMAC-SHA1 (Twilio); a list of signatures in a header of another
shape than Stripe's and the standard's; a handler's work put off to a
job (the job queue of this wave). Not tried: a real delivery from any
of the services. The signatures were made by the check as the
services' documentation says, and by their published examples where
there are any.

Differences for what exists: none for a page that does not call
`remoteServeHook`. Inside the library the records of calls with keys
are now claimed by a handler shared with webhooks; the 106 checks of
calls with keys pass as before, and a claim older than its key's
lifetime is taken away the same way, by a request and by the sweep.

- **A note in the log** (`remoteLog`): a handler's own line where the
  library's lines go, for what nobody is told in an answer. One line
  whatever the text, 2000 characters at most, with the call's name,
  and without a secret the request read (the answer's net, turned on
  the log).
- **The payments sample** (`sample/shop`, the fifth): a shop paid
  through a provider's checkout, written for Stripe's as its
  documentation read on 2026-12-15 (Create a Checkout Session; the
  events `checkout.session.completed`, `.async_payment_succeeded`,
  `.async_payment_failed` and `.expired`; "Fulfill orders"). It is the
  second wave's parts in one application: the key in a secret, the
  provider asked with `remoteFetch`, the order a `remoteOnce` call
  whose key goes on as the provider's `Idempotency-Key`, the payment a
  webhook. What decides that an order is paid is the signed event (or
  the provider's answer when the server asks it, by the same rules),
  for the order's own sum and currency and the checkout it was made
  with, under the orders' lock; paid and handed over are two steps,
  and the second is safe to do twice. The page keeps an order's key
  when a call's answer was lost on its way (`network`, `once_running`,
  `bad_answer`), so "Go and pay" pressed again is the order already
  made and not a second one; a review found that it took a new key
  (fixed, with a browser check that failed before).
- **A stand-in for the provider** (`remote_kit.py provider`): the
  three things of Stripe's Checkout that the sample uses, on the
  loopback, in memory, with pages that have a button for each thing
  that can happen to a checkout. It exists so that the sample can be
  tried, and checked on every push, with no account and no network.
  **It is no evidence about Stripe**: it answers as the documentation
  was read, by the same reader who wrote the sample. The sample has
  not been run against Stripe's test mode; whoever has an account
  should, before the sample is called more than a sample.

Run for these: the leg `check_shop` (the sample deployed with the curl
extension and used from outside against the stand-in: what is refused
as an order, the sums, the page to pay on, every way a checkout ends,
events that lie, events twice and six at once, an event while another
request holds the orders, the customer back before the event, an
event the server first refuses, a provider that is down or refuses
the key, settings that are wrong, the limit as shipped), six checks
of `remoteLog` in the hooks leg, and the sample's page in a browser
as a customer uses it (`remote-check/shop-browser-test.js`: picked,
paid, left, paid by a transfer that arrives while the page is open).
The browser leg needs Playwright, which the runners do not have, so
CI does not run that last one. The first run of the leg found that a
settings file with a wrong line ended the page before `remoteServe`,
which leaves a caller with a 200 and no body: the page's one line
that reads the settings no longer throws, and the handlers that read
them do, inside a call. Broken on purpose: see the pull request for
how many ways. Four that the leg let through at first made it
sharper (an eleventh line told apart from a thing twice; an event of
another kind that carries a paid checkout; an event while the orders
are held; a delivery taken at its second try), and one is held by a
unit test alone: the second look for a secret in a note, which only
a secret with a space in it would show.

Not done here: refunds, a provider that is not shaped like Stripe's
Checkout, payment on the shop's own page (Stripe's Elements), a page
that fails before `remoteServe` answered as an error and not as an
empty 200 (the engine tells the page's script of such an error, so the
library could; it changes what every such page answers, so it is not
slipped in here).

- **Links to files** (`remoteFileLink`, `remoteForgetLinks`): a file
  where a call cannot go, as the `src` of an `<img>`, a download the
  browser saves, an address in a letter. The link is the page's name
  and a text: when it ends, whether it is to be saved, the record (the
  two digests the store names it by, so nothing of the store, the key
  or a user is in it), a name, and an HMAC-SHA256 of those under a key
  of 32 random bytes kept in a store of the library's own
  (`remote.link`), made under that store's lock when the first link is
  asked for. `remoteServe` answers a GET or a HEAD that carries one,
  before anything of a call is looked at: no session, no cookie, no
  JSON. What it serves is decided by the file's first bytes; only the
  four kinds of picture are ever shown, and everything goes out with
  `nosniff` and a `Content-Security-Policy` of `sandbox`, so that a
  file a user sent is never a page of the site. Parts (`Range`,
  `If-Range`), a tag of the bytes (`ETag`, `If-None-Match`), the
  address's `rateLimit`, the `auditFile` and the log hold for it.

  Decided, and why. *Signed, not kept*: a link is not a record on the
  server, so making one writes nothing and a million of them cost
  nothing; the price is that one link cannot be ended alone, only all
  at once (`remoteForgetLinks`, which makes a new key). *Whoever has
  it*: a link that asked for the session could not be an `<img>` of
  another site's page or an address in a letter, and a browser would
  send the cookie with it from anywhere; the handler that makes the
  link is where who may have it is decided. *No key, no links*: until
  a handler makes the first link, a GET is the 405 it always was,
  whatever its address says, so a deployment that never uses links
  is not changed by having them. *The whole file in memory*: the
  engine reads a record whole, so a part of a file costs as much to
  serve as all of it; right for pictures and documents, wrong for
  long films, which is said where links are described.

  Run for it: the leg `check_links` (what a link is and that its MAC is
  the one described; a GET, a HEAD, eight ways of asking for a part and
  eight that get the whole or a 416; tags; sixteen ways of changing a
  link, each refused and logged; links that ran out; nine mistakes of
  a handler; the options; thirteen kinds of file that must be saved
  and three that are shown; a user's own file; twelve at once; the
  first six links made at once; the limit, a listed site, the audit
  file; a webhook's handler and a job; every link ended), the same
  through Apache and through nginx, the web client in node, the stack
  client in a standalone (a link fetched as a `url`), and Chromium: a
  picture in an `<img>`, sound in an `<audio>`, and a page of HTML
  that is saved and never becomes the page, followed by itself or put
  in a frame. Found on the way: Apache 2.4.59 and later (and the
  2.4.58 of Ubuntu 24.04, which has the fix) drop a `Content-Length`
  that a script sends, so a linked file came with no length; the kit's
  `apache-site.conf` now says the length of an address that carries a
  link may be believed (`ap_trust_cgilike_cl`, through mod_setenvif
  where there is one). A site set up with `.htaccess` alone is not
  told so, since a line there that a host does not allow ends the
  whole site: the file comes whole, with no length before it. By
  hand, on the loopback: files of 1, 8 and 16 MB came whole in 0.06,
  0.14 and 0.21 seconds, a part of the largest in 0.14. Before and
  after, on a page that makes no link: 103 requests (the 83 of before,
  eight calls of names that page does not expose, and twelve that are
  no calls or go to an address in a link's shape) answered the same by
  the library of the commit before and by this one, and by the
  libraries of the commits before calls under a key and before
  webhooks; the names of the headers are compared since this run,
  which the earlier ones did not do. Broken on purpose in 57 ways (the
  server library 49, the try-out server 1, the web client 3, the stack
  client 2, Apache's settings 2): 54 caught. Two of the three that got
  through made the checks sharper: a key of eight random letters said
  eight times over (the leg now looks at the whole key), and a link
  put beside a server's address with a "/" after its page's name (both
  clients are now asked that; the stack client's own break of it is
  caught by its engine test). The third, Apache told to believe every
  length, no leg can show, since nothing else of the kit prints one: a
  unit test holds the line as it is written. Not run: Firefox and
  WebKit, film, Windows and macOS (where CI runs the unit tests and no
  engine).
- **Uploads** (`remote.upload` in the web client, `remoteUpload` in the
  stack client): a file sent as it is after its call, not as base64
  text inside it. The request is `application/octet-stream` with the
  `X-Beyond-Remote` header; its body is the call's length in bytes, a
  line's end, the call (one call, with `"file"`: which of its
  parameters is the file, and `null` there), then the file to the
  end. The server gives the bytes only to a parameter its page
  describes as a `file`, and the size and kinds that description
  gives hold for them; everything else (the header, the session and
  its token, the limits, a key, `remoteOnce`, the audit file) is as it
  is for any call.

  Decided, and why. *The call first, with its length*: the server
  reads the call before the file and never has to look for where one
  ends, and nothing in a file can be taken for part of the call.
  *Only to a `file` parameter*: a handler that takes text is never
  given bytes it did not say it takes. *Asked once, and the old way
  after*: a server from before answers 415, so each connection asks
  once (`remote.hello` with `"file": 1` and no bytes) and sends files
  inside the call if it must; nothing changes for the script. *Word of
  how far it has come* only by XMLHttpRequest, which fetch cannot
  give, and only where it does what the connection's fetch was told
  to: in cookie mode, with no fetch of the script's own and not with
  `credentials: 'omit'`, since XMLHttpRequest cannot leave the cookie
  out and follows a redirect with the token among its headers;
  elsewhere fetch sends it and tells once, when it has gone. *The
  timeout is how long nothing moves*, so a slow line with a large file
  is not given up.

  Run for it: the leg `check_uploads` (96 checks: every byte value, a
  file as large as the page allows, the size and kinds of the page's
  description, some thirty bodies framed wrong (lengths that are not
  the call's, places that are no parameter's or not a file's), a key, `remoteOnce`, a signed-in user,
  the limits, a listed site, the audit file), seven more through
  Apache and through nginx (and a body past the server's own limit,
  which the web server refuses), the web client in node (a server
  from before, a probe that fails once, two files, stopped before and
  while, token mode), the stack client in a standalone (a server from
  before, and a lost answer sent again as it was, the same bytes, run
  once), and Chromium: 2.5 MB told as it goes, stopped, sent by a
  signed-in user, and in token mode by fetch and never led on by a
  redirect; slowed to 800 kB a second, it takes three seconds under a
  timeout of one and a half and is told as it goes. By hand, on the
  loopback: 1, 8 and 16 MB took 0.06, 0.13 and 0.23 seconds as uploads
  and 0.11, 0.64 and 1.26 inside a call. Before and after: the 103
  requests of the links work answered the same; what changes is what
  an `application/octet-stream` request is answered, which was always
  415 and is now an upload, or a 400 or 413 for one that is not right
  (listed in the pull request). Broken on purpose in 36 ways (the
  server library 18, the web client 11, the stack client 7): 32 caught
  at first; the browser checks of a redirect in token mode and of a
  slowed upload were added for three of the four that got through, and
  now catch them. The fourth took away the size check after the body
  is read, which no server can reach: the engine reads only the length
  the request gave, and the check before it has held that to the
  limit. Not run: Firefox and WebKit, Windows and macOS.

  Found by a review when the pull request was marked ready: a signal
  given while the connection still asked whether the server takes
  uploads did not stop the upload (XMLHttpRequest was not yet listening,
  and the old way passed the signal on to nothing). The upload now looks
  at the signal again once the question is answered, and before the
  file goes inside the call; checks in node (both ways) and in Chromium
  failed before the change and pass after it.

- **Deploy to Server in the IDE** (seth's choice, 2026-12-15: "Menu
  item and kit in the nightly"). The File menu has Deploy to Server
  (Experimental)... after Save as Standalone Application...; it opens
  the Deploy to Server window from the kit the package carries in
  `Toolset/remote-kit`, or in a checkout from `tools/remote/ide`, and
  says so when neither is there. The web IDE leaves the item and the
  folder out. Each nightly carries the same files as
  `OXT-Beyond-<version>-remote-kit.zip`; a release does not, while the
  kit is experimental.

  Decided, and why. *The package's kit is the zip's files*, each from
  the same source (`remote_kit.py kit_files`), and the Linux build
  holds the package's folder to the zip byte for byte, so the IDE and
  the nightly never carry two kits. *No empty `private/state`*: the
  Deploy window makes a deployment's own. *Not the IDE's own files*
  (`layout.py`): the folder is the build's, so a source tree never
  takes it for part of the IDE. *The windows open modeless* from the
  menu, as the IDE's own palettes do, so their buttons work with the
  Pointer tool; opened any other way they are as before, and Try Out
  and Users open as the window that opened them did. *Only a
  nightly*: a nightly's page says what the zip is and that a release
  does not have it yet.

  Run for it: the unit tests of the menu, the package's files, the
  layout, the web IDE's leave-out, the nightly's assets and the CI
  step; the build's comparison of folder and zip, made to fail on a
  changed file; the IDE's scripts compiled with the IDE engine; and a
  step of the UI tour (`deploy-to-server`), which picks the item as a
  person does, with the Pointer tool, and wants the window modeless,
  filled with `Toolset/remote-kit`, and its Read the script and Try it
  here... answering a click. It ran on the released IDE with this
  menu bar and the kit put in, light and dark, and failed as it should
  when the window was opened as before (toplevel). Not run: the
  Windows and macOS packages, and the whole tour on them.

  *What the first builds of it found* (run 49601793278 and the Linux
  package checks, 2026-12-15), both fixed and run again here:
  - The IDE took the open Deploy and Try Out windows for the user's
    stacks (`ide-stacks` of the tour, on Windows and Linux: the step's
    clean-up had left them in memory there). `revStackNameIsIDEStack`
    now knows the kit's three windows by their names and files, in
    the package's kit or a checkout's `tools/remote/ide`, and the
    Window menu lists them as it lists the IDE's other windows
    (`kWindowMenuIDEWindows`). The `deploy-to-server` step asks both
    of them open, and failed as it should with each half taken out.
  - On Windows, 74 of the check's 1854 rows failed: every answer of a
    kit page ended in a CR LF. The pages ended in `?>` and a line
    end; a Windows checkout (`*.lc text`) and the check's own pages
    (Python writes CR LF there) made that a CR LF, and the engine
    leaves out an LF after `?>`, not a CR LF (`engine/src/scriptpt.cpp`
    looks for LF then CR). Every kit page and the Deploy window's page
    end at `?>` now, the check writes its pages with LF, and its links
    leg has a page saved with Windows line ends, ending at `?>`. `check`
    warns of a page that serves calls and sends something after its
    last `?>`, and refuses one that sends something before its `<?lc`
    (a byte-order mark: the engine sends it ahead of the headers,
    which are then lost, run by hand). Run for it: the links, hooks,
    uploads and web client legs with every text file the check writes
    in CR LF and the kit's pages in CR LF, as a Windows runner has
    them: 72 failed before the change, as on Windows, and 0 of 542
    after; the stack client's leg the same way (the link's check
    failed before, 0 of 77 after).
  - The 74th row on Windows was something else: of six deliveries at
    once at a claim a dead request left, one was answered 409
    `once_unfinished`. It was taken at first for the requests
    stepping back from each other until their 8 seconds were over:
    each that met another taking the claim away stepped back 30 to 70
    ms and looked again, and where folders are made and listed
    slowly that was as long as a look, so they met every time. That
    was real, and is fixed: with each folder call held 40 ms by
    strace, all six met for the whole 8 seconds here, every run. The
    wait now starts at up to 50 ms and is up to twice the last each
    time, to 1.6 seconds, never past the request's 8. A new leg,
    `check_hooks_slow_disk` (Linux, with strace; the build installs
    it), runs three rounds of six that way: 3 of 3 runs failed with
    the old wait and 4 of 4 passed with the new. The webhooks leg
    (160) and the calls under a key (106) pass as before.
  - But it was not the Windows row, which came again in the next
    build (run 49628864526), in the same round (the third, the first
    with a dead request's mark), and at once: the six rounds took 3
    to 4 seconds in both builds, not 8. The library answers
    `once_unfinished` at once only for a kept answer that could not
    be read. Inferred, not seen on Windows: the engine moves a file
    into its place there with `MoveFileEx`, written through to the
    disk, and a request that opens the file before the move has let
    go of it is refused, which the library read as a record that is
    not whole (and a store's record as none). A file that is there
    and cannot be opened is now read again for up to a second
    (`brReadFile`: the kept answers, a store's records, the records a
    backup and a link read). A new leg, `check_held_file` (Linux,
    with strace), refuses the first opening of a kept answer and of a
    record: with the old library the delivery sent again was answered
    409 `once_unfinished`, as on Windows, and the record was counted
    as none; with the new both are read. Whether that is what Windows
    did is for the next Windows build to say.

- **The queue** (`remoteQueueAdd`, `remoteQueueRun`): work a call
  leaves for later, run by cron from a page in `private`, or by calls
  with the `queueAfterRequests` option on a host with no cron. A task
  is a handler of the application script, named by the script and
  asked of `brAppHandlerKind` when it is added and again before it
  runs, with a value of 256 KiB at most. What a call (a webhook's
  handler, a job, a task) adds is held until it has ended and thrown
  away when it failed. A runner takes a task by moving its file from
  `waiting` to `running`, which only one of several can do; one that
  throws is tried again after 1, 2, 4 ... minutes, 8 tries, then kept
  among the failed with the reference of its error; `remoteFail`
  gives it up at once. A task running for an hour is taken to have
  died and tried again; one held for an hour by a call that never
  ended is thrown away. Nobody is signed in while a task runs, and
  none can be. Run: the leg `check_queue` (29 checks), three runners
  at once over thirty tasks among them; broken on purpose fourteen
  ways (a call that failed keeping its tasks, a webhook's or a task's
  doing so, the tries not doubled, nobody marked as in a task, a task
  taken twice, a dead one never recovered, the queue run after every
  call, a task's `remoteFail` tried again, no limit of tries, a held task
  never swept, no limit of tasks, a handler never checked, a task run
  before its time): every one failed the leg.
- **The screen player for a web page** (`client/beyond-screens.js` and
  `beyond-screens.css`, MIT; in a kit, `web-client/`): the screens of
  phase 7 in any browser, by the stack player's rules, limits and
  words. Every text goes in as text (`textContent`, a field's value);
  a picture is a `data:` address the player writes from bytes that
  begin as PNG, JPEG or GIF do; the ids are the player's own. The
  screens sample has a page for it, `site/play.html`, and `deploy`
  refreshes the kit's copies where a site has files of their names.
  Run: `screens-web-test.js` with node (40 checks, in a document of
  its own that refuses HTML, styles, handlers as attributes and any
  address but a picture's), the stack player's sixty refused screens
  among them, and `screens-browser-test.js` in Chromium against the
  deployed sample and the hostile server (12). Broken on purpose ten
  ways (HTML for a text or a label, a name with `rp_`, a button's
  send list unchecked, no magic bytes, no patience, unchecked keys,
  errors kept from the screen before, `set` ignored, a picture's text
  used as it came): every one failed the node test.
- **The admin screens** (`remoteAdmin`): screens for the screen
  player that run a deployment: users (roles, disable and enable,
  sign out everywhere, mail a reset code, remove), the queue (a task
  given up tried again or forgotten), the errors of the log found by
  a reference, and the requests of the auditFile. Their calls are
  the library's own (`kAdminCalls`), flagged in `sExposed` by
  `remoteAdmin` alone and sent to `brAdminCall`, never along the
  message path; `remoteExpose` refuses their names while they are on
  and `remoteAdmin` refuses to turn them on over one the page
  exposed. All but the home and sign-in screens are for the role (by
  default `admin`); the sign-in screen has five tries in five minutes
  from an address, and one answer for a wrong password, no such user
  and a user without the role. An admin cannot take their own role
  away, disable or remove themselves there; a removal and a task
  forgotten need a box ticked. Every text goes as a JSON text. Run:
  the leg `check_admin` (42 checks), which plays every screen with
  the web player's rules too (51 screens). It found three faults
  before it passed: an admin call's answer was overwritten by `it`
  and `the result` of a dispatch it never made (every admin call was
  a 500); the home screen named a label and a button alike, which
  both players refuse; and a reset for a user with no address said
  one was mailed.

- **Screens made in a few lines** (`remoteScreen`, `remoteScreenAdd`,
  `remoteScreenButton`, `remoteScreenChoices`, `remoteScreenTable`,
  `remoteScreenSet`, `remoteScreenSay`, `remoteScreenAnswer`): the
  helpers the admin screens were written with, made public, so that an
  application's screens are a few lines each. `remoteScreenAnswer`
  writes every text as a JSON text (a name of digits, "007", "12.50").
  The admin screens are made with them since; `check_admin` passes as
  before (42).
- **The starters** (`sample/quiz`, `sample/scores`, `sample/keyproxy`,
  `sample/contact`): four small applications to copy, each the third
  wave's parts in one place. The classroom quiz (the first to join is
  the teacher; questions sent without their answers; marks worked out
  on the server; handed in once, four at once marked once), high scores
  and saved games (a score taken only for a game the server saw start,
  from its player, once, no higher than its time allows), the key
  proxy (a paid service asked with a key the server keeps, for users
  who are signed in, each with a share a day counted from the
  service's own usage; written for Anthropic's Messages API as its
  documentation read on 2026-12-15, run against a stand-in that
  answers as that documentation says and NOT against the service), and
  the contact form and survey (a message taken only from an address
  the form was shown to three seconds to a day before; kept, mailed to
  the owner alone; the owner's screens for the role `owner`; the
  spreadsheet's cells never formulas). Run: the legs `check_quiz` (20
  checks), `check_scores` (11), `check_keyproxy` (23, with
  `--extensions`) and `check_contact` (22, its 19 screens held to the
  web player's rules). Broken on purpose 43 ways (the quiz 6: the
  right answer sent as a question's value, a quiz handed in twice, the
  class code unchecked, the teacher's calls open to students, any
  answer marked right, and the marks' lock taken away; high scores 6:
  no limit to a score, a game ended twice, a best lowered, one saved
  game for everyone, no limit to a save, ties the later first; the key
  proxy 15: its share unchecked, uncounted or counted only for an
  answer, the text or the question left to be guessed a number, the
  service's words to the user, no log, a busy service as another
  error, no check of the key, fallbacks for any model, no version, no
  limit, the call public, the effort unchecked, one share for
  everyone; the contact form 16: no wait, no showing, a showing that
  takes many messages, links, address, topic and survey unchecked, a
  formula let through, a quote unescaped, the role unchecked at
  sign-in or on the page, a removal not asked, the oldest first, the
  sender mailed, no limit, a mark that only sets): every one failed
  its leg but the quiz's lock, whose race of milliseconds the leg's
  four hand-ins at once did not show, and which a unit test holds
  since. A sixteenth of the key proxy (blocks of any kind read as
  text) changed nothing, as the service's thinking blocks carry no
  text. The first runs found, in the key proxy, a settings reader that left
  the item delimiter a colon, so that every default failed its own
  check, and `ask` as a handler's name, which the engine keeps for its
  own command.

### The fourth wave: accounts for every kind of application (2026-12-15, begun)

Asked for by seth after the third wave's pull request: what a back end
for a business, a school or a club is asked for before it is trusted
with accounts. Each in a pull request of its own, with its leg, its
breakages and its documents, merged when every check is green.

- **Two-step sign-in** (`remoteUserTwoStepBegin`,
  `remoteUserTwoStepConfirm`, `remoteUserSignIn`'s third parameter,
  `remoteUserCodeWanted`, `remoteUserTwoStepCheck`,
  `remoteUserRecoveryCodes`, `remoteUserRecoveryLeft`,
  `remoteUserHasTwoStep`, `remoteUserTwoStepOff`, `remoteTwoStepCode`):
  the codes of RFC 6238 (HMAC-SHA1 in script, as for webhooks' SHA-256,
  and base32), six digits every thirty seconds, the step before and
  after the present one taken, each step once; ten recovery codes kept
  as hashes; a wrong code counted with the wrong passwords. A key waits
  for its first code an hour at most and five wrong ones. Nothing
  changes for a user who has it off, and the old two-parameter
  sign-in cannot pass it by for one who has it on. The admin screens
  offer it to admins, ask for the code at their sign-in, and turn a
  user's off. Run: the new leg `check_twostep` (29 checks, RFC 6238's
  six codes among them) and eight more in `check_admin` (50 in all,
  every screen held to the web player's rules). Found on the way: the
  engine's `repeat with ... step` runs once past its end when the end
  is not a value it reaches (`1 to 9 step 5` is 1, 6 and 11), which
  made the first base32 writer read past its bits; the library counts
  without a step, and a unit test keeps it so. The engine is as it
  was: what old scripts see is not this branch's to change.
- **Keys for programs** (`remoteUserApiKeyMake`, `remoteUserApiKeys`,
  `remoteUserApiKeyEnd`, `remoteUserApiKeysEnd`, `remoteApiKey`): a key
  a user makes for a script or another server, sent in the
  `X-Beyond-Token` header as a sign-in token is, each call it makes
  the user's. Kept as its SHA-256; held to some calls and some days if
  its maker says so; never an admin screen's call, never another key;
  refused while its user is disabled, ended with a removed user (and
  never another user's of the name); left as it is by a sign-out and a
  new password. The audit names the key, and the admin screens count a
  user's keys and end them. A key's id begins with a letter, so that
  an application that returns one unshaped never sends it as a number.
  Run: the new leg `check_apikeys` (21 checks, a key put back from an
  old backup among them) and one more in `check_admin` (51 in all).
- **Signing in by a mailed code** (`remoteUserSendSignInCode`,
  `remoteUserSignInCode`, `remoteUserSignInByCode`): a code mailed to a
  confirmed address alone (one that was mistyped must never be sent a
  way in), the same answer for every name, once, for a quarter of an
  hour or `codeLifetime` when that is shorter, the fifth wrong try
  ending it. For a user with two-step sign-in on, the code of the app
  is wanted as well, and the mailed code is looked at first and taken
  only once both are right, so that a wrong mailed code never says
  whether the user has two-step on. Run: the new leg `check_mailcode`
  (9 checks, the time kept read from the store as well as the letter).
- **Where a user is signed in** (`remoteSignIns`, `remoteSignInEnd`,
  `remoteSignInId`): each sign-in, of a session or a token, kept in a
  list of its user's (a store of the library's, `remote.signins`) with
  when, from where, with what program and when last used (written
  once in five minutes at most); one ended on its own. Nothing in the
  list is a way in: a token's SHA-256 and no session id. A session
  holds the id of its sign-in and is signed out once that is gone from
  the list, or has outlived the sessionLifetime; a token's sign-in is
  ended by taking the token away. A sign-out, signing in again and
  signing out everywhere take sign-ins off; fifty at most. A session
  or token from before the list has no id, is listed nowhere, and
  works as before. The admin user screen lists them. Run: the new leg
  `check_signins` (16 checks) and one more in `check_admin`.
- **Teams** (`remoteTeamMake`, `remoteTeamAdd`, `remoteTeamSetRole`,
  `remoteTeamRemove`, `remoteTeamRole`, `remoteTeamAllows`,
  `remoteTeamMembers`, `remoteUserTeams`, `remoteTeamInfo`,
  `remoteTeamRename`, `remoteTeamStore`, `remoteTeamInvite`,
  `remoteTeamJoin`, `remoteTeamInvites`, `remoteTeamInviteEnd`,
  `remoteTeamDelete`): users with a role each, any word, and `owner`
  kept by one at least; a store a team's own, as `remoteMine` is a
  user's, removed with it; invitations of twenty letters kept as
  hashes, once, 1 to 90 days, fifty waiting; a hundred teams a user;
  a removed user out of every team, and a new one of the name in
  none (the record's id kept with the member). Four stores of the
  library's (`remote.teams`, `remote.teamsof`, `remote.teaminvites`,
  `remote.teamstores`), changed under one lock. The admin user screen
  lists a user's teams. Run: the new leg `check_teams` (17 checks).
- **Signing in with another account** (`remoteSignInProvider`,
  `remoteServeSignIn`, `remoteSignInHandOver`, `remoteUserLinkAccount`,
  `remoteUserLinks`, `remoteUserUnlink`, and the options
  `signInAddress`, `signInReturn`, `signInAppReturns`,
  `signInWithHandler`): Google, Microsoft (a tenant, or any), GitHub,
  Apple (its answer by POST, its secret a JWT the developer makes), and
  any other OpenID Connect provider. The authorization code flow with
  PKCE (S256), a state kept once for ten minutes as a hash, a nonce,
  and a cookie that ties the sign-in to the browser that began it; the
  code taken from the server with the secret and the verifier; the ID
  token, straight from the provider over TLS, held to its issuer (a
  Microsoft token's its tenant's), the client id, its time and the
  nonce (OpenID Connect Core 3.1.3.7); GitHub's user by its id, its
  address the primary one GitHub has checked. An account is its linked
  user's, or what the application's function names; a disabled user
  is none. Two-step sign-in and apps go through a hand-over, once, for
  five minutes, an app's only with its PKCE verifier: an app is never
  sent a token in an address. A removed user's links go with them,
  and a link or hand-over never becomes a new user's of the name. Run:
  the new leg `check_signinwith` (32 checks, with the curl extension,
  against a stand-in provider of the check's own: no provider is
  asked). Found on the way: the ID token's branch split the token at
  its dots and never set the item delimiter back, so that `common` was
  not among the Microsoft tenants and an account's words were never
  cleaned; fixed, and a unit test keeps it so. Over https alone, and
  so not by the check: the binding cookie's `Secure; SameSite=None`,
  which Apple's POST needs (a unit test holds the text).
- **Broken on purpose.** Every check of this wave was run against the
  library with one thing broken at a time (a lock left out, a limit
  taken away, a hash kept as the text, a guard turned off), to see the
  checks fail: 145 breakages, each caught but four, which change
  nothing a caller can see: a key's calls left as the last request's
  (one request is one process under CGI), a sign-in id looked up
  without its shape checked (the lookup refuses an id not listed),
  `remoteTeamAllows` without its own check for nobody signed in
  (`remoteTeamRole` refuses an empty name), and an ID token's `sub`
  left unchecked (an account with no subject is refused after it).
  The checks the breakages showed missing were added: the time a
  mailed code is kept, the wrong code with and without the app's, a
  team or link record put back from an old backup, a team left
  freeing a place among the hundred, the stores a removed team and
  user leave nothing in, and a Microsoft tenant that is no id.
- **A database, made short** (`remoteDb`, `remoteSqlRun`,
  `remoteSqlRows`, `remoteSqlRow`, `remoteSqlValue`, `remoteSqlLastId`,
  `remoteSqlBegin`, `remoteSqlCommit`, `remoteSqlRollback`,
  `remoteSqlMigrate`, `remoteDbBackup`, `remoteDbRestore`): SQLite in
  the data folder, opened once a request with a busy timeout, write-ahead
  logging and foreign keys; every value given apart from the SQL, as
  UTF-8; rows by column name; what fails thrown with SQLite's words,
  into the log; transactions undone by an error or by a request that
  ends without a commit (every database a request opened is closed with
  it); migrations by steps, each once, in order, in a transaction of
  its own, kept by its SHA-256 so that a step changed after it ran is
  refused, as is a database of a later script; a backup of one moment
  while requests write (VACUUM INTO), put back only when it is whole,
  and put back while requests go on. That last was first a file moved
  onto the database's, which the breakages below showed SQLite does not
  survive when another request has it open (that request goes on
  writing a log beside the new file, or deletes the new file's log when
  it closes): the one put back is now moved in under the next number
  (`shop.1.sqlite`), the move the one moment the answer changes, the
  number written down in `shop.now` as a guide that the files overrule
  when it is behind, wrong or missing, one restore at a time, and the
  one replaced kept until the next as a way back. It works on Windows
  too, where the old way could not move a file onto one in use. The
  library's own stores stay files, as before: a store in SQLite would
  change what every deployment keeps, for no caller's gain. Run: the
  new leg `check_sql` (23 checks: eight requests at once taking the
  last of five, a read and write in a transaction, eight migrating at
  once through a step that takes a while, a backup taken under writes
  and checked by Python's sqlite3, three put back at once under
  writes, and `shop.now` behind, wrong and missing, beside files
  numbered past nine and files of names the library never gives).
  Broken on purpose 40 ways, each caught, two (no lock between two
  restores, a file moved onto one there) by the unit tests because
  they matter only when two restores meet within a moment, but four
  that change nothing a caller sees: a request's databases not closed
  at its end, or closed without a rollback (the engine closes them as
  it ends, and SQLite undoes an unfinished transaction as it closes;
  both seen on the server engine), `remoteSqlRow` reading every row
  for the first, and the file `pName.sqlite` not looked for before
  the folder is listed. The first run caught 18 of 29: the checks
  added for the rest are a rollback that ends its transaction, a
  changed step among new ones, a refused migration that leaves no
  transaction open, migrations that meet in a step that takes a
  while, a backup that holds the request's own write, and an empty
  backup refused; the restore's rework came from the same misses.
  2026-12-17: a mac x86_64 run (49976079136) answered a writer 500
  while three restores met: the third's tidy deleted the file the
  writer had just read the number of, before SQLite held it ("PRAGMA
  journal_mode = WAL: disk I/O error", reproduced on Linux in one of
  eight rounds). A restore now deletes an older file only when no
  request has it open (turning its log off fails under a request's
  lock), and `remoteDb` reads the number again once the file is open
  and opens the newest when it is two or more behind. Two checks
  added: the file left in use tidied by the next restore, and three
  writers opening the database through five rounds of three restores
  (old code: two of three runs failed; new: none of twelve). And
  eight requests opening a new database at once: some were answered
  "PRAGMA journal_mode = WAL: database is locked" without the busy
  timeout's wait (main, run 49894390389, as eight migrated at once),
  so `brDbWal` waits for it, five seconds at most; checked by eight
  opening a new database at once, twelve times (old: one of a
  hundred rounds failed; new: none).
- **Publishing with a way back** (`remote_kit.py publish`, `rollback`,
  `releases`): releases side by side in one folder, each laid out and
  checked as `deploy` does, `current` a link moved onto the new one in
  one rename (so a request is answered by one release or the other,
  never a mix), one state folder and one secrets file every release
  shares through links (`secret --kit .../current` writes through the
  link rather than replacing it), `--probe` that leads `current` back
  and removes the release when its page answers wrong, `rollback` to
  the release before or one named, refused when the release has
  something wrong in it, and the newest five kept, always with the
  current one and the one before (a release made with the clock set
  back included). Linux and macOS: Windows gives links to few
  accounts, and there `deploy` stays the way. The try-out server now
  finds its site folder for each request, as a web server does, so
  that it follows `current`. Files go back and data does not; the
  README says to back a database up before a release that migrates
  it. Run: the new leg `check_publish` (15 checks: six releases
  served by one try-out server that is never restarted, a secret and
  stored data across them, 75 requests while `current` moves six
  times, a release refused on its probe, and the refusals). Broken on
  purpose 20 ways, each caught, two (the move done as a delete and a
  new link, the web server's settings naming the release instead of
  `current`) by the unit tests only. Through a real nginx with the
  settings `publish` writes, and a real Apache with the kit's own, two
  checks each: a release, the next and a rollback served through
  `current` with what the first kept, and a link put inside
  `current/site` still refused (the link the servers follow is the
  one at the start of the path alone).
- **Caddy** (`webserver/caddy-site.conf`): the settings of a site for
  Caddy 2 with fcgiwrap, imported inside the site's block, as nginx's
  are: the same refusals (scripts, dot files, a request over a
  megabyte), the engine run for a `.lc` page that is there and for
  nothing else, and no other address with `.lc` in it handed out as a
  file. Caddy has no setting that refuses a link inside the site; the
  file says so, and the kit's check refuses one that leads out of it.
  `deploy`, `publish` and the Deploy window write it with the rest.
  Run: the new leg `check_caddy` (the protocol, privacy, sessions,
  origins, together, webhook, link and upload checks again through a
  real Caddy, over http and over https with a certificate of Caddy's
  own, where Caddy tells the engine the request came over https and a
  client's own X-Forwarded-Proto does not) and `publish` through it;
  CI installs Ubuntu's caddy. Broken on purpose 8 ways: 6 caught by the
  leg; the refusal's `(?i)` only by the unit tests (Linux's files are
  case-sensitive), and a `REDIRECT_STATUS` the engine never reads,
  which was then taken out.
- **Found on the way, in the server engine**: on Linux a request whose
  variables held a byte that was not text in the locale's encoding
  (UTF-8 under the C locale that Apache and systemd start programs
  with; any byte that is no UTF-8) ended before the page ran, with no
  answer at all. A header with an accented letter was enough, a cookie
  another page of the site set, say. `engine/src/srvcgi.cpp` now reads
  such a variable as UTF-8, as the Mac server always has; requests that
  ran before see the same values. `server_check.py`'s new
  `run_env_bytes` fails on the engine before the change (three of its
  four, the fourth being the same request under a UTF-8 locale, which
  passes on both), and the Apache, nginx and Caddy legs make such a call
  through each server.
- **A client for Python programs** (`python-client/beyond_remote.py`,
  MIT, Python 3.8 and its standard library alone): calls, errors as
  `RemoteError`, the session cookie or a token, keys for programs,
  calls sent again under a key, batches, uploads with word of how far
  they have come, links to files. `remote-check/client-test.py` holds
  it to what `client-test.js` holds the web client to, against the
  same server, with a server of its own between them where a request
  must be watched, lost or answered for the server (154 checks, the
  six of a real key for programs among them). The kit carries it in
  `python-client/`.
- **Found by the Python client, in the server engine**: every cookie a
  script put without a path or a domain, the session's among them, went
  with `Path=; Domain=`. A browser ignores an empty attribute (RFC 6265);
  Python's `http.cookiejar`, under `urllib` and the requests module,
  dropped the whole cookie, so that no Python program stayed signed in.
  `srvcgi.cpp` now leaves an empty one out, which is what a browser
  made of it already; `server_check.py` fails on the engine before (two
  checks), and the client reads such a cookie as a browser does, for
  the servers that run that engine.
- **The try-out server** ran a page for a body that never came whole (a
  client that stopped an upload part way): the part that came went to
  the engine as a request of its own. It now closes the connection, as
  a web server does (`test_a_body_that_never_came_whole_runs_no_page`).
- **A link changed in the last letter of its signature got the file**
  one time in four: the last of 43 letters of base64 holds two bits no
  byte reads, and the server compared the bytes it read. It compares
  the text it writes now; every link it made works as before. Found by
  the Apache leg's "a changed link gets no file", which changes that
  letter and so failed only when it was an "A"; `check_links` now
  changes it to the other text of the same bytes every time, and fails
  on the library before.
- **IIS** (`webserver/iis-web.config`): the settings of a site for IIS
  on Windows with its CGI module, copied into `site\` as `web.config`:
  the engine run for a `.lc` page that is there and for nothing else,
  the same refusals (scripts in any case of their letters, a name
  that starts with a dot, a request over a megabyte, a doubly escaped
  address), and the engine's own error answers passed through as they
  are instead of IIS's pages. Its first lines say what a server needs
  once: the CGI feature, the engine allowed as a CGI program, IUSR's
  rights on `private\`, `private\state` and the engine, and a log
  file of the library's own, since IIS keeps nothing a CGI program
  writes to its error output. `deploy --engine-path C:\...`, `publish`
  and the Deploy window write it with the rest. Run: the new leg
  `check_iis` sets up a real IIS site with that very file on the
  Windows build (`--iis yes`, after `Install-WindowsFeature Web-Server,
  Web-CGI`) and runs the protocol, privacy, sessions, origins, together,
  webhook, link, upload and header checks through it, with the
  addresses Windows reads in ways of its own (`::$DATA`, a trailing dot
  or space, any case). The unit tests hold the file to the kit's
  script kinds and limit; the leg is verified on the Windows runner
  only, since no IIS is to be had here.
- **An automated review of the first pull request** (four findings,
  each real). The queue: two runners that both found a task a runner
  that died left each took it back, so that it ran twice; a runner now
  makes the task its own by moving it to a name of now before it reads
  it, as it does a task that is due. `check_queue`'s new check (three
  runners at once, thirty such tasks) found a task run twice on the
  library before, and none since, three times of three. The contact
  sample: past 500 messages the inbox was a table the screen players
  refuse, the spreadsheet past 20,000 letters an area they refuse, and
  a name sent with a tab a cell they refuse, each refusing the whole
  screen, and with it the owner's way to the messages. The inbox shows
  a hundred to a page now, the spreadsheet comes in parts of whole
  rows, and no cell holds a tab or a NUL; `check_contact` fills the
  store with 150 such messages and holds every screen to the web
  player's rules (five checks that fail on the sample before).
- **An automated review of the fourth wave's pull request** (two
  findings, each real). Signing in with another account: a provider
  tells its subjects apart by case, and the links were kept under keys
  and compared with `is`, neither of which does, so `usera` signed in
  as the user `UserA` was linked to (and linking it to another user was
  refused as taken). A link is kept under the SHA-256 of its subject
  now, and the subject compared letter for letter; `check_signinwith`
  links both to two users and signs in as each (two checks that fail on
  the library before). Publishing: a probe that could not reach the
  page at all raised its error past the way back, leaving the release
  it had not looked at current; it now counts as an answer that is
  wrong, and a unit test publishes with a probe at a closed port. And
  the slip made while fixing the first, a second `brLinkKey` the engine
  compiled without a word and never ran, is held by a unit test that no
  handler of the kit is written twice.
- **IIS answered every request with 502.2** (the Windows build's
  `check_iis`, 2026-12-16). The server engine read `DOCUMENT_ROOT` as a
  CGI program starts and stopped, with no output, when it was not set;
  IIS never sets it for a CGI program. Found by the check's own
  diagnosis: the engine run by hand with the variables IIS passes ended
  the same way, and with `DOCUMENT_ROOT` added ran the page. The engine
  now makes the root from the page's path less its address
  (`SCRIPT_NAME`), and leaves it empty where the one does not end with
  the other; a request that has `DOCUMENT_ROOT` is as before.
  `server_check.py`'s `cgi no document root` runs pages that way on
  every platform (three of its checks fail on the released engine).
- **Invitations made in one second came in either order**
  (`check_teams` on linux-arm64, 2026-12-16). `remoteTeamInvites`
  listed them the newest first by the second they were made in, and
  those of one second in the order of an array's keys, which is none.
  Each now has its place among the team's invitations, and those of one
  second are listed the last made first. A new check makes fifty in a
  row and reads them back in order: it failed three runs of three on
  the library before.
- **IIS: a body over 48 KB was "not a call"** (the same Windows run,
  once IIS answered). The engine read `$_POST_RAW` in a loop whose
  every read went to the start of the buffer, over the one before. On
  Linux and macOS one read waits for the whole body, so it never
  showed; on Windows a read of a pipe gives what has come so far, and
  IIS hands a body over 48 KB on in two. Each read now goes on from
  where the last ended. `server_check.py`'s `cgi body in pieces` writes
  150,000 bytes 4 KB at a time (it passes on the released Linux engine
  too, which waits; Windows is where it tells).
- **Two runners took back one task a runner that died left, on
  Windows** (the dead-runner check, failed in two of three Windows runs;
  never on Linux or macOS). The diagnostics added for it showed the
  same task, at the same try, taken back by two runners, each moving
  "its" file to waiting. A move within one folder was the claim, and
  why Windows let two runners each make that move is not known; the
  run stage's claim, from one folder to another, held under the same
  contention in every run. Taking back is now claimed first by making
  a folder named for the task's file in `queue/taking/`, which of two
  runners one makes on every system; the folder goes when the runner
  is done, and one a runner that died left goes after an hour, so the
  task is taken back then. A new check leaves such a folder and sees
  the task wait for it and then come back once.
- **IIS sends a CGI program's standard error to the browser** (the
  Windows run, 2026-12-16: a changed link's answer never ended for
  Python's HTTP client, twice). IIS puts what a CGI program writes to
  its standard error into its answer, ahead of the page's headers, as
  a PHP report of 2002 says it did then. The library wrote its log
  there when no `logFile` was set: the refused link's log line became
  the first "header", Python's client then found no length and waited
  for a close that a kept connection never makes, and a refusal's
  reason (or a script error's, with the script's lines) reached
  whoever had sent the request. The iis-web.config comment had said
  IIS keeps nothing of it. Under IIS (`SERVER_SOFTWARE` begins with
  `Microsoft-IIS`) the library now never writes there: its log goes to
  `remote.log` in the state folder unless `logFile` names another file,
  and a page's `errorMode` is `"quiet"` where it would have been
  `"stderr"`. Other web servers are as before. The IIS check now proves
  the premise (a line a page writes to standard error is taken into
  its answer: one shaped like a header goes to the client as one, any
  other turns the answer into IIS's 502),
  that a refused link's answer holds no log line, that the line is in
  `remote.log`, and that a page that fails before `remoteServe` shows
  nothing of the server; `check_accounts` runs pages as IIS would on
  every platform (four checks that fail on the library before).
- **IIS answered `/remote.lc/x` with 502** (the same run, once the
  leg ran to its end). IIS runs `remote.lc` for it, and the engine
  finds the page by taking parts off the end of `PATH_TRANSLATED`; but
  on Windows `$_SERVER` keeps the path as the web server gave it (the
  engine sets the process's environment, and `$_SERVER` is read from
  the C runtime's copy), so `remoteApp` looked for the application in
  a folder named for the page and the page stopped. The library now
  finds the page the way the engine does; a path that names a file is
  used as it is. The engine is left as it is, for Seth to decide.
- **The engine's new name** (OXT-Beyond's server zip calls the engine
  `oxt-beyond-server` and keeps `livecode-community-server` beside it
  for a while): the kit's settings for Apache, nginx, Caddy and IIS,
  the shared host's steps, the Try Out window and the docs name the
  new one. A shared host's `lc.cgi` runs whichever is there, the new
  name first, and the container copies an old zip's engine to the new
  name; `remote_check.py` takes the engine from a zip by the new name
  first and runs `lc.cgi` with each.

## Before it may merge

To the experimental repository's main branch:

- [x] `remote_check.py` green in a Linux build of the branch, with that
      build's own engines (phase 2a: 2026-12-10, x86_64 and arm64).
      Again for phase 2b and whatever follows, before merging.
- [x] Phases 3 and 4 in a Linux build of the branch (2026-12-11, run
      48670360361 at d8331be8): the check 303 of 303 on x86_64 and
      arm64 with that build's engines, and the IDE's compile check and
      Everyday IDE tasks green with the changed builder script.
- [ ] The same on Windows and macOS. The step is in both workflows
      since 2026-12-10 (no Apache there; the stack client, the sample
      stack and the builder's guard run in those builds' engines).
      The first Windows run (48670365288, 2026-12-11) passed all but
      the guard: 191 of 193. **The guard stopped every standalone
      build of that run's Everyday IDE tasks without a word**:
      `textDecode(..., "ISO-8859-1")` on a stack file's bytes threw in
      the Windows engine (error 834), where it does not on Linux. The
      guard now reads files as bytes and decodes nothing, and an error
      inside it lets the build go on; the second Windows run
      (48682249342 at 7c114261, 2026-12-11) was green throughout: the
      check 212 of 212 with the guard's twenty, and the Everyday IDE
      tasks' standalone builds. macOS has not run. On Windows the server library sets no umask
      (the folder's access list decides who reads the state folder).
- [x] Everything through phase 7 in Linux and Windows builds of the
      branch (2026-12-11, runs 48709735361 and 48709737852 at
      950b78cf, every job of both green): the check 673 of 673 on
      Linux x86_64 and arm64 with Apache, nginx, the kit's container,
      Valgrind, the Deploy stack and the screen player with its
      hostile server (its browser leg skipped there: no Playwright for
      node on that runner, which is not a pass); 401 of 401 on Windows
      (no web servers there); the web check with both standalones in
      Chromium; the Remote Client Library's own tests and the
      dictionary validator in the engine tests of every leg; the
      Everyday IDE tasks, light and dark; the kit zip as an artifact.
      The first builds of that round (at 7e80e194) failed in one
      place: the dictionary validator refused `remoteCall`'s entry,
      whose syntax named a parameter the entry did not describe.
- [x] macOS. The step's first run (48709740619, 2026-12-11) stopped
      before its first check on both Mac legs: the Mac test job checks
      out a few folders only, and the check reads the two script
      libraries and `ide-support`. The folders are added (and
      `test_remote_kit.py`, class MacCheckout, holds the list to what
      the check reads). The rerun (48723293247 at 5f245031) was green
      on Apple silicon, every job, the check 405 of 405. On the Intel
      leg the IDE's engine ended on signal 11 in the guard test's last
      check, three times of three (two attempts of that run, and
      48753066373 at 65435881, which logged the crash report): in
      `MCDataFirstIndexOf`, the engine's own byte search, which
      compared past the end of the data when a search with bytes to
      skip found nothing (`byteOffset(mark, data, skip)`, as the guard
      looks on after a mark that is not on a line of its own, here in
      the builder's own script). An old fault of the engine's, not the
      guard's: the limit of the search is put right in
      `libfoundation/src/foundation-data.cpp`, with a test
      (`tests/lcs/core/strings/byteoffset.livecodescript`,
      TestByteOffsetSkipToTheEnd, which ends the released 0.2.9 engine
      on signal 11 on Linux too). The answers of `byteOffset` are as
      they were. The Intel job's later failures (the IDE screenshots)
      came of its steps after the failed check being skipped. Result
      of the builds with the engine's fix (48772991899 at 44bf6205):
      the check 405 of 405 on the Intel leg, the guard test to its
      end. The Intel leg's two screenshot steps still failed, as in
      every run of this branch there and in none of main's: the
      navigation bar's rows in the Inspector and a check box of
      Preferences read as grey. Not the skipped steps, as first
      thought: the tour's own window lists show a question of macOS
      (UserNotificationCenter, 260 by 248 at 830,176) on the screen
      over those windows, which main's runs do not have, so it comes
      of this check's step, on the Intel runner only. The check now
      looks for such a question before it begins and after each leg
      that runs an engine, logs its words and closes it on a runner
      (`mac_question`, tests in class MacQuestion). The next run
      (48795012672 at d09670b3) was green, every job on both Mac legs,
      the check 405 of 405 and every screenshot step done. The
      question was macOS 15's "Allow "Python" to find devices on local
      networks?", up by the end of the stack client's test: it is
      about the check's own Python (the try-out server and the
      clients it starts), not about OXT-Beyond or a standalone. A
      person who runs `remote_kit.py serve` on a Mac may be asked the
      same of Python once, and macOS asks it of any app that calls a
      server on the local network; neither is this kit's to answer.
      Linux (48772998091) and Windows (48773002576) at 44bf6205, the
      engine's fix: green, each after one job was run again for a
      cause outside this branch (the runner's package source answered
      403; the Windows `dictionary` screenshot step, which comes and
      goes on main too).
- [ ] The builder's refusal seen in a running IDE: the Everyday IDE
      task `standalone-server-only` (2026-12-11) marks the task's
      stack, builds with the dialogs on and reads what the IDE says;
      it has not run yet. The other Everyday IDE tasks are green with
      the changed builder script on Linux and Windows.
- [ ] seth told of the change to the Standalone Builder's script.
- [x] The before-and-after comparison CONTRIBUTING.md asks for
      (2026-12-11, `tools/ci/standalone_same_check.py`, by hand with
      the released 0.2.9 Linux IDE; it is in no workflow). Unmarked
      stacks built three times, with the released builder script, with
      it again, and with the released script plus this branch's
      changes to it: 10 files built before and 10 after, 7 the same to
      the byte, and the 3 left out are the built programs, which
      differ between two builds with the released script as well. Both
      programs were started and each said the same of itself before
      and after (its stack's properties, its custom properties, its
      script's digest). Linux only, and one target of a stack with
      stack files: with two targets the builder's own "a stack with
      the same name is already open" dialog comes up with either
      script.
- [x] An Apache leg (2026-12-10).
- [x] An nginx leg (2026-12-11, with 0.2.9's engine: nginx 1.24 and
      fcgiwrap set up with the kit's `nginx-site.conf`, which now has
      fcgiwrap run the engine and the engine the page, as Apache's
      Action does; every check but the calls at the same moment, which
      0.2.9's engine fails everywhere). In a build of the branch: not
      yet.
- [x] Phase 2's rate limits and fuzzing (2026-12-10, with 0.2.9's
      engine).
- [x] The calls-at-the-same-moment checks seen passing with this
      branch's engine (2026-12-10).
- [ ] The sample tried by hand in Chrome, Firefox and Safari. By
      machine since 2026-12-11: the check's browser leg uses the page
      in each browser Playwright has (quotes, sign-in, the cookie
      HttpOnly and SameSite=Lax as the browser holds it, nothing in
      the page's storage) and has another site's page, open with the
      visitor's cookies, try to call, to learn who is signed in and to
      sign the visitor out with a plain post: 19 of 19 in Chromium
      with 0.2.9's engine. Firefox and WebKit were not there to run
      it, and nobody has tried it by hand.
- [x] A security review of the server library by someone who did not
      write it (`/security-review` at least; a person if one offers).
      A read by its author on 2026-12-11 found one thing, fixed that
      day with its check: a name a page exposed that the application
      script did not have went on along the message path to a handler
      of that name in a library in use, so a page that exposed
      `remoteSignIn` by mistake let any caller sign in as anyone. The
      library now runs only a handler the application script itself
      has (`the revAvailableHandlers`), and "own handlers" in the
      check holds it. Fuzzing that day: 7,500 requests over three
      seeds, no engine crash and nothing said that should not be.
      A second read on 2026-12-11, by a reviewer given the code and
      not its author's account of it, found no way to run a handler
      that is not exposed and no way to read the application script.
      What it found, fixed that day, each with its check: a megabyte
      of JSON took the engine half a minute to read and a hundred
      thousand nested lists ended it, both before the list of exposed
      handlers is looked at (a request is now 64 KB unless the page
      names more, and one with lists more than 32 deep is refused
      before it is parsed); sign-in tries counted by exact address,
      which an IPv6 subscriber has a whole /64 of (counted by /64
      now); a server's `set` could rewrite the player's own start
      screen; a kind or a key with a comma in it passed the player's
      lists; patterns that ended with `$` took a last line break; the
      stack client put a token from a server into a header as it
      came, and took an address with a line break in it; `check`
      missed a folder in `site/` that is a link to outside it; the
      web server settings denied fewer kinds of file than `check`
      names, and by exact case. Found and NOT fixed, for whoever
      takes it to a release:
      - (Fixed later that day: JSON Codec read a string of many
        escapes in time that grew with the square of its length; it
        looked for the closing quote again from every escape. Its
        answers are unchanged, its tests pass, and a test of many
        escapes is added. The 64 KB limit stays in front of it.)
      - A password check costs about 1.7 s of the server's time and
        the limit is per caller, not per account or in all: many
        callers can keep a server busy. The sample does not show a
        limit by account. (Counted by account since 2026-12-15, phase
        8; many callers trying many names still cost a check each.)
      - Files under `private/` are written readable by every user of
        the server (0644); `private/state` alone is 0700. (`check`
        warns of it where another account serves, phase 8.)
      - Session and token files are removed when they are met after
        their time, and nothing sweeps the rest. ("Sign out
        everywhere" was added later that day:
        `remoteSignOutEverywhere`, with seven checks. And the engine
        does sweep the sessions, phase 8.)
      - libURL follows a redirect and sends the token on to where it
        leads. (Fixed 2026-12-15, phase 8.)
      - The library does not set the page's `errorMode` (the sample
        page does). (`check` warns of an exposed handler with no
        `return` since later that day. Fixed 2026-12-15, phase 8.)
- [x] The hand tests run by machine (2026-12-11, on seth's Linux
      machine under a hidden display, the Linux build of 44bf6205, 55
      screenshots kept): the web sample in Chrome, the Quote Desk, the
      player, the builder's refusal in the running IDE with four
      ordinary stacks built and run beside it, the Deploy to Server
      window with a script written for it, and odd input. All as the
      steps expect, but for what follows. Fixed that day, each with
      its check: the builder did not see the mark on the FIRST line of
      the script of a card or a control in a saved stack file, where
      the script's length is before it and no line end (now read in
      the formats 2.7, 5.5, 7.0 and 8.1, short scripts and long); a
      call to a server that is not there said the engine's "error"
      (now "The server could not be reached", the engine's words
      after); the Deploy window's sign-in label was cut off, its
      status box had no scroll bar and it named a tool path a kit
      does not have; the README and the guide did not say that File >
      Open Stack shows a script-only stack's script and not its
      window (`go stack` does). Then polished the same day (0b63a347 and the commit
      after it), each with its check: the kit's three stacks show
      their windows when opened with File > Open Stack and do not
      make the IDE ask to save them; the Quote Desk shows a password
      as dots; the player's window can be resized and its controls
      follow; the Deploy window says when a handler is for signed-in
      users and the script signs nobody in; a sign-in that works is
      not counted as a try, and the refusal says "Too many tries";
      the web sample clears its password box.
      A machine does not judge how it feels to use: seth's
      own hour with it is still owed.
- [ ] seth has tried it on his own server and says so.

To OXT-Beyond (a release), all of the above and:

- [ ] The rest of phases 3 and 4 (HTML5 and Android runs of the stack
      client, Deploy to Server in the IDE).
      Android, 2026-12-11 (run 48839633043, bd96c836): the stack
      client's calls against a server inside the test
      (`remoteclient-calls`, six tests) and the screen player opening
      an application (`remoteplayer`) pass in an Android app with this
      branch's engine on the emulator, 20 failures all in the baseline
      and none new. With 9.6.3's engine they fail, as that app has no
      `jsonEncode`, and are in its baseline with the byteOffset test,
      which stops that engine as it stopped the Intel Mac's.
- [x] The lawyer's read: seth, 2026-12-10, "our lawyers assure us this
      is all standard and above board. We must simply follow the terms
      of the GPL." The guide's licence section is the terms to follow.
- [ ] The full legacy comparison CONTRIBUTING.md asks for, for anything
      that by then touches the IDE or the Standalone Builder.
- [ ] A period as "experimental" in a developer preview, with the forum
      asked to attack the sample.

## Next step

The web standalone check's first run in a Linux build, with the Everyday
IDE task `standalone-server-only`. Then the live-site
check, Deploy to Server, the Android run, and phases 5 to 7. The pull
request stays a draft throughout.
