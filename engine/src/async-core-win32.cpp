/* Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

/* Background jobs, what only Windows does: the threads, the files and the
 * processes of async-core.cpp. */

#include "async-core-system.h"

#include <process.h>
#include <stdio.h>
#include <wchar.h>

namespace OXTAsync
{

////////////////////////////////////////////////////////////////////////////////
//
//  THREAD, CLOCK
//

uint64_t
NowMs(void)
{
	return GetTickCount64();
}

static unsigned __stdcall
ThreadMain(void *p_start)
{
	ThreadRun(static_cast<ThreadStart *>(p_start));
	return 0;
}

bool
ThreadBegin(ThreadStart *p_start)
{
	uintptr_t t_thread = _beginthreadex(nullptr, 0, ThreadMain, p_start, 0,
	                                    nullptr);
	if (t_thread == 0)
		return false;
	CloseHandle(reinterpret_cast<HANDLE>(t_thread));
	return true;
}

////////////////////////////////////////////////////////////////////////////////
//
//  PATHS
//

/* UTF-8 to UTF-16 (nullptr if it is not UTF-8, or there is no memory) */
static wchar_t *
WideFromUTF8(const char *p_string)
{
	int t_size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, p_string,
	                                 -1, nullptr, 0);
	if (t_size <= 0)
		return nullptr;
	wchar_t *t_wide =
			static_cast<wchar_t *>(malloc(sizeof(wchar_t) * (size_t)t_size));
	if (t_wide == nullptr)
		return nullptr;
	if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, p_string, -1,
	                        t_wide, t_size) <= 0)
	{
		free(t_wide);
		return nullptr;
	}
	return t_wide;
}

/* UTF-16 to UTF-8, appended to a buffer */
static bool
BufferAppendWide(Buffer& x_buffer, const wchar_t *p_wide)
{
	int t_size = WideCharToMultiByte(CP_UTF8, 0, p_wide, -1, nullptr, 0,
	                                 nullptr, nullptr);
	if (t_size <= 0)
		return false;
	if (!BufferReserve(x_buffer, (size_t)t_size))
		return false;
	if (WideCharToMultiByte(CP_UTF8, 0, p_wide, -1,
	                        x_buffer.bytes + x_buffer.length, t_size,
	                        nullptr, nullptr) <= 0)
		return false;
	/* Without the NUL that was converted too */
	x_buffer.length += (size_t)t_size - 1;
	return true;
}

PathChar *
PathCopy(const char *p_path)
{
	return WideFromUTF8(p_path);
}

////////////////////////////////////////////////////////////////////////////////
//
//  FILE JOBS
//

void
RunReadFile(Core *p_core, Job *p_job, Outcome& r_outcome)
{
	HANDLE t_file = CreateFileW(
			p_job->path, GENERIC_READ,
			FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
			OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN,
			nullptr);
	if (t_file == INVALID_HANDLE_VALUE)
	{
		OutcomeFail(r_outcome, kOXTAsyncErrorOpen, GetLastError());
		return;
	}

	uint64_t t_total = 0;
	LARGE_INTEGER t_size;
	if (GetFileType(t_file) == FILE_TYPE_DISK && GetFileSizeEx(t_file, &t_size))
		t_total = (uint64_t)t_size.QuadPart;
	if (t_total > kOXTAsyncDataLimit)
	{
		OutcomeFail(r_outcome, kOXTAsyncErrorTooLarge, 0);
		CloseHandle(t_file);
		return;
	}
	JobSetProgress(p_core, p_job, 0, t_total);

	Buffer t_buffer;
	BufferInit(t_buffer);

	bool t_success = true;
	if (!BufferReserve(t_buffer, t_total > 0 ? (size_t)t_total + 1 : 65536))
		t_success = OutcomeFail(r_outcome, kOXTAsyncErrorOutOfMemory, 0);

	while (t_success)
	{
		if (p_job->cancelled.load())
		{
			t_success = OutcomeFail(r_outcome, kOXTAsyncErrorCancelled, 0);
			break;
		}

		if (t_buffer.length == t_buffer.capacity &&
		    !BufferReserve(t_buffer, 65536))
		{
			t_success = OutcomeFail(r_outcome,
			                        t_buffer.length >= kOXTAsyncDataLimit - 65536
			                                ? kOXTAsyncErrorTooLarge
			                                : kOXTAsyncErrorOutOfMemory, 0);
			break;
		}

		size_t t_want = t_buffer.capacity - t_buffer.length;
		if (t_want > kOXTAsyncFileChunk)
			t_want = kOXTAsyncFileChunk;

		DWORD t_read = 0;
		if (!ReadFile(t_file, t_buffer.bytes + t_buffer.length, (DWORD)t_want,
		              &t_read, nullptr))
		{
			DWORD t_error = GetLastError();
			/* A pipe ends this way */
			if (t_error == ERROR_BROKEN_PIPE || t_error == ERROR_HANDLE_EOF)
				break;
			t_success = OutcomeFail(r_outcome, kOXTAsyncErrorRead, t_error);
			break;
		}
		if (t_read == 0)
			break;

		t_buffer.length += t_read;
		JobSetProgress(p_core, p_job, t_buffer.length, t_total);
	}

	CloseHandle(t_file);

	if (t_success)
		r_outcome.data = BufferTake(t_buffer, r_outcome.length);
	else
		BufferFree(t_buffer);
}

void
RunWriteFile(Core *p_core, Job *p_job, Outcome& r_outcome)
{
	JobSetProgress(p_core, p_job, 0, p_job->length);

	/* Shared as the engine's own files are (OXTS_open): a file that a script
	 * has open, or that another append is being written to, can be opened */
	HANDLE t_file = CreateFileW(
			p_job->path, p_job->append ? FILE_APPEND_DATA : GENERIC_WRITE,
			FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
			p_job->append ? OPEN_ALWAYS : CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
			nullptr);
	if (t_file == INVALID_HANDLE_VALUE)
	{
		OutcomeFail(r_outcome, kOXTAsyncErrorOpen, GetLastError());
		return;
	}

	const char *t_bytes = static_cast<const char *>(p_job->bytes);
	size_t t_offset = 0;
	bool t_success = true;
	while (t_offset < p_job->length)
	{
		if (p_job->cancelled.load())
		{
			t_success = OutcomeFail(r_outcome, kOXTAsyncErrorCancelled, 0);
			break;
		}

		size_t t_want = p_job->length - t_offset;
		if (t_want > kOXTAsyncFileChunk)
			t_want = kOXTAsyncFileChunk;

		DWORD t_written = 0;
		if (!WriteFile(t_file, t_bytes + t_offset, (DWORD)t_want, &t_written,
		               nullptr))
		{
			t_success = OutcomeFail(r_outcome, kOXTAsyncErrorWrite,
			                        GetLastError());
			break;
		}

		t_offset += t_written;
		JobSetProgress(p_core, p_job, t_offset, p_job->length);
	}

	if (!CloseHandle(t_file) && t_success)
		OutcomeFail(r_outcome, kOXTAsyncErrorWrite, GetLastError());
}

struct CopyProgress
{
	Core *core;
	Job *job;
};

static DWORD CALLBACK
CopyProgressRoutine(LARGE_INTEGER p_total, LARGE_INTEGER p_done,
                    LARGE_INTEGER, LARGE_INTEGER, DWORD, DWORD, HANDLE,
                    HANDLE, LPVOID p_context)
{
	CopyProgress *t_progress = static_cast<CopyProgress *>(p_context);
	JobSetProgress(t_progress->core, t_progress->job,
	               (uint64_t)p_done.QuadPart, (uint64_t)p_total.QuadPart);
	return t_progress->job->cancelled.load() ? PROGRESS_CANCEL
	                                         : PROGRESS_CONTINUE;
}

void
RunCopyFile(Core *p_core, Job *p_job, Outcome& r_outcome)
{
	if (p_job->cancelled.load())
	{
		OutcomeFail(r_outcome, kOXTAsyncErrorCancelled, 0);
		return;
	}

	/* The system's own copy: it brings the times and attributes, tells how
	 * far it is, and removes what it wrote when it is told to stop */
	CopyProgress t_progress = {p_core, p_job};
	BOOL t_cancel = FALSE;
	if (CopyFileExW(p_job->path, p_job->other_path, CopyProgressRoutine,
	                &t_progress, &t_cancel, 0))
		return;

	DWORD t_error = GetLastError();
	if (t_error == ERROR_REQUEST_ABORTED || p_job->cancelled.load())
	{
		/* Wine's copy leaves what it wrote; Windows has removed it */
		DeleteFileW(p_job->other_path);
		OutcomeFail(r_outcome, kOXTAsyncErrorCancelled, 0);
		return;
	}

	/* The system does not say which of the two files it was, or whether it
	 * was opening, reading or writing that failed: the errors of a file
	 * that is not there or may not be used are "can't open", the rest
	 * "can't write" */
	switch (t_error)
	{
	case ERROR_FILE_NOT_FOUND:
	case ERROR_PATH_NOT_FOUND:
	case ERROR_ACCESS_DENIED:
	case ERROR_SHARING_VIOLATION:
	case ERROR_INVALID_NAME:
	case ERROR_BAD_PATHNAME:
	case ERROR_BAD_NETPATH:
	case ERROR_INVALID_DRIVE:
	case ERROR_DIRECTORY:
		OutcomeFail(r_outcome, kOXTAsyncErrorOpen, t_error);
		break;
	default:
		OutcomeFail(r_outcome, kOXTAsyncErrorWrite, t_error);
		break;
	}
}

bool
ListFolderRead(const PathChar *p_folder, ListEntries& r_entries,
               uint32_t& r_code, bool& r_no_memory)
{
	/* The folder's path with "\*" after it */
	size_t t_length = wcslen(p_folder);
	wchar_t *t_pattern =
			static_cast<wchar_t *>(malloc(sizeof(wchar_t) * (t_length + 3)));
	if (t_pattern == nullptr)
	{
		r_no_memory = true;
		return false;
	}
	memcpy(t_pattern, p_folder, sizeof(wchar_t) * t_length);
	if (t_length > 0 && p_folder[t_length - 1] != L'\\' &&
	    p_folder[t_length - 1] != L'/' && p_folder[t_length - 1] != L':')
		t_pattern[t_length++] = L'\\';
	t_pattern[t_length++] = L'*';
	t_pattern[t_length] = L'\0';

	WIN32_FIND_DATAW t_data;
	HANDLE t_find = FindFirstFileExW(t_pattern, FindExInfoBasic, &t_data,
	                                 FindExSearchNameMatch, nullptr,
	                                 FIND_FIRST_EX_LARGE_FETCH);
	free(t_pattern);
	if (t_find == INVALID_HANDLE_VALUE)
	{
		r_code = GetLastError();
		/* The root of an empty drive has not even "." */
		return r_code == ERROR_FILE_NOT_FOUND;
	}

	bool t_success = true;
	do
	{
		if (wcscmp(t_data.cFileName, L".") == 0 ||
		    wcscmp(t_data.cFileName, L"..") == 0)
			continue;

		Buffer t_name;
		BufferInit(t_name);
		if (!BufferAppendWide(t_name, t_data.cFileName) ||
		    !BufferAppend(t_name, "", 1))
		{
			BufferFree(t_name);
			r_no_memory = true;
			t_success = false;
			break;
		}

		/* A junction or a link to a folder is a folder that is not entered */
		bool t_folder =
				(t_data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
		bool t_enter = t_folder &&
				(t_data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) == 0;

		if (strchr(t_name.bytes, '\n') != nullptr)
		{
			BufferFree(t_name);
			continue;
		}

		if (!ListEntriesAdd(r_entries, t_name.bytes, t_folder, t_enter))
		{
			r_no_memory = true;
			t_success = false;
			break;
		}
	}
	while (FindNextFileW(t_find, &t_data));

	if (t_success && GetLastError() != ERROR_NO_MORE_FILES)
	{
		r_code = GetLastError();
		t_success = false;
	}

	FindClose(t_find);
	return t_success;
}

PathChar *
ListFolderChild(const PathChar *p_folder, const char *p_name)
{
	wchar_t *t_name = WideFromUTF8(p_name);
	if (t_name == nullptr)
		return nullptr;

	size_t t_folder_length = wcslen(p_folder);
	size_t t_name_length = wcslen(t_name);
	wchar_t *t_child = static_cast<wchar_t *>(
			malloc(sizeof(wchar_t) * (t_folder_length + t_name_length + 2)));
	if (t_child != nullptr)
	{
		memcpy(t_child, p_folder, sizeof(wchar_t) * t_folder_length);
		if (t_folder_length > 0 && p_folder[t_folder_length - 1] != L'\\' &&
		    p_folder[t_folder_length - 1] != L'/' &&
		    p_folder[t_folder_length - 1] != L':')
			t_child[t_folder_length++] = L'\\';
		memcpy(t_child + t_folder_length, t_name,
		       sizeof(wchar_t) * (t_name_length + 1));
	}
	free(t_name);
	return t_child;
}

////////////////////////////////////////////////////////////////////////////////
//
//  PROCESSES
//

void
ProcessClear(Process *x_process)
{
	x_process->in_pipe = INVALID_HANDLE_VALUE;
	x_process->out_pipe = INVALID_HANDLE_VALUE;
	x_process->err_pipe = INVALID_HANDLE_VALUE;
}

void
ProcessWake(Process *p_process)
{
	if (p_process->wake_event != nullptr)
		SetEvent(p_process->wake_event);
}

void
ProcessKill(Process *p_process)
{
	if (p_process->killed || p_process->collected)
		return;
	p_process->killed = true;

	if (p_process->job_object != nullptr)
		TerminateJobObject(p_process->job_object, 1);
	else if (p_process->process != nullptr)
		TerminateProcess(p_process->process, 1);
}

/* The number of pipes made, for their names. The main thread's. */
static unsigned long s_pipe_serial = 0;

/* A pipe whose one end is ours, opened so that it can be waited on with
 * others, and whose other end is an ordinary handle for the program to
 * inherit. (CreatePipe gives two ends that can only be waited on by
 * reading them, which cannot be interrupted.) */
static bool
MakePipe(bool p_ours_reads, HANDLE& r_ours, HANDLE& r_theirs)
{
	wchar_t t_name[80];
	s_pipe_serial += 1;
	_snwprintf(t_name, 80, L"\\\\.\\pipe\\oxt-async-%lu-%lu",
	           (unsigned long)GetCurrentProcessId(), s_pipe_serial);
	t_name[79] = L'\0';

	r_ours = CreateNamedPipeW(
			t_name,
			(p_ours_reads ? PIPE_ACCESS_INBOUND : PIPE_ACCESS_OUTBOUND) |
					FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE,
			PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT |
					PIPE_REJECT_REMOTE_CLIENTS,
			1, 65536, 65536, 0, nullptr);
	if (r_ours == INVALID_HANDLE_VALUE)
		return false;

	SECURITY_ATTRIBUTES t_inherit;
	t_inherit.nLength = sizeof(t_inherit);
	t_inherit.lpSecurityDescriptor = nullptr;
	t_inherit.bInheritHandle = TRUE;
	r_theirs = CreateFileW(
			t_name,
			p_ours_reads ? (GENERIC_WRITE | FILE_READ_ATTRIBUTES)
			             : (GENERIC_READ | FILE_WRITE_ATTRIBUTES),
			0, &t_inherit, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (r_theirs == INVALID_HANDLE_VALUE)
	{
		DWORD t_error = GetLastError();
		CloseHandle(r_ours);
		r_ours = INVALID_HANDLE_VALUE;
		SetLastError(t_error);
		return false;
	}
	return true;
}

static void
CloseIfOpen(HANDLE& x_handle)
{
	if (x_handle != INVALID_HANDLE_VALUE && x_handle != nullptr)
		CloseHandle(x_handle);
	x_handle = INVALID_HANDLE_VALUE;
}

/* Start the program. On the main thread. */
bool
ProcessSpawn(Process *x_process, const OXTAsyncProcessOptions& p_options,
             uint32_t& r_code)
{
	wchar_t *t_command = p_options.command_line != nullptr
			? WideFromUTF8(p_options.command_line) : nullptr;
	if (t_command == nullptr)
	{
		r_code = ERROR_INVALID_PARAMETER;
		return false;
	}

	HANDLE t_in_theirs = INVALID_HANDLE_VALUE;
	HANDLE t_out_theirs = INVALID_HANDLE_VALUE;
	HANDLE t_err_theirs = INVALID_HANDLE_VALUE;

	bool t_success =
			MakePipe(false, x_process->in_pipe, t_in_theirs) &&
			MakePipe(true, x_process->out_pipe, t_out_theirs) &&
			(x_process->merge ||
			 MakePipe(true, x_process->err_pipe, t_err_theirs));
	if (t_success)
	{
		x_process->wake_event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
		t_success = x_process->wake_event != nullptr;
	}
	if (!t_success)
		r_code = GetLastError();

	PROCESS_INFORMATION t_info;
	ZeroMemory(&t_info, sizeof(t_info));
	if (t_success)
	{
		/* The program inherits these handles and no other of the engine's */
		HANDLE t_inherit[3];
		DWORD t_inherit_count = 0;
		t_inherit[t_inherit_count++] = t_in_theirs;
		t_inherit[t_inherit_count++] = t_out_theirs;
		if (!x_process->merge)
			t_inherit[t_inherit_count++] = t_err_theirs;

		LPPROC_THREAD_ATTRIBUTE_LIST t_attributes = nullptr;
		SIZE_T t_attributes_size = 0;
		InitializeProcThreadAttributeList(nullptr, 1, 0, &t_attributes_size);
		if (t_attributes_size > 0)
			t_attributes = static_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(
					malloc(t_attributes_size));
		bool t_listed = false;
		if (t_attributes != nullptr &&
		    InitializeProcThreadAttributeList(t_attributes, 1, 0,
		                                      &t_attributes_size))
		{
			t_listed = UpdateProcThreadAttribute(
					t_attributes, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
					t_inherit, t_inherit_count * sizeof(HANDLE), nullptr,
					nullptr) != 0;
			if (!t_listed)
				DeleteProcThreadAttributeList(t_attributes);
		}

		/* Suspended, so that it is in its job object before it runs and
		 * can start nothing outside it */
		for (int t_attempt = 0; t_attempt < 2; t_attempt++)
		{
			STARTUPINFOEXW t_startup;
			ZeroMemory(&t_startup, sizeof(t_startup));
			t_startup.StartupInfo.cb = t_listed ? sizeof(STARTUPINFOEXW)
			                                    : sizeof(STARTUPINFOW);
			t_startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
			if (p_options.hide_window)
			{
				t_startup.StartupInfo.dwFlags |= STARTF_USESHOWWINDOW;
				t_startup.StartupInfo.wShowWindow = SW_HIDE;
			}
			t_startup.StartupInfo.hStdInput = t_in_theirs;
			t_startup.StartupInfo.hStdOutput = t_out_theirs;
			t_startup.StartupInfo.hStdError =
					x_process->merge ? t_out_theirs : t_err_theirs;
			t_startup.lpAttributeList = t_listed ? t_attributes : nullptr;

			t_success = CreateProcessW(
					nullptr, t_command, nullptr, nullptr, TRUE,
					p_options.creation_flags | CREATE_SUSPENDED |
							(t_listed ? EXTENDED_STARTUPINFO_PRESENT : 0),
					nullptr, nullptr, &t_startup.StartupInfo, &t_info) != 0;
			if (t_success)
				break;

			r_code = GetLastError();
			/* Once more without the list, where the system will not have
			 * it; any other error is the program's */
			if (!t_listed || (r_code != ERROR_INVALID_PARAMETER &&
			                  r_code != ERROR_NOT_SUPPORTED))
				break;
			DeleteProcThreadAttributeList(t_attributes);
			t_listed = false;
		}

		if (t_listed)
			DeleteProcThreadAttributeList(t_attributes);
		free(t_attributes);
	}

	free(t_command);
	CloseIfOpen(t_in_theirs);
	CloseIfOpen(t_out_theirs);
	CloseIfOpen(t_err_theirs);

	if (!t_success)
	{
		CloseIfOpen(x_process->in_pipe);
		CloseIfOpen(x_process->out_pipe);
		CloseIfOpen(x_process->err_pipe);
		if (x_process->wake_event != nullptr)
			CloseHandle(x_process->wake_event);
		x_process->wake_event = nullptr;
		return false;
	}

	/* The job object is how the process is killed with those it starts. A
	 * process may still leave it where it asks to, as it may without one. */
	x_process->job_object = CreateJobObjectW(nullptr, nullptr);
	if (x_process->job_object != nullptr)
	{
		JOBOBJECT_EXTENDED_LIMIT_INFORMATION t_limits;
		ZeroMemory(&t_limits, sizeof(t_limits));
		t_limits.BasicLimitInformation.LimitFlags =
				JOB_OBJECT_LIMIT_BREAKAWAY_OK;
		SetInformationJobObject(x_process->job_object,
		                        JobObjectExtendedLimitInformation, &t_limits,
		                        sizeof(t_limits));
		if (!AssignProcessToJobObject(x_process->job_object, t_info.hProcess))
		{
			CloseHandle(x_process->job_object);
			x_process->job_object = nullptr;
		}
	}

	x_process->process = t_info.hProcess;
	ResumeThread(t_info.hThread);
	CloseHandle(t_info.hThread);
	return true;
}

void
ProcessAbandon(Process *x_process)
{
	if (x_process->job_object != nullptr)
		TerminateJobObject(x_process->job_object, 1);
	else
		TerminateProcess(x_process->process, 1);
	x_process->collected = true;

	CloseIfOpen(x_process->in_pipe);
	CloseIfOpen(x_process->out_pipe);
	CloseIfOpen(x_process->err_pipe);
	CloseHandle(x_process->process);
	x_process->process = nullptr;
	if (x_process->job_object != nullptr)
		CloseHandle(x_process->job_object);
	x_process->job_object = nullptr;
	CloseHandle(x_process->wake_event);
	x_process->wake_event = nullptr;
}

/* One of the process's pipes that is read */
struct PipeReader
{
	HANDLE *pipe;
	int stream;
	OVERLAPPED overlapped;
	char *buffer;
	/* A read has been started and its end not seen */
	bool reading;
	/* The pipe has ended, or there is none */
	bool ended;
};

static bool
PipeReaderInit(PipeReader& r_reader, HANDLE *p_pipe, int p_stream)
{
	ZeroMemory(&r_reader, sizeof(r_reader));
	r_reader.pipe = p_pipe;
	r_reader.stream = p_stream;
	r_reader.ended = *p_pipe == INVALID_HANDLE_VALUE;
	if (r_reader.ended)
		return true;
	r_reader.buffer = static_cast<char *>(malloc(kOXTAsyncPipeChunk));
	r_reader.overlapped.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
	return r_reader.buffer != nullptr && r_reader.overlapped.hEvent != nullptr;
}

static void
PipeReaderStart(PipeReader& x_reader)
{
	if (x_reader.ended || x_reader.reading)
		return;
	/* A read that is done at once has signalled the event too: both are
	 * taken up in PipeReaderFinish */
	if (ReadFile(*x_reader.pipe, x_reader.buffer, (DWORD)kOXTAsyncPipeChunk,
	             nullptr, &x_reader.overlapped) ||
	    GetLastError() == ERROR_IO_PENDING)
		x_reader.reading = true;
	else
		x_reader.ended = true;
}

/* Take up a read that is done, if it is */
static void
PipeReaderFinish(PipeReader& x_reader, ProcessOutput& x_output)
{
	if (!x_reader.reading ||
	    WaitForSingleObject(x_reader.overlapped.hEvent, 0) != WAIT_OBJECT_0)
		return;

	DWORD t_read = 0;
	if (GetOverlappedResult(*x_reader.pipe, &x_reader.overlapped, &t_read,
	                        FALSE))
	{
		x_reader.reading = false;
		ProcessOutputTake(x_output, x_reader.stream, x_reader.buffer, t_read);
	}
	else if (GetLastError() != ERROR_IO_INCOMPLETE)
	{
		/* The end: every process that had the other end has closed it */
		x_reader.reading = false;
		x_reader.ended = true;
	}
}

/* Stop a read or write that has not finished and wait until it has, so
 * that its buffer and event can go */
static void
CancelPending(HANDLE p_pipe, OVERLAPPED& x_overlapped, bool& x_pending)
{
	if (!x_pending)
		return;
	CancelIo(p_pipe);
	DWORD t_count = 0;
	GetOverlappedResult(p_pipe, &x_overlapped, &t_count, TRUE);
	x_pending = false;
}

void
ProcessThread(void *p_argument)
{
	ProcessThreadStart *t_start =
			static_cast<ProcessThreadStart *>(p_argument);
	Core *t_core = t_start->core;
	Job *t_job = t_start->job;
	free(t_start);

	Process *t_process = t_job->process;

	ProcessOutput t_output;
	t_output.core = t_core;
	t_output.job = t_job;
	BufferInit(t_output.gathered[0]);
	BufferInit(t_output.gathered[1]);
	t_output.total = 0;
	t_output.failed = false;

	/* (Both are ended below, whether they could begin or not) */
	PipeReader t_out, t_err;
	bool t_has_out = PipeReaderInit(t_out, &t_process->out_pipe, 1);
	bool t_has_err = PipeReaderInit(t_err, &t_process->err_pipe, 2);
	if (!t_has_out || !t_has_err)
		t_output.failed = true;

	char *t_write_buffer = static_cast<char *>(malloc(kOXTAsyncPipeChunk));
	OVERLAPPED t_write;
	ZeroMemory(&t_write, sizeof(t_write));
	t_write.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
	bool t_writing = false;
	if (t_write_buffer == nullptr || t_write.hEvent == nullptr)
		t_output.failed = true;

	bool t_stopping = false;
	uint64_t t_stop_at = 0;

	for (;;)
	{
		if (t_output.failed && !t_stopping)
		{
			t_core->lock.Enter();
			ProcessKill(t_process);
			t_core->lock.Leave();
		}
		if ((t_output.failed || t_job->cancelled.load()) && !t_stopping)
		{
			t_stopping = true;
			t_stop_at = NowMs() + kOXTAsyncCancelGraceMs;
		}
		if (t_output.failed)
			break;

		ProcessTurn t_turn;
		ProcessTurnBegin(t_core, t_process, !t_writing, t_write_buffer,
		                 t_turn);

		if ((t_turn.close_input || t_stopping) &&
		    t_process->in_pipe != INVALID_HANDLE_VALUE)
		{
			CancelPending(t_process->in_pipe, t_write, t_writing);
			CloseIfOpen(t_process->in_pipe);
			ProcessInputClosed(t_core, t_process);
			t_turn.write_length = 0;
		}

		/* With nothing more to read, the process may still be reading what
		 * it is given (its output goes to a file, or it closed it): it is
		 * given it until its input is closed, by the script, by the process
		 * or by its ending */
		if (t_out.ended && t_err.ended &&
		    (t_process->in_pipe == INVALID_HANDLE_VALUE ||
		     WaitForSingleObject(t_process->process, 0) == WAIT_OBJECT_0))
			break;

		DWORD t_timeout = INFINITE;
		if (t_stopping)
		{
			uint64_t t_now = NowMs();
			if (t_now >= t_stop_at)
				break;
			t_timeout = (DWORD)(t_stop_at - t_now);
		}

		if (!t_turn.throttled)
		{
			PipeReaderStart(t_out);
			PipeReaderStart(t_err);
			if (t_out.ended && t_err.ended &&
			    t_process->in_pipe == INVALID_HANDLE_VALUE)
				break;
		}

		if (t_turn.write_length > 0 &&
		    t_process->in_pipe != INVALID_HANDLE_VALUE)
		{
			if (WriteFile(t_process->in_pipe, t_write_buffer,
			              (DWORD)t_turn.write_length, nullptr, &t_write) ||
			    GetLastError() == ERROR_IO_PENDING)
				t_writing = true;
			else
			{
				/* The process has closed its input, or has ended */
				CloseIfOpen(t_process->in_pipe);
				ProcessInputClosed(t_core, t_process);
			}
		}

		HANDLE t_handles[4];
		DWORD t_count = 0;
		t_handles[t_count++] = t_process->wake_event;
		if (t_out.reading)
			t_handles[t_count++] = t_out.overlapped.hEvent;
		if (t_err.reading)
			t_handles[t_count++] = t_err.overlapped.hEvent;
		if (t_writing)
			t_handles[t_count++] = t_write.hEvent;
		/* (the process's ending is then all that tells of it) */
		if (t_out.ended && t_err.ended)
			t_handles[t_count++] = t_process->process;

		if (WaitForMultipleObjects(t_count, t_handles, FALSE, t_timeout) ==
		    WAIT_FAILED)
			break;

		PipeReaderFinish(t_out, t_output);
		PipeReaderFinish(t_err, t_output);

		if (t_writing &&
		    WaitForSingleObject(t_write.hEvent, 0) == WAIT_OBJECT_0)
		{
			DWORD t_written = 0;
			if (GetOverlappedResult(t_process->in_pipe, &t_write, &t_written,
			                        FALSE))
			{
				t_writing = false;
				ProcessInputWritten(t_core, t_process, t_written);
			}
			else if (GetLastError() != ERROR_IO_INCOMPLETE)
			{
				t_writing = false;
				CloseIfOpen(t_process->in_pipe);
				ProcessInputClosed(t_core, t_process);
			}
		}
	}

	if (t_process->in_pipe != INVALID_HANDLE_VALUE)
	{
		CancelPending(t_process->in_pipe, t_write, t_writing);
		CloseIfOpen(t_process->in_pipe);
		ProcessInputClosed(t_core, t_process);
	}
	if (t_process->out_pipe != INVALID_HANDLE_VALUE)
		CancelPending(t_process->out_pipe, t_out.overlapped, t_out.reading);
	if (t_process->err_pipe != INVALID_HANDLE_VALUE)
		CancelPending(t_process->err_pipe, t_err.overlapped, t_err.reading);
	CloseIfOpen(t_process->out_pipe);
	CloseIfOpen(t_process->err_pipe);

	free(t_out.buffer);
	free(t_err.buffer);
	free(t_write_buffer);
	if (t_out.overlapped.hEvent != nullptr)
		CloseHandle(t_out.overlapped.hEvent);
	if (t_err.overlapped.hEvent != nullptr)
		CloseHandle(t_err.overlapped.hEvent);
	if (t_write.hEvent != nullptr)
		CloseHandle(t_write.hEvent);

	/* A process that was killed ends at once. One that could not be (the
	 * system refused) is not waited for for ever: its job still ends. */
	WaitForSingleObject(t_process->process, t_stopping ? 5000 : INFINITE);
	DWORD t_exit_code = 0;
	if (!GetExitCodeProcess(t_process->process, &t_exit_code) ||
	    t_exit_code == STILL_ACTIVE)
		t_exit_code = 0;

	t_core->lock.Enter();
	t_process->collected = true;
	CloseHandle(t_process->process);
	t_process->process = nullptr;
	if (t_process->job_object != nullptr)
		CloseHandle(t_process->job_object);
	t_process->job_object = nullptr;
	CloseHandle(t_process->wake_event);
	t_process->wake_event = nullptr;
	t_core->lock.Leave();

	ProcessFinish(t_output, t_exit_code);

	t_core->lock.Enter();
	ThreadEnded(t_core);
	t_core->lock.Leave();

	JobRelease(t_job);
	CoreRelease(t_core);
}

////////////////////////////////////////////////////////////////////////////////
//
//  A WORKER THAT ENDS WITH ITS PARENT
//

static void
ParentWatch(void *p_handle)
{
	HANDLE t_parent = static_cast<HANDLE>(p_handle);
	WaitForSingleObject(t_parent, INFINITE);
	/* Not ExitProcess: that runs what the DLLs do as they are unloaded,
	 * which can wait for a lock the engine's thread holds */
	TerminateProcess(GetCurrentProcess(), kOXTAsyncParentGoneStatus);
}

}  // namespace OXTAsync

using namespace OXTAsync;

bool
OXTAsyncCoreEndWithParent(uint64_t p_parent)
{
	/* (A process waiting for its own end would wait for ever) */
	if (p_parent == 0 || p_parent > 0xFFFFFFFFu ||
	    p_parent == GetCurrentProcessId())
		return false;
	/* The handle keeps the number from naming another process if the
	 * parent ends before the wait begins */
	HANDLE t_parent = OpenProcess(SYNCHRONIZE, FALSE, static_cast<DWORD>(p_parent));
	if (t_parent == nullptr)
		return false;
	if (WaitForSingleObject(t_parent, 0) != WAIT_TIMEOUT)
	{
		CloseHandle(t_parent);
		return false;
	}
	if (!ThreadCreate(ParentWatch, t_parent, nullptr))
	{
		CloseHandle(t_parent);
		return false;
	}
	return true;
}
