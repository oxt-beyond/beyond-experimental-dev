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
   Seth Morrow (2026), Mark Wieder (2026), Emily-Elizabeth Howard (2026) and
   Stam Kapetanakis (2026); its Git history and CHANGELOG.md say what
   changed. */

// The programs that the Linux engine starts. (These were in dsklnx.cpp.)

#include "lnxprefix.h"

#include "osspec.h"
#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"
#include "system.h"
#include "foundation.h"

#include "command-host.h"
#include "oxterror.h"
#include "oxtstring.h"
#include "engine-stop.h"
#include "dskunxwait.h"
#include "files-settings.h"
#include "nomemory.h"
#include "processtable.h"

#include "dsklnxprocess.h"
#include "dskunxprocess.h"
#include "dskunxprocesstable.h"

#include <sys/wait.h>
#include <fcntl.h>

// SN-2014-12-17: [[ Bug 14220 ]] Server should not wait put rather poll
#include <poll.h>

////////////////////////////////////////////////////////////////////////////////

Boolean OXTS_lnx_nodelay(int4 fd)
{
	return fcntl(fd, F_SETFL, (fcntl(fd, F_GETFL, 0) & O_APPEND) | O_NONBLOCK)
           >= 0;
}

// Reads what a shell command still has to write. r_stopped is whether
// Control-period has ended that.
static IO_stat OXTS_lnx_shellread(int fd, OXTUnixOutput& x_output, bool& r_stopped)
{
    r_stopped = false;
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
            OXTprocesses.GetHost()->KeepPlaying();

            // SN-2014-12-17: [[ Bug 14220 ]] The server wasn't waiting pre-7.0
#ifdef _SERVER
            pollfd t_poll_fd;
            t_poll_fd . fd = fd;
            t_poll_fd . events = POLLIN;
            t_poll_fd . revents = 0;

            // SN-2015-02-12: [[ Bug 14441 ]] poll might as well get signal interrupted
            //  and we don't want to miss the reading for that only reason.
            // OXT-Beyond, from HyperXTalk (Stam Kapetanakis, 2026-11-06):
            //  the old test went on looping after a poll that SUCCEEDED
            //  whenever errno held something other than EAGAIN, EINTR or
            //  EWOULDBLOCK, and errno there is only whatever came before
            //  (the read() above, OXTU_play, a signal handler). poll then
            //  answered 1 (POLLIN or POLLHUP) at once, every time, and the
            //  engine spun at 100% CPU. Now only a poll that was itself
            //  interrupted is tried again; one that failed outright ends
            //  the read as an error rather than looping on it. A poll that
            //  succeeds goes back to read() exactly as before.
            int t_result;
            do
            {
                t_result = poll(&t_poll_fd, 1, -1);
            }
            while (t_result == -1 && (errno == EINTR || errno == EAGAIN));

            if (t_result == -1)
                return IO_ERROR;
#else
            if (OXTprocesses.GetHost()->Wait(READ_INTERVAL, true))
            {
                // (every wait ends so in an engine that quits)
                r_stopped = !OXTEngineIsQuitting();
                return IO_ERROR;
            }
#endif
        }
    }
    return IO_NORMAL;
}

////////////////////////////////////////////////////////////////////////////////

static void add_system_error(const char *p_function)
{
    int t_error = errno;
    OXTeerror->add(EE_SYSTEM_FUNCTION, 0, 0, p_function);
    OXTeerror->add(EE_SYSTEM_CODE, 0, 0, t_error);
    OXTeerror->add(EE_SYSTEM_MESSAGE, 0, 0, strerror(t_error));
}

bool OXTLinuxProcesses::Shell(OXTStringRef p_filename, OXTDataRef& r_data, int& r_retcode)
{
    // OXT-Beyond: a command with a character that the system's encoding
    // does not have (a Chinese one, where that is ISO-8859-1) is an error.
    // The engine ended.
    OXTAutoStringRefAsSysString t_filename_sys;
    if (!t_filename_sys.Lock(p_filename))
        return false;

    IO_cleanprocesses();

    OXTAutoStringRefAsSysString t_shellcmd_sys;
    if (!t_shellcmd_sys.Lock(OXTFilesProcessSettings() . shell_command))
        return false;

    const char *t_arguments[] = { *t_shellcmd_sys, "-s", NULL };
    OXTUnixProgram t_shell;
    t_shell.path = *t_shellcmd_sys;
    t_shell.arguments = (char *const *)t_arguments;

    OXTUnixPipe t_to_shell, t_from_shell;
    pid_t t_shell_pid;
    if (!OXTUnixStartProgramWithPipes(t_shell, &t_to_shell, &t_from_shell, t_shell_pid))
    {
        add_system_error("pipe");
        // SN-2015-01-29: [[ Bug 14462 ]] Should return false, not true
        return false;
    }
    if (t_shell_pid == -1)
    {
        add_system_error("fork");
        // SN-2015-01-29: [[ Bug 14462 ]] Should return false, not true
        return false;
    }

    uindex_t index;
    if (!OXTprocesses.Add(OXTM_shell, OM_NEITHER, index))
        return false;
    OXTprocesses[index].pid = t_shell_pid;
    CheckProcesses();

    // The shell reads the command as it comes to each line of it, and what
    // it runs may write meanwhile
    OXTUnixOutput t_output;
    bool t_success = OXTUnixWriteAll(t_to_shell.GetWriteEnd(), *t_filename_sys, strlen(*t_filename_sys), t_from_shell.GetReadEnd(), t_output) &&
                     OXTUnixWriteAll(t_to_shell.GetWriteEnd(), "\n", 1, t_from_shell.GetReadEnd(), t_output);
    t_to_shell.CloseWriteEnd();

    bool t_stopped = false;
    if (t_success)
        t_success = OXTS_lnx_shellread(t_from_shell.GetReadEnd(), t_output, t_stopped) == IO_NORMAL;
    t_from_shell.CloseReadEnd();

    if (!t_success)
    {
        OXTeerror->add
        (EE_SHELL_ABORT, 0, 0);
        if (OXTprocesses[index].pid != 0)
            Kill(OXTprocesses[index].pid, SIGKILL);

        // OXT-Beyond: Control-period stops the script here, as on Windows and
        // macOS. Any other goes on, with what the command has written.
        if (t_stopped)
            return false;
    }

    size_t t_length = 0;
    byte_t *t_bytes = (byte_t *)t_output.Take(t_length);
    if (t_bytes == NULL)
        return false;
    if (!OXTDataCreateWithBytesAndRelease(t_bytes, t_length, r_data))
        return false;
    if (!t_success)
        return true;

    CheckProcesses();

    // SN-2015-02-09: [[ Bug 14441 ]] We want to avoid the waiting time
    //  that OXTScreen->wait can bring, and which was avoided in
    //  OXTPosixSystem::Shell
#ifdef _SERVER
    // From HyperXTalk (Stam Kapetanakis, pull request #650): the exit
    // code of the child is kept. CheckProcesses, just above, has usually
    // reaped the child already: it stored the exit code and set the slot's
    // pid to 0. The old code then called waitpid with that 0, which
    // waits for any child in the process group. With no other child it
    // failed and the status it had zeroed was stored, so the result
    // after shell() was always empty on the Linux server. With another
    // child still running (an open process) it answered 0, and the kill
    // that followed was kill(0, SIGKILL), which killed the whole process
    // group, the server itself included. With a pid of 0 there is
    // nothing left to wait for, and neither call is made.
    pid_t t_pid = OXTprocesses[index].pid;
    if (t_pid != 0)
    {
        int t_wait_stat = 0;
        pid_t t_wait_result;
        t_wait_result = waitpid(t_pid, &t_wait_stat, WNOHANG);

        // OXT-Beyond: a child closes its output as it exits, a moment
        // before it can be reaped, so one that has just ended may not be
        // reapable yet. Give it up to 20 ms (polled each millisecond)
        // before it is taken for one that runs on, so that its own exit
        // code is reported, not the one of the kill below.
        for (int t_try = 0; t_wait_result == 0 && t_try < 20; t_try++)
        {
            usleep(1000);
            t_wait_result = waitpid(t_pid, &t_wait_stat, WNOHANG);
        }

        if (t_wait_result == 0)
        {
            // It has closed its output but has not gone yet. Do not wait
            // for it to finish in its own time (bug 14441).
            Kill(t_pid, SIGKILL);
            do
            {
                t_wait_result = waitpid(t_pid, &t_wait_stat, 0);
            }
            while (t_wait_result == -1 && errno == EINTR);
        }

        // Only a status this waitpid collected is stored; any other
        // answer leaves the exit code as CheckProcesses stored it.
        if (t_wait_result == t_pid)
            OXTprocesses[index].retcode = WEXITSTATUS(t_wait_stat);

        // The child is gone, so its pid is forgotten: left in the table,
        // every later CheckProcesses would waitpid for a process that is
        // no longer a child.
        OXTprocesses[index].pid = 0;
    }
#else

    if (OXTprocesses[index].pid != 0)
    {
        uint2 count = SHELL_COUNT;
        while (count--)
        {
            if (OXTprocesses.GetHost()->Wait(SHELL_INTERVAL, false))
            {
                if (OXTprocesses[index].pid != 0)
                    Kill(OXTprocesses[index].pid, SIGKILL);
                // SN-2015-01-29: [[ Bug 14462 ]] Should return false, not true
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
#endif

    r_retcode = OXTprocesses[index].retcode;
    return true;
}

void OXTLinuxProcesses::CheckProcesses(void)
{
    OXTUnixCheckProcesses();
}

// In the place of a program whose name, or what it is to open, could not be put into
// the system's encoding
static bool start_no_program(const OXTUnixProgram& p_program, OXTUnixPipe *x_input, OXTUnixPipe *x_output, pid_t& r_pid)
{
    // There was no memory for it: nothing is started, and the script is told
    if (OXTNoMemoryIsWhy())
        return OXTOrTellScript(false);

    // OXT-Beyond: with a character that the system's encoding does not have,
    // this is a program that is not there. The engine ended.
    return OXTUnixStartProgramWithPipes(p_program, x_input, x_output, r_pid);
}

// Starts p_name, a command line. With p_doc, p_name is a program, and p_doc the
// one argument it gets.
static bool start_program(OXTNameRef p_name, OXTStringRef p_doc, OXTUnixPipe *x_input, OXTUnixPipe *x_output, pid_t& r_pid)
{
    OXTUnixProgram t_program;
    t_program.search_path = true;

    OXTAutoStringRefAsSysString t_name_sys;
    if (!t_name_sys.Lock(OXTNameGetString(p_name)))
        return start_no_program(t_program, x_input, x_output, r_pid);

    if (p_doc != NULL && OXTStringGetNativeCharAtIndex(p_doc, 0) != '\0')
    {
        OXTAutoStringRefAsSysString t_doc_sys;
        if (!t_doc_sys.Lock(p_doc))
            return start_no_program(t_program, x_input, x_output, r_pid);

        const char *t_arguments[] = { *t_name_sys, *t_doc_sys, NULL };
        t_program.path = t_arguments[0];
        t_program.arguments = (char *const *)t_arguments;
        return OXTUnixStartProgramWithPipes(t_program, x_input, x_output, r_pid);
    }

    OXTAutoCustomPointer<char, OXTCStringFree> t_line;
    char **t_arguments;
    uint32_t t_count;
    if (!OXTOrTellScript(OXTCStringClone(*t_name_sys, &t_line) &&
                         OXTUnixSplitCommandLine(*t_line, t_arguments, t_count)))
        return false;
    t_program.path = t_arguments[0];
    t_program.arguments = t_arguments;
    bool t_started = OXTUnixStartProgramWithPipes(t_program, x_input, x_output, r_pid);
    delete[] t_arguments;
    return t_started;
}

bool OXTLinuxProcesses::StartProcess(OXTNameRef p_name, OXTStringRef p_doc, intenum_t p_mode, Boolean p_elevated)
{
    bool t_reading = p_mode == OM_READ || p_mode == OM_UPDATE;
    bool t_writing = p_mode == OM_APPEND || p_mode == OM_WRITE || p_mode == OM_UPDATE;

    // What the engine reads from the program, and what it writes to it
    int t_from_program = -1;
    int t_to_program = -1;
    pid_t t_pid;
    if (!p_elevated)
    {
        OXTUnixPipe t_input, t_output;
        if (!start_program(p_name, p_doc, t_writing ? &t_input : NULL, t_reading ? &t_output : NULL, t_pid))
            return false;
        t_to_program = t_input.TakeWriteEnd();
        t_from_program = t_output.TakeReadEnd();
    }
    else
    {
        extern bool OXTSystemOpenElevatedProcess(OXTStringRef p_command, int32_t& r_pid, int32_t& r_input_fd, int32_t& r_output_fd);
        if (!OXTSystemOpenElevatedProcess(OXTNameGetString(p_name), t_pid, t_from_program, t_to_program))
            return false;
        OXTUnixSetCloseOnExec(t_from_program);
        OXTUnixSetCloseOnExec(t_to_program);
        if (!t_reading)
            close(t_from_program);
        if (!t_writing)
            close(t_to_program);
    }

    uindex_t index;
    if (!OXTOrTellScript(OXTprocesses.Add(p_name, (Open_mode)p_mode, index)))
    {
        if (t_reading)
            close(t_from_program);
        if (t_writing)
            close(t_to_program);
        return false;
    }
    // (-1 when there could be no process: it is in the list all the same, as
    // one that has ended)
    OXTprocesses[index].pid = t_pid == -1 ? 0 : t_pid;
    CheckProcesses();

    if (t_reading)
    {
        OXTS_lnx_nodelay(t_from_program);
        OXTprocesses[index].ihandle = OpenFd(t_from_program, kOXTOpenFileModeRead);
    }
    if (t_writing)
        OXTprocesses[index].ohandle = OpenFd(t_to_program, kOXTOpenFileModeWrite);

    return t_pid != -1;
}

void OXTLinuxProcesses::CloseProcess(uint2 p_index)
{
    OXTUnixCloseProcess(p_index);
}

void OXTLinuxProcesses::Kill(int4 p_pid, int4 p_sig)
{
    // A process that has ended has the ID 0 here. To kill() that is every
    // process of the engine's group, the engine itself among them; a number
    // below it is a group, or every process there is.
    if (p_pid <= 0)
        return;

    kill(p_pid, p_sig);
}

void OXTLinuxProcesses::KillAll(void)
{
    OXTUnixKillAllProcesses();
}

////////////////////////////////////////////////////////////////////////////////

void OXTLinuxProcesses::SetEnv(OXTStringRef p_name, OXTStringRef p_value)
{
    // OXT-Beyond: with a character that the system's encoding does not
    // have (a Chinese one, where that is ISO-8859-1) nothing is set, and
    // GetEnv below has no such variable. The engine ended.
    // (Without memory for it nothing is set either, and the script is told.)
    OXTAutoStringRefAsSysString t_name, t_value;
    if (!t_name.Lock(p_name) || (p_value != nil && !t_value.Lock(p_value)))
        OXTOrTellIfNoMemory(false);
    else if (p_value == nil)
        unsetenv(*t_name);
    else
        OXTOrTellScript(setenv(*t_name, *t_value, True) == 0 || errno != ENOMEM);
}

bool OXTLinuxProcesses::GetEnv(OXTStringRef p_name, OXTStringRef& r_value)
{
    OXTAutoStringRefAsSysString t_name;
    if (!t_name.Lock(p_name))
        return false;

    char *t_env_value = getenv(*t_name);
    // We need to know whethere we actually got an environment variable
    // or if it defaulted to an empty stringref because the env variable
    // was unset
    // OXT-Beyond: a value that is no text in the system's encoding was as
    // none, and $_GET empty for a page whose address had such bytes
    return t_env_value != nil && OXTOrTellScript(OXTStringCreateWithSysStringLossy(t_env_value, r_value));
}
