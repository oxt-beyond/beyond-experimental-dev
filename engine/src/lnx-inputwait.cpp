/* Copyright (C) 2027 OXT-Beyond contributors.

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

// Wakes an input method of X11 itself (XIM) that does not answer.
//
// It is another program, and libX11 waits for its answers in the middle of a call, without an end.
// Fcitx 5.1.7, which Ubuntu 24.04 has, misses what it is told now and then until another event comes
// for it: when it is told two things in quick succession, as when the user goes from one window to
// another or quits. The engine stood still until something else happened on the screen.
//
// So a thread looks whether a call takes long, or a dialog of GTK's stands still. Then it sends the
// input method an event that means nothing. It has a connection of its own to the X server for that,
// as libX11 uses the engine's.

#include "lnxprefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "lnx-inputwait.h"
#include "unixthread.h"

#include <dlfcn.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <xcb/xcb.h>

#include <algorithm>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <new>
#include <string>

namespace
{

// How long a call may take before the input method is woken, how long a dialog may stand still, and
// how long it is from one time to the next at most, in microseconds
const useconds_t kWaitsInCall = 50000;
const useconds_t kWaitsInDialog = 300000;
const useconds_t kWaitsAtMost = 1000000;

// What is used of libxcb, which libX11 is made with
struct Xcb
{
    decltype(&xcb_connect) connect;
    decltype(&xcb_disconnect) disconnect;
    decltype(&xcb_connection_has_error) connection_has_error;
    decltype(&xcb_get_setup) get_setup;
    decltype(&xcb_setup_roots_iterator) setup_roots_iterator;
    decltype(&xcb_intern_atom) intern_atom;
    decltype(&xcb_intern_atom_reply) intern_atom_reply;
    decltype(&xcb_get_property) get_property;
    decltype(&xcb_get_property_reply) get_property_reply;
    decltype(&xcb_get_property_value) get_property_value;
    decltype(&xcb_get_property_value_length) get_property_value_length;
    decltype(&xcb_get_selection_owner) get_selection_owner;
    decltype(&xcb_get_selection_owner_reply) get_selection_owner_reply;
    decltype(&xcb_send_event_checked) send_event_checked;
    decltype(&xcb_request_check) request_check;
};

template <typename T> bool find(void *p_library, const char *p_name, T& r_function)
{
    r_function = (T)dlsym(p_library, p_name);
    return r_function != nil;
}

// nil if this computer doesn't have it
const Xcb *xcb(void)
{
    static Xcb s_xcb;
    static const bool s_is_there = [](void) -> bool
    {
        void *t_library = dlopen("libxcb.so.1", RTLD_LAZY | RTLD_LOCAL);
        if (t_library == nil)
            return false;
        if (find(t_library, "xcb_connect", s_xcb.connect) &&
            find(t_library, "xcb_disconnect", s_xcb.disconnect) &&
            find(t_library, "xcb_connection_has_error", s_xcb.connection_has_error) &&
            find(t_library, "xcb_get_setup", s_xcb.get_setup) &&
            find(t_library, "xcb_setup_roots_iterator", s_xcb.setup_roots_iterator) &&
            find(t_library, "xcb_intern_atom", s_xcb.intern_atom) &&
            find(t_library, "xcb_intern_atom_reply", s_xcb.intern_atom_reply) &&
            find(t_library, "xcb_get_property", s_xcb.get_property) &&
            find(t_library, "xcb_get_property_reply", s_xcb.get_property_reply) &&
            find(t_library, "xcb_get_property_value", s_xcb.get_property_value) &&
            find(t_library, "xcb_get_property_value_length", s_xcb.get_property_value_length) &&
            find(t_library, "xcb_get_selection_owner", s_xcb.get_selection_owner) &&
            find(t_library, "xcb_get_selection_owner_reply", s_xcb.get_selection_owner_reply) &&
            find(t_library, "xcb_send_event_checked", s_xcb.send_event_checked) &&
            find(t_library, "xcb_request_check", s_xcb.request_check))
            return true;
        dlclose(t_library);
        return false;
    }();
    return s_is_there ? &s_xcb : nil;
}

struct Free
{
    void operator () (void *p_block) const { free(p_block); }
};
template <typename T> std::unique_ptr<T, Free> taken(T *p_block)
{
    return std::unique_ptr<T, Free>(p_block);
}

xcb_atom_t atom(const Xcb& x, xcb_connection_t *p_connection, const char *p_name)
{
    auto t_reply = taken(x.intern_atom_reply(p_connection, x.intern_atom(p_connection, 0, strlen(p_name), p_name), nil));
    return t_reply != nil ? t_reply->atom : xcb_atom_t(XCB_ATOM_NONE);
}

// Sends an event of no meaning to each input method that the display has. (They are named in this
// property of the first screen, and the window of each has the selection of its name)
void wake(const Xcb& x, xcb_connection_t *p_connection)
{
    if (x.connection_has_error(p_connection))
        return;
    
    xcb_window_t t_root = x.setup_roots_iterator(x.get_setup(p_connection)).data->root;
    xcb_atom_t t_servers = atom(x, p_connection, "XIM_SERVERS");
    xcb_atom_t t_nothing = atom(x, p_connection, "_OXT_NOTHING");
    auto t_names = taken(x.get_property_reply(p_connection,
        x.get_property(p_connection, 0, t_root, t_servers, XCB_ATOM_ATOM, 0, 1024), nil));
    if (t_names == nil || t_names->format != 32)
        return;
    
    const xcb_atom_t *t_name = static_cast<const xcb_atom_t *>(x.get_property_value(t_names.get()));
    for (int i = x.get_property_value_length(t_names.get()) / sizeof(xcb_atom_t); i > 0; i--)
    {
        auto t_owner = taken(x.get_selection_owner_reply(p_connection, x.get_selection_owner(p_connection, *t_name++), nil));
        if (t_owner == nil || t_owner->owner == XCB_WINDOW_NONE)
            continue;
        xcb_client_message_event_t t_event = {};
        t_event.response_type = XCB_CLIENT_MESSAGE;
        t_event.format = 32;
        t_event.window = t_owner->owner;
        t_event.type = t_nothing;
        // (This waits until the server has it)
        taken(x.request_check(p_connection, x.send_event_checked(p_connection, 0, t_owner->owner, XCB_EVENT_MASK_NO_EVENT,
                                                                 reinterpret_cast<const char *>(&t_event))));
    }
}

// What the engine and the thread tell each other
struct Waits
{
    std::mutex mutex;
    std::condition_variable begins;
    std::string display;
    // How long the engine waits for an input method before that is woken (0: it does not wait), and
    // which time that is
    useconds_t before = 0;
    uint32_t time = 0;
};

void *look_after(void *p_waits)
{
    Waits& t_waits = *static_cast<Waits *>(p_waits);
    std::unique_lock<std::mutex> t_lock(t_waits.mutex);
    while (true)
    {
        t_waits.begins.wait(t_lock, [&t_waits](void) { return t_waits.before != 0; });
        uint32_t t_time = t_waits.time;
        
        // (Most of the time it has its answer at once. This does not hear of that)
        for (useconds_t t_wait = t_waits.before; ; t_wait = std::min(t_wait * 2, kWaitsAtMost))
        {
            t_lock.unlock();
            usleep(t_wait);
            t_lock.lock();
            if (t_waits.before == 0 || t_waits.time != t_time)
                break;
            
            // (The engine can't go on while this connects, which looks at variables of its
            // environment. A script could set one meanwhile)
            const Xcb *t_xcb = xcb();
            if (t_xcb == nil)
                continue;
            xcb_connection_t *t_connection = t_xcb->connect(t_waits.display.c_str(), nil);
            t_lock.unlock();
            wake(*t_xcb, t_connection);
            t_xcb->disconnect(t_connection);
            t_lock.lock();
        }
    }
    return nil;
}

// What the thread is given when the engine waits for the first time. It is there until the engine
// has ended, as the thread is
Waits *s_waits = nil;

void set_waits(useconds_t p_before)
{
    if (s_waits == nil)
    {
        pthread_t t_thread;
        if (p_before == 0)
            return;
        s_waits = new (std::nothrow) Waits;
        if (s_waits == nil)
            return;
        s_waits->display = gdk_display_get_name(OXTLinuxGetDisplay());
        if (OXTUnixStartThread(look_after, s_waits, t_thread))
            pthread_detach(t_thread);
    }
    
    std::lock_guard<std::mutex> t_lock(s_waits->mutex);
    s_waits->before = p_before;
    s_waits->time++;
    if (p_before != 0)
        s_waits->begins.notify_one();
}

// (Only the engine's main thread sets it)
useconds_t get_waits(void)
{
    return s_waits != nil ? s_waits->before : 0;
}

}

OXTLinuxInputMethodWait::OXTLinuxInputMethodWait(bool p_waits)
    : m_outer(get_waits())
{
    if (p_waits || m_outer != 0)
        set_waits(p_waits ? kWaitsInCall : 0);
}

OXTLinuxInputMethodWait::OXTLinuxInputMethodWait(bool p_waits, Dialog)
    : m_outer(get_waits())
{
    if (p_waits)
        set_waits(kWaitsInDialog);
}

void OXTLinuxInputMethodWait::GoesOn(void)
{
    if (get_waits() != 0)
        set_waits(get_waits());
}

OXTLinuxInputMethodWait::~OXTLinuxInputMethodWait()
{
    if (get_waits() != 0 || m_outer != 0)
        set_waits(m_outer);
}
