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


#ifndef LINUX_CLIPBOARD_H
#define LINUX_CLIPBOARD_H


#include "raw-clipboard.h"
#include "foundation-auto.h"

#include <gdk/gdk.h>


// Forward declarations of classes
class OXTLinuxRawClipboard;
class OXTLinuxRawClipboardItem;
class OXTLinuxRawClipboardItemRep;


class OXTLinuxRawClipboardItemRep :
  public OXTRawClipboardItemRep
{
public:
    
    // Inherited from OXTRawClipboardItemRep
    virtual OXTStringRef CopyTypeString() const;
    virtual OXTDataRef CopyData() const;
    
private:
    
    // Cache of the type string and data for this representation
    OXTAutoStringRef m_type;
    mutable OXTAutoDataRef m_bytes;
    
    // Where the data comes from when another program offers it: it is asked for
    // when it is first wanted, and m_source is NULL from then on
    mutable OXTLinuxRawClipboard* m_source;
    GdkAtom m_atom;
    
    // Controlled by the parent OXTLinuxRawClipboardItem
    friend class OXTLinuxRawClipboardItem;
    OXTLinuxRawClipboardItemRep(OXTLinuxRawClipboard* p_clipboard, GdkAtom p_atom);
    OXTLinuxRawClipboardItemRep(OXTStringRef p_type, OXTDataRef p_bytes);
    ~OXTLinuxRawClipboardItemRep();
};


class OXTLinuxRawClipboardItem :
  public OXTRawClipboardItem
{
public:
    
    // Inherited from OXTRawClipboardItem
    virtual uindex_t GetRepresentationCount() const;
    virtual const OXTLinuxRawClipboardItemRep* FetchRepresentationAtIndex(uindex_t p_index) const;
    virtual bool AddRepresentation(OXTStringRef p_type, OXTDataRef p_bytes);
    virtual bool AddRepresentation(OXTStringRef p_type, render_callback_t, void* p_context);
    
private:
    
    // Parent clipboard
    OXTLinuxRawClipboard* m_clipboard;
    
    // Indicates whether the cached reps are from an external source
    bool m_data_is_external;
    
    // Whether that source has been asked which there are
    mutable bool m_reps_are_listed;
    
    // Array caching the representations of this item
    mutable OXTAutoArray<OXTLinuxRawClipboardItemRep*> m_reps;
    
    // Lifetime is managed by the parent OXTLinuxRawClipboard
    friend class OXTLinuxRawClipboard;
    friend class OXTLinuxRawClipboardItemRep;
    OXTLinuxRawClipboardItem(OXTLinuxRawClipboard* p_parent);
    OXTLinuxRawClipboardItem(OXTLinuxRawClipboard* p_parent, GdkAtom p_selection, GdkDragContext *p_context);
    ~OXTLinuxRawClipboardItem();
    
    // Ensures that the representations have been listed if the data is from an
    // external source. Does nothing if the data is local.
    void FetchExternalRepresentations(GdkDragContext* p_context) const;
    
    // Adds the representation, which is the item's then. Without memory it is deleted
    bool PushRepresentation(OXTLinuxRawClipboardItemRep *p_rep) const;
    
    // OXT-Beyond: Lists text in UTF-8 by the name that X11 has for it too, when that
    // source gives only the one of Wayland
    void ListTextByName() const;
};


class OXTLinuxRawClipboard :
  public OXTRawClipboard
{
public:
    
    // Inherited from OXTRawClipboard
    virtual uindex_t GetItemCount() const;
    virtual const OXTLinuxRawClipboardItem* GetItemAtIndex(uindex_t p_index) const;
    virtual OXTLinuxRawClipboardItem* GetItemAtIndex(uindex_t p_index);
    virtual void Clear();
    virtual bool IsOwned() const;
    virtual bool IsExternalData() const;
    virtual OXTLinuxRawClipboardItem* CreateNewItem();
    virtual bool AddItem(OXTRawClipboardItem* p_item);
    virtual bool PushUpdates();
    virtual bool PullUpdates();
    virtual bool FlushData();
    virtual void KeepContents();
    virtual uindex_t GetMaximumItemCount() const;
    virtual OXTStringRef GetKnownTypeString(OXTRawClipboardKnownType p_type) const;
    virtual OXTDataRef EncodeFileListForTransfer(OXTStringRef p_file_list) const;
    virtual OXTStringRef DecodeTransferredFileList(OXTDataRef p_data) const;
	virtual OXTDataRef EncodeHTMLFragmentForTransfer(OXTDataRef p_html) const;
	virtual OXTDataRef DecodeTransferredHTML(OXTDataRef p_html) const;
    
    // Gets the item that was most recently pushed to the system (this is used
    // to respond to selection requests in order to perform copies)
    const OXTLinuxRawClipboardItem* GetSelectionItem() const;
    
    // Sets the clipboard as being dirty
    void SetDirty();
    
    // Call to indicate that this clipboard no longer owns its selection. This
    // allows it to clean up the local data backing that selection.
    void LostSelection();
    
    // Returns the selection atom for this clipboard
    GdkAtom GetSelectionAtom() const;
    
    // Returns a DataRef containing the contents of the "TARGETS" representation
    // for this clipboard (this is the representation that lists the other
    // supported representations)
    OXTDataRef CopyTargets() const;
    
    // Asks the program that owns this selection for its data in one of the
    // forms that it offers. Returns NULL if it gives none.
    OXTDataRef FetchExternalData(OXTStringRef p_type, GdkAtom p_target);
    
    // Returns the window that asks other programs for their data
    GdkWindow* GetRequestWindow() const;
    
    // Returns the window being used for clipboard operations
    GdkWindow* GetClipboardWindow() const;
    
    // Sets a custom window to use as the owner of this clipboard. This is used
    // for drag-and-drop operations as some targets get upset if the selection
    // owner is not the same as the drag window.
    void SetClipboardWindow(GdkWindow* p_window);
    
    // Sets a drag context to be used as an additional source of dragboard data
    // (the X11 drag protocol allows for the targets to be specified in the XDnD
    // message rather than using the TARGETS selection type).
    void SetDragContext(GdkDragContext* p_context);
    
    
    // Returns the atom for the given type string. If it hasn't been registered
    // yet, this function will do so and then return it.
    static GdkAtom CopyAtomForType(OXTStringRef p_type);
    
    // Returns the string associated with the given atom
    static OXTStringRef CopyTypeForAtom(GdkAtom p_atom);
    
    // Returns the GdkDisplay in use by the engine
    static GdkDisplay* GetDisplay();
    
    // Checks whether GDK is available or not
    static bool HasGDK();
    
    
    // Constructors
    OXTLinuxRawClipboard(const char* p_selection_atom_name);
    OXTLinuxRawClipboard(GdkAtom p_selection);
    
    
private:
    
    // The atom identifying the selection used by this clipboard
    GdkAtom m_selection;
    
    // The one (and only) item on the clipboard
    OXTLinuxRawClipboardItem* m_item;
    
    // A copy of the data item used to back the current selection
    OXTLinuxRawClipboardItem* m_selected_item;
    
    // Custom window, if any, to be used for this selection
    GdkWindow* m_window;
    
    // Drag context, if any, associated with this selection
    GdkDragContext* m_drag_context;
    
    // Information about the data on the clipboard
    bool m_dirty;               // Data has been modified
    bool m_external_data;       // Data is from outside LiveCode
    bool m_owned;               // Clipboard is owned by LiveCode
    bool m_slow_owner;          // Its owner did not answer in time
    
    // Destructor
    ~OXTLinuxRawClipboard();
    
    
    // Table for mapping the known-type constants
    static const char* const s_formats[];
    
    // Invisible windows used for clipboard accesses: the one that owns what this
    // program puts there, and the one that asks other programs for what they put
    static GdkWindow* s_clipboard_window;
    static GdkWindow* s_request_window;
    static GdkWindow* CreateHelperWindow();
};


#endif  /* ifndef LINUX_CLIPBOARD_H */
