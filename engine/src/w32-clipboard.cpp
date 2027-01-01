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


#include "w32-clipboard.h"
#include "clipboardformats.h"
#include "osspec.h"

#include "globdefs.h"
#include "filedefs.h"
#include "imagebitmap.h"
#include "image.h"

#include <ObjIdl.h>
#include <ShlObj.h>

// Mapping from OXTRawClipboardKnownType values to clipboard formats (as atoms 
// and strings). This table will be modifed as clipboard formats are registered.
OXTWin32RawClipboardCommon::format_mapping OXTWin32RawClipboardCommon::s_formats[] =
{
	{ 0, NULL },										// UTF-8 text
	{ CF_UNICODETEXT, "CF_UNICODETEXT" },				// UTF-16 text
	{ 0, NULL },										// ISO-8859-1 text
	{ 0, NULL },										// MacRoman text
	{ CF_TEXT, "CF_TEXT" },								// Codepage 1252 text

	{ 0, "Rich Text Format" },							// Rich Text
	{ 0, "HTML Format" },								// HTML

	{ 0, "PNG" },										// PNG image
	{ 0, "GIF" },										// GIF image
	{ 0, "JFIF" },										// JPEG image
	{ 6, "CF_TIFF" },									// TIFF image
	{ CF_METAFILEPICT, "CF_METAFILEPICT" },				// Windows Metafile image
	{ CF_ENHMETAFILE, "CF_ENHMETAFILE" },				// Windows Enhanced Metafile image
	{ CF_DIB, "CF_DIB" },								// Windows bitmap image
	{ CF_DIBV5, "CF_DIBV5" },							// Windows bitmap image (V5)

	{ 0, "com.runrev.revolution.objects/1" },			// LiveCode objects
	{ 0, "com.runrev.revolution.text/styled/1" },		// LiveCode styled text

	{ 0, NULL },										// File path
	{ CF_HDROP, "CF_HDROP" },							// File path list
	{ 0, NULL },										// URL
	{ 0, NULL },										// URL list

	// Other built-in clipboard formats. We don't handle them but they also
	// don't have a string returned from GetClipboardFormatString so we have to
	// perform the mapping ourselves if we don't want a numeric type string.

	{ 2, "CF_BITMAP" },									// Handle (HBITMAP)
	{ 5, "CF_DIF" },									// Data Interchange Format
	{ 0x82, "CF_DSPBITMAP" },							// Display bitmap for a private format
	{ 0x8E, "CF_DSPENHMETAFILE" },						// Display EMF for a private format
	{ 0x83, "CF_DSPMETAFILEPICT" },						// Display WMF for a private format
	{ 0x81, "CF_DSPTEXT" },								// Display text for a private format
	{ 16, "CF_LOCALE" },								// Locale for the text data
	{ 7, "CF_OEMTEXT" },								// Text in the OEM encoding
	{ 0x80, "CF_OWNERDISPLAY" },						// Owner-drawn content
	{ 9, "CF_PALETTE" },								// Handle to a colour palette
	{ 10, "CF_PENDATA" },								// Windows 3.1 (!) pen input data
	{ 11, "CF_RIFF" },									// RIFF-encoded audio
	{ 4, "CF_SYLK" },									// Microsoft Symbolic Link format
	{ 12, "CF_WAVE" },									// PCM audio
};

#define kFormatMappingTableLength (sizeof(OXTWin32RawClipboardCommon::s_formats) / sizeof(OXTWin32RawClipboardCommon::s_formats[0]))


// Answers what other programs send to this thread, for so many milliseconds
static void OXTWin32AnswerSentMessages(DWORD p_milliseconds)
{
	DWORD t_start = GetTickCount();
	for (DWORD t_gone = 0; t_gone < p_milliseconds; t_gone = GetTickCount() - t_start)
	{
		if (MsgWaitForMultipleObjects(0, NULL, FALSE, p_milliseconds - t_gone, QS_SENDMESSAGE) != WAIT_OBJECT_0)
			break;

		// They are answered inside of this. No other message is looked at.
		MSG t_message;
		PeekMessageW(&t_message, NULL, 0, 0, PM_NOREMOVE | PM_QS_SENDMESSAGE);
	}
}

// Does what needs the clipboard, for up to a second as long as another program
// has it open. Many a program reads it as soon as something is copied, and so does
// Windows for its history of the clipboard; most are done in some milliseconds.
//
// OXT-Beyond: it was tried once, so that "copy" and "paste" did nothing now and
// then. What is sent here is answered meanwhile: the other program may be waiting
// for something that was copied here.
template <typename Function>
static HRESULT OXTWin32WithClipboard(Function p_function)
{
	static const DWORD kDelays[] = { 5, 10, 20, 40, 80, 100, 100, 100, 100, 100, 100, 100 };

	HRESULT t_result = p_function();
	for (uindex_t i = 0; t_result == CLIPBRD_E_CANT_OPEN && i < sizeof(kDelays) / sizeof(kDelays[0]); i++)
	{
		OXTWin32AnswerSentMessages(kDelays[i]);
		t_result = p_function();
	}

	return t_result;
}


OXTRawClipboard* OXTRawClipboard::CreateSystemClipboard()
{
	return new OXTWin32RawClipboard;
}

OXTRawClipboard* OXTRawClipboard::CreateSystemSelectionClipboard()
{
	return new OXTWin32RawClipboardNull;
}

OXTRawClipboard* OXTRawClipboard::CreateSystemDragboard()
{
	return new OXTWin32RawClipboardNull;
}


OXTWin32RawClipboardCommon::OXTWin32RawClipboardCommon() :
  OXTRawClipboard(),
  m_item(NULL),
  m_dirty(false),
  m_external_data(false)
{
	;
}

OXTWin32RawClipboardCommon::~OXTWin32RawClipboardCommon()
{
	// Ensure all resources are freed
	Clear();
}


OXTWin32RawClipboard::OXTWin32RawClipboard() :
  OXTWin32RawClipboardCommon()
{
	;
}

OXTWin32RawClipboardNull::OXTWin32RawClipboardNull() :
  OXTWin32RawClipboardCommon()
{
	;
}

uindex_t OXTWin32RawClipboardCommon::GetItemCount() const
{
	// The Windows clipboard can only hold a single item
	return m_item == NULL ? 0 : 1;
}

const OXTWin32RawClipboardItem* OXTWin32RawClipboardCommon::GetItemAtIndex(uindex_t p_index) const
{
	// Only a single item is supported
	if (p_index > 0 || m_item == NULL)
		return NULL;
	m_item->Retain();
	return m_item;
}

OXTWin32RawClipboardItem* OXTWin32RawClipboardCommon::GetItemAtIndex(uindex_t p_index)
{
	// Only a single item is supported
	if (p_index > 0 || m_item == NULL)
		return NULL;
	m_item->Retain();
	return m_item;
}

void OXTWin32RawClipboardCommon::Clear()
{
	// Discard any data we currently have stored
	m_dirty = true;
	m_external_data = false;
	if (m_item)
		m_item->Release();
	m_item = NULL;
}

bool OXTWin32RawClipboardCommon::IsExternalData() const
{
	return m_external_data;
}

OXTWin32RawClipboardItem* OXTWin32RawClipboardCommon::CreateNewItem()
{
	// Fail if there is an existing item on the clipboard
	if (m_item != NULL)
		return NULL;

	// Create a new data item
	m_item = new (nothrow) OXTWin32RawClipboardItem(this);
	if (m_item == NULL)
		return NULL;
	m_item->Retain();
	
	return m_item;
}

bool OXTWin32RawClipboardCommon::AddItem(OXTRawClipboardItem* p_item)
{
	// Fail if this is not the single item belonging to this clipboard
	if (m_item != p_item)
		return false;

	// Item was already added at creation time
	m_dirty = true;
	return true;
}

uindex_t OXTWin32RawClipboardCommon::GetMaximumItemCount() const
{
	// Only a single item is supported
	return 1;
}

OXTStringRef OXTWin32RawClipboardCommon::GetKnownTypeString(OXTRawClipboardKnownType p_type) const
{	
	// Index into the mapping table
	if (p_type > kOXTRawClipboardKnownTypeLast)
		return NULL;
	if (s_formats[p_type].string != NULL)
		return OXTSTR(s_formats[p_type].string);

	return NULL;
}

OXTDataRef OXTWin32RawClipboardCommon::EncodeFileListForTransfer(OXTStringRef p_list) const
{
	OXTDataRef t_drop_files = NULL;
	return OXTClipboardFilesToDropFiles(p_list, t_drop_files) ? t_drop_files : NULL;
}

OXTStringRef OXTWin32RawClipboardCommon::DecodeTransferredFileList(OXTDataRef p_data) const
{
	OXTAutoStringRef t_native_files;
	OXTAutoArrayRef t_native_paths;
	OXTAutoListRef t_files;
	if (!OXTClipboardFilesFromDropFiles(p_data, &t_native_files)
		|| !OXTStringSplit(*t_native_files, OXTSTR("\n"), NULL, kOXTStringOptionCompareExact, &t_native_paths)
		|| !OXTListCreateMutable('\n', &t_files))
		return NULL;

	// Scripts have paths with slashes
	for (uindex_t i = 1; i <= OXTArrayGetCount(*t_native_paths); i++)
	{
		OXTValueRef t_native_path;
		OXTAutoStringRef t_path;
		if (!OXTArrayFetchValueAtIndex(*t_native_paths, i, t_native_path)
			|| !OXTS_pathfromnative((OXTStringRef)t_native_path, &t_path)
			|| !OXTListAppend(*t_files, *t_path))
			return NULL;
	}

	OXTStringRef t_result = NULL;
	return OXTListCopyAsString(*t_files, t_result) ? t_result : NULL;
}

OXTDataRef OXTWin32RawClipboardCommon::EncodeHTMLFragmentForTransfer(OXTDataRef p_html) const
{
	OXTDataRef t_data = NULL;
	return OXTClipboardHTMLToWindows(p_html, t_data) ? t_data : NULL;
}

OXTDataRef OXTWin32RawClipboardCommon::DecodeTransferredHTML(OXTDataRef p_data) const
{
	// (With what is around the part that was copied: the legacy clipboard
	// round-trips through a field object, which removes it, and it is retained
	// for the fullClipboardData)
	OXTDataRef t_html = NULL;
	return OXTClipboardHTMLFromWindows(p_data, t_html) ? t_html : NULL;
}

OXTDataRef OXTWin32RawClipboardCommon::EncodeBMPForTransfer(OXTDataRef p_bmp) const
{
	OXTDataRef t_bitmap = NULL;
	return OXTClipboardBitmapFromBMP(p_bmp, t_bitmap) ? t_bitmap : NULL;
}

OXTDataRef OXTWin32RawClipboardCommon::DecodeTransferredBMP(OXTDataRef p_bmp) const
{
	OXTDataRef t_bmp = NULL;
	return OXTClipboardBitmapToBMP(p_bmp, t_bmp) ? t_bmp : NULL;
}

void OXTWin32RawClipboardCommon::SetDirty()
{
	m_dirty = true;
}

bool OXTWin32RawClipboardCommon::SetToIDataObject(IDataObject* p_object)
{
	// Do nothing if this is our own object
	if (m_item && p_object == m_item->GetIDataObject())
		return true;

	// Also do nothing if this is a request to clear a non-external object
	if (!m_external_data && p_object == NULL)
		return true;
	
	// Clear the clipboard
	Clear();

	// Without an object there is nothing on it
	if (p_object == NULL)
		return true;

	// Create a wrapper for this object
	m_external_data = true;
	m_item = new (nothrow) OXTWin32RawClipboardItem(this, p_object);
	return m_item != NULL;
}

UINT OXTWin32RawClipboardCommon::CopyAtomForType(OXTStringRef p_type)
{
	// Check for a valid type
	if (p_type == NULL || OXTStringIsEmpty(p_type))
		return 0;

	// Search the known-types table for a match
	for (uindex_t i = 0; i < kFormatMappingTableLength; i++)
	{
		// Does it match the type in this slot of the table?
		if (s_formats[i].string != NULL && OXTStringIsEqualToCString(p_type, s_formats[i].string, kOXTStringOptionCompareCaseless))
		{
			// Is there an atom assigned for this type?
			if (s_formats[i].atom == 0)
			{
				// No atom has been assigned yet; do that now
				OXTAutoStringRefAsWString t_type;
				if (!t_type.Lock(p_type))
					return 0;

				// If this fails, it returns 0 (our invalid-atom constant)
				UINT t_atom = RegisterClipboardFormatW(*t_type);
				s_formats[i].atom = t_atom;
			}

			// Return the atom
			return s_formats[i].atom;
		}
	}

	// Register a new atom for this type
	OXTAutoStringRefAsWString t_type;
	if (!t_type.Lock(p_type))
		return 0;

	// If this fails, it returns 0 (our invalid-atom constant)
	UINT t_atom = RegisterClipboardFormatW(*t_type);
	return t_atom;
}

OXTStringRef OXTWin32RawClipboardCommon::CopyTypeForAtom(UINT p_atom)
{
	// Reject an atom of type CF_NULL
	if (p_atom == 0)
		return NULL;

	// Search the known-types table for a match
	for (uindex_t i = 0; i < kFormatMappingTableLength; i++)
	{
		// Does it match the atom in this slot of the table?
		if (p_atom == s_formats[i].atom)
			return OXTSTR(s_formats[i].string);
	}

	// No match. Ask the system for the type's string. This needs to
	// be done in a loop as the length of the name is unknown.
	bool t_done = false;
	uindex_t t_length = 0;
	OXTAutoArray<WCHAR> t_chars;
	if (!t_chars.Extend(256))
		return NULL;
	while (!t_done)
	{
		// This function returns 0 on error or the number of characters copied
		// on success. If the number of characters equals the length of the
		// buffer, we have to assume that the name got truncated.
		int t_result = GetClipboardFormatNameW(p_atom, t_chars.Ptr(), t_chars.Size());
		if (t_result <= 0)
			break;
		if (uindex_t(t_result) < t_chars.Size())
		{
			t_done = true;
			t_length = t_result;
			break;
		}
		
		// Try to expand the buffer
		if (!t_chars.Extend(2 * t_chars.Size()))
			return NULL;
	}

	// Turn the result into a StringRef. If we failed to get a string, just
	// convert the number into a string.
	OXTAutoStringRef t_type;
	if (t_done)
	{
		// Convert the UTF-16 codeunits into a StringRef
		if (!OXTStringCreateWithBytes((const byte_t*)t_chars.Ptr(), t_length*2, kOXTStringEncodingUTF16, false, &t_type))
			return NULL;
	}
	else
	{
		// Format the number into a string
		if (!OXTStringFormat(&t_type, "%u", p_atom))
			return NULL;
	}

	// Done
	return OXTValueRetain(*t_type);
}


bool OXTWin32RawClipboard::IsOwned() const
{
	// Get the IDataObject that we are placing onto the clipboard
	IDataObject* t_data_object = NULL;
	if (m_item != NULL)
		t_data_object = m_item->GetIDataObject();

	// Check if our data object is the current clipboard data object
	if (t_data_object == NULL)
		return true;
	return S_OK == OleIsCurrentClipboard(t_data_object);
}


bool OXTWin32RawClipboard::PushUpdates()
{
	// Do nothing if there are no changes to push
	if (!m_dirty)
		return true;

	// Get the IDataObject that we are placing onto the clipboard. An item of ours
	// has one here even if it holds nothing (what is private to this engine is not
	// in it): it tells later whether another program has copied something since.
	IDataObject* t_data_object = NULL;
	if (m_item != NULL)
		t_data_object = m_external_data ? m_item->GetIDataObject() : m_item->GetDataObject();

	// Push the item onto the clipboard. If it is NULL, the clipboard will be
	// cleared (which is what we want).
	HRESULT t_result = OXTWin32WithClipboard([&]() { return OleSetClipboard(t_data_object); });

	// Clipboard is now clean
	if (t_result == S_OK)
	{
		m_dirty = false;
	}

	return (t_result == S_OK);
}

bool OXTWin32RawClipboard::PullUpdates()
{
	// If we're still the owner of the clipboard, do nothing
	if (m_item != NULL && IsOwned())
		return true;

	// Release the current clipboard contents
	if (m_item)
		m_item->Release();
	m_item = NULL;
	m_external_data = false;

	// What has been changed here since is gone with them
	m_dirty = false;

	// Fetch the current clipboard IDataObject
	IDataObject* t_contents = NULL;
	HRESULT t_result = OXTWin32WithClipboard([&]() { return OleGetClipboard(&t_contents); });
	if (t_result != S_OK)
		return false;

	// Create a new item to wrap this data object
	m_external_data = true;
	m_item = new (nothrow) OXTWin32RawClipboardItem(this, t_contents);

	if (t_contents != NULL)
		t_contents->Release();

	return (m_item != NULL);
}

bool OXTWin32RawClipboard::FlushData()
{
	// Flush the clipboard
	return OXTWin32WithClipboard([]() { return OleFlushClipboard(); }) == S_OK;
}

bool OXTWin32RawClipboardNull::IsOwned() const
{
	// This clipboard is non-functional
	return false;
}

bool OXTWin32RawClipboardNull::PullUpdates()
{
	// This clipboard is non-functional
	return true;
}

bool OXTWin32RawClipboardNull::PushUpdates()
{
	// This clipboard is non-functional
	return true;
}

bool OXTWin32RawClipboardNull::FlushData()
{
	// This clipboard is non-functional
	return true;
}

OXTWin32RawClipboardItem::OXTWin32RawClipboardItem(OXTWin32RawClipboardCommon* p_clipboard, IDataObject* p_object) :
  OXTRawClipboardItem(),
  m_clipboard(p_clipboard),
  m_object_is_external(true),
  m_object(p_object),
  m_reps(),
  m_listed(false)
{
	if (m_object != nil)
		m_object->AddRef();
}

OXTWin32RawClipboardItem::OXTWin32RawClipboardItem(OXTWin32RawClipboardCommon* p_clipboard) :
	OXTRawClipboardItem(),
	m_clipboard(p_clipboard),
	m_object_is_external(false),
	m_object(nullptr),
	m_reps(),
	m_listed(false)
{
}

OXTWin32RawClipboardItem::~OXTWin32RawClipboardItem()
{
	// Release the object
	if (m_object)
		m_object->Release();
	
	// Delete all of the cached representations
	for (uindex_t i = 0; i < m_reps.Size(); i++)
		delete m_reps[i];
}


uindex_t OXTWin32RawClipboardItem::GetRepresentationCount() const
{
	// Ensure all representations have been fetched
	GenerateRepresentations();

	return m_reps.Size();
}

const OXTWin32RawClipboardItemRep* OXTWin32RawClipboardItem::FetchRepresentationAtIndex(uindex_t p_index) const
{
	// Ensure all representations have been fetched and cached
	GenerateRepresentations();
	
	// Is the index valid?
	if (p_index >= GetRepresentationCount())
		return NULL;

	// All representations are created up front
	return m_reps[p_index];
}

bool OXTWin32RawClipboardItem::AddRepresentation(OXTStringRef p_type, OXTDataRef p_bytes)
{
	// Get the data object for this item. This will fail if the object is from
	// an external source.
	OXTWin32DataObject* t_object = GetDataObject();
	if (t_object == NULL)
		return false;

	// Mark the clipboard as dirty
	m_clipboard->SetDirty();

	// Look for an existing representation with this type
	OXTWin32RawClipboardItemRep* t_rep = NULL;
	for (uindex_t i = 0; i < GetRepresentationCount(); i++)
	{
        OXTAutoStringRef t_type;
        t_type.Give(m_reps[i]->CopyTypeString());
		if (t_type.IsSet() &&
            OXTStringIsEqualTo(*t_type, p_type, kOXTStringOptionCompareCaseless))
		{
			// This is the rep we're looking for. Update it.
			t_rep = m_reps[i];
			t_rep->m_bytes.Reset(p_bytes);
			break;
		}
	}

	// If there wasn't an existing representation, create one now
	if (t_rep == NULL)
	{
		// Allocate a new representation object.
		t_rep = new (nothrow) OXTWin32RawClipboardItemRep(this, p_type, p_bytes);
		if (t_rep == NULL)
			return false;

		// Extend the representation array to hold this new representation
		if (!m_reps.Push(t_rep))
		{
			delete t_rep;
			return false;
		}
	}

	// Ensure that the IDataObject is up-to-date too
	if (!t_object->AddRepresentation(p_type, p_bytes))
		return false;

	// If we are adding CF_TEXT, we should also set CF_LOCALE to specify that
	// we are using the Codepage 1252 text encoding (this is done by setting
	// a locale that uses this encoding; 1033 is en-US).
	if (OXTWin32RawClipboardCommon::CopyAtomForType(p_type) == CF_TEXT)
	{
		// If CF_LOCALE has already been set, let it take priority
		if (!HasRepresentation(OXTSTR("CF_LOCALE")))
		{
			uint32_t t_locale = 1033;
			OXTAutoDataRef t_locale_bytes;
			if (!OXTDataCreateWithBytes((const byte_t*)&t_locale, 4, &t_locale_bytes))
				return false;
			if (!AddRepresentation(OXTSTR("CF_LOCALE"), *t_locale_bytes))
				return false;
		}
	}

	// If we are using CF_HDROP, we need to set another property to specify
	// that the file paths are to be copied rather than moved or linked.
	if (OXTWin32RawClipboardCommon::CopyAtomForType(p_type) == CF_HDROP)
	{
		// If "Preferred DropEffect" has already been set, let it take priority
		if (!HasRepresentation(OXTSTR("Preferred DropEffect")))
		{
			DWORD t_effect = DROPEFFECT_COPY;
			OXTAutoDataRef t_effect_bytes;
			if (!OXTDataCreateWithBytes((const byte_t*)&t_effect, sizeof(DWORD), &t_effect_bytes))
				return false;
			if (!AddRepresentation(OXTSTR("Preferred DropEffect"), *t_effect_bytes))
				return false;
		}
	}

    // If we are adding a PNG, JPG or GIF image, then make sure we add a DIB
    // too. Windows automatically synthesizes DIB from DIBV5.
    UINT t_atom = OXTWin32RawClipboardCommon::CopyAtomForType(p_type);
    if (t_atom == OXTWin32RawClipboardCommon::CopyAtomForType(OXTSTR("PNG")) ||
        t_atom == OXTWin32RawClipboardCommon::CopyAtomForType(OXTSTR("GIF")) ||
        t_atom == OXTWin32RawClipboardCommon::CopyAtomForType(OXTSTR("JFIF")))
    {
        OXTBitmapFrame *t_frames = nullptr;
        uindex_t t_frame_count = 0;
        if (!OXTImageDecode(OXTDataGetBytePtr(p_bytes), OXTDataGetLength(p_bytes), t_frames, t_frame_count))
            return false;

        OXTAutoDataRef t_bitmap;
        bool t_success = t_frame_count > 0 && OXTClipboardBitmapFromImage(t_frames[0].image, &t_bitmap);
        OXTImageFreeFrames(t_frames, t_frame_count);

        if (!t_success || !AddRepresentation(OXTSTR("CF_DIBV5"), *t_bitmap))
            return false;
    }

    return true;
}

bool OXTWin32RawClipboardItem::AddRepresentation(OXTStringRef p_type, render_callback_t p_render, void* p_context)
{
	return false;
}

IDataObject* OXTWin32RawClipboardItem::GetIDataObject() const
{
	return m_object;
}

OXTWin32DataObject* OXTWin32RawClipboardItem::GetDataObject()
{
	// Only possible if the data object belongs to LiveCode
	if (m_object_is_external)
		return NULL;

	// If the data object doesn't exist yet, create it now
	if (m_object == NULL)
		m_object = new (nothrow) OXTWin32DataObject;

	return static_cast<OXTWin32DataObject*> (m_object);
}

void OXTWin32RawClipboardItem::GenerateRepresentations() const
{
	// This method is only necessary for externally-supplied data
	if (!m_object_is_external)
		return;

	// Do nothing if this has already been done
	if (m_listed)
		return;
	m_listed = true;

	// Request an enumerator for the data object. If there is none, the object is
	// taken to hold nothing.
	IEnumFORMATETC* t_enum = NULL;
	if (m_object->EnumFormatEtc(DATADIR_GET, &t_enum) != S_OK || t_enum == NULL)
		return;

	FORMATETC t_format;
	while (t_enum->Next(1, &t_format, NULL) == S_OK)
	{
		// Create a new representation object
		OXTWin32RawClipboardItemRep* t_rep =
			new (nothrow) OXTWin32RawClipboardItemRep(const_cast<OXTWin32RawClipboardItem*> (this), t_format);
		if (t_rep == NULL)
			break;

		// Extend the representation array
		if (!m_reps.Push(t_rep))
		{
			delete t_rep;
			break;
		}
	}

	// Release the enumerator object
	t_enum->Release();
}


OXTWin32RawClipboardItemRep::OXTWin32RawClipboardItemRep(OXTWin32RawClipboardItem* p_parent, const FORMATETC& p_format) :
  OXTRawClipboardItemRep(),
  m_item(p_parent),
  m_format(p_format),
  m_type(),
  m_bytes()
{
	;
}

OXTWin32RawClipboardItemRep::OXTWin32RawClipboardItemRep(OXTWin32RawClipboardItem* p_parent, OXTStringRef p_type, OXTDataRef p_bytes) :
  OXTRawClipboardItemRep(),
  m_item(p_parent),
  m_format(),
  m_type(),
  m_bytes()
{
	// Clear the format structure
	memset(&m_format, 0, sizeof(m_format));
	
	// Retain a reference to the type and data
	m_type = p_type;
	m_bytes = p_bytes;
}

OXTWin32RawClipboardItemRep::~OXTWin32RawClipboardItemRep()
{
	;
}


OXTStringRef OXTWin32RawClipboardItemRep::CopyTypeString() const
{
	// If we already have a type string, just return it
	if (*m_type != NULL)
		return OXTValueRetain(*m_type);

	// Otherwise, examine the FORMATETC to generate the type string
	return OXTWin32RawClipboardCommon::CopyTypeForAtom(m_format.cfFormat);
}

// The bytes of a block of memory
static bool OXTWin32CopyMemory(HGLOBAL p_handle, OXTDataRef& r_data)
{
	void* t_memory = GlobalLock(p_handle);
	if (t_memory == NULL)
		return false;

	bool t_success = OXTDataCreateWithBytes((const byte_t*)t_memory, GlobalSize(p_handle), r_data);
	GlobalUnlock(p_handle);
	return t_success;
}

// All that is in a stream
static bool OXTWin32CopyStream(IStream* p_stream, OXTDataRef& r_data)
{
	// It may have been read before. One that can't go back is read from where it is.
	LARGE_INTEGER t_start = { 0 };
	p_stream->Seek(t_start, STREAM_SEEK_SET, NULL);

	// How much there is; not every stream knows. (One byte more, so that its end
	// is found without room for twice as much.)
	STATSTG t_about = { 0 };
	uindex_t t_room = 65536;
	if (p_stream->Stat(&t_about, STATFLAG_NONAME) == S_OK && t_about.cbSize.QuadPart > 0)
	{
		if (t_about.cbSize.QuadPart >= UINDEX_MAX)
			return false;
		t_room = uindex_t(t_about.cbSize.QuadPart) + 1;
	}

	// A stream may give less than it is asked for, and still have more. Only when
	// it gives nothing is it at its end.
	OXTAutoByteArray t_bytes;
	uindex_t t_length = 0;
	for (;;)
	{
		if (t_length == t_bytes.ByteCount())
		{
			if (t_length > UINDEX_MAX - t_room || !t_bytes.Resize(t_length + t_room))
				return false;
			t_room = t_bytes.ByteCount() <= UINDEX_MAX / 2 ? t_bytes.ByteCount() : 65536;
		}

		ULONG t_read = 0;
		if (FAILED(p_stream->Read(t_bytes.Bytes() + t_length, t_bytes.ByteCount() - t_length, &t_read)))
			return false;
		if (t_read == 0)
			break;
		t_length += t_read;
	}

	t_bytes.Shrink(t_length);
	return t_bytes.CreateDataAndRelease(r_data);
}

// A text is ended by a NUL there, which GetData adds to what is copied here
static bool OXTWin32RemoveEndOfText(OXTDataRef p_text, uindex_t p_size, OXTDataRef& r_text)
{
	uindex_t t_length = OXTDataGetLength(p_text);
	if (t_length < p_size)
		return OXTDataCopy(p_text, r_text);

	for (uindex_t i = t_length - p_size; i < t_length; i++)
		if (OXTDataGetByteAtIndex(p_text, i) != 0)
			return OXTDataCopy(p_text, r_text);

	return OXTDataCopyRange(p_text, OXTRangeMake(0, t_length - p_size), r_text);
}

OXTDataRef OXTWin32RawClipboardItemRep::CopyData() const
{
	// If we've already fetched the data, just return it
	if (*m_bytes != NULL)
		return OXTValueRetain(*m_bytes);

	// Otherwise, it will have to be fetched from the data object
	IDataObject* t_object = m_item->GetIDataObject();
	if (t_object == NULL)
		return NULL;

	// Fetch it. An index of -1 stands for all of it. LiveCode's engines, and ours
	// up to 0.2.9, say 0 there when they are asked what they have, and refuse that
	// when they are asked for it.
	FORMATETC t_format = m_format;
	STGMEDIUM t_medium = { 0 };
	HRESULT t_result = t_object->GetData(&t_format, &t_medium);
	if (t_result != S_OK && t_format.lindex == 0)
	{
		t_format.lindex = -1;
		t_result = t_object->GetData(&t_format, &t_medium);
	}
	if (t_result != S_OK)
		return NULL;

	// What kind of storage medium is being used? (The others, such as metafiles,
	// files and storages, are not supported.)
	OXTAutoDataRef t_data;
	bool t_success = false;
	if (t_medium.tymed == TYMED_HGLOBAL)
		t_success = OXTWin32CopyMemory(t_medium.hGlobal, &t_data);
	else if (t_medium.tymed == TYMED_ISTREAM)
		t_success = OXTWin32CopyStream(t_medium.pstm, &t_data);

	// Release the data associated with the storage medium
	ReleaseStgMedium(&t_medium);

	if (!t_success)
		return NULL;

	// Texts are probably NUL-terminated. Because we automatically add this on
	// the outgoing side, we should also remove it on the incoming side.
	if (m_format.cfFormat == CF_TEXT || m_format.cfFormat == CF_OEMTEXT)
		t_success = OXTWin32RemoveEndOfText(*t_data, 1, &m_bytes);
	else if (m_format.cfFormat == CF_UNICODETEXT)
		t_success = OXTWin32RemoveEndOfText(*t_data, 2, &m_bytes);
	else
		m_bytes = *t_data;

	return t_success ? OXTValueRetain(*m_bytes) : NULL;
}


// One more that has it: ReleaseStgMedium is what undoes this
static void OXTWin32RetainMedium(const STGMEDIUM& p_medium)
{
	if (p_medium.tymed == TYMED_ISTREAM)
		p_medium.pstm->AddRef();
	else if (p_medium.tymed == TYMED_ISTORAGE)
		p_medium.pstg->AddRef();
	if (p_medium.pUnkForRelease != NULL)
		p_medium.pUnkForRelease->AddRef();
}


OXTWin32DataObject::OXTWin32DataObject() :
  IDataObject(),
  OXTMixinRefcounted(),
  m_types(),
  m_bytes(),
  m_kept()
{
	;
}

OXTWin32DataObject::~OXTWin32DataObject()
{
	for (uindex_t i = 0; i < m_kept.Size(); i++)
		ReleaseStgMedium(&m_kept[i].medium);
}


bool OXTWin32DataObject::AddRepresentation(OXTStringRef p_type, OXTDataRef p_bytes)
{
	// Is this representation already present?
	for (uindex_t i = 0; i < m_types.Count(); i++)
	{
		if (OXTStringIsEqualTo(p_type, m_types[i], kOXTStringOptionCompareCaseless))
		{
			// Just update the data for this representation
			OXTValueAssign(m_bytes[i], p_bytes);
			return true;
		}
	}
	
	// Increase the size of the type and data arrays
	uindex_t t_index = m_types.Count();
	if (!m_types.Extend(t_index + 1) || !m_bytes.Extend(t_index + 1))
		return false;

	// Add the type and representation to the end of the array
	m_types[t_index] = OXTValueRetain(p_type);
	m_bytes[t_index] = OXTValueRetain(p_bytes);

	return true;
}

ULONG OXTWin32DataObject::AddRef()
{
	OXTMixinRefcounted::Retain();
	return 0;
}

ULONG OXTWin32DataObject::Release()
{
	// Forward to the OXTMixinRefcounted method
	OXTMixinRefcounted::Release();
	return 0;
}

HRESULT OXTWin32DataObject::QueryInterface(REFIID riid, void** ppvObject)
{
	// We support the IUnknown and IDataObject interfaces
	if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_IDataObject))
	{
		AddRef();
		*ppvObject = this;
		return S_OK;
	}

	// Interface not supported
	*ppvObject = NULL;
	return E_NOINTERFACE;
}

HRESULT OXTWin32DataObject::DAdvise(FORMATETC* pformatetc, DWORD advf, IAdviseSink* pAdvSink, DWORD* pdwConnection)
{
	// Not supported
	return OLE_E_ADVISENOTSUPPORTED;
}

HRESULT OXTWin32DataObject::DUnadvise(DWORD dwConnection)
{
	// Not supported
	return OLE_E_ADVISENOTSUPPORTED;
}

HRESULT OXTWin32DataObject::EnumDAdvise(IEnumSTATDATA** ppenumAdvise)
{
	// Not supported
	if (ppenumAdvise != NULL)
		*ppenumAdvise = NULL;
	return OLE_E_ADVISENOTSUPPORTED;
}

HRESULT OXTWin32DataObject::EnumFormatEtc(DWORD dwDirection, IEnumFORMATETC** ppenumFormatEtc)
{
	if (ppenumFormatEtc == NULL)
		return E_INVALIDARG;

	// Only the 'get' direction is supported
	if (dwDirection != DATADIR_GET)
	{
		*ppenumFormatEtc = NULL;
		return E_NOTIMPL;
	}

	// Create a new enumerator object
	*ppenumFormatEtc = new (nothrow) OXTWin32DataObjectFormatEnum(this, 0);
	return *ppenumFormatEtc != NULL ? S_OK : E_OUTOFMEMORY;
}

HRESULT OXTWin32DataObject::GetCanonicalFormatEtc(FORMATETC* pformatetcIn, FORMATETC* pformatetcOut)
{
	// We don't provide device-specific data renderings
	memcpy(pformatetcOut, pformatetcIn, sizeof(FORMATETC));
	pformatetcOut->ptd = NULL;
	return DATA_S_SAMEFORMATETC;
}

HRESULT OXTWin32DataObject::GetData(FORMATETC* pformatetcIn, STGMEDIUM* pmedium)
{
	// Find the data ref for this format, or what Windows keeps here
	OXTDataRef t_bytes;
	HRESULT t_result = FindDataForFormat(pformatetcIn, t_bytes);
	if (t_result != S_OK)
	{
		const Kept* t_kept = FindKept(pformatetcIn);
		return t_kept != NULL ? ShareKept(*t_kept, *pmedium) : t_result;
	}

	// Automatically add NUL-termination to text properties
	// (as required by the formats)
	UINT t_gmem_flags = GMEM_MOVEABLE;
	UINT t_extra_size = 0;
	if (pformatetcIn->cfFormat == CF_TEXT || pformatetcIn->cfFormat == CF_OEMTEXT)
	{
		t_gmem_flags |= GMEM_ZEROINIT;
		t_extra_size = 1;
	}
	else if (pformatetcIn->cfFormat == CF_UNICODETEXT)
	{
		t_gmem_flags |= GMEM_ZEROINIT;
		t_extra_size = 2;
	}

	// Allocate an HGLOBAL for this data
	HGLOBAL t_handle = GlobalAlloc(t_gmem_flags, OXTDataGetLength(t_bytes) + t_extra_size);
	if (t_handle == NULL)
		return E_OUTOFMEMORY;

	// Copy the data to the memory block
	void* t_buffer = GlobalLock(t_handle);
	if (t_buffer == NULL)
	{
		GlobalFree(t_handle);
		return E_OUTOFMEMORY;
	}
	memcpy(t_buffer, OXTDataGetBytePtr(t_bytes), OXTDataGetLength(t_bytes));
	GlobalUnlock(t_handle);

	// Fill in the output storage medium structure.
	memset(pmedium, 0, sizeof(STGMEDIUM));
	pmedium->tymed = TYMED_HGLOBAL;
	pmedium->hGlobal = t_handle;

	return S_OK;
}

HRESULT OXTWin32DataObject::GetDataHere(FORMATETC* pformatetcIn, STGMEDIUM* pmedium)
{
	// Not supported
	return DV_E_TYMED;
}

HRESULT OXTWin32DataObject::QueryGetData(FORMATETC* pformatetcIn)
{
	// Can we find some data for this format?
	OXTDataRef t_ignored;
	HRESULT t_result = FindDataForFormat(pformatetcIn, t_ignored);
	if (t_result != S_OK && FindKept(pformatetcIn) != NULL)
		return S_OK;
	return t_result;
}

HRESULT OXTWin32DataObject::SetData(FORMATETC* pformatetcIn, STGMEDIUM* pmedium, BOOL fRelease)
{
	if (pformatetcIn == NULL || pmedium == NULL)
		return E_INVALIDARG;

	Kept t_new;
	t_new.format = *pformatetcIn;
	t_new.format.ptd = NULL;
	t_new.format.tymed = pmedium->tymed;
	t_new.medium = *pmedium;

	// Without fRelease the medium stays the caller's
	if (!fRelease)
	{
		if (pmedium->pUnkForRelease == NULL && pmedium->tymed == TYMED_HGLOBAL)
		{
			t_new.medium.hGlobal = OleDuplicateData(pmedium->hGlobal, pformatetcIn->cfFormat, GMEM_MOVEABLE);
			if (t_new.medium.hGlobal == NULL)
				return E_OUTOFMEMORY;
		}
		else if (pmedium->pUnkForRelease == NULL && pmedium->tymed != TYMED_ISTREAM && pmedium->tymed != TYMED_ISTORAGE)
			return DV_E_TYMED;
		else
			OXTWin32RetainMedium(t_new.medium);
	}

	// There is one of each
	uindex_t t_index = 0;
	while (t_index < m_kept.Size()
		   && (m_kept[t_index].format.cfFormat != t_new.format.cfFormat
			   || m_kept[t_index].format.dwAspect != t_new.format.dwAspect
			   || m_kept[t_index].format.lindex != t_new.format.lindex))
		t_index++;
	if (t_index < m_kept.Size())
	{
		ReleaseStgMedium(&m_kept[t_index].medium);
		m_kept[t_index] = t_new;
	}
	else if (!m_kept.Push(t_new))
	{
		if (!fRelease)
			ReleaseStgMedium(&t_new.medium);
		return E_OUTOFMEMORY;
	}

	// What came from here holds on to this object, which would keep it for ever
	IUnknown* t_owner = m_kept[t_index].medium.pUnkForRelease;
	if (t_owner == static_cast<IDataObject*>(this))
	{
		m_kept[t_index].medium.pUnkForRelease = NULL;
		t_owner->Release();
	}

	return S_OK;
}

const OXTWin32DataObject::Kept* OXTWin32DataObject::FindKept(const FORMATETC* p_format) const
{
	if (p_format == NULL)
		return NULL;

	for (uindex_t i = 0; i < m_kept.Size(); i++)
		if (m_kept[i].format.cfFormat == p_format->cfFormat
			&& m_kept[i].format.dwAspect == p_format->dwAspect
			&& m_kept[i].format.lindex == p_format->lindex
			&& (m_kept[i].format.tymed & p_format->tymed) != 0)
			return &m_kept[i];

	return NULL;
}

HRESULT OXTWin32DataObject::ShareKept(const Kept& p_kept, STGMEDIUM& r_medium)
{
	// It stays here for as long as the other needs it: this object is what is
	// released when that is done. (A stream or storage counts by itself.)
	r_medium = p_kept.medium;
	if (r_medium.pUnkForRelease == NULL && r_medium.tymed != TYMED_ISTREAM && r_medium.tymed != TYMED_ISTORAGE)
		r_medium.pUnkForRelease = static_cast<IDataObject*>(this);
	OXTWin32RetainMedium(r_medium);
	return S_OK;
}

HRESULT OXTWin32DataObject::FindDataForFormat(FORMATETC* pformatetcIn, OXTDataRef& r_data)
{
	// Pointer checks
	if (pformatetcIn == NULL)
		return E_INVALIDARG;
	
	// We only support HGLOBALs as a method of passing data
	if (!(pformatetcIn->tymed & TYMED_HGLOBAL))
		return DV_E_TYMED;

	// Check the other format settings
	if (pformatetcIn->lindex != -1)
		return DV_E_LINDEX;

	// Turn the requested clipboard format into a type string
	OXTAutoStringRef t_type;
	t_type.Give(OXTWin32RawClipboardCommon::CopyTypeForAtom(pformatetcIn->cfFormat));
	if (*t_type == NULL)
		return DV_E_FORMATETC;

	// Do we have a representation with that type?
	OXTDataRef t_bytes = NULL;
	for (uindex_t i = 0; i < m_types.Count(); i++)
	{
		// Is this the type we're looking for?
		if (OXTStringIsEqualTo(m_types[i], *t_type, kOXTStringOptionCompareCaseless))
		{
			t_bytes = m_bytes[i];
			break;
		}
	}

	// If we didn't find a representation, the requested format is invalid
	if (t_bytes == NULL)
		return DV_E_FORMATETC;

	// Found it!
	r_data = t_bytes;
	return S_OK;
}


OXTWin32DataObjectFormatEnum::OXTWin32DataObjectFormatEnum(OXTWin32DataObject* p_object, uindex_t p_index) :
  OXTMixinRefcounted(),
  m_object(p_object),
  m_index(p_index)
{
	m_object->AddRef();
}

OXTWin32DataObjectFormatEnum::~OXTWin32DataObjectFormatEnum()
{
	m_object->Release();
}


ULONG OXTWin32DataObjectFormatEnum::AddRef()
{
	OXTMixinRefcounted::Retain();
	return 0;
}

ULONG OXTWin32DataObjectFormatEnum::Release()
{
	OXTMixinRefcounted::Release();
	return 0;
}

HRESULT OXTWin32DataObjectFormatEnum::QueryInterface(REFIID riid, void** ppvObject)
{
	// We support the IUnknown and IEnumFORMATETC interfaces
	if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_IEnumFORMATETC))
	{
		AddRef();
		*ppvObject = this;
		return S_OK;
	}

	// Interface not supported
	*ppvObject = NULL;
	return E_NOINTERFACE;
}

HRESULT OXTWin32DataObjectFormatEnum::Clone(IEnumFORMATETC** ppenum)
{
	// Check the pointer is invalid
	if (ppenum == NULL)
		return E_INVALIDARG;

	// Create a copy of this object
	*ppenum = new (nothrow) OXTWin32DataObjectFormatEnum(m_object, m_index);
	return *ppenum != NULL ? S_OK : E_OUTOFMEMORY;
}

HRESULT OXTWin32DataObjectFormatEnum::Next(ULONG celt, FORMATETC* rgelt, ULONG* pceltFetched)
{
	if (pceltFetched != NULL)
		*pceltFetched = 0;

	// Check the parameters for validity
	if (rgelt == NULL || (celt != 1 && pceltFetched == NULL))
		return E_INVALIDARG;

	// Copy the items, as many as there are
	ULONG t_fetched = 0;
	while (t_fetched < celt && m_index < m_object->m_types.Count())
	{
		// Synthesize the FORMATETC structure for this representation. (An index
		// of -1 stands for all of it. This is what FindDataForFormat wants, and
		// many a program asks for just what it finds here.)
		FORMATETC* t_entry = &rgelt[t_fetched++];
		memset(t_entry, 0, sizeof(FORMATETC));
		t_entry->cfFormat = OXTWin32RawClipboardCommon::CopyAtomForType(m_object->m_types[m_index++]);
		t_entry->dwAspect = DVASPECT_CONTENT;
		t_entry->lindex = -1;
		t_entry->tymed = TYMED_HGLOBAL;
	}

	// Say how many entries we copied
	if (pceltFetched != NULL)
		*pceltFetched = t_fetched;

	// Done. (It has to say so when it copied fewer than asked for.)
	return t_fetched == celt ? S_OK : S_FALSE;
}

HRESULT OXTWin32DataObjectFormatEnum::Reset()
{
	// Reset to the first item
	m_index = 0;
	return S_OK;
}

HRESULT OXTWin32DataObjectFormatEnum::Skip(ULONG celt)
{
	// Check how many items remain
	uindex_t t_remaining = m_object->m_types.Count() - m_index;
	if (celt > t_remaining)
	{
		m_index += t_remaining;
		return S_FALSE;
	}

	// Update the index
	m_index += celt;
	return S_OK;
}
