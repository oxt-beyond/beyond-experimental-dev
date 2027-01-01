/* Copyright (C) 2016 LiveCode Ltd.
Portions (C) 2016 Docas AG.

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

#include <Windows.h>
#include <atlbase.h>
#include <DShow.h>
#include <d3d9.h>
#include <vmr9.h>
#include <dvdmedia.h>

// Windows has a macro of this name, and the players have a method
#undef GetCurrentTime

#include "globals.h"
#include "stack.h"
#include "osspec.h"

#include "graphics_util.h"
#include "platform.h"
#include "platform-internal.h"

// OXT-Beyond: Media Foundation, for a file DirectShow cannot open
#include "w32-mf-player.h"

////////////////////////////////////////////////////////////////////////////////

extern HINSTANCE OXThInst;

void OXTWin32BSTRFree(BSTR p_str) { SysFreeString(p_str); }

#define kOXTDSEventWindowClass "DSEVENTWINDOWCLASS"
#define kOXTDSVideoWindowClass "DSVIDEOWINDOWCLASS"

#define kOXTDSTimerID (1)
#define kOXTDSTimerInterval (100) // 100 ms, 10x per second

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: what plays a movie (OXTWin32PlayerGetBackendChoice)
enum OXTWin32PlayerBackend
{
	kOXTWin32PlayerBackendAuto,
	kOXTWin32PlayerBackendDirectShow,
	kOXTWin32PlayerBackendMediaFoundation,
};

OXTWin32PlayerBackend OXTWin32PlayerGetBackendChoice(void);

enum OXTWin32DSPlayerState
{
	kOXTWin32DSPlayerStopped,
	kOXTWin32DSPlayerPaused,
	kOXTWin32DSPlayerRunning,
};

//forward decleration for this callback
class OXTWin32DSPlayer;
typedef void (*OXTWin32DSPlayerGraphCallback)(OXTWin32DSPlayer *p_player, long evCode, LONG_PTR Param1, LONG_PTR Param2, void *instanceData);

class OXTWin32DSPlayer : public OXTPlatformPlayer, public OXTWin32MFPlaybackOwner
{
public:
	OXTWin32DSPlayer(void);
	virtual ~OXTWin32DSPlayer(void);
	
	virtual bool GetNativeView(void *&r_view);
	virtual bool SetNativeParentView(void *p_view);
	
	virtual bool IsPlaying(void);
	// PM-2014-05-28: [[ Bug 12523 ]] Take into account the playRate property
	virtual void Start(double rate);
	virtual void Stop(void);
	virtual void Step(int amount);
	
	virtual bool LockBitmap(const OXTGIntegerSize &p_size, OXTImageBitmap*& r_bitmap);
	virtual void UnlockBitmap(OXTImageBitmap *bitmap);
	
	virtual void SetProperty(OXTPlatformPlayerProperty property, OXTPlatformPropertyType type, void *value);
	virtual void GetProperty(OXTPlatformPlayerProperty property, OXTPlatformPropertyType type, void *value);
	
	virtual void CountTracks(uindex_t& r_count);
	virtual bool FindTrackWithId(uint32_t id, uindex_t& r_index);
	virtual void SetTrackProperty(uindex_t index, OXTPlatformPlayerTrackProperty property, OXTPlatformPropertyType type, void *value);
	virtual void GetTrackProperty(uindex_t index, OXTPlatformPlayerTrackProperty property, OXTPlatformPropertyType type, void *value);
	
	bool Initialize();
	bool HandleGraphEvent();
	bool HandleTimer();
	bool SetVideoWindow(HWND hwnd);
	bool SetVideoWindowSize(uint32_t p_width, uint32_t p_height);

	bool StartTimer();
	void StopTimer();

	bool HasVideo();
	bool HasAudio();

	// OXT-Beyond: the movie through Media Foundation (m_mf) when DirectShow
	// could not open its file
	virtual void MFPlaybackEnded(void);
	bool RepaintMFVideo(void);

protected:
	virtual void Realize(void);
	virtual void Unrealize(void);

private:

	// Properties
	bool SetUrl(OXTStringRef p_url);
	bool GetPlayRate(double &r_play_rate);
	bool SetPlayRate(double p_play_rate);
	bool GetCurrentPosition(OXTPlatformPlayerDuration &r_position);
	bool SetCurrentPosition(OXTPlatformPlayerDuration p_position);
	bool GetStartPosition(OXTPlatformPlayerDuration &r_position);
	bool SetStartPosition(OXTPlatformPlayerDuration p_position);
	bool GetFinishPosition(OXTPlatformPlayerDuration &r_position);
	bool SetFinishPosition(OXTPlatformPlayerDuration p_position);
	bool GetLoadedPosition(OXTPlatformPlayerDuration &r_position);
	bool GetPlaySelection(bool &r_play_selection);
	bool SetPlaySelection(bool p_play_selection);
	bool GetLoop(bool &r_loop);
	bool SetLoop(bool p_loop);
	bool GetDuration(OXTPlatformPlayerDuration &r_duration);
	bool GetTimeScale(OXTPlatformPlayerDuration &r_time_scale);
	bool GetVolume(uint16_t &r_volume);
	bool SetVolume(uint16_t p_volume);
	bool GetOffscreen(bool &r_offscreen);
	bool SetOffscreen(bool p_offscreen);
	bool GetMirrored(bool &r_mirrored);
	bool SetMirrored(bool p_mirrored);
	bool GetMediaTypes(OXTPlatformPlayerMediaTypes &r_types);
	bool SetCallbackMarkers(const OXTPlatformPlayerDurationArray &p_markers);

	bool Play();
	bool Pause(bool p_stop = false);
	bool SeekRelative(int32_t p_amount);
	bool SetPositions(OXTPlatformPlayerDuration p_start, OXTPlatformPlayerDuration p_finish);

	bool SetEventWindow(HWND hwnd);
	bool SetFilterGraph(IGraphBuilder *p_graph);
	bool SetVisible(bool p_visible);
	bool GetFormattedSize(uint32_t &r_width, uint32_t &r_height);

	bool OpenFile(OXTStringRef p_filename);
	void CloseFile();

	// OXT-Beyond: Media Foundation (w32-mf-player.h). m_mf is set only when
	// DirectShow could not open the file; while it is, the methods below
	// that a movie's properties go through ask it instead of the graph.
	bool OpenFileWithMediaFoundation(OXTStringRef p_filename);
	bool PlayMF();
	bool PauseMF(bool p_stop);
	void CheckMFSelectionEnd(OXTPlatformPlayerDuration p_current);
	OXTWin32MFPlayback *m_mf;

	OXTWin32DSPlayerState m_state;
	bool m_is_valid;
	HWND m_video_window;
	HWND m_event_window;

	OXTPlatformPlayerMediaTypes m_media_types;
	OXTPlatformPlayerDuration m_frame_length;

	bool m_play_selection;
	OXTPlatformPlayerDuration m_start_position;
	OXTPlatformPlayerDuration m_finish_position;

	OXTPlatformPlayerDurationArray m_callback_markers;
	index_t m_last_marker;

	bool m_looping;
	bool m_mirrored;

    CComPtr<IGraphBuilder>  m_graph;
    CComPtr<IMediaEventEx>  m_event;
    CComPtr<IMediaControl>  m_control;
	CComPtr<IMediaSeeking>  m_seeking;
};

////////////////////////////////////////////////////////////////////////////////

#define WM_GRAPHNOTIFY (WM_APP + 1)   // Window message for graph events
LRESULT CALLBACK DSHiddenWindowProc (HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
	switch(message)
	{
	case WM_CREATE:
		CREATESTRUCT *t_create;
		t_create = (CREATESTRUCT*)lParam;
		SetWindowLongPtr(hWnd, GWLP_USERDATA, (LONG_PTR)t_create->lpCreateParams);
		break;

	case WM_GRAPHNOTIFY:
		{
			OXTWin32DSPlayer *whichplayer = (OXTWin32DSPlayer *)lParam;
			whichplayer->HandleGraphEvent();
		}
		break;

	case WM_TIMER:
		if (wParam == kOXTDSTimerID)
		{
			OXTWin32DSPlayer *t_player;
			t_player = (OXTWin32DSPlayer*)GetWindowLongPtr(hWnd, GWLP_USERDATA);
			if (t_player != nil)
				t_player->HandleTimer();
		}
		break;
	}

	return DefWindowProc (hWnd, message, wParam, lParam);
	
}

bool RegisterEventWindowClass()
{
	WNDCLASS	wc={0};
	static bool windowclassregistered = false;
	if (!windowclassregistered) 
	{
		// Register the Monitor child window class
		wc.style         = CS_HREDRAW|CS_VREDRAW|CS_OWNDC|CS_SAVEBITS;
		wc.lpfnWndProc   = DSHiddenWindowProc;
		wc.cbClsExtra    = 0;
		wc.cbWndExtra    = 0;
		wc.hInstance     = OXThInst;
		wc.hIcon         = LoadIcon(0, IDI_APPLICATION);
		wc.hCursor       = LoadCursor(NULL, IDC_ARROW);
		wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
		wc.lpszMenuName  = NULL;
		wc.lpszClassName = kOXTDSEventWindowClass;
		if (RegisterClass(&wc))
			windowclassregistered = true;
	}
	return windowclassregistered;
}

LRESULT CALLBACK DSVideoWindowProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
	switch(message)
	{
	case WM_CREATE:
		CREATESTRUCT *t_create;
		t_create = (CREATESTRUCT*)lParam;
		SetWindowLongPtr(hWnd, GWLP_USERDATA, (LONG_PTR)t_create->lpCreateParams);
		break;

	case WM_SIZE:
		{
			OXTWin32DSPlayer *t_player;
			t_player = (OXTWin32DSPlayer*)GetWindowLongPtr(hWnd, GWLP_USERDATA);
			if (t_player != nil && t_player->HasVideo())
				t_player->SetVideoWindowSize(LOWORD(lParam), HIWORD(lParam));
			break;
		}

	// OXT-Beyond: Media Foundation draws its video into this window itself
	// (DirectShow's has a window of its own inside it), so the frame is
	// drawn again when the window needs painting; for a movie DirectShow
	// plays, painting is as before
	case WM_PAINT:
		{
			OXTWin32DSPlayer *t_player;
			t_player = (OXTWin32DSPlayer*)GetWindowLongPtr(hWnd, GWLP_USERDATA);
			if (t_player != nil && t_player->RepaintMFVideo())
				return 0;
			break;
		}
	}
	return DefWindowProc (hWnd, message, wParam, lParam);
	
}

bool RegisterVideoWindowClass()
{
	static bool s_registered = false;

	if (!s_registered)
	{
		WNDCLASSEX t_class;
		OXTMemoryClear(t_class);

		t_class.cbSize = sizeof(WNDCLASSEX);
		t_class.style = CS_HREDRAW|CS_VREDRAW|CS_OWNDC|CS_SAVEBITS;
		t_class.lpfnWndProc = DSVideoWindowProc;
		t_class.hInstance = OXThInst;
		t_class.lpszClassName = kOXTDSVideoWindowClass;

		if (RegisterClassEx(&t_class))
			s_registered = true;
	}

	return s_registered;
}

bool CreateEventWindow(OXTWin32DSPlayer *p_player, HWND &r_window)
{
	if (!RegisterEventWindowClass())
		return false;

	HWND t_window;
	t_window = CreateWindow(kOXTDSEventWindowClass, "EventWindow", 0, 0, 0, 2, 3, HWND_MESSAGE, nil, OXThInst, p_player);

	if (t_window == nil)
		return false;

	r_window = t_window;
	return true;
}

bool CreateVideoWindow(OXTWin32DSPlayer *p_player, HWND p_parent_hwnd, HWND &r_window)
{
	if (!RegisterVideoWindowClass())
		return false;

	HWND t_window;
	t_window = CreateWindow(kOXTDSVideoWindowClass, "VideoWindow", WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, 0, 0, 1, 1, p_parent_hwnd, nil, OXThInst, p_player);

	if (t_window == nil)
		return false;

	r_window = t_window;
	return true;
}


bool OXTWin32DSPlayer::HandleGraphEvent()
{
    HRESULT hr;
    LONG evCode = 0;
	LONG_PTR param1 = 0, param2 = 0;


    // Verify that the IMediaEventEx interface is valid
    if (!m_event)
        return false;

    // Process all events
    while ((hr = m_event->GetEvent(&evCode, &param1, &param2, 0)) == S_OK)
	{
		switch (evCode)
		{
		case EC_COMPLETE: 
		case EC_ERRORABORT:
		case EC_USERABORT:
			m_state = kOXTWin32DSPlayerStopped;
			if (m_looping)
				Play();
			else
			{
				Pause(true);
				OXTPlatformCallbackSendPlayerFinished(this);
			}
			break;
		}


        m_event->FreeEventParams(evCode, param1, param2);
    }

    return true;
}

bool OXTWin32DSPlayer::HandleTimer()
{
	if (IsPlaying())
	{
		OXTPlatformPlayerDuration t_current;
		if (!GetCurrentPosition(t_current))
			return false;

		if (m_callback_markers.count > 0)
		{
			while (m_last_marker >= 0 && t_current < m_callback_markers.ptr[m_last_marker])
				m_last_marker--;

			index_t t_index = 0;
			while ((uindex_t)t_index < m_callback_markers.count && m_callback_markers.ptr[t_index] <= t_current)
				t_index++;

			if (t_index - 1 > m_last_marker)
			{
				m_last_marker = t_index - 1;
				OXTPlatformCallbackSendPlayerMarkerChanged(this, m_callback_markers.ptr[m_last_marker]);
			}
		}

		OXTPlatformCallbackSendPlayerCurrentTimeChanged(this);

		// OXT-Beyond: Media Foundation has no stop position (DirectShow's
		// SetPositions), so the end of a selection is found here
		if (m_mf != nil)
			CheckMFSelectionEnd(t_current);
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////////

void OXTWin32DSFreeMediaType(AM_MEDIA_TYPE &p_type)
{
	if (p_type.cbFormat != 0)
	{
		CoTaskMemFree(p_type.pbFormat);
		p_type.cbFormat = 0;
		p_type.pbFormat = nil;
	}
	if (p_type.pUnk != nil)
	{
		p_type.pUnk->Release();
		p_type.pUnk = nil;
	}
}

void OXTWin32DSDeleteMediaType(AM_MEDIA_TYPE *p_type)
{
	if (p_type != nil)
	{
		OXTWin32DSFreeMediaType(*p_type);
		CoTaskMemFree(p_type);
	}
}

////////////////////////////////////////////////////////////////////////////////

OXTWin32DSPlayer::OXTWin32DSPlayer()
{
	m_video_window = nil;
	m_state = kOXTWin32DSPlayerStopped;
	m_media_types = 0;
	m_frame_length = 0;
	m_is_valid = false;

	m_play_selection = false;
	m_start_position = m_finish_position = 0;

	m_callback_markers.count = 0;
	m_callback_markers.ptr = nil;
	m_last_marker = -1;

	m_looping = false;
	m_mirrored = false;

	m_mf = nil;
}

OXTWin32DSPlayer::~OXTWin32DSPlayer()
{
	CloseFile();

	if (m_event_window != nil)
		DestroyWindow(m_event_window);

	if (m_video_window != nil)
		DestroyWindow(m_video_window);

	OXTPlatformArrayClear(m_callback_markers);
}

bool OXTWin32DSPlayer::Initialize()
{
	bool t_success;
	t_success = true;

	HWND t_event_window = nil;
	if (t_success)
		t_success = CreateEventWindow(this, t_event_window);

	if (t_success)
	{
		m_event_window = t_event_window;
	}
	else
	{
		if (t_event_window != nil)
			DestroyWindow(t_event_window);
	}

	return t_success;
}

bool OXTWin32DSPlayer::HasVideo()
{
	return 0 != (m_media_types & kOXTPlatformPlayerMediaTypeVideo);
}

bool OXTWin32DSPlayer::HasAudio()
{
	return 0 != (m_media_types & kOXTPlatformPlayerMediaTypeAudio);
}

bool OXTWin32DSPinIsConnected(IPin *p_pin)
{
	CComPtr<IPin> t_connected;
	HRESULT t_result;
	t_result = p_pin->ConnectedTo(&t_connected);
	return t_result == S_OK;
}

bool OXTWin32DSFilterIsConnected(IBaseFilter *p_filter, PIN_DIRECTION p_direction)
{
	CComPtr<IEnumPins> t_enum_pins;
	if (!SUCCEEDED(p_filter->EnumPins(&t_enum_pins)))
		return false;

	CComPtr<IPin> t_pin;
	while (S_OK == t_enum_pins->Next(1, &t_pin, NULL))
	{
		PIN_DIRECTION t_direction;
		if (SUCCEEDED(t_pin->QueryDirection(&t_direction)))
		{
			if (OXTWin32DSPinIsConnected(t_pin) && t_direction == p_direction)
				return true;
		}
		t_pin.Release();
	}

	return false;
}

bool OXTWin32DSFilterGetFirstPin(IBaseFilter *p_filter, PIN_DIRECTION p_direction, CComPtr<IPin> &r_pin)
{
	CComPtr<IEnumPins> t_enum_pins;
	if (!SUCCEEDED(p_filter->EnumPins(&t_enum_pins)))
		return false;

	CComPtr<IPin> t_pin;
	while (S_OK == t_enum_pins->Next(1, &t_pin, NULL))
	{
		PIN_DIRECTION t_direction;
		if (SUCCEEDED(t_pin->QueryDirection(&t_direction)))
		{
			if (OXTWin32DSPinIsConnected(t_pin) && t_direction == p_direction)
			{
				r_pin = t_pin;
				return true;
			}
		}
		t_pin.Release();
	}

	return false;
}

bool OXTWin32DSGetMediaTypeFrameDuration(const AM_MEDIA_TYPE *p_type, OXTPlayerDuration &r_duration)
{
	if (p_type == nil)
		return false;

	if (p_type->pbFormat == nil)
		return false;

	if (p_type->formattype == FORMAT_VideoInfo)
	{
		if (p_type->cbFormat < sizeof(VIDEOINFOHEADER))
			return false;

		VIDEOINFOHEADER *t_videoinfoheader = (VIDEOINFOHEADER*)p_type->pbFormat;
		r_duration = t_videoinfoheader->AvgTimePerFrame;
	}
	else if (p_type->formattype == FORMAT_VideoInfo2)
	{
		if (p_type->cbFormat < sizeof(VIDEOINFOHEADER2))
			return false;

		VIDEOINFOHEADER2 *t_videoinfoheader2 = (VIDEOINFOHEADER2*)p_type->pbFormat;
		r_duration = t_videoinfoheader2->AvgTimePerFrame;
	}
	else
		return false;

	return true;
}

// Examines the input pins of each renderer filter to determine the supported media types, and video frame-rate if applicable
bool OXTWin3DSGetFilterGraphMediaInfo(IFilterGraph *p_graph, OXTPlatformPlayerMediaTypes &r_types, OXTPlatformPlayerDuration &r_frame_length)
{
	bool t_success;
	t_success = true;

	OXTPlatformPlayerMediaTypes t_types = 0;
	OXTPlatformPlayerDuration t_frame_length = 0;

	CComPtr<IEnumFilters> t_enum_filters;
	if (t_success)
		t_success = SUCCEEDED(p_graph->EnumFilters(&t_enum_filters));

	IBaseFilter *t_base_filter = nil;
	while (t_success && S_OK == t_enum_filters->Next(1, &t_base_filter, nil))
	{
		CComPtr<IEnumPins> t_enum_pins;
		if (t_success)
			t_success = SUCCEEDED(t_base_filter->EnumPins(&t_enum_pins));

		bool t_is_renderer = true;
		OXTPlatformPlayerMediaTypes t_filter_types = 0;

		IPin *t_pin = nil;
		while (t_success && S_OK == t_enum_pins->Next(1, &t_pin, nil))
		{
			PIN_DIRECTION t_direction;
			bool t_connected;
			
			t_connected = OXTWin32DSPinIsConnected(t_pin);

			if (t_success)
				t_success = SUCCEEDED(t_pin->QueryDirection(&t_direction));

			if (t_success && t_connected)
			{
				if (t_direction == PINDIR_OUTPUT)
					t_is_renderer = false;
				else
				{
					AM_MEDIA_TYPE t_media_type;
					OXTMemoryClear(t_media_type);
					t_success = SUCCEEDED(t_pin->ConnectionMediaType(&t_media_type));

					if (t_success)
					{
						if (t_media_type.majortype == MEDIATYPE_Audio)
							t_filter_types |= kOXTPlatformPlayerMediaTypeAudio;
						else if (t_media_type.majortype == MEDIATYPE_Video)
						{
							// Take a note of the video frame rate. (A kind of video that does not
							// say it has none.)
							OXTWin32DSGetMediaTypeFrameDuration(&t_media_type, t_frame_length);

							t_filter_types |= kOXTPlatformPlayerMediaTypeVideo;
						}

						OXTWin32DSFreeMediaType(t_media_type);
					}
				}
			}

			t_pin->Release();
		}

		// combine filter types with others if it is a renderer
		if (t_is_renderer)
			t_types |= t_filter_types;

		t_base_filter->Release();
	}

	if (t_success)
	{
		r_types = t_types;
		r_frame_length = t_frame_length;
	}

	return t_success;
}

bool OXTWin32DSPlayer::SetFilterGraph(IGraphBuilder *p_graph)
{
	bool t_success;
	t_success = true;

	CComPtr<IMediaEventEx> t_event;
	CComPtr<IMediaControl> t_control;
	CComPtr<IMediaSeeking> t_seeking;

    if (p_graph)
    {
		if (t_success)
			t_success = S_OK == p_graph->QueryInterface(&t_event); // IMediaEventEx

		if (t_success)
			t_success = S_OK == p_graph->QueryInterface(&t_control); // IMediaControl

		if (t_success)
			t_success = S_OK == p_graph->QueryInterface(&t_seeking); //IMediaSeeking
    }

	OXTPlatformPlayerMediaTypes t_types = 0;
	OXTPlatformPlayerDuration t_frame_length = 0;
	if (t_success && p_graph != nil)
		t_success = OXTWin3DSGetFilterGraphMediaInfo(p_graph, t_types, t_frame_length);

	if (t_success)
	{
        if (m_graph)
        {           
			// clean up graph and related objects
            Stop();

			if (HasVideo())
			{
				SetVisible(false);
				SetVideoWindow(nil);
			}
        }

		m_graph = p_graph;
        m_event = t_event;
        m_control = t_control;
		m_seeking = t_seeking;

		m_media_types = t_types;
		m_frame_length = t_frame_length;
    }
    
	return t_success;
}

//tell ds  where to position video window
bool OXTWin32DSPlayer::SetVideoWindow(HWND p_hwnd)
{
    CComQIPtr<IVideoWindow> t_video(m_graph);

    if (t_video == nil)
		return false;

	if (S_OK != t_video->put_Owner((OAHWND)p_hwnd))
		return false;

	if (S_OK != t_video->put_WindowStyle(WS_CHILD | WS_CLIPSIBLINGS))
		return false;
	
	if (p_hwnd != nil)
	{
	    RECT grc;
	    if (!GetClientRect(p_hwnd, &grc))
			return false;

		if (S_OK != t_video->SetWindowPosition(0, 0, grc.right - grc.left, grc.bottom - grc.top))
			return false;
	}

    return true;
}

bool OXTWin32DSPlayer::SetVideoWindowSize(uint32_t p_width, uint32_t p_height)
{
	// OXT-Beyond: Media Foundation fills the window it draws in by itself
	if (m_mf != nil)
	{
		m_mf->UpdateVideo();
		return true;
	}

    CComQIPtr<IVideoWindow> t_video(m_graph);

	if (t_video == nil)
		return false;

	return S_OK == t_video->SetWindowPosition(0, 0, p_width, p_height);
}

//tell ds which window will get wm_graphnotify events
bool OXTWin32DSPlayer::SetEventWindow(HWND hwnd)
{
	if (!m_graph)
		return false;
	CComQIPtr<IVideoWindow> pVideo(m_graph);
	if (pVideo && HasVideo())	
		 pVideo->put_MessageDrain((OAHWND)hwnd);
    if (m_event)
    {
		// pass pointer to the class for lparam, so the receiver can
		//find out which mediaviewer the event is from
        return m_event->SetNotifyWindow((OAHWND)hwnd, WM_GRAPHNOTIFY, (LONG_PTR)this) == S_OK;
    }
    else
        return false;
}

bool OXTWin32DSPlayer::SetVisible(bool isVisible)
{
	if (!m_graph)
		return false;
	CComQIPtr<IVideoWindow> pVideo(m_graph);
	if (!pVideo)
		return false;
	return S_OK == pVideo->put_Visible(isVisible ? OATRUE : OAFALSE );
}

static inline bool _mediasubtype_supports_mirror(const GUID &p_subtype)
{
	return p_subtype == MEDIASUBTYPE_ARGB32;
}

// check the connection video subformat and attempt to reconnect if it'll break video mirroring.
static bool OXTWin32DSReconnectVideoRendererConnection(IGraphBuilder *p_graph, IBaseFilter *p_vmr9)
{
	bool t_success = true;

	CComPtr<IPin> t_pin;
	if (t_success)
		t_success = OXTWin32DSFilterGetFirstPin(p_vmr9, PINDIR_INPUT, t_pin);

	AM_MEDIA_TYPE t_current_mediatype;
	OXTMemoryClear(t_current_mediatype);
	if (t_success)
		t_success = SUCCEEDED(t_pin->ConnectionMediaType(&t_current_mediatype));

	AM_MEDIA_TYPE t_new_mediatype;
	OXTMemoryClear(t_new_mediatype);

	// If the current connection media type is not compatible then look for one that is
	if (t_success && !_mediasubtype_supports_mirror(t_current_mediatype.subtype))
	{
		CComPtr<IPin> t_other_pin;
		if (t_success)
			t_success = SUCCEEDED(t_pin->ConnectedTo(&t_other_pin));

		CComPtr<IEnumMediaTypes> t_mediatype_enum;
		if (t_success)
			t_success = SUCCEEDED(t_other_pin->EnumMediaTypes(&t_mediatype_enum));

		AM_MEDIA_TYPE *t_mt = nil;
		while (t_success && (t_new_mediatype.majortype == MEDIATYPE_NULL) && (S_OK == t_mediatype_enum->Next(1, &t_mt, NULL)))
		{
			if (_mediasubtype_supports_mirror(t_mt->subtype))
			{
				t_new_mediatype.majortype = t_mt->majortype;
				t_new_mediatype.subtype = t_mt->subtype;
				t_new_mediatype.bFixedSizeSamples = t_mt->bFixedSizeSamples;
				t_new_mediatype.bTemporalCompression = t_mt->bTemporalCompression;
			}

			OXTWin32DSDeleteMediaType(t_mt);
		}

		// Fail if a compatible media type was not found
		if (t_success)
			t_success = t_new_mediatype.majortype != MEDIATYPE_NULL;

		CComPtr<IFilterGraph2> t_fg2;
		if (t_success)
			t_success = SUCCEEDED(p_graph->QueryInterface(&t_fg2));
		if (t_success)
			t_success = SUCCEEDED(t_fg2->ReconnectEx(t_pin, &t_new_mediatype));
	}

	OXTWin32DSFreeMediaType(t_current_mediatype);
	OXTWin32DSFreeMediaType(t_new_mediatype);

	return t_success;
}

//open file
bool OXTWin32DSPlayer::OpenFile(OXTStringRef p_filename)
{
	bool t_success;
	t_success = true;

	CComPtr<IGraphBuilder> t_graph;

	if (t_success)
		t_success = S_OK == t_graph.CoCreateInstance(CLSID_FilterGraph);

	OXTAutoCustomPointer<OLECHAR, OXTWin32BSTRFree> t_filename;
	if (t_success)
		t_success = OXTStringConvertToBSTR(p_filename, &t_filename);

	CComPtr<IBaseFilter> t_source_filter;

	if (t_success)
	{
		// Attempt to load using WM ASF Reader first as this has better support for some formats (mp3) than the
		//    source filter selected by the graph builder.
		bool t_asf_success = true;

		CComPtr<IFileSourceFilter> t_asf_reader;
		t_asf_success = SUCCEEDED(t_asf_reader.CoCreateInstance(CLSID_WMAsfReader));

		if (t_asf_success)
			t_asf_success = SUCCEEDED(t_asf_reader->Load(*t_filename, NULL));

		HRESULT t_result;
		if (t_asf_success)
		{
			CComQIPtr<IBaseFilter> t_base_filter(t_asf_reader);
			t_asf_success = t_base_filter != nil;

			if (t_asf_success)
			{
				t_result = t_graph->AddFilter(t_base_filter, L"OXTWin32DSASFReaderFilter");
				t_asf_success = SUCCEEDED(t_result);
			}
		}

		if (t_asf_success)
			t_source_filter = t_asf_reader;
	}

	// FALLBACK: Allow the graph builder to select the source filter.
	if (t_success && t_source_filter == nil)
		t_success = SUCCEEDED(t_graph->AddSourceFilter(*t_filename, L"OXTWin32DSSourceFilter", &t_source_filter));

	// try to add VMR9 to filter graph - we remove it later if it's not used (no video)
	CComPtr<IBaseFilter> t_vmr9;
	// don't fail loading if VMR9 isn't available
	if (t_success && SUCCEEDED(t_vmr9.CoCreateInstance(CLSID_VideoMixingRenderer9)))
	{
		CComPtr<IVMRFilterConfig9> t_fc9;
		if (t_success)
			t_success = SUCCEEDED(t_vmr9->QueryInterface(&t_fc9));
		if (t_success)
			t_success = SUCCEEDED(t_fc9->SetNumberOfStreams(1));
		if (t_success)
			t_success = SUCCEEDED(t_graph->AddFilter(t_vmr9, L"OXTWin32DSVMR9Filter"));
	}

	CComPtr<IEnumPins> t_enum_pins;
	if (t_success)
		t_success = SUCCEEDED(t_source_filter->EnumPins(&t_enum_pins));

	if (t_success)
	{
		// Ask the graph builder to render each output pin of the source filter.
		IPin *t_pin;
		while (t_success && S_OK == t_enum_pins->Next(1, &t_pin, NULL))
		{
			PIN_DIRECTION t_direction;
			t_success = SUCCEEDED(t_pin->QueryDirection(&t_direction));

			if (t_success && t_direction == PINDIR_OUTPUT)
			{
				t_success = SUCCEEDED(t_graph->Render(t_pin));
			}

			t_pin->Release();
		}
	}

	if (t_success && t_vmr9 != NULL)
	{
		if (OXTWin32DSFilterIsConnected(t_vmr9, PINDIR_INPUT))
			// (If it can't be, the video plays all the same, and can't be mirrored)
			(void)OXTWin32DSReconnectVideoRendererConnection(t_graph, t_vmr9);
		else
			t_success = SUCCEEDED(t_graph->RemoveFilter(t_vmr9));
	}

	if (t_success)
		t_success = SetFilterGraph(t_graph);

	m_is_valid = t_success;

	return t_success;
}

void OXTWin32DSPlayer::CloseFile()
{
	SetEventWindow(nil);
	SetVideoWindow(nil);
	SetFilterGraph(nil);

	// OXT-Beyond: the movie Media Foundation played, if it played one
	if (m_mf != nil)
	{
		StopTimer();
		m_state = kOXTWin32DSPlayerStopped;
		delete m_mf;
		m_mf = nil;
		m_media_types = 0;
		m_frame_length = 0;
		if (m_video_window != nil)
			InvalidateRect(m_video_window, NULL, TRUE);
	}
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: what plays a movie. Unset, DirectShow opens every file, as it
// always has, and Media Foundation only a file DirectShow cannot open;
// OXT_PLAYER_BACKEND ("directshow" or "mediafoundation") names one alone,
// for testing, as it names mplayer or GStreamer on Linux (lnxmplayer.cpp).
OXTWin32PlayerBackend OXTWin32PlayerGetBackendChoice(void)
{
	const char *t_choice;
	t_choice = getenv("OXT_PLAYER_BACKEND");
	if (t_choice != NULL && _stricmp(t_choice, "directshow") == 0)
		return kOXTWin32PlayerBackendDirectShow;
	if (t_choice != NULL && _stricmp(t_choice, "mediafoundation") == 0)
		return kOXTWin32PlayerBackendMediaFoundation;
	return kOXTWin32PlayerBackendAuto;
}

// Media Foundation sets a movie up asynchronously and says so through this
// thread's messages: the wait handles them (and no script message), as
// Pause's wait for DirectShow's graph does
static void OXTWin32MFWait(void)
{
	OXTscreen->wait(0.01, false, true);
}

// How long Media Foundation may take to set a movie up
#define kOXTWin32MFOpenTimeout (10000)

bool OXTWin32DSPlayer::OpenFileWithMediaFoundation(OXTStringRef p_filename)
{
	if (OXTStringIsEmpty(p_filename) || !OXTWin32MFPlayback::IsAvailable())
		return false;

	OXTAutoCustomPointer<OLECHAR, OXTWin32BSTRFree> t_filename;
	if (!OXTStringConvertToBSTR(p_filename, &t_filename))
		return false;

	OXTWin32MFPlayback *t_playback;
	t_playback = OXTWin32MFPlayback::Open(*t_filename, m_video_window, this, OXTWin32MFWait, kOXTWin32MFOpenTimeout);
	if (t_playback == nil)
		return false;

	m_mf = t_playback;

	m_media_types = 0;
	if (m_mf->HasVideo())
		m_media_types |= kOXTPlatformPlayerMediaTypeVideo;
	if (m_mf->HasAudio())
		m_media_types |= kOXTPlatformPlayerMediaTypeAudio;
	m_frame_length = (OXTPlatformPlayerDuration)m_mf->GetFrameLength();

	m_state = kOXTWin32DSPlayerStopped;
	m_is_valid = true;

	return true;
}

bool OXTWin32DSPlayer::PlayMF()
{
	// As Play: a stopped movie starts again from its start, or from its
	// selection's
	if (m_state == kOXTWin32DSPlayerStopped)
	{
		OXTPlatformPlayerDuration t_start_position = 0;
		if (m_play_selection && m_start_position < m_finish_position)
			t_start_position = m_start_position;

		if (!m_mf->SetPosition((int64_t)t_start_position))
			return false;
	}

	if (!m_mf->Play())
		return false;

	StartTimer();

	m_state = kOXTWin32DSPlayerRunning;

	return true;
}

bool OXTWin32DSPlayer::PauseMF(bool p_stop)
{
	// As Pause: the movie keeps its frame, and a stopped one starts again
	// from its start when it next plays (PlayMF)
	if (!m_mf->Pause())
		return false;

	StopTimer();

	if (p_stop)
		m_state = kOXTWin32DSPlayerStopped;
	else
		m_state = kOXTWin32DSPlayerPaused;

	return true;
}

// The end of a movie through Media Foundation, as HandleGraphEvent ends
// one through DirectShow
void OXTWin32DSPlayer::MFPlaybackEnded(void)
{
	if (m_mf == nil)
		return;

	m_state = kOXTWin32DSPlayerStopped;
	if (m_looping)
		Play();
	else
	{
		Pause(true);
		OXTPlatformCallbackSendPlayerFinished(this);
	}
}

void OXTWin32DSPlayer::CheckMFSelectionEnd(OXTPlatformPlayerDuration p_current)
{
	if (m_mf == nil || !m_play_selection || m_state != kOXTWin32DSPlayerRunning)
		return;

	OXTPlatformPlayerDuration t_duration;
	if (!GetDuration(t_duration))
		return;

	OXTPlatformPlayerDuration t_finish = OXTMin(t_duration, m_finish_position);
	OXTPlatformPlayerDuration t_start = OXTMin(t_finish, m_start_position);
	if (t_finish - t_start == 0 || t_finish >= t_duration)
		return; // the whole movie: Media Foundation says when it ends

	if (p_current >= t_finish)
		MFPlaybackEnded();
}

bool OXTWin32DSPlayer::RepaintMFVideo(void)
{
	if (m_mf == nil || m_video_window == nil)
		return false;

	PAINTSTRUCT t_paint;
	BeginPaint(m_video_window, &t_paint);
	m_mf->UpdateVideo();
	EndPaint(m_video_window, &t_paint);

	return true;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTWin32DSPlayer::StartTimer()
{
	return 0 != SetTimer(m_event_window, kOXTDSTimerID, kOXTDSTimerInterval, nil);
}

void OXTWin32DSPlayer::StopTimer()
{
	KillTimer(m_event_window, kOXTDSTimerID);
}

bool OXTWin32DSPlayer::GetFormattedSize(uint32_t &r_width, uint32_t &r_height)
{
	if (m_mf != nil)
		return m_mf->GetVideoSize(r_width, r_height);

	if (!HasVideo() && HasAudio())
	{
		r_width = r_height = 0;
		return true;
	}

    CComQIPtr<IBasicVideo> pVideo(m_graph);
    if (pVideo == nil)
		return false;

	long lWidth, lHeight;
	if (S_OK != pVideo->get_VideoWidth(&lWidth) || S_OK != pVideo->get_VideoHeight(&lHeight))
		return false;

	r_width = lWidth;
	r_height = lHeight;

	return true;
}

//////////

bool OXTWin32DSPlayer::SetUrl(OXTStringRef p_url)
{
	bool t_success;
	t_success = true;

	CloseFile();

	// OXT-Beyond: a file DirectShow cannot open (an MP4 without a
	// third-party DirectShow filter) plays through Media Foundation. Every
	// file DirectShow opens goes the way it always has: Media Foundation is
	// tried only after DirectShow has failed. OXT_PLAYER_BACKEND names one
	// of the two, for testing.
	OXTWin32PlayerBackend t_backend;
	t_backend = OXTWin32PlayerGetBackendChoice();

	if (t_success && t_backend != kOXTWin32PlayerBackendMediaFoundation)
		t_success = OpenFile(p_url);
	else
	{
		t_success = false;
		m_is_valid = false;
	}

	if (!t_success && t_backend != kOXTWin32PlayerBackendDirectShow && OpenFileWithMediaFoundation(p_url))
	{
		// As DirectShow's movie: paused at its start, its first frame shown
		Pause();
		return true;
	}

	if (t_success && HasVideo())
		t_success = SetVideoWindow(m_video_window);

	if (t_success)
		t_success = SetEventWindow(m_event_window);

	if (t_success && HasVideo())
		t_success = SetVisible(true);

	if (!t_success)
		CloseFile();

	Pause();

	//InvalidateRect(m_video_window, NULL, FALSE);
	//UpdateWindow(m_video_window);
	//m_MediaViewer->Pause();

	return t_success;
}

bool OXTWin32DSPlayer::GetPlayRate(double &r_play_rate)
{
	if (m_mf != nil)
		return m_mf->GetRate(r_play_rate);

	if (m_seeking == nil)
		return false;

	double t_rate;
	if (S_OK != m_seeking->GetRate(&t_rate))
		return false;

	r_play_rate = t_rate;
	return true;
}

bool OXTWin32DSPlayer::SetPlayRate(double p_play_rate)
{
	if (m_mf != nil)
		return m_mf->SetRate(p_play_rate);

	if (m_seeking == nil)
		return false;

	return S_OK == m_seeking->SetRate(p_play_rate);
}

bool OXTWin32DSPlayer::GetTimeScale(OXTPlatformPlayerDuration &r_time_scale)
{
	// Media Foundation's times are in 100 ns units, as DirectShow's media time
	if (m_mf != nil)
	{
		r_time_scale = 10000000;
		return true;
	}

	if (m_seeking == nil)
		return false;

	// convert current time format unit to media reference time units (100 nanoseconds)
	LONGLONG t_media_time;
	if (S_OK != m_seeking->ConvertTimeFormat(&t_media_time, &TIME_FORMAT_MEDIA_TIME, 1, NULL))
		return false;

	r_time_scale = (OXTPlatformPlayerDuration)(10000000 / t_media_time); // convert to units/second
	return true;
}

bool OXTWin32DSPlayer::GetDuration(OXTPlatformPlayerDuration &r_duration)
{
	if (m_mf != nil)
	{
		int64_t t_mf_duration;
		// (never negative: w32-mf-player.cpp)
		if (!m_mf->GetDuration(t_mf_duration))
			return false;
		r_duration = (OXTPlatformPlayerDuration)t_mf_duration;
		return true;
	}

	if (m_seeking == nil)
		return false;

	LONGLONG t_duration;
	if (S_OK != m_seeking->GetDuration(&t_duration))
		return false;

	if (t_duration > OXTPlatformPlayerDurationMax)
		return false;

	r_duration = (OXTPlatformPlayerDuration)t_duration;
	return true;
}

bool OXTWin32DSPlayer::GetCurrentPosition(OXTPlatformPlayerDuration &r_position)
{
	if (m_mf != nil)
	{
		int64_t t_mf_position;
		// (never negative: w32-mf-player.cpp)
		if (!m_mf->GetPosition(t_mf_position))
			return false;
		r_position = (OXTPlatformPlayerDuration)t_mf_position;
		return true;
	}

	if (m_seeking == nil)
		return false;

	LONGLONG t_current;
	if (S_OK != m_seeking->GetCurrentPosition(&t_current))
		return false;

	if (t_current > OXTPlatformPlayerDurationMax)
		return false;

	r_position = (OXTPlatformPlayerDuration)t_current;

	return true;
}

bool OXTWin32DSPlayer::SetCurrentPosition(OXTPlatformPlayerDuration p_position)
{
	if (m_mf != nil)
	{
		if (!m_mf->SetPosition((int64_t)p_position))
			return false;

		// Enter paused state if not currently playing, as below
		if (m_state != kOXTWin32DSPlayerRunning)
			return PauseMF(false);

		return true;
	}

	if (m_seeking == nil)
		return false;

	LONGLONG t_current = p_position;

	HRESULT t_result;
	t_result = m_seeking->SetPositions(&t_current, AM_SEEKING_AbsolutePositioning, NULL, AM_SEEKING_NoPositioning);

	if (t_result != S_OK && t_result != S_FALSE) // S_FALSE -> no change
		return false;

	// Enter paused state if not currently playing
	if (m_state != kOXTWin32DSPlayerRunning)
		return Pause();

	return true;
}

bool OXTWin32DSPlayer::SetPositions(OXTPlatformPlayerDuration p_start, OXTPlatformPlayerDuration p_finish)
{
	// OXT-Beyond: Media Foundation has no stop position: the timer stops a
	// selection at its end (CheckMFSelectionEnd); here the movie moves on to
	// the selection's start when it is before it, as DirectShow's does
	if (m_mf != nil)
	{
		if (!m_play_selection)
			return true;

		OXTPlatformPlayerDuration t_mf_current, t_mf_duration;
		if (!GetCurrentPosition(t_mf_current) || !GetDuration(t_mf_duration))
			return false;

		OXTPlatformPlayerDuration t_mf_finish = OXTMin(t_mf_duration, m_finish_position);
		OXTPlatformPlayerDuration t_mf_start = OXTMin(t_mf_finish, m_start_position);
		if (t_mf_finish - t_mf_start != 0 && t_mf_start > t_mf_current)
			return SetCurrentPosition(t_mf_start);

		return true;
	}

	if (m_seeking == nil)
		return false;

	OXTPlatformPlayerDuration t_current, t_duration;
	if (!GetCurrentPosition(t_current))
		return false;
	if (!GetDuration(t_duration))
		return false;

	OXTPlatformPlayerDuration t_start, t_finish;
	t_start = 0;
	t_finish = t_duration;

	if (m_play_selection)
	{
		t_finish = OXTMin(t_duration, m_finish_position);
		t_start = OXTMin(t_finish, m_start_position);

		// don't allow span <= 0
		if (t_finish - t_start == 0)
		{
			t_start = 0;
			t_finish = t_duration;
		}
	}

	DWORD t_current_pos_flags;
	if (t_start > t_current)
		t_current_pos_flags = AM_SEEKING_AbsolutePositioning;
	else
		t_current_pos_flags = AM_SEEKING_NoPositioning;

	LONGLONG t_c, t_f;
	t_c = t_start;
	t_f = t_finish;

	HRESULT t_result = m_seeking->SetPositions(&t_c, t_current_pos_flags, &t_f, AM_SEEKING_AbsolutePositioning);

	if (t_result != S_OK && t_result != S_FALSE) // S_FALSE -> no change
		return false;

	// If not playing, pausing here will make sure the next frame is displayed
	if (m_state != kOXTWin32DSPlayerRunning)
		return Pause(m_state == kOXTWin32DSPlayerStopped);

	return true;
}

bool OXTWin32DSPlayer::GetStartPosition(OXTPlatformPlayerDuration &r_position)
{
	r_position = m_start_position;
	return true;
}

bool OXTWin32DSPlayer::SetStartPosition(OXTPlatformPlayerDuration p_position)
{
	m_start_position = p_position;
	return SetPositions(m_start_position, m_finish_position);
}

bool OXTWin32DSPlayer::GetFinishPosition(OXTPlatformPlayerDuration &r_position)
{
	r_position = m_finish_position;
	return true;
}

bool OXTWin32DSPlayer::SetFinishPosition(OXTPlatformPlayerDuration p_position)
{
	m_finish_position = p_position;
	return SetPositions(m_start_position, m_finish_position);
}

bool OXTWin32DSPlayer::GetLoadedPosition(OXTPlatformPlayerDuration &r_loaded)
{
	// A file Media Foundation opened is all there
	if (m_mf != nil)
		return GetDuration(r_loaded);

	if (m_seeking == nil)
		return false;

	LONGLONG t_start, t_end;
	if (S_OK != m_seeking->GetAvailable(&t_start, &t_end))
		return false;

	if (t_end > OXTPlatformPlayerDurationMax)
		return false;

	r_loaded = t_end;

	return true;
}

bool OXTWin32DSPlayer::GetPlaySelection(bool &r_play_selection)
{
	r_play_selection = m_play_selection;
	return true;
}

bool OXTWin32DSPlayer::SetPlaySelection(bool p_play_selection)
{
	m_play_selection = p_play_selection;
	// Update configured start / finish positions.
	return SetPositions(m_start_position, m_finish_position);
}

#define VOLUME_MAX     0L
#define VOLUME_MIN  -7000L

#define VOLUME_RANGE (VOLUME_MAX - VOLUME_MIN)


long percentToVolume(int percent)
{
	return OXTClamp(VOLUME_MIN + (percent * VOLUME_RANGE) / 100, VOLUME_MIN, VOLUME_MAX);
}

long volumeToPercent(int volume)
{
	return OXTClamp((100 * (volume - VOLUME_MIN)) / VOLUME_RANGE, 0, 100);
}

bool OXTWin32DSPlayer::GetVolume(uint16_t &r_volume)
{
	if (m_mf != nil)
	{
		double t_mf_volume;
		if (!m_mf->GetVolume(t_mf_volume))
			return false;
		r_volume = (uint16_t)OXTClamp((int)(t_mf_volume * 100.0 + 0.5), 0, 100);
		return true;
	}

	CComQIPtr<IBasicAudio> t_audio(m_graph);
	if (t_audio == nil)
		return false;

	LONG t_volume;
	if (S_OK != t_audio->get_Volume(&t_volume))
		return false;

	r_volume = volumeToPercent(t_volume);
	return true;
}

bool OXTWin32DSPlayer::SetVolume(uint16_t p_volume)
{
	if (m_mf != nil)
		return m_mf->SetVolume(OXTClamp((int)p_volume, 0, 100) / 100.0);

	CComQIPtr<IBasicAudio> t_audio(m_graph);
	if (t_audio == nil)
		return false;

	return S_OK == t_audio->put_Volume(percentToVolume(p_volume));
}

bool OXTWin32DSPlayer::GetLoop(bool &r_loop)
{
	r_loop = m_looping;
	return true;
}

bool OXTWin32DSPlayer::SetLoop(bool p_loop)
{
	m_looping = p_loop;
	return true;
}

// TODO - implement offscreen property
bool OXTWin32DSPlayer::GetOffscreen(bool &r_offscreen)
{
	r_offscreen = false;
	return true;
}

bool OXTWin32DSPlayer::SetOffscreen(bool p_offscreen)
{
	return false;
}

// TODO - implement mirror property
bool OXTWin32DSPlayer::GetMirrored(bool &r_mirrored)
{
	r_mirrored = m_mirrored;
	return true;
}

bool OXTWin32DSPlayer::SetMirrored(bool p_mirrored)
{
	if (m_mirrored == p_mirrored)
		return true;

	// OXT-Beyond: not through Media Foundation (MFPlay cannot mirror)
	if (m_mf != nil)
		return false;

	if (m_graph == nil)
		return false;

	CComPtr<IBaseFilter> t_vmr9;
	if (!SUCCEEDED(m_graph->FindFilterByName(L"OXTWin32DSVMR9Filter", &t_vmr9)))
		return false;

	CComPtr<IVMRMixerControl9> t_mc9;
	if (!SUCCEEDED(t_vmr9->QueryInterface(&t_mc9)))
		return false;

	VMR9NormalizedRect t_rect;
	if (p_mirrored)
	{
		t_rect.right = t_rect.top = 0.0;
		t_rect.left = t_rect.bottom = 1.0;
	}
	else
	{
		t_rect.left = t_rect.top = 0.0;
		t_rect.right = t_rect.bottom = 1.0;
	}

	if (!SUCCEEDED(t_mc9->SetOutputRect(0, &t_rect)))
		return false;

	if (m_state != kOXTWin32DSPlayerRunning)
	{
		OXTPlatformPlayerDuration t_duration;
		if (GetCurrentPosition(t_duration))
		{
			SetCurrentPosition(t_duration);
		}
	}

	m_mirrored = p_mirrored;
	return true;
}

bool OXTWin32DSPlayer::GetMediaTypes(OXTPlatformPlayerMediaTypes &r_types)
{
	r_types = m_media_types;
	return true;
}

bool OXTWin32DSPlayer::SetCallbackMarkers(const OXTPlatformPlayerDurationArray &p_markers)
{
	OXTPlatformPlayerDurationArray t_markers = { nil, 0 };

	if (!OXTPlatformArrayCopy(p_markers, t_markers))
		return false;

	OXTPlatformArrayClear(m_callback_markers);
	m_callback_markers = t_markers;
	m_last_marker = -1;

	return true;
}

////////////////////////////////////////////////////////////////////////////////

//play
bool OXTWin32DSPlayer::Play()
{
	if (m_mf != nil)
		return PlayMF();

	if (m_control == nil)
		return false;

	if (m_state == kOXTWin32DSPlayerStopped)
	{
		// if play has stopped, then reset stream to the beginning
		OXTPlatformPlayerDuration t_start_position = 0;
		if (m_play_selection && m_start_position < m_finish_position)
			t_start_position = m_start_position;

		if (!SetCurrentPosition(t_start_position))
			return false;
	}

	HRESULT t_result;
	t_result = m_control->Run();
	if (t_result != S_OK && t_result != S_FALSE)
		return false;

	StartTimer();

	m_state = kOXTWin32DSPlayerRunning;

	return true;
}

//pause playback
bool OXTWin32DSPlayer::Pause(bool p_stop)
{
	if (m_mf != nil)
		return PauseMF(p_stop);

	if (m_control == nil)
		return false;

	HRESULT t_result;
	t_result = m_control->Pause();

	if (t_result == S_FALSE)
	{
		OAFilterState t_state;
		t_result = m_control->GetState(10, &t_state);
		while (t_result == VFW_S_STATE_INTERMEDIATE)
		{
			OXTscreen->wait(0.01, false, true);
			t_result = m_control->GetState(10, &t_state);
		}
	}

	if (t_result == E_FAIL)
		return false;

	StopTimer();

	if (p_stop)
		m_state = kOXTWin32DSPlayerStopped;
	else
		m_state = kOXTWin32DSPlayerPaused;

	return true;
}

// seek forward / backward n frames
bool OXTWin32DSPlayer::SeekRelative(int32_t p_amount)
{
	// OXT-Beyond: through Media Foundation, by the movie's frame length (a
	// 30th of a second when it does not say)
	if (m_mf != nil)
	{
		int64_t t_mf_position;
		if (!m_mf->GetPosition(t_mf_position))
			return false;
		int64_t t_mf_frame = m_frame_length > 0 ? (int64_t)m_frame_length : 333333;
		t_mf_position += (int64_t)p_amount * t_mf_frame;
		return m_mf->SetPosition(t_mf_position < 0 ? 0 : t_mf_position);
	}

	if (m_seeking == nil)
		return false;

	LONGLONG t_current_position;
	if (!SUCCEEDED(m_seeking->GetCurrentPosition(&t_current_position)))
		return false;

	if (!SUCCEEDED(m_seeking->ConvertTimeFormat(&t_current_position, &TIME_FORMAT_MEDIA_TIME, t_current_position, NULL)))
		return false;

	t_current_position += (p_amount * m_frame_length);

	if (!SUCCEEDED(m_seeking->ConvertTimeFormat(&t_current_position, NULL, t_current_position, &TIME_FORMAT_MEDIA_TIME)))
		return false;

	return SUCCEEDED(m_seeking->SetPositions(&t_current_position, AM_SEEKING_AbsolutePositioning, NULL, AM_SEEKING_NoPositioning));
}

////////////////////////////////////////////////////////////////////////////////

bool OXTWin32DSPlayer::GetNativeView(void *&r_view)
{
	if (m_video_window == nil)
		return false;

	r_view = m_video_window;
	return true;
}

bool OXTWin32DSPlayer::SetNativeParentView(void *p_view)
{
	if (m_video_window != nil)
		return true;

	HWND t_video_window = nil;
	if (!CreateVideoWindow(this, (HWND)p_view, t_video_window))
		return false;

	if (m_graph && !SetVideoWindow(t_video_window))
	{
		DestroyWindow(t_video_window);
		return false;
	}

	m_video_window = t_video_window;

	return true;
}

void OXTWin32DSPlayer::Realize()
{
	// STUB
}

void OXTWin32DSPlayer::Unrealize()
{
	// STUB
}

void OXTWin32DSPlayer::Start(double p_play_rate)
{
	if (!SetPlayRate(p_play_rate))
		return;

	Play();
}

void OXTWin32DSPlayer::Stop()
{
	Pause();
}

void OXTWin32DSPlayer::Step(int p_amount)
{
	SeekRelative(p_amount);
}

bool OXTWin32DSPlayer::IsPlaying()
{
	return m_state == kOXTWin32DSPlayerRunning;
}

void OXTWin32DSPlayer::CountTracks(uindex_t &r_track_count)
{
	// TODO - implement track switching support
	r_track_count = 0;
}

bool OXTWin32DSPlayer::FindTrackWithId(uint32_t p_id, uindex_t &r_index)
{
	// TODO - implement track switching support
	return false;
}

void OXTWin32DSPlayer::GetTrackProperty(uindex_t p_index, OXTPlatformPlayerTrackProperty p_property, OXTPlatformPropertyType p_type, void *r_value)
{
	// TODO - implement track switching support
}

void OXTWin32DSPlayer::SetTrackProperty(uindex_t p_index, OXTPlatformPlayerTrackProperty p_property, OXTPlatformPropertyType p_type, void *p_value)
{
	// TODO - implement track switching support
}

void OXTWin32DSPlayer::GetProperty(OXTPlatformPlayerProperty p_property, OXTPlatformPropertyType p_type, void *r_value)
{
	switch (p_property)
	{
	case kOXTPlatformPlayerPropertyDuration:
		{
			OXTAssert(p_type == kOXTPlatformPropertyTypePlayerDuration);
			OXTPlatformPlayerDuration t_duration;
			if (GetDuration(t_duration))
				*((OXTPlatformPlayerDuration*)r_value) = t_duration;
			break;
		}

	case kOXTPlatformPlayerPropertyTimescale:
		{
			OXTAssert(p_type == kOXTPlatformPropertyTypePlayerDuration);
			OXTPlatformPlayerDuration t_time_scale;
			if (GetTimeScale(t_time_scale))
				*((OXTPlatformPlayerDuration*)r_value) = t_time_scale;
			break;
		}

	case kOXTPlatformPlayerPropertyCurrentTime:
		{
			OXTAssert(p_type == kOXTPlatformPropertyTypePlayerDuration);
			OXTPlatformPlayerDuration t_position;
			if (GetCurrentPosition(t_position))
				*((OXTPlatformPlayerDuration*)r_value) = t_position;
			break;
		}

	case kOXTPlatformPlayerPropertyStartTime:
		{
			OXTAssert(p_type == kOXTPlatformPropertyTypePlayerDuration);
			OXTPlatformPlayerDuration t_position;
			if (GetStartPosition(t_position))
				*((OXTPlatformPlayerDuration*)r_value) = t_position;
			break;
		}

	case kOXTPlatformPlayerPropertyFinishTime:
		{
			OXTAssert(p_type == kOXTPlatformPropertyTypePlayerDuration);
			OXTPlatformPlayerDuration t_position;
			if (GetFinishPosition(t_position))
				*((OXTPlatformPlayerDuration*)r_value) = t_position;
			break;
		}

	case kOXTPlatformPlayerPropertyLoadedTime:
		{
			OXTAssert(p_type == kOXTPlatformPropertyTypePlayerDuration);
			OXTPlatformPlayerDuration t_position;
			if (GetLoadedPosition(t_position))
				*((OXTPlatformPlayerDuration*)r_value) = t_position;
			break;
		}

	case kOXTPlatformPlayerPropertyLoop:
		{
			OXTAssert(p_type == kOXTPlatformPropertyTypeBool);
			bool t_loop;
			if (GetLoop(t_loop))
				*((bool*)r_value) = t_loop;
			break;
		}

	case kOXTPlatformPlayerPropertyPlayRate:
		{
			OXTAssert(p_type == kOXTPlatformPropertyTypeDouble);
			double t_rate;
			if (GetPlayRate(t_rate))
				*((double*)r_value) = t_rate;
			break;
		}

	case kOXTPlatformPlayerPropertyMovieRect:
		{
			OXTAssert(p_type == kOXTPlatformPropertyTypeRectangle);
			uint32_t t_width, t_height;
			if (GetFormattedSize(t_width, t_height))
				*((OXTRectangle*)r_value) = OXTRectangleMake(0, 0, t_width, t_height);
			break;
		}

	case kOXTPlatformPlayerPropertyVolume:
		{
			OXTAssert(p_type == kOXTPlatformPropertyTypeUInt16);
			uint16_t t_volume;
			if (GetVolume(t_volume))
				*((uint16_t*)r_value) = t_volume;
			break;
		}

	case kOXTPlatformPlayerPropertyInvalidFilename:
		{
			OXTAssert(p_type == kOXTPlatformPropertyTypeBool);
			*((bool*)r_value) = !m_is_valid;
			break;
		}

	case kOXTPlatformPlayerPropertyOffscreen:
		{
			OXTAssert(p_type == kOXTPlatformPropertyTypeBool);
			bool t_offscreen;
			if (GetOffscreen(t_offscreen))
				*((bool*)r_value) = t_offscreen;
			break;
		}

	case kOXTPlatformPlayerPropertyMirrored:
		{
			OXTAssert(p_type == kOXTPlatformPropertyTypeBool);
			bool t_mirrored;
			if (GetMirrored(t_mirrored))
				*((bool*)r_value) = t_mirrored;
			break;
		}

	case kOXTPlatformPlayerPropertyOnlyPlaySelection:
		{
			OXTAssert(p_type == kOXTPlatformPropertyTypeBool);
			bool t_play_selection;
			if (GetPlaySelection(t_play_selection))
				*((bool*)r_value) = t_play_selection;
			break;
		}

	case kOXTPlatformPlayerPropertyMediaTypes:
		{
			OXTAssert(p_type == kOXTPlatformPropertyTypePlayerMediaTypes);
			OXTPlatformPlayerMediaTypes t_types;
			if (GetMediaTypes(t_types))
				*((OXTPlatformPlayerMediaTypes*)r_value) = t_types;
			break;
		}

	case kOXTPlatformPlayerPropertyURL:
		OXTLog("UNIMPLEMENTED");
		break;

	// Can safely ignore these
	case kOXTPlatformPlayerPropertyShowSelection:
		break;
	}
}

void OXTWin32DSPlayer::SetProperty(OXTPlatformPlayerProperty p_property, OXTPlatformPropertyType p_type, void *p_value)
{
	switch (p_property)
	{
	case kOXTPlatformPlayerPropertyURL:
	case kOXTPlatformPlayerPropertyFilename:
		{
			OXTAssert(p_type == kOXTPlatformPropertyTypeOXTString);
			OXTStringRef t_url = *((OXTStringRef*)p_value);
			SetUrl(t_url);

			break;
		}

	case kOXTPlatformPlayerPropertyCurrentTime:
		{
			OXTAssert(p_type == kOXTPlatformPropertyTypePlayerDuration);
			OXTPlatformPlayerDuration t_position = *((OXTPlatformPlayerDuration*)p_value);
			SetCurrentPosition(t_position);

			break;
		}

	case kOXTPlatformPlayerPropertyStartTime:
		{
			OXTAssert(p_type == kOXTPlatformPropertyTypePlayerDuration);
			OXTPlatformPlayerDuration t_start = *((OXTPlatformPlayerDuration*)p_value);
			SetStartPosition(t_start);

			break;
		}

	case kOXTPlatformPlayerPropertyFinishTime:
		{
			OXTAssert(p_type == kOXTPlatformPropertyTypePlayerDuration);
			OXTPlatformPlayerDuration t_finish = *((OXTPlatformPlayerDuration*)p_value);
			SetFinishPosition(t_finish);

			break;
		}

	case kOXTPlatformPlayerPropertyLoop:
		{
			OXTAssert(p_type == kOXTPlatformPropertyTypeBool);
			bool t_loop = *((bool*)p_value);
			SetLoop(t_loop);

			break;
		}

	case kOXTPlatformPlayerPropertyPlayRate:
		{
			OXTAssert(p_type == kOXTPlatformPropertyTypeDouble);
			double t_rate = *((double*)p_value);
			SetPlayRate(t_rate);

			break;
		}

	case kOXTPlatformPlayerPropertyVolume:
		{
			OXTAssert(p_type == kOXTPlatformPropertyTypeUInt16);
			uint16_t t_volume = *((uint16_t*)p_value);
			SetVolume(t_volume);

			break;
		}

	case kOXTPlatformPlayerPropertyOffscreen:
		{
			OXTAssert(p_type == kOXTPlatformPropertyTypeBool);
			bool t_offscreen = *((bool*)p_value);
			SetOffscreen(t_offscreen);

			break;
		}

	case kOXTPlatformPlayerPropertyMirrored:
		{
			OXTAssert(p_type == kOXTPlatformPropertyTypeBool);
			bool t_mirrored = *((bool*)p_value);
			SetMirrored(t_mirrored);

			break;
		}

	case kOXTPlatformPlayerPropertyOnlyPlaySelection:
		{
			OXTAssert(p_type == kOXTPlatformPropertyTypeBool);
			bool t_play_selection = *((bool*)p_value);
			SetPlaySelection(t_play_selection);

			break;
		}

	case kOXTPlatformPlayerPropertyMarkers:
		{
			OXTAssert(p_type == kOXTPlatformPropertyTypePlayerDurationArray);
			OXTPlatformPlayerDurationArray *t_markers;
			t_markers = (OXTPlatformPlayerDurationArray*)p_value;
			SetCallbackMarkers(*t_markers);

			break;
		}

	case kOXTPlatformPlayerPropertyScalefactor:
		OXTLog("UNIMPLEMENTED");
		break;

	// Can safely ignore these
	case kOXTPlatformPlayerPropertyShowSelection:
		break;
	}
}

////////////////////////////////////////////////////////////////////////////////

bool OXTWin32DSPlayer::LockBitmap(const OXTGIntegerSize &p_size, OXTImageBitmap*& r_bitmap)
{
	// TODO implement offscreen rendering
	return false;
}

void OXTWin32DSPlayer::UnlockBitmap(OXTImageBitmap *bitmap)
{
	// TODO implement offscreen rendering
}

////////////////////////////////////////////////////////////////////////////////

OXTWin32DSPlayer *OXTWin32DSPlayerCreate()
{
	OXTWin32DSPlayer *t_player;
	t_player = new (nothrow) OXTWin32DSPlayer();

	if (t_player == nil)
		return nil;

	if (!t_player->Initialize())
	{
		delete t_player;
		return nil;
	}

	return t_player;
}

////////////////////////////////////////////////////////////////////////////////
