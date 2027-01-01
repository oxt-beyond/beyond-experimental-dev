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
#include "currentstacks.h"
#include "templateobjects.h"
#include "handler.h"
#include "image.h"
#include "stack.h"

#include "mblsyntax.h"
#include "exec.h"

#include "foundation-chunk.h"

////////////////////////////////////////////////////////////////////////////////

enum 
{
    kOXTPickDate,
    kOXTPickTime,
    kOXTPickDateAndTime
};

////////////////////////////////////////////////////////////////////////////////

static OXTExecEnumTypeElementInfo _kOXTPickButtonTypeElementInfo[] =
{
	{ "cancel", kOXTPickButtonCancel, false },
	{ "done", kOXTPickButtonDone, false },
	{ "canceldone", kOXTPickButtonCancelAndDone, false },
};

static OXTExecEnumTypeInfo _kOXTPickButtonTypeTypeInfo =
{
	"Pick.ButtonType",
	sizeof(_kOXTPickButtonTypeElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTPickButtonTypeElementInfo
};

//////////

static OXTExecEnumTypeElementInfo _kOXTPickCameraSourceTypeElementInfo[] =
{
	{ "front", kOXTCameraSourceTypeFront, false },
	{ "rear", kOXTCameraSourceTypeRear, false },
	{ "unknown", kOXTCameraSourceTypeUnknown, true },
};

static OXTExecEnumTypeInfo _kOXTPickCameraSourceTypeTypeInfo =
{
	"Pick.CameraSourceType",
	sizeof(_kOXTPickCameraSourceTypeElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTPickCameraSourceTypeElementInfo
};

//////////

static OXTExecSetTypeElementInfo _kOXTPickCameraFeaturesElementInfo[] =
{
	{ "photo", kOXTCameraFeaturePhoto },
	{ "video", kOXTCameraFeatureVideo },
	{ "flash", kOXTCameraFeatureFlash },
};

static OXTExecSetTypeInfo _kOXTPickCameraFeaturesTypeInfo =
{
	"Pick.CameraFeatures",
	sizeof(_kOXTPickCameraFeaturesElementInfo) / sizeof(OXTExecSetTypeElementInfo),
	_kOXTPickCameraFeaturesElementInfo
};

//////////

static OXTExecSetTypeElementInfo _kOXTPickCamerasFeaturesElementInfo[] =
{
	{ "front photo", kOXTCamerasFeatureFrontPhoto },
	{ "front video", kOXTCamerasFeatureFrontVideo },
	{ "front flash", kOXTCamerasFeatureFrontFlash },
    { "rear photo", kOXTCamerasFeatureRearPhoto },
	{ "rear video", kOXTCamerasFeatureRearVideo },
	{ "rear flash", kOXTCamerasFeatureRearFlash },
};

static OXTExecSetTypeInfo _kOXTPickCamerasFeaturesTypeInfo =
{
	"Pick.CamerasFeatures",
	sizeof(_kOXTPickCamerasFeaturesElementInfo) / sizeof(OXTExecSetTypeElementInfo),
	_kOXTPickCamerasFeaturesElementInfo
};

//////////

static OXTExecSetTypeElementInfo _kOXTPickMediaTypesElementInfo[] =
{
	{ "podcasts", kOXTMediaTypePodcasts },
	{ "songs", kOXTMediaTypeSongs },
	{ "audiobooks", kOXTMediaTypeAudiobooks },
    { "movies", kOXTMediaTypeMovies },
	{ "musicvideos", kOXTMediaTypeMusicVideos },
	{ "tv", kOXTMediaTypeTv },
    { "videopodcasts", kOXTMediaTypeVideoPodcasts },
    { "anyAudio", kOXTMediaTypeAnyAudio },
    { "anyVideo", kOXTMediaTypeAnyVideo },
};

static OXTExecSetTypeInfo _kOXTPickMediaTypesTypeInfo =
{
	"Pick.MediaTypes",
	sizeof(_kOXTPickMediaTypesElementInfo) / sizeof(OXTExecSetTypeElementInfo),
	_kOXTPickMediaTypesElementInfo
};

//////////

static OXTExecEnumTypeElementInfo _kOXTPickPhotoSourceTypeElementInfo[] =
{
	{ "album", kOXTPhotoSourceTypeAlbum, false },
	{ "library", kOXTPhotoSourceTypeLibrary, false },
	{ "camera", kOXTPhotoSourceTypeCamera, false },
	{ "front camera", kOXTPhotoSourceTypeFrontCamera, false },
	{ "rear camera", kOXTPhotoSourceTypeRearCamera, false },
};

static OXTExecEnumTypeInfo _kOXTPickPhotoSourceTypeTypeInfo =
{
	"Pick.PhotoSourceType",
	sizeof(_kOXTPickPhotoSourceTypeElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTPickPhotoSourceTypeElementInfo
};

//////////

OXTExecEnumTypeInfo *kOXTPickButtonTypeTypeInfo = &_kOXTPickButtonTypeTypeInfo;
OXTExecEnumTypeInfo *kOXTPickCameraSourceTypeTypeInfo = &_kOXTPickCameraSourceTypeTypeInfo;
OXTExecSetTypeInfo *kOXTPickCameraFeaturesTypeInfo = &_kOXTPickCameraFeaturesTypeInfo;
OXTExecSetTypeInfo *kOXTPickCamerasFeaturesTypeInfo = &_kOXTPickCamerasFeaturesTypeInfo;
OXTExecSetTypeInfo *kOXTPickMediaTypesTypeInfo = &_kOXTPickMediaTypesTypeInfo;
OXTExecEnumTypeInfo *kOXTPickPhotoSourceTypeTypeInfo = &_kOXTPickPhotoSourceTypeTypeInfo;

//////////

void OXTPickDoPickDateTime(OXTExecContext& ctxt, OXTStringRef p_current, OXTStringRef p_start, OXTStringRef p_end, int32_t *p_step, OXTPickButtonType p_buttons, OXTRectangle p_button_rect, int p_which)
{
    OXTDateTime t_current;
    OXTDateTime *t_current_ptr;
    t_current_ptr = nil;
	
	// PM-2015-09-01: [[ Bug 15844 ]] Allow calling mobilePickDate with empty [, current] [, start] [, end] parameters
	// i.e. mobilePickDate "time",,,,10
    if (!OXTStringIsEmpty(p_current))
    {
        if (!OXTD_convert_to_datetime(ctxt, p_current, CF_UNDEFINED, CF_UNDEFINED, t_current))
            return;
        t_current_ptr = &t_current;
    }
    
    OXTDateTime t_start;
    OXTDateTime *t_start_ptr;
    t_start_ptr = nil;
    
    if (!OXTStringIsEmpty(p_start))
    {
        if (!OXTD_convert_to_datetime(ctxt, p_start, CF_UNDEFINED, CF_UNDEFINED, t_start))
            return;
        t_start_ptr = &t_start;
    }
    
    OXTDateTime t_end;
    OXTDateTime *t_end_ptr;
    t_end_ptr = nil;
    
    if (!OXTStringIsEmpty(p_end))
    {
        if (!OXTD_convert_to_datetime(ctxt, p_end, CF_UNDEFINED, CF_UNDEFINED, t_end))
            return;
        t_end_ptr = &t_end;
    }
    
    int32_t t_step;
    if (p_step != nil)
        t_step = *p_step;
    else
        t_step = 1;
    
    bool t_cancel_button, t_done_button;
    
    t_cancel_button = false;
    t_done_button = false;
    
    switch (p_buttons)
    {
        case kOXTPickButtonCancel:
            t_cancel_button = true;
            break;
        case kOXTPickButtonDone:
            t_done_button = true;
            break;
        case kOXTPickButtonCancelAndDone:
            t_cancel_button = true;
            t_done_button = true;
            break;
        case kOXTPickButtonNone:
        default:
            break;
    }
    
    OXTDateTime t_result;
    bool t_cancelled;
    t_cancelled = false;
    
    bool t_success;
    OXTAutoValueRef t_result_string;
    
    // SN-2014-12-03: [[ Bug 14120 ]] If the picker has been cancelled, we should not try to convert the uninitialised t_result.
    switch (p_which)
    {
    case kOXTPickDate:
            t_success = (OXTSystemPickDate(t_current_ptr, t_start_ptr, t_end_ptr, t_cancel_button, t_done_button, &t_result, t_cancelled, p_button_rect)
                         && (t_cancelled || OXTD_convert_from_datetime(ctxt, t_result, CF_DATE, CF_UNDEFINED, &t_result_string)));
        break;
    case kOXTPickTime:
            t_success = (OXTSystemPickTime(t_current_ptr, t_start_ptr, t_end_ptr, t_step, t_cancel_button, t_done_button, &t_result, t_cancelled, p_button_rect)
                         && (t_cancelled || OXTD_convert_from_datetime(ctxt, t_result, CF_TIME, CF_UNDEFINED, &t_result_string)));
        break;
    case kOXTPickDateAndTime:
            t_success = (OXTSystemPickDateAndTime(t_current_ptr, t_start_ptr, t_end_ptr, t_step, t_cancel_button, t_done_button, &t_result, t_cancelled, p_button_rect)
                         && (t_cancelled || OXTD_convert_from_datetime(ctxt, t_result, CF_DATE, CF_TIME, &t_result_string)));
        break;
    default:
        OXTUnreachable();
    }
    
    if (t_success)
    {
        if (t_cancelled)
            ctxt.SetTheResultToStaticCString("cancel");
        else
            ctxt . SetTheResultToValue(*t_result_string);
        return;
    }
    
    ctxt . SetTheResultToEmpty();
}

void OXTPickExecPickDate(OXTExecContext& ctxt, OXTStringRef p_current, OXTStringRef p_start, OXTStringRef p_end, intenum_t p_buttons, OXTRectangle p_button_rect)
{
    OXTPickDoPickDateTime(ctxt, p_current, p_start, p_end, nil, (OXTPickButtonType)p_buttons, p_button_rect, kOXTPickDate);
}

void OXTPickExecPickTime(OXTExecContext &ctxt, OXTStringRef p_current, OXTStringRef p_start, OXTStringRef p_end, int32_t *p_step, intenum_t p_buttons, OXTRectangle p_button_rect)
{
    OXTPickDoPickDateTime(ctxt, p_current, p_start, p_end, p_step, (OXTPickButtonType)p_buttons, p_button_rect, kOXTPickTime);
}

void OXTPickExecPickDateAndTime(OXTExecContext &ctxt, OXTStringRef p_current, OXTStringRef p_start, OXTStringRef p_end, int32_t *p_step, intenum_t p_buttons, OXTRectangle p_button_rect)
{
    OXTPickDoPickDateTime(ctxt, p_current, p_start, p_end, p_step, (OXTPickButtonType)p_buttons, p_button_rect, kOXTPickDateAndTime);
}

void OXTPickExecPickOptionByIndex(OXTExecContext &ctxt, int p_chunk_type, OXTStringRef *p_option_lists, uindex_t p_option_list_count, uindex_t *p_initial_indices, uindex_t p_indices_count, bool p_use_hilite_type, bool p_use_picker, bool p_use_cancel, bool p_use_done, OXTRectangle p_button_rect)
{
    
    OXTAutoArray<OXTPickList> t_pick_lists;
    
    char_t t_delimiter;
    switch ((OXTChunkType)p_chunk_type)
    {
        // No access to the line/item delimiter set in the handler from the mobile-specific functions/commands
        // so following the old engine default values for them
        case kOXTChunkTypeItem:
            t_delimiter = ',';
            break;
        case kOXTChunkTypeWord:
        case kOXTChunkTypeLine:
            t_delimiter = '\n';
            break;
        default:
            OXTUnreachable();
    }
    uindex_t t_old_offset = 0;
    uindex_t t_new_offset = 0;
    
    bool t_success;
    t_success = true;
    
    for (uindex_t i = 0; i < p_option_list_count; i++)
    {
        OXTStringRef t_option;
        OXTPickList t_pick_list;
        OXTAutoArray<OXTStringRef> t_options;
        t_old_offset = 0;
        
        // (A list can have any number of them)
        bool t_is_last;
        t_is_last = false;
        while (t_success && !t_is_last)
        {
            t_is_last = !OXTStringFirstIndexOfChar(p_option_lists[i], t_delimiter, t_old_offset, kOXTCompareCaseless, t_new_offset);
            if (t_is_last)
                t_new_offset = OXTStringGetLength(p_option_lists[i]);

            t_success = OXTMemoryHasRoom() && OXTStringCopySubstring(p_option_lists[i], OXTRangeMakeMinMax(t_old_offset, t_new_offset), t_option);
            if (t_success && !t_options . Push(t_option))
            {
                OXTValueRelease(t_option);
                t_success = false;
            }
            
            t_old_offset = t_new_offset + 1;
        }
        
        t_options . Take(t_pick_list . options, t_pick_list . option_count);
        t_pick_list . initial = p_initial_indices[i];
        OXTMust(t_pick_lists . Push(t_pick_list));
    }
    
    bool t_cancelled;
    
    uindex_t *t_result = nil;
    uindex_t t_result_count = 0;
    
    // Open the picker and allow the user to select the options
    if (!t_success)
        ctxt . Throw();
    else
        t_success = OXTSystemPickOption(t_pick_lists . Ptr(), t_pick_lists . Size(), t_result, t_result_count, p_use_hilite_type, p_use_picker, p_use_cancel, p_use_done, t_cancelled, p_button_rect);
    
    ctxt.SetTheResultToEmpty();
    
    if (t_success)
    {
        if (t_cancelled)
        {
            // HC-2012-02-15 [[ BUG 9999 ]] Picker should return 0 if cancel was selected.
            ctxt . SetTheResultToNumber(0);
        }
        else
        {
            OXTAutoListRef t_indices;
            t_success = OXTListCreateMutable(',', &t_indices);
            for (uindex_t i = 0; i < t_result_count && t_success; i++)
            {
                OXTAutoStringRef t_index;
                t_success = OXTStringFormat(&t_index, "%u", t_result[i]);
                if (t_success)
                    t_success = OXTListAppend(*t_indices, *t_index);
            }
            OXTAutoStringRef t_string;
            if (t_success && OXTListCopyAsString(*t_indices, &t_string))
                ctxt . SetTheResultToValue(*t_string);
            else
                ctxt . Throw();
        }
    }
    
    // Free memory
    OXTMemoryDeleteArray(t_result);
    for (uindex_t i = 0; i < t_pick_lists . Size(); i++)
    {
        for (uindex_t j = 0; j < t_pick_lists[i] . option_count; j++)
            OXTValueRelease(t_pick_lists[i] . options[j]);
        OXTMemoryDeleteArray(t_pick_lists[i] . options);
    }
}

// pick [ "multiple" ] (podcast(s), song(s), audiobook(s), movie(s), musicvideo(s)) from library
void OXTPickExecPickMedia(OXTExecContext &ctxt, intset_t p_allowed_types, bool p_multiple)
{
    OXTAutoStringRef t_result;

    ctxt . SetTheResultToEmpty();

    if (OXTSystemPickMedia((OXTMediaType)p_allowed_types, p_multiple, &t_result))
        ctxt . SetTheResultToValue(*t_result);
}

void OXTPickGetSpecificCameraFeatures(OXTExecContext& ctxt, intenum_t p_source, intset_t& r_features)
{
    r_features = (intset_t)OXTSystemGetSpecificCameraFeatures((OXTCameraSourceType)p_source);
}

void OXTPickGetCameraFeatures(OXTExecContext& ctxt, intset_t& r_features)
{
    r_features = (intset_t)OXTSystemGetAllCameraFeatures();
}

void OXTPickExecPickPhotoAndResize(OXTExecContext& ctxt, intenum_t p_source, uinteger_t p_width, uinteger_t p_height)
{
    if (!OXTSystemCanAcquirePhoto((OXTPhotoSourceType)p_source))
    {
        ctxt . SetTheResultToStaticCString("source not available");
        return;
    }
    
    void *t_image_data = nil;
    size_t t_image_data_size;
    OXTAutoStringRef t_result;
    if (!OXTSystemAcquirePhoto((OXTPhotoSourceType)p_source, p_width, p_height, t_image_data, t_image_data_size, &t_result))
    {
        ctxt . SetTheResultToStaticCString("error");
        return;
    }
    
    if (t_image_data == nil)
    {
        ctxt . SetTheResultToValue(*t_result);
        return;
    }
    
    ctxt . SetTheResultToEmpty();
    
    OXTTemplatesGetImage()->setparent((OXTObject *)OXTDefaultStackGet() -> getcurcard());
    OXTImage *iptr = (OXTImage *)OXTTemplatesGetImage()->clone(False, OP_NONE, false);
    OXTTemplatesGetImage()->setparent(NULL);
    iptr -> attach(OP_CENTER, false);
    
    OXTAutoDataRef t_text;
    if (!OXTDataCreateWithBytes((const byte_t *)t_image_data, (uindex_t)t_image_data_size, &t_text))
    {
        ctxt . Throw();
        return;
    }
    iptr -> SetText(ctxt, *t_text);
}

void OXTPickExecPickPhoto(OXTExecContext& ctxt, intenum_t p_source)
{
    OXTPickExecPickPhotoAndResize(ctxt, p_source, 0, 0);
}

////////////////////////////////////////////////////////////////////////////////
