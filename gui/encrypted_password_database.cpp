// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File
// Compiler Used: MSVC, GCC
// Produced By: DataReel Software Development Team
// File Creation Date: 09/20/1999
// Date Last Modified: 10/17/2025
// Copyright (c) 2001-2025 DataReel Software Development
// ----------------------------------------------------------- // 
// ------------- Program Description and Details ------------- // 
// ----------------------------------------------------------- // 
/*
This library is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public
License as published by the Free Software Foundation; either
version 3.0 of the License, or (at your option) any later version.
 
This library is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
General Public License for more details.

You should have received a copy of the GNU General Public
License along with this library; if not, write to the Free Software
Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  
USA

wxWindow 2.X/3.X application frame work.
*/
// ----------------------------------------------------------- // 
#include "app_defs.h"

// --------------------------------------------------------------
// Include files
// --------------------------------------------------------------
#include "encrypted_password_database.h"

#if defined (__UNIX__)
#include <sys/stat.h>
#endif
// --------------------------------------------------------------

// --------------------------------------------------------------
// Resources
// --------------------------------------------------------------
#if defined(__WXGTK__) || defined(__WXMOTIF__)
#endif
// --------------------------------------------------------------

// --------------------------------------------------------------
// Internal global variable initialzation
// --------------------------------------------------------------
MainFrame *frame = 0;
wxappfwProgramConfig *progcfg = 0;

#ifdef __APP_DEBUG_VERSION__
DiskFileB debug_log;
#endif
// --------------------------------------------------------------

// Create a new application object: this macro will allow wxWindows to create
// the application object during program execution (it's better than using a
// static object for many reasons) and also declares the accessor function
// wxGetApp() which will return the reference of the right type not wxApp
IMPLEMENT_APP(WinApp)

// --------------------------------------------------------------
// Standalone functions
// --------------------------------------------------------------
void InitProgramConfig(int argc, char *argv[])
// Initialize the program using config file or default values
{
  gxString sbuf;

  // Construct a new program configuration on the heap. 
  // Due to the potential size of program config structs 
  // use heap space instead of using stack space.
  progcfg = new wxappfwProgramConfig;

  // Get the ARG 0 directory. This path will be used to set the program's
  // working directory. Under Linux if the application is lanuched from
  // Nautilus or Konqueror the working directory will always be set the 
  // users home directory. To avoid this the working directory will be 
  // set here.
  progcfg->arg0_dir = argv[0];

#ifdef __APP_DEBUG_VERSION__
  debug_log << "Entering InitProgramConfig() function" << "\n" << flush;
  debug_log << "InitProgramConfig() constructing wxappfwProgramConfig object"
	    << "\n" << flush;
#endif

#if defined (__WIN32__)
  progcfg->arg0_dir.DeleteAfterLastIncluding("\\");
  
  // Windows environmental variable list used by this application
  gxString app_data;
  CheckEnvVar("APPDATA", app_data);
  gxString home_share;
  CheckEnvVar("HOMESHARE", home_share);
  gxString home_drive;
  CheckEnvVar("HOMEDRIVE", home_drive);
  gxString home_path;
  CheckEnvVar("HOMEPATH", home_path);
  gxString system_drive;
  CheckEnvVar("SystemDrive", system_drive);
  gxString user_profile;
  CheckEnvVar("USERPROFILE", user_profile);

  // Set the default directory paths to the program's working directory
  gxString default_doc_dir = user_profile;
  default_doc_dir << "\\.encrypted_password_database";
  
  if(!::wxDirExists(default_doc_dir.c_str())) {
    futils_mkdir(default_doc_dir.c_str());
  }
  if(!::wxDirExists(default_doc_dir.c_str())) {
    // Error making the default dir
    default_doc_dir = progcfg->homeDir = progcfg->docDir = progcfg->dataDir = progcfg->workDir = progcfg->logDir = (const char *)::wxGetCwd().c_str();
  }
  else {
    progcfg->homeDir = progcfg->docDir = progcfg->dataDir = progcfg->workDir = progcfg->logDir = default_doc_dir;
  }

  progcfg->docDir << "\\" << "docs";
  progcfg->dataDir << "\\" << "data";
  progcfg->logDir << "\\" << "logs";
  
  if(!::wxDirExists(progcfg->docDir.c_str())) {
    if(futils_mkdir(progcfg->docDir.c_str()) != 0) {
      progcfg->docDir = default_doc_dir;
    }
  }
  if(!::wxDirExists(progcfg->dataDir.c_str())) {
    if(futils_mkdir(progcfg->dataDir.c_str()) != 0) {
       progcfg->dataDir = default_doc_dir;
    }
  }
  if(!::wxDirExists(progcfg->logDir.c_str())) {
    if(futils_mkdir(progcfg->logDir.c_str()) != 0) {
      progcfg->logDir = default_doc_dir;
    }
  }

  // Set the default working directory 
  ::wxSetWorkingDirectory(progcfg->workDir.c_str());

  // Set all the program config and log file names  
  progcfg->cfgFile << clear << progcfg->homeDir << "\\" << progcfg->default_cfgFile;
  progcfg->logFile << clear << progcfg->logDir << "\\" << progcfg->default_logFile;
  progcfg->historyFile << clear << progcfg->dataDir << "\\" << progcfg->default_historyFile;

#ifdef __APP_DEBUG_VERSION__
  debug_log << "Env setting for APPDATA = " << app_data.c_str() << "\n" << flush;
  debug_log << "Env setting for HOMESHARE = " << home_share.c_str() << "\n" << flush;
  debug_log << "Env setting for HOMEDRIVE = " << home_drive.c_str() << "\n" << flush;
  debug_log << "Env setting for HOMEPATH = " << home_path.c_str() << "\n" << flush;
  debug_log << "Env setting for SystemDrive = " << system_drive.c_str() << "\n" << flush;
  debug_log << "Env setting for USERPROFILE = " << user_profile.c_str() << "\n" << flush;
#endif // __APP_DEBUG_VERSION__

#elif defined (__UNIX__)
  // 10/27/2026: The home directory is made before it is used as the
  // working directory, a first start showed "Could not set current
  // working directory"
  int has_home = 1;
  int has_datadir = 1;
  int has_docdir = 1;

  if(!::wxDirExists(progcfg->homeDir.c_str())) {
       if(futils_mkdir(progcfg->homeDir.c_str()) != 0) {
	 has_home = 0;
      }
  }
  
  if(has_home) ::wxSetWorkingDirectory(progcfg->homeDir.c_str());

  if(!::wxDirExists(progcfg->dataDir.c_str())) {
       if(futils_mkdir(progcfg->dataDir.c_str()) != 0) {
	 has_datadir = 0;
      }
  }
  
  if(!::wxDirExists(progcfg->docDir.c_str())) {
       if(futils_mkdir(progcfg->docDir.c_str()) != 0) {
	 has_docdir = 0;
       }
  }

  // 10/25/2026: Only the user can read the program directories and
  // config file. New ones are private because of the umask set at start.
  chmod(progcfg->homeDir.c_str(), 0700);
  chmod(progcfg->dataDir.c_str(), 0700);
  chmod(progcfg->docDir.c_str(), 0700);
  chmod(progcfg->cfgFile.c_str(), 0600);
#endif

#ifdef __APP_DEBUG_VERSION__
  debug_log << "Working directory before config read = " << progcfg->workDir.c_str() << "\n" << flush;
  debug_log << "Home directory before config read = " << progcfg->homeDir.c_str() << "\n" << flush;
  debug_log << "Data directory before config read = " << progcfg->dataDir.c_str() << "\n" << flush;
  debug_log << "Doc directory before config read = " << progcfg->docDir.c_str() << "\n" << flush;
  debug_log << "Config file before config read = " << progcfg->cfgFile.c_str() << "\n" << flush;
  debug_log << "Log file before config read = " << progcfg->logFile.c_str() << "\n" << flush;
  debug_log << "History file before config read = " << progcfg->historyFile.c_str() << "\n" << flush;
#endif

  // Look for CfgFile name override in the shell's environment
  char *CurrentCfgFile = 0;
  if((CurrentCfgFile = getenv(progcfg->envSetting.c_str())) != 0) {
    progcfg->cfgFile = CurrentCfgFile;
  }

  // Expected config values
  char *dataDir = 0;
  char *docDir = 0;
  char *reToolBar = 0;
  int custom_color_red;
  int custom_color_green;
  int custom_color_blue;
  int i;
  char *mode = 0;

  // Load the configuration file
  gxConfig *CfgData = new gxConfig;
  int FileStatus = CfgData->Load(progcfg->cfgFile.c_str());

  if(FileStatus == 0) {
    // No config file found.
#ifdef __APP_DEBUG_VERSION__
    debug_log << "Config file not found" << "\n"
	      << "Building default configuration file" << "\n" << flush;
#endif
    DiskFileB dfile(progcfg->cfgFile.c_str(), DiskFileB::df_READWRITE,
		    DiskFileB::df_CREATE); 
    if(!dfile) {
#ifdef __APP_DEBUG_VERSION__
	debug_log << "Cannot create config file " << progcfg->cfgFile.c_str() << "\n" << flush;
#endif
    }
    else { // Write the default config file
      dfile << "# " << progcfg->ProgramName.c_str() << " configuration file" << "\n";
      dfile << "#" << "\n";
      dfile << "\n";
      dfile << "# Directory settings" << "\n";
      dfile << "DataDirectory = " << progcfg->dataDir.c_str() << "\n";
      dfile << "DocumentDirectory = " << progcfg->docDir.c_str() << "\n";
      dfile << "\n";
      dfile << "# Encryption settings" << "\n";
      dfile << "# Mode 3 = AES 256 CBC" << "\n";
      sbuf << clear << (int)DBStringConfig::mode;
      dfile << "EncryptionMode = " << sbuf.c_str() << "\n";
      dfile << "\n";
      dfile << "# Display settings" << "\n";
      sbuf << clear <<  progcfg->ViewToolBar;
      dfile << "ViewToolBar = " << sbuf.c_str() << "\n";
      dfile << "\n";
#ifdef __ENABLE_SMART_CARD__
      dfile << "# Smart card settings" << "\n";
      dfile << "SC_enginePath = " << progcfg->SC_enginePath.c_str() << "\n";
      dfile << "SC_modulePath = " << progcfg->SC_modulePath.c_str() << "\n";
      dfile << "SC_engine_ID = " << progcfg->SC_engine_ID.c_str() << "\n";
      dfile << "SC_cert_id = " << progcfg->SC_cert_id.c_str() << "\n";
      dfile << "# PKCS#11 slot ID of the card to use, empty for any (one card only)" << "\n";
      dfile << "SC_slot = " << progcfg->SC_slot.c_str() << "\n";
      dfile << "\n";
#endif // __ENABLE_SMART_CARD__      
      dfile << "# Security settings" << "\n";
      dfile << "# Close open databases after this many idle minutes, 0 turns it off" << "\n";
      sbuf << clear << progcfg->auto_lock_minutes; // 10/27/2026: DiskFileB wrote ints as spaces
      dfile << "AutoLockMinutes = " << sbuf.c_str() << "\n";
      dfile << "# Clear a value copied to the clipboard after this many seconds, 0 turns it off" << "\n";
      sbuf << clear << progcfg->clipboard_clear_seconds; // 10/27/2026: DiskFileB wrote ints as spaces
      dfile << "ClipboardClearSeconds = " << sbuf.c_str() << "\n";
      dfile << "# Log opens and changes to the per-user access log: 1 on, 0 off" << "\n";
      sbuf << clear << progcfg->access_log; // 10/27/2026: DiskFileB wrote ints as spaces
      dfile << "AccessLog = " << sbuf.c_str() << "\n";
      dfile << "# Access log file, empty for the default (.encrypted_password_database/logs/access.log)" << "\n";
      dfile << "AccessLogFile = " << progcfg->access_log_file.c_str() << "\n";
      dfile << "\n";
      dfile << "# Default applications" << "\n";
      dfile << "web_browser = " << progcfg->default_web_browser.c_str() << "\n";
      dfile << "mail_client = " << progcfg->default_mail_client.c_str() << "\n";
      dfile << "help_launch = " << progcfg->default_help_launch.c_str() << "\n";
      dfile << "file_manager = " << progcfg->default_file_manager.c_str() << "\n";
      dfile << "\n";
      dfile.df_Close();
    }

    // Initialize program configuration with default values.

    // ****************************************************************** //
    // Add default value not set by wxappfwProgramConfig constructor here    
    // ****************************************************************** //

  }
  else { 
    // *********************************************************** //
    // Add all startup config file entries here
    // *********************************************************** //
    // 11/24/2026: The folders can start with ~/, $HOME/ or ${HOME}/
    static gxString data_dir_buf, doc_dir_buf;
    char *s1 = CfgData->GetStrValue("DataDirectory");
    if(s1) {
      data_dir_buf = (const char *)EPDBExpandPath(wxString::FromUTF8(s1)).utf8_str();
      dataDir = (char *)data_dir_buf.c_str();
    }

    char *s2 = CfgData->GetStrValue("DocumentDirectory");
    if(s2) {
      doc_dir_buf = (const char *)EPDBExpandPath(wxString::FromUTF8(s2)).utf8_str();
      docDir = (char *)doc_dir_buf.c_str();
    }

    char *s3 = CfgData->GetStrValue("ViewToolBar");
    if(s3) reToolBar = s3; 

    // 10/25/2026: Security settings
    char *s_lock = CfgData->GetStrValue("AutoLockMinutes");
    if(s_lock) {
      progcfg->auto_lock_minutes = atoi(s_lock);
      if(progcfg->auto_lock_minutes < 0) progcfg->auto_lock_minutes = 0;
    }
    // 10/27/2026: Access log
    char *s_alog = CfgData->GetStrValue("AccessLog");
    if(s_alog) progcfg->access_log = (atoi(s_alog) != 0);
    char *s_alogf = CfgData->GetStrValue("AccessLogFile");
    if(s_alogf) progcfg->access_log_file = s_alogf;
    char *s_clip = CfgData->GetStrValue("ClipboardClearSeconds");
    if(s_clip) {
      progcfg->clipboard_clear_seconds = atoi(s_clip);
      if(progcfg->clipboard_clear_seconds < 0) progcfg->clipboard_clear_seconds = 0;
    }

    // 10/27/2026: Window sizes in DIPs
    char *s_mw = CfgData->GetStrValue("MainWindowWidthDIP");
    char *s_mh = CfgData->GetStrValue("MainWindowHeightDIP");
    if(s_mw && s_mh) {
      progcfg->main_width_dip = atoi(s_mw);
      progcfg->main_height_dip = atoi(s_mh);
      if(progcfg->main_width_dip < 400 || progcfg->main_height_dip < 300) progcfg->main_width_dip = progcfg->main_height_dip = 0;
    }
    char *s_dw = CfgData->GetStrValue("DetailsPaneWidthDIP");
    if(s_dw && atoi(s_dw) >= 150) progcfg->details_width_dip = atoi(s_dw);
    char *s_sd = CfgData->GetStrValue("ShowDetailsPane");
    if(s_sd) progcfg->show_details = (atoi(s_sd) != 0);

    char *s4 = CfgData->GetStrValue("EncryptionMode"); 
    if(s4) mode = s4; 

#ifdef __ENABLE_SMART_CARD__    
    char *s5 = CfgData->GetStrValue("SC_enginePath");
    if(s5) progcfg->SC_enginePath = s5;

    char *s6 = CfgData->GetStrValue("SC_modulePath");
    // 10/26/2026: Keep the default module if the saved one is gone, such
    // as an OpenSC path saved before ActivClient was installed and OpenSC
    // removed
    if(s6 && futils_exists(s6) && futils_isfile(s6)) progcfg->SC_modulePath = s6;

    char *s7 = CfgData->GetStrValue("SC_engine_ID");
    if(s7) progcfg->SC_engine_ID = s7; 

    char *s8 = CfgData->GetStrValue("SC_cert_id");
    if(s8) progcfg->SC_cert_id = s8;

    char *s_slot = CfgData->GetStrValue("SC_slot");
    if(s_slot) progcfg->SC_slot = s_slot;
    progcfg->SC_slot.TrimLeading(' '); progcfg->SC_slot.TrimTrailing(' ');
#endif // __ENABLE_SMART_CARD__
    
    char *s9 = CfgData->GetStrValue("web_browser");
    if(s9) progcfg->web_browser = s9;

    char *s10 =  CfgData->GetStrValue("mail_client");
    if(s10) progcfg->mail_client = s10;

    char *s11 = CfgData->GetStrValue("help_launch");
    if(s11) progcfg->help_launch = s11;

    char *s12 = CfgData->GetStrValue("file_manager");
    if(s12) progcfg->file_manager = s12;
    
    // Set the custom color table
    for(i = 0; i < 16; i++) {
      sbuf << clear << "custom_colors" << i << "_red";
      char *s_test1 = CfgData->GetStrValue(sbuf.c_str());
      custom_color_red = CfgData->GetIntValue(sbuf.c_str());

      sbuf << clear << "custom_colors" << i << "_green";
      char *s_test2 = CfgData->GetStrValue(sbuf.c_str());
      custom_color_green = CfgData->GetIntValue(sbuf.c_str());

      sbuf << clear << "custom_colors" << i << "_blue";
      char *s_test3 = CfgData->GetStrValue(sbuf.c_str());
      custom_color_blue = CfgData->GetIntValue(sbuf.c_str());

      if(s_test1 && s_test2 && s_test3) {
	progcfg->custom_colors[i].Set((const unsigned char)custom_color_red,
				      (const unsigned char)custom_color_green,
				      (const unsigned char)custom_color_blue);
      }
    }  
  }

  // Test and initialize all the configuration parameters
  if(dataDir) {
    if(::wxDirExists(dataDir)) {
      progcfg->dataDir = dataDir;
    }
    else {
      if(futils_mkdir(progcfg->dataDir.c_str()) == 0) {
	progcfg->dataDir = dataDir;
      }
    }
  }

  if(docDir) {
    if(::wxDirExists(docDir)) {
      progcfg->docDir = docDir;
    }
    else {
      if(futils_mkdir(progcfg->docDir.c_str()) == 0) {
	progcfg->docDir = docDir;
      }
    }
  }

  if(mode) {
    gxString mode_str = mode;
    if(mode_str.Atoi() > 0) {
      if(mode_str.Atoi() <= 3) {
	DBStringConfig::mode = mode_str.Atoi(); 
      }
    }
  }

  if(reToolBar != 0) {
    if(CaseICmp((const char*)reToolBar, "FALSE") == 0) {
      progcfg->ViewToolBar = 0;	
    }
    // Defaults to true if not set in config file
  }

  CfgData->UnLoad(); // Unload the Config file from memory
  delete CfgData;

  // Command line argument overrides. 12/18/2026: The document folder is
  // the first argument that is not an option and not a database file
  // (--fips, --no-fips and --help are read in WinApp::OnInit()); before,
  // argv[1] was used even for --fips. --open=file.ehd, --open file.ehd or
  // a file.ehd argument names a database that WinApp::OnInit() opens at
  // start (it reads them itself, as wxString, so any file name works);
  // they are skipped here.
  char *userdocdir = 0;
  for(int i = 1; i < argc; i++) {
    if(!argv[i] || argv[i][0] == '\0') continue;
    gxString a(argv[i]);
    if(a.Find("--open=") == 0) continue;
    if(a == "--open") {
      if(i + 1 < argc && argv[i+1] && !(argv[i+1][0] == '-' && argv[i+1][1] == '-')) i++;
      continue;
    }
    if(argv[i][0] == '-' && argv[i][1] == '-') continue;
    gxString lc(a); lc.ToLower();
    if(lc.length() > 4 && strcmp(lc.c_str() + lc.length() - 4, ".ehd") == 0) {
      continue;
    }
    if(!userdocdir) userdocdir = argv[i];
  }
  if(userdocdir) {
    {
      if(::wxDirExists(userdocdir)) {
	progcfg->docDir = userdocdir;
      }
      else {
	if(futils_mkdir(userdocdir) == 0) {
	  progcfg->docDir = userdocdir;
	}
      }
    }
  }

#ifdef __APP_DEBUG_VERSION__
  debug_log << "Working directory after config read = " << progcfg->workDir.c_str() << "\n" << flush;
  debug_log << "Home directory after config read = " << progcfg->homeDir.c_str() << "\n" << flush;
  debug_log << "Data directory after config read = " << progcfg->dataDir.c_str() << "\n" << flush;
  debug_log << "Doc directory after config read = " << progcfg->docDir.c_str() << "\n" << flush;
  debug_log << "Config file after config read = " << progcfg->cfgFile.c_str() << "\n" << flush;
  debug_log << "Log file after config read = " << progcfg->logFile.c_str() << "\n" << flush;
  debug_log << "History file after config read = " << progcfg->historyFile.c_str() << "\n" << flush;
#endif

#ifdef __APP_DEBUG_VERSION__
  if(debug_log.df_IsOpen()) {
    debug_log << "Exiting InitProgramConfig() function" << "\n" << flush;
  }
#endif
}

POD *OpenDatabase(CryptDBDocument *child_frame, 
		  gxString &fname, POD *pod, gxDatabaseConfig &db_config, 
		  gxString &data_ext, gxString &index_ext, int display_errors,
		  int set_admin_rights)
// Helper function used to open a POD database. Returns a null value if
// an the database cannot be opened.
{
  if(!child_frame) return 0;

  // Generate the new index and data file names
  // NOTE: The wxString::BeforeLast() function will return a null string
  // if the file name does not have a dot extension.
  gxString data_file = fname;
  gxString dbname = fname;
  gxString sbuf;
  
  child_frame->DBParms()->data_file = dbname;
  child_frame->DBParms()->index_file = dbname;

  // 10/25/2026: Replace only the extension of the file name
  child_frame->DBParms()->data_file = ReplaceFileExtension(fname, data_ext.c_str());
  child_frame->DBParms()->index_file = ReplaceFileExtension(fname, index_ext.c_str());

#if defined (__UNIX__)
  dbname.DeleteBeforeLastIncluding("/");
#else 
  dbname.DeleteBeforeLastIncluding("\\");
#endif
  dbname = ReplaceFileExtension(dbname, "");

  data_file = ReplaceFileExtension(fname, data_ext.c_str());
  gxString index_file = ReplaceFileExtension(fname, index_ext.c_str());
  int i;

  // Close the current database
  if(pod) {
    EPDBJournalUnregister(pod); delete pod;
    pod = 0;
  }
  
  // 10/31/2026: Writer lock, see epdb_journal.h. A database open for
  // writing in another program opens read-only here.
  gxString lock_err;
  int write_lock = futils_exists(data_file.c_str()) ? EPDBLockDatabase(data_file.c_str(), lock_err) : -2;
  if(write_lock == 1 && frame) {
    *(frame->statusWin) << "WARNING: " << lock_err.c_str() << ", it is opened read-only" << "\n";
  }

  // 10/31/2026: Finish a save or file replacement that a crash
  // interrupted, see epdb_journal.h. A database that needs it but cannot
  // be written opens read-only.
  {
    gxString rmsg;
    int rrv = EPDBRecoverDatabase(data_file.c_str(), rmsg);
    if(!rmsg.is_null() && frame) *(frame->statusWin) << (rrv == 0 ? "NOTE: " : "WARNING: ") << rmsg.c_str() << "\n";
    if(rrv < 0) {
      if(write_lock == 0) EPDBUnlockDatabase(data_file.c_str());
      if(display_errors) ProgramError->Message(rmsg.c_str());
      return 0;
    }
  }

  pod = new POD;
  if(!pod) {
    if(display_errors) {
      ProgramError->Message(gxDatabaseExceptionMessage(gxDBASE_MEM_ALLOC_ERROR));
    }
    return 0;
  }

  InfoHogKey<DBString> key_type;
  DBStringConfig::DBStringCaseCompare = 0; // Do not compare the case of DBString objects

  ::wxYield();

  FAU_t static_data_size = (FAU_t)(DB_CONFIG_STATIC_AREA_SIZE + DB_AUTH_STATIC_AREA_SIZE);

  // Create or open an existing database using a single index file.
  // 10/31/2026: Not for writing while another program writes it.
  gxDatabaseError err = (write_lock == 1) ? gxDBASE_FILE_NOT_WRITEABLE :
    pod->Open(data_file.c_str(), 
				  index_file.c_str(), key_type,
				  InfoHogNodeOrder, gxDBASE_READWRITE, 
				  InfoHogUseIndexFile, 
				  static_data_size,
				  InfoHogNumTrees,
			  child_frame->DBParms()->database_revision,
			  child_frame->DBParms()->database_revision);

  int opened_rw = (err == gxDBASE_NO_ERROR); // 10/31/2026
  if(err != gxDBASE_NO_ERROR) {

    ::wxYield();

    // Try to open the database with read-only access
    err = pod->Open(data_file.c_str(), index_file.c_str(), key_type,
		    InfoHogNodeOrder, gxDBASE_READONLY,
		    InfoHogUseIndexFile, 
		    static_data_size,
		    InfoHogNumTrees,
		    child_frame->DBParms()->database_revision,
		    child_frame->DBParms()->database_revision);

    if(err == gxDBASE_NO_ERROR) {
      child_frame->DBParms()->admin_rights = 0;
    }
  }

  if(err != gxDBASE_NO_ERROR) {
    EPDBJournalUnregister(pod); delete pod;
    pod = 0; // Signal that there are no database files open
    if(write_lock == 0) EPDBUnlockDatabase(data_file.c_str());
    if(display_errors) {
      ProgramError->Message(gxDatabaseExceptionMessage(err));
    }
    return 0;
  }

  // Rebuild the index file is neccessary
  if(pod->RebuildIndex()) {

    ::wxYield();

#ifdef __APP_DEBUG_VERSION__
    if(display_errors) {
      ProgramError->Message("Rebuilding the database index file\n");
    }
#endif
    if(!RebuildIndexFile(index_file, pod, display_errors)) {
      EPDBJournalUnregister(pod); delete pod;
      pod = 0; // Signal that there are no database files open
      if(write_lock == 0) EPDBUnlockDatabase(data_file.c_str());
      return 0;
    }
  }
  
  // 10/31/2026: Saves to a database opened for writing are journaled,
  // each with its own MAC update (GUIJournalReseal())
  if(opened_rw) {
    child_frame->DBParms()->pod = pod;
    EPDBJournalRegister(pod, data_file.c_str(), GUIJournalReseal, child_frame); // Holds the lock
  }
  if(write_lock == 0) EPDBUnlockDatabase(data_file.c_str());

  // 10/25/2026: Check the integrity of a v2 database before using it
  if(pod->Exists() && EPDBIsKeyset(child_frame->DBParms()->crypt_key)) {
    gxString v2_err;
    if(EPDBVerify(pod, child_frame->DBParms()->crypt_key, v2_err) != 0) {
      if(frame) {
	*(frame->statusWin) << "WARNING: Integrity check failed for " << data_file.c_str()
			    << ": " << v2_err.c_str() << "\n";
      }
      gxString mbuf;
      mbuf << clear << v2_err.c_str() << "\n\n"
	   << "The database may have been tampered with. Do not accept it unless you know "
	   << "why it changed, for example this program stopped while saving a change.\n\n"
	   << "Accept the current contents and re-seal the database?";
      int yn = wxMessageBox(mbuf.c_str(), "Database Integrity Warning",
			    wxYES_NO | wxNO_DEFAULT | wxCENTRE | wxICON_WARNING);
      if(yn != wxYES || child_frame->DBParms()->admin_rights == 0) {
	if(frame) *(frame->statusWin) << "The database was not opened" << "\n";
	EPDBJournalUnregister(pod); delete pod;
	return 0;
      }
      if(EPDBSeal(pod->OpenDataFile(), child_frame->DBParms()->crypt_key, v2_err) != 0) {
	ProgramError->Message(v2_err.c_str());
	EPDBJournalUnregister(pod); delete pod;
	return 0;
      }
      if(frame) {
	*(frame->statusWin) << "WARNING: The user accepted the current contents of " << data_file.c_str()
			    << " after an integrity warning and the database was re-sealed" << "\n";
      }
    }
  }

  // 10/25/2026: Note changes this program makes, so a v2 database is
  // re-sealed after them, see ResealDocument()
  pod->OpenDataFile()->SetWriteHook(DatabaseWriteHook, child_frame->DBParms());

  if(!pod->Exists()) { // A new file was created

    unsigned char *static_data = new unsigned char[static_data_size];
    AES_fillrand(static_data, static_data_size);
    err = pod->OpenDataFile()->Write(static_data, static_data_size, pod->OpenDataFile()->FileHeaderSize());
    if(err != gxDBASE_NO_ERROR) {
      EPDBJournalUnregister(pod); delete pod;
      delete static_data;
      pod = 0; // Signal that there are no database files open
      if(display_errors) {
	sbuf << clear << "Error initializing static data area" << "\n" << gxDatabaseExceptionMessage(err);
	ProgramError->Message(sbuf.c_str());
      }
      futils_remove(data_file.c_str());
      futils_remove(index_file.c_str());
      return 0;
    }
    delete static_data;

    // 10/25/2026: New databases use database format v2. The password or
    // key becomes the database keyset.
    MemoryBuffer keyset;
    gxString v2_err;
    if(EPDBInitV2(pod->OpenDataFile(), child_frame->DBParms()->crypt_key, keyset, v2_err) != 0) {
      EPDBJournalUnregister(pod); delete pod;
      pod = 0;
      if(display_errors) {
	sbuf << clear << "Error creating the database" << "\n" << v2_err.c_str();
	ProgramError->Message(sbuf.c_str());
      }
      futils_remove(data_file.c_str());
      futils_remove(index_file.c_str());
      return 0;
    }
    child_frame->DBParms()->crypt_key = keyset;
    DBStringConfig::crypt_key = keyset;
    progcfg->global_dbparms.crypt_key = keyset;
    keyset.Clear(1);
    
    gxDatabaseParms *dbparms = child_frame->DBParms();

    // Load the database name
    db_config.SetDatabaseName(dbname.c_str());
    db_config.SetPrintDocName(dbname.c_str());

    // Load the default grid labels
    for(i = 0; i < NumDataMembers; i++) {
      db_config.SetColName(i, dbparms->dbgrid_labels[i].c_str());
    }

    // Write the new config
    db_config.WriteConfig(pod->OpenDataFile());
    if(EPDBSeal(pod->OpenDataFile(), child_frame->DBParms()->crypt_key, v2_err) != 0 && display_errors) {
      sbuf << clear << "Error sealing the new database" << "\n" << v2_err.c_str();
      ProgramError->Message(sbuf.c_str());
    }
  }
  else { // Read and validate the database config values
    if(!db_config.ReadConfig(pod->OpenDataFile())) {
      // The read failed, so reset the config
      db_config.Clear();
      db_config.SetDatabaseName(dbname.c_str());
      db_config.SetPrintDocName(dbname.c_str());
    }
    else { // Validate the config values for this database
      if(!db_config.Validate()) {
	// The read passed but the config is not valid
	db_config.Clear();
	db_config.SetDatabaseName(dbname.c_str());
	db_config.SetPrintDocName(dbname.c_str());
      }
      else { // The config is good so load the values
	// NOTE: Override any default values here
	if(db_config.print_doc_name.is_null()) {
	  db_config.SetPrintDocName(dbname.c_str());
	}
      }
    }
  }

  return pod;
}

void wxStrStripChar(wxString &s, char c)
// Strip every occurrence of the specified character from a
// wxString object.
{
 int rv = s.Find(c);
 while(rv != -1) {
   s.Remove(rv, 1);
   rv = s.Find(c);
 }
}

int BuildVirtualDB(CryptDBDocument *child_frame)
{
  if(!dllist) return 0;
  EPDBUseDocument use_doc(child_frame); // 11/23/2026
  
  INFOHOGKEY key, compare_key;
  gxBtree *btx = child_frame->GetPOD()->Index();
  dllist->ClearList();
  
  // Ensure that the in memory buffers and the file data
  // stay in sync during multiple file access.
  btx->TestTree();

  // Walk through the tree starting at the first key
  int num_entries = 0;
  FAU object_id;
  if(btx->FindFirst(key, 0)) {
    ::wxYield();
    object_id = key.ObjectID();
    dllist->Add(object_id);
    num_entries++;
  }
  // 10/25/2026: Stop if the walk returns more keys than the index holds,
  // a damaged index file could return keys forever
  long max_entries = (long)btx->NumKeys() + 1024;
  while(btx->FindNext(key, compare_key, 0)) {
    ::wxYield();
    object_id = key.ObjectID();
    dllist->Add(object_id);
    num_entries++;
    if(num_entries > max_entries) {
      ProgramError->Message("The database index file is damaged, use File/Rebuild index");
      break;
    }
  }

  return num_entries;
}

int NumListEntries()
{
  if(!dllist) return 0;
  int num_entries = 0;
  dllistptr = dllist->GetHead();
  while(dllistptr) {
    num_entries++;
    dllistptr = dllistptr->next;
  }
  return num_entries;
}

void FixHomeDirID(gxString &dir)
{
#if defined (__WIN32__)
  if((dir[dir.length()-1] == '\\') || (dir[dir.length()-1] == '/')) {
    dir.DeleteAt((dir.length()-1), 1);
  }
  return;
#endif
  gxString sbuf;
  if(dir[dir.length()-1] == '/') {
    dir.DeleteAt((dir.length()-1), 1);
  }
  if(dir.Find("~/") != 1) {
    sbuf = (const char *)::wxGetHomeDir().c_str();
    sbuf += "/";
    dir.ReplaceString("~/", sbuf.c_str());
  }
}

int CheckEnvVar(const char *var_name, gxString &var_value)
{
  char *envbuf = 0;
  var_value.Clear();
  if((envbuf = getenv(var_name)) != 0) {
    var_value = getenv(var_name);
    return 1;
  }
  return 0;
}

void DatabaseWriteHook(void *data)
// 10/25/2026: Called by gxDatabase after each write to a data file
{
  if(data) ((gxDatabaseParms *)data)->v2_dirty = 1;
}

int IsPasswordField(int member)
// 10/25/2026: The Password and Previous Password columns
{
  return (member == 2) || (member == 3);
}

long PasswordFieldStyle(int member)
{
  return IsPasswordField(member) ? wxTE_PASSWORD : 0;
}


int LoadCustomColors(wxColourData *data)
{
  int i;
  for(i = 0; i < 16; i++) {
    data->SetCustomColour(i, progcfg->custom_colors[i]);
  }
  return 1;
}

int SaveCustomColors(wxColourData *retData)
{
  gxString sbuf;
  int i;

  gxConfig CfgData(progcfg->cfgFile.c_str());
  for(i = 0; i < 16; i++) {
    progcfg->custom_colors[i] = retData->GetCustomColour(i);
    sbuf << clear << "custom_colors" << i << "_red";
    CfgData.ChangeConfigValue(sbuf.c_str(),
			      (int)progcfg->custom_colors[i].Red());
    sbuf << clear << "custom_colors" << i << "_green";
    CfgData.ChangeConfigValue(sbuf.c_str(),
			      (int)progcfg->custom_colors[i].Green());
    sbuf << clear << "custom_colors" << i << "_blue";
    CfgData.ChangeConfigValue(sbuf.c_str(),
			      (int)progcfg->custom_colors[i].Blue());
  }
  return 1;
}
// --------------------------------------------------------------


unsigned BtreeSearch(gxBtree *btx, int item, POD *pod,
		     INFOHOG_t &ob, int find_all) 
{
  INFOHOGKEY key, compare_key;
  unsigned objects_found = 0;
  dllist->ClearList();
  
  // Walk through the tree starting at the first key
  if(btx->FindFirst(key)) {
    INFOHOG infohog(pod);
    if(!infohog.ReadObject(key.ObjectID())) {
      return objects_found;
    }
    BtreeKeySearch(key, item, pod, ob, objects_found, find_all);
    
    while(btx->FindNext(key, compare_key)) {
#ifdef __wxWINALL__
      ::wxYield();
#endif
      INFOHOG infohog(pod);
      if(!infohog.ReadObject(key.ObjectID())) {
	return objects_found;
      }
      BtreeKeySearch(key, item, pod, ob, objects_found, find_all);
    }
  }
  return objects_found;
}

void BtreeKeySearch(INFOHOGKEY &key, int item, POD *pod,
		    INFOHOG_t &ob, unsigned &objects_found, int find_all)
{
#ifdef __wxWINALL__
  ::wxYield();
#endif

  int offset;
  INFOHOG_t buf;
  FAU object_id;

  char dest1[DBStringLength];  
  char dest2[DBStringLength];  
  if(item == 0) {
    if(find_all == 0) { // Search for single match
      if(key.ObjectName() == ob) { 
	object_id = key.ObjectID();
	dllist->Add(object_id);
	objects_found++;
      }
    }
    else { // Search for all matches
      buf = key.ObjectName();
      char *s1 = buf.c_str(dest1);
      char *s2 = ob.c_str(dest2);
      offset = IFindMatch(s1, s2, 0);
      if(offset != -1) {
	object_id = key.ObjectID();
	dllist->Add(object_id);
	objects_found++;
      }
    }
  }
  else {
    INFOHOG infohog(pod);
    infohog.ReadObject((FAU_t)key.ObjectID());

    if(find_all == 0) { // Search for single match
      if(infohog.GetMemberLen(item) == sizeof(INFOHOG_t)) {
	buf = *((INFOHOG_t *)infohog.GetMember(item));
	gxString sbuf1 = buf.c_str(dest1);
	gxString sbuf2 = ob.c_str(dest2);
	if(sbuf1 == sbuf2) { 
	  object_id = key.ObjectID();
	  dllist->Add(object_id);
	  objects_found++;
	}
      }
    }
    else { // Search for all matches
#ifdef __wxWINALL__
      *(frame->statusWin) << "Searching for all strings..." << "\n";
#endif
      if(infohog.GetMemberLen(item) == sizeof(INFOHOG_t)) {
	buf = *((INFOHOG_t *)infohog.GetMember(item));
	char *s1 = buf.c_str(dest1);
	char *s2 = ob.c_str(dest2);

	// 10/25/2026: Do not write every value of the searched column, which
	// can be the password column, to the status window
	offset = IFindMatch(s1, s2, 0);
	if(offset != -1) {
	  object_id = key.ObjectID();
	  dllist->Add(object_id);
	  objects_found++;
	}
      }
      else {
#ifdef __wxWINALL__
	*(frame->statusWin) << "No object found..." << "\n";
#endif
      }
    }
  }
}

// --------------------------------------------------------------
// Application and framework include source code files 
// --------------------------------------------------------------
#include "epdb_text.cpp"
#include "epdb_print.cpp"
#include "epdb_widgets.cpp"
#include "record_form.cpp"
#include "a_panel.cpp"
#include "backup.cpp"
#include "compare.cpp"
#include "c_panel.cpp"
#include "export.cpp"
#include "d_panel.cpp"
#include "e_panel.cpp"
#include "f_panel.cpp"
#include "g_thread.cpp"
#include "htmprint.cpp"
#include "import.cpp"
#include "lprinter.cpp"
#include "lp_panel.cpp"
#include "mciplay.cpp"
#include "merge.cpp"
#include "m_doc.cpp"
#include "m_grid.cpp"
#include "m_tbar.cpp"
#include "pspage.cpp"
#include "psprint.cpp"
#include "p_config.cpp"
#include "rebuild.cpp"
#include "startdoc.cpp"
#include "stats.cpp"
#include "st_frame.cpp"
#include "st_panel.cpp"
#include "template.cpp"
#include "txtprint.cpp"
#include "winapp.cpp"
#include "new_panel.cpp"
#include "epdb_art.cpp"
#include "epdb_recent.cpp"
#include "epdb_cmdbuild.cpp"
#include "sc_picker.cpp"
#include "kms_gui.cpp" // 12/27/2026
#include "unlock_dlg.cpp"
#include "details_pane.cpp"
#include "misc_dlg.cpp"
#include "cmdbuild_dlg.cpp"
#include "add_user_panel.cpp"
#include "m_frame.cpp"
#include "epdb_gui_hooks.cpp" // 10/27/2026
// --------------------------------------------------------------

// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
