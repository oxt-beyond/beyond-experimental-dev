/* Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

// The commands and functions that scripts have on phones: pickers, the store, calendars,
// contacts, mail, sounds, notifications, ads and the phone's own controls (exec-misc.cpp,
// exec-pick.cpp and so on). These files are compiled for desktops too, but nothing of a
// desktop's engine calls them, as the system they ask is a phone's. Here a system that writes
// down what it is asked, and answers as a test says, takes that one's place. So these tests
// hold what the phone is asked for, and what a script gets for its answer.

#include "script_language.h"
#include "engine_with_objects.h"

// (A phone has all of this itself, and a server has a part of it)
#if (defined(_LINUX_DESKTOP) || defined(_MAC_DESKTOP) || defined(_WINDOWS_DESKTOP)) && !defined(MODE_SERVER)

#include "chunk.h"
#include "currentstacks.h"
#include "eventqueue.h"
#include "exec-mobile.h"
#include "exec-nativecontrol-property.h"
#include "hooks.h"
#include "image.h"
#include "messagepath.h"
#include "objptr.h"
#include "mblad.h"
#include "mblcalendar.h"
#include "mblcontact.h"
#include "mblcontrol.h"
#include "mbldc.h"
#include "mblnotification.h"
#include "mblstore.h"
#include "mblsyntax.h"
#include "osspec.h"
#include "scriptcontexts.h"
#include "templateobjects.h"
#include "widget-events.h"

#include <functional>
#include <map>
#include <sstream>

// What the phone is asked for, and its answer: whether it can, a text and a number
static std::string s_asked;
static bool s_can = true;
static std::string s_text = "an answer";
static int32_t s_number = 7;

static std::string as_text(OXTValueRef p_value)
{
	if (p_value == nil)
		return "(none)";
	if (OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeArray)
	{
		// Its elements, by their keys in order
		std::map<std::string, std::string> t_elements;
		uintptr_t t_iterator = 0;
		OXTNameRef t_key;
		OXTValueRef t_value;
		while (OXTArrayIterate((OXTArrayRef)p_value, t_iterator, t_key, t_value))
			t_elements[as_text(t_key)] = as_text(t_value);
		std::string t_text = "[";
		for (auto& t_element : t_elements)
			t_text += (t_text.size() == 1 ? "" : " ") + t_element.first + "=" + t_element.second;
		return t_text + "]";
	}
	OXTAutoStringRef t_string;
	OXTAutoStringRefAsUTF8String t_utf8;
	OXTExecContext ctxt;
	if (!ctxt.ConvertToString(p_value, &t_string) || !t_utf8.Lock(*t_string))
		return "(no text)";
	return *t_utf8;
}

static std::string as_text(bool p_value) { return p_value ? "yes" : "no"; }
static std::string as_text(const char *p_value) { return p_value; }
static std::string as_text(const std::string& p_value) { return p_value; }
template<typename T> static typename std::enable_if<std::is_arithmetic<T>::value || std::is_enum<T>::value, std::string>::type as_text(T p_value)
{
	std::ostringstream t_text;
	t_text << +p_value;
	return t_text.str();
}
static std::string as_text(const OXTRectangle& p_rect)
{
	return as_text(p_rect.x) + "," + as_text(p_rect.y) + "," + as_text(p_rect.width) + "," + as_text(p_rect.height);
}
static std::string as_text(const OXTDateTime& p_date)
{
	return as_text(p_date.year) + "-" + as_text(p_date.month) + "-" + as_text(p_date.day) + " " + as_text(p_date.hour) + ":" + as_text(p_date.minute);
}
static std::string as_text(const OXTDateTime *p_date)
{
	return p_date == nil ? "(none)" : as_text(*p_date);
}

static void write_down(void)
{
}
template<typename T, typename... More> static void write_down(const T& p_value, const More&... p_more)
{
	if (!s_asked.empty())
		s_asked += " ";
	s_asked += as_text(p_value);
	write_down(p_more...);
}
template<typename... All> static bool ask(const All&... p_all)
{
	write_down(p_all...);
	return s_can;
}
template<typename... All> static bool ask_text(OXTStringRef& r_text, const All&... p_all)
{
	write_down(p_all...);
	return s_can && OXTStringCreateWithCString(s_text.c_str(), r_text);
}
template<typename T, typename... All> static bool ask_number(T& r_number, const All&... p_all)
{
	write_down(p_all...);
	if (s_can)
		r_number = T(s_number);
	return s_can;
}
template<typename... All> static bool ask_array(OXTArrayRef& r_array, const All&... p_all)
{
	write_down(p_all...);
	if (!s_can || !OXTArrayCreateMutable(r_array))
		return false;
	OXTAutoStringRef t_text;
	return OXTStringCreateWithCString(s_text.c_str(), &t_text) && OXTArrayStoreValue(r_array, false, OXTNAME("text"), *t_text);
}

////////////////////////////////////////////////////////////////////////////////

// The stand-in

bool OXTSystemGetDeviceToken(OXTStringRef& r) { return ask_text(r, "token"); }
bool OXTSystemGetTrackingAuthorizationStatus(OXTStringRef& r) { return ask_text(r, "tracking"); }
bool OXTSystemGetLaunchUrl(OXTStringRef& r) { return ask_text(r, "launch url"); }
bool OXTSystemGetLaunchData(OXTArrayRef& r) { return ask_array(r, "launch data"); }
bool OXTSystemBeep(int32_t p_times) { return ask("beep", p_times); }
bool OXTSystemVibrate(int32_t p_times) { return ask("vibrate", p_times); }
bool OXTSystemGetDeviceModel(OXTStringRef& r) { return ask_text(r, "model"); }
bool OXTSystemGetDeviceResolution(OXTStringRef& r) { return ask_text(r, "resolution"); }
bool OXTSystemSetDeviceUseResolution(bool p_use, bool p_control) { return ask("use resolution", p_control); }
bool OXTSystemGetDeviceScale(real64_t& r) { return ask_number(r, "scale"); }
bool OXTSystemGetPixelDensity(real64_t& r) { return ask_number(r, "density"); }
bool OXTSystemSetStatusBarStyle(intenum_t p_style) { return ask("status bar style", p_style); }
bool OXTSystemShowStatusBar() { return ask("show status bar"); }
bool OXTSystemHideStatusBar() { return ask("hide status bar"); }
bool OXTSystemSetKeyboardType(intenum_t p_type) { return ask("keyboard", p_type); }
bool OXTSystemSetKeyboardReturnKey(intenum_t p_type) { return ask("return key", p_type); }
bool OXTSystemSetKeyboardDisplay(intenum_t p_type) { return ask("keyboard display", p_type); }
bool OXTSystemGetPreferredLanguages(OXTStringRef& r) { return ask_text(r, "languages"); }
bool OXTSystemGetCurrentLocale(OXTStringRef& r) { return ask_text(r, "locale"); }
bool OXTSystemGetSystemIdentifier(OXTStringRef& r) { return ask_text(r, "system id"); }
bool OXTSystemGetApplicationIdentifier(OXTStringRef& r) { return ask_text(r, "application id"); }
bool OXTSystemGetIdentifierForVendor(OXTStringRef& r) { return ask_text(r, "vendor id"); }
bool OXTSystemSetReachabilityTarget(OXTStringRef p_host) { return ask("reach", p_host); }
bool OXTSystemGetReachabilityTarget(OXTStringRef& r) { return ask_text(r, "reached"); }
bool OXTSystemExportImageToAlbum(OXTStringRef& r_result, OXTDataRef p_data, OXTStringRef p_name, OXTStringRef p_extension, bool p_raw)
{
	return ask_text(r_result, "export", OXTDataGetLength(p_data), p_name, p_extension, p_raw);
}
bool OXTSystemSetRedrawInterval(int32_t p_interval) { return ask("redraw interval", p_interval); }
bool OXTSystemSetAnimateAutorotation(bool p_enabled) { return ask("animate rotation", p_enabled); }
bool OXTSystemFileSetDoNotBackup(OXTStringRef p_path, bool p_no) { return ask("no backup", p_path, p_no); }
bool OXTSystemFileGetDoNotBackup(OXTStringRef p_path, bool& r) { return ask_number(r, "no backup?", p_path); }
bool OXTSystemFileSetDataProtection(OXTStringRef p_path, OXTStringRef p_how, OXTStringRef& r_status)
{
	// (Its text says what went wrong)
	ask("protect", p_path, p_how);
	return !s_can ? OXTStringCreateWithCString(s_text.c_str(), r_status) && false : true;
}
bool OXTSystemFileGetDataProtection(OXTStringRef p_path, OXTStringRef& r) { return ask_text(r, "protected?", p_path); }
bool OXTSystemBuildInfo(OXTStringRef p_key, OXTStringRef& r) { return ask_text(r, "build info", p_key); }
bool OXTSystemRequestPermission(OXTStringRef p_which, bool& r) { return ask_number(r, "request", p_which); }
bool OXTSystemPermissionExists(OXTStringRef p_which, bool& r) { return ask_number(r, "exists?", p_which); }
bool OXTSystemHasPermission(OXTStringRef p_which, bool& r) { return ask_number(r, "has?", p_which); }
bool OXTSystemEnableRemoteControl() { return ask("remote on"); }
bool OXTSystemDisableRemoteControl() { return ask("remote off"); }
bool OXTSystemGetRemoteControlEnabled(bool& r) { return ask_number(r, "remote?"); }
bool OXTSystemSetRemoteControlDisplayProperties(OXTExecContext&, OXTArrayRef p_array) { return ask("remote shows", p_array); }
bool OXTSystemNFCIsAvailable(void) { return ask("nfc there?"); }
bool OXTSystemNFCIsEnabled(void) { return ask("nfc on?"); }
void OXTSystemEnableNFCDispatch(void) { ask("nfc on"); }
void OXTSystemDisableNFCDispatch(void) { ask("nfc off"); }
void OXTSystemLockIdleTimer() { ask("lock idle timer"); }
void OXTSystemUnlockIdleTimer() { ask("unlock idle timer"); }
bool OXTSystemIdleTimerLocked() { return ask("idle timer locked?"); }
bool OXTSystemCanSendTextMessage() { return ask("can send message?"); }
bool OXTSystemComposeTextMessage(OXTStringRef p_to, OXTStringRef p_body) { return ask("message", p_to, p_body); }
bool OXTSystemBusyIndicatorStart(intenum_t p_kind, OXTStringRef p_label, int32_t p_opacity) { return ask("busy", p_kind, p_label, p_opacity); }
bool OXTSystemBusyIndicatorStop() { return ask("not busy"); }
bool OXTSystemActivityIndicatorStart(intenum_t p_kind, integer_t p_x, integer_t p_y) { return ask("active", p_kind, p_x, p_y); }
bool OXTSystemActivityIndicatorStop() { return ask("not active"); }

// (A desktop's engine keeps no touches)
void OXTEventQueueClearTouches(void) { ask("clear the queue's touches"); }
void OXTScreenDC::clear_touches(void) { ask("clear the screen's touches"); }
void OXTTouchForgetAll(void) { ask("forget the touches"); }

void OXTS_downloadurl(OXTObjectHandle, OXTStringRef p_url, OXTStringRef p_file) { ask("download", p_url, p_file); }
void OXTS_seturlsslverification(bool p_enabled) { ask("verify ssl", p_enabled); }

static OXTRectangle a_rect(int p_x, int p_y, int p_width, int p_height)
{
	OXTRectangle t_rect;
	t_rect.x = p_x;
	t_rect.y = p_y;
	t_rect.width = p_width;
	t_rect.height = p_height;
	return t_rect;
}
static OXTDateTime a_date(int p_year, int p_month, int p_day, int p_hour, int p_minute)
{
	OXTDateTime t_date;
	memset(&t_date, 0, sizeof(t_date));
	t_date.year = p_year;
	t_date.month = p_month;
	t_date.day = p_day;
	t_date.hour = p_hour;
	t_date.minute = p_minute;
	return t_date;
}

// (A picker that is left with its button says so)
static bool s_cancelled = false;
static bool pick(const char *p_what, OXTDateTime *p_current, OXTDateTime *p_min, OXTDateTime *p_max, int32_t p_step, bool p_cancel, bool p_done, OXTDateTime *r_result, bool& r_cancelled, const OXTRectangle& p_rect)
{
	ask(p_what, p_current, p_min, p_max, p_step, p_cancel, p_done, p_rect);
	*r_result = a_date(2027, 1, 2, 15, 30);
	r_cancelled = s_cancelled;
	return s_can;
}
bool OXTSystemPickDate(OXTDateTime *p_current, OXTDateTime *p_min, OXTDateTime *p_max, bool p_cancel, bool p_done, OXTDateTime *r_result, bool& r_cancelled, OXTRectangle p_rect)
{
	return pick("date", p_current, p_min, p_max, 0, p_cancel, p_done, r_result, r_cancelled, p_rect);
}
bool OXTSystemPickTime(OXTDateTime *p_current, OXTDateTime *p_min, OXTDateTime *p_max, int32_t p_step, bool p_cancel, bool p_done, OXTDateTime *r_result, bool& r_cancelled, OXTRectangle p_rect)
{
	return pick("time", p_current, p_min, p_max, p_step, p_cancel, p_done, r_result, r_cancelled, p_rect);
}
bool OXTSystemPickDateAndTime(OXTDateTime *p_current, OXTDateTime *p_min, OXTDateTime *p_max, int32_t p_step, bool p_cancel, bool p_done, OXTDateTime *r_result, bool& r_cancelled, OXTRectangle p_rect)
{
	return pick("date and time", p_current, p_min, p_max, p_step, p_cancel, p_done, r_result, r_cancelled, p_rect);
}
static uindex_t s_picked[2] = { 2, 1 };
bool OXTSystemPickOption(OXTPickList *p_lists, uindex_t p_count, uindex_t *& r_result, uindex_t& r_count, bool p_hilited, bool p_picker, bool p_cancel, bool p_done, bool& r_cancelled, OXTRectangle p_rect)
{
	ask("option");
	for (uindex_t i = 0; i < p_count; i++)
	{
		std::string t_list;
		for (uindex_t j = 0; j < p_lists[i].option_count; j++)
			t_list += (j == 0 ? "" : "|") + as_text(p_lists[i].options[j]);
		ask(t_list, p_lists[i].initial);
	}
	ask(p_hilited, p_picker, p_cancel, p_done, p_rect);
	r_result = s_picked;
	r_count = p_count;
	r_cancelled = s_cancelled;
	return s_can;
}
bool OXTSystemPickMedia(OXTMediaType p_types, bool p_multiple, OXTStringRef& r) { return ask_text(r, "media", p_types, p_multiple); }
OXTCameraFeaturesType OXTSystemGetSpecificCameraFeatures(OXTCameraSourceType p_source) { ask("camera", p_source); return 5; }
OXTCamerasFeaturesType OXTSystemGetAllCameraFeatures() { ask("cameras"); return 9; }
bool OXTSystemCanAcquirePhoto(OXTPhotoSourceType p_source) { return ask("can take photo?", p_source); }

// (A photo, or only a text about it)
static std::string s_photo;
static bool s_photo_fails = false;
bool OXTSystemAcquirePhoto(OXTPhotoSourceType p_source, int32_t p_width, int32_t p_height, void *& r_data, size_t& r_size, OXTStringRef& r_result)
{
	ask("photo", p_source, p_width, p_height);
	if (!s_photo.empty())
	{
		r_data = (void *)s_photo.data();
		r_size = s_photo.size();
	}
	return !s_photo_fails && OXTStringCreateWithCString(s_text.c_str(), r_result);
}

bool OXTSystemPlaySoundOnChannel(OXTStringRef p_channel, OXTStringRef p_file, OXTSoundChannelPlayType p_type, OXTObjectHandle) { return ask("play", p_channel, p_file, p_type); }
bool OXTSystemStopSoundChannel(OXTStringRef p_channel) { return ask("stop", p_channel); }
bool OXTSystemPauseSoundChannel(OXTStringRef p_channel) { return ask("pause", p_channel); }
bool OXTSystemResumeSoundChannel(OXTStringRef p_channel) { return ask("resume", p_channel); }
bool OXTSystemDeleteSoundChannel(OXTStringRef p_channel) { return ask("delete", p_channel); }
bool OXTSystemSetSoundChannelVolume(OXTStringRef p_channel, int32_t p_volume) { return ask("volume", p_channel, p_volume); }
bool OXTSystemSoundChannelVolume(OXTStringRef p_channel, int32_t& r) { return ask_number(r, "volume?", p_channel); }
bool OXTSystemSoundChannelStatus(OXTStringRef p_channel, intenum_t& r) { return ask_number(r, "status?", p_channel); }
bool OXTSystemSoundOnChannel(OXTStringRef p_channel, OXTStringRef& r) { return ask_text(r, "sound?", p_channel); }
bool OXTSystemNextSoundOnChannel(OXTStringRef p_channel, OXTStringRef& r) { return ask_text(r, "next sound?", p_channel); }
bool OXTSystemListSoundChannels(OXTStringRef& r) { return ask_text(r, "channels"); }
bool OXTSystemSetAudioCategory(intenum_t p_category) { return ask("category", p_category); }

static bool s_can_mail = true;
void OXTSystemGetCanSendMail(bool& r) { ask("can mail?"); r = s_can_mail; }
void OXTSystemSendMail(OXTStringRef p_to, OXTStringRef p_cc, OXTStringRef p_subject, OXTStringRef p_body, OXTStringRef& r) { ask_text(r, "mail", p_to, p_cc, p_subject, p_body); }
void OXTSystemSendMailWithAttachments(OXTStringRef p_to, OXTStringRef p_cc, OXTStringRef p_bcc, OXTStringRef p_subject, OXTStringRef p_body, OXTMailType p_type, OXTAttachmentData *p_attachments, uindex_t p_count, OXTStringRef& r)
{
	ask_text(r, "mail", p_type, p_to, p_cc, p_bcc, p_subject, p_body);
	for (uindex_t i = 0; i < p_count; i++)
	{
		ask("with", p_attachments[i].data, p_attachments[i].file, p_attachments[i].type, p_attachments[i].name);
		OXTValueRelease(p_attachments[i].data);
		OXTValueRelease(p_attachments[i].file);
		OXTValueRelease(p_attachments[i].type);
		OXTValueRelease(p_attachments[i].name);
	}
}

bool OXTArrayDataToCalendar(OXTArrayRef p_array, OXTCalendar& r)
{
	OXTValueRef t_title;
	if (!OXTArrayFetchValue(p_array, false, OXTNAME("title"), t_title))
		return false;
	r.mctitle = (OXTStringRef)t_title;
	return true;
}
bool OXTSystemShowEvent(OXTStringRef p_id, OXTStringRef& r) { return ask_text(r, "show", p_id); }
bool OXTSystemCreateEvent(OXTStringRef& r) { return ask_text(r, "create"); }
bool OXTSystemUpdateEvent(OXTStringRef p_id, OXTStringRef& r) { return ask_text(r, "update", p_id); }
bool OXTSystemGetEventData(OXTExecContext&, OXTStringRef p_id, OXTArrayRef& r) { return ask_array(r, "event", p_id); }
bool OXTSystemRemoveEvent(OXTStringRef p_id, bool p_all, OXTStringRef& r) { return ask_text(r, "remove", p_id, p_all); }
bool OXTSystemAddEvent(const OXTCalendar& p_event, OXTStringRef& r) { return ask_text(r, "add", *p_event.mctitle); }
bool OXTSystemGetCalendarsEvent(OXTStringRef& r) { return ask_text(r, "calendars"); }
bool OXTSystemFindEvent(OXTDateTime p_start, OXTDateTime p_end, OXTStringRef& r) { return ask_text(r, "find", p_start, p_end); }

bool OXTSystemPickContact(int32_t& r) { return ask_number(r, "pick contact"); }
bool OXTSystemShowContact(int32_t p_id, int32_t& r) { return ask_number(r, "show contact", p_id); }
bool OXTSystemCreateContact(int32_t& r) { return ask_number(r, "create contact"); }
bool OXTSystemUpdateContact(OXTArrayRef p_contact, OXTStringRef p_title, OXTStringRef p_message, OXTStringRef p_name, int32_t& r) { return ask_number(r, "update contact", p_contact, p_title, p_message, p_name); }
bool OXTSystemGetContactData(int32_t p_id, OXTArrayRef& r) { return ask_array(r, "contact", p_id); }
bool OXTSystemRemoveContact(int32_t p_id) { return ask("remove contact", p_id); }
bool OXTSystemAddContact(OXTArrayRef p_contact, int32_t& r) { return ask_number(r, "add contact", p_contact); }
bool OXTSystemFindContact(OXTStringRef p_name, OXTStringRef& r) { return ask_text(r, "find contact", p_name); }

bool OXTSystemCreateLocalNotification(OXTStringRef p_body, OXTStringRef p_action, OXTStringRef p_info, OXTDateTime p_date, bool p_sound, int32_t p_badge, int32_t& r) { return ask_number(r, "notify", p_body, p_action, p_info, p_date, p_sound, p_badge); }
bool OXTSystemGetRegisteredNotifications(OXTStringRef& r) { return ask_text(r, "notifications"); }
bool OXTSystemGetNotificationDetails(int32_t p_id, OXTNotification& r)
{
	r.body = OXTSTR("the body");
	r.action = OXTSTR("the title");
	r.user_info = OXTSTR("the payload");
	r.time = 3;
	r.badge_value = 4;
	r.play_sound = true;
	return ask("notification", p_id);
}
bool OXTSystemCancelLocalNotification(uint32_t p_id) { return ask("cancel", p_id); }
bool OXTSystemCancelAllLocalNotifications() { return ask("cancel all"); }
bool OXTSystemGetNotificationBadgeValue(uint32_t& r) { return ask_number(r, "badge?"); }
bool OXTSystemSetNotificationBadgeValue(uint32_t p_value) { return ask("badge", p_value); }

void OXTSystemGetAllowedOrientations(uint32_t& r) { ask_number(r, "allowed?"); }
void OXTSystemSetAllowedOrientations(uint32_t p_which) { ask("allow", p_which); }
void OXTSystemGetOrientation(OXTOrientation& r) { ask("orientation?"); r = ORIENTATION_LANDSCAPE_LEFT_BIT; }
void OXTSystemGetDeviceOrientation(OXTOrientation& r) { ask("device's orientation?"); r = ORIENTATION_FACE_UP_BIT; }
void OXTSystemLockOrientation() { ask("lock orientation"); }
void OXTSystemUnlockOrientation() { ask("unlock orientation"); }
void OXTSystemGetOrientationLocked(bool& r) { ask_number(r, "orientation locked?"); }

////////////////////////////////////////////////////////////////////////////////

// The store: purchase 7, of the product "gold"

static OXTPurchase s_purchase;

static void purchase_get_quantity(OXTExecContext&, OXTPurchase *p_purchase, uinteger_t& r) { r = p_purchase->ref_count; }
static void purchase_set_quantity(OXTExecContext&, OXTPurchase *p_purchase, uinteger_t p) { p_purchase->ref_count = p; }
static void purchase_get_product(OXTExecContext&, OXTPurchase *p_purchase, OXTStringRef& r) { r = OXTValueRetain(p_purchase->prod_id); }
static OXTPropertyInfo s_purchase_properties[] =
{
	{ P_PURCHASE_QUANTITY, false, kOXTPropertyTypeUInt32, nil, (void *)OXTPurchasePropertyThunkGetUInt32(purchase_get_quantity), (void *)OXTPurchasePropertyThunkSetUInt32(purchase_set_quantity), false, false, kOXTPropertyInfoChunkTypeNone },
	{ P_PRODUCT_IDENTIFIER, false, kOXTPropertyTypeString, nil, (void *)OXTPurchasePropertyThunkGetString(purchase_get_product), nil, false, false, kOXTPropertyInfoChunkTypeNone },
};
static OXTPurchasePropertyTable s_purchase_table = { 2, s_purchase_properties };
const OXTPurchasePropertyTable *getpropertytable(void) { return &s_purchase_table; }

bool OXTPurchaseLookupProperty(OXTStringRef p_name, Properties& r_property)
{
	std::string t_name = as_text(p_name);
	if (t_name == "quantity")
		r_property = P_PURCHASE_QUANTITY;
	else if (t_name == "productIdentifier")
		r_property = P_PRODUCT_IDENTIFIER;
	else if (t_name == "signature")
		r_property = P_SIGNATURE;
	else
		return false;
	return true;
}
bool OXTPurchaseList(OXTStringRef& r) { return ask_text(r, "purchases"); }
bool OXTPurchaseFindByProdId(OXTStringRef p_id, OXTPurchase *& r) { r = &s_purchase; return as_text(p_id) == "gold"; }
bool OXTPurchaseFindById(uint32_t p_id, OXTPurchase *& r) { r = &s_purchase; return p_id == s_purchase.id; }
bool OXTPurchaseCreate(OXTStringRef p_id, void *, OXTPurchase *& r) { r = &s_purchase; return ask("create", p_id); }
bool OXTPurchaseSendRequest(OXTPurchase *p_purchase) { return ask("request", p_purchase->id); }
bool OXTPurchaseConfirmDelivery(OXTPurchase *p_purchase) { return ask("confirm", p_purchase->id); }
void OXTPurchaseVerify(OXTPurchase *p_purchase, bool p_verified) { ask("verify", p_purchase->id, p_verified); }
bool OXTStoreCanMakePurchase() { return ask("can buy?"); }
bool OXTStoreEnablePurchaseUpdates() { return ask("updates on"); }
bool OXTStoreDisablePurchaseUpdates() { return ask("updates off"); }
bool OXTStoreRestorePurchases() { return ask("restore"); }
bool OXTStoreMakePurchase(OXTStringRef p_id, OXTStringRef p_quantity, OXTStringRef p_payload) { return ask("buy", p_id, p_quantity, p_payload); }
bool OXTStoreProductSetType(OXTStringRef p_id, OXTStringRef p_type) { return ask("type", p_id, p_type); }
bool OXTStoreConsumePurchase(OXTStringRef p_id) { return ask("consume", p_id); }
bool OXTPurchaseStateToString(OXTPurchaseState p_state, const char *& r)
{
	r = p_state == kOXTPurchaseStateError ? "error" : "initialized";
	return p_state != kOXTPurchaseStateUnknown;
}
bool OXTPurchaseGetError(OXTPurchase *, OXTStringRef& r) { return ask_text(r, "error?"); }
bool OXTStoreRequestProductDetails(OXTStringRef p_id) { return ask("request details", p_id); }

////////////////////////////////////////////////////////////////////////////////

// Ads

static OXTAd *s_ads = nil;
static std::string s_ad_key;

OXTAd::OXTAd(void) : m_next(nil), m_references(1), m_id(1), m_name(nil) {}
OXTAd::~OXTAd(void) { OXTValueRelease(m_name); }
void OXTAd::Retain(void) { m_references++; }
void OXTAd::Release(void)
{
	if (--m_references != 0)
		return;
	for (OXTAd **t_link = &s_ads; *t_link != nil; t_link = &(*t_link)->m_next)
		if (*t_link == this)
		{
			*t_link = m_next;
			break;
		}
	delete this;
}
OXTStringRef OXTAd::GetName() { return m_name; }
bool OXTAd::SetName(OXTStringRef p_name) { m_name = OXTValueRetain(p_name); return true; }
void OXTAd::SetOwner(OXTObjectHandle p_owner) { m_object = p_owner; }
OXTAd *OXTAd::GetNext() { return m_next; }
void OXTAd::SetNext(OXTAd *p_next) { m_next = p_next; }
bool OXTAd::FindByNameOrId(OXTStringRef p_name, OXTAd *& r_ad)
{
	for (OXTAd *t_ad = s_ads; t_ad != nil; t_ad = t_ad->m_next)
		if (OXTStringIsEqualTo(t_ad->m_name, p_name, kOXTStringOptionCompareCaseless))
		{
			r_ad = t_ad;
			return true;
		}
	return false;
}
bool OXTAdInneractiveKeyIsNil(void) { return s_ad_key.empty(); }
bool OXTAdSetInneractiveKey(OXTStringRef p_key) { s_ad_key = as_text(p_key); return !s_ad_key.empty(); }
OXTAd *OXTAdGetStaticAdsPtr() { return s_ads; }
void OXTAdSetStaticAdsPtr(OXTAd *p_ads) { s_ads = p_ads; }
OXTAdType OXTAdTypeFromString(OXTStringRef p_type)
{
	std::string t_type = as_text(p_type);
	return t_type == "banner" ? kOXTAdTypeBanner : t_type == "full screen" ? kOXTAdTypeFullscreen : kOXTAdTypeUnknown;
}

namespace
{
class TestAd : public OXTAd
{
public:
	bool Create(void) override { return ask("create ad"); }
	void Delete(void) override {}
	bool GetVisible(void) override { return m_visible; }
	void SetVisible(bool p_visible) override { m_visible = p_visible; }
	OXTAdTopLeft GetTopLeft() override { return m_top_left; }
	void SetTopLeft(OXTAdTopLeft p_top_left) override { m_top_left = p_top_left; }

private:
	bool m_visible = true;
	OXTAdTopLeft m_top_left = { 1, 2 };
};
}

static bool s_can_make_ad = true;
bool OXTSystemInneractiveAdCreate(OXTExecContext&, OXTAd *& r_ad, OXTAdType p_type, uint32_t p_x, uint32_t p_y, uint32_t p_timeout, OXTArrayRef)
{
	ask("ad", p_type, p_x, p_y, p_timeout);
	if (s_can_make_ad)
		r_ad = new TestAd;
	return s_can_make_ad;
}

////////////////////////////////////////////////////////////////////////////////

// The phone's own controls: one kind, with a property and an action of each sort

static OXTNativeControl *s_control = nil;
static bool s_can_make_control = true;

OXTPropertyInfo OXTNativeControl::kProperties[] =
{
	DEFINE_RW_CTRL_PROPERTY(P_NAME, OptionalString, OXTNativeControl, Name)
	DEFINE_RO_CTRL_PROPERTY(P_ID, UInt32, OXTNativeControl, Id)
};
OXTObjectPropertyTable OXTNativeControl::kPropertyTable = { nil, 2, &kProperties[0], nil };
OXTNativeControlActionTable OXTNativeControl::kActionTable = { nil, 0, nil };

OXTNativeControl::OXTNativeControl(void) : m_deleted(false), m_next(nil), m_references(1), m_id(12), m_name(nil) {}
OXTNativeControl::~OXTNativeControl(void) { OXTValueRelease(m_name); }
void OXTNativeControl::Release(void)
{
	if (--m_references != 0)
		return;
	s_control = nil;
	delete this;
}
uint32_t OXTNativeControl::GetId(void) { return m_id; }
void OXTNativeControl::GetName(OXTStringRef& r_name) { r_name = m_name == nil ? nil : OXTValueRetain(m_name); }
bool OXTNativeControl::SetName(OXTStringRef p_name)
{
	OXTValueRelease(m_name);
	m_name = p_name == nil ? nil : OXTValueRetain(p_name);
	return true;
}
void OXTNativeControl::SetOwner(OXTObject *p_owner) { m_object = p_owner == nil ? nil : p_owner->GetHandle(); }
void OXTNativeControl::GetId(OXTExecContext&, uinteger_t& r_id) { r_id = m_id; }
void OXTNativeControl::GetName(OXTExecContext&, OXTStringRef& r_name) { GetName(r_name); }
void OXTNativeControl::SetName(OXTExecContext&, OXTStringRef p_name) { SetName(p_name); }
static bool s_control_is_target = false;
OXTNativeControl *OXTNativeControl::CurrentTarget(void) { return s_control_is_target ? s_control : nil; }
bool OXTNativeControl::FindByNameOrId(OXTStringRef p_name, OXTNativeControl *& r_control)
{
	if (s_control == nil || (as_text(p_name) != as_text(s_control->m_name) && as_text(p_name) != "12"))
		return false;
	r_control = s_control;
	return true;
}

namespace
{
class TestControl : public OXTNativeControl
{
public:
	bool Create(void) override { return true; }
	void Delete(void) override { ask("delete control"); }
	OXTNativeControlType GetType(void) override { return kOXTNativeControlTypePlayer; }
	const OXTObjectPropertyTable *getpropertytable(void) const override { return &kPropertyTable; }
	const OXTNativeControlActionTable *getactiontable(void) const override { return &kActionTable; }

	void GetColor(OXTExecContext&, OXTNativeControlColor& r) { r = m_color; }
	void SetColor(OXTExecContext&, const OXTNativeControlColor& p) { m_color = p; }
	void GetRate(OXTExecContext&, OXTNativeControlDecelerationRate& r) { r = m_rate; }
	void SetRate(OXTExecContext&, const OXTNativeControlDecelerationRate& p) { m_rate = p; }
	void GetInsets(OXTExecContext&, OXTNativeControlIndicatorInsets& r) { r = m_insets; }
	void SetInsets(OXTExecContext&, const OXTNativeControlIndicatorInsets& p)
	{
		m_insets = p;
		m_insets.has_insets = true;
	}
	void GetRange(OXTExecContext&, OXTNativeControlRange& r) { r = m_range; }
	void SetRange(OXTExecContext&, const OXTNativeControlRange& p) { m_range = p; }
	void GetState(OXTExecContext&, OXTNativeControlPlaybackState& r) { r = kOXTNativeControlPlaybackStateSeekingForward; }

	void ExecPlay(OXTExecContext&) { ask("play"); }
	void ExecLoad(OXTExecContext&, OXTStringRef p_url, OXTStringRef p_text) { ask("load", p_url, p_text); }
	void ExecRun(OXTExecContext&, OXTStringRef p_script) { ask("run", p_script); }
	void ExecReload(OXTExecContext&, integer_t *p_times) { ask("reload", p_times == nil ? -1 : *p_times); }
	void ExecScroll(OXTExecContext&, integer_t p_start, integer_t p_end) { ask("scroll", p_start, p_end); }
	void ExecSnapshot(OXTExecContext&, integer_t p_time, integer_t *p_width, integer_t *p_height) { ask("snapshot", p_time, p_width == nil ? -1 : *p_width, p_height == nil ? -1 : *p_height); }

private:
	static OXTPropertyInfo kProperties[];
	static OXTObjectPropertyTable kPropertyTable;
	static OXTNativeControlActionInfo kActions[];
	static OXTNativeControlActionTable kActionTable;

	OXTNativeControlColor m_color = { 0, 0, 0, 0xFFFF };
	OXTNativeControlDecelerationRate m_rate = { kOXTNativeControlDecelerationRateNormal, 0.5 };
	OXTNativeControlIndicatorInsets m_insets = { false, 0, 0, 0, 0 };
	OXTNativeControlRange m_range = { 0, 0 };
};

OXTPropertyInfo TestControl::kProperties[] =
{
	DEFINE_RW_CTRL_CUSTOM_PROPERTY(P_BACKGROUND_COLOR, NativeControlColor, TestControl, Color)
	DEFINE_RW_CTRL_CUSTOM_PROPERTY(P_DECELERATION_RATE, NativeControlDecelerationRate, TestControl, Rate)
	DEFINE_RW_CTRL_CUSTOM_PROPERTY(P_INDICATOR_INSETS, NativeControlIndicatorInsets, TestControl, Insets)
	DEFINE_RW_CTRL_CUSTOM_PROPERTY(P_SELECTED_RANGE, NativeControlRange, TestControl, Range)
	DEFINE_RO_CTRL_ENUM_PROPERTY(P_PLAYBACK_STATE, NativeControlPlaybackState, TestControl, State)
	DEFINE_UNAVAILABLE_CTRL_PROPERTY(P_LOAD_STATE)
};
OXTObjectPropertyTable TestControl::kPropertyTable = { &OXTNativeControl::kPropertyTable, sizeof(kProperties) / sizeof(kProperties[0]), &kProperties[0], nil };
OXTNativeControlActionInfo TestControl::kActions[] =
{
	DEFINE_CTRL_EXEC_METHOD(Play, Void, TestControl, Play)
	DEFINE_CTRL_EXEC_BINARY_METHOD(Load, String_String, TestControl, String, String, Load)
	DEFINE_CTRL_EXEC_UNARY_METHOD(Execute, String, TestControl, String, Run)
	DEFINE_CTRL_EXEC_UNARY_METHOD(Reload, OptInteger, TestControl, OptionalInt32, Reload)
	DEFINE_CTRL_EXEC_BINARY_METHOD(FlashScrollIndicators, Integer_Integer, TestControl, Int32, Int32, Scroll)
	DEFINE_CTRL_EXEC_TERNARY_METHOD(Snapshot, Integer_OptInteger_OptInteger, TestControl, Int32, OptionalInt32, OptionalInt32, Snapshot)
	// (A signature without a name, for which the part of the engine is asked. The
	// type has room for no number above 7)
	{ false, kOXTNativeControlActionStop, (OXTNativeControlActionSignature)7, nil },
};
OXTNativeControlActionTable TestControl::kActionTable = { &OXTNativeControl::kActionTable, sizeof(kActions) / sizeof(kActions[0]), &kActions[0] };

// The names, which a part of the engine makes known with a hook
bool lookup(OXTStringRef p_name, const std::map<std::string, intenum_t>& p_names, intenum_t& r_value)
{
	auto t_found = p_names.find(as_text(p_name));
	if (t_found == p_names.end())
		return false;
	r_value = t_found->second;
	return true;
}
bool lookup_type(OXTStringRef p_name, intenum_t& r) { return lookup(p_name, {{"player", kOXTNativeControlTypePlayer}}, r); }
bool lookup_property(OXTStringRef p_name, intenum_t& r)
{
	return lookup(p_name, {{"name", P_NAME}, {"id", P_ID}, {"backgroundColor", P_BACKGROUND_COLOR}, {"decelerationRate", P_DECELERATION_RATE},
			{"indicatorInsets", P_INDICATOR_INSETS}, {"selectedRange", P_SELECTED_RANGE}, {"playbackState", P_PLAYBACK_STATE}, {"loadState", P_LOAD_STATE}, {"visible", P_VISIBLE}}, r);
}
bool lookup_action(OXTStringRef p_name, intenum_t& r)
{
	return lookup(p_name, {{"play", kOXTNativeControlActionPlay}, {"load", kOXTNativeControlActionLoad}, {"execute", kOXTNativeControlActionExecute}, {"reload", kOXTNativeControlActionReload},
			{"scroll", kOXTNativeControlActionFlashScrollIndicators}, {"snapshot", kOXTNativeControlActionSnapshot}, {"stop", kOXTNativeControlActionStop}, {"pause", kOXTNativeControlActionPause}}, r);
}
bool create_control(intenum_t, void *& r_control) { r_control = s_control; return true; }
bool perform_action(intenum_t p_action, void *, OXTValueRef *p_arguments, uindex_t p_count) { return p_count != 0 && ask("does", p_action, p_arguments[0]); }
OXTHookNativeControlsDescriptor s_hook = { lookup_type, lookup_property, lookup_action, create_control, perform_action };
}

bool OXTNativeControl::CreateWithType(OXTNativeControlType p_type, OXTNativeControl *& r_control)
{
	ask("control", p_type);
	s_control = new TestControl;
	r_control = s_control;
	return s_can_make_control;
}

////////////////////////////////////////////////////////////////////////////////

namespace
{

// (Its wait is for the phone to send its touches)
class Screen : public OXTUIDC
{
public:
	Boolean wait(real8 p_seconds, Boolean, Boolean) override { return ask("wait", p_seconds); }
};

class phone_commands : public EngineWithObjects
{
protected:
	typedef std::function<void(OXTExecContext&)> Command;

	void SetUp() override
	{
		EngineWithObjects::SetUp();
		ASSERT_TRUE(OXTScriptResultInitialize());
		// (Who has the fingers and the mouse)
		OXTWidgetEventsInitialize();
		m_stack = make_stack();
		m_stack->setparent(OXTdispatcher);
		OXTdispatcher->appendstack(m_stack);
		m_stack->setname(OXTNAME("phone"));
		m_card = make_card(m_stack, "a");
		m_stack->appendcard(m_card);
		OXTDefaultStackSetForGood(m_stack);
		m_screen = OXTscreen;
		s_asked.clear();
		s_can = true;
		s_text = "an answer";
		s_number = 7;
		s_cancelled = false;
		s_photo.clear();
		s_photo_fails = false;
		s_can_mail = true;
		s_can_make_ad = true;
		s_ad_key.clear();
		s_can_make_control = true;
		s_control_is_target = false;
		s_purchase.prod_id = OXTSTR("gold");
		s_purchase.id = 7;
		s_purchase.state = kOXTPurchaseStateInitialized;
		s_purchase.ref_count = 2;
	}

	void TearDown() override
	{
		while (s_ads != nil)
			s_ads->Release();
		if (s_control != nil)
			s_control->Release();
		OXTScreenReplace(m_screen);
		OXTDefaultStackSetForGood(nil);
		OXTdispatcher->removestack(m_stack);
		delete m_stack;
		OXTWidgetEventsFinalize();
		OXTScriptResultFinalize();
		EngineWithObjects::TearDown();
	}

	// What the phone is asked for by a command, and "error" if the command ends with one
	std::string asked(const Command& p_command)
	{
		s_asked.clear();
		OXTExecContext ctxt(m_stack, nil, nil);
		OXTScriptCaller t_caller(ctxt);
		p_command(ctxt);
		std::string t_asked = s_asked;
		if (ctxt.HasError())
			t_asked += " error";
		OXTeerror->clear();
		return t_asked;
	}

	// The same for a phone that cannot do it
	std::string asked_in_vain(const Command& p_command)
	{
		s_can = false;
		std::string t_asked = asked(p_command);
		s_can = true;
		return t_asked;
	}

	// For a command that only asks the phone for one thing, which is an error if it cannot
	void expect_passed_on(const char *p_asked, const Command& p_command)
	{
		EXPECT_EQ(p_asked, asked(p_command));
		EXPECT_EQ(std::string(p_asked) + " error", asked_in_vain(p_command));
	}

	// And for a function that gives the phone's text
	void expect_text(const char *p_asked, const std::function<void(OXTExecContext&, OXTStringRef&)>& p_function)
	{
		OXTAutoStringRef t_text;
		EXPECT_EQ(p_asked, asked([&](OXTExecContext& ctxt) { p_function(ctxt, &t_text); }));
		EXPECT_EQ("an answer", as_text(*t_text));
		OXTAutoStringRef t_none;
		EXPECT_EQ(std::string(p_asked) + " error", asked_in_vain([&](OXTExecContext& ctxt) { p_function(ctxt, &t_none); }));
		EXPECT_EQ("(none)", as_text(*t_none));
	}

	static std::string the_result(void)
	{
		// (A script sees no difference between an empty one and none)
		return OXTScriptResultIsClear() ? "" : as_text(OXTScriptResultGet());
	}

	static OXTArrayRef array(OXTAutoArrayRef& r_array, std::initializer_list<std::pair<const char *, const char *>> p_elements)
	{
		EXPECT_TRUE(OXTArrayCreateMutable(&r_array));
		for (auto& t_element : p_elements)
		{
			OXTNewAutoNameRef t_key;
			OXTAutoStringRef t_value;
			EXPECT_TRUE(OXTNameCreateWithNativeChars((const char_t *)t_element.first, strlen(t_element.first), &t_key));
			EXPECT_TRUE(OXTStringCreateWithCString(t_element.second, &t_value));
			EXPECT_TRUE(OXTArrayStoreValue(*r_array, false, *t_key, *t_value));
		}
		return *r_array;
	}

	OXTStack *m_stack = nil;
	OXTCard *m_card = nil;
	OXTUIDC *m_screen = nil;
};

TEST_F(phone_commands, about_the_phone)
{
	expect_text("token", OXTMiscGetDeviceToken);
	expect_text("tracking", OXTMiscGetTrackingAuthorizationStatus);
	expect_text("launch url", OXTMiscGetLaunchUrl);
	expect_text("model", OXTMiscGetDeviceModel);
	expect_text("resolution", OXTMiscGetDeviceResolution);
	expect_text("languages", OXTMiscGetPreferredLanguages);
	expect_text("locale", OXTMiscGetCurrentLocale);
	expect_text("system id", OXTMiscGetSystemIdentifier);
	expect_text("application id", OXTMiscGetApplicationIdentifier);
	expect_text("vendor id", OXTMiscGetIdentifierForVendor);
	expect_text("reached", OXTMiscGetReachabilityTarget);
	expect_text("build info Version", [](OXTExecContext& ctxt, OXTStringRef& r) { OXTMiscGetBuildInfo(ctxt, OXTSTR("Version"), r); });
	expect_text("protected? /a", [](OXTExecContext& ctxt, OXTStringRef& r) { OXTMiscGetFileDataProtection(ctxt, OXTSTR("/a"), r); });

	OXTAutoArrayRef t_data;
	expect_passed_on("launch data", [&](OXTExecContext& ctxt) { OXTArrayRef t_array = nil; OXTMiscGetLaunchData(ctxt, t_array); if (t_array != nil) t_data.Give(t_array); });
	EXPECT_EQ("[text=an answer]", as_text(*t_data));

	real64_t t_number = 0;
	expect_passed_on("scale", [&](OXTExecContext& ctxt) { OXTMiscGetDeviceScale(ctxt, t_number); });
	EXPECT_EQ(7, t_number);
	t_number = 0;
	expect_passed_on("density", [&](OXTExecContext& ctxt) { OXTMiscGetPixelDensity(ctxt, t_number); });
	EXPECT_EQ(7, t_number);
}

TEST_F(phone_commands, settings_of_the_phone)
{
	int32_t t_times = 3;
	expect_passed_on("beep 3", [&](OXTExecContext& ctxt) { OXTMiscExecBeep(ctxt, &t_times); });
	expect_passed_on("beep 1", [&](OXTExecContext& ctxt) { OXTMiscExecBeep(ctxt, nil); });
	expect_passed_on("vibrate 3", [&](OXTExecContext& ctxt) { OXTMiscExecVibrate(ctxt, &t_times); });
	expect_passed_on("vibrate 1", [&](OXTExecContext& ctxt) { OXTMiscExecVibrate(ctxt, nil); });
	expect_passed_on("use resolution yes", [](OXTExecContext& ctxt) { OXTMiscSetUseDeviceResolution(ctxt, true, true); });
	expect_passed_on("status bar style 2", [](OXTExecContext& ctxt) { OXTMiscSetStatusBarStyle(ctxt, 2); });
	expect_passed_on("show status bar", OXTMiscExecShowStatusBar);
	expect_passed_on("hide status bar", OXTMiscExecHideStatusBar);
	expect_passed_on("keyboard 4", [](OXTExecContext& ctxt) { OXTMiscSetKeyboardType(ctxt, 4); });
	expect_passed_on("return key 5", [](OXTExecContext& ctxt) { OXTMiscSetKeyboardReturnKey(ctxt, 5); });
	expect_passed_on("redraw interval 2", [](OXTExecContext& ctxt) { OXTMiscSetRedrawInterval(ctxt, 2); });
	expect_passed_on("animate rotation no", [](OXTExecContext& ctxt) { OXTMiscSetAnimateAutorotation(ctxt, false); });
	expect_passed_on("reach example.invalid", [](OXTExecContext& ctxt) { OXTMiscSetReachabilityTarget(ctxt, OXTSTR("example.invalid")); });
	expect_passed_on("lock idle timer", [](OXTExecContext& ctxt) { OXTIdleTimerExecLockIdleTimer(ctxt); if (!s_can) ctxt.Throw(); });
	EXPECT_EQ("unlock idle timer", asked(OXTIdleTimerExecUnlockIdleTimer));
	bool t_locked = false;
	EXPECT_EQ("idle timer locked?", asked([&](OXTExecContext& ctxt) { OXTIdleTimerGetIdleTimerLocked(ctxt, t_locked); }));
	EXPECT_TRUE(t_locked);

	// How the keyboard shows is the engine's to remember, when the phone could do it
	intenum_t t_mode = -1;
	EXPECT_EQ("keyboard display 1", asked([](OXTExecContext& ctxt) { OXTMiscExecSetKeyboardDisplay(ctxt, 1); }));
	EXPECT_EQ("keyboard display 0 error", asked_in_vain([](OXTExecContext& ctxt) { OXTMiscExecSetKeyboardDisplay(ctxt, 0); }));
	EXPECT_EQ("", asked([&](OXTExecContext& ctxt) { OXTMiscExecGetKeyboardDisplay(ctxt, t_mode); }));
	EXPECT_EQ(1, t_mode);

	EXPECT_EQ("download http://example.invalid/a /b", asked([](OXTExecContext& ctxt) { OXTMiscExecLibUrlDownloadToFile(ctxt, OXTSTR("http://example.invalid/a"), OXTSTR("/b")); }));
	EXPECT_EQ("verify ssl no", asked([](OXTExecContext& ctxt) { OXTMiscExecLibUrlSetSSLVerification(ctxt, false); }));
	Screen t_screen;
	OXTScreenReplace(&t_screen);
	EXPECT_EQ("wait 0.04 clear the screen's touches forget the touches clear the queue's touches", asked(OXTMiscExecClearTouches));
}

TEST_F(phone_commands, files_and_permissions)
{
	bool t_answer = false;
	expect_passed_on("no backup? /a", [&](OXTExecContext& ctxt) { OXTMiscGetDoNotBackupFile(ctxt, OXTSTR("/a"), t_answer); });
	EXPECT_TRUE(t_answer);
	expect_passed_on("no backup /a yes", [](OXTExecContext& ctxt) { OXTMiscSetDoNotBackupFile(ctxt, OXTSTR("/a"), true); });
	expect_passed_on("protect /a complete", [](OXTExecContext& ctxt) { OXTMiscSetFileDataProtection(ctxt, OXTSTR("/a"), OXTSTR("complete")); });
	EXPECT_EQ("an answer", the_result());

	t_answer = false;
	expect_passed_on("request CAMERA", [&](OXTExecContext& ctxt) { OXTMiscExecRequestPermission(ctxt, OXTSTR("CAMERA"), t_answer); });
	EXPECT_TRUE(t_answer);
	t_answer = false;
	expect_passed_on("exists? CAMERA", [&](OXTExecContext& ctxt) { OXTMiscExecPermissionExists(ctxt, OXTSTR("CAMERA"), t_answer); });
	EXPECT_TRUE(t_answer);
	t_answer = false;
	expect_passed_on("has? CAMERA", [&](OXTExecContext& ctxt) { OXTMiscExecHasPermission(ctxt, OXTSTR("CAMERA"), t_answer); });
	EXPECT_TRUE(t_answer);
}

TEST_F(phone_commands, remote_control_and_nfc)
{
	expect_passed_on("remote on", OXTMiscExecEnableRemoteControl);
	expect_passed_on("remote off", OXTMiscExecDisableRemoteControl);
	bool t_enabled = false;
	expect_passed_on("remote?", [&](OXTExecContext& ctxt) { OXTMiscGetRemoteControlEnabled(ctxt, t_enabled); });
	EXPECT_TRUE(t_enabled);
	OXTAutoArrayRef t_song;
	array(t_song, {{"title", "a song"}});
	expect_passed_on("remote shows [title=a song]", [&](OXTExecContext& ctxt) { OXTMiscSetRemoteControlDisplayProperties(ctxt, *t_song); });

	EXPECT_EQ("nfc there?", asked(OXTNFCGetIsNFCAvailable));
	EXPECT_EQ("true", the_result());
	EXPECT_EQ("nfc on?", asked_in_vain(OXTNFCGetIsNFCEnabled));
	EXPECT_EQ("false", the_result());
	EXPECT_EQ("nfc on", asked(OXTNFCExecEnableNFCDispatch));
	EXPECT_EQ("", the_result());
	EXPECT_EQ("nfc off", asked(OXTNFCExecDisableNFCDispatch));
}

TEST_F(phone_commands, busy_signs)
{
	expect_passed_on("busy 1 waiting 50", [](OXTExecContext& ctxt) { OXTBusyIndicatorExecStartBusyIndicator(ctxt, 1, OXTSTR("waiting"), 50); });
	expect_passed_on("not busy", OXTBusyIndicatorExecStopBusyIndicator);
	integer_t t_x = 10;
	integer_t t_y = 20;
	EXPECT_EQ("active 2 10 20", asked([&](OXTExecContext& ctxt) { OXTBusyIndicatorExecStartActivityIndicator(ctxt, 2, &t_x, &t_y); }));
	EXPECT_EQ("active 2 -1 -1", asked([&](OXTExecContext& ctxt) { OXTBusyIndicatorExecStartActivityIndicator(ctxt, 2, &t_x, nil); }));
	EXPECT_EQ("not active", asked(OXTBusyIndicatorExecStopActivityIndicator));
}

////////////////////////////////////////////////////////////////////////////////

// The image of a picture: a GIF of one dot
const char kPicture[] = "GIF89a\x01\x00\x01\x00\x80\x00\x00\x00\x00\x00\xff\xff\xff\x2c\x00\x00\x00\x00\x01\x00\x01\x00\x00\x02\x02\x44\x01\x00\x3b";
const size_t kPictureSize = sizeof(kPicture) - 1;

TEST_F(phone_commands, picture_to_the_album)
{
	const auto save = [this](const std::string& p_what, const char *p_name)
	{
		OXTAutoStringRef t_what, t_name;
		EXPECT_TRUE(OXTStringCreateWithNativeChars((const char_t *)p_what.data(), p_what.size(), &t_what));
		EXPECT_TRUE(OXTStringCreateWithCString(p_name, &t_name));
		return asked([&](OXTExecContext& ctxt) { OXTMiscExecExportImageToAlbum(ctxt, *t_what, *t_name); });
	};

	// The bytes of a picture
	EXPECT_EQ("export 35 a .gif\n yes", save(std::string(kPicture, kPictureSize), "a"));
	EXPECT_EQ("an answer", the_result());
	EXPECT_EQ("export 12 a .png\n yes", save(std::string("\211PNG\r\n\032\nmore", 12), "a"));
	EXPECT_EQ("export 10 a .jpg\n yes", save("\xff\xd8\xff\xe0 more.", "a"));
	// (without a name there is no answer)
	EXPECT_EQ("export 35  .gif\n yes", save(std::string(kPicture, kPictureSize), ""));
	EXPECT_EQ("", the_result());
	s_can = false;
	EXPECT_EQ("export 35 a .gif\n yes", save(std::string(kPicture, kPictureSize), "a"));
	EXPECT_EQ("export failed", the_result());
	s_can = true;

	// What is neither a picture nor an object, and an object that is no image
	EXPECT_EQ("", save("image 1 of", "a"));
	EXPECT_EQ("could not find image", the_result());
	EXPECT_EQ("", save("stack \"phone\"", "a"));
	EXPECT_EQ("not an image", the_result());
}

TEST_F(phone_commands, photos)
{
	EXPECT_EQ("can take photo? 3 photo 3 0 0", asked([](OXTExecContext& ctxt) { OXTPickExecPickPhoto(ctxt, kOXTPhotoSourceTypeCamera); }));
	EXPECT_EQ("an answer", the_result());
	EXPECT_EQ("can take photo? 5 photo 5 30 40", asked([](OXTExecContext& ctxt) { OXTPickExecPickPhotoAndResize(ctxt, kOXTPhotoSourceTypeRearCamera, 30, 40); }));
	EXPECT_EQ("can take photo? 1", asked_in_vain([](OXTExecContext& ctxt) { OXTPickExecPickPhoto(ctxt, kOXTPhotoSourceTypeAlbum); }));
	EXPECT_EQ("source not available", the_result());
	s_photo_fails = true;
	EXPECT_EQ("can take photo? 1 photo 1 0 0", asked([](OXTExecContext& ctxt) { OXTPickExecPickPhoto(ctxt, kOXTPhotoSourceTypeAlbum); }));
	EXPECT_EQ("error", the_result());

	intset_t t_features = 0;
	EXPECT_EQ("camera 2", asked([&](OXTExecContext& ctxt) { OXTPickGetSpecificCameraFeatures(ctxt, kOXTCameraSourceTypeRear, t_features); }));
	EXPECT_EQ(5u, t_features);
	EXPECT_EQ("cameras", asked([&](OXTExecContext& ctxt) { OXTPickGetCameraFeatures(ctxt, t_features); }));
	EXPECT_EQ(9u, t_features);

	EXPECT_EQ("media 3 yes", asked([](OXTExecContext& ctxt) { OXTPickExecPickMedia(ctxt, kOXTMediaTypePodcasts | kOXTMediaTypeSongs, true); }));
	EXPECT_EQ("an answer", the_result());
	EXPECT_EQ("media 1 no", asked_in_vain([](OXTExecContext& ctxt) { OXTPickExecPickMedia(ctxt, kOXTMediaTypePodcasts, false); }));
	EXPECT_EQ("", the_result());
}

TEST_F(phone_commands, photo_becomes_an_image)
{
	s_photo = std::string(kPicture, kPictureSize);
	EXPECT_EQ("can take photo? 3 photo 3 0 0", asked([](OXTExecContext& ctxt) { OXTPickExecPickPhoto(ctxt, kOXTPhotoSourceTypeCamera); }));
	EXPECT_EQ("", the_result());
	OXTObjptr *t_controls = m_card->getobjptrs();
	ASSERT_TRUE(t_controls != nil);
	ASSERT_EQ(CT_IMAGE, t_controls->getref()->gettype());
	OXTImage *t_image = static_cast<OXTImage *>(t_controls->getref());
	EXPECT_EQ(F_GIF, t_image->getcompression());

	// which can go to the album
	EXPECT_EQ("export 35 a .gif\n no", asked([](OXTExecContext& ctxt) { OXTMiscExecExportImageToAlbum(ctxt, OXTSTR("image 1 of stack \"phone\""), OXTSTR("a")); }));
}

TEST_F(phone_commands, dates)
{
	OXTRectangle t_rect = a_rect(1, 2, 3, 4);
	int32_t t_step = 10;
	const auto pick_date = [&](intenum_t p_buttons) { return asked([&](OXTExecContext& ctxt) { OXTPickExecPickDate(ctxt, OXTSTR("1/2/27"), OXTSTR("1/1/27"), OXTSTR("12/31/27"), p_buttons, t_rect); }); };
	EXPECT_EQ("date 2027-1-2 0:0 2027-1-1 0:0 2027-12-31 0:0 0 no no 1,2,3,4", pick_date(kOXTPickButtonNone));
	EXPECT_EQ("1/2/27", the_result());
	EXPECT_EQ("date 2027-1-2 0:0 2027-1-1 0:0 2027-12-31 0:0 0 yes no 1,2,3,4", pick_date(kOXTPickButtonCancel));
	EXPECT_EQ("date 2027-1-2 0:0 2027-1-1 0:0 2027-12-31 0:0 0 no yes 1,2,3,4", pick_date(kOXTPickButtonDone));
	EXPECT_EQ("date 2027-1-2 0:0 2027-1-1 0:0 2027-12-31 0:0 0 yes yes 1,2,3,4", pick_date(kOXTPickButtonCancelAndDone));
	s_cancelled = true;
	pick_date(kOXTPickButtonCancel);
	EXPECT_EQ("cancel", the_result());
	s_cancelled = false;

	EXPECT_EQ("time (none) (none) (none) 10 no no 1,2,3,4", asked([&](OXTExecContext& ctxt) { OXTPickExecPickTime(ctxt, kOXTEmptyString, kOXTEmptyString, kOXTEmptyString, &t_step, kOXTPickButtonNone, t_rect); }));
	EXPECT_EQ("3:30 PM", the_result());
	EXPECT_EQ("date and time (none) (none) (none) 1 no no 1,2,3,4", asked([&](OXTExecContext& ctxt) { OXTPickExecPickDateAndTime(ctxt, kOXTEmptyString, kOXTEmptyString, kOXTEmptyString, nil, kOXTPickButtonNone, t_rect); }));
	EXPECT_EQ("1/2/27 3:30 PM", the_result());
	asked_in_vain([&](OXTExecContext& ctxt) { OXTPickExecPickTime(ctxt, kOXTEmptyString, kOXTEmptyString, kOXTEmptyString, nil, kOXTPickButtonNone, t_rect); });
	EXPECT_EQ("", the_result());

	// What is no date: the phone is not asked
	EXPECT_EQ("", asked([&](OXTExecContext& ctxt) { OXTPickExecPickDate(ctxt, OXTSTR("x"), kOXTEmptyString, kOXTEmptyString, kOXTPickButtonNone, t_rect); }));
	EXPECT_EQ("", asked([&](OXTExecContext& ctxt) { OXTPickExecPickDate(ctxt, kOXTEmptyString, OXTSTR("x"), kOXTEmptyString, kOXTPickButtonNone, t_rect); }));
	EXPECT_EQ("", asked([&](OXTExecContext& ctxt) { OXTPickExecPickDate(ctxt, kOXTEmptyString, kOXTEmptyString, OXTSTR("x"), kOXTPickButtonNone, t_rect); }));
}

TEST_F(phone_commands, options)
{
	OXTRectangle t_rect = a_rect(1, 2, 3, 4);
	OXTStringRef t_lists[2] = { OXTSTR("one\ntwo\nthree"), OXTSTR("four") };
	uindex_t t_initial[2] = { 1, 0 };
	const Command pick_lines = [&](OXTExecContext& ctxt) { OXTPickExecPickOptionByIndex(ctxt, kOXTChunkTypeLine, t_lists, 2, t_initial, 2, true, false, true, false, t_rect); };
	EXPECT_EQ("option one|two|three 1 four 0 yes no yes no 1,2,3,4", asked(pick_lines));
	EXPECT_EQ("2,1", the_result());
	s_cancelled = true;
	asked(pick_lines);
	EXPECT_EQ("0", the_result());
	asked_in_vain(pick_lines);
	EXPECT_EQ("", the_result());

	OXTStringRef t_items[1] = { OXTSTR("one,two\nthree") };
	EXPECT_EQ("option one|two\nthree 1 no yes no yes 1,2,3,4", asked([&](OXTExecContext& ctxt) { OXTPickExecPickOptionByIndex(ctxt, kOXTChunkTypeItem, t_items, 1, t_initial, 1, false, true, false, true, t_rect); }));
}

////////////////////////////////////////////////////////////////////////////////

TEST_F(phone_commands, sounds)
{
	const auto expect_channel = [this](const char *p_asked, const Command& p_command)
	{
		EXPECT_EQ(p_asked, asked(p_command));
		asked_in_vain(p_command);
		EXPECT_EQ("could not find channel", the_result());
	};
	expect_channel("stop c", [](OXTExecContext& ctxt) { OXTSoundExecStopPlayingOnChannel(ctxt, OXTSTR("c")); });
	expect_channel("pause c", [](OXTExecContext& ctxt) { OXTSoundExecPausePlayingOnChannel(ctxt, OXTSTR("c")); });
	expect_channel("resume c", [](OXTExecContext& ctxt) { OXTSoundExecResumePlayingOnChannel(ctxt, OXTSTR("c")); });
	expect_channel("delete c", [](OXTExecContext& ctxt) { OXTSoundExecDeleteSoundChannel(ctxt, OXTSTR("c")); });
	expect_channel("volume c 50", [](OXTExecContext& ctxt) { OXTSoundSetVolumeOfChannel(ctxt, OXTSTR("c"), 50); });
	EXPECT_EQ("volume c 0", asked([](OXTExecContext& ctxt) { OXTSoundSetVolumeOfChannel(ctxt, OXTSTR("c"), -5); }));
	EXPECT_EQ("volume c 100", asked([](OXTExecContext& ctxt) { OXTSoundSetVolumeOfChannel(ctxt, OXTSTR("c"), 101); }));

	int32_t t_volume = 0;
	expect_channel("volume? c", [&](OXTExecContext& ctxt) { OXTSoundGetVolumeOfChannel(ctxt, OXTSTR("c"), t_volume); });
	EXPECT_EQ(7, t_volume);
	intenum_t t_status = 0;
	expect_channel("status? c", [&](OXTExecContext& ctxt) { OXTSoundGetStatusOfChannel(ctxt, OXTSTR("c"), t_status); });
	EXPECT_EQ(7, t_status);
	expect_text("sound? c", [](OXTExecContext& ctxt, OXTStringRef& r) { OXTSoundGetSoundOfChannel(ctxt, OXTSTR("c"), r); });
	expect_text("next sound? c", [](OXTExecContext& ctxt, OXTStringRef& r) { OXTSoundGetNextSoundOfChannel(ctxt, OXTSTR("c"), r); });
	expect_text("channels", OXTSoundGetSoundChannels);

	const Command play = [](OXTExecContext& ctxt) { OXTSoundExecPlaySoundOnChannel(ctxt, OXTSTR("c"), OXTSTR("/a.mp3"), kOXTSoundChannelPlayLooping); };
	EXPECT_EQ("play c /a.mp3 " + as_text(kOXTSoundChannelPlayLooping), asked(play));
	asked_in_vain(play);
	EXPECT_EQ("could not play sound", the_result());
	expect_passed_on("category 2", [](OXTExecContext& ctxt) { OXTSoundSetAudioCategory(ctxt, 2); });
	EXPECT_EQ("unable to set audio category", the_result());
}

TEST_F(phone_commands, mail_and_messages)
{
	const Command send = [](OXTExecContext& ctxt) { OXTMailExecSendEmail(ctxt, OXTSTR("to"), OXTSTR("cc"), OXTSTR("subject"), OXTSTR("body")); };
	EXPECT_EQ("can mail? mail to cc subject body", asked(send));
	EXPECT_EQ("an answer", the_result());
	s_can_mail = false;
	EXPECT_EQ("can mail?", asked(send));
	EXPECT_EQ("not supported", the_result());

	const auto compose = [this](OXTArrayRef p_with) { return asked([&](OXTExecContext& ctxt) { OXTMailExecComposeMail(ctxt, OXTSTR("to"), OXTSTR("cc"), OXTSTR("bcc"), OXTSTR("subject"), OXTSTR("body"), p_with); }); };
	EXPECT_EQ("can mail?", compose(nil));
	s_can_mail = true;
	EXPECT_EQ("can mail? mail 0 to cc bcc subject body", compose(nil));
	EXPECT_EQ("an answer", the_result());
	EXPECT_EQ("can mail? mail 1 to cc bcc subject body", asked([](OXTExecContext& ctxt) { OXTMailExecComposeUnicodeMail(ctxt, OXTSTR("to"), OXTSTR("cc"), OXTSTR("bcc"), OXTSTR("subject"), OXTSTR("body"), nil); }));
	EXPECT_EQ("can mail? mail 2 to cc bcc subject body", asked([](OXTExecContext& ctxt) { OXTMailExecComposeHtmlMail(ctxt, OXTSTR("to"), OXTSTR("cc"), OXTSTR("bcc"), OXTSTR("subject"), OXTSTR("body"), nil); }));

	// One file with it, and two of them, where what is not an array is left out
	OXTAutoArrayRef t_file, t_other, t_nothing, t_files;
	array(t_file, {{"file", "/a.txt"}, {"type", "text/plain"}, {"name", "a"}});
	array(t_other, {{"data", "bytes"}});
	EXPECT_EQ("can mail? mail 0 to cc bcc subject body with (none) /a.txt text/plain a", compose(*t_file));
	EXPECT_EQ("can mail? mail 0 to cc bcc subject body with bytes (none) (none) (none)", compose(*t_other));
	array(t_nothing, {});
	EXPECT_EQ("can mail? mail 0 to cc bcc subject body", compose(*t_nothing));
	ASSERT_TRUE(OXTArrayCreateMutable(&t_files));
	ASSERT_TRUE(OXTArrayStoreValueAtIndex(*t_files, 1, *t_file));
	ASSERT_TRUE(OXTArrayStoreValueAtIndex(*t_files, 2, OXTSTR("no file")));
	ASSERT_TRUE(OXTArrayStoreValueAtIndex(*t_files, 3, *t_other));
	EXPECT_EQ("can mail? mail 0 to cc bcc subject body with (none) /a.txt text/plain a with bytes (none) (none) (none)", compose(*t_files));

	const Command message = [](OXTExecContext& ctxt) { OXTTextMessagingExecComposeTextMessage(ctxt, OXTSTR("to"), OXTSTR("body")); };
	EXPECT_EQ("can send message? message to body", asked(message));
	EXPECT_EQ("can send message?", asked_in_vain(message));
	EXPECT_EQ("false", the_result());
	bool t_can = false;
	EXPECT_EQ("can send message?", asked([&](OXTExecContext& ctxt) { OXTTextMessagingGetCanComposeTextMessage(ctxt, t_can); }));
	EXPECT_TRUE(t_can);
}

// (Its declaration in exec-mobile.h is another one)
}
void OXTCalendarExecRemoveEvent(OXTExecContext& ctxt, OXTStringRef p_id, bool p_reocurring);
namespace
{

TEST_F(phone_commands, calendar)
{
	// Each says what the phone answers, and nothing when it cannot
	const auto expect_result = [this](const char *p_asked, const Command& p_command)
	{
		EXPECT_EQ(p_asked, asked(p_command));
		EXPECT_EQ("an answer", the_result());
		EXPECT_EQ(std::string(p_asked) + " error", asked_in_vain(p_command));
		EXPECT_EQ("", the_result());
	};
	expect_result("show e", [](OXTExecContext& ctxt) { OXTCalendarExecShowEvent(ctxt, OXTSTR("e")); });
	expect_result("create", OXTCalendarExecCreateEvent);
	expect_result("remove e yes", [](OXTExecContext& ctxt) { OXTCalendarExecRemoveEvent(ctxt, OXTSTR("e"), true); });
	expect_result("calendars", OXTCalendarGetCalendars);
	OXTAutoArrayRef t_event, t_nothing;
	array(t_event, {{"title", "a party"}});
	expect_result("add a party", [&](OXTExecContext& ctxt) { OXTCalendarExecAddEvent(ctxt, *t_event); });
	array(t_nothing, {});
	EXPECT_EQ(" error", asked([&](OXTExecContext& ctxt) { OXTCalendarExecAddEvent(ctxt, *t_nothing); }));

	const Command update = [](OXTExecContext& ctxt) { OXTCalendarExecUpdateEvent(ctxt, OXTSTR("e")); };
	EXPECT_EQ("update e", asked(update));
	EXPECT_EQ("an answer", the_result());
	EXPECT_EQ("update e", asked_in_vain(update));
	EXPECT_EQ("", the_result());

	OXTArrayRef t_data = nil;
	const Command get = [&](OXTExecContext& ctxt) { OXTCalendarGetEventData(ctxt, OXTSTR("e"), t_data); };
	EXPECT_EQ("event e", asked_in_vain(get));
	EXPECT_EQ("", the_result());
	EXPECT_EQ("event e", asked(get));
	EXPECT_EQ("[text=an answer]", the_result());
	OXTValueRelease(t_data);
}

TEST_F(phone_commands, contacts)
{
	OXTAutoArrayRef t_contact;
	array(t_contact, {{"firstname", "Ann"}});
	// Each gives the number of a contact, and nothing when there is none
	const auto expect_number = [this](const char *p_asked, const Command& p_command)
	{
		EXPECT_EQ(p_asked, asked(p_command));
		EXPECT_EQ("7", the_result());
		EXPECT_EQ(p_asked, asked_in_vain(p_command));
		EXPECT_EQ("", the_result());
	};
	expect_number("pick contact", OXTAddressBookExecPickContact);
	expect_number("show contact 3", [](OXTExecContext& ctxt) { OXTAddressBookExecShowContact(ctxt, 3); });
	expect_number("create contact", OXTAddressBookExecCreateContact);
	expect_number("update contact [firstname=Ann] title message name", [&](OXTExecContext& ctxt) { OXTAddressBookExecUpdateContact(ctxt, *t_contact, OXTSTR("title"), OXTSTR("message"), OXTSTR("name")); });
	expect_number("add contact [firstname=Ann]", [&](OXTExecContext& ctxt) { OXTAddressBookExecAddContact(ctxt, *t_contact); });
	expect_number("remove contact 7", [](OXTExecContext& ctxt) { OXTAddressBookExecRemoveContact(ctxt, 7); });

	const Command find = [](OXTExecContext& ctxt) { OXTAddressBookExecFindContact(ctxt, OXTSTR("Ann")); };
	EXPECT_EQ("find contact Ann", asked(find));
	EXPECT_EQ("an answer", the_result());
	asked_in_vain(find);
	EXPECT_EQ("", the_result());
	OXTArrayRef t_data = nil;
	EXPECT_EQ("contact 3", asked([&](OXTExecContext& ctxt) { OXTAddressBookGetContactData(ctxt, 3, t_data); }));
	EXPECT_EQ("[text=an answer]", as_text(t_data));
	OXTValueRelease(t_data);
}

TEST_F(phone_commands, notifications)
{
	const auto expect_result = [this](const char *p_asked, const char *p_result, const Command& p_command)
	{
		EXPECT_EQ(p_asked, asked(p_command));
		EXPECT_EQ(p_result, the_result());
		EXPECT_EQ(p_asked, asked_in_vain(p_command));
		EXPECT_EQ("", the_result());
	};
	expect_result("notify body action info 2027-1-2 15:30 yes 3", "7", [](OXTExecContext& ctxt) { OXTNotificationExecCreateLocalNotification(ctxt, OXTSTR("body"), OXTSTR("action"), OXTSTR("info"), a_date(2027, 1, 2, 15, 30), true, 3); });
	expect_result("notifications", "an answer", OXTNotificationGetRegisteredNotifications);
	expect_result("badge?", "7", OXTNotificationGetNotificationBadgeValue);
	expect_result("badge 4", "", [](OXTExecContext& ctxt) { OXTNotificationSetNotificationBadgeValue(ctxt, 4); });
	expect_result("cancel 3", "", [](OXTExecContext& ctxt) { OXTNotificationExecCancelLocalNotification(ctxt, 3); });
	expect_result("cancel all", "", OXTNotificationExecCancelAllLocalNotifications);

	OXTArrayRef t_details = nil;
	expect_passed_on("notification 3", [&](OXTExecContext& ctxt) { OXTNotificationGetDetails(ctxt, 3, t_details); });
	EXPECT_EQ("[badge value=4 body=the body payload=the payload play sound=true time=3 title=the title]", as_text(t_details));
	OXTValueRelease(t_details);
}

TEST_F(phone_commands, orientations)
{
	intenum_t t_orientation = -1;
	EXPECT_EQ("device's orientation?", asked([&](OXTExecContext& ctxt) { OXTOrientationGetDeviceOrientation(ctxt, t_orientation); }));
	EXPECT_EQ(ORIENTATION_FACE_UP_BIT, t_orientation);
	EXPECT_EQ("orientation?", asked([&](OXTExecContext& ctxt) { OXTOrientationGetOrientation(ctxt, t_orientation); }));
	EXPECT_EQ(ORIENTATION_LANDSCAPE_LEFT_BIT, t_orientation);
	intset_t t_allowed = 0;
	EXPECT_EQ("allowed?", asked([&](OXTExecContext& ctxt) { OXTOrientationGetAllowedOrientations(ctxt, t_allowed); }));
	EXPECT_EQ(7u, t_allowed);
	EXPECT_EQ("allow 6", asked([](OXTExecContext& ctxt) { OXTOrientationSetAllowedOrientations(ctxt, 6); }));
	bool t_locked = false;
	EXPECT_EQ("orientation locked?", asked([&](OXTExecContext& ctxt) { OXTOrientationGetOrientationLocked(ctxt, t_locked); }));
	EXPECT_TRUE(t_locked);
	EXPECT_EQ("lock orientation", asked(OXTOrientationExecLockOrientation));
	EXPECT_EQ("unlock orientation", asked(OXTOrientationExecUnlockOrientation));

	// The part of the screen that a stack takes, for each way that a phone is held
	OXTRectangle t_rect = a_rect(1, 2, 3, 4);
	OXTRectangle t_found = a_rect(0, 0, 0, 0);
	EXPECT_EQ("", asked([&](OXTExecContext& ctxt) { OXTOrientationSetRectForOrientations(ctxt, ORIENTATION_PORTRAIT | ORIENTATION_FACE_UP, &t_rect); }));
	EXPECT_TRUE(OXTOrientationGetRectForOrientation(ORIENTATION_PORTRAIT_BIT, t_found));
	EXPECT_EQ("1,2,3,4", as_text(t_found));
	EXPECT_FALSE(OXTOrientationGetRectForOrientation(ORIENTATION_LANDSCAPE_LEFT_BIT, t_found));
	asked([&](OXTExecContext& ctxt) { OXTOrientationSetRectForOrientations(ctxt, ORIENTATION_PORTRAIT, nil); });
	EXPECT_FALSE(OXTOrientationGetRectForOrientation(ORIENTATION_PORTRAIT_BIT, t_found));
	EXPECT_TRUE(OXTOrientationGetRectForOrientation(ORIENTATION_FACE_UP_BIT, t_found));
	asked([&](OXTExecContext& ctxt) { OXTOrientationSetRectForOrientations(ctxt, ORIENTATION_FACE_UP, nil); });
}

////////////////////////////////////////////////////////////////////////////////

TEST_F(phone_commands, store)
{
	bool t_can = false;
	EXPECT_EQ("can buy?", asked([&](OXTExecContext& ctxt) { OXTStoreGetCanMakePurchase(ctxt, t_can); }));
	EXPECT_TRUE(t_can);
	expect_passed_on("updates on", OXTStoreExecEnablePurchaseUpdates);
	expect_passed_on("updates off", OXTStoreExecDisablePurchaseUpdates);
	expect_passed_on("restore", OXTStoreExecRestorePurchases);
	expect_text("purchases", OXTStoreGetPurchaseList);
	expect_passed_on("buy gold 2 payload", [](OXTExecContext& ctxt) { OXTStoreExecMakePurchase(ctxt, OXTSTR("gold"), OXTSTR("2"), OXTSTR("payload")); });
	expect_passed_on("type gold subs", [](OXTExecContext& ctxt) { OXTStoreExecProductSetType(ctxt, OXTSTR("gold"), OXTSTR("subs")); });
	expect_passed_on("request details gold", [](OXTExecContext& ctxt) { OXTStoreExecRequestProductDetails(ctxt, OXTSTR("gold")); });
	expect_passed_on("consume gold", [](OXTExecContext& ctxt) { OXTStoreExecConsumePurchase(ctxt, OXTSTR("gold")); });
	expect_passed_on("confirm 7", [](OXTExecContext& ctxt) { OXTStoreExecConfirmPurchase(ctxt, OXTSTR("gold")); });
	EXPECT_EQ(" error", asked([](OXTExecContext& ctxt) { OXTStoreExecConfirmPurchase(ctxt, OXTSTR("silver")); }));
}

TEST_F(phone_commands, purchase)
{
	uint32_t t_id = 0;
	expect_passed_on("create gold", [&](OXTExecContext& ctxt) { OXTStoreExecCreatePurchase(ctxt, OXTSTR("gold"), t_id); });
	EXPECT_EQ(7u, t_id);

	const auto state = [this](int p_id)
	{
		OXTAutoStringRef t_state;
		std::string t_asked = asked([&](OXTExecContext& ctxt) { OXTStoreGetPurchaseState(ctxt, p_id, &t_state); });
		return as_text(*t_state) + t_asked;
	};
	EXPECT_EQ("initialized", state(7));
	EXPECT_EQ("(none) error", state(8));
	s_purchase.state = kOXTPurchaseStateUnknown;
	EXPECT_EQ("(none) error", state(7));

	// Only what has gone wrong has an error to tell of
	const auto error = [this](int p_id)
	{
		OXTAutoStringRef t_error;
		std::string t_asked = asked([&](OXTExecContext& ctxt) { OXTStoreGetPurchaseError(ctxt, p_id, &t_error); });
		return as_text(*t_error) + "/" + t_asked;
	};
	EXPECT_EQ("(none)/ error", error(7));
	s_purchase.state = kOXTPurchaseStateError;
	EXPECT_EQ("an answer/error?", error(7));
	EXPECT_EQ("(none)/ error", error(8));

	expect_passed_on("request 7", [](OXTExecContext& ctxt) { OXTStoreExecSendPurchaseRequest(ctxt, 7); });
	EXPECT_EQ(" error", asked([](OXTExecContext& ctxt) { OXTStoreExecSendPurchaseRequest(ctxt, 8); }));
	EXPECT_EQ("verify 7 yes", asked([](OXTExecContext& ctxt) { OXTStoreExecPurchaseVerify(ctxt, 7, true); }));
	EXPECT_EQ(" error", asked([](OXTExecContext& ctxt) { OXTStoreExecPurchaseVerify(ctxt, 8, true); }));

	// Only what is paid can be confirmed
	const Command confirm = [](OXTExecContext& ctxt) { OXTStoreExecConfirmPurchaseDelivery(ctxt, 7); };
	EXPECT_EQ(" error", asked(confirm));
	for (OXTPurchaseState t_state : { kOXTPurchaseStatePaymentReceived, kOXTPurchaseStateRefunded, kOXTPurchaseStateRestored })
	{
		s_purchase.state = t_state;
		expect_passed_on("confirm 7", confirm);
	}
}

TEST_F(phone_commands, properties_of_a_purchase)
{
	const auto get = [this](integer_t p_id, const char *p_property)
	{
		OXTAutoStringRef t_property;
		EXPECT_TRUE(OXTStringCreateWithCString(p_property, &t_property));
		OXTAutoValueRef t_value;
		std::string t_asked = asked([&](OXTExecContext& ctxt) { OXTStoreExecGet(ctxt, p_id, *t_property, &t_value); });
		return as_text(*t_value) + t_asked;
	};
	const auto set = [this](integer_t p_id, const char *p_property, const char *p_value)
	{
		OXTAutoStringRef t_property, t_value;
		EXPECT_TRUE(OXTStringCreateWithCString(p_property, &t_property));
		EXPECT_TRUE(OXTStringCreateWithCString(p_value, &t_value));
		return asked([&](OXTExecContext& ctxt) { OXTStoreExecSet(ctxt, p_id, *t_property, *t_value); });
	};
	EXPECT_EQ("2", get(7, "quantity"));
	EXPECT_EQ("gold", get(7, "productIdentifier"));
	EXPECT_EQ("", set(7, "quantity", "5"));
	EXPECT_EQ("5", get(7, "quantity"));
	EXPECT_EQ(" error", set(7, "quantity", "x"));
	// No such purchase, a word that is no property, and one that a purchase here does not have
	EXPECT_EQ("(none) error", get(8, "quantity"));
	EXPECT_EQ("(none) error", get(7, "colour"));
	EXPECT_EQ("(none) error", get(7, "signature"));
	EXPECT_EQ(" error", set(8, "quantity", "5"));
	EXPECT_EQ(" error", set(7, "colour", "5"));
	EXPECT_EQ(" error", set(7, "signature", "5"));
}

////////////////////////////////////////////////////////////////////////////////

TEST_F(phone_commands, ads)
{
	const auto create = [this](const char *p_name, const char *p_type, OXTArrayRef p_data)
	{
		OXTAutoStringRef t_name, t_type;
		EXPECT_TRUE(OXTStringCreateWithCString(p_name, &t_name));
		EXPECT_TRUE(OXTStringCreateWithCString(p_type, &t_type));
		OXTAdTopLeft t_at = { 10, 20 };
		OXTScriptResultClear();
		std::string t_asked = asked([&](OXTExecContext& ctxt) { OXTAdExecCreateAd(ctxt, *t_name, *t_type, t_at, p_data); });
		return t_asked + "/" + the_result();
	};
	EXPECT_EQ(" error/not registered with ad service", create("one", "banner", nil));
	EXPECT_EQ(" error", asked([](OXTExecContext& ctxt) { OXTAdExecRegisterWithInneractive(ctxt, kOXTEmptyString); }));
	EXPECT_EQ("", asked([](OXTExecContext& ctxt) { OXTAdExecRegisterWithInneractive(ctxt, OXTSTR("key")); }));

	// An ad gets a new picture after 120 seconds, or after what is asked for if it makes sense
	EXPECT_EQ("ad 1 10 20 120 create ad/", create("one", "banner", nil));
	EXPECT_EQ(" error/ad already exists", create("one", "banner", nil));
	OXTAutoArrayRef t_data;
	ASSERT_TRUE(OXTArrayCreateMutable(&t_data));
	OXTAutoNumberRef t_seconds;
	ASSERT_TRUE(OXTNumberCreateWithInteger(60, &t_seconds));
	ASSERT_TRUE(OXTArrayStoreValue(*t_data, false, OXTNAME("refresh"), *t_seconds));
	EXPECT_EQ("ad 1 10 20 60 create ad/", create("two", "banner", *t_data));
	EXPECT_EQ("ad 3 10 20 0 create ad/", create("three", "full screen", *t_data));
	s_can = false;
	EXPECT_EQ("ad 1 10 20 120 create ad error/could not create ad", create("four", "banner", nil));
	s_can = true;
	s_can_make_ad = false;
	EXPECT_EQ("ad 1 10 20 120 error/could not create ad", create("four", "banner", nil));

	OXTAutoStringRef t_names;
	asked([&](OXTExecContext& ctxt) { OXTAdGetAds(ctxt, &t_names); });
	EXPECT_EQ("three\ntwo\none", as_text(*t_names));

	OXTAdTopLeft t_at = { 0, 0 };
	asked([&](OXTExecContext& ctxt) { OXTAdGetTopLeftOfAd(ctxt, OXTSTR("two"), t_at); });
	EXPECT_EQ("1,2", as_text(t_at.x) + "," + as_text(t_at.y));
	t_at.x = 30;
	EXPECT_EQ("", asked([&](OXTExecContext& ctxt) { OXTAdSetTopLeftOfAd(ctxt, OXTSTR("two"), t_at); }));
	t_at.x = 0;
	asked([&](OXTExecContext& ctxt) { OXTAdGetTopLeftOfAd(ctxt, OXTSTR("two"), t_at); });
	EXPECT_EQ(30u, t_at.x);
	bool t_visible = false;
	EXPECT_EQ("", asked([&](OXTExecContext& ctxt) { OXTAdGetVisibleOfAd(ctxt, OXTSTR("two"), t_visible); }));
	EXPECT_TRUE(t_visible);

	EXPECT_EQ("", asked([](OXTExecContext& ctxt) { OXTAdExecDeleteAd(ctxt, OXTSTR("two")); }));
	const auto expect_missing = [this](const Command& p_command)
	{
		EXPECT_EQ(" error", asked(p_command));
		EXPECT_EQ("could not find ad", the_result());
	};
	expect_missing([](OXTExecContext& ctxt) { OXTAdExecDeleteAd(ctxt, OXTSTR("two")); });
	expect_missing([&](OXTExecContext& ctxt) { OXTAdGetTopLeftOfAd(ctxt, OXTSTR("two"), t_at); });
	expect_missing([&](OXTExecContext& ctxt) { OXTAdSetTopLeftOfAd(ctxt, OXTSTR("two"), t_at); });
	expect_missing([&](OXTExecContext& ctxt) { OXTAdGetVisibleOfAd(ctxt, OXTSTR("two"), t_visible); });

	s_ad_key.clear();
	for (const Command& t_command : std::initializer_list<Command>
			{[](OXTExecContext& ctxt) { OXTAdExecDeleteAd(ctxt, OXTSTR("one")); },
			[&](OXTExecContext& ctxt) { OXTAdSetTopLeftOfAd(ctxt, OXTSTR("one"), t_at); },
			[](OXTExecContext& ctxt) { OXTAdSetVisibleOfAd(ctxt, OXTSTR("one"), true); }})
	{
		asked(t_command);
		EXPECT_EQ("not registered with ad service", the_result());
	}

	// How the place of an ad is read and written
	OXTExecContext ctxt(m_stack, nil, nil);
	typedef void (*Parse)(OXTExecContext&, OXTStringRef, OXTAdTopLeft&);
	typedef void (*Format)(OXTExecContext&, const OXTAdTopLeft&, OXTStringRef&);
	((Parse)kOXTAdTopLeftTypeInfo->parse)(ctxt, OXTSTR("40,50"), t_at);
	OXTAutoStringRef t_text;
	((Format)kOXTAdTopLeftTypeInfo->format)(ctxt, t_at, &t_text);
	EXPECT_EQ("40,50", as_text(*t_text));
}

////////////////////////////////////////////////////////////////////////////////

class phone_controls : public phone_commands
{
protected:
	void SetUp() override
	{
		phone_commands::SetUp();
		OXTHooksInitialize();
		ASSERT_TRUE(OXTHookRegister(kOXTHookNativeControls, &s_hook));
	}

	void TearDown() override
	{
		// (what a hook has is never given back: a program has them until its end)
		OXTHooksInitialize();
		phone_commands::TearDown();
	}

	std::string create(const char *p_type, const char *p_name)
	{
		OXTAutoStringRef t_type, t_name;
		EXPECT_TRUE(OXTStringCreateWithCString(p_type, &t_type));
		if (p_name != nil)
		{
			EXPECT_TRUE(OXTStringCreateWithCString(p_name, &t_name));
		}
		std::string t_asked = asked([&](OXTExecContext& ctxt) { OXTNativeControlExecCreateControl(ctxt, *t_type, *t_name); });
		return t_asked + "/" + the_result();
	}

	std::string get(const char *p_control, const char *p_property)
	{
		OXTAutoStringRef t_control, t_property;
		EXPECT_TRUE(OXTStringCreateWithCString(p_control, &t_control));
		EXPECT_TRUE(OXTStringCreateWithCString(p_property, &t_property));
		OXTAutoValueRef t_value;
		std::string t_asked = asked([&](OXTExecContext& ctxt) { OXTNativeControlExecGet(ctxt, *t_control, *t_property, &t_value); });
		return as_text(*t_value) + t_asked;
	}

	// What a property is after it is set, and "error" if it cannot be set so
	std::string set(const char *p_control, const char *p_property, const char *p_value)
	{
		OXTAutoStringRef t_control, t_property, t_value;
		EXPECT_TRUE(OXTStringCreateWithCString(p_control, &t_control));
		EXPECT_TRUE(OXTStringCreateWithCString(p_property, &t_property));
		EXPECT_TRUE(OXTStringCreateWithCString(p_value, &t_value));
		std::string t_asked = asked([&](OXTExecContext& ctxt) { OXTNativeControlExecSet(ctxt, *t_control, *t_property, *t_value); });
		return t_asked.empty() ? get(p_control, p_property) : t_asked;
	}

	std::string perform(const char *p_control, const char *p_action, std::vector<const char *> p_arguments)
	{
		OXTAutoStringRef t_control, t_action;
		EXPECT_TRUE(OXTStringCreateWithCString(p_control, &t_control));
		EXPECT_TRUE(OXTStringCreateWithCString(p_action, &t_action));
		std::vector<OXTValueRef> t_arguments;
		for (const char *t_text : p_arguments)
		{
			OXTStringRef t_argument;
			EXPECT_TRUE(OXTStringCreateWithCString(t_text, t_argument));
			t_arguments.push_back(t_argument);
		}
		std::string t_asked = asked([&](OXTExecContext& ctxt) { OXTNativeControlExecDo(ctxt, *t_control, *t_action, t_arguments.data(), t_arguments.size()); });
		for (OXTValueRef t_argument : t_arguments)
			OXTValueRelease(t_argument);
		return t_asked;
	}
};

TEST_F(phone_controls, created_and_deleted)
{
	EXPECT_EQ("/", create("nothing", "one"));
	EXPECT_EQ("/", create("player", ""));
	EXPECT_EQ("/", create("player", "12"));
	EXPECT_EQ("control 3/12", create("player", "one"));
	EXPECT_EQ("/", create("player", "one"));
	EXPECT_EQ("", asked([](OXTExecContext& ctxt) { OXTNativeControlExecDeleteControl(ctxt, OXTSTR("two")); }));
	EXPECT_EQ("delete control", asked([](OXTExecContext& ctxt) { OXTNativeControlExecDeleteControl(ctxt, OXTSTR("one")); }));
	EXPECT_TRUE(s_control == nil);
	s_can_make_control = false;
	EXPECT_EQ("control 3 delete control/", create("player", nil));
}

TEST_F(phone_controls, properties)
{
	create("player", "one");
	EXPECT_EQ("one", get("12", "name"));
	EXPECT_EQ("12", get("one", "id"));
	EXPECT_EQ("one", set("one", "name", "one"));
	EXPECT_EQ("0,0,0", get("one", "backgroundColor"));
	EXPECT_EQ("10,20,30", set("one", "backgroundColor", "10,20,30"));
	EXPECT_EQ("10,255,0,40", set("one", "backgroundColor", "10,300,-1,40"));
	EXPECT_EQ("255,0,0", set("one", "backgroundColor", "red"));
	EXPECT_EQ(" error", set("one", "backgroundColor", "no colour"));
	EXPECT_EQ(" error", set("one", "backgroundColor", "10,20"));
	EXPECT_EQ("0.250000", set("one", "decelerationRate", "0.25"));
	// (the number of a rate with a name is the phone's)
	OXTNativeControlDecelerationRate t_rate;
	OXTExecContext ctxt(m_stack, nil, nil);
	OXTNativeControlDecelerationRateParse(ctxt, OXTSTR("normal"), t_rate);
	EXPECT_EQ(kOXTNativeControlDecelerationRateNormal, t_rate.type);
	OXTNativeControlDecelerationRateParse(ctxt, OXTSTR("Fast"), t_rate);
	EXPECT_EQ(kOXTNativeControlDecelerationRateFast, t_rate.type);
	EXPECT_EQ(" error", set("one", "decelerationRate", "slow"));
	EXPECT_EQ("", get("one", "indicatorInsets"));
	EXPECT_EQ("1,2,3,4", set("one", "indicatorInsets", "1,2,3,4"));
	EXPECT_EQ(" error", set("one", "indicatorInsets", "1,2"));
	EXPECT_EQ("5,6", set("one", "selectedRange", "5,6"));
	EXPECT_EQ(" error", set("one", "selectedRange", "x"));
	EXPECT_EQ("seeking forward", get("one", "playbackState"));
	EXPECT_EQ(" error", set("one", "playbackState", "paused"));
	EXPECT_EQ("(none) error", get("one", "loadState"));
	// No such control, a word that is no property, and one that such a control does not have
	EXPECT_EQ("(none)", get("two", "name"));
	EXPECT_EQ("(none)", get("one", "colour"));
	EXPECT_EQ("(none)", get("one", "visible"));
	EXPECT_EQ("(none)", set("two", "name", "x"));
	EXPECT_EQ("(none)", set("one", "colour", "x"));
	EXPECT_EQ("(none)", set("one", "visible", "x"));
}

TEST_F(phone_controls, actions)
{
	create("player", "one");
	EXPECT_EQ("play", perform("one", "play", {}));
	EXPECT_EQ("load http://example.invalid text", perform("one", "load", {"http://example.invalid", "text"}));
	EXPECT_EQ(" error", perform("one", "load", {"http://example.invalid"}));
	EXPECT_EQ("run a script", perform("one", "execute", {"a script"}));
	EXPECT_EQ(" error", perform("one", "execute", {}));
	EXPECT_EQ("reload 3", perform("one", "reload", {"3"}));
	EXPECT_EQ("reload -1", perform("one", "reload", {}));
	EXPECT_EQ(" error", perform("one", "reload", {"x"}));
	EXPECT_EQ("scroll 4 5", perform("one", "scroll", {"4", "5"}));
	EXPECT_EQ(" error", perform("one", "scroll", {"4", "x"}));
	EXPECT_EQ("snapshot 6 -1 -1", perform("one", "snapshot", {"6"}));
	EXPECT_EQ("snapshot 6 30 40", perform("one", "snapshot", {"6", "30", "40"}));
	EXPECT_EQ(" error", perform("one", "snapshot", {"6", "30", "x"}));
	EXPECT_EQ(" error", perform("one", "snapshot", {"x"}));
	// One that the part of the engine does itself
	EXPECT_EQ("does " + as_text(kOXTNativeControlActionStop) + " now", perform("one", "stop", {"now"}));
	EXPECT_EQ(" error", perform("one", "stop", {}));
	// No such control, a word that is no action, and one that such a control does not have
	EXPECT_EQ("", perform("two", "play", {}));
	EXPECT_EQ("", perform("one", "dance", {}));
	EXPECT_EQ("", perform("one", "pause", {}));
}

TEST_F(phone_controls, the_one_that_a_message_is_about)
{
	const auto target = [this](void)
	{
		OXTNativeControlIdentifier t_target;
		asked([&](OXTExecContext& ctxt) { OXTNativeControlGetTarget(ctxt, t_target); });
		OXTExecContext ctxt(m_stack, nil, nil);
		OXTAutoStringRef t_text;
		OXTNativeControlIdentifierFormat(ctxt, t_target, &t_text);
		OXTNativeControlIdentifierFree(ctxt, t_target);
		return as_text(*t_text);
	};
	EXPECT_EQ("", target());
	create("player", "one");
	EXPECT_EQ("", target());
	s_control_is_target = true;
	EXPECT_EQ("one", target());
	OXTExecContext ctxt(m_stack, nil, nil);
	s_control->SetName(kOXTEmptyString);
	EXPECT_EQ("12", target());

	OXTNativeControlIdentifier t_read;
	OXTNativeControlIdentifierParse(ctxt, OXTSTR("34"), t_read);
	EXPECT_EQ(kOXTNativeControlIdentifierId, t_read.type);
	EXPECT_EQ(34u, t_read.id);
	OXTNativeControlIdentifierParse(ctxt, OXTSTR("a name"), t_read);
	EXPECT_EQ(kOXTNativeControlIdentifierName, t_read.type);
	EXPECT_EQ("a name", as_text(t_read.name));
	OXTNativeControlIdentifierFree(ctxt, t_read);
}

// What else the hook gives to the engine
TEST_F(phone_controls, hook)
{
	create("player", "one");
	void *t_control = nil;
	EXPECT_TRUE(OXTCreateNativeControl(kOXTNativeControlTypePlayer, t_control));
	EXPECT_TRUE(t_control == s_control);
	OXTHooksInitialize();
	EXPECT_FALSE(OXTCreateNativeControl(kOXTNativeControlTypePlayer, t_control));
	EXPECT_EQ("/", create("player", "two"));
}

}

#endif
