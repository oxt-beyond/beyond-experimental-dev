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
   Seth Morrow (2026) and Emily-Elizabeth Howard (2026); its Git history and
   CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"
#include "sysdefs.h"

#include "globals.h"
#include "messagepath.h"
#include "scriptresult.h"
#include "scriptcontexts.h"
#include "currentstacks.h"
#include "lockmessages.h"
#include "inputstate.h"
#include "menustate.h"
#include "attachedmenu.h"
#include "toolstate.h"
#include "templateobjects.h"
#include "cursors.h"
#include "engine-settings.h"
#include "interface-settings.h"
#include "field.h"
#include "stack.h"
#include "stack-window.h"
#include "card.h"
#include "button.h"
#include "util.h"
#include "dispatch.h"
#include "stacklst.h"
#include "image.h"
#include "sellst.h"
#include "chunk.h"
#include "date.h"

#include "exec.h"

#include "eps.h"
#include "graphic.h"
#include "group.h"
#include "scrolbar.h"
#include "player.h"
#include "aclip.h"
#include "vclip.h"
#include "widget.h"
#include "osspec.h"
#include "variable.h"

#include "debug.h"
#include "card.h"
#include "cardlst.h"

#include "undolst.h"

#include "redraw.h"
#include "scrollmessages.h"
#include "controldrag.h"
#include "visual.h"

#include "scriptpt.h"
#include "iquantization.h"
#include "stacksecurity.h"

#ifdef _MOBILE
#include "mbldc.h"
#endif

#include "exec-interface.h"
#include "graphics_util.h"
#include "oxterror.h"
#include "nomemory.h"

#include <vector>

////////////////////////////////////////////////////////////////////////////////

static OXTExecEnumTypeElementInfo _kOXTInterfaceWindowPositionElementInfo[] =
{
	{ "", WP_DEFAULT, false },
	{ "right", WP_PARENTRIGHT, false },
	{ "left", WP_PARENTLEFT, false },
	{ "top", WP_PARENTTOP, false },
	{ "bottom", WP_PARENTBOTTOM, false },
};

static OXTExecEnumTypeInfo _kOXTInterfaceWindowPositionTypeInfo =
{
	"Interface.WindowPosition",
	sizeof(_kOXTInterfaceWindowPositionElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTInterfaceWindowPositionElementInfo
};

//////////

static OXTExecEnumTypeElementInfo _kOXTInterfaceWindowAlignmentElementInfo[] =
{
	{ "center", OP_CENTER, false },
	{ "right", OP_RIGHT, false },
	{ "left", OP_LEFT, false },
	{ "top", OP_TOP, false },
	{ "bottom", OP_BOTTOM, false },
};

static OXTExecEnumTypeInfo _kOXTInterfaceWindowAlignmentTypeInfo =
{
	"Interface.WindowAlignment",
	sizeof(_kOXTInterfaceWindowAlignmentElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTInterfaceWindowAlignmentElementInfo
};

//////////

void OXTInterfaceImagePaletteSettingsFree(OXTExecContext& ctxt, OXTInterfaceImagePaletteSettings& p_settings)
{
	if (p_settings . type == kOXTImagePaletteTypeCustom)
		OXTMemoryDeleteArray(p_settings . custom . colors);
}

static OXTExecCustomTypeInfo _kOXTInterfaceImagePaletteSettingsTypeInfo =
{
	"Interface.ImagePaletteSettings",
	sizeof(OXTInterfaceImagePaletteSettings),
	(void *)nil,
	(void *)nil,
	(void *)OXTInterfaceImagePaletteSettingsFree
};

//////////

OXTExecEnumTypeInfo *kOXTInterfaceWindowPositionTypeInfo = &_kOXTInterfaceWindowPositionTypeInfo;
OXTExecEnumTypeInfo *kOXTInterfaceWindowAlignmentTypeInfo = &_kOXTInterfaceWindowAlignmentTypeInfo;
OXTExecCustomTypeInfo *kOXTInterfaceImagePaletteSettingsTypeInfo = &_kOXTInterfaceImagePaletteSettingsTypeInfo;
//////////

bool OXTInterfaceTryToResolveObject(OXTExecContext& ctxt, OXTStringRef long_id, OXTObjectPtr& r_object)
{
	bool t_found;
	t_found = false;
	
	OXTChunk *tchunk = new (nothrow) OXTChunk(False);
	OXTScriptPoint sp(long_id);
	{
		OXTErrorsLocked t_locked;
		if (tchunk->parse(sp, False) == PS_NORMAL)
		{
			if (tchunk->getobj(ctxt, r_object, True))
				t_found = true;
		}
	}
	delete tchunk;

	return t_found;
}

//////////

void OXTInterfaceMakeCustomImagePaletteSettings(OXTExecContext& ctxt, OXTColor *colors, uindex_t color_count, OXTInterfaceImagePaletteSettings& r_settings)
{
	if (color_count == 0)
	{
		ctxt . LegacyThrow(EE_EXPORT_BADPALETTE);
		return;
	}

	// (The settings have the colors from now on, and free them)
	r_settings . custom . count = color_count;
	r_settings . custom . colors = colors;
	r_settings . type = kOXTImagePaletteTypeCustom;
}

void OXTInterfaceMakeOptimalImagePaletteSettings(OXTExecContext& ctxt, integer_t *count, OXTInterfaceImagePaletteSettings& r_settings)
{
	if (count != nil)
	{
		if (*count < 1 || *count > 256)
		{
			ctxt . LegacyThrow(EE_EXPORT_BADPALETTESIZE);
			return;
		}
		r_settings . optimal . palette_size = *count;
	}
	else
		r_settings . optimal . palette_size = 256;	

	r_settings . type = kOXTImagePaletteTypeOptimal;
}

void OXTInterfaceMakeWebSafeImagePaletteSettings(OXTExecContext& ctxt, OXTInterfaceImagePaletteSettings& r_settings)
{
	r_settings . type = kOXTImagePaletteTypeEmpty;
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceEvalScreenColors(OXTExecContext& ctxt, real64_t& r_colors)
{
    r_colors = pow(2.0, OXTscreen->getdepth());
}

void OXTInterfaceEvalScreenDepth(OXTExecContext& ctxt, integer_t& r_depth)
{
    r_depth = OXTscreen->getdepth();
}

void OXTInterfaceEvalScreenName(OXTExecContext& ctxt, OXTNameRef& r_name)
{
	r_name = OXTValueRetain(OXTscreen->getdisplayname());
}

void OXTInterfaceEvalScreenRect(OXTExecContext& ctxt, bool p_working, bool p_plural, bool p_effective, OXTStringRef& r_string)
{
	if (p_plural)
	{
		OXTInterfaceGetScreenRects(ctxt, p_working, p_effective, r_string);
		return;
	}
	else
	{
		OXTRectangle t_rect;
		OXTInterfaceGetScreenRect(ctxt, p_working, p_effective, t_rect);
		if (OXTStringFormat(r_string, "%d,%d,%d,%d", t_rect.x, t_rect.y,
			t_rect.x + t_rect.width, t_rect.y + t_rect.height))
			return;
	}

	ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceEvalScreenLoc(OXTExecContext& ctxt, OXTStringRef& r_string)
{
    // (Without windows there is no screen, and it is 0,0)
    OXTRectangle t_viewport = OXTscreen->getdisplays() . get_main() . viewport;
    integer_t x, y;
    x = t_viewport.x + (t_viewport.width >> 1);
    y = t_viewport.y + (t_viewport.height >> 1);
    
    if (OXTStringFormat(r_string, "%d,%d", x, y))
        return;
    
    ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceEvalClickH(OXTExecContext& ctxt, integer_t& r_value)
{
	r_value = OXTInputGetClickX();
}

void OXTInterfaceEvalClickV(OXTExecContext& ctxt, integer_t& r_value)
{
	r_value = OXTInputGetClickY();
}

void OXTInterfaceEvalClickLoc(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	if (OXTStringFormat(r_string, "%d,%d", OXTInputGetClickX(), OXTInputGetClickY()))
		return;
	ctxt . Throw();
}

//////////

void OXTInterfaceEvalClickChar(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTField *t_field = OXTField::getclicked();
	if (t_field == nil)
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return;
	}

	if (t_field -> locchar(True, r_string))
		return;

	ctxt . Throw();
}

void OXTInterfaceEvalClickText(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTField *t_field = OXTField::getclicked();
	if (t_field == nil)
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return;
	}

	if (t_field -> loctext(True, r_string))
		return;

	ctxt . Throw();
}

//////////

void OXTInterfaceEvalClickCharChunk(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTField *t_field = OXTField::getclicked();
	if (t_field == nil)
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return;
	}

	if (t_field -> loccharchunk(True, r_string))
		return;

	ctxt . Throw();
}

void OXTInterfaceEvalClickChunk(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTField *t_field = OXTField::getclicked();
	if (t_field == nil)
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return;
	}

	if (t_field -> locchunk(True, r_string))
		return;

	ctxt . Throw();
}

void OXTInterfaceEvalClickLine(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTField *t_field = OXTField::getclicked();
	if (t_field == nil)
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return;
	}

	if (t_field -> locline(True, r_string))
		return;

	ctxt . Throw();
}

//////////

void OXTInterfaceEvalClickField(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTField *t_field = OXTField::getclicked();
	if (t_field == nil)
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return;
	}

	// The get*prop() methods Throw() if an error occurs, so we can exit if an
	// exception happens.
	uinteger_t t_number;
	t_field -> getuintprop(ctxt, 0, P_NUMBER, False, t_number);
	if (ctxt . HasError())
		return;

	// Construct the string and return if successful.
	if (OXTStringFormat(r_string, t_field->getparent()->gettype() == CT_CARD && t_field->getstack()->hcaddress() ? "card field %d" : "field %d", t_number))
		return;

	// As OXTStringFormat doesn't throw, we need to sync error state here.
	ctxt . Throw();
}

void OXTInterfaceEvalClickStack(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	if (OXTInputGetClickStack() == nil)
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return;
	}

	// No need to check for errors since getstringprop() will Throw() if an
	// error occurs.
	OXTInputGetClickStack() -> getstringprop(ctxt, 0, P_LONG_NAME, False, r_string);
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceEvalMouseH(OXTExecContext& ctxt, integer_t& r_value)
{
	int16_t x, y;
	OXTscreen->querymouse(x, y);
    
	// IM-2013-10-10: [[ FullscreenMode ]] Update to use stack coord conversion methods
	OXTPoint t_mouseloc;
	t_mouseloc = OXTDefaultStackGet()->globaltostackloc(OXTPointMake(x, y));
    r_value = t_mouseloc . x;
}

void OXTInterfaceEvalMouseV(OXTExecContext& ctxt, integer_t& r_value)
{
	int16_t x, y;
	OXTscreen->querymouse(x, y);
    
	// IM-2013-10-10: [[ FullscreenMode ]] Update to use stack coord conversion methods
	OXTPoint t_mouseloc;
	t_mouseloc = OXTDefaultStackGet()->globaltostackloc(OXTPointMake(x, y));
    r_value = t_mouseloc . y;
}

void OXTInterfaceEvalMouseLoc(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	int16_t x, y;
	OXTscreen->querymouse(x, y); 
    OXTPoint t_mouse_loc;
    t_mouse_loc = OXTDefaultStackGet() -> globaltostackloc(OXTPointMake(x, y));
    if (OXTStringFormat(r_string, "%d,%d", t_mouse_loc. x, t_mouse_loc . y))
        return;
    ctxt . Throw();
}

//////////

void OXTInterfaceEvalMouseChar(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	if (OXTInputGetMouseStack() != nil)
	{
		OXTControl *mfocused = OXTInputGetMouseStack()->getcard()->getmfocused();
		if (mfocused != NULL && mfocused->gettype() == CT_FIELD)
		{
			OXTField *fptr = (OXTField *)mfocused;
			if (fptr->locchar(False, r_string))
				return;

			ctxt . Throw();
			return;
		}
	}

	r_string = OXTValueRetain(kOXTEmptyString);
}

void OXTInterfaceEvalMouseText(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	if (OXTInputGetMouseStack() != nil)
	{
		OXTControl *mfocused = OXTInputGetMouseStack()->getcard()->getmfocused();
		if (mfocused != NULL && mfocused->gettype() == CT_FIELD)
		{
			OXTField *fptr = (OXTField *)mfocused;
			if (fptr->loctext(False, r_string))
				return;

			ctxt . Throw();
			return;
		}
	}

	r_string = OXTValueRetain(kOXTEmptyString);
}

//////////

void OXTInterfaceEvalMouseCharChunk(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	if (OXTInputGetMouseStack() != nil)
	{
		OXTControl *mfocused = OXTInputGetMouseStack()->getcard()->getmfocused();
		if (mfocused != NULL && mfocused->gettype() == CT_FIELD)
		{
			OXTField *fptr = (OXTField *)mfocused;
			if (fptr->loccharchunk(False, r_string))
				return;

			ctxt . Throw();
			return;
		}
	}

	r_string = OXTValueRetain(kOXTEmptyString);
}

//////////

void OXTInterfaceEvalMouseChunk(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	if (OXTInputGetMouseStack() != nil)
	{
		OXTControl *mfocused = OXTInputGetMouseStack()->getcard()->getmfocused();
		if (mfocused != NULL && mfocused->gettype() == CT_FIELD)
		{
			OXTField *fptr = (OXTField *)mfocused;
			if (fptr->locchunk(False, r_string))
				return;

			ctxt . Throw();
			return;
		}
	}

	r_string = OXTValueRetain(kOXTEmptyString);
}

//////////

void OXTInterfaceEvalMouseLine(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	if (OXTInputGetMouseStack() != nil)
	{
		OXTControl *mfocused = OXTInputGetMouseStack()->getcard()->getmfocused();
		if (mfocused != NULL && mfocused->gettype() == CT_FIELD)
		{
			OXTField *fptr = (OXTField *)mfocused;
			if (fptr->locline(False, r_string))
				return;

			ctxt . Throw();
			return;
		}
	}

	r_string = OXTValueRetain(kOXTEmptyString);
}

//////////

void OXTInterfaceEvalMouseControl(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTControl *t_focused = nil;
	if (OXTInputGetMouseStack() != nil)
		t_focused = OXTInputGetMouseStack()->getcard()->getmousecontrol();

	if (t_focused == nil)
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return;
	}

	uinteger_t t_layer;
	t_focused -> getuintprop(ctxt, 0, P_LAYER, False, t_layer);
	if (ctxt . HasError())
		return;

	if (OXTStringFormat(r_string, "control %d", t_layer))
		return;

	ctxt . Throw();
}

void OXTInterfaceEvalMouseStack(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	if (OXTInputGetMouseStack() == nil)
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return;
	}

	OXTInputGetMouseStack() -> getstringprop(ctxt, 0, P_SHORT_NAME, False, r_string);
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceEvalFoundChunk(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTField *t_field = OXTField::getfound();
	if (t_field == nil)
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return;
	}

	if (t_field -> foundchunk(r_string))
		return;

	ctxt . Throw();
}

void OXTInterfaceEvalFoundText(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTField *t_field = OXTField::getfound();
	if (t_field == nil)
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return;
	}

	if (t_field -> foundtext(r_string))
		return;

	ctxt . Throw();
}

//////////

void OXTInterfaceEvalFoundLine(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTField *t_field = OXTField::getfound();
	if (t_field == nil)
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return;
	}

	if (t_field -> foundline(r_string))
		return;

	ctxt . Throw();
}

//////////

void OXTInterfaceEvalFoundField(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTField *t_field = OXTField::getfound();
	if (t_field == nil)
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return;
	}

	// The get*prop() methods Throw() if an error occurs, so we can exit if an
	// exception happens.
	uinteger_t t_number;
	t_field -> getuintprop(ctxt, 0, P_NUMBER, False, t_number);
	if (ctxt . HasError())
		return;

	// Construct the string and return if successful.
	if (OXTStringFormat(r_string, "field %d", t_number))
		return;

	// As OXTStringFormat doesn't throw, we need to sync error state here.
	ctxt . Throw();
}

//////////

void OXTInterfaceEvalFoundLoc(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTField *t_field = OXTField::getfound();
	if (t_field == nil)
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return;
	}

	if (t_field->foundloc(r_string))
		return;

	ctxt . Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceEvalSelectedChunk(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTField *t_field = OXTField::getactive();
	if (t_field == nil)
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return;
	}

    // MW-2013-08-07: [[ Bug 10689 ]] If the parent of the field is a button
    //   then return the chunk of the button, not the embedded field.
    if (t_field -> getparent() -> gettype() == CT_BUTTON)
    {
        if (static_cast<OXTButton *>(t_field -> getparent()) -> selectedchunk(r_string))
            return;
    }
    else if (t_field->selectedchunk(r_string))
        return;

	ctxt . Throw();
}

void OXTInterfaceEvalSelectedChunkOf(OXTExecContext& ctxt, OXTObjectPtr p_target, OXTStringRef& r_string)
{
	switch (p_target . object -> gettype())
	{
	case CT_FIELD:
		{
			OXTField *fptr = (OXTField *)p_target . object;
			if (fptr->selectedchunk(r_string))
				return;
		}
		break;
	case CT_BUTTON:
		{
			OXTButton *bptr = (OXTButton *)p_target . object;
			if (bptr->selectedchunk(r_string))
				return;
		}
		break;
	default:
		ctxt.LegacyThrow(EE_SELECTED_BADSOURCE);
		return;
	}

	ctxt . Throw();
}

//////////

void OXTInterfaceEvalSelectedLine(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTField *t_field = OXTField::getactive();
	if (t_field == nil)
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return;
	}

	if (t_field -> selectedline(r_string))
		return;

	ctxt . Throw();
}

void OXTInterfaceEvalSelectedLineOf(OXTExecContext& ctxt, OXTObjectPtr p_target, OXTStringRef& r_string)
{
	switch (p_target . object -> gettype())
	{
	case CT_FIELD:
		{
			OXTField *fptr = (OXTField *)p_target . object;
			if (fptr->selectedline(r_string))
				return;
		}
		break;
	case CT_BUTTON:
		{
			OXTButton *bptr = (OXTButton *)p_target . object;
			if (bptr->selectedline(r_string))
				return;
		}
		break;
	default:
		ctxt.LegacyThrow(EE_SELECTED_BADSOURCE);
		return;
	}

	ctxt . Throw();
}

//////////

void OXTInterfaceEvalSelectedText(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTField *t_field = OXTField::getactive();
	if (t_field == nil)
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return;
	}

	if (t_field -> selectedtext(r_string))
		return;

	ctxt . Throw();
}

void OXTInterfaceEvalSelectedTextOf(OXTExecContext& ctxt, OXTObjectPtr p_target, OXTStringRef& r_string)
{
	switch (p_target . object -> gettype())
	{
	case CT_FIELD:
		{
			OXTField *fptr = (OXTField *)p_target . object;
			if (fptr->selectedtext(r_string))
				return;
		}
		break;
	case CT_BUTTON:
		{
			OXTButton *bptr = (OXTButton *)p_target . object;
			if (bptr->selectedtext(r_string))
				return;
		}
		break;
	default:
		ctxt.LegacyThrow(EE_SELECTED_BADSOURCE);
		return;
	}

	ctxt . Throw();
}

//////////

void OXTInterfaceEvalSelectedLoc(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTField *t_field = OXTField::getactive();
	if (t_field == nil)
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return;
	}

	if (t_field -> selectedloc(r_string))
		return;

	ctxt . Throw();
}

void OXTInterfaceEvalSelectedLocOf(OXTExecContext& ctxt, OXTObjectPtr p_target, OXTStringRef& r_string)
{
	switch (p_target . object -> gettype())
	{
	case CT_FIELD:
		{
			OXTField *fptr = (OXTField *)p_target . object;
			if (fptr->selectedloc(r_string))
				return;
		}
		break;
	case CT_BUTTON:
		{
			r_string = OXTValueRetain(kOXTEmptyString);
			return;
		}
		break;
	default:
		ctxt.LegacyThrow(EE_SELECTED_BADSOURCE);
		return;
	}

	ctxt . Throw();
}

//////////

void OXTInterfaceEvalSelectedField(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTField *t_field = OXTField::getactive();
	if (t_field == nil)
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return;
	}

	uinteger_t t_number;
	t_field -> getuintprop(ctxt, 0, P_NUMBER, False, t_number);
	if (ctxt . HasError())
		return;

	if (OXTStringFormat(r_string, "field %d", t_number))
		return;

	ctxt . Throw();
}

//////////

void OXTInterfaceEvalSelectedImage(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTImage *t_image = OXTImage::getactive();
	if (t_image == nil)
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return;
	}

	uinteger_t t_number;
	t_image -> getuintprop(ctxt, 0, P_NUMBER, False, t_number);
	if (ctxt . HasError())
		return;

	if (OXTStringFormat(r_string, "image %d", t_number))
		return;

	ctxt . Throw();
}

//////////

void OXTInterfaceEvalSelectedObject(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTAutoListRef t_list;
	if (OXTSelectedObjectsGetIds(&t_list) && OXTListCopyAsString(*t_list, r_string))
		return;

	ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

OXTNameRef OXTInterfaceKeyConditionToName(bool condition)
{
	if (condition)
		return OXTN_down;
	else
		return OXTN_up;
}

void OXTInterfaceEvalCapsLockKey(OXTExecContext& ctxt, OXTNameRef& r_result)
{
	r_result = OXTInterfaceKeyConditionToName((OXTscreen->querymods() & MS_CAPS_LOCK) != 0);
	OXTValueRetain(r_result);
}

void OXTInterfaceEvalCommandKey(OXTExecContext& ctxt, OXTNameRef& r_result)
{
	r_result = OXTInterfaceKeyConditionToName((OXTscreen->querymods() & MS_CONTROL) != 0);
	OXTValueRetain(r_result);
}

void OXTInterfaceEvalControlKey(OXTExecContext& ctxt, OXTNameRef& r_result)
{
	r_result = OXTInterfaceKeyConditionToName((OXTscreen->querymods() & MS_MAC_CONTROL) != 0);
	OXTValueRetain(r_result);
}

void OXTInterfaceEvalOptionKey(OXTExecContext& ctxt, OXTNameRef& r_result)
{
	r_result = OXTInterfaceKeyConditionToName((OXTscreen->querymods() & MS_MOD1) != 0);
	OXTValueRetain(r_result);
}

void OXTInterfaceEvalShiftKey(OXTExecContext& ctxt, OXTNameRef& r_result)
{
	r_result = OXTInterfaceKeyConditionToName((OXTscreen->querymods() & MS_SHIFT) != 0);
	OXTValueRetain(r_result);
}

void OXTInterfaceEvalEventCapsLockKey(OXTExecContext& ctxt, OXTNameRef& r_result)
{
    r_result = OXTInterfaceKeyConditionToName((OXTInputGetModifiers() & MS_CAPS_LOCK) != 0);
    OXTValueRetain(r_result);
}

void OXTInterfaceEvalEventCommandKey(OXTExecContext& ctxt, OXTNameRef& r_result)
{
    r_result = OXTInterfaceKeyConditionToName((OXTInputGetModifiers() & MS_CONTROL) != 0);
    OXTValueRetain(r_result);
}

void OXTInterfaceEvalEventControlKey(OXTExecContext& ctxt, OXTNameRef& r_result)
{
    r_result = OXTInterfaceKeyConditionToName((OXTInputGetModifiers() & MS_MAC_CONTROL) != 0);
    OXTValueRetain(r_result);
}

void OXTInterfaceEvalEventOptionKey(OXTExecContext& ctxt, OXTNameRef& r_result)
{
    r_result = OXTInterfaceKeyConditionToName((OXTInputGetModifiers() & MS_ALT) != 0);
    OXTValueRetain(r_result);
}

void OXTInterfaceEvalEventShiftKey(OXTExecContext& ctxt, OXTNameRef& r_result)
{
    r_result = OXTInterfaceKeyConditionToName((OXTInputGetModifiers() & MS_SHIFT) != 0);
    OXTValueRetain(r_result);
}

void OXTInterfaceEvalKeysDown(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTAutoListRef t_list;
	if (OXTscreen->getkeysdown(&t_list) && OXTListCopyAsString(*t_list, r_string))
		return;

	ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceEvalMouse(OXTExecContext& ctxt, integer_t p_which, OXTNameRef& r_result)
{
	Boolean t_abort = false;
	r_result = OXTInterfaceKeyConditionToName(OXTscreen->getmouse(p_which, t_abort) != 0);
	OXTValueRetain(r_result);
	if (t_abort)
		ctxt.LegacyThrow(EE_WAIT_ABORT);
}

//////////

void OXTInterfaceEvalMouseClick(OXTExecContext& ctxt, bool& r_bool)
{
	Boolean t_abort;
	r_bool = OXTscreen->getmouseclick(0, t_abort) == True;

	if (t_abort)
		ctxt.LegacyThrow(EE_WAIT_ABORT);
}

//////////

void OXTInterfaceEvalMouseColor(OXTExecContext& ctxt, OXTColor& r_color)
{
	int16_t t_x, t_y;
	OXTscreen->querymouse(t_x, t_y);
	OXTscreen->dropper(nil, t_x, t_y, &r_color);
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceEvalFocusedObject(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	if (OXTFocusedStackGet() == nil)
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return;
	}

	OXTControl *t_cptr;
	t_cptr = OXTFocusedStackGet()->getcard()->getkfocused();
	if (t_cptr != nil)
		t_cptr->getstringprop(ctxt, 0, P_LONG_ID, False, r_string);
	else
		OXTFocusedStackGet()->getcard()->getstringprop(ctxt, 0, P_LONG_ID, False, r_string);
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceEvalColorNames(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	if (OXTscreen->getcolornames(r_string))
		return;
	ctxt . Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceEvalFlushEvents(OXTExecContext& ctxt, OXTNameRef p_name, OXTStringRef& r_string)
{
	static OXTNameRef enames[FE_LAST] =
		{ OXTN_all, OXTM_mouse_down, OXTM_mouse_up,
	      OXTM_key_down, OXTM_key_up, OXTN_auto_key,
	      OXTN_disk, OXTN_activate, OXTN_high_level,
	      OXTN_system
	    };
	for (integer_t i = 0; i < FE_LAST; i++)
	{
		if (OXTNameIsEqualToCaseless(p_name, enames[i]))
		{
			OXTscreen->flushevents(i);
			break;
		}
	}
	r_string = OXTValueRetain(kOXTEmptyString);
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceEvalGlobalLoc(OXTExecContext& ctxt, OXTPoint p_point, OXTPoint& r_global_point)
{
	// IM-2013-10-09: [[ FullscreenMode ]] Update to use stack coord conversion methods
	r_global_point = OXTDefaultStackGet()->stacktogloballoc(p_point);
}

void OXTInterfaceEvalLocalLoc(OXTExecContext& ctxt, OXTPoint p_point, OXTPoint& r_local_point)
{
	// IM-2013-10-09: [[ FullscreenMode ]] Update to use stack coord conversion methods
	r_local_point = OXTDefaultStackGet()->globaltostackloc(p_point);
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceEvalMainStacks(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTAutoListRef t_list;
	if (OXTdispatcher->getmainstacknames(&t_list) && OXTListCopyAsString(*t_list, r_string))
		return;

	ctxt.Throw();
}

//////////

void OXTInterfaceEvalOpenStacks(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTAutoListRef t_list;
	if (OXTOpenStacksGetProperties(ctxt, P_SHORT_NAME, &t_list) && OXTListCopyAsString(*t_list, r_string))
		return;

	if (!ctxt.HasError())
		ctxt.Throw();
}

//////////

void OXTInterfaceEvalStacks(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTAutoListRef t_list;
	if (OXTOpenStacksGetProperties(ctxt, P_FILE_NAME, &t_list) && OXTListCopyAsString(*t_list, r_string))
		return;

	if (!ctxt.HasError())
		ctxt.Throw();
}

void OXTInterfaceTopStack(OXTExecContext& ctxt, OXTStack *p_stack, OXTStringRef& r_string)
{
	if (p_stack == nil)
		r_string = OXTValueRetain(kOXTEmptyString);
	else
		p_stack->getstringprop(ctxt, 0, P_LONG_NAME, False, r_string);
}

void OXTInterfaceEvalTopStack(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTInterfaceTopStack(ctxt, OXTTopStackGet(), r_string);
}

void OXTInterfaceEvalTopStackOf(OXTExecContext& ctxt, integer_t p_stack_number, OXTStringRef& r_string)
{
	OXTInterfaceTopStack(ctxt, OXTOpenStacksGetNumber(p_stack_number), r_string);
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceEvalMovingControls(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTAutoListRef t_list;
	if (OXTscreen->listmoves(ctxt, &t_list) && OXTListCopyAsString(*t_list, r_string))
		return;

	ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceEvalWaitDepth(OXTExecContext& ctxt, integer_t& r_depth)
{
	r_depth = OXTscreen -> getwaitdepth();
}

////////////////////////////////////////////////////////////////////////////////

static bool OXTInterfaceIntersect(OXTObject *p_object_a, OXTObject *p_object_b, uinteger_t p_threshold)
{
	return p_object_a->intersects(p_object_b, p_threshold);
}

void OXTInterfaceEvalIntersectWithThreshold(OXTExecContext& ctxt, OXTObjectPtr p_object_a, OXTObjectPtr p_object_b, OXTStringRef p_threshold, bool& r_intersect)
{
	uinteger_t t_threshold = 0;
	if (!ctxt.ConvertToUnsignedInteger(p_threshold, t_threshold))
	{
		if (OXTStringIsEqualTo(p_threshold, OXTNameGetString(OXTN_bounds), kOXTStringOptionCompareCaseless))
			t_threshold = 0;
		else if (OXTStringIsEqualTo(p_threshold, OXTNameGetString(OXTN_pixels), kOXTStringOptionCompareCaseless))
			t_threshold = 1;
		else if (OXTStringIsEqualTo(p_threshold, OXTNameGetString(OXTN_opaque_pixels), kOXTStringOptionCompareCaseless))
			t_threshold = 255;
		else
		{
			ctxt.LegacyThrow(EE_INTERSECT_ILLEGALTHRESHOLD, p_threshold);
			return;
		}
	}

	r_intersect = OXTInterfaceIntersect(p_object_a . object, p_object_b . object, t_threshold);
}

void OXTInterfaceEvalIntersect(OXTExecContext& ctxt, OXTObjectPtr p_object_a, OXTObjectPtr p_object_b, bool& r_intersect)
{
	r_intersect = OXTInterfaceIntersect(p_object_a . object, p_object_b . object, 0);
}

void OXTInterfaceEvalWithin(OXTExecContext& ctxt, OXTObjectPtr p_object, OXTPoint p_point, bool& r_within)
{
	if (p_object . object -> gettype() < CT_GROUP)
		r_within = OXTU_point_in_rect(p_object . object -> getrect(), p_point . x, p_point . y) == True;
	else
	{
		OXTControl *t_control = (OXTControl*)p_object . object;
		OXTRectangle t_rect;
		OXTU_set_rect(t_rect, p_point . x, p_point . y, 1, 1);
		r_within = t_control->maskrect(t_rect) == True;
	}
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceEvalThereIsAnObject(OXTExecContext& ctxt, OXTChunk *p_object, bool& r_exists)
{
    OXTObjectPtr t_object;
	OXTErrorsLocked t_locked;
    p_object->getoptionalobj(ctxt, t_object, True);
    r_exists = (t_object . object == nil ? false : true);
    ctxt . IgnoreLastError();
}

void OXTInterfaceEvalThereIsNotAnObject(OXTExecContext& ctxt, OXTChunk *p_object, bool& r_not_exists)
{
	bool t_exists;
	OXTInterfaceEvalThereIsAnObject(ctxt, p_object, t_exists);
	r_not_exists = !t_exists;
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceExecBeep(OXTExecContext& ctxt, integer_t p_count)
{
	// (The count came without a sign)
	for (uinteger_t t_left = (uinteger_t)p_count; t_left > 0; t_left--)
	{
		OXTscreen->beep();
		
		// MW-2010-01-08: [[ Bug 1690 ]] We need a break on all beeps but the last
		if (t_left > 1)
		{
			// MW-2008-03-17: [[ Bug 6098 ]] Make sure we check for an abort from wait
			if (OXTscreen->wait(BEEP_INTERVAL, False, False))
			{
				ctxt . LegacyThrow(EE_WAIT_ABORT);
				return;
			}
		}
	}
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceExecFocusOnNothing(OXTExecContext &ctxt)
{
	if (OXTFocusedStackGet() != nil && OXTFocusedStackGet() -> getcard() != NULL)
		OXTFocusedStackGet() -> getcard() -> kunfocus();
#ifdef _MOBILE
	// Make sure the IME is forced closed if explicitly asked to be.
	OXTscreen -> closeIME();
#endif
}

void OXTInterfaceExecFocusOn(OXTExecContext &ctxt, OXTObject *p_object)
{
	if (!p_object->getflag(F_TRAVERSAL_ON))
	{
		ctxt . LegacyThrow(EE_FOCUS_BADOBJECT);
		return;
	}
	p_object->getstack()->kfocusset((OXTControl *)p_object);
}


////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceExecGrab(OXTExecContext &ctxt, OXTControl *p_control)
{
	p_control->grab();
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceExecResetCursors(OXTExecContext& ctxt)
{
	OXTscreen -> resetcursors();
}

void OXTInterfaceExecResetTemplate(OXTExecContext& ctxt, Reset_type p_type)
{
	OXTTemplatesReset(p_type);
}

////////////////////////////////////////////////////////////////////////////////

static OXTObject *OXTInterfaceEvalControlAtLocInStack(OXTStack *p_stack, OXTPoint p_location)
{
	return p_stack -> getcard() -> hittest(p_location . x, p_location . y);
}

void OXTInterfaceEvalControlAtLoc(OXTExecContext& ctxt, OXTPoint p_location, OXTStringRef& r_control)
{
	OXTObject *t_object;
	t_object = OXTInterfaceEvalControlAtLocInStack(OXTDefaultStackGet(), p_location);
	if (t_object -> gettype() != CT_CARD)
	{
		uinteger_t t_layer;
		t_object -> getuintprop(ctxt, 0, P_LAYER, False, t_layer);
		if (ctxt . HasError())
			return;

		if (OXTStringFormat(r_control, "control %d", t_layer))
			return;
	}
	else
	{
		r_control = OXTValueRetain(kOXTEmptyString);
		return;
	}

	ctxt . Throw();
}

void OXTInterfaceEvalControlAtScreenLoc(OXTExecContext& ctxt, OXTPoint p_location, OXTStringRef& r_control)
{
	OXTStack *t_stack;
    OXTPoint t_location;
	t_stack = OXTscreen -> getstackatpoint(p_location . x, p_location . y);
    
    // IM-2013-10-11: [[ FullscreenMode ]] Update to use stack coord conversion methods
    if (t_stack != nil)
        t_location = t_stack->globaltostackloc(p_location);

	// If the location is not over a stack, then return empty.    
	if (t_stack == nil)
	{
		r_control = OXTValueRetain(kOXTEmptyString);
		return;
	}

    // We now have a stack and a location in card co-ords so let's do the hittest.
	OXTObject *t_object;
    // SN-2014-08-27: [[ Bug 13288 ]] t_location should be used instead of p_location
	t_object = OXTInterfaceEvalControlAtLocInStack(t_stack, t_location);

	OXTAutoValueRef t_control;
	if (t_object -> names(P_LONG_ID, &t_control))
		if (ctxt.ConvertToString(*t_control, r_control))
			return;

	ctxt . Throw();
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: the clickLoc and the clickStack of a scripted drag: the button goes down where the
//   drag begins, and what hears of that and of the moves after it is told so. It was told the
//   place of the click before (inherited from LiveCode). After the drag the two are those of
//   that click again, which scripts have always got there, unless there was another one since.
class OXTInterfaceDragClickLoc
{
public:
	OXTInterfaceDragClickLoc(OXTStack *p_stack, OXTPoint p_start)
		: m_start(p_start), m_old_stack(OXTInputGetClickStack()), m_old_loc(OXTPointMake(OXTInputGetClickX(), OXTInputGetClickY()))
	{
		OXTInputSetClickStack(p_stack);
		OXTInputSetClickLoc(p_start . x, p_start . y);
	}

	~OXTInterfaceDragClickLoc(void)
	{
		if (OXTInputGetClickX() != m_start . x || OXTInputGetClickY() != m_start . y)
			return;
		OXTInputSetClickStack(m_old_stack . IsValid() ? m_old_stack . Get() : nil);
		OXTInputSetClickLoc(m_old_loc . x, m_old_loc . y);
	}

private:
	OXTPoint m_start;
	OXTStackHandle m_old_stack;
	OXTPoint m_old_loc;
};

// OXT-Beyond: a script presses a button of the mouse and lets it go, while the mouse itself is somewhere
//   else. The screen knows of it (setscriptpress), and so do the objects (OXTInputPress)
class OXTInterfaceScriptPress
{
public:
	explicit OXTInterfaceScriptPress(OXTInputPresser p_presser)
		: m_press(p_presser)
	{
		OXTscreen->setscriptpress(true);
	}

	~OXTInterfaceScriptPress(void)
	{
		OXTscreen->setscriptpress(false);
	}

private:
	OXTInputPress m_press;
};

void OXTInterfaceExecDrag(OXTExecContext& ctxt, uint2 p_which, OXTPoint p_start, OXTPoint p_end, uint2 p_modifiers)
{
	// (whether a menu that it opens stays open is by the time, as with the mouse)
	OXTInterfaceScriptPress t_press(kOXTInputPresserMouse);
	OXTControlDragByScript t_by_script;
	uint2 oldmstate = OXTInputGetModifiers();
	uint2 oldbstate = OXTInputGetButtons();
	int2 oldx = OXTInputGetMouseX();
	int2 oldy = OXTInputGetMouseY();
	OXTInputSetModifiers(p_modifiers);
	OXTInputSetButtons(0x1 << (p_which - 1));
	OXTInputSetMouseLoc(p_start . x, p_start . y);
	OXTscreen->setlockmods(True);
	OXTDefaultStackGet()->mfocus(p_start . x, p_start . y);
	OXTInterfaceDragClickLoc t_click_loc(OXTDefaultStackGet(), p_start);
	OXTDefaultStackGet()->mdown(p_which);
	if (OXTInterfaceRateSettings() . drag_speed == 0)
	{
		OXTInputSetMouseLoc(p_end . x, p_end . y);
		OXTDefaultStackGet()->mfocus(p_end . x, p_end . y);
		OXTDefaultStackGet()->mup(p_which, false);
		OXTscreen->setlockmods(False);
		OXTInputSetModifiers(oldmstate);
		OXTInputSetButtons(oldbstate);
		OXTInputSetMouseLoc(oldx, oldy);
		return;
	}
	OXTscreen->sync(OXTDefaultStackGet()->getw());
	real8 dx = OXTU_abs(p_end . x - p_start . x);
	real8 dy = OXTU_abs(p_end . y - p_start . y);
	real8 ix = 0.0;
	if (dx != 0.0)
		ix = dx / (p_end . x - p_start . x);
	real8 iy = 0.0;
	if (dy != 0.0)
		iy = dy / (p_end . y - p_start . y);
	real8 starttime = OXTS_time();
	real8 curtime = starttime;
	real8 duration = 0.0;
	if (OXTInterfaceRateSettings() . drag_speed != 0)
		duration = sqrt((double)(dx * dx + dy * dy)) / (real8)OXTInterfaceRateSettings() . drag_speed;
	real8 endtime = starttime + duration;
	Boolean abort = False;
	OXTInputSetDragging(true);
	int2 x = p_start . x;
	int2 y = p_start . y;
	while (x != p_end . x || y != p_end . y)
	{
		int2 t_oldx = x;
		int2 t_oldy = y;
		x = p_start . x + OXTRealToInteger<int2>(ix * (dx * (curtime - starttime) / duration));
		y = p_start . y + OXTRealToInteger<int2>(iy * (dy * (curtime - starttime) / duration));
		if (OXTscreen->wait((real8)OXTInterfaceRateSettings() . sync_rate / 1000.0, False, True))
		{
			abort = True;
			break;
		}
		curtime = OXTS_time();
		if (curtime >= endtime)
		{
			x = p_end . x;
			y = p_end . y;
			curtime = endtime;
		}
		if (x != t_oldx || y != t_oldy)
			OXTDefaultStackGet()->mfocus(x, y);
	}
	OXTDefaultStackGet()->mup(p_which, false);
	OXTInputSetModifiers(oldmstate);
	OXTInputSetButtons(oldbstate);
	OXTInputSetMouseLoc(oldx, oldy);
	OXTscreen->setlockmods(False);
	OXTInputSetDragging(false);
	if (abort)
	{
		ctxt . LegacyThrow(EE_DRAG_ABORT);
	}
	return;
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceExecType(OXTExecContext& ctxt, OXTStringRef p_typing, uint2 p_modifiers)
{
	uint2 oldstate = OXTInputGetModifiers();
	OXTInputSetModifiers(p_modifiers);
    // AL-2014-01-07 need to lock mods here to ensure these are the modifiers
    OXTscreen -> setlockmods(True);
    
	OXTDefaultStackGet()->kfocus();
	uint2 i;
	real8 nexttime = OXTS_time();

	for (i = 0 ; i < OXTStringGetLength(p_typing); i++)
	{
		// Fetch the codepoint at the given codeunit index
		codepoint_t t_cp_char =
			OXTStringGetCodepointAtIndex(p_typing, i);
		
		// Compute the number of codeunits used by the char
		uindex_t t_cp_length =
			OXTUnicodeCodepointGetCodeunitLength(t_cp_char);
		
		KeySym keysym = t_cp_char;
        OXTAutoStringRef t_char;
		if (keysym < 0x20 || keysym == 0xFF)
		{
			if (keysym == 0x0A)
				keysym = 0x0D;
			keysym |= 0xFF00;
		}
		else
        {
            /* If the character is in the BMP *and* it has a native mapping then
             * we use the mapped native char as the keycode. This makes things
             * consistent with normal keyboard entry. Any non-native unicode char
             * will pass through with a keycode with the XK_Class_codepoint bit
             * set. */
            unichar_t t_bmp_codepoint = t_cp_char & 0xFFFF;
            char_t t_native_char = 0;
            if (t_cp_char <= 0xFFFF &&
                OXTUnicodeMapToNative(&t_bmp_codepoint, 1, t_native_char))
            {
                keysym = t_native_char;
            }
            else if (keysym > 0x7F)
                keysym |= XK_Class_codepoint;
		
            if (!OXTStringCopySubstring(p_typing, OXTRangeMake(i, t_cp_length), &t_char))
            {
                ctxt.Throw();
                break;
            }
        }
        // PM-2014-10-03: [[ Bug 13907 ]] Make sure we don't pass nil to kdown
		if (*t_char == nil)
			t_char = kOXTEmptyString;
		
		OXTDefaultStackGet()->kdown(*t_char, keysym);
		OXTDefaultStackGet()->kup(*t_char, keysym);
		nexttime += (real8)OXTInterfaceRateSettings() . typing_rate / 1000.0;
		real8 delay = nexttime - OXTS_time();
		if (OXTscreen->wait(delay, False, False))
		{
			ctxt . LegacyThrow(EE_TYPE_ABORT);
			break;
		}
		
		// If the codepoint was in SMP, then make sure we bump two codeunit
		// indicies.
		i += t_cp_length - 1;
	}
    
    // AL-2014-01-07 return lock mods to false
    OXTscreen -> setlockmods(False);
	OXTInputSetModifiers(oldstate);
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceExecPopToLast(OXTExecContext& ctxt)
{
	OXTCard *cptr = OXTPushedCardsPop();
	// nil when nothing was pushed and there is no Home card to go to
	if (cptr == nil)
	{
		ctxt . LegacyThrow(EE_POP_NOHOME);
		return;
	}
	OXTStack *sptr = cptr->getstack();
	OXTDefaultStackSet(sptr);
	OXTDebuggerPause t_pause;
	if (sptr->setcard(cptr, True, False) == ES_NORMAL
		        && sptr->openrect(sptr->getrect(), WM_LAST, NULL, WP_DEFAULT, OP_NONE) == ES_NORMAL)
		return;
	ctxt . Throw();
}

void OXTInterfaceExecPop(OXTExecContext& ctxt, OXTStringRef& r_element)
{
	OXTCard *cptr = OXTPushedCardsPop();
	// nil when nothing was pushed and there is no Home card to give
	if (cptr == nil)
	{
		ctxt . LegacyThrow(EE_POP_NOHOME);
		return;
	}
	OXTAutoValueRef t_element;
	if (cptr -> names(P_LONG_ID, &t_element))
		if (ctxt.ConvertToString(*t_element, r_element))
			return;
	
	ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceExecPushRecentCard(OXTExecContext& ctxt)
{
	OXTPushedCardsPush(OXTRecentCardsGetPrevious());
}

void OXTInterfaceExecPushCurrentCard(OXTExecContext& ctxt)
{
	OXTPushedCardsPush(OXTDefaultStackGet()->getcurcard());
}

void OXTInterfaceExecPushCard(OXTExecContext& ctxt, OXTCard *p_target)
{	
	OXTPushedCardsPush(p_target);
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceExecClickCmd(OXTExecContext& ctxt, uint2 p_button, OXTPoint p_location, uint2 p_modifiers)
{
	if (!OXTDefaultStackGet()->getopened()
	        || !OXTDefaultStackGet()->haswindow())
	{
		ctxt . LegacyThrow(EE_CLICK_STACKNOTOPEN);
		return;
	}
    
    // IM-2013-09-23: [[ FullscreenMode ]] get / set mouseloc & clickloc in view coords
	OXTPoint t_view_clickloc;
    // IM-2014-01-06: [[ Bug 11624 ]] Use OXTStack::stacktowindowloc to account for stack scroll
	t_view_clickloc = OXTDefaultStackGet()->stacktowindowloc(p_location);
    
	OXTInterfaceScriptPress t_press(kOXTInputPresserScript);
	OXTControlDragByScript t_by_script;
	uint2 oldmstate = OXTInputGetModifiers();
	uint2 oldbstate = OXTInputGetButtons();
    
    OXTStack *t_old_mousestack;
	OXTPoint t_old_mouseloc;
    
	OXTscreen->getmouseloc(t_old_mousestack, t_old_mouseloc);
	OXTscreen->setmouseloc(OXTDefaultStackGet(), t_view_clickloc);
    
    // AL-2014-01-07 need to lock mods here to ensure these are the modifiers
    OXTscreen -> setlockmods(True);
    
	OXTInputSetModifiers(p_modifiers);
	OXTInputAddButtons(0x1L << (p_button - 1));
    
	OXTdispatcher->wmfocus_stack(OXTDefaultStackGet(), t_view_clickloc.x, t_view_clickloc.y);
	OXTInputSetModifiers(p_modifiers);
	OXTInputAddButtons(0x1L << (p_button - 1));
	// OXT-Beyond: the clickLoc is where the button went down, already for what hears of
	//   that. In the mouseDown of a scripted click it was still that of the click before
	//   (inherited from LiveCode)
	OXTscreen->setclickloc(OXTDefaultStackGet(), t_view_clickloc);
	OXTdispatcher->wmdown_stack(OXTDefaultStackGet(), p_button);

	if (OXTInputGetMouseStack() != nil)
		OXTscreen->sync(OXTInputGetMouseStack()->getw());
    
	Boolean abort = OXTscreen->wait(CLICK_INTERVAL, False, False);
    
	OXTscreen->setclickloc(OXTDefaultStackGet(), t_view_clickloc);
    
	OXTInputSetModifiers(p_modifiers);
	OXTInputRemoveButtons(0x1L << (p_button - 1));
	OXTdispatcher->wmup_stack(OXTDefaultStackGet(), p_button);
	OXTInputSetModifiers(oldmstate);
	OXTInputSetButtons(oldbstate);
	OXTControl *mfocused = OXTDefaultStackGet()->getcard()->getmfocused();
	if (mfocused != NULL
	    && ((mfocused->gettype() == CT_GRAPHIC
	         && mfocused->getstate(CS_CREATE_POINTS))
	        || (mfocused->gettype() == CT_IMAGE && mfocused->getstate(CS_DRAW)
	            && OXTDefaultStackGet()->gettool(mfocused) == T_POLYGON)))
		OXTKeptControl(mfocused)->doubleup(1); // cancel polygon create
	if (t_old_mousestack == NULL || t_old_mousestack->getmode() != 0)
	{
		OXTscreen->setmouseloc(t_old_mousestack, t_old_mouseloc);
		if (t_old_mousestack != NULL)
			OXTdispatcher->wmfocus_stack(t_old_mousestack, t_old_mouseloc.x, t_old_mouseloc.y);
	}
    // AL-2014-01-07 return lock mods to false
    OXTscreen -> setlockmods(False);
	if (abort)
	{
		ctxt . LegacyThrow(EE_CLICK_ABORT);
		return;
	}
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceExecRemoveGroupFromCard(OXTExecContext& ctxt, OXTObjectPtr p_group, OXTCard *p_target)
{
	// (the templateGroup is on no card)
	if (p_group . object -> getparent() == nil)
	{
		ctxt . LegacyThrow(EE_REMOVE_NOTABACKGROUND);
		return;
	}

	// MW-2011-08-09: [[ Groups ]] If the group's parent is a group then we
	//   can't unplace it.

	if (p_group . object -> getparent() -> gettype() == CT_GROUP)
	{
		ctxt . LegacyThrow(EE_GROUP_CANNOTBEBGORSHARED);
		return;
	}

	p_target->removecontrol((OXTControl *)p_group . object, True, True);
	// (A card that is not open leaves it its parent)
	if (p_group . object -> getparent() == p_target)
		p_group . object -> setparent(p_target -> getstack());

	// MW-2011-08-09: [[ Groups ]] Removing a group from a card implicitly
	//   makes it shared (rather than a background).
	p_group . object -> setflag(True, F_GROUP_SHARED);
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceExecPlaceGroupOnCard(OXTExecContext& ctxt, OXTObject *p_group, OXTCard *p_target)
{
	// (the templateGroup is on nothing)
	if (p_group -> getparent() == nil ||
	    (p_group -> getparent() -> gettype() != CT_CARD && p_group -> getparent() -> gettype() != CT_STACK))
	{
		ctxt . LegacyThrow(EE_PLACE_NOTABACKGROUND);
		return;
	}
	if (p_target->getparent() != p_group->getstack() || p_target->countme(p_group->getid(), False))
	{
		ctxt . LegacyThrow(EE_PLACE_ALREADY);
		return;
	}

	// MW-2011-08-09: [[ Groups ]] If the group is not already marked as shared
	//   then turn on backgroundBehavior (legacy requirement).
	if (!static_cast<OXTGroup *>(p_group) -> isshared())
		p_group->setflag(False, F_GROUP_ONLY);
	
	// MW-2011-08-09: [[ Groups ]] Make sure the group is marked as shared.
	p_group->setflag(True, F_GROUP_SHARED);

	// (A group that is being edited, and one around it, cannot be among what is in it,
	// where it was only until the editing ended)
	if (!p_group->getstack()->isingroup(p_target, p_group))
		p_target->newcontrol((OXTControl *)p_group, True);
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceExecUngroupObject(OXTExecContext& ctxt, OXTObject *p_group)
{
	p_group->getstack()->ungroup((OXTGroup *)p_group);
}

void OXTInterfaceExecUngroupSelection(OXTExecContext& ctxt)
{
	if (OXTTopStackGet() != nil)
	{
		OXTObject *t_group;
		t_group = OXTSelectedObjectsGetFirst();
		if (t_group == NULL || t_group->gettype() != CT_GROUP)
		{
			ctxt . LegacyThrow(EE_UNGROUP_NOTAGROUP);
			return;
		}
		OXTInterfaceExecUngroupObject(ctxt, t_group);
	}
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceExecUndo(OXTExecContext& ctxt)
{
	OXTUndoPerform();
}

////////////////////////////////////////////////////////////////////////////////

static void OXTInterfaceRevertStack(OXTExecContext& ctxt, OXTStack *p_stack)
{
    OXTAssert(p_stack != nil);
    
    Window_mode oldmode = p_stack->getmode();
    OXTRectangle oldrect = p_stack->getrect();
    
    if (!OXTdispatcher->ismainstack(p_stack))
        p_stack = (OXTStack *)p_stack->getparent();
    if (p_stack == OXTdispatcher->gethome())
    {
        ctxt . LegacyThrow(EE_REVERT_HOME);
        return;
    }
    
    OXTAutoStringRef t_filename;
    p_stack -> getstringprop(ctxt, 0, P_FILE_NAME, False, &t_filename);
    
    OXTNewAutoNameRef t_name;
    if (!OXTNameCreate(*t_filename, &t_name))
        return;
    
    // we don't want to check flags on stack revert
    if (p_stack->del(false) || p_stack->isdeleted())
    {
        p_stack -> scheduledelete();
        p_stack = OXTdispatcher->findstackname(*t_name);
        if (p_stack != NULL)
            p_stack->openrect(oldrect, oldmode, NULL, WP_DEFAULT, OP_NONE);
    }
    else
        ctxt . Throw();
}

void OXTInterfaceExecRevert(OXTExecContext& ctxt)
{
    OXTInterfaceRevertStack(ctxt, OXTTopStackGet());
}

void OXTInterfaceExecRevertStack(OXTExecContext& ctxt, OXTObject *p_stack)
{
    // OXT-Beyond: (the templateStack has no file, and is no stack's substack: the
    // engine crashed on the stack that it looked for)
    if (p_stack == nil || p_stack->gettype() != CT_STACK || p_stack == OXTTemplatesGetStack())
    {
        ctxt . LegacyThrow(EE_REVERT_NOSTACK);
        return;
    }

    OXTInterfaceRevertStack(ctxt, (OXTStack *)p_stack);
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceExecGroupControls(OXTExecContext& ctxt, OXTObjectPtr *p_controls, uindex_t p_control_count)
{
    if (p_control_count == 0)
        return;
    
    // MW-2013-06-20: [[ Bug 10863 ]] Make sure all objects have this parent, after
    //   the first object has been resolved.
    OXTObject *t_required_parent;
    t_required_parent = nil;

    OXTCard *t_card = nil;
    OXTControl *controls = nil;
    OXTObject *t_this_parent = nil;
    OXTControl *cptr = nil;
    
    uindex_t i;
    for (i = 0; i < p_control_count; ++i)
    {
        t_this_parent = (p_controls[i] . object) -> getparent();
        if (t_this_parent == nil || t_this_parent -> gettype() != CT_CARD)
        {
            ctxt . LegacyThrow(EE_GROUP_NOTGROUPABLE);
            return;
        }
        
        cptr = (OXTControl *)p_controls[i] . object;
        // MW-2011-01-21: Make sure we don't try and group shared groups
        if (cptr -> gettype() == CT_GROUP && static_cast<OXTGroup *>(cptr) -> isshared())
        {
            ctxt . LegacyThrow(EE_GROUP_NOBG);
            return;
        }
        
        // MW-2013-06-20: [[ Bug 10863 ]] Take the parent of the first object for
        //   future comparisons.
        if (t_required_parent == nil)
            t_required_parent = t_this_parent;
        
        // MERG-2013-05-07: [[ Bug 10863 ]] Make sure all objects have the same
        //   parent.
        if (t_this_parent != t_required_parent)
        {
            ctxt . LegacyThrow(EE_GROUP_DIFFERENTPARENT);
            return;
        }

        // (The new group comes to what is in the group that is edited, which can't be in that one, nor
        // can a group around it)
        if (cptr -> gettype() == CT_GROUP && cptr -> getstack() -> isingroup(cptr -> getcard(p_controls[i] . part_id), cptr))
        {
            ctxt . LegacyThrow(EE_GROUP_NOTGROUPABLE);
            return;
        }
    }
    
    // If we made it this far, the controls are ok to group.
    for (i = 0; i < p_control_count; ++i)
    {
        cptr = (OXTControl *)p_controls[i] . object;
        t_card = cptr->getcard(p_controls[i] . part_id);
        // (One that was named before is there already. While a group is edited, the card that shows
        // it has the id of the card that it is on, which what is not in the group comes from)
        if (!t_card -> removecontrol(cptr, False, True) &&
            !static_cast<OXTCard *>(t_required_parent) -> removecontrol(cptr, False, True))
            continue;
        cptr -> getstack() -> removecontrol(cptr);
        cptr -> appendto(controls);
    }
    
    OXTGroup *gptr = OXTGroup::takeungroupedornew();
	gptr->makegroup(controls, t_card);
	
	OXTAutoValueRef t_id;
	gptr -> names(P_LONG_ID, &t_id);
	ctxt . SetItToValue(*t_id);
}

void OXTInterfaceExecGroupSelection(OXTExecContext& ctxt)
{
	OXTGroup *t_group = nil;
	if (OXTSelectedObjectsGroup(ctxt.GetLine(), ctxt.GetPos(), t_group) != ES_NORMAL)
	{
		ctxt.Throw();
		return;
	}
	
	if (t_group != nil)
	{
		OXTAutoValueRef t_id;
		t_group -> names(P_LONG_ID, &t_id);
		ctxt.SetItToValue(*t_id);
	}
	else
	{
		ctxt.SetItToEmpty();
	}
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: a handler of the message about a clip that is cut may have deleted it, or
// the stack that it is to go to: then the clip goes, too.
static bool OXTInterfaceClipIsToMove(OXTObject *p_clip, OXTObject *p_destination)
{
	if (!p_clip -> isdeleted() && p_destination -> isdeleted())
	{
		p_clip -> removereferences();
		p_clip -> scheduledelete();
	}
	return !p_clip -> isdeleted();
}

void OXTInterfaceProcessToContainer(OXTExecContext& ctxt, OXTObjectPtr *p_objects, uindex_t p_object_count, OXTObjectPtr p_dst, bool p_cut)
{
	// Check destination compatibility
	Chunk_term t_dst_type;
	t_dst_type = p_dst . object -> gettype();
	for(uindex_t i = 0; i < p_object_count; ++i)
	{
		Chunk_term t_src_type;
		t_src_type = p_objects[i] . object -> gettype();

		if ((t_src_type <= CT_CARD && t_dst_type != CT_STACK) ||
			(t_dst_type != CT_STACK && t_dst_type != CT_CARD && t_dst_type != CT_GROUP))
		{
			ctxt . LegacyThrow(EE_CLIPBOARD_BADDEST);
			return;
		}
	}

	// OXT-Beyond: a handler of the messages about one of them may delete the others, or
	// what they are on
	OXTObjectKeeper t_keeper(p_dst . object, OXTObjectKeeper::kIsFreed);
	for(uindex_t i = 0; i < p_object_count; ++i)
		t_keeper . keep(p_objects[i] . object, OXTObjectKeeper::kIsFreed);

	// Where the controls among them go: the first finds which card a stack is at
	OXTObject *t_place = nil;

	OXTObject *t_new_object = NULL;
	for(uindex_t i = 0; i < p_object_count; ++i)
	{
		OXTObject *t_object;
		t_object = p_objects[i] . object;
		if (t_object -> isdeleted())
		{
			ctxt . LegacyThrow(EE_CLIPBOARD_BADOBJ);
			return;
		}
		if (p_dst . object -> isdeleted())
		{
			ctxt . LegacyThrow(EE_CLIPBOARD_BADDEST);
			return;
		}
		if (!t_object -> getstack() -> iskeyed())
		{
			ctxt . SetTheResultToStaticCString("can't cut object (stack is password protected)");
			continue;
		}

		if (!p_cut && !t_object -> hasroomforcopy())
		{
			ctxt . Throw();
			return;
		}

		// OXT-Beyond: a copy of a template clip goes. (It went itself, and stayed the
		// template: so it was deleted twice when the engine ended)
		bool t_moves;
		t_moves = p_cut && t_object -> getparent() != nil;

		switch(t_object -> gettype())
		{
		case CT_AUDIO_CLIP:
		{
			OXTAudioClip *t_aclip;
			if (t_moves)
			{
				t_aclip = static_cast<OXTAudioClip *>(t_object);
				t_object -> getstack() -> removeaclip(t_aclip);
				if (!OXTInterfaceClipIsToMove(t_aclip, p_dst . object))
					break;
			}
			else
				t_aclip = new (nothrow) OXTAudioClip(*static_cast<OXTAudioClip *>(t_object));

			t_new_object = t_aclip;
			p_dst . object -> getstack() -> appendaclip(t_aclip);
		}
		break;

		case CT_VIDEO_CLIP:
		{
			OXTVideoClip *t_aclip;
			if (t_moves)
			{
				t_aclip = static_cast<OXTVideoClip *>(t_object);
				t_object -> getstack() -> removevclip(t_aclip);
				if (!OXTInterfaceClipIsToMove(t_aclip, p_dst . object))
					break;
			}
			else
				t_aclip = new (nothrow) OXTVideoClip(*static_cast<OXTVideoClip *>(t_object));

			t_new_object = t_aclip;
			p_dst . object -> getstack() -> appendvclip(t_aclip);
		}
		break;

		case CT_CARD:
		{
			if (!p_cut)
			{
                OXTDefaultStackBefore t_default_before;
                OXTDefaultStackSet(static_cast<OXTStack *>(p_dst . object));

				// (The one that is there only while a group is edited goes when that ends, and
				// is copied all the same)
				bool t_is_for_editing;
				t_is_for_editing = t_object -> getstack() -> iscardofediting(t_object);
				OXTDefaultStackGet() -> leaveedit();

				// (A handler of what that sends may delete the card or the stack, too)
				if (p_dst . object -> isdeleted())
					ctxt . LegacyThrow(EE_CLIPBOARD_BADDEST);
				else if (t_object -> isdeleted() && !t_is_for_editing)
					ctxt . LegacyThrow(EE_CLIPBOARD_BADOBJ);
				else
					t_new_object = static_cast<OXTCard *>(t_object) -> clone(True, True);

                t_default_before.giveback();

				if (ctxt . HasError())
					return;
			}
		}
		break;

		case CT_GROUP:
		case CT_BUTTON:
		case CT_SCROLLBAR:
		case CT_PLAYER:
		case CT_IMAGE:
		case CT_GRAPHIC:
		case CT_EPS:
		case CT_COLOR_PALETTE:
		case CT_FIELD:
        case CT_WIDGET:
		{
			// OXT-Beyond: (this was the destination of the others, too: a card that came
			// after a control ended the engine)
			if (t_place == nil)
			{
				t_place = p_dst . object;
				if (t_place -> gettype() == CT_STACK)
					t_place = static_cast<OXTStack *>(t_place) -> getcurcard();
				t_keeper . keep(t_place, OXTObjectKeeper::kIsFreed);
			}

			// The templateStack can be without a card
			if (t_place == nil || t_place -> isdeleted())
			{
				ctxt . LegacyThrow(EE_CLIPBOARD_BADDEST);
				return;
			}

			if (!p_cut)
			{
				// A group cannot hold itself
				for (OXTObject *t_holder = t_place; t_holder != nil; t_holder = t_holder -> getparent())
					if (t_holder == t_object)
					{
						ctxt . LegacyThrow(EE_CLIPBOARD_BADDEST);
						return;
					}

				OXTControl *t_control;
				t_control = static_cast<OXTControl *>(t_object);

				// (A template object is on none; then this is the default stack)
				OXTStackHandle t_old_stack;
				t_old_stack = t_object -> getstack();
				bool t_changes_stack;
				t_changes_stack = t_object -> getparent() == NULL || t_old_stack != t_place -> getstack();

				// MW-2011-08-18: [[ Redraw ]] Move to use redraw lock/unlock.
				OXTRedrawLockScreen();
				
				// OXT-Beyond: the control itself stays where it is. (While the messages
				// about the copy were sent, it was on the destination, too: a handler
				// that deleted it got an error, or damaged its card)
				OXTControl *t_new_control;
				t_new_control = t_control -> clone(False, OP_NONE, false);
				t_new_object = t_new_control;
				t_new_control -> setparent(t_place);
				if (t_new_control -> gettype() == CT_GROUP)
					static_cast<OXTGroup *>(t_new_control) -> attachnew(OP_NONE, false);
				else
					t_new_control -> attach(OP_NONE, false);

				if (!t_new_control -> isdeleted())
				{
					if (t_changes_stack)
						t_new_control -> resetfontindex(t_old_stack . IsValid() ? t_old_stack . Get() : OXTDefaultStackGet());

					// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
					t_new_control -> layer_redrawall();
				}

				OXTRedrawUnlockScreen();
			}
		}
		break;

		default:
		{
			ctxt . LegacyThrow(EE_CLIPBOARD_BADOBJ);
			return;
		}
		break;
		}
	}

	if (t_new_object != NULL)
	{
		OXTAutoValueRef t_id;
		if (t_new_object -> names(P_LONG_ID, &t_id))
			ctxt . SetItToValue(*t_id);
	}
}
void OXTInterfaceExecCopyObjectsToContainer(OXTExecContext& ctxt, OXTObjectPtr *p_targets, uindex_t p_target_count, OXTObjectPtr p_destination)
{
	OXTInterfaceProcessToContainer(ctxt, p_targets, p_target_count, p_destination, false);
}

void OXTInterfaceExecCutObjectsToContainer(OXTExecContext& ctxt, OXTObjectPtr *p_targets, uindex_t p_target_count, OXTObjectPtr p_destination)
{
	OXTInterfaceProcessToContainer(ctxt, p_targets, p_target_count, p_destination, true);
	//Cut to container not currently implemented for certain object types
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceExecDelete(OXTExecContext& ctxt)
{
	if (OXTField *t_field = OXTField::getactive())
		t_field->deleteselection(False);
	else if (OXTImage *t_image = OXTImage::getactive())
		t_image->delimage();
	else if (!OXTSelectedObjectsDelete() && !OXTeerror->isempty())
        ctxt . Throw();
}

void OXTInterfaceExecDeleteObjects(OXTExecContext& ctxt, OXTObjectPtr *p_objects, uindex_t p_object_count)
{
	// OXT-Beyond: the messages about one of them can take the others away
	OXTObjectKeeper t_keeper(nullptr);
	for(uindex_t i = 0; i < p_object_count; i++)
		t_keeper . keep(p_objects[i] . object, OXTObjectKeeper::kIsFreed);

	for(uindex_t i = 0; i < p_object_count; i++)
	{
		bool t_was_there;
		t_was_there = !p_objects[i] . object -> isdeleted();
		if (!p_objects[i] . object -> del(true))
		{
			// (A handler of its message has done it)
			if (t_was_there && p_objects[i] . object -> isdeleted())
				continue;
			ctxt . LegacyThrow(EE_CHUNK_CANTDELETEOBJECT);
			return;
		}
		p_objects[i] . object -> scheduledelete();
	}
}

void OXTInterfaceExecDeleteObjectChunks(OXTExecContext& ctxt, OXTObjectChunkPtr *p_chunks, uindex_t p_chunk_count)
{
	OXTScrollMessagesWait t_wait;

	for(uindex_t i = 0; i < p_chunk_count; i++)
	{
		if (p_chunks[i] . object -> gettype() == CT_BUTTON)
		{
			OXTAutoStringRef t_text, t_value;
			p_chunks[i] . object -> getstringprop(ctxt, p_chunks[i] . part_id, P_TEXT, False, &t_text);
			if (ctxt . HasError())
				return;
			if (!OXTStringMutableCopy(*t_text, &t_value) ||
				!OXTStringRemove(*t_value, OXTRangeMakeMinMax(p_chunks[i] . mark . start, p_chunks[i] . mark . finish)) ||
				!t_value . MakeImmutable())
			{
				ctxt . Throw();
				return;
			}
			p_chunks[i] . object -> setstringprop(ctxt, p_chunks[i] . part_id, P_TEXT, False, *t_value);
		}
		else if (p_chunks[i] . object -> gettype() == CT_FIELD)
        {
            OXTField *t_field;
            t_field = static_cast<OXTField *>(p_chunks[i] . object);
			t_field -> settextindex(p_chunks[i] . part_id, p_chunks[i] . mark . start, p_chunks[i] . mark . finish, kOXTEmptyString, False);
        }
	}
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceExecEnableObject(OXTExecContext& ctxt, OXTObjectPtr p_target)
{
	p_target . object -> setboolprop(ctxt, 0, P_DISABLED, False, false);
}

void OXTInterfaceExecDisableObject(OXTExecContext& ctxt, OXTObjectPtr p_target)
{
	p_target . object -> setboolprop(ctxt, 0, P_DISABLED, False, true);
}

void OXTInterfaceExecHiliteObject(OXTExecContext& ctxt, OXTObjectPtr p_target)
{
	p_target . object -> setboolprop(ctxt, 0, P_HILITE, False, true);
}

void OXTInterfaceExecUnhiliteObject(OXTExecContext& ctxt, OXTObjectPtr p_target)
{
	p_target . object -> setboolprop(ctxt, 0, P_HILITE, False, false);
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceExecSelectEmpty(OXTExecContext& ctxt)
{
	OXTSelectedObjectsClear(true);
	if (OXTField *t_field = OXTField::getactive())
	{
		t_field->unselect(False, True);
		
		// (It is not the active one any more unless it has the focus)
		t_field = OXTField::getactive();
		if (t_field != nil)
			t_field->getcard()->kunfocus();
	}
}

//////////

void OXTInterfaceExecSelectAllTextOfField(OXTExecContext& ctxt, OXTObjectPtr p_target)
{
	if (!p_target . object -> getopened() && p_target . object -> getid())
	{
		ctxt . LegacyThrow(EE_CHUNK_NOTOPEN);
		return;
	}

	static_cast<OXTField *>(p_target . object) -> seltext(0, static_cast<OXTField *>(p_target . object) -> getpgsize(nil), True);
}

// AL-2014-08-04: [[ Bug 13079 ]] Implement 'select text of button'
void OXTInterfaceExecSelectAllTextOfButton(OXTExecContext& ctxt, OXTObjectPtr p_target)
{
	if (!p_target . object -> getopened() && p_target . object -> getid())
	{
		ctxt . LegacyThrow(EE_CHUNK_NOTOPEN);
		return;
	}
    
    OXTButton *bptr = static_cast<OXTButton *>(p_target . object);
    
    if (bptr -> getentry() != nil)
    {
        p_target . object = bptr -> getentry();
        OXTInterfaceExecSelectAllTextOfField(ctxt, p_target);
    }
    else if (!OXTStringIsEmpty(bptr -> getmenustring()))
        bptr -> setmenuhistory(1);
}

void OXTInterfaceExecSelectTextOfField(OXTExecContext& ctxt, Preposition_type p_type, OXTObjectChunkPtr p_target)
{
	if (!p_target . object -> getopened() && p_target . object -> getid())
	{
		ctxt . LegacyThrow(EE_CHUNK_NOTOPEN);
		return;
	}

	uindex_t t_start, t_finish;
	t_start = p_target . mark . start;
	t_finish = p_target . mark . finish;
	switch(p_type)
	{
	case PT_AT:
		break;
	case PT_BEFORE:
		t_finish = t_start;
		break;
	case PT_AFTER:
		t_start = t_finish;
		break;
	default:
		OXTUnreachable();
		break;
	}
    
	static_cast<OXTField *>(p_target . object) -> seltext(t_start, t_finish, True);
}

//////////

void OXTInterfaceExecSelectTextOfButton(OXTExecContext& ctxt, Preposition_type p_type, OXTObjectChunkPtr p_target)
{
	// Handle the option menu case

	if (!p_target . object -> getopened() && p_target . object -> getid())
	{
		ctxt . LegacyThrow(EE_CHUNK_NOTOPEN);
		return;
	}

	bool t_success;
	t_success = true;
	
	OXTAutoStringRef t_text;
	if (t_success)
	{
		p_target . object -> getstringprop(ctxt, p_target . part_id, P_TEXT, False, &t_text);
		t_success = !ctxt . HasError();
	}
		
	if (t_success)
	{
		uindex_t t_lines;
		t_lines = OXTStringCountChar(*t_text, OXTRangeMake(0, p_target . mark . start), '\n', kOXTStringOptionCompareExact);
		
		static_cast<OXTButton *>(p_target . object) -> setmenuhistory(t_lines + 1);
	}
	
	if (t_success)
		return;
		
	ctxt . Throw();
}

//////////

static void OXTInterfaceExecSelectObject(OXTExecContext& ctxt, OXTObjectPtr p_object, bool p_first)
{
	if (!p_object . object -> getopened() && p_object . object -> getid())
	{
		ctxt . LegacyThrow(EE_CHUNK_NOTOPEN);
		return;
	}

	if (p_first)
		OXTSelectedObjectsReplace(p_object . object);
	else
		OXTSelectedObjectsAdd(p_object . object);
}

void OXTInterfaceExecSelectObjects(OXTExecContext& ctxt, OXTObjectPtr *p_objects, uindex_t p_object_count)
{
	// OXT-Beyond: a handler of selectedObjectChanged can delete those that come
	// after the one that it is about. A deleted object is not open.
	std::vector<OXTObjectHandle> t_there;
	for(uindex_t i = 0; i < p_object_count; i++)
		t_there . emplace_back(p_objects[i] . object);

	for(uindex_t i = 0; i < p_object_count; i++)
		if (ctxt . EnsureObjectIsThere(t_there[i], EE_CHUNK_NOTOPEN))
			OXTInterfaceExecSelectObject(ctxt, p_objects[i], i == 0);
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceExecStartEditingGroup(OXTExecContext& ctxt, OXTGroup *p_target)
{
	if (p_target->getstack()->islocked())
	{
		ctxt . LegacyThrow(EE_START_LOCKED);
		return;
	}
	p_target->getstack()->startedit(p_target);
}

void OXTInterfaceExecStopEditingDefaultStack(OXTExecContext& ctxt)
{
	OXTDefaultStackGet()->stopedit();
}

void OXTInterfaceExecStopEditingGroup(OXTExecContext& ctxt, OXTGroup *p_target)
{
	p_target->getstack()->stopedit();
}
void OXTInterfaceExecStopMovingObject(OXTExecContext& ctxt, OXTObject *p_target)
{
	OXTscreen->stopmove(p_target, False);
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceExecCloseStack(OXTExecContext& ctxt, OXTStack *p_target)
{						
	p_target->close();		
	p_target->checkdestroy();
}

void OXTInterfaceExecCloseDefaultStack(OXTExecContext& ctxt)
{
	OXTInterfaceExecCloseStack(ctxt, OXTDefaultStackGet());
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceExecSaveStack(OXTExecContext& ctxt, OXTStack *p_target)
{
	OXTInterfaceExecSaveStackAs(ctxt, p_target, kOXTEmptyString);
}

void
OXTInterfaceExecSaveStackWithVersion(OXTExecContext & ctxt,
                                    OXTStack *p_target,
                                    OXTStringRef p_version)
{
	OXTInterfaceExecSaveStackAsWithVersion(ctxt, p_target, kOXTEmptyString, p_version);
}

void
OXTInterfaceExecSaveStackWithNewestVersion(OXTExecContext & ctxt,
                                          OXTStack *p_target)
{
	OXTInterfaceExecSaveStackAsWithNewestVersion(ctxt, p_target, kOXTEmptyString);
}

void OXTInterfaceExecSaveStackAs(OXTExecContext& ctxt, OXTStack *p_target, OXTStringRef p_new_filename)
{
	ctxt . SetTheResultToEmpty();
	if (!ctxt . EnsureDiskAccessIsAllowed())
		return;
	
	p_target -> saveas(p_new_filename, OXTInterfaceFormatSettings() . stack_file_version);
}

void
OXTInterfaceExecSaveStackAsWithVersion(OXTExecContext & ctxt,
                                      OXTStack *p_target,
                                      OXTStringRef p_new_filename,
                                      OXTStringRef p_version)
{
	ctxt.SetTheResultToEmpty();
	if (!ctxt.EnsureDiskAccessIsAllowed())
		return;

	OXTInterfaceStackFileVersion t_version;
	OXTInterfaceStackFileVersionParse(ctxt, p_version, t_version);
	if (ctxt.HasError())
		return;

	p_target->saveas(p_new_filename, t_version.version);
}

void
OXTInterfaceExecSaveStackAsWithNewestVersion(OXTExecContext & ctxt,
                                            OXTStack * p_target,
                                            OXTStringRef p_new_filename)
{
	ctxt.SetTheResultToEmpty();
	if (!ctxt.EnsureDiskAccessIsAllowed())
		return;

	p_target->saveas(p_new_filename);
}

////////////////////////////////////////////////////////////////////////////////
void OXTInterfaceExecMoveObject(OXTExecContext& ctxt, OXTObject *p_target, OXTPoint *p_motion, uindex_t p_motion_count, double p_duration, int p_units, bool p_wait, bool p_dispatch)
{
	if (p_motion_count < 2)
		return;

	switch (p_units)
	{
	case F_MILLISECS:
		p_duration /= 1000.0;
		break;
	case F_TICKS:
		p_duration /= 60.0;
		break;
	default:
		break;
	}

	OXTPoint *t_motion = new (nothrow) OXTPoint[p_motion_count];
	if (t_motion == nullptr)
	{
		OXTErrorThrowOutOfMemory();
		ctxt . Throw();
		return;
	}
	for (uindex_t i = 0; i < p_motion_count; i++)
		t_motion[i] = p_motion[i];

	OXTscreen -> addmove(p_target, t_motion, p_motion_count, p_duration, p_wait);
	if (p_wait)
	{
		if (OXTscreen->wait(p_duration, p_dispatch, False))
		{
			ctxt . LegacyThrow(EE_MOVE_ABORT);
			return;
		}
		OXTscreen->stopmove(p_target, True);
	}
}

void OXTInterfaceExecMoveObjectBetween(OXTExecContext& ctxt, OXTObject *p_target, OXTPoint p_from, OXTPoint p_to, double p_duration, int p_units, bool p_wait, bool p_dispatch)
{
	OXTPoint t_motion[2];
	t_motion[0] = p_from;
	t_motion[1] = p_to;
	OXTInterfaceExecMoveObject(ctxt, p_target, t_motion, 2, p_duration, p_units, p_wait, p_dispatch);
}

void OXTInterfaceExecMoveObjectAlong(OXTExecContext& ctxt, OXTObject *p_target, OXTPoint *p_motion, uindex_t p_motion_count, bool p_is_relative, double p_duration, int p_units, bool p_wait, bool p_dispatch)
{
	if (p_motion_count == 1)
	{		
		OXTRectangle trect = p_target->getrect();
		OXTPoint t_objloc;
		t_objloc.x = trect.x + (trect.width >> 1);
		t_objloc.y = trect.y + (trect.height >> 1);
		if (p_is_relative)
		{
			p_motion->x += t_objloc.x;
			p_motion->y += t_objloc.y;
		}
		OXTInterfaceExecMoveObjectBetween(ctxt, p_target, t_objloc, *p_motion, p_duration, p_units, p_wait, p_dispatch);
	}
	else
		OXTInterfaceExecMoveObject(ctxt, p_target, p_motion, p_motion_count, p_duration, p_units, p_wait, p_dispatch);
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceExecHideGroups(OXTExecContext& ctxt)
{
	OXTInterfaceChangeUnderlineLinks(false);
	// OXT-Beyond: and HyperCard's grouped text (OXTBlock::draw)
	OXTInterfaceChangeUnderlineHyperTalkGroups(false);
	
	// MW-2011-08-17: [[ Redraw ]] We've changed a global property that could
	//   affect the display of all stacks.
	OXTRedrawDirtyScreen();
}

void OXTInterfaceExecHideObject(OXTExecContext& ctxt, OXTObjectPtr p_target)
{
	p_target . object -> setboolprop(ctxt, 0, P_VISIBLE, False, false);
}

void OXTInterfaceExecHideObjectWithEffect(OXTExecContext& ctxt, OXTObjectPtr p_target, OXTVisualEffect *p_effect)
{
	// MW-2011-09-13: [[ Effects ]] Only apply the effect if the screen is not
	//   locked.
	if (OXTRedrawIsScreenLocked())
		OXTInterfaceExecHideObject(ctxt, p_target);
	else
	{
        // OXT-Beyond: (a function that says which effect can delete the object)
        OXTObjectHandle t_there(p_target . object);
        p_effect->exec_ctxt(ctxt);
		if (ctxt . GetExecStat() != ES_NORMAL)
		{
			ctxt . LegacyThrow(EE_HIDE_BADEFFECT);
			return;
		}
		if (!ctxt . EnsureObjectIsThere(t_there, EE_HIDE_NOOBJ))
			return;
		// MW-2010-04-26: [[ Bug 8661 ]] Make sure we use the effective rect for
		//   effectarea computation.
		OXTRectangle t_rect;
		if (p_target . object -> gettype() >= CT_GROUP)
			t_rect = static_cast<OXTControl *>(p_target . object) -> geteffectiverect();
		else
			t_rect = p_target . object -> getrect();
		
		// MW-2011-09-13: [[ Effects ]] Cache the rect we want to play the effect
		//   in.
		p_target . object -> getstack() -> snapshotwindow(t_rect);
		
		// MW-2011-11-15: [[ Bug 9846 ]] Lock the screen to prevent the snapshot
		//   being dumped inadvertantly.
		OXTRedrawLockScreen();
		
		// MW-2011-11-15: [[ Bug 9846 ]] Make sure we use the same mechanism to
		//   set visibility as the non-effect case.
		p_target . object -> setboolprop(ctxt, 0, P_VISIBLE, False, false);
		
		OXTRedrawUnlockScreen();
		
		// Run the effect - this will use the previously cached image.
		Boolean abort = False;
		p_target . object -> getstack() -> effectrect(t_rect, abort);
		
		if (abort)
			ctxt . LegacyThrow(EE_HANDLER_ABORT);
	}
}

void OXTInterfaceExecHideMenuBar(OXTExecContext& ctxt)
{
	OXTscreen->hidemenu();
}

void OXTInterfaceExecHideTaskBar(OXTExecContext& ctxt)
{
	OXTscreen->hidetaskbar();
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceExecShowGroups(OXTExecContext& ctxt)
{
	OXTInterfaceChangeUnderlineLinks(true);
	// OXT-Beyond: and HyperCard's grouped text (OXTBlock::draw)
	OXTInterfaceChangeUnderlineHyperTalkGroups(true);

	// MW-2011-08-17: [[ Redraw ]] We've changed a global property that could
	//   affect the display of all stacks.
	OXTRedrawDirtyScreen();
}

void OXTInterfaceExecShowAllCards(OXTExecContext& ctxt)
{
	uint2 t_count;
	OXTDefaultStackGet()->count(CT_CARD, CT_UNDEFINED, NULL, t_count);
	OXTDefaultStackGet()->flip(t_count);
}

void OXTInterfaceExecShowMarkedCards(OXTExecContext& ctxt)
{
	uint2 t_count;
	OXTDefaultStackGet()->setmark();
	OXTDefaultStackGet()->count(CT_CARD, CT_UNDEFINED, NULL, t_count);
	OXTDefaultStackGet()->flip(t_count);
	OXTDefaultStackGet()->clearmark();
}

void OXTInterfaceExecShowCards(OXTExecContext& ctxt, uint2 p_count)
{
	OXTDefaultStackGet()->flip(p_count);
}

void OXTInterfaceExecShowObject(OXTExecContext& ctxt, OXTObjectPtr p_target, OXTPoint *p_at)
{
	if (p_at != nil)
		p_target.object->setpointprop(ctxt, p_target.part_id, P_LOCATION, False, *p_at);

	if (!ctxt.HasError())
	{
		p_target.object->setboolprop(ctxt, p_target.part_id, P_VISIBLE, False, kOXTTrue);
        ctxt . IgnoreLastError();
		return;
	}
	
	ctxt.Throw();
}

void OXTInterfaceExecShowObjectWithEffect(OXTExecContext& ctxt, OXTObjectPtr p_target, OXTPoint *p_at, OXTVisualEffect *p_effect)
{
	if (OXTRedrawIsScreenLocked())
	{
		OXTInterfaceExecShowObject(ctxt, p_target, p_at);
		return;
	}

	if (p_at != nil)
		p_target.object->setpointprop(ctxt, p_target.part_id, P_LOCATION, False, *p_at);
		
	if (ctxt.HasError())
		return;

    OXTObjectHandle t_there(p_target . object);
    p_effect->exec_ctxt(ctxt);
	if (ctxt . GetExecStat() != ES_NORMAL)
	{
		ctxt . LegacyThrow(EE_SHOW_BADEFFECT);
		return;
	}
	if (!ctxt . EnsureObjectIsThere(t_there, EE_SHOW_NOOBJ))
		return;

	// MW-2010-04-26: [[ Bug 8661 ]] Make sure we use the effective rect for
	//   effectarea computation.
	OXTRectangle t_rect;
	if (p_target . object -> gettype() >= CT_GROUP)
		t_rect = static_cast<OXTControl *>(p_target . object) -> geteffectiverect();
	else
		t_rect = p_target . object -> getrect();
	
	// MW-2011-09-13: [[ Effects ]] Cache the rect we want to play the effect
	//   in.
	p_target . object -> getstack() -> snapshotwindow(t_rect);
	
	// MW-2011-11-15: [[ Bug 9846 ]] Lock the screen to prevent the snapshot
	//   being dumped inadvertantly.
	OXTRedrawLockScreen();
	
	// MW-2011-11-15: [[ Bug 9846 ]] Make sure we use the same mechanism to
	//   set visibility as the non-effect case.
	p_target . object->setsprop(P_VISIBLE, kOXTTrueString);
	
	OXTRedrawUnlockScreen();
	
	// Run the effect - this will use the previously cached image.
	Boolean abort = False;
	p_target . object->getstack()->effectrect(t_rect, abort);
	
	if (abort)
		ctxt . LegacyThrow(EE_HANDLER_ABORT);
}

void OXTInterfaceExecShowMenuBar(OXTExecContext& ctxt)
{
	OXTscreen->showmenu();
}

void OXTInterfaceExecShowTaskBar(OXTExecContext& ctxt)
{
	OXTscreen->showtaskbar();
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceExecPopupWidget(OXTExecContext &ctxt, OXTNameRef p_kind, OXTPoint *p_at, OXTArrayRef p_properties)
{
	extern bool OXTWidgetPopupAtLocationWithProperties(OXTNameRef p_kind, const OXTPoint &p_at, OXTArrayRef p_properties, OXTValueRef &r_result);
	
	OXTPoint t_at;
	if (p_at != nil)
    {
        if (!OXTMessagePathGetTarget())
        {
            ctxt . LegacyThrow(EE_SUBWINDOW_NOSTACK);
            return;
        }
        
		t_at = OXTMessagePathGetTarget()->getstack()->stacktogloballoc(*p_at);
    }
	else
    {
        if (OXTInputGetMouseStack() == nil)
        {
            ctxt . LegacyThrow(EE_SUBWINDOW_NOSTACK);
            return;
        }
        
		t_at = OXTInputGetMouseStack()->stacktogloballoc(OXTPointMake(OXTInputGetMouseX(), OXTInputGetMouseY()));
    }
	
	OXTAutoValueRef t_result;
	if (!OXTWidgetPopupAtLocationWithProperties(p_kind, t_at, p_properties, &t_result) || OXTValueIsEmpty(*t_result))
	{
		if (OXTErrorIsPending())
			OXTExtensionCatchError(ctxt);
		
		ctxt.SetTheResultToCString(OXTcancelstring);
		ctxt.SetItToEmpty();
	}
	else
	{
		ctxt.SetTheResultToEmpty();
		ctxt.SetItToValue(*t_result);
	}
}

void OXTInterfaceExecSubwindow(OXTExecContext& ctxt, OXTStack *p_target, OXTStack *p_parent, OXTRectangle p_rect, int p_at, int p_aligned, int p_mode)
{
	if (p_mode != WM_PULLDOWN && p_mode != WM_POPUP && p_mode != WM_OPTION)
    	OXTU_watchcursor(ctxt . GetObject()->getstack(), False);
        
	// MW-2007-05-01: Reverting this as it causes problems :o(
	//stackptr -> setflag(True, F_VISIBLE);
    OXTDefaultStackBefore t_default_before;
	OXTDebuggerPause t_pause;
	if (p_mode >= WM_MODELESS)
		OXTRedrawForceUnlockScreen();
    
	OXTScriptContextsEntry t_entry(ctxt);
    
	if (p_target->openrect(p_rect, (Window_mode)p_mode, p_parent, (Window_position)p_at, (Object_pos)p_aligned) != ES_NORMAL)
    {
        ctxt.Throw();
    }

	if (OXTCursorsIsWatch())
	{
		OXTCursorsSetWatch(false);
		p_target->resetcursor(True);
		if (OXTInputGetMouseStack() != nil && OXTInputGetMouseStack() != p_target)
			OXTInputGetMouseStack()->resetcursor(True);
	}
    
	t_pause.End();
    
	if (p_mode > WM_TOP_LEVEL)
		t_default_before.giveback();
}

void OXTInterfaceExecDrawerOrSheetStack(OXTExecContext& ctxt, OXTStack *p_target, OXTNameRef p_parent_name, bool p_parent_is_thisstack, int p_at, int p_aligned, int p_mode)
{
	OXTAssert(p_target != nil);

	OXTStack *parentptr;
    parentptr = nil;
    
    if (p_parent_name != nil)
    {
        parentptr = ctxt . GetObject()->getstack()->findstackname(p_parent_name);
        if (parentptr == nil)
        {
            ctxt . LegacyThrow(EE_SUBWINDOW_BADEXP);
            return;
        }
    }
	if (p_parent_is_thisstack)
		parentptr = OXTDefaultStackGet();
	if (parentptr == p_target)
		parentptr = nil;

	if (parentptr != nil)
	{
		if (!parentptr->getopened())
		{
			ctxt . LegacyThrow(EE_SUBWINDOW_BADEXP);
			return;
		}
		else
            // AL-2014-11-24: [[ Bug 14076 ]] Don't override window mode with WM_DRAWER
			OXTInterfaceExecSubwindow(ctxt, p_target, parentptr, parentptr->getrect(), p_at, p_aligned, p_mode);
	}
	else if (OXTDefaultStackGet()->getopened() || OXTTopStackGet() == nil)
		OXTInterfaceExecSubwindow(ctxt, p_target, OXTDefaultStackGet(), OXTDefaultStackGet()->getrect(), p_at, p_aligned, p_mode);
	else
		OXTInterfaceExecSubwindow(ctxt, p_target, OXTTopStackGet(), OXTTopStackGet()->getrect(), p_at, p_aligned, p_mode);
}

void OXTInterfaceExecDrawerOrSheetStackByName(OXTExecContext& ctxt, OXTNameRef p_name, OXTNameRef p_parent_name, bool p_parent_is_thisstack, int p_at, int p_aligned, int p_mode)
{
	OXTStack *sptr;
	sptr = ctxt . GetObject()->getstack()->findstackname(p_name);

	if (sptr == nil)
	{
		if (OXTScriptResultIsClear())
			ctxt. SetTheResultToStaticCString("can't find stack");
		return;
	}
	
	OXTInterfaceExecDrawerOrSheetStack(ctxt, sptr, p_parent_name, p_parent_is_thisstack, p_at, p_aligned, p_mode);
}

void OXTInterfaceExecDrawerStack(OXTExecContext& ctxt, OXTStack *p_target, OXTNameRef p_parent_name, bool p_parent_is_thisstack, int p_at, int p_aligned)
{	
	OXTInterfaceExecDrawerOrSheetStack(ctxt, p_target, p_parent_name, p_parent_is_thisstack, p_at, p_aligned, WM_DRAWER);
}

void OXTInterfaceExecDrawerStackByName(OXTExecContext& ctxt, OXTNameRef p_name, OXTNameRef p_parent_name, bool p_parent_is_thisstack, int p_at, int p_aligned)
{	
	OXTInterfaceExecDrawerOrSheetStackByName(ctxt, p_name, p_parent_name, p_parent_is_thisstack, p_at, p_aligned, WM_DRAWER);
}

void OXTInterfaceExecSheetStack(OXTExecContext& ctxt, OXTStack *p_target, OXTNameRef p_parent_name, bool p_parent_is_thisstack)
{
	OXTInterfaceExecDrawerOrSheetStack(ctxt, p_target, p_parent_name, p_parent_is_thisstack, WP_DEFAULT, OP_CENTER, WM_SHEET);
}

void OXTInterfaceExecSheetStackByName(OXTExecContext& ctxt, OXTNameRef p_name, OXTNameRef p_parent_name, bool p_parent_is_thisstack)
{
	OXTInterfaceExecDrawerOrSheetStackByName(ctxt, p_name, p_parent_name, p_parent_is_thisstack, WP_DEFAULT, OP_CENTER, WM_SHEET);
}

static OXTStack* open_stack_relative_to(OXTStack *p_target)
{
    if (OXTDefaultStackGet()->getopened() && OXTDefaultStackGet()->isvisible())
        return OXTDefaultStackGet();
    else if (OXTTopStackGet() != nil && OXTTopStackGet()->isvisible())
        return OXTTopStackGet();
    else
        return p_target;
}

void OXTInterfaceExecOpenStack(OXTExecContext& ctxt, OXTStack *p_target, int p_mode)
{
    OXTStack* t_stack = open_stack_relative_to(p_target);
    OXTInterfaceExecSubwindow(ctxt, p_target, nil, t_stack->getrect(), WP_DEFAULT, OP_NONE, p_mode);
}

void OXTInterfaceExecOpenStackByName(OXTExecContext& ctxt, OXTNameRef p_name, int p_mode)
{
	OXTStack *sptr;
	sptr = ctxt . GetObject()->getstack()->findstackname(p_name);

	if (sptr == nil)
	{
		if (OXTScriptResultIsClear())
			ctxt. SetTheResultToStaticCString("can't find stack");
		return;
	}
	
	OXTInterfaceExecOpenStack(ctxt, sptr, p_mode);
}

void OXTInterfaceExecPopupStack(OXTExecContext& ctxt, OXTStack *p_target, OXTPoint *p_at, int p_mode)
{
    if (!OXTMessagePathGetTarget())
    {
        ctxt . LegacyThrow(EE_NOTARGET);
        return;
    }

	// MW-2007-04-10: [[ Bug 4260 ]] We shouldn't attempt to attach a menu to a control that is descendent of itself
	if (OXTMessagePathGetTarget() -> getstack() == p_target)
	{
		ctxt . LegacyThrow(EE_SUBWINDOW_BADEXP);
		return;
	}

	if (OXTAttachedMenuOpen(OXTMessagePathGetTarget(), p_target))
	{
		if (p_mode == WM_POPUP && p_at != nil)
		{
			// OXT-Beyond: with the mouse over none of the program's stacks
			// the point is one of the stack whose object opens the menu, as
			// it is for "popup button". The menu came at the mouse
			if (OXTInputGetMouseStack() == nil && OXTMessagePathGetTarget() -> getstack() -> getw() != nil)
				OXTInputSetMouseStack(OXTMessagePathGetTarget() -> getstack());
			OXTInputSetMouseLoc(p_at -> x, p_at -> y);
		}
		OXTRectangle t_rect;
		t_rect = OXTU_recttoroot(OXTMessagePathGetTarget() -> getstack(), OXTMessagePathGetTarget() -> getrect());
		OXTInterfaceExecSubwindow(ctxt, p_target, nil, t_rect, WP_DEFAULT, OP_NONE, p_mode);
		if (!OXTEngineAreScriptsAborted())
			return;

		ctxt . Throw();	
	}
}

void OXTInterfaceExecPopupStackByName(OXTExecContext& ctxt, OXTNameRef p_name, OXTPoint *p_at, int p_mode)
{
	OXTStack *sptr;
	sptr = ctxt . GetObject()->getstack()->findstackname(p_name);

	if (sptr == nil)
	{
		if (OXTScriptResultIsClear())
			ctxt. SetTheResultToStaticCString("can't find stack");
		return;
	}
	
	OXTInterfaceExecPopupStack(ctxt, sptr, p_at, p_mode);
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceExecCreateStack(OXTExecContext& ctxt, OXTObject *p_object, OXTStringRef p_new_name, bool p_force_invisible, bool p_with_group)
{
	OXTDefaultStackBefore t_default_before;
	Boolean wasvisible = OXTTemplatesGetStack()->isvisible();

	/* Check that a specified parent stack has a usable name before
	 * doing anything with side-effects. */
	OXTAutoValueRef t_object_name;
	if (!p_with_group && p_object != nil)
	{
		if (!p_object->names(P_NAME, &t_object_name))
		{
			ctxt.Throw();
			return;
		}
	}

	if (p_with_group && !p_object->hasroomforcopy())
	{
		ctxt.Throw();
		return;
	}

	if (p_force_invisible)
		OXTTemplatesGetStack()->setflag(!p_force_invisible, F_VISIBLE);

	// A handler of newStack, or of what comes when it opens, may delete the group
	OXTObjectKeeper t_keeper(p_object, OXTObjectKeeper::kIsFreed);

	OXTStack *t_stack = OXTTemplatesGetStack()->clone();
	if (!t_stack->isdeleted())
		OXTDefaultStackSet(t_stack);
	t_stack->open();

	bool t_has_what_it_needs;
	t_has_what_it_needs = true;

	// (The stack may be deleted by then, too)
	if (t_stack->isdeleted())
		p_new_name = nil;
	else if (p_with_group && p_object->isdeleted())
		t_has_what_it_needs = false;
	else if (p_with_group)
	{
		OXTGroup *t_group = (OXTGroup *)p_object;
		t_stack->setrect(t_group->getstack()->getrect());
		t_group = (OXTGroup *)t_group->clone(False, OP_NONE, false);
		t_group->setparent(t_stack);
		t_group->resetfontindex(p_object->getstack());
		t_group->attach(OP_NONE, false);
	}
	else if (p_object != nil)
	{
		t_stack->setvariantprop(ctxt, 0, P_MAIN_STACK, False, *t_object_name);
		t_has_what_it_needs = !ctxt . HasError();
	}

	if (!t_has_what_it_needs)
	{
		OXTTemplatesGetStack()->setflag(wasvisible, F_VISIBLE);
		t_default_before.giveback();

		// (A handler of what comes when it closes may delete it)
		t_stack->close();
		if (!t_stack->isdeleted())
		{
			OXTMessagesLocked t_locked;
			if (t_stack->del(false))
				t_stack->scheduledelete();
		}

		ctxt . LegacyThrow(EE_CREATE_BADBGORCARD);
		return;
	}

	OXTTemplatesGetStack()->setflag(wasvisible, F_VISIBLE);
	OXTObject *t_object = t_stack;
    
    t_default_before.giveback();
	
	if (p_new_name != nil)
		t_object->setstringprop(ctxt, 0, P_NAME, False, p_new_name);
	
	OXTAutoValueRef t_id;
	t_object->names(P_LONG_ID, &t_id);
	ctxt . SetItToValue(*t_id);
}

void OXTInterfaceExecCreateScriptOnlyStack(OXTExecContext& ctxt, OXTStringRef p_new_name)
{
    OXTStack *t_new_stack;
    OXTStackSecurityCreateStack(t_new_stack);
    OXTdispatcher -> appendstack(t_new_stack);
    t_new_stack -> setparent(OXTdispatcher -> gethome());
    t_new_stack -> message(OXTM_new_stack);

    // (A handler of newStack may have deleted it)
    if (!t_new_stack -> isdeleted())
    {
        t_new_stack -> setflag(False, F_VISIBLE);
        t_new_stack -> setasscriptonly(kOXTEmptyString);
        
        if (p_new_name != nil)
            t_new_stack -> setstringprop(ctxt, 0, P_NAME, False, p_new_name);
        
        // PM-2015-10-26: [[ Bug 16283 ]] Automatically update project browser to show newly created script only stacks
        t_new_stack -> open();
    }
    
    OXTAutoValueRef t_id;
	t_new_stack -> names(P_LONG_ID, &t_id);
	ctxt . SetItToValue(*t_id);
}

void OXTInterfaceExecCreateStack(OXTExecContext& ctxt, OXTStack *p_owner, OXTStringRef p_new_name, bool p_force_invisible)
{
	OXTInterfaceExecCreateStack(ctxt, p_owner, p_new_name, p_force_invisible, false);
}

void OXTInterfaceExecCreateStackWithGroup(OXTExecContext& ctxt, OXTGroup *p_group_to_copy, OXTStringRef p_new_name, bool p_force_invisible)
{
	OXTInterfaceExecCreateStack(ctxt, p_group_to_copy, p_new_name, p_force_invisible, true);
}


void OXTInterfaceExecCreateCard(OXTExecContext& ctxt, OXTStringRef p_new_name, OXTStack *p_parent, bool p_force_invisible)
{
    if (p_parent == nullptr)
    {
        p_parent = OXTDefaultStackGet();
    }
    
    if (p_parent->islocked())
    {
    		ctxt . LegacyThrow(EE_CREATE_LOCKED);
    		return;
    }
    
    p_parent->leaveedit();
    OXTObject *t_object = OXTTemplatesGetCard()->clone(True, False,p_parent);
    
    if (p_new_name != nil)
    {
     	t_object->setstringprop(ctxt, 0, P_NAME, False, p_new_name);
    }
    
    OXTAutoValueRef t_id;
    t_object->names(P_LONG_ID, &t_id);
    ctxt . SetItToValue(*t_id);
}

OXTControl* OXTInterfaceExecCreateControlGetObject(OXTExecContext& ctxt, int p_type, OXTObject *&r_parent)
{
	switch (p_type)
	{
	case CT_BACKGROUND:
	case CT_GROUP:
		return OXTTemplatesGetGroup();
	case CT_BUTTON:
		return OXTTemplatesGetButton();
	case CT_MENU:
		r_parent = OXTMenusGetMenubarInUse();
		return OXTTemplatesGetButton();
	case CT_SCROLLBAR:
		return OXTTemplatesGetScrollbar();
	case CT_PLAYER:
		return OXTTemplatesGetPlayer();
	case CT_IMAGE:
		return OXTTemplatesGetImage();
	case CT_GRAPHIC:
		return OXTTemplatesGetGraphic();
	case CT_EPS:
		return OXTTemplatesGetEPS();
	case CT_FIELD:
		return OXTTemplatesGetField();
	default:
		return NULL;
	}
}

void OXTInterfaceExecCreateControl(OXTExecContext& ctxt, OXTStringRef p_new_name, int p_type, OXTObject *p_container, bool p_force_invisible)
{
    
    OXTStack *t_current_stack = p_container == nullptr ? OXTDefaultStackGet() : p_container->getstack();
    
    if (t_current_stack->islocked())
	{
		ctxt . LegacyThrow(EE_CREATE_LOCKED);
		return;
	}

	OXTControl *t_control = OXTInterfaceExecCreateControlGetObject(ctxt, p_type, p_container);
	if (t_control == NULL)
		return;

	// create group in the templateGroup: it cannot hold itself
	if (t_control == p_container)
	{
		ctxt . LegacyThrow(EE_CREATE_BADBGORCARD);
		return;
	}

	Boolean wasvisible = t_control->isvisible();
	if (p_force_invisible)
		t_control->setflag(!p_force_invisible, F_VISIBLE);
	t_control->setparent(p_container);
	OXTObject *t_object = t_control->clone(True, OP_CENTER, false);
	if (t_control == OXTInterfaceExecCreateControlGetObject(ctxt, p_type, p_container))
	{ // handle case where template reset
		t_control->setparent(NULL);
		if (p_force_invisible)
			t_control->setflag(wasvisible, F_VISIBLE);
	}
	if (p_type == CT_MENU)
	{
		OXTButton *t_button = (OXTButton *)t_object;
		t_button->setupmenu();
	}

	if (p_new_name != nil)
		t_object->setstringprop(ctxt, 0, P_NAME, False, p_new_name);

    // AL-2015-06-30: [[ Bug 15556 ]] Ensure mouse focus is synced after creating object
    t_object -> sync_mfocus(false, true);
    
	OXTAutoValueRef t_id;
	t_object->names(P_LONG_ID, &t_id);
	ctxt . SetItToValue(*t_id);
}

void OXTInterfaceExecCreateWidget(OXTExecContext& ctxt, OXTStringRef p_new_name, OXTNameRef p_kind, OXTObject* p_container, bool p_force_invisible)
{
    
    OXTStack *t_current_stack = p_container == nullptr ? OXTDefaultStackGet() : p_container->getstack();
    
    if (t_current_stack->islocked())
    {
        ctxt . LegacyThrow(EE_CREATE_LOCKED);
        return;
    }
    
    OXTWidget* t_widget = new (nothrow) OXTWidget();
    if (t_widget == NULL)
        return;
    t_widget -> bind(p_kind, nil);
    if (p_force_invisible)
        t_widget->setflag(!p_force_invisible, F_VISIBLE);
    
    // AL-2015-05-21: [[ Bug 15405 ]] Honour specified parent container when creating widget
    if (p_container == nil)
        t_widget->setparent(OXTDefaultStackGet()->getcard());
    else
        t_widget -> setparent(p_container);
    
    t_widget->attach(OP_CENTER, false);
    
    if (p_new_name != nil)
        t_widget->setstringprop(ctxt, 0, P_NAME, False, p_new_name);
    
    // AL-2015-06-30: [[ Bug 15556 ]] Ensure mouse focus is synced after creating object
    t_widget -> sync_mfocus(false, true);
    
    OXTAutoValueRef t_id;
    t_widget->names(P_LONG_ID, &t_id);
    ctxt . SetItToValue(*t_id);
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceExecClone(OXTExecContext& ctxt, OXTObject *p_target, OXTStringRef p_new_name, bool p_force_invisible)
{
	// OXT-Beyond: it is asked for its name after the message newStack, whose handler may
	// have deleted it (or reset the templateStack). And the card that is there only while a
	// group is edited goes when that ends, and is copied all the same
	OXTObjectKeeper t_keeper(p_target);

	if (!p_target->hasroomforcopy())
	{
		ctxt . Throw();
		return;
	}

    OXTDefaultStackBefore t_default_before;
    
	OXTObject *t_object = nil;
	switch (p_target->gettype())
	{
	case CT_STACK:
		{
			OXTStack *t_stack = (OXTStack *)p_target;
			t_object = t_stack->clone();
			// (A handler of newStack may have deleted it)
			if (t_object->isdeleted())
				break;
			if (p_new_name == nil)
			{
				OXTAutoValueRef t_short_name;
				OXTAutoStringRef t_short_name_str;
				t_stack->names(P_SHORT_NAME, &t_short_name);
				OXTMust(ctxt.ConvertToString(*t_short_name, &t_short_name_str));
				OXTAutoStringRef t_new_name;
				OXTMust(OXTStringFormat(&t_new_name, "%s%@", OXTcopystring, *t_short_name_str));
				t_object->setstringprop(ctxt, 0, P_NAME, False, *t_new_name);
			}
			OXTDefaultStackSet((OXTStack *)t_object);

			// OK-2008-06-23: [[Bug 6590]]
			if (p_force_invisible)
				t_object->setflag(!p_force_invisible, F_VISIBLE);

			t_object->open();
		}
		break;
	case CT_CARD:
		// MW-2005-03-10: Fix issue with card cloning which meant it wasn't working...
		if ((p_target -> getstack() -> islocked() && OXTDefaultStackGet() == p_target -> getstack()) ||
		        (OXTDefaultStackGet() != p_target -> getstack() && OXTDefaultStackGet() -> islocked()))
		{
			ctxt . LegacyThrow(EE_CLONE_LOCKED);
			return;
		}
		else if (OXTDefaultStackGet() != p_target -> getstack() &&
		         (!p_target -> getstack() -> iskeyed() || !OXTDefaultStackGet() -> iskeyed()))
		{
			ctxt . LegacyThrow(EE_CLONE_CANTCLONE);
			return;
		}
		else
		{
			OXTCard *t_card = (OXTCard *)p_target;
			t_card->getstack()->leaveedit();
			// OXT-Beyond: (the clone goes to the default stack. Among the card that is there
			// while a group is edited it was lost, and its stack with it)
			OXTDefaultStackGet()->leaveedit();
			t_object = t_card->clone(True, True);
		}
		break;
	case CT_GROUP:
		// MW-2010-10-12: [[ Bug 8494 ]] Surely its just the group being edited that you
		//   don't want to clone... Indeed, it shouldn't even be possible to reference
		//   that group since it 'doesn't exist' in group editing mode.
		if (p_target->getstack()->isediting() && p_target->getstack()->getediting() == p_target)
		{
			t_object = nil;
			break;
		}
		[[fallthrough]];
	case CT_BUTTON:
	case CT_FIELD:
	case CT_IMAGE:
	case CT_SCROLLBAR:
	case CT_PLAYER:
	case CT_GRAPHIC:
	case CT_EPS:
	case CT_COLOR_PALETTE:
	case CT_MAGNIFY:
    case CT_WIDGET:
		if (p_target -> getstack() -> islocked())
		{
			ctxt . LegacyThrow(EE_CLONE_LOCKED);
			return;
		}
		else
		{
			OXTControl *coptr = (OXTControl *)p_target;
			t_object = coptr -> clone(True, OP_OFFSET, p_force_invisible);
		}
		break;
	default:
		break;
	}

	if (t_object == nil)
	{
		ctxt . LegacyThrow(EE_CLONE_CANTCLONE);
		return;
	}

	if (p_new_name != nil && !t_object->isdeleted())
		t_object->setstringprop(ctxt, 0, P_NAME, False, p_new_name);
	
	OXTAutoValueRef t_id;
	t_object->names(P_LONG_ID, &t_id);
	ctxt . SetItToValue(*t_id);

    t_default_before.giveback();
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceExecPutIntoField(OXTExecContext& ctxt, OXTStringRef p_string, int p_where, OXTObjectChunkPtr p_chunk)
{
	if (p_chunk . chunk == CT_UNDEFINED && p_where == PT_INTO)
	{
		p_chunk . object -> setstringprop(ctxt, p_chunk . part_id, P_TEXT, False, p_string);
        return;
	}
 
    // we have a field chunk
    OXTField *t_field;
    t_field = static_cast<OXTField *>(p_chunk . object);
    
    // If we forced new delimiters, then reset the text of the field
    // SN-2014-09-03: [[ Bug 13314 ]] OXTMarkedText::changed updated to store the number of chars appended
    // (A chunk that is not there, as the last item of a line that had to be added, is at the
    // start of the text. What is put into it goes there, and nothing is added)
    if (p_chunk . mark . changed != 0 && p_chunk . mark . start >= p_chunk . mark . changed)
    {
        findex_t t_added_start;
        t_added_start = p_chunk.mark.start - p_chunk.mark.changed;
        
        OXTAutoStringRef t_string;
        // SN-2015-05-05: [[ Bug 15315 ]] Changing the whole text of a field
        //  will delete all the settings of the field, so we only append the
        //  chars which were added (similar to OXTExecResolveCharsOfObject).
        // The insertion position of the added chunk delimiters is at
        // the position prior to the added chunk adjustment
        if (!OXTStringCopySubstring((OXTStringRef)p_chunk . mark . text,
                                   OXTRangeMake(t_added_start, p_chunk.mark.changed),
                                   &t_string) ||
            t_field -> settextindex(p_chunk .part_id, t_added_start,
                                    t_added_start, *t_string, False) != ES_NORMAL)
        {
            ctxt . Throw();
            return;
        }
    }
     
    integer_t t_start, t_finish;
    if (p_where == PT_INTO)
        t_start = p_chunk . mark . start, t_finish = p_chunk . mark . finish;
    else if (p_where == PT_AFTER)
        t_start = t_finish = p_chunk . mark . finish;
    else /* PT_BEFORE */
        t_start = t_finish = p_chunk . mark . start;
    
    // otherwise just alter the contents of the marked range
    if (t_field -> settextindex(p_chunk . part_id, t_start, t_finish, p_string, False) != ES_NORMAL)
    {
        ctxt . LegacyThrow(EE_CHUNK_CANTSETDEST);
        return;
    }
}

void OXTInterfaceExecPutUnicodeIntoField(OXTExecContext& ctxt, OXTDataRef p_data, int p_where, OXTObjectChunkPtr p_chunk)
{
	if (p_chunk . chunk == CT_UNDEFINED && p_where == PT_INTO)
	{
		p_chunk . object -> setdataprop(ctxt, p_chunk . part_id, P_UNICODE_TEXT, False, p_data);
	}
	else
	{
        OXTAutoStringRef t_string;
        if (OXTStringDecode(p_data, kOXTStringEncodingUTF16, false, &t_string))
        {
            OXTInterfaceExecPutIntoField(ctxt, *t_string, p_where, p_chunk);
            return;
        }
        
        ctxt.Throw();
   	}
}

void OXTInterfaceExecPutIntoObject(OXTExecContext& ctxt, OXTStringRef p_string, int p_where, OXTObjectChunkPtr p_chunk)
{
	if (p_where == PT_INTO && p_chunk . chunk == CT_UNDEFINED)
	{
		p_chunk . object -> setstringprop(ctxt, p_chunk . part_id, P_TEXT, False, p_string);
	}
	else
	{
		integer_t t_start, t_finish;
		if (p_where == PT_INTO)
			t_start = p_chunk . mark . start, t_finish = p_chunk . mark . finish;
		else if (p_where == PT_AFTER)
			t_start = t_finish = p_chunk . mark . finish;
		else /* PT_BEFORE */
			t_start = t_finish = p_chunk . mark . start;
		
        // AL-2014-09-10: [[ Bug 13388 ]] If the chunk type is undefined, we need to get the text of the object here.
        OXTAutoStringRef t_string, t_text;
        if (p_chunk . chunk == CT_UNDEFINED)
            p_chunk . object -> getstringprop(ctxt, p_chunk . part_id, P_TEXT, False, &t_text);
        else
            t_text = (OXTStringRef)p_chunk . mark . text;

        if (ctxt . HasError())
            return;
        
        if (!OXTStringMutableCopy(*t_text, &t_string) ||
            !OXTStringReplace(*t_string, OXTRangeMakeMinMax(t_start, t_finish), p_string))
        {
            ctxt . Throw();
            return;
        }
        
        p_chunk . object -> setstringprop(ctxt, p_chunk . part_id, P_TEXT, False, *t_string);
	}
}

void OXTInterfaceExecPutIntoObject(OXTExecContext& ctxt, OXTExecValue p_value, int p_where, OXTObjectChunkPtr p_chunk)
{
	if (p_where == PT_INTO && p_chunk . chunk == CT_UNDEFINED)
	{
		p_chunk . object -> setprop(ctxt, p_chunk . part_id, P_TEXT, nil, False, p_value);
	}
	else
	{
		integer_t t_start, t_finish;
		if (p_where == PT_INTO)
			t_start = p_chunk . mark . start, t_finish = p_chunk . mark . finish;
		else if (p_where == PT_AFTER)
			t_start = t_finish = p_chunk . mark . finish;
		else /* PT_BEFORE */
			t_start = t_finish = p_chunk . mark . start;
		

        // AL-2014-09-10: [[ Bug 13388 ]] If the chunk type is undefined, we need to get the text of the object here.
        OXTAutoStringRef t_string, t_text;
        if (p_chunk . chunk == CT_UNDEFINED)
            p_chunk . object -> getstringprop(ctxt, p_chunk . part_id, P_TEXT, False, &t_text);
        else
            t_text = (OXTStringRef)p_chunk . mark . text;
        
        if (ctxt . HasError())
            return;
        
        OXTAutoStringRef t_string_value;
        OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeStringRef, &(&t_string_value));
        
        if (ctxt . HasError())
            return;
        
        if (!OXTStringMutableCopy(*t_text, &t_string) ||
            !OXTStringReplace(*t_string, OXTRangeMakeMinMax(t_start, t_finish), *t_string_value))
        {
            ctxt . Throw();
            return;
        }
        
        p_chunk . object -> setstringprop(ctxt, p_chunk . part_id, P_TEXT, False, *t_string);
	}
    
    p_chunk.object->signallisteners(P_TEXT);
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceExecLockCursor(OXTExecContext& ctxt)
{
	OXTCursorsSetLocked(true);
}

void OXTInterfaceExecLockMenus(OXTExecContext& ctxt)
{
	OXTMenusSetLocked(true);
}

void OXTInterfaceExecLockMoves(OXTExecContext& ctxt)
{
	OXTscreen->setlockmoves(True);
}

void OXTInterfaceExecLockRecent(OXTExecContext& ctxt)
{
	OXTRecentCardsSetLocked(true);
}

void OXTInterfaceExecLockScreen(OXTExecContext& ctxt)
{
	// OXT-Beyond: the locked screen shows what the script did before, though
	// a Mac update after a statement may not have been due yet
	// (OXTRedrawIsScreenUpdateDue)
	OXTRedrawCatchUpScreen();
	OXTRedrawLockScreen();
}

void OXTInterfaceExecLockScreenForEffect(OXTExecContext& ctxt, OXTRectangle *p_region)
{
	// MW-2011-09-13: [[ Effects ]] If the screen is not locked capture a snapshot
	//   of the default stack.
	if (!OXTRedrawIsScreenLocked())
	{
		// MW-2011-09-24: [[ Effects ]] Process the 'rect' clause (if any).
		if (p_region == nil)
			OXTEffectsSetRect(OXTDefaultStackGet() -> getcurcard() -> getrect());
		else
            // AL-2014-03-27: [[ Bug 12038 ]] Actually set the effect rect.
			OXTEffectsSetRect(*p_region);
		
		OXTDefaultStackGet() -> snapshotwindow(OXTEffectsGetRect());
	}
	
	// OXT-Beyond: as for lock screen
	OXTRedrawCatchUpScreen();
	OXTRedrawLockScreen();
}

void OXTInterfaceExecUnlockCursor(OXTExecContext& ctxt)
{
	OXTCursorsSetLocked(false);
	OXTDefaultStackGet()->resetcursor(False);
}

void OXTInterfaceExecUnlockMenus(OXTExecContext& ctxt)
{
	OXTMenusSetLocked(false);
	OXTscreen->updatemenubar(True);
}

void OXTInterfaceExecUnlockMoves(OXTExecContext& ctxt)
{
	OXTscreen->setlockmoves(False);
}

void OXTInterfaceExecUnlockRecent(OXTExecContext& ctxt)
{
	OXTRecentCardsSetLocked(false);
}

void OXTInterfaceExecUnlockScreen(OXTExecContext& ctxt)
{
	OXTRedrawUnlockScreenWithEffects();
}

void OXTInterfaceExecUnlockScreenWithEffect(OXTExecContext& ctxt, OXTVisualEffect *p_effect)
{
	// MW-2011-08-18: [[ Redraw ]] Update to use redraw.
    p_effect -> exec_ctxt(ctxt);
	if (ctxt . GetExecStat() != ES_NORMAL)
	{
		ctxt . LegacyThrow(EE_UNLOCK_BADEFFECT);
		return;
	}
	
	OXTRedrawUnlockScreenWithEffects();
}

////////////////////////////////////////////////////////////////////////////////

static const char kOXTScreenNotAllowed[] = "screen not allowed";
static const char kOXTScreenNotAvailable[] = "screen not available";

// Has the result say what is missing in a picture of the screen. When nothing is, it stays what
// it was, as it always has, unless it says so of an earlier picture
static void OXTInterfaceTellOfSnapshot(OXTExecContext& ctxt, OXTSnapshotOutcome p_outcome)
{
	if (p_outcome == kOXTSnapshotOutcomeComplete)
	{
		OXTAutoValueRef t_result;
		if (OXTScriptResultCopy(&t_result) && OXTValueGetTypeCode(*t_result) == kOXTValueTypeCodeString &&
			(OXTStringIsEqualToCString((OXTStringRef)*t_result, kOXTScreenNotAllowed, kOXTStringOptionCompareExact) ||
			 OXTStringIsEqualToCString((OXTStringRef)*t_result, kOXTScreenNotAvailable, kOXTStringOptionCompareExact)))
			ctxt . SetTheResultToEmpty();
		return;
	}

	ctxt . SetTheResultToStaticCString(p_outcome == kOXTSnapshotOutcomeNotAllowed ? kOXTScreenNotAllowed : kOXTScreenNotAvailable);
}

void OXTInterfaceExecImportSnapshot(OXTExecContext& ctxt, OXTStringRef p_display, OXTRectangle *p_region, uint4 p_window, OXTPoint *p_size)
{
	if (!ctxt . EnsurePrivacyIsAllowed())
		return;

	if (OXTDefaultStackGet()->islocked())
	{
		ctxt . LegacyThrow(EE_IMPORT_LOCKED);
		return;
	}

	OXTRectangle t_rect;
	if (p_region == nil)
	{
		t_rect.x = t_rect.y = -32768;
		t_rect.width = t_rect.height = 0;
	}
	else	
		t_rect = *p_region;
    
	OXTImageBitmap *t_bitmap = nil;
	OXTSnapshotOutcome t_outcome;
	t_bitmap = OXTscreen->snapshotforscript(t_rect, p_window, p_display, p_size, t_outcome);
	
	if (t_bitmap != nil)
	{
        OXTImageBitmapCheckTransparency(t_bitmap);
        
		OXTImage *iptr = (OXTImage *)OXTTemplatesGetImage()->clone(False, OP_NONE, false);
        if (iptr != nil)
        {
            // IM-2013-08-01: [[ ResIndependence ]] pass image scale when setting bitmap
            // (There is no image without memory for its picture)
            if (!iptr->setbitmap(t_bitmap, 1.0f, true) && OXTNoMemoryIsWhy())
            {
                delete iptr;
                OXTImageFreeBitmap(t_bitmap);
                ctxt . LegacyThrow(EE_SNAPSHOT_FAILED);
                return;
            }
            iptr->attach(OP_CENTER, false);
            OXTAutoValueRef t_id;
            iptr -> names(P_LONG_ID, &t_id);
            ctxt . SetItToValue(*t_id);
        }
        
        OXTImageFreeBitmap(t_bitmap);

		// (Not before: the messages of the new image can change the result)
		OXTInterfaceTellOfSnapshot(ctxt, t_outcome);
    }
    else
    {
        ctxt . LegacyThrow(EE_SNAPSHOT_FAILED);
        return ;
    }
}
void OXTInterfaceExecImportSnapshotOfScreen(OXTExecContext& ctxt, OXTRectangle *p_region, OXTPoint *p_size)
{
	OXTInterfaceExecImportSnapshot(ctxt, nil, p_region, 0, p_size);
}

void OXTInterfaceExecImportSnapshotOfStack(OXTExecContext& ctxt, OXTStringRef p_stack, OXTStringRef p_display, OXTRectangle *p_region, OXTPoint *p_size)
{
	uint4 t_window;
	if (!OXTU_stoui4(p_stack, t_window))
		ctxt . LegacyThrow(EE_IMPORT_BADNAME);
	else
		OXTInterfaceExecImportSnapshot(ctxt, p_display, p_region, t_window, p_size);
}
void OXTInterfaceExecImportSnapshotOfObject(OXTExecContext& ctxt, OXTObject *p_target, OXTRectangle *p_region, bool p_with_effects, OXTPoint *p_at_size)
{
	if (OXTDefaultStackGet()->islocked())
	{	
		ctxt . LegacyThrow(EE_IMPORT_LOCKED);
		return;
	}
    
	OXTImageBitmap *t_bitmap = nil;
	bool t_failed = false;
	t_bitmap = p_target -> snapshot(p_region, p_at_size, 1.0f, p_with_effects, &t_failed);
	
	// OK-2007-04-24: If the import rect doesn't intersect with the object, OXTobject::snapshot
	// may return null. In this case, return an error.
	if (t_bitmap == nil)
	{
		ctxt . LegacyThrow(t_failed ? EE_SNAPSHOT_TOOBIG : EE_IMPORT_EMPTYRECT);
		return;
	}
	
    // MW-2013-05-20: [[ Bug 10897 ]] Object snapshot returns a premultipled
	//   bitmap, which needs to be processed before compression.
    
    OXTImageBitmapUnpremultiply(t_bitmap);
    OXTImageBitmapCheckTransparency(t_bitmap);
    
    OXTImage *iptr = (OXTImage *)OXTTemplatesGetImage()->clone(False, OP_NONE, false);
    
    if (iptr != nil)
    {
        // IM-2013-08-01: [[ ResIndependence ]] pass image scale when setting bitmap
        // (There is no image without memory for its picture)
        if (!iptr->setbitmap(t_bitmap, 1.0f, true) && OXTNoMemoryIsWhy())
        {
            delete iptr;
            OXTImageFreeBitmap(t_bitmap);
            ctxt . LegacyThrow(EE_SNAPSHOT_FAILED);
            return;
        }
        iptr->attach(OP_CENTER, false);
        OXTAutoValueRef t_id;
        iptr -> names(P_LONG_ID, &t_id);
        ctxt . SetItToValue(*t_id);
    }
    
    OXTImageFreeBitmap(t_bitmap);
}

void OXTInterfaceExecImportGetStream(OXTExecContext& ctxt, OXTStringRef p_filename, IO_handle &r_stream)
{
	if (!ctxt . EnsureDiskAccessIsAllowed())
		return;

	if (OXTDefaultStackGet()->islocked())
	{
		ctxt . LegacyThrow(EE_IMPORT_LOCKED);
		return;
	}

	r_stream = OXTS_open(p_filename, kOXTOpenFileModeRead, True, False, 0);
}

void OXTInterfaceExecImportAudioClip(OXTExecContext& ctxt, OXTStringRef p_filename)
{
	OXTU_watchcursor(ctxt . GetObject()->getstack(), True);

	IO_handle t_stream = NULL;
	OXTInterfaceExecImportGetStream(ctxt, p_filename, t_stream);

	if (t_stream != NULL)
	{
		OXTAudioClip *aptr = new (nothrow) OXTAudioClip;
		if (!aptr->import(p_filename, t_stream))
		{
			ctxt . LegacyThrow(EE_IMPORT_CANTREAD);
			delete aptr;
		}
		else
			OXTDefaultStackGet()->appendaclip(aptr);
		OXTS_close(t_stream);
	}
	else
		ctxt . LegacyThrow(EE_IMPORT_CANTOPEN);

	// MW-2007-12-17: [[ Bug 266 ]] The watch cursor must be reset before we
	//   return back to the caller.
	OXTU_unwatchcursor(ctxt . GetObject()->getstack(), True);
}
void OXTInterfaceExecImportVideoClip(OXTExecContext& ctxt, OXTStringRef p_filename)
{
	OXTU_watchcursor(ctxt . GetObject()->getstack(), True);

	IO_handle t_stream = NULL;
	OXTInterfaceExecImportGetStream(ctxt, p_filename, t_stream);

	if (t_stream != NULL)
	{
		OXTVideoClip *vptr = new (nothrow) OXTVideoClip;
		if (!vptr->import(p_filename, t_stream))
		{
			ctxt . LegacyThrow(EE_IMPORT_CANTREAD);
			delete vptr;
		}
		else
			OXTDefaultStackGet()->appendvclip(vptr);
		OXTS_close(t_stream);
	}
	else
		ctxt . LegacyThrow(EE_IMPORT_CANTOPEN);

	// MW-2007-12-17: [[ Bug 266 ]] The watch cursor must be reset before we
	//   return back to the caller.
	OXTU_unwatchcursor(ctxt . GetObject()->getstack(), True);
}
void OXTInterfaceExecImportImage(OXTExecContext& ctxt, OXTStringRef p_filename, OXTStringRef p_mask_filename, OXTObject *p_container)
{
	OXTU_watchcursor(ctxt . GetObject()->getstack(), True);

	IO_handle t_stream = NULL;
	OXTInterfaceExecImportGetStream(ctxt, p_filename, t_stream);

	if (t_stream != NULL)
	{
		IO_handle t_mask_stream = NULL;
		if (p_mask_filename != nil)
			OXTInterfaceExecImportGetStream(ctxt, p_mask_filename, t_mask_stream);
		if (p_mask_filename == nil || t_mask_stream != NULL)
		{
			OXTTemplatesGetImage()->setparent(p_container);
			OXTImage *t_image = (OXTImage *)OXTTemplatesGetImage()->clone(False, OP_NONE, false);
			OXTTemplatesGetImage()->setparent(NULL);
			t_image->setflag(True, F_I_ALWAYS_BUFFER);

			if (t_image->import(p_filename, t_stream, t_mask_stream) == IO_NORMAL)
			{
				t_image->attach(OP_CENTER, false);
				OXTAutoValueRef t_id;
				t_image -> names(P_LONG_ID, &t_id);
				ctxt . SetItToValue(*t_id);
			}
			else
			{
				ctxt . LegacyThrow(EE_IMPORT_CANTREAD);
				delete t_image;
			}
			if (t_mask_stream != NULL)
				OXTS_close(t_mask_stream);
		}
		else
			ctxt . LegacyThrow(EE_IMPORT_CANTOPEN);
		OXTS_close(t_stream);
	}
	else
		ctxt . LegacyThrow(EE_IMPORT_CANTOPEN);

	// MW-2007-12-17: [[ Bug 266 ]] The watch cursor must be reset before we
	//   return back to the caller.
	OXTU_unwatchcursor(ctxt . GetObject()->getstack(), True);
}

void OXTInterfaceExecImportObjectFromArray(OXTExecContext& ctxt, OXTArrayRef p_array, OXTObject *p_container)
{
    if ((p_container == nil && OXTDefaultStackGet()->islocked()) ||
        (p_container != nil && p_container -> getstack() -> islocked()))
    {
        ctxt . LegacyThrow(EE_CREATE_LOCKED);
        return;
    }
    
    OXTNewAutoNameRef t_kind;
    OXTAutoArrayRef t_state;
    OXTValueRef t_value;
    if (!OXTArrayFetchValue(p_array, false, OXTNAME("$kind"), t_value) ||
        !ctxt . ConvertToName(t_value, &t_kind) ||
        !OXTArrayFetchValue(p_array, false, OXTNAME("$state"), t_value) ||
        !ctxt . ConvertToArray(t_value, &t_state))
    {
        ctxt . LegacyThrow(EE_IMPORT_NOTANOBJECTARRAY);
        return;
    }

    // OXT-Beyond: with the handler-local sequencesAsLists, the state goes
    // to the widget's OnLoad as it goes to any LCB handler that takes an
    // Array: each array in it marked as a sequence (as "export widget"
    // gives each List the widget saved) a List again, so that a widget
    // copied through script loads as one read from a stack file does.
    // Without it the state goes as it always did
    if (ctxt . GetSequencesAsLists())
    {
        OXTValueRef t_converted_state = OXTValueRetain(*t_state);
        if (!OXTExtensionConvertFromScriptType(ctxt, kOXTArrayTypeInfo, t_converted_state))
        {
            OXTValueRelease(t_converted_state);
            OXTAutoErrorRef t_error;
            OXTErrorCatch(&t_error);
            ctxt . LegacyThrow(EE_IMPORT_NOTANOBJECTARRAY);
            return;
        }
        t_state . Reset((OXTArrayRef)t_converted_state);
        OXTValueRelease(t_converted_state);
    }

    OXTWidget *t_widget;
    t_widget = new (nothrow) OXTWidget;
    if (t_widget == NULL)
        return;
    
    t_widget -> bind(*t_kind, *t_state);
    
    if (p_container == nil)
        t_widget -> setparent(OXTDefaultStackGet() -> getcard());
    else
        t_widget -> setparent(p_container);
    
    t_widget -> attach(OP_CENTER, false);
    
    OXTAutoValueRef t_id;
    t_widget -> names(P_LONG_ID, &t_id);
    ctxt . SetItToValue(*t_id);
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceExportBitmap(OXTExecContext &ctxt, OXTImageBitmap *p_bitmap, int p_format, OXTInterfaceImagePaletteSettings *p_palette, bool p_dither, OXTImageMetadata* p_metadata, OXTDataRef &r_data)
{
    if (p_bitmap == nil)
        return;
    
	bool t_success = true;
	
	OXTImagePaletteSettings t_palette_settings;
	OXTImagePaletteSettings *t_ps_ptr = nil;
	if (p_palette != nil)
	{
		t_palette_settings . type = p_palette -> type;
		if (p_palette -> type == kOXTImagePaletteTypeCustom)
		{
			t_palette_settings . colors = p_palette -> custom . colors;
			t_palette_settings . ncolors = p_palette -> custom . count;
		}
		else if (p_palette -> type == kOXTImagePaletteTypeOptimal)
			t_palette_settings . ncolors = p_palette -> optimal . palette_size;
		else
			t_palette_settings . ncolors = 0;
		t_ps_ptr = &t_palette_settings;
	}
	
	IO_handle t_stream = nil;
	t_stream = OXTS_fakeopenwrite();
    if (t_stream == nil)
        t_success = false;
    if (t_success)
        t_success = OXTImageExport(p_bitmap, (Export_format)p_format, t_ps_ptr, p_dither, p_metadata, t_stream, nil);
	
	OXTAutoByteArray t_autobuffer;
	void *t_buffer = nil;
	size_t t_size = 0;
    if (t_success &&
        OXTS_closetakingbuffer(t_stream, t_buffer, t_size) != IO_NORMAL)
        t_success = false;
    
    if (t_success)
        t_autobuffer.Give((char_t*)t_buffer, (uindex_t)t_size);

    if (t_success)
        t_success = t_autobuffer.CreateDataAndRelease(r_data);
    
	if (!t_success)
	{
		ctxt.LegacyThrow(EE_EXPORT_CANTWRITE);
		
		return;
	}
}

void OXTInterfaceExportBitmapAndRelease(OXTExecContext &ctxt, OXTImageBitmap *p_bitmap, int p_format, OXTInterfaceImagePaletteSettings *p_palette, bool p_dither, OXTImageMetadata* p_metadata, OXTDataRef &r_data)
{
    if (p_bitmap != nil)
    {
        OXTInterfaceExportBitmap(ctxt, p_bitmap, p_format, p_palette, p_dither, p_metadata, r_data);
        OXTImageFreeBitmap(p_bitmap);
    }
}

void OXTInterfaceExportBitmapToFile(OXTExecContext& ctxt, OXTImageBitmap *p_bitmap, int p_format, OXTInterfaceImagePaletteSettings *p_palette, bool p_dither, OXTImageMetadata* p_metadata, OXTStringRef p_filename, OXTStringRef p_mask_filename)
{
	if (!ctxt . EnsureDiskAccessIsAllowed())
		return;

	IO_handle t_mstream = nil;
	if (p_mask_filename != nil)
	{
		
		if ((t_mstream = OXTS_open(p_mask_filename, kOXTOpenFileModeWrite, False, False, 0)) == nil)
		{
			ctxt . LegacyThrow(EE_EXPORT_CANTOPEN);
			return;
		}
	}
	IO_handle t_fstream;
	if ((t_fstream = OXTS_open(p_filename, kOXTOpenFileModeWrite, False, False, 0)) == nil)
	{
		ctxt . LegacyThrow(EE_EXPORT_CANTOPEN);
		if (t_mstream != nil)
			OXTS_close(t_mstream);
		return;
	}
	
	OXTImagePaletteSettings t_palette_settings;
	OXTImagePaletteSettings *t_ps_ptr = nil;
	if (p_palette != nil)
	{
		t_palette_settings . type = p_palette -> type;
		if (p_palette -> type == kOXTImagePaletteTypeCustom)
		{
			t_palette_settings . colors = p_palette -> custom . colors;
			t_palette_settings . ncolors = p_palette -> custom . count;
		}
		else if (p_palette -> type == kOXTImagePaletteTypeOptimal)
			t_palette_settings . ncolors = p_palette -> optimal . palette_size;
		else
			t_palette_settings . ncolors = 0;
		t_ps_ptr = &t_palette_settings;
	}
	
	bool t_delete_file = false;
	if (!OXTImageExport(p_bitmap, (Export_format)p_format, t_ps_ptr, p_dither, p_metadata, t_fstream, t_mstream))
	{
		t_delete_file = true;
		ctxt . LegacyThrow(EE_EXPORT_CANTWRITE);
	}
	
	OXTS_close(t_fstream);
	if (t_mstream != nil)
		OXTS_close(t_mstream);
	
	if (t_delete_file)
		OXTS_unlink(p_filename);
}

void OXTInterfaceExportBitmapToFileAndRelease(OXTExecContext& ctxt, OXTImageBitmap *p_bitmap, int p_format, OXTInterfaceImagePaletteSettings *p_palette, bool p_dither, OXTImageMetadata* p_metadata, OXTStringRef p_filename, OXTStringRef p_mask_filename)
{
    if (p_bitmap != nil)
    {
        OXTInterfaceExportBitmapToFile(ctxt, p_bitmap, p_format, p_palette, p_dither, p_metadata, p_filename, p_mask_filename);
        OXTImageFreeBitmap(p_bitmap);
    }
}

OXTImageBitmap* OXTInterfaceGetSnapshotBitmap(OXTExecContext &ctxt, OXTStringRef p_display, OXTRectangle *p_region, uint4 p_window, OXTPoint *p_size)
{
	OXTRectangle t_rect;
	if (p_region == nil)
	{
		t_rect.x = t_rect.y = -32768;
		t_rect.width = t_rect.height = 0;
	}
	else	
		t_rect = *p_region;
	
	OXTImageBitmap *t_bitmap = nil;

	OXTSnapshotOutcome t_outcome;
	t_bitmap = OXTscreen->snapshotforscript(t_rect, p_window, p_display, p_size, t_outcome);
	if (t_bitmap == nil)
	{
		ctxt . LegacyThrow(EE_EXPORT_NOSELECTED);
        return nil;
	}
	OXTInterfaceTellOfSnapshot(ctxt, t_outcome);
    
    OXTImageBitmapCheckTransparency(t_bitmap);
	return t_bitmap;
}

bool OXTInterfaceGetDitherImage(OXTImage *p_image)
{
	if (p_image == nil)
		p_image = OXTTemplatesGetImage();
	
	return !p_image->getflag(F_DONT_DITHER);
}

void OXTInterfaceExecExportSnapshotOfScreen(OXTExecContext& ctxt, OXTRectangle *p_region, OXTPoint *p_size, int p_format, OXTInterfaceImagePaletteSettings *p_palette, OXTImageMetadata* p_metadata, OXTDataRef &r_data)
{
	OXTImageBitmap *t_bitmap;
	t_bitmap = OXTInterfaceGetSnapshotBitmap(ctxt, nil, p_region, 0, p_size);
	OXTInterfaceExportBitmapAndRelease(ctxt, t_bitmap, p_format, p_palette, OXTInterfaceGetDitherImage(nil), p_metadata, r_data);
}

void OXTInterfaceExecExportSnapshotOfScreenToFile(OXTExecContext& ctxt, OXTRectangle *p_region, OXTPoint *p_size, int p_format, OXTInterfaceImagePaletteSettings *p_palette, OXTImageMetadata* p_metadata, OXTStringRef p_filename, OXTStringRef p_mask_filename)
{
	OXTImageBitmap *t_bitmap;
	t_bitmap = OXTInterfaceGetSnapshotBitmap(ctxt, nil, p_region, 0, p_size);
	// IM-2014-10-24: [[ Bug 13784 ]] Don't export unless we get a valid bitmap
	if (t_bitmap != nil)
		OXTInterfaceExportBitmapToFileAndRelease(ctxt, t_bitmap, p_format, p_palette, OXTInterfaceGetDitherImage(nil), p_metadata, p_filename, p_mask_filename);
}

void OXTInterfaceExecExportSnapshotOfStack(OXTExecContext& ctxt, OXTStringRef p_stack, OXTStringRef p_display, OXTRectangle *p_region, OXTPoint *p_size, int p_format, OXTInterfaceImagePaletteSettings *p_palette, OXTImageMetadata* p_metadata, OXTDataRef &r_data)
{
	uint4 t_window;
	if (!OXTU_stoui4(p_stack, t_window))
		ctxt . LegacyThrow(EE_EXPORT_NOSELECTED);
	else
	{
		OXTImageBitmap *t_bitmap;
		t_bitmap = OXTInterfaceGetSnapshotBitmap(ctxt, p_display, p_region, t_window, p_size);
		OXTInterfaceExportBitmapAndRelease(ctxt, t_bitmap, p_format, p_palette, OXTInterfaceGetDitherImage(nil), p_metadata, r_data);
	}
}

void OXTInterfaceExecExportSnapshotOfStackToFile(OXTExecContext& ctxt, OXTStringRef p_stack, OXTStringRef p_display, OXTRectangle *p_region, OXTPoint *p_size, int p_format, OXTInterfaceImagePaletteSettings *p_palette, OXTImageMetadata* p_metadata, OXTStringRef p_filename, OXTStringRef p_mask_filename)
{
	uint4 t_window;
	if (!OXTU_stoui4(p_stack, t_window))
		ctxt . LegacyThrow(EE_EXPORT_NOSELECTED);
	else
	{
		OXTImageBitmap *t_bitmap;
		t_bitmap = OXTInterfaceGetSnapshotBitmap(ctxt, p_display, p_region, t_window, p_size);
		// IM-2014-10-24: [[ Bug 13784 ]] Don't export unless we get a valid bitmap
		if (t_bitmap != nil)
			OXTInterfaceExportBitmapToFileAndRelease(ctxt, t_bitmap, p_format, p_palette, OXTInterfaceGetDitherImage(nil), p_metadata, p_filename, p_mask_filename);
	}
}

OXTImageBitmap *OXTInterfaceGetSnapshotOfObjectBitmap(OXTExecContext &ctxt, OXTObject *p_target, OXTRectangle *p_region, bool p_with_effects, OXTPoint *p_at_size)
{
	OXTImageBitmap *t_bitmap = nil;
	bool t_failed = false;
	t_bitmap = p_target -> snapshot(p_region, p_at_size, 1.0, p_with_effects, &t_failed);
    
    if (t_bitmap == nil)
    {
        ctxt . LegacyThrow(t_failed ? EE_SNAPSHOT_TOOBIG : EE_EXPORT_EMPTYRECT);
        return nil;
    }
    
    // MW-2013-05-20: [[ Bug 10897 ]] The 'snapshot' command produces a premultiplied bitmap
    //   so unpremultiply.
    OXTImageBitmapUnpremultiply(t_bitmap);
    OXTImageBitmapCheckTransparency(t_bitmap);
    
	return t_bitmap;
}

void OXTInterfaceExecExportSnapshotOfObject(OXTExecContext& ctxt, OXTObject *p_target, OXTRectangle *p_region, bool p_with_effects, OXTPoint *p_at_size, int p_format, OXTInterfaceImagePaletteSettings *p_palette, OXTImageMetadata* p_metadata, OXTDataRef &r_data)
{
	OXTImageBitmap *t_bitmap;
	t_bitmap = OXTInterfaceGetSnapshotOfObjectBitmap(ctxt, p_target, p_region, p_with_effects, p_at_size);
    
	OXTInterfaceExportBitmapAndRelease(ctxt, t_bitmap, p_format, p_palette, OXTInterfaceGetDitherImage(nil), p_metadata, r_data);
}
void OXTInterfaceExecExportSnapshotOfObjectToFile(OXTExecContext& ctxt, OXTObject *p_target, OXTRectangle *p_region, bool p_with_effects, OXTPoint *p_at_size, int p_format, OXTInterfaceImagePaletteSettings *p_palette, OXTImageMetadata* p_metadata, OXTStringRef p_filename, OXTStringRef p_mask_filename)
{
	OXTImageBitmap *t_bitmap;
	t_bitmap = OXTInterfaceGetSnapshotOfObjectBitmap(ctxt, p_target, p_region, p_with_effects, p_at_size);
    
    // AL-2014-03-20: [[ Bug 11948 ]] t_bitmap nil here causes a crash.
    if (t_bitmap != nil)
        OXTInterfaceExportBitmapToFileAndRelease(ctxt, t_bitmap, p_format, p_palette, OXTInterfaceGetDitherImage(nil), p_metadata, p_filename, p_mask_filename);
}

OXTImage* OXTInterfaceExecExportSelectImage(OXTExecContext& ctxt)
{
	OXTObject *optr = OXTSelectedObjectsGetFirst();
	if (optr == nil)
	{
		OXTCard *cardptr = OXTDefaultStackGet()->getchild(CT_THIS, kOXTEmptyString, CT_CARD);
		optr = cardptr->getchild(CT_LAST, kOXTEmptyString, CT_IMAGE, CT_UNDEFINED);
	}
	if (optr == nil || !optr->getopened())
	{
		ctxt . LegacyThrow(EE_EXPORT_NOSELECTED);
		return nil;
	}
	if (optr->gettype() != CT_IMAGE)
	{
		ctxt . LegacyThrow(EE_EXPORT_NOTANIMAGE);
		return nil;
	}
	return (OXTImage *)optr;
}

void OXTInterfaceExecExportImage(OXTExecContext& ctxt, OXTImage *p_target, int p_format, OXTInterfaceImagePaletteSettings *p_palette, OXTImageMetadata* p_metadata, OXTDataRef &r_data)
{
	if (p_target == nil)
		p_target = OXTInterfaceExecExportSelectImage(ctxt);
	if (p_target != nil)
	{
		if (p_target->getrect() . width == 0 || p_target -> getrect() . height == 0)
		{
			r_data = OXTValueRetain(kOXTEmptyData);
			return;
		}
        
        OXTImageBitmap *t_bitmap;
		
		// IM-2014-09-02: [[ Bug 13295 ]] Call shorthand version of lockbitmap(),
		// which will copy if necessary.
		// IM-2014-10-24: [[ Bug 13784 ]] Don't export unless we get a valid bitmap
		if (p_target->lockbitmap(t_bitmap, false, true))
		{
			OXTInterfaceExportBitmap(ctxt, t_bitmap, p_format, p_palette, OXTInterfaceGetDitherImage(p_target), p_metadata, r_data);
            p_target->unlockbitmap(t_bitmap);
		}
		else
			OXTOrTellIfNoMemory(false);
	}
}
void OXTInterfaceExecExportImageToFile(OXTExecContext& ctxt, OXTImage *p_target, int p_format, OXTInterfaceImagePaletteSettings *p_palette, OXTImageMetadata* p_metadata, OXTStringRef p_filename, OXTStringRef p_mask_filename)
{
	if (p_target == nil)
		p_target = OXTInterfaceExecExportSelectImage(ctxt);
	if (p_target != nil)
	{
        OXTImageBitmap *t_bitmap;
		
		// IM-2014-09-02: [[ Bug 13295 ]] Call shorthand version of lockbitmap(),
		// which will copy if necessary.
		// IM-2014-10-24: [[ Bug 13784 ]] Don't export unless we get a valid bitmap
		if (p_target->lockbitmap(t_bitmap, false, true))
		{
			OXTInterfaceExportBitmapToFile(ctxt, t_bitmap, p_format, p_palette, OXTInterfaceGetDitherImage(p_target), p_metadata, p_filename, p_mask_filename);
            p_target->unlockbitmap(t_bitmap);
		}
		else
			OXTOrTellIfNoMemory(false);
	}
}

void OXTInterfaceExecExportObjectToArray(OXTExecContext& ctxt, OXTObject *p_object, OXTArrayRef& r_array)
{
    if (p_object -> gettype() != CT_WIDGET)
    {
        r_array = OXTValueRetain(kOXTEmptyArray);
        return;
    }
    
    OXTWidget *t_widget;
    t_widget = static_cast<OXTWidget *>(p_object);
    
    OXTNewAutoNameRef t_kind;
    t_widget -> GetKind(ctxt, &t_kind);
    if (ctxt . HasError())
        return;
    
    OXTAutoArrayRef t_state;
    t_widget -> GetState(ctxt, &t_state);
    if (ctxt . HasError())
        return;
    
    OXTAutoArrayRef t_array;
    if (!OXTArrayCreateMutable(&t_array) ||
        !OXTArrayStoreValue(*t_array, false, OXTNAME("$kind"), *t_kind) ||
        !OXTArrayStoreValue(*t_array, false, OXTNAME("$state"), *t_state) ||
        !t_array . MakeImmutable())
        return;
    
    r_array = t_array . Take();
}

////////////////////////////////////////////////////////////////////////////////


void OXTInterfaceExecSortCardsOfStack(OXTExecContext &ctxt, OXTStack *p_target, bool p_ascending, int p_format, OXTExpression *p_by, bool p_only_marked)
{
	if (p_target == nil)
		p_target = OXTDefaultStackGet();

	if (!p_target->sort(ctxt, p_ascending ? ST_ASCENDING : ST_DESCENDING, (Sort_type)p_format, p_by, p_only_marked))
		ctxt . LegacyThrow(EE_SORT_CANTSORT);
}

void OXTInterfaceExecSortField(OXTExecContext &ctxt, OXTObjectPtr p_target, int p_chunk_type, bool p_ascending, int p_format, OXTExpression *p_by)
{
	OXTField *t_field =(OXTField *)p_target . object;
	if (t_field->sort(ctxt, p_target . part_id, (Chunk_term)p_chunk_type, p_ascending ? ST_ASCENDING : ST_DESCENDING, (Sort_type)p_format, p_by) != ES_NORMAL)
		ctxt . LegacyThrow(EE_SORT_CANTSORT);
}

void OXTInterfaceExecReplaceInField(OXTExecContext& ctxt,
								   OXTStringRef p_pattern,
								   OXTStringRef p_replacement,
								   OXTObjectChunkPtr& p_container,
								   bool p_preserve_styles)
{
	// Both these conditions are guaranteed by the caller.
	OXTAssert(p_container . object -> gettype() == CT_FIELD);
	OXTAssert(p_container . mark . text == nil ||
			 OXTValueGetTypeCode(p_container . mark . text) == kOXTValueTypeCodeString);
	
	OXTField *t_field;
	t_field = static_cast<OXTField *>(p_container . object);
	
	// If this was a whole field ref (e.g. field 1) then the text field will
	// be nil. Thus we must fetch it here.
	// Note: If present, the text will the entire text of the container, and
	// the range to act on should be taken as [start,finish).
	OXTAutoStringRef t_text;
	if (p_container . mark . text != nil)
		t_text = (OXTStringRef)p_container . mark . text;
	else
	{
		t_field -> getstringprop(ctxt,
								 p_container . part_id,
								 P_TEXT,
								 false,
								 &t_text);
		if (ctxt . HasError())
			return;
	}
	
	OXTStringOptions t_options;
	t_options = ctxt.GetStringComparisonType();
	
	// The indicies in the field will drift away from the original mark as
	// we replace text - this is the delta we need to apply.
	findex_t t_delta;
	t_delta = 0;
	
	// Start with the specified range in the marked text.
	OXTRange t_range;
	t_range = OXTRangeMake(p_container . mark . start,
						  p_container . mark . finish);
	for(;;)
	{
		// Find the next occurrance of pattern in text - we are done if not
		// found.
		OXTRange t_found_range;
		if (!OXTStringFind(*t_text,
						  t_range,
						  p_pattern,
						  t_options,
						  &t_found_range))
			break;
		
		// The range in the field we must replace is t_found_range + start.
		if (t_field -> settextindex(p_container . part_id,
								(findex_t)t_found_range . offset + t_delta,
								(findex_t)(t_found_range . offset + t_found_range . length) + t_delta,
								p_replacement,
								False,
								p_preserve_styles ? kOXTFieldStylingFromAfter : kOXTFieldStylingNone) != ES_NORMAL)
		{
			ctxt . Throw();
			return;
		}
		
		// Update the field index delta.
		t_delta += OXTStringGetLength(p_replacement) - t_found_range . length;
		
		// Update the range we want to consider in the source text.
		t_range = OXTRangeMakeMinMax(t_found_range . offset + t_found_range . length,
									p_container . mark . finish);
	}
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceExecFind(OXTExecContext& ctxt, int p_mode, OXTStringRef p_needle, OXTChunk *p_target)
{
	if (OXTStringGetLength(p_needle) == 0)
	{
		OXTField::forgetfound();
		ctxt .SetTheResultToCString(OXTnotfoundstring);
		return;
	}
	OXTDefaultStackGet()->find(ctxt, (Find_mode)p_mode, p_needle, p_target);
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceExecChooseTool(OXTExecContext& ctxt, OXTStringRef p_input, int p_tool)
{
	OXTToolsChoose(ctxt, p_input, (Tool)p_tool);
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceExecGo(OXTExecContext& ctxt, OXTCard *p_card, OXTStringRef p_window, int p_mode, bool p_this_stack, OXTInterfaceExecGoVisibility p_visibility_type)
{
	
	if (p_card == nil)
    {
        if (OXTScriptResultIsClear())
            ctxt . SetTheResultToStaticCString("No such card");
		return;
    }
    
    OXTStack *t_stack;
    t_stack = p_card -> getstack();
    
	// A handler of the messages of all this may delete the card, or a stack
	OXTObjectKeeper t_keeper(p_card);
	t_keeper.keep(t_stack);
    
	OXTRectangle rel;
	OXTStack *parentptr = nullptr;

	if (p_mode == WM_PULLDOWN || p_mode == WM_POPUP || p_mode == WM_OPTION)
	{
		OXTButton *bptr = (OXTButton *)ctxt . GetObject();
		if (ctxt . GetObject()->gettype() == CT_BUTTON && OXTAttachedMenuOpen(bptr, t_stack))
			rel = OXTU_recttoroot(bptr->getstack(), bptr->getrect());
		else
		{
			ctxt . LegacyThrow(EE_GO_CANTATTACH);
			return;
		}
	}
	else
	{
        // MW-2011-02-27: [[ Bug ]] Make sure that if we open as a sheet, we have a parent pointer!
		if (ctxt . GetObject()->getstack()->getopened())
			parentptr = ctxt . GetObject() -> getstack();
		else
			parentptr = open_stack_relative_to(t_stack);

		rel = parentptr -> getrect();
        
    }

	Window_mode wm = (Window_mode)p_mode;
	if (wm == WM_LAST && t_stack->userlevel() != 0 && p_window == nil && !p_this_stack)
		wm = (Window_mode)(t_stack->userlevel() + WM_TOP_LEVEL_LOCKED);

	uint2 oldw = t_stack->getrect().width;
	uint2 oldh = t_stack->getrect().height;

	// Here 'oldstack' is the pointer to the stack's window we are taking over.
	// If it turns out NULL then we aren't subverting another stacks' window to
	// our cause :o)
	OXTStack *oldstack = NULL;
	if (p_window != nil || p_this_stack)
	{
		if (p_this_stack)
			oldstack = OXTDefaultStackGet();
		else
		{
			Window w = NULL;
			uint4 win;
            // SN-2015-01-07: [[ iOS-64bit ]] Update to uinttowindow
            if (OXTU_stoui4(p_window, win) && OXTscreen->uinttowindow(win, w))
				oldstack = OXTdispatcher->findstackd(w);
			else
				oldstack = ctxt . GetObject()->getstack()->findstackname_string(p_window);
		}
		
		if (oldstack == NULL || !oldstack->getopened())
		{
			ctxt . LegacyThrow(EE_GO_BADWINDOWEXP);
			return;
		}
		
		if (oldstack == t_stack)
			oldstack = NULL;
	}
	else if (p_mode != WM_LAST && wm >= WM_MODELESS)
	{
		// MW-2011-08-18: [[ Redraw ]] Move to use redraw lock/unlock.
		OXTRedrawForceUnlockScreen();
	}
    
	t_keeper.keep(oldstack);
	if (oldstack != NULL)
	{
		// MW-2011-10-01: [[ Effects ]] Snapshot the old stack window.
		if (!OXTRedrawIsScreenLocked() && OXTEffectsAreWaiting())
			oldstack -> snapshotwindow(oldstack -> getcurcard() -> getrect());
		
		// MW-2011-10-01: [[ Redraw ]] Lock the screen until we are done.
		OXTRedrawLockScreen();
		
		// MW-2012-09-19: [[ Bug 10383 ]] Use the 'real' mode - otherwise we get one
		//   modified for ICONIC or CLOSED states which screw things up a bit!
		wm = oldstack->getrealmode();
		if (wm == WM_MODAL || wm == WM_SHEET)
		{
			OXTRedrawUnlockScreen();
			ctxt . LegacyThrow(EE_GO_BADWINDOWEXP);
			return;
		}
		oldstack->kunfocus();
		t_stack->close();
		
		OXTPlayer::ClosePlayers(oldstack);

		if (t_stack->isdeleted() || !t_stack->takewindow(oldstack))
		{
			OXTRedrawUnlockScreen();
			// (There is nothing to go to when a handler has deleted it)
			if (!t_stack->isdeleted())
				ctxt . LegacyThrow(EE_GO_BADWINDOWEXP);
			return;
		}
	}
    
    // Need a parentptr that is an open stack
    if (parentptr == t_stack && (wm == WM_SHEET || wm == WM_DRAWER))
    {
        ctxt . LegacyThrow(EE_GO_BADWINDOWEXP);
        return;
    }

	OXTDebuggerPause t_pause;

	// OXT-Beyond: a stack that is open and hidden is shown, as "show" does, once it
	//   is at its card. ("go visible" closed the window of an open stack as well.)
	bool t_show_window = false;
	if (p_visibility_type == kOXTInterfaceExecGoVisibilityExplicitVisible)
	{
		t_show_window = t_stack -> getopened() != 0 && !t_stack -> getflag(F_VISIBLE);
		t_stack->setflag(true, F_VISIBLE);
	}
	// MW-2007-02-11: [[ Bug 4029 ]] - 'go invisible' fails to close stack window if window already open
	else if (p_visibility_type == kOXTInterfaceExecGoVisibilityExplicitInvisible)
	{
		if (t_stack -> getwindow() != NULL)
			t_stack -> getstackwindow() . Close();
		t_stack->setflag(false, F_VISIBLE);
	}

	// MW-2011-02-27: [[ Bug ]] Make sure that if we open as a sheet, we have a parent pointer!
	if (wm != WM_SHEET && wm != WM_DRAWER)
		parentptr = nil;

	Exec_stat stat = ES_NORMAL;
	OXTScriptContextsEntry t_entry(ctxt);

#ifdef _MOBILE
	// MW-2011-01-30: [[ Effects ]] On Mobile, we must twiddle with snapshots to
	//   ensure go stack with visual effect works.
	// (While a script has the screen locked, a stack that is open forgets them: setcard)
	OXTEffectsToAnotherStack t_effects;
	if (oldstack == nil && (!OXTRedrawIsScreenLocked() || !t_stack->getopened()))
		t_effects.begin(t_stack);
#endif	
	
	if (t_stack->setcard(p_card, True, True) == ES_ERROR
	        || t_stack->openrect(rel, wm, parentptr, WP_DEFAULT, OP_NONE) == ES_ERROR)
	{
		t_pause.End();
		stat = ES_ERROR;
	}
	else if (t_show_window && !t_stack->isdeleted() && t_stack->getopened() && t_stack->getflag(F_VISIBLE))
	{
		// (nothing marked it to be drawn while it was hidden)
		t_stack->dirtyall();
		t_stack->openwindow(t_stack->getmode() >= WM_PULLDOWN);
	}
	
	if (oldstack != NULL)
	{
		OXTRectangle trect = t_stack->getcurcard()->getrect();
		t_stack->getcurcard()->message_with_args(OXTM_resize_stack, trect.width, trect.height, oldw, oldh);
		
		OXTRedrawUnlockScreen();
		
		if (OXTEffectsAreWaiting())
		{
			Boolean t_abort;
			t_stack -> effectrect(t_stack -> getcurcard() -> getrect(), t_abort);
		}
		
		{
			OXTMessagesLocked t_locked;
			oldstack->close();
		}
		t_stack->kfocus();
	}
	
#ifdef _MOBILE
	// MW-2011-01-30: [[ Effects ]] Apply any stack level visual efect.
	t_effects.finish(stat == ES_ERROR);
#endif	
	
	t_pause.End();
	if (!t_stack->isdeleted() &&
	        (t_stack->getmode() == WM_TOP_LEVEL || t_stack->getmode() == WM_TOP_LEVEL_LOCKED))
		OXTDefaultStackSet(t_stack);
	if (OXTInputGetMouseStack() != nil)
		OXTInputGetMouseStack()->resetcursor(True);
	if (OXTEngineAreScriptsAborted())
		stat = ES_ERROR;
	if (stat == ES_ERROR)
		ctxt . Throw();
}

void OXTInterfaceExecGoCardAsMode(OXTExecContext& ctxt, OXTCard *p_card, int p_mode, OXTInterfaceExecGoVisibility p_visibility_type, bool p_this_stack)
{
	OXTInterfaceExecGo(ctxt, p_card, nil, p_mode, p_this_stack, p_visibility_type);
}

void OXTInterfaceExecGoCardInWindow(OXTExecContext& ctxt, OXTCard *p_card, OXTStringRef p_window, OXTInterfaceExecGoVisibility p_visibility_type, bool p_this_stack)
{
	OXTInterfaceExecGo(ctxt, p_card, p_window, WM_MODELESS, p_this_stack, p_visibility_type);
}

void OXTInterfaceExecGoRecentCard(OXTExecContext& ctxt)
{
	OXTRecentCardsGo(-1);
}

void OXTInterfaceExecGoCardRelative(OXTExecContext& ctxt, bool p_forward, real8 p_amount)
{
	int2 i = OXTRealToInteger<int2>(p_forward ? p_amount : -p_amount);
	OXTRecentCardsGo(i);
}

void OXTInterfaceExecGoCardEnd(OXTExecContext& ctxt, bool p_is_start)
{
	OXTRecentCardsGoToEnd(p_is_start);
}

void OXTInterfaceExecGoHome(OXTExecContext& ctxt, OXTCard *p_card)
{
	OXTObjectKeeper t_keeper(p_card);
	OXTStack *t_stack = OXTDefaultStackGet();
	if (p_card -> getstack() != t_stack)
	{
		t_stack->close();
		t_stack->checkdestroy();
	}
	OXTInterfaceExecGo(ctxt, p_card, nil, 0, false, kOXTInterfaceExecGoVisibilityImplicit);
}

////////////////////////////////////////////////////////////////////////////////

