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

#include "exec.h"
#include "network-settings.h"
#include "util.h"
#include "object.h"
#include "socket.h"

#include "globals.h"
#include "scriptresult.h"
#include "text.h"
#include "textlayout.h"

#include "system.h"
#include "srvdebug.h"
#include "srvoutput.h"
#include "urlresult.h"
#include "nomemory.h"

#include "oxtssl.h"

#include <signal.h>

#include <openssl/err.h>
#include <openssl/pem.h>
#include <openssl/ssl.h>

#define CURL_STATICLIB
#include <curl/curl.h>

////////////////////////////////////////////////////////////////////////////////


////////////////////////////////////////////////////////////////////////////////

typedef const char *(*OXTUrlExecuteCallback)(void *state, CURL *curl_handle);

extern char *strndup(const char *, size_t);

static bool url_build_header_list(const char *p_list, curl_slist*& r_headers)
{
	bool t_success;
	t_success = true;
	
	curl_slist *t_slist;
	t_slist = NULL;
	
	const char *t_ptr;
	t_ptr = p_list;
	while(t_success)
	{
		const char *t_break;
		t_break = strchr(t_ptr, '\n');
		if (t_break == NULL)
			t_break = t_ptr + strlen(t_ptr);
		
		if (t_break - t_ptr != 0)
		{
			char *t_header;
			t_header = strndup(t_ptr, t_break - t_ptr);
			if (t_header == NULL)
				t_success = false;
			
			curl_slist *t_new_slist;
			t_new_slist = NULL;
			if (t_success)
			{
				t_new_slist = curl_slist_append(t_slist, t_header);
				if (t_new_slist == NULL)
					t_success = false;
			}
			
			if (t_success)
				t_slist = t_new_slist;
			
			free(t_header);
		}
		
		if (*t_break == '\0')
			break;
		
		t_ptr = t_break + 1;
	}
	
	if (t_success)
		r_headers = t_slist;
	else if (t_slist != NULL)
		curl_slist_free_all(t_slist);
	
	return t_success;
}

static size_t url_write_callback(void *p_buffer, size_t p_size, size_t p_count, void *p_context)
{
	// (curl ends the transfer when less is taken than there was)
	OXTAutoStringRef t_string;
	if (!OXTStringCreateWithNativeChars((const char_t *)p_buffer, (uindex_t)(p_size * p_count), &t_string) ||
		!OXTUrlResultAppend(*t_string))
		return 0;
	return p_count;
}

// An encrypted connection trusts what one of "open secure socket" does: what the
// sslCertificates name, or else what the system trusts.
#if defined(_WIN32)
// IM-2014-07-28: [[ Bug 12822 ]] Setup CURL ssl certificates using shared loading function.
static CURLcode _set_ssl_certificates_callback(CURL *p_curl, void *p_ssl_ctx, void *p_context)
{
	// (without certificates no server is trusted, and the transfer says so)
	OXTSSLContextLoadCertificates((SSL_CTX*)p_ssl_ctx, nil);
	
	return CURLE_OK;
}

static bool url_set_certificates(CURL *p_curl)
{
	return curl_easy_setopt(p_curl, CURLOPT_CAINFO, nil) == CURLE_OK &&
		curl_easy_setopt(p_curl, CURLOPT_SSL_CTX_FUNCTION, _set_ssl_certificates_callback) == CURLE_OK;
}
#elif defined(_LINUX)
// OXT-Beyond: here curl has a file and a folder that it takes when it is told of none,
// those of the system that it was built on. It was told of none, and then given the right
// ones in addition, as on Windows. But where that file isn't, as on Red Hat's systems and
// on openSUSE, curl ends the transfer before: "get url" of an https address always failed
// there. So now it is told.

// The certificates as text, one after the other (PEM). Empty when there are none.
static bool url_copy_certificates(OXTDataRef& r_certificates)
{
	SSL_CTX *t_context = SSL_CTX_new(TLS_client_method());
	if (t_context == NULL)
		return false;
	// (what can't be read is not among them)
	OXTSSLContextLoadCertificates(t_context, nil);

	STACK_OF(X509) *t_certificates = X509_STORE_get1_all_certs(SSL_CTX_get_cert_store(t_context));
	BIO *t_text = BIO_new(BIO_s_mem());
	bool t_success = t_certificates != NULL && t_text != NULL;
	for (int i = 0; t_success && i < sk_X509_num(t_certificates); i++)
		t_success = PEM_write_bio_X509_AUX(t_text, sk_X509_value(t_certificates, i)) != 0;

	if (t_success)
	{
		const char *t_bytes;
		long t_length = BIO_get_mem_data(t_text, &t_bytes);
		t_success = OXTDataCreateWithBytes((const byte_t *)t_bytes, (uindex_t)t_length, r_certificates);
	}

	BIO_free(t_text);
	sk_X509_pop_free(t_certificates, X509_free);
	SSL_CTX_free(t_context);
	ERR_clear_error();
	return t_success;
}

static bool url_set_certificates(CURL *p_curl)
{
	const char *t_named = OXTSecuritySslCertificates();
	bool t_are_named = t_named != nil && *t_named != '\0';
	if (!t_are_named)
	{
		// (curl reads it when it comes to an encrypted connection)
		const char *t_file = OXTSSLGetSystemCertificateFile();
		if (t_file != NULL)
			return curl_easy_setopt(p_curl, CURLOPT_CAINFO, t_file) == CURLE_OK;
	}
	// No certificate has its name in this folder
	else if (curl_easy_setopt(p_curl, CURLOPT_CAPATH, "/dev/null") != CURLE_OK)
		return false;

	OXTAutoDataRef t_certificates;
	if (!url_copy_certificates(&t_certificates))
		return false;
	if (!OXTDataIsEmpty(*t_certificates))
	{
		curl_blob t_blob;
		t_blob . data = const_cast<byte_t *>(OXTDataGetBytePtr(*t_certificates));
		t_blob . len = OXTDataGetLength(*t_certificates);
		t_blob . flags = CURL_BLOB_COPY;
		return curl_easy_setopt(p_curl, CURLOPT_CAINFO_BLOB, &t_blob) == CURLE_OK;
	}

	// There are none. When curl needs them, it says which file it can't read: one of the
	// system's, or the first that is named
	if (!t_are_named)
		return true;
	char *t_first = strndup(t_named, strcspn(t_named, "\n"));
	bool t_success = t_first != NULL && curl_easy_setopt(p_curl, CURLOPT_CAINFO, t_first) == CURLE_OK;
	free(t_first);
	return t_success;
}
#endif

static void url_execute(OXTStringRef p_url, OXTUrlExecuteCallback p_callback, void *p_state, OXTStringRef& r_error)
{
	const char *t_error;
	t_error = NULL;
	
	bool t_is_http;
	t_is_http = OXTStringBeginsWithCString(p_url, (const char_t*)"http", kOXTCompareExact);
	
	curl_slist *t_headers;
	t_headers = NULL;
	if (t_error == NULL && !OXTStringIsEmpty(OXTNetworkConnectionSettings() . http_headers) && t_is_http)
	{
		if (!url_build_header_list(OXTStringGetCString(OXTNetworkConnectionSettings() . http_headers), t_headers))
			t_error = "couldn't build header list";
	}
	
	CURL *t_url_handle;
	t_url_handle = NULL;
	if (t_error == NULL)
	{
		t_url_handle = curl_easy_init();
		if (t_url_handle == NULL)
			t_error = "couldn't create handle";
	}
	
	if (t_error == NULL)
	{
		if (curl_easy_setopt(t_url_handle, CURLOPT_URL, OXTStringGetCString(p_url)) != CURLE_OK)
			t_error = "couldn't set url";
	}
	
	if (t_error == NULL)
	{
		if (curl_easy_setopt(t_url_handle, CURLOPT_WRITEFUNCTION, url_write_callback) != CURLE_OK)
			t_error = "couldn't set callback";
	}
	
	if (t_error == NULL && t_headers != NULL)
	{
		if (curl_easy_setopt(t_url_handle, CURLOPT_HTTPHEADER, t_headers) != CURLE_OK)
			t_error = "couldn't set headers";
	}
	
	// OXT-Beyond: for an http address as well, which can lead to an https one
	if (t_error == NULL && t_is_http)
	{
		// IM-2014-07-28: [[ Bug 12822 ]] Override default ssl certificate loading.
		if (curl_easy_setopt(t_url_handle, CURLOPT_SSL_VERIFYPEER, 1) != CURLE_OK ||
			curl_easy_setopt(t_url_handle, CURLOPT_SSL_VERIFYHOST, 2) != CURLE_OK
#if defined(_LINUX) || defined(_WIN32)
            // These options are not supported when using the OSX system libcurl
            // as it uses the OS' certificate database and not a cert file.
			|| !url_set_certificates(t_url_handle)
#endif
            )
			t_error = "couldn't configure ssl";
	}

	if (t_error == NULL)
	{
// OXT-Beyond: test the whole version (7.19.0 and later), not the minor
// number alone, which is below 19 in curl 8.0 to 8.18 (macOS's system curl)
#if LIBCURL_VERSION_NUM >= 0x071300
#if LIBCURL_VERSION_NUM >= 0x075500
		// CURLOPT_REDIR_PROTOCOLS is deprecated from curl 7.85.0 on
		if (curl_easy_setopt(t_url_handle, CURLOPT_REDIR_PROTOCOLS_STR, "http,https") != CURLE_OK ||
#else
		if (curl_easy_setopt(t_url_handle, CURLOPT_REDIR_PROTOCOLS, CURLPROTO_HTTP | CURLPROTO_HTTPS) != CURLE_OK ||
#endif
			curl_easy_setopt(t_url_handle, CURLOPT_FOLLOWLOCATION, 1) != CURLE_OK)
			t_error = "couldn't configure follow";
#endif
	}
	
	// MM-2011-07-07: Added support for specifying which network interface to use.
	if (t_error == NULL)
	{
		if (OXTNetworkConnectionSettings() . default_interface != NULL)
			if (curl_easy_setopt(t_url_handle, CURLOPT_INTERFACE, OXTNetworkConnectionSettings() . default_interface) != CURLE_OK)
				t_error = "couldn't set network interface";
	}
	
	if (t_error == NULL && p_callback != NULL)
		t_error = p_callback(p_state, t_url_handle);
	
	if (t_error == NULL)
	{
		char t_error_buffer[CURL_ERROR_SIZE];
		t_error_buffer[0] = '\0';
		curl_easy_setopt(t_url_handle, CURLOPT_ERRORBUFFER, t_error_buffer);

		OXTUrlResultClear();
		OXTScriptResultClear();

		CURLcode t_result = curl_easy_perform(t_url_handle);
		if (t_result == CURLE_OUT_OF_MEMORY || (t_result == CURLE_WRITE_ERROR && OXTNoMemoryIsWhy()))
		{
			OXTNoMemoryForget();
			t_error = "Out of memory";
		}
		else if (t_result == CURLE_OK)
		{
			if (t_is_http)
			{
				long t_code;
				if (curl_easy_getinfo(t_url_handle, CURLINFO_RESPONSE_CODE, &t_code) == CURLE_OK)
				{
					if (t_code != 200)
					{
						static char t_error_str[64];
						snprintf(t_error_str, sizeof(t_error_str), "error %ld", t_code);
						OXTScriptResultSet(t_error_str);
					}
				}
				else
					t_error = "couldn't fetch response code";
			}
		}
		else
		{
			static char t_error_str[CURL_ERROR_SIZE + 64];
			snprintf(t_error_str, sizeof(t_error_str), "error %s", t_error_buffer);
			OXTScriptResultSet(t_error_str);
		}
	}
	
	if (t_error == NULL && t_is_http)
	{
	}
	
	if (t_url_handle != NULL)
		curl_easy_cleanup(t_url_handle);
	
	if (t_headers != NULL)
		curl_slist_free_all(t_headers);
	
	OXTMust(OXTStringCreateWithCString(t_error, r_error));
}

void OXTS_geturl(OXTObject *p_target, OXTStringRef p_url)
{

	OXTAutoStringRef t_error;
	
	if (OXTStringIsEmpty(*t_error))
	{
		if (!OXTStringBeginsWithCString(p_url, (const char_t*)"https:", kOXTCompareExact) && !OXTStringBeginsWithCString(p_url, (const char_t*)"http:", kOXTCompareExact) && !OXTStringBeginsWithCString(p_url, (const char_t*)"ftp:", kOXTCompareExact))
			t_error = OXTSTR("unsupported protocol");
	}
	
	if (OXTStringIsEmpty(*t_error))
	{
		url_execute(p_url, NULL, NULL, &t_error);
	}
	
	if (!OXTStringIsEmpty(*t_error))
	{
		OXTUrlResultClear();
        OXTScriptResultSetValue(*t_error);
	}
}

static const char *url_execute_post(void *p_state, CURL *p_curl)
{
	OXTDataRef state;
	state = static_cast<OXTDataRef>(p_state);
	
	const char *t_error;
	t_error = NULL;
	
	if (t_error == NULL)
	{
		if (curl_easy_setopt(p_curl, CURLOPT_POST, 1) != CURLE_OK)
			t_error = "couldn't configure post";
	}
	
	if (t_error == NULL)
	{
		if (curl_easy_setopt(p_curl, CURLOPT_POSTFIELDS, OXTDataGetBytePtr(state)) != CURLE_OK)
			t_error = "couldn't set post data";
	}
	
	if (t_error == NULL)
	{
		if (curl_easy_setopt(p_curl, CURLOPT_POSTFIELDSIZE, OXTDataGetLength(state)) != CURLE_OK)
			t_error = "couldn't set post size";
	}
	
	return t_error;
}

void OXTS_posttourl(OXTObject *p_target, OXTDataRef p_data, OXTStringRef p_url)
{
	OXTAutoStringRef t_error;

	if (OXTStringIsEmpty(*t_error))
	{
		if (!OXTStringBeginsWithCString(p_url, (const char_t*)"https:", kOXTCompareExact) && !OXTStringBeginsWithCString(p_url, (const char_t*)"http:", kOXTCompareExact))
			t_error = OXTSTR("unsupported protocol");
	}
	
	if (OXTStringIsEmpty(*t_error))
	{
		url_execute(p_url, url_execute_post, (void *)p_data, &t_error);
	}

	if (!OXTStringIsEmpty(*t_error))
	{
		OXTUrlResultClear();
        OXTScriptResultSetValue(*t_error);
	}
}

static const char *url_execute_upload(void *p_state, CURL *p_curl)
{
  OXTDataRef state;
	state = static_cast<OXTDataRef>(p_state);
	
	const char *t_error;
	t_error = NULL;
	
	if (t_error == NULL)
	{

	if (curl_easy_setopt(p_curl, CURLOPT_CUSTOMREQUEST, "PUT") != CURLE_OK)
		return "couldn't configure upload";
	}
	
	if (t_error == NULL)
	{
		if (curl_easy_setopt(p_curl, CURLOPT_POSTFIELDS, OXTDataGetBytePtr(state)) != CURLE_OK)
			t_error = "couldn't set upload data";
	}
	
	if (t_error == NULL)
	{
		if (curl_easy_setopt(p_curl, CURLOPT_POSTFIELDSIZE, OXTDataGetLength(state)) != CURLE_OK)
			t_error = "couldn't set upload size";
	}
	
	return t_error;
}

void OXTS_putintourl(OXTObject *p_target, OXTDataRef p_data, OXTStringRef p_url)
{
	OXTAutoStringRef t_error;
		
	if (OXTStringIsEmpty(*t_error))
	{
		if (!OXTStringBeginsWithCString(p_url, (const char_t*)"https:", kOXTCompareExact) && !OXTStringBeginsWithCString(p_url, (const char_t*)"http:", kOXTCompareExact) && !OXTStringBeginsWithCString(p_url, (const char_t*)"ftp:", kOXTCompareExact))
			t_error = OXTSTR("unsupported protocol");
	}
	
	if (OXTStringIsEmpty(*t_error))
    {
      url_execute(p_url, url_execute_upload, (void *)p_data, &t_error);
	}
	
	if (!OXTStringIsEmpty(*t_error))
	{
		OXTUrlResultClear();
        OXTScriptResultSetValue(*t_error);
	}
}

static const char *url_execute_http_delete(void *p_state, CURL *p_curl)
{
	if (curl_easy_setopt(p_curl, CURLOPT_CUSTOMREQUEST, "DELETE") != CURLE_OK)
		return "couldn't configure delete";
	return NULL;
}

static const char *url_execute_ftp_delete(void *p_state, CURL *p_curl)
{
	const char *t_url;
	t_url = static_cast<const char *>(p_state);
	
	curl_slist *t_command;
	t_command = NULL;
	
	bool t_is_folder;
	t_is_folder = t_url[strlen(t_url) - 1] == '/';
	
	if (t_is_folder)
		t_command = curl_slist_append(t_command, "RMD .");
	else
	{
		const char *t_file;
		t_file = strrchr(t_url, '/') + 1;

		size_t t_size = strlen(t_file) + 5 + 1;
		char *t_cmd_string;
		t_cmd_string = new (nothrow) char[t_size];
		if (t_cmd_string != NULL)
		{
			snprintf(t_cmd_string, t_size, "%s %s", (t_is_folder ? "RMD" : "DELE"), t_file);
			t_command = curl_slist_append(t_command, t_cmd_string);
			delete[] t_cmd_string;
		}
	}
	
	if (t_command == NULL)
		return "couldn't build command";
	
	if (curl_easy_setopt(p_curl, CURLOPT_NOBODY, 1) != CURLE_OK ||
		curl_easy_setopt(p_curl, CURLOPT_POSTQUOTE, t_command) != CURLE_OK)
		return "couldn't configure delete";
	
	return NULL;
}

void OXTS_deleteurl(OXTObject *p_target, OXTStringRef p_url)
{
	OXTAutoStringRef t_error;
	
	if (OXTStringBeginsWithCString(p_url, (const char_t*)"http://", kOXTCompareExact) || OXTStringBeginsWithCString(p_url, (const char_t*)"https://", kOXTCompareExact))
		url_execute(p_url, url_execute_http_delete, NULL, &t_error);
	else if (OXTStringBeginsWithCString(p_url, (const char_t*)"ftp://", kOXTCompareExact))
		url_execute(p_url, url_execute_ftp_delete, (void *) OXTStringGetCString(p_url), &t_error);
	else
		t_error = OXTSTR("unsupported protocol");

	if (!OXTStringIsEmpty(*t_error))
	{
		OXTUrlResultClear();
        OXTScriptResultSetValue(*t_error);
	}
}

void OXTS_unloadurl(OXTObject *p_object, OXTStringRef p_url)
{
}

void OXTS_loadurl(OXTObject *p_object, OXTStringRef p_url, OXTNameRef p_message)
{
}

////////////////////////////////////////////////////////////////////////////////

bool OXTS_put(OXTExecContext &ctxt, OXTSPutKind p_kind, OXTStringRef p_data_ref)
{
    switch(p_kind)
	{
	case kOXTSPutOutput:
	case kOXTSPutBeforeMessage:
	case kOXTSPutIntoMessage:
	case kOXTSPutAfterMessage:
		OXTServerPutOutput(p_data_ref);
		break;
			
	case kOXTSPutHeader:
		OXTServerPutHeader(p_data_ref, false);
		break;

	case kOXTSPutNewHeader:
		OXTServerPutHeader(p_data_ref, true);
		break;

	case kOXTSPutContent:
		OXTServerPutContent(p_data_ref);
		break;

	case kOXTSPutMarkup:
		OXTServerPutMarkup(p_data_ref);
		break;
			
	default:
		break;
	}

	return true;
}


bool OXTS_put_binary(OXTExecContext& ctxt, OXTSPutKind p_kind, OXTDataRef p_data)
{
	
	switch(p_kind)
	{		
	case kOXTSPutBinaryOutput:
		OXTServerPutBinaryOutput(p_data);
		break;

	default:
		break;
	}

	return true;
}
////////////////////////////////////////////////////////////////////////////////

// The errorMode: where the errors of a page go.
static OXTSErrorMode s_error_mode = kOXTSErrorModeStderr;

void OXTS_set_errormode(OXTSErrorMode p_mode)
{
	s_error_mode = p_mode;
}

OXTSErrorMode OXTS_get_errormode(void)
{
	return s_error_mode;
}

////////////////////////////////////////////////////////////////////////////////


bool OXTSystemLaunchUrl(OXTStringRef p_url)
{
	return false;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTTextLayoutInitialize(void)
{
	return false;
}

void OXTTextLayoutFinalize(void)
{
}

bool OXTTextLayout(const unichar_t *p_chars, uint32_t p_char_count, OXTFontStruct *p_font, bool p_right_to_left, OXTTextLayoutCallback p_callback, void *p_context)
{	
	return false;
}

////////////////////////////////////////////////////////////////////////////////

int OXTA_file(OXTStringRef p_title, OXTStringRef p_prompt, OXTStringRef p_filter, OXTStringRef p_initial, unsigned int p_options, OXTStringRef &r_value, OXTStringRef &r_result)
{
	return 0;
}

int OXTA_ask_file(OXTStringRef p_title, OXTStringRef p_prompt, OXTStringRef p_filter, OXTStringRef p_initial, unsigned int p_options, OXTStringRef &r_value, OXTStringRef &r_result)
{
	return 0;
}

int OXTA_file_with_types(OXTStringRef p_title, OXTStringRef p_prompt, OXTStringRef *p_types, uint4 p_type_count, OXTStringRef p_initial, unsigned int p_options, OXTStringRef &r_value, OXTStringRef &r_result)
{
	return 0;
}

int OXTA_ask_file_with_types(OXTStringRef p_title, OXTStringRef p_prompt, OXTStringRef *p_types, uint4 p_type_count, OXTStringRef p_initial, unsigned int p_options, OXTStringRef &r_value, OXTStringRef &r_result)
{
	return 0;
}

int OXTA_folder(OXTStringRef p_title, OXTStringRef p_prompt, OXTStringRef p_initial, unsigned int p_options, OXTStringRef &r_value, OXTStringRef &r_result)
{
	return 0;
}

bool OXTA_color(OXTStringRef title, OXTColor initial_color, bool as_sheet, bool& r_chosen, OXTColor& r_chosen_color)
{
	return true;
}

// MERG-2013-08-18: Stubs for colorDialogColors.
void OXTA_setcolordialogcolors(OXTColor* p_list, uindex_t p_count)
{
    
}

void OXTA_getcolordialogcolors(OXTColor*& r_colors, uindex_t& r_count)
{
    r_count = 0;
}


////////////////////////////////////////////////////////////////////////////////
