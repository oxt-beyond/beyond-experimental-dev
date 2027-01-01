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

#include "lnxprefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "object.h"
#include "stack.h"
#include "card.h"
#include "oxterror.h"

#include "param.h"
#include "handler.h"
#include "util.h"
#include "globals.h"

#include "lnxdc.h"
#include "lnxmplayer.h"
#include "lnxgstplayer.h"
#include "graphics_util.h"

#include <sys/stat.h>
#include <poll.h>
#include <sys/wait.h>

#include <errno.h>
#include <unistd.h>
#include <strings.h>

#include <chrono>

#define C_PLAYER_CMD "/usr/bin/mplayer"
#define C_PLAYER_ARG "/usr/bin/mplayer -vo x11 -slave -wid %d" 

#define READ 0
#define WRITE 1

// OXT-Beyond: what plays a movie. OXT_PLAYER_BACKEND names one of the two
// ("mplayer" or "gstreamer"); otherwise mplayer plays it when it is
// installed, as it always has, and GStreamer when it is not (many
// distributions no longer package mplayer, and the player then played
// nothing). When GStreamer cannot open the movie either, mplayer is still
// tried, so a machine with neither ends the movie at once, as before.
enum OXTPlayerBackendChoice
{
	kOXTPlayerBackendAuto,
	kOXTPlayerBackendMPlayer,
	kOXTPlayerBackendGStreamer,
};

static OXTPlayerBackendChoice OXTPlayerGetBackendChoice(void)
{
	const char *t_choice = getenv("OXT_PLAYER_BACKEND");
	if (t_choice != NULL && strcasecmp(t_choice, "gstreamer") == 0)
		return kOXTPlayerBackendGStreamer;
	if (t_choice != NULL && strcasecmp(t_choice, "mplayer") == 0)
		return kOXTPlayerBackendMPlayer;
	return kOXTPlayerBackendAuto;
}


void handler(int sig)
{
	pid_t pid;
	pid = wait(NULL);
	fprintf(stderr, "Got a child signal from %d\n", pid);

}



bool FileExists(char * p_filename) 
{
	struct stat64 stFileInfo;
	int intStat;

	intStat = stat64(p_filename,&stFileInfo);
	if(intStat == 0) 
		return true ;
	else
		return false ;
}


static Window s_last_window = DNULL ;

Window MPlayer::getlastwindow(void)
{
	return s_last_window ;
}

MPlayer::MPlayer(void)
{
	m_playing = false ;
	m_window = DNULL ;
	s_last_window = DNULL ;
	m_osd_level = 0 ;
	m_filename = NULL ;
	m_playing = true ;
	m_cpid = -1 ;
	
	m_duration = UINT32_MAX;
	m_timescale = UINT32_MAX;
	m_loudness = UINT32_MAX;
	m_video_width = m_video_height = 0;

	// OXT-Beyond: no pipes to mplayer yet (shutdown closes only open ones)
	m_pfd_write[READ] = m_pfd_write[WRITE] = -1;
	m_pfd_read[READ] = m_pfd_read[WRITE] = -1;
	m_gst = NULL;
}


MPlayer::~MPlayer(void)
{
	// If we have an mplayer child process running, tell it to quit.
	if ( m_cpid > 0 )
		quit() ;
	
	shutdown();

	if ( m_filename != NULL)
	{
		free(m_filename);
		m_filename = NULL ;
	}
}

bool MPlayer::shutdown(void)
{
	// OXT-Beyond: GStreamer stops drawing into the window before it goes
	if ( m_gst != NULL )
	{
		delete m_gst;
		m_gst = NULL;
	}

	if ( m_window != DNULL)
	{
		gdk_window_destroy(m_window);
		m_window = DNULL;
		s_last_window = DNULL ;
	}
	
	if ( m_pfd_write[WRITE] != -1 )
		close(m_pfd_write[WRITE]);
	if ( m_pfd_read[READ] != -1 )
		close(m_pfd_read[READ]);
	m_pfd_write[WRITE] = -1;
	m_pfd_read[READ] = -1;
	
	m_cpid = -1 ;
	m_duration = -1 ;
	m_timescale = -1 ;
	m_loudness = -1;
	m_video_width = m_video_height = 0;
	m_osd_level = 0 ;
	
	return true;
}	
	

//// Never referenced
//static IO_handle open_fd(int4 fd, const char *mode)
//{
//	IO_handle handle = NULL;
//	FILE *fptr = fdopen(fd, mode);
//	if (fptr != NULL)
//		handle = new (nothrow) IO_header(fptr, NULL, 0, fd, 0);
//	return handle;
//}




bool MPlayer::launch_player(void)
{
	// create a PIPE used to WRITE to the child
	if ( pipe(m_pfd_write) != 0 )
		return false ;
	
	// create a PIPE used to READ from the child
	if ( pipe(m_pfd_read) != 0 ) 
	{
		close(m_pfd_write[READ] );
		close(m_pfd_write[WRITE] );
		return false ;
	}
		
	
	// Install a signal handler to let us know if the the child process exits...
	//signal(SIGCHLD, handler);
    
    x11::Window t_xid = x11::gdk_x11_drawable_get_xid(m_window);

	m_cpid = fork() ;
	if ( m_cpid == -1 )
	{
		close(m_pfd_read[READ]);
		close(m_pfd_read[WRITE]);
		close(m_pfd_write[READ]);
		close(m_pfd_write[WRITE]);
		return false ;
	}
	
	// If this is the child process, then remap STDIN and STDOUT.
	if ( m_cpid == 0 ) 
	{
		// Remap the childs STDIN to the READ end of the parents write pipe!
		close(m_pfd_write[WRITE]);
		dup2(m_pfd_write[READ], 0);
		close(m_pfd_write[READ]); 
		
		// Remap the childs STDERR to the WRITE end of the parents read pipe!
		dup2(m_pfd_read[WRITE], 2);

		// Remap the childs STDOUT to the WRITE end of the parents read pipe!
		close(m_pfd_read[READ]);
		dup2(m_pfd_read[WRITE], 1);
		close(m_pfd_read[WRITE]);
		
		char t_widbuf[24];
		snprintf(t_widbuf, sizeof(t_widbuf), "%lu", t_xid);
		
		// OXT-Beyond: the video goes through plain X11. (With XVideo mplayer
		// used an output of its own, but no engine since LiveCode 7 looks for
		// that extension.)
		execl(C_PLAYER_CMD, C_PLAYER_CMD, "-vo", "x11","-sws","3","-zoom", "-nokeepaspect", "-osdlevel","0","-noconsolecontrols", "-msglevel", "all=4", "-nomouseinput", "-quiet", "-slave", "-wid", t_widbuf, (char*)m_filename, (char*)NULL);
		_exit(-1);
	}
	else 
	{
		// Close the ends of the two pipe that as the parent we don't want
		close(m_pfd_write[READ]);
		close(m_pfd_read[WRITE]);
		m_pfd_write[READ] = -1;
		m_pfd_read[WRITE] = -1;
	}
	
	return true;
}

// OXT-Beyond: the movie through GStreamer, into the window init made, as
// mplayer would draw it (lnxgstplayer.h)
bool MPlayer::launch_gstreamer(void)
{
	if (!OXTGstPlayer::IsAvailable())
		return false;

	// GStreamer draws through a connection of its own to the X server: the
	// window must be there before it does
	gdk_flush();

	x11::Window t_xid = x11::gdk_x11_drawable_get_xid(m_window);
	// (through plain X11, not XVideo, as for mplayer above)
	m_gst = OXTGstPlayer::Create(m_filename, (unsigned long)t_xid, false);
	return m_gst != NULL;
}




// OXT-Beyond: [[ HiDPI ]] A rect in the stack's coords in its window's pixels:
// scaled by the window's backing scale, which is 1 unless the desktop scales.
static OXTRectangle OXTPlayerRectInWindow(OXTStack *p_stack, const OXTRectangle &p_rect)
{
	OXTGFloat t_scale;
	t_scale = p_stack != nil ? p_stack->view_getbackingscale() : 1.0;
	if (t_scale == 1.0)
		return p_rect;
	return OXTRectangleGetScaledFloorRect(p_rect, t_scale);
}

bool MPlayer::init(const char * p_filename, OXTStack *p_stack, OXTRectangle p_rect )
{
	
	// Are we already running a movie? If we are, then stop.
	if ( m_window != DNULL && m_filename != NULL )
		quit();
	
	GdkWindow* w ;
	if ( p_stack == NULL )
		return false ;
	
	// Locate the window for the stack
	GdkWindow* stack_window = p_stack->getwindow();
	if ( stack_window == DNULL)
		return false ;
	
    // OXT-Beyond: [[ HiDPI ]] The player's rect in its window's pixels
    OXTRectangle t_rect;
    t_rect = OXTPlayerRectInWindow(p_stack, p_rect);
    
    GdkWindowAttr t_wa;
    t_wa.x = t_rect.x;
    t_wa.y = t_rect.y;
    t_wa.width = t_rect.width;
    t_wa.height = t_rect.height;
    t_wa.event_mask = 0;
    t_wa.wclass = GDK_INPUT_OUTPUT;
    // OXT-Beyond: The screen's own visual. On a desktop with a compositor the
    // stack's window has one that has transparency, for which GStreamer has no
    // pictures: the X server refused them all, and what was behind the stack
    // showed through the player. (mplayer puts a window of its own in here.)
    t_wa.visual = OXTLinuxGetScreenVisual(OXTLinuxGetDisplay());
    t_wa.window_type = GDK_WINDOW_CHILD;
    
    w = gdk_window_new(stack_window, &t_wa, GDK_WA_X|GDK_WA_Y|GDK_WA_VISUAL);
	
	if ( w == DNULL )
		return False;
	
	// Set-up our hints so that we have NO window decorations.
    gdk_window_set_decorations(w, GdkWMDecoration(0));
	
	// Ensure the newly created window stays above the stack window & map ( show )
    gdk_window_set_transient_for(w, stack_window);
    gdk_window_show_unraised(w);
	
	m_window = w ;
	s_last_window = w ;
	
	// The file to play: play() restarts an mplayer that has ended with
	// m_filename itself, a new file replaces the one it played before.
	if ( m_filename != p_filename )
	{
		free(m_filename);
		m_filename = strdup(p_filename) ;
	}
	m_player_rect = p_rect ;
	m_stack = p_stack ;

	// OXT-Beyond: GStreamer, or mplayer (OXTPlayerGetBackendChoice)
	OXTPlayerBackendChoice t_choice;
	t_choice = OXTPlayerGetBackendChoice();
	bool t_launched;
	t_launched = false;
	if (t_choice == kOXTPlayerBackendGStreamer ||
		(t_choice == kOXTPlayerBackendAuto && access(C_PLAYER_CMD, X_OK) != 0))
		t_launched = launch_gstreamer();
	if (!t_launched && t_choice != kOXTPlayerBackendGStreamer)
		t_launched = launch_player();

	if ( !t_launched )
	{
		gdk_window_hide(m_window);
        gdk_window_destroy(m_window);
		m_window = DNULL;
		s_last_window = DNULL ;
		return false;
	}

	// We will be playing at start by default, so mark it as such
	m_playing = true ;
	// Start the media stopped
	pause();

	return true ;
}



bool MPlayer::takeended(void)
{
	return m_gst != NULL && m_gst -> TakeEnded();
}

bool MPlayer::restart(void)
{
	if ( m_window != DNULL )
		return true;
	if ( m_filename == NULL )
		return false;
	return init(m_filename, m_stack, m_player_rect);
}



void MPlayer::resize( OXTRectangle p_rect)
{
	if ( m_window == DNULL)
		return ;
	
    OXTRectangle t_rect;
    t_rect = OXTPlayerRectInWindow(m_stack, p_rect);
    gdk_window_move_resize(m_window, t_rect.x, t_rect.y, t_rect.width, t_rect.height);
	m_player_rect = p_rect ;

	// OXT-Beyond: GStreamer draws the frame again at the window's new size
	if ( m_gst != NULL )
	{
		gdk_flush();
		m_gst -> Redraw();
	}
}



void MPlayer::write_command (OXTStringRef p_cmd )
{
	// OXT-Beyond: only to an mplayer (not when GStreamer plays the movie)
	if ( m_window == DNULL || m_pfd_write[WRITE] == -1 )
		return ;

	// mplayer -slave reads one command per line: without the newline it
	// runs none of them (the media played to its end whatever the script
	// did, and every property read waited for an answer that never came)
	OXTAutoStringRefAsCString t_cstring;
	if (t_cstring.Lock(p_cmd))
	{
		// (An mplayer that has ended takes none, which is seen when it is waited for.)
		if (write(m_pfd_write[WRITE], *t_cstring, t_cstring.Size()) == -1 ||
			write(m_pfd_write[WRITE], "\n", 1) == -1)
			return;
	}
}

bool MPlayer::read_command(OXTStringRef p_ans, OXTStringRef& r_ret)
{
	const char *cmd_failed = "Failed to get value of property" ;
	
	if (m_window == DNULL)
		return false;
	
	OXTAutoStringRef t_read;
	if (!OXTStringCreateMutable(0, &t_read))
		return false;	

	// mplayer answers a property it does not have with ANS_ERROR=...; if it
	// has ended, or says nothing for a while, there is no answer either.
	const char *cmd_error = "ANS_ERROR=";
	const int kReadTimeout = 2000; // milliseconds

	// OXT-Beyond: a signal ends poll() before its time, and the engine's own timer
	// sends some. That is no answer from mplayer: the duration, the currentTime or
	// the size was 0 now and then.
	typedef std::chrono::steady_clock Clock;
	Clock::time_point t_until = Clock::now() + std::chrono::milliseconds(kReadTimeout);

	char t_char;
	for (;;)
	{
		struct pollfd t_poll;
		t_poll.fd = m_pfd_read[READ];
		t_poll.events = POLLIN;
		t_poll.revents = 0;
		const int64_t t_left = std::chrono::duration_cast<std::chrono::milliseconds>(t_until - Clock::now()).count();
		const int t_ready = poll(&t_poll, 1, int(OXTMax(t_left, int64_t(0))));
		if (t_ready == -1 && errno == EINTR && t_left > 0)
			continue;
		if (t_ready <= 0)
			return false;
		const ssize_t t_count = read(m_pfd_read[READ], &t_char, 1);
		if (t_count == -1 && errno == EINTR)
			continue;
		if (t_count != 1)
			return false;
		// (as long as it says something)
		t_until = Clock::now() + std::chrono::milliseconds(kReadTimeout);
		
		// Read a line into the string
		if (t_char != '\n')
		{
			if (!OXTStringAppendChar(*t_read, t_char))
				return false;
			continue;
		}


		if (OXTStringIsEqualToCString(*t_read, cmd_failed, kOXTStringOptionCompareCaseless) ||
			OXTStringBeginsWithCString(*t_read, (const char_t *)cmd_error, kOXTStringOptionCompareCaseless))
			return false;

		if (OXTStringBeginsWith(*t_read, p_ans, kOXTStringOptionCompareCaseless))
		{
			OXTRange t_range = OXTRangeMake(OXTStringGetLength(p_ans), UINDEX_MAX);
			return OXTStringCopySubstring(*t_read, t_range, r_ret); 
		}

		if (!OXTStringRemove(*t_read, OXTRangeMake(0, OXTStringGetLength(*t_read))))
			return false;
	}

	return false;
}




void MPlayer::play ( bool p_play )
{		
	if ( m_window != DNULL)
	{
		if ( m_playing != p_play )
		{
			if ( m_gst != NULL )
			{
				if ( p_play )
					m_gst -> Play();
				else
					m_gst -> Pause();
			}
			else
				write_command(OXTSTR("pause"));
			m_playing = !m_playing ;
		}
	}
	else 
		// if we don't have a window, but do have a filename then repeat play this movie.
		// Additionally, we will only re-start the player if we want to play (p_play==true). In the case that p_play==false
		// then we want to stop playing, so don't re-initialize the movie.
	if (( m_filename != NULL ) && ( p_play ))
	{
		init(m_filename, m_stack, m_player_rect);
		play(p_play);
	}
			
}


void MPlayer::play ( void )
{
	play(true);
}

void MPlayer::pause ( void )
{
	play(false);
}


// While mplayer is paused, a command prefixed pausing_keep leaves the pause
// for one frame, so every currentTime read would step the movie on a frame.
// Reads, settings and the osd use pausing_keep_force, which stays paused;
// seeks keep pausing_keep, since mplayer does them only outside the pause
// (and so shows the frame it seeked to).
void MPlayer::seek ( int4 p_amount )
{
	if ( m_gst != NULL )
	{
		m_gst -> Skip(p_amount);
		return;
	}
	OXTAutoStringRef t_seek_cmd;
	if (OXTStringFormat(&t_seek_cmd, "pausing_keep seek %d 0", p_amount))
		write_command (*t_seek_cmd);
}

void MPlayer::seek(void)
{
	if ( m_gst != NULL )
	{
		m_gst -> StepFrame();
		return;
	}
	write_command(OXTSTR("frame_step"));
}

void MPlayer::quit(void)
{
	// OXT-Beyond: GStreamer has no process to wait for
	if ( m_gst != NULL )
	{
		shutdown();
		if ( m_filename != NULL)
		{
			free(m_filename) ;
			m_filename = NULL ;
		}
		return;
	}

	if ( m_cpid > -1 && m_window != DNULL ) 
	{
		int t_status ;
		write_command(OXTSTR("quit"));
		// Wait for the child to quit.
		waitpid(m_cpid, &t_status, 0) ;
		shutdown();
		m_window = DNULL ; 
		s_last_window = DNULL ;
		if ( m_filename != NULL)
		{
			free(m_filename) ;
			m_filename = NULL ;
		}

	}
}  

void MPlayer::set_property(const char * p_prop, OXTPlayerPropertyType p_type, void *p_value) 
{
	OXTAutoStringRef t_set_cmd;
	bool t_success = false;
	switch (p_type)
	{
		case kOXTPlayerPropertyTypeUInt:
		{
			uint4 t_value;
			t_value = *(uint4 *)p_value;
			t_success = OXTStringFormat(&t_set_cmd, "pausing_keep_force set_property %s %d", p_prop, t_value);
		}			
			break;
		case kOXTPlayerPropertyTypeDouble:
		{
			double t_value;
			t_value = *(double *)p_value;
			t_success = OXTStringFormat(&t_set_cmd, "pausing_keep_force set_property %s %f", p_prop, t_value);
		}
			break;
		case kOXTPlayerPropertyTypeBool:
		{
			const char *t_value;
			if (*(bool *)p_value)
				t_value = "0";
			else
				t_value = "-1";
			t_success = OXTStringFormat(&t_set_cmd, "pausing_keep_force set_property %s %s", p_prop, t_value);
		}
			break;
		default:
			return;
	}
	
	if (t_success)
		write_command (*t_set_cmd);
}


bool MPlayer::get_property(const char* p_prop, OXTPlayerPropertyType p_type, void *r_value) 
{
	if ( m_window == DNULL || m_pfd_read[READ] == -1 ) 
		return false;

	OXTAutoStringRef t_get_cmd;
	if (!OXTStringFormat(&t_get_cmd, "pausing_keep_force get_property %s", p_prop))
		return false;
	
	write_command (*t_get_cmd);
		
	OXTAutoStringRef t_response;
	if (!OXTStringFormat(&t_response, "ANS_%s=", p_prop))
		return false;

	OXTAutoStringRef t_string_value;
	if (!read_command(*t_response, &t_string_value))
		return false;

	switch (p_type)
	{
		case kOXTPlayerPropertyTypeUInt:
		{
			uint4 t_value;
			if (!OXTU_strtol(*t_string_value, (int4&)t_value))
				return false;
			*(uint4 *)r_value = t_value;
			return true;
		}		
		case kOXTPlayerPropertyTypeDouble:
		{
			double t_value;
			if (!OXTU_stor8(*t_string_value, t_value, false))
				return false;
			*(double *)r_value = t_value;
			return true;
		}
		case kOXTPlayerPropertyTypeBool:
		default:
			break;
	}
	return false;
}

// The duration and the current time are in milliseconds (mplayer's length
// and time_pos, in seconds), so the timeScale is 1000. (The byte length and
// position of the stream that were used before are not times: the demuxer
// reads ahead of what plays.)
static const uint4 kMPlayerTimeScale = 1000;

uint4 MPlayer::getduration(void)
{
	if (m_gst != NULL)
		return m_gst -> GetDuration();
	if (m_duration == UINT32_MAX)
	{
		double t_length;
		if (get_property("length", kOXTPlayerPropertyTypeDouble, &t_length) && t_length > 0)
			m_duration = OXTRealToInteger<uint4>(t_length * kMPlayerTimeScale + 0.5);
		else
			return 0;
	}
	return m_duration;
}


uint4 MPlayer::getcurrenttime(void)
{
	if (m_gst != NULL)
		return m_gst -> GetCurrentTime();
	double t_time;
	if (!get_property("time_pos", kOXTPlayerPropertyTypeDouble, &t_time) || t_time < 0)
		return 0;

	return OXTRealToInteger<uint4>(t_time * kMPlayerTimeScale + 0.5);
}


void MPlayer::setcurrenttime(uint4 p_time)
{
	if (m_gst != NULL)
	{
		m_gst -> SetCurrentTime(p_time);
		return;
	}
	OXTAutoStringRef t_seek_cmd;
	if (OXTStringFormat(&t_seek_cmd, "pausing_keep seek %.3f 2", (double)p_time / kMPlayerTimeScale))
		write_command(*t_seek_cmd);
}


// The movie's own size, as it is to be seen (one of a DVD has 720 by 576 pixels, and
// is 1024 or 768 wide). False when it has no picture, or none is known yet
bool MPlayer::getvideosize(uint4& r_width, uint4& r_height)
{
	if (m_gst != NULL)
		return m_gst -> GetVideoSize(r_width, r_height);

	// (mplayer answers between two pictures: it takes a while each time)
	if (m_video_width != 0)
	{
		r_width = m_video_width;
		r_height = m_video_height;
		return true;
	}

	uint4 t_width, t_height;
	if (!get_property("width", kOXTPlayerPropertyTypeUInt, &t_width) ||
		!get_property("height", kOXTPlayerPropertyTypeUInt, &t_height) ||
		t_width == 0 || t_height == 0 || t_width > INT16_MAX || t_height > INT16_MAX)
		return false;

	double t_aspect;
	if (get_property("aspect", kOXTPlayerPropertyTypeDouble, &t_aspect) && t_aspect > 0)
		t_width = OXTMax(OXTRealToInteger<uint4>(t_height * t_aspect + 0.5), 1U);
	r_width = m_video_width = t_width;
	r_height = m_video_height = t_height;
	return true;
}


uint4 MPlayer::gettimescale(void)
{
	return kMPlayerTimeScale;
}


void MPlayer::setspeed(double p_speed)
{
	if (m_gst != NULL)
	{
		m_gst -> SetRate(p_speed);
		return;
	}
	set_property("speed", kOXTPlayerPropertyTypeDouble, &p_speed);
}

void MPlayer::setlooping(bool p_loop)
{
	if (m_gst != NULL)
	{
		m_gst -> SetLooping(p_loop);
		return;
	}
	set_property("loop", kOXTPlayerPropertyTypeBool, &p_loop);
}	

void MPlayer::setloudness(uint4 p_volume)
{
	if (m_gst != NULL)
		m_gst -> SetLoudness(p_volume);
	else
		set_property("volume", kOXTPlayerPropertyTypeUInt, &p_volume);
	m_loudness = p_volume;
}

uint4 MPlayer::getloudness(void)
{
	if (m_loudness == UINT32_MAX && m_gst != NULL)
		return m_gst -> GetLoudness();
	if (m_loudness == UINT32_MAX)
	{
		// mplayer answers the volume as a real number (ANS_volume=100.000000)
		double t_volume;
		if (get_property("volume", kOXTPlayerPropertyTypeDouble, &t_volume) && t_volume >= 0)
			m_loudness = OXTRealToInteger<uint4>(t_volume + 0.5);
		else
			return 100;
	}
	return m_loudness;

}
