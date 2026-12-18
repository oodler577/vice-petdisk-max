AUTOMAKE_OPTIONS = subdir-objects

AM_CPPFLAGS = \
	@VICE_CPPFLAGS@ \
	@ARCH_INCLUDES@ \
	-I$(top_builddir)/src \
	-I$(top_srcdir)/src \
	-I$(top_srcdir)/src/vdrive \
	-I$(top_srcdir)/src/lib/p64

AM_CFLAGS = @VICE_CFLAGS@

AM_CXXFLAGS = @VICE_CXXFLAGS@ -DPETDISK_HOST -fno-rtti

AM_LDFLAGS = @VICE_LDFLAGS@


noinst_LIBRARIES = libfsdevice.a

libfsdevice_a_SOURCES = \
	fsdevice-close.c \
	fsdevice-close.h \
	fsdevice-cmdline-options.c \
	fsdevice-cmdline-options.h \
	fsdevice-flush.c \
	fsdevice-flush.h \
	fsdevice-filename.c \
	fsdevice-filename.h \
	fsdevice-open.c \
	fsdevice-open.h \
	fsdevice-read.c \
	fsdevice-read.h \
	fsdevice-resources.c \
	fsdevice-resources.h \
	fsdevice-write.c \
	fsdevice-write.h \
	fsdevice.c \
	petdiskmax.c \
	petdiskmax.h \
	petdiskfw.cpp \
	petdiskfw.h \
	petdisk-firmware/NetworkDataSource.cpp \
	petdisk-firmware/Settings.cpp \
	petdisk-firmware/helpers.cpp \
	petdisk-firmware/D64DataSource.cpp \
	fsdevicetypes.h


EXTRA_DIST = petdisk-firmware/LICENSE petdisk-firmware/UPSTREAM.txt \
	petdisk-firmware/D64DataSource.h \
	petdisk-firmware/DataSource.h \
	petdisk-firmware/EspConn.h \
	petdisk-firmware/EspHttp.h \
	petdisk-firmware/IEEE488.h \
	petdisk-firmware/Logger.h \
	petdisk-firmware/NetworkDataSource.h \
	petdisk-firmware/Settings.h \
	petdisk-firmware/cbmlayout.h \
	petdisk-firmware/githash.h \
	petdisk-firmware/hardware.h \
	petdisk-firmware/hardware_host.h \
	petdisk-firmware/helpers.h \
	petdisk-firmware/petdisk.cpp
