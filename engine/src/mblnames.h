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

#ifndef __OXT_MOBILE_NAMES__
#define __OXT_MOBILE_NAMES__

#include "oxtstring.h"

// The names of the messages that only a phone sends. Those that every system has are in
// oxtstring.h.

// Made when the engine starts, after the others, and let go of when it ends
void OXTMobileNamesInitialize(void);
void OXTMobileNamesFinalize(void);

extern OXTNameRef OXTM_touch_start;
extern OXTNameRef OXTM_touch_move;
extern OXTNameRef OXTM_touch_end;
extern OXTNameRef OXTM_touch_release;

extern OXTNameRef OXTM_motion_start;
extern OXTNameRef OXTM_motion_end;
extern OXTNameRef OXTM_motion_release;

extern OXTNameRef OXTM_acceleration_changed;

extern OXTNameRef OXTM_orientation_changed;

extern OXTNameRef OXTM_location_changed;

extern OXTNameRef OXTM_heading_changed;
extern OXTNameRef OXTM_purchase_updated;

extern OXTNameRef OXTM_rotation_rate_changed;
extern OXTNameRef OXTM_tracking_error;

extern OXTNameRef OXTM_local_notification_received;
extern OXTNameRef OXTM_push_notification_received;
extern OXTNameRef OXTM_push_notification_registered;
extern OXTNameRef OXTM_push_notification_registration_error;
extern OXTNameRef OXTM_url_wake_up;
extern OXTNameRef OXTM_launch_data_changed;

extern OXTNameRef OXTM_browser_started_loading;
extern OXTNameRef OXTM_browser_finished_loading;
extern OXTNameRef OXTM_browser_load_failed;

extern OXTNameRef OXTM_sound_finished_on_channel;

extern OXTNameRef OXTM_ad_loaded;
extern OXTNameRef OXTM_ad_clicked;
extern OXTNameRef OXTM_ad_load_failed;
extern OXTNameRef OXTM_ad_resize_start;
extern OXTNameRef OXTM_ad_resize_end;
extern OXTNameRef OXTM_ad_expand_start;
extern OXTNameRef OXTM_ad_expand_end;

extern OXTNameRef OXTM_scroller_did_scroll;
extern OXTNameRef OXTM_scroller_begin_drag;
extern OXTNameRef OXTM_scroller_end_drag;

extern OXTNameRef OXTM_player_finished;
extern OXTNameRef OXTM_player_error;
extern OXTNameRef OXTM_player_property_available;

extern OXTNameRef OXTM_input_begin_editing;
extern OXTNameRef OXTM_input_end_editing;
extern OXTNameRef OXTM_input_return_key;
extern OXTNameRef OXTM_input_text_changed;
extern OXTNameRef OXTM_product_details_received;
extern OXTNameRef OXTM_product_request_error;

extern OXTNameRef OXTM_nfc_tag_received;

#endif
