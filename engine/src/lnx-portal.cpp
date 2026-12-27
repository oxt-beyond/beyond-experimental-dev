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

#include "lnxprefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "globals.h"
#include "engine-settings.h"
#include "image.h"
#include "mcio.h"
#include "mode.h"
#include "osspec.h"

#include "lnxdc.h"
#include "lnx-portal.h"

#include <gdk/gdkkeysyms.h>

#include <unistd.h>

////////////////////////////////////////////////////////////////////////////////

extern "C" int initialise_weak_link_gio(void);

// The GLib headers that the GTK 2 engine is built with (thirdparty/headers/linux) are older
// than GVariant and GDBus, so what is used of them here is declared as GLib and GIO declare it
// (linux.stubs binds it)
#ifndef __G_VARIANT_H__
extern "C"
{
    typedef struct _GVariant GVariant;
    typedef struct _GVariantType GVariantType;
    GVariant *g_variant_get_child_value(GVariant *value, gsize index);
    const gchar *g_variant_get_string(GVariant *value, gsize *length);
    guint32 g_variant_get_uint32(GVariant *value);
    gboolean g_variant_is_of_type(GVariant *value, const GVariantType *type);
    GVariant *g_variant_lookup_value(GVariant *dictionary, const gchar *key, const GVariantType *expected_type);
    GVariant *g_variant_parse(const GVariantType *type, const gchar *text, const gchar *limit, const gchar **endptr, GError **error);
    void g_variant_unref(GVariant *value);
}
#endif

#ifndef __G_DBUS_CONNECTION_H__
extern "C"
{
    typedef struct _GAsyncResult GAsyncResult;
    typedef struct _GCancellable GCancellable;
    typedef struct _GDBusAuthObserver GDBusAuthObserver;
    typedef struct _GDBusConnection GDBusConnection;
    typedef void (*GAsyncReadyCallback)(GObject *source, GAsyncResult *result, gpointer data);
    typedef void (*GDBusSignalCallback)(GDBusConnection *connection, const gchar *sender, const gchar *path, const gchar *interface_name,
                                        const gchar *signal_name, GVariant *parameters, gpointer data);

    typedef enum
    {
        G_BUS_TYPE_SESSION = 2
    }
    GBusType;

    typedef enum
    {
        G_DBUS_CALL_FLAGS_NONE = 0
    }
    GDBusCallFlags;

    typedef enum
    {
        G_DBUS_CONNECTION_FLAGS_AUTHENTICATION_CLIENT = 1 << 0,
        G_DBUS_CONNECTION_FLAGS_MESSAGE_BUS_CONNECTION = 1 << 3
    }
    GDBusConnectionFlags;

    typedef enum
    {
        G_DBUS_SIGNAL_FLAGS_NONE = 0
    }
    GDBusSignalFlags;

    gchar *g_dbus_address_get_for_bus_sync(GBusType type, GCancellable *cancellable, GError **error);
    GDBusConnection *g_dbus_connection_new_for_address_sync(const gchar *address, GDBusConnectionFlags flags, GDBusAuthObserver *observer,
                                                            GCancellable *cancellable, GError **error);
    gboolean g_dbus_connection_is_closed(GDBusConnection *connection);
    gboolean g_dbus_connection_flush_sync(GDBusConnection *connection, GCancellable *cancellable, GError **error);
    gboolean g_dbus_connection_close_sync(GDBusConnection *connection, GCancellable *cancellable, GError **error);
    guint g_dbus_connection_signal_subscribe(GDBusConnection *connection, const gchar *sender, const gchar *interface_name, const gchar *member,
                                             const gchar *path, const gchar *arg0, GDBusSignalFlags flags, GDBusSignalCallback callback,
                                             gpointer data, GDestroyNotify free_data);
    void g_dbus_connection_signal_unsubscribe(GDBusConnection *connection, guint subscription);
    void g_dbus_connection_call(GDBusConnection *connection, const gchar *name, const gchar *path, const gchar *interface_name, const gchar *method,
                                GVariant *parameters, const GVariantType *reply_type, GDBusCallFlags flags, gint timeout,
                                GCancellable *cancellable, GAsyncReadyCallback callback, gpointer data);
    GVariant *g_dbus_connection_call_finish(GDBusConnection *connection, GAsyncResult *result, GError **error);
}
#endif

////////////////////////////////////////////////////////////////////////////////

// (As G_VARIANT_TYPE, which also has GLib check the text)
static const GVariantType *MCLinuxVariantType(const char *p_type)
{
    return reinterpret_cast<const GVariantType *>(p_type);
}

static const char kPortalName[] = "org.freedesktop.portal.Desktop";
static const char kPortalPath[] = "/org/freedesktop/portal/desktop";
static const char kPortalRequestInterface[] = "org.freedesktop.portal.Request";

// Something that the portal is asked for. It replies at once, with the path of an object that
// stands for the question, and answers later with a signal of that object
struct MCLinuxPortalRequest
{
    // The function that waits for the answer, and GLib for as long as the call has no reply
    uint32_t references;

    // This request's own, which ends with it
    GDBusConnection *connection;

    // Whether there is nothing more to wait for, and whether nobody waits for it any more
    bool is_over;
    bool is_given_up;

    MCLinuxPortalAnswer answer;

    // What came with a yes
    GVariant *results;

    // The question's object. NULL until the portal has the question
    GVariant *path;
};

static void MCLinuxPortalRequestRelease(MCLinuxPortalRequest *p_request)
{
    p_request->references -= 1;
    if (p_request->references != 0)
        return;

    if (p_request->results != NULL)
        g_variant_unref(p_request->results);
    if (p_request->path != NULL)
        g_variant_unref(p_request->path);
    g_dbus_connection_flush_sync(p_request->connection, NULL, NULL);
    g_dbus_connection_close_sync(p_request->connection, NULL, NULL);
    g_object_unref(p_request->connection);
    MCMemoryDelete(p_request);
}

// A question that nobody waits for any more is not to stay on the screen
static void MCLinuxPortalTakeQuestionBack(MCLinuxPortalRequest *p_request)
{
    g_dbus_connection_call(p_request->connection, kPortalName, g_variant_get_string(p_request->path, NULL), kPortalRequestInterface,
                           "Close", NULL, NULL, G_DBUS_CALL_FLAGS_NONE, -1, NULL, NULL, NULL);
}

static void MCLinuxPortalHasReplied(GObject *p_connection, GAsyncResult *p_result, gpointer p_context)
{
    MCLinuxPortalRequest *t_request;
    t_request = static_cast<MCLinuxPortalRequest *>(p_context);

    GVariant *t_reply;
    t_reply = g_dbus_connection_call_finish(t_request->connection, p_result, NULL);
    if (t_reply != NULL)
    {
        t_request->path = g_variant_get_child_value(t_reply, 0);
        g_variant_unref(t_reply);
        if (t_request->is_given_up)
            MCLinuxPortalTakeQuestionBack(t_request);
    }
    else
    {
        // There is no portal, or it doesn't know what it is asked for
        t_request->is_over = true;
    }

    MCLinuxPortalRequestRelease(t_request);
}

static void MCLinuxPortalHasAnswered(GDBusConnection *p_connection, const gchar *p_sender, const gchar *p_path, const gchar *p_interface,
                                     const gchar *p_signal, GVariant *p_parameters, gpointer p_context)
{
    MCLinuxPortalRequest *t_request;
    t_request = static_cast<MCLinuxPortalRequest *>(p_context);
    if (t_request->is_over || !g_variant_is_of_type(p_parameters, MCLinuxVariantType("(ua{sv})")))
        return;

    GVariant *t_response;
    t_response = g_variant_get_child_value(p_parameters, 0);
    if (g_variant_get_uint32(t_response) == 0)
    {
        t_request->answer = kMCLinuxPortalAnswerYes;
        t_request->results = g_variant_get_child_value(p_parameters, 1);
    }
    else
    {
        // (1 when the user has said no just now. When they did so before, or the desktop has
        // not even asked, it is 2)
        t_request->answer = kMCLinuxPortalAnswerNo;
    }
    g_variant_unref(t_response);

    t_request->is_over = true;
}

// The bus tells who has the portal's name now: nobody when it has ended
static void MCLinuxPortalHasNewOwner(GDBusConnection *p_connection, const gchar *p_sender, const gchar *p_path, const gchar *p_interface,
                                     const gchar *p_signal, GVariant *p_parameters, gpointer p_context)
{
    if (!g_variant_is_of_type(p_parameters, MCLinuxVariantType("(sss)")))
        return;

    GVariant *t_owner;
    t_owner = g_variant_get_child_value(p_parameters, 2);
    if (*g_variant_get_string(t_owner, NULL) == '\0')
        static_cast<MCLinuxPortalRequest *>(p_context)->is_over = true;
    g_variant_unref(t_owner);
}

static bool MCLinuxPortalIsEscape(GdkEvent *p_event, void *p_context)
{
    return p_event->type == GDK_KEY_PRESS && p_event->key.keyval == GDK_KEY_Escape;
}

static void MCLinuxPortalWaitForAnswer(MCLinuxPortalRequest *p_request)
{
    MCScreenDC *t_screen;
    t_screen = static_cast<MCScreenDC *>(MCscreen);

    while (true)
    {
        // (This takes in all that has come, the portal's answer too, so that what is waited for
        // below has not been there before)
        MCS_answerendsignal();
        t_screen->expose();

        if (p_request->is_over || g_dbus_connection_is_closed(p_request->connection))
            break;

        GdkEvent *t_key;
        t_key = NULL;
        if (MCEngineIsQuitting() || t_screen->takeabortkey() || t_screen->TakeFilteredEvent(MCLinuxPortalIsEscape, t_key, NULL))
        {
            if (t_key != NULL)
                gdk_event_free(t_key);
            p_request->answer = kMCLinuxPortalAnswerNo;
            p_request->is_given_up = true;
            break;
        }

        t_screen->EnqueueGdkEvents(true);
    }
}

// Whether the user's session has a bus. (GIO starts one where there is none, and that would
// have no portal)
static bool MCLinuxHasSessionBus(void)
{
    if (getenv("DBUS_SESSION_BUS_ADDRESS") != NULL)
        return true;

    const char *t_folder;
    t_folder = getenv("XDG_RUNTIME_DIR");
    if (t_folder == NULL)
        return false;

    char t_path[PATH_MAX];
    snprintf(t_path, sizeof(t_path), "%s/bus", t_folder);
    return access(t_path, F_OK) == 0;
}

// A connection of its own to the bus: the one that GIO shares in a program ends the program
// when the bus goes away. NULL when there is none
static GDBusConnection *MCLinuxConnectToSessionBus(void)
{
    static bool s_has_gio = initialise_weak_link_gio() != 0;
    if (!s_has_gio || !MCLinuxHasSessionBus())
        return NULL;

    gchar *t_address;
    t_address = g_dbus_address_get_for_bus_sync(G_BUS_TYPE_SESSION, NULL, NULL);
    if (t_address == NULL)
        return NULL;

    GDBusConnection *t_connection;
    t_connection = g_dbus_connection_new_for_address_sync(t_address,
                                                          GDBusConnectionFlags(G_DBUS_CONNECTION_FLAGS_AUTHENTICATION_CLIENT |
                                                                               G_DBUS_CONNECTION_FLAGS_MESSAGE_BUS_CONNECTION),
                                                          NULL, NULL, NULL);
    g_free(t_address);
    return t_connection;
}

// Asks for something that is a method of one of the portal's interfaces, with a window of this
// program in front of which the user can be asked. A yes can come with results, which are the
// caller's to release
static MCLinuxPortalAnswer MCLinuxPortalAsk(const char *p_interface, const char *p_method, GVariant*& r_results)
{
    GDBusConnection *t_connection;
    t_connection = MCLinuxConnectToSessionBus();
    if (t_connection == NULL)
        return kMCLinuxPortalAnswerNone;

    MCLinuxPortalRequest *t_request;
    if (!MCMemoryNew(t_request))
    {
        g_object_unref(t_connection);
        return kMCLinuxPortalAnswerNone;
    }
    t_request->references = 1;
    t_request->connection = t_connection;
    t_request->answer = kMCLinuxPortalAnswerNone;

    // The portal sends its answers only to the connection that has asked, and this one asks
    // for nothing else. So an answer is known without the path, which comes too late for it
    // when the portal is quick
    guint t_answers, t_owners;
    t_answers = g_dbus_connection_signal_subscribe(t_connection, kPortalName, kPortalRequestInterface, "Response", NULL, NULL,
                                                   G_DBUS_SIGNAL_FLAGS_NONE, MCLinuxPortalHasAnswered, t_request, NULL);
    t_owners = g_dbus_connection_signal_subscribe(t_connection, "org.freedesktop.DBus", "org.freedesktop.DBus", "NameOwnerChanged",
                                                  "/org/freedesktop/DBus", kPortalName, G_DBUS_SIGNAL_FLAGS_NONE,
                                                  MCLinuxPortalHasNewOwner, t_request, NULL);

    char t_window[32];
    t_window[0] = '\0';
    if (MCModeGetParentWindow() != DNULL)
        snprintf(t_window, sizeof(t_window), "x11:%lx", (unsigned long)x11::gdk_x11_drawable_get_xid(MCModeGetParentWindow()));

    char t_text[64];
    snprintf(t_text, sizeof(t_text), "('%s', {})", t_window);

    GVariant *t_parameters;
    t_parameters = g_variant_parse(MCLinuxVariantType("(sa{sv})"), t_text, NULL, NULL, NULL);
    t_request->references += 1;
    g_dbus_connection_call(t_connection, kPortalName, kPortalPath, p_interface, p_method, t_parameters, MCLinuxVariantType("(o)"),
                           G_DBUS_CALL_FLAGS_NONE, -1, NULL, MCLinuxPortalHasReplied, t_request);
    g_variant_unref(t_parameters);

    MCLinuxPortalWaitForAnswer(t_request);

    // (Before the portal has replied there is no path to do it with yet: it is done when that
    // comes)
    if (t_request->is_given_up && t_request->path != NULL)
        MCLinuxPortalTakeQuestionBack(t_request);

    g_dbus_connection_signal_unsubscribe(t_connection, t_answers);
    g_dbus_connection_signal_unsubscribe(t_connection, t_owners);

    MCLinuxPortalAnswer t_answer;
    t_answer = t_request->answer;
    r_results = t_request->results;
    t_request->results = NULL;
    MCLinuxPortalRequestRelease(t_request);
    return t_answer;
}

////////////////////////////////////////////////////////////////////////////////

// Reads the picture in the file at a URI, which the portal has made for this program only:
// nobody else takes it away. Nil when it can't be read
static MCImageBitmap *MCLinuxTakePictureFile(const char *p_uri)
{
    gchar *t_filename;
    t_filename = g_filename_from_uri(p_uri, NULL, NULL);
    if (t_filename == NULL)
        return nil;

    MCAutoStringRef t_path;
    bool t_success;
    t_success = MCStringCreateWithSysString(t_filename, &t_path);
    g_free(t_filename);
    if (!t_success)
        return nil;

    IO_handle t_stream;
    t_stream = MCS_open(*t_path, kMCOpenFileModeRead, False, False, 0);
    if (t_stream == nil)
        return nil;

    MCBitmapFrame *t_frames;
    uindex_t t_frame_count;
    t_frames = nil;
    t_frame_count = 0;
    /* UNCHECKED */ MCImageDecode(t_stream, t_frames, t_frame_count);
    MCS_close(t_stream);
    MCS_unlink(*t_path);

    MCImageBitmap *t_picture;
    t_picture = nil;
    if (t_frame_count != 0)
    {
        t_picture = t_frames[0].image;
        t_frames[0].image = nil;
    }
    MCImageFreeFrames(t_frames, t_frame_count);
    return t_picture;
}

MCLinuxPortalAnswer MCLinuxPortalTakePictureOfScreen(MCImageBitmap*& r_picture)
{
    // (A script can want one while this waits for another: shutDownRequest)
    static bool s_is_asking = false;
    if (s_is_asking)
        return kMCLinuxPortalAnswerNone;

    GVariant *t_results;
    s_is_asking = true;
    MCLinuxPortalAnswer t_answer;
    t_answer = MCLinuxPortalAsk("org.freedesktop.portal.Screenshot", "Screenshot", t_results);
    s_is_asking = false;

    if (t_answer != kMCLinuxPortalAnswerYes)
        return t_answer;

    r_picture = nil;
    GVariant *t_uri;
    t_uri = g_variant_lookup_value(t_results, "uri", MCLinuxVariantType("s"));
    if (t_uri != NULL)
    {
        r_picture = MCLinuxTakePictureFile(g_variant_get_string(t_uri, NULL));
        g_variant_unref(t_uri);
    }
    g_variant_unref(t_results);

    return r_picture != nil ? kMCLinuxPortalAnswerYes : kMCLinuxPortalAnswerNone;
}
