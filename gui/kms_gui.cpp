// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Source Code File Name: kms_gui.cpp
// Compiler Used: MSVC, GCC
// Produced By: DataReel Software Development Team
// File Creation Date: 12/27/2026
// Date Last Modified: 12/27/2026
// Copyright (c) 2001-2026 DataReel Software Development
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

12/27/2026: KMS (drkms key server) blocks in the GUI, see kms_gui.h.
*/
// ----------------------------------------------------------- //
#include "app_defs.h"
#include <thread>
#include <mutex>
#include <memory>
#include <atomic>
#include <wx/progdlg.h>

// One key server call at a time. Never freed: a call the user stopped
// waiting for may still hold it while the program exits.
static std::mutex *epdb_kms_call_lock = new std::mutex;

struct EPDBKmsJob
// Everything the worker thread uses is in the job, shared with the GUI
// thread, so a call the user stopped waiting for touches nothing else.
{
  EPDBKmsJob() : open(1), rv(FC_KMS_USAGE), done(0) { }
  ~EPDBKmsJob() { in_keyset.Clear(1); keyset.Clear(1); }

  int open;               // 1: EPDBKmsOpen(), 0: EPDBKmsWrapBlock()
  std::string path;       // open: the database file, read only
  FCKmsConfig c;
  std::string kek;
  MemoryBuffer in_keyset; // wrap: the open database's keyset

  int rv;
  MemoryBuffer keyset;    // open: the database keyset
  gxString used_slot;
  gxString err;
  std::string notes;
  StaticDataBlock block;  // wrap: the new KMS block
  std::atomic<int> done;
};

static void EPDBKmsJobRun(std::shared_ptr<EPDBKmsJob> job)
{
  std::lock_guard<std::mutex> lock(*epdb_kms_call_lock);
  if(job->open) {
    gxDatabase f;
    if(f.Open(job->path.c_str(), gxDBASE_READONLY) != gxDBASE_NO_ERROR) {
      job->err << clear << "Cannot open " << job->path.c_str();
      job->rv = FC_KMS_USAGE;
    }
    else {
      job->rv = EPDBKmsOpen(&f, job->c, job->kek.c_str(), job->keyset, job->used_slot, job->err, job->notes);
      f.Close();
    }
  }
  else {
    job->rv = EPDBKmsWrapBlock(job->in_keyset, job->c, job->kek.c_str(), job->block, job->err, job->notes);
  }
  job->done = 1;
}

static int EPDBKmsJobWait(wxWindow *parent, std::shared_ptr<EPDBKmsJob> job, const wxString &what, int calls)
// Runs the job on a worker thread. A quick answer shows no window; a slow
// one shows a progress window with Cancel. Returns the job's result, or
// -1 if the user cancelled.
{
  std::thread worker(EPDBKmsJobRun, job);
  wxBusyCursor busy;
  for(int i = 0; i < 6 && !job->done; i++) wxMilliSleep(50);
  if(!job->done) {
    int nodes = job->c.nodes.empty() ? 1 : (int)job->c.nodes.size();
    if(calls < 1) calls = 1;
    wxString msg = what;
    msg << "\n\nEach key server node is given up to " << job->c.timeout << " seconds (the timeout in "
	<< wxFileName(wxString::FromUTF8(job->c.file.c_str())).GetFullName() << "),\nat most about "
	<< (job->c.timeout * nodes * calls) << " seconds in all.";
    wxProgressDialog dlg("Key Server", msg, 100, parent, wxPD_APP_MODAL | wxPD_CAN_ABORT | wxPD_ELAPSED_TIME);
    while(!job->done) {
      if(!dlg.Pulse()) {
	// The call finishes on its own; its result is wiped with the job
	worker.detach();
	return -1;
      }
      wxMilliSleep(50);
    }
  }
  worker.join();
  return job->rv;
}

static void EPDBKmsShowNotes(const std::string &notes)
{
  if(notes.empty() || !frame || !frame->statusWin) return;
  *(frame->statusWin) << wxString::FromUTF8(notes.c_str());
  if(notes[notes.size() - 1] != '\n') *(frame->statusWin) << "\n";
}

wxString EPDBGuiKmsDefaultConfig()
{
  return wxString::FromUTF8(FC_kms_default_config().c_str());
}

int EPDBGuiKmsLoadConfig(const wxString &file, FCKmsConfig &c, wxString &err)
{
  std::string e;
  wxString f = EPDBExpandPath(file);
  f.Trim().Trim(false);
#if defined (__WIN32__)
  // 12/27/2026: fcrypt opens files with the ANSI code page on Windows
  wxCharBuffer fb = f.mb_str(wxConvLibc);
#else
  wxCharBuffer fb = f.utf8_str();
#endif
  if(FC_kms_load_config(f.IsEmpty() ? "" : (const char *)fb, c, e) != FC_KMS_OK ||
     FC_kms_check_mode(c, e) != FC_KMS_OK) {
    err = "The key server settings cannot be used. Check the client config (client.conf):\n" + wxString::FromUTF8(e.c_str()); // 12/28/2026: plain words
    return -1;
  }
  return 0;
}

wxString EPDBGuiKmsBlockDetail(const StaticDataBlock &block)
{
  FCKmsBlobInfo bi;
  if(EPDBKmsBlockInfo(block, bi) != 0) return " (damaged KMS block)";
  wxString s;
  s << " (KEK " << wxString::FromUTF8(bi.kek.c_str()) << " version " << bi.kek_version
    << ", cluster " << wxString::FromUTF8(bi.cluster_id.c_str()) << ")";
  return s;
}

int EPDBGuiListKmsBlocks(const wxString &db_path, std::vector<EPDBKmsBlockEntry> &blocks, wxString &err)
{
  blocks.clear();
  gxDatabase f;
  if(db_path.IsEmpty() || f.Open(db_path.utf8_str(), gxDBASE_READONLY) != gxDBASE_NO_ERROR) {
    err = "Cannot open the database file";
    return -1;
  }
  DatabaseUserAuth db_auth;
  db_auth.f = &f;
  if(db_auth.LoadStaticDataBlocks() != 0) {
    err = wxString::FromUTF8(db_auth.err.c_str());
    f.Close();
    return -1;
  }
  for(gxListNode<StaticDataBlock> *p = db_auth.static_block_list.GetHead(); p; p = p->next) {
    std::string k;
    if(!EPDBBlockIsKMS(p->data.block_header.block_type) ||
       !FC_kms_kek_from_slot_name(p->data.username.c_str(), k)) continue;
    EPDBKmsBlockEntry e;
    e.kek = k;
    e.label = std::string(p->data.username.c_str()) + std::string(EPDBGuiKmsBlockDetail(p->data).utf8_str());
    blocks.push_back(e);
  }
  f.Close();
  return 0;
}

int EPDBGuiKmsOpen(wxWindow *parent, const wxString &db_path, const FCKmsConfig &c, const std::string &kek,
		   MemoryBuffer &keyset, gxString &used_slot, gxString &err, std::string &notes)
{
  keyset.Clear(1);
  std::shared_ptr<EPDBKmsJob> job = std::make_shared<EPDBKmsJob>();
  job->open = 1;
  job->path = (const char *)db_path.utf8_str();
  job->c = c;
  job->kek = kek;
  int calls = 1;
  if(kek.empty()) {
    std::vector<EPDBKmsBlockEntry> blocks;
    wxString lerr;
    if(EPDBGuiListKmsBlocks(db_path, blocks, lerr) == 0 && !blocks.empty()) calls = (int)blocks.size();
  }
  wxString what = "Asking the key server to open the database";
  if(!kek.empty()) what << " (kms:" << wxString::FromUTF8(kek.c_str()) << ")";
  int rv = EPDBKmsJobWait(parent, job, what, calls);
  if(rv == -1) {
    err << clear << "Cancelled, the key server's answer is not used";
    return -1;
  }
  notes = job->notes;
  EPDBKmsShowNotes(notes);
  err = job->err;
  used_slot = job->used_slot;
  if(rv == FC_KMS_OK) keyset = job->keyset;
  return rv;
}

int EPDBGuiKmsWrap(wxWindow *parent, const FCKmsConfig &c, const std::string &kek, const MemoryBuffer &keyset,
		   StaticDataBlock &block, gxString &err, std::string &notes)
{
  std::shared_ptr<EPDBKmsJob> job = std::make_shared<EPDBKmsJob>();
  job->open = 0;
  job->c = c;
  job->kek = kek;
  job->in_keyset = keyset;
  wxString what = "Asking the key server to wrap the database key for kms:" + wxString::FromUTF8(kek.c_str());
  int rv = EPDBKmsJobWait(parent, job, what, 1);
  if(rv == -1) {
    err << clear << "Cancelled, the database was not changed";
    return -1;
  }
  notes = job->notes;
  EPDBKmsShowNotes(notes);
  err = job->err;
  if(rv == FC_KMS_OK) block = job->block;
  return rv;
}

wxString EPDBGuiKmsErrorText(int rv, const gxString &err, int opening)
{
  // 12/28/2026: plain words first; the code (the same as epdb_auth_tool's
  // exit code) is only a detail at the end, for support
  wxString s;
  int code = 1;
  switch(rv) {
    case -1:
      s = opening ? "Cancelled. The key server's answer, if one comes, is not used." :
	"Cancelled. The database was not changed.";
      return s;
    case FC_KMS_NO_NODE:
      code = 8;
      s = "No key server could be reached. Check the client config (client.conf) and the network.";
      if(opening) s << " You can open the database with its password or key file instead.";
      else s << " The database was not changed.";
      break;
    case FC_KMS_REFUSED:
      code = 2;
      if(opening) s = "The key server did not open the database. It refused this computer, or the key it "
		    "gave does not open this database. Ask the key server administrator to check that this "
		    "computer may use the KMS block. A key server refusal is not counted as a failed open.";
      else s = "The key server refused to wrap the database key. Ask the key server administrator to check "
	     "that this computer may use the KEK. The database was not changed.";
      break;
    case EPDB_KMS_NOT_FOUND:
      code = 3;
      if(opening) s = "The database has no KMS block for this key server. Choose another KMS block, or open "
		    "the database with its password or key file.";
      else s = "The database already has this KMS block. Remove it first.";
      break;
    default:
      s = "The key server settings, the KEK name or the KMS block cannot be used. Check the client config "
	"(client.conf) and the KEK name.";
      break;
  }
  if(!err.is_null()) s << "\n\n" << wxString::FromUTF8(err.c_str());
  s << "\n\n(Error code " << code << ")";
  return s;
}
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
