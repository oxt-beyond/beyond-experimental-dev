# FIXME, TODO and HACK notes in the legacy code

Every FIXME, TODO and HACK comment in the code OXT-Beyond inherited: LiveCode Community's engine, libraries, toolchain, externals, extensions and IDE scripts, and OpenXTalk Lite's changes to them. It is a map of known loose ends, kept as a starting point for work; most notes were written by LiveCode's developers years ago, and some may no longer be true. When a fix removes or rewords a note, this list is made again in the same pull request.

Not covered: the third-party libraries in `thirdparty/` (each has its own upstream), the bundled copy of GYP in `gyp/`, the dictionary and guides in `docs/`, OXT-Beyond's own build and CI tools in `tools/ci/` and `tools/oxt/`, its website in `tools/pages/` and its workflows in `.github/`, and the scripts inside the IDE's binary stacks (`.livecode`, `.rev` and `.oxtstack` files), which a text search cannot read.

How it is made: `tools/oxt/legacy_todo.py` writes this file from a case-insensitive whole-word search for `FIXME`, `TODO` and `HACK` (so `COCOA-TODO` and `V6-TODO` count, and so does "hack" in a sentence). A line with more than one marker is listed under each. Lines where the word is not a note are left out, each kind named in the script (`NOT_NOTES`): the start center's `lc-todo-list` icons, a `todo` variable in the time zone compiler, the TAP `TODO` directive of the test libraries, and OXT-Beyond's comments on the Mac's menu bar hack in `engine/src/stackredraw.cpp`. Each note is quoted as code, as it is in the source (cut at 160 characters), so that nothing in it is read as Markdown. Run `python3 tools/oxt/legacy_todo.py` after a change that adds, removes or moves notes; `--check` tells whether this file is up to date. The search is:

```sh
git grep -n -I -i -w -E 'FIXME|TODO|HACK' -- . ':!thirdparty' ':!prebuilt/fetched' ':!gyp' ':!docs' \
    ':!tools/ci' ':!tools/oxt' ':!tools/pages' ':!.github' \
    ':!*.md' ':!*.txt' ':!*.json' ':!*.map' ':!*.strings'
```

| Marker | Notes |
| --- | --- |
| [FIXME](#fixme) | 64 |
| [HACK](#hack) | 30 |
| [TODO](#todo) | 388 |

## FIXME

Code its authors knew to be wrong or incomplete. 64 notes, by part of the repository:

[engine](#fixme-engine) (33), [libfoundation](#fixme-libfoundation) (10), [tests](#fixme-tests) (8), [toolchain](#fixme-toolchain) (6), [extensions](#fixme-extensions) (2), [libscript](#fixme-libscript) (2), [builder](#fixme-builder) (1), [ide](#fixme-ide) (1), [ide-support](#fixme-ide-support) (1)

<a id="fixme-engine"></a>

### FIXME: engine (33)

- [engine/installer-armv6-hf.link:187](engine/installer-armv6-hf.link#L187) `FIXME: Why do we need it? When there is no .bss section, we don't`
- [engine/src/dispatch.cpp:525](engine/src/dispatch.cpp#L525) `FIXME This is horrible`
- [engine/src/em-dc-mainloop.cpp:58](engine/src/em-dc-mainloop.cpp#L58) `FIXME these functions are pretty much the same for every X_init()`
- [engine/src/em-event.js:702](engine/src/em-event.js#L702) `FIXME Maybe this should be done in the engine?`
- [engine/src/em-event.js:901](engine/src/em-event.js#L901) `FIXME not supported`
- [engine/src/em-filehandle.cpp:131](engine/src/em-filehandle.cpp#L131) `FIXME Figure out why this is needed`
- [engine/src/em-filehandle.cpp:156](engine/src/em-filehandle.cpp#L156) `FIXME Figure out why this is a success`
- [engine/src/em-filehandle.cpp:215](engine/src/em-filehandle.cpp#L215) `FIXME figure out why this is a success`
- [engine/src/em-main.cpp:94](engine/src/em-main.cpp#L94) `FIXME should probably be UTF-8`
- [engine/src/em-main.cpp:117](engine/src/em-main.cpp#L117) `FIXME should probably be UTF-8`
- [engine/src/em-preamble.js:69](engine/src/em-preamble.js#L69) `FIXME Should this be moved into the engine?`
- [engine/src/em-preamble.js:93](engine/src/em-preamble.js#L93) `FIXME Can we cache the capsule locally?`
- [engine/src/em-standalone.js:47](engine/src/em-standalone.js#L47) `FIXME maybe this needs a helper function in LiveCodeUtil`
- [engine/src/em-system.cpp:416](engine/src/em-system.cpp#L416) `FIXME Implement CreateAlias() using symlink(2)`
- [engine/src/em-system.cpp:427](engine/src/em-system.cpp#L427) `FIXME Implement ResolveAlias() using readlink(2)`
- [engine/src/em-system.cpp:437](engine/src/em-system.cpp#L437) `FIXME use get_current_dir_name() once it's available in Emscripten's`
- [engine/src/em-system.cpp:533](engine/src/em-system.cpp#L533) `FIXME use scandirat() once it's available in emscripten's libc`
- [engine/src/em-system.cpp:746](engine/src/em-system.cpp#L746) `FIXME Implement GetFreeDiskSpace()`
- [engine/src/em-system.cpp:755](engine/src/em-system.cpp#L755) `FIXME Implement GetDevices()`
- [engine/src/em-system.cpp:764](engine/src/em-system.cpp#L764) `FIXME Implement GetDrives()`
- [engine/src/em-system.cpp:924](engine/src/em-system.cpp#L924) `FIXME Implement OpenDevice()`
- [engine/src/em-system.cpp:977](engine/src/em-system.cpp#L977) `FIXME Implement ResolvePath()`
- [engine/src/em-url.js:63](engine/src/em-url.js#L63) `FIXME maybe this needs a helper function in LiveCodeUtil`
- [engine/src/em-url.js:307](engine/src/em-url.js#L307) `FIXME this isn't quite correct; we don't correctly`
- [engine/src/globals.cpp:354](engine/src/globals.cpp#L354) `FIXME use OXTProperListRef`
- [engine/src/oxtsemaphore.h:67](engine/src/oxtsemaphore.h#L67) `FIXME mark as explicit`
- [engine/src/sysspec-url.cpp:362](engine/src/sysspec-url.cpp#L362) `FIXME if wait() returns non-zero, cancel the URL`
- [engine/src/valuefuncs.h:473](engine/src/valuefuncs.h#L473) `class OXTNativeCharToNum : public OXTUnaryFunctionCtxt<OXTStringRef, uinteger_t, OXTStringsEvalNativeCharToNum, EE_CHARTONUM_BADSOURCE, PE_CHARTONUM_BADPARAM...`
- [engine/src/valuefuncs.h:490](engine/src/valuefuncs.h#L490) `EE_NUMTOCHAR_BADSOURCE, PE_NUMTOCHAR_BADPARAM> // FIXME`
- [engine/src/valuefuncs.h:499](engine/src/valuefuncs.h#L499) `EE_NUMTOCHAR_BADSOURCE, PE_NUMTOCHAR_BADPARAM> // FIXME`
- [engine/src/valuefuncs.h:646](engine/src/valuefuncs.h#L646) `EE_CHARTONUM_BADSOURCE, PE_CHARTONUM_BADPARAM> // FIXME`
- [engine/src/widget.lcb:922](engine/src/widget.lcb#L922) `FIXME not actually implemented`
- [engine/src/widget.lcb:1502](engine/src/widget.lcb#L1502) `FIXME not implemented`

<a id="fixme-libfoundation"></a>

### FIXME: libfoundation (10)

- [libfoundation/include/system-commandline.h:85](libfoundation/include/system-commandline.h#L85) `FIXME support for getting the command filename isn't implemented`
- [libfoundation/src/foundation-handler.cpp:556](libfoundation/src/foundation-handler.cpp#L556) `FIXME Should include information about arguments and return`
- [libfoundation/src/foundation-private.h:917](libfoundation/src/foundation-private.h#L917) `define __OXTAssertIsLocale(x)   OXTAssert(nil != (x)) /* FIXME`
- [libfoundation/src/system-commandline-w32.cpp:64](libfoundation/src/system-commandline-w32.cpp#L64) `return false; /* FIXME proper error`
- [libfoundation/src/system-file-w32.cpp:295](libfoundation/src/system-file-w32.cpp#L295) `FIXME Remaining weaknesses:`
- [libfoundation/src/system-file-w32.cpp:461](libfoundation/src/system-file-w32.cpp#L461) `FIXME[2017-04-20] there should be a "basename" function`
- [libfoundation/src/system-file-w32.cpp:517](libfoundation/src/system-file-w32.cpp#L517) `FIXME Currently, this function -- and thus the files API on Windows`
- [libfoundation/src/system-stream.cpp:65](libfoundation/src/system-stream.cpp#L65) `FIXME known issues:`
- [libfoundation/src/system-stream.cpp:239](libfoundation/src/system-stream.cpp#L239) `FIXME see the "known issues" at the top of this file.`
- [libfoundation/src/system-stream.cpp:298](libfoundation/src/system-stream.cpp#L298) `FIXME see the "known issues" at the top of this file.`

<a id="fixme-tests"></a>

### FIXME: tests (8)

- [tests/_testerlib.livecodescript:272](tests/_testerlib.livecodescript#L272) `FIXME this really doesn't work properly if LiveCode's stdout`
- [tests/_testrunner.lcb:69](tests/_testrunner.lcb#L69) `FIXME this should use proper LiveCode builder syntax for string`
- [tests/_testrunner.lcb:211](tests/_testrunner.lcb#L211) `FIXME HACK HACK HACK`
- [tests/_testrunner.lcb:234](tests/_testrunner.lcb#L234) `FIXME Currently, this is implemented by redirecting the lc-run's`
- [tests/_testrunner.lcb:262](tests/_testrunner.lcb#L262) `FIXME Currently, this is implemented by redirecting the lc-run's`
- [tests/_testrunner.lcb:266](tests/_testrunner.lcb#L266) `FIXME We may want to capture the stderr output into the log at some`
- [tests/_testrunner.lcb:415](tests/_testrunner.lcb#L415) `FIXME this is stupidly fragile.  We need a command-line`
- [tests/lcs/core/logic/isstrictly.livecodescript:43](tests/lcs/core/logic/isstrictly.livecodescript#L43) `FIXME can't currently generate nothing values in LCS`

<a id="fixme-toolchain"></a>

### FIXME: toolchain (6)

- [toolchain/lc-compile-ffi-java/src/main.c:69](toolchain/lc-compile-ffi-java/src/main.c#L69) `FIXME maybe we should use getopt?`
- [toolchain/lc-compile-ffi-java/src/main.c:91](toolchain/lc-compile-ffi-java/src/main.c#L91) `FIXME This should be expanded to support "-W error",`
- [toolchain/lc-compile/src/lc-run.cpp:197](toolchain/lc-compile/src/lc-run.cpp#L197) `FIXME This is currently very basic.  For correctness, it should`
- [toolchain/lc-compile/src/lc-run.cpp:243](toolchain/lc-compile/src/lc-run.cpp#L243) `FIXME Once we have "real" command line arguments, process them`
- [toolchain/lc-compile/src/main.c:164](toolchain/lc-compile/src/main.c#L164) `FIXME maybe we should use getopt?`
- [toolchain/lc-compile/src/main.c:232](toolchain/lc-compile/src/main.c#L232) `FIXME This should be expanded to support "-W error",`

<a id="fixme-extensions"></a>

### FIXME: extensions (2)

- [extensions/libraries/iconsvg/iconsvg.lcb:1622](extensions/libraries/iconsvg/iconsvg.lcb#L1622) `FIXME Just subscript by tResolved once that's implemented`
- [extensions/widgets/switchbutton/switchbutton.lcb:415](extensions/widgets/switchbutton/switchbutton.lcb#L415) `FIXME This is ugly!`

<a id="fixme-libscript"></a>

### FIXME: libscript (2)

- [libscript/src/module-stream.cpp:31](libscript/src/module-stream.cpp#L31) `FIXME This check should be handled by OXTStreamWrite`
- [libscript/src/unittest-impl.lcb:97](libscript/src/unittest-impl.lcb#L97) `FIXME this should use LCB encoding library rather than directly`

<a id="fixme-builder"></a>

### FIXME: builder (1)

- [builder/docs_builder.livecodescript:390](builder/docs_builder.livecodescript#L390) `FIXME This has to be kept in sync with the installer manifest, probably`

<a id="fixme-ide"></a>

### FIXME: ide (1)

- [ide/Toolset/libraries/revidelibrary.8.livecodescript:15301](ide/Toolset/libraries/revidelibrary.8.livecodescript#L15301) `FIXME There is some inconsistency in the guide's files that we`

<a id="fixme-ide-support"></a>

### FIXME: ide-support (1)

- [ide-support/revsaveasemscriptenstandalone.livecodescript:38](ide-support/revsaveasemscriptenstandalone.livecodescript#L38) `FIXME`

## HACK

Workarounds their authors were not happy with. 30 notes, by part of the repository:

[engine](#hack-engine) (8), [ide](#hack-ide) (8), [libfoundation](#hack-libfoundation) (3), [prebuilt](#hack-prebuilt) (3), [builder](#hack-builder) (2), [ide-support](#hack-ide-support) (2), [tests](#hack-tests) (2), [extensions](#hack-extensions) (1), [stack-scripts](#hack-stack-scripts) (1)

<a id="hack-engine"></a>

### HACK: engine (8)

- [engine/engine.gyp:146](engine/engine.gyp#L146) `Really nasty hack to prevent this from being treated as a path`
- [engine/src/fonttext-desktop.cpp:48](engine/src/fonttext-desktop.cpp#L48) `This is a really ugly hack to get LTR/RTL overrides working correctly -`
- [engine/src/fonttext-freetype.cpp:34](engine/src/fonttext-freetype.cpp#L34) `Another ugly hack - this time, to avoid incoming strings being coerced`
- [engine/src/fonttext-win32.cpp:39](engine/src/fonttext-win32.cpp#L39) `Another ugly hack - this time, to avoid incoming strings being coerced`
- [engine/src/line.h:53](engine/src/line.h#L53) `Dirty hack`
- [engine/src/mac-dialog.mm:435](engine/src/mac-dialog.mm#L435) `MW-2014-07-25: [[ Bug 12250 ]] Hack to find tableview inside the savepanel so we can force`
- [engine/src/mac-dialog.mm:456](engine/src/mac-dialog.mm#L456) `MW-2014-07-25: [[ Bug 12250 ]] Use the hack from:`
- [engine/src/paragraf.h:186](engine/src/paragraf.h#L186) `Dirty hack until we have a proper styled text object...`

<a id="hack-ide"></a>

### HACK: ide (8)

- [ide/Toolset/libraries/revdebuggerlibrary.livecodescript:1442](ide/Toolset/libraries/revdebuggerlibrary.livecodescript#L1442) `For now we have to hack this without access to the parser`
- [ide/Toolset/libraries/revdebuggerlibrary.livecodescript:2348](ide/Toolset/libraries/revdebuggerlibrary.livecodescript#L2348) `calls IDE code, e.g get url. For now we hack around this.`
- [ide/Toolset/palettes/behaviors/revinspectorbehavior.livecodescript:47](ide/Toolset/palettes/behaviors/revinspectorbehavior.livecodescript#L47) `HACK for stopping the gradient and effects palette getting stuck behind the inspector!!`
- [ide/Toolset/palettes/extension manager/revideextensionmanagerstorebehavior.livecodescript:29](ide/Toolset/palettes/extension%20manager/revideextensionmanagerstorebehavior.livecodescript#L29) `Hack to get round bug 18946`
- [ide/Toolset/palettes/reverrordisplay.livecodescript:582](ide/Toolset/palettes/reverrordisplay.livecodescript#L582) `attempting to highlight the appropriate line number. This is a total hack, but there doensn't seem`
- [ide/Toolset/palettes/script editor/behaviors/revsecommoneditorbehavior.livecodescript:3967](ide/Toolset/palettes/script%20editor/behaviors/revsecommoneditorbehavior.livecodescript#L3967) `First wrap the script to the required width, this is a total hack as doing it properly would take quite a while.`
- [ide/Toolset/palettes/script editor/behaviors/revseeditorbehavior.livecodescript:2434](ide/Toolset/palettes/script%20editor/behaviors/revseeditorbehavior.livecodescript#L2434) `this is clearly a bit of a hack, but hopefully doing is this way will minimize the risk.`
- [ide/Toolset/palettes/script editor/behaviors/revsevariablespanebehavior.livecodescript:122](ide/Toolset/palettes/script%20editor/behaviors/revsevariablespanebehavior.livecodescript#L122) `If the user chooses a large font, we need to increase the size of the template, for now we just hack this as`

<a id="hack-libfoundation"></a>

### HACK: libfoundation (3)

- [libfoundation/include/foundation.h:371](libfoundation/include/foundation.h#L371) `Nasty, evil hack -- remove me`
- [libfoundation/src/foundation-locale.cpp:248](libfoundation/src/foundation-locale.cpp#L248) `This is a really nasty hack used to work around the fact that nativising`
- [libfoundation/src/system-file-posix.cpp:298](libfoundation/src/system-file-posix.cpp#L298) `OXTAutoStringRefAsSysString instance, so this is a bit of a hack`

<a id="hack-prebuilt"></a>

### HACK: prebuilt (3)

- [prebuilt/libicu.gyp:57](prebuilt/libicu.gyp#L57) `Hack required due to GYP failure / refusal to treat this as a path`
- [prebuilt/libicu.gyp:432](prebuilt/libicu.gyp#L432) `Really nasty hack to prevent this from being treated as a path`
- [prebuilt/thirdparty.gyp:728](prebuilt/thirdparty.gyp#L728) `Hack to put licuuc after lharfbuzz in library list`

<a id="hack-builder"></a>

### HACK: builder (2)

- [builder/builder_tool.livecodescript:43](builder/builder_tool.livecodescript#L43) `Hack the arch from the platform. This should really use`
- [builder/release_notes_builder.livecodescript:920](builder/release_notes_builder.livecodescript#L920) `Horrible-ish hack for extracting the "real" name of the LiveCode`

<a id="hack-ide-support"></a>

### HACK: ide-support (2)

- [ide-support/revdeploylibraryemscripten.livecodescript:262](ide-support/revdeploylibraryemscripten.livecodescript#L262) `It will only work if firefox is not already running (or we could try a nasty apple script hack but that susceptible to menu/shortcut changes).`
- [ide-support/revsaveasstandalone.livecodescript:2269](ide-support/revsaveasstandalone.livecodescript#L2269) `For now however, I've added this hack to allow users to work around the issue themselves.`

<a id="hack-tests"></a>

### HACK: tests (2)

- [tests/_testrunner.lcb:211](tests/_testrunner.lcb#L211) `FIXME HACK HACK HACK`
- [tests/lcb/vm/native-callback.lcb:156](tests/lcb/vm/native-callback.lcb#L156) `handler values. We 'hack' this at the moment by massaging the types of`

<a id="hack-extensions"></a>

### HACK: extensions (1)

- [extensions/extensions.gyp:234](extensions/extensions.gyp#L234) `hack because gyp wants an output`

<a id="hack-stack-scripts"></a>

### HACK: stack-scripts (1)

- [stack-scripts/ide/Toolset/palettes/revCore.8.livecode.bst/scripts/stack_revDataViewControl_button_id_1003.livecodescript:715](stack-scripts/ide/Toolset/palettes/revCore.8.livecode.bst/scripts/stack_revDataViewControl_button_id_1003.livecodescript#L715) `hack. Use proper algorithm for adding items`

## TODO

Work left for later. 388 notes, by part of the repository:

[engine](#todo-engine) (229), [libfoundation](#todo-libfoundation) (43), [revbrowser](#todo-revbrowser) (19), [toolchain](#todo-toolchain) (14), [ide](#todo-ide) (13), [tests](#todo-tests) (11), [libbrowser](#todo-libbrowser) (10), [libgraphics](#todo-libgraphics) (9), [stack-scripts](#todo-stack-scripts) (8), [libscript](#todo-libscript) (7), [tools](#todo-tools) (7), [builder](#todo-builder) (5), [(top level)](#todo-top-level) (3), [revxml](#todo-revxml) (3), [prebuilt](#todo-prebuilt) (2), [revdb](#todo-revdb) (2), [extensions](#todo-extensions) (1), [lcidlc](#todo-lcidlc) (1), [revvideograbber](#todo-revvideograbber) (1)

<a id="todo-engine"></a>

### TODO: engine (229)

- [engine/exec-tests/filters/EvalUniDecode.test:35](engine/exec-tests/filters/EvalUniDecode.test#L35) `TODO - add this platform :)`
- [engine/exec-tests/filters/EvalUniEncode.test:35](engine/exec-tests/filters/EvalUniEncode.test#L35) `TODO - add this platform :)`
- [engine/exec-tests/interface/EvalScreenName.test:8](engine/exec-tests/interface/EvalScreenName.test#L8) `TODO - add other platform tests`
- [engine/exec-tests/legacy/EvalScreenVendor.test:8](engine/exec-tests/legacy/EvalScreenVendor.test#L8) `TODO - add tests for other platforms`
- [engine/exec-tests/text/EvalFontLanguage.test:6](engine/exec-tests/text/EvalFontLanguage.test#L6) `TODO - test font languages on other platforms`
- [engine/exec-tests/text/EvalFontNames.test:11](engine/exec-tests/text/EvalFontNames.test#L11) `TODO - check for standard fonts on other platforms`
- [engine/exec-tests/text/EvalFontSizes.test:10](engine/exec-tests/text/EvalFontSizes.test#L10) `TODO - test font sizes on other platforms`
- [engine/exec-tests/text/EvalFontStyles.test:8](engine/exec-tests/text/EvalFontStyles.test#L8) `TODO - test font sizes on other platforms`
- [engine/src/browser.lcb:221](engine/src/browser.lcb#L221) `TODO - replace literal values with constants when possible`
- [engine/src/browser.lcb:240](engine/src/browser.lcb#L240) `TODO - replace literal values with constants when possible`
- [engine/src/browser.lcb:244](engine/src/browser.lcb#L244) `TODO - replace literal values with constants when possible`
- [engine/src/canvas.lcb:2197](engine/src/canvas.lcb#L2197) `TODO - add image frame index property?`
- [engine/src/canvas.lcb:2343](engine/src/canvas.lcb#L2343) `TODO - how to specify resize quality?`
- [engine/src/canvas.lcb:2344](engine/src/canvas.lcb#L2344) `TODO - add resize operation? "resize <image> to <width>,<height>"`
- [engine/src/canvas.lcb:2345](engine/src/canvas.lcb#L2345) `TODO - implement image operations`
- [engine/src/clipboardlock.cpp:42](engine/src/clipboardlock.cpp#L42) `TODO: atomic operations`
- [engine/src/clipboardlock.cpp:57](engine/src/clipboardlock.cpp#L57) `TODO: atomic operations`
- [engine/src/customprinter-context.cpp:306](engine/src/customprinter-context.cpp#L306) `TODO - fix half pixels lost when insetting by odd integers`
- [engine/src/customprinter-context.cpp:544](engine/src/customprinter-context.cpp#L544) `TODO: Make the rasterization scale depend in some way on current scaling,`
- [engine/src/desktop-dc.cpp:147](engine/src/desktop-dc.cpp#L147) `COCOA-TODO: Is this still needed?`
- [engine/src/desktop-dc.cpp:221](engine/src/desktop-dc.cpp#L221) `COCOA-TODO: This is Mac specific`
- [engine/src/desktop-dc.cpp:225](engine/src/desktop-dc.cpp#L225) `COCOA-TODO: These values should be queryable (once we figure out what`
- [engine/src/desktop-menu.cpp:136](engine/src/desktop-menu.cpp#L136) `COCOA-TODO: Will require some restructuring in the engine menu code to support unicode`
- [engine/src/desktop-stack.cpp:90](engine/src/desktop-stack.cpp#L90) `case WM_DRAWER: // COCOA-TODO: Implement drawers`
- [engine/src/desktop.cpp:627](engine/src/desktop.cpp#L627) `PLATFORM-TODO: Should we do more than this? i.e. Should the dragDrop`
- [engine/src/dispatch.cpp:208](engine/src/dispatch.cpp#L208) `TODO[19681]: This can be removed when all engine messages are sent with`
- [engine/src/dispatch.cpp:235](engine/src/dispatch.cpp#L235) `TODO[19681]: This can be removed when all engine messages are sent with`
- [engine/src/dispatch.cpp:519](engine/src/dispatch.cpp#L519) `PLATFORM-TODO: This is needed at the moment to make sure that we don't`
- [engine/src/dispatchsearch.cpp:85](engine/src/dispatchsearch.cpp#L85) `TODO: what about other 'special' chars added by unicode?`
- [engine/src/dskmac.cpp:1267](engine/src/dskmac.cpp#L1267) `TODO assign relevant error code`
- [engine/src/dskmac.cpp:1274](engine/src/dskmac.cpp#L1274) `void OXTS_mac_closeresourcefile(ResFileRefNum p_ref) // TODO: remove?`
- [engine/src/dskmac.cpp:1578](engine/src/dskmac.cpp#L1578) `TODO Add OXTSystemFileHandle::SetStream(char *newptr) ?`
- [engine/src/dskmac.cpp:3132](engine/src/dskmac.cpp#L3132) `TODO: Report errno appropriately.`
- [engine/src/dskmain.cpp:254](engine/src/dskmain.cpp#L254) `TODO Remove -g,-geometry flag because it's not used any more`
- [engine/src/dskw32path.cpp:156](engine/src/dskw32path.cpp#L156) `TODO: still necessary with GetFileAttributes instead of stat?`
- [engine/src/dskw32path.cpp:166](engine/src/dskw32path.cpp#L166) `TODO: still necessary with GetFileAttributes instead of stat?`
- [engine/src/em-dc.js:242](engine/src/em-dc.js#L242) `TODO - handle cleanup of embedded canvas`
- [engine/src/em-event.js:1119](engine/src/em-event.js#L1119) `TODO - reenable alt key detection`
- [engine/src/em-util.js:308](engine/src/em-util.js#L308) `TODO - support more value types`
- [engine/src/em-util.js:336](engine/src/em-util.js#L336) `TODO - for now, treat functions as objects but we may wish to differentiate them later`
- [engine/src/exec-extension.cpp:808](engine/src/exec-extension.cpp#L808) `TODO: Augment error`
- [engine/src/exec-interface-stack.cpp:280](engine/src/exec-interface-stack.cpp#L280) `TODO`
- [engine/src/exec-network.cpp:182](engine/src/exec-network.cpp#L182) `TODO - I.M. this is a bit odd, checking if we have permission to resolve a hostname AFTER we've`
- [engine/src/exec-pasteboard.cpp:564](engine/src/exec-pasteboard.cpp#L564) `TODO: support multiple items`
- [engine/src/exec-pasteboard.cpp:706](engine/src/exec-pasteboard.cpp#L706) `TODO: support multiple items`
- [engine/src/exec-pasteboard.cpp:1384](engine/src/exec-pasteboard.cpp#L1384) `TODO: support multiple items`
- [engine/src/exec-pasteboard.cpp:1426](engine/src/exec-pasteboard.cpp#L1426) `TODO: support multiple items`
- [engine/src/externalv1.h:224](engine/src/externalv1.h#L224) `V6-TODO: Make sure these return the same as they did in previous versions - i.e. native char`
- [engine/src/externalv1.h:363](engine/src/externalv1.h#L363) `V6-TODO: This method was never exposed / used so is now unimplemented.`
- [engine/src/externalv1.h:366](engine/src/externalv1.h#L366) `V6-TODO: These methods are not valid for V6, the array interface needs rethinking at a later`
- [engine/src/fieldh.cpp:455](engine/src/fieldh.cpp#L455) `TODO: TextIsExplicitLineBreak`
- [engine/src/fieldh.cpp:520](engine/src/fieldh.cpp#L520) `TODO: the kOXTFieldExportEvent{Unicode,Native}Run constants should be merged`
- [engine/src/fieldrtf.cpp:664](engine/src/fieldrtf.cpp#L664) `TODO: paragraph metadata roundtrip - this clause breaks things at the moment :(`
- [engine/src/fields.cpp:332](engine/src/fields.cpp#L332) `TODO: this will become useful again for surrogate pairs`
- [engine/src/fieldtext-painting.cpp:1437](engine/src/fieldtext-painting.cpp#L1437) `TODO: vertical alignment`
- [engine/src/fieldtext-painting.cpp:2217](engine/src/fieldtext-painting.cpp#L2217) `else if (!IsMacLF()) // TODO: if platform reverses selected text`
- [engine/src/fieldtext-places.cpp:880](engine/src/fieldtext-places.cpp#L880) `into its middle (inherited from LiveCode, whose TODO this was).`
- [engine/src/graphicscontext.cpp:560](engine/src/graphicscontext.cpp#L560) `TODO`
- [engine/src/ibmp.cpp:2265](engine/src/ibmp.cpp#L2265) `TODO - color parsing code is incomplete - ignores the key type`
- [engine/src/ibmp.cpp:3084](engine/src/ibmp.cpp#L3084) `TODO`
- [engine/src/ifile.cpp:151](engine/src/ifile.cpp#L151) `TODO - may be able to improve this now by rasterizing the metafile`
- [engine/src/image_rep.cpp:997](engine/src/image_rep.cpp#L997) `TODO - support other metadata fields`
- [engine/src/internal.cpp:31](engine/src/internal.cpp#L31) `Todo:`
- [engine/src/internal_development.cpp:31](engine/src/internal_development.cpp#L31) `Todo:`
- [engine/src/java/com/android/vending/billing/IInAppBillingService.aidl:103](engine/src/java/com/android/vending/billing/IInAppBillingService.aidl#L103) `TODO: change this to app-specific keys.`
- [engine/src/java/com/android/vending/billing/IInAppBillingService.java:293](engine/src/java/com/android/vending/billing/IInAppBillingService.java#L293) `TODO: change this to app-specific keys.`
- [engine/src/java/com/android/vending/billing/IInAppBillingService.java:463](engine/src/java/com/android/vending/billing/IInAppBillingService.java#L463) `TODO: change this to app-specific keys.`
- [engine/src/java/com/runrev/android/NFCModule.java:167](engine/src/java/com/runrev/android/NFCModule.java#L167) `Todo - expand this to include more information from the tag`
- [engine/src/java/com/runrev/android/billing/amazon/MyPurchasingObserver.java:132](engine/src/java/com/runrev/android/billing/amazon/MyPurchasingObserver.java#L132) `TODO : How to get the purchase Id`
- [engine/src/java/com/runrev/android/billing/amazon/MyPurchasingObserver.java:165](engine/src/java/com/runrev/android/billing/amazon/MyPurchasingObserver.java#L165) `TODO : How to get the purchase Id`
- [engine/src/java/com/runrev/android/billing/amazon/MyPurchasingObserver.java:289](engine/src/java/com/runrev/android/billing/amazon/MyPurchasingObserver.java#L289) `TODO : How to get the purchase Id`
- [engine/src/java/com/runrev/android/billing/amazon/MyPurchasingObserver.java:293](engine/src/java/com/runrev/android/billing/amazon/MyPurchasingObserver.java#L293) `TODO: MOVE THIS TO EnginePurchaseObserver.`
- [engine/src/java/com/runrev/android/billing/google/GoogleBillingProvider.java:55](engine/src/java/com/runrev/android/billing/google/GoogleBillingProvider.java#L55) `TODO enable debug logging (for a production application, you should set this to false).`
- [engine/src/java/com/runrev/android/billing/google/GoogleBillingProvider.java:531](engine/src/java/com/runrev/android/billing/google/GoogleBillingProvider.java#L531) `TODO: verify that the developer payload of the purchase is correct. It will be`
- [engine/src/java/com/runrev/android/nativecontrol/ExtVideoView.java:261](engine/src/java/com/runrev/android/nativecontrol/ExtVideoView.java#L261) `TODO: these constants need to be published somewhere in the framework.`
- [engine/src/java/com/runrev/android/nativecontrol/NativeControl.java:84](engine/src/java/com/runrev/android/nativecontrol/NativeControl.java#L84) `TODO - rework and implement`
- [engine/src/java/com/sec/android/iap/sample/helper/SamsungIapHelper.java:1150](engine/src/java/com/sec/android/iap/sample/helper/SamsungIapHelper.java#L1150) `TODO 삭제 대상`
- [engine/src/java/com/sec/android/iap/sample/helper/SamsungIapHelper.java:1439](engine/src/java/com/sec/android/iap/sample/helper/SamsungIapHelper.java#L1439) `TODO  삭제 대상`
- [engine/src/lnx-window.cpp:702](engine/src/lnx-window.cpp#L702) `TODO: initial input focus`
- [engine/src/lnx-window.cpp:710](engine/src/lnx-window.cpp#L710) `TODO: is this just another way of ensuring on-top-ness?`
- [engine/src/lnxans.cpp:588](engine/src/lnxans.cpp#L588) `TODO : This needs to be changed to a proper callback function : gdk_event_handler_set()`
- [engine/src/lnxcursor.cpp:119](engine/src/lnxcursor.cpp#L119) `TODO: do we need to do this?`
- [engine/src/lnxdcs.cpp:674](engine/src/lnxdcs.cpp#L674) `TODO - We may need to do clipboard persistance here`
- [engine/src/lnxflst.cpp:49](engine/src/lnxflst.cpp#L49) `TODO: We need to revise the situation periodically and implement`
- [engine/src/locale-android.cpp:30](engine/src/locale-android.cpp#L30) `TODO: doing this properly requires a JNI call`
- [engine/src/mac-av-player.mm:1547](engine/src/mac-av-player.mm#L1547) `TODO: Add more types??`
- [engine/src/mac-av-player.mm:1596](engine/src/mac-av-player.mm#L1596) `TODO`
- [engine/src/mac-keyboard.mm:168](engine/src/mac-keyboard.mm#L168) `0x47 */ kOXTPlatformKeyCodeNumLock, // COCO-TODO: This should be keypad-clear - double-check!`
- [engine/src/mac-keyboard.mm:235](engine/src/mac-keyboard.mm#L235) `PLATFORM-TODO: Shifted keysym handling should be in the engine rather than`
- [engine/src/mac-keyboard.mm:265](engine/src/mac-keyboard.mm#L265) `COCOA-TODO: Abstract Command/Control switching.`
- [engine/src/mac-menu.mm:1911](engine/src/mac-menu.mm#L1911) `COCOA-TODO: Abstract Command/Control switching.`
- [engine/src/mac-surface.mm:38](engine/src/mac-surface.mm#L38) `COCOA-TODO: Clean up external linkage for surface.`
- [engine/src/mac-surface.mm:223](engine/src/mac-surface.mm#L223) `COCOA-TODO: Getting the height to flip round is dependent on a friend.`
- [engine/src/mac-surface.mm:265](engine/src/mac-surface.mm#L265) `COCOA-TODO: Getting the height to flip round is dependent on a friend.`
- [engine/src/mac-surface.mm:298](engine/src/mac-surface.mm#L298) `COCOA-TODO: Getting the height to flip round is dependent on a friend.`
- [engine/src/mac-window.mm:594](engine/src/mac-window.mm#L594) `COCOA-TODO: Make sure this is necessary, apparantly things should`
- [engine/src/mac-window.mm:1405](engine/src/mac-window.mm#L1405) `COCOA-TODO: Sort out changes that affect window type (not needed at the moment`
- [engine/src/mac-window.mm:1442](engine/src/mac-window.mm#L1442) `COCOA-TODO: At the moment force a re-display here to stop redraw artifacts.`
- [engine/src/mac-window.mm:1732](engine/src/mac-window.mm#L1732) `COCOA-TODO: Make display update more specific.`
- [engine/src/mblandroidcalendar.cpp:69](engine/src/mblandroidcalendar.cpp#L69) `TODO - IMPLEMENT SUPPORT FOR API LEVEL 14`
- [engine/src/mblandroidcalendar.cpp:82](engine/src/mblandroidcalendar.cpp#L82) `TODO - IMPLEMENT SUPPORT FOR API LEVEL 14`
- [engine/src/mblandroidcalendar.cpp:90](engine/src/mblandroidcalendar.cpp#L90) `TODO - IMPLEMENT SUPPORT FOR API LEVEL 14`
- [engine/src/mblandroidcalendar.cpp:98](engine/src/mblandroidcalendar.cpp#L98) `TODO - IMPLEMENT SUPPORT FOR API LEVEL 14`
- [engine/src/mblandroidcalendar.cpp:110](engine/src/mblandroidcalendar.cpp#L110) `TODO - IMPLEMENT SUPPORT FOR API LEVEL 14`
- [engine/src/mblandroidcalendar.cpp:118](engine/src/mblandroidcalendar.cpp#L118) `TODO - IMPLEMENT SUPPORT FOR API LEVEL 14`
- [engine/src/mblandroidcalendar.cpp:126](engine/src/mblandroidcalendar.cpp#L126) `TODO - IMPLEMENT SUPPORT FOR API LEVEL 14`
- [engine/src/mblandroidcalendar.cpp:149](engine/src/mblandroidcalendar.cpp#L149) `TODO - IMPLEMENT SUPPORT FOR API LEVEL 14`
- [engine/src/mblandroidcalendar.cpp:157](engine/src/mblandroidcalendar.cpp#L157) `TODO - IMPLEMENT SUPPORT FOR API LEVEL 14`
- [engine/src/mblandroidcalendar.cpp:166](engine/src/mblandroidcalendar.cpp#L166) `TODO - IMPLEMENT SUPPORT FOR API LEVEL 14`
- [engine/src/mblandroidcalendar.cpp:176](engine/src/mblandroidcalendar.cpp#L176) `TODO - IMPLEMENT SUPPORT FOR API LEVEL 14`
- [engine/src/mblandroidcalendar.cpp:195](engine/src/mblandroidcalendar.cpp#L195) `TODO - IMPLEMENT SUPPORT FOR API LEVEL 14`
- [engine/src/mblandroiddialog.cpp:148](engine/src/mblandroiddialog.cpp#L148) `TODO - java -> stringref conversion`
- [engine/src/mblandroidjava.cpp:802](engine/src/mblandroidjava.cpp#L802) `TODO: check for exceptions`
- [engine/src/mblandroidjava.cpp:849](engine/src/mblandroidjava.cpp#L849) `TODO: check for exceptions`
- [engine/src/mblandroidjava.cpp:1326](engine/src/mblandroidjava.cpp#L1326) `TODO`
- [engine/src/mblandroidjava.cpp:1331](engine/src/mblandroidjava.cpp#L1331) `TODO`
- [engine/src/mblandroidjava.cpp:1336](engine/src/mblandroidjava.cpp#L1336) `TODO`
- [engine/src/mblandroidstore.cpp:466](engine/src/mblandroidstore.cpp#L466) `TODO - handle errors`
- [engine/src/mblandroidstore.cpp:580](engine/src/mblandroidstore.cpp#L580) `TODO - handle errors`
- [engine/src/mixin-refcounted.h:58](engine/src/mixin-refcounted.h#L58) `TODO: atomic ops`
- [engine/src/mixin-refcounted.h:66](engine/src/mixin-refcounted.h#L66) `TODO: atomic ops`
- [engine/src/mixin-refcounted.h:74](engine/src/mixin-refcounted.h#L74) `TODO: atomic ops`
- [engine/src/mode_development_startup.cpp:169](engine/src/mode_development_startup.cpp#L169) `TODO: Script Wiping`
- [engine/src/module-canvas.cpp:1127](engine/src/module-canvas.cpp#L1127) `TODO - implement describe`
- [engine/src/module-canvas.cpp:1845](engine/src/module-canvas.cpp#L1845) `TODO - handle case of missing normal density image`
- [engine/src/module-canvas.cpp:2017](engine/src/module-canvas.cpp#L2017) `TODO - ask Mark how to combine hash values`
- [engine/src/module-canvas.cpp:2262](engine/src/module-canvas.cpp#L2262) `TODO - implement describe`
- [engine/src/module-canvas.cpp:2388](engine/src/module-canvas.cpp#L2388) `TODO - ask Mark how to combine hash values`
- [engine/src/module-canvas.cpp:2749](engine/src/module-canvas.cpp#L2749) `TODO - replace this with a binary search :)`
- [engine/src/module-canvas.cpp:2934](engine/src/module-canvas.cpp#L2934) `TODO - implement describe`
- [engine/src/module-canvas.cpp:3188](engine/src/module-canvas.cpp#L3188) `TODO - investigate error handling in libgraphics, libskia - don't think skia mem errors are tested for`
- [engine/src/module-canvas.cpp:3950](engine/src/module-canvas.cpp#L3950) `TODO - implement describe`
- [engine/src/module-canvas.cpp:4461](engine/src/module-canvas.cpp#L4461) `TODO - compare fonts`
- [engine/src/module-canvas.cpp:4467](engine/src/module-canvas.cpp#L4467) `TODO - compute font hash`
- [engine/src/module-canvas.cpp:4511](engine/src/module-canvas.cpp#L4511) `TODO - throw font creation error`
- [engine/src/module-canvas.cpp:4578](engine/src/module-canvas.cpp#L4578) `TODO - confirm default font size - make configurable?`
- [engine/src/module-canvas.cpp:4727](engine/src/module-canvas.cpp#L4727) `TODO - throw text measure error`
- [engine/src/module-canvas.cpp:4798](engine/src/module-canvas.cpp#L4798) `TODO - check this cast to supertype?`
- [engine/src/module-canvas.cpp:4803](engine/src/module-canvas.cpp#L4803) `TODO - throw error`
- [engine/src/module-canvas.cpp:4863](engine/src/module-canvas.cpp#L4863) `TODO - throw canvas pop error`
- [engine/src/module-canvas.cpp:4963](engine/src/module-canvas.cpp#L4963) `TODO - provide canvas description?`
- [engine/src/module-canvas.cpp:4994](engine/src/module-canvas.cpp#L4994) `TODO - throw error`
- [engine/src/module-canvas.cpp:5006](engine/src/module-canvas.cpp#L5006) `TODO - throw error`
- [engine/src/module-canvas.cpp:5075](engine/src/module-canvas.cpp#L5075) `TODO - make stippled a property of solid paint instead of canvas`
- [engine/src/module-canvas.cpp:5137](engine/src/module-canvas.cpp#L5137) `TODO - throw join style error`
- [engine/src/module-canvas.cpp:5155](engine/src/module-canvas.cpp#L5155) `TODO - throw cap style error`
- [engine/src/module-canvas.cpp:5200](engine/src/module-canvas.cpp#L5200) `TODO - throw dashes list type error`
- [engine/src/module-canvas.h:30](engine/src/module-canvas.h#L30) `TODO - move to OXTImageRep wrapper library`
- [engine/src/module-canvas.h:80](engine/src/module-canvas.h#L80) `TODO - move to foundation library ?`
- [engine/src/module-canvas.h:322](engine/src/module-canvas.h#L322) `TODO - Implement image operations`
- [engine/src/module-canvas.h:365](engine/src/module-canvas.h#L365) `TODO - add skew?"`
- [engine/src/module-engine.cpp:235](engine/src/module-engine.cpp#L235) `TODO[C++11] This should be "static" but MSVC2010 doesn't support`
- [engine/src/object.cpp:602](engine/src/object.cpp#L602) `TODO: filter out the C1 control codes too`
- [engine/src/object.cpp:936](engine/src/object.cpp#L936) `TODO[19681]: This can be removed when all engine messages are sent with`
- [engine/src/object.h:1555](engine/src/object.h#L1555) `TODO[C++11] uint32_t m_part_id = 0;`
- [engine/src/object.h:1558](engine/src/object.h#L1558) `TODO[2017-04-27] These constructors should be constexpr`
- [engine/src/object.h:1559](engine/src/object.h#L1559) `TODO[C++11] constexpr OXTObjectPartHandle() = default;`
- [engine/src/object.h:1564](engine/src/object.h#L1564) `TODO[C++11] OXTObjectPartHandle(const OXTObjectPartHandle&) = default;`
- [engine/src/object.h:1567](engine/src/object.h#L1567) `TODO[C++11] OXTObjectPartHandle(OXTObjectPartHandle&& other) = deafult;`
- [engine/src/object.h:1580](engine/src/object.h#L1580) `TODO[C++11] OXTObjectPartHandle& operator=(const OXTObjectPartHandle&) = default;`
- [engine/src/object.h:1587](engine/src/object.h#L1587) `TODO[C++11] OXTObjectPartHandle& operator=(OXTObjectPartHandle&&) = default;`
- [engine/src/oxtio.cpp:286](engine/src/oxtio.cpp#L286) `TODO[2017-02-06] Refactor so that this doesn't allocate any`
- [engine/src/paragraf.cpp:176](engine/src/paragraf.cpp#L176) `TODO: trunctation`
- [engine/src/paragraf.cpp:1030](engine/src/paragraf.cpp#L1030) `TODO: truncation if the paragraph would be too long`
- [engine/src/paragraf.cpp:1195](engine/src/paragraf.cpp#L1195) `TODO: find out if ICU break iterator makes this redundant`
- [engine/src/paragraf.cpp:1211](engine/src/paragraf.cpp#L1211) `TODO: find out if ICU break iterator makes this redundant`
- [engine/src/paragraf.cpp:1388](engine/src/paragraf.cpp#L1388) `TODO: is this necessary with the ICU break iterator?`
- [engine/src/paragraf.cpp:1406](engine/src/paragraf.cpp#L1406) `TODO: is this necessary with the ICU break iterator?`
- [engine/src/paragraf.h:873](engine/src/paragraf.h#L873) `TODO: this should probably return a StringRef or a codepoint...`
- [engine/src/pattern.cpp:134](engine/src/pattern.cpp#L134) `TODO - determine if source rep is opaque`
- [engine/src/platform.h:35](engine/src/platform.h#L35) `COCOA-TODO: Remove external declaration.`
- [engine/src/platform.h:461](engine/src/platform.h#L461) `COCOA-TODO: Do these key codes need to be mapped?`
- [engine/src/platform.h:479](engine/src/platform.h#L479) `TODO-REVIEW: Perhaps these would be better classed as metrics?`
- [engine/src/platform.h:722](engine/src/platform.h#L722) `COCOA-TODO: Add other drag operation types.`
- [engine/src/player-platform.cpp:1316](engine/src/player-platform.cpp#L1316) `COCOA-TODO`
- [engine/src/player-platform.cpp:1441](engine/src/player-platform.cpp#L1441) `COCOA-TODO: OXTPlayer::getnodes();`
- [engine/src/player-platform.cpp:1447](engine/src/player-platform.cpp#L1447) `COCOA-TODO: OXTPlayer::gethotspots();`
- [engine/src/player-platform.cpp:1981](engine/src/player-platform.cpp#L1981) `TODO: Update this ugly way of adding the inner shadow 'manually'`
- [engine/src/player-popups.cpp:139](engine/src/player-popups.cpp#L139) `TODO: Update this ugly way of adding the inner shadow 'manually'`
- [engine/src/player-popups.cpp:418](engine/src/player-popups.cpp#L418) `TODO: This popup_closed is for the volume, not the rate`
- [engine/src/player-popups.cpp:480](engine/src/player-popups.cpp#L480) `TODO: Update this ugly way of adding the inner shadow 'manually'`
- [engine/src/processtable.cpp:115](engine/src/processtable.cpp#L115) `TODO - update processes to use OXTNameRef`
- [engine/src/segment.cpp:472](engine/src/segment.cpp#L472) `TODO: toggle the "reversed" flag on the block or is the encoding enough?`
- [engine/src/sha1.cpp:24](engine/src/sha1.cpp#L24) `TODO: can we do this in an endian-proof way?`
- [engine/src/socket_events-win32.cpp:118](engine/src/socket_events-win32.cpp#L118) `TODO - look in to this further:`
- [engine/src/srvcgi.cpp:1090](engine/src/srvcgi.cpp#L1090) `TODO: currently we assume that urlencoded form data is small enough to fit into memory,`
- [engine/src/stack.cpp:1616](engine/src/stack.cpp#L1616) `TODO[19681]: This can be removed when all engine messages are sent with`
- [engine/src/stack2.cpp:997](engine/src/stack2.cpp#L997) `COCOA-TODO: Make sure contained views also scroll (?)`
- [engine/src/stackcache.cpp:219](engine/src/stackcache.cpp#L219) `if defined(__ARM__) && 0 // TODO`
- [engine/src/stackcache.cpp:281](engine/src/stackcache.cpp#L281) `if defined(__ARM__) && 0 // TODO`
- [engine/src/stackfileformat.cpp:29](engine/src/stackfileformat.cpp#L29) `TODO: change this, and comparisons for version >= 7000 / 5500, etc`
- [engine/src/sysdefs.h:1350](engine/src/sysdefs.h#L1350) `TODO[C++11] OXTObject *object = nullptr;`
- [engine/src/sysdefs.h:1351](engine/src/sysdefs.h#L1351) `TODO[C++11] uint32_t part_id = 0;`
- [engine/src/sysdefs.h:1355](engine/src/sysdefs.h#L1355) `TODO[C++11] constexpr OXTObjectPtr() = default;`
- [engine/src/sysdefs.h:1357](engine/src/sysdefs.h#L1357) `TODO[C++11] constexpr`
- [engine/src/sysspec.cpp:1398](engine/src/sysspec.cpp#L1398) `TODO Change to OXTDataRef or change Shell to OXTStringRef`
- [engine/src/w32-ds-player.cpp:1545](engine/src/w32-ds-player.cpp#L1545) `TODO - implement offscreen property`
- [engine/src/w32-ds-player.cpp:1557](engine/src/w32-ds-player.cpp#L1557) `TODO - implement mirror property`
- [engine/src/w32-ds-player.cpp:1801](engine/src/w32-ds-player.cpp#L1801) `TODO - implement track switching support`
- [engine/src/w32-ds-player.cpp:1807](engine/src/w32-ds-player.cpp#L1807) `TODO - implement track switching support`
- [engine/src/w32-ds-player.cpp:1813](engine/src/w32-ds-player.cpp#L1813) `TODO - implement track switching support`
- [engine/src/w32-ds-player.cpp:1818](engine/src/w32-ds-player.cpp#L1818) `TODO - implement track switching support`
- [engine/src/w32-ds-player.cpp:2087](engine/src/w32-ds-player.cpp#L2087) `TODO implement offscreen rendering`
- [engine/src/w32-ds-player.cpp:2093](engine/src/w32-ds-player.cpp#L2093) `TODO implement offscreen rendering`
- [engine/src/w32-keyboard.cpp:592](engine/src/w32-keyboard.cpp#L592) `TODO: pay attention to the CS_INSERTCHAR and CS_NOMOVECARET flags`
- [engine/src/w32-screens.cpp:57](engine/src/w32-screens.cpp#L57) `TODO - determine the correct value on Win8.1 - this may depend on the display in question`
- [engine/src/w32-window.cpp:493](engine/src/w32-window.cpp#L493) `TODO - Windows 8 implementation will require getting the appropriate per-window value`
- [engine/src/w32-window.cpp:883](engine/src/w32-window.cpp#L883) `TODO - This section needs to be revised as using a hardcoded titlebar size will give the wrong results`
- [engine/src/w32color.cpp:106](engine/src/w32color.cpp#L106) `TODO - This isn't quite right, disable for now`
- [engine/src/w32stack.cpp:260](engine/src/w32stack.cpp#L260) `TODO - Windows 8.1 per-monitor DPI-awareness may require the update region be in logical coords`
- [engine/src/widget-events.cpp:212](engine/src/widget-events.cpp#L212) `WIDGET-TODO: Reinstate FocusEnter`
- [engine/src/widget-events.cpp:218](engine/src/widget-events.cpp#L218) `WIDGET-TODO: Reinstate FocusLeave`
- [engine/src/widget-events.cpp:252](engine/src/widget-events.cpp#L252) `WIDGET-TODO: Reinstate keyDown`
- [engine/src/widget-events.cpp:258](engine/src/widget-events.cpp#L258) `WIDGET-TODO: Reinstate keyUp`
- [engine/src/widget-events.cpp:792](engine/src/widget-events.cpp#L792) `WIDGET-TODO: Reinstate DragMove`
- [engine/src/widget-events.cpp:800](engine/src/widget-events.cpp#L800) `WIDGET-TODO: Reinstate DragEnter`
- [engine/src/widget-events.cpp:815](engine/src/widget-events.cpp#L815) `WIDGET-TODO: Reinstate DragLeave`
- [engine/src/widget-events.cpp:969](engine/src/widget-events.cpp#L969) `WIDGET-TODO: Reinstate keyDown`
- [engine/src/widget-events.cpp:975](engine/src/widget-events.cpp#L975) `WIDGET-TODO: Reinstate keyUp`
- [engine/src/widget-popup.cpp:374](engine/src/widget-popup.cpp#L374) `TODO - throw memory error`
- [engine/src/widget-popup.cpp:470](engine/src/widget-popup.cpp#L470) `TODO - throw error`
- [engine/src/widget-syntax.cpp:440](engine/src/widget-syntax.cpp#L440) `TODO - coordinate transform`
- [engine/src/widget-syntax.cpp:460](engine/src/widget-syntax.cpp#L460) `TODO - coordinate transforms`
- [engine/src/widget-syntax.cpp:478](engine/src/widget-syntax.cpp#L478) `TODO: Implement asynchronous version.`
- [engine/src/widget-syntax.cpp:490](engine/src/widget-syntax.cpp#L490) `TODO: Implement asynchronous version.`
- [engine/src/widget-syntax.cpp:580](engine/src/widget-syntax.cpp#L580) `TODO: implement`
- [engine/src/widget-syntax.cpp:864](engine/src/widget-syntax.cpp#L864) `TODO - throw error: no native layer`
- [engine/src/widget-syntax.cpp:878](engine/src/widget-syntax.cpp#L878) `TODO - throw error: no native layer`
- [engine/src/widget-syntax.cpp:902](engine/src/widget-syntax.cpp#L902) `TODO - throw error`

<a id="todo-libfoundation"></a>

### TODO: libfoundation (43)

- [libfoundation/include/foundation-locale.h:119](libfoundation/include/foundation-locale.h#L119) `TODO: explain the pattern syntax for number formatting`
- [libfoundation/include/foundation-span.h:51](libfoundation/include/foundation-span.h#L51) `TODO[C++14] Some of the constexpr methods in OXTSpan use assertions,`
- [libfoundation/include/foundation-span.h:98](libfoundation/include/foundation-span.h#L98) `TODO[C++14] Some compilers don't allow statements in`
- [libfoundation/include/foundation-span.h:126](libfoundation/include/foundation-span.h#L126) `TODO[C++14] Make these operators constexpr`
- [libfoundation/include/foundation-span.h:376](libfoundation/include/foundation-span.h#L376) `TODO[C++17] Remove when we have class and struct template type inference`
- [libfoundation/include/foundation-span.h:446](libfoundation/include/foundation-span.h#L446) `TODO[C++11] Enable this assertion once all our C++ compilers support it.`
- [libfoundation/include/foundation.h:805](libfoundation/include/foundation.h#L805) `TODO: re-write when we adopt C++11`
- [libfoundation/include/foundation.h:813](libfoundation/include/foundation.h#L813) `TODO: re-write when we adopt C++11`
- [libfoundation/src/foundation-array.cpp:1118](libfoundation/src/foundation-array.cpp#L1118) `if defined(__ARM__) && 0 // TODO`
- [libfoundation/src/foundation-bidi.cpp:401](libfoundation/src/foundation-bidi.cpp#L401) `TODO`
- [libfoundation/src/foundation-data.cpp:882](libfoundation/src/foundation-data.cpp#L882) `TODO: Shrink the buffer if its too big.`
- [libfoundation/src/foundation-foreign.cpp:971](libfoundation/src/foundation-foreign.cpp#L971) `TODO[C++17] Some of the fields in here are left empty, and`
- [libfoundation/src/foundation-foreign.cpp:1014](libfoundation/src/foundation-foreign.cpp#L1014) `TODO[C++17] We need to use the setup_optional() and`
- [libfoundation/src/foundation-hash.h:163](libfoundation/src/foundation-hash.h#L163) `TODO[C++11] Enable this assertion once all our C++ compilers support it.`
- [libfoundation/src/foundation-locale.cpp:118](libfoundation/src/foundation-locale.cpp#L118) `TODO: ability to cache multiple if it turns out these change frequently`
- [libfoundation/src/foundation-locale.cpp:122](libfoundation/src/foundation-locale.cpp#L122) `TODO: maybe a smarter way of caching pattern-based formatters to allow`
- [libfoundation/src/foundation-locale.cpp:464](libfoundation/src/foundation-locale.cpp#L464) `TODO: implement`
- [libfoundation/src/foundation-objc.mm:967](libfoundation/src/foundation-objc.mm#L967) `TODO: Check how things work with protocol class methods`
- [libfoundation/src/foundation-pickle.cpp:259](libfoundation/src/foundation-pickle.cpp#L259) `TODO: Implement record typeinfo reader.`
- [libfoundation/src/foundation-pickle.cpp:260](libfoundation/src/foundation-pickle.cpp#L260) `TODO: Implement error typeinfo reader.`
- [libfoundation/src/foundation-pickle.cpp:326](libfoundation/src/foundation-pickle.cpp#L326) `r_value = OXTValueRetain(kOXTZero); // TODO - this needs to be real zero`
- [libfoundation/src/foundation-pickle.cpp:330](libfoundation/src/foundation-pickle.cpp#L330) `r_value = OXTValueRetain(kOXTOne); // TODO - this needs to be real one`
- [libfoundation/src/foundation-pickle.cpp:334](libfoundation/src/foundation-pickle.cpp#L334) `r_value = OXTValueRetain(kOXTMinusOne); // TODO - this needs to be real minus one`
- [libfoundation/src/foundation-pickle.cpp:699](libfoundation/src/foundation-pickle.cpp#L699) `TODO: Write out record typeinfo.`
- [libfoundation/src/foundation-pickle.cpp:700](libfoundation/src/foundation-pickle.cpp#L700) `TODO: Write out error typeinfo.`
- [libfoundation/src/foundation-private.h:934](libfoundation/src/foundation-private.h#L934) `TODO[C++11] Obsolete this macro by using std::reverse from`
- [libfoundation/src/foundation-string.cpp:1825](libfoundation/src/foundation-string.cpp#L1825) `TODO[2017-03-29] This could be optimised by _not_ copying the`
- [libfoundation/src/foundation-string.cpp:4024](libfoundation/src/foundation-string.cpp#L4024) `TODO: Implement properly, based on properties of the needle string.`
- [libfoundation/src/foundation-string.cpp:6549](libfoundation/src/foundation-string.cpp#L6549) `TODO: Shrink the buffer if its too big.`
- [libfoundation/src/foundation-unicodechars.cpp:30](libfoundation/src/foundation-unicodechars.cpp#L30) `TODO: use ICU`
- [libfoundation/src/foundation-unicodechars.cpp:57](libfoundation/src/foundation-unicodechars.cpp#L57) `TODO: use ICU`
- [libfoundation/src/foundation-unicodechars.cpp:84](libfoundation/src/foundation-unicodechars.cpp#L84) `TODO: use ICU`
- [libfoundation/src/foundation-unicodechars.cpp:114](libfoundation/src/foundation-unicodechars.cpp#L114) `TODO: use ICU`
- [libfoundation/src/foundation-value.cpp:823](libfoundation/src/foundation-value.cpp#L823) `if defined(__ARM__) && 0 // TODO`
- [libfoundation/src/foundation-value.cpp:895](libfoundation/src/foundation-value.cpp#L895) `if defined(__ARM__) && 0 // TODO`
- [libfoundation/src/foundation-value.cpp:942](libfoundation/src/foundation-value.cpp#L942) `if defined(__ARM__) && 0 // TODO`
- [libfoundation/src/foundation-value.cpp:1122](libfoundation/src/foundation-value.cpp#L1122) `TODO: Shrink the table if necessary (?)`
- [libfoundation/src/system-library-linux.hpp:82](libfoundation/src/system-library-linux.hpp#L82) `TODO: Use dlerror`
- [libfoundation/src/system-library-posix.hpp:110](libfoundation/src/system-library-posix.hpp#L110) `TODO: Use dlerror`
- [libfoundation/src/system-library-w32.hpp:104](libfoundation/src/system-library-w32.hpp#L104) `TODO: Use GetLastError()`
- [libfoundation/src/system-library-w32.hpp:149](libfoundation/src/system-library-w32.hpp#L149) `TODO[2017-02-21]: Use last error`
- [libfoundation/src/system-library-w32.hpp:163](libfoundation/src/system-library-w32.hpp#L163) `TODO[20170221] Oh dear, the path is too long to fit into a UINDEX_MAX!?!`
- [libfoundation/test/test_system-library.cpp:160](libfoundation/test/test_system-library.cpp#L160) `TODO: Test error`

<a id="todo-revbrowser"></a>

### TODO: revbrowser (19)

- [revbrowser/src/cefbrowser.cpp:1087](revbrowser/src/cefbrowser.cpp#L1087) `TODO - Load error handling`
- [revbrowser/src/cefbrowser.cpp:1424](revbrowser/src/cefbrowser.cpp#L1424) `TODO - implement advanced event messages`
- [revbrowser/src/cefbrowser.cpp:1459](revbrowser/src/cefbrowser.cpp#L1459) `TODO - IMPLEMENT`
- [revbrowser/src/cefbrowser.cpp:1464](revbrowser/src/cefbrowser.cpp#L1464) `TODO - IMPLEMENT`
- [revbrowser/src/cefbrowser.cpp:1470](revbrowser/src/cefbrowser.cpp#L1470) `TODO - IMPLEMENT`
- [revbrowser/src/cefbrowser.cpp:1560](revbrowser/src/cefbrowser.cpp#L1560) `TODO - IMPLEMENT`
- [revbrowser/src/cefbrowser.cpp:1566](revbrowser/src/cefbrowser.cpp#L1566) `TODO - IMPLEMENT`
- [revbrowser/src/cefbrowser.cpp:1571](revbrowser/src/cefbrowser.cpp#L1571) `TODO - IMPLEMENT`
- [revbrowser/src/cefbrowser.cpp:1577](revbrowser/src/cefbrowser.cpp#L1577) `TODO - IMPLEMENT`
- [revbrowser/src/cefbrowser.cpp:1723](revbrowser/src/cefbrowser.cpp#L1723) `TODO - IMPLEMENT`
- [revbrowser/src/cefbrowser.cpp:1781](revbrowser/src/cefbrowser.cpp#L1781) `TODO - IMPLEMENT`
- [revbrowser/src/cefbrowser.cpp:1909](revbrowser/src/cefbrowser.cpp#L1909) `TODO - get result of search`
- [revbrowser/src/cefbrowser.cpp:1953](revbrowser/src/cefbrowser.cpp#L1953) `TODO - IMPLEMENT`
- [revbrowser/src/cefbrowser.cpp:1958](revbrowser/src/cefbrowser.cpp#L1958) `TODO - IMPLEMENT`
- [revbrowser/src/cefbrowser.cpp:1978](revbrowser/src/cefbrowser.cpp#L1978) `TODO - IMPLEMENT`
- [revbrowser/src/cefbrowser.cpp:1983](revbrowser/src/cefbrowser.cpp#L1983) `TODO - IMPLEMENT`
- [revbrowser/src/cefbrowser.cpp:1988](revbrowser/src/cefbrowser.cpp#L1988) `TODO - IMPLEMENT`
- [revbrowser/src/cefbrowser_lnx.cpp:264](revbrowser/src/cefbrowser_lnx.cpp#L264) `TODO - implement`
- [revbrowser/src/cefprocess.cpp:169](revbrowser/src/cefprocess.cpp#L169) `TODO - IMPLEMENT`

<a id="todo-toolchain"></a>

### TODO: toolchain (14)

- [toolchain/lc-compile-ffi-java/src/bind.g:178](toolchain/lc-compile-ffi-java/src/bind.g#L178) `todo - don't do this`
- [toolchain/lc-compile-ffi-java/src/check.g:127](toolchain/lc-compile-ffi-java/src/check.g#L127) `TODO`
- [toolchain/lc-compile-ffi-java/src/generate.g:588](toolchain/lc-compile-ffi-java/src/generate.g#L588) `TODO: Deal with variadic args`
- [toolchain/lc-compile-ffi-java/src/generate.g:621](toolchain/lc-compile-ffi-java/src/generate.g#L621) `TODO: Deal with variadic args`
- [toolchain/lc-compile-ffi-java/src/generate.g:716](toolchain/lc-compile-ffi-java/src/generate.g#L716) `TODO: Deal with variadic args`
- [toolchain/lc-compile-ffi-java/src/generate.g:1023](toolchain/lc-compile-ffi-java/src/generate.g#L1023) `TODO: use appropriate modifiers`
- [toolchain/lc-compile/src/check.g:225](toolchain/lc-compile/src/check.g#L225) `TODO`
- [toolchain/lc-compile/src/check.g:1695](toolchain/lc-compile/src/check.g#L1695) `TODO: Remove - we don't restrict types anymore - caveat coder!`
- [toolchain/lc-compile/src/emit.cpp:1335](toolchain/lc-compile/src/emit.cpp#L1335) `TODO: Sort out context`
- [toolchain/lc-compile/src/emit.cpp:1343](toolchain/lc-compile/src/emit.cpp#L1343) `TODO: Sort out iterate`
- [toolchain/lc-compile/src/emit.cpp:1351](toolchain/lc-compile/src/emit.cpp#L1351) `TODO: Sort out iterate`
- [toolchain/lc-compile/src/emit.cpp:1517](toolchain/lc-compile/src/emit.cpp#L1517) `TODO: Real / Integer types.`
- [toolchain/lc-compile/src/generate.g:1839](toolchain/lc-compile/src/generate.g#L1839) `TODO`
- [toolchain/lc-compile/src/syntax-gen.c:528](toolchain/lc-compile/src/syntax-gen.c#L528) `TODO: Check whether node is already a child of target.`

<a id="todo-ide"></a>

### TODO: ide (13)

- [ide/Documentation/html_viewer/js/bootstrap.js:1576](ide/Documentation/html_viewer/js/bootstrap.js#L1576) ``if (that.$element) { // TODO: Check whether guarding this code with this `if` is really necessary.``
- [ide/Toolset/libraries/revidelibrary.8.livecodescript:383](ide/Toolset/libraries/revidelibrary.8.livecodescript#L383) `TODO: there should be a more transparent way of ordering these`
- [ide/Toolset/libraries/revinitialisationlibrary.livecodescript:34](ide/Toolset/libraries/revinitialisationlibrary.livecodescript#L34) `TODO: Remove legacy message name`
- [ide/Toolset/libraries/revinitialisationlibrary.livecodescript:65](ide/Toolset/libraries/revinitialisationlibrary.livecodescript#L65) `TODO: Remove legacy message name`
- [ide/Toolset/libraries/revinitialisationlibrary.livecodescript:93](ide/Toolset/libraries/revinitialisationlibrary.livecodescript#L93) `TODO: Remove legacy message name`
- [ide/Toolset/palettes/dictionary/behaviors/revdictionarybehavior.livecodescript:8](ide/Toolset/palettes/dictionary/behaviors/revdictionarybehavior.livecodescript#L8) `*TODO* Tweak the CSS to rearrange things appropriately`
- [ide/Toolset/palettes/inspector/editors/com.livecode.pi.editorlist.behavior.livecodescript:129](ide/Toolset/palettes/inspector/editors/com.livecode.pi.editorlist.behavior.livecodescript#L129) `TODO: Use 'combine tValueArray with tDelimiter' once we add sorting option to combine`
- [ide/Toolset/palettes/inspector/revstandalonesettingsnew.livecodescript:167](ide/Toolset/palettes/inspector/revstandalonesettingsnew.livecodescript#L167) `TODO : Property profiles`
- [ide/Toolset/palettes/revdatagridlibrary/behaviorsdatagridbuttonbehavior.livecodescript:67](ide/Toolset/palettes/revdatagridlibrary/behaviorsdatagridbuttonbehavior.livecodescript#L67) `local sLockDrawing -- todo: add set/get. When locked we don't redraw when data is created, deleted, reordered or updated.`
- [ide/Toolset/palettes/revdatagridlibrary/behaviorsdatagridbuttonbehavior.livecodescript:2569](ide/Toolset/palettes/revdatagridlibrary/behaviorsdatagridbuttonbehavior.livecodescript#L2569) `todo: can we only perform actions if visible of scrollbar is different than pBoolean?`
- [ide/Toolset/palettes/revdatagridlibrary/behaviorsdatagridbuttonbehavior.livecodescript:6642](ide/Toolset/palettes/revdatagridlibrary/behaviorsdatagridbuttonbehavior.livecodescript#L6642) `todo: optimize so we don't toggle unless we need to`
- [ide/Toolset/palettes/script editor/behaviors/revseeditorbehavior.livecodescript:860](ide/Toolset/palettes/script%20editor/behaviors/revseeditorbehavior.livecodescript#L860) `TODO remove use of revAvailableHandlers here (quite invasive)`
- [ide/tests/_testrunner.livecodescript:319](ide/tests/_testrunner.livecodescript#L319) `TODO Can't get exit status from open process`

<a id="todo-tests"></a>

### TODO: tests (11)

- [tests/_compilertestrunner.livecodescript:183](tests/_compilertestrunner.livecodescript#L183) `TODO the marker position should come from the position`
- [tests/_testlib.livecodescript:879](tests/_testlib.livecodescript#L879) `TODO: make externals tests work in standalone test builder`
- [tests/lcb/stdlib/char.lcb:281](tests/lcb/stdlib/char.lcb#L281) `test diagnostic "TODO 'y' is not in 'xyz'"`
- [tests/lcb/stdlib/sort.lcb:42](tests/lcb/stdlib/sort.lcb#L42) `TODO allow generation of *any* codepoint`
- [tests/lcb/stdlib/string.lcb:96](tests/lcb/stdlib/string.lcb#L96) `test diagnostic "TODO case sensitivity options"`
- [tests/lcs/checkup/checkup.livecodescript:128](tests/lcs/checkup/checkup.livecodescript#L128) `"not ok - known # TODO later" & return & "# 241,9,1,TestOne" & return`
- [tests/lcs/docs/validate-dictionary.livecodescript:232](tests/lcs/docs/validate-dictionary.livecodescript#L232) `!TODO test associations are valid`
- [tests/lcs/docs/validate-dictionary.livecodescript:291](tests/lcs/docs/validate-dictionary.livecodescript#L291) `TODO this should not be necessary if we fix all these docs but baby steps!!!`
- [tests/lcs/docs/validate-dictionary.livecodescript:300](tests/lcs/docs/validate-dictionary.livecodescript#L300) `TODO this should not be necessary if we fix all these docs but baby steps!!!`
- [tests/lcs/docs/validate-dictionary.livecodescript:373](tests/lcs/docs/validate-dictionary.livecodescript#L373) `!TODO parse all summaries and descriptions etc`
- [tests/lcs/extensions/libraries/resourcestest/resourcestest.lcb:27](tests/lcs/extensions/libraries/resourcestest/resourcestest.lcb#L27) `TODO: once we have 'the contents of resource file' or similar,`

<a id="todo-libbrowser"></a>

### TODO: libbrowser (10)

- [libbrowser/src/libbrowser_android.cpp:605](libbrowser/src/libbrowser_android.cpp#L605) `TODO - implement (not needed when used with native layers)`
- [libbrowser/src/libbrowser_android.cpp:611](libbrowser/src/libbrowser_android.cpp#L611) `TODO - implement (not needed when used with native layers)`
- [libbrowser/src/libbrowser_cef.cpp:514](libbrowser/src/libbrowser_cef.cpp#L514) `TODO[Bug 19381] On Linux and Windows, the in-git-checkout`
- [libbrowser/src/libbrowser_cef.cpp:1403](libbrowser/src/libbrowser_cef.cpp#L1403) `TODO - Implement OnDownload callback`
- [libbrowser/src/libbrowser_cef.cpp:2225](libbrowser/src/libbrowser_cef.cpp#L2225) `TODO - IMPLEMENT`
- [libbrowser/src/libbrowser_cef_lnx.cpp:189](libbrowser/src/libbrowser_cef_lnx.cpp#L189) `TODO - implement`
- [libbrowser/src/libbrowser_cef_lnx.cpp:199](libbrowser/src/libbrowser_cef_lnx.cpp#L199) `TODO - implement`
- [libbrowser/src/libbrowser_cef_lnx.cpp:206](libbrowser/src/libbrowser_cef_lnx.cpp#L206) `TODO - implement`
- [libbrowser/src/libbrowser_cefprocess.cpp:169](libbrowser/src/libbrowser_cefprocess.cpp#L169) `TODO - IMPLEMENT`
- [libbrowser/src/libbrowser_osx_webview.mm:485](libbrowser/src/libbrowser_osx_webview.mm#L485) `TODO - obtain directly from mainFrame dataSource data`

<a id="todo-libgraphics"></a>

### TODO: libgraphics (9)

- [libgraphics/include/graphics.h:265](libgraphics/include/graphics.h#L265) `TODO[C++14] In C++11, aggregate initialisation of object types`
- [libgraphics/include/graphics.h:278](libgraphics/include/graphics.h#L278) `TODO[C++14] In C++11, aggregate initialisation of object types`
- [libgraphics/include/graphics.h:292](libgraphics/include/graphics.h#L292) `TODO[C++14] In C++11, aggregate initialisation of object types`
- [libgraphics/src/context.cpp:636](libgraphics/src/context.cpp#L636) `Todo: support rounded rect clip regions`
- [libgraphics/src/context.cpp:922](libgraphics/src/context.cpp#L922) `TODO: Handle sub-pixel case!`
- [libgraphics/src/graphics-internal.h:454](libgraphics/src/graphics-internal.h#L454) `TODO: Shift coordinate appropriately`
- [libgraphics/src/graphics-internal.h:460](libgraphics/src/graphics-internal.h#L460) `TODO: Shift coordinate appropriately`
- [libgraphics/src/lnxtext.cpp:590](libgraphics/src/lnxtext.cpp#L590) `TODO: RTL`
- [libgraphics/src/w32text.cpp:484](libgraphics/src/w32text.cpp#L484) `TODO: RTL`

<a id="todo-stack-scripts"></a>

### TODO: stack-scripts (8)

- [stack-scripts/ide/Documentation/Docs Helper.livecode.bst/scripts/stack_LibrarySubstack.livecodescript:88](stack-scripts/ide/Documentation/Docs%20Helper.livecode.bst/scripts/stack_LibrarySubstack.livecodescript#L88) `!TODO test associations are valid`
- [stack-scripts/ide/Documentation/Docs Helper.livecode.bst/scripts/stack_LibrarySubstack.livecodescript:145](stack-scripts/ide/Documentation/Docs%20Helper.livecode.bst/scripts/stack_LibrarySubstack.livecodescript#L145) `TODO this should not be necessary if we fix all these docs but baby steps!!!`
- [stack-scripts/ide/Documentation/Docs Helper.livecode.bst/scripts/stack_LibrarySubstack.livecodescript:154](stack-scripts/ide/Documentation/Docs%20Helper.livecode.bst/scripts/stack_LibrarySubstack.livecodescript#L154) `TODO this should not be necessary if we fix all these docs but baby steps!!!`
- [stack-scripts/ide/Documentation/Docs Helper.livecode.bst/scripts/stack_LibrarySubstack.livecodescript:217](stack-scripts/ide/Documentation/Docs%20Helper.livecode.bst/scripts/stack_LibrarySubstack.livecodescript#L217) `!TODO parse all summaries and descriptions etc`
- [stack-scripts/ide/Toolset/palettes/revCore.8.livecode.bst/scripts/stack_revDataViewControl_button_id_1003.livecodescript:2670](stack-scripts/ide/Toolset/palettes/revCore.8.livecode.bst/scripts/stack_revDataViewControl_button_id_1003.livecodescript#L2670) `TODO: [Optimization] When resizing for the first time we should look for auto hide scrollbars.`
- [stack-scripts/ide/Toolset/palettes/revCore.8.livecode.bst/scripts/stack_revDataViewControl_button_id_1003.livecodescript:3015](stack-scripts/ide/Toolset/palettes/revCore.8.livecode.bst/scripts/stack_revDataViewControl_button_id_1003.livecodescript#L3015) `TODO: Should this value be the average of the current content height?`
- [stack-scripts/ide/Toolset/palettes/revCore.8.livecode.bst/scripts/stack_revDataViewControl_button_id_1003.livecodescript:3773](stack-scripts/ide/Toolset/palettes/revCore.8.livecode.bst/scripts/stack_revDataViewControl_button_id_1003.livecodescript#L3773) `TODO: is this reliable? What if user renders view again? Will the cache update?`
- [stack-scripts/ide/Toolset/palettes/revpreferencesgui.rev.bst/scripts/stack_revPreferencesGUI.livecodescript:26](stack-scripts/ide/Toolset/palettes/revpreferencesgui.rev.bst/scripts/stack_revPreferencesGUI.livecodescript#L26) `TODO we need the screen the user has used the menubar on on mac not the screen the menubar is on`

<a id="todo-libscript"></a>

### TODO: libscript (7)

- [libscript/src/module-encoding.cpp:55](libscript/src/module-encoding.cpp#L55) `TODO: Move binary encode/decode to foundation`
- [libscript/src/module-encoding.cpp:62](libscript/src/module-encoding.cpp#L62) `TODO: Move binary encode/decode to foundation`
- [libscript/src/script-error.cpp:87](libscript/src/script-error.cpp#L87) `TODO: Add expected / provided argument counts.`
- [libscript/src/script-execute.cpp:489](libscript/src/script-execute.cpp#L489) `TODO: Split UnboxingConvert so that we don't resolve types twice.`
- [libscript/src/script-foreign-objc.cpp:406](libscript/src/script-foreign-objc.cpp#L406) `_Complex long double (TODO)`
- [libscript/src/script-foreign-objc.cpp:424](libscript/src/script-foreign-objc.cpp#L424) `TODO: Investigate structs containing long doubles`
- [libscript/src/script-private.h:872](libscript/src/script-private.h#L872) `TODO: Make this better for negative numbers.`

<a id="todo-tools"></a>

### TODO: tools (7)

- [tools/SymbolicatorScript.livecodescript:492](tools/SymbolicatorScript.livecodescript#L492) `TODO: disable echo for password`
- [tools/codebase-map/engine_layers.py:153](tools/codebase-map/engine_layers.py#L153) `seen, todo = {name}, [name]`
- [tools/codebase-map/engine_layers.py:154](tools/codebase-map/engine_layers.py#L154) `while todo:`
- [tools/codebase-map/engine_layers.py:155](tools/codebase-map/engine_layers.py#L155) `for other in uses[todo.pop()]:`
- [tools/codebase-map/engine_layers.py:158](tools/codebase-map/engine_layers.py#L158) `todo.append(other)`
- [tools/codebase-map/engine_layers.py:247](tools/codebase-map/engine_layers.py#L247) `if not re.match(r'^[A-Z"].*[a-z]\w* .*[.:)]( |$)', said) or re.match(r'^(Private |INTERNAL|TODO|[A-Z]{2}-\d{4}|(?:MC|OXT)\w+,)', said):`
- [tools/codebase-map/template.html:690](tools/codebase-map/template.html#L690) `function takes(i){const seen=new Set([i]),todo=[i];while(todo.length)for(const[j]of NEEDS[todo.pop()])if(!seen.has(j)){seen.add(j);todo.push(j)}return seen}`

<a id="todo-builder"></a>

### TODO: builder (5)

- [builder/builder_utilities.livecodescript:758](builder/builder_utilities.livecodescript#L758) `TODO Add YAMLToArray script-library so we can have more`
- [builder/docs_builder.livecodescript:157](builder/docs_builder.livecodescript#L157) `TODO: Work out why something empty is returned`
- [builder/package_compiler.livecodescript:127](builder/package_compiler.livecodescript#L127) `TODO: Normalize manifest by adding missing folders`
- [builder/package_compiler.livecodescript:168](builder/package_compiler.livecodescript#L168) `TODO: Make sure this resolves to the final 'base' file since we don't support`
- [builder/tools_builder.livecodescript:410](builder/tools_builder.livecodescript#L410) `TODO: Add the initialisation library and init libs in same way as normal standalone building`

<a id="todo-top-level"></a>

### TODO: (top level) (3)

- [Makefile:217](Makefile#L217) `TODO Replace with real rules`
- [common.gypi:30](common.gypi#L30) `TODO add windows msvc compiler and crt mode to platform id`
- [config.py:490](config.py#L490) `TODO [2017-04-11]: This should be 2017, but it is not`

<a id="todo-revxml"></a>

### TODO: revxml (3)

- [revxml/src/revxml.cpp:2527](revxml/src/revxml.cpp#L2527) `TODO !!!`
- [revxml/src/revxml.cpp:2530](revxml/src/revxml.cpp#L2530) `TODO !!!`
- [revxml/src/revxml.cpp:2533](revxml/src/revxml.cpp#L2533) `TODO !!!`

<a id="todo-prebuilt"></a>

### TODO: prebuilt (2)

- [prebuilt/fetch-libraries.sh:460](prebuilt/fetch-libraries.sh#L460) `TODO[2017-03-03] Our official architecture name (as used in`
- [prebuilt/fetch-libraries.sh:475](prebuilt/fetch-libraries.sh#L475) `TODO[2017-02-17] Monkey-patch in a "Fast" prebuilt`

<a id="todo-revdb"></a>

### TODO: revdb (2)

- [revdb/src/odbc_connection.cpp:440](revdb/src/odbc_connection.cpp#L440) `TODO: adjust this for putting data-at-execution into action.`
- [revdb/src/sqlite_cursor.cpp:312](revdb/src/sqlite_cursor.cpp#L312) `TODO: get column characteristics`

<a id="todo-extensions"></a>

### TODO: extensions (1)

- [extensions/script-libraries/drawing/drawing.livecodescript:2262](extensions/script-libraries/drawing/drawing.livecodescript#L2262) `TODO: Handle unit in an appropriate way.`

<a id="todo-lcidlc"></a>

### TODO: lcidlc (1)

- [lcidlc/src/Support.mm:4024](lcidlc/src/Support.mm#L4024) `TODO`

<a id="todo-revvideograbber"></a>

### TODO: revvideograbber (1)

- [revvideograbber/src/qtxcapture.mm:322](revvideograbber/src/qtxcapture.mm#L322) `TODO: Query for audio outputs!`
