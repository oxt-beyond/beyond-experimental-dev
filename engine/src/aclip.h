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

#ifndef	AUDIOCLIP_H
#define	AUDIOCLIP_H

#include "object.h"

class MCClipSound;

// (As aclipexport.h's MCAudioSampleFormat)
enum Audio_format {
    AF_SLINEAR,
    AF_MULAW,
    AF_ULINEAR
};

// How often the engine looks after the clip that plays, in milliseconds
#define PLAY_RATE 250

typedef MCObjectProxy<MCAudioClip>::Handle MCAudioClipHandle;

class MCAudioClip : public MCObject, public MCMixinObjectHandle<MCAudioClip>
{
public:
    
    enum { kObjectType = CT_AUDIO_CLIP };
    using MCMixinObjectHandle<MCAudioClip>::GetHandle;
    
private:
    
	friend class MCHcsnd;
	uint4 size;
	int1 *samples;
	uint2 format;
	uint2 nchannels;
	uint2 swidth;
	uint2 rate;
	Boolean disposable;
	uint2 loudness;
	// What getplaying() and getmessagestack() give
	static MCAudioClipHandle playingclip;
	static MCObjectProxy<MCStack>::Handle messagestack;
	static Boolean supported;
	static Boolean looping;
	// What plays the clip, from play() to stop()
	static MCClipSound *playingsound;
	
	static MCPropertyInfo kProperties[];
	static MCObjectPropertyTable kPropertyTable;
public:
	MCAudioClip();
	MCAudioClip(const MCAudioClip &cref);
	// virtual functions from MCObject
	virtual ~MCAudioClip();
	virtual Chunk_term gettype() const;
	virtual const char *gettypestring();

	virtual const MCObjectPropertyTable *getpropertytable(void) const { return &kPropertyTable; }
    
    virtual bool visit_self(MCObjectVisitor *p_visitor);
    
	virtual void timer(MCNameRef mptr, MCParameter *params);

	virtual Boolean del(bool p_check_flag);
	virtual void paste(void);

	// MCAudioClip functions
	uint2 getloudness()
	{
		return loudness;
	}
	void setloudness(uint2 p_loudness)
	{
		loudness = p_loudness;
	}
	void init();
	Exec_stat set(char *d);
	Boolean isdisposable();
	Boolean issupported();
	void setdisposable();
	void setlooping(Boolean loop);
	// OXT-Beyond: the clip's first channel as 16-bit samples (r_samples
	// freed with delete[]), and samples given back the same way, kept as
	// 16-bit big-endian mono, as the HyperCard importer keeps its sounds
	// (hcnotes.h's HyperCard instruments and notes)
	bool getmono16(int16_t *&r_samples, uint32_t &r_count, uint32_t &r_rate);
	void setmono16(const int16_t *p_samples, uint32_t p_count, uint32_t p_rate);
	// OXT-Beyond: the clip as a sound file of p_container (aclipexport.h's
	// MCAudioFileContainer), with its header, in r_file (freed with free()):
	// `export audioClip "x" to file "x.wav"`. The clip is left as it is.
	bool exportfile(int p_container, uint8_t *&r_file, size_t &r_file_size);
	Boolean import(MCStringRef fname, IO_handle stream);
	Boolean play();
    void stop(Boolean abort);
	// What there is of the clip that plays, or nil
	static MCClipSound *getplayingsound(void) { return playingsound; }
	// Its sound says that it has ended: that is looked at soon
	static void lookagain(void);

    IO_stat save(IO_handle stream, uint4 p_part, bool p_force_ext, uint32_t p_version);
    IO_stat extendedsave(MCObjectOutputStream& p_stream, uint4 p_part, uint32_t p_version);
	IO_stat load(IO_handle stream, uint32_t version);
	IO_stat extendedload(MCObjectInputStream& p_stream, uint32_t version, uint4 p_length);

	// The clip that plays, or nil: there is one at most. In every message that is sent, a
	// script can stop it, play another one or delete it.
	static MCAudioClip *getplaying(void);
	static void setplaying(MCAudioClip *clip);

	// The stack that hears when it has stopped (playStopped), or nil until it plays: the
	// default stack of when it began or, once that has been closed, the one of when the
	// engine next looked after the clip.
	static MCStack *getmessagestack(void);
	static void setmessagestack(MCStack *newstack);

	// At the start none plays
	static void initializeplaying(void);

	MCAudioClip *next()
	{
		return (MCAudioClip *)MCDLlist::next();
	}
	MCAudioClip *prev()
	{
		return (MCAudioClip *)MCDLlist::prev();
	}
	void totop(MCAudioClip *&list)
	{
		MCDLlist::totop((MCDLlist *&)list);
	}
	void insertto(MCAudioClip *&list)
	{
		MCDLlist::insertto((MCDLlist *&)list);
	}
	void appendto(MCAudioClip *&list)
	{
		MCDLlist::appendto((MCDLlist *&)list);
	}
	void append(MCAudioClip *node)
	{
		MCDLlist::append((MCDLlist *)node);
	}
	void splitat(MCAudioClip *node)
	{
		MCDLlist::splitat((MCDLlist *)node);
	}
	MCAudioClip *remove(MCAudioClip *&list)
	{
		return (MCAudioClip *)MCDLlist::remove((MCDLlist *&)list);
	}

	////////// PROPERTY ACCESSORS

	void GetPlayDestination(MCExecContext& ctxt, intenum_t& r_dest);
	void SetPlayDestination(MCExecContext& ctxt, intenum_t p_dest);
	void GetPlayLoudness(MCExecContext& ctxt, integer_t& r_value);
	void SetPlayLoudness(MCExecContext& ctxt, integer_t p_value);
	void GetSize(MCExecContext& ctxt, uinteger_t& r_size);

};
#endif
