// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Header File Name: kms_gui.h
// Compiler Used: MSVC, GCC
// Produced By: DataReel Software Development Team
// File Creation Date: 12/27/2026
// Date Last Modified: 12/27/2026
// Copyright (c) 2001-2026 DataReel Software Development
// ----------------------------------------------------------- //
// ---------- Include File Description and Details  ---------- //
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

12/27/2026: KMS (drkms key server) blocks in the GUI, see db_kms.h.
The key server call runs on a worker thread while a progress window
keeps the GUI drawing. Each node is given the timeout of client.conf
(default 10 seconds), and Cancel stops waiting at once: the call then
finishes on its own and its result is wiped. Only one key server call
runs at a time. The error texts use the exit code meanings of
epdb_auth_tool (8: no node could answer, 2: refused, 3: no KMS block,
1: settings).
*/
// ----------------------------------------------------------- //
#ifndef __KMS_GUI_HPP__
#define __KMS_GUI_HPP__

#include "db_kms.h"
#include <vector>
#include <string>

// What the KMS blocks of a database are, read without a key server call
struct EPDBKmsBlockEntry {
  std::string kek;
  std::string label; // kms:<kek> (KEK version n, cluster c)
};

// Lists the KMS blocks of a database file. Returns 0 if the file could be
// read (the list may be empty), -1 with ERR set otherwise.
int EPDBGuiListKmsBlocks(const wxString &db_path, std::vector<EPDBKmsBlockEntry> &blocks, wxString &err);

// The KMS block label for lists: " (KEK x version n, cluster c)"
wxString EPDBGuiKmsBlockDetail(const StaticDataBlock &block);

// Loads client.conf (empty for the default). Returns 0, or -1 with ERR.
int EPDBGuiKmsLoadConfig(const wxString &file, FCKmsConfig &c, wxString &err);

// The default client.conf path
wxString EPDBGuiKmsDefaultConfig();

// Opens the database file through its KMS blocks (kek empty: each block
// in turn). Returns FC_KMS_OK, FC_KMS_USAGE, FC_KMS_REFUSED,
// EPDB_KMS_NOT_FOUND or FC_KMS_NO_NODE, or -1 when the user cancelled.
int EPDBGuiKmsOpen(wxWindow *parent, const wxString &db_path, const FCKmsConfig &c, const std::string &kek,
		   MemoryBuffer &keyset, gxString &used_slot, gxString &err, std::string &notes);

// The key server wraps the master key of KEYSET for kms:<kek>; no file is
// touched. Same results as EPDBGuiKmsOpen().
int EPDBGuiKmsWrap(wxWindow *parent, const FCKmsConfig &c, const std::string &kek, const MemoryBuffer &keyset,
		   StaticDataBlock &block, gxString &err, std::string &notes);

// The plain words for a result; the epdb_auth_tool exit code only as a detail at the end
wxString EPDBGuiKmsErrorText(int rv, const gxString &err, int opening);

#endif // __KMS_GUI_HPP__
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
