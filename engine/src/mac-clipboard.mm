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


#include "mac-clipboard.h"

#include "clipboardformats.h"

#include "foundation-auto.h"
#include "util.h"


// Table mapping OXTRawClipboardKnownType constants to UTIs
const char* const OXTMacRawClipboard::s_clipboard_types[] =
{
    "public.utf8-plain-text",
    "public.utf16-external-plain-text",
    NULL,
    "com.apple.traditional-mac-plain-text",
    NULL,
    
    "public.rtf",
    "public.html",
    
    "public.png",
    "com.compuserve.gif",
    "public.jpeg",
	"public.tiff",
    NULL,
    NULL,
    NULL,                   // "com.microsoft.bmp" but the Mac engine doesn't support this format
    NULL,
    
    "com.runrev.livecode.objects-1",
    "com.runrev.livecode.text-styled-1",
    
    "public.file-url",
    NULL,
    "public.url",
    NULL,
};


OXTRawClipboard* OXTRawClipboard::CreateSystemClipboard()
{
    return new OXTMacRawClipboard([NSPasteboard generalPasteboard]);
}

OXTRawClipboard* OXTRawClipboard::CreateSystemSelectionClipboard()
{
    // Create a pasteboard internal to LiveCode. Pasteboards created in this
    // manner must be released using 'releaseGlobally'.
    return new OXTMacRawClipboard([NSPasteboard pasteboardWithUniqueName], true);
}

OXTRawClipboard* OXTRawClipboard::CreateSystemDragboard()
{
    return new OXTMacRawClipboard([NSPasteboard pasteboardWithName:NSPasteboardNameDrag]);
}


OXTMacRawClipboard::OXTMacRawClipboard(NSPasteboard* p_pasteboard,
                                     bool p_release_globally) :
  OXTRawClipboard(),
  m_pasteboard(p_pasteboard),
  m_last_changecount(0),
  m_items(nil),
  m_release_globally(p_release_globally),
  m_dirty(false),
  m_external_data(false)
{
    [m_pasteboard retain];
}

OXTMacRawClipboard::~OXTMacRawClipboard()
{
    [m_items release];
    
    /* If the pasteboard requires global release, then do this before releasing
     * it in the usual way. */
    if (m_release_globally)
    {
        [m_pasteboard releaseGlobally];
    }
    
    [m_pasteboard release];
}

uindex_t OXTMacRawClipboard::GetItemCount() const
{
    return [m_items count];
}

const OXTMacRawClipboardItem* OXTMacRawClipboard::GetItemAtIndex(uindex_t p_index) const
{
#if UINDEX_MAX > NSUIntegerMax
    if (p_index > NSUIntegerMax)
        return NULL;
#endif

    // Retrieve the item at the specified index, if it exists
    if (p_index >= [m_items count])
        return NULL;
    
    id t_item = [m_items objectAtIndex:p_index];
    
    // Index may have been invalid
    if (t_item == nil)
        return NULL;
    
    // (The item changes its clipboard only when it is changed itself)
    return new OXTMacRawClipboardItem(const_cast<OXTMacRawClipboard*> (this), t_item);
}

OXTMacRawClipboardItem* OXTMacRawClipboard::GetItemAtIndex(uindex_t p_index)
{
    // Call the const-version of this method and cast away the constness. This
    // is safe as we know the underlying object is non-const.
    return const_cast<OXTMacRawClipboardItem*> ((const_cast<const OXTMacRawClipboard*> (this))->GetItemAtIndex(p_index));
}

void OXTMacRawClipboard::Clear()
{
    // Discard any contents that we might already have
    m_dirty = true;
    m_external_data = false;
    [m_items release];
    m_items = nil;
}

bool OXTMacRawClipboard::IsOwned() const
{
    // We own the clipboard if it hasn't been changed since we last asserted
    // ownership.
    return [m_pasteboard changeCount] == m_last_changecount;
}

bool OXTMacRawClipboard::IsExternalData() const
{
    return m_external_data;
}

OXTMacRawClipboardItem* OXTMacRawClipboard::CreateNewItem()
{
    return new OXTMacRawClipboardItem(this);
}

bool OXTMacRawClipboard::AddItem(OXTRawClipboardItem* p_item)
{
    // Assume that the user of this class has read the documentation and is only
    // passing OXTMacRawClipboardItem instances to us.
    OXTMacRawClipboardItem* t_item = static_cast<OXTMacRawClipboardItem*>(p_item);
    
    // If we haven't already done so, create the items array
    if (m_items == nil)
        m_items = [[NSMutableArray alloc] init];
    
    // Check for allocation success
    if (m_items == nil)
        return false;
    
    // Clipboard has been modified
    m_dirty = true;
    
    // Push the item onto the array
    [m_items addObject:t_item->m_item];
    return true;
}

bool OXTMacRawClipboard::PushUpdates()
{
    // Do nothing if no changes have been made
    if (!m_dirty)
        return true;
    
    // Take ownership of the clipboard
    m_last_changecount = [m_pasteboard clearContents];
    
    // Push all of the clipboard items onto the clipboard, as copies: it takes an
    // item only once, and these can be changed and pushed again
    BOOL t_success = YES;
    if (m_items != nil)
    {
        NSMutableArray* t_copies = [NSMutableArray arrayWithCapacity:[m_items count]];
        for (NSPasteboardItem* t_item in m_items)
        {
            NSPasteboardItem* t_copy = [[NSPasteboardItem alloc] init];
            for (NSString* t_type in [t_item types])
                [t_copy setData:[t_item dataForType:t_type] forType:t_type];
            [t_copies addObject:t_copy];
            [t_copy release];
        }
        t_success = [m_pasteboard writeObjects:t_copies];
    }
    
    // Update the change count
    m_last_changecount = [m_pasteboard changeCount];
    
    // Clipboard is now clean
    if (t_success)
        m_dirty = false;
    
    return (t_success != NO);
}

bool OXTMacRawClipboard::PullUpdates()
{
    // If we're still the owner of the clipboard, do nothing
    if (IsOwned())
        return true;
    
    // Grab the contents of the clipboard
    [m_items release];
    m_items = [[m_pasteboard pasteboardItems] mutableCopy];
    m_external_data = true;
    
    // What has been changed here since is gone with what was here before
    m_dirty = false;
    return (m_items != NULL);
}

bool OXTMacRawClipboard::FlushData()
{
    // Automatically handled by the system.
    return true;
}

uindex_t OXTMacRawClipboard::GetMaximumItemCount() const
{
    // As many items as an NSArray can handle
    return NSUIntegerMax;
}

OXTStringRef OXTMacRawClipboard::GetKnownTypeString(OXTRawClipboardKnownType p_type) const
{
    // Index into the mapping table
    if (s_clipboard_types[p_type] != NULL)
        return OXTSTR(s_clipboard_types[p_type]);
    
    return NULL;
}

OXTDataRef OXTMacRawClipboard::EncodeFileListForTransfer(OXTStringRef p_file_path) const
{
    OXTDataRef t_url = NULL;
    return OXTClipboardFileToURL(p_file_path, t_url) ? t_url : NULL;
}

OXTStringRef OXTMacRawClipboard::DecodeTransferredFileList(OXTDataRef p_encoded_path) const
{
    // (What another program has copied is a path here, which CopyData made of
    // its URL. OXT-Beyond: it was decoded once more, which made "a+b%20.txt"
    // "a b .txt".)
    OXTStringRef t_path = NULL;
    return OXTClipboardFileFromURL(p_encoded_path, t_path) ? t_path : NULL;
}

OXTDataRef OXTMacRawClipboard::EncodeHTMLFragmentForTransfer(OXTDataRef p_html) const
{
	return OXTValueRetain(p_html);
}

OXTDataRef OXTMacRawClipboard::DecodeTransferredHTML(OXTDataRef p_html) const
{
    OXTDataRef t_html = NULL;
    return OXTClipboardHTMLToUTF8(p_html, t_html) ? t_html : NULL;
}

void OXTMacRawClipboard::SetDirty()
{
    m_dirty = true;
}

OXTStringRef OXTMacRawClipboard::CopyAsUTI(OXTStringRef p_key)
{
    // If the key is already in UTI form, just pass it out
    uindex_t t_index;
    if (!OXTStringFirstIndexOfChar(p_key, ':', 0, kOXTStringOptionCompareExact, t_index))
        return OXTValueRetain(p_key);
    
    // Split the string into a prefix and a suffix
    OXTAutoStringRef t_prefix, t_suffix;
    if (!OXTStringCopySubstring(p_key, OXTRangeMake(0, t_index), &t_prefix))
        return NULL;
    if (!OXTStringCopySubstring(p_key, OXTRangeMake(t_index + 1, OXTStringGetLength(p_key) - t_index - 1), &t_suffix))
        return NULL;
    
    // Create the UTI for this class and type
    CFStringRef t_class, t_tag;
    if (!OXTStringConvertToCFStringRef(*t_prefix, t_class))
        return NULL;
    if (!OXTStringConvertToCFStringRef(*t_suffix, t_tag))
    {
        CFRelease(t_class);
        return NULL;
    }
    CFStringRef t_uti = UTTypeCreatePreferredIdentifierForTag(t_class, t_tag, kUTTypeData);
    CFRelease(t_class);
    CFRelease(t_tag);
    if (t_uti == NULL)
        return NULL;
    
    // Convert the UTI to a StringRef
    OXTStringRef t_return = NULL;
    OXTStringCreateWithCFStringRef(t_uti, t_return);
    CFRelease(t_uti);
    return t_return;
}


OXTMacRawClipboardItem::OXTMacRawClipboardItem(OXTMacRawClipboard* p_clipboard) :
  OXTRawClipboardItem(),
  m_clipboard(p_clipboard),
  m_item([[NSPasteboardItem alloc] init]),
  m_rep_cache()
{
    ;
}


OXTMacRawClipboardItem::OXTMacRawClipboardItem(OXTMacRawClipboard* p_clipboard, id p_item) :
  OXTRawClipboardItem(),
  m_clipboard(p_clipboard),
  m_item(p_item),
  m_rep_cache()
{
    [m_item retain];
    
    // Count the number of representations
    NSUInteger t_rep_count;
    
    // Is this an NSPasteboardItem? If not, it only has one representation
    if (![m_item isKindOfClass:[NSPasteboardItem class]])
    {
        t_rep_count = 1;
    }
    else
    {
        // Get the type array for this item and count the entries
        NSArray* t_types = [m_item types];
        t_rep_count = [t_types count];
    }
    
    // Initialise the representation cache to be empty
    //
    // This result isn't checked as a failure to allocate the memory for the
    // array will leave it with a zero size, making the item look as if it has
    // no representations. But that is probably fine, as if we don't have enough
    // heap available for this small array, we won't have enough for actually
    // copying data from the clipboard...
    //
    /* UNCHECKED */ m_rep_cache.Resize(t_rep_count);
}

OXTMacRawClipboardItem::~OXTMacRawClipboardItem()
{
    [m_item release];
    
    // Clear the representation cache
    for (uindex_t i = 0; i < m_rep_cache.Size(); i++)
    {
        delete m_rep_cache[i];
    }
}

uindex_t OXTMacRawClipboardItem::GetRepresentationCount() const
{
    // The number of representations was grabbed in the constructor and is equal
    // to the number of items in the representation cache array.
    return m_rep_cache.Size();
}

const OXTMacRawClipboardItemRep* OXTMacRawClipboardItem::FetchRepresentationAtIndex(uindex_t p_index) const
{
    // Is the index valid?
    if (p_index >= GetRepresentationCount())
        return NULL;
    
    // If there isn't a representation object for this index yet, create it now
    if (m_rep_cache[p_index] == NULL)
    {
        m_rep_cache[p_index] = new OXTMacRawClipboardItemRep(m_item, p_index);
    }
    
    return m_rep_cache[p_index];
}

bool OXTMacRawClipboardItem::AddRepresentation(OXTStringRef p_type, OXTDataRef p_bytes)
{
    // Mark the clipboard as dirty
    m_clipboard->SetDirty();
    
    // Look for an existing representation with this type
    OXTMacRawClipboardItemRep* t_rep = NULL;
    for (uindex_t i = 0; i < GetRepresentationCount(); i++)
    {
        // Calling this method forces the rep object to be generated
        if (!FetchRepresentationAtIndex(i))
            return false;
        
        OXTAutoStringRef t_type;
        t_type.Give(m_rep_cache[i]->CopyTypeString());
        if (t_type.IsSet() &&
            OXTStringIsEqualTo(*t_type, p_type, kOXTStringOptionCompareExact))
        {
            // This is the rep we're looking for
            t_rep = m_rep_cache[i];
            
            // Update the cached data for this representation
            t_rep->m_data.Reset(p_bytes);
            
            break;
        }
    }
    
    // If there wasn't an existing representation, create one now
    if (t_rep == NULL)
    {
        // Extend the representation array to hold this new representation
        uindex_t t_index = m_rep_cache.Size();
        if (!m_rep_cache.Extend(t_index + 1))
            return false;
        
        // Allocate a new representation object.
        // If this fails to allocate a new item, we ignore the failure. This is safe
        // as the cache can be re-generated on demand from the data stored in the
        // NSPasteboardItem itself.
        m_rep_cache[t_index] = t_rep = new OXTMacRawClipboardItemRep(m_item, t_index, p_type, p_bytes);
    }
    
    // Convert the RawClipboardData-style key into a UTI
    OXTAutoStringRef t_uti;
    t_uti.Give(OXTMacRawClipboard::CopyAsUTI(p_type));
    if (!t_uti.IsSet())
        return false;
    
    // Turn the type string and data into their NS equivalents.
    // Note that the NSData is auto-released when we get it.
    NSString* t_type;
    NSData* t_data;
    if (!OXTStringConvertToCFStringRef(*t_uti, (CFStringRef&)t_type))
        return false;
    t_data = [NSData dataWithBytes:OXTDataGetBytePtr(p_bytes) length:OXTDataGetLength(p_bytes)];
    if (t_data == nil)
    {
        [t_type release];
        return false;
    }
    
    // Add a new representation to the NSPasteboardItem object
    BOOL t_result = [m_item setData:t_data forType:t_type];
    [t_type release];
    return t_result;
}

bool OXTMacRawClipboardItem::AddRepresentation(OXTStringRef p_type, render_callback_t p_render, void* p_context)
{
    return false;
}


OXTMacRawClipboardItemRep::OXTMacRawClipboardItemRep(id p_item, NSUInteger p_index) :
  OXTRawClipboardItemRep(),
  m_item(p_item),
  m_index(p_index),
  m_type(),
  m_data()
{
    // m_item is not retained as the parent OXTMacRawClipboardItem holds the
    // reference for us.
}

OXTMacRawClipboardItemRep::OXTMacRawClipboardItemRep(id p_item, NSUInteger p_index, OXTStringRef p_type, OXTDataRef p_data) :
  OXTRawClipboardItemRep(),
  m_item(p_item),
  m_index(p_index),
  m_type(),
  m_data()
{
    // Retain references to the type string and data
    m_type = p_type;
    m_data = p_data;
    
    // m_item is not retained as the parent OXTMacRawClipboardItem holds the
    // reference for us.
}

OXTMacRawClipboardItemRep::~OXTMacRawClipboardItemRep()
{
    // m_item is not released as the parent OXTMacRawClipboardItem holds the
    // refernce for us.
}

OXTStringRef OXTMacRawClipboardItemRep::CopyTypeString() const
{
    // If the type string has already been fetched, just return it
    if (*m_type != NULL)
    {
        return OXTValueRetain(*m_type);
    }
    
    // The type string
    NSString* t_type = nil;
    
    // Is this item an NSPasteboardItem or something else?
    if ([m_item isKindOfClass:[NSPasteboardItem class]])
    {
        // Is the index valid for this item?
        NSArray* t_types = [m_item types];
        if (m_index >= [t_types count])
            return NULL;
        
        // Get the type string
        t_type = (NSString*)[t_types objectAtIndex:m_index];
        
        // If the type string is dynamic, try to turn in into some other useful
        // type. The order of these is completely arbitrary... the goal here is
        // to turn it into something consistent.
        //
        // A domain is prefixed so that the transformation is reversible (the
        // colon character is prohibited in UTIs).
        if ([t_type hasPrefix:@"dyn."])
        {
            CFStringRef t_new_type = nil;
            CFStringRef t_new_type_domain = nil;
            
            if (t_new_type == nil)
            {
                t_new_type = UTTypeCopyPreferredTagWithClass((CFStringRef)t_type, kUTTagClassMIMEType);
                t_new_type_domain = kUTTagClassMIMEType;
            }
            
            if (t_new_type == nil)
            {
                t_new_type = UTTypeCopyPreferredTagWithClass((CFStringRef)t_type, kUTTagClassNSPboardType);
                t_new_type_domain = kUTTagClassNSPboardType;
            }
            
            if (t_new_type == nil)
            {
                t_new_type = UTTypeCopyPreferredTagWithClass((CFStringRef)t_type, kUTTagClassOSType);
                t_new_type_domain = kUTTagClassOSType;
            }
            
            if (t_new_type == nil)
            {
                t_new_type = UTTypeCopyPreferredTagWithClass((CFStringRef)t_type, kUTTagClassFilenameExtension);
                t_new_type_domain = kUTTagClassFilenameExtension;
            }
            
            if (t_new_type != nil)
            {
                NSMutableString* t_prefixed_type = [[NSMutableString alloc] init];
                [t_prefixed_type autorelease];
                [t_prefixed_type appendFormat:@"%@:%@", t_new_type_domain, t_new_type];
                CFRelease(t_new_type);
                
                t_type = t_prefixed_type;
            }
        }
    }
    else
    {
        // Not an NSPasteboardItem - only index 0 is valid
        if (m_index > 0)
            return NULL;
        
        // Use the class name as the type string
        t_type = NSStringFromClass([m_item class]);
    }
    
    // Convert the NSString into a StringRef
    OXTStringRef t_type_string;
    if (!OXTStringCreateWithCFStringRef((CFStringRef)t_type, t_type_string))
        return NULL;
    
    m_type = t_type_string;
    return t_type_string;
}

OXTDataRef OXTMacRawClipboardItemRep::CopyData() const
{
    // If the data has already been fetched, just return it
    if (*m_data != NULL)
    {
        return OXTValueRetain(*m_data);
    }
    
    // An arbitrary Objective-C object: there is nothing to be had from it
    if (![m_item isKindOfClass:[NSPasteboardItem class]])
    {
        m_data = kOXTEmptyData;
        return OXTValueRetain(*m_data);
    }
    
    // (By the name that the item itself has for it: the one that CopyTypeString
    // makes of a dynamic type can be another type's as well)
    NSArray* t_types = [m_item types];
    if (m_index >= [t_types count])
        return NULL;
    NSString* t_type = (NSString*)[t_types objectAtIndex:m_index];
    NSData* t_bytes = [m_item dataForType:t_type];
    
    // Objects of type NSURL need special handling when attempting to get their
    // URL so that it is returned as a path rather than an inode number.
    if ([t_type isEqualToString:@"public.file-url"])
    {
        // Turn the data into an NSURL object
        if (t_bytes == nil)
            return NULL;
        NSString* t_url_string = [[NSString alloc] initWithData:t_bytes encoding:NSUTF8StringEncoding];
        if (t_url_string == nil)
            return NULL;
        NSURL* t_url = [NSURL URLWithString:t_url_string];
        [t_url_string release];
        if (t_url == nil)
            return NULL;
        
        // Get the current path of the file referenced by the URL
        NSString* t_path = [t_url path];
        if (t_path == nil)
            return NULL;
        
        // Turn this path into a LiveCode string
        OXTAutoStringRef t_path_string;
        if (!OXTStringCreateWithCFStringRef((CFStringRef)t_path, &t_path_string))
            return NULL;
        
        // Because this needs to return data, UTF-8 encode the result
        if (!OXTStringEncode(*t_path_string, kOXTStringEncodingUTF8, false, &m_data))
            return NULL;
        
        return OXTValueRetain(*m_data);
    }
    
    // Convert the data to a DataRef
    if (!OXTDataCreateWithBytes((const byte_t*)[t_bytes bytes], [t_bytes length], &m_data))
        return NULL;
    
    return OXTValueRetain(*m_data);
}

// A picture that another program gave as TIFF, as a PNG
bool OXTMacPasteboardConvertTIFFToPNG(OXTDataRef p_in_data, OXTDataRef& r_out_data)
{
	// Check the data is actually TIFF, it is actually a PNG then do nothing
	// (some versions of SnagIt! put PNG data masquerading as TIFF).
    if (OXTDataGetLength(p_in_data) >= 4 && memcmp(OXTDataGetBytePtr(p_in_data), "\211PNG", 4) == 0)
    {
        r_out_data = OXTValueRetain(p_in_data);
        return true;
    }

	NSAutoreleasePool *t_pool;
	t_pool = [[NSAutoreleasePool alloc] init];
	
	// Now we know it isn't PNG data, do the conversion!
	NSData *t_data;
	t_data = [[NSData alloc] initWithBytesNoCopy: (void *)OXTDataGetBytePtr(p_in_data) length: OXTDataGetLength(p_in_data) freeWhenDone: NO];
	
	NSBitmapImageRep *t_rep;
	t_rep =[[NSBitmapImageRep alloc] initWithData: t_data];
	[t_data release];
	
	NSData *t_out_data;
	t_out_data = [t_rep representationUsingType: NSBitmapImageFileTypePNG properties: @{}];
	[t_rep release];

    bool t_success = true;
    
    t_success = OXTDataCreateWithBytes((const byte_t*)[t_out_data bytes], [t_out_data length], r_out_data);
    
	[t_pool release];
	
    return t_success;
}
