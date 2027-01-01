/*                                                                     -*-c++-*-
Copyright (C) 2003-2015 LiveCode Ltd.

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

#include "system-private.h"

#include <windows.h>
#include <Wincrypt.h>

bool
__OXTSRandomBytes (void *x_buffer,
                  size_t p_buffer_length)
{
	/* Acquire cryptographic provider */
	HCRYPTPROV t_provider;
	t_provider = NULL;
	if (!CryptAcquireContextW (&t_provider,
	                           0,
	                           0,
	                           PROV_RSA_FULL,
	                           CRYPT_VERIFYCONTEXT | CRYPT_SILENT))
	{
		OXTErrorCreateAndThrow (kOXTGenericErrorTypeInfo, "reason", OXTSTR("Failed to generate random data: failed to acquire cryptographic context"), NULL);
		goto error_cleanup;
	}

	/* Obtain random data */
	if (!CryptGenRandom (t_provider, (DWORD)p_buffer_length, (BYTE*)x_buffer))
	{
		OXTErrorCreateAndThrow (kOXTGenericErrorTypeInfo, "reason", OXTSTR("Failed to generate random data"), NULL);
		goto error_cleanup;
	}

	/* Release provider */
	CryptReleaseContext (t_provider, 0);
	return true;

 error_cleanup:
	if (t_provider)
		CryptReleaseContext (t_provider, 0);
	return false;
}
