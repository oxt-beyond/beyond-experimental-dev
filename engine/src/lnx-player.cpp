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

// How Linux plays a movie: a program of its own draws it, mplayer or GStreamer
// (lnxmplayer.cpp has the class that starts it and tells it what to do), in a
// window over the player, and the engine draws the controller below that window

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "context.h"
#include "globals.h"
#include "graphics_util.h"
#include "interface-settings.h"
#include "player.h"
#include "redraw.h"
#include "stack.h"
#include "util.h"

#include "lnxmplayer.h"

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: the controller the engine draws below mplayer's video, as
// tall as the Mac and Windows players' one; the size of its thumb, and how
// often it shows the time while the movie plays (milliseconds)
#define CONTROLLER_HEIGHT 26
#define CONTROLLER_THUMB 10
#define CONTROLLER_TICK 250

////////////////////////////////////////////////////////////////////////////////

bool OXTPlayer::getversion(OXTStringRef& r_string)
{
	return OXTStringCreateWithNativeChars((const char_t*)"2.0", 3, r_string);
}

void OXTPlayer::system_close(void)
{
	if (m_player != NULL)
		delete m_player;
}

// The window of the video is gone (in the SIGCHLD handler) when the program that
// plays has ended, which most likely means that it is not on this computer
bool OXTPlayer::system_isthere(void)
{
	return MPlayer::getlastwindow() != DNULL;
}

bool OXTPlayer::system_loadsonopen(void)
{
	return getflag(F_ALWAYS_BUFFER) && !isbuffering();
}

bool OXTPlayer::system_prepare(void)
{
    if ( m_player == NULL )
        m_player = new (nothrow) MPlayer();
    
    // OK-2009-01-09: [[Bug 1161]] - File resolving code standardized between image and player.
    // OXTPlayer::init appears to duplicate the filename buffer, so freeing it after the call should be ok.
    OXTAutoStringRef t_filename;
    getstack() -> resolve_filename(filename, &t_filename);
    
    Boolean t_success;
    OXTAutoStringRefAsCString t_filename_cstring;
    /* UNCHECKED */ t_filename_cstring . Lock(*t_filename);
    t_success = (m_player -> init(*t_filename_cstring, getstack(), x11_getvideorect()));
    
    m_controller_time = 0;
    m_controller_duration = 0;
    x11_redrawcontroller();
    
    return t_success != False;
}

bool OXTPlayer::system_playpause(Boolean on)
{
    if ( m_player != NULL)
        m_player -> play(!on) ;
    
    // Playing, the controller shows the time as it moves on; paused, the
    // time it stopped at
    if (on)
        x11_synccontroller();
    else if (x11_hascontroller())
        OXTscreen -> addtimer(this, OXTM_internal, CONTROLLER_TICK);
    x11_redrawcontroller();
    
    return true;
}

void OXTPlayer::system_playstep(int p_direction)
{
    if ( m_player == NULL)
        return;
    
    if (p_direction > 0)
        m_player -> seek() ;
    else
        m_player -> seek(-5) ;
}

bool OXTPlayer::system_playstop(void)
{
    if ( m_player != NULL)
        m_player -> pause();
    
    m_controller_time = 0;
    x11_redrawcontroller();
    
    return true;
}

// As in Revolution 6.7, the video goes away with its player
void OXTPlayer::washidden(void)
{
    playstop();
}

void OXTPlayer::applyrect(const OXTRectangle& nrect)
{
    rect = nrect;
    if ( m_player != NULL ) 
        m_player -> resize(x11_getvideorect());
}

OXTPlayerDuration OXTPlayer::getduration()
{
    if ( m_player != NULL)
        return ( m_player -> getduration() ) ;
    else 
        return 0;
}

// The size that shows the movie at its own one, which the formattedWidth and the
// formattedHeight are: x11_getvideorect the other way round. (OXT-Beyond: they
// were 0.)
OXTRectangle OXTPlayer::system_getpreferredrect(void)
{
    uint4 t_width, t_height;
    if ( m_player == NULL || !m_player -> isrunning() || !m_player -> getvideosize(t_width, t_height) )
        return OXTRectangleMake(0, 0, 0, 0);

    if (x11_hascontroller())
    {
        const OXTRectangle t_active = getactiverect();
        t_width += rect . width - t_active . width;
        t_height += rect . height - t_active . height + CONTROLLER_HEIGHT;
    }
    return OXTRectangleMake(0, 0, OXTMin(t_width, uint4(INT16_MAX)), OXTMin(t_height, uint4(INT16_MAX)));
}

OXTPlayerDuration OXTPlayer::gettimescale()
{
    if ( m_player != NULL)
        return ( m_player -> gettimescale() ) ;
    else 
        return 0;
}

OXTPlayerDuration OXTPlayer::getmoviecurtime()
{
    if ( m_player != NULL)
        return ( m_player -> getcurrenttime() ) ;
    else 
        return 0;
}

OXTPlayerDuration OXTPlayer::getmovieloadedtime(void)
{
    return 0;
}

void OXTPlayer::setcurtime(OXTPlayerDuration newtime, bool notify)
{
    lasttime = newtime;
    if ( m_player != NULL && m_player -> isrunning())
    {
        m_player -> setcurrenttime ( newtime ) ;
        m_controller_time = newtime;
        x11_redrawcontroller();
    }
}

// (mplayer plays all of a movie)
void OXTPlayer::setselection(bool notify)
{
}

void OXTPlayer::setcallbacks(OXTStringRef p_callbacks)
{
    OXTValueAssign(userCallbackStr, p_callbacks);
}

void OXTPlayer::setlooping(Boolean loop)
{
    if ( m_player != NULL)
        m_player -> setlooping ( loop ) ;
}

void OXTPlayer::setplayrate()
{
    if ( m_player != NULL)
        m_player -> setspeed( rate ) ;
    if (rate != 0)
        state &= ~CS_PAUSED;
    else
        state |= CS_PAUSED;
}

Boolean OXTPlayer::ispaused()
{
    if ( m_player != NULL)
        return ( m_player -> ispaused() ) ; 
    else 
        return false ;
}

uint2 OXTPlayer::system_getloudness(void)
{
    if ( m_player != NULL)
        return ( m_player -> getloudness () ) ;
    else 
        return 100; // Return 100% as the default
}

void OXTPlayer::system_setloudness(void)
{
    if ( m_player != NULL)
        m_player -> setloudness ( loudness );
}

pid_t OXTPlayer::getpid(void)
{
    if ( m_player != NULL )
        return m_player -> getpid();
    return 0;
}

void OXTPlayer::shutdown(void)
{
    if ( m_player != NULL) m_player -> shutdown(); 
}

bool OXTPlayer::takeended(void)
{
    return m_player != NULL && m_player -> takeended();
}

//// The controller
//
// mplayer only draws the video, in a window of its own (lnxmplayer.cpp):
// the engine draws the controller below that window, after the Mac and
// Windows players' one (player-platform.cpp), with a play/pause button and
// a well to seek in. Its colors are theirs: the backColor of the player
// for the icons and the thumb, the hiliteColor for the part played.

bool OXTPlayer::x11_hascontroller(void)
{
    return getflag(F_SHOW_CONTROLLER) && getactiverect() . height > CONTROLLER_HEIGHT;
}

OXTRectangle OXTPlayer::x11_getcontrollerrect(void)
{
    OXTRectangle t_rect;
    t_rect = getactiverect();
    t_rect . y += t_rect . height - CONTROLLER_HEIGHT;
    t_rect . height = CONTROLLER_HEIGHT;
    return t_rect;
}

OXTRectangle OXTPlayer::x11_getcontrollerwellrect(void)
{
    OXTRectangle t_rect;
    t_rect = x11_getcontrollerrect();
    if (t_rect . width < 3 * CONTROLLER_HEIGHT)
        return OXTRectangleMake(t_rect . x, t_rect . y, 0, 0);
    return OXTRectangleMake(t_rect . x + CONTROLLER_HEIGHT, t_rect . y, t_rect . width - CONTROLLER_HEIGHT - CONTROLLER_HEIGHT / 3, CONTROLLER_HEIGHT);
}

// The rect of mplayer's window: above the controller when there is one
OXTRectangle OXTPlayer::x11_getvideorect(void)
{
    if (!x11_hascontroller())
        return rect;
    
    OXTRectangle t_rect;
    t_rect = getactiverect();
    t_rect . height -= CONTROLLER_HEIGHT;
    return t_rect;
}

void OXTPlayer::showcontroller(Boolean show)
{
    if (m_player != NULL)
        m_player -> resize(x11_getvideorect());
    if (show && x11_controllerplaying())
        OXTscreen -> addtimer(this, OXTM_internal, CONTROLLER_TICK);
    layer_redrawall();
}

bool OXTPlayer::x11_controllerplaying(void)
{
    return getstate(CS_PREPARED) && m_player != NULL && m_player -> isrunning() && m_player -> isplaying();
}

static void x11_setcontrollerfill(OXTGContextRef p_gcontext, const OXTColor& p_color)
{
    OXTGContextSetFillRGBAColor(p_gcontext, p_color . red / 65535.0f, p_color . green / 65535.0f, p_color . blue / 65535.0f, 1.0f);
}

void OXTPlayer::system_draw(OXTDC *dc)
{
    if (!x11_hascontroller())
        return;
    
    OXTRectangle t_rect;
    t_rect = x11_getcontrollerrect();
    
    OXTColor t_icon_color, t_played_color;
    uint2 t_index;
    if (getcindex(DI_BACK, t_index))
        t_icon_color = colors[t_index];
    else
        t_icon_color . red = t_icon_color . green = t_icon_color . blue = 0xFFFF;
    if (getcindex(DI_HILITE, t_index))
        t_played_color = colors[t_index];
    else
        t_played_color = OXTInterfaceSystemColorSettings() . hilite_color;
    
    dc -> save();
    dc -> cliprect(t_rect);
    
    OXTGContextRef t_gcontext;
    t_gcontext = nil;
    if (dc -> lockgcontext(t_gcontext))
    {
        OXTGContextAddRectangle(t_gcontext, OXTRectangleToOXTGRectangle(t_rect));
        OXTGContextSetFillRGBAColor(t_gcontext, 0x22 / 255.0f, 0x22 / 255.0f, 0x22 / 255.0f, 1.0f);
        OXTGContextFill(t_gcontext);
        
        OXTGContextSetShouldAntialias(t_gcontext, true);
        
        // The play/pause button: two bars while the movie plays, a triangle
        // otherwise
        OXTGFloat t_x, t_y, t_size;
        t_x = t_rect . x;
        t_y = t_rect . y;
        t_size = CONTROLLER_HEIGHT;
        if (x11_controllerplaying())
        {
            OXTGContextAddRectangle(t_gcontext, OXTGRectangleMake(t_x + 0.3f * t_size, t_y + 0.3f * t_size, 0.15f * t_size, 0.4f * t_size));
            OXTGContextAddRectangle(t_gcontext, OXTGRectangleMake(t_x + 0.55f * t_size, t_y + 0.3f * t_size, 0.15f * t_size, 0.4f * t_size));
        }
        else
        {
            OXTGContextMoveTo(t_gcontext, OXTGPointMake(t_x + 0.35f * t_size, t_y + 0.3f * t_size));
            OXTGContextLineTo(t_gcontext, OXTGPointMake(t_x + 0.35f * t_size, t_y + 0.7f * t_size));
            OXTGContextLineTo(t_gcontext, OXTGPointMake(t_x + 0.68f * t_size, t_y + 0.5f * t_size));
            OXTGContextCloseSubpath(t_gcontext);
        }
        x11_setcontrollerfill(t_gcontext, t_icon_color);
        OXTGContextFill(t_gcontext);
        
        // The well, the part played and the thumb at the current time
        OXTRectangle t_well;
        t_well = x11_getcontrollerwellrect();
        if (t_well . width > CONTROLLER_THUMB)
        {
            OXTGFloat t_start, t_position, t_middle;
            t_start = t_well . x + CONTROLLER_THUMB / 2.0f;
            t_position = t_start;
            if (m_controller_duration > 0)
                t_position += (t_well . width - CONTROLLER_THUMB) * (OXTGFloat)OXTMin(m_controller_time, m_controller_duration) / m_controller_duration;
            t_middle = t_well . y + CONTROLLER_HEIGHT / 2.0f;
            
            OXTGContextAddRoundedRectangle(t_gcontext, OXTGRectangleMake(t_well . x, t_middle - 3, t_well . width, 6), OXTGSizeMake(6, 6));
            OXTGContextSetFillRGBAColor(t_gcontext, 0.0f, 0.0f, 0.0f, 1.0f);
            OXTGContextFill(t_gcontext);
            
            if (t_position > t_start)
            {
                OXTGContextAddRoundedRectangle(t_gcontext, OXTGRectangleMake(t_well . x + 1, t_middle - 2, t_position - t_well . x - 1, 4), OXTGSizeMake(4, 4));
                x11_setcontrollerfill(t_gcontext, t_played_color);
                OXTGContextFill(t_gcontext);
            }
            
            OXTGContextAddEllipse(t_gcontext, OXTGPointMake(t_position, t_middle), OXTGSizeMake(CONTROLLER_THUMB / 2.0f, CONTROLLER_THUMB / 2.0f), 0);
            x11_setcontrollerfill(t_gcontext, t_icon_color);
            OXTGContextFill(t_gcontext);
        }
        
        dc -> unlockgcontext(t_gcontext);
    }
    
    dc -> restore();
}

void OXTPlayer::x11_redrawcontroller(void)
{
    if (x11_hascontroller())
        layer_redrawrect(x11_getcontrollerrect());
}

// Reads the time and duration the controller shows from mplayer
void OXTPlayer::x11_synccontroller(void)
{
    if (m_player == NULL || !m_player -> isrunning() || m_controller_seeking)
        return;
    m_controller_duration = m_player -> getduration();
    m_controller_time = m_player -> getcurrenttime();
}

// While the movie plays, the controller shows its time every CONTROLLER_TICK
void OXTPlayer::x11_controllertick(void)
{
    if (!opened || !x11_hascontroller() || !x11_controllerplaying())
        return;
    x11_synccontroller();
    x11_redrawcontroller();
    OXTscreen -> addtimer(this, OXTM_internal, CONTROLLER_TICK);
}

bool OXTPlayer::system_timer(OXTNameRef mptr, OXTParameter *params)
{
    if (OXTNameIsEqualToCaseless(mptr, OXTM_internal))
    {
        x11_controllertick();
        return true;
    }
    
    // mplayer has ended (at the end of the movie): the controller shows
    // that end, as mplayer cannot tell the time any more
    if (OXTNameIsEqualToCaseless(mptr, OXTM_play_stopped))
    {
        m_controller_time = m_controller_duration;
        x11_redrawcontroller();
    }
    
    return false;
}

// While the mouse is down in the controller's well, the movie follows it
// (when the mouse went up elsewhere, as under a dialog the script opened
// on mouseDown, the seek has ended)
bool OXTPlayer::system_holdsmouse(void)
{
    if (!getstate(CS_MFOCUSED))
        m_controller_seeking = false;
    return m_controller_seeking;
}

void OXTPlayer::system_mousemove(int2 x, int2 y)
{
    x11_controllerseek(x);
}

// A click at mx, my: false when it is not on the controller
bool OXTPlayer::system_mousedown(void)
{
    if (!x11_hascontroller() || !OXTU_point_in_rect(x11_getcontrollerrect(), mx, my))
        return false;
    
    if (mx < x11_getcontrollerrect() . x + CONTROLLER_HEIGHT)
    {
        if (x11_controllerplaying())
            playpause(True);
        else if (getstate(CS_PREPARED))
            playpause(False);
        else
            playstart(kOXTEmptyString);
    }
    else if (OXTU_point_in_rect(x11_getcontrollerwellrect(), mx, my))
    {
        m_controller_seeking = true;
        x11_controllerseek(mx);
    }
    
    return true;
}

// Seeks to the time at x in the well (mplayer starts again, paused, if it
// has played the movie to its end)
void OXTPlayer::x11_controllerseek(int2 x)
{
    OXTRectangle t_well;
    t_well = x11_getcontrollerwellrect();
    if (t_well . width <= CONTROLLER_THUMB)
        return;
    
    if (!getstate(CS_PREPARED) && !prepare(kOXTEmptyString))
        return;
    if (m_player == NULL || !m_player -> restart())
        return;
    if (m_controller_duration == 0)
        m_controller_duration = m_player -> getduration();
    if (m_controller_duration == 0)
        return;
    
    int32_t t_range, t_offset;
    t_range = t_well . width - CONTROLLER_THUMB;
    t_offset = OXTClamp(x - t_well . x - CONTROLLER_THUMB / 2, 0, t_range);
    
    uint4 t_time;
    t_time = (uint4)((uint64_t)m_controller_duration * t_offset / t_range);
    if (t_time != m_controller_time)
        setcurtime(t_time, false);
}

// The mouse is up: a seek in the well has ended
bool OXTPlayer::system_mouseup(void)
{
    if (!m_controller_seeking)
        return x11_hascontroller() && OXTU_point_in_rect(x11_getcontrollerrect(), mx, my);
    
    m_controller_seeking = false;
    message_with_args(OXTM_current_time_changed, m_controller_time);
    return true;
}
