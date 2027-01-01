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


#ifndef MPLAYER_H
#define MPLAYER_H

class OXTGstPlayer;

enum OXTPlayerPropertyType
{
	kOXTPlayerPropertyTypeBool,
	kOXTPlayerPropertyTypeUInt,
	kOXTPlayerPropertyTypeDouble,
};

class MPlayer
{
	public:
		MPlayer(void) ;
		~MPlayer(void) ;
	
		// Initilize the mplayer process and load in the specified media file.
		// This also creates a new child window of the given stack
        bool init (const char *p_filename, OXTStack *p_stack, OXTRectangle p_rect );
		bool shutdown ( void ) ;
		// Start mplayer again, paused, for the file it played to its end
		bool restart ( void ) ;
		// OXT-Beyond: true once when GStreamer has played the movie to its
		// end (or failed): the event loop then treats the player as it does
		// one whose mplayer has ended (dsklnx.cpp, OXTS_handlechildexits)
		bool takeended ( void ) ;
	
		// Basic commands for manipulating the media
		void play ( bool p_play );
		void play ( void ) ;
		void pause ( void ); 
		void seek ( int4 p_amount ) ;
		void seek (void);
		void quit (void) ;
		void setspeed(double p_speed);
		void setlooping(bool p_loop);
		void setloudness(uint4 p_volume );

		// Access methods for getting data back about the media state etc.
	 	bool isplaying(void) { return m_playing; };
		bool isrunning(void) { return (m_window != DNULL); }; 
		bool ispaused (void) { return !m_playing; };
		Window getwindow (void) { return m_window ; } ;

		// The window of the player that has made one last, or DNULL when
		// that has ended. The handler of a signal reads it (dsklnx.cpp)
		static Window getlastwindow(void) ;

		OXTRectangle getrect (void) { return m_player_rect; };
		pid_t getpid(void) { return m_cpid; } ;
		uint4 getduration(void);
		bool getvideosize(uint4& r_width, uint4& r_height);
		uint4 gettimescale(void);
		uint4 getcurrenttime(void);
		void setcurrenttime(uint4 p_time);
		uint4 getloudness(void);

	
		// Commands used to manipulate the media players window.
		void resize( OXTRectangle p_rect);
		
	private:
		bool m_playing ;
		OXTAutoMallocPointer<char> m_filename ;
		uint4 m_osd_level ;
		OXTStack *m_stack ;
		GdkWindow *m_window;
		OXTRectangle m_player_rect ;
		int m_pfd_write[2];
		int m_pfd_read[2];
	    pid_t m_cpid;
	
		uint32_t m_duration ;
		uint32_t m_timescale ;
		uint32_t m_loudness ;
		// The size of the movie; 0 as long as it is not known
		uint32_t m_video_width, m_video_height;

	
		// OXT-Beyond: the movie through GStreamer, when it plays it
		// instead of mplayer (lnxgstplayer.h); nil otherwise
		OXTGstPlayer *m_gst;

		bool launch_player(void);
		bool launch_gstreamer(void);
		void write_command(OXTStringRef p_cmd);
		bool read_command(OXTStringRef p_ans, OXTStringRef& r_ret);
		bool get_property(const char *p_prop, OXTPlayerPropertyType p_type, void *r_value);
		void set_property(const char *p_prop, OXTPlayerPropertyType p_type, void *p_value);
		
} ;


#endif
