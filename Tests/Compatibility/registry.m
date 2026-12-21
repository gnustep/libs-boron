/* Copyright (C) 2026 Free Software Foundation, Inc.
   Author: Gregory Casamento <greg.casamento@gmail.com>
   Distributed under the GNU GPL, version 3 or later. */

#import <Foundation/Foundation.h>
#include <Testing.h>
#include <LaunchServices/UTType.h>
#include <LaunchServices/UTCoreTypes.h>
#include "../../Source/BoronTypes/Cache.h"

int
main (void)
{
  NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
  CFDictionaryRef snapshot = _UTCacheCopyTypeMap ();
  NSDictionary *first, *second, *plist;
  CFStringRef identifier, path, description;
  CFURLRef url;

  CFRelease (snapshot);
  first = [NSDictionary dictionaryWithObjectsAndKeys:
    @"org.gnustep.boron.first", @"UTTypeIdentifier",
    @"org.gnustep.boron.second", @"UTTypeConformsTo",
    @"Boron test document", @"UTTypeDescription",
    [NSDictionary dictionaryWithObject: @"boron-fixture"
                               forKey: @"public.filename-extension"],
    @"UTTypeTagSpecification", nil];
  second = [NSDictionary dictionaryWithObjectsAndKeys:
    @"org.gnustep.boron.second", @"UTTypeIdentifier",
    [NSArray arrayWithObjects: @"org.gnustep.boron.first", @"public.text", nil],
    @"UTTypeConformsTo", nil];
  plist = [NSDictionary dictionaryWithObjectsAndKeys:
    [NSArray arrayWithObjects: first, second, @"invalid declaration", nil],
    @"UTExportedTypeDeclarations",
    @"/tmp/BoronFixture.app", @"GSUTIDeclaringBundlePath", nil];
  /* Supply controlled registry input without depending on installed apps. */
  _UTAddPropertyListToCache ((CFDictionaryRef)plist);
  PASS (UTTypeIsDeclared (CFSTR ("ORG.GNUSTEP.BORON.FIRST")),
        "custom declarations are case insensitive");
  PASS (UTTypeConformsTo (CFSTR ("org.gnustep.boron.first"), kUTTypeText),
        "cyclic declarations can still reach a matching parent");
  PASS (!UTTypeConformsTo (CFSTR ("org.gnustep.boron.first"), kUTTypeImage),
        "cyclic declarations terminate for an unrelated parent");
  identifier = UTTypeCreatePreferredIdentifierForTag
    (kUTTagClassFilenameExtension, CFSTR ("boron-fixture"), kUTTypeText);
  PASS (identifier != NULL
        && CFEqual (identifier, CFSTR ("org.gnustep.boron.first")),
        "registered tags support conformance filtering");
  if (identifier != NULL) CFRelease (identifier);
  description = UTTypeCopyDescription (CFSTR ("org.gnustep.boron.first"));
  PASS (description != NULL
        && CFEqual (description, CFSTR ("Boron test document")),
        "registered descriptions are copied");
  if (description != NULL) CFRelease (description);
  url = UTTypeCopyDeclaringBundleURL (CFSTR ("org.gnustep.boron.first"));
  path = url != NULL ? CFURLCopyFileSystemPath (url, kCFURLPOSIXPathStyle)
    : NULL;
  PASS (path != NULL && CFEqual (path, CFSTR ("/tmp/BoronFixture.app")),
        "declaring bundle URL has a usable filesystem path");
  if (path != NULL) CFRelease (path);
  if (url != NULL) CFRelease (url);
  _UTAddPropertyListToCache (NULL);
  _UTAddPropertyListToCache ((CFDictionaryRef)
    [NSDictionary dictionaryWithObject: @"invalid array"
                               forKey: @"UTImportedTypeDeclarations"]);
  PASS (UTTypeIsDeclared (kUTTypePNG),
        "malformed registry input leaves existing declarations intact");
  {
    NSDictionary *bad = [NSDictionary dictionaryWithObjectsAndKeys:
      @"org.gnustep.boron.bad-tags", @"UTTypeIdentifier",
      [NSDictionary dictionaryWithObject:
        [NSArray arrayWithObjects: [NSNumber numberWithInt: 7], @"valid", nil]
        forKey: @"public.filename-extension"], @"UTTypeTagSpecification", nil];
    _UTAddPropertyListToCache ((CFDictionaryRef)
      [NSDictionary dictionaryWithObject: [NSArray arrayWithObject: bad]
                                 forKey: @"UTExportedTypeDeclarations"]);
    identifier = UTTypeCopyPreferredTagWithClass
      (CFSTR ("org.gnustep.boron.bad-tags"), kUTTagClassFilenameExtension);
    PASS (identifier != NULL && CFEqual (identifier, CFSTR ("valid")),
          "tag lookup ignores malformed values in a declaration");
    if (identifier != NULL) CFRelease (identifier);
  }
  RELEASE (pool);
  return 0;
}

