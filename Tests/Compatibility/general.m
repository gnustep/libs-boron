/* Copyright (C) 2026 Free Software Foundation, Inc.
   Author: Gregory Casamento <greg.casamento@gmail.com>
   Distributed under the GNU GPL, version 3 or later. */

#import <Foundation/Foundation.h>
#include <Testing.h>
#include <LaunchServices/UTType.h>
#include <LaunchServices/UTCoreTypes.h>
#include <CarbonCore/TextEncodingConverter.h>
#include <CarbonCore/MacErrors.h>
#include <HIToolbox/CarbonEventsCore.h>
#include <string.h>

static void
checkTypes (void)
{
  CFStringRef string, dynamic, tag;
  CFArrayRef identifiers;
  CFDictionaryRef declaration;
  OSType codes[] = { 0x54455854, 0, 0xffffffff, 0x0080ff20 };
  unsigned int i;

  PASS (UTTypeIsDeclared (kUTTypePNG), "built-in PNG is declared");
  PASS (!UTTypeIsDeclared (CFSTR ("org.gnustep.missing")),
        "unknown type is not declared");
  PASS (UTTypeIsDeclared (CFSTR ("PUBLIC.PNG")),
        "declaration lookup is case insensitive");
  PASS (UTTypeConformsTo (kUTTypePNG, kUTTypePNG),
        "a UTI conforms to itself");
  PASS (UTTypeConformsTo (kUTTypePNG, kUTTypeData),
        "transitive built-in conformance works");
  PASS (!UTTypeConformsTo (kUTTypePNG, kUTTypeAudio),
        "unrelated types do not conform");
  PASS (CFEqual (kUTTypeJSON, CFSTR ("public.json")),
        "JSON constant has its SDK value");
  PASS (CFEqual (kUTTypeScalableVectorGraphics, CFSTR ("public.svg-image")),
        "SVG constant has its SDK value");
  string = UTTypeCreatePreferredIdentifierForTag
    (kUTTagClassFilenameExtension, CFSTR ("PNG"), kUTTypeImage);
  PASS (string != NULL && CFEqual (string, kUTTypePNG),
        "extension lookup is case insensitive and filters conformance");
  if (string != NULL) CFRelease (string);
  string = UTTypeCreatePreferredIdentifierForTag
    (kUTTagClassMIMEType, CFSTR ("application/json"), NULL);
  PASS (string != NULL && CFEqual (string, kUTTypeJSON),
        "MIME lookup uses built-in declarations");
  if (string != NULL) CFRelease (string);
  identifiers = UTTypeCreateAllIdentifiersForTag
    (kUTTagClassFilenameExtension, CFSTR ("png"), kUTTypeAudio);
  PASS (identifiers != NULL && CFArrayGetCount (identifiers) == 1
        && UTTypeIsDynamic (CFArrayGetValueAtIndex (identifiers, 0)),
        "a nonmatching declared type produces a dynamic type");
  if (identifiers != NULL) CFRelease (identifiers);
  dynamic = UTTypeCreatePreferredIdentifierForTag
    (kUTTagClassFilenameExtension, CFSTR ("boron-unknown"), kUTTypeData);
  PASS (dynamic != NULL && UTTypeIsDynamic (dynamic),
        "unknown extensions get dynamic identifiers");
  tag = UTTypeCopyPreferredTagWithClass (dynamic, kUTTagClassFilenameExtension);
  PASS (tag != NULL && CFEqual (tag, CFSTR ("boron-unknown")),
        "dynamic identifier preserves its tag after temporary arrays die");
  PASS (UTTypeConformsTo (dynamic, kUTTypeData),
        "dynamic identifier preserves its conformance");
  if (tag != NULL) CFRelease (tag);
  if (dynamic != NULL) CFRelease (dynamic);
  dynamic = UTTypeCreatePreferredIdentifierForTag
    (kUTTagClassFilenameExtension, CFSTR ("caf\xc3\xa9"), NULL);
  tag = UTTypeCopyPreferredTagWithClass (dynamic, kUTTagClassFilenameExtension);
  PASS (tag != NULL && CFEqual (tag, CFSTR ("caf\xc3\xa9")),
        "dynamic identifiers round-trip UTF-8 tags");
  if (tag != NULL) CFRelease (tag);
  if (dynamic != NULL) CFRelease (dynamic);
  tag = UTTypeCopyPreferredTagWithClass
    (CFSTR ("dyn.age80q6xtqk"), kUTTagClassFilenameExtension);
  PASS (tag != NULL && CFEqual (tag, CFSTR ("frob")),
        "decodes an independently documented Apple dynamic identifier");
  if (tag != NULL) CFRelease (tag);
  PASS (UTTypeConformsTo (CFSTR ("dyn.ah62d4r34ge80q6xtqk"), kUTTypeText),
        "decodes conformance from an Apple dynamic identifier");
  {
    CFStringRef values[] = { CFSTR ("a:b=c,d\\e"), CFSTR ("7"),
                             CFSTR ("x"), CFSTR ("caf\xc3\xa9") };
    for (i = 0; i < sizeof (values) / sizeof (values[0]); i++)
      {
        dynamic = UTTypeCreatePreferredIdentifierForTag
          (kUTTagClassFilenameExtension, values[i], NULL);
        tag = UTTypeCopyPreferredTagWithClass
          (dynamic, kUTTagClassFilenameExtension);
        PASS (tag != NULL && CFEqual (tag, values[i]),
              "dynamic tags preserve escaped separators and literal aliases");
        if (tag != NULL) CFRelease (tag);
        if (dynamic != NULL) CFRelease (dynamic);
      }
  }
  PASS (!UTTypeIsDynamic (NULL) && !UTTypeIsDynamic (CFSTR ("dynamic")),
        "dynamic detection requires the dyn. prefix");
  tag = UTTypeCopyPreferredTagWithClass
    (CFSTR ("dyn.a!"), kUTTagClassFilenameExtension);
  PASS (tag == NULL, "malformed dynamic identifier is rejected");
  if (tag != NULL) CFRelease (tag);
  PASS (UTTypeCopyDescription (CFSTR ("org.gnustep.missing")) == NULL,
        "unknown description is safe");
  PASS (UTTypeCopyDeclaringBundleURL (CFSTR ("org.gnustep.missing")) == NULL,
        "unknown declaring bundle is safe");
  declaration = UTTypeCopyDeclaration (kUTTypePNG);
  PASS (declaration != NULL
        && CFEqual (CFDictionaryGetValue (declaration, kUTTypeIdentifierKey),
                    kUTTypePNG), "declaration remains valid after cache copy");
  if (declaration != NULL) CFRelease (declaration);
  for (i = 0; i < sizeof (codes) / sizeof (codes[0]); i++)
    {
      string = UTCreateStringForOSType (codes[i]);
      PASS (string != NULL && UTGetOSTypeFromString (string) == codes[i],
            "OSType round-trip preserves all four bytes");
      if (string != NULL) CFRelease (string);
    }
  PASS (UTGetOSTypeFromString (NULL) == 0
        && UTGetOSTypeFromString (CFSTR ("abc")) == 0,
        "invalid OSType strings return zero");
}

static void
checkConversion (void)
{
  TECObjectRef converter = NULL;
  TextEncoding utf8 = CreateTextEncoding (kTextEncodingUnicodeDefault, 0,
                                         kUnicodeUTF8Format);
  TextEncoding utf16 = CreateTextEncoding (kTextEncodingUnicodeDefault, 0,
                                          kUnicodeUTF16BEFormat);
  TextEncoding packed = CreateTextEncoding (0x1234, 0x356, 0x1e);
  UInt8 output[600], input[200];
  ByteCount consumed, produced;
  OSStatus status;
  unsigned int i;
  const UInt8 partial[] = { 0xe2, 0x82 };
  const UInt8 euro[] = { 0xe2, 0x82, 0xac };
  const UInt8 invalid[] = { 0xff };
  const UInt8 latin[] = { 0xe9 };

  PASS (packed == 0x7b561234 && GetTextEncodingBase (packed) == 0x1234
        && GetTextEncodingVariant (packed) == 0x356
        && GetTextEncodingFormat (packed) == 0x1e,
        "encoding fields retain their full widths");
  PASS (utf8 == kCFStringEncodingUTF8
        && utf16 == kCFStringEncodingUTF16BE,
        "Unicode encoding retains the base identifier");
  status = TECCreateConverter (&converter, utf8, utf16);
  PASS (status == noErr && converter != NULL, "create Unicode converter");
  if (converter == NULL) return;
  memset (input, 'A', sizeof (input));
  status = TECConvertText (converter, input, sizeof (input), &consumed,
                           output, sizeof (output), &produced);
  PASS (status == noErr && consumed == 200 && produced == 400,
        "long conversion reports cumulative byte counts");
  for (i = 0; i < produced; i += 2)
    if (output[i] != 0 || output[i + 1] != 'A') break;
  PASS (i == produced, "long UTF-16BE output is intact");
  status = TECConvertText (converter, (const UInt8 *)"AB", 2, &consumed,
                           output, 2, &produced);
  PASS (status == kTECOutputBufferFullStatus && consumed == 1 && produced == 2,
        "full output buffer leaves remaining input unconsumed");
  status = TECConvertText (converter, (const UInt8 *)"B", 1, &consumed,
                           output, 1, &produced);
  PASS (status == kTECBufferBelowMinimumSizeErr
        && consumed == 0 && produced == 0,
        "too-small buffer consumes nothing");
  status = TECConvertText (converter, partial, sizeof (partial), &consumed,
                           output, sizeof (output), &produced);
  PASS (status == kTECPartialCharErr && consumed == 0 && produced == 0,
        "truncated UTF-8 is left for the caller to retry");
  status = TECConvertText (converter, euro, sizeof (euro), &consumed,
                           output, sizeof (output), &produced);
  PASS (status == noErr && consumed == 3 && produced == 2
        && output[0] == 0x20 && output[1] == 0xac,
        "retry after partial input converts exactly once");
  status = TECConvertText (converter, invalid, 1, &consumed,
                           output, sizeof (output), &produced);
  PASS (status == kTextMalformedInputErr && consumed == 0,
        "malformed input is reported without silent replacement");
  PASS (TECClearConverterContextInfo (converter) == noErr,
        "converter state can be reset");
  PASS (TECSetBasicOptions (converter, 0x80000000) == paramErr,
        "unsupported options do not silently succeed");
  PASS (TECFlushText (converter, output, sizeof (output), &produced) == noErr
        && produced == 0, "flush works without an input-count pointer");
  PASS (TECConvertText (converter, NULL, 1, &consumed,
                       output, sizeof (output), &produced) == paramErr,
        "invalid input pointer is rejected");
  TECDisposeConverter (converter);
  converter = NULL;
  status = TECCreateConverter (&converter, kTextEncodingISOLatin1, utf8);
  PASS (status == noErr, "legacy Latin-1 converter is available");
  if (converter != NULL)
    {
      status = TECConvertText (converter, latin, 1, &consumed,
                               output, sizeof (output), &produced);
      PASS (status == noErr && consumed == 1 && produced == 2
            && output[0] == 0xc3 && output[1] == 0xa9,
            "Latin-1 maps to UTF-8");
      TECDisposeConverter (converter);
    }
  converter = NULL;
  PASS (TECCreateConverter (&converter, kTextEncodingUnknown, utf8)
        == kTextUnsupportedEncodingErr && converter == NULL,
        "unsupported encoding returns an error and clears the result");
  PASS (TECDisposeConverter (NULL) == kTECCorruptConverterErr,
        "null converter is rejected");
}

int
main (void)
{
  NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
  checkTypes ();
  checkConversion ();
  PASS (EnableSecureEventInput () == unimpErr
        && DisableSecureEventInput () == unimpErr,
        "secure input reports unavailable platform support");
  RELEASE (pool);
  return 0;
}

