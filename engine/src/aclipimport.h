/* Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond, a fork of LiveCode Community.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

// The sound in a WAV, AIFF or AU (Sun/NeXT) file: `import audioClip from
// file "x.wav"`, and `play audioClip "x.wav"`. The other way round is
// aclipexport.h's. Like that it depends on nothing in the engine, so that
// it can be tested alone.

#ifndef __ACLIPIMPORT_H
#define __ACLIPIMPORT_H

#include <stddef.h>
#include <stdint.h>

// Where the samples are in a file, and what they are: "format" is one of
// aclipexport.h's MCAudioSampleFormat.
struct MCAudioFileSound
{
	size_t start;
	size_t size;
	uint16_t format;
	uint16_t channels;
	uint16_t width;
	uint16_t rate;
};

// Finds the sound in the p_size bytes of p_file. What the file does not say
// stays as x_sound has it. A file that is none of the three is all samples,
// 11000 a second.
//
// Every length in a file is held to the bytes that are there: a sound that
// is said to be longer than its file ends where the file does, as one does
// that was cut off, or that was written before its length was known. False
// for a file that ends before its sound begins.
bool MCAudioDecodeFile(const uint8_t *p_file, size_t p_size, MCAudioFileSound &x_sound);

#endif
