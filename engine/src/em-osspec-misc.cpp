/*                                                                     -*-c++-*-

Copyright (C) 2003-2015 LiveCode Ltd.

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

#include "em-util.h"
#include "em-dc.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "exec.h"
#include "stack.h"
#include "object.h"
#include "param.h"
#include "sysdefs.h"
#include "osspec.h"
#include "globals.h"
#include "variable.h"
#include "notify.h"
#include "ans.h"

#include <stdio.h>
#include <sys/stat.h>

bool
OXTS_put(OXTExecContext &ctxt, OXTSPutKind p_kind, OXTStringRef p_string)
{
	bool t_success;
	switch (p_kind)
	{
	case kOXTSPutBeforeMessage:
        // SN-2014-04-11 [[ FasterVariable ]] parameter updated to use the new 'set' operation on variables
        t_success = OXTGlobalVariablesGetMessageBox() -> set(ctxt, p_string, kOXTVariableSetBefore);
        break;
    case kOXTSPutOutput:
    case kOXTSPutIntoMessage:
		t_success = OXTGlobalVariablesGetMessageBox() -> set(ctxt, p_string);
		break;
	case kOXTSPutAfterMessage:
		// SN-2014-04-11 [[ FasterVariable ]] parameter updated to use the new 'set' operation on variables
		t_success = OXTGlobalVariablesGetMessageBox() -> set(ctxt, p_string, kOXTVariableSetAfter);
		break;
	default:
		t_success = false;
		break;
	}

	// MW-2012-02-23: [[ PutUnicode ]] If we don't understand the kind
	//   then return false (caller can then throw an error).
	return t_success;
}

/* As on mobile, there is no binary output. */
bool
OXTS_put_binary(OXTExecContext & ctxt,
               OXTSPutKind p_kind,
               OXTDataRef p_data)
{
	return false;
}

/* ================================================================
 * Server properties
 *
 * The errorMode, the outputTextEncoding, the outputLineEndings and
 * the session properties belong to the server engine; as on mobile,
 * setting them does nothing.
 * ================================================================ */

void
OXTS_set_errormode(OXTSErrorMode p_mode)
{
}

OXTSErrorMode
OXTS_get_errormode()
{
	return kOXTSErrorModeNone;
}

void
OXTS_set_outputtextencoding(OXTSOutputTextEncoding p_encoding)
{
}

OXTSOutputTextEncoding
OXTS_get_outputtextencoding()
{
	return kOXTSOutputTextEncodingNative;
}

void
OXTS_set_outputlineendings(OXTSOutputLineEndings p_ending)
{
}

OXTSOutputLineEndings
OXTS_get_outputlineendings()
{
	return kOXTSOutputLineEndingsNative;
}

bool
OXTS_set_session_save_path(OXTStringRef p_path)
{
	return true;
}

bool
OXTS_get_session_save_path(OXTStringRef & r_path)
{
	r_path = OXTValueRetain(kOXTEmptyString);
	return true;
}

bool
OXTS_set_session_lifetime(uint32_t p_lifetime)
{
	return true;
}

uint32_t
OXTS_get_session_lifetime()
{
	return 0;
}

bool
OXTS_set_session_name(OXTStringRef p_name)
{
	return true;
}

bool
OXTS_get_session_name(OXTStringRef & r_name)
{
	r_name = OXTValueRetain(kOXTEmptyString);
	return true;
}

bool
OXTS_set_session_id(OXTStringRef p_id)
{
	return true;
}

bool
OXTS_get_session_id(OXTStringRef & r_id)
{
	r_id = OXTValueRetain(kOXTEmptyString);
	return true;
}

/* ================================================================
 * Notifications
 * ================================================================ */

/* Other threads post their callbacks to the main thread with
 * OXTNotifyPush() (notify.cpp).  The web engine has one thread, so
 * nothing can post one; the engine's shared code refers to it. */
bool
OXTNotifyPush(void (*p_callback)(void *),
             void *p_state,
             bool p_block,
             bool p_safe,
             bool p_required)
{
	return false;
}

/* ================================================================
 * System dialogs
 *
 * answer file, answer folder, ask file and answer color use the page's
 * dialogs and the browser's file picker (em-dialog.js): the screen
 * reports the features (OXTScreenDC::hasfeature), so the engine calls
 * these rather than the IDE's dialog stacks, which a web standalone
 * does not have.
 *
 * The files that the user picks are copied into /uploads, and their
 * copies' paths returned. ask file returns a path in /downloads: a
 * file written there is given to the user as a download when it is
 * closed (em-filehandle.cpp).
 *
 * Browsers open their file picker only while they answer a click or a
 * key: when the engine is not answering one, a dialog of the page asks
 * for the click first. A handler that the page calls cannot wait for a
 * dialog (em-async.js), so in one these dialogs return as cancelled.
 * ================================================================ */

extern bool OXTStringsSplit(OXTStringRef p_string, codepoint_t p_separator, OXTStringRef*&r_strings, uindex_t& r_count);

/* Removes the spaces and tabs at the ends of a mutable string */
static bool
OXTEmscriptenTrim(OXTStringRef x_string)
{
	uindex_t t_length = OXTStringGetLength(x_string);
	uindex_t t_end = t_length;
	while (t_end > 0 &&
	       (OXTStringGetCharAtIndex(x_string, t_end - 1) == ' ' ||
	        OXTStringGetCharAtIndex(x_string, t_end - 1) == '\t'))
		t_end--;
	uindex_t t_start = 0;
	while (t_start < t_end &&
	       (OXTStringGetCharAtIndex(x_string, t_start) == ' ' ||
	        OXTStringGetCharAtIndex(x_string, t_start) == '\t'))
		t_start++;

	return (t_end == t_length || OXTStringRemove(x_string, OXTRangeMake(t_end, t_length - t_end))) &&
		(t_start == 0 || OXTStringRemove(x_string, OXTRangeMake(0, t_start)));
}

/* Appends the extension <p_extension> ("txt" or ".txt") to the accept
 * attribute of the file picker, as ".txt". False if it names no
 * extension ("", "*" or a pattern), and so every file. */
static bool
OXTEmscriptenAcceptAppendExtension(OXTStringRef x_accept, OXTStringRef p_extension)
{
	OXTAutoStringRef t_extension;
	if (!OXTStringMutableCopy(p_extension, &t_extension) ||
	    !OXTEmscriptenTrim(*t_extension))
		return false;

	if (OXTStringBeginsWithCString(*t_extension, (const char_t *)".", kOXTStringOptionCompareExact))
		OXTMust(OXTStringRemove(*t_extension, OXTRangeMake(0, 1)));

	uindex_t t_offset;
	if (OXTStringIsEmpty(*t_extension) ||
	    OXTStringFirstIndexOfChar(*t_extension, '*', 0, kOXTStringOptionCompareExact, t_offset) ||
	    OXTStringFirstIndexOfChar(*t_extension, '?', 0, kOXTStringOptionCompareExact, t_offset) ||
	    OXTStringFirstIndexOfChar(*t_extension, '.', 0, kOXTStringOptionCompareExact, t_offset) ||
	    OXTStringFirstIndexOfChar(*t_extension, ',', 0, kOXTStringOptionCompareExact, t_offset))
		return false;

	if (!OXTStringIsEmpty(x_accept) &&
	    !OXTStringAppendNativeChar(x_accept, ','))
		return false;
	return OXTStringAppendFormat(x_accept, ".%@", *t_extension);
}

/* The accept attribute of the file picker for the types of answer file
 * with type ("Text files|txt,text|TEXT"): ".txt,.text". Empty (every
 * file) when a type is "All files", or names no extension. */
static void
OXTEmscriptenAcceptFromTypes(OXTStringRef *p_types, uindex_t p_type_count, OXTStringRef &r_accept)
{
	OXTAutoStringRef t_accept;
	bool t_every = p_type_count == 0;
	if (!OXTStringCreateMutable(0, &t_accept))
		t_every = true;

	for (uindex_t i = 0; !t_every && i < p_type_count; i++)
	{
		OXTAutoStringRefArray t_parts;
		if (!OXTStringsSplit(p_types[i], '|', t_parts.PtrRef(), t_parts.CountRef()) ||
		    t_parts.Count() < 2 ||
		    OXTStringIsEqualToCString(t_parts[0], "All files", kOXTStringOptionCompareCaseless))
		{
			t_every = true;
			break;
		}

		OXTAutoStringRefArray t_extensions;
		if (!OXTStringsSplit(t_parts[1], ',', t_extensions.PtrRef(), t_extensions.CountRef()) ||
		    t_extensions.Count() == 0)
		{
			t_every = true;
			break;
		}
		for (uindex_t j = 0; !t_every && j < t_extensions.Count(); j++)
		{
			if (!OXTEmscriptenAcceptAppendExtension(*t_accept, t_extensions[j]))
				t_every = true;
		}
	}

	if (t_every || !OXTStringCopy(*t_accept, r_accept))
		r_accept = OXTValueRetain(kOXTEmptyString);
}

/* The accept attribute of the file picker for the filter of answer file
 * with filter, which has the form that the Windows dialog takes: a
 * pattern ("*.txt"), or descriptions and patterns separated by commas
 * or line feeds ("Text files,*.txt,Images,*.jpg;*.png"). Empty (every
 * file) for a pattern that is not "*.<extension>". */
static void
OXTEmscriptenAcceptFromFilter(OXTStringRef p_filter, OXTStringRef &r_accept)
{
	r_accept = OXTValueRetain(kOXTEmptyString);
	if (p_filter == nil || OXTStringIsEmpty(p_filter))
		return;

	OXTAutoStringRef t_filter, t_accept;
	OXTAutoStringRefArray t_parts;
	if (!OXTStringMutableCopy(p_filter, &t_filter) ||
	    !OXTStringFindAndReplaceChar(*t_filter, '\n', ',', kOXTStringOptionCompareExact) ||
	    !OXTStringsSplit(*t_filter, ',', t_parts.PtrRef(), t_parts.CountRef()) ||
	    !OXTStringCreateMutable(0, &t_accept))
		return;

	uindex_t t_count = t_parts.Count();
	for (uindex_t i = 0; i < t_count; i += 2)
	{
		/* A single item is the pattern */
		OXTStringRef t_patterns;
		if (t_count == 1)
			t_patterns = t_parts[0];
		else if (i + 1 < t_count)
			t_patterns = t_parts[i + 1];
		else
			break;

		OXTAutoStringRefArray t_list;
		if (!OXTStringsSplit(t_patterns, ';', t_list.PtrRef(), t_list.CountRef()))
			return;
		for (uindex_t j = 0; j < t_list.Count(); j++)
		{
			OXTAutoStringRef t_pattern;
			if (!OXTStringMutableCopy(t_list[j], &t_pattern) ||
			    !OXTEmscriptenTrim(*t_pattern))
				return;
			if (OXTStringIsEmpty(*t_pattern))
				continue;
			/* "*.txt": its extension; anything else, every file */
			if (!OXTStringBeginsWithCString(*t_pattern, (const char_t *)"*.", kOXTStringOptionCompareExact))
				return;
			OXTAutoStringRef t_extension;
			if (!OXTStringCopySubstring(*t_pattern, OXTRangeMake(2, OXTStringGetLength(*t_pattern) - 2), &t_extension) ||
			    !OXTEmscriptenAcceptAppendExtension(*t_accept, *t_extension))
				return;
		}
	}

	OXTValueRelease(r_accept);
	if (!OXTStringCopy(*t_accept, r_accept))
		r_accept = OXTValueRetain(kOXTEmptyString);
}

static int
OXTEmscriptenAnswerFile(OXTStringRef p_title,
                       OXTStringRef p_prompt,
                       OXTStringRef p_accept,
                       unsigned int p_options,
                       bool p_folder,
                       OXTStringRef & r_value,
                       OXTStringRef & r_result)
{
	OXTStringRef t_paths = nil;
	if (!OXTEmscriptenPickFiles(p_title, p_prompt,
	                           (p_options & OXTA_OPTION_PLURAL) != 0 && !p_folder,
	                           p_folder, p_accept, t_paths))
	{
		OXTLog("answer %s: the engine cannot wait for the file picker in a handler that the page called",
		      p_folder ? "folder" : "file");
	}

	/* r_value stays nil when cancelled */
	if (t_paths != nil)
		r_value = t_paths;
	return 0;
}

int
OXTA_file(OXTStringRef p_title,
         OXTStringRef p_prompt,
         OXTStringRef p_filter,
         OXTStringRef p_initial,
         unsigned int p_options,
         OXTStringRef & r_value,
         OXTStringRef & r_result)
{
	OXTAutoStringRef t_accept;
	OXTEmscriptenAcceptFromFilter(p_filter, &t_accept);
	return OXTEmscriptenAnswerFile(p_title, p_prompt, *t_accept, p_options, false, r_value, r_result);
}

int
OXTA_file_with_types(OXTStringRef p_title,
                    OXTStringRef p_prompt,
                    OXTStringRef *p_types,
                    uint4 p_type_count,
                    OXTStringRef p_initial,
                    unsigned int p_options,
                    OXTStringRef & r_value,
                    OXTStringRef & r_result)
{
	OXTAutoStringRef t_accept;
	OXTEmscriptenAcceptFromTypes(p_types, p_type_count, &t_accept);
	return OXTEmscriptenAnswerFile(p_title, p_prompt, *t_accept, p_options, false, r_value, r_result);
}

int
OXTA_folder(OXTStringRef p_title,
           OXTStringRef p_prompt,
           OXTStringRef p_initial,
           unsigned int p_options,
           OXTStringRef & r_value,
           OXTStringRef & r_result)
{
	return OXTEmscriptenAnswerFile(p_title, p_prompt, kOXTEmptyString, p_options, true, r_value, r_result);
}

/* The label of the type that the name <p_name> has, of the types of ask
 * file with type ("Text files|txt,text|TEXT"): the first whose
 * extensions include the name's, else the first. If the name has no
 * extension, the first extension of the first type that has one is
 * added to it, as the Windows dialog does. */
static void
OXTEmscriptenAskFileType(OXTStringRef *p_types, uindex_t p_type_count, OXTStringRef x_name, OXTStringRef &r_label)
{
	r_label = nil;

	uindex_t t_dot;
	bool t_has_extension = OXTStringLastIndexOfChar(x_name, '.', UINDEX_MAX, kOXTStringOptionCompareExact, t_dot) &&
		t_dot > 0 && t_dot + 1 < OXTStringGetLength(x_name);
	OXTAutoStringRef t_extension;
	if (t_has_extension &&
	    !OXTStringCopySubstring(x_name, OXTRangeMake(t_dot + 1, OXTStringGetLength(x_name) - t_dot - 1), &t_extension))
		return;

	OXTStringRef t_first_label = nil;
	OXTAutoStringRef t_first_extension;
	for (uindex_t i = 0; i < p_type_count && r_label == nil; i++)
	{
		OXTAutoStringRefArray t_parts;
		if (!OXTStringsSplit(p_types[i], '|', t_parts.PtrRef(), t_parts.CountRef()) ||
		    t_parts.Count() == 0)
			continue;
		if (t_first_label == nil)
			t_first_label = OXTValueRetain(t_parts[0]);
		if (t_parts.Count() < 2)
			continue;

		OXTAutoStringRefArray t_extensions;
		if (!OXTStringsSplit(t_parts[1], ',', t_extensions.PtrRef(), t_extensions.CountRef()))
			continue;
		for (uindex_t j = 0; j < t_extensions.Count(); j++)
		{
			OXTAutoStringRef t_candidate;
			if (!OXTStringMutableCopy(t_extensions[j], &t_candidate) ||
			    !OXTEmscriptenTrim(*t_candidate))
				continue;
			if (OXTStringBeginsWithCString(*t_candidate, (const char_t *)".", kOXTStringOptionCompareExact))
				OXTMust(OXTStringRemove(*t_candidate, OXTRangeMake(0, 1)));
			uindex_t t_offset;
			if (OXTStringIsEmpty(*t_candidate) ||
			    OXTStringFirstIndexOfChar(*t_candidate, '*', 0, kOXTStringOptionCompareExact, t_offset))
				continue;
			if (*t_first_extension == nil)
				OXTMust(OXTStringCopy(*t_candidate, &t_first_extension));
			if (t_has_extension &&
			    OXTStringIsEqualTo(*t_candidate, *t_extension, kOXTStringOptionCompareCaseless))
			{
				r_label = OXTValueRetain(t_parts[0]);
				break;
			}
		}
	}

	if (!t_has_extension && *t_first_extension != nil)
		OXTMust(OXTStringAppendFormat(x_name, ".%@", *t_first_extension));

	if (r_label == nil)
		r_label = t_first_label;
	else if (t_first_label != nil)
		OXTValueRelease(t_first_label);
}

static int
OXTEmscriptenAskFile(OXTStringRef p_title,
                    OXTStringRef p_prompt,
                    OXTStringRef *p_types,
                    uindex_t p_type_count,
                    OXTStringRef p_initial,
                    OXTStringRef & r_value,
                    OXTStringRef & r_result)
{
	/* The field shows the name of the initial file */
	OXTAutoStringRef t_initial_name;
	uindex_t t_slash;
	if (p_initial == nil)
		t_initial_name = kOXTEmptyString;
	else if (OXTStringLastIndexOfChar(p_initial, '/', UINDEX_MAX, kOXTStringOptionCompareExact, t_slash))
		OXTMust(OXTStringCopySubstring(p_initial, OXTRangeMake(t_slash + 1, OXTStringGetLength(p_initial) - t_slash - 1), &t_initial_name));
	else
		t_initial_name = p_initial;

	OXTStringRef t_buttons[2] = { OXTSTR("Cancel"), OXTSTR("Save") };
	int32_t t_button;
	OXTAutoStringRef t_text;
	if (!OXTEmscriptenShowDialog(kOXTEmscriptenDialogKindSave, 0, p_title, p_prompt,
	                            t_buttons, 2, *t_initial_name, t_button, &(&t_text)))
	{
		OXTLog("ask file: the engine cannot wait for a dialog in a handler that the page called");
		return 0;
	}
	if (t_button != 1)
		return 0;

	/* A name, not a path: "/" in it becomes "_" */
	OXTAutoStringRef t_name;
	if (!OXTStringMutableCopy(*t_text, &t_name) ||
	    !OXTEmscriptenTrim(*t_name) ||
	    !OXTStringFindAndReplaceChar(*t_name, '/', '_', kOXTStringOptionCompareExact) ||
	    OXTStringIsEmpty(*t_name) ||
	    OXTStringIsEqualToCString(*t_name, ".", kOXTStringOptionCompareExact) ||
	    OXTStringIsEqualToCString(*t_name, "..", kOXTStringOptionCompareExact))
		return 0;

	OXTStringRef t_label = nil;
	if (p_type_count > 0)
		OXTEmscriptenAskFileType(p_types, p_type_count, *t_name, t_label);

	mkdir(kOXTEmscriptenDownloadsFolder, 0777);

	if (!OXTStringFormat(r_value, kOXTEmscriptenDownloadsFolder "/%@", *t_name))
	{
		r_value = nil;
		if (t_label != nil)
			OXTValueRelease(t_label);
		return 0;
	}
	if (t_label != nil)
		r_result = t_label;
	return 0;
}

int
OXTA_ask_file(OXTStringRef p_title,
             OXTStringRef p_prompt,
             OXTStringRef p_filter,
             OXTStringRef p_initial,
             unsigned int p_options,
             OXTStringRef & r_value,
             OXTStringRef & r_result)
{
	return OXTEmscriptenAskFile(p_title, p_prompt, nil, 0, p_initial, r_value, r_result);
}

int
OXTA_ask_file_with_types(OXTStringRef p_title,
                        OXTStringRef p_prompt,
                        OXTStringRef *p_types,
                        uint4 p_type_count,
                        OXTStringRef p_initial,
                        unsigned int p_options,
                        OXTStringRef & r_value,
                        OXTStringRef & r_result)
{
	return OXTEmscriptenAskFile(p_title, p_prompt, p_types, p_type_count, p_initial, r_value, r_result);
}

/* Parses "#rrggbb" */
static bool
OXTEmscriptenParseHexColor(OXTStringRef p_text, OXTColor &r_color)
{
	OXTAutoStringRefAsCString t_text;
	unsigned int t_red, t_green, t_blue;
	char t_extra;
	if (!t_text.Lock(p_text) ||
	    sscanf(*t_text, "#%2x%2x%2x%c", &t_red, &t_green, &t_blue, &t_extra) != 3)
		return false;

	/* 8-bit components to 16-bit ones, 0xff to 0xffff */
	r_color.red = t_red * 257;
	r_color.green = t_green * 257;
	r_color.blue = t_blue * 257;
	return true;
}

bool
OXTA_color(OXTStringRef p_title,
          OXTColor p_initial_color,
          bool p_as_sheet,
          bool & r_chosen,
          OXTColor & r_chosen_color)
{
	r_chosen = false;

	OXTAutoStringRef t_initial;
	if (!OXTStringFormat(&t_initial, "#%02x%02x%02x",
	                    p_initial_color.red >> 8, p_initial_color.green >> 8, p_initial_color.blue >> 8))
		return false;

	OXTStringRef t_buttons[2] = { OXTSTR("Cancel"), OXTSTR("OK") };
	int32_t t_button;
	OXTAutoStringRef t_text;
	if (!OXTEmscriptenShowDialog(kOXTEmscriptenDialogKindColor, 0, p_title, kOXTEmptyString,
	                            t_buttons, 2, *t_initial, t_button, &(&t_text)))
	{
		OXTLog("answer color: the engine cannot wait for a dialog in a handler that the page called");
		return true;
	}

	if (t_button == 1 && OXTEmscriptenParseHexColor(*t_text, r_chosen_color))
		r_chosen = true;
	return true;
}

/* The page's colour picker has no custom colours */
void
OXTA_setcolordialogcolors(OXTColor *p_colors,
                         uindex_t p_count)
{
}

void
OXTA_getcolordialogcolors(OXTColor *& r_colors,
                         uindex_t & r_count)
{
	r_colors = nil;
	r_count = 0;
}
