/* Copyright (C) 2026 Free Software Foundation, Inc.
   Author: Gregory Casamento <greg.casamento@gmail.com>
   Distributed under the GNU GPL, version 3 or later. */

#import <Foundation/Foundation.h>
#include <Testing.h>
#include <CarbonCore/TextEncodingConverter.h>
#include <CarbonCore/MacErrors.h>
#include <string.h>

int
main (void)
{
  NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
  TextEncoding utf8 = CreateTextEncoding (kTextEncodingUnicodeDefault, 0,
                                         kUnicodeUTF8Format);
  TextEncoding utf7 = CreateTextEncoding (kTextEncodingUnicodeDefault, 0,
                                         kUnicodeUTF7Format);
  TextEncoding utf16 = CreateTextEncoding (kTextEncodingUnicodeDefault, 0,
                                          kUnicodeUTF16Format);
  TECObjectRef converter = NULL;
  const UInt8 pound[] = { 0xc2, 0xa3 };
  const UInt8 face[] = { 0xf0, 0x9f, 0x98, 0x80 };
  const UInt8 malformed[] = { 'A', 0xff };
  const UInt8 macRoman[] = { 0x8e };
  UInt8 output[128];
  UniChar native[2];
  ByteCount read, written, flushed;
  OSStatus status;

  status = TECCreateConverter (&converter, utf8, utf7);
  PASS (status == noErr && converter != NULL, "create stateful UTF-7 encoder");
  if (converter != NULL)
    {
      status = TECConvertText (converter, pound, 2, &read,
                               output, sizeof (output), &written);
      PASS (status == noErr && read == 2, "UTF-7 accepts a non-ASCII scalar");
      status = TECFlushText (converter, NULL, 0, &flushed);
      PASS (status == kTECOutputBufferFullStatus && flushed == 0,
            "too-small flush preserves pending state");
      status = TECFlushText (converter, output + written,
                             sizeof (output) - written, &flushed);
      PASS (status == noErr && written + flushed == 5
            && memcmp (output, "+AKM-", 5) == 0,
            "flush completes the UTF-7 shift sequence");
      status = TECConvertText (converter, (const UInt8 *)"A", 1, &read,
                               output, sizeof (output), &written);
      PASS (status == noErr && written == 1 && output[0] == 'A',
            "successful flush resets state for a new stream");
      TECConvertText (converter, pound, 2, &read,
                      output, sizeof (output), &written);
      PASS (TECClearConverterContextInfo (converter) == noErr,
            "explicit reset discards buffered shift state");
      status = TECFlushText (converter, output, sizeof (output), &flushed);
      PASS (status == noErr && flushed == 0,
            "reset leaves nothing to flush");
      TECDisposeConverter (converter);
    }
  converter = NULL;
  status = TECCreateConverter (&converter, utf8, utf16);
  PASS (status == noErr, "create native UTF-16 converter");
  if (converter != NULL)
    {
      status = TECConvertText (converter, face, 4, &read,
                               output, sizeof (output), &written);
      memcpy (native, output, sizeof (native));
      PASS (status == noErr && read == 4 && written == 4
            && native[0] == 0xd83d && native[1] == 0xde00,
            "supplementary scalar produces native-endian UTF-16 without BOM");
      status = TECConvertText (converter, malformed, 2, &read,
                               output, sizeof (output), &written);
      PASS (status == kTextMalformedInputErr && read == 1 && written == 2,
            "conversion error preserves counts for the valid prefix");
      TECDisposeConverter (converter);
    }
  converter = NULL;
  status = TECCreateConverter (&converter, kTextEncodingMacRoman, utf8);
  PASS (status == noErr, "create MacRoman converter");
  if (converter != NULL)
    {
      status = TECConvertText (converter, macRoman, 1, &read,
                               output, sizeof (output), &written);
      PASS (status == noErr && read == 1 && written == 2
            && output[0] == 0xc3 && output[1] == 0xa9,
            "MacRoman accented character maps correctly");
      TECDisposeConverter (converter);
    }
  converter = NULL;
  status = TECCreateConverter (&converter, utf8, kTextEncodingUS_ASCII);
  PASS (status == noErr, "create ASCII converter");
  if (converter != NULL)
    {
      status = TECConvertText (converter, pound, 2, &read,
                               output, sizeof (output), &written);
      PASS (status == kTECUnmappableElementErr && read == 0 && written == 0,
            "unmappable output is reported without losing input");
      TECDisposeConverter (converter);
    }
  converter = NULL;
  status = TECCreateConverter (&converter, utf8,
    CreateTextEncoding (kTextEncodingUnicodeDefault,
                        kUnicodeNormalizationFormC, kUnicodeUTF8Format));
  PASS (status == kTextUnsupportedEncodingErr && converter == NULL,
        "unsupported normalization is not silently ignored");
  RELEASE (pool);
  return 0;
}

