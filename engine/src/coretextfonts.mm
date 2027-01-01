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

#include "globdefs.h"
#include "filedefs.h"
#include "parsedef.h"
#include "objdefs.h"


#include "util.h"
#include "globals.h"
#include "osspec.h"

#include "prefix.h"

#import <ApplicationServices/ApplicationServices.h>
#import <AppKit/NSFont.h>


static void* coretext_font_create_system(uint32_t p_size)
{
    return [[NSFont systemFontOfSize: p_size] retain];
}

static void* coretext_font_create_content(uint32_t p_size)
{
    return [[NSFont controlContentFontOfSize: p_size] retain];
}

static void* coretext_font_create_menu(uint32_t p_size)
{
    return [[NSFont menuFontOfSize: p_size] retain];
}

static void* coretext_font_create_message(uint32_t p_size)
{
    return [[NSFont messageFontOfSize: p_size] retain];
}

static void* coretext_font_create_tooltip(uint32_t p_size)
{
    return [[NSFont toolTipsFontOfSize: p_size] retain];
}

static void* coretext_font_create_user(uint32_t p_size)
{
    return [[NSFont userFontOfSize: p_size] retain];
}


// OXT-Beyond: font faces by name (neville, openxtalk.org p=27108; LiveCode
//   bugs 21804 and 10650).

// A descriptor that matches a font only when every attribute given matches
// (nil when no font does); the caller releases it.
static CTFontDescriptorRef coretext_match_exactly(CFStringRef p_family, CFStringRef p_style, CFStringRef p_name)
{
    NSMutableDictionary *t_attributes = [NSMutableDictionary dictionary];
    NSMutableSet *t_mandatory = [NSMutableSet set];
    if (p_family != NULL)
    {
        [t_attributes setObject: (NSString *)p_family forKey: (NSString *)kCTFontFamilyNameAttribute];
        [t_mandatory addObject: (NSString *)kCTFontFamilyNameAttribute];
    }
    if (p_style != NULL)
    {
        [t_attributes setObject: (NSString *)p_style forKey: (NSString *)kCTFontStyleNameAttribute];
        [t_mandatory addObject: (NSString *)kCTFontStyleNameAttribute];
    }
    if (p_name != NULL)
    {
        [t_attributes setObject: (NSString *)p_name forKey: (NSString *)kCTFontNameAttribute];
        [t_mandatory addObject: (NSString *)kCTFontNameAttribute];
    }

    CTFontDescriptorRef t_descriptor;
    t_descriptor = CTFontDescriptorCreateWithAttributes((CFDictionaryRef)t_attributes);
    if (t_descriptor == NULL)
        return NULL;

    CTFontDescriptorRef t_match;
    t_match = CTFontDescriptorCreateMatchingFontDescriptor(t_descriptor, (CFSetRef)t_mandatory);
    CFRelease(t_descriptor);
    return t_match;
}

// The face a name made of a family and one of its style names names
// ("Avenir Next Ultra Light Italic"), when the name is no font's name and no
// family's: so a name that found a font before finds the same font. The
// longest family the name begins with is tried first. nil for any other name;
// the caller releases it.
static CTFontDescriptorRef coretext_find_face(CFStringRef p_name)
{
    NSString *t_name = (NSString *)p_name;
    if ([t_name length] == 0)
        return NULL;

    CTFontDescriptorRef t_found;
    t_found = coretext_match_exactly(NULL, NULL, p_name);
    if (t_found == NULL)
        t_found = coretext_match_exactly(p_name, NULL, NULL);
    if (t_found != NULL)
    {
        CFRelease(t_found);
        return NULL;
    }

    NSRange t_space = [t_name rangeOfString: @" " options: NSBackwardsSearch];
    while (t_space . location != NSNotFound && t_space . location > 0)
    {
        NSString *t_family = [t_name substringToIndex: t_space . location];
        NSString *t_style = [t_name substringFromIndex: t_space . location + 1];
        if ([t_style length] > 0)
        {
            t_found = coretext_match_exactly((CFStringRef)t_family, (CFStringRef)t_style, NULL);
            if (t_found != NULL)
                return t_found;
        }
        t_space = [t_name rangeOfString: @" " options: NSBackwardsSearch range: NSMakeRange(0, t_space . location)];
    }
    return NULL;
}

static void *coretext_font_create_with_name_and_size(OXTStringRef p_name, uint32_t p_size)
{
	/*CFStringRef t_name;
	t_name = CFStringCreateWithCString(NULL, p_name, kCFStringEncodingMacRoman);
	
	CTFontRef t_font;
    t_font = NULL;
    
    if (t_name != NULL)
    {
        t_font = CTFontCreateWithName(t_name, p_size, NULL);
        CFRelease(t_name);
    }
    
	return (void *)t_font;*/
    
    bool t_success;
    t_success = true;

    // On OSX, use the special "system" and "user" fonts where requested. OSX
    // doesn't actually let you get the display-optimised fonts by name (in
    // particular, the optimised Helvetica Neue and San Fransisco fonts).
    if (OXTStringIsEqualTo(p_name, OXTNameGetString(OXTN_font_system), kOXTStringOptionCompareCaseless))
        return coretext_font_create_system(p_size);
    if (OXTStringIsEqualTo(p_name, OXTNameGetString(OXTN_font_usertext), kOXTStringOptionCompareCaseless))
        return coretext_font_create_user(p_size);
    if (OXTStringIsEqualTo(p_name, OXTNameGetString(OXTN_font_content), kOXTStringOptionCompareCaseless))
        return coretext_font_create_content(p_size);
    if (OXTStringIsEqualTo(p_name, OXTNameGetString(OXTN_font_menutext), kOXTStringOptionCompareCaseless))
        return coretext_font_create_menu(p_size);
    if (OXTStringIsEqualTo(p_name, OXTNameGetString(OXTN_font_message), kOXTStringOptionCompareCaseless))
        return coretext_font_create_message(p_size);
    if (OXTStringIsEqualTo(p_name, OXTNameGetString(OXTN_font_tooltip), kOXTStringOptionCompareCaseless))
        return coretext_font_create_tooltip(p_size);
    
    // SN-2015-02-16: [[ iOS Font mapping ]] On iOS, try to fetch the mapped
    //  if one exists.
    //  Defaults to the given name if no one matches, or on MacOS
    OXTAutoStringRef t_mapped_name;
    
        t_mapped_name = p_name;
    
    OXTAutoStringRefAsCFString t_cf_name;
    t_success = t_cf_name . Lock(*t_mapped_name);

    // OXT-Beyond: a family and one of its style names (as fontNames("faces")
    //   lists a face whose own name another face shares) is that face
    if (t_success)
    {
        NSAutoreleasePool *t_pool = [[NSAutoreleasePool alloc] init];
        CTFontDescriptorRef t_face;
        t_face = coretext_find_face(*t_cf_name);
        [t_pool release];
        if (t_face != NULL)
        {
            CTFontRef t_face_font;
            t_face_font = CTFontCreateWithFontDescriptor(t_face, p_size, NULL);
            CFRelease(t_face);
            if (t_face_font != NULL)
                return (void *)t_face_font;
        }
    }
    
    CFDictionaryRef t_attributes;
    t_attributes = NULL;
    if (t_success)
    {
        // MW-2014-07-23: [[ Bug 12426 ]] Only specify the 'name' attribute in the font descriptor
        //   otherwise things don't work correctly on iOS. It seems going via a descriptor stops
        //   the warning on 10.9.
        //
        // Updated the font creation routine to use font descriptors. Though CTFontCreateWithName worked,
        // it logged warnings (on 10.9) whenever it was passed a non-postscript font name. Hopefully using
        // the display name first in the descriptor will remove the warnings but still keep the fall back behaviour.
        CFStringRef t_keys[] =
        {
//            kCTFontDisplayNameAttribute,
            kCTFontNameAttribute,
//            kCTFontFamilyNameAttribute,
        };
        CFTypeRef t_values[] = {
            //*t_cf_name,
            *t_cf_name,
            //*t_cf_name,
        };
        t_attributes = CFDictionaryCreate(NULL,
                                          (const void **)&t_keys, (const void **)&t_values,
                                          sizeof(t_keys) / sizeof(t_keys[0]),
                                          &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        t_success = t_attributes != NULL;
    }
    
    CTFontDescriptorRef t_descriptor;
    t_descriptor = NULL;
    if (t_success)
    {
        t_descriptor = CTFontDescriptorCreateWithAttributes(t_attributes);
        t_success = t_descriptor != NULL;
    }

    CTFontRef t_font;
    t_font = NULL;
    if (t_success)
        t_font = CTFontCreateWithFontDescriptor(t_descriptor, p_size, NULL);

    if (t_descriptor != NULL)
        CFRelease(t_descriptor);
    if (t_attributes != NULL)
        CFRelease(t_attributes);
    
    return (void *)t_font;
}

void *coretext_font_create_with_name_size_and_style(OXTStringRef p_name, uint32_t p_size, bool p_bold, bool p_italic)
{
    CTFontRef t_base_font;
    t_base_font = (CTFontRef)coretext_font_create_with_name_and_size(p_name, p_size);
	
	CTFontRef t_font;
	t_font = NULL;
    
    // Common traits for all fonts
    CTFontSymbolicTraits t_traits = kCTFontColorGlyphsTrait;
    CTFontSymbolicTraits t_excluded_traits = 0;
    
    if (p_bold)
        t_traits |= kCTFontBoldTrait;
    if (p_italic)
        t_traits |= kCTFontItalicTrait;
    
    while (t_font == nil)
    {
        CTFontSymbolicTraits t_effective = t_traits & ~t_excluded_traits;
        
        t_font = CTFontCreateCopyWithSymbolicTraits(t_base_font, p_size, NULL,t_effective, t_effective);
        
        // Start removing requested traits if they can't be satisfied
        if (t_font == nil)
        {
            if (t_effective & kCTFontColorGlyphsTrait)
                t_excluded_traits |= kCTFontColorGlyphsTrait;
            else if (t_effective & kCTFontItalicTrait)
                t_excluded_traits |= kCTFontItalicTrait;
            else if (t_effective & kCTFontBoldTrait)
                t_excluded_traits |= kCTFontBoldTrait;
            else
                break;
        }
    }
    
	if (t_font != t_base_font && t_base_font != NULL)
		CFRelease(t_base_font);
    
	return (void *)t_font;
}

bool coretext_font_destroy(void *p_font)
{
    if (p_font != NULL)
        CFRelease((CTFontRef) p_font);
    
    return true;
}


bool coretext_font_get_metrics(void *p_font, float& r_ascent, float& r_descent, float& r_leading, float& r_xheight)
{
    r_ascent = CTFontGetAscent((CTFontRef) p_font);
    r_descent = CTFontGetDescent((CTFontRef) p_font);
    r_leading = CTFontGetLeading((CTFontRef) p_font);
    r_xheight = CTFontGetXHeight((CTFontRef) p_font);

    return true;
}

bool coretext_get_font_names(OXTListRef &r_names)
{
    CTFontCollectionRef t_fonts;
    t_fonts = CTFontCollectionCreateFromAvailableFonts(NULL);
    
    CFArrayRef t_descriptors;
    t_descriptors = CTFontCollectionCreateMatchingFontDescriptors(t_fonts);
    
    OXTAutoListRef t_names;
    OXTListCreateMutable('\n', &t_names);
    
    char t_cstring_font_name[256];
    bool t_success;
    t_success = true;
    
    for(CFIndex i = 0; t_success && i < CFArrayGetCount(t_descriptors); i++)
    {
        CTFontDescriptorRef t_font;
		t_font = (CTFontDescriptorRef)CFArrayGetValueAtIndex(t_descriptors, i);
		
        CFStringRef t_font_name;
        t_font_name = (CFStringRef)CTFontDescriptorCopyAttribute(t_font, kCTFontDisplayNameAttribute);
        
		if (t_font_name != NULL && CFStringGetCString(t_font_name, t_cstring_font_name, 256, kCFStringEncodingMacRoman) &&
                t_cstring_font_name[0] != '%' && t_cstring_font_name[0] != '.')
			t_success = OXTListAppendCString(*t_names, t_cstring_font_name);
        
        if (t_font_name != NULL)
            CFRelease(t_font_name);
    }
    
    if (t_descriptors != NULL)
        CFRelease(t_descriptors);
    if (t_fonts != NULL)
        CFRelease(t_fonts);
    
    if (t_success)
        t_success = OXTListCopy(*t_names, r_names);
    return t_success;
}

static NSString *coretext_copy_attribute_string(CTFontDescriptorRef p_descriptor, CFStringRef p_attribute)
{
    CFTypeRef t_value;
    t_value = CTFontDescriptorCopyAttribute(p_descriptor, p_attribute);
    if (t_value == NULL)
        return nil;
    if (CFGetTypeID(t_value) != CFStringGetTypeID())
    {
        CFRelease(t_value);
        return nil;
    }
    return [(NSString *)t_value autorelease];
}

static bool coretext_list_from_names(NSArray *p_names, OXTListRef &r_list)
{
    OXTAutoListRef t_list;
    if (!OXTListCreateMutable('\n', &t_list))
        return false;
    for (NSString *t_name in p_names)
    {
        OXTAutoStringRef t_string;
        if (!OXTStringCreateWithCFStringRef((CFStringRef)t_name, &t_string) ||
            !OXTListAppend(*t_list, *t_string))
            return false;
    }
    return OXTListCopy(*t_list, r_list);
}

// fontNames("faces"): every family, and every face by its display name; a
// face whose display name another face of the font shares (the faces a font
// file holds as variations, which fontNames lists as the font's name twice)
// by its family and style names, which coretext_find_face finds. Sorted,
// with no name twice.
bool coretext_get_font_face_names(OXTListRef &r_names)
{
    NSAutoreleasePool *t_pool = [[NSAutoreleasePool alloc] init];

    CTFontCollectionRef t_fonts;
    t_fonts = CTFontCollectionCreateFromAvailableFonts(NULL);
    CFArrayRef t_descriptors = NULL;
    if (t_fonts != NULL)
        t_descriptors = CTFontCollectionCreateMatchingFontDescriptors(t_fonts);

    NSMutableArray *t_faces = [NSMutableArray array];
    NSCountedSet *t_display_names = [NSCountedSet set];
    CFIndex t_count = t_descriptors != NULL ? CFArrayGetCount(t_descriptors) : 0;
    for (CFIndex i = 0; i < t_count; i++)
    {
        CTFontDescriptorRef t_font = (CTFontDescriptorRef)CFArrayGetValueAtIndex(t_descriptors, i);
        NSString *t_display = coretext_copy_attribute_string(t_font, kCTFontDisplayNameAttribute);
        NSString *t_family = coretext_copy_attribute_string(t_font, kCTFontFamilyNameAttribute);
        NSString *t_style = coretext_copy_attribute_string(t_font, kCTFontStyleNameAttribute);
        if (t_display == nil || [t_display length] == 0 ||
            [t_display hasPrefix: @"."] || [t_display hasPrefix: @"%"])
            continue;
        [t_display_names addObject: t_display];
        [t_faces addObject: [NSArray arrayWithObjects: t_display,
                             t_family != nil ? t_family : @"",
                             t_style != nil ? t_style : @"", nil]];
    }

    NSMutableSet *t_names = [NSMutableSet set];
    for (NSArray *t_face in t_faces)
    {
        NSString *t_display = [t_face objectAtIndex: 0];
        NSString *t_family = [t_face objectAtIndex: 1];
        NSString *t_style = [t_face objectAtIndex: 2];
        if ([t_family length] > 0 && ![t_family hasPrefix: @"."])
            [t_names addObject: t_family];
        if ([t_display_names countForObject: t_display] > 1 &&
            [t_family length] > 0 && [t_style length] > 0)
            [t_names addObject: [NSString stringWithFormat: @"%@ %@", t_family, t_style]];
        else
            [t_names addObject: t_display];
    }

    NSArray *t_sorted = [[t_names allObjects] sortedArrayUsingSelector: @selector(caseInsensitiveCompare:)];
    // No name twice, whatever its case
    NSMutableArray *t_unique = [NSMutableArray array];
    for (NSString *t_name in t_sorted)
        if ([t_unique count] == 0 || [[t_unique lastObject] caseInsensitiveCompare: t_name] != NSOrderedSame)
            [t_unique addObject: t_name];

    bool t_success = coretext_list_from_names(t_unique, r_names);

    if (t_descriptors != NULL)
        CFRelease(t_descriptors);
    if (t_fonts != NULL)
        CFRelease(t_fonts);
    [t_pool release];
    return t_success;
}

// fontStyles(name, size, "faces"): the style names of the faces of the
// family the name is, or of the family of the font it names.
bool coretext_get_font_faces(OXTStringRef p_name, OXTListRef &r_faces)
{
    NSAutoreleasePool *t_pool = [[NSAutoreleasePool alloc] init];

    OXTAutoStringRefAsCFString t_cf_name;
    if (!t_cf_name . Lock(p_name))
    {
        [t_pool release];
        return false;
    }

    NSString *t_family = nil;
    CTFontDescriptorRef t_match = coretext_match_exactly(*t_cf_name, NULL, NULL);
    if (t_match == NULL)
        t_match = coretext_match_exactly(NULL, NULL, *t_cf_name);
    if (t_match == NULL)
        t_match = coretext_find_face(*t_cf_name);
    if (t_match != NULL)
    {
        t_family = coretext_copy_attribute_string(t_match, kCTFontFamilyNameAttribute);
        CFRelease(t_match);
    }

    NSMutableArray *t_styles = [NSMutableArray array];
    if (t_family != nil)
    {
        NSDictionary *t_attributes = [NSDictionary dictionaryWithObject: t_family forKey: (NSString *)kCTFontFamilyNameAttribute];
        NSSet *t_mandatory = [NSSet setWithObject: (NSString *)kCTFontFamilyNameAttribute];
        CTFontDescriptorRef t_descriptor = CTFontDescriptorCreateWithAttributes((CFDictionaryRef)t_attributes);
        CFArrayRef t_faces = NULL;
        if (t_descriptor != NULL)
        {
            t_faces = CTFontDescriptorCreateMatchingFontDescriptors(t_descriptor, (CFSetRef)t_mandatory);
            CFRelease(t_descriptor);
        }
        CFIndex t_count = t_faces != NULL ? CFArrayGetCount(t_faces) : 0;
        for (CFIndex i = 0; i < t_count; i++)
        {
            NSString *t_style = coretext_copy_attribute_string((CTFontDescriptorRef)CFArrayGetValueAtIndex(t_faces, i), kCTFontStyleNameAttribute);
            if (t_style != nil && [t_style length] > 0 && ![t_styles containsObject: t_style])
                [t_styles addObject: t_style];
        }
        if (t_faces != NULL)
            CFRelease(t_faces);
    }

    bool t_success = coretext_list_from_names(t_styles, r_faces);
    [t_pool release];
    return t_success;
}

bool core_text_get_font_styles(OXTStringRef p_name, uint32_t p_size, OXTListRef &r_styles)
{    
    CTFontRef t_font_family;
    t_font_family = (CTFontRef)coretext_font_create_with_name_and_size(p_name, p_size);
    
    OXTAutoListRef t_styles;
    bool t_success;
    t_success = OXTListCreateMutable('\n', &t_styles);
	
	if (t_success && t_font_family != NULL)
	{
		CTFontSymbolicTraits t_traits;
		t_traits = CTFontGetSymbolicTraits(t_font_family);
		
		t_success = OXTListAppendCString(*t_styles, "plain");
        
		if (t_success && t_traits & kCTFontBoldTrait)
			t_success = OXTListAppendCString(*t_styles, "bold");
		
		if (t_success && t_traits & kCTFontItalicTrait)
			t_success = OXTListAppendCString(*t_styles, "italic");
        
		if (t_success && t_traits & kCTFontBoldTrait && t_traits & kCTFontItalicTrait)
			t_success = OXTListAppendCString(*t_styles, "bold-italic");
	}
	
    if (t_font_family != NULL)
        CFRelease(t_font_family);
    
    if (t_success)
        t_success = OXTListCopy(*t_styles, r_styles);
    
    return t_success;
}

bool coretext_font_load_from_path(OXTStringRef p_path, bool p_globally)
{
    bool t_success;
    t_success = true;
    
    OXTAutoStringRefAsCFString t_cf_path;
    t_success = t_cf_path . Lock(p_path);
    
    CFURLRef t_font_url;
    t_font_url = NULL;
    if (t_success)
    {
        t_font_url = CFURLCreateWithFileSystemPath(NULL, *t_cf_path, kCFURLPOSIXPathStyle, false);
        t_success = t_font_url != NULL;
    }
    
    if (t_success)
    {
        CTFontManagerScope t_scope;
        if (p_globally)
            t_scope = kCTFontManagerScopeUser;
        else
            t_scope = kCTFontManagerScopeProcess;
        t_success = CTFontManagerRegisterFontsForURL(t_font_url, t_scope, NULL);
    }
    
    if (t_font_url != NULL)
        CFRelease(t_font_url);
    
    return t_success;
}

bool coretext_font_unload(OXTStringRef p_path, bool p_globally)
{
    bool t_success;
    t_success = true;
    
    OXTAutoStringRefAsCFString t_cf_path;
    t_success = t_cf_path . Lock(p_path);
    
    CFURLRef t_font_url;
    t_font_url = NULL;
    if (t_success)
    {
        t_font_url = CFURLCreateWithFileSystemPath(NULL, *t_cf_path, kCFURLPOSIXPathStyle, false);
        t_success = t_font_url != NULL;
    }
    
    if (t_success)
    {
        CTFontManagerScope t_scope;
        if (p_globally)
            t_scope = kCTFontManagerScopeUser;
        else
            t_scope = kCTFontManagerScopeProcess;
        t_success = CTFontManagerUnregisterFontsForURL(t_font_url, t_scope, NULL);
    }
    
    if (t_font_url != NULL)
        CFRelease(t_font_url);
    
    return t_success;
}

void coretext_get_font_name(void *p_font, OXTNameRef& r_name)
{
    CFStringRef t_font_name;
    t_font_name = CTFontCopyDisplayName((CTFontRef)p_font);
    
    OXTAutoStringRef t_font_name_string;
    OXTStringCreateWithCFStringRef(t_font_name, &t_font_name_string);
    OXTNameCreate(*t_font_name_string, r_name);
}

uint32_t coretext_get_font_size(void *p_font)
{
    return CTFontGetSize((CTFontRef)p_font);
}
