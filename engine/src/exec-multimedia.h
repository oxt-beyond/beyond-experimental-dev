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
   Seth Morrow (2026), Tom Perry (2026), Mark Wieder (2026),
   Emily-Elizabeth Howard (2026) and Stam Kapetanakis (2026); its Git
   history and CHANGELOG.md say what changed. */

#ifndef __MC_EXEC_MULTIMEDIA__
#define __MC_EXEC_MULTIMEDIA__

// Sounds, players and recording.

#include "exec-context.h"

////////////////////////////////////////////////////////////////////////////////

struct MCMultimediaRecordFormat;
extern MCExecCustomTypeInfo *kMCMultimediaRecordFormatTypeInfo;

void MCMultimediaInitialize(void);

void MCMultimediaExecAnswerEffect(MCExecContext &ctxt);
void MCMultimediaExecAnswerRecord(MCExecContext &ctxt);

void MCMultimediaEvalQTVersion(MCExecContext& ctxt, MCStringRef& r_string);
void MCMultimediaEvalQTEffects(MCExecContext& ctxt, MCStringRef& r_result);
void MCMultimediaEvalRecordCompressionTypes(MCExecContext& ctxt, MCStringRef& r_string);
void MCMultimediaEvalRecordFormats(MCExecContext& ctxt, MCStringRef& r_string);
void MCMultimediaEvalRecordLoudness(MCExecContext& ctxt, integer_t& r_loudness);
void MCMultimediaEvalMovie(MCExecContext& ctxt, MCStringRef& r_string);
void MCMultimediaEvalMCISendString(MCExecContext& ctxt, MCStringRef p_command, MCStringRef& r_result);
void MCMultimediaEvalSound(MCExecContext& ctxt, MCStringRef& r_sound);

void MCMultimediaExecRecord(MCExecContext& ctxt, MCStringRef p_filename);
void MCMultimediaExecRecordPause(MCExecContext& ctxt);
void MCMultimediaExecRecordResume(MCExecContext& ctxt);

void MCMultimediaExecStartPlayer(MCExecContext& ctxt, MCPlayer *p_target);

void MCMultimediaExecStopPlaying(MCExecContext& ctxt);
void MCMultimediaExecStopPlayingObject(MCExecContext& ctxt, MCObject *p_object);
void MCMultimediaExecStopRecording(MCExecContext& ctxt);

void MCMultimediaExecPrepareVideoClip(MCExecContext& ctxt, MCStack *p_target, int p_chunk_type, MCStringRef p_clip, bool p_looping, MCPoint *p_at, MCStringRef p_options);
// OXT-Beyond: p_notes (HyperCard's notes, hcnotes.h), when not nil or
// empty, are played with the clip at p_tempo
void MCMultimediaExecPlayAudioClip(MCExecContext& ctxt, MCStack *p_target, int p_chunk_type, MCStringRef p_clip, bool p_looping, MCStringRef p_notes = nil, double p_tempo = 0.0);
void MCMultimediaExecPlayVideoClip(MCExecContext& ctxt, MCStack *p_target, int p_chunk_type, MCStringRef p_clip, bool p_looping, MCPoint *p_at, MCStringRef p_options);
void MCMultimediaExecPlayStopAudio(MCExecContext& ctxt);
void MCMultimediaExecPlayPlayerOperation(MCExecContext& ctxt, MCStack *p_target, int p_chunk_type, MCStringRef p_player, int p_player_chunk_type, int p_operation);
void MCMultimediaExecPlayVideoOperation(MCExecContext& ctxt, MCStack *p_target, int p_chunk_type, MCStringRef p_clip, int p_operation);
void MCMultimediaExecPlayLastVideoOperation(MCExecContext& ctxt, int p_operation);

void MCMultimediaGetRecordFormat(MCExecContext& ctxt, MCMultimediaRecordFormat& r_value);
void MCMultimediaSetRecordFormat(MCExecContext& ctxt, const MCMultimediaRecordFormat& p_value);
void MCMultimediaGetRecordCompression(MCExecContext& ctxt, MCStringRef& r_value);
void MCMultimediaSetRecordCompression(MCExecContext& ctxt, MCStringRef p_value);
void MCMultimediaGetRecordInput(MCExecContext& ctxt, MCStringRef& r_value);
void MCMultimediaSetRecordInput(MCExecContext& ctxt, MCStringRef p_value);
void MCMultimediaGetRecordSampleSize(MCExecContext& ctxt, uinteger_t& r_value);
void MCMultimediaSetRecordSampleSize(MCExecContext& ctxt, uinteger_t p_value);
void MCMultimediaGetRecordChannels(MCExecContext& ctxt, uinteger_t& r_value);
void MCMultimediaSetRecordChannels(MCExecContext& ctxt, uinteger_t p_value);
void MCMultimediaGetRecordRate(MCExecContext& ctxt, double& r_value);
void MCMultimediaSetRecordRate(MCExecContext& ctxt, double p_value);

void MCMultimediaGetPlayDestination(MCExecContext& ctxt, intenum_t& r_dest);
void MCMultimediaSetPlayDestination(MCExecContext& ctxt, intenum_t dest);
void MCMultimediaGetPlayLoudness(MCExecContext& ctxt, uinteger_t& r_loudness);
void MCMultimediaSetPlayLoudness(MCExecContext& ctxt, uinteger_t loudness);

void MCMultimediaGetQtIdleRate(MCExecContext& ctxt, uinteger_t& r_value);
void MCMultimediaSetQtIdleRate(MCExecContext& ctxt, uinteger_t p_value);
void MCMultimediaGetDontUseQt(MCExecContext& ctxt, bool& r_value);
void MCMultimediaSetDontUseQt(MCExecContext& ctxt, bool p_value);
void MCMultimediaGetDontUseQtEffects(MCExecContext& ctxt, bool& r_value);
void MCMultimediaSetDontUseQtEffects(MCExecContext& ctxt, bool p_value);

void MCMultimediaGetRecording(MCExecContext& ctxt, bool& r_value);
void MCMultimediaSetRecording(MCExecContext& ctxt, bool p_value);

////////////////////////////////////////////////////////////////////////////////

#endif // __MC_EXEC_MULTIMEDIA__
