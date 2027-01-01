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

#ifndef __OXT_EXEC_STRINGS__
#define __OXT_EXEC_STRINGS__

// Text, and its characters, words, items and lines.

#include "exec-context.h"
#include "foundation-chunk.h"

////////////////////////////////////////////////////////////////////////////////

// The locale of the computer, which the functions below go by: from the engine's start,
// once it can ask the system, to its end
bool OXTStringsInitialize(void);
void OXTStringsFinalize(void);

void OXTStringsEvalToLower(OXTExecContext& ctxt, OXTStringRef p_string, OXTStringRef& r_lower);
void OXTStringsEvalToUpper(OXTExecContext& ctxt, OXTStringRef p_string, OXTStringRef& r_lower);

void OXTStringsEvalNumToChar(OXTExecContext& ctxt, uinteger_t codepoint, OXTValueRef& r_character);
void OXTStringsEvalNumToNativeChar(OXTExecContext& ctxt, uinteger_t codepoint, OXTStringRef& r_character);
void OXTStringsEvalNumToUnicodeChar(OXTExecContext& ctxt, uinteger_t codepoint, OXTStringRef& r_character);
void OXTStringsEvalCharToNum(OXTExecContext& ctxt, OXTValueRef character, OXTValueRef& r_codepoint);
void OXTStringsEvalNativeCharToNum(OXTExecContext& ctxt, OXTStringRef character, uinteger_t& r_codepoint);
void OXTStringsEvalUnicodeCharToNum(OXTExecContext& ctxt, OXTStringRef character, uinteger_t& r_codepoint);
void OXTStringsEvalNumToByte(OXTExecContext& ctxt, integer_t codepoint, OXTDataRef& r_byte);
void OXTStringsEvalByteToNum(OXTExecContext& ctxt, OXTStringRef byte, integer_t& r_codepoint);

bool OXTStringsEvalTextEncoding(OXTStringRef encoding, OXTStringEncoding& r_encoding);

void OXTStringsEvalTextDecode(OXTExecContext& ctxt, OXTStringRef p_encoding, OXTDataRef p_encoded_text, OXTStringRef& r_decoded_text);
void OXTStringsEvalTextEncode(OXTExecContext& ctxt, OXTStringRef p_encoding, OXTStringRef p_decoded_text, OXTDataRef& r_encoded_text);

void OXTStringsEvalNormalizeText(OXTExecContext& ctxt, OXTStringRef p_text, OXTStringRef p_form, OXTStringRef& r_string);

void OXTStringsEvalCodepointProperty(OXTExecContext& ctxt, OXTStringRef p_text, OXTStringRef p_form, OXTValueRef& r_value);

void OXTStringsEvalLength(OXTExecContext& ctxt, OXTStringRef p_string, integer_t& r_length);

void OXTStringsEvalMatchText(OXTExecContext& ctxt, OXTStringRef p_string, OXTStringRef p_pattern, OXTStringRef* r_results, uindex_t p_result_count, bool& r_match);
void OXTStringsEvalMatchChunk(OXTExecContext& ctxt, OXTStringRef p_string, OXTStringRef p_pattern, OXTStringRef* r_results, uindex_t p_result_count, bool& r_match);
void OXTStringsEvalReplaceText(OXTExecContext& ctxt, OXTStringRef p_string, OXTStringRef p_pattern, OXTStringRef p_replacement, OXTStringRef& r_result);

void OXTStringsEvalFormat(OXTExecContext& ctxt, OXTStringRef p_format, OXTValueRef* p_params, uindex_t p_param_count, OXTStringRef& r_result);
void OXTStringsEvalMerge(OXTExecContext& ctxt, OXTStringRef p_format, OXTStringRef& r_string);

void OXTStringsEvalConcatenate(OXTExecContext& ctxt, OXTStringRef p_left, OXTStringRef p_right, OXTStringRef& r_result);
void OXTStringsEvalConcatenate(OXTExecContext& ctxt, OXTDataRef p_left, OXTDataRef p_right, OXTDataRef& r_result);
void OXTStringsEvalConcatenateWithSpace(OXTExecContext& ctxt, OXTStringRef p_left, OXTStringRef p_right, OXTStringRef& r_result);
void OXTStringsEvalConcatenateWithComma(OXTExecContext& ctxt, OXTStringRef p_left, OXTStringRef p_right, OXTStringRef& r_result);

void OXTStringsEvalContains(OXTExecContext& ctxt, OXTStringRef p_whole, OXTStringRef p_part, bool& r_result);
void OXTStringsEvalDoesNotContain(OXTExecContext& ctxt, OXTStringRef p_whole, OXTStringRef p_part, bool& r_result);
void OXTStringsEvalBeginsWith(OXTExecContext& ctxt, OXTStringRef p_whole, OXTStringRef p_part, bool& r_result);
void OXTStringsEvalEndsWith(OXTExecContext& ctxt, OXTStringRef p_whole, OXTStringRef p_part, bool& r_result);

void OXTStringsEvalIsAmongTheLinesOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result);
void OXTStringsEvalIsNotAmongTheLinesOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result);
void OXTStringsEvalIsAmongTheParagraphsOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result);
void OXTStringsEvalIsNotAmongTheParagraphsOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result);
void OXTStringsEvalIsAmongTheSentencesOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result);
void OXTStringsEvalIsNotAmongTheSentencesOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result);
void OXTStringsEvalIsAmongTheItemsOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result);
void OXTStringsEvalIsNotAmongTheItemsOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result);
void OXTStringsEvalIsAmongTheWordsOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result);
void OXTStringsEvalIsNotAmongTheWordsOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result);
void OXTStringsEvalIsAmongTheTrueWordsOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result);
void OXTStringsEvalIsNotAmongTheTrueWordsOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result);
void OXTStringsEvalIsAmongTheTokensOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result);
void OXTStringsEvalIsNotAmongTheTokensOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result);
void OXTStringsEvalIsAmongTheCodepointsOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result);
void OXTStringsEvalIsNotAmongTheCodepointsOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result);
void OXTStringsEvalIsAmongTheCodeunitsOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result);
void OXTStringsEvalIsNotAmongTheCodeunitsOf(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, bool& r_result);
void OXTStringsEvalIsAmongTheBytesOf(OXTExecContext& ctxt, OXTDataRef p_chunk, OXTDataRef p_string, bool& r_result);
void OXTStringsEvalIsNotAmongTheBytesOf(OXTExecContext& ctxt, OXTDataRef p_chunk, OXTDataRef p_string, bool& r_result);

void OXTStringsEvalLineOffset(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, uindex_t p_start_offset, uindex_t& r_result);
void OXTStringsEvalParagraphOffset(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, uindex_t p_start_offset, uindex_t& r_result);
void OXTStringsEvalSentenceOffset(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, uindex_t p_start_offset, uindex_t& r_result);
void OXTStringsEvalItemOffset(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, uindex_t p_start_offset, uindex_t& r_result);
void OXTStringsEvalWordOffset(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, uindex_t p_start_offset, uindex_t& r_result);
void OXTStringsEvalTrueWordOffset(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, uindex_t p_start_offset, uindex_t& r_result);
void OXTStringsEvalTokenOffset(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, uindex_t p_start_offset, uindex_t& r_result);
void OXTStringsEvalCodepointOffset(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, uindex_t p_start_offset, uindex_t& r_result);
void OXTStringsEvalCodeunitOffset(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, uindex_t p_start_offset, uindex_t& r_result);
void OXTStringsEvalByteOffset(OXTExecContext& ctxt, OXTDataRef p_chunk, OXTDataRef p_string, uindex_t p_start_offset, uindex_t& r_result);
void OXTStringsEvalOffset(OXTExecContext& ctxt, OXTStringRef p_chunk, OXTStringRef p_string, uindex_t p_start_offset, uindex_t& r_result);

void OXTStringsExecReplace(OXTExecContext& ctxt, OXTStringRef p_pattern, OXTStringRef p_replacement, OXTStringRef p_target);

void OXTStringsExecFilterWildcard(OXTExecContext& ctxt, OXTStringRef p_source, OXTStringRef p_pattern, bool p_without, bool p_lines, OXTStringRef &r_result);
void OXTStringsExecFilterRegex(OXTExecContext& ctxt, OXTStringRef p_source, OXTStringRef p_pattern, bool p_without, bool p_lines, OXTStringRef &r_result);
void OXTStringsExecFilterExpression(OXTExecContext& ctxt, OXTStringRef p_source, OXTExpression* p_expression, bool p_without, bool p_lines, OXTStringRef &r_result);

void OXTStringsEvalIsAscii(OXTExecContext& ctxt, OXTValueRef p_string, bool& r_result);
void OXTStringsEvalIsNotAscii(OXTExecContext& ctxt, OXTValueRef p_string, bool& r_result);

// (False if there is no memory for it)
bool OXTStringsExecSort(OXTExecContext& ctxt, Sort_type p_dir, Sort_type p_form, OXTStringRef *p_strings_array, uindex_t p_count, OXTExpression *p_by, OXTStringRef*& r_sorted_array, uindex_t& r_sorted_count);

// The lines or items of a text in order. The first one says whether it could; the second one says
// so in the script's error
bool OXTStringsExecSortContainer(OXTExecContext &ctxt, OXTStringRef p_data, int p_type, Sort_type p_direction, int p_form, OXTExpression *p_by, OXTStringRef &r_output);
void OXTStringsExecSortContainer(OXTExecContext &ctxt, OXTStringRef& x_target, int p_chunk_type, bool p_ascending, int p_format, OXTExpression *p_by);

void OXTStringsEvalBidiDirection(OXTExecContext& ctxt, OXTStringRef p_string, OXTStringRef& r_result);

void OXTStringsCountChunks(OXTExecContext& ctxt, Chunk_term p_chunk_type, OXTStringRef p_string, uinteger_t& r_count);
///////////

void OXTStringsEvalTextChunk(OXTExecContext& ctxt, OXTMarkedText p_source, OXTStringRef& r_string);
void OXTStringsEvalByteChunk(OXTExecContext& ctxt, OXTMarkedText p_source, OXTDataRef& r_bytes);

void OXTStringsMarkLinesOfTextByRange(OXTExecContext& ctxt, integer_t p_first, integer_t p_last, bool p_force, bool p_whole_chunk, bool p_further_chunks, OXTMarkedText& x_mark);
void OXTStringsMarkLinesOfTextByOrdinal(OXTExecContext& ctxt, Chunk_term p_ordinal_type, bool p_force, bool p_whole_chunk, bool p_further_chunks, OXTMarkedText& x_mark);
void OXTStringsMarkParagraphsOfTextByRange(OXTExecContext& ctxt, integer_t p_first, integer_t p_last, bool p_force, bool p_whole_chunk, bool p_further_chunks, OXTMarkedText& x_mark);
void OXTStringsMarkParagraphsOfTextByOrdinal(OXTExecContext& ctxt, Chunk_term p_ordinal_type, bool p_force, bool p_whole_chunk, bool p_further_chunks, OXTMarkedText& x_mark);
void OXTStringsMarkSentencesOfTextByRange(OXTExecContext& ctxt, integer_t p_first, integer_t p_last, bool p_force, bool p_whole_chunk, bool p_further_chunks, OXTMarkedText& x_mark);
void OXTStringsMarkSentencesOfTextByOrdinal(OXTExecContext& ctxt, Chunk_term p_ordinal_type, bool p_force, bool p_whole_chunk, bool p_further_chunks, OXTMarkedText& x_mark);
void OXTStringsMarkItemsOfTextByRange(OXTExecContext& ctxt, integer_t p_first, integer_t p_last, bool p_force, bool p_whole_chunk, bool p_further_chunks, OXTMarkedText& x_mark);
void OXTStringsMarkItemsOfTextByOrdinal(OXTExecContext& ctxt, Chunk_term p_ordinal_type, bool p_force, bool p_whole_chunk, bool p_further_chunks, OXTMarkedText& x_mark);
void OXTStringsMarkTrueWordsOfTextByRange(OXTExecContext& ctxt, integer_t p_first, integer_t p_last, bool p_force, bool p_whole_chunk, bool p_further_chunks, OXTMarkedText& x_mark);
void OXTStringsMarkTrueWordsOfTextByOrdinal(OXTExecContext& ctxt, Chunk_term p_ordinal_type, bool p_force, bool p_whole_chunk, bool p_further_chunks, OXTMarkedText& x_mark);
void OXTStringsMarkWordsOfTextByRange(OXTExecContext& ctxt, integer_t p_first, integer_t p_last, bool p_force, bool p_whole_chunk, bool p_further_chunks, OXTMarkedText& x_mark);
void OXTStringsMarkWordsOfTextByOrdinal(OXTExecContext& ctxt, Chunk_term p_ordinal_type, bool p_force, bool p_whole_chunk, bool p_further_chunks, OXTMarkedText& x_mark);
void OXTStringsMarkTokensOfTextByRange(OXTExecContext& ctxt, integer_t p_first, integer_t p_last, bool p_force, bool p_whole_chunk, bool p_further_chunks, OXTMarkedText& x_mark);
void OXTStringsMarkTokensOfTextByOrdinal(OXTExecContext& ctxt, Chunk_term p_ordinal_type, bool p_force, bool p_whole_chunk, bool p_further_chunks, OXTMarkedText& x_mark);
void OXTStringsMarkCharsOfTextByRange(OXTExecContext& ctxt, integer_t p_first, integer_t p_last, bool p_force, bool p_whole_chunk, bool p_further_chunks, OXTMarkedText& x_mark);
void OXTStringsMarkCharsOfTextByOrdinal(OXTExecContext& ctxt, Chunk_term p_ordinal_type, bool p_force, bool p_whole_chunk, bool p_further_chunks, OXTMarkedText& x_mark);
void OXTStringsMarkCodepointsOfTextByRange(OXTExecContext& ctxt, integer_t p_first, integer_t p_last, bool p_force, bool p_whole_chunk, bool p_further_chunks, OXTMarkedText& x_mark);
void OXTStringsMarkCodepointsOfTextByOrdinal(OXTExecContext& ctxt, Chunk_term p_ordinal_type, bool p_force, bool p_whole_chunk, bool p_further_chunks, OXTMarkedText& x_mark);
void OXTStringsMarkCodeunitsOfTextByRange(OXTExecContext& ctxt, integer_t p_first, integer_t p_last, bool p_force, bool p_whole_chunk, bool p_further_chunks, OXTMarkedText& x_mark);
void OXTStringsMarkCodeunitsOfTextByOrdinal(OXTExecContext& ctxt, Chunk_term p_ordinal_type, bool p_force, bool p_whole_chunk, bool p_further_chunks, OXTMarkedText& x_mark);

void OXTStringsMarkBytesOfTextByRange(OXTExecContext& ctxt, integer_t p_first, integer_t p_last, OXTMarkedText& x_mark);
void OXTStringsMarkTextOfChunkForBytes(OXTExecContext& ctxt, OXTMarkedText& x_mark);
void OXTStringsMarkBytesOfTextByOrdinal(OXTExecContext& ctxt, Chunk_term p_ordinal_type, OXTMarkedText& x_mark);

void OXTStringsSkipWord(OXTExecContext& ctxt, OXTStringRef p_string, bool p_skip_spaces, uindex_t& x_offset);

// What libfoundation calls a chunk of text: a word, a line
OXTChunkType OXTChunkTypeFromChunkTerm(Chunk_term p_chunk_term);

OXTTextChunkIterator *OXTStringsTextChunkIteratorCreate(OXTExecContext& ctxt, OXTStringRef p_text, Chunk_term p_chunk_type);
OXTTextChunkIterator *OXTStringsTextChunkIteratorCreateWithRange(OXTExecContext& ctxt, OXTStringRef p_text, OXTRange p_range, Chunk_term p_chunk_type);
bool OXTStringsTextChunkIteratorNext(OXTExecContext& ctxt, OXTTextChunkIterator *tci);

////////////////////////////////////////////////////////////////////////////////

#endif // __OXT_EXEC_STRINGS__
