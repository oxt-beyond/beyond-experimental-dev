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

// The files and folders of Linux. (These were in dsklnx.cpp.)

#include "lnxprefix.h"

#include "osspec.h"
#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"
#include "system.h"
#include "foundation.h"

#include "util.h"
#include "globals.h"
#include "startup.h"
#include "engine-stop.h"
#include "files-settings.h"
#include "variable.h"

#include "dsklnxfiles.h"

#include <sys/mman.h>
#include <sys/dir.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/wait.h>
#include <termios.h>
#include <pwd.h>
#include <fcntl.h>

#include <gtk/gtk.h>

// g_get_user_special_dir and GUserDirectory are GLib 2.14. The GLib headers
// the engine builds with (thirdparty/headers/linux, GLib 2.10) do not declare
// them; linux.stubs loads the function from the system's GLib at run time,
// and every distribution the engine runs on has 2.14 or later.
#if !GLIB_CHECK_VERSION(2, 14, 0)
typedef enum
{
    G_USER_DIRECTORY_DESKTOP,
    G_USER_DIRECTORY_DOCUMENTS,
    G_USER_DIRECTORY_DOWNLOAD,
    G_USER_DIRECTORY_MUSIC,
    G_USER_DIRECTORY_PICTURES,
    G_USER_DIRECTORY_PUBLIC_SHARE,
    G_USER_DIRECTORY_TEMPLATES,
    G_USER_DIRECTORY_VIDEOS,
    G_USER_N_DIRECTORIES
} GUserDirectory;
extern "C" const gchar *g_get_user_special_dir(GUserDirectory directory);
#endif

////////////////////////////////////////////////////////////////////////////////

static void parseSerialControlStr(char *setting, struct termios *theTermios)
{
    int baud = 0;
    char *type = setting;
    char *value = NULL;
    if ((value = strchr(type, '=')) != NULL)
    {
        *value++ = '\0';
        if (OXTU_strncasecmp(type, "baud", strlen(type)) == 0)
        {
            long baudrate = strtol(value, NULL, 10);
            
            switch(baudrate)
            {
            case 4000000: baud = B4000000; break;
            case 3500000: baud = B3500000; break;
            case 3000000: baud = B3000000; break;
            case 2500000: baud = B2500000; break;
            case 2000000: baud = B2000000; break;
            case 1500000: baud = B1500000; break;
            case 1152000: baud = B1152000; break;
            case 1000000: baud = B1000000; break;
            case 921600: baud = B921600; break;
            case 576000: baud = B576000; break;
            case 500000: baud = B500000; break;
            case 460800: baud = B460800; break;
            case 230400: baud = B230400; break;
            case 115200: baud = B115200; break;
            case 57600: baud = B57600; break;
            case 38400: baud = B38400; break;
            case 19200: baud = B19200; break;
            case 9600: baud = B9600; break;
            case 4800: baud = B4800; break;
            case 2400: baud = B2400; break;
            case 1800: baud = B1800; break;
            case 1200: baud = B1200; break;
            case 600: baud = B600; break;
            case 300: baud = B300; break;
            default:
                baud = B9600;
                break;
            }
            
            cfsetispeed(theTermios, baud);
            cfsetospeed(theTermios, baud);
        }
        else if (OXTU_strncasecmp(type, "parity", strlen(type)) == 0)
        {
            if (value[0] == 'N' || value[0] == 'n')
                theTermios->c_cflag &= ~(PARENB | PARODD);
            else if (value[0] == 'O' || value[0] == 'o')
                theTermios->c_cflag |= PARENB | PARODD;
            else if (value[0] == 'E' || value[0] == 'e')
            {
                theTermios->c_cflag |= PARENB;
                theTermios->c_cflag &= ~PARODD;
            }
        }
        else if (OXTU_strncasecmp(type, "data", strlen(type)) == 0)
        {
            short data = atoi(value);
            tcflag_t t_size;
            switch (data)
            {
            case 5:
                t_size = CS5;
                break;
            case 6:
                t_size = CS6;
                break;
            case 7:
                t_size = CS7;
                break;
            case 8:
                t_size = CS8;
                break;
            default:
                t_size = theTermios->c_cflag & CSIZE;
                break;
            }
            // The size is a field, so clear it before setting it: ORing CS7
            // onto CS8 leaves CS8.
            theTermios->c_cflag = (theTermios->c_cflag & ~CSIZE) | t_size;
        }
        else if (OXTU_strncasecmp(type, "stop", strlen(type)) == 0)
        {
            double stopbit = strtol(value, NULL, 10);
            if (stopbit == 1.0)
                theTermios->c_cflag &= ~CSTOPB;
            else if (stopbit == 1.5)
                theTermios->c_cflag &= ~CSTOPB;
            else if (stopbit == 2.0)
                theTermios->c_cflag |= CSTOPB;
        }
    }
}

static bool configureSerialPort(int sRefNum)
{/****************************************************************************
     *parse OXTserialcontrolstring and set the serial output port to the settings*
     *defined by OXTserialcontrolstring accordingly                              *
     ****************************************************************************/
    //initialize to the default setting
    struct termios	theTermios;
    if (tcgetattr(sRefNum, &theTermios) < 0)
    {
        // A device that isn't a terminal (a printer, say) has nothing to
        // configure. Any other failure fails the open.
        return errno == ENOTTY;
    }
    
    // Raw mode: no echo, no line buffering, no CR and LF translation and no
    // XON/XOFF, so that bytes pass through as they are. The receiver is on
    // and the modem control lines are ignored. The default is 9600 8N1.
    cfmakeraw(&theTermios);
    theTermios.c_cflag &= ~(CSIZE | PARENB | PARODD | CSTOPB | CRTSCTS | HUPCL);
    theTermios.c_cflag |= CS8 | CLOCAL | CREAD;
    theTermios.c_cc[VMIN] = 1;
    theTermios.c_cc[VTIME] = 0;
    cfsetispeed(&theTermios,  B9600);
    cfsetospeed(&theTermios,  B9600);

    // OXT-Beyond: no setting has a character that the system's encoding does
    // not have. The engine ended.
    OXTAutoStringRefAsSysString t_serial_settings;
    if (!t_serial_settings.Lock(OXTFilesFileSettings() . serial_control))
        return false;
    char *controlptr = strclone(*t_serial_settings);
    char *str = controlptr;
    char *each = NULL;
    while ((each = strchr(str, ' ')) != NULL)
    {
        *each = '\0';
        each++;
        parseSerialControlStr(str, &theTermios);
        str = each;
    }

    //configure the serial output device
    parseSerialControlStr(str,&theTermios);
    delete[] controlptr;
    
    return tcsetattr(sRefNum, TCSANOW, &theTermios) == 0;
}

////////////////////////////////////////////////////////////////////////////////

// A path as the system's calls take it. Where there is none (the system's encoding does
// not have one of its characters, or there is no memory for it) it is false, and errno says
// what the calls said that were given it all the same: EFAULT.
class OXTLinuxPath
{
public:
    explicit OXTLinuxPath(OXTStringRef p_path)
        : m_is_there(p_path != nil && m_path.Lock(p_path))
    {
        if (!m_is_there)
            errno = EFAULT;
    }

    explicit operator bool(void) const
    {
        return m_is_there;
    }

    const char *operator *(void) const
    {
        return *m_path;
    }

private:
    OXTAutoStringRefAsSysString m_path;
    bool m_is_there;
};

bool OXTS_lnx_is_link(OXTStringRef p_path)
{
    OXTLinuxPath t_path(p_path);
    struct stat64 buf;
    return t_path && lstat64(*t_path, &buf) == 0 && S_ISLNK(buf.st_mode);
}

////////////////////////////////////////////////////////////////////////////////

class OXTStdioFileHandle: public OXTSystemFileHandle
{
public:
    OXTStdioFileHandle(FILE* p_fptr)
    {
        m_fptr = p_fptr;
        m_is_eof = false;
    }
    
    virtual void Close(void)
    {
        if (m_fptr != NULL)
            fclose(m_fptr);
        
        delete this;
    }
    
    // Returns true if an attempt has been made to read past the end of the
    // stream.
    virtual bool IsExhausted(void)
    {
        return feof(m_fptr);
    }
    
    virtual bool Read(void *p_buffer, uint32_t p_length, uint32_t& r_read)
    {
        if (OXTEngineAreScriptsAborted() || p_buffer == NULL)
            return false;
        
        char *sptr = (char *)p_buffer;
        uint4 nread;
        uint4 toread = p_length;
        uint4 offset = 0;
        errno = 0;
        while ((nread = fread(&sptr[offset], 1, toread, m_fptr)) != toread)
        {
            offset += nread;
            r_read = offset;
            if (ferror(m_fptr))
            {
                clearerr(m_fptr);
                
                if (errno == EAGAIN)
                    return true;
                
                if (errno == EINTR)
                {
                    toread -= nread;
                    continue;
                }
            }
            
            return false;
        }
        
        r_read = offset + nread;
        return true;
    }
    
    virtual bool Write(const void *p_buffer, uint32_t p_length)
    {
        // (An empty value may have no memory)
        if (p_length != 0 && fwrite(p_buffer, 1, p_length, m_fptr) != p_length)
            return false;
        
        return true;
    }
    
    virtual bool Seek(int64_t p_offset, int p_dir)
    {
        return fseeko64(m_fptr, p_offset, p_dir > 0 ? SEEK_SET : (p_dir < 0 ? SEEK_END : SEEK_CUR)) == 0;
    }
    
    virtual bool Truncate(void)
    {
        return ftruncate(fileno(m_fptr), ftell(m_fptr)) == 0;
    }
    
    virtual bool Sync(void)
    {
        if (m_fptr != NULL)
        {
            int64_t pos = ftello64(m_fptr);
            if (fseeko64(m_fptr, pos, SEEK_SET) != 0)
                return false;
        }
        return true;
    }
    
    virtual bool Flush(void)
    {
        if (fflush(m_fptr))
            return false;
        
        return true;
    }
    
    virtual bool PutBack(char p_char)
    {
        // OXT-Beyond: ungetc gives back an unsigned char, so for one that is not
        //   ASCII this said that nothing had been put back, though it had been.
        return ungetc((unsigned char)p_char, m_fptr) != EOF;
    }
    
    virtual int64_t Tell(void)
    {
        return ftello64(m_fptr);
    }
    
    virtual void *GetFilePointer(void)
    {
        return (void*)m_fptr;
    }
    
    virtual uint64_t GetFileSize(void)
    {
        struct stat64 buf;
        
        int fd = fileno(m_fptr);
        
        if (fstat64(fd, &buf))
            return 0;
        
        return buf.st_size;
    }
    
    virtual bool TakeBuffer(void*& r_buffer, size_t& r_length)
    {
        return false;
    }
    
    virtual FILE* GetStream(void)
    {
        return m_fptr;
    }
    
private:
    FILE *m_fptr;
    bool m_is_eof;
};

////////////////////////////////////////////////////////////////////////////////
//
//  OXT-Beyond: moving to the trash and revealing in the file manager
//
//  "move file <path> to trash" and "show <path> in finder" (OXTSystemInterface's
//  MoveToTrash and RevealInFileManager), from HyperXTalk (Emily-Elizabeth
//  Howard, #538 and #539). HyperXTalk's Linux versions ran their commands
//  through the shell with the path in quotes, which a path holding a quote,
//  a $ or a backquote broke out of; these run each program directly, with
//  the path as one argument of its own. The trash follows the
//  freedesktop.org Trash specification when gio is not there to do it.
//

#include <spawn.h>

extern char **environ;

// Runs the program argv[0] (found on the PATH) with its input and output
// thrown away. With p_wait it waits for it and answers whether it exited
// with 0. Without, it leaves it running on its own and answers whether it
// started: a short-lived "sh -c" in the middle starts it in the background
// and exits at once, so that the program is not the engine's child and
// leaves nothing to reap. The program and its arguments go to sh as sh's
// own arguments ("$@"), never inside the command's text
bool OXTLinuxRunProgram(const char *const *p_argv, bool p_wait)
{
    const char *t_args[16];
    const char *const *t_argv = p_argv;
    if (!p_wait)
    {
        int t_count = 0;
        t_args[t_count++] = "sh";
        t_args[t_count++] = "-c";
        t_args[t_count++] = "command -v \"$1\" >/dev/null 2>&1 || exit 127; \"$@\" & exit 0";
        t_args[t_count++] = "sh";
        for (int i = 0; p_argv[i] != NULL; i++)
        {
            if (t_count == 15)
                return false;
            t_args[t_count++] = p_argv[i];
        }
        t_args[t_count] = NULL;
        t_argv = t_args;
    }

    posix_spawn_file_actions_t t_actions;
    if (posix_spawn_file_actions_init(&t_actions) != 0)
        return false;
    posix_spawn_file_actions_addopen(&t_actions, 0, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_addopen(&t_actions, 1, "/dev/null", O_WRONLY, 0);
    posix_spawn_file_actions_addopen(&t_actions, 2, "/dev/null", O_WRONLY, 0);

    pid_t t_pid = -1;
    bool t_ok = posix_spawnp(&t_pid, t_argv[0], &t_actions, NULL,
                             const_cast<char *const *>(t_argv), environ) == 0;
    posix_spawn_file_actions_destroy(&t_actions);
    if (!t_ok)
        return false;

    // The engine reaps only the processes it started with open process,
    // each by its own id, so this wait is the only one for this child
    int t_status = 0;
    pid_t t_waited;
    do
        t_waited = waitpid(t_pid, &t_status, 0);
    while (t_waited == -1 && errno == EINTR);
    return t_waited == t_pid && WIFEXITED(t_status) && WEXITSTATUS(t_status) == 0;
}

// A path as a file: URI's path, or a .trashinfo's Path: every byte but the
// unreserved ones and "/" written as %XX (RFC 3986)
static bool OXTLinuxPercentEncodePath(const char *p_path, OXTAutoArray<char> &r_encoded)
{
    static const char s_hex[] = "0123456789ABCDEF";
    for (const unsigned char *t_byte = (const unsigned char *)p_path; *t_byte != 0; t_byte++)
    {
        unsigned char c = *t_byte;
        bool t_plain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                       (c >= '0' && c <= '9') || c == '-' || c == '.' ||
                       c == '_' || c == '~' || c == '/';
        if (t_plain)
        {
            if (!r_encoded.Push((char)c))
                return false;
        }
        else if (!r_encoded.Push('%') ||
                 !r_encoded.Push(s_hex[c >> 4]) ||
                 !r_encoded.Push(s_hex[c & 15]))
            return false;
    }
    return r_encoded.Push('\0');
}

// Makes the folder and any folders above it that are missing, as mkdir -p
static void OXTLinuxMakeFolders(const char *p_path, mode_t p_mode)
{
    char t_path[PATH_MAX];
    size_t t_length = strlen(p_path);
    if (t_length >= sizeof(t_path))
        return;
    memcpy(t_path, p_path, t_length + 1);
    for (size_t i = 1; i <= t_length; i++)
        if (t_path[i] == '/' || t_path[i] == '\0')
        {
            char t_saved = t_path[i];
            t_path[i] = '\0';
            mkdir(t_path, p_mode);
            t_path[i] = t_saved;
        }
}

// The freedesktop.org Trash specification's home trash: the file goes to
// $XDG_DATA_HOME/Trash/files (or ~/.local/share/Trash/files) under a name no
// other trashed file has, with a .trashinfo of that name in Trash/info that
// says where it was and when it went, made first, as the specification
// asks. Only a file on the same file system as the home trash can go there
// (rename does not cross file systems); for any other this answers false,
// and nothing is changed
static bool OXTLinuxMoveToHomeTrash(const char *p_path)
{
    char t_trash[PATH_MAX];
    const char *t_data_home = getenv("XDG_DATA_HOME");
    if (t_data_home != NULL && t_data_home[0] == '/')
    {
        if (snprintf(t_trash, sizeof(t_trash), "%s/Trash", t_data_home) >= (int)sizeof(t_trash))
            return false;
    }
    else
    {
        const char *t_home = getenv("HOME");
        if (t_home == NULL || t_home[0] != '/')
            return false;
        if (snprintf(t_trash, sizeof(t_trash), "%s/.local/share/Trash", t_home) >= (int)sizeof(t_trash))
            return false;
    }

    char t_files[PATH_MAX], t_info[PATH_MAX];
    if (snprintf(t_files, sizeof(t_files), "%s/files", t_trash) >= (int)sizeof(t_files) ||
        snprintf(t_info, sizeof(t_info), "%s/info", t_trash) >= (int)sizeof(t_info))
        return false;
    OXTLinuxMakeFolders(t_files, 0700);
    OXTLinuxMakeFolders(t_info, 0700);

    // The path, without any "/" at its end, and the name it ends in
    char t_source[PATH_MAX];
    size_t t_source_length = strlen(p_path);
    if (t_source_length == 0 || t_source_length >= sizeof(t_source))
        return false;
    memcpy(t_source, p_path, t_source_length + 1);
    while (t_source_length > 1 && t_source[t_source_length - 1] == '/')
        t_source[--t_source_length] = '\0';
    const char *t_name = strrchr(t_source, '/');
    t_name = t_name != NULL ? t_name + 1 : t_source;
    if (t_name[0] == '\0')
        return false;

    OXTAutoArray<char> t_encoded;
    if (!OXTLinuxPercentEncodePath(t_source, t_encoded))
        return false;

    char t_date[32];
    struct tm t_local;
    if (!OXTS_unixlocaltime(t_local))
        return false;
    strftime(t_date, sizeof(t_date), "%Y-%m-%dT%H:%M:%S", &t_local);

    for (int t_try = 1; t_try < 10000; t_try++)
    {
        char t_trashed_name[NAME_MAX + 1];
        int t_written_length;
        if (t_try == 1)
            t_written_length = snprintf(t_trashed_name, sizeof(t_trashed_name), "%s", t_name);
        else
            t_written_length = snprintf(t_trashed_name, sizeof(t_trashed_name), "%s.%d", t_name, t_try);
        if (t_written_length >= (int)sizeof(t_trashed_name) - 10)
            return false;

        char t_info_file[PATH_MAX], t_destination[PATH_MAX];
        if (snprintf(t_info_file, sizeof(t_info_file), "%s/%s.trashinfo", t_info, t_trashed_name) >= (int)sizeof(t_info_file) ||
            snprintf(t_destination, sizeof(t_destination), "%s/%s", t_files, t_trashed_name) >= (int)sizeof(t_destination))
            return false;

        // The .trashinfo is made first, and only if there is none of that
        // name: that is what keeps the name for this file
        int t_fd = open(t_info_file, O_WRONLY | O_CREAT | O_EXCL, 0600);
        if (t_fd < 0)
        {
            if (errno == EEXIST)
                continue;
            return false;
        }

        // A file of that name in Trash/files with no .trashinfo is left as
        // it is, and another name taken
        struct stat t_stat;
        if (lstat(t_destination, &t_stat) == 0)
        {
            close(t_fd);
            unlink(t_info_file);
            continue;
        }

        FILE *t_stream = fdopen(t_fd, "w");
        if (t_stream == NULL)
        {
            close(t_fd);
            unlink(t_info_file);
            return false;
        }
        bool t_written = fprintf(t_stream, "[Trash Info]\nPath=%s\nDeletionDate=%s\n", t_encoded.Ptr(), t_date) > 0;
        t_written = fclose(t_stream) == 0 && t_written;

        if (!t_written || rename(t_source, t_destination) != 0)
        {
            unlink(t_info_file);
            return false;
        }
        return true;
    }

    return false;
}

static bool OXTLinuxMoveToTrash(OXTStringRef p_native_path)
{
    OXTAutoStringRefAsSysString t_path;
    if (!t_path.Lock(p_native_path) || (*t_path)[0] != '/')
        return false;

    // gio, which every desktop that has a trash has, knows the trash of
    // every disk; when it is not there, or could not do it, the home trash
    const char *t_gio[] = { "gio", "trash", "--", *t_path, NULL };
    if (OXTLinuxRunProgram(t_gio, true))
        return true;

    // If gio failed and the file is gone all the same, the home trash has
    // nothing to take, and where the file went is not known: a failure
    struct stat t_stat;
    if (lstat(*t_path, &t_stat) != 0)
        return false;

    return OXTLinuxMoveToHomeTrash(*t_path);
}

#ifndef _LINUX_SERVER
static bool OXTLinuxRevealInFileManager(OXTStringRef p_native_path)
{
    OXTAutoStringRefAsSysString t_path;
    if (!t_path.Lock(p_native_path) || (*t_path)[0] != '/')
        return false;

    const char *t_desktop = getenv("XDG_CURRENT_DESKTOP");
    if (t_desktop == NULL)
        t_desktop = "";

    // Cinnamon's Nemo answers the D-Bus call below with an error in some
    // versions (HyperXTalk found); given a file, it opens its folder with
    // it selected
    if (strcasestr(t_desktop, "Cinnamon") != NULL)
    {
        const char *t_nemo[] = { "nemo", *t_path, NULL };
        if (OXTLinuxRunProgram(t_nemo, false))
            return true;
    }

    // The file managers that can select a file answer
    // org.freedesktop.FileManager1's ShowItems (Nautilus, Dolphin, Caja,
    // Thunar, Nemo...), given the file as a file: URI
    OXTAutoArray<char> t_encoded;
    if (OXTLinuxPercentEncodePath(*t_path, t_encoded))
    {
        OXTAutoArray<char> t_items;
        const char *t_prefix = "array:string:file://";
        size_t t_prefix_length = strlen(t_prefix);
        size_t t_encoded_length = strlen(t_encoded.Ptr());
        if (t_items.New(t_prefix_length + t_encoded_length + 1))
        {
            memcpy(t_items.Ptr(), t_prefix, t_prefix_length);
            memcpy(t_items.Ptr() + t_prefix_length, t_encoded.Ptr(), t_encoded_length + 1);
            const char *t_dbus[] = { "dbus-send", "--session", "--print-reply",
                "--reply-timeout=2000", "--dest=org.freedesktop.FileManager1",
                "/org/freedesktop/FileManager1",
                "org.freedesktop.FileManager1.ShowItems",
                t_items.Ptr(), "string:", NULL };
            if (OXTLinuxRunProgram(t_dbus, true))
                return true;
        }
    }

    // The file managers that select a file named on their command line
    if (strcasestr(t_desktop, "KDE") != NULL)
    {
        const char *t_dolphin[] = { "dolphin", "--select", *t_path, NULL };
        if (OXTLinuxRunProgram(t_dolphin, false))
            return true;
    }
    {
        const char *t_nautilus[] = { "nautilus", "--select", *t_path, NULL };
        if (OXTLinuxRunProgram(t_nautilus, false))
            return true;
    }

    // Last, the folder that holds it, opened, with nothing selected
    char t_parent[PATH_MAX];
    size_t t_length = strlen(*t_path);
    if (t_length >= sizeof(t_parent))
        return false;
    memcpy(t_parent, *t_path, t_length + 1);
    while (t_length > 1 && t_parent[t_length - 1] == '/')
        t_parent[--t_length] = '\0';
    char *t_slash = strrchr(t_parent, '/');
    if (t_slash == NULL)
        return false;
    if (t_slash == t_parent)
        t_parent[1] = '\0';
    else
        *t_slash = '\0';
    const char *t_open[] = { "xdg-open", t_parent, NULL };
    return OXTLinuxRunProgram(t_open, false);
}
#endif

////////////////////////////////////////////////////////////////////////////////

Boolean OXTLinuxFiles::CreateFolder(OXTStringRef p_path)
{
    OXTAutoStringRef t_resolved_path_string;
    if (!OXTS_resolvepath(p_path, &t_resolved_path_string))
        return false;

    OXTLinuxPath t_path(*t_resolved_path_string);
    return t_path && mkdir(*t_path, 0777) == 0;
}

Boolean OXTLinuxFiles::DeleteFolder(OXTStringRef p_path)
{
    OXTAutoStringRef t_resolved_path_string;
    if (!OXTS_resolvepath(p_path, &t_resolved_path_string))
        return false;

    OXTLinuxPath t_path(*t_resolved_path_string);
    return t_path && rmdir(*t_path) == 0;
}

Boolean OXTLinuxFiles::DeleteFile(OXTStringRef p_path)
{
    OXTAutoStringRef t_resolved_path;
    if (!OXTS_resolvepath(p_path, &t_resolved_path))
        return false;

    OXTLinuxPath t_path(*t_resolved_path);
    return t_path && unlink(*t_path) == 0;
}

// OXT-Beyond: see OXTLinuxMoveToTrash and OXTLinuxRevealInFileManager
bool OXTLinuxFiles::MoveToTrash(OXTStringRef p_native_path)
{
    return OXTLinuxMoveToTrash(p_native_path);
}

bool OXTLinuxFiles::RevealInFileManager(OXTStringRef p_native_path)
{
#ifdef _LINUX_SERVER
    return false;
#else
    return OXTLinuxRevealInFileManager(p_native_path);
#endif
}

Boolean OXTLinuxFiles::RenameFileOrFolder(OXTStringRef p_old_name, OXTStringRef p_new_name)
{
    OXTAutoStringRef t_old_resolved_path, t_new_resolved_path;
    if (!OXTS_resolvepath(p_old_name, &t_old_resolved_path) ||
        !OXTS_resolvepath(p_new_name, &t_new_resolved_path))
        return False;

    OXTLinuxPath t_from(*t_old_resolved_path), t_to(*t_new_resolved_path);
    if (!t_from || !t_to)
        return False;

    Boolean done;
#ifndef NORENAME
    done = rename(*t_from, *t_to) == 0;
#else
    // doesn't work on directories
    done = True;
    if (link(*t_from, *t_to) != 0)
        done = False;
    else
        if (unlink(*t_from) != 0)
        {
            unlink(*t_to);
            done = False;
        }
#endif

    return done;
}

Boolean OXTLinuxFiles::BackupFile(OXTStringRef p_old_name, OXTStringRef p_new_name)
{
    return OXTS_rename(p_old_name, p_new_name);
}

Boolean OXTLinuxFiles::UnbackupFile(OXTStringRef p_old_name, OXTStringRef p_new_name)
{
    return OXTS_rename(p_old_name, p_new_name);
}

Boolean OXTLinuxFiles::CreateAlias(OXTStringRef p_target, OXTStringRef p_alias)
{
    OXTAutoStringRef t_target;
    OXTAutoStringRef t_alias;
    if (!OXTS_resolvepath(p_target, &t_target) || !OXTS_resolvepath(p_alias, &t_alias))
        return False;

    OXTLinuxPath t_target_sys(*t_target), t_alias_sys(*t_alias);
    return t_target_sys && t_alias_sys && symlink(*t_target_sys, *t_alias_sys) == 0;
}

// NOTE: 'ResolveAlias' returns a standard (not native) path.
Boolean OXTLinuxFiles::ResolveAlias(OXTStringRef p_target, OXTStringRef& r_dest)
{
    return OXTS_resolvepath(p_target, r_dest);
}

bool OXTLinuxFiles::GetCurrentFolder(OXTStringRef& r_path)
{
    OXTAutoArray<char> t_buffer;
    if (!t_buffer.New(PATH_MAX + 1))
        return false;
    if (NULL == getcwd((char*)t_buffer.Ptr(), PATH_MAX + 1))
        return false;
    return OXTStringCreateWithSysString(t_buffer.Ptr(), r_path);
}

///* LEGACY */ char *GetCurrentFolder(void);
Boolean OXTLinuxFiles::SetCurrentFolder(OXTStringRef p_path)
{
    OXTAutoStringRef t_new_path;
    if (!OXTS_resolvepath(p_path, &t_new_path))
        return false;

    OXTLinuxPath t_path_sys(*t_new_path);
    return t_path_sys && chdir(*t_path_sys) == 0;
}

// NOTE: 'GetStandardFolder' returns a standard (not native) path.
Boolean OXTLinuxFiles::GetStandardFolder(OXTNameRef p_type, OXTStringRef& r_folder)
{
    OXTAutoStringRef t_home, t_tilde;
    if (!OXTStringCreateWithCString("~", &t_tilde) ||
        !OXTS_resolvepath(*t_tilde, &t_home))
        return false;

    if (OXTNameIsEqualToCaseless(p_type, OXTN_desktop) ||
        OXTNameIsEqualToCaseless(p_type, OXTN_documents))
    {
        // Both folders are named in the user's language (~/Schreibtisch,
        // ~/Dokumente, ...) and can be moved, as recorded in the XDG
        // user-dirs.dirs file, which GLib reads for us. GLib's answer is a
        // path, not a format string: a folder name may contain '%'. GLib
        // has no documents folder when none is configured; then assume
        // the English name.
        bool t_desktop;
        t_desktop = OXTNameIsEqualToCaseless(p_type, OXTN_desktop);

        const gchar *t_dir;
        t_dir = g_get_user_special_dir(t_desktop ? G_USER_DIRECTORY_DESKTOP : G_USER_DIRECTORY_DOCUMENTS);
        if (t_dir != NULL && *t_dir != '\0')
            return OXTStringCreateWithSysString(t_dir, r_folder);

        return OXTStringFormat(r_folder, t_desktop ? "%@/Desktop" : "%@/Documents", *t_home);
    }
    else if (OXTStringIsEqualToCString(OXTNameGetString(p_type), "downloads",
                                      kOXTStringOptionCompareCaseless))
    {
        // OXT-Beyond: the user's downloads folder, as on the web (where
        // a file written there goes to the user), Mac and Windows. Named
        // and placed as the desktop is (XDG user-dirs.dirs); ~/Downloads
        // when none is configured. It was empty.
        const gchar *t_dir;
        t_dir = g_get_user_special_dir(G_USER_DIRECTORY_DOWNLOAD);
        if (t_dir != NULL && *t_dir != '\0')
            return OXTStringCreateWithSysString(t_dir, r_folder);

        return OXTStringFormat(r_folder, "%@/Downloads", *t_home);
    }
    else if (OXTNameIsEqualToCaseless(p_type, OXTN_home))
        return OXTStringCopy(*t_home, r_folder);
    else if (OXTNameIsEqualToCaseless(p_type, OXTN_temporary))
        return OXTStringCreateWithCString("/tmp", r_folder);
    // SN-2014-08-08: [[ Bug 13026 ]] Fix ported from 6.7
    else if (OXTNameIsEqualToCaseless(p_type, OXTN_engine)
             // SN-2015-04-20: [[ Bug 14295 ]] If we are here, we are a standalone
             // so the resources folder is the engine folder.
             || OXTNameIsEqualToCaseless(p_type, OXTN_resources))
    {
        uindex_t t_last_slash;
        
        if (!OXTStringLastIndexOfChar(OXTStartupGetEnginePath(), '/', UINDEX_MAX, kOXTStringOptionCompareExact, t_last_slash))
            t_last_slash = OXTStringGetLength(OXTStartupGetEnginePath());
        
        return OXTStringCopySubstring(OXTStartupGetEnginePath(), OXTRangeMake(0, t_last_slash), r_folder) ? True : False;
    }

    r_folder = OXTValueRetain(kOXTEmptyString);
    return true;
}

real8 OXTLinuxFiles::GetFreeDiskSpace()
{
		/* GetFreeDiskSpace should return the number of bytes free on
		 * the current filesystem that contains the current working
		 * directory. */
		struct statvfs t_fsstat;

		if (-1 == statvfs (".", &t_fsstat))
		{
			return 0;
		}

		/* There are two ways to get a measure of free diskspace: one
		 * which measures how much free space there is, and one that
		 * measures how much free space is available to use.  Here, we
		 * choose the latter.  See also comments on bug 13674. */

		real8 t_space;
		t_space = t_fsstat.f_bavail;
		// t_space = (real8) t_fsstat.f_bfree;
		t_space *= t_fsstat.f_bsize;
		return t_space;
}

Boolean OXTLinuxFiles::GetDevices(OXTStringRef& r_devices)
{
    r_devices = OXTValueRetain(kOXTEmptyString);
    return true;
}

Boolean OXTLinuxFiles::GetDrives(OXTStringRef& r_drives)
{
    r_drives = OXTValueRetain(kOXTEmptyString);
    return true;
}

Boolean OXTLinuxFiles::FileExists(OXTStringRef p_path)
{
    if (OXTStringGetLength(p_path) == 0)
        return false;

    OXTLinuxPath t_path_sys(p_path);
    if (!t_path_sys)
        return false;

    bool t_found;
    struct stat64 buf;
    // MM-2011-08-24: [[ Bug 9691 ]] Updated to use stat64 so no longer fails on files larger than 2GB
    t_found = stat64(*t_path_sys, &buf) == 0;

    if (t_found)
        t_found = ((buf.st_mode & S_IFMT) == S_IFREG);

    return t_found ? True : False;
}

Boolean OXTLinuxFiles::FolderExists(OXTStringRef p_path)
{
    if (OXTStringGetLength(p_path) == 0)
        return false;

    OXTAutoStringRef t_resolved;
    if (!OXTS_resolvepath(p_path, &t_resolved))
        return false;

    OXTLinuxPath t_path_sys(*t_resolved);
    if (!t_path_sys)
        return false;

    bool t_found;
    struct stat64 buf;
    // MM-2011-08-24: [[ Bug 9691 ]] Updated to use stat64 so no longer fails on files larger than 2GB
    t_found = stat64(*t_path_sys, &buf) == 0;

    if (t_found)
        t_found = S_ISDIR(buf.st_mode);

    return t_found;
}

Boolean OXTLinuxFiles::FileNotAccessible(OXTStringRef p_path)
{
    OXTLinuxPath t_path_sys(p_path);
    struct stat64 buf;
    if (!t_path_sys || stat64(*t_path_sys, &buf))
        return False;
    if (S_ISDIR(buf.st_mode))
        return True;
    if (!(buf.st_mode & S_IWUSR))
        return True;
    return False;
}

Boolean OXTLinuxFiles::ChangePermissions(OXTStringRef p_path, uint2 p_mask)
{
    OXTLinuxPath t_path_sys(p_path);
    return t_path_sys && chmod(*t_path_sys, p_mask) == 0;
}

uint2 OXTLinuxFiles::UMask(uint2 p_mask)
{
    return umask(p_mask);
}

IO_handle OXTLinuxFiles::DeployOpen(OXTStringRef p_path, intenum_t p_mode)
{
    if (p_mode != kOXTOpenFileModeCreate)
        return OpenFile(p_path, p_mode, False);

    FILE *fptr;
    IO_handle t_handle;
    t_handle = NULL;

    OXTAutoStringRefAsUTF8String t_path_utf;
    if (!t_path_utf.Lock(p_path))
        return NULL;

    fptr = fopen(*t_path_utf, "wb+");

    if (fptr != nil)
        t_handle = new (nothrow) OXTStdioFileHandle(fptr);

    return t_handle;
}

IO_handle OXTLinuxFiles::OpenFile(OXTStringRef p_path, intenum_t p_mode, Boolean p_map)
{
    IO_handle t_handle;
    t_handle = NULL;

    OXTLinuxPath t_path_sys(p_path);
    if (!t_path_sys)
        return NULL;

    if (p_map && OXTStartupMapsFiles() && p_mode == kOXTOpenFileModeRead)
    {
        int t_fd = open(*t_path_sys, O_RDONLY);
        struct stat64 t_buf;
        if (t_fd != -1 && !fstat64(t_fd, &t_buf))
        {
				// The length of a file could be > 32-bit, so we have to check that
				// the file size fits into a 32-bit integer as that is what mmap expects
				off_t t_len = t_buf.st_size;
            if (t_len != 0 && t_len < UINT32_MAX)
            {
                char *t_buffer = (char *)mmap(NULL, t_len, PROT_READ, MAP_SHARED,
                                            t_fd, 0);
                // MW-2013-05-02: [[ x64 ]] Make sure we use the MAP_FAILED constant
                //   rather than '-1'.
                if (t_buffer != MAP_FAILED)
                {
                    // OXT-Beyond: only a file that can be mapped is
                    //   opened this way, as ever, but it is not read there
                    munmap(t_buffer, t_len);
                    t_handle = new (nothrow) OXTReadOnlyFileHandle(t_fd, t_len);
                    return t_handle;
                }
            }
            close(t_fd);
        }
    }

    FILE *t_fptr;
    const char *t_mode;
    if (p_mode == kOXTOpenFileModeRead)
        t_mode = IO_READ_MODE;
    else if (p_mode == kOXTOpenFileModeWrite)
        t_mode = IO_WRITE_MODE;
    else if (p_mode == kOXTOpenFileModeUpdate)
        t_mode = IO_UPDATE_MODE;
    else if (p_mode == kOXTOpenFileModeAppend)
        t_mode = IO_APPEND_MODE;
		else /* No access requested */
			return NULL;

    t_fptr = fopen(*t_path_sys, t_mode);

    if (t_fptr == NULL && p_mode != kOXTOpenFileModeRead)
        t_fptr = fopen(*t_path_sys, IO_CREATE_MODE);

    if (t_fptr != NULL)
    {
        t_handle = new (nothrow) OXTStdioFileHandle(t_fptr);
    }

    return t_handle;
}

IO_handle OXTLinuxFiles::OpenFd(uint32_t p_fd, intenum_t p_mode)
{
   IO_handle t_handle = NULL;
    FILE *t_fptr = NULL;

    switch (p_mode)
    {
    case kOXTOpenFileModeRead:
        t_fptr = fdopen(p_fd, IO_READ_MODE);
        break;
    case kOXTOpenFileModeWrite:
        t_fptr = fdopen(p_fd, IO_WRITE_MODE);
        break;
    case kOXTOpenFileModeUpdate:
        t_fptr = fdopen(p_fd, IO_UPDATE_MODE);
        break;
    case kOXTOpenFileModeAppend:
        t_fptr = fdopen(p_fd, IO_APPEND_MODE);
        break;
    }

    // SN-2015-02-11: [[ Bug 14587 ]] Do not buffer if the
    //  targetted fd is a TTY
    //  see srvposix.cpp, former OXTStdioFileHandle::OpenFd
    if (t_fptr && isatty(p_fd))
        setbuf(t_fptr, NULL);

    if (t_fptr != NULL)
        t_handle = new (nothrow) OXTStdioFileHandle(t_fptr);

    return t_handle;
}

// OXT-Beyond: a port that is opened does not become the engine's terminal. It did where the engine
// had none (begun by a desktop, by a service, or by setsid), and then the engine was ended, or its
// scripts were stopped, as soon as the port was gone: when an adapter was unplugged, say
static FILE *open_device(const char *p_path, int p_flags, const char *p_mode)
{
    int t_fd;
    t_fd = open(p_path, p_flags | O_NOCTTY, 0666);
    if (t_fd == -1)
        return NULL;

    FILE *t_file;
    t_file = fdopen(t_fd, p_mode);
    if (t_file == NULL)
        close(t_fd);

    return t_file;
}

IO_handle OXTLinuxFiles::OpenDevice(OXTStringRef p_path, intenum_t p_mode)
{
    IO_handle t_handle = NULL;
    FILE *t_fptr = NULL;

    OXTLinuxPath t_path_sys(p_path);
    if (!t_path_sys)
        return NULL;

    if (p_mode == kOXTOpenFileModeRead)
        t_fptr = open_device(*t_path_sys, O_RDONLY, IO_READ_MODE);
    else if (p_mode == kOXTOpenFileModeWrite)
        t_fptr = open_device(*t_path_sys, O_WRONLY | O_CREAT | O_TRUNC, IO_WRITE_MODE);
    else if (p_mode == kOXTOpenFileModeUpdate)
        t_fptr = open_device(*t_path_sys, O_RDWR, IO_UPDATE_MODE);
    else if (p_mode == kOXTOpenFileModeAppend)
        t_fptr = open_device(*t_path_sys, O_WRONLY | O_CREAT | O_APPEND, IO_APPEND_MODE);

    if (t_fptr == NULL && p_mode != kOXTOpenFileModeRead)
        t_fptr = open_device(*t_path_sys, O_RDWR | O_CREAT | O_TRUNC, IO_CREATE_MODE);

    if (t_fptr != NULL)
    {
        setbuf(t_fptr, nullptr);
        // If the port can't be set up as asked, the open fails.
        if (!configureSerialPort(fileno(t_fptr)))
        {
            fclose(t_fptr);
            return NULL;
        }

        t_handle = new (nothrow) OXTStdioFileHandle(t_fptr);
    }

    return t_handle;
}

// NOTE: 'GetTemporaryFileName' returns a standard (not native) path.
bool OXTLinuxFiles::GetTemporaryFileName(OXTStringRef& r_tmp_name)
{
		// mdw 2023.09.08 tmpnam has been deprecated
		int t_fd;
		bool t_success;

 		char filename[] = "/tmp/prefXXXXXX";
		t_fd = mkstemp(filename);
		t_success = t_fd != -1;

		if (t_success)
		{
			close(t_fd);
			t_success = unlink(filename) == 0;
		}

		if (t_success)
			t_success = OXTStringCreateWithSysString(filename, r_tmp_name);

		if (!t_success)
        r_tmp_name = OXTValueRetain(kOXTEmptyString);

		return t_success;
}

bool OXTLinuxFiles::ListFolderEntries(OXTStringRef p_folder, OXTSystemListFolderEntriesCallback p_callback, void *x_context)
{
    // OXT-Beyond: a folder whose name the system's encoding does not have
    // is not there, as for "there is a folder". The engine ended.
    OXTAutoStringRefAsSysString t_path;
    if (!t_path.Lock(p_folder != nil ? p_folder : OXTSTR(".")))
        return false;

    DIR *dirptr;

    if ((dirptr = opendir(*t_path)) == NULL)
    {
        return false;
    }

    struct dirent64 *direntp;

    bool t_success = true;

    while (t_success && (direntp = readdir64(dirptr)) != NULL)
    {
        OXTSystemFolderEntry p_entry;
        OXTAutoStringRef t_unicode_name;

        if (OXTCStringEqual(direntp->d_name, "."))
            continue;

        // OXT-Beyond: a link that points nowhere has its own details. It
        // had those of the entry before it, and was a folder after one.
        // And the folder is asked for them, by the name alone: the path of
        // each was put together in a buffer with room for a name of 255
        // bytes, but one on a disk of Windows can have three times that,
        // and ended the engine. (As stat, this mounts nothing.)
        struct stat buf;
        if (fstatat(dirfd(dirptr), direntp->d_name, &buf, AT_NO_AUTOMOUNT) != 0 &&
            fstatat(dirfd(dirptr), direntp->d_name, &buf, AT_NO_AUTOMOUNT | AT_SYMLINK_NOFOLLOW) != 0)
            memset(&buf, 0, sizeof(buf));

        t_success = OXTStringCreateWithSysStringLossy(direntp -> d_name, &t_unicode_name);
        
        if (t_success)
        {
            p_entry.name = *t_unicode_name;
            p_entry.data_size = buf.st_size;
            p_entry.modification_time = (uint64_t)buf.st_mtime;
            p_entry.access_time = (uint64_t)buf.st_atime;
            p_entry.group_id = buf.st_gid;
            p_entry.user_id = buf.st_uid;
            p_entry.permissions = buf.st_mode & 0777;
            p_entry.is_folder = S_ISDIR(buf.st_mode);

            t_success = p_callback(x_context, &p_entry);
        }
    }

    closedir(dirptr);

    return t_success;
}

bool OXTLinuxFiles::PathToNative(OXTStringRef p_path, OXTStringRef& r_native)
{
    return OXTStringCopy(p_path, r_native);
}

bool OXTLinuxFiles::PathFromNative(OXTStringRef p_native, OXTStringRef& r_path)
{
    return OXTStringCopy(p_native, r_path);
}

bool OXTLinuxFiles::ResolvePath(OXTStringRef p_path, OXTStringRef& r_resolved_path)
{
    if (OXTStringGetLength(p_path) == 0)
    {
        OXTS_getcurdir(r_resolved_path);
        return true;
    }

    OXTAutoStringRef t_tilde_path;
    if (OXTStringGetCharAtIndex(p_path, 0) == '~')
    {
        uindex_t t_user_end;
        if (!OXTStringFirstIndexOfChar(p_path, '/', 0, kOXTStringOptionCompareExact, t_user_end))
            t_user_end = OXTStringGetLength(p_path);

        // Prepend the home folder: for "~" alone $HOME, as a shell does
        // (in a container, or when a launcher or a script sets it, it
        // need not be the user's entry in the password database), and
        // for "~name" that user's.
        const char *t_home = NULL;
        struct passwd *t_password = NULL;
        if (t_user_end == 1)
        {
            t_home = getenv("HOME");
            if (t_home == NULL || *t_home == '\0')
                t_password = getpwuid(getuid());
        }
        else
        {
            // The name ends before the slash ("~name/folder" used to look
            // up the user "name/", so it never resolved).
            OXTAutoStringRef t_username;
            if (!OXTStringCopySubstring(p_path, OXTRangeMakeMinMax(1, t_user_end), &t_username))
                return false;

            // OXT-Beyond: no user has a name with a character that the
            // system's encoding does not have. The engine ended.
            OXTAutoStringRefAsSysString t_username_sys;
            if (t_username_sys.Lock(*t_username))
                t_password = getpwnam(*t_username_sys);
        }

        if (t_password != NULL)
            t_home = t_password->pw_dir;

        // (A folder that is not in the system's encoding can't be said, and the path
        // stays as it is, as for a user that there is not)
        OXTAutoStringRef t_pw_dir;
        if (t_home != NULL && (t_password != NULL || *t_home != '\0') &&
            OXTStringCreateWithSysString(t_home, &t_pw_dir))
        {
            if (!OXTStringCreateMutable(0, &t_tilde_path) ||
                !OXTStringAppend(*t_tilde_path, *t_pw_dir) ||
                !OXTStringAppendSubstring(*t_tilde_path, p_path, OXTRangeMakeMinMax(t_user_end, OXTStringGetLength(p_path))))
                return false;
        }
        else
            t_tilde_path = p_path;
    }
    else if (OXTStringGetNativeCharAtIndex(p_path, 0) != '/')
    {
        // SN-2015-06-05: [[ Bug 15432 ]] Fix resolvepath on Linux: we want an
        //  absolute path.
        OXTAutoStringRef t_curdir;
        OXTS_getcurdir(&t_curdir);

        if (!OXTStringFormat(&t_tilde_path, "%@/%@", *t_curdir, p_path))
        {
            return false;
        }
    }
    else
        t_tilde_path = p_path;

    // SN-2014-12-18: [[ Bug 14001 ]] Update the server file resolution to use realpath
    //  so that we get the absolute path (needed for the path of the engine for instance).
    // SN-2015-06-08: Use realpath on desktop as well.
#ifndef _SERVER
    // IM-2012-07-23
    // Keep (somewhat odd) semantics of the original function for now
    if (!OXTS_lnx_is_link(*t_tilde_path))
        return OXTStringCopy(*t_tilde_path, r_resolved_path);
#endif
    OXTLinuxPath t_tilde_path_sys(*t_tilde_path);

    char *t_resolved_path;
    bool t_success;

    t_resolved_path = t_tilde_path_sys ? realpath(*t_tilde_path_sys, NULL) : NULL;

    // If the does not exist, then realpath will fail: we want to
    // return something though, so we keep the input path (as it
    // is done for desktop).
    // OXT-Beyond: so too where a link leads to a name that is no text in
    // the system's encoding. A server page that includes one ended the engine
    // with a crash.
    t_success = (t_resolved_path != NULL && OXTStringCreateWithSysString(t_resolved_path, r_resolved_path)) ||
        OXTStringCopy(*t_tilde_path, r_resolved_path);

    OXTMemoryDelete(t_resolved_path);

    return t_success;
}

bool OXTLinuxFiles::LongFilePath(OXTStringRef p_path, OXTStringRef& r_long_path)
{
    return OXTStringCopy(p_path, r_long_path);
}

bool OXTLinuxFiles::ShortFilePath(OXTStringRef p_path, OXTStringRef& r_short_path)
{
    return OXTStringCopy(p_path, r_short_path);
}

////////////////////////////////////////////////////////////////////////////////
