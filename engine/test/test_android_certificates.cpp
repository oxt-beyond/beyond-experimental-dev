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
#include "objdefs.h"
#include "parsedef.h"

#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/ssl.h>
#include <openssl/x509v3.h>

#include <stdarg.h>
#include <string.h>

// What Android's file about certificates asks for, here: Java, which says yes or no or can't be
// called, and the certificates that the server has sent
enum JavaAnswer
{
	kJavaYes,
	kJavaNo,
	kJavaNoWithoutWords,
	kJavaNotCalled,
};

static JavaAnswer s_java_answer;
static uindex_t s_java_certificates;
static STACK_OF(X509) *s_server_certificates;

static void TestAndroidEngineCall(const char *p_method, const char *p_signature, void *p_return_value, ...)
{
	if (s_java_answer == kJavaNotCalled)
		return;

	if (strcmp(p_method, "verifyCertificateChainIsTrusted") == 0)
	{
		va_list t_arguments;
		va_start(t_arguments, p_return_value);
		s_java_certificates = OXTArrayGetCount(va_arg(t_arguments, OXTArrayRef));
		va_end(t_arguments);
		*(bool *)p_return_value = s_java_answer == kJavaYes;
	}
	else
		*(OXTStringRef *)p_return_value = OXTValueRetain(s_java_answer == kJavaNo ? OXTSTR("not trusted") : kOXTEmptyString);
}

// (the header of the calls into Java needs Android's)
#define __OXT_MOBILE_ANDROID_UTIL__
#define OXTAndroidEngineCall TestAndroidEngineCall
#define SSL_get_peer_cert_chain(ssl) (s_server_certificates)
#include "../src/mblandroidcertificates.cpp"
#undef SSL_get_peer_cert_chain
#undef OXTAndroidEngineCall

static X509 *NewCertificate(EVP_PKEY *p_key)
{
	X509 *t_x509 = X509_new();
	X509_gmtime_adj(X509_getm_notBefore(t_x509), 0);
	X509_gmtime_adj(X509_getm_notAfter(t_x509), 3600);
	X509_set_pubkey(t_x509, p_key);
	X509_sign(t_x509, p_key, EVP_sha256());
	return t_x509;
}

class AndroidCertificates : public testing::Test
{
protected:
	void SetUp() override
	{
		ASSERT_TRUE(OXTInitialize());
		EVP_PKEY *t_key = EVP_PKEY_Q_keygen(NULL, NULL, "EC", "P-256");
		s_server_certificates = sk_X509_new_null();
		sk_X509_push(s_server_certificates, NewCertificate(t_key));
		sk_X509_push(s_server_certificates, NewCertificate(t_key));
		EVP_PKEY_free(t_key);
		s_java_certificates = 0;
	}

	void TearDown() override
	{
		sk_X509_pop_free(s_server_certificates, X509_free);
		s_server_certificates = NULL;
		ERR_clear_error();
		OXTFinalize();
	}
};

// What is refused, and the error of it
static void ExpectRefused(const char *p_error)
{
	OXTAutoStringRef t_error;
	EXPECT_FALSE(OXTSSLVerifyCertificate(nil, OXTSTR("example.com"), &t_error));
	ASSERT_TRUE(t_error.IsSet());
	EXPECT_TRUE(OXTStringIsEqualToCString(*t_error, p_error, kOXTCompareExact));
}

TEST_F(AndroidCertificates, JavaSays)
{
	OXTAutoStringRef t_error;
	s_java_answer = kJavaYes;
	EXPECT_TRUE(OXTSSLVerifyCertificate(nil, OXTSTR("example.com"), &t_error));
	EXPECT_EQ(2u, s_java_certificates);
	EXPECT_FALSE(t_error.IsSet());

	s_java_answer = kJavaNo;
	ExpectRefused("not trusted");

	// (the error that the dictionary has for a certificate of other hosts)
	s_java_answer = kJavaNoWithoutWords;
	ExpectRefused("application verification failure");
}

// Without an answer of Java's, nothing is trusted
TEST_F(AndroidCertificates, JavaCannotBeCalled)
{
	s_java_answer = kJavaNotCalled;
	ExpectRefused("application verification failure");
}

TEST_F(AndroidCertificates, ACertificateThatCannotBeWritten)
{
	// (without a key of its own it is none)
	sk_X509_push(s_server_certificates, X509_new());
	ASSERT_LE(i2d_X509(sk_X509_value(s_server_certificates, 2), NULL), 0);

	s_java_answer = kJavaYes;
	ExpectRefused("application verification failure");
	EXPECT_EQ(0u, s_java_certificates);
}

TEST_F(AndroidCertificates, NoneFromTheServer)
{
	STACK_OF(X509) *t_certificates = s_server_certificates;
	s_server_certificates = NULL;
	s_java_answer = kJavaYes;
	ExpectRefused("application verification failure");
	s_server_certificates = t_certificates;
}
