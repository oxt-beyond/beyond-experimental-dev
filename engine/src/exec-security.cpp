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
   Seth Morrow (2026) and Stam Kapetanakis (2026); its Git history and
   CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"

#include "util.h"
#include "oxtssl.h"

#include "exec.h"
#include "network-settings.h"
#include "nomemory.h"

#include "stacksecurity.h"
#include "osspec.h"
#include "socket_list.h"

////////////////////////////////////////////////////////////////////////////////

void OXTSecurityEvalEncrypt(OXTExecContext& ctxt, OXTStringRef p_source, OXTStringRef& r_dest)
{
	if (OXTStackSecurityEncryptString(p_source, r_dest))
		return;

	ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTSecurityEvalCipherNames(OXTExecContext& ctxt, OXTStringRef& r_names)
{
	OXTAutoListRef t_list;
	OXTAutoStringRef t_error;

	// OXT-Beyond: also with the ciphers alone, as the web engine has them
	// (sysdefs.h)
#if defined(OXTSSL) || defined(OXTSSL_CRYPTO)
	if (SSL_ciphernames(&t_list, &t_error))
	{
		if (*t_error != nil)
			ctxt.SetTheResultToValue(*t_error);
		if (OXTListCopyAsString(*t_list, r_names))
			return;
	}
#endif /* OXTSSL */

	ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTSecurityEvalRandomBytes(OXTExecContext& ctxt, uinteger_t p_byte_count, OXTDataRef& r_bytes)
{
	// OXT-Beyond: the bytes come from the system's own cryptographic source
	// (OXTSRandomData in libfoundation: arc4random_buf, /dev/urandom,
	// CryptGenRandom...), never from OpenSSL, so randomBytes no longer
	// needs the security library and no longer throws when it cannot be
	// loaded (a standalone built without it). From HyperXTalk (Stam
	// Kapetanakis, pull request #590, "Stop randomBytes depending on the
	// security library")
	if (OXTSRandomData (p_byte_count, r_bytes))
	{
		ctxt.SetTheResultToEmpty();
		return;
	}
	
	if (OXTNoMemoryIsWhy())
	{
		ctxt.Throw();
		return;
	}

	// (What failed here without a value for the script ended the engine)
	r_bytes = OXTValueRetain(kOXTEmptyData);
	ctxt.SetTheResultToCString("error: could not get random bytes");
}

////////////////////////////////////////////////////////////////////////////////

void OXTSecurityExecRsaOperation(OXTExecContext& ctxt, bool p_is_decrypt, OXTStringRef p_data, bool p_is_public, OXTStringRef p_key, OXTStringRef p_passphrase)
{
	ctxt . SetTheResultToEmpty();
	
	OXTAutoStringRef t_rsa_out;
	OXTAutoStringRef t_result;
	uint32_t t_error;
	if (OXTCrypt_rsa_op(!p_is_decrypt, p_is_public, p_data, p_key, p_passphrase, &t_rsa_out, &t_result, t_error))
		ctxt . SetItToValue(*t_rsa_out);
	else
	{
		if (*t_result != NULL)
			ctxt . SetTheResultToValue(*t_result);
		else
		{
			ctxt . LegacyThrow((Exec_errors)t_error);
			return;
		}
	}
}

void OXTSecurityExecRsaEncrypt(OXTExecContext& ctxt, OXTStringRef p_data, bool p_is_public, OXTStringRef p_key, OXTStringRef p_passphrase)
{
	OXTSecurityExecRsaOperation(ctxt, false, p_data, p_is_public, p_key, p_passphrase);
}

void OXTSecurityExecRsaDecrypt(OXTExecContext& ctxt, OXTStringRef p_data, bool p_is_public, OXTStringRef p_key, OXTStringRef p_passphrase)
{
	OXTSecurityExecRsaOperation(ctxt, true, p_data, p_is_public, p_key, p_passphrase);
}

void OXTSecurityExecBlockOperation(OXTExecContext& ctxt, bool p_is_decrypt, OXTStringRef p_data, OXTNameRef p_cipher, OXTStringRef p_key, bool p_is_password, OXTStringRef p_salt, OXTStringRef p_iv, uint2 p_bit_rate)
{
	ctxt . SetTheResultToEmpty();
	
	OXTAutoStringRef t_output;
	OXTAutoStringRef t_result;

	// OXT-Beyond: set, for an error that SSL_encode has neither a text nor a
	// number for (it was whatever number was in memory)
	uint32_t t_error = EE_OPEN_BADNAME;

	if (SSL_encode(p_is_decrypt, p_cipher, p_data, p_key, p_is_password, p_salt, p_iv, p_bit_rate, &t_output, &t_result, t_error))
		ctxt . SetItToValue(*t_output);
	else
	{
		if (*t_result != NULL)
			ctxt . SetTheResultToValue(*t_result);
		else
		{
			ctxt . LegacyThrow((Exec_errors)t_error);
			return;
		}
	}
}

void OXTSecurityExecBlockEncryptWithPassword(OXTExecContext& ctxt, OXTStringRef p_data, OXTNameRef p_cipher, OXTStringRef p_password, OXTStringRef p_salt, OXTStringRef p_iv, uint2 p_bit_rate)
{
	OXTSecurityExecBlockOperation(ctxt, false, p_data, p_cipher, p_password, true, p_salt, p_iv, p_bit_rate);
}

void OXTSecurityExecBlockEncryptWithKey(OXTExecContext& ctxt, OXTStringRef p_data, OXTNameRef p_cipher, OXTStringRef p_key, OXTStringRef p_iv, uint2 p_bit_rate)
{
	OXTSecurityExecBlockOperation(ctxt, false, p_data, p_cipher, p_key, false, nil, p_iv, p_bit_rate);
}

void OXTSecurityExecBlockDecryptWithPassword(OXTExecContext& ctxt, OXTStringRef p_data, OXTNameRef p_cipher, OXTStringRef p_password, OXTStringRef p_salt, OXTStringRef p_iv, uint2 p_bit_rate)
{
	OXTSecurityExecBlockOperation(ctxt, true, p_data, p_cipher, p_password, true, p_salt, p_iv, p_bit_rate);
}

void OXTSecurityExecBlockDecryptWithKey(OXTExecContext& ctxt, OXTStringRef p_data, OXTNameRef p_cipher, OXTStringRef p_key, OXTStringRef p_iv, uint2 p_bit_rate)
{
	OXTSecurityExecBlockOperation(ctxt, true, p_data, p_cipher, p_key, false, nil, p_iv, p_bit_rate);
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: the sslCertificates are none as the engine starts
void OXTSecurityInitialize(void)
{
	OXTSecurityTakeSslCertificates(nil);
}

void OXTSecurityFinalize(void)
{
	OXTSecurityTakeSslCertificates(nil);
}

void OXTSecurityGetSslCertificates(OXTExecContext& ctxt, OXTStringRef& r_value)
{
	if (OXTStringCreateWithCString(OXTSecuritySslCertificates(), r_value))
		return;

	ctxt . Throw();
}

void OXTSecuritySetSslCertificates(OXTExecContext& ctxt, OXTStringRef p_value)
{
    char* t_value;
    if (!OXTStringConvertToCString(p_value, t_value))
    {
        ctxt . Throw();
        return;
    }
	OXTSecurityTakeSslCertificates(t_value);
}

void OXTSecurityExecSecureSocket(OXTExecContext& ctxt, OXTNameRef p_socket, bool p_secure_verify, OXTNameRef p_end_hostname)
{
    uindex_t t_index;
	if (IO_findsocket(p_socket, t_index))
	{
		OXTS_secure_socket(OXTsockets[t_index], p_secure_verify, p_end_hostname);
		ctxt . SetTheResultToEmpty();
        return;
	}
    
    ctxt . SetTheResultToStaticCString("socket is not open");
}
