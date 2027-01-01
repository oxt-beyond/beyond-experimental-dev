/* Copyright (C) 2027 OXT-Beyond contributors.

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

// OXT-Beyond: what the result of "_internal deploy" and "_internal sign" is when an app is
// not made, for each thing that can be the matter.

#include "gtest/gtest.h"

#include "prefix.h"

#include <cstring>

#if defined(MODE_DEVELOPMENT)

#include "globdefs.h"
#include "parsedef.h"

#include "deploy.h"

TEST(deploy_errors, each_has_a_text)
{
	EXPECT_STREQ(OXTDeployErrorToString(kOXTDeployErrorNone), "");
	// (the last one of the list)
	for (int i = kOXTDeployErrorNone + 1; i <= kOXTDeployErrorCannotDiet; i++)
	{
		const char *t_text = OXTDeployErrorToString((OXTDeployError)i);
		EXPECT_STRNE(t_text, "unknown error") << "error " << i;
		EXPECT_GT(strlen(t_text), 0u) << "error " << i;
	}
}

TEST(deploy_errors, the_last_one_is_given_once)
{
	EXPECT_FALSE(OXTDeployThrow(kOXTDeployErrorNoEngine));
	EXPECT_FALSE(OXTDeployThrow(kOXTDeployErrorNoCertificateStore));
	EXPECT_EQ(OXTDeployCatch(), kOXTDeployErrorNoCertificateStore);
	EXPECT_EQ(OXTDeployCatch(), kOXTDeployErrorNone);
}

TEST(deploy_errors, no_memory_stays_the_reason)
{
	EXPECT_FALSE(OXTDeployThrow(kOXTDeployErrorNoMemory));
	EXPECT_FALSE(OXTDeployThrow(kOXTDeployErrorWindowsBadAppIcon));
	EXPECT_EQ(OXTDeployCatch(), kOXTDeployErrorNoMemory);
	EXPECT_EQ(OXTDeployCatch(), kOXTDeployErrorNone);
	EXPECT_FALSE(OXTDeployThrow(kOXTDeployErrorWindowsBadAppIcon));
	EXPECT_EQ(OXTDeployCatch(), kOXTDeployErrorWindowsBadAppIcon);
}

#endif
