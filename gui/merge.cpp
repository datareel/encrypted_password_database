// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File
// Compiler Used: MSVC, GCC
// Produced By: DataReel Software Development Team
// File Creation Date: 09/20/1999
// Date Last Modified: 11/26/2026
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

Database merge functions
*/
// ----------------------------------------------------------- // 
#include "app_defs.h"

static int MergeReadSource(CryptDBDocument *child_frame, gxString &datafile, gxList<EPDBRecord> &recs)
// 11/26/2026: Opens the database to merge from with its own credential
// (the Unlock dialog: password, key file, RSA key or smart card, also a
// quantum-resistant user) and reads its records with its own key, so a
// v2 database, or a database with another password, can be merged. The
// key of the database merged into is set again before returning, also
// on an error. Returns 1 if the records were read.
{
  MemoryBuffer dest_key(child_frame->DBParms()->crypt_key);
  MemoryBuffer saved_global(progcfg->global_dbparms.crypt_key);
  MemoryBuffer src_key;
  int ok = 0;
  {
    UnlockDialog dlg(frame);
    dlg.SetTitle("Unlock the Database to Merge From");
    if(dlg.ShowPanel(datafile)) {
      src_key = progcfg->global_dbparms.crypt_key;
      ok = 1;
    }
  }
  // The dialog set the shared key to the other database's key
  DBStringConfig::crypt_key = dest_key;
  progcfg->global_dbparms.crypt_key = saved_global;
  saved_global.Clear(1);
  if(!ok) {
    dest_key.Clear(1);
    return 0;
  }
  if(datafile == child_frame->DBParms()->data_file) {
    src_key.Clear(1);
    dest_key.Clear(1);
    ProgramError->Message("Choose another database to merge from, not the one it is merged into");
    return 0;
  }
  gxDatabaseParms def_parms;
  gxString indexfile = ReplaceFileExtension(datafile, def_parms.index_file_extension.c_str());
  // 11/26/2026: Open it as a database is opened (OpenDatabase()), with its
  // index file, read only. The records are read in index order; without
  // the index the read crashed.
  POD newdb;
  InfoHogKey<DBString> key;
  FAU_t static_data_size = (FAU_t)(DB_CONFIG_STATIC_AREA_SIZE + DB_AUTH_STATIC_AREA_SIZE);
  gxDatabaseError err = gxDBASE_NO_ERROR;
  if(!futils_exists(indexfile.c_str())) err = gxDBASE_FILE_OPEN_ERROR;
  else err = newdb.Open(datafile.c_str(), indexfile.c_str(), key,
			InfoHogNodeOrder, gxDBASE_READONLY,
			InfoHogUseIndexFile, static_data_size, InfoHogNumTrees,
			child_frame->DBParms()->database_revision,
			child_frame->DBParms()->database_revision);
  gxString rerr;
  int rv = EPDB_REC_ERROR;
  if(err != gxDBASE_NO_ERROR) {
    rerr << clear << "Error opening the database to merge from: " << gxDatabaseExceptionMessage(err);
  }
  else if(newdb.RebuildIndex()) {
    rerr << clear << "The index file of the database to merge from needs to be rebuilt. "
	 << "Open that database once (File, Open), then merge again";
  }
  else if(EPDBIsKeyset(src_key) && EPDBVerify(&newdb, src_key, rerr) != 0) {
    rerr.InsertAt(0, "The integrity check failed, nothing was merged: ");
  }
  else {
    rv = EPDBReadAllRecords(&newdb, src_key, recs, rerr);
  }
  newdb.Close();
  src_key.Clear(1);
  DBStringConfig::crypt_key = dest_key;
  dest_key.Clear(1);
  if(rv != EPDB_REC_OK) {
    EPDBWipeRecords(recs);
    gxString mbuf;
    mbuf << clear << datafile.c_str() << "\n" << rerr.c_str() << "\nExiting the merge operation";
    ProgramError->Message(mbuf.c_str());
    return 0;
  }
  return 1;
}

void Merge(wxWindow *parent)
// 11/26/2026: Reads the other database with its own key (MergeReadSource),
// then adds or updates each record in this database with this database's
// key. Works for v1 and v2 databases in any mix.
{
  CryptDBDocument *child_frame = frame->ActiveChild();
  EPDBUseDocument use_doc(child_frame); // 11/23/2026: This database's key until done
  if(!child_frame) {
    ProgramError->Message("No database is currently open\n");
    return;
  }

  // wxWindows single choice index box setup
  int ch = -1;
  const int CHArray = 4; 

  const wxString ch_array[CHArray] = {
    "Update this entry",
    "Skip this entry",
    "Update all entries without prompting",
    "Quit this merge"
  };

  enum ICHOICES {
    UPDATE_ENTRY,
    UPDATE_SKIP,
    UPDATE_ALL,
    QUIT_THIS
  };
  
  *(frame->statusWin) << "\n";
  *(frame->statusWin) << "Merging the contents of another database..." << "\n";

  gxString datafile;
  gxList<EPDBRecord> recs;
  if(!MergeReadSource(child_frame, datafile, recs)) {
    *(frame->statusWin) << "Merge canceled." << "\n";
    return;
  }

  int num_object_lines = 0;
  for(gxListNode<EPDBRecord> *np = recs.GetHead(); np; np = np->next) num_object_lines++;
  if(num_object_lines <= 0) {
    ProgramError->Message("Merge file does not contain any entries!\n \
Exiting the merge operation");
    return;
  }

  *(frame->statusWin) << "Merging " << datafile.c_str() << "..." << "\n";

  frame->spanel->ResetPanel();
  frame->spanel->Show(TRUE);
  const int display_count = 10;
  int count = 0;
  int total_count = 0;
  int imports = 0;
  int updates = 0;
  int updateall = 0;
  int grid_position;
  wxString sbuf;

  frame->spanel->status_gauge->SetRange(num_object_lines);

  gxString gbuf;
  if(num_object_lines == 1) {
    gbuf << clear << "Merging " << num_object_lines << " object...";
  }
  else {
    gbuf << clear << "Merging " << num_object_lines << " objects...";
  }
  frame->spanel->WriteMessage(gbuf.c_str());

  child_frame->GetGrid()->BeginBatch();
  {
  GUIUndoGroupGuard undo_group(child_frame, "Merge"); // 10/27/2026: One undo step
  for(gxListNode<EPDBRecord> *rp = recs.GetHead(); rp; rp = rp->next) {
    if(count >= display_count) {
      if(imports > 0) {
	sbuf.Printf("Merged %d objects", imports);
	frame->spanel->WriteMessage(sbuf.c_str());
      }
      if(updates > 0) {
	sbuf.Printf("Updated %d objects", updates);
	frame->spanel->WriteMessage(sbuf.c_str());
      }
      count = 0;
    }
    ::wxYield(); // Allow the GUI to update the display
    if(frame->spanel->cancel_event) {
      int yn = wxMessageBox("Are you sure you want to cancel this operation\n",
			    "Program Message",
			    wxYES_NO | wxCENTRE | wxICON_QUESTION, parent);
      if(yn == wxYES) {
	frame->spanel->Close();
	*(frame->statusWin) << "Merge operation canceled" << "\n"; 
	break;
      }
      else {
	frame->spanel->cancel_event = 0;
      }
    }

    // The record encrypted with this database's key (EPDBUseDocument)
    INFOHOG infohog(child_frame->GetPOD());
    INFOHOG infohog_a(child_frame->GetPOD());
    INFOHOG_t ob(rp->data.value[0].c_str());
    infohog.SetMember(&ob, sizeof(ob), 0);
    for(int i = 1; i < NumDataMembers; i++) {
      if(!rp->data.value[i].is_null()) {
	ob = rp->data.value[i].c_str();
	infohog.SetMember(&ob, sizeof(ob), i);
      }
    }
    infohog_a.SetMember(infohog.GetMember(0), infohog.GetMemberLen(0), 0);

    GUIUndoMark undo_mark;
    gxString undo_name = GUIObjectName(infohog);
    GUIUndoBefore(child_frame, undo_name, undo_mark);
    if(!infohog_a.FindObject()) { // This object does not exist
      *(frame->statusWin) << "Merging object: " << rp->data.value[0].c_str() << "\n";
      if(!infohog.WriteObject(0)) {
	*(frame->statusWin) << "Could not add:" << rp->data.value[0].c_str()
			    << " to the database" << "\n";
	EchoDBError(child_frame->GetPOD(), frame->statusWin);
	*(frame->statusWin) << "Exiting the merge operation" << "\n";
	break;
      }
      GUIUndoAfter(undo_mark, undo_name, 0);
      child_frame->GridFrame()->InsertCell(infohog);
      imports++;
      count++;
      total_count++;
      frame->spanel->status_gauge->SetValue(total_count);
      continue;
    }

    // An entry for this object already exists
    if(updateall == 0) {
      sbuf = wxString::FromUTF8(rp->data.value[0].c_str());
      sbuf += " entry already exists.\nSelect your choice and click on OK";
      ch = wxGetSingleChoiceIndex(sbuf, "Merging objects", CHArray, ch_array, parent);
    }
    if(updateall == 1) ch = UPDATE_ALL;
    if(ch == QUIT_THIS || ch < 0) {
      *(frame->statusWin) << "Merge canceled." << "\n";
      break;
    }
    if(ch == UPDATE_SKIP) {
      *(frame->statusWin) << "Skipping update for object: " << rp->data.value[0].c_str() << "\n";
      total_count++;
      frame->spanel->status_gauge->SetValue(total_count);
      continue;
    }
    if(ch == UPDATE_ALL) updateall = 1;
    updates++;
    count++;
    total_count++;
    frame->spanel->status_gauge->SetValue(total_count);
    if(!infohog_a.ReadObject()) {
      *(frame->statusWin) << "Error reading object!" << "\n";
      *(frame->statusWin) << rp->data.value[0].c_str() << " was not updated" << "\n";
      continue;
    }
    *(frame->statusWin) << "Updating object: " << rp->data.value[0].c_str() << "\n";
    if(infohog == infohog_a) continue; // Object has not changed
    infohog_a.ChangeObject(infohog);
    GUIUndoAfter(undo_mark, undo_name, 0);
    grid_position = child_frame->GridFrame()->FindGridInsertPosition(infohog);
    child_frame->GridFrame()->LoadCell(infohog, grid_position);
  }
  }
  EPDBWipeRecords(recs);

  child_frame->GetGrid()->EndBatch();
  child_frame->GridFrame()->RefreshGrid();
  
  // Set the progress meter
  frame->spanel->status_gauge->SetValue(total_count);

  // Flush the POD database following a database merge
  child_frame->GetPOD()->Flush(); 

  *(frame->statusWin) << "Merged " << imports << " objects." << "\n";
  GUILog(child_frame, "merge", gxString(), 1, 0);
  if(updates) {
    *(frame->statusWin) << "Updated " << updates << " objects." << "\n";
  }

  wxSleep(1); // Allow the user to view the results
  frame->spanel->WriteMessage("Merge complete");
  frame->spanel->WriteMessage("Closing event monitor...");

#ifndef __APP_DEBUG_VERSION__ // Debug apps will not close the status window
  frame->spanel->Close();
#endif
}
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //

