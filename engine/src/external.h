/* Copyright (C) 2003-2015 LiveCode Ltd.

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

#ifndef __OXT_EXTERNAL__
#define __OXT_EXTERNAL__

////////////////////////////////////////////////////////////////////////////////

typedef bool (*OXTExternalListHandlersCallback)(void *state, Handler_type type, const char *name, uint32_t index);

class OXTExternal;

// Makes one that has loaded nothing yet
typedef OXTExternal *(*OXTExternalCreateCallback)(void);

// The first kind (getXtable, externalv0.cpp) and the second (MCExternalDescribe, externalv1.cpp)
OXTExternal *OXTExternalCreateV0(void);
OXTExternal *OXTExternalCreateV1(void);

class OXTExternal
{
public:
	OXTExternal(void);
	virtual ~OXTExternal(void);

	virtual const char *GetName(void) const = 0;
	virtual Handler_type GetHandlerType(uint32_t index) const = 0;
	virtual bool ListHandlers(OXTExternalListHandlersCallback callback, void *state) = 0;
	virtual Exec_stat Handle(OXTObject *p_context, Handler_type p_type, uint32_t p_index, OXTParameter *p_parameters) = 0;
	
	// What makes one of each kind. The engine says it as it starts (X_clear_globals): an external
	// can reach nearly all of the engine, and loading one needs none of that
	static void SetKinds(OXTExternalCreateCallback p_create_v0, OXTExternalCreateCallback p_create_v1);

	static OXTExternal *Load(OXTStringRef p_filename);
	static void Unload(OXTExternal *p_external);

	// Called on exit to cleanup all external instances.
	static void Cleanup(void);

protected:
	virtual bool Prepare(void) = 0;
	virtual bool Initialize(void) = 0;
	virtual void Finalize(void) = 0;

	OXTExternal *m_next;

	uint32_t m_references;
	OXTSAutoLibraryRef m_module;
	const char *m_name;

	static OXTExternal *s_externals;

	static OXTExternalCreateCallback s_create_v0;
	static OXTExternalCreateCallback s_create_v1;
};

////////////////////////////////////////////////////////////////////////////////

// The file to load for an external that the engine comes with or a standalone lists: false if
// there is none, and nil if it is no external but a database driver, which is only asked for on
// Android and has been loaded (externalfile.cpp, externalfile-android.cpp)
bool OXTExternalFindFile(OXTStringRef p_external, OXTStringRef& r_filename);

////////////////////////////////////////////////////////////////////////////////

// An external handler maps a handler name to external and handler index. The
// external index is the position in the OXTExternalHandlerList's extenals
// array, while the handler index is private to the external and uniquely
// identifies the corresponding handler.
struct OXTExternalHandlerListEntry
{
	OXTNameRef name;
	uint16_t external;
	uint16_t handler;
};

// An external handler list manages a collection of handlers whose
// implementation is in externals. The object merges the handler tables from
// all its externals into a single, flat binary-searchable list. Both OXTStack
// and OXTDispatch use this object to manage their external lists.
class OXTExternalHandlerList
{
public:
	OXTExternalHandlerList(void);
	~OXTExternalHandlerList(void);

	// Returns true if the handler list is empty.
	bool IsEmpty(void);

	// Create a return-delimited list of external names.
	bool ListExternals(OXTStringRef& r_list);

	// Create a return-delimited list of external handlers of the given type.
	bool ListHandlers(Handler_type p_type, OXTStringRef& r_list);

	// Looks to see if there is a handler of the given type.
	bool HasHandler(OXTNameRef handler, Handler_type type);
	
	// Attempt to load the external with the given path.
	bool Load(OXTStringRef p_external);

	// Attempt to handle the given message.
	Exec_stat Handle(OXTObject *p_object, Handler_type type, OXTNameRef p_message, OXTParameter *p_parameters);

private:
	// Lookup name in the handler list, returning true if it is found, false
	// if not. In either case 'r_index' is set to the location the entry
	// would be at.
	bool Lookup(OXTNameRef name, uindex_t& r_index);

	// This is the callback to OXTExternal::ListHandlers, used to build up the
	// handler list.
	static bool AddHandler(void *state, Handler_type type, const char *name, uint32_t index);

	// The list of externals the list managers.
	OXTRawArray<OXTExternal *> m_externals;

	// The aggregated list of handlers from all the managed externals.
	OXTRawArray<OXTExternalHandlerListEntry> m_handlers;
};

////////////////////////////////////////////////////////////////////////////////

#endif
