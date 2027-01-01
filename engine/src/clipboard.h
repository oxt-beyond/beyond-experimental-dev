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


#ifndef CLIPBOARD_H
#define CLIPBOARD_H


#include "foundation.h"
#include "foundation-auto.h"
#include "mixin-refcounted.h"
#include "raw-clipboard.h"


class OXTClipboard :
  public OXTMixinRefcounted<OXTClipboard>
{
public:
    
    // Is this clipboard currently owned by this LiveCode instance?
    bool IsOwned() const;
    
    // These methods lock the clipboard -- this prevents any implicit
    // synchronisation with the OS clipboard for the duration of the lock.
    // Explicit synchronisation (via Push/PullUpdates) is not affected by
    // locking.
    //
    // Locking always locks, and has to be undone by unlocking. If it returns
    // false, the contents of the OS' clipboard could not be fetched and this
    // one is empty. A caller that is about to clear it need not have them
    // fetched.
    //
    // Unlocking can only fail if there are changes to be written out to the OS'
    // clipboard; it will always succeed when only reads were performed.
    //
    // For efficiency, a clipboard used as a drag board should be permanently
    // locked as this inhibits automatic updates. (The contents of the drag
    // board are only meaningful during a drag-and-drop operation).
    bool Lock(bool p_skip_pull = false) const;
    bool Unlock() const;
    
    // Indicates whether the clipboard is currently locked
    bool IsLocked() const;
    
    // Keeps a clipboard locked for as long as it exists
    class AutoLock
    {
    public:
        explicit AutoLock(const OXTClipboard* p_clipboard, bool p_skip_pull = false) :
          m_clipboard(p_clipboard),
          m_is_current(p_clipboard->Lock(p_skip_pull))
        {
        }
        
        ~AutoLock()
        {
            if (m_clipboard != nullptr)
                m_clipboard->Unlock();
        }
        
        AutoLock(const AutoLock&) = delete;
        AutoLock& operator=(const AutoLock&) = delete;
        
        // What locking it returned
        bool IsCurrent() const { return m_is_current; }
        
        // Unlocks it now, and returns what that returns
        bool Unlock()
        {
            const OXTClipboard *t_clipboard = m_clipboard;
            m_clipboard = nullptr;
            return t_clipboard->Unlock();
        }
        
    private:
        const OXTClipboard* m_clipboard;
        bool m_is_current;
    };
    
    // Clears the contents of this clipboard.
    void Clear();
    
    // Discards any clipboard data cached within LiveCode unless LiveCode is
    // the source of the data (i.e it will only discard data that can be safely
    // re-fetched from the system).
    //
    // The primary use of this function is during drag-and-drop operations,
    // where we stop caring about the data if a drag from outside LiveCode
    // leaves a LiveCode window.
    void ReleaseData();
    
    // Pulls changes from the OS clipboard, overwriting any local changes. This
    // is implied when the lock count goes from zero to one.
    bool PullUpdates() const;
    
    // Pushes local changes to the OS clipboard, overwriting its contents. This
    // is implied when the lock count goes from one to zero. Does nothing if
    // nothing has been changed locally.
    bool PushUpdates() const;
    
    // Ensures all data in this clipboard has been pushed out to the OS'
    // clipboard. This means that the data will still be available after
    // LiveCode exits.
    void FlushData();
    
    // Returns the clipboard underlying this one.
    OXTRawClipboard* GetRawClipboard();
    const OXTRawClipboard* GetRawClipboard() const;
    
    // On some platforms, the drag board used for an incoming drag-and-drop
    // operation may be different from the main system drag board. This
    // method can be called to get this clipboard to re-bind to the supplied
    // low-level clipboard object.
    bool Rebind(OXTRawClipboard* p_clipboard);
    
    // Indicates whether this clipboard contains any data
    bool IsEmpty() const;
    
    // These methods place data of the specified type on to the clipboard. As
    // a side-effect, the data will be placed in multiple forms if appropriate.
    // For example, on an OSX system, text will be added in 3 encodings:
    // UTF-16, UTF-8 and MacRoman.
    bool AddFileList(OXTStringRef p_file_names);
    //
    // Text on its own replaces styled text that is there, unless both are said
    // to belong together.
    bool AddText(OXTStringRef p_string, bool p_keep_styles = false);
    bool AddLiveCodeObjects(OXTDataRef p_picked_objects);
    bool AddLiveCodeStyledText(OXTDataRef p_picked_text);
    bool AddLiveCodeStyledTextArray(OXTArrayRef p_styled_text);
    bool AddRTFText(OXTDataRef p_rtf_data);
    bool AddHTMLText(OXTStringRef p_html_string);
    bool AddRTF(OXTDataRef p_rtf_data);
    bool AddHTML(OXTStringRef p_html_string);
    bool AddPNG(OXTDataRef p_png);
    bool AddGIF(OXTDataRef p_gif);
    bool AddJPEG(OXTDataRef p_jpeg);
	bool AddBMP(OXTDataRef p_bmp);
	bool AddWinMetafile(OXTDataRef p_wmf);
	bool AddWinEnhMetafile(OXTDataRef p_emf);
    
    // Utility method for adding images - given the binary data for a PNG, GIF
    // or JPEG-encoded image, the image is added to the clipboard tagged with
    // the correct type.
    bool AddImage(OXTDataRef p_image_data);
    
    // Indicates whether data of the specified form is available
    bool HasFileList() const;
    bool HasText() const;
    bool HasLiveCodeObjects() const;
    bool HasLiveCodeStyledText() const;
    bool HasHTML() const;
    bool HasRTF() const;
    bool HasPNG() const;
    bool HasGIF() const;
    bool HasJPEG() const;
	bool HasBMP() const;
	bool HasWinMetafile() const;
	bool HasWinEnhMetafile() const;
    bool HasImage() const;  // Any of PNG, GIF, JPEG or BMP
    
    // Utility methods that indicate whether the clipboard contains data of that
    // type or something that can be auto-converted to that type.
    bool HasTextOrCompatible() const;
    bool HasLiveCodeStyledTextOrCompatible() const;
    
    // Fetches the data from the clipboard, if it is available in the specified
    // format. If not available, NULL will be returned.
    bool CopyAsFileList(OXTStringRef& r_file_list) const;
    bool CopyAsText(OXTStringRef& r_text) const;
    bool CopyAsLiveCodeObjects(OXTDataRef& r_objects) const;
    bool CopyAsLiveCodeStyledText(OXTDataRef& r_pickled_text) const;
    bool CopyAsLiveCodeStyledTextArray(OXTArrayRef& r_style_array) const;
    bool CopyAsRTFText(OXTDataRef& r_rtf_data) const;        // Round-tripped via a field object
    bool CopyAsHTMLText(OXTStringRef& r_html_string) const;  // Round-tripped via a field object
    bool CopyAsRTF(OXTDataRef& r_rtf_data) const;
    bool CopyAsHTML(OXTStringRef& r_html_string) const;
    bool CopyAsPNG(OXTDataRef& r_png_data) const;
    bool CopyAsGIF(OXTDataRef& r_gif_data) const;
    bool CopyAsJPEG(OXTDataRef& r_jpeg_data) const;
	bool CopyAsBMP(OXTDataRef& r_bmp_data) const;
	bool CopyAsWinMetafile(OXTDataRef& r_wmf_data) const;
	bool CopyAsWinEnhMetafile(OXTDataRef& r_emf_data) const;
    
    // Utility method for copying images - it tries to copy as any image format
    // that is supported by LiveCode (PNG, JPEG, GIF or BMP, in that order).
    bool CopyAsImage(OXTDataRef& r_image_data) const;
    
    // Utility method for pasting into fields -- converts the clipboard contents
    // into OXTParagraph structures, using the given field to supply the settings
    // for the conversion (properties, etc).
    class OXTParagraph* CopyAsParagraphs(class OXTField* p_via_field) const;
    
    // The clipboard can also contain private data - this is data that is local
    // to this instance of LiveCode and doesn't get placed on the system
    // clipboard.
    bool AddPrivateData(OXTDataRef p_private);
    bool HasPrivateData() const;
    bool CopyAsPrivateData(OXTDataRef& r_private) const;
	void ClearPrivateData();
    
    // Utility method for assisting with legacy clipboard support - returns a
    // positive value if an image is found before a text type, negative if a
    // text type is found first or zero if neither were found.
    int GetLegacyOrdering() const;
    
    // The clipboards that this program uses: for what is cut and copied, for
    // what is selected (on X11, where the middle button of the mouse pastes
    // it) and for what is dragged. They are there from OpenSystemClipboards()
    // to CloseSystemClipboards(), and NULL before and after. One that the
    // platform does not have is there too, but nothing comes from it.
    static OXTClipboard* GetSystemClipboard();
    static OXTClipboard* GetSystemSelectionClipboard();
    static OXTClipboard* GetSystemDragboard();
    
    static void InitializeSystemClipboards();
    static void OpenSystemClipboards();
    
    // What is on them stays there for other programs when this one ends
    static void FlushSystemClipboards();
    static void CloseSystemClipboards();
    
    // Wraps any other clipboard, which it takes over from the
    // caller. What is dragged has rules of its own (IsDragboard)
    static OXTClipboard* Create(OXTRawClipboard* p_clipboard, bool p_is_dragboard = false);
    
	bool IsDragboard() const;
private:
    
    // (systemclipboards.cpp has them)
    static void SetSystemClipboards(OXTClipboard *p_clipboard, OXTClipboard *p_selection, OXTClipboard *p_dragboard);
    
    // The raw clipboard that is being wrapped
    OXTAutoRefcounted<OXTRawClipboard> m_clipboard;
    
    // Number of times the clipboard has been locked
    mutable uindex_t m_lock_count;
    
    // Whether it is for what is dragged
    bool m_is_dragboard;
    
    // Private data (if any) added to this clipboard
    OXTAutoDataRef m_private_data;
    
    
    // Constructor and destructor
    friend class OXTMixinRefcounted<OXTClipboard>;
    OXTClipboard(OXTRawClipboard* t_underlying_clipboard, bool p_is_dragboard);
    
    
    // Returns the first item on the clipboard, creating a new one if required
    OXTRawClipboardItem* GetItem();
    const OXTRawClipboardItem* GetItem() const;
    
    
    // Various utility functions for format conversion
    static OXTStringRef ConvertStyledTextToText(OXTDataRef p_pickled_text);
    static OXTDataRef ConvertStyledTextToRTF(OXTDataRef p_pickled_text);
    static OXTStringRef ConvertStyledTextToHTML(OXTDataRef p_pickled_text);
    static OXTArrayRef ConvertStyledTextToStyledTextArray(OXTDataRef p_pickled_text);
    static OXTDataRef ConvertRTFToStyledText(OXTDataRef p_rtf_data);
    static OXTDataRef ConvertHTMLToStyledText(OXTStringRef p_html_string, bool p_is_decoded = false);
    static OXTDataRef ConvertStyledTextArrayToStyledText(OXTArrayRef p_styles);
    static OXTDataRef ConvertTextToStyledText(OXTStringRef p_text);
    
    // Utility functions for extracting data from the clipboard
    bool CopyAsEncodedText(const OXTRawClipboardItem* p_item, OXTRawClipboardKnownType p_type, OXTStringEncoding p_encoding, OXTStringRef& r_text) const;
    bool CopyAsData(OXTRawClipboardKnownType, OXTDataRef& r_data) const;
    bool CopyAsLiveCodeStyledTextOrCompatible(OXTDataRef& r_pickled_text) const;
    
    // Utility function for adding text representations
    bool AddTextToItem(OXTRawClipboardItem* p_item, OXTStringRef p_string);
	
	// Utility function that examines an HTML fragment to guess its encoding
	// Defaults to UTF-8 if it can't be automatically determined
	static OXTStringEncoding GuessHTMLEncoding(OXTDataRef p_html_data);
};


#endif  /* ifndef CLIPBOARD_H */
