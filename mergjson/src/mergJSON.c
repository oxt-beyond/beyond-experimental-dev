//
//  mergJSON.c
//  mergJSON
//
//  Created by Monte Goulding on 26/01/13.
//  Copyright (c) 2013 mergExt. All rights reserved.
//
//  Changed in OXT-Beyond, 2026 and 2027: the two functions are divided into smaller
//  ones, which give their memory back and say so when there is none. Keys that are
//  the same number, as 1 and 01 are, make an object.
//

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <errno.h>

#include "external.h"

#include "jansson.h"
#include "utf.h"

/*
 
 These definitions make working with the desktop externals sdk just bearable.
 Many are from Trever DeVore's SSL library but I've added a few of my own.
 
 */

#define LIVECODE_FUNCTION(x) void x(char *p_arguments[], int p_argument_count, char **r_result, Bool *r_pass, Bool *r_err)
#define LIVECODE_ERROR(x) { *r_err = True; 		*r_pass = False; 		*r_result = strdup(x); 		return; }

#define LIVECODE_ARG(argn) { if(p_argument_count < argn) { 	LIVECODE_ERROR("Incorrect number of arguments"); }}

#define LIVECODE_RETURN_THIS_STRING(x) { \
*r_err = False; *r_pass = False; \
if (x == NULL) { *r_result = strdup(""); } \
else { *r_result = x; }}


// Room for the text of an error: one of these here, and maybe Jansson's after it
#define PROBLEM_LENGTH (JSON_ERROR_TEXT_LENGTH + 60)

static const char kOutOfMemory[] = "out of memory";

static void setProblem(char * rProblem, const char * tText) {
    snprintf(rProblem, PROBLEM_LENGTH, "%s", tText);
}

/* calling function must free the return val, which is NULL if there is no memory for it */
static char * getPrimitiveString(const json_t * tJSON) {
    char tNumber[64];
    switch (json_typeof(tJSON))
    {
        case JSON_TRUE:
            return strdup("true");
        case JSON_FALSE:
            return strdup("false");
        case JSON_NULL:
            return strdup("null");
        case JSON_INTEGER:
            snprintf(tNumber,sizeof(tNumber),"%lld",(long long)json_integer_value(tJSON));
            return strdup(tNumber);
        case JSON_REAL:
            snprintf(tNumber,sizeof(tNumber),"%.16g",json_real_value(tJSON));
            return strdup(tNumber);
        case JSON_STRING:
            return strdup(json_string_value(tJSON));
        case JSON_OBJECT:
        case JSON_ARRAY:
            // should not get here
            break;
    }
    return NULL;
}

// NULL if the text isn't UTF-8, or if there is no memory
static json_t * getPrimitiveJSON(const char * tString, const char * tForceType) {
    if (tForceType == NULL || strcmp(tForceType, "string")) {
        // need to encode
        if (!strcmp(tString, "true"))
            return json_true();
        if (!strcmp(tString, "false"))
            return json_false();
        if (!strcmp(tString, "null"))
            return json_null();
        if (isdigit((unsigned char)tString[0]) || tString[0] == '-') {
            char * tEnd;
            errno = 0;
            json_int_t tIntVal = strtoll(tString,&tEnd,10);
            if (!*tEnd && !errno)
                return json_integer(tIntVal);
            errno = 0;
            double tDoubleVal = strtod(tString,&tEnd);
            if (!*tEnd && !errno)
                return json_real(tDoubleVal);
        }
    }
    // it's a string
    return json_string(tString);
}

// The JSON of a variable that is no array. If it returns NULL, rProblem says why
static json_t * getVariableJSON(const char * tString, const char * tForceType, char * rProblem) {
    json_t * tJSON;
    // could be an empty string the user wants as object or array
    if (tString[0] == 0 && tForceType != NULL && (!strcmp(tForceType, "object") || !strcmp(tForceType, "array"))) {
        tJSON = !strcmp(tForceType, "object") ? json_object() : json_array();
        if (!tJSON)
            setProblem(rProblem, kOutOfMemory);
    } else if (tString[0] == '}' && (tForceType == NULL || strcmp(tForceType, "string"))) {
        // it's pre-encoded
        json_error_t tError;
        tJSON = json_loads(tString+1, JSON_DECODE_ANY, &tError);
        if (!tJSON)
            snprintf(rProblem, PROBLEM_LENGTH, "could not decode JSON: %s", tError.text);
    } else {
        tJSON = getPrimitiveJSON(tString, tForceType);
        if (!tJSON)
            setProblem(rProblem, "could not encode value");
    }
    return tJSON;
}

// The JSON of an element of an array. If it returns NULL, rProblem says why
static json_t * getElementJSON(const ExternalString * tElement, const char * tForceType, char * rProblem) {
    json_t * tJSON;
    if (!tElement->buffer) {
        tJSON = json_string("");
        if (!tJSON)
            setProblem(rProblem, kOutOfMemory);
        return tJSON;
    }
    
    if (tElement->buffer[0] == '}' && tElement->buffer[1] != '}') {
        // it's pre-encoded so we skip the first char from the buffer
        json_error_t tError;
        tJSON = json_loadb(tElement->buffer+1, tElement->length-1, JSON_DECODE_ANY, &tError);
        if (!tJSON)
            snprintf(rProblem, PROBLEM_LENGTH, "could not decode JSON in array element: %s", tError.text);
        return tJSON;
    }
    
    // it's either forced to be a string with a second brace, or a primitive to encode
    Bool tIsForced = tElement->buffer[0] == '}';
    size_t tSkip = tIsForced ? 2 : 0;
    size_t tLength = tElement->length - tSkip;
    char * tString = (char *)malloc(tLength+1);
    if (!tString) {
        setProblem(rProblem, kOutOfMemory);
        return NULL;
    }
    memcpy(tString, tElement->buffer+tSkip, tLength);
    tString[tLength] = 0;
    tJSON = getPrimitiveJSON(tString, tIsForced ? "string" : tForceType);
    free(tString);
    if (!tJSON)
        setProblem(rProblem, "could not encode value in array element");
    return tJSON;
}

// Whether the keys are the numbers from 1 to their count, each of them once. If so,
// rKeyMap says where the key of each number is
static Bool getKeyMap(char ** tKeys, int tKeycount, int * rKeyMap) {
    int i;
    for (i=0; i<tKeycount; i++)
        rKeyMap[i] = -1;
    for (i=0; i<tKeycount; i++) {
        if (!isdigit((unsigned char)tKeys[i][0]))
            return False;
        char * tEnd;
        errno = 0;
        long tKey = strtol(tKeys[i],&tEnd,10);
        if (*tEnd || errno || tKey < 1 || tKey > tKeycount)
            return False;
        // (1 and 01 are two keys, and the same number)
        if (rKeyMap[tKey-1] != -1)
            return False;
        rKeyMap[tKey-1] = i;
    }
    return True;
}

// The JSON of an array. If it returns NULL, rProblem says why
static json_t * getArrayJSON(const ExternalString * tArray, char ** tKeys, int tKeycount, const char * tForceType, char * rProblem) {
    int i;
    // NEED TO MAINTAIN ARRAY ORDER IN JSON ARRAYS BUT LC ARRAY KEYS ARE OUT OF NUMERIC ORDER
    int * tKeyMap = NULL;
    Bool tIsArray = (tForceType == NULL || strcmp(tForceType, "object"));
    if (tIsArray) {
        tKeyMap = (int *)malloc(sizeof(int) * tKeycount);
        if (!tKeyMap) {
            setProblem(rProblem, kOutOfMemory);
            return NULL;
        }
        tIsArray = getKeyMap(tKeys, tKeycount, tKeyMap);
    }
    
    json_t * tJSON = tIsArray ? json_array() : json_object();
    if (!tJSON)
        setProblem(rProblem, kOutOfMemory);
    
    for (i=0; tJSON && i<tKeycount; i++) {
        int tKeyIndex = tIsArray ? tKeyMap[i] : i;
        Bool tIsIn = False;
        json_t * tKeyJSON = getElementJSON(&tArray[tKeyIndex], tForceType, rProblem);
        if (tKeyJSON) {
            if (tIsArray)
                tIsIn = json_array_append_new(tJSON, tKeyJSON) == 0;
            else
                // (a key that isn't UTF-8 is left out)
                tIsIn = json_object_set_new(tJSON, tKeys[tKeyIndex], tKeyJSON) == 0 ||
                    !utf8_check_string(tKeys[tKeyIndex], strlen(tKeys[tKeyIndex]));
            if (!tIsIn)
                setProblem(rProblem, kOutOfMemory);
        }
        if (!tIsIn) {
            json_decref(tJSON);
            tJSON = NULL;
        }
    }
    
    free(tKeyMap);
    return tJSON;
}

LIVECODE_FUNCTION(mergJSONEncode)
{
    // parameter 1: Array or variable to encode
    // parameter 2 (optional): Object type for forcing {"object"|"string") - any other value will let the external work out how to encode the values
    // parameter 3 (optional): PrettyPrint {true|false}
    LIVECODE_ARG(1);
    
    char * tForceType = NULL;
    if (p_argument_count > 1) {
        tForceType = p_arguments[1];
    }
    
    Bool tPretty = False;
    if (p_argument_count > 2) {
        tPretty = !strcmp(p_arguments[2], "true");
    }
    int tSuccess = EXTERNAL_SUCCESS;
    int tKeycount = 0;
    json_t * tJSON = NULL;
    char tProblem[PROBLEM_LENGTH] = "";
    
    GetArray(p_arguments[0], &tKeycount, NULL, NULL, &tSuccess);
    if (tSuccess == EXTERNAL_FAILURE || tKeycount == 0) {
        char * tString = GetVariable(p_arguments[0], &tSuccess);
        if (tSuccess == EXTERNAL_SUCCESS && tString) {
            tJSON = getVariableJSON(tString, tForceType, tProblem);
        } else {
            setProblem(tProblem, "could not read variable");
        }
        free(tString);
    } else {
        ExternalString * tArray = (ExternalString *)calloc(tKeycount, sizeof(ExternalString));
        char ** tKeys = (char **)calloc(tKeycount, sizeof(char *));
        if (!tArray || !tKeys) {
            setProblem(tProblem, kOutOfMemory);
        } else {
            GetArray(p_arguments[0], &tKeycount, tArray, tKeys, &tSuccess);
            if (tSuccess == EXTERNAL_FAILURE) {
                setProblem(tProblem, "could not read variable");
            } else {
                tJSON = getArrayJSON(tArray, tKeys, tKeycount, tForceType, tProblem);
            }
        }
        free(tArray);
        free(tKeys);
    }
    if (!tJSON) {
        LIVECODE_ERROR(tProblem);
    }

    size_t tFlags = JSON_ENCODE_ANY;
    if (tPretty) {
        tFlags = tFlags | JSON_INDENT(2);
        tFlags = tFlags | JSON_SORT_KEYS;
    } else {
        tFlags = tFlags | JSON_COMPACT;
    }
    char * tReturn = json_dumps(tJSON, tFlags);
    json_decref(tJSON);
    if (!tReturn) {
        LIVECODE_ERROR(kOutOfMemory);
    }
    
    LIVECODE_RETURN_THIS_STRING(tReturn);
}

// The keys whose values are JSON themselves, a line for each
typedef struct {
    char * text;
    size_t length;
    size_t capacity;
} KeyList;

static Bool appendKey(KeyList * tList, const char * tKey) {
    size_t tLength = strlen(tKey);
    // (with the return after it, and the end of the text)
    size_t tNeeded = tList->length+tLength+2;
    if (tNeeded > tList->capacity) {
        char * tText = (char *)realloc(tList->text, tNeeded*2);
        if (!tText)
            return False;
        tList->text = tText;
        tList->capacity = tNeeded*2;
    }
    memcpy(tList->text+tList->length, tKey, tLength);
    tList->length += tLength;
    tList->text[tList->length++] = '\n';
    tList->text[tList->length] = 0;
    return True;
}

/* The text of a value of an array or an object. If it is JSON itself, its key goes to the list.
   calling function must free the return val, which is NULL if there is no memory for it */
static char * getValueString(const json_t * tValue, const char * tKey, KeyList * tList) {
    if (!json_is_array(tValue) && !json_is_object(tValue))
        return getPrimitiveString(tValue);
    char * tText = json_dumps(tValue, JSON_ENCODE_ANY);
    if (tText && !appendKey(tList, tKey)) {
        free(tText);
        return NULL;
    }
    return tText;
}

LIVECODE_FUNCTION(mergJSONDecode)
{
    // two parameters: JSON to decode, variable name to place the result
    LIVECODE_ARG(2);
    
    int i;
    
    json_t * tJSON;
    json_error_t tError;
    
    tJSON = json_loads(p_arguments[0], JSON_DECODE_ANY | JSON_DECODE_NUMBER_AS_STRING, &tError);
    
    if (!tJSON) {
        char tErrorString[PROBLEM_LENGTH];
        snprintf(tErrorString,sizeof(tErrorString),"could not decode JSON: %s",tError.text);
        LIVECODE_ERROR(tErrorString);
    }
    
    KeyList tExpandableKeys = {NULL, 0, 0};
    int success = EXTERNAL_SUCCESS;
    const char *tProblem = NULL;
    Bool tIsObject = json_is_object(tJSON);
    int tSize = (int)(tIsObject ? json_object_size(tJSON) : json_array_size(tJSON));
    if (tSize == 0) {
        // a primitive, or an array or object with nothing in it
        char * tText = json_is_array(tJSON) || tIsObject ? strdup("") : getPrimitiveString(tJSON);
        if (!tText) {
            tProblem = kOutOfMemory;
        } else {
            SetVariable(p_arguments[1], tText, &success);
            if (success == EXTERNAL_FAILURE)
                tProblem = "Could not write variable";
        }
        free(tText);
    } else {
        ExternalString * tArray = (ExternalString *)calloc(tSize, sizeof(ExternalString));
        char ** tKeys = (char **)calloc(tSize, sizeof(char *));
        if (!tArray || !tKeys) {
            tProblem = kOutOfMemory;
        } else if (tIsObject) {
            const char * tKey;
            json_t * tValue;
            i = 0;
            json_object_foreach(tJSON, tKey, tValue) {
                tKeys[i] = strdup(tKey);
                tArray[i].buffer = getValueString(tValue, tKey, &tExpandableKeys);
                if (!tKeys[i] || !tArray[i].buffer) {
                    tProblem = kOutOfMemory;
                    break;
                }
                tArray[i].length = (int)strlen(tArray[i].buffer);
                i++;
            }
        } else {
            for (i=0; i<tSize; i++) {
                char tKey[20];
                snprintf(tKey,sizeof(tKey),"%d",i+1);
                tArray[i].buffer = getValueString(json_array_get(tJSON, i), tKey, &tExpandableKeys);
                if (!tArray[i].buffer) {
                    tProblem = kOutOfMemory;
                    break;
                }
                tArray[i].length = (int)strlen(tArray[i].buffer);
            }
        }
        
        if (!tProblem) {
            SetArray(p_arguments[1], tSize, tArray, tIsObject ? tKeys : NULL, &success);
            // (an object that could not be set has never been an error)
            if (success == EXTERNAL_FAILURE && !tIsObject)
                tProblem = "could not set array";
        }
        
        for (i=0; i<tSize; i++) {
            if (tArray)
                free((void *)tArray[i].buffer);
            if (tKeys)
                free(tKeys[i]);
        }
        free(tArray);
        free(tKeys);
    }
    json_decref(tJSON);
    
    if (tProblem) {
        free(tExpandableKeys.text);
        LIVECODE_ERROR(tProblem);
    }
    LIVECODE_RETURN_THIS_STRING(tExpandableKeys.text);
}


EXTERNAL_BEGIN_DECLARATIONS("mergJSON")
EXTERNAL_DECLARE_FUNCTION("mergJSONEncode", mergJSONEncode)
EXTERNAL_DECLARE_FUNCTION("mergJSONDecode", mergJSONDecode)
EXTERNAL_END_DECLARATIONS

#if __IPHONE_OS_VERSION_MIN_REQUIRED
   EXTERNAL_LIBINFO(mergJSON)
#endif
