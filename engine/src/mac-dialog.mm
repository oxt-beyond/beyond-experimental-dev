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
   Emily-Elizabeth Howard (2026); its Git history and CHANGELOG.md say what
   changed. */

#include <Cocoa/Cocoa.h>
#include <Carbon/Carbon.h>

#include "foundation.h"
#include "typedefs.h"
#include "platform.h"
#include "platform-internal.h"

#include "mac-internal.h"
#include "dskmacfiles.h"
#include "nomemory.h"

////////////////////////////////////////////////////////////////////////////////

extern bool OXTS_exists(OXTStringRef p_path, bool p_is_file);
extern bool OXTS_resolvepath(OXTStringRef p_path, OXTStringRef &r_folderpath);

////////////////////////////////////////////////////////////////////////////////

// The path of what an alias is for, or the path itself when it is none. (For a
// volume that is not there nobody is asked to connect it: [[ Bug 10427 ]])
static NSString *resolve_alias(NSString *p_path)
{
	const char *t_path;
	t_path = [p_path fileSystemRepresentation];
	
	char t_resolved[PATH_MAX];
	if (t_path == nil || !OXTMacResolveAlias(t_path, t_resolved, true))
		return p_path;
	
	return [[NSFileManager defaultManager] stringWithFileSystemRepresentation: t_resolved length: strlen(t_resolved)];
}

// The attributes of a file, and for a link those of what it leads to. (That can be another
// link, which then has its own, as it always had here. There are none when it is nothing)
static NSDictionary *attributes_of_file(NSString *p_path)
{
	NSFileManager *t_files;
	t_files = [NSFileManager defaultManager];
	
	NSString *t_target;
	t_target = [t_files destinationOfSymbolicLinkAtPath: p_path error: nil];
	if (t_target != nil)
		p_path = [t_target hasPrefix: @"/"] ? t_target : [[p_path stringByDeletingLastPathComponent] stringByAppendingPathComponent: t_target];
	
	return [t_files attributesOfItemAtPath: p_path error: nil];
}

static bool folder_path_from_initial_path(OXTStringRef p_path, OXTStringRef &r_folderpath)
{
    OXTAutoStringRef t_path;
    uindex_t t_offset;
    bool t_success;
    
    t_success = false;
    
    if (OXTStringFirstIndexOfChar(p_path, '/', 0, kOXTStringOptionCompareExact, t_offset))
    {
        if (t_offset != 0)
            t_success = OXTS_resolvepath(p_path, &t_path);
        else
            t_success = OXTStringCopy(p_path, &t_path);
    }
	
    if (t_success)
	{
        if (OXTS_exists(*t_path, False))
            t_success = OXTStringCopy(*t_path, r_folderpath);
        else if (OXTStringLastIndexOfChar(*t_path, '/', UINT32_MAX, kOXTStringOptionCompareExact, t_offset))
            t_success = OXTStringCopySubstring(*t_path, OXTRangeMake(0, t_offset), r_folderpath);
	}
	
    return t_success;
}

////////////////////////////////////////////////////////////////////////////////

@interface OXTOpenSaveDialogDelegate: NSObject

- (void)panelDidEnd:(id)printDialog returnCode:(NSInteger)returnCode contextInfo:(void *)contextInfo;

@end


////////////////////////////////////////////////////////////////////////////////

struct OXTMacPlatformDialogNest
{
	OXTMacPlatformDialogNest *next;
	OXTPlatformDialogResult result;
	OXTPlatformWindowRef owner;
	NSSavePanel *panel;
};

////////////////////////////////////////////////////////////////////////////////

@implementation OXTOpenSaveDialogDelegate

- (void)panelDidEnd:(id)printDialog returnCode:(NSInteger)returnCode contextInfo:(void *)contextInfo
{
	OXTMacPlatformDialogNest *t_nest;
	t_nest = (OXTMacPlatformDialogNest *)contextInfo;
	
	if (returnCode == NSModalResponseOK)
		t_nest -> result = kOXTPlatformDialogResultSuccess;
	else
		t_nest -> result = kOXTPlatformDialogResultCancel;
}

@end

////////////////////////////////////////////////////////////////////////////////

static OXTMacPlatformDialogNest *s_dialog_nesting = nil;
static OXTOpenSaveDialogDelegate *s_dialog_delegate = nil;

// OXT-Beyond: a save panel has its folder and its name from these older calls.
// They show the name as the Finder does, without its suffix where the user has
// those hidden and with a "/" for a ":", and -setNameFieldStringValue:, which
// Apple has in their place, shows every name as it is.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
static NSModalResponse run_save_panel(NSSavePanel *p_panel, NSString *p_folder, NSString *p_name)
{
	return [p_panel runModalForDirectory: p_folder file: p_name];
}

static void begin_save_sheet(NSSavePanel *p_panel, NSString *p_folder, NSString *p_name, NSWindow *p_window, OXTMacPlatformDialogNest *p_nest)
{
	if (s_dialog_delegate == nil)
		s_dialog_delegate = [[OXTOpenSaveDialogDelegate alloc] init];
	
	[p_panel beginSheetForDirectory: p_folder
							   file: p_name
					 modalForWindow: p_window
					  modalDelegate: s_dialog_delegate
					 didEndSelector: @selector(panelDidEnd:returnCode:contextInfo:)
						contextInfo: p_nest];
}
#pragma clang diagnostic pop

static void OXTMacPlatformBeginOpenSaveDialog(OXTPlatformWindowRef p_owner, NSSavePanel *p_panel, OXTStringRef p_folder, OXTStringRef p_file)
{
	OXTMacPlatformDialogNest *t_nest;
	OXTMust(OXTMemoryNew(t_nest));
	t_nest -> next = s_dialog_nesting;
	t_nest -> result = kOXTPlatformDialogResultContinue;
	t_nest -> panel = p_panel;
	s_dialog_nesting = t_nest;
	
	/////////
	
	NSString *t_initial_folder;
	t_initial_folder = nil;
	if (p_folder != nil)
		t_initial_folder = OXTStringConvertToAutoreleasedNSString(p_folder);
	
	NSString *t_initial_file;
	t_initial_file = nil;
	if (p_file != nil)
		t_initial_file = OXTStringConvertToAutoreleasedNSString(p_file);
	
	// (Without a folder a panel opens at the one it had last)
	bool t_is_save_panel;
	t_is_save_panel = ![p_panel isKindOfClass: [NSOpenPanel class]];
	if (!t_is_save_panel && t_initial_folder != nil)
		[p_panel setDirectoryURL: [NSURL fileURLWithPath: t_initial_folder isDirectory: YES]];
	
	if (p_owner == nil)
	{
		t_nest -> owner = nil;
		
		if ((t_is_save_panel ? run_save_panel(p_panel, t_initial_folder, t_initial_file) : [p_panel runModal]) == NSModalResponseOK)
			t_nest -> result = kOXTPlatformDialogResultSuccess;
		else
			t_nest -> result = kOXTPlatformDialogResultCancel;

		// [[ Bug 525 ]] Take the panel off screen now rather than waiting for
		//   its close animation, so the window under the pointer is ours again.
		[p_panel orderOut: nil];
	}
	else if (t_is_save_panel)
		begin_save_sheet(p_panel, t_initial_folder, t_initial_file, ((OXTMacPlatformWindow *)p_owner) -> GetHandle(), t_nest);
	else
	{
		[p_panel beginSheetModalForWindow: ((OXTMacPlatformWindow *)p_owner) -> GetHandle() completionHandler: ^(NSModalResponse p_response) {
			if (p_response == NSModalResponseOK)
				t_nest -> result = kOXTPlatformDialogResultSuccess;
			else
				t_nest -> result = kOXTPlatformDialogResultCancel;
		}];
	}
}

static OXTPlatformDialogResult OXTPlatformEndOpenSaveDialog(void)
{
	OXTMacPlatformDialogNest *t_nest;
	t_nest = s_dialog_nesting;
	
	s_dialog_nesting = s_dialog_nesting -> next;
	
	OXTPlatformDialogResult t_result;
	t_result = t_nest -> result;
	
	if (t_nest -> owner != nil)
		OXTPlatformReleaseWindow(t_nest -> owner);
	
	OXTMemoryDelete(t_nest);
	
    // [[ Bug 525 ]] While a native modal panel is up the mouse window receives
    //   mouseExited (so s_mouse_window is cleared and mouseLeave sent), but when
    //   the panel closes nothing re-enters it until the pointer moves, since
    //   mouseEntered is deliberately ignored. Resync so the mouseControl, cursor
    //   and scroll-wheel routing are restored immediately.
    OXTMacPlatformSyncMouseAfterModal();

	return t_result;	
}

////////////////////////////////////////////////////////////////////////////////

OXTPlatformDialogResult OXTPlatformEndFolderDialog(OXTStringRef& r_selected_folder)
{	
	if (s_dialog_nesting -> result == kOXTPlatformDialogResultContinue)
		return kOXTPlatformDialogResultContinue;
	
	if (s_dialog_nesting -> result == kOXTPlatformDialogResultSuccess)
	{
		// (with no memory for its name there is no folder, as when the dialog is cancelled)
		if (!OXTStringCreateWithCFStringRef((CFStringRef)resolve_alias([[s_dialog_nesting -> panel URL] path]), r_selected_folder))
		{
			OXTNoMemoryTellScript();
			r_selected_folder = nil;
		}
	}
	else
		r_selected_folder = nil;
	
	return OXTPlatformEndOpenSaveDialog();
}

////////////////////////////////////////////////////////////////////////////////

// One of the kinds of file that a dialog lets the user choose between: the name in its menu, and
// the extensions and the types of the files that are shown
struct OXTFileFilter
{
	OXTFileFilter *next = nullptr;
	OXTAutoStringRef tag;
	OXTAutoStringRefArray extensions;
	OXTAutoStringRefArray filetypes;
};

// p_desc is "name|extensions|types", with commas between the extensions and between the types.
// Each part but the name can be left out
static bool OXTFileFilterCreate(OXTStringRef p_desc, OXTFileFilter*& r_filter)
{
	extern bool OXTStringsSplit(OXTStringRef p_string, codepoint_t p_separator, OXTStringRef*&r_strings, uindex_t& r_count);
	
	OXTAutoPointer<OXTFileFilter> t_filter(new (nothrow) OXTFileFilter);
	OXTAutoStringRefArray t_items;
	if (!t_filter ||
		!OXTStringsSplit(p_desc, '|', t_items . PtrRef(), t_items . CountRef()))
		return false;
	
	// MM-2012-03-09: [[Bug]] Make sure we don't try and copy empty tags (causes a crash on Lion)
	if (!OXTStringIsEmpty(t_items[0]))
		t_filter -> tag = t_items[0];
	
	if (t_items . Count() < 2)
	{
		if (!t_filter -> extensions . Push(OXTSTR("*")) ||
			!t_filter -> filetypes . Push(OXTSTR("*")))
			return false;
	}
	else
	{
		if (!OXTStringsSplit(t_items[1], ',', t_filter -> extensions . PtrRef(), t_filter -> extensions . CountRef()))
			return false;
		if (t_items . Count() > 2 &&
			!OXTStringsSplit(t_items[2], ',', t_filter -> filetypes . PtrRef(), t_filter -> filetypes . CountRef()))
			return false;
	}
	
	// MM 2012-10-05: [[ Bug 10409 ]] Make sure filters of the form "All|" and "All||" are treated as wildcards
	//   (but not filters of the form "Stacks||RSTK").
	if (t_filter -> extensions . Count() == 1 && OXTStringIsEmpty(t_filter -> extensions[0]) &&
		(t_items . Count() == 2 ||
		 (t_filter -> filetypes . Count() == 1 && OXTStringIsEmpty(t_filter -> filetypes[0]))))
		OXTValueAssign(t_filter -> extensions[0], OXTSTR("*"));
	
	r_filter = t_filter . Release();
	return true;
}

static bool hfs_code_to_string(unsigned long p_code, char *r_string)
{
	if (p_code != 0) {
		r_string[4] = '\0';
		r_string[3] = p_code;
		r_string[2] = p_code >> 8;
		r_string[1] = p_code >> 16;
		r_string[0] = p_code >> 24;
		return true;
	}
	r_string[0] =  '\0';
	return false;
}

////////////////////////////////////////////////////////////////////////////////

@interface OXTFileDialogAccessoryView : NSView<NSOpenSavePanelDelegate>
{
	NSTextField *m_label;
	NSPopUpButton *m_options;
	
	OXTFileFilter *m_filters;
	OXTFileFilter *m_filter;
	uint32_t m_filter_index;
    
    NSSavePanel *m_panel;
    
    id m_panel_view_hack;
}

- (id)initWithPanel: (NSSavePanel *)panel;
- (void)dealloc;

- (void)setLabel: (NSString *)newLabel;
- (void)setTypes: (OXTStringRef *)p_types length: (uint32_t)p_count;

- (void)typeChanged: (id)sender;

- (OXTStringRef)currentType;

- (BOOL)panel:(id)sender shouldEnableURL:(NSURL *)url;

@end


@implementation OXTFileDialogAccessoryView

- (id)initWithPanel: (NSSavePanel *)panel
{
	self = [ super init ];
    if (self == nil)
        return nil;
	
	m_label = [ [ NSTextField alloc ] initWithFrame: NSMakeRect(0, 9, 61, 17) ];
	[ m_label setEditable: NO ];
	[ m_label setSelectable: NO ];
	[ m_label setBordered: NO ];
	[ m_label setAlignment: NSTextAlignmentRight ];
	[ m_label setDrawsBackground: NO ];
	
	m_options = [ [ NSPopUpButton alloc ] initWithFrame: NSMakeRect(63, 2, 250, 26) ];
	[ m_options setTarget: self ];
	[ m_options setAction: @selector(typeChanged:) ];
	[ m_options setAutoenablesItems: NO ];
	
	[ self addSubview: m_label ];
	[ self addSubview: m_options ];
	
	[ self setFrameSize: NSMakeSize(250 + 63, 30) ];
	
	m_filters = nil;
	m_filter = nil;
	m_filter_index = 0;
    
    m_panel = panel;
	
	return self;
}

- (void)dealloc
{
	while(m_filters != nil)
		delete OXTListPopFront(m_filters);
	
	[ m_label release ];
	[ m_options release ];
	[ super dealloc ];
}

- (void)setLabel: (NSString *)newLabel
{
	[ m_label setStringValue: newLabel ];
}

- (void)setTypes: (OXTStringRef *)p_types length: (uint32_t)p_count
{
	for(uint32_t i = 0; i < p_count; i++)
	{
		OXTFileFilter *t_filter;
		if (OXTFileFilterCreate(p_types[i], t_filter))
		{
			OXTListPushBack(m_filters, t_filter);
			if (t_filter -> tag . IsSet())
				[ m_options addItemWithTitle: OXTStringConvertToAutoreleasedNSString(*t_filter -> tag)];
		}
		else
			OXTNoMemoryTellScript();
	}
	m_filter = m_filters;
}

// MW-2014-07-25: [[ Bug 12250 ]] Hack to find tableview inside the savepanel so we can force
//   an update.
- (id)findPanelViewHack: (NSArray *)subviews
{
    id t_table = nil;
    for(id t_view in subviews)
    {
        if ([[t_view className] isEqualToString: @"FI_TListView"])
        {
            t_table = t_view;
            break;
        }
        
        t_table = [self findPanelViewHack: [t_view subviews]];
        if (t_table != nil)
            break;
    }
    
    return t_table;
}

// MW-2014-07-25: [[ Bug 12250 ]] Use the hack from:
//     http://stackoverflow.com/questions/18192986/nsopenpanel-doesnt-validatevisiblecolumns
//   To make sure the file list updates - it appears to be an apple bug and it might
//   be that 'setAllowedFileTypes' would work (although my testing appears to indicate otherwise)
//   however using that would require a change to how the answer command is used in this case
//   so we need to make sure the current method works anyway.
- (void)typeChanged: (id)sender
{
	uint32_t t_new_index;
	t_new_index =  [[ m_options objectValue ] intValue ];
	
	m_filter = m_filters;
	for(uint32_t i = 0; i < t_new_index; i++)
		m_filter = m_filter -> next;
	
    if (m_panel_view_hack == nil)
        m_panel_view_hack = [self findPanelViewHack: [[m_panel contentView] subviews]];
    
    if (m_panel_view_hack != nil)
        [m_panel_view_hack reloadData];
        
	[m_panel validateVisibleColumns];
}

- (OXTStringRef)currentType
{
	if (m_filter != nil)
		return *m_filter -> tag;
	return nil;
}

// MM-2012-02-28: [[BUG 10003]] Make sure we filter out files appropriately
- (BOOL)panel:(id)sender shouldEnableURL:(NSURL *)url
{
	NSString *filename;
	filename = [url path];
	
	// No filters to filter against
	if (m_filters == nil || (m_filter->extensions.Count() == 0 && m_filter->filetypes.Count() == 0))
		return YES;
	
	// If any of the filters are * (ext or file type) then we allow all files
	for (uint32_t i = 0; i < m_filter->extensions.Count(); i++)
		if (OXTStringIsEqualTo(OXTSTR("*"), m_filter->extensions[i], kOXTCompareExact))
			return YES;
	for (uint32_t i = 0; i < m_filter->filetypes.Count(); i++)
		if (OXTStringIsEqualTo(OXTSTR("*"), m_filter->filetypes[i], kOXTCompareExact))
			return YES;
	
	// MM-2012-09-25: [[ Bug 10407 ]] Filter on the attirbutes of the target of the alias, rather than the alias.
	NSString *t_filename_resolved;
	t_filename_resolved = resolve_alias(filename);
	
	NSDictionary *t_attr;
	t_attr = attributes_of_file(t_filename_resolved);
	if (t_attr == nil)
		return NO;
	
	BOOL t_should_show;
	t_should_show = NO;
	
	// We always display folders so we can navigate into them but not packages (apps, bundles etc)
	if (([NSFileTypeDirectory isEqualTo:[t_attr objectForKey:NSFileType]]
         && ![[NSWorkspace sharedWorkspace] isFilePackageAtPath: filename]))
		t_should_show = YES;
	
	// Check to see if the extension of the file matches any of those in the extension list
	if (!t_should_show && m_filter->extensions.Count() > 0)
	{
        OXTAutoStringRef t_filename;
		if (OXTStringCreateWithCFStringRef((CFStringRef)t_filename_resolved, &t_filename) && *t_filename != nil)
		{
			uindex_t t_dot;
            // AL-2014-04-01: [[ Bug 12081 ]] Find last occurrence of '.' rather than first, for file extension detection.
            if (OXTStringLastIndexOfChar(*t_filename, '.', UINDEX_MAX, kOXTCompareExact, t_dot))
            {
                OXTRange t_range = OXTRangeMake(t_dot + 1, UINDEX_MAX);
                for (uint32_t i = 0; i < m_filter->extensions.Count() && !t_should_show; i++)
                    if (OXTStringSubstringIsEqualTo(*t_filename, t_range, m_filter->extensions[i], kOXTCompareCaseless))
                        t_should_show = YES;
            }
		}
	}
	
	// Check the various HFS codes to see if they match any of the typesin the filter
	if (!t_should_show && m_filter->filetypes.Count() > 0)
	{
		// For regular files, extract any type and creator codes - these are four character codes e.g. REVO
		char t_type[5];
		hfs_code_to_string([[t_attr objectForKey: NSFileHFSTypeCode] unsignedLongLongValue], t_type);
		char t_creator[5];
		hfs_code_to_string([[t_attr objectForKey: NSFileHFSCreatorCode] unsignedLongLongValue], t_creator);
		
		// For bundles, extract any type codes form the plist
		// MW-2012-03-08: [[ Bug ]] Seems the keys can be empty, so if they are revert to 'unknown'
		//   sig / type.
		NSString *t_bundle_sig;
		t_bundle_sig = [[[NSBundle bundleWithPath: filename] infoDictionary] objectForKey: @"CFBundleSignature"];
		if (t_bundle_sig == nil)
			t_bundle_sig = @"????";
		NSString *t_bundle_type;
		t_bundle_type = [[[NSBundle bundleWithPath: filename] infoDictionary] objectForKey: @"CFBundlePackageType"];
		if (t_bundle_type == nil)
			t_bundle_type = @"????";
		
		for (uint32_t i = 0; i < m_filter->filetypes.Count() && !t_should_show; i++)
            // AL-2014-10-21: [[ Bug 13745 ]] Empty filter is not wild, so only do comparisons for non-empty
			if (!OXTStringIsEmpty(m_filter->filetypes[i]) &&
                (OXTStringIsEqualToCString(m_filter->filetypes[i], t_type, kOXTCompareCaseless) ||
                OXTStringIsEqualToCString(m_filter->filetypes[i], t_creator, kOXTCompareCaseless) ||
                OXTStringIsEqualToCString(m_filter->filetypes[i], [t_bundle_sig cStringUsingEncoding: NSMacOSRomanStringEncoding], kOXTCompareCaseless) ||
                OXTStringIsEqualToCString(m_filter->filetypes[i], [t_bundle_type cStringUsingEncoding: NSMacOSRomanStringEncoding], kOXTCompareCaseless)))
				t_should_show = YES;
	}
	
	return t_should_show;
}

@end

////////////////////////////////////////////////////////////////////////////////

void OXTPlatformBeginFolderOrFileDialog(OXTPlatformFileDialogKind p_kind, OXTPlatformWindowRef p_owner, OXTStringRef p_title, OXTStringRef p_prompt, OXTStringRef p_initial, OXTStringRef *p_types, uint4 p_type_count)
{
    // (A name without a path has no folder: the dialog then starts where the system has it start)
    OXTAutoStringRef t_initial_folder;
    if (p_initial != nil)
        (void)folder_path_from_initial_path(p_initial, &t_initial_folder);
    
    OXTAutoStringRef t_initial_file;
    if ((p_kind == kOXTPlatformFileDialogKindSave) && p_initial != nil && !OXTS_exists(p_initial, false))
    {
        uindex_t t_last_slash;
        if (OXTStringLastIndexOfChar(p_initial, '/', UINT32_MAX, kOXTStringOptionCompareExact, t_last_slash))
            // SN-2014-08-11: [[ Bug 13143 ]] Take the right part: after the last slash, not before
            OXTOrTellScript(OXTStringCopySubstring(p_initial, OXTRangeMake(t_last_slash + 1, OXTStringGetLength(p_initial) - t_last_slash - 1), &t_initial_file));
        else
            t_initial_file = p_initial;
    }
    
    NSSavePanel *t_panel;
    t_panel = (p_kind == kOXTPlatformFileDialogKindSave) ? [NSSavePanel savePanel] : [NSOpenPanel openPanel] ;
    
    // If we have both a title and a message, then 'title' is used on setTitle, and 'prompt' is used for message.
    // If there is no title, then on 10.11+ we must use the message field of the dialog; on <10.11 we must use the title field
    if (p_title != nil && !OXTStringIsEmpty(p_title))
    {
        [t_panel setTitle: OXTStringConvertToAutoreleasedNSString(p_title)];
        [t_panel setMessage:OXTStringConvertToAutoreleasedNSString(p_prompt)];
    }
    else
    {
        if (OXTOSVersionGetCurrent() >= OXTOSVersionMake(10,11,0) && p_kind != kOXTPlatformFileDialogKindSave)
            [t_panel setMessage:OXTStringConvertToAutoreleasedNSString(p_prompt)];
        else
            [t_panel setTitle: OXTStringConvertToAutoreleasedNSString(p_prompt)];
    }
    
    if (p_kind != kOXTPlatformFileDialogKindFolder)
    {
        // MW-2014-07-17: [[ Bug 12826 ]] If we have at least one type, add a delegate. Only add as
        //   an accessory view if more than one type.
        OXTFileDialogAccessoryView *t_accessory;
        if (p_type_count > 0)
        {
            t_accessory = [[OXTFileDialogAccessoryView alloc] initWithPanel: t_panel];
            [t_accessory setTypes: p_types length: p_type_count];
            [t_accessory setLabel: @"Format:"];
            if (p_type_count > 1)
                [t_panel setAccessoryView: t_accessory];
            [t_panel setDelegate: t_accessory];
        }
        
        if (p_kind != kOXTPlatformFileDialogKindSave)
        {
            [(NSOpenPanel *)t_panel setCanChooseFiles: YES];
            [(NSOpenPanel *)t_panel setCanChooseDirectories: NO];
            [(NSOpenPanel *)t_panel setAllowsMultipleSelection: p_kind == kOXTPlatformFileDialogKindOpenMultiple ? YES : NO];
        }
        // MM-2012-03-01: [[ BUG 10046]] Make sure the "new folder" button is enabled for save dialogs
        else
            [t_panel setCanCreateDirectories: YES];
    }
    else
    {
        [t_panel setPrompt: @"Choose"];
        [(NSOpenPanel *)t_panel setCanChooseFiles: NO];
        [(NSOpenPanel *)t_panel setCanChooseDirectories: YES];
        [(NSOpenPanel *)t_panel setAllowsMultipleSelection: NO];
        
        // MM-2012-03-01: [[ BUG 10046]] Make sure the "new folder" button is enabled for folder dialogs
        [t_panel setCanCreateDirectories: YES];
    }
    
    OXTMacPlatformBeginOpenSaveDialog(p_owner, t_panel, *t_initial_folder, p_kind != kOXTPlatformFileDialogKindFolder ? *t_initial_file : nil);
}

OXTPlatformDialogResult OXTPlatformEndFileDialog(OXTPlatformFileDialogKind p_kind, OXTStringRef &r_paths, OXTStringRef &r_type)
{
	if (s_dialog_nesting -> result == kOXTPlatformDialogResultContinue)
		return kOXTPlatformDialogResultContinue;
	
	if (s_dialog_nesting -> result == kOXTPlatformDialogResultSuccess)
	{
		OXTFileDialogAccessoryView *t_accessory;
		t_accessory = (OXTFileDialogAccessoryView *)[s_dialog_nesting -> panel accessoryView];
		
		if (p_kind == kOXTPlatformFileDialogKindSave)
		{
			if (!OXTStringCreateWithCFStringRef((CFStringRef)[[s_dialog_nesting -> panel URL] path], r_paths))
			{
				OXTNoMemoryTellScript();
				r_paths = nil;
			}
			if (t_accessory != nil && [t_accessory currentType] != nil)
				r_type = OXTValueRetain([t_accessory currentType]);
			else
				r_type = nil;
		}
		else
		{
			// (with no memory for all of their names there is no file, as when the dialog is
			// cancelled: a script that got some of them could not tell)
			OXTAutoStringRef t_paths;
			bool t_success;
			t_success = OXTStringCreateMutable(0, &t_paths);
			
			NSArray<NSURL *> *t_urls;
			t_urls = [(NSOpenPanel *)s_dialog_nesting -> panel URLs];
			for(NSUInteger i = 0; t_success && i < [t_urls count]; i++)
			{
				// MM-2012-09-25: [[ Bug 10407 ]] Resolve alias (if any) of the returned files.
				OXTAutoStringRef t_conv_filename;
				t_success = OXTStringCreateWithCFStringRef((CFStringRef)resolve_alias([[t_urls objectAtIndex: i] path]), &t_conv_filename) &&
					OXTStringAppendFormat(*t_paths, "%s%@", i > 0 ? "\n" : "", *t_conv_filename);
			}
			
			if (!t_success)
				OXTNoMemoryTellScript();
			r_paths = t_success ? t_paths . Take() : nil;
			
			if (t_accessory != nil && [t_accessory currentType] != nil)
				r_type = OXTValueRetain([t_accessory currentType]);
			else
				r_type = nil;
		}
	}
	else
		r_paths = nil, r_type = nil;
    
    // MW-2014-07-17: [[ Bug 12826 ]] Make sure we release the delegate (might be nil, but no
    //   problem here with that).
    id t_delegate;
    t_delegate = [s_dialog_nesting -> panel delegate];
    [s_dialog_nesting -> panel setDelegate: nil];
    [t_delegate release];
	
	return OXTPlatformEndOpenSaveDialog();
}

////////////////////////////////////////////////////////////////////////////////

static OXTPlatformDialogResult s_color_dialog_result = kOXTPlatformDialogResultContinue;
static OXTColor s_color_dialog_color;
// SN-2014-10-20 [[ Bub 13628 ]] Added a static delegate for the colour picker
static OXTColorPanelDelegate* s_color_dialog_delegate;

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: What the colour panel shows, which is the picker and the two buttons. Up to
//   macOS 26 the panel has the keys itself as it opens, and Return is the default button,
//   "OK". Since macOS 27 it gives them to the first of its views that takes them, which was
//   one of the picker's, where Return did nothing. So this one takes them there.
@interface OXTColorPanelView: NSView
@end

@implementation OXTColorPanelView

- (BOOL)acceptsFirstResponder
{
    if (@available(macOS 27.0, *))
        return YES;
    return NO;
}

@end

////////////////////////////////////////////////////////////////////////////////

@implementation OXTColorPanelDelegate

-(id) initWithColorPanel: (NSColorPanel*) p_panel
             contentView: (NSView*) p_view
{
    self = [super init];
    
    // Get the colour picker's view and store it
    mColorPanel = [p_panel retain];
    
    mColorPickerView = [p_view retain];
    
    // Remove the colour picker's view
    [mColorPanel setContentView:0];
    
    // Create the 'OK' and 'Cancel' buttons
    mOkButton = [[NSButton alloc] init];
    mCancelButton = [[NSButton alloc] init];
    
    mOkButton.bezelStyle = NSBezelStyleRounded;
    mOkButton.imagePosition = NSNoImage;
    [mOkButton setTitle: @"OK"];
    [mOkButton setAction:@selector(pickerOkClicked)];
    [mOkButton setTarget:self];
    
    mCancelButton.bezelStyle = NSBezelStyleRounded;
    mCancelButton.imagePosition = NSNoImage;
    [mCancelButton setTitle: @"Cancel"];
    [mCancelButton setAction:@selector(pickerCancelClicked)];
    [mCancelButton setTarget:self];
    
    mResult = kOXTPlatformDialogResultContinue;
    
    // Add all the views (colour picker panel + buttons)
    NSRect frameRect = { { 0.0, 0.0 }, { 0.0, 0.0 } };
    mUpdatedView = [[OXTColorPanelView alloc] initWithFrame:frameRect];
    [mUpdatedView addSubview:mColorPickerView];
    [mUpdatedView addSubview: mOkButton];
    [mUpdatedView addSubview: mCancelButton];
    
    [mColorPanel setContentView: mUpdatedView];
    [mColorPanel setDefaultButtonCell:[mOkButton cell]];
    if ([mUpdatedView acceptsFirstResponder])
        [mColorPanel setInitialFirstResponder: mUpdatedView];
    
    [self relayout];
    
    return self;
}

-(void)dealloc
{
    
    [mColorPanel release];
    [mColorPickerView release];
    
    
    [mOkButton release];
    [mCancelButton release];
    [mUpdatedView release];
    
    [super dealloc];
}

-(void)closePanel
{
    [mColorPanel close];
    [mColorPanel setDelegate: nil];
    [mColorPanel setInitialFirstResponder: nil];
    
    // Reset the color's picker view
    [mColorPickerView removeFromSuperview];
    [mColorPanel setContentView: mColorPickerView];
}

// Redrawing method - adapts the size of the buttons to the size of the picker
-(void)relayout
{
    // Get the colorpicker's initial size
    NSRect rect = [[mColorPickerView superview] frame];
    
    const CGFloat ButtonMinWidth = 78.0; // 84.0 for Carbon
    const CGFloat ButtonMinHeight = 28.0;
    const CGFloat ButtonMaxWidth = 200.0;
    const CGFloat ButtonSpacing = 5.0;
    const CGFloat ButtonTopMargin = 0.0;
    const CGFloat ButtonBottomMargin = 7.0;
    const CGFloat ButtonSideMargin = 9.0;
    
    // Compute the desired width
    const CGFloat ButtonWidth = OXTU_max(ButtonMinWidth,
                                        OXTU_min(ButtonMaxWidth,
                                                CGFloat((rect.size.width - 2.0 * ButtonSideMargin - ButtonSpacing) * 0.5)));
    
    const CGFloat ButtonHeight = ButtonMinHeight;
    
    // SN-2014-11-28: [[ Bug 14098 ]] OK and Cancel buttons were inverted.
    // Update frame for the Cancel button
    NSRect cancelRect = { { ButtonSideMargin,
        ButtonBottomMargin },
        { ButtonWidth, ButtonHeight } };
    [mCancelButton setButtonType: NSButtonTypeMomentaryLight];
    [mCancelButton setFrame:cancelRect];
    [mCancelButton setNeedsDisplay:YES];
    
    // Update frame for the OK button
    NSRect okRect = { { cancelRect.origin.x + ButtonWidth + ButtonSpacing,
        ButtonBottomMargin },
        { ButtonWidth, ButtonHeight } };
    [mOkButton setButtonType: NSButtonTypeMomentaryLight];
    [mOkButton setFrame:okRect];
    [mOkButton setNeedsDisplay:YES];
    
    const CGFloat Y = ButtonBottomMargin + ButtonHeight + ButtonTopMargin;
    NSRect pickerCVRect = { { 0.0, Y },
        { rect.size.width, rect.size.height - Y } };
    
    [mColorPickerView setFrame:pickerCVRect];
    [mColorPickerView setNeedsDisplay:YES];
    
    [[mColorPickerView superview] setNeedsDisplay:YES];
}

// Sets the static OXTColor to the value available from the color picker
-(void) getColor
{
    s_color_dialog_result = mResult;
    
    // In case of a successful event, set the color selected
    if (s_color_dialog_result == kOXTPlatformDialogResultSuccess)
    {
        NSColor *t_color;
        t_color =  [mColorPanel color];
        
        // Some NSColor's will not have a colorspace (e.g. named ones from the developer
        // pane). Since trying to get a colorSpace of such a thing throws an exception
        // we wrap the colorSpace access call.
        NSColorSpace *t_colorspace;
        @try {
            t_colorspace = [t_color colorSpace];
        }
        @catch (NSException *exception) {
            t_colorspace = nil;
        }
        
        // If we have no colorspace, or the colorspace is not already RGB convert.
        if (t_colorspace == nil ||
            [t_colorspace colorSpaceModel] != NSColorSpaceModelRGB)
            t_color = [t_color colorUsingColorSpace: [NSColorSpace genericRGBColorSpace]];
    
        // Convert the value from to a colour component value.
        s_color_dialog_color . red   = (uint2) ([t_color redComponent] * UINT16_MAX);
        s_color_dialog_color . green = (uint2) ([t_color greenComponent] * UINT16_MAX);
        s_color_dialog_color . blue  = (uint2) ([t_color blueComponent] * UINT16_MAX);
    }
}

//////////
// NSWindow delegate's method

// PM-2015-07-10: [[ Bug 15096 ]] Escape key should dismiss the 'answer color' dialog
- (void) windowDidBecomeKey:(NSNotification *)notification
{
	// OXT-Beyond: It does so again when somebody comes back to it from another program. One
	//   monitor is enough for that. (Each of them had its own, and only the last one was
	//   removed: then no window got an Escape key any more, until the program was started anew)
	if (eventMonitor != nil)
		return;
	
	NSEvent* (^handler)(NSEvent*) = ^(NSEvent *theEvent) {
		
		NSEvent *result = theEvent;
		// Check if the esc key is pressed
		if (theEvent.keyCode == 53)
		{
			[self processEscKeyDown];
			result = nil;
		}
		
		return result;
	};
	
	eventMonitor = [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown handler:handler];
}

- (void)windowDidResize:(NSNotification *)notification
{
    [self relayout];
}

-(void) windowWillClose:(NSNotification *)notification
{
    if (mResult != kOXTPlatformDialogResultSuccess)
        mResult = kOXTPlatformDialogResultCancel;
		
	// Detach the event monitor when window closes.
	if (eventMonitor != nil)
		[NSEvent removeMonitor:eventMonitor];
	eventMonitor = nil;
}

//////////
// Selectors called when the according button is pressed.
-(void) pickerCancelClicked
{
    mResult = kOXTPlatformDialogResultCancel;
    [self getColor];
}

-(void) pickerOkClicked
{
    mResult = kOXTPlatformDialogResultSuccess;
    [self getColor];
}

- (void) processEscKeyDown
{
	[self pickerCancelClicked];
}

//////////

-(OXTPlatformDialogResult) result
{
    return mResult;
}

@end

////////////////////////////////////////////////////////////////////////////////

void OXTPlatformBeginColorDialog(OXTStringRef p_title, const OXTColor& p_color)
{
    // SN-2014-10-20: [[ Bug 13628 ]] Update to use the Cocoa picker
    NSColorPanel *t_colorPicker;
    
    // Set the display type of the singleton colour panel.
    [NSColorPanel setPickerMask: NSColorPanelAllModesMask];
    
    t_colorPicker = [NSColorPanel sharedColorPanel];
    
    // SN-2014-11-28: [[ Bug 14098 ]] Make use of the initial colour
    CGFloat t_divider = UINT16_MAX;
    NSColor* t_initial_color = [NSColor colorWithCalibratedRed:(CGFloat)p_color.red / t_divider
                                                         green:(CGFloat)p_color.green / t_divider
                                                          blue:(CGFloat)p_color.blue / t_divider
                                                         alpha:1];
    [t_colorPicker setColor:t_initial_color];
    
    NSView* t_pickerView = [t_colorPicker contentView];
    
    s_color_dialog_result = kOXTPlatformDialogResultContinue;
    s_color_dialog_delegate = [[OXTColorPanelDelegate alloc] initWithColorPanel:t_colorPicker
                                                                                       contentView:t_pickerView];
    
    // Set the color picker attributes
    [t_colorPicker setStyleMask:[t_colorPicker styleMask] & ~NSWindowStyleMaskClosable];
    [t_colorPicker setDelegate: s_color_dialog_delegate];
    
    // Make the colour picker the first window.
    // as modal mode breaks the color picker
    //[NSApp runModalForWindow: t_colorPicker];
    [t_colorPicker makeKeyAndOrderFront:t_colorPicker];
	OXTMacPlatformApplicationBecomePseudoModalFor(t_colorPicker);
}

OXTPlatformDialogResult OXTPlatformEndColorDialog(OXTColor& r_color)
{
    // SN-2014-10-20: [[ Bug 13628 ]] Deallocate the delegate in case we don't continue
    if (s_color_dialog_result != kOXTPlatformDialogResultContinue)
    {
        if (s_color_dialog_result == kOXTPlatformDialogResultSuccess)
            r_color = s_color_dialog_color;

		OXTMacPlatformApplicationBecomePseudoModalFor(nil);
    
        [s_color_dialog_delegate closePanel];
        [s_color_dialog_delegate release];

        s_color_dialog_delegate = NULL;
    }
    
	return s_color_dialog_result;
}

////////////////////////////////////////////////////////////////////////////////
