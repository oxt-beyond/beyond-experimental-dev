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
#include "currentstacks.h"
#include "startup.h"
#include "engine-settings.h"
#include "system.h"
#include "osspec.h"
#include "oxterror.h"
#include "util.h"
#include "oxtio.h"
#include "stack.h"
#include "handler.h"
#include "card.h"
#include "group.h"
#include "button.h"
#include "param.h"
#include "securemode.h"
#include "usersignals.h"
#include "text.h"
#include "socket.h"
#include "notify.h"

#include "dskmacfiles.h"
#include "dskmacprograms.h"
#include "dskmacprocess.h"
#include "dskunxprocesstable.h"
#include "processtable.h"
#include "command-host.h"
#include "dskunxwait.h"

#include <sys/stat.h>
#include <sys/utsname.h>
#include <sys/time.h>
#include <sys/ioctl.h>
#include <sys/sysctl.h>

// SN-2014-12-09: [[ Bug 14001 ]] Update the module loading for Mac server
#include <dlfcn.h>

#include "foundation.h"

#include <Security/Authorization.h>
#include <Security/AuthorizationTags.h>

#include <mach-o/dyld.h>
#include <dispatch/dispatch.h>
#include <signal.h>


#define ENTRIES_CHUNK 1024

#define SERIAL_PORT_BUFFER_SIZE  16384 //set new buffer size for serial input port
#include <termios.h>
#define B16600 16600

#include <pwd.h>
#include <inttypes.h>

#define USE_FSCATALOGINFO

// OXT-Beyond: the build does not tell of calls that Apple wants nobody to make any
// more, but for this file it does. Where such a call stays, because no newer one
// gives the same, the reason is beside it.
#pragma clang diagnostic warning "-Wdeprecated-declarations"

///////////////////////////////////////////////////////////////////////////////

// Set when the system starts
static uint32_t s_os_version;

uint32_t OXTOSVersionGetCurrent(void)
{
    return s_os_version;
}

// The macOS version as a string such as "14.6.1". Gestalt is deprecated
// (OpenXTalk Lite replaced it with sw_vers); kern.osproductversion (macOS 10.13.4
// and later) avoids starting a process, and sw_vers remains the fallback.
static bool OXTMacGetProductVersion(char *r_buffer, size_t p_size)
{
    size_t t_size = p_size;
    if (sysctlbyname("kern.osproductversion", r_buffer, &t_size, NULL, 0) == 0 &&
        t_size > 1)
    {
        r_buffer[p_size - 1] = '\0';
        return true;
    }

    bool t_success = false;
    FILE *t_pipe = popen("sw_vers -productVersion", "r");
    if (t_pipe != NULL)
    {
        if (fgets(r_buffer, (int)p_size, t_pipe) != NULL)
        {
            r_buffer[strcspn(r_buffer, "\n")] = 0;
            t_success = r_buffer[0] != '\0';
        }
        pclose(t_pipe);
    }
    return t_success;
}

// What OXTOSVersionGetCurrent gives from now on
void OXTMacReadOSVersion(void)
{
    // Fix for systemversion bug: Gestalt is deprecated
    char t_version_str[256];
    if (OXTMacGetProductVersion(t_version_str, sizeof(t_version_str)))
    {
        // Parse a version string like "11.7.10"
        int t_major = 0, t_minor = 0, t_bugfix = 0;
        sscanf(t_version_str, "%d.%d.%d", &t_major, &t_minor, &t_bugfix);
        s_os_version = OXTOSVersionMake(t_major, t_minor, t_bugfix);
    }
}

///////////////////////////////////////////////////////////////////////////////

#define keyReplyErr 'errn'
#define keyOXTScript 'mcsc'  //reply from apple event

#define AETIMEOUT                60.0

static bool GetProcessIsTranslated()
{
	static int s_state = -1;
	if (s_state == -1)
	{
		int ret = 0;
		size_t size = sizeof(ret);
		if (sysctlbyname("sysctl.proc_translated", &ret, &size, NULL, 0) == -1)
		{
			if (errno == ENOENT)
			{
				s_state = 0;
			}
		}
		else
		{
			s_state = ret;
		}
	}

	return s_state == 1;
}


inline FourCharCode FourCharCodeFromString(const char *p_string)
{
	return OXTSwapInt32HostToNetwork(*(FourCharCode *)p_string);
}

bool FourCharCodeFromString(OXTStringRef p_string, uindex_t p_start, FourCharCode& r_four_char_code)
{
    OXTAutoStringRefAsCString t_temp;
    uint32_t t_four_char_code;
    if (!t_temp.Lock(p_string))
        return false;
    
    // OXT-Beyond: a character that the text is too short for is 0. (It was whatever
    // the memory after the text held.)
    size_t t_length;
    t_length = strlen(*t_temp);
    t_four_char_code = 0;
    if (p_start < t_length)
        memcpy(&t_four_char_code, *t_temp + p_start, OXTMin(t_length - p_start, sizeof(t_four_char_code)));
    r_four_char_code = OXTSwapInt32HostToNetwork(t_four_char_code);
    
    return true;
}

inline char *FourCharCodeToString(FourCharCode p_code)
{
	char *t_result;
	t_result = new (nothrow) char[5];
	*(FourCharCode *)t_result = OXTSwapInt32NetworkToHost(p_code);
	t_result[4] = '\0';
	return t_result;
}

bool FourCharCodeToStringRef(FourCharCode p_code, OXTStringRef& r_string)
{
    return OXTStringCreateWithCStringAndRelease(FourCharCodeToString(p_code), r_string);
}

struct triplets
{
	AEEventClass		theEventClass;
	AEEventID		theEventID;
	AEEventHandlerProcPtr	theHandler;
	AEEventHandlerUPP	theUPP;
};

typedef struct triplets triplets;

typedef struct
{
    OXTStringRef compname;
	OSType compsubtype;
}
OSAcomponent;

static OSAcomponent *osacomponents = NULL;
static uindex_t osancomponents = 0;

static AEKeyword replykeyword;   // Use in DoSpecial & other routines
static OXTStringRef AEReplyMessage;
static OXTStringRef AEAnswerData;
static OXTStringRef AEAnswerErr;
static const AppleEvent *aePtr; //current apple event for mcs_request_ae()

// The current Apple event is one for as long as it is handled: after that the system takes it
// away. (Another one can come while a handler waits)
class OXTCurrentAppleEvent
{
	const AppleEvent *m_before;

public:
	explicit OXTCurrentAppleEvent(const AppleEvent *p_event)
		: m_before(aePtr)
	{
		aePtr = p_event;
	}

	~OXTCurrentAppleEvent()
	{
		aePtr = m_before;
	}

	OXTCurrentAppleEvent(const OXTCurrentAppleEvent&) = delete;
	OXTCurrentAppleEvent& operator = (const OXTCurrentAppleEvent&) = delete;
};

/***************************************************************************
 * utility functions used by this module only		                   *
 ***************************************************************************/

static OSStatus getDescFromAddress(OXTStringRef address, AEDesc *retDesc);
static OSStatus getDesc(short locKind, OXTStringRef zone, OXTStringRef machine, OXTStringRef app, AEDesc *retDesc);
static OSStatus getAEAttributes(const AppleEvent *ae, AEKeyword key, OXTStringRef &r_result);
static OSStatus getAEParams(const AppleEvent *ae, AEKeyword key, OXTStringRef &r_result);
static OSStatus getAddressFromDesc(AEAddressDesc targetDesc, char *address);

static void getosacomponents();
static OSStatus osacompile(OXTStringRef s, ComponentInstance compinstance, OSAID &id);
static OSStatus osaexecute(OXTStringRef& r_string,ComponentInstance compinstance, OSAID id);

// SN-2014-10-07: [[ Bug 13587 ]] Update to return an OXTList
static bool fetch_ae_as_fsref_list(OXTListRef &r_list);

bool OXTS_mac_lock_path(OXTStringRef p_path, OXTAutoStringRefAsUTF8String& r_path);

// OXT-Beyond: the path of a file that an event names
static OSErr OXTS_mac_get_event_file(const AEDesc& p_file, OXTStringRef& r_path)
{
	char t_path[PATH_MAX];
	OSErr t_error;
	t_error = OXTMacGetEventFile(&p_file, t_path);
	if (t_error == noErr &&
		!OXTStringCreateWithBytes((const byte_t *)t_path, strlen(t_path), kOXTStringEncodingUTF8, false, r_path))
		t_error = memFullErr;
	return t_error;
}

static OSErr OXTS_mac_get_event_file(const AEDescList& p_files, long p_index, OXTStringRef& r_path)
{
	AEKeyword t_keyword;
	AEDesc t_file;
	OSErr t_error;
	t_error = AEGetNthDesc(&p_files, p_index, typeWildCard, &t_keyword, &t_file);
	if (t_error != noErr)
		return t_error;
	
	t_error = OXTS_mac_get_event_file(t_file, r_path);
	AEDisposeDesc(&t_file);
	return t_error;
}

/***************************************************************************/

///////////////////////////////////////////////////////////////////////////////

// SN-2014-08-07: [[ MERG-6.7 ]] Porting updates from osxspec.cpp
OSErr OXTAppleEventHandlerDoSpecial(const AppleEvent *ae, AppleEvent *reply, long refCon)
{
	// MW-2013-08-07: [[ Bug 10865 ]] If AppleScript is disabled (secureMode) then
	//   don't handle the event.
	if (!OXTSecureModeCanAccessAppleScript())
		return errAEEventNotHandled;
    
	OSErr err = errAEEventNotHandled;  //class, id, sender
	DescType rType;
	Size rSize;
	AEEventClass aeclass;
	AEGetAttributePtr(ae, keyEventClassAttr, typeType, &rType, &aeclass, sizeof(AEEventClass), &rSize);
    
	AEEventID aeid;
	AEGetAttributePtr(ae, keyEventIDAttr, typeType, &rType, &aeid, sizeof(AEEventID), &rSize);
    
	if (aeclass == kTextServiceClass)
	{
		err = errAEEventNotHandled;
		return err;
	}
	//trap for the AEAnswer event, let DoAEAnswer() to handle this event
	if (aeclass == kCoreEventClass)
	{
		if (aeid == kAEAnswer)
			return errAEEventNotHandled;
	}
	AEAddressDesc senderDesc;
	//
	char *p3val = new (nothrow) char[128];
	//char *p3val = new (nothrow) char[kNBPEntityBufferSize + 1]; //sender's address 105 + 1
	if (AEGetAttributeDesc(ae, keyOriginalAddressAttr,
	                       typeWildCard, &senderDesc) == noErr)
	{
		getAddressFromDesc(senderDesc, p3val);
		AEDisposeDesc(&senderDesc);
	}
	else
		p3val[0] = '\0';
    
	OXTCurrentAppleEvent t_current(ae); //saving the current AE pointer for use in mcs_request_ae()
	OXTParameter p1, p2, p3;
	OXTAutoStringRef s1;
	OXTAutoStringRef s2;
    OXTAutoStringRef s3;
    
    /* UNCHECKED */ FourCharCodeToStringRef(aeclass, &s1);
    /* UNCHECKED */ OXTStringCreateWithCString(p3val, &s3);
	
	p1.setvalueref_argument(*s1);
	p1.setnext(&p2);
	
    /* UNCHECKED */ FourCharCodeToStringRef(aeid, &s2);
	
	p2.setvalueref_argument(*s2);
	p2.setnext(&p3);
	p3.setvalueref_argument(*s3);
	/*for "appleEvent class, id, sender" message to inform script that
     there is an AE arrived */
	Exec_stat stat = OXTDefaultStackGet()->getcard()->message(OXTM_apple_event, &p1);
	if (stat != ES_PASS && stat != ES_NOT_HANDLED)
	{ //if AE is handled by MC
		if (stat == ES_ERROR)
		{ //error in handling AE in MC
			err = errAECorruptData;
			if (reply->dataHandle != NULL)
			{
				int16_t e = err;
				AEPutParamPtr(reply, keyReplyErr, typeSInt16, (Ptr)&e, sizeof(short));
			}
		}
		else
		{ //ES_NORMAL
			if (AEReplyMessage == NULL) //no reply, will return no error code
				err = noErr;
			else
			{
				if (reply->descriptorType != typeNull && reply->dataHandle != NULL)
				{
					OXTAutoStringRefAsUTF8String t_reply;
                    /* UNCHECKED */ t_reply.Lock(AEReplyMessage);
                    err = AEPutParamPtr(reply, replykeyword, typeUTF8Text, *t_reply, t_reply.Size());
					if (err != noErr)
					{
						int16_t e = err;
						AEPutParamPtr(reply, keyReplyErr, typeSInt16, (Ptr)&e, sizeof(short));
					}
				}
			}
            
            OXTValueRelease(AEReplyMessage);
            AEReplyMessage = NULL;
		}
	}
	else
		if (aeclass == kAEMiscStandards
            && (aeid == kAEDoScript || aeid == 'eval'))
		{
			if ((err = AEGetParamPtr(aePtr, keyDirectObject, typeUTF8Text, &rType, NULL, 0, &rSize)) == noErr)
			{
				byte_t *sptr = new (nothrow) byte_t[rSize + 1];
				AEGetParamPtr(aePtr, keyDirectObject, typeUTF8Text, &rType, sptr, rSize, &rSize);
                OXTExecContext ctxt(OXTDefaultStackGet() -> getcard(), nil, nil);
                OXTAutoStringRef t_sptr;
                /* UNCHECKED */ OXTStringCreateWithBytesAndRelease(sptr, rSize, kOXTStringEncodingUTF8, false, &t_sptr);
				if (aeid == kAEDoScript)
				{
                    OXTDefaultStackGet()->getcard()->domess(*t_sptr);
                    OXTAutoValueRef t_value;
                    OXTAutoStringRef t_string;
                    OXTAutoStringRefAsUTF8String t_utf8_string;
                    /* UNCHECKED */ OXTScriptResultCopy(&t_value);
                    /* UNCHECKED */ ctxt . ConvertToString(*t_value, &t_string);
                    /* UNCHECKED */ t_utf8_string.Lock(*t_string);
                    AEPutParamPtr(reply, '----', typeUTF8Text, *t_utf8_string, t_utf8_string.Size());
				}
				else
                {
					OXTAutoValueRef t_val;
					OXTAutoStringRef t_string;
                    OXTAutoStringRefAsUTF8String t_utf8;

					OXTDefaultStackGet()->getcard()->eval(ctxt, *t_sptr, &t_val);
					/* UNCHECKED */ ctxt.ConvertToString(*t_val, &t_string);
                    /* UNCHECKED */ t_utf8.Lock(*t_string);

                    AEPutParamPtr(reply, '----', typeUTF8Text, *t_utf8, t_utf8.Size());
				}
			}
		}
		else
			err = errAEEventNotHandled;
	// do nothing if the AE is not handled,
	// let the standard AE dispacher to dispatch this AE
	delete[] p3val;
	return err;
}

// (What a document is to the engine, the caller knows: p_open opens it)
OSErr OXTAppleEventHandlerDoOpenDoc(const AppleEvent *theAppleEvent, AppleEvent *reply, void (*p_open)(OXTStringRef p_path))
{ //Apple Event for opening documnets, in our use is to open stacks when user
	//double clicked on a MC stack icon

    // MW-2013-08-07: [[ Bug 10865 ]] If AppleScript is disabled (secureMode) then
	//   don't handle the event.
	if (!OXTSecureModeCanAccessAppleScript())
		return errAEEventNotHandled;
    
	// (Scripts of a stack that opens ask about the event too)
	OXTCurrentAppleEvent t_current(theAppleEvent);

	AEDescList docList; //get a list of alias records for the documents
	errno = AEGetParamDesc(theAppleEvent, keyDirectObject, typeAEList, &docList);
	if (errno != noErr)
		return errno;
	long count;
	//get the number of docs descriptors in the list
	AECountItems(&docList, &count);
	if (count < 1)     //if there is no doc to be opened
		return errno;
	long item;
	// starts from count==1
	for (item = 1; item <= count; item++)
	{
		OXTAutoStringRef t_full_path_name;
		OSErr t_error;
		t_error = OXTS_mac_get_event_file(docList, item, &t_full_path_name);
		if (t_error != noErr)
		{
			AEDisposeDesc(&docList);
			errno = t_error;
			return t_error;
		}
        
		p_open(*t_full_path_name);
	}
	AEDisposeDesc(&docList);
	return noErr;
}

OSErr OXTAppleEventHandlerDoAEAnswer(const AppleEvent *ae, AppleEvent *reply, long refCon)
{
	// MW-2013-08-07: [[ Bug 10865 ]] If AppleScript is disabled (secureMode) then
	//   don't handle the event.
	if (!OXTSecureModeCanAccessAppleScript())
		return errAEEventNotHandled;
    
    //process the repy(answer) returned from a server app. When OXTS_send() with
	// a reply, the reply is handled in this routine.
	// This is different from OXTS_reply()
	//check if there is an error code
	DescType rType; //returned type
	Size rSize;
    
	/*If the handler returns a result code other than noErr, and if the
     client is waiting for a reply, it is returned in the keyErrorNumber
     parameter of the reply Apple event. */
	if (AEGetParamPtr(ae, keyErrorString, typeUTF8Text, &rType, NULL, 0, &rSize) == noErr)
	{
		byte_t* t_utf8 = new (nothrow) byte_t[rSize + 1];
		AEGetParamPtr(ae, keyErrorString, typeUTF8Text, &rType, t_utf8, rSize, &rSize);
		/* UNCHECKED */ OXTStringCreateWithBytesAndRelease(t_utf8, rSize, kOXTStringEncodingUTF8, false, AEAnswerErr);
	}
	else
	{
		int16_t e;
		if (AEGetParamPtr(ae, keyErrorNumber, typeSInt16, &rType, (Ptr)&e, sizeof(short), &rSize) == noErr
            && e != noErr)
		{
			/* UNCHECKED */ OXTStringFormat(AEAnswerErr, "Got error %d when sending Apple event", e);
		}
		else
		{
			if (AEAnswerData != NULL)
            {
                OXTValueRelease(AEAnswerData);
                AEAnswerData = NULL;
            }
			if ((errno = AEGetParamPtr(ae, keyDirectObject, typeUTF8Text, &rType, NULL, 0, &rSize)) != noErr)
			{
				if (errno == errAEDescNotFound)
				{
					AEAnswerData = OXTValueRetain(kOXTEmptyString);
					return noErr;
				}
                /* UNCHECKED */ OXTStringFormat(AEAnswerErr, "Got error %d when receiving Apple event", errno);
                return errno;
			}
			byte_t *t_utf8 = new (nothrow) byte_t[rSize + 1];
			AEGetParamPtr(ae, keyDirectObject, typeUTF8Text, &rType, t_utf8, rSize, &rSize);
			/* UNCHECKED */ OXTStringCreateWithBytesAndRelease(t_utf8, rSize, kOXTStringEncodingUTF8, false, AEAnswerData);
		}
	}
	return noErr;
}

/// END HERE

///////////////////////////////////////////////////////////////////////////////

static void OXTS_launch_set_result_from_lsstatus(void)
{
	int t_error;
	t_error = 0;
    
	switch(errno)
	{
		case kLSUnknownErr:
		case kLSNotAnApplicationErr:
		case kLSLaunchInProgressErr:
		case kLSServerCommunicationErr:
#if MAC_OS_X_VERSION_MIN_REQUIRED >= 1040
		case kLSAppInTrashErr:
		case kLSIncompatibleSystemVersionErr:
		case kLSNoLaunchPermissionErr:
		case kLSNoExecutableErr:
		case kLSNoClassicEnvironmentErr:
		case kLSMultipleSessionsNotSupportedErr:
#endif
			t_error = 2;
            break;
            
		case kLSDataUnavailableErr:
		case kLSApplicationNotFoundErr:
		case kLSDataErr:
			t_error = 3;
            break;
	}
	
	switch(t_error)
	{
        case 0:
            OXTScriptResultClear();
            break;
            
        case 1:
            OXTScriptResultSet("can't open file");
            break;
            
        case 2:
            OXTScriptResultSet("request failed");
            break;
            
        case 3:
            OXTScriptResultSet("no association");
            break;
	}
    
}

///////////////////////////////////////////////////////////////////////////////

// Special Folders

// OXT-Beyond: the Folder Manager stays for the folders that are not known in
// dskmacfiles.cpp. A script may name any by its four characters, and no newer call
// takes those, or makes a folder of the system's that is missing.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

enum: OSType
{
    kOXTMacFolderOnAppropriateDisk = OSType(kOnAppropriateDisk),
    kOXTMacFolderOnSystemDisk = OSType(kOnSystemDisk),
    kOXTMacFolderInUserDomain = OSType(kUserDomain),
};

static bool OXTS_mac_ask_folder_manager(OSType p_domain, uint32_t p_folder, bool p_create, OXTStringRef& r_path)
{
    FSRef t_folder;
    if (FSFindFolder(p_domain, p_folder, p_create ? kCreateFolder : kDontCreateFolder, &t_folder) != noErr)
        return false;
    
    char t_path[PATH_MAX];
    t_path[0] = '\0';
    FSRefMakePath(&t_folder, (UInt8 *)t_path, sizeof(t_path));
    return OXTStringCreateWithBytes((const byte_t *)t_path, strlen(t_path), kOXTStringEncodingUTF8, false, r_path);
}

#pragma clang diagnostic pop

// MW-2012-10-10: [[ Bug 10453 ]] Added 'mactag' field which is the tag to use in FSFindFolder.
//   This allows macfolder to be 0, which means don't alias the tag to the specified disk.
typedef struct
{
	OXTNameRef *token;
	unsigned long macfolder;
	OSType domain;
	unsigned long mactag;
}
sysfolders;

// MW-2008-01-18: [[ Bug 5799 ]] It seems that we are requesting things in the
//   wrong domain - particularly for 'temp'. See:
// http://lists.apple.com/archives/carbon-development/2003/Oct/msg00318.html

static sysfolders sysfolderlist[] = {
    {&OXTN_desktop, 'desk', kOXTMacFolderOnAppropriateDisk, 'desk'},
    {&OXTN_fonts,'font', kOXTMacFolderOnAppropriateDisk, 'font'},
    {&OXTN_preferences,'pref', kOXTMacFolderInUserDomain, 'pref'},
    {&OXTN_temporary,'temp', kOXTMacFolderInUserDomain, 'temp'},
    {&OXTN_system, 'macs', kOXTMacFolderOnAppropriateDisk, 'macs'},
    // TS-2007-08-20: Added to allow a common notion of "home" between all platforms
    {&OXTN_home, 'cusr', kOXTMacFolderInUserDomain, 'cusr'},
    // MW-2007-09-11: Added for uniformity across platforms
    {&OXTN_documents, 'docs', kOXTMacFolderInUserDomain, 'docs'},
    // MW-2007-10-08: [[ Bug 10277 ] Add support for the 'application support' at user level.
    // FG-2014-09-26: [[ Bug 13523 ]] This entry must not match a request for "asup"
    {&OXTN_support, 0, kOXTMacFolderInUserDomain, 'asup'},
};

static bool OXTS_mac_specialfolder_to_mac_folder(OXTStringRef p_type, uint32_t& r_folder, OSType& r_domain)
{
	for (uindex_t i = 0; i < ELEMENTS(sysfolderlist); i++)
	{
		if (OXTStringIsEqualTo(p_type, OXTNameGetString(*(sysfolderlist[i].token)), kOXTStringOptionCompareCaseless))
		{
			r_folder = sysfolderlist[i].mactag;
			r_domain = sysfolderlist[i].domain;
            return true;
		}
	}
    return false;
}

// OXT-Beyond: the path of a folder the Folder Manager knows. That is asked
// only for one that is not known in dskmacfiles.cpp, or that it is to make.
static bool OXTS_mac_find_folder(OSType p_domain, uint32_t p_folder, bool p_create, OXTStringRef& r_path)
{
    char t_path[PATH_MAX];
    if (OXTMacFindFolder(p_folder, p_domain == kOXTMacFolderInUserDomain, t_path))
        return OXTStringCreateWithBytes((const byte_t *)t_path, strlen(t_path), kOXTStringEncodingUTF8, false, r_path);
    
    return OXTS_mac_ask_folder_manager(p_domain, p_folder, p_create, r_path);
}

/********************************************************************/
/*                        Serial Handling                           */
/********************************************************************/

// Utilities

static void parseSerialControlStr(OXTStringRef setting, struct termios *theTermios)
{
    int baud = 0;
    OXTAutoStringRef t_property, t_value;
    if (OXTStringDivideAtChar(setting, '=', kOXTCompareExact, &t_property, &t_value))
    {
        if (OXTStringIsEqualToCString(*t_property, "baud", kOXTCompareCaseless))
        {
            integer_t baudrate;
            /* UNCHECKED */ OXTStringToInteger(*t_value, baudrate);
            baud = baudrate;
			cfsetispeed(theTermios, baud);
			cfsetospeed(theTermios, baud);
            
        }
        
        else if (OXTStringIsEqualToCString(*t_property, "parity", kOXTCompareCaseless))
        {
            char first;
            first = OXTStringGetNativeCharAtIndex(*t_value, 0);
            if (first == 'N' || first == 'n')
				theTermios->c_cflag &= ~(PARENB | PARODD);
			else if (first == 'O' || first == 'o')
				theTermios->c_cflag |= PARENB | PARODD;
			else if (first == 'E' || first == 'e')
			{
				theTermios->c_cflag |= PARENB;
				theTermios->c_cflag &= ~PARODD;
			}
        }
        
        else if (OXTStringIsEqualToCString(*t_property, "data", kOXTCompareCaseless))
        {
            integer_t data;
            tcflag_t t_size;
            /* UNCHECKED */ OXTStringToInteger(*t_value, data);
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
        
        else if (OXTStringIsEqualToCString(*t_property, "stop", kOXTCompareCaseless))
        {
            double stopbit;
            /* UNCHECKED */ OXTStringToDouble(*t_value, stopbit);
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
		// A device that isn't a terminal has nothing to configure. Any other
		// failure fails the open.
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
 
    // Split the string on the spaces
    OXTAutoArrayRef t_settings;
    /* UNCHECKED */ OXTStringSplit(OXTFilesFileSettings() . serial_control, OXTSTR(" "), nil, kOXTCompareExact, &t_settings);
    uindex_t nsettings = OXTArrayGetCount(*t_settings);
    
    for (uindex_t i = 0 ; i < nsettings ; i++)
    {
        // Note: 't_settings' is an array of strings
        OXTValueRef t_settingval = nil;
        /* UNCHECKED */ OXTArrayFetchValueAtIndex(*t_settings, i + 1, t_settingval);
        OXTStringRef t_setting = (OXTStringRef)t_settingval;
        parseSerialControlStr(t_setting, &theTermios);
    }
    //configure the serial output device
	return tcsetattr(sRefNum, TCSANOW, &theTermios) == 0;
}

///////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
//
//  REFACTORED FROM TEXT.CPP
//

struct UnicodeInfoRecord
{
	UnicodeInfoRecord *next;
	TextEncoding encoding;
	TextToUnicodeInfo info;
};

static TextToUnicodeInfo fetch_unicode_info(TextEncoding p_encoding)
{
	static UnicodeInfoRecord *s_records = NULL;
	
	UnicodeInfoRecord *t_previous, *t_current;
	for(t_previous = NULL, t_current = s_records; t_current != NULL; t_previous = t_current, t_current = t_current -> next)
		if (t_current -> encoding == p_encoding)
			break;
    
	if (t_current == NULL)
	{
		UnicodeMapping t_mapping;
		t_mapping . unicodeEncoding = CreateTextEncoding(kTextEncodingUnicodeDefault, kUnicodeNoSubset, kUnicode16BitFormat);
		t_mapping . otherEncoding = CreateTextEncoding(p_encoding, kTextEncodingDefaultVariant, kTextEncodingDefaultFormat);
		t_mapping . mappingVersion = kUnicodeUseLatestMapping;
		
		TextToUnicodeInfo t_info;
		OSErr t_err;
		t_err = CreateTextToUnicodeInfo(&t_mapping, &t_info);
		if (t_err != noErr)
			t_info = NULL;
		
		UnicodeInfoRecord *t_record;
		t_record = new (nothrow) UnicodeInfoRecord;
		t_record -> next = s_records;
		t_record -> encoding = p_encoding;
		t_record -> info = t_info;
		s_records = t_record;
		
		return t_record -> info;
	}
	
	if (t_previous != NULL)
	{
		t_previous -> next = t_current -> next;
		t_current -> next = s_records;
		s_records = t_current;
	}
	
	return s_records -> info;
}

///////////////////////////////////////////////////////////////////////////////


// OXT-Beyond: the creator and the type that the fileType (or the stackFileType)
// has, four characters each. One that it is too short for is 0, which is none.
// (It was whatever the memory after a short fileType held.)
static void OXTS_mac_get_filetype(char r_type[4], char r_creator[4])
{
    char t_chars[8];
    memset(t_chars, 0, sizeof(t_chars));
    
    OXTAutoStringRefAsCString t_filetype;
    if (t_filetype.Lock(OXTFilesFileSettings() . file_type))
        memcpy(t_chars, *t_filetype, OXTMin(strlen(*t_filetype), sizeof(t_chars)));
    
    memcpy(r_creator, t_chars, 4);
    memcpy(r_type, t_chars + 4, 4);
}

static void OXTS_mac_setfiletype(OXTStringRef p_new_path)
{
    // (errors are ignored)
    OXTAutoStringRefAsUTF8String t_path;
    uint8_t t_info[32];
    if (!OXTS_mac_lock_path(p_new_path, t_path) || !OXTMacGetFinderInfo(*t_path, t_info))
        return;
    
    char t_type[4], t_creator[4];
    OXTS_mac_get_filetype(t_type, t_creator);
    memcpy(t_info, t_type, 4);
    memcpy(t_info + 4, t_creator, 4);
    OXTMacSetFinderInfo(*t_path, t_info);
}

///////////////////////////////////////////////////////////////////////////////

extern "C"
{
#include	<CoreFoundation/CoreFoundation.h>
#include	<IOKit/IOKitLib.h>
#include	<IOKit/serial/IOSerialKeys.h>
#include	<IOKit/IOBSD.h>
void NSLog(CFStringRef format, ...);
void NSLogv(CFStringRef format, va_list args);

}

static kern_return_t FindSerialPortDevices(io_iterator_t *serialIterator)
{
    CFMutableDictionaryRef classesToMatch;
    if ((classesToMatch = IOServiceMatching(kIOSerialBSDServiceValue)) == NULL)
        return KERN_SUCCESS;
    CFDictionarySetValue(classesToMatch, CFSTR(kIOSerialBSDTypeKey),
                         CFSTR(kIOSerialBSDRS232Type));
    //kIOSerialBSDRS232Type filters KeySpan USB modems use
    //kIOSerialBSDModemType to get 'real' serial modems for OSX
    //computers with real serial ports - if there are any!
    // (MACH_PORT_NULL is the port of IOKit's own)
    return IOServiceGetMatchingServices(MACH_PORT_NULL, classesToMatch,
                                        serialIterator);
}

static void getIOKitProp(io_object_t sObj, const char *propName,
                         char *dest, uint2 destlen)
{
	CFTypeRef nameCFstring;
	dest[0] = 0;
	CFStringRef t_key;
	t_key = CFStringCreateWithCString(kCFAllocatorDefault, propName, kCFStringEncodingASCII);
	if (t_key == NULL)
		return;
	nameCFstring = IORegistryEntryCreateCFProperty(sObj, t_key, kCFAllocatorDefault, 0);
	CFRelease(t_key);
	if (nameCFstring)
	{
		CFStringGetCString((CFStringRef)nameCFstring, (char *)dest, (long)destlen,
                           (unsigned long)kCFStringEncodingASCII);
		CFRelease(nameCFstring);
	}
}

///////////////////////////////////////////////////////////////////////////////

//for setting serial port use
typedef struct
{
	short baudrate;
	short parity;
	short stop;
	short data;
}
SerialControl;

//struct
SerialControl portconfig; //serial port configuration structure

extern "C"
{
	extern UInt32 SwapQDTextFlags(UInt32 newFlags);
	typedef UInt32 (*SwapQDTextFlagsPtr)(UInt32 newFlags);
}

static bool configureSerialPort(int sRefNum);
static bool getResourceInfo(OXTListRef p_list, ResType p_type);
static void parseSerialControlStr(OXTStringRef set, struct termios *theTermios);


static UnicodeToTextInfo unicodeconvertors[32];
static TextToUnicodeInfo texttounicodeinfo;
static TextToUnicodeInfo *texttounicodeconvertor = NULL;

///////////////////////////////////////////////////////////////////////////////

/********************************************************************/
/*                        File Handling                             */
/********************************************************************/

// File opening and closing

// This function checks that a file really does exist at the given location.
// The path is expected to have been resolved but in native encoding.
static bool OXTS_file_exists_at_path(OXTStringRef p_path)
{
    OXTAutoStringRefAsUTF8String t_new_path;
	/* UNCHECKED */ t_new_path . Lock(p_path);
    
    bool t_found;
    
	struct stat buf;
	t_found = (stat(*t_new_path, (struct stat *)&buf) == 0);
	if (t_found)
        if (S_ISDIR(buf . st_mode))
            t_found = false;
    
    return t_found;
}

// MW-2014-09-17: [[ Bug 13455 ]] Attempt to redirect path. If p_is_file is false,
//   the path is taken to be a directory and is always redirected if is within
//   Contents/MacOS. If p_is_file is true, then the file is only redirected if
//   the original doesn't exist, and the redirection does.
bool OXTS_apply_redirect(OXTStringRef p_path, bool p_is_file, OXTStringRef& r_redirected)
{
    // If the original file exists, do nothing.
    if (p_is_file && OXTS_file_exists_at_path(p_path))
        return false;
    
    uindex_t t_engine_path_length;
    if (!OXTStringLastIndexOfChar(OXTStartupGetEnginePath(), '/', UINDEX_MAX, kOXTStringOptionCompareExact, t_engine_path_length))
        t_engine_path_length = OXTStringGetLength(OXTStartupGetEnginePath());
    
    // If the length of the path is less than the folder prefix of the exe, it
    // cannot be inside <bundle>/Contents/MacOS/
    if (OXTStringGetLength(p_path) < t_engine_path_length)
        return false;
    
    // If the prefix of path is not the same as that of the engine up to the folder, it
    // cannot be inside <bundle>/Contents/MacOS/
    if (!OXTStringSubstringIsEqualToSubstring(p_path, OXTRangeMake(0, t_engine_path_length), OXTStartupGetEnginePath(), OXTRangeMake(0, t_engine_path_length), kOXTCompareCaseless))
        return false;
    
    // If the final component is not MacOS then it is not inside the relevant
    // folder.
    if (OXTStringGetLength(p_path) != t_engine_path_length &&
        OXTStringGetCodepointAtIndex(p_path, t_engine_path_length) != '/')
        return false;
    
    // Construct the new path from the path after MacOS/ inside Resources/_macos.
    OXTAutoStringRef t_new_path;
	OXTRange t_cmd_range = OXTRangeMake(0, t_engine_path_length - 6);
	uindex_t t_path_end = OXTStringGetLength(p_path);
	bool t_success = true;
	
	if (OXTStringGetCodepointAtIndex(p_path, t_path_end) == '/')
		t_path_end--;
	
	if (t_engine_path_length == t_path_end)
	{
		t_success = OXTStringFormat(&t_new_path, "%*@/Resources/_MacOS", &t_cmd_range, OXTStartupGetEnginePath());
	}
	else
	{
	    OXTRange t_path_range = OXTRangeMakeMinMax(t_engine_path_length + 1, t_path_end);
		// AL-2014-09-19: Range argument to OXTStringFormat is a pointer to an OXTRange.
		t_success = OXTStringFormat(&t_new_path, "%*@/Resources/_MacOS/%*@", &t_cmd_range, OXTStartupGetEnginePath(), &t_path_range, p_path);
	}
	
    if (!t_success || (p_is_file && !OXTS_file_exists_at_path(*t_new_path)))
        return false;

    r_redirected = OXTValueRetain(*t_new_path);
    return true;
}

/* LEGACY */
extern char *path2utf(char *);

#ifndef _MAC_SERVER
// OXT-Beyond: a TERM signal (kill, killall) asks the engine to quit in its
// event loop, not in the signal handler. The handler used to send
// shutDownRequest and shutDown itself, so script ran inside a signal,
// interrupting whatever the engine was doing: a malloc, an AppKit call, a
// handler half way through. The IDE or a standalone could then hang (a lock
// the interrupted code held) or crash. Now the signal is watched by a GCD
// source on a background queue, which queues handle_term_request as a safe
// notification; the event loop runs it at its next safe point, where it
// sends the same messages, in the same order, with the same outcomes as
// before (handle_signal's old SIGTERM case, below). What a script sees is
// unchanged but for WHEN: a handler that is running when the signal comes
// finishes first, as it does when Quit is chosen from the menu or the Dock.
// A second TERM while the first is still queued is coalesced into it.
// The server engine (srvmain.cpp, sysspec.cpp) keeps its own handling.
static dispatch_source_t s_term_source = nullptr;
static volatile sig_atomic_t s_term_queued = 0;

static void handle_term_request(void *)
{
    s_term_queued = 0;
    if (OXTDefaultStackGet() != nil)
    {
        switch (OXTDefaultStackGet()->getcard()->message(OXTM_shut_down_request))
        {
            case ES_NORMAL:
                return;
            case ES_PASS:
            case ES_NOT_HANDLED:
                OXTDefaultStackGet()->getcard()->message(OXTM_shut_down);
                OXTEngineQuit();
                return;
            default:
                break;
        }
    }
    
    OXTS_killall();
    exit(-1);
}

// Runs on a GCD queue, never in the signal handler, so it may take locks
static void term_source_fired(void *)
{
    if (s_term_queued)
        return;
    
    // The notification queue is made with the screen, after the signal
    // handlers are installed: a TERM that comes before it waits for it
    if (!OXTNotifyIsInitialized())
    {
        dispatch_after_f(dispatch_time(DISPATCH_TIME_NOW, 100 * NSEC_PER_MSEC),
                         dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0),
                         nullptr, term_source_fired);
        return;
    }
    
    s_term_queued = 1;
    if (!OXTNotifyPush(handle_term_request, nullptr, false, true))
        s_term_queued = 0;
}

static void watch_term_signal(void)
{
    s_term_source = dispatch_source_create(DISPATCH_SOURCE_TYPE_SIGNAL, SIGTERM, 0,
                                           dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0));
    if (s_term_source == nullptr)
        return;
    dispatch_source_set_event_handler_f(s_term_source, term_source_fired);
    dispatch_resume(s_term_source);
}
#endif

static void handle_signal(int sig)
{
	OXTHandler handler(HT_MESSAGE);
	switch (sig)
	{
        case SIGUSR1:
            OXTUserSignalCame(1);
            break;
        case SIGUSR2:
            OXTUserSignalCame(2);
            break;
        case SIGTERM:
#ifndef _MAC_SERVER
            // The GCD source above sees this signal too, and queues the
            // request for the event loop: nothing to do here
            if (s_term_source != nullptr)
                return;
#endif
            // Without the source (it could not be made), as before
            if (OXTDefaultStackGet() != nil)
            {
                switch (OXTDefaultStackGet()->getcard()->message(OXTM_shut_down_request))
                {
                    case ES_NORMAL:
                        return;
                    case ES_PASS:
                    case ES_NOT_HANDLED:
                        OXTDefaultStackGet()->getcard()->message(OXTM_shut_down);
                        OXTEngineQuit();
                        return;
                    default:
                        break;
                }
            }
            
            OXTS_killall();
            exit(-1);
            
            // MW-2009-01-29: [[ Bug 6410 ]] If one of these signals occurs, we need
            //   to return, so that the OS can CrashReport away.
        case SIGILL:
        case SIGBUS:
        case SIGSEGV:
        {
            OXTAutoStringRefAsUTF8String t_utf8_OXTcmd;
            /* UNCHECKED */ t_utf8_OXTcmd.Lock(OXTStartupGetEnginePath());
            fprintf(stderr, "%s exiting on signal %d\n", *t_utf8_OXTcmd, sig);
            OXTUnixKillProcessesAfterCrash();
            return;
        }
            
        case SIGHUP:
        case SIGINT:
        case SIGQUIT:
        case SIGIOT:
            if (!OXTStartupHasUI())
                exit(1);
            OXTEngineAbortScripts();
            break;
        case SIGFPE:
            errno = EDOM;
            break;
        case SIGCHLD:
            OXTS_checkprocesses();
            break;
        case SIGALRM:
        case SIGPIPE:
        default:
            break;
	}
	return;
}

///////////////////////////////////////////////////////////////////////////////

bool OXTS_mac_is_link(OXTStringRef p_path)
{
	struct stat buf;
    OXTAutoStringRefAsUTF8String t_utf8_path;
    /* UNCHECKED */ t_utf8_path.Lock(p_path);
	return (lstat(*t_utf8_path, &buf) == 0 && S_ISLNK(buf.st_mode));
}

///////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: the whole path that a script's stands for, as the system's calls
// want it
bool OXTS_mac_lock_path(OXTStringRef p_path, OXTAutoStringRefAsUTF8String& r_path)
{
    OXTAutoStringRef t_resolved_path, t_redirected_path;
    if (!OXTS_resolvepath(p_path, &t_resolved_path))
        return false;
    if (!OXTS_apply_redirect(*t_resolved_path, true, &t_redirected_path))
        t_redirected_path = *t_resolved_path;
    return r_path.Lock(*t_redirected_path);
}

// OXT-Beyond: opens the resource fork of the file, or returns -1 and the error
static int OXTS_mac_openresourcefork_with_path(OXTStringRef p_path, bool p_to_write, OXTStringRef& r_error)
{
    OXTAutoStringRefAsUTF8String t_path;
    struct stat t_info;
    if (!OXTS_mac_lock_path(p_path, t_path) || stat(*t_path, &t_info) != 0)
    {
        /* UNCHECKED */ OXTStringCreateWithCString("can't open file", r_error);
        return -1;
    }
    
    bool t_create;
    t_create = p_to_write && !OXTMacHasResourceFork(*t_path);
    
    int t_fork;
    t_fork = OXTMacOpenResourceFork(*t_path, p_to_write);
    if (t_fork == -1)
        /* UNCHECKED */ OXTStringCreateWithCString(t_create ? "can't create resource fork" : "can't open resource fork", r_error);
    
    return t_fork;
}

// OXT-Beyond: the Resource Manager stays, here and for the resource words of
// scripts below. Nothing newer reads or writes single resources. (Whole resource
// forks don't need it.)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static OSStatus OXTS_mac_pathtoref(OXTStringRef p_path, FSRef& r_ref)
{
    OXTAutoStringRefAsUTF8String t_path;
    // TODO assign relevant error code
    if (!OXTS_mac_lock_path(p_path, t_path))
        return memFullErr;
    
    return FSPathMakeRef((const UInt8 *)(*t_path), &r_ref, NULL);
}

void OXTS_mac_closeresourcefile(ResFileRefNum p_ref) // TODO: remove?
{
	CloseResFile(p_ref);
}

bool OXTS_mac_openresourcefile_with_path(OXTStringRef p_path, SInt8 p_permissions, bool p_create, ResFileRefNum& r_fileref_num, OXTStringRef& r_error)
{
    FSRef t_ref;
    OSErr t_os_error;
    
    t_os_error = OXTS_mac_pathtoref(p_path, t_ref);
    if (t_os_error != noErr)
        return OXTStringCreateWithCString("can't open file", r_error);
    
    // Get the parent for the given file. This ensures that all directories on
    // the path are present and correct.
    FSRef t_parent;
    HFSUniStr255 t_name;
    if (FSGetCatalogInfo(&t_ref, 0, NULL, &t_name, NULL, &t_parent) != noErr)
        return OXTStringCreateWithCString("file not found", r_error);
    
    // Attempt to open the existing resource file
    r_fileref_num = FSOpenResFile(&t_ref, p_permissions);
    
    // If opening failed and creation was requested, create the resource file
    if (p_create && r_fileref_num < 0)
    {
        // Attempt to retrieve the catalog information, this time asking for the
        // Finder info (this is where the type and creator codes are stored).
        //
        // Given that we're about to create this file, I don't see how this
        // could succeed... (but the FSSpec using code did this so I shall leave
        //
        FSCatalogInfo t_catalog_info;
        if (FSGetCatalogInfo(&t_ref, kFSCatInfoFinderInfo, &t_catalog_info, NULL, NULL, NULL) != noErr)
        {
            // Couldn't get the catalog info. Set the finder information based
            // on the currently configured type and creator code.
            FileInfo& t_info = (FileInfo&)t_catalog_info.finderInfo;
            OXTMemoryClear(t_info);
            FourCharCodeFromString(OXTFilesFileSettings() . file_type, 0, t_info.fileCreator);
            FourCharCodeFromString(OXTFilesFileSettings() . file_type, 4, t_info.fileType);
        }
        
        // Create the resource file. We make sure to copy the finder info as it
        // includes the type and creator codes.
        // OXT-Beyond: its name is the file's own, to which this gives a
        // resource fork. It was the whole path, and so that of a new file in
        // the same folder, which got the resources.
        FSRef t_new_ref;
        FSCreateResFile(&t_parent, t_name.length, t_name.unicode, kFSCatInfoFinderInfo, &t_catalog_info, &t_new_ref, NULL);
        if ((errno = ResError()) != noErr)
            return OXTStringCreateWithCString("can't create resource file", r_error);
        
        // Now that the resource file has been created, open it
        r_fileref_num = FSOpenResFile(&t_new_ref, p_permissions);
    }
    
    // Failed to open the resource file
    if (r_fileref_num < 0)
    {
        errno = fnfErr;
        return OXTStringCreateWithCString("Can't open resource file", r_error);
    }
    
    // Any other errors
    if ((errno = ResError()) != noErr)
        return OXTStringCreateWithCString("Error opening resource file", r_error);

	return true;
}

// OXT-Beyond: whether the file is there and has no resource fork, so that
// reading its resources need not give it one
static bool OXTS_mac_hasnoresourcefork(OXTStringRef p_path)
{
    FSRef t_ref;
    FSCatalogInfo t_info;
    return OXTS_mac_pathtoref(p_path, t_ref) == noErr &&
        FSGetCatalogInfo(&t_ref, kFSCatInfoNodeFlags | kFSCatInfoRsrcSizes, &t_info, NULL, NULL, NULL) == noErr &&
        (t_info.nodeFlags & kFSNodeIsDirectoryMask) == 0 &&
        t_info.rsrcLogicalSize == 0;
}

///////////////////////////////////////////////////////////////////////////////

// Resource utility functions

static bool getResourceInfo(OXTListRef p_list, ResType searchType)
{ /* get info of resources of a resource type and build a list of
   * <resName>, <resID>, <resType>, <resSize> on each line */
	Handle rh;
	short rid;
	ResType rtype;
	Str255 rname;  //Pascal string
	char typetmp[5]; //buffer for storing type string in c format
	SInt16 total = Count1Resources(searchType);
	if (ResError() != noErr)
	{
		errno = ResError();
		return false;
	}
	for (SInt16 i = 1 ; i <= total ; i++)
	{
		if ((rh = Get1IndResource(searchType, i)) == NULL)
			continue;
		GetResInfo(rh, &rid, &rtype, rname);
		// MH-2007-03-22: [[ Bug 4267 ]] Endianness not dealt with correctly in Mac OS resource handling functions.
		rtype = (ResType)OXTSwapInt32NetworkToHost(rtype);
		memcpy(typetmp, (char*)&rtype, 4);
		typetmp[4] = '\0';
		//format res info into "type, id, name, size, attributes" string --
		short flags = GetResAttrs(rh);
		char fstring[7];
		char *sptr = fstring;
		if (flags & resSysHeap)
			*sptr++ = 'S';
		if (flags & resPurgeable)
			*sptr++ = 'U';
		if (flags & resLocked)
			*sptr++ = 'L';
		if (flags & resProtected)
			*sptr++ = 'P';
		if (flags & resPreload)
			*sptr++ = 'R';
		if (flags & resChanged)
			*sptr++ = 'C';
		*sptr = '\0';
		
        // The resource name is returned as a Pascal string
        unsigned char t_name_length = *rname;
        const unsigned char* t_name = rname + 1;
        
		OXTAutoStringRef t_string;
		if (!OXTStringFormat(&t_string, "%4s,%d,%.*s,%ld,%s\n", typetmp, rid, t_name_length, t_name,
                            GetMaxResourceSize(rh), fstring))
			return false;
		if (!OXTListAppend(p_list, *t_string))
			return false;
	}
	
	return true;
}

/********************************************************************/
/*                       Resource Handling                          */
/********************************************************************/

class OXTAutoResourceFileHandle
{
public:
	OXTAutoResourceFileHandle()
	{
		m_res_file = 0;
	}
	
	~OXTAutoResourceFileHandle()
	{
		if (m_res_file != 0)
			OXTS_mac_closeresourcefile(m_res_file);
	}
	
	ResFileRefNum operator = (ResFileRefNum p_res_file)
	{
		OXTAssert(m_res_file == 0);
		m_res_file = p_res_file;
		return m_res_file;
	}
	
	ResFileRefNum operator * (void)
	{
		return m_res_file;
	}
	
	ResFileRefNum& operator & (void)
	{
		OXTAssert(m_res_file == 0);
		return m_res_file;
	}
	
private:
	ResFileRefNum m_res_file;
};

#pragma clang diagnostic pop

//////////////////////////////////////////////////////////////////text/////////////

class OXTStdioFileHandle: public OXTSystemFileHandle
{
public:
    
    OXTStdioFileHandle(FILE *p_fptr, bool p_is_serial_port = false)
    {
        m_stream = p_fptr;
        m_is_eof = false;
        m_is_serial_port = p_is_serial_port;
        m_was_read = false;
    }
	
	virtual void Close(void)
	{
       if (m_stream != NULL)
            fclose(m_stream);
        
        delete this;
	}
	
	virtual bool Read(void *p_ptr, uint32_t p_length, uint32_t& r_read)
	{
        uint4 nread;
        
        // MW-2010-08-26: Taken from the Linux source, this changes the previous code
        //   to take into account pipes and such.
        char *sptr = (char *)p_ptr;
        uint4 toread = p_length;
        uint4 offset = 0;
        errno = 0;
        m_was_read = true;
        while ((nread = fread(&sptr[offset], 1, toread, m_stream)) != toread)
        {
            offset += nread;
            r_read = offset;
            if (feof(m_stream))
            {
                m_is_eof = true;
                return true;
            }
            if (ferror(m_stream))
            {
                clearerr(m_stream);
                m_is_eof = false;
                
                if (errno == EAGAIN)
                    return true;
                
                if (errno == EINTR)
                {
                    toread -= nread;
                    continue;
                }
                
                // A "real" error occurred
                return false;
            }
            
            m_is_eof = false;
            return false;
        }
        r_read = offset + nread;
        return true;
	}
    
	virtual bool Write(const void *p_buffer, uint32_t p_length)
	{
        bool t_success;
        
        // OXT-Beyond: C has a file's place set between a read and a write.
        // Without that, macOS wrote after what it had read ahead: at the end
        // of a short file, not where the read had stopped. (What has no
        // place, such as a pipe, has nothing set.)
        if (m_was_read && !m_is_serial_port)
            fseeko(m_stream, 0, SEEK_CUR);
        m_was_read = false;
        
        // SN-2014-05-21 [[ Bug 12246 ]]
        // When writing to a serial port, we can hit EAGAIN error
        if (m_is_serial_port)
        {
            integer_t t_last_writing;
            integer_t t_length;
            uint32_t t_offset;
            
            t_length = p_length;
            t_offset = 0;
            t_success = true;
            
            while (t_length && t_success)
            {
                t_last_writing = fwrite((char*)p_buffer + t_offset, 1, t_length, m_stream);
                t_length -= t_last_writing;
                t_offset += t_last_writing;
                
                // Avoid to get stuck in a loop in case writing failed
                if (t_last_writing == 0 && t_length != 0 && errno != EAGAIN)
                    t_success = false;
            }
        }
        else
            // (An empty value may have no memory)
            t_success = p_length == 0 || fwrite(p_buffer, 1, p_length, m_stream) == p_length;
        
        return t_success;
	}
    
    virtual bool IsExhausted(void)
    {
        if (m_is_eof)
            return true;
        
        return false;
    }
	
	virtual bool Seek(int64_t offset, int p_dir)
	{
        // TODO Add OXTSystemFileHandle::SetStream(char *newptr) ?
		if (m_is_eof)
		{
			clearerr(m_stream);
			m_is_eof = false;
		}
		return fseeko(m_stream, offset, p_dir < 0 ? SEEK_END : (p_dir > 0 ? SEEK_SET : SEEK_CUR)) == 0;
	}
	
	virtual bool Truncate(void)
	{
		return ftruncate(fileno(m_stream), ftell(m_stream)) == 0;
	}
	
	virtual bool Sync(void)
	{
        if (m_stream != NULL)
        {
            int64_t t_pos;
            t_pos = ftello(m_stream);
            return fseeko(m_stream, t_pos, SEEK_SET) == 0;
        }
        return true;
	}
	
	virtual bool Flush(void)
	{
        if (m_stream != NULL)
            return fflush(m_stream) == 0;
        
        return true;
	}
	
	virtual bool PutBack(char p_char)
	{
        if (m_stream == NULL)
            return Seek(-1, 0);
        
        // OXT-Beyond: ungetc gives back an unsigned char, so for one that is not
        //   ASCII this said that nothing had been put back, though it had been.
        return ungetc((unsigned char)p_char, m_stream) != EOF;
	}
	
	virtual int64_t Tell(void)
	{
		return ftello(m_stream);
	}
	
	virtual uint64_t GetFileSize(void)
	{
		struct stat t_info;
		if (fstat(fileno(m_stream), &t_info) != 0)
			return 0;
		return t_info . st_size;
	}
	
	virtual void *GetFilePointer(void)
	{
		return m_stream;
	}
	
	FILE *GetStream(void)
	{
		return m_stream;
	}
    
    virtual bool TakeBuffer(void*& r_buffer, size_t& r_length)
    {
        return false;
    }
	
private:
	FILE *m_stream;
    bool m_is_eof;
    bool m_is_serial_port;
    // OXT-Beyond: the last thing done to the stream was a read
    bool m_was_read;
};

struct OXTMacSystemService: public OXTMacSystemServiceInterface//, public OXTMacDesktop
{
    // (the Resource Manager, as above)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

    virtual bool SetResource(OXTStringRef p_source, OXTStringRef p_type, OXTStringRef p_id, OXTStringRef p_name, OXTStringRef p_flags, OXTStringRef p_value, OXTStringRef& r_error)
    {
        short newflags = 0; // parse up the attributes
        if (!OXTStringIsEmpty(p_flags))
        {
            uindex_t t_pos;
            t_pos = 0;
            do
            {
                switch (OXTStringGetNativeCharAtIndex(p_flags, t_pos++))
                {
                    case 'S':
                    case 's':
                        newflags |= resSysHeap;
                        break;
                    case 'U':
                    case 'u':
                        newflags |= resPurgeable;
                        break;
                    case 'L':
                    case 'l':
                        newflags |= resLocked;
                        break;
                    case 'P':
                    case 'p':
                        newflags |= resProtected;
                        break;
                    case 'R':
                    case 'r':
                        newflags |= resPreload;
                        break;
                    case 'C':
                    case 'c':
                        newflags |= resChanged;
                        break;
                }
            }
            while (t_pos != OXTStringGetLength(p_flags));
        }
        else
            newflags |= resChanged;
        
        ResType rtype;
        /* UNCHECKED */ FourCharCodeFromString(p_type, 0, rtype);
        // MH-2007-03-22: [[ Bug 4267 ]] Endianness not dealt with correctly in Mac OS resource handling functions.
        rtype = (ResType)OXTSwapInt32HostToNetwork(rtype);
        short rid = 0;
        if (!OXTStringIsEmpty(p_id))
        {
            /* UNCHECKED */ OXTStringToInt16(p_id, rid);
        }
        ResFileRefNum resFileRefNum; //open resource fork for read and write permission
        if (!OXTS_mac_openresourcefile_with_path(p_source, fsRdWrPerm, true, resFileRefNum, r_error))
        {
            return OXTScriptResultSetValue(r_error);
        }
        
        // Resource handle
        Handle rh = NULL;
        
        if (rid != 0)
            rh = Get1Resource(rtype, rid);
        else
        {
            OXTAutoStringRefAsPascalString t_rname;
            if (!t_rname.Lock(p_name))
                return false;
            rh = Get1NamedResource(rtype, *t_rname);
        }
        
        OXTAutoStringRefAsPascalString t_newname;
        if (!t_newname.Lock(p_name))
            return false;

        if (rh != NULL)
        {
            SInt16 tid;
            ResType ttype;
            Str255 tname;
            GetResInfo(rh, &tid, &ttype, tname);
            if (OXTStringIsEmpty(p_name))
            {
                // Use the existing name
                OXTAutoStringRef t_existing_name;
                /* UNCHECKED */ OXTStringCreateWithBytes(tname+1, *tname, kOXTStringEncodingMacRoman, false, &t_existing_name);
                t_newname.Unlock();
                /* UNCHECKED */ t_newname.Lock(*t_existing_name);
            }
            else
                if (OXTStringIsEmpty(p_id))
                    rid = tid;
            if (OXTStringIsEmpty(p_flags))
                newflags = GetResAttrs(rh) | resChanged;
            SetResAttrs(rh, 0); // override protect flag
            RemoveResource(rh);
            DisposeHandle(rh);
        }
        if (rid == 0)
            rid = UniqueID(rtype);
        
        uint4 len = OXTStringGetLength(p_value);
        
        rh = NewHandle(len);
        if (rh == NULL)
        {
            OXTScriptResultSet("can't create resource handle");
        }
        else
        {
            // Copy the string (as MacRoman characters) to the memory referenced
            // by the handle and add it as a resource.
            OXTStringGetNativeChars(p_value, OXTRangeMake(0, len), (char_t*)*rh);
            AddResource(rh, rtype, rid, *t_newname);
            
            if ((errno = ResError()) != noErr)
            {
                DisposeHandle(rh);
                OXTScriptResultSet("can't add resource");
            }
            else
                SetResAttrs(rh, newflags);
        }
        CloseResFile(resFileRefNum);
        
        if (!OXTScriptResultIsClear())
        {
            return OXTStringCopy((OXTStringRef)OXTScriptResultGet(), r_error);
        }
        
        return true;
    }
    
    virtual bool GetResource(OXTStringRef p_source, OXTStringRef p_type, OXTStringRef p_name, OXTStringRef& r_value, OXTStringRef& r_error)
    {
        ResFileRefNum resFileRefNum;
        Handle rh = NULL; //resource handle
        
        if (OXTS_mac_hasnoresourcefork(p_source))
        {
            OXTScriptResultSet("can't find specified resource");
            return OXTStringCopy((OXTStringRef)OXTScriptResultGet(), r_error);
        }
        
        if (!OXTS_mac_openresourcefile_with_path(p_source, fsRdPerm, true, resFileRefNum, r_error))
        {
            return OXTScriptResultSetValue(r_error);
        }
        
        ResType rtype;
        if (!FourCharCodeFromString(p_type, 0, rtype))
            return false;
        
        // MH-2007-03-22: [[ Bug 4267 ]] Endianness not dealt with correctly in Mac OS resource handling functions.
        rtype = (ResType)OXTSwapInt32HostToNetwork(rtype);
        
        /* test to see if "name" is a resource name or an id */
    
        // OXT-Beyond: the type is swapped once too often on the processors of
        // today (FourCharCodeFromString has done it), here and in SetResource,
        // so TEXT is TXET in the file. What SetResource has made is found as
        // it was; what is not there is looked for with its type as it should
        // be, so the resources of an old Mac's file are found too.
        integer_t t_rid;
        if (!OXTStringToInteger(p_name, t_rid))
        {
            // Name wasn't numerical, therefore it is a resource name
            OXTAutoStringRefAsPascalString t_rsrc_name;
            if (!t_rsrc_name.Lock(p_name))
                return false;
            rh = Get1NamedResource(rtype, *t_rsrc_name);
            if (rh == NULL)
                rh = Get1NamedResource((ResType)OXTSwapInt32HostToNetwork(rtype), *t_rsrc_name);
        }
        else
        {
            // The 'name' was really a resource ID
            rh = Get1Resource(rtype, ResID(t_rid));
            if (rh == NULL)
                rh = Get1Resource((ResType)OXTSwapInt32HostToNetwork(rtype), ResID(t_rid));
        }
        
        if (rh == NULL)
        {
            errno = ResError();
            CloseResFile(resFileRefNum);
            OXTScriptResultSet("can't find specified resource");
        }
        
        bool t_success = true;
        if (OXTScriptResultIsClear())
        {
            //getting the the resource's size throuth the resource handle
            Size resLength = GetHandleSize(rh);
            if (resLength <= 0)
            {
                OXTScriptResultSet("can't get resouce length.");
            }
            else
                t_success = OXTStringCreateWithNativeChars((char_t*)(*rh), resLength, r_value);
            
            CloseResFile(resFileRefNum);
        }
        
        if (!OXTScriptResultIsClear())
        {
            return OXTStringCopy((OXTStringRef)OXTScriptResultGet(), r_error);
        }
        
        return t_success;
    }
    
    virtual bool GetResources(OXTStringRef p_source, OXTStringRef p_type, OXTListRef& r_list, OXTStringRef& r_error)
    {
        /* get resources from the resource fork of file 'path',
         * if resource type is not empty, only resources of the specified type
         * are listed. otherwise lists all resources from the
         * resource fork.					    */
        
        if (OXTS_mac_hasnoresourcefork(p_source))
        {
            r_list = OXTValueRetain(kOXTEmptyList);
            return true;
        }
        
        OXTAutoResourceFileHandle resFileRefNum;
        if (!OXTS_mac_openresourcefile_with_path(p_source, fsRdPerm, true, &resFileRefNum, r_error))
            return false;
        if (r_error != nil)
            return true;
        
        OXTAutoListRef t_list;
        if (!OXTListCreateMutable('\n', &t_list))
            return false;
        
        SetResLoad(False);
        //since most recently opened file is place on the top of the search
        //path, no need to call UseResFile() to set this resource file as
        //the current file
        
        bool t_success = true;
        errno = noErr;
        
        ResType rtype, type;

        if (p_type != nil)
        { //get the resource info specified by the resource type
            
            // AL-2014-08-21: [[ Bug 13179 ]] Locking p_type before checking it is nil can cause crash
            OXTAutoStringRefAsCString t_cstring;
            /* UNCHECKED */ t_cstring . Lock(p_type);
            
            // MH-2007-03-22: [[ Bug 4267 ]] Endianness not dealt with correctly in Mac OS resource handling functions.
            rtype = OXTSwapInt32HostToNetwork(*(uint32_t*)*t_cstring);
            t_success = getResourceInfo(*t_list, rtype);
        }
        else
        {               //rtype is NULL, return All the resources
            short typeCount = Count1Types(); //find out how many resource type there is
            if (ResError() != noErr)
            {
                errno = ResError();
                t_success = false;
            }
            for (short i = 1; t_success && i <= typeCount; i++)
            {
                Get1IndType(&type, i);
                if (ResError() != noErr || type == 0)
                    continue;
                t_success = getResourceInfo(*t_list, type);
            }
        }
        SetResLoad(True);
        
        if (t_success)
        {
            return OXTListCopy(*t_list, r_list);
        }
        else if (errno != noErr)
        {
            r_list = OXTValueRetain(kOXTEmptyList);
            r_error = OXTValueRetain(kOXTEmptyString);
            return true;
        }
        
        return false;
    }
    
    
    /*************************************************************************
     * 'which' param can be an id or a name of a resource. If the dest       *
     * file does not have a  resource fork we will create one for it         *
     *************************************************************************/
    virtual bool CopyResource(OXTStringRef p_source, OXTStringRef p_dest, OXTStringRef p_type, OXTStringRef p_name, OXTStringRef p_newid, OXTStringRef& r_error)
    {
        short prev_res_file = CurResFile(); //save the current resource fork
        OXTAutoResourceFileHandle srcFileRefNum, destFileRefNum;
        
        if (!OXTS_mac_openresourcefile_with_path(p_source, fsRdPerm, false, &srcFileRefNum, r_error)) // RESFILE
            return false;
        if (r_error != nil)
            return true;
		
        // exclusive read/write permission for the dest file
        // and do not set result if there is error
        if (!OXTS_mac_openresourcefile_with_path(p_dest, fsRdWrPerm, true, &destFileRefNum, r_error)) // RESFILE
            return false;
        if (r_error != nil)
            return true;
        
        UseResFile(*destFileRefNum);
        
        if (OXTStringGetLength(p_type) != 4 ||
            !OXTStringIsNative(p_type))
        {
            //copying the entire resource file
            // OXT-Beyond: the types in the file it copies from, not those in
            // the one it copies to, which mostly has none yet
            UseResFile(*srcFileRefNum);
            ResourceCount resTypeCount = Count1Types();
            ResourceCount resCount;
            ResType resourceType;
            Handle hres;
            for (ResourceCount i = 1; i <= resTypeCount; i++)
            {
                UseResFile(*srcFileRefNum);
                Get1IndType(&resourceType, i);
                resCount = Count1Resources(resourceType);
                Str255 rname;
                short id;
                ResType type;
                for (ResourceCount j = 1; j <= resCount; j++)
                {
                    UseResFile(*srcFileRefNum);
                    hres = Get1IndResource(resourceType, j);
                    if (hres != NULL)
                    {
                        GetResInfo(hres, &id, &type, rname);
                        DetachResource(hres);
                        UseResFile(*destFileRefNum);
                        AddResource(hres, type, id, rname);
                    }
                }	//loop through each res within each res type
            } //loop through each res type
            
            UseResFile(prev_res_file); //restore the original state
            return true;
        }
        
        //copy only one resource, specified either by id or name
        UseResFile(*srcFileRefNum); //set the source resource file as the current file
        
        ResType restype;
        // MH-2007-03-22: [[ Bug 4267 ]] Endianness not dealt with correctly in Mac OS resource handling functions.
        restype = OXTSwapInt32HostToNetwork(*(uint32_t*)OXTStringGetNativeCharPtr(p_type));
        
        integer_t rid;
        Handle rh = NULL;
        
        // The resource name, if it exists
        OXTAutoStringRefAsPascalString t_resname;
        
        if (!OXTStringToInteger(p_name, rid))
        {
            // Name was numerical so use at as the resource name
            /* UNCHECKED */ t_resname.Lock(p_name);
            rh = Get1NamedResource(restype, *t_resname);
        }
        else
        {
            // The 'name' was really a resource ID
            rh = Get1Resource(restype, ResID(rid));
        }
        
        if (rh == NULL || *rh == 0)
        {//bail out if resource handle is bad
            errno = ResError();
            
            UseResFile(prev_res_file); //restore to the original state
            return OXTStringCreateWithCString("can't find the resource specified", r_error);
        }
        
        Str255 resourceName;
        short srcID;        //let's get it's resource name.
        ResType srcType;
        if (*t_resname == nil) //No name specified for the resource to be copied
            GetResInfo(rh, &srcID, &srcType, resourceName);
        
        //detach the src res file, and select the dest res file
        DetachResource(rh);
        UseResFile(*destFileRefNum);
        integer_t newResID;
        if (p_newid == NULL)
            newResID = srcID; //use the resource id of the src file's resource
        else
            /* UNCHECKED */ OXTStringToInteger(p_newid, newResID); //use the id passed in
        
        //delete the resource by id to be copied in the destination file, if it existed
        Handle rhandle = Get1Resource(restype, ResID(newResID));
        if (rhandle != NULL && ResError() != resNotFound)
            RemoveResource(rhandle);
        
        //now, let's copy the resource to the dest file
        if (*t_resname != nil)
            AddResource(rh, restype, ResID(newResID), *t_resname);
        else
            AddResource(rh, restype, ResID(newResID), resourceName);
        
        // Restore to the original state
        UseResFile(prev_res_file);
        
        return true;
    }
    
    virtual bool DeleteResource(OXTStringRef p_source, OXTStringRef p_type, OXTStringRef p_name, OXTStringRef& r_error)
    {
        ResType restype;
        ResFileRefNum rfRefNum;
        /* UNCHECKED */ FourCharCodeFromString(p_type, 0, restype);
        
        OXTAutoStringRef t_error;
        if (!OXTS_mac_openresourcefile_with_path(p_source, fsRdWrPerm, true, rfRefNum, &t_error))
        {
            return OXTScriptResultSetValue(*t_error);
        }
        
        Handle rh = NULL;
        integer_t rid;
        
        if (!OXTStringToInteger(p_name, rid))
        {     
            // Name wasn't an integer, so use it as the resource name
            OXTAutoStringRefAsPascalString t_resname;
            /* UNCHECKED */ t_resname.Lock(p_name);
            rh = Get1NamedResource(restype, *t_resname);
        }
        else
        {
            // The resource 'name' was really a resource ID
            rh = Get1Resource(restype, ResID(rid));
        }
        
        if (rh == NULL)
            OXTScriptResultSet("can't find the resource specified");
        else
        {
            SetResAttrs(rh, 0); // override protect flag
            RemoveResource(rh);
            if ((errno = ResError()) != noErr)
                OXTScriptResultSet("can't remove the resource specified");
            DisposeHandle(rh);
        }
        
        CloseResFile(rfRefNum);
        if (OXTScriptResultIsClear())
            return true;
        
        OXTAssert(OXTValueGetTypeCode(OXTScriptResultGet()) == kOXTValueTypeCodeString);
        
        return OXTStringCopy((OXTStringRef)OXTScriptResultGet(), r_error);
    }
    
#pragma clang diagnostic pop
    
    virtual void CopyResourceFork(OXTStringRef p_source, OXTStringRef p_destination)
    {
        OXTAutoStringRef t_error;
        
        int t_source;
        t_source = OXTS_mac_openresourcefork_with_path(p_source, false, &t_error);
        if (t_source == -1)
            return;
        
        int t_dest;
        t_dest = OXTS_mac_openresourcefork_with_path(p_destination, true, &t_error);
        
        // In blocks of 64k, copy over the data from source to destination..
        OXTAutoArray<char> t_buffer;
        if (t_dest != -1 && t_buffer.New(65536))
        {
            size_t t_read;
            while (OXTMacReadFully(t_source, t_buffer.Ptr(), t_buffer.Size(), t_read) &&
                   t_read != 0 &&
                   OXTMacWriteFully(t_dest, t_buffer.Ptr(), t_read))
                ;
        }
        
        close(t_source);
        if (t_dest != -1)
            close(t_dest);
    }
    
    virtual void LoadResFile(OXTStringRef p_filename, OXTStringRef& r_data)
    {
        if (!OXTSecureModeCanAccessDisk())
        {
            r_data = OXTValueRetain(kOXTEmptyString);
            OXTScriptResultSet("can't open file");
            return;
        }
        
        OXTAutoStringRef t_redirected;
        // MW-2014-09-17: [[ Bug 13455 ]] Check for redirection.
        if (!OXTS_apply_redirect(p_filename, true, &t_redirected))
            t_redirected = p_filename;
        
        OXTAutoStringRef t_open_res_error_string;
        
        int t_fork;
        t_fork = OXTS_mac_openresourcefork_with_path(*t_redirected, false, &t_open_res_error_string); // RESFORK
        if (t_fork == -1)
        {
            OXTScriptResultSetValue(*t_open_res_error_string);
            return;
        }
        
        // We only support sizes that fit inside a uindex_t
        struct stat t_info;
        if (fstat(t_fork, &t_info) != 0)
            OXTScriptResultSet("can't get file size");
        else if (t_info.st_size < 0 || t_info.st_size > UINDEX_MAX)
            OXTScriptResultSet("invalid file size");
        else
        {
            OXTAutoArray<char_t> t_buffer;
            size_t t_read;
            if (!t_buffer.New(uindex_t(t_info.st_size)))
                OXTScriptResultSet("can't create data buffer");
            else if (!OXTMacReadFully(t_fork, t_buffer.Ptr(), t_buffer.Size(), t_read) ||
                     t_read != t_buffer.Size()) //did not read bytes as specified
                OXTScriptResultSet("error reading file");
            else
            {
                /* UNCHECKED */ OXTStringCreateWithNativeChars(t_buffer.Ptr(), t_buffer.Size(), r_data);
                OXTScriptResultClear();
            }
        }
        
        close(t_fork);
    }
    
    // MH-2007-04-02: [[ Bug 705 ]] resfile: URLs do not work with long filenames...
    virtual void SaveResFile(OXTStringRef p_path, OXTDataRef p_data)
    {
        OXTAutoStringRef t_error;
        
        if (!OXTSecureModeCanAccessDisk())
		/* UNCHECKED */ OXTStringCreateWithCString("can't open file", &t_error);
        
        int t_fork;
        t_fork = -1;
        if (*t_error == nil)
            t_fork = OXTS_mac_openresourcefork_with_path(p_path, true, &t_error); // RESFORK
        
        if (t_fork != -1)
        {
            if (!OXTMacWriteFully(t_fork, OXTDataGetBytePtr(p_data), OXTDataGetLength(p_data)) ||
                    ftruncate(t_fork, OXTDataGetLength(p_data)) != 0)
                /* UNCHECKED */ OXTStringCreateWithCString("error writing file", &t_error);
            close(t_fork);
        }
        
        if (*t_error != nil)
		/* UNCHECKED */ OXTScriptResultSetValue(*t_error);
        else
            OXTScriptResultClear();
    }
    
    // MW-2006-08-05: Vetted for Endian issues
    virtual void Send(OXTStringRef p_message, OXTStringRef p_program, OXTStringRef p_eventtype, Boolean p_reply)
    {
        //send "" to program "" with/without reply
        if (!OXTSecureModeCheckAppleScript())
            return;
        
        
        AEAddressDesc receiver = { typeNull, NULL };
        errno = getDescFromAddress(p_program, &receiver);
        if (errno != noErr)
        {
            AEDisposeDesc(&receiver);
            OXTScriptResultSet("no such program");
            return;
        }
        AppleEvent ae = { typeNull, NULL };
        if (p_eventtype == NULL)
            OXTStringCreateWithCString("miscdosc", p_eventtype);
        
        AEEventClass ac;
        AEEventID aid;
        
        /* UNCHECKED */ FourCharCodeFromString(p_eventtype, 0, ac);
        /* UNCHECKED */ FourCharCodeFromString(p_eventtype, 4, aid);
               
        AECreateAppleEvent(ac, aid, &receiver, kAutoGenerateReturnID,
                           kAnyTransactionID, &ae);
        AEDisposeDesc(&receiver); //dispose of the receiver description record
        // if the ae message we are sending is 'odoc', 'pdoc' then
        // create a document descriptor of type fypeFSS for the document
        
        Boolean docmessage = False; //Is this message contains a document descriptor?
        AEDescList files_list = { typeNull, NULL }, file_desc = { typeNull, NULL };
        
        if (aid == 'odoc' || aid == 'pdoc')
        {
            OXTAutoStringRefAsUTF8String t_path;
            if (OXTS_mac_lock_path(p_message, t_path) &&
                OXTMacCreateEventFile(*t_path, file_desc) == noErr)
            {
                AECreateList(NULL, 0, false, &files_list);
                AEPutDesc(&files_list, 0, &file_desc);
                AEPutParamDesc(&ae, keyDirectObject, &files_list);
                docmessage = True;
            }
        }
        //non document related massge, assume it's typeChar message
        if (!docmessage && OXTStringGetLength(p_message))
        {
            OXTAutoStringRefAsUTF8String t_utf8;
            /* UNCHECKED */ t_utf8.Lock(p_message);
            AEPutParamPtr(&ae, keyDirectObject, typeUTF8Text, *t_utf8, t_utf8.Size());
        }
        
        //Send the Apple event
        AppleEvent answer = { typeNull, NULL };
        if (p_reply == True)
            errno = AESend(&ae, &answer, kAEQueueReply, kAENormalPriority,
                           kAEDefaultTimeout, NULL, NULL); //no reply
        else
            errno = AESend(&ae, &answer, kAENoReply, kAENormalPriority,
                           kAEDefaultTimeout, NULL, NULL); //reply comes in event queue
        if (docmessage)
        {
            AEDisposeDesc(&file_desc);
            AEDisposeDesc(&files_list);
        }
        AEDisposeDesc(&ae);
        if (errno != noErr)
        {
            char buffer[6 + I2L];
            snprintf(buffer, sizeof(buffer), "error %d", errno);
            OXTScriptResultSet(buffer);
            return;
        }
        if (p_reply == True)
        { /* wait for a reply in a loop.  The reply comes in
           from regular event handling loop
           and is handled by an Apple event handler*/
            real8 endtime = OXTS_lasttime() + AETIMEOUT;
            while (True)
            {
                if (OXTprocesses.GetHost()->Wait(READ_INTERVAL, true))
                {
                    OXTScriptResultSet("user interrupt");
                    return;
                }
                if (OXTS_lasttime() > endtime)
                {
                    OXTScriptResultSet("timeout");
                    return;
                }
                if (AEAnswerErr != NULL || AEAnswerData != NULL)
                    break;
            }
            if (AEAnswerErr != NULL)
            {
                OXTScriptResultSetValue(AEAnswerErr);
                OXTValueRelease(AEAnswerErr);
                AEAnswerErr = NULL;
            }
            else
            {
                OXTScriptResultSetValue(AEAnswerData);
                OXTValueRelease(AEAnswerData);
                AEAnswerData = NULL;
            }
            AEDisposeDesc(&answer);
        }
        else
            OXTScriptResultClear();
    }
    
    // MW-2006-08-05: Vetted for Endian issues
    virtual void Reply(OXTStringRef p_message, OXTStringRef p_keyword, Boolean p_error)
    {
        OXTValueAssign(AEReplyMessage, p_message);
        
        //at any one time only either keyword or error is set
        if (p_keyword != NULL)
        {
            /* UNCHECKED */ FourCharCodeFromString(p_keyword, 0, replykeyword);
        }
        else
        {
            if (p_error)
                replykeyword = 'errs';
            else
                replykeyword = '----';
        }
    }
    
    // MW-2006-08-05: Vetted for Endian issues
    virtual void RequestAE(OXTStringRef p_message, uint2 p_ae, OXTStringRef& r_value)
    {
        if (aePtr == NULL)
        {
            /* UNCHECKED */ OXTStringCreateWithCString("No current Apple event", r_value); //as specified in HyperTalk
            return;
        }
        errno = noErr;
        
        switch (p_ae)
        {
            case AE_CLASS:
            {
                if ((errno = getAEAttributes(aePtr, keyEventClassAttr, r_value)) == noErr)
                    return;
                break;
            }
            case AE_DATA:
            {
                if (OXTStringIsEmpty(p_message))
                { //no keyword, get event parameter(data)
                    DescType rType;
                    Size rSize;  //actual size returned
                    /*first let's find out the size of incoming event data */
                    
                    // On Snow Leopard check for a coercion to a file list first as otherwise
                    // we get a bad URL!
                    if (s_os_version >= OXTOSVersionMake(10,6,0))
                    {
                        // SN-2014-10-07: [[ Bug 13587 ]] fetch_as_as_fsref_list updated to return an OXTList
                        OXTAutoListRef t_list;
                        
                        if (fetch_ae_as_fsref_list(&t_list))
                        {
                            /* UNCHECKED */ OXTListCopyAsString(*t_list, r_value);
                            return;
                        }
                    }
                    
                    if ((errno = AEGetParamPtr(aePtr, keyDirectObject, typeUTF8Text, &rType, NULL, 0, &rSize)) == noErr)
                    {
                        byte_t *t_utf8 = new (nothrow) byte_t[rSize + 1];
                        AEGetParamPtr(aePtr, keyDirectObject, typeUTF8Text, &rType, t_utf8, rSize, &rSize);
                        /* UNCHECKED */ OXTStringCreateWithBytesAndRelease(t_utf8, rSize, kOXTStringEncodingUTF8, false, r_value);
                    }
                    else
                    {
                        // SN-2014-10-07: [[ Bug 13587 ]] fetch_ae_as_frsef_list updated to return an OXTList
                        OXTAutoListRef t_list;
                        if (fetch_ae_as_fsref_list(&t_list))
                            /* UNCHECKED */ OXTListCopyAsString(*t_list, r_value);
                        else
                            /* UNCHECKED */ OXTStringCreateWithCString("file list error", r_value);
                    }
                    return;
                }
                else
                {
                    AEKeyword key;
                    /* UNCHECKED */ FourCharCodeFromString(p_message, OXTStringGetLength(p_message) - sizeof(AEKeyword), key);
                    
                    if (key == keyAddressAttr || key == keyEventClassAttr
                        || key == keyEventIDAttr || key == keyEventSourceAttr
                        || key == keyInteractLevelAttr || key == keyMissedKeywordAttr
                        || key == keyOptionalKeywordAttr || key == keyOriginalAddressAttr
                        || key == keyReturnIDAttr || key == keyTimeoutAttr
                        || key == keyTransactionIDAttr)
                    {
                        if ((errno = getAEAttributes(aePtr, key, r_value)) == noErr)
                            return;
                    }
                    else
                    {
                        if ((errno = getAEParams(aePtr, key, r_value)) == noErr)
                            return;
                    }
                }
            }
                break;
            case AE_ID:
            {
                if ((errno = getAEAttributes(aePtr, keyEventIDAttr, r_value)) == noErr)
                    return;
                break;
            }
            case AE_RETURN_ID:
            {
                if ((errno = getAEAttributes(aePtr, keyReturnIDAttr, r_value)) == noErr)
                    return;
                break;
            }
            case AE_SENDER:
            {
                AEAddressDesc senderDesc;
                char *sender = new (nothrow) char[128];
                
                if ((errno = AEGetAttributeDesc(aePtr, keyOriginalAddressAttr,
                                                typeWildCard, &senderDesc)) == noErr)
                {
                    errno = getAddressFromDesc(senderDesc, sender);
                    AEDisposeDesc(&senderDesc);
                    /* UNCHECKED */ OXTStringCreateWithCStringAndRelease(sender, r_value);
                    return;
                }
                delete[] sender;
                break;
            }
        }  /* end switch */
        
        if (errno == errAECoercionFail) //data could not display as text
        {
            /* UNCHECKED */ OXTStringCreateWithCString("unknown type", r_value);
            return;
        }
        
        /* UNCHECKED */ OXTStringCreateWithCString("not found", r_value);
    }
    
    // MW-2006-08-05: Vetted for Endian issues
    virtual bool RequestProgram(OXTStringRef p_message, OXTStringRef p_program, OXTStringRef& r_value)
    {
        AEAddressDesc receiver = { typeNull, NULL };
        errno = getDescFromAddress(p_program, &receiver);
        if (errno != noErr)
        {
            AEDisposeDesc(&receiver);
            OXTScriptResultSet("no such program");
            r_value = OXTValueRetain(kOXTEmptyString);
            return false;
        }
        AppleEvent ae = { typeNull, NULL };
        errno = AECreateAppleEvent('misc', 'eval', &receiver,
                                   kAutoGenerateReturnID, kAnyTransactionID, &ae);
        AEDisposeDesc(&receiver); //dispose of the receiver description record
        //add parameters to the Apple event
        OXTAutoStringRefAsUTF8String t_message;
        /* UNCHECKED */ t_message.Lock(p_message);
        AEPutParamPtr(&ae, keyDirectObject, typeUTF8Text, *t_message, t_message.Size());
        //Send the Apple event
        AppleEvent answer = { typeNull, NULL };
        errno = AESend(&ae, &answer, kAEQueueReply, kAENormalPriority,
                       kAEDefaultTimeout, NULL, NULL); //no reply
        AEDisposeDesc(&ae);
        AEDisposeDesc(&answer);
        if (errno != noErr)
        {
            char buffer[6 + I2L];
            snprintf(buffer, sizeof(buffer), "error %d", errno);
            OXTScriptResultSet(buffer);
            
            r_value = OXTValueRetain(kOXTEmptyString);
            return false;
        }
        real8 endtime = OXTS_lasttime() + AETIMEOUT;
        while (True)
        {
            if (OXTprocesses.GetHost()->Wait(READ_INTERVAL, true))
            {
                OXTScriptResultSet("user interrupt");
                r_value = OXTValueRetain(kOXTEmptyString);
                return false;
            }
            if (OXTS_lasttime() > endtime)
            {
                OXTScriptResultSet("timeout");
                r_value = OXTValueRetain(kOXTEmptyString);
                return false;
            }
            if (AEAnswerErr != NULL || AEAnswerData != NULL)
                break;
        }
        if (AEAnswerErr != NULL)
        {
            OXTScriptResultSetValue(AEAnswerErr);
            OXTValueRelease(AEAnswerErr);
            AEAnswerErr = NULL;
            r_value = OXTValueRetain(kOXTEmptyString);
            return true;
        }
        else
        {
            OXTScriptResultClear();
            r_value = AEAnswerData;     // Pass on the reference
            AEAnswerData = NULL;
            return false;
        }
    }
};

// OXT-Beyond: the lists of files and folders. Carbon's is still asked for a
// folder on a volume that is neither APFS nor HFS+: there some of what is told
// of a file is in another beside it, which Carbon puts together.
struct OXTMacListContext
{
    OXTSystemListFolderEntriesCallback callback;
    void *context;
};

static void OXTS_mac_list_entry(void *p_context, const OXTMacFolderEntry& p_entry)
{
    OXTMacListContext *t_context;
    t_context = (OXTMacListContext *)p_context;
    
    OXTAutoStringRef t_name;
    if (!OXTStringCreateWithBytes((const byte_t *)p_entry . name, strlen(p_entry . name), kOXTStringEncodingUTF8, false, &t_name))
        return;
    
    char t_filetype[9];
    if (!p_entry . is_folder)
    {
        memcpy(t_filetype, p_entry . creator, 4);
        memcpy(&t_filetype[4], p_entry . type, 4);
        t_filetype[8] = '\0';
    }
    else
        strcpy(t_filetype, "????????"); // this is what the "old" getentries did
    
    OXTSystemFolderEntry t_entry;
    t_entry.name = *t_name;
    t_entry.data_size = p_entry . data_size;
    t_entry.resource_size = p_entry . resource_size;
    t_entry.creation_time = (uint64_t)p_entry . creation_time;
    t_entry.modification_time = (uint64_t)p_entry . modification_time;
    t_entry.access_time = (uint64_t)p_entry . access_time;
    t_entry.backup_time = (uint64_t)p_entry . backup_time;
    t_entry.user_id = p_entry . user_id;
    t_entry.group_id = p_entry . group_id;
    t_entry.permissions = p_entry . mode & 0777;
    t_entry.file_creator = 0;
    t_entry.file_type = t_filetype;
    t_entry.is_folder = p_entry . is_folder;
    
    t_context -> callback(t_context -> context, &t_entry);
}

// OXT-Beyond: Carbon stays for the folders of other volumes than macOS' own (those
// of FAT, or of a server). Part of what it tells of their files is in files beside
// them ("._name"), which no newer call puts together and leaves out of a list.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

#define CATALOG_MAX_ENTRIES 16
static bool OXTS_getentries_for_folder(OXTStringRef p_folder, OXTSystemListFolderEntriesCallback p_callback, void *x_context)
{
    OSStatus t_os_status;
    
    Boolean t_is_folder;
    FSRef t_current_fsref;
    
    OXTAutoStringRefAsUTF8String t_utf8_folder;
    /* UNCHECKED */ t_utf8_folder . Lock(p_folder);
    
    OXTMacListContext t_context = { p_callback, x_context };
    if (OXTMacFolderHasNativeEntries(*t_utf8_folder))
        return OXTMacListFolder(*t_utf8_folder, OXTS_mac_list_entry, &t_context);
    
    // (some folders Carbon knows nothing of, such as /dev)
    t_os_status = FSPathMakeRef((const UInt8 *)*t_utf8_folder, &t_current_fsref, &t_is_folder);
    if (t_os_status != noErr)
        return OXTMacListFolder(*t_utf8_folder, OXTS_mac_list_entry, &t_context);
    if (!t_is_folder)
        return false;
    
    // Create the iterator, pass kFSIterateFlat to iterate over the current subtree only
    FSIterator t_catalog_iterator;
    t_os_status = FSOpenIterator(&t_current_fsref, kFSIterateFlat, &t_catalog_iterator);
    if (t_os_status != noErr)
        return false;
    
    ItemCount t_max_objects, t_actual_objects;
    t_max_objects = CATALOG_MAX_ENTRIES;
    t_actual_objects = 0;
    FSCatalogInfo t_catalog_infos[CATALOG_MAX_ENTRIES];
    HFSUniStr255 t_names[CATALOG_MAX_ENTRIES];
    
    FSCatalogInfoBitmap t_info_bitmap;
    t_info_bitmap = kFSCatInfoAllDates |
    kFSCatInfoPermissions |
    kFSCatInfoUserAccess |
    kFSCatInfoFinderInfo |
    kFSCatInfoDataSizes |
    kFSCatInfoRsrcSizes |
    kFSCatInfoNodeFlags;
    
    OSErr t_oserror;
    do
    {
        t_oserror = FSGetCatalogInfoBulk(t_catalog_iterator, t_max_objects, &t_actual_objects, NULL, t_info_bitmap, t_catalog_infos, NULL, NULL, t_names);
        if (t_oserror != noErr && t_oserror != errFSNoMoreItems)
        {	// clean up and exit
            FSCloseIterator(t_catalog_iterator);
            return false;
        }
        
        for(uint4 t_i = 0; t_i < (uint4)t_actual_objects; t_i++)
        {
            OXTSystemFolderEntry t_entry;
            
            OXTStringRef t_unicode_name;
            bool t_is_entry_folder;
            
            t_is_entry_folder = t_catalog_infos[t_i] . nodeFlags & kFSNodeIsDirectoryMask;
            
            // MW-2008-02-27: [[ Bug 5920 ]] Make sure we convert Finder to POSIX style paths
            for(uint4 i = 0; i < t_names[t_i] . length; ++i)
                if (t_names[t_i] . unicode[i] == '/')
                    t_names[t_i] . unicode[i] = ':';
            
            if (t_names[t_i] . length != 0)
                OXTStringCreateWithChars(t_names[t_i] . unicode, t_names[t_i] . length, t_unicode_name);
            else
                t_unicode_name = (OXTStringRef)OXTValueRetain(kOXTEmptyString);
            
            FSPermissionInfo *t_permissions;
            t_permissions = (FSPermissionInfo *)&(t_catalog_infos[t_i] . permissions);
            
            uint32_t t_creator;
            char t_filetype[9];
            
            t_creator = 0;
            
            if (!t_is_entry_folder)
            {
                FileInfo *t_file_info;
                t_file_info = (FileInfo *) &t_catalog_infos[t_i] . finderInfo;
                uint4 t_file_creator;
                t_file_creator = OXTSwapInt32NetworkToHost(t_file_info -> fileCreator);
                uint4 t_file_type;
                t_file_type = OXTSwapInt32NetworkToHost(t_file_info -> fileType);
                
                if (t_file_info != NULL)
                {
                    memcpy(t_filetype, (char*)&t_file_creator, 4);
                    memcpy(&t_filetype[4], (char *)&t_file_type, 4);
                    t_filetype[8] = '\0';
                }
                else
                    t_filetype[0] = '\0';
            }
            else
                strcpy(t_filetype, "????????"); // this is what the "old" getentries did
            
            CFAbsoluteTime t_creation_time;
            UCConvertUTCDateTimeToCFAbsoluteTime(&t_catalog_infos[t_i] . createDate, &t_creation_time);
            t_creation_time += kCFAbsoluteTimeIntervalSince1970;
            
            CFAbsoluteTime t_modification_time;
            UCConvertUTCDateTimeToCFAbsoluteTime(&t_catalog_infos[t_i] . contentModDate, &t_modification_time);
            t_modification_time += kCFAbsoluteTimeIntervalSince1970;
            
            CFAbsoluteTime t_access_time;
            UCConvertUTCDateTimeToCFAbsoluteTime(&t_catalog_infos[t_i] . accessDate, &t_access_time);
            t_access_time += kCFAbsoluteTimeIntervalSince1970;
            
            CFAbsoluteTime t_backup_time;
            if (t_catalog_infos[t_i] . backupDate . highSeconds == 0 && t_catalog_infos[t_i] . backupDate . lowSeconds == 0 && t_catalog_infos[t_i] . backupDate . fraction == 0)
                t_backup_time = 0;
            else
            {
                UCConvertUTCDateTimeToCFAbsoluteTime(&t_catalog_infos[t_i] . backupDate, &t_backup_time);
                t_backup_time += kCFAbsoluteTimeIntervalSince1970;
            }
            
            t_entry.name = t_unicode_name;
            t_entry.data_size = t_catalog_infos[t_i] . dataLogicalSize;
            t_entry.resource_size = t_catalog_infos[t_i] . rsrcLogicalSize;
            t_entry.creation_time = (uint64_t)t_creation_time;
            t_entry.modification_time = (uint64_t)t_modification_time;
            t_entry.access_time = (uint64_t)t_access_time;
            t_entry.backup_time = (uint64_t)t_backup_time;
            t_entry.user_id = (uint32_t) t_permissions -> userID;
            t_entry.group_id = (uint32_t) t_permissions -> groupID;
            t_entry.permissions = (uint32_t) t_permissions->mode & 0777;
            t_entry.file_creator = t_creator;
            t_entry.file_type = t_filetype;
            t_entry.is_folder = t_catalog_infos[t_i] . nodeFlags & kFSNodeIsDirectoryMask;
            
            p_callback(x_context, &t_entry);
            
            OXTValueRelease(t_unicode_name);
        }
    } while(t_oserror != errFSNoMoreItems);
    
    FSCloseIterator(t_catalog_iterator);
    
    return true;
}

#pragma clang diagnostic pop

struct OXTMacDesktop: public OXTMacProcesses, public OXTMacSystemService
{
	virtual bool Initialize(void)
    {
        IO_stdin = OXTsystem -> OpenFd(0, kOXTOpenFileModeRead);
        IO_stdout = OXTsystem -> OpenFd(1, kOXTOpenFileModeWrite);
        IO_stderr = OXTsystem -> OpenFd(2, kOXTOpenFileModeWrite);
        struct sigaction action;
        memset((char *)&action, 0, sizeof(action));
        action.sa_handler = handle_signal;
        action.sa_flags = SA_RESTART;
        sigaction(SIGHUP, &action, NULL);
        sigaction(SIGINT, &action, NULL);
        sigaction(SIGQUIT, &action, NULL);
        sigaction(SIGIOT, &action, NULL);
        sigaction(SIGPIPE, &action, NULL);
        sigaction(SIGALRM, &action, NULL);
#ifndef _MAC_SERVER
        // Before the handler, so that no TERM is handled the old way once
        // the source exists (the handler then leaves TERM to it)
        watch_term_signal();
#endif
        sigaction(SIGTERM, &action, NULL);
        sigaction(SIGUSR1, &action, NULL);
        sigaction(SIGUSR2, &action, NULL);
        sigaction(SIGFPE, &action, NULL);
        action.sa_flags |= SA_NOCLDSTOP;
        sigaction(SIGCHLD, &action, NULL);
        
        // MW-2009-01-29: [[ Bug 6410 ]] Make sure we cause the handlers to be reset to
        //   the OS default so CrashReporter will kick in.
        action.sa_flags = SA_RESETHAND;
        sigaction(SIGSEGV, &action, NULL);
        sigaction(SIGILL, &action, NULL);
        sigaction(SIGBUS, &action, NULL);
        
        OXTExecContext ctxt(nil, nil, nil);
        OXTFilesSetShellCommand(ctxt, OXTSTR("/bin/sh"));
        
#ifndef _MAC_SERVER
        // MW-2010-05-11: Make sure if stdin is not a tty, then we set non-blocking.
        //   Without this you can't poll read when a slave process.
        if (!IsInteractiveConsole(0))
            OXTS_mac_nodelay(0);
        
		// Internally, LiveCode assumes sorting orders etc are those of en_US.
		// Additionally, the "native" string encoding for Mac is MacRoman
		// (even though the BSD components of the system are likely UTF-8).
		const char *t_internal_locale = "en_US";
		setlocale(LC_ALL, "");
		setlocale(LC_CTYPE, t_internal_locale);
		setlocale(LC_COLLATE, t_internal_locale);
		// Numbers are always written and read with a ".", but LANG (set
		// when the engine is started from a terminal) can ask for a ",":
		// strtod() would then read "1.5" as 1.
		setlocale(LC_NUMERIC, "C");
        
        _CurrentRuneLocale->__runetype[202] = _CurrentRuneLocale->__runetype[201];
        
        OXTMacReadOSVersion();
		
        OXTAutoStringRef dptr; // Check to see if this can ever happen anymore - if not, remove
        if (!GetCurrentFolder(&dptr))
			dptr = kOXTEmptyString;
        if (OXTStringGetLength(*dptr) <= 1)
        {
            // The current directory is the root dir, which normally indicates
            // that the application was launched through Finder. Get the path to
            // the main app bundle and use it as the current directory instead.
            CFBundleRef t_main_bundle = CFBundleGetMainBundle();
            
            // Get the path to the bundle
            CFURLRef t_bundle_url = CFBundleCopyBundleURL(t_main_bundle);
            CFStringRef t_fs_path = CFURLCopyFileSystemPath(t_bundle_url, kCFURLPOSIXPathStyle);
            
            // Change the current folder
            OXTAutoStringRef t_path;
            if (OXTStringCreateWithCFStringRef(t_fs_path, &t_path))
                /* UNCHECKED */ SetCurrentFolder(*t_path);
            
            CFRelease(t_bundle_url);
            CFRelease(t_fs_path);
        }
        
        OXTS_reset_time();
        // END HERE
        
        // MW-2005-04-04: [[CoreImage]] Load in CoreImage extension
        extern void OXTCoreImageRegister(void);
        OXTCoreImageRegister();
        
        // END HERE
		
        if (OXTStartupHasUI())
        {
            setlinebuf(stdout);
            setlinebuf(stderr);
        }
#endif // _MAC_SERVER

        return true;
    }
    
	virtual void Finalize(void)
    {
#ifndef _MAC_SERVER
        uint2 i;
        
        // Move To OXTScreenDC
        // MW-2005-04-04: [[CoreImage]] Unload CoreImage extension
        extern void OXTCoreImageUnregister(void);
        OXTCoreImageUnregister();
        // End
        
        for (i = 0; i < 32; i++)
            if (unicodeconvertors[i])
                DisposeUnicodeToTextInfo(&unicodeconvertors[i]);
        if (texttounicodeconvertor)
            DisposeTextToUnicodeInfo(texttounicodeconvertor);
        
        for (i = 0; i< osancomponents; i++)
        {
            OXTValueRelease(osacomponents[i].compname);
        }
        OXTMemoryDeleteArray(osacomponents);
#endif
        // End
    }
	
    virtual OXTServiceInterface *QueryService(OXTServiceType p_type)
    {
        if (p_type == kOXTServiceTypeMacSystem)
            return (OXTMacSystemServiceInterface *)this;
        return nil;
    }
    
	virtual void Debug(OXTStringRef p_string)
    {
		CFStringRef t_string;
		if (OXTStringConvertToCFStringRef(p_string, t_string))
        {
			NSLog(CFSTR("%@"), t_string);
            CFRelease(t_string);
        }
    }
	
	virtual real64_t GetCurrentTime(void)
    {
        struct timezone tz;
        struct timeval tv;
        
        gettimeofday(&tv, &tz);
        return tv.tv_sec + (real8)tv.tv_usec / 1000000.0;
    }
    
    virtual void ResetTime(void)
    {
        // Nothing
    }
    
	virtual bool GetVersion(OXTStringRef& r_version)
    {
        // Fix for systemversion bug: Gestalt is deprecated
        char t_version_str[256];
        if (OXTMacGetProductVersion(t_version_str, sizeof(t_version_str)))
            return OXTStringCreateWithCString(t_version_str, r_version);
        
        // Should not reach here, but return empty string if both methods fail
        return OXTStringCreateWithCString("", r_version);
    }
	virtual bool GetMachine(OXTStringRef& r_string)
    {
		// PM-2015-07-21: [[ Bug 15623 ]] machine() returns "unknown" in OSX because of Gestalt being deprecated
		size_t t_len = 0;
		sysctlbyname("hw.model", NULL, &t_len, NULL, 0);

		if (t_len)
		{
			char *t_model = new (nothrow) char[t_len];
			if (nil == t_model)
				return false;
			sysctlbyname("hw.model", t_model, &t_len, NULL, 0);

			if (!OXTStringCreateWithCStringAndRelease(t_model, r_string))
			{
				free(t_model);
				return false;
			}
			return true;
		}

		return OXTStringCopy(OXTNameGetString(OXTN_unknown), r_string); //in case model name can't be read
    }

    virtual bool GetAddress(OXTStringRef& r_address)
    {
        static struct utsname u;
        uname(&u);
        return OXTStringFormat(r_address, "%s:%@", u.nodename, OXTStartupGetEnginePath());
    }
    
	virtual uint32_t GetProcessId(void)
    {
        return getpid();
    }
	
	virtual void Alarm(real64_t p_when)
    {
    }
    
	virtual void Sleep(real64_t p_duration)
    {
        // OXT-Beyond: parts of a second too (Delay had whole ones from here, so
        // that a wait of less than one was none)
        struct timespec t_left;
        t_left.tv_sec = (time_t)p_duration;
        t_left.tv_nsec = (long)((p_duration - (real64_t)t_left.tv_sec) * 1000000000.0);
        while (nanosleep(&t_left, &t_left) != 0 && errno == EINTR)
            ;
    }
	
	virtual Boolean CreateFolder(OXTStringRef p_path)
    {
        OXTAutoStringRefAsUTF8String t_path;
        if (!t_path.Lock(p_path))
            return False;
        
        if (mkdir(*t_path, 0777) != 0)
            return False;
            
        return True;
    }
    
	virtual Boolean DeleteFolder(OXTStringRef p_path)
    {
        OXTAutoStringRefAsUTF8String t_path;
        if (!t_path.Lock(p_path))
            return False;
        
        if (rmdir(*t_path) != 0)
            return False;
        
        return True;
    }
    
//    /* LEGACY */
//    virtual bool DeleteFile(const char *p_path)
//    {
//        char *newpath = path2utf(OXTS_resolvepath(p_path));
//        Boolean done = remove(newpath) == 0;
//        delete newpath;
//        return done;
//    }
	
	virtual Boolean DeleteFile(OXTStringRef p_path)
    {
        OXTAutoStringRefAsUTF8String t_path;
        if (!t_path.Lock(p_path))
            return False;
        
        if (remove(*t_path) != 0)
            return False;
        
        return True;
    }
	
	// OXT-Beyond: the Finder's Move to Trash and reveal (mac-core.mm; from
	// HyperXTalk, #538 and #539). Not in the server engine, which has no
	// Finder to ask
	virtual bool MoveToTrash(OXTStringRef p_native_path)
	{
#ifndef _SERVER
		extern bool OXTMacPlatformMoveToTrash(OXTStringRef p_path);
		return OXTMacPlatformMoveToTrash(p_native_path);
#else
		return false;
#endif
	}

	virtual bool RevealInFileManager(OXTStringRef p_native_path)
	{
#ifndef _SERVER
		extern bool OXTMacPlatformRevealInFinder(OXTStringRef p_path);
		return OXTMacPlatformRevealInFinder(p_native_path);
#else
		return false;
#endif
	}

	virtual Boolean RenameFileOrFolder(OXTStringRef p_old_name, OXTStringRef p_new_name)
    {
        OXTAutoStringRefAsUTF8String t_old_name, t_new_name;
        
        if (!t_old_name.Lock(p_old_name) || !t_new_name.Lock(p_new_name))
            return False;
        
        if (rename(*t_old_name, *t_new_name) != 0)
            return False;
        
        return True;
    }
	
    // MW-2007-07-16: [[ Bug 5214 ]] Use rename instead of FSExchangeObjects since
    //   the latter isn't supported on all FS's.
    // MW-2007-12-12: [[ Bug 5674 ]] Unfortunately, just renaming the current stack
    //   causes all Finder meta-data to be lost, so what we will do is first try
    //   to FSExchangeObjects and if that fails, do a rename.
    // OXT-Beyond: only HFS+ can exchange, and OXTMacBackupFile does it there.
	virtual Boolean BackupFile(OXTStringRef p_old_name, OXTStringRef p_new_name)
    {
        OXTAutoStringRefAsUTF8String t_old_path, t_new_path;
        if (OXTS_mac_lock_path(p_old_name, t_old_path) && OXTS_mac_lock_path(p_new_name, t_new_path))
        {
            char t_type[4], t_creator[4];
            OXTS_mac_get_filetype(t_type, t_creator);
            if (OXTMacBackupFile(*t_old_path, *t_new_path, t_type, t_creator))
                return True;
            
            // (an empty folder of that name does not stop a save)
            rmdir(*t_new_path);
        }
        
        return RenameFileOrFolder(p_old_name, p_new_name);
    }
    
	virtual Boolean UnbackupFile(OXTStringRef p_old_name, OXTStringRef p_new_name)
    {
        OXTAutoStringRefAsUTF8String t_old_path, t_new_path;
        if (OXTS_mac_lock_path(p_old_name, t_old_path) && OXTS_mac_lock_path(p_new_name, t_new_path) &&
                OXTMacUnbackupFile(*t_old_path, *t_new_path))
            return True;
        
        return RenameFileOrFolder(p_old_name, p_new_name);
    }
	
	virtual Boolean CreateAlias(OXTStringRef p_target, OXTStringRef p_alias)
    {
        OXTAutoStringRefAsUTF8String t_target, t_alias;
        return OXTS_mac_lock_path(p_target, t_target) &&
            OXTS_mac_lock_path(p_alias, t_alias) &&
            OXTMacCreateAlias(*t_target, *t_alias);
    }
    
	// NOTE: 'ResolveAlias' returns a standard (not native) path.
	virtual Boolean ResolveAlias(OXTStringRef p_target, OXTStringRef& r_resolved_path)
    {
        OXTAutoStringRefAsUTF8String t_alias;
        struct stat t_info;
        if (!OXTS_mac_lock_path(p_target, t_alias) || stat(*t_alias, &t_info) != 0)
        {
            OXTScriptResultSet("file not found");
            return False;
        }
        
        char t_path[PATH_MAX];
        if (!OXTMacResolveAlias(*t_alias, t_path))
        {
            OXTScriptResultSet("can't get alias");
            return False;
        }
        
        if (!OXTStringCreateWithBytes((const byte_t *)t_path, strlen(t_path), kOXTStringEncodingUTF8, false, r_resolved_path))
        {
            OXTScriptResultSet("can't get alias path");
            return False;
        }
        
        return True;
    }
	
	virtual bool GetCurrentFolder(OXTStringRef& r_path)
    {
		char *t_cwd_sys;
		errno = 0;
		t_cwd_sys = getcwd (NULL, 0);
		
		if (NULL == t_cwd_sys)
		{
			// TODO: Report errno appropriately.
			return false;
		}
		
		if (!OXTStringCreateWithBytesAndRelease((byte_t*)t_cwd_sys, strlen(t_cwd_sys), kOXTStringEncodingUTF8, false, r_path))
		{
			free(t_cwd_sys);
            return false;
		}
		
        return true;
    }
    
    // MW-2006-04-07: Bug 3201 - OXTS_resolvepath returns NULL if unable to find a ~<username> folder.
	virtual Boolean SetCurrentFolder(OXTStringRef p_path)
    {
        OXTAutoStringRefAsUTF8String t_utf8_string;
        if (!t_utf8_string.Lock(p_path))
            return False;
        
        if (chdir(*t_utf8_string) != 0)
            return False;
        
        return True;
    }
	
	// NOTE: 'GetStandardFolder' returns a standard (not native) path.
	virtual Boolean GetStandardFolder(OXTNameRef p_type, OXTStringRef& r_folder)
    {
        uint32_t t_mac_folder = 0;
        OSType t_domain = kOXTMacFolderOnAppropriateDisk;
        bool t_found_folder = false;
        
        
        // SN-2014-08-08: [[ Bug 13026 ]] Fix ported from 6.7
        if (OXTNameIsEqualToCaseless(p_type, OXTN_engine)
                // SN-2015-04-20: [[ Bug 14295 ]] If we are here, we are a standalone
                // so the resources folder is the redirected engine folder
                || OXTNameIsEqualToCaseless(p_type, OXTN_resources))
        {
            OXTAutoStringRef t_engine_folder;
            uindex_t t_last_slash;
            
            if (!OXTStringLastIndexOfChar(OXTStartupGetEnginePath(), '/', UINDEX_MAX, kOXTStringOptionCompareExact, t_last_slash))
                t_last_slash = OXTStringGetLength(OXTStartupGetEnginePath());

            if (!OXTStringCopySubstring(OXTStartupGetEnginePath(), OXTRangeMake(0, t_last_slash), &t_engine_folder))
                return False;

            if (OXTNameIsEqualToCaseless(p_type, OXTN_resources))
            {
                if (!OXTS_apply_redirect(*t_engine_folder, false, r_folder))
                    return False;
            }
            else
                r_folder = OXTValueRetain(*t_engine_folder);

            return True;
        }
        
        if (OXTS_mac_specialfolder_to_mac_folder(OXTNameGetString(p_type), t_mac_folder, t_domain))
            t_found_folder = true;
        // OXT-Beyond: the user's downloads folder, as on the web, Linux and
        // Windows. It was empty ("down", its folder type, gave it).
        else if (OXTStringIsEqualToCString(OXTNameGetString(p_type), "downloads",
                                          kOXTStringOptionCompareCaseless))
        {
            t_mac_folder = 'down';
            t_domain = kOXTMacFolderInUserDomain;
            t_found_folder = true;
        }
        else if (OXTStringGetLength(OXTNameGetString(p_type)) == 4 &&
                 OXTStringIsNative(OXTNameGetString(p_type)))
        {
            t_mac_folder = OXTSwapInt32NetworkToHost(*((uint32_t*)OXTStringGetNativeCharPtr(OXTNameGetString(p_type))));
            t_domain = kOXTMacFolderOnAppropriateDisk;
            t_found_folder = true;
        }
        
        // (empty when there is no such folder)
        if (!t_found_folder ||
                !OXTS_mac_find_folder(t_domain, t_mac_folder, t_domain == kOXTMacFolderInUserDomain, r_folder))
            r_folder = OXTValueRetain(kOXTEmptyString);
        
        return True;
    }
	
	virtual Boolean FileExists(OXTStringRef p_path)
    {
        if (OXTStringGetLength(p_path) == 0)
            return False;
        
        // SN-2015-01-05: [[ Bug 14043 ]] Apply the fix to OXTS_exists
        OXTAutoStringRef t_redirected;
        if (!OXTS_apply_redirect(p_path, true, &t_redirected))
            t_redirected = p_path;
        
        OXTAutoStringRefAsUTF8String t_utf8_path;
        if (!t_utf8_path.Lock(*t_redirected))
            return False;
        
        bool t_found;
        struct stat buf;
        t_found = stat(*t_utf8_path, (struct stat *)&buf) == 0;
        if (t_found)
            t_found = !S_ISDIR(buf.st_mode);
        
        if (!t_found)
            return False;
        
        return True;
    }
    
	virtual Boolean FolderExists(OXTStringRef p_path)
    {
        if (OXTStringGetLength(p_path) == 0)
            return False;
        
        OXTAutoStringRefAsUTF8String t_utf8_path;
        if (!t_utf8_path.Lock(p_path))
            return False;
        
        bool t_found;
        struct stat buf;
        t_found = stat(*t_utf8_path, (struct stat *)&buf) == 0;
        if (t_found)
            t_found = S_ISDIR(buf.st_mode);
        
        if (!t_found)
            return False;
        
        return True;
    }
    
	virtual Boolean FileNotAccessible(OXTStringRef p_path)
    {
        return False;
    }
	
	virtual Boolean ChangePermissions(OXTStringRef p_path, uint2 p_mask)
    {
        return True;
    }
    
	virtual uint2 UMask(uint2 p_mask)
    {
        return umask(p_mask);
    }
	
	// NOTE: 'GetTemporaryFileName' returns a standard (not native) path.
	virtual bool GetTemporaryFileName(OXTStringRef& r_tmp_name)
    {
        bool t_success;
        OXTAutoStringRef t_temp_file_auto;
        char* t_temp_file_chars;
        
        t_temp_file_chars = nil;        
        
        OXTAutoStringRef t_path;
        t_success = OXTS_mac_find_folder(kOXTMacFolderOnSystemDisk, 'temp', true, &t_path);
        
        if (t_success)
        {
            int t_fd;
            
            if (t_success)
                t_success = OXTStringFormat(&t_temp_file_auto, "%@/tmp.%d.XXXXXXXX", *t_path, getpid());
            
            if (t_success)
            {
                OXTAutoMallocPointer<char> temp;
                /* UNCHECKED */ OXTStringConvertToCString(*t_temp_file_auto, &temp);
                t_success = OXTMemoryAllocateCopy(*temp, strlen(*temp) + 1, t_temp_file_chars);
                
            }
            
            if (t_success)
            {
                t_fd = mkstemp(t_temp_file_chars);
                t_success = t_fd != -1;
            }
            
            if (t_success)
            {
                close(t_fd);
                t_success = unlink(t_temp_file_chars) == 0;
            }
        }
        
        if (t_success)
            t_success = OXTStringCreateWithCString(t_temp_file_chars, r_tmp_name);
        
        if (!t_success)
            r_tmp_name = OXTValueRetain(kOXTEmptyString);
        
        OXTMemoryDeallocate(t_temp_file_chars);
        
        return t_success;
    }
    
#define CATALOG_MAX_ENTRIES 16
	virtual bool ListFolderEntries(OXTStringRef p_folder, OXTSystemListFolderEntriesCallback p_callback, void *x_context)
    {
        
        OXTAutoStringRef t_path, t_redirect;
        bool t_success;
        t_success = true;
		if (p_folder == nil)
			OXTS_getcurdir(&t_path);
		else
			&t_path = OXTValueRetain (p_folder);
        // MW-2014-09-17: [[ Bug 13455 ]] First list in the usual path.
        t_success = OXTS_getentries_for_folder(*t_path, p_callback, x_context);
        
        bool *t_files = (bool *)x_context;
        // MW-2014-09-17: [[ Bug 13455 ]] If we are fetching files, and the path is inside MacOS, then
        //   merge the list with files from the corresponding path in Resources/_MacOS.
        // NOTE: the overall operation should still succeed if the redirect doesn't exist
        if (t_success && *t_files &&
            OXTS_apply_redirect(*t_path, false, &t_redirect))
            t_success = OXTS_getentries_for_folder(*t_redirect, p_callback, x_context) || t_success;
        
        return t_success;
    }
    
    virtual bool DescribeFolderEntry(OXTStringRef p_name, const OXTSystemFolderEntry& p_entry, OXTStringRef& r_details)
    {
        return OXTStringFormat(r_details,
                              "%@,%lld,%lld,%llu,%llu,%llu,%llu,%d,%d,%03o,%.8s",
                              p_name,
                              p_entry . data_size,
                              p_entry . resource_size,
                              (unsigned long long)p_entry . creation_time,
                              (unsigned long long)p_entry . modification_time,
                              (unsigned long long)p_entry . access_time,
                              (unsigned long long)p_entry . backup_time,
                              p_entry . user_id,
                              p_entry . group_id,
                              p_entry . permissions,
                              p_entry . file_type);
    }
    
    virtual real8 GetFreeDiskSpace()
    {
        return OXTMacGetFreeSpace();
    }
    
    virtual Boolean GetDevices(OXTStringRef& r_devices)
    {
        OXTAutoListRef t_list;
        io_iterator_t SerialPortIterator = 0;
        io_object_t thePort;
        if (FindSerialPortDevices(&SerialPortIterator) != KERN_SUCCESS)
        {
            char buffer[6 + I2L];
            snprintf(buffer, sizeof(buffer), "error %d", errno);
            OXTScriptResultSet(buffer);
            return false;
        }
        if (!OXTListCreateMutable('\n', &t_list))
            return false;
        
        bool t_success = true;
        if (SerialPortIterator != 0)
        {
            while (t_success && (thePort = IOIteratorNext(SerialPortIterator)) != 0)
            {
                char ioresultbuffer[256];
                
                OXTAutoListRef t_result_list;
                OXTAutoStringRef t_result_string;
                
                t_success = OXTListCreateMutable(',', &t_result_list);
                
                if (t_success)
                {
                    getIOKitProp(thePort, kIOTTYDeviceKey, ioresultbuffer, sizeof(ioresultbuffer));
                    t_success = OXTListAppendCString(*t_result_list, ioresultbuffer);//name
                }
                if (t_success)
                {
                    getIOKitProp(thePort, kIODialinDeviceKey, ioresultbuffer, sizeof(ioresultbuffer));
                    t_success = OXTListAppendCString(*t_result_list, ioresultbuffer);//TTY file
                }
                if (t_success)
                {
                    getIOKitProp(thePort, kIOCalloutDeviceKey, ioresultbuffer, sizeof(ioresultbuffer));
                    t_success = OXTListAppendCString(*t_result_list, ioresultbuffer);//TTY file
                }
                
                if (t_success)
                    t_success = OXTListCopyAsString(*t_result_list, &t_result_string);
                
                if (t_success)
                    t_success = OXTListAppend(*t_list, *t_result_string);
                
                IOObjectRelease(thePort);
            }
            IOObjectRelease(SerialPortIterator);
        }
        
        if (t_success && OXTListCopyAsString(*t_list, r_devices))
            return True;
        
        return False;
    }
    
    struct DriveList
    {
        OXTAutoListRef list;
        bool success;
    };
    
    static void AddDrive(void *p_context, CFStringRef p_name)
    {
        DriveList *t_drives;
        t_drives = (DriveList *)p_context;
        
        OXTAutoStringRef t_name;
        t_drives -> success = t_drives -> success &&
            OXTStringCreateWithCFStringRef(p_name, &t_name) &&
            OXTListAppend(*t_drives -> list, *t_name);
    }
    
    virtual Boolean GetDrives(OXTStringRef& r_drives)
    {
        DriveList t_drives;
        t_drives . success = OXTListCreateMutable('\n', &t_drives . list);
        
        if (!t_drives . success ||
                !OXTMacListVolumes(AddDrive, &t_drives) ||
                !t_drives . success)
            return false;
        
        return OXTListCopyAsString(*t_drives . list, r_drives) ? True : False;
    }

	bool PathToNative(OXTStringRef p_path, OXTStringRef& r_native)
	{
        return OXTStringCopy(p_path, r_native);
	}
	
	bool PathFromNative(OXTStringRef p_native, OXTStringRef& r_path)
	{
        return OXTStringCopy(p_native, r_path);
	}
    
	virtual bool ResolvePath(OXTStringRef p_path, OXTStringRef& r_resolved_path)
    {
        if (OXTStringGetLength(p_path) == 0)
            return GetCurrentFolder(r_resolved_path);
        
        OXTAutoStringRef t_tilde_path;
        if (OXTStringGetCharAtIndex(p_path, 0) == '~')
        {
            uindex_t t_user_end;
            if (!OXTStringFirstIndexOfChar(p_path, '/', 0, kOXTStringOptionCompareExact, t_user_end))
                t_user_end = OXTStringGetLength(p_path);
            
            // Prepend the home folder: for "~" alone $HOME, as a shell does
            // (it need not be the user's entry in the password database, for
            // example when a launcher or a script sets it), and for "~name"
            // that user's. Both are UTF-8 (they were appended as native
            // chars, which garbled a home folder with non-ASCII letters).
            const char *t_home = NULL;
            if (t_user_end == 1)
            {
                t_home = getenv("HOME");
                if (t_home == NULL || *t_home == '\0')
                {
                    struct passwd *t_password = getpwuid(getuid());
                    t_home = t_password != NULL ? t_password->pw_dir : NULL;
                }
            }
            else
            {
                OXTAutoStringRef t_username;
                if (!OXTStringCopySubstring(p_path, OXTRangeMakeMinMax(1, t_user_end), &t_username))
                    return false;
                OXTAutoStringRefAsUTF8String t_utf8_username;
                /* UNCHECKED */ t_utf8_username . Lock(*t_username);
                struct passwd *t_password = getpwnam(*t_utf8_username);
                t_home = t_password != NULL ? t_password->pw_dir : NULL;
            }

            OXTAutoStringRef t_home_path;
            if (t_home != NULL)
                /* UNCHECKED */ OXTStringCreateWithBytes((const byte_t *)t_home, strlen(t_home), kOXTStringEncodingUTF8, false, &t_home_path);

            if (*t_home_path != nil)
            {
                if (!OXTStringCreateMutable(0, &t_tilde_path) ||
                    !OXTStringAppend(*t_tilde_path, *t_home_path) ||
                    !OXTStringAppendSubstring(*t_tilde_path, p_path, OXTRangeMakeMinMax(t_user_end, OXTStringGetLength(p_path))))
                    return false;
            }
            else
                t_tilde_path = p_path;
        }
        else
            t_tilde_path = p_path;
        
        OXTAutoStringRef t_fullpath;
        if (OXTStringGetCharAtIndex(*t_tilde_path, 0) != '/')
        {
            OXTAutoStringRef t_folder;
            if (!GetCurrentFolder(&t_folder))
				t_folder = kOXTEmptyString;
            
            if (!OXTStringMutableCopy(*t_folder, &t_fullpath) ||
                !OXTStringAppendChar(*t_fullpath, '/') ||
                !OXTStringAppend(*t_fullpath, *t_tilde_path))
                return false;
        }
        else
            t_fullpath = *t_tilde_path;
        
        if (!OXTS_mac_is_link(*t_fullpath))
            return OXTStringCopy(*t_fullpath, r_resolved_path);
        
        // SN-2015-06-08: [[ Bug 15432 ]] Use realpath to solve the symlink
        OXTAutoStringRefAsUTF8String t_utf8_path;
        bool t_success;
        t_success = true;

        if (t_success)
            t_success = t_utf8_path . Lock(*t_fullpath);

        char *t_resolved_path;

        t_resolved_path = realpath(*t_utf8_path, NULL);

        // If the does not exist, then realpath will fail: we want to
        // return something though, so we keep the input path (as it
        // is done for desktop).
        // OXT-Beyond: which was not done here. What was put into a url
        // through a link that points nowhere was lost, and the result said
        // nothing of it; now the system makes the file, as on Linux.
        if (t_resolved_path != NULL)
            t_success = OXTStringCreateWithBytes((const byte_t*)t_resolved_path, strlen(t_resolved_path), kOXTStringEncodingUTF8, false, r_resolved_path);
        else
            t_success = OXTStringCopy(*t_fullpath, r_resolved_path);

        OXTMemoryDelete(t_resolved_path);

        return t_success;
    }
	
    virtual IO_handle DeployOpen(OXTStringRef p_path, intenum_t p_mode)
    {
        if (p_mode != kOXTOpenFileModeCreate)
            return OpenFile(p_path, p_mode, False);
        
        FILE *fptr;
        IO_handle t_handle;
        t_handle = NULL;
        
        OXTAutoStringRefAsUTF8String t_path_utf;
        if (!t_path_utf.Lock(p_path))
            return NULL;
        
        fptr = fopen(*t_path_utf, IO_CREATE_MODE);

        if (fptr != nil)
            t_handle = new (nothrow) OXTStdioFileHandle(fptr);
        
        return t_handle;
    }
    
	virtual IO_handle OpenFile(OXTStringRef p_path, intenum_t p_mode, Boolean p_map)
    {
		FILE *fptr;
        IO_handle t_handle;
        t_handle = NULL;
		//opening regular files
		//set the file type and it's creator. These are 2 global variables
        
        OXTAutoStringRef t_redirected;
        if (p_mode != kOXTOpenFileModeRead || !OXTS_apply_redirect(p_path, true, &t_redirected))
            t_redirected = p_path;
        
        
        OXTAutoStringRefAsUTF8String t_path_utf;
        if (!t_path_utf.Lock(*t_redirected))
            return NULL;
        
        //////////
        // Copied from Linuxdesktop::OpenFile.
        // Using a memory mapped file now also possible for Mac
        if (p_map && OXTStartupMapsFiles() && p_mode == kOXTOpenFileModeRead)
        {
            int t_fd = open(*t_path_utf, O_RDONLY);
            struct stat t_buf;
            if (t_fd != -1 && !fstat(t_fd, &t_buf))
            {
				// The length of a file could be > 32-bit, so we have to check that
				// the file size fits into a 32-bit integer as that is what mmap expects.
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
        //
        //////////
        
        fptr = fopen(*t_path_utf, IO_READ_MODE);
        
        Boolean created = True;
        
        if (fptr != NULL)
        {
            created = False;
            if (p_mode != kOXTOpenFileModeRead)
            {
                fclose(fptr);
                fptr = NULL;
            }
        }
        
        if (fptr == NULL)
        {
            switch(p_mode)
            {
                case kOXTOpenFileModeRead:
                    fptr = fopen(*t_path_utf, IO_READ_MODE);
                    break;
                case kOXTOpenFileModeUpdate:
                    fptr = fopen(*t_path_utf, IO_UPDATE_MODE);
                    break;
                case kOXTOpenFileModeAppend:
                    fptr = fopen(*t_path_utf, IO_APPEND_MODE);
                    break;
                case kOXTOpenFileModeWrite:
                    fptr = fopen(*t_path_utf, IO_WRITE_MODE);
                    break;
                default:
                    fptr = NULL;
            }
        }
        
        if (fptr == NULL && p_mode != kOXTOpenFileModeRead)
            fptr = fopen(*t_path_utf, IO_CREATE_MODE);
        
        if (fptr != NULL && created)
            OXTS_mac_setfiletype(p_path);
        
		if (fptr != NULL)
            t_handle = new (nothrow) OXTStdioFileHandle(fptr);
        
        return t_handle;
    }
    
	virtual IO_handle OpenFd(uint32_t p_fd, intenum_t p_mode)
    {
		FILE *t_stream;
        t_stream = NULL;
        
        switch (p_mode)
        {
            case kOXTOpenFileModeAppend:
                t_stream = fdopen(p_fd, IO_APPEND_MODE);
                break;
            case kOXTOpenFileModeRead:
                t_stream = fdopen(p_fd, IO_READ_MODE);
                break;
            case kOXTOpenFileModeUpdate:
                t_stream = fdopen(p_fd, IO_UPDATE_MODE);
                break;
            case kOXTOpenFileModeWrite:
                t_stream = fdopen(p_fd, IO_WRITE_MODE);
                break;
            default:
                break;
        }
        
		if (t_stream == NULL)
			return NULL;
		
		// MH-2007-05-17: [[Bug 3196]] Opening the write pipe to a process should not be buffered.
        if (p_mode == kOXTOpenFileModeWrite)
			setvbuf(t_stream, NULL, _IONBF, 0);
		
		IO_handle t_handle;
		t_handle = new (nothrow) OXTStdioFileHandle(t_stream);
		
		return t_handle;
    }
    
	virtual IO_handle OpenDevice(OXTStringRef p_path, intenum_t p_mode)
    {
		FILE *fptr;
        
        IO_handle t_handle;
        t_handle = NULL;
		//opening regular files
		//set the file type and it's creator. These are 2 global variables
        
        OXTAutoStringRefAsUTF8String t_path_utf;
        if (!t_path_utf.Lock(p_path))
            return NULL;
        
        // SN-2014-05-02 [[ Bug 12246 ]] Enable an opening mode different from IO_READ...
        switch (p_mode)
        {
            case kOXTOpenFileModeAppend:
                fptr = fopen(*t_path_utf, IO_APPEND_MODE);
                break;
            case kOXTOpenFileModeRead:
                fptr = fopen(*t_path_utf, IO_READ_MODE);
                break;
            case kOXTOpenFileModeUpdate:
                fptr = fopen(*t_path_utf, IO_UPDATE_MODE);
                break;
            case kOXTOpenFileModeWrite:
                fptr = fopen(*t_path_utf, IO_WRITE_MODE);
                break;
            default:
                fptr = NULL;
                break;
        }
        
		if (fptr != NULL)
        {
            setbuf(fptr, nullptr);
            int val;
            int t_serial_in;
            
            t_serial_in = fileno(fptr);
            val = fcntl(t_serial_in, F_GETFL);
            val |= O_NONBLOCK |  O_NOCTTY;
            fcntl(t_serial_in, F_SETFL, val);
            // If the port can't be set up as asked, the open fails.
            if (!configureSerialPort(t_serial_in))
            {
                fclose(fptr);
                return NULL;
            }
            
            // SN-2014-05-02 [[ Bug 12246 ]] Serial I/O fails on write
            // The serial port number is never used in the 6.X engine... and switching to an STDIO file
            // is enough to have the serial devices working perfectly.
            t_handle = new (nothrow) OXTStdioFileHandle(fptr, true);
        }
        
        return t_handle;
    }
	
	virtual bool LongFilePath(OXTStringRef p_path, OXTStringRef& r_long_path)
    {
        return OXTStringCopy(p_path, r_long_path);
    }
    
	virtual bool ShortFilePath(OXTStringRef p_path, OXTStringRef& r_short_path)
    {
        return OXTStringCopy(p_path, r_short_path);
    }
    
	virtual uint32_t TextConvert(const void *p_string, uint32_t p_string_length, void *r_buffer, uint32_t p_buffer_length, uint32_t p_from_charset, uint32_t p_to_charset)
    {
        uint32_t t_return_size;
        t_return_size = 0;
        if (p_from_charset == LCH_UNICODE) // Unicode to multibyte
        {
//            TextConvert(const void *p_string, uint32_t p_string_length, void *r_buffer, uint32_t p_buffer_length, uint32_t p_from_charset, uint32_t p_to_charset)
            //            (const char *s, uint4 len, char *d, uint4 destbufferlength, uint4 &destlen, uint1 charset)
            char* t_dest_ptr = (char*) r_buffer;
            char* t_src_ptr = (char*)p_string;
            ScriptCode fscript = OXTS_charsettolangid(p_to_charset);
            //we cache unicode convertors for speed
            if (!p_buffer_length)
            {
                if (p_to_charset)
                    t_return_size = p_string_length << 1;
                else
                    t_return_size = p_string_length >> 1;
                return t_return_size;
            }
            if (unicodeconvertors[fscript] == NULL)
            {
                TextEncoding scriptEncoding;
                UpgradeScriptInfoToTextEncoding(fscript, kTextLanguageDontCare,
                                                kTextRegionDontCare, NULL,
                                                &scriptEncoding);
                CreateUnicodeToTextInfoByEncoding(scriptEncoding,
                                                  &unicodeconvertors[fscript]);
            }
            ByteCount processedbytes, outlength;
            t_return_size = 0;
            
            // MW-2008-06-12: [[ Bug 6313 ]] Loop through all input characters, replacing unknown
            //   ones with ? - this mimics Windows behaviour.
            // MW-2008-06-12: Make sure we loop until we have no pairs of bytes left otherwise
            //   we go into an infinite loop when doing things like uniDecode("abc")
            // OXT-Beyond: each piece goes after the one before it, as long as there is room. (What
            // came after a character that the encoding does not have went over the beginning.)
            while(p_string_length > 1 && t_return_size < p_buffer_length)
            {
                processedbytes = outlength = 0;
                ConvertFromUnicodeToText(unicodeconvertors[fscript], p_string_length, (UniChar *)t_src_ptr,
                                         kUnicodeLooseMappingsMask
                                         | kUnicodeStringUnterminatedBit
                                         | kUnicodeUseFallbacksBit, 0, NULL, 0, NULL,
                                         p_buffer_length - t_return_size, &processedbytes,
                                         &outlength, (LogicalAddress)t_dest_ptr);
                if (processedbytes == 0)
                {
                    *t_dest_ptr = '?';
                    processedbytes = 2;
                    outlength = 1;
                }
                
                p_string_length -= processedbytes;
                t_return_size += outlength;
                t_src_ptr += processedbytes;
                t_dest_ptr += outlength;
            }
        }
        else if (p_to_charset == LCH_UNICODE) // Multibyte to unicode
        {
//            (const char *s, uint4 len, char *d, uint4 destbufferlength, uint4 &destlen, uint1 charset)
            // MW-2012-06-14: [[ Bug ]] If used for charset 0 before any other, causes a crash.
            static uint32_t oldcharset = UINT32_MAX;
            if (!p_buffer_length)
            {
                return p_string_length << 1;
            }
            if (p_from_charset != oldcharset)
            {
                if (texttounicodeconvertor)
                    DisposeTextToUnicodeInfo(texttounicodeconvertor);
                texttounicodeconvertor = NULL;
                ScriptCode fscript = OXTS_charsettolangid(p_from_charset);
                TextEncoding scriptEncoding;
                UpgradeScriptInfoToTextEncoding(fscript, kTextLanguageDontCare,
                                                kTextRegionDontCare, NULL,
                                                &scriptEncoding);
                texttounicodeconvertor = &texttounicodeinfo;
                CreateTextToUnicodeInfoByEncoding(scriptEncoding, texttounicodeconvertor);
            }
            ByteCount processedbytes, outlength;
            ConvertFromTextToUnicode(*texttounicodeconvertor, p_string_length, (LogicalAddress) p_string,
                                     kUnicodeLooseMappingsMask
                                     | kUnicodeUseFallbacksMask, 0, NULL, 0, NULL,
                                     p_buffer_length, &processedbytes,
                                     &outlength, (UniChar *)r_buffer);
            t_return_size = outlength;
            oldcharset = p_from_charset;
        }
        return t_return_size;
    }
    
	virtual bool TextConvertToUnicode(uint32_t p_input_encoding, const void *p_input, uint4 p_input_length, void *p_output, uint4& p_output_length, uint4& r_used)
    {
        if (p_input_length == 0)
        {
            r_used = 0;
            return true;
        }
        
        int4 t_encoding;
        t_encoding = -1;
        
        if (p_input_encoding >= kOXTTextEncodingWindowsNative)
        {
            struct { uint4 codepage; int4 encoding; } s_codepage_map[] =
            {
                {437, kTextEncodingDOSLatinUS },
                // OXT-Beyond: (this was the page of 437, so a letter with an accent
                // came out as another)
                {850, kTextEncodingDOSLatin1 },
                {932, kTextEncodingDOSJapanese },
                {949, kTextEncodingDOSKorean },
                {1361, kTextEncodingWindowsKoreanJohab },
                {936, kTextEncodingDOSChineseSimplif },
                {950, kTextEncodingDOSChineseTrad },
                {1253, kTextEncodingWindowsGreek },
                {1254, kTextEncodingWindowsLatin5 },
                {1258, kTextEncodingWindowsVietnamese },
                {1255, kTextEncodingWindowsHebrew },
                {1256, kTextEncodingWindowsArabic },
                {1257, kTextEncodingWindowsBalticRim },
                {1251, kTextEncodingWindowsCyrillic },
                {874, kTextEncodingDOSThai },
                {1250, kTextEncodingWindowsLatin2 },
                {1252, kTextEncodingWindowsLatin1 }
            };
            
            for(uint4 i = 0; i < sizeof(s_codepage_map) / sizeof(s_codepage_map[0]); ++i)
                if (s_codepage_map[i] . codepage == p_input_encoding - kOXTTextEncodingWindowsNative)
                {
                    t_encoding = s_codepage_map[i] . encoding;
                    break;
                }
			
            // MW-2008-03-24: [[ Bug 6187 ]] RTF parser doesn't like ansicpg1000
            if (t_encoding == -1 && (p_input_encoding - kOXTTextEncodingWindowsNative >= 10000))
                t_encoding = p_input_encoding - kOXTTextEncodingWindowsNative - 10000;
			
        }
        else if (p_input_encoding >= kOXTTextEncodingMacNative)
            t_encoding = p_input_encoding - kOXTTextEncodingMacNative;
        
        TextToUnicodeInfo t_info;
        t_info = fetch_unicode_info(t_encoding);
        
        if (t_info == NULL)
        {
            r_used = 0;
            return true;
        }
        
        ByteCount t_source_read, t_unicode_length;
        t_unicode_length = 0;
        if (ConvertFromTextToUnicode(t_info, p_input_length, p_input, 0, 0, (ByteOffset *)NULL, (ItemCount *)NULL, NULL, p_output_length, &t_source_read, &t_unicode_length, (UniChar *)p_output) != noErr)
        {
            // OXT-Beyond: with room enough, it is a byte that the encoding has
            // no character for, or a character that is cut off. What comes
            // before it is the text: the rest was what was in memory.
            if (p_output_length / 4 >= p_input_length)
            {
                r_used = t_unicode_length;
                return true;
            }
            r_used = 4 * p_input_length;
            return false;
        }
        
        r_used = t_unicode_length;
        
        return true;
    }
    
    virtual uint32_t GetSystemError(void)
    {
        return errno;
    }

    virtual bool ProcessTypeIsForeground(void)
    {
        return !OXTMacIsBackgroundProcess();
    }
    
    virtual bool ChangeProcessType(bool p_to_foreground)
    {
        // We can only switch from background to foreground. So check to see if
        // we are foreground already, we are only asking to go to foreground.
        if (ProcessTypeIsForeground())
        {
            if (p_to_foreground)
                return true;
            return false;
        }
        
        // Actually switch to foreground.
        ProcessSerialNumber t_psn = { 0, kCurrentProcess };
        TransformProcessType(&t_psn, kProcessTransformToForegroundApplication);
        // OXT-Beyond: (this stays: what AppKit has for it does nothing for a
        // process that became such a one just now)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
        SetFrontProcess(&t_psn);
#pragma clang diagnostic pop
        
        return true;
    }
    
    virtual Boolean Poll(real8 p_delay, int p_fd)
    {
        struct pollfd t_descriptor;
        t_descriptor.fd = p_fd;
        t_descriptor.events = POLLIN;
        return OXTUnixWait(p_delay, &t_descriptor, 1);
    }
    
    virtual Boolean IsInteractiveConsole(int p_fd)
    {
        return isatty(p_fd) != 0;
    }
    
    virtual int GetErrno()
    {
        return errno;
    }
    virtual void SetErrno(int p_errno)
    {
        errno = p_errno;
    }
    
    virtual void LaunchDocument(OXTStringRef p_document)
    {
        OXTAutoStringRefAsUTF8String t_path;
        char t_full_path[PATH_MAX];
        if (!OXTS_mac_lock_path(p_document, t_path) || !OXTMacGetFullPath(*t_path, t_full_path))
        {
            // MW-2008-06-12: [[ Bug 6336 ]] No result set if file not found on OS X
            OXTScriptResultSet("can't open file");
            errno = fnfErr;
            return;
        }
        
        errno = OXTMacOpenDocument(t_full_path);
        OXTS_launch_set_result_from_lsstatus();
    }
    
    virtual void LaunchUrl(OXTStringRef p_document)
    {
        bool t_success;
        t_success = true;
        
        CFStringRef t_cf_document;
        t_cf_document = NULL;
        
        // SN-2014-07-30: [[ Bug 13024 ]] URLs for local files aren't URL-encoded, and the "file:"
        //  prefix is not to be part of the URL.
        OXTAutoStringRef t_url;
        bool t_is_path;
        if (OXTStringBeginsWithCString(p_document, (const char_t*)"file:", kOXTStringOptionCompareCaseless))
        {
            OXTStringCopySubstring(p_document, OXTRangeMakeMinMax(5, OXTStringGetLength(p_document)), &t_url);
            t_is_path = true;
        }
        else
        {
            t_url = p_document;
            t_is_path = false;
        }
        
        if (t_success)
        {
            if (!OXTStringConvertToCFStringRef(*t_url, t_cf_document))
                t_success = false;
        }
        
        CFURLRef t_cf_url;
        t_cf_url = NULL;
        if (t_success)
        {
            // SN-2014-07-30: [[ Bug 13024 ]] Local file URLs are not built like standard URLs since they
            //  are not URL-encoded
            if (t_is_path)
                t_cf_url = CFURLCreateWithFileSystemPath(kCFAllocatorDefault, t_cf_document, kCFURLPOSIXPathStyle, False);
            else
                t_cf_url = CFURLCreateWithString(kCFAllocatorDefault, t_cf_document, NULL);
            
            if (t_cf_url == NULL)
                t_success = false;
        }
        
        if (t_success)
        {
            errno = LSOpenCFURLRef(t_cf_url, NULL);
            OXTS_launch_set_result_from_lsstatus();
        }
        
        if (t_cf_url != NULL)
            CFRelease(t_cf_url);
		
        if (t_cf_document != NULL)
            CFRelease(t_cf_document);
    }

#define APPLESCRIPT_SCRIPT \
	"local tTempFolder;" \
	"put the tempname into tTempFolder;" \
	"create folder tTempFolder;" \
	"local tStdout, tStderr, tScript;" \
	"put tTempFolder & \"/stdout.txt\" into tStdout;" \
	"put tTempFolder & \"/stderr.txt\" into tStderr;" \
	"put tTempFolder & \"/script.scpt\" into tScript;" \
	"put textEncode(param(1), \"utf8\") into url (\"binfile:\" & tScript);" \
	"get shell(format(\"arch -arm64 osascript %s 2>%s 1>%s\", tScript, tStderr, tStdout));" \
	"local tResult;" \
	"put the result into tResult;" \
	"delete file tScript;" \
	"local tValue;" \
	"if tResult is 0 then;" \
		"put url (\"binfile:\" & tStdout) into tValue;" \
		"if the last char of tValue is return then;" \
			"delete the last char of tValue;" \
		"end if;" \
	"else;" \
		"put url (\"binfile:\" & tStderr) into tValue;" \
		"if tValue contains \"script error\" then;" \
			"put \"compiler error\" into tValue;" \
		"else;" \
			"put \"execution error\" into tValue;" \
		"end if;" \
	"end if;" \
	"delete file tStdout;" \
	"delete file tStderr;" \
	"switch tValue;" \
	"case \"execution error\";" \
	"case empty;" \
		"return tValue;" \
	"default;" \
		"return \"{\" & tValue & \"}\";" \
	"end switch"

    virtual void DoAlternateLanguage(OXTStringRef p_script, OXTStringRef p_language)
    {
		if (s_os_version >= OXTOSVersionMake(10,16,0) &&
			OXTStringIsEqualToCString(p_language, "AppleScript", kOXTStringOptionCompareCaseless) &&
			GetProcessIsTranslated())
		{
			OXTParameter *t_param = new (nothrow) OXTParameter;
			t_param->setvalueref_argument(p_script);
			OXTScriptResultClear();
			OXTDefaultStackGet()->domess(OXTSTR(APPLESCRIPT_SCRIPT), t_param, true);
			delete t_param;
			return;
		}

        getosacomponents();
        OSAcomponent *posacomp = NULL;
        uint2 i;
        for (i = 0; i < osancomponents; i++)
        {
            if (OXTStringIsEqualTo(p_language, osacomponents[i].compname, kOXTStringOptionCompareCaseless))
            {
                posacomp = &osacomponents[i];
                break;
            }
        }
        if (posacomp == NULL)
        {
            OXTScriptResultSet("alternate language not found");
            return;
        }
        ComponentInstance t_instance;
        t_instance = OXTMacGetScriptLanguage(posacomp->compsubtype);
        //self check if returns error
        OSAID scriptid;
        if (osacompile(p_script, t_instance, scriptid) != noErr)
        {
            OXTScriptResultSet("compiler error");
            return;
        }
        OXTAutoStringRef rvalue;
        OSStatus err;
        err = osaexecute(&rvalue, t_instance, scriptid);
        if (err == noErr)
        {
            /* UNCHECKED */ OXTScriptResultSetValue(*rvalue);
        }
        else if (err == errOSAScriptError)
        {
            /*		OXTExecPoint ep(nil, nil, nil);
             
             AEDesc err_str;
             OSAScriptError(posacomp -> compinstance, kOSAErrorMessage, typeChar, &err_str);
             
             ep . setstring("execution error,%s",);
             AEDisposeDesc(&err_str);*/
            
            OXTScriptResultSet("execution error");
        }
        else
            OXTScriptResultSet("execution error");
        
        OSADispose(t_instance, scriptid);
    }
    
    virtual bool AlternateLanguages(OXTListRef& r_list)
    {
        OXTAutoListRef t_list;
        if (!OXTListCreateMutable('\n', &t_list))
            return false;
        
        getosacomponents();
        for (uindex_t i = 0; i < osancomponents; i++)
            if (!OXTListAppend(*t_list, osacomponents[i].compname))
                return false;
        
        return OXTListCopy(*t_list, r_list);
    }
    
#define DNS_SCRIPT "repeat for each line l in url \"binfile:/etc/resolv.conf\";\
if word 1 of l is \"nameserver\" then put word 2 of l & cr after it; end repeat;\
delete last char of it; return it"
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
#ifndef _SERVER
        extern void OXTMacPlatformShowMessageDialog(OXTStringRef p_title,
                                                   OXTStringRef p_message);
        OXTMacPlatformShowMessageDialog(p_title,
                                       p_message);
#endif
    }
};

////////////////////////////////////////////////////////////////////////////////

OXTSystemInterface *OXTSystemCreate(void)
{
	return new OXTMacDesktop;
}


/*****************************************************************************
 *  Apple events handler	 			 	             *
 *****************************************************************************/


// SN-2014-10-07: [[ Bug 13587 ]] Using a OXTList allows us to preserve unicode chars
static bool fetch_ae_as_fsref_list(OXTListRef &r_list)
{
	AEDescList docList; //get a list of alias records for the documents
    long count;
    // SN-2015-04-14: [[ Bug 15105 ]] We want to return at least an empty list
    //  in any case where we return true
    // SN-2014-10-07: [[ Bug 13587 ]] We store the paths in a list
    OXTAutoListRef t_list;
    /* UNCHECKED */ OXTListCreateMutable('\n', &t_list);
    
	if (AEGetParamDesc(aePtr, keyDirectObject,
					   typeAEList, &docList) == noErr
		&& AECountItems(&docList, &count) == noErr && count > 0)
	{
		long item;
		// starts from count==1
        
		for (item = 1; item <= count; item++)
		{
            // SN-2014-10-07: [[ Bug 13587 ]] Append directly the string, instead of converting to a CString
            OXTAutoStringRef t_fullpathname;
			if (OXTS_mac_get_event_file(docList, item, &t_fullpathname) != noErr)
			{
				AEDisposeDesc(&docList);
				return false;
			}
            OXTListAppend(*t_list, *t_fullpathname);
		}
		AEDisposeDesc(&docList);
	}
    return OXTListCopy(*t_list, r_list);
}

///////////////////////////////////////////////////////////////////////////////
//**************************************************************************
// * Utility functions used by this module only
// **************************************************************************/

static OSStatus getDescFromAddress(OXTStringRef address, AEDesc *retDesc)
{
	// OXT-Beyond: the address is the name of a program on this Mac, whatever is in it.
	//   (In the days of AppleTalk it could be "zone:machine:program" too. The place of
	//   the ':' was read here even where there was none: depending on what was in memory,
	//   no program was looked for, and the engine went on with an address that was none.)
	return getDesc(0, NULL, NULL, address, retDesc);
}

// MW-2006-08-05: Vetted for Endian issues
static OSStatus getDesc(short locKind, OXTStringRef zone, OXTStringRef machine,
                     OXTStringRef app, AEDesc *retDesc)
{
    
	// OXT-Beyond: the Process Manager stays. No newer call gives the names that a
	// script has here (those of the apps' programs, cut at 31 characters, in most
	// cases), or the app's list as it is now and not as it was when the engine
	// last waited. And an event from the engine to itself is answered only when it
	// is sent to the number that the Process Manager has for it.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
	/* Carbon doesn't support the seding apple events between different
	 * machines, plus CARBON does not support PPC Toolbox routines,
	 * Therefore no need to do the complicated location/zone
	 * searching. Use Process Manager's routine to get target program's
	 * process id for the address descriptor */
	ProcessSerialNumber psn;
	psn.highLongOfPSN = 0;
	psn.lowLongOfPSN = kNoProcess; //start at the beginning to do the search
	ProcessInfoRec pInfoRec;
	Str255 pname;
	/* need to specify values for the processInfoLength,processName, and
	 * processAppSpec fields of the process information record to get
	 * info returned in those fields. Since we only want the application
	 * name info returned, we allocate a string of 255 length as buffer
	 * to store the process name */
	pInfoRec.processInfoLength = sizeof(ProcessInfoRec);
	pInfoRec.processName = pname;
	pInfoRec.processAppRef = NULL;
	Boolean processFound = False;
    
	while (GetNextProcess(&psn) == noErr)
	{
		if (GetProcessInformation(&psn, &pInfoRec) == noErr)
        {
            // Convert the process name (as a Pascal string) into a StringRef
            OXTAutoStringRef t_process_name;
            if (!OXTStringCreateWithPascalString(pInfoRec.processName, &t_process_name))
                return ioErr;
            if (OXTStringIsEqualTo(*t_process_name, app, kOXTStringOptionCompareCaseless))
            {
                processFound = True;
                break;
            }
        }
	}
	if (processFound)
		return AECreateDesc(typeProcessSerialNumber, (Ptr)&pInfoRec.processNumber,
		                    sizeof(ProcessSerialNumber), retDesc);
	else
		return procNotFound; //can't find the program/process to create a descriptor
#pragma clang diagnostic pop
}

// MW-2006-08-05: Vetted for Endian issues
static OSStatus getAEAttributes(const AppleEvent *ae, AEKeyword key, OXTStringRef &r_result)
{
	DescType rType;
	Size rSize;
	DescType dt;
	Size s;
    bool t_success = false;
	if ((errno = AESizeOfAttribute(ae, key, &dt, &s)) == noErr)
	{
		switch (dt)
		{
            case typeBoolean:
			{
				Boolean b;
				AEGetAttributePtr(ae, key, dt, &rType, &b, s, &rSize);
				r_result = OXTValueRetain(b ? kOXTTrueString : kOXTFalseString);
                break;
			}
            case typeUTF8Text:
            {
                byte_t *result = new (nothrow) byte_t[s + 1];
                AEGetAttributePtr(ae, key, dt, &rType, result, s, &rSize);
                t_success = OXTStringCreateWithBytes(result, s, kOXTStringEncodingUTF8, false, r_result);
                delete[] result;
                break;
            }
            case typeChar:
            {
                char_t *result = new (nothrow) char_t[s + 1];
                AEGetAttributePtr(ae, key, dt, &rType, result, s, &rSize);
                t_success = OXTStringCreateWithNativeChars(result, s, r_result);
                delete[] result;
                break;
            }
            case typeType:
            {
                FourCharCode t_type;
                AEGetAttributePtr(ae, key, dt, &rType, &t_type, s, &rSize);
                char *result;
                result = FourCharCodeToString(t_type);
                t_success = OXTStringCreateWithNativeChars((char_t*)result, 4, r_result);
                delete[] result;
			}
                break;
            case typeSInt16:
			{
				int16_t i;
				AEGetAttributePtr(ae, key, dt, &rType, &i, s, &rSize);
                t_success = OXTStringFormat(r_result, PRId16, i);
				break;
			}
            case typeSInt32:
			{
				int32_t i;
				AEGetAttributePtr(ae, key, dt, &rType, &i, s, &rSize);
                t_success = OXTStringFormat(r_result, PRId32, i);
				break;
			}
            case typeSInt64:
            {
                int64_t i;
                AEGetAttributePtr(ae, key, dt, &rType, &i, s, &rSize);
                t_success = OXTStringFormat(r_result, PRId64, i);
                break;
            }
            case typeIEEE32BitFloatingPoint:
			{
				float32_t f;
				AEGetAttributePtr(ae, key, dt, &rType, &f, s, &rSize);
                t_success = OXTStringFormat(r_result, "%12.12g", f);
				break;
			}
            case typeIEEE64BitFloatingPoint:
			{
				float64_t f;
				AEGetAttributePtr(ae, key, dt, &rType, &f, s, &rSize);
                t_success = OXTStringFormat(r_result, "%12.12g", f);
				break;
			}
            case typeUInt16:
            {
                uint16_t i;
                AEGetAttributePtr(ae, key, dt, &rType, &i, s, &rSize);
                t_success = OXTStringFormat(r_result, PRIu16, i);
                break;
            }
            case typeUInt32:
			{
				uint32_t i;
				AEGetAttributePtr(ae, key, dt, &rType, &i, s, &rSize);
                t_success = OXTStringFormat(r_result, PRIu32, i);
				break;
			}
            case typeUInt64:
            {
                uint64_t i;
                AEGetAttributePtr(ae, key, dt, &rType, &i, s, &rSize);
                t_success = OXTStringFormat(r_result, PRIu64, i);
                break;
            }
            case typeNull:
                r_result = OXTValueRetain(kOXTEmptyString);
                break;
            case typeFSRef:
			{
				// (empty when the file is no longer there)
				AEDesc t_file;
				errno = AEGetAttributeDesc(ae, key, dt, &t_file);
				if (errno == noErr)
				{
					t_success = OXTS_mac_get_event_file(t_file, r_result) == noErr;
					AEDisposeDesc(&t_file);
				}
			}
                break;
            default:
                t_success = OXTStringFormat(r_result, "unknown type %4.4s", (char*)&dt);
                break;
		}
	}
    
    if (!t_success && errno == 0)
        errno = ioErr;
    
	return errno;
}

// MW-2006-08-05: Vetted for Endian issues
static OSStatus getAEParams(const AppleEvent *ae, AEKeyword key, OXTStringRef &r_result)
{
	DescType rType;
	Size rSize;
	DescType dt;
	Size s;
    bool t_success = true;
	if ((errno = AESizeOfParam(ae, key, &dt, &s)) == noErr)
	{
		switch (dt)
		{
            case typeBoolean:
			{
				Boolean b;
				AEGetParamPtr(ae, key, dt, &rType, &b, s, &rSize);
				r_result = OXTValueRetain(b ? kOXTTrueString : kOXTFalseString);
                break;
			}
            case typeUTF8Text:
            {
                byte_t *result = new (nothrow) byte_t[s + 1];
                AEGetParamPtr(ae, key, dt, &rType, result, s, &rSize);
                t_success = OXTStringCreateWithBytesAndRelease(result, s, kOXTStringEncodingUTF8, false, r_result);
                break;
            }
            case typeChar:
            {
                char_t *result = new (nothrow) char_t[s + 1];
                AEGetParamPtr(ae, key, dt, &rType, result, s, &rSize);
                t_success = OXTStringCreateWithNativeChars(result, s, r_result);
                delete[] result;
                break;
            }
            case typeType:
            {
                FourCharCode t_type;
                AEGetParamPtr(ae, key, dt, &rType, &t_type, s, &rSize);
                char *result;
                result = FourCharCodeToString(t_type);
                t_success = OXTStringCreateWithNativeChars((char_t*)result, 4, r_result);
                delete[] result;
			}
                break;
            case typeSInt16:
			{
				int16_t i;
				AEGetParamPtr(ae, key, dt, &rType, &i, s, &rSize);
                t_success = OXTStringFormat(r_result, PRId16, i);
				break;
			}
            case typeSInt32:
			{
				int32_t i;
				AEGetParamPtr(ae, key, dt, &rType, &i, s, &rSize);
                t_success = OXTStringFormat(r_result, PRId32, i);
				break;
			}
            case typeSInt64:
            {
                int64_t i;
                AEGetParamPtr(ae, key, dt, &rType, &i, s, &rSize);
                t_success = OXTStringFormat(r_result, PRId64, i);
                break;
            }
            case typeIEEE32BitFloatingPoint:
			{
				float32_t f;
				AEGetParamPtr(ae, key, dt, &rType, &f, s, &rSize);
                t_success = OXTStringFormat(r_result, "%12.12g", f);
				break;
			}
            case typeIEEE64BitFloatingPoint:
			{
				float64_t f;
				AEGetParamPtr(ae, key, dt, &rType, &f, s, &rSize);
                t_success = OXTStringFormat(r_result, "%12.12g", f);
				break;
			}
            case typeUInt16:
            {
                uint16_t i;
                AEGetParamPtr(ae, key, dt, &rType, &i, s, &rSize);
                t_success = OXTStringFormat(r_result, PRIu16, i);
                break;
            }
            case typeUInt32:
			{
				uint32_t i;
				AEGetParamPtr(ae, key, dt, &rType, &i, s, &rSize);
                t_success = OXTStringFormat(r_result, PRIu32, i);
				break;
			}
            case typeUInt64:
            {
                uint64_t i;
                AEGetParamPtr(ae, key, dt, &rType, &i, s, &rSize);
                t_success = OXTStringFormat(r_result, PRIu64, i);
                break;
            }
            case typeNull:
                r_result = OXTValueRetain(kOXTEmptyString);
                break;
            case typeFSRef:
			{
				// (empty when the file is no longer there)
				AEDesc t_file;
				errno = AEGetParamDesc(ae, key, dt, &t_file);
				if (errno == noErr)
				{
					t_success = OXTS_mac_get_event_file(t_file, r_result) == noErr;
					AEDisposeDesc(&t_file);
				}
			}
                break;
            default:
               t_success = OXTStringFormat(r_result, "unknown type %4.4s", (char*)&dt);
                break;
		}
	}
    
    if (!t_success && errno == 0)
        errno = ioErr;
    
	return errno;
}

static OSStatus getAddressFromDesc(AEAddressDesc targetDesc, char *address)
{/* This function returns the zone, machine, and application name for the
  indicated target descriptor.  */
    
    
	address[0] = '\0';
	return noErr;
    
}

static OSStatus osacompile(OXTStringRef s, ComponentInstance compinstance,
                        OSAID &scriptid)
{
	AEDesc aedscript;
    OXTAutoStringRef t_mutable_copy;
    /* UNCHECKED */ OXTStringMutableCopy(s, &t_mutable_copy);
	/* UNCHECKED */ OXTStringFindAndReplaceChar(*t_mutable_copy, '\n', '\r', kOXTCompareExact);
	scriptid = kOSANullScript;
    OXTAutoStringRefAsUTF8String t_temp;
    /* UNCHECKED */ t_temp.Lock(*t_mutable_copy);
    AECreateDesc(typeUTF8Text, *t_temp, t_temp.Size(), &aedscript);
	OSStatus err = OSACompile(compinstance, &aedscript, kOSAModeNull, &scriptid);
	AEDisposeDesc(&aedscript);
	return err;
}

static OSStatus osaexecute(OXTStringRef& r_string, ComponentInstance compinstance,
                        OSAID scriptid)
{
	OSAID scriptresult;
	OSStatus err;
	err = OSAExecute(compinstance, scriptid, kOSANullScript,
	                 kOSAModeNull, &scriptresult);
	if (err != noErr)
		return err;
	AEDesc aedresult;
	OSADisplay(compinstance, scriptresult, typeUTF8Text, kOSAModeNull, &aedresult);
	Size tsize = AEGetDescDataSize(&aedresult);
	byte_t *buffer = new (nothrow) byte_t[tsize];
	err = AEGetDescData(&aedresult,buffer,tsize);
    /* UNCHECKED */ OXTStringCreateWithBytesAndRelease(buffer, tsize, kOXTStringEncodingUTF8, false, r_string);
	AEDisposeDesc(&aedresult);
	OSADispose(compinstance, scriptresult);
	return err;
}

static void addosacomponent(void *context, CFStringRef p_name, OSType p_type)
{
	OXTAutoStringRef t_compname;
	if (OXTStringCreateWithCFStringRef(p_name, &t_compname) &&
		t_compname.MakeMutable() &&
		OXTStringLowercase(*t_compname, kOXTLocaleBasic) &&
		t_compname.MakeImmutable() &&
		OXTMemoryResizeArray(osancomponents + 1, osacomponents, osancomponents))
	{
		osacomponents[osancomponents - 1].compname = OXTValueRetain(*t_compname);
		osacomponents[osancomponents - 1].compsubtype = p_type;
	}
}

static void getosacomponents()
{
	if (osacomponents == NULL)
		OXTMacListScriptLanguages(addosacomponent, nullptr);
}

struct  LangID2Charset
{
	Lang_charset charset;
	ScriptCode scriptcode;
};

static LangID2Charset scriptcodetocharsets[] = {
    { LCH_ENGLISH, kTextEncodingMacRoman },
    { LCH_ROMAN, kTextEncodingMacRoman },
    { LCH_JAPANESE, kTextEncodingMacJapanese },
    { LCH_CHINESE, kTextEncodingMacChineseTrad },
    { LCH_RUSSIAN, kTextEncodingMacCyrillic },
    { LCH_TURKISH, kTextEncodingMacCyrillic },
    { LCH_BULGARIAN, kTextEncodingMacCyrillic },
    { LCH_UKRAINIAN, kTextEncodingMacCyrillic },
    { LCH_ARABIC, kTextEncodingMacArabic },
    { LCH_HEBREW, kTextEncodingMacHebrew },
    { LCH_GREEK, kTextEncodingMacGreek },
    { LCH_KOREAN, kTextEncodingMacKorean },
    { LCH_POLISH, kTextEncodingMacCentralEurRoman },
    { LCH_VIETNAMESE, kTextEncodingMacVietnamese },
    { LCH_LITHUANIAN, kTextEncodingMacCentralEurRoman },
    { LCH_THAI, kTextEncodingMacThai },
    { LCH_SIMPLE_CHINESE, kTextEncodingMacChineseSimp },
    { LCH_UNICODE, kTextEncodingMacUnicode }
};

uint1 OXTS_langidtocharset(uint2 scode)
{
	uint2 i;
	for (i = 0; i < ELEMENTS(scriptcodetocharsets); i++)
		if (scriptcodetocharsets[i].scriptcode == scode)
			return scriptcodetocharsets[i].charset;
	return 0;
}

uint2 OXTS_charsettolangid(uint1 charset)
{
	uint2 i;
	for (i = 0; i < ELEMENTS(scriptcodetocharsets); i++)
		if (scriptcodetocharsets[i].charset == charset)
			return scriptcodetocharsets[i].scriptcode;
	return 0;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTS_get_browsers(OXTStringRef &r_browsers)
{
    bool t_success = true;
    
    OXTAutoListRef t_browser_list;
    if (t_success)
        t_success = OXTListCreateMutable('\n', &t_browser_list);
    
    CFURLRef t_url = nullptr;
    if (t_success)
    {
        t_url = CFURLCreateWithString(nullptr, CFSTR("http://localhost"), nullptr);
        t_success = t_url != nullptr;
    }
    
    CFArrayRef t_browsers = nullptr;
    if (t_success)
        t_browsers = LSCopyApplicationURLsForURL(t_url, kLSRolesAll);
    
    if (t_success && t_browsers != nullptr)
    {
        for (CFIndex i = 0; t_success && i < CFArrayGetCount(t_browsers); ++i)
        {
            CFURLRef t_browser_url = (CFURLRef)CFArrayGetValueAtIndex(t_browsers, i);
            
            CFStringRef t_browser_path = nullptr;
            if (t_success)
            {
                t_browser_path = CFURLCopyFileSystemPath(t_browser_url, kCFURLPOSIXPathStyle);
                t_success = t_browser_path != nullptr;
            }
            
            CFBundleRef t_browser_bundle = CFBundleCreate(nullptr, t_browser_url);
            if (t_success)
            {
                t_browser_bundle = CFBundleCreate(nullptr, t_browser_url);
                t_success = t_browser_bundle != nullptr;
            }
            
            CFStringRef t_browser_title = nullptr;
            if (t_success)
            {
                
                CFStringRef t_name = (CFStringRef)CFBundleGetValueForInfoDictionaryKey(t_browser_bundle, kCFBundleNameKey);
                CFStringRef t_version = (CFStringRef)CFBundleGetValueForInfoDictionaryKey(t_browser_bundle, kCFBundleVersionKey);
                t_browser_title = CFStringCreateWithFormat(nullptr, nullptr, CFSTR("%@ (%@),%@"), t_name, t_version, t_browser_path);
                t_success = t_browser_title != nullptr;
            }
            
            OXTAutoStringRef t_browser_string;
            if (t_success)
                t_success = OXTStringCreateWithCFStringRef(t_browser_title, &t_browser_string);
            
            if (t_success)
                t_success = OXTListAppend(*t_browser_list, *t_browser_string);
            
            if (t_browser_path != nullptr)
                CFRelease(t_browser_path);
            if (t_browser_bundle != nullptr)
                CFRelease(t_browser_bundle);
            if (t_browser_title != nullptr)
                CFRelease(t_browser_title);
        }
    }
    
    if (t_success)
        t_success = OXTListCopyAsString(*t_browser_list, r_browsers);
    
    if (t_browsers != nullptr)
        CFRelease(t_browsers);
    if (t_url != nullptr)
        CFRelease(t_url);
    
    return t_success;
}

////////////////////////////////////////////////////////////////////////////////
