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
#include "clipboard.h"
#include "dragdrop.h"
#include "field.h"
#include "language-host.h"
#include "stack.h"
#include "card.h"

#include "exec.h"
#include "dispatch.h"
#include "image.h"
#include "stacklst.h"
#include "sellst.h"
#include "chunk.h"
#include "oxterror.h"

#include "raw-clipboard.h"
#include "nomemory.h"

////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////////////
//
//  Enumeration:
//    OXTTransferType
//
//  Type:
//    Platform independent enumeration
//
//  Description:
//    The OXTTransferType enumeration describes the type of data that is being
//    passed around in the transfer mechanism.
//
//    The types are as follows:
//      - TEXT: a string of single byte per character characters in native text
//        encoding (ISO8859-1 on UNIX, MacRoman on Mac OS X, CP-1252 on Windows)
//      - UNICODE_TEXT: a string of UTF-16 codepoints in native byte-order
//      - STYLED_TEXT: a LiveCode styled-text pickle
//      - RTF_TEXT: a string of single byte per character characters in native
//        encoding describing text formatted as RTF. Note this format can also
//        contain unicode characters though the appropriate RTF escaping
//        mechanism.
//      - HTML_TEXT: a string of single byte per character characters in native
//        encoding, describing text formatted as RHTML. Note this format can
//        also contain unicode characters through the appropriate RTF escaping
//        mechanism.
//      - IMAGE: a binary data stream containing a PNG, JPEG or GIF image.
//      - FILES: a return-separated list of files in LiveCode path format
//        encoded in native text encoding.
//      - PRIVATE: a binary data stream
//      - OBJECTS: a sequence of LiveCode object pickles.
//
//    These types are classified into the following classes:
//      - text: TEXT, UNICODE_TEXT, STYLED_TEXT, RTF_TEXT, HTML_TEXT
//      - image: IMAGE
//      - files: FILES
//      - private: PRIVATE
//      - objects: OBJECTS
//
//    The RTF_TEXT and HTML_TEXT types are considered to be part of an
//    additional class 'derived'.
//
//    The derived types and PRIVATE type are never passed to a method of
//    OXTScreenDC and as such lower-level interfaces need not take them into
//    account.
//
enum OXTTransferType
{
    TRANSFER_TYPE_NULL,
    
    TRANSFER_TYPE_TEXT,
    TRANSFER_TYPE_UNICODE_TEXT,
    TRANSFER_TYPE_STYLED_TEXT,
    TRANSFER_TYPE_STYLED_TEXT_ARRAY,
    TRANSFER_TYPE_RTF_TEXT,
    TRANSFER_TYPE_HTML_TEXT,
    
    TRANSFER_TYPE_IMAGE,
    TRANSFER_TYPE_FILES,
    TRANSFER_TYPE_PRIVATE,
    TRANSFER_TYPE_OBJECTS,
    
    // The following transfer types only apply for the full{clipboard,drag}Data
    TRANSFER_TYPE_RTF,
    TRANSFER_TYPE_HTML,
    TRANSFER_TYPE_PNG,
    TRANSFER_TYPE_GIF,
    TRANSFER_TYPE_JPEG,
	TRANSFER_TYPE_BMP,
	TRANSFER_TYPE_WIN_METAFILE,
	TRANSFER_TYPE_WIN_ENH_METAFILE,
};

////////////////////////////////////////////////////////////////////////////////

static OXTExecEnumTypeElementInfo _kOXTPasteboardDragActionElementInfo[] =
{
	{ "none", DRAG_ACTION_NONE, false },
	{ "move", DRAG_ACTION_MOVE, false },
	{ "copy", DRAG_ACTION_COPY, false },
	{ "link", DRAG_ACTION_LINK, false },
};

static OXTExecEnumTypeInfo _kOXTPasteboardDragActionTypeInfo =
{
	"Pasteboard.DragAction",
	sizeof(_kOXTPasteboardDragActionElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTPasteboardDragActionElementInfo
};

//////////

static OXTExecSetTypeElementInfo _kOXTPasteboardAllowableDragActionsElementInfo[] =
{
	{ "move", DRAG_ACTION_MOVE_BIT },
	{ "copy", DRAG_ACTION_COPY_BIT },
	{ "link", DRAG_ACTION_LINK_BIT },
};

static OXTExecSetTypeInfo _kOXTPasteboardAllowableDragActionsTypeInfo =
{
	"Pasteboard.AllowableDragActions",
	sizeof(_kOXTPasteboardAllowableDragActionsElementInfo) / sizeof(OXTExecSetTypeElementInfo),
	_kOXTPasteboardAllowableDragActionsElementInfo
};

//////////

OXTExecEnumTypeInfo *kOXTPasteboardDragActionTypeInfo = &_kOXTPasteboardDragActionTypeInfo;
OXTExecSetTypeInfo *kOXTPasteboardAllowableDragActionsTypeInfo = &_kOXTPasteboardAllowableDragActionsTypeInfo;

////////////////////////////////////////////////////////////////////////////////

// Forward declarations of internal utility functions
static OXTTransferType OXTPasteboardFindTransferTypeForLegacyClipboard(const OXTClipboard* p_clipboard);
static bool OXTPasteboardCopyAsTypeForLegacyClipboard(const OXTClipboard* p_clipboard, OXTTransferType p_as_type, OXTValueRef& r_value);
static bool OXTPasteboardListKeysLegacy(OXTClipboard *p_clipboard, char_t p_delimiter, OXTListRef& r_list);
static void OXTPasteboardGetRawClipboardOrDragData(OXTExecContext& ctxt, OXTNameRef p_index, const OXTClipboard* p_clipboard, OXTValueRef& r_data);
static void OXTPasteboardSetRawClipboardOrDragData(OXTExecContext& ctxt, OXTNameRef p_index, OXTClipboard* p_clipboard, OXTValueRef p_data);
static void OXTPasteboardGetFullClipboardOrDragData(OXTExecContext& ctxt, OXTNameRef p_index, const OXTClipboard* p_clipboard, OXTValueRef& r_data);
static void OXTPasteboardSetFullClipboardOrDragData(OXTExecContext& ctxt, OXTNameRef p_index, OXTClipboard* p_clipboard, OXTValueRef p_data, bool p_keep_styles = false);
static void OXTPasteboardEvalRawClipboardOrDragKeys(OXTExecContext& ctxt, const OXTClipboard* p_clipboard, OXTStringRef& r_keys);
static void OXTPasteboardEvalFullClipboardOrDragKeys(OXTExecContext& ctxt, const OXTClipboard* p_clipboard, OXTStringRef& r_keys);
static void OXTPasteboardEvalIsAmongTheKeysOfTheRawClipboardOrDragData(OXTExecContext& ctxt, OXTNameRef p_key, const OXTClipboard* p_clipboard, bool& r_result);
static void OXTPasteboardEvalIsAmongTheKeysOfTheFullClipboardOrDragData(OXTExecContext& ctxt, OXTNameRef p_key, const OXTClipboard* p_clipboard, bool& r_result);
static void OXTPasteboardGetRawClipboardOrDragTextData(OXTExecContext& ctxt, const OXTClipboard* p_clipboard, OXTValueRef& r_value);
static void OXTPasteboardSetRawClipboardOrDragTextData(OXTExecContext& ctxt, OXTClipboard* p_clipboard, OXTValueRef p_value);
static void OXTPasteboardGetFullClipboardOrDragTextData(OXTExecContext& ctxt, const OXTClipboard* p_clipboard, OXTValueRef& r_value);
static void OXTPasteboardSetFullClipboardOrDragTextData(OXTExecContext& ctxt, OXTClipboard* p_clipboard, OXTValueRef p_value);

////////////////////////////////////////////////////////////////////////////////


// The legacy clipboard accessors (the 'clipboard' function and the
// 'clipboardData' property) only support a single representation of the item
// on the clipboard, but are capable of converting this representation to
// various forms. For example, if the clipboard contains both an image and some
// text, only the image will be made available. If it contains RTF, however, all
// the text formats that the engine can convert to are available.
//
// The conversions that the engine performs are summarised below:
//
//      Files can be copied as: files,text
//      Images can be copied as: image
//      Objects can be copied as: objects
//      Any text type can be copied as: styles,styledText,rtf,unicode,text
//
// The priority order is:
//
//      1. LiveCode objects
//      2. Files
//      3. Image or text (whichever comes first)
//      4. private data
//


OXTTransferType OXTPasteboardFindTransferTypeForLegacyClipboard(const OXTClipboard* p_clipboard)
{
    if (p_clipboard->HasLiveCodeObjects())
        return TRANSFER_TYPE_OBJECTS;
    if (p_clipboard->HasFileList())
        return TRANSFER_TYPE_FILES;
    
    // In theory, the old clipboard code checked for whether image or text data
    // came first in the list of clipboard formats and chose the format that
    // way. However, there was a bug in the code that prevented this from
    // working properly, so text was always chosen in preference to images.
    //
    // The correct code is provided here in case we decide that enough time has
    // passed that the behaviour can now be corrected but, until then, it is
    // disabled and the "text over images" method is used instead.
    //
    if (/* DISABLES CODE */ (false))
    {
        // If we have both an image and text on the clipboard, whichever one comes
        // first determines what we resolve the clipboard type to be.
        int t_order = p_clipboard->GetLegacyOrdering();
        if (t_order > 0)
            return TRANSFER_TYPE_IMAGE;
        if (t_order < 0)
            return TRANSFER_TYPE_TEXT;
    }
    else
    {
        if (p_clipboard->HasTextOrCompatible())
            return TRANSFER_TYPE_TEXT;
        if (p_clipboard->HasImage())
            return TRANSFER_TYPE_IMAGE;
    }
    
    // Does the clipboard contain private data?
    if (p_clipboard->HasPrivateData())
        return TRANSFER_TYPE_PRIVATE;
    
    // Nothing is recognised
    return TRANSFER_TYPE_NULL;
}

bool OXTPasteboardCopyAsTypeForLegacyClipboard(const OXTClipboard* p_clipboard, OXTTransferType p_as_type, OXTValueRef& r_value)
{
    // Get the legacy transfer type class for the clipboard
    OXTTransferType t_clipboard_type = OXTPasteboardFindTransferTypeForLegacyClipboard(p_clipboard);
    
    // Highest priority: the clipboard contains LiveCode objects
    if (t_clipboard_type == TRANSFER_TYPE_OBJECTS)
    {
        // The only type supported is objects
        if (p_as_type == TRANSFER_TYPE_OBJECTS)
            return p_clipboard->CopyAsLiveCodeObjects((OXTDataRef&)r_value);
    }
    
    // Next priority: the clipboard contains files
    else if (t_clipboard_type == TRANSFER_TYPE_FILES)
    {
        // Conversion to either "files" or "text" is supported - either way, it
        // is a newline-separated list of files.
        if (p_as_type == TRANSFER_TYPE_TEXT || p_as_type == TRANSFER_TYPE_FILES)
            return p_clipboard->CopyAsFileList((OXTStringRef&)r_value);
    }
    
    // Does the clipboard contain images or text? The relative priority of these
    // varies but t_clipboard_type contains the one that should take priority
    // for the current contents of the clipboard.
    else if (t_clipboard_type == TRANSFER_TYPE_IMAGE)
    {
        // Can only convert to the "image" type
        if (p_as_type == TRANSFER_TYPE_IMAGE)
            return p_clipboard->CopyAsImage((OXTDataRef&)r_value);
    }
    else if (t_clipboard_type == TRANSFER_TYPE_TEXT)
    {
        // Multiple conversion types are supported for text. Which is requested?
        if (p_as_type == TRANSFER_TYPE_TEXT)
        {
            return p_clipboard->CopyAsText((OXTStringRef&)r_value);
        }
        else if (p_as_type == TRANSFER_TYPE_UNICODE_TEXT)
        {
            // Copy as text and then encode to UTF-16
            OXTAutoStringRef t_as_text;
            if (p_clipboard->CopyAsText(&t_as_text))
                return OXTOrTellScript(OXTStringEncode(*t_as_text, kOXTStringEncodingUTF16, false, (OXTDataRef&)r_value));
        }
        else if (p_as_type == TRANSFER_TYPE_STYLED_TEXT)
        {
            return p_clipboard->CopyAsLiveCodeStyledText((OXTDataRef&)r_value);
        }
        else if (p_as_type == TRANSFER_TYPE_STYLED_TEXT_ARRAY)
        {
            return p_clipboard->CopyAsLiveCodeStyledTextArray((OXTArrayRef&)r_value);
        }
        else if (p_as_type == TRANSFER_TYPE_RTF_TEXT)
        {
            // Copy as the round-tripped form of RTF
            return p_clipboard->CopyAsRTFText((OXTDataRef&)r_value);
        }
        else if (p_as_type == TRANSFER_TYPE_HTML_TEXT)
        {
            // Copy as the round-tripped form of HTML
            return p_clipboard->CopyAsHTMLText((OXTStringRef&)r_value);
        }
    }
    
    // Finally, handle private data
    else if (t_clipboard_type == TRANSFER_TYPE_PRIVATE)
    {
        // Private data cannot be converted to anything else
        if (p_as_type == TRANSFER_TYPE_PRIVATE)
            return p_clipboard->CopyAsPrivateData((OXTDataRef&)r_value);
    }
    
    // Couldn't copy the data in the requested format
    return false;
}

////////////////////////////////////////////////////////////////////////////////


OXTTransferType OXTPasteboardTransferTypeFromName(OXTNameRef p_key, bool p_legacy = false)
{
	if (OXTNameIsEqualToCaseless(p_key, OXTN_text))
		return TRANSFER_TYPE_TEXT;

	if (OXTNameIsEqualToCaseless(p_key, OXTN_unicode))
		return TRANSFER_TYPE_UNICODE_TEXT;

	if (OXTNameIsEqualToCaseless(p_key, OXTN_styles))
		return TRANSFER_TYPE_STYLED_TEXT;

    if (OXTNameIsEqualToCaseless(p_key, OXTN_styledtext))
        return TRANSFER_TYPE_STYLED_TEXT_ARRAY;
    
	if (OXTNameIsEqualToCaseless(p_key, OXTN_rtf))
        return p_legacy ? TRANSFER_TYPE_RTF_TEXT : TRANSFER_TYPE_RTF;

	if (OXTNameIsEqualToCaseless(p_key, OXTN_html))
        return p_legacy ? TRANSFER_TYPE_HTML_TEXT : TRANSFER_TYPE_HTML;

	if (OXTNameIsEqualToCaseless(p_key, OXTN_files))
		return TRANSFER_TYPE_FILES;

	if (OXTNameIsEqualToCaseless(p_key, OXTN_private))
		return TRANSFER_TYPE_PRIVATE;

	if (OXTNameIsEqualToCaseless(p_key, OXTN_image))
		return TRANSFER_TYPE_IMAGE;

	if (OXTNameIsEqualToCaseless(p_key, OXTN_objects))
		return TRANSFER_TYPE_OBJECTS;
    
    if (OXTNameIsEqualToCaseless(p_key, OXTN_rtftext))
        return TRANSFER_TYPE_RTF_TEXT;
    
    if (OXTNameIsEqualToCaseless(p_key, OXTN_htmltext))
        return TRANSFER_TYPE_HTML_TEXT;
    
    if (OXTNameIsEqualToCaseless(p_key, OXTN_png))
        return TRANSFER_TYPE_PNG;
    
    if (OXTNameIsEqualToCaseless(p_key, OXTN_gif))
        return TRANSFER_TYPE_GIF;
    
    if (OXTNameIsEqualToCaseless(p_key, OXTN_jpeg))
        return TRANSFER_TYPE_JPEG;

	if (OXTNameIsEqualToCaseless(p_key, OXTN_win_bitmap))
		return TRANSFER_TYPE_BMP;

	if (OXTNameIsEqualToCaseless(p_key, OXTN_win_metafile))
		return TRANSFER_TYPE_WIN_METAFILE;

	if (OXTNameIsEqualToCaseless(p_key, OXTN_win_enh_metafile))
		return TRANSFER_TYPE_WIN_ENH_METAFILE;

	return TRANSFER_TYPE_NULL;
}

OXTNameRef OXTPasteboardTransferTypeToName(OXTTransferType p_type, bool p_legacy = false)
{
	switch(p_type)
	{
	case TRANSFER_TYPE_TEXT:
		return OXTN_text;
	case TRANSFER_TYPE_UNICODE_TEXT:
		return OXTN_unicode;
	case TRANSFER_TYPE_STYLED_TEXT:
		return OXTN_styles;
    case TRANSFER_TYPE_STYLED_TEXT_ARRAY:
        return OXTN_styledtext;
	case TRANSFER_TYPE_RTF_TEXT:
        return p_legacy ? OXTN_rtf : OXTN_rtftext;
	case TRANSFER_TYPE_HTML_TEXT:
        return p_legacy ? OXTN_html : OXTN_htmltext;
    case TRANSFER_TYPE_HTML:
        return OXTN_html;
    case TRANSFER_TYPE_RTF:
        return OXTN_rtf;
	case TRANSFER_TYPE_IMAGE:
		return OXTN_image;
    case TRANSFER_TYPE_PNG:
        return OXTN_png;
    case TRANSFER_TYPE_GIF:
        return OXTN_gif;
    case TRANSFER_TYPE_JPEG:
        return OXTN_jpeg;
	case TRANSFER_TYPE_BMP:
		return OXTN_win_bitmap;
	case TRANSFER_TYPE_WIN_METAFILE:
		return OXTN_win_metafile;
	case TRANSFER_TYPE_WIN_ENH_METAFILE:
		return OXTN_win_enh_metafile;
	case TRANSFER_TYPE_FILES:
		return OXTN_files;
	case TRANSFER_TYPE_PRIVATE:
		return OXTN_private;
	case TRANSFER_TYPE_OBJECTS:
		return OXTN_objects;
    case TRANSFER_TYPE_NULL:
    default:
        break;
	}

	return kOXTEmptyName;
}

bool OXTPasteboardListKeysLegacy(OXTClipboard *p_clipboard, char_t p_delimiter, OXTListRef& r_list)
{
    // Create the output list
    OXTAutoListRef t_list;
    if (!OXTListCreateMutable(p_delimiter, &t_list))
        return false;
    
    // The set of keys for each transfer type is fixed. Get the transfer type
    // and add the appropriate keys.
    OXTClipboard::AutoLock t_lock(p_clipboard);
    bool t_success = true;
    OXTTransferType t_clipboard_type = OXTPasteboardFindTransferTypeForLegacyClipboard(p_clipboard);
    if (t_clipboard_type == TRANSFER_TYPE_OBJECTS)
        t_success = OXTListAppend(*t_list, OXTN_objects);
    else if (t_clipboard_type == TRANSFER_TYPE_FILES)
        t_success = OXTListAppend(*t_list, OXTN_files)
                    && OXTListAppend(*t_list, OXTN_text);
    else if (t_clipboard_type == TRANSFER_TYPE_IMAGE)
        t_success = OXTListAppend(*t_list, OXTN_image);
    else if (t_clipboard_type == TRANSFER_TYPE_PRIVATE)
        t_success = OXTListAppend(*t_list, OXTN_private);
    else if (t_clipboard_type == TRANSFER_TYPE_TEXT)
        t_success = OXTListAppend(*t_list, OXTN_text)
                    && OXTListAppend(*t_list, OXTN_unicode)
                    && OXTListAppend(*t_list, OXTN_styles)
                    && OXTListAppend(*t_list, OXTN_rtf)
                    && OXTListAppend(*t_list, OXTN_html);
    
    // Copy the list to the output and return
    if (t_success)
        t_success = OXTListCopy(*t_list, r_list);
    return t_success;
}

void OXTPasteboardEvalIsAmongTheKeysOfLegacy(OXTExecContext& ctxt, OXTClipboard* p_clipboard, OXTNameRef p_key, bool& r_result)
{
    // Turn the array index into a tranfer type
    OXTTransferType t_type = OXTPasteboardTransferTypeFromName(p_key, true);
    
    // Get the type of the data  on the clipboard
    OXTClipboard::AutoLock t_lock(p_clipboard);
    OXTTransferType t_clipboard_type = OXTPasteboardFindTransferTypeForLegacyClipboard(p_clipboard);
    
    // If either of the types is NULL, then the key isn't present
    if (t_type == TRANSFER_TYPE_NULL || t_clipboard_type == TRANSFER_TYPE_NULL)
    {
        r_result = false;
        return;
    }
    
    // If the types are equal, the key is present
    if (t_type == t_clipboard_type)
    {
        r_result = true;
        return;
    }
    
    // Otherwise, check for potential conversions
    r_result = false;
    if (t_clipboard_type == TRANSFER_TYPE_FILES && t_type == TRANSFER_TYPE_TEXT)
        r_result = true;
    if (t_clipboard_type == TRANSFER_TYPE_TEXT
        && (t_type == TRANSFER_TYPE_UNICODE_TEXT
            || t_type == TRANSFER_TYPE_RTF_TEXT
            || t_type == TRANSFER_TYPE_HTML_TEXT
            || t_type == TRANSFER_TYPE_STYLED_TEXT
            || t_type == TRANSFER_TYPE_STYLED_TEXT_ARRAY))
        r_result = true;
}

////////////////////////////////////////////////////////////////////////////////

void OXTPasteboardEvalClipboard(OXTExecContext& ctxt, OXTNameRef& r_type)
{
    // We need to ensure that the clipboard contents are consistent while
    // checking for multiple data types
    OXTClipboard::AutoLock t_lock(OXTClipboard::GetSystemClipboard());
    if (t_lock.IsCurrent())
    {
        // Only one data type can be returned by this function. The order of
        // these is fixed and cannot be changed without breaking compatibility.
        OXTTransferType t_type = OXTPasteboardFindTransferTypeForLegacyClipboard(OXTClipboard::GetSystemClipboard());
        if (t_type == TRANSFER_TYPE_NULL)
            r_type = OXTValueRetain(OXTN_empty);
        else
            r_type = OXTValueRetain(OXTPasteboardTransferTypeToName(t_type, true));
    }
	else
	{
        // Could not gain access to the clipboard.
        r_type = OXTValueRetain(kOXTEmptyName);
		ctxt . SetTheResultToCString("unable to access clipboard");
	}
}

void OXTPasteboardEvalClipboardKeys(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTAutoListRef t_list;
	if (!OXTPasteboardListKeysLegacy(OXTClipboard::GetSystemClipboard(), '\n', &t_list))
	{
		ctxt . SetTheResultToCString("unable to query clipboard");
		r_string = OXTValueRetain(kOXTEmptyString);
		return;
	}
	if (OXTListCopyAsString(*t_list, r_string))
		return;

	ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTPasteboardEvalRawClipboardKeys(OXTExecContext& ctxt, OXTStringRef& r_string)
{
    OXTPasteboardEvalRawClipboardOrDragKeys(ctxt, OXTClipboard::GetSystemClipboard(), r_string);
}

void OXTPasteboardEvalRawDragKeys(OXTExecContext& ctxt, OXTStringRef& r_string)
{
    OXTPasteboardEvalRawClipboardOrDragKeys(ctxt, OXTClipboard::GetSystemDragboard(), r_string);
}

void OXTPasteboardEvalRawClipboardOrDragKeys(OXTExecContext& ctxt, const OXTClipboard* p_clipboard, OXTStringRef& r_string)
{
    // Ensure there is an active script clipboard
    if (!p_clipboard->IsLocked())
    {
        ctxt.LegacyThrow(EE_CLIPBOARD_NOTLOCKED);
        return;
    }
    
    // TODO: support multiple items
    // Get the first item on the clipboard
    OXTAutoRefcounted<const OXTRawClipboardItem> t_item = p_clipboard->GetRawClipboard()->GetItemAtIndex(0);
    if (t_item == NULL)
    {
        r_string = OXTValueRetain(kOXTEmptyString);
		return;
    }
	
	OXTAutoListRef t_list;
	bool t_success = OXTListCreateMutable('\n', &t_list);
	
	uindex_t t_type_count = t_item->GetRepresentationCount();
	for (uindex_t i = 0; t_success && i < t_type_count; i++)
	{
        OXTAutoStringRef t_type;
        t_type.Give(t_item->FetchRepresentationAtIndex(i)->CopyTypeString());
        if (!t_type.IsSet())
        {
            continue;
        }
        
		t_success = OXTListAppend(*t_list, *t_type);
	}
	
	if (t_success)
		t_success = OXTListCopyAsString(*t_list, r_string);
	
	if (t_success)
		return;
	
	ctxt . Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTPasteboardEvalDropChunk(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	const OXTFieldHandle& t_field = OXTDragDropGetDropField();
	if (!t_field)
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return;
	}

	findex_t t_index;
	t_index = OXTDragDropGetDropIndex();
	if (t_field -> returnchunk(t_index, t_index, r_string))
		return;

	ctxt . Throw();
}

void OXTPasteboardEvalDragDestination(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	const OXTObjectHandle& t_destination = OXTDragDropGetDestination();
	if (!t_destination)
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return;
	}

	t_destination->getstringprop(ctxt, 0, P_LONG_ID, False, r_string);
}

void OXTPasteboardEvalDragSource(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	const OXTObjectHandle& t_source = OXTDragDropGetSource();
	if (!t_source)
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return;
	}

	t_source->getstringprop(ctxt, 0, P_LONG_ID, False, r_string);
}

void OXTPasteboardEvalDragDropKeys(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTAutoListRef t_list;
	if (!OXTPasteboardListKeysLegacy(OXTClipboard::GetSystemDragboard(), '\n', &t_list))
	{
		ctxt . SetTheResultToCString("unable to query clipboard");
		r_string = OXTValueRetain(kOXTEmptyString);
		return;
	}
	if (OXTListCopyAsString(*t_list, r_string))
		return;

	ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

namespace
{

// What the script language asks for "is among the keys of" (clipboard-keys.h)
class EngineClipboardKeys : public OXTClipboardKeysHost
{
public:
	void IsAmongTheKeys(OXTExecContext& ctxt, bool p_dragged, OXTNameRef p_key, bool& r_result) override
	{
		OXTPasteboardEvalIsAmongTheKeysOfLegacy(ctxt, get_clipboard(p_dragged), p_key, r_result);
	}

	void IsAmongTheRawKeys(OXTExecContext& ctxt, bool p_dragged, OXTNameRef p_key, bool& r_result) override
	{
		OXTPasteboardEvalIsAmongTheKeysOfTheRawClipboardOrDragData(ctxt, p_key, get_clipboard(p_dragged), r_result);
	}

	void IsAmongTheFullKeys(OXTExecContext& ctxt, bool p_dragged, OXTNameRef p_key, bool& r_result) override
	{
		OXTPasteboardEvalIsAmongTheKeysOfTheFullClipboardOrDragData(ctxt, p_key, get_clipboard(p_dragged), r_result);
	}

private:
	static OXTClipboard *get_clipboard(bool p_dragged)
	{
		return p_dragged ? OXTClipboard::GetSystemDragboard() : OXTClipboard::GetSystemClipboard();
	}
};

} // namespace

OXTClipboardKeysHost *OXTEngineGetClipboardKeys(void)
{
	static EngineClipboardKeys s_clipboard_keys;
	return &s_clipboard_keys;
}

////////////////////////////////////////////////////////////////////////////////

void OXTPasteboardEvalIsAmongTheKeysOfTheRawClipboardOrDragData(OXTExecContext& ctxt, OXTNameRef p_key, const OXTClipboard* p_clipboard, bool& r_result)
{
    // Ensure there is an active script clipboard
    if (!p_clipboard->IsLocked())
    {
        ctxt.LegacyThrow(EE_CLIPBOARD_NOTLOCKED);
        return;
    }
    
    // TODO: support multiple items
    // Get the first item on the clipboard
    OXTAutoRefcounted<const OXTRawClipboardItem> t_item = p_clipboard->GetRawClipboard()->GetItemAtIndex(0);
    if (t_item == NULL)
    {
        // Clipboard is empty so the key is not present
        r_result = false;
    }
    else
    {
        // Check whether the key is a valid representation for this item
        r_result = t_item->HasRepresentation(OXTNameGetString(p_key));
    }
}

////////////////////////////////////////////////////////////////////////////////

void OXTPasteboardEvalFullClipboardKeys(OXTExecContext& ctxt, OXTStringRef& r_keys)
{
    OXTPasteboardEvalFullClipboardOrDragKeys(ctxt, OXTClipboard::GetSystemClipboard(), r_keys);
}

void OXTPasteboardEvalFullDragKeys(OXTExecContext& ctxt, OXTStringRef& r_keys)
{
    OXTPasteboardEvalFullClipboardOrDragKeys(ctxt, OXTClipboard::GetSystemDragboard(), r_keys);
}

void OXTPasteboardEvalFullClipboardOrDragKeys(OXTExecContext& ctxt, const OXTClipboard* p_clipboard, OXTStringRef& r_keys)
{
    // Create a list for the keys
    OXTAutoListRef t_list;
    if (!OXTListCreateMutable('\n', &t_list))
    {
        ctxt.Throw();
        return;
    }
    
    // Lock the clipboard
    OXTClipboard::AutoLock t_lock(p_clipboard);
    
    // Check for the auto-converted text types
    bool t_success = true;
    if (t_success && (p_clipboard->HasTextOrCompatible() || p_clipboard->HasFileList()))
        t_success = OXTListAppend(*t_list, OXTN_text);
    if (t_success && p_clipboard->HasLiveCodeStyledTextOrCompatible())
    {
        t_success = OXTListAppend(*t_list, OXTN_rtftext)
                    && OXTListAppend(*t_list, OXTN_htmltext)
                    && OXTListAppend(*t_list, OXTN_styles)
                    && OXTListAppend(*t_list, OXTN_styledtext);
    }
    
    // Check for any image type
    if (t_success && p_clipboard->HasImage())
        t_success = OXTListAppend(*t_list, OXTN_image);
    
    // Check for specific image types
    if (t_success && p_clipboard->HasPNG())
        t_success = OXTListAppend(*t_list, OXTN_png);
    if (t_success && p_clipboard->HasGIF())
        t_success = OXTListAppend(*t_list, OXTN_gif);
    if (t_success && p_clipboard->HasJPEG())
        t_success = OXTListAppend(*t_list, OXTN_jpeg);
	if (t_success && p_clipboard->HasBMP())
		t_success = OXTListAppend(*t_list, OXTN_win_bitmap);
	if (t_success && p_clipboard->HasWinMetafile())
		t_success = OXTListAppend(*t_list, OXTN_win_metafile);
	if (t_success && p_clipboard->HasWinEnhMetafile())
		t_success = OXTListAppend(*t_list, OXTN_win_enh_metafile);
    
    // Check for specific styled text formats. These are the "true" formats and
    // aren't round-tripped via a LiveCode field.
    if (t_success && p_clipboard->HasRTF())
        t_success = OXTListAppend(*t_list, OXTN_rtf);
    if (t_success && p_clipboard->HasHTML())
        t_success = OXTListAppend(*t_list, OXTN_html);
    
    // Check for serialised LiveCode objects
    if (t_success && p_clipboard->HasLiveCodeObjects())
        t_success = OXTListAppend(*t_list, OXTN_objects);
    
    // Check for a file list
    if (t_success && p_clipboard->HasFileList())
        t_success = OXTListAppend(*t_list, OXTN_files);
    
    // Check for private data
    if (t_success && p_clipboard->HasPrivateData())
        t_success = OXTListAppend(*t_list, OXTN_private);
    
    // Copy the list to the output
    if (t_success)
        t_success = OXTListCopyAsString(*t_list, r_keys);
    
    // Final check for errors
    if (!t_success)
        ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTPasteboardEvalIsAmongTheKeysOfTheFullClipboardOrDragData(OXTExecContext& ctxt, OXTNameRef p_key, const OXTClipboard* p_clipboard, bool& r_result)
{
    // Convert the key into a transfer type
    OXTTransferType t_type = OXTPasteboardTransferTypeFromName(p_key);
    if (t_type == TRANSFER_TYPE_NULL)
        r_result = false;
    
    // Lock the clipboard
    OXTClipboard::AutoLock t_lock(p_clipboard);
    
    // Is this transfer type present on the clipboard?
    switch (t_type)
    {
        case TRANSFER_TYPE_TEXT:
            r_result = p_clipboard->HasTextOrCompatible() || p_clipboard->HasFileList();
            break;
            
        case TRANSFER_TYPE_HTML_TEXT:
        case TRANSFER_TYPE_RTF_TEXT:
        case TRANSFER_TYPE_STYLED_TEXT:
        case TRANSFER_TYPE_STYLED_TEXT_ARRAY:
            r_result = p_clipboard->HasLiveCodeStyledTextOrCompatible();
            break;
            
        case TRANSFER_TYPE_HTML:
            r_result = p_clipboard->HasHTML();
            break;
            
        case TRANSFER_TYPE_RTF:
            r_result = p_clipboard->HasRTF();
            break;
            
        case TRANSFER_TYPE_IMAGE:
            r_result = p_clipboard->HasImage();
            break;
            
        case TRANSFER_TYPE_PNG:
            r_result = p_clipboard->HasPNG();
            break;
            
        case TRANSFER_TYPE_GIF:
            r_result = p_clipboard->HasGIF();
            break;
            
        case TRANSFER_TYPE_JPEG:
            r_result = p_clipboard->HasJPEG();
            break;

		case TRANSFER_TYPE_BMP:
			r_result = p_clipboard->HasBMP();
			break;

		case TRANSFER_TYPE_WIN_METAFILE:
			r_result = p_clipboard->HasWinMetafile();
			break;

		case TRANSFER_TYPE_WIN_ENH_METAFILE:
			r_result = p_clipboard->HasWinEnhMetafile();
			break;
            
        case TRANSFER_TYPE_FILES:
            r_result = p_clipboard->HasFileList();
            break;
        
        case TRANSFER_TYPE_PRIVATE:
            r_result = p_clipboard->HasPrivateData();
            break;
            
        // OXT-Beyond: this one was missing, so it was never among the keys
        // although it is one of them
        case TRANSFER_TYPE_OBJECTS:
            r_result = p_clipboard->HasLiveCodeObjects();
            break;
            
        case TRANSFER_TYPE_NULL:
        case TRANSFER_TYPE_UNICODE_TEXT:    // Legacy only - not supported
        default:
            r_result = false;
            break;
    }
}

////////////////////////////////////////////////////////////////////////////////

void OXTPasteboardExecPaste(OXTExecContext& ctxt)
{
	OXTObject *p_object;
	if (!OXTdispatcher -> dopaste(p_object, true))
	{
		ctxt . SetTheResultToStaticCString("can't paste (empty clipboard or locked destination)");
		return;
	}
	else
		if (p_object == NULL)
			return;
		else
		{
			OXTAutoValueRef t_target;
			if (p_object->names(P_LONG_ID, &t_target))
			{
				ctxt . SetItToValue(*t_target);
				return;
			}
		}
	ctxt . Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTPasteboardProcessToClipboard(OXTExecContext& ctxt, OXTObjectPtr *p_targets, uindex_t p_object_count, bool p_cut)
{
	// Pickle the list of objects. The only reason this could fail is due to lack of
	// memory.
	OXTPickleContext *t_context;

	// AL-2014-02-14: [[ UnicodeFileFormat ]] When pickling for the clipboard, make sure it
	//   includes 2.7, 5.5 and 7.0 stackfile formats.
	t_context = OXTObject::startpickling(true);
	if (t_context == NULL)
	{
		ctxt . LegacyThrow(EE_NO_MEMORY);
		return;
	}

	for(uindex_t i = 0; i < p_object_count; ++i)
		OXTObject::continuepickling(t_context, p_targets[i] . object, p_targets[i] . part_id);

	OXTAutoDataRef t_pickle;
	OXTObject::stoppickling(t_context, &t_pickle);
	if (*t_pickle == nil)
	{
		ctxt . LegacyThrow(EE_NO_MEMORY);
		return;
	}

	// Open the clipboard ready for storing data
	//
	// OXT-Beyond: what this program had copied before is replaced. It stayed
	// beside the objects, and other programs could paste that.
	OXTClipboard::AutoLock t_lock(OXTClipboard::GetSystemClipboard(), true);
	OXTClipboard::GetSystemClipboard()->Clear();

	// Attempt to store the objects onto the clipboard
	bool t_success;
	t_success = OXTClipboard::GetSystemClipboard()->AddLiveCodeObjects(*t_pickle);

	// If we've managed to store objects, and we are only copying/cutting one
	// image object, attempt to copy the image data.
	// Note that we don't care if this doesn't succeed as its not critical.
	if (t_success)
		if (p_object_count == 1 && p_targets[0] . object -> gettype() == CT_IMAGE)
		{
			OXTAutoDataRef t_image_data;
			if (static_cast<OXTImage *>(p_targets[0] . object) -> getclipboardtext(&t_image_data))
                (void)OXTClipboard::GetSystemClipboard()->AddImage(*t_image_data);
		}

	// Close the clipboard. If this returns false, then it means the
	// writing was unsuccessful.
	if (!t_lock.Unlock())
		t_success = false;

	// If all is well, delete the original objects.
	if (t_success)
	{
		if (p_cut)
		{
			// OXT-Beyond: the messages about one of them can take the others away
			OXTObjectKeeper t_keeper(nullptr);
			for(uindex_t i = 0; i < p_object_count; ++i)
				t_keeper . keep(p_targets[i] . object, OXTObjectKeeper::kIsFreed);

			for(uint4 i = 0; i < p_object_count; ++i)
			{
                if (p_targets[i] . object -> del(true))
                    p_targets[i] . object -> scheduledelete();
                else if (!OXTeerror -> isempty())
                {
                    ctxt . Throw();
                    return;
                }
            }
		}
	}
	else
		ctxt . SetTheResultToStaticCString("unable to write to clipboard");
}

void OXTPasteboardProcessTextToClipboard(OXTExecContext &ctxt, OXTObjectChunkPtr p_target, bool p_cut)
{
    OXTField *t_field;
    t_field = static_cast<OXTField *>(p_target . object);
    
    findex_t t_si, t_ei;
    // AL-2014-07-14: [[ Bug 12777 ]] t_ei is end index, not length of chunk.
    t_si = p_target . mark . start;
    t_ei = p_target . mark . finish;
    
	if (p_cut)
		t_field -> cuttextindex(p_target . part_id, t_si, t_ei);
	else
		t_field -> copytextindex(p_target . part_id, t_si, t_ei);
}

void OXTPasteboardExecCopy(OXTExecContext& ctxt)
{
	if (OXTField *t_field = OXTField::getactive())
		t_field -> copytext();
	else if (OXTImage *t_image = OXTImage::getactive())
		t_image -> copyimage();
	else if (!OXTSelectedObjectsCopy() && !OXTeerror->isempty())
        ctxt . Throw();
}

void OXTPasteboardExecCopyTextToClipboard(OXTExecContext& ctxt, OXTObjectChunkPtr p_target)
{
	OXTPasteboardProcessTextToClipboard(ctxt, p_target, false);
}

void OXTPasteboardExecCopyObjectsToClipboard(OXTExecContext& ctxt, OXTObjectPtr *p_targets, uindex_t p_target_count)
{
	OXTPasteboardProcessToClipboard(ctxt, p_targets, p_target_count, false);
}

void OXTPasteboardExecCut(OXTExecContext& ctxt)
{
	if (OXTField *t_field = OXTField::getactive())
		t_field -> cuttext();
	else if (OXTImage *t_image = OXTImage::getactive())
		t_image -> cutimage();
    else if (!OXTSelectedObjectsCut() && !OXTeerror->isempty())
        ctxt . Throw();
}

void OXTPasteboardExecCutTextToClipboard(OXTExecContext& ctxt, OXTObjectChunkPtr p_target)
{
	OXTPasteboardProcessTextToClipboard(ctxt, p_target, true);
}

void OXTPasteboardExecCutObjectsToClipboard(OXTExecContext& ctxt, OXTObjectPtr *p_targets, uindex_t p_target_count)
{
	OXTPasteboardProcessToClipboard(ctxt, p_targets, p_target_count, true);
}

////////////////////////////////////////////////////////////////////////////////

void OXTPasteboardGetAcceptDrop(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTDragDropGetAction() != DRAG_ACTION_NONE;
}

void OXTPasteboardSetAcceptDrop(OXTExecContext& ctxt, bool p_value)
{
	OXTDragDropSetAction(p_value ? DRAG_ACTION_COPY : DRAG_ACTION_NONE);
}

void OXTPasteboardGetDragAction(OXTExecContext& ctxt, intenum_t& r_value)
{
	r_value = (intenum_t)OXTDragDropGetAction();
}

void OXTPasteboardSetDragAction(OXTExecContext& ctxt, intenum_t p_value)
{
	OXTDragDropSetAction((OXTDragAction)p_value);
}

void OXTPasteboardGetDragImage(OXTExecContext& ctxt, uinteger_t& r_value)
{
	r_value = OXTDragDropGetOptions() . image_id;
}

void OXTPasteboardSetDragImage(OXTExecContext& ctxt, uinteger_t p_value)
{
	OXTDragDropSetImageId(p_value);
}

void OXTPasteboardGetDragImageOffset(OXTExecContext& ctxt, OXTPoint*& r_value)
{
	const OXTDragDropOptions& t_options = OXTDragDropGetOptions();
	if (t_options . image_id != 0)
		*r_value = t_options . image_offset;
	else
		r_value = nil;
}

void OXTPasteboardSetDragImageOffset(OXTExecContext& ctxt, OXTPoint *p_value)
{
    if (p_value != nil)
        OXTDragDropSetImageOffset(*p_value);
}

void OXTPasteboardGetAllowableDragActions(OXTExecContext& ctxt, intset_t& r_value)
{
	r_value = OXTDragDropGetOptions() . allowed_actions;
}

void OXTPasteboardSetAllowableDragActions(OXTExecContext& ctxt, intset_t p_value)
{
	OXTDragDropSetAllowedActions((OXTDragActionSet)p_value);
}

////////////////////////////////////////////////////////////////////////////////

void OXTPasteboardGetClipboardOrDragDataLegacy(OXTExecContext& ctxt, OXTNameRef p_index, bool p_is_clipboard, OXTValueRef& r_data)
{
    // Clipboard or drag board?
    OXTClipboard* t_clipboard;
	if (p_is_clipboard)
		t_clipboard = OXTClipboard::GetSystemClipboard();
	else
		t_clipboard = OXTClipboard::GetSystemDragboard();

    // Lock the clipboard so it doesn't change while we're querying it.
    OXTClipboard::AutoLock t_lock(t_clipboard);
	bool t_success;
	t_success = t_lock.IsCurrent();

	if (t_success)
	{
        // Convert the key name into a transfer type
        OXTTransferType t_type;
        if (p_index == nil)
            t_type = TRANSFER_TYPE_TEXT;
        else
            t_type = OXTPasteboardTransferTypeFromName(p_index, true);
        
        // Get the requested data from the clipboard
        t_success = OXTPasteboardCopyAsTypeForLegacyClipboard(t_clipboard, t_type, r_data);
    }
    
    // If the clipboard could not be had, or the requested data format was not
    // on it, set the result to indicate this.
	if (!t_success)
	{
		r_data = OXTValueRetain(kOXTEmptyData);
		ctxt . SetTheResultToStaticCString("unable to query clipboard");
	}
}

void OXTPasteboardSetClipboardOrDragDataLegacy(OXTExecContext& ctxt, OXTNameRef p_index, bool p_is_clipboard, OXTValueRef p_data)
{
    // Clipboard or drag board?
    OXTClipboard* t_clipboard;
	if (p_is_clipboard)
		t_clipboard = OXTClipboard::GetSystemClipboard();
	else
		t_clipboard = OXTClipboard::GetSystemDragboard();
	
    // What type of data are we being asked to place on the clipboard?
	OXTTransferType t_type;
	if (p_index == nil)
        t_type = TRANSFER_TYPE_TEXT;
	else
        t_type = OXTPasteboardTransferTypeFromName(p_index, true);

    bool t_success;
    t_success = true;
    
    // Lock the clipboard so no other changes happen as we modify it, and clear
    // its contents - only one representation can be placed onto the legacy
    // clipboard.
    OXTClipboard::AutoLock t_lock(t_clipboard, true);
    t_clipboard->Clear();
    
    // If we have both a valid transfer type and some data, add it to the
    // clipboard under the appropriate type.
    //
    // If either of these is missing, do nothing but don't throw an error.
	if (t_type != TRANSFER_TYPE_NULL && p_data != nil && !OXTValueIsEmpty(p_data))
	{
		switch (t_type)
		{
			case TRANSFER_TYPE_TEXT:
            {
                // Add as text
                OXTAutoStringRef t_string;
                t_success = ctxt.ConvertToString(p_data, &t_string);
                if (t_success)
                    t_success = t_clipboard->AddText(*t_string);
                
                break;
            }
                
			case TRANSFER_TYPE_FILES:
			{
				// Add as a newline-separated file list
				OXTAutoStringRef t_string;
				t_success = ctxt.ConvertToString(p_data, &t_string);
				if (t_success)
                    t_success = t_clipboard->AddFileList(*t_string);
				
				break;
			}
				
			case TRANSFER_TYPE_UNICODE_TEXT:
            {
                // Decode from UTF-16 and add as text
                OXTAutoDataRef t_data;
                OXTAutoStringRef t_string;
                t_success = ctxt.ConvertToData(p_data, &t_data);
                if (t_success)
                    t_success = OXTStringDecode(*t_data, kOXTStringEncodingUTF16, false, &t_string);
                if (t_success)
                    t_success = t_clipboard->AddText(*t_string);
                
                break;
            }
                
			case TRANSFER_TYPE_STYLED_TEXT:
            {
                // Add to the clipboard as serialised styled text
                OXTAutoDataRef t_data;
                t_success = ctxt.ConvertToData(p_data, &t_data);
                if (t_success)
                    t_success = t_clipboard->AddLiveCodeStyledText(*t_data);
                
                break;
            }
                
			case TRANSFER_TYPE_RTF_TEXT:
            {
                // Add to the clipboard as RTF data
                OXTAutoDataRef t_data;
                t_success = ctxt.ConvertToData(p_data, &t_data);
                if (t_success)
                    t_success = t_clipboard->AddRTFText(*t_data);
                
                break;
            }
                
			case TRANSFER_TYPE_IMAGE:
            {
                // Add to the clipboard as image data
                OXTAutoDataRef t_data;
                t_success = ctxt.ConvertToData(p_data, &t_data);
                if (t_success)
                    t_success = t_clipboard->AddImage(*t_data);
                
                break;
            }
                
			case TRANSFER_TYPE_PRIVATE:
            {
                // Add to the clipboard as private data
                OXTAutoDataRef t_data;
                t_success = ctxt.ConvertToData(p_data, &t_data);
                if (t_success)
                    t_success = t_clipboard->AddPrivateData(*t_data);
                break;
            }
                
			case TRANSFER_TYPE_OBJECTS:
			{
				// Add to the clipboard as serialised LiveCode objects
				OXTAutoDataRef t_data;
				t_success = ctxt.ConvertToData(p_data, &t_data);
				if (t_success)
                    t_success = t_clipboard->AddLiveCodeObjects(*t_data);
				
				break;
			}
				
			case TRANSFER_TYPE_HTML_TEXT:
			{
				// For backwards compatibility, HTML can be added to the
                // clipboard as either data or text.
				if (OXTValueGetTypeCode(p_data) != kOXTValueTypeCodeString)
				{
					// Legacy behaviour: treat data as native-encoded text
					OXTAutoStringRef t_html;
					t_success = ctxt.ConvertToString(p_data, &t_html);
					if (t_success)
						t_success = t_clipboard->AddHTMLText(*t_html);
				}
				else
				{
                        t_success = t_clipboard->AddHTMLText(static_cast<OXTStringRef>(p_data));
				}
				
				break;
			}
				
			case TRANSFER_TYPE_STYLED_TEXT_ARRAY:
			{
				// If the incoming data is an array, add it. If it isn't, add
                // an empty array in its place.
				if (OXTValueGetTypeCode(p_data) == kOXTValueTypeCodeArray)
                    t_success = t_clipboard->AddLiveCodeStyledTextArray(static_cast<OXTArrayRef>(p_data));
				else
                    t_success = t_clipboard->AddLiveCodeStyledTextArray(kOXTEmptyArray);
				
				break;
			}
				
			case TRANSFER_TYPE_NULL:
            default:
				OXTUnreachable();
		}
	}

    // Unlock the clipboard so the changes are pushed to the OS' clipboard.
    t_lock.Unlock();
    
    if (!t_success)
        ctxt.Throw();
}

void OXTPasteboardGetClipboardData(OXTExecContext& ctxt, OXTNameRef p_index, OXTValueRef& r_data)
{
	OXTPasteboardGetClipboardOrDragDataLegacy(ctxt, p_index, true, r_data);
}

void OXTPasteboardSetClipboardData(OXTExecContext& ctxt, OXTNameRef p_index, OXTValueRef p_data)
{
	OXTPasteboardSetClipboardOrDragDataLegacy(ctxt, p_index, true, p_data);
}

void OXTPasteboardGetDragData(OXTExecContext& ctxt, OXTNameRef p_index, OXTValueRef& r_data)
{
	OXTPasteboardGetClipboardOrDragDataLegacy(ctxt, p_index, false, r_data);
}

void OXTPasteboardSetDragData(OXTExecContext& ctxt, OXTNameRef p_index, OXTValueRef p_data)
{
	OXTPasteboardSetClipboardOrDragDataLegacy(ctxt, p_index, false, p_data);
}

void OXTPasteboardGetClipboardTextData(OXTExecContext& ctxt, OXTValueRef& r_data)
{
	OXTPasteboardGetClipboardOrDragDataLegacy(ctxt, nil, true, r_data);
}

void OXTPasteboardSetClipboardTextData(OXTExecContext& ctxt, OXTValueRef p_data)
{
	OXTPasteboardSetClipboardOrDragDataLegacy(ctxt, nil, true, p_data);
}

void OXTPasteboardGetDragTextData(OXTExecContext& ctxt, OXTValueRef& r_data)
{
	OXTPasteboardGetClipboardOrDragDataLegacy(ctxt, nil, false, r_data);
}

void OXTPasteboardSetDragTextData(OXTExecContext& ctxt, OXTValueRef p_data)
{
	OXTPasteboardSetClipboardOrDragDataLegacy(ctxt, nil, false, p_data);
}

////////////////////////////////////////////////////////////////////////////////

void OXTPasteboardGetRawClipboardData(OXTExecContext& ctxt, OXTNameRef p_index, OXTValueRef& r_data)
{
    OXTPasteboardGetRawClipboardOrDragData(ctxt, p_index, OXTClipboard::GetSystemClipboard(), r_data);
}

void OXTPasteboardSetRawClipboardData(OXTExecContext& ctxt, OXTNameRef p_index, OXTValueRef p_data)
{
    OXTPasteboardSetRawClipboardOrDragData(ctxt, p_index, OXTClipboard::GetSystemClipboard(), p_data);
}

void OXTPasteboardGetRawDragData(OXTExecContext& ctxt, OXTNameRef p_index, OXTValueRef& r_data)
{
    OXTPasteboardGetRawClipboardOrDragData(ctxt, p_index, OXTClipboard::GetSystemDragboard(), r_data);
}

void OXTPasteboardSetRawDragData(OXTExecContext& ctxt, OXTNameRef p_index, OXTValueRef p_data)
{
    OXTPasteboardSetRawClipboardOrDragData(ctxt, p_index, OXTClipboard::GetSystemDragboard(), p_data);
}

void OXTPasteboardGetRawClipboardOrDragData(OXTExecContext& ctxt, OXTNameRef p_index, const OXTClipboard* p_clipboard, OXTValueRef& r_data)
{
    // Ensure there is an active script clipboard
    if (!p_clipboard->IsLocked())
    {
        ctxt.LegacyThrow(EE_CLIPBOARD_NOTLOCKED);
        return;
    }
    
    // TODO: support multiple items
    // Get the first item on the clipboard
    OXTAutoRefcounted<const OXTRawClipboardItem> t_item = p_clipboard->GetRawClipboard()->GetItemAtIndex(0);
    if (t_item == NULL)
    {
        // Clipboard is empty so the key is not present
        ctxt.LegacyThrow(EE_CLIPBOARD_BADREP);
    }
    else
    {
        // Attempt to get the data for this item
        const OXTRawClipboardItemRep* t_rep = t_item->FetchRepresentationByType(OXTNameGetString(p_index));
        if (t_rep == NULL)
            ctxt.LegacyThrow(EE_CLIPBOARD_BADREP);
        else
        {
            // Get the data for this representation
            OXTDataRef t_data = t_rep->CopyData();
            if (t_data == NULL)
                ctxt.LegacyThrow(EE_CLIPBOARD_BADREP);
            r_data = t_data;
        }
    }
}

void OXTPasteboardSetRawClipboardOrDragData(OXTExecContext& ctxt, OXTNameRef p_index, OXTClipboard* p_clipboard, OXTValueRef p_data)
{
    // Ensure there is an active script clipboard
    if (!p_clipboard->IsLocked())
    {
        ctxt.LegacyThrow(EE_CLIPBOARD_NOTLOCKED);
        return;
    }
    
    // We cannot write to the clipboard if it contains externally-sourced data
    OXTRawClipboard* t_raw_clipboard = p_clipboard->GetRawClipboard();
    if (t_raw_clipboard->IsExternalData())
    {
        ctxt.LegacyThrow(EE_CLIPBOARD_EXTERNALDATA);
        return;
    }
    
    // TODO: support multiple items
    // Get the first item in the clipboard
    OXTAutoRefcounted<OXTRawClipboardItem> t_item = t_raw_clipboard->GetItemAtIndex(0);
    
    // If there is no item on the clipboard yet, we will have to allocate one
    if (t_item == NULL)
    {
        t_item = t_raw_clipboard->CreateNewItem();
        if (t_item == NULL || !t_raw_clipboard->AddItem(t_item))
        {
            ctxt.LegacyThrow(EE_CLIPBOARD_INSERTFAILED);
            return;
        }
    }
    
    // Convert the incoming valueref to data
    OXTAutoDataRef t_data;
    if (!ctxt.ConvertToData(p_data, &t_data))
    {
        ctxt.LegacyThrow(EE_CLIPBOARD_BADREP);
        return;
    }
    
    // Add the representation to the clipboard item
    if (!t_item->AddRepresentation(OXTNameGetString(p_index), *t_data))
    {
        ctxt.LegacyThrow(EE_CLIPBOARD_BADREP);
        return;
    }
}

////////////////////////////////////////////////////////////////////////////////

void OXTPasteboardGetFullClipboardData(OXTExecContext& ctxt, OXTNameRef p_index, OXTValueRef& r_value)
{
    OXTPasteboardGetFullClipboardOrDragData(ctxt, p_index, OXTClipboard::GetSystemClipboard(), r_value);
}

void OXTPasteboardSetFullClipboardData(OXTExecContext& ctxt, OXTNameRef p_index, OXTValueRef p_value)
{
    OXTPasteboardSetFullClipboardOrDragData(ctxt, p_index, OXTClipboard::GetSystemClipboard(), p_value);
}

void OXTPasteboardGetFullDragData(OXTExecContext& ctxt, OXTNameRef p_index, OXTValueRef& r_value)
{
    OXTPasteboardGetFullClipboardOrDragData(ctxt, p_index, OXTClipboard::GetSystemDragboard(), r_value);
}

void OXTPasteboardSetFullDragData(OXTExecContext& ctxt, OXTNameRef p_index, OXTValueRef p_value)
{
    OXTPasteboardSetFullClipboardOrDragData(ctxt, p_index, OXTClipboard::GetSystemDragboard(), p_value);
}

void OXTPasteboardGetFullClipboardOrDragData(OXTExecContext& ctxt, OXTNameRef p_index, const OXTClipboard* p_clipboard, OXTValueRef& r_value)
{
    // Convert the key to a transfer type
    OXTTransferType t_type = OXTPasteboardTransferTypeFromName(p_index);
    
    // Lock the clipboard
    OXTClipboard::AutoLock t_lock(p_clipboard);
    
    // Try to copy the data from the clipboard, as requested.
    OXTAutoValueRef t_data;
    switch (t_type)
    {
        case TRANSFER_TYPE_TEXT:
            p_clipboard->CopyAsText((OXTStringRef&)&t_data);
            break;
            
        case TRANSFER_TYPE_RTF_TEXT:
            p_clipboard->CopyAsRTFText((OXTDataRef&)&t_data);
            break;
            
        case TRANSFER_TYPE_HTML_TEXT:
            p_clipboard->CopyAsHTMLText((OXTStringRef&)&t_data);
            break;
            
        case TRANSFER_TYPE_STYLED_TEXT:
            p_clipboard->CopyAsLiveCodeStyledText((OXTDataRef&)&t_data);
            break;
            
        case TRANSFER_TYPE_STYLED_TEXT_ARRAY:
            p_clipboard->CopyAsLiveCodeStyledTextArray((OXTArrayRef&)&t_data);
            break;
            
        case TRANSFER_TYPE_RTF:
            p_clipboard->CopyAsRTF((OXTDataRef&)&t_data);
            break;
            
        case TRANSFER_TYPE_HTML:
            p_clipboard->CopyAsHTML((OXTStringRef&)&t_data);
            break;
            
        case TRANSFER_TYPE_IMAGE:
            p_clipboard->CopyAsImage((OXTDataRef&)&t_data);
            break;
            
        case TRANSFER_TYPE_PNG:
            p_clipboard->CopyAsPNG((OXTDataRef&)&t_data);
            break;
            
        case TRANSFER_TYPE_GIF:
            p_clipboard->CopyAsGIF((OXTDataRef&)&t_data);
            break;
            
        case TRANSFER_TYPE_JPEG:
            p_clipboard->CopyAsJPEG((OXTDataRef&)&t_data);
            break;

		case TRANSFER_TYPE_BMP:
			p_clipboard->CopyAsBMP((OXTDataRef&)&t_data);
			break;

		case TRANSFER_TYPE_WIN_METAFILE:
			p_clipboard->CopyAsWinMetafile((OXTDataRef&)&t_data);
			break;

		case TRANSFER_TYPE_WIN_ENH_METAFILE:
			p_clipboard->CopyAsWinEnhMetafile((OXTDataRef&)&t_data);
			break;
            
        case TRANSFER_TYPE_OBJECTS:
            p_clipboard->CopyAsLiveCodeObjects((OXTDataRef&)&t_data);
            break;
            
        case TRANSFER_TYPE_FILES:
            p_clipboard->CopyAsFileList((OXTStringRef&)&t_data);
            break;
            
        case TRANSFER_TYPE_PRIVATE:
            p_clipboard->CopyAsPrivateData((OXTDataRef&)&t_data);
            break;
            
        case TRANSFER_TYPE_NULL:
        case TRANSFER_TYPE_UNICODE_TEXT:    // Legacy only - not supported
        default:
            break;
    }
    
    // Did we manage to get some data?
    if (*t_data == NULL)
        ctxt.LegacyThrow(EE_CLIPBOARD_BADREP);
    else
        r_value = OXTValueRetain(*t_data);
}

void OXTPasteboardSetFullClipboardOrDragData(OXTExecContext& ctxt, OXTNameRef p_index, OXTClipboard* p_clipboard, OXTValueRef p_value, bool p_keep_styles)
{
    // Lock the clipboard
    OXTClipboard::AutoLock t_lock(p_clipboard);
    
    // We can't write to the clipboard if it contains external data -- it needs
    // to be cleared first. Do that automatically.
    if (p_clipboard->GetRawClipboard()->IsExternalData())
        p_clipboard->Clear();

    // What transfer type is desired?
    OXTTransferType t_type = OXTPasteboardTransferTypeFromName(p_index);
    
    // Attempt to copy the data to the clipboard
    OXTAutoStringRef t_string;
    OXTAutoDataRef t_data;
    OXTAutoArrayRef t_array;
    bool t_success = false;
    switch (t_type)
    {
        case TRANSFER_TYPE_TEXT:
            if (ctxt.ConvertToString(p_value, &t_string))
                t_success = p_clipboard->AddText(*t_string, p_keep_styles);
            break;
            
        case TRANSFER_TYPE_HTML_TEXT:
            if (ctxt.ConvertToString(p_value, &t_string))
                t_success = p_clipboard->AddHTMLText(*t_string);
            break;
            
        case TRANSFER_TYPE_RTF_TEXT:
            if (ctxt.ConvertToData(p_value, &t_data))
                t_success = p_clipboard->AddRTFText(*t_data);
            break;
            
        case TRANSFER_TYPE_STYLED_TEXT:
            if (ctxt.ConvertToData(p_value, &t_data))
                t_success = p_clipboard->AddLiveCodeStyledText(*t_data);
            break;
            
        case TRANSFER_TYPE_STYLED_TEXT_ARRAY:
            if (ctxt.ConvertToArray(p_value, &t_array))
                t_success = p_clipboard->AddLiveCodeStyledTextArray(*t_array);
            break;
            
        case TRANSFER_TYPE_RTF:
            if (ctxt.ConvertToData(p_value, &t_data))
                t_success = p_clipboard->AddRTF(*t_data);
            break;
            
        case TRANSFER_TYPE_HTML:
            if (ctxt.ConvertToString(p_value, &t_string))
                t_success = p_clipboard->AddHTML(*t_string);
            break;
            
        case TRANSFER_TYPE_IMAGE:
            if (ctxt.ConvertToData(p_value, &t_data))
                t_success = p_clipboard->AddImage(*t_data);
            break;
            
        case TRANSFER_TYPE_PNG:
            if (ctxt.ConvertToData(p_value, &t_data))
                t_success = p_clipboard->AddPNG(*t_data);
            break;
            
        case TRANSFER_TYPE_GIF:
            if (ctxt.ConvertToData(p_value, &t_data))
                t_success = p_clipboard->AddGIF(*t_data);
            break;
        
        case TRANSFER_TYPE_JPEG:
            if (ctxt.ConvertToData(p_value, &t_data))
                t_success = p_clipboard->AddJPEG(*t_data);
            break;

		case TRANSFER_TYPE_BMP:
			if (ctxt.ConvertToData(p_value, &t_data))
				t_success = p_clipboard->AddBMP(*t_data);
			break;

		case TRANSFER_TYPE_WIN_METAFILE:
			if (ctxt.ConvertToData(p_value, &t_data))
				t_success = p_clipboard->AddWinMetafile(*t_data);
			break;

		case TRANSFER_TYPE_WIN_ENH_METAFILE:
			if (ctxt.ConvertToData(p_value, &t_data))
				t_success = p_clipboard->AddWinEnhMetafile(*t_data);
			break;
            
        case TRANSFER_TYPE_FILES:
            if (ctxt.ConvertToString(p_value, &t_string))
                t_success = p_clipboard->AddFileList(*t_string);
            break;
            
        case TRANSFER_TYPE_OBJECTS:
            if (ctxt.ConvertToData(p_value, &t_data))
                t_success = p_clipboard->AddLiveCodeObjects(*t_data);
            break;
            
        case TRANSFER_TYPE_PRIVATE:
            if (ctxt.ConvertToData(p_value, &t_data))
                t_success = p_clipboard->AddPrivateData(*t_data);
            break;
            
        case TRANSFER_TYPE_UNICODE_TEXT:    // Legacy only -- not supported
        case TRANSFER_TYPE_NULL:
        default:
            break;
    }
    
    // Did the data get added successfully?
    if (!t_success)
        ctxt.LegacyThrow(EE_CLIPBOARD_BADREP);
}

////////////////////////////////////////////////////////////////////////////////

void OXTPasteboardGetRawClipboardTextData(OXTExecContext& ctxt, OXTValueRef& r_value)
{
    OXTPasteboardGetRawClipboardOrDragTextData(ctxt, OXTClipboard::GetSystemClipboard(), r_value);
}

void OXTPasteboardSetRawClipboardTextData(OXTExecContext& ctxt, OXTValueRef p_value)
{
    OXTPasteboardSetRawClipboardOrDragTextData(ctxt, OXTClipboard::GetSystemClipboard(), p_value);
}

void OXTPasteboardGetRawDragTextData(OXTExecContext& ctxt, OXTValueRef& r_value)
{
    OXTPasteboardGetRawClipboardOrDragTextData(ctxt, OXTClipboard::GetSystemDragboard(), r_value);
}

void OXTPasteboardSetRawDragTextData(OXTExecContext& ctxt, OXTValueRef p_value)
{
    OXTPasteboardSetRawClipboardOrDragTextData(ctxt, OXTClipboard::GetSystemDragboard(), p_value);
}

void OXTPasteboardGetRawClipboardOrDragTextData(OXTExecContext& ctxt, const OXTClipboard* p_clipboard, OXTValueRef& r_value)
{
    // Ensure there is an active script clipboard
    if (!p_clipboard->IsLocked())
    {
        ctxt.LegacyThrow(EE_CLIPBOARD_NOTLOCKED);
        return;
    }
    
    // Calling this method is always an error
    ctxt.LegacyThrow(EE_CLIPBOARD_BADREP);
}

void OXTPasteboardSetRawClipboardOrDragTextData(OXTExecContext& ctxt, OXTClipboard* p_clipboard, OXTValueRef p_value)
{
    // Ensure there is an active script clipboard
    if (!p_clipboard->IsLocked())
    {
        ctxt.LegacyThrow(EE_CLIPBOARD_NOTLOCKED);
        return;
    }
    
    // Ensure that the incoming value is an array
    OXTAutoArrayRef t_array;
    if (!ctxt.ConvertToArray(p_value, &t_array))
    {
        ctxt.LegacyThrow(EE_CLIPBOARD_BADREP);
        return;
    }
    
    // Clear the clipboard. Even if adding one of the items in the array fails,
    // we will guarantee that the old clipboard contents have been removed.
    p_clipboard->Clear();
    
    // Place each item in the array onto the clipboard
    if (!OXTValueIsEmpty(*t_array))
    {
        uintptr_t t_iterator = 0;
        OXTNameRef t_key;
        OXTValueRef t_value;
        while (OXTArrayIterate(*t_array, t_iterator, t_key, t_value))
        {
            // Attempt to add this item to the clipboard
            OXTPasteboardSetRawClipboardOrDragData(ctxt, t_key, p_clipboard, t_value);
            if (ctxt.HasError())
                break;
        }
    }
    
    // If an error occurred while writing the clipboard, clear the partial write
    if (ctxt.HasError())
        p_clipboard->Clear();
}

////////////////////////////////////////////////////////////////////////////////

void OXTPasteboardGetFullClipboardTextData(OXTExecContext& ctxt, OXTValueRef& r_value)
{
    OXTPasteboardGetFullClipboardOrDragTextData(ctxt, OXTClipboard::GetSystemClipboard(), r_value);
}

void OXTPasteboardSetFullClipboardTextData(OXTExecContext& ctxt, OXTValueRef p_value)
{
    OXTPasteboardSetFullClipboardOrDragTextData(ctxt, OXTClipboard::GetSystemClipboard(), p_value);
}

void OXTPasteboardGetFullDragTextData(OXTExecContext& ctxt, OXTValueRef& r_value)
{
    OXTPasteboardGetFullClipboardOrDragTextData(ctxt, OXTClipboard::GetSystemDragboard(), r_value);
}

void OXTPasteboardSetFullDragTextData(OXTExecContext& ctxt, OXTValueRef p_value)
{
    OXTPasteboardSetFullClipboardOrDragTextData(ctxt, OXTClipboard::GetSystemDragboard(), p_value);
}

void OXTPasteboardGetFullClipboardOrDragTextData(OXTExecContext& ctxt, const OXTClipboard* p_clipboard, OXTValueRef& r_value)
{
    // Calling this method is always an error
    ctxt.LegacyThrow(EE_CLIPBOARD_BADREP);
}

void OXTPasteboardSetFullClipboardOrDragTextData(OXTExecContext& ctxt, OXTClipboard* p_clipboard, OXTValueRef p_value)
{
    // Ensure that the incoming value is an array
    OXTAutoArrayRef t_array;
    if (!ctxt.ConvertToArray(p_value, &t_array))
    {
        ctxt.LegacyThrow(EE_CLIPBOARD_BADREP);
        return;
    }
    
    // Clear the clipboard. Even if adding one of the items in the array fails,
    // we will guarantee that the old clipboard contents have been removed.
    //
    // The changes are confirmed when it is unlocked, at the end.
    OXTClipboard::AutoLock t_lock(p_clipboard, true);
    p_clipboard->Clear();
    
    // Place each item in the array onto the clipboard, the text last: others
    // bring text of their own.
    //
    // OXT-Beyond: they stay. When it came last before, as the array's order had
    // it, the text took away all that was added before it if that had styles.
    for (bool t_is_text : { false, true })
    {
        uintptr_t t_iterator = 0;
        OXTNameRef t_key;
        OXTValueRef t_value;
        while (!ctxt.HasError() && OXTArrayIterate(*t_array, t_iterator, t_key, t_value))
        {
            // Attempt to add this item to the clipboard
            if ((OXTPasteboardTransferTypeFromName(t_key) == TRANSFER_TYPE_TEXT) == t_is_text)
                OXTPasteboardSetFullClipboardOrDragData(ctxt, t_key, p_clipboard, t_value, true);
        }
    }
    
    // If an error occurred while writing the clipboard, clear the partial write
    if (ctxt.HasError())
        p_clipboard->Clear();
}

////////////////////////////////////////////////////////////////////////////////

void OXTPasteboardEvalDragSourceAsObject(OXTExecContext& ctxt, OXTObjectPtr& r_object)
{
    if (OXTDragDropGetSource())
    {
        r_object . object = OXTDragDropGetSource();
        r_object . part_id = 0;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOTARGET);
}

void OXTPasteboardEvalDragDestinationAsObject(OXTExecContext& ctxt, OXTObjectPtr& r_object)
{
    if (OXTDragDropGetDestination())
    {
        r_object . object = OXTDragDropGetDestination();
        r_object . part_id = 0;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOTARGET);
}

void OXTPasteboardEvalDropChunkAsObject(OXTExecContext& ctxt, OXTObjectPtr& r_object)
{
    if (OXTDragDropGetDestination())
    {
        r_object . object = OXTDragDropGetDropField();
        r_object . part_id = 0;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOTARGET);
}

////////////////////////////////////////////////////////////////////////////////
