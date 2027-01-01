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

#ifndef __MBL_SYNTAX__
#define __MBL_SYNTAX__

#ifndef __OXT_EXEC__
#include "exec-context.h"
#endif

#ifndef __DATETIME__
#include "date.h"
#endif

///////////////////////////////////////////////////////////////////////////////
// from Camera module

enum OXTPhotoSourceType
{
	kOXTPhotoSourceTypeUnknown,
	kOXTPhotoSourceTypeAlbum,
	kOXTPhotoSourceTypeLibrary,
    kOXTPhotoSourceTypeCamera,
	kOXTPhotoSourceTypeFrontCamera,
	kOXTPhotoSourceTypeRearCamera,
};
/*
void OXTCameraExecAcquirePhotoAndResize(OXTExecContext& ctxt, OXTPhotoSourceType p_source, int32_t p_max_width, int32_t p_max_height);
void OXTCameraExecAcquirePhoto(OXTExecContext& ctxt, OXTPhotoSourceType p_photo);
*/
enum OXTCameraSourceType
{
	kOXTCameraSourceTypeUnknown,
	kOXTCameraSourceTypeFront,
	kOXTCameraSourceTypeRear,
};

enum
{
    kOXTCameraFeatureTypePhoto,
    kOXTCameraFeatureTypeVideo,
    kOXTCameraFeatureTypeFlash,
    kOXTCameraFeatureRearShift = 3,
};

typedef uint32_t OXTCameraFeaturesType;
enum
{
	kOXTCameraFeaturePhoto = 1 << kOXTCameraFeatureTypePhoto,
	kOXTCameraFeatureVideo = 1 << kOXTCameraFeatureTypeVideo,
	kOXTCameraFeatureFlash = 1 << kOXTCameraFeatureTypeFlash,
};

typedef uint32_t OXTCamerasFeaturesType;
enum
{
    kOXTCamerasFeatureFrontPhoto = 1 << kOXTCameraFeatureTypePhoto,
    kOXTCamerasFeatureFrontVideo = 1 << kOXTCameraFeatureTypeVideo,
    kOXTCamerasFeatureFrontFlash = 1 << kOXTCameraFeatureTypeFlash,
    kOXTCamerasFeatureRearPhoto = 1 << (kOXTCameraFeatureTypePhoto + kOXTCameraFeatureRearShift),
    kOXTCamerasFeatureRearVideo = 1 << (kOXTCameraFeatureTypeVideo + kOXTCameraFeatureRearShift),
    kOXTCamerasFeatureRearFlash = 1 << (kOXTCameraFeatureTypeFlash + kOXTCameraFeatureRearShift),
};

//void OXTCameraGetFeatures(OXTExecContext& ctxt, OXTCameraSourceType p_camera, char*& r_features);
OXTCameraFeaturesType OXTSystemGetSpecificCameraFeatures(OXTCameraSourceType p_source);
OXTCamerasFeaturesType OXTSystemGetAllCameraFeatures();

bool OXTSystemCanAcquirePhoto(OXTPhotoSourceType p_source);
bool OXTSystemAcquirePhoto(OXTPhotoSourceType p_source, int32_t p_max_width, int32_t p_max_height, void*& r_image_data, size_t& r_image_data_size, OXTStringRef& r_result);

///////////////////////////////////////////////////////////////////////////////
// from Sensor module

enum OXTSensorType
{
    kOXTSensorTypeUnknown,
    kOXTSensorTypeLocation,
    kOXTSensorTypeHeading,
    kOXTSensorTypeAcceleration,
    kOXTSensorTypeRotationRate,
};

///////////////////////////////////////////////////////////////////////////////
// from Busy Indicator

typedef uint32_t OXTBusyIndicatorType;
enum
{
	kOXTBusyIndicatorInLine,     // Provides a spinning wheel to the left with text on the right. The background is 50% translucent with bezeled edges      
	kOXTBusyIndicatorSquare,     // Provides a spinning wheel in the middle top and text underneth. The background is 50% translucent with bezeled edges
	kOXTBusyIndicatorKeyboard,   // Provides a spinning wheel in the middle of the keyboard and text underneth. The background is 50% translucent
};

void OXTBusyIndicatorExecStart (OXTExecContext& ctxt, OXTBusyIndicatorType p_indicator, const char *p_label);
void OXTBusyIndicatorExecStop (OXTExecContext& ctxt);

struct OXTLocation
{
	int32_t x; // The X location
    int32_t y; // The Y location
};

typedef uint32_t OXTActivityIndicatorType;
enum
{
	kOXTActivityIndicatorWhite,      // This is the default legacy version with no text or background
	kOXTActivityIndicatorWhiteLarge, // This is a legacy version with no text or background
	kOXTActivityIndicatorGray,       // This is a legacy version with no text or background
};

bool OXTSystemBusyIndicatorStart (intenum_t p_indicator, OXTStringRef p_label, int32_t p_opacity);
bool OXTSystemBusyIndicatorStop ();
bool OXTSystemActivityIndicatorStart (intenum_t p_indicator, integer_t p_location_x, integer_t p_location_y);
bool OXTSystemActivityIndicatorStop ();

///////////////////////////////////////////////////////////////////////////////
// from Dialog module

struct const_int32_array_t
{
    int32_t *elements;
    uint32_t length;
};

struct const_cstring_array_t
{
    char **elements;
    uint32_t length;
};

typedef uint32_t OXTMediaType;
enum
{
    kOXTUnknownMediaType = 0,
    kOXTMediaTypePodcasts =         1 << 0,
    kOXTMediaTypeSongs =            1 << 1,
    kOXTMediaTypeAudiobooks =       1 << 2,
    kOXTMediaTypeMovies =           1 << 3,
    kOXTMediaTypeMusicVideos =      1 << 4,
    kOXTMediaTypeTv =               1 << 5,
    kOXTMediaTypeVideoPodcasts =    1 << 6,
    kOXTMediaTypeAnyAudio =         kOXTMediaTypePodcasts + kOXTMediaTypeSongs + kOXTMediaTypeAudiobooks,
    kOXTMediaTypeAnyVideo =         kOXTMediaTypeMovies + kOXTMediaTypeMusicVideos + kOXTMediaTypeTv + kOXTMediaTypeVideoPodcasts,
};

typedef uint32_t OXTMediaScope;
enum
{
    kOXTunknownMediaScope,
    kOXTaudio,
    kOXTmedia,
};

///////////////////////////////////////////////////////////////////////////////
// from Alert

//void OXTBeepExec (OXTExecContext& ctxt);
//void OXTVibrateExec (OXTExecContext& ctxt);

///////////////////////////////////////////////////////////////////////////////
// from Local Notification

//void OXTLocalNotificationExec (OXTExecContext& p_ctxt, const char *p_alert_body, const char *p_alert_action, const char *p_user_info, OXTDateTime p_date, bool p_play_sound, int32_t p_badge_value);
//void OXTGetRegisteredNotificationsExec (OXTExecContext& p_ctxt);
//void OXTCancelLocalNotificationExec (OXTExecContext& p_ctxt, const char *t_alert_descriptor);
//void OXTCancelAllLocalNotificationsExec (OXTExecContext& p_ctxt);
//void OXTGetNotificationBadgeValueExec (OXTExecContext& p_ctxt);
//void OXTSetNotificationBadgeValueExec (OXTExecContext p_ctxt);

///////////////////////////////////////////////////////////////////////////////
// from Push Notification

//void OXTGetDeviceTokenExec (OXTExecContext& p_ctxt);

///////////////////////////////////////////////////////////////////////////////
// from Custom URL Schemes

//void OXTGetLaunchUrlExec (OXTExecContext& p_ctxt);

///////////////////////////////////////////////////////////////////////////////
// from Text Messaging

bool OXTSystemCanSendTextMessage();
bool OXTSystemComposeTextMessage(OXTStringRef p_recipients, OXTStringRef p_body);

///////////////////////////////////////////////////////////////////////////////
// from Sound module

enum OXTSoundChannelPlayType
{
	kOXTSoundChannelPlayNow,
	kOXTSoundChannelPlayNext,
	kOXTSoundChannelPlayLooping
};

enum OXTSoundChannelStatus
{
	kOXTSoundChannelStatusStopped,
	kOXTSoundChannelStatusPaused,
	kOXTSoundChannelStatusPlaying
};

// MM-2012-09-07: Added support for setting the category of the current audio session (how mute button is handled etc.
enum OXTSoundAudioCategory
{
    kOXTSoundAudioCategoryUnknown,
    kOXTSoundAudioCategoryAmbient,
    kOXTSoundAudioCategorySoloAmbient,
    kOXTSoundAudioCategoryPlayback,
    kOXTSoundAudioCategoryRecord,
    kOXTSoundAudioCategoryPlayAndRecord,
    kOXTSoundAudioCategoryAudioProcessing
};

bool OXTSystemSoundInitialize();
bool OXTSystemSoundFinalize();
bool OXTSystemPlaySoundOnChannel(OXTStringRef p_channel, OXTStringRef p_file, OXTSoundChannelPlayType p_type, OXTObjectHandle p_object);
bool OXTSystemStopSoundChannel(OXTStringRef p_channel);
bool OXTSystemPauseSoundChannel(OXTStringRef p_channel);
bool OXTSystemResumeSoundChannel(OXTStringRef p_channel);
bool OXTSystemDeleteSoundChannel(OXTStringRef p_channel);
bool OXTSystemSetSoundChannelVolume(OXTStringRef p_channel, int32_t p_volume);
bool OXTSystemSoundChannelVolume(OXTStringRef p_channel, int32_t& r_volume);
bool OXTSystemSoundChannelStatus(OXTStringRef p_channel, intenum_t& r_status);
bool OXTSystemSoundOnChannel(OXTStringRef p_channel, OXTStringRef &r_sound);
bool OXTSystemNextSoundOnChannel(OXTStringRef p_channel, OXTStringRef &r_sound);
bool OXTSystemListSoundChannels(OXTStringRef &r_channels);
bool OXTSystemSetAudioCategory(intenum_t p_category);


///////////////////////////////////////////////////////////////////////////////
// from Calendar

// (A text that isn't set is empty)
struct OXTCalendar
{
    OXTAutoStringRef mceventid;        //
    OXTAutoStringRef mctitle;          //                                     RW
    OXTAutoStringRef mcnote;           //                                     RW
    OXTAutoStringRef mclocation;       //                                     RW
    bool          mcalldayset = false; //
    bool          mcallday = false;    //                                     RW
    bool          mcstartdateset = false; //
    OXTDateTime    mcstartdate = {};    //                                     RW
    bool          mcenddateset = false; //
    OXTDateTime    mcenddate = {};      //                                     RW
    int           mcalert1 = 0;        //                                     RW
    int           mcalert2 = 0;        //                                     RW
    OXTAutoStringRef mcfrequency;      // EKReocurrenceFrequency              RW
    int           mcfrequencycount = 0; //                                     RW
    int           mcfrequencyinterval = 0; //                                  RW
    OXTAutoStringRef mccalendar;       //
};

//bool OXTParseParameters(OXTParameter*& p_parameters, const char *p_format, ...);
bool OXTCalendarToArrayData (OXTExecContext &r_ctxt, const OXTCalendar& p_contact, OXTArrayRef &r_result);
bool OXTArrayDataToCalendar (OXTArrayRef p_array, OXTCalendar& r_calendar);
bool OXTSystemShowEvent(OXTStringRef p_event_id, OXTStringRef& r_result);
bool OXTSystemCreateEvent(OXTStringRef& r_result);
bool OXTSystemUpdateEvent(OXTStringRef p_event_id, OXTStringRef& r_result);
bool OXTSystemGetEventData(OXTExecContext &r_ctxt, OXTStringRef p_event_id, OXTArrayRef& r_event_data);
bool OXTSystemRemoveEvent(OXTStringRef p_event_id, bool p_reocurring, OXTStringRef& r_event_id_deleted);
bool OXTSystemAddEvent(const OXTCalendar& p_new_calendar_data, OXTStringRef& r_result);
bool OXTSystemGetCalendarsEvent(OXTStringRef& r_result);
bool OXTSystemFindEvent(OXTDateTime p_start_date, OXTDateTime p_end_date, OXTStringRef& r_result);

///////////////////////////////////////////////////////////////////////////////
// from Ad module

class OXTAd;

enum OXTAdType {
    kOXTAdTypeUnknown,
	kOXTAdTypeBanner,
	kOXTAdTypeText,
	kOXTAdTypeFullscreen
};

struct OXTAdTopLeft {
    uint32_t x;
    uint32_t y;
};

bool OXTSystemInneractiveAdCreate(OXTExecContext &ctxt, OXTAd*& r_ad, OXTAdType p_type, uint32_t p_top_left_x, uint32_t p_top_left_y, uint32_t p_timeout, OXTArrayRef p_meta_data);

//void OXTAdExecRegisterWithInneractive(OXTExecContext& ctxt, const char *p_key);
//void OXTAdExecCreateAd(OXTExecContext& ctxt, const char *p_name, OXTAdType p_type, OXTAdTopLeft p_top_left, OXTVariableValue *p_meta_data);
//void OXTAdExecDeleteAd(OXTExecContext& ctxt, const char *p_name);
//
//bool OXTAdGetTopLeftOfAd(OXTExecContext& ctxt, const char *p_name, OXTAdTopLeft &r_top_left);
//bool OXTAdGetVisibleOfAd(OXTExecContext& ctxt, const char *p_name, bool &r_visible);
//bool OXTAdGetAds(OXTExecContext& ctxt, char*& r_ads);
//
//void OXTAdSetTopLeftOfAd(OXTExecContext& ctxt, const char *p_name, OXTAdTopLeft p_top_left);
//void OXTAdSetVisibleOfAd(OXTExecContext& ctxt, const char *p_name, bool p_visible);

///////////////////////////////////////////////////////////////////////////////
// from Orientation module

typedef enum
{
	ORIENTATION_UNKNOWN_BIT = 0,
    ORIENTATION_PORTRAIT_BIT = 1,
    ORIENTATION_PORTRAIT_UPSIDE_DOWN_BIT = 2,
    ORIENTATION_LANDSCAPE_RIGHT_BIT = 3,
    ORIENTATION_LANDSCAPE_LEFT_BIT = 4,
    ORIENTATION_FACE_UP_BIT = 5,
    ORIENTATION_FACE_DOWN_BIT = 6,
} OXTOrientation;

typedef enum
{
	ORIENTATION_UNKNOWN = 1 << ORIENTATION_UNKNOWN_BIT,
	ORIENTATION_PORTRAIT = 1 << ORIENTATION_PORTRAIT_BIT,
	ORIENTATION_PORTRAIT_UPSIDE_DOWN = 1 << ORIENTATION_PORTRAIT_UPSIDE_DOWN_BIT,
	ORIENTATION_LANDSCAPE_RIGHT = 1 << ORIENTATION_LANDSCAPE_RIGHT_BIT,
	ORIENTATION_LANDSCAPE_LEFT = 1 << ORIENTATION_LANDSCAPE_LEFT_BIT,
	ORIENTATION_FACE_UP = 1 << ORIENTATION_FACE_UP_BIT,
	ORIENTATION_FACE_DOWN = 1 << ORIENTATION_FACE_DOWN_BIT
} OXTOrientationSet;

void OXTSystemGetAllowedOrientations(uint32_t& r_orientations);
void OXTSystemSetAllowedOrientations(uint32_t p_orientations);
void OXTSystemGetOrientation(OXTOrientation& r_orientation);
void OXTSystemGetDeviceOrientation(OXTOrientation& r_orientation);
void OXTSystemLockOrientation();
void OXTSystemUnlockOrientation();
void OXTSystemGetOrientationLocked(bool &r_locked);

///////////////////////////////////////////////////////////////////////////////
// from Mail module

enum OXTMailType
{
	kOXTMailTypePlain,
	kOXTMailTypeUnicode,
	kOXTMailTypeHtml
};

struct OXTAttachmentData
{
	OXTDataRef data;
	OXTStringRef file;
	OXTStringRef type;
	OXTStringRef name;
};

void OXTSystemMailResult(OXTStringRef& r_result);
void OXTSystemSendMail(OXTStringRef p_address, OXTStringRef p_cc_address, OXTStringRef p_subject, OXTStringRef p_message_body, OXTStringRef& r_result);
void OXTSystemSendMailWithAttachments(OXTStringRef p_to, OXTStringRef p_cc, OXTStringRef p_bcc, OXTStringRef p_subject, OXTStringRef p_body, OXTMailType p_type, OXTAttachmentData *p_attachments, uindex_t p_attachment_count, OXTStringRef& r_result);
void OXTSystemGetCanSendMail(bool& r_result);


////////////////////////////////////////////////////////////////////////////////
// from Idle Timer

void OXTSystemLockIdleTimer();
void OXTSystemUnlockIdleTimer();
bool OXTSystemIdleTimerLocked();

///////////////////////////////////////////////////////////////////////////////
// from Dialog module

typedef enum
{
    kOXTPickButtonNone,
    kOXTPickButtonCancel,
    kOXTPickButtonDone,
    kOXTPickButtonCancelAndDone
} OXTPickButtonType;

struct OXTPickList
{
    OXTStringRef *options;
    uindex_t option_count;
    uindex_t initial;
};

bool OXTSystemPickDate(OXTDateTime *p_current, OXTDateTime *p_min, OXTDateTime *p_max, bool p_use_cancel, bool p_use_done, OXTDateTime *r_result, bool &r_canceled, OXTRectangle p_button_rect);
bool OXTSystemPickTime(OXTDateTime *p_current, OXTDateTime *p_min, OXTDateTime *p_max, int32_t p_step, bool p_use_cancel, bool p_use_done, OXTDateTime *r_result, bool &r_canceled, OXTRectangle p_button_rect);
bool OXTSystemPickDateAndTime(OXTDateTime *p_current, OXTDateTime *p_min, OXTDateTime *p_max, int32_t p_step, bool p_use_cancel, bool p_use_done, OXTDateTime *r_result, bool &r_canceled, OXTRectangle p_button_rect);

bool OXTSystemPickOption(OXTPickList *p_pick_lists, uindex_t p_pick_list_count, uindex_t *&r_result, uindex_t &r_result_count, bool p_use_hilited, bool p_use_picker, bool p_use_cancel, bool p_use_done, bool &r_canceled, OXTRectangle p_button_rect);

bool OXTSystemPickMedia(OXTMediaType p_media_type, bool p_multiple, OXTStringRef& r_result);


////////////////////////////////////////////////////////////////////////////////
// From Notification module

typedef struct
{
    OXTStringRef body;
    OXTStringRef action;
    OXTStringRef user_info;
    uint32_t time; // in seconds
    uint32_t badge_value;
    bool play_sound;
} OXTNotification;

bool OXTSystemCreateLocalNotification (OXTStringRef p_alert_body, OXTStringRef p_alert_action, OXTStringRef p_user_info, OXTDateTime p_date, bool p_play_sound, int32_t p_badge_value, int32_t &r_id);
bool OXTSystemGetRegisteredNotifications (OXTStringRef& r_registered_alerts);
bool OXTSystemGetNotificationDetails(int32_t p_id, OXTNotification &r_notification);
bool OXTSystemCancelLocalNotification(uint32_t p_alert_descriptor);
bool OXTSystemCancelAllLocalNotifications ();
bool OXTSystemGetNotificationBadgeValue (uint32_t &r_badge_value);
bool OXTSystemSetNotificationBadgeValue (uint32_t r_badge_value);

////////////////////////////////////////////////////////////////////////////////
// From Misc module

bool OXTSystemGetDeviceToken (OXTStringRef& r_device_token);
bool OXTSystemGetLaunchUrl (OXTStringRef& r_launch_url);

bool OXTSystemGetTrackingAuthorizationStatus (OXTStringRef& r_status);

bool OXTSystemGetLaunchData(OXTArrayRef &r_lauch_data);

bool OXTSystemBeep(int32_t p_number_of_times);
bool OXTSystemVibrate(int32_t p_number_of_times);

bool OXTSystemGetDeviceModel(OXTStringRef& r_model);
bool OXTSystemGetDeviceResolution(OXTStringRef& p_resolution);
bool OXTSystemGetPixelDensity(real64_t& r_density);
bool OXTSystemSetDeviceUseResolution(bool p_use_device_res, bool p_use_control_device_res);
bool OXTSystemGetDeviceScale(real64_t& r_scale);

bool OXTSystemSetStatusBarStyle(intenum_t p_style);
bool OXTSystemShowStatusBar();
bool OXTSystemHideStatusBar();

bool OXTSystemSetKeyboardType(intenum_t p_type);
bool OXTSystemSetKeyboardReturnKey(intenum_t p_type);
bool OXTSystemSetKeyboardDisplay(intenum_t p_type);
bool OXTSystemGetKeyboardDisplay(intenum_t& r_type);

bool OXTSystemGetPreferredLanguages(OXTStringRef& r_preferred_languages);
bool OXTSystemGetCurrentLocale(OXTStringRef& r_current_locale);

bool OXTSystemClearTouches();

bool OXTSystemGetSystemIdentifier(OXTStringRef& r_identifier);
bool OXTSystemGetApplicationIdentifier(OXTStringRef& r_identifier);
bool OXTSystemGetIdentifierForVendor(OXTStringRef& r_identifier);

bool OXTSystemSetReachabilityTarget(OXTStringRef p_hostname);
bool OXTSystemGetReachabilityTarget(OXTStringRef& r_hostname);

// SN-2014-12-18: [[ Bug 13860 ]] Parameter added in case it's a filename, not raw data, in the DataRef
bool OXTSystemExportImageToAlbum(OXTStringRef& r_save_result, OXTDataRef p_raw_data, OXTStringRef p_file_name, OXTStringRef p_file_extension, bool p_is_raw_data = true);

bool OXTSystemSetRedrawInterval(int32_t p_interval);
bool OXTSystemSetAnimateAutorotation(bool p_enabled);

bool OXTSystemFileSetDoNotBackup(OXTStringRef p_path, bool p_no_backup);
bool OXTSystemFileGetDoNotBackup(OXTStringRef p_path, bool& r_no_backup);
bool OXTSystemFileSetDataProtection(OXTStringRef p_path, OXTStringRef p_protection_string, OXTStringRef& r_status);
bool OXTSystemFileGetDataProtection(OXTStringRef p_path, OXTStringRef& r_protection_string);

bool OXTSystemBuildInfo(OXTStringRef p_key, OXTStringRef& r_value);
bool OXTSystemRequestPermission(OXTStringRef p_permission, bool& r_granted);
bool OXTSystemPermissionExists(OXTStringRef p_permission, bool& r_exists);
bool OXTSystemHasPermission(OXTStringRef p_permission, bool& r_permission_granted);

bool OXTSystemEnableRemoteControl();
bool OXTSystemDisableRemoteControl();
bool OXTSystemGetRemoteControlEnabled(bool& r_enabled);
bool OXTSystemSetRemoteControlDisplayProperties(OXTExecContext& ctxt, OXTArrayRef p_array);

// SN-2014-12-11: [[ Merge-6.7.1-rc-4 ]]
bool OXTSystemGetIsVoiceOverRunning(bool& r_is_vo_running);

enum OXTMiscStatusBarStyle
{
    kOXTMiscStatusBarStyleDefault,
    kOXTMiscStatusBarStyleTranslucent,
    kOXTMiscStatusBarStyleOpaque,
    kOXTMiscStatusBarStyleSolid
};

////////////////////////////////////////////////////////////////////////////////
// From Url module

bool OXTSystemLaunchUrl(OXTStringRef p_url);

////////////////////////////////////////////////////////////////////////////////
// From NFC module

bool OXTSystemNFCIsAvailable(void);
bool OXTSystemNFCIsEnabled(void);

void OXTSystemEnableNFCDispatch(void);
void OXTSystemDisableNFCDispatch(void);

////////////////////////////////////////////////////////////////////////////////

#endif
