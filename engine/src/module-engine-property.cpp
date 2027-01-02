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

////////////////////////////////////////////////////////////////////////////////

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "exec.h"
#include "executionerrors.h"
#include "oxterror.h"
#include "object.h"
#include "parseerrors.h"
#include "scriptpt.h"
#include "util.h"

#include "module-engine.h"

////////////////////////////////////////////////////////////////////////////////

// A property of an object, for xTalk Builder code, which has its name as text ("get property ...
// of ..."), and the error of a script, which such code has as one of its own.

/* Describes the first error in an engine error list, whose lines read
 * "code,line,column,token", using the error's text where the engine has it
 * (the IDE carries the texts, standalones don't). A line that isn't in that
 * form, such as the value of a "throw", is used as it is. The line number is
 * reduced by p_line_offset, for a script run inside a wrapper handler, and
 * left out if p_line_offset is -1. */
static bool OXTEngineDescribeFirstScriptError(OXTStringRef p_errors, const char *p_texts, int32_t p_line_offset, OXTStringRef& r_description)
{
    OXTAutoStringRef t_first, t_rest;
    if (!OXTStringDivideAtChar(p_errors, '\n', kOXTStringOptionCompareExact, &t_first, &t_rest))
        return false;
    
    OXTAutoStringRef t_code_string, t_after_code, t_line_string, t_after_line, t_column_string, t_token;
    if (!OXTStringDivideAtChar(*t_first, ',', kOXTStringOptionCompareExact, &t_code_string, &t_after_code) ||
        !OXTStringDivideAtChar(*t_after_code, ',', kOXTStringOptionCompareExact, &t_line_string, &t_after_line) ||
        !OXTStringDivideAtChar(*t_after_line, ',', kOXTStringOptionCompareExact, &t_column_string, &t_token))
        return false;
    
    int4 t_code, t_line, t_column;
    if (!OXTU_stoi4(*t_code_string, t_code) || t_code <= 0 ||
        !OXTU_stoi4(*t_line_string, t_line) ||
        !OXTU_stoi4(*t_column_string, t_column))
        return OXTStringCopy(*t_first, r_description);
    
    /* The texts are one line per error code, starting with code 1. */
    const char *t_text = p_texts;
    for (int4 i = 1; i < t_code && t_text != nil; i++)
    {
        t_text = strchr(t_text, '\n');
        if (t_text != nil)
            t_text += 1;
    }
    
    OXTAutoStringRef t_description;
    if (t_text != nil && *t_text != '\0' && *t_text != '\n')
    {
        const char *t_text_end = strchr(t_text, '\n');
        size_t t_text_length = t_text_end != nil ? size_t(t_text_end - t_text) : strlen(t_text);
        if (!OXTStringCreateWithNativeChars((const char_t *)t_text, uindex_t(t_text_length), &t_description))
            return false;
    }
    else if (!OXTStringFormat(&t_description, "error %d", t_code))
        return false;
    
    if (p_line_offset >= 0 && t_line > p_line_offset &&
        !OXTStringAppendFormat(*t_description, " at line %d", t_line - p_line_offset))
        return false;
    
    if (!OXTStringIsEmpty(*t_token) &&
        !OXTStringAppendFormat(*t_description, " near \"%@\"", *t_token))
        return false;
    
    return OXTStringCopy(*t_description, r_description);
}

/* Throws "script error", adding the first parse error if there are any
 * (from a script that domess ran as the body of an "on message" handler, so
 * its line 1 is line 2 there), otherwise the first execution error. That
 * one's line may be in any script, so it is left out. The engine's list of
 * execution errors is left as it is. */
bool OXTEngineThrowScriptError(OXTStringRef p_parse_errors)
{
    OXTAutoStringRef t_execution_errors;
    OXTStringRef t_errors;
    const char *t_texts;
    int32_t t_line_offset;
    if (p_parse_errors != nil && !OXTStringIsEmpty(p_parse_errors))
    {
        t_errors = p_parse_errors;
        t_texts = OXTparsingerrors;
        t_line_offset = 1;
    }
    else
    {
        OXTMust(OXTeerror->copyasstringref(&t_execution_errors));
        t_errors = *t_execution_errors;
        t_texts = OXTexecutionerrors;
        t_line_offset = -1;
    }
    
    OXTAutoStringRef t_description;
    if (t_errors != nil && !OXTStringIsEmpty(t_errors) &&
        OXTEngineDescribeFirstScriptError(t_errors, t_texts, t_line_offset, &t_description))
        return OXTErrorThrowGenericWithMessage(OXTSTR("script error: %{description}"), "description", *t_description, nil);
    
    OXTErrorCreateAndThrow(kOXTGenericErrorTypeInfo, "reason", OXTSTR("script error"), nil);
    return false;
}

////////////////////////////////////////////////////////////////////////////////

static Properties parse_property_name(OXTStringRef p_name)
{
	OXTScriptPoint t_sp(p_name);
	Symbol_type t_type;
	const LT *t_literal;
	if (t_sp . next(t_type) &&
		t_sp . lookup(SP_FACTOR, t_literal) == PS_NORMAL &&
		t_literal -> type == TT_PROPERTY)
    {
        Properties t_which = (Properties)t_literal -> which;
        
        // check for object property modifiers
        if (t_which == P_SHORT || t_which == P_LONG || t_which == P_ABBREVIATE)
        {
            if (t_sp . next(t_type) &&
                t_sp . lookup(SP_FACTOR, t_literal) == PS_NORMAL &&
                t_literal -> type == TT_PROPERTY)
            {
                if (t_literal->which == P_ID || t_literal->which == P_NAME || t_literal->which == P_OWNER)
                {
                    t_which = (Properties)(t_literal->which + t_which - P_SHORT + 1);
                }
            }
        }
        
        if (t_sp . next(t_type) == PS_EOF)
            return t_which;
    }
    
	return P_CUSTOM;
}

OXTValueRef OXTEngineGetPropertyOfObject(OXTExecContext &ctxt, OXTStringRef p_property, OXTObject *p_object, uint32_t p_part_id)
{
	Properties t_prop;
	t_prop = parse_property_name(p_property);
	
	OXTExecValue t_value;
	
	if (t_prop == P_CUSTOM)
	{
		OXTNewAutoNameRef t_propset_name, t_propset_key;
		t_propset_name = p_object -> getdefaultpropsetname();
		if (!OXTNameCreate(p_property, &t_propset_key))
			return nil;
		p_object -> getcustomprop(ctxt, *t_propset_name, *t_propset_key, nil, t_value);
	}
	else
		p_object -> getprop(ctxt, p_part_id, t_prop, nil, False, t_value);
	
	if (ctxt . HasError())
	{
		OXTEngineThrowScriptError();
		return nil;
	}
	
	// This function only relies on throws from libfoundation, so we don't have to do any higher-level
	// error prodding.
	OXTValueRef t_value_ref;
	OXTExecTypeConvertAndReleaseAlways(ctxt, t_value . type, &t_value, kOXTExecValueTypeValueRef, &t_value_ref);
	if (ctxt . HasError())
		return nil;
	
	return t_value_ref;
}

// IM-2015-02-23: [[ WidgetPopup ]] Factored-out function for setting the named property of an object to a value.
void OXTEngineSetPropertyOfObject(OXTExecContext &ctxt, OXTStringRef p_property, OXTObject *p_object, uint32_t p_part_id, OXTValueRef p_value)
{
    OXTValueRef t_value_copy;
    t_value_copy = OXTValueRetain(p_value);
    
    if (!OXTExtensionConvertToScriptType(ctxt, t_value_copy))
    {
        OXTValueRelease(t_value_copy);
        return;
    }
    
	Properties t_prop;
	t_prop = parse_property_name(p_property);
    
    // It seems using 'setproperty' takes the value in the execvalue :S
	OXTExecValue t_value;
    t_value . type = kOXTExecValueTypeValueRef;
    t_value . valueref_value = t_value_copy;
    
    if (t_prop == P_CUSTOM)
    {
        OXTNewAutoNameRef t_propset_name, t_propset_key;
		t_propset_name = p_object -> getdefaultpropsetname();
        if (!OXTNameCreate(p_property, &t_propset_key))
        {
            OXTValueRelease(t_value_copy);
            return;
        }
		// OXT-Beyond: the names first, as in OXTChunk::getsetcustomprop: a
		// setProp handler may run from here
		OXTNameRef t_set_name, t_set_key;
		t_set_name = *t_propset_name;
		t_set_key = *t_propset_key;
		p_object -> setcustomprop(ctxt, t_set_name, t_set_key, nil, t_value);
    }
    else
		p_object -> setprop(ctxt, p_part_id, t_prop, nil, False, t_value);
    
    if (ctxt . HasError())
    {
        OXTEngineThrowScriptError();
        return;
    }
}

////////////////////////////////////////////////////////////////////////////////
