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
   Seth Morrow (2026), Mark Wieder (2026) and Emily-Elizabeth Howard (2026);
   its Git history and CHANGELOG.md say what changed. */

#ifndef OSSPEC_H
#define OSSPEC_H

#include "foundation-locale.h"

#include "object.h"

///////////////////////////////////////////////////////////////////////////////

// Types for values stored in the Win32 registry
enum OXTSRegistryValueType
{
	// Note that these are assigned the same values as their REG_* counterparts
	kOXTSRegistryValueTypeNone = 0,					// REG_NONE
	kOXTSRegistryValueTypeBinary = 3,				// REG_BINARY
	kOXTSRegistryValueTypeDword = 4,					// REG_DWORD
	kOXTSRegistryValueTypeDwordLittleEndian = 4,		// REG_DWORD_LITTLE_ENDIAN
	kOXTSRegistryValueTypeDwordBigEndian = 5,		// REG_DWORD_BIG_ENDIAN
	kOXTSRegistryValueTypeExpandSz = 2,				// REG_EXPAND_SZ
	kOXTSRegistryValueTypeLink = 6,					// REG_LINK
	kOXTSRegistryValueTypeMultiSz = 7,				// REG_MULTI_SZ
	kOXTSRegistryValueTypeQword = 11,				// REG_QWORD
	kOXTSRegistryValueTypeQwordLittleEndian = 11,	// REG_QWORD_LITTLE_ENDIAN
	kOXTSRegistryValueTypeSz	= 1						// REG_SZ
};

///////////////////////////////////////////////////////////////////////////////


extern void OXTS_preinit();
extern void OXTS_init();
extern void OXTS_shutdown();
extern void OXTS_seterrno(int value);
#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
// OXTS_seterrno goes to the errno of one thread or fiber directly, as looking for the right
// one each time would make arithmetic slow. So this has to be called whenever scripts
// begin to run on another one.
extern void OXTWindowsUseErrnoOfThisThread(void);
// Whether that was done
extern bool OXTWindowsHasErrno(void);
#endif
extern uint32_t OXTS_getsyserror(void);
extern void OXTS_alarm(real8 secs);
extern void OXTS_launch_document(OXTStringRef docname);
extern void OXTS_launch_url(OXTStringRef url);
extern void OXTS_startprocess(OXTNameRef appname, OXTStringRef docname, intenum_t mode, Boolean elevated);
extern void OXTS_checkprocesses();
extern void OXTS_closeprocess(uint2 index);
extern void OXTS_kill(int4 pid, int4 sig);
extern void OXTS_killall();
extern real8 OXTS_time();
// What OXTS_time gave last, without another look at the clock. What comes for a
// socket counts from it
extern real8 OXTS_lasttime();
extern void OXTS_reset_time();
extern void OXTS_sleep(real8);
extern bool OXTS_getenv(OXTStringRef name, OXTStringRef& r_result);
extern void OXTS_setenv(OXTStringRef name, OXTStringRef value);
extern void OXTS_unsetenv(OXTStringRef name);
extern void OXTS_downloadurl(OXTObjectHandle p_target, OXTStringRef p_url, OXTStringRef p_file);

extern bool OXTS_pathfromnative(OXTStringRef p_native_path, OXTStringRef& r_livecode_path);
extern bool OXTS_pathtonative(OXTStringRef p_livecode_path, OXTStringRef& r_native_path);

extern Boolean OXTS_rename(OXTStringRef oname, OXTStringRef nname);
extern Boolean OXTS_backup(OXTStringRef oname, OXTStringRef nname);
extern Boolean OXTS_unbackup(OXTStringRef oname, OXTStringRef nname);
/* LEGACY */ extern bool OXTS_unlink(const char *path);
extern Boolean OXTS_unlink(OXTStringRef path);
// OXT-Beyond: move to the trash, and reveal in the file manager (sysspec.cpp)
extern bool OXTS_movetotrash(OXTStringRef p_path);
extern bool OXTS_revealfile(OXTStringRef p_path);
extern bool OXTS_tmpnam(OXTStringRef& r_path);
/* LEGACY */ extern const char *OXTS_tmpnam();
extern bool OXTS_resolvepath(OXTStringRef p_path, OXTStringRef& r_resolved_path);
/* LEGACY */ extern char *OXTS_resolvepath(const char *path);
//extern bool OXTS_get_canonical_path(OXTStringRef path, OXTStringRef& r_path);
extern void OXTS_getcurdir(OXTStringRef& r_path);
/* LEGACY */ extern char *OXTS_getcurdir();
extern Boolean OXTS_setcurdir(OXTStringRef p_path);
extern bool OXTS_getentries(OXTStringRef p_folder, bool p_files, bool p_detailed, bool p_utf8, OXTListRef& r_list);

extern bool OXTS_getDNSservers(OXTListRef& r_list);
extern Boolean OXTS_getdevices(OXTStringRef& r_list);
extern Boolean OXTS_getdrives(OXTStringRef& r_list);
extern Boolean OXTS_noperm(OXTStringRef path);
extern Boolean OXTS_exists(OXTStringRef p_path, bool p_is_file);
/* LEGACY */ extern Boolean OXTS_exists(const char *path, Boolean file);

// Runs a command, and gives what it wrote and its exit code. OXTS_runcmd leaves the code in the result.
extern bool OXTS_shell(OXTStringRef p_command, OXTStringRef& r_output, int& r_exit_code);
extern IO_stat OXTS_runcmd(OXTStringRef p_command, OXTStringRef& r_output);
// The bytes that a command wrote, as the text that shell() gives: native chars, with the line
// endings made line feeds on Windows and on a server
extern bool OXTS_shelltext(const void *p_bytes, size_t p_length, OXTStringRef& r_text);
extern Boolean OXTS_chmod(OXTStringRef path, uint2 mask);
extern int4 OXTS_getumask();
extern void OXTS_setumask(uint2 newmask);
extern Boolean OXTS_mkdir(OXTStringRef path);
extern Boolean OXTS_rmdir(OXTStringRef path);

extern uint4 OXTS_getpid();
extern bool OXTS_getaddress(OXTStringRef& r_string);
extern bool OXTS_getmachine(OXTStringRef& r_string);
extern bool OXTS_getprocessor(OXTStringRef& r_string);
extern real8 OXTS_getfreediskspace(void);
extern bool OXTS_getsystemversion(OXTStringRef& r_string);

// How the reading or writing of a whole file went
enum OXTSWholeFileOutcome
{
	kOXTSWholeFileDone,
	// It has more bytes than a value has room for, and what came is its start
	kOXTSWholeFilePartRead,
	// Nothing can have that path
	kOXTSWholeFileNoPath,
	// There is no such file or no right to it, or the scripts have none to the disk
	kOXTSWholeFileNotOpened,
	kOXTSWholeFileNotRead,
	kOXTSWholeFileNotWritten,
};

// Read and write a whole file, as the URLs of files do, and give how it went. The functions after
// them do the same and leave it in the result (OXTS_savetextfile with the script's textLineEndings).
extern OXTSWholeFileOutcome OXTS_readtextfile(OXTStringRef p_filename, OXTStringRef& r_text);
extern OXTSWholeFileOutcome OXTS_readbinaryfile(OXTStringRef p_filename, OXTDataRef& r_data);
extern OXTSWholeFileOutcome OXTS_writetextfile(OXTStringRef p_filename, OXTStringRef p_string, OXTStringLineEndingStyle p_line_endings);
extern OXTSWholeFileOutcome OXTS_writebinaryfile(OXTStringRef p_filename, OXTDataRef p_data);

extern bool OXTS_loadtextfile(OXTStringRef p_filename, OXTStringRef& r_text);
extern bool OXTS_loadbinaryfile(OXTStringRef p_filename, OXTDataRef& r_data);

extern void OXTS_loadresfile(OXTStringRef p_filename, OXTStringRef& r_data);
extern bool OXTS_savebinaryfile(OXTStringRef f, OXTDataRef data);
extern bool OXTS_savetextfile(OXTStringRef f, OXTStringRef data);
extern void OXTS_saveresfile(OXTStringRef p_path, OXTDataRef data);

extern bool OXTS_query_registry(OXTStringRef p_key, OXTValueRef& r_value, OXTStringRef& r_type, OXTStringRef& r_error);
extern bool OXTS_delete_registry(OXTStringRef p_key, OXTStringRef& r_error);
extern bool OXTS_list_registry(OXTStringRef p_path, OXTListRef& r_list, OXTStringRef& r_error);
extern bool OXTS_set_registry(OXTStringRef p_key, OXTValueRef p_value, OXTSRegistryValueType p_type, OXTStringRef& r_error);
extern OXTSRegistryValueType OXTS_registry_type_from_string(OXTStringRef);

extern Boolean OXTS_poll(real8 delay, int fd);
// Mac AppleEvent calls
extern void OXTS_send(OXTStringRef mess, OXTStringRef program,
	                     OXTStringRef eventtype, Boolean reply);
extern void OXTS_reply(OXTStringRef mess, OXTStringRef keyword, Boolean err);
extern void OXTS_request_ae(OXTStringRef message, uint2 ae, OXTStringRef&r_value);
extern bool OXTS_request_program(OXTStringRef message, OXTStringRef program, OXTStringRef& r_result);
extern void OXTS_copyresourcefork(OXTStringRef source, OXTStringRef dest);
extern bool OXTS_copyresource(OXTStringRef p_source, OXTStringRef p_dest, OXTStringRef p_type,
							 OXTStringRef p_name, OXTStringRef p_newid, OXTStringRef& r_error);
extern bool OXTS_deleteresource(OXTStringRef p_source, OXTStringRef p_type, OXTStringRef p_name, OXTStringRef& r_error);
extern bool OXTS_getresource(OXTStringRef p_source, OXTStringRef p_type, OXTStringRef p_name, OXTStringRef& r_value, OXTStringRef& r_error);
extern bool OXTS_getresources(OXTStringRef p_source, OXTStringRef p_type, OXTListRef& r_list, OXTStringRef& r_error);
extern bool OXTS_setresource(OXTStringRef p_source, OXTStringRef p_type, OXTStringRef p_id, OXTStringRef p_name,
							OXTStringRef p_flags, OXTStringRef p_value, OXTStringRef& r_error);
extern Boolean OXTS_getspecialfolder(OXTNameRef p_type, OXTStringRef& r_path);
// SN-2015-01-16: [[ Bug 14295 ]] Added mode-specific way to get the resources folder
extern void OXTS_getresourcesfolder(bool p_standalone, OXTStringRef &r_resourcesfolder);
extern bool OXTS_shortfilepath(OXTStringRef p_path, OXTStringRef& r_short_path);
extern bool OXTS_longfilepath(OXTStringRef p_path, OXTStringRef& r_long_path);
extern Boolean OXTS_createalias(OXTStringRef srcpath, OXTStringRef dstpath);
extern Boolean OXTS_resolvealias(OXTStringRef p_path, OXTStringRef& r_resolved);
extern void OXTS_doalternatelanguage(OXTStringRef script, OXTStringRef language);
extern bool OXTS_alternatelanguages(OXTListRef& r_list);

extern void OXTS_getlocaldatetime(OXTDateTime& x_datetime);
extern bool OXTS_datetimetouniversal(OXTDateTime& x_datetime);
extern bool OXTS_datetimetolocal(OXTDateTime& x_datetime);
extern bool OXTS_datetimetoseconds(const OXTDateTime& p_datetime, double& r_seconds);
extern bool OXTS_secondstodatetime(double p_seconds, OXTDateTime& r_datetime);
// OXT-Beyond: microseconds since midnight GMT, January 1, 1970, read from
// the system clock with the finest resolution it has, for "the
// microseconds" (OXTS_time() has only milliseconds on Windows). Each
// platform's date file has it: w32date.cpp, syscfdate.cpp, sysunxdate.cpp
extern real8 OXTS_microseconds(void);
#if defined(_LINUX_DESKTOP) || defined(_LINUX_SERVER)
// OXT-Beyond: the system clock in seconds, and the local time now, read in
// 64 bits where the C library's time_t has 32 (sysunxdate.cpp), so they go
// on past 19 January 2038 on 32-bit Linux
extern real8 OXTS_unixnow(void);
extern bool OXTS_unixlocaltime(struct tm& r_tm);
// OXT-Beyond: a signal that tells the engine to end (TERM, say) waits until the
// engine answers it: in a loop that waits for events, where it is true when a
// script has answered, or after a statement of a script (dsklnx.cpp)
extern bool OXTS_answerendsignal(void);
extern void OXTS_answerendsignalafterstatement(void);
#endif
extern const OXTDateTimeLocale *OXTS_getdatetimelocale(void);     // REMOVE ME
extern OXTLocaleRef OXTS_getsystemlocale();

extern bool OXTS_dnsresolve(OXTStringRef p_hostname, OXTStringRef& r_dns);
extern bool OXTS_hostaddress(OXTStringRef& r_host_address);

extern bool OXTS_processtypeisforeground(void);
extern bool OXTS_changeprocesstype(bool to_foreground);

extern bool OXTS_isinteractiveconsole(int);

extern bool OXTS_mcisendstring(OXTStringRef p_command, OXTStringRef& r_result, bool& r_error);

bool OXTS_getnetworkinterfaces(OXTStringRef& r_interfaces);

///////////////////////////////////////////////////////////////////////////////

void OXTS_deleteurl(OXTObject *p_target, OXTStringRef p_url);
void OXTS_loadurl(OXTObject *p_target, OXTStringRef p_url, OXTNameRef p_message);
void OXTS_unloadurl(OXTObject *p_target, OXTStringRef p_url);
void OXTS_posttourl(OXTObject *p_target, OXTDataRef p_data, OXTStringRef p_url);
void OXTS_putintourl(OXTObject *p_target, OXTDataRef p_data, OXTStringRef p_url);
void OXTS_geturl(OXTObject *p_target, OXTStringRef p_url);

extern uint2 OXTS_getplayloudness();
extern void OXTS_setplayloudness(uint2 p_loudness);

///////////////////////////////////////////////////////////////////////////////

extern bool OXTS_init_sockets();
extern OXTSocket *OXTS_open_socket(OXTNameRef name, OXTNameRef from, Boolean datagram, OXTObject *o, OXTNameRef m, Boolean secure, Boolean sslverify, OXTStringRef sslcertfile, OXTNameRef p_end_hostname);
extern void OXTS_close_socket(OXTSocket *s);
extern OXTDataRef OXTS_read_socket(OXTSocket *s, OXTExecContext &ctxt, uint4 length, const char *until, OXTNameRef m);
extern void OXTS_write_socket(const OXTStringRef d, OXTSocket *s, OXTObject *optr, OXTNameRef m);
extern OXTSocket *OXTS_accept(uint2 p, OXTObject *o, OXTNameRef m, Boolean datagram,Boolean secure,Boolean sslverify, OXTStringRef sslcertfile);
extern bool OXTS_ha(OXTSocket *s, OXTStringRef& r_string);
extern bool OXTS_hn(OXTStringRef& r_string);
extern bool OXTS_aton(OXTStringRef p_address, OXTStringRef& r_name);
extern bool OXTS_ntoa(OXTStringRef p_hostname, OXTObject *p_target, OXTNameRef p_message, OXTListRef& r_addr);
extern bool OXTS_pa(OXTSocket *s, OXTStringRef& r_string);
extern void OXTS_secure_socket(OXTSocket *s, Boolean sslverify, OXTNameRef end_hostname);

///////////////////////////////////////////////////////////////////////////////

enum OXTSPutKind
{
	kOXTSPutNone,
	kOXTSPutIntoMessage,
	kOXTSPutAfterMessage,
	kOXTSPutBeforeMessage,
	
	kOXTSPutOutput,
	//kOXTSPutUnicodeOutput,
	kOXTSPutBinaryOutput,
	kOXTSPutHeader,
	kOXTSPutNewHeader,
	kOXTSPutContent,
	//kOXTSPutUnicodeContent,
	kOXTSPutMarkup,
	//kOXTSPutUnicodeMarkup
};

bool OXTS_put(OXTExecContext &ctxt, OXTSPutKind kind, OXTStringRef data);
bool OXTS_put_binary(OXTExecContext &ctxt, OXTSPutKind kind, OXTDataRef data);

///////////////////////////////////////////////////////////////////////////////

enum OXTSErrorMode
{
	kOXTSErrorModeNone,
	kOXTSErrorModeQuiet,
	kOXTSErrorModeInline,
	kOXTSErrorModeStderr,
	kOXTSErrorModeDebugger,
};

void OXTS_set_errormode(OXTSErrorMode mode);
OXTSErrorMode OXTS_get_errormode(void);

enum OXTSOutputTextEncoding
{
	kOXTSOutputTextEncodingWindows1252,
	kOXTSOutputTextEncodingMacRoman,
	kOXTSOutputTextEncodingISO8859_1,
	kOXTSOutputTextEncodingUTF8,
};

#if defined(__MACROMAN__)
static const OXTSOutputTextEncoding kOXTSOutputTextEncodingNative = kOXTSOutputTextEncodingMacRoman;
#elif defined(__WINDOWS_1252__)
static const OXTSOutputTextEncoding kOXTSOutputTextEncodingNative = kOXTSOutputTextEncodingWindows1252;
#elif defined(__ISO_8859_1__)
static const OXTSOutputTextEncoding kOXTSOutputTextEncodingNative = kOXTSOutputTextEncodingISO8859_1;
#else
#   error Unknown native text encoding
#endif

void OXTS_set_outputtextencoding(OXTSOutputTextEncoding encoding);
OXTSOutputTextEncoding OXTS_get_outputtextencoding(void);

enum OXTSOutputLineEndings
{
	kOXTSOutputLineEndingsLF,
	kOXTSOutputLineEndingsCR,
	kOXTSOutputLineEndingsCRLF,
	
#if defined(__LF__)
	kOXTSOutputLineEndingsNative = kOXTSOutputLineEndingsLF,
#elif defined(__CR__)
	kOXTSOutputLineEndingsNative = kOXTSOutputLineEndingsCR,
#elif defined(__CRLF__)
	kOXTSOutputLineEndingsNative = kOXTSOutputLineEndingsCRLF,
#else
#error Unknown native line ending encoding
#endif	

};

void OXTS_set_outputlineendings(OXTSOutputLineEndings line_endings);
OXTSOutputLineEndings OXTS_get_outputlineendings(void);

bool OXTS_set_session_save_path(OXTStringRef p_path);
bool OXTS_get_session_save_path(OXTStringRef& r_path);
bool OXTS_set_session_lifetime(uint32_t p_lifetime);
uint32_t OXTS_get_session_lifetime(void);
bool OXTS_set_session_name(OXTStringRef p_name);
bool OXTS_get_session_name(OXTStringRef &r_name);
bool OXTS_set_session_id(OXTStringRef p_id);
bool OXTS_get_session_id(OXTStringRef &r_name);

///////////////////////////////////////////////////////////////////////////////

#endif
