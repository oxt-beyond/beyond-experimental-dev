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

/* Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
   (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
   Seth Morrow (2026); its Git history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"

#include "object.h"
#include "stack.h"
#include "card.h"
#include "oxterror.h"
#include "exec.h"


#include "param.h"
#include "handler.h"
#include "util.h"
#include "osspec.h"

#include "notify.h"
#include "socket.h"
#include "socket_list.h"
#include "system.h"

#ifdef OXTSSL

#include "socket_system.h"

#include <openssl/bio.h>
#include <openssl/err.h>
#include <openssl/rand.h>
#include <openssl/ssl.h>
#include <openssl/x509v3.h>

#include "oxtssl.h"

// (Android has its own check of a certificate)
#if !defined(TARGET_SUBPLATFORM_ANDROID)
static long post_connection_check(SSL *ssl, char *host, bool p_is_client = false);
static int verify_callback(int ok, X509_STORE_CTX *store);
#endif

Boolean OXTSocket::sslinited = False;

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: OpenSSL has one queue of errors for all connections, and
// SSL_get_error takes whatever is in it for an error of the connection that it
// is asked about. So each call that it is asked about starts with an empty
// queue (ERR_clear_error), and what such a call left there is kept with the
// socket until the script is told. In LiveCode (and OXT-Beyond up to 0.2.9) a
// server that closed the connection without saying so first, as many do, or
// whose certificate was refused, made another connection fail, with its error.

// Keeps what OpenSSL says of the call that has just failed. The first error is
// the reason of those after it, so that one stays.
void OXTSocket::sslkeeperror()
{
	unsigned long t_code;
	t_code = ERR_get_error();
	if (t_code == 0 || sslerror.IsSet())
		return;

	char t_text[256];
	ERR_error_string_n(t_code, t_text, sizeof(t_text));
	/* UNCHECKED */ OXTStringCreateWithCString(t_text, &sslerror);
}

// What OXTSocket::write does when the write is to be encrypted.
int4 OXTSocket::sslwrite(const char *buffer, uint4 towrite)
{
	int4 rc = 0;
	// OXT-Beyond: a connection whose handshake failed (the peer's
	// certificate or its host name was refused) carries nothing more,
	// whoever asks. See OXTSocket::readsome.
	if (sslstate & SSTATE_FATALERROR)
	{
		errno = EPIPE;
		return -1;
	}
	sslstate &= ~SSTATE_RETRYWRITE;
	// OXT-Beyond: hold a write back only while the handshake has not
	// finished. A read that ended with SSL_ERROR_WANT_READ (the
	// SSTATE_RETRYREAD flag) is no reason to: OpenSSL lets SSL_write
	// run while an SSL_read waits for the rest of a record, and the
	// flag is cleared only by the next read, which comes only when the
	// peer sends more. LiveCode (and so OXT-Beyond up to 0.2.7) waited
	// here too, so when a server sent a record with no data for the
	// script after the handshake (TLS 1.3 session tickets, which Go
	// servers such as Caddy send with their side of the handshake), and
	// the engine read it before writing the request queued behind the
	// handshake, the request was never sent: the server waited for it
	// and libURL timed out ("socket timeout", issue #461).
	// tools/ci/tls_write_check.py holds this.
#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)

	if (sslstate & SSTATE_RETRYCONNECT)
	{
#else
	if (sslstate & (SSTATE_RETRYCONNECT | SSTATE_RETRYACCEPT))
	{
#endif
		if (sslstate & SSTATE_RETRYCONNECT)
		{
			if (!sslconnect())
			{
				errno = EPIPE;
				return -1;
			}
#ifndef _WINDOWS
			else if (sslstate & SSTATE_RETRYACCEPT)
			{
				if (!sslaccept())
					return -1;
			}
#endif
		}
		//for write which requires read...if read is available return and wait for write again
		errno =  EAGAIN;
		return -1;
	}
	if (!_ssl_conn)
		return 0;

	ERR_clear_error();
	// (OpenSSL counts with an int. What is left is written the next time.)
	rc = SSL_write(_ssl_conn, buffer, (int)OXTMin(towrite, (uint4)INT32_MAX));

	if (rc < 0)
	{
		errno = SSL_get_error(_ssl_conn, rc);
		if ((errno != SSL_ERROR_WANT_READ) && (errno != SSL_ERROR_WANT_WRITE))
		{
			sslkeeperror();
			errno = EPIPE;
			return rc;
		}
		else
		{
			if (errno == SSL_ERROR_WANT_WRITE)
				setselect(BIONB_TESTWRITE);
			else if (errno == SSL_ERROR_WANT_READ)
				setselect(BIONB_TESTREAD);
			sslstate |=  SSTATE_RETRYWRITE;
			errno =  EAGAIN;
		}
	}
	return rc;
}

// What OXTSocket::read does when the read is encrypted.
int4 OXTSocket::sslread(char *buffer, uint4 toread)
{
	// OXT-Beyond: as in OXTSocket::sslwrite, nothing is read from a
	// connection whose handshake failed.
	if (sslstate & SSTATE_FATALERROR)
	{
		errno = EPIPE;
		return -1;
	}
	// Nor from one that is still being made. (On Windows and macOS the handshake
	// failed for good then, so a `read` right after `open secure socket` closed the
	// connection before it was there.)
	if (!connected)
	{
		errno = EAGAIN;
		return -1;
	}
	sslstate &= ~SSTATE_RETRYREAD;
#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)

	if (sslstate & SSTATE_RETRYCONNECT || sslstate & SSTATE_RETRYWRITE)
	{
#else
	if (sslstate & SSLRETRYFLAGS)
	{
#endif
		if (sslstate & SSTATE_RETRYCONNECT)
		{
			if (!sslconnect())
				return -1;
		}
#ifndef _WINDOWS
		else  if (sslstate & SSTATE_RETRYACCEPT)
			if (!sslaccept())
				return -1;
#endif
		//for read which requires write return and wait for read again
		errno =  EAGAIN;
		return -1;
	}

	if (!_ssl_conn)
		return 0;
	ERR_clear_error();
	int4 rc = SSL_read(_ssl_conn, buffer, toread);
	if (rc < 0)
	{
		int err;
		err = SSL_get_error(_ssl_conn, rc);
		if ((err != SSL_ERROR_WANT_READ) && (err != SSL_ERROR_WANT_WRITE))
		{
			sslkeeperror();
			errno = err;
			return rc;
		}
		else
		{
			if (err == SSL_ERROR_WANT_WRITE)
				setselect(BIONB_TESTWRITE);
			else if (err == SSL_ERROR_WANT_READ)
				setselect(BIONB_TESTREAD);
			sslstate |=  SSTATE_RETRYREAD;
			errno =  EAGAIN;
		}
	}
	return rc;
}

// What the script is told, or NULL when there was no error.
char *OXTSocket::sslgraberror()
{
	if (!sslinited)
		return strclone("cannot load SSL library");
	if (!sslerror.IsSet())
		return NULL;

	OXTAutoStringRefAsCString t_error;
	/* UNCHECKED */ t_error.Lock(*sslerror);
	sslerror.Reset();
	return strclone(*t_error);
}

Boolean OXTSocket::sslinit()
{

	if (!sslinited)
	{

		if (!InitSSLCrypt())
			return False;

		sslinited = True;
	}
	return sslinited;
}

Boolean OXTSocket::initsslcontext()
{
	if (!sslinit())
		return False;
	if (_ssl_context)
		return True;
	
	bool t_success = true;
	
	ERR_clear_error();
	t_success = NULL != (_ssl_context = SSL_CTX_new(TLS_method()));
	
	if (t_success)
		t_success = OXTSSLContextLoadCertificates(_ssl_context, &(&sslerror));
	
	if (t_success)
	{
#if defined(TARGET_SUBPLATFORM_ANDROID)
        // MM-2015-06-04: [[ MobileSockets ]] Since iOS and Android don't expose the root certificates directly, we can't use OpenSSL's verification routines.
        //   Instead we'll do it ourselves using the OS APIs.
        SSL_CTX_set_verify(_ssl_context, SSL_VERIFY_NONE, NULL);
#else
        SSL_CTX_set_verify(_ssl_context, sslverify? SSL_VERIFY_PEER: SSL_VERIFY_NONE,verify_callback);
        SSL_CTX_set_verify_depth(_ssl_context, 9);
#endif
	}
	else
		sslkeeperror();
	return t_success;
}

// The host of a socket, whose name is "host:port|id", for the engine and for OpenSSL.
// False when there is no memory for it.
static bool ssl_copy_host(OXTNameRef p_name, OXTStringRef& r_host, char*& r_host_cstring)
{
	OXTStringRef t_name;
	t_name = OXTNameGetString(p_name);

	uindex_t t_end;
	if (!OXTStringFirstIndexOfChar(t_name, ':', 0, kOXTCompareExact, t_end) &&
			!OXTStringFirstIndexOfChar(t_name, '|', 0, kOXTCompareExact, t_end))
		t_end = OXTStringGetLength(t_name);

	OXTAutoStringRef t_host;
	if (!OXTStringCopySubstring(t_name, OXTRangeMake(0, t_end), &t_host) ||
			!OXTStringConvertToCString(*t_host, r_host_cstring))
		return false;
	r_host = t_host.Take();
	return true;
}

// OpenSSL's part of the secure connection of p_socket, which starts the handshake or,
// with p_accepts, answers it. NULL when there is no memory for it.
static SSL *ssl_create_connection(SSL_CTX *p_context, OXTSocket *p_socket, bool p_accepts)
{
	SSL *t_connection;
	t_connection = SSL_new(p_context);
	if (t_connection == NULL)
		return NULL;

	// (these two say nothing when they fail, but there is an error then)
	ERR_clear_error();
	if (p_accepts)
		SSL_set_accept_state(t_connection);
	else
		SSL_set_connect_state(t_connection);

	if (ERR_peek_error() != 0 || SSL_set_fd(t_connection, p_socket->fd) == 0 ||
			SSL_set_app_data(t_connection, p_socket) == 0) // for verify_callback
	{
		SSL_free(t_connection);
		return NULL;
	}
	return t_connection;
}

Boolean OXTSocket::sslconnect()
{
	sslstate &= ~(SSTATE_RETRYCONNECT | SSTATE_AWAITANSWER);
	if (!initsslcontext())
	{
		// OXT-Beyond: as final as a handshake that has failed. (It was not. A
		// read that found out first kept it to itself, and a write after that
		// one was tried for ever.)
		sslstate |= SSTATE_FATALERROR;
		errno = EPIPE;
		return False;
	}

	// Setup for SSL. The peer's certificate is verified during the handshake
	// when sslverify is set (initsslcontext() sets SSL_VERIFY_PEER), and its
	// host name is checked after it (post_connection_check()).

	if (!_ssl_conn)
	{
		_ssl_conn = ssl_create_connection(_ssl_context, this, false);
		if (_ssl_conn == NULL)
		{
			sslkeeperror();
			sslstate |= SSTATE_FATALERROR;
			errno = EPIPE;
			return False;
		}
	}

    // MM-2014-06-13: [[ Bug 12567 ]] If an end host has been specified, verify against that.
    //   Otherwise, use the socket name as before.
    OXTAutoStringRef t_hostname;
    OXTAutoMallocPointer<char> t_host;
    if (!ssl_copy_host(!OXTNameIsEmpty(endhostname) ? endhostname : name, &t_hostname, &t_host))
    {
        sslstate |= SSTATE_FATALERROR;
        errno = EPIPE;
        return False;
    }

    // Let the SSL lib know the host we are trying to connect to, ensuring any SNI servers
    // send the correct certificate during the handshake
    SSL_set_tlsext_host_name(_ssl_conn, *t_host);
    
	// Start the SSL connection

	// MW-2005-02-17: Implement the post-connection check suggested by the SSL Book.
	//	The implementation takes the hostname from the string used to open the
	//	socket.
	ERR_clear_error();
	int4 rc = SSL_connect(_ssl_conn);
	if (rc == 1)
	{
		if (sslverify)
		{
#if defined(TARGET_SUBPLATFORM_ANDROID)
            // MM-2015-06-04: [[ MobileSockets ]] On the mobile platforms we verify the certificate ourselves rather than using OpenSSL
            if (!OXTSSLVerifyCertificate(_ssl_conn, *t_hostname, &sslerror))
            {
                sslstate |= SSTATE_FATALERROR;
                errno = EPIPE;
                return False;
            }
#else
            rc = post_connection_check(_ssl_conn, *t_host);
            
            if (rc != X509_V_OK)
            {
                /* UNCHECKED */ OXTStringCreateWithCString(X509_verify_cert_error_string(rc), &sslerror);
                // OXT-Beyond: SSL_connect has finished, so the connection
                // would carry data if anything read or wrote it again; the
                // flag makes the refusal final (OXTSocket::readsome).
                sslstate |= SSTATE_FATALERROR;
                errno = EPIPE;
                return False;
            }
#endif
		}

		sslstate |= SSTATE_CONNECTED;
		setselect(BIONB_TESTREAD | BIONB_TESTWRITE);
		return True;
	}

	errno = SSL_get_error(_ssl_conn, rc);
	if ((errno != SSL_ERROR_WANT_READ) && (errno != SSL_ERROR_WANT_WRITE))
	{
		int t_ssl_error;
		t_ssl_error = errno;
		sslkeeperror();
		errno = t_ssl_error;
		sslstate |= SSTATE_FATALERROR;
		return False;
	}
	else
	{
		sslstate |= SSTATE_RETRYCONNECT;

		if (errno == SSL_ERROR_WANT_READ)
		{
			sslstate |= SSTATE_AWAITANSWER;
			setselect(BIONB_TESTREAD);
		}
		else
			setselect(BIONB_TESTREAD | BIONB_TESTWRITE);

		return True;
	}
}


// The system checks a certificate on Android, and OpenSSL with these elsewhere.
#if !defined(TARGET_SUBPLATFORM_ANDROID)

// MW-2005-02-17: Temporary routines for matching the identity of an SSL
//  certificate.
static bool ssl_match_component(const char *p_pattern_start, const char *p_pattern_end, const char *p_string_start, const char *p_string_end)
{
	const char *t_pattern;
	const char *t_string;

	for(t_pattern = p_pattern_start, t_string = p_string_start; t_pattern != p_pattern_end && t_string != p_string_end && *t_string == *t_pattern; ++t_pattern, ++t_string)
		;

	if (t_string == p_string_end && t_pattern == p_pattern_end)
		return true;

	if (t_pattern == p_pattern_end || *t_pattern != '*')
		return false;

	if (t_string == p_string_end || t_pattern + 1 == p_pattern_end)
		return true;

	do
	{
		if (ssl_match_component(t_pattern + 1, p_pattern_end, t_string, p_string_end))
			return true;
		++t_string;
	}
	while(t_string != p_string_end);

	return false;
}

static bool ssl_match_identity(const char *p_pattern, const char *p_string)
{
	const char *t_next_pattern, *t_next_string;

	do
	{
		t_next_pattern = strchr(p_pattern, '.');
		if (t_next_pattern == NULL)
			t_next_pattern = p_pattern + strlen(p_pattern);
		else
			t_next_pattern += 1;

		t_next_string = strchr(p_string, '.');
		if (t_next_string == NULL)
			t_next_string = p_string + strlen(p_string);
		else
			t_next_string += 1;

		if (!ssl_match_component(p_pattern, t_next_pattern, p_string, t_next_string))
			return false;

		p_pattern = t_next_pattern;
		p_string = t_next_string;
	}
	while(*p_pattern != '\0' && *p_string != '\0');

	return *p_pattern == *p_string;
}

// OXT-Beyond: whether p_name, a name that a certificate gives, is p_host's. One
// with a zero byte in it is nobody's: it was compared up to there only, so that
// "bank.example\0.other.example" passed for "bank.example".
static bool ssl_match_name(const void *p_name, int p_length, const char *p_host)
{
	char t_name[256];
	if (p_length <= 0 || p_length >= (int)sizeof(t_name) || memchr(p_name, 0, p_length) != NULL)
		return false;
	memcpy(t_name, p_name, p_length);
	t_name[p_length] = '\0';

	return ssl_match_identity(t_name, p_host);
}

// OXT-Beyond: whether p_cert was made for the host p_host. The names that count
// are its DNS names, its addresses and its common name; r_names_a_host is false
// when it has none of them. OpenSSL is asked first (for it "A" is "a", and it
// knows addresses), then ssl_match_identity, as always here: it takes a few
// wildcards that OpenSSL does not.
static bool ssl_certificate_is_for(X509 *p_cert, const char *p_host, bool &r_has_common_name, bool &r_names_a_host)
{
	bool t_is_for;
	t_is_for = X509_check_ip_asc(p_cert, p_host, 0) == 1;

	// "example.com." is "example.com"
	size_t t_length;
	t_length = strlen(p_host);
	if (t_length > 1 && p_host[t_length - 1] == '.')
		t_length--;
	if (!t_is_for && t_length > 0)
		t_is_for = X509_check_host(p_cert, p_host, t_length, X509_CHECK_FLAG_ALWAYS_CHECK_SUBJECT, NULL) == 1;

	char t_common_name[256];
	int t_common_name_length;
	t_common_name_length = X509_NAME_get_text_by_NID(X509_get_subject_name(p_cert), NID_commonName,
			t_common_name, sizeof(t_common_name));
	r_has_common_name = t_common_name_length > 0;
	r_names_a_host = r_has_common_name;
	if (ssl_match_name(t_common_name, t_common_name_length, p_host))
		t_is_for = true;

	STACK_OF(GENERAL_NAME) *t_alt_names;
	int t_idx;
	t_idx = -1;
	while (NULL != (t_alt_names = (STACK_OF(GENERAL_NAME)*)X509_get_ext_d2i(p_cert, NID_subject_alt_name, NULL, &t_idx)))
	{
		for (int32_t i = 0; i < sk_GENERAL_NAME_num(t_alt_names); i++)
		{
			GENERAL_NAME *t_name = sk_GENERAL_NAME_value(t_alt_names, i);
			if (t_name->type == GEN_DNS || t_name->type == GEN_IPADD)
				r_names_a_host = true;
			if (t_name->type == GEN_DNS &&
					ssl_match_name(ASN1_STRING_get0_data(t_name->d.ia5), ASN1_STRING_length(t_name->d.ia5), p_host))
				t_is_for = true;
		}
		GENERAL_NAMES_free(t_alt_names);
	}

	return t_is_for;
}

// OXT-Beyond: whether p_cert is its own issuer. Such a certificate passes the
// verification of a connection only when it is itself among the trusted ones
// (the sslCertificates, or the system's).
static bool ssl_is_own_issuer(X509 *p_cert)
{
	char t_subject[1024], t_issuer[1024];
	return X509_NAME_oneline(X509_get_subject_name(p_cert), t_subject, sizeof(t_subject)) != NULL &&
			X509_NAME_oneline(X509_get_issuer_name(p_cert), t_issuer, sizeof(t_issuer)) != NULL &&
			strcmp(t_subject, t_issuer) == 0;
}

// MW-2005-02-17: Integrated standard SSL post connection check logic.
//
// OXT-Beyond: one of the names of the certificate has to be the host's. A
// certificate with other names was refused only when it also had a common name,
// which a certificate need not have, so that one made for any host passed for
// every host. Two things are as they were:
// - a certificate that names no host passes when it is its own issuer: the
//   script (or the computer) then trusts this very certificate. openssl makes
//   such a one when every question is answered with the Enter key;
// - the certificate of a client (p_is_client), which seldom names the address
//   that the client connects from, is refused only for its common name.
static long post_connection_check(SSL *ssl, char *host, bool p_is_client)
{
	X509 *cert;
	cert = host != NULL ? SSL_get1_peer_certificate(ssl) : NULL;
	if (cert == NULL)
		return X509_V_ERR_APPLICATION_VERIFICATION;

	bool t_has_common_name, t_names_a_host, t_ok;
	t_ok = ssl_certificate_is_for(cert, host, t_has_common_name, t_names_a_host);
	if (!t_ok && !t_names_a_host)
		t_ok = ssl_is_own_issuer(cert);
	if (!t_ok && p_is_client)
		t_ok = !t_has_common_name;

	X509_free(cert);
	return t_ok ? SSL_get_verify_result(ssl) : X509_V_ERR_APPLICATION_VERIFICATION;
}

#endif // !TARGET_SUBPLATFORM_ANDROID

Boolean OXTSocket::sslaccept()
{
	if (!initsslcontext())
	{
		sslstate |= SSTATE_FATALERROR;
		errno = EPIPE;
		return False;
	}

	// Setup for SSL. As in sslconnect(), the peer's certificate is verified
	// when sslverify is set.

	if (!_ssl_conn)
	{
		_ssl_conn = ssl_create_connection(_ssl_context, this, true);
		if (_ssl_conn == NULL)
		{
			sslkeeperror();
			sslstate |= SSTATE_FATALERROR;
			errno = EPIPE;
			return False;
		}
	}

	// Start the SSL connection

	// MW-2005-02-17: Implement the post-connection check suggested by the SSL Book.
	//	The implementation takes the hostname from the string used to open the
	//	socket.
	sslstate &= ~SSTATE_RETRYACCEPT;
	ERR_clear_error();
	int4 rc = SSL_accept(_ssl_conn);
	if (rc == 1)
	{
		if (sslverify)
		{
			OXTAutoStringRef t_hostname;
			OXTAutoMallocPointer<char> t_host;
			if (!ssl_copy_host(name, &t_hostname, &t_host))
			{
				sslstate |= SSTATE_FATALERROR;
				errno = EPIPE;
				return False;
			}

#if defined(TARGET_SUBPLATFORM_ANDROID)
            // MM-2015-06-04: [[ MobileSockets ]] On the mobile platforms we verify the certificate ourselves rather than using OpenSSL
            if (!OXTSSLVerifyCertificate(_ssl_conn, *t_hostname, &sslerror))
            {
                sslstate |= SSTATE_FATALERROR;
                errno = EPIPE;
                return False;
            }
#else
			rc = post_connection_check(_ssl_conn, *t_host, true);

			if (rc != X509_V_OK)
			{
				sslstate |= SSTATE_FATALERROR;
				errno = EPIPE;
				return False;
			}
#endif
		}

		sslstate |= SSTATE_CONNECTED;
		setselect(BIONB_TESTREAD|BIONB_TESTWRITE);
		return True;
	}

	errno = SSL_get_error(_ssl_conn, rc);
	if ((errno != SSL_ERROR_WANT_READ) && (errno != SSL_ERROR_WANT_WRITE))
	{
		int t_ssl_error;
		t_ssl_error = errno;
		sslkeeperror();
		errno = t_ssl_error;
		sslstate |= SSTATE_FATALERROR;
		return False;
	}
	else
	{
		sslstate |= SSTATE_RETRYACCEPT;
		if (errno == SSL_ERROR_WANT_WRITE)
			setselect(BIONB_TESTWRITE);
		else if (errno == SSL_ERROR_WANT_READ)
			setselect(BIONB_TESTWRITE);
		return True;
	}
}

void OXTSocket::sslclose()
{
	if (_ssl_context)
	{
		if (_ssl_conn && (sslstate & SSTATE_CONNECTED))
			SSL_shutdown(_ssl_conn);
		SSL_free(_ssl_conn);
		SSL_CTX_free(_ssl_context);
		_ssl_context = NULL;
		_ssl_conn = NULL;
		sslstate = SSTATE_NONE;
	}
}

// Keeps what is wrong with a certificate for the script of the socket that it was
// sent to. A connection "without verification" takes it, so there it is no error:
// it was told as the reason when such a connection failed later.
#if !defined(TARGET_SUBPLATFORM_ANDROID)
static int verify_callback(int ok, X509_STORE_CTX *store)
{
	if (!ok)
	{
		SSL *t_connection = (SSL *)X509_STORE_CTX_get_ex_data(store, SSL_get_ex_data_X509_STORE_CTX_idx());
		OXTSocket *t_socket = (OXTSocket *)SSL_get_app_data(t_connection);
		if (!t_socket->sslverify)
			return ok;

		X509 *cert = X509_STORE_CTX_get_current_cert(store);
		int  depth = X509_STORE_CTX_get_error_depth(store);
		int  err = X509_STORE_CTX_get_error(store);

		// (an error that is of the certificates together has none of its own)
		char t_issuer[256], t_subject[256];
		if (X509_NAME_oneline(cert != NULL ? X509_get_issuer_name(cert) : NULL, t_issuer, sizeof(t_issuer)) == NULL)
			t_issuer[0] = '\0';
		if (X509_NAME_oneline(cert != NULL ? X509_get_subject_name(cert) : NULL, t_subject, sizeof(t_subject)) == NULL)
			t_subject[0] = '\0';

		OXTAutoStringRef t_message;
		if (OXTStringFormat(&t_message, "-Error with certificate at depth: %i\n  issuer   = %s\n  subject  = %s\n  err %i:%s\n",
				depth, t_issuer, t_subject, err, X509_verify_cert_error_string(err)))
			t_socket->sslerror.Reset(*t_message);
	}

	return ok;
}
#endif

#endif

////////////////////////////////////////////////////////////////////////////////
