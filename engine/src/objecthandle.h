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

#ifndef __OXT_OBJECT_HANDLE__
#define __OXT_OBJECT_HANDLE__

#include "objdefs.h"

#include <type_traits>
#include <utility>

// Forward declaration of OXTObjectCast safe-casting utility function
template <typename T>
inline T* OXTObjectCast(OXTObject*);

// Forward declaration of what an object gets its handles from (object.h)
template <class T>
class OXTMixinObjectHandle;


// Proxy allowing for weak references to OXTObjects
//
// OXT-Beyond: all of it is here, where the compiler can put it in place of a call: the
// engine makes a handle for each reference to an object in a script, and asks one for
// each control that it goes past
class OXTObjectProxyBase
{
public:
    
    // Create a proxy for the given object, which holds a reference to it
    OXTObjectProxyBase(OXTObject* p_object) :
      m_refcount(1),
      m_object(p_object)
    {
    }
    
    // Inform the proxy that the bound object no longer exists
    void Clear()
    {
        if (m_object != nullptr)
        {
            // The object is being deleted so it can no longer be reached
            m_object = nullptr;
            
            // Release the reference the object holds to this proxy
            Release();
        }
    }
    
protected:
    
    uint32_t    m_refcount;
    OXTObject*   m_object;
    
    // The proxy can only be deleted by itself
    ~OXTObjectProxyBase()
    {
        // Shouldn't get deleted if there are references outstanding!
        OXTAssert(m_refcount == 0);
    }
    
    void Retain()
    {
        m_refcount += 1;
    }
    
    void Release()
    {
        // Sanity check to prevent over-releases (which implies a bug in the Handle
        // RAII class) as there shouldn't be another way to get a reference.
        OXTAssert(m_refcount > 0);
        
        --m_refcount;
        
#ifndef __clang_analyzer__
        // (The static analyzer can't know who else has a share, and takes each
        // release for the last. So it isn't shown this.)
        if (m_refcount == 0)
            delete this;
#endif
    }
    
    OXTObject* Get()
    {
        OXTAssert(m_object != nullptr);
        return m_object;
    }
    
    bool ObjectExists() const
    {
        return m_object != nullptr;
    }
};


template <class T = OXTObject>
class OXTObjectProxy : public OXTObjectProxyBase
{
public:
    
    // RAII handle class
    class Handle;
    
private:
    
    T* Get()
    {
        return static_cast<T*>(OXTObjectProxyBase::Get());
    }
};


// Slightly more readable name for handles to OXTObjects
typedef OXTObjectProxy<OXTObject>::Handle OXTObjectHandle;

// Automatic (RAII) class for storage of object handles
template <class T>
class OXTObjectProxy<T>::Handle
{
public:
    
	constexpr Handle() = default;
    
    Handle(OXTObjectProxy* p_proxy)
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
    
    Handle& operator= (OXTObjectProxy* p_proxy)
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
        OXTAssert(!IsBound() || IsValid());
        
        if (!IsBound())
            return nullptr;
        
        return m_proxy->Get();
    }
    T* operator-> () const
    {
        OXTAssert(IsValid());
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
        return OXTObjectCast<U> (Get());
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
    bool operator==(const typename OXTObjectProxy<U>::Handle& other) const
    {
        return m_proxy == other.m_proxy;
    }
    template <class U>
    bool operator!=(const typename OXTObjectProxy<U>::Handle& other) const
    {
        return !(operator==(other));
    }
    
    // Performs a retain on the underlying proxy without an RAII wrapper. This
    // is only provided for the use of the EventQueue and the ExternalV1
    // interface.
    // **DANGEROUS** Will lead to memory leaks if not balanced
    OXTObjectProxy* ExternalRetain()
    {
        OXTAssert(IsBound());
        m_proxy->Retain();
        return m_proxy;
    }
    
    // Performs a release on the underlying proxy without an RAII wrapper. This
    // is only provided for the use of the EventQueue and the ExternalV1
    // interface.
    // **DANGEROUS** Will cause memory corruption if not balanced
    void ExternalRelease()
    {
        OXTAssert(IsBound());
        m_proxy->Release();
    }
    
    // Conversion to handles to compatible types
    // [[ C++11 ]] Currently disabled due to lack of required C++11 support on all platforms
#if NEEDS_CPP_11 && __cplusplus >= 201103L
    template <class U, class = typename std::enable_if<std::is_convertible<T*, U*>::value, void>::type>
    operator typename OXTObjectProxy<U>::Handle () const
    {
        return OXTObjectProxy<U>::Handle(static_cast<OXTObjectProxy<U>*>(m_proxy));
    }
#endif

    /* Swap the contents of two object handles. Allows std::swap() to be
     * used on OXTObjectHandle instances of exactly the same type. */
    void swap(Handle& x_other)
    {
        std::swap(m_proxy, x_other.m_proxy);
    }

    friend void swap(Handle& x_left, Handle& x_right)
    {
	    x_left.swap(x_right);
    }

private:
    
    // The proxy for the object this is a handle to
    OXTObjectProxy*  m_proxy = nullptr;
    
    void Set(OXTObjectProxy* p_proxy)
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
        Set(static_cast<OXTObjectProxy*>(nullptr));
    }
    
    // For OXTObject and derivatives. The object holds its proxy as long as it is there,
    // so that no handle has to be made to ask for it
    void Set(const T* p_object)
    {
        Set(p_object != nullptr ? p_object->OXTMixinObjectHandle<T>::GetProxy() : nullptr);
    }
};

#endif
