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

#ifndef	OXTSSL_H
#define	OXTSSL_H

Boolean InitSSLCrypt();
void ShutdownSSL();

// MM-2014-02-14: [[ LibOpenSSL 1.0.1e ]] Added initialise.
void InitialiseSSL(void);

bool SSL_ciphernames(OXTListRef& r_list, OXTStringRef& r_error);
unsigned long SSLError(OXTStringRef& errbuf);
char *SSL_encode(Boolean isdecrypt, const char *ciphername,
                 const char *data, uint4 inlen,uint4 &outlen, //data to decrypt, length of that data, and pointer to descypted data length
                 const char *keystr, int4 keystrlen, Boolean ispassword, uint2 keylen,
                 const char *saltstr,  uint2 saltlen, const char *ivstr, uint2 ivlen);

bool SSL_encode(bool p_is_decrypt, OXTNameRef p_cipher, OXTStringRef p_data, OXTStringRef p_key, bool p_is_password,
				OXTStringRef p_salt, OXTStringRef p_iv, uint2 p_bit_rate, OXTStringRef &r_output, OXTStringRef &r_result, uint32_t &r_error);

bool OXTCrypt_rsa_op(bool p_encrypt, RSA_KEYTYPE p_key_type, const char *p_message_in, uint32_t p_message_in_length,
					const char *p_key, uint32_t p_key_length, const char *p_passphrase,
					char *&r_message_out, uint32_t &r_message_out_length, char *&r_result, uint32_t &r_error);

bool OXTCrypt_rsa_op(bool p_encrypt, bool p_is_public, OXTStringRef p_message_in, OXTStringRef p_key, 
					OXTStringRef p_passphrase, OXTStringRef &r_message_out, OXTStringRef &r_result, uint32_t &r_error);

// IM-2014-07-28: [[ Bug 12822 ]] Shared certificate loading function for SSL contexts.
bool OXTSSLContextLoadCertificates(SSL_CTX *p_context, OXTStringRef *r_error);

#if defined(_LINUX_SERVER)
// The file with all the certificates that the system trusts, or NULL when it has none
const char *OXTSSLGetSystemCertificateFile(void);
#endif

#if defined(TARGET_SUBPLATFORM_ANDROID)
// MM-2015-06-04: [[ MobileSockets ]] Return true if we should trust the certificates in the given SSL connection.
bool OXTSSLVerifyCertificate(SSL *ssl, OXTStringRef p_host_name, OXTStringRef &r_error);
#endif

#endif
