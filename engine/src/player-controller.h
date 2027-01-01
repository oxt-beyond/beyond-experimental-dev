/* Copyright (C) 2016 LiveCode Ltd.
 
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

#ifndef __OXT_PLAYER_CONTROLLER__
#define __OXT_PLAYER_CONTROLLER__

// What the controller of a player on macOS and Windows is drawn with, below its film
// (player-platform.cpp) and in the windows that open from it (player-popups.cpp)

#include "graphics_util.h"

#define CONTROLLER_HEIGHT 26
#define MIN_RATE -3
#define MAX_RATE 3

inline void OXTGraphicsContextAngleAndDistanceToXYOffset(int p_angle, int p_distance, OXTGFloat &r_x_offset, OXTGFloat &r_y_offset)
{
	r_x_offset = floor(0.5f + p_distance * cos(p_angle * M_PI / 180.0));
	r_y_offset = floor(0.5f + p_distance * sin(p_angle * M_PI / 180.0));
}

inline void setRamp(OXTGColor (&r_colors)[3], OXTGFloat (&r_stops)[3])
{
    r_colors[0] = OXTGColorMakeRGBA(OXTGFloat(183 / 255.0), OXTGFloat(183 / 255.0), OXTGFloat(183 / 255.0), 1.0f);
    r_colors[1] = OXTGColorMakeRGBA(1.0f, 1.0f, 1.0f, 1.0f);
    r_colors[2] = OXTGColorMakeRGBA(OXTGFloat(183 / 255.0), OXTGFloat(183 / 255.0), OXTGFloat(183 / 255.0), 1.0f);
    
    r_stops[0] = (OXTGFloat)0.00000;
    r_stops[1] = (OXTGFloat)0.50000;
    r_stops[2] = (OXTGFloat)1.00000;
}

inline void setTransform(OXTGAffineTransform &r_transform, OXTGFloat origin_x, OXTGFloat origin_y, OXTGFloat primary_x, OXTGFloat primary_y, OXTGFloat secondary_x, OXTGFloat secondary_y)
{
    OXTGAffineTransform t_transform;
    t_transform . a = primary_x - origin_x;
    t_transform . b = primary_y - origin_y;
    t_transform . c = secondary_x - origin_x;
    t_transform . d = secondary_y - origin_y;
    
    t_transform . tx = origin_x;
    t_transform . ty = origin_y;
    r_transform = t_transform;
}

inline OXTGPoint OXTRectangleScalePoints(OXTRectangle p_rect, OXTGFloat p_x, OXTGFloat p_y)
{
    return OXTGPointMake(p_rect . x + p_x * p_rect . width, p_rect . y + p_y * p_rect . height);
}

#endif
