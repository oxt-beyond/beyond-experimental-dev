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

#include <Cocoa/Cocoa.h>

#include "globdefs.h"
#include "imagebitmap.h"

#include "platform.h"
#include "platform-internal.h"

#include "mac-internal.h"

////////////////////////////////////////////////////////////////////////////////

extern bool OXTImageBitmapToCGImage(OXTImageBitmap *p_bitmap, bool p_copy, bool p_invert, CGImageRef &r_image);

void OXTPlatformDoDragDrop(OXTPlatformWindowRef p_window, OXTPlatformAllowedDragOperations p_allowed_operations, OXTImageBitmap *p_image, const OXTPoint *p_image_loc, OXTPlatformDragOperation& r_operation)
{
	CGImageRef t_cg_image;
	t_cg_image = nil;
	if (p_image != nil &&
		!OXTImageBitmapToCGImage(p_image, true, false, t_cg_image))
	{
		r_operation = kOXTPlatformDragOperationNone;
		return;
	}
	
	if (t_cg_image == nil)
	{
		uint32_t t_pixel;
		t_pixel = 0;
		
		OXTImageBitmap t_bitmap;
		t_bitmap . width = 1;
		t_bitmap . height = 1;
		t_bitmap . stride = 4;
		t_bitmap . data = &t_pixel;
		// OXT-Beyond: The dot is clear. (Nothing said so, and then it could be a black one)
		t_bitmap . has_transparency = t_bitmap . has_alpha = true;
		
		if (!OXTImageBitmapToCGImage(&t_bitmap, true, false, t_cg_image))
		{
			r_operation = kOXTPlatformDragOperationNone;
			return;
		}
	}
	
	NSImage *t_image;
	t_image = [[NSImage alloc] initWithCGImage: t_cg_image size: NSZeroSize];
	CGImageRelease(t_cg_image);
	
	NSSize t_image_loc;
	t_image_loc . width = t_image_loc . height = 0.0f;
	if (p_image_loc != nil)
	{
        // MW-2014-04-22: [[ Bug 12253 ]] Horizontal image offset obviously goes the other way.
		t_image_loc . width = -p_image_loc -> x;
		t_image_loc . height = p_image_loc -> y;
	}
		
	NSDragOperation t_allowed_operations;
	t_allowed_operations = 0;
	if ((p_allowed_operations & kOXTPlatformDragOperationCopy) != 0)
		t_allowed_operations |= NSDragOperationCopy;
	if ((p_allowed_operations & kOXTPlatformDragOperationMove) != 0)
		t_allowed_operations |= NSDragOperationMove;
	if ((p_allowed_operations & kOXTPlatformDragOperationLink) != 0)
		t_allowed_operations |= NSDragOperationLink;
	
	OXTMacPlatformSyncMouseBeforeDragging();
	
	// We create a private pasteboard here if the main one contains no items.
    // This is required as the OSX drag-and-drop loop requires a pasteboard to
    // be specified.
    NSPasteboard *t_pboard;
    t_pboard = [NSPasteboard pasteboardWithName: NSPasteboardNameDrag];
    if ([[t_pboard pasteboardItems] count] == 0)
    {
        NSPasteboardItem *t_item;
        t_item = [[[NSPasteboardItem alloc] init] autorelease];
        [t_item setString: @"" forType: @"com.runrev.livecode.private"];
        
        [t_pboard clearContents];
        [t_pboard writeObjects: [NSArray arrayWithObject: t_item]];
    }
    
	NSDragOperation t_op;
	t_op = [((OXTMacPlatformWindow *)p_window) -> GetView() dragImage: t_image offset: t_image_loc allowing: t_allowed_operations pasteboard: t_pboard];
    
	[t_image release];
	
	//OXTMacPlatformSyncMouseAfterTracking();
	
	r_operation = OXTMacPlatformMapNSDragOperationToDragOperation(t_op);
}

////////////////////////////////////////////////////////////////////////////////

NSDragOperation OXTMacPlatformMapDragOperationToNSDragOperation(OXTPlatformDragOperation p_operation)
{
	switch(p_operation)
	{
		case kOXTPlatformDragOperationNone:
			return NSDragOperationNone;
		case kOXTPlatformDragOperationCopy:
			return NSDragOperationCopy;
		case kOXTPlatformDragOperationMove:
			return NSDragOperationMove;
		case kOXTPlatformDragOperationLink:
			return NSDragOperationLink;
		default:
			assert(false);
			break;
	}
	
	return NSDragOperationNone;
}

NSDragOperation OXTMacPlatformDragOperationForSource(OXTPlatformDragOperation p_operation, NSDragOperation p_allowed)
{
	NSDragOperation t_operation;
	t_operation = OXTMacPlatformMapDragOperationToNSDragOperation(p_operation);
	
	// What it only lets be copied is copied, whatever the script calls it: told
	// that it was moved, it could delete what it has
	if (t_operation != NSDragOperationNone && (p_allowed & t_operation) == 0 && (p_allowed & NSDragOperationCopy) != 0)
		return NSDragOperationCopy;
	
	return t_operation;
}

OXTPlatformDragOperation OXTMacPlatformMapNSDragOperationToDragOperation(NSDragOperation p_operation)
{
	// The program that something was dropped on can say anything here, more than
	// one of them too. What it says about its own ways is taken for a copy.
	if ((p_operation & NSDragOperationCopy) != 0)
		return kOXTPlatformDragOperationCopy;
	if ((p_operation & NSDragOperationMove) != 0)
		return kOXTPlatformDragOperationMove;
	if ((p_operation & NSDragOperationLink) != 0)
		return kOXTPlatformDragOperationLink;
	if ((p_operation & (NSDragOperationGeneric | NSDragOperationPrivate)) != 0)
		return kOXTPlatformDragOperationCopy;
	
	return kOXTPlatformDragOperationNone;
}

////////////////////////////////////////////////////////////////////////////////
