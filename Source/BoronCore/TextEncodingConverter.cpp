/*
This file is part of Darling.

Copyright (C) 2017 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#include <CarbonCore/TextEncodingConverter.h>
#include <CarbonCore/MacErrors.h>
#include <CoreFoundation/CFString.h>

/* Use ICU's C interface without requiring its C++ wrapper language level. */
#define U_SHOW_CPLUSPLUS_API 0
#include <unicode/ucnv.h>
#include <unicode/ucnv_err.h>
#include <unicode/utf16.h>
#include <cstring>
#include <cstdlib>

struct OpaqueTECObjectRef
{
  UConverter *input;
  UConverter *output;
};

static UConverter *
openConverter (TextEncoding encoding)
{
  TextEncodingBase base = GetTextEncodingBase (encoding);
  TextEncodingFormat format = GetTextEncodingFormat (encoding);
  const char *name = NULL;
  char buffer[128];
  UErrorCode error = U_ZERO_ERROR;

  /* Do not silently ignore normalization or legacy mapping variants. */
  if (GetTextEncodingVariant (encoding) != kTextEncodingDefaultVariant)
    return NULL;

  if (base == kTextEncodingUnicodeDefault)
    {
      switch (format)
        {
        case kUnicodeUTF16Format:
          name = U_IS_BIG_ENDIAN ? "UTF-16BE" : "UTF-16LE";
          break;
        case kUnicodeUTF32Format:
          name = U_IS_BIG_ENDIAN ? "UTF-32BE" : "UTF-32LE";
          break;
        case kUnicodeUTF7Format:
          name = "UTF-7";
          break;
        case kUnicodeUTF8Format:
          name = "UTF-8";
          break;
        case kUnicodeUTF16BEFormat:
          name = "UTF-16BE";
          break;
        case kUnicodeUTF16LEFormat:
          name = "UTF-16LE";
          break;
        case kUnicodeUTF32BEFormat:
          name = "UTF-32BE";
          break;
        case kUnicodeUTF32LEFormat:
          name = "UTF-32LE";
          break;
        default:
          return NULL;
        }
    }
  else if (base == kTextEncodingMacRoman
           && format == kTextEncodingDefaultFormat)
    name = "macintosh";
  else
    {
      CFStringRef iana;
      if (format != kTextEncodingDefaultFormat)
        return NULL;
      iana = CFStringConvertEncodingToIANACharSetName (base);
      if (iana == NULL
          || !CFStringGetCString (iana, buffer, sizeof (buffer),
                                  kCFStringEncodingASCII))
        return NULL;
      name = buffer;
    }

  UConverter *converter = ucnv_open (name, &error);
  if (U_FAILURE (error))
    return NULL;
  ucnv_setToUCallBack (converter, UCNV_TO_U_CALLBACK_STOP, NULL, NULL, NULL,
                       &error);
  ucnv_setFromUCallBack (converter, UCNV_FROM_U_CALLBACK_STOP, NULL, NULL, NULL,
                         &error);
  if (U_FAILURE (error))
    {
      ucnv_close (converter);
      return NULL;
    }
  return converter;
}

static UConverter *
cloneConverter (UConverter *converter, UErrorCode *error)
{
#if U_ICU_VERSION_MAJOR_NUM >= 71
  return ucnv_clone (converter, error);
#else
  return ucnv_safeClone (converter, NULL, NULL, error);
#endif
}

static OSStatus
conversionError (UErrorCode error, bool input)
{
  switch (error)
    {
    case U_TRUNCATED_CHAR_FOUND:
      return kTECPartialCharErr;
    case U_ILLEGAL_CHAR_FOUND:
      return kTextMalformedInputErr;
    case U_INVALID_CHAR_FOUND:
      return input ? kTextUndefinedElementErr : kTECUnmappableElementErr;
    case U_MEMORY_ALLOCATION_ERROR:
      return mFulErr;
    default:
      return paramErr;
    }
}

OSStatus
TECCreateConverter (TECObjectRef *result, TextEncoding inputEncoding,
                    TextEncoding outputEncoding)
{
  if (result == NULL)
    return paramErr;
  *result = NULL;
  TECObjectRef converter = static_cast<TECObjectRef> (
      std::calloc (1, sizeof (OpaqueTECObjectRef)));
  if (converter == NULL)
    return mFulErr;
  converter->input = openConverter (inputEncoding);
  converter->output = openConverter (outputEncoding);
  if (converter->input == NULL || converter->output == NULL)
    {
      TECDisposeConverter (converter);
      return kTextUnsupportedEncodingErr;
    }
  *result = converter;
  return noErr;
}

OSStatus
TECConvertText (TECObjectRef converter, ConstTextPtr input,
                ByteCount inputLength, ByteCount *actualInput, TextPtr output,
                ByteCount outputLength, ByteCount *actualOutput)
{
  ByteCount consumed = 0;
  ByteCount produced = 0;
  if (actualInput != NULL)
    *actualInput = 0;
  if (actualOutput != NULL)
    *actualOutput = 0;
  if (converter == NULL)
    return kTECCorruptConverterErr;
  if (actualInput == NULL || actualOutput == NULL
      || (input == NULL && inputLength != 0)
      || (output == NULL && outputLength != 0))
    return paramErr;

  while (consumed < inputLength)
    {
      UErrorCode error = U_ZERO_ERROR;
      UConverter *decoder = cloneConverter (converter->input, &error);
      UConverter *encoder = cloneConverter (converter->output, &error);
      if (U_FAILURE (error))
        {
          ucnv_close (decoder);
          ucnv_close (encoder);
          return conversionError (error, true);
        }
      const char *source = reinterpret_cast<const char *> (input + consumed);
      const char *limit = reinterpret_cast<const char *> (input + inputLength);
      UChar32 character = ucnv_getNextUChar (decoder, &source, limit, &error);
      if (U_FAILURE (error))
        {
          /* A stateful decoder may consume only a final shift sequence. */
          if (error == U_INDEX_OUTOFBOUNDS_ERROR && source == limit)
            {
              ucnv_close (converter->input);
              converter->input = decoder;
              ucnv_close (encoder);
              *actualInput = inputLength;
              return noErr;
            }
          ucnv_close (decoder);
          ucnv_close (encoder);
          return conversionError (error, true);
        }

      UChar unicode[2];
      int32_t length = 0;
      U16_APPEND_UNSAFE (unicode, length, character);
      const UChar *unicodeSource = unicode;
      char bytes[128];
      char *target = bytes;
      ucnv_fromUnicode (encoder, &target, bytes + sizeof (bytes),
                        &unicodeSource, unicode + length, NULL, false, &error);
      if (U_FAILURE (error))
        {
          ucnv_close (decoder);
          ucnv_close (encoder);
          return conversionError (error, false);
        }
      ByteCount count = target - bytes;
      if (count > outputLength - produced)
        {
          ucnv_close (decoder);
          ucnv_close (encoder);
          return produced == 0 ? kTECBufferBelowMinimumSizeErr
                               : kTECOutputBufferFullStatus;
        }
      if (count != 0)
        std::memcpy (output + produced, bytes, count);
      produced += count;
      consumed = source - reinterpret_cast<const char *> (input);
      *actualInput = consumed;
      *actualOutput = produced;
      ucnv_close (converter->input);
      ucnv_close (converter->output);
      converter->input = decoder;
      converter->output = encoder;
    }
  return noErr;
}

OSStatus
TECFlushText (TECObjectRef converter, TextPtr output, ByteCount outputLength,
              ByteCount *actualOutput)
{
  UErrorCode error = U_ZERO_ERROR;
  if (actualOutput != NULL)
    *actualOutput = 0;
  if (converter == NULL)
    return kTECCorruptConverterErr;
  if (actualOutput == NULL || (output == NULL && outputLength != 0))
    return paramErr;
  UConverter *encoder = cloneConverter (converter->output, &error);
  if (U_FAILURE (error))
    return conversionError (error, false);
  UChar empty = 0;
  const UChar *source = &empty;
  char bytes[128];
  char *target = bytes;
  ucnv_fromUnicode (encoder, &target, bytes + sizeof (bytes), &source, &empty,
                    NULL, true, &error);
  ucnv_close (encoder);
  if (U_FAILURE (error))
    return conversionError (error, false);
  ByteCount count = target - bytes;
  if (count > outputLength)
    return kTECOutputBufferFullStatus;
  if (count != 0)
    std::memcpy (output, bytes, count);
  *actualOutput = count;
  return TECClearConverterContextInfo (converter);
}

OSStatus
TECDisposeConverter (TECObjectRef converter)
{
  if (converter == NULL)
    return kTECCorruptConverterErr;
  ucnv_close (converter->input);
  ucnv_close (converter->output);
  std::free (converter);
  return noErr;
}

OSStatus
TECClearConverterContextInfo (TECObjectRef converter)
{
  if (converter == NULL)
    return kTECCorruptConverterErr;
  ucnv_reset (converter->input);
  ucnv_reset (converter->output);
  return noErr;
}

OSStatus
TECSetBasicOptions (TECObjectRef converter, OptionBits flags)
{
  if (converter == NULL)
    return kTECCorruptConverterErr;
  /* Additional mapping and fallback options require Apple-specific tables. */
  return flags == 0 ? noErr : paramErr;
}

