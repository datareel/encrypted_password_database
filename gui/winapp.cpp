// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File
// Compiler Used: MSVC, GCC
// Produced By: DataReel Software Development Team
// File Creation Date: 09/20/1999
// Date Last Modified: 12/18/2026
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

wxWindow 2.X/3.X application class.
*/
// ----------------------------------------------------------- // 
#include "app_defs.h"
#include "fcfips.h" // 11/18/2026
#ifdef __WXGTK__
extern "C" void g_set_prgname(const char *prgname); // GLib, linked with GTK
extern "C" void gdk_set_program_class(const char *program_class); // GDK
#endif

bool WinApp::OnInit(void)
{
  SecureProcessSetup(); // 10/25/2026: Private files, no core dumps
  EPDBSetUTF8Locale();  // 10/27/2026: wxString char* conversions are UTF-8

  // 12/18/2026: GUI command line options, in any order:
  //   --fips, --no-fips       FIPS mode (read below, before FC_crypto_init())
  //   --open=file.ehd, --open file.ehd, or file.ehd
  //                           open this database at start: the Unlock
  //                           Database dialog asks for the password, key
  //                           file, RSA key or smart card, as File, Open
  //                           does. No password or PIN is taken from the
  //                           command line.
  //   --help                  the options
  //   folder                  the document folder (as before)
  wxString open_file, open_err;
  for(int i = 1; i < argc; i++) {
    wxString a = argv[i], rest;
    if(a == "--help" || a == "-h" || a == "/?") {
      wxString h;
      h << "Encrypted Password Database GUI options (in any order):\n\n"
	<< "  --open=file.ehd   Open this database at start (also --open file.ehd, or file.ehd);\n"
	<< "                    the Unlock Database dialog asks for the password, key file,\n"
	<< "                    RSA key or smart card\n"
	<< "  --fips            FIPS 140-3 mode (opt-in; also EPDB_FIPS=1 or FCRYPT_FIPS=1)\n"
	<< "  --no-fips         Do not use FIPS mode (overrides EPDB_FIPS=1 and FCRYPT_FIPS=1)\n"
	<< "  --help            This list\n"
	<< "  folder            The document folder\n\n"
	<< "Help, About shows the FIPS mode and the provider in use. For scripts use epdb_auth_tool.";
#if defined (__WXMSW__)
      wxMessageBox(h, "Encrypted Password Database", wxOK | wxICON_INFORMATION);
#else
      printf("%s\n", (const char *)h.utf8_str());
#endif
      return false;
    }
    if(a.StartsWith("--open=", &rest)) {
      open_file = rest;
      if(open_file.IsEmpty()) open_err = "--open= needs a database file name (file.ehd)";
    }
    else if(a == "--open") {
      if(i + 1 < argc && !wxString(argv[i+1]).StartsWith("--")) open_file = argv[++i];
      else open_err = "--open needs a database file name (--open=file.ehd)";
    }
    else if(!a.StartsWith("--") && a.Lower().EndsWith(".ehd") && open_file.IsEmpty()) {
      open_file = a;
    }
  }
  if(open_err.IsEmpty() && !open_file.IsEmpty()) {
    // ~/, $HOME/ and ${HOME}/ as in the Unlock dialog, and a relative name
    // from the folder the program was started in
    wxFileName fn(EPDBExpandPath(open_file));
    fn.MakeAbsolute();
    open_file = fn.GetFullPath();
    if(!open_file.Lower().EndsWith(".ehd")) {
      open_err = "This is not an Encrypted Password Database file (.ehd):\n" + open_file;
    }
    else if(!wxFileExists(open_file)) {
      open_err = "The database file does not exist:\n" + open_file;
    }
  }

#ifdef __WXGTK__
  // 10/27/2026: A fixed Wayland app_id and X11 WM_CLASS, whatever the
  // binary is called, so the desktop finds encrypted_password_database.desktop
  // and its icon (StartupWMClass in the .desktop file)
  g_set_prgname("encrypted_password_database");
  gdk_set_program_class("encrypted_password_database");
  SetClassName("encrypted_password_database");
  SetAppName("encrypted_password_database");
#endif

  // 11/18/2026: FIPS 140-3 mode and the OpenSSL library context, as fcrypt
  // and epdb_auth_tool: FIPS mode with EPDB_FIPS=1 (or FCRYPT_FIPS=1),
  // EPDB_FIPS=0 turns it off. A build that needs OpenSSL 3.5 also refuses
  // an older OpenSSL library here. 12/18/2026: FIPS mode is opt-in: a host
  // in FIPS mode (the Windows FIPS policy, Linux fips_enabled) does not
  // turn it on, so the program starts out of the box; only the RHEL 8
  // system OpenSSL 1.1.1k build follows the host.
  {
    const char *e = getenv("EPDB_FIPS");
    int req = FC_FIPS_AUTO;
    if(e && strcmp(e, "1") == 0) req = FC_FIPS_ON;
    else if(e && strcmp(e, "0") == 0) req = FC_FIPS_OFF;
    // 12/18/2026: --fips and --no-fips on the command line, in any
    // position, override EPDB_FIPS and FCRYPT_FIPS (the last one wins).
    // InitProgramConfig() skips them when it looks for a document folder.
    for(int i = 1; i < argc; i++) {
      wxString a = argv[i];
      if(a == "--fips") req = FC_FIPS_ON;
      else if(a == "--no-fips") req = FC_FIPS_OFF;
    }
    gxString fips_err;
    if(!FC_crypto_init(req, fips_err)) {
      wxMessageBox(wxString::FromUTF8(fips_err.c_str()), "Encrypted Password Database", wxOK | wxICON_ERROR);
      return false;
    }
  }

#ifdef __APP_DEBUG_VERSION__
  gxString work_dir = (const char *)wxGetCwd();
  gxString debug_file_name;

#if defined (__WIN32__)
  gxString user_profile;
  CheckEnvVar("USERPROFILE", user_profile);
  gxString debugdir = user_profile;
  debugdir << "\\.encrypted_password_database\\logs";
  if(!::wxDirExists(debugdir.c_str())) {
   futils_mkdir(debugdir.c_str());
  }
  if(!::wxDirExists(debugdir.c_str())) {
    // Error making the log dir
    debug_file_name << clear << work_dir << "\\debug.log";
  }
  else {
    debug_file_name << clear << debugdir << "\\debug.log";
  }
#else // If not WIN32 assume a UNIX path
  gxString debugdir = (const char *)wxGetHomeDir().c_str();
  debugdir << "/.encrypted_password_database/logs";
  debug_file_name << clear << debugdir << "/debug.log";
  if(!::wxDirExists(debugdir.c_str())) {
   futils_mkdir(debugdir.c_str());
  }
#endif
  debug_log.df_Create(debug_file_name.c_str());
  debug_log << "Debug log file = " << debug_file_name.c_str() << flush;
  debug_log << "InitProgramConfig() call" << "\n" << flush;
#endif

  // Set all the program parameters base on the config file values
  InitProgramConfig(argc, argv);
  // NOTE: Cannot access progcfg-> members until the InitProgramConfig()
  // call has returned.

 
#ifdef __APP_DEBUG_VERSION__
  progcfg->debug_file_name = debug_file_name;
  debug_log << "Constructing main frame" << "\n" << flush;
#endif

  frame = new MainFrame((wxFrame *)NULL, MAIN_FRAME_ID, 
			progcfg->ProgramName.c_str(),
			wxDefaultPosition, wxDefaultSize,
			wxDEFAULT_FRAME_STYLE | wxHSCROLL | wxVSCROLL);

  // 10/27/2026: The saved size in DIPs, or a share of the screen the
  // window is on, never larger than the screen work area
  int disp = wxDisplay::GetFromWindow(frame);
  wxRect area = wxDisplay(disp == wxNOT_FOUND ? 0 : (unsigned)disp).GetClientArea();
  wxSize want;
  if(progcfg->main_width_dip > 0 && progcfg->main_height_dip > 0) {
    want = frame->FromDIP(wxSize(progcfg->main_width_dip, progcfg->main_height_dip));
  }
  else {
    want = wxSize(area.width * 4 / 5, area.height * 4 / 5);
  }
  want.x = wxMin(want.x, area.width);
  want.y = wxMin(want.y, area.height);
  wxSize min_size = frame->FromDIP(wxSize(640, 420));
  frame->SetMinSize(wxSize(wxMin(min_size.x, area.width), wxMin(min_size.y, area.height))); // 10/27/2026: Never larger than the screen
  frame->SetSize(want);
  frame->Centre(wxBOTH);
  EPDBFitOnScreen(frame, 1); // 10/27/2026
  // 10/27/2026: A dialog taller or wider than the screen is made to
  // scroll, its buttons stay visible
  wxDialog::EnableLayoutAdaptation(true);
  frame->Show(TRUE);
  SetTopWindow(frame);

  // 12/18/2026: --open: after the main window is up, the Unlock Database
  // dialog for that file. A bad name is an error box, and the program
  // stays open with no database.
  if(!open_err.IsEmpty()) {
    frame->CallAfter([open_err]() {
      wxMessageBox(open_err, "Encrypted Password Database", wxOK | wxICON_ERROR, frame);
    });
  }
  else if(!open_file.IsEmpty()) {
    frame->CallAfter([open_file]() { frame->OpenDatabaseFile(open_file); });
  }

#ifdef __APP_DEBUG_VERSION__
    debug_log << "Returning from WinApp::OnInit() call" << "\n" << flush;
#endif

  return TRUE;
}
int WinApp::FilterEvent(wxEvent& event)
{
  wxEventType t = event.GetEventType();
  if(frame && ((t == wxEVT_KEY_DOWN) || (t == wxEVT_LEFT_DOWN) || (t == wxEVT_RIGHT_DOWN) ||
	       (t == wxEVT_MIDDLE_DOWN) || (t == wxEVT_MOUSEWHEEL) || (t == wxEVT_MOTION))) {
    frame->NoteUserActivity();
  }
  return -1; // Process the event normally
}

// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
