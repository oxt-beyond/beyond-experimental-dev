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
   Seth Morrow (2026), Brian Milby (2026) and Stam Kapetanakis (2026); its
   Git history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "util.h"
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
#include "exec-extension.h"
#include "redraw.h"
#include "font.h"
#include "chunk.h"
#include "graphicscontext.h"
#include "oxtio.h"
#include "system.h"
#include "uncaughterror.h"
#include "globals.h"
#include "context.h"
#include "undolst.h"

#include "widget-ref.h"
#include "widget-events.h"

#include "module-canvas.h"

#include "module-engine.h"

#include "dragdrop.h"
#include "graphics_util.h"

#include "native-layer.h"


////////////////////////////////////////////////////////////////////////////////

void OXTCanvasPush(OXTGContextRef gcontext, uintptr_t& r_cookie);
void OXTCanvasPop(uintptr_t p_cookie);

////////////////////////////////////////////////////////////////////////////////

OXTWidget::OXTWidget(void)
{
    m_kind = nil;
    m_rep = nil;
    m_widget = nil;
}

OXTWidget::OXTWidget(const OXTWidget& p_other) :
  OXTControl(p_other)
{
    m_kind = nil;
    m_rep = nil;
    m_widget = nil;
}

OXTWidget::~OXTWidget(void)
{
    OXTValueRelease(m_widget);
    OXTValueRelease(m_kind);
    OXTValueRelease(m_rep);
}

void OXTWidget::bind(OXTNameRef p_kind, OXTValueRef p_rep)
{
    bool t_success;
    t_success = true;
    
    // Make sure we set the widget barrier callbacks - this should be done in
    // module init for 'extension' when we have such a mechanism.
    OXTScriptSetWidgetBarrierCallbacks(OXTWidgetEnter, OXTWidgetLeave);
    
    // Create a new root widget.
    if (t_success)
        t_success = OXTWidgetCreateRoot(this, p_kind, m_widget);
    
    // Load in a previously saved rep (if any)
    if (t_success && p_rep != nil)
        t_success = OXTWidgetOnLoad(m_widget, p_rep);
    
    // Make sure it is in sync with the current state of this object.
    if (t_success && opened != 0)
        OXTWidgetGetEventManager() -> event_open(this);
    
    // We always record the kind.
    m_kind = OXTValueRetain(p_kind);
    
    // If we failed then store the rep and destroy the imp.
    if (!t_success)
    {
        // Make sure we swallow the error so that it doesn't affect
        // future execution.
        OXTAutoErrorRef t_error;
        OXTErrorCatch(&t_error);
        
        OXTValueRelease(m_widget);
        m_widget = nil;
        
        if (p_rep != nil)
            m_rep = OXTValueRetain(p_rep);
	}
}

Chunk_term OXTWidget::gettype(void) const
{
	return CT_WIDGET;
}

const char *OXTWidget::gettypestring(void)
{
	return OXTwidgetstring;
}

bool OXTWidget::visit_self(OXTObjectVisitor* p_visitor)
{
    return p_visitor -> OnWidget(this);
}

void OXTWidget::kfocus(void)
{
	OXTControl::kfocus();
	if (getstate(CS_KFOCUSED))
        if (m_widget != nil)
            OXTWidgetGetEventManager()->event_kfocus(this);
}

void OXTWidget::kunfocus(void)
{
	if (getstate(CS_KFOCUSED))
        if (m_widget != nil)
            OXTWidgetGetEventManager()->event_kunfocus(this);
	OXTControl::kunfocus();
}

Boolean OXTWidget::kdown(OXTStringRef p_key_string, KeySym p_key)
{
    // Only send the key down event to the widget if in browse mode
    if (m_widget != nil && getstack() -> gettool(this) == T_BROWSE)
        if (OXTWidgetGetEventManager()->event_kdown(this, p_key_string, p_key))
            return True;

	return OXTControl::kdown(p_key_string, p_key);
}

Boolean OXTWidget::kup(OXTStringRef p_key_string, KeySym p_key)
{
    // Only send the key up event to the widget if in browse mode
    if (m_widget != nil && getstack() -> gettool(this) == T_BROWSE)
        if (OXTWidgetGetEventManager()->event_kup(this, p_key_string, p_key))
            return True;
    
    return OXTControl::kup(p_key_string, p_key);
}

Boolean OXTWidget::mdown(uint2 p_which)
{
	if (state & CS_MENU_ATTACHED)
		return OXTObject::mdown(p_which);

	switch(getstack() -> gettool(this))
	{
	case T_BROWSE:
        if (m_widget != nil)
            OXTWidgetGetEventManager()->event_mdown(this, p_which);
		break;

	case T_POINTER:
		if (getstate(CS_MFOCUSED))
			return False;
		setstate(True, CS_MFOCUSED);
		if (p_which == Button1)
			start(True);
        else
            message_with_args(OXTM_mouse_down, p_which);
		break;

	default:
        message_with_args(OXTM_mouse_down, p_which);
		break;	
	}

	return True;
}

Boolean OXTWidget::mup(uint2 p_which, bool p_release)
{
    if (state & CS_MENU_ATTACHED)
		return OXTObject::mup(p_which, p_release);
	
	switch(getstack() -> gettool(this))
	{
	case T_BROWSE:
        if (m_widget != nil)
            OXTWidgetGetEventManager()->event_mup(this, p_which, p_release);
		break;

	case T_POINTER:
		if (!getstate(CS_MFOCUSED))
			return False;
		setstate(False, CS_MFOCUSED);
		if (p_which == Button1)
			end(true, p_release);
		break;
			
	default:
		break;	

	}

	return True;
}

Boolean OXTWidget::mfocus(int2 p_x, int2 p_y)
{
	if (!(getflag(F_VISIBLE) || showinvisible()) ||
		(getflag(F_DISABLED) && (getstack() -> gettool(this) == T_BROWSE)))
		return False;
	
	if (getstack() -> gettool(this) != T_BROWSE ||
        OXTDragDropIsTarget())
		return OXTControl::mfocus(p_x, p_y);
	
	// Update the mouse loc.
	mx = p_x;
	my = p_y;
    
    if (m_widget != nil)
        return OXTWidgetGetEventManager()->event_mfocus(this, p_x, p_y);
    
    return False;
}

void OXTWidget::munfocus(void)
{
	if (getstack() -> gettool(this) != T_BROWSE ||
        OXTDragDropIsTarget())
	{
		OXTControl::munfocus();
		return;
	}
	
    if (m_widget != nil)
        OXTWidgetGetEventManager()->event_munfocus(this);
}

void OXTWidget::mdrag(void)
{
	OXTControl::mdrag();
}

Boolean OXTWidget::doubledown(uint2 p_which)
{
    if (m_widget != nil)
        return OXTWidgetGetEventManager()->event_doubledown(this, p_which);
    return False;
}

Boolean OXTWidget::doubleup(uint2 p_which)
{
    if (m_widget != nil)
        return OXTWidgetGetEventManager()->event_doubleup(this, p_which);
    return False;
}

OXTObject* OXTWidget::hittest(int32_t x, int32_t y)
{
    if (!(flags & F_VISIBLE || showinvisible()) ||
        (flags & F_DISABLED && getstack()->gettool(this) == T_BROWSE))
        return nil;
    
    if (m_widget != nil)
        return OXTWidgetGetEventManager()->event_hittest(this, x, y);
    return nil;
}

void OXTWidget::timer(OXTNameRef p_message, OXTParameter *p_parameters)
{
    if (p_message == OXTM_internal)
    {
        if (m_widget != nil)
            OXTWidgetGetEventManager()->event_timer(this, p_message, p_parameters);
    }
    else
    {
        OXTControl::timer(p_message, p_parameters);
    }
}

void OXTWidget::recompute(void)
{
    if (m_widget != nil)
        OXTWidgetGetEventManager()->event_recompute(this);
}

void OXTWidget::toolchanged(Tool p_new_tool)
{
	OXTControl::toolchanged(p_new_tool);

	if (m_widget != nil)
		OXTWidgetGetEventManager() -> event_toolchanged(this, p_new_tool);
}

void OXTWidget::layerchanged()
{
	OXTControl::layerchanged();

	if (m_widget != nil)
		OXTWidgetGetEventManager() -> event_layerchanged(this);
}

void OXTWidget::visibilitychanged(bool p_visible)
{
	OXTControl::visibilitychanged(p_visible);
	
	if (m_widget != nil)
		OXTWidgetGetEventManager() -> event_visibilitychanged(this, p_visible);
}

void OXTWidget::geometrychanged(const OXTRectangle &p_rect)
{
	OXTControl::geometrychanged(p_rect);

	if (m_widget != nil)
		OXTWidgetGetEventManager() -> event_setrect(this, p_rect);
}

Boolean OXTWidget::del(bool p_check_flag)
{
    // OXTControl::del will check deletable
    if (!OXTControl::del(p_check_flag))
        return False;

    // Make sure we release the widget ref here. Otherwise its
    // module cannot be released until the pending object pools
    // are drained.
    if (m_widget != nil)
    {
        OXTValueRelease(m_widget);
        m_widget = nil;
    }
    
    return True;
}

void OXTWidget::undo(Ustruct *us)
{
    OXTControl::undo(us);

    if (us->type == UT_REPLACE)
    {
        OXTAutoValueRef t_rep;
        t_rep.Give(m_rep);
        m_rep = nullptr;
        
        OXTNewAutoNameRef t_kind;
        t_kind.Give(m_kind);
        m_kind = nullptr;
        
        bind(*t_kind, *t_rep);
    }
}

Boolean OXTWidget::delforundo(bool p_check_flag)
{
    OXTAutoValueRef t_rep;
    // Make the widget generate a rep.
    if (m_rep == nullptr)
    {
        if (m_widget != nullptr)
        {
            OXTWidgetOnSave(m_widget, &t_rep);
        }
        
        if (!t_rep.IsSet())
        {
            t_rep = kOXTNull;
        }
    }
    
    if (!del(p_check_flag))
    {
        return false;
    }
    
    if (t_rep.IsSet())
    {
        m_rep = t_rep.Take();
    }
    return true;
}

void OXTWidget::OnOpen()
{
	if (m_widget != nil)
		OXTWidgetGetEventManager() -> event_open(this);
	
	OXTControl::OnOpen();
}

void OXTWidget::OnClose()
{
	OXTControl::OnClose();
	
	if (m_widget != nil)
		OXTWidgetGetEventManager() -> event_close(this);
}

Exec_stat OXTWidget::handle(Handler_type p_type, OXTNameRef p_method, OXTParameter *p_parameters, OXTObject *p_passing_object)
{
	return OXTControl::handle(p_type, p_method, p_parameters, p_passing_object);
}

OXTControl *OXTWidget::clone(Boolean p_attach, Object_pos p_position, bool invisible)
{
	OXTWidget *t_new_widget;
	t_new_widget = new (nothrow) OXTWidget(*this);
    
    OXTAutoValueRef t_rep;
    // AL-2015-09-08: [[ Bug 15897 ]] Ensure m_widget is not nil before fetching save state
    if (m_widget != nil)
        OXTWidgetOnSave(m_widget, &t_rep);
    if (*t_rep == nil)
        t_rep = kOXTNull;
    
    t_new_widget -> bind(m_kind, *t_rep);

	// OXT-Beyond: it has its kind and its state when its message comes, as one that is
	// created has. (A handler of newWidget that asked for any of it crashed)
	if (p_attach)
		t_new_widget -> attach(p_position, invisible);
    
	return t_new_widget;
}

void OXTWidget::draw(OXTDC *dc, const OXTRectangle& p_dirty, bool p_isolated, bool p_sprite)
{
	OXTRectangle dirty;
	dirty = p_dirty;
	
	if (!p_isolated)
	{
		if (!p_sprite)
		{
			dc -> setopacity(blendlevel * 255 / 100);
			dc -> setfunction(ink);
		}
		
		if (m_bitmap_effects == nil)
			dc -> begin(true);
		else
		{
			if (!dc -> begin_with_effects(m_bitmap_effects, OXTU_reduce_rect(rect, -gettransient())))
				return;
			dirty = dc -> getclip();
		}
	}

    if (m_widget != nil)
    {
        if (dc -> gettype() != CONTEXT_TYPE_PRINTER)
        {
            OXTGContextRef t_gcontext;
            t_gcontext = ((OXTGraphicsContext *)dc) -> getgcontextref();
            OXTWidgetGetEventManager()->event_paint(this, t_gcontext);
        }
        else
        {
            bool t_success;
            t_success = true;
            
            // Create a raster to draw into.
            OXTGRaster t_raster;
            t_raster . format = kOXTGRasterFormat_ARGB;
            t_raster . width = dirty . width;
            t_raster . height = dirty . height;
            t_raster . stride = t_raster . width * sizeof(uint32_t);
            if (t_success)
                t_success = OXTMemoryAllocate(t_raster . height * t_raster . stride, t_raster . pixels);
            
            OXTGContextRef t_gcontext;
            t_gcontext = nil;
            if (t_success)
            {
                memset(t_raster . pixels, 0, t_raster . height * t_raster . stride);
                t_success = OXTGContextCreateWithRaster(t_raster, t_gcontext);
            }
            
            OXTGImageRef t_image;
            t_image = nil;
            if (t_success)
            {
                OXTGContextTranslateCTM(t_gcontext, -dirty . x, -dirty . y);
                
                OXTGContextSave(t_gcontext);
                OXTWidgetGetEventManager()->event_paint(this, t_gcontext);
                OXTGContextRestore(t_gcontext);
                
                t_success = OXTGImageCreateWithRasterAndRelease(t_raster, t_image);
                if (t_success)
                    t_raster . pixels = NULL;
            }
            
            if (t_success)
            {
                OXTImageDescriptor t_descriptor;
                memset(static_cast<void *>(&t_descriptor), 0, sizeof(OXTImageDescriptor));
                t_descriptor . image = t_image;
                t_descriptor . x_scale = t_descriptor . y_scale = 1.0;
                dc -> drawimage(t_descriptor, 0, 0, dirty . width, dirty . height, dirty . x, dirty . y);
            }
            
            OXTGContextRelease(t_gcontext);
            OXTGImageRelease(t_image);
            OXTMemoryDeallocate(t_raster . pixels);
        }
    }
    else
	{
        setforeground(dc, DI_BACK, False);
        dc->setbackground(OXTscreen->getwhite());
        dc->setfillstyle(FillOpaqueStippled, nil, 0, 0);
        dc->fillrect(dirty);
        dc->setbackground(OXTscreen->zero_pixel);
        dc->setfillstyle(FillSolid, nil, 0, 0);
    }
    
	if (!p_isolated)
	{
		dc -> end();
	}
}

Boolean OXTWidget::maskrect(const OXTRectangle& p_rect)
{
	if (!(getflag(F_VISIBLE) || showinvisible()))
		return False;

	OXTRectangle drect = OXTU_intersect_rect(p_rect, rect);

	return drect.width != 0 && drect.height != 0;
}

OXTWidgetRef OXTWidget::getwidget(void) const
{
    return m_widget;
}

void OXTWidget::SendError(void)
{
    OXTExecContext ctxt(this, nil, nil);
    OXTExtensionCatchError(ctxt);
    OXTUncaughtErrorLeaves(this);
    senderror();
}

void OXTWidget::CatchError(OXTExecContext& ctxt)
{
    OXTExtensionCatchError(ctxt);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTWidget::isInRunMode()
{
    Tool t_tool = getstack() -> gettool(this);
    return t_tool == T_BROWSE || t_tool == T_HELP;
}

////////////////////////////////////////////////////////////////////////////////

void OXTWidget::SetFocused(bool p_setting)
{
    if (p_setting)
        focused = this;
    else if (focused.IsBoundTo(this))
        focused = nullptr;
}

////////////////////////////////////////////////////////////////////////////////
