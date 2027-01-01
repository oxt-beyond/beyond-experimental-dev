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
struct OXTWindowsRegistry: public OXTWindowsSystemServiceInterface
{
	virtual bool QueryRegistry(OXTStringRef p_key, OXTValueRef& r_value, OXTStringRef& r_type, OXTStringRef& r_error);
	virtual bool SetRegistry(OXTStringRef p_key, OXTValueRef p_value, OXTSRegistryValueType p_type, OXTStringRef& r_error);
	virtual bool DeleteRegistry(OXTStringRef p_key, OXTStringRef& r_error);
	virtual bool ListRegistry(OXTStringRef p_path, OXTListRef& r_list, OXTStringRef& r_error);
	virtual OXTSRegistryValueType RegistryTypeFromString(OXTStringRef p_type);
};

////////////////////////////////////////////////////////////////////////////////

#endif
