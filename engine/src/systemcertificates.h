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

#ifndef SYSTEMCERTIFICATES_H
#define SYSTEMCERTIFICATES_H

#include <openssl/ssl.h>
#include <openssl/x509.h>

// The certificates that the system trusts, and the ones that were called back, copied
// from where it keeps them (mac-certificates.cpp, w32-certificates.cpp). Linux and
// Android have them in files, which oxtssl.cpp reads
bool export_system_root_cert_stack(STACK_OF(X509) *&r_x509_stack);
bool export_system_crl_stack(STACK_OF(X509_CRL) *&r_crl_stack);

// (oxtssl.cpp)
void free_x509_stack(STACK_OF(X509) *p_stack);
void free_x509_crl_stack(STACK_OF(X509_CRL) *p_stack);

// One more of them, as the system has it. One that OpenSSL can't read is left out, as nothing
// can be checked with it. (In LiveCode such a one was the end of every secure connection:
// "Error loading default CAs".) False when there is no memory for it.
bool add_system_certificate(STACK_OF(X509) *p_stack, const void *p_data, size_t p_length);
bool add_system_crl(STACK_OF(X509_CRL) *p_stack, const void *p_data, size_t p_length);

// For Linux and Android: trusts what is in the first of p_files that has certificates. Without
// one, what is in the files of the first of p_folders that has some and whose names end with
// ".pem". False when one of the files was there and nothing could be read from any of them.
bool load_first_system_certificates(SSL_CTX *p_ssl_ctx, const char *const *p_files, uindex_t p_file_count,
									const char *const *p_folders, uindex_t p_folder_count);

#if defined(_LINUX_SERVER)
// The first of the files that a certificate can be read from, or NULL
const char *first_certificate_file(const char *const *p_files, uindex_t p_count);
#endif

#endif
