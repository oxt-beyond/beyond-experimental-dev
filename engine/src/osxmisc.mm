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

#include "osxprefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "globals.h"
#include "stacklst.h"
#include "stack.h"
#include "text.h"
#include "button.h"
#include "hc.h"
#include "osspec.h"
#include "util.h"
#include "mode.h"

#include "osxtheme.h"

#include "resolution.h"

#import <AppKit/AppKit.h>

////////////////////////////////////////////////////////////////////////////////
//
//  REFACTORED FROM TEXT.CPP
//
//static TextToUnicodeInfo fetch_unicode_info(TextEncoding p_encoding)
//{
//	static UnicodeInfoRecord *s_records = NULL;
//	
//	UnicodeInfoRecord *t_previous, *t_current;
//	for(t_previous = NULL, t_current = s_records; t_current != NULL; t_previous = t_current, t_current = t_current -> next)
//		if (t_current -> encoding == p_encoding)
//			break;
//			
//	if (t_current == NULL)
//	{
//		UnicodeMapping t_mapping;
//		t_mapping . unicodeEncoding = CreateTextEncoding(kTextEncodingUnicodeDefault, kUnicodeNoSubset, kUnicode16BitFormat);
//		t_mapping . otherEncoding = CreateTextEncoding(p_encoding, kTextEncodingDefaultVariant, kTextEncodingDefaultFormat);
//		t_mapping . mappingVersion = kUnicodeUseLatestMapping;
//		
//		TextToUnicodeInfo t_info;
//		OSErr t_err;
//		t_err = CreateTextToUnicodeInfo(&t_mapping, &t_info);
//		if (t_err != noErr)
//			t_info = NULL;
//		
//		UnicodeInfoRecord *t_record;
//		t_record = new UnicodeInfoRecord;
//		t_record -> next = s_records;
//		t_record -> encoding = p_encoding;
//		t_record -> info = t_info;
//		s_records = t_record;
//		
//		return t_record -> info;
//	}
//	
//	if (t_previous != NULL)
//	{
//		t_previous -> next = t_current -> next;
//		t_current -> next = s_records;
//		s_records = t_current;
//	}
//	
//	return s_records -> info;
//}
//
//bool OXTSTextConvertToUnicode(OXTTextEncoding p_input_encoding, const void *p_input, uint4 p_input_length, void *p_output, uint4 p_output_length, uint4& r_used)
//{
//	if (p_input_length == 0)
//	{
//		r_used = 0;
//		return true;
//	}
//
//	int4 t_encoding;
//	t_encoding = -1;
//	
//	if (p_input_encoding >= kOXTTextEncodingWindowsNative)
//	{
//		struct { uint4 codepage; int4 encoding; } s_codepage_map[] =
//		{
//			{437, kTextEncodingDOSLatinUS },
//			{850, kTextEncodingDOSLatinUS },
//			{932, kTextEncodingDOSJapanese },
//			{949, kTextEncodingDOSKorean },
//			{1361, kTextEncodingWindowsKoreanJohab },
//			{936, kTextEncodingDOSChineseSimplif },
//			{950, kTextEncodingDOSChineseTrad },
//			{1253, kTextEncodingWindowsGreek },
//			{1254, kTextEncodingWindowsLatin5 },
//			{1258, kTextEncodingWindowsVietnamese },
//			{1255, kTextEncodingWindowsHebrew },
//			{1256, kTextEncodingWindowsArabic },
//			{1257, kTextEncodingWindowsBalticRim },
//			{1251, kTextEncodingWindowsCyrillic },
//			{874, kTextEncodingDOSThai },
//			{1250, kTextEncodingWindowsLatin2 },
//			{1252, kTextEncodingWindowsLatin1 }
//		};
//		
//		for(uint4 i = 0; i < sizeof(s_codepage_map) / sizeof(s_codepage_map[0]); ++i)
//			if (s_codepage_map[i] . codepage == p_input_encoding - kOXTTextEncodingWindowsNative)
//			{
//				t_encoding = s_codepage_map[i] . encoding;
//				break;
//			}
//			
//		// MW-2008-03-24: [[ Bug 6187 ]] RTF parser doesn't like ansicpg1000
//		if (t_encoding == -1 && (p_input_encoding - kOXTTextEncodingWindowsNative >= 10000))
//			t_encoding = p_input_encoding - kOXTTextEncodingWindowsNative - 10000;
//			
//	}
//	else if (p_input_encoding >= kOXTTextEncodingMacNative)
//		t_encoding = p_input_encoding - kOXTTextEncodingMacNative;
//	
//	TextToUnicodeInfo t_info;
//	t_info = fetch_unicode_info(t_encoding);
//	
//	if (t_info == NULL)
//	{
//		r_used = 0;
//		return true;
//	}
//	
//	ByteCount t_source_read, t_unicode_length;
//	if (ConvertFromTextToUnicode(t_info, p_input_length, p_input, 0, 0, (ByteOffset *)NULL, (ItemCount *)NULL, NULL, p_output_length, &t_source_read, &t_unicode_length, (UniChar *)p_output) != noErr)
//	{
//		r_used = 4 * p_input_length;
//		return false;
//	}
//
//	r_used = t_unicode_length;
//	
//	return true;
//}

////////////////////////////////////////////////////////////////////////////////
//
//  REFACTORED FROM STACKE.CPP
//


// OXT-Beyond: these two stay. What Apple names in their place (NSAnimationContext)
// is for changes that are made in one go, and between these the run loop may run.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

void OXTMacDisableScreenUpdates(void)
{
    NSDisableScreenUpdates();
}

void OXTMacEnableScreenUpdates(void)
{
	NSEnableScreenUpdates();
}

#pragma clang diagnostic pop

////////////////////////////////////////////////////////////////////////////////
//
//  REFACTORED FROM HC.CPP 
//

// OXT-Beyond: the Resource Manager stays, as for getResource (dskmac.cpp). Nothing
// that Apple has reads single resources.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

IO_stat OXTHcstak::macreadresources(void)
{		//on MAC, read resources in MAC stack directly, by opening stack's resource fork
	ResFileRefNum resFileRefNum;
	
    OXTAutoStringRef t_path;
    OXTAutoStringRef t_error;
    /* UNCHECKED */ OXTStringCreateWithCString(name, &t_path);
	// This returns true even when it fails, with the reason in t_error: a
	// stack with no resource fork has no icons, cursors or sounds to read.
	if (!OXTS_mac_openresourcefile_with_path(*t_path, fsRdPerm, false, resFileRefNum, &t_error)
	    || *t_error != nil)
		return IO_NORMAL;
	
	ResourceCount rtypeCount = Count1Types(); //get the # of total resource types in current res file
	for (ResourceIndex i = 1; i <= rtypeCount; i++)
	{
		ResType rtype;   //resource type
		Get1IndType(&rtype, i); //get each resource type
		if (rtype == 'ICON' || rtype == 'CURS' || rtype == 'snd ')
		{ //only want Icons, Cursors and Sound resources
			short resCount = Count1Resources(rtype); //get the # of resources of the specific type
			short j;
			Handle hres; //resource handle
			for (j=1; j <= resCount; j++)
			{ //loop through each resource of specific type
				hres = Get1IndResource(rtype, j);
				if (hres == NULL)
					continue;
				uint2 id;
				Str255 resname;
				GetResInfo(hres, (short *)&id, &rtype, resname);

                OXTAutoStringRef t_resname_string;
                OXTNewAutoNameRef t_resname;
                if (!OXTStringCreateWithPascalString(resname, &t_resname_string)
                    || !OXTNameCreate(*t_resname_string, &t_resname))
                    return IO_ERROR;
                
				HLock(hres);
				if (rtype == 'ICON')
				{
					OXTHcbmap *newicon = new OXTHcbmap;
					newicon->appendto(icons);
					newicon->icon(id, *t_resname, *hres, (uint4)GetHandleSize(hres));
				}
				else if (rtype == 'CURS')
				{
					OXTHcbmap *newcurs = new OXTHcbmap;
					newcurs->appendto(cursors);
					newcurs->cursor(id, *t_resname, *hres, (uint4)GetHandleSize(hres));
				}
				else if (rtype == 'snd ')
				{
					OXTHcsnd *newsnd = new OXTHcsnd;
					if (newsnd->import(id, *t_resname, *hres, (uint4)GetHandleSize(hres)))
						newsnd->appendto(snds);
						else
							delete newsnd;
				}
				HUnlock(hres);
			} //for
		} //if (rtype =='ICON'
	}
	OXTS_mac_closeresourcefile(resFileRefNum);
	
	return IO_NORMAL;
}

#pragma clang diagnostic pop
