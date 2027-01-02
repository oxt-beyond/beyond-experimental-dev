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

// What the groups of a card are told when it opens or closes: preOpenControl,
// openControl and closeControl, and a background also preOpenBackground,
// openBackground and closeBackground.
//
// A handler of these may do anything: delete the group, another one or the
// card, or put them in another order. So after each of them the next group is
// looked up again.

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "card.h"
#include "oxtstring.h"
#include "group.h"
#include "objptr.h"

#include <algorithm>
#include <vector>

////////////////////////////////////////////////////////////////////////////////

namespace
{

typedef std::vector<OXTGroupHandle> Groups;

// The groups that are on a card, the lowest layer first. (A card of a damaged
// stack file can have the same group twice. It is told once: the second time
// was always the one after the first, and its turn came again and again.)
void GetGroups(OXTCard *p_card, Groups& r_groups)
{
	OXTObjptr *t_control = p_card->getfirstref();
	if (t_control == nullptr)
		return;
	do
	{
		OXTGroup *t_group = t_control->getrefasgroup();
		if (t_group != nullptr &&
			std::find(r_groups.begin(), r_groups.end(), t_group->GetHandle()) == r_groups.end())
			r_groups.push_back(t_group->GetHandle());
		t_control = t_control->next();
	}
	while (t_control != p_card->getfirstref());
}

// Those that are in a group
void GetGroups(OXTGroup *p_group, Groups& r_groups)
{
	OXTControl *t_control = p_group->getfirstcontrol();
	if (t_control == nullptr)
		return;
	do
	{
		if (t_control->gettype() == CT_GROUP)
			r_groups.push_back(static_cast<OXTGroup *>(t_control)->GetHandle());
		t_control = t_control->next();
	}
	while (t_control != p_group->getfirstcontrol());
}

// Where to go on after a group of a list once a handler has run: behind it in the
// list as it is now. If it is gone, it is the first of those that came after it
// and are still there.
size_t GetIndexOfNext(const Groups& p_groups, size_t p_index, const Groups& p_groups_now)
{
	for (size_t i = p_index; i < p_groups.size(); i++)
	{
		Groups::const_iterator t_found = std::find(p_groups_now.begin(), p_groups_now.end(), p_groups[i]);
		if (t_found != p_groups_now.end())
			return t_found - p_groups_now.begin() + (i == p_index ? 1 : 0);
	}
	return p_groups_now.size();
}

enum Order
{
	kFromTheLowest,
	kFromTheHighest,
};

// Calls p_tell for one group of a card or a group after the other. It says in
// r_ran when a handler has run, and ends all when it returns an error.
template<typename Owner, typename Tell>
Exec_stat ForEachGroup(Owner *p_owner, Order p_order, Tell p_tell)
{
	// (The message before may have deleted it, and it can't get at its groups)
	if (p_owner->isdeleted())
		return ES_NORMAL;
	OXTObjectKeeper t_keeper(p_owner);

	Groups t_groups;
	GetGroups(p_owner, t_groups);
	if (p_order == kFromTheHighest)
		std::reverse(t_groups.begin(), t_groups.end());

	size_t t_index = 0;
	while (t_index < t_groups.size())
	{
		bool t_ran = false;
		if (t_groups[t_index].IsValid() &&
			p_tell(t_groups[t_index].Get(), t_ran) == ES_ERROR)
			return ES_ERROR;
		if (!t_ran)
		{
			t_index++;
			continue;
		}
		if (p_owner->isdeleted())
			return ES_NORMAL;

		Groups t_groups_now;
		GetGroups(p_owner, t_groups_now);
		if (p_order == kFromTheHighest)
			std::reverse(t_groups_now.begin(), t_groups_now.end());
		t_index = GetIndexOfNext(t_groups, t_index, t_groups_now);
		t_groups.swap(t_groups_now);
	}
	return ES_NORMAL;
}

// The group first, then those in it
Exec_stat OpenGroup(OXTGroup *p_group, bool p_is_preopen, bool& r_ran)
{
	OXTGroupHandle t_group = p_group->GetHandle();
	if (p_group->hashandler(p_is_preopen ? HH_PREOPEN_CONTROL : HH_OPEN_CONTROL))
	{
		r_ran = true;
		if (p_group->message(p_is_preopen ? OXTM_preopen_control : OXTM_open_control) == ES_ERROR)
			return ES_ERROR;
		if (!t_group.IsValid())
			return ES_NORMAL;
	}
	return ForEachGroup(p_group, kFromTheLowest, [&](OXTGroup *p_inner, bool& r_inner_ran) {
		Exec_stat t_stat = OpenGroup(p_inner, p_is_preopen, r_inner_ran);
		r_ran = r_ran || r_inner_ran;
		return t_stat;
	});
}

// Those in it first, then the group
Exec_stat CloseGroup(OXTGroup *p_group, bool& r_ran)
{
	OXTGroupHandle t_group = p_group->GetHandle();
	Exec_stat t_stat = ForEachGroup(p_group, kFromTheLowest, [&](OXTGroup *p_inner, bool& r_inner_ran) {
		Exec_stat t_inner_stat = CloseGroup(p_inner, r_inner_ran);
		r_ran = r_ran || r_inner_ran;
		return t_inner_stat;
	});
	if (t_stat == ES_ERROR)
		return ES_ERROR;
	if (!t_group.IsValid() || !p_group->hashandler(HH_CLOSE_CONTROL))
		return ES_NORMAL;
	r_ran = true;
	return p_group->message(OXTM_close_control);
}

} // namespace

////////////////////////////////////////////////////////////////////////////////

// A background that p_other, the card before or after this one, has too stays
// open
Exec_stat OXTCard::openbackgrounds(bool p_is_preopen, OXTCard *p_other)
{
	return ForEachGroup(this, kFromTheLowest, [&](OXTGroup *p_group, bool& r_ran) {
		if (!p_group->isbackground() || (p_other != nullptr && p_other->getchildid(p_group->getid())))
			return ES_NORMAL;

		OXTGroupHandle t_group = p_group->GetHandle();
		r_ran = true;
		if (message_with_args(p_is_preopen ? OXTM_preopen_background : OXTM_open_background, p_group->getid()) == ES_ERROR)
			return ES_ERROR;
		if (isdeleted() || !t_group.IsValid())
			return ES_NORMAL;
		return OpenGroup(p_group, p_is_preopen, r_ran);
	});
}

Exec_stat OXTCard::closebackgrounds(OXTCard *p_other)
{
	return ForEachGroup(this, kFromTheLowest, [&](OXTGroup *p_group, bool& r_ran) {
		if (!p_group->isbackground() || (p_other != nullptr && p_other->getchildid(p_group->getid())))
			return ES_NORMAL;

		OXTGroupHandle t_group = p_group->GetHandle();
		r_ran = true;
		if (CloseGroup(p_group, r_ran) == ES_ERROR)
			return ES_ERROR;
		if (isdeleted() || !t_group.IsValid())
			return ES_NORMAL;
		return message_with_args(OXTM_close_background, p_group->getid());
	});
}

// A message that the card has not handled, or passed, goes on to its backgrounds,
// from the highest to the lowest, until one of them handles it. p_without is the
// one that it has come from, and those that p_other has too do not get it.
Exec_stat OXTCard::handleinbackgrounds(Handler_type p_type, OXTNameRef p_message, OXTParameter *p_params, OXTObject *p_without, OXTCard *p_other, Exec_stat p_stat)
{
	auto t_get_backgrounds = [&](Groups& r_backgrounds) {
		OXTObjptr *t_control = objptrs;
		if (t_control == nullptr)
			return;
		do
		{
			t_control = t_control->prev();
			OXTGroup *t_group = t_control->getrefasgroup();
			if (t_group != nullptr && t_group != p_without && t_group->isbackground() &&
				(p_other == nullptr || p_other->getobjptrforcontrol(t_group) == nullptr))
				r_backgrounds.push_back(t_group->GetHandle());
		}
		while (t_control != objptrs);
	};
	Groups t_backgrounds;
	t_get_backgrounds(t_backgrounds);

	OXTObjectKeeper t_keeper(this);
	t_keeper.keep(p_other);
	Exec_stat t_stat = p_stat;
	bool t_has_passed = false;
	// (One that is moved in front of those that are told does not get it again)
	Groups t_told;
	size_t t_index = 0;
	while (t_index < t_backgrounds.size() && (t_stat == ES_PASS || t_stat == ES_NOT_HANDLED))
	{
		if (std::find(t_told.begin(), t_told.end(), t_backgrounds[t_index]) != t_told.end())
		{
			t_index++;
			continue;
		}
		t_told.push_back(t_backgrounds[t_index]);
		t_stat = t_backgrounds[t_index]->handle(p_type, p_message, p_params, nil);
		if (t_stat == ES_PASS)
			t_has_passed = true;
		if (isdeleted())
			break;

		Groups t_backgrounds_now;
		t_get_backgrounds(t_backgrounds_now);
		t_index = GetIndexOfNext(t_backgrounds, t_index, t_backgrounds_now);
		t_backgrounds.swap(t_backgrounds_now);
	}
	return t_has_passed ? ES_PASS : t_stat;
}

Exec_stat OXTCard::opencontrols(bool p_is_preopen)
{
	return ForEachGroup(this, kFromTheLowest, [&](OXTGroup *p_group, bool& r_ran) {
		return p_group->isbackground() ? ES_NORMAL : OpenGroup(p_group, p_is_preopen, r_ran);
	});
}

Exec_stat OXTCard::closecontrols(void)
{
	return ForEachGroup(this, kFromTheHighest, [&](OXTGroup *p_group, bool& r_ran) {
		return p_group->isbackground() ? ES_NORMAL : CloseGroup(p_group, r_ran);
	});
}
