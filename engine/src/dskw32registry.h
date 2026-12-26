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

#ifndef __DSKW32REGISTRY_H__
#define __DSKW32REGISTRY_H__

////////////////////////////////////////////////////////////////////////////////

// The part of the Windows system that reads and changes the registry
struct MCWindowsRegistry: public MCWindowsSystemServiceInterface
{
	virtual bool QueryRegistry(MCStringRef p_key, MCValueRef& r_value, MCStringRef& r_type, MCStringRef& r_error);
	virtual bool SetRegistry(MCStringRef p_key, MCValueRef p_value, MCSRegistryValueType p_type, MCStringRef& r_error);
	virtual bool DeleteRegistry(MCStringRef p_key, MCStringRef& r_error);
	virtual bool ListRegistry(MCStringRef p_path, MCListRef& r_list, MCStringRef& r_error);
};

////////////////////////////////////////////////////////////////////////////////

#endif
