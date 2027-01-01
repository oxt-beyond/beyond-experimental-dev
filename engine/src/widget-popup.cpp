/* Copyright (C) 2015 LiveCode Ltd.
 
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
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"


#include "util.h"
#include "saveprops.h"
#include "oxterror.h"
#include "sellst.h"
#include "stack.h"
#include "card.h"
#include "image.h"
#include "widget.h"
#include "button.h"
#include "param.h"
#include "osspec.h"
#include "cmds.h"
#include "scriptpt.h"
#include "hndlrlst.h"
#include "redraw.h"
#include "font.h"
#include "chunk.h"
#include "graphicscontext.h"
#include "oxtio.h"
#include "system.h"
#include "globals.h"
#include "currentstacks.h"
#include "engine-settings.h"
#include "inputstate.h"
#include "templateobjects.h"
#include "context.h"

#include "widget-ref.h"
#include "widget-events.h"

#include "module-canvas.h"

#include "module-engine.h"

#include "dispatch.h"
#include "graphics_util.h"
#include "nomemory.h"

////////////////////////////////////////////////////////////////////////////////

class OXTWidgetPopup: public OXTStack
{
public:
	OXTWidgetPopup()
	{
		setname_cstring("Popup Widget");
		state |= CS_NO_MESSAGES;
		
		curcard = cards = NULL;
		curcard = cards = OXTTemplatesGetCard()->clone(False, False);
		cards->setparent(this);
		cards->setstate(True, CS_NO_MESSAGES);
		
		parent = nil;
		
		m_font = nil;
		
		m_widget = nil;
		m_result = OXTValueRetain(kOXTNull);
	}
	
	~OXTWidgetPopup(void)
	{
		OXTValueRelease(m_result);
		m_result = nil;
	}
	
	// This will be called when the stack is closed, either directly
	// or indirectly if the popup is cancelled by clicking outside
	// or pressing escape.
	void close(void)
	{
		OXTStack::close();
		OXTdispatcher -> removemenu();
	}
	
	virtual bool isopaque()
	{
		// Allow widget popups to have transparency.
		return false;
	}
	
	// This is called to render the stack.
	void render(OXTContext *dc, const OXTRectangle& dirty)
	{
		// Clear the target rectangle
		OXTGContextRef t_context;
		dc->lockgcontext(t_context);
		
		OXTGContextSetBlendMode(t_context, kOXTGBlendModeClear);
		OXTGContextAddRectangle(t_context, OXTRectangleToOXTGRectangle(dirty));
		OXTGContextFill(t_context);
		
		dc->unlockgcontext(t_context);
		
		// Draw the widget
		if (m_widget != nil)
			m_widget->draw(dc, dirty, true, false);
	}
	
	//////////
	
	Boolean mdown(uint2 which)
	{
		if (OXTU_point_in_rect(m_widget->getrect(), OXTInputGetMouseX(), OXTInputGetMouseY()))
			return OXTStack::mdown(which);
        
		close();
		return True;
	}
	
	//////////
	
	bool openpopup(OXTNameRef p_kind, const OXTPoint &p_at, OXTArrayRef p_properties)
	{
		if (!createwidget(p_kind, p_properties))
			return false;
		
		uint32_t t_width = 0;
		uint32_t t_height = 0;
		getwidgetgeometry(t_width, t_height);
		
		if (OXTErrorIsPending())
			return false;
		
		OXTdispatcher -> addmenu(this);
		m_widget->setrect(OXTRectangleMake(0, 0, t_width, t_height));
		
		return ES_NORMAL == openrect(OXTRectangleMake(p_at.x, p_at.y, t_width, t_height), WM_POPUP, NULL, WP_ASRECT, OP_NONE);
	}
	
	const OXTWidget *getpopupwidget() const
	{
		return m_widget;
	}
	
	void setpopupresult(OXTValueRef p_result)
	{
		OXTValueAssign(m_result, p_result);
	}
	
	OXTValueRef getpopupresult() const
	{
		return m_result;
	}
	
private:
	bool createwidget(OXTNameRef p_kind, OXTArrayRef p_properties)
	{
		if (m_widget != nil)
			return true;
		
		m_widget = new (nothrow) OXTWidget();
		if (m_widget == nil)
			return OXTErrorThrowOutOfMemory();
		
        m_widget->setparent(this);
		m_widget->bind(p_kind, nil);
		m_widget->attach(OP_NONE, false);
        
		OXTExecContext ctxt(OXTDefaultStackGet(), nil, nil);
		uintptr_t t_iter;
		t_iter = 0;
		
		OXTNameRef t_key;
		OXTValueRef t_value;
		
		while (OXTArrayIterate(p_properties, t_iter, t_key, t_value))
		{
			OXTEngineSetPropertyOfObject(ctxt, OXTNameGetString(t_key), m_widget, 0, t_value);
			if (OXTErrorIsPending())
				return false;
		}
		
		return true;
	}
	
	static bool WidgetGeometryFromLCBList(OXTValueRef p_list, uint32_t &r_width, uint32_t &r_height)
	{
		// OXTProperList gets converted to a sequence array
		if (!OXTValueIsArray(p_list))
			return false;
		
		OXTArrayRef t_array;
		t_array = (OXTArrayRef)p_list;
		
		if (!OXTArrayIsSequence(t_array) || OXTArrayGetCount(t_array) != 2)
			return false;
		
		uint32_t t_width, t_height;
		OXTValueRef t_value;
		if (!OXTArrayFetchValueAtIndex(t_array, 1, t_value) || OXTValueGetTypeCode(t_value) != kOXTValueTypeCodeNumber)
			return false;
		
		t_width = OXTNumberFetchAsUnsignedInteger((OXTNumberRef)t_value);
		
		if (!OXTArrayFetchValueAtIndex(t_array, 2, t_value) || OXTValueGetTypeCode(t_value) != kOXTValueTypeCodeNumber)
			return false;
		
		t_height = OXTNumberFetchAsUnsignedInteger((OXTNumberRef)t_value);
		
		r_width = t_width;
		r_height = t_height;
		
		return true;
	}
	
	bool getwidgetpreferredsize(uint32_t &r_width, uint32_t &r_height)
	{
		OXTExecContext ctxt(OXTDefaultStackGet(), nil, nil);
		OXTAutoValueRef t_value;
		t_value = OXTEngineGetPropertyOfObject(ctxt, OXTSTR("preferredSize"), m_widget, 0);
		if (OXTErrorIsPending())
			return false;
		
		if (OXTValueIsEmpty(*t_value))
			return false;
		
		if (!WidgetGeometryFromLCBList(*t_value, r_width, r_height))
			return OXTErrorCreateAndThrow(kOXTWidgetSizeFormatErrorTypeInfo, nil);
		
		return true;
	}
	
	void getwidgetgeometry(uint32_t &r_width, uint32_t &r_height)
	{
		if (!getwidgetpreferredsize(r_width, r_height))
		{
			OXTRectangle t_rect;
			t_rect = m_widget->getrect();
			
			r_width = t_rect.width;
			r_height = t_rect.height;
		}
	}
	
	OXTWidget *m_widget;
	OXTValueRef m_result;
};

////////////////////////////////////////////////////////////////////////////////

class OXTPopupMenuHandler : public OXTButtonMenuHandler
{
public:
	OXTPopupMenuHandler()
	{
		m_pick = nil;
	}
	
	~OXTPopupMenuHandler()
	{
		OXTValueRelease(m_pick);
	}
	
	virtual bool OnMenuPick(OXTButton *p_button, OXTValueRef p_pick, OXTValueRef p_old_pick)
	{
		OXTValueAssign(m_pick, p_pick);
		return true;
	}
	
	OXTValueRef GetPick()
	{
		return m_pick;
	}
	
private:
	OXTValueRef m_pick;
};

extern "C" OXT_DLLEXPORT_DEF OXTStringRef OXTWidgetExecPopupMenuAtLocation(OXTStringRef p_menu, OXTCanvasPointRef p_at)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return nil;
	
	OXTButton *t_button;
	t_button = nil;
	
	t_button = (OXTButton*)OXTTemplatesGetButton()->clone(True, OP_NONE, true);
	if (t_button == nil)
	{
		OXTErrorThrowOutOfMemory();
		return nil;
	}
	
	OXTPopupMenuHandler t_handler;
	
	OXTExecContext ctxt;
	
	t_button->setmenuhandler(&t_handler);
	
	t_button->SetStyle(ctxt, F_MENU);
	t_button->SetMenuMode(ctxt, WM_POPUP);
	t_button->SetText(ctxt, p_menu);
	
	OXTPoint t_at;
	OXTPoint *t_at_ptr;
	t_at_ptr = nil;
	
	if (p_at != nil)
	{
		OXTGPoint t_point;
		OXTCanvasPointGetOXTGPoint(p_at, t_point);
		
		t_at = OXTGPointToOXTPoint(OXTWidgetMapPointToGlobal(OXTWidgetGetCurrent(), t_point));
		t_at_ptr = &t_at;
	}
	
	OXTInterfaceExecPopupButton(ctxt, t_button, t_at_ptr);
    
	while (t_button->menuisopen() && !OXTEngineIsQuitting())
	{
		OXTU_resetprops(True);
		// MW-2011-09-08: [[ Redraw ]] Make sure we flush any updates.
		OXTRedrawUpdateScreen();
		OXTscreen->siguser();
		OXTscreen->wait(REFRESH_INTERVAL, True, True);
	}
	
	t_button->SetVisible(ctxt, 0, false);
	{
		OXTErrorsLocked t_locked;
		if (t_button->del(false))
			t_button->scheduledelete();
	}
    
	OXTAutoStringRef t_string;
	
	if (t_handler.GetPick() != nil)
		OXTOrTellIfNoMemory(ctxt.ConvertToString(t_handler.GetPick(), &t_string));
	
	return t_string.Take();
}

////////////////////////////////////////////////////////////////////////////////

static OXTWidgetPopup *s_widget_popup = nil;

bool OXTWidgetPopupAtLocationWithProperties(OXTNameRef p_kind, const OXTPoint &p_at, OXTArrayRef p_properties, OXTValueRef &r_result)
{
	OXTWidgetPopup *t_popup;
	t_popup = nil;
	
	t_popup = new (nothrow) OXTWidgetPopup();
	if (t_popup == nil)
	{
		// TODO - throw memory error
		return false;
	}
	
	OXTWidgetPopup *t_old_popup;
	t_old_popup = s_widget_popup;
	s_widget_popup = t_popup;

    t_popup -> setparent(OXTdispatcher);
	OXTdispatcher -> add_transient_stack(t_popup);
	
	if (!t_popup->openpopup(p_kind, p_at, p_properties))
	{
		t_popup->close();
		delete t_popup;
		s_widget_popup = t_old_popup;
		return false;
	}
	
	while (t_popup->getopened() && !OXTEngineIsQuitting())
	{
		OXTU_resetprops(True);
		// MW-2011-09-08: [[ Redraw ]] Make sure we flush any updates.
		OXTRedrawUpdateScreen();
		OXTscreen->siguser();
		OXTscreen->wait(REFRESH_INTERVAL, True, True);
	}
	
	OXTValueRef t_result;
	t_result = OXTValueRetain(t_popup->getpopupresult());
	
	{
		OXTErrorsLocked t_locked;
		if (t_popup->del(false))
			t_popup->scheduledelete();
	}
    
	s_widget_popup = t_old_popup;
	
	r_result = t_result;
	
	return true;
}

extern "C" OXT_DLLEXPORT_DEF OXTValueRef OXTWidgetExecPopupAtLocationWithProperties(OXTStringRef p_kind, OXTCanvasPointRef p_at, OXTArrayRef p_properties)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return nil;
	
	OXTGPoint t_point;
	OXTCanvasPointGetOXTGPoint(p_at, t_point);
	
    OXTWidget *t_host;
    t_host = OXTWidgetGetHost(OXTWidgetGetCurrent());
    
    if (!t_host->getstack()->getopened() || !t_host->getstack()->isvisible())
    {
        return nil;
    }
    
    OXTPoint t_at;
	t_at = t_host->getstack()->stacktogloballoc(OXTGPointToOXTPoint(OXTWidgetMapPointToGlobal(OXTWidgetGetCurrent(), t_point)));
    
	OXTNewAutoNameRef t_kind;
	if (!OXTNameCreate(p_kind, &t_kind))
		return nil;
	
	OXTValueRef t_result;
	if (OXTWidgetPopupAtLocationWithProperties(*t_kind, t_at, p_properties, t_result))
		return t_result;
	else
		return nil;
}

extern "C" OXT_DLLEXPORT_DEF OXTValueRef OXTWidgetExecPopupAtLocation(OXTStringRef p_kind, OXTCanvasPointRef p_at)
{
	return OXTWidgetExecPopupAtLocationWithProperties(p_kind, p_at, kOXTEmptyArray);
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetEvalIsPopup(bool &r_popup)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return;
	
	r_popup = s_widget_popup != nil && OXTWidgetGetHost(OXTWidgetGetCurrent()) == s_widget_popup->getpopupwidget();
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetExecClosePopupWithResult(OXTValueRef p_result)
{
    if (!OXTWidgetEnsureCurrentWidget())
        return;
	
	bool t_is_popup = false;
	OXTWidgetEvalIsPopup(t_is_popup);
	
	if (!t_is_popup)
	{
		// TODO - throw error
		return;
	}
	
	s_widget_popup->setpopupresult(p_result);
	s_widget_popup->close();
}

extern "C" OXT_DLLEXPORT_DEF void OXTWidgetExecClosePopup()
{
	OXTWidgetExecClosePopupWithResult(kOXTNull);
}

////////////////////////////////////////////////////////////////////////////////

bool com_livecode_widget_InitializePopups(void)
{
    return true;
}

void com_livecode_widget_FinalizePopups(void)
{
    
}

////////////////////////////////////////////////////////////////////////////////
