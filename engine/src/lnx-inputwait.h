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

#ifndef LINUX_INPUT_WAIT_H
#define LINUX_INPUT_WAIT_H

// Around the calls of GTK that wait for an input method of X11 itself, which is another program: it
// is woken when it does not answer (lnx-inputwait.cpp). With false, not in here: a handler that runs
// in such a call can take its time.
class OXTLinuxInputMethodWait
{
public:
    explicit OXTLinuxInputMethodWait(bool p_waits);
    ~OXTLinuxInputMethodWait();
    OXTLinuxInputMethodWait(const OXTLinuxInputMethodWait&) = delete;
    OXTLinuxInputMethodWait& operator = (const OXTLinuxInputMethodWait&) = delete;
    
    // While GTK runs a dialog, whose fields wait for it too, or looks for events, where it hears that
    // one has started: it is woken when GoesOn() was not called for a while (the dialogs call it every
    // 0.1 seconds)
    enum Dialog { kDialog };
    OXTLinuxInputMethodWait(bool p_waits, Dialog);
    static void GoesOn(void);
private:
    unsigned int m_outer;
};

#endif
