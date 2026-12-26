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

// A way to remember an object that a script may delete meanwhile: its handle tells
// whether it is still there. What only remembers objects needs no more than this, and
// not what an object is and does (object.h).

#ifndef __MC_OBJECT_HANDLE__
#define __MC_OBJECT_HANDLE__

#include "objdefs.h"

#include <utility>

// Forward declaration of MCObjectCast safe-casting utility function
template <typename T>
inline T* MCObjectCast(MCObject*);


// Proxy allowing for weak references to MCObjects
class MCObjectProxyBase
{
public:
    
    // Create a proxy for the given object
    MCObjectProxyBase(MCObject* p_proxy_form);
    
    // Inform the proxy that the bound object no longer exists
    void Clear();
    
protected:
    
    uint32_t    m_refcount;
    MCObject*   m_object;
    
    // The proxy can only be deleted by itself
    ~MCObjectProxyBase();
    
    void Retain();
    void Release();
    
    MCObject* Get();
    
    bool ObjectExists() const;
};


template <class T = MCObject>
class MCObjectProxy : public MCObjectProxyBase
{
public:
    
    // RAII handle class
    class Handle;
    
private:
    
    T* Get()
    {
        return static_cast<T*>(MCObjectProxyBase::Get());
    }
};


// Slightly more readable name for handles to MCObjects
typedef MCObjectProxy<MCObject>::Handle MCObjectHandle;

// Automatic (RAII) class for storage of object handles
template <class T>
class MCObjectProxy<T>::Handle
{
public:
    
	constexpr Handle() = default;
    
    Handle(MCObjectProxy* p_proxy)
    {
        Set(p_proxy);
    }
    
    explicit Handle(const T* p_object)
    {
        Set(p_object);
    }
    
    Handle(const Handle& p_handle)
    {
        Set(p_handle.m_proxy);
    }
    
    Handle(Handle&& p_handle)
    {
        std::swap(m_proxy, p_handle.m_proxy);
    }

    constexpr Handle(decltype(nullptr)) {}
    
    Handle& operator= (MCObjectProxy* p_proxy)
    {
        Set(p_proxy);
        return *this;
    }
    
    Handle& operator= (T* p_object)
    {
        Set(p_object);
        return *this;
    }
    
    Handle& operator= (const Handle& p_handle)
    {
        Set(p_handle.m_proxy);
        return *this;
    }
    
    Handle& operator=(Handle&& p_handle)
    {
        Set(nullptr);
        std::swap(m_proxy, p_handle.m_proxy);
        return *this;
    }

    Handle& operator= (decltype(nullptr))
    {
        Set(nullptr);
        return *this;
    }
    
    ~Handle()
    {
        if (m_proxy != nil)
            m_proxy->Release();
    }
    
    // Returns true if this handle refers to an object (even if that object has
    // since been deleted)
    bool IsBound() const
    {
        return m_proxy != NULL;
    }
    
    // Returns true if this handle refers to a valid object
    bool IsValid() const
    {
        return m_proxy != NULL && m_proxy->ObjectExists();
    }
    operator bool() const
    {
        return IsValid();
    }
    
    // Pointer-like access
    T* Get() const
    {
        MCAssert(!IsBound() || IsValid());
        
        if (!IsBound())
            return nullptr;
        
        return m_proxy->Get();
    }
    T* operator-> () const
    {
        MCAssert(IsValid());
        return m_proxy->Get();
    }
    operator T* () const
    {
        return Get();
    }
    
    // Unsafe get (the returned pointer is *not* safe to dereference!)
    void* UnsafeGet() const
    {
        if (m_proxy != nullptr)
            return m_proxy->m_object;
        return nullptr;
    }
    
    bool IsBoundTo(const T* ptr) const
    {
        return IsBound() && m_proxy->m_object == ptr;
    }
    
    // Checked fetch as the given type
    template <typename U>
    U* GetAs() const
    {
        return MCObjectCast<U> (Get());
    }
    
    // Two Handles are the same if they use the same proxy
    bool operator==(const Handle& other) const
    {
        return m_proxy == other.m_proxy;
    }
    bool operator!=(const Handle& other) const
    {
        return !(operator==(other));
    }
    
    template <class U>
    bool operator==(const typename MCObjectProxy<U>::Handle& other) const
    {
        return m_proxy == other.m_proxy;
    }
    template <class U>
    bool operator!=(const typename MCObjectProxy<U>::Handle& other) const
    {
        return !(operator==(other));
    }
    
    // Performs a retain on the underlying proxy without an RAII wrapper. This
    // is only provided for the use of the EventQueue and the ExternalV1
    // interface.
    // **DANGEROUS** Will lead to memory leaks if not balanced
    MCObjectProxy* ExternalRetain()
    {
        MCAssert(IsBound());
        m_proxy->Retain();
        return m_proxy;
    }
    
    // Performs a release on the underlying proxy without an RAII wrapper. This
    // is only provided for the use of the EventQueue and the ExternalV1
    // interface.
    // **DANGEROUS** Will cause memory corruption if not balanced
    void ExternalRelease()
    {
        MCAssert(IsBound());
        m_proxy->Release();
    }
    
    // Conversion to handles to compatible types
    // [[ C++11 ]] Currently disabled due to lack of required C++11 support on all platforms
#if NEEDS_CPP_11 && __cplusplus >= 201103L
    template <class U, class = typename std::enable_if<std::is_convertible<T*, U*>::value, void>::type>
    operator typename MCObjectProxy<U>::Handle () const
    {
        return MCObjectProxy<U>::Handle(static_cast<MCObjectProxy<U>*>(m_proxy));
    }
#endif

    /* Swap the contents of two object handles. Allows std::swap() to be
     * used on MCObjectHandle instances of exactly the same type. */
    void swap(Handle& x_other)
    {
        using std::swap;
        swap(m_proxy, x_other.m_proxy);
    }

    friend void swap(Handle& x_left, Handle& x_right)
    {
	    x_left.swap(x_right);
    }

private:
    
    // The proxy for the object this is a handle to
    MCObjectProxy*  m_proxy = nullptr;
    
    void Set(MCObjectProxy* p_proxy)
    {
        if (m_proxy != p_proxy)
        {
            if (m_proxy != nil)
                m_proxy->Release();
            m_proxy = p_proxy;
            if (m_proxy != nil)
                m_proxy->Retain();
        }
    }
    
    void Set(decltype(nullptr))
    {
        Set(static_cast<MCObjectProxy*>(nullptr));
    }
    
    // For MCObject and derivatives
    template <class U>
    void Set(const U* p_object)
    {
        Set(p_object != nullptr ? (p_object->GetHandle().m_proxy) : nullptr);
    }
};

#endif
