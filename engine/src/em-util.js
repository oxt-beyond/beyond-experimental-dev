/*                                                              -*-Javascript-*-

Copyright (C) 2015 LiveCode Ltd.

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

mergeInto(LibraryManager.library, {

	$LiveCodeUtil: {
		
		/*** Object References ***/
		
		// Object reference map
		_objMap: undefined,
		_objMapIndex: 1,

		// Search the object map for the given object, returning the index if found
		_findObjectIndex: function(jsObj) {
			var iter = this._objMap.entries();
			var n = iter.next();
			while (!n.done)
			{
				var keyvalue = n.value;
				n = iter.next();
				
				if (keyvalue[1]['object'] === jsObj)
					return keyvalue[0];
			}
		},

		// create an integer reference for a JavaScript object, suitable
		// for passing to C++ code
		storeObject: function(jsObj) {
			if (!this._objMap)
				this._objMap = new Map();
			
			var index = this._findObjectIndex(jsObj);
			if (index !== undefined)
			{
				this._objMap.get(index)['refCount']++;
				return index;
			}
			
			var index = this._objMapIndex++;
			this._objMap.set(index, {'object':jsObj, 'refCount':1});
			return index;
		},
		
		// return the object referenced by the index
		fetchObject: function(ref) {
			var value = this._objMap.get(ref);
			if (!value)
				return;
			return value['object'];
		},

		// remove the object reference
		releaseObject: function(ref) {
			var value = this._objMap.get(ref);
			if (!value)
				return;
				
			if (--value['refCount'] == 0)
				this._objMap.delete(ref);
		},
		
		/*** ValueRef Support ***/
		
		// Release OXTValueRef
		valueRelease: function(valueref)
		{
			Module.ccall('OXTValueRelease', null, ['number'], [valueref]);
		},
		
		/*** String Conversion ***/
		
		// Convert a C++ array with UTF-16 encoding to a JavaScript
		// string.
		stringFromUTF16: function(ptr, length) {

			var result = '';

			for (var i = 0; i < length; i++) {
				var codeUnit = {{{ makeGetValue('ptr', 'i*2', 'i16') }}};
				result += String.fromCharCode(codeUnit);
			}

			return result;
		},

		// Convert a JavaScript string to a C++ heap-allocated array
		// with UTF-16 encoding.  The length of the result array is
		// the same as the length of the input string.  The result
		// must be eventually freed with Module._free().
		// (0 if there is no memory for it: what is written there is the
		// engine's own)
		stringToUTF16: function(str) {
			var length = str.length;
			var resultPtr = Module._malloc(Math.max(length * 2, 1));
			if (!resultPtr) {
				return 0;
			}

			for (var i = 0; i < length; i++) {
				var codeUnit = str.charCodeAt(i);
				{{{ makeSetValue('resultPtr', 'i*2', 'codeUnit', 'i16') }}};
			}

			return resultPtr;
		},
		
		// Convert an OXTStringRef to a JavaScript string
		stringFromOXTStringRef: function(stringref)
		{
			var result = '';
			var t_length = Module.ccall('OXTStringGetLength', 'number', ['number'], [stringref]);
			for (var i = 0; i < t_length; i++)
			{
				var codeUnit = Module.ccall('OXTStringGetCharAtIndex', 'number', ['number', 'number'] , [stringref, i]);
				result += String.fromCharCode(codeUnit);
			}

			return result;
		},
		
		// Convert a JavaScript string to an OXTStringRef
		stringToOXTStringRef: function(str)
		{
			var charPtr = LiveCodeUtil.stringToUTF16(str);
			return Module.ccall('OXTEmscriptenUtilCreateStringWithCharsAndRelease', 'number', ['number', 'number'], [charPtr, str.length]);
		},
		
		/*** Number conversion ***/
		
		numberToJSValue: function(numberref)
		{
			return Module.ccall('OXTNumberFetchAsReal', 'number', ['number'], [numberref]);
		},
		
		numberFromJSValue: function(number)
		{
			return Module.ccall('OXTEmscriptenUtilCreateNumberWithReal', 'number', ['number'], [number]);
		},

		/*** Boolean conversion ***/
		booleanToJSValue: function(booleanref)
		{
			return Module.ccall('OXTEmscriptenUtilGetBooleanValue', 'number', ['number'], [booleanref]) ? true : false;
		},
		
		booleanFromJSValue: function(boolean)
		{
			return Module.ccall('OXTEmscriptenUtilCreateBoolean', 'number', ['number'], [boolean]);
		},

		/*** ProperList Support ***/
		
		// Create mutable (proper) list
		properListCreateMutable: function()
		{
			return Module.ccall('OXTEmscriptenUtilCreateMutableProperList', 'number', [], []);
		},
		
		properListPushElementOntoBack: function(listref, valueref)
		{
			return Module.ccall('OXTProperListPushElementOntoBack', 'number', ['number', 'number'], [listref, valueref]);
		},
		  
		properListGetLength: function(listref)
		{
			return Module.ccall('OXTProperListGetLength', 'number', ['number'], [listref]);
		},
		  
		properListFetchElementAtIndex: function(listref, index)
		{
			return Module.ccall('OXTProperListFetchElementAtIndex', 'number', ['number', 'number'], [listref, index]);
		},

		properListToJSArray: function(listref)
		{
			var array = [];
			var len = this.properListGetLength(listref);
			
			for (var i = 0; i < len; i++)
			{
				var value = this.properListFetchElementAtIndex(listref, i);
				var jsValue = this.valueToJSValue(value);
				array.push(jsValue);
			}
			
			return array;
		},
		
		properListFromJSArray: function(array)
		{
			var listref = this.properListCreateMutable();
			var len = array.length;
			for (var i = 0; i < len; i++)
			{
				var value = this.valueFromJSValue(array[i]);
				this.properListPushElementOntoBack(listref, value);
				this.valueRelease(value);
			}
			
			return listref;
		},
		
		/*** Byte array conversion ***/
		
		// The bytes (a Uint8Array) in a new block of the engine's
		// memory, which is for the caller to free. 0 if there is no
		// memory for it
		bytesToHeap: function(bytes)
		{
			var ptr = Module._malloc(Math.max(bytes.length, 1));
			if (ptr) {
				Module.HEAPU8.set(bytes, ptr);
			}
			return ptr;
		},
		
		dataFromJSUint8Array: function(array)
		{
			var memPtr = LiveCodeUtil.bytesToHeap(array);
			return Module.ccall('OXTEmscriptenUtilCreateDataWithBytesAndRelease', 'number', ['number', 'number'], [memPtr, array.length]);
		},
		
		dataToJSUint8Array: function(dataRef)
		{
			var bytePtr = Module.ccall('OXTDataGetBytePtr', 'number', ['number'], [dataRef]);
			var byteCount = Module.ccall('OXTDataGetLength', 'number', ['number'], [dataRef]);
			return Module.HEAPU8.slice(bytePtr, bytePtr + byteCount);
		},
		
		/*** JavaScript object conversion ***/
		
		objectRefGetID: function(objRef)
		{
			return Module.ccall('OXTEmscriptenJSObjectGetID', 'number', ['number'], [objRef]);
		},
		
		objectRefToJSObject: function(objRef)
		{
			var id = this.objectRefGetID(objRef);
			return this.fetchObject(id);
		},
		
		objectRefFromJSObjectID: function(jsObjID)
		{
			return Module.ccall('OXTEmscriptenJSObjectFromID', 'number', ['number'], [jsObjID]);
		},
		
		objectRefFromJSObject: function(jsObj)
		{
			var id = this.storeObject(jsObj);
			return this.objectRefFromJSObjectID(id);
		},
		
		valueIsObjectRef: function(valueRef)
		{
			return Module.ccall('OXTEmscriptenIsJSObject', 'number', ['number'], [valueRef]);
		},
		
		/*** Type conversion ***/
		
		kOXTValueTypeCodeNull:0,
		kOXTValueTypeCodeBoolean:1,
		kOXTValueTypeCodeNumber:2,
		kOXTValueTypeCodeName:3,
		kOXTValueTypeCodeString:4,
		kOXTValueTypeCodeData:5,
		kOXTValueTypeCodeArray:6,
		kOXTValueTypeCodeList:7,
		kOXTValueTypeCodeSet:8,
		kOXTValueTypeCodeProperList:9,
		kOXTValueTypeCodeCustom:10,
		kOXTValueTypeCodeRecord:11,
		kOXTValueTypeCodeHandler:12,
		kOXTValueTypeCodeTypeInfo:13,
		kOXTValueTypeCodeError:14,
		kOXTValueTypeCodeForeignValue:15,
		
		valueGetTypeCode: function(valueref)
		{
			return Module.ccall('OXTValueGetTypeCode', 'number', ['number'], [valueref]);
		},
		
		valueToJSValue: function(valueref)
		{
			if (this.valueIsObjectRef(valueref))
				return this.objectRefToJSObject(valueref);
				
			var typecode = this.valueGetTypeCode(valueref);
			switch (typecode)
			{
				case this.kOXTValueTypeCodeNull:
					return null;
				case this.kOXTValueTypeCodeBoolean:
					return this.booleanToJSValue(valueref);
				case this.kOXTValueTypeCodeNumber:
					return this.numberToJSValue(valueref);
				case this.kOXTValueTypeCodeString:
					return this.stringFromOXTStringRef(valueref);
				case this.kOXTValueTypeCodeData:
					return this.dataToJSUint8Array(valueref);
				case this.kOXTValueTypeCodeProperList:
					return this.properListToJSArray(valueref);
				/* TODO - support more value types */
				default:
					return this.valueToString(valueref);
			}
		},
		
		valueFromJSValue: function(jsValue)
		{
			if (jsValue === undefined) // Return null value if undefined
				return Module.ccall('OXTEmscriptenUtilCreateNull', 'number', [], []);
			else if (jsValue === null)
				return Module.ccall('OXTEmscriptenUtilCreateNull', 'number', [], []);
			else if (Array.isArray(jsValue))
				return this.properListFromJSArray(jsValue);
			else if (jsValue instanceof Uint8Array)
				return this.dataFromJSUint8Array(jsValue);
			else
			{
				switch (typeof jsValue)
				{
					case "boolean":
						return this.booleanFromJSValue(jsValue);
					case "number":
						return this.numberFromJSValue(jsValue);
					case "string":
						return this.stringToOXTStringRef(jsValue);
					case "function":
					case "object":
						/* TODO - for now, treat functions as objects but we may wish to differentiate them later */
						return this.objectRefFromJSObject(jsValue);
					default:
						return this.stringToOXTStringRef(String(jsValue));
				}
			}
		},
		
		valueToOXTStringRef: function(valueref)
		{
			return Module.ccall('OXTEmscriptenUtilFormatAsString', 'number', ['number'], [valueref]);
		},
		
		valueToString: function(valueref)
		{
			var value = null;
			var string = this.valueToOXTStringRef(valueref);
			if (string)
			{
				value = this.stringFromOXTStringRef(string);
				this.valueRelease(string);
			}
			return value;
		},

		/*** HTTP ***/

		// The reason phrase of an XMLHttpRequest's response: the one
		// the server sent or, from a server that sends none (every
		// HTTP/2 server), the standard one for its status code, so that
		// a script sees the same text from either
		httpReason: function(xhr) {
			if (xhr.statusText) {
				return xhr.statusText;
			}
			return LiveCodeUtil._httpReasons[xhr.status] || '';
		},

		_httpReasons: {
			200: 'OK', 201: 'Created', 202: 'Accepted',
			203: 'Non-Authoritative Information', 204: 'No Content',
			205: 'Reset Content', 206: 'Partial Content',
			300: 'Multiple Choices', 301: 'Moved Permanently', 302: 'Found',
			303: 'See Other', 304: 'Not Modified', 307: 'Temporary Redirect',
			308: 'Permanent Redirect',
			400: 'Bad Request', 401: 'Unauthorized', 402: 'Payment Required',
			403: 'Forbidden', 404: 'Not Found', 405: 'Method Not Allowed',
			406: 'Not Acceptable', 407: 'Proxy Authentication Required',
			408: 'Request Timeout', 409: 'Conflict', 410: 'Gone',
			411: 'Length Required', 412: 'Precondition Failed',
			413: 'Content Too Large', 414: 'URI Too Long',
			415: 'Unsupported Media Type', 416: 'Range Not Satisfiable',
			417: 'Expectation Failed', 421: 'Misdirected Request',
			422: 'Unprocessable Content', 425: 'Too Early',
			426: 'Upgrade Required', 428: 'Precondition Required',
			429: 'Too Many Requests', 431: 'Request Header Fields Too Large',
			451: 'Unavailable For Legal Reasons',
			500: 'Internal Server Error', 501: 'Not Implemented',
			502: 'Bad Gateway', 503: 'Service Unavailable',
			504: 'Gateway Timeout', 505: 'HTTP Version Not Supported',
		},
	},
	
	OXTEmscriptenUtilReleaseObject__deps: ['$LiveCodeUtil'],
	OXTEmscriptenUtilReleaseObject: function(pObjectID)
	{
		LiveCodeUtil.releaseObject(pObjectID);
	},
});

/*
 * Local Variables:
 * tab-width: 4
 * indent-tabs-mode: t
 * End:
 */
