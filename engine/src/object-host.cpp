/* Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "aclip.h"
#include "button.h"
#include "card.h"
#include "cdata.h"
#include "chunk.h"
#include "cpalette.h"
#include "eps.h"
#include "field.h"
#include "graphic.h"
#include "group.h"
#include "image.h"
#include "magnify.h"
#include "oxterror.h"
#include "native-layer.h"
#include "object-host.h"
#include "player.h"
#include "scriptpt.h"
#include "scrolbar.h"
#include "stack.h"
#include "stacksecurity.h"
#include "styledtext.h"
#include "vclip.h"
#include "widget.h"

#ifdef FEATURE_PLATFORM_PLAYER
#include "platform.h"
#endif

////////////////////////////////////////////////////////////////////////////////

// The rest of the engine, as the base of all objects knows it (object-host.h)

namespace
{

class EngineObjectHost : public OXTObjectHost
{
public:
	bool FindObject(OXTExecContext& ctxt, OXTStringRef p_text, OXTObject*& r_object) override
	{
		// Create a script point with the text as source.
		OXTScriptPoint sp(p_text);

		// Create a new chunk object to parse the reference into
		OXTAutoPointer<OXTChunk> t_chunk = new (nothrow) OXTChunk(False);
		OXTMust(*t_chunk != nullptr);

		// Attempt to parse a chunk. We also check that there is no 'junk' at
		// the end of the string - if there is, its an error. Note the errorlock
		// here - it stops parse errors being pushed onto OXTperror.
		Symbol_type t_next_type;
		bool t_success;
		{
			OXTErrorsLocked t_locked;
			t_success = (t_chunk -> parse(sp, False) == PS_NORMAL &&
			             sp.next(t_next_type) == PS_EOF);
		}

		// Now attempt to evaluate the object reference - this will only succeed
		// if the object exists.
		uint32_t t_part_id;
		if (t_success)
			t_success = t_chunk -> getobj(ctxt, r_object, t_part_id, False);
		return t_success;
	}

	OXTStack *FindStack(OXTStack *p_from, OXTNameRef p_name) override
	{
		return p_from -> findstackname(p_name);
	}

	OXTObject *FindImage(OXTStack *p_from, OXTNameRef p_name) override
	{
		return p_from -> getobjname(CT_IMAGE, p_name);
	}

	OXTObject *CreateObject(uint1 p_type) override
	{
		switch (p_type)
		{
		case OT_STACK:
		case OT_ENCRYPT_STACK:
			{
				OXTStack *t_stack = nil;
				OXTMust(OXTStackSecurityCreateStack(t_stack));
				return t_stack;
			}
		case OT_CARD:
			return new (nothrow) OXTCard;
		case OT_GROUP:
			return new (nothrow) OXTGroup;
		case OT_BUTTON:
			return new (nothrow) OXTButton;
		case OT_FIELD:
			return new (nothrow) OXTField;
		case OT_IMAGE:
			return new (nothrow) OXTImage;
		case OT_SCROLLBAR:
			return new (nothrow) OXTScrollbar;
		case OT_GRAPHIC:
			return new (nothrow) OXTGraphic;
		case OT_PLAYER:
			return new (nothrow) OXTPlayer;
		case OT_OXTEPS:
			return new (nothrow) OXTEPS;
		case OT_WIDGET:
			return new (nothrow) OXTWidget;
		case OT_MAGNIFY:
			return new (nothrow) OXTMagnify;
		case OT_COLORS:
			return new (nothrow) OXTColors;
		case OT_AUDIO_CLIP:
			return new (nothrow) OXTAudioClip;
		case OT_VIDEO_CLIP:
			return new (nothrow) OXTVideoClip;
		case OT_STYLED_TEXT:
			return new (nothrow) OXTStyledText;
		default:
			return nil;
		}
	}

	bool CreatePattern(OXTImage *p_image, OXTPatternRef& r_pattern) override
	{
		return p_image -> createpattern(r_pattern);
	}

	void WaitForPlayers(double p_seconds) override
	{
#ifdef FEATURE_PLATFORM_PLAYER
		OXTPlatformWaitForEvent(p_seconds, true);
#endif
	}

	OXTNativeLayer *CreateNativeLayer(OXTObject *p_object, void *p_view) override
	{
		return OXTNativeLayer::CreateNativeLayer(p_object, p_view);
	}

	void UpdateMenubar(OXTStack *p_stack) override
	{
		p_stack -> updatemenubar();
	}

	void CardGetsId(OXTStack *p_stack, uint4 p_from, uint4 p_to) override
	{
		OXTCdataSetCard(p_stack, p_from, p_to);
	}
};

} // namespace

void OXTEngineConnectObjects(void)
{
	static EngineObjectHost s_objects;
	OXTObjectSetHost(&s_objects);
}

////////////////////////////////////////////////////////////////////////////////
