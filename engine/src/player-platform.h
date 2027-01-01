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

//
// OXTPlayer class declarations
// This implementation is only made if FEATURE_PLATFORM_PLAYER is set
//
#ifndef	PLAYER_PLATFORM_H
#define	PLAYER_PLATFORM_H

#ifdef FEATURE_PLATFORM_PLAYER

#include "oxtcontrol.h"
#include "platform.h"
#include "player-interface.h"

enum
{
    kOXTPlayerControllerPartUnknown,
    
    kOXTPlayerControllerPartVolume,
    kOXTPlayerControllerPartVolumeBar,
    kOXTPlayerControllerPartVolumeWell,
    kOXTPlayerControllerPartVolumeSelector,
    kOXTPlayerControllerPartRateWell,
    kOXTPlayerControllerPartRateBar,
    kOXTPlayerControllerPartRateSelector,
    kOXTPlayerControllerPartPlay,
    kOXTPlayerControllerPartScrubBack,
    kOXTPlayerControllerPartScrubForward,
    kOXTPlayerControllerPartThumb,
    kOXTPlayerControllerPartWell,
    kOXTPlayerControllerPartSelectionStart,
    kOXTPlayerControllerPartSelectionFinish,
    kOXTPlayerControllerPartSelectedArea,
    kOXTPlayerControllerPartVolumeArea,
    kOXTPlayerControllerPartPlayedArea,
    kOXTPlayerControllerPartBuffer,
    
};

struct OXTPlayerCallback
{
    OXTNewAutoNameRef message;
    OXTNewAutoNameRef parameter;
    OXTPlayerDuration time;
};

typedef OXTObjectProxy<OXTPlayer>::Handle OXTPlayerHandle;

// SN-2014-07-23: [[ Bug 12893 ]] OXTControl must be the first class inherited
//  since we use &OXTControl::kPropertyTable
class OXTPlayer : public OXTControl, public OXTMixinObjectHandle<OXTPlayer>, public OXTPlayerInterface
{
public:
    
    enum { kObjectType = CT_PLAYER };
    using OXTMixinObjectHandle<OXTPlayer>::GetHandle;

private:
    
    // The player that getplayers() gives, and the one after this one
    static OXTPlayerHandle players;
    OXTPlayerHandle nextplayer;
    
	OXTPlatformPlayerRef m_platform_player;
    OXTAutoArrayZeroedNonPod<OXTPlayerCallback> m_callbacks;
    
    int m_grabbed_part;
    bool m_was_paused : 1;
    bool m_inside : 1;
    bool m_show_volume : 1;
    bool m_scrub_back_is_pressed : 1;
    bool m_scrub_forward_is_pressed : 1;
    bool m_modify_selection_while_playing : 1;
    double m_rate_before_scrub_buttons_pressed;

	static OXTPropertyInfo kProperties[];
    static OXTObjectPropertyTable kPropertyTable;

public:
	OXTPlayer();
	OXTPlayer(const OXTPlayer &sref);
	virtual ~OXTPlayer();
    
    // The players that are ready to play, on macOS and Windows all there are. The one that
    // was added last comes first (nil if there is none), and each has the next.
    static OXTPlayer *getplayers(void);
    OXTPlayerHandle getnextplayer()
    {
        return nextplayer;
    }
    
	// virtual functions from OXTObject    
	virtual const OXTObjectPropertyTable *getpropertytable(void) const { return &kPropertyTable; }
    
    virtual bool visit_self(OXTObjectVisitor *p_visitor);
    
	virtual Chunk_term gettype() const;
	virtual const char *gettypestring();
    
	virtual void open();
	virtual void close();
	virtual Boolean kdown(OXTStringRef p_string, KeySym key);
	virtual Boolean kup(OXTStringRef p_string, KeySym key);
	virtual Boolean mfocus(int2 x, int2 y);
	virtual void munfocus();
	virtual Boolean mdown(uint2 which);
	virtual Boolean mup(uint2 which, bool p_release);
	virtual Boolean doubledown(uint2 which);
	virtual Boolean doubleup(uint2 which);
	virtual void timer(OXTNameRef mptr, OXTParameter *params);

	// IM-2016-06-01: [[ Bug 17700 ]] Override toolchanged to pause player when editing
    virtual void toolchanged(Tool p_new_tool);

	virtual OXTRectangle GetNativeViewRect(const OXTRectangle &p_object_rect);
	
    
	// MW-2011-09-23: [[ Bug ]] Implement buffer / unbuffer at the point of
	//   selection to stop redraw issues.
	virtual void select(void);
	virtual void deselect(void);
    
	// MW-2011-09-06: [[ Redraw ]] Added 'sprite' option - if true, ink and opacity are not set.
	virtual void draw(OXTDC *dc, const OXTRectangle &dirty, bool p_isolated, bool p_sprite);
    
    virtual void removereferences(void);
    void addtoplayers(void);
    void removefromplayers(void);

    // At the start there is none
    static void initializeplayers(void);
    
	// virtual functions from OXTControl
	IO_stat load(IO_handle stream, uint32_t version);
	IO_stat extendedload(OXTObjectInputStream& p_stream, uint32_t version, uint4 p_length);
	IO_stat save(IO_handle stream, uint4 p_part, bool p_force_ext, uint32_t p_version);
	IO_stat extendedsave(OXTObjectOutputStream& p_stream, uint4 p_part, uint32_t p_version);
    
	virtual OXTControl *clone(Boolean attach, Object_pos p, bool invisible);
    
	// MW-2005-08-02: Return the rectangle of the player that bounds the active area
	OXTRectangle getactiverect(void);
    // End OXTObjet functions
    

    ////////////////////////////////////////////////////////////////////////////////
    // virtual OXTPlayerInterface functions
    //
	virtual bool getversion(OXTStringRef& r_string);
	virtual void freetmp();
	virtual OXTPlayerDuration getduration();    //get movie duration/length
	virtual OXTPlayerDuration gettimescale();  //get movie time scale
	virtual OXTPlayerDuration getmoviecurtime();//get movie current time
	virtual void setcurtime(OXTPlayerDuration curtime, bool notify);
	virtual void setselection(bool notify);                  //set movie selection
	virtual void setlooping(Boolean loop);        //to loop or not to loop a movie
	virtual void setplayrate();                   //set the movie playing rate
	virtual void showbadge(Boolean show);         //show & hide the movie's badge
	virtual void showcontroller(Boolean show);
	virtual void editmovie(Boolean edit);
	virtual void playselection(Boolean play);     //play the selected part of QT moive only
    virtual Boolean ispaused();
    virtual void setdontuseqt(bool noqt); // platform player-specific
    
    virtual void gettracks(OXTStringRef& r_tracks);
	
    virtual OXTRectangle getpreferredrect();
	virtual uint2 getloudness();
    virtual void updateloudness(int2 newloudness);
	virtual void setloudness();
	virtual double getleftbalance();
	virtual void setleftbalance(double p_left_balance);
	virtual double getrightbalance();
	virtual void setrightbalance(double p_right_balance);
	virtual double getaudiopan();
	virtual void setaudiopan(double p_pan);

    virtual Boolean prepare(OXTStringRef options);
    virtual Boolean playstart(OXTStringRef options);
    virtual Boolean playpause(Boolean on);
    virtual void playstepforward();
    virtual void playstepback();
	virtual Boolean playstop();
    virtual void setvolume(uint2 tloudness);
    virtual void setfilename(OXTStringRef vcname, OXTStringRef fname, Boolean istmp);
    
	virtual void setstarttime(OXTPlayerDuration stime)
	{
        if (stime <= 0)
            starttime = 0;
        else if (stime > getduration())
            starttime = getduration();
        else
            starttime = stime;
        
        if (hasfilename())
			OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyStartTime, kOXTPlatformPropertyTypePlayerDuration, &starttime);
        layer_redrawrect(getcontrollerrect());
	}
    
	virtual void setendtime(OXTPlayerDuration etime)
    {
        if (hasfilename())
            OXTPlatformSetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyFinishTime, kOXTPlatformPropertyTypePlayerDuration, &endtime);
        layer_redrawrect(getcontrollerrect());
	}
	
    real8 getplayrate();
    void updateplayrate(real8 p_rate);
    OXTPlayerDuration getmovieloadedtime();
	
    Boolean isdisposable()
	{
		return disposable;
	}

    //void playfast(Boolean forward);
    //void playfastforward();
    //void playfastback();
	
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

	virtual void setlasttime(OXTPlayerDuration ltime)
	{
		lasttime = ltime;
	}
    
	// MW-2011-09-23: Ensures the buffering state is consistent with current flags
	//   and such.
	virtual void syncbuffering(OXTContext *dc);
    virtual Boolean isbuffering();
    
    virtual void setcallbacks(OXTStringRef p_callbacks);
    
    virtual void setmoviecontrollerid(integer_t p_id);
    virtual integer_t getmoviecontrollerid();
    virtual integer_t getmediatypes();
    virtual uinteger_t getcurrentnode();
    virtual bool changecurrentnode(uinteger_t p_node_id);
	virtual real8 getpan();
	virtual bool changepan(real8 pan);
	virtual real8 gettilt();
	virtual bool changetilt(real8 tilt);
	virtual real8 getzoom();
	virtual bool changezoom(real8 zoom);
    
    virtual uinteger_t gettrackcount();
    virtual void getnodes(OXTStringRef &r_nodes);
    virtual void gethotspots(OXTStringRef &r_nodes);
    virtual void getconstraints(OXTMultimediaQTVRConstraints &r_constraints);
    virtual void getenabledtracks(uindex_t &r_count, uint32_t *&r_tracks_id);
    virtual void setenabledtracks(uindex_t p_count, uint32_t *p_tracks_id);
    
    virtual void updatevisibility();
    virtual void updatetraversal();

    // SN-2015-01-06: [[ Merge-6.7.2-rc-1 ]]
    virtual bool resolveplayerfilename(OXTStringRef p_filename, OXTStringRef &r_filename);
    
    //
    // End of OXTPlayerInterface's virtual functions
    ////////////////////////////////////////////////////////////////////////////////
    
    
	////////// PROPERTY SUPPORT METHODS
    
	virtual void Redraw(void);
    
	////////// PROPERTY ACCESSORS
    
	virtual void GetFileName(OXTExecContext& ctxt, OXTStringRef& r_name);
	virtual void SetFileName(OXTExecContext& ctxt, OXTStringRef p_name);
	virtual void GetDontRefresh(OXTExecContext& ctxt, bool& r_setting);
	virtual void SetDontRefresh(OXTExecContext& ctxt, bool setting);
	virtual void GetCurrentTime(OXTExecContext& ctxt, double& r_time);
	virtual void SetCurrentTime(OXTExecContext& ctxt, double p_time);
	virtual void GetDuration(OXTExecContext& ctxt, double& r_duration);
    // PM-2014-11-03: [[ Bug 13920 ]] Make sure we support loadedTime property
    virtual void GetLoadedTime(OXTExecContext& ctxt, double& r_loaded_time);
	virtual void GetLooping(OXTExecContext& ctxt, bool& r_setting);
	virtual void SetLooping(OXTExecContext& ctxt, bool setting);
	virtual void GetPaused(OXTExecContext& ctxt, bool& r_setting);
	virtual void SetPaused(OXTExecContext& ctxt, bool setting);
	virtual void GetAlwaysBuffer(OXTExecContext& ctxt, bool& r_setting);
	virtual void SetAlwaysBuffer(OXTExecContext& ctxt, bool setting);
	virtual void GetPlayRate(OXTExecContext& ctxt, double& r_rate);
	virtual void SetPlayRate(OXTExecContext& ctxt, double p_rate);
	virtual void GetStartTime(OXTExecContext& ctxt, double*& r_time);
	virtual void SetStartTime(OXTExecContext& ctxt, double* p_time);
	virtual void GetEndTime(OXTExecContext& ctxt, double*& r_time);
	virtual void SetEndTime(OXTExecContext& ctxt, double* p_time);
	virtual void GetShowBadge(OXTExecContext& ctxt, bool& r_setting);
	virtual void SetShowBadge(OXTExecContext& ctxt, bool setting);
	virtual void GetShowController(OXTExecContext& ctxt, bool& r_setting);
	virtual void SetShowController(OXTExecContext& ctxt, bool setting);
	virtual void GetPlaySelection(OXTExecContext& ctxt, bool& r_setting);
	virtual void SetPlaySelection(OXTExecContext& ctxt, bool setting);
	virtual void GetShowSelection(OXTExecContext& ctxt, bool& r_setting);
	virtual void SetShowSelection(OXTExecContext& ctxt, bool setting);
	virtual void GetCallbacks(OXTExecContext& ctxt, OXTStringRef& r_callbacks);
	virtual void SetCallbacks(OXTExecContext& ctxt, OXTStringRef p_callbacks);
	virtual void GetTimeScale(OXTExecContext& ctxt, double& r_scale);
	virtual void GetFormattedHeight(OXTExecContext& ctxt, integer_t& r_height);
	virtual void GetFormattedWidth(OXTExecContext& ctxt, integer_t& r_width);
	virtual void GetMovieControllerId(OXTExecContext& ctxt, integer_t& r_id);
	virtual void SetMovieControllerId(OXTExecContext& ctxt, integer_t p_id);
	virtual void GetPlayLoudness(OXTExecContext& ctxt, uinteger_t& r_loudness);
	virtual void SetPlayLoudness(OXTExecContext& ctxt, uinteger_t p_loudness);
	virtual void GetTrackCount(OXTExecContext& ctxt, uinteger_t& r_count);
	virtual void GetMediaTypes(OXTExecContext& ctxt, intset_t& r_types);
	virtual void GetCurrentNode(OXTExecContext& ctxt, uinteger_t& r_node);
	virtual void SetCurrentNode(OXTExecContext& ctxt, uinteger_t p_node);
	virtual void GetPan(OXTExecContext& ctxt, double& r_pan);
	virtual void SetPan(OXTExecContext& ctxt, double p_pan);
	virtual void GetTilt(OXTExecContext& ctxt, double& r_tilt);
	virtual void SetTilt(OXTExecContext& ctxt, double p_tilt);
	virtual void GetZoom(OXTExecContext& ctxt, double& r_zoom);
	virtual void SetZoom(OXTExecContext& ctxt, double p_zoom);
	virtual void GetLeftBalance(OXTExecContext& ctxt, double &r_left_balance);
	virtual void SetLeftBalance(OXTExecContext& ctxt, double p_left_balance);
	virtual void GetRightBalance(OXTExecContext& ctxt, double &r_right_balance);
	virtual void SetRightBalance(OXTExecContext& ctxt, double p_right_balance);
	virtual void GetAudioPan(OXTExecContext& ctxt, double &r_pan);
	virtual void SetAudioPan(OXTExecContext& ctxt, double p_pan);

	virtual void GetTracks(OXTExecContext& ctxt, OXTStringRef& r_tracks);
    
	virtual void GetConstraints(OXTExecContext& ctxt, OXTMultimediaQTVRConstraints& r_constraints);
	virtual void GetNodes(OXTExecContext& ctxt, OXTStringRef& r_nodes);
	virtual void GetHotSpots(OXTExecContext& ctxt, OXTStringRef& r_spots);
    
    virtual void SetShowBorder(OXTExecContext& ctxt, bool setting);
    virtual void SetBorderWidth(OXTExecContext& ctxt, uinteger_t width);
    virtual void SetVisible(OXTExecContext& ctxt, uinteger_t part, bool setting);
    virtual void SetTraversalOn(OXTExecContext& ctxt, bool setting);
    
    virtual void GetEnabledTracks(OXTExecContext& ctxt, uindex_t& r_count, uinteger_t*& r_tracks);
    virtual void SetEnabledTracks(OXTExecContext& ctxt, uindex_t p_count, uinteger_t* p_tracks);
    
    virtual void GetDontUseQT(OXTExecContext& ctxt, bool &p_dont_use_qt);
    virtual void SetDontUseQT(OXTExecContext& ctxt, bool r_dont_use_qt);
    
    void GetStatus(OXTExecContext& ctxt, intenum_t& r_status);
    
    void SetMirrored(OXTExecContext& ctxt, bool p_mirrored);
    void GetMirrored(OXTExecContext& ctxt, bool& r_mirrored);
    
    ////////////////////////////////////////////////////////////////////////////////
    // OXTPlayer specific implementation for the platform player
    
	void SynchronizeUserCallbacks(void);
	
    //void playfast(Boolean forward);
    //void playfastforward();
    //void playfastback();
    OXTColor getcontrollermaincolor();
    OXTColor getcontrollericoncolor();
    OXTColor getcontrollerfontcolor();
    OXTColor getcontrollerselectedareacolor();
    
	OXTPlatformPlayerRef getplatformplayer(void)
	{
		return m_platform_player;
	}

    bool hasfilename()
    {
        return !OXTStringIsEmpty(*filename);
    }
    
    OXTRectangle resize(OXTRectangle rect);

    // PM-2014-12-17: [[ Bug 14232 ]] Indicates if a filename is invalid or if the file is corrupted
    bool hasinvalidfilename(void) const
    {
        bool t_has_invalid_filename;
        OXTPlatformGetPlayerProperty(m_platform_player, kOXTPlatformPlayerPropertyInvalidFilename, kOXTPlatformPropertyTypeBool, &t_has_invalid_filename);
        return t_has_invalid_filename;
    }
    
    void markerchanged(OXTPlatformPlayerDuration p_time);
    void selectionchanged(void);
    void currenttimechanged(void);
	void moviefinished(void);
    
	// IM-2016-04-22: [[ WindowsPlayer ]] Returns the area in which the video will display for a player with the given rect.
	OXTRectangle getvideorect(const OXTRectangle &p_player_rect);
	// IM-2016-04-22: [[ WindowsPlayer ]] Returns the player rect required to display video content in the given area.
	OXTRectangle getplayerrectforvideorect(const OXTRectangle &p_video_rect);
	
    OXTRectangle getcontrollerrect(void);
    OXTRectangle getcontrollerpartrect(const OXTRectangle& total_rect, int part);

    void drawcontroller(OXTDC *dc);
    void drawControllerVolumeButton(OXTGContextRef p_gcontext);
    void drawControllerPlayPauseButton(OXTGContextRef p_gcontext);
    void drawControllerWellButton(OXTGContextRef p_gcontext);
    void drawControllerThumbButton(OXTGContextRef p_gcontext);
    void drawControllerScrubForwardButton(OXTGContextRef p_gcontext);
    void drawControllerScrubBackButton(OXTGContextRef p_gcontext);
    void drawControllerSelectionStartButton(OXTGContextRef p_gcontext);
    void drawControllerSelectionFinishButton(OXTGContextRef p_gcontext);
    void drawControllerSelectedAreaButton(OXTGContextRef p_gcontext);
    void drawControllerPlayedAreaButton(OXTGContextRef p_gcontext);
    void drawControllerBufferedAreaButton(OXTGContextRef p_gcontext);
    
    void redrawcontroller(void);
    
    int hittestcontroller(int x, int y);
    
    Boolean handle_kdown(OXTStringRef p_string, KeySym key);
    Boolean handle_shift_kdown(OXTStringRef p_string, KeySym key);
    void handle_mdown(int which);
    void handle_mstilldown(int which);
    void handle_shift_mdown(int which);
    void shift_play(void);
    
    void handle_mup(int which);
    void handle_mfocus(int x, int y);
    
    void push_current_rate();
    void pop_current_rate();
    
    void popup_closed(void);
    
    // PM-2014-10-14: [[ Bug 13569 ]] Make sure changes to player are not visible in preOpenCard
    void attachplayer(void);
    void detachplayer(void);
    
    void setmirrored(bool p_mirrored);
    
    // Each of them, or those of one stack
    static void StopPlayers(OXTStack* p_stack);
    static void SyncPlayers(OXTStack* p_stack, OXTContext* p_context);
    static void ClosePlayers(OXTStack* p_stack);
    static void AttachPlayers(OXTStack* p_stack);
    static void DetachPlayers(OXTStack* p_stack);
    static void SetPlayersVolume(uinteger_t p_volume);
    
    static OXTPlayer* FindPlayerByName(OXTNameRef p_name);
    static OXTPlayer* FindPlayerById(uint32_t p_id);
};
#endif

#endif
