// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Source File
// Compiler Used: MSVC, GCC
// Produced By: DataReel Software Development Team
// File Creation Date: 12/27/2026
// Date Last Modified: 12/27/2026
// Copyright (c) 2001-2026 DataReel Software Development
// ----------------------------------------------------------- //
// ---------- Program Description and Details  ---------- //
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

KMS (drkms key server) blocks of v2 databases, see db_kms.h
*/
// ----------------------------------------------------------- //
#include "gxdlcode.h"

#include "m_globals.h"
#include "db_kms.h"
#include "fcfile.h"

#include <openssl/crypto.h>
#include <string.h>

int EPDBKmsBlockInfo(const StaticDataBlock &block, FCKmsBlobInfo &info)
{
  const unsigned char *blob = 0;
  unsigned len = 0;
  gxString err;
  if(EPDBKmsBlockBlob(block, blob, len, err) != 0) return -1;
  return FC_kms_blob_info(blob, len, info) == FC_KMS_OK ? 0 : -1;
}

static int epdb_kms_wrap(const FCKmsConfig &c, const char *kek, const unsigned char db_id[EPDB_V2_ID_LEN],
			 const unsigned char master[EPDB_V2_KEY_LEN], StaticDataBlock &block, gxString &err,
			 std::string &notes)
{
  std::vector<unsigned char> blob;
  std::string kerr;
  gxString ctx = EPDBKmsContext(db_id, kek);
  int rv = FC_kms_wrap(c, kek, std::string(ctx.c_str()), master, blob, kerr, notes);
  if(rv != FC_KMS_OK) {
    err << clear << "kms:" << kek << ": " << kerr.c_str();
    return rv;
  }
  if(blob.empty() || blob.size() > EPDB_KMS_MAX_BLOB) {
    err << clear << "kms:" << kek << ": the key server's blob does not fit a KMS block";
    return FC_KMS_USAGE;
  }
  if(EPDBKmsMakeBlock(kek, &blob[0], (unsigned)blob.size(), block, err) != 0) return FC_KMS_USAGE;
  return FC_KMS_OK;
}

int EPDBKmsHasBlock(gxDatabase *f, const char *kek, gxString &err)
{
  DatabaseUserAuth db_auth;
  db_auth.f = f;
  if(db_auth.LoadStaticDataBlocks() != 0) {
    err = db_auth.err;
    return -1;
  }
  gxString name;
  name << "kms:" << kek;
  for(gxListNode<StaticDataBlock> *p = db_auth.static_block_list.GetHead(); p; p = p->next) {
    if(EPDBBlockIsKMS(p->data.block_header.block_type) && p->data.username == name) return 1;
  }
  return 0;
}

int EPDBKmsWrapBlock(const MemoryBuffer &keyset, const FCKmsConfig &c, const char *kek, StaticDataBlock &block,
		     gxString &err, std::string &notes)
{
  if(!kek || !FC_kms_valid_kek(kek)) {
    err << clear << "Bad KEK name, a drkms KEK name is 1 to 128 of a-z 0-9 / _ . -";
    return FC_KMS_USAGE;
  }
  if(!EPDBIsKeyset(keyset)) {
    err << clear << "A KMS block needs a v2 database, upgrade it first with --upgrade-db";
    return FC_KMS_USAGE;
  }
  return epdb_kms_wrap(c, kek, EPDBKeysetID(keyset), EPDBKeysetKey(keyset, EPDB_KEY_MASTER), block, err, notes);
}

int EPDBKmsAddBlock(gxDatabase *f, const MemoryBuffer &keyset, const StaticDataBlock &block, gxString &err)
{
  DatabaseUserAuth db_auth;
  db_auth.f = f;
  if(db_auth.LoadStaticDataBlocks() != 0) {
    err = db_auth.err;
    return FC_KMS_USAGE;
  }
  for(gxListNode<StaticDataBlock> *p = db_auth.static_block_list.GetHead(); p; p = p->next) {
    if(EPDBBlockIsKMS(p->data.block_header.block_type) && p->data.username == block.username) {
      err << clear << "The database already has the KMS block " << block.username << ", remove it first";
      return EPDB_KMS_NOT_FOUND;
    }
  }
  StaticDataBlock b = block; // gxList::Add() takes a non-const reference
  db_auth.static_block_list.Add(b);
  if(db_auth.UpdateStaticData() != 0 || db_auth.WriteStaticDataArea() != 0) {
    err = db_auth.err;
    return FC_KMS_USAGE;
  }
  if(EPDBSeal(f, keyset, err) != 0) return FC_KMS_USAGE;
  return FC_KMS_OK;
}

int EPDBKmsAdd(gxDatabase *f, const MemoryBuffer &keyset, const FCKmsConfig &c, const char *kek, int dry_run,
	       gxString &err, std::string &notes)
{
  if(!kek || !FC_kms_valid_kek(kek)) {
    err << clear << "Bad KEK name, a drkms KEK name is 1 to 128 of a-z 0-9 / _ . -";
    return FC_KMS_USAGE;
  }
  if(!EPDBIsKeyset(keyset)) {
    err << clear << "A KMS block needs a v2 database, upgrade it first with --upgrade-db";
    return FC_KMS_USAGE;
  }
  // The duplicate is refused before the key server is asked
  int has = EPDBKmsHasBlock(f, kek, err);
  if(has < 0) return FC_KMS_USAGE;
  if(has) {
    err << clear << "The database already has the KMS block kms:" << kek << ", remove it first";
    return EPDB_KMS_NOT_FOUND;
  }
  StaticDataBlock block;
  int rv = EPDBKmsWrapBlock(keyset, c, kek, block, err, notes);
  if(rv != FC_KMS_OK || dry_run) return rv;
  return EPDBKmsAddBlock(f, keyset, block, err);
}

int EPDBKmsOpen(gxDatabase *f, const FCKmsConfig &c, const char *kek, MemoryBuffer &keyset, gxString &used_slot,
		gxString &err, std::string &notes)
{
  keyset.Clear(1);
  used_slot.Clear();
  unsigned char hdr[EPDB_V2_HEADER_LEN];
  if(EPDBReadHeader(f, hdr) != 1) {
    err << clear << "Only v2 databases have KMS blocks";
    return FC_KMS_USAGE;
  }
  DatabaseUserAuth db_auth;
  db_auth.f = f;
  if(db_auth.LoadStaticDataBlocks() != 0) {
    err = db_auth.err;
    return FC_KMS_USAGE;
  }
  int tried = 0, no_node = 0, rv = EPDB_KMS_NOT_FOUND;
  for(gxListNode<StaticDataBlock> *p = db_auth.static_block_list.GetHead(); p; p = p->next) {
    std::string k;
    if(!EPDBBlockIsKMS(p->data.block_header.block_type) ||
       !FC_kms_kek_from_slot_name(p->data.username.c_str(), k)) continue;
    if(kek && *kek && k != kek) continue;
    tried++;
    used_slot = p->data.username;
    const unsigned char *blob = 0;
    unsigned len = 0;
    if(EPDBKmsBlockBlob(p->data, blob, len, err) != 0) {
      rv = FC_KMS_REFUSED;
      continue;
    }
    unsigned char master[FC_KMS_KEY_LEN];
    std::string kerr, n;
    gxString ctx = EPDBKmsContext(hdr + 64, k.c_str());
    int krv = FC_kms_unwrap(c, blob, len, std::string(ctx.c_str()), master, kerr, n);
    notes += n;
    if(krv == FC_KMS_OK) {
      gxString uerr;
      int urv = EPDBUnlockMaster(f, master, keyset, uerr);
      OPENSSL_cleanse(master, sizeof(master));
      if(urv == 0) return FC_KMS_OK;
      err << clear << p->data.username << ": the key server's key does not open the database (" << uerr << ")";
      rv = FC_KMS_REFUSED;
      continue;
    }
    OPENSSL_cleanse(master, sizeof(master));
    if(krv == FC_KMS_NO_NODE) no_node = 1;
    err << clear << p->data.username << ": " << kerr.c_str();
    rv = (krv == FC_KMS_NO_NODE) ? FC_KMS_NO_NODE : FC_KMS_REFUSED;
  }
  if(!tried) {
    if(kek && *kek) err << clear << "The database has no KMS block kms:" << kek;
    else err << clear << "The database has no KMS block";
    return EPDB_KMS_NOT_FOUND;
  }
  if(no_node) return FC_KMS_NO_NODE;
  return rv;
}

int EPDBKmsRekeyWrap(void *ctx_in, const gxString &kek, const unsigned char db_id[16],
		     const unsigned char master[32], StaticDataBlock &block, gxString &err)
{
  EPDBKmsRekeyCtx *ctx = (EPDBKmsRekeyCtx *)ctx_in;
  if(!ctx || !ctx->c) {
    err << clear << "No key server settings for kms:" << kek;
    return -1;
  }
  int rv = epdb_kms_wrap(*ctx->c, kek.c_str(), db_id, master, block, err, ctx->notes);
  if(rv != FC_KMS_OK) {
    ctx->rv = rv;
    return -1;
  }
  return 0;
}
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
