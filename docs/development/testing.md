# How to test OXT-Beyond

> **Note:** This page comes from upstream LiveCode. In OXT-Beyond, CI
> runs the xTalk Script, xTalk Builder, compiler and parser test
> suites on Windows, macOS and Linux with `tools/ci/run_engine_tests.py`,
> which you can also run yourself, on Windows too; see
> [Engine tests](../../BUILDING.md#engine-tests).

Tests are small programs that check that a particular, specific function works correctly.  They are run automatically to check whether OXT-Beyond works properly.  They're really useful for ensuring that changes to one part of OXT-Beyond don't break other things!

The main OXT-Beyond engine repository contains the following sets of tests ("test suites"):

* **xTalk Script tests:** script-only stacks that are run using the OXT-Beyond standalone engine.  They test features of the xTalk Script language.
* **xTalk Builder tests:** LCB modules that are run using the **lc-run** tool.   They test features of the LCB core language and standard library.
* **xTalk Builder Compiler Frontend tests:** Fragments of LCB code which are run through the compiler and check that the compile succeeds, or emits the correct warnings or errors.
* **xTalk Script parser tests:** Fragments of LCS code which are run through the parser and check that the compile succeeds, or emits the correct warnings or errors.
* **C++ tests:** low-level tests written in C++ using [Google Test](https://github.com/google/googletest).  These perform low-level checks for things that can't be tested any other way.

## Running the Tests

This assumes that you've already got the OXT-Beyond source code and that you've successfully compiled it.  See the [build instructions](../../BUILDING.md) for more details.

### Running tests on Mac OS X and Linux

From the top directory of the livecode git repository working tree, run `make check`.  This will run all the test suites.

### Running tests on Windows

Open the `livecode.sln` solution file in Visual Studio, and build the "check" project.  This will run the C++-based tests.

There's not currently a convenient way to run the xTalk Script and xTalk Builder tests on Windows.

### Running tests on Emscripten

To run the C++ tests, run `make check-emscripten` from the top of the livecode git repository working tree.

To run the xTalk Script tests:

1) Run `tools/emscripten_testgen.sh`.  This generates an HTML5 standalone in the `_tests/emscripten` directory.

2) Open `_tests/emscripten/tests.html` in a web browser.

The tests are run automatically as the web page loads, and the TAP log
output is shown in the browser.

### Running tests on people's computers

Beyond Checkup is a stack that anybody can run in their own copy of OXT-Beyond: it runs about a third of the xTalk Script tests in engines without windows, does some checks and benchmarks of its own, and ends in a report that they can post on the forum. Only the files that [tools/checkup/tests.txt](../../tools/checkup/tests.txt) lists run there, and the list says what a test may not do to be on it. See [tools/checkup](../../tools/checkup/README.md).

## Writing Tests

If at all possible, please add tests whenever make a change to OXT-Beyond -- whether it's a feature added, a bug fixed, or a behaviour tweaked.

### xTalk Script

Script-only stack-based tests live in the `tests/lcs` directory and its subdirectories.

Each group of related tests lives in a suitably-named `.livecodescript` file.  For example, tests related to desktop clipboard integration are located in `tests/lcs/core/engine/clipboard.livecodescript`.  When you add a new script-only stack file, it'll get picked up by the test suite automatically; there's no need to add it to a list anywhere.

Each script-only stack contains a set of test commands, with names beginning with `Test`.  Each test command gets run in a fresh copy of OXT-Beyond.  A test command might look like:

````
on TestMyFeature
   -- Test actions and assertions go here
end TestMyFeature
````

Before running each test command, the test framework inserts a test library stack, called `TestLibrary`, into the backscripts.  This provides a set of useful utility handlers that can be used when writing test commands.  Currently, the following are available:

* `TestDiagnostic pMessage`: Write *pMessage* to the test log as a message.
* `TestAssert pDescription, pExpectTrue`: Make a test assertion.  The test is recorded as a failure if *pExpectTrue* is false.  *pDescription* should be a short string that describes the test (e.g. "clipboard is clear").
* `TestAssertIs pDescription, pActual, pExpected`: Assert that *pActual* is *pExpected* to the letter: "a" is not "A", "1" is not "1.0", and an accented letter written as one character is not the same letter written as two.  When they differ, the log shows both, with any character outside ASCII as its code point.
* `TestMakeFolder()`: A function that makes a new, empty folder in the temporary folder and returns its path.
* `TestRemoveFolder pFolder`: Remove a folder that `TestMakeFolder` made, with all that is in it.  Call it in the `TestTeardown` handler.
* `TestSkip pDescription, pReasonSkipped`: Record a test as having been skipped.  *pReasonSkipped* should be a short explanation of why the test was skipped (e.g. "not supported on Windows").
* `TestSkipIf pRequirement, pOptions`: Skip a test if the requirements 
are met. `pOptions` varies depending on the `pRequirement` enum (if no 
options are explicitly specified then no options are available for that
particular `pRequirement`. The following requirements are implemented:
   - `ide` - the IDE repo is available
   - `lcb` - LCB compilation supported
   - `docs` - the docs are available
   - `standalone` - the test is running in the standalone test runner
   - `securityPermissions` - Option `set` to skip if a test should not
   set the `securityPermissions`
   - `platform` - options are comma delimited platform strings
   - `processor` - options are comma delimited processor strings
   - `stack` - options are comma delimited stack names to test if they
   are available
   - `environment` - options are comma delimited environment strings
   - `clipboard` - access to the clipboard is available
   - `wait` - the `wait` command is available and works as expected
   - `security` - the security module is available
   - `write` - write access to the filesystem is available
   - `ui` - the test is running in a graphical environment (as opposed
   to the command line). A test that needs windows, a mouse or a
   keyboard says so with `TestSkipIfNot "ui"`, and not with words of its
   own: `tools/ci/run_engine_tests.py --xvfb` looks for this one, and
   runs the test again on a screen
   - `desktop` - the test is running on a desktop computer
   - `mobile` - the test is running on a mobile device
   - `external` - an external module can be loaded/used. Options are a
   comma delimited list of external module names
   - `database` - an database module can be loaded/used. Options are a
   comma delimited list of external module names
   - `jvm` - the Java Virtual Machine is available
   - `internet` - the internet can be reached (livecode.com and
   google.com looked up and connected to). `tools/ci/run_engine_tests.py`
   sets `OXT_TEST_NO_INTERNET` to `1` for the engines it starts when the
   computer cannot reach livecode.com, and these tests then skip
   themselves; without it, they run
* `TestSkipIfNot pRequirement, pOptions`: Skip a test if the 
requirements are not met. Requirements and options are the same as for 
`TestSkipIf`.
* `TestAssertBroken pDescription, pExpectTrue, pReasonBroken`: The same as `TestAssert`, but marking the test as "expected to fail".  *pReasonBroken* should be a short explanation of why the test is currently expected to fail; it should almost always be a reference to a bug report, e.g. "bug 54321".
* `TestAssertThrow pDescription, pHandlerName, pTarget, pExpectedError, pParam`: Assert that a given handler triggers the expected error message. *pHandlerName* is the name of the handler containing the script expected to cause an error; it is dispatched to *pTarget* with *pParam* as a parameter within a try/catch structure. *pExpectedError* is the expected script execution error name in the enumeration in engine/src/executionerrors.h - e.g. `"EE_PROPERTY_CANTSET"`.
* `TestAssertDoesNotThrow pDescription, pHandlerName, pTarget, pParam`: Assert that a given handler does not trigger any exceptions. *pHandlerName* is the name of the handler containing the script expected to cause an error; it is dispatched to *pTarget* with *pParam* as a parameter within a try/catch structure.
* `TestGetEngineRepositoryPath`: A function that returns the path to the main OXT-Beyond engine repository.
* `TestGetIDERepositoryPath`: A function that returns the path to the OXT-Beyond IDE repository.
* `TestLoadExtension pName`: Attempt to load the extension with name `pName`, eg `TestLoadExtension "json"` will load the JSON library extension.
* `TestLoadAllExtensions`: Attempt to load all available extensions.
* `TestRepeat pDesc, pHandler, pTarget, pTimeOut, pParamsArray`: Repeatedly check the result of a handler for a test. The test is recorded as a success if the result is ever true before the given time runs out, or a failure otherwise.
	- `pHandlerName` is the name of the handler which returns a result.
	- `pTarget` is the object to which `pHandlerName` should be dispatched.
	- `pTimeOut` is the amount of milliseconds to continue testing the result of the handler.
	- `pParamsArray` is an array of parameters, keyed by the 1-based index of the required parameter to be passed to the handler.
* `TestSendWaitingMessages pTimeOut`: Let every pending message through that is due, and those that they send in turn. Use it where a test needs what a message does: a `wait` lets messages through for its own length only, which can be too short on a busy machine. It gives up after *pTimeOut* milliseconds (30000 if it is empty).
* `TestAssertErrorDialog pDescription, pErrorCode`: Assert that this test triggers an errorDialog message with the given error.
* `TestIsInStandalone()`: Checks if the test is being run by the
standalone test runner.

Tests can have additional setup requirements before running, for example loading custom libraries. If the script test contains a handler called `TestSetup`, this will be run prior to running each test command. For example:
````
on TestSetup
   TestSkipIfNot "docs"
   -- All the tests in this script require access to the docs parser
   start using stack (TestGetEngineRepositoryPath() & slash & "ide-support" & slash & "revdocsparser.livecodescript")
end TestSetup
````

The `TestSetup` handler can indicate that a test should be skipped
*entirely* by returning a value that begins with the word "skip" or by
using the `TestSkipIf` or `TestSkipIfNot` commands. For example:

````
on TestSetup
   TestSkipIfNot "platform", "Win32"
   -- is the same as
   if the platform is not "Win32" then
      return "SKIP Feature is only supported on Windows"
   end if
end TestSetup
````


Tests may need to clean up temporary files or other resources after running.  If a script test contains a handler called `TestTeardown`, this will be run after running each test command -- even if the test failed.  N.b. `TestTeardown` won't be run if running the test command causes an engine crash.

Any new objects created on the test stack, `mainstacks`, `sockets`,
`open processes` and `open files` are automatically cleared after each
test and do not need to be included in the `TestTeardown` handler or
teardown included in the test. Other global properties and variables
should be reset in the test teardown. The test stack is deleted from
memory and reloaded for the next test if multiple tests are being run
within the same process as in the standalone test runner.

Crashes or uncaught errors from a test command cause the test to immediately fail.

### xTalk Builder

LCB tests live in the `tests/lcb` directory and its subdirectories.  There are currently two groups of tests:

* `tests/lcb/stdlib` contains tests that check that syntax and handlers in the LCB standard library work correctly.  Each of the `.lcb` files in that directory is named the same as the standard library that it tests.  For example, the `com.livecode.list` library is tested by `list.lcb`.
* `tests/lcb/vm` contains tests for the LCB bytecode interpreter and virtual machine works correctly.  Each of the `.lcb` files is named according to the VM feature that it tests.  For example, `dynamic-call.lcb` tests passing LCB handlers as callable handler objects.

Just like for the LCS tests described above, new `.lcb` files added to the test suite get detected, compiled and run automatically.

Each test module contains a set of `public handler` definitions, with names beginning with `Test`.  Each test command gets run in a fresh xTalk Builder environment.

The LCB standard library has built-in syntax for writing unit tests, provided by the `com.livecode.unittest` module.  For more information and example code, look up `com.livecode.unittest` in the xTalk Builder dictionary.

### xTalk Builder Compiler Frontend Tests

LCB compiler frontend tests live in the 'tests/lcb/compiler/frontend' directory and its subdirectories. Compiler test files all have the extension '.compilertest'.

Unlike LCB and LCS tests, the frontend compiler tests consist of fragments of LCB code which are fed to the compiler to check that it either succeeds, or emits the correct warnings or errors.

The compilertest files use directives beginning with '%' to describe how the different LCB code fragments should behave when passed through the compiler. A single compilertest file can contain as many code fragments to check as necessary. The syntax is as follows:

    CompilerTest
       : { Line, NEWLINE }

    Line
       : WHITESPACE+
       | '%%' ANYTHING_BUT_NEWLINE
       | Test

    Test
       : '%TEST' <Name: Identifier> NEWLINE
             { Code, NEWLINE }
         '%EXPECT' ('PASS' | 'FAIL' | 'SKIP') [ <Reason: String> ] NEWLINE
             { Assertion, NEWLINE }
         '%ENDTEST'

    Code
       : { ANYTHING_BUT_NEWLINE | '%{' <Position: Identifier> '}' }

    Assertion
       : '%ERROR' <Message: String> 'AT' <Position: Identifier>
       | '%WARNING' <Message: String> 'AT' <Position: Identifier>
       | '%SUCCESS'
       | '%NOWARNINGS'

Each %TEST clause indicates a separate test. Within the code fragments the '%{...}' clauses indicate named positions within the code which are used to check the position information provided for an error or a warning.

At least one assertion must be present, and you cannot have an %ERROR and %SUCCESS assertion present in the same test.

%SUCCESS asserts only that the compile succeeded, whatever warnings it printed. %NOWARNINGS asserts that it succeeded and printed no warning at all: use it to test the cases a warning's rule allows (for example, `tests/lcb/compiler/frontend/namespace.compilertest` holds that a digit in a namespace component, as in `html5`, draws no warning).

For each test present in the compilertest file, the code fragment is extracted, the positions of the '%{...}' references are noted and then references are removed. The resulting code is passed to lc-compile and its stderr output evaluated. The output is checked to ensure that each claimed assertion exists, and is in the correct position. When checking for assertion matches, the type (error or warning) must match, the position must match and the asserted string must be within the output message the compiler generates.

For example, to check whether the scope of variables within 'repeat forever' statements blocks is correct, you might use:

    %TEST RepeatForeverScope
    module compiler_test
    handler TestHandler()
      variable tOuterVariable
      repeat forever
        variable tInnerVariable
      end repeat
      put %{BEFORE_BADINNERVARIABLE}tInnerVariable into tOuterVariable
    end handler
    end module
    %EXPECT PASS
    %ERROR "Identifier 'tInnerVariable' not declared" AT BEFORE_BADINNERVARIABLE
    %ENDTEST

When compiled, lc-compile will emit an error on the 'put' line because tInnerVariable is not declared at that point. This matches the specified '%ERROR' assertion and so the test will pass (i.e. the compiler is correctly identifying the fact that tInnerVariable is not declared outside of the scope of the 'repeat forever' construct).

To help debug compiler tests, set the LCC_VERBOSE environment variable to 1 before running the compiler test. This will cause the compiler testrunner to emit diagnostic information, including the full output of the compile command which is being run.

### LiveCode Script Parser Tests

The syntax for LiveCode Script parser tests is the same as that of the 
LCB compiler frontent tests above. LCS parser test files all have the 
extension '.parsertest'.

Expected errors are referred to by their name in the parse errors 
enumeration. For example the following tests the variable shadowing 
parse error "local: name shadows another variable or constant":

	%TEST ShadowVariable
	local sVar
	local %{BEFORE_SHADOW}sVar
	%EXPECT PASS
	%ERROR PE_LOCAL_SHADOW AT BEFORE_SHADOW
	%ENDTEST

The directive `%SET` can be used to specify the value of global properties
used when running the test. In particular, it can be used to set the 
value of the `explicitvariables` property. If the `explicitvariables` 
property is not set then the test will be run with it set to `true` and 
to `false`, and the test will fail if the result differs. For example:

	%TEST CommentedContinuation
	on compiler_test
	-- comment \
 	with%{SYNTAX} continuation character
	end compiler_test
	%EXPECT PASS
	%ERROR PE_EXPRESSION_NOTLITERAL AT SYNTAX
	%ENDTEST

will fail with "error: test ambiguity with explicit vars".

	%TEST CommentedContinuationExplicit
	%SET explicitvariables true
	on compiler_test
	-- comment \
	with %{SYNTAX}continuation character
	end compiler_test
	%EXPECT PASS
	%ERROR PE_EXPRESSION_NOTLITERAL AT SYNTAX
	%ENDTEST

will succeed.

### C++ tests with Google Test

In general, C++ tests should only be used for things that cannot be tested any other way.

Each test is a `.cpp` file added to the `test` directory for the program or library to be tested.  At the moment, the C++ test sets are available for **libcpptest**, **libfoundation** and **engine**.

When you add a new C++ test source file, you need to add it to the target's corresponding `module_test_sources` gyp variable.  These are currently set in the top-level `.gyp` file for each project, except for the engine, for which you should edit the `engine_test_source_files` variable in `engine/engine-sources.gypi`. A test of the script language alone goes into `engine_language_test_source_files` there: the program `test-kernel-language` builds it without the rest of the engine, and `test-kernel-server` with it ([script-pipeline.md](script-pipeline.md#what-its-files-may-include)). One that calls OpenSSL goes into `module_test_sources` of `engine/kernel-server.gyp`: the server engine has all of OpenSSL in it, the other kinds load only what the engine calls.

A test leaves nothing behind that the next one could trip over, so that they pass in any order: `./test-kernel-standalone --gtest_shuffle` runs them in one, and prints its number (`--gtest_random_seed=`), with which it comes again. What a test starts (the names of messages, `X_initialize_names()`, or the engine's timer), it ends.

For more information on writing C++ tests with Google Test, please consult the [Google Test documentation](https://github.com/google/googletest/blob/master/googletest/docs/Documentation.md).

## Memory errors

A use of freed memory, or a read or write past a buffer, need not crash, so the test that reaches it can pass while the engine is wrong. These checks look for such errors:

- **valgrind's memcheck** runs part of the script tests in the Linux build (`tools/ci/memcheck_tests.py`, the "Memory check (valgrind)" step of `.github/workflows/build-linux.yml`), and all of them every night (`.github/workflows/memcheck.yml`). It is the only one of these that sees the use of a value that was never set. See [memcheck](#memcheck).
- **AddressSanitizer**: every night, `.github/workflows/asan.yml` builds the standalone, server, development and installer's engines, the compiler of extensions and the revdb, dbsqlite, revxml, revzip, revpdfprinter and mergJSON externals with ASan and runs the LiveCode Script and extension tests on them, those that need a screen too, the IDE's own tests, and the C++ tests of the standalone engine. A report ends the engine, so its test fails, and `tools/ci/asan_reports.py` lists the reports by kind. ASan also checks that memory is freed with the function that made it (`free` for `malloc`, `delete[]` for `new[]`).
- **UndefinedBehaviorSanitizer**: the same run does all this once more in a job of its own, on an engine built with UBSan. It finds what C++ leaves open: a number too big for its type, a cast to a type that the number does not fit in, a null pointer where the C library wants none. Such code can work on one processor and not on another, or until the next compiler. See [UndefinedBehaviorSanitizer](#undefinedbehaviorsanitizer).
- **Fuzzing**: every night, `tools/ci/fuzz_import.py` opens damaged HyperCard stacks and pictures (`.github/workflows/fuzz.yml`), and `tools/ci/fuzz_script.py` gives the script compiler damaged scripts, in the engine with ASan (`.github/workflows/asan.yml`).
- **Random programs**: the same run gives the ASan engine programs that `tools/ci/random_programs.py` makes at random: what no test has thought of. See [Random programs](#random-programs).

### memcheck

On Linux, with valgrind and Xvfb installed, `tools/ci/memcheck_tests.py` runs tests under memcheck on any build. It takes a file of `tests/lcs`, one test of it, or a folder:

    python3 tools/ci/memcheck_tests.py --bin linux-x86_64-bin core/interface/delete.livecodescript:TestDeleteGroupOfTarget
    python3 tools/ci/memcheck_tests.py --bin linux-x86_64-bin --jobs 4 --together 25 --xvfb core/field/ core/graphics/

The parser's tests are files there too (`parser/define.parsertest`), and the names of the extensions' own begin with `ext:` (`ext:script-libraries/worker/tests/worker.livecodescript`). `./` is all of `tests/lcs`, and `ext:./` all of the extensions'. All of them take an hour and a quarter with four processors. `--together 25` runs up to 25 tests of a file in one engine, which saves most of the time, as an engine takes about five seconds to start. `--xvfb` runs the tests that need windows too.

A test fails when memcheck reports anything at all, even when the test itself passes. The report says where the memory was used, and where it was freed or left without a value.

What is known not to be a fault is written down with its reason: the mistakes of valgrind and of the system's libraries in `tools/ci/memcheck.supp`, the tests that cannot run under memcheck in `NOT_UNDER_MEMCHECK` of `memcheck_tests.py`, and in its `BY_TIME` those that only pass in an engine that is not twenty times slower. A test of that last list still fails when there is a report. `--without` leaves out a slow file of a folder.

While the engine runs under memcheck, or is built with ASan, it does not keep freed values and handler frames for the next ones (`OXTMemoryIsWatched` in `libfoundation/include/foundation.h`). Otherwise it does, and a use of one that was freed would not be seen.

### AddressSanitizer

To run the tests on an ASan engine on Linux, configure as for any build, then build the standalone engine and those externals with ASan, from the checkout:

    F="-fsanitize=address -fno-omit-frame-pointer --param asan-instrument-allocas=0"
    ASAN_OPTIONS=detect_leaks=0:detect_stack_use_after_return=0 \
      make -C build-linux-x86_64/livecode standalone external-revdb dbsqlite external-revxml external-revzip \
      external-revpdfprinter external-mergjson BUILDTYPE=Release CFLAGS="$F" CXXFLAGS="$F" LDFLAGS=-fsanitize=address LDFLAGS.host=-fsanitize=address

Copy `standalone-community`, `revdb.so`, `dbsqlite.so`, `revxml.so`, `revzip.so`, `revpdfprinter.so` and `mergJSON.so` from `build-linux-x86_64/livecode/out/Release` into the bin folder of a build (`linux-x86_64-bin`). Copy them, rather than link them: the engine looks for its externals and extensions beside its own file. Then run the tests:

    ASAN_OPTIONS=detect_leaks=0:detect_stack_use_after_return=0:allocator_may_return_null=1:verify_asan_link_order=0:log_path=/tmp/asan/asan \
      python3 tools/ci/run_engine_tests.py --bin linux-x86_64-bin --suite lcs --suite ext --xvfb --timeout 900
    python3 tools/ci/asan_reports.py /tmp/asan

For the IDE's own tests, build `development` in the same way too, and copy `LiveCode-Community` with the others. With the same `ASAN_OPTIONS`, run:

    python3 tools/ci/run_engine_tests.py --bin linux-x86_64-bin --suite ide --baseline tools/ci/ide-tests-baseline.txt --timeout 2400

For the C++ tests and the damaged scripts, build `test-kernel-standalone` in the same way too. The tests run with the `ASAN_OPTIONS` above, in the program's own folder:

    cd build-linux-x86_64/livecode/out/Release && ./test-kernel-standalone

The damaged scripts:

    python3 tools/ci/fuzz_script.py build-linux-x86_64/livecode/out/Release/test-kernel-standalone --minutes 5 --jobs 4

And for the random programs, which need no options (the tool sets them):

    python3 tools/ci/random_programs.py linux-x86_64-bin/standalone-community --minutes 5
    python3 tools/ci/random_programs.py linux-x86_64-bin/standalone-community --minutes 5 --kind objects --xvfb

What each option is for:

| Option | Why the engine needs it |
| --- | --- |
| `--param asan-instrument-allocas=0` (GCC) | libffi calls a foreign handler on a stack it takes with `alloca`. With that `alloca` checked, the handler's locals lie in its red zone, and ASan reports every write to them. |
| `detect_stack_use_after_return=0` | The engine measures how deep it has recursed by the addresses of its locals, which this check moves off the stack. Every handler would then end with a recursion error. |
| `allocator_may_return_null=1` | A HyperCard import test gives an engine less memory than a picture needs. The engine must see the allocation fail, rather than ASan ending it. |
| `verify_asan_link_order=0` | The crash-exit tests preload a library into the engines they start. |
| `detect_leaks=0` | The engine does not free everything when it quits. |

### UndefinedBehaviorSanitizer

An engine with UBSan is built and run in the same way, with other flags. (Not both in one build: GCC's two runtimes share a log file badly, and reports are lost.)

    F="-fsanitize=undefined -fsanitize=float-cast-overflow -fno-sanitize=vptr -fno-omit-frame-pointer"
    make -C build-linux-x86_64/livecode standalone external-revdb dbsqlite external-revxml external-revzip \
      external-revpdfprinter external-mergjson BUILDTYPE=Release CFLAGS="$F" CXXFLAGS="$F" LDFLAGS=-fsanitize=undefined LDFLAGS.host=-fsanitize=undefined

Copy the same files into the bin folder of a build, then:

    UBSAN_OPTIONS=print_stacktrace=1:log_path=/tmp/ubsan/ubsan ASAN_OPTIONS=detect_leaks=0 \
      python3 tools/ci/run_engine_tests.py --bin linux-x86_64-bin --suite lcs --suite ext --xvfb --timeout 900
    python3 tools/ci/asan_reports.py /tmp/ubsan

(`ASAN_OPTIONS` tells the tests that the engine takes more of the stack than others, as it does for ASan.) The engine goes on after a report, so a test that has one passes, and only the last command shows it. A report names the line, what it did, and who called it. The C++ tests, the IDE's tests, the damaged scripts and the random programs work as above, with this `UBSAN_OPTIONS` for the first two.

There is no list of reports to pass over: each one is repaired. What to do with the common ones:

| Report | What to do |
| --- | --- |
| *N* is outside the range of representable values of type *T* | A number with a fraction is made an integer that it does not fit in. `OXTRealToInteger<T>` (`libfoundation/include/foundation.h`) gives what such a cast always gave on each system (they differ), but says so in C++, so no compiler can make something else of it. |
| signed integer overflow, left shift of a negative value | Count in an unsigned type, or in a wider one, and cast back; or multiply. |
| null pointer passed as an argument that is declared to never be null | Mostly no bytes at all are copied, from nowhere. `OXTMemoryCopy`, `OXTMemoryMove`, `OXTMemoryClear` and `OXTMemoryEqual` may be given this, `memcpy` and its like may not. |
| load of value *N*, which is not a valid value for type *enum* | The type holds numbers that it has no name for. Give the enum the integer type that it is kept in (`enum Name : int`), if it must be so. |

The flags: `-fsanitize=float-cast-overflow` is not in `-fsanitize=undefined`, and finds the first of these. `-fno-sanitize=vptr` leaves out a check that needs RTTI, which the engine is built without.

Clang's sanitizer finds all this and looks for more. In January 2027 all tests ran on an engine built with Clang 18 as well. It found places that were counted from a null pointer, and enums that hold what an external gives them (repaired), and some 450 kinds of calls of a function through a pointer to another type of function (`-fsanitize=function`), nearly all from the table of properties in `exec-property.cpp`. Those are left as they are: the types differ only in what a pointer points to, and no processor passes such pointers in different ways, nor does the web engine.

Neither of the two sees memory that is written as one type and read as another, which C++ does not allow either. The engine does that in many places (a list whose first node is written through a pointer to the base of its class, or an enum that is filled in as a number), as the compiler that it was made with never went by it. So all of the builds tell theirs not to: `-fno-strict-aliasing` for Linux, Android and the web, and the same for the Mac. `tools/ci/tests/test_strict_aliasing.py` holds them to it.

## Random programs

`tools/ci/random_programs.py` makes programs of the script language at random, and runs them in an engine. Programs of the kind `language` change the values of variables with all that the language has for it. Those of the kind `behaviors` change objects and their behaviors in the middle of their handlers. Those of the kind `files` open, read, write, rename and delete a few files and folders in every order, each in a folder of its own. Those of the kind `pictures` bring a few pictures in the formats that the engine reads, most of them damaged, put them into images, turn, crop and resize these, export them, and show them in fields, buttons and graphics. Those of the kind `objects` change groups, fields, pictures, menus and windows in all the ways that the language has for them, also in handlers and in the middle of other statements, and then tell what is in the stacks, draw it, save it and open it again. A program that ends the engine, or that does not end, is a finding.

With `--against` it gives the same programs to a second engine and also names each one that gives something else there. Do this for every change to the script language, with the engine from before your change, and with that of the newest release. It takes seconds:

    python3 tools/ci/random_programs.py linux-x86_64-bin/standalone-community --against OLD/standalone-community --programs 5000
    python3 tools/ci/random_programs.py linux-x86_64-bin/standalone-community --against OLD/standalone-community --programs 2000 --kind behaviors
    python3 tools/ci/random_programs.py linux-x86_64-bin/standalone-community --against OLD/standalone-community --programs 5000 --kind files
    python3 tools/ci/random_programs.py linux-x86_64-bin/standalone-community --against OLD/standalone-community --programs 2000 --kind pictures

And for every change to objects:

    python3 tools/ci/random_programs.py linux-x86_64-bin/standalone-community --against OLD/standalone-community --programs 5000 --kind objects

The engine has no windows here. On Linux with Xvfb installed, `--xvfb` gives it a screen, and menus and windows open there.

What is found is made as short as it can be, and written to the folder `random-programs-findings`, with what each engine gave. That can take a while for a program that does not end, so each finding is also printed at once with its seed and number, and it is made shorter for ten minutes at most (`--shorten-minutes`). Each run prints its seed. The same seed makes the same programs, and `--only SEED:NUMBER` runs one of them again.

A new function or command of the language goes into `tools/ci/random_language.py`, in the list for the kind of value that it gives. One that is about files goes into `tools/ci/random_files.py`. Every name there has to stay inside the program's own folder, as a program deletes and overwrites what it has a name for. What can be done with an image goes into `tools/ci/random_pictures.py`. So does a picture of a new format, as small as it can be: a program brings its pictures with it, and a hundred programs take a second. A new command, property or message of objects goes into the tables of `tools/ci/random_objects.py`.

## Other tests

The lc-run program has some basic smoke tests for its command-line
interface and start-up process.  You can find them in
`tests/_lcruntests.livecodescript`, with support files in
`tests/lc-run/`.  lc-run is used to run the LiveCode Builder tests
mentioned above; only add to the smoke tests for things that *can't*
be tested by writing a "normal" LiveCode Builder test.
