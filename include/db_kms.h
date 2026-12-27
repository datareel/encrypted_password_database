// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Header File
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

KMS (drkms key server) blocks of v2 databases: the key server calls.
The block format is in db_auth.cpp (DB_AUTH_BLOCK_TYPE_KMS, see
db_auth.h); the drkms client is fcrypt's fckms (fcrypt/include/fckms.h).
The console tool and (12/27/2026) the GUI link this file and the client.
*/
// ----------------------------------------------------------- //
#ifndef __DB_KMS_HPP__
#define __DB_KMS_HPP__

#include "db_auth.h"
#include "fckms.h"

// Results: FC_KMS_OK (0), FC_KMS_USAGE (1, bad config, KEK or block),
// FC_KMS_REFUSED (2, a node answered and refused, or the key it gave
// does not open the database), EPDB_KMS_NOT_FOUND (3, no such KMS block,
// or it exists already for an add), FC_KMS_NO_NODE (4, no node could
// answer).
const int EPDB_KMS_NOT_FOUND = 3;

// Adds the KMS block kms:<kek> to an open v2 database (keyset from the
// password or key file): the key server wraps the master key, then the
// block is written and the database sealed. With dry_run the key server
// wraps the key and nothing is written.
int EPDBKmsAdd(gxDatabase *f, const MemoryBuffer &keyset, const FCKmsConfig &c, const char *kek, int dry_run,
	       gxString &err, std::string &notes);

// 12/27/2026: The steps of EPDBKmsAdd() for the GUI, which runs the key
// server call on a worker thread and writes the block on its own thread.
// EPDBKmsHasBlock() returns 1 if F has the block kms:<KEK>, 0 if not and
// -1 with ERR set. EPDBKmsWrapBlock() only asks the key server (no file
// access). EPDBKmsAddBlock() refuses a duplicate (EPDB_KMS_NOT_FOUND),
// writes the block and seals the database.
int EPDBKmsHasBlock(gxDatabase *f, const char *kek, gxString &err);
int EPDBKmsWrapBlock(const MemoryBuffer &keyset, const FCKmsConfig &c, const char *kek, StaticDataBlock &block,
		     gxString &err, std::string &notes);
int EPDBKmsAddBlock(gxDatabase *f, const MemoryBuffer &keyset, const StaticDataBlock &block, gxString &err);

// Opens the database through its KMS blocks (only kms:<kek> when kek is
// not empty), each in turn until one opens it. The blob's context is
// checked against the database ID before any server call. used_slot is
// the last block tried.
int EPDBKmsOpen(gxDatabase *f, const FCKmsConfig &c, const char *kek, MemoryBuffer &keyset, gxString &used_slot,
		gxString &err, std::string &notes);

// The KEK, KEK version and cluster of a KMS block, from the blob header
// (no server call). Returns 0 if successful.
int EPDBKmsBlockInfo(const StaticDataBlock &block, FCKmsBlobInfo &info);

// The rekey callback (EPDBRekeyUser::kms_wrap), ctx an EPDBKmsRekeyCtx
struct EPDBKmsRekeyCtx {
  EPDBKmsRekeyCtx() : c(0), rv(0) { }
  const FCKmsConfig *c;
  int rv;             // FC_KMS_* of the last failure
  std::string notes;
};
int EPDBKmsRekeyWrap(void *ctx, const gxString &kek, const unsigned char db_id[16],
		     const unsigned char master[32], StaticDataBlock &block, gxString &err);

#endif // __DB_KMS_HPP__
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
