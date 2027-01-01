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

#include "globdefs.h"

#include "platform.h"
#include "platform-internal.h"

#include "graphics_util.h"

////////////////////////////////////////////////////////////////////////////////

#if defined(FEATURE_PLATFORM_PLAYER)

// Whom the players of the system tell what happens. One that speaks while nobody is there to
// listen is not heard
static OXTPlatformPlayerHost *s_player_host = nullptr;

void OXTPlatformPlayerSetHost(OXTPlatformPlayerHost *p_host)
{
	s_player_host = p_host;
}

#ifdef TARGET_PLATFORM_WINDOWS

#define OXTPlatformAssertOnMainThread()

#else

#ifndef _PTHREAD_H
#include <pthread.h>
#endif

#define OXTPlatformAssertOnMainThread() do { OXTAssert(pthread_main_np() != 0); } while(0)

#endif

void OXTPlatformCallbackSendPlayerFrameChanged(OXTPlatformPlayerRef p_player)
{
	OXTPlatformAssertOnMainThread();
	if (s_player_host != nullptr)
		s_player_host->FrameChanged(p_player);
}

void OXTPlatformCallbackSendPlayerMarkerChanged(OXTPlatformPlayerRef p_player, OXTPlatformPlayerDuration p_time)
{
	OXTPlatformAssertOnMainThread();
	//OXTLog("Player(%p) -> MarkerChanged(%d)", p_player, p_time);
	if (s_player_host != nullptr)
		s_player_host->MarkerChanged(p_player, p_time);
}

void OXTPlatformCallbackSendPlayerCurrentTimeChanged(OXTPlatformPlayerRef p_player)
{
	OXTPlatformAssertOnMainThread();
	//OXTLog("Player(%p) -> CurrentTimeChanged()", p_player);
	if (s_player_host != nullptr)
		s_player_host->CurrentTimeChanged(p_player);
}

void OXTPlatformCallbackSendPlayerFinished(OXTPlatformPlayerRef p_player)
{
	OXTPlatformAssertOnMainThread();
	//OXTLog("Player(%p) -> Finished()", p_player);
	if (s_player_host != nullptr)
		s_player_host->Finished(p_player);
}

void OXTPlatformCallbackSendPlayerBufferUpdated(OXTPlatformPlayerRef p_player)
{
	OXTPlatformAssertOnMainThread();
	// OXTLog("Player(%p) -> BufferUpdated()", p_player);
	if (s_player_host != nullptr)
		s_player_host->BufferUpdated(p_player);
}

void OXTPlatformPlayerWaitForEvent(void)
{
	if (s_player_host != nullptr)
		s_player_host->WaitForEvent();
}

#endif // FEATURE_PLATFORM_PLAYER

////////////////////////////////////////////////////////////////////////////////

OXTPlatformPlayer::OXTPlatformPlayer(void)
{
	m_references = 1;
}

OXTPlatformPlayer::~OXTPlatformPlayer(void)
{
	// PM-2014-08-11: [[ Bug 13109 ]] Moved code to OXTPlatformPlayer::Release
}

void OXTPlatformPlayer::Retain(void)
{
	m_references += 1;
}

void OXTPlatformPlayer::Release(void)
{
	m_references -= 1;
	if (m_references == 0)
		delete this;
}

///////////////////////////////////////////////////////////////////////////////

void OXTPlatformPlayerRelease(OXTPlatformPlayerRef player)
{
	player -> Release();
}

void *OXTPlatformPlayerGetNativeView(OXTPlatformPlayerRef player)
{
	void *t_view;
	if (!player -> GetNativeView(t_view))
		return nil;
	
	return t_view;
}

bool OXTPlatformPlayerSetNativeParentView(OXTPlatformPlayerRef p_player, void *p_parent_view)
{
	return p_player -> SetNativeParentView(p_parent_view);
}


bool OXTPlatformPlayerIsPlaying(OXTPlatformPlayerRef player)
{
	return player -> IsPlaying();
}

void OXTPlatformStepPlayer(OXTPlatformPlayerRef player, int amount)
{
	player -> Step(amount);
}

void OXTPlatformStartPlayer(OXTPlatformPlayerRef player, double rate)
{
	player -> Start(rate);
}

/*
void OXTPlatformFastPlayer(OXTPlatformPlayerRef player, Boolean forward)
{
	player -> Fast(forward);
}

void OXTPlatformFastForwardPlayer(OXTPlatformPlayerRef player)
{
	player -> FastForward();
}

void OXTPlatformFastBackPlayer(OXTPlatformPlayerRef player)
{
	player -> FastBack();
}
*/

void OXTPlatformStopPlayer(OXTPlatformPlayerRef player)
{
	player -> Stop();
}

bool OXTPlatformLockPlayerBitmap(OXTPlatformPlayerRef player, const OXTGIntegerSize &p_size, OXTImageBitmap*& r_bitmap)
{
	return player -> LockBitmap(p_size, r_bitmap);
}

void OXTPlatformUnlockPlayerBitmap(OXTPlatformPlayerRef player, OXTImageBitmap *bitmap)
{
	player -> UnlockBitmap(bitmap);
}

void OXTPlatformSetPlayerProperty(OXTPlatformPlayerRef player, OXTPlatformPlayerProperty property, OXTPlatformPropertyType type, void *value)
{
	player -> SetProperty(property, type, value);
}

void OXTPlatformGetPlayerProperty(OXTPlatformPlayerRef player, OXTPlatformPlayerProperty property, OXTPlatformPropertyType type, void *value)
{
	player -> GetProperty(property, type, value);
}

void OXTPlatformCountPlayerTracks(OXTPlatformPlayerRef player, uindex_t& r_track_count)
{
	player -> CountTracks(r_track_count);
}

void OXTPlatformGetPlayerTrackProperty(OXTPlatformPlayerRef player, uindex_t index, OXTPlatformPlayerTrackProperty property, OXTPlatformPropertyType type, void *value)
{
	player -> GetTrackProperty(index, property, type, value);
}

void OXTPlatformSetPlayerTrackProperty(OXTPlatformPlayerRef player, uindex_t index, OXTPlatformPlayerTrackProperty property, OXTPlatformPropertyType type, void *value)
{
	player -> SetTrackProperty(index, property, type, value);
}

bool OXTPlatformFindPlayerTrackWithId(OXTPlatformPlayerRef player, uint32_t id, uindex_t& r_index)
{
	return player -> FindTrackWithId(id, r_index);
}

////////////////////////////////////////////////////////////////////////////////

#ifdef TARGET_PLATFORM_MACOS_X

class OXTAVFoundationPlayer;

extern OXTAVFoundationPlayer *OXTAVFoundationPlayerCreate(void);

// PM-2015-06-16: [[ Bug 13820 ]] Take into account the *player* property dontuseqt
void OXTPlatformCreatePlayer(bool dontuseqt, OXTPlatformPlayerRef& r_player)
{
	// OXT-Beyond: only a 32-bit engine had QuickTime, so a player whose
	// dontUseQT is false has nothing to play with, as in LiveCode's 64-bit
	// engine
	if (dontuseqt)
		r_player = (OXTPlatformPlayerRef)OXTAVFoundationPlayerCreate();
	else
		r_player = nil;
}

#endif

#ifdef TARGET_PLATFORM_WINDOWS
class OXTWin32DSPlayer;
extern OXTWin32DSPlayer *OXTWin32DSPlayerCreate(void);
void OXTPlatformCreatePlayer(bool dontuseqt, OXTPlatformPlayerRef &r_player)
{
	r_player = (OXTPlatformPlayerRef)OXTWin32DSPlayerCreate();
}
#endif

////////////////////////////////////////////////////////////////////////////////
