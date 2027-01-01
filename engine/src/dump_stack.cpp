/* Copyright (C) 2003-2015 LiveCode Ltd.
 * Copyright (C) 2024-2026 OpenXTalk Contributors.

This file is part of LiveCode / OpenXTalk.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

////////////////////////////////////////////////////////////////////////////////
//
//  Private Source File:
//    dump_stack.cpp
//
//  Description:
//    Implementation of _internal dump stack command.
//    Loads a .oxtstack, .livecode, .rev or .livecodescript file and
//    outputs its object hierarchy, all script text, and detected
//    standalone inclusions.
//
//    Usage from script:
//      _internal dump stack <filepath>
//      put the result
//
////////////////////////////////////////////////////////////////////////////////

#include "prefix.h"

#include "globdefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "filedefs.h"
#include "oxtio.h"

#include "exec.h"
#include "handler.h"
#include "scriptpt.h"
#include "newobj.h"
#include "cmds.h"
#include "globals.h"
#include "express.h"
#include "internal.h"

#include "object.h"
#include "button.h"
#include "field.h"
#include "image.h"
#include "card.h"
#include "group.h"
#include "scrolbar.h"
#include "player.h"
#include "aclip.h"
#include "vclip.h"
#include "stack.h"
#include "dispatch.h"
#include "objptr.h"

#include "dump_stack.h"

#include <string>

////////////////////////////////////////////////////////////////////////////////
// Helpers
////////////////////////////////////////////////////////////////////////////////

static const char *chunk_type_name(Chunk_term p_type)
{
	switch (p_type)
	{
		case CT_STACK: return "stack";
		case CT_CARD: return "card";
		case CT_GROUP: return "group";
		case CT_BUTTON: return "button";
		case CT_FIELD: return "field";
		case CT_IMAGE: return "image";
		case CT_SCROLLBAR: return "scrollbar";
		case CT_PLAYER: return "player";
		case CT_GRAPHIC: return "graphic";
		case CT_EPS: return "eps";
		case CT_MAGNIFY: return "magnify";
		case CT_COLOR_PALETTE: return "palette";
		case CT_WIDGET: return "widget";
		case CT_AUDIO_CLIP: return "audioclip";
		case CT_VIDEO_CLIP: return "videoclip";
		default: return "unknown";
	}
}

static void append_escaped_script(OXTStringRef r_output, OXTStringRef p_script)
{
	if (p_script == nil || OXTStringIsEmpty(p_script))
		return;

	// Escape backslashes and newlines so the output stays on one line per record
	OXTAutoStringRefAsCString t_cstr;
	if (!t_cstr.Lock(p_script))
		return;

	const char *sptr = *t_cstr;
	for (size_t i = 0; sptr[i] != '\0'; i++)
	{
		char t_buf[3];
		switch (sptr[i])
		{
		case '\\':
			t_buf[0] = '\\'; t_buf[1] = '\\'; t_buf[2] = '\0';
			break;
		case '\n':
			t_buf[0] = '\\'; t_buf[1] = 'n'; t_buf[2] = '\0';
			break;
		case '\r':
			t_buf[0] = '\\'; t_buf[1] = 'r'; t_buf[2] = '\0';
			break;
		case '\t':
			t_buf[0] = '\\'; t_buf[1] = 't'; t_buf[2] = '\0';
			break;
		default:
			t_buf[0] = sptr[i]; t_buf[1] = '\0';
			break;
		}
		/* UNCHECKED */ OXTStringAppendFormat(r_output, "%s", t_buf);
	}
}

struct OXTDumpStackInclusion
{
	const char *keyword;
	const char *inclusion_name;
};

static OXTDumpStackInclusion k_inclusion_map[] =
{
	{ "answer", "answer dialog" },
	{ "ask", "ask dialog" },
	{ "revOpenDatabase", "Database" },
	{ "revCloseDatabase", "Database" },
	{ "revExecuteSQL", "Database" },
	{ "revQueryDatabase", "Database" },
	{ "revXML", "XML" },
	{ "revXMLRPC", "XMLRPC" },
	{ "revZip", "Zip" },
	{ "revBrowser", "Browser" },
	{ "revSMTP", "SMTP" },
	{ "revPOP3", "Internet" },
	{ "revIMAP", "Internet" },
	{ "revPrintText", "Printing" },
	{ "revPrinter", "Printing" },
	{ "revSpeech", "Speech" },
	{ "revVideoGrabber", "Video" },
	{ "revGoURL", "Internet" },
	{ "revPostURL", "Internet" },
	{ "revSetSpeechPilot", "Speech" },
	{ "revSpeak", "Speech" },
	{ "revStopSpeech", "Speech" },
	{ "revInitializeVideoGrabber", "VideoGrabber" },
	{ "revPreviewVideo", "VideoGrabber" },
	{ "revRecordVideo", "VideoGrabber" },
	{ "revStopPreviewingVideo", "VideoGrabber" },
	{ "revStopRecordingVideo", "VideoGrabber" },
	{ "revSetVideoGrabberRect", "VideoGrabber" },
	{ "revSetVideoGrabberSettings", "VideoGrabber" },
	{ "revCloseVideoGrabber", "VideoGrabber" },
	{ "revNumberOfCameras", "VideoGrabber" },
	{ "revCameraName", "VideoGrabber" },
	{ "revNumberOfAudioInputs", "VideoGrabber" },
	{ "revSetCamera", "VideoGrabber" },
	{ "revSetAudioInput", "VideoGrabber" },
	{ "revSetVolume", "VideoGrabber" },
	{ "revCameraSettings", "VideoGrabber" },
	{ "revCurrentCameraSetting", "VideoGrabber" },
	{ "revSetVideoFormat", "VideoGrabber" },
	{ "revVideoFormat", "VideoGrabber" },
	{ "revSetAudioCaptureFormat", "VideoGrabber" },
	{ "revAudioCaptureFormat", "VideoGrabber" },
	{ nil, nil }
};

// Whether p_script has the word p_beginning & p_rest
static bool contains_word(const char *p_script, const char *p_beginning, const char *p_rest)
{
	size_t t_beginning_length = strlen(p_beginning);
	size_t t_rest_length = strlen(p_rest);
	const char *t_from = p_script;
	const char *t_rest;
	while ((t_rest = strstr(t_from, p_rest)) != nil)
	{
		t_from = t_rest + 1;
		if ((size_t)(t_rest - p_script) < t_beginning_length)
			continue;
		const char *t_word = t_rest - t_beginning_length;
		if (strncmp(t_word, p_beginning, t_beginning_length) == 0 &&
			(t_word == p_script || !isalnum((unsigned char)t_word[-1])) &&
			!isalnum((unsigned char)t_rest[t_rest_length]))
			return true;
	}
	return false;
}

// The libraries that a script uses, by the words in it. Their handlers answer
// to two names: revExecuteSQL is oxtExecuteSQL too
static void detect_inclusions(OXTStringRef p_script, OXTStringRef r_inclusions)
{
	if (p_script == nil || OXTStringIsEmpty(p_script))
		return;

	OXTAutoStringRefAsCString t_cstr;
	if (!t_cstr.Lock(p_script))
		return;

	const char *t_script = *t_cstr;
	for (uindex_t i = 0; k_inclusion_map[i].keyword != nil; i++)
	{
		const char *kw = k_inclusion_map[i].keyword;
		if (contains_word(t_script, "", kw) ||
			(strncmp(kw, "rev", 3) == 0 && contains_word(t_script, "oxt", kw + 3)))
			OXTStringAppendFormat(r_inclusions, "%s\n", k_inclusion_map[i].inclusion_name);
	}
}

static void dump_object(OXTObject *p_obj, const char *p_parent_path,
                        OXTStringRef r_objects, OXTStringRef r_scripts,
                        OXTStringRef r_inclusions)
{
	if (p_obj == nil)
		return;

	const char *t_type = chunk_type_name(p_obj->gettype());
	const char *t_name = "";
	OXTAutoStringRefAsCString t_name_cstr;
	if (!OXTNameIsEmpty(p_obj->getname()))
	{
		if (t_name_cstr.Lock(OXTNameGetString(p_obj->getname())))
			t_name = *t_name_cstr;
	}

	// Add to objects list: type\tname\tid\tparent
	/* UNCHECKED */ OXTStringAppendFormat(r_objects, "%s\t%s\t%u\t%s\n",
	                                     t_type, t_name, p_obj->getid(), p_parent_path);

	// Add script
	OXTStringRef t_script = p_obj->_getscript();
	if (t_script != nil && !OXTStringIsEmpty(t_script))
	{
		/* UNCHECKED */ OXTStringAppendFormat(r_scripts, "%u\t", p_obj->getid());
		append_escaped_script(r_scripts, t_script);
		/* UNCHECKED */ OXTStringAppendFormat(r_scripts, "\n");
		detect_inclusions(t_script, r_inclusions);
	}
}

static void dump_control_tree(OXTControl *p_ctrl, const char *p_parent_path,
                              OXTStringRef r_objects, OXTStringRef r_scripts,
                              OXTStringRef r_inclusions);

static void dump_group_contents(OXTGroup *p_group, const char *p_parent_path,
                                OXTStringRef r_objects, OXTStringRef r_scripts,
                                OXTStringRef r_inclusions)
{
	if (p_group == nil)
		return;

	OXTControl *t_ctrl = p_group->getcontrols();
	if (t_ctrl == nil)
		return;

	OXTControl *t_first = t_ctrl;
	do
	{
		dump_control_tree(t_ctrl, p_parent_path, r_objects, r_scripts, r_inclusions);
		t_ctrl = t_ctrl->next();
	} while (t_ctrl != nil && t_ctrl != t_first);
}

static void dump_control_tree(OXTControl *p_ctrl, const char *p_parent_path,
                              OXTStringRef r_objects, OXTStringRef r_scripts,
                              OXTStringRef r_inclusions)
{
	if (p_ctrl == nil)
		return;

	dump_object(p_ctrl, p_parent_path, r_objects, r_scripts, r_inclusions);

	// If it's a group, dump its children
	if (p_ctrl->gettype() == CT_GROUP)
	{
		OXTGroup *t_group = static_cast<OXTGroup *>(p_ctrl);
		char t_path[256];
		snprintf(t_path, sizeof(t_path), "%s/group-%u", p_parent_path, p_ctrl->getid());
		dump_group_contents(t_group, t_path, r_objects, r_scripts, r_inclusions);
	}
}

static void dump_card(OXTCard *p_card, const char *p_stack_path,
                      OXTStringRef r_objects, OXTStringRef r_scripts,
                      OXTStringRef r_inclusions)
{
	if (p_card == nil)
		return;

	char t_card_path[256];
	snprintf(t_card_path, sizeof(t_card_path), "%s/card-%u", p_stack_path, p_card->getid());
	dump_object(p_card, p_stack_path, r_objects, r_scripts, r_inclusions);

	// Iterate controls via objptrs
	OXTObjptr *t_objptr = p_card->getobjptrs();
	if (t_objptr != nil)
	{
		OXTObjptr *t_first = t_objptr;
		do
		{
			OXTControl *t_ctrl = t_objptr->getref();
			if (t_ctrl != nil)
				dump_control_tree(t_ctrl, t_card_path, r_objects, r_scripts, r_inclusions);
			t_objptr = t_objptr->next();
		} while (t_objptr != nil && t_objptr != t_first);
	}
}

static void dump_stack(OXTStack *p_stack, const char *p_parent_path,
                       OXTStringRef r_objects, OXTStringRef r_scripts,
                       OXTStringRef r_inclusions)
{
	if (p_stack == nil)
		return;

	char t_stack_path[256];
	snprintf(t_stack_path, sizeof(t_stack_path), "%s/stack-%u", p_parent_path, p_stack->getid());
	dump_object(p_stack, p_parent_path, r_objects, r_scripts, r_inclusions);

	// Iterate cards
	OXTCard *t_card = p_stack->getcards();
	if (t_card != nil)
	{
		OXTCard *t_first = t_card;
		do
		{
			dump_card(t_card, t_stack_path, r_objects, r_scripts, r_inclusions);
			t_card = t_card->next();
		} while (t_card != nil && t_card != t_first);
	}

	// Iterate substacks
	OXTStack *t_sub = p_stack->getsubstacks();
	if (t_sub != nil)
	{
		OXTStack *t_first = t_sub;
		do
		{
			dump_stack(t_sub, t_stack_path, r_objects, r_scripts, r_inclusions);
			t_sub = t_sub->next();
		} while (t_sub != nil && t_sub != t_first);
	}
}

////////////////////////////////////////////////////////////////////////////////
// Command implementation
////////////////////////////////////////////////////////////////////////////////

OXTInternalDumpStack::OXTInternalDumpStack(void)
{
	m_path_expr = nil;
}

OXTInternalDumpStack::~OXTInternalDumpStack(void)
{
	delete m_path_expr;
}

Parse_stat OXTInternalDumpStack::parse(OXTScriptPoint& sp)
{
	if (sp.parseexp(False, True, &m_path_expr) != PS_NORMAL)
	{
		sp.adderror(PE_PUT_BADEXP);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTInternalDumpStack::exec_ctxt(OXTExecContext &ctxt)
{
	OXTAutoStringRef t_path;
	if (!ctxt.EvalExprAsStringRef(m_path_expr, EE_UNDEFINED, &t_path))
		return;

	IO_handle t_stream = OXTS_open(*t_path, kOXTOpenFileModeRead, False, False, 0);
	if (t_stream == nil)
	{
		ctxt.SetTheResultToCString("cannot open file");
		return;
	}

	OXTStack *t_stack = nil;
	const char *t_result = nil;
	IO_stat t_stat = IO_NORMAL;

	// Try binary stack first
	t_stat = OXTdispatcher->trytoreadbinarystack(*t_path, kOXTEmptyString,
	                                            t_stream, nil, t_stack, t_result);
	if (t_stat != IO_NORMAL || t_stack == nil)
	{
		// Reset stream and try script-only
		OXTS_seek_set(t_stream, 0);
		t_stat = OXTdispatcher->trytoreadscriptonlystack(*t_path, t_stream,
	                                                    nil, t_stack, t_result);
	}

	OXTS_close(t_stream);

	if (t_stat != IO_NORMAL || t_stack == nil)
	{
		if (t_result != nil)
			ctxt.SetTheResultToCString(t_result);
		else
			ctxt.SetTheResultToCString("failed to read stack file");
		return;
	}

	// Build output
	OXTAutoStringRef t_output;
	OXTAutoStringRef t_objects, t_scripts, t_inclusions;
	/* UNCHECKED */ OXTStringCreateMutable(0, &t_output);
	/* UNCHECKED */ OXTStringCreateMutable(0, &t_objects);
	/* UNCHECKED */ OXTStringCreateMutable(0, &t_scripts);
	/* UNCHECKED */ OXTStringCreateMutable(0, &t_inclusions);

	dump_stack(t_stack, "", *t_objects, *t_scripts, *t_inclusions);

	// Build final output
	/* UNCHECKED */ OXTStringAppendFormat(*t_output, "==OBJECTS==\n");
	/* UNCHECKED */ OXTStringAppend(*t_output, *t_objects);
	/* UNCHECKED */ OXTStringAppendFormat(*t_output, "==SCRIPTS==\n");
	/* UNCHECKED */ OXTStringAppend(*t_output, *t_scripts);
	/* UNCHECKED */ OXTStringAppendFormat(*t_output, "==INCLUSIONS==\n");
	/* UNCHECKED */ OXTStringAppend(*t_output, *t_inclusions);

	// Clean up the loaded stack (need_remove = False since we didn't integrate it)
	OXTdispatcher->destroystack(t_stack, False);

	ctxt.SetTheResultToValue(*t_output);
}
