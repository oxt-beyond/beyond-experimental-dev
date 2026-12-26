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
   Seth Morrow (2026), Tom Perry (2026) and Emily-Elizabeth Howard (2026);
   its Git history and CHANGELOG.md say what changed. */

// The programs that the macOS engine starts. (These were in dskmac.cpp.)

#include "osxprefix.h"
#include "osxprefix-legacy.h"

#include "parsedef.h"
#include "filedefs.h"
#include "globdefs.h"
#include "objdefs.h"

#include "exec.h"
#include "files-settings.h"
#include "globals.h"
#include "scriptresult.h"
#include "startup.h"
#include "processtable.h"
#include "system.h"
#include "osspec.h"
#include "mcerror.h"
#include "util.h"
#include "mcio.h"
#include "variable.h"
#include "uidc.h"

#include "dskmacprocess.h"
#include "dskunxprocess.h"
#include "dskunxprocesstable.h"

#include <sys/wait.h>
#include <fcntl.h>
#include <unistd.h>

#include "foundation.h"

#include <Security/Authorization.h>
#include <Security/AuthorizationTags.h>

#include <signal.h>

///////////////////////////////////////////////////////////////////////////////

#define MINIMUM_FAKE_PID (1 << 29)

static int4 curpid = MINIMUM_FAKE_PID;

// (in dskmac.cpp)
extern OSStatus MCS_mac_pathtoref(MCStringRef p_path, FSRef& r_ref);

///////////////////////////////////////////////////////////////////////////////

// The external list of environment vars (terminated by NULL).
extern char **environ;

// Check to see if two environment var definitions are for the same variable.
static bool same_var(const char *p_left, const char *p_right)
{
    const char *t_left_sep, *t_right_sep;
    t_left_sep = strchr(p_left, '=');
    if (t_left_sep == NULL)
        t_left_sep = p_left + strlen(p_left);
    t_right_sep = strchr(p_right, '=');
    if (t_right_sep == NULL)
        t_right_sep = p_right + strlen(p_right);
    
    if (t_left_sep - p_left != t_right_sep - p_right)
        return false;
    
    if (strncmp(p_left, p_right, t_left_sep - p_left) != 0)
        return false;
    
    return true;
}

// [[ Bug 13622 ]] On Yosemite, there can be duplicate environment variable
//    entries in the environ global list of vars. This is what is passed through
//    to child processes and it seems default behavior is for the second value
//    in the list to be taken - however, the most recently set value by this process
//    will be first in the list (it seems). Therefore we just remove any duplicates
//    before passing on to execle.
//
// The list is for free(). nullptr stands for environ as it is.
static char **fix_environ(void)
{
    if (MCOSVersionGetCurrent() <= MCOSVersionMake(10,9,0))
        return nullptr;

    // Build a new environ, making sure that each var only takes the
    // first definition in the list.
    int t_length = 0;
    while (environ[t_length] != NULL)
        t_length++;
    char **t_new_environ = (char **)malloc((t_length + 1) * sizeof(char *));
    if (t_new_environ == NULL)
        return nullptr;

    int t_new_length = 0;
    for(int i = 0; i < t_length; i++)
    {
        bool t_found;
        t_found = false;
        for(int j = 0; j < t_new_length; j++)
        {
            if (same_var(t_new_environ[j], environ[i]))
            {
                t_found = true;
                break;
            }
        }
        
        if (!t_found)
            t_new_environ[t_new_length++] = environ[i];
    }
    
    // Terminate the new environment list.
    t_new_environ[t_new_length] = NULL;
    
    return t_new_environ;
}

///////////////////////////////////////////////////////////////////////////////

// MW-2005-08-15: We have two types of process starting in MacOS X it seems:
//   MCS_startprocess is called by MCLaunch with a docname
//   MCS_startprocess is called by MCOpen without a docname
// Thus, we will fork two methods - and dispatch from MCS_startprocess
static void MCS_startprocess_unix(MCNameRef name, Open_mode mode, Boolean elevated);
static void MCS_startprocess_launch(MCNameRef name, MCStringRef docname, Open_mode mode);

///////////////////////////////////////////////////////////////////////////////

Boolean MCS_mac_nodelay(int4 p_fd)
{
	return fcntl(p_fd, F_SETFL, (fcntl(p_fd, F_GETFL, 0) & O_APPEND) | O_NONBLOCK)
    >= 0;
}

// Reads what a shell command still has to write
static IO_stat MCS_mac_shellread(int fd, MCUnixOutput& x_output)
{
	MCshellfd = fd;
	while (True)
	{
		MCUnixOutput::Result t_read = x_output.Read(fd);
		if (t_read == MCUnixOutput::kEnd)
			break;
		if (t_read == MCUnixOutput::kTooMuch)
		{
			MCshellfd = -1;
			return IO_ERROR;
		}
		if (t_read == MCUnixOutput::kNothingYet)
		{
			if (!MCS_poll(SHELL_INTERVAL, -1))
				if (MCStartupHasUI() && MCscreen->wait(SHELL_INTERVAL, False, True))
				{
					MCshellfd = -1;
					return IO_ERROR;
				}
		}
	}
	MCshellfd = -1;
	return IO_NORMAL;
}

///////////////////////////////////////////////////////////////////////////////

void MCMacProcesses::CheckProcesses(void)
{
    MCUnixCheckProcesses();
}

bool MCMacProcesses::Shell(MCStringRef p_command, MCDataRef& r_data, int& r_retcode)
{
    IO_cleanprocesses();

    MCAutoStringRefAsUTF8String t_shellcmd;
    /* UNCHECKED */ t_shellcmd . Lock(MCFilesProcessSettings() . shell_command);

    // [[ Bug 13622 ]] Make sure environ is appropriate (on Yosemite it can
    //    be borked).
    char **t_environment = fix_environ();

    const char *t_arguments[] = { *t_shellcmd, "-s", NULL };
    MCUnixProgram t_shell;
    t_shell.path = *t_shellcmd;
    t_shell.arguments = (char *const *)t_arguments;
    t_shell.environment = t_environment;

    MCUnixPipe t_to_shell, t_from_shell;
    pid_t t_shell_pid = -1;
    bool t_started = MCUnixStartProgramWithPipes(t_shell, &t_to_shell, &t_from_shell, t_shell_pid);
    free(t_environment);

    uindex_t index;
    if (!t_started || t_shell_pid == -1 || !MCprocesses.Add(MCM_shell, OM_NEITHER, index))
    {
        MCeerror->add(EE_SHELL_BADCOMMAND, 0, 0, p_command);
        return false;
    }
    MCprocesses[index].pid = t_shell_pid;
    CheckProcesses();

    MCAutoStringRefAsUTF8String t_utf_path;
    /* UNCHECKED */ t_utf_path . Lock(p_command);

    // The shell reads the command as it comes to each line of it, and what
    // it runs may write meanwhile
    MCUnixOutput t_output;
    bool t_success = MCUnixWriteAll(t_to_shell.GetWriteEnd(), *t_utf_path, t_utf_path . Size(), t_from_shell.GetReadEnd(), t_output) &&
                     MCUnixWriteAll(t_to_shell.GetWriteEnd(), "\n", 1, t_from_shell.GetReadEnd(), t_output);
    t_to_shell.CloseWriteEnd();

    if (t_success)
        t_success = MCS_mac_shellread(t_from_shell.GetReadEnd(), t_output) == IO_NORMAL;
    t_from_shell.CloseReadEnd();

    if (!t_success)
    {
        MCeerror->add(EE_SHELL_ABORT, 0, 0);
        if (MCprocesses[index].pid != 0)
            Kill(MCprocesses[index].pid, SIGKILL);
        return false;
    }

    // SN-2015-07-15: [[ Bug 15592 ]] Do not copy the buffer as we want
    //  to take ownership of it - and ensure to free it in any case.
    size_t t_length = 0;
    byte_t *t_bytes = (byte_t *)t_output.Take(t_length);
    if (t_bytes == NULL || !MCDataCreateWithBytesAndRelease(t_bytes, t_length, r_data))
        free(t_bytes);

    CheckProcesses();
    if (MCprocesses[index].pid != 0)
    {
        uint2 count = SHELL_COUNT;
        while (count--)
        {
            if (MCscreen->wait(SHELL_INTERVAL, False, False))
            {
                if (MCprocesses[index].pid != 0)
                    Kill(MCprocesses[index].pid, SIGKILL);
                // SN-2015-01-29: [[ Bug 14462 ]] Should return a boolean
                return false;
            }
            if (MCprocesses[index].pid == 0)
                break;
        }
        if (MCprocesses[index].pid != 0)
        {
            // (Not the code in the table: that is the one it ends with now,
            // as soon as its end is noticed)
            Kill(MCprocesses[index].pid, SIGKILL);
            r_retcode = -1;
            return true;
        }
    }
    
    r_retcode = MCprocesses[index].retcode;        
    
    return true;
}

bool MCMacProcesses::StartProcess(MCNameRef p_name, MCStringRef p_doc, intenum_t p_mode, Boolean p_elevated)
{
    // SN-2014-04-22 [[ Bug 11979 ]] IDE fails to launch when installed on a Unicode path
    // p_doc might be empty when startprocess_launch is targetted
    if (MCStringEndsWithCString(MCNameGetString(p_name), (const char_t *)".app", kMCStringOptionCompareCaseless) || (p_doc != nil))
        MCS_startprocess_launch(p_name, p_doc, (Open_mode)p_mode);
    else
        MCS_startprocess_unix(p_name, (Open_mode)p_mode, p_elevated);
    
    return true;
}

void MCMacProcesses::CloseProcess(uint2 p_index)
{
    MCUnixCloseProcess(p_index);
}

void MCMacProcesses::Kill(int4 p_pid, int4 p_sig)
{
    // (0 is a process that has ended; below it are groups of processes)
    if (p_pid <= 0)
        return;
    
    for (uindex_t i = 0 ; i < MCprocesses.GetCount() ; i++)
        if (p_pid == MCprocesses[i].pid && (MCprocesses[i].sn.highLongOfPSN != 0 || MCprocesses[i].sn.lowLongOfPSN != 0))
        {
            AppleEvent ae, answer;
            AEDesc pdesc;
            AECreateDesc(typeProcessSerialNumber, &MCprocesses[i].sn,
                         sizeof(ProcessSerialNumber), &pdesc);
            AECreateAppleEvent('aevt', 'quit', &pdesc, kAutoGenerateReturnID,
                               kAnyTransactionID, &ae);
            AESend(&ae, &answer, kAEQueueReply, kAENormalPriority,
                   kAEDefaultTimeout, NULL, NULL);
            AEDisposeDesc(&ae);
            AEDisposeDesc(&answer);
            return;
        }
    
    kill(p_pid, p_sig);
}

void MCMacProcesses::KillAll(void)
{
    MCUnixKillAllProcesses();
}

///////////////////////////////////////////////////////////////////////////////

static bool startprocess_write_uint32_to_fd(int fd, uint32_t value)
{
	value = MCSwapInt32HostToNetwork(value);
	if (write(fd, &value, sizeof(uint32_t)) != sizeof(uint32_t))
		return false;
	return true;
}

static bool startprocess_write_cstring_to_fd(int fd, char *string)
{
	if (!startprocess_write_uint32_to_fd(fd, strlen(string) + 1))
		return false;
	if (write(fd, string, strlen(string) + 1) != strlen(string) + 1)
		return false;
	return true;
}

static bool startprocess_read_uint32_t_from_fd(int fd, uint32_t& r_value)
{
	uint32_t value;
	if (read(fd, &value, sizeof(uint32_t)) != sizeof(uint32_t))
		return false;
	r_value = MCSwapInt32NetworkToHost(value);
	return true;
}

static bool startprocess_read_cstring_from_fd(int fd, char*& r_cstring)
{
	uint32_t t_length;
	if (!startprocess_read_uint32_t_from_fd(fd, t_length))
		return false;
	
	char *t_string;
	t_string = (char *)malloc(t_length);
	if (read(fd, t_string, t_length) != t_length)
	{
		free(t_string);
		return false;
	}
	
	r_cstring = t_string;
	
	return true;
}

bool MCS_mac_elevation_bootstrap_main(int argc, char *argv[])
{
	// Read the argument count
	uint32_t t_arg_count;
	startprocess_read_uint32_t_from_fd(fileno(stdin), t_arg_count);
	
	// Read the arguments
	char **t_args;
	t_args = (char **)malloc(sizeof(char *) * (t_arg_count + 1));
	for(uint32_t i = 0; i < t_arg_count; i++)
		startprocess_read_cstring_from_fd(fileno(stdin), t_args[i]);
    
	t_args[t_arg_count] = nil;
	
	// Now send back our PID to the parent.
	startprocess_write_uint32_to_fd(fileno(stdout), getpid());
	
	// Make sure stderr is also sent to stdout
	close(2);
	dup(1);
	
	// And finally exec to the new process (this does not return if successful).
	execvp(t_args[0], t_args);
	
	// If we get this far then an error has occurred :o(
	return false;
}

static void MCS_startprocess_launch(MCNameRef name, MCStringRef docname, Open_mode mode)
{
	LaunchParamBlockRec launchParms;
	launchParms.launchBlockID = extendedBlock;
	launchParms.launchEPBLength = extendedBlockLen;
	launchParms.launchFileFlags = 0;
	launchParms.launchControlFlags = launchContinue + launchNoFileFlags;
	launchParms.launchAppParameters = NULL;
	AEDesc pd, target;
	AEDescList files_list, file_desc;
	AliasHandle the_alias;
	AppleEvent ae;
	
	FSRef t_app_fsref;
	errno = MCS_mac_pathtoref(MCNameGetString(name), t_app_fsref);
	
	uindex_t i;
    
	if (mode == OM_NEITHER)
	{
		if (errno != noErr)
		{
			MCScriptResultSet("no such program");
			return;
		}
        
		FSRef t_doc_fsref;
		
		LSLaunchFSRefSpec inLaunchSpec;
		FSRef launchedapp;
		inLaunchSpec.numDocs = 0;
		inLaunchSpec.itemRefs = NULL;
		if (!MCStringIsEmpty(docname))
		{
			if (MCS_mac_pathtoref(docname, t_doc_fsref) != noErr)
			{
				MCScriptResultSet("no such document");
				return;
			}
			inLaunchSpec.numDocs = 1;
			inLaunchSpec.itemRefs = &t_doc_fsref;
		}
		inLaunchSpec.appRef = &t_app_fsref;
		inLaunchSpec.passThruParams = NULL;
		inLaunchSpec.launchFlags = kLSLaunchDefaults;
		inLaunchSpec.asyncRefCon = NULL;
		errno = LSOpenFromRefSpec(&inLaunchSpec, &launchedapp);
		return;
	}
    
	errno = connectionInvalid;
	if (!MCStringIsEmpty(docname))
	{
		for (i = 0 ; i < MCprocesses.GetCount() ; i++)
			if (MCNameIsEqualTo(name, MCprocesses[i].name, kMCStringOptionCompareExact))
				break;
		if (i == MCprocesses.GetCount())
		{
            // To get the creator code, we need to get the catalog info for the
            // app that was launched. The code itself lives in the Finder info.
            FSCatalogInfo t_catalog_info;
            if ((errno = FSGetCatalogInfo(&t_app_fsref, kFSCatInfoFinderInfo, &t_catalog_info, NULL, NULL, NULL)) != noErr)
            {
                MCScriptResultSet("no such program");
                return;
            }
            
            // Add a creator descriptor to the event
            FileInfo& t_info = (FileInfo&)t_catalog_info.finderInfo;
            OSType creator = t_info.fileCreator;
			AECreateDesc(typeApplSignature, (Ptr)&creator, sizeof(OSType), &target);
		}
		else
			AECreateDesc(typeProcessSerialNumber, &MCprocesses[i].sn,
			             sizeof(ProcessSerialNumber), &target);
		AECreateAppleEvent('aevt', 'odoc', &target, kAutoGenerateReturnID,
		                   kAnyTransactionID, &ae);
		FSRef t_tmp_fsref;
		if (MCS_mac_pathtoref(docname, t_tmp_fsref) == noErr)
		{
			AECreateList(NULL, 0, false, &files_list);
			FSNewAlias(NULL, &t_tmp_fsref, &the_alias);
			HLock((Handle)the_alias);
			AECreateDesc(typeAlias, (Ptr)(*the_alias),
			             GetHandleSize((Handle)the_alias), &file_desc);
			HUnlock((Handle)the_alias);
			AEPutDesc(&files_list, 0, &file_desc);
			AEPutParamDesc(&ae, keyDirectObject, &files_list);
		}
		AppleEvent the_reply;
		AECreateDesc(typeNull, NULL, 0, &the_reply);
		errno = AESend(&ae, &the_reply, kAENoReply,
		               kAENormalPriority, kNoTimeOut, NULL, NULL);
		AEDisposeDesc(&the_reply);
		AECoerceDesc(&ae, typeAppParameters, &pd);
		launchParms.launchAppParameters = (AppParametersPtr)*(Handle)pd.dataHandle;
		HLock((Handle)pd.dataHandle);
        
	}
	
	if (errno != noErr)
	{
#ifdef __64_BIT__
        launchParms.launchAppRef = &t_app_fsref;
#else
        // For 32-bit apps, the launch parameters take an old-style FSSpec
        // instead of an FSRef. Convert it.
        FSSpec t_app_fsspec;
        FSGetCatalogInfo(&t_app_fsref, 0, NULL, NULL, &t_app_fsspec, NULL);
        launchParms.launchAppSpec = &t_app_fsspec;
#endif
		errno = LaunchApplication(&launchParms);
		if (errno != noErr)
		{
			char buffer[7 + I2L];
			sprintf(buffer, "error %d", errno);
			MCScriptResultSet(buffer);
		}
		else
		{
			MCScriptResultClear();
			for (i = 0 ; i < MCprocesses.GetCount() ; i++)
			{
				Boolean result;
				SameProcess((ProcessSerialNumber *)&MCprocesses[i].sn, &launchParms.launchProcessSN, &result);
				if (result)
					break;
			}
			if (i == MCprocesses.GetCount() && MCprocesses.Add(name, OM_NEITHER, i))
			{
				MCprocesses[i].pid = ++curpid;
				memcpy(&MCprocesses[i].sn, &launchParms.launchProcessSN, sizeof(MCMacProcessSerialNumber));
			}
		}
	}
	if (launchParms.launchAppParameters != NULL)
	{
		HUnlock((Handle)pd.dataHandle);
		AEDisposeDesc(&target);
		AEDisposeDesc(&pd);
		DisposeHandle((Handle)the_alias);
		AEDisposeDesc(&file_desc);
		AEDisposeDesc(&files_list);
		AEDisposeDesc(&file_desc);
		AEDisposeDesc(&ae);
	}
}

// Starts a program that the user allows to do anything. r_from_program and
// r_to_program are what to read from it and to write to it.
static bool startprocess_elevated(char **p_arguments, uint32_t p_argument_count, pid_t& r_pid, int& r_from_program, int& r_to_program)
{
	OSStatus t_status;
	t_status = noErr;
	
	AuthorizationRef t_auth;
	t_auth = nil;
	if (t_status == noErr)
		t_status = AuthorizationCreate(nil, kAuthorizationEmptyEnvironment, kAuthorizationFlagDefaults, &t_auth);
	
	if (t_status == noErr)
	{
		AuthorizationItem t_items =
		{
			kAuthorizationRightExecute, 0,
			NULL, 0
		};
		AuthorizationRights t_rights =
		{
			1, &t_items
		};
		AuthorizationFlags t_flags =
			kAuthorizationFlagDefaults |
			kAuthorizationFlagInteractionAllowed |
			kAuthorizationFlagPreAuthorize |
			kAuthorizationFlagExtendRights;
		t_status = AuthorizationCopyRights(t_auth, &t_rights, nil, t_flags, nil);
	}
	
	FILE *t_stream;
	t_stream = nil;
	if (t_status == noErr)
	{
		char *t_arguments[] =
		{
			"-elevated-slave",
			nil
		};
		
		MCAutoMallocPointer<char> t_cmd;
		uindex_t t_ignored;
		
		/* UNCHECKED */ MCStringConvertToUTF8(MCStartupGetEnginePath(), &t_cmd, t_ignored);
		
		t_status = AuthorizationExecuteWithPrivileges(t_auth, *t_cmd, kAuthorizationFlagDefaults, t_arguments, &t_stream);
	}
	
	uint32_t t_pid;
	t_pid = 0;
	if (t_status == noErr)
	{
		startprocess_write_uint32_to_fd(fileno(t_stream), p_argument_count);
		for(uint32_t i = 0; i < p_argument_count; i++)
			startprocess_write_cstring_to_fd(fileno(t_stream), p_arguments[i]);
		if (!startprocess_read_uint32_t_from_fd(fileno(t_stream), t_pid))
			t_status = errAuthorizationToolExecuteFailure;
	}
	
	if (t_status == noErr)
	{
		r_pid = t_pid;
		r_from_program = fcntl(fileno(t_stream), F_DUPFD_CLOEXEC, 3);
		r_to_program = fcntl(fileno(t_stream), F_DUPFD_CLOEXEC, 3);
	}
	
	if (t_stream != nil)
		fclose(t_stream);
	
	if (t_auth != nil)
		AuthorizationFree(t_auth, kAuthorizationFlagDefaults);
	
	return t_status == noErr;
}

static void MCS_startprocess_unix(MCNameRef name, Open_mode mode, Boolean elevated)
{
	bool t_reading = mode == OM_READ || mode == OM_UPDATE;
	bool t_writing = mode == OM_APPEND || mode == OM_WRITE || mode == OM_UPDATE;

	MCAutoStringRefAsUTF8String t_name;
	/* UNCHECKED */ t_name . Lock(MCNameGetString(name));

	// What we read from the program, and what we write to it
	int t_from_program = -1;
	int t_to_program = -1;
	pid_t t_pid = 0;
	bool t_started = false;

	char **t_arguments;
	uint32_t t_argument_count;
	if (MCUnixSplitCommandLine((char *)*t_name, t_arguments, t_argument_count))
	{
		if (elevated)
			t_started = startprocess_elevated(t_arguments, t_argument_count, t_pid, t_from_program, t_to_program);
		else
		{
			// [[ Bug 13622 ]] Make sure environ is appropriate (on Yosemite it can
			//    be borked).
			char **t_environment = fix_environ();

			MCUnixProgram t_program;
			t_program.path = t_arguments[0];
			t_program.search_path = true;
			t_program.arguments = t_arguments;
			t_program.environment = t_environment;

			MCUnixPipe t_input, t_output;
			t_started = MCUnixStartProgramWithPipes(t_program, t_writing ? &t_input : nullptr, t_reading ? &t_output : nullptr, t_pid);
			t_to_program = t_input.TakeWriteEnd();
			t_from_program = t_output.TakeReadEnd();
			free(t_environment);
		}
		delete[] t_arguments;
	}

	uindex_t index;
	if (!t_started || !MCprocesses.Add(name, mode, index))
	{
		MCScriptResultSet("not opened");
		return;
	}
	
	// (-1 when there could be no process: it is in the list all the same, as
	// one that has ended)
	MCprocesses[index].pid = t_pid == -1 ? 0 : t_pid;
	MCS_checkprocesses();

	if (t_reading)
	{
		MCS_mac_nodelay(t_from_program);
		MCprocesses[index].ihandle = MCsystem -> OpenFd(t_from_program, kMCOpenFileModeRead);
	}
	else if (t_from_program != -1)
		close(t_from_program);
	if (t_writing)
		MCprocesses[index].ohandle = MCsystem -> OpenFd(t_to_program, kMCOpenFileModeWrite);
	else if (t_to_program != -1)
		close(t_to_program);

	// (A program that has ended by now was opened all the same)
	if (t_pid == -1 || t_pid == 0)
		MCScriptResultSet("not opened");
	else
		MCScriptResultClear();
}

///////////////////////////////////////////////////////////////////////////////

void MCMacProcesses::SetEnv(MCStringRef p_name, MCStringRef p_value)
{
    MCAutoStringRefAsUTF8String t_name, t_value;
    /* UNCHECKED */ t_name . Lock(p_name);

    if (p_value == NULL)
        unsetenv(*t_name);
    else
    {
        /* UNCHECKED */ t_value . Lock(p_value);
        setenv(*t_name, *t_value, True);
    }
}

bool MCMacProcesses::GetEnv(MCStringRef p_name, MCStringRef& r_value)
{
    MCAutoStringRefAsUTF8String t_name;
    if (!t_name . Lock(p_name))
        return false;

    const char* t_env;
    t_env = getenv(*t_name);

    // We want to avoid returning something in case there was the environment variable
    // doesn't exist
    return t_env != nil && MCStringCreateWithBytes((byte_t*)t_env, strlen(t_env), kMCStringEncodingUTF8, false, r_value); //always returns NULL under CodeWarrier env.
}
