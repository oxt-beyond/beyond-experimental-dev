/*                                                                     -*-C++-*-
Copyright (C) 2003-2016 LiveCode Ltd.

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

#ifndef __OXT_FOUNDATION_AUTO__
#define __OXT_FOUNDATION_AUTO__

#ifndef __OXT_FOUNDATION__
#include "foundation.h"
#endif

#include "foundation-span.h"

////////////////////////////////////////////////////////////////////////////////

template<typename T> class OXTAutoValueRefBase;

template<typename T>
T In(const OXTAutoValueRefBase<T>& p_auto)
{
    return p_auto . In();
}

template<typename T>
T& Out(OXTAutoValueRefBase<T>& p_auto)
{
    return p_auto . Out();
}

template<typename T>
T& InOut(OXTAutoValueRefBase<T>& p_auto)
{
    return p_auto . InOut();
}

template<typename T> class OXTAutoValueRefBase
{
public:

    constexpr OXTAutoValueRefBase(void) = default;
    
    inline OXTAutoValueRefBase(const OXTAutoValueRefBase& other) :
      m_value(nil)
    {
        Reset(other.m_value);
    }
    
    OXTAutoValueRefBase(OXTAutoValueRefBase&& other)
        : m_value(other.Take()) {}

    inline OXTAutoValueRefBase(T p_value)
		: m_value(nil)
	{
        if (p_value)
            m_value = OXTValueRetain(p_value);
	}

	inline ~OXTAutoValueRefBase(void)
	{
		OXTValueRelease(m_value);
	}

	inline T operator = (T value)
	{
		OXTAssert(m_value == nil);
		m_value = (T)OXTValueRetain(value);
		return value;
	}

    OXTAutoValueRefBase& operator=(OXTAutoValueRefBase&& other)
    {
        Give(other.Take());
        return *this;
    }

	inline T& operator & (void)
	{
		OXTAssert(m_value == nil);
		return m_value;
	}

	inline T operator * (void) const
	{
		return m_value;
	}

    inline T operator -> (void) const
    {
        OXTAssert(m_value != nullptr);
        return m_value;
    }
    
	bool IsSet() const
	{
		return m_value != nil;
	}

    // (The new value is kept before the old one is let go of, as it may be something that is
    // in the old one and that nothing else holds.)
    void Reset(T value = nil)
    {
        if (value == m_value)
                return;
        
        T t_old = m_value;
        m_value = (value) ? (T)OXTValueRetain(value) : NULL;
        if (t_old)
            OXTValueRelease(t_old);
    }
    
    // The give method places the given value into the container without
    // retaining it - the auto container is considered to now own the value.
    inline void Give(T value)
    {
        if (m_value)
            OXTValueRelease(m_value);
        m_value = value;
    }
    
    // The take method removes the value from the container passing ownership
    // to the caller.
    inline T Take(void)
    {
        T t_value;
        t_value = m_value;
        m_value = nil;
        return t_value;
    }
    
    // The MakeUnique method inters the value-ref so that it uses an existing
    // uniqued value if present.
    inline bool MakeUnique(void)
    {
        if (!OXTValueInterAndRelease(m_value, m_value))
        {
            return false;
        }
        return true;
    }
    
    friend T In<>(const OXTAutoValueRefBase<T>&);
    friend T& Out<>(OXTAutoValueRefBase<T>&);
    friend T& InOut<>(OXTAutoValueRefBase<T>&);
    
protected:
	T m_value = nullptr;
    
    // Return the contents of the auto pointer in a form for an in parameter.
    T In(void) const
    {
        return m_value;
    }
    
    // Return the contents of the auto pointer in a form for an out parameter.
    T& Out(void)
    {
		OXTAssert(m_value == nil);
		return m_value;
    }
    
    // Return the contents of the auto pointer in a form for an inout parameter.
    T& InOut(void)
    {
        return m_value;
    }

private:
    OXTAutoValueRefBase<T>& operator = (OXTAutoValueRefBase<T>& x);
};

template<typename T, bool (*MutableCopyAndRelease)(T, T&), bool (*ImmutableCopyAndRelease)(T, T&)>
class OXTAutoMutableValueRefBase :
  public OXTAutoValueRefBase<T>
{
public:
    constexpr OXTAutoMutableValueRefBase() :
      OXTAutoValueRefBase<T>()
    {
    }
    
    inline explicit OXTAutoMutableValueRefBase(T p_value) :
      OXTAutoValueRefBase<T>(p_value)
    {
    }
    
    OXTAutoMutableValueRefBase(const OXTAutoMutableValueRefBase&) = default;
    
    inline T operator = (T value)
	{
        return OXTAutoValueRefBase<T>::operator =(value);
	}
    
    inline bool MakeMutable(void)
    {
        return MutableCopyAndRelease(OXTAutoValueRefBase<T>::m_value, OXTAutoValueRefBase<T>::m_value);
    }
    
    inline bool MakeImmutable(void)
    {
        return ImmutableCopyAndRelease(OXTAutoValueRefBase<T>::m_value, OXTAutoValueRefBase<T>::m_value);
    }
    
private:
    OXTAutoMutableValueRefBase<T, MutableCopyAndRelease, ImmutableCopyAndRelease>& operator = (OXTAutoMutableValueRefBase<T, MutableCopyAndRelease, ImmutableCopyAndRelease>& x);
};

typedef OXTAutoValueRefBase<OXTValueRef> OXTAutoValueRef;
typedef OXTAutoValueRefBase<OXTNumberRef> OXTAutoNumberRef;
typedef OXTAutoMutableValueRefBase<OXTStringRef, OXTStringMutableCopyAndRelease, OXTStringCopyAndRelease> OXTAutoStringRef;
typedef OXTAutoMutableValueRefBase<OXTArrayRef, OXTArrayMutableCopyAndRelease, OXTArrayCopyAndRelease> OXTAutoArrayRef;
typedef OXTAutoValueRefBase<OXTListRef> OXTAutoListRef;
typedef OXTAutoValueRefBase<OXTBooleanRef> OXTAutoBooleanRef;
typedef OXTAutoMutableValueRefBase<OXTSetRef, OXTSetMutableCopyAndRelease, OXTSetCopyAndRelease> OXTAutoSetRef;
typedef OXTAutoValueRefBase<OXTNameRef> OXTNewAutoNameRef;
typedef OXTAutoMutableValueRefBase<OXTDataRef, OXTDataMutableCopyAndRelease, OXTDataCopyAndRelease> OXTAutoDataRef;
typedef OXTAutoValueRefBase<OXTTypeInfoRef> OXTAutoTypeInfoRef;
typedef OXTAutoMutableValueRefBase<OXTRecordRef, OXTRecordMutableCopyAndRelease, OXTRecordCopyAndRelease> OXTAutoRecordRef;
typedef OXTAutoValueRefBase<OXTErrorRef> OXTAutoErrorRef;
typedef OXTAutoMutableValueRefBase<OXTProperListRef, OXTProperListMutableCopyAndRelease, OXTProperListCopyAndRelease> OXTAutoProperListRef;
typedef OXTAutoValueRefBase<OXTJavaObjectRef> OXTAutoJavaObjectRef;

////////////////////////////////////////////////////////////////////////////////

template<typename T> class OXTAutoValueRefArrayBase
{
public:
	constexpr OXTAutoValueRefArrayBase() = default;
    
	~OXTAutoValueRefArrayBase(void)
	{
		Reset();
	}
    
	//////////
    
	bool New(uindex_t p_size)
	{
		OXTAssert(m_values == nil);
		m_room = 0;
		return OXTMemoryNewArray(p_size, m_values, m_value_count);
	}

	//////////

	void Give(T* p_array, uindex_t p_size)
	{
		OXTAssert(m_values == nil);
		m_values = p_array;
		m_value_count = p_size;
		m_room = 0;
	}

	void Take(T*& r_array, uindex_t& r_count)
	{
		r_array = m_values;
		r_count = m_value_count;

		m_values = nil;
		m_value_count = 0;
		m_room = 0;
	}

	/* Take the contents of the array as an immutable OXTProperList.
	 * The contents of the array will no longer be accessible. */
	bool TakeAsProperList (OXTProperListRef& r_list)
	{
		OXTProperListRef t_list;
		if (!OXTProperListCreateAndRelease ((OXTValueRef *) m_values,
		                                   m_value_count,
		                                   t_list))
			return false;

		m_values = nil;
		m_value_count = 0;
		m_room = 0;

		r_list = t_list;
		return true;
	}

	/* Reset the managed array by releasing all the values in the
	 * array and the underlying array storage. */
	void Reset()
	{
        if (m_values != nil)
        {
            for (uindex_t i = 0; i < m_value_count; i++)
                OXTValueRelease(m_values[i]);
            OXTMemoryDeleteArray(m_values);
        }

        // OXT-Beyond: it can be filled again
        m_values = nil;
        m_value_count = 0;
        m_room = 0;
	}

	//////////

    T* Ptr()
    {
        return m_values;
    }
    
    uindex_t Size()
    {
        return m_value_count;
    }
    
	T*& PtrRef()
	{
		OXTAssert(m_values == nil);
		m_room = 0;
		return m_values;
	}

	uindex_t& CountRef()
	{
		OXTAssert(m_value_count == 0);
		return m_value_count;
	}

	//////////

	bool Resize(uindex_t p_new_size)
	{
		m_room = 0;
		return OXTMemoryResizeArray(p_new_size, m_values, m_value_count);
	}

	// OXT-Beyond: With OXTMemoryExtendArray. "sort lines of" and others add one
	// value after the other, and on Windows most of the time of a long list
	// went into copying it.
	bool Extend(uindex_t p_new_size)
	{
		OXTAssert(p_new_size >= m_value_count);
		return OXTMemoryExtendArray(p_new_size, m_values, m_value_count, m_room);
	}

	void Shrink(uindex_t p_new_size)
	{
		OXTAssert(p_new_size <= m_value_count);
		(void)Resize(p_new_size);
	}

	//////////

	bool Append(OXTAutoValueRefArrayBase<T> &p_array)
	{
		uindex_t t_index = Count();
		if (!Extend(t_index + p_array.Count()))
			return false;

		for (uindex_t i = 0; i < p_array.m_value_count; i++)
			m_values[t_index + i] = OXTValueRetain(p_array.m_values[i]);

		return true;
	}
    
    bool Push(T p_value)
    {
        if (!Extend(m_value_count + 1))
            return false;
        m_values[m_value_count - 1] = OXTValueRetain(p_value);
        return true;
    }

	//////////

	uindex_t Count(void)
	{
		return m_value_count;
	}

	//////////

	T* operator * (void) const
	{
		return m_values;
	}
    
    T& operator [] (const uindex_t p_index)
    {
        OXTAssert(m_values != nil);
        return m_values[p_index];
    }

	OXTSpan<T> Span() const
	{
		return OXTMakeSpan(m_values, m_value_count);
	}
    
private:
	T* m_values = nullptr;
    uindex_t m_value_count = 0;
    // How many values there is room for, or 0 (see OXTMemoryExtendArray)
    uindex_t m_room = 0;
};

typedef OXTAutoValueRefArrayBase<OXTValueRef> OXTAutoValueRefArray;
typedef OXTAutoValueRefArrayBase<OXTNumberRef> OXTAutoNumberRefArray;
typedef OXTAutoValueRefArrayBase<OXTStringRef> OXTAutoStringRefArray;
typedef OXTAutoValueRefArrayBase<OXTDataRef> OXTAutoDataRefArray;
typedef OXTAutoValueRefArrayBase<OXTArrayRef> OXTAutoArrayRefArray;
typedef OXTAutoValueRefArrayBase<OXTListRef> OXTAutoListRefArray;
typedef OXTAutoValueRefArrayBase<OXTBooleanRef> OXTAutoBooleanRefArray;
typedef OXTAutoValueRefArrayBase<OXTSetRef> OXTAutoSetRefArray;
typedef OXTAutoValueRefArrayBase<OXTNameRef> OXTAutoNameRefArray;

////////////////////////////////////////////////////////////////////////////////

class OXTAutoStringRefAsUTF16String
{
public:
    constexpr OXTAutoStringRefAsUTF16String() = default;

	bool Lock(OXTStringRef p_string)
	{
		return OXTStringUnicodeCopy(p_string, &m_string);
	}
	void Unlock()
	{
		m_string.Reset();
	}
	const unichar_t *Ptr() const
	{
		OXTAssert(!OXTStringIsNative(*m_string));
		return OXTStringGetCharPtr(*m_string);
	}
	uindex_t Size() const
	{
		OXTAssert(!OXTStringIsNative(*m_string));
		return OXTStringGetLength(*m_string);
	}
	const unichar_t *operator*() const
	{
		return Ptr();
	}
private:
	OXTAutoStringRef m_string;
};

typedef OXTAutoStringRefAsUTF16String OXTAutoStringRefAsWString;

////////////////////////////////////////////////////////////////////////////////

#if defined(__WINDOWS__)
typedef OXTAutoStringRefAsUTF16String OXTAutoStringRefAsLPCWSTR;

/* Always ensures that its internal string buffer is always owned by
 * the auto class, so that it's safe to pass to Windows API functions
 * that take an LPWSTR rather than an LPCWSTR. */
class OXTAutoStringRefAsLPWSTR
{
public:
	constexpr OXTAutoStringRefAsLPWSTR() = default;

	~OXTAutoStringRefAsLPWSTR()
	{
		Unlock();
	}
	bool Lock(OXTStringRef p_string)
	{
		OXTAssert(nil == m_buffer);
		m_size = OXTStringGetLength(p_string);
		return OXTStringConvertToWString(p_string, m_buffer);
	}
	void Unlock()
	{
		OXTMemoryDeleteArray(m_buffer);
		m_buffer = nil;
	}
	unichar_t *Ptr()
	{
		OXTAssert(nil != m_buffer);
		return m_buffer;
	}
	uindex_t Size() const
	{
		OXTAssert(nil != m_buffer);
		return m_size;
	}
	unichar_t *operator*()
	{
		return Ptr();
	}
private:
	unichar_t *m_buffer = nullptr;
	uindex_t m_size = 0;
};
#endif /* __WINDOWS__ */

////////////////////////////////////////////////////////////////////////////////

class OXTAutoStringRefAsUTF8String
{
public:
	constexpr OXTAutoStringRefAsUTF8String() = default;
    
    ~OXTAutoStringRefAsUTF8String(void)
    {
        Unlock();
    }
    
    bool Lock(OXTStringRef p_string)
    {
        return OXTStringConvertToUTF8(p_string, m_utf8string, m_size);
    }
    
    void Unlock(void)
    {
        OXTMemoryDeleteArray(m_utf8string);
        m_utf8string = nil;
    }
    
    const char *operator * (void) const
    {
        return m_utf8string;
    }
    
    uindex_t Size()
    {
        return m_size;
    }
    
private:
	char *m_utf8string = nullptr;
    uindex_t m_size = 0;
};

////////////////////////////////////////////////////////////////////////////////

#if defined(__MAC__)
#include <CoreFoundation/CoreFoundation.h>
class OXTAutoStringRefAsCFString
{
public:
    constexpr OXTAutoStringRefAsCFString(void) = default;
    
    ~OXTAutoStringRefAsCFString(void)
    {
        Unlock();
    }
    
    bool Lock(OXTStringRef p_string)
    {
        return OXTStringConvertToCFStringRef(p_string, m_cfstring);
    }
    
    void Unlock(void)
    {
        if (m_cfstring != nil)
            CFRelease(m_cfstring);
        m_cfstring = nil;
    }
    
    CFStringRef operator * (void)
    {
        return m_cfstring;
    }
    
private:
    CFStringRef m_cfstring = nullptr;
};

#endif

////////////////////////////////////////////////////////////////////////////////

class OXTAutoStringRefAsPascalString
{
public:
    constexpr OXTAutoStringRefAsPascalString() = default;
    
    ~OXTAutoStringRefAsPascalString(void)
    {
        Unlock();
    }
    
    bool Lock(OXTStringRef p_string)
    {
        // A Pascal-style counted string can only contain a maximum of 255 chars
        // so the string length has to be clamped to that.
        uindex_t t_length = OXTStringGetLength(p_string);
        if (t_length > 255)
            return false;
        
        // Allocate a buffer, adding an extra char for the count byte
        if (!OXTMemoryNewArray(t_length + 1, m_pascal_string))
            return false;
        
        // Copy the string to the buffer, leaving a byte at the beginning for
        // the count.
        OXTStringGetNativeChars(p_string, OXTRangeMake(0, t_length), m_pascal_string+1);
        
        // Write the count byte
        *m_pascal_string = uint8_t(t_length);
        return true;
    }
    
    void Unlock(void)
    {
        OXTMemoryDeleteArray(m_pascal_string);
        m_pascal_string = nil;
    }
    
    const unsigned char* operator * (void) const
    {
        return m_pascal_string;
    }
    
private:
    unsigned char *m_pascal_string = nullptr;
};

////////////////////////////////////////////////////////////////////////////////

class OXTAutoStringRefAsSysString
{
public:
    constexpr OXTAutoStringRefAsSysString() = default;

    ~OXTAutoStringRefAsSysString()
    {
        Unlock();
    }

    bool Lock(OXTStringRef p_string)
    {
        OXTAssert(m_bytes == nil);
        return OXTStringConvertToSysString(p_string, m_bytes, m_byte_count);
    }

    void Unlock()
    {
        if (m_bytes != nil)
        {
            free(m_bytes);
            m_bytes = nil;
            m_byte_count = 0;
        }
    }

    const char *operator * () const
    {
        return Ptr();
    }
    
    const char *Ptr(void) const
    {
        OXTAssert(m_bytes != nil);
        return m_bytes;
    }
    
    size_t Size(void) const
    {
        return m_byte_count;
    }

private:
    char *m_bytes = nullptr;
    size_t m_byte_count = 0;
};

////////////////////////////////////////////////////////////////////////////////

#if 0
#ifdef __WINDOWS__
#include <WTypes.h>
class OXTAutoStringRefAsBSTR
{
public:
    constexpr OXTAutoStringRefAsBSTR() = default;
    
    ~OXTAutoStringRefAsBSTR(void)
    {
        Unlock();
    }
    
    bool Lock(OXTStringRef p_string)
    {
        return OXTStringConvertToBSTR(p_string, m_bstr);
    }
    
    void Unlock(void)
    {
        SysFreeString(m_bstr);        
        m_bstr = nil;
    }
    
    BSTR operator * (void)
    {
        return m_bstr;
    }
    
private:
    BSTR m_bstr = nullptr;
};
#endif // __WINDOWS__
#endif

////////////////////////////////////////////////////////////////////////////////

class OXTAutoStringRefAsNativeChars
{
public:
	constexpr OXTAutoStringRefAsNativeChars() = default;

	bool Lock(OXTStringRef p_string)
	{
		return OXTStringNativeCopy(p_string, &m_string);
	}
	bool Lock(OXTStringRef p_string,
	          const char_t * & r_buffer,
	          uindex_t & r_length)
	{
		if (!Lock(p_string))
			return false;
		r_buffer = OXTStringGetNativeCharPtrAndLength(*m_string,
		                                             r_length);
		return true;
	}
	void Unlock()
	{
		m_string.Reset();
	}
	operator bool () const
	{
		return m_string.IsSet();
	}
	const char_t * operator*() const
	{
		OXTAssert(OXTStringIsNative(*m_string));
		return OXTStringGetNativeCharPtr(*m_string);
	}
	uindex_t Size() const
	{
		OXTAssert(OXTStringIsNative(*m_string));
		uindex_t t_length;
		(void) OXTStringGetNativeCharPtrAndLength(*m_string, t_length);
		return t_length;
	}
	OXTSpan<const char_t> Span() const
	{
		return OXTMakeSpan(operator*(), Size());
	}
private:
	OXTAutoStringRef m_string;
};

////////////////////////////////////////////////////////////////////////////////

class OXTAutoStringRefAsCString : public OXTAutoStringRefAsNativeChars
{
public:
	const char * operator* () const
	{
		return reinterpret_cast<const char *>(OXTAutoStringRefAsNativeChars::operator*());
	}
	OXTSpan<const char> Span() const
	{
		return OXTMakeSpan(operator*(), Size());
	}
};

////////////////////////////////////////////////////////////////////////////////

/* This version of OXTAutoPointer should be used when you need to
 * manage a value created with the "new" operator.  For example:
 *
 *     OXTAutoPointer<int> number;
 *     number = new (nothrow) int;
 */
template<typename T> class OXTAutoPointer
{
public:
    typedef T* pointer;

    constexpr OXTAutoPointer() = default;

    constexpr OXTAutoPointer(decltype(nullptr)) {}

    /* Construct the managed pointer using a specific value. */
    constexpr OXTAutoPointer(pointer p) : m_ptr(p) {}

    /* Construct managed pointer by moving a pointer from another
     * managed pointer of the same type. */
    OXTAutoPointer(OXTAutoPointer&& other) : m_ptr(other.Release()) {}

    ~OXTAutoPointer() { Reset(); }

    /* Destroy the managed pointer, and take ownership of the value
     * provided.  Providing no value results in the managed pointer
     * being cleared after calling Reset(). */
    void Reset(pointer value = nullptr)
    {
        delete m_ptr;
        m_ptr = value;
    }

    /* Relinquish ownership of the managed pointer.  The OXTAutoPointer is
     * null after Release() is called. */
    pointer Release() ATTRIBUTE_UNUSED
    {
        pointer t_result = m_ptr;
        m_ptr = nullptr;
        return t_result;
    }

    /* Test whether the OXTAutoPointer has been set. */
    operator bool() const { return m_ptr != nullptr; }

    /* Return the pointer managed by the OXTAutoPointer, or nullptr if
     * there is no managed pointer. */
    pointer Get() const { return m_ptr; }

    OXTAutoPointer& operator=(OXTAutoPointer&& other)
    {
        Reset(other.Release());
        return *this;
    }

	T*& operator & (void)
	{
		OXTAssert(m_ptr == nil);
		return m_ptr;
	}

	T* operator -> (void)
	{
		OXTAssert(m_ptr != nil);
		return m_ptr;
	}

	T *operator * (void) const
	{
		return m_ptr;
	}

	void Take(T*&r_ptr)
	{
        r_ptr = Release();
	}

private:
	T *m_ptr = nullptr;
};

/* This version of OXTAutoPointer should be used when you need to
 * manage memory from the C heap: what OXTMemoryAllocate, OXTMemoryNew and
 * OXTMemoryNewArray give (malloc), and so the strings libFoundation's
 * converters give (OXTStringConvertToCString, OXTStringConvertToUTF8,
 * OXTStringConvertToSysString, OXTStringConvertToNative, ...), and what a C
 * library call such as _tempnam or realloc gives. It frees with
 * OXTMemoryDeallocate (free). OXTAutoPointer frees with delete, which is
 * undefined for memory from malloc: glibc and the Microsoft runtime let
 * it pass, and AddressSanitizer reports it (alloc-dealloc-mismatch). Its
 * interface is OXTAutoPointer's. For example:
 *
 *     OXTAutoMallocPointer<char> t_cstring;
 *     if (!OXTStringConvertToCString(p_string, &t_cstring))
 *         return false;
 *     puts(*t_cstring);
 */
template<typename T> class OXTAutoMallocPointer
{
public:
    typedef T* pointer;

    constexpr OXTAutoMallocPointer() = default;

    constexpr OXTAutoMallocPointer(decltype(nullptr)) {}

    /* Construct the managed pointer using a specific value. */
    constexpr OXTAutoMallocPointer(pointer p) : m_ptr(p) {}

    /* Construct managed pointer by moving a pointer from another
     * managed pointer of the same type. */
    OXTAutoMallocPointer(OXTAutoMallocPointer&& other) : m_ptr(other.Release()) {}

    ~OXTAutoMallocPointer() { Reset(); }

    /* Free the managed pointer, and take ownership of the value
     * provided.  Providing no value results in the managed pointer
     * being cleared after calling Reset(). */
    void Reset(pointer value = nullptr)
    {
        OXTMemoryDeallocate(m_ptr);
        m_ptr = value;
    }

    /* Relinquish ownership of the managed pointer.  The
     * OXTAutoMallocPointer is null after Release() is called. */
    pointer Release() ATTRIBUTE_UNUSED
    {
        pointer t_result = m_ptr;
        m_ptr = nullptr;
        return t_result;
    }

    /* Test whether the OXTAutoMallocPointer has been set. */
    operator bool() const { return m_ptr != nullptr; }

    /* Return the pointer managed by the OXTAutoMallocPointer, or nullptr if
     * there is no managed pointer. */
    pointer Get() const { return m_ptr; }

    OXTAutoMallocPointer& operator=(OXTAutoMallocPointer&& other)
    {
        Reset(other.Release());
        return *this;
    }

	T*& operator & (void)
	{
		OXTAssert(m_ptr == nil);
		return m_ptr;
	}

	T* operator -> (void)
	{
		OXTAssert(m_ptr != nil);
		return m_ptr;
	}

	T *operator * (void) const
	{
		return m_ptr;
	}

	void Take(T*&r_ptr)
	{
        r_ptr = Release();
	}

private:
	T *m_ptr = nullptr;
};

/* This version of OXTAutoPointer should be used when you need to
 * manage a value created with the "new[]" operator.  For example:
 *
 *     OXTAutoPointer<int[]> numbers;
 *     numbers = new (nothrow) int[25];
 */
template<typename T> class OXTAutoPointer<T[]>
{
public:
    typedef T* pointer;

    constexpr OXTAutoPointer() = default;

    constexpr OXTAutoPointer(decltype(nullptr)) {}

    /* Construct the managed pointer using a specific value. */
    constexpr OXTAutoPointer(pointer p) : m_ptr(p) {}

    /* Construct managed pointer by moving a pointer from another
     * managed pointer of the same type. */
    OXTAutoPointer(OXTAutoPointer&& other) : m_ptr(other.Release()) {}

    ~OXTAutoPointer() { Reset(); }

    /* Destroy the managed pointer, and take ownership of the value
     * provided.  Providing no value results in the managed pointer
     * being cleared after calling Reset(). */
    void Reset(pointer value = nullptr)
    {
        delete[] m_ptr;
        m_ptr = value;
    }

    /* Relinquish ownership of the managed pointer.  The OXTAutoPointer is
     * null after Release() is called. */
    pointer Release() ATTRIBUTE_UNUSED
    {
        pointer t_result = m_ptr;
        m_ptr = nullptr;
        return t_result;
    }

    /* Test whether the OXTAutoPointer has been set. */
    operator bool() const { return m_ptr != nullptr; }

    /* Return the pointer managed by the OXTAutoPointer, or nullptr if
     * there is no managed pointer. */
    pointer Get() const { return m_ptr; }

    OXTAutoPointer& operator=(OXTAutoPointer&& other)
    {
        Reset(other.Release());
        return *this;
    }

	T*& operator & (void)
	{
		OXTAssert(m_ptr == nil);
		return m_ptr;
	}

	T* operator -> (void)
	{
		OXTAssert(m_ptr != nil);
		return m_ptr;
	}

	T* operator * (void) const
	{
		return m_ptr;
	}

	void Take(T* & r_ptr)
	{
        r_ptr = Release();
	}
    
    T& operator [] (size_t x)
    {
        return m_ptr[x];
    }

    const T& operator [] (size_t x) const
    {
        return m_ptr[x];
    }
	
private:
	T *m_ptr = nullptr;
};

template <typename T, void (Deleter)(T*)>
class OXTAutoCustomPointer
{
public:
 
    typedef T* pointer;
    
    constexpr OXTAutoCustomPointer() = default;
    
    constexpr OXTAutoCustomPointer(T*&& take) : m_ptr(take) {}
    
	~OXTAutoCustomPointer()
	{
		Deleter(m_ptr);
	}
	
	OXTAutoCustomPointer& operator= (T*&& value)
	{
		Deleter(m_ptr);
		m_ptr = value;
		return *this;
	}
	
	T*& operator& ()
	{
		OXTAssert(m_ptr == nil);
		return m_ptr;
	}
	
	T* operator* () const
	{
		return m_ptr;
	}

    T* operator -> (void)
    {
        OXTAssert(m_ptr != nullptr);
        return m_ptr;
    }

    operator bool () const
    {
        return m_ptr != nil;
    }
	
	void ReleaseTo(T*& r_ptr)
	{
		r_ptr = m_ptr;
		m_ptr = nil;
	}
	
	T* Release()
	{
		T* t_ptr = m_ptr;
		m_ptr = nil;
		return t_ptr;
	}
	
private:
    
	T* m_ptr = nullptr;
};

////////////////////////////////////////////////////////////////////////////////

template<typename T> class OXTAutoBlock
{
public:
	OXTAutoBlock(void)
	{
		m_ptr = nil;
	}

	~OXTAutoBlock(void)
	{
		OXTMemoryDeallocate(m_ptr);
	}

	bool Allocate(size_t p_size)
	{
		OXTAssert(m_ptr == nil);
		return OXTMemoryAllocate(p_size, m_ptr);
	}

	bool Reallocate(size_t p_new_size)
	{
		return OXTMemoryReallocate(p_new_size, m_ptr, m_ptr);
	}

	void Deallocate(void)
	{
		OXTMemoryDeallocate(m_ptr);
		m_ptr = nil;
	}

	T *operator * (void)
	{
		return m_ptr;
	}

private:
	T *m_ptr;
};

////////////////////////////////////////////////////////////////////////////////

template<typename T> class OXTAutoArray
{
public:
    constexpr OXTAutoArray() = default;

	~OXTAutoArray(void)
	{
		OXTMemoryDeleteArray(m_ptr);
	}

	//////////

	T* Ptr()
	{
		return m_ptr;
	}

	uindex_t Size() const
	{
		return m_size;
	}

	//////////

	bool New(uindex_t p_size)
	{
		OXTAssert(m_ptr == nil);
		m_room = 0;
		return OXTMemoryNewArray(p_size, m_ptr, m_size);
	}

	void Delete(void)
	{
		OXTMemoryDeleteArray(m_ptr);
		m_ptr = nil;
		m_size = 0;
		m_room = 0;
	}

	//////////

	bool Resize(uindex_t p_new_size)
	{
		m_room = 0;
		return OXTMemoryResizeArray(p_new_size, m_ptr, m_size);
	}

	// OXT-Beyond: With OXTMemoryExtendArray (see OXTAutoValueRefArrayBase).
	bool Extend(uindex_t p_new_size)
	{
		OXTAssert(p_new_size >= m_size);
		return OXTMemoryExtendArray(p_new_size, m_ptr, m_size, m_room);
	}

	void Shrink(uindex_t p_new_size)
	{
		OXTAssert(p_new_size <= m_size);
		(void)Resize(p_new_size);
	}

	//////////

	bool Push(T p_value)
	{
		if (!Extend(m_size + 1))
			return false;
		m_ptr[m_size - 1] = p_value;
		return true;
	}
	
	bool Pop(T &r_value)
	{
		if (m_size == 0)
			return false;
		
		// OXT-Beyond: its place stays, empty, for the next one.
		m_size -= 1;
		r_value = m_ptr[m_size];
		OXTMemoryClear(&m_ptr[m_size], sizeof(T));
		return true;
	}

	//////////

	T*& PtrRef()
	{
		OXTAssert(m_ptr == nil);
		m_room = 0;
		return m_ptr;
	}

	uindex_t& SizeRef()
	{
		OXTAssert(m_size == 0);
		return m_size;
	}

	//////////

	void Take(T*& r_array, uindex_t& r_count)
	{
		r_array = m_ptr;
		r_count = m_size;

		m_ptr = nil;
		m_size = 0;
		m_room = 0;
	}

	//////////

	T& operator [] (uindex_t p_index)
	{
		return m_ptr[p_index];
	}
    
    const T& operator [] (uindex_t p_index) const
    {
        return m_ptr[p_index];
    }

private:
	T *m_ptr = nullptr;
	uindex_t m_size = 0;
	// How many elements there is room for, or 0 (see OXTMemoryExtendArray)
	uindex_t m_room = 0;
};

/* Use the OXTAutoArrayZeroedNonPod class when T has a destructor which will
 * only delete non-null members. */
template<typename T> class OXTAutoArrayZeroedNonPod
{
public:
    constexpr OXTAutoArrayZeroedNonPod() = default;
    
    ~OXTAutoArrayZeroedNonPod(void)
    {
        DestroyFrom(0);
        OXTMemoryDeleteArray(m_ptr);
    }
    
    //////////
    
    T* Ptr()
    {
        return m_ptr;
    }
    
    uindex_t Size() const
    {
        return m_size;
    }
    
    //////////
    
    bool New(uindex_t p_size)
    {
        OXTAssert(m_ptr == nil);
        return OXTMemoryNewArray(p_size, m_ptr, m_size);
    }
    
    void Delete(void)
    {
        DestroyFrom(0);
        OXTMemoryDeleteArray(m_ptr);
        m_ptr = nil;
        m_size = 0;
    }
    
    //////////
    
    bool Resize(uindex_t p_new_size)
    {
        DestroyFrom(p_new_size);
        return OXTMemoryResizeArray(p_new_size, m_ptr, m_size);
    }
    
    bool Extend(uindex_t p_new_size)
    {
        OXTAssert(p_new_size >= m_size);
        return Resize(p_new_size);
    }
    
    void Shrink(uindex_t p_new_size)
    {
        OXTAssert(p_new_size <= m_size);
        Resize(p_new_size);
    }
    
    //////////
    
    bool Push(T p_value)
    {
        if (!Extend(m_size + 1))
            return false;
        m_ptr[m_size - 1] = p_value;
        return true;
    }
    
    //////////
    
    T*& PtrRef()
    {
        OXTAssert(m_ptr == nil);
        return m_ptr;
    }
    
    uindex_t& SizeRef()
    {
        OXTAssert(m_size == 0);
        return m_size;
    }
    
    //////////
    
    void Take(T*& r_array, uindex_t& r_count)
    {
        r_array = m_ptr;
        r_count = m_size;
        
        m_ptr = nil;
        m_size = 0;
    }
    
    //////////
    
    T& operator [] (uindex_t p_index)
    {
        return m_ptr[p_index];
    }
    
    const T& operator [] (uindex_t p_index) const
    {
        return m_ptr[p_index];
    }
    
private:
    void DestroyFrom(uindex_t p_index)
    {
        for (uindex_t i = p_index; i < m_size; i++)
            m_ptr[i].~T();
    }
    
    T *m_ptr = nullptr;
    uindex_t m_size = 0;
};

// Version of OXTAutoArray that applies the provided deallocator to each element of the array when freed
template <typename T, void (*FREE)(T)> class OXTAutoCustomPointerArray
{
public:
    constexpr OXTAutoCustomPointerArray() = default;
	
	~OXTAutoCustomPointerArray(void)
	{
		FreeElements(OXTRangeMake(0, m_size));
		
		OXTMemoryDeleteArray(m_ptr);
	}
	
	//////////
	
	T* Ptr()
	{
		return m_ptr;
	}
	
	uindex_t Size() const
	{
		return m_size;
	}
	
	//////////
	
	bool New(uindex_t p_size)
	{
		OXTAssert(m_ptr == nil);
		return OXTMemoryNewArray(p_size, m_ptr, m_size);
	}
	
	void Delete(void)
	{
		FreeElements(OXTRangeMake(0, m_size));
		
		OXTMemoryDeleteArray(m_ptr);
		m_ptr = nil;
		m_size = 0;
	}
	
	//////////
	
	bool Resize(uindex_t p_new_size)
	{
		if (p_new_size < m_size)
			FreeElements(OXTRangeMakeMinMax(p_new_size, m_size));
		
		return OXTMemoryResizeArray(p_new_size, m_ptr, m_size);
	}
	
	bool Extend(uindex_t p_new_size)
	{
		OXTAssert(p_new_size >= m_size);
		return Resize(p_new_size);
	}
	
	void Shrink(uindex_t p_new_size)
	{
		OXTAssert(p_new_size <= m_size);
		(void)Resize(p_new_size);
	}
	
	//////////
	
	bool Push(T p_value)
	{
		if (!Extend(m_size + 1))
			return false;
		m_ptr[m_size - 1] = p_value;
		return true;
	}
	
	//////////
	
	T*& PtrRef()
	{
		OXTAssert(m_ptr == nil);
		return m_ptr;
	}
	
	uindex_t& SizeRef()
	{
		OXTAssert(m_size == 0);
		return m_size;
	}
	
	//////////
	
	void Take(T*& r_array, uindex_t& r_count)
	{
		r_array = m_ptr;
		r_count = m_size;
		
		m_ptr = nil;
		m_size = 0;
	}
	
	//////////
	
	T& operator [] (uindex_t p_index)
	{
		return m_ptr[p_index];
	}
	
	const T& operator [] (uindex_t p_index) const
	{
		return m_ptr[p_index];
	}
	
private:
    T *m_ptr = nullptr;
    uindex_t m_size = 0;
	
	void FreeElements(const OXTRange &p_elements)
	{
		if (m_ptr == nil)
			return;
		
		uindex_t t_end;
		t_end = (uindex_t)OXTMin(m_size, p_elements.offset + p_elements.length);
		
		for (uindex_t i = p_elements.offset; i < t_end; i++)
		{
			if (m_ptr[i] != nil)
			{
				FREE(m_ptr[i]);
				m_ptr[i] = nil;
			}
		}
	}
};

////////////////////////////////////////////////////////////////////////////////

template <typename T, OXTStringEncoding ENCODING> class OXTAutoCharArray
{
public:
    constexpr OXTAutoCharArray() = default;

	~OXTAutoCharArray(void)
	{
		if (m_chars != nil)
			OXTMemoryDeleteArray(m_chars);
	}

	//////////

	T *Chars(void) const
	{
		return m_chars;
	}

	uindex_t CharCount(void) const
	{
		return m_char_count;
	}

	//////////
	
	void Give(T *p_chars, uindex_t p_char_count)
	{
		OXTAssert(m_chars == nil);
		m_chars = p_chars;
		m_char_count = p_char_count;
	}
	
	//////////

	bool New(uindex_t p_size)
	{
		OXTAssert(m_chars == nil);
		return OXTMemoryNewArray(p_size, m_chars, m_char_count);
	}

	void Delete(void)
	{
		OXTMemoryDeleteArray(m_chars);
		m_chars = nil;
		m_char_count = 0;
	}

	//////////

	bool Resize(uindex_t p_new_size)
	{
		return OXTMemoryResizeArray(p_new_size, m_chars, m_char_count);
	}

	bool Extend(uindex_t p_new_size)
	{
		OXTAssert(p_new_size >= m_char_count);
		return Resize(p_new_size);
	}

	void Shrink(uindex_t p_new_size)
	{
		OXTAssert(p_new_size <= m_char_count);
		(void)Resize(p_new_size);
	}

	//////////

	bool CreateString(OXTStringRef& r_string)
	{
		return OXTStringCreateWithBytes(m_chars, m_char_count * sizeof(T), ENCODING, false, r_string);
	}

	bool CreateStringAndRelease(OXTStringRef& r_string)
	{
		if (OXTStringCreateWithBytes(m_chars, m_char_count * sizeof(T), ENCODING, false, r_string))
		{
            OXTMemoryDeleteArray(m_chars);
			m_chars = nil;
			m_char_count = 0;
			return true;
		}
		return false;
	}

private:
	T *m_chars = nullptr;
	uindex_t m_char_count = 0;
};

typedef OXTAutoCharArray<char_t, kOXTStringEncodingNative> OXTAutoNativeCharArray;
typedef OXTAutoCharArray<char_t, kOXTStringEncodingUTF8> OXTAutoUTF8CharArray;

//////////

class OXTAutoByteArray
{
public:
    constexpr OXTAutoByteArray() = default;
	
	~OXTAutoByteArray(void)
	{
		OXTMemoryDeleteArray(m_bytes);
	}
	
	//////////
	
	byte_t *Bytes(void) const
	{
		return m_bytes;
	}
	
	uindex_t ByteCount(void) const
	{
		return m_byte_count;
	}
	
	//////////
	
	void Give(byte_t *p_bytes, uindex_t p_byte_count)
	{
		OXTAssert(m_bytes == nil);
		m_bytes = p_bytes;
		m_byte_count = p_byte_count;
	}
	
	//////////
	
	bool New(uindex_t p_size)
	{
		OXTAssert(m_bytes == nil);
		return OXTMemoryNewArray(p_size, m_bytes, m_byte_count);
	}
	
	void Delete(void)
	{
		OXTMemoryDeleteArray(m_bytes);
		m_bytes = nil;
		m_byte_count = 0;
	}
	
	//////////
	
	bool Resize(uindex_t p_new_size)
	{
		return OXTMemoryResizeArray(p_new_size, m_bytes, m_byte_count);
	}
	
	bool Extend(uindex_t p_new_size)
	{
		OXTAssert(p_new_size >= m_byte_count);
		return Resize(p_new_size);
	}
	
	void Shrink(uindex_t p_new_size)
	{
		OXTAssert(p_new_size <= m_byte_count);
		(void)Resize(p_new_size);
	}
	
	//////////
	
	bool CreateData(OXTDataRef& r_data)
	{
		return OXTDataCreateWithBytes(m_bytes, m_byte_count, r_data);
	}
	
	bool CreateDataAndRelease(OXTDataRef& r_data)
	{
		if (OXTDataCreateWithBytesAndRelease(m_bytes, m_byte_count, r_data))
		{
			m_bytes = nil;
			m_byte_count = 0;
			return true;
		}
		return false;
	}
	
private:
	char_t *m_bytes = nullptr;
	uindex_t m_byte_count = 0;
};

////////////////////////////////////////////////////////////////////////////////

#endif
