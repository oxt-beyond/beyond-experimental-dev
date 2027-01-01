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

#ifndef PLAYER_INTERFACE_H
#define PLAYER_INTERFACE_H

typedef uint4 OXTPlayerMediaTypeSet;
typedef uint64_t OXTPlayerDuration;

enum
{
	PLAYER_MEDIA_TYPE_VIDEO_BIT = 0,
	PLAYER_MEDIA_TYPE_VIDEO = 1 << PLAYER_MEDIA_TYPE_VIDEO_BIT,
	PLAYER_MEDIA_TYPE_AUDIO_BIT = 1,
	PLAYER_MEDIA_TYPE_AUDIO = 1 << PLAYER_MEDIA_TYPE_AUDIO_BIT,
	PLAYER_MEDIA_TYPE_TEXT_BIT = 2,
	PLAYER_MEDIA_TYPE_TEXT = 1 << PLAYER_MEDIA_TYPE_TEXT_BIT,
	PLAYER_MEDIA_TYPE_QTVR_BIT = 3,
	PLAYER_MEDIA_TYPE_QTVR = 1 << PLAYER_MEDIA_TYPE_QTVR_BIT,
	PLAYER_MEDIA_TYPE_SPRITE_BIT = 4,
	PLAYER_MEDIA_TYPE_SPRITE = 1 << PLAYER_MEDIA_TYPE_SPRITE_BIT,
	PLAYER_MEDIA_TYPE_FLASH_BIT = 4,
	PLAYER_MEDIA_TYPE_FLASH = 1 << PLAYER_MEDIA_TYPE_FLASH_BIT,
};

enum OXTInterfacePlayerStatus
{
    kOXTInterfacePlayerStatusNone,
    kOXTInterfacePlayerStatusLoading,
    kOXTInterfacePlayerStatusPlaying,
    kOXTInterfacePlayerStatusPaused,
};

// SN-2014-07-03: [[ PlatformPlayer ]] Player constraints must be the same for
// new platform or old player
struct OXTMultimediaQTVRConstraints;

// SN-2014-07-02: [[ PlatformPlayer ]]
// Needed to refactor the new players, since we need to have the property table
// OXTPlayerInterface comprises all the former OXTPlayer functions appearing as well
// in the new PlatformPlayer.
class OXTPlayerInterface
{
protected:
	OXTAutoStringRef filename;
    OXTAutoStringRef resolved_filename;
	uint2 framerate;
	Boolean disposable;
	Boolean istmpfile;
	real8 scale;
	real8 rate;
	OXTPlayerDuration starttime;
	OXTPlayerDuration endtime;
	OXTAutoStringRef userCallbackStr;  //string contains user movie callbacks
	uint2 formattedwidth;
	uint2 formattedheight;
	uint2 loudness;
    OXTPlayerDuration lasttime;
    Boolean dontuseqt;
    Boolean usingqt;
	
    double m_left_balance;
    double m_right_balance;
    double m_audio_pan;
    
public:
    OXTPlayerInterface(){};
    ~OXTPlayerInterface(){};
    
	virtual bool getversion(OXTStringRef& r_string) = 0;
	virtual void freetmp() = 0;
	virtual OXTPlayerDuration getduration() = 0;    //get movie duration/length
	virtual OXTPlayerDuration gettimescale() = 0;  //get movie time scale
	virtual OXTPlayerDuration getmoviecurtime() = 0;//get movie current time
	virtual void setcurtime(OXTPlayerDuration curtime, bool notify) = 0;
	virtual void setselection(bool notify) = 0;                  //set movie selection
	virtual void setlooping(Boolean loop) = 0;        //to loop or not to loop a movie
	virtual void setplayrate() = 0;                   //set the movie playing rate
	virtual void showbadge(Boolean show) = 0;         //show & hide the movie's badge
	virtual void showcontroller(Boolean show) = 0;
	virtual void editmovie(Boolean edit) = 0;
	virtual void playselection(Boolean play) = 0;     //play the selected part of QT moive only
	virtual Boolean ispaused() = 0;

    virtual void gettracks(OXTStringRef& r_tracks) = 0;
    
	virtual OXTRectangle getpreferredrect() = 0;
	virtual uint2 getloudness() = 0;
	virtual void setloudness() = 0;
	virtual double getleftbalance() = 0;
	virtual void setleftbalance(double p_left_balance) = 0;
	virtual double getrightbalance() = 0;
	virtual void setrightbalance(double p_right_balance) = 0;
	virtual double getaudiopan() = 0;
	virtual void setaudiopan(double p_pan) = 0;

    Boolean isdisposable()
    {
        return disposable;
    }
	
	void setscale(real8 &s)
	{
		scale = s;
	}
    
    virtual void setdontuseqt(bool p_dont_use_qt) { dontuseqt = p_dont_use_qt; }
    virtual void getdontuseqt(bool &r_dont_use_qt) { r_dont_use_qt = dontuseqt; }
    
	virtual Boolean prepare(OXTStringRef options) = 0;
	virtual Boolean playstart(OXTStringRef options) = 0;
	virtual Boolean playpause(Boolean on) = 0;
    virtual void playstepforward() = 0;
    virtual void playstepback() = 0;
	virtual Boolean playstop() = 0;
	virtual void setvolume(uint2 tloudness) = 0;
	virtual void setfilename(OXTStringRef vcname, OXTStringRef fname, Boolean istmp) = 0;
    
	OXTPlayerDuration getstarttime()
	{
		return starttime;
	}
	OXTPlayerDuration getendtime()
	{
		return endtime;
	}
	OXTPlayerDuration getlasttime()
	{
		return lasttime;
	}
    
	virtual void setstarttime(OXTPlayerDuration stime) = 0;
	virtual void setendtime(OXTPlayerDuration etime) = 0;
	virtual void setlasttime(OXTPlayerDuration ltime) = 0;
    
    
	virtual void syncbuffering(OXTContext *dc) = 0;
    
    virtual Boolean isbuffering() = 0;
    
    // SN-2014-07-03: [[ PlatformPlayer ]]
    // The functions from exec-interface-player.cpp should
    // not bother anymore with the kind of player in use.
    // Missing functions added here.
    virtual void setcallbacks(OXTStringRef p_callbacks) = 0;
    
    virtual void setmoviecontrollerid(integer_t p_id) = 0;
    virtual integer_t getmoviecontrollerid() = 0;
    virtual integer_t getmediatypes() = 0;
    virtual uinteger_t getcurrentnode() = 0;
    virtual bool changecurrentnode(uinteger_t p_node_id) = 0;
	virtual real8 getpan() = 0;
	virtual bool changepan(real8 pan) = 0;
	virtual real8 gettilt() = 0;
	virtual bool changetilt(real8 tilt) = 0;
	virtual real8 getzoom() = 0;
	virtual bool changezoom(real8 zoom) = 0;

    virtual uinteger_t gettrackcount() = 0;
    virtual void getnodes(OXTStringRef &r_nodes) = 0;
    virtual void gethotspots(OXTStringRef &r_nodes) = 0;
    virtual void getconstraints(OXTMultimediaQTVRConstraints &r_constraints) = 0;
    virtual void getenabledtracks(uindex_t &r_count, uint32_t *&r_tracks_id) = 0;
    virtual void setenabledtracks(uindex_t p_count, uint32_t *p_tracks_id) = 0;
    
    // The player was seen, and its visible has been set to false. (One that is
    // not the system's stops then, except on the web.)
    virtual void washidden() {}
    virtual void updatevisibility() = 0;
    virtual void updatetraversal() = 0;

    // SN-2015-01-06: [[ Merge-6.7.2-rc-1 ]] Update to OXTStringRef
    virtual bool resolveplayerfilename(OXTStringRef p_filename, OXTStringRef &r_filename) = 0;
    
	////////// PROPERTY SUPPORT METHODS
    
	virtual void Redraw(void) = 0;
    
	////////// PROPERTY ACCESSORS
    
	virtual void GetFileName(OXTExecContext& ctxt, OXTStringRef& r_name) = 0;
	virtual void SetFileName(OXTExecContext& ctxt, OXTStringRef p_name) = 0;
	virtual void GetDontRefresh(OXTExecContext& ctxt, bool& r_setting) = 0;
	virtual void SetDontRefresh(OXTExecContext& ctxt, bool setting) = 0;
	virtual void GetCurrentTime(OXTExecContext& ctxt, double& r_time) = 0;
	virtual void SetCurrentTime(OXTExecContext& ctxt, double p_time) = 0;
	virtual void GetDuration(OXTExecContext& ctxt, double& r_duration) = 0;
    // PM-2014-11-03: [[ Bug 13920 ]] Make sure we support loadedTime property
    virtual void GetLoadedTime(OXTExecContext& ctxt, double& r_loaded_time) = 0;
	virtual void GetLooping(OXTExecContext& ctxt, bool& r_setting) = 0;
	virtual void SetLooping(OXTExecContext& ctxt, bool setting) = 0;
	virtual void GetPaused(OXTExecContext& ctxt, bool& r_setting) = 0;
	virtual void SetPaused(OXTExecContext& ctxt, bool setting) = 0;
	virtual void GetAlwaysBuffer(OXTExecContext& ctxt, bool& r_setting) = 0;
	virtual void SetAlwaysBuffer(OXTExecContext& ctxt, bool setting) = 0;
	virtual void GetPlayRate(OXTExecContext& ctxt, double& r_rate) = 0;
	virtual void SetPlayRate(OXTExecContext& ctxt, double p_rate) = 0;
	virtual void GetStartTime(OXTExecContext& ctxt, double*& r_time) = 0;
	virtual void SetStartTime(OXTExecContext& ctxt, double* p_time) = 0;
	virtual void GetEndTime(OXTExecContext& ctxt, double*& r_time) = 0;
	virtual void SetEndTime(OXTExecContext& ctxt, double* p_time) = 0;
	virtual void GetShowBadge(OXTExecContext& ctxt, bool& r_setting) = 0;
	virtual void SetShowBadge(OXTExecContext& ctxt, bool setting) = 0;
	virtual void GetShowController(OXTExecContext& ctxt, bool& r_setting) = 0;
	virtual void SetShowController(OXTExecContext& ctxt, bool setting) = 0;
	virtual void GetPlaySelection(OXTExecContext& ctxt, bool& r_setting) = 0;
	virtual void SetPlaySelection(OXTExecContext& ctxt, bool setting) = 0;
	virtual void GetShowSelection(OXTExecContext& ctxt, bool& r_setting) = 0;
	virtual void SetShowSelection(OXTExecContext& ctxt, bool setting) = 0;
	virtual void GetCallbacks(OXTExecContext& ctxt, OXTStringRef& r_callbacks) = 0;
	virtual void SetCallbacks(OXTExecContext& ctxt, OXTStringRef p_callbacks) = 0;
	virtual void GetTimeScale(OXTExecContext& ctxt, double& r_scale) = 0;
	virtual void GetFormattedHeight(OXTExecContext& ctxt, integer_t& r_height) = 0;
	virtual void GetFormattedWidth(OXTExecContext& ctxt, integer_t& r_width) = 0;
	virtual void GetMovieControllerId(OXTExecContext& ctxt, integer_t& r_id) = 0;
	virtual void SetMovieControllerId(OXTExecContext& ctxt, integer_t p_id) = 0;
	virtual void GetPlayLoudness(OXTExecContext& ctxt, uinteger_t& r_loudness) = 0;
	virtual void SetPlayLoudness(OXTExecContext& ctxt, uinteger_t p_loudness) = 0;
	virtual void GetTrackCount(OXTExecContext& ctxt, uinteger_t& r_count) = 0;
	virtual void GetMediaTypes(OXTExecContext& ctxt, intset_t& r_types) = 0;
	virtual void GetCurrentNode(OXTExecContext& ctxt, uinteger_t& r_node) = 0;
	virtual void SetCurrentNode(OXTExecContext& ctxt, uinteger_t p_node) = 0;
	virtual void GetPan(OXTExecContext& ctxt, double& r_pan) = 0;
	virtual void SetPan(OXTExecContext& ctxt, double p_pan) = 0;
	virtual void GetTilt(OXTExecContext& ctxt, double& r_tilt) = 0;
	virtual void SetTilt(OXTExecContext& ctxt, double p_tilt) = 0;
	virtual void GetZoom(OXTExecContext& ctxt, double& r_zoom) = 0;
	virtual void SetZoom(OXTExecContext& ctxt, double p_zoom) = 0;
	virtual void GetLeftBalance(OXTExecContext& ctxt, double &r_left_balance) = 0;
	virtual void SetLeftBalance(OXTExecContext& ctxt, double p_left_balance) = 0;
	virtual void GetRightBalance(OXTExecContext& ctxt, double &r_right_balance) = 0;
	virtual void SetRightBalance(OXTExecContext& ctxt, double p_right_balance) = 0;
	virtual void GetAudioPan(OXTExecContext& ctxt, double &r_pan) = 0;
	virtual void SetAudioPan(OXTExecContext& ctxt, double p_pan) = 0;

	virtual void GetTracks(OXTExecContext& ctxt, OXTStringRef& r_tracks) = 0;
    
	virtual void GetConstraints(OXTExecContext& ctxt, OXTMultimediaQTVRConstraints& r_constraints) = 0;
	virtual void GetNodes(OXTExecContext& ctxt, OXTStringRef& r_nodes) = 0;
	virtual void GetHotSpots(OXTExecContext& ctxt, OXTStringRef& r_spots) = 0;
    
    virtual void SetShowBorder(OXTExecContext& ctxt, bool setting) = 0;
    virtual void SetBorderWidth(OXTExecContext& ctxt, uinteger_t width) = 0;
    virtual void SetVisible(OXTExecContext& ctxt, uinteger_t part, bool setting) = 0;
    virtual void SetTraversalOn(OXTExecContext& ctxt, bool setting) = 0;
    
    virtual void GetEnabledTracks(OXTExecContext& ctxt, uindex_t& r_count, uinteger_t*& r_tracks) = 0;
    virtual void SetEnabledTracks(OXTExecContext& ctxt, uindex_t p_count, uinteger_t* p_tracks) = 0;
    
    virtual void GetDontUseQT(OXTExecContext& ctxt, bool &p_dont_use_qt) = 0;
    virtual void SetDontUseQT(OXTExecContext& ctxt, bool r_dont_use_qt) = 0;
};


#endif
