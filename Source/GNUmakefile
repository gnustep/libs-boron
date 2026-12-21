include $(GNUSTEP_MAKEFILES)/common.make
include ../Version

PACKAGE_NAME = gnustep-boron

LIBRARY_NAME = libgnustep-boron

ADDITIONAL_INCLUDE_DIRS = -I../Headers
ADDITIONAL_LIB_DIRS += $(BORON_DEPENDENCY_LIB_DIRS)
ADDITIONAL_INCLUDE_DIRS += $(BORON_DEPENDENCY_INCLUDE_DIRS)
libgnustep-boron_LIBRARIES_DEPEND_UPON += -lgnustep-corebase \
  -licuuc -licudata -lgnustep-base -lobjc -lpthread
ADDITIONAL_CFLAGS = -DBUILDING_SELF_BORON
ADDITIONAL_CXXFLAGS = -DBUILDING_SELF_BORON
ADDITIONAL_OBJCFLAGS = -DBUILDING_SELF_BORON

libgnustep-boron_INTERFACE_VERSION = $(MAJOR_VERSION)
libgnustep-boron_SUBPROJECTS = BoronTypes BoronCore SDToolbox SDServices

ifeq ($(GNUSTEP_TARGET_OS), mingw32)
  ADDITIONAL_LDFLAGS = -L/mingw/bin
endif

include $(GNUSTEP_MAKEFILES)/library.make

-include Makefile.postamble

