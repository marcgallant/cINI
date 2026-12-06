CINI_OBJ = cINI.o
CINI_LIBNAME = libcini

LDLIBS = -lm

LIBVERSION = 1.0.0
CINI_SOVERSION = 1

CINI_SO_LDFLAG=-Wl,-soname=$(CINI_LIBNAME).so.$(CINI_SOVERSION)

PREFIX ?= /usr/local
INCLUDE_PATH ?= include/cini
LIBRARY_PATH ?= lib

INSTALL_INCLUDE_PATH = $(DESTDIR)$(PREFIX)/$(INCLUDE_PATH)
INSTALL_LIBRARY_PATH = $(DESTDIR)$(PREFIX)/$(LIBRARY_PATH)

INSTALL ?= cp -a

CC = gcc -std=c89

# validate gcc version for use fstack-protector-strong
MIN_GCC_VERSION = "4.9"
GCC_VERSION := "`$(CC) -dumpversion`"
IS_GCC_ABOVE_MIN_VERSION := $(shell expr "$(GCC_VERSION)" ">=" "$(MIN_GCC_VERSION)")
ifeq "$(IS_GCC_ABOVE_MIN_VERSION)" "1"
    CFLAGS += -fstack-protector-strong
else
    CFLAGS += -fstack-protector
endif

PIC_FLAGS = -fPIC
R_CFLAGS = $(PIC_FLAGS) -pedantic -Wall -Werror -Wstrict-prototypes -Wwrite-strings -Wshadow -Winit-self -Wcast-align -Wformat=2 -Wmissing-prototypes -Wstrict-overflow=2 -Wcast-qual -Wc++-compat -Wundef -Wswitch-default -Wconversion $(CFLAGS)

uname := $(shell sh -c 'uname -s 2>/dev/null || echo false')

#library file extensions
SHARED = so
STATIC = a

#cINI library names
CINI_SHARED = $(CINI_LIBNAME).$(SHARED)
CINI_SHARED_VERSION = $(CINI_LIBNAME).$(SHARED).$(LIBVERSION)
CINI_SHARED_SO = $(CINI_LIBNAME).$(SHARED).$(CINI_SOVERSION)
CINI_STATIC = $(CINI_LIBNAME).$(STATIC)

SHARED_CMD = $(CC) -shared -o

.PHONY: all shared static tests clean install

all: shared static tests

shared: $(CINI_SHARED)

static: $(CINI_STATIC)

.c.o:
	$(CC) -c $(R_CFLAGS) $<

#static libraries
#cINI
$(CINI_STATIC): $(CINI_OBJ)
	$(AR) rcs $@ $<

#shared libraries .so.1.0.0
#cINI
$(CINI_SHARED_VERSION): $(CINI_OBJ)
	$(CC) -shared -o $@ $< $(CINI_SO_LDFLAG) $(LDFLAGS)

#objects
#cINI
$(CINI_OBJ): cINI.c cINI.h

#links .so -> .so.1 -> .so.1.0.0
#cINI
$(CINI_SHARED_SO): $(CINI_SHARED_VERSION)
	ln -s $(CINI_SHARED_VERSION) $(CINI_SHARED_SO)
$(CINI_SHARED): $(CINI_SHARED_SO)
	ln -s $(CINI_SHARED_SO) $(CINI_SHARED)

#install
#cINI
install-cjson:
	mkdir -p $(INSTALL_LIBRARY_PATH) $(INSTALL_INCLUDE_PATH)
	$(INSTALL) cINI.h $(INSTALL_INCLUDE_PATH)
	$(INSTALL) $(CINI_SHARED) $(CINI_SHARED_SO) $(CINI_SHARED_VERSION) $(INSTALL_LIBRARY_PATH)

install: install-cjson

#uninstall
#cINI
uninstall-cjson: uninstall-utils
	$(RM) $(INSTALL_LIBRARY_PATH)/$(CINI_SHARED)
	$(RM) $(INSTALL_LIBRARY_PATH)/$(CINI_SHARED_VERSION)
	$(RM) $(INSTALL_LIBRARY_PATH)/$(CINI_SHARED_SO)
	$(RM) $(INSTALL_INCLUDE_PATH)/cINI.h

remove-dir:
	$(if $(wildcard $(INSTALL_LIBRARY_PATH)/*.*),,rmdir $(INSTALL_LIBRARY_PATH))
	$(if $(wildcard $(INSTALL_INCLUDE_PATH)/*.*),,rmdir $(INSTALL_INCLUDE_PATH))

uninstall: uninstall-cjson remove-dir

clean:
	$(RM) $(CINI_OBJ) #delete object files
	$(RM) $(CINI_SHARED) $(CINI_SHARED_VERSION) $(CINI_SHARED_SO) $(CINI_STATIC) #delete cINI
