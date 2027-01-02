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
#include "objdefs.h"
#include "parsedef.h"
#include "filedefs.h"
#include "oxtio.h"

#include "exec.h"

#include "dispatch.h"
#include "handler.h"
#include "scriptpt.h"

#include "cmds.h"
#include "chunk.h"
#include "oxterror.h"
#include "object.h"
#include "oxtcontrol.h"
#include "aclip.h"
#include "aclipexport.h"
#include "vclip.h"
#include "eps.h"
#include "image.h"
#include "stack.h"
#include "card.h"
#include "stacklst.h"
#include "sellst.h"
#include "util.h"
#include "printer.h"
#include "hc.h"
#include "globals.h"
#include "securemode.h"
#include "mode.h"
#include "context.h"
#include "osspec.h"
#include "regex.h"

#include "socket.h"
#include "oxtssl.h"
#include "nomemory.h"

#include "iquantization.h"
#include "variable.h"

#include "exec-interface.h"

#include "resolution.h"
#include "regex.h"

OXTClose::~OXTClose()
{
	delete fname;
	delete stack;
}

Parse_stat OXTClose::parse(OXTScriptPoint &sp)
{
	Symbol_type type;
	const LT *te;

	initpoint(sp);
	if (sp.next(type) != PS_NORMAL)
	{
		sp.adderror(PE_CLOSE_NOTYPE);
		return PS_ERROR;
	}
	if (sp.lookup(SP_OPEN, te) != PS_NORMAL)
	{
		if (sp.lookup(SP_VISUAL, te) == PS_NORMAL)
		{
			sp.skip_token(SP_SHOW, TT_UNDEFINED, SO_WINDOW);
			return PS_NORMAL;
		}
		else
		{
			sp.backup();
			stack = new (nothrow) OXTChunk(False);
			if (stack->parse(sp, False) != PS_NORMAL)
			{
				sp.adderror(PE_CLOSE_BADEXP);
				return PS_ERROR;
			}
		}
	}
	else
	{
		arg = (Open_argument)te->which;
		if (arg != OA_PRINTING)
		{
			if (sp.parseexp(False, True, &fname) != PS_NORMAL)
			{
				sp.adderror(PE_CLOSE_BADNAME);
				return PS_ERROR;
			}
		}
	}
	return PS_NORMAL;
}

void OXTClose::exec_ctxt(OXTExecContext &ctxt)
{
	if (arg == OA_OBJECT)
    {
		if (stack == NULL)
			OXTInterfaceExecCloseDefaultStack(ctxt);
		else
		{
			OXTObject *optr;
            uint4 parid;

            if (!stack->getobj(ctxt, optr, parid, True)
                    || optr->gettype() != CT_STACK)
			{
                ctxt . LegacyThrow(EE_CLOSE_NOOBJ);
                return;
			}
			OXTInterfaceExecCloseStack(ctxt, (OXTStack *)optr);
		}
	}
	else if (arg == OA_PRINTING)
		OXTPrintingExecClosePrinting(ctxt);
	else
    {
        OXTNewAutoNameRef t_name;
        if (!ctxt . EvalExprAsNameRef(fname, EE_CLOSE_BADNAME, &t_name))
            return;

		switch (arg)	
		{	
		case OA_DRIVER:
			OXTFilesExecCloseDriver(ctxt, *t_name);
			break;	
		case OA_FILE:
			OXTFilesExecCloseFile(ctxt, *t_name);
			break;	
		case OA_PROCESS:	
			OXTFilesExecCloseProcess(ctxt, *t_name);
			break;
		case OA_SOCKET:
			OXTNetworkExecCloseSocket(ctxt, *t_name);
			break;
		default:
			break;
		}
    }
}

OXTEncryptionOp::~OXTEncryptionOp()
{
	delete ciphername;
	delete source;
	delete keystr;
	delete keylen;
	delete salt;
	delete iv;

	delete rsa_key;
	delete rsa_passphrase;
}


Parse_stat OXTEncryptionOp::parse(OXTScriptPoint &sp)
{
	//ENCRYPT|DECRYPT <SOURCE> USING <CIPHER> WITH [KEY] <PASSWORD|KEY> [AND SALT SALTVALUE] [AND IV IVVALUE] [AT BIT BIT]
	initpoint(sp);

	if (sp.parseexp(False, True, &source) != PS_NORMAL)
	{
		sp.adderror(PE_ENCRYPTION_BADSOURCE);
		return PS_ERROR;
	}

	if (sp.skip_token(SP_ENCRYPTION, TT_UNDEFINED, ENCRT_USING) != PS_NORMAL)
	{
		sp.adderror(PE_ENCRYPTION_NOCIPHER);
		return PS_ERROR;
	}

	if (sp.skip_token(SP_ENCRYPTION, TT_UNDEFINED, ENCRT_RSA) == PS_NORMAL)
	{
		is_rsa = true;
	}
	else
	{
		is_rsa = false;
		if (sp.parseexp(False, True, &ciphername) != PS_NORMAL)
		{
			sp.adderror(PE_ENCRYPTION_BADCIPHER);
			return PS_ERROR;
		}
	}

	if (sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) != PS_NORMAL)
	{
		sp.adderror(PE_ENCRYPTION_NOKEY);
		return PS_ERROR;
	}

	if (is_rsa)
	{
		if (sp.skip_token(SP_ENCRYPTION, TT_UNDEFINED, ENCRT_PUBLIC) == PS_NORMAL)
			rsa_keytype = RSAKEY_PUBKEY;
		else if (sp.skip_token(SP_ENCRYPTION, TT_UNDEFINED, ENCRT_PRIVATE) == PS_NORMAL)
			rsa_keytype = RSAKEY_PRIVKEY;
		else
		{
			sp.adderror(PE_ENCRYPTION_BADPARAM);
			return PS_ERROR;
		}
		if (sp.skip_token(SP_ENCRYPTION, TT_UNDEFINED, ENCRT_KEY) != PS_NORMAL)
		{
			sp.adderror(PE_ENCRYPTION_BADPARAM);
			return PS_ERROR;
		}
		if (sp.parseexp(True, False, &rsa_key) != PS_NORMAL)
		{
			sp.adderror(PE_ENCRYPTION_BADKEY);
			return PS_ERROR;
		}
		if (sp.skip_token(SP_FACTOR, TT_BINOP, O_AND) == PS_NORMAL)
		{
			if (sp.skip_token(SP_ENCRYPTION, TT_UNDEFINED, ENCRT_PASSPHRASE) != PS_NORMAL)
			{
				sp.adderror(PE_ENCRYPTION_BADPARAM);
				return PS_ERROR;
			}
			if (sp.parseexp(True, False, &rsa_passphrase) != PS_NORMAL)
			{
				sp.adderror(PE_ENCRYPTION_BADKEY);
				return PS_ERROR;
			}
		}
	}
	else
	{
		if (sp.skip_token(SP_ENCRYPTION, TT_UNDEFINED, ENCRT_KEY) == PS_NORMAL)
			ispassword = False;
		else
		{
			ispassword = True;
			sp.skip_token(SP_ENCRYPTION, TT_UNDEFINED, ENCRT_PASSWORD);
		}

		if (sp.parseexp(True, False, &keystr) != PS_NORMAL)
		{
			sp.adderror(PE_ENCRYPTION_BADKEY);
			return PS_ERROR;
		}

		// MW-2004-12-01: Bug 2406 - parsing error when attempting to compile 'IV'
		if (sp.skip_token(SP_FACTOR, TT_BINOP, O_AND) == PS_NORMAL)
		{
			Bool expect_iv; // True if we should check for 'IV' clause

			if (sp.skip_token(SP_ENCRYPTION, TT_UNDEFINED, ENCRT_SALT) == PS_NORMAL)
			{
				if (ispassword)
				{
					if (sp.parseexp(True, False, &salt) != PS_NORMAL)
					{
						sp.adderror(PE_ENCRYPTION_BADSALT);
						return PS_ERROR;
					}
				}
				else
				{
					sp.adderror(PE_ENCRYPTION_BADPARAM);
					return PS_ERROR;
				}

				expect_iv = sp.skip_token(SP_FACTOR, TT_BINOP, O_AND) == PS_NORMAL;
			}
			else
				expect_iv = True;

			// MW-2004-12-29: Relax syntax slightly to allow specifying an IV as well as password and salt
			if (expect_iv)
			{
				if (sp.skip_token(SP_ENCRYPTION, TT_UNDEFINED, ENCRT_IV) == PS_NORMAL)
				{
					if (sp.parseexp(True, False, &iv) != PS_NORMAL)
					{
						sp.adderror(PE_ENCRYPTION_BADIV);
						return PS_ERROR;
					}
				}
				else
				{
					sp.adderror(PE_ENCRYPTION_BADPARAM);
					return PS_ERROR;
				}
			}
		}

		if (sp.skip_token(SP_FACTOR, TT_PREP, PT_AT) == PS_NORMAL)
		{
			if (sp.parseexp(False, True, &keylen) != PS_NORMAL)
			{
				sp.adderror(PE_ENCRYPTION_BADBIT);
				return PS_ERROR;
			}
			if (sp.skip_token(SP_ENCRYPTION, TT_UNDEFINED, ENCRT_BIT) != PS_NORMAL)
			{
				sp.adderror(PE_ENCRYPTION_NOBIT);
				return PS_ERROR;
			}
		}
	}
	return PS_NORMAL;

}

void OXTEncryptionOp::exec_ctxt(OXTExecContext &ctxt)
{
    ctxt . SetTheResultToEmpty();

	if (is_rsa)
	{
        OXTAutoStringRef t_key;
        if (!ctxt . EvalExprAsStringRef(rsa_key, EE_OPEN_BADNAME, &t_key))
            return;

		OXTAutoStringRef t_passphrase;
        if (!ctxt . EvalOptionalExprAsStringRef(rsa_passphrase, kOXTEmptyString, EE_OPEN_BADNAME, &t_passphrase))
            return;

        OXTAutoStringRef t_data;
        if (!ctxt . EvalExprAsStringRef(source, EE_OPEN_BADNAME, &t_data))
            return;

		if (isdecrypt)
			OXTSecurityExecRsaDecrypt(ctxt, *t_data, rsa_keytype != RSAKEY_PRIVKEY, *t_key, *t_passphrase);
		else
			OXTSecurityExecRsaEncrypt(ctxt, *t_data, rsa_keytype != RSAKEY_PRIVKEY, *t_key, *t_passphrase);
	}
	else
	{
        OXTNewAutoNameRef t_cipher;
        if (!ctxt . EvalExprAsNameRef(ciphername, EE_OPEN_BADNAME, &t_cipher))
            return;

        OXTAutoStringRef t_key;
        if (!ctxt . EvalExprAsStringRef(keystr, EE_OPEN_BADNAME, &t_key))
            return;
		
        uinteger_t keybits;
        if (!ctxt . EvalOptionalExprAsUInt(keylen, 0, EE_OPEN_BADNAME, keybits))
            return;
        // Ensure that keybits is an uint2
        // OXT-Beyond: with the error that any other number over 2048 has. Nothing was
        // encrypted, and "it" stayed as it was, without a word.
        if (keybits > 65535)
        {
            ctxt . LegacyThrow(EE_OPEN_BADNAME);
            return;
        }

		OXTAutoStringRef t_iv;
		OXTAutoStringRef t_salt;
        if (salt != nil && !ctxt . EvalExprAsStringRef(salt, EE_OPEN_BADNAME, &t_salt))
            return;

        if (iv != nil && !ctxt . EvalExprAsStringRef(iv, EE_OPEN_BADNAME, &t_iv))
            return;

        OXTAutoStringRef t_data;
        if (!ctxt . EvalExprAsStringRef(source, EE_READ_BADAT, &t_data))
            return;

		if (ispassword)
		{
			if (isdecrypt)
				OXTSecurityExecBlockDecryptWithPassword(ctxt, *t_data, *t_cipher, *t_key, *t_salt, *t_iv, keybits);
			else
				OXTSecurityExecBlockEncryptWithPassword(ctxt, *t_data, *t_cipher, *t_key, *t_salt, *t_iv, keybits);
		}
		else
		{
			if (isdecrypt)
				OXTSecurityExecBlockDecryptWithKey(ctxt, *t_data, *t_cipher, *t_key, *t_iv, keybits);
			else
				OXTSecurityExecBlockEncryptWithKey(ctxt, *t_data, *t_cipher, *t_key, *t_iv, keybits);
		}
    }
}

OXTExport::~OXTExport()
{
	delete fname;
	delete exsdisplay;
	delete exsstack;
	delete exsrect;
	delete mname;
	delete image;
	delete dest;
	delete palette_color_count;
	delete palette_color_list;
	delete size;
    // MERG-2014-07-11: metadata array
    delete metadata;
}

// The entry "as JPG" stands for after "as" in OXTExport::parse.
static const LT kOXTExportAsJpgAlias = {"jpg", TT_UNDEFINED, EX_JPEG};

Parse_stat OXTExport::parse(OXTScriptPoint &sp)
{
	Symbol_type type;
	const LT *te = NULL;

	initpoint(sp);
	if (sp.next(type) != PS_NORMAL)
	{
		sp.adderror(PE_EXPORT_NOTYPE);
		return PS_ERROR;
	}
	if (sp.lookup(SP_EXPORT, te) == PS_NORMAL)
    {
		sformat = (Export_format)te->which;
        // MERG-2014-07-17: Bugfix because export JPEG etc was failing to set the format
        format = sformat;

		// OXT-Beyond: `export audioClip "x" to file "x.wav"` (and videoClip).
		// The words were in the export table, but what followed one was
		// never parsed, so these lines did not compile: an audioClip or
		// videoClip that names an object after it is new syntax, and every
		// line that compiled before means what it did ("export audioClip
		// to ...", with nothing after the word, still parses as it did).
		if (sformat == EX_AUDIO_CLIP || sformat == EX_VIDEO_CLIP)
		{
			Parse_stat t_to = sp.skip_token(SP_FACTOR, TT_TO);
			if (t_to == PS_NORMAL)
				sp.backup();
			else if (t_to == PS_NO_MATCH)
			{
				// back to the clip's own word, which begins the chunk
				sp.backup();
				format = EX_UNDEFINED;
				image = new (nothrow) OXTChunk(False);
				if (image->parse(sp, False) != PS_NORMAL)
				{
					sp.adderror(PE_EXPORT_BADTYPE);
					return PS_ERROR;
				}
			}
		}
    }
	else
	{
		sp.backup();
		image = new (nothrow) OXTChunk(False);
		if (image->parse(sp, False) != PS_NORMAL)
		{
			sp.adderror(PE_EXPORT_BADTYPE);
			return PS_ERROR;
		}
	}
	if (sformat == EX_SNAPSHOT)
	{
		if (sp.skip_token(SP_FACTOR, TT_FROM) == PS_NORMAL)
		{
			bool t_has_rectangle;
				
			if (sp.skip_token(SP_FACTOR, TT_PROPERTY, P_RECTANGLE) == PS_NORMAL)
			{
				if (sp.parseexp(False, True, &exsrect) != PS_NORMAL)
				{
					sp.adderror(PE_EXPORT_BADTYPE);
					return PS_ERROR;
				}
				t_has_rectangle = true;
			}
			else
				t_has_rectangle = false;
			
			if (!t_has_rectangle ||	sp.skip_token(SP_FACTOR, TT_OF) == PS_NORMAL)
			{
				Symbol_type t_type;
				const LT *t_te = NULL;

				// MW-2006-05-04: Bug 3506 - crash in specific case due to not checking result of sp.lookup
				// MW-2007-09-11: [[ Bug 5242 ]] - the alternate of this if used to fail if te == NULL, this
				//   can happen though if we are looking at a variable chunk.
				if (sp.next(t_type) == PS_NORMAL && sp.lookup(SP_FACTOR, t_te) == PS_NORMAL && t_te -> type == TT_CHUNK && Chunk_term(t_te -> which) == CT_STACK)
				{
					if (sp.parseexp(False, True, &exsstack) != PS_NORMAL)
					{
						sp.adderror(PE_IMPORT_BADFILENAME);
						return PS_ERROR;
					}
					
					sp.skip_token(SP_FACTOR, TT_OF);
					if (sp.skip_token(SP_EXPORT, TT_UNDEFINED, EX_DISPLAY) == PS_NORMAL)
						if (sp.parseexp(False, True, &exsdisplay) != PS_NORMAL)
						{
							sp.adderror(PE_EXPORT_BADTYPE);
							return PS_ERROR;
						}
				}
				else if (t_te == NULL || t_te -> type != TT_TO)
				{
					sp . backup();
					image = new (nothrow) OXTChunk(False);
					if (image -> parse(sp, False) != PS_NORMAL)
					{
						sp.adderror(PE_IMPORT_BADFILENAME);
						return PS_ERROR;
					}
					
					bool t_need_effects;
					if (sp . skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_NORMAL)
						t_need_effects = true, with_effects = true;
					else if (sp . skip_token(SP_SUGAR, TT_PREP, PT_WITHOUT) == PS_NORMAL)
						t_need_effects = true, with_effects = false;
					else
						t_need_effects = false;

					if (t_need_effects &&
						sp . skip_token(SP_SUGAR, TT_UNDEFINED, SG_EFFECTS) != PS_NORMAL)
					{
                        // MERG-2014-07-11: [[ ImageMetadata ]] Allow metadata without having to specify effects
                        if (with_effects && sp . skip_token(SP_FACTOR, TT_PROPERTY, P_METADATA) == PS_NORMAL)
                        {
                            sp . backup();
                            sp . backup();
                        }
                        else
                        {
                            sp.adderror(PE_IMPORT_BADFILENAME);
                            return PS_ERROR;
                        }
					}
				}
			}
		}
        
        if (sp . skip_token(SP_FACTOR, TT_PREP, PT_AT) == PS_NORMAL)
		{
			if (sp . skip_token(SP_FACTOR, TT_PROPERTY, P_SIZE) != PS_NORMAL ||
				sp . parseexp(False, True, &size) != PS_NORMAL)
			{
				sp.adderror(PE_IMPORT_BADFILENAME);
				return PS_ERROR;
			}
		}
	}
    
    // MERG-2014-07-11: [[ ImageMetadata ]] metadata array
    bool t_is_image;
    t_is_image = false;
    if (sp . skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_NORMAL || sp . skip_token(SP_FACTOR, TT_BINOP, O_AND) == PS_NORMAL )
    {
        if (sp . skip_token(SP_FACTOR, TT_PROPERTY, P_METADATA) != PS_NORMAL ||
            sp . parseexp(False, True, &metadata) != PS_NORMAL)
        {
            sp.adderror(PE_IMPORT_BADFILENAME);
            return PS_ERROR;
        }
        t_is_image = true;
    }
    
	if (sp.skip_token(SP_FACTOR, TT_TO) != PS_NORMAL)
	{
		sp.adderror(PE_EXPORT_NOTO);
		return PS_ERROR;
	}

    if (!t_is_image &&
        sp.skip_token(SP_VALIDATION, TT_UNDEFINED, IV_ARRAY) == PS_NORMAL)
    {
        dest = new (nothrow) OXTChunk(True);
        if (dest->parse(sp, False) != PS_NORMAL)
        {
            sp.adderror(PE_EXPORT_NOARRAY);
            return PS_ERROR;
        }
        sformat = EX_OBJECT;
    }
    else
    {
        if (sp.skip_token(SP_OPEN, TT_UNDEFINED) == PS_NORMAL)
        {
            if (sp.parseexp(False, True, &fname) != PS_NORMAL)
            {
                sp.adderror(PE_EXPORT_BADFILENAME);
                return PS_ERROR;
            }
        }
        else
        {
            dest = new (nothrow) OXTChunk(True);
            if (dest->parse(sp, False) != PS_NORMAL)
            {
                sp.adderror(PE_EXPORT_NOFILE);
                return PS_ERROR;
            }
        }

        if (sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_NORMAL)
        {
            if (sp.skip_token(SP_EXPORT, TT_UNDEFINED) != PS_NORMAL)
            {
                sp.adderror(PE_EXPORT_NOMASK);
                return PS_ERROR;
            }
            if (sp.parseexp(False, True, &mname) != PS_NORMAL)
            {
                sp.adderror(PE_EXPORT_BADMASKNAME);
                return PS_ERROR;
            }
        }

        if (sp.skip_token(SP_FACTOR, TT_PREP, PT_AS) == PS_NORMAL)
        {
            if (sp.next(type) != PS_NORMAL)
            {
                sp.adderror(PE_EXPORT_BADTYPE);
                return PS_ERROR;
            }
            // OXT-Beyond: "as JPG" is taken as "as JPEG", the same as in
            // OXT Lite, so 'export snapshot ... to file "x.jpg" as JPG'
            // compiles (it was "export: bad image or image type
            // expression"). Only here after "as", where nothing but a
            // format word could ever stand, so no line that compiled
            // before changes; "jpg" is not added to the export table,
            // where it would turn 'export jpg to ...' (an object chunk)
            // into a format.
            if (sp.lookup(SP_EXPORT, te) != PS_NORMAL)
            {
                if (type == ST_ID &&
                    OXTStringIsEqualToCString(sp.gettoken_stringref(), "jpg", kOXTCompareCaseless))
                    te = &kOXTExportAsJpgAlias;
                else
                {
                    sp.adderror(PE_EXPORT_BADTYPE);
                    return PS_ERROR;
                }
            }
            format = (Export_format)te->which;
            if (format == EX_RAW)
            {
                Export_format t_format_list[] = {EX_RAW_ARGB, EX_RAW_ABGR, EX_RAW_RGBA, EX_RAW_BGRA};
                Export_format t_format = EX_RAW;
                for (uint32_t i=0; i<(sizeof(t_format_list) / sizeof(t_format_list[0])); i++)
                {
                    if (sp.skip_token(SP_EXPORT, TT_UNDEFINED, t_format_list[i]) == PS_NORMAL)
                    {
                        t_format = t_format_list[i];
                        break;
                    }
                }
                format = t_format;
            }
            if (format == EX_GIF || format == EX_PNG || OXTU_israwimageformat(format))
            {
                if (sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_NORMAL)
                {
                    if (sp.skip_token(SP_COMMAND, TT_STATEMENT, S_PALETTE) == PS_NORMAL)
                    {
                        if (sp.parseexp(False, True, &palette_color_list) != PS_NORMAL)
                        {
                            sp.adderror(PE_EXPORT_BADPALETTE);
                            return PS_ERROR;
                        }
                        palette_type = kOXTImagePaletteTypeCustom;
                        // palette specified.  if raw format then export as indexed data
                        if (format == EX_RAW)
                            format = EX_RAW_INDEXED;
                    }
                    else if (sp.skip_token(SP_SUGAR, TT_UNDEFINED, SG_STANDARD) == PS_NORMAL)
                    {
                        if (sp.skip_token(SP_COMMAND, TT_STATEMENT, S_PALETTE) != PS_NORMAL)
                        {
                            sp.adderror(PE_EXPORT_BADPALETTE);
                            return PS_ERROR;
                        }
                        palette_type = kOXTImagePaletteTypeWebSafe;
                    }
                    else if (sp.skip_token(SP_SUGAR, TT_UNDEFINED, SG_OPTIMIZED) == PS_NORMAL)
                    {
                        if (sp.skip_token(SP_COMMAND, TT_STATEMENT, S_PALETTE) != PS_NORMAL)
                        {
                            sp.adderror(PE_EXPORT_BADPALETTE);
                            return PS_ERROR;
                        }
                        palette_type = kOXTImagePaletteTypeOptimal;
                    }
                    else if (sp.parseexp(False, True, &palette_color_count) == PS_NORMAL)
                    {
                        if (sp.skip_token(SP_VALIDATION, TT_UNDEFINED, IV_COLOR) != PS_NORMAL)
                        {
                            sp.adderror(PE_EXPORT_BADPALETTE);
                            return PS_ERROR;
                        }
                        sp.skip_token(SP_SUGAR, TT_UNDEFINED, SG_OPTIMIZED);
                        if (sp.skip_token(SP_COMMAND, TT_STATEMENT, S_PALETTE) != PS_NORMAL)
                        {
                            sp.adderror(PE_EXPORT_BADPALETTE);
                            return PS_ERROR;
                        }
                        palette_type = kOXTImagePaletteTypeOptimal;
                    }
                    else
                    {
                        sp.adderror(PE_EXPORT_BADPALETTE);
                        return PS_ERROR;
                    }
                }
                if (format == EX_RAW)
                    format = EX_RAW_ARGB;
            }
        }
    }
    
	return PS_NORMAL;
}

void OXTExport::exec_ctxt(OXTExecContext &ctxt)
{
    // Export can set the result (an object that is not an image, below), so
    // start each export from an empty one: otherwise a successful export
    // straight after a failed one would still report the failure.
    ctxt . SetTheResultToEmpty();

    if (sformat == EX_OBJECT)
    {
        if (image == nil)
        {
            ctxt . LegacyThrow(EE_EXPORT_NOTANIMAGE);
            return;
        }
        
        OXTObject *optr = NULL;
        //get image from chunk
        uint4 parid;
        if (!image->getobj(ctxt, optr, parid, True))
        {
            ctxt . LegacyThrow(EE_EXPORT_NOSELECTED);
            return;
        }
        
        OXTAutoArrayRef t_array;
        OXTInterfaceExecExportObjectToArray(ctxt, optr, &t_array);
        if (ctxt . HasError())
            return;
        
        dest->set(ctxt, PT_INTO, *t_array);
        if (ctxt . HasError())
        {
            ctxt . LegacyThrow(EE_EXPORT_CANTWRITE);
            return;
        }
        
        return;
    }
    
    OXTAutoDataRef t_return_data;
    OXTAutoStringRef t_filename;
    if (!ctxt . EvalOptionalExprAsNullableStringRef(fname, EE_EXPORT_BADNAME, &t_filename))
        return;

	OXTAutoStringRef t_mask_filename;
    if (!ctxt . EvalOptionalExprAsNullableStringRef(mname, EE_EXPORT_BADNAME, &t_mask_filename))
        return;
    
    // MERG-2014-07-11: metadata array
    OXTAutoArrayRef t_metadata_array;
    OXTImageMetadata t_metadata;
    if (!ctxt . EvalOptionalExprAsArrayRef(metadata, kOXTEmptyArray , EE_EXPORT_NOSELECTED, &t_metadata_array))
        return;

    OXTImageParseMetadata(ctxt, *t_metadata_array, t_metadata);

	OXTObject *optr = NULL;
	if (image != NULL)
	{
		//get image from chunk
		uint4 parid;
        if (!image->getobj(ctxt, optr, parid, True))
        {
            ctxt . LegacyThrow(EE_EXPORT_NOSELECTED);
            return;
        }
	}
	OXTObjectHandle t_there(optr);

	// OXT-Beyond: an audioClip or videoClip named after its own word
	if ((sformat == EX_AUDIO_CLIP || sformat == EX_VIDEO_CLIP) && optr != NULL)
	{
		exec_clip(ctxt, optr, *t_filename);
		return;
	}

	// Without "snapshot" the object is exported as an image, so it must be
	// one: 'export group "x" to file "x.png" as PNG' used to treat the group
	// as an image and crash the engine. Another object exports nothing and
	// says why in the result, rather than throwing, because a field (which
	// did not crash) used to export nothing without an error, and scripts
	// that relied on that must run as before.
	if (sformat != EX_SNAPSHOT && optr != NULL && optr -> gettype() != CT_IMAGE)
	{
		ctxt . SetTheResultToStaticCString("export: selected object is not an image");
		return;
	}

	OXTInterfaceImagePaletteSettings t_settings;
	OXTInterfaceImagePaletteSettings *t_settings_ptr = nil;

    switch (palette_type)
    {
    case kOXTImagePaletteTypeCustom:
        {
        OXTColor *t_colors;
        uindex_t t_count;
        OXTAutoStringRef t_input;
        if (!ctxt . EvalExprAsStringRef(palette_color_list, EE_EXPORT_BADPALETTE, &t_input))
            return;

        if (OXTStringIsEmpty(*t_input)
                || !OXTImageParseColourList(*t_input, t_count, t_colors))
        {
            ctxt . LegacyThrow(EE_EXPORT_BADPALETTE);
            return;
        }

        OXTInterfaceMakeCustomImagePaletteSettings(ctxt, t_colors, t_count, t_settings);
        t_settings_ptr = &t_settings;
        }
        break;
    case kOXTImagePaletteTypeOptimal:
        {
        integer_t *t_count_ptr = nil;
        integer_t t_count;
        if (!ctxt . EvalOptionalExprAsInt(palette_color_count, 0, EE_EXPORT_BADPALETTESIZE, t_count))
            return;

        if (t_count != 0)
            t_count_ptr = &t_count;

        OXTInterfaceMakeOptimalImagePaletteSettings(ctxt, t_count_ptr, t_settings);
        t_settings_ptr = &t_settings;
        }
        break;
    case kOXTImagePaletteTypeWebSafe:
        OXTInterfaceMakeWebSafeImagePaletteSettings(ctxt, t_settings);
        t_settings_ptr = &t_settings;
        break;
    case kOXTImagePaletteTypeEmpty:
        t_settings . type = kOXTImagePaletteTypeEmpty;
        break;
    }

    // AL-2014-10-27: [[ Bug 13804 ]] Make sure execution stops here if there was an error creating palette settings
    if (ctxt . HasError() || !ctxt . EnsureObjectIsThere(t_there, EE_EXPORT_NOSELECTED))
        return;
    
    bool t_success;
    if (sformat == EX_SNAPSHOT)
    {
        OXTRectangle *t_rect_ptr;
        OXTRectangle t_rect;

        t_rect_ptr = &t_rect;

        t_success = ctxt . EvalOptionalExprAsRectangle(exsrect, nil, EE_IMPORT_BADNAME, t_rect_ptr);
            
        OXTPoint t_size;
        OXTPoint *t_size_ptr = nil;
            
        t_size_ptr = &t_size;
        
        if (t_success)
            t_success = ctxt . EvalOptionalExprAsPoint(size, nil, EE_EXPORT_NOSELECTED, t_size_ptr) &&
                ctxt . EnsureObjectIsThere(t_there, EE_EXPORT_NOSELECTED);
       
        if (t_success)
        {
            if (exsstack != NULL)
            {
                OXTAutoStringRef t_stack_name, t_display;
                
                t_success = ctxt . EvalExprAsStringRef(exsstack, EE_EXPORT_NOSELECTED, &t_stack_name);
                
                if (t_success)
                    t_success = ctxt . EvalOptionalExprAsNullableStringRef(exsdisplay, EE_EXPORT_NOSELECTED, &t_display);
                
                if (t_success)
                {
					if (*t_filename == nil)
						OXTInterfaceExecExportSnapshotOfStack(ctxt, *t_stack_name, *t_display, t_rect_ptr, t_size_ptr, format, t_settings_ptr, &t_metadata, &t_return_data);
					else
						OXTInterfaceExecExportSnapshotOfStackToFile(ctxt, *t_stack_name, *t_display, t_rect_ptr, t_size_ptr, format, t_settings_ptr, &t_metadata, *t_filename, *t_mask_filename);
				}
			}
            else if (optr != NULL)
            {
                
                if (*t_filename == nil)
                    OXTInterfaceExecExportSnapshotOfObject(ctxt, optr, t_rect_ptr, with_effects, t_size_ptr, format, t_settings_ptr, &t_metadata, &t_return_data);
                else
                    OXTInterfaceExecExportSnapshotOfObjectToFile(ctxt, optr, t_rect_ptr, with_effects, t_size_ptr, format, t_settings_ptr, &t_metadata, *t_filename, *t_mask_filename);
            }
            else
            {
                if (*t_filename == nil)
                    OXTInterfaceExecExportSnapshotOfScreen(ctxt, t_rect_ptr, t_size_ptr, format, t_settings_ptr, &t_metadata, &t_return_data);
                else
                    OXTInterfaceExecExportSnapshotOfScreenToFile(ctxt, t_rect_ptr, t_size_ptr, format, t_settings_ptr, &t_metadata, *t_filename, *t_mask_filename);
            }
        }
	}
	else
	{
		if (*t_filename == nil)
			OXTInterfaceExecExportImage(ctxt, (OXTImage *)optr, format, t_settings_ptr, &t_metadata, &t_return_data);
		else
			OXTInterfaceExecExportImageToFile(ctxt, (OXTImage *)optr, format, t_settings_ptr, &t_metadata, *t_filename, *t_mask_filename);
	}
    
    OXTInterfaceImagePaletteSettingsFree(ctxt, t_settings);

	if (*t_return_data != nil)
	{
        dest->set(ctxt, PT_INTO, *t_return_data);

        if (ctxt . HasError())
		{
            ctxt . LegacyThrow(EE_EXPORT_CANTWRITE);
            return;
        }
    }
}

// OXT-Beyond: `export audioClip "x" to file "x.wav" [as wave|aiff|ulaw]`
// writes the clip as a sound file with its header, WAV, AIFF or AU (Sun's
// .au, which "ulaw" names, as MetaCard's import did), as `as` says or else
// as the file's extension does (".aif", ".aiff", ".aifc"; ".au", ".snd";
// any other is WAV); `to <container>` puts a WAV file's bytes there unless
// `as` says otherwise. `export videoClip "x" to file "x.mov"` writes the
// bytes of the file the clip was imported from, which is all a videoClip
// keeps. An export that cannot be made writes nothing and says why in the
// result, as an export of an object that is not an image does.
void OXTExport::exec_clip(OXTExecContext &ctxt, OXTObject *p_object, OXTStringRef p_filename)
{
	Chunk_term t_want = sformat == EX_AUDIO_CLIP ? CT_AUDIO_CLIP : CT_VIDEO_CLIP;
	if (p_object -> gettype() != t_want)
	{
		ctxt . SetTheResultToStaticCString(sformat == EX_AUDIO_CLIP ?
		                                   "export: selected object is not an audioClip" :
		                                   "export: selected object is not a videoClip");
		return;
	}

	OXTAutoDataRef t_data;
	if (sformat == EX_AUDIO_CLIP)
	{
		OXTAudioFileContainer t_container;
		switch (format)
		{
		case EX_UNDEFINED:
			t_container = kOXTAudioFileWave;
			if (p_filename != nil)
			{
				OXTAutoStringRefAsUTF8String t_name;
				if (t_name . Lock(p_filename))
					t_container = OXTAudioFileContainerForName(*t_name);
			}
			break;
		case EX_WAVE:
			t_container = kOXTAudioFileWave;
			break;
		case EX_AIFF:
			t_container = kOXTAudioFileAiff;
			break;
		case EX_ULAW:
			t_container = kOXTAudioFileAu;
			break;
		default:
			ctxt . SetTheResultToStaticCString("export: an audioClip exports as wave, aiff or ulaw");
			return;
		}

		uint8_t *t_file;
		size_t t_file_size;
		if (!static_cast<OXTAudioClip *>(p_object) -> exportfile(t_container, t_file, t_file_size))
		{
			if (OXTNoMemoryIsWhy())
			{
				ctxt . Throw();
				return;
			}
			ctxt . SetTheResultToStaticCString("export: the audioClip's samples can't be written as a sound file");
			return;
		}
		bool t_made = OXTDataCreateWithBytesAndRelease((byte_t *)t_file, (uindex_t)t_file_size, &t_data);
		if (!t_made)
		{
			free(t_file);
			ctxt . Throw();
			return;
		}
	}
	else
	{
		if (format != EX_UNDEFINED)
		{
			ctxt . SetTheResultToStaticCString("export: a videoClip exports as the file it was imported from");
			return;
		}
		uint4 t_size;
		const uint1 *t_bytes = static_cast<OXTVideoClip *>(p_object) -> getdata(t_size);
		if (!OXTDataCreateWithBytes(t_bytes, t_bytes != nil ? t_size : 0, &t_data))
		{
			ctxt . Throw();
			return;
		}
	}

	if (p_filename != nil)
	{
		if (!ctxt . EnsureDiskAccessIsAllowed())
			return;
		if (!OXTS_savebinaryfile(p_filename, *t_data))
			ctxt . LegacyThrow(EE_EXPORT_CANTOPEN);
		return;
	}

	dest->set(ctxt, PT_INTO, *t_data);
	if (ctxt . HasError())
		ctxt . LegacyThrow(EE_EXPORT_CANTWRITE);
}

////////////////////////////////////////////////////////////////////////////////

OXTFilter::~OXTFilter()
{
	delete container;
	delete target;
	delete source;
	delete pattern;
}

// JS-2013-07-01: [[ EnhancedFilter ]] Rewritten to support new filter syntax.
Parse_stat OXTFilter::parse(OXTScriptPoint &sp)
{
	Parse_errors t_error;
	t_error = PE_UNDEFINED;
    
	initpoint(sp);

	// Parse the chunk type (if present)
	if (t_error == PE_UNDEFINED)
	{
		// First check for 'lines' or 'items'.
		if (sp.skip_token(SP_FACTOR, TT_CLASS, CT_LINE) == PS_NORMAL)
			chunktype = CT_LINE;
		else if (sp.skip_token(SP_FACTOR, TT_CLASS, CT_ITEM) == PS_NORMAL)
			chunktype = CT_ITEM;
        else if (sp.skip_token(SP_FACTOR, TT_FUNCTION, F_KEYS) == PS_NORMAL)
            chunktype = CT_KEY;
        else if (sp.skip_token(SP_FACTOR, TT_CLASS, CT_ELEMENT) == PS_NORMAL)
            chunktype = CT_ELEMENT;
        // If we parsed a chunk then ensure there's an 'of'
		if (chunktype != CT_UNDEFINED && sp.skip_token(SP_FACTOR, TT_OF) != PS_NORMAL)
			t_error = PE_FILTER_BADDEST;
    }
    
    // If there was no error and no chunk type then default to line
    if (t_error == PE_UNDEFINED && chunktype == CT_UNDEFINED)
        chunktype = CT_LINE;
    
	// Next parse the source container or expression
	if (t_error == PE_UNDEFINED)
	{
		OXTScriptPoint tsp(sp);
		container = new (nothrow) OXTChunk(True);
		bool t_is_container;
		{
			OXTErrorsLocked t_locked;
			t_is_container = container->parse(sp, False) == PS_NORMAL;
		}
		if (!t_is_container)
		{
			sp = tsp;
			delete container;
			container = NULL;
			if (sp.parseexp(True, True, &source) != PS_NORMAL)
			{
				t_error = PE_FILTER_BADDEST;
			}
        }
    }

	// Now look for the filter mode
	if (t_error == PE_UNDEFINED)
	{
		if (sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_NORMAL)
			discardmatches = False;
		else if (sp.skip_token(SP_SUGAR, TT_PREP, PT_WITHOUT) == PS_NORMAL)
			discardmatches = True;
		else if (sp.skip_token(SP_SUGAR, TT_UNDEFINED, SG_MATCHING) == PS_NORMAL)
			discardmatches = False;
		else if (sp.skip_token(SP_FACTOR, TT_UNOP, O_NOT) == PS_NORMAL
				 && sp.skip_token(SP_SUGAR, TT_UNDEFINED, SG_MATCHING) == PS_NORMAL)
			discardmatches = True;
        else if (sp.skip_token(SP_MARK, TT_UNDEFINED, OXT_WHERE) == PS_NORMAL)
        {
            discardmatches = False;
            matchmode = MA_EXPRESSION;
        }
		else
			t_error = PE_FILTER_NOWITH;
	}

	// Now look for the optional pattern match mode
	if (t_error == PE_UNDEFINED && matchmode == MA_UNDEFINED)
	{
		if (sp.skip_token(SP_SUGAR, TT_UNDEFINED, SG_REGEX) == PS_NORMAL)
			matchmode = MA_REGEX;
        else if (sp.skip_token(SP_SUGAR, TT_UNDEFINED, SG_WILDCARD) == PS_NORMAL)
			matchmode = MA_WILDCARD;
        // Skip the optional pattern keyword
		sp.skip_token(SP_SUGAR, TT_UNDEFINED, SG_PATTERN);
	}
    
    if (matchmode == MA_UNDEFINED)
        matchmode = MA_WILDCARD;

	// Now parse the pattern expression
	if (t_error == PE_UNDEFINED && sp.parseexp(False, True, &pattern) != PS_NORMAL)
		t_error = PE_FILTER_BADEXP;

	// Finally check for the (optional) 'into' clause
	if (t_error == PE_UNDEFINED)
	{
		if (sp.skip_token(SP_FACTOR, TT_PREP, PT_INTO) == PS_NORMAL)
		{
			target = new (nothrow) OXTChunk(True);
			if (target->parse(sp, False) != PS_NORMAL)
				t_error = PE_FILTER_BADDEST;
        }
	}

	// If we encountered an error, add it to the parse error stack and fail.
	if (t_error != PE_UNDEFINED)
	{
		sp.adderror(t_error);
		return PS_ERROR;
	}

	// Success!
	return PS_NORMAL;
}

// JS-2013-07-01: [[ EnhancedFilter ]] Rewritten to support new syntax.
void OXTFilter::exec_ctxt(OXTExecContext &ctxt)
{
    OXTAutoValueRef t_source;
    OXTAutoStringRef t_pattern;
    
    OXTSamePlace t_same;
    if (container != NULL)
    {
        if (!t_same . Begin(ctxt, container) ||
            !ctxt . EvalExprAsValueRef(container, EE_FILTER_CANTGET, &t_source))
            return;
    }
    else
    {
        if (!ctxt . EvalExprAsValueRef(source, EE_FILTER_CANTGET, &t_source))
            return;
    }
    
    if (matchmode != MA_EXPRESSION)
    {
        if (!ctxt . EvalExprAsStringRef(pattern, EE_FILTER_CANTGETPATTERN, &t_pattern))
            return;
    }
        
    OXTAutoStringRef t_source_string;
    OXTAutoArrayRef t_source_array;
    
    if (chunktype == CT_LINE || chunktype == CT_ITEM)
    {
        if (!ctxt . ConvertToString(*t_source, &t_source_string))
        {
            ctxt . LegacyThrow(EE_FILTER_CANTGET);
            return;
        }
    }
    else
    {
        if (!ctxt . ConvertToArray(*t_source, &t_source_array))
        {
            ctxt . LegacyThrow(EE_FILTER_CANTGET);
            return;
        }
    }
    
    bool stat;
    
    if (chunktype == CT_LINE || chunktype == CT_ITEM)
    {
        OXTAutoStringRef t_output_string;
        
        if (matchmode == MA_REGEX)
            OXTStringsExecFilterRegex(ctxt, *t_source_string, *t_pattern, discardmatches == True, chunktype == CT_LINE, &t_output_string);
        else if (matchmode == MA_EXPRESSION)
            OXTStringsExecFilterExpression(ctxt, *t_source_string, pattern, discardmatches == True, chunktype == CT_LINE, &t_output_string);
        else
            OXTStringsExecFilterWildcard(ctxt, *t_source_string, *t_pattern, discardmatches == True, chunktype == CT_LINE, &t_output_string);
        
        if (*t_output_string != nil)
        {
            if (target != nil)
                stat = target -> set(ctxt, PT_INTO, *t_output_string);
            else if (container != nil)
                stat = container -> set(ctxt, PT_INTO, *t_output_string);
            else
            {
                ctxt . SetItToValue(*t_output_string);
                stat = true;
            }
                
            if (!stat)
            {
                ctxt . LegacyThrow(EE_FILTER_CANTSET);
                return;
            }
        }
        else if (target == nil && container == nil)
        {
            ctxt . SetItToEmpty();
        }
    }
    else
    {
        OXTAutoArrayRef t_output_array;
        
        if (matchmode == MA_REGEX)
            OXTArraysExecFilterRegex(ctxt, *t_source_array, *t_pattern, discardmatches == True, chunktype == CT_KEY, &t_output_array);
        else if (matchmode == MA_EXPRESSION)
            OXTArraysExecFilterExpression(ctxt, *t_source_array, pattern, discardmatches == True, chunktype == CT_KEY, &t_output_array);
        else
            OXTArraysExecFilterWildcard(ctxt, *t_source_array, *t_pattern, discardmatches == True, chunktype == CT_KEY, &t_output_array);
        
        if (*t_output_array != nil)
        {
            if (target != nil)
                stat = target -> set(ctxt, PT_INTO, *t_output_array);
            else if (container != nil)
                stat = container -> set(ctxt, PT_INTO, *t_output_array);
            else
            {
                ctxt . SetItToValue(*t_output_array);
                stat = true;
            }
            
            if (!stat)
            {
                ctxt . LegacyThrow(EE_FILTER_CANTSET);
                return;
            }
        }
        else if (target == nil && container == nil)
        {
            ctxt . SetItToEmpty();
        }

    }
    
    if (ctxt . HasError())
        ctxt . LegacyThrow(EE_FILTER_CANTSET);
}

////////////////////////////////////////////////////////////////////////////////

OXTImport::~OXTImport()
{
	delete fname;
	delete mname;
	delete dname;
	delete container;
	delete size;
}

// import snapshot [ from rectangle <expr> [of window <window>] [of display <display>] ]
Parse_stat OXTImport::parse(OXTScriptPoint &sp)
{
	Symbol_type type;
	const LT *te = NULL;

	initpoint(sp);
	if (sp.next(type) != PS_NORMAL)
	{
		sp.adderror(PE_IMPORT_NOTYPE);
		return PS_ERROR;
	}
	if (sp.lookup(SP_EXPORT, te) != PS_NORMAL)
	{
        if (sp.lookup(SP_FACTOR, te) != PS_NORMAL ||
            te -> type != TT_CHUNK ||
            te -> which != CT_WIDGET)
        {
            sp.adderror(PE_IMPORT_BADTYPE);
            return PS_ERROR;
        }
        format = EX_OBJECT;
	}
    else
        format = (Export_format)te->which;
	if (format == EX_SNAPSHOT)
	{
		if (sp.skip_token(SP_FACTOR, TT_FROM) == PS_NORMAL)
		{
			bool t_has_rectangle;
		
			if (sp.skip_token(SP_FACTOR, TT_PROPERTY, P_RECTANGLE) == PS_NORMAL)
			{
				if (sp.parseexp(False, True, &fname) != PS_NORMAL)
				{
					sp.adderror(PE_IMPORT_BADFILENAME);
					return PS_ERROR;
				}
			
				t_has_rectangle = true;
			}
			else
				t_has_rectangle = false;

			if (!t_has_rectangle || sp.skip_token(SP_FACTOR, TT_OF) == PS_NORMAL)
			{
				Symbol_type t_type;
				const LT *t_te = NULL;

				// MW-2006-03-24: Bug 3442 - crash in specific case due to not checking result of sp.lookup
				if (sp.next(t_type) == PS_NORMAL && sp.lookup(SP_FACTOR, t_te) == PS_NORMAL && t_te -> type == TT_CHUNK && t_te -> which == CT_STACK)
				{
					if (sp.parseexp(False, True, &mname) != PS_NORMAL)
					{
						sp.adderror(PE_IMPORT_BADFILENAME);
						return PS_ERROR;
					}

					sp.skip_token(SP_FACTOR, TT_OF);
					if (sp.skip_token(SP_EXPORT, TT_UNDEFINED, EX_DISPLAY) == PS_NORMAL)
						if (sp.parseexp(False, True, &dname) != PS_NORMAL)
						{
							sp.adderror(PE_IMPORT_BADFILENAME);
							return PS_ERROR;
						}
				}
				else
				{
					sp . backup();
					container = new (nothrow) OXTChunk(False);
					if (container -> parse(sp, False) != PS_NORMAL)
					{
						sp.adderror(PE_IMPORT_BADFILENAME);
						return PS_ERROR;
					}

					bool t_need_effects;
					if (sp . skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_NORMAL)
						t_need_effects = true, with_effects = true;
					else if (sp . skip_token(SP_SUGAR, TT_PREP, PT_WITHOUT) == PS_NORMAL)
						t_need_effects = true, with_effects = false;
					else
						t_need_effects = false;

					if (t_need_effects &&
						sp . skip_token(SP_SUGAR, TT_UNDEFINED, SG_EFFECTS) != PS_NORMAL)
					{
						sp.adderror(PE_IMPORT_BADFILENAME);
						return PS_ERROR;
					}
				}
			}
		}
		
		// MW-2014-02-20: [[ Bug 11811 ]] Add the 'at size' clause to screen snapshot.
		if (sp . skip_token(SP_FACTOR, TT_PREP, PT_AT) == PS_NORMAL)
		{
			if (sp . skip_token(SP_FACTOR, TT_PROPERTY, P_SIZE) != PS_NORMAL ||
				sp . parseexp(False, True, &size) != PS_NORMAL)
			{
				sp.adderror(PE_IMPORT_BADFILENAME);
				return PS_ERROR;
			}
		}
		return PS_NORMAL;
	}
    
	if (sp.skip_token(SP_FACTOR, TT_FROM) != PS_NORMAL)
	{
		sp.adderror(PE_IMPORT_NOFROM);
		return PS_ERROR;
	}
    if (sp.skip_token(SP_VALIDATION, TT_UNDEFINED, IV_ARRAY) == PS_NORMAL)
    {
        if (sp.parseexp(False, True, &fname) != PS_NORMAL)
        {
            sp.adderror(PE_IMPORT_NOARRAY);
            return PS_ERROR;
        }
    }
    else
    {
        if (sp.skip_token(SP_OPEN, TT_UNDEFINED) != PS_NORMAL)
        {
            sp.adderror(PE_IMPORT_NOFILE);
            return PS_ERROR;
        }
        if (sp.parseexp(False, True, &fname) != PS_NORMAL)
        {
            sp.adderror(PE_IMPORT_BADFILENAME);
            return PS_ERROR;
        }
        if (sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_NORMAL)
        {
            if (sp.skip_token(SP_EXPORT, TT_UNDEFINED) != PS_NORMAL)
            {
                sp.adderror(PE_IMPORT_NOMASK);
                return PS_ERROR;
            }
            if (sp.parseexp(False, True, &mname) != PS_NORMAL)
            {
                sp.adderror(PE_IMPORT_BADMASKNAME);
                return PS_ERROR;
            }
        }
    }
	if (sp.skip_token(SP_FACTOR, TT_IN) == PS_NORMAL
	        || sp.skip_token(SP_FACTOR, TT_PREP) == PS_NORMAL)
	{
		container = new (nothrow) OXTChunk(False);
		if (container->parse(sp, False) != PS_NORMAL)
		{
			sp.adderror(PE_CREATE_BADBGORCARD);
			return PS_ERROR;
		}
	}
	return PS_NORMAL;
}

void OXTImport::exec_ctxt(OXTExecContext &ctxt)
{
	if (format == EX_SNAPSHOT)
    {
        OXTRectangle t_rectangle;
        OXTRectangle *t_rect_ptr;

        t_rect_ptr = &t_rectangle;

        if (!ctxt . EvalOptionalExprAsRectangle(fname, nil, EE_IMPORT_BADNAME, t_rect_ptr))
            return;

        OXTPoint t_size;
        OXTPoint *t_size_ptr = &t_size;
        
        if (!ctxt . EvalOptionalExprAsPoint(size, nil, EE_IMPORT_NOSELECTED, t_size_ptr))
            return;
        
		if (container != NULL)
		{
			OXTObject *t_parent = nil;
			uint4 parid;

            if (!container->getobj(ctxt, t_parent, parid, True))
			{
                ctxt . LegacyThrow(EE_IMPORT_BADNAME);
                return;
			}

			OXTInterfaceExecImportSnapshotOfObject(ctxt, t_parent, t_rect_ptr, with_effects, t_size_ptr);
		}
        else if (mname != NULL)
        {
            OXTAutoStringRef t_stack;
            if (!ctxt . EvalExprAsStringRef(mname, EE_IMPORT_BADNAME, &t_stack))
                return;

			OXTAutoStringRef t_display;
            if (!ctxt . EvalOptionalExprAsNullableStringRef(dname, EE_IMPORT_BADNAME, &t_display))
                return;
			// MW-2014-02-20: [[ Bug 11811 ]] Pass the wanted size to the snapshot method.
			OXTInterfaceExecImportSnapshotOfStack(ctxt, *t_stack, *t_display, t_rect_ptr, t_size_ptr);
		}
		else
            // MW-2014-02-20: [[ Bug 11811 ]] Pass the wanted size to the snapshot method.
			OXTInterfaceExecImportSnapshotOfScreen(ctxt, t_rect_ptr, t_size_ptr);
	}
	else if (format == EX_OBJECT)
    {
        OXTAutoArrayRef t_array;
        if (!ctxt . EvalExprAsArrayRef(fname, EE_IMPORT_BADARRAY, &t_array))
            return;
        
        OXTObject *parent = NULL;
        if (container != NULL)
        {
            uint4 parid;
            if (!container->getobj(ctxt, parent, parid, True)
                || (parent->gettype() != CT_GROUP && parent->gettype() != CT_CARD))
            {
                ctxt . LegacyThrow(EE_CREATE_BADBGORCARD);
                return;
            }
        }
        
        OXTInterfaceExecImportObjectFromArray(ctxt, *t_array, parent);
    }
    else
	{
		OXTAutoStringRef t_filename;
        if (!ctxt . EvalOptionalExprAsNullableStringRef(fname, EE_IMPORT_BADNAME, &t_filename))
            return;

		switch (format)
		{
            case EX_AUDIO_CLIP:
                OXTInterfaceExecImportAudioClip(ctxt, *t_filename);
                break;
            case EX_VIDEO_CLIP:
                OXTInterfaceExecImportVideoClip(ctxt, *t_filename);
                break;
            case EX_EPS:
                OXTLegacyExecImportEps(ctxt, *t_filename);
                break;
            case EX_STACK:
                OXTLegacyExecImportHypercardStack(ctxt, *t_filename);
                break;
            default:
			{
				OXTObject *parent = NULL;
				if (container != NULL)
				{
                    uint4 parid;
                    if (!container->getobj(ctxt, parent, parid, True)
                            || (parent->gettype() != CT_GROUP && parent->gettype() != CT_CARD))
					{
                        ctxt . LegacyThrow(EE_CREATE_BADBGORCARD);
                        return;
					}
				}
				OXTAutoStringRef t_mask_filename;

                OXTObjectHandle t_there(parent);
                if (!ctxt . EvalOptionalExprAsNullableStringRef(mname, EE_IMPORT_BADNAME, &t_mask_filename) ||
                    !ctxt . EnsureObjectIsThere(t_there, EE_CREATE_BADBGORCARD))
                    return;

				OXTInterfaceExecImportImage(ctxt, *t_filename, *t_mask_filename, parent);
			}
                break;
		}
    }
}

OXTKill::~OXTKill()
{
	delete sig;
	delete pname;
}

Parse_stat OXTKill::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	if (sp.skip_token(SP_OPEN, TT_UNDEFINED, OA_PROCESS) != PS_NORMAL)
	{
		if (sp.parseexp(False, True, &sig) != PS_NORMAL)
		{
			sp.adderror(PE_KILL_NOPROCESS);
			return PS_ERROR;
		}
		if (sp.skip_token(SP_OPEN, TT_UNDEFINED, OA_PROCESS) != PS_NORMAL)
		{
			sp.adderror(PE_KILL_NOPROCESS);
			return PS_ERROR;
		}
	}
	if (sp.parseexp(False, True, &pname) != PS_NORMAL)
	{
		sp.adderror(PE_KILL_BADNAME);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTKill::exec_ctxt(OXTExecContext& ctxt)
{
    OXTAutoStringRef t_signal;
    if (!ctxt . EvalOptionalExprAsNullableStringRef(sig, EE_KILL_BADNUMBER, &t_signal))
        return;
    
    OXTAutoStringRef t_process;
    if (!ctxt . EvalExprAsStringRef(pname, EE_KILL_BADNAME, &t_process))
        return;
    
    OXTFilesExecKillProcess(ctxt, *t_process, *t_signal);
}

OXTOpen::~OXTOpen()
{
	delete fname;
	delete message;
	delete go;
    delete encoding;
	OXTValueRelease(destination);
	delete certificate;
	delete verifyhostname;
}

Parse_stat OXTOpen::parse(OXTScriptPoint &sp)
{
	Symbol_type type;
	const LT *te;

	initpoint(sp);
	if (sp.skip_token(SP_ACCEPT, TT_UNDEFINED, AC_SECURE) == PS_NORMAL)
		secure = True;
	else if (sp.skip_token(SP_ACCEPT, TT_UNDEFINED, AC_DATAGRAM) == PS_NORMAL)
		datagram = True;
	else if (sp.skip_token(SP_SUGAR, TT_UNDEFINED, SG_ELEVATED) == PS_NORMAL)
		elevated = True;
	if (sp.next(type) != PS_NORMAL)
	{
		sp.adderror(PE_OPEN_NOTYPE);
		return PS_ERROR;
	}
	if (sp.lookup(SP_OPEN, te) != PS_NORMAL)
	{
		sp.backup();
		go = new (nothrow) OXTGo;
		bool t_is_place;
		{
			OXTErrorsLocked t_locked;
			t_is_place = go->parse(sp) == PS_NORMAL;
		}
		if (!t_is_place)
		{
			sp.adderror(PE_OPEN_BADTYPE);
			return PS_ERROR;
		}
		return PS_NORMAL;
	}
	arg = (Open_argument)te->which;
	if (arg == OA_PRINTING)
	{
		if (sp.skip_token(SP_FACTOR, TT_TO, PT_TO) == PS_NORMAL)
		{
			// open printing to <dst> <expr> [ with options <expr> ]
			if (sp . next(type) != PS_NORMAL)
			{
				sp.adderror(PE_OPENPRINTING_NODST);
				return PS_ERROR;
			}

            destination = OXTValueRetain(sp . gettoken_stringref());

			if (sp . parseexp(False, True, &fname) != PS_NORMAL)
			{
				sp.adderror(PE_OPENPRINTING_NOFILENAME);
				return PS_ERROR;
			}

			if (sp . skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_NORMAL)
			{
				if (sp . skip_token(SP_SUGAR, TT_UNDEFINED, SG_OPTIONS) != PS_NORMAL ||
					sp . parseexp(False, True, &options) != PS_NORMAL)
				{
					sp.adderror(PE_OPENPRINTING_BADOPTIONS);
					return PS_ERROR;
				}
			}

			return PS_NORMAL;

		}
		if (sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_NORMAL
		        && sp.skip_token(SP_LOCK, TT_UNDEFINED, LC_ERRORS) == PS_NORMAL)
		{
			dialog = True;
			if (sp.skip_token(SP_FACTOR, TT_PREP, PT_AS) == PS_NORMAL
			        && sp.skip_token(SP_ASK, TT_UNDEFINED, AT_SHEET) == PS_NORMAL)
				sheet = True;
		}
		return PS_NORMAL;
	}
    if (arg == OA_SOCKET && sp.skip_token(SP_FACTOR, TT_FROM, PT_FROM) == PS_NORMAL)
    {
        if (sp.parseexp(False, True, &(&fromaddress)) != PS_NORMAL)
        {
            sp.adderror(PE_OPEN_NOFROM);
            return PS_ERROR;
        }
    }
	sp.skip_token(SP_FACTOR, TT_TO, PT_TO);
	if (sp.parseexp(False, True, &fname) != PS_NORMAL)
	{
		sp.adderror(PE_OPEN_BADNAME);
		return PS_ERROR;
	}
	if (sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_FOR) == PS_NORMAL)
	{
		if (sp.next(type) != PS_NORMAL)
		{
			sp.adderror(PE_OPEN_NOMODE);
			return PS_ERROR;
		}

        // SN-2014-02-13: text encoding option added to the 'open' function
        // SN-2014-05-06 [[ Bug 12360 ]] 'open' doesn't take expressions as encoding type
        // Now check for the encoding as an expression instead of a token        
        if (sp.lookup(SP_MODE, te) != PS_NORMAL)
        {
            // Look for an encoding at first
            if (sp.backup() != PS_NORMAL || sp.parseexp(True, True, &encoding) != PS_NORMAL)
            {
                sp.adderror(PE_OPEN_BADENCODING);
                return PS_ERROR;
            }
            
            if (sp.next(type) != PS_NORMAL)
            {
                sp.adderror(PE_OPEN_BADMODE);
                return PS_ERROR;
            }
        }
        
        if (sp.lookup(SP_MODE, te) != PS_NORMAL)
        {
            sp.adderror(PE_OPEN_BADMODE);
            return PS_ERROR;
        }
        
        if (encoding != NULL && te->which == OM_BINARY)
        {
            sp.adderror(PE_OPEN_BADBINARYENCODING);
            return PS_ERROR;
        }

		if (te->which == OM_BINARY || te->which == OM_TEXT)
        {
            // AL-2014-05-27: [[ Bug 12493 ]] Make sure binary open is done as binary
            textmode = te->which == OM_TEXT;
			if (sp.next(type) != PS_NORMAL)
			{
				sp.adderror(PE_OPEN_NOMODE);
				return PS_ERROR;
            }

			if (sp.lookup(SP_MODE, te) != PS_NORMAL)
			{
				sp.adderror(PE_OPEN_BADMODE);
				return PS_ERROR;
			}
        }

		mode = (Open_mode)te->which;
	}
	if (sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_NORMAL)
	{
		sp.skip_token(SP_SUGAR, TT_CHUNK, CT_UNDEFINED); // message
		if (sp.parseexp(False, True, &message) != PS_NORMAL)
		{
			sp.adderror(PE_OPEN_BADMESSAGE);
			return PS_ERROR;
		}
	}
	if (sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_NORMAL)
	{
		if (sp.skip_token(SP_SSL, TT_UNDEFINED, SSL_VERIFICATION) != PS_NORMAL)
		{
			sp.adderror(PE_OPEN_BADMESSAGE);
		}
		
		// MM-2014-06-13: [[ Bug 12567 ]] Added new "with verification for <host>" variant.
		if (sp . skip_token(SP_REPEAT, TT_UNDEFINED, RF_FOR) == PS_NORMAL)
		{
			if (sp . skip_token(SP_SUGAR, TT_UNDEFINED, SG_HOST) != PS_NORMAL)
			{
				sp.adderror(PE_OPEN_NOHOST);
				return PS_ERROR;
			}			
			if (sp . parseexp(False, True, &verifyhostname) != PS_NORMAL)
			{
				sp.adderror(PE_OPEN_BADHOST);
				return PS_ERROR;
			}
		}	
	}

	if (sp.skip_token(SP_SUGAR, TT_PREP, PT_WITHOUT) == PS_NORMAL)
	{
		if (sp.skip_token(SP_SSL, TT_UNDEFINED, SSL_VERIFICATION) == PS_NORMAL)
			secureverify = False;
		else
			sp.adderror(PE_OPEN_BADMESSAGE);
	}
	return PS_NORMAL;
}

void OXTOpen::exec_ctxt(OXTExecContext &ctxt)
{
	if (go != NULL)
        return go->exec_ctxt(ctxt);

    ctxt . SetTheResultToEmpty();

	if (arg == OA_PRINTING)
	{
		// Handle custom printer formt
		if (destination != NULL)
		{
            OXTAutoStringRef t_filename;
            OXTAutoArrayRef t_options;
            if (!ctxt . EvalExprAsStringRef(fname, EE_OPEN_BADNAME, &t_filename))
                return;

            if (!ctxt . EvalOptionalExprAsNullableArrayRef(options, EE_OPEN_BADOPTIONS, &t_options))
                return;

			OXTPrintingExecOpenPrintingToDestination(ctxt, destination, *t_filename, *t_options);
		}
		else if (dialog)
		{
			// If 'with dialog' was specified do an 'answer printer' here. Note that
			// we exit if 'cancel' is returned for backwards compatibility. This form
			// the open printing command is, however, deprecated.
			OXTPrintingExecOpenPrintingWithDialog(ctxt, sheet == True);
		}
		else
			OXTPrintingExecOpenPrinting(ctxt);
	}
	else
	{
        OXTNewAutoNameRef t_name;
        OXTNewAutoNameRef t_message_name;
        OXTAutoStringRef t_encoding_as_string;
        Encoding_type t_encoding;

        if (!ctxt . EvalExprAsNameRef(fname, EE_OPEN_BADNAME, &t_name))
            return;
        
        if (encoding != NULL)
        {
            extern bool OXTStringsEvalTextEncoding(OXTStringRef p_encoding, OXTStringEncoding &r_encoding);
            
            if (!ctxt . EvalExprAsStringRef(encoding, EE_OPEN_BADENCODING, &t_encoding_as_string))
                return;
            
            if (OXTStringIsEqualToCString(*t_encoding_as_string, "binary", kOXTStringOptionCompareCaseless))
                t_encoding = EN_BINARY;
            else
            {
                OXTStringEncoding t_string_encoding;
                if (!OXTStringsEvalTextEncoding(*t_encoding_as_string, (OXTStringEncoding&)t_string_encoding))
                {
                    ctxt . LegacyThrow(EE_OPEN_BADENCODING);
                    return;
                }
                                
                switch (t_string_encoding)
                {
                    case kOXTStringEncodingUTF8:
                        t_encoding = EN_UTF8;
                        break;
                        
                    case kOXTStringEncodingUTF16LE:
                        t_encoding = EN_UTF16LE;
                        break;
                        
                    case kOXTStringEncodingUTF16BE:
                        t_encoding = EN_UTF16BE;
                        break;
                        
                    case kOXTStringEncodingUTF16:
                        t_encoding = EN_UTF16;
                        break;
                        
                    case kOXTStringEncodingNative:
                        t_encoding = EN_NATIVE;
                        break;
                    
                    case kOXTStringEncodingUTF32:
                        t_encoding = EN_UTF32;
                        break;
                        
                    case kOXTStringEncodingUTF32LE:
                        t_encoding = EN_UTF32LE;
                        break;
                        
                    case kOXTStringEncodingUTF32BE:
                        t_encoding = EN_UTF32BE;
                        break;
                        
                    default:
                        // ASCII
                        ctxt . LegacyThrow(EE_OPEN_UNSUPPORTED_ENCODING);
                        return;
                }        
            }
        }
        else if (!textmode)
            t_encoding = EN_BINARY;
        else
            t_encoding = EN_BOM_BASED;

		switch (arg)
		{
        case OA_DRIVER:
            OXTFilesExecOpenDriver(ctxt, *t_name, mode, t_encoding);
			break;
        case OA_FILE:
            OXTFilesExecOpenFile(ctxt, *t_name, mode, t_encoding);
			break;
		case OA_PROCESS:
			if (elevated)
                OXTFilesExecOpenElevatedProcess(ctxt, *t_name, mode, t_encoding);
			else
                OXTFilesExecOpenProcess(ctxt, *t_name, mode, t_encoding);
			break;
		case OA_SOCKET:
        {                
            if (!ctxt . EvalOptionalExprAsNullableNameRef(message, EE_OPEN_BADMESSAGE, &t_message_name))
                return;
            
            OXTNewAutoNameRef t_from_address;
            if (!ctxt . EvalOptionalExprAsNameRef(fromaddress.Get(), kOXTEmptyName, EE_OPEN_BADFROMADDRESS, &t_from_address))
                return;

            // MM-2014-06-13: [[ Bug 12567 ]] Added support for specifying an end host name to verify against.
            OXTNewAutoNameRef t_end_hostname;
            if (!ctxt . EvalOptionalExprAsNameRef(verifyhostname, kOXTEmptyName, EE_OPEN_BADHOST, &t_end_hostname))
                return;

			if (datagram)
				OXTNetworkExecOpenDatagramSocket(ctxt, *t_name, *t_from_address, *t_message_name, *t_end_hostname);
			else if (secure)
				OXTNetworkExecOpenSecureSocket(ctxt, *t_name, *t_from_address, *t_message_name, *t_end_hostname, secureverify);
			else
				OXTNetworkExecOpenSocket(ctxt, *t_name, *t_from_address, *t_message_name, *t_end_hostname);
			break;
        }
		default:
			break;
		}
    }
}

OXTRead::~OXTRead()
{
	delete fname;
	delete maxwait;
	delete stop;
	delete at;
}

Parse_stat OXTRead::parse(OXTScriptPoint &sp)
{
	Symbol_type type;
	const LT *te;

	initpoint(sp);

	if (sp.skip_token(SP_FACTOR, TT_FROM) != PS_NORMAL)
	{
		sp.adderror(PE_READ_NOFROM);
		return PS_ERROR;
	}
	if (sp.next(type) != PS_NORMAL)
	{
		sp.adderror(PE_READ_NOTYPE);
		return PS_ERROR;
	}
	if (sp.lookup(SP_OPEN, te) != PS_NORMAL)
	{
		sp.adderror(PE_READ_BADTYPE);
		return PS_ERROR;
	}
	arg = (Open_argument)te->which;
	if (te->which != OA_STDIN)
	{
		if (sp.parseexp(False, True, &fname) != PS_NORMAL)
		{
			sp.adderror(PE_READ_BADNAME);
			return PS_ERROR;
		}
	}
	if (sp.skip_token(SP_FACTOR, TT_PREP, PT_AT) == PS_NORMAL)
		if (sp.parseexp(False, True, &at) != PS_NORMAL)
		{
			sp.adderror(PE_READ_BADAT);
			return PS_ERROR;
		}
	if (sp.next(type) != PS_NORMAL)
	{
		sp.adderror(PE_READ_NOCOND);
		return PS_ERROR;
	}
	if (sp.lookup(SP_REPEAT, te) != PS_NORMAL)
	{
		sp.adderror(PE_READ_NOTCOND);
		return PS_ERROR;
	}
	if (te->which == RF_WITH)
	{
		sp.skip_token(SP_SHOW, TT_UNDEFINED, SO_MESSAGE);
		if (sp.parseexp(False, True, &at) != PS_NORMAL)
		{
			sp.adderror(PE_READ_BADMESS);
			return PS_ERROR;
		}
		if (arg == OA_SOCKET)
			cond = RF_UNTIL;
		else
			cond = RF_WITH;
		return PS_NORMAL;
	}
	cond = (Repeat_form)te->which;
	if (sp.skip_token(SP_FACTOR, TT_UNOP, O_NOT) == PS_NORMAL)
		sp.skip_token(SP_SUGAR, TT_CHUNK, CT_UNDEFINED);
	else
		if (sp.parseexp(False, True, &stop) != PS_NORMAL)
		{
			sp.adderror(PE_READ_BADCOND);
			return PS_ERROR;
		}
	if (cond == RF_FOR)
		if (sp.next(type) == PS_NORMAL)
		{
			if (sp.lookup(SP_UNIT, te) != PS_NORMAL)
				sp.backup();
			else
				unit = (File_unit)te->which;
		}
	if (gettime(sp, &maxwait, timeunits) != PS_NORMAL)
	{
		sp.adderror(PE_WAIT_BADCOND);
		return PS_ERROR;
	}
	if (sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_NORMAL
	        && sp.skip_token(SP_SHOW, TT_UNDEFINED, SO_MESSAGE) == PS_NORMAL)
		if (sp.parseexp(False, True, &at) != PS_NORMAL)
		{
			sp.adderror(PE_READ_BADMESS);
			return PS_ERROR;
		}
	return PS_NORMAL;
}

void OXTRead::exec_ctxt(OXTExecContext& ctxt)
{
    real8 t_max_wait;
    if (!ctxt . EvalOptionalExprAsDouble(maxwait, MAXUINT4, EE_READ_BADEXP, t_max_wait))
        return;

    ctxt . SetTheResultToEmpty();
    OXTNewAutoNameRef t_message;
    OXTNewAutoNameRef t_source;
	bool t_is_end = false;
	int64_t t_at = 0;
    
	if (arg != OA_STDIN)
	{
        if (!ctxt . EvalExprAsNameRef(fname, EE_OPEN_BADNAME, &t_source))
            return;
        switch (arg)
		{
            case OA_DRIVER:
            case OA_FILE:
                if (at != NULL)
                {
                    OXTAutoStringRef t_temp;
                    if (!ctxt . EvalExprAsStringRef(at, EE_READ_BADAT, &t_temp))
                        return;
                    
                    if (OXTStringGetNativeCharAtIndex(*t_temp, 0) == '\004' || OXTStringIsEqualToCString(*t_temp, "eof", kOXTCompareCaseless))
                    {
                        t_is_end = true;
                        t_at = 0;
                    }
                    else
                    {
                        double n;
                        if (!OXTStringToDouble(*t_temp, n))
                        {
                            ctxt . SetTheResultToCString("error seeking in file");
                            return;
                        }
                        else
                        {
                            if (n < 0)
                            {
                                t_is_end = true;
                                t_at = OXTRealToInteger<int64_t>(n);
                            }
                            else
                            {
                                t_is_end = false;
                                // (What does not fit can be the smallest, and has none before it)
                                t_at = (int64_t)((uint64_t)OXTRealToInteger<int64_t>(n) - 1);
                            }
                        }
                    }
                }
                break;
            case OA_SOCKET:
                if (!ctxt . EvalOptionalExprAsNullableNameRef(at, EE_WRITE_BADEXP, &t_message))
                    return;
                break;
            default:
                break;
		}
	}
    switch (cond)
	{
        case RF_FOR:
        {
            // ("for not" is a form without a number)
            if (stop == NULL)
            {
                ctxt . LegacyThrow(EE_READ_NONUMBER);
                return;
            }
            uint4 size;
            if (!ctxt . EvalExprAsUInt(stop, EE_READ_NONUMBER, size))
                return;
            
            switch (arg)
            {
                case OA_FILE:
                case OA_DRIVER:
                    if (at != NULL)
                    {
                        if (t_is_end)
                            OXTFilesExecReadFromFileOrDriverAtEndFor(ctxt, arg == OA_DRIVER, *t_source, t_at, size, unit, t_max_wait, timeunits);
                        else
                            OXTFilesExecReadFromFileOrDriverAtFor(ctxt, arg == OA_DRIVER, *t_source, t_at, size, unit, t_max_wait, timeunits);
                    }
                    else
                        OXTFilesExecReadFromFileOrDriverFor(ctxt, arg == OA_DRIVER, *t_source, size, unit, t_max_wait, timeunits);
                    break;
                case OA_PROCESS:
                    OXTFilesExecReadFromProcessFor(ctxt, *t_source, size, unit, t_max_wait, timeunits);
                    break;
                case OA_SOCKET:
                    OXTNetworkExecReadFromSocketFor(ctxt, *t_source, size, unit, *t_message);
                    break;
                case OA_STDIN:
                    OXTFilesExecReadFromStdinFor(ctxt, size, unit, t_max_wait, timeunits);
                    break;
                default:
                    break;
            }
            break;
        }
            
        case RF_UNTIL:
        {
            OXTAutoStringRef t_sentinel;
            if (!ctxt . EvalOptionalExprAsNullableStringRef(stop, EE_READ_NOCHARACTER, &t_sentinel))
                return;
        
            switch (arg)
            {
                case OA_FILE:
                case OA_DRIVER:
                    if (at != NULL)
                    {
                        if (t_is_end)
                            OXTFilesExecReadFromFileOrDriverAtEndUntil(ctxt, arg == OA_DRIVER, *t_source, t_at, *t_sentinel, t_max_wait, timeunits);
                        else
                            OXTFilesExecReadFromFileOrDriverAtUntil(ctxt, arg == OA_DRIVER, *t_source, t_at, *t_sentinel, t_max_wait, timeunits);
                    }
                    else
                        OXTFilesExecReadFromFileOrDriverUntil(ctxt, arg == OA_DRIVER, *t_source, *t_sentinel, t_max_wait, timeunits);
                    break;
                case OA_PROCESS:
                    OXTFilesExecReadFromProcessUntil(ctxt, *t_source, *t_sentinel, t_max_wait, timeunits);
                    break;
                case OA_SOCKET:
                    OXTNetworkExecReadFromSocketUntil(ctxt, *t_source, *t_sentinel, *t_message);
                    break;
                case OA_STDIN:
                    OXTFilesExecReadFromStdinUntil(ctxt, *t_sentinel, t_max_wait, timeunits);
                    break;
                default:
                    break;
            }
        }
            break;
		default:
        ctxt . LegacyThrow(EE_READ_BADCOND);
		return;
	}
}

OXTSeek::~OXTSeek()
{
	delete fname;
	delete where;
}

Parse_stat OXTSeek::parse(OXTScriptPoint &sp)
{
	Symbol_type type;
	const LT *te;

	initpoint(sp);

	if (sp.next(type) != PS_NORMAL)
	{
		sp.adderror(PE_SEEK_NOMODE);
		return PS_ERROR;
	}
	if (sp.lookup(SP_FACTOR, te) != PS_NORMAL
	        || (te->type != TT_TO && te->type != TT_FROM))
	{
		sp.adderror(PE_SEEK_BADMODE);
		return PS_ERROR;
	}
	mode = (Preposition_type)te->which;
	if (sp.parseexp(False, True, &where) != PS_NORMAL)
	{
		sp.adderror(PE_SEEK_BADWHERE);
		return PS_ERROR;
	}
	if (sp.skip_token(SP_FACTOR, TT_IN) != PS_NORMAL)
	{
		sp.adderror(PE_SEEK_NOIN);
		return PS_ERROR;
	}
	if (sp.next(type) != PS_NORMAL)
	{
		sp.adderror(PE_SEEK_NOTYPE);
		return PS_ERROR;
	}
	if (sp.lookup(SP_OPEN, te) != PS_NORMAL || te->which != OA_FILE)
	{
		sp.adderror(PE_SEEK_BADTYPE);
		return PS_ERROR;
	}
	if (sp.parseexp(False, True, &fname) != PS_NORMAL)
	{
		sp.adderror(PE_SEEK_BADNAME);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTSeek::exec_ctxt(OXTExecContext& ctxt)
{
    OXTNewAutoNameRef t_file;
    if (!ctxt . EvalExprAsNameRef(fname, EE_SEEK_BADNAME, &t_file))
        return;
    
    OXTAutoStringRef t_temp;
    if (ctxt . EvalExprAsStringRef(where, EE_UNDEFINED, &t_temp))
    {
        if (OXTStringGetNativeCharAtIndex(*t_temp, 0) == '\004' || OXTStringIsEqualToCString(*t_temp, "eof", kOXTCompareCaseless))
            OXTFilesExecSeekToEofInFile(ctxt, *t_file);
        else
        {
            double n;
            if (!OXTStringToDouble(*t_temp, n))
            {
                ctxt . LegacyThrow(EE_SEEK_BADWHERE);
				return;
            }
            if (mode == PT_TO)
				OXTFilesExecSeekAbsoluteInFile(ctxt,OXTRealToInteger<int64_t>(n), *t_file);
			else
				OXTFilesExecSeekRelativeInFile(ctxt, OXTRealToInteger<int64_t>(n), *t_file);
        }
    }
}

OXTWrite::~OXTWrite()
{
	delete source;
	delete fname;
	delete at;
}

Parse_stat OXTWrite::parse(OXTScriptPoint &sp)
{
	Symbol_type type;
	const LT *te;

	initpoint(sp);
	if (sp.parseexp(False, True, &source) != PS_NORMAL)
	{
		sp.adderror(PE_WRITE_BADEXP);
		return PS_ERROR;
	}
	if (sp.skip_token(SP_FACTOR, TT_TO) != PS_NORMAL)
	{
		sp.adderror(PE_WRITE_NOTO);
		return PS_ERROR;
	}
	if (sp.next(type) != PS_NORMAL)
	{
		sp.adderror(PE_WRITE_NOTYPE);
		return PS_ERROR;
	}
	if (sp.lookup(SP_OPEN, te) != PS_NORMAL)
	{
		sp.adderror(PE_WRITE_BADTYPE);
		return PS_ERROR;
	}
	arg = (Open_argument)te->which;
	if (te->which != OA_STDERR && te->which != OA_STDOUT)
	{
		if (sp.parseexp(False, True, &fname) != PS_NORMAL)
		{
			sp.adderror(PE_WRITE_BADNAME);
			return PS_ERROR;
		}
	}
	if (sp.skip_token(SP_FACTOR, TT_PREP, PT_AT) == PS_NORMAL
	        || (sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_NORMAL
	            && sp.skip_token(SP_SHOW, TT_UNDEFINED, SO_MESSAGE) == PS_NORMAL))
	{
		if (sp.parseexp(False, True, &at) != PS_NORMAL)
		{
			sp.adderror(PE_WRITE_BADAT);
			return PS_ERROR;
		}
	}
	if (sp.skip_token(SP_FACTOR, TT_PREP) != PS_NORMAL)
		return PS_NORMAL;
	if (sp.next(type) != PS_NORMAL)
		return PS_NORMAL;
	if (sp.lookup(SP_UNIT, te) != PS_NORMAL)
	{
		sp.backup();
		return PS_NORMAL;
	}
	unit = (File_unit)te->which;
	return PS_NORMAL;
}

void OXTWrite::exec_ctxt(OXTExecContext& ctxt)
{
    ctxt . SetTheResultToEmpty();
	OXTAutoStringRef t_data;
    if (!ctxt . EvalExprAsStringRef(source, EE_WRITE_BADEXP, &t_data))
        return;
	
    if (arg == OA_STDERR)
		OXTFilesExecWriteToStderr(ctxt, *t_data, unit);
	else
		if (arg == OA_STDOUT)
			OXTFilesExecWriteToStdout(ctxt, *t_data, unit);
		else
		{
			OXTNewAutoNameRef t_target;
            if (!ctxt . EvalExprAsNameRef(fname, EE_WRITE_BADEXP, &t_target))
                return;
            switch (arg)
			{
                case OA_DRIVER:
                case OA_FILE:
                    if (at != NULL)
                    {
                        OXTAutoStringRef t_temp;
                        if (!ctxt . EvalExprAsStringRef(at, EE_WRITE_BADEXP, &t_temp))
                            return;
                        if (OXTStringGetNativeCharAtIndex(*t_temp, 0) == '\004' || OXTStringIsEqualToCString(*t_temp, "eof", kOXTCompareCaseless))
                            OXTFilesExecWriteToFileOrDriverAtEnd(ctxt, *t_target, *t_data, unit);
                        else
                        {
                            double n;
                            if (!OXTStringToDouble(*t_temp, n))
                            {
                                ctxt . SetTheResultToCString("error seeking in file");
                                return;
                            }
                            OXTFilesExecWriteToFileOrDriverAt(ctxt, *t_target, *t_data, unit, OXTRealToInteger<int64_t>(n));
                        }
                    }
                    else
                        OXTFilesExecWriteToFileOrDriver(ctxt, *t_target, *t_data, unit);
                    break;
                case OA_PROCESS:
                    OXTFilesExecWriteToProcess(ctxt, *t_target, *t_data, unit);
                    break;
                case OA_SOCKET:
				{
                    OXTNewAutoNameRef t_message;
                    if (!ctxt . EvalOptionalExprAsNullableNameRef(at, EE_WRITE_BADEXP, &t_message))
                        return;
                    OXTNetworkExecWriteToSocket(ctxt, *t_target, *t_data, *t_message);
				}
                    break;
                default:
                    break;
			}
		}
}

////////////////////////////////////////////////////////////////////////////////

// MM-2014-02-12: [[ SecureSocket ]]
// MM-2014-06-13: [[ Bug 12567 ]] Added new "with verification for <host>" variant.
//  New secure socket command, used to ensure all future communications over the given socket are encrypted.
//
//  After securing:
//    All pending and future reads from the socket will assumed to be encrypted.
//    All pending writes will continue unencrypted. All future writes will be encrypted.
//
//  Unless specified, the connection will be verified.
//
//  Syntax:
//    secure socket <socket>
//    secure socket <socket> with verification
//    secure socket <socket> without verification
//    secure socket <socket> with verification for host <host>
//
OXTSecure::~OXTSecure()
{
	delete m_sock_name;
	delete m_verify_host_name;
}

Parse_stat OXTSecure::parse(OXTScriptPoint &sp)
{	
	initpoint(sp);
	
	Symbol_type type;
	if (sp . next(type) != PS_NORMAL)
	{
		sp.adderror(PE_SECURE_NOSOCKET);
		return PS_ERROR;
	}
	
	const LT *te;
	if (sp . lookup(SP_OPEN, te) != PS_NORMAL)
	{
		sp.adderror(PE_SECURE_NOSOCKET);
		return PS_ERROR;
	}
	
	Open_argument t_open_arg;
	t_open_arg = (Open_argument) te -> which;
	if (t_open_arg != OA_SOCKET)
	{
		sp.adderror(PE_SECURE_NOSOCKET);
		return PS_ERROR;
	}
	
	if (sp . parseexp(False, True, &m_sock_name) != PS_NORMAL)
	{
		sp.adderror(PE_SECURE_BADNAME);
		return PS_ERROR;
	}
	
	if (sp . skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_NORMAL)
	{
		if (sp . skip_token(SP_SSL, TT_UNDEFINED, SSL_VERIFICATION) != PS_NORMAL)
		{
			sp.adderror(PE_SECURE_BADMESSAGE);
			return PS_ERROR;
		}
		
		secureverify = True;
			
		// MM-2014-06-13: [[ Bug 12567 ]] Added new "with verification for <host>" variant.
		if (sp . skip_token(SP_REPEAT, TT_UNDEFINED, RF_FOR) == PS_NORMAL)
		{
			if (sp . skip_token(SP_SUGAR, TT_UNDEFINED, SG_HOST) != PS_NORMAL)
			{
				sp.adderror(PE_SECURE_NOHOST);
				return PS_ERROR;
			}			
			if (sp . parseexp(False, True, &m_verify_host_name) != PS_NORMAL)
			{
				sp.adderror(PE_SECURE_BADHOST);
				return PS_ERROR;
			}
		}	
	}
	
	if (sp . skip_token(SP_SUGAR, TT_PREP, PT_WITHOUT) == PS_NORMAL)
	{
		if (sp . skip_token(SP_SSL, TT_UNDEFINED, SSL_VERIFICATION) == PS_NORMAL)
			secureverify = False;
		else
		{
			sp.adderror(PE_SECURE_BADMESSAGE);
			return PS_ERROR;
		}
	}
	
	return PS_NORMAL;
}

void OXTSecure::exec_ctxt(OXTExecContext& ctxt)
{
    
    OXTNewAutoNameRef t_name;
    if (!ctxt . EvalExprAsNameRef(m_sock_name, EE_SECURE_BADNAME, &t_name))
        return;
	
	// MM-2014-06-13: [[ Bug 12567 ]] Added passing through the host name to verify against.
    // SN-2015-05-05: [[ Bug 15314 ]] The host name should be initialised.
	OXTNewAutoNameRef t_host_name;
    if (!ctxt . EvalOptionalExprAsNameRef(m_verify_host_name, kOXTEmptyName, EE_SECURE_BADHOST, &t_host_name))
        return;

    OXTSecurityExecSecureSocket(ctxt, *t_name, secureverify == True, *t_host_name);
}
