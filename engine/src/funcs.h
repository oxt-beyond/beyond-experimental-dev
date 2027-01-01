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
   Seth Morrow (2026), Tom Perry (2026), Mark Wieder (2026) and
   Emily-Elizabeth Howard (2026); its Git history and CHANGELOG.md say what
   changed. */

//
// The functions that need the rest of the engine. Those that only work with values are in
// valuefuncs.h
//
#ifndef	FUNCTIONS_H
#define	FUNCTIONS_H

#include "valuefuncs.h"

#include "exec.h"
#include "scriptpt.h"

////////////////////////////////////////////////////////////////////////////////

class OXTArrayDecode: public OXTUnaryFunctionCtxt<OXTDataRef, OXTArrayRef, OXTArraysEvalArrayDecode, EE_ARRAYDECODE_BADSOURCE, PE_ARRAYDECODE_BADPARAM>
{
public:
    OXTArrayDecode(){}
    virtual ~OXTArrayDecode(){}

    // OXT-Beyond: bytes that arrayEncode did not make can stand for a number,
    // a text or nothing, and a script gets that. What wants an array of it
    // ("the keys of arrayDecode(tBytes)") has to see that it is none: it went
    // through it as if it were one.
    virtual void eval_ctxt(OXTExecContext& ctxt, OXTExecValue& r_value)
    {
        OXTUnaryFunctionCtxt::eval_ctxt(ctxt, r_value);
        if (!ctxt . HasError() &&
            OXTValueGetTypeCode(r_value . arrayref_value) != kOXTValueTypeCodeArray)
            r_value . type = kOXTExecValueTypeValueRef;
    }
};

class OXTArrayEncode: public OXTFunction
{
    OXTExpression *source;
    OXTExpression *version;
public:
    OXTArrayEncode()
    {
        source = version = NULL;
    }

    virtual ~OXTArrayEncode();
    virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
	virtual void eval_ctxt(OXTExecContext &, OXTExecValue &);
};

class OXTBase64Decode : public OXTUnaryFunctionCtxt<OXTStringRef, OXTDataRef, OXTFiltersEvalBase64Decode, EE_BASE64DECODE_BADSOURCE, PE_BASE64DECODE_BADPARAM>
{
public:
    virtual bool ispure(void) const { return true; }
    OXTBase64Decode() {}
    virtual ~OXTBase64Decode(){}
};

class OXTBase64Encode : public OXTUnaryFunctionCtxt<OXTDataRef, OXTStringRef, OXTFiltersEvalBase64Encode, EE_BASE64ENCODE_BADSOURCE, PE_BASE64ENCODE_BADPARAM>
{
public:
    virtual bool ispure(void) const { return true; }
    OXTBase64Encode(){}
    virtual ~OXTBase64Encode(){}
};

class OXTBinaryEncode : public OXTFunction
{
	OXTParameter *params;
public:
	OXTBinaryEncode()
	{
		params = NULL;
	}
	virtual ~OXTBinaryEncode();
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
	virtual void eval_ctxt(OXTExecContext &, OXTExecValue &);
};

class OXTBinaryDecode : public OXTFunction
{
	OXTParameter *params;
public:
	OXTBinaryDecode()
	{
		params = NULL;
	}
	virtual ~OXTBinaryDecode();
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
	virtual void eval_ctxt(OXTExecContext &, OXTExecValue &);
};

class OXTBuildNumber : public OXTConstantFunctionCtxt<integer_t, OXTEngineEvalBuildNumber>
{
public:
};

class OXTCachedUrls : public OXTConstantFunctionCtxt<OXTStringRef, OXTNetworkEvalCachedUrls>
{
public:
};

class OXTCapsLockKey : public OXTConstantFunctionCtxt<OXTNameRef, OXTInterfaceEvalCapsLockKey>
{
public:
};

class OXTClipboardFunc : public OXTConstantFunctionCtxt<OXTNameRef, OXTPasteboardEvalClipboard>
{
public:
};

class OXTCompress : public OXTUnaryFunctionCtxt<OXTDataRef, OXTDataRef, OXTFiltersEvalCompress, EE_COMPRESS_BADSOURCE, PE_COMPRESS_BADPARAM>
{
public:
    OXTCompress(){}
    virtual ~OXTCompress(){}
};

class OXTConstantNames : public OXTConstantFunctionCtxt<OXTStringRef, OXTEngineEvalConstantNames>
{
public:

};

class OXTClickChar : public OXTConstantFunctionCtxt<OXTStringRef, OXTInterfaceEvalClickChar>
{
public:
};

class OXTClickCharChunk : public OXTConstantFunctionCtxt<OXTStringRef, OXTInterfaceEvalClickCharChunk>
{
public:
};

class OXTClickChunk : public OXTConstantFunctionCtxt<OXTStringRef, OXTInterfaceEvalClickChunk>
{
public:
};

class OXTClickField : public OXTConstantFunctionCtxt<OXTStringRef, OXTInterfaceEvalClickField>
{
public:
};

class OXTClickH : public OXTConstantFunctionCtxt<integer_t, OXTInterfaceEvalClickH>
{
public:
};

class OXTClickLine : public OXTConstantFunctionCtxt<OXTStringRef, OXTInterfaceEvalClickLine>
{
public:
};

class OXTCommandArguments : public OXTFunction
{
    OXTAutoPointer<OXTExpression> argument_index;
public:
    OXTCommandArguments() :
        argument_index(nullptr)
    {
    }
    virtual Parse_stat parse(OXTScriptPoint &sp, Boolean the);
    virtual void eval_ctxt(OXTExecContext& ctxt, OXTExecValue& r_value);
};

class OXTCommandName : public OXTFunction
{
public:
    virtual void eval_ctxt(OXTExecContext& ctxt, OXTExecValue& r_value);
};

class OXTClickLoc : public OXTConstantFunctionCtxt<OXTStringRef, OXTInterfaceEvalClickLoc>
{
public:
};

class OXTClickStack : public OXTConstantFunctionCtxt<OXTStringRef, OXTInterfaceEvalClickStack>
{
public:
};

class OXTClickText : public OXTConstantFunctionCtxt<OXTStringRef, OXTInterfaceEvalClickText>
{
public:
};

class OXTClickV : public OXTConstantFunctionCtxt<integer_t, OXTInterfaceEvalClickV>
{
public:
};

class OXTColorNames : public OXTConstantFunctionCtxt<OXTStringRef, OXTInterfaceEvalColorNames>
{
public:

};

class OXTCommandNames : public OXTConstantFunctionCtxt<OXTStringRef, OXTEngineEvalCommandNames>
{
public:

};

class OXTCommandKey : public OXTConstantFunctionCtxt<OXTNameRef, OXTInterfaceEvalCommandKey>
{
public:
};

class OXTControlKey : public OXTConstantFunctionCtxt<OXTNameRef, OXTInterfaceEvalControlKey>
{
public:
};

class OXTDecompress : public OXTUnaryFunctionCtxt<OXTDataRef, OXTDataRef, OXTFiltersEvalDecompress, EE_DECOMPRESS_BADSOURCE, PE_DECOMPRESS_BADPARAM>
{
public:
    OXTDecompress(){}
    virtual ~OXTDecompress(){}
};

class OXTDiskSpace : public OXTConstantFunctionCtxt<double, OXTFilesEvalDiskSpace>
{
public:
};

class OXTDNSServers : public OXTConstantFunctionCtxt<OXTStringRef, OXTNetworkEvalDNSServers>
{
public:
};

class OXTDragDestination: public OXTConstantFunctionCtxt<OXTStringRef, OXTPasteboardEvalDragDestination>
{
public:
};

class OXTDragSource: public OXTConstantFunctionCtxt<OXTStringRef, OXTPasteboardEvalDragSource>
{
public:
};

class OXTDriverNames : public OXTConstantFunctionCtxt<OXTStringRef, OXTFilesEvalDriverNames>
{
	OXTExpression *type;
public:
	OXTDriverNames()
	{
		type = NULL;
	}
	virtual ~OXTDriverNames();
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
};

class OXTDrives : public OXTConstantFunctionCtxt<OXTStringRef, OXTFilesEvalDrives>
{
	OXTExpression *type;
public:
	OXTDrives()
	{
		type = NULL;
	}
	virtual ~OXTDrives();
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
};

class OXTDropChunk: public OXTConstantFunctionCtxt<OXTStringRef, OXTPasteboardEvalDropChunk>
{
public:
};

class OXTQTEffects : public OXTConstantFunctionCtxt<OXTStringRef, OXTMultimediaEvalQTEffects>
{
public:
};

class OXTRecordCompressionTypes: public OXTConstantFunctionCtxt<OXTStringRef, OXTMultimediaEvalRecordCompressionTypes>
{
public:
};

class OXTRecordFormats: public OXTConstantFunctionCtxt<OXTStringRef, OXTMultimediaEvalRecordFormats>
{
public:
};

class OXTRecordLoudness : public OXTConstantFunctionCtxt<integer_t, OXTMultimediaEvalRecordLoudness>
{
public:
};

class OXTEnvironment : public OXTConstantFunctionCtxt<OXTNameRef, OXTEngineEvalEnvironment>
{
public:
};

class OXTEncrypt : public OXTUnaryFunctionCtxt<OXTStringRef, OXTStringRef, OXTSecurityEvalEncrypt, EE_ENCRYPT_BADSOURCE, PE_ENCRYPT_BADPARAM>
{
public:
    OXTEncrypt(){}
    virtual ~OXTEncrypt(){}
};

class OXTEventCapsLockKey : public OXTConstantFunctionCtxt<OXTNameRef, OXTInterfaceEvalEventCapsLockKey>
{
public:
};

class OXTEventCommandKey : public OXTConstantFunctionCtxt<OXTNameRef, OXTInterfaceEvalEventCommandKey>
{
public:
};

class OXTEventControlKey : public OXTConstantFunctionCtxt<OXTNameRef, OXTInterfaceEvalEventControlKey>
{
public:
};

class OXTEventOptionKey : public OXTConstantFunctionCtxt<OXTNameRef, OXTInterfaceEvalEventOptionKey>
{
public:
};

class OXTEventShiftKey : public OXTConstantFunctionCtxt<OXTNameRef, OXTInterfaceEvalEventShiftKey>
{
public:
};

class OXTExists : public OXTFunction
{
	OXTChunk *object;
public:
	OXTExists()
	{
		object = NULL;
	}
	virtual ~OXTExists();
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
	virtual void eval_ctxt(OXTExecContext &, OXTExecValue &);
};

class OXTFileItems : public OXTFunction
{
public:
	OXTFileItems(bool p_files) : m_folder(nil), m_kind(nullptr), m_files(p_files)  {}
	virtual ~OXTFileItems();
	virtual Parse_stat parse(OXTScriptPoint &, Boolean p_is_the);
	virtual void eval_ctxt(OXTExecContext &, OXTExecValue &);
private:
	OXTExpression *m_folder;
    OXTExpression *m_kind;
    bool m_files;
};

class OXTFlushEvents : public OXTUnaryFunctionCtxt<OXTNameRef, OXTStringRef, OXTInterfaceEvalFlushEvents, EE_FLUSHEVENTS_BADTYPE, PE_FLUSHEVENTS_BADPARAM>
{
public:
    OXTFlushEvents(){}
    virtual ~OXTFlushEvents(){}
};

class OXTFocusedObject : public OXTConstantFunctionCtxt<OXTStringRef, OXTInterfaceEvalFocusedObject>
{
public:
};

class OXTFontNames : public OXTUnaryFunction
{
	OXTExpression *type;
public:
	OXTFontNames()
	{
		type = NULL;
	}
	virtual ~OXTFontNames();
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
    virtual void eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value);
};

class OXTFontLanguage : public OXTUnaryFunctionCtxt<OXTStringRef, OXTNameRef, OXTTextEvalFontLanguage, EE_FONTLANGUAGE_BADFONTNAME, PE_FONTLANGUAGE_BADPARAM>
{
public:
    OXTFontLanguage(){}
    virtual ~OXTFontLanguage(){}
};

class OXTFontSizes : public OXTUnaryFunctionCtxt<OXTStringRef, OXTStringRef, OXTTextEvalFontSizes, EE_FONTSIZES_BADFONTNAME, PE_FONTSIZES_BADPARAM>
{
public:
    OXTFontSizes(){}
    virtual ~OXTFontSizes(){}
};

class OXTFontStyles : public OXTFunction
{
	OXTExpression *fontname;
	OXTExpression *fontsize;
	// OXT-Beyond: the optional third parameter, "faces"
	OXTExpression *kind;
public:
	OXTFontStyles()
	{
		fontname = fontsize = kind = NULL;
	}
	virtual ~OXTFontStyles();
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
	virtual void eval_ctxt(OXTExecContext &, OXTExecValue &);
};

class OXTFoundChunk : public OXTConstantFunctionCtxt<OXTStringRef, OXTInterfaceEvalFoundChunk>
{
public:
};

class OXTFoundField : public OXTConstantFunctionCtxt<OXTStringRef, OXTInterfaceEvalFoundField>
{
public:
};

class OXTFoundLine : public OXTConstantFunctionCtxt<OXTStringRef, OXTInterfaceEvalFoundLine>
{
public:
};

class OXTFoundLoc : public OXTConstantFunctionCtxt<OXTStringRef, OXTInterfaceEvalFoundLoc>
{
public:
};

class OXTFoundText : public OXTConstantFunctionCtxt<OXTStringRef, OXTInterfaceEvalFoundText>
{
public:
};

class OXTFunctionNames : public OXTConstantFunctionCtxt<OXTStringRef, OXTEngineEvalFunctionNames>
{
public:
};

class OXTGlobalLoc : public OXTUnaryFunctionCtxt<OXTPoint, OXTPoint, OXTInterfaceEvalGlobalLoc, EE_GLOBALLOC_NAP, PE_GLOBALLOC_BADPOINT>
{
public:
    OXTGlobalLoc(){}
    virtual ~OXTGlobalLoc(){}
};

class OXTGlobals : public OXTConstantFunctionCtxt<OXTStringRef, OXTEngineEvalGlobalNames>
{
public:
};

class OXTHasMemory : public OXTUnaryFunctionCtxt<uinteger_t, bool, OXTLegacyEvalHasMemory, EE_HASMEMORY_BADAMOUNT, PE_HASMEMORY_BADPARAM>
{
public:
    OXTHasMemory(){}
    virtual ~OXTHasMemory(){}
};

class OXTHeapSpace : public OXTConstantFunctionCtxt<integer_t, OXTLegacyEvalHeapSpace>
{
public:
};

class OXTHostAddress : public OXTUnaryFunctionCtxt<OXTNameRef, OXTStringRef, OXTNetworkEvalHostAddress, EE_HOSTADDRESS_BADSOCKET, PE_HOSTADDRESS_BADSOCKET>
{
public:
    OXTHostAddress(){}
    virtual ~OXTHostAddress(){}
};

class OXTHostAtoN : public OXTUnaryFunctionCtxt<OXTStringRef, OXTStringRef, OXTNetworkEvalHostAddressToName, EE_HOSTATON_BADADDRESS, PE_HOSTATON_BADADDRESS>
{
public:
    OXTHostAtoN(){}
    virtual ~OXTHostAtoN(){}
};

class OXTHostName : public OXTConstantFunctionCtxt<OXTStringRef, OXTNetworkEvalHostName>
{
public:
};

class OXTHostNtoA : public OXTFunction
{
	OXTExpression *name;
	OXTExpression *message;
public:
	OXTHostNtoA()
	{
		name = NULL;
		message = NULL;
	}
	virtual ~OXTHostNtoA();
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
	virtual void eval_ctxt(OXTExecContext &, OXTExecValue &);
};

class OXTInsertScripts : public OXTConstantFunction
{
protected:
	Boolean front;
public:
	virtual void eval_ctxt(OXTExecContext &, OXTExecValue &);
};

class OXTBackScripts : public OXTInsertScripts
{
public:
	OXTBackScripts()
	{
		front = False;
	}
};

class OXTFrontScripts : public OXTInsertScripts
{
public:
	OXTFrontScripts()
	{
		front = True;
	}
};

class OXTInterrupt : public OXTConstantFunctionCtxt<bool, OXTEngineEvalInterrupt>
{
public:
};

class OXTIntersect : public OXTFunction
{
	OXTChunk *o1;
	OXTChunk *o2;
	// MW-2011-09-23: [[ Collision ]] The threshold value to use for alpha -> sharp conversion.
	OXTExpression *threshold;
public:
	OXTIntersect()
	{
		o1 = o2 = NULL;
		threshold = NULL;
	}
	virtual ~OXTIntersect();
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
	virtual void eval_ctxt(OXTExecContext &, OXTExecValue &);
};

class OXTIsoToMac : public OXTUnaryFunctionCtxt<OXTDataRef, OXTDataRef, OXTFiltersEvalIsoToMac, EE_ISOTOMAC_BADSOURCE, PE_ISOTOMAC_BADPARAM>
{
public:
    virtual bool ispure(void) const { return true; }
    OXTIsoToMac(){}
    virtual ~OXTIsoToMac(){}
};

class OXTIsNumber : public OXTUnaryFunctionCtxt<OXTStringRef, bool, OXTLegacyEvalIsNumber, EE_ISNUMBER_BADSOURCE, PE_ISNUMBER_BADPARAM>
{
public:
    virtual bool ispure(void) const { return true; }
    OXTIsNumber(){}
    virtual ~OXTIsNumber(){}
};

class OXTKeys : public OXTFunction
{
	OXTExpression *source;
	Properties which;
public:
	OXTKeys()
	{
		source = NULL;
		which = P_UNDEFINED;
	}
	virtual ~OXTKeys();
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
	virtual void eval_ctxt(OXTExecContext &, OXTExecValue &);
};

class OXTKeysDown : public OXTConstantFunctionCtxt<OXTStringRef, OXTInterfaceEvalKeysDown>
{
public:
};

class OXTLicensed : public OXTConstantFunctionCtxt<bool, OXTLegacyEvalLicensed>
{
	OXTExpression *source;
public:
	OXTLicensed()
	{
		source = NULL;
	}
	virtual ~OXTLicensed();
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
};

class OXTLocalLoc : public OXTUnaryFunctionCtxt<OXTPoint, OXTPoint, OXTInterfaceEvalLocalLoc, EE_LOCALLOC_NAP, PE_LOCALLOC_BADPOINT>
{
public:
    OXTLocalLoc(){}
    virtual ~OXTLocalLoc(){}
};

class OXTLocals : public OXTConstantFunctionCtxt<OXTStringRef, OXTEngineEvalLocalNames>
{
public:
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
};

class OXTMachine : public OXTConstantFunctionCtxt<OXTStringRef, OXTEngineEvalMachine>
{
public:
};

class OXTMacToIso : public OXTUnaryFunctionCtxt<OXTDataRef, OXTDataRef, OXTFiltersEvalMacToIso, EE_MACTOISO_BADSOURCE, PE_MACTOISO_BADPARAM>
{
public:
    virtual bool ispure(void) const { return true; }
    OXTMacToIso(){}
    virtual ~OXTMacToIso(){}
};

class OXTMainStacks : public OXTConstantFunctionCtxt<OXTStringRef, OXTInterfaceEvalMainStacks>
{
public:
};

class OXTMe : public OXTConstantFunctionCtxt<OXTStringRef, OXTEngineEvalMe>
{
public:
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
};

class OXTMenuObject : public OXTConstantFunctionCtxt<OXTStringRef, OXTLegacyEvalMenuObject>
{
public:
};

class OXTMenus : public OXTConstantFunctionCtxt<OXTStringRef, OXTLegacyEvalMenus>
{
public:
};

class OXTMouse : public OXTFunction
{
	OXTExpression *which;
public:
	OXTMouse()
	{
		which = NULL;
	}
	virtual ~OXTMouse();
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
	virtual void eval_ctxt(OXTExecContext &, OXTExecValue &);
};

class OXTMouseChar : public OXTConstantFunctionCtxt<OXTStringRef, OXTInterfaceEvalMouseChar>
{
public:
};

class OXTMouseCharChunk : public OXTConstantFunctionCtxt<OXTStringRef, OXTInterfaceEvalMouseCharChunk>
{
public:
};

class OXTMouseChunk : public OXTConstantFunctionCtxt<OXTStringRef, OXTInterfaceEvalMouseChunk>
{
public:
};

class OXTMouseClick : public OXTConstantFunctionCtxt<bool, OXTInterfaceEvalMouseClick>
{
public:
};

class OXTMouseColor : public OXTConstantFunctionCtxt<OXTColor, OXTInterfaceEvalMouseColor>
{
public:
};

class OXTMouseControl : public OXTConstantFunctionCtxt<OXTStringRef, OXTInterfaceEvalMouseControl>
{
public:
};

class OXTMouseH : public OXTConstantFunctionCtxt<integer_t, OXTInterfaceEvalMouseH>
{
public:
};

class OXTMouseLine : public OXTConstantFunctionCtxt<OXTStringRef, OXTInterfaceEvalMouseLine>
{
public:
};

class OXTMouseLoc : public OXTConstantFunctionCtxt<OXTStringRef, OXTInterfaceEvalMouseLoc>
{
public:
};

class OXTMouseStack : public OXTConstantFunctionCtxt<OXTStringRef, OXTInterfaceEvalMouseStack>
{
public:
};

class OXTMouseText : public OXTConstantFunctionCtxt<OXTStringRef, OXTInterfaceEvalMouseText>
{
public:
};

class OXTMouseV : public OXTConstantFunctionCtxt<integer_t, OXTInterfaceEvalMouseV>
{
public:
};

class OXTMovie : public OXTConstantFunctionCtxt<OXTStringRef, OXTMultimediaEvalMovie>
{
public:
};

class OXTMovingControls : public OXTConstantFunctionCtxt<OXTStringRef, OXTInterfaceEvalMovingControls>
{
public:
};

class OXTOpenFiles : public OXTConstantFunctionCtxt<OXTStringRef, OXTFilesEvalOpenFiles>
{
public:
};

class OXTOpenProcesses : public OXTConstantFunctionCtxt<OXTStringRef, OXTFilesEvalOpenProcesses>
{
public:
};

class OXTOpenProcessIds : public OXTConstantFunctionCtxt<OXTStringRef, OXTFilesEvalOpenProcessesIds>
{
public:
};

class OXTOpenSockets : public OXTConstantFunctionCtxt<OXTStringRef, OXTNetworkEvalOpenSockets>
{
public:
};

class OXTOpenStacks : public OXTConstantFunctionCtxt<OXTStringRef, OXTInterfaceEvalOpenStacks>
{
public:
};

class OXTOptionKey : public OXTConstantFunctionCtxt<OXTNameRef, OXTInterfaceEvalOptionKey>
{
public:
};

class OXTParam : public OXTUnaryFunctionCtxt<integer_t, OXTValueRef, OXTEngineEvalParam, EE_PARAM_BADINDEX, PE_PARAM_BADPARAM>
{
public:
    OXTParam(){}
    virtual ~OXTParam(){}
};

class OXTParamCount : public OXTConstantFunctionCtxt<integer_t, OXTEngineEvalParamCount>
{
public:
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
};

class OXTParams : public OXTConstantFunctionCtxt<OXTStringRef, OXTEngineEvalParams>
{
public:
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
};

class OXTPeerAddress : public OXTUnaryFunctionCtxt<OXTNameRef, OXTStringRef, OXTNetworkEvalPeerAddress, EE_HOSTADDRESS_BADSOCKET, PE_PEERADDRESS_BADSOCKET>
{
public:
    OXTPeerAddress(){}
    virtual ~OXTPeerAddress(){}
};

class OXTPendingMessages : public OXTConstantFunctionCtxt<OXTStringRef, OXTEngineEvalPendingMessages>
{
public:
};

class OXTPid : public OXTConstantFunctionCtxt<integer_t, OXTFilesEvalProcessId>
{
public:
};

class OXTPlatform : public OXTConstantFunctionCtxt<OXTNameRef, OXTEngineEvalPlatform>
{
public:
};

class OXTProcessor : public OXTConstantFunctionCtxt<OXTStringRef, OXTEngineEvalProcessor>
{
public:
};

class OXTPropertyNames : public OXTConstantFunctionCtxt<OXTStringRef, OXTEngineEvalPropertyNames>
{
public:
};

class OXTQTVersion : public OXTConstantFunctionCtxt<OXTStringRef, OXTMultimediaEvalQTVersion>
{
public:
};

class OXTTheResult : public OXTConstantFunctionCtxt<OXTValueRef, OXTEngineEvalResult>
{
public:
};

class OXTScreenColors : public OXTConstantFunctionCtxt<double, OXTInterfaceEvalScreenColors>
{
public:
};

class OXTScreenDepth : public OXTConstantFunctionCtxt<integer_t, OXTInterfaceEvalScreenDepth>
{
public:
};

class OXTScreenLoc : public OXTConstantFunctionCtxt<OXTStringRef, OXTInterfaceEvalScreenLoc>
{
public:
};

class OXTScreenName : public OXTConstantFunctionCtxt<OXTNameRef, OXTInterfaceEvalScreenName>
{
public:
};

class OXTScreenRect : public OXTFunction
{
	bool f_plural;
public:
	OXTScreenRect(bool p_plural)
		: f_plural(p_plural)
	{
	}

	virtual void eval_ctxt(OXTExecContext &, OXTExecValue &);
};

class OXTScreenType : public OXTConstantFunctionCtxt<OXTNameRef, OXTLegacyEvalScreenType>
{
public:
};

class OXTScreenVendor : public OXTConstantFunctionCtxt<OXTNameRef, OXTLegacyEvalScreenVendor>
{
public:
};

class OXTScriptLimits : public OXTConstantFunctionCtxt<OXTStringRef, OXTEngineEvalScriptLimits>
{
public:
};

class OXTSelectedButton : public OXTFunction
{
	OXTExpression *family;
	OXTChunk *object;
	Boolean bg;
public:
	OXTSelectedButton()
	{
		family = NULL;
		object = NULL;
		bg = False;
	}
	virtual ~OXTSelectedButton();
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
	virtual void eval_ctxt(OXTExecContext &, OXTExecValue &);
};

class OXTSelectedChunk : public OXTFunction
{
	OXTChunk *object;
public:
	OXTSelectedChunk()
	{
		object = NULL;
	}
	virtual ~OXTSelectedChunk();
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
	virtual void eval_ctxt(OXTExecContext &, OXTExecValue &);
};

class OXTSelectedField : public OXTConstantFunctionCtxt<OXTStringRef, OXTInterfaceEvalSelectedField>
{
public:
};

class OXTSelectedImage : public OXTConstantFunctionCtxt<OXTStringRef, OXTInterfaceEvalSelectedImage>
{
public:
};

class OXTSelectedLine : public OXTFunction
{
	OXTChunk *object;
public:
	OXTSelectedLine()
	{
		object = NULL;
	}
	virtual ~OXTSelectedLine();
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
	virtual void eval_ctxt(OXTExecContext &, OXTExecValue &);
};

class OXTSelectedLoc : public OXTFunction
{
	OXTChunk *object;
public:
	OXTSelectedLoc()
	{
		object = NULL;
	}
	virtual ~OXTSelectedLoc();
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
	virtual void eval_ctxt(OXTExecContext &, OXTExecValue &);
};

class OXTSelectedObject : public OXTConstantFunctionCtxt<OXTStringRef, OXTInterfaceEvalSelectedObject>
{
public:
};

class OXTSelectedText : public OXTFunction
{
	OXTChunk *object;
public:
	OXTSelectedText()
	{
		object = NULL;
	}
	virtual ~OXTSelectedText();
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
	virtual void eval_ctxt(OXTExecContext &, OXTExecValue &);
};

class OXTShell : public OXTUnaryFunctionCtxt<OXTStringRef, OXTStringRef, OXTFilesEvalShell, EE_SHELL_BADSOURCE, PE_SHELL_BADPARAM>
{
public:
    OXTShell(){}
    virtual ~OXTShell(){}
};

class OXTShiftKey : public OXTConstantFunctionCtxt<OXTNameRef, OXTInterfaceEvalShiftKey>
{
public:
};

class OXTSound : public OXTConstantFunctionCtxt<OXTStringRef, OXTMultimediaEvalSound>
{
public:
};

class OXTStacks : public OXTConstantFunctionCtxt<OXTStringRef, OXTInterfaceEvalStacks>
{
public:
};

class OXTStackSpace : public OXTConstantFunctionCtxt<integer_t, OXTLegacyEvalStackSpace>
{
public:
};

class OXTSysError : public OXTConstantFunctionCtxt<uinteger_t, OXTEngineEvalSysError>
{
public:
};

class OXTSystemVersion : public OXTConstantFunctionCtxt<OXTStringRef, OXTEngineEvalSystemVersion>
{
public:
};

class OXTTarget : public OXTConstantFunction
{
	Boolean contents;
public:
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
	virtual void eval_ctxt(OXTExecContext &, OXTExecValue &);
};

// MW-2008-11-05: [[ Owner Reference ]] The owner function syntax class.
class OXTOwner : public OXTFunction
{
	OXTChunk *object;
public:
	OXTOwner(void)
	{
		object = NULL;
	}
	~OXTOwner(void);
	virtual Parse_stat parse(OXTScriptPoint&, Boolean the);
	virtual void eval_ctxt(OXTExecContext &, OXTExecValue &);
};

class OXTTempName : public OXTConstantFunctionCtxt<OXTStringRef, OXTFilesEvalTempName>
{
public:
};

class OXTTopStack : public OXTFunction
{
	OXTExpression *which;
public:
	OXTTopStack()
	{
		which = NULL;
	}
	virtual ~OXTTopStack();
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
	virtual void eval_ctxt(OXTExecContext &, OXTExecValue &);
};

class OXTUniDecode : public OXTFunction
{
	OXTExpression *source;
	OXTExpression *language;
public:
	OXTUniDecode()
	{
		source = NULL;
		language = NULL;
	}
	virtual ~OXTUniDecode();
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
	virtual void eval_ctxt(OXTExecContext &, OXTExecValue &);
};

class OXTUniEncode : public OXTFunction
{
	OXTExpression *source;
	OXTExpression *language;
public:
	OXTUniEncode()
	{
		source = NULL;
		language = NULL;
	}
	virtual ~OXTUniEncode();
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
	virtual void eval_ctxt(OXTExecContext &, OXTExecValue &);
};

class OXTUrlDecode : public OXTUnaryFunctionCtxt<OXTStringRef, OXTStringRef, OXTFiltersEvalUrlDecode, EE_URLDECODE_BADSOURCE, PE_URLDECODE_BADPARAM>
{
public:
    virtual bool ispure(void) const { return true; }
    OXTUrlDecode(){}
    virtual ~OXTUrlDecode(){}
};

class OXTUrlEncode : public OXTUnaryFunctionCtxt<OXTStringRef, OXTStringRef, OXTFiltersEvalUrlEncode, EE_URLENCODE_BADSOURCE, PE_URLENCODE_BADPARAM>
{
public:
    virtual bool ispure(void) const { return true; }
    OXTUrlEncode(){}
    virtual ~OXTUrlEncode(){}
};

class OXTUrlStatus : public OXTUnaryFunctionCtxt<OXTStringRef, OXTStringRef, OXTNetworkEvalUrlStatus, EE_URLSTATUS_BADSOURCE, PE_URLSTATUS_BADPARAM>
{
public:
    OXTUrlStatus(){}
    virtual ~OXTUrlStatus(){}
};

class OXTValue : public OXTFunction
{
	OXTExpression *source;
	OXTChunk *object;
public:
	OXTValue()
	{
		source = NULL;
		object = NULL;
	}
	virtual ~OXTValue();
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
	virtual void eval_ctxt(OXTExecContext &, OXTExecValue &);
};

class OXTVariables : public OXTConstantFunctionCtxt<OXTStringRef, OXTEngineEvalVariableNames>
{
public:
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
};

class OXTVersion : public OXTConstantFunctionCtxt<OXTNameRef, OXTEngineEvalVersion>
{
public:
};

class OXTWaitDepth : public OXTConstantFunctionCtxt<integer_t, OXTInterfaceEvalWaitDepth>
{
public:
};

class OXTWithin : public OXTFunction
{
	OXTChunk *object;
	OXTExpression *point;
public:
	OXTWithin()
	{
		object = NULL;
		point = NULL;
	}
	virtual ~OXTWithin();
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
    virtual void eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value);
};

// platform specific functions in funcs.cpp

class OXTMCISendString : public OXTFunction
{
	OXTExpression *string;
public:
	OXTMCISendString()
	{
		string = NULL;
	}
	virtual ~OXTMCISendString();
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
    virtual void eval_ctxt(OXTExecContext& ctxt, OXTExecValue &r_value);
};

class OXTDeleteRegistry : public OXTUnaryFunctionCtxt<OXTStringRef, bool, OXTFilesEvalDeleteRegistry, EE_SETREGISTRY_BADEXP, PE_SETREGISTRY_BADPARAM>
{
public:
    OXTDeleteRegistry(){}
    virtual ~OXTDeleteRegistry(){}
};

class OXTListRegistry : public OXTUnaryFunctionCtxt<OXTStringRef, OXTStringRef, OXTFilesEvalListRegistry, EE_SETREGISTRY_BADEXP, PE_SETREGISTRY_BADPARAM>
{
public:
    OXTListRegistry(){}
    virtual ~OXTListRegistry(){}
};

class OXTQueryRegistry : public OXTFunction
{
	OXTExpression *key;
	OXTExpression *type;
public:
	OXTQueryRegistry()
	{
		key = type = NULL;
	}
	virtual ~OXTQueryRegistry();
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
	virtual void eval_ctxt(OXTExecContext &, OXTExecValue &);
};

class OXTSetRegistry : public OXTFunction
{
	OXTExpression *key;
	OXTExpression *value;
	OXTExpression *type;
public:
	OXTSetRegistry()
	{
		key = value = type = NULL;
	}
	virtual ~OXTSetRegistry();
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
	virtual void eval_ctxt(OXTExecContext &, OXTExecValue &);
};

class OXTCopyResource : public OXTFunction
{
	OXTExpression *source;
	OXTExpression *dest;
	OXTExpression *type;
	OXTExpression *name;
	OXTExpression *newid;
public:
	OXTCopyResource()
	{
		source = dest = type = name = newid = NULL;
	}
	virtual ~OXTCopyResource();
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
	virtual void eval_ctxt(OXTExecContext &, OXTExecValue &);
};

class OXTDeleteResource : public OXTFunction
{
	OXTExpression *source;
	OXTExpression *type;
	OXTExpression *name;
public:
	OXTDeleteResource()
	{
		source = type = name = NULL;
	}
	virtual ~OXTDeleteResource();
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
	virtual void eval_ctxt(OXTExecContext &, OXTExecValue &);
};

class OXTGetResource : public OXTFunction
{
	OXTExpression *source;
	OXTExpression *type;
	OXTExpression *name;
public:
	OXTGetResource()
	{
		source = type = name = NULL;
	}
	virtual ~OXTGetResource();
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
	virtual void eval_ctxt(OXTExecContext &, OXTExecValue &);
};

class OXTGetResources : public OXTFunction
{
	OXTExpression *source;
	OXTExpression *type;
public:
	OXTGetResources()
	{
		source = type = NULL;
	}
	virtual ~OXTGetResources();
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
	virtual void eval_ctxt(OXTExecContext &, OXTExecValue &e);
};

class OXTSetResource : public OXTFunction
{
	OXTExpression *source;
	OXTExpression *type;
	OXTExpression *id;
	OXTExpression *name;
	OXTExpression *flags;
	OXTExpression *value;
public:
	OXTSetResource()
	{
		source = type = id = name = flags = value = NULL;
	}
	virtual ~OXTSetResource();
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
	virtual void eval_ctxt(OXTExecContext &, OXTExecValue &);
};

class OXTSpecialFolderPath : public OXTUnaryFunctionCtxt<OXTStringRef, OXTStringRef, OXTFilesEvalSpecialFolderPath, EE_SPECIALFOLDERPATH_BADPARAM, PE_SPECIALFOLDERPATH_BADTYPE>
{
public:
    OXTSpecialFolderPath(){}
    virtual ~OXTSpecialFolderPath(){}
};

class OXTShortFilePath : public OXTUnaryFunctionCtxt<OXTStringRef, OXTStringRef, OXTFilesEvalShortFilePath, EE_SHORTFILEPATH_BADSOURCE, PE_SHORTFILEPATH_BADPARAM>
{
public:
    OXTShortFilePath(){}
    virtual ~OXTShortFilePath(){}
};

class OXTLongFilePath : public OXTUnaryFunctionCtxt<OXTStringRef, OXTStringRef, OXTFilesEvalLongFilePath, EE_LONGFILEPATH_BADSOURCE, PE_LONGFILEPATH_BADPARAM>
{
public:
    OXTLongFilePath(){}
    virtual ~OXTLongFilePath(){}
};

class OXTAlternateLanguages : public OXTConstantFunctionCtxt<OXTStringRef, OXTScriptingEvalAlternateLanguages>
{
public:
};

class OXTAliasReference: public OXTUnaryFunctionCtxt<OXTStringRef, OXTStringRef, OXTFilesEvalAliasReference, EE_ALIASREFERENCE_BADSOURCE, PE_ALIASREFERENCE_BADPARAM>
{
public:
    OXTAliasReference(){}
    virtual ~OXTAliasReference(){}
};

class OXTCipherNames : public OXTConstantFunctionCtxt<OXTStringRef, OXTSecurityEvalCipherNames>
{
public:
};

// Math functions in funcsm.cpp

class OXTMD5Digest : public OXTUnaryFunctionCtxt<OXTDataRef, OXTDataRef, OXTFiltersEvalMD5Digest, EE_MD5DIGEST_BADSOURCE, PE_MD5DIGEST_BADPARAM>
{
public:
    virtual bool ispure(void) const { return true; }
	OXTMD5Digest(){}
	virtual ~OXTMD5Digest(){}
};

class OXTSHA1Digest : public OXTUnaryFunctionCtxt<OXTDataRef, OXTDataRef, OXTFiltersEvalSHA1Digest, EE_SHA1DIGEST_BADSOURCE, PE_SHA1DIGEST_BADPARAM>
{
public:
    virtual bool ispure(void) const { return true; }
	OXTSHA1Digest(){}
	virtual ~OXTSHA1Digest(){}
};

class OXTMessageDigestFunc: public OXTFunction
{
	OXTAutoPointer<OXTExpression> m_data;
	OXTAutoPointer<OXTExpression> m_type;

public:
	virtual ~OXTMessageDigestFunc(void) {};
	virtual Parse_stat parse(OXTScriptPoint &sp, Boolean the);
    virtual void eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value);
};

class OXTStdDev : public OXTParamFunctionCtxt<OXTMathEvalSampleStdDev, EE_STDDEV_BADSOURCE, PE_STDDEV_BADPARAM>
{
public:
    virtual bool ispure(void) const { return true; }
    OXTStdDev(){}
    virtual ~OXTStdDev(){}
};

class OXTTextHeightSum : public OXTFunction
{
	OXTChunk *object;
public:
	OXTTextHeightSum()
	{
		object = NULL;
	}
	virtual ~OXTTextHeightSum();
	virtual Parse_stat parse(OXTScriptPoint &, Boolean the);
	virtual void eval_ctxt(OXTExecContext &, OXTExecValue &);
};

// MDW-2014-08-23 : [[ feature_floor ]]

class OXTHTTPProxyForURL: public OXTFunction
{
	OXTExpression *url;
	OXTExpression *host;
	OXTExpression *pac;

public:
	OXTHTTPProxyForURL(void)
	{
		url = NULL;
		host = NULL;
		pac = NULL;
	}

	virtual ~OXTHTTPProxyForURL(void);

	virtual Parse_stat parse(OXTScriptPoint& sp, Boolean the);
	virtual void eval_ctxt(OXTExecContext &, OXTExecValue &);
};

class OXTRandomBytes: public OXTUnaryFunctionCtxt<uinteger_t, OXTDataRef, OXTSecurityEvalRandomBytes, EE_RANDOMBYTES_BADCOUNT, PE_RANDOMBYTES_BADPARAM>
{
public:
    OXTRandomBytes(void){}
    virtual ~OXTRandomBytes(void){}
};

// MW-2012-10-08: [[ HitTest ]] controlAtLoc and controlAtScreenLoc function.
class OXTControlAtLoc: public OXTUnaryFunction
{
    OXTExpression *location;
	bool is_screen : 1;
	
public:
    OXTControlAtLoc(bool p_is_screen)
    {
        location = NULL;
		is_screen = p_is_screen;
	}
	
    virtual ~OXTControlAtLoc();
    Parse_stat parse(OXTScriptPoint &sp, Boolean the);
    virtual void eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value);
};

// MW-20113-05-08: [[ Uuid ]] The uuid generation function.
class OXTUuidFunc: public OXTFunction
{
	OXTExpression *type;
	OXTExpression *namespace_id;
	OXTExpression *name;
	
public:
	OXTUuidFunc(void)
	{
		type = nil;
		namespace_id = nil;
		name = nil;
	}
	
	virtual ~OXTUuidFunc(void);
	virtual Parse_stat parse(OXTScriptPoint &sp, Boolean the);
    virtual void eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value);
};

// MERG-2013-08-14: [[ MeasureText ]] Measure text relative to the effective font on an object
class OXTMeasureText: public OXTFunction
{
    OXTChunk *m_object;
    OXTExpression *m_text;
    OXTExpression *m_mode;
    bool m_is_unicode;
    
public:
    OXTMeasureText(bool p_is_unicode)
    {
        m_object = nil;
        m_text = nil;
        m_mode = nil;
        m_is_unicode = p_is_unicode;
    }
    
    virtual ~OXTMeasureText(void);
	virtual Parse_stat parse(OXTScriptPoint &sp, Boolean the);
    virtual void eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value);
};

#endif

