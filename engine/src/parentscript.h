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

#ifndef __MC_PARENT_SCRIPT__
#define __MC_PARENT_SCRIPT__

// The MCParentScriptUse object represents the use of a given parent script by
// a control. The control using the parent script is called the referrer, and
// the control containing the parent script, the parent.
//
// The use objects form a doubly-linked list, anchored in the associated parent
// script object. This allows, for example, preservation of variables to act
// correctly when the parent script is recompiled.
//
// The use chain will also be useful for IDE level operations such as
// reassociating control's linked to one parentScript to another.
//
class MCParentScriptUse
{
public:
	// Release the reference to the parent script, this will have the side-
	// effect of deleting the underlying parent script object if there are no
	// other references. (A use that is locked is deleted when it is unlocked)
	void Release(void);

	// OXT-Beyond: While a message is on its way through this use, it stays. A
	// handler can give the object another behavior, and a behavior is lost when
	// its stack gets another name; the handler that runs goes on with its variables
	// all the same, and the message can be passed on. (The engine crashed)
	void Lock(void)
	{
		m_lock_count += 1;
	}
	void Unlock(void)
	{
		m_lock_count -= 1;
		if (m_lock_count == 0 && (m_left_locals != NULL || m_is_released))
			LetGo();
	}

	// Clone the use of the parent script - this is used when a control is
	// duplicated.
	MCParentScriptUse *Clone(MCObject *p_new_referrer);

	// Construct the super-use chain for this use - this makes a chain of
	// parentScript uses, based on the values of the chain of parentScript
	// properties. If there is not enough memory to complete the operation
	// it returns false and the object is unchanged.
	bool Inherit(void);

	// MW-2013-05-30: [[ InheritedPscripts ]] Return the super-use (if any).
	MCParentScriptUse *GetSuper(void) const { return m_super_use; }

	// Return the parent script
	MCParentScript *GetParent(void) const { return m_parent; }

	// Get the referring control this use refers to
	MCObject *GetReferrer(void) const;

	// Ensure variables are allocated and return the variable at the given index.
	// OXT-Beyond: p_object is the object whose script runs. That is the parent
	// script's, or was when the handler began
	MCVariable *GetVariable(MCObject *p_object, uint32_t i)
	{
		if (m_locals.object == p_object)
			return m_locals.variables[i];
		return EnsureVariables(p_object)[i];
	}

	// Clear all the existing variables.
	void ClearVars(void);

	// Clear them because the parent script has another object now, or none. The
	// handlers that run keep them
	void LeaveVars(void);

	// Remap all the existing variables. The new ones are named as those of
	// the list p_new_vars are.
	void PreserveVars(uint32_t *p_map, MCVariable *p_new_vars, MCValueRef *p_new_var_inits, uint32_t p_new_var_count);

private:
	MCParentScriptUse(MCParentScript *p_parent, MCObject *p_referrer);
	~MCParentScriptUse(void);

	// Chain links for list of all uses for the associated parent script object.
	MCParentScriptUse *m_next_use;
	MCParentScriptUse *m_previous_use;

	// MW-2009-01-28: [[ Inherited parentScripts ]]
	// The parentScript's super-parentScript.
	MCParentScriptUse *m_super_use;

	// The associated parent script object.
	MCParentScript *m_parent;

	// The object using the parent script.
	MCObject *m_referrer;

	// The list and count of script locals for this reference. (There is no object
	// while there is no list)
	struct Locals
	{
		MCObject *object;
		MCVariable **variables;
		uint32_t count;
		Locals *next;

		void Create(MCObject *object);
		void Clear(void);
	};
	Locals m_locals;

	// OXT-Beyond: Those of the handlers that run, if their object is not the parent
	// script's any more
	Locals *m_left_locals;

	MCVariable **EnsureVariables(MCObject *p_object);

	// How many messages are on their way through it, and whether the object still has it
	uint32_t m_lock_count;
	bool m_is_released;

	// Delete what stayed for the messages only, now that there is none
	void LetGo(void);

	friend class MCParentScript;
};

// The MCParentScript object represents a parent script that is currently being
// used by some control in the environment. Parent script objects are singletons
// keyed to a triple (id, stack, mainstack) corresponding to a unique control in
// the environment. A hash-table is used to maintain this mapping.
//
// A parent script object contains a weak-reference to the control whose script
// is to be used. This reference is broken when one of the following occurs:
//   1) The resolved control is deleted
//   2) The resolved control's id changes
//   3) The name of the resolved control's stack changes
//   4) The name of the resolved control's main stack changes.
//
// A parent script object resolves to a control by searching for the control
// matching its unique triple. This occurs at one of two points:
//   1) When a control has its parentScript property set.
//   2) Immediately after a stackfile has been loaded, when all controls are
//      iterated through to attempt to resolve references.
//
// Removing of the resolved control pointer is handled by setting of boolean
// flags on the resolved control, its stack and mainstack. This way the table
// only has to be searched when necessary as opposed to after every deletion,
// id change or name change operation.
//
class MCParentScript
{
public:
	// Acquire a new reference to a parent script object. This will look to see
	// if one exists and if not, will create one.
	static MCParentScriptUse *Acquire(MCObject *p_referrer, uint32_t p_id, MCNameRef p_stack);
	
	// Flush the reference to the given object since it is no longer valid.
	static void FlushObject(MCObject *p_object);

	// Flush all references to objects on the given stack since its name has
	// changed or ownership has changed.
	static void FlushStack(MCStack *p_stack);

	// Remap all the existing variables for each use using the given map.
	static void PreserveVars(MCObject *p_object, uint32_t *p_map, MCVariable *p_new_vars, MCValueRef *p_new_var_inits, uint32_t p_new_var_count);

	// Clear all the existing variables for each use.
	static void ClearVars(MCObject *p_object);

	// Cleanup the parentscript stuff (called on exit)
	static void Cleanup(void);

	// Assign the given control as the parent-scripts object. OXT-Beyond: if that has
	// itself this parent script as its behavior, or over others, nothing is assigned
	// and it returns false. (Behaviors in a circle crashed the engine)
	bool Resolve(MCObject *p_object);

	// Mark the parent script is unresolvable (for now). The block is lifted
	// if 'Resolve' is later called as a result of setting the parentScript
	// of an object.
	void Block(void);

	// Remove the reference and delete any per use vars
	void Flush(void);

	// Release the given use. If the parent script has no other use's it will
	// be deleted.
	void Detach(MCParentScriptUse *p_use);

	// Attach the given use to this parent script - this is used when a use is
	// cloned or when a parent script object is acquired.
	void Attach(MCParentScriptUse *p_use);
	
	// MW-2013-05-30: [[ InheritedPscripts ]] Rework the super-use chains of each use
	// of the given object.
	static bool Reinherit(MCObject *p_object);

	// Make a list of the long ids of what uses the given object.
	static bool CopyUses(MCObject *p_object, MCArrayRef& r_uses);

	// Return the id of the parent script's control
	uint32_t GetObjectId(void) const;

	// Return stack of the parent script's control
	MCNameRef GetObjectStack(void) const;

	// Return the resolved object reference (will be NULL if the reference
	// is unresolved).
	MCObject *GetObject(void) const { return m_object; }

	// Return whether the parent script is blocked from resolution.
	bool IsBlocked(void) const;

private:
	MCParentScript(void);
	~MCParentScript(void);

	// OXT-Beyond: Call the given function with each parent script that is resolved to
	// the given object, until it returns false. There is more than one when the object
	// got another id: what had it as its behavior before keeps it with the old id until
	// the stack is opened again. (The engine crashed, since it minded only one of them)
	template<typename T> static bool ForEach(MCObject *p_object, T p_call);

	// Remove this parent script from the table.
	void Remove(void);

	////////

	// Chain link for hash-table
	MCParentScript *m_chain;

	// Hash value of the (id, stack, mainstack) triple.
	uint32_t m_hash;

	// Id of control whose script is to be used
	uint32_t m_object_id;
	MCNameRef m_object_stack;

	// Currently resolved control, if this is NULL it means that the script
	// hasn't been resolved yet.
	MCObject *m_object;

	// If this flag is true, it means that resolution has failed in the
	// past and should not be attempted again indirectly.
	bool m_blocked;

	// Doubly-linked list of all uses parent script
	MCParentScriptUse *m_first_use;
	MCParentScriptUse *m_last_use;

	////////

	// Compute the hash value of the given triple
	static uint32_t Hash(uint32_t p_id, MCNameRef p_stack);

	// Grow the hash-table by doubling its size.
	static void Grow(void);

	// Shrink the hash-table by halving its size.
	static void Shrink(void);

	// Relocate entries in the hash table after a resize.
	static void Relocate(uint32_t p_start, uint32_t p_finish, uint32_t p_new_capacity);

	// Static variables for parent script hash-table
	static MCParentScript **s_table;
	static uint32_t s_table_occupancy;
	static uint32_t s_table_capacity;
};

// OXT-Beyond: The way of a message through the behavior of an object, the behavior of
// that behavior, and so on. It stays as it was when the message came to each. (Every
// message to an object goes this way, so all of it is here)
class MCParentScriptPath
{
public:
	explicit MCParentScriptPath(MCParentScriptUse *p_first)
	{
		Enter(p_first);
	}

	~MCParentScriptPath(void)
	{
		if (m_use != NULL)
			m_use -> Unlock();
	}

	// Where the message is, and whose script that has; no object at the end
	MCParentScriptUse *GetUse(void) const { return m_use; }
	MCObject *GetObject(void) const { return m_object; }

	// Go on to the behavior of the behavior
	void Next(void)
	{
		// (The next one can go with this one)
		MCParentScriptUse *t_done;
		t_done = m_use;
		Enter(t_done -> GetSuper());
		t_done -> Unlock();
	}

private:
	MCParentScriptPath(const MCParentScriptPath&);
	MCParentScriptPath& operator = (const MCParentScriptPath&);

	void Enter(MCParentScriptUse *p_use)
	{
		m_use = p_use;
		if (m_use != NULL)
		{
			m_use -> Lock();
			m_object = m_use -> GetParent() -> GetObject();
		}
		else
			m_object = NULL;
	}

	MCParentScriptUse *m_use;
	MCObject *m_object;
};

#endif
