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
   Seth Morrow (2026), Tom Perry (2026), Mark Wieder (2026),
   Emily-Elizabeth Howard (2026) and Stam Kapetanakis (2026); its Git
   history and CHANGELOG.md say what changed. */

#ifndef __OXT_EXEC_MOBILE__
#define __OXT_EXEC_MOBILE__

// What only phones have: text messages, mail, contacts and the calendar, the store
// and adverts, native controls, sensors, photos, notifications, sounds on channels,
// the orientation, and NFC.

#include "exec-context.h"

////////////////////////////////////////////////////////////////////////////////

void OXTTextMessagingGetCanComposeTextMessage(OXTExecContext& ctxt, bool& r_result);
void OXTTextMessagingExecComposeTextMessage(OXTExecContext& ctxt, OXTStringRef p_recipients, OXTStringRef p_body);

///////////

void OXTIdleTimerExecLockIdleTimer(OXTExecContext& ctxt);
void OXTIdleTimerExecUnlockIdleTimer(OXTExecContext& ctxt);
void OXTIdleTimerGetIdleTimerLocked(OXTExecContext& ctxt, bool& r_result);

//////////

void OXTStoreGetCanMakePurchase(OXTExecContext& ctxt, bool& r_result);
void OXTStoreExecEnablePurchaseUpdates(OXTExecContext& ctxt);
void OXTStoreExecDisablePurchaseUpdates(OXTExecContext& ctxt);
void OXTStoreExecRestorePurchases(OXTExecContext& ctxt);
void OXTStoreGetPurchaseList(OXTExecContext& ctxt, OXTStringRef& r_list);
void OXTStoreExecCreatePurchase(OXTExecContext& ctxt, OXTStringRef p_product_id, uint32_t& r_id);
void OXTStoreGetPurchaseState(OXTExecContext& ctxt, int p_id, OXTStringRef& r_state);
void OXTStoreGetPurchaseError(OXTExecContext& ctxt, int p_id, OXTStringRef& r_error);
void OXTStoreGetPurchaseProperty(OXTExecContext& ctxt, OXTStringRef p_product_id, OXTStringRef p_prop_name, OXTStringRef& r_property_value);
void OXTStoreSetPurchaseProperty(OXTExecContext& ctxt, OXTStringRef p_product_id, OXTStringRef p_prop_name, OXTStringRef p_value);
void OXTStoreExecSendPurchaseRequest(OXTExecContext& ctxt, uint32_t p_id);
void OXTStoreExecConfirmPurchaseDelivery(OXTExecContext& ctxt, uint32_t p_id);
void OXTStoreExecRequestProductDetails(OXTExecContext& ctxt, OXTStringRef p_product_id);
void OXTStoreExecPurchaseVerify(OXTExecContext& ctxt, uint32_t p_id, bool p_verified);
void OXTStoreExecConfirmPurchase(OXTExecContext& ctxt, OXTStringRef p_product_id);
void OXTStoreExecMakePurchase(OXTExecContext& ctxt, OXTStringRef p_product_id, OXTStringRef p_quantity, OXTStringRef p_payload);
void OXTStoreExecConsumePurchase(OXTExecContext &ctxt, OXTStringRef p_product_id);
void OXTStoreExecProductSetType(OXTExecContext &ctxt, OXTStringRef p_product_id, OXTStringRef p_product_type);

///////////

extern OXTExecSetTypeInfo *kOXTOrientationOrientationsTypeInfo;
extern OXTExecEnumTypeInfo *kOXTOrientationOrientationTypeInfo;

void OXTOrientationGetDeviceOrientation(OXTExecContext& ctxt, intenum_t& r_orientation);
void OXTOrientationGetOrientation(OXTExecContext& ctxt, intenum_t& r_orientation);
void OXTOrientationGetAllowedOrientations(OXTExecContext& ctxt, intset_t& r_orientation);
void OXTOrientationSetAllowedOrientations(OXTExecContext& ctxt, intset_t p_orientations);
void OXTOrientationGetOrientationLocked(OXTExecContext& ctxt, bool& r_locked);
void OXTOrientationExecLockOrientation(OXTExecContext& ctxt);
void OXTOrientationExecUnlockOrientation(OXTExecContext& ctxt);
void OXTOrientationSetRectForOrientations(OXTExecContext& ctxt, intset_t p_orientations, OXTRectangle *p_rect);
bool OXTOrientationGetRectForOrientation(intenum_t p_orientation, OXTRectangle& r_rect);

///////////

void OXTMailExecSendEmail(OXTExecContext& ctxt, OXTStringRef p_to, OXTStringRef p_cc, OXTStringRef p_subject, OXTStringRef p_body);
void OXTMailExecComposeMail(OXTExecContext& ctxt, OXTStringRef p_to, OXTStringRef p_cc, OXTStringRef p_bcc, OXTStringRef p_subject, OXTStringRef p_body, OXTArrayRef p_attachments);
void OXTMailExecComposeUnicodeMail(OXTExecContext& ctxt, OXTStringRef p_to, OXTStringRef p_cc, OXTStringRef p_bcc, OXTStringRef p_subject, OXTStringRef p_body, OXTArrayRef p_attachments);
void OXTMailExecComposeHtmlMail(OXTExecContext& ctxt, OXTStringRef p_to, OXTStringRef p_cc, OXTStringRef p_bcc, OXTStringRef p_subject, OXTStringRef p_body, OXTArrayRef p_attachments);
void OXTMailGetCanSendMail(OXTExecContext& ctxt, bool& r_result);

///////////

void OXTAddressBookExecPickContact(OXTExecContext& ctxt);
void OXTAddressBookExecShowContact(OXTExecContext& ctxt, int32_t p_contact_id);
void OXTAddressBookExecCreateContact(OXTExecContext& ctxt);
void OXTAddressBookExecUpdateContact(OXTExecContext& ctxt, OXTArrayRef p_contact, OXTStringRef p_title, OXTStringRef p_message, OXTStringRef p_alternate_name);
void OXTAddressBookGetContactData(OXTExecContext& ctxt, int32_t p_contact_id, OXTArrayRef& r_contact_data);
void OXTAddressBookExecRemoveContact(OXTExecContext& ctxt, int32_t p_contact_id);
void OXTAddressBookExecAddContact(OXTExecContext &ctxt, OXTArrayRef p_contact);
void OXTAddressBookExecFindContact(OXTExecContext& ctxt, OXTStringRef p_contact_name);

///////////

struct OXTAdTopLeft;

extern OXTExecCustomTypeInfo* kOXTAdTopLeftTypeInfo;

void OXTAdExecRegisterWithInneractive(OXTExecContext& ctxt, OXTStringRef p_key);
void OXTAdExecCreateAd(OXTExecContext& ctxt, OXTStringRef p_name, OXTStringRef p_type, OXTAdTopLeft p_topleft, OXTArrayRef p_metadata);
void OXTAdExecDeleteAd(OXTExecContext& ctxt, OXTStringRef p_name);
void OXTAdSetVisibleOfAd(OXTExecContext& ctxt, OXTStringRef p_name, bool p_visible);
void OXTAdGetVisibleOfAd(OXTExecContext& ctxt, OXTStringRef p_name, bool& r_visible);
void OXTAdGetTopLeftOfAd(OXTExecContext& ctxt, OXTStringRef p_name, OXTAdTopLeft& r_topleft);
void OXTAdSetTopLeftOfAd(OXTExecContext& ctxt, OXTStringRef p_name, const OXTAdTopLeft& p_topleft);
void OXTAdGetAds(OXTExecContext& ctxt, OXTStringRef& r_ads);

///////////

struct OXTNativeControlIdentifier;

extern OXTExecCustomTypeInfo *kOXTNativeControlColorTypeInfo;
extern OXTExecCustomTypeInfo *kOXTNativeControlRangeTypeInfo;
extern OXTExecCustomTypeInfo *kOXTNativeControlIdentifierTypeInfo;
extern OXTExecCustomTypeInfo *kOXTNativeControlDecelerationRateTypeInfo;
extern OXTExecCustomTypeInfo *kOXTNativeControlIndicatorInsetsTypeInfo;
extern OXTExecEnumTypeInfo *kOXTNativeControlIndicatorStyleTypeInfo;

extern OXTExecEnumTypeInfo *kOXTNativeControlPlaybackStateTypeInfo;
extern OXTExecSetTypeInfo *kOXTNativeControlLoadStateTypeInfo;

extern OXTExecEnumTypeInfo *kOXTNativeControlInputCapitalizationTypeTypeInfo;
extern OXTExecEnumTypeInfo *kOXTNativeControlInputAutocorrectionTypeTypeInfo;
extern OXTExecEnumTypeInfo *kOXTNativeControlInputKeyboardTypeTypeInfo;
extern OXTExecEnumTypeInfo *kOXTNativeControlInputKeyboardStyleTypeInfo;
extern OXTExecEnumTypeInfo *kOXTNativeControlInputReturnKeyTypeTypeInfo;
extern OXTExecEnumTypeInfo *kOXTNativeControlInputContentTypeTypeInfo;
extern OXTExecSetTypeInfo *kOXTNativeControlInputDataDetectorTypeTypeInfo;
extern OXTExecEnumTypeInfo *kOXTNativeControlInputTextAlignTypeInfo;
extern OXTExecEnumTypeInfo *kOXTNativeControlInputVerticalAlignTypeInfo;
extern OXTExecEnumTypeInfo *kOXTNativeControlClearButtonModeTypeInfo;
extern OXTExecEnumTypeInfo *kOXTNativeControlBorderStyleTypeInfo;

void OXTNativeControlExecCreateControl(OXTExecContext& ctxt, OXTStringRef p_type_name, OXTStringRef p_control_name);
void OXTNativeControlExecDeleteControl(OXTExecContext& ctxt, OXTStringRef p_control_name);
void OXTNativeControlExecGet(OXTExecContext& ctxt, OXTStringRef p_control_name, OXTStringRef p_property_name, OXTValueRef& r_result);
void OXTNativeControlExecSet(OXTExecContext& ctxt, OXTStringRef p_control_name, OXTStringRef p_property_name, OXTValueRef p_value);
void OXTNativeControlExecDo(OXTExecContext& ctxt, OXTStringRef p_control_name, OXTStringRef p_action_name, OXTValueRef *p_arguments, uindex_t p_argument_count);
void OXTNativeControlGetTarget(OXTExecContext& ctxt, OXTNativeControlIdentifier& r_target);

//////////

extern OXTExecEnumTypeInfo *kOXTSensorTypeTypeInfo;

void OXTSensorExecStartTrackingSensor(OXTExecContext& ctxt, intenum_t p_sensor, bool p_loosely);
void OXTSensorExecStopTrackingSensor(OXTExecContext& ctxt, intenum_t p_sensor);
void OXTSensorGetSensorAvailable(OXTExecContext& ctxt, intenum_t p_sensor, bool& r_available);
void OXTSensorAllowBackgroundLocationUpdates(OXTExecContext& ctxt, bool p_allow);

void OXTSensorGetDetailedLocationOfDevice(OXTExecContext& ctxt, OXTArrayRef &r_detailed_location);
void OXTSensorGetLocationOfDevice(OXTExecContext& ctxt, OXTStringRef &r_location);
void OXTSensorGetLocationHistoryOfDevice(OXTExecContext& ctxt, OXTArrayRef& r_location_history);

void OXTSensorGetDetailedHeadingOfDevice(OXTExecContext& ctxt, OXTArrayRef &r_detailed_heading);
void OXTSensorGetHeadingOfDevice(OXTExecContext& ctxt, OXTStringRef &r_heading);

void OXTSensorGetDetailedAccelerationOfDevice(OXTExecContext& ctxt, OXTArrayRef &r_detailed_acceleration);
void OXTSensorGetAccelerationOfDevice(OXTExecContext& ctxt, OXTStringRef &r_acceleration);

void OXTSensorGetDetailedRotationRateOfDevice(OXTExecContext& ctxt, OXTArrayRef &r_detailed_rotation_rate);
void OXTSensorGetRotationRateOfDevice(OXTExecContext& ctxt, OXTStringRef &r_rotation_rate);

void OXTSensorSetLocationCalibrationTimeout(OXTExecContext& ctxt, int32_t p_timeout);
void OXTSensorGetLocationCalibrationTimeout(OXTExecContext& ctxt, int32_t& r_timeout);
// SN-2014-10-15: [[ Merge-6.7.0-rc-3 ]]
void OXTSensorGetLocationAuthorizationStatus(OXTExecContext& ctxt, OXTStringRef &r_status);

//////////

extern OXTExecEnumTypeInfo *kOXTPickButtonTypeTypeInfo;
extern OXTExecEnumTypeInfo *kOXTPickCameraSourceTypeTypeInfo;
extern OXTExecSetTypeInfo *kOXTPickCameraFeaturesTypeInfo;
extern OXTExecSetTypeInfo *kOXTPickCamerasFeaturesTypeInfo;
extern OXTExecSetTypeInfo *kOXTPickMediaTypesTypeInfo;
extern OXTExecEnumTypeInfo *kOXTPickPhotoSourceTypeTypeInfo;

void OXTPickExecPickDate(OXTExecContext& ctxt, OXTStringRef p_current, OXTStringRef p_start, OXTStringRef p_end, intenum_t p_buttons, OXTRectangle p_button_rect);
void OXTPickExecPickTime(OXTExecContext &ctxt, OXTStringRef p_current, OXTStringRef p_start, OXTStringRef p_end, int32_t *p_step, intenum_t p_buttons, OXTRectangle p_button_rect);
void OXTPickExecPickDateAndTime(OXTExecContext &ctxt, OXTStringRef p_current, OXTStringRef p_start, OXTStringRef p_end, int32_t *p_step, intenum_t p_buttons, OXTRectangle p_button_rect);
void OXTPickExecPickOptionByIndex(OXTExecContext &ctxt, int p_chunk_type, OXTStringRef *p_option_lists, uindex_t p_option_list_count, uindex_t *p_initial_indices, uindex_t p_indices_count, bool p_use_hilite_type, bool p_use_picker, bool p_use_cancel, bool p_use_done, OXTRectangle p_button_rect);
void OXTPickGetSpecificCameraFeatures(OXTExecContext& ctxt, intenum_t p_source, intset_t& r_features);
void OXTPickGetCameraFeatures(OXTExecContext& ctxt, intset_t& r_features);
void OXTPickExecPickMedia(OXTExecContext &ctxt, intset_t p_allowed_types, bool p_multiple);
void OXTPickExecPickPhotoAndResize(OXTExecContext& ctxt, intenum_t p_source, uinteger_t p_width, uinteger_t p_height);
void OXTPickExecPickPhoto(OXTExecContext& ctxt, intenum_t p_source);

///////////

void OXTCalendarExecShowEvent(OXTExecContext& ctxt, OXTStringRef p_id);
void OXTCalendarGetEventData(OXTExecContext& ctxt, OXTStringRef p_id, OXTArrayRef& r_data);
void OXTCalendarExecCreateEvent(OXTExecContext& ctxt);
void OXTCalendarExecUpdateEvent(OXTExecContext& ctxt, OXTStringRef p_id);
void OXTCalendarExecRemoveEvent(OXTExecContext& ctxt, OXTStringRef p_id);
void OXTCalendarExecAddEvent(OXTExecContext& ctxt, OXTArrayRef p_data);
void OXTCalendarGetCalendars(OXTExecContext& ctxt);

///////////

extern OXTExecEnumTypeInfo* kOXTStorePurchasePropertyTypeInfo;

void OXTNotificationExecCreateLocalNotification(OXTExecContext& ctxt, OXTStringRef p_alert_body, OXTStringRef p_alert_action, OXTStringRef p_user_info, OXTDateTime p_date, bool p_play_sound, int32_t p_badge_value);
void OXTNotificationGetRegisteredNotifications(OXTExecContext& ctxt);
void OXTNotificationGetDetails(OXTExecContext& ctxt, int32_t p_id, OXTArrayRef& r_details);
void OXTNotificationExecCancelLocalNotification(OXTExecContext& ctxt, int32_t p_id);
void OXTNotificationExecCancelAllLocalNotifications(OXTExecContext& ctxt);
void OXTNotificationGetNotificationBadgeValue(OXTExecContext& ctxt);
void OXTNotificationSetNotificationBadgeValue(OXTExecContext& ctxt, uint32_t p_badge_value);

///////////

extern OXTExecEnumTypeInfo* kOXTBusyIndicatorTypeInfo;
extern OXTExecEnumTypeInfo* kOXTActivityIndicatorTypeInfo;

void OXTBusyIndicatorExecStartActivityIndicator(OXTExecContext& ctxt, intenum_t p_indicator, integer_t* p_location_x, integer_t* p_location_y);
void OXTBusyIndicatorExecStopActivityIndicator(OXTExecContext& ctxt);
void OXTBusyIndicatorExecStartBusyIndicator(OXTExecContext& ctxt, intenum_t p_indicator, OXTStringRef p_label, int32_t p_opacity);
void OXTBusyIndicatorExecStopBusyIndicator(OXTExecContext& ctxt);

////////////

extern OXTExecEnumTypeInfo* kOXTSoundAudioCategoryTypeInfo;

void OXTSoundExecPlaySoundOnChannel(OXTExecContext& ctxt, OXTStringRef p_channel, OXTStringRef p_file, intenum_t p_type);
void OXTSoundExecStopPlayingOnChannel(OXTExecContext& ctxt, OXTStringRef p_channel);
void OXTSoundExecPausePlayingOnChannel(OXTExecContext& ctxt, OXTStringRef p_channel);
void OXTSoundExecResumePlayingOnChannel(OXTExecContext& ctxt, OXTStringRef p_channel);
void OXTSoundExecDeleteSoundChannel(OXTExecContext& ctxt, OXTStringRef p_channel);
void OXTSoundSetVolumeOfChannel(OXTExecContext& ctxt, OXTStringRef p_channel, int32_t p_volume);
void OXTSoundGetVolumeOfChannel(OXTExecContext& ctxt, OXTStringRef p_channel, int32_t& r_volume);
void OXTSoundGetStatusOfChannel(OXTExecContext& ctxt, OXTStringRef p_channel, intenum_t& r_status);
void OXTSoundGetSoundOfChannel(OXTExecContext& ctxt, OXTStringRef p_channel, OXTStringRef &r_sound);
void OXTSoundGetNextSoundOfChannel(OXTExecContext& ctxt, OXTStringRef p_channel, OXTStringRef &r_sound);
void OXTSoundGetSoundChannels(OXTExecContext& ctxt, OXTStringRef &r_channels);
void OXTSoundSetAudioCategory(OXTExecContext &ctxt, intenum_t p_category);

/////////////

extern OXTExecEnumTypeInfo* kOXTMiscStatusBarStyleTypeInfo;

void OXTMiscGetTrackingAuthorizationStatus(OXTExecContext& ctxt, OXTStringRef &r_status);

void OXTMiscGetDeviceToken(OXTExecContext& ctxt, OXTStringRef& r_token);
void OXTMiscGetLaunchUrl(OXTExecContext& ctxt, OXTStringRef& r_url);

void OXTMiscGetLaunchData(OXTExecContext &ctxt, OXTArrayRef &r_data);

void OXTMiscExecBeep(OXTExecContext& ctxt, int32_t* p_number_of_times);
void OXTMiscExecVibrate(OXTExecContext& ctxt, int32_t* p_number_of_times);

void OXTMiscGetDeviceModel(OXTExecContext& ctxt, OXTStringRef& r_model);
void OXTMiscGetDeviceResolution(OXTExecContext& ctxt, OXTStringRef& r_resolution);
void OXTMiscSetUseDeviceResolution(OXTExecContext& ctxt, bool p_use_device_res, bool p_use_control_device_res);
void OXTMiscGetDeviceScale(OXTExecContext& ctxt, real64_t& r_scale);
void OXTMiscGetPixelDensity(OXTExecContext& ctxt, real64_t& r_density);

void OXTMiscSetStatusBarStyle(OXTExecContext& ctxt, intenum_t p_style);
void OXTMiscExecShowStatusBar(OXTExecContext& ctxt);
void OXTMiscExecHideStatusBar(OXTExecContext& ctxt);

void OXTMiscSetKeyboardType(OXTExecContext& ctxt, intenum_t p_keyboard_type);
void OXTMiscSetKeyboardReturnKey(OXTExecContext& ctxt, intenum_t p_keyboard_return_key);
void OXTMiscExecSetKeyboardDisplay(OXTExecContext& ctxt, intenum_t p_mode);
void OXTMiscExecGetKeyboardDisplay(OXTExecContext& ctxt, intenum_t& r_mode);

void OXTMiscGetPreferredLanguages(OXTExecContext& ctxt, OXTStringRef& r_preferred_languages);
void OXTMiscGetCurrentLocale(OXTExecContext& ctxt, OXTStringRef& r_current_locale);

void OXTMiscExecClearTouches(OXTExecContext& ctxt);

void OXTMiscGetSystemIdentifier(OXTExecContext& ctxt, OXTStringRef& r_identifier);
void OXTMiscGetApplicationIdentifier(OXTExecContext& ctxt, OXTStringRef& r_identifier);
void OXTMiscGetIdentifierForVendor(OXTExecContext& ctxt, OXTStringRef& r_identifier);

void OXTMiscSetReachabilityTarget(OXTExecContext& ctxt, OXTStringRef p_hostname);
void OXTMiscGetReachabilityTarget(OXTExecContext& ctxt, OXTStringRef& r_hostname);

void OXTMiscExecExportImageToAlbum(OXTExecContext& ctxt, OXTStringRef p_data, OXTStringRef p_file_name);

void OXTMiscSetRedrawInterval(OXTExecContext& ctxt, int32_t p_interval);
void OXTMiscSetAnimateAutorotation(OXTExecContext& ctxt, bool p_enabled);

void OXTMiscGetDoNotBackupFile(OXTExecContext& ctxt, OXTStringRef p_path, bool& r_no_backup);
void OXTMiscSetDoNotBackupFile(OXTExecContext& ctxt, OXTStringRef p_path, bool p_no_backup);
void OXTMiscGetFileDataProtection(OXTExecContext& ctxt, OXTStringRef p_path, OXTStringRef& p_protection_string);
void OXTMiscSetFileDataProtection(OXTExecContext& ctxt, OXTStringRef p_path, OXTStringRef p_protection_string);

void OXTMiscExecLibUrlDownloadToFile(OXTExecContext& ctxt, OXTStringRef p_url, OXTStringRef p_filename);
void OXTMiscExecLibUrlSetSSLVerification(OXTExecContext& ctxt, bool p_enabled);

void OXTMiscGetBuildInfo(OXTExecContext& ctxt, OXTStringRef p_key, OXTStringRef& r_value);
void OXTMiscExecRequestPermission(OXTExecContext& ctxt, OXTStringRef p_permission, bool& r_granted);
void OXTMiscExecPermissionExists(OXTExecContext& ctxt, OXTStringRef p_permission, bool& r_exists);
void OXTMiscExecHasPermission(OXTExecContext& ctxt, OXTStringRef p_permission, bool& r_permission_granted);

void OXTMiscExecEnableRemoteControl(OXTExecContext& ctxt);
void OXTMiscExecDisableRemoteControl(OXTExecContext& ctxt);
void OXTMiscGetRemoteControlEnabled(OXTExecContext& ctxt, bool& r_enabled);
void OXTMiscSetRemoteControlDisplayProperties(OXTExecContext& ctxt, OXTArrayRef p_props);

////////////////////////////////////////////////////////////////////////////////

void OXTNFCGetIsNFCAvailable(OXTExecContext& ctxt);
void OXTNFCGetIsNFCEnabled(OXTExecContext& ctxt);
void OXTNFCExecEnableNFCDispatch(OXTExecContext& ctxt);
void OXTNFCExecDisableNFCDispatch(OXTExecContext& ctxt);

////////////////////////////////////////////////////////////////////////////////

#endif // __OXT_EXEC_MOBILE__
