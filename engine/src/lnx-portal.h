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

#ifndef __LNX_PORTAL_H__
#define __LNX_PORTAL_H__

#include "imagebitmap.h"

// The portal of a Linux desktop: what a program can't have by itself it asks the desktop for
// there, and the desktop asks the user whether it may
// (https://flatpak.github.io/xdg-desktop-portal/docs)

enum MCLinuxPortalAnswer
{
    kMCLinuxPortalAnswerYes,

    // The user doesn't want it, this time or ever
    kMCLinuxPortalAnswerNo,

    // The desktop has no portal, or has one that can't do it
    kMCLinuxPortalAnswerNone,
};

// Asks for a picture of all that is on the screen, and waits for it. Most desktops ask the
// user only the first time, and remember the answer.
//
// Meanwhile the stacks are painted, but hear of nothing. The Escape key takes the question
// back, which is a no, when a stack has the keyboard rather than the desktop's question
MCLinuxPortalAnswer MCLinuxPortalTakePictureOfScreen(MCImageBitmap*& r_picture);

#endif
