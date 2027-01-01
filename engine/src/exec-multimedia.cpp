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

#include "globals.h"
#include "scriptresult.h"
#include "scriptcontexts.h"
#include "currentstacks.h"
#include "templateobjects.h"
#include "player.h"
#include "osspec.h"
#include "uidc.h"
#include "util.h"
#include "aclip.h"
#include "variable.h"

#include "exec.h"
#include "multimedia-settings.h"
#include "stack.h"
#include "card.h"

#include "vclip.h"

#include "platform.h"
#include "hcnotes.h"
#include "nomemory.h"

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: the settings of QuickTime that the engine only keeps, for the
// stacks that set and read them. They are made as the engine starts, and the
// thread that runs scripts is the only one that uses them.
struct OXTMultimediaSettings
{
	intenum_t record_format = 0;
	// Each names a codec or a device of QuickTime's, by four characters
	char record_compression[5] = "raw ";
	char record_input[5] = "dflt";
	// 8 or 16 bits, 1 or 2 channels, and thousands of samples a second
	uint2 sample_size = 8;
	uint2 channels = 1;
	real8 rate = 22.050;

	bool dont_use_effects = true;
	uint4 idle_rate = 50;
};

static OXTMultimediaSettings s_settings;

void OXTMultimediaInitialize(void)
{
	s_settings = OXTMultimediaSettings();
	OXTMultimediaChangeDontUseQT(true);
}

////////////////////////////////////////////////////////////////////////////////

struct OXTMultimediaRecordFormat
{
    intenum_t format;
};

static void OXTMultimediaRecordFormatParse(OXTExecContext& ctxt, OXTStringRef p_input, OXTMultimediaRecordFormat& r_format)
{
    extern intenum_t OXTQTGetRecordFormatId(OXTStringRef);
    r_format.format = OXTQTGetRecordFormatId(p_input);
}

static void OXTMultimediaRecordFormatFormat(OXTExecContext& ctxt, const OXTMultimediaRecordFormat& p_format, OXTStringRef& r_output)
{
    extern OXTStringRef OXTQTGetRecordFormatLabel(intenum_t);
    r_output = OXTValueRetain(OXTQTGetRecordFormatLabel(p_format.format));
}

static void OXTMultimediaRecordFormatFree(OXTExecContext& ctxt, OXTMultimediaRecordFormat& p_format)
{
}

static OXTExecCustomTypeInfo _kOXTMultimediaRecordFormatTypeInfo =
{
    "Multimedia.RecordFormat",
    sizeof(OXTMultimediaRecordFormat),
    (void *)OXTMultimediaRecordFormatParse,
    (void *)OXTMultimediaRecordFormatFormat,
    (void *)OXTMultimediaRecordFormatFree,
};

OXTExecCustomTypeInfo *kOXTMultimediaRecordFormatTypeInfo = &_kOXTMultimediaRecordFormatTypeInfo;

////////////////////////////////////////////////////////////////////////////////

void OXTMultimediaEvalQTVersion(OXTExecContext& ctxt, OXTStringRef& r_string)
{
    if (!OXTTemplatesGetPlayer()->getversion(r_string))
        ctxt.Throw();
}

// SN-2014-06-25: [[ PlatformPlayer ]] Refactoring functions from quicktime.cpp
void OXTMultimediaEvalQTEffects(OXTExecContext& ctxt, OXTStringRef& r_result)
{
    extern void OXTQTEffectsList(OXTStringRef &r_string);
    OXTQTEffectsList(r_result);
}

////////////////////////////////////////////////////////////////////////////////

// SN-2014-06-25: [[ PlatformPlayer ]] Now calling the function from quicktime.cpp
void OXTMultimediaEvalRecordCompressionTypes(OXTExecContext& ctxt, OXTStringRef& r_string)
{
    extern void OXTQTGetRecordCompressionList(OXTStringRef &r_string);
    OXTQTGetRecordCompressionList(r_string);
}

void OXTMultimediaEvalRecordFormats(OXTExecContext& ctxt, OXTStringRef& r_string)
{
    extern bool OXTQTGetRecordFormatList(OXTStringRef &r_string);
    if (OXTQTGetRecordFormatList(r_string))
        return;
    ctxt . Throw();
}

// SN-2014-06-25: [[ PlatformPlayer ]] Now calling the function from quicktime.cpp
void OXTMultimediaEvalRecordLoudness(OXTExecContext& ctxt, integer_t& r_loudness)
{
	extern void OXTQTGetRecordLoudness(integer_t &r_loudness);
    OXTQTGetRecordLoudness(r_loudness);
}

////////////////////////////////////////////////////////////////////////////////

void OXTMultimediaEvalMovie(OXTExecContext& ctxt, OXTStringRef& r_string)
{
#ifdef X11
	IO_cleanprocesses();
#else

	real8 ctime = OXTS_time();
	real8 etime = ctime;
	OXTscreen->handlepending(ctime, etime, True);
#endif

	OXTAutoListRef t_list;
	bool t_playing = false;
	bool t_success = true;
	if (OXTPlayer::getplayers() != nil)
	{
		t_success = OXTListCreateMutable('\n', &t_list);

		OXTPlayerHandle t_player(OXTPlayer::getplayers());
		while (t_success && t_player.IsValid())
		{
			if (t_player->isdisposable())
			{
				OXTAutoValueRef t_string;
				t_success = t_player->names(P_NAME, &t_string) && OXTListAppend(*t_list, *t_string);
				t_playing = true;
			}
			t_player = t_player->getnextplayer();
		}
	}
	if (t_success)
	{
		if (t_playing)
			t_success = OXTListCopyAsString(*t_list, r_string);
		else
			t_success = OXTStringCopy(OXTNameGetString(OXTN_done), r_string);
	}
	if (t_success)
		return;

	ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTMultimediaEvalOXTISendString(OXTExecContext& ctxt, OXTStringRef p_command, OXTStringRef& r_result)
{
	OXTAutoStringRef t_result;
	bool t_error;
    t_error = false;
	if (OXTS_mcisendstring(p_command, &t_result, t_error))
	{
		if (!t_error)
		{
			r_result = OXTValueRetain(*t_result);
			ctxt.SetTheResultToEmpty();
		}
		else
		{
			r_result = OXTValueRetain(kOXTEmptyString);
			ctxt.SetTheResultToValue(*t_result);
		}

		return;
	}

	ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTMultimediaEvalSound(OXTExecContext& ctxt, OXTStringRef& r_sound)
{
#ifdef _MOBILE
	extern void OXTSystemGetPlayingSound(OXTStringRef &r_sound);
	OXTStringRef t_sound;
	OXTSystemGetPlayingSound(t_sound);
	if (OXTStringIsEmpty(t_sound))
	{
		OXTValueAssign(t_sound, OXTSTR("done"));
	}
	r_sound = t_sound;
	return;
#else
	// (One that has ended is stopped then)
	OXTU_play();
    OXTAudioClip *t_playing;
    t_playing = OXTAudioClip::getplaying();
    if (t_playing != nil)
	{
		t_playing -> getstringprop(ctxt, 0, P_NAME, False, r_sound);
		return;
	}
	else
	{
		r_sound = OXTValueRetain(OXTSTR("done"));
		return;
	}
#endif
}

////////////////////////////////////////////////////////////////////////////////

void OXTMultimediaExecStartPlayer(OXTExecContext& ctxt, OXTPlayer *p_target)
{
	p_target->playstart(kOXTEmptyString);
}

////////////////////////////////////////////////////////////////////////////////

void OXTMultimediaExecStopPlaying(OXTExecContext& ctxt)
{
	OXTU_play_stop();
}

void OXTMultimediaExecStopPlayingObject(OXTExecContext& ctxt, OXTObject *p_object)
{
	if (p_object->gettype() == CT_PLAYER)
	{
		OXTPlayer *player = (OXTPlayer *)p_object;
		if (player->isdisposable())
			player->playstop();
		else
			player->playpause(True);
	}
	else
		OXTU_play_stop();
}

// SN-2014-06-25 [[ PlatformPlayer ]] Now calling the function from quicktime.cpp
void OXTMultimediaExecStopRecording(OXTExecContext& ctxt)
{
    extern void OXTQTStopRecording(void);
    OXTQTStopRecording();
}

////////////////////////////////////////////////////////////////////////////////

// SN-2014-06-25: [[ PlatformPlayer ]] Now calling the function from quicktime.cpp
void OXTMultimediaExecRecord(OXTExecContext& ctxt, OXTStringRef p_filename)
{
	if (!ctxt . EnsurePrivacyIsAllowed())
		return;

	// (No system has a recorder any more, so what it says needs no whole path)
	extern void OXTQTRecordSound(OXTStringRef soundfile);
	OXTQTRecordSound(p_filename);
}

void OXTMultimediaExecRecordPause(OXTExecContext& ctxt)
{
    extern void OXTQTRecordPause(void);
    OXTQTRecordPause();
}

void OXTMultimediaExecRecordResume(OXTExecContext& ctxt)
{
    extern void OXTQTRecordResume(void);
    OXTQTRecordResume();
}

////////////////////////////////////////////////////////////////////////////////

// SN-2014-06-25: [[ PlatformPlayer ]] Now calling the function from quicktime.cpp
void OXTMultimediaExecAnswerEffect(OXTExecContext &ctxt)
{
    OXTScriptResultClear();
    extern Boolean OXTQTEffectsDialog(OXTStringRef &r_data);
    
    OXTAutoStringRef t_value;    
    if (OXTQTEffectsDialog(&t_value))
        ctxt . SetItToValue(*t_value);
}

// SN-2014-06-25: [[ PlatformPlayer ]] Now calling the function from quicktime.cpp
void OXTMultimediaExecAnswerRecord(OXTExecContext &ctxt)
{
    OXTScriptResultClear();

    extern void OXTQTRecordDialog();
    OXTQTRecordDialog();
}

////////////////////////////////////////////////////////////////////////////////

static OXTPlayer* OXTMultimediaExecGetClip(OXTExecContext& ctxt, OXTStringRef p_clip, int p_chunk_type)
{
	IO_cleanprocesses();
	// Lookup the name we are searching for. If it doesn't exist, then no object can
	// have it as a name.
	if (p_chunk_type == CT_EXPRESSION)
	{
        // AL-2014-05-27: [[ Bug 12517 ]] OXTNameLookup does not increase the ref count
        OXTNameRef t_name = OXTNameLookupCaseless(p_clip);
        if (t_name == nullptr)
            return nullptr;
		return OXTPlayer::FindPlayerByName(t_name);
	}
	
    if (p_chunk_type == CT_ID)
	{
        uint4 t_id;
        if (!OXTU_stoui4(p_clip, t_id))
        {
        	ctxt . LegacyThrow(EE_PLAY_BADCLIP);
            return nullptr;
        }

        return OXTPlayer::FindPlayerById(t_id);
	}

    OXTUnreachableReturn(nullptr);
}

void OXTMultimediaExecLoadVideoClip(OXTExecContext& ctxt, OXTStack *p_target, int p_chunk_type, OXTStringRef p_filename, bool p_looping, OXTPoint *p_at, OXTStringRef p_options, bool p_prepare)
{
	OXTAutoStringRef t_video_name;
	OXTAutoStringRef t_temp;
	Boolean tmpfile = False;
	OXTVideoClip *vcptr;
	OXTPlayer *tptr;
	real8 scale;
	Boolean dontrefresh;
	OXTStack *sptr;

	sptr = p_target != nil ? p_target : OXTDefaultStackGet();

	OXTNewAutoNameRef t_filename;
	if (!OXTNameCreate(p_filename, &t_filename))
	{
		ctxt . Throw();
		return;
	}
	if ((vcptr = (OXTVideoClip *)(sptr->getAV((Chunk_term)p_chunk_type, p_filename, CT_VIDEO_CLIP))) == NULL &&
		(vcptr = (OXTVideoClip *)(sptr->getobjname(CT_VIDEO_CLIP, *t_filename))) == NULL)
	{
		OXTAutoValueRef t_file;
		bool t_url = true;
		if (OXTStringGetLength(p_filename) < 4096)
		{
			if (!OXTStringCopy(p_filename, &t_video_name))
			{
				ctxt . Throw();
				return;
			}
			if (!OXTS_exists(p_filename, True))
			{
				OXTU_geturl(ctxt, p_filename, &t_file);
				if (ctxt . HasError())
					return;
				if (!t_file . IsSet() || OXTValueIsEmpty(*t_file))
				{
					ctxt . SetTheResultToStaticCString("no data in videoClip");
					return;
				}
			}
			else
            {
                // AL-2014-05-27: [[ Bug 12517 ]] Set t_temp if this isn't a url
				t_url = false;
                t_temp = p_filename;
            }
		}
		else
            t_file = p_filename;
		if (t_url)
		{
			IO_handle t_stream;
			
			if (!OXTS_tmpnam(&t_temp) ||
			    (t_stream = OXTS_open(*t_temp, kOXTOpenFileModeWrite, False, False, 0)) == NULL)
			{
				ctxt . SetTheResultToStaticCString("error opening temp file");
				return;
			}
			// Write the downloaded (or passed) clip data to the temp file as
			// raw bytes, so the player can open it.
			IO_stat stat = IO_ERROR;
			OXTAutoDataRef t_data;
			if (ctxt . ConvertToData(*t_file, &t_data))
				stat = IO_write(OXTDataGetBytePtr(*t_data), 1, OXTDataGetLength(*t_data), t_stream);
			OXTS_close(t_stream);
			if (stat != IO_NORMAL)
			{
				OXTS_unlink(*t_temp);
				ctxt . SetTheResultToStaticCString("error writing videoClip");
				return;
			}
			tmpfile = True;
		}
		scale = OXTTemplatesGetVideoClip()->getscale();
		dontrefresh = OXTTemplatesGetVideoClip()->getflag(F_DONT_REFRESH);
	}
	else
	{
		t_video_name = OXTNameGetString(vcptr->getname());
		// (A clip with nothing in it has no file to give, and the player has none to play then.
		// That is no error.)
		OXTOrTellIfNoMemory(vcptr->getfile(&t_temp));
		scale = vcptr->getscale();
		dontrefresh = vcptr->getflag(F_DONT_REFRESH);
		tmpfile = True;
	}
	tptr = (OXTPlayer *)OXTTemplatesGetPlayer()->clone(False, OP_NONE, false);
    tptr -> setboolprop(ctxt, 0, P_SHOW_BORDER, False, false);
	tptr->setfilename(*t_video_name, *t_temp, tmpfile);
	tptr->open();
	if (p_prepare)
		tptr->setflag(False, F_VISIBLE);
	OXTRectangle trect = tptr->getrect();
	
	if (p_at != nil)
	{
		trect.x = p_at->x;
		trect.y = p_at->y;
	}
	else
	{
		OXTRectangle crect = tptr->getcard()->getrect();
		trect.x = crect.width >> 1;
		trect.y = crect.height >> 1;
	}
	trect.width = trect.height = 1;
	tptr->setrect(trect);
	tptr->setscale(scale);
	tptr->setflag(dontrefresh, F_DONT_REFRESH);
	if (p_looping)
		tptr->setflag(True, F_LOOPING);
	if ((p_prepare && !tptr->prepare(p_options == nil ? kOXTEmptyString : p_options)) ||
	    (!p_prepare && !tptr->playstart(p_options == nil ? kOXTEmptyString : p_options)))
	{
		if (tptr->isdisposable())
			delete tptr;
	}
}

void OXTMultimediaExecPrepareVideoClip(OXTExecContext& ctxt, OXTStack *p_target, int p_chunk_type, OXTStringRef p_clip, bool p_looping, OXTPoint *p_at, OXTStringRef p_options)
{
	OXTMultimediaExecLoadVideoClip(ctxt, p_target, p_chunk_type, p_clip, p_looping, p_at, p_options, true);
}

void OXTMultimediaExecPlayAudioClip(OXTExecContext& ctxt, OXTStack *p_target, int p_chunk_type, OXTStringRef p_clip, bool p_looping, OXTStringRef p_notes, double p_tempo)
{
	// (The script that hears that the clip before has stopped may delete the
	// stack, and its clips with it)
	OXTStackHandle t_target;
	t_target = p_target;
	
    // AL-2014-09-12: [[ Bug 13428 ]] Missed an OXTU_play_stop() in the refactoring
    OXTU_play_stop();
    
	OXTStack *sptr;
	if (p_target == nil)
		sptr = OXTDefaultStackGet();
	else
		sptr = t_target . IsValid() ? t_target . Get() : nil;

	if (!OXTTemplatesGetAudioClip()->issupported())
	{
#ifdef _MOBILE
		extern bool OXTSystemPlaySound(OXTStringRef p_string, bool p_looping);
		if (!OXTSystemPlaySound(p_clip, p_looping))
		OXTScriptResultSet("no sound support");
#endif
		return;
	}
	
	OXTNewAutoNameRef t_clipname;
	if (!OXTNameCreate(p_clip, &t_clipname))
	{
		ctxt . Throw();
		return;
	}
	OXTAudioClip *t_clip = nil;
	if (sptr != nil)
	{
		t_clip = OXTObjectCast<OXTAudioClip>(sptr->getAV((Chunk_term)p_chunk_type, p_clip, CT_AUDIO_CLIP));
		if (t_clip == nil)
			t_clip = OXTObjectCast<OXTAudioClip>(sptr->getobjname(CT_AUDIO_CLIP, *t_clipname));
	}
	OXTAudioClip::setplaying(t_clip);
	if (t_clip == nil)
	{
		IO_handle stream;
		// (What comes from a URL is read where it is, so it stays until then)
		OXTAutoDataRef t_data;
		
		if (!OXTS_exists(p_clip, True)
		        || (stream = OXTS_open(p_clip, kOXTOpenFileModeRead, True, False, 0)) == NULL)
		{
			OXTAutoValueRef t_url;
			OXTU_geturl(ctxt, p_clip, &t_url);
			if (ctxt . HasError())
				return;
			if (!t_url . IsSet() || OXTValueIsEmpty(*t_url))
			{
				ctxt . SetTheResultToStaticCString("no data in audioClip");
				return;
			}
			if (!ctxt . ConvertToData(*t_url, &t_data))
			{
				ctxt . Throw();
				return;
			}
            stream = OXTS_fakeopen(OXTDataGetBytePtr(*t_data), OXTDataGetLength(*t_data));
		}
		t_clip = new (nothrow) OXTAudioClip;
		OXTMust(t_clip != nil);
		OXTAudioClip::setplaying(t_clip);
		t_clip->setdisposable();
		if (!t_clip->import(p_clip, stream))
		{
			OXTS_close(stream);
			OXTScriptResultSet("error reading audioClip");
			// (which stops it)
			delete t_clip;
			ctxt . Throw();
			return;
		}
		OXTS_close(stream);
	}
	// HyperCard's notes: the clip, taken to sound middle C, pitched for each
	// note, as a clip of its own that goes when it has played
	if (p_notes != nil && !OXTStringIsEmpty(p_notes))
	{
		OXTAutoStringRefAsCString t_notes;
		OXTAutoArray<int16_t> t_source;
		OXTAutoPointer<int16_t[]> t_melody;
		uint32_t t_rate, t_length = 0;
		OXTAutoPointer<OXTAudioClip> t_notes_clip;
		if (t_notes . Lock(p_notes) &&
		    t_clip -> getmono16(t_source, t_rate) &&
		    OXTHcRenderNotes(t_source . Ptr(), t_source . Size(), t_rate, *t_notes, p_tempo, &t_melody, t_length))
			t_notes_clip = new (nothrow) OXTAudioClip;
		if (t_notes_clip && t_notes_clip -> setmono16(*t_melody, t_length, t_rate))
		{
			t_notes_clip -> setname(t_clip -> getname());
			t_notes_clip -> setloudness(t_clip -> getloudness());
			t_notes_clip -> setdisposable();
			if (t_clip -> isdisposable())
				delete t_clip;
			t_clip = t_notes_clip . Release();
			OXTAudioClip::setplaying(t_clip);
		}
		else if (OXTMemoryHasFailed() || (!t_melody && t_length != 0))
			// (The clip sounds as it is)
			OXTNoMemoryTellScript();
	}
	t_clip->setlooping(p_looping);
	OXTU_play();
	// (It has gone already if there is nothing to play it on)
	if (OXTAudioClip::getplaying() != nil)
		OXTscreen->addtimer(OXTAudioClip::getplaying(), OXTM_internal, PLAY_RATE);
}

void OXTMultimediaExecPlayOperation(OXTExecContext& ctxt, OXTPlayer *p_player, int p_operation)
{
	if (p_player != nil)
	{	
		// PM-2015-07-10: [[ Bug 15472 ]] Preserve the visible/invisible state of the player
		switch (p_operation)
		{
		case PP_FORWARD:
			p_player->playstepforward();
			break;
		case PP_BACK:
			p_player->playstepback();
			break;
		case PP_PAUSE:
			p_player->playpause(True);
			break;
		case PP_RESUME:
		case PP_UNDEFINED:
			if (!p_player->playpause(False))
				p_player->playstop();
			break;
		case PP_STOP:
			if (p_player->isdisposable())
				p_player->playstop();
			else
				p_player->playpause(True);
			break;
		default:
			break;
		}
	}
	else
		ctxt . SetTheResultToStaticCString("videoClip is not playing");
}

void OXTMultimediaExecPlayVideoClip(OXTExecContext& ctxt, OXTStack *p_target, int p_chunk_type, OXTStringRef p_clip, bool p_looping, OXTPoint *p_at, OXTStringRef p_options)
{
#ifdef _MOBILE
	// PM-2015-09-22: [[ Bug 15969 ]] Playing a video on iOS crashes when touching the screen
	OXTScriptCaller t_caller(ctxt);
	
	extern bool OXTSystemPlayVideo(OXTStringRef p_video);
	if (!OXTSystemPlayVideo(p_clip))
		OXTScriptResultSet("no video support");
	
	return;
#endif

	OXTPlayer *tptr = OXTMultimediaExecGetClip(ctxt, p_clip, p_chunk_type);
	
	if (ctxt . HasError())
		return;
	
	if (tptr != nil)
		OXTMultimediaExecPlayOperation(ctxt, tptr, PP_UNDEFINED);
	else
		OXTMultimediaExecLoadVideoClip(ctxt, p_target, p_chunk_type, p_clip, p_looping, p_at, p_options, false);
}

void OXTMultimediaExecPlayPlayerOperation(OXTExecContext& ctxt, OXTStack *p_target, int p_chunk_type, OXTStringRef p_player, int p_player_chunk_type, int p_operation)
{
	IO_cleanprocesses();
	OXTStack *t_stack = p_target == nil ? OXTDefaultStackGet() : p_target;
	OXTPlayer *tptr = (OXTPlayer *)t_stack->getcard()->getchild((Chunk_term)p_chunk_type, p_player, CT_PLAYER, (Chunk_term)p_player_chunk_type);
	OXTMultimediaExecPlayOperation(ctxt, tptr, p_operation);
}

void OXTMultimediaExecPlayVideoOperation(OXTExecContext& ctxt, OXTStack *p_target, int p_chunk_type, OXTStringRef p_clip, int p_operation)
{
#ifdef _MOBILE
		extern bool OXTSystemStopVideo();
		if (!OXTSystemStopVideo())
			OXTScriptResultSet("no video support");
		return;
#endif
	OXTPlayer *tptr = OXTMultimediaExecGetClip(ctxt, p_clip, p_chunk_type);
	
	if (ctxt . HasError())
		return;
	
	OXTMultimediaExecPlayOperation(ctxt, tptr, p_operation);
}

void OXTMultimediaExecPlayLastVideoOperation(OXTExecContext& ctxt, int p_operation)
{
	OXTMultimediaExecPlayOperation(ctxt, OXTPlayer::getplayers(), p_operation);
}

////////////////////////////////////////////////////////////////////////////////

void OXTMultimediaGetRecordFormat(OXTExecContext& ctxt, OXTMultimediaRecordFormat& r_value)
{
    r_value.format = s_settings . record_format;
}

void OXTMultimediaSetRecordFormat(OXTExecContext& ctxt, const OXTMultimediaRecordFormat& p_value)
{
    s_settings . record_format = p_value.format;
}

// Keep the first four characters of a text. OXT-Beyond: a shorter one, which
// LiveCode 6 refused, is filled up with zeros. Four bytes were copied whatever
// its length, so what lay behind it in memory became part of it.
static void set_record_code(OXTExecContext& ctxt, OXTStringRef p_value, char (&r_code)[5])
{
    OXTAutoMallocPointer<char> t_value;
    if (!OXTStringConvertToCString(p_value, &t_value))
    {
        ctxt . Throw();
        return;
    }
    strncpy(r_code, *t_value, 4);
}

void OXTMultimediaGetRecordCompression(OXTExecContext& ctxt, OXTStringRef& r_value)
{
	if (OXTStringCreateWithNativeChars((const char_t*)s_settings . record_compression, 4, r_value))
		return;

	ctxt . Throw();
}

void OXTMultimediaSetRecordCompression(OXTExecContext& ctxt, OXTStringRef p_value)
{
    set_record_code(ctxt, p_value, s_settings . record_compression);
}

void OXTMultimediaGetRecordInput(OXTExecContext& ctxt, OXTStringRef& r_value)
{
	if (OXTStringCreateWithNativeChars((const char_t*)s_settings . record_input, 4, r_value))
		return;

	ctxt . Throw();
}

void OXTMultimediaSetRecordInput(OXTExecContext& ctxt, OXTStringRef p_value)
{
    set_record_code(ctxt, p_value, s_settings . record_input);
}

void OXTMultimediaGetRecordSampleSize(OXTExecContext& ctxt, uinteger_t& r_value)
{
	r_value = s_settings . sample_size;
}

void OXTMultimediaSetRecordSampleSize(OXTExecContext& ctxt, uinteger_t p_value)
{
	s_settings . sample_size = (p_value <= 8) ? 8 : 16;
}

void OXTMultimediaGetRecordChannels(OXTExecContext& ctxt, uinteger_t& r_value)
{
	r_value = s_settings . channels;
}

void OXTMultimediaSetRecordChannels(OXTExecContext& ctxt, uinteger_t p_value)
{
	s_settings . channels = (p_value <= 1) ? 1 : 2;
}

void OXTMultimediaGetRecordRate(OXTExecContext& ctxt, double& r_value)
{
	r_value = s_settings . rate;
}

void OXTMultimediaSetRecordRate(OXTExecContext& ctxt, double p_value)
{
	if (p_value <= (8.000 + 11.025) / 2.0)
		s_settings . rate = 8.000;
	else
		if (p_value <= (11.025 + 11.127) / 2.0)
			s_settings . rate = 11.025;
		else
			
			if (p_value <= (11.127 + 22.050) / 2.0)
				s_settings . rate = 12.000;
			else
				if (p_value <= (22.050 + 22.255) / 2.0)
					s_settings . rate = 22.050;
				else
					if (p_value <= (22.255 + 32.000) / 2.0)
						s_settings . rate = 24.000;
					else
						if (p_value <= (32.000 + 44.100) / 2.0)
							s_settings . rate = 32.000;
						else
							if (p_value <= (44.100 + 48.000) / 2.0)
								s_settings . rate = 44.100;
							else
								s_settings . rate = 48.000;
}

////////////////////////////////////////////////////////////////////////////////

void OXTMultimediaGetPlayDestination(OXTExecContext& ctxt, intenum_t& r_dest)
{
	OXTTemplatesGetAudioClip() -> GetPlayDestination(ctxt, r_dest);
}

void OXTMultimediaSetPlayDestination(OXTExecContext& ctxt, intenum_t p_dest)
{
	OXTTemplatesGetAudioClip() -> SetPlayDestination(ctxt, p_dest);
}

void OXTMultimediaGetPlayLoudness(OXTExecContext& ctxt, uinteger_t& r_loudness)
{
    // AL-2014-08-12: [[ Bug 13161 ]] Get the global playLoudness rather than templateAudioClip playLoudness
    uint2 t_loudness = 0;
    extern bool OXTSystemGetPlayLoudness(uint2& r_loudness);
#ifdef _MOBILE
    if (OXTSystemGetPlayLoudness(t_loudness))
#else
        if (false)
#endif
            ;
        else
            t_loudness = OXTS_getplayloudness();
    
    r_loudness = t_loudness;
}

void OXTMultimediaSetPlayLoudness(OXTExecContext& ctxt, uinteger_t p_loudness)
{
    // AL-2014-08-12: [[ Bug 13161 ]] Setting templateAudioClip playLoudness shouldn't set the global playLoudness
    p_loudness = OXTU_max(OXTU_min((uint16_t)p_loudness, 100), 0);
        
    extern bool OXTSystemSetPlayLoudness(uint2 loudness);
#ifdef _MOBILE
    if (OXTSystemSetPlayLoudness(p_loudness))
        return;
#endif
    
    OXTPlayer::SetPlayersVolume(p_loudness);
    
    OXTS_setplayloudness(p_loudness);

	OXTTemplatesGetAudioClip() -> SetPlayLoudness(ctxt, p_loudness);
}

////////////////////////////////////////////////////////////////////////////////

void OXTMultimediaGetQtIdleRate(OXTExecContext& ctxt, uinteger_t& r_value)
{
	r_value = s_settings . idle_rate;
}

void OXTMultimediaSetQtIdleRate(OXTExecContext& ctxt, uinteger_t p_value)
{
	s_settings . idle_rate = OXTU_max(p_value, (uint4)1);
}

void OXTMultimediaGetDontUseQt(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTMultimediaDontUseQT();
}

void OXTMultimediaSetDontUseQt(OXTExecContext& ctxt, bool p_value)
{
	OXTMultimediaChangeDontUseQT(p_value);
}

void OXTMultimediaGetDontUseQtEffects(OXTExecContext& ctxt, bool& r_value)
{
	r_value = s_settings . dont_use_effects;
}

void OXTMultimediaSetDontUseQtEffects(OXTExecContext& ctxt, bool p_value)
{
	s_settings . dont_use_effects = p_value;
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: only the QuickTime of a 32-bit Mac ever made this true
void OXTMultimediaGetRecording(OXTExecContext& ctxt, bool& r_value)
{
	r_value = false;
}

// SN-2014-06-25: [[ PlatformPlayer ]] Refactoring functions from quicktime.cpp
void OXTMultimediaSetRecording(OXTExecContext& ctxt, bool p_value)
{
	if (!p_value)
    {
        extern void OXTQTStopRecording(void);
        OXTQTStopRecording();
    }
}
