/*                                                                     -*-c++-*-
Copyright (C) 2015-2016 LiveCode Ltd.

This file is part of LiveCode.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

/* Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
   (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
   Seth Morrow (2026); its Git history and CHANGELOG.md say what changed. */

#include <foundation.h>
#include <foundation-system.h>
#include <foundation-auto.h>
#include <libscript/script.h>
#include <libscript/script-auto.h>

#if defined(__WINDOWS__)
#	include <windows.h>
#endif

/* Possible exit statuses used by lc-run */
enum {
	kOXTRunExitStatusSuccess = 0,
	kOXTRunExitStatusStartup = 124,
	kOXTRunExitStatusBadArgs = 125,
	kOXTRunExitStatusUncaughtError = 126,
};

struct OXTRunConfiguration
{
	OXTStringRef m_filename;
	OXTNameRef m_handler;
	OXTProperListRef m_load_filenames;
	bool m_list_handlers;
};

static void OXTRunUsage (int p_exit_status) ATTRIBUTE_NORETURN;
static void OXTRunStartupError (OXTStringRef p_stage) ATTRIBUTE_NORETURN;
static void OXTRunHandlerError (void) ATTRIBUTE_NORETURN;
static void OXTRunBadOptionError (OXTStringRef p_arg) ATTRIBUTE_NORETURN;
static void OXTRunBadOptionArgError (OXTStringRef p_option, OXTStringRef p_optarg) ATTRIBUTE_NORETURN;
static void OXTRunPrintMessage (FILE *p_stream, OXTStringRef p_message);


/* ----------------------------------------------------------------
 * Error helper functions
 * ---------------------------------------------------------------- */

/* Print a message if no arguments are provided */
static void
OXTRunUsage (int p_exit_status)
{
	fprintf (stderr,
"Usage: lc-run [OPTIONS] [--] LCMFILE [ARGS ...]\n"
"\n"
"Run a compiled Livecode Builder bytecode file.\n"
"\n"
"Options:\n"
"  -l, --load LCMLIB    Load an additional bytecode file.\n"
"  -H, --handler NAME   Specify name of handler to run.\n"
"      --list-handlers  List possible entry points in LCMFILE and exit.\n"
"  -h, --help           Print this message.\n"
"  --                   Treat next argument as bytecode filename.\n"
"\n"
"Any ARGS are available in \"the command arguments\".\n"
"\n"
"Report bugs to <https://github.com/SethMorrowSoftware/OpenXTalk-Beyond/issues>\n"
	         );
	exit (p_exit_status);
}

/* Print an error message if an error occurs while starting the
 * LiveCode runtime */
static void
OXTRunStartupError (OXTStringRef p_stage)
{
	OXTAutoStringRef t_message, t_reason;
	OXTErrorRef t_error;

	if (OXTErrorCatch (t_error))
		t_reason = OXTErrorGetMessage (t_error);
	else
		t_reason = OXTSTR("Unknown error");

	OXTMust(OXTStringFormat (&t_message, "ERROR[%@]: %@\n",
	                        p_stage, *t_reason));

	OXTRunPrintMessage (stderr, *t_message);
	exit (kOXTRunExitStatusStartup);
}

/* Print an error message if an uncaught error occurs in the LiveCode
 * handler */
static void
OXTRunHandlerError (void)
{
	OXTAutoStringRef t_message, t_reason;
	OXTErrorRef t_error;

	if (OXTErrorCatch (t_error))
	{
		t_reason = OXTErrorGetMessage (t_error);

		/* Print stack trace */
		uindex_t t_num_frames = OXTErrorGetDepth (t_error);
		for (uindex_t t_depth = 0; t_depth < t_num_frames; ++t_depth)
		{
			OXTAutoStringRef t_frame;
			OXTMust(OXTStringFormat (&t_frame,
			                        "#%u\tat %@:%u:%u\n",
			                        t_depth,
			                        OXTErrorGetTargetAtLevel (t_error, t_depth),
			                        OXTErrorGetRowAtLevel (t_error, t_depth),
			                        OXTErrorGetColumnAtLevel (t_error, t_depth)));
			OXTRunPrintMessage (stderr, *t_frame);
		}
	}
	else
	{
		t_reason = OXTSTR("Unknown error");
	}

	OXTMust(OXTStringFormat (&t_message,
	                        "ERROR: Uncaught error: %@\n",
	                        *t_reason));

	OXTRunPrintMessage (stderr, *t_message);
	exit (kOXTRunExitStatusUncaughtError);
}

/* Print an error message due to an unrecognised command-line
 * option */
static void
OXTRunBadOptionError (OXTStringRef p_arg)
{
	OXTAutoStringRef t_message;
	OXTMust(OXTStringFormat (&t_message,
	                        "ERROR: Unknown option '%@'\n\n",
	                        p_arg));

	OXTRunPrintMessage (stderr, *t_message);
	OXTRunUsage (kOXTRunExitStatusBadArgs);
}

static void
OXTRunBadOptionArgError (OXTStringRef p_option,
                        OXTStringRef p_optarg)
{
	OXTAutoStringRef t_message;
	if (NULL == p_optarg)
		OXTMust(OXTStringFormat (&t_message, "ERROR: Missing argument for option '%@'\n\n", p_option));
	else
		OXTMust(OXTStringFormat (&t_message, "ERROR: Bad argument '%@' for option '%@'\n\n", p_optarg, p_option));

	OXTRunPrintMessage (stderr, *t_message);
	OXTRunUsage (kOXTRunExitStatusBadArgs);
}

static void
OXTRunPrintMessage (FILE *p_stream,
                   OXTStringRef p_message)
{
	OXTAssert (p_stream);
	OXTAssert (p_message);

#if defined(__WINDOWS__)
	OXTAutoStringRefAsCString t_sys;
#else
	OXTAutoStringRefAsSysString t_sys;
#endif
	if (t_sys.Lock (p_message))
	{
		fprintf (p_stream, "%s", *t_sys);
		return;
	}

	/* (The system's encoding may lack a character of it. UTF-8 has them all.) */
	OXTAutoStringRefAsUTF8String t_utf8;
	if (t_utf8.Lock (p_message))
		fprintf (p_stream, "%s", *t_utf8);
}

/* ----------------------------------------------------------------
 * Command-line argument processing
 * ---------------------------------------------------------------- */

#define OXT_RUN_STRING_EQUAL(s,c) \
	(OXTStringIsEqualToCString ((s),(c),kOXTStringOptionCompareExact))

/* Some extremely basic command-line argument processing.  This takes
 * a command-line argument and transforms it to a path in the LiveCode
 * internal format (i.e. "/" as separator).
 *
 * FIXME This is currently very basic.  For correctness, it should
 * make the path absolute and then canonicalize it (by removing
 * multiple separators, ".." and "."  elements, and generating an
 * error if invalid path characters are found). */
static bool
OXTRunParseCommandLineFilename (OXTStringRef p_arg,
                               OXTStringRef & r_filename)
{
#if defined (__WINDOWS__)
	/* On Windows, simply turn all backslashes to slashes and hope that the
	 * result is sensible. */
	OXTAutoStringRef t_filename;
	return
		OXTStringMutableCopy (p_arg, &t_filename) &&
		OXTStringFindAndReplaceChar (*t_filename, '\\', '/',
		                            kOXTStringOptionCompareExact) &&
		OXTStringCopy (*t_filename, r_filename);
#else
	return OXTStringCopy (p_arg, r_filename);
#endif
}

static bool
OXTRunParseCommandLine (int argc,
                       const char *argv[],
                       OXTRunConfiguration & x_config)
{
#if defined(__WINDOWS__)
	if (!OXTSCommandLineCaptureWindows())
		return false;
#else
	if (!OXTSCommandLineCapture (argc, argv))
		return false;
#endif

	bool t_have_filename = false;
	bool t_accept_options = true;
	OXTAutoStringRef t_filename;
	OXTAutoProperListRef t_raw_args, t_args;

	if (!OXTProperListCreateMutable (&t_args))
		return false;

	if (!OXTSCommandLineGetArguments (&t_raw_args))
		return false;

	/* FIXME Once we have "real" command line arguments, process them
	 * in this loop. */
	uindex_t t_num_args = OXTProperListGetLength (*t_raw_args);
	for (uindex_t t_arg_idx = 0; t_arg_idx < t_num_args; ++t_arg_idx)
	{
		OXTValueRef t_arg_val, t_argopt_val;
		OXTStringRef t_arg, t_argopt;

		t_arg_val = OXTProperListFetchElementAtIndex (*t_raw_args, t_arg_idx);
		OXTAssert (OXTTypeInfoConforms (OXTValueGetTypeInfo (t_arg_val),
		                              kOXTStringTypeInfo));
		t_arg = (OXTStringRef) t_arg_val;

		/* If there's an argument after the current one, fetch it as a possible
		 * option value. */
		uindex_t t_argopt_idx = t_arg_idx + 1;
		if (t_argopt_idx < t_num_args)
		{
			t_argopt_val = OXTProperListFetchElementAtIndex (*t_raw_args,
			                                                t_argopt_idx);
			OXTAssert (OXTTypeInfoConforms (OXTValueGetTypeInfo (t_argopt_val),
			                              kOXTStringTypeInfo));
			t_argopt = (OXTStringRef) t_argopt_val;
		}
		else
		{
			t_argopt = NULL;
		}

		if (t_accept_options)
		{
			if (OXT_RUN_STRING_EQUAL (t_arg, "--help") ||
			    OXT_RUN_STRING_EQUAL (t_arg, "-h"))
			{
				/* Print help message */
				OXTRunUsage (kOXTRunExitStatusSuccess);
			}

			if (OXT_RUN_STRING_EQUAL (t_arg, "--handler") ||
			    OXT_RUN_STRING_EQUAL (t_arg, "-H"))
			{
				if (NULL == t_argopt)
					OXTRunBadOptionArgError (t_arg, t_argopt);

				++t_arg_idx; /* Consume option argument */

				/* Set top-level handler */
				OXTNewAutoNameRef t_handler_name;
				if (!OXTNameCreate (t_argopt, &t_handler_name))
					return false;

				OXTValueAssign (x_config.m_handler, *t_handler_name);
				continue;
			}

			if (OXT_RUN_STRING_EQUAL (t_arg, "--load") ||
			    OXT_RUN_STRING_EQUAL (t_arg, "-l"))
			{
				if (NULL == t_argopt)
					OXTRunBadOptionArgError (t_arg, t_argopt);

				++t_arg_idx; /* Consume option argument */

				/* Convert argument to filename */
				OXTAutoStringRef t_load_path;
				if (!OXTRunParseCommandLineFilename (t_argopt, &t_load_path))
					return false;

				/* Add to load list */
				if (!OXTProperListPushElementOntoFront (x_config.m_load_filenames,
				                                       *t_load_path))
					return false;
				continue;
			}

			if (OXT_RUN_STRING_EQUAL (t_arg, "--list-handlers"))
			{
				x_config.m_list_handlers = true;
				continue;
			}

			if (OXT_RUN_STRING_EQUAL (t_arg, "--"))
			{
				/* No more options */
				t_accept_options = false;
				continue;
			}

			if (OXTStringBeginsWithCString (t_arg, (const char_t *) "-",
			                               kOXTStringOptionCompareExact))
			{
				/* Don't accept any unrecognised options */
				OXTRunBadOptionError (t_arg);
			}
		}

		/* If we haven't got a filename yet, this argument must be it.
		 * Otherwise, queue any remaining arguments to pass as "the
		 * command arguments". */
		if (!t_have_filename)
		{
			if (!OXTRunParseCommandLineFilename (t_arg, &t_filename))
				return false;

			t_have_filename = true;
			t_accept_options = false;
		}
		else
		{
			if (!OXTProperListPushElementOntoBack (*t_args, t_arg_val))
				return false;
		}
	}

	/* Check that we found a bytecode filename */
	if (!t_have_filename)
	{
		fprintf(stderr, "ERROR: No bytecode filename specified.\n\n");
		OXTRunUsage (kOXTRunExitStatusBadArgs);
	}

	/* Set the "real" command name and arguments, accessible from
	 * LiveCode */
	if (!OXTSCommandLineSetName (*t_filename))
		return false;
	if (!OXTSCommandLineSetArguments (*t_args))
		return false;

	OXTValueAssign (x_config.m_filename, *t_filename);

	return true;
}

/* ----------------------------------------------------------------
 * VM initialisation and launch
 * ---------------------------------------------------------------- */

/* lc-run permits loading of "composite module files", which are made
 * by concatenating multiple .lcm modules together.  It does this by
 * just repeatedly trying to load modules from a file input stream
 * until there's no data left in it.  In a composite module file, the
 * first module in the file is treated as the "main" module. */

/* Loads modules from p_filename, appending them to x_modules and
 * returning true iff all modules loaded successfully and at least one
 * module was loaded. */
static bool
OXTRunLoadModulesFromFile (OXTStringRef p_filename,
                          OXTAutoScriptModuleRefArray & x_modules)
{
	OXTAutoDataRef t_module_data;
	OXTAutoValueRefBase<OXTStreamRef> t_stream;

	if (!OXTSFileGetContents (p_filename, &t_module_data))
		return false;

	return OXTScriptCreateModulesFromData(*t_module_data, x_modules);
}

static bool
OXTRunLoadModules (OXTStringRef p_filename,
                  OXTProperListRef p_load_filenames,
                  OXTScriptModuleRef & r_module)
{
	/* Load main module file, keeping main module */
	OXTAutoScriptModuleRefArray t_modules;
	if (!OXTRunLoadModulesFromFile (p_filename, t_modules))
		return false;

	OXTAutoScriptModuleRef t_module(t_modules[0]);

	/* Load other modules */
	uindex_t t_num_load = OXTProperListGetLength (p_load_filenames);

	for (uindex_t i = 0; i < t_num_load; ++i)
	{
		OXTValueRef t_element;
		t_element = OXTProperListFetchElementAtIndex (p_load_filenames, i);
		if (!OXTRunLoadModulesFromFile (OXTStringRef(t_element), t_modules))
			return false;
	}

	/* Check main module is usable */
	if (!OXTScriptEnsureModuleIsUsable (*t_module))
		return false;

	r_module = OXTScriptRetainModule (*t_module);
	return true;
}

/* List all handlers in p_module that are public and take no
 * arguments. */
static bool
OXTRunListHandlers (OXTScriptModuleRef p_module)
{
	OXTAutoProperListRef t_handler_list; /* List of OXTNameRef */
	OXTAutoStringRef t_message;

	if (!OXTScriptListHandlerNamesOfModule (p_module, &t_handler_list))
		return false;

	if (!OXTStringMutableCopy (kOXTEmptyString, &t_message))
		return false;

	OXTValueRef t_handler_val;
	uintptr_t t_handler_iter = 0;
	while (OXTProperListIterate (*t_handler_list, t_handler_iter, t_handler_val))
	{
		OXTNameRef t_handler_name;
		OXTTypeInfoRef t_signature;
		OXTAssert (OXTTypeInfoConforms (OXTValueGetTypeInfo (t_handler_val),
		                              kOXTNameTypeInfo));
		t_handler_name = (OXTNameRef) t_handler_val;

		if (!OXTScriptQueryHandlerSignatureOfModule (p_module, t_handler_name,
		                                            t_signature))
			return false;

		/* Only accept handlers with arity 0 */
		if (0 != OXTHandlerTypeInfoGetParameterCount (t_signature))
			continue;

		if (!OXTStringAppendFormat (*t_message, "%@\n", t_handler_name))
			return false;
	}

	OXTRunPrintMessage (stdout, *t_message);
	return true;
}


/* ----------------------------------------------------------------
 * The stack
 * ---------------------------------------------------------------- */

/* How much of the main thread's stack handlers can take that are called by
 * functions that handlers have called. There is 1 MB of it on Windows, and
 * usually 8 MB elsewhere. */
#if defined(__WINDOWS__)
static const size_t kOXTRunMaxStackSize = 512 * 1024;
#else
static const size_t kOXTRunMaxStackSize = 4 * 1024 * 1024;
#endif

static uintptr_t s_stack_begin = 0;

static bool
OXTRunIsCallStackNearlyFull (void *p_here)
{
	/* (It grows downwards on every platform that there is an lc-run for) */
	return s_stack_begin - reinterpret_cast<uintptr_t>(p_here) > kOXTRunMaxStackSize;
}

/* ----------------------------------------------------------------
 * Main program
 * ---------------------------------------------------------------- */

int
main (int argc,
      const char *argv[])
{
	s_stack_begin = reinterpret_cast<uintptr_t>(&argc);

	/* Initialise the libraries. We need these for any further processing. */
	OXTInitialize();
	OXTSInitialize();
	OXTScriptInitialize();
	OXTScriptSetCallStackCallback(OXTRunIsCallStackNearlyFull);

	/* Defaults */
	OXTRunConfiguration t_config;
	t_config.m_filename = OXTValueRetain (kOXTEmptyString);
	t_config.m_handler = OXTValueRetain (OXTNAME("main"));
	t_config.m_list_handlers = false;
	if (!OXTProperListCreateMutable (t_config.m_load_filenames))
		OXTRunStartupError(OXTSTR("Initialization"));

	/* ---------- Process command-line arguments */
	if (!OXTRunParseCommandLine (argc, argv, t_config))
		OXTRunStartupError(OXTSTR("Command Line"));

	/* ---------- Start VM */
	OXTAutoScriptModuleRef t_module;
	OXTAutoScriptInstanceRef t_instance;
	OXTAutoValueRef t_ignored_retval;

	if (!OXTRunLoadModules (t_config.m_filename,
	                       t_config.m_load_filenames,
	                       &t_module))
		OXTRunStartupError (OXTSTR("Load Modules"));

	if (t_config.m_list_handlers)
	{
		if (!OXTRunListHandlers (*t_module))
			OXTRunHandlerError();
	}
	else
	{
		if (!OXTScriptCreateInstanceOfModule (*t_module, &t_instance))
			OXTRunStartupError(OXTSTR("Create Instance"));

		if (!OXTScriptCallHandlerInInstance(*t_instance,
		                                   t_config.m_handler,
		                                   NULL, 0,
		                                   &t_ignored_retval))
			OXTRunHandlerError();
	}

	OXTScriptFinalize();
	OXTSFinalize();
	OXTFinalize();

	exit (0);
}

/* ----------------------------------------------------------------
 * Dummy module finit/inits - no canvas, engine, widget module
 * ---------------------------------------------------------------- */

extern "C" bool com_livecode_engine_Initialize(void) { return true; }
extern "C" void com_livecode_engine_Finalize(void) { }
extern "C" bool com_livecode_widget_Initialize(void) { return true; }
extern "C" void com_livecode_widget_Finalize(void) { }
extern "C" bool com_livecode_canvas_Initialize(void) { return true; }
extern "C" void com_livecode_canvas_Finalize(void) { }
