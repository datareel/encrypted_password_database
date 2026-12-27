# Rules to compile the KMS (drkms key server) block components
# ===============================================================
# 12/27/2026: For epdb_auth_tool and the GUI: the KMS block calls
# (src/db_kms.cpp), the drkms client (fcrypt's fckms), the drkms wire
# format (fcrypt/3plibs/drkms) and the gxSSL class. Needs
# -D__USE_GX_SSL_EXTENSIONS__ and -I fcrypt/3plibs/drkms, and ws2_32.lib
# on Windows. Include after datareel_objs.mak (the gxssl rule).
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
# ===============================================================
