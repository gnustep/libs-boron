/* Base32.c

   Copyright (C) 2017 Free Software Foundation, Inc.

   Author: Daniel Ferreira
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

/*
 * This is heavily based on "decode-dyn-uti.swift", authored by Jacob
 * Bandes-Storch (https://gist.github.com/jtbandes/19646e7457208ae9b1ad),
 * licensed under the public domain.
 *
 * We implement a custom Base32 encoder/decoder for the Apple UTI dynamic
 * identifier format.
 */

#include "Base32.h"
#include <stdlib.h>
#include <string.h>

static const char alphabet[] = "abcdefghkmnpqrstuvwxyz0123456789";

CFStringRef
Base32CreateEncoded (CFStringRef text)
{
  CFDataRef data;
  CFIndex length, i, count = 0;
  const UInt8 *bytes;
  UInt8 *output;
  unsigned int bits = 0, value = 0;
  CFStringRef result;
  if (text == NULL)
    return NULL;
  data = CFStringCreateExternalRepresentation (NULL, text,
                                               kCFStringEncodingUTF8, 0);
  if (data == NULL)
    return NULL;
  length = CFDataGetLength (data);
  bytes = CFDataGetBytePtr (data);
  output = malloc ((size_t)length * 2 + 1);
  if (output == NULL)
    {
      CFRelease (data);
      return NULL;
    }
  for (i = 0; i < length; i++)
    {
      value = (value << 8) | bytes[i];
      bits += 8;
      while (bits >= 5)
        {
          bits -= 5;
          output[count++] = alphabet[(value >> bits) & 31];
        }
    }
  if (bits != 0)
    output[count++] = alphabet[(value << (5 - bits)) & 31];
  result = CFStringCreateWithBytes (NULL, output, count, kCFStringEncodingASCII,
                                    FALSE);
  free (output);
  CFRelease (data);
  return result;
}

CFStringRef
Base32CreateDecoded (CFStringRef text)
{
  CFIndex length, i, count = 0;
  UInt8 *output;
  unsigned int bits = 0, value = 0;
  CFStringRef result = NULL;
  if (text == NULL)
    return NULL;
  length = CFStringGetLength (text);
  output = malloc ((size_t)length + 1);
  if (output == NULL)
    return NULL;
  for (i = 0; i < length; i++)
    {
      UniChar c = CFStringGetCharacterAtIndex (text, i);
      const char *position;
      if (c == 0 || c > 127 || (position = strchr (alphabet, c)) == NULL)
        goto done;
      value = (value << 5) | (unsigned int)(position - alphabet);
      bits += 5;
      if (bits >= 8)
        {
          bits -= 8;
          output[count++] = (value >> bits) & 255;
        }
    }
  if (bits >= 5 || (value & ((1U << bits) - 1)) != 0)
    goto done;
  result = CFStringCreateWithBytes (NULL, output, count, kCFStringEncodingUTF8,
                                    FALSE);
done:
  free (output);
  return result;
}

