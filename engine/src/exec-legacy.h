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

#ifndef __MC_EXEC_LEGACY__
#define __MC_EXEC_LEGACY__

// What is kept so that old stacks work.

#include "exec-context.h"

////////////////////////////////////////////////////////////////////////////////

void MCLegacyInitialize(void);
void MCLegacyFinalize(void);

// The textArrows, the lowResolutionTimers and the privateColors
bool MCLegacyUsesTextArrows(void);
bool MCLegacyUsesLowResolutionTimers(void);
bool MCLegacyUsesPrivateColors(void);

void MCLegacyEvalHasMemory(MCExecContext& ctxt, uinteger_t p_bytes, bool& r_bool);
void MCLegacyEvalHeapSpace(MCExecContext& ctxt, integer_t& r_bytes);
void MCLegacyEvalStackSpace(MCExecContext& ctxt, integer_t& r_bytes);
void MCLegacyEvalIsNumber(MCExecContext& ctxt, MCStringRef p_string, bool& r_bool);
void MCLegacyEvalLicensed(MCExecContext& ctxt, bool& r_licensed);
void MCLegacyEvalMenus(MCExecContext& ctxt, MCStringRef& r_string);
void MCLegacyEvalScreenType(MCExecContext& ctxt, MCNameRef& r_name);
void MCLegacyEvalScreenVendor(MCExecContext& ctxt, MCNameRef& r_name);
void MCLegacyEvalSelectedButtonOf(MCExecContext& ctxt, bool p_background, integer_t p_family, MCObjectPtr p_object, MCStringRef& r_string);
void MCLegacyEvalSelectedButton(MCExecContext& ctxt, bool p_background, integer_t p_family, MCStringRef& r_string);
void MCLegacyEvalTextHeightSum(MCExecContext& ctxt, MCObjectPtr p_object, integer_t& r_sum);
void MCLegacyEvalMenuObject(MCExecContext& ctxt, MCStringRef& r_object);

void MCLegacyExecDoInBrowser(MCExecContext& ctxt, MCStringRef p_script);
void MCLegacyExecCompactStack(MCExecContext& ctxt, MCStack *stack);

void MCLegacyExecDoMenu(MCExecContext& ctxt, MCStringRef p_option);

void MCLegacyExecLockColormap(MCExecContext& ctxt);
void MCLegacyExecUnlockColormap(MCExecContext& ctxt);

void MCLegacyExecImportEps(MCExecContext& ctxt, MCStringRef p_filename);
void MCLegacyExecImportHypercardStack(MCExecContext& ctxt, MCStringRef p_filename);

void MCLegacyGetRevRuntimeBehaviour(MCExecContext& ctxt, uinteger_t &r_value);
void MCLegacySetRevRuntimeBehaviour(MCExecContext& ctxt, uint4 p_value);
void MCLegacyGetHcImportStat(MCExecContext& ctxt, MCStringRef& r_value);
void MCLegacySetHcImportStat(MCExecContext& ctxt, MCStringRef p_value);
void MCLegacyGetScriptTextFont(MCExecContext& ctxt, MCStringRef& r_value);
void MCLegacySetScriptTextFont(MCExecContext& ctxt, MCStringRef p_value);
void MCLegacyGetScriptTextSize(MCExecContext& ctxt, uinteger_t &r_value);
void MCLegacySetScriptTextSize(MCExecContext& ctxt, uinteger_t p_value);

void MCLegacyGetStackFiles(MCExecContext& ctxt, MCStringRef& r_value);
void MCLegacySetStackFiles(MCExecContext& ctxt, MCStringRef value);

void MCLegacyGetMenuBar(MCExecContext& ctxt, MCStringRef& r_value);
// SN-2014-09-01: [[ Bug 13300 ]] Updated 'set the menubar' to have a (useless) setter at the global scope
void MCLegacySetMenuBar(MCExecContext& ctxt, MCStringRef p_value);

void MCLegacyGetEditMenus(MCExecContext& ctxt, bool& r_value);
void MCLegacySetEditMenus(MCExecContext& ctxt, bool value);

void MCLegacyGetTextAlign(MCExecContext& ctxt, MCValueRef& r_value);
void MCLegacySetTextAlign(MCExecContext& ctxt, MCValueRef value);
void MCLegacyGetTextFont(MCExecContext& ctxt, MCValueRef& r_value);
void MCLegacySetTextFont(MCExecContext& ctxt, MCValueRef value);
void MCLegacyGetTextHeight(MCExecContext& ctxt, MCValueRef& r_value);
void MCLegacySetTextHeight(MCExecContext& ctxt, MCValueRef value);
void MCLegacyGetTextSize(MCExecContext& ctxt, MCValueRef& r_value);
void MCLegacySetTextSize(MCExecContext& ctxt, MCValueRef value);
void MCLegacyGetTextStyle(MCExecContext& ctxt, MCValueRef& r_value);
void MCLegacySetTextStyle(MCExecContext& ctxt, MCValueRef value);

void MCLegacyGetBufferMode(MCExecContext& ctxt, MCStringRef& r_value);
void MCLegacySetBufferMode(MCExecContext& ctxt, MCStringRef p_value);
void MCLegacyGetMultiEffect(MCExecContext& ctxt, bool& r_value);
void MCLegacySetMultiEffect(MCExecContext& ctxt, bool p_value);

void MCLegacyGetPrintTextAlign(MCExecContext& ctxt, MCValueRef& r_value);
void MCLegacySetPrintTextAlign(MCExecContext& ctxt, MCValueRef value);
void MCLegacyGetPrintTextFont(MCExecContext& ctxt, MCValueRef& r_value);
void MCLegacySetPrintTextFont(MCExecContext& ctxt, MCValueRef value);
void MCLegacyGetPrintTextHeight(MCExecContext& ctxt, MCValueRef& r_value);
void MCLegacySetPrintTextHeight(MCExecContext& ctxt, MCValueRef value);
void MCLegacyGetPrintTextSize(MCExecContext& ctxt, MCValueRef& r_value);
void MCLegacySetPrintTextSize(MCExecContext& ctxt, MCValueRef value);
void MCLegacyGetPrintTextStyle(MCExecContext& ctxt, MCValueRef& r_value);
void MCLegacySetPrintTextStyle(MCExecContext& ctxt, MCValueRef value);

void MCLegacyGetEditScripts(MCExecContext& ctxt, MCValueRef& r_value);
void MCLegacySetEditScripts(MCExecContext& ctxt, MCValueRef p_value);
void MCLegacyGetColorWorld(MCExecContext& ctxt, MCValueRef& r_value);
void MCLegacySetColorWorld(MCExecContext& ctxt, MCValueRef p_value);
void MCLegacyGetAllowKeyInField(MCExecContext& ctxt, MCValueRef& r_value);
void MCLegacySetAllowKeyInField(MCExecContext& ctxt, MCValueRef p_value);
void MCLegacyGetAllowFieldRedraw(MCExecContext& ctxt, MCValueRef& r_value);
void MCLegacySetAllowFieldRedraw(MCExecContext& ctxt, MCValueRef p_value);
void MCLegacyGetRemapColor(MCExecContext& ctxt, MCValueRef& r_value);
void MCLegacySetRemapColor(MCExecContext& ctxt, MCValueRef p_value);

void MCLegacyGetUserLevel(MCExecContext& ctxt, uinteger_t& r_value);
void MCLegacySetUserLevel(MCExecContext& ctxt, uinteger_t p_value);
void MCLegacyGetUserModify(MCExecContext& ctxt, bool& r_value);
void MCLegacySetUserModify(MCExecContext& ctxt, bool p_value);

void MCLegacyGetLockColormap(MCExecContext& ctxt, bool& r_value);
void MCLegacySetLockColormap(MCExecContext& ctxt, bool p_value);
void MCLegacyGetPrivateColors(MCExecContext& ctxt, bool& r_value);
void MCLegacySetPrivateColors(MCExecContext& ctxt, bool p_value);

void MCLegacyGetLongWindowTitles(MCExecContext& ctxt, bool& r_value);
void MCLegacySetLongWindowTitles(MCExecContext& ctxt, bool p_value);
void MCLegacyGetBlindTyping(MCExecContext& ctxt, bool& r_value);
void MCLegacySetBlindTyping(MCExecContext& ctxt, bool p_value);
void MCLegacyGetPowerKeys(MCExecContext& ctxt, bool& r_value);
void MCLegacySetPowerKeys(MCExecContext& ctxt, bool p_value);
void MCLegacyGetTextArrows(MCExecContext& ctxt, bool& r_value);
void MCLegacySetTextArrows(MCExecContext& ctxt, bool p_value);
void MCLegacyGetColormap(MCExecContext& ctxt, MCStringRef& r_value);
void MCLegacySetColormap(MCExecContext& ctxt, MCStringRef p_value);
void MCLegacyGetNoPixmaps(MCExecContext& ctxt, bool& r_value);
void MCLegacySetNoPixmaps(MCExecContext& ctxt, bool p_value);
void MCLegacyGetLowResolutionTimers(MCExecContext& ctxt, bool& r_value);
void MCLegacySetLowResolutionTimers(MCExecContext& ctxt, bool p_value);

void MCLegacyGetVcSharedMemory(MCExecContext& ctxt, bool& r_value);
void MCLegacySetVcSharedMemory(MCExecContext& ctxt, bool p_value);
void MCLegacyGetVcPlayer(MCExecContext& ctxt, MCStringRef& r_value);
void MCLegacySetVcPlayer(MCExecContext& ctxt, MCStringRef p_value);
void MCLegacyGetSoundChannel(MCExecContext& ctxt, uinteger_t& r_value);
void MCLegacySetSoundChannel(MCExecContext& ctxt, uinteger_t p_value);
void MCLegacyGetLzwKey(MCExecContext& ctxt, MCStringRef& r_value);
void MCLegacySetLzwKey(MCExecContext& ctxt, MCStringRef p_value);

void MCLegacyGetMultiple(MCExecContext& ctxt, bool& r_value);
void MCLegacySetMultiple(MCExecContext& ctxt, bool p_value);
void MCLegacyGetMultiSpace(MCExecContext& ctxt, uinteger_t& r_value);
void MCLegacySetMultiSpace(MCExecContext& ctxt, uinteger_t p_value);

////////////////////////////////////////////////////////////////////////////////

#endif // __MC_EXEC_LEGACY__
