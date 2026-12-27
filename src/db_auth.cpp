// ------------------------------- //
// -------- start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File
// Compiler Used: MSVC, BCC32, GCC, HPUX aCC, SOLARIS CC
// Produced By: DataReel Software Development Team
// File Creation Date: 06/15/2003
// Date Last Modified: 01/08/2024
// Copyright (c) 2001-2024 DataReel Software Development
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

Encrypted database auth functions
*/
// ----------------------------------------------------------- // 
#include "gxdlcode.h"

#include "m_globals.h"
#include "db_auth.h"
#include "fcfile.h"
#include "epdb_journal.h"
#include "fcfips.h" // 11/19/2026: FC_fips_mode()
// 11/18/2026: ML-KEM-1024 (hybrid users) needs OpenSSL 3.5 or later. The
// RHEL 8 build for hosts in FIPS mode uses the system OpenSSL 1.1.1k FIPS
// module, which has none: there a hybrid user gets a clear error.
#if OPENSSL_VERSION_NUMBER >= 0x30500000L
#define __EPDB_HAS_MLKEM__
#include <openssl/kdf.h>
#endif

#include <stdlib.h>
#include <stdio.h>
#include <time.h>
#if defined (__UNIX__)
#include <sys/stat.h>
#else
#include <windows.h>
#endif

int VerifyDatabaseKey(gxDatabase *f, const MemoryBuffer &key, gxString &err, int &aes_error)
// 10/25/2026: Check a key against the database by decrypting the stored
// database name, which is authenticated with an HMAC. A database name
// that was never set (first byte 0) is rejected: it used to make every
// key look valid. Returns 0 if the key is good.
{
  aes_error = AES_NO_ERROR;
  if(!f) {
    err << clear << "Error database pointer is null";
    return -1;
  }
  gxDatabaseConfig db_config;
  if(!db_config.ReadConfig(f)) {
    err << clear << "Error reading database config";
    return -1;
  }
  MemoryBuffer k(key);
  int error_level = 0;
  char *s = db_config.database_name.GetString(k, error_level);
  k.Clear(1);
  if(error_level != AES_NO_ERROR) {
    aes_error = error_level;
    err << clear << "Error decrypting database hash " << AES_err_string(error_level);
    return -1;
  }
  if(!s) {
    err << clear << "Database hash is a null value";
    return -1;
  }
  if(s == DBStringNULLPtr::DBStringNUllStr) {
    err << clear << "Database hash is not set, the database file is damaged";
    return -1;
  }
  OPENSSL_cleanse(s, strlen(s));
  delete[] s;
  return 0;
}

DatabaseUserAuth::DatabaseUserAuth()
{
    f = 0;
    ERROR_LEVEL = 0;
    static_data_size = DB_AUTH_STATIC_AREA_SIZE;
    static_data = 0;
    static_data_bytes_used = 0;
    num_static_data_blocks = 0;
    pq_key = 0;
}
  
DatabaseUserAuth::~DatabaseUserAuth()
{
  if(static_data) delete[] static_data;
  if(pq_key) EVP_PKEY_free(pq_key);
  pq_passphrase.Clear(1);
}

int DatabaseUserAuth::LoadStaticDataBlocks()
{
  ERROR_LEVEL = 0;
  if(!f) {
    ERROR_LEVEL = -1;
    err << clear << "Error database pointer is null for DB auth";
    return ERROR_LEVEL;
  }

  if(!static_data) static_data = new unsigned char[static_data_size];

  FAU_t start_of_auth_data = f->FileHeaderSize() + DB_CONFIG_STATIC_AREA_SIZE;
  gxDatabaseError db_error;

  db_error = f->Read(static_data, static_data_size, start_of_auth_data);
  if(db_error != gxDBASE_NO_ERROR) {
    ERROR_LEVEL = db_error;
    err << clear << "Error reading static auth area in DB file " << gxDatabaseExceptionMessage(db_error);
    return ERROR_LEVEL;
  }

  // 10/25/2026: The static auth area is not authenticated, so every length
  // read from it is checked against the space left in the area and the
  // size of the buffer it is copied to. Older versions copied username_len
  // bytes into a 1024 byte stack buffer and read ciphertext_len bytes past
  // the end of the area. Same checks as FCryptCache::LoadStaticDataBlocks().
  StaticDataBlockHdr static_data_block_header;
  StaticDataBlock static_data_block;
  const unsigned hdr_len = sizeof(static_data_block_header);
  const unsigned max_ciphertext_len = 8192;
  unsigned block_offset = 0;
  unsigned offset = 0;
  char username_buf[1024];
  char username[1024];
  
  num_static_data_blocks = 0;
  static_data_bytes_used = 0;
  static_block_list.Clear();

  for(;;) {
    // Find the next block header
    int found_block = 0;
    for(block_offset = offset; (static_data_size >= hdr_len) && (block_offset <= (static_data_size - hdr_len)); block_offset += hdr_len) {
      static_data_block_header.WipeHeader(); // Clear all existing header data before read
      memmove(&static_data_block_header, static_data+block_offset, hdr_len);
      // 10/25/2026: Blocks of v2 databases have STATIC_DATA_BLOCK_VERSION_V2
      if(((static_data_block_header.version == STATIC_DATA_BLOCK_VERSION) ||
	  (static_data_block_header.version == STATIC_DATA_BLOCK_VERSION_V2)) &&
	 (static_data_block_header.checkword == 0xFEFE)) {
	found_block = 1;
	break;
      }
    }
    if(!found_block) break;

    unsigned pos = block_offset + hdr_len;
    unsigned remaining = static_data_size - pos;
    unsigned ciphertext_len = static_data_block_header.ciphertext_len;
    unsigned username_len = static_data_block_header.username_len;
    if((ciphertext_len > max_ciphertext_len) || (ciphertext_len > remaining) ||
       (AES_MAX_HMAC_LEN > (remaining - ciphertext_len)) ||
       (username_len >= sizeof(username_buf)) ||
       (username_len > (remaining - ciphertext_len - AES_MAX_HMAC_LEN))) {
      ERROR_LEVEL = -1;
      err << clear << "Invalid block in static auth area of DB file";
      static_block_list.Clear();
      num_static_data_blocks = 0;
      OPENSSL_cleanse(username_buf, sizeof(username_buf));
      OPENSSL_cleanse(username, sizeof(username));
      return ERROR_LEVEL;
    }

    num_static_data_blocks++;
    static_data_block.Wipe();
    static_data_block.block_header = static_data_block_header;
    static_data_block.rsa_ciphertext.Cat(static_data+pos, ciphertext_len);
    pos += ciphertext_len;
    static_data_block.hmac.Cat(static_data+pos, AES_MAX_HMAC_LEN);
    pos += AES_MAX_HMAC_LEN;
    memset(username_buf, 0, sizeof(username_buf));
    memset(username, 0, sizeof(username));
    if(username_len > 0) {
      memmove(username_buf, static_data+pos, username_len);
      static_data_block.username_encoded = username_buf;
      // The decoded name is never longer than the encoded name
      gxsBase64Decode(username_buf, username);
      username[sizeof(username)-1] = 0;
      static_data_block.username = username;
    }
    pos += username_len;
    static_block_list.Add(static_data_block);
    offset = pos;
  }

  static_data_bytes_used = (num_static_data_blocks == 0) ? 0 : offset;
  OPENSSL_cleanse(username_buf, sizeof(username_buf));
  OPENSSL_cleanse(username, sizeof(username));
    
  return ERROR_LEVEL;
}

int DatabaseUserAuth::UpdateStaticData()
{
  ERROR_LEVEL = 0;
  gxListNode<StaticDataBlock> *ptr = static_block_list.GetHead();
  unsigned offset = 0;
  MemoryBuffer mbuf;
  StaticDataBlockHdr static_data_block_header;
  
  AES_fillrand(static_data, static_data_size);

  // If the list is empty we will be clearing the the static auth area
  if(!ptr) return 0;
  
  offset = 0;
  while(ptr) {
    mbuf.Clear(1);
    mbuf.Cat(&ptr->data.block_header, sizeof(static_data_block_header));
    mbuf.Cat(ptr->data.rsa_ciphertext.m_buf(), ptr->data.rsa_ciphertext.length());
    mbuf.Cat(ptr->data.hmac.m_buf(), ptr->data.hmac.length());
    mbuf.Cat(ptr->data.username_encoded.c_str(), ptr->data.username_encoded.length());
    if((static_data_size < mbuf.length()) || (offset > (static_data_size - mbuf.length()))) {
      ERROR_LEVEL = -1;
      err << clear << "Out of free space in static data area";
      mbuf.Clear(1);
      return -1;
    }
    memmove(static_data+offset, mbuf.m_buf(), mbuf.length());
    offset += mbuf.length();
    ptr = ptr->next;
  }

  mbuf.Clear(1);
  return 0;
}

int DatabaseUserAuth::WriteStaticDataArea()
{
  ERROR_LEVEL = 0;

  if(!f) {
    ERROR_LEVEL = -1;
    err << clear << "Error database pointer is null for DB auth";
    return ERROR_LEVEL;
  }
  EPDBSave save(f); // 10/31/2026: Crash-safe save, see epdb_journal.h

  FAU_t start_of_auth_data = f->FileHeaderSize() + DB_CONFIG_STATIC_AREA_SIZE;
  gxDatabaseError db_error;

  db_error = f->Write(static_data, static_data_size, start_of_auth_data);
  if(db_error != gxDBASE_NO_ERROR) {
    ERROR_LEVEL = db_error;
    err << clear << "Error writing static auth area to DB file " << gxDatabaseExceptionMessage(db_error);
    return ERROR_LEVEL;
  }

  return 0;
}

// --------------------------------------------------------------
// 11/18/2026: Release 2026.107 hybrid (quantum-resistant) users, see
// db_auth.h. The same construction as fcrypt 2026.110's hybrid key
// slots, with the EPDB label and the database ID in the context.
// --------------------------------------------------------------
static const char *EPDB_HYBRID_LABEL = "EPDB hybrid key block";
static const char *EPDB_HYBRID_MAC_LABEL = "EPDB hybrid key block MAC";
static const unsigned EPDB_HYBRID_VERSION = 1;
static const unsigned EPDB_HYBRID_KEM_MLKEM1024 = 1024;
static const unsigned EPDB_HYBRID_HDR_LEN = 20; // version, KEM, ct_rsa, ct_kem and wrapped lengths

gxUINT32 EPDBBlockBaseType(gxUINT32 t)
{
  if(t == DB_AUTH_BLOCK_TYPE_RSA || t == DB_AUTH_BLOCK_TYPE_RSA_HYBRID) return DB_AUTH_BLOCK_TYPE_RSA;
  if(t == DB_AUTH_BLOCK_TYPE_SMARTCARD || t == DB_AUTH_BLOCK_TYPE_SMARTCARD_HYBRID) return DB_AUTH_BLOCK_TYPE_SMARTCARD;
  return 0;
}

int EPDBBlockIsHybrid(gxUINT32 t)
{
  return t == DB_AUTH_BLOCK_TYPE_RSA_HYBRID || t == DB_AUTH_BLOCK_TYPE_SMARTCARD_HYBRID;
}

const char *EPDBBlockTypeName(gxUINT32 t)
{
  unsigned v = (unsigned)t; // gxUINT32 is a class
  if(v == 1) return "RSA key";
  if(v == 2) return "Smart Card";
  if(v == 3) return "RSA key + ML-KEM-1024";
  if(v == 4) return "Smart Card + ML-KEM-1024";
  if(v == 5) return "KMS"; // 12/27/2026
  return "Unknown";
}

// --------------------------------------------------------------
// 12/27/2026: KMS (drkms key server) blocks, see db_auth.h. Only the
// block format is here; the key server calls are in db_kms.cpp.
// --------------------------------------------------------------
int EPDBBlockIsKMS(gxUINT32 t)
{
  return t == DB_AUTH_BLOCK_TYPE_KMS;
}

gxString EPDBKmsContext(const unsigned char db_id[EPDB_V2_ID_LEN], const char *kek)
{
  gxString s;
  s << "epdb/2026103 db=" << FC_hex(db_id, EPDB_V2_ID_LEN) << " slot=kms:" << kek;
  return s;
}

static int epdb_kms_sha256(const void *d, unsigned n, unsigned char hash[AES_MAX_HMAC_LEN])
// SHA-256 from the library context of this build (the FIPS provider in
// FIPS mode), as the other digests here
{
  unsigned len = 0;
#if OPENSSL_VERSION_NUMBER >= 0x30000000L
  EVP_MD *md = EVP_MD_fetch(AES_get_libctx(), "SHA256", 0);
  int ok = md && EVP_Digest(d, n, hash, &len, md, 0) == 1 && len == AES_MAX_HMAC_LEN;
  if(md) EVP_MD_free(md);
#else
  // 12/27/2026: OpenSSL 1.1.1 (the RHEL 8 rhel8 build, FIPS mode follows the host)
  int ok = EVP_Digest(d, n, hash, &len, EVP_sha256(), 0) == 1 && len == AES_MAX_HMAC_LEN;
#endif
  return ok;
}

int EPDBKmsMakeBlock(const char *kek, const unsigned char *blob, unsigned blob_len, StaticDataBlock &block, gxString &err)
{
  gxString username;
  username << "kms:" << kek;
  if(!kek || !*kek || username.length() > DB_AUTH_MAX_USERNAME_LEN || !blob || blob_len == 0 || blob_len > EPDB_KMS_MAX_BLOB) {
    err << clear << "Bad KMS block for " << username;
    return -1;
  }
  unsigned char hash[AES_MAX_HMAC_LEN];
  if(!epdb_kms_sha256(blob, blob_len, hash)) {
    err << clear << "Cannot hash the KMS block for " << username;
    return -1;
  }
  char username_buf[1024];
  memset(username_buf, 0, sizeof(username_buf));
  gxsBase64Encode(username.c_str(), username_buf, username.length());
  block.Clear();
  block.block_header.FormatHeader();
  block.block_header.version = STATIC_DATA_BLOCK_VERSION_V2;
  block.block_header.block_type = DB_AUTH_BLOCK_TYPE_KMS;
  block.block_header.block_status = DB_AUTH_BLOCK_STATUS_KMS;
  block.block_header.ciphertext_len = blob_len;
  block.block_header.block_len = blob_len + sizeof(hash);
  block.block_header.username_len = strlen(username_buf);
  block.rsa_ciphertext.Cat(blob, blob_len);
  block.hmac.Cat(hash, sizeof(hash));
  block.username = username;
  block.username_encoded = username_buf;
  return 0;
}

int EPDBKmsBlockBlob(const StaticDataBlock &block_in, const unsigned char *&blob, unsigned &blob_len, gxString &err)
// The blob of a KMS block, after the SHA-256 check. Returns 0 if successful.
{
  StaticDataBlock &block = (StaticDataBlock &)block_in;
  blob = 0;
  blob_len = 0;
  MemoryBuffer &b = block.rsa_ciphertext;
  unsigned char hash[AES_MAX_HMAC_LEN];
  if(!EPDBBlockIsKMS(block.block_header.block_type) || block.block_header.block_status != DB_AUTH_BLOCK_STATUS_KMS ||
     b.length() == 0 || b.length() > EPDB_KMS_MAX_BLOB || block.hmac.length() != sizeof(hash) ||
     !epdb_kms_sha256(b.m_buf(), b.length(), hash) ||
     CRYPTO_memcmp(hash, block.hmac.m_buf(), sizeof(hash)) != 0) {
    err << clear << "The KMS block " << block.username << " is damaged";
    return -1;
  }
  blob = (const unsigned char *)b.m_buf();
  blob_len = b.length();
  return 0;
}

static int epdb_rsa_size_ok(unsigned ct_len, gxString &err)
// 11/19/2026 (dougg): new RSA and smart card access follows the RHEL crypto
// policy, as fcrypt (FC_min_rsa_bits(): FUTURE asks for 3072 bits). The
// RSA ciphertext is as long as the key. Existing users keep opening.
{
  unsigned bits = ct_len * 8;
  if(bits >= FC_min_rsa_bits()) return 1;
  err << clear << "The RSA key is " << bits << " bits, new access needs an RSA key of at least "
      << FC_min_rsa_bits() << " bits";
  if(FC_min_rsa_bits() > FC_MIN_RSA_BITS) err << " (crypto policy " << FC_crypto_policy() << ")";
  return 0;
}

static void epdb_hput32(unsigned char *p, unsigned v)
{
  p[0] = (unsigned char)(v >> 24); p[1] = (unsigned char)(v >> 16);
  p[2] = (unsigned char)(v >> 8); p[3] = (unsigned char)v;
}

static unsigned epdb_hget32(const unsigned char *p)
{
  return ((unsigned)p[0] << 24) | ((unsigned)p[1] << 16) | ((unsigned)p[2] << 8) | (unsigned)p[3];
}

#ifdef __EPDB_HAS_MLKEM__
static int epdb_kbkdf_sha384(const unsigned char *key, unsigned key_len, const char *label,
			     const unsigned char *context, unsigned context_len, unsigned char out[32])
// KBKDF in counter mode with HMAC-SHA384 (SP 800-108), one 256-bit key
{
  EVP_KDF *kdf = EVP_KDF_fetch(AES_get_libctx(), "KBKDF", 0);
  if(!kdf) return 0;
  EVP_KDF_CTX *kctx = EVP_KDF_CTX_new(kdf);
  EVP_KDF_free(kdf);
  if(!kctx) return 0;
  char mode[] = "COUNTER", mac[] = "HMAC", digest[] = "SHA384";
  OSSL_PARAM params[7];
  params[0] = OSSL_PARAM_construct_utf8_string(OSSL_KDF_PARAM_MODE, mode, 0);
  params[1] = OSSL_PARAM_construct_utf8_string(OSSL_KDF_PARAM_MAC, mac, 0);
  params[2] = OSSL_PARAM_construct_utf8_string(OSSL_KDF_PARAM_DIGEST, digest, 0);
  params[3] = OSSL_PARAM_construct_octet_string(OSSL_KDF_PARAM_KEY, (void *)key, key_len);
  params[4] = OSSL_PARAM_construct_octet_string(OSSL_KDF_PARAM_SALT, (void *)label, strlen(label));
  params[5] = OSSL_PARAM_construct_octet_string(OSSL_KDF_PARAM_INFO, (void *)context, context_len);
  params[6] = OSSL_PARAM_construct_end();
  int ok = EVP_KDF_derive(kctx, out, 32, params) == 1;
  EVP_KDF_CTX_free(kctx);
  if(!ok) OPENSSL_cleanse(out, 32);
  return ok;
}

static int epdb_hybrid_keys(gxUINT32 type, const unsigned char db_id[EPDB_V2_ID_LEN], const gxString &username,
			    const unsigned char *ss, unsigned ss_len, const unsigned char r[EPDB_HYBRID_SECRET_LEN],
			    const unsigned char *ct_rsa, unsigned ct_rsa_len, const unsigned char *ct_kem, unsigned ct_kem_len,
			    unsigned char kek[32], unsigned char mac_key[32])
// KEK and MAC key of a hybrid block, from ss || r
{
  if(ss_len > 64) return 0;
  unsigned char ikm[64 + EPDB_HYBRID_SECRET_LEN], h[48];
  unsigned h_len = 0;
  memmove(ikm, ss, ss_len);
  memmove(ikm + ss_len, r, EPDB_HYBRID_SECRET_LEN);
  EVP_MD *md = EVP_MD_fetch(AES_get_libctx(), "SHA384", 0);
  EVP_MD_CTX *c = md ? EVP_MD_CTX_new() : 0;
  int ok = c && EVP_DigestInit_ex(c, md, 0) == 1 && EVP_DigestUpdate(c, ct_rsa, ct_rsa_len) == 1 &&
    EVP_DigestUpdate(c, ct_kem, ct_kem_len) == 1 && EVP_DigestFinal_ex(c, h, &h_len) == 1 && h_len == 48;
  if(c) EVP_MD_CTX_free(c);
  if(md) EVP_MD_free(md);
  MemoryBuffer ctx;
  unsigned char t4[4];
  epdb_hput32(t4, type);
  ctx.Cat(db_id, EPDB_V2_ID_LEN);
  ctx.Cat(t4, 4);
  ctx.Cat(username.c_str(), username.length());
  ctx.Cat(h, sizeof(h));
  if(ok) ok = epdb_kbkdf_sha384(ikm, ss_len + EPDB_HYBRID_SECRET_LEN, EPDB_HYBRID_LABEL,
				(const unsigned char *)ctx.m_buf(), ctx.length(), kek) &&
	   epdb_kbkdf_sha384(ikm, ss_len + EPDB_HYBRID_SECRET_LEN, EPDB_HYBRID_MAC_LABEL,
			     (const unsigned char *)ctx.m_buf(), ctx.length(), mac_key);
  OPENSSL_cleanse(ikm, sizeof(ikm));
  return ok;
}

static int epdb_key_wrap(int wrap, const unsigned char kek[32], const unsigned char *in, unsigned in_len,
			 unsigned char *out, unsigned *out_len)
// AES-256 Key Wrap (SP 800-38F, RFC 3394)
{
  *out_len = 0;
  EVP_CIPHER *cipher = EVP_CIPHER_fetch(AES_get_libctx(), "AES-256-WRAP", 0);
  if(!cipher) return 0;
  EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
  int len = 0, flen = 0;
  int ok = ctx != 0;
  if(ok) {
    EVP_CIPHER_CTX_set_flags(ctx, EVP_CIPHER_CTX_FLAG_WRAP_ALLOW);
    ok = EVP_CipherInit_ex(ctx, cipher, 0, kek, 0, wrap) == 1 &&
      EVP_CipherUpdate(ctx, out, &len, in, in_len) == 1 && len > 0 &&
      EVP_CipherFinal_ex(ctx, out + len, &flen) == 1;
  }
  if(ok) *out_len = (unsigned)(len + flen);
  if(ctx) EVP_CIPHER_CTX_free(ctx);
  EVP_CIPHER_free(cipher);
  return ok;
}

static int epdb_hybrid_block(gxUINT32 type, const unsigned char master[EPDB_V2_KEY_LEN],
			     const unsigned char db_id[EPDB_V2_ID_LEN], const gxString &username,
			     const unsigned char *ct_rsa, unsigned ct_rsa_len, const unsigned char r[EPDB_HYBRID_SECRET_LEN],
			     const gxString &pq_public_file, StaticDataBlock &block, gxString &err)
// Builds a hybrid user block: the caller made r and ct_rsa (r RSA-OAEP
// encrypted to the user's RSA key or card cert)
{
  if(!EPDBBlockIsHybrid(type) || username.is_null() || username.length() > DB_AUTH_MAX_USERNAME_LEN ||
     !ct_rsa || ct_rsa_len == 0 || ct_rsa_len > 2048) {
    err << clear << "Bad hybrid user block for " << username;
    return -1;
  }
  gxString kerr;
  EVP_PKEY *pub = FC_pq_load_public_key(pq_public_file.c_str(), kerr);
  if(!pub) {
    err << clear << kerr;
    return -1;
  }
  EVP_PKEY_CTX *pctx = EVP_PKEY_CTX_new_from_pkey(AES_get_libctx(), pub, 0);
  size_t ct_len = 0, ss_len = 0;
  unsigned char ct_kem[EPDB_MLKEM1024_CT_LEN], ss[64];
  int ok = pctx && EVP_PKEY_encapsulate_init(pctx, 0) == 1 &&
    EVP_PKEY_encapsulate(pctx, 0, &ct_len, 0, &ss_len) == 1 &&
    ct_len == EPDB_MLKEM1024_CT_LEN && ss_len <= sizeof(ss) &&
    EVP_PKEY_encapsulate(pctx, ct_kem, &ct_len, ss, &ss_len) == 1;
  if(pctx) EVP_PKEY_CTX_free(pctx);
  EVP_PKEY_free(pub);
  if(!ok) {
    err << clear << "ML-KEM-1024 encapsulation failed for user " << username << " (is " << pq_public_file
	<< " an ML-KEM-1024 public key?)";
    return -1;
  }
  unsigned char kek[32], mac_key[32], wrapped[EPDB_V2_KEY_LEN + 8], hash[AES_MAX_HMAC_LEN];
  unsigned wrapped_len = 0, hash_len = 0;
  ok = epdb_hybrid_keys(type, db_id, username, ss, (unsigned)ss_len, r, ct_rsa, ct_rsa_len, ct_kem, (unsigned)ct_len, kek, mac_key) &&
    epdb_key_wrap(1, kek, master, EPDB_V2_KEY_LEN, wrapped, &wrapped_len) && wrapped_len == sizeof(wrapped);
  OPENSSL_cleanse(ss, sizeof(ss));
  OPENSSL_cleanse(kek, sizeof(kek));
  MemoryBuffer payload;
  if(ok) {
    unsigned char hdr[EPDB_HYBRID_HDR_LEN];
    epdb_hput32(hdr, EPDB_HYBRID_VERSION);
    epdb_hput32(hdr+4, EPDB_HYBRID_KEM_MLKEM1024);
    epdb_hput32(hdr+8, ct_rsa_len);
    epdb_hput32(hdr+12, (unsigned)ct_len);
    epdb_hput32(hdr+16, wrapped_len);
    payload.Cat(hdr, sizeof(hdr));
    payload.Cat(ct_rsa, ct_rsa_len);
    payload.Cat(ct_kem, (unsigned)ct_len);
    payload.Cat(wrapped, wrapped_len);
    ok = HMAC(EVP_sha256(), mac_key, sizeof(mac_key), (const unsigned char *)payload.m_buf(), payload.length(),
	      hash, &hash_len) != 0 && hash_len == sizeof(hash);
  }
  OPENSSL_cleanse(mac_key, sizeof(mac_key));
  if(!ok) {
    err << clear << "Cannot wrap the master key for hybrid user " << username;
    return -1;
  }
  char username_buf[1024];
  memset(username_buf, 0, sizeof(username_buf));
  gxsBase64Encode(username.c_str(), username_buf, username.length());
  block.Clear();
  block.block_header.FormatHeader();
  block.block_header.version = STATIC_DATA_BLOCK_VERSION_V2;
  block.block_header.block_type = type;
  block.block_header.block_status = DB_AUTH_BLOCK_STATUS_HYBRID;
  block.block_header.ciphertext_len = payload.length();
  block.block_header.block_len = payload.length() + sizeof(hash);
  block.block_header.username_len = strlen(username_buf);
  block.rsa_ciphertext = payload;
  block.hmac.Cat(hash, sizeof(hash));
  block.username = username;
  block.username_encoded = username_buf;
  return 0;
}

#else
static const char *EPDB_NO_MLKEM = "This build has no ML-KEM: it uses the system OpenSSL for hosts in FIPS mode. "
  "Quantum-resistant (RSA key or smart card + ML-KEM-1024) users need the OpenSSL 3.5 build";
static int epdb_hybrid_block(gxUINT32, const unsigned char *, const unsigned char *, const gxString &,
			     const unsigned char *, unsigned, const unsigned char *, const gxString &,
			     StaticDataBlock &, gxString &err)
{
  err << clear << EPDB_NO_MLKEM;
  return -1;
}
#endif // __EPDB_HAS_MLKEM__

static int epdb_hybrid_parse(const StaticDataBlock &block, const unsigned char *&ct_rsa, unsigned &ct_rsa_len,
			     const unsigned char *&ct_kem, const unsigned char *&wrapped, unsigned &wrapped_len)
{
  MemoryBuffer &pl = (MemoryBuffer &)block.rsa_ciphertext;
  const unsigned char *p = (const unsigned char *)pl.m_buf();
  unsigned n = pl.length();
  if(!p || n < EPDB_HYBRID_HDR_LEN) return -1;
  ct_rsa_len = epdb_hget32(p+8);
  unsigned kem_len = epdb_hget32(p+12);
  wrapped_len = epdb_hget32(p+16);
  if(epdb_hget32(p) != EPDB_HYBRID_VERSION || epdb_hget32(p+4) != EPDB_HYBRID_KEM_MLKEM1024 ||
     ct_rsa_len == 0 || ct_rsa_len > 2048 || kem_len != EPDB_MLKEM1024_CT_LEN || wrapped_len != EPDB_V2_KEY_LEN + 8 ||
     n != EPDB_HYBRID_HDR_LEN + ct_rsa_len + kem_len + wrapped_len) return -1;
  ct_rsa = p + EPDB_HYBRID_HDR_LEN;
  ct_kem = ct_rsa + ct_rsa_len;
  wrapped = ct_kem + kem_len;
  return 0;
}

int DatabaseUserAuth::LoadPQPrivateKey()
{
#ifndef __EPDB_HAS_MLKEM__
  err << clear << EPDB_NO_MLKEM;
  return -1;
#endif
  if(pq_key) return 0;
  if(pq_key_file.is_null()) {
    err << clear << "No ML-KEM key file given";
    return -1;
  }
  gxString kerr;
  pq_key = FC_pq_load_private_key(pq_key_file.c_str(), pq_passphrase, kerr);
  if(!pq_key) {
    err << clear << kerr;
    return -1;
  }
  return 0;
}

#ifdef __EPDB_HAS_MLKEM__
static int epdb_hybrid_open(DatabaseUserAuth *a, const StaticDataBlock &block, const unsigned char r[EPDB_HYBRID_SECRET_LEN],
			    MemoryBuffer &keyset)
// Opens the database with r (from the RSA key or the card) and the
// user's ML-KEM private key. Returns 0 if successful.
{
  const unsigned char *ct_rsa = 0, *ct_kem = 0, *wrapped = 0;
  unsigned ct_rsa_len = 0, wrapped_len = 0;
  if(epdb_hybrid_parse(block, ct_rsa, ct_rsa_len, ct_kem, wrapped, wrapped_len) != 0) {
    a->err << clear << "Invalid hybrid block for user " << block.username;
    return -1;
  }
  if(a->LoadPQPrivateKey() != 0) return -1;
  unsigned char hdr[EPDB_V2_HEADER_LEN];
  if(EPDBReadHeader(a->f, hdr) != 1) {
    a->err << clear << "A hybrid user needs a v2 database";
    return -1;
  }
  EVP_PKEY_CTX *pctx = EVP_PKEY_CTX_new_from_pkey(AES_get_libctx(), a->pq_key, 0);
  unsigned char ss[64];
  size_t ss_len = sizeof(ss);
  int ok = pctx && EVP_PKEY_decapsulate_init(pctx, 0) == 1 &&
    EVP_PKEY_decapsulate(pctx, ss, &ss_len, ct_kem, EPDB_MLKEM1024_CT_LEN) == 1;
  if(pctx) EVP_PKEY_CTX_free(pctx);
  if(!ok) {
    a->err << clear << "ML-KEM-1024 decapsulation failed for user " << block.username << " (is "
	   << a->pq_key_file << " an ML-KEM-1024 private key?)";
    return -1;
  }
  unsigned char kek[32], mac_key[32], hash[AES_MAX_HMAC_LEN], master[EPDB_V2_KEY_LEN + 8];
  unsigned hash_len = 0, master_len = 0;
  ok = epdb_hybrid_keys(block.block_header.block_type, hdr + 64, block.username, ss, (unsigned)ss_len, r,
			ct_rsa, ct_rsa_len, ct_kem, EPDB_MLKEM1024_CT_LEN, kek, mac_key);
  OPENSSL_cleanse(ss, sizeof(ss));
  MemoryBuffer &pl = (MemoryBuffer &)block.rsa_ciphertext;
  MemoryBuffer &bh = (MemoryBuffer &)block.hmac;
  if(ok) ok = HMAC(EVP_sha256(), mac_key, sizeof(mac_key), (const unsigned char *)pl.m_buf(), pl.length(), hash, &hash_len) != 0 &&
	   hash_len == sizeof(hash) && bh.length() == sizeof(hash) && CRYPTO_memcmp(hash, bh.m_buf(), sizeof(hash)) == 0;
  OPENSSL_cleanse(mac_key, sizeof(mac_key));
  if(!ok) {
    OPENSSL_cleanse(kek, sizeof(kek));
    a->err << clear << "Message authentication failed for the hybrid block of user " << block.username
	   << " (the RSA key, smart card or ML-KEM key does not belong to this user)";
    return -1;
  }
  ok = epdb_key_wrap(0, kek, wrapped, wrapped_len, master, &master_len) && master_len == EPDB_V2_KEY_LEN;
  OPENSSL_cleanse(kek, sizeof(kek));
  if(!ok) {
    OPENSSL_cleanse(master, sizeof(master));
    a->err << clear << "Message authentication failed: the hybrid block of user " << block.username << " does not unwrap";
    return -1;
  }
  int rv = EPDBUnlockMaster(a->f, master, keyset, a->err);
  OPENSSL_cleanse(master, sizeof(master));
  if(rv != 0) a->err << " (the hybrid block for user " << block.username << " does not hold this database's key)";
  return rv;
}
#else
static int epdb_hybrid_open(DatabaseUserAuth *a, const StaticDataBlock &, const unsigned char *, MemoryBuffer &)
{
  a->err << clear << EPDB_NO_MLKEM;
  return -1;
}
#endif // __EPDB_HAS_MLKEM__

static int epdb_add_hybrid_block(DatabaseUserAuth *a, const MemoryBuffer &ks, gxUINT32 type, const gxString &username,
				 const unsigned char *ct_rsa, unsigned ct_rsa_len, const unsigned char r[EPDB_HYBRID_SECRET_LEN])
// 11/18/2026: Adds a hybrid user block (v2 databases) and seals the database
{
  if(!EPDBIsKeyset(ks)) {
    a->err << clear << "A quantum-resistant user needs a v2 database, upgrade it first with --upgrade-db";
    return -1;
  }
  if(a->LoadStaticDataBlocks() != 0) return -1;
  if(a->CountUserBlocks(username, type) > 0) {
    a->err << clear << "User " << username << " already has " << (EPDBBlockBaseType(type) == 1 ? "RSA key" : "smart card")
	   << " access, remove it first";
    return 1;
  }
  StaticDataBlock block;
  if(epdb_hybrid_block(type, EPDBKeysetKey(ks, EPDB_KEY_MASTER), EPDBKeysetID(ks), username, ct_rsa, ct_rsa_len, r,
		       a->pq_public_file, block, a->err) != 0) return -1;
  a->static_block_list.Add(block);
  if(a->UpdateStaticData() != 0) return -1;
  if(a->WriteStaticDataArea() != 0) return -1;
  if(EPDBSeal(a->f, ks, a->err) != 0) return -1;
  return 0;
}

int DatabaseUserAuth::AddRSAKeyToStaticArea(const MemoryBuffer &secret,
					    char public_key[], unsigned public_key_len,
					    const gxString &rsa_key_username, char *passphrase,
					    int use_oaep)
{
  gxString sbuf;
  gxUINT32 version;
  StaticDataBlockHdr static_data_block_header;
  char username_buf[1024];
  unsigned char rsa_ciphertext[8192];
  unsigned rsa_ciphertext_len;
  int rv;

  ERROR_LEVEL = 0;
  if(!f) {
    ERROR_LEVEL = -1;
    err << clear << "Error database pointer is null for DB auth";
    return ERROR_LEVEL;
  }
  
  // 10/25/2026: Check the key. For a v2 database the key is a keyset and
  // the new block wraps the master key with OAEP, for v1 it wraps the
  // secret.
  MemoryBuffer ks;
  int aes_error = 0;
  if(EPDBUnlock(f, secret, ks, err, aes_error) != 0) {
    ERROR_LEVEL = aes_error ? aes_error : -1;
    return ERROR_LEVEL;
  }
  int v2 = EPDBIsKeyset(ks);
  DBStringConfig::crypt_key = ks;
  // 11/18/2026: A hybrid (RSA key + ML-KEM-1024) user
  if(!pq_public_file.is_null()) {
    if(rsa_key_username.is_null() || rsa_key_username.length() > DB_AUTH_MAX_USERNAME_LEN) {
      ERROR_LEVEL = -1;
      err << clear << "The username must be 1 to " << DB_AUTH_MAX_USERNAME_LEN << " characters";
      return ERROR_LEVEL;
    }
    unsigned char r[EPDB_HYBRID_SECRET_LEN], ct[8192];
    unsigned ct_len = 0;
    if(!FC_rand_bytes(r, sizeof(r), 1)) {
      ERROR_LEVEL = -1;
      err << clear << "Random number generator failed";
      return ERROR_LEVEL;
    }
    RSA_openssl_init();
    rv = RSA_public_key_encrypt((const unsigned char *)public_key, public_key_len, r, sizeof(r), ct, sizeof(ct), &ct_len,
				RSA_PKCS1_OAEP_PADDING, passphrase);
    if(rv != RSA_NO_ERROR) {
      OPENSSL_cleanse(r, sizeof(r));
      ERROR_LEVEL = rv;
      err << clear << "RSA encrypt public key error " << RSA_err_string(rv);
      return ERROR_LEVEL;
    }
    if(!epdb_rsa_size_ok(ct_len, err)) {
      OPENSSL_cleanse(r, sizeof(r));
      ERROR_LEVEL = -1;
      return ERROR_LEVEL;
    }
    ERROR_LEVEL = epdb_add_hybrid_block(this, ks, DB_AUTH_BLOCK_TYPE_RSA_HYBRID, rsa_key_username, ct, ct_len, r);
    OPENSSL_cleanse(r, sizeof(r));
    return ERROR_LEVEL;
  }
  MemoryBuffer wrap_secret;
  if(v2) {
    wrap_secret.Cat(EPDBKeysetKey(ks, EPDB_KEY_MASTER), EPDB_V2_KEY_LEN);
    use_oaep = 1;
  }
  else {
    wrap_secret = secret;
  }

  memset(rsa_ciphertext, 0, sizeof(rsa_ciphertext));
  RSA_openssl_init();  

  StaticDataBlock static_data_block;
  unsigned char SALT[AES_MAX_SALT_LEN];
  unsigned char IV[AES_MAX_IV_LEN];
  unsigned char KEY[AES_MAX_KEY_LEN];
  if(AES_init_salt(SALT, sizeof(SALT)) != AES_NO_ERROR) { // 10/25/2026: Check the result
    ERROR_LEVEL = -1;
    err << clear << "Cannot generate a random salt";
    return ERROR_LEVEL;
  }
  
  rv = AES_derive_key((const unsigned char*)wrap_secret.m_buf(), wrap_secret.length(), SALT, sizeof(SALT), KEY, sizeof(KEY), IV, sizeof(IV), 1000);
  if(rv != AES_NO_ERROR) {
    ERROR_LEVEL = rv;
    err << clear << "Failed to generate derived key " << AES_err_string(rv);
    return ERROR_LEVEL;
  }
  MemoryBuffer p_secret;
  p_secret.Cat(SALT, AES_MAX_SALT_LEN);
  p_secret.Cat(wrap_secret.m_buf(), wrap_secret.length());
  
  // 10/25/2026: Use OAEP with SHA-256 when asked. Older versions can
  // only read PKCS#1 v1.5 blocks, see DB_AUTH_BLOCK_STATUS_OAEP.
  rv = RSA_public_key_encrypt((const unsigned char *)public_key, public_key_len,
			      p_secret.m_buf(), p_secret.length(),
			      rsa_ciphertext, sizeof(rsa_ciphertext), &rsa_ciphertext_len,
			      use_oaep ? RSA_PKCS1_OAEP_PADDING : RSA_padding, passphrase);
  if(rv != RSA_NO_ERROR) {
    ERROR_LEVEL = rv;
    err << clear << "RSA encrypt public key error " << RSA_err_string(rv);
    return ERROR_LEVEL;
  }
  if(!epdb_rsa_size_ok(rsa_ciphertext_len, err)) { // 11/19/2026
    ERROR_LEVEL = -1;
    return ERROR_LEVEL;
  }

  if(LoadStaticDataBlocks() != 0) return -1;
  if(ERROR_LEVEL != 0) return ERROR_LEVEL;

  gxListNode<StaticDataBlock> *ptr = static_block_list.GetHead();

  while(ptr) {
    if((ptr->data.username == rsa_key_username) && (EPDBBlockBaseType(ptr->data.block_header.block_type) == 1)) {
      ERROR_LEVEL = 1;
      err << clear << "An RSA key for username " << ptr->data.username << " already exists";
      return ERROR_LEVEL;
    }
    ptr = ptr->next;
  }

  static_data_block_header.FormatHeader();
  unsigned char hash[AES_MAX_HMAC_LEN];
  memset(username_buf, 0, sizeof(username_buf));
  unsigned username_buf_len = 0;
  
  static_data_block_header.block_len = 0;
  static_data_block_header.block_type = 1;
  static_data_block_header.block_status = v2 ? DB_AUTH_BLOCK_STATUS_OAEP_MASTER :
    (use_oaep ? DB_AUTH_BLOCK_STATUS_OAEP : DB_AUTH_BLOCK_STATUS_PKCS1);
  if(v2) static_data_block_header.version = STATIC_DATA_BLOCK_VERSION_V2;
  
  static_data_block_header.ciphertext_len = rsa_ciphertext_len;
  static_data_block_header.block_len += rsa_ciphertext_len;
  static_data_block_header.block_len += (__ULWORD__)sizeof(hash);

  // 10/25/2026: The encoded name must fit in username_buf
  if(rsa_key_username.is_null() || rsa_key_username.length() > DB_AUTH_MAX_USERNAME_LEN) {
    ERROR_LEVEL = -1;
    err << clear << "The username must be 1 to " << DB_AUTH_MAX_USERNAME_LEN << " characters";
    return ERROR_LEVEL;
  }
  gxsBase64Encode(rsa_key_username.c_str(), username_buf, rsa_key_username.length());
  username_buf_len = strlen(username_buf);
  static_data_block_header.username_len = username_buf_len;
  
  static_data_block.block_header = static_data_block_header;
  static_data_block.rsa_ciphertext.Cat(rsa_ciphertext, rsa_ciphertext_len);
  rv = AES_HMAC(KEY, sizeof(KEY), rsa_ciphertext, rsa_ciphertext_len, hash, sizeof(hash));
  if(rv != AES_NO_ERROR) {
    ERROR_LEVEL = rv;
    err << clear << "Failed to generate HMAC for RSA ciphertext " << AES_err_string(rv);
    return ERROR_LEVEL;
  }

  static_data_block.hmac.Cat(hash, sizeof(hash));
  static_data_block.username = rsa_key_username;
  static_data_block.username_encoded = username_buf;

  static_block_list.Add(static_data_block);

  if(UpdateStaticData() != 0) return -1;
  if(ERROR_LEVEL != 0) return ERROR_LEVEL;

  if(WriteStaticDataArea() != 0) return -1;

  // 10/25/2026: A v2 database MAC covers the auth area
  if(v2 && EPDBSeal(f, ks, err) != 0) {
    ERROR_LEVEL = -1;
    return ERROR_LEVEL;
  }

  return ERROR_LEVEL;
}

#ifdef __ENABLE_SMART_CARD__
int DatabaseUserAuth::AddSmartCardCertToStaticArea(SmartCardOB *sc, int use_cert_file,
						   const MemoryBuffer &secret, const gxString &smartcard_cert_username,
						   int use_oaep)
{
  gxString sbuf;
  gxUINT32 version;
  StaticDataBlockHdr static_data_block_header;
  char username_buf[1024];
  unsigned char ciphertext[8192];
  unsigned ciphertext_len;
  int rv;

  ERROR_LEVEL = 0;
  if(!f) {
    ERROR_LEVEL = -1;
    err << clear << "Error database pointer is null for DB auth";
    return ERROR_LEVEL;
  }
  
  // 10/25/2026: Check the key. For a v2 database the key is a keyset and
  // the new block wraps the master key with OAEP, for v1 it wraps the
  // secret.
  MemoryBuffer ks;
  int aes_error = 0;
  if(EPDBUnlock(f, secret, ks, err, aes_error) != 0) {
    ERROR_LEVEL = aes_error ? aes_error : -1;
    return ERROR_LEVEL;
  }
  int v2 = EPDBIsKeyset(ks);
  DBStringConfig::crypt_key = ks;
  // 11/18/2026: A hybrid (smart card + ML-KEM-1024) user. The card is
  // only read (its cert), no PIN is needed.
  if(!pq_public_file.is_null()) {
    if(smartcard_cert_username.is_null() || smartcard_cert_username.length() > DB_AUTH_MAX_USERNAME_LEN) {
      ERROR_LEVEL = -1;
      err << clear << "The username must be 1 to " << DB_AUTH_MAX_USERNAME_LEN << " characters";
      return ERROR_LEVEL;
    }
    unsigned char r[EPDB_HYBRID_SECRET_LEN], ct[8192];
    unsigned ct_len = 0;
    if(!FC_rand_bytes(r, sizeof(r), 1)) {
      ERROR_LEVEL = -1;
      err << clear << "Random number generator failed";
      return ERROR_LEVEL;
    }
    rv = use_cert_file ?
      SC_cert_file_public_key_encrypt(sc, r, sizeof(r), ct, sizeof(ct), &ct_len, RSA_PKCS1_OAEP_PADDING) :
      SC_public_key_encrypt(sc, r, sizeof(r), ct, sizeof(ct), &ct_len, RSA_PKCS1_OAEP_PADDING);
    if(rv != 0) {
      OPENSSL_cleanse(r, sizeof(r));
      ERROR_LEVEL = rv;
      err << clear << "Smart card cert encrypt error " << sc->err_string << " (the smart card key must be an RSA key)";
      return ERROR_LEVEL;
    }
    if(!epdb_rsa_size_ok(ct_len, err)) {
      OPENSSL_cleanse(r, sizeof(r));
      ERROR_LEVEL = -1;
      return ERROR_LEVEL;
    }
    ERROR_LEVEL = epdb_add_hybrid_block(this, ks, DB_AUTH_BLOCK_TYPE_SMARTCARD_HYBRID, smartcard_cert_username, ct, ct_len, r);
    OPENSSL_cleanse(r, sizeof(r));
    return ERROR_LEVEL;
  }
  MemoryBuffer wrap_secret;
  if(v2) {
    wrap_secret.Cat(EPDBKeysetKey(ks, EPDB_KEY_MASTER), EPDB_V2_KEY_LEN);
    use_oaep = 1;
  }
  else {
    wrap_secret = secret;
  }

  memset(ciphertext, 0, sizeof(ciphertext));

  StaticDataBlock static_data_block;
  unsigned char SALT[AES_MAX_SALT_LEN];
  unsigned char IV[AES_MAX_IV_LEN];
  unsigned char KEY[AES_MAX_KEY_LEN];
  if(AES_init_salt(SALT, sizeof(SALT)) != AES_NO_ERROR) { // 10/25/2026: Check the result
    ERROR_LEVEL = -1;
    err << clear << "Cannot generate a random salt";
    return ERROR_LEVEL;
  }
  
  rv = AES_derive_key((const unsigned char*)wrap_secret.m_buf(), wrap_secret.length(), SALT, sizeof(SALT), KEY, sizeof(KEY), IV, sizeof(IV), 1000);
  if(rv != AES_NO_ERROR) {
    ERROR_LEVEL = rv;
    err << clear << "Failed to generate derived key " << AES_err_string(rv);
    return ERROR_LEVEL;
  }
  MemoryBuffer p_secret;
  p_secret.Cat(SALT, AES_MAX_SALT_LEN);
  p_secret.Cat(wrap_secret.m_buf(), wrap_secret.length());

  if(use_cert_file) {
    rv =  SC_cert_file_public_key_encrypt(sc, p_secret.m_buf(), p_secret.length(), ciphertext, sizeof(ciphertext), &ciphertext_len,
					  use_oaep ? RSA_PKCS1_OAEP_PADDING : SC_RSA_padding);
  }
  else {
    rv =  SC_public_key_encrypt(sc, p_secret.m_buf(), p_secret.length(), ciphertext, sizeof(ciphertext), &ciphertext_len,
				use_oaep ? RSA_PKCS1_OAEP_PADDING : SC_RSA_padding);
  }
  
  if(rv != 0) {
    ERROR_LEVEL = rv;
    err << clear << "Smart card cert encrypt error " << sc->err_string;
    // 10/26/2026: The key is wrapped with RSA, a card key or cert that is
    // not RSA, such as an EC P-256 or P-384 key, fails here
    if(strcmp(sc->err_string, "Public key encrypt failed") == 0) {
      err << " (the smart card key must be an RSA key, EC keys are not supported)";
    }
    return ERROR_LEVEL;
  }
  if(!epdb_rsa_size_ok(ciphertext_len, err)) { // 11/19/2026
    ERROR_LEVEL = -1;
    return ERROR_LEVEL;
  }

  if(LoadStaticDataBlocks() != 0) return -1;
  if(ERROR_LEVEL != 0) return ERROR_LEVEL;

  gxListNode<StaticDataBlock> *ptr = static_block_list.GetHead();

  while(ptr) {
    if((ptr->data.username == smartcard_cert_username) && (EPDBBlockBaseType(ptr->data.block_header.block_type) == 2)) {
      ERROR_LEVEL = 1;
      err << clear << "A smart card cert for username " << ptr->data.username << " already exists";
      return ERROR_LEVEL;
    }
    ptr = ptr->next;
  }

  static_data_block_header.FormatHeader();
  unsigned char hash[AES_MAX_HMAC_LEN];
  memset(username_buf, 0, sizeof(username_buf));
  unsigned username_buf_len = 0;
  
  static_data_block_header.block_len = 0;
  static_data_block_header.block_type = 2;
  static_data_block_header.block_status = v2 ? DB_AUTH_BLOCK_STATUS_OAEP_MASTER :
    (use_oaep ? DB_AUTH_BLOCK_STATUS_OAEP : DB_AUTH_BLOCK_STATUS_PKCS1);
  if(v2) static_data_block_header.version = STATIC_DATA_BLOCK_VERSION_V2;
  
  static_data_block_header.ciphertext_len = ciphertext_len;
  static_data_block_header.block_len += ciphertext_len;
  static_data_block_header.block_len += (__ULWORD__)sizeof(hash);

  // 10/25/2026: The encoded name must fit in username_buf
  if(smartcard_cert_username.is_null() || smartcard_cert_username.length() > DB_AUTH_MAX_USERNAME_LEN) {
    ERROR_LEVEL = -1;
    err << clear << "The username must be 1 to " << DB_AUTH_MAX_USERNAME_LEN << " characters";
    return ERROR_LEVEL;
  }
  gxsBase64Encode(smartcard_cert_username.c_str(), username_buf, smartcard_cert_username.length());
  username_buf_len = strlen(username_buf);
  static_data_block_header.username_len = username_buf_len;
  
  static_data_block.block_header = static_data_block_header;
  static_data_block.rsa_ciphertext.Cat(ciphertext, ciphertext_len);
  rv = AES_HMAC(KEY, sizeof(KEY), ciphertext, ciphertext_len, hash, sizeof(hash));
  if(rv != AES_NO_ERROR) {
    ERROR_LEVEL = rv;
    err << clear << "Failed to generate HMAC for smart card ciphertext " << AES_err_string(rv);
    return ERROR_LEVEL;
  }

  static_data_block.hmac.Cat(hash, sizeof(hash));
  static_data_block.username = smartcard_cert_username;
  static_data_block.username_encoded = username_buf;

  static_block_list.Add(static_data_block);

  if(UpdateStaticData() != 0) return -1;
  if(ERROR_LEVEL != 0) return ERROR_LEVEL;

  if(WriteStaticDataArea() != 0) return -1;

  // 10/25/2026: A v2 database MAC covers the auth area
  if(v2 && EPDBSeal(f, ks, err) != 0) {
    ERROR_LEVEL = -1;
    return ERROR_LEVEL;
  }

  return ERROR_LEVEL;
}
#endif // __ENABLE_SMART_CARD__

#ifdef __ENABLE_SMART_CARD__
// 10/26/2026: See db_auth.h
int EPDBReadSmartCardCertFile(SmartCardOB *sc, const char *fname, gxString &err)
{
  if(SC_read_cert_file(sc, fname) != 0) {
    err << clear << sc->err_string;
    return -1;
  }
  BIO *bio = BIO_new_mem_buf((const void *)sc->cert_file_buf, sc->cert_file_buf_len);
  X509 *x509 = bio ? PEM_read_bio_X509(bio, 0, 0, 0) : 0;
  if(bio) BIO_free(bio);
  if(!x509) {
    // Not PEM, try DER and store it as PEM
    const unsigned char *dp = (const unsigned char *)sc->cert_file_buf;
    x509 = d2i_X509(0, &dp, (long)sc->cert_file_buf_len);
    BIO *out = x509 ? BIO_new(BIO_s_mem()) : 0;
    char *pem = 0;
    long pem_len = 0;
    if(out && PEM_write_bio_X509(out, x509)) pem_len = BIO_get_mem_data(out, &pem);
    memset(sc->cert_file_buf, 0, SC_max_cert_file_len);
    sc->cert_file_buf_len = 0;
    if(!x509 || pem_len <= 0 || pem_len >= (long)SC_max_cert_file_len) {
      if(out) BIO_free(out);
      if(x509) X509_free(x509);
      err << clear << "The smart card cert file " << fname << " is not a PEM or DER X.509 cert";
      return -1;
    }
    memmove(sc->cert_file_buf, pem, pem_len);
    sc->cert_file_buf_len = (unsigned)pem_len;
    BIO_free(out);
  }
  EVP_PKEY *pkey = X509_get0_pubkey(x509);
  int is_rsa = (pkey && EVP_PKEY_base_id(pkey) == EVP_PKEY_RSA);
  X509_free(x509);
  if(!is_rsa) {
    memset(sc->cert_file_buf, 0, SC_max_cert_file_len);
    sc->cert_file_buf_len = 0;
    err << clear << "The smart card cert in " << fname << " does not hold an RSA key, EC keys are not supported";
    return -1;
  }
  return 0;
}
#endif // __ENABLE_SMART_CARD__

int DatabaseUserAuth::DecryptWithRSAKey(char private_key[], unsigned private_key_len,
					const gxString &rsa_key_username, char *passphrase)
{
  ERROR_LEVEL = 0;
  int rv;
  unsigned decrypted_data_len = 0;
  unsigned char rsa_decrypted_message[2048];
  unsigned char hash[AES_MAX_HMAC_LEN];
  unsigned char SALT[AES_MAX_SALT_LEN];
  unsigned char IV[AES_MAX_IV_LEN];
  unsigned char KEY[AES_MAX_KEY_LEN];
  MemoryBuffer aes_file_decrypt_secret;
  
  if(LoadStaticDataBlocks() != 0) return -1;
  if(ERROR_LEVEL != 0) return ERROR_LEVEL;

  // 11/26/2026: An OpenSSH format private key is read here and used as a
  // PEM key in memory, wiped on return. The file is not changed.
  struct WipedBuffer { MemoryBuffer b; ~WipedBuffer() { b.Clear(1); } } ssh_pem;
  if(EPDBIsOpenSSHPrivateKey(private_key, private_key_len)) {
    if(EPDBOpenSSHPrivateKeyToPEM(private_key, private_key_len, passphrase, ssh_pem.b, err) != 0) {
      ERROR_LEVEL = -1;
      return ERROR_LEVEL;
    }
    private_key = (char *)ssh_pem.b.m_buf();
    private_key_len = ssh_pem.b.length();
    passphrase = 0;
  }

  gxListNode<StaticDataBlock> *list_ptr = static_block_list.GetHead();
  if(!list_ptr) {
    ERROR_LEVEL = -1;
    err << clear << "No authorized RSA users found in encrypted DB file";
    return ERROR_LEVEL;
  }
  
  int found_key = 0;
  while(list_ptr) {
    memset(rsa_decrypted_message, 0, sizeof(rsa_decrypted_message));
    memset(hash, 0, sizeof(hash));
    decrypted_data_len = 0;
    if((rsa_key_username == list_ptr->data.username) &&
       (EPDBBlockBaseType(list_ptr->data.block_header.block_type) == DB_AUTH_BLOCK_TYPE_RSA)) { // 11/18/2026: Or hybrid
      found_key = 1;
      break;
    }
    list_ptr = list_ptr->next;
  }

  // 10/25/2026: Blocks are added one per user, so a second block for the
  // same user was inserted into the file. Refuse to pick one.
  if(found_key && CountUserBlocks(rsa_key_username, 1) > 1) {
    ERROR_LEVEL = -1;
    err << clear << "The database has more than one RSA key block for user " << rsa_key_username;
    return ERROR_LEVEL;
  }

  if(!found_key) {
    ERROR_LEVEL = -1;
    err << clear << "The private RSA key provided for user " << rsa_key_username << " does not have access to decrypt the database";
    return ERROR_LEVEL;
  }

  if(EPDBBlockBaseType(list_ptr->data.block_header.block_type) != DB_AUTH_BLOCK_TYPE_RSA) {
    ERROR_LEVEL = -1;
    if(list_ptr->data.block_header.block_type == 2) {
      err << clear << "User " << list_ptr->data.username << " access type is smart card";
    }
    else {
      err << clear << "User " << list_ptr->data.username << " access type is not RSA key";
    }
    return ERROR_LEVEL;
    
  }

  // 11/18/2026: A hybrid user: the RSA key gives r, the ML-KEM key the rest
  if(EPDBBlockIsHybrid(list_ptr->data.block_header.block_type)) {
    if(pq_key_file.is_null()) {
      ERROR_LEVEL = -1;
      err << clear << "User " << rsa_key_username << " is a quantum-resistant (RSA key + ML-KEM-1024) user, "
	  << "give the user's ML-KEM key file with --pq-key";
      return ERROR_LEVEL;
    }
    const unsigned char *ct_rsa = 0, *ct_kem = 0, *wrapped = 0;
    unsigned ct_rsa_len = 0, wrapped_len = 0;
    if(epdb_hybrid_parse(list_ptr->data, ct_rsa, ct_rsa_len, ct_kem, wrapped, wrapped_len) != 0) {
      ERROR_LEVEL = -1;
      err << clear << "Invalid hybrid block for user " << rsa_key_username;
      return ERROR_LEVEL;
    }
    rv = RSA_private_key_decrypt((const unsigned char *)private_key, private_key_len, ct_rsa, ct_rsa_len,
				 rsa_decrypted_message, sizeof(rsa_decrypted_message), &decrypted_data_len,
				 RSA_PKCS1_OAEP_PADDING, passphrase);
    if(rv != RSA_NO_ERROR || decrypted_data_len != EPDB_HYBRID_SECRET_LEN) {
      OPENSSL_cleanse(rsa_decrypted_message, sizeof(rsa_decrypted_message));
      ERROR_LEVEL = (rv != RSA_NO_ERROR) ? rv : -1;
      err << clear << "RSA private key decrypt failed " << ((rv != RSA_NO_ERROR) ? RSA_err_string(rv) : "(bad length)");
      return ERROR_LEVEL;
    }
    MemoryBuffer keyset;
    int hrv = epdb_hybrid_open(this, list_ptr->data, rsa_decrypted_message, keyset);
    OPENSSL_cleanse(rsa_decrypted_message, sizeof(rsa_decrypted_message));
    if(hrv != 0) {
      ERROR_LEVEL = -1;
      return ERROR_LEVEL;
    }
    DBStringConfig::crypt_key = keyset;
    keyset.Clear(1);
    return ERROR_LEVEL;
  }

  // 11/19/2026: A block from before 2026.101 (PKCS#1 v1.5 padding) cannot
  // be decrypted in FIPS mode: the FIPS providers of RHEL 9 and 10 refuse
  // PKCS#1 v1.5 RSA decryption
  if(FC_fips_mode() && list_ptr->data.block_header.block_status == DB_AUTH_BLOCK_STATUS_PKCS1) {
    ERROR_LEVEL = -1;
    err << clear << "The RSA key block of user " << rsa_key_username << " uses PKCS#1 v1.5 padding (added before "
	<< "2026.101), which FIPS mode does not allow. Open the database with the password or with --no-fips, "
	<< "and rekey it (--rekey) to rewrap the user with OAEP";
    return ERROR_LEVEL;
  }
  rv = RSA_private_key_decrypt((const unsigned char *)private_key, private_key_len,
			       list_ptr->data.rsa_ciphertext.m_buf(), list_ptr->data.rsa_ciphertext.length(),
			       rsa_decrypted_message, sizeof(rsa_decrypted_message), &decrypted_data_len,
			       ((list_ptr->data.block_header.block_status == DB_AUTH_BLOCK_STATUS_OAEP) ||
			       (list_ptr->data.block_header.block_status == DB_AUTH_BLOCK_STATUS_OAEP_MASTER)) ?
			       RSA_PKCS1_OAEP_PADDING : RSA_padding, passphrase);
  if(rv != RSA_NO_ERROR) {
    ERROR_LEVEL = rv;
    err << clear << "RSA private key decrypt failed " << RSA_err_string(rv);
    return ERROR_LEVEL;
  }

  // 10/25/2026: The plaintext must hold the salt and a secret. A shorter
  // plaintext made the length below wrap to about 4 GB.
  if((decrypted_data_len < (AES_MAX_SALT_LEN + AES_MIN_SECRET_LEN)) ||
     (decrypted_data_len > sizeof(rsa_decrypted_message))) {
    OPENSSL_cleanse(rsa_decrypted_message, sizeof(rsa_decrypted_message));
    ERROR_LEVEL = -1;
    err << clear << "Invalid decrypted key length for user " << rsa_key_username;
    return ERROR_LEVEL;
  }
  memmove(SALT, rsa_decrypted_message, AES_MAX_SALT_LEN);
  aes_file_decrypt_secret.Clear(1);
  aes_file_decrypt_secret.Cat(rsa_decrypted_message+AES_MAX_SALT_LEN, (decrypted_data_len-AES_MAX_SALT_LEN));
     
  rv = AES_derive_key((const unsigned char*)aes_file_decrypt_secret.m_buf(), aes_file_decrypt_secret.length(),
		      SALT, sizeof(SALT), KEY, sizeof(KEY), IV, sizeof(IV), 1000);
  if(rv != AES_NO_ERROR) {
    ERROR_LEVEL = rv;
    aes_file_decrypt_secret.Clear(1);
    err << clear << "Failed to generate derived key " << AES_err_string(rv);
    return ERROR_LEVEL;
  }
      
  rv = AES_HMAC(KEY, sizeof(KEY), list_ptr->data.rsa_ciphertext.m_buf(), list_ptr->data.rsa_ciphertext.length(), hash, sizeof(hash));
  if(rv != AES_NO_ERROR) {
    ERROR_LEVEL = rv;
    aes_file_decrypt_secret.Clear(1);
    err << clear << "Failed to generate HMAC for RSA ciphertext " << AES_err_string(rv);
    return ERROR_LEVEL;
  }
  if(CRYPTO_memcmp(hash, list_ptr->data.hmac.m_buf(), sizeof(hash)) != 0) { // 10/25/2026: Constant time
    ERROR_LEVEL = -1;
    aes_file_decrypt_secret.Clear(1);
    err << clear << "Message authentication failed bad HMAC for RSA ciphertext";
    return ERROR_LEVEL;
  }

  // 10/25/2026: Check the recovered key decrypts the database. The block
  // HMAC is keyed from the key in the block, so it does not show the
  // block was made by someone who knew the database key.
  // 10/25/2026: A v1 block holds the database secret, which gives the
  // v1 key or, through PBKDF2, the v2 keyset. A block added to a v2
  // database holds the v2 master key.
  MemoryBuffer keyset;
  if(UnlockFromBlock(list_ptr->data.block_header.block_status, aes_file_decrypt_secret, keyset) != 0) {
    ERROR_LEVEL = -1;
    aes_file_decrypt_secret.Clear(1);
    err << " (the RSA key block for user " << rsa_key_username << " does not hold this database's key)";
    return ERROR_LEVEL;
  }

  DBStringConfig::crypt_key = keyset;
  keyset.Clear(1);
  aes_file_decrypt_secret.Clear(1);
  
  return ERROR_LEVEL;
}

#ifdef __ENABLE_SMART_CARD__
int DatabaseUserAuth::DecryptWithSmartcard(SmartCardOB *sc, const gxString &smartcard_cert_username)
{
  ERROR_LEVEL = 0;
  int rv;
  unsigned decrypted_data_len = 0;
  unsigned char rsa_decrypted_message[2048];
  unsigned char hash[AES_MAX_HMAC_LEN];
  unsigned char SALT[AES_MAX_SALT_LEN];
  unsigned char IV[AES_MAX_IV_LEN];
  unsigned char KEY[AES_MAX_KEY_LEN];
  MemoryBuffer aes_file_decrypt_secret;
  
  if(LoadStaticDataBlocks() != 0) return -1;
  if(ERROR_LEVEL != 0) return ERROR_LEVEL;

  gxListNode<StaticDataBlock> *list_ptr = static_block_list.GetHead();
  if(!list_ptr) {
    ERROR_LEVEL = -1;
    err << clear << "No authorized smartcard users found in encrypted DB file";
    return ERROR_LEVEL;
  }

  int found_key = 0;
  while(list_ptr) {
    memset(rsa_decrypted_message, 0, sizeof(rsa_decrypted_message));
    memset(hash, 0, sizeof(hash));
    decrypted_data_len = 0;
    if((smartcard_cert_username == list_ptr->data.username) &&
       (EPDBBlockBaseType(list_ptr->data.block_header.block_type) == DB_AUTH_BLOCK_TYPE_SMARTCARD)) { // 11/18/2026: Or hybrid
     found_key = 1;
      break;
    }
    list_ptr = list_ptr->next;
  }

  // 10/25/2026: Refuse a second block for the same user
  if(found_key && CountUserBlocks(smartcard_cert_username, 2) > 1) {
    ERROR_LEVEL = -1;
    err << clear << "The database has more than one smart card block for user " << smartcard_cert_username;
    return ERROR_LEVEL;
  }

  if(!found_key) {
    ERROR_LEVEL = -1;
    err << clear << "The smart card provided for user " << smartcard_cert_username << " does not have access to decrypt the database";
    return ERROR_LEVEL;
  }
  
  if(EPDBBlockBaseType(list_ptr->data.block_header.block_type) != DB_AUTH_BLOCK_TYPE_SMARTCARD) {
    ERROR_LEVEL = -1;
    if(list_ptr->data.block_header.block_type == 1) {
      err << clear << "User " << list_ptr->data.username << " access type is RSA key";
    }
    else {
      err << clear << "User " << list_ptr->data.username << " access type is not smart card";
    }
    return ERROR_LEVEL; // 10/25/2026: Was missing
  }
  
  // 11/18/2026: A hybrid user: the card gives r, the ML-KEM key the rest.
  // The ML-KEM key is loaded before the card is used, so a missing or
  // wrong key file never costs a PIN try.
  if(EPDBBlockIsHybrid(list_ptr->data.block_header.block_type)) {
    if(pq_key_file.is_null()) {
      ERROR_LEVEL = -1;
      err << clear << "User " << smartcard_cert_username << " is a quantum-resistant (Smart Card + ML-KEM-1024) user, "
	  << "give the user's ML-KEM key file with --pq-key";
      return ERROR_LEVEL;
    }
    if(LoadPQPrivateKey() != 0) {
      ERROR_LEVEL = -1;
      return ERROR_LEVEL;
    }
    const unsigned char *ct_rsa = 0, *ct_kem = 0, *wrapped = 0;
    unsigned ct_rsa_len = 0, wrapped_len = 0;
    if(epdb_hybrid_parse(list_ptr->data, ct_rsa, ct_rsa_len, ct_kem, wrapped, wrapped_len) != 0) {
      ERROR_LEVEL = -1;
      err << clear << "Invalid hybrid block for user " << smartcard_cert_username;
      return ERROR_LEVEL;
    }
    rv = SC_private_key_decrypt(sc, (unsigned char *)ct_rsa, ct_rsa_len, rsa_decrypted_message, sizeof(rsa_decrypted_message),
				&decrypted_data_len, RSA_PKCS1_OAEP_PADDING);
    if(rv != 0 || decrypted_data_len != EPDB_HYBRID_SECRET_LEN) {
      OPENSSL_cleanse(rsa_decrypted_message, sizeof(rsa_decrypted_message));
      ERROR_LEVEL = rv ? rv : -1;
      err << clear << "Smart card private key decrypt failed for cert ID " << sc->cert_id << " " << sc->err_string;
      return ERROR_LEVEL;
    }
    MemoryBuffer keyset;
    int hrv = epdb_hybrid_open(this, list_ptr->data, rsa_decrypted_message, keyset);
    OPENSSL_cleanse(rsa_decrypted_message, sizeof(rsa_decrypted_message));
    if(hrv != 0) {
      ERROR_LEVEL = -1;
      return ERROR_LEVEL;
    }
    DBStringConfig::crypt_key = keyset;
    keyset.Clear(1);
    return ERROR_LEVEL;
  }

  // 11/19/2026: PKCS#1 v1.5 blocks (before 2026.101) are not allowed in
  // FIPS mode; checked before the card is used, so no PIN try is spent
  if(FC_fips_mode() && list_ptr->data.block_header.block_status == DB_AUTH_BLOCK_STATUS_PKCS1) {
    ERROR_LEVEL = -1;
    err << clear << "The smart card block of user " << smartcard_cert_username << " uses PKCS#1 v1.5 padding (added "
	<< "before 2026.101), which FIPS mode does not allow. Open the database with the password or with --no-fips, "
	<< "and rekey it (--rekey) to rewrap the user with OAEP";
    return ERROR_LEVEL;
  }
  rv = SC_private_key_decrypt(sc, list_ptr->data.rsa_ciphertext.m_buf(), list_ptr->data.rsa_ciphertext.length(),
			      rsa_decrypted_message, sizeof(rsa_decrypted_message), &decrypted_data_len,
			      ((list_ptr->data.block_header.block_status == DB_AUTH_BLOCK_STATUS_OAEP) ||
			       (list_ptr->data.block_header.block_status == DB_AUTH_BLOCK_STATUS_OAEP_MASTER)) ?
			      RSA_PKCS1_OAEP_PADDING : SC_RSA_padding);
  if(rv != 0) {
    ERROR_LEVEL = rv;
    err << clear << "Smart card private key decrypt failed for cert ID " << sc->cert_id << " " << sc->err_string;
    return ERROR_LEVEL;
  }
  
  // 10/25/2026: The plaintext must hold the salt and a secret. A shorter
  // plaintext made the length below wrap to about 4 GB.
  if((decrypted_data_len < (AES_MAX_SALT_LEN + AES_MIN_SECRET_LEN)) ||
     (decrypted_data_len > sizeof(rsa_decrypted_message))) {
    OPENSSL_cleanse(rsa_decrypted_message, sizeof(rsa_decrypted_message));
    ERROR_LEVEL = -1;
    err << clear << "Invalid decrypted key length for user " << smartcard_cert_username;
    return ERROR_LEVEL;
  }
  memmove(SALT, rsa_decrypted_message, AES_MAX_SALT_LEN);
  aes_file_decrypt_secret.Clear(1);
  aes_file_decrypt_secret.Cat(rsa_decrypted_message+AES_MAX_SALT_LEN, (decrypted_data_len-AES_MAX_SALT_LEN));
  
  rv = AES_derive_key((const unsigned char*)aes_file_decrypt_secret.m_buf(), aes_file_decrypt_secret.length(),
		      SALT, sizeof(SALT), KEY, sizeof(KEY), IV, sizeof(IV), 1000);
  if(rv != AES_NO_ERROR) {
    ERROR_LEVEL = rv;
    aes_file_decrypt_secret.Clear(1);
    err << clear << "Failed to generate derived key " << AES_err_string(rv);
    return rv;
  }
  
  rv = AES_HMAC(KEY, sizeof(KEY), list_ptr->data.rsa_ciphertext.m_buf(), list_ptr->data.rsa_ciphertext.length(), hash, sizeof(hash));
  if(rv != AES_NO_ERROR) {
    ERROR_LEVEL = rv;
    aes_file_decrypt_secret.Clear(1);
    err << clear << "Failed to generate HMAC for smart card ciphertext " << AES_err_string(rv);
    return ERROR_LEVEL;
  }
  if(CRYPTO_memcmp(hash, list_ptr->data.hmac.m_buf(), sizeof(hash)) != 0) { // 10/25/2026: Constant time
    ERROR_LEVEL = -1;
    aes_file_decrypt_secret.Clear(1);
    err << clear << "Message authentication failed bad HMAC for smart card ciphertext";
    return ERROR_LEVEL;
  }
  
  // 10/25/2026: Check the recovered key decrypts the database
  MemoryBuffer keyset;
  if(UnlockFromBlock(list_ptr->data.block_header.block_status, aes_file_decrypt_secret, keyset) != 0) {
    ERROR_LEVEL = -1;
    aes_file_decrypt_secret.Clear(1);
    err << " (the smart card block for user " << smartcard_cert_username << " does not hold this database's key)";
    return ERROR_LEVEL;
  }

  DBStringConfig::crypt_key = keyset;
  keyset.Clear(1);

  aes_file_decrypt_secret.Clear(1);
  return ERROR_LEVEL;
}
#endif // __ENABLE_SMART_CARD__

int DatabaseUserAuth::UnlockFromBlock(gxUINT32 block_status, const MemoryBuffer &block_secret,
				      MemoryBuffer &keyset)
// 10/25/2026: Gets the database key from the secret recovered from a
// user block and checks it. Returns 0 if successful.
{
  if(block_status == DB_AUTH_BLOCK_STATUS_OAEP_MASTER) {
    MemoryBuffer &s = (MemoryBuffer &)block_secret;
    if(s.length() != EPDB_V2_KEY_LEN) {
      err << clear << "The user block has a bad key length";
      return -1;
    }
    return EPDBUnlockMaster(f, (const unsigned char *)s.m_buf(), keyset, err);
  }
  int aes_error = 0;
  return EPDBUnlock(f, block_secret, keyset, err, aes_error);
}

int DatabaseUserAuth::CountUserBlocks(const gxString &username, gxUINT32 block_type)
// 10/25/2026: Number of loaded static area blocks for a user and type
{
  int count = 0;
  gxListNode<StaticDataBlock> *ptr = static_block_list.GetHead();
  while(ptr) {
    // 11/18/2026: A plain and a hybrid block of the same kind count as one kind
    if((ptr->data.username == username) &&
       (EPDBBlockBaseType(ptr->data.block_header.block_type) == EPDBBlockBaseType(block_type))) count++;
    ptr = ptr->next;
  }
  return count;
}

// --------------------------------------------------------------
// 10/25/2026: Database format v2, see db_auth.h
// --------------------------------------------------------------
static const unsigned char EPDB_V2_MAGIC[8] = { 'E', 'P', 'D', 'B', 'V', '2', 0x1A, 0x01 };
static const unsigned char EPDB_KEYSET_MAGIC[8] = { 'E', 'P', 'D', 'B', 'K', 'E', 'Y', '2' };
static const unsigned char EPDB_FIELD_MAGIC[4] = { 'E', 'P', '2', 0x01 };
static const char *EPDB_LABELS[5] = {
  0, // The master key is not derived
  "EPDB v2 field encryption",
  "EPDB v2 field MAC",
  "EPDB v2 key check",
  "EPDB v2 database MAC"
};
static const char *EPDB_LABEL_KEY_CHECK = "EPDB v2 key check value";
static const char *EPDB_LABEL_FIELD_TAG = "EPDB v2 field";
static const char *EPDB_LABEL_DB_MAC = "EPDB v2 database";

static void epdb_put32(unsigned char *p, unsigned v)
{
  p[0] = (unsigned char)(v & 0xFF); p[1] = (unsigned char)((v >> 8) & 0xFF);
  p[2] = (unsigned char)((v >> 16) & 0xFF); p[3] = (unsigned char)((v >> 24) & 0xFF);
}

static unsigned epdb_get32(const unsigned char *p)
{
  return (unsigned)p[0] | ((unsigned)p[1] << 8) | ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24);
}

static void epdb_put64(unsigned char *p, FAU_t v)
{
  unsigned long long u = (unsigned long long)v;
  for(int i = 0; i < 8; i++) p[i] = (unsigned char)((u >> (8*i)) & 0xFF);
}

static FAU_t epdb_header_address(gxDatabase *f)
{
  return (FAU_t)f->FileHeaderSize() + (FAU_t)EPDB_V2_HEADER_OFFSET;
}

int EPDBIsKeyset(const MemoryBuffer &key)
{
  MemoryBuffer &k = (MemoryBuffer &)key;
  return (k.length() == EPDB_V2_KEYSET_LEN) &&
    (memcmp(k.m_buf(), EPDB_KEYSET_MAGIC, sizeof(EPDB_KEYSET_MAGIC)) == 0);
}

const unsigned char *EPDBKeysetKey(const MemoryBuffer &keyset, int which)
{
  MemoryBuffer &k = (MemoryBuffer &)keyset;
  return (const unsigned char *)k.m_buf() + 8 + (which * EPDB_V2_KEY_LEN);
}

const unsigned char *EPDBKeysetID(const MemoryBuffer &keyset)
{
  MemoryBuffer &k = (MemoryBuffer &)keyset;
  return (const unsigned char *)k.m_buf() + 8 + (5 * EPDB_V2_KEY_LEN);
}

int EPDBReadHeader(gxDatabase *f, unsigned char hdr[EPDB_V2_HEADER_LEN])
// Returns 1 if the file has a v2 header, 0 if it does not and -1 if the
// header area cannot be read.
{
  if(!f) return -1;
  if(f->Read(hdr, EPDB_V2_HEADER_LEN, epdb_header_address(f)) != gxDBASE_NO_ERROR) return -1;
  return memcmp(hdr, EPDB_V2_MAGIC, sizeof(EPDB_V2_MAGIC)) == 0 ? 1 : 0;
}

int EPDBIsV2(gxDatabase *f)
{
  unsigned char hdr[EPDB_V2_HEADER_LEN];
  return EPDBReadHeader(f, hdr) == 1;
}

static int epdb_check_header(const unsigned char hdr[EPDB_V2_HEADER_LEN], gxString &err)
{
  if(epdb_get32(hdr+8) != EPDB_V2_FORMAT_VERSION) {
    err << clear << "Unsupported database format version " << epdb_get32(hdr+8)
	<< ", this program needs a newer version";
    return -1;
  }
  if(epdb_get32(hdr+12) != EPDB_V2_HEADER_LEN || epdb_get32(hdr+16) != EPDB_V2_KDF_PBKDF2_SHA256 ||
     epdb_get32(hdr+20) < EPDB_V2_MIN_ITERATIONS || epdb_get32(hdr+20) > EPDB_V2_MAX_ITERATIONS) {
    err << clear << "The database v2 header is damaged";
    return -1;
  }
  return 0;
}

static int epdb_hmac(const unsigned char *key, const char *label,
		     const unsigned char *a, unsigned a_len,
		     const unsigned char *b, unsigned b_len,
		     unsigned char out[EPDB_V2_MAC_LEN])
{
  AES_hmac_ctx *h = AES_hmac_new(key, EPDB_V2_KEY_LEN);
  if(!h) return 0;
  int ok = AES_hmac_update(h, (const unsigned char *)label, strlen(label) + 1);
  if(ok && a_len) ok = AES_hmac_update(h, a, a_len);
  if(ok && b_len) ok = AES_hmac_update(h, b, b_len);
  if(ok) ok = AES_hmac_final(h, out, EPDB_V2_MAC_LEN);
  AES_hmac_free(h);
  return ok;
}

int EPDBKeysetFromMaster(const unsigned char master[EPDB_V2_KEY_LEN],
			 const unsigned char db_id[EPDB_V2_ID_LEN], MemoryBuffer &keyset)
// Returns 1 if successful
{
  unsigned char k[EPDB_V2_KEYSET_LEN];
  memmove(k, EPDB_KEYSET_MAGIC, 8);
  memmove(k+8, master, EPDB_V2_KEY_LEN);
  int ok = 1;
  for(int i = EPDB_KEY_FIELD_ENC; ok && i <= EPDB_KEY_DB_MAC; i++) {
    ok = FC_kbkdf_sha256(master, EPDB_LABELS[i], db_id, EPDB_V2_ID_LEN, k + 8 + (i * EPDB_V2_KEY_LEN));
  }
  memmove(k + 8 + (5 * EPDB_V2_KEY_LEN), db_id, EPDB_V2_ID_LEN);
  keyset.Clear(1);
  if(ok) keyset.Cat(k, sizeof(k));
  OPENSSL_cleanse(k, sizeof(k));
  return ok;
}

static int epdb_check_keyset(const unsigned char hdr[EPDB_V2_HEADER_LEN], const MemoryBuffer &keyset,
			     gxString &err)
// Checks the key check value and database ID of the header
{
  unsigned char kcv[EPDB_V2_MAC_LEN];
  if(memcmp(EPDBKeysetID(keyset), hdr+64, EPDB_V2_ID_LEN) != 0) {
    err << clear << "The key is for a different database";
    return -1;
  }
  if(!epdb_hmac(EPDBKeysetKey(keyset, EPDB_KEY_CHECK), EPDB_LABEL_KEY_CHECK,
		hdr+64, EPDB_V2_ID_LEN, 0, 0, kcv)) {
    err << clear << "Cannot compute the key check value";
    return -1;
  }
  int rv = CRYPTO_memcmp(kcv, hdr+80, sizeof(kcv)) == 0 ? 0 : -1;
  if(rv != 0) err << clear << "The password or key is not correct for this database";
  OPENSSL_cleanse(kcv, sizeof(kcv));
  return rv;
}

int EPDBUnlockMaster(gxDatabase *f, const unsigned char master[EPDB_V2_KEY_LEN],
		     MemoryBuffer &keyset, gxString &err)
// Builds the keyset of a v2 database from its master key. Returns 0 if
// the key is correct.
{
  unsigned char hdr[EPDB_V2_HEADER_LEN];
  if(EPDBReadHeader(f, hdr) != 1) {
    err << clear << "The database is not a v2 database";
    return -1;
  }
  if(epdb_check_header(hdr, err) != 0) return -1;
  if(!EPDBKeysetFromMaster(master, hdr+64, keyset)) {
    err << clear << "Cannot derive the database keys";
    return -1;
  }
  if(epdb_check_keyset(hdr, keyset, err) != 0) {
    keyset.Clear(1);
    return -1;
  }
  int aes_error = 0;
  if(VerifyDatabaseKey(f, keyset, err, aes_error) != 0) {
    keyset.Clear(1);
    return -1;
  }
  return 0;
}

int EPDBUnlock(gxDatabase *f, const MemoryBuffer &secret, MemoryBuffer &keyset,
	       gxString &err, int &aes_error)
// Checks the secret (password, key file or the secret from a v1 RSA or
// smart card block) or keyset against the database and returns the key
// to use: the secret itself for a v1 database or the keyset for a v2
// database. Returns 0 if successful.
{
  aes_error = AES_NO_ERROR;
  err.Clear();
  unsigned char hdr[EPDB_V2_HEADER_LEN];
  int v2 = EPDBReadHeader(f, hdr);
  if(v2 < 0) {
    err << clear << "Error reading the database config area";
    return -1;
  }
  if(!v2) {
    if(EPDBIsKeyset(secret)) {
      err << clear << "The database is not a v2 database";
      return -1;
    }
    keyset = secret;
    return VerifyDatabaseKey(f, keyset, err, aes_error);
  }
  if(epdb_check_header(hdr, err) != 0) return -1;
  if(EPDBIsKeyset(secret)) {
    keyset = secret;
  }
  else {
    MemoryBuffer &s = (MemoryBuffer &)secret;
    unsigned char master[EPDB_V2_KEY_LEN];
    if(!FC_pbkdf2_sha256((const unsigned char *)s.m_buf(), s.length(), hdr+32, EPDB_V2_SALT_LEN,
			 epdb_get32(hdr+20), master, sizeof(master))) {
      err << clear << "Cannot derive the database key";
      return -1;
    }
    int ok = EPDBKeysetFromMaster(master, hdr+64, keyset);
    OPENSSL_cleanse(master, sizeof(master));
    if(!ok) {
      err << clear << "Cannot derive the database keys";
      return -1;
    }
  }
  if(epdb_check_keyset(hdr, keyset, err) != 0) {
    aes_error = AES_ERROR_AUTH_FAILED;
    keyset.Clear(1);
    return -1;
  }
  if(VerifyDatabaseKey(f, keyset, err, aes_error) != 0) {
    keyset.Clear(1);
    return -1;
  }
  return 0;
}

int EPDBInitV2(gxDatabase *f, const MemoryBuffer &secret, MemoryBuffer &keyset, gxString &err)
// Writes a new v2 header with a random salt and database ID and returns
// the keyset for the secret. The database MAC is set by EPDBSeal().
// Returns 0 if successful.
{
  EPDBSave save(f); // 10/31/2026: Crash-safe save, see epdb_journal.h
  MemoryBuffer &s = (MemoryBuffer &)secret;
  if(s.length() < AES_MIN_SECRET_LEN) {
    err << clear << "The password or key is too short";
    return -1;
  }
  unsigned char hdr[EPDB_V2_HEADER_LEN];
  memset(hdr, 0, sizeof(hdr));
  memmove(hdr, EPDB_V2_MAGIC, sizeof(EPDB_V2_MAGIC));
  epdb_put32(hdr+8, EPDB_V2_FORMAT_VERSION);
  epdb_put32(hdr+12, EPDB_V2_HEADER_LEN);
  epdb_put32(hdr+16, EPDB_V2_KDF_PBKDF2_SHA256);
  epdb_put32(hdr+20, EPDB_V2_ITERATIONS);
  if(!FC_rand_bytes(hdr+32, EPDB_V2_SALT_LEN, 0) || !FC_rand_bytes(hdr+64, EPDB_V2_ID_LEN, 0)) {
    err << clear << "Cannot generate random data";
    return -1;
  }
  unsigned char master[EPDB_V2_KEY_LEN];
  int ok = FC_pbkdf2_sha256((const unsigned char *)s.m_buf(), s.length(), hdr+32, EPDB_V2_SALT_LEN,
			    EPDB_V2_ITERATIONS, master, sizeof(master));
  if(ok) ok = EPDBKeysetFromMaster(master, hdr+64, keyset);
  OPENSSL_cleanse(master, sizeof(master));
  if(ok) ok = epdb_hmac(EPDBKeysetKey(keyset, EPDB_KEY_CHECK), EPDB_LABEL_KEY_CHECK,
			hdr+64, EPDB_V2_ID_LEN, 0, 0, hdr+80);
  if(!ok) {
    keyset.Clear(1);
    err << clear << "Cannot derive the database keys";
    return -1;
  }
  if(f->Write(hdr, sizeof(hdr), epdb_header_address(f)) != gxDBASE_NO_ERROR) {
    keyset.Clear(1);
    err << clear << "Cannot write the database v2 header";
    return -1;
  }
  return 0;
}

int EPDBEncryptField(const MemoryBuffer &keyset, const unsigned char *in, unsigned in_len,
		     unsigned char *out, unsigned out_size, unsigned *out_len)
// Encrypts a field: magic, IV, AES-256-CBC ciphertext and an HMAC-SHA256
// tag over the IV and ciphertext. Returns an AES error code.
{
  *(out_len) = 0;
  unsigned ct_max = in_len + 16;
  if(out_size < sizeof(EPDB_FIELD_MAGIC) + 16 + ct_max + EPDB_V2_MAC_LEN) return AES_ERROR_BUFFER_OVERFLOW;
  unsigned char *iv = out + sizeof(EPDB_FIELD_MAGIC);
  unsigned char *ct = iv + 16;
  memmove(out, EPDB_FIELD_MAGIC, sizeof(EPDB_FIELD_MAGIC));
  if(!FC_rand_bytes(iv, 16, 0)) return AES_ERROR_SALT_INIT_FAILED;
  unsigned ct_len = 0;
  if(!FC_aes256_cbc(1, EPDBKeysetKey(keyset, EPDB_KEY_FIELD_ENC), iv, in, in_len, ct, &ct_len)) {
    return AES_ERROR_EVP_ENCRYPT_CIPHER_FINAL;
  }
  if(!epdb_hmac(EPDBKeysetKey(keyset, EPDB_KEY_FIELD_MAC), EPDB_LABEL_FIELD_TAG,
		iv, 16 + ct_len, 0, 0, ct + ct_len)) {
    return AES_ERROR_HMAC_FINAL_FAILED;
  }
  *(out_len) = sizeof(EPDB_FIELD_MAGIC) + 16 + ct_len + EPDB_V2_MAC_LEN;
  return AES_NO_ERROR;
}

int EPDBDecryptField(const MemoryBuffer &keyset, const unsigned char *in, unsigned in_len,
		     unsigned char *out, unsigned out_size, unsigned *out_len)
// Checks the tag in constant time and decrypts a field. Returns an AES
// error code.
{
  *(out_len) = 0;
  const unsigned overhead = sizeof(EPDB_FIELD_MAGIC) + 16 + EPDB_V2_MAC_LEN;
  if(in_len < overhead + 16 || ((in_len - overhead) % 16) != 0) return AES_ERROR_BAD_BUFFER_LEN;
  if(memcmp(in, EPDB_FIELD_MAGIC, sizeof(EPDB_FIELD_MAGIC)) != 0) return AES_ERROR_BAD_MODE;
  const unsigned char *iv = in + sizeof(EPDB_FIELD_MAGIC);
  unsigned ct_len = in_len - overhead;
  const unsigned char *ct = iv + 16;
  unsigned char tag[EPDB_V2_MAC_LEN];
  if(!epdb_hmac(EPDBKeysetKey(keyset, EPDB_KEY_FIELD_MAC), EPDB_LABEL_FIELD_TAG,
		iv, 16 + ct_len, 0, 0, tag)) {
    return AES_ERROR_HMAC_FINAL_FAILED;
  }
  if(CRYPTO_memcmp(tag, ct + ct_len, sizeof(tag)) != 0) return AES_ERROR_AUTH_FAILED;
  if(out_size < ct_len + 16) return AES_ERROR_BUFFER_OVERFLOW;
  if(!FC_aes256_cbc(0, EPDBKeysetKey(keyset, EPDB_KEY_FIELD_ENC), iv, ct, ct_len, out, out_len)) {
    OPENSSL_cleanse(out, out_size);
    *(out_len) = 0;
    return AES_ERROR_AUTH_FAILED;
  }
  return AES_NO_ERROR;
}

// Walks the InfoHog objects in a data file in file order. For each
// object calls visit() with the block address and the raw member count
// and members. Returns 0 if successful.
typedef int (*EPDBObjectVisit)(void *data, FAU_t block_address, FAU_t object_address,
			       const unsigned char *members, unsigned members_len);

static int epdb_walk_objects(gxDatabase *f, EPDBObjectVisit visit, void *data, gxString &err)
{
  FAU_t eof = f->GetEOF();
  FAU_t hdr_size = (FAU_t)f->BlockHeaderSize();
  FAU_t addr = f->FindFirstBlock((FAU_t)0);
  gxBlockHeader blk;
  gxObjectHeader oh;
  while(addr != (FAU_t)0 && (addr + hdr_size) < eof) {
    if(f->Read(&blk, sizeof(gxBlockHeader), addr) != gxDBASE_NO_ERROR) {
      err << clear << "Error reading a database block";
      return -1;
    }
    if(blk.block_check_word != gxCheckWord) {
      addr++; // Search for the next block
      continue;
    }
    FAU_t block_len = (FAU_t)(__ULWORD__)blk.block_length;
    if(block_len < hdr_size || (addr + block_len) > eof) {
      err << clear << "A database block length is damaged";
      return -1;
    }
    if((__SBYTE__)blk.block_status == gxNormalBlock) {
      FAU_t oa = addr + hdr_size;
      if(f->Read(&oh, sizeof(gxObjectHeader), oa) != gxDBASE_NO_ERROR) {
	err << clear << "Error reading a database object header";
	return -1;
      }
      if(oh.ClassID == ClassInfoHogID) {
	// The members are inside the block: count, then length and bytes
	FAU_t start = oa + sizeof(gxObjectHeader);
	FAU_t avail = (addr + block_len) - start;
	if(avail < 4 || avail > (FAU_t)(1024*1024)) {
	  err << clear << "A database object is damaged";
	  return -1;
	}
	unsigned char *buf = new unsigned char[(unsigned)avail];
	if(f->Read(buf, (__ULWORD__)avail, start) != gxDBASE_NO_ERROR) {
	  delete[] buf;
	  err << clear << "Error reading a database object";
	  return -1;
	}
	// Find the used length: count, then for each member length and bytes
	unsigned num = epdb_get32(buf), pos = 4;
	int bad = (num == 0 || num > InfoHogMaxMembers);
	for(unsigned i = 0; !bad && i < num; i++) {
	  if(pos + 4 > (unsigned)avail) { bad = 1; break; }
	  unsigned len = epdb_get32(buf+pos);
	  pos += 4;
	  if(len > (unsigned)avail - pos) { bad = 1; break; }
	  pos += len;
	}
	int rv = bad ? -1 : (*visit)(data, addr, oa, buf, pos);
	OPENSSL_cleanse(buf, (unsigned)avail);
	delete[] buf;
	if(bad) {
	  err << clear << "A database object is damaged";
	  return -1;
	}
	if(rv != 0) return rv;
      }
    }
    addr += block_len;
  }
  return 0;
}

static int epdb_mac_visit(void *data, FAU_t block_address, FAU_t, const unsigned char *members,
			  unsigned members_len)
{
  AES_hmac_ctx *h = (AES_hmac_ctx *)data;
  unsigned char a[8];
  epdb_put64(a, block_address);
  if(!AES_hmac_update(h, a, sizeof(a))) return -1;
  // Members as stored: count, then for each member its length and bytes.
  // Adding the member number to each binds the bytes to their column.
  unsigned num = epdb_get32(members), pos = 4;
  unsigned char n[4];
  if(!AES_hmac_update(h, members, 4)) return -1;
  for(unsigned i = 0; i < num; i++) {
    unsigned len = epdb_get32(members+pos);
    epdb_put32(n, i);
    if(!AES_hmac_update(h, n, 4)) return -1;
    if(!AES_hmac_update(h, members+pos, 4 + len)) return -1;
    pos += 4 + len;
  }
  if(pos != members_len) return -1;
  return 0;
}

int EPDBComputeMAC(gxDatabase *f, const MemoryBuffer &keyset,
		   unsigned char mac[EPDB_V2_MAC_LEN], gxString &err)
// HMAC-SHA256 over the v2 header (without the MAC), the config, the
// auth area and every record in file order. Returns 0 if successful.
{
  unsigned char hdr[EPDB_V2_HEADER_LEN];
  if(EPDBReadHeader(f, hdr) != 1) {
    err << clear << "The database is not a v2 database";
    return -1;
  }
  gxDatabaseConfig cfg;
  unsigned cfg_len = cfg.SizeOf();
  unsigned char *area = new unsigned char[DB_AUTH_STATIC_AREA_SIZE];
  unsigned char *cfg_buf = new unsigned char[cfg_len];
  int rv = 0;
  if(f->Read(cfg_buf, cfg_len, (FAU_t)f->FileHeaderSize()) != gxDBASE_NO_ERROR ||
     f->Read(area, DB_AUTH_STATIC_AREA_SIZE, (FAU_t)f->FileHeaderSize() + DB_CONFIG_STATIC_AREA_SIZE) !=
     gxDBASE_NO_ERROR) {
    err << clear << "Error reading the database static areas";
    rv = -1;
  }
  AES_hmac_ctx *h = 0;
  if(rv == 0) {
    h = AES_hmac_new(EPDBKeysetKey(keyset, EPDB_KEY_DB_MAC), EPDB_V2_KEY_LEN);
    if(!h ||
       !AES_hmac_update(h, (const unsigned char *)EPDB_LABEL_DB_MAC, strlen(EPDB_LABEL_DB_MAC) + 1) ||
       !AES_hmac_update(h, hdr, EPDB_V2_MAC_OFFSET) ||
       !AES_hmac_update(h, hdr + EPDB_V2_MAC_OFFSET + EPDB_V2_MAC_LEN,
			EPDB_V2_HEADER_LEN - EPDB_V2_MAC_OFFSET - EPDB_V2_MAC_LEN) ||
       !AES_hmac_update(h, cfg_buf, cfg_len) ||
       !AES_hmac_update(h, area, DB_AUTH_STATIC_AREA_SIZE)) {
      err << clear << "Cannot compute the database MAC";
      rv = -1;
    }
  }
  if(rv == 0) {
    rv = epdb_walk_objects(f, epdb_mac_visit, h, err);
    if(rv != 0 && err.is_null()) err << clear << "Cannot compute the database MAC";
  }
  if(rv == 0 && !AES_hmac_final(h, mac, EPDB_V2_MAC_LEN)) {
    err << clear << "Cannot compute the database MAC";
    rv = -1;
  }
  if(h) AES_hmac_free(h);
  OPENSSL_cleanse(cfg_buf, cfg_len);
  delete[] cfg_buf;
  delete[] area;
  return rv;
}

int EPDBSeal(gxDatabase *f, const MemoryBuffer &keyset, gxString &err)
// Computes and stores the database MAC. Call after every change to a v2
// database. Returns 0 if successful.
{
  EPDBSave save(f); // 10/31/2026: Crash-safe save, see epdb_journal.h
  unsigned char mac[EPDB_V2_MAC_LEN];
  if(EPDBComputeMAC(f, keyset, mac, err) != 0) return -1;
  if(f->Write(mac, sizeof(mac), epdb_header_address(f) + EPDB_V2_MAC_OFFSET) != gxDBASE_NO_ERROR ||
     f->Flush() != gxDBASE_NO_ERROR) {
    err << clear << "Cannot write the database MAC";
    return -1;
  }
  return 0;
}

// Object addresses for the index check
struct EPDBAddressList {
  EPDBAddressList() { addr = 0; num = size = 0; }
  ~EPDBAddressList() { delete[] addr; }
  int Add(FAU_t a) {
    if(num == size) {
      unsigned n = size ? size * 2 : 256;
      if(n > 4000000) return 0;
      FAU_t *p = new FAU_t[n];
      for(unsigned i = 0; i < num; i++) p[i] = addr[i];
      delete[] addr;
      addr = p;
      size = n;
    }
    addr[num++] = a;
    return 1;
  }
  // 10/31/2026: Not for an empty list (qsort() of a null pointer, UBSan)
  void Sort() { if(num > 1) qsort(addr, num, sizeof(FAU_t), Cmp); }
  static int Cmp(const void *a, const void *b) {
    FAU_t x = *(const FAU_t *)a, y = *(const FAU_t *)b;
    return x < y ? -1 : (x > y ? 1 : 0);
  }
  FAU_t *addr;
  unsigned num, size;
};

static int epdb_addr_visit(void *data, FAU_t, FAU_t object_address, const unsigned char *, unsigned)
{
  return ((EPDBAddressList *)data)->Add(object_address) ? 0 : -1;
}

static int epdb_walk_index(gxBtree *btx, FAU_t node_address, EPDBAddressList &list, unsigned depth)
{
  if(node_address == (FAU_t)0) return 0;
  if(depth > 64) return -1; // Deeper than any valid tree
  BtreeNode n(btx->KeySize(), btx->NodeOrder());
  if(btx->ReadNode(n, node_address) != gxDBASE_NO_ERROR) return -1;
  INFOHOGKEY key;
  for(BtreeKeyCount_t i = 0; i < n.key_count; i++) {
    n.LoadKey(key, (BtreeKeyLocation_t)i);
    if(!list.Add(key.ObjectID())) return -1;
  }
  for(BtreeKeyCount_t i = (BtreeKeyCount_t)-1; i < n.key_count; i++) {
    if(epdb_walk_index(btx, n.GetBranch(i), list, depth + 1) != 0) return -1;
  }
  return 0;
}

int EPDBVerify(POD *pod, const MemoryBuffer &keyset, gxString &err)
// Checks the database MAC and that the index lists exactly the records
// in the data file, so records cannot be hidden by removing them from
// the index. Returns 0 if the database is intact.
{
  gxDatabase *f = pod->OpenDataFile();
  unsigned char mac[EPDB_V2_MAC_LEN], hdr[EPDB_V2_HEADER_LEN];
  if(EPDBReadHeader(f, hdr) != 1) {
    err << clear << "The database is not a v2 database";
    return -1;
  }
  if(EPDBComputeMAC(f, keyset, mac, err) != 0) return -1;
  if(CRYPTO_memcmp(mac, hdr + EPDB_V2_MAC_OFFSET, sizeof(mac)) != 0) {
    err << clear << "The database integrity check failed: the database MAC does not match. "
	<< "The file may have been changed or tampered with outside this program.";
    return 1;
  }
  EPDBAddressList data_list, index_list;
  if(epdb_walk_objects(f, epdb_addr_visit, &data_list, err) != 0) return -1;
  if(epdb_walk_index(pod->Index(), pod->Index()->Root(), index_list, 0) != 0) {
    err << clear << "The database integrity check failed: the index file cannot be read";
    return 1;
  }
  data_list.Sort();
  index_list.Sort();
  int same = (data_list.num == index_list.num);
  for(unsigned i = 0; same && i < data_list.num; i++) same = (data_list.addr[i] == index_list.addr[i]);
  if(!same) {
    err << clear << "The database integrity check failed: the index file does not match the data file. "
	<< "Entries may have been removed or added outside this program.";
    return 1;
  }
  return 0;
}

// --------------------------------------------------------------
// 10/25/2026: Upgrade a v1 database to v2
// --------------------------------------------------------------
static int epdb_config_strings(gxDatabaseConfig &c, DBString **list, int max)
// Every DBString in the database config
{
  int n = 0;
  list[n++] = &c.database_name;
  for(int i = 0; i < NumDataMembers; i++) list[n++] = &c.column_names[i];
  list[n++] = &c.grid_label_font_name;
  list[n++] = &c.grid_text_font_name;
  list[n++] = &c.hyperlink_font_name;
  list[n++] = &c.print_doc_name;
  list[n++] = &c.print_doc_custom_header;
  list[n++] = &c.print_header_font_name;
  list[n++] = &c.print_doc_custom_footer;
  list[n++] = &c.print_footer_font_name;
  for(int i = 0; i < NumDataMembers; i++) list[n++] = &c.cell_text_font_names[i];
  for(int i = 0; i < NumDataMembers; i++) list[n++] = &c.label_text_font_names[i];
  return n <= max ? n : -1;
}

static int epdb_reencrypt(DBString &s, MemoryBuffer &from, MemoryBuffer &to, gxString &err)
// Decrypts a string with one key and encrypts it with another. A null
// string stays null.
{
  int e = 0;
  char *p = s.GetString(from, e);
  if(!p || e) {
    err << clear << "Cannot decrypt a database string " << AES_err_string(e);
    return -1;
  }
  if(p == DBStringNULLPtr::DBStringNUllStr) return 0;
  s.SetString(to, e, p);
  OPENSSL_cleanse(p, strlen(p));
  delete[] p;
  if(e) {
    err << clear << "Cannot encrypt a database string " << AES_err_string(e);
    return -1;
  }
  return 0;
}

static int epdb_copy_private(const char *from, const char *to, gxString &err)
// Copies a file to a new file only the user can read, then compares the
// copy with the original. Returns 0 if successful.
{
  FILE *in = fopen(from, "rb");
  if(!in) {
    err << clear << "Cannot read " << from;
    return -1;
  }
  MemoryBuffer data;
  char buf[65536];
  size_t n;
  while((n = fread(buf, 1, sizeof(buf), in)) > 0) data.Cat(buf, (unsigned)n);
  int read_error = ferror(in);
  fclose(in);
  if(read_error) {
    err << clear << "Error reading " << from;
    return -1;
  }
  if(WritePrivateFile(to, (const char *)data.m_buf(), data.length(), err) != 0) return -1;
  // Read the copy back and compare
  FILE *chk = fopen(to, "rb");
  if(!chk) {
    err << clear << "Cannot read the backup " << to;
    return -1;
  }
  MemoryBuffer copy;
  while((n = fread(buf, 1, sizeof(buf), chk)) > 0) copy.Cat(buf, (unsigned)n);
  fclose(chk);
  if(copy.length() != data.length() || memcmp(copy.m_buf(), data.m_buf(), data.length()) != 0) {
    err << clear << "The backup " << to << " does not match " << from;
    return -1;
  }
  return 0;
}

struct EPDBRecordList { // Plain text of every record, in data file order
  gxList<gxString> records;
  MemoryBuffer *key;
};

static int epdb_record_text_visit(void *data, FAU_t, FAU_t, const unsigned char *members,
				  unsigned members_len)
{
  EPDBRecordList *rl = (EPDBRecordList *)data;
  unsigned num = epdb_get32(members), pos = 4;
  gxString rec;
  rec << num;
  for(unsigned i = 0; i < num; i++) {
    unsigned len = epdb_get32(members+pos);
    pos += 4;
    rec << "|" << i << ":";
    if(len == sizeof(DBString)) {
      DBString s;
      memmove(s.GetSPtr(), members+pos, sizeof(DBString));
      int e = 0;
      char *p = s.GetString(*(rl->key), e);
      if(!p || e) return -1;
      if(p != DBStringNULLPtr::DBStringNUllStr) {
	rec << "s" << (unsigned)strlen(p) << ":" << p;
	OPENSSL_cleanse(p, strlen(p));
	delete[] p;
      }
      else {
	rec << "null";
      }
    }
    else {
      rec << "raw" << len;
    }
    pos += len;
  }
  if(pos != members_len) return -1;
  rl->records.Add(rec);
  SecureWipe(rec);
  return 0;
}

static void epdb_wipe_list(gxList<gxString> &l)
{
  gxListNode<gxString> *p = l.GetHead();
  while(p) {
    SecureWipe(p->data);
    p = p->next;
  }
  l.ClearList();
}

static POD *epdb_open_pod(const gxString &data_file, const gxString &index_file,
			  gxDatabaseAccessMode mode, gxString &err)
{
  POD *pod = new POD;
  InfoHogKey<DBString> key_type;
  FAU_t static_data_size = (FAU_t)(DB_CONFIG_STATIC_AREA_SIZE + DB_AUTH_STATIC_AREA_SIZE);
  gxDatabaseError e = pod->Open(data_file.c_str(), index_file.c_str(), key_type,
				InfoHogNodeOrder, mode, InfoHogUseIndexFile,
				static_data_size, InfoHogNumTrees, 'E', 'E');
  if(e != gxDBASE_NO_ERROR) {
    err << clear << gxDatabaseExceptionMessage(e);
    delete pod;
    return 0;
  }
  return pod;
}

static int epdb_upgrade_copy(POD *old_pod, POD *new_pod, MemoryBuffer &secret, MemoryBuffer &keyset,
			     gxString &err)
// Writes the v2 database: static areas, v2 header, config and records
{
  gxDatabase *of = old_pod->OpenDataFile();
  gxDatabase *nf = new_pod->OpenDataFile();
  FAU_t areas = (FAU_t)nf->FileHeaderSize();
  const unsigned area_size = DB_CONFIG_STATIC_AREA_SIZE + DB_AUTH_STATIC_AREA_SIZE;

  // Random fill of both static areas, then the auth area from the v1
  // file with the user block versions changed to v2
  unsigned char *area = new unsigned char[area_size];
  AES_fillrand(area, area_size);
  unsigned char *auth = area + DB_CONFIG_STATIC_AREA_SIZE;
  int rv = 0;
  if(of->Read(auth, DB_AUTH_STATIC_AREA_SIZE, (FAU_t)of->FileHeaderSize() + DB_CONFIG_STATIC_AREA_SIZE) !=
     gxDBASE_NO_ERROR) {
    err << clear << "Error reading the auth area";
    rv = -1;
  }
  if(rv == 0) {
    DatabaseUserAuth db_auth;
    db_auth.f = of;
    if(db_auth.LoadStaticDataBlocks() != 0) {
      err << clear << db_auth.err;
      rv = -1;
    }
    else {
      // Blocks are stored one after another from the start of the area
      unsigned offset = 0;
      gxListNode<StaticDataBlock> *p = db_auth.static_block_list.GetHead();
      while(p && rv == 0) {
	StaticDataBlockHdr hdr;
	const unsigned hdr_len = sizeof(hdr);
	while(offset + hdr_len <= DB_AUTH_STATIC_AREA_SIZE) {
	  memmove(&hdr, auth + offset, hdr_len);
	  if(((hdr.version == STATIC_DATA_BLOCK_VERSION) || (hdr.version == STATIC_DATA_BLOCK_VERSION_V2)) &&
	     hdr.checkword == 0xFEFE) break;
	  offset += hdr_len;
	}
	if(offset + hdr_len > DB_AUTH_STATIC_AREA_SIZE) {
	  err << clear << "Cannot find a user block in the auth area";
	  rv = -1;
	  break;
	}
	hdr.version = STATIC_DATA_BLOCK_VERSION_V2;
	memmove(auth + offset, &hdr, hdr_len);
	offset += hdr_len + (unsigned)(__ULWORD__)hdr.ciphertext_len + AES_MAX_HMAC_LEN +
	  (unsigned)(__ULWORD__)hdr.username_len;
	p = p->next;
      }
    }
  }
  if(rv == 0 && nf->Write(area, area_size, areas) != gxDBASE_NO_ERROR) {
    err << clear << "Error writing the static areas";
    rv = -1;
  }
  delete[] area;
  if(rv != 0) return rv;

  // v2 header and keys
  if(EPDBInitV2(nf, secret, keyset, err) != 0) return -1;

  // Config strings
  gxDatabaseConfig cfg;
  if(!cfg.ReadConfig(of)) {
    err << clear << "Error reading the database config";
    return -1;
  }
  DBString *strings[64];
  int ns = epdb_config_strings(cfg, strings, 64);
  for(int i = 0; i < ns; i++) {
    if(epdb_reencrypt(*strings[i], secret, keyset, err) != 0) return -1;
  }
  if(!cfg.WriteConfig(nf)) {
    err << clear << "Error writing the database config";
    return -1;
  }

  // Records in data file order. New records are written with the v2
  // keyset, which the index insert also uses to compare keys.
  EPDBAddressList list;
  if(epdb_walk_objects(of, epdb_addr_visit, &list, err) != 0) return -1;
  MemoryBuffer saved_key = DBStringConfig::crypt_key;
  int saved_case = DBStringConfig::DBStringCaseCompare;
  DBStringConfig::crypt_key = keyset;
  DBStringConfig::DBStringCaseCompare = 0; // As the GUI builds the index
  for(unsigned r = 0; rv == 0 && r < list.num; r++) {
    INFOHOG in(old_pod);
    if(!in.ReadObject(list.addr[r])) {
      err << clear << "Error reading a database record";
      rv = -1;
      break;
    }
    INFOHOG out(new_pod, in.GetNumMembers());
    for(unsigned i = 0; rv == 0 && i < in.GetNumMembers(); i++) {
      unsigned len = in.GetMemberLen(i);
      if(len == 0) continue;
      if(len == sizeof(DBString)) {
	DBString s;
	memmove(s.GetSPtr(), in.GetMember(i), sizeof(DBString));
	if(epdb_reencrypt(s, secret, keyset, err) != 0) { rv = -1; break; }
	out.SetMember(&s, sizeof(s), i);
      }
      else {
	out.SetMember(in.GetMember(i), len, i);
      }
    }
    if(rv == 0 && !out.WriteObject()) {
      err << clear << "Error writing a database record, the database may have two entries with the same name";
      rv = -1;
    }
  }
  DBStringConfig::crypt_key = saved_key;
  DBStringConfig::DBStringCaseCompare = saved_case;
  saved_key.Clear(1);
  if(rv != 0) return rv;

  new_pod->Flush();
  return EPDBSeal(nf, keyset, err);
}

// 10/31/2026: The upgrade replaces the files with epdb_swap_files() (was
// epdb_replace_file(), two renames that a crash could stop half way)
static int epdb_swap_files(const gxString &dfile, const gxString &ifile, const gxString &tdfile,
			   const gxString &tifile, gxString &err);

int EPDBUpgrade(const char *data_file, const MemoryBuffer &secret_in,
		gxString &backup_data_file, gxString &err)
// Upgrades a v1 database to v2. secret is the v1 database secret. The
// original files are copied to a timestamped backup first. The v2
// database is written to temporary files, checked against the original
// and then renamed over it. If any step fails the original is left as
// it was and no backup or temporary files are left. Returns 0 if
// successful.
{
  err.Clear();
  backup_data_file.Clear();
  // 10/31/2026: Not while another program writes the database
  EPDBLockScope write_lock(data_file);
  if(!write_lock.Held()) {
    err << clear << write_lock.err;
    return -1;
  }
  MemoryBuffer secret(secret_in);
  gxString dfile(data_file);
  gxString ifile = ReplaceFileExtension(dfile, ".ehx");
  if(dfile.length() < 5 || CaseICmp(gxString(dfile.c_str() + dfile.length() - 4), ".ehd") != 0) {
    err << clear << "The database file name must end in .ehd";
    return -1;
  }
  if(EPDBIsKeyset(secret)) {
    err << clear << "The database is already a v2 database";
    return -1;
  }

  // Check the database and key
  POD *old_pod = epdb_open_pod(dfile, ifile, gxDBASE_READONLY, err);
  if(!old_pod) return -1;
  if(EPDBIsV2(old_pod->OpenDataFile())) {
    delete old_pod;
    err << clear << "The database is already a v2 database";
    return -1;
  }
  int aes_error = 0;
  if(VerifyDatabaseKey(old_pod->OpenDataFile(), secret, err, aes_error) != 0) {
    delete old_pod;
    return -1;
  }

  // Backup copies of both files
  char stamp[32];
  time_t now = time(0);
  struct tm *t = localtime(&now);
  strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M%S", t);
  gxString ext;
  ext << clear << ".v1-backup-" << stamp << ".ehd";
  gxString bdfile = ReplaceFileExtension(dfile, ext.c_str());
  ext << clear << ".v1-backup-" << stamp << ".ehx";
  gxString bifile = ReplaceFileExtension(dfile, ext.c_str());
  gxString tdfile = ReplaceFileExtension(dfile, ".v2-upgrade.ehd");
  gxString tifile = ReplaceFileExtension(dfile, ".v2-upgrade.ehx");
  if(futils_exists(bdfile.c_str()) || futils_exists(bifile.c_str()) ||
     futils_exists(tdfile.c_str()) || futils_exists(tifile.c_str())) {
    delete old_pod;
    err << clear << "A backup or temporary file from another upgrade exists: " << tdfile.c_str();
    return -1;
  }
  int rv = 0;
  if(epdb_copy_private(dfile.c_str(), bdfile.c_str(), err) != 0 ||
     epdb_copy_private(ifile.c_str(), bifile.c_str(), err) != 0) {
    rv = -1;
  }

  // Write and check the v2 database
  MemoryBuffer keyset;
  if(rv == 0) {
    POD *new_pod = epdb_open_pod(tdfile, tifile, gxDBASE_READWRITE, err);
    if(!new_pod) rv = -1;
    else {
#if defined (__UNIX__)
      chmod(tdfile.c_str(), 0600);
      chmod(tifile.c_str(), 0600);
#endif
      rv = epdb_upgrade_copy(old_pod, new_pod, secret, keyset, err);
      delete new_pod;
    }
  }
  if(rv == 0) {
    POD *chk = epdb_open_pod(tdfile, tifile, gxDBASE_READONLY, err);
    MemoryBuffer keyset2;
    if(!chk) rv = -1;
    if(rv == 0 && EPDBUnlock(chk->OpenDataFile(), secret, keyset2, err, aes_error) != 0) rv = -1;
    if(rv == 0 && EPDBVerify(chk, keyset2, err) != 0) rv = -1;
    if(rv == 0) {
      // Every record and config string must match the v1 database
      EPDBRecordList a, b;
      a.key = &secret;
      b.key = &keyset2;
      if(epdb_walk_objects(old_pod->OpenDataFile(), epdb_record_text_visit, &a, err) != 0 ||
	 epdb_walk_objects(chk->OpenDataFile(), epdb_record_text_visit, &b, err) != 0) {
	err << clear << "Cannot read the records to check the upgrade";
	rv = -1;
      }
      gxListNode<gxString> *pa = a.records.GetHead(), *pb = b.records.GetHead();
      while(rv == 0 && (pa || pb)) {
	if(!pa || !pb || pa->data != pb->data) {
	  err << clear << "The upgraded records do not match the original records";
	  rv = -1;
	  break;
	}
	pa = pa->next;
	pb = pb->next;
      }
      epdb_wipe_list(a.records);
      epdb_wipe_list(b.records);
      gxDatabaseConfig c1, c2;
      if(rv == 0 && (!c1.ReadConfig(old_pod->OpenDataFile()) || !c2.ReadConfig(chk->OpenDataFile()))) {
	err << clear << "Cannot read the config to check the upgrade";
	rv = -1;
      }
      DBString *s1[64], *s2[64];
      int n1 = epdb_config_strings(c1, s1, 64);
      epdb_config_strings(c2, s2, 64);
      for(int i = 0; rv == 0 && i < n1; i++) {
	int e1 = 0, e2 = 0;
	char *p1 = s1[i]->GetString(secret, e1);
	char *p2 = s2[i]->GetString(keyset2, e2);
	int same = p1 && p2 && !e1 && !e2 && strcmp(p1, p2) == 0;
	if(p1 && p1 != DBStringNULLPtr::DBStringNUllStr) { OPENSSL_cleanse(p1, strlen(p1)); delete[] p1; }
	if(p2 && p2 != DBStringNULLPtr::DBStringNUllStr) { OPENSSL_cleanse(p2, strlen(p2)); delete[] p2; }
	if(!same) {
	  err << clear << "The upgraded database config does not match the original";
	  rv = -1;
	}
      }
    }
    keyset2.Clear(1);
    if(chk) delete chk;
  }
  delete old_pod;
  keyset.Clear(1);

  // Replace the original files
  if(rv == 0) {
    // 10/31/2026: Crash-safe replacement, see epdb_swap_files()
    if(epdb_swap_files(dfile, ifile, tdfile, tifile, err) != 0) {
      err << ". The original database is in the backup files "
	  << bdfile.c_str() << " and " << bifile.c_str();
      backup_data_file = bdfile;
      secret.Clear(1);
      return -1;
    }
    backup_data_file = bdfile;
    secret.Clear(1);
    return 0;
  }

  // Failed: remove the temporary and backup files, the original is unchanged
  gxString keep_err = err;
  futils_remove(tdfile.c_str());
  futils_remove(tifile.c_str());
  futils_remove(bdfile.c_str());
  futils_remove(bifile.c_str());
  err = keep_err;
  secret.Clear(1);
  return -1;
}


// --------------------------------------------------------------
// 10/27/2026: Key management, access log and self-destruct, see db_auth.h
// --------------------------------------------------------------
static const unsigned char EPDB_EXT_MAGIC[4] = { 'E', 'P', 'X', '1' };

static unsigned long long epdb_get64(const unsigned char *p)
{
  unsigned long long v = 0;
  for(int i = 7; i >= 0; i--) v = (v << 8) | p[i];
  return v;
}

static FAU_t epdb_config_address(gxDatabase *f, unsigned offset)
{
  return (FAU_t)f->FileHeaderSize() + (FAU_t)offset;
}

int EPDBReadExt(gxDatabase *f, EPDBHeaderExt &x)
{
  x = EPDBHeaderExt();
  unsigned char hdr[EPDB_V2_HEADER_LEN];
  if(EPDBReadHeader(f, hdr) != 1) return 0;
  if(memcmp(hdr+EPDB_EXT_OFFSET, EPDB_EXT_MAGIC, 4) != 0) return 0;
  x.flags = epdb_get32(hdr+EPDB_EXT_OFFSET+4);
  x.key_generation = epdb_get32(hdr+EPDB_EXT_OFFSET+8);
  x.rekey_time = epdb_get64(hdr+EPDB_EXT_OFFSET+12);
  x.sd_limit = epdb_get32(hdr+EPDB_EXT_OFFSET+20);
  return 1;
}

static void epdb_put_ext(unsigned char *hdr, const EPDBHeaderExt &x)
{
  memmove(hdr+EPDB_EXT_OFFSET, EPDB_EXT_MAGIC, 4);
  epdb_put32(hdr+EPDB_EXT_OFFSET+4, x.flags);
  epdb_put32(hdr+EPDB_EXT_OFFSET+8, x.key_generation);
  epdb_put64(hdr+EPDB_EXT_OFFSET+12, (FAU_t)x.rekey_time);
  epdb_put32(hdr+EPDB_EXT_OFFSET+20, x.sd_limit);
}

int EPDBWriteExt(gxDatabase *f, const EPDBHeaderExt &x, const MemoryBuffer &keyset, gxString &err)
{
  EPDBSave save(f); // 10/31/2026: Crash-safe save, see epdb_journal.h
  unsigned char hdr[EPDB_V2_HEADER_LEN];
  if(EPDBReadHeader(f, hdr) != 1) {
    err << clear << "The database is not a v2 database";
    return -1;
  }
  epdb_put_ext(hdr, x);
  if(f->Write(hdr, sizeof(hdr), epdb_header_address(f)) != gxDBASE_NO_ERROR) {
    err << clear << "Cannot write the database v2 header";
    return -1;
  }
  return EPDBSeal(f, keyset, err);
}

int EPDBReadControl(gxDatabase *f, FCControlBlock &c)
{
  unsigned char buf[FC_CTL_LEN];
  c = FCControlBlock();
  if(!f || !EPDBIsV2(f)) return 0;
  if(f->Read(buf, sizeof(buf), epdb_config_address(f, EPDB_CTL_OFFSET)) != gxDBASE_NO_ERROR) return 0;
  return FC_ctl_read(buf, c);
}

int EPDBReadControl(const char *data_file, FCControlBlock &c)
{
  gxDatabase f;
  c = FCControlBlock();
  if(f.Open(data_file, gxDBASE_READONLY) != gxDBASE_NO_ERROR) return 0;
  int rv = EPDBReadControl(&f, c);
  f.Close();
  return rv;
}

int EPDBWriteControl(gxDatabase *f, const FCControlBlock &c, gxString &err)
{
  EPDBSave save(f); // 10/31/2026: Crash-safe save, see epdb_journal.h
  unsigned char buf[FC_CTL_LEN];
  FC_ctl_write(buf, c);
  if(f->Write(buf, sizeof(buf), epdb_config_address(f, EPDB_CTL_OFFSET)) != gxDBASE_NO_ERROR ||
     f->Flush() != gxDBASE_NO_ERROR) {
    err << clear << "Cannot write the database control block";
    return -1;
  }
  return 0;
}

int EPDBWriteControl(const char *data_file, const FCControlBlock &c, gxString &err)
// Opens the data file for writing, writes the control block and
// flushes it to disk
{
  // 10/31/2026: Through the open database when this program has it
  // open read-write, so the write is part of its journaled saves
  gxDatabase *rf = EPDBJournalFind(data_file);
  if(rf) return EPDBWriteControl(rf, c, err);
  gxDatabase f;
  if(f.Open(data_file, gxDBASE_READWRITE) != gxDBASE_NO_ERROR) {
    err << clear << "Cannot open " << data_file << " for writing";
    return -1;
  }
  int rv = EPDBWriteControl(&f, c, err);
  f.Close();
  if(rv == 0 && FC_fsync_file(data_file) != 0) {
    err << clear << "Cannot flush " << data_file << " to disk";
    rv = -1;
  }
  return rv;
}

gxString EPDBIDHex(gxDatabase *f)
{
  unsigned char hdr[EPDB_V2_HEADER_LEN];
  if(!f || EPDBReadHeader(f, hdr) != 1) return gxString();
  return FC_hex(hdr+64, EPDB_V2_ID_LEN);
}

gxString EPDBIDHex(const char *data_file)
{
  gxDatabase f;
  if(f.Open(data_file, gxDBASE_READONLY) != gxDBASE_NO_ERROR) return gxString();
  gxString id = EPDBIDHex(&f);
  f.Close();
  return id;
}

static int epdb_ring_io(gxDatabase *f, unsigned char *ring, int write)
{
  unsigned len = FC_ring_size(EPDB_RING_ENTRIES);
  FAU_t a = epdb_config_address(f, EPDB_RING_OFFSET);
  if(write) return f->Write(ring, len, a) == gxDBASE_NO_ERROR && f->Flush() == gxDBASE_NO_ERROR;
  return f->Read(ring, len, a) == gxDBASE_NO_ERROR;
}

int EPDBRingInit(gxDatabase *f, const MemoryBuffer &keyset, gxString &err)
{
  EPDBSave save(f); // 10/31/2026: Crash-safe save, see epdb_journal.h
  unsigned len = FC_ring_size(EPDB_RING_ENTRIES);
  unsigned char *ring = new unsigned char[len];
  int ok = FC_ring_init(ring, len, EPDBKeysetKey(keyset, EPDB_KEY_MASTER), EPDBKeysetID(keyset), EPDB_V2_ID_LEN) &&
    epdb_ring_io(f, ring, 1);
  delete[] ring;
  if(!ok) err << clear << "Cannot set up the in-file access log";
  return ok ? 0 : -1;
}

int EPDBRingAppend(gxDatabase *f, const MemoryBuffer &keyset, const FCRingEntry &e,
		   const char *slot_username, gxString &err)
{
  EPDBSave save(f); // 10/31/2026: Crash-safe save, see epdb_journal.h
  unsigned len = FC_ring_size(EPDB_RING_ENTRIES);
  unsigned char *ring = new unsigned char[len];
  int ok = epdb_ring_io(f, ring, 0);
  if(!ok) err << clear << "Cannot read the in-file access log";
  if(ok) ok = FC_ring_append(ring, len, EPDBKeysetKey(keyset, EPDB_KEY_MASTER), EPDBKeysetID(keyset),
			     EPDB_V2_ID_LEN, e, slot_username, err);
  if(ok) {
    ok = epdb_ring_io(f, ring, 1);
    if(!ok) err << clear << "Cannot write the in-file access log";
  }
  delete[] ring;
  return ok ? 0 : -1;
}

int EPDBRingRead(gxDatabase *f, const MemoryBuffer &keyset, gxList<FCRingEntry> &entries,
		 unsigned long long &written, gxString &err)
{
  unsigned len = FC_ring_size(EPDB_RING_ENTRIES);
  unsigned char *ring = new unsigned char[len];
  int rv = -1;
  if(epdb_ring_io(f, ring, 0)) {
    rv = FC_ring_read(ring, len, EPDBKeysetKey(keyset, EPDB_KEY_MASTER), EPDBKeysetID(keyset),
		      EPDB_V2_ID_LEN, entries, written, err);
  }
  else {
    err << clear << "Cannot read the in-file access log";
  }
  delete[] ring;
  return rv;
}

static int epdb_copy_db(const gxString &dfile, const gxString &ifile, const gxString &tdfile,
			const gxString &tifile, gxString &err)
{
  if(FC_copy_private(dfile.c_str(), tdfile.c_str(), err) != 0) return -1;
  if(FC_copy_private(ifile.c_str(), tifile.c_str(), err) != 0) {
    futils_remove(tdfile.c_str());
    return -1;
  }
  return 0;
}

static int epdb_swap_files(const gxString &dfile, const gxString &ifile, const gxString &tdfile,
			   const gxString &tifile, gxString &err)
// 10/31/2026: Renames the checked temporary files over the originals,
// index first. Both temporary files are synced first, then a marker
// file "<tdfile>.swap" is written and synced: if a crash stops the
// renames, EPDBRecoverDatabase() (epdb_journal.cpp) finishes them the
// next time the database is opened. Returns 0 if successful.
{
  if(FC_fsync_file(tdfile.c_str()) != 0 || FC_fsync_file(tifile.c_str()) != 0) {
    err << clear << "Cannot flush " << tdfile.c_str() << " to disk";
    return -1;
  }
  gxString marker = tdfile;
  marker << ".swap";
  gxString tmp = marker;
  tmp << ".tmp";
  FILE *fp = fopen(tmp.c_str(), "wb");
  if(!fp) {
    err << clear << "Cannot create " << tmp.c_str();
    return -1;
  }
  fputs("EPDB file replacement in progress\n", fp);
  fclose(fp);
  if(FC_replace_file(tmp.c_str(), marker.c_str(), err) != 0) { // Synced, with its directory
    futils_remove(tmp.c_str());
    return -1;
  }
  if(FC_replace_file(tifile.c_str(), ifile.c_str(), err) != 0) {
    futils_remove(marker.c_str()); // Nothing replaced
    return -1;
  }
  if(FC_replace_file(tdfile.c_str(), dfile.c_str(), err) != 0) {
    // The marker stays, the next open finishes the replacement
    return -1;
  }
  futils_remove(marker.c_str());
  return 0;
}

static int epdb_replace_db(const gxString &dfile, const gxString &ifile, const gxString &tdfile,
			   const gxString &tifile, int keep_backup, const char *tag,
			   gxString &backup_data_file, gxString &err)
// Keeps the originals as a backup when asked, then renames the checked
// temporary files over them, index first
{
  backup_data_file.Clear();
  gxString bdfile, bifile;
  if(keep_backup) {
    bdfile = FC_backup_name(dfile.c_str(), tag, ".ehd");
    bifile = ReplaceFileExtension(bdfile, ".ehx");
    if(FC_copy_private(dfile.c_str(), bdfile.c_str(), err) != 0) return -1;
    if(FC_copy_private(ifile.c_str(), bifile.c_str(), err) != 0) {
      futils_remove(bdfile.c_str());
      return -1;
    }
  }
  // 10/31/2026: Crash-safe replacement, see epdb_swap_files()
  if(epdb_swap_files(dfile, ifile, tdfile, tifile, err) != 0) {
    gxString marker = tdfile;
    marker << ".swap";
    if(futils_exists(marker.c_str())) {
      err << ". The index file was replaced, the replacement is finished the next time the "
	  << "database is opened";
      if(keep_backup) backup_data_file = bdfile;
    }
    else if(keep_backup) {
      futils_remove(bdfile.c_str());
      futils_remove(bifile.c_str());
    }
    return -1;
  }
  if(keep_backup) backup_data_file = bdfile;
  return 0;
}

static int epdb_check_db_name(const gxString &dfile, gxString &err)
{
  if(dfile.length() < 5 || CaseICmp(gxString(dfile.c_str() + dfile.length() - 4), ".ehd") != 0) {
    err << clear << "The database file name must end in .ehd";
    return -1;
  }
  return 0;
}

POD *EPDBOpenPOD(const gxString &data_file, const gxString &index_file, gxDatabaseAccessMode mode, gxString &err)
{
  return epdb_open_pod(data_file, index_file, mode, err);
}

int EPDBCopyDatabase(const gxString &dfile, const gxString &ifile, const gxString &tdfile,
		     const gxString &tifile, gxString &err)
{
  return epdb_copy_db(dfile, ifile, tdfile, tifile, err);
}

int EPDBReplaceDatabase(const gxString &dfile, const gxString &ifile, const gxString &tdfile,
			const gxString &tifile, int keep_backup, const char *tag,
			gxString &backup_data_file, gxString &err)
{
  return epdb_replace_db(dfile, ifile, tdfile, tifile, keep_backup, tag, backup_data_file, err);
}

int EPDBIndexAddresses(POD *pod, gxList<FAU_t> &addrs, gxString &err)
{
  EPDBAddressList list;
  if(epdb_walk_index(pod->Index(), pod->Index()->Root(), list, 0) != 0) {
    err << clear << "The index file cannot be read";
    return -1;
  }
  for(unsigned i = 0; i < list.num; i++) addrs.Add(list.addr[i]);
  return 0;
}

int EPDBRemoveUser(const char *data_file, const MemoryBuffer &keyset, gxUINT32 block_type,
		   const gxString &username, int keep_backup, gxString &backup_data_file, gxString &err,
		   int dry_run)
{
  err.Clear();
  backup_data_file.Clear();
  // 10/31/2026: Not while another program writes the database
  EPDBLockScope write_lock(data_file);
  if(!write_lock.Held()) {
    err << clear << write_lock.err;
    return -1;
  }
  gxString dfile(data_file);
  if(epdb_check_db_name(dfile, err) != 0) return -1;
  if(!EPDBIsKeyset(keyset)) {
    err << clear << "Removing a user needs a v2 database, upgrade it first with --upgrade-db";
    return -1;
  }
  gxString ifile = ReplaceFileExtension(dfile, ".ehx");
  gxString tdfile = ReplaceFileExtension(dfile, ".remove-user.ehd");
  gxString tifile = ReplaceFileExtension(dfile, ".remove-user.ehx");
  if(futils_exists(tdfile.c_str()) || futils_exists(tifile.c_str())) {
    err << clear << tdfile.c_str() << " exists from an earlier run that did not finish, check it and remove it";
    return -1;
  }
  if(epdb_copy_db(dfile, ifile, tdfile, tifile, err) != 0) return -1;
  int rv = 0;
  {
    POD *pod = epdb_open_pod(tdfile, tifile, gxDBASE_READWRITE, err);
    if(!pod) rv = -1;
    DatabaseUserAuth db_auth;
    if(rv == 0) {
      db_auth.f = pod->OpenDataFile();
      if(db_auth.LoadStaticDataBlocks() != 0) {
	err = db_auth.err;
	rv = -1;
      }
    }
    if(rv == 0) {
      gxListNode<StaticDataBlock> *p = db_auth.static_block_list.GetHead();
      // 11/18/2026: The plain or hybrid block of that kind
      // 12/27/2026: A KMS block (type 5) by its own type
      while(p && !(p->data.username == username &&
		   (EPDBBlockIsKMS(block_type) ? EPDBBlockIsKMS(p->data.block_header.block_type) :
		    (EPDBBlockBaseType(block_type) != 0 &&
		     EPDBBlockBaseType(p->data.block_header.block_type) == EPDBBlockBaseType(block_type))))) p = p->next;
      if(!p) {
	err << clear << "User " << username << " has no "
	    << (EPDBBlockIsKMS(block_type) ? "KMS" : (block_type == 1 ? "RSA key" : "smart card"))
	    << " access to " << data_file;
	rv = -1;
      }
      else {
	db_auth.static_block_list.Remove(p);
	if(db_auth.UpdateStaticData() != 0 || db_auth.WriteStaticDataArea() != 0) {
	  err = db_auth.err;
	  rv = -1;
	}
      }
    }
    if(rv == 0 && EPDBSeal(pod->OpenDataFile(), keyset, err) != 0) rv = -1;
    if(rv == 0) {
      MemoryBuffer ks2;
      if(EPDBUnlockMaster(pod->OpenDataFile(), EPDBKeysetKey(keyset, EPDB_KEY_MASTER), ks2, err) != 0 ||
	 EPDBVerify(pod, ks2, err) != 0) {
	err << clear << "The changed database does not check: " << err;
	rv = -1;
      }
      ks2.Clear(1);
    }
    if(pod) delete pod;
  }
  if(rv == 0 && !dry_run) rv = epdb_replace_db(dfile, ifile, tdfile, tifile, keep_backup, "remove-user-backup",
					       backup_data_file, err);
  if(rv != 0 || dry_run) {
    gxString keep = err;
    futils_remove(tdfile.c_str());
    futils_remove(tifile.c_str());
    err = keep;
  }
  return rv;
}

int EPDBRemoveUserInPlace(gxDatabase *f, const MemoryBuffer &key, gxUINT32 block_type,
			  const gxString &username, gxString &err)
{
  EPDBSave save(f); // 10/31/2026: Crash-safe save, see epdb_journal.h
  DatabaseUserAuth db_auth;
  db_auth.f = f;
  if(db_auth.LoadStaticDataBlocks() != 0) {
    err = db_auth.err;
    return -1;
  }
  int removed = 0;
  gxListNode<StaticDataBlock> *p = db_auth.static_block_list.GetHead();
  while(p) {
    gxListNode<StaticDataBlock> *next = p->next;
    if(p->data.username == username && (block_type == 0 ||
					 EPDBBlockBaseType(p->data.block_header.block_type) == EPDBBlockBaseType(block_type))) {
      db_auth.static_block_list.Remove(p);
      removed++;
    }
    p = next;
  }
  if(!removed) {
    err << clear << "User " << username << " has no RSA key or smart card access";
    return -1;
  }
  if(db_auth.UpdateStaticData() != 0 || db_auth.WriteStaticDataArea() != 0) {
    err = db_auth.err;
    return -1;
  }
  if(EPDBIsKeyset(key) && EPDBSeal(f, key, err) != 0) return -1;
  f->Flush();
  return 0;
}

static int epdb_make_block(gxUINT32 type, const unsigned char master[EPDB_V2_KEY_LEN], const gxString &username,
			   const gxString &source, SmartCardOB *sc, StaticDataBlock &block, gxString &err,
			   const unsigned char *db_id = 0, const gxString *pq_source = 0)
// Builds a v2 user block (OAEP over the salt and master key) for the
// public key of an RSA user or the cert of a smart card user. 11/18/2026:
// with pq_source (an ML-KEM-1024 public key file) a hybrid block, where
// OAEP wraps r instead.
{
  int hybrid = (pq_source && !pq_source->is_null());
  unsigned char r[EPDB_HYBRID_SECRET_LEN];
  if(hybrid && (!db_id || !FC_rand_bytes(r, sizeof(r), 1))) {
    err << clear << "Random number generator failed";
    return -1;
  }
  unsigned char SALT[AES_MAX_SALT_LEN], IV[AES_MAX_IV_LEN], KEY[AES_MAX_KEY_LEN];
  unsigned char ct[8192], hash[AES_MAX_HMAC_LEN];
  unsigned ct_len = 0;
  if(username.is_null() || username.length() > DB_AUTH_MAX_USERNAME_LEN) {
    err << clear << "The username must be 1 to " << DB_AUTH_MAX_USERNAME_LEN << " characters";
    return -1;
  }
  if(AES_init_salt(SALT, sizeof(SALT)) != AES_NO_ERROR ||
     AES_derive_key(master, EPDB_V2_KEY_LEN, SALT, sizeof(SALT), KEY, sizeof(KEY), IV, sizeof(IV), 1000) != AES_NO_ERROR) {
    err << clear << "Cannot derive the user block key";
    return -1;
  }
  MemoryBuffer p_secret;
  if(hybrid) p_secret.Cat(r, sizeof(r));
  else {
    p_secret.Cat(SALT, sizeof(SALT));
    p_secret.Cat(master, EPDB_V2_KEY_LEN);
  }
  int rv = -1;
  if(type == 1) {
    char pub[RSA_max_keybuf_len];
    unsigned pub_len = 0;
    gxString kerr; // 11/26/2026: Also an ssh-rsa key
    if(EPDBReadPublicKeyFile(source.c_str(), pub, sizeof(pub), &pub_len, kerr) != 0) {
      err << clear << kerr.c_str() << " (user " << username << ")";
    }
    else if(RSA_public_key_encrypt((const unsigned char *)pub, pub_len, p_secret.m_buf(), p_secret.length(),
				   ct, sizeof(ct), &ct_len, RSA_PKCS1_OAEP_PADDING, 0) != RSA_NO_ERROR) {
      err << clear << "Cannot wrap the key with " << source << " for user " << username << " (it must be a public RSA key)";
    }
    else rv = 0;
    memset(pub, 0, sizeof(pub));
  }
#ifdef __ENABLE_SMART_CARD__
  else if(type == 2) {
    if(source == "card") {
      if(!sc) err << clear << "No smart card settings for user " << username;
      else if(SC_public_key_encrypt(sc, p_secret.m_buf(), p_secret.length(), ct, sizeof(ct), &ct_len,
				    RSA_PKCS1_OAEP_PADDING) != 0) {
	err << clear << "Cannot read the cert of user " << username << " from the card: " << sc->err_string;
      }
      else rv = 0;
    }
    else {
      SmartCardOB cert;
      gxString cerr_str;
      if(EPDBReadSmartCardCertFile(&cert, source.c_str(), cerr_str) != 0) err = cerr_str;
      else if(SC_cert_file_public_key_encrypt(&cert, p_secret.m_buf(), p_secret.length(), ct, sizeof(ct), &ct_len,
					      RSA_PKCS1_OAEP_PADDING) != 0) {
	err << clear << "Cannot wrap the key with the cert " << source << " of user " << username << ": " << cert.err_string;
      }
      else rv = 0;
    }
  }
#endif
  else {
    err << clear << "Unsupported user type for " << username;
  }
  p_secret.Clear(1);
  if(rv == 0 && !epdb_rsa_size_ok(ct_len, err)) rv = -1; // 11/19/2026: The crypto policy
  if(rv != 0) {
    OPENSSL_cleanse(r, sizeof(r));
    return -1;
  }
  if(hybrid) {
    OPENSSL_cleanse(KEY, sizeof(KEY));
    rv = epdb_hybrid_block(type == 1 ? DB_AUTH_BLOCK_TYPE_RSA_HYBRID : DB_AUTH_BLOCK_TYPE_SMARTCARD_HYBRID, master, db_id,
			   username, ct, ct_len, r, *pq_source, block, err);
    OPENSSL_cleanse(r, sizeof(r));
    return rv;
  }
  if(AES_HMAC(KEY, sizeof(KEY), ct, ct_len, hash, sizeof(hash)) != AES_NO_ERROR) {
    err << clear << "Cannot compute the user block HMAC";
    return -1;
  }
  OPENSSL_cleanse(KEY, sizeof(KEY));
  char username_buf[1024];
  memset(username_buf, 0, sizeof(username_buf));
  gxsBase64Encode(username.c_str(), username_buf, username.length());
  block.Clear();
  block.block_header.FormatHeader();
  block.block_header.version = STATIC_DATA_BLOCK_VERSION_V2;
  block.block_header.block_type = type;
  block.block_header.block_status = DB_AUTH_BLOCK_STATUS_OAEP_MASTER;
  block.block_header.ciphertext_len = ct_len;
  block.block_header.block_len = ct_len + sizeof(hash);
  block.block_header.username_len = strlen(username_buf);
  block.rsa_ciphertext.Cat(ct, ct_len);
  block.hmac.Cat(hash, sizeof(hash));
  block.username = username;
  block.username_encoded = username_buf;
  return 0;
}

static int epdb_rekey_copy(POD *old_pod, POD *new_pod, MemoryBuffer &old_keyset, MemoryBuffer &secret,
			   gxList<EPDBRekeyUser> &keep, SmartCardOB *sc, MemoryBuffer &keyset, gxString &err)
// Writes the rekeyed database: static areas, a new v2 header and keys,
// the new user blocks, the config and the records
{
  gxDatabase *of = old_pod->OpenDataFile();
  gxDatabase *nf = new_pod->OpenDataFile();
  const unsigned area_size = DB_CONFIG_STATIC_AREA_SIZE + DB_AUTH_STATIC_AREA_SIZE;
  unsigned char *area = new unsigned char[area_size];
  AES_fillrand(area, area_size);
  int rv = 0;
  if(nf->Write(area, area_size, (FAU_t)nf->FileHeaderSize()) != gxDBASE_NO_ERROR) {
    err << clear << "Error writing the static areas";
    rv = -1;
  }
  delete[] area;
  if(rv != 0) return rv;

  EPDBHeaderExt x;
  EPDBReadExt(of, x);
  if(EPDBInitV2(nf, secret, keyset, err) != 0) return -1;
  x.key_generation++;
  x.rekey_time = (unsigned long long)time(0);
  {
    unsigned char hdr[EPDB_V2_HEADER_LEN];
    if(EPDBReadHeader(nf, hdr) != 1) return -1;
    epdb_put_ext(hdr, x);
    if(nf->Write(hdr, sizeof(hdr), epdb_header_address(nf)) != gxDBASE_NO_ERROR) {
      err << clear << "Cannot write the database v2 header";
      return -1;
    }
  }

  // Control block and in-file access log ring, re-encrypted under the
  // new key
  {
    unsigned char ctl[FC_CTL_LEN];
    if(of->Read(ctl, sizeof(ctl), epdb_config_address(of, EPDB_CTL_OFFSET)) == gxDBASE_NO_ERROR) {
      FCControlBlock c;
      if(FC_ctl_read(ctl, c)) {
	c.failed = 0;
	FC_ctl_write(ctl, c);
	nf->Write(ctl, sizeof(ctl), epdb_config_address(nf, EPDB_CTL_OFFSET));
      }
    }
    if(x.flags & EPDB_EXT_LOG_IN_FILE) {
      unsigned len = FC_ring_size(EPDB_RING_ENTRIES);
      unsigned char *ring = new unsigned char[len];
      gxString rerr;
      int ok = epdb_ring_io(of, ring, 0) &&
	FC_ring_rekey(ring, len, EPDBKeysetKey(old_keyset, EPDB_KEY_MASTER), EPDBKeysetID(old_keyset), EPDB_V2_ID_LEN,
		      EPDBKeysetKey(keyset, EPDB_KEY_MASTER), EPDBKeysetID(keyset), EPDB_V2_ID_LEN, rerr);
      if(!ok) ok = FC_ring_init(ring, len, EPDBKeysetKey(keyset, EPDB_KEY_MASTER), EPDBKeysetID(keyset), EPDB_V2_ID_LEN);
      if(ok) epdb_ring_io(nf, ring, 1);
      delete[] ring;
    }
  }

  // New user blocks
  {
    DatabaseUserAuth db_auth;
    db_auth.f = nf;
    db_auth.static_data = new unsigned char[db_auth.static_data_size];
    for(gxListNode<EPDBRekeyUser> *p = keep.GetHead(); rv == 0 && p; p = p->next) {
      StaticDataBlock blk;
      if(EPDBBlockIsKMS(p->data.block_type)) { // 12/27/2026: Wrapped again by the key server
	if(!p->data.kms_wrap ||
	   p->data.kms_wrap(p->data.kms_ctx, p->data.source, EPDBKeysetID(keyset), EPDBKeysetKey(keyset, EPDB_KEY_MASTER),
			    blk, err) != 0) {
	  if(!p->data.kms_wrap) err << clear << "No key server settings for " << p->data.username;
	  rv = -1;
	  break;
	}
	db_auth.static_block_list.Add(blk);
	continue;
      }
      if(epdb_make_block(p->data.block_type, EPDBKeysetKey(keyset, EPDB_KEY_MASTER), p->data.username,
			 p->data.source, sc, blk, err, EPDBKeysetID(keyset), &p->data.pq_source) != 0) {
	rv = -1;
	break;
      }
      db_auth.static_block_list.Add(blk);
    }
    if(rv == 0 && (db_auth.UpdateStaticData() != 0 || db_auth.WriteStaticDataArea() != 0)) {
      err = db_auth.err;
      rv = -1;
    }
    if(rv != 0) return rv;
  }

  // Config strings
  gxDatabaseConfig cfg;
  if(!cfg.ReadConfig(of)) {
    err << clear << "Error reading the database config";
    return -1;
  }
  DBString *strings[64];
  int ns = epdb_config_strings(cfg, strings, 64);
  for(int i = 0; i < ns; i++) {
    if(epdb_reencrypt(*strings[i], old_keyset, keyset, err) != 0) return -1;
  }
  if(!cfg.WriteConfig(nf)) {
    err << clear << "Error writing the database config";
    return -1;
  }

  // Records in data file order
  EPDBAddressList list;
  if(epdb_walk_objects(of, epdb_addr_visit, &list, err) != 0) return -1;
  MemoryBuffer saved_key = DBStringConfig::crypt_key;
  int saved_case = DBStringConfig::DBStringCaseCompare;
  DBStringConfig::crypt_key = keyset;
  DBStringConfig::DBStringCaseCompare = 0;
  for(unsigned r = 0; rv == 0 && r < list.num; r++) {
    INFOHOG in(old_pod);
    if(!in.ReadObject(list.addr[r])) {
      err << clear << "Error reading a database record";
      rv = -1;
      break;
    }
    INFOHOG out(new_pod, in.GetNumMembers());
    for(unsigned i = 0; rv == 0 && i < in.GetNumMembers(); i++) {
      unsigned len = in.GetMemberLen(i);
      if(len == 0) continue;
      if(len == sizeof(DBString)) {
	DBString s;
	memmove(s.GetSPtr(), in.GetMember(i), sizeof(DBString));
	if(epdb_reencrypt(s, old_keyset, keyset, err) != 0) { rv = -1; break; }
	out.SetMember(&s, sizeof(s), i);
      }
      else {
	out.SetMember(in.GetMember(i), len, i);
      }
    }
    if(rv == 0 && !out.WriteObject()) {
      err << clear << "Error writing a database record";
      rv = -1;
    }
  }
  DBStringConfig::crypt_key = saved_key;
  DBStringConfig::DBStringCaseCompare = saved_case;
  saved_key.Clear(1);
  if(rv != 0) return rv;
  new_pod->Flush();
  return EPDBSeal(nf, keyset, err);
}

int EPDBRekey(const char *data_file, const MemoryBuffer &old_keyset_in, const MemoryBuffer *new_secret,
	      gxList<EPDBRekeyUser> &keep, SmartCardOB *sc, int keep_backup,
	      MemoryBuffer &new_keyset, gxString &backup_data_file, gxString &err, int dry_run)
{
  err.Clear();
  backup_data_file.Clear();
  new_keyset.Clear(1);
  // 10/31/2026: Not while another program writes the database
  EPDBLockScope write_lock(data_file);
  if(!write_lock.Held()) {
    err << clear << write_lock.err;
    return -1;
  }
  gxString dfile(data_file);
  if(epdb_check_db_name(dfile, err) != 0) return -1;
  MemoryBuffer old_keyset(old_keyset_in);
  if(!EPDBIsKeyset(old_keyset)) {
    err << clear << "A rekey needs a v2 database, upgrade it first with --upgrade-db";
    return -1;
  }
  MemoryBuffer secret;
  if(new_secret) secret = *new_secret;
  else {
    unsigned char rnd[32]; // Nobody knows this secret
    if(!FC_rand_bytes(rnd, sizeof(rnd), 1)) {
      err << clear << "Cannot generate random data";
      return -1;
    }
    secret.Cat(rnd, sizeof(rnd));
    OPENSSL_cleanse(rnd, sizeof(rnd));
  }
  if(!new_secret && !keep.GetHead()) {
    err << clear << "The rekey would leave no password and no RSA or smart card user, nothing could open the database";
    return -1;
  }
  // 12/27/2026: A KMS block is never the only way in: the password or key
  // file opens the database when no key server answers
  if(!new_secret) {
    for(gxListNode<EPDBRekeyUser> *p = keep.GetHead(); p; p = p->next) {
      if(EPDBBlockIsKMS(p->data.block_type)) {
	err << clear << "A KMS block needs the database password or key file as the way in when the key server "
	    << "cannot answer: keep the password, or drop the KMS blocks too";
	return -1;
      }
    }
  }
  gxString ifile = ReplaceFileExtension(dfile, ".ehx");
  gxString tdfile = ReplaceFileExtension(dfile, ".rekey.ehd");
  gxString tifile = ReplaceFileExtension(dfile, ".rekey.ehx");
  if(futils_exists(tdfile.c_str()) || futils_exists(tifile.c_str())) {
    err << clear << tdfile.c_str() << " exists from an earlier rekey that did not finish, check it and remove it";
    return -1;
  }
  POD *old_pod = epdb_open_pod(dfile, ifile, gxDBASE_READONLY, err);
  if(!old_pod) return -1;
  MemoryBuffer keyset;
  int rv = 0;
  {
    POD *new_pod = epdb_open_pod(tdfile, tifile, gxDBASE_READWRITE, err);
    if(!new_pod) rv = -1;
    else {
#if defined (__UNIX__)
      chmod(tdfile.c_str(), 0600);
      chmod(tifile.c_str(), 0600);
#endif
      rv = epdb_rekey_copy(old_pod, new_pod, old_keyset, secret, keep, sc, keyset, err);
      delete new_pod;
    }
  }
  // The new database must open with the new key and hold the same data
  if(rv == 0) {
    POD *chk = epdb_open_pod(tdfile, tifile, gxDBASE_READONLY, err);
    MemoryBuffer keyset2;
    int aes_error = 0;
    if(!chk) rv = -1;
    if(rv == 0 && EPDBUnlock(chk->OpenDataFile(), secret, keyset2, err, aes_error) != 0) rv = -1;
    if(rv == 0 && EPDBVerify(chk, keyset2, err) != 0) rv = -1;
    if(rv == 0) {
      EPDBRecordList a, b;
      a.key = &old_keyset;
      b.key = &keyset2;
      if(epdb_walk_objects(old_pod->OpenDataFile(), epdb_record_text_visit, &a, err) != 0 ||
	 epdb_walk_objects(chk->OpenDataFile(), epdb_record_text_visit, &b, err) != 0) {
	err << clear << "Cannot read the records to check the rekey";
	rv = -1;
      }
      gxListNode<gxString> *pa = a.records.GetHead(), *pb = b.records.GetHead();
      while(rv == 0 && (pa || pb)) {
	if(!pa || !pb || pa->data != pb->data) {
	  err << clear << "The rekeyed records do not match the original records";
	  rv = -1;
	  break;
	}
	pa = pa->next;
	pb = pb->next;
      }
      epdb_wipe_list(a.records);
      epdb_wipe_list(b.records);
    }
    // Each kept user block must be readable and hold the new master key
    // (checked for the format; the private keys are not available here)
    keyset2.Clear(1);
    if(chk) delete chk;
  }
  delete old_pod;
  if(rv == 0 && !dry_run) rv = epdb_replace_db(dfile, ifile, tdfile, tifile, keep_backup, "rekey-backup",
					       backup_data_file, err);
  secret.Clear(1);
  old_keyset.Clear(1);
  if(rv == 0 && dry_run) {
    futils_remove(tdfile.c_str());
    futils_remove(tifile.c_str());
  }
  if(rv != 0) {
    gxString keep_err = err;
    futils_remove(tdfile.c_str());
    futils_remove(tifile.c_str());
    err = keep_err;
    keyset.Clear(1);
    return -1;
  }
  new_keyset = keyset;
  keyset.Clear(1);
  return 0;
}

int EPDBDestroy(const char *data_file, gxString &err)
{
  gxString dfile(data_file);
  gxString ifile = ReplaceFileExtension(dfile, ".ehx");
  int rv = 0;
  FAU_t hs = 0;
  {
    gxDatabase f;
    if(f.Open(data_file, gxDBASE_READWRITE) != gxDBASE_NO_ERROR) {
      err << clear << "Cannot open " << data_file << " for writing";
      return -1;
    }
    hs = (FAU_t)f.FileHeaderSize();
    FCControlBlock c;
    EPDBReadControl(&f, c);
    c.destroyed = 1;
    c.destroyed_time = (unsigned long long)time(0);
    f.Close();
    // Data file: everything after the DataReel file header, except the
    // v2 header magic and the control block, so the tools can still say
    // what happened
    FILE *fp = fopen(data_file, "r+b");
    if(!fp) {
      err << clear << "Cannot open " << data_file << " for writing";
      return -1;
    }
    fseek(fp, 0, SEEK_END);
    FAU_t eof = (FAU_t)ftell(fp);
    FAU_t v2 = hs + EPDB_V2_HEADER_OFFSET;
    FAU_t ctl = hs + EPDB_CTL_OFFSET;
    if(FC_shred_range(fp, hs, v2 - hs) != 0 ||
       FC_shred_range(fp, v2 + 8, ctl - (v2 + 8)) != 0 ||
       (eof > ctl + FC_CTL_LEN && FC_shred_range(fp, ctl + FC_CTL_LEN, eof - (ctl + FC_CTL_LEN)) != 0)) {
      rv = -1;
    }
    unsigned char buf[FC_CTL_LEN];
    FC_ctl_write(buf, c);
    if(fseek(fp, (long)ctl, SEEK_SET) != 0 || fwrite(buf, 1, sizeof(buf), fp) != sizeof(buf)) rv = -1;
    if(fclose(fp) != 0) rv = -1;
    if(FC_fsync_file(data_file) != 0) rv = -1;
  }
  // Index file: the keys are encrypted record names
  FILE *ip = fopen(ifile.c_str(), "r+b");
  if(ip) {
    fseek(ip, 0, SEEK_END);
    FAU_t eof = (FAU_t)ftell(ip);
    if(eof > hs && FC_shred_range(ip, hs, eof - hs) != 0) rv = -1;
    if(fclose(ip) != 0) rv = -1;
    FC_fsync_file(ifile.c_str());
  }
  if(rv != 0) err << clear << "Error overwriting " << data_file;
  return rv;
}


// ----------------------------------------------------------- //
// 11/26/2026: SSH public keys, new RSA key pairs and key files
// ----------------------------------------------------------- //
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/rand.h>
#include <openssl/bn.h>
#include <openssl/rsa.h>
#if OPENSSL_VERSION_NUMBER >= 0x30000000L
#include <openssl/param_build.h>
#include <openssl/core_names.h>
#include <openssl/encoder.h>
#include <openssl/params.h>
#endif

static int EPDBKeyHas(const char *key, unsigned len, const char *s)
{
  unsigned n = (unsigned)strlen(s);
  for(unsigned i = 0; i + n <= len; i++) {
    if(memcmp(key + i, s, n) == 0) return 1;
  }
  return 0;
}

static unsigned EPDBSkipSpace(const char *key, unsigned len, unsigned i)
{
  while(i < len && (key[i] == ' ' || key[i] == '\t' || key[i] == '\r' || key[i] == '\n')) i++;
  return i;
}

static int EPDBBase64Decode(const gxString &b64, MemoryBuffer &out)
// Base64 without white space to bytes. Returns 0 if successful.
{
  out.Clear(1);
  gxString t;
  for(unsigned i = 0; i < b64.length(); i++) {
    char c = b64[i];
    if(c == ' ' || c == '\t' || c == '\r' || c == '\n') continue;
    t << c;
  }
  if(t.length() == 0 || (t.length() % 4) != 0 || t.length() > 65536) return -1;
  unsigned char *buf = new unsigned char[t.length()];
  int n = EVP_DecodeBlock(buf, (const unsigned char *)t.c_str(), (int)t.length());
  if(n < 0) {
    delete[] buf;
    return -1;
  }
  if(t[t.length()-1] == '=') n--;
  if(t[t.length()-2] == '=') n--;
  out.Cat(buf, (unsigned)n);
  memset(buf, 0, t.length());
  delete[] buf;
  return 0;
}

static int EPDBSSHString(const MemoryBuffer &blob, unsigned &pos, const unsigned char **p, unsigned &len)
// One SSH wire format string (4 byte big endian length, then the bytes)
{
  const unsigned char *b = (const unsigned char *)blob.m_buf();
  if(pos + 4 > blob.length()) return -1;
  len = ((unsigned)b[pos] << 24) | ((unsigned)b[pos+1] << 16) | ((unsigned)b[pos+2] << 8) | (unsigned)b[pos+3];
  pos += 4;
  if(len > blob.length() - pos) return -1;
  *p = b + pos;
  pos += len;
  return 0;
}

static int EPDBSSHBlobToPEM(const MemoryBuffer &blob, gxString &pem, gxString &err)
// An "ssh-rsa" public key blob (RFC 4253: string "ssh-rsa", mpint e,
// mpint n) as a PEM SubjectPublicKeyInfo
{
  unsigned pos = 0, len = 0;
  const unsigned char *p = 0;
  if(EPDBSSHString(blob, pos, &p, len) != 0) {
    err << clear << "The SSH public key is damaged";
    return -1;
  }
  gxString type;
  type.InsertAt(0, (const char *)p, len);
  if(type != "ssh-rsa") {
    err << clear << "The SSH key is a " << type.c_str() << " key. Only RSA keys (ssh-rsa) can be used, make one with "
	<< "ssh-keygen -t rsa -b 3072 or Tools, Generate RSA Key Pair";
    return -1;
  }
  const unsigned char *ep = 0, *np = 0;
  unsigned elen = 0, nlen = 0;
  if(EPDBSSHString(blob, pos, &ep, elen) != 0 || EPDBSSHString(blob, pos, &np, nlen) != 0 ||
     elen == 0 || nlen == 0) {
    err << clear << "The SSH public key is damaged";
    return -1;
  }
  BIGNUM *e = BN_bin2bn(ep, (int)elen, 0);
  BIGNUM *n = BN_bin2bn(np, (int)nlen, 0);
  EVP_PKEY *pkey = 0;
#if OPENSSL_VERSION_NUMBER >= 0x30000000L
  OSSL_PARAM_BLD *bld = OSSL_PARAM_BLD_new();
  OSSL_PARAM *params = 0;
  if(e && n && bld && OSSL_PARAM_BLD_push_BN(bld, OSSL_PKEY_PARAM_RSA_N, n) == 1 &&
     OSSL_PARAM_BLD_push_BN(bld, OSSL_PKEY_PARAM_RSA_E, e) == 1) {
    params = OSSL_PARAM_BLD_to_param(bld);
  }
  EVP_PKEY_CTX *ctx = params ? EVP_PKEY_CTX_new_from_name(AES_get_libctx(), "RSA", 0) : 0;
  if(!ctx || EVP_PKEY_fromdata_init(ctx) != 1 || EVP_PKEY_fromdata(ctx, &pkey, EVP_PKEY_PUBLIC_KEY, params) != 1) {
    pkey = 0;
  }
  if(ctx) EVP_PKEY_CTX_free(ctx);
  if(params) OSSL_PARAM_free(params);
  if(bld) OSSL_PARAM_BLD_free(bld);
  BN_free(e);
  BN_free(n);
#else
  RSA *rsa = RSA_new();
  if(rsa && e && n && RSA_set0_key(rsa, n, e, 0) == 1) {
    e = n = 0; // Owned by rsa
    pkey = EVP_PKEY_new();
    if(pkey && EVP_PKEY_assign_RSA(pkey, rsa) == 1) rsa = 0;
    else if(pkey) { EVP_PKEY_free(pkey); pkey = 0; }
  }
  if(rsa) RSA_free(rsa);
  if(e) BN_free(e);
  if(n) BN_free(n);
#endif
  if(!pkey) {
    err << clear << "Cannot read the RSA numbers of the SSH public key";
    return -1;
  }
  BIO *bio = BIO_new(BIO_s_mem());
  int ok = bio && PEM_write_bio_PUBKEY(bio, pkey) == 1;
  EVP_PKEY_free(pkey);
  if(ok) {
    char *d = 0;
    long dlen = BIO_get_mem_data(bio, &d);
    pem.Clear();
    pem.InsertAt(0, d, (unsigned)dlen);
  }
  if(bio) BIO_free_all(bio);
  if(!ok) err << clear << "Cannot write the SSH public key as PEM";
  return ok ? 0 : -1;
}

int EPDBPublicKeyToPEM(char key[], unsigned key_buf_len, unsigned *key_len, gxString &err)
{
  unsigned len = *key_len;
  unsigned i = EPDBSkipSpace(key, len, 0);
  gxString b64;
  int ssh = 0;
  if(len - i >= 4 && (memcmp(key + i, "ssh-", 4) == 0 || memcmp(key + i, "ecdsa-", 6) == 0)) {
    // OpenSSH one line format: type base64 [comment]
    unsigned j = i;
    while(j < len && key[j] != ' ' && key[j] != '\t') j++;
    j = EPDBSkipSpace(key, len, j);
    while(j < len && key[j] != ' ' && key[j] != '\t' && key[j] != '\r' && key[j] != '\n') b64 << key[j++];
    ssh = 1;
  }
  else if(EPDBKeyHas(key, len, "---- BEGIN SSH2 PUBLIC KEY ----")) {
    // RFC 4716 (PuTTYgen, Windows): header lines "Name: value" (a line
    // ending in \ continues), then base64 lines
    gxString text;
    text.InsertAt(0, key, len);
    int in_key = 0, cont = 0;
    gxString line;
    for(unsigned k = 0; k <= text.length(); k++) {
      if(k < text.length() && text[k] != '\n') { if(text[k] != '\r') line << text[k]; continue; }
      line.TrimLeadingSpaces();
      line.TrimTrailingSpaces();
      if(line.Find("---- BEGIN SSH2 PUBLIC KEY") == 0) in_key = 1;
      else if(line.Find("---- END SSH2 PUBLIC KEY") == 0) in_key = 0;
      else if(in_key) {
	int was_cont = cont;
	cont = line.length() > 0 && line[line.length()-1] == '\\';
	if(!was_cont && line.Find(":") == -1) b64 << line;
      }
      line.Clear();
    }
    ssh = 1;
  }
  if(!ssh) return 0; // PEM, or something the PEM reader reports
  MemoryBuffer blob;
  if(EPDBBase64Decode(b64, blob) != 0) {
    err << clear << "The SSH public key is not valid base64";
    return -1;
  }
  gxString pem;
  int rv = EPDBSSHBlobToPEM(blob, pem, err);
  blob.Clear(1);
  if(rv != 0) return -1;
  if(pem.length() >= key_buf_len) {
    err << clear << "The SSH public key is too long";
    return -1;
  }
  memset(key, 0, key_buf_len);
  memcpy(key, pem.c_str(), pem.length());
  *key_len = pem.length();
  return 0;
}

int EPDBReadPublicKeyFile(const char *fname, char key[], unsigned key_buf_len, unsigned *key_len, gxString &err)
{
  int has_passphrase = 0;
  *key_len = 0;
  if(RSA_read_key_file(fname, key, key_buf_len, key_len, &has_passphrase) != RSA_NO_ERROR) {
    err << clear << "Cannot read the public key file " << fname;
    return -1;
  }
  if(EPDBPublicKeyToPEM(key, key_buf_len, key_len, err) != 0) {
    gxString m;
    m << fname << ": " << err.c_str();
    err = m;
    return -1;
  }
  return 0;
}

int EPDBCheckPrivateKeyFormat(const char key[], unsigned len, const char *fname, gxString &err)
{
  if(len >= 19 && memcmp(key, "PuTTY-User-Key-File", 19) == 0) {
    err << clear << fname << " is a PuTTY key (.ppk), which this program cannot read. In PuTTYgen load it and use "
	<< "Conversions, Export OpenSSH key, then use the exported file";
    return -1;
  }
  return 0;
}

#if OPENSSL_VERSION_NUMBER >= 0x30000000L
static int EPDBEncodeKey(EVP_PKEY *pkey, int selection, const char *structure,
			 const MemoryBuffer *passphrase, BIO *bio)
{
  OSSL_ENCODER_CTX *ectx = OSSL_ENCODER_CTX_new_for_pkey(pkey, selection, "PEM", structure, 0);
  if(!ectx || OSSL_ENCODER_CTX_get_num_encoders(ectx) == 0) {
    if(ectx) OSSL_ENCODER_CTX_free(ectx);
    return 0;
  }
  int ok = 1;
  if(passphrase) {
    ok = OSSL_ENCODER_CTX_set_cipher(ectx, "AES-256-CBC", 0) == 1 &&
      OSSL_ENCODER_CTX_set_passphrase(ectx, (const unsigned char *)passphrase->m_buf(), passphrase->length()) == 1;
  }
  if(ok) ok = OSSL_ENCODER_to_bio(ectx, bio) == 1;
  OSSL_ENCODER_CTX_free(ectx);
  return ok;
}
#endif

static int EPDBWritePrivateBytes(const char *fname, const char *data, unsigned len, gxString &err)
{
  if(!cryptdb_create_private_file(fname)) {
    err << clear << "Cannot create " << fname << " (it must not exist yet)";
    return 0;
  }
  FILE *fp = fopen(fname, "wb");
  int ok = fp && fwrite(data, 1, (size_t)len, fp) == (size_t)len;
  if(fp && fclose(fp) != 0) ok = 0;
  if(!ok) {
    err << clear << "Error writing " << fname;
    futils_remove(fname);
  }
  return ok;
}

int EPDBGenerateRSAKeyPair(const char *priv_file, unsigned bits, const MemoryBuffer &passphrase,
			   gxString &pub_file, gxString &err)
{
  pub_file << clear << priv_file << ".pub.pem";
  if(bits == 0) bits = 3072;
  if(bits < FC_min_rsa_bits()) bits = FC_min_rsa_bits();
  if(bits != 2048 && bits != 3072 && bits != 4096) {
    err << clear << "The RSA key size must be 2048, 3072 or 4096 bits";
    return 0;
  }
  if(passphrase.length() < AES_MIN_SECRET_LEN) {
    err << clear << "The private key passphrase must be at least " << AES_MIN_SECRET_LEN << " characters long";
    return 0;
  }
  if(futils_exists(priv_file) || futils_exists(pub_file.c_str())) {
    err << clear << priv_file << " or " << pub_file << " already exists, nothing was written";
    return 0;
  }
  EVP_PKEY *pkey = 0;
#if OPENSSL_VERSION_NUMBER >= 0x30000000L
  EVP_PKEY_CTX *ctx = EVP_PKEY_CTX_new_from_name(AES_get_libctx(), "RSA", 0);
#else
  EVP_PKEY_CTX *ctx = EVP_PKEY_CTX_new_id(EVP_PKEY_RSA, 0);
#endif
  int ok = ctx && EVP_PKEY_keygen_init(ctx) == 1 && EVP_PKEY_CTX_set_rsa_keygen_bits(ctx, (int)bits) == 1 &&
    EVP_PKEY_keygen(ctx, &pkey) == 1;
  if(ctx) EVP_PKEY_CTX_free(ctx);
  if(!ok || !pkey) {
    err << clear << "Cannot generate an RSA key of " << bits << " bits";
    return 0;
  }
  BIO *priv = BIO_new(BIO_s_mem());
  BIO *pub = BIO_new(BIO_s_mem());
#if OPENSSL_VERSION_NUMBER >= 0x30000000L
  ok = priv && pub &&
    EPDBEncodeKey(pkey, EVP_PKEY_KEYPAIR, "PrivateKeyInfo", &passphrase, priv) &&
    EPDBEncodeKey(pkey, EVP_PKEY_PUBLIC_KEY, "SubjectPublicKeyInfo", 0, pub);
#else
  ok = priv && pub &&
    PEM_write_bio_PKCS8PrivateKey(priv, pkey, EVP_aes_256_cbc(), (char *)passphrase.m_buf(),
				  (int)passphrase.length(), 0, 0) == 1 &&
    PEM_write_bio_PUBKEY(pub, pkey) == 1;
#endif
  EVP_PKEY_free(pkey);
  if(!ok) err << clear << "Cannot write the RSA key as PEM";
  if(ok) {
    char *d = 0;
    long n = BIO_get_mem_data(priv, &d);
    ok = EPDBWritePrivateBytes(priv_file, d, (unsigned)n, err);
  }
  if(ok) {
    char *d = 0;
    long n = BIO_get_mem_data(pub, &d);
    FILE *fp = fopen(pub_file.c_str(), "wb");
    ok = fp && fwrite(d, 1, (size_t)n, fp) == (size_t)n;
    if(fp && fclose(fp) != 0) ok = 0;
    if(!ok) {
      err << clear << "Error writing " << pub_file;
      futils_remove(pub_file.c_str());
      futils_remove(priv_file);
    }
  }
  if(priv) BIO_free_all(priv);
  if(pub) BIO_free_all(pub);
  return ok;
}

int EPDBGenerateKeyFile(const char *fname, unsigned len, gxString &err)
{
  if(len == 0) len = 128;
  if(len < 32 || len > 4096) {
    err << clear << "The key file size must be 32 to 4096 bytes";
    return 0;
  }
  if(futils_exists(fname)) {
    err << clear << fname << " already exists, nothing was written";
    return 0;
  }
  unsigned char *buf = new unsigned char[len];
#if OPENSSL_VERSION_NUMBER >= 0x30000000L
  int ok = RAND_bytes_ex(AES_get_libctx(), buf, len, 256) == 1;
#else
  int ok = RAND_bytes(buf, (int)len) == 1;
#endif
  if(!ok) err << clear << "Cannot make random bytes for the key file";
  else ok = EPDBWritePrivateBytes(fname, (const char *)buf, len, err);
  memset(buf, 0, len);
  delete[] buf;
  return ok;
}


// ----------------------------------------------------------- //
// 11/26/2026: OpenSSH format private keys ("BEGIN OPENSSH PRIVATE KEY",
// what ssh-keygen writes since OpenSSH 7.8). The key is decrypted with
// bcrypt_pbkdf (the OpenBSD algorithm, written here from its
// description: OpenSSL has no bcrypt) and AES, and handed to the RSA
// code as a PEM key in memory. The file is not changed.
// ----------------------------------------------------------- //
#include "epdb_bf_init.h"
#include <openssl/sha.h>

struct EPDBBlowfish {
  unsigned int S[4][256];
  unsigned int P[18];
};

static inline unsigned int EPDBBfF(const EPDBBlowfish *c, unsigned int x)
{
  return ((c->S[0][x >> 24] + c->S[1][(x >> 16) & 0xff]) ^ c->S[2][(x >> 8) & 0xff]) + c->S[3][x & 0xff];
}

static void EPDBBfEncipher(const EPDBBlowfish *c, unsigned int *xl, unsigned int *xr)
{
  unsigned int L = *xl, R = *xr;
  L ^= c->P[0];
  for(int i = 1; i <= 16; i += 2) {
    R ^= EPDBBfF(c, L) ^ c->P[i];
    L ^= EPDBBfF(c, R) ^ c->P[i+1];
  }
  *xl = R ^ c->P[17];
  *xr = L;
}

static unsigned int EPDBBfStream2Word(const unsigned char *data, unsigned databytes, unsigned *current)
{
  unsigned int temp = 0;
  unsigned j = *current;
  for(int i = 0; i < 4; i++, j++) {
    if(j >= databytes) j = 0;
    temp = (temp << 8) | data[j];
  }
  *current = j;
  return temp;
}

static void EPDBBfInit(EPDBBlowfish *c)
{
  memcpy(c->P, epdb_bf_init_P, sizeof(c->P));
  memcpy(c->S, epdb_bf_init_S, sizeof(c->S));
}

static void EPDBBfExpandState(EPDBBlowfish *c, const unsigned char *data, unsigned databytes,
			      const unsigned char *key, unsigned keybytes)
// The expensive key schedule: data (the salt) is mixed in. data == 0 is
// Blowfish_expand0state.
{
  unsigned j = 0;
  for(int i = 0; i < 18; i++) c->P[i] ^= EPDBBfStream2Word(key, keybytes, &j);
  j = 0;
  unsigned int l = 0, r = 0;
  for(int i = 0; i < 18; i += 2) {
    if(data) {
      l ^= EPDBBfStream2Word(data, databytes, &j);
      r ^= EPDBBfStream2Word(data, databytes, &j);
    }
    EPDBBfEncipher(c, &l, &r);
    c->P[i] = l;
    c->P[i+1] = r;
  }
  for(int i = 0; i < 4; i++) {
    for(int k = 0; k < 256; k += 2) {
      if(data) {
	l ^= EPDBBfStream2Word(data, databytes, &j);
	r ^= EPDBBfStream2Word(data, databytes, &j);
      }
      EPDBBfEncipher(c, &l, &r);
      c->S[i][k] = l;
      c->S[i][k+1] = r;
    }
  }
}

static void EPDBBcryptHash(const unsigned char sha2pass[64], const unsigned char sha2salt[64], unsigned char out[32])
{
  static const unsigned char ciphertext[] = "OxychromaticBlowfishSwatDynamite";
  EPDBBlowfish st;
  unsigned int cdata[8];
  EPDBBfInit(&st);
  EPDBBfExpandState(&st, sha2salt, 64, sha2pass, 64);
  for(int i = 0; i < 64; i++) {
    EPDBBfExpandState(&st, 0, 0, sha2salt, 64);
    EPDBBfExpandState(&st, 0, 0, sha2pass, 64);
  }
  unsigned j = 0;
  for(int i = 0; i < 8; i++) cdata[i] = EPDBBfStream2Word(ciphertext, 32, &j);
  for(int i = 0; i < 64; i++) {
    for(int b = 0; b < 8; b += 2) EPDBBfEncipher(&st, &cdata[b], &cdata[b+1]);
  }
  for(int i = 0; i < 8; i++) {
    out[4*i+3] = (unsigned char)((cdata[i] >> 24) & 0xff);
    out[4*i+2] = (unsigned char)((cdata[i] >> 16) & 0xff);
    out[4*i+1] = (unsigned char)((cdata[i] >> 8) & 0xff);
    out[4*i+0] = (unsigned char)(cdata[i] & 0xff);
  }
  OPENSSL_cleanse(cdata, sizeof(cdata));
  OPENSSL_cleanse(&st, sizeof(st));
}

static int EPDBSHA512(const unsigned char *d, size_t n, unsigned char out[64])
{
  unsigned int len = 0;
  return EVP_Digest(d, n, out, &len, EVP_sha512(), 0) == 1 && len == 64;
}

static int EPDBBcryptPBKDF(const char *pass, size_t passlen, const unsigned char *salt, size_t saltlen,
			   unsigned char *key, size_t keylen, unsigned rounds)
// bcrypt_pbkdf() as in OpenBSD and OpenSSH. Returns 0 if successful.
{
  if(rounds < 1 || passlen == 0 || saltlen == 0 || saltlen > 1024 || keylen == 0 || keylen > 32 * 32) return -1;
  unsigned char sha2pass[64], sha2salt[64], out[32], tmpout[32];
  size_t origkeylen = keylen;
  size_t stride = (keylen + sizeof(out) - 1) / sizeof(out);
  size_t amt = (keylen + stride - 1) / stride;
  unsigned char *countsalt = new unsigned char[saltlen + 4];
  memcpy(countsalt, salt, saltlen);
  int ok = EPDBSHA512((const unsigned char *)pass, passlen, sha2pass);
  for(unsigned count = 1; ok && keylen > 0; count++) {
    countsalt[saltlen+0] = (unsigned char)((count >> 24) & 0xff);
    countsalt[saltlen+1] = (unsigned char)((count >> 16) & 0xff);
    countsalt[saltlen+2] = (unsigned char)((count >> 8) & 0xff);
    countsalt[saltlen+3] = (unsigned char)(count & 0xff);
    ok = EPDBSHA512(countsalt, saltlen + 4, sha2salt);
    if(!ok) break;
    EPDBBcryptHash(sha2pass, sha2salt, tmpout);
    memcpy(out, tmpout, sizeof(out));
    for(unsigned i = 1; ok && i < rounds; i++) {
      ok = EPDBSHA512(tmpout, sizeof(tmpout), sha2salt);
      EPDBBcryptHash(sha2pass, sha2salt, tmpout);
      for(size_t k = 0; k < sizeof(out); k++) out[k] ^= tmpout[k];
    }
    if(amt > keylen) amt = keylen;
    size_t i;
    for(i = 0; i < amt; i++) {
      size_t dest = i * stride + (count - 1);
      if(dest >= origkeylen) break;
      key[dest] = out[i];
    }
    keylen -= i;
  }
  OPENSSL_cleanse(sha2pass, sizeof(sha2pass));
  OPENSSL_cleanse(sha2salt, sizeof(sha2salt));
  OPENSSL_cleanse(out, sizeof(out));
  OPENSSL_cleanse(tmpout, sizeof(tmpout));
  OPENSSL_cleanse(countsalt, saltlen + 4);
  delete[] countsalt;
  return ok ? 0 : -1;
}

static int EPDBOpenSSHBlob(const char key[], unsigned len, MemoryBuffer &blob)
// The base64 body between the OpenSSH private key lines
{
  gxString text;
  text.InsertAt(0, key, len);
  int b = text.Find("-----BEGIN OPENSSH PRIVATE KEY-----");
  int e = text.Find("-----END OPENSSH PRIVATE KEY-----");
  if(b < 0 || e < 0 || e <= b) return -1;
  unsigned start = (unsigned)b + (unsigned)strlen("-----BEGIN OPENSSH PRIVATE KEY-----");
  gxString b64;
  b64.InsertAt(0, text.c_str() + start, (unsigned)e - start);
  int rv = EPDBBase64Decode(b64, blob);
  SecureWipe(text);
  SecureWipe(b64);
  return rv;
}

static gxString EPDBSSHStr(const unsigned char *p, unsigned len)
{
  gxString s;
  s.InsertAt(0, (const char *)p, len);
  return s;
}

int EPDBIsOpenSSHPrivateKey(const char key[], unsigned len, int *has_passphrase)
{
  if(!EPDBKeyHas(key, len, "BEGIN OPENSSH PRIVATE KEY")) return 0;
  if(has_passphrase) {
    *has_passphrase = 1;
    MemoryBuffer blob;
    if(EPDBOpenSSHBlob(key, len, blob) == 0 && blob.length() > 15 && memcmp(blob.m_buf(), "openssh-key-v1", 15) == 0) {
      unsigned pos = 15, n = 0;
      const unsigned char *p = 0;
      if(EPDBSSHString(blob, pos, &p, n) == 0 && EPDBSSHStr(p, n) == "none") *has_passphrase = 0;
    }
    blob.Clear(1);
  }
  return 1;
}

static BIGNUM *EPDBSSHMpint(const MemoryBuffer &blob, unsigned &pos)
{
  const unsigned char *p = 0;
  unsigned n = 0;
  if(EPDBSSHString(blob, pos, &p, n) != 0) return 0;
  return BN_bin2bn(p, (int)n, 0);
}

int EPDBOpenSSHPrivateKeyToPEM(const char key[], unsigned len, const char *passphrase, MemoryBuffer &pem, gxString &err)
{
  pem.Clear(1);
  MemoryBuffer blob;
  if(EPDBOpenSSHBlob(key, len, blob) != 0 || blob.length() < 15 || memcmp(blob.m_buf(), "openssh-key-v1", 15) != 0) {
    err << clear << "The OpenSSH private key is damaged";
    return -1;
  }
  unsigned pos = 15, n = 0;
  const unsigned char *p = 0;
  gxString cipher, kdf;
  const unsigned char *kdfopt = 0, *enc = 0;
  unsigned kdfopt_len = 0, enc_len = 0, nkeys = 0;
  int bad = EPDBSSHString(blob, pos, &p, n) != 0;
  if(!bad) { cipher = EPDBSSHStr(p, n); bad = EPDBSSHString(blob, pos, &p, n) != 0; }
  if(!bad) { kdf = EPDBSSHStr(p, n); bad = EPDBSSHString(blob, pos, &kdfopt, kdfopt_len) != 0; }
  if(!bad) {
    const unsigned char *b = (const unsigned char *)blob.m_buf();
    bad = pos + 4 > blob.length();
    if(!bad) { nkeys = ((unsigned)b[pos] << 24) | ((unsigned)b[pos+1] << 16) | ((unsigned)b[pos+2] << 8) | b[pos+3]; pos += 4; }
  }
  if(!bad) bad = nkeys != 1 || EPDBSSHString(blob, pos, &p, n) != 0; // The public key
  if(!bad) bad = EPDBSSHString(blob, pos, &enc, enc_len) != 0;
  if(bad) {
    blob.Clear(1);
    err << clear << "The OpenSSH private key is damaged";
    return -1;
  }
  // The cipher: AES in CTR or CBC mode, or none
  const EVP_CIPHER *evp = 0;
  unsigned keylen = 0, ivlen = 16;
  if(cipher == "none") ivlen = 0;
  else if(cipher == "aes256-ctr") { evp = EVP_aes_256_ctr(); keylen = 32; }
  else if(cipher == "aes192-ctr") { evp = EVP_aes_192_ctr(); keylen = 24; }
  else if(cipher == "aes128-ctr") { evp = EVP_aes_128_ctr(); keylen = 16; }
  else if(cipher == "aes256-cbc") { evp = EVP_aes_256_cbc(); keylen = 32; }
  else if(cipher == "aes128-cbc") { evp = EVP_aes_128_cbc(); keylen = 16; }
  else {
    blob.Clear(1);
    err << clear << "The OpenSSH private key is encrypted with " << cipher.c_str() << ", which this program cannot read. "
	<< "Convert it to PEM: ssh-keygen -p -m PEM -f <file>";
    return -1;
  }
  MemoryBuffer plain;
  if(evp) {
    if(kdf != "bcrypt") {
      blob.Clear(1);
      err << clear << "The OpenSSH private key uses the key derivation " << kdf.c_str() << ", only bcrypt is known";
      return -1;
    }
    if(!passphrase || !*passphrase) {
      blob.Clear(1);
      err << clear << "This OpenSSH private key has a passphrase, enter it";
      return -1;
    }
    // kdfoptions: string salt, uint32 rounds
    MemoryBuffer opt;
    opt.Cat(kdfopt, kdfopt_len);
    unsigned opos = 0, salt_len = 0;
    const unsigned char *salt = 0;
    int obad = EPDBSSHString(opt, opos, &salt, salt_len) != 0 || opos + 4 > opt.length();
    unsigned rounds = 0;
    if(!obad) {
      const unsigned char *b = (const unsigned char *)opt.m_buf() + opos;
      rounds = ((unsigned)b[0] << 24) | ((unsigned)b[1] << 16) | ((unsigned)b[2] << 8) | b[3];
      obad = rounds == 0 || rounds > 100000;
    }
    unsigned char kiv[64];
    if(obad || EPDBBcryptPBKDF(passphrase, strlen(passphrase), salt, salt_len, kiv, keylen + ivlen, rounds) != 0) {
      blob.Clear(1);
      err << clear << "Cannot derive the key of the OpenSSH private key";
      return -1;
    }
    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    unsigned char *out = new unsigned char[enc_len + 32];
    int o1 = 0, o2 = 0;
    int ok = ctx && EVP_DecryptInit_ex(ctx, evp, 0, kiv, kiv + keylen) == 1 &&
      EVP_CIPHER_CTX_set_padding(ctx, 0) == 1 &&
      EVP_DecryptUpdate(ctx, out, &o1, enc, (int)enc_len) == 1 &&
      EVP_DecryptFinal_ex(ctx, out + o1, &o2) == 1;
    if(ctx) EVP_CIPHER_CTX_free(ctx);
    OPENSSL_cleanse(kiv, sizeof(kiv));
    if(ok) plain.Cat(out, (unsigned)(o1 + o2));
    OPENSSL_cleanse(out, enc_len + 32);
    delete[] out;
    if(!ok) {
      blob.Clear(1);
      err << clear << "Cannot decrypt the OpenSSH private key";
      return -1;
    }
  }
  else plain.Cat(enc, enc_len);
  blob.Clear(1);

  // checkint twice (equal when the passphrase is right), then the key
  const unsigned char *b = (const unsigned char *)plain.m_buf();
  if(plain.length() < 8 || memcmp(b, b + 4, 4) != 0) {
    plain.Clear(1);
    err << clear << "The passphrase did not open the OpenSSH private key";
    return -1;
  }
  pos = 8;
  if(EPDBSSHString(plain, pos, &p, n) != 0 || EPDBSSHStr(p, n) != "ssh-rsa") {
    gxString t = (pos > 8 && n < 64) ? EPDBSSHStr(p, n) : gxString("unknown");
    plain.Clear(1);
    err << clear << "The OpenSSH private key is a " << t.c_str() << " key. Only RSA keys can be used";
    return -1;
  }
  BIGNUM *bn_n = EPDBSSHMpint(plain, pos);
  BIGNUM *bn_e = EPDBSSHMpint(plain, pos);
  BIGNUM *bn_d = EPDBSSHMpint(plain, pos);
  BIGNUM *bn_iqmp = EPDBSSHMpint(plain, pos);
  BIGNUM *bn_p = EPDBSSHMpint(plain, pos);
  BIGNUM *bn_q = EPDBSSHMpint(plain, pos);
  plain.Clear(1);
  BIGNUM *bn_dmp1 = BN_new(), *bn_dmq1 = BN_new(), *t1 = BN_new();
  BN_CTX *bctx = BN_CTX_new();
  int ok = bn_n && bn_e && bn_d && bn_iqmp && bn_p && bn_q && bn_dmp1 && bn_dmq1 && t1 && bctx &&
    BN_sub(t1, bn_p, BN_value_one()) && BN_mod(bn_dmp1, bn_d, t1, bctx) &&
    BN_sub(t1, bn_q, BN_value_one()) && BN_mod(bn_dmq1, bn_d, t1, bctx);
  EVP_PKEY *pkey = 0;
#if OPENSSL_VERSION_NUMBER >= 0x30000000L
  OSSL_PARAM_BLD *bld = ok ? OSSL_PARAM_BLD_new() : 0;
  OSSL_PARAM *params = 0;
  if(bld && OSSL_PARAM_BLD_push_BN(bld, OSSL_PKEY_PARAM_RSA_N, bn_n) && OSSL_PARAM_BLD_push_BN(bld, OSSL_PKEY_PARAM_RSA_E, bn_e) &&
     OSSL_PARAM_BLD_push_BN(bld, OSSL_PKEY_PARAM_RSA_D, bn_d) &&
     OSSL_PARAM_BLD_push_BN(bld, OSSL_PKEY_PARAM_RSA_FACTOR1, bn_p) && OSSL_PARAM_BLD_push_BN(bld, OSSL_PKEY_PARAM_RSA_FACTOR2, bn_q) &&
     OSSL_PARAM_BLD_push_BN(bld, OSSL_PKEY_PARAM_RSA_EXPONENT1, bn_dmp1) &&
     OSSL_PARAM_BLD_push_BN(bld, OSSL_PKEY_PARAM_RSA_EXPONENT2, bn_dmq1) &&
     OSSL_PARAM_BLD_push_BN(bld, OSSL_PKEY_PARAM_RSA_COEFFICIENT1, bn_iqmp)) {
    params = OSSL_PARAM_BLD_to_param(bld);
  }
  EVP_PKEY_CTX *pctx = params ? EVP_PKEY_CTX_new_from_name(AES_get_libctx(), "RSA", 0) : 0;
  if(!pctx || EVP_PKEY_fromdata_init(pctx) != 1 || EVP_PKEY_fromdata(pctx, &pkey, EVP_PKEY_KEYPAIR, params) != 1) pkey = 0;
  if(pctx) EVP_PKEY_CTX_free(pctx);
  if(params) OSSL_PARAM_free(params);
  if(bld) OSSL_PARAM_BLD_free(bld);
  BN_clear_free(bn_n); BN_clear_free(bn_e); BN_clear_free(bn_d); BN_clear_free(bn_iqmp);
  BN_clear_free(bn_p); BN_clear_free(bn_q); BN_clear_free(bn_dmp1); BN_clear_free(bn_dmq1);
#else
  RSA *rsa = ok ? RSA_new() : 0;
  if(rsa && RSA_set0_key(rsa, bn_n, bn_e, bn_d) == 1) {
    bn_n = bn_e = bn_d = 0;
    if(RSA_set0_factors(rsa, bn_p, bn_q) == 1) {
      bn_p = bn_q = 0;
      if(RSA_set0_crt_params(rsa, bn_dmp1, bn_dmq1, bn_iqmp) == 1) {
	bn_dmp1 = bn_dmq1 = bn_iqmp = 0;
	pkey = EVP_PKEY_new();
	if(pkey && EVP_PKEY_assign_RSA(pkey, rsa) == 1) rsa = 0;
	else if(pkey) { EVP_PKEY_free(pkey); pkey = 0; }
      }
    }
  }
  if(rsa) RSA_free(rsa);
  BN_clear_free(bn_n); BN_clear_free(bn_e); BN_clear_free(bn_d); BN_clear_free(bn_iqmp);
  BN_clear_free(bn_p); BN_clear_free(bn_q); BN_clear_free(bn_dmp1); BN_clear_free(bn_dmq1);
#endif
  if(t1) BN_free(t1);
  if(bctx) BN_CTX_free(bctx);
  if(!pkey) {
    err << clear << "Cannot read the RSA numbers of the OpenSSH private key";
    return -1;
  }
  BIO *bio = BIO_new(BIO_s_mem());
  ok = bio && PEM_write_bio_PrivateKey(bio, pkey, 0, 0, 0, 0, 0) == 1;
  EVP_PKEY_free(pkey);
  if(ok) {
    char *d = 0;
    long dlen = BIO_get_mem_data(bio, &d);
    pem.Cat(d, (unsigned)dlen);
    OPENSSL_cleanse(d, (size_t)dlen);
  }
  if(bio) BIO_free_all(bio);
  if(!ok) {
    err << clear << "Cannot read the OpenSSH private key";
    return -1;
  }
  return 0;
}

// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
