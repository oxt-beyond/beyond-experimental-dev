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

// The certificates that macOS trusts, for the engine's secure connections

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#ifdef MCSSL

#include <openssl/ssl.h>
#include <openssl/x509v3.h>

#include "osxprefix.h"

#include "systemcertificates.h"

////////////////////////////////////////////////////////////////////////////////

bool export_system_root_cert_stack(STACK_OF(X509) *&r_x509_stack)
{
	bool t_success = true;
	
	CFArrayRef t_anchors = NULL;
	STACK_OF(X509) *t_stack = NULL;
	
	t_success = noErr == SecTrustCopyAnchorCertificates(&t_anchors);
	
	t_stack = sk_X509_new(NULL);
	if (t_success)
	{
		UInt32 t_anchor_count = CFArrayGetCount(t_anchors);
		for (UInt32 i = 0; t_success && i < t_anchor_count; i++)
		{
			X509 *t_x509 = NULL;
			const unsigned char* t_data_ptr = NULL;
			UInt32 t_data_len = 0;
			
			CSSM_DATA t_cert_data;
			t_success = noErr == SecCertificateGetData((SecCertificateRef)CFArrayGetValueAtIndex(t_anchors, i), &t_cert_data);
			
			if (t_success)
			{
				t_data_ptr = t_cert_data.Data;
				t_data_len = t_cert_data.Length;
				t_success = NULL != (t_x509 = d2i_X509(NULL, &t_data_ptr, t_data_len));
			}
			if (t_success)
				t_success = 0 != sk_X509_push(t_stack, t_x509);
		}
	}
	
	if (t_anchors != NULL)
		CFRelease(t_anchors);
	
	if (t_success)
		r_x509_stack = t_stack;
	else if (t_stack != NULL)
		free_x509_stack(t_stack);

	return t_success;
}

bool export_system_crl_stack(STACK_OF(X509_CRL) *&r_crls)
{
	r_crls = NULL;
	return true;
}

#endif /* MCSSL */
