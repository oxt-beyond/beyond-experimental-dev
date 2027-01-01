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

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"

#include "hndlrlst.h"
#include "scriptpt.h"
#include "handler.h"
#include "param.h"
#include "funcs.h"
#include "chunk.h"
#include "object.h"
#include "field.h"
#include "image.h"
#include "button.h"
#include "card.h"
#include "stack.h"
#include "aclip.h"
#include "player.h"
#include "dispatch.h"
#include "stacklst.h"
#include "sellst.h"
#include "util.h"
#include "date.h"
#include "regex.h"
#include "scriptenvironment.h"
#include "securemode.h"
#include "osspec.h"

#include "socket.h"
#include "oxtssl.h"

#include "license.h"
#include "mode.h"
#include "stacksecurity.h"
#include "uuid.h"
#include "font.h"

#include "exec.h"

#include "resolution.h"

////////////////////////////////////////////////////////////////////////////////

Parse_stat OXTFunction::parsetarget(OXTScriptPoint &sp, Boolean the,
                                   Boolean needone, OXTChunk *&object)
{
	initpoint(sp);
	if (sp.skip_token(SP_FACTOR, TT_OF) == PS_NORMAL)
	{
		object = new (nothrow) OXTChunk(False);
		if (object->parse(sp, False) != PS_NORMAL)
		{
			sp.adderror(PE_FUNCTION_BADOBJECT);
			return PS_ERROR;
		}
	}
	else
		if (needone || !the)
		{
			if (sp.skip_token(SP_FACTOR, TT_LPAREN) != PS_NORMAL)
			{
				sp.adderror(PE_FACTOR_NOLPAREN);
				return PS_ERROR;
			}
			if (!needone && sp.skip_token(SP_FACTOR, TT_RPAREN) == PS_NORMAL)
				return PS_NORMAL;
			object = new (nothrow) OXTChunk(False);
			if (object->parse(sp, False) != PS_NORMAL)
			{
				sp.adderror(PE_FUNCTION_BADOBJECT);
				return PS_ERROR;
			}
			if (sp.skip_token(SP_FACTOR, TT_RPAREN) != PS_NORMAL)
			{
				sp.adderror(PE_FACTOR_NORPAREN);
				return PS_ERROR;
			}
		}
	return PS_NORMAL;
}

////

OXTArrayEncode::~OXTArrayEncode()
{
	delete source;
    delete version;
}

Parse_stat OXTArrayEncode::parse(OXTScriptPoint &sp, Boolean the)
{
	if (get1or2params(sp, &source, &version, the) != PS_NORMAL)
	{
		sp.adderror(PE_ARRAYENCODE_BADPARAM);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTArrayEncode::eval_ctxt(OXTExecContext& ctxt, OXTExecValue& r_value)
{    
    OXTAutoArrayRef t_array;
    if (!ctxt . EvalExprAsArrayRef(source, EE_ARRAYENCODE_BADSOURCE, &t_array))
        return;
    
    // AL-2014-05-15: [[ Bug 12203 ]] Add version parameter to arrayEncode, to allow
    //  version 7.0 variant to preserve unicode.
    OXTAutoStringRef t_version;
    if (!ctxt . EvalOptionalExprAsNullableStringRef(version, EE_ARRAYENCODE_BADSOURCE, &t_version))
        return;
    
	OXTArraysEvalArrayEncode(ctxt, *t_array, *t_version, r_value . dataref_value);
    
    if (!ctxt . HasError())
        r_value . type = kOXTExecValueTypeDataRef;
}

OXTBinaryDecode::~OXTBinaryDecode()
{
	while (params != NULL)
	{
		OXTParameter *tparams = params;
		params = params->getnext();
		delete tparams;
	}
}

Parse_stat OXTBinaryDecode::parse(OXTScriptPoint &sp, Boolean the)
{
	if (getparams(sp, &params) != PS_NORMAL || params == NULL)
	{
		sp.adderror(PE_BINARYD_BADPARAM, line, pos);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTBinaryDecode::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    OXTAutoStringRef t_format;
    OXTAutoValueRef t_format_valueref;
	OXTParameter *t_params = nil;
    
    if (!params->eval(ctxt, &t_format_valueref) || !ctxt . ConvertToString(*t_format_valueref, &t_format))
	{
		ctxt . LegacyThrow(EE_BINARYD_BADSOURCE);
		return;
	}
    
    OXTAutoValueRef t_data_valueref;
    OXTAutoDataRef t_data;
    if (params->getnext() != nil)
	{
		if (!params->getnext()->eval(ctxt, &t_data_valueref) || !ctxt .ConvertToData(*t_data_valueref, &t_data))
		{
			ctxt . LegacyThrow(EE_BINARYD_BADPARAM);
			return;
		}
		t_params = params->getnext()->getnext();
	}
    uinteger_t t_result_count = 0;
    
	for (OXTParameter *p = t_params; p != nil; p = p->getnext())
		t_result_count++;
    
	OXTAutoValueRefArray t_results;
	/* UNCHECKED */ t_results.New(t_result_count);
    
    OXTFiltersEvalBinaryDecode(ctxt, *t_format, *t_data, *t_results, t_result_count, r_value . int_value);
    r_value . type = kOXTExecValueTypeInt;

    if (!ctxt.HasError())
    {
        uinteger_t t_skipped;
        t_skipped = 0;
        for (uindex_t i = 0; i < t_result_count && (integer_t) i < r_value . int_value; i++)
        {
            if (t_results[i] != nil)
            {
                // AL-2014-09-09: [[ Bug 13359 ]] Make sure containers are used in case a param is a handler variable
                // AL-2014-09-18: [[ Bug 13465 ]] Use auto class to prevent memory leak
                OXTContainer t_container;
                if (!t_params->evalcontainer(ctxt, t_container))
                {
                    ctxt . LegacyThrow(EE_BINARYD_BADDEST);
                    return;
                }
                
                /* UNCHECKED */ t_container.set_valueref(t_results[i]);
            }
            else
            {
                t_skipped++;
            }
            t_params = t_params->getnext();
        }
        
        // Account for the skipped ("x") parameters
        if ((integer_t) t_skipped >= r_value . int_value)
            r_value . int_value = 0;
        else
            r_value . int_value -= t_skipped;
    }
}

OXTBinaryEncode::~OXTBinaryEncode()
{
	while (params != NULL)
	{
		OXTParameter *tparams = params;
		params = params->getnext();
		delete tparams;
	}
}

Parse_stat OXTBinaryEncode::parse(OXTScriptPoint &sp, Boolean the)
{
	if (getparams(sp, &params) != PS_NORMAL || params == NULL)
	{
		sp.adderror(PE_BINARYE_BADPARAM, line, pos);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTBinaryEncode::eval_ctxt(OXTExecContext& ctxt, OXTExecValue& r_value)
{
    OXTAutoValueRef t_format_valueref;
    OXTAutoStringRef t_format;
	OXTAutoValueRefArray t_values;
	uindex_t t_value_count = 0;
    if (!params->eval(ctxt, &t_format_valueref) || !ctxt . ConvertToString(*t_format_valueref, &t_format))
	{
		ctxt . LegacyThrow(EE_BINARYE_BADSOURCE);
		return;
	}
    OXTParameter *t_params = params->getnext();
	for (OXTParameter *p = t_params; p != nil; p = p->getnext())
		t_value_count++;
    
	/* UNCHECKED */ t_values.New(t_value_count);
	for (uindex_t i = 0; i < t_value_count; i++)
	{
		if (!t_params->eval(ctxt, t_values[i]))
		{
			ctxt . LegacyThrow(EE_BINARYE_BADPARAM);
			return;
		}
        
		t_params = t_params->getnext();
	}

    OXTFiltersEvalBinaryEncode(ctxt, *t_format, *t_values, t_value_count, r_value . dataref_value);
    r_value . type = kOXTExecValueTypeDataRef;
}

Parse_stat OXTCommandArguments::parse(OXTScriptPoint &sp, Boolean the)
{
    if (!get0or1param(sp, &(&argument_index), the))
    {
        sp.adderror(PE_FACTOR_BADPARAM, line, pos);
        return PS_ERROR;
    }

    return PS_NORMAL;
}

void OXTCommandArguments::eval_ctxt(OXTExecContext& ctxt, OXTExecValue& r_value)
{
    // If no parameter has been provided, then we return the list of parameters
    //  as an array.
    if (*argument_index == nullptr)
    {
        OXTEngineEvalCommandArguments(ctxt, r_value.arrayref_value);
        r_value.type = kOXTExecValueTypeArrayRef;
    }
    else
    {
        uinteger_t t_index;
        if (!ctxt . EvalExprAsUInt(*argument_index, EE_COMMANDARGUMENTS_BADPARAM, t_index))
            return;

        OXTEngineEvalCommandArgumentAtIndex(ctxt, t_index, r_value . stringref_value);
        r_value.type = kOXTExecValueTypeStringRef;
    }
}

void OXTCommandName::eval_ctxt(OXTExecContext& ctxt, OXTExecValue& r_value)
{
    OXTEngineEvalCommandName(ctxt, r_value.stringref_value);
    r_value.type = kOXTExecValueTypeStringRef;
}

OXTDriverNames::~OXTDriverNames()
{
	delete type;
}

Parse_stat OXTDriverNames::parse(OXTScriptPoint &sp, Boolean the)
{
	if (!the)
	{
		if (get0or1param(sp, &type, the) != PS_NORMAL)
		{
			sp.adderror(PE_DRIVERNAMES_BADPARAM);
			return PS_ERROR;
		}
	}
	else
		initpoint(sp);
	return PS_NORMAL;
}

OXTDrives::~OXTDrives()
{
	delete type;
}

Parse_stat OXTDrives::parse(OXTScriptPoint &sp, Boolean the)
{
	if (!the)
	{
		if (get0or1param(sp, &type, the) != PS_NORMAL)
		{
			sp.adderror(PE_DRIVES_BADPARAM);
			return PS_ERROR;
		}
	}
	else
		initpoint(sp);
	return PS_NORMAL;
}

OXTExists::~OXTExists()
{
	delete object;
}

Parse_stat OXTExists::parse(OXTScriptPoint &sp, Boolean the)
{
	return parsetarget(sp, the, True, object);
}

void OXTExists::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
	OXTInterfaceEvalThereIsAnObject(ctxt, object, r_value . bool_value);
    r_value . type = kOXTExecValueTypeBool;
}

OXTFileItems::~OXTFileItems()
{
	delete m_folder;
    delete m_kind;
}

Parse_stat
OXTFileItems::parse(OXTScriptPoint & sp, Boolean p_is_the)
{
	if (p_is_the)
	{
		initpoint(sp);
	}
	else
	{
		if (PS_NORMAL != get0or1or2params(sp, &m_folder, &m_kind, p_is_the))
		{
			sp.adderror(m_files ? PE_FILES_BADPARAM : PE_FOLDERS_BADPARAM);
			return PS_ERROR;
		}
	}
	return PS_NORMAL;
}

void
OXTFileItems::eval_ctxt(OXTExecContext & ctxt, OXTExecValue & r_value)
{
    OXTAutoStringRef t_folder;
    bool t_is_detailed = false;
    bool t_is_utf8 = false;
    if (m_folder)
    {
		if (!ctxt.EvalExprAsStringRef(m_folder, m_files ? EE_FILES_BADFOLDER : EE_FOLDERS_BADFOLDER, &t_folder))
			return;

        if (m_kind != nullptr)
        {
            OXTAutoStringRef t_kind;
            if (!ctxt.EvalExprAsStringRef(m_kind, m_files ? EE_FILES_BADKIND : EE_FOLDERS_BADKIND, &t_kind))
            {
                return;
            }
            if (!OXTStringIsEmpty(*t_kind))
            {
                if (OXTStringIsEqualToCString(*t_kind, "detailed", kOXTStringOptionCompareCaseless))
                {
                    t_is_detailed = true;
                }
                else if (OXTStringIsEqualToCString(*t_kind, "detailed-utf8", kOXTStringOptionCompareCaseless))
                {
                    t_is_detailed = true;
                    t_is_utf8 = true;
                }
                else
                {
                    ctxt.LegacyThrow(m_files ? EE_FILES_BADKIND : EE_FOLDERS_BADKIND);
                    return;
                }
            }
        }
    }
    
    r_value.type = kOXTExecValueTypeStringRef;
    OXTFilesEvalFileItemsOfDirectory(ctxt, *t_folder, m_files, t_is_detailed, t_is_utf8, r_value.stringref_value);
}

OXTFontNames::~OXTFontNames()
{
	delete type;
}

Parse_stat OXTFontNames::parse(OXTScriptPoint &sp, Boolean the)
{
	if (!the)
	{
		if (get0or1param(sp, &type, the) != PS_NORMAL)
		{
			sp.adderror(PE_FONTNAMES_BADPARAM);
			return PS_ERROR;
		}
	}
	else
		initpoint(sp);
	return PS_NORMAL;
}

void OXTFontNames::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
	OXTAutoStringRef t_type;
    OXTAutoStringRef t_result;
    if (!ctxt . EvalOptionalExprAsStringRef(type, kOXTEmptyString, EE_FONTNAMES_BADTYPE, &t_type))
        return;

    OXTTextEvalFontNames(ctxt, *t_type, &t_result);

    if (!ctxt . HasError())
    {
        r_value . type = kOXTExecValueTypeStringRef;
        r_value . stringref_value = OXTValueRetain(*t_result);
    }
}

OXTFontStyles::~OXTFontStyles()
{
	delete fontname;
	delete fontsize;
	delete kind;
}

// OXT-Beyond: fontStyles(fontName, fontSize, "faces") gives the names of the
//   font's faces ("Regular", "Light", "Bold Italic", ...), which a textFont
//   names with the family's name before them (fontNames("faces")). A third
//   parameter was an error before, so no script that compiled reads
//   differently; with two, or a third that is not "faces", it gives what it
//   gave (LiveCode bug 10650: "plain" alone, mostly, on a Mac).
Parse_stat OXTFontStyles::parse(OXTScriptPoint &sp, Boolean the)
{
	if (get2or3params(sp, &fontname, &fontsize, &kind) != PS_NORMAL)
	{
		sp.adderror(PE_FONTSTYLES_BADPARAM);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTFontStyles::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    OXTAutoStringRef t_fontname;
    if (!ctxt . EvalExprAsStringRef(fontname, EE_FONTSTYLES_BADFONTNAME, &t_fontname))
        return;
    uinteger_t fsize;
    if (!ctxt . EvalExprAsStrictUInt(fontsize, EE_FONTSTYLES_BADFONTSIZE, fsize))
        return;

    OXTAutoStringRef t_kind;
    if (!ctxt . EvalOptionalExprAsStringRef(kind, kOXTEmptyString, EE_FONTSTYLES_BADFONTNAME, &t_kind))
        return;
    if (OXTStringIsEqualToCString(*t_kind, "faces", kOXTCompareCaseless))
    {
        OXTTextEvalFontFaces(ctxt, *t_fontname, r_value . stringref_value);
        r_value . type = kOXTExecValueTypeStringRef;
        return;
    }
    
	OXTTextEvalFontStyles(ctxt, *t_fontname, fsize, r_value . stringref_value);
    r_value . type = kOXTExecValueTypeStringRef;
}

OXTHostNtoA::~OXTHostNtoA()
{
	delete name;
	delete message;
}

Parse_stat OXTHostNtoA::parse(OXTScriptPoint &sp, Boolean the)
{
	if (get1or2params(sp, &name, &message, the) != PS_NORMAL)
	{
		sp.adderror(PE_HOSTNTOA_BADNAME);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTHostNtoA::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    OXTAutoStringRef t_hostname;
    if (!ctxt . EvalExprAsStringRef(name, EE_HOSTNTOA_BADNAME, &t_hostname))
        return;
    
	OXTNewAutoNameRef t_message;
    if (!ctxt . EvalOptionalExprAsNameRef(message, kOXTEmptyName, EE_OPEN_BADMESSAGE, &t_message))
        return;

	OXTNetworkEvalHostNameToAddress(ctxt, *t_hostname, *t_message, r_value . stringref_value);
    r_value . type = kOXTExecValueTypeStringRef;
}

void OXTInsertScripts::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
	if (front)
		OXTEngineEvalFrontScripts(ctxt, r_value .stringref_value);
	else
		OXTEngineEvalBackScripts(ctxt, r_value . stringref_value);
    
    r_value . type = kOXTExecValueTypeStringRef;
}

OXTIntersect::~OXTIntersect()
{
	delete o1;
	delete o2;

	// MW-2011-10-08: [[ Bug ]] Make sure we delete the threshold parameter to stop a
	//   memory leak.
	delete threshold;
}

Parse_stat OXTIntersect::parse(OXTScriptPoint &sp, Boolean the)
{
	initpoint(sp);
	if (sp.skip_token(SP_FACTOR, TT_LPAREN) != PS_NORMAL)
	{
		sp.adderror(PE_FACTOR_NOLPAREN);
		return PS_ERROR;
	}
	
	o1 = new (nothrow) OXTChunk(False);
	o2 = new (nothrow) OXTChunk(False);
	
	Symbol_type stype;
	if (o1->parse(sp, False) != PS_NORMAL
	        || sp.next(stype) != PS_NORMAL || stype != ST_SEP
	        || o2->parse(sp, False) != PS_NORMAL)
	{
		sp.adderror(PE_INTERSECT_NOOBJECT);
		return PS_ERROR;
	}
	
	// MW-2011-09-20: [[ Collision ]] Add an optional parameter for the type of intersection.
	if (sp . next(stype) == PS_NORMAL)
	{
		if (stype == ST_SEP)
		{
			if (sp.parseexp(False, False, &threshold) != PS_NORMAL)
			{
				sp.adderror(PE_INTERSECT_NOOBJECT);
				return PS_ERROR;
			}
		}
		else
		{
			// MW-2011-09-23: [[ Bug ]] If we didn't find a sep, then backup.
			sp . backup();
		}
	}
	
	if (sp.skip_token(SP_FACTOR, TT_RPAREN) != PS_NORMAL)
	{
		sp.adderror(PE_FACTOR_NORPAREN);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTIntersect::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
	OXTObjectPtr t_object_a, t_object_b;
	std::vector<OXTObjectHandle> t_there;

	bool t_found = o1->getobj(ctxt, t_object_a, True);
	if (t_found)
	{
		t_there . emplace_back(t_object_a . object);
		t_found = o2->getobj(ctxt, t_object_b, True);
	}
	if (!t_found)
	{
		ctxt . LegacyThrow(EE_INTERSECT_NOOBJECT);
		return;
	}
	t_there . emplace_back(t_object_b . object);
	
    OXTAutoStringRef t_threshold;
    if (threshold != nil &&
        !ctxt . EvalExprAsStringRef(threshold, EE_INTERSECT_BADTHRESHOLD, &t_threshold))
        return;
    
	// OXT-Beyond: (what says the second object, or the threshold, can delete one)
	if (!ctxt . EnsureObjectsAreThere(t_there, EE_INTERSECT_NOOBJECT))
		return;
    
	if (threshold != nil)
	{
		
		OXTInterfaceEvalIntersectWithThreshold(ctxt, t_object_a, t_object_b, *t_threshold, r_value . bool_value);
        r_value . type = kOXTExecValueTypeBool;
	}
	else
    {
		OXTInterfaceEvalIntersect(ctxt, t_object_a, t_object_b, r_value . bool_value);
        r_value . type = kOXTExecValueTypeBool;
    }
}

OXTKeys::~OXTKeys()
{
	delete source;
}

Parse_stat OXTKeys::parse(OXTScriptPoint &sp, Boolean the)
{
	Boolean parens = False;
	initpoint(sp);
	if (!the && sp.skip_token(SP_FACTOR, TT_LPAREN) == PS_NORMAL)
		parens = True;
	else
		if (sp.skip_token(SP_FACTOR, TT_OF) != PS_NORMAL)
		{
			sp.adderror(PE_FACTOR_NOOF);
			return PS_ERROR;
		}
	if (sp.skip_token(SP_FACTOR, TT_THE) == PS_NORMAL)
	{
		Symbol_type type;
		const LT *te;
		if (sp.next(type) != PS_NORMAL)
		{
			sp.adderror(PE_KEYS_BADPARAM);
			return PS_ERROR;
		}
		if (sp.lookup(SP_FACTOR, te) != PS_NORMAL
		        || (te->which != P_DRAG_DATA
                    && te->which != P_CLIPBOARD_DATA
                    && te->which != P_RAW_CLIPBOARD_DATA
                    && te->which != P_RAW_DRAGBOARD_DATA
                    && te->which != P_FULL_CLIPBOARD_DATA
                    && te->which != P_FULL_DRAGBOARD_DATA))
		{
			sp.adderror(PE_KEYS_BADPARAM);
			return PS_ERROR;
		}
		which = (Properties)te->which;
		if (parens)
			sp.skip_token(SP_FACTOR, TT_RPAREN);
		return PS_NORMAL;
	}
	if (sp.parseexp(True, False, &source) != PS_NORMAL)
	{
		sp.adderror(PE_KEYS_BADPARAM);
		return PS_ERROR;
	}
	if (parens)
		sp.skip_token(SP_FACTOR, TT_RPAREN);
	return PS_NORMAL;
}

void OXTKeys::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    
	//OXTAutoStringRef t_result;

	if (source != NULL)
	{
        OXTAutoArrayRef t_array;
        ctxt . TryToEvalExprAsArrayRef(source, EE_KEYS_BADSOURCE, &t_array);
		OXTArraysEvalKeys(ctxt, *t_array, r_value . stringref_value);
        r_value . type = kOXTExecValueTypeStringRef;
	}
	else
	{
		if (which == P_DRAG_DATA)
			OXTPasteboardEvalDragDropKeys(ctxt, r_value . stringref_value);
        else if (which == P_RAW_CLIPBOARD_DATA)
            OXTPasteboardEvalRawClipboardKeys(ctxt, r_value . stringref_value);
        else if (which == P_RAW_DRAGBOARD_DATA)
            OXTPasteboardEvalRawDragKeys(ctxt, r_value . stringref_value);
        else if (which == P_FULL_CLIPBOARD_DATA)
            OXTPasteboardEvalFullClipboardKeys(ctxt, r_value . stringref_value);
        else if (which == P_FULL_DRAGBOARD_DATA)
            OXTPasteboardEvalFullDragKeys(ctxt, r_value . stringref_value);
		else if (which == P_CLIPBOARD_DATA)
			OXTPasteboardEvalClipboardKeys(ctxt, r_value . stringref_value);
        else
            OXTUnreachable();
        r_value . type = kOXTExecValueTypeStringRef;
	}
}

OXTLicensed::~OXTLicensed()
{
	delete source;
}

Parse_stat OXTLicensed::parse(OXTScriptPoint &sp, Boolean the)
{
	if (!the)
	{
		if (get0or1param(sp, &source, the) != PS_NORMAL)
			return PS_ERROR;
	}
	else
		initpoint(sp);
	return PS_NORMAL;
}

Parse_stat OXTLocals::parse(OXTScriptPoint &sp, Boolean the)
{
	return OXTFunction::parse(sp, the);
}

Parse_stat OXTMe::parse(OXTScriptPoint &sp, Boolean the)
{
	initpoint(sp);
	if (the)
	{
		sp.adderror(PE_ME_THE);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

	
OXTMouse::~OXTMouse()
{
	delete which;
}

Parse_stat OXTMouse::parse(OXTScriptPoint &sp, Boolean the)
{
	if (!the)
	{
		if (get0or1param(sp, &which, the) != PS_NORMAL)
		{
			sp.adderror(PE_MOUSE_BADPARAM);
			return PS_ERROR;
		}
	}
	else
		initpoint(sp);
	return PS_NORMAL;
}

void OXTMouse::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
	uinteger_t b;
    if (!ctxt . EvalOptionalExprAsUInt(which, 0, EE_MOUSE_BADSOURCE, b))
        return;
	
	OXTInterfaceEvalMouse(ctxt, b, r_value . nameref_value);
    r_value . type = kOXTExecValueTypeNameRef;
}

Parse_stat OXTParamCount::parse(OXTScriptPoint &sp, Boolean the)
{
	return OXTFunction::parse(sp, the);
}

Parse_stat OXTParams::parse(OXTScriptPoint &sp, Boolean the)
{
	return OXTFunction::parse(sp, the);
}

// MW-2010-12-15: [[ Bug ]] Make sure the value of 'the result' is grabbed, otherwise
//   if it is modified by a function in an expression and used directly in that
//   expression, bogus things can happen. i.e.
//      the result = func_modifying_result()

void OXTScreenRect::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    OXTInterfaceEvalScreenRect(ctxt, false, f_plural, false, r_value . stringref_value);
    r_value . type = kOXTExecValueTypeStringRef;
}

OXTSelectedButton::~OXTSelectedButton()
{
	delete family;
	delete object;
}

Parse_stat OXTSelectedButton::parse(OXTScriptPoint &sp, Boolean the)
{
	initpoint(sp);
	if (sp.skip_token(SP_FACTOR, TT_OF) != PS_NORMAL)
	{
		sp.adderror(PE_FACTOR_NOOF);
		return PS_ERROR;
	}
	if (sp.skip_token(SP_SHOW, TT_UNDEFINED, SO_BACKGROUND) == PS_NORMAL)
		bg = True;
	else
		sp.skip_token(SP_SHOW, TT_UNDEFINED, SO_CARD);
	if (sp.skip_token(SP_FACTOR, TT_PROPERTY, P_FAMILY) != PS_NORMAL)
	{
		sp.adderror(PE_SELECTEDBUTTON_NOFAMILY);
		return PS_ERROR;
	}
	if (sp.parseexp(True, False, &family) != PS_NORMAL)
	{
		sp.adderror(PE_FACTOR_BADPARAM);
		return PS_ERROR;
	}
	if (sp.skip_token(SP_FACTOR, TT_OF) == PS_NORMAL)
	{
		object = new (nothrow) OXTChunk(False);
		if (object->parse(sp, False) != PS_NORMAL)
		{
			sp.adderror(PE_SELECTEDBUTTON_NOOBJECT);
			return PS_ERROR;
		}
	}
	return PS_NORMAL;
}

void OXTSelectedButton::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
	integer_t t_family;
    if (!ctxt . EvalExprAsInt(family, EE_SELECTEDBUTTON_BADFAMILY, t_family))
        return;

    if (object != NULL)
	{
		OXTObjectPtr t_object;
		if (!object->getobj(ctxt, t_object, True))
		{
			ctxt . LegacyThrow(EE_SELECTEDBUTTON_BADPARENT);
			return;
		}	
		OXTLegacyEvalSelectedButtonOf(ctxt, bg == True, t_family, t_object, r_value . stringref_value);
        r_value . type = kOXTExecValueTypeStringRef;
	}
	else
	{
		OXTLegacyEvalSelectedButton(ctxt, bg == True, t_family, r_value . stringref_value);
        r_value . type = kOXTExecValueTypeStringRef;
	}
}

OXTSelectedChunk::~OXTSelectedChunk()
{
	delete object;
}

Parse_stat OXTSelectedChunk::parse(OXTScriptPoint &sp, Boolean the)
{
	return parsetarget(sp, the, False, object);
}

void OXTSelectedChunk::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
	OXTAutoStringRef t_result;

	if (object != NULL)
	{
		OXTObjectPtr optr;
		if (!object->getobj(ctxt, optr, True))
		{
			ctxt . LegacyThrow(EE_SELECTED_BADSOURCE);
			return;
		}
		OXTInterfaceEvalSelectedChunkOf(ctxt, optr, r_value . stringref_value);
        r_value . type = kOXTExecValueTypeStringRef;
	}
	else
	{
		OXTInterfaceEvalSelectedChunk(ctxt, r_value . stringref_value);
        r_value . type = kOXTExecValueTypeStringRef;
	}
}

OXTSelectedLine::~OXTSelectedLine()
{
	delete object;
}

Parse_stat OXTSelectedLine::parse(OXTScriptPoint &sp, Boolean the)
{
	return parsetarget(sp, the, False, object);
}

void OXTSelectedLine::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
	if (object != NULL)
	{
		OXTObjectPtr optr;
		if (!object->getobj(ctxt, optr, True))
		{
			ctxt . LegacyThrow(EE_SELECTED_BADSOURCE);
			return;
		}
		OXTInterfaceEvalSelectedLineOf(ctxt, optr, r_value . stringref_value);
        r_value . type = kOXTExecValueTypeStringRef;
	}
	else
	{
		OXTInterfaceEvalSelectedLine(ctxt, r_value . stringref_value);
        r_value . type = kOXTExecValueTypeStringRef;
	}
}

OXTSelectedLoc::~OXTSelectedLoc()
{
	delete object;
}

Parse_stat OXTSelectedLoc::parse(OXTScriptPoint &sp, Boolean the)
{
	return parsetarget(sp, the, False, object);
}

void OXTSelectedLoc::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    
    if (object != NULL)
	{
		OXTObjectPtr optr;
		if (!object->getobj(ctxt, optr, True))
		{
			ctxt . LegacyThrow(EE_SELECTED_BADSOURCE);
			return;
		}
		OXTInterfaceEvalSelectedLocOf(ctxt, optr, r_value . stringref_value);
        r_value .type = kOXTExecValueTypeStringRef;
	}
	else
	{
		OXTInterfaceEvalSelectedLoc(ctxt, r_value . stringref_value);
        r_value .type = kOXTExecValueTypeStringRef;
	}
}

OXTSelectedText::~OXTSelectedText()
{
	delete object;
}

Parse_stat OXTSelectedText::parse(OXTScriptPoint &sp, Boolean the)
{
	return parsetarget(sp, the, False, object);
}

void OXTSelectedText::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
	OXTAutoStringRef t_result;

	if (object != NULL)
	{
		OXTObjectPtr t_target;
		if (!object->getobj(ctxt, t_target . object, t_target . part_id, True))
		{
			ctxt . LegacyThrow(EE_SELECTED_BADSOURCE);
			return;
		}
		OXTInterfaceEvalSelectedTextOf(ctxt, t_target, r_value .stringref_value);
        r_value .type = kOXTExecValueTypeStringRef;
	}
	else
	{
		OXTInterfaceEvalSelectedText(ctxt, r_value .stringref_value);
        r_value .type = kOXTExecValueTypeStringRef;
	}
}

Parse_stat OXTTarget::parse(OXTScriptPoint &sp, Boolean the)
{
	contents = False;
	if (!the)
	{
		if (sp.skip_token(SP_FACTOR, TT_LPAREN) == PS_NORMAL)
		{
			if (sp.skip_token(SP_FACTOR, TT_RPAREN) != PS_NORMAL)
			{
				sp.adderror(PE_FACTOR_NORPAREN);
				return PS_ERROR;
			}
		}
		else
		{
			contents = True;
		}
	}
	initpoint(sp);
	return PS_NORMAL;
}

void OXTTarget::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
	if (contents)
		OXTEngineEvalTargetContents(ctxt, r_value . stringref_value);
	else
		OXTEngineEvalTarget(ctxt, r_value . stringref_value);
    
    r_value . type = kOXTExecValueTypeStringRef;
}

// MW-2008-11-05: [[ Owner Reference ]] This is the 'owner' function syntax class.
//   It simply attempts to fetch the target object, and then evaluates its 'owner'
//   property.
OXTOwner::~OXTOwner(void)
{
	delete object;
}

Parse_stat OXTOwner::parse(OXTScriptPoint &sp, Boolean the)
{
	return parsetarget(sp, the, True, object);
}

void OXTOwner::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
	OXTObjectPtr t_objptr;
	if (!object -> getobj(ctxt, t_objptr, True))
		return;

    OXTEngineEvalOwner(ctxt, t_objptr, r_value .stringref_value);
    r_value .type = kOXTExecValueTypeStringRef;
}

OXTTextHeightSum::~OXTTextHeightSum()
{
	delete object;
}

Parse_stat OXTTextHeightSum::parse(OXTScriptPoint &sp, Boolean the)
{
	return parsetarget(sp, the, True, object);
}

void OXTTextHeightSum::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    OXTObjectPtr t_object;
	if (!object->getobj(ctxt, t_object, True))
	{
		ctxt . LegacyThrow(EE_TEXT_HEIGHT_SUM_NOOBJECT);
		return;
	}

	OXTLegacyEvalTextHeightSum(ctxt, t_object, r_value . int_value);
    r_value . type = kOXTExecValueTypeInt;
}

OXTTopStack::~OXTTopStack()
{
	delete which;
}

Parse_stat OXTTopStack::parse(OXTScriptPoint &sp, Boolean the)
{
	if (get0or1param(sp, &which, the) != PS_NORMAL)
	{
		sp.adderror(PE_TOPSTACK_BADPARAM);
		return PS_ERROR;
	}
	return PS_NORMAL;

}

void OXTTopStack::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
	uinteger_t t_stack_number;
	OXTAutoStringRef t_result;

	if (which != NULL)
	{
        if (!ctxt . EvalExprAsUInt(which, EE_TOPSTACK_BADSOURCE, t_stack_number))
            return;
		OXTInterfaceEvalTopStackOf(ctxt, t_stack_number, r_value . stringref_value);
        r_value .type = kOXTExecValueTypeStringRef;
	}
	else
    {
		OXTInterfaceEvalTopStack(ctxt, r_value . stringref_value);
        r_value .type = kOXTExecValueTypeStringRef;
    }
}

OXTUniDecode::~OXTUniDecode()
{
	delete source;
	delete language;
}

Parse_stat OXTUniDecode::parse(OXTScriptPoint &sp, Boolean the)
{
	if (get1or2params(sp, &source, &language, the) != PS_NORMAL)
	{
		sp.adderror(PE_UNIENCODE_BADPARAM);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTUniDecode::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
	OXTNewAutoNameRef t_language;
    if (!ctxt . EvalOptionalExprAsNameRef(language, kOXTEmptyName, EE_UNIDECODE_BADLANGUAGE, &t_language))
        return;
	
    OXTAutoDataRef t_source;
    if (!ctxt .EvalExprAsDataRef(source, EE_UNIDECODE_BADSOURCE, &t_source))
        return;

	if (language)
	{
		// Explicit language, destination is a dataref
		OXTAutoDataRef t_data;
		
		OXTFiltersEvalUniDecodeToEncoding(ctxt, *t_source, *t_language, r_value . dataref_value);
        r_value . type = kOXTExecValueTypeDataRef;
    }
	else
	{
		// No language, destination encoding is native
		OXTAutoStringRef t_string;
		
		OXTFiltersEvalUniDecodeToNative(ctxt, *t_source, r_value . stringref_value);
        r_value . type = kOXTExecValueTypeStringRef;
	}
}

OXTUniEncode::~OXTUniEncode()
{
	delete source;
	delete language;
}

Parse_stat OXTUniEncode::parse(OXTScriptPoint &sp, Boolean the)
{
	if (get1or2params(sp, &source, &language, the) != PS_NORMAL)
	{
		sp.adderror(PE_UNIENCODE_BADPARAM);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTUniEncode::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
	
	OXTNewAutoNameRef t_language;
    if (!ctxt . EvalOptionalExprAsNameRef(language, kOXTEmptyName, EE_UNIENCODE_BADLANGUAGE, &t_language))
        return;

	
	OXTAutoDataRef t_result;

	OXTAutoValueRef t_source_valueref;
    if (!ctxt . EvalExprAsValueRef(source, EE_UNIENCODE_BADSOURCE, &t_source_valueref))
        return;
	
	if (language)
	{
		// Explicit language, source is a data ref
		OXTAutoDataRef t_source;
        /* UNCHECKED */ ctxt . ConvertToData(*t_source_valueref, &t_source);
				
		OXTFiltersEvalUniEncodeFromEncoding(ctxt, *t_source, *t_language, r_value . dataref_value);
        r_value . type = kOXTExecValueTypeDataRef;
	}
	else
	{
		// No language, source encoding is native
		OXTAutoStringRef t_source;
		/* UNCHECKED */ ctxt . ConvertToString(*t_source_valueref, &t_source);
		
		OXTFiltersEvalUniEncodeFromNative(ctxt, *t_source, r_value . dataref_value);
        r_value . type = kOXTExecValueTypeDataRef;
	}
}

OXTValue::~OXTValue()
{
	delete source;
	delete object;
}

Parse_stat OXTValue::parse(OXTScriptPoint &sp, Boolean the)
{
	if (the)
	{
		if (get1param(sp, &source, the) != PS_NORMAL)
		{
			sp.adderror(PE_VALUE_BADPARAM);
			return PS_ERROR;
		}
	}
	else
	{
		initpoint(sp);
		if (sp.skip_token(SP_FACTOR, TT_LPAREN) != PS_NORMAL)
		{
			sp.adderror(PE_FACTOR_NOLPAREN);
			return PS_ERROR;
		}
		if (sp.parseexp(False, False, &source) != PS_NORMAL)
		{
			sp.adderror(PE_VALUE_BADPARAM);
			return PS_ERROR;
		}
		Symbol_type type;
		if (sp.next(type) != PS_NORMAL || (type != ST_RP && type != ST_SEP))
		{
			sp.adderror(PE_FACTOR_NORPAREN);
			return PS_ERROR;
		}
		if (type == ST_SEP)
		{
			object = new (nothrow) OXTChunk(False);
			if (object->parse(sp, False) != PS_NORMAL)
			{
				sp.adderror(PE_VALUE_BADOBJECT);
				return PS_ERROR;
			}
			if (sp.next(type) != PS_NORMAL || (type != ST_RP && type != ST_SEP))
			{
				sp.adderror(PE_FACTOR_NORPAREN);
				return PS_ERROR;
			}
		}
	}
	return PS_NORMAL;
}

void OXTValue::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
	OXTAutoStringRef t_source;
	OXTAutoValueRef t_result;
	
    if (!ctxt . EvalOptionalExprAsNullableStringRef(source, EE_VALUE_BADSOURCE, &t_source))
        return;

	if (*t_source != nil && object != nil)
	{
		OXTObjectPtr t_object;

		if (!object->getobj(ctxt, t_object, True))
		{
			ctxt . LegacyThrow(EE_VALUE_NOOBJ);
			return;
		}

		OXTEngineEvalValueWithObject(ctxt, *t_source, t_object, r_value . valueref_value);
        r_value .type = kOXTExecValueTypeValueRef;
	}
	else
    {
		OXTEngineEvalValue(ctxt, *t_source, r_value . valueref_value);
        r_value .type = kOXTExecValueTypeValueRef;
    }
}

Parse_stat OXTVariables::parse(OXTScriptPoint &sp, Boolean the)
{
	return OXTFunction::parse(sp, the);
}

OXTWithin::~OXTWithin()
{
	delete object;
	delete point;
}

Parse_stat OXTWithin::parse(OXTScriptPoint &sp, Boolean the)
{
	initpoint(sp);

	if (sp.skip_token(SP_FACTOR, TT_LPAREN) != PS_NORMAL)
	{
		sp.adderror(PE_FACTOR_NOLPAREN);
		return PS_ERROR;
	}
	object = new (nothrow) OXTChunk(False);
	if (object->parse(sp, False) != PS_NORMAL)
	{
		sp.adderror(PE_WITHIN_NOOBJECT);
		return PS_ERROR;
	}
	Symbol_type type;
	if (sp.next(type) != PS_NORMAL || type != ST_SEP
	        || sp.parseexp(True, False, &point) != PS_NORMAL)
	{
		sp.adderror(PE_WITHIN_BADPOINT);
		return PS_ERROR;
	}
	if (sp.skip_token(SP_FACTOR, TT_RPAREN) != PS_NORMAL)
	{
		sp.adderror(PE_FACTOR_NORPAREN);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTWithin::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
	OXTObjectPtr t_object;
    bool t_result;

    if (!object->getobj(ctxt, t_object, True))
	{
        ctxt . LegacyThrow(EE_WITHIN_NOCONTROL);
        return;
	}

	OXTPoint t_point;
    OXTObjectHandle t_there(t_object . object);
    if (!ctxt . EvalExprAsPoint(point, EE_WITHIN_NAP, t_point) ||
        !ctxt . EnsureObjectIsThere(t_there, EE_WITHIN_NOCONTROL))
        return;

    OXTInterfaceEvalWithin(ctxt, t_object, t_point, t_result);

    if (!ctxt . HasError())
    {
        r_value . type = kOXTExecValueTypeBool;
        r_value . bool_value = t_result;
    }
}

#if defined(_MACOSX) /* OXT-TOM: macOS */
// platform specific functions

OXTMacSetIcon::~OXTMacSetIcon()
{
	delete m_icon_path;
	delete m_file_path;
}

Parse_stat OXTMacSetIcon::parse(OXTScriptPoint &sp, Boolean the)
{
	if (get2params(sp, &m_icon_path, &m_file_path) != PS_NORMAL)
	{
		sp.adderror(PE_MACSETICON_BADPARAM);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTMacSetIcon::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
	OXTAutoStringRef t_icon_path;
	if (!ctxt . EvalExprAsStringRef(m_icon_path, EE_RESOURCES_BADPARAM, &t_icon_path))
		return;
	
	OXTAutoStringRef t_file_path;
	if (!ctxt . EvalExprAsStringRef(m_file_path, EE_RESOURCES_BADPARAM, &t_file_path))
		return;
	
	OXTFilesEvalMacSetIcon(ctxt, *t_icon_path, *t_file_path, r_value . stringref_value);
	r_value . type = kOXTExecValueTypeStringRef;
}

#else /* OXT-TOM: Windows */
// platform specific functions
#endif /* OXT-TOM */
OXTMCISendString::~OXTMCISendString()
{
	delete string;
}

Parse_stat OXTMCISendString::parse(OXTScriptPoint &sp, Boolean the)
{
	// OXT-Beyond: "the mciSendString" was taken without a command, and ended the engine.
	// It is "the mciSendString of" a command now, as with other functions of one parameter.
	if (get1param(sp, &string, the) != PS_NORMAL)
	{
		sp.adderror(PE_MCISENDSTRING_BADPARAM);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTMCISendString::eval_ctxt(OXTExecContext& ctxt, OXTExecValue& r_value)
{
    
    OXTAutoStringRef t_string;
    OXTAutoStringRef t_result;

    if (!OXTExecValueTraits<OXTStringRef>::eval(ctxt, string, EE_MCISENDSTRING_BADSOURCE, &t_string))
        return;
    
    OXTMultimediaEvalOXTISendString(ctxt, *t_string, &t_result);
    
    if (!ctxt . HasError())
        OXTExecValueTraits<OXTStringRef>::set(r_value, OXTValueRetain(*t_result));
}

OXTQueryRegistry::~OXTQueryRegistry()
{
	delete key;
	delete type;
}

Parse_stat OXTQueryRegistry::parse(OXTScriptPoint &sp, Boolean the)
{
	if (get1or2params(sp, &key, &type, the) != PS_NORMAL)
	{
		sp.adderror(PE_QUERYREGISTRY_BADPARAM);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTQueryRegistry::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    OXTAutoStringRef t_key;
    if (!ctxt . EvalExprAsStringRef(key, EE_QUERYREGISTRY_BADEXP, &t_key))
        return;

    OXTContainer t_container;
    OXTAutoStringRef t_type;
	if (type != NULL)
	{
		if (!type -> evalcontainer(ctxt, t_container))
		{
			ctxt . LegacyThrow(EE_QUERYREGISTRY_BADDEST);
			return;
		}
		OXTFilesEvalQueryRegistryWithType(ctxt, *t_key, &t_type, r_value . valueref_value);
        r_value . type = kOXTExecValueTypeStringRef;
	}
	else
    {
		OXTFilesEvalQueryRegistry(ctxt, *t_key, r_value . valueref_value);
        r_value . type = kOXTExecValueTypeStringRef;
    }
    

	if (!ctxt.HasError())
	{
        if (type != NULL)
            /* UNCHECKED */ t_container.set_valueref(*t_type);
	}
}

OXTSetRegistry::~OXTSetRegistry()
{
	delete key;
	delete value;
	delete type;
}

Parse_stat OXTSetRegistry::parse(OXTScriptPoint &sp, Boolean the)
{
	if (get2or3params(sp, &key, &value, &type) != PS_NORMAL)
	{
		sp.adderror(PE_SETREGISTRY_BADPARAM);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTSetRegistry::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
	OXTAutoStringRef t_key;
    if (!ctxt . EvalExprAsStringRef(key, EE_SETREGISTRY_BADEXP, &t_key))
        return;
	
    OXTAutoStringRef t_value;
    if (!ctxt . EvalExprAsStringRef(value, EE_SETREGISTRY_BADEXP, &t_value))
        return;
	
	if (type != NULL)
	{
        OXTAutoStringRef t_type;
        if (!ctxt . EvalExprAsStringRef(type, EE_SETREGISTRY_BADEXP, &t_type))
            return;

		OXTFilesEvalSetRegistryWithType(ctxt, *t_key, *t_value, *t_type, r_value . bool_value);
        r_value . type = kOXTExecValueTypeBool;
	}
	else
    {
		OXTFilesEvalSetRegistry(ctxt, *t_key, *t_value, r_value . bool_value);
        r_value . type = kOXTExecValueTypeBool;
    }
}

OXTCopyResource::~OXTCopyResource()
{
	delete source;
	delete dest;
	delete type;
	delete name;
	delete newid;
}

Parse_stat OXTCopyResource::parse(OXTScriptPoint &sp, Boolean the)
{
	if (get4or5params(sp, &source, &dest, &type, &name, &newid) != PS_NORMAL)
	{
		sp.adderror(PE_RESOURCES_BADPARAM);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTCopyResource::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
	
	OXTAutoStringRef t_source,t_result;
    if (!ctxt . EvalExprAsStringRef(source, EE_RESOURCES_BADPARAM, &t_source))
        return;
    
    OXTAutoStringRef t_dest;
	if (!ctxt . EvalExprAsStringRef(dest, EE_RESOURCES_BADPARAM, &t_dest))
        return;
    
    OXTAutoStringRef t_type;
	if (!ctxt . EvalExprAsStringRef(type, EE_RESOURCES_BADPARAM, &t_type))
        return;
    
    OXTAutoStringRef t_name;
	if (!ctxt . EvalExprAsStringRef(name, EE_RESOURCES_BADPARAM, &t_name))
        return;
    
    OXTAutoStringRef t_newid;
	if (!ctxt . EvalOptionalExprAsNullableStringRef(newid, EE_RESOURCES_BADPARAM, &t_newid))
        return;
    
	if (newid != nil)
		OXTFilesEvalCopyResourceWithNewId(ctxt, *t_source, *t_dest, *t_type, *t_name, *t_newid, r_value . stringref_value);
	else
		OXTFilesEvalCopyResource(ctxt, *t_source, *t_dest, *t_type, *t_name, r_value . stringref_value);
    
    r_value . type = kOXTExecValueTypeStringRef;
}

OXTDeleteResource::~OXTDeleteResource()
{
	delete source;
	delete type;
	delete name;
}

Parse_stat OXTDeleteResource::parse(OXTScriptPoint &sp, Boolean the)
{
	if (get3params(sp, &source, &type, &name) != PS_NORMAL)
	{
		sp.adderror(PE_RESOURCES_BADPARAM);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTDeleteResource::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
	OXTAutoStringRef t_source;
    if (!ctxt . EvalExprAsStringRef(source, EE_RESOURCES_BADPARAM, &t_source))
        return;
	
    OXTAutoStringRef t_type;
    if (!ctxt . EvalExprAsStringRef(type, EE_RESOURCES_BADPARAM, &t_type))
        return;
    
    OXTAutoStringRef t_name;
    if (!ctxt . EvalExprAsStringRef(name, EE_RESOURCES_BADPARAM, &t_name))
        return;
	
	OXTFilesEvalDeleteResource(ctxt, *t_source, *t_type, *t_name, r_value . stringref_value);
    r_value . type = kOXTExecValueTypeStringRef;
}

OXTGetResource::~OXTGetResource()
{
	delete source;
	delete type;
	delete name;
}

Parse_stat OXTGetResource::parse(OXTScriptPoint &sp, Boolean the)
{
	if (get3params(sp, &source, &type, &name) != PS_NORMAL)
	{
		sp.adderror(PE_RESOURCES_BADPARAM);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTGetResource::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
	
    OXTAutoStringRef t_source;
    if (!ctxt . EvalExprAsStringRef(source, EE_RESOURCES_BADPARAM, &t_source))
        return;
    
    OXTAutoStringRef t_type;
    if (!ctxt . EvalExprAsStringRef(type, EE_RESOURCES_BADPARAM, &t_type))
        return;
    
    OXTAutoStringRef t_name;
    if (!ctxt . EvalExprAsStringRef(name, EE_RESOURCES_BADPARAM, &t_name))
        return;
	
	OXTFilesEvalGetResource(ctxt, *t_source, *t_type, *t_name, r_value . stringref_value);
    r_value . type = kOXTExecValueTypeStringRef;
}

OXTGetResources::~OXTGetResources()
{
	delete source;
	delete type;
}

Parse_stat OXTGetResources::parse(OXTScriptPoint &sp, Boolean the)
{
	if (get1or2params(sp, &source, &type, the) != PS_NORMAL)
	{
		sp.adderror(PE_RESOURCES_BADPARAM);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTGetResources::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
	OXTAutoStringRef t_source;
    if (!ctxt . EvalExprAsStringRef(source, EE_RESOURCES_BADPARAM, &t_source))
        return;
    
    OXTAutoStringRef t_type;
    if (!ctxt . EvalOptionalExprAsNullableStringRef(type, EE_RESOURCES_BADPARAM, &t_type))
        return;
	
	if (type != nil)
		OXTFilesEvalGetResourcesWithType(ctxt, *t_source, *t_type, r_value . stringref_value);
	else
		OXTFilesEvalGetResources(ctxt, *t_source, r_value . stringref_value);
    
    r_value . type = kOXTExecValueTypeStringRef;
}

OXTSetResource::~OXTSetResource()
{
	delete source;
	delete type;
	delete id;
	delete name;
	delete flags;
	delete value;
}

Parse_stat OXTSetResource::parse(OXTScriptPoint &sp, Boolean the)
{
	if (get6params(sp, &source, &type, &id, &name, &flags, &value) != PS_NORMAL)
	{
		sp.adderror(PE_RESOURCES_BADPARAM);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTSetResource::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
	
    OXTAutoStringRef t_source;
    if (!ctxt . EvalExprAsStringRef(source, EE_RESOURCES_BADPARAM, &t_source))
        return;
    
    OXTAutoStringRef t_type;
    if (!ctxt . EvalExprAsStringRef(type, EE_RESOURCES_BADPARAM, &t_type))
        return;
    
    OXTAutoStringRef t_id;
    if (!ctxt . EvalExprAsStringRef(id, EE_RESOURCES_BADPARAM, &t_id))
        return;
    
    OXTAutoStringRef t_name;
    if (!ctxt . EvalExprAsStringRef(name, EE_RESOURCES_BADPARAM, &t_name))
        return;
    
    OXTAutoStringRef t_flags;
    if (!ctxt . EvalExprAsStringRef(flags, EE_RESOURCES_BADPARAM, &t_flags))
        return;
    
    OXTAutoStringRef t_value;
    if (!ctxt . EvalExprAsStringRef(value, EE_RESOURCES_BADPARAM, &t_value))
        return;
    
    if (OXTStringIsEmpty(*t_id) || OXTStringIsEmpty(*t_name))
    {
        ctxt . LegacyThrow(EE_RESOURCES_BADPARAM);
        return;
    }
	
	OXTFilesEvalSetResource(ctxt, *t_source, *t_type, *t_id, *t_name, *t_flags, *t_value, r_value . stringref_value);
    r_value . type = kOXTExecValueTypeStringRef;
}

///////////////////////////////////////////////////////////////////////////////

OXTHTTPProxyForURL::~OXTHTTPProxyForURL(void)
{
	delete url;
	delete host;
	delete pac;
}

Parse_stat OXTHTTPProxyForURL::parse(OXTScriptPoint &sp, Boolean the)
{
	if (get2or3params(sp, &url, &host, &pac) != PS_NORMAL)
	{
		sp.adderror(PE_ALIASREFERENCE_BADPARAM);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTHTTPProxyForURL::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
	OXTAutoStringRef t_url;
    if (!ctxt . EvalExprAsStringRef(url, EE_UNDEFINED, &t_url))
        return;

	OXTAutoStringRef t_host;
    if (!ctxt . EvalExprAsStringRef(host, EE_UNDEFINED, &t_host))
        return;
    
	OXTAutoStringRef t_pac;
    if (!ctxt . EvalOptionalExprAsNullableStringRef(pac, EE_UNDEFINED, &t_pac))
        return;
    
	if (pac == nil)
		OXTNetworkEvalHTTPProxyForURL(ctxt, *t_url, *t_host, r_value . stringref_value);
	else
		OXTNetworkEvalHTTPProxyForURLWithPAC(ctxt, *t_url, *t_host, *t_pac, r_value . stringref_value);
    r_value . type = kOXTExecValueTypeStringRef;
}

///////////////////////////////////////////////////////////////////////////////

OXTControlAtLoc::~OXTControlAtLoc()
{
    delete location;
}

Parse_stat OXTControlAtLoc::parse(OXTScriptPoint &sp, Boolean the)
{
	if (get1param(sp, &location, the) != PS_NORMAL)
	{
		sp.adderror(PE_CONTROLATLOC_BADPARAM);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTControlAtLoc::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    OXTPoint t_location;
    if (!ctxt . EvalExprAsPoint(location, EE_CONTROLATLOC_NAP, t_location))
        return;

	OXTAutoStringRef t_result;
	if (!is_screen)
		OXTInterfaceEvalControlAtLoc(ctxt, t_location, &t_result);
	else
		OXTInterfaceEvalControlAtScreenLoc(ctxt, t_location, &t_result);
    
    if (!ctxt.HasError())
    {
        r_value . type = kOXTExecValueTypeStringRef;
        r_value . stringref_value = OXTValueRetain(*t_result);
    }
}

///////////////////////////////////////////////////////////////////////////////

OXTUuidFunc::~OXTUuidFunc(void)
{
	delete type;
	delete name;
	delete namespace_id;
}

// Syntax:
//   uuid() - random uuid
//   uuid("random") - random uuid
//   uuid("md5" | "sha1", <namespace_id>, <name>)
// So either 0, 1, or 3 parameters.
Parse_stat OXTUuidFunc::parse(OXTScriptPoint& sp, Boolean the)
{
	// Parameters are parsed by 'getexps' into this array.
	OXTExpression *earray[MAX_EXP];
	uint2 ecount = 0;
	
	// Parse the parameters and check that there are 0, 1 or 3 of them.
	if (getexps(sp, earray, ecount) != PS_NORMAL || (ecount != 0 && ecount != 1 && ecount != 3))
	{
		// If there are the wrong number of params, free the exps.
		freeexps(earray, ecount);
		
		// Throw a parse error.
		sp.adderror(PE_UUID_BADPARAM);
		return PS_ERROR;
	}
	
	// Assign the expressions as appropriate.
	if (ecount > 0)
	{
		type = earray[0];
	
		if (ecount > 1)
		{
			namespace_id = earray[1];
			name = earray[2];
		}
	}
	
	// We are done, so return.
	return PS_NORMAL;
}

void OXTUuidFunc::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    // First work out what type we want.
	OXTUuidType t_type;
	if (type == nil)
		t_type = kOXTUuidTypeRandom;
	else
	{
        OXTAutoStringRef t_stringtype;

        if (!ctxt . EvalExprAsStringRef(type, EE_UUID_BADTYPE, &t_stringtype))
            return;

        if (OXTStringIsEqualToCString(*t_stringtype, "random", kOXTCompareCaseless))
		{
			// If there is more than one parameter, it's an error.
			if (name != nil)
			{
                ctxt . LegacyThrow(EE_UUID_TOOMANYPARAMS);
                return;
			}
			
			t_type = kOXTUuidTypeRandom;
		}
        else if (OXTStringIsEqualToCString(*t_stringtype, "md5", kOXTCompareCaseless))
			t_type = kOXTUuidTypeMD5;
        else if (OXTStringIsEqualToCString(*t_stringtype, "sha1", kOXTCompareCaseless))
			t_type = kOXTUuidTypeSHA1;
		else
		{
			// If the type isn't one of 'random', 'md5', 'sha1' then it's
			// an error.
            ctxt . LegacyThrow(EE_UUID_UNKNOWNTYPE);
            return;
		}
	}
	
	// If it is not of random type, then evaluate the other params.
	OXTAutoStringRef t_namespace_id;
	OXTAutoStringRef t_name;
	if (t_type != kOXTUuidTypeRandom)
	{
		// If there aren't namespace_id and name exprs, its an error.
		if (namespace_id == nil || name == nil)
		{
            ctxt . LegacyThrow(EE_UUID_TOOMANYPARAMS);
            return;
		}
        
        if (!ctxt . EvalExprAsStringRef(namespace_id, EE_UUID_BADNAMESPACEID, &t_namespace_id))
            return;
        
        if (!ctxt . EvalExprAsStringRef(name, EE_UUID_BADNAME, &t_name))
            return;
	}

	// Generate the uuid.
    OXTAutoStringRef t_uuid;
	switch(t_type)
	{
        case kOXTUuidTypeRandom:
            OXTEngineEvalRandomUuid(ctxt, &t_uuid);
            break;
            
        case kOXTUuidTypeMD5:
            OXTEngineEvalMD5Uuid(ctxt, *t_namespace_id, *t_name, &t_uuid);
            break;
            
        case kOXTUuidTypeSHA1:
            OXTEngineEvalSHA1Uuid(ctxt, *t_namespace_id, *t_name, &t_uuid);
            break;
            
        default:
            assert(false);
            break;
	}
	
    if (!ctxt . HasError())
        OXTExecValueTraits<OXTStringRef>::set(r_value, OXTValueRetain(*t_uuid));
}

///////////////////////////////////////////////////////////////////////////////

// MERG-2013-08-14: [[ MeasureText ]] Measure text relative to the effective font on an object
OXTMeasureText::~OXTMeasureText(void)
{
	delete m_object;
	delete m_text;
	delete m_mode;
}

// Syntax:
// measure[Unicode]Text(<text>,<object>,[<mode>])
Parse_stat OXTMeasureText::parse(OXTScriptPoint &sp, Boolean the)
{
    initpoint(sp);
    
	if (sp.skip_token(SP_FACTOR, TT_LPAREN) != PS_NORMAL)
	{
		sp.adderror(PE_FACTOR_NOLPAREN);
		return PS_ERROR;
	}
    
    if (sp.parseexp(True, False, &m_text) != PS_NORMAL)
	{
		sp.adderror(PE_MEASURE_TEXT_BADTEXT);
		return PS_ERROR;
	}
	
	Symbol_type type;
	m_object = new (nothrow) OXTChunk(False);
	if (sp.next(type) != PS_NORMAL || type != ST_SEP
        || m_object->parse(sp, False) != PS_NORMAL)
	{
		sp.adderror(PE_MEASURE_TEXT_NOOBJECT);
		return PS_ERROR;
	}
    
    if (sp.next(type) != PS_NORMAL || (type != ST_RP && type != ST_SEP))
    {
        sp.adderror(PE_FACTOR_NORPAREN);
        return PS_ERROR;
    }
    if (type == ST_SEP)
    {
        if (sp.parseexp(True, False, &m_mode) != PS_NORMAL)
        {
            sp.adderror(PE_MEASURE_TEXT_BADMODE);
            return PS_ERROR;
        }
        
        if (sp.next(type) != PS_NORMAL || (type != ST_RP && type != ST_SEP))
        {
            sp.adderror(PE_FACTOR_NORPAREN);
            return PS_ERROR;
        }
    }

	return PS_NORMAL;
}

void OXTMeasureText::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    
    OXTObject *t_object_ptr;
	uint4 parid;
    if (!m_object->getobj(ctxt, t_object_ptr, parid, True))
	{
        ctxt . LegacyThrow(EE_MEASURE_TEXT_NOOBJECT);
        return;
	}
    
    OXTObjectHandle t_there(t_object_ptr);
    OXTAutoStringRef t_text;
    if (!ctxt . EvalExprAsStringRef(m_text, EE_CHUNK_BADTEXT, &t_text))
        return;
    
    OXTAutoStringRef t_result;
    OXTAutoStringRef t_mode;
    if (!ctxt . EvalOptionalExprAsNullableStringRef(m_mode, EE_CHUNK_BADTEXT, &t_mode) ||
        !ctxt . EnsureObjectIsThere(t_there, EE_MEASURE_TEXT_NOOBJECT))
        return;

    OXTTextEvalMeasureText(ctxt, t_object_ptr, *t_text, *t_mode, m_is_unicode, &t_result);

    if (!ctxt . HasError())
    {
        r_value . stringref_value = OXTValueRetain(*t_result);
        r_value . type = kOXTExecValueTypeStringRef;
    }
}

///////////////////////////////////////////////////////////////////////////////

Parse_stat
OXTMessageDigestFunc::parse(OXTScriptPoint &sp,
                           Boolean the)
{
    OXTExpression *t_params[MAX_EXP];
    uint2 t_param_count = 0;

    if (getexps(sp, t_params, t_param_count) != PS_NORMAL ||
        (t_param_count != 2))
    {
        /* Wrong number of parameters or some other probleem */
        freeexps(t_params, t_param_count);

        sp.adderror(PE_MESSAGEDIGEST_BADPARAM);
        return PS_ERROR;
    }

    m_data.Reset(t_params[0]);
    m_type.Reset(t_params[1]);
    return PS_NORMAL;
}

void
OXTMessageDigestFunc::eval_ctxt(OXTExecContext &ctxt,
                               OXTExecValue &r_value)
{
    OXTNewAutoNameRef t_name;
    if (!ctxt.EvalExprAsNameRef(m_type.Get(), EE_MESSAGEDIGEST_BADTYPE, &t_name))
        return;
    OXTAutoDataRef t_data;
    if (!ctxt.EvalExprAsDataRef(m_data.Get(), EE_MESSAGEDIGEST_BADDATA, &t_data))
        return;
    OXTAutoDataRef t_digest;
    OXTFiltersEvalMessageDigest(ctxt, *t_data, *t_name, &t_digest);
    if (!ctxt.HasError())
    {
        r_value.dataref_value = t_digest.Take();
        r_value.type = kOXTExecValueTypeDataRef;
    }
}

///////////////////////////////////////////////////////////////////////////////

#ifdef _TEST
#include "test.h"

static void TestIsOperator(void)
{
    OXTTestAssertTrue("something is correct", true);
}

TEST_DEFINE(IsOperator, TestIsOperator)

#endif
