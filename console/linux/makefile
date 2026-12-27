# 10/26/2026: RHEL 10 is the default build. Use makefile_rhel8 or
# makefile_rhel9 for older RHEL builds.
# Define a name for the executable
PROJECT = epdb_auth_tool

INSTALL_DIR = ../../bin/linux

# Datareel library path
DATAREEL_PATH = ../../fcrypt/3plibs/datareel
DATAREEL_SRC_PATH = $(DATAREEL_PATH)/src/
DATAREEL_INCLUDE_PATH = $(DATAREEL_PATH)/include/

FCRYPT_PATH = ../../fcrypt
FCRYPT_SRC_PATH = $(FCRYPT_PATH)/src/
FCRYPT_INCLUDE_PATH = $(FCRYPT_PATH)/include/

OBJ_EXT = .o
PATHSEP = /

# 12/27/2026: fcrypt/3plibs/drkms, the drkms wire format for KMS blocks
ADD_INC_PATHS = -I../../include -I../../src -I../ -I$(DATAREEL_INCLUDE_PATH) -I$(FCRYPT_INCLUDE_PATH) -I$(FCRYPT_PATH)/3plibs/drkms
# 12/27/2026: The gxSSL class (TLS) for the drkms client
SSL_DEFMACS = -D__USE_GX_SSL_EXTENSIONS__

# Define debug macros specific to the gxcode library
64BIT_DEFMACS = -D__64_BIT_DATABASE_ENGINE__ -D_LARGEFILE64_SOURCE -D_FILE_OFFSET_BITS=64 -D_LARGE_FILES
ANSI_DEFMACS = -D__USE_ANSI_CPP__
CPP_DEFMACS = -D__USE_CPP_IOSTREAM__
DISPLAY_DEFMACS = -D__CONSOLE__
THREAD_DEFMACS = -D__REENTRANT__ 
POSIX_DEFMACS= -D_REENTRANT -D_POSIX_PTHREAD_SEMANTICS
UNICODE_DEMACS = -D__HAS_UNICODE__
#SMARTCARD_DEMACS = -D__ENABLE_SMART_CARD__ -D__RHEL7__
#SMARTCARD_DEMACS = -D__ENABLE_SMART_CARD__ -D__RHEL8__
#SMARTCARD_DEMACS = -D__ENABLE_SMART_CARD__ -D__RHEL9__
# 10/26/2026: RHEL 10 smart card support loads the OpenSC PKCS#11 module
# directly, the RHEL 10 OpenSSL has no ENGINE API
SMARTCARD_DEMACS = -D__ENABLE_SMART_CARD__ -D__RHEL10__

# Setup define macros
DEFMACS = -D__UNIX__ -D__POSIX__ -D__LINUX__ -D__X86__ \
$(64BIT_DEFMACS) $(ANSI_DEFMACS) $(BTREE_DEFMACS) $(CPP_DEFMACS) \
$(DATABASE_DEFMACS) $(DEBUG_DEFMACS) $(DEVCACHE_DEFMACS) $(DISPLAY_DEFMACS) \
$(FILESYS_DEFMACS) $(TESTCODE_DEFMACS) $(PS_DEFMACS) $(HTM_DEFMACS) \
$(TXT_DEFMACS) $(IO_DEFMACS) $(THREAD_DEFMACS) $(POSIX_DEFMACS) \
$(UNICODE_DEMACS) $(SMARTCARD_DEMACS) $(SSL_DEFMACS)

# Define macros for compiler and linker
CC = gcc
CPP = g++ 
LINKER = ld

# Define compiler and linker flags macros
# 10/25/2026: Hardening flags, position independent executable with
# stack protection, full RELRO and a non-executable stack
HARDEN_CFLAGS = -fPIE -fstack-protector-strong -fstack-clash-protection -fcf-protection -D_FORTIFY_SOURCE=3
HARDEN_LDFLAGS = -pie -Wl,-z,relro,-z,now -Wl,-z,noexecstack
COMPILE_FLAGS= -Wall $(ADD_INC_PATHS) $(DEFMACS) -fpermissive -O2 $(HARDEN_CFLAGS)
COMPILE_ONLY = -c
OUTPUT = -o
LINKER_FLAGS = $(HARDEN_LDFLAGS) -lpthread -lm -lssl -lcrypto -lz

# Set the project dependencies  
# ===============================================================

# ===============================================================

# Compile the files and build the executable
# ===============================================================
all:	$(PROJECT)$(EXE_EXT)

include ../project.mak

$(PROJECT):	$(OBJECTS)
	$(CPP) $(COMPILE_FLAGS) $(OBJECTS) $(OUTPUT) $(PROJECT) $(LINKER_FLAGS)
# ===============================================================

# Install the binaries to the bin directory
# ===============================================================
install:
	./install.sh
# ===============================================================


# Remove object files and the executable after running make 
# ===============================================================
clean:
	echo Removing all OBJECT files from working directory...
	rm -f *.o 

	echo Removing EXECUTABLE file from working directory...
	rm -f $(PROJECT)
# ===============================================================
