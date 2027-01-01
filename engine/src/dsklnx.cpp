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

#include "lnxprefix.h"

#include "osspec.h"
#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"
#include "system.h"
#include "dsklnxfiles.h"
#include "dsklnxprocess.h"
#include "dskunxprocesstable.h"
#include "dskunxwait.h"
#include "foundation.h"

#include "object.h"
#include "stack.h"
#include "card.h"
#include "oxterror.h"

//#include "param.h"
#include "handler.h"
#include "util.h"
#include "globals.h"
#include "scriptresult.h"
#include "currentstacks.h"
#include "startup.h"
#include "alarm.h"
#include "usersignals.h"
#include "engine-settings.h"
#include "exec.h"
//#include "ports.cpp"
#include "socket.h"
//#include "oxtssl.h"
//#include "securemode.h"
#include "mode.h"
#include "player.h"
#include "lnxgstplayer.h"
#include "lnxmplayer.h"
#if defined(_LINUX_DESKTOP)
#include "lnxdc.h"
#endif
#include "text.h"
#include "variable.h"
#include "nomemory.h"

#include <atomic>

#include <sys/utsname.h>
#include <sys/mman.h>
#include <sys/dir.h>
#include <sys/wait.h>
#include <sys/time.h>
#include <sys/statvfs.h>
#include <sys/syscall.h>
#include <dlfcn.h>
#include <termios.h>
//#include <langinfo.h>
#include <locale.h>
#include <pwd.h>
#include <fcntl.h>

#include <libgnome/gnome-url.h>
#include <libgnome/gnome-program.h>
#include <libgnome/gnome-init.h>

#include <libgnomevfs/gnome-vfs.h>
#include <libgnomevfs/gnome-vfs-utils.h>
#include <libgnomevfs/gnome-vfs-mime.h>
#include <libgnomevfs/gnome-vfs-mime-handlers.h>

#include <gtk/gtk.h>

#include <syslog.h>

////////////////////////////////////////////////////////////////////////////////

// This is in here so we do not need GLIBC2.4
extern "C" void __attribute__ ((noreturn)) __stack_chk_fail (void)
{
	abort();
}

////////////////////////////////////////////////////////////////////////////////

static Boolean alarmpending;

////////////////////////////////////////////////////////////////////////////////

// REFACTORED FROM lnxmisc.cpp

#include <iconv.h>

struct ConverterRecord
{
    ConverterRecord *next;
    const char *encoding;
    iconv_t converter;
};

// OXT-Beyond: the C library makes a converter with memory of its own. If it has none, the
// engine's reserve is given up for it, as for any small block of the engine, and it is asked
// once more (docs/development/memory-and-failures.md).
static iconv_t open_converter(const char *p_encoding)
{
    // SN-2015-11-19: [[ Bug 16450 ]] Ask for UTF-16LE to avoid iconv to put
    // a BOM char at the start of the stream
    iconv_t t_converter;
    t_converter = iconv_open("UTF-16LE", p_encoding);
    if (t_converter != (iconv_t)-1)
        return t_converter;

    void *t_block;
    if (OXTMemoryAllocate(kOXTMemorySmallBlock, t_block))
        OXTMemoryDeallocate(t_block);
    return iconv_open("UTF-16LE", p_encoding);
}

static iconv_t fetch_converter(const char *p_encoding)
{
    static ConverterRecord *s_records = NULL;

    ConverterRecord *t_previous, *t_current;
    for(t_previous = NULL, t_current = s_records; t_current != NULL; t_previous = t_current, t_current = t_current -> next)
        if (t_current -> encoding == p_encoding)
            break;

    if (t_current == NULL)
    {
        // OXT-Beyond: one that could not be made is not kept, as it can be made another
        // time. (Once there had been no memory for it, all text in its code page was
        // empty.)
        iconv_t t_converter;
        t_converter = open_converter(p_encoding);
        if (t_converter == (iconv_t)-1)
        {
            if (OXTMemoryHasFailed())
                OXTNoMemoryTellScript();
            return t_converter;
        }

        ConverterRecord *t_record;
        t_record = new (nothrow) ConverterRecord;
        t_record -> next = s_records;
        t_record -> encoding = p_encoding;
        t_record -> converter = t_converter;
        s_records = t_record;

        return t_record -> converter;
    }

    if (t_previous != NULL)
    {
        t_previous -> next = t_current -> next;
        t_current -> next = s_records;
        s_records = t_current;
    }

    return s_records -> converter;
}

////////////////////////////////////////////////////////////////////////////////

#define DNS_SCRIPT "repeat for each line l in url \"binfile:/etc/resolv.conf\";\
if word 1 of l is \"nameserver\" then put word 2 of l & cr after it; end repeat;\
delete last char of it; return it"


////////////////////////////////////////////////////////////////////////////////

// Set by the SIGCHLD handler for OXTS_handlechildexits
static volatile sig_atomic_t s_child_exited = 0;

// OXT-Beyond: how the engine ends after a crash: a SIGSEGV, SIGBUS or
// SIGILL, or a SIGABRT with no UI (abort(), which glibc calls when it finds
// the heap damaged, and which assert() and C++ call). The handler used to
// call exit(), which runs the C++ destructors and the atexit handlers.
// They free memory, and after a crash in malloc or free (heap corruption,
// most often) the heap's lock is still held: the free waited for it
// forever, so a crashed engine with no UI hung instead of ending, and
// whatever ran it (a test runner, a build, a CGI host) waited with it.
// Every heap-corruption crash that fuzzing HyperCard import found did so
// (2026-12-05). _exit() runs none of them, which a crash cannot trust
// anyway. What exit() did that a person or a script could see is kept:
// the output the engine had buffered (stdout, files open for writing) is
// written first, and the exit status is the same.
static void exit_after_crash(int p_status)
{
    fflush(NULL);
    _exit(p_status);
}

// OXT-Beyond: writes "<engine> exiting on signal <n>", as the handler always
// has, without taking memory when it can: converting the engine's path to
// the system's text allocates, and would wait for the heap's lock as
// exit() did (see exit_after_crash). A path in ASCII is the same in every
// encoding a Linux system uses, so it is copied as it is (reading a
// string's chars allocates nothing); any other is converted as before.
static void print_crash_message(int p_signal)
{
    char t_ascii[1024];
    uindex_t t_length = 0;
    bool t_is_ascii = false;
    // A crash after the engine has ended (X_close has released its path and
    // cleared it): there is no path left to name, and the line says so
    // rather than converting a string that is not there.
    if (OXTStartupGetEnginePath() == nullptr)
    {
        fprintf(stderr, "(engine closed) exiting on signal %d\n", p_signal);
        return;
    }
    {
        t_length = OXTStringGetLength(OXTStartupGetEnginePath());
        t_is_ascii = t_length < sizeof(t_ascii);
    }
    for (uindex_t i = 0; t_is_ascii && i < t_length; i++)
    {
        unichar_t t_char = OXTStringGetCharAtIndex(OXTStartupGetEnginePath(), i);
        if (t_char == 0 || t_char >= 0x80)
            t_is_ascii = false;
        else
            t_ascii[i] = char(t_char);
    }

    if (t_is_ascii)
    {
        t_ascii[t_length] = '\0';
        fprintf(stderr, "%s exiting on signal %d\n", t_ascii, p_signal);
        return;
    }

    OXTAutoStringRefAsSysString t_cmd;
    /* UNCHECKED */ t_cmd.Lock(OXTStartupGetEnginePath());
    fprintf(stderr, "%s exiting on signal %d\n", *t_cmd, p_signal);
}

// OXT-Beyond: the signals that tell the engine to end: TERM and, for an engine
// without windows, HUP, INT and QUIT. A TERM asks the stacks first, with
// shutDownRequest, and the end is exit(), which runs what the engine and its
// libraries do last. Neither can be done in the signal's handler. That
// interrupts the engine wherever it is, often in a call that holds a lock: the
// memory's, the display's, that of a font. The script or exit() then waited for
// a lock that the interrupted call could no longer give back, and only a KILL
// ended the engine. It happened with one in ten of the signals that came while
// a script worked, more or less.
//
// So the handler only makes a note of the signal. The engine answers it itself,
// where a script may run: in the loops that wait for events (OXTUIDC::siguser),
// those of the GTK dialogs too, and between two statements of a script
// (OXTActionsRunAfterStatement, actions.h).
//
// Getting there can take long. A statement can, the display can have stopped
// answering, a library can wait for something else. After a time the signal is
// answered in a handler after all.

// The signal that waits for its answer, or 0, and when it can wait no longer
static std::atomic<int> s_end_signal(0);
static real64_t s_end_deadline = 0;

// A script is answering a TERM; the engine is in exit()
static volatile sig_atomic_t s_term_answering = 0;
static volatile sig_atomic_t s_ending = 0;

// It is a handler that answers
static volatile sig_atomic_t s_answering_in_handler = 0;

// In the loop of a browser (OXTLinuxTermHold)
static bool s_term_held = false;

// The seconds between two ALRM signals (Alarm), 0 for none
static real64_t s_alarm = 0;

// How long, in seconds, a signal waits at most: a TERM, and one that ends the
// engine without asking
#define TERM_LIMIT 3.0
#define END_LIMIT 0.5

// How often, in seconds, an ALRM signal reminds the engine of it. That ends the
// wait for an event, too, when the signal came just before it began
#define END_REMINDER 0.1

static real64_t clock_seconds(clockid_t p_clock)
{
    struct timespec t_now;
    clock_gettime(p_clock, &t_now);
    return t_now.tv_sec + t_now.tv_nsec / 1000000000.0;
}

static void set_timer(real64_t p_seconds)
{
    struct itimerval t_timer;
    t_timer.it_interval.tv_sec = (long)p_seconds;
    t_timer.it_interval.tv_usec = (long)((p_seconds - (long)p_seconds) * 1000000.0);
    t_timer.it_value = t_timer.it_interval;
    setitimer(ITIMER_REAL, &t_timer, NULL);
}

// The timer is the engine's own (Alarm), unless a signal waits for its answer.
// One can come in the middle of this, so it looks again
static void update_timer(void)
{
    if (s_end_signal == 0)
        set_timer(s_alarm);
    if (s_end_signal != 0)
        set_timer(END_REMINDER);
}

// Whether the engine has no windows, by its kind or because of -ui
static bool has_no_windows(void)
{
#if defined(_LINUX_SERVER)
    return true;
#else
    return !OXTStartupHasUI();
#endif
}

// What a TERM asks for: shutDownRequest, and the engine's end unless a script
// takes it. True when none has
static bool ask_to_end(void)
{
    // Before there is a default stack (the engine is starting) there is
    // nothing to ask
    if (OXTDefaultStackGet() == nil)
        return true;

    switch (OXTDefaultStackGet()->getcard()->message(OXTM_shut_down_request))
    {
    case ES_NORMAL:
        return false;
    case ES_NOT_HANDLED:
        // (whether a handler passed it: the same for every OXTHandler)
        if (OXTHandler(HT_MESSAGE).getpass())
        {
            OXTDefaultStackGet()->getcard()->message(OXTM_shut_down);
            OXTEngineQuit();
            return false;
        }
        [[fallthrough]];
    default:
        return true;
    }
}

static void end_on_signal(int p_signal)
{
    // From here on another signal changes nothing: of two TERMs that come
    // together, as timeout(1) sends them, the second must not run exit() again
    s_ending = 1;

    int t_status = 1;
    if (p_signal == SIGTERM)
    {
        t_status = -1;
        print_crash_message(SIGTERM);
        OXTS_killall();
    }

    if (s_answering_in_handler)
        exit_after_crash(t_status);
    exit(t_status);
}

static void answer_end_signal(void)
{
    // Without windows a second TERM waits for the answer to the first, as it
    // always has. (Before anything else: one that came right after the first had
    // been taken was a second one that does not wait.)
    sigset_t t_term, t_before;
    sigemptyset(&t_term);
    if (has_no_windows())
        sigaddset(&t_term, SIGTERM);
    pthread_sigmask(SIG_BLOCK, &t_term, &t_before);

    int t_signal = s_end_signal.exchange(0);
    update_timer();
    if (t_signal == 0)
    {
        // (a handler has just answered it: check_end_signal)
        pthread_sigmask(SIG_SETMASK, &t_before, NULL);
        return;
    }

    // (with windows it does not wait while a script still answers the first)
    if (t_signal != SIGTERM || s_term_answering)
        end_on_signal(t_signal);

    // The script that goes on when the engine does may look at the result next,
    // which the engine's own messages clear
    OXTScriptResultKeeper t_result;

    s_term_answering = 1;
    if (ask_to_end())
        end_on_signal(SIGTERM);
    s_term_answering = 0;

    pthread_sigmask(SIG_SETMASK, &t_before, NULL);
}

// Called where a script may run. True when one has answered a TERM: it may have
// sent a message that is due now
bool OXTS_answerendsignal(void)
{
    // A TERM that comes while the engine is ending (X_close has started, or it
    // is about to) changes nothing: the engine goes on ending. The stacks are
    // gone by then, or about to be: the browser check found it, which ends its
    // standalone with a TERM when it is done. The standalone was sometimes still
    // deleting the browser's files as it quit, and crashed. A desktop logging
    // out sends a TERM to a program that is quitting in the same way.
    if (s_end_signal == 0 || X_is_closing() || OXTEngineIsQuitting())
        return false;
    answer_end_signal();
    return true;
}

// Called between two statements of a script (OXTActionsDoRunSome, actions.cpp)
void OXTS_answerendsignalafterstatement(void)
{
    // Not in the loop of a browser: the event loop does it as soon as that has
    // ended. And not while an error is on its way to what handles it: another
    // script, run now, would lose it
    if (s_end_signal != 0 && (s_term_held || !OXTeerror->isempty()))
    {
        OXTActionsSchedule(kOXTActionsAnswerEndSignal);
        return;
    }
    OXTS_answerendsignal();
}

// (in a handler)
static void note_end_signal(int p_signal)
{
    if (s_ending || X_is_closing())
        return;

    // One that ends the engine without asking goes before a TERM that waits
    int t_waiting = s_end_signal;
    if (t_waiting == 0 || (t_waiting == SIGTERM && p_signal != SIGTERM))
    {
        s_end_deadline = clock_seconds(CLOCK_MONOTONIC) + (p_signal == SIGTERM ? TERM_LIMIT : END_LIMIT);
        s_end_signal = p_signal;
    }
    OXTActionsSchedule(kOXTActionsAnswerEndSignal);
    set_timer(END_REMINDER);
}

// Whether a signal has interrupted code of the engine's own, not a library's,
// which may hold a lock then
static bool was_in_own_code(void *p_context)
{
    const mcontext_t& t_registers = static_cast<ucontext_t *>(p_context)->uc_mcontext;
#if defined(__x86_64__)
    uintptr_t t_address = t_registers.gregs[REG_RIP];
#elif defined(__i386__)
    uintptr_t t_address = t_registers.gregs[REG_EIP];
#elif defined(__aarch64__)
    uintptr_t t_address = t_registers.pc;
#elif defined(__arm__)
    uintptr_t t_address = t_registers.arm_pc;
#else
#error The register that has the address of the instruction is not known here
#endif

    // (the linker's names for where the code of the program starts and ends)
    extern char __executable_start, etext;
    return t_address >= uintptr_t(&__executable_start) && t_address < uintptr_t(&etext);
}

// Called in the handler of an ALRM signal
static void check_end_signal(void *p_context)
{
    if (s_end_signal == 0 || s_ending || X_is_closing())
        return;

    // (again: the signal may have come in the middle of a change to the
    // engine's list of actions)
    OXTActionsSchedule(kOXTActionsAnswerEndSignal);

    static real64_t s_used = 0;
    real64_t t_used = clock_seconds(CLOCK_THREAD_CPUTIME_ID);
    bool t_is_waiting = t_used - s_used < END_REMINDER / 50;
    s_used = t_used;

    real64_t t_now = clock_seconds(CLOCK_MONOTONIC);
    if (t_now < s_end_deadline)
        return;

    // An engine that is busy is likely to be in its own code at one of the next
    // ALRM signals. One that waits for something is not, nor is it taking or
    // giving back memory
    if (!was_in_own_code(p_context) && !t_is_waiting && t_now < s_end_deadline + TERM_LIMIT)
        return;

    s_answering_in_handler = 1;
    answer_end_signal();
    s_answering_in_handler = 0;
}

static bool on_main_thread(void)
{
    return syscall(SYS_gettid) == getpid();
}

// A signal that the system has given to another thread than the engine's
// first one, where scripts run. The engine's background jobs take none
// (async-core.cpp), but its other threads do, and those that GTK 3, a browser
// or a player starts. A server engine has some too: Pango's.
static void hand_to_main_thread(int sig)
{
    int t_saved_errno = errno;
    syscall(SYS_tgkill, getpid(), getpid(), sig);
    errno = t_saved_errno;
}

#if defined(_LINUX_DESKTOP)

OXTLinuxTermHold::OXTLinuxTermHold(void)
{
    m_was_held = s_term_held;
    s_term_held = true;
}

OXTLinuxTermHold::~OXTLinuxTermHold(void)
{
    s_term_held = m_was_held;
}

#endif

static void handle_signal(int sig, siginfo_t *, void *p_context)
{
    // (the others only set a flag, or are a fault of the thread's own)
    if ((sig == SIGTERM || sig == SIGCHLD || sig == SIGALRM) && !on_main_thread())
    {
        hand_to_main_thread(sig);
        return;
    }

    switch (sig)
    {
    case SIGUSR1:
        OXTUserSignalCame(1);
        break;
    case SIGUSR2:
        OXTUserSignalCame(2);
        break;
    case SIGTERM:
        note_end_signal(sig);
        break;
    case SIGILL:
    case SIGBUS:
    case SIGSEGV:
        print_crash_message(sig);
        OXTUnixKillProcessesAfterCrash();
        exit_after_crash(-1);
        break;
    case SIGHUP:
    case SIGINT:
    case SIGQUIT:
    case SIGIOT:
            fprintf(stderr,"\n\nGot SIGIOT\n");
        if (!OXTStartupHasUI())
        {
            // An abort is a crash (exit_after_crash); a HUP, INT or QUIT
            // is a request to end
            if (sig == SIGIOT)
                exit_after_crash(1);
            note_end_signal(sig);
            break;
        }
        OXTEngineAbortScripts();
        break;
    case SIGFPE:
        errno = EDOM;
        break;
    case SIGCHLD:
        {
            // OXT-Beyond, from HyperXTalk (Stam Kapetanakis, 2026-11-06):
            // OXTUnixNoteEndedProcesses calls waitpid(), which can change errno,
            // and a signal handler must leave errno as it found it. Code
            // the signal interrupted between a system call and its errno
            // check (shell()'s read loop, whose "try again" must not turn
            // into a failure that ends the output early) would otherwise
            // see the handler's value instead of its own.
            int t_saved_errno = errno;
#if defined(_LINUX_DESKTOP)
            // OXT-Beyond: a player whose mplayer has ended is told so in the
            // event loop (OXTS_handlechildexits), not here: telling it posts a
            // message and destroys its window, which allocate memory and call
            // X, and a signal handler must do neither (the engine hung now and
            // then at the end of a movie, when the signal came during an
            // allocation or an X call of its own). The handler no longer
            // reaps a child of its own either, so a shell command's or an
            // open process's exit status is no longer lost to it. (The server
            // engine does nothing here, as before: its shell waits for its
            // own child, which a check from here could reap first.)
            s_child_exited = 1;
            if (OXTPlayer::getplayers() == nil && MPlayer::getlastwindow() == DNULL)
                OXTUnixNoteEndedProcesses();
#endif /* LINUX_DESKTOP */
            errno = t_saved_errno;
        }
        break;
    case SIGALRM:
        OXTAlarmGoesOff();
        check_end_signal(p_context);

        break;
    case SIGPIPE:
    default:
        break;
    }
    return;
}

// OXT-Beyond: called by the event loop (OXTScreenDC::wait). When a child
// process has ended since the last call, each player whose mplayer has
// ended stops (it gets playStopped, a disposable one is deleted), and the
// processes of open process and shell are checked.
//
// A player whose movie GStreamer has played to its end (lnxgstplayer.cpp:
// GLib's main loop, which the engine runs, hears of it) stops in the same
// way, so a script sees the same messages whichever of the two played it.
void OXTS_handlechildexits(void)
{
    bool t_child_exited = s_child_exited != 0;
#if defined(_LINUX_DESKTOP)
    bool t_movie_ended = OXTGstPlayer::TakeAnyEnded();
#else
    bool t_movie_ended = false;
#endif
    if (!t_child_exited && !t_movie_ended)
        return;
    s_child_exited = 0;

#if defined(_LINUX_DESKTOP)
    OXTPlayerHandle t_player(OXTPlayer::getplayers());
    while (t_player.IsValid())
    {
        OXTPlayerHandle t_next = t_player -> getnextplayer();
        pid_t t_pid = t_player -> getpid();
        if ((t_child_exited && t_pid > 0 && waitpid(t_pid, NULL, WNOHANG) == t_pid) ||
            (t_movie_ended && t_player -> takeended()))
        {
            // (playstop deletes a disposable player)
            t_player -> shutdown();
            if (t_player -> isdisposable())
                t_player -> playstop();
            else
                OXTscreen -> delaymessage(t_player, OXTM_play_stopped, NULL, NULL);
        }
        t_player = t_next;
    }
#endif /* LINUX_DESKTOP */

    if (t_child_exited)
        OXTS_checkprocesses();
}

////////////////////////////////////////////////////////////////////////////////

#ifndef _LINUX_SERVER
// Opens a document, a folder or a URL with the program the desktop opens
// it with: xdg-open, or else gnome-open under GNOME, or kde-open or
// "kfmclient exec" under KDE, the first of them that is installed. False
// when none is.
//
// Up to 0.2.9 this was a script that ran `launch <document> with
// "xdg-open"`, and so had the problems of `launch ... with`:
//   - xdg-open often stays running while the program it started does (it
//     waits for pcmanfm, the file manager of Raspberry Pi OS and LXDE, and
//     others), and `launch ... with` refuses a program that is still open,
//     so a second `launch document` (or `launch url`) did nothing at all
//     until that window was closed, with "process is already open" in the
//     result: the window of the first one stayed in front, as though the
//     second had opened it;
//   - the document went into the script's text in quotes, so a path that
//     held a quote broke the script and opened nothing.
// Now the program runs on its own (OXTLinuxRunProgram), the engine keeps no
// record of it, and the document is its one argument. `the openProcesses`
// no longer lists xdg-open after a launch.
static bool OXTLinuxOpenWithDesktop(const char *p_document)
{
    const char *t_xdg[] = { "xdg-open", p_document, NULL };
    if (OXTLinuxRunProgram(t_xdg, false))
        return true;

    const char *t_gnome_session = getenv("GNOME_DESKTOP_SESSION_ID");
    if (t_gnome_session != NULL && *t_gnome_session != 0)
    {
        const char *t_gnome[] = { "gnome-open", p_document, NULL };
        if (OXTLinuxRunProgram(t_gnome, false))
            return true;
    }

    const char *t_kde_session = getenv("KDE_FULL_SESSION");
    if (t_kde_session != NULL && *t_kde_session != 0)
    {
        const char *t_kde[] = { "kde-open", p_document, NULL };
        if (OXTLinuxRunProgram(t_kde, false))
            return true;
        const char *t_kfm[] = { "kfmclient", "exec", p_document, NULL };
        if (OXTLinuxRunProgram(t_kfm, false))
            return true;
    }

    return false;
}
#endif

// Sleeps for p_seconds at most, for what the engine waits for (OXTUnixWait) and
// what comes from p_descriptor, and for all that GLib, and so GTK, waits for: the
// display, a timer, something to read. Whether anything came.
static bool wait_with_glib(double p_seconds, int p_descriptor)
{
    GMainContext *t_context = g_main_context_default();
    gint t_priority;
    bool t_ready = g_main_context_prepare(t_context, &t_priority);

    // The first is not GLib's. Its own GPollFD is a struct pollfd: GLib calls poll()
    // with them. (Another thread can have added one meanwhile.)
    OXTAutoArray<struct pollfd> t_descriptors;
    GPollFD *t_glib_descriptors;
    gint t_glib_deadline, t_count = 0, t_room;
    do
    {
        t_room = t_count;
        if (!t_descriptors.Resize(t_room + 1))
            return false;
        t_glib_descriptors = reinterpret_cast<GPollFD *>(t_descriptors.Ptr() + 1);
        t_count = g_main_context_query(t_context, G_MAXINT, &t_glib_deadline, t_glib_descriptors, t_room);
    }
    while (t_count > t_room);
    t_descriptors[0].fd = p_descriptor;
    t_descriptors[0].events = POLLIN;

    // OXT-Beyond: wake no later than GLib's own deadline (-1 when it has none).
    // Without this a GLib timer source (the GTK frame clock, a queued redraw, a
    // menu's or popover's animation, WebKit's timers, every g_timeout_add)
    // fired only when an unrelated X event happened to end the wait, as
    // p_seconds can be the whole of a wait with no engine message due.
    // From HyperXTalk (Emily-Elizabeth Howard).
    //
    // A source that is not ready and has a deadline of 0 all the same is to be
    // looked at again soon. That of Chromium's message loop is like that from the
    // first browser on until the engine quits, as the engine runs that loop in
    // pieces (OXTScreenDC::DoRunloopActions). The engine did not sleep at all
    // then, and took most of a processor's time. It looks as often now as it runs
    // the loop.
    if (t_ready)
        p_seconds = 0.0;
    else if (t_glib_deadline == 0)
        p_seconds = OXTMin(p_seconds, 0.01);
    else if (t_glib_deadline > 0)
        p_seconds = OXTMin(p_seconds, t_glib_deadline / 1000.0);

    if (OXTUnixWait(p_seconds, t_descriptors.Ptr(), size_t(t_count) + 1))
        t_ready = true;

    // GLib learns what came, and deals with it when the engine next looks for
    // events (OXTScreenDC::EnqueueGdkEvents)
    g_main_context_check(t_context, G_MAXINT, t_glib_descriptors, t_count);
    return t_ready;
}

class OXTLinuxDesktop: public OXTLinuxProcesses
{
public:
    virtual OXTServiceInterface *QueryService(OXTServiceType type)
    {
        // No Linux-specific services
        return nil;
    }

    virtual bool Initialize(void)
    {
        IO_stdin = OXTsystem -> OpenFd(0, kOXTOpenFileModeRead);
        IO_stdout = OXTsystem -> OpenFd(1, kOXTOpenFileModeWrite);
        IO_stderr = OXTsystem -> OpenFd(2, kOXTOpenFileModeWrite);

        // Internally, LiveCode assumes sorting orders etc are those of en_US.
        // Additionally, the "native" string encoding for Linux is ISO-8859-1
        // (even if the Linux system is using something different).
        const char *t_internal_locale = "en_US.ISO-8859-1";
        setlocale(LC_CTYPE, t_internal_locale);
        setlocale(LC_COLLATE, t_internal_locale);
        // Numbers are always written and read with a ".", but the locale
        // the engine started with (the user's) can use a ",": strtod()
        // would then read "1.5" as 1. GTK resets this when it starts, but
        // with no UI it never does.
        setlocale(LC_NUMERIC, "C");

        struct sigaction action;
        memset((char *)&action, 0, sizeof(action));
        action.sa_sigaction = handle_signal;
        action.sa_flags = SA_RESTART | SA_SIGINFO;
        action.sa_flags |= SA_NOCLDSTOP;

        sigaction(SIGCHLD, &action, NULL);
        sigaction(SIGALRM, &action, NULL);

    #ifndef _DEBUG
        sigaction(SIGHUP, &action, NULL);
        sigaction(SIGINT, &action, NULL);
        sigaction(SIGQUIT, &action, NULL);
        sigaction(SIGILL, &action, NULL);
        sigaction(SIGIOT, &action, NULL);
        sigaction(SIGFPE, &action, NULL);
        sigaction(SIGBUS, &action, NULL);
        sigaction(SIGSEGV, &action, NULL);
        sigaction(SIGPIPE, &action, NULL);
        sigaction(SIGTERM, &action, NULL);
        sigaction(SIGUSR1, &action, NULL);
        sigaction(SIGUSR2, &action, NULL);
    #ifndef _LINUX
        sigaction(SIGSYS, &action, NULL);
    #endif
    #endif

#ifndef _SERVER
		// ST-2015-04-20: [[ Bug 15257 ]] Stdin shouldn't be set to
		// non-blocking in server.
        if (!IsInteractiveConsole(0))
            OXTS_lnx_nodelay(0);
#endif

        // MW-2013-10-01: [[ Bug 11160 ]] At the moment NBSP is not considered a space.
        OXTctypetable[160] &= ~(1 << 4);

        OXTExecContext ctxt(nil, nil, nil);
        OXTFilesSetShellCommand(ctxt, OXTSTR("/bin/sh"));
        return true;
    }

    virtual void Finalize(void)
    {
    }

    virtual void Debug(OXTStringRef p_string)
    {
		OXTAutoStringRefAsSysString t_string;
		if (t_string.Lock(p_string))
			syslog(LOG_DEBUG, "%s", *t_string);
    }

    virtual real64_t GetCurrentTime(void)
    {
        // OXT-Beyond: in 64 bits on 32-bit Linux too (sysunxdate.cpp), so
        // that the seconds and timers go on past 19 January 2038; the same
        // gettimeofday as before on 64-bit Linux
        return OXTS_unixnow();
    }

    virtual bool GetVersion(OXTStringRef& r_string)
    {
        struct utsname u;
        uname(&u);
        OXTAutoStringRef t_sysname, t_release;
        /* UNCHECKED */ OXTStringCreateWithSysString(u.sysname, &t_sysname);
        /* UNCHECKED */ OXTStringCreateWithSysString(u.release, &t_release);
        return OXTStringFormat(r_string, "%@ %@", *t_sysname, *t_release);
    }

    virtual bool GetMachine(OXTStringRef& r_string)
    {
        struct utsname u;
        uname(&u);
        return OXTStringCreateWithNativeChars((const char_t *)u.machine, OXTCStringLength(u.machine), r_string);
    }

    virtual bool GetAddress(OXTStringRef& r_address)
    {
        struct utsname u;
        uname(&u);
        OXTAutoStringRef t_nodename;
        /* UNCHECKED */ OXTStringCreateWithSysString(u.nodename, &t_nodename);
        return OXTStringFormat(r_address, "%@:%@", *t_nodename, OXTStartupGetEnginePath());
    }

    virtual uint32_t GetProcessId(void)
    {
        return getpid();
    }

    virtual void Alarm(real64_t p_when)
    {
        if (OXTStartupHasUI())
        {

            if (p_when != s_alarm)
            {
                s_alarm = p_when;
                update_timer();
            }
            if (p_when == 0.0)
                    alarmpending = False;
            else
                alarmpending = True;
        }
    }

    virtual void Sleep(real64_t p_when)
    {
        Boolean wasalarm = alarmpending;
        if (alarmpending)
            OXTS_alarm(0.0);

        struct timeval timeoutval;
        timeoutval.tv_sec = (long)p_when;
        timeoutval.tv_usec = (long)((p_when - floor(p_when)) * 1000000.0);
        select(0, NULL, NULL, NULL, &timeoutval);

        if (wasalarm)
            OXTS_alarm(CHECK_INTERVAL);
    }

    virtual uint32_t TextConvert(const void *p_string, uint32_t p_string_length, void *r_buffer, uint32_t p_buffer_length, uint32_t p_from_charset, uint32_t p_to_charset)
    {
        uint32_t t_used = 0;
        if (p_to_charset == LCH_UNICODE)
        {
            if (p_buffer_length == 0)
                t_used = p_string_length * 2;
            else
            {
                uint32_t t_count;
                unsigned char *t_input_ptr;
                uint2 *t_output_ptr;
                t_input_ptr = (unsigned char*)p_string;
                t_output_ptr = (uint2*)r_buffer;

                t_count = OXTU_min(p_string_length, p_buffer_length / 2);
                for(uint32_t i = 0; i < t_count; ++i)
                    t_output_ptr[i] = t_input_ptr[i];
                t_used = t_count * 2;
            }
        }
        else if (p_from_charset == LCH_UNICODE)
        {
            if (p_buffer_length == 0)
                t_used = p_string_length / 2;
            else
            {
                uint4 t_count;
                unsigned char *t_output_ptr;
                uint2 *t_input_ptr;
                t_input_ptr = (uint2*)p_string;
                t_output_ptr = (unsigned char*)r_buffer;

                t_count = OXTU_min(p_string_length / 2, p_buffer_length);
                for(uint4 i = 0; i < t_count; ++i)
                    t_output_ptr[i] = (unsigned char)t_input_ptr[i];
                t_used = t_count;
            }
        }
        return t_used;
    }

    virtual bool TextConvertToUnicode(uint32_t p_input_encoding, const void *p_input, uint4 p_input_length, void *p_output, uint4& p_output_length, uint4& r_used)
    {
        if (p_input_length == 0)
        {
            r_used = 0;
            return true;
        }

        if (p_output_length == 0)
        {
            r_used = p_input_length * 4;
            return false;
        }

        const char *t_encoding;
        t_encoding = NULL;

        if (p_input_encoding >= kOXTTextEncodingWindowsNative)
        {
            // OXT-Beyond: a page that is not here, as RTF can name any
            // (\ansicpg0), is read as 1252: its ASCII letters are the same.
            // Without a converter the engine ended.
            t_encoding = "WINDOWS-1252";

            struct { uint4 codepage; const char *encoding; } s_codepage_map[] =
            {
                {437, "CP437" },
                {850, "CP850" },
                {932, "CP932" },
                {949, "CP949" },
                {1361, "CP1361" },
                {936, "CP936" },
                {950, "CP950" },
                {1253, "WINDOWS-1253" },
                {1254, "WINDOWS-1254" },
                {1258, "WINDOWS-1258" },
                {1255, "WINDOWS-1255" },
                {1256, "WINDOWS-1256" },
                {1257, "WINDOWS-1257" },
                {1251, "WINDOWS-1251" },
                {874, "CP874" },
                {1250, "WINDOWS-1250" },
                {1252, "WINDOWS-1252" },
                {10000, "MACINTOSH" },
                {65001, "UTF-8" }
            };

            for(uint4 i = 0; i < sizeof(s_codepage_map) / sizeof(s_codepage_map[0]); ++i)
                if (s_codepage_map[i] . codepage == p_input_encoding - kOXTTextEncodingWindowsNative)
                {
                    t_encoding = s_codepage_map[i] . encoding;
                    break;
                }

        }
        else if (p_input_encoding >= kOXTTextEncodingMacNative)
            t_encoding = "MACINTOSH";

        // OXT-Beyond: iconv_open gives -1, not NULL, when it has no converter.
        // Text that is in no code page (that of a symbol font) has none
        // either, and nothing comes out for it, as on Windows.
        iconv_t t_converter;
        t_converter = (iconv_t)-1;
        if (t_encoding != NULL)
        {
            t_converter = fetch_converter(t_encoding);
            if (t_converter == (iconv_t)-1 && !OXTMemoryHasFailed())
                t_converter = fetch_converter("WINDOWS-1252");
        }

        if (t_converter == (iconv_t)-1)
        {
            r_used = 0;
            return true;
        }

        char *t_in_bytes;
        char *t_out_bytes;
        size_t t_in_bytes_left;
        size_t t_out_bytes_left;

        t_in_bytes = (char *)p_input;
        t_in_bytes_left = p_input_length;
        t_out_bytes = (char *)p_output;
        t_out_bytes_left = p_output_length;

        iconv(t_converter, NULL, NULL, NULL, NULL);

        while (true)
        {
            bool t_all_read;
            t_all_read = iconv(t_converter, &t_in_bytes, &t_in_bytes_left, &t_out_bytes, &t_out_bytes_left) != (size_t)-1;

            // OXT-Beyond: a converter can hold the last letter back, for an
            // accent that may follow (Vietnamese), and is asked for it here.
            // It came out before the next text to be converted, or not at all.
            if ((!t_all_read && errno == E2BIG) ||
                iconv(t_converter, NULL, NULL, &t_out_bytes, &t_out_bytes_left) == (size_t)-1 ||
                (!t_all_read && t_out_bytes_left < 2))
            {
                r_used = 4 * p_input_length;
                return false;
            }

            if (t_all_read)
                break;

            // OXT-Beyond: a byte that the code page has no character for, or
            // a character that is cut off: U+FFFD for it, and on with the
            // next, as in the web engine. The text ended there, and what was
            // in memory came after it.
            t_out_bytes[0] = (char)0xFD;
            t_out_bytes[1] = (char)0xFF;
            t_out_bytes += 2;
            t_out_bytes_left -= 2;
            t_in_bytes += 1;
            t_in_bytes_left -= 1;
        }

        r_used = p_output_length - t_out_bytes_left;

        return true;
    }

    virtual uint32_t GetSystemError(void)
    {
        return errno;
    }

    virtual Boolean Poll(real8 p_delay, int p_fd)
    {
        // The alarm that has a script look for Control-period now and then
        // (OXTScreenDC::abortkey) would only end the sleep. (It went on after that
        // only when something had ended it: once the time of a "wait" had passed,
        // Control-period did not stop the script any more.)
        Boolean t_had_alarm = alarmpending;
        if (t_had_alarm)
            OXTS_alarm(0.0);

        Boolean t_something = wait_with_glib(p_delay, p_fd);

        if (t_had_alarm)
            OXTS_alarm(CHECK_INTERVAL);
        return t_something;
    }

    virtual Boolean IsInteractiveConsole(int p_fd)
    {
        return isatty(p_fd) != 0;
    }

    virtual int GetErrno(void)
    {
        return errno;
    }

    virtual void SetErrno(int p_errno)
    {
        errno = p_errno;
    }

    virtual void LaunchDocument(OXTStringRef p_document)
    {
#ifdef _LINUX_SERVER
        OXTScriptResultSet("not supported");
#else
        const char * p_mime_type;
        GList * p_args = NULL;
        GnomeVFSMimeApplication * p_gvfs ;

        if (OXTLinuxHasLibGnome())
        {
            if (gnome_vfs_initialized())
            {
                OXTAutoStringRefAsSysString t_document_sys;
                /* UNCHECKED */ t_document_sys.Lock(p_document);

                p_mime_type = gnome_vfs_get_mime_type_for_name(*t_document_sys);
                p_gvfs = gnome_vfs_mime_get_default_application_for_uri(*t_document_sys, p_mime_type);
                if (p_gvfs != NULL)
                {
                    p_args = g_list_append(p_args, (gpointer)*t_document_sys);
                    gnome_vfs_mime_application_launch(p_gvfs, p_args);
                    g_list_free(p_args);
                }
            }
            else
                OXTScriptResultSet("not supported");
        }
        else
        {
            LaunchUrl(p_document);
        }
#endif
    }

    virtual void LaunchUrl(OXTStringRef p_document)
    {
#ifdef _LINUX_SERVER
        OXTScriptResultSetValue(OXTSTR("no association"));
        return;
#else
        GError *err = NULL;
        if (OXTLinuxHasLibGnome())
        {
            OXTAutoStringRefAsSysString t_document_sys;
            /* UNCHECKED */ t_document_sys.Lock(p_document);
            if (!gnome_url_show(*t_document_sys, &err))
                OXTScriptResultSet(err->message);
        }
        else
        {
            OXTAutoStringRefAsSysString t_document_sys;
            if (!t_document_sys.Lock(p_document))
            {
                OXTScriptResultSet("not supported");
                return;
            }
            // (a bare path that is there comes without %XX, see
            // OXTFilesExecLaunchUrl)
            if (OXTLinuxOpenWithDesktop(*t_document_sys))
                OXTScriptResultClear();
            else
                OXTScriptResultSet("not supported");
        }
#endif
    }

    virtual void DoAlternateLanguage(OXTStringRef p_script, OXTStringRef p_language)
    {
        OXTScriptResultSet("alternate language not found");
    }

    virtual bool AlternateLanguages(OXTListRef& r_list)
    {
        r_list = OXTValueRetain(kOXTEmptyList);
        return true;
    }

    virtual bool GetDNSservers(OXTListRef& r_list)
    {
        OXTAutoListRef t_list;

        OXTScriptResultClear();
        OXTDefaultStackGet()->domess(OXTSTR(DNS_SCRIPT));

        return OXTListCreateMutable('\n', &t_list) &&
            OXTListAppend(*t_list, OXTScriptResultGet()) &&
            OXTListCopy(*t_list, r_list);
    }
    
    virtual void ShowMessageDialog(OXTStringRef p_title,
                                   OXTStringRef p_message)
    {
        OXTAutoStringRefAsUTF8String t_title_utf8;
        if (!t_title_utf8 . Lock(p_title))
            return;
        
        OXTAutoStringRefAsUTF8String t_message_utf8;
        if (!t_message_utf8 . Lock(p_message))
            return;
        
        typedef GtkMessageDialog *(*gtk_message_dialog_newPTR)(GtkWindow *parent,
                                                               GtkDialogFlags flags,
                                                               GtkMessageType type,
                                                               GtkButtonsType buttons,
                                                               const gchar *message_format,
                                                               ...);
        extern gtk_message_dialog_newPTR gtk_message_dialog_new_ptr;
        
        GtkMessageDialog *t_dialog;
        t_dialog = gtk_message_dialog_new_ptr(NULL,
                                              GTK_DIALOG_MODAL,
                                              GTK_MESSAGE_INFO,
                                              GTK_BUTTONS_CLOSE,
                                              "%s",
                                              *t_title_utf8);
        
        typedef void (*gtk_message_dialog_format_secondary_textPTR)(GtkMessageDialog *message_dialog,
                                                                    const gchar *message_format,
                                                                    ...);
        extern gtk_message_dialog_format_secondary_textPTR gtk_message_dialog_format_secondary_text_ptr;
        gtk_message_dialog_format_secondary_text_ptr(t_dialog,
                                                     "%s",
                                                     *t_message_utf8);
        gtk_dialog_run(GTK_DIALOG(t_dialog));
        gtk_widget_destroy(GTK_WIDGET(t_dialog));
    }
};

OXTSystemInterface *OXTSystemCreate(void)
{
    return new OXTLinuxDesktop;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTS_get_browsers(OXTStringRef &r_browsers)
{
    r_browsers = nullptr;
    return true;
}
