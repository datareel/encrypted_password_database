# WIN32/UNIX common project dependencies, objects, and libraries
# ===============================================================

# Additional library components
SRC_PATH = ..$(PATHSEP)..$(PATHSEP)src$(PATHSEP)
INCLUDE_PATH = ..$(PATHSEP)..$(PATHSEP)include$(PATHSEP)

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

PROJECT_DEP = $(APP_PATH)$(PATHSEP)$(PROJECT).h \
	    $(INCLUDE_PATH)as2print.h $(INCLUDE_PATH)db_auth.h \
	    $(INCLUDE_PATH)dbstring.h  $(INCLUDE_PATH)m_compress.h \
 	    $(INCLUDE_PATH)m_dbase.h $(INCLUDE_PATH)m_globals.h \
	    $(APP_PATH)$(PATHSEP)app_defs.h \
	    $(APP_PATH)$(PATHSEP)a_panel.h \
	    $(APP_PATH)$(PATHSEP)c_panel.h \
	    $(APP_PATH)$(PATHSEP)d_panel.h \
	    $(APP_PATH)$(PATHSEP)e_panel.h \
	    $(APP_PATH)$(PATHSEP)f_panel.h \
	    $(APP_PATH)$(PATHSEP)g_thread.h \
	    $(APP_PATH)$(PATHSEP)lprinter.h \
	    $(APP_PATH)$(PATHSEP)lp_panel.h \
	    $(APP_PATH)$(PATHSEP)mciplay.h \
	    $(APP_PATH)$(PATHSEP)m_doc.h \
	    $(APP_PATH)$(PATHSEP)m_frame.h \
	    $(APP_PATH)$(PATHSEP)m_grid.h \
	    $(APP_PATH)$(PATHSEP)m_text.h \
	    $(APP_PATH)$(PATHSEP)pspage.h \
	    $(APP_PATH)$(PATHSEP)psprint.h \
	    $(APP_PATH)$(PATHSEP)p_config.h \
	    $(APP_PATH)$(PATHSEP)startdoc.h \
	    $(APP_PATH)$(PATHSEP)st_frame.h \
	    $(APP_PATH)$(PATHSEP)st_panel.h \
	    $(APP_PATH)$(PATHSEP)winapp.h \
	    $(APP_PATH)$(PATHSEP)wx_incs.h \
	    $(APP_PATH)$(PATHSEP)new_panel.h \
	    $(APP_PATH)$(PATHSEP)epdb_art.h $(APP_PATH)$(PATHSEP)epdb_icons.h \
	    $(APP_PATH)$(PATHSEP)epdb_widgets.h $(APP_PATH)$(PATHSEP)epdb_recent.h $(APP_PATH)$(PATHSEP)epdb_text.h $(APP_PATH)$(PATHSEP)epdb_print.h \
	    $(APP_PATH)$(PATHSEP)epdb_cmdbuild.h $(APP_PATH)$(PATHSEP)sc_picker.h \
	    $(APP_PATH)$(PATHSEP)unlock_dlg.h $(APP_PATH)$(PATHSEP)details_pane.h \
	    $(APP_PATH)$(PATHSEP)misc_dlg.h $(APP_PATH)$(PATHSEP)cmdbuild_dlg.h $(APP_PATH)$(PATHSEP)epdb_version.h \
	    $(APP_PATH)$(PATHSEP)add_user_panel.h \
	    $(APP_PATH)$(PATHSEP)kms_gui.h $(INCLUDE_PATH)db_kms.h \
	    $(APP_PATH)$(PATHSEP)a_panel.cpp $(APP_PATH)$(PATHSEP)record_form.cpp $(APP_PATH)$(PATHSEP)record_form.h \
	    $(APP_PATH)$(PATHSEP)epdb_gui_hooks.cpp $(APP_PATH)$(PATHSEP)epdb_gui_hooks.h \
	    $(APP_PATH)$(PATHSEP)backup.cpp \
	    $(APP_PATH)$(PATHSEP)compare.cpp \
	    $(APP_PATH)$(PATHSEP)c_panel.cpp \
	    $(APP_PATH)$(PATHSEP)d_panel.cpp \
	    $(APP_PATH)$(PATHSEP)export.cpp \
	    $(APP_PATH)$(PATHSEP)e_panel.cpp \
	    $(APP_PATH)$(PATHSEP)f_panel.cpp \
	    $(APP_PATH)$(PATHSEP)g_thread.cpp \
	    $(APP_PATH)$(PATHSEP)htmprint.cpp \
	    $(APP_PATH)$(PATHSEP)import.cpp \
	    $(APP_PATH)$(PATHSEP)lprinter.cpp \
	    $(APP_PATH)$(PATHSEP)lp_panel.cpp \
	    $(APP_PATH)$(PATHSEP)mciplay.cpp \
	    $(APP_PATH)$(PATHSEP)merge.cpp \
	    $(APP_PATH)$(PATHSEP)m_doc.cpp \
	    $(APP_PATH)$(PATHSEP)m_frame.cpp \
	    $(APP_PATH)$(PATHSEP)m_grid.cpp \
	    $(APP_PATH)$(PATHSEP)m_tbar.cpp \
	    $(APP_PATH)$(PATHSEP)m_text.cpp \
	    $(APP_PATH)$(PATHSEP)pspage.cpp \
	    $(APP_PATH)$(PATHSEP)psprint.cpp \
	    $(APP_PATH)$(PATHSEP)p_config.cpp \
	    $(APP_PATH)$(PATHSEP)rebuild.cpp \
	    $(APP_PATH)$(PATHSEP)startdoc.cpp \
	    $(APP_PATH)$(PATHSEP)stats.cpp \
	    $(APP_PATH)$(PATHSEP)st_frame.cpp \
	    $(APP_PATH)$(PATHSEP)st_panel.cpp \
	    $(APP_PATH)$(PATHSEP)template.cpp \
	    $(APP_PATH)$(PATHSEP)txtprint.cpp \
	    $(APP_PATH)$(PATHSEP)winapp.cpp \
	    $(APP_PATH)$(PATHSEP)new_panel.cpp \
	    $(APP_PATH)$(PATHSEP)epdb_art.cpp $(APP_PATH)$(PATHSEP)epdb_widgets.cpp $(APP_PATH)$(PATHSEP)epdb_text.cpp $(APP_PATH)$(PATHSEP)epdb_print.cpp \
	    $(APP_PATH)$(PATHSEP)epdb_recent.cpp $(APP_PATH)$(PATHSEP)epdb_cmdbuild.cpp \
	    $(APP_PATH)$(PATHSEP)sc_picker.cpp $(APP_PATH)$(PATHSEP)unlock_dlg.cpp \
	    $(APP_PATH)$(PATHSEP)details_pane.cpp $(APP_PATH)$(PATHSEP)misc_dlg.cpp $(APP_PATH)$(PATHSEP)cmdbuild_dlg.cpp \
	    $(APP_PATH)$(PATHSEP)add_user_panel.cpp $(APP_PATH)$(PATHSEP)kms_gui.cpp

# ===============================================================
include ../../env/datareel_objs.mak
include ../../env/fcrypt_objs.mak
include ../../env/kms_objs.mak # 12/27/2026: KMS (drkms key server) blocks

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

$(PROJECT)$(OBJ_EXT):	$(APP_PATH)$(PATHSEP)$(PROJECT).cpp $(PROJECT_DEP)
	$(CPP) $(COMPILE_ONLY) $(COMPILE_FLAGS) $(APP_PATH)$(PATHSEP)$(PROJECT).cpp

$(PROJECT).res:	$(APP_PATH)$(PATHSEP)$(PROJECT).rc $(WXDIR)\include\wx\msw\wx.rc
	$(RC) -r /i$(WXDIR)\include /i$(APP_PATH) -fo$@ $(APP_PATH)$(PATHSEP)$(PROJECT).rc

OBJECTS = $(PROJECT)$(OBJ_EXT) as2print$(OBJ_EXT) db_auth$(OBJ_EXT) epdb_core$(OBJ_EXT) epdb_journal$(OBJ_EXT) \
	dbstring$(OBJ_EXT) m_compress$(OBJ_EXT) m_dbase$(OBJ_EXT) \
	m_globals$(OBJ_EXT) $(DATAREEL_OBJECTS) $(FCRYPT_CRYPTO_OBJECTS) $(KMS_OBJECTS)

RCS = $(PROJECT).res
# ===============================================================
