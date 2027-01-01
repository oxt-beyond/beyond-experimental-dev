# Guide to the untangled engine

This is for everyone who opens the engine's source for the first time, and for those
who knew it when it was one big tangle. It says how the engine is put together now,
where to look for what, and how to change a part without having to know all the
others. You need some C++ and no knowledge of the engine. It takes about half an
hour to read. If you have only five minutes, read the next two sections.

A name in `this font` is a function, class or variable of the engine. The file that
has it stands behind it, and is in `engine/src`. `tools/ci/tests/test_engine_guide.py`
looks each of them up there, so this page cannot go on naming what has moved. The
names begin with `OXT`. In OXT-Beyond's source, and in what was written about the engine
before, they begin with `MC` and are otherwise the same ([The engine's names](engine-names.md)).

Three other pages go further:

* [How a line of script becomes a result](script-pipeline.md): the script language.
* [The map of the engine](https://sethmorrowsoftware.github.io/beyond-experimental/map/#engine):
  pick any source file and see what it needs, what needs it, and by which functions.
* [The engine plan](engine-modernization-plan.md): what was done, in which order and why.
  Section 7 tells how each part came free. It is a record, not something to start with.

## What "untangled" means

Nearly every source file of the engine used to need nearly every other one, if not
at once, then by way of others. An object asked the dispatcher, the dispatcher asked
the stacks, the stacks asked the fields, and the fields asked an object. In such a
knot no part can be built, tested or understood alone, and a change to one can break
any other.

That knot is gone. The files stand in layers, and a file uses only its own layer and
those below. For you that means:

* **To understand a part, you read down, never up.** What a field does depends on what
  all controls share, on fonts and on the clock. It does not depend on cards, stacks or
  windows.
* **A part can be tested without the rest.** `engine/test/test_field_host.cpp` makes
  fields, types into them and takes the keyboard away from them, with no window, no
  screen and no script.
* **It stays that way.** The builds for Linux, Windows, macOS, Android and the web check it. If a
  change makes a lower part need a higher one again, the check names the file and the
  function (see [When the check says NEW](#when-the-check-says-new)).

What did not change is what scripts see. It is the same engine, with the same classes
and the same stack files, and old stacks must go on doing what they did. There is no
new framework to learn. For the most part, functions moved to the file where they belong.

## The layers

Read the table from the bottom, where layer 1 is. A layer may use what stands below it, and
nothing that stands above it.

| | Layer | What is in it | Start reading at |
| --- | --- | --- | --- |
| 13 | The rest of the commands, and the start | commands and functions, printing, externals, `main` | `cmds.cpp`, `funcs.cpp`, `globals.cpp`, `dskmain.cpp` |
| 12 | Chunks | find what a script names (`word 2 of field "x"`), and the commands that work on what they find | `chunk.cpp`, `exec-interface.cpp` |
| 11 | Stack files | reads and writes them, makes the main stack of a standalone, and hands out what waits in the event queue | `stackfile.cpp`, `eventdispatch.cpp` |
| 10 | The dispatcher | passes on to the stacks what the system tells of their windows | `dispatch.cpp` |
| 9 | Widgets | controls written in xTalk Builder | `widget.cpp`, `widget-events.cpp` |
| 8 | Stacks | the stack, its window, how it is redrawn, visual effects, tooltips | `stack.cpp`, `stack2.cpp`, `stackview.cpp` |
| 7 | Groups, buttons, cards | and menus, which are buttons with a stack | `card.cpp`, `group.cpp`, `button.cpp` |
| 6 | Images, graphics, players, clips | and the paint tools | `image.cpp`, `graphic.cpp` |
| 5 | Fields | paragraphs, lines and blocks of text, HTML and RTF, the clipboard | `field.cpp`, `paragraf.cpp` |
| 4 | What all controls share | `OXTControl` (`oxtcontrol.h`): place, layer, dragging, resizing; scrollbars | `control.cpp`, `scrolbar.cpp` |
| 3 | What all objects derive from | `OXTObject` (`object.h`): name, id, script, colors, properties, owner | `object.cpp`, `exec-interface-object.cpp` |
| 2 | Services | files, programs, sockets, sound, the clock, the screen, the event queue, fonts, drawing, the pixels of pictures, messages on their way | `uidc.h`, `system.h`, `graphicscontext.cpp`, `objectmessages.cpp` |
| 1 | The script language | text into statements and expressions, variables, numbers, dates, errors, and what these stand on; most of it is a library, `kernel-language` | `handler.cpp`, `scriptpt.cpp`, `variable.cpp` |

So a scrollbar may use a font, and does not know what a field is. A card knows its
buttons, and does not know the window that it is shown in. A stack knows its cards,
and does not know what reads it from a file.

**Two marks to go by.** Layers 1 to 9 need neither the dispatcher (`dispatch.cpp`)
nor the chunks (`chunk.cpp`), not even by way of others. The tools call that *on the
ground*, and everything else *above* it. The ground is what the checks defend most
strictly.

**A file stands where the highest thing that it needs puts it.** `styledtext.cpp`, for
one, is with the fields because it needs them, and the clipboard is there for the same
reason.

**The numbers,** for the Linux engine that standalones use (built for GTK 2): 462 source files,
414 of them on the ground (January 2027). When this was first counted, 64 were free. In December
2026, with 453 files, the layers from 1 to 13 had 60, 236, 11, 8, 25, 21, 15, 24, 7, 2, 9, 3 and
32 of them. The
[map](https://sethmorrowsoftware.github.io/beyond-experimental/map/#engine) and
`engine_links.py report` have the numbers of today.

### Files that still need each other

Within a layer there are groups of files that need each other, and you have to take
such a group as one thing. The largest are:

| Files | Group |
| --- | --- |
| 34 | the script language: an expression can hold a function, which runs a handler, which has expressions |
| 24 | fields and their text |
| 15 | what the engine has for X11 |
| 13 | stacks |
| 11 | buttons, groups and cards |
| 9 | images |
| 7 | widgets |

The other nineteen have six files or fewer. Most of these groups come from what the
things are: a card holds groups, a group holds buttons, and each of them asks the one
that it is in. They may get smaller, but none is in the way of the layers.

That is Linux, and the other systems are nearly the same: the script language has the
largest group there too, with 34 files on Windows and in the web engine, and 35 on the Mac
and on Android. Two groups are larger than Linux's: on Windows the sockets, programs and waiting
need each other (13 files), and on Android the native controls do (7), such as
`mblandroidbrowser.cpp` and `mblcontrol.cpp`.

### What the picture does not show

The layers are measured: `tools/ci/engine_links.py` reads the object files of a build
and lists which file uses which function or variable of which other. That is exact, but
it has limits you should know:

* **A virtual call is not a link.** `OXTObject::message` (`objectmessages.cpp`) is a
  service in layer 2, and yet a message runs through cards and stacks, because it calls
  virtual functions that each of them has in a version of its own. The same goes for a
  pointer to a function, and for the hosts
  ([How a lower layer asks a higher one](#how-a-lower-layer-asks-a-higher-one)). So the
  layers say what the *code* needs, and not every way that a running engine takes. For
  that, follow the sections below, or a debugger.
* **An `#include` is not a link either.** Many files still include more headers than
  they use. What headers may do is another check, `tools/ci/tests/engine_map.py`: the
  script language includes nothing of the rest, a file that all systems share includes
  no header of one of them, and no header includes itself by way of others. (Some old
  cases are on its list, which only gets shorter.)
* **Each system has its own files.** The layers are those of Linux. The Windows, Mac,
  Android and web builds are checked too: what stands on the ground there stays on it, and
  their groups do not grow. On the ground are 413 of 460 files on Windows, 426 of 469 on
  the Mac and on Android, and 386 of 428 in the web engine.

## Where to look

| You want to change | Look at |
| --- | --- |
| a command | its class in `cmds.h`, what it reads and runs in `cmds.cpp` and the files next to it, and what it does in `exec-interface.cpp`, `exec-files.cpp`, `exec-network.cpp`, ... |
| a function | its class in `funcs.h`, or in `valuefuncs.h` when it only works something out from its parameters, such as `round`; and what it does in `exec-strings.cpp`, `exec-math.cpp`, `exec-datetime.cpp`, ... |
| a word of the language | `lextable.cpp` has all words; `syntaxfactory.cpp` makes the class for one that is the language's own, such as `repeat`, `if`, an operator or `round`, and `newobj.cpp` for all others |
| a property of a control, card or stack | the table `kProperties` in `exec-interface-field.cpp` for a field, `exec-interface-stack.cpp` for a stack, and so on; what all have is in `exec-interface-object.cpp` |
| a property of the engine, such as `the itemDelimiter` | `property.cpp`, and the function that the entry there names |
| how a control reacts to the mouse and the keys | `mdown`, `mup`, `mfocus` and `kdown` of its class: `button.cpp`, `field.cpp`, `group.cpp`, ... |
| how a control looks | its `draw`: `buttondraw.cpp`, `graphic.cpp`, `scrollbardraw.cpp`; for the look of the system, `oxttheme.h` and the files with `theme` in their names |
| how text is laid out and drawn in a field | `fieldtext-layout.cpp`, `fieldtext-painting.cpp`, `paragraf.cpp`, `line.cpp`, `block.cpp` |
| HTML, RTF, Markdown, styled text | `fieldhtml.cpp`, `fieldrtf.cpp`, `fieldmarkdown.cpp`, `fieldstyledtext.cpp` |
| what is in a stack file | `stackfile.cpp`, `stackfileformat.h`, and one file for each kind of object: `stackfile-button.cpp`, `stackfile-field.cpp`, ... |
| the message path | `objectmessages.cpp`, `messagepath.cpp`, and `handle` of each class |
| `send ... in`, timers | `pendingmessages.cpp` |
| programs that scripts start | `processtable.cpp`, and `dsklnxprocess.cpp` or that of another system |
| sockets | `socket_open.cpp`, `socket_io.cpp`, `socket_events.cpp` (and `-posix`, `-win32`), `opensslsocket.cpp` |
| files and folders | `exec-files.cpp`, and `dsklnxfiles.cpp` or that of another system |
| image formats | `iimport.cpp`, `ipng.cpp`, `ijpg.cpp`, `igif.cpp`, `ibmp.cpp` |
| extensions in xTalk Builder | `exec-extension.cpp`, `module-engine.cpp`, `module-canvas.cpp`, `widget.cpp` |
| externals | `external.cpp`, `externalv0.cpp`, `externalv1.cpp`, and `externalfile.cpp`, which finds one (and what each system gives them: `mac-externalv1.cpp`, `externalv1-nomac.cpp`, `externalv1-android.cpp`) |
| what **File > Save as Standalone Application** writes | `deploy.cpp`, `deploy_linux.cpp`, `deploy_windows.cpp`, `deploy_macosx.cpp` |

### How the files are named

A few habits of the names help more than any list:

* `exec-*.cpp` does the work of commands, functions and properties. What the *parser*
  makes of them is in `cmds*.cpp`, `funcs*.cpp` and `property.cpp`.
* `stackfile-*.cpp` is how one kind of object is saved and loaded.
* A name that ends in `-host.h` is what a layer asks of those above it, and the one that ends
  in `-host.cpp` answers.
* `lnx*` and `dsklnx*` are Linux, `w32*` and `dskw32*` Windows, `mac-*`, `osx*` and
  `dskmac*` macOS, `mblandroid*` Android, `em-*` the web, `srv*` the server, and `mbl*`
  what is for mobile systems. `dskunx*` and `sysunx*` are shared by those that are a Unix.
  `desktop-*` is macOS alone, in spite of its name. Nearly every file without such a
  beginning is compiled for all systems.
* On Android, `mblandroidthreads.cpp` has the two threads and every call of Java,
  `mblandroidevents.cpp` the calls that Java makes, `mblandroidstart.cpp` the start and the
  end of the app, and `mblandroiddc.cpp` the screen.
* `mode_*.cpp` is what one product does another way: the IDE, a standalone, the
  installer, the server.
* `engine/engine-sources.gypi` lists every file, in groups that say what it belongs to.

### One class, many files

A class with many functions is spread over several files by what the functions do.
Search for `OXTStack::` and not for a file that is named after your function:

* `OXTObject` (`object.h`): `object.cpp`, `objectmessages.cpp` (sending), `objectscript.cpp`
  (its script), `objectprops.cpp` and `objectpropsets.cpp` (custom properties), `objectfont.cpp`,
  `objecttheme.cpp`, `objectflags.cpp`, `exec-interface-object.cpp` (what scripts get and set),
  `stackfile-object.cpp` (saving).
* `OXTStack` (`stack.h`): `stack.cpp`, `stack2.cpp` and `stack3.cpp`, which are named for no
  reason that is left, `stackcards.cpp`, `stackcontents.cpp`, `stackview.cpp` (scaling, full
  screen), `stackredraw.cpp`, `stacke.cpp` (visual effects) and `stackmenus.cpp`.
* `OXTStackWindow` (`stack-window.h`), the window of a stack: each stack has one and asks it to
  open, close, move, take a shape or an opacity. Each system has a class made from it, in
  `w32stack.cpp`, `desktop-stack.cpp` (macOS), `lnxstack.cpp`, `em-stack.cpp` (the web page)
  and `mblstack.cpp`, and a function of its own that makes it (`Create`). The class itself is
  what a server has: it answers everything and does nothing (`stack-window.cpp`). A test can
  give a stack a window that only notes what it is asked for (`engine/test/test_stack_window.cpp`).
* `OXTField` (`field.h`): `field.cpp`, `fieldf.cpp` (keys, scrolling, the selection), `fields.cpp` (finds,
  gets and sets a part of the text), `fieldh.cpp` (text in other formats, in and out), and those above
  for each format and for the layout.

The files of one class can stand in different layers. `stackredraw.cpp` only notes what
has to be drawn, so it needs nothing of a window and is a service. That is no mistake: it
is why a field can ask its stack to draw it again.

## The classes of the objects

```text
OXTObject
  OXTControl
    OXTButton  OXTField  OXTGraphic  OXTImage  OXTGroup  OXTScrollbar  OXTPlayer  OXTWidget
    OXTEPS  OXTColors  OXTMagnify
  OXTCard
  OXTStack
  OXTAudioClip  OXTVideoClip
  OXTStyledText      text with its styles, outside a field
  OXTDispatch        the owner of all main stacks
```

* `OXTButton` (`button.h`), `OXTField` (`field.h`), `OXTGraphic` (`graphic.h`), `OXTImage` (`image.h`),
  `OXTGroup` (`group.h`), `OXTScrollbar` (`scrolbar.h`), `OXTWidget` (`widget.h`), `OXTEPS` (`eps.h`),
  `OXTColors` (`cpalette.h`) and `OXTMagnify` (`magnify.h`) are what their names say. There are two
  `OXTPlayer`: one that uses the system's player (`OXTPlayer`, `player-platform.h`; macOS and
  Windows), and one for the others (`OXTPlayer`, `player-legacy.h`). What the second plays with is
  in `lnx-player.cpp`, in `em-player.cpp`, or in `player-none.cpp`: nothing, on Android (whose movies
  play in a native control) and on the server.
* `OXTCard` (`card.h`) does not own its controls. The stack does, and a card has a list of
  pointers to them (`OXTObjptr`, `objptr.h`), because a group can be on many cards.
* `OXTAudioClip` (`aclip.h`), `OXTVideoClip` (`vclip.h`), `OXTStyledText` (`styledtext.h`) and
  `OXTDispatch` (`dispatch.h`) have no place on a card. The one dispatcher there is, is
  `OXTdispatcher` (`dispatch.h`).

What each kind has to do in its own way is a virtual function of `OXTObject` or `OXTControl`.
When you are about to write `if (gettype() == CT_FIELD)` in a file that all kinds share,
add or use such a function instead. That is how the shared files stay free of the kinds.

## Follow a click

A user clicks a button on Linux. In the order of what happens:

1. **The system tells the engine.** GTK gives an event to
   `OXTScreenDC::HandleButtonPress` (`lnx-events.cpp`). That calls `wmfocus` and `wmdown` of the
   dispatcher.
2. **The dispatcher finds the stack.** `OXTDispatch::wmdown` (`dispatch.cpp`) looks up whose
   window it is, `OXTDispatch::findstackd` (`dispatchstacks.cpp`). If a menu is open, the menu
   gets the click first, `OXTDispatch::wmdown_stack` (`dispatch.cpp`).
3. **The click goes down to the control:** `OXTStack::mdown` (`stack.cpp`), `OXTCard::mdown`
   (`card.cpp`), and then `OXTButton::mdown` (`button.cpp`), as the pointer is over a button. The
   card knows that already: `mfocus`, which takes the same way each time that the pointer
   moves, has found the control under it. The button now shows itself pressed.
4. **The button sends `mouseDown`,** and `mouseUp` when the user lets go: `OXTObject::message`
   (`objectmessages.cpp`). From here on it is the script language, and
   [the page about that](script-pipeline.md) goes on.
5. **The handler runs a command,** say `set the label of me to "Done"`. The table of
   properties in `exec-interface-button.cpp` has an entry for the label, and that says which
   function sets it. The function changes the button and notes that it has to be drawn again.
6. **The screen follows.** The next section says how.

On the other systems the click comes in another way. From the stack on it is the same:

| System | How a click comes in |
| --- | --- |
| Windows | `w32-mouse.cpp`, which calls the dispatcher as Linux does |
| macOS | `mac-mouse.mm` tells `platform.cpp`, which tells an `OXTPlatformHost` (`platform-host.h`). The engine's own, in `platform-host.cpp`, hands the click to `desktop.cpp`, and that calls the stack or the open menu |
| Web, Android | `em-dc.cpp` and `mbldc.cpp` put it into the engine's own queue, from which `OXTEventQueueDispatch` (`eventdispatch.cpp`) gives it to the stack at the next turn of the main loop |

One thing may surprise you in step 1. `lnx-events.cpp` calls the dispatcher, and stands
below it all the same. It can, because `wmdown` and its like are virtual functions, and they
are so on purpose: a screen has to know the class `OXTDispatch`, and needs none of its code.

## From a change to the screen

Nothing is drawn at the moment when it changes. It is noted, and drawn a little later:

1. A control says that its place has to be drawn again, `OXTControl::layer_redrawrect`
   (`oxtcontrol.h`), and the stack adds that to what is not up to date:
   `OXTStack::dirtyrect` (`stackredraw.cpp`).
2. After the statement, `OXTActionsRunAfterStatement` (`actions.h`) does what the statement has
   made necessary. Drawing is one such thing. While `lock screen` holds, it waits
   (`screenlock.cpp`), and on macOS it can also be put off for a moment. A wait and the end of a
   handler catch up with it.
3. `OXTRedrawDoUpdateScreen` (`redraw.cpp`) goes through the open stacks,
   `OXTStack::applyupdates` (`stack2.cpp`), and each asks the system to update that part of its
   window: `OXTStack::view_apply_updates` (`stackview.cpp`).
4. The window has pixels to draw on, an `OXTStackSurface` (`stack.h`), and
   `OXTStack::render` (`stack2.cpp`) draws on them: `OXTCard::draw` (`card.cpp`), then `draw` of
   each control from the bottom to the top.

They all draw on an `OXTContext` (`context.h`), which old code calls `OXTDC` (`sysdefs.h`). On the
screen that is an `OXTGraphicsContext` (`graphicscontext.h`). It uses the library in `libgraphics`,
and that uses Skia. For a printer it can be an `OXTMetaContext` (`metacontext.h`), which keeps a
list of what is drawn. When a script has set `the compositorType`, what the layers of a card look
like is kept as tiles in between (`tilecache.cpp`).

## Start, main loop and end

1. Each system has a beginning of its own. It is `platform_main` in `dsklnxmain.cpp` and
   `mac-main.mm`, in `em-main.cpp` for the web and in `srvmain.cpp` for the server. On Windows it is
   `WinMain` in `dskw32main.cpp`, and on Android Java calls `mblandroidstart.cpp`.
2. `X_init` (`dskmain.cpp`) brings the engine up. The first thing is `X_clear_globals` (`globals.cpp`):
   it connects the layers to each other and sets every state to what it is at the start. Then
   come files, names, fonts and the arguments, and `X_open` (`globals.cpp`) makes the
   dispatcher, the screen and the rest. (The web, Android and the server have an `X_init` of
   their own: `em-dc-mainloop.cpp`, `mblmain.cpp`, `srvmain.cpp`.)
3. The first stack opens, and `X_main_loop_iteration` (`dskmain.cpp`) runs again and again until
   the engine quits. All it does is wait, and clean up afterwards.
4. `X_close` (`globals.cpp`) takes it all down again.

**Waiting is where everything happens.** The screen's wait, which on Linux is
`OXTScreenDC::wait` (`lnxdce.cpp`), sends the messages that are due, takes the events of the
system and draws. A script that says `wait` or `answer` gets there too, *inside* its own
statement. So other handlers run while a handler waits, and they can delete the very object
whose script is waiting. That is behind most of the rules in
[Objects that go away](#objects-that-go-away).

**Scripts and objects belong to one thread.** Another thread, such as the one that looks up
the address of a server, never touches an object. It leaves a note for the main thread with
`OXTNotifyPush` (`notify.h`), and that wakes it (`OXTWakeUp`, `wakeup.h`).

## Reading and writing a stack

`OXTDispatch::loadfile` (`stackfile.cpp`) finds and opens the file, and
`OXTDispatch::doreadfile` (`stackfile.cpp`) finds out what it is: a stack file, a script only
stack, or a HyperCard stack (`hc.cpp`). The stack then reads itself, `OXTStack::load`
(`stackfile-stack.cpp`), with its cards and controls, and each kind of them has its own `load`.

`OXTDispatch::savestack` (`stackfile.cpp`) goes the other way, and each kind has its own `save`. The
old file is moved aside before the new one is written, and comes back if that fails.

Here it is decided whether an older engine can still read a file, so be careful.
`stackfileformat.h` lists the versions of the format, and each `save` is told which one to write.
What came later goes into the extended part of an object (`extendedsave`), which older engines
skip. `tools/ci/stack_compat.py` compares what two engines make of the same stacks.

## How a lower layer asks a higher one

Sometimes a low part does need something from above. For `go to stack "x"`, a stack has to
open a stack file, and what reads stack files is three layers up. The stack does not call
it. It asks its *host*, a small class that says in a few functions what stacks need from
the rest of the engine:

```cpp
// stack-host.h: the question, in the words of stacks
class OXTStackHost
{
public:
	// The main stack of a stack file [...]
	virtual bool LoadStack(OXTStringRef p_filename, OXTStack*& r_stack) = 0;
	...
};
```

```cpp
// stack3.cpp: a stack asks
if (OXTStackGetHost() -> LoadStack(*t_fname, tstk))
```

```cpp
// stack-host.cpp: the engine answers. This file stands at the top, and may use everything
class EngineStackHost : public OXTStackHost
{
	bool LoadStack(OXTStringRef p_filename, OXTStack*& r_stack) override
	{
		return OXTdispatcher -> loadfile(p_filename, r_stack) == IO_NORMAL;
	}
	...
};

void OXTEngineConnectStacks(void)
{
	static EngineStackHost s_stacks;
	OXTStackSetHost(&s_stacks);
}
```

`X_clear_globals` (`globals.cpp`) connects them when the engine starts. A test
connects its own, and that is how it runs a stack without files (`engine/test/test_stack_host.cpp`).
So when you read `...GetHost()->` somewhere, the answer is in the `-host.cpp` file of that layer.

These are the hosts:

| Who asks | Host | What it asks for | Connected by |
| --- | --- | --- | --- |
| The script language | `OXTScriptObjectHost` (`scriptobject.h`), `OXTActionsHost` (`actions.h`) and a few more | what it has to know of the object whose script runs, calls of other handlers, what is due after a statement, the debugger | `OXTEngineConnectLanguage` (`language-host.h`) |
| Programs and sockets | `OXTCommandHost`, `OXTScriptHost` (`command-host.h`) | to wait, to set `the result`, to send a message | `OXTEngineGetHost` (`engine-host.h`) |
| The screen | `OXTScreenHost` (`screen-host.h`) | to send what is in the event queue, a printer that does nothing | `OXTEngineConnectScreen` (`screen-host.h`) |
| The windows of macOS (and Windows, when the system turns dark or light) | `OXTPlatformHost` (`platform-host.h`) | takes what the system says: of windows, keys, the mouse, menus, input methods | `OXTEngineConnectPlatform` (`platform-host.h`) |
| Objects | `OXTObjectHost` (`object-host.h`) | the object, stack or image that a text names, a new object of a kind, a layer for a view of the system | `OXTEngineConnectObjects` (`object-host.h`) |
| Controls | `OXTControlHost` (`control-host.h`) | another layer, the pointer, the keyboard, a scrollbar, the tooltip | `OXTEngineConnectControls` (`control-host.h`) |
| Fields | `OXTFieldHost` (`field-host.h`) | to paste, an image in the text, the cursor, the input method | `OXTEngineConnectFields` (`field-host.h`) |
| Images | `OXTImageHost` (`image-host.h`) | the window that shows the pixels larger | `OXTEngineConnectImages` (`image-host.h`) |
| Players of macOS and Windows | `OXTPlayerPopups` (`player-popups.h`) | the windows for volume and speed | `OXTEngineConnectPlayerPopups` (`player-popups.h`) |
| Groups, buttons, cards | `OXTCardHost` (`card-host.h`) | to go to a card, to open a stack as a menu, to end the editing of a group | `OXTEngineConnectCards` (`card-host.h`) |
| Stacks | `OXTStackHost` (`stack-host.h`) | a stack from a file, the object that an expression names, to forget events | `OXTEngineConnectStacks` (`stack-host.h`) |

Two more work the same way. An open menu is an `OXTAttachedMenu` (`attachedmenu.h`), which gets the
mouse and the keys. A player of the system tells what happens to an `OXTPlatformPlayerHost`
(`platform.h`).

**Before you add a question to a host,** see if you need one at all. Of the many links that
were in the way, only a few became a question. Go through this in order:

1. Does the function that you want stand in the wrong file? If it uses nothing from up
   there itself, move it down. That was the answer most of the time.
2. Can the caller, who is above, give you the value as a parameter?
3. Is it something that each kind of object does its own way? Then it is a virtual function.
4. Only then ask the host, in the words of the one who asks. A card says `CloseToolTip`, and does
   not ask for the stack that is the tooltip. The answer should be a line or two. What is more
   complicated belongs in a function that the answer calls.

## Who owns which state

There used to be one header, `globals.h`, with 306 variables for everything, and any file
could change any of them. It declares none any more, and a check fails if one comes back.
Now each state is a `static` variable of the file that owns it, and that file has functions
to ask for it and to change it. A few examples:

| State | Owner |
| --- | --- |
| which stacks are open | `OXTOpenStacksGet` (`stacklst.h`) |
| `the defaultStack`, `the topStack` | `OXTDefaultStackGet`, `OXTTopStackGet` (`currentstacks.h`) |
| where the pointer is, which buttons and keys are down | `OXTInputGetMouseStack` (`inputstate.h`), and more there |
| `lock messages` | `OXTMessagesAreLocked` (`lockmessages.h`) |
| `lock screen` | `OXTRedrawIsScreenLocked` (`redraw.h`) |
| `the result` | `OXTScriptResultGet` (`scriptresult.h`) |
| the handlers that wait for one that they have called | `OXTScriptContexts` (`scriptcontexts.h`) |
| the objects that the pointer tool has selected | `OXTSelectedObjectsGetList` (`selectedobjects.h`) |

The dispatcher (`OXTdispatcher`, `dispatch.h`) and the screen (`OXTscreen`, `uidc.h`) are still
variables that every file can read, because nearly everything needs them. Only their owners
can change them.

If you add a state, give it to the file it belongs to. Give that file a function too that sets
the state to what it is at the start, `OXT...Initialize`, and call it in `X_clear_globals`
(`globals.cpp`). One process can start the engine more than once, on Android and in the tests,
so a value that is only right the first time is a bug.

## Objects that go away

A script can delete anything at any time: the button that was clicked, the card that is
open, the stack whose handler runs. So **after a message was sent, no pointer to an
object is safe,** not even `this`. Many of the crashes that were found in the engine were
of this kind. There are three tools for it:

* `OXTObjectHandle` (`objecthandle.h`) is a pointer that knows when its object is gone. Use it
  for an object that you remember, or need again after a message. Ask `IsValid` first. Each
  kind has its own, such as `OXTStackHandle` (`stack.h`).
* `OXTObjectKeeper` (`object.h`) keeps an object in memory as long as the keeper is there. Use it
  when a function goes on with an object after it has sent a message. The object may be deleted
  by then, and `OXTObject::isdeleted` (`object.h`) says so. It is on no card and gets no messages,
  but its memory is still there.
* `OXTKeptControl` (`oxtcontrol.h`) is the same for one call:
  `OXTKeptControl(t_control)->mup(which, false)`.

Who owns any other memory, and what to do where there is none, is in
[Memory: who owns it, and what happens when there is none](memory-and-failures.md).

A deleted object is freed later, after the statement, and only when nothing uses it any more
(`deletedobjects.cpp`). Never `delete` an object that a script could have seen.

The usual form is this:

```cpp
OXTObjectKeeper t_keeper(this);
message(OXTM_mouse_down);
if (isdeleted())
	return True;
```

The same goes for lists. When a loop over cards or controls sends messages, the list can be
another one after each turn.

## Systems and products

**Systems.** What the engine wants from the system goes through two classes. `OXTUIDC` (`uidc.h`)
is the screen: windows, events, fonts, colors, the wait. Each system derives
its own from it. That is `OXTScreenDC` (`lnxdc.h`) on Linux, and it has the same name in `w32dc.h`,
`desktop-dc.h` (macOS), `mbldc.h` (Android) and `em-dc.h` (the web). `OXTscreen` (`uidc.h`) is the
one that runs. `OXTUIDC` itself is a screen that shows nothing, and that is what the server and
the tests use. `OXTSystemInterface` (`system.h`) is files, folders, the clock and the environment.
`OXTSystemCreate` (`system.h`) makes it when the engine starts. Each system has that function in a
file of its own: `dskw32.cpp`, `dskmac.cpp`, `dsklnx.cpp`, `mblandroid.cpp` or `em-system.cpp`. It
is in `OXTsystem` (`system.h`) from then on.

macOS has one more level. `platform.h` has what the engine needs of windows, menus and dialogs,
and the `mac-*.mm` files do it with Cocoa. Windows and Linux use only a small part of it.

In a file that all systems share, do not write an `#if` for one of them in the middle of a
function. There are two ways around it:

* **Ask the screen or the system.** Add a virtual function to `OXTUIDC` or `OXTSystemInterface`
  that answers for most of them, and another answer in the class of the one that differs.
  `OXTUIDC::haswhitearrowsondark` (`uidc.cpp`) and `OXTSystemInterface::DescribeFolderEntry`
  (`sysspec.cpp`) are two.
* **Give each system a file with the same functions**, and have `engine-sources.gypi` choose
  one: `fonttext.h` declares what differs in the text of a font, and `fonttext-desktop.cpp`,
  `fonttext-win32.cpp` and `fonttext-freetype.cpp` have it.

Some `#if`s are left, most of them in `buttondraw.cpp`, `object.cpp` and `async.cpp`. In places
a whole function stands twice, once for macOS and once for the others. So look for a second one
before you change the first.

**Products.** The same source makes four programs:

| Program | What it is | Built from |
| --- | --- | --- |
| `development` | the engine that runs the IDE | `kernel` and `kernel-development` |
| `standalone` | the engine in an app that a user has made | `kernel` and `kernel-standalone` |
| `installer` | the engine in an installer | `kernel` and `kernel-installer` |
| `server` | runs scripts on a web server, no windows | `kernel-server`, which compiles what it needs of the shared files again, with `_SERVER` |

`kernel` brings the script language along, a library of its own (`kernel-language`). The server
compiles the same files itself.

What they do differently is in `mode.h` and the `mode_*.cpp` files. A change to a shared file
is a change to all four, so build the server too before you open a pull request. `_SERVER`
leaves a lot out there, and what compiles for the desktop may not compile for it.

## Working on it

[BUILDING.md](../../BUILDING.md) says how to build on each system. This section is for when you
have a build. It shows Linux.

### Try a change

Build only what you need, and try your change in the smallest thing that shows it. The C++ tests
of one part take less than a second:

```sh
make -C build-linux-x86_64/livecode test-kernel-standalone BUILDTYPE=Release -j"$(nproc)"
(cd build-linux-x86_64/livecode/out/Release && ./test-kernel-standalone --gtest_filter='stack_host.*')
```

The script tests of one part take the engine from `linux-x86_64-bin`, so put the new one there
first:

```sh
make -C build-linux-x86_64/livecode standalone BUILDTYPE=Release -j"$(nproc)"
cp build-linux-x86_64/livecode/out/Release/standalone-community linux-x86_64-bin/
python3 tools/ci/run_engine_tests.py --bin linux-x86_64-bin --suite lcs --filter 'core/field'
```

The script tests are in `tests/lcs`, and the C++ tests in `engine/test`. A script test is easier
to write and shows what users get, so prefer it. [How to test](testing.md) says how.

### Test a part without the rest

`engine/test/engine_with_objects.h` has a test class, `EngineWithObjects`, that makes stacks,
cards and controls with no screen and no script. `engine/test/script_language.h` has the script
language with nothing around it, and `test-kernel-language` is a program that has nothing else of
the engine ([what it can do](script-pipeline.md)). To test how a part asks for something, give it a host of
your own:

```cpp
class TestHost : public OXTStackHost { /* notes what it is asked, and answers what the test wants */ };

class stack_host : public EngineWithObjects
{
	void SetUp() override
	{
		EngineWithObjects::SetUp();
		OXTStackSetHost(&m_host);
	}
	void TearDown() override
	{
		OXTEngineConnectStacks();	// the engine's own again, for the next test
		EngineWithObjects::TearDown();
	}
	TestHost m_host;
};
```

Most hosts have such a test: `engine/test/test_field_host.cpp`,
`engine/test/test_card_host.cpp` and so on. A new file of tests goes into
`engine_test_source_files` in `engine/engine-sources.gypi`.

### Add a source file

1. Put it into `engine/engine-sources.gypi`, in the group it belongs to. A file for one system goes
   to the others of that system, and its name begins like theirs
   ([How the files are named](#how-the-files-are-named)).
2. Configure again (`make config-linux-x86_64`), and build.
3. `python3 tools/ci/tests/engine_map.py check` says if no system compiles it, or if it includes
   what it should not.
4. `python3 tools/ci/engine_links.py check --build build-linux-x86_64/livecode` says if it stands
   on the ground. If it does, run the same with `update` in place of `check`. That puts it on the
   list in `tools/ci/engine-links-baseline.json`, and from then on it is defended.

### When the check says NEW

`engine_links.py check` runs in the Linux, Windows, Mac, Android (arm64) and web builds of each
pull request. It has two complaints. For the first, say you give a field a function that opens a stack file, and
it asks the dispatcher for that:

```cpp
// in field.cpp: do not do this
return OXTdispatcher -> loadfile(p_file, t_stack) == IO_NORMAL;
```

It compiles, and it works. The check says:

```text
NEW src/field.cpp stood on the ground, and uses OXTDispatch::loadfile(__OXTString*, OXTStack*&) of src/stackfile.cpp
```

That one line would undo a good part of the work. Fields would need stack files, which need
stacks, which need fields: 81 files would need each other again, and 91 would no longer be on the
ground.

The second complaint comes when nothing leaves the ground, but a lower layer needs a higher one.
Here `object.cpp` asks a field for its text (shortened):

```text
NEW these files need each other, and did not: src/block.cpp, src/cdata.cpp, src/clipboard.cpp, ...
    perhaps because src/object.cpp uses OXTField::exportastext(unsigned int, int, int, __OXTString*&) of src/fieldh.cpp
```

What to do:

1. Look at the function that it names. Go through the list in
   [How a lower layer asks a higher one](#how-a-lower-layer-asks-a-higher-one): move it, pass it, make
   it virtual, or ask the host.
2. If it is right that the file needs this, say why in the pull request, and run
   `python3 tools/ci/engine_links.py update --build build-linux-x86_64/livecode`. That takes the
   file off the list. It should be rare: what the file gives up, everything that uses it gives
   up too.
3. If only one system's build complains, the file that it names uses something that only that
   system compiles: look for `#ifdef _WINDOWS` and the like in it. What is only for one system
   belongs in a file of that system, such as `mode_standalone_w32.cpp`, or in a lower layer.
   The lists of the systems are in `tools/ci/engine-links-baseline.json`: `ground` is for all of
   them, `windows`, `mac`, `android` and `web` have what only one of them has, and `together` has
   the groups of a system that are not Linux's. `update` with the build of a system writes its
   list. Without such a machine, take the names from the log of the build on GitHub: the check
   prints them.

Two more commands help to look around: `report` lists what stands on the ground, the groups, and
the links that hold each of the other files. `part Sockets` lists what the files under
`Group "Sockets"` in `engine/engine-sources.gypi` use of the rest, function by function.

### What a pull request has to pass

A change to the engine must not change what old stacks do.
[CONTRIBUTING.md](../../CONTRIBUTING.md#keeping-old-stacks-working) says what to compare, and when
to ask first. CI does most of it, and you can run the same on your machine:

| Question | Tool |
| --- | --- |
| Do the scripts still give what they gave? | `tools/ci/run_engine_tests.py` |
| Do old stacks open and save as they did? | `tools/ci/stack_compat.py` |
| Is every pixel where it was, on the screen and on paper? | `tools/ci/drawing_diff.py` |
| Do programs that nobody would write give the same on both engines? | `tools/ci/random_programs.py` |
| Do old externals still load? | `tools/ci/old_externals_check.py` |
| Is memory used after it was freed? | `tools/ci/memcheck_tests.py` |
| Do clicks, keys and windows behave? | `tools/ci/input_check.py`, `tools/ci/window_check.py`, and `tools/ci/web_window_check.py` in a web page |
| Does anything stay behind of windows that were closed? | `tools/ci/window_leak_check.py` |
| Do the Mac's panels for files and colours give what they gave? | `tools/ci/mac_panels_check.py` |
| Do the Mac's players say, show and tell what they did? | `tools/ci/mac_player_check.py` |
| Which functions does no test run? | `tools/ci/engine_coverage.py` |
| Do the layers hold? | `tools/ci/engine_links.py`, `tools/ci/tests/engine_map.py` |

Several of them compare your engine with a released one, so keep one at hand.

## What to watch out for

* **Odd behavior may be there on purpose.** A stack somewhere counts on it. If you do not know
  why a line is as it is, ask `git log -S`, and see what the released engine does. Write a test of
  the old behavior before you change anything.
* **Old names tell little.** `paragraf.cpp` has the paragraphs, `hndlrlst.cpp` the handlers of a
  script, and `cdata.cpp` what a button or a field has on each card. `opened` of an object is a
  count, and not a yes or no.
* **`Boolean` and `bool` are two types,** and so are their values `True` and `true`. New code uses
  `bool`. What overrides an old function has to use what that one uses.
* **A property has one function that sets it,** the one that the table of its class names. `set`,
  an array for `the properties` and an extension all get there, so that is the place for a change.
* **Let a lock undo itself.** `OXTMessagesLocked` (`lockmessages.h`) locks messages until the block
  that it stands in ends, however that ends. There are others like it.
* **The Mac, Windows and web builds see what yours does not.** A pull request builds all of them,
  so a mistake in an `#if` shows up there and not on your machine.

## Words

| Word | What it means here |
| --- | --- |
| above | nearer to the commands and the start of the engine |
| below | nearer to the script language and the system |
| chunk | a part of a text or an object that a script names, and the class `OXTChunk` (`chunk.h`) that finds it |
| dispatcher | `OXTDispatch` (`dispatch.h`): owns all main stacks, and passes on what the system tells of windows |
| ground | layers 1 to 9: all files that need neither the dispatcher nor the chunks |
| group (of files) | files that each need all the others of the group |
| host | the class by which a layer asks those above it, and the object that answers |
| kernel | the library of engine code that the IDE, the standalone and the installer share |
| knot | the one large group that most of the engine was |
| layer | a set of files that uses only itself and the layers below. (In scripts, `the layer` is the place of a control on its card) |
| link | one file uses a function or a variable of another |
| mode | which product it is: IDE, standalone, installer or server |
| screen | `OXTUIDC` (`uidc.h`): windows, events, fonts and colors of the system |
| seam | a place where a part can be separated from the rest. Mostly it is a host |
