# Memory: who owns it, and what happens when there is none

Two questions come with every piece of memory the engine gets. Who gives it back? And what
happens if there is none? This page has the one answer to each that holds everywhere.

## Who owns it

Every piece of memory has one owner, and the owner gives it back by itself when it goes. So an
owner is an object: a local variable, a member of a class, an element of an array. What is
given back by a line of its own is forgotten on the one way out of a function that nobody
thought of, and that is where most of the leaks were that the fault finder found.

### Values

A text, a number, an array, data, a name (`OXTValueRef` and what comes from it, in
`libfoundation/include/foundation.h`) is counted. Who has one has a share in it, and the last
one who lets go of it gives the memory back.

| What a function says | Who has a share afterwards |
|---|---|
| `OXTStringRef p_text` | The caller, as before. Who wants to keep it takes a share: `OXTValueRetain` |
| `OXTStringRef& r_text` | The caller gets one, if the function returns true. If it returns false there is nothing in it, and nothing to give back |
| `OXTStringRef& x_text` | The caller has one before and after, maybe in another value |
| a name that ends in `AndRelease` | The function takes the caller's share, if it returns true |
| a function that returns an `OXTStringRef` | It depends: one with `Copy`, `Create` or `Retain` in its name gives a share, one with `Get` or `Fetch` doesn't |
| `OXTSTR("text")`, `OXTNAME("name")` | Nobody has to let go of it. It is there until the program ends |

The owner is an `OXTAutoStringRef`, `OXTAutoArrayRef`, `OXTNewAutoNameRef` and so on
(`foundation-auto.h`). `&t_text` is where a function puts a share, `*t_text` is the value,
and `t_text . Take()` hands the share to somebody else.

### Blocks of memory

There are two kinds, and each goes back the way it came. (C++ allows a program to crash where
they are mixed, and some of ours did.)

| It comes from | It goes back with | Its owner |
|---|---|---|
| `new (nothrow) T` | `delete` | `OXTAutoPointer<T>` |
| `new (nothrow) T[n]` | `delete[]` | `OXTAutoPointer<T[]>` |
| `OXTMemoryNewArray`, `OXTMemoryResizeArray`, `OXTMemoryAllocate`, `malloc`, `strdup`, `OXTCStringClone` | `OXTMemoryDeleteArray`, `OXTMemoryDeallocate`, `free` | `OXTAutoArray<T>` for elements, which also knows how many there are and can grow. `OXTAutoMallocPointer<T>` for anything else |
| A library, with a function of its own to give it back | That function | `OXTAutoCustomPointer<T, function>` |

### Objects of a stack

A button, a card or a stack belongs to what it is in, and a script can delete it at any time.
Who sends a message, or does anything else that lets a script run, can't count on an object
being there afterwards. What to use for that is in
[the guide to the engine](engine-guide.md): `OXTObjectHandle`, and `OXTObjectKeeper` where the
memory has to stay.

The paragraphs of a field are a list that goes round, and the field owns it. What makes new
ones (the importers in `fieldhtml.cpp` and its like) owns them until it hands them over, and
`OXTFieldFreeParagraphs` gives a list back that nobody gets.

### The parts of the engine

| What | Who owns it | Who else has it, and for how long |
|---|---|---|
| The paragraphs of a field | The card's entry in the field (`OXTCdata`). While the field is open it works on them directly | |
| The blocks and lines of a paragraph, and its settings | The paragraph | A line says where it begins and ends in a block. So the lines go before a block does |
| What a block looks like (font, colour, link, picture) | The block. Each of them is a share in a value, or a number | |
| The pixels of a picture (`OXTImageBitmap`, `OXTBitmapFrame`) | Who made them, until they are handed to an `OXTImageRep`. `OXTImageFreeBitmap`, `OXTImageFreeFrames` | |
| A picture in the form it is saved in (`OXTImageCompressedBitmap`) | The same. `OXTImageFreeCompressedBitmap` | |
| What an image object shows (`OXTImageRep`) | It is counted: the object has a share, and so has each lock. `Retain`, `Release` | `LockBitmap` and `LockImageFrame` lend the pixels until the unlock. If one returns false nothing is lent, and there is nothing to unlock |
| Anything of libgraphics (`OXTGImageRef`, `OXTGPathRef`, `OXTGPaintRef`, `OXTGContextRef`) | It is counted, and the rules for values hold: `r_image` gives a share, `AndRelease` takes one | `OXTGContextSetFillPaint` and its like take a share of their own |
| An open file (`IO_handle`) | Who opened it, until `OXTS_close`, which also sets the variable to null. A file that a script has open belongs to the list of open files | |
| A socket, with what is still to be read and written | The list of sockets (`OXTsockets`), from the moment `Add` returns true. `Remove` deletes it | Nobody keeps the pointer while a script can run. The number of the socket finds it again, if it is still there |
| A process | The list of processes (`processtable.h`) | |
| The texts and lists of a stack (title, file name, `stackFiles`, the colours of its links) and of a button (label, menu, tabs) | The object, in members that let go of them by themselves | |
| The picture of a stack's window while a visual effect runs, and the region that is to be drawn next | The stack | The effect has a share of the picture until it is over |
| An object that is being read from a stack file | `OXTStackFileLoadObject` (`stackfile-objects.h`), until it is read. Then the stack or the group that it is added to | |
| The settings of a printer, and the title and pages of a job | The printer (`OXTPrinter`). Each is replaced in one go, so without memory for a new one the old one stays | Who asks for one gets a look at it, until it is set again |
| What is on a page that is being printed (`OXTMark`, its texts, points and fills) | The memory of its `OXTMetaContext`, which goes back in one piece. A mark is made once all of its parts are there | The printer's device, until `render` returns |
| The samples of an audioClip, the frames of a videoClip | The clip | What plays them has them until `stop` |
| The callbacks of a player | The player. All of them are there, or none | |
| A text that an external gets from the engine, or gives to it | The external, which gives it back with `free` (or the function that it was given). The engine takes the result of a call, and frees it in the same way | |
| A value that a database gives | The cursor, until it goes to another row. `revdb/src/dbdriver.h` says it for each call, and `large_buffer.h` is the owner of what can be large | |
| A browser's list or dictionary (`OXTBrowserListRef`) | Who made it: `OXTBrowserAutoList` (`libbrowser_internal.h`). They are counted: one that is put into another has a share of it there. A text is copied | `OXTBrowserListGetList` and its like lend what is in it |

## When there is no memory left

Nearly every call that makes something can fail, and for most of them want of memory is the
only reason. Each used to have its own answer, or none: about 1,500 places noted that they did
not look (`/* UNCHECKED */`), and would have crashed, or gone on with a text that had a hole
in it.

There are two cases, and they have little in common.

**A large block.** A script puts a text together that is larger than what is left, or makes a
picture of 30,000 by 30,000 pixels. This happens every day, and there is plenty left for
everything else. The call fails, the statement fails, and the script gets an error that it can
catch: number 1, "Running low on memory". Nothing that it had is changed or lost.

**A small block.** If 200 bytes can't be had, the next 200 can't either, and not even the
script can be told. So the engine keeps some memory back for that, 4 MB (1 MB in a web page).
It is the reserve (`libfoundation/src/foundation-memory.cpp`). When there is none for a block
of up to 64 KB (`kOXTMemorySmallBlock`), the reserve is given up and the block comes from there.
The statement comes to its end, the script gets the error 1, and it can let go of something.
As soon as there is enough again, the reserve is filled again. Only when the reserve is used
up too does the program end, and it says why.

What C++ makes with `new` gets the reserve in the same way. `new (nothrow)` gives `nullptr`
only for a large block. So `new (nothrow) T[n]` needs a look at the result wherever the size
comes from a script, a file or the network. (Nothing says so where one is missing: these have
no note.)

`malloc` and `realloc` don't know of the reserve, and don't say why they failed. So the engine
asks with `OXTMemoryAllocate`, `OXTMemoryReallocate` and their like, and a library that takes
functions for its memory, as zlib does, gets those.

### What to write

1. **In a function that can say so, say so.** That is the normal case: look at the result, and
   return false. The functions that carry out a statement or give a value call
   `ctxt . Throw()`, with no text of their own. The script gets the error 1.

   ```
   if (!OXTStringFormat(&t_text, "%@,%@", *t_first, *t_second))
   {
       ctxt . Throw();
       return;
   }
   ```

2. **For a text that is written piece by piece, `OXTTextWriter`** (`textwriter.h`), where the
   pieces don't have to be looked at. It notes the first that fails, writes nothing after it,
   and `Finish` returns false. A text with a hole in it never gets out.

3. **For something small, in a place that has no way to fail, `OXTMust(...)`**
   (`foundation.h`). It can't fail as long as there is a reserve. If that is gone the program
   ends, with a message and not with a crash somewhere else. It is for what has a size that no
   script decides about: an empty list, a number, a name from the engine. It isn't for what
   can fail for another reason.

4. **For a step that can be left out, `OXTOrTellScript(...)`** (`nomemory.h`): a paragraph
   loses its tab stops, a picture isn't drawn. Everything after it has to work without it.
   The script gets the error 1 when its statement is over.

   ```
   OXTOrTellScript(OXTListAppend(*t_list, *t_name));
   ```

   Where the step can also fail for another reason, which the script isn't told of here,
   `OXTOrTellIfNoMemory(...)` tells it of want of memory and of nothing else.

5. **For the last step of a function that xTalk Builder code calls, `OXTOrThrow(...)`**
   (`foundation.h`). Such a function has no result that says how it went. The caller looks for
   an error right after the call, and this leaves one.

6. **When something can fail for another reason, that is a case of its own.** A value from an
   extension may have no text, a file may be gone, a name may be wrong. A stack can bring that
   about, and somebody will. It gets its own answer, and a test.

Where the system calls the engine, and where the engine calls the system, these come down to:

- **A function that the system calls** (an input method, a window, Java) has nobody to tell.
  What is small uses `OXTMust`. If what is large can't be had, no message is sent, or its
  text is empty.
- **A job that can't begin**, such as printing, gives back its own error, as for a printer
  that is gone. Drawing that has begun leaves out the piece and goes on (4).
- **A setting** makes the new value first, and lets go of the old one after that.
- **What Java gives** may be nothing at all. That counts as an empty text.
- **What the system gave, the system's function releases**, in an owner that knows it
  (`OXTAutoCustomPointer<T, function>`).

`/* UNCHECKED */` is for none of these. There were 1,857 in the engine when this was sorted, and
CI fails if a pull request has more of them than the main branch.

| What the call fails for | Calls | What they get |
|---|---|---|
| Want of memory, for something a script decides the size of | About 1,000 | 1 or 2, sometimes 4 |
| Want of memory, for something small | About 500 | 3 |
| Another reason too | About 320 | 6 |
| Nothing: it can't fail | 27 | The note goes |

### How the script gets to know

After each statement, `OXTNoMemoryAfterStatement` (`nomemory.h`) looks at one flag, which
libfoundation sets when a block could not be had. If it is set, the script gets the error 1

- if the statement failed and did not say why (where the steps after the one that
  failed have something to say, `OXTError::add` puts this line before theirs),
- if something was left out of it (`OXTOrTellScript`), or
- if the reserve is used up and can't be filled again. This is said once, until there is
  memory again.

What the engine left out while no script was running (it drew a window, say) is forgotten when
the next one begins.

Statements that say in `the result` how it went (`read`, `write`, `open`, `put ... into url`, the
ones for sockets) say want of memory there too, in the place of the system's own words for it.

### What is not the engine itself

* **Another thread** (a browser's page, a player) can't call `OXTNoMemoryTellScript`, as
  libfoundation's errors are the engine's thread's alone. It calls
  `OXTNoMemoryTellScriptFromThread`, and the statement that runs at that time gets the error.
* **Printing** is over when a job can't begin: `the result` is then "printing failed", as for
  every other reason. Something on a page that there is no memory for is left out, and the
  script is told.
* **An external** gets "failed" from the engine, as it does for a variable that isn't there.
  Few externals look, so the script is told too. An external's own memory is its own affair.
  `ExternalOwned<T>` (`libexternal/include/revolution/owned.h`) is the owner for what it makes
  with `malloc` and what libexternal gives it.
* **A database's driver** has one text for it, `DBNoMemory`, which is its connection's error.
  `revdb.cpp` makes an error of it that the script can catch. (What a database itself says,
  such as SQLite's "out of memory", stays what it was: a result that begins with "revdberr".)
* **The browser** leaves out what a page wanted to tell a script, and calls
  `OXTBrowserTellNoMemory`. CEF and `std::string` ask for memory in their own way. Where they
  get none the program ends, as they are built without exceptions.

### What draws

libgraphics knows nothing of scripts. What can't be made there leaves the error of libfoundation
behind, and the context is no longer valid: everything after that draws nothing. Who asked for the
picture looks at the error and gives no picture, rather than half of one. A window is drawn again
the next time.

Skia, which does the drawing, ends the program when it has no memory for a path, or for the smaller
copies of a picture that it scales down. So libgraphics asks for that memory first and gives it back
(`OXTGHasMemoryFor`). `OXTGMadeWithMemory` is for the steps of Skia's that fail without a word, and
`OXTGMaskAllocImage` for the pixels of a mask.

### What still ends the program

- Another program, or another thread, takes the memory between that question and Skia's own
  request for it.
- Pango and GLib on Linux end the program when a very long line of text can't be laid out.
- The reserve is used up, and something small can't be had.

### How to test it

`libfoundation/test/test_memory.cpp` and `engine/test/test_nomemory.cpp` run a process with a
limit on its memory (`setrlimit`), use up what there is, and look at what comes next. They show
how to do the same for other code.

`libfoundation/test/test_without_memory.cpp` has a list of functions that make a value. It calls
each of them once for every block that it asks for, without that block: first the large ones,
then the small ones. It has to work all the same or to say that there was no memory, with
nothing lost or changed. A new function goes into that list.

In `tests/lcs`, the files whose names end in `-without-memory` and `old-external` start an engine
with little memory (`ulimit -v`). Its stack takes what there is, tries one statement, and says
whether the script was told, whether everything is as it was, and whether the same statement works
once there is memory again. What they ask for is 8 MB large. 4 MB could still come from the
reserve, once that is given up.
