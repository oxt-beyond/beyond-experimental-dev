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

#include "prefix.h"
#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"
#include "sysdefs.h"
#include "object.h"
#include "stack.h"
#include "cdata.h"
#include "objptr.h"
#include "field.h"
#include "object.h"
#include "button.h"
#include "card.h"
#include "exec.h"
#include "player.h"
#include "exec-interface.h"
#include "filepath.h"

#include "osspec.h"

#include "player.h"

////////////////////////////////////////////////////////////////////////////////

OXTPropertyInfo OXTPlayer::kProperties[] =
{
	DEFINE_RW_OBJ_PROPERTY(P_FILE_NAME, OptionalString, OXTPlayer, FileName)
	DEFINE_RW_OBJ_PROPERTY(P_DONT_REFRESH, Bool, OXTPlayer, DontRefresh)
    // PM-2014-09-15: [[ Bug 13437 ]] Make sure the time-related vars are large enough to hold larger time values
	DEFINE_RW_OBJ_PROPERTY(P_CURRENT_TIME, Double, OXTPlayer, CurrentTime)
    // PM-2014-11-03: [[ Bug 13920 ]] Make sure the loadedTime property is defined
    DEFINE_RO_OBJ_PROPERTY(P_MOVIE_LOADED_TIME, Double, OXTPlayer, LoadedTime)
	DEFINE_RO_OBJ_PROPERTY(P_DURATION, Double, OXTPlayer, Duration)
	DEFINE_RW_OBJ_PROPERTY(P_LOOPING, Bool, OXTPlayer, Looping)
	DEFINE_RW_OBJ_PROPERTY(P_PAUSED, Bool, OXTPlayer, Paused)
	DEFINE_RW_OBJ_PROPERTY(P_ALWAYS_BUFFER, Bool, OXTPlayer, AlwaysBuffer)
	DEFINE_RW_OBJ_PROPERTY(P_PLAY_RATE, Double, OXTPlayer, PlayRate)
	DEFINE_RW_OBJ_PROPERTY(P_START_TIME, OptionalDouble, OXTPlayer, StartTime)
	DEFINE_RW_OBJ_PROPERTY(P_END_TIME, OptionalDouble, OXTPlayer, EndTime)
	DEFINE_RW_OBJ_PROPERTY(P_SHOW_BADGE, Bool, OXTPlayer, ShowBadge)
	DEFINE_RW_OBJ_PROPERTY(P_SHOW_CONTROLLER, Bool, OXTPlayer, ShowController)
	DEFINE_RW_OBJ_PROPERTY(P_PLAY_SELECTION, Bool, OXTPlayer, PlaySelection)
	DEFINE_RW_OBJ_PROPERTY(P_SHOW_SELECTION, Bool, OXTPlayer, ShowSelection)
	DEFINE_RW_OBJ_PROPERTY(P_CALLBACKS, String, OXTPlayer, Callbacks)
    DEFINE_RW_OBJ_PROPERTY(P_MOVIE_CONTROLLER_ID, Int32, OXTPlayer, MovieControllerId)
	DEFINE_RO_OBJ_SET_PROPERTY(P_MEDIA_TYPES, InterfaceMediaTypes, OXTPlayer, MediaTypes)
	DEFINE_RW_OBJ_PROPERTY(P_CURRENT_NODE, UInt16, OXTPlayer, CurrentNode)
	DEFINE_RW_OBJ_PROPERTY(P_PAN, Double, OXTPlayer, Pan)
	DEFINE_RW_OBJ_PROPERTY(P_TILT, Double, OXTPlayer, Tilt)
	DEFINE_RW_OBJ_PROPERTY(P_ZOOM, Double, OXTPlayer, Zoom)
	DEFINE_RO_OBJ_PROPERTY(P_TRACKS, String, OXTPlayer, Tracks)
    DEFINE_RO_OBJ_PROPERTY(P_TRACK_COUNT, UInt32, OXTPlayer, TrackCount)
	DEFINE_RO_OBJ_PROPERTY(P_NODES, String, OXTPlayer, Nodes)
	DEFINE_RO_OBJ_PROPERTY(P_HOT_SPOTS, String, OXTPlayer, HotSpots)
	DEFINE_RO_OBJ_CUSTOM_PROPERTY(P_CONSTRAINTS, MultimediaQTVRConstraints, OXTPlayer, Constraints)
    // PM-2015-06-01: [[ Bug 15439 ]] EnabledTracks should be RW
    DEFINE_RW_OBJ_LIST_PROPERTY(P_ENABLED_TRACKS, LinesOfLooseUInt, OXTPlayer, EnabledTracks)
    DEFINE_RW_OBJ_PROPERTY(P_PLAY_LOUDNESS, UInt16, OXTPlayer, PlayLoudness)
    DEFINE_RO_OBJ_PROPERTY(P_TIME_SCALE, Double, OXTPlayer, TimeScale)
    // SN-2014-08-06: [[ Bug 13115 ]] Missing formatted (width|height) in the property table
    DEFINE_RO_OBJ_PROPERTY(P_FORMATTED_HEIGHT, Int32, OXTPlayer, FormattedHeight)
    DEFINE_RO_OBJ_PROPERTY(P_FORMATTED_WIDTH, Int32, OXTPlayer, FormattedWidth)
    DEFINE_RW_OBJ_PROPERTY(P_DONT_USE_QT, Bool, OXTPlayer, DontUseQT)
    DEFINE_RW_OBJ_PROPERTY(P_LEFT_BALANCE, Double, OXTPlayer, LeftBalance)
    DEFINE_RW_OBJ_PROPERTY(P_RIGHT_BALANCE, Double, OXTPlayer, RightBalance)
    DEFINE_RW_OBJ_PROPERTY(P_AUDIO_PAN, Double, OXTPlayer, AudioPan)
#ifdef FEATURE_PLATFORM_PLAYER
    DEFINE_RO_OBJ_ENUM_PROPERTY(P_STATUS, InterfacePlayerStatus, OXTPlayer, Status)
    DEFINE_RW_OBJ_PROPERTY(P_MIRRORED, Bool, OXTPlayer, Mirrored)
#endif
};

OXTObjectPropertyTable OXTPlayer::kPropertyTable =
{
	&OXTControl::kPropertyTable,
	sizeof(kProperties) / sizeof(kProperties[0]),
	&kProperties[0],
	nil,
};

////////////////////////////////////////////////////////////////////////////////

static void OXTMultimediaQTVRConstraintsParse(OXTExecContext& ctxt, OXTStringRef p_input, OXTMultimediaTrackList& r_output)
{
}

static void OXTMultimediaQTVRConstraintsFormat(OXTExecContext& ctxt, const OXTMultimediaQTVRConstraints& p_input, OXTStringRef& r_output)
{
	if (OXTStringFormat(r_output, "%f,%f\n%f,%f\n%f,%f", p_input . minpan, p_input . maxpan,
						p_input . mintilt, p_input . maxtilt, p_input . minzoom, p_input . maxzoom))
		return;

	ctxt . Throw();
}

static void OXTMultimediaQTVRConstraintsFree(OXTExecContext& ctxt, OXTMultimediaTrackList& p_input)
{
}

static OXTExecCustomTypeInfo _kOXTMultimediaQTVRConstraintsTypeInfo =
{
	"Multimedia.QTVRConstraints",
	sizeof(OXTMultimediaQTVRConstraints),
	(void *)OXTMultimediaQTVRConstraintsParse,
	(void *)OXTMultimediaQTVRConstraintsFormat,
	(void *)OXTMultimediaQTVRConstraintsFree
};

//////////

static void OXTMultimediaTrackFormat(OXTExecContext& ctxt, const OXTMultimediaTrack& p_input, OXTStringRef& r_output)
{
	if (OXTStringFormat(r_output, "%d,%@,%d,%d", p_input . id, p_input . name,
									  p_input . offset, p_input . duration))
		return;

	ctxt . Throw();
}

static void OXTMultimediaTrackParse(OXTExecContext& ctxt, OXTStringRef p_input, OXTMultimediaTrack& r_output)
{
}

static void OXTMultimediaTrackFree(OXTExecContext& ctxt, OXTMultimediaTrack& p_input)
{
	OXTValueRelease(p_input . name);
}

static OXTExecCustomTypeInfo _kOXTMultimediaTrackTypeInfo =
{
	"Multimedia.Track",
	sizeof(OXTMultimediaTrack),
	(void *)OXTMultimediaTrackParse,
	(void *)OXTMultimediaTrackFormat,
	(void *)OXTMultimediaTrackFree
};

//////////

static void OXTMultimediaQTVRNodeFormat(OXTExecContext& ctxt, const OXTMultimediaQTVRNode& p_input, OXTStringRef& r_output)
{
	if (OXTStringFormat(r_output, "%d,%s", p_input . id, p_input . type == kOXTQTVRNodePanoramaType ? "panorama" : "object"))
		return;	

	ctxt . Throw();
}

static void OXTMultimediaQTVRNodeParse(OXTExecContext& ctxt, OXTStringRef p_input, OXTMultimediaQTVRNode& r_output)
{
}

static void OXTMultimediaQTVRNodeFree(OXTExecContext& ctxt, OXTMultimediaQTVRNode& p_input)
{
}

static OXTExecCustomTypeInfo _kOXTMultimediaQTVRNodeTypeInfo =
{
	"Multimedia.QTVRNode",
	sizeof(OXTMultimediaQTVRNode),
	(void *)OXTMultimediaQTVRNodeParse,
	(void *)OXTMultimediaQTVRNodeFormat,
	(void *)OXTMultimediaQTVRNodeFree
};

//////////

static void OXTMultimediaQTVRHotSpotFormat(OXTExecContext& ctxt, const OXTMultimediaQTVRHotSpot& p_input, OXTStringRef& r_output)
{
	switch (p_input . type)
	{
	case kOXTQTVRHotSpotLinkType:
		if (OXTStringFormat(r_output, "%d,%s", p_input . id, "link"))
			return;
		break;
	case kOXTQTVRHotSpotURLType:
		if (OXTStringFormat(r_output, "%d,%s", p_input . id, "url"))
			return;
		break;
	case kOXTQTVRHotSpotUndefinedType:
		if (OXTStringFormat(r_output, "%d,%s", p_input . id, "undefined"))
			return;
		break;
	}

	ctxt . Throw();
}

static void OXTMultimediaQTVRHotSpotParse(OXTExecContext& ctxt, OXTStringRef p_input, OXTMultimediaQTVRHotSpot& r_output)
{
}

static void OXTMultimediaQTVRHotSpotFree(OXTExecContext& ctxt, OXTMultimediaQTVRHotSpot& p_input)
{
}

static OXTExecCustomTypeInfo _kOXTMultimediaQTVRHotSpotTypeInfo =
{
	"Multimedia.QTVRHotSpot",
	sizeof(OXTMultimediaQTVRHotSpot),
	(void *)OXTMultimediaQTVRHotSpotParse,
	(void *)OXTMultimediaQTVRHotSpotFormat,
	(void *)OXTMultimediaQTVRHotSpotFree
};

//////////

static OXTExecSetTypeElementInfo _kOXTInterfaceMediaTypesElementInfo[] =
{	
	{ "video", PLAYER_MEDIA_TYPE_VIDEO_BIT },
	{ "audio", PLAYER_MEDIA_TYPE_AUDIO_BIT },
	{ "text", PLAYER_MEDIA_TYPE_TEXT_BIT },
	{ "qtvr", PLAYER_MEDIA_TYPE_QTVR_BIT },
	{ "sprite", PLAYER_MEDIA_TYPE_SPRITE_BIT },
	{ "flash", PLAYER_MEDIA_TYPE_FLASH_BIT },
};

static OXTExecSetTypeInfo _kOXTInterfaceMediaTypesTypeInfo =
{
	"Interface.MediaTypes",
	sizeof(_kOXTInterfaceMediaTypesElementInfo) / sizeof(OXTExecSetTypeElementInfo),
	_kOXTInterfaceMediaTypesElementInfo
};

//////////

static OXTExecEnumTypeElementInfo _kOXTInterfacePlayerStatusElementInfo[] =
{
    { "", kOXTInterfacePlayerStatusNone, true },
	{ "loading", kOXTInterfacePlayerStatusLoading, true },
	{ "playing", kOXTInterfacePlayerStatusPlaying, true },
	{ "paused", kOXTInterfacePlayerStatusPaused, true },
};

static OXTExecEnumTypeInfo _kOXTInterfacePlayerStatusTypeInfo =
{
	"Interface.PlayerStatus",
	sizeof(_kOXTInterfacePlayerStatusElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTInterfacePlayerStatusElementInfo
};

//////////

OXTExecEnumTypeInfo *kOXTInterfacePlayerStatusTypeInfo = &_kOXTInterfacePlayerStatusTypeInfo;
OXTExecSetTypeInfo *kOXTInterfaceMediaTypesTypeInfo = &_kOXTInterfaceMediaTypesTypeInfo;
OXTExecCustomTypeInfo *kOXTMultimediaTrackTypeInfo = &_kOXTMultimediaTrackTypeInfo;
OXTExecCustomTypeInfo *kOXTMultimediaQTVRConstraintsTypeInfo = &_kOXTMultimediaQTVRConstraintsTypeInfo;
OXTExecCustomTypeInfo *kOXTMultimediaQTVRNodeTypeInfo = &_kOXTMultimediaQTVRNodeTypeInfo;
OXTExecCustomTypeInfo *kOXTMultimediaQTVRHotSpotTypeInfo = &_kOXTMultimediaQTVRHotSpotTypeInfo;

////////////////////////////////////////////////////////////////////////////////

void OXTPlayer::Redraw(void)
{
	if (!opened || !(flags & F_VISIBLE))
		return;

	// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
	layer_redrawall();
}

////////////////////////////////////////////////////////////////////////////////

static bool OXTPathIsURL(OXTStringRef p_path)
{
    return OXTStringBeginsWithCString(p_path, (char_t*)"http://", kOXTStringOptionCompareCaseless) ||
            OXTStringBeginsWithCString(p_path, (char_t*)"https://", kOXTStringOptionCompareCaseless) ||
            OXTStringBeginsWithCString(p_path, (char_t*)"ftp://", kOXTStringOptionCompareCaseless)||
            // PM-2015-06-30: [[ Bug 14418 ]] Allow URLs of the form file://
            OXTStringBeginsWithCString(p_path, (char_t*)"file://", kOXTStringOptionCompareCaseless);
}

// PM-2014-12-19: [[ Bug 14245 ]] Make possible to set the filename using a relative path to the stack folder
// PM-2015-01-26: [[ Bug 14435 ]] Make possible to set the filename using a relative path to the default folder
bool OXTPlayer::resolveplayerfilename(OXTStringRef p_filename, OXTStringRef &r_filename)
{
    if (OXTPathIsAbsolute(p_filename) || OXTPathIsURL(p_filename))
    {
        r_filename = OXTValueRetain(p_filename);
        return true;
    }

	{
		OXTAutoStringRef t_filename;
		bool t_relative_to_stack = getstack()->resolve_relative_path(p_filename, &t_filename);
		if (t_relative_to_stack && OXTS_exists(*t_filename, True))
			return OXTStringCopy(*t_filename, r_filename);
	}

	{
		OXTAutoStringRef t_filename;
		bool t_relative_to_default_folder = getstack()->resolve_relative_path_to_default_folder(p_filename, &t_filename);
		if (t_relative_to_default_folder && OXTS_exists(*t_filename, True))
			return OXTStringCopy(*t_filename, r_filename);
	}

    return false;
}

void OXTPlayer::GetFileName(OXTExecContext& ctxt, OXTStringRef& r_name)
{
	if (filename == nil)
		return;
	
	r_name = OXTValueRetain(filename);
}

void OXTPlayer::SetFileName(OXTExecContext& ctxt, OXTStringRef p_name)
{
    // Edge case: Suppose filenameA is a valid relative path to defaultFolderA,
    //  but invalid relative path to defaultFolderB
    //    1. Set defaultFolder to defaultFolderB. Set the filename to filenameA.
    //       Video will become empty, since the relative path is invalid.
    //    2. Change the defaultFolder to defaultFolderA. Set the filename again
    //       to filenameA. Now the relative path is valid
    OXTAutoStringRef t_string;
    bool t_resolved_path;

    t_resolved_path = resolveplayerfilename(p_name, &t_string);

    // handle the edge case mentioned below: If t_resolved_path then the movie path has to be updated
    // PM-2015-04-14: [[ Bug 15196 ]] Allow setting the player filename to empty more than once
	if (filename == nil || OXTStringIsEmpty(p_name) ||
        !OXTStringIsEqualTo(p_name, filename, kOXTCompareExact) || t_resolved_path)
	{
		OXTValueRelease(filename);
		filename = NULL;
		playstop();
		starttime = MAXUINT4; //clears the selection
		endtime = MAXUINT4;

        // PM-2015-01-26: [[ Bug 14435 ]] Resolve the filename in OXTPlayer::prepare(),
        //  to avoid prepending the defaultFolder or the stack folder to the filename property
		if (p_name != nil)
            filename = OXTValueRetain(p_name);
		prepare(kOXTEmptyString);

#ifdef FEATURE_PLATFORM_PLAYER
		attachplayer();
#endif

		Redraw();
    }
#ifdef FEATURE_PLATFORM_PLAYER
    // PM-2014-12-22: [[ Bug 14232 ]] Update the result in case a an invalid/corrupted filename is set more than once in a row
    else if (OXTStringIsEqualTo(p_name, filename, kOXTStringOptionCompareCaseless) && (hasinvalidfilename() || !t_resolved_path))
        ctxt . SetTheResultToCString("could not create movie reference");
#endif

}

void OXTPlayer::GetDontRefresh(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_DONT_REFRESH);
}

void OXTPlayer::SetDontRefresh(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_DONT_REFRESH))
		Redraw();
}

void OXTPlayer::GetCurrentTime(OXTExecContext& ctxt, double& r_time)
{
	r_time = getmoviecurtime();
}

void OXTPlayer::SetCurrentTime(OXTExecContext& ctxt, double p_time)
{
	setcurtime(OXTRealToInteger<OXTPlayerDuration>(p_time), false);
	if (isbuffering())
		Redraw();
    // AL-2014-11-17: [[ Bug 13954 ]] Redraw the player controller when current time is set
#ifdef FEATURE_PLATFORM_PLAYER
    else
        redrawcontroller();
#endif
}

void OXTPlayer::GetDuration(OXTExecContext& ctxt, double& r_duration)
{
	r_duration = getduration();
}

// PM-2014-11-03: [[ Bug 13920 ]] Make sure we support loadedTime property
void OXTPlayer::GetLoadedTime(OXTExecContext& ctxt, double& r_loaded_time)
{
	r_loaded_time = getmovieloadedtime();
}

void OXTPlayer::GetLooping(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_LOOPING);
}

void OXTPlayer::SetLooping(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_LOOPING))
	{
		setlooping((flags & F_LOOPING) != 0); //set/unset movie looping
		Redraw();
	}
}

void OXTPlayer::GetPaused(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = ispaused() == True;
}

void OXTPlayer::SetPaused(OXTExecContext& ctxt, bool setting)
{
	playpause(setting); //pause or unpause the player
}

void OXTPlayer::GetAlwaysBuffer(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_ALWAYS_BUFFER);
}

void OXTPlayer::SetAlwaysBuffer(OXTExecContext& ctxt, bool setting)
{
	// The actual buffering state is determined upon redrawing - therefore
	// we trigger a redraw to ensure we don't unbuffer when it is 
	// needed.

	if (changeflag(setting, F_ALWAYS_BUFFER) || opened)
		Redraw();
}

void OXTPlayer::GetPlayRate(OXTExecContext& ctxt, double& r_rate)
{
	r_rate = rate;
}

void OXTPlayer::SetPlayRate(OXTExecContext& ctxt, double p_rate)
{
	rate = p_rate;
	setplayrate();
}

void OXTPlayer::GetStartTime(OXTExecContext& ctxt, double*& r_time)
{
	if (starttime == MAXUINT4)
		r_time = nil;
	else
		*r_time = starttime; //for QT, this is the selection start time
}

void OXTPlayer::SetStartTime(OXTExecContext& ctxt, double* p_time)
{
	//for QT, this is the selection start time
	if (p_time == nil)
		starttime = endtime = MAXUINT4;
	else
	{
		starttime = OXTRealToInteger<OXTPlayerDuration>(*p_time);
#ifndef _MOBILE
		if (endtime == MAXUINT4) //if endtime is not set, set it to the length of movie
			endtime = getduration();
		else
			if (starttime > endtime)
				endtime = starttime;
#endif
	}
	setselection(false);
}

void OXTPlayer::GetEndTime(OXTExecContext& ctxt, double*& r_time)
{
	if (endtime == MAXUINT4)
		r_time = nil;
	else
		*r_time = endtime; //for QT, this is the selection's end time
}

void OXTPlayer::SetEndTime(OXTExecContext& ctxt, double* p_time)
{
	//for QT, this is the selection end time
	if (p_time == nil)
		starttime = endtime = MAXUINT4;
    
	else
	{
        endtime = OXTRealToInteger<OXTPlayerDuration>(*p_time >= getduration() ? getduration() : *p_time);
#ifndef _MOBILE
		if (starttime == MAXUINT4)
			starttime = 0;
		else
			if (starttime > endtime)
				starttime = endtime;
#endif
	}
	setselection(false);
}

void OXTPlayer::GetShowBadge(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_SHOW_BADGE);
}

void OXTPlayer::SetShowBadge(OXTExecContext& ctxt, bool setting)
{
	//if in the buffering mode we do not want to show/hide the badge
	if (!(flags & F_ALWAYS_BUFFER))
	{ //if always buffer flag is not set
		if (changeflag(setting, F_SHOW_BADGE))
		{
			if (!isbuffering()) //we are not actually buffering, let's show/hide the badge
				showbadge((flags & F_SHOW_BADGE) != 0); //show/hide movie's badge
			Redraw();
		}
	}
}

void OXTPlayer::GetShowController(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_SHOW_CONTROLLER);
}

void OXTPlayer::SetShowController(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_SHOW_CONTROLLER))
		showcontroller((flags & F_VISIBLE) != 0 && (flags & F_SHOW_CONTROLLER) != 0);
}

void OXTPlayer::GetPlaySelection(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_PLAY_SELECTION);
}

void OXTPlayer::SetPlaySelection(OXTExecContext& ctxt, bool setting)
{
	//make QT movie plays only the selected part
	if (changeflag(setting, F_PLAY_SELECTION))
		playselection((flags & F_PLAY_SELECTION) != 0);
}

void OXTPlayer::GetShowSelection(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_SHOW_SELECTION);
}

void OXTPlayer::SetShowSelection(OXTExecContext& ctxt, bool setting)
{
	//means make QT movie editable
	if (changeflag(setting, F_SHOW_SELECTION))
		editmovie((flags & F_SHOW_SELECTION) != 0);
}

void OXTPlayer::GetCallbacks(OXTExecContext& ctxt, OXTStringRef& r_callbacks)
{
	r_callbacks = OXTValueRetain(userCallbackStr);
}

void OXTPlayer::SetCallbacks(OXTExecContext& ctxt, OXTStringRef p_callbacks)
{
    // SN-2014-07-03: [[ PlatformPlayer ]]
    // P_CALLBACKS property refactored in the OXTPlayer implementations
    setcallbacks(p_callbacks);
}

void OXTPlayer::GetTimeScale(OXTExecContext& ctxt, double& r_scale)
{
	r_scale = gettimescale();
}

void OXTPlayer::GetFormattedHeight(OXTExecContext& ctxt, integer_t& r_height)
{
	r_height = getpreferredrect() . height;
}

void OXTPlayer::GetFormattedWidth(OXTExecContext& ctxt, integer_t& r_width)
{
	r_width = getpreferredrect() . width;
}

void OXTPlayer::GetMovieControllerId(OXTExecContext& ctxt, integer_t& r_id)
{
    // SN-2014-07-03: [[ PlatformPlayer ]]
    // P_MOVIE_CONTROLLER_ID property refactor in the OXTPlayer implementations
    r_id = getmoviecontrollerid();
}

void OXTPlayer::SetMovieControllerId(OXTExecContext& ctxt, integer_t p_id)
{
	setmoviecontrollerid(p_id);
}

void OXTPlayer::GetPlayLoudness(OXTExecContext& ctxt, uinteger_t& r_loudness)
{
	r_loudness = getloudness();
}

void OXTPlayer::SetPlayLoudness(OXTExecContext& ctxt, uinteger_t p_loudness)
{
	loudness = OXTU_min(p_loudness, (uint4)100);
	setloudness();
}

void OXTPlayer::GetLeftBalance(OXTExecContext &ctxt, double &r_left_balance)
{
	r_left_balance = getleftbalance();
}

void OXTPlayer::SetLeftBalance(OXTExecContext &ctxt, double p_left_balance)
{
	setleftbalance(OXTMin(p_left_balance, 100.0));
}

void OXTPlayer::GetRightBalance(OXTExecContext &ctxt, double &r_right_balance)
{
	r_right_balance = getrightbalance();
}

void OXTPlayer::SetRightBalance(OXTExecContext &ctxt, double p_right_balance)
{
	setrightbalance(OXTMin(p_right_balance, 100.0));
}

void OXTPlayer::GetAudioPan(OXTExecContext &ctxt, double &r_pan)
{
	r_pan = getaudiopan();
}

void OXTPlayer::SetAudioPan(OXTExecContext &ctxt, double p_pan)
{
	setaudiopan(OXTClamp(p_pan, -100.0, 100.0));
}

void OXTPlayer::GetTrackCount(OXTExecContext& ctxt, uinteger_t& r_count)
{
	r_count = gettrackcount();
}

void OXTPlayer::GetMediaTypes(OXTExecContext& ctxt, intset_t& r_types)
{
	OXTPlayerMediaTypeSet types;
	types = getmediatypes();
	r_types = (intenum_t)types;
}

void OXTPlayer::GetCurrentNode(OXTExecContext& ctxt, uinteger_t& r_node)
{
	r_node = getcurrentnode();
}

void OXTPlayer::SetCurrentNode(OXTExecContext& ctxt, uinteger_t p_node)
{
	if (changecurrentnode(p_node))
		Redraw();
}

void OXTPlayer::GetPan(OXTExecContext& ctxt, double& r_pan)
{
	r_pan = getpan();
}

void OXTPlayer::SetPan(OXTExecContext& ctxt, double p_pan)
{
	if (changepan(p_pan))
		Redraw();
}

void OXTPlayer::GetTilt(OXTExecContext& ctxt, double& r_tilt)
{
	r_tilt = gettilt();
}

void OXTPlayer::SetTilt(OXTExecContext& ctxt, double p_tilt)
{
	if (changetilt(p_tilt))
		Redraw();
}

void OXTPlayer::GetZoom(OXTExecContext& ctxt, double& r_zoom)
{
	r_zoom = getzoom();
}

void OXTPlayer::SetZoom(OXTExecContext& ctxt, double p_zoom)
{
	if (changezoom(p_zoom))
		Redraw();
}

void OXTPlayer::GetTracks(OXTExecContext& ctxt, OXTStringRef& r_tracks)
{
    // SN-2014-07-03: [[ PlatformPlayer ]]
    // P_TRACKS getter refactored to the OXTPlayer implementation
    gettracks(r_tracks);
}

void OXTPlayer::GetConstraints(OXTExecContext& ctxt, OXTMultimediaQTVRConstraints& r_constraints)
{
    // SN-2014-07-03: [[ PlatformPlayer ]]
    // P_CONSTRAITNS getter refactored to the OXTPlayer implementations
    getconstraints(r_constraints);
}

void OXTPlayer::GetNodes(OXTExecContext& ctxt, OXTStringRef& r_nodes)
{
    // SN-2014-07-03: [[ PlatformPlayer ]]
    // P_NODES getter refactored to the OXTPlayer implementations
    getnodes(r_nodes);
}
	
void OXTPlayer::GetHotSpots(OXTExecContext& ctxt, OXTStringRef& r_spots)
{
    // SN-2014-07-03: [[ PlatformPlayer ]]
    // P_HOTSPOTS getter refactored to the OXTPlayer implementations
    gethotspots(r_spots);
}

void OXTPlayer::SetShowBorder(OXTExecContext& ctxt, bool setting)
{
    OXTControl::SetShowBorder(ctxt, setting);
    setrect(rect);
    Redraw();
}

void OXTPlayer::SetBorderWidth(OXTExecContext& ctxt, uinteger_t width)
{
    OXTObject::SetBorderWidth(ctxt, width);
    setrect(rect);
    Redraw();
}

void OXTPlayer::SetVisible(OXTExecContext& ctxt, uinteger_t part, bool setting)
{
    uint4 oldflags = flags;
	OXTControl::SetVisible(ctxt, part, setting);
    
    if (flags != oldflags && !(flags & F_VISIBLE))
        washidden();
    
    // SN-2014-07-03: [[ PlatformPlayer ]]
    // P_VISIBLE getter refactored to the OXTPlayer implementations
    updatevisibility();
}

void OXTPlayer::SetTraversalOn(OXTExecContext& ctxt, bool setting)
{
    OXTObject::SetTraversalOn(ctxt, setting);
    
    if (!ctxt . HasError())
    {
        // SN-2014-07-03: [[ PlatformPlayer ]]
        // P_TRAVERSAL_ON needs an update on a QuickTime player 
        updatetraversal();
    }
}

void OXTPlayer::GetEnabledTracks(OXTExecContext& ctxt, uindex_t& r_count, uinteger_t*& r_tracks)
{
    // SN-2014-07-03: [[ PlatformPlayer ]]
    // P_ENABLED_TRACKS getter refactored to the OXTPlayer implementations
    getenabledtracks(r_count, r_tracks);
}

void OXTPlayer::SetEnabledTracks(OXTExecContext& ctxt, uindex_t p_count, uinteger_t* p_tracks)
{
    // PM-2015-06-01: [[ PlatformPlayer ]]
    // P_ENABLED_TRACKS setter refactored to the OXTPlayer implementations
    setenabledtracks(p_count, p_tracks);
}

#ifdef FEATURE_PLATFORM_PLAYER
void OXTPlayer::GetStatus(OXTExecContext& ctxt, intenum_t& r_status)
{
    if(getmovieloadedtime() != 0 && getmovieloadedtime() < getduration())
        r_status = kOXTInterfacePlayerStatusLoading;
    else if (!ispaused())
        r_status = kOXTInterfacePlayerStatusPlaying;
    else if (ispaused())
        r_status = kOXTInterfacePlayerStatusPaused;
    else
        r_status = kOXTInterfacePlayerStatusNone;
    
}

void OXTPlayer::GetMirrored(OXTExecContext &ctxt, bool &r_mirrored)
{
    r_mirrored = getflag(F_MIRRORED);
}

void OXTPlayer::SetMirrored(OXTExecContext &ctxt, bool p_mirrored)
{
    bool t_dirty;
    t_dirty = changeflag(p_mirrored, F_MIRRORED);
    
    if (t_dirty)
        setmirrored((flags & F_MIRRORED) != 0); //set/unset mirrored player
}

#endif

void OXTPlayer::SetDontUseQT(OXTExecContext &ctxt, bool p_dont_use_qt)
{
    setdontuseqt(p_dont_use_qt);
}

void OXTPlayer::GetDontUseQT(OXTExecContext &ctxt, bool &r_dont_use_qt)
{
    getdontuseqt(r_dont_use_qt);
}
