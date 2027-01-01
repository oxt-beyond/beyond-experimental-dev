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

#ifndef __OXT_DEPLOY__
#define __OXT_DEPLOY__

#include "oxtio.h"
#include "license.h"

////////////////////////////////////////////////////////////////////////////////

enum OXTDeployArchitecture
{
    kOXTDeployArchitecture_Unknown,
    kOXTDeployArchitecture_I386,
    kOXTDeployArchitecture_X86_64,
    kOXTDeployArchitecture_ARMV6,
    kOXTDeployArchitecture_ARMV7,
    kOXTDeployArchitecture_ARMV7S,
    kOXTDeployArchitecture_ARM64,
    kOXTDeployArchitecture_PPC,
    kOXTDeployArchitecture_PPC64,
};

struct OXTDeployMinOSVersion
{
    // The architecture this version applies to.
    OXTDeployArchitecture architecture;
    // The version word encoded as nibbles XXXX.YY.ZZ for X.Y.Z.
    uint32_t version;
};

struct OXTDeployParameters
{
	// The path to the engine binaries to use. On Windows and Linux this should
	// be just 'engine'. On OS X, set one other or both to form a single or
	// universal architecture standalone.
	OXTAutoStringRef engine {kOXTEmptyString};
	OXTAutoStringRef engine_ppc {kOXTEmptyString};
	OXTAutoStringRef engine_x86 {kOXTEmptyString};

	// When building on Windows, this might contain an array with the versioninfo
	// fields.
	OXTAutoArrayRef version_info {kOXTEmptyArray};

    // When building for Mac/iOS, you can specify a min os version per arch
    // slice.
    OXTAutoArray<OXTDeployMinOSVersion> min_os_versions;
    
    // The root stackfile to be included in the standalone.
	OXTAutoStringRef stackfile {kOXTEmptyString};
	
    // The array of auxiliary stackfiles to be included in the standalone.
    OXTAutoArrayRef auxiliary_stackfiles {kOXTEmptyArray};

	// The array of externals to be loaded on startup by the standalone.
	OXTAutoArrayRef externals {kOXTEmptyArray};

	// The script to be executed on startup by the standalone.
	OXTAutoStringRef startup_script {kOXTEmptyString};
	
    // The list of redirection mappings
	OXTAutoArrayRef redirects {kOXTEmptyArray};

    // The list of font mappings
    OXTAutoArrayRef fontmappings {kOXTEmptyArray};

    // AL-2015-02-10: [[ Standalone Inclusions ]] The list of resource mappings.
    OXTAutoArrayRef library {kOXTEmptyArray};
    
	// On Windows, the icon files to be inserted into the resource directory.
	OXTAutoStringRef app_icon {kOXTEmptyString};
	OXTAutoStringRef doc_icon {kOXTEmptyString};

	// On Windows, the path to the manifest file to be included in the executable
	// (optional).
	OXTAutoStringRef manifest {kOXTEmptyString};

	// When building an installer, the path to the payload to be inserted
	OXTAutoStringRef payload {kOXTEmptyString};

	// If this is non-nil, it contains a file to be used to 'spill' data above
	// 4K into. It is designed for use on OS X to reduce standalone file size.
	OXTAutoStringRef spill {kOXTEmptyString};

	// The output path for the new executable.
	OXTAutoStringRef output {kOXTEmptyString};
    
    // The list of modules to include.
    OXTAutoArrayRef modules {kOXTEmptyArray};
    
    // List of architectures to retain when building universal binaries
    OXTAutoArray<OXTDeployArchitecture> architectures;
	
    // When building for Mac/iOS, there is a UUID field which can be set.
    OXTAutoStringRef uuid {kOXTEmptyString};
	
	// Creates using an array of parameters
	bool InitWithArray(OXTExecContext &ctxt, OXTArrayRef p_array);
};

Exec_stat OXTDeployToWindows(const OXTDeployParameters& p_params);
Exec_stat OXTDeployToLinux(const OXTDeployParameters& p_params);
Exec_stat OXTDeployToMacOSX(const OXTDeployParameters& p_params);
Exec_stat OXTDeployToIOS(const OXTDeployParameters& p_params, bool embedded);
Exec_stat OXTDeployToAndroid(const OXTDeployParameters& p_params);
Exec_stat OXTDeployToEmscripten(const OXTDeployParameters& p_params);

////////////////////////////////////////////////////////////////////////////////

struct OXTDeploySignParameters
{
	// The passphrase needed to decrypt any of the other files (if needed).
	OXTStringRef passphrase;

	// The path to the software publishing certificate stored in a PKCS#7
	// SignedInfo structure.
	OXTStringRef certificate;

	// The path to the private key file stored in a PKCS#8 PrivateKey
	// structure or the Microsoft PVK file format.
	OXTStringRef privatekey;

	// The path to either a PKCS#12 certificate/privatekey store. This is
	// only needed if the previous two fields are nil.
	OXTStringRef certstore;

	// The url to use for timestamping - if needed
	OXTStringRef timestamper;

	// The UTF-8 string describing the pprogram name/description
	OXTStringRef description;
	// The UTF-8 string contining the URL of the company
	OXTStringRef url;

	// The path to the executable to sign
	OXTStringRef input;

	// The outpath for the resulting signed executable
	OXTStringRef output;
	
	OXTDeploySignParameters()
	{
		passphrase	= nil;
		certificate	= nil;
		privatekey	= nil;
		certstore	= nil;
		timestamper	= nil;
		description	= nil;
		url			= nil;
		input		= nil;
		output		= nil;
	}
	
	~OXTDeploySignParameters()
	{
		if (passphrase != nil)
			OXTValueRelease(passphrase);
		if (certificate != nil)
			OXTValueRelease(certificate);
		if (privatekey != nil)
			OXTValueRelease(privatekey);
		if (certstore != nil)
			OXTValueRelease(certstore);
		if (timestamper != nil)
			OXTValueRelease(timestamper);
		if (description != nil)
			OXTValueRelease(description);
		if (url != nil)
			OXTValueRelease(url);
		if (input != nil)
			OXTValueRelease(input);
		if (output != nil)
			OXTValueRelease(output);
	}
};

bool OXTDeploySignWindows(const OXTDeploySignParameters& p_params);

////////////////////////////////////////////////////////////////////////////////

struct OXTDeployDietParameters
{
	// The input engine to process
	OXTAutoStringRef input;

	// Which architectures to keep (if present)
	OXTAutoBooleanRef keep_x86;
	OXTAutoBooleanRef keep_x86_64;
	OXTAutoBooleanRef keep_ppc;
	OXTAutoBooleanRef keep_ppc64;
	OXTAutoBooleanRef keep_arm;

	// Whether to keep symbols
	OXTAutoBooleanRef keep_debug_symbols;

	// Where to put the output
	OXTAutoStringRef output;
};

Exec_stat OXTDeployDietMacOSX(const OXTDeployDietParameters& p_params);

////////////////////////////////////////////////////////////////////////////////

Exec_stat OXTDeployExtractMacOSX(OXTStringRef p_filename, OXTStringRef p_segment, OXTStringRef p_section, void*& r_data, uint32_t& r_data_size);

////////////////////////////////////////////////////////////////////////////////

enum OXTDeployError
{
	kOXTDeployErrorNone,
	kOXTDeployErrorNoMemory,
	kOXTDeployErrorNoEngine,
	kOXTDeployErrorNoStackfile,
	kOXTDeployErrorNoAuxStackfile,
    kOXTDeployErrorNoModule,
	kOXTDeployErrorNoOutput,
	kOXTDeployErrorNoSpill,
	kOXTDeployErrorNoPayload,
	kOXTDeployErrorBadFile,
	kOXTDeployErrorBadRead,
	kOXTDeployErrorBadWrite,
	kOXTDeployErrorBadCompress,

	kOXTDeployErrorWindowsNoDOSHeader,
	kOXTDeployErrorWindowsBadDOSSignature,
	kOXTDeployErrorWindowsBadDOSHeader,
	kOXTDeployErrorWindowsNoNTHeader,
	kOXTDeployErrorWindowsBadNTSignature,
	kOXTDeployErrorWindowsBadSectionHeaderOffset,
	kOXTDeployErrorWindowsNoSectionHeaders,
	kOXTDeployErrorWindowsMissingSections,
	kOXTDeployErrorWindowsNoResourceSection,
	kOXTDeployErrorWindowsNoProjectSection,
	kOXTDeployErrorWindowsNoPayloadSection,
	kOXTDeployErrorWindowsBadAppIcon,
	kOXTDeployErrorWindowsBadDocIcon,
	kOXTDeployErrorWindowsBadManifest,
	kOXTDeployErrorWindowsBadSecuritySection,

	kOXTDeployErrorLinuxNoHeader,
	kOXTDeployErrorLinuxBadHeaderMagic,
	kOXTDeployErrorLinuxBadHeaderType,
	kOXTDeployErrorLinuxBadImage,
	kOXTDeployErrorLinuxBadSectionSize,
	kOXTDeployErrorLinuxBadSectionTable,
	kOXTDeployErrorLinuxBadSegmentSize,
	kOXTDeployErrorLinuxBadProgramTable,
	kOXTDeployErrorLinuxBadStringIndex,
	kOXTDeployErrorLinuxBadString,
	kOXTDeployErrorLinuxNoProjectSection,
	kOXTDeployErrorLinuxNoPayloadSection,
	kOXTDeployErrorLinuxBadSectionOrder,
	kOXTDeployErrorLinuxNoProjectSegment,
	kOXTDeployErrorLinuxPayloadNotInProjectSegment,

	kOXTDeployErrorMacOSXNoHeader,
	kOXTDeployErrorMacOSXBadHeader,
	kOXTDeployErrorMacOSXBadCommand,
	kOXTDeployErrorMacOSXNoLinkEditSegment,
	kOXTDeployErrorMacOSXNoProjectSegment,
	kOXTDeployErrorMacOSXNoPayloadSegment,
	kOXTDeployErrorMacOSXBadSegmentOrder,
	kOXTDeployErrorMacOSXUnknownLoadCommand,
	kOXTDeployErrorMacOSXBadCpuType,
	kOXTDeployErrorMacOSXBadTarget,

	/* An error occurred while creating the startup stack */
	kOXTDeployErrorEmscriptenBadStack,
	
	/* An error occurred with the pre-deploy step */
	kOXTDeployErrorTrialBannerError,
    
    /* The uuid field was invalid */
    kOXTDeployErrorInvalidUuid,

	// SIGN ERRORS

	kOXTDeployErrorNoCertificate,
	kOXTDeployErrorBadCertificate,
	kOXTDeployErrorEmptyCertificate,
	// A file with both the certificate and its key, which nothing here reads
	kOXTDeployErrorNoCertificateStore,
	kOXTDeployErrorNoPrivateKey,
	kOXTDeployErrorBadPrivateKey,

	// The privatekey does not match the cert
	kOXTDeployErrorCertMismatch,

	// A password is needed, but was not given
	kOXTDeployErrorNoPassword,
	// The password did not match
	kOXTDeployErrorBadPassword,

	// An error occurred while building the signature
	kOXTDeployErrorBadSignature,

	// An error occurred while trying to convert a string
	kOXTDeployErrorBadString,

	// An error occurred while trying to compute the hash
	kOXTDeployErrorBadHash,

	// An error occurred while trying to fetch a timestamp
	kOXTDeployErrorTimestampFailed,

	// An error occurred decoding the timestamp response
	kOXTDeployErrorBadTimestamp,


	// DIET ERRORS

	kOXTDeployErrorNoArchs,
	kOXTDeployErrorCannotDiet,
};

bool OXTDeployThrow(OXTDeployError status);
OXTDeployError OXTDeployCatch(void);

const char *OXTDeployErrorToString(OXTDeployError p_error);

////////////////////////////////////////////////////////////////////////////////

// The OXTDeployFileRef is an opaque type with a set of methods allowing easy
// file manipulation designed for the kinds of operations needed by the deploy
// methods. It should not be used outside of these routines.
typedef IO_handle OXTDeployFileRef;

bool OXTDeployFileOpen(OXTStringRef p_path, intenum_t p_mode, OXTDeployFileRef& r_file);
void OXTDeployFileClose(OXTDeployFileRef p_file);

bool OXTDeployFileRead(OXTDeployFileRef p_file, void *p_buffer, uint32_t p_buffer_size);
bool OXTDeployFileReadAt(OXTDeployFileRef p_file, void *p_buffer, uint32_t p_buffer_size, uint32_t p_at);
bool OXTDeployFileSeekSet(OXTDeployFileRef p_file, long p_offset);
bool OXTDeployFileCopy(OXTDeployFileRef p_dst, uint32_t p_at, OXTDeployFileRef p_src, uint32_t p_from, uint32_t p_amount);
bool OXTDeployFileWriteAt(OXTDeployFileRef p_dst, const void *p_buffer, uint32_t p_size, uint32_t p_at);
bool OXTDeployFileMeasure(OXTDeployFileRef p_file, uint32_t& r_size);

// On the systems that ask for it, this lets what was built be started as a program.
bool OXTDeployFileMakeExecutable(OXTStringRef p_path);

////////////////////////////////////////////////////////////////////////////////

void OXTDeployByteSwap32(bool p_to_network, uint32_t& p_var);
void OXTDeployByteSwapRecord(bool p_to_network, const char *p_format, void *p_data, uint32_t p_data_size);

////////////////////////////////////////////////////////////////////////////////

bool OXTDeployWriteCapsule(const OXTDeployParameters& p_params, OXTDeployFileRef p_output, uint32_t& x_offset);
bool OXTDeployWriteProject(const OXTDeployParameters& p_params, bool p_to_network, OXTDeployFileRef p_output, uint32_t p_output_offset, uint32_t& r_project_size);
bool OXTDeployWritePayload(const OXTDeployParameters& p_params, bool p_to_network, OXTDeployFileRef p_output, uint32_t p_output_offset, uint32_t& r_payload_size);

////////////////////////////////////////////////////////////////////////////////

bool OXTDeployWindowsPEHeaderOffset(OXTDeployFileRef p_file, uint32_t &r_pe_offset);
bool OXTDeployWindowsArchitecture(OXTDeployFileRef p_file, uint32_t p_pe_offset, OXTDeployArchitecture &r_platform);

////////////////////////////////////////////////////////////////////////////////

#endif
