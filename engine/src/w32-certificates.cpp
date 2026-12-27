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

// The certificates that Windows trusts, for the engine's secure connections

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#ifdef MCSSL

#include <openssl/ssl.h>
#include <openssl/x509v3.h>

#include <wincrypt.h>

#include "systemcertificates.h"

////////////////////////////////////////////////////////////////////////////////

bool export_system_root_cert_stack(STACK_OF(X509) *&r_cert_stack)
{
	bool t_success = true;

	STACK_OF(X509) *t_cert_stack = NULL;
	HCERTSTORE t_cert_store = NULL;
	PCCERT_CONTEXT t_cert_enum = NULL;

	t_success = NULL != (t_cert_stack = sk_X509_new(NULL));

	if (t_success)
		t_success = NULL != (t_cert_store = CertOpenSystemStoreW(NULL, L"ROOT"));

	while (t_success && NULL != (t_cert_enum = CertEnumCertificatesInStore(t_cert_store, t_cert_enum)))
	{
		bool t_valid = true;
		if (CertVerifyTimeValidity(NULL, t_cert_enum->pCertInfo))
			t_valid = false;
		if (t_valid)
		{
			X509 *t_x509 = NULL;
			const unsigned char *t_data = (const unsigned char*) t_cert_enum->pbCertEncoded;
			long t_len = t_cert_enum->cbCertEncoded;

			t_success = NULL != (t_x509 = d2i_X509(NULL, &t_data, t_len));

			if (t_success)
				t_success = 0 != sk_X509_push(t_cert_stack, t_x509);
		}
	}

	if (t_cert_store != NULL)
		CertCloseStore(t_cert_store, 0);

	if (t_success)
		r_cert_stack = t_cert_stack;
	else
		free_x509_stack(t_cert_stack);

	return t_success;
}

bool export_system_crl_stack(STACK_OF(X509_CRL) *&r_crls)
{
	bool t_success = true;

	STACK_OF(X509_CRL) *t_crl_stack = NULL;
	HCERTSTORE t_cert_store = NULL;
	PCCRL_CONTEXT t_crl_enum = NULL;

	t_success = NULL != (t_crl_stack = sk_X509_CRL_new(NULL));

	if (t_success)
		t_success = NULL != (t_cert_store = CertOpenSystemStoreW(NULL, L"ROOT"));

	while (t_success && NULL != (t_crl_enum = CertEnumCRLsInStore(t_cert_store, t_crl_enum)))
	{
		bool t_valid = true;
		if (CertVerifyCRLTimeValidity(NULL, t_crl_enum->pCrlInfo))
			t_valid = false;
		if (t_valid)
		{
			X509_CRL *t_crl = NULL;
			const unsigned char *t_data = (const unsigned char*)t_crl_enum->pbCrlEncoded;
			long t_len = t_crl_enum->cbCrlEncoded;

			t_success = NULL != (t_crl = d2i_X509_CRL(NULL, &t_data, t_len));

			if (t_success)
				t_success = 0 != sk_X509_CRL_push(t_crl_stack, t_crl);
		}
	}

	if (t_cert_store != NULL)
		CertCloseStore(t_cert_store, 0);

	if (t_success)
		r_crls = t_crl_stack;
	else
		free_x509_crl_stack(t_crl_stack);

	return t_success;
}

#endif /* MCSSL */
