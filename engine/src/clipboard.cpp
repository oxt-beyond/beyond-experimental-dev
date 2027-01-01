/* Copyright (C) 2015 LiveCode Ltd.
 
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


#include "clipboard.h"

#include "foundation-auto.h"
#include "imagebitmap.h"
#include "paragraf.h"
#include "object.h"
#include "stack.h"
#include "styledtext.h"
#include "globals.h"
#include "currentstacks.h"
#include "templateobjects.h"
#include "nomemory.h"


// What is asked for isn't there. If that is for want of memory the script is told. (Always false)
static bool NothingToCopy(void)
{
	OXTOrTellIfNoMemory(false);
	return false;
}

OXTClipboard::OXTClipboard(OXTRawClipboard* p_clipboard, bool p_is_dragboard) :
  m_clipboard(p_clipboard),
  m_lock_count(0),
  m_is_dragboard(p_is_dragboard)
{
    ;
}

bool OXTClipboard::IsOwned() const
{
    return m_clipboard->IsOwned();
}

void OXTClipboard::Clear()
{
    // Clear the private data
	ClearPrivateData();
    
    // Pass on the request. (What is there now does not matter.)
    AutoLock t_lock(this, true);
    m_clipboard->Clear();
}

void OXTClipboard::ReleaseData()
{
    // Clear any external data on the clipboard
    if (m_clipboard->IsExternalData())
        m_clipboard->Clear();
}

void OXTClipboard::FlushData()
{
    // Pass on the request
    m_clipboard->FlushData();
}

bool OXTClipboard::Rebind(OXTRawClipboard* p_clipboard)
{
    // Change the underlying clipboard
    m_clipboard = p_clipboard->Retain();
    return true;
}

bool OXTClipboard::IsEmpty() const
{
    return m_clipboard->GetItemCount() == 0 && !HasPrivateData();
}

bool OXTClipboard::AddFileList(OXTStringRef p_file_names)
{
    AutoLock t_lock(this);
    
    // Clear contents if the clipboard contains external data
    if (m_clipboard->IsExternalData())
        Clear();
    
    // Does the clipboard support multiple items?
    if (m_clipboard->SupportsMultipleItems())
    {
        // Split the file name list into individual paths
        OXTAutoArrayRef t_paths;
        if (!OXTStringSplit(p_file_names, OXTSTR("\n"), NULL, kOXTStringOptionCompareExact, &t_paths))
            return false;
        
        // For each path, add a new item to the clipboard
        for (uindex_t i = 0; i < OXTArrayGetCount(*t_paths); i++)
        {
            // Get the existing item for this index or create a new one
            OXTAutoRefcounted<OXTRawClipboardItem> t_item;
            if ((t_item = m_clipboard->GetItemAtIndex(i)) == NULL)
            {
                // No item yet; create a new one and add it to the clipboard
                t_item = m_clipboard->CreateNewItem();
                if (t_item == NULL)
                    return false;
                if (!m_clipboard->AddItem(t_item))
                    return false;
            }
            
            // Get this path
            OXTValueRef t_path;
            if (!OXTArrayFetchValueAtIndex(*t_paths, index_t(i+1), t_path))
                return false;
            
            // Sanity check - should always be a string!
            if (OXTValueGetTypeCode(t_path) != kOXTValueTypeCodeString)
                return false;
            
            // Encode it appropriately for this clipboard
            OXTAutoDataRef t_encoded_path;
            t_encoded_path.Give(m_clipboard->EncodeFileListForTransfer((OXTStringRef)t_path));
			if (*t_encoded_path == NULL)
				return false;
            
            // Add a representation to this item containing the path
            if (!t_item->AddRepresentation(m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeFileURL), *t_encoded_path))
                return false;
            
            // The first item on the list also receives a text representation
            // containing the paths that were added (unless the user has already
            // added a text representation).
            if (i == 0 && !HasText())
                if (!AddTextToItem(t_item, p_file_names))
                    return false;
        }
    }
    else
    {
        // Convert the file list into the correct format
        OXTAutoDataRef t_encoded_list;
        t_encoded_list.Give(m_clipboard->EncodeFileListForTransfer(p_file_names));
		if (*t_encoded_list == NULL)
			return false;
        
        // Get the first item on the clipboard
        OXTAutoRefcounted<OXTRawClipboardItem> t_item = GetItem();
        if (t_item == NULL)
            return false;
        
        // And add the representation to it
        if (!t_item->AddRepresentation(m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeFileURLList), *t_encoded_list))
            return false;
        
        // Add the original list as a text representation as well (unless one
		// already exists)
        if (!HasText() && !AddTextToItem(t_item, p_file_names))
            return false;
    }
    
    // Done!
    return true;
}

bool OXTClipboard::AddText(OXTStringRef p_string, bool p_keep_styles)
{
    // [Bug 19206] Converting text to styled text was causing 
    // presentation issues when attempting to paste into other
    // applications due to the HTML format being included.
    // Only add the plain text representations to the clipboard.

    AutoLock t_lock(this);
    
    // Clear contents if the clipboard contains external data
    if (m_clipboard->IsExternalData())
        Clear();
    
    // Clear contents to ensure that the clipboard does not end up
    // containing data from different copy events.
    // i.e. the HTML/RTF representation would be left untouched
    if (!p_keep_styles && HasLiveCodeStyledTextOrCompatible())
    {
        m_clipboard->Clear();
    }
    
    // Get the first item on the clipboard
    OXTAutoRefcounted<OXTRawClipboardItem> t_item = GetItem();
    if (t_item == NULL)
        return false;

    return AddTextToItem(t_item, p_string);
}

bool OXTClipboard::AddTextToItem(OXTRawClipboardItem* p_item, OXTStringRef p_string)
{
    // For each text encoding that the underlying clipboard supports, encode the
    // text and add it.
    bool t_success = true;
    OXTStringRef t_type_string;
    
    if (t_success && (t_type_string = m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeUTF8)) != NULL)
    {
        // UTF-8
        OXTAutoDataRef t_utf8;
        t_success = OXTStringEncode(p_string, kOXTStringEncodingUTF8, false, &t_utf8);
        if (t_success)
            t_success = p_item->AddRepresentation(t_type_string, *t_utf8);
    }
    if (t_success && (t_type_string = m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeUTF16)) != NULL)
    {
        // UTF-16
        OXTAutoDataRef t_utf16;
        t_success = OXTStringEncode(p_string, kOXTStringEncodingUTF16, false, &t_utf16);
        if (t_success)
            t_success = p_item->AddRepresentation(t_type_string, *t_utf16);
    }
    if (t_success && (t_type_string = m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeISO8859_1)) != NULL)
    {
        // ISO-8859-1 (aka Latin1)
        OXTAutoDataRef t_latin1;
        t_success = OXTStringEncode(p_string, kOXTStringEncodingISO8859_1, false, &t_latin1);
        if (t_success)
            t_success = p_item->AddRepresentation(t_type_string, *t_latin1);
    }
    if (t_success && (t_type_string = m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeMacRoman)) != NULL)
    {
        // MacRoman
        OXTAutoDataRef t_macroman;
        t_success = OXTStringEncode(p_string, kOXTStringEncodingMacRoman, false, &t_macroman);
        if (t_success)
            t_success = p_item->AddRepresentation(t_type_string, *t_macroman);
    }
    if (t_success && (t_type_string = m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeCP1252)) != NULL)
    {
        // Windows codepage 1252 (Western Europe)
        OXTAutoDataRef t_1252;
        t_success = OXTStringEncode(p_string, kOXTStringEncodingWindows1252, false, &t_1252);
        if (t_success)
            t_success = p_item->AddRepresentation(t_type_string, *t_1252);
    }
    
    return t_success;
}

bool OXTClipboard::AddLiveCodeObjects(OXTDataRef p_pickled_objects)
{
    AutoLock t_lock(this);
    
    // Clear contents if the clipboard contains external data
    if (m_clipboard->IsExternalData())
        Clear();
    
    // Get the first item on the clipboard
    OXTAutoRefcounted<OXTRawClipboardItem> t_item = GetItem();
    if (t_item == NULL)
        return false;
    
    // Add the objects to the clipboard under the correct type
    OXTStringRef t_type_string = m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeLiveCodeObjects);
    if (t_type_string == NULL)
        return false;
    
    return t_item->AddRepresentation(t_type_string, p_pickled_objects);
}

bool OXTClipboard::AddLiveCodeStyledText(OXTDataRef p_pickled_text)
{
    AutoLock t_lock(this);
    
    // Clear contents if the clipboard contains external data
    if (m_clipboard->IsExternalData())
        Clear();
    
    // Get the first item on the clipboard
    OXTAutoRefcounted<OXTRawClipboardItem> t_item = GetItem();
    if (t_item == NULL)
        return false;
    
    // Styled text can be presented in various forms; try each of these.
    bool t_success = true;
    OXTStringRef t_type_string;
    
    if (t_success && (t_type_string = m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeLiveCodeStyledText)) != NULL)
    {
        t_success = t_item->AddRepresentation(t_type_string, p_pickled_text);
    }
    if (t_success && (t_type_string = m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeRTF)) != NULL)
    {
        // This type is optional as it may not be a faithful representation
        OXTAutoDataRef t_rtf;
        t_rtf.Give(ConvertStyledTextToRTF(p_pickled_text));
        if (*t_rtf != NULL)
            t_success = t_item->AddRepresentation(t_type_string, *t_rtf);
    }
    if (t_success && (t_type_string = m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeHTML)) != NULL)
    {
        // This type is optional as it may not be a faithful representation
        OXTAutoStringRef t_html;
        t_html.Give(ConvertStyledTextToHTML(p_pickled_text));
        if (*t_html != NULL)
		{
			// All platforms accept UTF-8 as an encoding for HTML on the clipboard
			OXTAutoDataRef t_html_utf8;
			t_success = OXTStringEncode(*t_html, kOXTStringEncodingUTF8, false, &t_html_utf8);
			
			if (t_success)
			{
				OXTAutoDataRef t_encoded;
				t_encoded.Give(m_clipboard->EncodeHTMLFragmentForTransfer(*t_html_utf8));
				t_success = *t_encoded != nil;
				if (t_success)
					t_success = t_item->AddRepresentation(t_type_string, *t_encoded);
			}
		}
    }
    
    // Also attempt to add as plain text, so we have a fall-back
    if (t_success)
    {
        // This type is optional as it may not be a faithful representation
        OXTAutoStringRef t_text;
        t_text.Give(ConvertStyledTextToText(p_pickled_text));
        if (*t_text != NULL)
            t_success = AddTextToItem(t_item, *t_text);
    }
    
    return t_success;
}

bool OXTClipboard::AddLiveCodeStyledTextArray(OXTArrayRef p_styled_text)
{
    // Convert the styled text array to serialised styled text and add that way.
    OXTAutoDataRef t_pickled_text;
    t_pickled_text.Give(ConvertStyledTextArrayToStyledText(p_styled_text));
    if (*t_pickled_text == NULL)
        return false;
    
    return AddLiveCodeStyledText(*t_pickled_text);
}

bool OXTClipboard::AddHTMLText(OXTStringRef p_html_string)
{
    // Adding HTML to the clipboard is done by converting the HTML to LiveCode's
    // internal styled-text format and then adding it to the clipboard in that
    // format.
    //
    // This is a lossy process but preserves legacy behaviour.
    OXTAutoDataRef t_pickled_text;
    t_pickled_text.Give(ConvertHTMLToStyledText(p_html_string));
    if (*t_pickled_text == NULL)
        return false;
    
    return AddLiveCodeStyledText(*t_pickled_text);
}

bool OXTClipboard::AddRTFText(OXTDataRef p_rtf_data)
{
    // Adding RTF to the clipboard is done by converting the RTF to LiveCode's
    // internal styled-text format and then adding it to the clipboard in that
    // format.
    //
    // This is a lossy process but preserves legacy behaviour.
    OXTAutoDataRef t_pickled_text;
    t_pickled_text.Give(ConvertRTFToStyledText(p_rtf_data));
    if (*t_pickled_text == NULL)
        return false;
    
    return AddLiveCodeStyledText(*t_pickled_text);
}

bool OXTClipboard::AddRTF(OXTDataRef p_rtf)
{
    AutoLock t_lock(this);
    
    // Clear the contents if the clipboard contains external data
    if (m_clipboard->IsExternalData())
        Clear();
    
    // Get the first item on the clipboard
    OXTAutoRefcounted<OXTRawClipboardItem> t_item = GetItem();
    if (t_item == NULL)
        return false;
    
    // Add the data to the clipboard with the correct type
    OXTStringRef t_type_string = m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeRTF);
    if (t_type_string == NULL)
        return false;
    
    return t_item->AddRepresentation(t_type_string, p_rtf);
}

bool OXTClipboard::AddHTML(OXTStringRef p_html)
{
    AutoLock t_lock(this);
    
	// All platforms support UTF-8 as a text encoding for HTML on the clipboard
	OXTAutoDataRef t_html_utf8;
	if (!OXTStringEncode(p_html, kOXTStringEncodingUTF8, false, &t_html_utf8))
		return false;

    // Clear the contents if the clipboard contains external data
    if (m_clipboard->IsExternalData())
        Clear();
    
    // Get the first item on the clipboard
    OXTAutoRefcounted<OXTRawClipboardItem> t_item = GetItem();
    if (t_item == NULL)
        return false;

	// Encode the HTML in the required format for the clipboard
	OXTAutoDataRef t_encoded;
	t_encoded.Give(m_clipboard->EncodeHTMLFragmentForTransfer(*t_html_utf8));
	if (*t_encoded == nil)
		return false;

    // Add the data to the clipboard with the correct type
    OXTStringRef t_type_string = m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeHTML);
    if (t_type_string == NULL)
        return false;
    
    return t_item->AddRepresentation(t_type_string, *t_encoded);
}

bool OXTClipboard::AddPNG(OXTDataRef p_png)
{
    AutoLock t_lock(this);
    
    // Clear contents if the clipboard contains external data
    if (m_clipboard->IsExternalData())
        Clear();
    
    // Get the first item on the clipboard
    OXTAutoRefcounted<OXTRawClipboardItem> t_item = GetItem();
    if (t_item == NULL)
        return false;
    
    // Add the objects to the clipboard under the correct type
    OXTStringRef t_type_string = m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypePNG);
    if (t_type_string == NULL)
        return false;
    
    return t_item->AddRepresentation(t_type_string, p_png);
}

bool OXTClipboard::AddGIF(OXTDataRef p_gif)
{
    AutoLock t_lock(this);
    
    // Clear contents if the clipboard contains external data
    if (m_clipboard->IsExternalData())
        Clear();
    
    // Get the first item on the clipboard
    OXTAutoRefcounted<OXTRawClipboardItem> t_item = GetItem();
    if (t_item == NULL)
        return false;
    
    // Add the objects to the clipboard under the correct type
    OXTStringRef t_type_string = m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeGIF);
    if (t_type_string == NULL)
        return false;
    
    return t_item->AddRepresentation(t_type_string, p_gif);
}

bool OXTClipboard::AddJPEG(OXTDataRef p_jpeg)
{
    AutoLock t_lock(this);
    
    // Clear contents if the clipboard contains external data
    if (m_clipboard->IsExternalData())
        Clear();
    
    // Get the first item on the clipboard
    OXTAutoRefcounted<OXTRawClipboardItem> t_item = GetItem();
    if (t_item == NULL)
        return false;
    
    // Add the objects to the clipboard under the correct type
    OXTStringRef t_type_string = m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeJPEG);
    if (t_type_string == NULL)
        return false;
    
    return t_item->AddRepresentation(t_type_string, p_jpeg);
}

bool OXTClipboard::AddBMP(OXTDataRef p_bmp)
{
	AutoLock t_lock(this);

	// Clear contents if the clipboard contains external data
	if (m_clipboard->IsExternalData())
		Clear();

	// Get the first item on the clipboard
	OXTAutoRefcounted<OXTRawClipboardItem> t_item = GetItem();
	if (t_item == NULL)
		return false;

	// Add the objects to the clipboard under the correct type
	OXTStringRef t_type_string = m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeWinDIBv5);
	if (t_type_string == NULL)
		return false;

	// Encode the BMP for transfer
	OXTAutoDataRef t_bmp;
	t_bmp.Give(m_clipboard->EncodeBMPForTransfer(p_bmp));
	if (*t_bmp == NULL)
		return false;

	return t_item->AddRepresentation(t_type_string, *t_bmp);
}

bool OXTClipboard::AddWinMetafile(OXTDataRef p_wmf)
{
	AutoLock t_lock(this);

	// Clear contents if the clipboard contains external data
	if (m_clipboard->IsExternalData())
		Clear();

	// Get the first item on the clipboard
	OXTAutoRefcounted<OXTRawClipboardItem> t_item = GetItem();
	if (t_item == NULL)
		return false;

	// Add the objects to the clipboard under the correct type
	OXTStringRef t_type_string = m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeWinMF);
	if (t_type_string == NULL)
		return false;

	return t_item->AddRepresentation(t_type_string, p_wmf);
}

bool OXTClipboard::AddWinEnhMetafile(OXTDataRef p_emf)
{
	AutoLock t_lock(this);

	// Clear contents if the clipboard contains external data
	if (m_clipboard->IsExternalData())
		Clear();

	// Get the first item on the clipboard
	OXTAutoRefcounted<OXTRawClipboardItem> t_item = GetItem();
	if (t_item == NULL)
		return false;

	// Add the objects to the clipboard under the correct type
	OXTStringRef t_type_string = m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeWinEMF);
	if (t_type_string == NULL)
		return false;

	return t_item->AddRepresentation(t_type_string, p_emf);
}

bool OXTClipboard::AddImage(OXTDataRef p_image_data)
{
    // Examine the data to see if it matches any of the formats that we handle
    if (OXTImageDataIsPNG(p_image_data))
        return AddPNG(p_image_data);
    if (OXTImageDataIsGIF(p_image_data))
        return AddGIF(p_image_data);
    if (OXTImageDataIsJPEG(p_image_data))
        return AddJPEG(p_image_data);
	if (OXTImageDataIsBMP(p_image_data))
		return AddBMP(p_image_data);
    
    return false;
}

bool OXTClipboard::AddPrivateData(OXTDataRef p_private_data)
{
    // Clear contents if the clipboard contains external data
    if (m_clipboard->IsExternalData())
        Clear();
    
    // Update the stored private data
    m_private_data.Reset(p_private_data);
    
    // Ensure that an item is always on the clipboard, even if it is empty
    if (m_clipboard->GetItemCount() == 0)
    {
        OXTAutoRefcounted<OXTRawClipboardItem> t_item = m_clipboard->CreateNewItem();
        m_clipboard->AddItem(t_item);
    }
    
    return true;
}

bool OXTClipboard::HasFileList() const
{
    AutoLock t_lock(this);
    
    // A list of files can be returned as either multiple file URL items or a
    // single file URL list item.
    OXTAutoRefcounted<const OXTRawClipboardItem> t_item = GetItem();
    if (t_item == NULL)
        return false;
    
    if (t_item->HasRepresentation(m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeFileURL)))
        return true;
    if (t_item->HasRepresentation(m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeFileURLList)))
        return true;
    
    return false;
}

bool OXTClipboard::HasText() const
{
    AutoLock t_lock(this);
    
    // The clipboard has text if any of the known formats are present
    OXTAutoRefcounted<const OXTRawClipboardItem> t_item = GetItem();
    if (t_item == NULL)
        return false;
    
    if (t_item->HasRepresentation(m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeUTF8)))
        return true;
    if (t_item->HasRepresentation(m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeUTF16)))
        return true;
    if (t_item->HasRepresentation(m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeISO8859_1)))
        return true;
    if (t_item->HasRepresentation(m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeMacRoman)))
        return true;
    if (t_item->HasRepresentation(m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeCP1252)))
        return true;
    
    return false;
}

bool OXTClipboard::HasLiveCodeObjects() const
{
    AutoLock t_lock(this);
    
    // Check for the corresponding type
    OXTAutoRefcounted<const OXTRawClipboardItem> t_item = GetItem();
    if (t_item == NULL)
        return false;
    
    return t_item->HasRepresentation(m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeLiveCodeObjects));
}

bool OXTClipboard::HasLiveCodeStyledText() const
{
    AutoLock t_lock(this);
    
    // Check for the corresponding type
    OXTAutoRefcounted<const OXTRawClipboardItem> t_item = GetItem();
    if (t_item == NULL)
        return false;
    
    return t_item->HasRepresentation(m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeLiveCodeStyledText));
}

bool OXTClipboard::HasRTF() const
{
    AutoLock t_lock(this);
    
    // Check for the corresponding type
    OXTAutoRefcounted<const OXTRawClipboardItem> t_item = GetItem();
    if (t_item == NULL)
        return false;
    
    return t_item->HasRepresentation(m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeRTF));
}

bool OXTClipboard::HasHTML() const
{
    AutoLock t_lock(this);
    
    // Check for the corresponding type
    OXTAutoRefcounted<const OXTRawClipboardItem> t_item = GetItem();
    if (t_item == NULL)
        return false;
    
    return t_item->HasRepresentation(m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeHTML));
}

bool OXTClipboard::HasPNG() const
{
    AutoLock t_lock(this);
    
    // Check for the corresponding type
    OXTAutoRefcounted<const OXTRawClipboardItem> t_item = GetItem();
    if (t_item == NULL)
        return false;
	
#if defined(__MAC__) && !defined(MODE_SERVER)
	// Many Mac apps (like Preview) present things as TIFF on the clipboard. Since
	// the engine doesn't currently understand TIFF generally we make TIFF data
	// masquerade as PNG.
	if (t_item -> HasRepresentation(m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeTIFF)))
		return true;
#endif
	
    return t_item->HasRepresentation(m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypePNG));
}

bool OXTClipboard::HasGIF() const
{
    AutoLock t_lock(this);
    
    // Check for the corresponding type
    OXTAutoRefcounted<const OXTRawClipboardItem> t_item = GetItem();
    if (t_item == NULL)
        return false;
    
    return t_item->HasRepresentation(m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeGIF));
}

bool OXTClipboard::HasJPEG() const
{
    AutoLock t_lock(this);
    
    // Check for the corresponding type
    OXTAutoRefcounted<const OXTRawClipboardItem> t_item = GetItem();
    if (t_item == NULL)
        return false;
    
    return t_item->HasRepresentation(m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeJPEG));
}

bool OXTClipboard::HasBMP() const
{
	AutoLock t_lock(this);

	// Check for the corresponding type
	OXTAutoRefcounted<const OXTRawClipboardItem> t_item = GetItem();
	if (t_item == NULL)
		return false;

	return t_item->HasRepresentation(m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeWinDIB))
		|| t_item->HasRepresentation(m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeWinDIBv5));
}

bool OXTClipboard::HasWinMetafile() const
{
	AutoLock t_lock(this);

	// Check for the corresponding type
	OXTAutoRefcounted<const OXTRawClipboardItem> t_item = GetItem();
	if (t_item == NULL)
		return false;

	return t_item->HasRepresentation(m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeWinMF));
}

bool OXTClipboard::HasWinEnhMetafile() const
{
	AutoLock t_lock(this);

	// Check for the corresponding type
	OXTAutoRefcounted<const OXTRawClipboardItem> t_item = GetItem();
	if (t_item == NULL)
		return false;

	return t_item->HasRepresentation(m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeWinEMF));
}

bool OXTClipboard::HasImage() const
{
    // Images are any of PNG, GIF or JPEG
    AutoLock t_lock(this);
	return HasPNG() || HasGIF() || HasJPEG() || HasBMP();
}

bool OXTClipboard::HasTextOrCompatible() const
{
    // Styled text is compatible with plain text. A list of file paths can also
    // be auto-converted into text.
    AutoLock t_lock(this);
    return HasText() || HasLiveCodeStyledTextOrCompatible() || HasFileList();
}

bool OXTClipboard::HasLiveCodeStyledTextOrCompatible() const
{
    // Note that plain text is *not* up-converted to styled text
    AutoLock t_lock(this);
    return HasLiveCodeStyledText() || HasRTF() || HasHTML();
}

bool OXTClipboard::HasPrivateData() const
{
    return m_private_data.IsSet();
}

bool OXTClipboard::CopyAsFileList(OXTStringRef& r_file_list) const
{
    AutoLock t_lock(this);
    
    // String containing a newline-separated list of file paths
    OXTStringRef t_output = NULL;
    
    // If the clipboard supports multiple items, look for multiple "file URL"
    // representations.
    if (m_clipboard->SupportsMultipleItems())
    {
        // Accumulate the items into a list, separated by newlines
        OXTAutoListRef t_list;
        if (!OXTListCreateMutable('\n', &t_list))
            return false;
        
        uindex_t t_count = m_clipboard->GetItemCount();
        bool t_has_files = t_count == 0;
        for (uindex_t i = 0; i < t_count; i++)
        {
            // Get this item and extract the file URL representation from it
            const OXTRawClipboardItemRep* t_rep = NULL;
            OXTAutoRefcounted<const OXTRawClipboardItem> t_item = m_clipboard->GetItemAtIndex(i);
            if (t_item == NULL)
                return false;
            
            // OXT-Beyond: one that is no file is left out. It made the whole list
            // unavailable.
            t_rep = t_item->FetchRepresentationByType(m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeFileURL));
            if (t_rep == NULL)
                continue;
            t_has_files = true;
            
            // Get the data for this representation and decode it
            OXTAutoStringRef t_url;
            OXTAutoDataRef t_encoded_url;
            t_encoded_url.Give(t_rep->CopyData());
			if (*t_encoded_url == NULL)
				return NothingToCopy();
            t_url.Give(m_clipboard->DecodeTransferredFileList(*t_encoded_url));
			if (*t_url == NULL)
				return NothingToCopy();
            
            // Append it to the list
            if (!OXTListAppend(*t_list, *t_url))
                return NothingToCopy();
        }
        
        // Convert the list to a string
        if (!t_has_files)
            return false;
        if (!OXTListCopyAsString(*t_list, t_output))
            return NothingToCopy();
    }
    else
    {
        // Clipboard only supports a single item. Grab the contents of the file
        // URL list representation and massage slightly.
        OXTAutoRefcounted<const OXTRawClipboardItem> t_item = GetItem();
        if (t_item == NULL)
            return false;
        
        const OXTRawClipboardItemRep* t_rep = t_item->FetchRepresentationByType(m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeFileURLList));
        if (t_rep == NULL)
            return false;
        
		// Decode the list of files
        OXTAutoDataRef t_data;
        t_data.Give(t_rep->CopyData());
		if (*t_data == NULL)
			return NothingToCopy();
		t_output = m_clipboard->DecodeTransferredFileList(*t_data);
    }
    
    if (t_output == NULL)
        return NothingToCopy();

    // All done
    r_file_list = t_output;
    return true;
}

bool OXTClipboard::CopyAsText(OXTStringRef& r_text) const
{
    AutoLock t_lock(this);
    
    // Try to fetch the data using any of the supported text types
    OXTAutoRefcounted<const OXTRawClipboardItem> t_item = GetItem();
    if (t_item == NULL)
        return false;
    
	// IM-2016-11-21: [[ Bug 18652 ]] If we should be able to fetch using a text encoding then return
	//    false if conversion fails instead of falling through to other encodings.
	if (t_item->HasRepresentation(m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeUTF8)))
		return CopyAsEncodedText(t_item, kOXTRawClipboardKnownTypeUTF8, kOXTStringEncodingUTF8, r_text);
	if (t_item->HasRepresentation(m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeUTF16)))
		return CopyAsEncodedText(t_item, kOXTRawClipboardKnownTypeUTF16, kOXTStringEncodingUTF16, r_text);
	if (t_item->HasRepresentation(m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeISO8859_1)))
		return CopyAsEncodedText(t_item, kOXTRawClipboardKnownTypeISO8859_1, kOXTStringEncodingISO8859_1, r_text);
	if (t_item->HasRepresentation(m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeMacRoman)))
		return CopyAsEncodedText(t_item, kOXTRawClipboardKnownTypeMacRoman, kOXTStringEncodingMacRoman, r_text);
	if (t_item->HasRepresentation(m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeCP1252)))
		return CopyAsEncodedText(t_item, kOXTRawClipboardKnownTypeCP1252, kOXTStringEncodingWindows1252, r_text);
    
    // As a fallback, try to convert a list of file paths into text
    if (CopyAsFileList(r_text))
        return true;
    
    // OXT-Beyond: another program may have copied a page or RTF only. The text
    // is among the keys then, and it is the words of that.
    OXTAutoDataRef t_styled;
    if (CopyAsLiveCodeStyledTextOrCompatible(&t_styled))
    {
        OXTStringRef t_words = ConvertStyledTextToText(*t_styled);
        if (t_words != NULL)
        {
            r_text = t_words;
            return true;
        }
        return NothingToCopy();
    }
    
    // None of the text representations existed
    return false;
}

bool OXTClipboard::CopyAsLiveCodeObjects(OXTDataRef& r_objects) const
{
    return CopyAsData(kOXTRawClipboardKnownTypeLiveCodeObjects, r_objects);
}

bool OXTClipboard::CopyAsLiveCodeStyledTextOrCompatible(OXTDataRef& r_pickled_text) const
{
    // Note that plain text is *not* up-converted to styled text
    AutoLock t_lock(this);
    
    // First, try to get the data directly as styled text
    if (CopyAsData(kOXTRawClipboardKnownTypeLiveCodeStyledText, r_pickled_text))
        return true;
    
    // No LiveCode styled text on the clipboard; try RTF
    OXTAutoDataRef t_rtf;
    if (CopyAsData(kOXTRawClipboardKnownTypeRTF, &t_rtf))
    {
        // Convert to LiveCode styled text
        OXTDataRef t_pickled_text = ConvertRTFToStyledText(*t_rtf);
        if (t_pickled_text != NULL)
        {
            r_pickled_text = t_pickled_text;
            return true;
        }
        // (What is found instead can have less of the text's looks)
        NothingToCopy();
    }
    
    // Could not grab as either styled text or RTF. Try with HTML.
    OXTAutoStringRef t_html;
    if (CopyAsHTML(&t_html))
    {
		// Convert to LiveCode styled text. The browsers put a <meta> tag with their
		// charset in front of what they copy. (In LiveCode a page with one was
		// decoded twice, and so lost its accents.)
		OXTDataRef t_pickled_text = ConvertHTMLToStyledText(*t_html, true);
		if (t_pickled_text != NULL)
		{
			r_pickled_text = t_pickled_text;
			return true;
		}
		NothingToCopy();
    }
    
    return false;
}

bool OXTClipboard::CopyAsLiveCodeStyledText(OXTDataRef& r_pickled_text) const
{
    AutoLock t_lock(this);
    
    if (CopyAsLiveCodeStyledTextOrCompatible(r_pickled_text))
        return true;
    
    // Finally, try plain text.
    OXTAutoStringRef t_plain_text;
    if (CopyAsText(&t_plain_text))
    {
        // Convert to LiveCode styled text
        OXTDataRef t_pickled_text = ConvertTextToStyledText(*t_plain_text);
        if (t_pickled_text != NULL)
        {
            r_pickled_text = t_pickled_text;
            return true;
        }
    }
    
    // There was nothing on the clipboard that could be converted to LiveCode
    // styled text.
    return NothingToCopy();
}

bool OXTClipboard::CopyAsLiveCodeStyledTextArray(OXTArrayRef& r_styles) const
{
    // Get the clipboard contents as serialised LiveCode styled text
    OXTAutoDataRef t_serialised;
    if (!CopyAsLiveCodeStyledText(&t_serialised))
        return false;
    
    // Convert the serialised form to array form
    OXTArrayRef t_styles = ConvertStyledTextToStyledTextArray(*t_serialised);
    if (t_styles == NULL)
        return NothingToCopy();
    
    r_styles = t_styles;
    return true;
}

bool OXTClipboard::CopyAsRTFText(OXTDataRef& r_rtf) const
{
    AutoLock t_lock(this);
    
    // Grab the data as LiveCode styled text then convert to RTF. This ensures
    // that the returned RTF is usable by the LiveCode field object.
    OXTAutoDataRef t_pickled_text;
    if (!CopyAsLiveCodeStyledText(&t_pickled_text))
        return false;
    
    OXTDataRef t_rtf = ConvertStyledTextToRTF(*t_pickled_text);
    if (t_rtf == NULL)
        return NothingToCopy();
    
    r_rtf = t_rtf;
    return true;
}

bool OXTClipboard::CopyAsHTMLText(OXTStringRef& r_html) const
{
    AutoLock t_lock(this);
    
    // Grab the data as LiveCode styled text then convert to HTML. This ensures
    // that the returned HTML is usable by the LiveCode field object.
    OXTAutoDataRef t_pickled_text;
    if (!CopyAsLiveCodeStyledText(&t_pickled_text))
        return false;
    
	OXTStringRef t_html = ConvertStyledTextToHTML(*t_pickled_text);
    if (t_html == nil)
        return NothingToCopy();
    
    r_html = t_html;
    return true;
}

bool OXTClipboard::CopyAsRTF(OXTDataRef& r_rtf_data) const
{
    return CopyAsData(kOXTRawClipboardKnownTypeRTF, r_rtf_data);
}

bool OXTClipboard::CopyAsHTML(OXTStringRef& r_html) const
{
	OXTAutoDataRef t_data;
	if (!CopyAsData(kOXTRawClipboardKnownTypeHTML, &t_data))
		return false;

	OXTAutoDataRef t_decoded;
	t_decoded.Give(m_clipboard->DecodeTransferredHTML(*t_data));
	if (*t_decoded == nil)
		return NothingToCopy();

	// Convert the decoded HTML data into a string
	OXTStringEncoding t_encoding = GuessHTMLEncoding(*t_decoded);
	OXTAutoStringRef t_html_string;
	if (!OXTStringDecode(*t_decoded, t_encoding, false, &t_html_string))
		return NothingToCopy();

	r_html = t_html_string.Take();
	return true;
}

bool OXTClipboard::CopyAsPNG(OXTDataRef& r_png) const
{
    if (CopyAsData(kOXTRawClipboardKnownTypePNG, r_png))
		return true;
	
#if defined(__MAC__) && !defined(MODE_SERVER)
	OXTAutoDataRef t_tiff_data;
	if (!CopyAsData(kOXTRawClipboardKnownTypeTIFF, &t_tiff_data))
		return false;
	
	extern bool OXTMacPasteboardConvertTIFFToPNG(OXTDataRef p_in_data, OXTDataRef& r_out_data);
	if (!OXTMacPasteboardConvertTIFFToPNG(*t_tiff_data, r_png))
		return NothingToCopy();
	
	return true;
#else
	return false;
#endif
}

bool OXTClipboard::CopyAsGIF(OXTDataRef& r_gif) const
{
    return CopyAsData(kOXTRawClipboardKnownTypeGIF, r_gif);
}

bool OXTClipboard::CopyAsJPEG(OXTDataRef& r_jpeg) const
{
    return CopyAsData(kOXTRawClipboardKnownTypeJPEG, r_jpeg);
}

bool OXTClipboard::CopyAsBMP(OXTDataRef& r_bmp) const
{
	// Copy and decode the BMP file
	OXTAutoDataRef t_bmp;
	if (!CopyAsData(kOXTRawClipboardKnownTypeWinDIBv5, &t_bmp))
    {
        if (!CopyAsData(kOXTRawClipboardKnownTypeWinDIB, &t_bmp))
        {
		    return false;
	    }
    }

	OXTDataRef t_decoded = m_clipboard->DecodeTransferredBMP(*t_bmp);
	if (t_decoded == nil)
		return NothingToCopy();

	r_bmp = t_decoded;
	return true;
}

bool OXTClipboard::CopyAsWinMetafile(OXTDataRef& r_wmf) const
{
	return CopyAsData(kOXTRawClipboardKnownTypeWinMF, r_wmf);
}

bool OXTClipboard::CopyAsWinEnhMetafile(OXTDataRef& r_emf) const
{
	return CopyAsData(kOXTRawClipboardKnownTypeWinEMF, r_emf);
}

bool OXTClipboard::CopyAsImage(OXTDataRef& r_image) const
{
    // The order here is fairly arbitrary
    AutoLock t_lock(this);
    return CopyAsPNG(r_image) || CopyAsJPEG(r_image) || CopyAsGIF(r_image) || CopyAsBMP(r_image);
}

bool OXTClipboard::CopyAsPrivateData(OXTDataRef& r_data) const
{
    if (!m_private_data.IsSet())
        return false;
    
    r_data = OXTValueRetain(*m_private_data);
    return true;
}

// Wrapper for OXTStringIsEqualTo that handles NULL parameters
static bool OXTTypeMatches(OXTStringRef p_one, OXTStringRef p_two)
{
    if (p_one == NULL || p_two == NULL)
        return false;
    return OXTStringIsEqualTo(p_one, p_two, kOXTStringOptionCompareExact);
}

int OXTClipboard::GetLegacyOrdering() const
{
    AutoLock t_lock(this);
    
    // Grab the first item on the clipboard - for backwards compatibility, only
    // this first item is examined. No item means neither type is present.
    OXTAutoRefcounted<const OXTRawClipboardItem> t_item = GetItem();
    if (t_item == NULL)
        return 0;
    
    // Scan through the list of representations
    for (uindex_t i = 0; i < t_item->GetRepresentationCount(); i++)
    {
        // Get the representation
        const OXTRawClipboardItemRep* t_rep = t_item->FetchRepresentationAtIndex(i);
        
        // Is this an image representation?
        OXTAutoStringRef t_type;
        t_type.Give(t_rep->CopyTypeString());
        if (OXTTypeMatches(*t_type, m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypePNG))
            || OXTTypeMatches(*t_type, m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeGIF))
            || OXTTypeMatches(*t_type, m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeJPEG)))
            return 1;
        
        // Is this a text (or text-like) representation?
        if (OXTTypeMatches(*t_type, m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeUTF8))
            || OXTTypeMatches(*t_type, m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeUTF16))
            || OXTTypeMatches(*t_type, m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeISO8859_1))
            || OXTTypeMatches(*t_type, m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeMacRoman))
            || OXTTypeMatches(*t_type, m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeISO8859_1))
            || OXTTypeMatches(*t_type, m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeCP1252))
            || OXTTypeMatches(*t_type, m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeHTML))
            || OXTTypeMatches(*t_type, m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeRTF))
            || OXTTypeMatches(*t_type, m_clipboard->GetKnownTypeString(kOXTRawClipboardKnownTypeLiveCodeStyledText)))
            return -1;
    }
    
    // Neither an image nor a text type was found
    return 0;
}

OXTParagraph* OXTClipboard::CopyAsParagraphs(OXTField* p_via_field) const
{
    AutoLock t_lock(this);
    
    // Copy the data as styled text, first
    OXTAutoDataRef t_pickled_text;
    if (CopyAsLiveCodeStyledText(&t_pickled_text))
    {
        // Turn the pickled text into a StyledText object
	    OXTAutoPointer<OXTObject> t_object = OXTObject::unpickle(*t_pickled_text, p_via_field -> getstack());
        if (!t_object)
        {
            OXTOrTellIfNoMemory(false);
            return NULL;
        }
        
        // And from that, get the paragraph structures that the field can deal with
        OXTParagraph *t_paragraphs;
        t_paragraphs = (static_cast<OXTStyledText*>(t_object.Get()))->grabparagraphs(p_via_field);

        return t_paragraphs;
    }
    
    // There was no styled text - use plain text instead
    OXTAutoStringRef t_text;
    if (CopyAsText(&t_text))
    {
        OXTParagraph *t_paragraphs = p_via_field->texttoparagraphs(*t_text);
        OXTOrTellScript(t_paragraphs != nil);
        return t_paragraphs;
    }
    
    // There was nothing that could convert to paragraphs
    return NULL;
}

OXTRawClipboardItem* OXTClipboard::GetItem()
{
    // Can't do anything without an underlying clipboard
    if (m_clipboard == NULL)
        return NULL;
    
    // Attempt to get a pre-existing item from the clipboard
    OXTAutoRefcounted<OXTRawClipboardItem> t_item = m_clipboard->GetItemAtIndex(0);
    
    // If there is not already an item, create it now
    if (t_item == NULL)
    {
        t_item = m_clipboard->CreateNewItem();
        if (t_item == NULL || !m_clipboard->AddItem(t_item))
            return NULL;
    }
    
    return t_item->Retain();
}

const OXTRawClipboardItem* OXTClipboard::GetItem() const
{
    // Can't do anything without an underlying clipboard
    if (m_clipboard == NULL)
        return NULL;
    
    // Only pre-existing clipboard items will be returned
    OXTAutoRefcounted<const OXTRawClipboardItem> t_item = m_clipboard->GetItemAtIndex(0);
    if (t_item == NULL)
        return NULL;
    
    return t_item->Retain();
}

OXTStringRef OXTClipboard::ConvertStyledTextToText(OXTDataRef p_pickled_text)
{
    // Turn the pickled text into a StyledText object
	OXTAutoPointer<OXTObject> t_object = OXTObject::unpickle(p_pickled_text, OXTTemplatesGetField() -> getstack());
    if (!t_object)
        return NULL;
    
    // And from that, get the paragraph structures that the field can deal with
    OXTParagraph *t_paragraphs;
    t_paragraphs = (static_cast<OXTStyledText*>(t_object.Get()))->getparagraphs();
    if (t_paragraphs == NULL)
        return NULL;
    
    // Export the field contents as plain text
    OXTAutoStringRef t_text;
    if (!OXTTemplatesGetField()->exportasplaintext(t_paragraphs, 0, INT32_MAX,
                                            &t_text))
        return NULL;

    return t_text.Take();
}

OXTStringRef OXTClipboard::ConvertStyledTextToHTML(OXTDataRef p_pickled_text)
{
    // Turn the pickled text into a StyledText object
    OXTAutoPointer<OXTObject> t_object =
        OXTObject::unpickle(p_pickled_text, OXTTemplatesGetField() -> getstack());
    if (!t_object)
        return NULL;
    
    // And from that, get the paragraph structures that the field can deal with
    OXTParagraph *t_paragraphs;
    t_paragraphs = (static_cast<OXTStyledText*>(t_object.Get()))->getparagraphs();
    if (t_paragraphs == NULL)
        return NULL;
    
    // Export the field contents as HTML
    OXTAutoDataRef t_html;
    if (!OXTTemplatesGetField()->exportashtmltext(t_paragraphs, 0, INT32_MAX,
                                           false, &t_html))
        return NULL;

	// Convert the HTML into a string
	// exportashtmltext always returns native-encoded data (where non-ASCII chars are entity-encoded)
	OXTAutoStringRef t_html_string;
	if (!OXTStringDecode(*t_html, kOXTStringEncodingNative, false, &t_html_string))
		return nil;

	return t_html_string.Take();
}

OXTDataRef OXTClipboard::ConvertStyledTextToRTF(OXTDataRef p_pickled_text)
{
    // Turn the pickled text into a StyledText object
    OXTAutoPointer<OXTObject> t_object =
        OXTObject::unpickle(p_pickled_text, OXTTemplatesGetField() -> getstack());
    if (!t_object)
        return NULL;
    
    // And from that, get the paragraph structures that the field can deal with
    OXTParagraph *t_paragraphs;
    t_paragraphs = (static_cast<OXTStyledText*>(t_object.Get()))->getparagraphs();
    if (t_paragraphs == NULL)
        return NULL;
    
    // Export the field contents as RTF
    OXTAutoStringRef t_text;
    if (!OXTTemplatesGetField()->exportasrtftext(t_paragraphs, 0, INT32_MAX, &t_text))
        return NULL;
    
    // The RTF format description specifies that only 7-bit ASCII characters are
    // valid. However, it can contain bytes with the high bit set if it contains
    // binary data inline. Therefore, the platform's native encoding needs to
    // be used here, to preserve those bytes.
    OXTAutoDataRef t_rtf;
    if (!OXTStringEncode(*t_text, kOXTStringEncodingNative, false, &t_rtf))
        return NULL;
    
    return t_rtf.Take();
}

OXTDataRef OXTClipboard::ConvertRTFToStyledText(OXTDataRef p_rtf_data)
{
    // Treat the RTF as a string in the native encoding (it really should be
    // 7-bit ASCII but it may include inline binary data with the high bit set).
    OXTAutoStringRef t_rtf_string;
    if (!OXTStringDecode(p_rtf_data, kOXTStringEncodingNative, false, &t_rtf_string))
        return NULL;
    
    // Turn the RTF into paragraphs
    OXTParagraph *t_paragraphs = OXTTemplatesGetField()->rtftoparagraphs(*t_rtf_string);
    if (t_paragraphs == NULL)
        return NULL;
    
    // Then, turn these paragraphs into a styled text object
    OXTStyledText t_styled_text;
    t_styled_text.setparent(OXTTemplatesGetField() -> getparent());
    t_styled_text.setparagraphs(t_paragraphs);
    
    // Finally, serialise the styled text
    OXTDataRef t_pickled_text = NULL;
    OXTObject::pickle(&t_styled_text, 0, t_pickled_text);
    
    return t_pickled_text;
}

OXTDataRef OXTClipboard::ConvertHTMLToStyledText(OXTStringRef p_html_string, bool p_is_decoded)
{
    // Turn the HTML into paragraphs
    OXTParagraph *t_paragraphs = OXTTemplatesGetField()->importhtmltext(p_html_string, p_is_decoded);
    if (t_paragraphs == NULL)
        return NULL;
    
    // Then, turn these paragraphs into a styled text object
    OXTStyledText t_styled_text;
    t_styled_text.setparent(OXTTemplatesGetField() -> getparent());
    t_styled_text.setparagraphs(t_paragraphs);
    
    // Finally, serialise the styled text
    OXTDataRef t_pickled_text = NULL;
    OXTObject::pickle(&t_styled_text, 0, t_pickled_text);
    
    return t_pickled_text;
}

OXTArrayRef OXTClipboard::ConvertStyledTextToStyledTextArray(OXTDataRef p_pickled_text)
{
    // Turn the pickled text into a StyledText object
    OXTAutoPointer<OXTObject> t_object =
        OXTObject::unpickle(p_pickled_text, OXTTemplatesGetField() -> getstack());
    if (!t_object)
        return NULL;
    
    // Grab the paragraphs from the object and turn them into a text styles
    // array.
    OXTParagraph* t_paragraphs;
    OXTAutoArrayRef t_style_array;
    t_paragraphs = (static_cast<OXTStyledText*>(t_object.Get()))->getparagraphs();
    if (t_paragraphs != NULL)
        OXTTemplatesGetField()->exportasstyledtext(t_paragraphs, 0, INT32_MAX, false, false, &t_style_array);
    
    // If generating the array failed, return NULL
    if (*t_style_array == NULL)
        return NULL;
    
    // Return the styled text array
    return t_style_array.Take();
}

OXTDataRef OXTClipboard::ConvertStyledTextArrayToStyledText(OXTArrayRef p_styles)
{
    // Convert the styles array to paragraphs
    OXTParagraph *t_paragraphs;
    if (!OXTTemplatesGetField() -> styledtexttoparagraphs(p_styles, t_paragraphs) || t_paragraphs == NULL)
        return NULL;
    
    // Create a new styled text object and give it these paragraphs
    OXTStyledText t_styled_text;
    t_styled_text . setparent(OXTDefaultStackGet());
    t_styled_text . setparagraphs(t_paragraphs);
    
    // Serialise the styled text
    OXTDataRef t_pickled_text = NULL;
    OXTObject::pickle(&t_styled_text, 0, t_pickled_text);
 
    return t_pickled_text;
}

OXTDataRef OXTClipboard::ConvertTextToStyledText(OXTStringRef p_text)
{
    // Convert the plain text to a series of paragraph structures
    OXTParagraph *t_paragraphs;
    t_paragraphs = OXTTemplatesGetField() -> texttoparagraphs(p_text);
    if (t_paragraphs == NULL)
        return NULL;
    
    // Create a StyledText object and give it the paragraphs
    OXTStyledText t_styled_text;
    t_styled_text . setparagraphs(t_paragraphs);
    
    // Serialise the styled text
    OXTDataRef t_serialised = NULL;
    OXTObject::pickle(&t_styled_text, 0, t_serialised);
    
    return t_serialised;
}

bool OXTClipboard::CopyAsEncodedText(const OXTRawClipboardItem* p_item, OXTRawClipboardKnownType p_type, OXTStringEncoding p_encoding, OXTStringRef& r_text) const
{
    AutoLock t_lock(this);
    
    // Find the representation for this type
    const OXTRawClipboardItemRep* t_rep = p_item->FetchRepresentationByType(m_clipboard->GetKnownTypeString(p_type));
    if (t_rep == NULL)
        return false;
    
    // Get the data for this representation and decode it
    OXTAutoDataRef t_encoded;
    t_encoded.Give(t_rep->CopyData());

	// IM-2016-11-21: [[ Bug 18652 ]] Check for null return from CopyData()
	if (!t_encoded.IsSet())
		return NothingToCopy();
    
    OXTAutoStringRef t_string;
    if (!OXTStringDecode(*t_encoded, p_encoding, false, &t_string))
        return NothingToCopy();
    
    return OXTOrTellScript(OXTStringNormalizeLineEndings(*t_string, 
                                        kOXTStringLineEndingStyleLF, 
                                        kOXTStringLineEndingOptionNormalizePSToLineEnding |
                                        kOXTStringLineEndingOptionNormalizeLSToVT, 
                                        r_text, 
                                        nullptr));
}

bool OXTClipboard::CopyAsData(OXTRawClipboardKnownType p_type, OXTDataRef& r_data) const
{
    AutoLock t_lock(this);
    
    // Find the representation for this type
    OXTAutoRefcounted<const OXTRawClipboardItem> t_item = GetItem();
    if (t_item == NULL)
        return false;
    
    // Find the representation for this type
    const OXTRawClipboardItemRep* t_rep = t_item->FetchRepresentationByType(m_clipboard->GetKnownTypeString(p_type));
    if (t_rep == NULL)
        return false;
    
    // Finally, get the data for this representation
    OXTDataRef t_data = t_rep->CopyData();
    if (t_data == NULL)
        return NothingToCopy();
    
    r_data = t_data;
    return true;
}

OXTClipboard* OXTClipboard::Create(OXTRawClipboard* p_clipboard, bool p_is_dragboard)
{
    return new (nothrow) OXTClipboard(p_clipboard, p_is_dragboard);
}

void OXTClipboard::OpenSystemClipboards()
{
    OXTClipboard *t_clipboard = Create(OXTRawClipboard::CreateSystemClipboard());
    OXTClipboard *t_selection = Create(OXTRawClipboard::CreateSystemSelectionClipboard());
    OXTClipboard *t_dragboard = Create(OXTRawClipboard::CreateSystemDragboard(), true);
    SetSystemClipboards(t_clipboard, t_selection, t_dragboard);
    
    // Drag boards are created in a locked state
    t_dragboard->Lock(true);
    t_dragboard->Clear();
}

void OXTClipboard::FlushSystemClipboards()
{
    GetSystemClipboard()->FlushData();
    GetSystemSelectionClipboard()->FlushData();
    GetSystemDragboard()->FlushData();
}

void OXTClipboard::CloseSystemClipboards()
{
    GetSystemClipboard()->Release();
    GetSystemSelectionClipboard()->Release();
    GetSystemDragboard()->Release();
    InitializeSystemClipboards();
}

OXTStringEncoding OXTClipboard::GuessHTMLEncoding(OXTDataRef p_html_data)
{
	// All of our platforms (seem to) use UTF-8 as the text encoding for HTML
	// data transferred via the clipboard. Windows guarantees this; for Mac and
	// Linux the situation is unclear (but various places in the engine seem to
	// assume this anyway).
	//
	// If it turns out that non-UTF-8 HTML gets passed via the clipboard, this
	// function should be updated to detect it if possible.

	return kOXTStringEncodingUTF8;
}

