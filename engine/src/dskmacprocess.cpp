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

#include "command-host.h"
#include "exec.h"
#include "files-settings.h"
#include "globals.h"
#include "startup.h"
#include "dskunxwait.h"
#include "processtable.h"
#include "system.h"
#include "osspec.h"
#include "oxterror.h"
#include "util.h"
#include "oxtio.h"
#include "variable.h"
#include "uidc.h"
#include "nomemory.h"

#include "dskmacfiles.h"
#include "dskmacprocess.h"
#include "dskmacprograms.h"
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
extern bool OXTS_mac_lock_path(OXTStringRef p_path, OXTAutoStringRefAsUTF8String& r_path);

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
    if (OXTOSVersionGetCurrent() <= OXTOSVersionMake(10,9,0))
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
//   OXTS_startprocess is called by OXTLaunch with a docname
//   OXTS_startprocess is called by OXTOpen without a docname
// Thus, we will fork two methods - and dispatch from OXTS_startprocess
static void OXTS_startprocess_unix(OXTNameRef name, Open_mode mode, Boolean elevated);
static void OXTS_startprocess_launch(OXTNameRef name, OXTStringRef docname, Open_mode mode);

///////////////////////////////////////////////////////////////////////////////

Boolean OXTS_mac_nodelay(int4 p_fd)
{
	return fcntl(p_fd, F_SETFL, (fcntl(p_fd, F_GETFL, 0) & O_APPEND) | O_NONBLOCK)
    >= 0;
}

// Reads what a shell command still has to write
static IO_stat OXTS_mac_shellread(int fd, OXTUnixOutput& x_output)
{
	OXTUnixWaitAlsoFor t_wait_for_it(fd);
	while (True)
	{
		OXTUnixOutput::Result t_read = x_output.Read(fd);
		if (t_read == OXTUnixOutput::kEnd)
			break;
		if (t_read == OXTUnixOutput::kTooMuch)
			return IO_ERROR;
		if (t_read == OXTUnixOutput::kNothingYet)
		{
			if (!OXTS_poll(SHELL_INTERVAL, -1))
				if (OXTStartupHasUI() && OXTprocesses.GetHost()->Wait(SHELL_INTERVAL, true))
					return IO_ERROR;
		}
	}
	return IO_NORMAL;
}

///////////////////////////////////////////////////////////////////////////////

void OXTMacProcesses::CheckProcesses(void)
{
    OXTUnixCheckProcesses();
}

bool OXTMacProcesses::Shell(OXTStringRef p_command, OXTDataRef& r_data, int& r_retcode)
{
    IO_cleanprocesses();

    OXTAutoStringRefAsUTF8String t_shellcmd, t_utf_path;
    if (!t_shellcmd . Lock(OXTFilesProcessSettings() . shell_command) ||
        !t_utf_path . Lock(p_command))
        return false;

    // [[ Bug 13622 ]] Make sure environ is appropriate (on Yosemite it can
    //    be borked).
    char **t_environment = fix_environ();

    const char *t_arguments[] = { *t_shellcmd, "-s", NULL };
    OXTUnixProgram t_shell;
    t_shell.path = *t_shellcmd;
    t_shell.arguments = (char *const *)t_arguments;
    t_shell.environment = t_environment;

    OXTUnixPipe t_to_shell, t_from_shell;
    pid_t t_shell_pid = -1;
    bool t_started = OXTUnixStartProgramWithPipes(t_shell, &t_to_shell, &t_from_shell, t_shell_pid);
    free(t_environment);

    uindex_t index;
    if (!t_started || t_shell_pid == -1 || !OXTprocesses.Add(OXTM_shell, OM_NEITHER, index))
    {
        OXTeerror->add(EE_SHELL_BADCOMMAND, 0, 0, p_command);
        return false;
    }
    OXTprocesses[index].pid = t_shell_pid;
    CheckProcesses();

    // The shell reads the command as it comes to each line of it, and what
    // it runs may write meanwhile
    OXTUnixOutput t_output;
    bool t_success = OXTUnixWriteAll(t_to_shell.GetWriteEnd(), *t_utf_path, t_utf_path . Size(), t_from_shell.GetReadEnd(), t_output) &&
                     OXTUnixWriteAll(t_to_shell.GetWriteEnd(), "\n", 1, t_from_shell.GetReadEnd(), t_output);
    t_to_shell.CloseWriteEnd();

    if (t_success)
        t_success = OXTS_mac_shellread(t_from_shell.GetReadEnd(), t_output) == IO_NORMAL;
    t_from_shell.CloseReadEnd();

    if (!t_success)
    {
        OXTeerror->add(EE_SHELL_ABORT, 0, 0);
        if (OXTprocesses[index].pid != 0)
            Kill(OXTprocesses[index].pid, SIGKILL);
        return false;
    }

    // SN-2015-07-15: [[ Bug 15592 ]] Do not copy the buffer as we want
    //  to take ownership of it - and ensure to free it in any case.
    size_t t_length = 0;
    byte_t *t_bytes = (byte_t *)t_output.Take(t_length);
    if (t_bytes == NULL || !OXTDataCreateWithBytesAndRelease(t_bytes, t_length, r_data))
    {
        free(t_bytes);
        return false;
    }

    CheckProcesses();
    if (OXTprocesses[index].pid != 0)
    {
        uint2 count = SHELL_COUNT;
        while (count--)
        {
            if (OXTprocesses.GetHost()->Wait(SHELL_INTERVAL, false))
            {
                if (OXTprocesses[index].pid != 0)
                    Kill(OXTprocesses[index].pid, SIGKILL);
                // SN-2015-01-29: [[ Bug 14462 ]] Should return a boolean
                return false;
            }
            if (OXTprocesses[index].pid == 0)
                break;
        }
        if (OXTprocesses[index].pid != 0)
        {
            // (Not the code in the table: that is the one it ends with now,
            // as soon as its end is noticed)
            Kill(OXTprocesses[index].pid, SIGKILL);
            r_retcode = -1;
            return true;
        }
    }
    
    r_retcode = OXTprocesses[index].retcode;        
    
    return true;
}

bool OXTMacProcesses::StartProcess(OXTNameRef p_name, OXTStringRef p_doc, intenum_t p_mode, Boolean p_elevated)
{
    // SN-2014-04-22 [[ Bug 11979 ]] IDE fails to launch when installed on a Unicode path
    // p_doc might be empty when startprocess_launch is targetted
    if (OXTStringEndsWithCString(OXTNameGetString(p_name), (const char_t *)".app", kOXTStringOptionCompareCaseless) || (p_doc != nil))
        OXTS_startprocess_launch(p_name, p_doc, (Open_mode)p_mode);
    else
        OXTS_startprocess_unix(p_name, (Open_mode)p_mode, p_elevated);
    
    return true;
}

void OXTMacProcesses::CloseProcess(uint2 p_index)
{
    OXTUnixCloseProcess(p_index);
}

void OXTMacProcesses::Kill(int4 p_pid, int4 p_sig)
{
    // (0 is a process that has ended; below it are groups of processes)
    if (p_pid <= 0)
        return;
    
    for (uindex_t i = 0 ; i < OXTprocesses.GetCount() ; i++)
        if (p_pid == OXTprocesses[i].pid && OXTprocesses[i].app.pid != 0)
        {
            // OXT-Beyond: (an app that has ended is not told so. Its number may
            // be another process's by now.)
            pid_t t_app;
            t_app = OXTprocesses[i].app.pid;
            if (t_app < 0 || OXTMacGetProcessStart(t_app) != OXTprocesses[i].app.started)
                return;
            
            AppleEvent ae = { typeNull, NULL }, answer = { typeNull, NULL };
            AEDesc pdesc = { typeNull, NULL };
            AECreateDesc(typeKernelProcessID, &t_app, sizeof(t_app), &pdesc);
            AECreateAppleEvent('aevt', 'quit', &pdesc, kAutoGenerateReturnID,
                               kAnyTransactionID, &ae);
            AESend(&ae, &answer, kAEQueueReply, kAENormalPriority,
                   kAEDefaultTimeout, NULL, NULL);
            AEDisposeDesc(&pdesc);
            AEDisposeDesc(&ae);
            AEDisposeDesc(&answer);
            return;
        }
    
    kill(p_pid, p_sig);
}

void OXTMacProcesses::KillAll(void)
{
    OXTUnixKillAllProcesses();
}

///////////////////////////////////////////////////////////////////////////////

// (A long argument comes in several pieces)
static bool startprocess_read_from_fd(int fd, void *p_buffer, size_t p_size)
{
	size_t t_read;
	return OXTMacReadFully(fd, p_buffer, p_size, t_read) && t_read == p_size;
}

static bool startprocess_write_uint32_to_fd(int fd, uint32_t value)
{
	value = OXTSwapInt32HostToNetwork(value);
	return OXTMacWriteFully(fd, &value, sizeof(uint32_t));
}

static bool startprocess_write_cstring_to_fd(int fd, char *string)
{
	size_t t_size = strlen(string) + 1;
	return startprocess_write_uint32_to_fd(fd, uint32_t(t_size)) &&
		OXTMacWriteFully(fd, string, t_size);
}

static bool startprocess_read_uint32_t_from_fd(int fd, uint32_t& r_value)
{
	uint32_t value;
	if (!startprocess_read_from_fd(fd, &value, sizeof(uint32_t)))
		return false;
	r_value = OXTSwapInt32NetworkToHost(value);
	return true;
}

// (The string is for free())
static bool startprocess_read_cstring_from_fd(int fd, char*& r_cstring)
{
	uint32_t t_length;
	if (!startprocess_read_uint32_t_from_fd(fd, t_length))
		return false;
	
	char *t_string;
	t_string = (char *)malloc(size_t(t_length) + 1);
	if (t_string == nil || !startprocess_read_from_fd(fd, t_string, t_length))
	{
		free(t_string);
		return false;
	}
	t_string[t_length] = '\0';
	
	r_cstring = t_string;
	
	return true;
}

bool OXTS_mac_elevation_bootstrap_main(int argc, char *argv[])
{
	// Read the argument count. (The first is the program)
	uint32_t t_arg_count;
	if (!startprocess_read_uint32_t_from_fd(fileno(stdin), t_arg_count) || t_arg_count == 0)
		return false;
	
	// Read the arguments. (Without all of them nothing is run. They stay until
	// this process is another program, or ends)
	static char **s_args;
	s_args = (char **)malloc(sizeof(char *) * (size_t(t_arg_count) + 1));
	if (s_args == nil)
		return false;
	for(uint32_t i = 0; i < t_arg_count; i++)
		if (!startprocess_read_cstring_from_fd(fileno(stdin), s_args[i]))
			return false;
    
	s_args[t_arg_count] = nil;
	
	// Now send back our PID to the parent.
	startprocess_write_uint32_to_fd(fileno(stdout), getpid());
	
	// Make sure stderr is also sent to stdout
	close(2);
	dup(1);
	
	// And finally exec to the new process (this does not return if successful).
	execvp(s_args[0], s_args);
	
	// If we get this far then an error has occurred :o(
	return false;
}

static void OXTS_startprocess_launch(OXTNameRef name, OXTStringRef docname, Open_mode mode)
{
	OXTAutoStringRefAsUTF8String t_app;
	char t_app_path[PATH_MAX];
	bool t_is_there = OXTS_mac_lock_path(OXTNameGetString(name), t_app) && OXTMacGetFullPath(*t_app, t_app_path);
    
	// "launch", which has no more to do with the program
	if (mode == OM_NEITHER)
	{
		if (!t_is_there)
		{
			OXTprocesses.GetHost()->SetResult("no such program");
			errno = fnfErr;
			return;
		}
        
		OXTAutoStringRefAsUTF8String t_document;
		char t_document_path[PATH_MAX];
		bool t_has_document = !OXTStringIsEmpty(docname);
		if (t_has_document &&
			!(OXTS_mac_lock_path(docname, t_document) && OXTMacGetFullPath(*t_document, t_document_path)))
		{
			OXTprocesses.GetHost()->SetResult("no such document");
			errno = noErr;
			return;
		}
		errno = OXTMacOpenWithApp(t_app_path, t_has_document ? t_document_path : nullptr);
		return;
	}
    
	// "open process", which waits until the app has started, and lists it with
	// an ID that is not one of the system's
	pid_t t_pid = -1;
	OSStatus t_error = t_is_there ? OXTMacOpenApp(t_app_path, t_pid) : errFSBadFSRef;
	if (t_error != noErr)
	{
		char buffer[7 + I2L];
		snprintf(buffer, sizeof(buffer), "error %d", (int)t_error);
		OXTprocesses.GetHost()->SetResult(buffer);
	}
	else
	{
		OXTprocesses.GetHost()->ClearResult();
		
		// (one that runs already, and is in the list by another name, stays
		// there once)
		uint64_t t_started = OXTMacGetProcessStart(t_pid);
		uindex_t i;
		for (i = 0 ; i < OXTprocesses.GetCount() ; i++)
			if (t_pid > 0 && OXTprocesses[i].app.pid == t_pid && OXTprocesses[i].app.started == t_started)
				break;
		if (i == OXTprocesses.GetCount() && OXTprocesses.Add(name, OM_NEITHER, i))
		{
			OXTprocesses[i].pid = ++curpid;
			OXTprocesses[i].app.pid = t_pid;
			OXTprocesses[i].app.started = t_started;
		}
	}
	errno = t_error;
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
		char t_slave[] = "-elevated-slave";
		char *t_arguments[] =
		{
			t_slave,
			nil
		};
		
		OXTAutoStringRefAsUTF8String t_cmd;
		if (!t_cmd . Lock(OXTStartupGetEnginePath()))
			t_status = memFullErr;
		
		// OXT-Beyond: (this stays. Apple has no other call that runs a program
		// once, and not a service that is installed, for a user who gives an
		// administrator's password.)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
		if (t_status == noErr)
			t_status = AuthorizationExecuteWithPrivileges(t_auth, *t_cmd, kAuthorizationFlagDefaults, t_arguments, &t_stream);
#pragma clang diagnostic pop
	}
	
	uint32_t t_pid;
	t_pid = 0;
	if (t_status == noErr)
	{
		bool t_sent = startprocess_write_uint32_to_fd(fileno(t_stream), p_argument_count);
		for(uint32_t i = 0; t_sent && i < p_argument_count; i++)
			t_sent = startprocess_write_cstring_to_fd(fileno(t_stream), p_arguments[i]);
		if (!t_sent || !startprocess_read_uint32_t_from_fd(fileno(t_stream), t_pid))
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

static void OXTS_startprocess_unix(OXTNameRef name, Open_mode mode, Boolean elevated)
{
	bool t_reading = mode == OM_READ || mode == OM_UPDATE;
	bool t_writing = mode == OM_APPEND || mode == OM_WRITE || mode == OM_UPDATE;

	OXTAutoStringRefAsUTF8String t_name;

	// What we read from the program, and what we write to it
	int t_from_program = -1;
	int t_to_program = -1;
	pid_t t_pid = 0;
	bool t_started = false;

	char **t_arguments;
	uint32_t t_argument_count;
	if (t_name . Lock(OXTNameGetString(name)) &&
		OXTUnixSplitCommandLine((char *)*t_name, t_arguments, t_argument_count))
	{
		if (elevated)
			t_started = startprocess_elevated(t_arguments, t_argument_count, t_pid, t_from_program, t_to_program);
		else
		{
			// [[ Bug 13622 ]] Make sure environ is appropriate (on Yosemite it can
			//    be borked).
			char **t_environment = fix_environ();

			OXTUnixProgram t_program;
			t_program.path = t_arguments[0];
			t_program.search_path = true;
			t_program.arguments = t_arguments;
			t_program.environment = t_environment;

			OXTUnixPipe t_input, t_output;
			t_started = OXTUnixStartProgramWithPipes(t_program, t_writing ? &t_input : nullptr, t_reading ? &t_output : nullptr, t_pid);
			t_to_program = t_input.TakeWriteEnd();
			t_from_program = t_output.TakeReadEnd();
			free(t_environment);
		}
		delete[] t_arguments;
	}

	uindex_t index;
	if (!t_started || !OXTprocesses.Add(name, mode, index))
	{
		if (t_from_program != -1)
			close(t_from_program);
		if (t_to_program != -1)
			close(t_to_program);
		OXTprocesses.GetHost()->SetResult("not opened");
		return;
	}
	
	// (-1 when there could be no process: it is in the list all the same, as
	// one that has ended)
	OXTprocesses[index].pid = t_pid == -1 ? 0 : t_pid;
	OXTS_checkprocesses();

	if (t_reading)
	{
		OXTS_mac_nodelay(t_from_program);
		OXTprocesses[index].ihandle = OXTsystem -> OpenFd(t_from_program, kOXTOpenFileModeRead);
	}
	else if (t_from_program != -1)
		close(t_from_program);
	if (t_writing)
		OXTprocesses[index].ohandle = OXTsystem -> OpenFd(t_to_program, kOXTOpenFileModeWrite);
	else if (t_to_program != -1)
		close(t_to_program);

	// (A program that has ended by now was opened all the same)
	if (t_pid == -1 || t_pid == 0)
		OXTprocesses.GetHost()->SetResult("not opened");
	else
		OXTprocesses.GetHost()->ClearResult();
}

///////////////////////////////////////////////////////////////////////////////

void OXTMacProcesses::SetEnv(OXTStringRef p_name, OXTStringRef p_value)
{
    OXTAutoStringRefAsUTF8String t_name, t_value;
    if (!t_name . Lock(p_name) || (p_value != NULL && !t_value . Lock(p_value)))
    {
        OXTNoMemoryTellScript();
        return;
    }

    if (p_value == NULL)
        unsetenv(*t_name);
    else
        OXTOrTellScript(setenv(*t_name, *t_value, True) == 0 || errno != ENOMEM);
}

bool OXTMacProcesses::GetEnv(OXTStringRef p_name, OXTStringRef& r_value)
{
    OXTAutoStringRefAsUTF8String t_name;
    if (!OXTOrTellScript(t_name . Lock(p_name)))
        return false;

    const char* t_env;
    t_env = getenv(*t_name);

    // We want to avoid returning something in case there was the environment variable
    // doesn't exist
    return t_env != nil &&
        OXTOrTellScript(OXTStringCreateWithBytes((byte_t*)t_env, strlen(t_env), kOXTStringEncodingUTF8, false, r_value)); //always returns NULL under CodeWarrier env.
}
