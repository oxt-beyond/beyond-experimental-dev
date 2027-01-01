/* Copyright (C) 2003-2015 LiveCode Ltd.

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

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"

#include "globals.h"
#include "startup.h"
#include "callstack.h"
#include "srvcgi.h"
#include "srvmain.h"
#include "srvscript.h"
#include "variable.h"
#include "osspec.h"
#include "system.h"
#include "dispatch.h"
#include "oxterror.h"

#include "exec.h"
#include "object.h"
#include "hndlrlst.h"
#include "handler.h"
#include "param.h"
#include "scriptpt.h"
#include "util.h"
#include "uidc.h"
#include "font.h"
#include "libscript/script.h"
#include "eventqueue.h"

////////////////////////////////////////////////////////////////////////////////

#define HOME_ENV_VAR "LIVECODE_SERVER_HOME"
#define HOME_FOLDER "/opt/livecode/server"

////////////////////////////////////////////////////////////////////////////////

// The server engine installation's home folder.
static OXTStringRef s_server_home = NULL;

// If true, the server engine is running in CGI mode
static bool s_server_cgi = false;

// The path of the main script the server engine will run, nil if it was given none.
static OXTStringRef s_server_script_path = nil;

// The root server script object.
static OXTServerScript *s_server_script = NULL;

OXTServerScript *OXTServerGetScript(void)
{
	return s_server_script;
}

////////////////////////////////////////////////////////////////////////////////

/*
 get the clipboardData["text"]
 
 replace "\" with "\\" in it
 replace quote with "\" & quote in it
 replace return with "\n\" & return in it
 
 set the clipboardData["text"] to quote & it & quote
*/

// OXT-Beyond: what a script threw, a text or a negative number, is shown as the
// engine's own errors are, and the "<pre>" of every error is closed. The handler failed on such a text, and
// left early for a script that could not be read, so the page ended inside the
// "<pre>", and only the log had the text. (A negative number was shown as one of
// the last of the engine's errors. The engine has errors without a number of their own too:
// those are 0, with a row and a column.)
/*
command scriptExecutionError pStack, pFiles
  local tLine, tHint

  if the errorMode is "inline" then
    put "<pre>" & return
  end if

  put line 1 of pStack into tLine
  if pStack is not empty and (item 1 of tLine is not an integer or item 1 of tLine < 0 or (item 1 of tLine is 0 and the number of items of tLine < 3)) then
    -- a script threw this: it is no number of an error, and has no row and no column
    if the errorMode is "inline" then
      put content pStack & return
      put "</pre>" & return
    end if
    -- (so that the engine writes it to stderr, with the files)
    throw pStack
  end if
  if item 1 of tLine is 730 then
    get "file" && quote & (line (item 4 of tLine) of pFiles) & quote & return
    if the errorMode is "inline" then put content it else write it to stderr
    repeat forever
      delete line 1 of pStack
      put line 1 of pStack into tLine
      if item 1 of tLine is 730 then
        delete line 1 of pStack
        exit repeat
      end if
      if item 4 of tLine is not empty then
        put " (" & item 4 of tLine & ")" into tHint
      else
        put empty into tHint
      end if
      get format("  row %d, col %d: %s%s\n", item 2 of tLine, item 3 of tLine, line (item 1 of tLine) of the scriptParsingErrors, tHint)
      if the errorMode is "inline" then put content it else write it to stderr
    end repeat
    if the errorMode is "inline" then
      put "</pre>" & return
    end if
    exit scriptExecutionError
  end if
  
  local tCurrentObject
  repeat while pStack is not empty
    local tNextObject
    repeat for each line tLine in pStack
      if item 1 of tLine is 728 then
        put "file" && quote & line (item 4 of tLine) of pFiles & quote into tNextObject
        exit repeat
      else if item 1 of tLine is 353 then
        put item 4 to -1 of tLine into tNextObject
        exit repeat
      end if
    end repeat

    if tNextObject is not tCurrentObject then
      put tNextObject into tCurrentObject
      get tCurrentObject & return
      if the errorMode is "inline" then put content it else write it to stderr
    end if

    put line 1 of pStack into tLine
    delete line 1 of pStack

    if item 1 of tLine is not among the items of "728,353,741" then
      local tRow, tCol, tMessage
      put item 2 of tLine into tRow
      put item 3 of tLine into tCol
      put line (item 1 of tLine) of the scriptExecutionErrors into tMessage
      if item 4 of tLine is not empty then
        put " (" & item 4 of tLine & ")" into tHint
      else
        put empty into tHint
      end if
      if item 2 of tLine is 0 then
        repeat for each line tLine in pStack
          if item 2 of tLine is not 0 then
            put item 2 of tLine into tRow
            put item 3 of tLine into tCol
            exit repeat
          end if
        end repeat
      end if
      get format("  row %d, col %d: %s%s\n", tRow, tCol, tMessage, tHint)
      if the errorMode is "inline" then put content it else write it to stderr
    end if
  end repeat

  if the errorMode is "inline" then
    put "</pre>" & return
  end if
end scriptExecutionError
*/

const char *s_default_error_handler = "\
scriptExecutionError pStack, pFiles\n\
  local tLine, tHint\n\
\n\
  if the errorMode is \"inline\" then\n\
    put \"<pre>\" & return\n\
  end if\n\
\n\
  put line 1 of pStack into tLine\n\
  if pStack is not empty and (item 1 of tLine is not an integer or item 1 of tLine < 0 or (item 1 of tLine is 0 and the number of items of tLine < 3)) then\n\
    -- a script threw this: it is no number of an error, and has no row and no column\n\
    if the errorMode is \"inline\" then\n\
      put content pStack & return\n\
      put \"</pre>\" & return\n\
    end if\n\
    -- (so that the engine writes it to stderr, with the files)\n\
    throw pStack\n\
  end if\n\
  if item 1 of tLine is 730 then\n\
    get \"file\" && quote & (line (item 4 of tLine) of pFiles) & quote & return\n\
    if the errorMode is \"inline\" then put content it else write it to stderr\n\
    repeat forever\n\
      delete line 1 of pStack\n\
      put line 1 of pStack into tLine\n\
      if item 1 of tLine is 730 then\n\
        delete line 1 of pStack\n\
        exit repeat\n\
      end if\n\
      if item 4 of tLine is not empty then\n\
        put \" (\" & item 4 of tLine & \")\" into tHint\n\
      else\n\
        put empty into tHint\n\
      end if\n\
      get format(\"  row %d, col %d: %s%s\\n\", item 2 of tLine, item 3 of tLine, line (item 1 of tLine) of the scriptParsingErrors, tHint)\n\
      if the errorMode is \"inline\" then put content it else write it to stderr\n\
    end repeat\n\
    if the errorMode is \"inline\" then\n\
      put \"</pre>\" & return\n\
    end if\n\
    exit scriptExecutionError\n\
  end if\n\
  \n\
  local tCurrentObject\n\
  repeat while pStack is not empty\n\
    local tNextObject\n\
    repeat for each line tLine in pStack\n\
      if item 1 of tLine is 728 then\n\
        put \"file\" && quote & line (item 4 of tLine) of pFiles & quote into tNextObject\n\
        exit repeat\n\
      else if item 1 of tLine is 353 then\n\
        put item 4 to -1 of tLine into tNextObject\n\
        exit repeat\n\
      end if\n\
    end repeat\n\
\n\
    if tNextObject is not tCurrentObject then\n\
      put tNextObject into tCurrentObject\n\
      get tCurrentObject & return\n\
      if the errorMode is \"inline\" then put content it else write it to stderr\n\
    end if\n\
\n\
    put line 1 of pStack into tLine\n\
    delete line 1 of pStack\n\
\n\
    if item 1 of tLine is not among the items of \"728,353,741\" then\n\
      local tRow, tCol, tMessage\n\
      put item 2 of tLine into tRow\n\
      put item 3 of tLine into tCol\n\
      put line (item 1 of tLine) of the scriptExecutionErrors into tMessage\n\
      if item 4 of tLine is not empty then\n\
        put \" (\" & item 4 of tLine & \")\" into tHint\n\
      else\n\
        put empty into tHint\n\
      end if\n\
      if item 2 of tLine is 0 then\n\
        repeat for each line tLine in pStack\n\
          if item 2 of tLine is not 0 then\n\
            put item 2 of tLine into tRow\n\
            put item 3 of tLine into tCol\n\
            exit repeat\n\
          end if\n\
        end repeat\n\
      end if\n\
      get format(\"  row %d, col %d: %s%s\\n\", tRow, tCol, tMessage, tHint)\n\
      if the errorMode is \"inline\" then put content it else write it to stderr\n\
    end if\n\
  end repeat\n\
\n\
  if the errorMode is \"inline\" then\n\
    put \"</pre>\" & return\n\
  end if\n\
end scriptExecutionError\
";

////////////////////////////////////////////////////////////////////////////////

OXTTheme *OXTThemeCreateNative(void)
{
	return nil;
}

OXTUIDC *OXTCreateScreenDC(void)
{
	return new OXTUIDC;
}

////////////////////////////////////////////////////////////////////////////////

static uint2 nvars;

static void create_var(OXTStringRef p_var)
{
	OXTAutoStringRef t_vname;
	OXTMust(OXTStringFormat(&t_vname, "$%d", nvars++));
	
	OXTVariable *tvar;
	OXTNewAutoNameRef t_name;
	OXTMust(OXTNameCreate(*t_vname, &t_name));
	OXTMust(OXTVariable::ensureglobal(*t_name, tvar));
	tvar->setvalueref(p_var);
	
	OXTStartupAddStack(p_var);
}

static void create_var(uint4 p_v)
{
	OXTVariable *tvar;
	OXTMust(OXTVariable::ensureglobal(OXTNAME("$#"), tvar));
	tvar->setnvalue(p_v);
}

////////////////////////////////////////////////////////////////////////////////

static void
X_initialize_mccmd(const X_init_options& p_options)
{
    OXTSAutoLibraryRef t_self;
    OXTSLibraryCreateWithAddress(reinterpret_cast<void *>(X_initialize_mccmd),
                                &t_self);
    OXTAutoStringRef t_path;
    if (OXTSLibraryCopyPath(*t_self,
                           &t_path))
        OXTStartupSetEnginePath(*t_path);
}

static void
X_initialize_mcappcodepath(const X_init_options& p_options)
{
    if (p_options.app_code_path != nullptr)
    {
        OXTStartupSetCodePath(p_options.app_code_path);
        return;
    }
    
    OXTAutoStringRef t_folder;
    if (OXTU_path_split(OXTStartupGetEnginePath(),
                       &(&t_folder),
                       nullptr))
        OXTStartupSetCodePath(*t_folder);
}

bool X_init(const X_init_options& p_options)
{
    int argc = p_options.argc;
    OXTStringRef *argv = p_options.argv;
    OXTStringRef *envp = p_options.envp;
    
	int t_bottom;
	OXTCallStackBegin(&t_bottom);

    ////

    X_clear_globals();

	////
	
	////

#ifdef _WINDOWS_SERVER
	// MW-2011-07-26: Make sure errno pointer is initialized - this won't be
	//   if the engine is running through the plugin.
	if (!OXTWindowsHasErrno())
		OXTWindowsUseErrnoOfThisThread();

	// Call to _wgetenv needed to initialise the WCHAR environment variables
	wchar_t *t_dummy;
	t_dummy = _wgetenv(L"PATH");
#endif

	////
    
	OXTS_preinit();
	OXTServerCatchSignals();
	OXTS_init();

    /* Set up the path of the engine correctly - this is the path to the
     * loadable object containing this function. */
    X_initialize_mccmd(p_options);
    
    /* Set up the path of the app's code correctly - this is the folder
     * containing the engine. */
    X_initialize_mcappcodepath(p_options);

	////
	
	X_initialize_names();
	
	// MW-2012-02-23: [[ FontRefs ]] Initialize the font module.
	OXTFontInitialize();
	// MW-2012-02-23: [[ FontRefs ]] Initialize the logical font table module.
	OXTLogicalFontTableInitialize();
	
	// Initialize the event queue
	OXTEventQueueInitialize();
	
	////
    
    if (!OXTStringsInitialize())
        return false;
    
    ////
	
	// Fetch the home folder (for resources and such) - this is either that which
	// is specified by REV_HOME environment variable, or the folder containing the
	// engine.
	OXTAutoStringRef t_native_home;

	if (OXTS_getenv(OXTSTR(HOME_ENV_VAR), &t_native_home))
	{
		OXTAutoStringRef t_resolved_home;
		OXTsystem -> ResolvePath(*t_native_home, &t_resolved_home);
		OXTsystem -> PathFromNative(*t_resolved_home, s_server_home);
	}
	else if (OXTsystem -> FolderExists(OXTSTR(HOME_FOLDER)))
		s_server_home = OXTSTR(HOME_FOLDER);
	else
    {
        // SN-2014-12-16: [[ Bug 14001 ]] We can use the path of the engine, no need to copy it into s_server_home
		uindex_t t_last_separator;
        if (!OXTStringLastIndexOfChar(OXTStartupGetEnginePath(), PATH_SEPARATOR, UINDEX_MAX, kOXTStringOptionCompareExact, t_last_separator))
            t_last_separator = 0;

		OXTAutoStringRef tmp_s_server_home;
        // SN-2014-12-08: [[ Bug 14001 ]] The path to the externals goes up to the last separator, not one character before.
        OXTMust(OXTStringCopySubstring(OXTStartupGetEnginePath(), OXTRangeMake(0, t_last_separator), &tmp_s_server_home));
		s_server_home = OXTValueRetain(*tmp_s_server_home);
	}

	// Check for CGI mode.
    OXTAutoStringRef t_env;
	
	if (OXTS_getenv(OXTSTR("GATEWAY_INTERFACE"), &t_env))
		s_server_cgi = true;
	else
        s_server_cgi = false;
	
	if (!X_open(argc, argv, envp))
		return False;

    if (s_server_cgi)
    {
        OXTS_set_errormode(kOXTSErrorModeInline);

        if (!cgi_initialize(s_server_script_path))
            return False;

        // MW-2011-08-02: If we initialize as cgi we *don't* want env vars to
        //   be created.
        envp = nil;
    }
    else
	{
		OXTS_set_errormode(kOXTSErrorModeStderr);
		
		// If there isn't at least one argument, we haven't got anything to run.
		if (argc > 1)
			OXTsystem -> ResolvePath(argv[1], s_server_script_path);
		else
			s_server_script_path = nil;
		
		// Create the $<n> variables.
		for(int i = 2; i < argc; ++i)
			if (argv[i] != nil)
			create_var(argv[i]);
		create_var(nvars);
    }
	
	return True;
}
	
static void IO_printf(IO_handle stream, const char *format, ...)
{
    OXTAutoStringRef t_string;
	va_list args;
	va_start(args, format);
    bool t_success = OXTStringFormatV(&t_string, format, args);
	va_end(args);
    
    OXTAutoStringRefAsSysString t_sys_string;
    if (t_success && t_sys_string . Lock(*t_string))
		OXTS_write(*t_sys_string, 1, (uint4)t_sys_string . Size(), stream);
}

static bool load_extension_callback(void *p_context, const OXTSystemFolderEntry *p_entry)
{
	if (p_entry -> is_folder)
		return true;
	
	OXTAutoStringRef t_filename;
	OXTMust(OXTStringFormat(&t_filename, "%@/externals/%@", s_server_home, p_entry -> name));
	OXTdispatcher -> loadexternal(*t_filename);

	return true;
}

static void X_load_extensions(OXTServerScript *p_script)
{
	OXTAutoStringRef t_dir;
	OXTS_getcurdir(&t_dir);

	if (OXTS_setcurdir(s_server_home) &&
		OXTS_setcurdir(OXTSTR("externals")))
		OXTsystem -> ListFolderEntries(nil, load_extension_callback, p_script);
	
	OXTS_setcurdir(*t_dir);
	
}

void X_main_loop(void)
{
	int i;
	OXTCallStackBegin(&i);
	

	if (s_server_script_path == nil)
		return;
	
	OXTperror -> clear();
	OXTeerror -> clear();
	
	s_server_script = static_cast<OXTServerScript *>(OXTdispatcher -> gethome());
	
	X_load_extensions(s_server_script);

	OXTExecContext ctxt;
	if (!s_server_script -> Include(ctxt, s_server_script_path, false) &&
		OXTS_get_errormode() != kOXTSErrorModeDebugger)
	{
		OXTAutoStringRef t_eerror, t_efiles;
		OXTMust(OXTeerror->copyasstringref(&t_eerror));
		s_server_script -> ListFiles(&t_efiles);
		OXTeerror -> clear();
		
		OXTParameter t_exec_stack, t_files;
		t_exec_stack . setvalueref_argument(*t_eerror);
		t_exec_stack . setnext(&t_files);
		t_files . setvalueref_argument(*t_efiles);
		
		Exec_stat t_stat;
		t_stat = s_server_script -> message(OXTM_script_execution_error, &t_exec_stack);
		if (t_stat == ES_NOT_HANDLED && OXTS_get_errormode() != kOXTSErrorModeQuiet)
		{
			OXTHandlerlist *t_handlerlist;
			t_handlerlist = new (nothrow) OXTHandlerlist;
			
			OXTHandler *t_handler;
			t_handler = new (nothrow) OXTHandler(HT_MESSAGE, true);
			
			OXTScriptPoint sp(s_server_script, t_handlerlist, OXTSTR(s_default_error_handler));
			
			Parse_stat t_parse_stat;
			t_parse_stat = t_handler -> parse(sp, false);
			if (t_parse_stat != PS_NORMAL)
			{
				t_stat = ES_ERROR;
			}
				else
			{
				t_stat = s_server_script -> exechandler(t_handler, &t_exec_stack);
			}
			
			delete t_handler;
			delete t_handlerlist;
		}
		
		if ((t_stat != ES_NORMAL && t_stat != ES_PASS) && OXTS_get_errormode() != kOXTSErrorModeQuiet)
		{
			IO_printf(IO_stderr, "ERROR:\n%@\n", *t_eerror);
			IO_printf(IO_stderr, "FILES:\n%@\n", *t_efiles);
		}
	}
	
	if (s_server_cgi)
		cgi_finalize();
}

////////////////////////////////////////////////////////////////////////////////

int platform_main(int argc, char *argv[], char *envp[])
{
	// (It ended without a word)
	if (!OXTInitialize() ||
        !OXTSInitialize() ||
	    !OXTScriptInitialize())
	{
		fprintf(stderr, "Fatal: initialization failed\n");
		exit(-1);
	}
    
// THIS IS MAC SPECIFIC AT THE MOMENT BUT SHOULD WORK ON LINUX

	// On OSX, argv and envp are encoded as UTF8
	OXTStringRef *t_new_argv = nil;
	OXTMust(OXTMemoryNewArray(argc, t_new_argv));
	
	for (int t_arg = 0; t_arg < argc; t_arg++)
	{
		OXTMust(OXTStringCreateWithBytes((const byte_t *)argv[t_arg], OXTCStringLength(argv[t_arg]), kOXTStringEncodingUTF8, false, t_new_argv[t_arg]));
	}
	
	OXTStringRef *t_new_envp = nil;
	OXTMust(OXTMemoryNewArray(1, t_new_envp));
	
	uindex_t t_env = 0;
	uindex_t t_envp_count = 0;
	
	while (envp[t_env] != NULL)
	{
		t_envp_count++;
		uindex_t t_count = t_env;
		OXTMust(OXTMemoryResizeArray(t_env + 1, t_new_envp, t_count));
		OXTMust(OXTStringCreateWithBytes((const byte_t *)envp[t_env], OXTCStringLength(envp[t_env]), kOXTStringEncodingUTF8, false, t_new_envp[t_env]));
		t_env++;
	}
	
	OXTMust(OXTMemoryResizeArray(t_env + 1, t_new_envp, t_envp_count));
	t_new_envp[t_env] = nil;
// END MAC SPECIFIC	

    struct X_init_options t_options;
    t_options.argc = argc;
    t_options.argv = t_new_argv;
    t_options.envp = t_new_envp;
    t_options.app_code_path = nullptr;
	if (!X_init(t_options))
		exit(-1);
	
	X_main_loop();
	
	int t_exit_code;
	t_exit_code = X_close();

	for (int t_arg = 0; t_arg < argc; t_arg++)
	{
		OXTValueRelease(t_new_argv[t_arg]);
	}
	OXTMemoryDeleteArray(t_new_argv);

	for (t_env = 0; t_env < t_envp_count; t_env++)
	{
		OXTValueRelease(t_new_envp[t_env]);
	}
	OXTMemoryDeleteArray(t_new_envp);

    OXTScriptFinalize();
	OXTFinalize();

	exit(t_exit_code);
}

////////////////////////////////////////////////////////////////////////////////
