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

#ifndef LINUX_SELECTION_H
#define LINUX_SELECTION_H

#include "foundation.h"
#include "foundation-auto.h"

#include <gdk/gdk.h>

#include <list>
#include <memory>

struct MCLinuxWindowUnref
{
    void operator()(GdkWindow *p_window) const { g_object_unref(p_window); }
};
typedef std::unique_ptr<GdkWindow, MCLinuxWindowUnref> MCLinuxWindowRef;

// What other programs are given in pieces. X takes no more than a certain size
// at once (16 MB, as a rule). Something larger is announced, and each piece of
// it goes out when the one before has been taken, with an empty one as the last
// (INCR, ICCCM 2.7.2).
class MCLinuxSelectionTransfers
{
public:
    MCLinuxSelectionTransfers() = default;
    ~MCLinuxSelectionTransfers();
    
    // The most that can be put into a property of a window at once, in bytes
    static uindex_t GetMaximumSize(GdkDisplay *p_display);
    
    // Announces p_data, which has the type p_type, in p_property of the window
    // that wants it. False if that window is gone.
    bool Begin(GdkWindow *p_requestor, GdkAtom p_property, GdkAtom p_type, MCDataRef p_data);
    
    // Whether an event says how one of them goes on: the other program has taken
    // the property's contents, or its window is gone
    bool IsAbout(const GdkEvent *p_event) const;
    
    // Sends the next piece, or gives up what p_event says can't go on
    void HandleEvent(const GdkEvent *p_event);
    
    // Gives up all of them
    void Clear();

private:
    struct Transfer
    {
        MCLinuxWindowRef requestor;
        GdkAtom property;
        GdkAtom type;
        MCAutoDataRef data;
        // How much has been sent
        uindex_t sent;
        // Whether something has been taken since it was last looked at
        bool active;
    };
    
    // Whether an event is about this one
    static bool IsAbout(const Transfer& p_transfer, const GdkEvent *p_event);
    
    // Other programs can stop anywhere, without a word
    static gboolean GiveUpIdle(gpointer p_self);
    
    std::list<Transfer> m_transfers;
    guint m_timer = 0;
};

#endif  /* ifndef LINUX_SELECTION_H */
