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

#ifndef __MC_UNCAUGHT_ERROR__
#define __MC_UNCAUGHT_ERROR__

#include "objecthandle.h"

////////////////////////////////////////////////////////////////////////////////

// What becomes of an error that no script caught.
//
// The engine writes down what is wrong in two lists: MCeerror, what failed while
// a script ran, and MCperror, what does not compile (mcerror.h). MCerrorptr is
// the object that has the script. When a message is over, and its error is still
// there, somebody is told of it:
//
// - with windows a script is, with errorDialog. That is a message of its own,
//   which comes after those that wait already. The IDE shows the error then.
// - without windows a line is written to the terminal, for a message that the
//   engine sends itself. (For one that was sent for later, or idle, there is an
//   errorDialog as well.)
//
// A script that does not compile is told of when the first message comes to its
// object, with scriptParsingError, and without windows in the same way.
//
// What was told, or is told to nobody, is no part of the next error.

// The error of a message that the engine sent to p_object. p_sender_tells: the
// sender does more with it (MCUncaughtErrorOfPendingMessage).
void MCUncaughtErrorOfMessage(MCObject *p_object, bool p_sender_tells);

// The error of a message to p_object whose time has come: one that a script sent
// "in 1 second", say.
void MCUncaughtErrorOfPendingMessage(MCObject *p_object, MCNameRef p_message);

// The error of a message that comes again and again until it fails: idle,
// mouseWithin, mouseStillDown. With windows MCUncaughtErrorOfMessage has told of
// it by then.
void MCUncaughtErrorOfRepeatedMessage(MCObject *p_object);

// The script of p_object does not compile, at p_line and p_column, and no script
// has handled its scriptParsingError.
void MCUncaughtErrorOfScript(MCObject *p_object, uint2 p_line, uint2 p_column);

// Sends errorDialog, to the object that has the script (p_object if that is not
// known) or to the one that locked the error dialogs, and forgets the error.
void MCUncaughtErrorSendDialog(MCObject *p_object);

// Forgets it
void MCUncaughtErrorForget(void);

// The error leaves p_object, because no handler there has caught it. The first object
// that it leaves is the one that has the script (MCerrorptr)
void MCUncaughtErrorLeaves(MCObject *p_object);

// The lockErrorDialogs
extern Boolean MClockerrors;
// and the object whose script has locked or unlocked them last, which gets errorDialog
// in place of the one with the error
extern MCObjectHandle MCerrorlockptr;

////////////////////////////////////////////////////////////////////////////////

#endif
