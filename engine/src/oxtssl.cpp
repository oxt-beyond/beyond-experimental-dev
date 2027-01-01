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

#include "param.h"
#include "oxterror.h"
#include "nomemory.h"

#include "util.h"
#include "object.h"
#include "mode.h"

#include "network-settings.h"
#include "system.h"
#include "osspec.h"

#include "license.h"

// OXT-Beyond: in this file, which holds both, the ciphers of an engine that
// has no SSL sockets (OXTSSL_CRYPTO, sysdefs.h) are built as OXTSSL's. Its
// certificate functions are built too, and nothing calls them.
#if defined(OXTSSL_CRYPTO) && !defined(OXTSSL)
#define OXTSSL
#endif

#ifdef OXTSSL
#include <openssl/core_dispatch.h>
#include <openssl/evp.h>
#include <openssl/err.h>
#include <openssl/params.h>
#include <openssl/pem.h>
#include <openssl/provider.h>
#include <openssl/rand.h>
#include <openssl/rsa.h>
#include <openssl/ssl.h>
#include <openssl/x509v3.h>
#endif

#include "oxtssl.h"
#ifdef OXTSSL
#include "systemcertificates.h"
#endif

////////////////////////////////////////////////////////////////////////////////

extern "C" int initialise_weak_link_crypto(void);
extern "C" int initialise_weak_link_ssl(void);
extern "C" void finalise_weak_link_crypto(void);
extern "C" void finalise_weak_link_ssl(void);

////////////////////////////////////////////////////////////////////////////////

static Boolean cryptinited = False;

#if defined(OXTSSL) && (defined(TARGET_PLATFORM_MACOS_X) || defined(_WIN32))
// IM-2014-07-28: [[ Bug 12822 ]] OS-specified root certificates
static STACK_OF(X509) *s_ssl_system_root_certs;
// IM-2014-07-28: [[ Bug 12822 ]] OS-specified CRLs
static STACK_OF(X509_CRL) *s_ssl_system_crls;
#endif

Boolean load_crypto_symbols()
{
#ifdef OXTSSL

// MW-2009-07-21: Weakly link only on non-MacOSX platforms.
// OXT-Beyond: and not on the web, whose engine links OpenSSL into itself
// because a browser loads no libraries (engine/kernel.gyp)
#if !defined(_SERVER) && !defined(__EMSCRIPTEN__)
	if (!initialise_weak_link_crypto())
		return False;
	if (!initialise_weak_link_ssl())
		return False;
#else
	return True;
#endif

	return True;
#else
	return False;
#endif
}




Boolean InitSSLCrypt()
{
	if (!cryptinited)
	{
		if (!load_crypto_symbols())
			return False;

#ifdef OXTSSL
        // OXT-Beyond: with the settings of the file that OPENSSL_CONF names, or with
        // none. OpenSSL also looks for a file in the folder that it was built for,
        // which means nothing on the computer that this runs on.
        if (getenv("OPENSSL_CONF") == NULL)
            OPENSSL_init_crypto(OPENSSL_INIT_NO_LOAD_CONFIG, NULL);
        OPENSSL_init_ssl(0, NULL);

        // OXT-Beyond: OpenSSL 3 keeps the older ciphers that encrypt and
        // the cipherNames have always offered (bf, cast5, des, rc2, rc4,
        // idea, seed) in its "legacy" provider. It is built into
        // revsecurity (no-module), but not loaded by default. Loading a
        // provider by name stops the "default" one from loading on its
        // own, so that one is loaded too.
        // (Where there was no memory for one, the next call tries again.)
        bool t_has_legacy = OSSL_PROVIDER_load(NULL, "legacy") != NULL;
        bool t_has_default = OSSL_PROVIDER_load(NULL, "default") != NULL;
        cryptinited = t_has_legacy && t_has_default;
#endif

	}
	return True;
}

unsigned long SSLError(OXTStringRef& errbuf)
{
	if (!InitSSLCrypt())
	{
		errbuf = OXTValueRetain(OXTSTR("ssl library not found"));
		return 0;
	}
#ifdef OXTSSL
	unsigned long ecode = ERR_get_error();

    // SN-2015-07-02: [[ Bug 15568 ]] Mis-translation to StringRef from 6.7:
    //  errbuf won't be nil, but will always be empty though.
    if (ecode)
    {
        char t_errbuf[256];
        ERR_error_string_n(ecode, t_errbuf, sizeof(t_errbuf));
        OXTMust(OXTStringCreateWithCString(t_errbuf, errbuf));
    }
    else
        errbuf = OXTValueRetain(kOXTEmptyString);

	return ecode;
#else
    // SN-2015-07-02: [[ Bug 15568 ]] We don't let errbuf unset.
    errbuf = OXTValueRetain(kOXTEmptyString);
	return 0;
#endif
}

#ifdef OXTSSL
// A public key as PKCS#1 has it ("RSA PUBLIC KEY": the two numbers alone, without
// the name of their kind), or nil
static EVP_PKEY *read_pkcs1_public_key(const char *p_data, uint32_t p_length, char *p_passphrase)
{
	BIO *t_bio = BIO_new_mem_buf(p_data, p_length);
	if (t_bio == NULL)
		return NULL;

	EVP_PKEY *t_key = NULL;
	unsigned char *t_der = NULL;
	long t_der_length = 0;
	if (PEM_bytes_read_bio(&t_der, &t_der_length, NULL, PEM_STRING_RSA_PUBLIC, t_bio, NULL, p_passphrase))
	{
		const unsigned char *t_numbers = t_der;
		t_key = d2i_PublicKey(EVP_PKEY_RSA, NULL, &t_numbers, t_der_length);
		OPENSSL_free(t_der);
	}

	BIO_free(t_bio);
	return t_key;
}

// The RSA key with the numbers of one that is for RSA-PSS, or nil. Such a key is for
// signatures of a newer kind, and OpenSSL 3 does nothing else with it. "encrypt" and
// "decrypt" have always taken its numbers for those of any other RSA key.
static EVP_PKEY *rsa_key_of_pss_key(EVP_PKEY *p_key)
{
	OSSL_PARAM *t_numbers = NULL;
	if (!EVP_PKEY_todata(p_key, OSSL_KEYMGMT_SELECT_KEYPAIR, &t_numbers))
		return NULL;

	EVP_PKEY *t_key = NULL;
	EVP_PKEY_CTX *t_context = EVP_PKEY_CTX_new_from_name(NULL, "RSA", NULL);
	if (t_context == NULL ||
		EVP_PKEY_fromdata_init(t_context) <= 0 ||
		EVP_PKEY_fromdata(t_context, &t_key, EVP_PKEY_KEYPAIR, t_numbers) <= 0)
		t_key = NULL;

	EVP_PKEY_CTX_free(t_context);
	OSSL_PARAM_free(t_numbers);
	return t_key;
}

// Reads an RSA key. A key of another kind is none, and r_reason is then what OpenSSL
// calls that.
static bool load_pem_key(const char *p_data, uint32_t p_length, RSA_KEYTYPE p_type, const char *p_passphrase, EVP_PKEY *&r_key, unsigned long &r_reason)
{
	BIO *t_data = BIO_new_mem_buf(p_data, p_length);
	if (t_data == NULL)
		return false;

	char t_empty_pass[] = "";
	char *t_passphrase = (p_passphrase != NULL) ? (char*)p_passphrase : t_empty_pass;

	EVP_PKEY *t_key = NULL;
	switch (p_type)
	{
	case RSAKEY_PUBKEY:
		t_key = PEM_read_bio_PUBKEY(t_data, NULL, NULL, t_passphrase);
		// There is no way to reset the BIO, so this has one of its own
		if (t_key == NULL)
			t_key = read_pkcs1_public_key(p_data, p_length, t_passphrase);
		break;
	case RSAKEY_PRIVKEY:
		t_key = PEM_read_bio_PrivateKey(t_data, NULL, NULL, t_passphrase);
		break;
	case RSAKEY_CERT:
		{
			X509 *t_cert = PEM_read_bio_X509_AUX(t_data, NULL, NULL, t_passphrase);
			if (t_cert != NULL)
			{
				t_key = X509_get_pubkey(t_cert);
				X509_free(t_cert);
			}
		}
		break;
	default:
		// error: unknown key type
		break;
	}
	BIO_free(t_data);

	if (t_key == NULL)
		return false;

	if (EVP_PKEY_is_a(t_key, "RSA"))
	{
		r_key = t_key;
		return true;
	}

	EVP_PKEY *t_rsa_key = NULL;
	if (EVP_PKEY_is_a(t_key, "RSA-PSS"))
		t_rsa_key = rsa_key_of_pss_key(t_key);
	else
		r_reason = ERR_PACK(ERR_LIB_EVP, 0, EVP_R_EXPECTING_AN_RSA_KEY);
	EVP_PKEY_free(t_key);

	r_key = t_rsa_key;
	return t_rsa_key != NULL;
}

/* WRAPPER */ bool OXTCrypt_rsa_op(bool p_encrypt, bool p_is_public, OXTStringRef p_message_in, OXTStringRef p_key, OXTStringRef p_passphrase, OXTStringRef &r_message_out, OXTStringRef &r_result, uint32_t &r_error)
{
	char *t_message_out;
	uint32_t t_message_out_length;
    char *t_result = nil;

	// OXT-Beyond: (what fails without a text in r_result fails for want of memory)
	r_error = EE_NO_MEMORY;

	OXTAutoMallocPointer<char>t_message_in, t_key, t_passphrase;
	if (!OXTStringConvertToCString(p_message_in, &t_message_in) ||
		!OXTStringConvertToCString(p_key, &t_key) ||
		(p_passphrase != nil && !OXTStringConvertToCString(p_passphrase, &t_passphrase)))
		return false;
    
	if (OXTCrypt_rsa_op(p_encrypt, p_is_public ? RSAKEY_PUBKEY : RSAKEY_PRIVKEY, *t_message_in, OXTStringGetLength(p_message_in),*t_key, OXTStringGetLength(p_key), p_passphrase != nil ? *t_passphrase : nil, t_message_out, t_message_out_length, t_result, r_error))
	{
		if (OXTStringCreateWithNativeCharsAndRelease((char_t *) t_message_out, t_message_out_length, r_message_out))
			return true;
		OXTMemoryDeallocate(t_message_out);
		return false;
	}

	if (t_result != nil && !OXTStringCreateWithNativeCharsAndRelease((char_t *) t_result, OXTCStringLength(t_result), r_result))
		OXTMemoryDeallocate(t_result);
	return false;
}

bool OXTCrypt_rsa_op(bool p_encrypt, RSA_KEYTYPE p_key_type, const char *p_message_in, uint32_t p_message_in_length,
			const char *p_key, uint32_t p_key_length, const char *p_passphrase,
			char *&r_message_out, uint32_t &r_message_out_length, char *&r_result, uint32_t &r_error)
{
    if (!InitSSLCrypt())
    {
        OXTCStringClone("error: ssl library initialization failed", r_result);
        return false;
    }

    // OXT-Beyond: what is there is not the error of this (it was told as if it were)
    ERR_clear_error();
    
    bool t_success = true;
	EVP_PKEY *t_key = NULL;
	EVP_PKEY_CTX *t_context = NULL;
	uint32_t t_rsa_size = 0;
	uint8_t *t_output_buffer = NULL;
	size_t t_output_length = 0;
	// What is wrong, where OpenSSL itself has no error
	unsigned long t_reason = 0;

	if (t_success)
	{
		if (!load_pem_key(p_key, p_key_length, p_key_type, p_passphrase, t_key, t_reason))
		{
			t_success = false;
			OXTCStringClone("error: invalid key", r_result);
		}
	}

	if (t_success)
	{
		t_rsa_size = EVP_PKEY_get_size(t_key);
		if (!OXTMemoryAllocate(t_rsa_size, t_output_buffer))
		{
			t_success = false;
			r_error = EE_NO_MEMORY;
		}
	}

	// To "encrypt" with the private key is to sign, and to "decrypt" with the public
	// one is to take what was signed out of the signature. No digest is named, so what
	// is signed is the message as it is.
	int (*t_init)(EVP_PKEY_CTX *) = NULL;
	int (*t_operation)(EVP_PKEY_CTX *, unsigned char *, size_t *, const unsigned char *, size_t) = NULL;
	if (t_success)
	{
		if (p_encrypt)
		{
			if (p_key_type == RSAKEY_PRIVKEY)
			{
				t_init = EVP_PKEY_sign_init;
				t_operation = EVP_PKEY_sign;
			}
			else
			{
				t_init = EVP_PKEY_encrypt_init;
				t_operation = EVP_PKEY_encrypt;
			}
			if (p_message_in_length >= t_rsa_size - 11)
			{
				t_success = false;
				OXTCStringClone("error: message too large", r_result);
			}
		}
		else
		{
			if (p_key_type == RSAKEY_PRIVKEY)
			{
				t_init = EVP_PKEY_decrypt_init;
				t_operation = EVP_PKEY_decrypt;
			}
			else
			{
				t_init = EVP_PKEY_verify_recover_init;
				t_operation = EVP_PKEY_verify_recover;
			}
			if (p_message_in_length != t_rsa_size)
			{
				t_success = false;
				OXTCStringClone("error: invalid message size", r_result);
			}
			else if (p_key_type == RSAKEY_PRIVKEY && t_rsa_size < RSA_PKCS1_PADDING_SIZE)
			{
				// The padding alone is longer than this. (Before OpenSSL 3 this was the
				// error that OpenSSL had for it.)
				t_success = false;
				t_reason = ERR_PACK(ERR_LIB_RSA, 0, RSA_R_PKCS_DECODING_ERROR);
				OXTCStringClone("error: SSL operation failed", r_result);
			}
		}
	}
	if (t_success)
	{
		t_output_length = t_rsa_size;
		t_context = EVP_PKEY_CTX_new_from_pkey(NULL, t_key, NULL);
		if (t_context == NULL ||
			t_init(t_context) <= 0 ||
			EVP_PKEY_CTX_set_rsa_padding(t_context, RSA_PKCS1_PADDING) <= 0 ||
			t_operation(t_context, t_output_buffer, &t_output_length, (const uint8_t*)p_message_in, p_message_in_length) <= 0)
		{
			t_success = false;
			OXTCStringClone("error: SSL operation failed", r_result);
		}
	}

	EVP_PKEY_CTX_free(t_context);
	EVP_PKEY_free(t_key);
	
	if (t_success)
	{
		r_message_out = (char*)t_output_buffer;
		r_message_out_length = (uint32_t)t_output_length;
	}
	else
	{
		unsigned long t_err;
		t_err = ERR_get_error();
		if (t_err == 0)
			t_err = t_reason;
		if (t_err)
		{
			const char *t_ssl_error = ERR_reason_error_string(t_err);
			OXTCStringAppendFormat(r_result, " (SSL error: %s)", t_ssl_error);
		}
		OXTMemoryDeallocate(t_output_buffer);
	}

	return t_success;
}

#else // !defined(OXTSSL)
bool OXTCrypt_rsa_op(bool p_encrypt, RSA_KEYTYPE p_key_type, const char *p_message_in, uint32_t p_message_in_length,
			const char *p_key, uint32_t p_key_length, const char *p_passphrase,
			char *&r_message_out, uint32_t &r_message_out_length, char *&r_result, uint32_t &r_error)
{
	return false;
}

bool OXTCrypt_rsa_op(bool p_encrypt, bool p_is_public, OXTStringRef p_message_in, OXTStringRef p_key, OXTStringRef p_passphrase, 
					OXTStringRef &r_message_out, OXTStringRef &r_result, uint32_t &r_error)
{
	return false;
}
#endif

/* WRAPPER */ bool SSL_encode(bool p_is_decrypt, OXTNameRef p_cipher, OXTStringRef p_data, OXTStringRef p_key, bool p_is_password,
							  OXTStringRef p_salt, OXTStringRef p_iv, uint2 p_bit_rate, OXTStringRef &r_output, OXTStringRef &r_result, uint32_t &r_error)
{
	if (!InitSSLCrypt())
	{
		r_result = OXTValueRetain(OXTSTR("ssl library not found"));
		return false;
	}

#ifdef OXTSSL
	// OXT-Beyond: set, as SSL_encode sets it only for some of its errors, and
	// the others took what the call before had left here for theirs
	uint4 t_outlen = 0;
	char *t_ssl_encode;

	// (nor is an error of OpenSSL's that is there already one of this)
	ERR_clear_error();

    OXTAutoMallocPointer<char>t_data, t_key, t_salt, t_iv, t_cipher;
	if (!OXTStringConvertToCString(OXTNameGetString(p_cipher), &t_cipher) ||
		!OXTStringConvertToCString(p_data, &t_data) ||
		!OXTStringConvertToCString(p_key, &t_key) ||
		(p_salt != nil && !OXTStringConvertToCString(p_salt, &t_salt)) ||
		(p_iv != nil && !OXTStringConvertToCString(p_iv, &t_iv)))
	{
		r_error = EE_NO_MEMORY;
		return false;
	}

    t_ssl_encode = SSL_encode(p_is_decrypt, *t_cipher, *t_data, OXTStringGetLength(p_data), t_outlen, *t_key, OXTStringGetLength(p_key), p_is_password, p_bit_rate, p_salt != nil ? *t_salt : nil, p_salt != nil ? OXTStringGetLength(p_salt) : 0, p_iv != nil ? *t_iv : nil, p_iv != nil ? OXTStringGetLength(p_iv) : 0);

	if (!t_ssl_encode)
	{
		if (t_outlen == 789)
			r_result = OXTValueRetain(OXTSTR("invalid cipher name"));
		else if (t_outlen == 790)
			r_result = OXTValueRetain(OXTSTR("invalid keystring for specified keysize"));
		else if (t_outlen == 791)
			r_error = EE_NO_MEMORY;
		else if (t_outlen == 792)
			// OXT-Beyond: more bits than there is room for are the error of bits
			// that are no number. (OpenSSL was not asked: an error that it has is
			// of something before this, and was the result here.)
			r_error = EE_OPEN_BADNAME;
		else if (t_outlen == 793)
			// (as OpenSSL says it of a length that the cipher does not have)
			OXTMust(OXTStringFormat(r_result, " (SSL error: %s)", ERR_reason_error_string(ERR_PACK(ERR_LIB_EVP, 0, EVP_R_INVALID_KEY_LENGTH))));
		else
		{
			uint32_t t_err;
            char *t_result = nil;
			t_err = ERR_get_error();
			if (t_err)
			{
				const char *t_ssl_error = ERR_reason_error_string(t_err);
				// OXT-Beyond: (where there is no memory for the text, that is the error)
				r_error = EE_NO_MEMORY;
				if (OXTCStringAppendFormat(t_result, " (SSL error: %s)", t_ssl_error) &&
					!OXTStringCreateWithNativeCharsAndRelease((char_t *) t_result, OXTCStringLength(t_result), r_result))
					OXTMemoryDeallocate(t_result);
			}
		}
		return false;
	}
	else
	{
		if (!OXTStringCreateWithNativeCharsAndRelease((char_t *)t_ssl_encode, t_outlen, r_output))
		{
			OXTMemoryDeallocate(t_ssl_encode);
			r_error = EE_NO_MEMORY;
			return false;
		}
		return true;
	}
#else
	return false;
#endif
}

#ifdef OXTSSL
// Some ciphers are two things in one for TLS, a cipher and a digest. "encrypt" and
// "decrypt" never used the digest: what they gave is what the cipher alone gives.
// OpenSSL 3 pads nothing for these, so they took only data of whole blocks, and what
// LiveCode had encrypted came back with its padding. (Where the processor cannot do
// both at once OpenSSL does not have them, and the name is that of no cipher.)
static const EVP_CIPHER *cipher_without_digest(const EVP_CIPHER *p_cipher)
{
	static struct
	{
		const char *both;
		const char *cipher;
		// What OpenSSL has for "both". It is the same each time, and is looked up once:
		// to look for five names took as long as to encrypt a line of text.
		const EVP_CIPHER *found = NULL;
	}
	s_ciphers[] =
	{
		{ "aes-128-cbc-hmac-sha1", "aes-128-cbc" },
		{ "aes-256-cbc-hmac-sha1", "aes-256-cbc" },
		{ "aes-128-cbc-hmac-sha256", "aes-128-cbc" },
		{ "aes-256-cbc-hmac-sha256", "aes-256-cbc" },
		{ "rc4-hmac-md5", "rc4" },
	};

	static bool s_looked_up = false;
	if (!s_looked_up)
	{
		for (auto& t_cipher : s_ciphers)
			t_cipher.found = EVP_get_cipherbyname(t_cipher.both);
		s_looked_up = true;
	}

	for (const auto& t_cipher : s_ciphers)
		if (p_cipher == t_cipher.found)
			return EVP_get_cipherbyname(t_cipher.cipher);

	return p_cipher;
}
#endif

char *SSL_encode(Boolean isdecrypt, const char *ciphername,
                 const char *data, uint4 inlen, uint4 &outlen, //data to decrypt, length of that data, and pointer to descypted data length
                 const char *keystr, int4 keystrlen, Boolean ispassword, uint2 keylen,
                 const char *saltstr,  uint2 saltlen, const char *ivstr, uint2 ivlen)
{ //password or key, optional key length
	if (!InitSSLCrypt())
		return NULL;
#ifdef OXTSSL

	// MW-2011-05-24: [[ Bug 9536 ]] The key length is a function of 'keylen' and for some ciphers
	//   can be larger than 32 bytes. For now, increase the buffer to 256 bytes given a maximum
	//   theoretical key length of 2048.
	uint1 iv[EVP_MAX_IV_LENGTH], key[256];
	if (keylen > 2048)
	{
		outlen = 792;
		return NULL;
	}

	const EVP_CIPHER *cipher=EVP_get_cipherbyname(ciphername);

	uint1 operation = isdecrypt ? 0: 1;

	//get cipher object
	if (!cipher)
	{
		outlen = 789;
		return NULL;
	}
	cipher = cipher_without_digest(cipher);

	static const char magic[]="Salted__";

	//set up cipher context
    OXTAutoCustomPointer<EVP_CIPHER_CTX, EVP_CIPHER_CTX_free> ctx = EVP_CIPHER_CTX_new();
	if (*ctx == NULL)
	{
		outlen = 791;
		return NULL;
	}
	EVP_CIPHER_CTX_reset(*ctx);
	
	//init context with cipher and specify operation
	if (EVP_CipherInit(*ctx, cipher,NULL, NULL, operation) == 0)
		return NULL;

	//try setting keylength if specified. This will fail for some ciphers.
	// OXT-Beyond: there is no other reason for it to fail, but OpenSSL 3 does not
	// always name it (not for aes-128-xts). It also takes a key of no bytes for the
	// ciphers that have keys of any length.
	if (keylen && (keylen < 8 || EVP_CIPHER_CTX_set_key_length(*ctx, keylen/8) == 0))
	{
		outlen = 793;
		return NULL;
	}
	//get new keylength in bytes
	int4 curkeylength = EVP_CIPHER_CTX_key_length(*ctx);
	//zero key and iv
	memset(key,0,EVP_MAX_KEY_LENGTH);
	memset(iv,0,EVP_MAX_IV_LENGTH);
	//if password combine with salt value to generate key

	unsigned char saltbuf[PKCS5_SALT_LEN];
	memset(saltbuf,0,sizeof(saltbuf));

	char *tend = (char *)data + inlen;

	// MW-2004-12-02: Fix bug 2411 - a NULL salt should result in a random one being
	//    generated, if saltstr is NULL and saltlen is zero then the salt should
	//    be taken as being the empty string.
	if (ispassword)
	{
		if (saltstr == NULL)
		{
			// OXT-Beyond: (where there is no random one there is none at all)
			if (RAND_bytes(saltbuf, sizeof(saltbuf)) != 1 && !isdecrypt)
				return NULL;
		}
		else
			memcpy(saltbuf,saltstr,OXTU_min(saltlen,PKCS5_SALT_LEN));

		// MW-2004-12-02: We should only do this if we are decrypting
		if (isdecrypt && inlen > sizeof(magic) && memcmp(data,magic,sizeof(magic)-1) == 0)
		{
			data += sizeof(magic) - 1;

			// OXT-Beyond: (of data that ends within its salt, no more than there is)
			uint32_t t_salt_length = OXTU_min((uint32_t)(tend - data), (uint32_t)sizeof(saltbuf));
			if (saltstr == NULL || saltlen == 0)
				memcpy(saltbuf,data,t_salt_length);

			data += t_salt_length;
		}

		// OXT-Beyond: (OpenSSL counts the bytes of a password with an int)
		if (keystrlen < 0)
		{
			outlen = 790;
			return NULL;
		}

		curkeylength =	EVP_BytesToKey(cipher,EVP_md5(),(const unsigned char *)saltbuf,(unsigned char *)keystr,
		                              keystrlen,1,key,iv);

		// OXT-Beyond: (there is no key where OpenSSL's settings leave it without MD5)
		if (curkeylength <= 0)
			return NULL;
	}
	else
	{//otherwise copy to key
		if (keystrlen != curkeylength)
		{ //sanity check then passed wrong size for key
			outlen = 790;
			return NULL;
		}
		else
			memcpy(key,keystr,curkeylength);
	}

	if (ivstr != NULL && ivlen > 0)
	{
		memset(iv,0,EVP_MAX_IV_LENGTH);
		memcpy(iv,ivstr,OXTU_min(ivlen,EVP_MAX_IV_LENGTH));
	}

	
	// Re-initialise the cipher
	EVP_CIPHER_CTX_reset(*ctx);
	// OXT-Beyond: the length of the key was set once more here, now that the cipher has
	// its key. Before OpenSSL 3 that did nothing: bf, cast5, rc2 and rc4 went on with the
	// key that they had, which is as long as the cipher's name says (16 bytes of "key",
	// with zeros behind a shorter one). OpenSSL 3 forgets the key then, and each of these
	// failed "at 256 bit". What LiveCode encrypted is only read with the key as it was.
	if (EVP_CipherInit(*ctx, cipher, key, iv, operation) == 0)
		return NULL;
	
	// OXT-Beyond: (what is written so far can be more bytes than an int4 counts)
	int4 tmp;
	size_t ol;
	ol = 0;

	//allocate memory to hold encrypted/decrypted data + an extra block + null terminator for block ciphers.
	// OXT-Beyond: with room for two of the largest blocks that there are (and no more
	// than outlen can count)
	const size_t t_extra = 2 * EVP_MAX_BLOCK_LENGTH + 1 + sizeof(magic) + sizeof(saltbuf);
	unsigned char *outdata = nil;
	if (inlen > UINT32_MAX - t_extra || !OXTMemoryAllocate(inlen + t_extra, outdata))
	{
		outlen = 791;
		return NULL;
	}
	//do encryption/decryption

	// MW-2004-12-02: Only prepend the salt if we generated the key (i.e. password mode)
	if (!isdecrypt && ispassword)
	{
		memcpy(&outdata[ol],magic,sizeof(magic)-1);
		ol += sizeof(magic)-1;
		memcpy(&outdata[ol],saltbuf,sizeof(saltbuf));
		ol += sizeof(saltbuf);
	}


	// MW-2007-02-13: [[Bug 4258]] - SSL now fails an assertion if datalen == 0
	while (tend - data > 0)
	{
		// OXT-Beyond: OpenSSL counts with an int, so more data than that goes to it in
		// pieces. (Not for the ciphers that want it all at once, as those that encrypt
		// keys do: they have OpenSSL's error for a length that is none.)
		int t_length;
		if (tend - data <= INT32_MAX)
			t_length = (int)(tend - data);
		else
			t_length = EVP_CIPHER_get_mode(cipher) <= EVP_CIPH_CTR_MODE ? 1 << 30 : -1;
		if (EVP_CipherUpdate(*ctx, &outdata[ol], &tmp, (unsigned char *)data, t_length) == 0)
		{
			OXTMemoryDeallocate(outdata);
			return NULL;
		}
		ol += tmp;
		data += t_length;
	}

	//for padding
	if (EVP_CipherFinal(*ctx, &outdata[ol], &tmp) == 0)
	{
		OXTMemoryDeallocate(outdata);
		return NULL;
	}
	outlen = (uint4)(ol + tmp);

	//cleam up context and return data
	EVP_CIPHER_CTX_reset(*ctx);
	outdata[outlen] = 0; //null terminate data

	return (char *)outdata;
#else
	return NULL;
#endif
}

#ifdef OXTSSL

typedef struct _ciphernames_context
{
	OXTListRef list;
	bool success;
} ciphernames_context;

//list ciphers and default key lengths for each
void list_ciphers_cb(const OBJ_NAME *name,void *buffer)
{
	if(!islower((unsigned char)*name->name))
		return;

	ciphernames_context *t_context = (ciphernames_context*)buffer;
	if (!t_context->success)
		return;

	if (*name->name)
	{
		OXTAutoStringRef t_string;
		const EVP_CIPHER *cipher=EVP_get_cipherbyname(name->name);
		if (cipher)
			t_context->success = OXTStringFormat(&t_string, "%s,%d", name->name, EVP_CIPHER_key_length(cipher) * 8) &&
			OXTListAppend(t_context->list, *t_string);
		else
			t_context->success = OXTListAppendCString(t_context->list, name->name);
	}
}

bool SSL_ciphernames(OXTListRef& r_list, OXTStringRef& r_error)
{
	OXTAutoListRef t_list;
	if (!OXTListCreateMutable('\n', &t_list))
		return false;

	ciphernames_context t_context;
	t_context.list = *t_list;
	t_context.success = true;

	// MW-2004-12-29: Integrate Tuviah's fixes
	if (!InitSSLCrypt())
		SSLError(r_error);
	else
	{
		OBJ_NAME_do_all_sorted(OBJ_NAME_TYPE_CIPHER_METH, list_ciphers_cb, &t_context);
	}

	return t_context.success && OXTListCopy(t_context.list, r_list);
}

#else
bool SSL_ciphernames(OXTListRef& r_list, OXTStringRef& r_error)
{
	r_list = OXTValueRetain(kOXTEmptyList);
	return true;
}
#endif

// MM-2014-02-14: [[ LibOpenSSL 1.0.1e ]] Initialise the openlSSL module.
void InitialiseSSL(void)
{
#ifdef OXTSSL
	cryptinited = False;
#endif
}

void ShutdownSSL()
{
#ifdef OXTSSL
	if (cryptinited)
	{
		// OXT-Beyond: none on the web (load_crypto_symbols)
#if !defined(_SERVER) && !defined(__EMSCRIPTEN__)
		finalise_weak_link_crypto();
		finalise_weak_link_ssl();
#endif
		cryptinited = False;
	}
#endif
}

void shutdown()
{}

////////////////////////////////////////////////////////////////////////////////
// IM-2014-07-28: [[ Bug 12822 ]] Common certificate loading code refactored from opensslsocket.cpp

#ifdef OXTSSL
bool load_ssl_ctx_certs_from_folder(SSL_CTX *p_ssl_ctx, OXTStringRef p_folder, uindex_t *r_count = nullptr);
bool load_ssl_ctx_certs_from_file(SSL_CTX *p_ssl_ctx, const char *p_path);
bool ssl_set_default_certificates(SSL_CTX *p_ssl_ctx);
#endif

bool OXTSSLContextLoadCertificates(SSL_CTX *p_ssl_ctx, OXTStringRef *r_error)
{
#ifdef OXTSSL
	bool t_success;
	t_success = true;
	
	const char *t_certificates;
	t_certificates = OXTSecuritySslCertificates();
	if (t_certificates != nil && *t_certificates != '\0')
	{
		// One file or folder on each line
		while (t_success && *t_certificates != '\0')
		{
			size_t t_length;
			t_length = strcspn(t_certificates, "\n");

			OXTAutoStringRef t_path, t_certpath;
			OXTAutoStringRefAsUTF8String t_certpath_utf8;
			t_success = OXTStringCreateWithNativeChars((const char_t *)t_certificates, (uindex_t)t_length, &t_path) &&
					OXTS_resolvepath(*t_path, &t_certpath) &&
					t_certpath_utf8.Lock(*t_certpath);

			if (t_success)
				t_success = (OXTS_exists(*t_certpath, True) && load_ssl_ctx_certs_from_file(p_ssl_ctx, *t_certpath_utf8)) ||
						(OXTS_exists(*t_certpath, False) && load_ssl_ctx_certs_from_folder(p_ssl_ctx, *t_certpath));

			// (one without a name is one that there was no memory for)
			if (!t_success && r_error != nil && *t_certpath != nil)
				OXTMust(OXTStringFormat(*r_error, "Error loading CA file and/or directory %@", *t_certpath));

			t_certificates += t_length;
			if (*t_certificates == '\n')
				t_certificates++;
		}
	}
	else
	{
		if (!ssl_set_default_certificates(p_ssl_ctx))
		{
			if (r_error != nil)
				*r_error = OXTValueRetain(OXTSTR("Error loading default CAs"));
			
			t_success = false;
		}
	}
	
	return t_success;
#endif
    return false;
}

////////////////////////////////////////////////////////////////////////////////

#ifdef OXTSSL
struct cert_folder_load_context_t
{
	OXTStringRef folder;
	SSL_CTX *ssl_context;
	// How many files had certificates
	uindex_t count;
};

static bool cert_dir_list_callback(void *context, const OXTSystemFolderEntry *p_entry)
{
	bool t_success = true;
	cert_folder_load_context_t *t_context = (cert_folder_load_context_t*)context;
	
	if (!p_entry -> is_folder && OXTStringEndsWith(p_entry -> name, OXTSTR(".pem"), kOXTCompareCaseless))
	{
		OXTAutoStringRef t_file_path;
		t_success = OXTStringFormat(&t_file_path, "%@/%@", t_context->folder, p_entry -> name);
        
        OXTAutoStringRefAsUTF8String t_certpath_utf8;
        if (t_success)
            t_success = t_certpath_utf8.Lock(*t_file_path);
        
		// One that holds no certificate (a key has such a name too) is passed over
		if (t_success && load_ssl_ctx_certs_from_file(t_context->ssl_context, *t_certpath_utf8))
			t_context->count++;
	}
	return t_success;
}

// Loads the certificates of the files in p_folder whose names end with ".pem".
//
// OXT-Beyond: in LiveCode this went through the files of the current folder, and
// looked for them in p_folder, so a folder in the sslCertificates gave nothing.
// That was no error, so one that cannot be read is none now. Want of memory is one.
bool load_ssl_ctx_certs_from_folder(SSL_CTX *p_ssl_ctx, OXTStringRef p_folder, uindex_t *r_count)
{
	cert_folder_load_context_t t_context;
	t_context.folder = p_folder;
	t_context.ssl_context = p_ssl_ctx;
	t_context.count = 0;

	OXTAutoStringRef t_native_folder;
	if (!OXTS_pathtonative(p_folder, &t_native_folder))
		return false;

	if (!OXTsystem -> ListFolderEntries(*t_native_folder, cert_dir_list_callback, &t_context) &&
		OXTNoMemoryIsWhy())
		return false;
	if (r_count != nullptr)
		*r_count = t_context.count;
	return true;
}

bool load_ssl_ctx_certs_from_file(SSL_CTX *p_ssl_ctx, const char *p_path)
{
	return SSL_CTX_load_verify_locations(p_ssl_ctx, p_path, NULL) != 0;
}

// Whether OpenSSL could not read what it was given because there was no memory. Its errors
// since ERR_clear_error say so, and are gone after this.
static bool ssl_no_memory_is_why()
{
	bool t_is_why;
	t_is_why = false;

	unsigned long t_error;
	while ((t_error = ERR_get_error()) != 0)
		if (ERR_GET_REASON(t_error) == ERR_R_MALLOC_FAILURE)
			t_is_why = true;
	return t_is_why;
}

bool add_system_certificate(STACK_OF(X509) *p_stack, const void *p_data, size_t p_length)
{
	ERR_clear_error();

	const unsigned char *t_data;
	t_data = (const unsigned char *)p_data;
	X509 *t_x509;
	t_x509 = d2i_X509(NULL, &t_data, (long)p_length);
	if (t_x509 == NULL)
		return !ssl_no_memory_is_why();

	if (sk_X509_push(p_stack, t_x509) == 0)
	{
		X509_free(t_x509);
		return false;
	}
	return true;
}

bool add_system_crl(STACK_OF(X509_CRL) *p_stack, const void *p_data, size_t p_length)
{
	ERR_clear_error();

	const unsigned char *t_data;
	t_data = (const unsigned char *)p_data;
	X509_CRL *t_crl;
	t_crl = d2i_X509_CRL(NULL, &t_data, (long)p_length);
	if (t_crl == NULL)
		return !ssl_no_memory_is_why();

	if (sk_X509_CRL_push(p_stack, t_crl) == 0)
	{
		X509_CRL_free(t_crl);
		return false;
	}
	return true;
}

#if defined(TARGET_PLATFORM_MACOS_X) || defined(_WIN32)

void free_x509_stack(STACK_OF(X509) *p_stack)
{
	if (p_stack != NULL)
	{
		while (sk_X509_num(p_stack) > 0)
		{
			X509 *t_x509 = sk_X509_pop(p_stack);
			X509_free(t_x509);
		}
		sk_X509_free(p_stack);
	}
}

void free_x509_crl_stack(STACK_OF(X509_CRL) *p_stack)
{
	if (p_stack != NULL)
	{
		while (sk_X509_CRL_num(p_stack) > 0)
		{
			X509_CRL *t_crl = sk_X509_CRL_pop(p_stack);
			X509_CRL_free(t_crl);
		}
		sk_X509_CRL_free(p_stack);
	}
}

bool ssl_ctx_add_cert_stack(SSL_CTX *p_ssl_ctx, STACK_OF(X509) *p_cert_stack, STACK_OF(X509_CRL) *p_crl_stack)
{
	bool t_success = true;
	
	X509_STORE *t_cert_store = NULL;
	
	t_success = NULL != (t_cert_store = SSL_CTX_get_cert_store(p_ssl_ctx));
	
	if (t_success && p_cert_stack != NULL)
	{
		for (int32_t i = 0; t_success && i < sk_X509_num(p_cert_stack); i++)
		{
			X509 *t_x509 = sk_X509_value(p_cert_stack, i);
			if (0 == X509_STORE_add_cert(t_cert_store, t_x509))
			{
				if (ERR_GET_REASON(ERR_get_error()) != X509_R_CERT_ALREADY_IN_HASH_TABLE)
					t_success = false;
			}
		}
	}
	
	if (t_success && p_crl_stack != NULL)
	{
		for (int32_t i = 0; t_success && i < sk_X509_CRL_num(p_crl_stack); i++)
		{
			X509_CRL *t_crl = sk_X509_CRL_value(p_crl_stack, i);
			if (0 == X509_STORE_add_crl(t_cert_store, t_crl))
			{
				t_success = false;
			}
		}
	}
	return t_success;
}

bool ssl_set_default_certificates(SSL_CTX *p_ssl_ctx)
{
	bool t_success;
	t_success = true;
	
	if (s_ssl_system_root_certs == nil)
		t_success = export_system_root_cert_stack(s_ssl_system_root_certs);
	
	if (t_success && s_ssl_system_crls == nil)
		t_success = export_system_crl_stack(s_ssl_system_crls);
		
	if (t_success)
		t_success = ssl_ctx_add_cert_stack(p_ssl_ctx, s_ssl_system_root_certs, s_ssl_system_crls);
		
	return t_success;
}

#else

bool load_first_system_certificates(SSL_CTX *p_ssl_ctx, const char *const *p_files, uindex_t p_file_count,
									const char *const *p_folders, uindex_t p_folder_count)
{
	bool t_success = true;
	for (uindex_t i = 0; i < p_file_count; i++)
	{
		if (!OXTS_exists(OXTSTR(p_files[i]), true))
			continue;
		if (load_ssl_ctx_certs_from_file(p_ssl_ctx, p_files[i]))
			return true;
		// (In LiveCode such a one was the end of every secure connection, whatever the others
		// had, and also of one without verification.)
		t_success = false;
	}

	for (uindex_t i = 0; i < p_folder_count; i++)
	{
		if (!OXTS_exists(OXTSTR(p_folders[i]), false))
			continue;
		uindex_t t_count;
		if (!load_ssl_ctx_certs_from_folder(p_ssl_ctx, OXTSTR(p_folders[i]), &t_count))
			return false;
		if (t_count > 0)
			return true;
	}

	return t_success;
}

// Where the systems keep them. Fedora names the last of the files for programs: since its
// version 44 the others can be gone there.
static const char *const s_system_certificate_files[] = {
	"/etc/ssl/certs/ca-bundle.crt",
	"/etc/ssl/certs/ca-certificates.crt",
	"/etc/pki/tls/certs/ca-bundle.crt",
	"/etc/pki/ca-trust/extracted/pem/tls-ca-bundle.pem",
};

static const char *const s_system_certificate_folders[] = {
	"/etc/ssl/certs",
	"/etc/pki/tls/certs",
};

bool ssl_set_default_certificates(SSL_CTX *p_ssl_ctx)
{
	return load_first_system_certificates(p_ssl_ctx,
										  s_system_certificate_files, sizeof(s_system_certificate_files) / sizeof(s_system_certificate_files[0]),
										  s_system_certificate_folders, sizeof(s_system_certificate_folders) / sizeof(s_system_certificate_folders[0]));
}

#if defined(_LINUX_SERVER)

const char *first_certificate_file(const char *const *p_files, uindex_t p_count)
{
	for (uindex_t i = 0; i < p_count; i++)
	{
		BIO *t_file = BIO_new_file(p_files[i], "r");
		if (t_file == NULL)
			continue;
		X509 *t_first = PEM_read_bio_X509_AUX(t_file, NULL, NULL, NULL);
		BIO_free(t_file);
		if (t_first != NULL)
		{
			X509_free(t_first);
			ERR_clear_error();
			return p_files[i];
		}
	}
	ERR_clear_error();
	return NULL;
}

const char *OXTSSLGetSystemCertificateFile(void)
{
	const char *t_file = first_certificate_file(s_system_certificate_files, sizeof(s_system_certificate_files) / sizeof(s_system_certificate_files[0]));
	if (t_file != NULL)
		return t_file;

	// openSUSE has its folder's certificates in one file as well
	static const char *const s_more_files[] = {"/etc/ssl/ca-bundle.pem"};
	return first_certificate_file(s_more_files, sizeof(s_more_files) / sizeof(s_more_files[0]));
}

#endif

#endif

#endif /* OXTSSL */
