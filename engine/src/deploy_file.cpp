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
   Seth Morrow (2026); its Git history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "filedefs.h"


#include "handler.h"
#include "scriptpt.h"
#include "variable.h"
#include "statemnt.h"

#include "ide.h"
#include "deploy.h"
#include "mode.h"
#include "license.h"

#include "capsule.h"

#include "oxtio.h"

#ifdef _WINDOWS_DESKTOP
#include <io.h>
#elif defined(_MAC_DESKTOP) || defined(_LINUX_DESKTOP)
#include <unistd.h>
#endif

#if defined(_MACOSX) || defined(_LINUX)
#include <sys/stat.h>
#endif

////////////////////////////////////////////////////////////////////////////////

void OXTDeployByteSwap32(bool p_to_network, uint32_t& x)
{
#ifdef __BIG_ENDIAN__
	if (p_to_network)
		return;
#else
	if (!p_to_network)
		return;
#endif
	
	x = ((x >> 24) & 0xff) | ((x >> 8) & 0xff00) | ((x & 0xff00) << 8) | ((x & 0xff) << 24);
}

void OXTDeployByteSwapRecord(bool p_to_network, const char *f, void *p, uint32_t s)
{
#ifdef __BIG_ENDIAN__
	if (p_to_network)
		return;
#else
	if (!p_to_network)
		return;
#endif
	
	while(*f != '\0' && s > 0)
	{
		uint32_t n;
		if (*f == 'b')
			n = 1;
		else if (*f == 's')
		{
			if (s < 2)
				break;
			n = 2;
			
			uint16_t x;
			x = *(uint16_t *)p;
			x = ((x & 0xff) << 8) | ((x >> 8) & 0xff);
			*(uint16_t *)p = x;
			
		}
		else if (*f == 'l')
		{
			if (s < 4)
				break;
			n = 4;
			
			uint32_t x;
			x = *(uint32_t *)p;
			x = ((x >> 24) & 0xff) | ((x >> 8) & 0xff00) | ((x & 0xff00) << 8) | ((x & 0xff) << 24);
			*(uint32_t *)p = x;
		}
		else if (*f == 'q')
		{
			if (s < 8)
				break;
			n = 8;

			uint64_t x;
			x = *(uint64_t *)p;
			x = ((x >> 56) & 0xff) | ((x >> 40) & 0xff00) | ((x >> 24) & 0xff0000) | ((x >> 8) & 0xff000000) |
				((x & 0xff000000) << 8) | ((x & 0xff0000) << 24) | ((x & 0xff00) << 40) | ((x & 0xff) << 56);
			*(uint64_t *)p = x;
		}
		else
			n = 0;
		
		p = (uint8_t *)p + n;
		f += 1;	
	}
}

////////////////////////////////////////////////////////////////////////////////

bool OXTDeployFileOpen(OXTStringRef p_path, intenum_t p_mode, OXTDeployFileRef& r_file)
{
	bool t_success;
	
	if (OXTStringIsEmpty(p_path))
		return false;
    
    IO_handle t_handle ;
    if (p_mode == kOXTOpenFileModeCreate)
        t_handle = OXTS_deploy_open(p_path, p_mode);
    else
        t_handle = OXTS_open(p_path, p_mode, false, false, 0);
	
	t_success = (t_handle != nil);
	
	if (t_success)
		r_file = t_handle;
	
	return t_success;
}

void OXTDeployFileClose(OXTDeployFileRef p_file)
{
	if (p_file != nil)
		OXTS_close(p_file);
}

bool OXTDeployFileRead(OXTDeployFileRef p_file, void *p_buffer, uint32_t p_buffer_size)
{
	if (OXTS_readfixed(p_buffer, p_buffer_size, p_file) != IO_NORMAL)
		return false;
	
	return true;
}

bool OXTDeployFileReadAt(OXTDeployFileRef p_file, void *p_buffer, uint32_t p_buffer_size, uint32_t p_at)
{
	if (OXTS_seek_set(p_file, p_at) != IO_NORMAL)
		return OXTDeployThrow(kOXTDeployErrorBadRead);
	
	// MW-2012-10-12: [[ Bug ]] If buffer size is 0 then don't attempt to read,
	//   (as there is nothing to read!).
	if (p_buffer_size != 0 && OXTS_readfixed(p_buffer, p_buffer_size, p_file) != IO_NORMAL)
		return OXTDeployThrow(kOXTDeployErrorBadRead);
	
	return true;
}

bool OXTDeployFileSeekSet(OXTDeployFileRef p_file, long p_offset)
{
	if (OXTS_seek_set(p_file, p_offset) != IO_NORMAL)
		return false;
	
	return true;
}

bool OXTDeployFileCopy(OXTDeployFileRef p_dst, uint32_t p_at, OXTDeployFileRef p_src, uint32_t p_from, uint32_t p_amount)
{
	if (OXTS_seek_set(p_src, p_from) != IO_NORMAL)
		return OXTDeployThrow(kOXTDeployErrorBadRead);
    
    if (OXTS_seek_set(p_dst, p_at) != IO_NORMAL)
		return OXTDeployThrow(kOXTDeployErrorBadWrite);
    
	while(p_amount > 0)
	{
		char t_buffer[4096];
		uint32_t t_size;
		t_size = OXTU_min(4096U, p_amount);
		if (OXTS_readfixed(t_buffer, t_size, p_src) != IO_NORMAL)
			return OXTDeployThrow(kOXTDeployErrorBadRead);
		if (OXTS_write(t_buffer, t_size, 1, p_dst) != IO_NORMAL)
			return OXTDeployThrow(kOXTDeployErrorBadWrite);
		p_amount -= t_size;
	}
	
	return true;
}

bool OXTDeployFileWriteAt(OXTDeployFileRef p_dst, const void *p_buffer, uint32_t p_size, uint32_t p_at)
{
	if (OXTS_seek_set(p_dst, p_at) != IO_NORMAL)
		return OXTDeployThrow(kOXTDeployErrorBadWrite);
	
	if (OXTS_write(p_buffer, p_size, 1, p_dst) != IO_NORMAL)
		return OXTDeployThrow(kOXTDeployErrorBadWrite);
    
	return true;
}

bool OXTDeployFileMeasure(OXTDeployFileRef p_file, uint32_t& r_size)
{
	r_size = OXTS_fsize(p_file);
	return true;
}

bool OXTDeployFileMakeExecutable(OXTStringRef p_path)
{
#if defined(_MACOSX) || defined(_LINUX)
	// OK-2010-02-22: [[Bug 8624]] - Standalones not being made executable if they contain accented chars in path.
	OXTAutoStringRefAsUTF8String t_utf8_path;
	if (!t_utf8_path . Lock(p_path))
		return OXTDeployThrow(kOXTDeployErrorNoMemory);
	chmod(*t_utf8_path, 0755);
#endif
	return true;
}

////////////////////////////////////////////////////////////////////////////////

static OXTDeployError s_deploy_last_error;

bool OXTDeployThrow(OXTDeployError status)
{
	// (Where a step had no memory that stays the reason, whatever the one it is part of says)
	if (s_deploy_last_error != kOXTDeployErrorNoMemory)
		s_deploy_last_error = status;
	return false;
}

OXTDeployError OXTDeployCatch(void)
{
	OXTDeployError t_result;
	t_result = s_deploy_last_error;
	s_deploy_last_error = kOXTDeployErrorNone;
	return t_result;
}

const char *OXTDeployErrorToString(OXTDeployError p_error)
{
	switch(p_error)
	{
		case kOXTDeployErrorNone:
			return "";
		case kOXTDeployErrorNoMemory:
			return "out of memory";
		case kOXTDeployErrorNoEngine:
			return "could not open standalone engine file";
		case kOXTDeployErrorNoStackfile:
			return "could not open stackfile";
		case kOXTDeployErrorNoAuxStackfile:
			return "could not open auxiliary stackfile";
		case kOXTDeployErrorNoOutput:
			return "could not open output file";
		case kOXTDeployErrorNoSpill:
			return "could not open spill file";
		case kOXTDeployErrorNoPayload:
			return "could not open payload file";
        case kOXTDeployErrorNoModule:
            return "could not open module file";
		case kOXTDeployErrorBadFile:
		case kOXTDeployErrorBadRead:
		case kOXTDeployErrorBadWrite:
		case kOXTDeployErrorBadCompress:
			return "i/o error";
			
		case kOXTDeployErrorWindowsNoDOSHeader:
		case kOXTDeployErrorWindowsBadDOSSignature:
		case kOXTDeployErrorWindowsBadDOSHeader:
		case kOXTDeployErrorWindowsNoNTHeader:
		case kOXTDeployErrorWindowsBadNTSignature:
		case kOXTDeployErrorWindowsBadSectionHeaderOffset:
		case kOXTDeployErrorWindowsNoSectionHeaders:
		case kOXTDeployErrorWindowsMissingSections:
		case kOXTDeployErrorWindowsNoResourceSection:
		case kOXTDeployErrorWindowsNoProjectSection:
			return "invalid windows standalone engine file";

		case kOXTDeployErrorWindowsNoPayloadSection:
			return "invalid windows installer engine file";
			
		case kOXTDeployErrorWindowsBadAppIcon:
			return "could not load app icon";
		case kOXTDeployErrorWindowsBadDocIcon:
			return "could not load doc icon";
		case kOXTDeployErrorWindowsBadManifest:
			return "could not load manifest";
		case kOXTDeployErrorWindowsBadSecuritySection:
			return "the signature of the windows standalone is not at its end";
			
		case kOXTDeployErrorLinuxNoHeader:
		case kOXTDeployErrorLinuxBadHeaderMagic:
		case kOXTDeployErrorLinuxBadHeaderType:
		case kOXTDeployErrorLinuxBadImage:
		case kOXTDeployErrorLinuxBadSectionSize:
		case kOXTDeployErrorLinuxBadSectionTable:
		case kOXTDeployErrorLinuxBadSegmentSize:
		case kOXTDeployErrorLinuxBadProgramTable:
		case kOXTDeployErrorLinuxBadStringIndex:
		case kOXTDeployErrorLinuxBadString:
		case kOXTDeployErrorLinuxNoProjectSection:
		case kOXTDeployErrorLinuxNoPayloadSection:
		case kOXTDeployErrorLinuxBadSectionOrder:
		case kOXTDeployErrorLinuxNoProjectSegment:
		case kOXTDeployErrorLinuxPayloadNotInProjectSegment:
			return "invalid linux standalone engine file";
			
		case kOXTDeployErrorMacOSXNoHeader:
		case kOXTDeployErrorMacOSXBadHeader:
		case kOXTDeployErrorMacOSXBadCommand:
		case kOXTDeployErrorMacOSXNoLinkEditSegment:
		case kOXTDeployErrorMacOSXNoProjectSegment:
		case kOXTDeployErrorMacOSXBadSegmentOrder:
		case kOXTDeployErrorMacOSXUnknownLoadCommand:
		case kOXTDeployErrorMacOSXBadCpuType:
		case kOXTDeployErrorMacOSXBadTarget:
			return "invalid mac/ios standalone engine file";

		case kOXTDeployErrorMacOSXNoPayloadSegment:
			return "invalid mac installer engine file";

		case kOXTDeployErrorEmscriptenBadStack:
			return "could not prepare startup stack";
		
		case kOXTDeployErrorTrialBannerError:
			return "could not create trial banner";
            
        case kOXTDeployErrorInvalidUuid:
            return "invalid uuid";

		case kOXTDeployErrorNoCertificate:
			return "could not load certificate";
		case kOXTDeployErrorBadCertificate:
			return "could not decode certificate";
		case kOXTDeployErrorEmptyCertificate:
			return "certificate chain empty";
		case kOXTDeployErrorNoCertificateStore:
			return "certificate stores are not supported";

		case kOXTDeployErrorNoPrivateKey:
			return "could not load private key";
		case kOXTDeployErrorBadPrivateKey:
			return "could not decode private key";

		case kOXTDeployErrorCertMismatch:
			return "private key does not match certificate";
		case kOXTDeployErrorNoPassword:
			return "no password specified";
		case kOXTDeployErrorBadPassword:
			return "bad password specified";

		case kOXTDeployErrorBadSignature:
		case kOXTDeployErrorBadString:
		case kOXTDeployErrorBadHash:
			return "signature build error";

		case kOXTDeployErrorTimestampFailed:
			return "unable to contact timestamping authority";
		case kOXTDeployErrorBadTimestamp:
			return "invalid timestamp returned";

		case kOXTDeployErrorNoArchs:
			return "no architectures left";
		case kOXTDeployErrorCannotDiet:
			return "could not remove architectures";

		default:
			break;
	}
	
	return "unknown error";
}

