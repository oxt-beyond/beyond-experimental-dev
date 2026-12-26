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
#include "mcio.h"

#include "mcerror.h"
#include "exec-keywords.h"
#include "globals.h"
#include "util.h"
#include "menustate.h"
#include "mode.h"
#include "uidc.h"
#include "stack.h"
#include "param.h"
#include "debug.h"
#include "card.h"
#include "group.h"

#include "exec.h"
#include "hc.h"
#include "eps.h"
#include "aclip.h"
#include "vclip.h"

////////////////////////////////////////////////////////////////////////////////

#define HEAP_SPACE  1000000
#define STACK_SPACE  1000000

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: the settings of old stacks. Most of them the engine only keeps: a
// script sets one and reads it back, and nothing else comes of it. They are made
// as the engine starts and last until it ends, and the thread that runs scripts is
// the only one that uses them.
struct MCLegacySettings
{
	// Three that the engine reads (MCLegacyUses..., below)
	bool text_arrows = true;
	bool low_resolution_timers = false;
	bool private_colors = false;

	// The revRuntimeBehaviour, whose bits asked for accurate conversions of
	// Unicode (1), accurate input of it (2) and windows without it (4),
	// before the engine used Unicode everywhere
	uint4 runtime_behaviour = 0;

	// HyperCard's
	uint2 user_level = 8;
	bool blind_typing = true;
	bool power_keys = true;
	bool long_window_titles = false;
	MCStringRef script_text_font = nil;
	uint2 script_text_size = 0;

	// Those of MetaCard's engine for X11, for its screens of 256 colors and
	// its players of sounds and video clips
	bool colormap_locked = false;
	bool no_pixmaps = false;
	uint2 sound_channel = 0;
	bool vc_shared_memory = false;
	MCStringRef vc_player = nil;

	// Those of a paint tool that drew many shapes with one drag
	bool multiple = false;
	uint2 multi_space = 1;
};

static MCLegacySettings s_settings;

void MCLegacyInitialize(void)
{
	s_settings = MCLegacySettings();
	s_settings . script_text_font = MCValueRetain(kMCEmptyString);
#ifdef _LINUX_DESKTOP
	s_settings . vc_player = MCValueRetain(MCSTR("xanim"));
#else
	s_settings . vc_player = MCValueRetain(kMCEmptyString);
#endif
}

void MCLegacyFinalize(void)
{
	MCValueRelease(s_settings . script_text_font);
	MCValueRelease(s_settings . vc_player);
	s_settings = MCLegacySettings();
}

bool MCLegacyUsesTextArrows(void)
{
	return s_settings . text_arrows;
}

bool MCLegacyUsesLowResolutionTimers(void)
{
	return s_settings . low_resolution_timers;
}

bool MCLegacyUsesPrivateColors(void)
{
	return s_settings . private_colors;
}

////////////////////////////////////////////////////////////////////////////////

void MCLegacyExecCompactStack(MCExecContext& ctxt, MCStack *p_stack)
{
	p_stack->compact();
}


void MCLegacyEvalHasMemory(MCExecContext& ctxt, uinteger_t p_bytes, bool& r_bool)
{
	char *t_buffer = nil;
	r_bool = nil != (t_buffer = (char*)malloc(p_bytes));
	free(t_buffer);
}

//////////

void MCLegacyEvalHeapSpace(MCExecContext& ctxt, integer_t& r_bytes)
{
	r_bytes = HEAP_SPACE;
}

//////////

void MCLegacyEvalStackSpace(MCExecContext& ctxt, integer_t& r_bytes)
{
	r_bytes = STACK_SPACE;
}

////////////////////////////////////////////////////////////////////////////////

void MCLegacyEvalIsNumber(MCExecContext& ctxt, MCStringRef p_string, bool& r_bool)
{
	real64_t t_real;
	r_bool = MCTypeConvertStringToReal(p_string, t_real);
}

////////////////////////////////////////////////////////////////////////////////

void MCLegacyEvalLicensed(MCExecContext& ctxt, bool& r_licensed)
{
	r_licensed = MCModeGetLicensed();
}

////////////////////////////////////////////////////////////////////////////////

void MCLegacyEvalMenus(MCExecContext& ctxt, MCStringRef& r_string)
{
	r_string = MCValueRetain(kMCEmptyString);
}

////////////////////////////////////////////////////////////////////////////////

void MCLegacyEvalScreenType(MCExecContext& ctxt, MCNameRef& r_name)
{
	switch (MCscreen->getvclass())
	{
	case StaticGray:
		r_name = MCValueRetain(MCN_staticgray);
		break;
	case GrayScale:
		r_name = MCValueRetain(MCN_grayscale);
		break;
	case StaticColor:
		r_name = MCValueRetain(MCN_staticcolor);
		break;
	case PseudoColor:
		r_name = MCValueRetain(MCN_pseudocolor);
		break;
	case TrueColor:
		r_name = MCValueRetain(MCN_truecolor);
		break;
	case DirectColor:
		r_name = MCValueRetain(MCN_directcolor);
		break;
	}
}

void MCLegacyEvalScreenVendor(MCExecContext& ctxt, MCNameRef& r_name)
{
	r_name = MCValueRetain(MCscreen->getvendorname());
}

////////////////////////////////////////////////////////////////////////////////

void MCLegacyEvalSelectedButtonOf(MCExecContext& ctxt, bool p_background, integer_t p_family, MCObjectPtr p_object, MCStringRef& r_string)
{
	MCCard *cptr;

	switch (p_object . object -> gettype())
	{
	case CT_CARD:
		cptr = (MCCard *)p_object . object;
		break;
	case CT_STACK:
		{
			MCStack *sptr = (MCStack *)p_object . object;
			cptr = sptr->getchild(CT_THIS, kMCEmptyString, CT_CARD);
		}
		break;
	default:
		ctxt.LegacyThrow(EE_SELECTEDBUTTON_BADPARENT);
		return;
	}

	if (cptr->selectedbutton(p_family, p_background, r_string))
		return;

	ctxt.Throw();
}

void MCLegacyEvalSelectedButton(MCExecContext& ctxt, bool p_background, integer_t p_family, MCStringRef& r_string)
{
	MCCard *cptr;
	cptr = MCdefaultstackptr->getchild(CT_THIS, kMCEmptyString, CT_CARD);

	if (cptr->selectedbutton(p_family, p_background, r_string))
		return;

	ctxt . Throw();
}
////////////////////////////////////////////////////////////////////////////////

void MCLegacyEvalTextHeightSum(MCExecContext& ctxt, MCObjectPtr p_object, integer_t& r_sum)
{
	p_object . object -> getintprop(ctxt, 0, P_FORMATTED_HEIGHT, False, r_sum);
}

////////////////////////////////////////////////////////////////////////////////

void MCLegacyEvalMenuObject(MCExecContext& ctxt, MCStringRef& r_object)
{
	MCObject *t_object;
	t_object = MCMenusGetMenuObject();
	if (t_object == nil)
	{
		r_object = (MCStringRef)MCValueRetain(kMCEmptyString);
		return;
	}

	t_object -> getstringprop(ctxt, 0, P_NAME, False, r_object);
}

////////////////////////////////////////////////////////////////////////////////

void MCLegacyExecDoInBrowser(MCExecContext& ctxt, MCStringRef p_script)
{
	if (MCModeExecuteScriptInBrowser(p_script) == ES_NORMAL)
		return;

	ctxt . Throw();
}

////////////////////////////////////////////////////////////////////////////////

typedef struct
{
	const char *token;
	const char *command;
}
DT;

static const DT domenu_table[] = {
                               {"new stack...", "create stack\n\
                                set the mainStack of the topStack to \"Home\"\n\
                                modal \"Stack Properties\""},
                               {"open stack...", "answer file \"Choose a stack to open...\"\n\
                                if it is not empty then\n\
                                set the cursor to watch\n\
                                topLevel it\n\
                                end if"},
                               {"close stack", "close this stack"},
                               {"compact stack", "compact stack"},
                               {"print card", "print this card"},
                               {"print stack...", "print this stack"},
                               {"quit hypercard", "quit"},
                               {"quit", "quit"},
                               {"undo", "undo"},
                               {"cut", "cut"},
                               {"copy", "copy"},
                               {"paste", "paste"},
                               {"new card", "create card"},
                               {"delete card", "delete this card"},
                               {"cut card", "cut this card"},
                               {"copy card", "copy this card"},
                               {"background", "edit background"},
                               {"back", "go back"},
                               {"home", "go home"},
                               {"help", "help"},
                               {"recent", "go recent"},
                               {"first", "go to first card"},
                               {"prev", "go to prev card"},
                               {"next", "go to next card"},
                               {"last", "go to last card"},
                               {"find...", "modeless \"Find\""},
                               {"message", "modeless \"Message Box\""},
                               {"bring closer", "set the layer of the selobj to the layer of the selobj+1"},
                               {"send farther", "set the layer of the selobj to the layer of the selobj-1"},
                               {"new button", "create button"},
                               {"new field", "create field"},
                               {"new background", "create background"},
                           };

/* doMenu items
About Hypercard..., New Stack..., Open Stack..., Close Stack, Save A
Copy..., Compact Stack, Protect Stack..., Delete Stack..., Page
Setup..., Print Field..., Print Card, Print Stack..., Print Report...,
Quit Hypercard, Undo, Cut, Copy, Paste, New Card, Delete Card, Cut
Card, Copy Card, Text Style..., Background, Icon..., Back, Home, Help,
recent, First, Prev, Next, Last, Find..., Message, Scroll, Next
Window, Button Info..., Field Info..., Card Info..., Bkgnd Info...,
Stack Info..., Bring Closer, Send Farther, New Button, New Field, New
Background, Plain, Bold, Italic, Underline, Outline, Shadow, Condense,
Extend, Group, Other..., Select, Select All, Fill, Invert, Pickup,
Darken, Lighten, Trace Edges, Rotate Left, Rotate Right, Flip
Vertical, Flip Horizontal, Opaque, Transparent, Keep, Revert, grid,
Fatbits, Power Keys, Line Size..., brush Shape..., Edit pattern...,
Polygon Sides..., Draw filled, Draw centered, Draw multiple, Rotate,
Slant, distort, Perspective, Import Paint..., Export Paint..., New
Icon, Close Icon Editor, Duplicate Icon, Cut Icon, Copy Icon, Erase,
Frame, Gray, Mirror Horizontal, Mirror Vertical, Rotate 90, Shadow,
Delete Report, Cut Report, Copy Report, Report Items..., Report
Name..., New Report, New Item, Item Info..., Close Script, Save
Script, Revert To Saved, Print Script, Find Again, Find Selection,
Scroll To Selection, Replace..., Replace Again, Comment, Uncomment,
Set Checkpoint, Step, Step Into, Trace, Go, Trace Delay..., Abort,
Variable Watcher, Message Watcher
*/

void MCLegacyExecDoMenu(MCExecContext& ctxt, MCStringRef p_option)
{
	// OXT-Beyond: in a stack whose hyperTalkCompatible is true, doMenu is
	//   first a message, as in HyperCard: sent to the object whose handler
	//   runs it, with the item as its parameter. The item below runs only
	//   if no handler takes the message or one passes it.
	//   It is sent whether or not messages are locked, as a command's
	//   message was in HyperCard, where lockMessages kept back only
	//   HyperCard's own messages (openCard, closeCard...): a script that
	//   locked them to copy and paste cards still had its doMenu handlers
	//   see the menu items it chose. So it is dispatched (MCObject::dispatch,
	//   which, unlike message, does not stop at the lock), and the handlers
	//   run with messages still locked, as HyperCard ran them; the
	//   dispatch command would unlock them for its handlers.
	//   And they run with the default stack as it is, as a command's
	//   message runs: HyperCard's menu items acted on the card a script had
	//   gone to ("go home", then "doMenu "Paste Button"" put the button it
	//   had copied on Home's card), where a dispatch that made the
	//   script's own stack the default, as send does, had the HyperCard
	//   Library's doMenu paste it, or make a "New Button", on the script's
	//   own card instead.
	MCObject *t_object = ctxt . GetObject();
	if (t_object != nil && t_object -> getstack() -> ishypertalkcompatible())
	{
		MCParameter t_item;
		t_item . setvalueref_argument(p_option);

		Boolean t_added = False;
		if (MCnexecutioncontexts < MAX_CONTEXTS)
		{
			MCexecutioncontexts[MCnexecutioncontexts++] = &ctxt;
			t_added = True;
		}
		// The abort key and exit to top stop it as they stopped the message.
		Exec_stat t_stat = ES_NOT_HANDLED;
		if (MCscreen -> abortkey())
		{
			MCerrorptr = t_object;
			t_stat = ES_ERROR;
		}
		else if (!MCexitall)
			t_stat = t_object -> dispatch(HT_MESSAGE, MCNAME("doMenu"), &t_item, false);
		if (t_added)
			MCnexecutioncontexts--;

		if (t_stat == ES_ERROR)
		{
			ctxt . Throw();
			return;
		}
		if (t_stat != ES_NOT_HANDLED && t_stat != ES_PASS)
			return;
	}

	uint2 size = ELEMENTS(domenu_table);
	bool t_success = false;
	while(size--)
	{
		if (MCStringIsEqualToCString(p_option, domenu_table[size].token, kMCCompareCaseless))
		{
			t_success = true;
			break;
		}
	}
	if (t_success)
    {
        MCAutoStringRef t_command;
        /* UNCHECKED */ MCStringCreateWithCString(domenu_table[size].command, &t_command);
		ctxt . GetObject()->domess(*t_command);
    }
	else
	{
		MCAutoStringRef t_result;
		MCStringFormat(&t_result, "doMenu \"%@\" not implemented", p_option);
		ctxt . SetTheResultToValue(*t_result);
	}
}

////////////////////////////////////////////////////////////////////////////////

void MCLegacyExecLockColormap(MCExecContext& ctxt)
{
	s_settings . colormap_locked = true;
}

void MCLegacyExecUnlockColormap(MCExecContext& ctxt)
{
	s_settings . colormap_locked = false;
}

////////////////////////////////////////////////////////////////////////////////

void MCLegacyExecImport(MCExecContext& ctxt, MCStringRef p_filename, bool p_is_stack)
{
	if (!ctxt . EnsureDiskAccessIsAllowed())
		return;

	if (!p_is_stack && MCdefaultstackptr->islocked())
	{
		ctxt . LegacyThrow(EE_IMPORT_LOCKED);
		return;
	}

	MCU_watchcursor(ctxt.GetObject()->getstack(), True);
    
	IO_handle t_stream;
	if ((t_stream = MCS_open(p_filename, kMCOpenFileModeRead, True, False, 0)) != NULL)
    {
        if (p_is_stack)
        {
            MCStack *t_stack;
            if (hc_import(p_filename, t_stream, t_stack) == IO_NORMAL)
            {
                t_stack->open();
            }
            else
            {
                ctxt . LegacyThrow(EE_IMPORT_CANTREAD);
            }
        }
        else
        {
            MCEPS *eptr = new (nothrow) MCEPS;
            if (eptr->import(p_filename, t_stream))
            {
                eptr->setparent(MCdefaultstackptr);
                eptr->attach(OP_CENTER, false);
            }
            else
            {
                delete eptr;
                ctxt . LegacyThrow(EE_IMPORT_CANTREAD);
            }
        }
        
        MCS_close(t_stream);
    }
    else
    {
		ctxt . LegacyThrow(EE_IMPORT_CANTOPEN);
	}
	// MW-2007-12-17: [[ Bug 266 ]] The watch cursor must be reset before we
	//   return back to the caller.
	MCU_unwatchcursor(ctxt . GetObject()->getstack(), True);
}

void MCLegacyExecImportEps(MCExecContext& ctxt, MCStringRef p_filename)
{
	MCLegacyExecImport(ctxt, p_filename, false);
}
void MCLegacyExecImportHypercardStack(MCExecContext& ctxt, MCStringRef p_filename)
{
	MCLegacyExecImport(ctxt, p_filename, true);
}

////////////////////////////////////////////////////////////////////////////////

void MCLegacyGetRevRuntimeBehaviour(MCExecContext& ctxt, uinteger_t &r_value)
{
	r_value = s_settings . runtime_behaviour;
}
void MCLegacySetRevRuntimeBehaviour(MCExecContext& ctxt, uint4 p_value)
{
	s_settings . runtime_behaviour = p_value;
}

void MCLegacyGetHcImportStat(MCExecContext& ctxt, MCStringRef& r_value)
{
	r_value = MCValueRetain(MCHyperCardGetImportStatus());
}

void MCLegacySetHcImportStat(MCExecContext& ctxt, MCStringRef p_value)
{
	MCHyperCardSetImportStatus(p_value);
}

void MCLegacyGetScriptTextFont(MCExecContext& ctxt, MCStringRef& r_value)
{
	r_value = MCValueRetain(s_settings . script_text_font);
}

void MCLegacySetScriptTextFont(MCExecContext& ctxt, MCStringRef p_value)
{
	MCValueAssign(s_settings . script_text_font, p_value);
}

void MCLegacyGetScriptTextSize(MCExecContext& ctxt, uinteger_t &r_value)
{
	r_value = s_settings . script_text_size;
}

void MCLegacySetScriptTextSize(MCExecContext& ctxt, uinteger_t p_value)
{
	s_settings . script_text_size = p_value;
}

void MCLegacyGetStackFiles(MCExecContext& ctxt, MCStringRef& r_value)
{
	r_value = (MCStringRef)MCValueRetain(kMCEmptyString);
}

void MCLegacySetStackFiles(MCExecContext& ctxt, MCStringRef p_value)
{
}

void MCLegacyGetMenuBar(MCExecContext& ctxt, MCStringRef& r_value)
{
	MCGroup *t_menubar;
	t_menubar = MCMenusGetMenubar();
	if (t_menubar == nil)
		r_value = (MCStringRef)MCValueRetain(kMCEmptyString);
	else
		t_menubar -> getstringprop(ctxt, 0, P_LONG_NAME, False, r_value);
}

// SN-2014-09-01: [[ Bug 13300 ]] Updated 'set the menubar' to have a (useless) setter at the global scope
void MCLegacySetMenuBar(MCExecContext& ctxt, MCStringRef p_value)
{
}

void MCLegacyGetEditMenus(MCExecContext& ctxt, bool& r_value)
{
	r_value = true;
}

void MCLegacySetEditMenus(MCExecContext& ctxt, bool p_value)
{
}

void MCLegacyGetTextAlign(MCExecContext& ctxt, MCValueRef& r_value)
{
	r_value = (MCStringRef)MCValueRetain(kMCEmptyString);
}

void MCLegacySetTextAlign(MCExecContext& ctxt, MCValueRef value)
{
}

void MCLegacyGetTextFont(MCExecContext& ctxt, MCValueRef& r_value)
{
	r_value = (MCStringRef)MCValueRetain(kMCEmptyString);
}

void MCLegacySetTextFont(MCExecContext& ctxt, MCValueRef value)
{
}

void MCLegacyGetTextHeight(MCExecContext& ctxt, MCValueRef& r_value)
{
	r_value = (MCStringRef)MCValueRetain(kMCEmptyString);
}

void MCLegacySetTextHeight(MCExecContext& ctxt, MCValueRef value)
{
}

void MCLegacyGetTextSize(MCExecContext& ctxt, MCValueRef& r_value)
{
	r_value = (MCStringRef)MCValueRetain(kMCEmptyString);
}

void MCLegacySetTextSize(MCExecContext& ctxt, MCValueRef value)
{
}

void MCLegacyGetTextStyle(MCExecContext& ctxt, MCValueRef& r_value)
{
	r_value = (MCStringRef)MCValueRetain(kMCEmptyString);
}

void MCLegacySetTextStyle(MCExecContext& ctxt, MCValueRef value)
{
}

////////////////////////////////////////////////////////////////////////////////

void MCLegacyGetBufferMode(MCExecContext& ctxt, MCStringRef& r_value)
{
	if (MCStringCreateWithCString("millions", r_value))
		return;

	ctxt . Throw();
}

void MCLegacySetBufferMode(MCExecContext& ctxt, MCStringRef p_value)
{
}

void MCLegacyGetMultiEffect(MCExecContext& ctxt, bool& r_value)
{
	r_value = false;
}

void MCLegacySetMultiEffect(MCExecContext& ctxt, bool p_value)
{
}

void MCLegacyGetPrintTextAlign(MCExecContext& ctxt, MCValueRef& r_value)
{
	r_value = (MCStringRef)MCValueRetain(kMCEmptyString);
}

void MCLegacySetPrintTextAlign(MCExecContext& ctxt, MCValueRef value)
{
}

void MCLegacyGetPrintTextFont(MCExecContext& ctxt, MCValueRef& r_value)
{
	r_value = (MCStringRef)MCValueRetain(kMCEmptyString);
}

void MCLegacySetPrintTextFont(MCExecContext& ctxt, MCValueRef value)
{
}

void MCLegacyGetPrintTextHeight(MCExecContext& ctxt, MCValueRef& r_value)
{
	r_value = (MCStringRef)MCValueRetain(kMCEmptyString);
}

void MCLegacySetPrintTextHeight(MCExecContext& ctxt, MCValueRef value)
{
}

void MCLegacyGetPrintTextSize(MCExecContext& ctxt, MCValueRef& r_value)
{
	r_value = (MCStringRef)MCValueRetain(kMCEmptyString);
}

void MCLegacySetPrintTextSize(MCExecContext& ctxt, MCValueRef value)
{
}

void MCLegacyGetPrintTextStyle(MCExecContext& ctxt, MCValueRef& r_value)
{
	r_value = (MCStringRef)MCValueRetain(kMCEmptyString);
}

void MCLegacySetPrintTextStyle(MCExecContext& ctxt, MCValueRef value)
{
}

// OXT-Beyond: these five, kept for the scripts of SuperCard, take any value,
// true or false or not, and each keeps its own
void MCLegacyGetEditScripts(MCExecContext& ctxt, MCValueRef& r_value)
{
	r_value = MCValueRetain(kMCTrue);
}

void MCLegacySetEditScripts(MCExecContext& ctxt, MCValueRef p_value)
{
}

void MCLegacyGetColorWorld(MCExecContext& ctxt, MCValueRef& r_value)
{
	r_value = MCValueRetain(MCscreen->getdepth() > 1 ? kMCTrue : kMCFalse);
}

void MCLegacySetColorWorld(MCExecContext& ctxt, MCValueRef p_value)
{
}

void MCLegacyGetAllowKeyInField(MCExecContext& ctxt, MCValueRef& r_value)
{
	r_value = MCValueRetain(kMCTrue);
}

void MCLegacySetAllowKeyInField(MCExecContext& ctxt, MCValueRef p_value)
{
}

void MCLegacyGetAllowFieldRedraw(MCExecContext& ctxt, MCValueRef& r_value)
{
	r_value = MCValueRetain(kMCFalse);
}

void MCLegacySetAllowFieldRedraw(MCExecContext& ctxt, MCValueRef p_value)
{
}

void MCLegacyGetRemapColor(MCExecContext& ctxt, MCValueRef& r_value)
{
	r_value = MCValueRetain(kMCTrue);
}

void MCLegacySetRemapColor(MCExecContext& ctxt, MCValueRef p_value)
{
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: HyperCard's userLevel went from 1 (browsing) to 5
//   (scripting), and its stacks test for 5 ("if the userLevel is 5 then
//   pass doMenu") or name a button by it ("UserLevel" && the userLevel),
//   which this engine's 8, a level no HyperCard had, made false or no such
//   button. In a HyperCard stack (MCExecContext::IsHyperTalkCompatible) a
//   userLevel above 5 reads as 5, HyperCard's highest; it is kept as it
//   was set, which every other stack reads
void MCLegacyGetUserLevel(MCExecContext& ctxt, uinteger_t& r_value)
{
	r_value = s_settings . user_level;
	if (r_value > 5 && ctxt . IsHyperTalkCompatible())
		r_value = 5;
}

void MCLegacySetUserLevel(MCExecContext& ctxt, uinteger_t p_value)
{
	s_settings . user_level = p_value;
}

// The userModify is always true, whatever a script sets it to
void MCLegacyGetUserModify(MCExecContext& ctxt, bool& r_value)
{
	r_value = true;
}

void MCLegacySetUserModify(MCExecContext& ctxt, bool p_value)
{
}

void MCLegacyGetLockColormap(MCExecContext& ctxt, bool& r_value)
{
	r_value = s_settings . colormap_locked;
}

void MCLegacySetLockColormap(MCExecContext& ctxt, bool p_value)
{
	s_settings . colormap_locked = p_value;
}

void MCLegacyGetPrivateColors(MCExecContext& ctxt, bool& r_value)
{
	r_value = s_settings . private_colors;
}

void MCLegacySetPrivateColors(MCExecContext& ctxt, bool p_value)
{
	s_settings . private_colors = p_value;
}

////////////////////////////////////////////////////////////////////////////////

void MCLegacyGetLongWindowTitles(MCExecContext& ctxt, bool& r_value)
{
	r_value = s_settings . long_window_titles;
}

void MCLegacySetLongWindowTitles(MCExecContext& ctxt, bool p_value)
{
	s_settings . long_window_titles = p_value;
}

void MCLegacyGetBlindTyping(MCExecContext& ctxt, bool& r_value)
{
	r_value = s_settings . blind_typing;
}

void MCLegacySetBlindTyping(MCExecContext& ctxt, bool p_value)
{
	s_settings . blind_typing = p_value;
}

void MCLegacyGetPowerKeys(MCExecContext& ctxt, bool& r_value)
{
	r_value = s_settings . power_keys;
}

void MCLegacySetPowerKeys(MCExecContext& ctxt, bool p_value)
{
	s_settings . power_keys = p_value;
}

void MCLegacyGetTextArrows(MCExecContext& ctxt, bool& r_value)
{
	r_value = s_settings . text_arrows;
}

void MCLegacySetTextArrows(MCExecContext& ctxt, bool p_value)
{
	s_settings . text_arrows = p_value;
}

void MCLegacyGetColormap(MCExecContext& ctxt, MCStringRef& r_value)
{
	if (MCStringCreateWithCString("fixed", r_value))
		return;

	ctxt . Throw();
}
void MCLegacySetColormap(MCExecContext& ctxt, MCStringRef p_value)
{
	// NO OP
}

void MCLegacyGetNoPixmaps(MCExecContext& ctxt, bool& r_value)
{
	r_value = s_settings . no_pixmaps;
}

void MCLegacySetNoPixmaps(MCExecContext& ctxt, bool p_value)
{
	s_settings . no_pixmaps = p_value;
}

void MCLegacyGetLowResolutionTimers(MCExecContext& ctxt, bool& r_value)
{
	r_value = s_settings . low_resolution_timers;
}

void MCLegacySetLowResolutionTimers(MCExecContext& ctxt, bool p_value)
{
	s_settings . low_resolution_timers = p_value;
}

////////////////////////////////////////////////////////////////////////////////

void MCLegacyGetVcSharedMemory(MCExecContext& ctxt, bool& r_value)
{
	r_value = s_settings . vc_shared_memory;
}

void MCLegacySetVcSharedMemory(MCExecContext& ctxt, bool p_value)
{
	s_settings . vc_shared_memory = p_value;
}

void MCLegacyGetVcPlayer(MCExecContext& ctxt, MCStringRef& r_value)
{
	r_value = MCValueRetain(s_settings . vc_player);
}

void MCLegacySetVcPlayer(MCExecContext& ctxt, MCStringRef p_value)
{
	MCValueAssign(s_settings . vc_player, p_value);
}

////////////////////////////////////////////////////////////////////////////////

void MCLegacyGetSoundChannel(MCExecContext& ctxt, uinteger_t& r_value)
{
	r_value = s_settings . sound_channel;
}

void MCLegacySetSoundChannel(MCExecContext& ctxt, uinteger_t p_value)
{
	s_settings . sound_channel = p_value;
}

// OXT-Beyond: the lzwKey took a key that let MetaCard pack GIF files by LZW,
// whose patents have ended. It takes any text still, and is always empty
void MCLegacyGetLzwKey(MCExecContext& ctxt, MCStringRef& r_value)
{
	r_value = MCValueRetain(kMCEmptyString);
}

void MCLegacySetLzwKey(MCExecContext& ctxt, MCStringRef p_value)
{
}

void MCLegacyGetMultiple(MCExecContext& ctxt, bool& r_value)
{
	r_value = s_settings . multiple;
}

void MCLegacySetMultiple(MCExecContext& ctxt, bool p_value)
{
	s_settings . multiple = p_value;
}

void MCLegacyGetMultiSpace(MCExecContext& ctxt, uinteger_t& r_value)
{
	r_value = s_settings . multi_space;
}

void MCLegacySetMultiSpace(MCExecContext& ctxt, uinteger_t p_value)
{
	s_settings . multi_space = p_value;
}
