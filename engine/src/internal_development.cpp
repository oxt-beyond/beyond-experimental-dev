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
   Seth Morrow (2026) and Tom Perry (2026); its Git history and CHANGELOG.md
   say what changed. */

////////////////////////////////////////////////////////////////////////////////
//
//  Private Source File:
//    internal_development.cpp
//
//  Description:
//    This file contains the implementation of the internal engine command
//    syntax for the ide engine.
//
//  Todo:
//    2009-06-29 MW Add support for generate_uuid for linux where libuuid is not
//                  available.
//
//  Changes:
//    2010-05-09 MW Refactored from internal.cpp
//
////////////////////////////////////////////////////////////////////////////////

#include "prefix.h"

#include "globdefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "filedefs.h"
#include "oxtio.h"


#include "exec.h"
#include "handler.h"
#include "scriptpt.h"
#include "newobj.h"
#include "cmds.h"
#include "chunk.h"
#include "param.h"
#include "property.h"
#include "object.h"
#include "button.h"
#include "field.h"
#include "image.h"
#include "card.h"
#include "eps.h"
#include "graphic.h"
#include "group.h"
#include "scrolbar.h"
#include "player.h"
#include "aclip.h"
#include "vclip.h"
#include "stack.h"
#include "dispatch.h"
#include "stacklst.h"
#include "sellst.h"
#include "undolst.h"
#include "util.h"
#include "date.h"
#include "printer.h"
#include "hndlrlst.h"
#include "osspec.h"


#include "globals.h"
#include "currentstacks.h"
#include "engine-settings.h"
#include "internal.h"
#include "ide.h"
#include "bsdiff.h"
#ifdef _MACOSX
#include "build_macarm.h"
#include "dump_stack.h"
#endif
#include "respring.h"
#include "nomemory.h"


////////////////////////////////////////////////////////////////////////////////

class OXTInternalBreak: public OXTStatement
{
public:
	OXTInternalBreak(void) {}
	~OXTInternalBreak(void) {}

	Parse_stat parse(OXTScriptPoint& sp)
	{
		return PS_NORMAL;
	}

    void exec_ctxt(OXTExecContext &ctxt)
	{
#if defined(WIN32) && defined(_DEBUG)
		_CrtDbgBreak();
#endif
	}
};

class OXTInternalCall: public OXTStatement
{
public:
	OXTInternalCall(void)
	{
		m_noun = nil;
	}

	~OXTInternalCall(void)
	{
		delete m_noun;
	}

	Parse_stat parse(OXTScriptPoint& sp)
	{
		if (sp . parseexp(False, True, &m_noun) != PS_NORMAL)
		{
			sp.adderror(PE_PUT_BADEXP);
			return PS_ERROR;
		}

		return PS_NORMAL;
	}

    void exec_ctxt(OXTExecContext &ctxt)
    {
	}

private:
	OXTExpression *m_noun;
};

class OXTInternalBsDiff: public OXTStatement
{
public:
	OXTInternalBsDiff(void)
	{
		m_old_file = nil;
		m_new_file = nil;
		m_patch_file = nil;
	}

	~OXTInternalBsDiff(void)
	{
		delete m_old_file;
		delete m_new_file;
		delete m_patch_file;
	}

	Parse_stat parse(OXTScriptPoint& sp)
	{
		initpoint(sp);

		if (sp . parseexp(False, True, &m_old_file) != PS_NORMAL)
			return PS_ERROR;
		if (sp . skip_token(SP_FACTOR, TT_TO, PT_TO) != PS_NORMAL)
			return PS_ERROR;
		if (sp . parseexp(False, True, &m_new_file) != PS_NORMAL)
			return PS_ERROR;
		if (sp . skip_token(SP_FACTOR, TT_PREP, PT_INTO) != PS_NORMAL)
			return PS_ERROR;
		if (sp . parseexp(False, True, &m_patch_file) != PS_NORMAL)
			return PS_ERROR;

		return PS_NORMAL;
	}

    void exec_ctxt(OXTExecContext &ctxt)
    {
		bool t_success;
		t_success = true;

		OXTAutoStringRef t_old_filename;
        if (!ctxt . EvalExprAsStringRef(m_old_file, EE_INTERNAL_BSDIFF_BADOLD, &t_old_filename))
            return;

		OXTAutoStringRef t_new_filename;
        if (!ctxt . EvalExprAsStringRef(m_new_file, EE_INTERNAL_BSDIFF_BADNEW, &t_new_filename))
            return;

		OXTAutoStringRef t_patch_filename;
        if (!ctxt . EvalExprAsStringRef(m_patch_file, EE_INTERNAL_BSDIFF_BADPATCH, &t_patch_filename))
            return;

		IO_handle t_old_handle;
		t_old_handle = nil;
		if (t_success)
		{
			t_old_handle = OXTS_open(*t_old_filename, kOXTOpenFileModeRead, False, False, 0);
			if (t_old_handle == nil)
				t_success = false;
		}

		IO_handle t_new_handle;
		t_new_handle = nil;
		if (t_success)
		{
			t_new_handle = OXTS_open(*t_new_filename, kOXTOpenFileModeRead, False, False, 0);
			if (t_new_handle == nil)
				t_success = false;
		}

		IO_handle t_patch_handle;
		t_patch_handle = nil;
		if (t_success)
		{
			t_patch_handle = OXTS_open(*t_patch_filename, kOXTOpenFileModeWrite, False, False, 0);
			if (t_patch_handle == nil)
				t_success = false;
		}

		if (t_success)
		{
			InputStream t_new_stream, t_old_stream;
			OutputStream t_patch_stream;
			t_new_stream . handle = t_new_handle;
			t_old_stream . handle = t_old_handle;
			t_patch_stream . handle = t_patch_handle;
			t_success = OXTBsDiffBuild(&t_old_stream, &t_new_stream, &t_patch_stream);
		}

		if (t_success)
            ctxt . SetTheResultToEmpty();
		else
            ctxt . SetTheResultToCString("patch building failed");

		if (t_patch_handle != nil)
			OXTS_close(t_patch_handle);
		if (t_new_handle != nil)
			OXTS_close(t_new_handle);
		if (t_old_handle != nil)
            OXTS_close(t_old_handle);
	}

private:
	struct InputStream: public OXTBsDiffInputStream
	{
		IO_handle handle;

		bool Measure(uint32_t& r_size)
		{
			r_size = (uint32_t)OXTS_fsize(handle);
			return true;
		}

		bool ReadBytes(void *p_buffer, uint32_t p_count)
		{
			return IO_read(p_buffer, p_count, handle) == IO_NORMAL;

		}

		bool ReadInt32(int32_t& r_value)
		{
			return IO_read_int4(&r_value, handle) == IO_NORMAL;
		}
	};

	struct OutputStream: public OXTBsDiffOutputStream
	{
		IO_handle handle;

		bool Rewind(void)
		{
			return OXTS_seek_set(handle, 0) == IO_NORMAL;
		}

		bool WriteBytes(const void *buffer, uint32_t count)
		{
			return IO_write(buffer, 1, count, handle) == IO_NORMAL;
		}

		bool WriteInt32(int32_t value)
		{
			return IO_write_int4(value, handle) == IO_NORMAL;
		}
	};

	OXTExpression *m_old_file;
	OXTExpression *m_new_file;
	OXTExpression *m_patch_file;
};

////////////////////////////////////////////////////////////////////////////////

class OXTInternalBootstrap: public OXTStatement
{
public:
	OXTInternalBootstrap(void)
	{
		m_stackfile = nil;
	}

	~OXTInternalBootstrap(void)
	{
		delete m_stackfile;
	}

	Parse_stat parse(OXTScriptPoint& sp)
	{
		if (sp . parseexp(False, True, &m_stackfile) != PS_NORMAL)
		{
			sp.adderror(PE_PUT_BADEXP);
			return PS_ERROR;
		}

		return PS_NORMAL;
	}

    void exec_ctxt(OXTExecContext &ctxt)
    {
        OXTNewAutoNameRef t_name;
        if (!ctxt . EvalExprAsNameRef(m_stackfile, EE_INTERNAL_BOOTSTRAP_BADSTACK, &t_name))
            return;

        OXTStack *t_new_home;
		t_new_home = OXTdispatcher -> findstackname(*t_name);

		if (t_new_home == nil &&
			OXTdispatcher -> loadfile(OXTNameGetString(*t_name), t_new_home) != IO_NORMAL)
        {
            ctxt . Throw();
            return;
        }

		OXTdispatcher -> changehome(t_new_home);	

		OXTDefaultStackSetForGood(t_new_home);
		OXTDefaultStackGet() -> setextendedstate(true, ECS_DURING_STARTUP);
		OXTDefaultStackGet() -> getcard() -> message(OXTM_start_up);
		OXTDefaultStackGet() -> setextendedstate(false, ECS_DURING_STARTUP);
		if (!OXTEngineIsQuitting())
            t_new_home -> open();
	}

private:
	OXTExpression *m_stackfile;
};

////////////////////////////////////////////////////////////////////////////////
// MM-2012-09-05: [[ Property Listener ]]

#ifdef FEATURE_PROPERTY_LISTENER

struct OXTObjectListenerTarget
{
	OXTObjectHandle target;
	OXTObjectListenerTarget *next;
};

struct OXTObjectListener
{
	OXTObjectHandle object;
	OXTObjectListenerTarget *targets;
	OXTObjectListener *next;
	double last_update_time;
};

static OXTObjectListener *s_object_listeners = nil;
static bool s_listeners_locked = false;

// MM-2012-11-06: Allow the throttling of the propertyChanged message to be set by the user (minimum number of milliseconds between messages).
static uint32_t s_listener_throttle_time = 250;

uint32_t OXTInternalObjectListenerGetThrottleTime(void)
{
	return s_listener_throttle_time;
}

void OXTInternalObjectListenerSetThrottleTime(uint32_t p_time)
{
	s_listener_throttle_time = p_time;
}

static void prune_object_listeners()
{
    if (s_listeners_locked)
        return;
    
    OXTObjectListener *t_listener;
    t_listener = s_object_listeners;
    
    OXTObjectListener *t_prev_listener;
    t_prev_listener = nil;
    
    OXTObjectListener *t_next_listener;
    t_next_listener = nil;

    while (t_listener != nil)
    {
        t_next_listener = t_listener -> next;
        
        OXTObjectListenerTarget *t_target;
        t_target = t_listener -> targets;
        
        OXTObjectListenerTarget *t_prev_target;
        t_prev_target = nil;
        
        OXTObjectListenerTarget *t_next_target;
        t_next_target = nil;
        
        bool t_listener_exists;
        t_listener_exists = t_listener -> object . IsValid();
        
        // Check all the listener's targets to see if they can be pruned
        while (t_target != nil)
        {
            t_next_target = t_target -> next;
            
            // Prune target from listener target list if listener
            // doesn't exist, or if target doesn't exist, or if target
            // has been set to nil.
            if (!t_listener_exists || !t_target->target.IsValid())
            {
                // Release the target if it hasn't already been released
                t_target->target = nil;
                
                if (t_prev_target != nil)
                    t_prev_target -> next = t_next_target;
                else
                    t_listener -> targets = t_next_target;
                
                OXTMemoryDestroy(t_target);
            }
            else
            {
                t_prev_target = t_target;
            }
            
            t_target = t_next_target;
        }
        
        // If the listening object no longer exists, or the list of
        // listener targets is nil, then prune from listener list.
        if (!t_listener_exists || t_listener -> targets == nil)
        {
            t_listener -> object = nil;
            
            if (t_prev_listener != nil)
                t_prev_listener -> next = t_next_listener;
            else
                s_object_listeners = t_next_listener;
            
            OXTMemoryDestroy(t_listener);
        }
        else
        {
            t_prev_listener = t_listener;
        }
        
        t_listener = t_next_listener;
    }
}

void OXTInternalObjectListenerMessagePendingListeners(void)
{
	if (OXTObject::takeanypropertieschanged())
	{
        // Lock the listener list, so that no items are removed as a result
        // of propertyChenged messages in the IDE. If an object is unlistened
        // to as a result of these messages, Exists() will return false and
        // the object will be skipped, and removed properly later on.
        s_listeners_locked = true;
        
        bool t_changed;
        t_changed = false;
        
		OXTObjectListener *t_listener;
		t_listener = s_object_listeners;
		while(t_listener != nil)
		{
			if (!t_listener -> object.IsValid())
            {
                t_changed = true;
            }
			else
			{
				uint8_t t_properties_changed;
				t_properties_changed = t_listener -> object -> propertieschanged();
				if (t_properties_changed != kOXTPropertyChangedMessageTypeNone)
                {
                    OXTExecContext ctxt(nil, nil, nil);
					OXTAutoStringRef t_string;
					t_listener -> object -> getstringprop(ctxt, 0, P_LONG_ID, False, &t_string);
					OXTObjectListenerTarget *t_target;
					t_target = nil;
					
					double t_new_time;
					t_new_time = OXTS_time();
					if (t_listener -> last_update_time + s_listener_throttle_time / 1000.0 < t_new_time)
					{
						t_listener -> last_update_time = t_new_time;
						t_target = t_listener->targets;
                        
						while (t_target != nil)
						{
                            OXTObjectHandle t_obj = t_target -> target;
                            
                            bool t_target_exists;
                            t_target_exists = t_obj.IsValid();
                            
                            // Make sure the target object still exists and is still
                            // being listened to before sending any messages.
                            if (t_target_exists
                                && t_properties_changed & kOXTPropertyChangedMessageTypePropertyChanged)
                            {
                                t_obj -> message_with_valueref_args(OXTM_property_changed, *t_string);
                                t_obj = t_target -> target;
                                t_target_exists = t_obj.IsValid();
                            }
                            
                            if (t_target_exists
                                && t_properties_changed & kOXTPropertyChangedMessageTypeResizeControlStarted)
                            {
                                t_obj -> message_with_valueref_args(OXTM_resize_control_started, *t_string);
                                t_obj = t_target -> target;
                                t_target_exists = t_obj.IsValid();
                            }
                                
                            if (t_target_exists
                                && t_properties_changed & kOXTPropertyChangedMessageTypeResizeControlEnded)
                            {
                                t_obj -> message_with_valueref_args(OXTM_resize_control_ended, *t_string);
                                t_obj = t_target -> target;
                                t_target_exists = t_obj.IsValid();
                            }
                                
                            if (t_target_exists
                                && t_properties_changed & kOXTPropertyChangedMessageTypeGradientEditStarted)
                            {
                                t_obj -> message_with_valueref_args(OXTM_gradient_edit_started, *t_string);
                                t_obj = t_target -> target;
                                t_target_exists = t_obj.IsValid();
                            }
                                
                            if (t_target_exists
                                && t_properties_changed & kOXTPropertyChangedMessageTypeGradientEditEnded)
                            {
                                t_obj -> message_with_valueref_args(OXTM_gradient_edit_ended, *t_string);
                                t_obj = t_target -> target;
                                t_target_exists = t_obj.IsValid();
                            }
                            
                            if (!t_target_exists)
                            {
                                t_changed = true;
                            }
								
							t_target = t_target -> next;
						}
					}
					else
						t_listener -> object -> signallistenerswithmessage(t_properties_changed);
				}
			}
			
            t_listener = t_listener -> next;
		}
        s_listeners_locked = false;
        
        if (t_changed)
            prune_object_listeners();
	}
}

void OXTInternalObjectListenerGetListeners(OXTExecContext& ctxt, OXTStringRef*& r_listeners, uindex_t& r_count)
{
    prune_object_listeners();
	
    OXTObjectHandle t_current_object;
	t_current_object = ctxt . GetObject() -> GetHandle();
	
	OXTObjectListener *t_listener;
	t_listener = s_object_listeners;
    
    OXTAutoArray<OXTStringRef> t_listeners;
	while(t_listener != nil)
	{
        OXTStringRef t_string;

        OXTObjectListenerTarget *t_target;
        t_target = nil;
        
        if (t_listener -> object . IsValid())
        {
            OXTAutoValueRef t_long_id;
            t_listener -> object -> names(P_LONG_ID, &t_long_id);
        
            for (t_target = t_listener -> targets; t_target != nil; t_target = t_target -> next)
            {
                if (t_target -> target == t_current_object)
                {
                    OXTMust(ctxt . ConvertToString(*t_long_id, t_string));
                    OXTOrTellScript(t_listeners . Push(t_string));
                }
            }
        }
        
        t_listener = t_listener -> next;
	}
    t_listeners . Take(r_listeners, r_count);
}


class OXTInternalObjectListen: public OXTStatement
{
public:
	OXTInternalObjectListen(void)
	{
		m_object = nil;
	}
	
	~OXTInternalObjectListen(void)
	{
		if (m_object != nil)
			delete m_object;
	}
	
	Parse_stat parse(OXTScriptPoint& sp)
	{
		initpoint(sp);
		if (sp . skip_token(SP_FACTOR, TT_TO, PT_TO) != PS_NORMAL)
		{
			sp.adderror(PE_OBJECT_NAME);
			return PS_ERROR;
		}				
		m_object = new (nothrow) OXTChunk(False);
		if (m_object -> parse(sp, False) != PS_NORMAL)
		{
			sp.adderror(PE_OBJECT_NAME);
			return PS_ERROR;
		}
		return PS_NORMAL;		
	}
	
    void exec_ctxt(OXTExecContext &ctxt)
    {
		OXTObject *t_object;
		uint4 parid;
        if (!m_object -> getobj(ctxt, t_object, parid, True))
		{
            ctxt . LegacyThrow(EE_NO_MEMORY);
            return;
		}		
		
		OXTObjectListener *t_listener;
		t_listener = nil;
		
		OXTObjectHandle t_object_handle;
		t_object_handle = t_object -> GetHandle();
		
		for (t_listener = s_object_listeners; t_listener != nil; t_listener = t_listener -> next)
		{
			if (t_listener -> object == t_object_handle)
				break;
		}
			
		if (t_listener == nil)
		{
			if (!OXTMemoryCreate(t_listener))
			{
                ctxt . LegacyThrow(EE_NO_MEMORY);
                return;
			}
			t_object -> listen();
			t_listener -> object = t_object_handle;
			t_listener -> targets = nil;
			t_listener -> next = s_object_listeners;
			t_listener -> last_update_time = 0.0;
			s_object_listeners = t_listener;			
		}
		
		OXTObjectListenerTarget *t_target;
		t_target = nil;
		
		OXTObjectHandle t_target_object;
        t_target_object = ctxt . GetHandleOfCaller();
		
		for (t_target = t_listener -> targets; t_target != nil; t_target = t_target -> next)
		{
			if (t_target -> target == t_target_object)
				break;
		}
		
		if (t_target == nil)
		{
			if (!OXTMemoryCreate(t_target))
			{
                ctxt . LegacyThrow(EE_NO_MEMORY);
                return;
			}
			t_target -> target = t_target_object;
			t_target -> next = t_listener -> targets;
			t_listener -> targets = t_target;						
        }
	}
	
private:
	OXTChunk *m_object;
};

class OXTInternalObjectUnListen: public OXTStatement
{
public:
	OXTInternalObjectUnListen(void)
	{
		m_object = nil;
	}
	
	~OXTInternalObjectUnListen(void)
	{
		if (m_object != nil)
			delete m_object;
	}
	
	Parse_stat parse(OXTScriptPoint& sp)
	{
		initpoint(sp);
		if (sp . skip_token(SP_SUGAR, TT_UNDEFINED, SG_LISTENER) != PS_NORMAL)
		{
			sp.adderror(PE_OBJECT_NAME);
			return PS_ERROR;
		}
		if (sp . skip_token(SP_REPEAT, TT_UNDEFINED, RF_FOR) != PS_NORMAL)
		{
			sp.adderror(PE_OBJECT_NAME);
			return PS_ERROR;
		}
		m_object = new (nothrow) OXTChunk(False);
		if (m_object -> parse(sp, False) != PS_NORMAL)
		{
			sp.adderror(PE_OBJECT_NAME);
			return PS_ERROR;
		}
		return PS_NORMAL;
	}
	
    void exec_ctxt(OXTExecContext &ctxt)
	{
		OXTObject *t_object;
		uint4 parid;
        if (!m_object -> getobj(ctxt, t_object, parid, True))
        {
            // Was formerly returning ES_NORMAL
            ctxt . IgnoreLastError();
            return;
        }
		
		OXTObjectListener *t_listener;
		t_listener = nil;
		
		OXTObjectHandle t_object_handle;
		t_object_handle = t_object -> GetHandle();
		
		for (t_listener = s_object_listeners; t_listener != nil; t_listener = t_listener -> next)
		{
			if (t_listener -> object == t_object_handle)
				break;
		}
		
		if (t_listener != nil)
		{
			OXTObjectListenerTarget *t_target;
			t_target = nil;
			
			OXTObjectHandle t_target_object;
            t_target_object = ctxt . GetHandleOfCaller();
			
            bool t_changed;
            t_changed = false;
			for (t_target = t_listener -> targets; t_target != nil; t_target = t_target -> next)
			{
				if (t_target -> target == t_target_object)
				{
                    t_target -> target = nil;
                    t_changed = true;
                    break;
				}
			}
            
            if (t_changed)
                prune_object_listeners();
        }
	}
	
private:
	OXTChunk *m_object;
};

#endif

////////////////////////////////////////////////////////////////////////////////

#if defined(__EMSCRIPTEN__)
// OXT-Beyond: the web IDE's engine; a web page cannot list the browsers
// installed on the computer, so _internal list browsers answers empty
static bool OXTS_get_browsers(OXTStringRef &r_browsers)
{
	return false;
}
#else
extern bool OXTS_get_browsers(OXTStringRef &r_browsers);
#endif

class OXTInternalListBrowsers: public OXTStatement
{
public:
    Parse_stat parse(OXTScriptPoint& sp)
    {
        return PS_NORMAL;
    }

    void exec_ctxt(OXTExecContext &ctxt)
    {
        OXTAutoStringRef t_browsers;
        if (OXTS_get_browsers(&t_browsers))
            ctxt.SetTheResultToValue(*t_browsers);
        else
            ctxt.SetTheResultToEmpty();
    }
};

////////////////////////////////////////////////////////////////////////////////

template<class T> inline OXTStatement *class_factory(void)
{
	return new T;
}

OXTInternalVerbInfo OXTinternalverbs[] =
{
	{ "break", nil, class_factory<OXTInternalBreak> },
    { "call", nil, class_factory<OXTInternalCall> },
	{ "deploy", nil, class_factory<OXTIdeDeploy> },
	{ "sign", nil, class_factory<OXTIdeSign> },
	{ "diet", nil, class_factory<OXTIdeDiet> },
	{ "extract", nil, class_factory<OXTIdeExtract> },
	{ "script", "flush", class_factory<OXTIdeScriptFlush> },
	{ "script", "colorize", class_factory<OXTIdeScriptColourize> },
	{ "script", "configure", class_factory<OXTIdeScriptConfigure> },
	{ "script", "describe", class_factory<OXTIdeScriptDescribe> },
	{ "script", "replace", class_factory<OXTIdeScriptReplace> },
	{ "script", "strip", class_factory<OXTIdeScriptStrip> },
	{ "script", "tokenize", class_factory<OXTIdeScriptTokenize> },
	{ "script", "classify", class_factory<OXTIdeScriptClassify> },
	{ "bsdiff", nil, class_factory<OXTInternalBsDiff> },
	{ "dmg", "dump", class_factory<OXTIdeDmgDump> },
	{ "dmg", "build", class_factory<OXTIdeDmgBuild> },
	{ "bootstrap", nil, class_factory<OXTInternalBootstrap> },
#ifdef FEATURE_PROPERTY_LISTENER
	{ "listen", nil, class_factory<OXTInternalObjectListen> },
	{ "cancel", nil, class_factory<OXTInternalObjectUnListen> },
#endif
	{ "syntax", "tokenize", class_factory<OXTIdeSyntaxTokenize> },
	{ "syntax", "recognize", class_factory<OXTIdeSyntaxRecognize> },
	{ "filter", "controls", class_factory<OXTIdeFilterControls> },
    { "list", "browsers", class_factory<OXTInternalListBrowsers> },
#ifdef _MACOSX
	{ "build", "MacARM", class_factory<OXTInternalBuildMacARM> },
	{ "dump", "stack", class_factory<OXTInternalDumpStack> },
#endif
	{ "respring", nil, class_factory<OXTInternalRespring> },
	{ nil, nil, nil }
};

