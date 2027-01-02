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

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "card.h"
#include "group.h"
#include "stack.h"
#include "foundation.h"

////////////////////////////////////////////////////////////////////////////////

class OXTStackIdCache
{
public:
	OXTStackIdCache(void);
	~OXTStackIdCache(void);
	
	void CacheObject(OXTObjectHandle object);
	void UncacheObject(OXTObjectHandle object);
	OXTObjectHandle FindObject(uint32_t id);
	
	bool RehashBuckets(index_t p_new_count_delta);

private:
	static hash_t HashId(uint32_t id);

	uindex_t FindBucket(uint32_t id, hash_t hash, bool p_only_if_exists = false);
	uindex_t FindBucketAfterRehash(uint32_t id, hash_t hash);
	
    inline uindex_t FindBucketIfExists(uint32_t id, hash_t hash)
    {
        return FindBucket(id, hash, true);
    }
    
	uindex_t m_capacity_idx;
	uindex_t m_count;
	uintptr_t *m_buckets;
};

// Prime numbers. Values above 100 have been adjusted up so that the
// malloced block size will be just below a multiple of 512; values
// above 1200 have been adjusted up to just below a multiple of 4096.
 const uindex_t __kOXTValueHashTableSizes[] = {
    0, 3, 7, 13, 23, 41, 71, 127, 191, 251, 383, 631, 1087, 1723,
    2803, 4523, 7351, 11959, 19447, 31231, 50683, 81919, 132607,
    214519, 346607, 561109, 907759, 1468927, 2376191, 3845119,
    6221311, 10066421, 16287743, 26354171, 42641881, 68996069,
    111638519, 180634607, 292272623, 472907251,
#ifdef __HUGE__
    765180413UL, 1238087663UL, 2003267557UL, 3241355263UL, 5244622819UL,
#if NEED_64_BIT_INDICIES
    8485977589UL, 13730600407UL, 22216578047UL, 35947178479UL,
    58163756537UL, 94110934997UL, 152274691561UL, 246385626107UL,
    398660317687UL, 645045943807UL, 1043706260983UL, 1688752204787UL,
    2732458465769UL, 4421210670577UL, 7153669136377UL,
    11574879807461UL, 18728548943849UL, 30303428750843UL
#endif
#endif
};

const uindex_t __kOXTValueHashTableCapacities[] = {
    0, 3, 6, 11, 19, 32, 52, 85, 118, 155, 237, 390, 672, 1065,
    1732, 2795, 4543, 7391, 12019, 19302, 31324, 50629, 81956,
    132580, 214215, 346784, 561026, 907847, 1468567, 2376414,
    3844982, 6221390, 10066379, 16287773, 26354132, 42641916,
    68996399, 111638327, 180634415, 292272755,
#ifdef __HUGE__
    472907503UL, 765180257UL, 1238087439UL, 2003267722UL, 3241355160UL,
#if NEED_64_BIT_INDICIES
    5244622578UL, 8485977737UL, 13730600347UL, 22216578100UL,
    35947178453UL, 58163756541UL, 94110935011UL, 152274691274UL,
    246385626296UL, 398660317578UL, 645045943559UL, 1043706261135UL,
    1688752204693UL, 2732458465840UL, 4421210670552UL,
    7153669136706UL, 11574879807265UL, 18728548943682UL
#endif
#endif
};

#define __kOXTValueHashTableCapacityCount (sizeof(__kOXTValueHashTableCapacities) / sizeof(__kOXTValueHashTableCapacities[0]))

////////////////////////////////////////////////////////////////////////////////

OXTStackIdCache::OXTStackIdCache(void)
{
	m_capacity_idx = 0;
	m_count = 0;
	m_buckets = nil;
}

OXTStackIdCache::~OXTStackIdCache(void)
{
	// Clear all handles from the array
	for (uindex_t i = 0; i < __kOXTValueHashTableSizes[m_capacity_idx]; i++)
	{
		uintptr_t t_bucket = m_buckets[i];
		if (t_bucket == UINTPTR_MIN || t_bucket == UINTPTR_MAX)
			continue;
		
		OXTObjectHandle t_handle = reinterpret_cast<OXTObjectProxy<>*>(m_buckets[i]);
		// (A group that was ungrouped is deleted before a stack that a script
		// deleted when the engine quits)
		if (t_handle)
			t_handle -> setinidcache(false);
		t_handle.ExternalRelease();
	}
	
    OXTMemoryDeleteArray(m_buckets);
}

void OXTStackIdCache::CacheObject(OXTObjectHandle p_object)
{
	if (p_object -> getinidcache())
		return;
	
	uint32_t t_id;
	t_id = p_object -> getid();
	
	hash_t t_hash;
	t_hash = HashId(t_id);
	
	uindex_t t_target_slot;
	t_target_slot = FindBucket(t_id, t_hash, false);
	
	if (t_target_slot == UINDEX_MAX)
	{
		if (!RehashBuckets(1))
			return;
		
		t_target_slot = FindBucketAfterRehash(t_id, t_hash);
	}
	
	if (t_target_slot == UINDEX_MAX)
		return;

	p_object -> setinidcache(true);
	m_buckets[t_target_slot] = uintptr_t(p_object.ExternalRetain());
	m_count += 1;
}

void OXTStackIdCache::UncacheObject(OXTObjectHandle p_object)
{
	if (!p_object -> getinidcache())
		return;
	
	uint32_t t_id;
	t_id = p_object -> getid();
	
	hash_t t_hash;
	t_hash = HashId(t_id);
	
	uindex_t t_target_slot;
	t_target_slot = FindBucketIfExists(t_id, t_hash);
	
	if (t_target_slot != UINDEX_MAX)
	{
		OXTObjectHandle t_handle = reinterpret_cast<OXTObjectProxy<>*>(m_buckets[t_target_slot]);
		
		// Make sure we are removing the intended object
		OXTAssert(t_handle == p_object);
		
		t_handle -> setinidcache(false);
		t_handle.ExternalRelease();
		m_buckets[t_target_slot] = UINTPTR_MAX;
		m_count -= 1;
	}
}

OXTObjectHandle OXTStackIdCache::FindObject(uint32_t p_id)
{
	hash_t t_hash;
	t_hash = HashId(p_id);
	
	uindex_t t_target_slot;
	t_target_slot = FindBucketIfExists(p_id, t_hash);
	
	if (t_target_slot != UINDEX_MAX)
		return OXTObjectHandle(reinterpret_cast<OXTObjectProxy<>*>(m_buckets[t_target_slot]));
	
	return nil;
}

////////////////////////////////////////////////////////////////////////////////

hash_t OXTStackIdCache::HashId(uint32_t h)
{
	h ^= (h >> 20) ^ (h >> 12);
    return h ^ (h >> 7) ^ (h >> 4);
}

uindex_t OXTStackIdCache::FindBucket(uint32_t p_id, hash_t p_hash, bool p_only_if_exists)
{
	uindex_t t_capacity;
	t_capacity = __kOXTValueHashTableSizes[m_capacity_idx];

	uindex_t t_h1;
#if defined(__ARM__) && 0 // TODO
	t_h1 = __OXTHashFold(p_hash, m_capacity_idx);
#else
	t_h1 = p_hash % t_capacity;
#endif

	uindex_t t_probe = t_h1;
    uindex_t t_candidate_slot = UINDEX_MAX;

	for(uindex_t i = 0; i < t_capacity; i++)
	{
		uintptr_t t_bucket;
		t_bucket = m_buckets[t_probe];

		if (t_bucket != UINTPTR_MAX && t_bucket != UINTPTR_MIN)
        {
            OXTObjectHandle t_handle = reinterpret_cast<OXTObjectProxy<>*>(t_bucket);
            
            if (t_handle)
            {
                if (p_id == t_handle->getid())
                    return t_probe;
            }
            else
            {
                // Object is dead, remove it from the cache
                t_handle.ExternalRelease();
                m_buckets[t_probe] = UINTPTR_MAX;
                m_count -= 1;
            }
        }
        else
        {
            // The entry could be placed here but we keep searching in case a
            // later entry already holds the same object.
            if (t_candidate_slot == UINDEX_MAX)
                t_candidate_slot = t_probe;
			
			// If nothing was ever in this slot, we know we don't have to
			// continue searching.
			if (t_bucket == UINTPTR_MIN)
				break;
        }

		t_probe += 1;

		if (t_capacity <= t_probe)
			t_probe -= t_capacity;
	}

    // If we get here, the object was not found in the cache. Return an invalid
    // index if existance was required or a slot where it could be placed
    // otherwise.
	return p_only_if_exists ? UINDEX_MAX : t_candidate_slot;
}

uindex_t OXTStackIdCache::FindBucketAfterRehash(uint32_t p_id, hash_t p_hash)
{
	uindex_t t_capacity;
	t_capacity = __kOXTValueHashTableSizes[m_capacity_idx];

	// (A table that was made for one more has a place for it)
	if (t_capacity == 0)
		return UINDEX_MAX;

	uindex_t t_h1;
#if defined(__ARM__) && 0 // TODO
	t_h1 = __OXTHashFold(p_hash, m_capacity_idx);
#else
	t_h1 = p_hash % t_capacity;
#endif

	uindex_t t_probe;
	t_probe = t_h1;

	for(uindex_t i = 0; i < t_capacity; i++)
	{
		uintptr_t t_bucket;
		t_bucket = m_buckets[t_probe];

		if (t_bucket == UINTPTR_MIN)
			return t_probe;

		t_probe += 1;

		if (t_capacity <= t_probe)
			t_probe -= t_capacity;
	}

	return UINDEX_MAX;
}

bool OXTStackIdCache::RehashBuckets(index_t p_new_item_count_delta)
{
	uindex_t t_new_capacity_idx;
	t_new_capacity_idx = m_capacity_idx;
	if (p_new_item_count_delta != 0)
	{
		// If we are shrinking we just shrink down to the level needed by the currently
		// used buckets.
		if (p_new_item_count_delta < 0)
			p_new_item_count_delta = 0;

		// Work out the smallest possible capacity greater than the requested capacity.
		uindex_t t_new_capacity_req;
		t_new_capacity_req = m_count + p_new_item_count_delta;
		for(t_new_capacity_idx = 0; t_new_capacity_idx < __kOXTValueHashTableCapacityCount; t_new_capacity_idx++)
			if (t_new_capacity_req <= __kOXTValueHashTableCapacities[t_new_capacity_idx])
				break;
        
        // If we are exceeding the maximum capacity then we can do no more.
        if (t_new_capacity_idx == __kOXTValueHashTableCapacityCount)
            return false;
	}

	// Fetch the old capacity and table.
	uindex_t t_old_capacity;
	uintptr_t *t_old_buckets;
	t_old_capacity = __kOXTValueHashTableSizes[m_capacity_idx];
	t_old_buckets = m_buckets;

	// Create the new table.
	uindex_t t_new_capacity;
	uintptr_t *t_new_buckets;
	t_new_capacity = __kOXTValueHashTableSizes[t_new_capacity_idx];
	if (!OXTMemoryNewArray(t_new_capacity, t_new_buckets))
		return false;

	// Update the vars.
	m_capacity_idx = t_new_capacity_idx;
	m_buckets = t_new_buckets;

	// Now rehash the values from the old table.
	for(uindex_t i = 0; i < t_old_capacity; i++)
	{
		if (t_old_buckets[i] != UINTPTR_MIN && t_old_buckets[i] != UINTPTR_MAX)
		{
            OXTObjectHandle t_handle = reinterpret_cast<OXTObjectProxy<>*>(t_old_buckets[i]);
            
            // If the object is dead, don't transfer it to the new table
            if (!t_handle)
            {
                t_handle.ExternalRelease();
                m_count -= 1;
                continue;
            }
            
            uint32_t t_id = t_handle->getid();

			hash_t t_hash;
			t_hash = HashId(t_id);
			
			uindex_t t_target_slot;
			t_target_slot = FindBucketAfterRehash(t_id, t_hash);

			// This assertion should never trigger - something is very wrong if it does!
			OXTAssert(t_target_slot != UINDEX_MAX);

            // No retain/release pair is done when moving the entries to the new
            // hash table as the ref count for each object doesn't change.
			m_buckets[t_target_slot] = t_old_buckets[i];
		}
	}

	// Delete the old table.
	OXTMemoryDeleteArray(t_old_buckets);

	// We are done!
	return true;
}

////////////////////////////////////////////////////////////////////////////////
// MM-2014-07-31: [[ ThreadedRendering ]] Updated to ensure only a single thread mutates the ID cache at a time.

void OXTStack::cacheobjectbyid(OXTObject *p_object)
{
	if (m_id_cache == nil)
	{
		m_id_cache = new (nothrow) OXTStackIdCache;
		if (!m_id_cache -> RehashBuckets(1))
		{
			delete m_id_cache;
			m_id_cache = nil;
		}
	}
		
	if (m_id_cache != nil)
		m_id_cache -> CacheObject(p_object->GetHandle());
}

void OXTStack::uncacheobjectbyid(OXTObject *p_object)
{
	if (m_id_cache == nil)
		return;
		
	m_id_cache -> UncacheObject(p_object->GetHandle());
}

OXTObject *OXTStack::findobjectbyid(uint32_t p_id)
{
	if (m_id_cache == nil)
		return nil;
		
    OXTObject *t_object;
    t_object = m_id_cache -> FindObject(p_id);
    
    return t_object;
}

void OXTStack::freeobjectidcache(void)
{
	delete m_id_cache;
}

////////////////////////////////////////////////////////////////////////////////

// (A control that is found is put in the cache)
OXTControl *OXTStack::getcontrolid(Chunk_term type, uint4 inid, bool p_recurse)
{
	if (controls == NULL && (editing == NULL || savecontrols == NULL))
		return NULL;

	// MW-2012-10-10: [[ IdCache ]] Lookup the object in the cache.
	// (Also while a group with nothing in it is edited: a card finds a shared group that
	// relayer has put into another one in the cache alone)
	OXTObject *t_object;
	t_object = findobjectbyid(inid);
	if (t_object != nil && ((type == CT_LAYER && t_object -> gettype() > CT_CARD) || t_object -> gettype() == type))
		return (OXTControl *)t_object;

	if (controls != NULL)
	{
		OXTControl *tobj = controls;
		do
		{
			OXTControl *foundobj;
			if (p_recurse)
			{
				if (tobj -> gettype() == CT_GROUP)
				{
					OXTGroup *t_group;
					t_group = (OXTGroup *)tobj;
					foundobj = t_group -> findchildwithid(type, inid);
				}
				else
					foundobj = tobj -> findid(type, inid, False);
			}
			else
				foundobj = tobj->findid(type, inid, False);

			if (foundobj != NULL)
			{
				// MW-2012-10-10: [[ IdCache ]] Put the object in the id cache.
				cacheobjectbyid(foundobj);
				return foundobj;
			}

			tobj = (OXTControl *)tobj->next();
		}
		while (tobj != controls);
	}
	if (editing != NULL && savecontrols != NULL)
	{
		OXTControl *tobj = savecontrols;
		do
		{
			OXTControl *foundobj = tobj->findid(type, inid, False);
			if (foundobj != NULL)
			{
				// MW-2012-10-10: [[ IdCache ]] Put the object in the id cache.
				cacheobjectbyid(foundobj);
				return foundobj;
			}
			tobj = (OXTControl *)tobj->next();
		}
		while (tobj != savecontrols);
	}
	return NULL;
}

// (It is here, and not where the editing begins and ends, because the files of the cards need this
// one, and this one none of them)
bool OXTStack::iscardofediting(OXTObject *p_card)
{
	return editing != NULL && p_card == curcard;
}

// (What is in a group can have the same id as what is on a card: the controls of a background
// that was pasted keep their ids)
OXTControl *OXTStack::getcontrolofcard(OXTObject *p_card, uint4 p_id)
{
	OXTControl *t_control = getcontrolid(CT_LAYER, p_id);
	if (t_control == NULL)
		return NULL;
	if (editing == NULL && (t_control->getparent() == nullptr || t_control->getparent()->gettype() != CT_GROUP))
		return t_control;

	// (A shared group that is in another one as well is not in this list)
	OXTControl *t_controls = editing == NULL || iscardofediting(p_card) ? controls : savecontrols;
	if (t_controls == NULL)
		return t_control;
	OXTControl *t_on_card = t_controls;
	do
	{
		if (t_on_card->getid() == p_id)
			return t_on_card;
		t_on_card = t_on_card->next();
	}
	while (t_on_card != t_controls);
	return t_control;
}

OXTControl *OXTGroup::findchildwithid(Chunk_term type, uint4 p_id)
{
	if ((type == CT_GROUP || type == CT_LAYER) && (p_id == obj_id))
		return this;

	if (controls != NULL)
	{
		OXTControl *cptr = controls;
		do
		{
			OXTControl *foundobj;

			if (cptr -> gettype() == CT_GROUP)
			{
				OXTGroup *t_group;
				t_group = (OXTGroup *)cptr;
				foundobj = t_group -> findchildwithid(type, p_id);
			}
			else
				foundobj = cptr -> findid(type, p_id, False);

			if (foundobj != NULL)
				return foundobj;

			cptr = cptr -> next();
		}
		while (cptr != controls);
	}
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////
