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

#ifndef __OXT_ACTIONS__
#define __OXT_ACTIONS__

// Work that a statement of a script can make necessary, and that is done once, after the
// statement or when somebody waits for it. All of it is on the thread that scripts run on.

enum
{
    kOXTActionsUpdateScreen = 1 << 0,
    kOXTActionsDrainDeletedObjects = 1 << 2,
    // (Linux: OXTS_answerendsignal, osspec.h)
    kOXTActionsAnswerEndSignal = 1 << 3,
};

// Who does the work. The language only knows that there is some; the engine's own is in
// language-host.cpp, and a test can have another.
class OXTActionsHost
{
public:
    virtual void DrainDeletedObjects(void) = 0;
    virtual void UpdateScreen(void) = 0;
    virtual void AnswerEndSignal(void) = 0;

    // Whether a screen update that is necessary is made after this statement already. If
    // not it stays scheduled for a later statement or the next wait.
    virtual bool IsScreenUpdateDue(void) = 0;

protected:
    // (nobody deletes one)
    ~OXTActionsHost(void) = default;
};

// As long as there is none, nothing is done, and what is necessary stays so
void OXTActionsSetHost(OXTActionsHost *p_host);

bool OXTActionsIsScreenUpdateDue(void);

// What of it is necessary now. Only the functions below use it, which are here because
// they run after every statement
class OXTActionsRequired
{
    static uint32_t s_mask;

    friend void OXTActionsInitialize(void);
    friend void OXTActionsDoRunSome(uint32_t mask);
    friend void OXTActionsSchedule(uint32_t mask);
    friend void OXTActionsRunAll(void);
    friend void OXTActionsRunSome(uint32_t mask);
    friend void OXTActionsRunAfterStatement(void);
};

// Called by X_clear_globals: nothing is
void OXTActionsInitialize(void);

void OXTActionsDoRunSome(uint32_t mask);

inline void OXTActionsSchedule(uint32_t mask)
{
    OXTActionsRequired::s_mask |= mask;
}

inline void OXTActionsRunAll(void)
{
    if (OXTActionsRequired::s_mask != 0)
        OXTActionsDoRunSome(UINT32_MAX);
}

inline void OXTActionsRunSome(uint32_t mask)
{
    if ((OXTActionsRequired::s_mask & mask) != 0)
        OXTActionsDoRunSome(mask);
}

// After each statement of a script: everything the statement made
// necessary, except a screen update that is not due yet
inline void OXTActionsRunAfterStatement(void)
{
    if (OXTActionsRequired::s_mask == 0)
        return;
    if ((OXTActionsRequired::s_mask & kOXTActionsUpdateScreen) != 0 && !OXTActionsIsScreenUpdateDue())
        OXTActionsRunSome(~uint32_t(kOXTActionsUpdateScreen));
    else
        OXTActionsDoRunSome(UINT32_MAX);
}

inline void OXTRedrawUpdateScreen(void)
{
    OXTActionsRunSome(kOXTActionsUpdateScreen);
}

#endif
