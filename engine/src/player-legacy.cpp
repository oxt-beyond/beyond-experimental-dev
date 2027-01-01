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

// The player of an engine that does not use the system's one
// (player-platform.cpp). What plays its movie is the system's: a program on
// Linux (lnx-player.cpp), an element of the page on the web (em-player.cpp),
// and nothing on Android, whose movies play in a native control, and on the
// server (player-none.cpp).

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"


#include "util.h"
#include "font.h"
#include "sellst.h"
#include "stack.h"
#include "control-host.h"
#include "stacklst.h"
#include "card.h"
#include "field.h"
#include "aclip.h"
#include "oxterror.h"
#include "param.h"
#include "globals.h"
#include "oxttheme.h"
#include "interface-settings.h"
#include "nomemory.h"
#include "context.h"
#include "osspec.h"
#include "redraw.h"

#include "player-legacy.h"

#include "graphics_util.h"
#include "exec-interface.h"

//-----------------------------------------------------------------------------
// Control Implementation
//

OXTPlayer::OXTPlayer()
{	
	flags |= F_TRAVERSAL_ON;
	nextplayer = nil;
	rect.width = rect.height = 128;
	filename = kOXTEmptyString;
	istmpfile = False;
	scale = 1.0;
	rate = 1.0;
	lasttime = 0;
	starttime = endtime = MAXUINT4;
	disposable = istmpfile = False;
	userCallbackStr = kOXTEmptyString;
	formattedwidth = formattedheight = 0;
	loudness = 100;
	dontuseqt = False;
	usingqt = False;
	
	m_left_balance = 100.0;
	m_right_balance = 100.0;
	m_audio_pan = 0.0;
}

OXTPlayer::OXTPlayer(const OXTPlayer &sref) : OXTControl(sref)
{
	nextplayer = nil;
	filename = *sref.filename;
	istmpfile = False;
	scale = 1.0;
	rate = sref.rate;
	lasttime = sref.lasttime;
	starttime = sref.starttime;
	endtime = sref.endtime;
	disposable = istmpfile = False;
	userCallbackStr = *sref.userCallbackStr;
	formattedwidth = formattedheight = 0;
	loudness = sref.loudness;
	dontuseqt = False;
	usingqt = False;
	
	m_left_balance = sref.m_left_balance;
	m_right_balance = sref.m_right_balance;
	m_audio_pan = sref.m_audio_pan;
}

OXTPlayer::~OXTPlayer()
{
    removefromplayers();
    
	system_close();
}

Chunk_term OXTPlayer::gettype() const
{
	return CT_PLAYER;
}

const char *OXTPlayer::gettypestring()
{
	return OXTplayerstring;
}

void OXTPlayer::open()
{
	OXTControl::open();
	if (system_loadsonopen())
		prepare(kOXTEmptyString);
}

void OXTPlayer::close()
{
	OXTControl::close();
	if (opened == 0)
	{
		// (The player of a video clip is gone once it has stopped)
		bool t_goes_away = disposable;
		state |= CS_CLOSING;
		if (playstop() && t_goes_away)
			return;
		state &= ~CS_CLOSING;
	}
}

Boolean OXTPlayer::kdown(OXTStringRef p_string, KeySym key)
{
	if (!(state & CS_NO_MESSAGES))
		if (OXTObject::kdown(p_string, key))
			return True;
    
	return False;
}

Boolean OXTPlayer::kup(OXTStringRef p_string, KeySym key)
{
	return False;
}

Boolean OXTPlayer::mfocus(int2 x, int2 y)
{
	if (!(flags & F_VISIBLE || showinvisible())
        || (flags & F_DISABLED && getstack()->gettool(this) == T_BROWSE))
		return False;
    
	if (system_holdsmouse())
	{
		OXTControl::mfocus(x, y);
		system_mousemove(x, y);
		return True;
	}

	return OXTControl::mfocus(x, y);
}

void OXTPlayer::munfocus()
{
	getstack()->resetcursor(True);
	OXTControl::munfocus();
}

Boolean OXTPlayer::mdown(uint2 which)
{
	if (state & CS_MFOCUSED || flags & F_DISABLED)
		return False;
	if (state & CS_MENU_ATTACHED)
		return OXTObject::mdown(which);
	state |= CS_MFOCUSED;
	if (flags & F_TRAVERSAL_ON && !(state & CS_KFOCUSED))
		OXTControlGetHost()->SetKeyFocus(getstack(), this);
	switch (which)
	{
        case Button1:
            switch (getstack()->gettool(this))
		{
            case T_BROWSE:
                // A controller that the engine draws acts on a click before the
                // script hears of it, as the Mac and Windows players' one does
                if (system_mousedown())
                {
                    message_with_valueref_args(OXTM_mouse_down, OXTSTR("1"));
                    return True;
                }
                if (message_with_valueref_args(OXTM_mouse_down, OXTSTR("1")) == ES_NORMAL)
                    return True;
                break;
            case T_POINTER:
            case T_PLAYER:  //when the movie object is in editing mode
                start(True); //starting draggin or resizing
                playpause(True);  //pause the movie
                break;
            case T_HELP:
                break;
            default:
                return False;
		}
            break;
		case Button2:
            if (message_with_valueref_args(OXTM_mouse_down, OXTSTR("2")) == ES_NORMAL)
                return True;
            break;
		case Button3:
            message_with_valueref_args(OXTM_mouse_down, OXTSTR("3"));
            break;
	}
	return True;
}

Boolean OXTPlayer::mup(uint2 which, bool p_release) //mouse up
{
	if (!(state & CS_MFOCUSED))
		return False;
	if (state & CS_MENU_ATTACHED)
		return OXTObject::mup(which, p_release);
	state &= ~CS_MFOCUSED;
	if (state & CS_GRAB)
	{
		ungrab(which);
		return True;
	}
	switch (which)
	{
        case Button1:
            switch (getstack()->gettool(this))
		{
            case T_BROWSE:
                system_mouseup();
                if (!p_release && OXTU_point_in_rect(rect, mx, my))
                    message_with_valueref_args(OXTM_mouse_up, OXTSTR("1"));
                else
                    message_with_valueref_args(OXTM_mouse_release, OXTSTR("1"));
                
                break;
            case T_PLAYER:
            case T_POINTER:
                end(true, p_release);       //stop dragging or moving the movie object, will change controller size
                break;
            case T_HELP:
                help();
                break;
            default:
                return False;
		}
            break;
        case Button2:
        case Button3:
            if (!p_release && OXTU_point_in_rect(rect, mx, my))
                message_with_args(OXTM_mouse_up, which);
            else
                message_with_args(OXTM_mouse_release, which);
            break;
	}
	return True;
}

Boolean OXTPlayer::doubledown(uint2 which)
{
	// A second click on the controller is a click of its own
	if (which == Button1 && getstack() -> gettool(this) == T_BROWSE && system_mousedown())
		return True;
	return OXTControl::doubledown(which);
}

Boolean OXTPlayer::doubleup(uint2 which)
{
	if (which == Button1 && getstack() -> gettool(this) == T_BROWSE && system_mouseup())
		return True;
	return OXTControl::doubleup(which);
}

void OXTPlayer::timer(OXTNameRef mptr, OXTParameter *params)
{
    if (system_timer(mptr, params))
        return;
    
    if (OXTNameIsEqualToCaseless(mptr, OXTM_play_stopped))
    {
        state |= CS_PAUSED;
        if (isbuffering()) //so the last frame gets to be drawn
        {
            // MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
            layer_redrawall();
        }
        if (disposable)
        {
            playstop();
            return; //obj is already deleted, do not pass msg up.
        }
    }
    else if (OXTNameIsEqualToCaseless(mptr, OXTM_play_paused))
    {
        state |= CS_PAUSED;
        if (isbuffering()) //so the last frame gets to be drawn
        {
            // MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
            layer_redrawall();
        }
    }
    
	OXTControl::timer(mptr, params);
}

// MW-2011-09-23: Make sure we sync the buffer state at this point, rather than
//   during drawing.
void OXTPlayer::select(void)
{
	OXTControl::select();
	syncbuffering(nil);
}

// MW-2011-09-23: Make sure we sync the buffer state at this point, rather than
//   during drawing.
void OXTPlayer::deselect(void)
{
	OXTControl::deselect();
	syncbuffering(nil);
}

OXTControl *OXTPlayer::clone(Boolean attach, Object_pos p, bool invisible)
{
	OXTPlayer *newplayer = new (nothrow) OXTPlayer(*this);
	if (attach)
		newplayer->attach(p, invisible);
	return newplayer;
}

// MW-2011-09-23: Ensures the buffering state is consistent with current flags
//   and state.
void OXTPlayer::syncbuffering(OXTContext *p_dc)
{
	// (A player of this kind draws itself the same way, buffered or not)
}

void OXTPlayer::freetmp()
{
	if (istmpfile)
	{
		OXTS_unlink(*filename);
		filename.Reset(kOXTEmptyString);
	}
}

void OXTPlayer::showbadge(Boolean show)
{
}

void OXTPlayer::editmovie(Boolean edit)
{
}

void OXTPlayer::playselection(Boolean play)
{
	// (Whether only the selection plays is set with it)
	setselection(false);
}

Boolean OXTPlayer::prepare(OXTStringRef options)
{
	if (state & CS_PREPARED || OXTStringIsEmpty(*filename))
		return True;
	
	if (!opened)
		return False;

	if (!system_prepare())
		return False;
    
	state |= CS_PREPARED | CS_PAUSED;
	if (system_isthere())
		addtoplayers();
    
	return True;
}

Boolean OXTPlayer::playstart(OXTStringRef options)
{
	if (!prepare(options))
		return False;
	playpause(False);
	return True;
}

Boolean OXTPlayer::playpause(Boolean on)
{
	if (!(state & CS_PREPARED))
		return False;
	
	if (!system_playpause(on))
		return False;
	
	setstate(on, CS_PAUSED);
    
	return True;
}

void OXTPlayer::playstepforward()
{
	if (getstate(CS_PREPARED))
		system_playstep(1);
}

void OXTPlayer::playstepback()
{
	if (getstate(CS_PREPARED))
		system_playstep(-1);
}

Boolean OXTPlayer::playstop()
{
	formattedwidth = formattedheight = 0;
	if (!getstate(CS_PREPARED))
		return False;
    
	state &= ~(CS_PREPARED | CS_PAUSED);
	lasttime = 0;
		
	// (Asked before anything else is done, as close() does: both go by one answer)
	bool t_goes_away = disposable;

	Boolean needmessage;
	needmessage = system_playstop();
    
	freetmp();
    
	removefromplayers();
    
	if (t_goes_away)
	{
		if (needmessage)
			getcard()->message_with_valueref_args(OXTM_play_stopped, getname());
		delete this;
	}
	else
		if (needmessage)
			message_with_valueref_args(OXTM_play_stopped, getname());
    
	return True;
}


void OXTPlayer::setfilename(OXTStringRef vcname,
                           OXTStringRef fname, Boolean istmp)
{
	// AL-2014-05-27: [[ Bug 12517 ]] Incoming strings can be nil
    OXTNewAutoNameRef t_vcname;
    if (vcname == nil)
        setname(kOXTEmptyName);
    else if (OXTOrTellScript(OXTNameCreate(vcname, &t_vcname)))
        setname(*t_vcname);
	filename.Reset(fname != nil ? fname : kOXTEmptyString);
	istmpfile = istmp;
	disposable = True;
}

void OXTPlayer::setvolume(uint2 tloudness)
{
}

OXTRectangle OXTPlayer::getpreferredrect()
{
	if (!getstate(CS_PREPARED))
	{
		OXTRectangle t_bounds;
		OXTU_set_rect(t_bounds, 0, 0, formattedwidth, formattedheight);
		return t_bounds;
	}
    
	return system_getpreferredrect();
}

uint2 OXTPlayer::getloudness()
{
	if (getstate(CS_PREPARED))
		loudness = system_getloudness();
	return loudness;
}

void OXTPlayer::setloudness()
{
	if (state & CS_PREPARED)
		system_setloudness();
}

double OXTPlayer::getleftbalance()
{
	/* UNSUPPORTED */
	return 1.0;
}

void OXTPlayer::setleftbalance(double p_left_balance)
{
	/* UNSUPPORTED */
}

double OXTPlayer::getrightbalance()
{
	/* UNSUPPORTED */
	return 1.0;
}

void OXTPlayer::setrightbalance(double p_right_balance)
{
	/* UNSUPPORTED */
}

double OXTPlayer::getaudiopan()
{
	/* UNSUPPORTED */
	return 0.0;
}

void OXTPlayer::setaudiopan(double p_pan)
{
	/* UNSUPPORTED */
}

void OXTPlayer::setenabledtracks(uindex_t p_count, uint32_t *p_tracks_id)
{
}

integer_t OXTPlayer::getmediatypes()
{
    OXTPlayerMediaTypeSet types = 0;
    return (integer_t)types;
}

uinteger_t OXTPlayer::getcurrentnode()
{
    uint2 i = 0;
    return i;
}

bool OXTPlayer::changecurrentnode(uinteger_t nodeid)
{
    return false;
}

real8 OXTPlayer::getpan()
{
    real8 pan = 0.0;
    return pan;
}

bool OXTPlayer::changepan(real8 pan)
{
    return isbuffering() == True;
}

real8 OXTPlayer::gettilt()
{
    real8 tilt = 0.0;
    return tilt;
}

bool OXTPlayer::changetilt(real8 tilt)
{
    return isbuffering() == True;
}

real8 OXTPlayer::getzoom()
{
    real8 zoom = 0.0;
    return zoom;
}

bool OXTPlayer::changezoom(real8 zoom)
{
    return isbuffering() == True;
}


void OXTPlayer::getenabledtracks(uindex_t &r_count, uint32_t *&r_tracks_id)
{
    r_count = 0;
    r_tracks_id = nil;
}

void OXTPlayer::gettracks(OXTStringRef &r_tracks)
{
    r_tracks = OXTValueRetain(kOXTEmptyString);
}

void OXTPlayer::getconstraints(OXTMultimediaQTVRConstraints &r_constraints)
{
    // OXT-Beyond: zeroes, as player-platform.cpp's for a player without a
    //   QTVR movie. The script got what happened to be in memory.
    OXTMemoryClear(&r_constraints, sizeof(r_constraints));
}

void OXTPlayer::getnodes(OXTStringRef &r_nodes)
{
    OXTStringRef t_nodes;
    t_nodes = OXTValueRetain(kOXTEmptyString);
    r_nodes = t_nodes;
}

void OXTPlayer::gethotspots(OXTStringRef &r_hotspots)
{
    OXTStringRef t_spots;
    t_spots = OXTValueRetain(kOXTEmptyString);
    
    r_hotspots = t_spots;
}

void OXTPlayer::updatevisibility()
{
}

void OXTPlayer::updatetraversal()
{
}

void OXTPlayer::setmoviecontrollerid(integer_t p_id)
{
}

integer_t OXTPlayer::getmoviecontrollerid()
{
    return (integer_t)NULL;
}

uinteger_t OXTPlayer::gettrackcount()
{
    uint2 i = 0;
    return i;
}

// End of property setters/getters
////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------------
//  Redraw Management

// MW-2011-09-06: [[ Redraw ]] Added 'sprite' option - if true, ink and opacity are not set.
void OXTPlayer::draw(OXTDC *dc, const OXTRectangle& p_dirty, bool p_isolated, bool p_sprite)
{
	OXTRectangle dirty;
	dirty = p_dirty;
    
	if (!p_isolated)
	{
		// MW-2011-09-06: [[ Redraw ]] If rendering as a sprite, don't change opacity or ink.
		if (!p_sprite)
		{
			dc -> setopacity(blendlevel * 255 / 100);
			dc -> setfunction(ink);
		}
        
		// MW-2009-06-11: [[ Bitmap Effects ]]
		if (m_bitmap_effects == NULL)
			dc -> begin(false);
		else
		{
			if (!dc -> begin_with_effects(m_bitmap_effects, rect))
				return;
			dirty = dc -> getclip();
		}
	}
    
	if (OXTThemeGetLook() == LF_MOTIF && state & CS_KFOCUSED && !(extraflags & EF_NO_FOCUS_BORDER))
		drawfocus(dc, p_dirty);
    
	setforeground(dc, DI_BACK, False);
	dc->setbackground(OXTscreen->getwhite());
	dc->setfillstyle(FillOpaqueStippled, nil, 0, 0);
	dc->fillrect(rect);
	dc->setbackground(OXTscreen->zero_pixel);
	dc->setfillstyle(FillSolid, nil, 0, 0);

	system_draw(dc);

	if (getflag(F_SHOW_BORDER))
	{
		if (getflag(F_3D))
			draw3d(dc, rect, ETCH_SUNKEN, borderwidth);
		else
			drawborder(dc, rect, borderwidth);
	}
	
	if (!p_isolated)
	{
		dc -> end();
	}
}
