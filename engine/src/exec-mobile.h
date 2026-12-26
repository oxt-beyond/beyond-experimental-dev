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

#ifndef __MC_EXEC_MOBILE__
#define __MC_EXEC_MOBILE__

// What only phones have: text messages, mail, contacts and the calendar, the store
// and adverts, native controls, sensors, photos, notifications, sounds on channels,
// the orientation, and NFC.

#include "exec-context.h"

////////////////////////////////////////////////////////////////////////////////

void MCTextMessagingGetCanComposeTextMessage(MCExecContext& ctxt, bool& r_result);
void MCTextMessagingExecComposeTextMessage(MCExecContext& ctxt, MCStringRef p_recipients, MCStringRef p_body);

///////////

void MCIdleTimerExecLockIdleTimer(MCExecContext& ctxt);
void MCIdleTimerExecUnlockIdleTimer(MCExecContext& ctxt);
void MCIdleTimerGetIdleTimerLocked(MCExecContext& ctxt, bool& r_result);

//////////

void MCStoreGetCanMakePurchase(MCExecContext& ctxt, bool& r_result);
void MCStoreExecEnablePurchaseUpdates(MCExecContext& ctxt);
void MCStoreExecDisablePurchaseUpdates(MCExecContext& ctxt);
void MCStoreExecRestorePurchases(MCExecContext& ctxt);
void MCStoreGetPurchaseList(MCExecContext& ctxt, MCStringRef& r_list);
void MCStoreExecCreatePurchase(MCExecContext& ctxt, MCStringRef p_product_id, uint32_t& r_id);
void MCStoreGetPurchaseState(MCExecContext& ctxt, int p_id, MCStringRef& r_state);
void MCStoreGetPurchaseError(MCExecContext& ctxt, int p_id, MCStringRef& r_error);
void MCStoreGetPurchaseProperty(MCExecContext& ctxt, MCStringRef p_product_id, MCStringRef p_prop_name, MCStringRef& r_property_value);
void MCStoreSetPurchaseProperty(MCExecContext& ctxt, MCStringRef p_product_id, MCStringRef p_prop_name, MCStringRef p_value);
void MCStoreExecSendPurchaseRequest(MCExecContext& ctxt, uint32_t p_id);
void MCStoreExecConfirmPurchaseDelivery(MCExecContext& ctxt, uint32_t p_id);
void MCStoreExecRequestProductDetails(MCExecContext& ctxt, MCStringRef p_product_id);
void MCStoreExecPurchaseVerify(MCExecContext& ctxt, uint32_t p_id, bool p_verified);
void MCStoreExecConfirmPurchase(MCExecContext& ctxt, MCStringRef p_product_id);
void MCStoreExecMakePurchase(MCExecContext& ctxt, MCStringRef p_product_id, MCStringRef p_quantity, MCStringRef p_payload);
void MCStoreExecReceiveProductDetails(MCExecContext &ctxt, MCStringRef p_product_id, MCStringRef &r_details);
void MCStoreExecConsumePurchase(MCExecContext &ctxt, MCStringRef p_product_id);
void MCStoreExecProductSetType(MCExecContext &ctxt, MCStringRef p_product_id, MCStringRef p_product_type);

///////////

extern MCExecSetTypeInfo *kMCOrientationOrientationsTypeInfo;
extern MCExecEnumTypeInfo *kMCOrientationOrientationTypeInfo;

void MCOrientationGetDeviceOrientation(MCExecContext& ctxt, intenum_t& r_orientation);
void MCOrientationGetOrientation(MCExecContext& ctxt, intenum_t& r_orientation);
void MCOrientationGetAllowedOrientations(MCExecContext& ctxt, intset_t& r_orientation);
void MCOrientationSetAllowedOrientations(MCExecContext& ctxt, intset_t p_orientations);
void MCOrientationGetOrientationLocked(MCExecContext& ctxt, bool& r_locked);
void MCOrientationExecLockOrientation(MCExecContext& ctxt);
void MCOrientationExecUnlockOrientation(MCExecContext& ctxt);
void MCOrientationSetRectForOrientations(MCExecContext& ctxt, intset_t p_orientations, MCRectangle *p_rect);
bool MCOrientationGetRectForOrientation(intenum_t p_orientation, MCRectangle& r_rect);

///////////

void MCMailExecSendEmail(MCExecContext& ctxt, MCStringRef p_to, MCStringRef p_cc, MCStringRef p_subject, MCStringRef p_body);
void MCMailExecComposeMail(MCExecContext& ctxt, MCStringRef p_to, MCStringRef p_cc, MCStringRef p_bcc, MCStringRef p_subject, MCStringRef p_body, MCArrayRef p_attachments);
void MCMailExecComposeUnicodeMail(MCExecContext& ctxt, MCStringRef p_to, MCStringRef p_cc, MCStringRef p_bcc, MCStringRef p_subject, MCStringRef p_body, MCArrayRef p_attachments);
void MCMailExecComposeHtmlMail(MCExecContext& ctxt, MCStringRef p_to, MCStringRef p_cc, MCStringRef p_bcc, MCStringRef p_subject, MCStringRef p_body, MCArrayRef p_attachments);
void MCMailGetCanSendMail(MCExecContext& ctxt, bool& r_result);

///////////

void MCAddressBookExecPickContact(MCExecContext& ctxt);
void MCAddressBookExecShowContact(MCExecContext& ctxt, int32_t p_contact_id);
void MCAddressBookExecCreateContact(MCExecContext& ctxt);
void MCAddressBookExecUpdateContact(MCExecContext& ctxt, MCArrayRef p_contact, MCStringRef p_title, MCStringRef p_message, MCStringRef p_alternate_name);
void MCAddressBookGetContactData(MCExecContext& ctxt, int32_t p_contact_id, MCArrayRef& r_contact_data);
void MCAddressBookExecRemoveContact(MCExecContext& ctxt, int32_t p_contact_id);
void MCAddressBookExecAddContact(MCExecContext &ctxt, MCArrayRef p_contact);
void MCAddressBookExecFindContact(MCExecContext& ctxt, MCStringRef p_contact_name);

///////////

struct MCAdTopLeft;

extern MCExecCustomTypeInfo* kMCAdTopLeftTypeInfo;

void MCAdExecRegisterWithInneractive(MCExecContext& ctxt, MCStringRef p_key);
void MCAdExecCreateAd(MCExecContext& ctxt, MCStringRef p_name, MCStringRef p_type, MCAdTopLeft p_topleft, MCArrayRef p_metadata);
void MCAdExecDeleteAd(MCExecContext& ctxt, MCStringRef p_name);
void MCAdSetVisibleOfAd(MCExecContext& ctxt, MCStringRef p_name, bool p_visible);
void MCAdGetVisibleOfAd(MCExecContext& ctxt, MCStringRef p_name, bool& r_visible);
void MCAdGetTopLeftOfAd(MCExecContext& ctxt, MCStringRef p_name, MCAdTopLeft& r_topleft);
void MCAdSetTopLeftOfAd(MCExecContext& ctxt, MCStringRef p_name, const MCAdTopLeft& p_topleft);
void MCAdGetAds(MCExecContext& ctxt, MCStringRef& r_ads);

///////////

struct MCNativeControlIdentifier;

extern MCExecCustomTypeInfo *kMCNativeControlColorTypeInfo;
extern MCExecCustomTypeInfo *kMCNativeControlRangeTypeInfo;
extern MCExecCustomTypeInfo *kMCNativeControlIdentifierTypeInfo;
extern MCExecCustomTypeInfo *kMCNativeControlDecelerationRateTypeInfo;
extern MCExecCustomTypeInfo *kMCNativeControlIndicatorInsetsTypeInfo;
extern MCExecEnumTypeInfo *kMCNativeControlIndicatorStyleTypeInfo;

extern MCExecEnumTypeInfo *kMCNativeControlPlaybackStateTypeInfo;
extern MCExecSetTypeInfo *kMCNativeControlLoadStateTypeInfo;

extern MCExecEnumTypeInfo *kMCNativeControlInputCapitalizationTypeTypeInfo;
extern MCExecEnumTypeInfo *kMCNativeControlInputAutocorrectionTypeTypeInfo;
extern MCExecEnumTypeInfo *kMCNativeControlInputKeyboardTypeTypeInfo;
extern MCExecEnumTypeInfo *kMCNativeControlInputKeyboardStyleTypeInfo;
extern MCExecEnumTypeInfo *kMCNativeControlInputReturnKeyTypeTypeInfo;
extern MCExecEnumTypeInfo *kMCNativeControlInputContentTypeTypeInfo;
extern MCExecSetTypeInfo *kMCNativeControlInputDataDetectorTypeTypeInfo;
extern MCExecEnumTypeInfo *kMCNativeControlInputTextAlignTypeInfo;
extern MCExecEnumTypeInfo *kMCNativeControlInputVerticalAlignTypeInfo;
extern MCExecEnumTypeInfo *kMCNativeControlClearButtonModeTypeInfo;
extern MCExecEnumTypeInfo *kMCNativeControlBorderStyleTypeInfo;

void MCNativeControlExecCreateControl(MCExecContext& ctxt, MCStringRef p_type_name, MCStringRef p_control_name);
void MCNativeControlExecDeleteControl(MCExecContext& ctxt, MCStringRef p_control_name);
void MCNativeControlExecGet(MCExecContext& ctxt, MCStringRef p_control_name, MCStringRef p_property_name, MCValueRef& r_result);
void MCNativeControlExecSet(MCExecContext& ctxt, MCStringRef p_control_name, MCStringRef p_property_name, MCValueRef p_value);
void MCNativeControlExecDo(MCExecContext& ctxt, MCStringRef p_control_name, MCStringRef p_action_name, MCValueRef *p_arguments, uindex_t p_argument_count);
void MCNativeControlGetTarget(MCExecContext& ctxt, MCNativeControlIdentifier& r_target);
void MCNativeControlGetControlList(MCExecContext& ctxt, MCStringRef& r_list);

//////////

extern MCExecEnumTypeInfo *kMCSensorTypeTypeInfo;

void MCSensorExecStartTrackingSensor(MCExecContext& ctxt, intenum_t p_sensor, bool p_loosely);
void MCSensorExecStopTrackingSensor(MCExecContext& ctxt, intenum_t p_sensor);
void MCSensorGetSensorAvailable(MCExecContext& ctxt, intenum_t p_sensor, bool& r_available);
void MCSensorAllowBackgroundLocationUpdates(MCExecContext& ctxt, bool p_allow);

void MCSensorGetDetailedLocationOfDevice(MCExecContext& ctxt, MCArrayRef &r_detailed_location);
void MCSensorGetLocationOfDevice(MCExecContext& ctxt, MCStringRef &r_location);
void MCSensorGetLocationHistoryOfDevice(MCExecContext& ctxt, MCArrayRef& r_location_history);

void MCSensorGetDetailedHeadingOfDevice(MCExecContext& ctxt, MCArrayRef &r_detailed_heading);
void MCSensorGetHeadingOfDevice(MCExecContext& ctxt, MCStringRef &r_heading);

void MCSensorGetDetailedAccelerationOfDevice(MCExecContext& ctxt, MCArrayRef &r_detailed_acceleration);
void MCSensorGetAccelerationOfDevice(MCExecContext& ctxt, MCStringRef &r_acceleration);

void MCSensorGetDetailedRotationRateOfDevice(MCExecContext& ctxt, MCArrayRef &r_detailed_rotation_rate);
void MCSensorGetRotationRateOfDevice(MCExecContext& ctxt, MCStringRef &r_rotation_rate);

void MCSensorSetLocationCalibrationTimeout(MCExecContext& ctxt, int32_t p_timeout);
void MCSensorGetLocationCalibrationTimeout(MCExecContext& ctxt, int32_t& r_timeout);
// SN-2014-10-15: [[ Merge-6.7.0-rc-3 ]]
void MCSensorGetLocationAuthorizationStatus(MCExecContext& ctxt, MCStringRef &r_status);

//////////

extern MCExecEnumTypeInfo *kMCPickButtonTypeTypeInfo;
extern MCExecEnumTypeInfo *kMCPickCameraSourceTypeTypeInfo;
extern MCExecSetTypeInfo *kMCPickCameraFeaturesTypeInfo;
extern MCExecSetTypeInfo *kMCPickCamerasFeaturesTypeInfo;
extern MCExecSetTypeInfo *kMCPickMediaTypesTypeInfo;
extern MCExecEnumTypeInfo *kMCPickPhotoSourceTypeTypeInfo;

void MCPickExecPickDate(MCExecContext& ctxt, MCStringRef p_current, MCStringRef p_start, MCStringRef p_end, intenum_t p_buttons, MCRectangle p_button_rect);
void MCPickExecPickTime(MCExecContext &ctxt, MCStringRef p_current, MCStringRef p_start, MCStringRef p_end, int32_t *p_step, intenum_t p_buttons, MCRectangle p_button_rect);
void MCPickExecPickDateAndTime(MCExecContext &ctxt, MCStringRef p_current, MCStringRef p_start, MCStringRef p_end, int32_t *p_step, intenum_t p_buttons, MCRectangle p_button_rect);
void MCPickExecPickOptionByIndex(MCExecContext &ctxt, int p_chunk_type, MCStringRef *p_option_lists, uindex_t p_option_list_count, uindex_t *p_initial_indices, uindex_t p_indices_count, bool p_use_hilite_type, bool p_use_picker, bool p_use_cancel, bool p_use_done, MCRectangle p_button_rect);
void MCPickGetSpecificCameraFeatures(MCExecContext& ctxt, intenum_t p_source, intset_t& r_features);
void MCPickGetCameraFeatures(MCExecContext& ctxt, intset_t& r_features);
void MCPickExecPickMedia(MCExecContext &ctxt, intset_t p_allowed_types, bool p_multiple);
void MCPickExecPickPhotoAndResize(MCExecContext& ctxt, intenum_t p_source, uinteger_t p_width, uinteger_t p_height);
void MCPickExecPickPhoto(MCExecContext& ctxt, intenum_t p_source);

///////////

void MCCalendarExecShowEvent(MCExecContext& ctxt, MCStringRef p_id);
void MCCalendarGetEventData(MCExecContext& ctxt, MCStringRef p_id, MCArrayRef& r_data);
void MCCalendarExecCreateEvent(MCExecContext& ctxt);
void MCCalendarExecUpdateEvent(MCExecContext& ctxt, MCStringRef p_id);
void MCCalendarExecRemoveEvent(MCExecContext& ctxt, MCStringRef p_id);
void MCCalendarExecAddEvent(MCExecContext& ctxt, MCArrayRef p_data);
void MCCalendarGetCalendars(MCExecContext& ctxt);
void MCCalendarExecFindEvent(MCExecContext& ctxt, MCStringRef p_id, bool& r_found);

///////////

extern MCExecEnumTypeInfo* kMCStorePurchasePropertyTypeInfo;

void MCNotificationExecCreateLocalNotification(MCExecContext& ctxt, MCStringRef p_alert_body, MCStringRef p_alert_action, MCStringRef p_user_info, MCDateTime p_date, bool p_play_sound, int32_t p_badge_value);
void MCNotificationGetRegisteredNotifications(MCExecContext& ctxt);
void MCNotificationGetDetails(MCExecContext& ctxt, int32_t p_id, MCArrayRef& r_details);
void MCNotificationExecCancelLocalNotification(MCExecContext& ctxt, int32_t p_id);
void MCNotificationExecCancelAllLocalNotifications(MCExecContext& ctxt);
void MCNotificationGetNotificationBadgeValue(MCExecContext& ctxt);
void MCNotificationSetNotificationBadgeValue(MCExecContext& ctxt, uint32_t p_badge_value);

///////////

extern MCExecEnumTypeInfo* kMCBusyIndicatorTypeInfo;
extern MCExecEnumTypeInfo* kMCActivityIndicatorTypeInfo;

void MCBusyIndicatorExecStartActivityIndicator(MCExecContext& ctxt, intenum_t p_indicator, integer_t* p_location_x, integer_t* p_location_y);
void MCBusyIndicatorExecStopActivityIndicator(MCExecContext& ctxt);
void MCBusyIndicatorExecStartBusyIndicator(MCExecContext& ctxt, intenum_t p_indicator, MCStringRef p_label, int32_t p_opacity);
void MCBusyIndicatorExecStopBusyIndicator(MCExecContext& ctxt);

////////////

extern MCExecEnumTypeInfo* kMCSoundAudioCategoryTypeInfo;

void MCSoundExecPlaySoundOnChannel(MCExecContext& ctxt, MCStringRef p_channel, MCStringRef p_file, intenum_t p_type);
void MCSoundExecStopPlayingOnChannel(MCExecContext& ctxt, MCStringRef p_channel);
void MCSoundExecPausePlayingOnChannel(MCExecContext& ctxt, MCStringRef p_channel);
void MCSoundExecResumePlayingOnChannel(MCExecContext& ctxt, MCStringRef p_channel);
void MCSoundExecDeleteSoundChannel(MCExecContext& ctxt, MCStringRef p_channel);
void MCSoundSetVolumeOfChannel(MCExecContext& ctxt, MCStringRef p_channel, int32_t p_volume);
void MCSoundGetVolumeOfChannel(MCExecContext& ctxt, MCStringRef p_channel, int32_t& r_volume);
void MCSoundGetStatusOfChannel(MCExecContext& ctxt, MCStringRef p_channel, intenum_t& r_status);
void MCSoundGetSoundOfChannel(MCExecContext& ctxt, MCStringRef p_channel, MCStringRef &r_sound);
void MCSoundGetNextSoundOfChannel(MCExecContext& ctxt, MCStringRef p_channel, MCStringRef &r_sound);
void MCSoundGetSoundChannels(MCExecContext& ctxt, MCStringRef &r_channels);
void MCSoundSetAudioCategory(MCExecContext &ctxt, intenum_t p_category);

/////////////

extern MCExecEnumTypeInfo* kMCMiscStatusBarStyleTypeInfo;

void MCMiscGetTrackingAuthorizationStatus(MCExecContext& ctxt, MCStringRef &r_status);

void MCMiscGetDeviceToken(MCExecContext& ctxt, MCStringRef& r_token);
void MCMiscGetLaunchUrl(MCExecContext& ctxt, MCStringRef& r_url);

void MCMiscGetLaunchData(MCExecContext &ctxt, MCArrayRef &r_data);

void MCMiscExecBeep(MCExecContext& ctxt, int32_t* p_number_of_times);
void MCMiscExecVibrate(MCExecContext& ctxt, int32_t* p_number_of_times);

void MCMiscGetDeviceModel(MCExecContext& ctxt, MCStringRef& r_model);
void MCMiscGetDeviceResolution(MCExecContext& ctxt, MCStringRef& r_resolution);
void MCMiscSetUseDeviceResolution(MCExecContext& ctxt, bool p_use_device_res, bool p_use_control_device_res);
void MCMiscGetDeviceScale(MCExecContext& ctxt, real64_t& r_scale);
void MCMiscGetPixelDensity(MCExecContext& ctxt, real64_t& r_density);

void MCMiscSetStatusBarStyle(MCExecContext& ctxt, intenum_t p_style);
void MCMiscExecShowStatusBar(MCExecContext& ctxt);
void MCMiscExecHideStatusBar(MCExecContext& ctxt);

void MCMiscSetKeyboardType(MCExecContext& ctxt, intenum_t p_keyboard_type);
void MCMiscSetKeyboardReturnKey(MCExecContext& ctxt, intenum_t p_keyboard_return_key);
void MCMiscExecSetKeyboardDisplay(MCExecContext& ctxt, intenum_t p_mode);
void MCMiscExecGetKeyboardDisplay(MCExecContext& ctxt, intenum_t& r_mode);

void MCMiscGetPreferredLanguages(MCExecContext& ctxt, MCStringRef& r_preferred_languages);
void MCMiscGetCurrentLocale(MCExecContext& ctxt, MCStringRef& r_current_locale);

void MCMiscExecClearTouches(MCExecContext& ctxt);

void MCMiscGetSystemIdentifier(MCExecContext& ctxt, MCStringRef& r_identifier);
void MCMiscGetApplicationIdentifier(MCExecContext& ctxt, MCStringRef& r_identifier);
void MCMiscGetIdentifierForVendor(MCExecContext& ctxt, MCStringRef& r_identifier);

void MCMiscSetReachabilityTarget(MCExecContext& ctxt, MCStringRef p_hostname);
void MCMiscGetReachabilityTarget(MCExecContext& ctxt, MCStringRef& r_hostname);

void MCMiscExecExportImageToAlbum(MCExecContext& ctxt, MCStringRef p_data, MCStringRef p_file_name);

void MCMiscSetRedrawInterval(MCExecContext& ctxt, int32_t p_interval);
void MCMiscSetAnimateAutorotation(MCExecContext& ctxt, bool p_enabled);

void MCMiscGetDoNotBackupFile(MCExecContext& ctxt, MCStringRef p_path, bool& r_no_backup);
void MCMiscSetDoNotBackupFile(MCExecContext& ctxt, MCStringRef p_path, bool p_no_backup);
void MCMiscGetFileDataProtection(MCExecContext& ctxt, MCStringRef p_path, MCStringRef& p_protection_string);
void MCMiscSetFileDataProtection(MCExecContext& ctxt, MCStringRef p_path, MCStringRef p_protection_string);

void MCMiscExecLibUrlDownloadToFile(MCExecContext& ctxt, MCStringRef p_url, MCStringRef p_filename);
void MCMiscExecLibUrlSetSSLVerification(MCExecContext& ctxt, bool p_enabled);

void MCMiscGetBuildInfo(MCExecContext& ctxt, MCStringRef p_key, MCStringRef& r_value);
void MCMiscExecRequestPermission(MCExecContext& ctxt, MCStringRef p_permission, bool& r_granted);
void MCMiscExecPermissionExists(MCExecContext& ctxt, MCStringRef p_permission, bool& r_exists);
void MCMiscExecHasPermission(MCExecContext& ctxt, MCStringRef p_permission, bool& r_permission_granted);

void MCMiscExecEnableRemoteControl(MCExecContext& ctxt);
void MCMiscExecDisableRemoteControl(MCExecContext& ctxt);
void MCMiscGetRemoteControlEnabled(MCExecContext& ctxt, bool& r_enabled);
void MCMiscSetRemoteControlDisplayProperties(MCExecContext& ctxt, MCArrayRef p_props);

void MCMiscGetIsVoiceOverRunning(MCExecContext& ctxt, bool& r_is_vo_running);

////////////////////////////////////////////////////////////////////////////////

void MCNFCGetIsNFCAvailable(MCExecContext& ctxt);
void MCNFCGetIsNFCEnabled(MCExecContext& ctxt);
void MCNFCExecEnableNFCDispatch(MCExecContext& ctxt);
void MCNFCExecDisableNFCDispatch(MCExecContext& ctxt);

////////////////////////////////////////////////////////////////////////////////

#endif // __MC_EXEC_MOBILE__
