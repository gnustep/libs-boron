/* Loader.c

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

#include "Cache.h"
#include "BuiltinTypes.h"
#include <CoreFoundation/CoreFoundation.h>
#import <Foundation/Foundation.h>

/* Initialization is lazy: Objective-C classes must be registered first. */
void
_UTLoadDeclarations (void)
{
  NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
  NSMutableArray *types = [NSMutableArray array];
  NSUInteger i;
  NSDictionary *extensions = [NSDictionary dictionaryWithObjectsAndKeys:
    @"txt,text", @"public.plain-text", @"html,htm", @"public.html",
    @"json", @"public.json", @"xml", @"public.xml",
    @"jpg,jpeg", @"public.jpeg", @"png", @"public.png",
    @"gif", @"com.compuserve.gif", @"tif,tiff", @"public.tiff",
    @"svg", @"public.svg-image", @"pdf", @"com.adobe.pdf",
    @"zip", @"public.zip-archive",
    @"csv", @"public.comma-separated-values-text",
    @"c", @"public.c-source", @"m", @"public.objective-c-source",
    @"mp3", @"public.mp3", @"mp4", @"public.mpeg-4", nil];
  NSDictionary *mimeTypes = [NSDictionary dictionaryWithObjectsAndKeys:
    @"text/plain", @"public.plain-text", @"text/html", @"public.html",
    @"application/json", @"public.json", @"application/xml", @"public.xml",
    @"image/jpeg", @"public.jpeg", @"image/png", @"public.png",
    @"image/gif", @"com.compuserve.gif", @"image/tiff", @"public.tiff",
    @"image/svg+xml", @"public.svg-image", @"application/pdf", @"com.adobe.pdf",
    @"application/zip", @"public.zip-archive", @"text/csv",
    @"public.comma-separated-values-text", @"audio/mpeg", @"public.mp3",
    @"video/mp4", @"public.mpeg-4", nil];

  for (i = 0; i < sizeof (builtinTypes) / sizeof (builtinTypes[0]); i++)
    {
      NSString *identifier =
        [NSString stringWithUTF8String: builtinTypes[i].identifier];
      NSString *parents =
        [NSString stringWithUTF8String: builtinTypes[i].parents];
      NSMutableDictionary *type = [NSMutableDictionary dictionary];
      NSMutableDictionary *tags = [NSMutableDictionary dictionary];
      NSString *extension = [extensions objectForKey: identifier];
      NSString *mime = [mimeTypes objectForKey: identifier];
      [type setObject: identifier forKey: @"UTTypeIdentifier"];
      if ([parents length] != 0)
        [type setObject: [parents componentsSeparatedByString: @", "]
                forKey: @"UTTypeConformsTo"];
      if (extension != nil)
        [tags setObject: [extension componentsSeparatedByString: @","]
                forKey: @"public.filename-extension"];
      if (mime != nil)
        [tags setObject: mime forKey: @"public.mime-type"];
      [type setObject: tags forKey: @"UTTypeTagSpecification"];
      [types addObject: type];
    }
  _UTAddPropertyListToCache ((CFDictionaryRef)
    [NSDictionary dictionaryWithObject: types
                               forKey: @"UTExportedTypeDeclarations"]);

  /* Retain support for the original system declarations file. */
  NSDictionary *plist = [NSDictionary dictionaryWithContentsOfFile:
    @"/usr/local/share/GNUstep/utis.plist"];
  if (plist != nil)
    _UTAddPropertyListToCache ((CFDictionaryRef)plist);

  NSMutableArray *bundles = [NSMutableArray arrayWithArray:
    [NSBundle allBundles]];
  NSBundle *main = [NSBundle mainBundle];
  if (main != nil && ![bundles containsObject: main])
    [bundles addObject: main];
  for (i = 0; i < [bundles count]; i++)
    {
      NSBundle *bundle = [bundles objectAtIndex: i];
      NSDictionary *info = [bundle infoDictionary];
      if (info != nil)
        {
          NSMutableDictionary *declarations =
            [NSMutableDictionary dictionaryWithDictionary: info];
          [declarations setObject: [bundle bundlePath]
                           forKey: @"GSUTIDeclaringBundlePath"];
          _UTAddPropertyListToCache ((CFDictionaryRef)declarations);
        }
    }
  RELEASE (pool);
}

