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
#include "objdefs.h"

#include "mblnames.h"

////////////////////////////////////////////////////////////////////////////////

OXTNameRef OXTM_touch_start;
OXTNameRef OXTM_touch_move;
OXTNameRef OXTM_touch_end;
OXTNameRef OXTM_touch_release;
OXTNameRef OXTM_motion_start;
OXTNameRef OXTM_motion_end;
OXTNameRef OXTM_motion_release;
OXTNameRef OXTM_acceleration_changed;
OXTNameRef OXTM_orientation_changed;
OXTNameRef OXTM_location_changed;
OXTNameRef OXTM_heading_changed;
OXTNameRef OXTM_purchase_updated;
OXTNameRef OXTM_rotation_rate_changed;
OXTNameRef OXTM_tracking_error;
OXTNameRef OXTM_local_notification_received;
OXTNameRef OXTM_push_notification_received;
OXTNameRef OXTM_push_notification_registered;
OXTNameRef OXTM_push_notification_registration_error;
OXTNameRef OXTM_url_wake_up;
OXTNameRef OXTM_launch_data_changed;
OXTNameRef OXTM_browser_started_loading;
OXTNameRef OXTM_browser_finished_loading;
OXTNameRef OXTM_browser_load_failed;
OXTNameRef OXTM_sound_finished_on_channel;
OXTNameRef OXTM_ad_loaded;
OXTNameRef OXTM_ad_clicked;
OXTNameRef OXTM_ad_load_failed;
OXTNameRef OXTM_ad_resize_start;
OXTNameRef OXTM_ad_resize_end;
OXTNameRef OXTM_ad_expand_start;
OXTNameRef OXTM_ad_expand_end;
OXTNameRef OXTM_scroller_did_scroll;
OXTNameRef OXTM_scroller_begin_drag;
OXTNameRef OXTM_scroller_end_drag;
OXTNameRef OXTM_player_finished;
OXTNameRef OXTM_player_error;
OXTNameRef OXTM_player_property_available;
OXTNameRef OXTM_input_begin_editing;
OXTNameRef OXTM_input_end_editing;
OXTNameRef OXTM_input_return_key;
OXTNameRef OXTM_input_text_changed;
OXTNameRef OXTM_product_details_received;
OXTNameRef OXTM_product_request_error;
OXTNameRef OXTM_nfc_tag_received;

static const struct { const char *cstring; OXTNameRef *name_var; } kMobileNames[] =
{
	{ "touchStart", &OXTM_touch_start },
	{ "touchMove", &OXTM_touch_move },
	{ "touchEnd", &OXTM_touch_end },
	{ "touchRelease", &OXTM_touch_release },
	{ "motionStart", &OXTM_motion_start },
	{ "motionEnd", &OXTM_motion_end },
	{ "motionRelease", &OXTM_motion_release },
	{ "accelerationChanged", &OXTM_acceleration_changed },
	{ "orientationChanged", &OXTM_orientation_changed },
	{ "locationChanged", &OXTM_location_changed },
	{ "headingChanged", &OXTM_heading_changed },
	{ "purchaseStateUpdate", &OXTM_purchase_updated },
	{ "rotationRateChanged", &OXTM_rotation_rate_changed },
	{ "trackingError", &OXTM_tracking_error },
	{ "localNotificationReceived", &OXTM_local_notification_received },
	{ "pushNotificationReceived", &OXTM_push_notification_received },
	{ "pushNotificationRegistered", &OXTM_push_notification_registered },
	{ "pushNotificationRegistrationError", &OXTM_push_notification_registration_error },
	{ "urlWakeUp", &OXTM_url_wake_up },
	{ "launchDataChanged", &OXTM_launch_data_changed },
	{ "browserStartedLoading", &OXTM_browser_started_loading },
	{ "browserFinishedLoading", &OXTM_browser_finished_loading },
	{ "browserLoadFailed", &OXTM_browser_load_failed },
	{ "soundFinishedOnChannel", &OXTM_sound_finished_on_channel },
	{ "adLoaded", &OXTM_ad_loaded },
	{ "adClicked", &OXTM_ad_clicked },
	{ "adLoadFailed", &OXTM_ad_load_failed },
	{ "adResizeStart", &OXTM_ad_resize_start },
	{ "adResizeEnd", &OXTM_ad_resize_end },
	{ "adExpandStart", &OXTM_ad_expand_start },
	{ "adExpandEnd", &OXTM_ad_expand_end },
	{ "scrollerDidScroll", &OXTM_scroller_did_scroll },
	{ "scrollerBeginDrag", &OXTM_scroller_begin_drag },
	{ "scrollerEndDrag", &OXTM_scroller_end_drag },
	{ "playerFinished", &OXTM_player_finished },
	{ "playerError", &OXTM_player_error },
	{ "playerPropertyAvailable", &OXTM_player_property_available },
	{ "inputBeginEditing", &OXTM_input_begin_editing },
	{ "inputEndEditing", &OXTM_input_end_editing },
	{ "inputReturnKey", &OXTM_input_return_key },
	{ "inputTextChanged", &OXTM_input_text_changed },
	{ "productDetailsReceived", &OXTM_product_details_received },
	{ "productRequestError", &OXTM_product_request_error },
	{ "nfcTagReceived", &OXTM_nfc_tag_received },
};

void OXTMobileNamesInitialize(void)
{
	for (size_t i = 0; i < sizeof(kMobileNames) / sizeof(kMobileNames[0]); i++)
		OXTNameCreateWithNativeChars((const char_t *)kMobileNames[i] . cstring, OXTCStringLength(kMobileNames[i] . cstring), *kMobileNames[i] . name_var);
}

void OXTMobileNamesFinalize(void)
{
	for (size_t i = 0; i < sizeof(kMobileNames) / sizeof(kMobileNames[0]); i++)
		OXTValueRelease(*kMobileNames[i] . name_var);
}

////////////////////////////////////////////////////////////////////////////////
