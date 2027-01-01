# How a line of script becomes a result

This is for everyone who changes the script language in the engine: what happens
between a message and its result, which file does it, and which old habits have to
stay because stacks count on them.

A name in `this font` is a function, class or variable of the engine. The file
that has it stands behind it, and is in `engine/src`.
`tools/ci/tests/test_script_pipeline.py` looks each of them up there, so this page
cannot go on naming what has moved.

## The way in short

| | Station | What comes in | What goes out | Where |
| --- | --- | --- | --- | --- |
| 1 | Send | a click, a timer, `send`, `dispatch` | a message with a target | `objectmessages.cpp` |
| 2 | Message path | the message | the objects that may handle it, one after the other | `object.cpp`, `card.cpp`, `stack.cpp`, `dispatch.cpp` |
| 3 | Compile | an object's script, when its first message comes | a list of handlers, each a tree of statements and expressions | `hndlrlst.cpp`, `handler.cpp`, `scriptpt.cpp` |
| 4 | Run | a handler and its parameters | how it ended | `handler.cpp`, `exec-keywords.cpp` |
| 5 | Work out | an expression | a value | `express.h`, `operator.cpp`, `exec.cpp` |
| 6 | Call | the name of a handler and parameters | station 2 again, one level deeper | `keywords.cpp`, `exec-keywords.cpp`, `scriptcalls.cpp` |
| 7 | Result | `return`, or an error | `the result`, `it`, or a list of errors | `exec.cpp`, `oxterror.cpp`, `uncaughterror.cpp` |

One thread runs all scripts. A script that waits (`wait`, `answer`, `go` with a
visual effect) runs the event loop from where it stands, so that new messages, and
their handlers, run in the middle of the one that waits.

## An example

```
on mouseUp
   put item 2 of "a,b,c" into tValue
end mouseUp
```

1. The button gets a click, and `OXTObject::message` (`objectmessages.cpp`) sends `mouseUp`.
2. No front script takes it, so it goes to the button: `OXTObject::handleself`
   (`object.cpp`).
3. The button's script has not been compiled yet, so `OXTHandlerlist::parse`
   (`hndlrlst.cpp`) does it. `mouseUp` becomes an `OXTHandler` (`handler.h`) with one
   statement, an `OXTPut` (`cmds.h`). That has an expression, an `OXTChunk`
   (`chunk.h`), which says "item 2" of another, an `OXTLiteral` (`literal.h`), and a
   place to put it: the variable `tValue`, an `OXTVarref` (`variable.h`).
4. `OXTHandler::exec` (`handler.cpp`) makes the handler's variables and runs its
   statement: `OXTPut::exec_ctxt` (`cmds.cpp`).
5. That works out the expression, `OXTChunk::eval_ctxt` (`chunk.cpp`), which has
   `OXTStringsMarkItemsOfTextByRange` (`exec-strings-chunk.cpp`) find the item in the
   text, by the item delimiter of this handler, and puts it into the variable.
6. The handler ends. `the result` is empty, and the click is over.

## 1. Send

- `OXTObject::message` (`objectmessages.cpp`) sends what the engine has to say: clicks, keys,
  timers, `openCard`. It sends nothing when the object is deleted, when messages are
  locked (`OXTMessagesAreLocked`, `lockmessages.h`), after an `exit to top` (`OXTExitToTop`,
  `scriptflow.h`), or to a disabled control under the browse tool. It sets `the
  target` and `the defaultStack` and puts them back afterwards. When the message is over, it
  empties `the result`, and tells of an error that no script caught (station 7).
- `OXTObject::dispatch` (`objectmessages.cpp`) does it for `send` and `dispatch`: the error
  and the result go to the script that has sent it.
- `send ... in` waits in a list with its time, and goes the first way when it is due.

## 2. Message path

`OXTObject::handle` (`object.cpp`) hands a message from an object to its owner until
one takes it. Each kind of object has its own, for what comes in between:

1. the front scripts, newest first: `OXTMessagePathHandleInFront` (`messagepath.h`)
2. the target: the `before` handlers of its behavior, its own handler, the behavior's
   handler if there is none or if it passes, and the `after` handlers:
   `OXTObject::handleself` (`object.cpp`)
3. its groups, its card and the card's background groups: `OXTCard::handle`
   (`card.cpp`)
4. its stack, the stack's externals, and the main stack: `OXTStack::handle`
   (`stack.cpp`)
5. the library stacks and the back scripts: `OXTMessagePathHandleInBack`
   (`messagepath.h`)
6. the application's externals and the libraries written in xTalk Builder:
   `OXTDispatch::handle` (`dispatch.cpp`)

A handler that passes says so with a code (station 4), and the message goes on. In a
stack whose `hyperTalkCompatible` is true, the way is HyperCard's in a few places.

## 3. Compile

Each object has an `OXTObjectScript` (`objectscript.h`): the text of its script, the
handlers that come out of it, and the behavior that goes with it. The script is
compiled when the first message comes to the object, `OXTObjectScript::Compile`
(`objectscript.cpp`), or when it is set, `OXTObjectScript::Recompile`
(`objectscript.cpp`). One that does not compile is not tried again until it changes.

- `OXTScriptPoint` (`scriptpt.h`) is a place in the text. `OXTScriptPoint::next`
  (`scriptpt.cpp`) reads the next word, number, quoted text or sign, and
  `OXTScriptPoint::lookup` (`scriptpt.cpp`) finds what a word means at this place, in
  the tables of `lextable.cpp`: "word" is one thing where a command is expected and
  another in an expression.
- `OXTHandlerlist::parse` (`hndlrlst.cpp`) reads the top level: handlers, script local
  variables, globals and constants.
- `OXTHandler::parse` (`handler.cpp`) reads a handler line by line.
  `OXTN_new_statement` (`syntaxfactory.cpp`) makes the object for the command that a line
  starts with, by the list in `newobj.cpp`, and that object reads the rest of the line
  itself. A line that starts with another word is a call: `OXTComref` (`keywords.h`).
- `OXTScriptPoint::parseexp` (`scriptpt.cpp`) reads an expression and makes a tree of
  it by the rank of its operators (`Factor_rank`, `parsedef.h`): `^` before `*`,
  that before `+`, that before `&`. `^` goes from right to left, all others go from
  left to right. A name can be a variable, a constant, a function's name when "("
  follows, or a word that means itself.
- A handler that does not compile is read once more with the words that came later
  into the language, `OXTNewSyntaxRetry` (`scriptpt.h`). So an old script that uses
  such a word as a name goes on doing what it did.
- Whoever finds that something is wrong tells the script point,
  `OXTScriptPoint::adderror` (`scriptpt.h`), which knows the line and the column. It
  writes them into the list of errors, `OXTperror` (`oxterror.h`): first the cause, then
  what it was a part of.

`do`, `value()` and a merge template compile a text while a script runs, inside the
handler that asks: `OXTExecContext::doscript` and `OXTExecContext::eval` (`exec.cpp`).

## 4. Run

`OXTObject::exechandler` (`object.cpp`) runs a handler of an object, and
`OXTObject::execparenthandler` (`object.cpp`) one of its behavior. First they look
how deep the calls are: `OXTHandlersAreTooDeep` (`callstack.h`).

Each run of a handler has an `OXTExecContext` (`exec-context.h`) of its own. It says
which object and which handler run, and it has what a script sets for itself alone:
the delimiters, `the caseSensitive`, `the numberFormat` and the like. It also has the
code that says how the last statement ended (`Exec_stat`, `parsedef.h`):

| Code | What it is | Who takes it |
| --- | --- | --- |
| `ES_NORMAL` | go on | |
| `ES_ERROR` | it failed, and the error is in the list | the next `try`, or the end of the message |
| `ES_NEXT_REPEAT`, `ES_EXIT_REPEAT`, `ES_EXIT_SWITCH` | `next repeat`, `exit repeat`, `break` | the loop or the switch around it |
| `ES_RETURN_HANDLER`, `ES_EXIT_HANDLER` | `return`, `exit mouseUp` | the handler |
| `ES_PASS` | `pass` | the message path |
| `ES_NOT_HANDLED` | nobody had such a handler | who has sent it |

`OXTHandler::exec` (`handler.cpp`) makes the parameters and the variables, empties
`the result`, and runs the statements one after the other. The blocks of `if`,
`repeat`, `switch` and `try` run in the same way: `OXTKeywordsExecuteStatements`,
`OXTKeywordsExecTry` (`exec-keywords.cpp`). Between two statements

- the debugger is asked, when there is a breakpoint or the script is stepped
  through: `OXTScriptDebugger::IsFollowing`, `OXTB_trace` (`scriptdebugger.h`)
- what could not be done in the middle of a statement is done:
  `OXTActionsRunAfterStatement` (`actions.h`), which deletes objects, for one
- the script gets an error if there was no memory for what the statement did:
  `OXTNoMemoryAfterStatement` (`nomemory.h`), which
  [the page about memory](memory-and-failures.md) describes
- a statement that failed can run again, when the debugger has stopped at it and the
  user goes on: `OXTB_retrystatement` (`scriptdebugger.h`)

## 5. Work out

An expression is a tree of `OXTExpression` (`express.h`), and each part works out its
own value from those of the parts below it: `eval_ctxt`. The value is an `OXTExecValue`
(`exec-value.h`): a number as it is, or a text, an array or data that is shared and
counted. Numbers become text only when somebody needs text, by `the numberFormat`.

The classes read the parameters, and the functions that do the work have their names
after what they do: `OXTStringsEvalToUpper` (`exec-strings.cpp`), `OXTMathEvalMax`
(`exec-math.cpp`), `OXTInterfaceExecGo` (`exec-interface.cpp`). Each library of them
has a header, such as `exec-math.h`, and `exec.h` includes them all. A function that
fails says so to the context (`OXTExecContext::LegacyThrow`, `exec.cpp`), which writes
the error and sets the code; everybody above it looks at `OXTExecContext::HasError`
(`exec-context.h`) and leaves.

A plain expression of numbers and variables can be worked out in one go, without the
tree: `OXTcompiledexpressions` (`operator.h`). It gives the same.

A script can make an expression of any length and depth, and `value` it. `1+2+3+...`
is a tree in which each `+` has all those before it on its left, so the compiler takes a
row of more than 250 operators apart: `OXTOperatorChain` (`operatorchain.h`) works them
out one after the other. What really is in each other, as `abs(abs(abs(...`, takes a part
of the stack for each one. Every function that calls itself for each thing in a thing
asks first if there is room for one more, `OXTExecIsTooDeep` (`exec-context.h`) or, while a
script is read, `OXTScriptPoint::istoodeep` (`scriptpt.h`), and it is an error if not.

## 6. Call

`OXTComref` and `OXTFuncref` (`keywords.h`), for a command and for a function, work out
the parameters, `OXTKeywordsExecSetupCommandOrFunction` (`exec-keywords.cpp`), and
call: `OXTKeywordsExecCommandOrFunction` (`exec-keywords.cpp`), which `scriptcalls.cpp`
answers.

- A private handler of the same script is called at once. Everything else goes the
  message path, from the object whose script calls.
- A parameter with an `@` is given as the variable itself, or as an element of an
  array. All others are given as values.
- The user can stop scripts at each call and in each turn of a loop:
  `OXTScriptsAreStoppedByUser` (`scriptflow.h`).
- `OXTScriptContexts` (`scriptcontexts.h`) lists the handlers that wait for one that they
  have called, for `the executionContexts`, `do ... in caller` and the debugger.
- `OXTScriptCaller` (`scriptcontexts.h`) says whose script has called, for what is not told
  so: an external, or a handler of an extension. Nobody has if the engine sends it a
  message, or a script that no longer runs (`send ... in 5 seconds`). The object that the
  message is for stands in then (`OXTMessageCaller`, `scriptcontexts.h`).

## 7. Result and errors

**The result** is one for all scripts, and `scriptresult.cpp` keeps it, together with
how a handler has returned. `OXTScriptResultFinishCommand` and
`OXTScriptResultFinishFunction` (`scriptresult.h`) then give the script that called what
it gets:

| | A command | A function |
| --- | --- | --- |
| `return x` | `the result` is x, `it` stays | its value is x, and so is `the result` |
| `return x for value` | `it` is x, `the result` is empty | its value is x, `the result` is empty |
| `return x for error` | `the result` is x, `it` is empty | `the result` is x, its value is empty |

The built-in commands set it too, with `OXTExecContext::SetTheResultToValue`
(`scriptresult.cpp`) and those beside it.

**Errors** are a list, `OXTeerror`, of class `OXTError` (`oxterror.h`).
The first line is the cause, and everyone who leaves because of it adds where they
were, up to 1,025 lines. A line has the number of the error, the line and the column
in the script, and a name where there is one:

```
153,6,1                      divided by zero, in line 6
223,6,1                      in the expression of "get"
241,6,1,inner                in a statement of the handler "inner"
353,0,0,button id 1003 ...   in the script of this object
573,2,1,inner                in the call of "inner", in line 2
241,2,1,outer                in a statement of the handler "outer"
```

`throw` puts its text in the place of the list. `OXTKeywordsExecTry`
(`exec-keywords.cpp`) takes the list, empties it, and gives it to the `catch`.

An error that gets to the end of its message is told to a script with `errorDialog`,
which the IDE shows, or is written to the terminal: `OXTUncaughtErrorOfMessage`
(`uncaughterror.cpp`).

**The end of everything:** `exit to top` asks `OXTExitToTop` (`scriptflow.h`), and every
loop, handler and message looks at it and leaves with `ES_NORMAL`. Who has started
the first handler clears it.

## What all handlers share

Each of these is there once, and has an owner. A message that comes in the middle of
another uses the same ones, so whoever starts one saves some of them, and puts them back.
(`OXTeerror` and `OXTperror` are still global variables.)

| Name | What it is |
| --- | --- |
| `OXTeerror`, `OXTperror` (`oxterror.h`) | what failed while a script ran, and what does not compile |
| `OXTErrorsGetObject` (`oxterror.h`) | the object whose script had the error |
| `OXTErrorsLocked` (`oxterror.h`) | who wants no errors written down, for as long as there is one: a property that is only tried |
| `OXTErrorDialogsAreLocked`, `OXTErrorDialogsGetReceiver` (`oxterror.h`) | `the lockErrorDialogs`, and who set it |
| `OXTOpenTry` (`scriptflow.h`) | the `try` that are open, in all messages together |
| `OXTExitToTop` (`scriptflow.h`) | everything ends now |
| `OXTScriptContexts` (`scriptcontexts.h`) | the handlers that wait, and the one that the debugger looks at |
| `OXTScriptCaller` (`scriptcontexts.h`) | whose script has called what runs now |
| `OXTScriptDebugger` (`scriptdebugger.h`) | whether a debugger follows the scripts, and what they tell it. The rest of the engine uses `OXTDebugger` (`debug.h`), which has the breakpoints and the stack that is stepped through |
| `OXTMessagePathGetTarget` (`messagepath.h`), `OXTDefaultStackGet` (`currentstacks.h`) | `the target`, `the defaultStack` |
| `OXTMessagePathGetDynamicCard`, `OXTMessagePathIsDynamic` (`messagepath.h`) | a handler that has gone to another card sends its messages there |

## Old habits that stay

LiveCode 9.6.3 does all this too, and scripts would notice if it changed. Each has a
test.

- `the result` is not emptied when a handler ends without a `return`. It is what the
  last command in it left there.
- `open`, `read`, `write`, `export`, `encrypt`, `decrypt` and `go` empty `the result`
  before they work out their parameters: `write the result to file x` writes nothing.
- While a `try` is open, an error in a message that the engine sends by itself
  (`newButton`, or a click that comes during a `wait`) is told to nobody. An error in
  one that came with `send ... in` is told.
- `exit to top` in a `try` still runs the first statement of the `finally` part, and
  none after it. If that one calls a function, the `exit to top` is over, and the
  script goes on.
- A word that is no variable and no constant is its own text, unless
  `the explicitVariables` is true.
- `param(0)` is the handler's name, and a parameter that was not given is empty.
- `send` does not change who has called. An external, or a handler of an extension, that
  it leads to is told of whoever has called the handler with the `send`.
- An array's key that is wrong, such as `x[ ]`, and a text or a comment without an
  end are errors, but the script compiles. `set the script` tells of it in
  `the result`, the IDE shows it, and the handlers run.

## A script with nothing around it

`engine/test/test_script_language.cpp` compiles and runs scripts in a program that
has no stack, no screen and no event loop, and in which the engine has not started.
Nobody is there who could be asked for a file, a process or the time. `SetUp` in
`engine/test/script_language.h` is the whole list of what the language needs to work
something out. If a change to the language makes that list longer, look for another way:
what pure language needs should get less.

`engine/test/test_damaged_scripts.cpp` gives the compiler scripts that are damaged at
random, in the same way. It has to compile each or to say what is wrong with it, and
may not crash. Every night it gets millions (`tools/ci/fuzz_script.py`).

## What its files may include

`LANGUAGE` in `tools/ci/tests/engine_map.py` names the files of the language: the
script compiler, handlers and their variables, loops and the like, expressions, values,
errors, and the functions for numbers, text, patterns, arrays, lists, dates and colors.
They may include each other, and what every part of the engine may include (`SHARED`,
there too).

They include nothing else of the engine. A pull request in which one of them includes
`stack.h`, for example, does not pass.

Nor do they need another of the engine's files when a program is linked. They are a library,
`kernel-language` (`engine/kernel-language.gyp`; its files are `engine_language_source_files` in
`engine/engine-sources.gypi`), and a test program has all of it, libFoundation and PCRE2, and
nothing else of the engine: `test-kernel-language`. On Linux it does not link when one of the
files needs more. The engines have the same library in them, but for the server, which
compiles these files itself. The other names of the list are the small files that the
language uses, such as `util.cpp`.

    make -C build-linux-x86_64/livecode test-kernel-language BUILDTYPE=Release
    cd build-linux-x86_64/livecode/out/Release && ./test-kernel-language

This takes half a minute where libFoundation has been built, and the tests that run a
script start here (`engine/test/test_language_scripts.cpp`): the fixture, `ScriptLanguage` in
`engine/test/script_language.h`, runs what it is given and says what came of it. The same tests run in
`test-kernel-server` with a whole engine around the language.

The language makes what is its own by itself (`syntaxfactory.cpp`): its statements, such as
`repeat` and `return`, its operators, and the functions that work out a value from others
(`valuefuncs.cpp`), such as `round` and `offset`. All the other words are the engine's.

What the language has to know of the rest of the engine, it asks through a header that has
this question and nothing more. The header is the language's. The answer is in a file
that is not:

| What it asks | Header | Who answers |
| --- | --- | --- |
| what to make of a word that is a command, a function or a property, but for the language's own | `newobj.h` | `newobj.cpp` |
| to run what a call names | `scriptcalls.h` | `scriptcalls.cpp` |
| what the object is like whose script runs, and its behavior's variables | `scriptobject.h` | `language-host.cpp` |
| whether the user stops the script | `scriptflow.h` | `currentscreen.cpp` |
| to do what a statement has left for later | `actions.h` | `language-host.cpp` |
| to stop at a breakpoint, a step or an error | `scriptdebugger.h` | `debug.cpp` |
| what scripts have set for all scripts, such as `the explicitVariables` | `engine-settings.h` | `engine-settings.cpp` |
| what is on the clipboard, for `is among the keys of` | `clipboard-keys.h` | `exec-pasteboard.cpp` |

Who answers is not called by name: the header has an interface, such as
`OXTScriptObjectHost` (`scriptobject.h`), and the engine gives the language its own when it starts
(`OXTEngineConnectLanguage`, `language-host.cpp`). So the files of the language need none
of the engine's others, and a test can answer in the engine's place, as
`engine/test/test_language_host.cpp` does.

If a change to the language needs something new from there, add the question to one of
these, or make a header for it, and say in it what is asked and why. Two things to look
at:

- What is asked after every statement is in the header itself, as in `actions.h`, so that
  it takes next to no time when there is nothing to do.
- What waits on the stack while a handler runs that is called takes a part of it for each
  level, and `the recursionLimit` counts that. So the whole call is on the other side in
  `scriptcalls.cpp`, and the way there is a jump, which takes nothing (`OXTScriptCallHost`,
  `scriptcalls.h`).

A file that only has to remember an object, and to know whether it is still there,
includes `objecthandle.h`, not `object.h`: it does not have to know what a button is.
