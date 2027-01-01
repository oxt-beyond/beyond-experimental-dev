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

#ifndef __OXT_SCROLL_MESSAGES__
#define __OXT_SCROLL_MESSAGES__

// When scrollbarDrag is sent. A field or a group also scrolls because the engine changes it:
// its text gets shorter, or what is selected has to be seen. A handler of the message can do
// anything, as delete or close it, or change its text, and what changes a field has more to
// do with the text after it has scrolled. So the message waits until that is done.
//
// Any other message sends those that wait first (OXTObject::message does that), so that all
// come in the order in which things have happened, and what a handler does itself does not
// wait for the end of what has sent its message.
//
// All of it is on the thread that scripts run on.

////////////////////////////////////////////////////////////////////////////////

// The control has scrolled to there. (An error of a handler is only told of when it is sent
// at once)
Exec_stat OXTScrollMessagesScrolled(OXTControl *p_control, int4 p_where);

// While there is one of these, the messages wait. The last one to go sends them.
class OXTScrollMessagesWait
{
public:
	OXTScrollMessagesWait(void);
	~OXTScrollMessagesWait(void);

private:
	OXTScrollMessagesWait(const OXTScrollMessagesWait&);
	OXTScrollMessagesWait& operator=(const OXTScrollMessagesWait&);
};

// While there is one of these, it is because of this object that others scroll: the picture of
// an image has changed, which a field shows in its text. A handler of the messages can delete
// the object. It stays in memory then, for what has changed it. (The control that scrolls
// does so anyway, as what any message is sent to)
class OXTScrollMessagesBecauseOf
{
public:
	explicit OXTScrollMessagesBecauseOf(OXTObject *p_object);
	~OXTScrollMessagesBecauseOf(void);

private:
	OXTScrollMessagesBecauseOf(const OXTScrollMessagesBecauseOf&);
	OXTScrollMessagesBecauseOf& operator=(const OXTScrollMessagesBecauseOf&);

	OXTObjectHandle m_was;
};

// Whether there are some, and send them
bool OXTScrollMessagesAreWaiting(void);
void OXTScrollMessagesSend(void);

// While there is one of these, which is while a handler runs, they do not wait
class OXTScrollMessagesDoNotWait
{
public:
	OXTScrollMessagesDoNotWait(void);
	~OXTScrollMessagesDoNotWait(void);

private:
	OXTScrollMessagesDoNotWait(const OXTScrollMessagesDoNotWait&);
	OXTScrollMessagesDoNotWait& operator=(const OXTScrollMessagesDoNotWait&);

	uindex_t m_waits;
};

////////////////////////////////////////////////////////////////////////////////

#endif
