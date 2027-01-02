/* Copyright (C) 2016 LiveCode Ltd.
 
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
#include "oxtio.h"


#include "util.h"
#include "font.h"
#include "sellst.h"
#include "stack.h"
#include "control-host.h"
#include "object-host.h"
#include "stacklst.h"
#include "card.h"
#include "field.h"
#include "aclip.h"
#include "oxterror.h"
#include "param.h"
#include "globals.h"
#include "scriptresult.h"
#include "oxttheme.h"
#include "inputstate.h"
#include "templateobjects.h"
#include "interface-settings.h"
#include "multimedia-settings.h"
#include "context.h"
#include "osspec.h"
#include "redraw.h"
#include "gradient.h"
#include "dispatch.h"

#include "graphics_util.h"

#include "player-platform.h"
#include "player-controller.h"
#include "player-popups.h"
#include "nomemory.h"

#include "exec-interface.h"


//////////////////////////////////////////////////////////////////////

//// PLATFORM PLAYER

#include "platform.h"

#define SELECTION_RECT_WIDTH CONTROLLER_HEIGHT / 2
// PM-2014-07-17: [[ Bug 12835 ]] Adjustments to prevent selectedArea and playedArea to be drawn without taking into account the width of the well
#define PLAYER_MIN_WIDTH 5 * CONTROLLER_HEIGHT + 2 * SELECTION_RECT_WIDTH
#define LIGHTGRAY 1
#define PURPLE 2
#define SOMEGRAY 3
#define DARKGRAY 4

static OXTColor controllercolors[] = {
    
            {0x2222, 0x2222, 0x2222},         /* dark gray */
            {0xFFFF, 0xFFFF, 0xFFFF},         /* white */
};

inline uint64_t _muludiv64(uint64_t p_multiplier, uint64_t p_numerator, uint64_t p_denominator)
{
    return ((p_multiplier * p_numerator) / p_denominator);
}

//////////////////////////////////////////////////////////////////////

// Who opens the windows of the controller (player-popups.h)
static OXTPlayerPopups *s_popups = nil;

void OXTPlayerSetPopups(OXTPlayerPopups *p_popups)
{
	s_popups = p_popups;
}

//////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------------
// Control Implementation
//

#define XANIM_WAIT 10.0
#define XANIM_COMMAND 1024

OXTPlayer::OXTPlayer()
{
	flags |= F_TRAVERSAL_ON;
	nextplayer = nil;
    rect.width = rect.height = 128;
    filename = kOXTEmptyString;
    resolved_filename = kOXTEmptyString;
	istmpfile = False;
	scale = 1.0;
	rate = 1.0;
	lasttime = 0;
	starttime = endtime = MAXUINT4;
    
	disposable = istmpfile = False;
	userCallbackStr = kOXTEmptyString;
	formattedwidth = formattedheight = 0;
	loudness = 100;
    dontuseqt = OXTMultimediaDontUseQT();
    usingqt = False;
    
	m_platform_player = nil;
    
    m_grabbed_part = kOXTPlayerControllerPartUnknown;
    m_was_paused = True;
    m_inside = False;
    m_show_volume = false;
    m_scrub_back_is_pressed = false;
    m_scrub_forward_is_pressed = false;
    m_modify_selection_while_playing = false;
    
	m_left_balance = 100.0;
	m_right_balance = 100.0;
	m_audio_pan = 0.0;
	
    // MW-2014-07-16: [[ Bug ]] Put the player in the list.
    addtoplayers();
}

OXTPlayer::OXTPlayer(const OXTPlayer &sref) : OXTControl(sref)
{
    nextplayer = nil;
    filename = *sref.filename;
    resolved_filename = *sref.resolved_filename;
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
    
    dontuseqt = sref.dontuseqt;
    usingqt = False;
    
	m_platform_player = nil;
    
    m_grabbed_part = kOXTPlayerControllerPartUnknown;
    m_was_paused = True;
    m_inside = False;
    m_show_volume = false;
    m_scrub_back_is_pressed = false;
    m_scrub_forward_is_pressed = false;
    m_modify_selection_while_playing = false;
    
	m_left_balance = sref.m_left_balance;
	m_right_balance = sref.m_right_balance;
	m_audio_pan = sref.m_audio_pan;
	
    // MW-2014-07-16: [[ Bug ]] Put the player in the list.
    addtoplayers();
}

OXTPlayer::~OXTPlayer()
{
    removefromplayers();
    
	if (m_platform_player != nil)
		OXTPlatformPlayerRelease(m_platform_player);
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
    prepare(kOXTEmptyString);
	attachplayer();
}

void OXTPlayer::close()
{
	OXTControl::close();

    s_popups -> CloseVolume();

	if (opened == 0)
	{
		// (The player of a video clip is gone once it has stopped)
		bool t_goes_away = disposable;
		state |= CS_CLOSING;
		if (playstop() && t_goes_away)
			return;
		state &= ~CS_CLOSING;

		detachplayer();

		if (m_platform_player != nil)
		{
			OXTPlatformPlayerRelease(m_platform_player);
			m_platform_player = nullptr;
		}
	}
}

Boolean OXTPlayer::kdown(OXTStringRef p_string, KeySym key)
{
    if ((OXTInputGetModifiers() & MS_SHIFT) != 0)
        handle_shift_kdown(p_string, key);
    else
        handle_kdown(p_string, key);
    
    return True;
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
    
    Boolean t_success;
    t_success = OXTControl::mfocus(x, y);
    if (t_success)
        handle_mfocus(x,y);
    return t_success;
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
                // PM-2014-07-16: [[ Bug 12817 ]] Create selection when click and drag on the well while shift key is pressed
                if ((OXTInputGetModifiers() & MS_SHIFT) != 0)
                    handle_shift_mdown(which);
                else
                    handle_mdown(which);
                // Send mouseDown msg after mdown is passed to the controller, to prevent blocking if the mouseDown handler has an 'answer' command
                message_with_valueref_args(OXTM_mouse_down, OXTSTR("1"));
                OXTscreen -> addtimer(this, OXTM_internal, OXTInterfaceRateSettings() . blink_rate);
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
                if (!p_release && OXTU_point_in_rect(rect, mx, my))
                    message_with_valueref_args(OXTM_mouse_up, OXTSTR("1"));
                else
                    message_with_valueref_args(OXTM_mouse_release, OXTSTR("1"));
                OXTscreen -> cancelmessageobject(this, OXTM_internal);
                handle_mup(which);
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
    // PM-2014-08-11: [[ Bug 13063 ]] Treat a doubledown on the controller as a single mdown
    // PM-2014-10-22: [[ Bug 13752 ]] If on edit mode, treat a doubledown on the controller as a OXTControl::doubledown
    if (hittestcontroller(mx, my) == kOXTPlayerControllerPartUnknown || (which == Button1 && getstack() -> gettool(this) == T_POINTER))
        return OXTControl::doubledown(which);
    if (which == Button1 && getstack() -> gettool(this) == T_BROWSE)
    {
        if ((OXTInputGetModifiers() & MS_SHIFT) != 0)
            handle_shift_mdown(which);
        else
            handle_mdown(which);
    }
    return True;
}

Boolean OXTPlayer::doubleup(uint2 which)
{
    // PM-2014-08-11: [[ Bug 13063 ]] Treat a doubleup on the controller as a single mup
    // PM-2014-10-22: [[ Bug 13752 ]] If on edit mode, treat a doubledown on the controller as a OXTControl::doubledown
    if (hittestcontroller(mx, my) == kOXTPlayerControllerPartUnknown || (which == Button1 && getstack() -> gettool(this) == T_POINTER))
        return OXTControl::doubleup(which);
    if (which == Button1 && getstack() -> gettool(this) == T_BROWSE)
        handle_mup(which);
    return True;
}


OXTRectangle OXTPlayer::GetNativeViewRect(const OXTRectangle &p_object_rect)
{
	return getvideorect(p_object_rect);
}

void OXTPlayer::timer(OXTNameRef mptr, OXTParameter *params)
{
    if (OXTNameIsEqualToCaseless(mptr, OXTM_play_started))
    {
        state &= ~CS_PAUSED;
        redrawcontroller();
    }
    else if (OXTNameIsEqualToCaseless(mptr, OXTM_play_stopped))
    {
        state |= CS_PAUSED;
        redrawcontroller();
        
        m_modify_selection_while_playing = false;
        
        if (disposable)
        {
            playstop();
            return; //obj is already deleted, do not pass msg up.
        }
    }
    else if (OXTNameIsEqualToCaseless(mptr, OXTM_play_paused))
    {
        state |= CS_PAUSED;
        redrawcontroller();
        
        m_modify_selection_while_playing = false;
    }
    else if (OXTNameIsEqualToCaseless(mptr, OXTM_current_time_changed))
    {
        // If params is nil then this did not originate from the player!
        if (params != nil)
        {
            // Update the current time in the parameter and make sure we allow another
            // currentTimeChanged message to be posted.
            state &= ~CS_CTC_PENDING;
            params -> setn_argument(getmoviecurtime());
        }
    }
    else if (OXTNameIsEqualToCaseless(mptr, OXTM_internal))
    {
        handle_mstilldown(Button1);
        OXTscreen -> addtimer(this, OXTM_internal, OXTInterfaceRateSettings() . blink_rate);
    }
    OXTControl::timer(mptr, params);
}

void OXTPlayer::toolchanged(Tool p_new_tool)
{
	if (p_new_tool != T_BROWSE && p_new_tool != T_HELP)
		playpause(True);

	OXTControl::toolchanged(p_new_tool);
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
	OXTMust(newplayer != nil);
	if (attach)
		newplayer->attach(p, invisible);
	return newplayer;
}

// MW-2011-09-23: Ensures the buffering state is consistent with current flags
//   and state.
void OXTPlayer::syncbuffering(OXTContext *p_dc)
{
	bool t_should_buffer;
	
	// MW-2011-09-13: [[ Layers ]] If the layer is dynamic then the player must be buffered.
	t_should_buffer = getstate(CS_SELECTED) || getflag(F_ALWAYS_BUFFER) || getstack() -> getstate(CS_EFFECT) || (p_dc != nil && p_dc -> gettype() != CONTEXT_TYPE_SCREEN) || layer_issprite();
    
    // MW-2014-04-24: [[ Bug 12249 ]] If we are not in browse mode for this object, then it should be buffered.
    t_should_buffer = t_should_buffer || getstack() -> gettool(this) != T_BROWSE;
	
	if (m_platform_player != nil)
		OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyOffscreen, kOXTPlatformPropertyTypeBool, &t_should_buffer);
}

// MW-2007-08-14: [[ Bug 1949 ]] On Windows ensure we load and unload QT if not
//   currently in use.
bool OXTPlayer::getversion(OXTStringRef& r_string)
{
    extern void OXTQTGetVersion(OXTStringRef &r_version);
    OXTQTGetVersion(r_string);
    return true;
}

void OXTPlayer::freetmp()
{
	if (istmpfile)
	{
		OXTS_unlink(*filename);
		filename . Reset(kOXTEmptyString);
	}
}

OXTPlayerDuration OXTPlayer::getmovieloadedtime()
{
    // The platform player leaves the value untouched if it can't get it, so start from 0.
    OXTPlayerDuration loadedtime = 0;
	if (m_platform_player != nil && hasfilename())
		OXTPlatformGetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyLoadedTime, kOXTPlatformPropertyTypePlayerDuration, &loadedtime);
	return loadedtime;
}

OXTPlayerDuration OXTPlayer::getduration() //get movie duration/length
{
	OXTPlatformPlayerDuration duration = 0;
	if (m_platform_player != nil && hasfilename())
		OXTPlatformGetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyDuration, kOXTPlatformPropertyTypePlayerDuration, &duration);
	return duration;
}

OXTPlayerDuration OXTPlayer::gettimescale() //get moive time scale
{
	OXTPlatformPlayerDuration timescale = 0;
	if (m_platform_player != nil && hasfilename())
		OXTPlatformGetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyTimescale, kOXTPlatformPropertyTypePlayerDuration, &timescale);
	return timescale;
}

OXTPlayerDuration OXTPlayer::getmoviecurtime()
{
	OXTPlatformPlayerDuration curtime = 0;
	if (m_platform_player != nil && hasfilename())
		OXTPlatformGetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyCurrentTime, kOXTPlatformPropertyTypePlayerDuration, &curtime);
	return curtime;
}

void OXTPlayer::setcurtime(OXTPlayerDuration newtime, bool notify)
{
    newtime = OXTMin(newtime, getduration());
	lasttime = newtime;
	if (m_platform_player != nil && hasfilename())
    {
		OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyCurrentTime, kOXTPlatformPropertyTypePlayerDuration, &newtime);
        if (notify)
            currenttimechanged();
    }
}

void OXTPlayer::setselection(bool notify)
{
    if (m_platform_player != nil && hasfilename())
	{
        OXTPlatformPlayerDuration t_current_start, t_current_finish;
        OXTPlatformGetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyStartTime, kOXTPlatformPropertyTypePlayerDuration, &t_current_start);
		OXTPlatformGetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyFinishTime, kOXTPlatformPropertyTypePlayerDuration, &t_current_finish);
        
        if (starttime != t_current_start || endtime != t_current_finish)
        {
            OXTPlatformPlayerDuration t_st, t_et;
            if (starttime == MAXUINT4 || endtime == MAXUINT4)
                t_st = t_et = 0;
            else
            {
                t_st = starttime;
                t_et = endtime;
            }
            
            // PM-2014-08-06: [[ Bug 13064 ]] 
            // If we first set StartTime and FinishTime is not set (= 0), then startTime becomes 0 (Since if StartTime > FinishTime then StartTime = FinishTime)
            // For this reason, we first set FinishTime 
            OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyFinishTime, kOXTPlatformPropertyTypePlayerDuration, &t_et);
            OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyStartTime, kOXTPlatformPropertyTypePlayerDuration, &t_st);
            
            if (notify)
                selectionchanged();
            
            // MW-2014-07-22: [[ Bug 12870 ]] Make sure controller rect redrawn when setting selection
            //   by script.
            layer_redrawrect(getcontrollerrect());
        }
        
        if (!m_modify_selection_while_playing)
            playselection(getflag(F_PLAY_SELECTION));
	}
}

void OXTPlayer::setlooping(Boolean loop)
{
	if (m_platform_player != nil && hasfilename())
	{
		bool t_loop;
		t_loop = loop;
		OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyLoop, kOXTPlatformPropertyTypeBool, &t_loop);
	}
}

void OXTPlayer::setdontuseqt(bool noqt)
{
	dontuseqt = noqt;
}

real8 OXTPlayer::getplayrate()
{
    if (rate < MIN_RATE)
        return MIN_RATE;
    else if (rate > MAX_RATE)
        return MAX_RATE;
    else
        return rate;
}

void OXTPlayer::updateplayrate(real8 p_rate)
{
    if (p_rate < MIN_RATE)
        rate = MIN_RATE;
    else if (p_rate > MAX_RATE)
        rate = MAX_RATE;
    else
        rate = p_rate;
}

void OXTPlayer::setplayrate()
{
	if (m_platform_player != nil && hasfilename())
	{
		if (rate == 0.0f)
		{
			// Setting playrate to 0 should pause the player (if playing)
			OXTPlatformStopPlayer(m_platform_player);
		}
		else
		{
			// start / resume at the new rate
			OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyPlayRate, kOXTPlatformPropertyTypeDouble, &rate);
			OXTPlatformStartPlayer(m_platform_player, rate);
		}
	}
    
	if (rate != 0)
    {
        if (getstate(CS_PAUSED))
            timer(OXTM_play_started, nil);
		state = state & ~CS_PAUSED;
    }
	else
    {
        if (!getstate(CS_PAUSED))
            timer(OXTM_play_paused, nil);
		state = state | CS_PAUSED;
    }
    
    redrawcontroller();
}

void OXTPlayer::showbadge(Boolean show)
{
#if 0
	if (m_platform_player != nil)
	{
		bool t_show;
		t_show = show;
		OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyShowBadge, kOXTPlatformPropertyTypeBool, &t_show);
	}
#endif
}

void OXTPlayer::editmovie(Boolean edit)
{

	if (m_platform_player != nil && hasfilename())
	{
		bool t_edit;
		t_edit = edit;
		OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyShowSelection, kOXTPlatformPropertyTypeBool, &t_edit);
	}

}

void OXTPlayer::playselection(Boolean play)
{
	if (m_platform_player != nil && hasfilename())
	{
		bool t_play;
		t_play = play;
		OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyOnlyPlaySelection, kOXTPlatformPropertyTypeBool, &t_play);
	}
}

Boolean OXTPlayer::ispaused()
{
	if (m_platform_player != nil && hasfilename())
		return !OXTPlatformPlayerIsPlaying(m_platform_player);
    
    return True;
}

void OXTPlayer::showcontroller(Boolean show)
{
    // The showController property has changed, this means we must do two things - resize
    // the movie rect and then redraw ourselves to make sure we can see the controller.
    
    if (m_platform_player != nil)
	{
        // PM-2014-05-28: [[ Bug 12524 ]] Resize the rect height to avoid stretching of the movie when showing/hiding controller
        OXTRectangle drect;
        drect = rect;
        
        // MW-2014-07-16: [[ QTSupport ]] We always use our own controller now.
        int t_height;
        t_height = CONTROLLER_HEIGHT;
                
        if (show )
            drect . height += t_height;  // This is the height of the default QTKit controller
        else
            drect . height -= t_height;
        
        layer_setrect(drect, true);
	}
}

////////////////////////////////////////////////////////////////////////////////

// What a player of the system tells goes to the player object that has it

static OXTPlayer *find_player(OXTPlatformPlayerRef p_player)
{
	for(OXTPlayerHandle t_player(OXTPlayer::getplayers()); t_player.IsValid(); t_player = t_player -> getnextplayer())
	{
		if (t_player -> getplatformplayer() == p_player)
            return t_player;
    }
    
    return nil;
}

namespace
{

class EnginePlayerHost : public OXTPlatformPlayerHost
{
public:
	void FrameChanged(OXTPlatformPlayerRef p_player) override
	{
		OXTPlayer *t_player;
		t_player = find_player(p_player);
		if (t_player == nil)
			return;

		t_player -> layer_redrawall();
		OXTPlatformBreakWait();
	}

	void MarkerChanged(OXTPlatformPlayerRef p_player, OXTPlatformPlayerDuration p_time) override
	{
		OXTPlayer *t_player;
		t_player = find_player(p_player);
		if (t_player == nil)
			return;

		t_player -> markerchanged(p_time);
	}

	void CurrentTimeChanged(OXTPlatformPlayerRef p_player) override
	{
		OXTPlayer *t_player;
		t_player = find_player(p_player);
		if (t_player == nil)
			return;

		t_player -> currenttimechanged();
	}

	void Finished(OXTPlatformPlayerRef p_player) override
	{
		OXTPlayer *t_player;
		t_player = find_player(p_player);
		if (t_player == nil)
			return;

		// PM-2016-01-18: [[ Bug 16737 ]] Make sure controller is updated and playstopped msg is sent immediately
		OXTPlatformBreakWait();

		t_player -> layer_redrawall();
		t_player -> moviefinished();
	}

	void BufferUpdated(OXTPlatformPlayerRef p_player) override
	{
		OXTPlayer *t_player;
		t_player = find_player(p_player);
		if (t_player == nil)
			return;

		// Make sure download progress is updated
		OXTPlatformBreakWait();
		t_player -> redrawcontroller();
		// PM-2014-11-20: [[ Bug 14035 ]] Make sure movie frames are shown
		t_player -> layer_redrawall();
	}

	void WaitForEvent(void) override
	{
		OXTObjectGetHost() -> WaitForPlayers(60.0);
	}
};

EnginePlayerHost s_player_host;

}

////////////////////////////////////////////////////////////////////////////////

Boolean OXTPlayer::prepare(OXTStringRef options)
{
	Boolean ok = False;
    
    if (state & CS_PREPARED)
        return True;

   	if (!opened)
		return False;
    
	if (m_platform_player == nil)
    {
        OXTPlatformPlayerSetHost(&s_player_host);
        OXTPlatformCreatePlayer(dontuseqt, m_platform_player);
    }

	if (m_platform_player == nil)
		return False;
		
#if defined(TARGET_PLATFORM_WINDOWS)
	if (!OXTPlatformPlayerSetNativeParentView(m_platform_player, getstack()->getrealwindow()))
		return False;
#endif
	
    // PM-2015-01-26: [[ Bug 14435 ]] Avoid prepending the defaultFolder or the stack folder
    //  to the filename property. Use resolved_filename to set the "internal" absolute path
    OXTAutoStringRef t_resolved_filename;
    bool t_path_resolved = false;
    t_path_resolved = resolveplayerfilename(*filename, &t_resolved_filename);
    
    OXTStringRef t_path;
    t_path = t_path_resolved ? *t_resolved_filename : kOXTEmptyString;
    resolved_filename . Reset(t_path);

    if (OXTStringBeginsWithCString(t_path, (const char_t*)"https:", kOXTStringOptionCompareCaseless)
            // SN-2014-08-14: [[ Bug 13178 ]] Check if the sentence starts with 'http:' instead of 'https'
            || OXTStringBeginsWithCString(t_path, (const char_t*)"http:", kOXTStringOptionCompareCaseless)
            || OXTStringBeginsWithCString(t_path, (const char_t*)"ftp:", kOXTStringOptionCompareCaseless)
            || OXTStringBeginsWithCString(t_path, (const char_t*)"file:", kOXTStringOptionCompareCaseless)
            || OXTStringBeginsWithCString(t_path, (const char_t*)"rtsp:", kOXTStringOptionCompareCaseless))
        OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyURL, kOXTPlatformPropertyTypeOXTString, &t_path);
	else
		OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyFilename, kOXTPlatformPropertyTypeOXTString, &t_path);
	
    if (!hasfilename())
        return True;
    
	OXTRectangle t_movie_rect;
	OXTU_set_rect(t_movie_rect, 0, 0, 0, 0);
	OXTPlatformGetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyMovieRect, kOXTPlatformPropertyTypeRectangle, &t_movie_rect);
    
    // PM-2014-12-17: [[ Bug 14233 ]] If an invalid filename is used then keep the previous dimensions of the player rect instead of displaying only the controller
    // PM-2014-12-17: [[ Bug 14232 ]] Update the result in case a filename is invalid or the file is corrupted
    if (hasinvalidfilename() || !t_path_resolved)
    {
        OXTScriptResultSet("could not create movie reference");
        return False;
    }
	
	resize(t_movie_rect);
	
	bool t_looping, t_play_selection, t_show_selection, t_mirrored;
	
	t_looping = getflag(F_LOOPING);
	t_show_selection = getflag(F_SHOW_SELECTION);
    t_play_selection = getflag(F_PLAY_SELECTION);
    t_mirrored = getflag(F_MIRRORED);
	
	OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyCurrentTime, kOXTPlatformPropertyTypePlayerDuration, &lasttime);
    OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyLoop, kOXTPlatformPropertyTypeBool, &t_looping);
    OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyShowSelection, kOXTPlatformPropertyTypeBool, &t_show_selection);
    OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyMirrored, kOXTPlatformPropertyTypeBool, &t_mirrored);
    
    // PM-2014-08-06: [[ Bug 13104 ]] When new movie is opened then playRate should be set to 0
    rate = 0.0;
    
	setselection(false);
	OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyOnlyPlaySelection, kOXTPlatformPropertyTypeBool, &t_play_selection);
	SynchronizeUserCallbacks();
	
	bool t_offscreen;
	t_offscreen = getflag(F_ALWAYS_BUFFER);
	OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyOffscreen, kOXTPlatformPropertyTypeBool, &t_offscreen);
	
	
	layer_redrawall();
	
	setloudness();
	
	OXTScriptResultClear();
	
	ok = True;
	
	if (ok)
	{
		state |= CS_PREPARED | CS_PAUSED;
	}
    
	return ok;
}

void OXTPlayer::DetachPlayers(OXTStack* p_stack)
{
    for(OXTPlayerHandle t_player = players;
        t_player.IsValid();
        t_player = t_player -> getnextplayer())
    {
        if (t_player -> getstack() == p_stack)
            t_player -> detachplayer();
    }
}

void OXTPlayer::AttachPlayers(OXTStack* p_stack)
{
    for(OXTPlayerHandle t_player = players;
        t_player.IsValid();
        t_player = t_player -> getnextplayer())
    {
        if (t_player -> getstack() == p_stack)
            t_player -> attachplayer();
    }
}

// PM-2014-10-14: [[ Bug 13569 ]] Make sure changes to player are not visible in preOpenCard
void OXTPlayer::attachplayer()
{
    if (m_platform_player == nil)
        return;
	
	if (getflag(F_ALWAYS_BUFFER))
		return;
	
	if (getNativeLayer() != nil)
		return;
	
	SetNativeView(OXTPlatformPlayerGetNativeView(m_platform_player));
}

// PM-2014-10-14: [[ Bug 13569 ]] Make sure changes to player are not visible in preOpenCard
void OXTPlayer::detachplayer()
{
    if (m_platform_player == nil)
        return;
	
	SetNativeView(nil);
}

Boolean OXTPlayer::playstart(OXTStringRef options)
{
	if (!prepare(options) || !hasfilename())
		return False;
    
    // PM-2014-10-21: [[ Bug 13710 ]] Attach the player if not already attached
	attachplayer();
	playpause(False);
	return True;
}

Boolean OXTPlayer::playpause(Boolean on)
{
	if (!(state & CS_PREPARED))
		return False;
    
	Boolean ok;
	ok = False;
    
    if (on)
        m_modify_selection_while_playing = false;
    
	if (m_platform_player != nil)
	{
		if (!on)
        {
            playselection(getflag(F_PLAY_SELECTION) && !m_modify_selection_while_playing);
            // PM-2014-08-06: [[ Bug 13104 ]] Remember existing playrate when starting player after a pause
            double t_rate = 1.0;
            OXTPlatformGetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyPlayRate, kOXTPlatformPropertyTypeDouble, &t_rate);
            rate = t_rate;
			OXTPlatformStartPlayer(m_platform_player, rate);
		}
        else
        {
			OXTPlatformStopPlayer(m_platform_player);
            // PM-2014-08-06: [[ Bug 13104 ]] Make sure playRate is zero when player is paused
            rate = 0.0;
        }
		ok = True;
	}
	
	if (ok)
    {
        if (getstate(CS_PAUSED) && !on)
            timer(OXTM_play_started, nil);
        else if (!getstate(CS_PAUSED) && on)
            timer(OXTM_play_paused, nil);
		setstate(on, CS_PAUSED);
        
        redrawcontroller();
    }
    
	return ok;
}

void OXTPlayer::playstepforward()
{
	if (!getstate(CS_PREPARED))
		return;
    
	if (m_platform_player != nil)
		OXTPlatformStepPlayer(m_platform_player, 1);
}


void OXTPlayer::playstepback()
{
	if (!getstate(CS_PREPARED))
		return;
	
	if (m_platform_player != nil)
		OXTPlatformStepPlayer(m_platform_player, -1);
}

Boolean OXTPlayer::playstop()
{
	formattedwidth = formattedheight = 0;
	if (!getstate(CS_PREPARED))
		return False;
    
	state &= ~(CS_PREPARED | CS_PAUSED);
	lasttime = 0;
    
    m_modify_selection_while_playing = false;
	
    // PM-2014-10-21: [[ Bug 13710 ]] Detach the player only if already attached
	if (m_platform_player != nil)
	{
		OXTPlatformStopPlayer(m_platform_player);

		detachplayer();
	}
    
    redrawcontroller();
    
	freetmp();
    
	if (disposable)
		delete this;
    
	return True;
}


void OXTPlayer::setfilename(OXTStringRef vcname,
                           OXTStringRef fname, Boolean istmp)
{
	// AL-2014-05-27: [[ Bug 12517 ]] Incoming strings can be nil
	filename . Reset(fname != nil ? fname : kOXTEmptyString);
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
    
    OXTRectangle t_bounds;
	OXTU_set_rect(t_bounds, 0, 0, 0, 0);
	if (m_platform_player != nil)
		OXTPlatformGetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyMovieRect, kOXTPlatformPropertyTypeRectangle, &t_bounds);
	
	// IM-2016-04-22: [[ WindowsPlayer ]] Return player rect required to display video at preferred size
	return getplayerrectforvideorect(t_bounds);
}

uint2 OXTPlayer::getloudness()
{
	if (getstate(CS_PREPARED))
		if (m_platform_player != nil)
			OXTPlatformGetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyVolume, kOXTPlatformPropertyTypeUInt16, &loudness);
	return loudness;
}

OXTColor OXTPlayer::getcontrollerfontcolor()
{
    // Default controller font color (darkgray)
    return controllercolors[0];
}

// PM-2014-09-16: [[ Bug 12834 ]] Allow setting the color of controller icons (backcolor property of player)
OXTColor OXTPlayer::getcontrollericoncolor()
{
    uint2 i;
    if (getcindex(DI_BACK, i))
        return colors[i];
    
    // Default controller icons color (white)
    return controllercolors[1];
}

// PM-2014-09-16: [[ Bug 13390 ]] use the OXTObject colors list since we are using the standard color prop names, so no extra stuff needs to be saved
OXTColor OXTPlayer::getcontrollermaincolor()
{
    uint2 i;
    if (getcindex(DI_HILITE, i))
        return colors[i];
    
    // Default controller played area color (platform default - light blue)
    return OXTInterfaceSystemColorSettings() . hilite_color;
}

// PM-2014-09-16: [[ Bug 13391 ]] Changed default forecolor
OXTColor OXTPlayer::getcontrollerselectedareacolor()
{
    uint2 i;
    if (getcindex(DI_FORE, i))
        return colors[i];
    
    // Default controller selected area color (platform default - light gray)
    return OXTInterfaceSystemColorSettings() . selection_handle_color;
}

void OXTPlayer::updateloudness(int2 newloudness)
{
    loudness = newloudness;
}

void OXTPlayer::setloudness()
{
	if (state & CS_PREPARED)
		if (m_platform_player != nil)
			OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyVolume, kOXTPlatformPropertyTypeUInt16, &loudness);
}

double OXTPlayer::getleftbalance()
{
	if (state & CS_PREPARED)
		if (m_platform_player != nil)
			OXTPlatformGetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyLeftBalance, kOXTPlatformPropertyTypeDouble, &m_left_balance);
	return m_left_balance;
}

void OXTPlayer::setleftbalance(double p_left_balance)
{
	m_left_balance = p_left_balance;
	if (state & CS_PREPARED)
		if (m_platform_player != nil)
			OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyLeftBalance, kOXTPlatformPropertyTypeDouble, &m_left_balance);
}

double OXTPlayer::getrightbalance()
{
	if (state & CS_PREPARED)
		if (m_platform_player != nil)
			OXTPlatformGetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyRightBalance, kOXTPlatformPropertyTypeDouble, &m_right_balance);
	return m_right_balance;
}

void OXTPlayer::setrightbalance(double p_right_balance)
{
	m_right_balance = p_right_balance;
	if (state & CS_PREPARED)
		if (m_platform_player != nil)
			OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyRightBalance, kOXTPlatformPropertyTypeDouble, &m_right_balance);
}

double OXTPlayer::getaudiopan()
{
	if (state & CS_PREPARED)
		if (m_platform_player != nil)
			OXTPlatformGetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyPan, kOXTPlatformPropertyTypeDouble, &m_audio_pan);
	return m_audio_pan;
}

void OXTPlayer::setaudiopan(double p_pan)
{
	m_audio_pan = p_pan;
	if (state & CS_PREPARED)
		if (m_platform_player != nil)
			OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyPan, kOXTPlatformPropertyTypeDouble, &m_audio_pan);
}

void OXTPlayer::setenabledtracks(uindex_t p_count, uint32_t *p_tracks_id)
{
	if (getstate(CS_PREPARED))
		if (m_platform_player != nil)
		{
			uindex_t t_track_count;
			OXTPlatformCountPlayerTracks(m_platform_player, t_track_count);
			for(uindex_t i = 0; i < t_track_count; i++)
			{
				bool t_enabled;
				t_enabled = false;
				OXTPlatformSetPlayerTrackProperty(m_platform_player, i, kOXTPlatformPlayerTrackPropertyEnabled, kOXTPlatformPropertyTypeBool, &t_enabled);
			}
			
            for (uindex_t i = 0; i < p_count; i++)
            {
				// If the list of enabledtracks we set contains 0 (empty), just skip it
				if (p_tracks_id[i] == 0)
					continue;
					
                uindex_t t_index;
                if (!OXTPlatformFindPlayerTrackWithId(m_platform_player, p_tracks_id[i], t_index))
                    return;
                
                bool t_enabled;
                t_enabled = true;
                OXTPlatformSetPlayerTrackProperty(m_platform_player, t_index, kOXTPlatformPlayerTrackPropertyEnabled, kOXTPlatformPropertyTypeBool, &t_enabled);
            }
            
			OXTRectangle t_movie_rect;
			OXTU_set_rect(t_movie_rect, 0, 0, 0, 0);
			OXTPlatformGetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyMovieRect, kOXTPlatformPropertyTypeRectangle, &t_movie_rect);
			OXTRectangle trect = resize(t_movie_rect);
			if (flags & F_SHOW_BORDER)
				trect = OXTU_reduce_rect(trect, -borderwidth);
			setrect(trect);
		}
}

OXTRectangle OXTPlayer::resize(OXTRectangle movieRect)
{
	OXTRectangle trect = rect;
	
	// MW-2011-10-24: [[ Bug 9800 ]] Store the current rect for layer notification.
	OXTRectangle t_old_rect;
	t_old_rect = rect;
	
	// MW-2011-10-01: [[ Bug 9762 ]] These got inverted sometime.
	formattedheight = movieRect.height;
	formattedwidth = movieRect.width;
	
	if (!(flags & F_LOCK_LOCATION))
	{
		if (formattedheight == 0)
		{ // audio clip
			trect.height = CONTROLLER_HEIGHT;
			rect = trect;
		}
		else
		{
			// IM-2016-04-22: [[ WindowsPlayer ]] Use convenience method to get required player rect,
			//   centered on the current rect.
			trect = OXTU_center_rect(trect, getplayerrectforvideorect(movieRect));
			rect = trect;
		}
	}
	else
		if (flags & F_SHOW_BORDER)
			trect = OXTU_reduce_rect(trect, borderwidth);
	
	// MW-2011-10-24: [[ Bug 9800 ]] If the rect has changed, notify the layer.
	if (!OXTU_equal_rect(rect, t_old_rect))
	{
		layer_rectchanged(t_old_rect, true);
		geometrychanged(rect);
	}
	
	return trect;
}


void OXTPlayer::setcallbacks(OXTStringRef p_callbacks)
{
    userCallbackStr . Reset(p_callbacks);
    SynchronizeUserCallbacks();
}

void OXTPlayer::setmoviecontrollerid(integer_t p_id)
{    
}

integer_t OXTPlayer::getmoviecontrollerid()
{
    // COCOA-TODO
    return (integer_t)NULL;
}

integer_t OXTPlayer::getmediatypes()
{
    if (m_platform_player != nil)
    {
        OXTPlatformPlayerMediaTypes t_types;
        OXTPlatformGetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyMediaTypes, kOXTPlatformPropertyTypePlayerMediaTypes, &t_types);

        return t_types;
    }
    
    return 0;
}

uinteger_t OXTPlayer::getcurrentnode()
{
    uint2 i = 0;
    if (m_platform_player != nil)
        OXTPlatformGetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyQTVRNode, kOXTPlatformPropertyTypeUInt16, &i);
    return i;
}

bool OXTPlayer::changecurrentnode(uinteger_t p_node_id)
{
    if (m_platform_player != nil)
    {
        OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyQTVRNode, kOXTPlatformPropertyTypeUInt16, &p_node_id);
        return true;
    }
    return false;
}

real8 OXTPlayer::getpan()
{
    real8 pan = 0.0;
    if (m_platform_player != nil)
        OXTPlatformGetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyQTVRPan, kOXTPlatformPropertyTypeDouble, &pan);
    return pan;
}

bool OXTPlayer::changepan(real8 pan)
{
    if (m_platform_player != nil)
        OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyQTVRPan, kOXTPlatformPropertyTypeDouble, &pan);
    
    return isbuffering();
}

real8 OXTPlayer::gettilt()
{
    real8 tilt = 0.0;
    if (m_platform_player != nil)
        OXTPlatformGetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyQTVRTilt, kOXTPlatformPropertyTypeDouble, &tilt);
    return tilt;
}

bool OXTPlayer::changetilt(real8 tilt)
{
    if (m_platform_player != nil)
        OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyQTVRTilt, kOXTPlatformPropertyTypeDouble, &tilt);
    return isbuffering();
}

real8 OXTPlayer::getzoom()
{
    real8 zoom = 0.0;
    if (m_platform_player != nil)
        OXTPlatformGetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyQTVRZoom, kOXTPlatformPropertyTypeDouble, &zoom);
    return zoom;
}

bool OXTPlayer::changezoom(real8 zoom)
{
    if (m_platform_player != nil)
        OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyQTVRZoom, kOXTPlatformPropertyTypeDouble, &zoom);
    return isbuffering();
}

void OXTPlayer::gettracks(OXTStringRef &r_tracks)
{
    if (getstate(CS_PREPARED) && m_platform_player != nil)
	{
		uindex_t t_track_count;
		OXTPlatformCountPlayerTracks(m_platform_player, t_track_count);
        OXTAutoListRef t_tracks_list;
        bool t_success = OXTListCreateMutable('\n', &t_tracks_list);
        
        for(uindex_t i = 0; t_success && i < t_track_count; i++)
        {
            OXTAutoStringRef t_track;
            OXTAutoStringRef t_name;
            
            uint32_t t_id;
            uint32_t t_offset, t_duration;
            OXTPlatformGetPlayerTrackProperty(m_platform_player, i, kOXTPlatformPlayerTrackPropertyId, kOXTPlatformPropertyTypeUInt32, &t_id);
            OXTPlatformGetPlayerTrackProperty(m_platform_player, i, kOXTPlatformPlayerTrackPropertyMediaTypeName, kOXTPlatformPropertyTypeNativeCString, &(&t_name));
            OXTPlatformGetPlayerTrackProperty(m_platform_player, i, kOXTPlatformPlayerTrackPropertyOffset, kOXTPlatformPropertyTypeUInt32, &t_offset);
            OXTPlatformGetPlayerTrackProperty(m_platform_player, i, kOXTPlatformPlayerTrackPropertyDuration, kOXTPlatformPropertyTypeUInt32, &t_duration);
            t_success = OXTStringFormat(&t_track, "%u,%@,%u,%u", t_id, *t_name, t_offset, t_duration) &&
                OXTListAppend(*t_tracks_list, *t_track);
        }
        if (!t_success || !OXTListCopyAsString(*t_tracks_list, r_tracks))
        {
            OXTNoMemoryTellScript();
            r_tracks = OXTValueRetain(kOXTEmptyString);
        }
    }
    // PM-2015-04-22: [[ Bug 15264 ]] In case of invalid/non-existent file, return empty (as in LC 6.7.x)
    else
        r_tracks = OXTValueRetain(kOXTEmptyString);
}

uinteger_t OXTPlayer::gettrackcount()
{
    uint2 i = 0;
    if (m_platform_player != nil)
    {
        uindex_t t_count;
        OXTPlatformCountPlayerTracks(m_platform_player, t_count);
        i = t_count;
    }
    return i;
}

void OXTPlayer::getnodes(OXTStringRef &r_nodes)
{
	// COCOA-TODO: OXTPlayer::getnodes();
    r_nodes = OXTValueRetain(kOXTEmptyString);
}

void OXTPlayer::gethotspots(OXTStringRef &r_nodes)
{
	// COCOA-TODO: OXTPlayer::gethotspots();
    r_nodes = OXTValueRetain(kOXTEmptyString);
}

void OXTPlayer::getconstraints(OXTMultimediaQTVRConstraints &r_constraints)
{
    // Not every platform player supports QTVR, so return zeroed constraints if it doesn't.
    OXTMemoryClear(&r_constraints, sizeof(r_constraints));
    if (m_platform_player != nil)
        OXTPlatformGetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyQTVRConstraints, kOXTPlatformPropertyTypePlayerQTVRConstraints, (OXTPlatformPlayerQTVRConstraints*)&(r_constraints));
}

void OXTPlayer::getenabledtracks(uindex_t &r_count, uint32_t *&r_tracks_id)
{
    OXTAutoArray<uint32_t> t_track_ids;
    
    if (m_platform_player != nil)
    {
        uindex_t t_track_count;
        OXTPlatformCountPlayerTracks(m_platform_player, t_track_count);
        
        for(uindex_t i = 0; i < t_track_count; i++)
        {
            uint32_t t_id;
            bool t_enabled;
            OXTPlatformGetPlayerTrackProperty(m_platform_player, i, kOXTPlatformPlayerTrackPropertyId, kOXTPlatformPropertyTypeUInt32, &t_id);
            OXTPlatformGetPlayerTrackProperty(m_platform_player, i, kOXTPlatformPlayerTrackPropertyEnabled, kOXTPlatformPropertyTypeBool, &t_enabled);
            if (t_enabled)
                OXTOrTellScript(t_track_ids . Push(t_id));
        }
    }
    
    t_track_ids . Take(r_tracks_id, r_count);
}

void OXTPlayer::updatevisibility()
{
}

void OXTPlayer::updatetraversal()
{
    // Does nothing on platform implementation
}

//
// End of virtual OXTPlayerInterface's functions
////////////////////////////////////////////////////////////////////////////////

void OXTPlayer::markerchanged(OXTPlatformPlayerDuration p_time)
{
    // Search for the first marker with the given time, and dispatch the message.
    for(uindex_t i = 0; i < m_callbacks . Size(); i++)
        if (p_time == m_callbacks[i] . time)
        {
            OXTExecContext ctxt(nil, nil, nil);
            
            OXTParameter *t_param;
            t_param = new (nothrow) OXTParameter;
            OXTMust(t_param != nil);
            t_param -> set_argument(ctxt, *m_callbacks[i] . parameter);
            OXTscreen -> addmessage(this, *m_callbacks[i] . message, 0, t_param);
            
            // MW-2014-08-25: [[ Bug 13267 ]] Make sure we terminate the current wait so updates and messages get sent.
            OXTPlatformBreakWait();
        }
}

void OXTPlayer::selectionchanged(void)
{
    timer(OXTM_selection_changed, nil);
}

void OXTPlayer::currenttimechanged(void)
{
    if (m_modify_selection_while_playing)
    {
        if ((OXTInputGetModifiers() & MS_SHIFT) == 0)
            playpause(True);
        
        OXTPlayerDuration t_current_time;
        t_current_time = getmoviecurtime();
        
        if (t_current_time < endtime && t_current_time > starttime)
            starttime = t_current_time;
        if (t_current_time > endtime)
            endtime = t_current_time;
        
        setselection(true);
    }
    
    // FG-2014-08-14: [[ Bug 13099 ]] redrawcontroller () should be called before currenttimechanged message is sent, or else player becomes unresponsive if alwaysbuffer is true
    redrawcontroller();
    
    // PM-2014-05-26: [[Bug 12512]] Make sure we pass the param to the currenttimechanged message
    if (!getstate(CS_CTC_PENDING))
    {
        state |= CS_CTC_PENDING;
        
        OXTParameter *t_param;
        t_param = new (nothrow) OXTParameter;
        OXTMust(t_param != nil);
        t_param -> setn_argument(getmoviecurtime());
        OXTscreen -> addmessage(this, OXTM_current_time_changed, 0, t_param);
        
        // MW-2014-08-25: [[ Bug 13267 ]] Make sure we terminate the current wait so updates and messages get sent.
        OXTPlatformBreakWait();
    }
}

void OXTPlayer::moviefinished(void)
{
    // PM-2014-08-06: [[ Bug 13104 ]] Set rate to zero when movie finish
    rate = 0.0;
    // PM-2014-12-02: [[ Bug 14141 ]] Delay the playStopped message to prevent IDE hang in case where the player's filename is set in the playStopped message (AVFoundation does not like nested callbacks)
    OXTscreen -> delaymessage(this, OXTM_play_stopped);
}

void OXTPlayer::SynchronizeUserCallbacks(void)
{
    if (m_platform_player == nil)
        return;
    
    // Free the existing callback table.
    m_callbacks . Delete();
    
    // Now reparse the callback string and build the table.
    OXTAutoStringRef t_callback;
    t_callback = *userCallbackStr;
    
    uindex_t t_start_index, t_length;
    
	if (OXTStringIsEmpty(*t_callback))
		t_length = 0;
	else
		t_length = OXTStringGetLength(*t_callback);
	
    t_start_index = 0;
    
	while (t_start_index < t_length)
	{
		uindex_t t_comma_index, t_callback_index, t_end_index;
		if (!OXTStringFirstIndexOfChar(*t_callback, ',', t_start_index, kOXTStringOptionCompareExact, t_comma_index))
		{
            //search ',' as separator
			return;
		}
		
        // AL-2014-07-31: [[ Bug 12936 ]] Callbacks are one per line
        if (!OXTStringFirstIndexOfChar(*t_callback, '\n', t_comma_index + 1, kOXTStringOptionCompareExact, t_end_index))
            t_end_index = OXTStringGetLength(*t_callback);
        
        // SN-2014-07-28: [[ Bug 12984 ]] OXTNumberParseOffset expects the string to finish after the number
        OXTAutoStringRef t_callback_substring;
        if (!m_callbacks . Extend(m_callbacks . Size() + 1) ||
            !OXTStringCopySubstring(*t_callback, OXTRangeMakeMinMax(t_start_index, t_comma_index), &t_callback_substring))
            break;
        OXTPlayerCallback& t_entry = m_callbacks[m_callbacks . Size() - 1];
        
        // Converts the first part to a number.
        // SN-2014-07-28: [[ Bug 12984 ]] Mimic the strtol behaviour in case of a parsing failure
        // OXT-Beyond: one below zero comes at the beginning, as it always did on Apple's
        //   processors. (On the others it became a time that no film has, and none of the
        //   callbacks after it came.)
        OXTAutoNumberRef t_number;
        real64_t t_time = OXTNumberParse(*t_callback_substring, &t_number) ? OXTNumberFetchAsReal(*t_number) : 0;
        t_entry . time = !(t_time > 0) ? 0 : t_time < 18446744073709551616.0 ? (OXTPlayerDuration)t_time : UINT64_MAX;
        
        t_callback_index = t_comma_index + 1;
        while (isspace(OXTStringGetCharAtIndex(*t_callback, t_callback_index))) //strip off preceding and trailing blanks
            ++t_callback_index;
        
        // See whether we can find a parameter for this callback
        uindex_t t_space_index;
        t_space_index = t_callback_index;
        
        while (t_space_index < t_end_index && !isspace(OXTStringGetCharAtIndex(*t_callback, t_space_index)))
            ++t_space_index;
        
        // If no parameter is specified, use the time.
        OXTAutoStringRef t_message, t_param;
        if (!OXTStringCopySubstring(*t_callback, OXTRangeMakeMinMax(t_callback_index, t_space_index), &t_message) ||
            !OXTNameCreate(*t_message, &t_entry . message) ||
            !(t_space_index < t_end_index
                ? OXTStringCopySubstring(*t_callback, OXTRangeMakeMinMax(t_space_index, t_end_index), &t_param)
                : OXTStringCopy(*t_callback_substring, &t_param)) ||
            !OXTNameCreate(*t_param, &t_entry . parameter))
            break;
		
        // Skip to the next callback, if there is one
        t_start_index = t_end_index + 1;
	}
    
    OXTPlatformPlayerDurationArray t_markers;
    OXTAutoArray<OXTPlatformPlayerDuration> t_marker_times;
    if (t_start_index < t_length || !t_marker_times . New(m_callbacks . Size()))
    {
        // (without some of them it would seem that the others are all there are)
        m_callbacks . Delete();
        OXTNoMemoryTellScript();
        return;
    }
    
    if (!hasfilename())
        return;
    
    // Now set the markers in the player so that we get notified.
    for(uindex_t i = 0; i < m_callbacks . Size(); i++)
        t_marker_times[i] = m_callbacks[i] . time;
    t_markers . ptr = t_marker_times . Ptr();
    t_markers . count = t_marker_times . Size();
    OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyMarkers, kOXTPlatformPropertyTypePlayerDurationArray, &t_markers);
}

Boolean OXTPlayer::isbuffering(void)
{
	if (m_platform_player == nil || !hasfilename())
		return false;
	
	bool t_buffering;
	OXTPlatformGetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyOffscreen, kOXTPlatformPropertyTypeBool, &t_buffering);
	
	return t_buffering;
}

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
    
    //if (!(state & CS_CLOSING))
		//prepare(OXTnullstring);
	
	if (m_platform_player != nil && hasfilename())
	{
        // SN-2014-08-25: [[ Bug 13187 ]] syncbuffering relocated
        //syncbuffering(dc);
        
		bool t_offscreen;
		OXTPlatformGetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyOffscreen, kOXTPlatformPropertyTypeBool, &t_offscreen);
		
		if (t_offscreen)
		{
			// IM-2016-04-22: [[ WindowsPlayer ]] Get rect in which to display video content.
			OXTRectangle trect;
			trect = getvideorect(rect);
			
			OXTImageDescriptor t_image;
			OXTMemoryClear(&t_image, sizeof(t_image));
			t_image.filter = kOXTGImageFilterNone;
            
			OXTRectangle t_transformed_rect;
			t_transformed_rect = OXTRectangleGetTransformedBounds(trect, dc->getdevicetransform());
			
			// IM-2014-05-14: [[ ImageRepUpdate ]] Wrap locked bitmap in OXTGImage
			OXTImageBitmap *t_bitmap = nil;
			
			if (OXTPlatformLockPlayerBitmap(m_platform_player, OXTGIntegerSizeMake(t_transformed_rect.width, t_transformed_rect.height), t_bitmap))
			{
				OXTGRaster t_raster = OXTImageBitmapGetOXTGRaster(t_bitmap, true);
				
				// SN-2014-08-25: [[ Bug 13187 ]] We need to copy the raster
				if (dc -> gettype() == CONTEXT_TYPE_PRINTER)
					OXTGImageCreateWithRaster(t_raster, t_image.image);
				else
					OXTGImageCreateWithRasterNoCopy(t_raster, t_image.image);
				
				if (t_image . image != nil)
				{
					// IM-2017-05-11: [[ Bug 18939 ]] Set x/y scales for image, which may be scaled.
					t_image.x_scale = OXTGFloat(OXTGImageGetWidth(t_image.image)) / OXTGFloat(trect.width);
					t_image.y_scale = OXTGFloat(OXTGImageGetHeight(t_image.image)) / OXTGFloat(trect.height);
					dc -> drawimage(t_image, 0, 0, trect.width, trect.height, trect.x, trect.y);
				}
				
				OXTGImageRelease(t_image.image);
				OXTPlatformUnlockPlayerBitmap(m_platform_player, t_bitmap);
			}
			else
			{
				dc->setbackground(OXTscreen->zero_pixel);
				dc->fillrect(trect);
			}
		}
	}
 
    // Draw our controller
    if (getflag(F_SHOW_CONTROLLER))
    {
        drawcontroller(dc);
    }
    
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


void OXTPlayer::drawcontroller(OXTDC *dc)
{
    OXTRectangle t_rect;
    t_rect = getcontrollerrect();
    
    // Adjust to cover empty pixels
    t_rect . x --;
    t_rect . y --;
    t_rect . width ++;
    t_rect . height ++;
    
    // SN-2014-08-25: [[ Bug 13187 ]] We need to clip to the size of the controller
    dc -> save();
    dc -> cliprect(t_rect);
    
    OXTGContextRef t_gcontext = nil;
    dc -> lockgcontext(t_gcontext);
    
    // SN-2014-08-25: [[ Bug 13187 ]] Fill up the controller background color after clipping
    OXTGContextAddRectangle(t_gcontext, OXTRectangleToOXTGRectangle(t_rect));
    OXTGContextSetFillRGBAColor(t_gcontext, (getcontrollerfontcolor() . red / 255.0) / 257.0, (getcontrollerfontcolor() . green / 255.0) / 257.0, (getcontrollerfontcolor() . blue / 255.0) / 257.0, 1.0f);
    OXTGContextFill(t_gcontext);
    
    drawControllerVolumeButton(t_gcontext);
    
    drawControllerPlayPauseButton(t_gcontext);
    drawControllerWellButton(t_gcontext);
    drawControllerBufferedAreaButton(t_gcontext);
    
    // PM-2014-07-15 [[ Bug 12818 ]] If the duration of the selection is 0 then selection handles are invisible
    if (getflag(F_SHOW_SELECTION) && endtime - starttime != 0)
    {
        drawControllerSelectedAreaButton(t_gcontext);
    }
    
    drawControllerScrubForwardButton(t_gcontext);
    drawControllerScrubBackButton(t_gcontext);
    
    drawControllerPlayedAreaButton(t_gcontext);
    
    // PM-2014-07-15 [[ Bug 12818 ]] If the duration of the selection is 0 then selection handles are invisible
    if (getflag(F_SHOW_SELECTION) && endtime - starttime != 0)
    {
        drawControllerSelectionStartButton(t_gcontext);
        drawControllerSelectionFinishButton(t_gcontext);
    }
    
    drawControllerThumbButton(t_gcontext);
    
    dc -> unlockgcontext(t_gcontext);
    
    // SN-2014-08-25: [[ Bug 13187 ]] Restore the context to its previous state
    dc -> restore();
}

void OXTPlayer::drawControllerVolumeButton(OXTGContextRef p_gcontext)
{
    OXTRectangle t_rect;
    t_rect = getcontrollerrect();
    OXTRectangle t_volume_rect = getcontrollerpartrect(t_rect, kOXTPlayerControllerPartVolume);
        
    if (m_show_volume)
    {
        OXTGContextAddRectangle(p_gcontext, OXTRectangleToOXTGRectangle(t_volume_rect));
        OXTGContextSetFillRGBAColor(p_gcontext, (getcontrollermaincolor() . red / 255.0) / 257.0, (getcontrollermaincolor() . green / 255.0) / 257.0, (getcontrollermaincolor() . blue / 255.0) / 257.0, 1.0f);
        OXTGContextFill(p_gcontext);
    }
    
    OXTGContextSetFillRGBAColor(p_gcontext, (getcontrollericoncolor() . red / 255) / 257.0, (getcontrollericoncolor() . green / 255) / 257.0, (getcontrollericoncolor() . blue / 255) / 257.0, 1.0f);

    OXTGContextSetShouldAntialias(p_gcontext, true);
    
    OXTGContextBeginPath(p_gcontext);
    OXTGContextMoveTo(p_gcontext, OXTRectangleScalePoints(t_volume_rect, 0.28f , 0.4f));
    OXTGContextLineTo(p_gcontext, OXTRectangleScalePoints(t_volume_rect, 0.28f , 0.6f));
    OXTGContextLineTo(p_gcontext, OXTRectangleScalePoints(t_volume_rect, 0.4f , 0.6f));
    OXTGContextLineTo(p_gcontext, OXTRectangleScalePoints(t_volume_rect, 0.5f , 0.7f));
    OXTGContextLineTo(p_gcontext, OXTRectangleScalePoints(t_volume_rect, 0.5f , 0.3f));
    OXTGContextLineTo(p_gcontext, OXTRectangleScalePoints(t_volume_rect, 0.4f , 0.4f));
    OXTGContextCloseSubpath(p_gcontext);
    OXTGContextFill(p_gcontext);
    
    if (getloudness() > 30)
    {
        OXTGContextMoveTo(p_gcontext, OXTRectangleScalePoints(t_volume_rect, 0.6f , 0.4f));
        OXTGContextLineTo(p_gcontext, OXTRectangleScalePoints(t_volume_rect, 0.6f , 0.6f));
    }
    
    if (getloudness() > 60)
    {
        OXTGContextMoveTo(p_gcontext, OXTRectangleScalePoints(t_volume_rect, 0.7f , 0.35f));
        OXTGContextLineTo(p_gcontext, OXTRectangleScalePoints(t_volume_rect, 0.7f , 0.65f));
    }
    
    if (getloudness() > 95)
    {
        OXTGContextMoveTo(p_gcontext, OXTRectangleScalePoints(t_volume_rect, 0.8f , 0.3f));
        OXTGContextLineTo(p_gcontext, OXTRectangleScalePoints(t_volume_rect, 0.8f , 0.7f));
    }
    
    OXTGContextSetStrokeRGBAColor(p_gcontext, (getcontrollericoncolor() . red / 255) / 257.0, (getcontrollericoncolor() . green / 255) / 257.0, (getcontrollericoncolor() . blue / 255) / 257.0, 1.0f);

    OXTGContextSetStrokeWidth(p_gcontext, t_volume_rect . width / 20.0 );
    OXTGContextStroke(p_gcontext);
}

void OXTPlayer::drawControllerPlayPauseButton(OXTGContextRef p_gcontext)
{
    OXTRectangle t_rect;
    t_rect = getcontrollerrect();
    OXTRectangle t_playpause_rect = getcontrollerpartrect(t_rect, kOXTPlayerControllerPartPlay);
    OXTGContextSetShouldAntialias(p_gcontext, true);
    
    if (ispaused())
    {
        OXTGContextMoveTo(p_gcontext, OXTRectangleScalePoints(t_playpause_rect, 0.35f, 0.3f));
        OXTGContextLineTo(p_gcontext, OXTRectangleScalePoints(t_playpause_rect, 0.35f, 0.7f));
        OXTGContextLineTo(p_gcontext, OXTRectangleScalePoints(t_playpause_rect, 0.68f, 0.5f));
        OXTGContextCloseSubpath(p_gcontext);
    }
    
    else
    {
        OXTGRectangle t_grect1, t_grect2;
        
        t_grect1 = OXTGRectangleMake(t_playpause_rect . x + 0.3 * t_playpause_rect . width, t_playpause_rect . y + 0.3 * t_playpause_rect . height, 0.15 * t_playpause_rect . width, 0.4 * t_playpause_rect . height);
        OXTGContextAddRectangle(p_gcontext, t_grect1);
        
        t_grect2 = OXTGRectangleMake(t_playpause_rect . x + 0.55 * t_playpause_rect . width, t_playpause_rect . y + 0.3 * t_playpause_rect . height, 0.15 * t_playpause_rect . width, 0.4 * t_playpause_rect . height);
        OXTGContextAddRectangle(p_gcontext, t_grect2);
        
    }
    
    OXTGContextSetFillRGBAColor(p_gcontext, (getcontrollericoncolor() . red / 255) / 257.0, (getcontrollericoncolor() . green / 255) / 257.0, (getcontrollericoncolor() . blue / 255) / 257.0, 1.0f);
    OXTGContextFill(p_gcontext);
}

void OXTPlayer::drawControllerWellButton(OXTGContextRef p_gcontext)
{
    OXTRectangle t_rect;
    t_rect = getcontrollerrect();
    OXTRectangle t_drawn_well_rect = getcontrollerpartrect(t_rect, kOXTPlayerControllerPartWell);
    // Adjust to look prettier. The same settings for y and height should apply to kOXTPlayerControllerPartSelectedArea and kOXTPlayerControllerPartPlayedArea
    t_drawn_well_rect . y = t_drawn_well_rect . y + 2 * CONTROLLER_HEIGHT / 5;
    t_drawn_well_rect . height = CONTROLLER_HEIGHT / 5;
    
    // PM-2014-07-17: [[ Bug 12833 ]] Reduce the length of the drawn well so as to fix alignment issues with the start/end point of selectedArea and playedArea 
    t_drawn_well_rect . x += 4;
    t_drawn_well_rect . width -= 10;
    
    OXTGBitmapEffects t_effects = OXTGBitmapEffects();
    t_effects . has_inner_shadow = true;

    OXTGShadowEffect t_inner_shadow;
    t_inner_shadow . color = OXTGColorMakeRGBA(OXTGFloat(56.0 / 255.0), OXTGFloat(56.0 / 255.0), OXTGFloat(56.0 / 255.0), OXTGFloat(56.0 / 255.0));
    t_inner_shadow . blend_mode = kOXTGBlendModeClear;
    t_inner_shadow . size = 0;
    t_inner_shadow . spread = 0;
    
    OXTGFloat t_x_offset, t_y_offset;
    int t_distance = t_drawn_well_rect . height / 5;
    
    // Make sure we always have an inner shadow
    if (t_distance == 0)
        t_distance = 1;
    
    OXTGraphicsContextAngleAndDistanceToXYOffset(270, t_distance, t_x_offset, t_y_offset);
    
    t_inner_shadow . x_offset = t_x_offset;
    t_inner_shadow . y_offset = t_y_offset;
    t_inner_shadow . knockout = false;
    
    t_effects . inner_shadow = t_inner_shadow;
  
    OXTGContextSetShouldAntialias(p_gcontext, true);
    
    OXTGContextSetFillRGBAColor(p_gcontext, 0.0f, 0.0f, 0.0f, 1.0f); // BLACK
    OXTGRectangle t_rounded_rect = OXTRectangleToOXTGRectangle(t_drawn_well_rect);
    
    OXTGContextAddRoundedRectangle(p_gcontext, t_rounded_rect, OXTGSizeMake(10, 10));
    
    OXTGContextBeginWithEffects(p_gcontext, t_rounded_rect, t_effects);
    
    OXTGContextFill(p_gcontext);

    /////////////////////////////////////////
    /* TODO: Update this ugly way of adding the inner shadow 'manually' */
    OXTRectangle t_shadow = OXTRectangleMake(t_drawn_well_rect . x + 1, t_drawn_well_rect . y + t_drawn_well_rect . height - 2, t_drawn_well_rect . width - 2, 2);
    
    OXTGContextSetShouldAntialias(p_gcontext, true);
    
    OXTGContextSetFillRGBAColor(p_gcontext, OXTGFloat(56.0 / 255.0), OXTGFloat(56.0 / 255.0), OXTGFloat(56.0 / 255.0), 1.0f); // GRAY
    OXTGRectangle t_shadow_rect = OXTRectangleToOXTGRectangle(t_shadow);
    
    OXTGContextAddRoundedRectangle(p_gcontext, t_shadow_rect, OXTGSizeMake(10, 10));
    
    OXTGContextFill(p_gcontext);
    ////////////////////////////////////////
    
    OXTGContextEnd(p_gcontext);
}

void OXTPlayer::drawControllerThumbButton(OXTGContextRef p_gcontext)
{
    OXTRectangle t_rect;
    t_rect = getcontrollerrect();
    OXTRectangle t_drawn_thumb_rect = getcontrollerpartrect(t_rect, kOXTPlayerControllerPartThumb);
    // Adjust to look prettier. Note that these adjustments should match hittestcontroller in cases where thumb overlaps with selectionStart/selectionFinish handles
    t_drawn_thumb_rect . y = t_drawn_thumb_rect . y + 2 * CONTROLLER_HEIGHT / 7;
    t_drawn_thumb_rect . height = 3 * CONTROLLER_HEIGHT / 7;
    t_drawn_thumb_rect . width = CONTROLLER_HEIGHT / 3;
       
    OXTGColor t_colors[3];
    OXTGFloat t_stops[3];
    setRamp(t_colors, t_stops);
    
    OXTGAffineTransform t_transform;
    
    float origin_x = t_drawn_thumb_rect.x + t_drawn_thumb_rect.width / 2.0;
	float origin_y = t_drawn_thumb_rect.y + t_drawn_thumb_rect.height;
	float primary_x = t_drawn_thumb_rect.x + t_drawn_thumb_rect.width / 2.0;
	float primary_y = t_drawn_thumb_rect.y;
	float secondary_x = t_drawn_thumb_rect.x - t_drawn_thumb_rect.width / 2.0;
	float secondary_y = t_drawn_thumb_rect.y + t_drawn_thumb_rect.height;
    
    setTransform(t_transform, origin_x, origin_y, primary_x, primary_y, secondary_x, secondary_y);
    
    ////////////////////////////////////////////////////////
    
    ///////////////////////////////////////////////////////
    
    OXTGContextSetFillGradient(p_gcontext, kOXTGGradientFunctionLinear, t_stops, t_colors, 3, false, false, 1, t_transform, kOXTGImageFilterNone);
    
    OXTGContextSetShouldAntialias(p_gcontext, true);
    
    OXTGContextAddArc(p_gcontext, OXTRectangleScalePoints(t_drawn_thumb_rect, 0.5, 0.5), OXTGSizeMake(1.2 * t_drawn_thumb_rect . width, 0.8 * t_drawn_thumb_rect . height), 0, 0, 360);
    
    OXTGContextFill(p_gcontext);
}

void OXTPlayer::drawControllerSelectionStartButton(OXTGContextRef p_gcontext)
{
    OXTRectangle t_rect;
    t_rect = getcontrollerrect();
    OXTRectangle t_drawn_selection_start_rect = getcontrollerpartrect(t_rect, kOXTPlayerControllerPartSelectionStart);
    
    OXTGContextSetShouldAntialias(p_gcontext, true);
    
    OXTGContextBeginPath(p_gcontext);
    
    // PM-2014-07-16: [[ Bug 12816 ]] Change the appearance of selection handles so as not to obscure player thumb
    OXTGContextMoveTo(p_gcontext, OXTRectangleScalePoints(t_drawn_selection_start_rect, 0.3f, 0.05f));
    OXTGContextLineTo(p_gcontext, OXTRectangleScalePoints(t_drawn_selection_start_rect, 0.7f, 0.05f));
    OXTGContextLineTo(p_gcontext, OXTRectangleScalePoints(t_drawn_selection_start_rect, 0.7f, 0.1f));
    OXTGContextLineTo(p_gcontext, OXTRectangleScalePoints(t_drawn_selection_start_rect, 0.5, 0.25));
    OXTGContextLineTo(p_gcontext, OXTRectangleScalePoints(t_drawn_selection_start_rect, 0.3f, 0.1f));
    OXTGContextCloseSubpath(p_gcontext);
    
    OXTGContextMoveTo(p_gcontext, OXTRectangleScalePoints(t_drawn_selection_start_rect, 0.3f, 0.93f));
    OXTGContextLineTo(p_gcontext, OXTRectangleScalePoints(t_drawn_selection_start_rect, 0.7f, 0.93f));
    OXTGContextLineTo(p_gcontext, OXTRectangleScalePoints(t_drawn_selection_start_rect, 0.7f, 0.88f));
    OXTGContextLineTo(p_gcontext, OXTRectangleScalePoints(t_drawn_selection_start_rect, 0.5f, 0.73f));
    OXTGContextLineTo(p_gcontext, OXTRectangleScalePoints(t_drawn_selection_start_rect, 0.3f, 0.88f));
    OXTGContextCloseSubpath(p_gcontext);

    OXTGContextSetFillRGBAColor(p_gcontext, (getcontrollericoncolor() . red / 255) / 257.0, (getcontrollericoncolor() . green / 255) / 257.0, (getcontrollericoncolor() . blue / 255) / 257.0, 1.0f);
    OXTGContextFill(p_gcontext);
}

void OXTPlayer::drawControllerSelectionFinishButton(OXTGContextRef p_gcontext)
{
    OXTRectangle t_rect;
    t_rect = getcontrollerrect();
    OXTRectangle t_drawn_selection_finish_rect = getcontrollerpartrect(t_rect, kOXTPlayerControllerPartSelectionFinish);
    
    OXTGContextSetShouldAntialias(p_gcontext, true);
    
    OXTGContextBeginPath(p_gcontext);
    
    // PM-2014-07-16: [[ Bug 12816 ]] Change the appearance of selection handles so as not to obscure player thumb
    OXTGContextMoveTo(p_gcontext, OXTRectangleScalePoints(t_drawn_selection_finish_rect, 0.3f, 0.05f));
    OXTGContextLineTo(p_gcontext, OXTRectangleScalePoints(t_drawn_selection_finish_rect, 0.7f, 0.05f));
    OXTGContextLineTo(p_gcontext, OXTRectangleScalePoints(t_drawn_selection_finish_rect, 0.7f, 0.1f));
    OXTGContextLineTo(p_gcontext, OXTRectangleScalePoints(t_drawn_selection_finish_rect, 0.5, 0.25));
    OXTGContextLineTo(p_gcontext, OXTRectangleScalePoints(t_drawn_selection_finish_rect, 0.3f, 0.1f));
    OXTGContextCloseSubpath(p_gcontext);
    
    OXTGContextMoveTo(p_gcontext, OXTRectangleScalePoints(t_drawn_selection_finish_rect, 0.3f, 0.93f));
    OXTGContextLineTo(p_gcontext, OXTRectangleScalePoints(t_drawn_selection_finish_rect, 0.7f, 0.93f));
    OXTGContextLineTo(p_gcontext, OXTRectangleScalePoints(t_drawn_selection_finish_rect, 0.7f, 0.88f));
    OXTGContextLineTo(p_gcontext, OXTRectangleScalePoints(t_drawn_selection_finish_rect, 0.5f, 0.73f));
    OXTGContextLineTo(p_gcontext, OXTRectangleScalePoints(t_drawn_selection_finish_rect, 0.3f, 0.88f));
    OXTGContextCloseSubpath(p_gcontext);
    
    OXTGContextSetFillRGBAColor(p_gcontext, (getcontrollericoncolor() . red / 255) / 257.0, (getcontrollericoncolor() . green / 255) / 257.0, (getcontrollericoncolor() . blue / 255) / 257.0, 1.0f);
    OXTGContextFill(p_gcontext);
}

void OXTPlayer::drawControllerScrubForwardButton(OXTGContextRef p_gcontext)
{
    OXTRectangle t_rect;
    t_rect = getcontrollerrect();
    OXTRectangle t_scrub_forward_rect = getcontrollerpartrect(t_rect, kOXTPlayerControllerPartScrubForward);
    
    if (m_scrub_forward_is_pressed)
    {
        OXTGContextAddRectangle(p_gcontext, OXTRectangleToOXTGRectangle(t_scrub_forward_rect));
        OXTGContextSetFillRGBAColor(p_gcontext, (getcontrollermaincolor() . red / 255.0) / 257.0, (getcontrollermaincolor() . green / 255.0) / 257.0, (getcontrollermaincolor() . blue / 255.0) / 257.0, 1.0f);
        OXTGContextFill(p_gcontext);
    }
    
    OXTGContextSetShouldAntialias(p_gcontext, true);
    
    OXTGRectangle t_grect;
    t_grect = OXTGRectangleMake(t_scrub_forward_rect . x + 0.3 * t_scrub_forward_rect . width, t_scrub_forward_rect . y + 0.3 * t_scrub_forward_rect . height, 0.15 * t_scrub_forward_rect . width, 0.4 * t_scrub_forward_rect . height);
    OXTGContextBeginPath(p_gcontext);
    OXTGContextAddRectangle(p_gcontext, t_grect);
    
    OXTGContextMoveTo(p_gcontext, OXTRectangleScalePoints(t_scrub_forward_rect, 0.55f, 0.3f));
    OXTGContextLineTo(p_gcontext, OXTRectangleScalePoints(t_scrub_forward_rect, 0.55f, 0.7f));
    OXTGContextLineTo(p_gcontext, OXTRectangleScalePoints(t_scrub_forward_rect, 0.75, 0.5));
    OXTGContextCloseSubpath(p_gcontext);
    
    OXTGContextSetFillRGBAColor(p_gcontext, (getcontrollericoncolor() . red / 255) / 257.0, (getcontrollericoncolor() . green / 255) / 257.0, (getcontrollericoncolor() . blue / 255) / 257.0, 1.0f);
    OXTGContextFill(p_gcontext);
}

void OXTPlayer::drawControllerScrubBackButton(OXTGContextRef p_gcontext)
{
    OXTRectangle t_rect;
    t_rect = getcontrollerrect();
    OXTRectangle t_scrub_back_rect = getcontrollerpartrect(t_rect, kOXTPlayerControllerPartScrubBack);
    
    if (m_scrub_back_is_pressed)
    {
        OXTGContextAddRectangle(p_gcontext, OXTRectangleToOXTGRectangle(t_scrub_back_rect));
        OXTGContextSetFillRGBAColor(p_gcontext, (getcontrollermaincolor() . red / 255.0) / 257.0, (getcontrollermaincolor() . green / 255.0) / 257.0, (getcontrollermaincolor() . blue / 255.0) / 257.0, 1.0f);
        OXTGContextFill(p_gcontext);
    }
    
    OXTGContextSetShouldAntialias(p_gcontext, true);
    OXTGContextBeginPath(p_gcontext);
    OXTGContextMoveTo(p_gcontext, OXTRectangleScalePoints(t_scrub_back_rect, 0.2f, 0.5f));
    OXTGContextLineTo(p_gcontext, OXTRectangleScalePoints(t_scrub_back_rect, 0.4f, 0.3f));
    OXTGContextLineTo(p_gcontext, OXTRectangleScalePoints(t_scrub_back_rect, 0.4f, 0.7f));
    
    OXTGRectangle t_grect;
    t_grect = OXTGRectangleMake(t_scrub_back_rect . x + 0.5 * t_scrub_back_rect . width, t_scrub_back_rect . y + 0.3 * t_scrub_back_rect . height, 0.15 * t_scrub_back_rect . width, 0.4 * t_scrub_back_rect . height);
    
    OXTGContextAddRectangle(p_gcontext, t_grect);
    OXTGContextCloseSubpath(p_gcontext);
    
    OXTGContextSetFillRGBAColor(p_gcontext, (getcontrollericoncolor() . red / 255) / 257.0, (getcontrollericoncolor() . green / 255) / 257.0, (getcontrollericoncolor() . blue / 255) / 257.0, 1.0f);
    OXTGContextFill(p_gcontext);
}

void OXTPlayer::drawControllerSelectedAreaButton(OXTGContextRef p_gcontext)
{
    OXTRectangle t_drawn_selected_area;
    t_drawn_selected_area = getcontrollerpartrect(getcontrollerrect(), kOXTPlayerControllerPartSelectedArea);
    // Adjust to look prettier. The same settings for y and height should apply to kOXTPlayerControllerPartWell and kOXTPlayerControllerPartPlayedArea
    t_drawn_selected_area . y = t_drawn_selected_area . y + 3 * CONTROLLER_HEIGHT / 7;
    t_drawn_selected_area . height = CONTROLLER_HEIGHT / 7;
    
    OXTGContextAddRectangle(p_gcontext, OXTRectangleToOXTGRectangle(t_drawn_selected_area));
    OXTGContextSetFillRGBAColor(p_gcontext, (getcontrollerselectedareacolor() . red / 255.0) / 257.0, (getcontrollerselectedareacolor() . green / 255.0) / 257.0, (getcontrollerselectedareacolor() . blue / 255.0) / 257.0, 1.0f);
    OXTGContextFill(p_gcontext);
}

void OXTPlayer::drawControllerPlayedAreaButton(OXTGContextRef p_gcontext)
{
    OXTRectangle t_drawn_played_area;
    t_drawn_played_area = getcontrollerpartrect(getcontrollerrect(), kOXTPlayerControllerPartPlayedArea);
    // Adjust to look prettier. The same settings for y and height should apply to kOXTPlayerControllerPartWell and kOXTPlayerControllerPartSelectedArea
    t_drawn_played_area . y = t_drawn_played_area . y + 3 * CONTROLLER_HEIGHT / 7;
    t_drawn_played_area . height = CONTROLLER_HEIGHT / 7;
    t_drawn_played_area . x--;

    OXTGContextSetFillRGBAColor(p_gcontext, (getcontrollermaincolor() . red / 255.0) / 257.0, (getcontrollermaincolor() . green / 255.0) / 257.0, (getcontrollermaincolor() . blue / 255.0) / 257.0, 1.0f);
    
    OXTGRectangle t_rounded_rect = OXTRectangleToOXTGRectangle(t_drawn_played_area);
    OXTGContextAddRoundedRectangle(p_gcontext, t_rounded_rect, OXTGSizeMake(30, 30));    
    OXTGContextFill(p_gcontext);
}

void OXTPlayer::drawControllerBufferedAreaButton(OXTGContextRef p_gcontext)
{
    OXTRectangle t_drawn_buffered_area;
    t_drawn_buffered_area = getcontrollerpartrect(getcontrollerrect(), kOXTPlayerControllerPartBuffer);
    // Adjust to look prettier. The same settings for y and height should apply to kOXTPlayerControllerPartWell and kOXTPlayerControllerPartSelectedArea
    t_drawn_buffered_area . y = t_drawn_buffered_area . y + 3 * CONTROLLER_HEIGHT / 7;
    t_drawn_buffered_area . height = CONTROLLER_HEIGHT / 7;
    t_drawn_buffered_area . x--;
    
    
    OXTGContextSetFillRGBAColor(p_gcontext, OXTGFloat(62 / 257.0), OXTGFloat(62 / 257.0), OXTGFloat(62 / 257.0), 1.0f); // Some DARK GREY
    
    OXTGRectangle t_rounded_rect = OXTRectangleToOXTGRectangle(t_drawn_buffered_area);
    OXTGContextAddRoundedRectangle(p_gcontext, t_rounded_rect, OXTGSizeMake(30, 30));
    OXTGContextFill(p_gcontext);
}


int OXTPlayer::hittestcontroller(int x, int y)
{
    OXTRectangle t_rect;
    t_rect = getcontrollerrect();
    
    // PM-2014-07-16 [[ Bug 12816 ]] Handle case where player thumb and selection handles overlap
    if (OXTU_point_in_rect(getcontrollerpartrect(t_rect, kOXTPlayerControllerPartThumb), x, y) && OXTU_point_in_rect(getcontrollerpartrect(t_rect, kOXTPlayerControllerPartSelectionStart), x, y))
    {
        OXTRectangle t_thumb_rect;
        t_thumb_rect = getcontrollerpartrect(getcontrollerrect(), kOXTPlayerControllerPartThumb);
        
        // Look in drawControllerThumbButton and match the dimensions of the drawn thumb rect
        OXTRectangle t_drawn_thumb_rect;
        t_drawn_thumb_rect = OXTRectangleMake(t_thumb_rect . x, t_thumb_rect . y + 2 * CONTROLLER_HEIGHT / 7, CONTROLLER_HEIGHT / 3, 3 * CONTROLLER_HEIGHT / 7);
        
        if (OXTU_point_in_rect(t_drawn_thumb_rect, x, y))
            return kOXTPlayerControllerPartThumb;
        else
            return kOXTPlayerControllerPartSelectionStart;
    }
    
    else if (OXTU_point_in_rect(getcontrollerpartrect(t_rect, kOXTPlayerControllerPartThumb), x, y) && OXTU_point_in_rect(getcontrollerpartrect(t_rect, kOXTPlayerControllerPartSelectionFinish), x, y))
    {
        OXTRectangle t_thumb_rect;
        t_thumb_rect = getcontrollerpartrect(getcontrollerrect(), kOXTPlayerControllerPartThumb);
        
        // Look in drawControllerThumbButton and match the dimensions of the drawn thumb rect
        OXTRectangle t_drawn_thumb_rect;
        t_drawn_thumb_rect = OXTRectangleMake(t_thumb_rect . x, t_thumb_rect . y + 2 * CONTROLLER_HEIGHT / 7, CONTROLLER_HEIGHT / 3, 3 * CONTROLLER_HEIGHT / 7);
        
        if (OXTU_point_in_rect(t_drawn_thumb_rect, x, y))
            return kOXTPlayerControllerPartThumb;
        else
            return kOXTPlayerControllerPartSelectionFinish;
    }
    
    else if (OXTU_point_in_rect(getcontrollerpartrect(t_rect, kOXTPlayerControllerPartPlay), x, y))
        return kOXTPlayerControllerPartPlay;
    
    else if (OXTU_point_in_rect(getcontrollerpartrect(t_rect, kOXTPlayerControllerPartVolume), x, y))
        return kOXTPlayerControllerPartVolume;
    
    else if (OXTU_point_in_rect(getcontrollerpartrect(t_rect, kOXTPlayerControllerPartScrubBack), x, y))
        return kOXTPlayerControllerPartScrubBack;
    
    else if (OXTU_point_in_rect(getcontrollerpartrect(t_rect, kOXTPlayerControllerPartScrubForward), x, y))
        return kOXTPlayerControllerPartScrubForward;
    
    else if (OXTU_point_in_rect(getcontrollerpartrect(t_rect, kOXTPlayerControllerPartThumb), x, y))
        return kOXTPlayerControllerPartThumb;
    
    else if (OXTU_point_in_rect(getcontrollerpartrect(t_rect, kOXTPlayerControllerPartSelectionStart), x, y))
        return kOXTPlayerControllerPartSelectionStart;
    
    else if (OXTU_point_in_rect(getcontrollerpartrect(t_rect, kOXTPlayerControllerPartSelectionFinish), x, y))
        return kOXTPlayerControllerPartSelectionFinish;
    
    else if (OXTU_point_in_rect(getcontrollerpartrect(t_rect, kOXTPlayerControllerPartWell), x, y))
        return kOXTPlayerControllerPartWell;
    
    else if (OXTU_point_in_rect(getcontrollerpartrect(t_rect, kOXTPlayerControllerPartVolumeSelector), x, y))
        return kOXTPlayerControllerPartVolumeSelector;
    
    else if (OXTU_point_in_rect(getcontrollerpartrect(t_rect, kOXTPlayerControllerPartVolumeWell), x, y))
        return kOXTPlayerControllerPartVolumeWell;
    
    else if (OXTU_point_in_rect(getcontrollerpartrect(t_rect, kOXTPlayerControllerPartVolumeBar), x, y))
        return kOXTPlayerControllerPartVolumeBar;
    
    else
        return kOXTPlayerControllerPartUnknown;
}

OXTRectangle OXTPlayer::getvideorect(const OXTRectangle &p_player_rect)
{
	OXTRectangle t_rect;
	t_rect = p_player_rect;
	
	if (getflag(F_SHOW_CONTROLLER))
		t_rect.height -= CONTROLLER_HEIGHT;
	
	if (getflag(F_SHOW_BORDER))
		t_rect = OXTU_reduce_rect(t_rect, borderwidth);
	
	return t_rect;
}

OXTRectangle OXTPlayer::getplayerrectforvideorect(const OXTRectangle &p_video_rect)
{
	OXTRectangle t_rect;
	t_rect = p_video_rect;
	
	if (getflag(F_SHOW_CONTROLLER))
		t_rect.height += CONTROLLER_HEIGHT;
	
	if (getflag(F_SHOW_BORDER))
		t_rect = OXTU_reduce_rect(t_rect, -borderwidth);
	
	return t_rect;
}

OXTRectangle OXTPlayer::getcontrollerrect(void)
{
    OXTRectangle t_rect;
    t_rect = rect;
    
    if (getflag(F_SHOW_BORDER))
        t_rect = OXTU_reduce_rect(t_rect, borderwidth);
    
    t_rect . y = t_rect . y + t_rect . height - CONTROLLER_HEIGHT;
    t_rect . height = CONTROLLER_HEIGHT;
    
    return t_rect;
}

OXTRectangle OXTPlayer::getcontrollerpartrect(const OXTRectangle& p_rect, int p_part)
{
    switch(p_part)
    {
        case kOXTPlayerControllerPartVolume:
            return OXTRectangleMake(p_rect . x, p_rect . y, CONTROLLER_HEIGHT, CONTROLLER_HEIGHT);
        case kOXTPlayerControllerPartPlay:
            return OXTRectangleMake(p_rect . x + CONTROLLER_HEIGHT, p_rect . y, CONTROLLER_HEIGHT, CONTROLLER_HEIGHT);
            
        case kOXTPlayerControllerPartThumb:
        {
            if (m_platform_player == nil)
                return OXTRectangleMake(0, 0, 0, 0);
            
            OXTPlayerDuration t_current_time, t_duration;
            t_current_time = getmoviecurtime();
            t_duration = getduration();
			t_current_time = OXTMin(t_current_time, t_duration);
			
            OXTRectangle t_well_rect;
            t_well_rect = getcontrollerpartrect(p_rect, kOXTPlayerControllerPartWell);
            
            // The width of the thumb is CONTROLLER_HEIGHT / 2
            int t_active_well_width;
            t_active_well_width = t_well_rect . width - CONTROLLER_HEIGHT / 2;
            
            int t_thumb_left = 0;
            if (t_duration != 0)
                // PM-2014-08-22 [[ Bug 13257 ]] Make sure t_thumb_left will not overflow
                t_thumb_left = _muludiv64(t_active_well_width, t_current_time, t_duration);
            
            return OXTRectangleMake(t_well_rect . x + t_thumb_left + CONTROLLER_HEIGHT / 8 - 1, t_well_rect . y, CONTROLLER_HEIGHT / 2, t_well_rect . height);
        }
            break;
            
        case kOXTPlayerControllerPartWell:
            // PM-2014-07-08: [[ Bug 12763 ]] Make sure controller elememts are not broken when player width becomes too small
            // Now, reducing the player width below a threshold results in gradually removing controller elements from right to left
            // i.e first the scrubBack/scrubForward buttons will be removed, then the well/thumb rects etc. This behaviour is similar to the old player that used QuickTime
            
            if (p_rect . width < 3 * CONTROLLER_HEIGHT)
                return OXTRectangleMake(0,0,0,0);
        
            // PM-2014-07-17: [[ Bug 12835 ]] Adjustments to prevent selectedArea and playedArea to be drawn without taking into account the width of the well
            if (p_rect . width < PLAYER_MIN_WIDTH)
                return OXTRectangleMake(p_rect . x + 2 * CONTROLLER_HEIGHT, p_rect . y, p_rect . width - 2 * CONTROLLER_HEIGHT, CONTROLLER_HEIGHT);
            
            // PM-2014-08-06 : [[ Bug 13006 ]] Make controller well slightly wider
            return OXTRectangleMake(p_rect . x + 2 * CONTROLLER_HEIGHT, p_rect . y , p_rect . width - 4 * CONTROLLER_HEIGHT, CONTROLLER_HEIGHT );
            
        case kOXTPlayerControllerPartScrubBack:
            // PM-2014-07-08: [[ Bug 12763 ]] Make sure controller elememts are not broken when player width becomes too small
            if (p_rect . width < PLAYER_MIN_WIDTH)
                return OXTRectangleMake(0,0,0,0);
        
            return OXTRectangleMake(p_rect . x + p_rect . width - 2 * CONTROLLER_HEIGHT, p_rect . y, CONTROLLER_HEIGHT, CONTROLLER_HEIGHT);
            
        case kOXTPlayerControllerPartScrubForward:
            // PM-2014-07-08: [[ Bug 12763 ]] Make sure controller elememts are not broken when player width becomes too small
            if (p_rect . width < PLAYER_MIN_WIDTH)
                return OXTRectangleMake(0,0,0,0);
            
            return OXTRectangleMake(p_rect . x + p_rect . width - CONTROLLER_HEIGHT, p_rect . y, CONTROLLER_HEIGHT, CONTROLLER_HEIGHT);
            
        case kOXTPlayerControllerPartSelectionStart:
        {
            OXTPlayerDuration t_start_time, t_duration;
            t_start_time = getstarttime();
            t_duration = getduration();
            
            OXTRectangle t_well_rect, t_thumb_rect;
            t_well_rect = getcontrollerpartrect(p_rect, kOXTPlayerControllerPartWell);
            t_thumb_rect = getcontrollerpartrect(p_rect, kOXTPlayerControllerPartThumb);
            
            int t_active_well_width;
            t_active_well_width = t_well_rect . width - t_thumb_rect . width;
            
            int t_selection_start_left = 0;
            if (t_duration != 0)
                // PM-2014-08-22 [[ Bug 13257 ]] Make sure t_selection_start_left will not overflow
                t_selection_start_left = _muludiv64(t_active_well_width, t_start_time, t_duration);
            
            return OXTRectangleMake(t_well_rect . x + t_selection_start_left, t_well_rect . y, SELECTION_RECT_WIDTH, t_well_rect . height);
        }
            
        case kOXTPlayerControllerPartSelectionFinish:
        {
            OXTPlayerDuration t_finish_time, t_duration;
            t_finish_time = getendtime();
            t_duration = getduration();
            
            OXTRectangle t_well_rect, t_thumb_rect;
            t_well_rect = getcontrollerpartrect(p_rect, kOXTPlayerControllerPartWell);
            t_thumb_rect = getcontrollerpartrect(p_rect, kOXTPlayerControllerPartThumb);
            
            int t_active_well_width;
            t_active_well_width = t_well_rect . width - t_thumb_rect . width;;
            
            int t_selection_finish_left = t_active_well_width;
            if (t_duration != 0)
                // PM-2014-08-22 [[ Bug 13257 ]] Make sure t_selection_finish_left will not overflow
                t_selection_finish_left = _muludiv64(t_active_well_width, t_finish_time, t_duration);
            
            
            // PM-2014-07-09: [[ Bug 12750 ]] Make sure progress thumb and selectionFinish handle light up
            return OXTRectangleMake(t_well_rect . x + t_selection_finish_left, t_well_rect . y , SELECTION_RECT_WIDTH, t_well_rect . height);
        }
            break;
            
        case kOXTPlayerControllerPartVolumeBar:
            return OXTRectangleMake(p_rect . x , p_rect . y - 3 * CONTROLLER_HEIGHT, CONTROLLER_HEIGHT, 3 * CONTROLLER_HEIGHT);
            
        case kOXTPlayerControllerPartVolumeSelector:
        {
            OXTRectangle t_volume_well_rect = getcontrollerpartrect(getcontrollerrect(), kOXTPlayerControllerPartVolumeWell);
            
            // The width and height of the volumeselector are CONTROLLER_HEIGHT / 2
            int32_t t_actual_height = t_volume_well_rect . height - CONTROLLER_HEIGHT / 2;
            
            return OXTRectangleMake(p_rect . x + CONTROLLER_HEIGHT / 4 , t_volume_well_rect . y + t_volume_well_rect . height - t_actual_height * loudness / 100 - CONTROLLER_HEIGHT / 2, CONTROLLER_HEIGHT / 2, CONTROLLER_HEIGHT / 2 );
        }
            break;
        case kOXTPlayerControllerPartSelectedArea:
        {
            OXTPlayerDuration t_start_time, t_finish_time, t_duration;
            t_start_time = getstarttime();
            t_finish_time = getendtime();
            t_duration = getduration();
            
            OXTRectangle t_well_rect, t_thumb_rect;
            t_well_rect = getcontrollerpartrect(p_rect, kOXTPlayerControllerPartWell);
            t_thumb_rect = getcontrollerpartrect(p_rect, kOXTPlayerControllerPartThumb);
            
            int t_active_well_width;
            t_active_well_width = t_well_rect . width - t_thumb_rect . width;
            
            int t_selection_start_left, t_selection_finish_left;
            if (t_duration == 0)
            {
                t_selection_start_left = 0;
                t_selection_finish_left = t_active_well_width;
            }
            else
            {
                // PM-2014-08-22 [[ Bug 13257 ]] Make sure vars will not overflow
                t_selection_start_left = _muludiv64(t_active_well_width, t_start_time, t_duration);
                t_selection_finish_left = _muludiv64(t_active_well_width, t_finish_time, t_duration);
            }
            
            return OXTRectangleMake(t_well_rect . x + t_selection_start_left + t_thumb_rect . width / 2, t_well_rect . y, t_selection_finish_left - t_selection_start_left, t_well_rect . height);
        }
            break;
            
        case kOXTPlayerControllerPartVolumeArea:
        {
            OXTRectangle t_volume_well_rect = getcontrollerpartrect(getcontrollerrect(), kOXTPlayerControllerPartVolumeWell);
            OXTRectangle t_volume_selector_rect = getcontrollerpartrect(getcontrollerrect(), kOXTPlayerControllerPartVolumeSelector);
            int32_t t_width = t_volume_well_rect . width;
            // Adjust y by 2 pixels
            return OXTRectangleMake(t_volume_well_rect. x , t_volume_selector_rect . y + 2 , t_width, t_volume_well_rect . y + t_volume_well_rect . height - t_volume_selector_rect . y );
        }
            break;
            
        case kOXTPlayerControllerPartPlayedArea:
        {
            OXTPlayerDuration t_start_time, t_current_time, t_finish_time, t_duration;
            t_duration = getduration();
            
            // PM-2014-07-15 [[ Bug 12818 ]] If the duration of the selection is 0 then the player ignores the selection
            if (getflag(F_SHOW_SELECTION) && endtime - starttime != 0)
            {
                t_start_time = getstarttime();
                t_finish_time = getendtime();
            }
            else
            {
                t_start_time = 0;
                t_finish_time = t_duration;
            }
            
            t_current_time = getmoviecurtime();
            
            if (t_current_time == 0)
                t_current_time = t_start_time;
            if (t_current_time > t_finish_time)
                t_current_time = t_finish_time;
            if (t_current_time < t_start_time)
                t_current_time = t_start_time;
            
            OXTRectangle t_well_rect, t_thumb_rect;
            t_well_rect = getcontrollerpartrect(p_rect, kOXTPlayerControllerPartWell);
            t_thumb_rect = getcontrollerpartrect(p_rect, kOXTPlayerControllerPartThumb);
            
            int t_active_well_width;
            t_active_well_width = t_well_rect . width - t_thumb_rect . width;
            
            int t_selection_start_left, t_current_time_left;
            if (t_duration == 0)
            {
                t_selection_start_left = 0;
                t_current_time_left = 0;
            }
            else
            {
                // PM-2014-08-22 [[ Bug 13257 ]] Make sure vars will not overflow
                t_selection_start_left = _muludiv64(t_active_well_width, t_start_time, t_duration);
                t_current_time_left = _muludiv64(t_active_well_width, t_current_time, t_duration);
            }
            
            return OXTRectangleMake(t_well_rect . x + t_selection_start_left + t_thumb_rect . width / 2, t_well_rect . y, t_current_time_left - t_selection_start_left, t_well_rect . height);
        }
            break;
            
        case kOXTPlayerControllerPartBuffer:
        {
            OXTPlayerDuration t_loaded_time, t_duration;
            t_duration = getduration();
            t_loaded_time = getmovieloadedtime();
            
            OXTRectangle t_well_rect, t_thumb_rect;
            t_well_rect = getcontrollerpartrect(p_rect, kOXTPlayerControllerPartWell);
            t_thumb_rect = getcontrollerpartrect(p_rect, kOXTPlayerControllerPartThumb);
            
            int t_active_well_width;
            t_active_well_width = t_well_rect . width - t_thumb_rect . width;
            
            int t_loaded_time_left;
            if (t_duration == 0)
            {
                t_loaded_time_left = 0;
            }
            else
            {
                t_loaded_time_left = _muludiv64(t_active_well_width, t_loaded_time, t_duration);
            }
            
            return OXTRectangleMake(t_well_rect . x + t_thumb_rect . width / 2, t_well_rect . y, t_loaded_time_left, t_well_rect . height);
        }
            break;
            
        case kOXTPlayerControllerPartVolumeWell:
        {
            OXTRectangle t_volume_bar_rect = getcontrollerpartrect(getcontrollerrect(), kOXTPlayerControllerPartVolumeBar);
            int32_t t_width = CONTROLLER_HEIGHT / 4;
            
            int32_t t_x_offset = (t_volume_bar_rect . width - t_width) / 2;
            
            return OXTRectangleMake(t_volume_bar_rect . x + t_x_offset, t_volume_bar_rect . y + t_x_offset, t_width, t_volume_bar_rect . height - 2 * t_x_offset);
        }
            break;
        default:
            break;
    }
    
    return OXTRectangleMake(0, 0, 0, 0);
}

void OXTPlayer::redrawcontroller(void)
{
    if (!getflag(F_SHOW_CONTROLLER))
        return;
    
    layer_redrawrect(getcontrollerrect());
}

void OXTPlayer::handle_mdown(int p_which)
{
    if (!getflag(F_SHOW_CONTROLLER))
        return;
    
    m_inside = true;
    
    int t_part;
    t_part = hittestcontroller(mx, my);
    
    switch(t_part)
    {
        case kOXTPlayerControllerPartPlay:
        {
            // MW-2014-07-18: [[ Bug 12825 ]] When play button clicked, previous behavior was to
            //   force rate to 1.0.
            if (!getstate(CS_PREPARED) || ispaused())
                rate = 1.0;
            if (getstate(CS_PREPARED))
            {
                playpause(!ispaused());
            }
            else
            {
                playstart(nil);
            }
            layer_redrawrect(getcontrollerpartrect(getcontrollerrect(), kOXTPlayerControllerPartPlay));

            break;
        }
            
        case kOXTPlayerControllerPartVolume:
        {
            if (!m_show_volume)
                m_show_volume = true;
            else
                m_show_volume = false;
            
            if (m_show_volume)
                s_popups -> OpenVolume(this);
            
            layer_redrawrect(getcontrollerpartrect(getcontrollerrect(), kOXTPlayerControllerPartVolumeBar));
            layer_redrawrect(getcontrollerpartrect(getcontrollerrect(), kOXTPlayerControllerPartVolume));
            layer_redrawall();
        }
            break;
            
        case kOXTPlayerControllerPartVolumeSelector:
        {
            m_grabbed_part = t_part;
        }
            break;
            
        case kOXTPlayerControllerPartVolumeWell:
        case kOXTPlayerControllerPartVolumeBar:
        {
            if (!m_show_volume)
                return;
            OXTRectangle t_volume_well;
            t_volume_well = getcontrollerpartrect(getcontrollerrect(), kOXTPlayerControllerPartVolumeWell);
            int32_t t_new_volume, t_height;
            
            t_height = getcontrollerpartrect(getcontrollerrect(), kOXTPlayerControllerPartVolumeWell) . height;
            t_new_volume = (t_volume_well . y + t_volume_well . height - my) * 100 / (t_height);
            
            if (t_new_volume < 0)
                t_new_volume = 0;
            if (t_new_volume > 100)
                t_new_volume = 100;
            
            loudness = t_new_volume;
            
            setloudness();
            layer_redrawall();            
        }
            break;
            
            
        case kOXTPlayerControllerPartWell:
        {
            // MW-2014-07-22: [[ Bug 12871 ]] If we click in the well without shift and there
            //   is a selection, the selection is removed.
            endtime = starttime;
            setselection(true);
            
            OXTRectangle t_part_well_rect = getcontrollerpartrect(getcontrollerrect(), kOXTPlayerControllerPartWell);
            
            OXTPlayerDuration t_new_time, t_duration;
            t_duration = getduration();
            
            // PM-2014-08-22 [[ Bug 13257 ]] Make sure t_new_time will not overflow
            t_new_time = _muludiv64(t_duration, mx - t_part_well_rect . x, t_part_well_rect . width);
            
            // PM-2014-07-09: [[ Bug 12753 ]] If video is playing and we click before the starttime, don't allow video to be played outside the selection
            if (!ispaused() && t_new_time < starttime && getflag(F_PLAY_SELECTION))
                t_new_time = starttime;
            
            setcurtime(t_new_time, true);
            
            layer_redrawall();
            layer_redrawrect(getcontrollerpartrect(getcontrollerrect(), kOXTPlayerControllerPartThumb));
        }
            break;
        case kOXTPlayerControllerPartScrubBack:
            
            push_current_rate();

            // PM-2014-08-12: [[ Bug 13120 ]] Cmd + click on scrub buttons starts playing in the appropriate direction
            if (hasfilename() && (OXTInputGetModifiers() & MS_CONTROL) != 0)
            {
                double t_rate;
                t_rate = -1.0;
                OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyPlayRate, kOXTPlatformPropertyTypeDouble, &t_rate);
                break;
            }
            
            // PM-2014-08-12: [[ Bug 13120 ]] Option (alt) + click on the scrub buttons takes to beginning / end
            if (hasfilename() && (OXTInputGetModifiers() & MS_ALT) != 0)
            {
                uint32_t t_zero_time;
                t_zero_time = 0;
                setcurtime(t_zero_time, true);
                break;
            }
            
            m_scrub_back_is_pressed = true;
            // This is needed for handle_mup
            m_was_paused = ispaused();
            
            if(ispaused())
                playstepback();
            else
            {
                playstepback();
                playpause(!ispaused());
            }
            m_grabbed_part = t_part;
            layer_redrawrect(getcontrollerpartrect(getcontrollerrect(), kOXTPlayerControllerPartScrubBack));
            break;
            
        case kOXTPlayerControllerPartScrubForward:
            
            push_current_rate();

            // PM-2014-08-12: [[ Bug 13120 ]] Cmd + click on scrub buttons starts playing in the appropriate direction
            if (hasfilename() && (OXTInputGetModifiers() & MS_CONTROL) != 0)
            {
                double t_rate;
                t_rate = 1.0;
                OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyPlayRate, kOXTPlatformPropertyTypeDouble, &t_rate);
                break;
            }
            
            // PM-2014-08-12: [[ Bug 13120 ]] Option (alt) + click on the scrub buttons takes to beginning / end
            if (hasfilename() && (OXTInputGetModifiers() & MS_ALT) != 0)
            {
                OXTPlayerDuration t_duration;
                t_duration = getduration();
                setcurtime(t_duration, true);
                break;
            }

            m_scrub_forward_is_pressed = true;
            // This is needed for handle_mup
            m_was_paused = ispaused();
            
            if(ispaused())
                playstepforward();
            else
            {
                playstepforward();
                playpause(!ispaused());
            }
            m_grabbed_part = t_part;
            layer_redrawrect(getcontrollerpartrect(getcontrollerrect(), kOXTPlayerControllerPartScrubForward));
            break;
            
        case kOXTPlayerControllerPartSelectionStart:
        case kOXTPlayerControllerPartSelectionFinish:
        case kOXTPlayerControllerPartThumb:
            m_grabbed_part = t_part;
            break;
            
        default:
            break;
    }
}

void OXTPlayer::push_current_rate()
{
    // get current rate
    double t_old_rate = 1.0;
    OXTPlatformGetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyPlayRate, kOXTPlatformPropertyTypeDouble, &t_old_rate);
    m_rate_before_scrub_buttons_pressed = t_old_rate;
}

void OXTPlayer::pop_current_rate()
{
    // get current rate
    double t_old_rate = m_rate_before_scrub_buttons_pressed;
    OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyPlayRate, kOXTPlatformPropertyTypeDouble, &t_old_rate);
}

void OXTPlayer::handle_mfocus(int x, int y)
{
    if (state & CS_MFOCUSED)
    {
        switch(m_grabbed_part)
        {
            case kOXTPlayerControllerPartVolumeSelector:
            {
                OXTRectangle t_volume_well, t_volume_bar;
                t_volume_well = getcontrollerpartrect(getcontrollerrect(), kOXTPlayerControllerPartVolumeWell);
                t_volume_bar = getcontrollerpartrect(getcontrollerrect(), kOXTPlayerControllerPartVolumeBar);
                
                int32_t t_new_volume, t_height, t_offset;
                t_offset = t_volume_well . y - t_volume_bar . y;
                
                t_height = getcontrollerpartrect(getcontrollerrect(), kOXTPlayerControllerPartVolumeWell) . height;
                
                t_new_volume = (getcontrollerrect() . y - t_offset - y ) * 100 / (t_height);
                
                if (t_new_volume < 0)
                    t_new_volume = 0;
                if (t_new_volume > 100)
                    t_new_volume = 100;
                loudness = t_new_volume;
                
                setloudness();
                
                layer_redrawall();
            }
                break;
                
            case kOXTPlayerControllerPartThumb:
            {
                OXTRectangle t_part_well_rect = getcontrollerpartrect(getcontrollerrect(), kOXTPlayerControllerPartWell);
                
                OXTPlayerDuration t_new_time, t_duration;
                t_duration = getduration();
                
				x = OXTClamp(x, t_part_well_rect.x, t_part_well_rect.x + t_part_well_rect.width);
                
                // PM-2014-08-22 [[ Bug 13257 ]] Make sure t_new_time will not overflow
                t_new_time = _muludiv64(t_duration, x - t_part_well_rect . x, t_part_well_rect . width);
                
                setcurtime(t_new_time, true);
                
                layer_redrawall();
                layer_redrawrect(getcontrollerpartrect(getcontrollerrect(), kOXTPlayerControllerPartThumb));
            }
                break;
                
                
            case kOXTPlayerControllerPartSelectionStart:
            {
                OXTRectangle t_part_well_rect = getcontrollerpartrect(getcontrollerrect(), kOXTPlayerControllerPartWell);
                OXTPlayerDuration t_new_start_time, t_duration;
                t_duration = getduration();
                
				x = OXTClamp(x, t_part_well_rect.x, t_part_well_rect.x + t_part_well_rect.width);
                
                // PM-2014-08-22 [[ Bug 13257 ]] Make sure t_new_start_time will not overflow
                t_new_start_time = _muludiv64(t_duration, x - t_part_well_rect . x, t_part_well_rect . width);
                
				starttime = OXTMin(OXTMin(t_new_start_time, endtime), t_duration);
                
                setselection(true);
                
            }
                break;
                
            case kOXTPlayerControllerPartSelectionFinish:
            {
                OXTRectangle t_part_well_rect = getcontrollerpartrect(getcontrollerrect(), kOXTPlayerControllerPartWell);
                
                OXTPlayerDuration t_new_finish_time, t_duration;
                t_duration = getduration();
                
				x = OXTClamp(x, t_part_well_rect.x, t_part_well_rect.x + t_part_well_rect.width);

				// PM-2014-08-22 [[ Bug 13257 ]] Make sure t_new_finish_time will not overflow
                t_new_finish_time = _muludiv64(t_duration, x - t_part_well_rect . x, t_part_well_rect . width);
                
                if (t_new_finish_time <= starttime)
                    t_new_finish_time = starttime;
                
				endtime = OXTMin(t_new_finish_time, t_duration);
                
                setselection(true);
                
            }
                break;
                
            case kOXTPlayerControllerPartScrubBack:
            case kOXTPlayerControllerPartScrubForward:
                if (OXTU_point_in_rect(getcontrollerpartrect(getcontrollerrect(), m_grabbed_part), x, y))
                {
                    m_inside = True;
                }
                else
                {
                    m_inside = False;
                }
                break;
            default:
                break;
        }
    }
    
}

void OXTPlayer::handle_mstilldown(int p_which)
{
    switch (m_grabbed_part)
    {
        case kOXTPlayerControllerPartScrubForward:
        {
	    double t_rate;
            if (m_inside)
            {
                t_rate = 2.0;
            }
            else
                t_rate = 0.0;
            
            if (hasfilename())
                OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyPlayRate, kOXTPlatformPropertyTypeDouble, &t_rate);
        }
            break;
            
        case kOXTPlayerControllerPartScrubBack:
        {
	    double t_rate;
            if (m_inside)
            {
                t_rate = -2.0;
            }
            else
                t_rate = 0.0;
            
            if (hasfilename())
                OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyPlayRate, kOXTPlatformPropertyTypeDouble, &t_rate);
        }
            break;
            
        default:
            break;
    }
    
}

void OXTPlayer::handle_mup(int p_which)
{
    switch (m_grabbed_part)
    {
        case kOXTPlayerControllerPartScrubBack:
            pop_current_rate();
            m_scrub_back_is_pressed = false;
            playpause(m_was_paused);
            layer_redrawall();
            break;
            
        case kOXTPlayerControllerPartScrubForward:
            pop_current_rate();
            m_scrub_forward_is_pressed = false;
            playpause(m_was_paused);
            layer_redrawall();
            break;
         
        case kOXTPlayerControllerPartSelectionStart:
        case kOXTPlayerControllerPartSelectionFinish:
            setselection(true);
            layer_redrawrect(getcontrollerrect());
            break;


        default:
            break;
    }
    
    m_grabbed_part = kOXTPlayerControllerPartUnknown;
}

void OXTPlayer::popup_closed(void)
{
    if (!m_show_volume)
        return;
    
    m_show_volume = false;
    layer_redrawall();
}

// PM-2014-07-16: [[ Bug 12817 ]] Create selection when click and drag on the well while shift key is pressed
void OXTPlayer::handle_shift_mdown(int p_which)
{
    if (!getflag(F_SHOW_CONTROLLER))
        return;
    
    int t_part;
    t_part = hittestcontroller(mx, my);
    
    switch(t_part)
    {
        case kOXTPlayerControllerPartThumb:
        case kOXTPlayerControllerPartWell:
        {
            // PM-2014-09-30: [[ Bug 13540 ]] shift+clicking on controller well/thumb/play button does something only if showSelection is true
            if (!getflag(F_SHOW_SELECTION))
            {
                handle_mdown(p_which);
                return;
            }
                
            
            OXTRectangle t_part_well_rect = getcontrollerpartrect(getcontrollerrect(), kOXTPlayerControllerPartWell);
            OXTRectangle t_part_thumb_rect = getcontrollerpartrect(getcontrollerrect(), kOXTPlayerControllerPartThumb);
            
            OXTPlayerDuration t_new_time, t_old_time, t_duration, t_old_start, t_old_end;;
            t_old_time = getmoviecurtime();
            t_duration = getduration();
            
            // If there was previously no selection, then take it to be currenttime, currenttime.
            if (starttime == MAXUINT4 || endtime == MAXUINT4 || starttime == endtime)
                starttime = endtime = t_old_time;
            
            t_old_start = getstarttime();
            t_old_end = getendtime();
            
            // PM-2014-08-22 [[ Bug 13257 ]] Make sure t_new_time will not overflow
            t_new_time = _muludiv64(t_duration, mx - t_part_well_rect . x, t_part_well_rect . width);


            // PM-2014-09-10: [[ Bug 13389 ]]
            // If click on the left half of the thumb, adjust starttime
            // If click on the right half of the thumb, adjust endtime
            if (t_part == kOXTPlayerControllerPartThumb)
            {
                if (mx < t_part_thumb_rect.x + t_part_thumb_rect . width / 2)
                {
                    if (starttime == endtime)
                        endtime = t_old_time;
                    
                    m_grabbed_part = kOXTPlayerControllerPartSelectionStart;

                }
                else
                {
                    if (starttime == endtime)
                        starttime = t_old_time;
                    
                    m_grabbed_part = kOXTPlayerControllerPartSelectionFinish;
                }
            }

            else if (t_part == kOXTPlayerControllerPartWell)
            {
                // If click before current starttime, adjust that.
                // If click after current endtime, adjust that.
                // If click first half of current selection, adjust start.
                // If click last half of current selection, adjust end.
                if (t_new_time <= (t_old_end + t_old_start) / 2)
                {
                    // PM-2014-08-05: [[ Bug 13065 ]] If there was previously no selection, then
                    // endTime is set as currentTime when mouse is clicked
                    // startTime is set to currentTime and then updated as thumb dragged to the left
                    if (starttime == endtime)
                        endtime = t_old_time;
                    
                    starttime = t_new_time;
                    m_grabbed_part = kOXTPlayerControllerPartSelectionStart;
                }
                else
                {
                    // PM-2014-08-05: [[ Bug 13065 ]] If there was previously no selection, then
                    // startTime is set as currentTime when mouse is clicked
                    // endTime is set to currentTime and then updated as thumb dragged to the right
                    if (starttime == endtime)
                        starttime = t_old_time;
                    
                    endtime = t_new_time;
                    m_grabbed_part = kOXTPlayerControllerPartSelectionFinish;
                }
            }
            
            if (hasfilename())
                setselection(true);

            layer_redrawrect(getcontrollerrect());
        }
            break;
            
        case kOXTPlayerControllerPartPlay:
            // PM-2014-09-30: [[ Bug 13540 ]] shift+clicking on controller well/thumb/play button does something only if showSelection is true
            if (!getflag(F_SHOW_SELECTION))
            {
                handle_mdown(p_which);
                return;
            }
            
            shift_play();
            break;
          
        // PM-2014-09-01: [[ Bug 13119 ]] Shift + click on scrub buttons creates a playrate scrollbar
        case kOXTPlayerControllerPartScrubBack:
        case kOXTPlayerControllerPartScrubForward:
        {
            
            s_popups -> OpenRate(this);
            
            
            layer_redrawrect(getcontrollerpartrect(getcontrollerrect(), kOXTPlayerControllerPartRateBar));
            layer_redrawall();
        }
            break;
                     
        default:
            break;
    }

}

Boolean OXTPlayer::handle_kdown(OXTStringRef p_string, KeySym key)
{
    if (state & CS_PREPARED)
    {
        switch (key)
        {
            case XK_Return:
                playpause(!ispaused());
                break;
            case XK_space:
                playpause(!ispaused());
                break;
            case XK_Right:
            {
                if(ispaused())
                    playstepforward();
                else
                {
                    playstepforward();
                    playpause(!ispaused());
                }
            }
                break;
            case XK_Left:
            {
                if(ispaused())
                    playstepback();
                else
                {
                    playstepback();
                    playpause(!ispaused());
                }
            }
                break;
            default:
                break;
        }
        // PM-2014-07-14: [[ Bug 12810 ]] Make sure we redraw the controller after using keyboard shortcuts to control playback
        layer_redrawrect(getcontrollerrect());
    }
	if (!(state & CS_NO_MESSAGES))
		if (OXTObject::kdown(p_string, key))
			return True;
    
	return False;
}

// PM-2014-09-05: [[ Bug 13342 ]] Shift and spacebar creates selection
Boolean OXTPlayer::handle_shift_kdown(OXTStringRef p_string, KeySym key)
{
    if (state & CS_PREPARED)
    {
        switch (key)
        {
            case XK_space:
                shift_play();
                break;
            
            default:
                break;
        }
        // PM-2014-07-14: [[ Bug 12810 ]] Make sure we redraw the controller after using keyboard shortcuts to control playback
        layer_redrawrect(getcontrollerrect());
    }
    
    return True;
}

void OXTPlayer::shift_play()
{
    m_modify_selection_while_playing = true;
    
    // PM-2014-08-05: [[ Bug 13063 ]] Make sure shift + play sets the starttime to the currenttime if there is previously no selection
    OXTPlayerDuration t_old_time;
    t_old_time = getmoviecurtime();
    
    // If there was previously no selection, then take it to be currenttime, currenttime.
    if (starttime == endtime || starttime == MAXUINT4 || endtime == MAXUINT4)
        starttime = endtime = t_old_time;
    
    
    if (hasfilename())
    {
        // MW-2014-07-18: [[ Bug 12825 ]] When play button clicked, previous behavior was to
        //   force rate to 1.0.
        if (!getstate(CS_PREPARED) || ispaused())
            rate = 1.0;
        if (getstate(CS_PREPARED))
        {
            playpause(!ispaused());
        }
        else
        {
            playstart(nil);
        }
        layer_redrawrect(getcontrollerpartrect(getcontrollerrect(), kOXTPlayerControllerPartPlay));
        
        if (ispaused())
            endtime = getmoviecurtime();
        setselection(true);
    }

}

void OXTPlayer::setmirrored(bool p_mirrored)
{
    if (m_platform_player != nil && hasfilename())
    {
        bool t_mirrored;
        t_mirrored = p_mirrored;
        OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyMirrored, kOXTPlatformPropertyTypeBool, &t_mirrored);
    }
}
