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

/* Background jobs, what only macOS, Linux, the phones and the web page do: the
 * threads, the files and the processes of async-core.cpp, by the calls that
 * these systems have in common. */

#include "async-core-system.h"

#include <signal.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <sys/stat.h>
#if defined(__APPLE__)
#include <copyfile.h>
#if !TARGET_OS_IPHONE
#include <crt_externs.h>
#endif
#endif
#if OXTASYNC_PROCESSES
#include <poll.h>
#include <sys/wait.h>
#endif

#include "unixthread.h"

namespace OXTAsync
{

////////////////////////////////////////////////////////////////////////////////
//
//  THREAD, CLOCK
//

uint64_t
NowMs(void)
{
	struct timespec t_time;
	clock_gettime(CLOCK_MONOTONIC, &t_time);
	return (uint64_t)t_time.tv_sec * 1000 + t_time.tv_nsec / 1000000;
}

static void *
ThreadMain(void *p_start)
{
	ThreadRun(static_cast<ThreadStart *>(p_start));
	return nullptr;
}

bool
ThreadBegin(ThreadStart *p_start)
{
	pthread_t t_thread;
	if (!OXTUnixStartThread(ThreadMain, p_start, t_thread))
		return false;
	pthread_detach(t_thread);
	return true;
}

////////////////////////////////////////////////////////////////////////////////
//
//  PATHS
//

static char *
StringCopy(const char *p_string)
{
	size_t t_size = strlen(p_string) + 1;
	char *t_copy = static_cast<char *>(malloc(t_size));
	if (t_copy != nullptr)
		memcpy(t_copy, p_string, t_size);
	return t_copy;
}

PathChar *
PathCopy(const char *p_path)
{
	return StringCopy(p_path);
}

////////////////////////////////////////////////////////////////////////////////
//
//  FILE JOBS
//

/* A system call again while a signal interrupts it. (These threads take no
 * signal, but the file jobs also run on the main thread where there are no
 * threads.) */
#define OXTASYNC_RETRY(m_result, m_call) \
	do { m_result = (m_call); } while (m_result < 0 && errno == EINTR)

#ifndef O_CLOEXEC
#define O_CLOEXEC 0
#endif

#if OXTASYNC_PROCESSES
static void
CloseFile(int p_fd)
{
	if (p_fd >= 0)
		close(p_fd);
}
#endif

void
RunReadFile(Core *p_core, Job *p_job, Outcome& r_outcome)
{
	int t_fd;
	OXTASYNC_RETRY(t_fd, open(p_job->path, O_RDONLY | O_CLOEXEC));
	if (t_fd < 0)
	{
		OutcomeFail(r_outcome, kOXTAsyncErrorOpen, (uint32_t)errno);
		return;
	}

	struct stat t_stat;
	if (fstat(t_fd, &t_stat) != 0)
	{
		OutcomeFail(r_outcome, kOXTAsyncErrorOpen, (uint32_t)errno);
		close(t_fd);
		return;
	}
	if (S_ISDIR(t_stat.st_mode))
	{
		OutcomeFail(r_outcome, kOXTAsyncErrorOpen, EISDIR);
		close(t_fd);
		return;
	}

	/* What is not a plain file (a pipe, a device, a file of /proc) has no
	 * size to go by: it is read until it ends */
	uint64_t t_total = 0;
	if (S_ISREG(t_stat.st_mode) && t_stat.st_size > 0)
		t_total = (uint64_t)t_stat.st_size;
	if (t_total > kOXTAsyncDataLimit)
	{
		OutcomeFail(r_outcome, kOXTAsyncErrorTooLarge, 0);
		close(t_fd);
		return;
	}
	JobSetProgress(p_core, p_job, 0, t_total);

	Buffer t_buffer;
	BufferInit(t_buffer);

	bool t_success = true;
	/* One byte more than the size, so that the read that finds the end of
	 * the file does not make the buffer grow */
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

		ssize_t t_read;
		OXTASYNC_RETRY(t_read, read(t_fd, t_buffer.bytes + t_buffer.length,
		                           t_want));
		if (t_read < 0)
		{
			t_success = OutcomeFail(r_outcome, kOXTAsyncErrorRead,
			                        (uint32_t)errno);
			break;
		}
		if (t_read == 0)
			break;

		t_buffer.length += (size_t)t_read;
		JobSetProgress(p_core, p_job, t_buffer.length, t_total);
	}

	close(t_fd);

	if (t_success)
		r_outcome.data = BufferTake(t_buffer, r_outcome.length);
	else
		BufferFree(t_buffer);
}

/* Write all of p_bytes, a chunk at a time. False with the outcome set if
 * the job is cancelled or a write fails. */
static bool
WriteAll(Core *p_core, Job *p_job, int p_fd, const char *p_bytes,
         size_t p_length, uint64_t p_done_before, uint64_t p_total,
         Outcome& r_outcome)
{
	size_t t_offset = 0;
	while (t_offset < p_length)
	{
		if (p_job->cancelled.load())
			return OutcomeFail(r_outcome, kOXTAsyncErrorCancelled, 0);

		size_t t_want = p_length - t_offset;
		if (t_want > kOXTAsyncFileChunk)
			t_want = kOXTAsyncFileChunk;

		ssize_t t_written;
		OXTASYNC_RETRY(t_written, write(p_fd, p_bytes + t_offset, t_want));
		if (t_written < 0)
			return OutcomeFail(r_outcome, kOXTAsyncErrorWrite,
			                   (uint32_t)errno);

		t_offset += (size_t)t_written;
		JobSetProgress(p_core, p_job, p_done_before + t_offset, p_total);
	}
	return true;
}

void
RunWriteFile(Core *p_core, Job *p_job, Outcome& r_outcome)
{
	JobSetProgress(p_core, p_job, 0, p_job->length);

	/* As the engine makes a file: for all to read and write, less what the
	 * process's mask takes away */
	int t_fd;
	OXTASYNC_RETRY(t_fd, open(p_job->path,
	                         O_WRONLY | O_CREAT | O_CLOEXEC |
	                                 (p_job->append ? O_APPEND : O_TRUNC),
	                         0666));
	if (t_fd < 0)
	{
		OutcomeFail(r_outcome, kOXTAsyncErrorOpen, (uint32_t)errno);
		return;
	}

	bool t_success = WriteAll(p_core, p_job, t_fd,
	                          static_cast<const char *>(p_job->bytes),
	                          p_job->length, 0, p_job->length, r_outcome);

	/* A file on a network can refuse what was written only when it is
	 * closed */
	if (close(t_fd) != 0 && errno != EINTR && t_success)
		OutcomeFail(r_outcome, kOXTAsyncErrorWrite, (uint32_t)errno);
}

void
RunCopyFile(Core *p_core, Job *p_job, Outcome& r_outcome)
{
	int t_in;
	OXTASYNC_RETRY(t_in, open(p_job->path, O_RDONLY | O_CLOEXEC));
	if (t_in < 0)
	{
		OutcomeFail(r_outcome, kOXTAsyncErrorOpen, (uint32_t)errno);
		return;
	}

	struct stat t_stat;
	if (fstat(t_in, &t_stat) != 0)
	{
		OutcomeFail(r_outcome, kOXTAsyncErrorOpen, (uint32_t)errno);
		close(t_in);
		return;
	}
	if (S_ISDIR(t_stat.st_mode))
	{
		OutcomeFail(r_outcome, kOXTAsyncErrorOpen, EISDIR);
		close(t_in);
		return;
	}

	/* A file copied onto itself would be emptied by opening it to write */
	struct stat t_to_stat;
	if (stat(p_job->other_path, &t_to_stat) == 0 &&
	    t_to_stat.st_dev == t_stat.st_dev && t_to_stat.st_ino == t_stat.st_ino)
	{
		OutcomeFail(r_outcome, kOXTAsyncErrorOpen, EEXIST);
		close(t_in);
		return;
	}

	uint64_t t_total = 0;
	if (S_ISREG(t_stat.st_mode) && t_stat.st_size > 0)
		t_total = (uint64_t)t_stat.st_size;
	JobSetProgress(p_core, p_job, 0, t_total);

	int t_out;
	OXTASYNC_RETRY(t_out, open(p_job->other_path,
	                          O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC,
	                          t_stat.st_mode & 0777));
	if (t_out < 0)
	{
		OutcomeFail(r_outcome, kOXTAsyncErrorOpen, (uint32_t)errno);
		close(t_in);
		return;
	}

	bool t_success = true;
	char *t_chunk = static_cast<char *>(malloc(kOXTAsyncFileChunk));
	if (t_chunk == nullptr)
		t_success = OutcomeFail(r_outcome, kOXTAsyncErrorOutOfMemory, 0);

	uint64_t t_done = 0;
	while (t_success)
	{
		if (p_job->cancelled.load())
		{
			t_success = OutcomeFail(r_outcome, kOXTAsyncErrorCancelled, 0);
			break;
		}

		ssize_t t_read;
		OXTASYNC_RETRY(t_read, read(t_in, t_chunk, kOXTAsyncFileChunk));
		if (t_read < 0)
		{
			t_success = OutcomeFail(r_outcome, kOXTAsyncErrorRead,
			                        (uint32_t)errno);
			break;
		}
		if (t_read == 0)
			break;

		t_success = WriteAll(p_core, p_job, t_out, t_chunk, (size_t)t_read,
		                     t_done, t_total, r_outcome);
		t_done += (uint64_t)t_read;
	}
	free(t_chunk);

	if (t_success)
	{
		/* The permissions (opening the file gave it them less the process's
		 * mask) and the times, as far as the system lets this user set
		 * them: a copy without them is still the copy that was asked for */
#if defined(__APPLE__)
		fcopyfile(t_in, t_out, nullptr, COPYFILE_METADATA);
#else
		fchmod(t_out, t_stat.st_mode & 07777);
		struct timespec t_times[2];
		t_times[0] = t_stat.st_atim;
		t_times[1] = t_stat.st_mtim;
		futimens(t_out, t_times);
#endif
	}

	close(t_in);
	if (close(t_out) != 0 && errno != EINTR && t_success)
		t_success = OutcomeFail(r_outcome, kOXTAsyncErrorWrite,
		                        (uint32_t)errno);

	if (!t_success)
		unlink(p_job->other_path);
}

bool
ListFolderRead(const PathChar *p_folder, ListEntries& r_entries,
               uint32_t& r_code, bool& r_no_memory)
{
	DIR *t_dir = opendir(p_folder);
	if (t_dir == nullptr)
	{
		r_code = (uint32_t)errno;
		return false;
	}

	bool t_success = true;
	for (;;)
	{
		errno = 0;
		struct dirent *t_entry = readdir(t_dir);
		if (t_entry == nullptr)
		{
			if (errno != 0)
			{
				r_code = (uint32_t)errno;
				t_success = false;
			}
			break;
		}

		const char *t_name = t_entry->d_name;
		if (strcmp(t_name, ".") == 0 || strcmp(t_name, "..") == 0)
			continue;
		/* A listing has one entry to a line */
		if (strchr(t_name, '\n') != nullptr)
			continue;

		/* A link to a folder is a folder (as 'the folders' has it) that is
		 * not entered: links can make a loop */
		bool t_folder = false;
		bool t_enter = false;
		struct stat t_stat;
		if (fstatat(dirfd(t_dir), t_name, &t_stat, AT_SYMLINK_NOFOLLOW) == 0)
		{
			if (S_ISDIR(t_stat.st_mode))
				t_folder = t_enter = true;
			else if (S_ISLNK(t_stat.st_mode) &&
			         fstatat(dirfd(t_dir), t_name, &t_stat, 0) == 0 &&
			         S_ISDIR(t_stat.st_mode))
				t_folder = true;
		}

		if (!ListEntriesAdd(r_entries, StringCopy(t_name), t_folder, t_enter))
		{
			r_no_memory = true;
			t_success = false;
			break;
		}
	}

	closedir(t_dir);
	return t_success;
}

PathChar *
ListFolderChild(const PathChar *p_folder, const char *p_name)
{
	size_t t_folder_length = strlen(p_folder);
	size_t t_name_length = strlen(p_name);
	char *t_child = static_cast<char *>(
			malloc(t_folder_length + t_name_length + 2));
	if (t_child == nullptr)
		return nullptr;
	memcpy(t_child, p_folder, t_folder_length);
	/* "/" itself, or a path given with its '/' at the end, has one already */
	if (t_folder_length > 0 && p_folder[t_folder_length - 1] != '/')
		t_child[t_folder_length++] = '/';
	memcpy(t_child + t_folder_length, p_name, t_name_length + 1);
	return t_child;
}

////////////////////////////////////////////////////////////////////////////////
//
//  PROCESSES
//

#if OXTASYNC_PROCESSES

void
ProcessClear(Process *x_process)
{
	x_process->wake_write = -1;
	x_process->wake_read = -1;
	x_process->in_fd = -1;
	x_process->out_fd = -1;
	x_process->err_fd = -1;
}

void
ProcessWake(Process *p_process)
{
	if (p_process->wake_write >= 0)
	{
		/* A full pipe means that the thread has waking to do already */
		ssize_t t_written = write(p_process->wake_write, "", 1);
		(void)t_written;
	}
}

void
ProcessKill(Process *p_process)
{
	if (p_process->killed || p_process->collected)
		return;
	p_process->killed = true;

	/* The process leads a group of its own, which those it started are in
	 * unless they left it */
	if (kill(-p_process->pid, SIGKILL) != 0)
		kill(p_process->pid, SIGKILL);
}

static bool
SetCloseOnExec(int p_fd)
{
	int t_flags = fcntl(p_fd, F_GETFD);
	return t_flags >= 0 && fcntl(p_fd, F_SETFD, t_flags | FD_CLOEXEC) == 0;
}

static bool
SetNonBlocking(int p_fd)
{
	int t_flags = fcntl(p_fd, F_GETFL);
	return t_flags >= 0 && fcntl(p_fd, F_SETFL, t_flags | O_NONBLOCK) == 0;
}

static void
ClosePipe(int x_fds[2])
{
	for (int i = 0; i < 2; i++)
	{
		if (x_fds[i] >= 0)
			close(x_fds[i]);
		x_fds[i] = -1;
	}
}

/* A pipe that a program started later does not get, with neither end 0, 1
 * or 2 (which they could be, in an engine started with those closed, and
 * would then be lost when the child puts its own there) */
static bool
MakePipe(int r_fds[2])
{
	if (pipe(r_fds) != 0)
	{
		r_fds[0] = r_fds[1] = -1;
		return false;
	}
	for (int i = 0; i < 2; i++)
	{
		if (r_fds[i] < 3)
		{
			int t_moved = fcntl(r_fds[i], F_DUPFD, 3);
			if (t_moved < 0)
			{
				ClosePipe(r_fds);
				return false;
			}
			close(r_fds[i]);
			r_fds[i] = t_moved;
		}
		if (!SetCloseOnExec(r_fds[i]))
		{
			ClosePipe(r_fds);
			return false;
		}
	}
	return true;
}

/* The path of the program to run: p_program itself if it has a '/' in it,
 * else the first file of that name in PATH that may be executed. nullptr
 * with errno set if there is none, or no memory. Worked out before the
 * fork, because the child may do very little (see ProcessSpawn). */
static char *
ResolveProgram(const char *p_program)
{
	if (strchr(p_program, '/') != nullptr)
		return StringCopy(p_program);
	if (p_program[0] == '\0')
	{
		errno = ENOENT;
		return nullptr;
	}

	const char *t_path = getenv("PATH");
	if (t_path == nullptr || t_path[0] == '\0')
		t_path = "/usr/local/bin:/usr/bin:/bin";

	size_t t_program_length = strlen(p_program);
	char *t_candidate = static_cast<char *>(
			malloc(strlen(t_path) + t_program_length + 3));
	if (t_candidate == nullptr)
	{
		errno = ENOMEM;
		return nullptr;
	}

	for (const char *t_folder = t_path;;)
	{
		const char *t_end = strchr(t_folder, ':');
		size_t t_folder_length =
				t_end != nullptr ? (size_t)(t_end - t_folder) : strlen(t_folder);

		/* An empty entry is the current folder */
		if (t_folder_length == 0)
		{
			t_candidate[0] = '.';
			t_folder_length = 1;
		}
		else
			memcpy(t_candidate, t_folder, t_folder_length);
		t_candidate[t_folder_length] = '/';
		memcpy(t_candidate + t_folder_length + 1, p_program,
		       t_program_length + 1);

		struct stat t_stat;
		if (stat(t_candidate, &t_stat) == 0 && S_ISREG(t_stat.st_mode) &&
		    access(t_candidate, X_OK) == 0)
			return t_candidate;

		if (t_end == nullptr)
			break;
		t_folder = t_end + 1;
	}

	free(t_candidate);
	errno = ENOENT;
	return nullptr;
}

#if defined(__APPLE__)
/* The environment for the program: the list of this process with only the
 * first definition of each variable. On macOS a variable that the process
 * has set can be in the list twice, its new value first, and a program
 * given both takes the last: the value from before. The engine's shell()
 * passes on the list without the repeats for that reason (fix_environ in
 * dskmac.cpp), and so does this. The strings are those of the list itself;
 * the array is for free(). nullptr if there is no memory. */
static char **
MakeEnvironment(void)
{
	char **t_environ = *_NSGetEnviron();
	size_t t_count = 0;
	while (t_environ != nullptr && t_environ[t_count] != nullptr)
		t_count += 1;

	char **t_list =
			static_cast<char **>(malloc((t_count + 1) * sizeof(char *)));
	if (t_list == nullptr)
		return nullptr;

	size_t t_kept = 0;
	for (size_t i = 0; i < t_count; i++)
	{
		const char *t_equals = strchr(t_environ[i], '=');
		size_t t_name_length = t_equals != nullptr
				? (size_t)(t_equals - t_environ[i]) + 1
				: strlen(t_environ[i]) + 1;

		bool t_repeat = false;
		for (size_t j = 0; j < t_kept && !t_repeat; j++)
			t_repeat = strncmp(t_list[j], t_environ[i], t_name_length) == 0;
		if (!t_repeat)
			t_list[t_kept++] = t_environ[i];
	}
	t_list[t_kept] = nullptr;
	return t_list;
}
#endif

/* The descriptors that are open now, other than 0, 1 and 2, for the child
 * to close: the engine's own files and sockets, which would otherwise stay
 * open in the program for as long as it runs. nullptr if the system does
 * not list them. */
static int *
ListOpenFiles(size_t& r_count)
{
	r_count = 0;
#if defined(__linux__)
	DIR *t_dir = opendir("/proc/self/fd");
#else
	DIR *t_dir = opendir("/dev/fd");
#endif
	if (t_dir == nullptr)
		return nullptr;

	int *t_files = nullptr;
	size_t t_capacity = 0;
	for (;;)
	{
		struct dirent *t_entry = readdir(t_dir);
		if (t_entry == nullptr)
			break;

		char *t_end = nullptr;
		long t_fd = strtol(t_entry->d_name, &t_end, 10);
		if (t_end == t_entry->d_name || *t_end != '\0' || t_fd < 3 ||
		    t_fd == dirfd(t_dir))
			continue;

		if (r_count == t_capacity)
		{
			t_capacity = t_capacity == 0 ? 64 : t_capacity * 2;
			int *t_grown = static_cast<int *>(
					realloc(t_files, t_capacity * sizeof(int)));
			if (t_grown == nullptr)
			{
				free(t_files);
				closedir(t_dir);
				r_count = 0;
				return nullptr;
			}
			t_files = t_grown;
		}
		t_files[r_count++] = (int)t_fd;
	}
	closedir(t_dir);

	if (t_files == nullptr)
		t_files = static_cast<int *>(malloc(sizeof(int)));
	return t_files;
}

/* Start the program. On the main thread. True with the process's pipes in
 * x_process; false with the system's error. */
bool
ProcessSpawn(Process *x_process, const OXTAsyncProcessOptions& p_options,
             uint32_t& r_code)
{
	const char *const *t_arguments = p_options.arguments;
	if (t_arguments == nullptr || t_arguments[0] == nullptr)
	{
		r_code = ENOENT;
		return false;
	}

	char *t_program = ResolveProgram(t_arguments[0]);
	if (t_program == nullptr)
	{
		r_code = (uint32_t)errno;
		return false;
	}

#if defined(__APPLE__)
	char **t_environment = MakeEnvironment();
	if (t_environment == nullptr)
	{
		free(t_program);
		r_code = ENOMEM;
		return false;
	}
#endif

	int t_in[2] = {-1, -1};
	int t_out[2] = {-1, -1};
	int t_err[2] = {-1, -1};
	/* The child writes its error here if it cannot run the program. The
	 * end closes by itself when it can, which is how this side knows. */
	int t_status[2] = {-1, -1};
	int t_wake[2] = {-1, -1};

	bool t_success =
			MakePipe(t_in) && MakePipe(t_out) &&
			(x_process->merge || MakePipe(t_err)) && MakePipe(t_status) &&
			MakePipe(t_wake) && SetNonBlocking(t_in[1]) &&
			SetNonBlocking(t_out[0]) &&
			(x_process->merge || SetNonBlocking(t_err[0])) &&
			SetNonBlocking(t_wake[0]) && SetNonBlocking(t_wake[1]);
	if (!t_success)
		r_code = (uint32_t)errno;

	size_t t_open_count = 0;
	int *t_open = nullptr;
	long t_open_limit = 0;
	if (t_success)
	{
		t_open = ListOpenFiles(t_open_count);
		if (t_open == nullptr)
		{
			t_open_limit = sysconf(_SC_OPEN_MAX);
			if (t_open_limit < 0 || t_open_limit > 65536)
				t_open_limit = 65536;
		}
	}

	pid_t t_pid = -1;
	if (t_success)
	{
		t_pid = fork();
		if (t_pid < 0)
		{
			r_code = (uint32_t)errno;
			t_success = false;
		}
	}

	if (t_success && t_pid == 0)
	{
		/* The child. The engine has other threads, and this is a copy of
		 * one of them alone: a lock another held (the allocator's) is held
		 * for ever here. So only system calls from here to the exec, and
		 * nothing that allocates. */

		/* A group of its own, so that it can be killed with all that it
		 * starts */
		setpgid(0, 0);

		sigset_t t_none;
		sigemptyset(&t_none);
		sigprocmask(SIG_SETMASK, &t_none, nullptr);

		int t_error_fd = x_process->merge ? t_out[1] : t_err[1];
		if (dup2(t_in[0], 0) >= 0 && dup2(t_out[1], 1) >= 0 &&
		    dup2(t_error_fd, 2) >= 0)
		{
			if (t_open != nullptr)
			{
				for (size_t i = 0; i < t_open_count; i++)
					if (t_open[i] != t_status[1])
						close(t_open[i]);
			}
			else
			{
				for (int t_fd = 3; t_fd < (int)t_open_limit; t_fd++)
					if (t_fd != t_status[1])
						close(t_fd);
			}

#if defined(__APPLE__)
			execve(t_program, const_cast<char *const *>(t_arguments),
			       t_environment);
#else
			execv(t_program, const_cast<char *const *>(t_arguments));
#endif
		}

		int t_error = errno;
		ssize_t t_written = write(t_status[1], &t_error, sizeof(t_error));
		(void)t_written;
		_exit(127);
	}

	free(t_open);
	free(t_program);
#if defined(__APPLE__)
	free(t_environment);
#endif

	if (t_success)
	{
		/* Here too: whichever of the two runs first, the group is there
		 * before anything is sent to it */
		setpgid(t_pid, t_pid);

		close(t_status[1]);
		t_status[1] = -1;

		int t_error = 0;
		ssize_t t_read;
		OXTASYNC_RETRY(t_read, read(t_status[0], &t_error, sizeof(t_error)));
		if (t_read == (ssize_t)sizeof(t_error))
		{
			/* The program could not be run: the child has exited */
			int t_wait;
			OXTASYNC_RETRY(t_wait, waitpid(t_pid, nullptr, 0));
			r_code = (uint32_t)t_error;
			t_success = false;
		}
	}

	if (!t_success)
	{
		ClosePipe(t_in);
		ClosePipe(t_out);
		ClosePipe(t_err);
		ClosePipe(t_status);
		ClosePipe(t_wake);
		return false;
	}

	close(t_status[0]);
	close(t_in[0]);
	close(t_out[1]);
	if (t_err[1] >= 0)
		close(t_err[1]);

	x_process->pid = t_pid;
	x_process->in_fd = t_in[1];
	x_process->out_fd = t_out[0];
	x_process->err_fd = t_err[0];
	x_process->wake_read = t_wake[0];
	x_process->wake_write = t_wake[1];
	return true;
}

/* Undo ProcessSpawn when no thread could be made for the process */
void
ProcessAbandon(Process *x_process)
{
	kill(-x_process->pid, SIGKILL);
	int t_wait;
	OXTASYNC_RETRY(t_wait, waitpid(x_process->pid, nullptr, 0));
	x_process->collected = true;

	CloseFile(x_process->in_fd);
	CloseFile(x_process->out_fd);
	CloseFile(x_process->err_fd);
	CloseFile(x_process->wake_read);
	CloseFile(x_process->wake_write);
	x_process->in_fd = x_process->out_fd = x_process->err_fd = -1;
	x_process->wake_read = x_process->wake_write = -1;
}

/* Read what there is in one of the process's pipes */
static void
ProcessReadPipe(ProcessOutput& x_output, int p_stream, int& x_fd,
                char *p_buffer)
{
	ssize_t t_read = read(x_fd, p_buffer, kOXTAsyncPipeChunk);
	if (t_read > 0)
	{
		ProcessOutputTake(x_output, p_stream, p_buffer, (size_t)t_read);
		return;
	}
	if (t_read < 0 && (errno == EAGAIN || errno == EINTR))
		return;

	/* The end: every process that had the other end has closed it */
	close(x_fd);
	x_fd = -1;
}

/* Whether the process has ended, without collecting it (see where the
 * thread waits for it). A process the system has collected itself has. */
static bool
ProcessHasEnded(Process *p_process)
{
	siginfo_t t_info;
	memset(&t_info, 0, sizeof(t_info));
	if (waitid(P_PID, (id_t)p_process->pid, &t_info,
	           WEXITED | WNOHANG | WNOWAIT) != 0)
		return errno != EINTR;
	return t_info.si_pid != 0;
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

	char *t_read_buffer = static_cast<char *>(malloc(kOXTAsyncPipeChunk));
	char *t_write_buffer = static_cast<char *>(malloc(kOXTAsyncPipeChunk));
	if (t_read_buffer == nullptr || t_write_buffer == nullptr)
		t_output.failed = true;

	/* Once the process has been killed (cancelled, or out of memory), its
	 * pipes are read until they end or until this time, whichever is
	 * first */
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
		ProcessTurnBegin(t_core, t_process, true, t_write_buffer, t_turn);

		if (t_turn.close_input || (t_stopping && t_process->in_fd >= 0))
		{
			close(t_process->in_fd);
			t_process->in_fd = -1;
			ProcessInputClosed(t_core, t_process);
			t_turn.write_length = 0;
		}

		/* With nothing more to read, the process may still be reading what
		 * it is given (its output goes to a file, or it closed it): it is
		 * given it until its input is closed, by the script, by the process
		 * or by its ending */
		bool t_input_only = t_process->out_fd < 0 && t_process->err_fd < 0;
		if (t_input_only && t_process->in_fd < 0)
			break;

		int t_timeout = -1;
		if (t_stopping)
		{
			uint64_t t_now = NowMs();
			if (t_now >= t_stop_at)
				break;
			t_timeout = (int)(t_stop_at - t_now);
		}

		/* No pipe ends when such a process does, if something it started
		 * still holds its input: look now and then */
		if (t_input_only)
		{
			if (ProcessHasEnded(t_process))
				break;
			if (t_timeout < 0 || t_timeout > kOXTAsyncEndedPollMs)
				t_timeout = kOXTAsyncEndedPollMs;
		}

		struct pollfd t_fds[4];
		int t_count = 0;
		int t_out_index = -1, t_err_index = -1, t_in_index = -1;

		t_fds[t_count].fd = t_process->wake_read;
		t_fds[t_count].events = POLLIN;
		t_count += 1;
		if (t_process->out_fd >= 0 && !t_turn.throttled)
		{
			t_out_index = t_count;
			t_fds[t_count].fd = t_process->out_fd;
			t_fds[t_count].events = POLLIN;
			t_count += 1;
		}
		if (t_process->err_fd >= 0 && !t_turn.throttled)
		{
			t_err_index = t_count;
			t_fds[t_count].fd = t_process->err_fd;
			t_fds[t_count].events = POLLIN;
			t_count += 1;
		}
		if (t_process->in_fd >= 0 &&
		    (t_turn.write_length > 0 || t_input_only))
		{
			/* (with nothing to write, poll still tells of the other end
			 * being closed) */
			t_in_index = t_count;
			t_fds[t_count].fd = t_process->in_fd;
			t_fds[t_count].events = t_turn.write_length > 0 ? POLLOUT : 0;
			t_count += 1;
		}
		for (int i = 0; i < t_count; i++)
			t_fds[i].revents = 0;

		int t_ready = poll(t_fds, (nfds_t)t_count, t_timeout);
		if (t_ready < 0)
		{
			if (errno == EINTR || errno == EAGAIN)
				continue;
			/* Not a thing that poll does with these arguments: stop rather
			 * than spin */
			break;
		}

		if (t_fds[0].revents != 0)
		{
			char t_bytes[64];
			while (read(t_process->wake_read, t_bytes, sizeof(t_bytes)) > 0)
				;
		}
		if (t_out_index >= 0 && t_fds[t_out_index].revents != 0)
			ProcessReadPipe(t_output, 1, t_process->out_fd, t_read_buffer);
		if (t_err_index >= 0 && t_fds[t_err_index].revents != 0)
			ProcessReadPipe(t_output, 2, t_process->err_fd, t_read_buffer);
		if (t_in_index >= 0 && t_fds[t_in_index].revents != 0)
		{
			ssize_t t_written = -1;
			if (t_turn.write_length > 0 &&
			    (t_fds[t_in_index].revents & POLLOUT) != 0)
			{
				t_written = write(t_process->in_fd, t_write_buffer,
				                  t_turn.write_length);
				if (t_written < 0 && (errno == EAGAIN || errno == EINTR))
					t_written = 0;
			}
			if (t_written > 0)
				ProcessInputWritten(t_core, t_process, (size_t)t_written);
			else if (t_written < 0)
			{
				/* The process has closed its input, or has ended */
				close(t_process->in_fd);
				t_process->in_fd = -1;
				ProcessInputClosed(t_core, t_process);
			}
		}
	}

	free(t_read_buffer);
	free(t_write_buffer);

	if (t_process->in_fd >= 0)
	{
		close(t_process->in_fd);
		t_process->in_fd = -1;
		ProcessInputClosed(t_core, t_process);
	}
	CloseFile(t_process->out_fd);
	CloseFile(t_process->err_fd);
	t_process->out_fd = t_process->err_fd = -1;

	/* Wait for the process to end without collecting it, so that it is
	 * collected with the lock held: until then its number is its own, and
	 * the main thread, with the lock, can kill it without hitting another */
	for (;;)
	{
		siginfo_t t_info;
		memset(&t_info, 0, sizeof(t_info));
		if (waitid(P_PID, (id_t)t_process->pid, &t_info,
		           WEXITED | WNOWAIT) == 0 || errno != EINTR)
			break;
	}

	uint32_t t_exit_code = 0;
	t_core->lock.Enter();
	{
		int t_status = 0;
		pid_t t_waited;
		OXTASYNC_RETRY(t_waited, waitpid(t_process->pid, &t_status, 0));
		/* A process that a signal ended has the code a shell gives it. One
		 * that the system collected itself (the engine ignores the signal
		 * of its children while it quits) has none to tell. */
		if (t_waited == t_process->pid)
		{
			if (WIFEXITED(t_status))
				t_exit_code = (uint32_t)WEXITSTATUS(t_status);
			else if (WIFSIGNALED(t_status))
				t_exit_code = 128 + (uint32_t)WTERMSIG(t_status);
		}
		t_process->collected = true;

		close(t_process->wake_write);
		t_process->wake_write = -1;
	}
	t_core->lock.Leave();

	close(t_process->wake_read);
	t_process->wake_read = -1;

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

/* How often a worker asks whether its parent is still there */
static const int kOXTAsyncParentPollMs = 200;

static void
ParentWatch(void *p_parent)
{
	pid_t t_parent = static_cast<pid_t>(reinterpret_cast<uintptr_t>(p_parent));
	for (;;)
	{
		/* A process whose parent ends is given another (init, or a
		 * subreaper): its parent's number is then not the one it had */
		if (getppid() != t_parent)
			_exit(kOXTAsyncParentGoneStatus);
		poll(nullptr, 0, kOXTAsyncParentPollMs);
	}
}

#endif  // OXTASYNC_PROCESSES

}  // namespace OXTAsync

using namespace OXTAsync;

bool
OXTAsyncCoreEndWithParent(uint64_t p_parent)
{
#if OXTASYNC_PROCESSES
	if (p_parent <= 1 || static_cast<uint64_t>(static_cast<pid_t>(p_parent)) != p_parent)
		return false;
	pid_t t_parent = static_cast<pid_t>(p_parent);
	if (getppid() != t_parent)
		return false;
	return ThreadCreate(ParentWatch,
	                    reinterpret_cast<void *>(static_cast<uintptr_t>(t_parent)),
	                    nullptr);
#else
	(void)p_parent;
	return false;
#endif
}
