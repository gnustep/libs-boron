/* UTI.c

   Copyright (C) 2017 Free Software Foundation, Inc.

   Written by: Daniel Ferreira
   Date: June, 2017

   This file is part of GNUstep Boron Library.

   This library is free software; you can redistribute it and/or
   modify it under the terms of the GNU Lesser General Public
   License as published by the Free Software Foundation; either
   version 2.1 of the License, or (at your option) any later version.

   This library is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
   Lesser General Public License for more details.

   You should have received a copy of the GNU Lesser General Public
   License along with this library; see the file COPYING.LIB.
   If not, see <http://www.gnu.org/licenses/> or write to the
   Free Software Foundation, 51 Franklin Street, Fifth Floor,
   Boston, MA 02110-1301, USA.
*/

#include <CoreFoundation/CoreFoundation.h>
#include <LaunchServices/UTType.h>
#include <LaunchServices/UTCoreTypes.h>
#include "Base32.h"
#include "Cache.h"
#include <unicode/ucnv.h>
#include <unicode/ucnv_err.h>

/*
 * The dynamic identifier handling code is inspired in a writeup
 * by Alastair Houghton, which can be found locally in
 * ./dynamic-utis.html.
 *
 * Version a supports aliases, escaped tokens, and multiple values.
 * Unknown versions and malformed encodings are rejected.
 */

static CFStringRef
_UTTypeGetDecodedDynamicAlias (UniChar alias)
{
  switch (alias)
    {
    case '0':
      return kUTTypeConformsToKey;
    case '1':
      return kUTTagClassFilenameExtension;
    case '2':
      return kUTTagClassOSType;
    case '3':
      return kUTTagClassMIMEType;
    case '4':
      return kUTTagClassNSPboardType;
    case '5':
      return CFSTR ("public.url-scheme");
    case '6':
      return kUTTypeData;
    case '7':
      return kUTTypeText;
    case '8':
      return kUTTypePlainText;
    case '9':
      return kUTTypeUTF16PlainText;
    case 'A':
      return CFSTR ("com.apple.traditional-mac-plain-text");
    case 'B':
      return kUTTypeImage;
    case 'C':
      return kUTTypeVideo;
    case 'D':
      return kUTTypeAudio;
    case 'E':
      return kUTTypeDirectory;
    case 'F':
      return kUTTypeFolder;
    }

  return NULL;
}

static void
appendDynamicToken (CFMutableStringRef result, CFStringRef token)
{
  const char *aliases = "0123456789ABCDEF";
  CFIndex i, length = CFStringGetLength (token);
  for (i = 0; i < 16; i++)
    if (CFEqual (token, _UTTypeGetDecodedDynamicAlias (aliases[i])))
      {
        UniChar c = aliases[i];
        CFStringAppendCharacters (result, &c, 1);
        return;
      }
  for (i = 0; i < length; i++)
    {
      UniChar c = CFStringGetCharacterAtIndex (token, i);
      if (c == ',' || c == ':' || c == '=' || c == '\\' || c == 0
          || (length == 1 && _UTTypeGetDecodedDynamicAlias (c) != NULL))
        CFStringAppend (result, CFSTR ("\\"));
      CFStringAppendCharacters (result, &c, 1);
    }
}

static CFStringRef
_UTTypeCreateDynamicIdentifier (CFStringRef key, CFStringRef value,
                                CFStringRef conformsTo)
{
  CFMutableStringRef dynamic = CFStringCreateMutable (NULL, 0);
  CFMutableStringRef result;
  CFStringRef encoded;
  CFStringAppend (dynamic, CFSTR ("?"));
  if (conformsTo != NULL)
    {
      appendDynamicToken (dynamic, kUTTypeConformsToKey);
      CFStringAppend (dynamic, CFSTR ("="));
      appendDynamicToken (dynamic, conformsTo);
      CFStringAppend (dynamic, CFSTR (":"));
    }
  appendDynamicToken (dynamic, key);
  CFStringAppend (dynamic, CFSTR ("="));
  appendDynamicToken (dynamic, value);
  encoded = Base32CreateEncoded (dynamic);
  CFRelease (dynamic);
  if (encoded == NULL)
    return NULL;
  result = CFStringCreateMutable (NULL, 0);
  CFStringAppend (result, CFSTR ("dyn.a"));
  CFStringAppend (result, encoded);
  CFRelease (encoded);
  return result;
}

/* Parse one escaped token, stopping before an unescaped separator. */
static CFStringRef
copyDynamicToken (CFStringRef string, CFIndex *position)
{
  CFIndex length = CFStringGetLength (string);
  CFMutableStringRef token = CFStringCreateMutable (NULL, 0);
  Boolean escaped = FALSE;
  while (*position < length)
    {
      UniChar c = CFStringGetCharacterAtIndex (string, *position);
      if (c == ':' || c == '=' || c == ',')
        break;
      (*position)++;
      if (c == '\\')
        {
          escaped = TRUE;
          if (*position == length)
            {
              CFRelease (token);
              return NULL;
            }
          c = CFStringGetCharacterAtIndex (string, (*position)++);
        }
      CFStringAppendCharacters (token, &c, 1);
    }
  if (!escaped && CFStringGetLength (token) == 1)
    {
      CFStringRef alias = _UTTypeGetDecodedDynamicAlias (
          CFStringGetCharacterAtIndex (token, 0));
      if (alias != NULL)
        {
          CFRelease (token);
          return CFStringCreateCopy (NULL, alias);
        }
    }
  return token;
}

static CFDictionaryRef
_UTTypeCreateTypeFromDynamicIdentifier (CFStringRef identifier)
{
  CFStringRef encoded, decoded, key = NULL;
  CFMutableArrayRef values = NULL;
  CFMutableDictionaryRef result;
  CFIndex position, length;
  if (!CFStringHasPrefix (identifier, CFSTR ("dyn.a"))
      || CFStringGetLength (identifier) <= 5)
    return NULL;
  encoded = CFStringCreateWithSubstring (
      NULL, identifier, CFRangeMake (5, CFStringGetLength (identifier) - 5));
  decoded = Base32CreateDecoded (encoded);
  CFRelease (encoded);
  if (decoded == NULL)
    return NULL;
  result = CFDictionaryCreateMutable (NULL, 0, &kCFTypeDictionaryKeyCallBacks,
                                      &kCFTypeDictionaryValueCallBacks);
  length = CFStringGetLength (decoded);
  position = CFStringHasPrefix (decoded, CFSTR ("?")) ? 1 : 0;
  if (position == length)
    goto invalid;
  while (position < length)
    {
      key = copyDynamicToken (decoded, &position);
      if (key == NULL || CFStringGetLength (key) == 0 || position == length
          || CFStringGetCharacterAtIndex (decoded, position++) != '=')
        goto invalid;
      values = CFArrayCreateMutable (NULL, 0, &kCFTypeArrayCallBacks);
      for (;;)
        {
          CFStringRef value = copyDynamicToken (decoded, &position);
          if (value == NULL)
            goto invalid;
          CFArrayAppendValue (values, value);
          CFRelease (value);
          if (position == length
              || CFStringGetCharacterAtIndex (decoded, position) != ',')
            break;
          position++;
        }
      if (CFDictionaryContainsKey (result, key))
        goto invalid;
      CFDictionarySetValue (result, key, values);
      CFRelease (key);
      CFRelease (values);
      key = NULL;
      values = NULL;
      if (position != length)
        {
          if (CFStringGetCharacterAtIndex (decoded, position++) != ':'
              || position == length)
            goto invalid;
        }
    }
  CFRelease (decoded);
  return result;
invalid:
  if (key != NULL)
    CFRelease (key);
  if (values != NULL)
    CFRelease (values);
  CFRelease (result);
  CFRelease (decoded);
  return NULL;
}

static CFArrayRef
_UTTypeCreateAllIdentifiersForTagInternal (CFStringRef inTagClass,
                                           CFStringRef inTag,
                                           CFStringRef inConformingToUTI)
{
  /*
   * NOTE: the documentation states that this function returns NULL
   * if inTagClass is not a known tag class. However, observed
   * behavior is to return a dynamic identifier anyway.
   */

  if (inTagClass == NULL || inTag == NULL)
    return NULL;

  CFDictionaryRef tagClassMap = _UTCacheCopyTagMap ();
  CFDictionaryRef tagMap = CFDictionaryGetValue (tagClassMap, inTagClass);

  if (tagMap == NULL)
    {
      CFRelease (tagClassMap);

      CFStringRef dynamic = _UTTypeCreateDynamicIdentifier (inTagClass, inTag,
                                                            inConformingToUTI);
      CFArrayRef ret = CFArrayCreate (NULL, (const void **)&dynamic, 1,
                                      &kCFTypeArrayCallBacks);
      CFRelease (dynamic);

      return ret;
    }

  CFMutableStringRef normalized = CFStringCreateMutableCopy (NULL, 0, inTag);
  if (CFEqual (inTagClass, kUTTagClassFilenameExtension)
      || CFEqual (inTagClass, kUTTagClassMIMEType))
    CFStringLowercase (normalized, NULL);
  CFArrayRef allTypes = CFDictionaryGetValue (tagMap, normalized);
  CFRelease (normalized);
  if (allTypes == NULL || CFArrayGetCount (allTypes) == 0)
    {
      CFRelease (tagClassMap);

      CFStringRef dynamic = _UTTypeCreateDynamicIdentifier (inTagClass, inTag,
                                                            inConformingToUTI);
      CFArrayRef ret = CFArrayCreate (NULL, (const void **)&dynamic, 1,
                                      &kCFTypeArrayCallBacks);
      CFRelease (dynamic);

      return ret;
    }

  CFMutableArrayRef filteredTypes
      = CFArrayCreateMutableCopy (NULL, 0, allTypes);

  if (inConformingToUTI != NULL)
    {
      for (CFIndex i = 0; i < CFArrayGetCount (filteredTypes); i++)
        {
          CFStringRef typeId = CFArrayGetValueAtIndex (filteredTypes, i);
          if (!UTTypeConformsTo (typeId, inConformingToUTI))
            {
              CFArrayRemoveValueAtIndex (filteredTypes, i);
              i--;
            }
        }
    }

  if (CFArrayGetCount (filteredTypes) == 0)
    {
      CFRelease (tagClassMap);

      CFStringRef dynamic = _UTTypeCreateDynamicIdentifier (inTagClass, inTag,
                                                            inConformingToUTI);
      CFArrayAppendValue (filteredTypes, dynamic);
      CFRelease (dynamic);

      return filteredTypes;
    }

  CFRelease (tagClassMap);
  return filteredTypes;
}

CFStringRef
UTTypeCreatePreferredIdentifierForTag (CFStringRef inTagClass,
                                       CFStringRef inTag,
                                       CFStringRef inConformingToUTI)
{

  CFStringRef ret;
  CFDictionaryRef typeMap = _UTCacheCopyTypeMap ();

  CFArrayRef allTypes = _UTTypeCreateAllIdentifiersForTagInternal (
      inTagClass, inTag, inConformingToUTI);
  if (allTypes == NULL)
    {
      CFRelease (typeMap);
      return NULL;
    }

  for (CFIndex i = 0; i < CFArrayGetCount (allTypes); i++)
    {
      CFStringRef typeId = CFArrayGetValueAtIndex (allTypes, i);
      if (UTTypeIsDynamic (typeId))
        continue;

      CFDictionaryRef type = CFDictionaryGetValue (typeMap, typeId);

      if (CFDictionaryGetValue (type, CFSTR ("GSUTIIsExported"))
          == kCFBooleanTrue)
        {
          ret = typeId;
          goto found;
        }
    }

  // TODO: public.* identifiers should take precedence

  /*
   * The documentation states that behavior is undefined in this case.
   * So we just pick the first value in the array.
   */
  ret = CFArrayGetValueAtIndex (allTypes, 0);

found:
  ret = CFStringCreateCopy (NULL, ret);
  CFRelease (allTypes);
  CFRelease (typeMap);

  return ret;
}

CFArrayRef
UTTypeCreateAllIdentifiersForTag (CFStringRef inTagClass, CFStringRef inTag,
                                  CFStringRef inConformingToUTI)
{
  return _UTTypeCreateAllIdentifiersForTagInternal (inTagClass, inTag,
                                                    inConformingToUTI);
}

CFStringRef
UTTypeCopyPreferredTagWithClass (CFStringRef inUTI, CFStringRef inTagClass)
{
  CFArrayRef allTags = UTTypeCopyAllTagsWithClass (inUTI, inTagClass);
  if (allTags == NULL)
    return NULL;
  if (CFArrayGetCount (allTags) == 0)
    {
      CFRelease (allTags);
      return NULL;
    }

  CFStringRef ret
      = CFStringCreateCopy (NULL, CFArrayGetValueAtIndex (allTags, 0));
  CFRelease (allTags);
  return ret;
}

CFArrayRef
UTTypeCopyAllTagsWithClass (CFStringRef inUTI, CFStringRef inTagClass)
{
  if (inUTI == NULL || inTagClass == NULL)
    return NULL;

  CFDictionaryRef type;
  if (UTTypeIsDynamic (inUTI))
    type = _UTTypeCreateTypeFromDynamicIdentifier (inUTI);
  else
    type = UTTypeCopyDeclaration (inUTI);

  if (type == NULL)
    return NULL;

  CFDictionaryRef tags;
  if (UTTypeIsDynamic (inUTI))
    tags = type;
  else
    tags = CFDictionaryGetValue (type, kUTTypeTagSpecificationKey);

  if (tags == NULL || CFGetTypeID (tags) != CFDictionaryGetTypeID ())
    {
      CFRelease (type);
      return CFArrayCreate (NULL, NULL, 0, &kCFTypeArrayCallBacks);
    }

  CFArrayRef ret;
  CFTypeRef tag = CFDictionaryGetValue (tags, inTagClass);
  if (tag == NULL)
    {
      CFRelease (type);
      return CFArrayCreate (NULL, NULL, 0, &kCFTypeArrayCallBacks);
    }

  CFMutableArrayRef values
      = CFArrayCreateMutable (NULL, 0, &kCFTypeArrayCallBacks);
  if (CFGetTypeID (tag) == CFArrayGetTypeID ())
    {
      for (CFIndex i = 0; i < CFArrayGetCount (tag); i++)
        {
          CFTypeRef value = CFArrayGetValueAtIndex (tag, i);
          if (CFGetTypeID (value) == CFStringGetTypeID ())
            CFArrayAppendValue (values, value);
        }
    }
  else if (CFGetTypeID (tag) == CFStringGetTypeID ())
    CFArrayAppendValue (values, tag);
  ret = values;

  CFRelease (type);
  return ret;
}

Boolean
UTTypeEqual (CFStringRef first, CFStringRef second)
{
  return first != NULL && second != NULL
         && CFStringCompare (first, second, kCFCompareCaseInsensitive) == 0;
}

static Boolean
conformsTo (CFStringRef identifier, CFStringRef parent, CFMutableSetRef visited)
{
  CFDictionaryRef type;
  CFTypeRef parents;
  CFMutableStringRef key;
  Boolean result = FALSE;
  if (identifier == NULL || CFGetTypeID (identifier) != CFStringGetTypeID ())
    return FALSE;
  if (UTTypeEqual (identifier, parent))
    return TRUE;
  key = CFStringCreateMutableCopy (NULL, 0, identifier);
  CFStringLowercase (key, NULL);
  if (CFSetContainsValue (visited, key))
    {
      CFRelease (key);
      return FALSE;
    }
  CFSetAddValue (visited, key);
  CFRelease (key);
  type = UTTypeIsDynamic (identifier)
             ? _UTTypeCreateTypeFromDynamicIdentifier (identifier)
             : UTTypeCopyDeclaration (identifier);
  if (type == NULL)
    return FALSE;
  parents = CFDictionaryGetValue (type, kUTTypeConformsToKey);
  if (parents != NULL && CFGetTypeID (parents) == CFArrayGetTypeID ())
    {
      CFIndex i;
      for (i = 0; !result && i < CFArrayGetCount (parents); i++)
        result
            = conformsTo (CFArrayGetValueAtIndex (parents, i), parent, visited);
    }
  else if (parents != NULL)
    result = conformsTo (parents, parent, visited);
  CFRelease (type);
  return result;
}

Boolean
UTTypeConformsTo (CFStringRef identifier, CFStringRef parent)
{
  CFMutableSetRef visited;
  Boolean result;
  if (identifier == NULL || parent == NULL)
    return FALSE;
  visited = CFSetCreateMutable (NULL, 0, &kCFTypeSetCallBacks);
  result = conformsTo (identifier, parent, visited);
  CFRelease (visited);
  return result;
}

CFStringRef
UTTypeCopyDescription (CFStringRef inUTI)
{
  CFDictionaryRef declaration = UTTypeCopyDeclaration (inUTI);
  if (declaration == NULL)
    return NULL;
  CFStringRef description
      = CFDictionaryGetValue (declaration, kUTTypeDescriptionKey);
  CFStringRef ret
      = description != NULL && CFGetTypeID (description) == CFStringGetTypeID ()
            ? CFStringCreateCopy (NULL, description)
            : NULL;

  CFRelease (declaration);
  return ret;
}

Boolean
UTTypeIsDeclared (CFStringRef inUTI)
{
  if (inUTI == NULL)
    return FALSE;

  if (UTTypeIsDynamic (inUTI))
    return FALSE;

  CFDictionaryRef type = UTTypeCopyDeclaration (inUTI);
  if (type == NULL)
    return FALSE;
  CFRelease (type);
  return TRUE;
}

Boolean
UTTypeIsDynamic (CFStringRef inUTI)
{
  return inUTI != NULL && CFStringHasPrefix (inUTI, CFSTR ("dyn."));
}

CFDictionaryRef
UTTypeCopyDeclaration (CFStringRef inUTI)
{
  if (inUTI == NULL)
    return NULL;

  if (UTTypeIsDynamic (inUTI))
    return NULL;

  CFDictionaryRef typeMap = _UTCacheCopyTypeMap ();
  CFMutableStringRef key = CFStringCreateMutableCopy (NULL, 0, inUTI);
  CFStringLowercase (key, NULL);
  CFDictionaryRef type = CFDictionaryGetValue (typeMap, key);
  CFRelease (key);
  if (type == NULL)
    {
      CFRelease (typeMap);
      return NULL;
    }

  CFDictionaryRef result = CFDictionaryCreateCopy (NULL, type);
  CFRelease (typeMap);
  return result;
}

CFURLRef
UTTypeCopyDeclaringBundleURL (CFStringRef inUTI)
{
  CFDictionaryRef type = UTTypeCopyDeclaration (inUTI);
  CFURLRef url;
  if (type == NULL)
    return NULL;
  url = CFDictionaryGetValue (type, CFSTR ("GSUTIDeclaringBundleURL"));
  if (url != NULL)
    CFRetain (url);
  CFRelease (type);
  return url;
}

CFStringRef
UTCreateStringForOSType (OSType type)
{
  char bytes[4] = { type >> 24, type >> 16, type >> 8, type };
  UChar characters[4];
  UErrorCode error = U_ZERO_ERROR;
  UConverter *converter;
  CFStringRef result = NULL;
  if (type == 0)
    return CFStringCreateCopy (NULL, CFSTR (""));
  converter = ucnv_open ("macintosh", &error);
  if (U_FAILURE (error))
    return NULL;
  int32_t length = ucnv_toUChars (converter, characters, 4, bytes, 4, &error);
  if (U_SUCCESS (error))
    result = CFStringCreateWithCharacters (NULL, characters, length);
  ucnv_close (converter);
  return result;
}

OSType
UTGetOSTypeFromString (CFStringRef string)
{
  UChar characters[4];
  char bytes[4];
  UErrorCode error = U_ZERO_ERROR;
  UConverter *converter;
  int32_t length;
  if (string == NULL || CFStringGetLength (string) != 4)
    return 0;
  CFStringGetCharacters (string, CFRangeMake (0, 4), characters);
  converter = ucnv_open ("macintosh", &error);
  if (U_FAILURE (error))
    return 0;
  ucnv_setFromUCallBack (converter, UCNV_FROM_U_CALLBACK_STOP, NULL, NULL, NULL,
                         &error);
  length = ucnv_fromUChars (converter, bytes, 4, characters, 4, &error);
  ucnv_close (converter);
  if (U_FAILURE (error) || length != 4)
    return 0;
  return ((OSType)(UInt8)bytes[0] << 24) | ((OSType)(UInt8)bytes[1] << 16)
         | ((OSType)(UInt8)bytes[2] << 8) | (UInt8)bytes[3];
}

