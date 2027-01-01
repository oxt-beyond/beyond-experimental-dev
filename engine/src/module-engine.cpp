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
#include "oxtio.h"

#include "object.h"
#include "stack.h"
#include "exec.h"
#include "scriptcontexts.h"
#include "chunk.h"
#include "scriptpt.h"
#include "param.h"
#include "card.h"
#include "redraw.h"
#include "eventqueue.h"
#include "globals.h"
#include "scriptresult.h"
#include "currentstacks.h"
#include "inputstate.h"
#include "hndlrlst.h"

#include "dispatch.h"
#include "notify.h"

#include "module-engine.h"
#include "widget.h"
#include "libscript/script.h"
#include "widget-ref.h"
#include "filepath.h"
#include "osspec.h"
#include "oxterror.h"
#include "util.h"

////////////////////////////////////////////////////////////////////////////////

static bool s_last_message_was_handled = false;

////////////////////////////////////////////////////////////////////////////////

OXTValueRef
OXTEngineEvalScriptResult (OXTExecContext& ctxt)
{
	if (OXTScriptResultIsClear())
	{
		return nil;
	}

	OXTAutoValueRef t_result(OXTScriptResultGet());
	if (!OXTExtensionConvertFromScriptType(ctxt, kOXTAnyTypeInfo,
	                                      InOut(t_result)))
	{
		return nil;
	}
	return t_result.Take();
}

////////////////////////////////////////////////////////////////////////////////

extern "C" OXT_DLLEXPORT_DEF OXTScriptObjectRef OXTEngineExecResolveScriptObject(OXTStringRef p_object_id)
{
    if (!OXTEngineEnsureScriptObjectAccessIsAllowed())
    {
        return nil;
    }
    
    OXTExecContext ctxt(OXTDefaultStackGet(), nil, nil);
    
	// Create a script point with the value we are taking the id from.
    OXTScriptPoint sp(p_object_id);
    
	// Create a new chunk object to parse the reference into.
    OXTChunk *t_chunk;
    t_chunk = new (nothrow) OXTChunk(False);
    if (t_chunk == nil)
    {
        OXTErrorThrowOutOfMemory();
        return nil;
    }
    
	// Attempt to parse a chunk. We also check that there is no 'junk' at
	// the end of the string - if there is, its an error. Note the errorlock
	// here - it stops parse errors being pushed onto OXTperror.
	// Then attempt to evaluate the object reference - this will only succeed
	// if the object exists.
    Symbol_type t_next_type;
    OXTObject *t_object;
    uint32_t t_part_id;
    {
        OXTErrorsLocked t_locked;
        if (t_chunk -> parse(sp, False) != PS_NORMAL ||
            sp.next(t_next_type) != PS_EOF ||
            t_chunk -> getobj(ctxt, t_object, t_part_id, False) != ES_NORMAL)
        {
            t_object = nil;
            t_part_id = 0;
        }
    }
    
    // We can get rid of the chunk now.
    delete t_chunk;
    
    // Now build our script object.
    OXTScriptObjectRef t_script_object;
    if (!OXTEngineScriptObjectCreate(t_object, t_part_id, t_script_object))
        return nil;
    
    return t_script_object;
}

//////////

extern "C" OXT_DLLEXPORT_DEF void OXTEngineExecGetPropertyOfScriptObject(OXTStringRef p_property, OXTScriptObjectRef p_object, OXTValueRef& r_value)
{
    if (!OXTEngineEnsureScriptObjectAccessIsAllowed())
    {
        return;
    }
    
	OXTObject *t_object;
	uint32_t t_part_id;
	if (!OXTEngineEvalObjectOfScriptObject(p_object, t_object, t_part_id))
    {
        return;
    }
	
    OXTExecContext ctxt(OXTDefaultStackGet(), nil, nil);

    // AL-2015-07-24: [[ Bug 15630 ]] Syntax binding dictates value returned as out parameter rather than directly
	r_value = OXTEngineGetPropertyOfObject(ctxt, p_property, t_object, t_part_id);
}

extern "C" OXT_DLLEXPORT_DEF void OXTEngineExecSetPropertyOfScriptObject(OXTValueRef p_value, OXTStringRef p_property, OXTScriptObjectRef p_object)
{
    if (!OXTEngineEnsureScriptObjectAccessIsAllowed())
    {
        return;
    }
    
	OXTObject *t_object;
	uint32_t t_part_id;
	if (!OXTEngineEvalObjectOfScriptObject(p_object, t_object, t_part_id))
		return;
	
    OXTExecContext ctxt(OXTDefaultStackGet(), nil, nil);

	OXTEngineSetPropertyOfObject(ctxt, p_property, t_object, t_part_id, p_value);
}

extern "C" OXT_DLLEXPORT_DEF void OXTEngineEvalOwnerOfScriptObject(OXTScriptObjectRef p_object, OXTScriptObjectRef &r_owner)
{
    // This method does't require any script interaction so it always allowed.
    
	OXTObject *t_object;
	uint32_t t_part_id;
	if (!OXTEngineEvalObjectOfScriptObject(p_object, t_object, t_part_id))
		return;
	
	OXTObject *t_owner;
	if (t_object->gettype() == CT_STACK && OXTdispatcher->ismainstack((OXTStack*)t_object))
		t_owner = nil;
	else
		t_owner = t_object->getparent();
	
	(void)OXTEngineScriptObjectCreate(t_owner, t_part_id, r_owner);
}

struct OXTScriptObjectChildControlsVisitor : public OXTObjectVisitor
{
	OXTScriptObjectChildControlsVisitor(OXTProperListRef p_list)
	{
		m_list = p_list;
	}
	
	virtual bool OnObject(OXTObject *p_object)
	{
		OXTAutoValueRefBase<OXTScriptObjectRef> t_object_ref;
		
		return OXTEngineScriptObjectCreate(p_object, 0, &t_object_ref) && OXTProperListPushElementOntoBack(m_list, *t_object_ref);
	}
	
	virtual bool OnStyledText(OXTStyledText *p_text)
	{
		// don't include styled text objects
		return true;
	}
	
	OXTProperListRef m_list;
};

extern "C" OXT_DLLEXPORT_DEF void OXTEngineEvalChildrenOfScriptObject(OXTScriptObjectRef p_object, OXTProperListRef &r_controls)
{
    // This method does't require any script interaction so it always allowed.
    
	OXTObject *t_object;
	uint32_t t_part_id;
	if (!OXTEngineEvalObjectOfScriptObject(p_object, t_object, t_part_id))
		return;
	
	OXTAutoProperListRef t_list;
	if (!OXTProperListCreateMutable(&t_list))
		return;
	
	OXTScriptObjectChildControlsVisitor t_visitor(*t_list);
	if (!t_object->visit_children(kOXTObjectVisitorHeirarchical, t_part_id, &t_visitor))
		return;
	
	(void)OXTProperListCopy(*t_list, r_controls);
}

/* TODO[C++11] This should be "static" but MSVC2010 doesn't support
 * using objects with internal linkage as non-type template
 * arguments. */
void OXTEngineFreeScriptParameters(OXTParameter* p_params)
{
	while(p_params != nil)
	{
		OXTParameter *t_param;
		t_param = p_params;
		p_params = p_params -> getnext();
		delete t_param;
	}
}

bool OXTEngineConvertToScriptParameters(OXTExecContext& ctxt, OXTProperListRef p_arguments, OXTParameter*& r_script_params)
{
    OXTAutoCustomPointer<OXTParameter, OXTEngineFreeScriptParameters> t_params;
    OXTParameter *t_last_param = nullptr;
	for(uint32_t i = 0; i < OXTProperListGetLength(p_arguments); i++)
	{
        OXTValueRef t_value;
        t_value = OXTValueRetain(OXTProperListFetchElementAtIndex(p_arguments, i));
        
        if (!OXTExtensionConvertToScriptType(ctxt, t_value))
        {
            OXTValueRelease(t_value);
            return false;
        }
        
		OXTParameter *t_param;
		t_param = new (nothrow) OXTParameter;
        
        /* setvalueref_argument retains its argument so set then release the
         * value */
		t_param -> setvalueref_argument(t_value);
        OXTValueRelease(t_value);
        
		if (t_last_param == nil)
			&t_params = t_param;
		else
			t_last_param -> setnext(t_param);
        
		t_last_param = t_param;
	}
    
    r_script_params = t_params.Release();
    return true;
}

OXTValueRef OXTEngineDoSendToObjectWithArguments(bool p_is_function, OXTStringRef p_message, OXTObject *p_object, OXTProperListRef p_arguments)
{
    OXTNewAutoNameRef t_message_as_name;
    if (!OXTNameCreate(p_message, &t_message_as_name))
        return nil;
    
    OXTExecContext ctxt(OXTDefaultStackGet(), nil, nil);
    OXTAutoCustomPointer<OXTParameter, OXTEngineFreeScriptParameters> t_params;
    t_params = nil;
    
    if (!OXTEngineConvertToScriptParameters(ctxt, p_arguments, &t_params))
        return nullptr;
    
	/* Clear any existing value from the result to enable testing
	 * whether dispatching generated a result. */
	OXTScriptResultClear();

    Exec_stat t_stat;
    t_stat = p_object -> dispatch(!p_is_function ? HT_MESSAGE : HT_FUNCTION, *t_message_as_name, *t_params);
    if (t_stat == ES_ERROR)
    {
        OXTEngineThrowScriptError();
        return nullptr;
    }
    
    if (t_stat == ES_NORMAL)
        s_last_message_was_handled = true;
    else
        s_last_message_was_handled = false;

    return OXTEngineEvalScriptResult(ctxt);
}

extern "C" OXT_DLLEXPORT_DEF OXTValueRef OXTEngineExecSendToScriptObjectWithArguments(bool p_is_function, OXTStringRef p_message, OXTScriptObjectRef p_object, OXTProperListRef p_arguments)
{
    if (!OXTEngineEnsureScriptObjectAccessIsAllowed())
        return nil;
    
	OXTObject *t_object;
	uint32_t t_part_id;
	if (!OXTEngineEvalObjectOfScriptObject(p_object, t_object, t_part_id))
		return nil;
	
    return OXTEngineDoSendToObjectWithArguments(p_is_function, p_message, t_object, p_arguments);
}

extern "C" OXT_DLLEXPORT_DEF OXTValueRef OXTEngineExecSendToScriptObject(bool p_is_function, OXTStringRef p_message, OXTScriptObjectRef p_object)
{
    return OXTEngineExecSendToScriptObjectWithArguments(p_is_function, p_message, p_object, kOXTEmptyProperList);
}

extern void OXTWidgetExecPostToParentWithArguments(OXTStringRef p_message, OXTProperListRef p_arguments);

extern "C" OXT_DLLEXPORT_DEF OXTValueRef OXTEngineExecSendWithArguments(bool p_is_function, OXTStringRef p_message, OXTProperListRef p_arguments)
{
    OXTObject *t_target = OXTEngineCurrentContextObject();
    
    if (t_target == nullptr)
    {
        return nullptr;
    }
    
    return OXTEngineDoSendToObjectWithArguments(p_is_function, p_message, t_target, p_arguments);
}

extern "C" OXT_DLLEXPORT_DEF OXTValueRef OXTEngineExecSend(bool p_is_function, OXTStringRef p_message)
{
    return OXTEngineExecSendWithArguments(p_is_function, p_message, kOXTEmptyProperList);
}

void OXTEngineDoPostToObjectWithArguments(OXTStringRef p_message, OXTObject *p_object, OXTProperListRef p_arguments)
{
    OXTNewAutoNameRef t_message_as_name;
    if (!OXTNameCreate(p_message, &t_message_as_name))
        return;
    
    OXTExecContext ctxt(OXTDefaultStackGet(), nil, nil);
    OXTParameter *t_params;
    t_params = nil;
    
    if (!OXTEngineConvertToScriptParameters(ctxt, p_arguments, t_params))
        return;
    
    OXTscreen -> addmessage(p_object, *t_message_as_name, 0.0f, t_params);
    
    OXTEngineRunloopBreakWait();
}

extern "C" OXT_DLLEXPORT_DEF void OXTEngineExecPostToScriptObjectWithArguments(OXTStringRef p_message, OXTScriptObjectRef p_object, OXTProperListRef p_arguments)
{
    if (!OXTEngineEnsureScriptObjectAccessIsAllowed())
        return;
    
	OXTObject *t_object;
	uint32_t t_part_id;
	if (!OXTEngineEvalObjectOfScriptObject(p_object, t_object, t_part_id))
		return;
    
    OXTEngineDoPostToObjectWithArguments(p_message, t_object, p_arguments);
}

extern "C" OXT_DLLEXPORT_DEF void OXTEngineExecPostToScriptObject(OXTStringRef p_message, OXTScriptObjectRef p_object)
{
    OXTEngineExecPostToScriptObjectWithArguments(p_message, p_object, kOXTEmptyProperList);
}

extern "C" OXT_DLLEXPORT_DEF void OXTEngineExecPostWithArguments(OXTStringRef p_message, OXTProperListRef p_arguments)
{
    if (OXTWidgetGetCurrent() && !OXTWidgetIsRoot(OXTWidgetGetCurrent()))
    {
        OXTWidgetExecPostToParentWithArguments(p_message, p_arguments);
        return;
    }
    
    OXTObject *t_target = OXTEngineCurrentContextObject();
    
    if (t_target != nullptr)
    {
        OXTEngineDoPostToObjectWithArguments(p_message, t_target, p_arguments);
    }
}

extern "C" OXT_DLLEXPORT_DEF void OXTEngineExecPost(OXTStringRef p_message)
{
    OXTEngineExecPostWithArguments(p_message, kOXTEmptyProperList);
}

extern "C" OXT_DLLEXPORT_DEF void OXTEngineEvalMessageWasHandled(bool& r_handled)
{
    r_handled = s_last_message_was_handled;
}

extern "C" OXT_DLLEXPORT_DEF void OXTEngineEvalMessageWasNotHandled(bool& r_not_handled)
{
    bool t_handled;
    OXTEngineEvalMessageWasHandled(t_handled);
    r_not_handled = !t_handled;
}

extern "C" OXT_DLLEXPORT_DEF void OXTEngineEvalCaller(OXTScriptObjectRef& r_script_object)
{
    // OXT-Beyond: nobody has called the handler of a widget that draws itself,
    // for example. The engine crashed
    OXTExecContext *t_caller = OXTScriptCaller::Get();
    if (t_caller == nil || t_caller->GetObject() == nil)
    {
        OXTErrorCreateAndThrow(kOXTGenericErrorTypeInfo, "reason", OXTSTR("no script has called this handler"), nil);
        return;
    }

    if (!OXTEngineScriptObjectCreate(t_caller->GetObject(), 0, r_script_object))
        return;
}
////////////////////////////////////////////////////////////////////////////////

static OXTValueRef
OXTEngineDoExecuteScriptInObjectWithArguments(OXTStringRef p_script, OXTObject *p_object, OXTProperListRef p_arguments)
{
	if (p_object == nil)
	{
        p_object = OXTEngineCurrentContextObject();
        
        if (p_object == nullptr)
        {
        	return nullptr;
		}
	}
	
	OXTExecContext ctxt(p_object, nil, nil);
	OXTAutoCustomPointer<OXTParameter, OXTEngineFreeScriptParameters> t_params;
	
	if (!OXTEngineConvertToScriptParameters(ctxt, p_arguments, &t_params))
        return nullptr;
	
	OXTRedrawLockScreen();
	
	/* Keep the script's errors (domess discards them by default), so that
	 * the LCB error can say what went wrong. */
	OXTAutoStringRef t_parse_errors;
	Exec_stat t_stat;
	t_stat = p_object -> domess(p_script,
								*t_params,
								false,
								&(&t_parse_errors));
	
	OXTRedrawUnlockScreen();
	
	if (t_stat == ES_ERROR)
	{
        /* The LCB error now carries the script's first error, and is
         * located at the LCB statement. The engine's list is cleared, as
         * domess would have done: its lines are about the wrapped script,
         * not about any object's script. */
        OXTEngineThrowScriptError(*t_parse_errors);
        OXTeerror->clear();
        return nullptr;
	}
	
	return OXTEngineEvalScriptResult(ctxt);
}

extern "C" OXT_DLLEXPORT_DEF OXTValueRef OXTEngineExecExecuteScriptInScriptObjectWithArguments(OXTStringRef p_script, OXTScriptObjectRef p_object, OXTProperListRef p_arguments)
{
	if (!OXTEngineEnsureScriptObjectAccessIsAllowed())
		return nil;
	
	OXTObject *t_object = nil;
	uint32_t t_part_id = 0;
	if (p_object != nil)
	{
		if (!OXTEngineEvalObjectOfScriptObject(p_object, t_object, t_part_id))
			return nil;
	}

	return OXTEngineDoExecuteScriptInObjectWithArguments(p_script, t_object, p_arguments);
}

extern "C" OXT_DLLEXPORT_DEF OXTValueRef OXTEngineExecExecuteScriptInScriptObject(OXTStringRef p_script, OXTScriptObjectRef p_object)
{
	return OXTEngineExecExecuteScriptInScriptObjectWithArguments(p_script, p_object, kOXTEmptyProperList);
}

extern "C" OXT_DLLEXPORT_DEF OXTValueRef OXTEngineExecExecuteScriptWithArguments(OXTStringRef p_script, OXTProperListRef p_arguments)
{
	return OXTEngineExecExecuteScriptInScriptObjectWithArguments(p_script,
																nil,
																p_arguments);
}

extern "C" OXT_DLLEXPORT_DEF OXTValueRef OXTEngineExecExecuteScript(OXTStringRef p_script)
{
	return OXTEngineExecExecuteScriptInScriptObjectWithArguments(p_script,
																nil,
																kOXTEmptyProperList);
}

////////////////////////////////////////////////////////////////////////////////

static OXTStringRef s_log_buffer = nil;
static bool s_log_update_pending = false;

class OXTEngineLogChangedEvent: public OXTCustomEvent
{
public:
    void Destroy(void)
    {
        delete this;
    }
    
    void Dispatch(void)
    {
        OXTDefaultStackGet() -> getcard() -> message_with_valueref_args(OXTNAME("logChanged"), s_log_buffer);
        (void)OXTStringRemove(s_log_buffer, OXTRangeMake(0, OXTStringGetLength(s_log_buffer)));
        s_log_update_pending = false;
    }
};

extern "C" OXT_DLLEXPORT_DEF void OXTEngineExecLog(OXTValueRef p_message)
{
	if (p_message == nil)
		p_message = kOXTNull;

    OXTAutoStringRef t_message_desc;
    if (!OXTValueCopyDescription(p_message, &t_message_desc))
        return;

#ifdef _SERVER
	OXTAutoStringRefAsSysString t_sys_string;
	t_sys_string . Lock(*t_message_desc);

	OXTS_write(*t_sys_string, 1, (uint4)t_sys_string . Size(), IO_stderr);
	OXTS_write("\n", 1, 1, IO_stderr);

	OXTS_flush(IO_stderr);

#else
    if (!OXTStringIsEmpty(s_log_buffer))
    {
        if (!OXTStringAppendChar(s_log_buffer, '\n'))
            return;
    }


    if (!OXTStringAppend(s_log_buffer, *t_message_desc))
        return;
    
    if (s_log_update_pending)
        return;
    
    s_log_update_pending = true;
    OXTEventQueuePostCustom(new OXTEngineLogChangedEvent);
#endif
}

extern "C" OXT_DLLEXPORT_DEF void OXTEngineExecLogWithValues(OXTStringRef p_message, OXTProperListRef p_values)
{
    OXTAutoStringRef t_formatted_message;
    if (!OXTStringCreateMutable(0, &t_formatted_message))
        return;
    
    uindex_t t_value_index;
    t_value_index = 0;
    for(uindex_t i = 0; i < OXTStringGetLength(p_message); i++)
    {
        if (OXTStringGetCharAtIndex(p_message, i) == '%')
        {
            if (i + 1 < OXTStringGetLength(p_message) &&
                OXTStringGetCharAtIndex(p_message, i + 1) == '@')
            {
                i += 1;
                if (t_value_index < OXTProperListGetLength(p_values))
                {
                    OXTAutoStringRef t_value_as_string;
                    if (!OXTValueCopyDescription(OXTProperListFetchElementAtIndex(p_values, t_value_index), &t_value_as_string))
                    {
                        if (!OXTStringAppendNativeChars(*t_formatted_message, (const char_t *)"<unknown>", OXTCStringLength("<unknown>")))
                            return;
                    }
                    else
                    {
                        if (!OXTStringAppend(*t_formatted_message, *t_value_as_string))
                            return;
                    }
                    
                    t_value_index += 1;
                }
                else
                {
                    if (!OXTStringAppendNativeChars(*t_formatted_message, (const char_t *)"<overflow>", OXTCStringLength("<overflow>")))
                        return;
                }
                
                continue;
            }
        }
        
        if (!OXTStringAppendChar(*t_formatted_message, OXTStringGetCharAtIndex(p_message, i)))
            return;
    }
    
    OXTEngineExecLog(*t_formatted_message);
}

////////////////////////////////////////////////////////////////////////////////

extern "C" OXT_DLLEXPORT_DEF void
OXTEngineEvalTheColumnDelimiter(OXTStringRef& r_del)
{
    OXTExecContext *t_caller = OXTScriptCaller::Get();
    OXTStringRef t_del =
        t_caller != nil ? t_caller->GetColumnDelimiter() : OXTSTR("\t");

    r_del = OXTValueRetain(t_del);
}

extern "C" OXT_DLLEXPORT_DEF void
OXTEngineEvalTheRowDelimiter(OXTStringRef& r_del)
{
    OXTExecContext *t_caller = OXTScriptCaller::Get();
    OXTStringRef t_del =
        t_caller != nil ? t_caller->GetRowDelimiter() : OXTSTR("\n");
    
    r_del = OXTValueRetain(t_del);
}

extern "C" OXT_DLLEXPORT_DEF void
OXTEngineEvalTheLineDelimiter(OXTStringRef& r_del)
{
    OXTExecContext *t_caller = OXTScriptCaller::Get();
    OXTStringRef t_del =
            t_caller != nil ? t_caller->GetLineDelimiter() : OXTSTR("\n");

    r_del = OXTValueRetain(t_del);
}

extern "C" OXT_DLLEXPORT_DEF void
OXTEngineEvalTheItemDelimiter(OXTStringRef& r_del)
{
    OXTExecContext *t_caller = OXTScriptCaller::Get();
    OXTStringRef t_del =
            t_caller != nil ? t_caller->GetItemDelimiter() : OXTSTR(",");
    
    r_del = OXTValueRetain(t_del);
}

////////////////////////////////////////////////////////////////////////////////

extern bool OXTEngineLookupResourcePathForModule(OXTScriptModuleRef p_module, OXTStringRef &r_resource_path);

extern "C" OXT_DLLEXPORT_DEF void
OXTEngineEvalMyResourcesFolder(OXTStringRef& r_folder)
{
    OXTScriptModuleRef t_module = OXTScriptGetCurrentModule();
    if (t_module == nullptr)
    {
        r_folder = nullptr;
        return;
    }
    
    if (!OXTEngineLookupResourcePathForModule(t_module,
                                             r_folder))
    {
        r_folder = nullptr;
        return;
    }
}

////////////////////////////////////////////////////////////////////////////////

extern "C" OXT_DLLEXPORT_DEF void
OXTEngineEvalKeyIsDown(uint8_t p_key, bool p_event, bool& r_down)
{
    uint8_t t_modifier = 0;
    switch (p_key)
    {
        case 0:
            t_modifier = MS_SHIFT;
            break;
        case 1:
            t_modifier = MS_CONTROL;
            break;
        case 2:
            t_modifier = MS_MAC_CONTROL;
            break;
        case 3:
            t_modifier = MS_MOD1;
            break;
        case 4:
            t_modifier = MS_CAPS_LOCK;
            break;
        default:
            r_down = false;
            OXTUnreachable();
            break;
    }
    
    if (p_event)
    {
        r_down = (OXTInputGetModifiers() & t_modifier) != 0;
    }
    else
    {
        r_down = (OXTscreen->querymods() & t_modifier) != 0;
    }
}

////////////////////////////////////////////////////////////////////////////////


static OXTStringRef
OXTEngineDoResolveFilePathRelativeToStack(OXTStringRef p_filepath, OXTStack *p_stack)
{
    if (!OXTPathIsAbsolute(p_filepath))
    {
        if (p_stack == nullptr)
        {
            OXTObject *t_target = OXTEngineCurrentContextObject();
            
            if (t_target == nullptr)
            {
                return nullptr;
            }
            
            p_stack = t_target->getstack();
        }
        
        // else try to resolve from stack file location
        OXTAutoStringRef t_resolved;
        if (p_stack->resolve_relative_path(p_filepath, &t_resolved))
        {
            return t_resolved.Take();
        }
        
        // else try to resolve from current folder
        if (OXTS_resolvepath(p_filepath, &t_resolved))
        {
            return t_resolved.Take();
        }
    }
            
    return OXTValueRetain(p_filepath);;
}

extern "C" OXT_DLLEXPORT_DEF OXTStringRef OXTEngineExecResolveFilePathRelativeToObject(OXTStringRef p_filepath, OXTScriptObjectRef p_object)
{
    if (!OXTEngineEnsureScriptObjectAccessIsAllowed())
        return nullptr;
    
    OXTStack *t_stack = nullptr;
    if (p_object != nullptr)
    {
        OXTObject *t_object = nullptr;
        uint32_t t_part_id = 0;
        if (!OXTEngineEvalObjectOfScriptObject(p_object, t_object, t_part_id))
            return nullptr;
        
        t_stack = t_object->getstack();
    }
    
    return OXTEngineDoResolveFilePathRelativeToStack(p_filepath, t_stack);
}

extern "C" OXT_DLLEXPORT_DEF OXTStringRef OXTEngineExecResolveFilePath(OXTStringRef p_filepath)
{
    if (!OXTEngineEnsureScriptObjectAccessIsAllowed())
        return nullptr;
    
    return OXTEngineDoResolveFilePathRelativeToStack(p_filepath, nullptr);
}

////////////////////////////////////////////////////////////////////////////////

extern "C" bool com_livecode_engine_Initialize(void)
{
	if (!OXTEngineScriptObjectInitialize())
		return false;
	
	if (!OXTStringCreateMutable(0, s_log_buffer))
		return false;
    
    return true;
}

extern "C" void com_livecode_engine_Finalize(void)
{
    OXTValueRelease(s_log_buffer);
    OXTEngineScriptObjectFinalize();
}

////////////////////////////////////////////////////////////////////////////////
