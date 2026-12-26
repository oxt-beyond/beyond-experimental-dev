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

#ifndef __MC_EXEC_PASTEBOARD__
#define __MC_EXEC_PASTEBOARD__

// Copy, paste, and drag and drop.

#include "exec-context.h"

////////////////////////////////////////////////////////////////////////////////

extern MCExecEnumTypeInfo *kMCPasteboardDragActionTypeInfo;
extern MCExecSetTypeInfo *kMCPasteboardAllowableDragActionsTypeInfo;

void MCPasteboardEvalClipboard(MCExecContext& ctxt, MCNameRef& r_string);
void MCPasteboardEvalClipboardKeys(MCExecContext& ctxt, MCStringRef& r_string);
void MCPasteboardEvalDropChunk(MCExecContext& ctxt, MCStringRef& r_string);
void MCPasteboardEvalDragDestination(MCExecContext& ctxt, MCStringRef& r_string);
void MCPasteboardEvalDragSource(MCExecContext& ctxt, MCStringRef& r_string);
void MCPasteboardEvalDragDropKeys(MCExecContext& ctxt, MCStringRef& r_string);

void MCPasteboardEvalRawClipboardKeys(MCExecContext& ctxt, MCStringRef& r_string);
void MCPasteboardEvalRawDragKeys(MCExecContext& ctxt, MCStringRef& r_string);
void MCPasteboardEvalFullClipboardKeys(MCExecContext& ctxt, MCStringRef& r_string);
void MCPasteboardEvalFullDragKeys(MCExecContext& ctxt, MCStringRef& r_string);

void MCPasteboardEvalIsAmongTheKeysOfTheClipboardData(MCExecContext& ctxt, MCNameRef p_key, bool& r_result);
void MCPasteboardEvalIsNotAmongTheKeysOfTheClipboardData(MCExecContext& ctxt, MCNameRef p_key, bool& r_result);
void MCPasteboardEvalIsAmongTheKeysOfTheDragData(MCExecContext& ctxt, MCNameRef p_key, bool& r_result);
void MCPasteboardEvalIsNotAmongTheKeysOfTheDragData(MCExecContext& ctxt, MCNameRef p_key, bool& r_result);

void MCPasteboardEvalIsAmongTheKeysOfTheRawClipboardData(MCExecContext& ctxt, MCNameRef p_key, bool& r_result);
void MCPasteboardEvalIsNotAmongTheKeysOfTheRawClipboardData(MCExecContext& ctxt, MCNameRef p_key, bool& r_result);
void MCPasteboardEvalIsAmongTheKeysOfTheRawDragData(MCExecContext& ctxt, MCNameRef p_key, bool& r_result);
void MCPasteboardEvalIsNotAmongTheKeysOfTheRawDragData(MCExecContext& ctxt, MCNameRef p_key, bool& r_result);
void MCPasteboardEvalIsAmongTheKeysOfTheFullClipboardData(MCExecContext& ctxt, MCNameRef p_key, bool& r_result);
void MCPasteboardEvalIsNotAmongTheKeysOfTheFullClipboardData(MCExecContext& ctxt, MCNameRef p_key, bool& r_result);
void MCPasteboardEvalIsAmongTheKeysOfTheFullDragData(MCExecContext& ctxt, MCNameRef p_key, bool& r_result);
void MCPasteboardEvalIsNotAmongTheKeysOfTheFullDragData(MCExecContext& ctxt, MCNameRef p_key, bool& r_result);

void MCPasteboardEvalDragSourceAsObject(MCExecContext& ctxt, MCObjectPtr& r_object);
void MCPasteboardEvalDragDestinationAsObject(MCExecContext& ctxt, MCObjectPtr& r_object);
void MCPasteboardEvalDropChunkAsObject(MCExecContext& ctxt, MCObjectPtr& r_object);

void MCPasteboardExecPaste(MCExecContext& ctxt);

void MCPasteboardExecCopy(MCExecContext& ctxt);
void MCPasteboardExecCopyTextToClipboard(MCExecContext& ctxt, MCObjectChunkPtr p_target);
void MCPasteboardExecCopyObjectsToClipboard(MCExecContext& ctxt, MCObjectPtr *p_targets, uindex_t p_target_count);
void MCPasteboardExecCut(MCExecContext& ctxt);
void MCPasteboardExecCutTextToClipboard(MCExecContext& ctxt, MCObjectChunkPtr p_target);
void MCPasteboardExecCutObjectsToClipboard(MCExecContext& ctxt, MCObjectPtr *p_targets, uindex_t p_target_count);

void MCPasteboardInitialize(void);
// Ends all the locks that scripts have made
void MCPasteboardUnlockClipboardFully(void);
void MCPasteboardExecLockClipboard(MCExecContext& ctxt);
void MCPasteboardExecUnlockClipboard(MCExecContext& ctxt);

void MCPasteboardGetAcceptDrop(MCExecContext& ctxt, bool& r_value);
void MCPasteboardSetAcceptDrop(MCExecContext& ctxt, bool p_value);
void MCPasteboardGetDragAction(MCExecContext& ctxt, intenum_t& r_value);
void MCPasteboardSetDragAction(MCExecContext& ctxt, intenum_t p_value);
void MCPasteboardGetDragImage(MCExecContext& ctxt, uinteger_t& r_value);
void MCPasteboardSetDragImage(MCExecContext& ctxt, uinteger_t p_value);
void MCPasteboardGetDragImageOffset(MCExecContext& ctxt, MCPoint*& r_value);
void MCPasteboardSetDragImageOffset(MCExecContext& ctxt, MCPoint *p_value);
void MCPasteboardGetAllowableDragActions(MCExecContext& ctxt, intset_t& r_value);
void MCPasteboardSetAllowableDragActions(MCExecContext& ctxt, intset_t p_value);

void MCPasteboardGetClipboardData(MCExecContext& ctxt, MCNameRef p_index, MCValueRef& r_data);
void MCPasteboardSetClipboardData(MCExecContext& ctxt, MCNameRef p_index, MCValueRef p_data);
void MCPasteboardGetRawClipboardData(MCExecContext& ctxt, MCNameRef p_index, MCValueRef& r_data);
void MCPasteboardSetRawClipboardData(MCExecContext& ctxt, MCNameRef p_index, MCValueRef p_data);
void MCPasteboardGetRawDragData(MCExecContext& ctxt, MCNameRef p_index, MCValueRef& r_data);
void MCPasteboardSetRawDragData(MCExecContext& ctxt, MCNameRef p_index, MCValueRef p_data);
void MCPasteboardGetFullClipboardData(MCExecContext& ctxt, MCNameRef p_index, MCValueRef& r_data);
void MCPasteboardSetFullClipboardData(MCExecContext& ctxt, MCNameRef p_index, MCValueRef p_data);
void MCPasteboardGetFullDragData(MCExecContext& ctxt, MCNameRef p_index, MCValueRef& r_data);
void MCPasteboardSetFullDragData(MCExecContext& ctxt, MCNameRef p_index, MCValueRef p_data);
void MCPasteboardGetDragData(MCExecContext& ctxt, MCNameRef p_index, MCValueRef& r_data);
void MCPasteboardSetDragData(MCExecContext& ctxt, MCNameRef p_index, MCValueRef p_data);
void MCPasteboardGetClipboardTextData(MCExecContext& ctxt, MCValueRef& r_data);
void MCPasteboardSetClipboardTextData(MCExecContext& ctxt, MCValueRef p_data);
void MCPasteboardGetRawClipboardTextData(MCExecContext& ctxt, MCValueRef& r_data);
void MCPasteboardSetRawClipboardTextData(MCExecContext& ctxt, MCValueRef p_data);
void MCPasteboardGetRawDragTextData(MCExecContext& ctxt, MCValueRef& r_data);
void MCPasteboardSetRawDragTextData(MCExecContext& ctxt, MCValueRef p_data);
void MCPasteboardGetFullClipboardTextData(MCExecContext& ctxt, MCValueRef& r_data);
void MCPasteboardSetFullClipboardTextData(MCExecContext& ctxt, MCValueRef p_data);
void MCPasteboardGetFullDragTextData(MCExecContext& ctxt, MCValueRef& r_data);
void MCPasteboardSetFullDragTextData(MCExecContext& ctxt, MCValueRef p_data);
void MCPasteboardGetDragTextData(MCExecContext& ctxt, MCValueRef& r_data);
void MCPasteboardSetDragTextData(MCExecContext& ctxt, MCValueRef p_data);

////////////////////////////////////////////////////////////////////////////////

#endif // __MC_EXEC_PASTEBOARD__
