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

#ifdef OXTSSL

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
			t_success = add_system_certificate(t_cert_stack, t_cert_enum->pbCertEncoded, t_cert_enum->cbCertEncoded);
	}

	// (the one at which it stopped)
	if (t_cert_enum != NULL)
		CertFreeCertificateContext(t_cert_enum);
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
			t_success = add_system_crl(t_crl_stack, t_crl_enum->pbCrlEncoded, t_crl_enum->cbCrlEncoded);
	}

	if (t_crl_enum != NULL)
		CertFreeCRLContext(t_crl_enum);
	if (t_cert_store != NULL)
		CertCloseStore(t_cert_store, 0);

	if (t_success)
		r_crls = t_crl_stack;
	else
		free_x509_crl_stack(t_crl_stack);

	return t_success;
}

#endif /* OXTSSL */
