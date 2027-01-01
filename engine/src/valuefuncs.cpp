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

#include "valuefuncs.h"

#include "handler.h"
#include "param.h"
#include "scriptpt.h"
#include "variable.h"

////////////////////////////////////////////////////////////////////////////////

Parse_stat OXTFunction::parse(OXTScriptPoint &sp, Boolean the)
{
	if (!the)
	{
		if (get0params(sp) != PS_NORMAL)
		{
			sp.adderror(PE_FUNCTION_BADFORM);
			return PS_ERROR;
		}
	}
	else
		initpoint(sp);
	return PS_NORMAL;
}

OXTBaseConvert::~OXTBaseConvert()
{
	delete source;
	delete sourcebase;
	delete destbase;
}

Parse_stat OXTBaseConvert::parse(OXTScriptPoint &sp, Boolean the)
{
	if (get2or3params(sp, &source, &sourcebase, &destbase) != PS_NORMAL
	        || destbase == NULL)
	{
		sp.adderror(PE_BASECONVERT_BADPARAM);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTBaseConvert::eval_ctxt(OXTExecContext& ctxt, OXTExecValue& r_value)
{
    uinteger_t dbase;
    if (!ctxt . EvalExprAsUInt(destbase, EE_BASECONVERT_BADDESTBASE, dbase))
        return;
    
    uinteger_t sbase;
    if (!ctxt . EvalExprAsUInt(sourcebase, EE_BASECONVERT_BADSOURCEBASE, sbase))
        return;
    
    OXTAutoStringRef t_source;
    if (!ctxt . EvalExprAsStringRef(source, EE_BASECONVERT_BADSOURCE, &t_source))
        return;
    
	OXTMathEvalBaseConvert(ctxt, *t_source, sbase, dbase, r_value . stringref_value);
    r_value . type = kOXTExecValueTypeStringRef;
}

OXTChunkOffset::~OXTChunkOffset()
{
	delete part;
	delete whole;
	delete offset;
}

Parse_stat OXTChunkOffset::parse(OXTScriptPoint &sp, Boolean the)
{
	if (get2or3params(sp, &part, &whole, &offset) != PS_NORMAL)
	{
		sp.adderror(PE_OFFSET_BADPARAMS);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTChunkOffset::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    uinteger_t t_start;
    if (!ctxt . EvalOptionalExprAsUInt(offset, 0, EE_OFFSET_BADOFFSET, t_start))
        return;

    if (delimiter == CT_BYTE)
    {
        OXTAutoDataRef t_chunk;
        if (!ctxt . EvalExprAsDataRef(part, EE_OFFSET_BADPART, &t_chunk))
            return;
        
        OXTAutoDataRef t_string;
        if (!ctxt . EvalExprAsDataRef(whole, EE_OFFSET_BADWHOLE, &t_string))
            return;
        
        OXTStringsEvalByteOffset(ctxt, *t_chunk, *t_string, t_start, r_value . uint_value);
        r_value . type = kOXTExecValueTypeUInt;
        return;
    }
    
    OXTAutoStringRef t_chunk;
    if (!ctxt . EvalExprAsStringRef(part, EE_OFFSET_BADPART, &t_chunk))
        return;
    
    OXTAutoStringRef t_string;
    if (!ctxt . EvalExprAsStringRef(whole, EE_OFFSET_BADWHOLE, &t_string))
        return;
    
	switch (delimiter)
	{
	case CT_ITEM:
		OXTStringsEvalItemOffset(ctxt, *t_chunk, *t_string, t_start, r_value . uint_value);
		break;
	case CT_LINE:
		OXTStringsEvalLineOffset(ctxt, *t_chunk, *t_string, t_start, r_value . uint_value);
		break;
	case CT_WORD:
		OXTStringsEvalWordOffset(ctxt, *t_chunk, *t_string, t_start, r_value . uint_value);
		break;
    case CT_TOKEN:
        OXTStringsEvalTokenOffset(ctxt, *t_chunk, *t_string, t_start, r_value . uint_value);
        break;
	case CT_CHARACTER:
		OXTStringsEvalOffset(ctxt, *t_chunk, *t_string, t_start, r_value . uint_value);
		break;
    case CT_PARAGRAPH:
        OXTStringsEvalParagraphOffset(ctxt, *t_chunk, *t_string, t_start, r_value . uint_value);
        break;
    case CT_SENTENCE:
        OXTStringsEvalSentenceOffset(ctxt, *t_chunk, *t_string, t_start, r_value . uint_value);
        break;
    case CT_TRUEWORD:
        OXTStringsEvalTrueWordOffset(ctxt, *t_chunk, *t_string, t_start, r_value . uint_value);
        break;
    case CT_CODEPOINT:
        OXTStringsEvalCodepointOffset(ctxt, *t_chunk, *t_string, t_start, r_value . uint_value);
        break;
    case CT_CODEUNIT:
        OXTStringsEvalCodeunitOffset(ctxt, *t_chunk, *t_string, t_start, r_value . uint_value);
        break;
	default:
		OXTUnreachable();
		break;
	}
    
    r_value . type = kOXTExecValueTypeUInt;
}

OXTFormat::~OXTFormat()
{
	while (params != NULL)
	{
		OXTParameter *tparams = params;
		params = params->getnext();
		delete tparams;
	}
}

Parse_stat OXTFormat::parse(OXTScriptPoint &sp, Boolean the)
{
	sp.allowescapes(True);
	if (getparams(sp, &params) != PS_NORMAL || params == NULL)
	{
		sp.adderror(PE_FORMAT_BADPARAM, line, pos);
		return PS_ERROR;
	}
	sp.allowescapes(False);
	return PS_NORMAL;
}

void OXTFormat::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    OXTAutoValueRef t_format_valueref;
    OXTAutoStringRef t_format;
	OXTAutoValueRefArray t_values;
	uindex_t t_value_count = 0;
    if (!params->eval(ctxt, &t_format_valueref) || !ctxt . ConvertToString(*t_format_valueref, &t_format))
	{
		ctxt . LegacyThrow(EE_FORMAT_BADSOURCE);
		return;
	}

	OXTParameter *t_params = params->getnext();
	for (OXTParameter *p = t_params; p != nil; p = p->getnext())
		t_value_count++;

	OXTMust(t_values.New(t_value_count));
	for (uindex_t i = 0; i < t_value_count; i++)
	{
		if (!t_params->eval(ctxt, t_values[i]))
		{
			ctxt . LegacyThrow(EE_FORMAT_BADSOURCE);
			return;
		}

		t_params = t_params->getnext();
	}

	OXTStringsEvalFormat(ctxt, *t_format, *t_values, t_value_count, r_value . stringref_value);
    r_value . type = kOXTExecValueTypeStringRef;
}

OXTMatch::~OXTMatch()
{
	while (params != NULL)
	{
		OXTParameter *tparams = params;
		params = params->getnext();
		delete tparams;
	}
}

Parse_stat OXTMatch::parse(OXTScriptPoint &sp, Boolean the)
{
	sp.allowescapes(True);
	if (getparams(sp, &params) != PS_NORMAL || params == NULL
	        || params->getnext() == NULL)
	{
		sp.adderror(PE_MATCH_BADPARAM, line, pos);
		return PS_ERROR;
	}
	sp.allowescapes(False);
	return PS_NORMAL;
}

void OXTMatch::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    
    OXTAutoValueRef t_source_valueref;
    OXTAutoStringRef t_source;
    if (!params->eval(ctxt, &t_source_valueref))
    {
        ctxt . LegacyThrow(EE_MATCH_BADPARAM);
        return;
    }
    
    // SN-2015-07-27: [[ Bug 15379 ]] PCRE takes UTF-16 as input parameters, but
    //  if that input parameter is a DataRef, then we want to copy byte-to-unichar_t
    //  its contents. Otherwise, ConvertToString makes a native StringRef out of
    //  it, which will then be unnativised before being passed to OXTR_exec; any
    //  byte in the range [0x80;0xFF] will be converted from the OS-specific
    //  extended ASCII table to the corresponding Unicode char.
    bool t_success;
    if (OXTValueGetTypeCode(*t_source_valueref) == kOXTValueTypeCodeData)
        t_success = OXTStringCreateUnicodeStringFromData((OXTDataRef)*t_source_valueref, false, &t_source);
    else
        t_success = ctxt . ConvertToString(*t_source_valueref, &t_source);
    
    if (!t_success)
    {
        ctxt . LegacyThrow(EE_MATCH_BADPARAM);
        return;
    }

    OXTAutoValueRef t_pattern_valueref;
    OXTAutoStringRef t_pattern;
	if (!params->getnext()->eval(ctxt, &t_pattern_valueref) || !ctxt . ConvertToString(*t_pattern_valueref, &t_pattern))
	{
		ctxt . LegacyThrow(EE_MATCH_BADPATTERN);
		return;
	}
    
    OXTParameter *t_result_params = params->getnext()->getnext();
    uindex_t t_result_count = 0;
    for (OXTParameter *p = t_result_params; p != nil; p = p->getnext())
        t_result_count++;
    
    OXTAutoStringRefArray t_results;
    OXTMust(t_results.New(t_result_count));
    
    if (chunk)
        OXTStringsEvalMatchChunk(ctxt, *t_source, *t_pattern, *t_results, t_result_count, r_value . bool_value);
    else
        OXTStringsEvalMatchText(ctxt, *t_source, *t_pattern, *t_results, t_result_count, r_value . bool_value);
    r_value .type = kOXTExecValueTypeBool;
    
    if (!r_value . bool_value || ctxt . HasError())
    {
        return;
    }
    
    for (uindex_t i = 0; i < t_result_count; i++)
    {
        // AL-2014-09-09: [[ Bug 13359 ]] Make sure containers are used in case a param is a handler variable
		OXTContainer t_container;
		if (!t_result_params->evalcontainer(ctxt, t_container))
		{
			ctxt . LegacyThrow(EE_MATCH_BADDEST);
			return;
		}
		
        t_container.set_valueref(t_results[i]);
        
        t_result_params = t_result_params->getnext();
    }
}

OXTReplaceText::~OXTReplaceText()
{
	delete source;
	delete pattern;
	delete replacement;
}

Parse_stat OXTReplaceText::parse(OXTScriptPoint &sp, Boolean the)
{
	if (get2or3params(sp, &source, &pattern, &replacement) != PS_NORMAL
	        || replacement == NULL)
	{
		sp.adderror(PE_REPLACETEXT_BADPARAM);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTReplaceText::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    OXTAutoStringRef t_source;
    if (!ctxt . EvalExprAsStringRef(source, EE_REPLACETEXT_BADSOURCE, &t_source))
        return;

    OXTAutoStringRef t_pattern;
    if (!ctxt . EvalExprAsStringRef(pattern, EE_REPLACETEXT_BADPATTERN, &t_pattern))
        return;
	
    OXTAutoStringRef t_replacement;
    if (!ctxt . EvalExprAsStringRef(replacement, EE_REPLACETEXT_BADSOURCE, &t_replacement))
        return;
    
	OXTStringsEvalReplaceText(ctxt, *t_source, *t_pattern, *t_replacement, r_value . stringref_value);
    r_value . type = kOXTExecValueTypeStringRef;
}

OXTTextDecode::~OXTTextDecode()
{
    delete m_data;
    delete m_encoding;
}

Parse_stat OXTTextDecode::parse(OXTScriptPoint& sp, Boolean the)
{
    if (get1or2params(sp, &m_data, &m_encoding, the) != PS_NORMAL)
    {
        sp.adderror(PE_TEXTDECODE_BADPARAM);
        return PS_ERROR;
    }
    
    return PS_NORMAL;
}

void OXTTextDecode::eval_ctxt(OXTExecContext& ctxt, OXTExecValue& r_value)
{
    OXTAutoDataRef t_data;
    m_data->eval(ctxt, &t_data);
    if (ctxt.HasError())
    {
        ctxt.LegacyThrow(EE_TEXTDECODE_BADDATA);
        return;
    }
    
    OXTAutoStringRef t_encoding;
    if (m_encoding != NULL)
    {
        m_encoding->eval(ctxt, &t_encoding);
        if (ctxt.HasError())
        {
            ctxt.LegacyThrow(EE_TEXTDECODE_BADENCODING);
            return;
        }
    }
    else
    {
        t_encoding = OXTSTR("native");
    }
    
    OXTStringsEvalTextDecode(ctxt, *t_encoding, *t_data, r_value.stringref_value);
    r_value.type = kOXTExecValueTypeStringRef;
}

OXTTextEncode::~OXTTextEncode()
{
    delete m_string;
    delete m_encoding;
}

Parse_stat OXTTextEncode::parse(OXTScriptPoint& sp, Boolean the)
{
    if (get1or2params(sp, &m_string, &m_encoding, the) != PS_NORMAL)
    {
        sp.adderror(PE_TEXTENCODE_BADPARAM);
        return PS_ERROR;
    }
    
    return PS_NORMAL;
}

void OXTTextEncode::eval_ctxt(OXTExecContext& ctxt, OXTExecValue& r_value)
{
    OXTAutoStringRef t_string;
    m_string->eval(ctxt, &t_string);
    if (ctxt.HasError())
    {
        ctxt.LegacyThrow(EE_TEXTENCODE_BADTEXT);
        return;
    }
    
    OXTAutoStringRef t_encoding;
    if (m_encoding != NULL)
    {
        m_encoding->eval(ctxt, &t_encoding);
        if (ctxt.HasError())
        {
            ctxt.LegacyThrow(EE_TEXTENCODE_BADENCODING);
            return;
        }
    }
    else
    {
        t_encoding = OXTSTR("native");
    }
    
    OXTStringsEvalTextEncode(ctxt, *t_encoding, *t_string, r_value.dataref_value);
    r_value.type = kOXTExecValueTypeDataRef;
}

OXTNormalizeText::~OXTNormalizeText()
{
    delete m_text;
    delete m_form;
}

Parse_stat OXTNormalizeText::parse(OXTScriptPoint& sp, Boolean the)
{
    if (get2params(sp, &m_text, &m_form) != PS_NORMAL)
    {
        sp.adderror(PE_NORMALIZETEXT_BADPARAM);
        return PS_ERROR;
    }
    
    return PS_NORMAL;
}

void OXTNormalizeText::eval_ctxt(OXTExecContext& ctxt, OXTExecValue& r_value)
{
    OXTAutoStringRef t_text;
    m_text->eval(ctxt, &t_text);
    if (ctxt.HasError())
    {
        ctxt.LegacyThrow(EE_NORMALIZETEXT_BADTEXT);
        return;
    }
    
    OXTAutoStringRef t_form;
    m_form->eval(ctxt, &t_form);
    if (ctxt.HasError())
    {
        ctxt.LegacyThrow(EE_NORMALIZETEXT_BADFORM);
        return;
    }
    
    OXTStringsEvalNormalizeText(ctxt, *t_text, *t_form, r_value.stringref_value);
    r_value.type = kOXTExecValueTypeStringRef;
}

OXTCodepointProperty::~OXTCodepointProperty()
{
    delete m_codepoint;
    delete m_property;
}

Parse_stat OXTCodepointProperty::parse(OXTScriptPoint &sp, Boolean the)
{
    if (get2params(sp, &m_codepoint, &m_property) != PS_NORMAL)
    {
        sp.adderror(PE_CODEPOINTPROPERTY_BADPARAM);
        return PS_ERROR;
    }
    
    return PS_NORMAL;
}

void OXTCodepointProperty::eval_ctxt(OXTExecContext& ctxt, OXTExecValue& r_value)
{
    OXTAutoStringRef t_codepoint;
    m_codepoint->eval(ctxt, &t_codepoint);
    if (ctxt.HasError())
    {
        ctxt.LegacyThrow(EE_CODEPOINTPROPERTY_BADCODEPOINT);
        return;
    }
    
    OXTAutoStringRef t_property;
    m_property->eval(ctxt, &t_property);
    if (ctxt.HasError())
    {
        ctxt.LegacyThrow(EE_CODEPOINTPROPERTY_BADPROPERTY);
        return;
    }
    
    OXTStringsEvalCodepointProperty(ctxt, *t_codepoint, *t_property, r_value.valueref_value);
    r_value.type = kOXTExecValueTypeValueRef;
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: constant expressions (OXTExpression::findnonstatic). The
// functions below read nothing but their parameters and the local
// properties, so a constant's value may use them when their parameters are
// what such a value is made of. Each gives the first part of its
// parameters that is not, or nil.

static OXTExpression *OXTFunctionFindNonStatic(OXTExpression *p_first, OXTExpression *p_second = nil, OXTExpression *p_third = nil)
{
	OXTExpression *t_parts[3] = { p_first, p_second, p_third };
	for (int i = 0; i < 3; i++)
		if (t_parts[i] != nil)
		{
			OXTExpression *t_part = t_parts[i] -> findnonstatic();
			if (t_part != nil)
				return t_part;
		}
	return nil;
}

static OXTExpression *OXTFunctionFindNonStaticParams(OXTExpression *p_function, OXTParameter *p_params)
{
	for (OXTParameter *t_param = p_params; t_param != nil; t_param = t_param -> getnext())
	{
		// A parameter with no expression has been given a value, which no
		// parse does: refuse it rather than guess
		OXTExpression *t_exp = t_param -> getexpression();
		if (t_exp == nil)
			return p_function;
		OXTExpression *t_part = t_exp -> findnonstatic();
		if (t_part != nil)
			return t_part;
	}
	return nil;
}

OXTExpression *OXTParamFunction::findnonstatic(void)
{
	if (!ispure())
		return this;
	return OXTFunctionFindNonStaticParams(this, params);
}

OXTExpression *OXTFormat::findnonstatic(void)
{
	return OXTFunctionFindNonStaticParams(this, params);
}

OXTExpression *OXTRound::findnonstatic(void)
{
	return OXTFunctionFindNonStatic(source, digit);
}

OXTExpression *OXTStatRound::findnonstatic(void)
{
	return OXTFunctionFindNonStatic(source, digit);
}

OXTExpression *OXTAtan2::findnonstatic(void)
{
	return OXTFunctionFindNonStatic(s1, s2);
}

OXTExpression *OXTReplaceText::findnonstatic(void)
{
	return OXTFunctionFindNonStatic(source, pattern, replacement);
}

OXTExpression *OXTBaseConvert::findnonstatic(void)
{
	return OXTFunctionFindNonStatic(source, sourcebase, destbase);
}

OXTExpression *OXTChunkOffset::findnonstatic(void)
{
	return OXTFunctionFindNonStatic(part, whole, offset);
}

OXTExpression *OXTTextDecode::findnonstatic(void)
{
	return OXTFunctionFindNonStatic(m_data, m_encoding);
}

OXTExpression *OXTTextEncode::findnonstatic(void)
{
	return OXTFunctionFindNonStatic(m_string, m_encoding);
}

////////////////////////////////////////////////////////////////////////////////
