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

/* The web engine's player (player-legacy.cpp has the rest of it): a <video>
 * element of the page (em-player.js), placed over the stack's canvas as
 * the player's native layer, as a widget's element is.
 *
 * Times are in milliseconds, so the timeScale is 1000, as on Linux. The
 * page loads a movie while the engine runs on, so preparing one waits
 * (as the desktop's players do) until the browser knows its duration
 * and size, or that it cannot play it. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"

#include "util.h"
#include "stack.h"
#include "card.h"
#include "context.h"
#include "param.h"
#include "globals.h"
#include "scriptresult.h"
#include "engine-settings.h"
#include "osspec.h"
#include "player.h"
#include "graphics_util.h"

#include "em-async.h"
#include "jsobject.h"

////////////////////////////////////////////////////////////////////////////////

extern "C" uintptr_t OXTEmscriptenPlayerCreate(uint32_t p_id);
extern "C" void OXTEmscriptenPlayerDestroy(uint32_t p_id);
extern "C" bool OXTEmscriptenPlayerSetSource(uint32_t p_id, const unichar_t *p_path, uint32_t p_length);
extern "C" int32_t OXTEmscriptenPlayerGetState(uint32_t p_id);
extern "C" void OXTEmscriptenPlayerPlay(uint32_t p_id);
extern "C" void OXTEmscriptenPlayerPause(uint32_t p_id);
extern "C" bool OXTEmscriptenPlayerIsPaused(uint32_t p_id);
extern "C" double OXTEmscriptenPlayerGetTime(uint32_t p_id);
extern "C" void OXTEmscriptenPlayerSetTime(uint32_t p_id, double p_time);
extern "C" double OXTEmscriptenPlayerGetDuration(uint32_t p_id);
extern "C" double OXTEmscriptenPlayerGetLoaded(uint32_t p_id);
extern "C" void OXTEmscriptenPlayerGetVideoSize(uint32_t p_id, int32_t *r_width, int32_t *r_height);
extern "C" void OXTEmscriptenPlayerSetLooping(uint32_t p_id, bool p_looping);
extern "C" void OXTEmscriptenPlayerSetRate(uint32_t p_id, double p_rate);
extern "C" void OXTEmscriptenPlayerSetVolume(uint32_t p_id, uint32_t p_volume);
extern "C" uint32_t OXTEmscriptenPlayerGetVolume(uint32_t p_id);
extern "C" void OXTEmscriptenPlayerSetControls(uint32_t p_id, bool p_show);
extern "C" void OXTEmscriptenPlayerSetSelection(uint32_t p_id, double p_start, double p_end, bool p_only);
extern "C" void OXTEmscriptenPlayerSetCallbacks(uint32_t p_id, const double *p_times, uint32_t p_count);

extern "C" OXTJSObjectRef OXTEmscriptenJSObjectFromID(OXTJSObjectID p_id);

/* The events of a player's element (LiveCodePlayer.kReady ...); a
 * callback's is kOXTEmscriptenPlayerEventCallback plus its index */
enum OXTEmscriptenPlayerEvent
{
	kOXTEmscriptenPlayerEventReady = 1,
	kOXTEmscriptenPlayerEventEnded = 2,
	kOXTEmscriptenPlayerEventPlayed = 3,
	kOXTEmscriptenPlayerEventPaused = 4,
	kOXTEmscriptenPlayerEventSeeked = 5,
	kOXTEmscriptenPlayerEventFailed = 6,
	kOXTEmscriptenPlayerEventTimeChanged = 7,
	kOXTEmscriptenPlayerEventCallback = 100,
};

/* The time scale: milliseconds */
static const double kOXTWebPlayerTimeScale = 1000.0;

/* How long preparing a movie waits for the browser to load it (seconds) */
static const real64_t kOXTWebPlayerLoadTimeout = 15.0;

/* A callback of the player: at <time> (in the time scale), send <message>
 * with <parameter> */
struct OXTWebPlayerCallback
{
	double time;
	OXTNameRef message;
	OXTStringRef parameter;
};

struct OXTWebPlayer
{
	uint32_t id;
	OXTJSObjectRef element;
	OXTWebPlayerCallback *callbacks;
	uindex_t callback_count;
};

static uint32_t s_web_player_next_id = 1;

////////////////////////////////////////////////////////////////////////////////

static double
web_seconds(OXTPlayerDuration p_time)
{
	return p_time / kOXTWebPlayerTimeScale;
}

static OXTPlayerDuration
web_duration(double p_seconds)
{
	if (!(p_seconds > 0))
		return 0;
	return (OXTPlayerDuration)(p_seconds * kOXTWebPlayerTimeScale + 0.5);
}

static void
web_freecallbacks(OXTWebPlayer *p_web)
{
	for (uindex_t i = 0; i < p_web->callback_count; i++)
	{
		OXTValueRelease(p_web->callbacks[i].message);
		OXTValueRelease(p_web->callbacks[i].parameter);
	}
	delete[] p_web->callbacks;
	p_web->callbacks = nil;
	p_web->callback_count = 0;
}

OXTPlayer *
OXTPlayer::web_find(uint32_t p_id)
{
	for (OXTPlayerHandle t_player(OXTPlayer::getplayers()); t_player.IsValid(); t_player = t_player->getnextplayer())
	{
		if (t_player->m_web != nil && t_player->m_web->id == p_id)
			return t_player;
	}
	return nil;
}

bool
OXTPlayer::web_haselement(void)
{
	return m_web != nil && m_web->element != nil;
}

/* Makes the player's element, and puts it over the stack's canvas */
bool
OXTPlayer::web_create(void)
{
	if (m_web == nil)
	{
		m_web = new (nothrow) OXTWebPlayer;
		if (m_web == nil)
			return false;
		m_web->id = 0;
		m_web->element = nil;
		m_web->callbacks = nil;
		m_web->callback_count = 0;
	}

	if (m_web->element != nil)
		return true;

	m_web->id = s_web_player_next_id++;
	OXTJSObjectRef t_element;
	t_element = OXTEmscriptenJSObjectFromID(OXTEmscriptenPlayerCreate(m_web->id));
	if (t_element == nil)
	{
		OXTEmscriptenPlayerDestroy(m_web->id);
		return false;
	}
	m_web->element = t_element;

	SetNativeView(t_element);
	return true;
}

bool
OXTPlayer::getversion(OXTStringRef& r_string)
{
	r_string = OXTValueRetain(kOXTEmptyString);
	return true;
}

/* Removes the player's element from the page, and forgets it */
void
OXTPlayer::web_release(void)
{
	if (m_web == nil)
		return;

	if (m_web->element != nil)
	{
		SetNativeView(nil);
		OXTEmscriptenPlayerDestroy(m_web->id);
		OXTValueRelease(m_web->element);
		m_web->element = nil;
	}

	web_freecallbacks(m_web);
	delete m_web;
	m_web = nil;
}

void
OXTPlayer::system_close(void)
{
	web_release();
}

/* As the Mac and Windows players do, the page loads the movie when the
 * player opens, so it shows its first frame (play videoClip prepares
 * its player once it has placed it) */
bool
OXTPlayer::system_loadsonopen(void)
{
	return !disposable;
}

bool
OXTPlayer::system_isthere(void)
{
	return true;
}

bool
OXTPlayer::system_prepare(void)
{
	OXTAutoStringRef t_path;
	if (!resolveplayerfilename(filename, &t_path))
		t_path = filename;

	if (!web_create())
		return false;

	OXTAutoStringRefAsUTF16String t_path_u16;
	if (!t_path_u16.Lock(*t_path) ||
	    !OXTEmscriptenPlayerSetSource(m_web->id, t_path_u16.Ptr(), t_path_u16.Size()))
	{
		web_release();
		OXTScriptResultSet("could not create movie reference");
		return false;
	}

	OXTEmscriptenPlayerSetLooping(m_web->id, getflag(F_LOOPING));
	OXTEmscriptenPlayerSetVolume(m_web->id, loudness);
	OXTEmscriptenPlayerSetControls(m_web->id, getflag(F_SHOW_CONTROLLER) && getflag(F_VISIBLE));
	if (rate > 0)
		OXTEmscriptenPlayerSetRate(m_web->id, rate);
	setselection(false);
	web_synccallbacks();

	/* Waits until the browser knows the movie's duration and size, as
	 * the desktop's players do, unless the engine cannot wait (in a
	 * handler that the page called) */
	if (OXTEmscriptenAsyncCanYield())
	{
		real64_t t_deadline = OXTS_time() + kOXTWebPlayerLoadTimeout;
		while (!OXTEngineIsQuitting() && m_web != nil &&
		       OXTEmscriptenPlayerGetState(m_web->id) == 0 &&
		       OXTS_time() < t_deadline)
		{
			OXTscreen->wait(0.1, False, True);
		}

		if (m_web == nil || OXTEmscriptenPlayerGetState(m_web->id) < 0)
		{
			web_release();
			OXTScriptResultSet("could not create movie reference");
			return false;
		}
	}

	if (lasttime != 0)
		OXTEmscriptenPlayerSetTime(m_web->id, web_seconds(lasttime));

	web_fitmovie();
	OXTScriptResultClear();
	return true;
}

/* A player that play videoClip made, at a point, takes the movie's size */
void
OXTPlayer::web_fitmovie(void)
{
	if (!disposable || rect.width > 1 || rect.height > 1)
		return;

	OXTRectangle t_movie;
	t_movie = system_getpreferredrect();
	if (t_movie.width == 0 || t_movie.height == 0)
		return;

	OXTRectangle t_rect;
	t_rect.width = t_movie.width;
	t_rect.height = t_movie.height;
	t_rect.x = rect.x - t_movie.width / 2;
	t_rect.y = rect.y - t_movie.height / 2;
	setrect(t_rect);
	layer_redrawall();
}

/* As the Mac and Windows players do, playing a paused movie sends
 * playStarted, and pausing a playing one playPaused */
bool
OXTPlayer::system_playpause(Boolean on)
{
	if (!web_haselement())
		return false;

	if (on)
		OXTEmscriptenPlayerPause(m_web->id);
	else
		OXTEmscriptenPlayerPlay(m_web->id);

	if (getstate(CS_PAUSED) && !on)
		timer(OXTM_play_started, nil);
	else if (!getstate(CS_PAUSED) && on)
		timer(OXTM_play_paused, nil);
	return true;
}

/* A step is about a frame */
void
OXTPlayer::system_playstep(int p_direction)
{
	if (!web_haselement())
		return;

	if (!OXTEmscriptenPlayerIsPaused(m_web->id))
	{
		OXTEmscriptenPlayerPause(m_web->id);
		state |= CS_PAUSED;
	}

	double t_time;
	t_time = OXTEmscriptenPlayerGetTime(m_web->id) + p_direction / 30.0;
	t_time = OXTClamp(t_time, 0.0, OXTEmscriptenPlayerGetDuration(m_web->id));
	OXTEmscriptenPlayerSetTime(m_web->id, t_time);
}

/* As the Mac and Windows players do, a player sends playStopped when
 * its movie ends, not when it is unloaded (its card closes, or its
 * filename changes); the card still hears of the end of a videoClip */
bool
OXTPlayer::system_playstop(void)
{
	web_release();
	return disposable != False;
}

/* A hidden player hides its video element as the Mac and Windows players
 * hide theirs, and plays on */
void
OXTPlayer::washidden(void)
{
}

/* The page's video element follows the rect (as the native layer of
 * the player, OXTObject::setrect moves it) */
void
OXTPlayer::applyrect(const OXTRectangle &nrect)
{
	rect = nrect;
}

OXTPlayerDuration
OXTPlayer::getduration()
{
	if (!web_haselement())
		return 0;
	return web_duration(OXTEmscriptenPlayerGetDuration(m_web->id));
}

OXTPlayerDuration
OXTPlayer::gettimescale()
{
	if (!web_haselement())
		return 0;
	return (OXTPlayerDuration)kOXTWebPlayerTimeScale;
}

OXTPlayerDuration
OXTPlayer::getmoviecurtime()
{
	if (!web_haselement())
		return lasttime;
	return web_duration(OXTEmscriptenPlayerGetTime(m_web->id));
}

OXTPlayerDuration
OXTPlayer::getmovieloadedtime(void)
{
	if (!web_haselement())
		return 0;
	return web_duration(OXTEmscriptenPlayerGetLoaded(m_web->id));
}

void
OXTPlayer::setcurtime(OXTPlayerDuration p_time, bool p_notify)
{
	lasttime = p_time;
	if (web_haselement())
		OXTEmscriptenPlayerSetTime(m_web->id, web_seconds(p_time));
}

/* The selection, and whether only it plays */
void
OXTPlayer::setselection(bool p_notify)
{
	if (!web_haselement())
		return;

	bool t_has_selection;
	t_has_selection = starttime != MAXUINT4 && endtime != MAXUINT4 && endtime > starttime;
	OXTEmscriptenPlayerSetSelection(m_web->id,
	                               t_has_selection ? web_seconds(starttime) : -1.0,
	                               t_has_selection ? web_seconds(endtime) : -1.0,
	                               t_has_selection && getflag(F_PLAY_SELECTION));
}

void
OXTPlayer::setlooping(Boolean p_loop)
{
	if (web_haselement())
		OXTEmscriptenPlayerSetLooping(m_web->id, p_loop == True);
}

/* A playRate above zero plays at that rate (browsers play no rate below
 * zero, so such a rate pauses), and zero pauses. As the Mac and Windows
 * players do, a playRate that plays a paused movie sends playStarted, and
 * one that pauses it playPaused */
void
OXTPlayer::setplayrate()
{
	if (!web_haselement())
	{
		setstate(rate == 0, CS_PAUSED);
		return;
	}

	if (rate > 0)
	{
		OXTEmscriptenPlayerSetRate(m_web->id, rate);
		if (OXTEmscriptenPlayerIsPaused(m_web->id))
			OXTEmscriptenPlayerPlay(m_web->id);
	}
	else
		OXTEmscriptenPlayerPause(m_web->id);

	if (rate > 0 && getstate(CS_PAUSED))
		timer(OXTM_play_started, nil);
	else if (rate <= 0 && !getstate(CS_PAUSED))
		timer(OXTM_play_paused, nil);
	setstate(rate <= 0, CS_PAUSED);
}

Boolean
OXTPlayer::ispaused()
{
	if (!web_haselement())
		return True;
	return OXTEmscriptenPlayerIsPaused(m_web->id);
}

void
OXTPlayer::showcontroller(Boolean p_show)
{
	if (web_haselement())
		OXTEmscriptenPlayerSetControls(m_web->id, p_show == True);
}

void
OXTPlayer::system_setloudness(void)
{
	if (web_haselement())
		OXTEmscriptenPlayerSetVolume(m_web->id, loudness);
}

/* The volume, as the user may have set it with the browser's controls */
uint2
OXTPlayer::system_getloudness(void)
{
	if (!web_haselement())
		return loudness;
	return OXTMin(OXTEmscriptenPlayerGetVolume(m_web->id), 100U);
}

OXTRectangle
OXTPlayer::system_getpreferredrect(void)
{
	int32_t t_width = 0, t_height = 0;
	if (web_haselement())
		OXTEmscriptenPlayerGetVideoSize(m_web->id, &t_width, &t_height);
	return OXTRectangleMake(0, 0, OXTMax(t_width, 0), OXTMax(t_height, 0));
}

void
OXTPlayer::setcallbacks(OXTStringRef p_callbacks)
{
	OXTValueAssign(userCallbackStr, p_callbacks);
	web_synccallbacks();
}

/* The callbacks property: lines of a time and a message, with an optional
 * parameter after the message (by default, the time) */
void
OXTPlayer::web_synccallbacks(void)
{
	if (m_web == nil)
		return;

	web_freecallbacks(m_web);

	uindex_t t_count = 0;
	OXTAutoProperListRef t_list;
	if (!OXTStringIsEmpty(userCallbackStr) &&
	    OXTStringSplitByDelimiter(userCallbackStr, kOXTLineEndString, kOXTStringOptionCompareExact, &t_list))
		t_count = OXTProperListGetLength(*t_list);

	if (t_count > 0)
		m_web->callbacks = new (nothrow) OXTWebPlayerCallback[t_count];
	if (m_web->callbacks == nil)
		t_count = 0;

	uindex_t t_used = 0;
	for (uindex_t i = 0; i < t_count; i++)
	{
		OXTStringRef t_line;
		t_line = static_cast<OXTStringRef>(OXTProperListFetchElementAtIndex(*t_list, i));

		uindex_t t_comma;
		if (!OXTStringFirstIndexOfChar(t_line, ',', 0, kOXTStringOptionCompareExact, t_comma))
			continue;

		OXTAutoStringRef t_time_string, t_rest;
		OXTAutoNumberRef t_time;
		if (!OXTStringCopySubstring(t_line, OXTRangeMake(0, t_comma), &t_time_string) ||
		    !OXTStringCopySubstring(t_line, OXTRangeMakeMinMax(t_comma + 1, OXTStringGetLength(t_line)), &t_rest))
			continue;

		/* The message, then its parameter after a space */
		uindex_t t_start = 0, t_length = OXTStringGetLength(*t_rest);
		while (t_start < t_length && isspace(OXTStringGetCharAtIndex(*t_rest, t_start)))
			t_start++;
		uindex_t t_space = t_start;
		while (t_space < t_length && !isspace(OXTStringGetCharAtIndex(*t_rest, t_space)))
			t_space++;

		OXTAutoStringRef t_message, t_parameter;
		OXTNewAutoNameRef t_message_name;
		if (!OXTStringCopySubstring(*t_rest, OXTRangeMakeMinMax(t_start, t_space), &t_message) ||
		    OXTStringIsEmpty(*t_message) ||
		    !OXTNameCreate(*t_message, &t_message_name))
			continue;
		if (t_space < t_length)
		{
			if (!OXTStringCopySubstring(*t_rest, OXTRangeMakeMinMax(t_space, t_length), &t_parameter))
				continue;
		}
		else
			t_parameter = *t_time_string;

		OXTWebPlayerCallback &t_callback = m_web->callbacks[t_used];
		if (OXTNumberParse(*t_time_string, &t_time))
			t_callback.time = OXTNumberFetchAsReal(*t_time);
		else
			t_callback.time = 0;
		t_callback.message = OXTValueRetain(*t_message_name);
		t_callback.parameter = OXTValueRetain(*t_parameter);
		t_used++;
	}
	m_web->callback_count = t_used;

	if (m_web->element == nil)
		return;

	double *t_times = nil;
	if (t_used > 0)
		t_times = new (nothrow) double[t_used];
	if (t_times == nil)
		t_used = 0;
	for (uindex_t i = 0; i < t_used; i++)
		t_times[i] = web_seconds(m_web->callbacks[i].time);
	OXTEmscriptenPlayerSetCallbacks(m_web->id, t_times, t_used);
	delete[] t_times;
}

/* The element's video is inside the player's border */
OXTRectangle
OXTPlayer::GetNativeViewRect(const OXTRectangle &p_object_rect)
{
	return OXTU_reduce_rect(p_object_rect, getflag(F_SHOW_BORDER) ? borderwidth : 0);
}

/* The page plays the movie as the Mac and Windows players do, and so
 * sends playStarted and currentTimeChanged as they do */
bool
OXTPlayer::system_timer(OXTNameRef p_message, OXTParameter *p_params)
{
	if (OXTNameIsEqualToCaseless(p_message, OXTM_play_started))
		state &= ~CS_PAUSED;
	else if (OXTNameIsEqualToCaseless(p_message, OXTM_current_time_changed))
	{
		/* The time when the message is sent, and another may follow */
		if (p_params != nil)
		{
			state &= ~CS_CTC_PENDING;
			p_params->setn_argument(getmoviecurtime());
		}
	}
	return false;
}

/* The video element is hidden while the stack is edited: a play button
 * shows then, rather than an empty rectangle */
void
OXTPlayer::system_draw(OXTDC *p_dc)
{
	if (getstack()->gettool(this) == T_BROWSE)
		return;

	OXTColor t_color;
	t_color.red = t_color.green = t_color.blue = 0x6666;
	p_dc->setforeground(t_color);
	p_dc->fillrect(rect);
	if (rect.width >= 24 && rect.height >= 24)
	{
		int2 t_x = rect.x + rect.width / 2;
		int2 t_y = rect.y + rect.height / 2;
		OXTPoint t_play[3] = {{(int2)(t_x - 6), (int2)(t_y - 9)},
		                      {(int2)(t_x - 6), (int2)(t_y + 9)},
		                      {(int2)(t_x + 9), t_y}};
		p_dc->setforeground(OXTscreen->getwhite());
		p_dc->fillpolygon(t_play, 3);
	}
}

/* The browser draws the controls of a movie, and the mouse is theirs */
bool
OXTPlayer::system_holdsmouse(void)
{
	return false;
}

void
OXTPlayer::system_mousemove(int2 x, int2 y)
{
}

bool
OXTPlayer::system_mousedown(void)
{
	return false;
}

bool
OXTPlayer::system_mouseup(void)
{
	return false;
}

/* An event of the player's element: the movie loaded or failed, it
 * ended, the user played, paused or moved it with the browser's controls,
 * or it passed the time of a callback */
void
OXTPlayer::web_handleevent(uint32_t p_event)
{
	switch (p_event)
	{
		case kOXTEmscriptenPlayerEventReady:
			web_fitmovie();
			layer_redrawall();
			break;

		case kOXTEmscriptenPlayerEventFailed:
			if (disposable)
				OXTscreen->delaymessage(this, OXTM_play_stopped);
			break;

		case kOXTEmscriptenPlayerEventEnded:
			state |= CS_PAUSED;
			OXTscreen->delaymessage(this, OXTM_play_stopped);
			break;

		case kOXTEmscriptenPlayerEventPlayed:
			if (getstate(CS_PAUSED))
			{
				state &= ~CS_PAUSED;
				OXTscreen->delaymessage(this, OXTM_play_started);
			}
			break;

		case kOXTEmscriptenPlayerEventPaused:
			if (!getstate(CS_PAUSED))
			{
				state |= CS_PAUSED;
				OXTscreen->delaymessage(this, OXTM_play_paused);
			}
			break;

		/* As the Mac and Windows players do, one currentTimeChanged at a
		 * time: the message takes the time when it is sent (timer()) */
		case kOXTEmscriptenPlayerEventSeeked:
		case kOXTEmscriptenPlayerEventTimeChanged:
			if (!getstate(CS_CTC_PENDING))
			{
				OXTParameter *t_param = new (nothrow) OXTParameter;
				if (t_param != nil)
				{
					state |= CS_CTC_PENDING;
					t_param->setn_argument(getmoviecurtime());
					OXTscreen->addmessage(this, OXTM_current_time_changed, 0, t_param);
				}
			}
			break;

		default:
			if (p_event >= kOXTEmscriptenPlayerEventCallback && m_web != nil &&
			    p_event - kOXTEmscriptenPlayerEventCallback < m_web->callback_count)
			{
				OXTWebPlayerCallback &t_callback = m_web->callbacks[p_event - kOXTEmscriptenPlayerEventCallback];
				OXTParameter *t_param = new (nothrow) OXTParameter;
				if (t_param != nil)
				{
					t_param->setvalueref_argument(t_callback.parameter);
					OXTscreen->addmessage(this, t_callback.message, 0, t_param);
				}
			}
			break;
	}
}

/* Called by the page (em-player.js) for each event of a player's
 * element */
extern "C" OXT_DLLEXPORT_DEF void
OXTEmscriptenPlayerHandleEvent(uint32_t p_id, uint32_t p_event)
{
	OXTPlayer *t_player;
	t_player = OXTPlayer::web_find(p_id);
	if (t_player != nil)
		t_player->web_handleevent(p_event);
}
