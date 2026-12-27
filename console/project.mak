# WIN32/UNIX common project dependencies, objects, and libraries
# ===============================================================

# Additional library components
SRC_PATH = ..$(PATHSEP)..$(PATHSEP)src$(PATHSEP)
INCLUDE_PATH = ..$(PATHSEP)..$(PATHSEP)include$(PATHSEP)
APP_PATH = ..$(PATHSEP)

# Build dependency rules
# ===============================================================
include ../../env/datareel_deps.mak
include ../../env/fcrypt_deps.mak

AS2PRINT_DEP = $(INCLUDE_PATH)as2print.h $(INCLUDE_PATH)db_auth.h \
	    $(INCLUDE_PATH)dbstring.h  $(INCLUDE_PATH)m_compress.h \
 	    $(INCLUDE_PATH)m_dbase.h $(INCLUDE_PATH)m_globals.h

DB_AUTH_DEP = $(INCLUDE_PATH)as2print.h $(INCLUDE_PATH)db_auth.h \
	    $(INCLUDE_PATH)dbstring.h  $(INCLUDE_PATH)m_compress.h \
 	    $(INCLUDE_PATH)m_dbase.h $(INCLUDE_PATH)m_globals.h

DBSTRING_DEP = $(INCLUDE_PATH)as2print.h $(INCLUDE_PATH)db_auth.h \
	    $(INCLUDE_PATH)dbstring.h  $(INCLUDE_PATH)m_compress.h \
 	    $(INCLUDE_PATH)m_dbase.h $(INCLUDE_PATH)m_globals.h

M_COMPRESS = $(INCLUDE_PATH)as2print.h $(INCLUDE_PATH)db_auth.h \
	    $(INCLUDE_PATH)dbstring.h  $(INCLUDE_PATH)m_compress.h \
 	    $(INCLUDE_PATH)m_dbase.h $(INCLUDE_PATH)m_globals.h

M_DBASE_DEP = $(INCLUDE_PATH)as2print.h $(INCLUDE_PATH)db_auth.h \
	    $(INCLUDE_PATH)dbstring.h  $(INCLUDE_PATH)m_compress.h \
 	    $(INCLUDE_PATH)m_dbase.h $(INCLUDE_PATH)m_globals.h

M_GLOBALS_DEP = $(INCLUDE_PATH)as2print.h $(INCLUDE_PATH)db_auth.h \
	    $(INCLUDE_PATH)dbstring.h  $(INCLUDE_PATH)m_compress.h \
 	    $(INCLUDE_PATH)m_dbase.h $(INCLUDE_PATH)m_globals.h

EPDB_FUNCTIONS_DEP = $(INCLUDE_PATH)as2print.h $(INCLUDE_PATH)db_auth.h \
	    $(INCLUDE_PATH)dbstring.h  $(INCLUDE_PATH)m_compress.h \
 	    $(INCLUDE_PATH)m_dbase.h $(INCLUDE_PATH)m_globals.h \
	    $(APP_PATH)epdb_functions.h $(INCLUDE_PATH)db_kms.h

PROJECT_DEP = $(INCLUDE_PATH)as2print.h $(INCLUDE_PATH)db_auth.h \
	    $(INCLUDE_PATH)dbstring.h  $(INCLUDE_PATH)m_compress.h \
 	    $(INCLUDE_PATH)m_dbase.h $(INCLUDE_PATH)m_globals.h \
	    $(APP_PATH)epdb_functions.h $(INCLUDE_PATH)db_kms.h

# ===============================================================
include ../../env/datareel_objs.mak
include ../../env/fcrypt_objs.mak

# 12/27/2026: KMS (drkms key server) blocks, console tool only: the drkms
# client (fcrypt's fckms), the drkms wire format (fcrypt/3plibs/drkms)
# and the gxSSL class. The GUI does not link them.
DRKMS_PATH = $(FCRYPT_PATH)$(PATHSEP)3plibs$(PATHSEP)drkms$(PATHSEP)

DRKMS_DEP = $(DRKMS_PATH)drkms_proto.h $(DRKMS_PATH)drkms_codec.h $(DRKMS_PATH)drkms_msg.h

FCKMS_DEP = $(FCRYPT_INCLUDE_PATH)fckms.h $(FCRYPT_INCLUDE_PATH)fcfips.h $(DRKMS_DEP)

DB_KMS_DEP = $(INCLUDE_PATH)db_kms.h $(INCLUDE_PATH)db_auth.h $(FCRYPT_INCLUDE_PATH)fckms.h

db_kms$(OBJ_EXT):	$(SRC_PATH)db_kms.cpp $(DB_KMS_DEP)
	$(CPP) $(COMPILE_ONLY) $(COMPILE_FLAGS) $(SRC_PATH)db_kms.cpp

fckms$(OBJ_EXT):	$(FCRYPT_SRC_PATH)fckms.cpp $(FCKMS_DEP)
	$(CPP) $(COMPILE_ONLY) $(COMPILE_FLAGS) $(FCRYPT_SRC_PATH)fckms.cpp

drkms_codec$(OBJ_EXT):	$(DRKMS_PATH)drkms_codec.cpp $(DRKMS_DEP)
	$(CPP) $(COMPILE_ONLY) $(COMPILE_FLAGS) $(DRKMS_PATH)drkms_codec.cpp

drkms_msg$(OBJ_EXT):	$(DRKMS_PATH)drkms_msg.cpp $(DRKMS_DEP)
	$(CPP) $(COMPILE_ONLY) $(COMPILE_FLAGS) $(DRKMS_PATH)drkms_msg.cpp

KMS_OBJECTS = db_kms$(OBJ_EXT) fckms$(OBJ_EXT) drkms_codec$(OBJ_EXT) drkms_msg$(OBJ_EXT) gxssl$(OBJ_EXT)

as2print$(OBJ_EXT):	$(SRC_PATH)as2print.cpp $(AS2PRINT_DEP)
	$(CPP) $(COMPILE_ONLY) $(COMPILE_FLAGS) $(SRC_PATH)as2print.cpp

epdb_core$(OBJ_EXT):	$(SRC_PATH)epdb_core.cpp $(DB_AUTH_DEP) $(INCLUDE_PATH)epdb_core.h
	$(CPP) $(COMPILE_ONLY) $(COMPILE_FLAGS) $(SRC_PATH)epdb_core.cpp

epdb_journal$(OBJ_EXT):	$(SRC_PATH)epdb_journal.cpp $(DB_AUTH_DEP) $(INCLUDE_PATH)epdb_journal.h
	$(CPP) $(COMPILE_ONLY) $(COMPILE_FLAGS) $(SRC_PATH)epdb_journal.cpp

db_auth$(OBJ_EXT):	$(SRC_PATH)db_auth.cpp $(DB_AUTH_DEP)
	$(CPP) $(COMPILE_ONLY) $(COMPILE_FLAGS) $(SRC_PATH)db_auth.cpp

dbstring$(OBJ_EXT):	$(SRC_PATH)dbstring.cpp $(DBSTRING_DEP)
	$(CPP) $(COMPILE_ONLY) $(COMPILE_FLAGS) $(SRC_PATH)dbstring.cpp

m_compress$(OBJ_EXT):	$(SRC_PATH)m_compress.cpp $(M_COMPRESS_DEP)
	$(CPP) $(COMPILE_ONLY) $(COMPILE_FLAGS) $(SRC_PATH)m_compress.cpp

m_dbase$(OBJ_EXT):	$(SRC_PATH)m_dbase.cpp $(M_DBASE_DEP)
	$(CPP) $(COMPILE_ONLY) $(COMPILE_FLAGS) $(SRC_PATH)m_dbase.cpp

m_globals$(OBJ_EXT):	$(SRC_PATH)m_globals.cpp $(M_GLOBALS_DEP)
	$(CPP) $(COMPILE_ONLY) $(COMPILE_FLAGS) $(SRC_PATH)m_globals.cpp

epdb_functions$(OBJ_EXT):	$(APP_PATH)epdb_functions.cpp $(EPDB_FUNCTIONS_DEP)
	$(CPP) $(COMPILE_ONLY) $(COMPILE_FLAGS) $(APP_PATH)epdb_functions.cpp

$(PROJECT)$(OBJ_EXT):	../$(PROJECT).cpp $(PROJECT_DEP)
	$(CPP) $(COMPILE_ONLY) $(COMPILE_FLAGS) ../$(PROJECT).cpp

OBJECTS = $(PROJECT)$(OBJ_EXT) as2print$(OBJ_EXT) db_auth$(OBJ_EXT) epdb_core$(OBJ_EXT) epdb_journal$(OBJ_EXT) \
	dbstring$(OBJ_EXT) m_compress$(OBJ_EXT) m_dbase$(OBJ_EXT) epdb_functions$(OBJ_EXT) \
	m_globals$(OBJ_EXT) $(DATAREEL_OBJECTS) $(FCRYPT_CRYPTO_OBJECTS) $(FCRYPT_OBJECTS) $(KMS_OBJECTS)
# ===============================================================
