/* PlistParser.c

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

struct _UTParserContext
{
  CFMutableDictionaryRef typeMap;
  CFMutableDictionaryRef tagClassMap;
  CFStringRef identifier;
};

static CFStringRef
copyLowercase (CFStringRef string)
{
  CFMutableStringRef result = CFStringCreateMutableCopy (NULL, 0, string);
  CFStringLowercase (result, NULL);
  return result;
}

static void
appendTag (CFMutableDictionaryRef map, CFStringRef tag, CFStringRef identifier,
           Boolean lowercase)
{
  CFStringRef key;
  CFMutableArrayRef identifiers;
  if (CFGetTypeID (tag) != CFStringGetTypeID ())
    return;
  key = lowercase ? copyLowercase (tag) : CFStringCreateCopy (NULL, tag);
  identifiers = (CFMutableArrayRef)CFDictionaryGetValue (map, key);
  if (identifiers == NULL)
    {
      identifiers = CFArrayCreateMutable (NULL, 0, &kCFTypeArrayCallBacks);
      CFDictionarySetValue (map, key, identifiers);
      CFRelease (identifiers);
    }
  if (!CFArrayContainsValue (identifiers,
                             CFRangeMake (0, CFArrayGetCount (identifiers)),
                             identifier))
    CFArrayAppendValue (identifiers, identifier);
  CFRelease (key);
}

static void
parseTag (const void *key, const void *value, void *ctx)
{
  struct _UTParserContext *context = ctx;
  CFMutableDictionaryRef tags;
  Boolean lowercase;
  if (CFGetTypeID (key) != CFStringGetTypeID ())
    return;
  tags = (CFMutableDictionaryRef)CFDictionaryGetValue (context->tagClassMap,
                                                       key);
  if (tags == NULL)
    {
      tags = CFDictionaryCreateMutable (NULL, 0, &kCFTypeDictionaryKeyCallBacks,
                                        &kCFTypeDictionaryValueCallBacks);
      CFDictionarySetValue (context->tagClassMap, key, tags);
      CFRelease (tags);
    }
  lowercase = CFEqual (key, kUTTagClassFilenameExtension)
              || CFEqual (key, kUTTagClassMIMEType);
  if (CFGetTypeID (value) == CFArrayGetTypeID ())
    {
      CFIndex i;
      for (i = 0; i < CFArrayGetCount (value); i++)
        appendTag (tags, CFArrayGetValueAtIndex (value, i), context->identifier,
                   lowercase);
    }
  else
    appendTag (tags, value, context->identifier, lowercase);
}

void
_UTParseAppPropertyListIntoMaps (CFPropertyListRef plist,
                                 CFMutableDictionaryRef typeMap,
                                 CFMutableDictionaryRef tagClassMap)
{
  struct _UTParserContext context;
  CFStringRef keys[2]
      = { kUTExportedTypeDeclarationsKey, kUTImportedTypeDeclarationsKey };
  int section;
  if (plist == NULL || CFGetTypeID (plist) != CFDictionaryGetTypeID ())
    return;
  context.typeMap = typeMap;
  context.tagClassMap = tagClassMap;
  for (section = 0; section < 2; section++)
    {
      CFArrayRef types = CFDictionaryGetValue (plist, keys[section]);
      CFIndex i;
      if (types == NULL || CFGetTypeID (types) != CFArrayGetTypeID ())
        continue;
      for (i = 0; i < CFArrayGetCount (types); i++)
        {
          CFDictionaryRef item = CFArrayGetValueAtIndex (types, i);
          CFMutableDictionaryRef type;
          CFStringRef identifier;
          CFDictionaryRef tags;
          CFStringRef path;
          if (CFGetTypeID (item) != CFDictionaryGetTypeID ())
            continue;
          identifier = CFDictionaryGetValue (item, kUTTypeIdentifierKey);
          if (identifier == NULL
              || CFGetTypeID (identifier) != CFStringGetTypeID ()
              || CFStringGetLength (identifier) == 0)
            continue;
          identifier = copyLowercase (identifier);
          if (CFDictionaryContainsKey (typeMap, identifier))
            {
              CFRelease (identifier);
              continue;
            }
          type = CFDictionaryCreateMutableCopy (NULL, 0, item);
          CFDictionarySetValue (type, kUTTypeIdentifierKey, identifier);
          CFDictionarySetValue (type, CFSTR ("GSUTIIsExported"),
                                section == 0 ? kCFBooleanTrue
                                             : kCFBooleanFalse);
          path = CFDictionaryGetValue (plist,
                                       CFSTR ("GSUTIDeclaringBundlePath"));
          if (path != NULL && CFGetTypeID (path) == CFStringGetTypeID ())
            {
              CFURLRef url = CFURLCreateWithFileSystemPath (
                  NULL, path, kCFURLPOSIXPathStyle, TRUE);
              if (url != NULL)
                {
                  CFDictionarySetValue (type, CFSTR ("GSUTIDeclaringBundleURL"),
                                        url);
                  CFRelease (url);
                }
            }
          CFDictionarySetValue (typeMap, identifier, type);
          context.identifier = identifier;
          tags = CFDictionaryGetValue (type, kUTTypeTagSpecificationKey);
          if (tags != NULL && CFGetTypeID (tags) == CFDictionaryGetTypeID ())
            CFDictionaryApplyFunction (tags, parseTag, &context);
          CFRelease (identifier);
          CFRelease (type);
        }
    }
}

