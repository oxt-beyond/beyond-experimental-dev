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

#include "gtest/gtest.h"

#include "prefix.h"

#include "systemcertificates.h"

#include <openssl/err.h>
#include <openssl/evp.h>

#include <string>

// The bytes of a small certificate, as Windows and the Mac give out the ones they trust
static std::string Certificate()
{
	EVP_PKEY *t_key = EVP_PKEY_Q_keygen(NULL, NULL, "EC", "P-256");
	X509 *t_x509 = X509_new();
	X509_set_version(t_x509, X509_VERSION_3);
	ASN1_INTEGER_set(X509_get_serialNumber(t_x509), 1);
	X509_gmtime_adj(X509_getm_notBefore(t_x509), 0);
	X509_gmtime_adj(X509_getm_notAfter(t_x509), 3600);
	X509_NAME_add_entry_by_txt(X509_get_subject_name(t_x509), "CN", MBSTRING_ASC, (const unsigned char *)"test", -1, -1, 0);
	X509_set_issuer_name(t_x509, X509_get_subject_name(t_x509));
	X509_set_pubkey(t_x509, t_key);
	X509_sign(t_x509, t_key, EVP_sha256());

	unsigned char *t_bytes = NULL;
	int t_length = i2d_X509(t_x509, &t_bytes);
	std::string t_certificate((const char *)t_bytes, t_length > 0 ? t_length : 0);
	OPENSSL_free(t_bytes);
	X509_free(t_x509);
	EVP_PKEY_free(t_key);
	return t_certificate;
}

// Nothing in the files of a system says that OpenSSL can read each of its certificates.
// One that it can't is left out, and no error is left of it for the connection
TEST(SystemCertificates, TheOneThatCannotBeReadIsLeftOut)
{
	std::string t_good = Certificate();
	ASSERT_GT(t_good.size(), 100u);

	STACK_OF(X509) *t_stack = sk_X509_new_null();
	EXPECT_TRUE(add_system_certificate(t_stack, t_good.data(), t_good.size()));
	EXPECT_EQ(1, sk_X509_num(t_stack));

	std::string t_other = t_good;
	t_other[0] = 0x31;
	const std::string t_bad[] = { "", "no certificate", t_good.substr(0, t_good.size() - 1), t_good.substr(0, 40), t_other };
	for (const std::string& t_one : t_bad)
	{
		EXPECT_TRUE(add_system_certificate(t_stack, t_one.data(), t_one.size())) << t_one.size();
		EXPECT_EQ(1, sk_X509_num(t_stack)) << t_one.size();
		EXPECT_EQ(0u, ERR_peek_error()) << t_one.size();
	}

	EXPECT_TRUE(add_system_certificate(t_stack, t_good.data(), t_good.size()));
	EXPECT_EQ(2, sk_X509_num(t_stack));
	sk_X509_pop_free(t_stack, X509_free);
}

TEST(SystemCertificates, TheListOfThoseCalledBackThatCannotBeReadIsLeftOut)
{
	std::string t_certificate = Certificate();

	// (a certificate is no such list)
	STACK_OF(X509_CRL) *t_stack = sk_X509_CRL_new_null();
	EXPECT_TRUE(add_system_crl(t_stack, t_certificate.data(), t_certificate.size()));
	EXPECT_TRUE(add_system_crl(t_stack, "", 0));
	EXPECT_EQ(0, sk_X509_CRL_num(t_stack));
	EXPECT_EQ(0u, ERR_peek_error());
	sk_X509_CRL_pop_free(t_stack, X509_CRL_free);
}

#if defined(TARGET_PLATFORM_MACOS_X) || defined(_WIN32)
TEST(SystemCertificates, TheSystemHasSome)
{
	STACK_OF(X509) *t_certificates = NULL;
	ASSERT_TRUE(export_system_root_cert_stack(t_certificates));
	EXPECT_GT(sk_X509_num(t_certificates), 0);
	free_x509_stack(t_certificates);

	STACK_OF(X509_CRL) *t_called_back = NULL;
	EXPECT_TRUE(export_system_crl_stack(t_called_back));
	free_x509_crl_stack(t_called_back);
}
#endif
