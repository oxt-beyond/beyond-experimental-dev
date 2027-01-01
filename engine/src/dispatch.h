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
   Tom Perry (2026); its Git history and CHANGELOG.md say what changed. */

////////////////////////////////////////////////////////////////////////////////
//
//  Private Header File:
//    dispatch.h
//
//  Description:
//    This file contains the definition of the OXTDispatch object.
//
//  Changes:
//    2009-06-25 MW Added OXTDispatch::readstartupstack method to support project
//                  info loading.
//
////////////////////////////////////////////////////////////////////////////////

#ifndef	DISPATCH_H
#define	DISPATCH_H

#include "object.h"

typedef bool (*OXTStackForEachCallback)(OXTStack *p_stack, void *p_context);

class OXTDispatch : public OXTObject
{
	char *license;
	OXTStack *stacks;
	OXTFontlist *fonts;
	Boolean handling;
	real8 starttime;
	OXTObjectHandle menu;
	OXTStack *panels;
	// The current folder as the engine starts, and the engine's own (openstartup)
	OXTAutoStringRef startdir;
	OXTAutoStringRef enginedir;

	bool m_drag_end_sent;
    bool m_showing_mnemonic_underline;

	// MW-2013-03-20: [[ MainStacksChanged ]] Set to true if the list of mainStacks has changed.
	bool m_mainstacks_changed;

	OXTExternalHandlerList *m_externals;

    OXTStack *m_transient_stacks;
    
	static OXTImage *imagecache;

    static OXTPropertyInfo kProperties[];
	static OXTObjectPropertyTable kPropertyTable;

    // AL-2015-02-10: [[ Standalone Inclusions ]] Add resource mapping array to OXTDispatch object.
    OXTArrayRef m_library_mapping;
public:
	OXTDispatch();
	// virtual functions from OXTObject
	virtual ~OXTDispatch();
	// The stacks and what else it owns
	void deletecontents(void);
    
    virtual const OXTObjectPropertyTable *getpropertytable(void) const { return &kPropertyTable; }
    
    virtual bool visit_self(OXTObjectVisitor *p_visitor);
	
	virtual void timer(OXTNameRef mptr, OXTParameter *params);
	
	// dummy cut function for checking licensing
	virtual Boolean cut(Boolean home);
	virtual Exec_stat handle(Handler_type, OXTNameRef, OXTParameter *params, OXTObject *pass_from);
	// OXTDispatch functions
	const char *getl(const OXTString &s);
	bool getmainstacknames(OXTListRef& r_list);
	Boolean cl(const OXTString &, const OXTString &, Boolean doit);
	void appendstack(OXTStack *sptr);
	void removestack(OXTStack *sptr);
	// Whether one of those was called since the home stack was last told of it
	// (OXTModeQueueEvents, in the development engine)
	bool getmainstackschanged(void) const { return m_mainstacks_changed; }
	void clearmainstackschanged(void) { m_mainstacks_changed = false; }
	void destroystack(OXTStack *sptr, Boolean needremove);
	void clearstacks(void);
	void setstartfolders(void);
	Boolean openstartup(OXTStringRef name, OXTStringRef& r_outpath, IO_handle &r_stream);
	Boolean openenv(OXTStringRef name, OXTStringRef env, OXTStringRef& r_outpath, IO_handle& r_stream, uint4 offset);

	IO_stat readfile(OXTStringRef openpath, OXTStringRef inname, IO_handle &stream, OXTStack *&sptr);
	IO_stat loadfile(OXTStringRef p_name, OXTStack *&sptr);

	// MW-2009-06-25: This method should be used to read stacks used from startup.
	//   Specifically, embedded stacks and ones contained in deployed project info.
	IO_stat readstartupstack(IO_handle stream, OXTStack*& r_stack);
    IO_stat readscriptonlystartupstack(IO_handle stream, uindex_t p_length, OXTStack*& r_stack);
	
	// Load the given external from within the app bundle
	bool loadexternal(OXTStringRef p_external);

	void cleanup(IO_handle stream, OXTStringRef lname, OXTStringRef bname);
	IO_stat savestack(OXTStack *sptr, const OXTStringRef, uint32_t p_version = UINT32_MAX);
	IO_stat startup(void);
	
	// What the window system tells: these are virtual, so that a screen needs the class of the
	// dispatcher and none of its code.

	// The window has another rect: p_rect, if that is known already
	virtual void wreshape(Window w, const OXTRectangle *p_rect = nil);
	void wredraw(Window w, OXTPlatformSurfaceRef surface, OXTGRegionRef region);
	void wiconify(Window w);
	void wuniconify(Window w);
	
	virtual void wclose(Window w);
	virtual void wkfocus(Window w);
	virtual void wkunfocus(Window w);
	virtual Boolean wkdown(Window w, OXTStringRef p_string, KeySym key);
	virtual void wkup(Window w, OXTStringRef p_string, KeySym key);

	virtual void wmfocus(Window w, int2 x, int2 y);
	virtual void wmunfocus(Window w);

	virtual void wmdown(Window w, uint2 which);
	virtual void wmdrag(Window w);
	virtual void wmup(Window w, uint2 which);
	virtual void wdoubledown(Window w, uint2 which);
	virtual void wdoubleup(Window w, uint2 which);

	void wmfocus_stack(OXTStack *stack, int2 x, int2 y);
	void wmdown_stack(OXTStack *stack, uint2 which);
	void wmup_stack(OXTStack *stack, uint2 which);
	
	// This method is invoked when this application is acting as a drag-drop
	// target and the mouse pointer has entered the given window.
	//
	virtual void wmdragenter(Window w);

	// This method is invoked when this application is acting as a drag-drop
	// target and the mouse pointer has moved within the given window to the
	// specified location.
	//
	// The return value is the action that would be performed should a drop
	// occur at this point - DRAG_ACTION_NONE indicates the drop would not
	// be accepted.
	//
	virtual OXTDragAction wmdragmove(Window w, int2 x, int2 y);

	// This method is invoked when this application is acting as a drag-drop
	// target and the mouse pointer has left the given window.
	//
	virtual void wmdragleave(Window w);

	// This method is invoked when this application is acting as a drag-drop
	// target and the operation has terminated over the given window with an
	// indication that a drop should occur (i.e. the operation has not been
	// cancelled and the user has released the mouse pointer).
	//
	// The return value is the action that has been performed.
	//
	virtual OXTDragAction wmdragdrop(Window w);

	// Actually perform a paste - if p_explicit is true, then it means its the
	// result of a script command rather than short-cut.
	bool dopaste(OXTObject*& r_object, bool p_explicit = false);
	void dodrop(bool p_source);

	void kfocusset(Window w);
	virtual void enter(Window w);
    virtual void redraw(Window w, OXTRegionRef dirty_region);
	// Always there, also if the system has no fonts
	OXTFontlist *getfontlist();
	OXTFontStruct *loadfont(OXTNameRef fname, uint2 size, uint2 style, Boolean printer);
    OXTFontStruct *loadfontwithhandle(OXTSysFontHandle, OXTNameRef p_name);
	
	// This method iterates through all stacks and ensures none have a reference
	// to a standard cursor.
	void clearcursors(void);

	// This method installs the given stack as the new home stack
	void changehome(OXTStack *stack);

	// This method executes the given message in the given encoded stack in an isolated
	// environment.
	bool isolatedsend(const char *p_stack_data, uint32_t p_stack_data_length, OXTStringRef p_message, OXTParameter *p_parameters);

    // MW-2014-06-24: [[ TransientStack ]] Transient stacks are a generalization of the tooltip
    //   allowing controls to create popup windows temporarily by deriving from OXTStack and then
    //   adding to OXTdispatch for the time they are in use.
    bool is_transient_stack(OXTStack *stack);
    void add_transient_stack(OXTStack *stack);
    void remove_transient_stack(OXTStack *stack);
    
	
	OXTStack *findstackname(OXTNameRef);
	OXTStack *findstackid(uint4 fid);
	// IM-2014-07-09: [[ Bug 12225 ]] Find the stack by window ID
	OXTStack *findstackwindowid(uintptr_t p_win_id);
	OXTStack *findstackd(Window w);
	
	// IM-2014-07-23: [[ Bug 12930 ]] Replace findchildstack method with iterating method
	bool foreachchildstack(OXTStack *p_stack, OXTStackForEachCallback p_callback, void *p_context);
    
	bool foreachstack(OXTStackForEachCallback p_callback, void *p_context);
	
	OXTObject *getobjid(Chunk_term type, uint4 inid);
	OXTObject *getobjname(Chunk_term type, OXTNameRef);
	OXTStack *gethome();
	Boolean ismainstack(OXTStack *sptr);
	void addmenu(OXTObject *target);
	void removemenu();
	void closemenus();
	OXTObject *getmenu()
	{
		return menu.IsValid() ? menu.Get() : nil;
	}
	void appendpanel(OXTStack *sptr);
	void removepanel(OXTStack *sptr);

	// Recreate the fontlist.
	void flushfonts(void);
	
	OXTStack *getstacks(void)
	{
		return stacks;
	}

	// This method is only present in commercial development engines.
	bool isolatedsend(const char *p_stack_data, uint32_t p_stack_data_length, const char *p_message, OXTParameter *p_parameters);
	
	////////// PROPERTY ACCESSORS

    bool GetColor(OXTExecContext& ctxt, Properties which, bool effective, OXTInterfaceNamedColor& r_color);
    
	void GetDefaultTextFont(OXTExecContext& ctxt, OXTStringRef& r_font);
	void GetDefaultTextSize(OXTExecContext& ctxt, uinteger_t& r_size);
	void GetDefaultTextStyle(OXTExecContext& ctxt, OXTInterfaceTextStyle& r_style);
    void GetDefaultTextAlign(OXTExecContext& ctxt, intenum_t& r_align);
    void GetDefaultTextHeight(OXTExecContext& ctxt, uinteger_t& r_height);
    
    void GetDefaultForePixel(OXTExecContext& ctxt, uinteger_t& r_pixel);
	void GetDefaultBackPixel(OXTExecContext& ctxt, uinteger_t& r_pixel);
	void GetDefaultTopPixel(OXTExecContext& ctxt, uinteger_t& r_pixel);

	void GetDefaultForeColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color);
	void GetDefaultBackColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color);
    
	void GetDefaultPattern(OXTExecContext& ctxt, uinteger_t*& r_pattern);
    
    // AL-2015-02-10: [[ Standalone Inclusions ]] Add functions to fetch relative paths present
    //  in the resource mapping array of OXTdispatcher.
    // (library-load.cpp)
    void addlibrarymapping(OXTStringRef p_mapping);
    bool fetchlibrarymapping(OXTStringRef p_name, OXTStringRef &r_path);
    OXTArrayRef getlibrarymappings(void)
    {
        return m_library_mapping;
    }
    bool haslibrarymapping(OXTStringRef p_name);
    
    virtual bool recomputefonts(OXTFontRef parent_font, bool force);
    
    // Try to read a binary stack from the stream. If the return value is
    // IO_ERROR, a reason is returned in r_result. If the return value is
    // IO_NORMAL, there was no error but the stream did not contain a binary
    // stack
    IO_stat trytoreadbinarystack(OXTStringRef p_openpath,
                                 OXTStringRef p_name,
                                 IO_handle &x_stream,
                                 OXTObject* p_parent, OXTStack* &r_stack,
                                 const char* &r_result);
    
    // Try to read a script-only stack from the stream. If the return value is
    // IO_ERROR, a reason is returned in r_result. If the return value is
    // IO_NORMAL, there was no error but the stream did not contain a
    // script-only stack
    IO_stat trytoreadscriptonlystack(OXTStringRef p_openpath,
                                     IO_handle &x_stream,
                                     OXTObject* p_parent,
                                     OXTStack* &r_stack,
                                     const char* &r_result);
    
    // Read a script-only stack from p_size bytes of the stream. If the
    // return value is IO_ERROR, a reason is returned in r_result. If
    // the return value is IO_NORMAL, there was no error but the stream
    // did not contain a script-only stack
    IO_stat trytoreadscriptonlystackofsize(OXTStringRef p_openpath,
                                           IO_handle &x_stream,
                                           uindex_t p_size,
                                           OXTObject* p_parent,
                                           OXTStack* &r_stack,
                                           const char* &r_result);
    
    // Determine if the stream contains a script-only stack
    bool streamstackisscriptonly(IO_handle stream);
    
    // Integrate a loaded stack into the environemnt, sending reloadStack
    // if required.
    void processstack(OXTStringRef p_openpath, OXTStack* &x_stack);
    
    void resolveparentscripts(void);
private:
	// MW-2012-02-17: [[ LogFonts ]] Actual method which performs a load stack. This
	//   is wrapped by readfile to handle logical font table.
	IO_stat doreadfile(OXTStringRef openpath, OXTStringRef inname, IO_handle &stream, OXTStack *&sptr);
	// MW-2012-02-17: [[ LogFonts ]] Actual method which performs a save stack. This
    //   is wrapped by savestack to handle logical font table.
	IO_stat dosavestack(OXTStack *sptr, const OXTStringRef, uint32_t p_version);
    // MW-2014-09-30: [[ ScriptOnlyStack ]] Save a stack if it is marked as script-only.
    IO_stat dosavescriptonlystack(OXTStack *sptr, const OXTStringRef);
};

////////////////////////////////////////////////////////////////////////////////

// The object that is above all stacks: it has the main stacks that are in memory, and
// passes on what the system tells their windows. All of the engine reads OXTdispatcher.
// Only the functions here say which one it is (currentdispatcher.cpp).
extern OXTDispatch *const& OXTdispatcher;

void OXTDispatcherInitialize(void);
void OXTDispatcherOpen(void);
// (what OXTDispatcherOpen does with the one that it has made)
void OXTDispatcherReplace(OXTDispatch *p_dispatcher);

// (The objects that were deleted go in between: the menus of buttons take themselves out
// of its lists)
void OXTDispatcherClose(void);
void OXTDispatcherDelete(void);

#endif
