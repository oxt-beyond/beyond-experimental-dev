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

/* What the parts of the background jobs have between them: async-core.cpp,
 * which is the same on every system and says how it is put together, and the
 * one for the system, async-core-posix.cpp or async-core-win32.cpp, which
 * starts the threads, reads and writes the files and runs the processes.
 * Nothing else includes this: the rest of the engine has async-core.h. */

#ifndef OXT_ASYNC_CORE_SYSTEM_H
#define OXT_ASYNC_CORE_SYSTEM_H

#if defined(_WIN32)
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#define OXTASYNC_WINDOWS 1
#else
#include <pthread.h>
#include <time.h>
#include <sys/time.h>
#include <sys/types.h>
#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif
#endif

#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include <atomic>
#include <new>

#include "async-core.h"

/* A process can be run on the desktop systems. Android could (it has fork
 * and exec) but the engine runs none there, and neither does this. */
#if defined(OXTASYNC_WINDOWS)
#define OXTASYNC_PROCESSES 1
#elif defined(__EMSCRIPTEN__) || defined(__ANDROID__) || \
		(defined(__APPLE__) && TARGET_OS_IPHONE)
#define OXTASYNC_PROCESSES 0
#else
#define OXTASYNC_PROCESSES 1
#endif

////////////////////////////////////////////////////////////////////////////////

/* How much is read or written between two looks at whether the job has been
 * cancelled, and between two updates of its progress */
static const size_t kOXTAsyncFileChunk = 1024 * 1024;

/* The most that a job can give: what a Data value of the engine can hold */
static const uint64_t kOXTAsyncDataLimit = 0xFFFFFFFEu;

#if OXTASYNC_PROCESSES
/* How much is read from or written to a pipe at once */
static const size_t kOXTAsyncPipeChunk = 64 * 1024;

/* Output read from a pipe joins the Data event before it in the queue (of
 * the same job and stream) up to this size, so that a main thread that is
 * busy finds a few large events, not thousands of small ones */
static const size_t kOXTAsyncDataEventLimit = 256 * 1024;

/* A streaming process whose output is not being drained is no longer read
 * from above this many bytes waiting, so that its pipe fills and it waits
 * too, as it would for any slow reader */
static const size_t kOXTAsyncHighWater = 8 * 1024 * 1024;

/* How long the output of a cancelled process is still read for. Killing
 * the process and those it started closes their ends of the pipes, but one
 * that left the group (a daemon) can hold an end open for ever. */
static const unsigned int kOXTAsyncCancelGraceMs = 500;

/* How often a process that has closed both its outputs, and so has no pipe
 * to end when it does, is asked whether it has ended */
static const int kOXTAsyncEndedPollMs = 200;
#endif

/* The size of the table of jobs (a power of two) */
static const unsigned int kOXTAsyncTableSize = 256;

namespace OXTAsync
{

////////////////////////////////////////////////////////////////////////////////
//
//  LOCK, CONDITION, THREAD, CLOCK
//

class Lock
{
public:
#if defined(OXTASYNC_WINDOWS)
	Lock() { InitializeCriticalSection(&m_section); }
	~Lock() { DeleteCriticalSection(&m_section); }
	void Enter() { EnterCriticalSection(&m_section); }
	void Leave() { LeaveCriticalSection(&m_section); }
	CRITICAL_SECTION m_section;
#else
	Lock() { pthread_mutex_init(&m_mutex, nullptr); }
	~Lock() { pthread_mutex_destroy(&m_mutex); }
	void Enter() { pthread_mutex_lock(&m_mutex); }
	void Leave() { pthread_mutex_unlock(&m_mutex); }
	pthread_mutex_t m_mutex;
#endif

private:
	Lock(const Lock&);
	Lock& operator=(const Lock&);
};

class Condition
{
public:
#if defined(OXTASYNC_WINDOWS)
	Condition() { InitializeConditionVariable(&m_variable); }
	~Condition() {}
	void Wait(Lock& p_lock)
	{
		SleepConditionVariableCS(&m_variable, &p_lock.m_section, INFINITE);
	}
	void WaitFor(Lock& p_lock, unsigned int p_ms)
	{
		SleepConditionVariableCS(&m_variable, &p_lock.m_section, p_ms);
	}
	void Signal() { WakeConditionVariable(&m_variable); }
	void Broadcast() { WakeAllConditionVariable(&m_variable); }
	CONDITION_VARIABLE m_variable;
#else
	Condition() { pthread_cond_init(&m_condition, nullptr); }
	~Condition() { pthread_cond_destroy(&m_condition); }
	void Wait(Lock& p_lock)
	{
		pthread_cond_wait(&m_condition, &p_lock.m_mutex);
	}
	/* By the wall clock (macOS has no other for a condition): a wait can be
	 * cut short or drawn out when the clock is set, and every caller waits
	 * in a loop that asks its own question again */
	void WaitFor(Lock& p_lock, unsigned int p_ms)
	{
		struct timeval t_now;
		gettimeofday(&t_now, nullptr);
		struct timespec t_until;
		t_until.tv_sec = t_now.tv_sec + p_ms / 1000;
		t_until.tv_nsec = t_now.tv_usec * 1000 +
				(long)(p_ms % 1000) * 1000000;
		if (t_until.tv_nsec >= 1000000000)
		{
			t_until.tv_sec += 1;
			t_until.tv_nsec -= 1000000000;
		}
		pthread_cond_timedwait(&m_condition, &p_lock.m_mutex, &t_until);
	}
	void Signal() { pthread_cond_signal(&m_condition); }
	void Broadcast() { pthread_cond_broadcast(&m_condition); }
	pthread_cond_t m_condition;
#endif

private:
	Condition(const Condition&);
	Condition& operator=(const Condition&);
};

/* Milliseconds from a clock that only goes forward */
uint64_t NowMs(void);

typedef void (*ThreadEntry)(void *);

struct ThreadStart
{
	ThreadEntry entry;
	void *argument;
	OXTAsyncThreadCallback callback;
};

/* What a new thread does, on every system. Frees p_start. */
void ThreadRun(ThreadStart *p_start);

/* The system's own part of ThreadCreate: a thread that calls ThreadRun. False
 * if there is none to be had, and then p_start is still the caller's. */
bool ThreadBegin(ThreadStart *p_start);

/* Start a thread that nothing joins: it ends when its entry returns. */
bool ThreadCreate(ThreadEntry p_entry, void *p_argument,
                  OXTAsyncThreadCallback p_callback);

////////////////////////////////////////////////////////////////////////////////
//
//  A BUFFER THAT GROWS
//

struct Buffer
{
	char *bytes;
	size_t length;
	size_t capacity;
};

void BufferInit(Buffer& x_buffer);
void BufferFree(Buffer& x_buffer);

/* Make room for p_extra more bytes. False if there is no memory, or the
 * buffer would be more than a job can give. */
bool BufferReserve(Buffer& x_buffer, size_t p_extra);

bool BufferAppend(Buffer& x_buffer, const void *p_bytes, size_t p_length);

/* Hand the buffer's bytes over, cut to their length (nullptr if empty) */
char *BufferTake(Buffer& x_buffer, size_t& r_length);

////////////////////////////////////////////////////////////////////////////////
//
//  PATHS, AS THE SYSTEM TAKES THEM
//

#if defined(OXTASYNC_WINDOWS)
typedef wchar_t PathChar;
#else
typedef char PathChar;
#endif

/* p_path (UTF-8) as the system takes it, for the caller to free. nullptr if it
 * is not UTF-8 where that matters, or there is no memory. */
PathChar *PathCopy(const char *p_path);

////////////////////////////////////////////////////////////////////////////////
//
//  THE CORE, ITS JOBS AND ITS EVENTS
//

enum JobKind
{
	kJobRead,
	kJobWrite,
	kJobCopy,
	kJobList,
	kJobProcess,
	kJobCall,
};

/* The threads that take jobs from a queue, in two pools: one for the file
 * jobs and one for the native calls, which may be long, so that neither
 * kind waits for a thread the other holds */
enum
{
	kPoolFiles = 0,
	kPoolCalls,
	kPoolCount,
};

struct QueuedEvent
{
	OXTAsyncEvent event;
	QueuedEvent *next;
};

struct Process;

struct Job
{
	std::atomic<int> references;

	OXTAsyncJobId id;
	JobKind kind;
	void *context;

	/* Set by the main thread, read by the job's thread */
	std::atomic<bool> cancelled;

	/* A file job's parameters, which only its thread reads once it is made */
	PathChar *path;
	PathChar *other_path;
	const void *bytes;
	size_t length;
	bool append;
	bool recursive;

	/* A native call's */
	OXTAsyncNativeFunction function;
	void *function_context;

	Process *process;

	/* The pool whose queue the job waits in */
	unsigned int pool;

	/* The rest is the Core's, behind its lock */
	Job *table_next;
	Job *queue_next;
	OXTAsyncStatus status;
	uint64_t done;
	uint64_t total;
	/* The job's Done event, from when the job is made until it ends */
	QueuedEvent *done_event;
};

/* Behind the Core's lock */
struct Pool
{
	Job *queue_first;
	Job *queue_last;
	/* How many jobs the queue holds */
	unsigned int queue_length;
	unsigned int threads;
	/* How many of the threads have taken a job and not yet finished it */
	unsigned int threads_busy;
	unsigned int thread_limit;
	/* The pool's threads wait here for a job */
	Condition work;
};

struct Core
{
	std::atomic<int> references;

	Lock lock;
	/* OXTAsyncCoreFinalize waits here for the threads to end */
	Condition ended;

	/* Held while an append is written, so that each is whole in its file
	 * however long it is and however many are written at once. Taken
	 * before 'lock', never with it held. */
	Lock append_lock;

	bool shutdown;
	OXTAsyncWakeCallback wake;
	void *wake_context;
	/* The wake has been called and the queue has not been drained since */
	bool wake_sent;
	OXTAsyncThreadCallback thread_callback;

	Job *table[kOXTAsyncTableSize];
	OXTAsyncJobId last_id;

	Pool pools[kPoolCount];
	/* Every thread that has not ended: the pools' and the processes' */
	unsigned int threads;

	QueuedEvent *events_first;
	QueuedEvent *events_last;
};

void CoreRelease(Core *p_core);
void JobRelease(Job *p_job);

void JobSetProgress(Core *p_core, Job *p_job, uint64_t p_done, uint64_t p_total);

/* With the lock held: a thread is ending */
void ThreadEnded(Core *p_core);

////////////////////////////////////////////////////////////////////////////////
//
//  FILE JOBS
//

/* What a file job came to */
struct Outcome
{
	OXTAsyncError error;
	uint32_t code;
	char *data;
	size_t length;
};

/* Always false, for the caller to give in turn */
bool OutcomeFail(Outcome& r_outcome, OXTAsyncError p_error, uint32_t p_code);

/* One entry of a folder, for sorting */
struct ListEntry
{
	char *name;
	bool folder;
	/* A folder to list the entries of too (not a link to one) */
	bool enter;
};

struct ListEntries
{
	ListEntry *entries;
	size_t count;
	size_t capacity;
};

/* Takes p_name, also when it fails */
bool ListEntriesAdd(ListEntries& x_list, char *p_name, bool p_folder, bool p_enter);

/* The jobs themselves, each to its end, with what came of it in r_outcome */
void RunReadFile(Core *p_core, Job *p_job, Outcome& r_outcome);
void RunWriteFile(Core *p_core, Job *p_job, Outcome& r_outcome);
void RunCopyFile(Core *p_core, Job *p_job, Outcome& r_outcome);

/* Read the entries of one folder into r_entries, unsorted. False with the
 * system's error if the folder cannot be read. */
bool ListFolderRead(const PathChar *p_folder, ListEntries& r_entries,
                    uint32_t& r_code, bool& r_no_memory);

/* p_folder with p_name after it */
PathChar *ListFolderChild(const PathChar *p_folder, const char *p_name);

////////////////////////////////////////////////////////////////////////////////
//
//  PROCESSES
//

#if OXTASYNC_PROCESSES

struct Process
{
	bool stream;
	bool merge;

	/* Behind the Core's lock: what the main thread and the process's thread
	 * both use */

	/* Bytes for the process's input, from input_offset on */
	char *input;
	size_t input_length;
	size_t input_offset;
	size_t input_capacity;
	/* The input has not been closed (by us, or by the process) */
	bool input_open;
	/* Close it once what is queued has been written */
	bool close_input;
	/* The bytes of Data events not yet drained, and whether the thread has
	 * stopped reading because of them (OXTAsyncCoreDrain wakes it) */
	size_t waiting;
	bool throttled;
	/* The process has been killed, or has ended and been collected: then
	 * its number may name another process, and nothing is sent to it */
	bool killed;
	bool collected;

#if defined(OXTASYNC_WINDOWS)
	HANDLE process;
	/* The job object the process and those it starts are in (nullptr if
	 * the system would not put it in one), which is how all are killed */
	HANDLE job_object;
	/* Signalled to make the thread look at the above again; nullptr once
	 * the thread has ended */
	HANDLE wake_event;
	/* The thread's own */
	HANDLE in_pipe;
	HANDLE out_pipe;
	HANDLE err_pipe;
#else
	pid_t pid;
	/* A pipe written to make the thread look again; -1 once the thread has
	 * ended */
	int wake_write;
	/* The thread's own */
	int wake_read;
	int in_fd;
	int out_fd;
	int err_fd;
#endif
};

struct ProcessThreadStart
{
	Core *core;
	Job *job;
};

/* The system's fields of a new process: nothing is open yet */
void ProcessClear(Process *x_process);

/* With the lock held: make the process's thread look again */
void ProcessWake(Process *p_process);

/* With the lock held: kill the process and those it started */
void ProcessKill(Process *p_process);

/* Start the program. On the main thread. True with the process's pipes in
 * x_process; false with the system's error. */
bool ProcessSpawn(Process *x_process, const OXTAsyncProcessOptions& p_options,
                  uint32_t& r_code);

/* Undo ProcessSpawn when no thread could be made for the process */
void ProcessAbandon(Process *x_process);

/* The process's thread: p_argument is a ProcessThreadStart, which it frees */
void ProcessThread(void *p_argument);

/* What the process's thread keeps of what the process wrote */
struct ProcessOutput
{
	Core *core;
	Job *job;
	/* Without 'stream': the output and the error output, gathered */
	Buffer gathered[2];
	uint64_t total;
	/* Set when there was no memory for output: the job fails */
	bool failed;
};

void ProcessOutputTake(ProcessOutput& x_output, int p_stream, const char *p_bytes,
                       size_t p_length);

/* The thread's part of the lock-held state, looked at once a turn */
struct ProcessTurn
{
	/* Bytes to write to the input, copied out of the queue */
	size_t write_length;
	/* The input is to be closed now */
	bool close_input;
	/* Do not read: too much output waits to be drained */
	bool throttled;
};

/* p_may_write: the thread is not in the middle of a write */
void ProcessTurnBegin(Core *p_core, Process *p_process, bool p_may_write,
                      char *p_write_buffer, ProcessTurn& r_turn);

/* p_written bytes of the queue's front reached the process */
void ProcessInputWritten(Core *p_core, Process *p_process, size_t p_written);

/* The input is closed: nothing more is taken for it */
void ProcessInputClosed(Core *p_core, Process *p_process);

/* End the process's job, with what it wrote */
void ProcessFinish(ProcessOutput& x_output, uint32_t p_exit_code);

/* The exit status of a worker whose parent has gone: no one reads it */
const int kOXTAsyncParentGoneStatus = 125;

#endif

}  // namespace OXTAsync

#endif
