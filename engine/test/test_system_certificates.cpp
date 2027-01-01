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

#include "globdefs.h"
#include "filedefs.h"
#include "osspec.h"

#include "system.h"
#include "systemcertificates.h"

#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/pem.h>

#include <stdio.h>
#include <stdlib.h>

#include <string>
#include <vector>

#if defined(__linux__)
#include <sys/stat.h>
#endif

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

#if defined(__linux__)
// A system that has its certificates in other places than the one before
class SystemCertificateFiles : public ::testing::Test
{
protected:
	void SetUp() override
	{
		ASSERT_TRUE(OXTInitialize());
		if (OXTsystem == nil)
			OXTS_preinit();
		char t_folder[] = "/tmp/certificatesXXXXXX";
		ASSERT_NE(nullptr, mkdtemp(t_folder));
		m_folder = t_folder;
		for (const char *t_name : {"/empty", "/keys", "/single"})
			ASSERT_EQ(0, mkdir((m_folder + t_name).c_str(), 0700));
		WriteCertificate("/good.crt");
		WriteCertificate("/other.crt");
		WriteCertificate("/single/one.pem");
		WriteCertificate("/single/two.pem");
		WriteCertificate("/single/three.crt");
		Write("/bad.crt", "this is none\n");
		Write("/keys/key.pem", "this is none either\n");
	}

	void TearDown() override
	{
		for (const char *t_name : {"/good.crt", "/other.crt", "/bad.crt", "/keys/key.pem", "/single/one.pem",
								   "/single/two.pem", "/single/three.crt", "/single", "/keys", "/empty", ""})
			remove((m_folder + t_name).c_str());
		OXTFinalize();
	}

	void Write(const char *p_name, const std::string& p_text)
	{
		FILE *t_file = fopen((m_folder + p_name).c_str(), "w");
		ASSERT_NE(nullptr, t_file);
		fputs(p_text.c_str(), t_file);
		fclose(t_file);
	}

	void WriteCertificate(const char *p_name)
	{
		std::string t_bytes = Certificate();
		const unsigned char *t_data = (const unsigned char *)t_bytes.data();
		X509 *t_x509 = d2i_X509(NULL, &t_data, (long)t_bytes.size());
		FILE *t_file = fopen((m_folder + p_name).c_str(), "w");
		ASSERT_NE(nullptr, t_file);
		EXPECT_EQ(1, PEM_write_X509(t_file, t_x509));
		fclose(t_file);
		X509_free(t_x509);
	}

	// How many certificates are trusted when the system has them there, or -1 when that is an
	// error
	int Trusted(std::initializer_list<const char *> p_files, std::initializer_list<const char *> p_folders)
	{
		std::vector<std::string> t_paths;
		for (const char *t_name : p_files)
			t_paths.push_back(m_folder + t_name);
		for (const char *t_name : p_folders)
			t_paths.push_back(m_folder + t_name);
		std::vector<const char *> t_pointers;
		for (const std::string& t_path : t_paths)
			t_pointers.push_back(t_path.c_str());

		SSL_CTX *t_context = SSL_CTX_new(TLS_client_method());
		int t_count = -1;
		if (load_first_system_certificates(t_context, t_pointers.data(), p_files.size(),
										   t_pointers.data() + p_files.size(), p_folders.size()))
			t_count = sk_X509_OBJECT_num(X509_STORE_get0_objects(SSL_CTX_get_cert_store(t_context)));
		SSL_CTX_free(t_context);
		ERR_clear_error();
		return t_count;
	}

#if defined(_LINUX_SERVER)
	// Which of the files curl is told to read
	std::string First(std::initializer_list<const char *> p_files)
	{
		std::vector<std::string> t_paths;
		for (const char *t_name : p_files)
			t_paths.push_back(m_folder + t_name);
		std::vector<const char *> t_pointers;
		for (const std::string& t_path : t_paths)
			t_pointers.push_back(t_path.c_str());

		const char *t_first = first_certificate_file(t_pointers.data(), t_pointers.size());
		EXPECT_EQ(0u, ERR_peek_error());
		return t_first != NULL ? std::string(t_first).substr(m_folder.size()) : "none";
	}
#endif

	std::string m_folder;
};

#if defined(_LINUX_SERVER)
TEST_F(SystemCertificateFiles, TheFileThatCurlReads)
{
	EXPECT_EQ("/good.crt", First({"/good.crt", "/other.crt"}));
	EXPECT_EQ("/other.crt", First({"/none.crt", "/other.crt", "/good.crt"}));
	EXPECT_EQ("/other.crt", First({"/bad.crt", "/empty", "/other.crt"}));
	EXPECT_EQ("none", First({"/none.crt", "/bad.crt", "/empty"}));
	EXPECT_EQ("none", First({}));
}
#endif

TEST_F(SystemCertificateFiles, TheFirstFileThatIsThere)
{
	EXPECT_EQ(1, Trusted({"/good.crt", "/other.crt"}, {"/single"}));
	EXPECT_EQ(1, Trusted({"/none.crt", "/other.crt"}, {"/single"}));
	EXPECT_EQ(2, Trusted({"/none.crt"}, {"/none", "/empty", "/single"}));
}

// It was the end of every secure connection
TEST_F(SystemCertificateFiles, AFileThatCannotBeRead)
{
	EXPECT_EQ(1, Trusted({"/bad.crt", "/other.crt"}, {}));
	EXPECT_EQ(2, Trusted({"/bad.crt"}, {"/keys", "/single"}));
	EXPECT_EQ(-1, Trusted({"/bad.crt"}, {}));
	EXPECT_EQ(-1, Trusted({"/bad.crt", "/none.crt"}, {"/none", "/empty", "/keys"}));
}

// That is no error: a connection without verification needs none
TEST_F(SystemCertificateFiles, ASystemWithoutAny)
{
	EXPECT_EQ(0, Trusted({"/none.crt"}, {"/none"}));
	EXPECT_EQ(0, Trusted({"/none.crt"}, {"/empty", "/keys"}));
}
#endif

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
