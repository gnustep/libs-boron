include $(GNUSTEP_MAKEFILES)/common.make
include ../Version

PACKAGE_NAME = gnustep-boron

LIBRARY_NAME = libgnustep-boron

ADDITIONAL_INCLUDE_DIRS = -I../Headers
ADDITIONAL_CFLAGS = -DBUILDING_SELF_BORON -Wno-elaborated-enum-base
ADDITIONAL_CXXFLAGS = -DBUILDING_SELF_BORON -Wno-elaborated-enum-base
ADDITIONAL_OBJCFLAGS = -DBUILDING_SELF_BORON

libgnustep-boron_INTERFACE_VERSION = $(MAJOR_VERSION)
libgnustep-boron_SUBPROJECTS = BoronTypes BoronCore SDToolbox SDServices

libgnustep-boron_HEADER_FILES_DIR = ../Headers
libgnustep-boron_HEADER_FILES = ApplicationServices/ApplicationServices.h \
  Carbon/Carbon.h \
  CarbonCore/CarbonCore.h CarbonCore/MacErrors.h CarbonCore/TextCommon.h CarbonCore/TextEncodingConverter.h CarbonCore/UnicodeConverter.h \
  ColorSync/ColorSync.h \
  CoreServices/CoreServices.h \
  HIServices/Accessibility.h HIServices/AXActionConstants.h HIServices/AXAttributeConstants.h HIServices/AXConstants.h HIServices/AXError.h HIServices/AXNotificationConstants.h HIServices/AXRoleConstants.h HIServices/AXUIElement.h HIServices/AXValueConstants.h HIServices/HIServices.h HIServices/UniversalAccess.h \
  HIToolbox/CarbonEventsCore.h HIToolbox/Events.h HIToolbox/HIToolbox.h \
  LaunchServices/LaunchServices.h LaunchServices/UTCoreTypes.h LaunchServices/UTType.h \
  MacTypes.h

ifeq ($(GNUSTEP_TARGET_OS), mingw32)
  ADDITIONAL_LDFLAGS = -L/mingw/bin
endif

include $(GNUSTEP_MAKEFILES)/library.make

-include Makefile.postamble

