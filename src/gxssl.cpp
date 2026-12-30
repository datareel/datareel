// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: gxssl.h
// C++ Compiler Used: MSVC, GCC
// Produced By: DataReel Software Development Team
// File Creation Date: 10/17/2001
// Date Last Modified: 12/30/2026
// Copyright (c) 2001-2026 DataReel Software Development
// ----------------------------------------------------------- // 
// ------------- Program Description and Details ------------- // 
// ----------------------------------------------------------- // 
/*
This library is free software; you can redistribute it and/or
modify it under the terms of the GNU Lesser General Public
License as published by the Free Software Foundation; either
version 3 of the License, or (at your option) any later version.
 
This library is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
Lesser General Public License for more details.
 
You should have received a copy of the GNU Lesser General Public
License along with this library. If not, see
<https://www.gnu.org/licenses/>.

The gxSSL class is an OpenSSL wrapper used to support SSL and TLS 
socket applications. The gxSSL class requires openssl-0.9.8a or higher. 
Some of the class functions and supporting code was derived from the 
OpenSSL implementation described in the following book: "SSL and TLS 
Designing and Building Secure Systems" written by Eric Rescorla, 
published by Addison Wesley, 2001. Further adaptations were derived 
from the OpenSSL documentation and example programs. In order to build 
an application using the gxSSL class you have to download the latest 
version of OpenSSL from http://www.openssl.org and build the third party 
library in accordance with the documentation supplied with the 
distribution. NOTE: Any third party libraries used to build DataReel 
applications are also subject to the licensing agreement stated within 
the source code and documentation supplied with the third party library.

10/31/2026: ConnectSSLSocket() and AcceptSSLSocket() run with a socket
send/receive timeout (SetHandshakeTimeout(), 60 seconds by default),
so a peer that connects and says nothing cannot block them for ever.
CloseSSLSocket() sends close_notify once and does not wait for the
peer's. RecvSSLSocket() with a timeout returns data already decrypted
and buffered by OpenSSL instead of waiting on the socket for more.
VerifyCert() checks the subject alternative names (and IP addresses)
as well as the common name. SIGPIPE is ignored, if the program left it
at the default action, when the first TLS socket is opened.

10/31/2026: Client certificates (mutual TLS) for servers, used by the
gxStream TLS mode: SetClientCAList(), VerifyClientCert() and
GetPeerCertIdentity() (SHA-256 fingerprint and subject CN), and
SetDefaultCAPaths() for clients that check a server against the system
certificate store.

11/16/2026: TLS settings from the DataReel 7.x and ssl-bridge versions.
With OpenSSL 1.1 and later the TLS and DTLS methods are used with a
minimum protocol version: gxSSL_SSLv23 and gxSSL_TLS negotiate TLS 1.2
or TLS 1.3, gxSSL_TLSv1_2 is TLS 1.2 only and the new gxSSL_TLSv1_3 is
TLS 1.3 only. SSLv2, SSLv3, TLS 1.0, TLS 1.1 and DTLS 1.0 are refused
with gxSSL_PROTOCOL_ERROR. The server name (SNI) is not sent for IP
addresses. With RequireVerifyCert() the handshake checks the chain and
the host name, and the system store is trusted when no CA list is set.
The handshake timeout keeps a shorter socket timeout set by the caller.
*/
// ----------------------------------------------------------- // 
#include "gxdlcode.h"

#include "gxssl.h"
#include "gxdfptr.h" // 10/31/2026: gxdFPTRMakePrivate()
#if defined (__UNIX__)
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <signal.h> // 10/31/2026: gxssl_ignore_sigpipe()
#endif
#if !defined (__WIN32__)
#include <arpa/inet.h> // 10/25/2026: inet_pton() for the SNI host name check
#else
#include <string.h>
// 12/27/2026 (6.4.4): Windows: gxstypes.h includes winsock.h, which has
// no inet_pton() (ws2tcpip.h needs winsock2.h), so this file did not
// compile on Windows with OpenSSL. The SNI check only needs to know
// whether the host is an IP address literal: IPv6 literals hold a colon,
// which a DNS name never does, and IPv4 literals are 4 dotted decimal
// numbers.
static int gxssl_is_ip_literal(const char *h)
{
  if(!h || !*h) return 0;
  if(strchr(h, ':')) return 1;
  int parts = 0, digits = 0;
  for(const char *p = h; ; p++) {
    if(*p >= '0' && *p <= '9') {
      if(++digits > 3) return 0;
    }
    else if(*p == '.' || *p == 0) {
      if(digits == 0) return 0;
      parts++; digits = 0;
      if(*p == 0) break;
    }
    else return 0;
  }
  return parts == 4;
}
#endif

#if defined (__USE_GX_SSL_EXTENSIONS__) && !defined (__USE_GX_SCHANNEL__)
// 12/30/2026 (6.4.5): the system certificate store. On Windows,
// SSL_CTX_set_default_verify_paths() is OpenSSL's own certs folder,
// which is usually empty, not the Windows store, so a check with no CA
// list refused every server with a public certificate. OpenSSL 3.2 and
// later read the Windows store ("org.openssl.winstore:"), as DataReel
// 7.5 does. Returns 1 if the default paths were set.
static int gxssl_system_store(SSL_CTX *ctx)
{
  int rv = SSL_CTX_set_default_verify_paths(ctx);
#if (defined (__WIN32__) || defined (_WIN32)) && OPENSSL_VERSION_NUMBER >= 0x30200000L
  SSL_CTX_load_verify_store(ctx, "org.openssl.winstore:");
#endif
  return rv;
}
#endif // __USE_GX_SSL_EXTENSIONS__ && !__USE_GX_SCHANNEL__

// 08/06/2009: Moved gxRandom class outside of __USE_GX_SSL_EXTENSIONS__
// 08/06/2009: conditional directive. This allows the random class to 
// 08/06/2009: to be used by application not requiring the SSL functions.
gxRandom::gxRandom(unsigned max_seeds) 
{
  seed_table = 0;
  num_seeds = 0;
  curr_seed = 0;
  SeedTable(max_seeds);
}

gxRandom::~gxRandom() 
{
  if(seed_table) {
    delete[] seed_table; // 10/14/2026: Was a scalar delete of new[]
    seed_table = 0;
  }
}

unsigned gxRandom::Seed(int reuse)
// Returns a random seed from the seed table. If  
// reuse is true the same seed table will be used
// when the number of seed in the table is exceeded.  
{
  if(!seed_table) {
    SeedTable(num_seeds);
  }
  if(seed_table) {
    if(curr_seed >= (num_seeds-1)) {
      if(reuse) {
	curr_seed = 0;
      }
      else {
	SeedTable(num_seeds);
      }
    }
    if(seed_table) {
      return seed_table[curr_seed++];
    }
  }
  return entropy_number();
}  

unsigned gxRandom::Seed(unsigned &a, unsigned &b, unsigned &c, unsigned &d)
// Returns a random seed using the entropy function. 
{
  return entropy_number(a, b, c, d);
}

unsigned gxRandom::entropy_number()
// Internal entropy function used to generate a number used to seed 
// the random number generator. Returns a random seed. 
{
  unsigned a, b, c, d;
  return entropy_number(a, b, c, d);
}

unsigned gxRandom::entropy_number(unsigned &a, unsigned &b, 
				  unsigned &c, unsigned &d)
// Internal entropy function used to generate a number used to seed 
// the random number generator. Returns a random seed. 
// Passed back 4 byte values in the a, b, c, and d variables.
{
  char *bytes = new char[4];
  a = b = c = d = 0;

  // 10/24/2026: Use size_t so the pointer casts do not truncate on 64-bit
  // Windows, where unsigned long is 32 bits.
  size_t ob_addr = (size_t)this;
  size_t arib_addr = (size_t)&bytes;
  ob_addr &= arib_addr;
  unsigned r_seed = (unsigned)time(0);
  r_seed -= ob_addr;
  r_seed += arib_addr;
  unsigned buf;
  memmove(&buf, bytes, 4);
  r_seed += buf;
  buf = r_seed;
  if(arib_addr > 1244948) arib_addr = 1244948;
  if(arib_addr == 0) arib_addr = 1244948;
  if(buf < 290635773) buf = 290635773;
  for(unsigned i = 0; i < (buf%arib_addr); i++) r_seed += (unsigned)clock();

  a = (unsigned)(r_seed & 0xFF);
  b = (unsigned)((r_seed & 0xFF00)>>8);
  c = (unsigned)((r_seed & 0xFF0000)>>16);
  d = (unsigned)((r_seed & 0xFF000000)>>24);

  delete[] bytes; bytes = 0;
  return r_seed;
}

void gxRandom::SeedTable(unsigned max_seeds, unsigned long r_seed)
// Function used to generate the random seed table containing max_seeds. 
// The r_seed value is the number used to seed the random number generator. 
{
  if(max_seeds < 16) max_seeds = 16;
  curr_seed = 0;
  if(seed_table) {
    if(!r_seed) r_seed = (seed_table[7]+entropy_number());
    if(num_seeds == max_seeds) {
      gen_prng_table(seed_table, max_seeds, r_seed);
      return;
    }
    delete[] seed_table; // 10/14/2026: Was a scalar delete of new[]
    seed_table = 0;
  }
  if(!r_seed) r_seed = entropy_number();
  num_seeds = max_seeds;
  seed_table = gen_prng_table(max_seeds, r_seed);
}

unsigned gxRandom::RandomNumber(unsigned long r_seed)
// Returns a random number.
{
  if(!r_seed) r_seed = Seed();
  int random_number = gen_random_number(r_seed);

#ifndef RAND_MAX
#define RAND_MAX 32767
#endif

  random_number &= RAND_MAX;
  double f = (double)(r_seed*3) * random_number / (RAND_MAX + 1.3);
  random_number = gen_random_number((unsigned long)f);
  random_number &= RAND_MAX;
  f = (double)(r_seed*8) * random_number / (RAND_MAX + 1.8);

  return (unsigned)f;
}

unsigned gxRandom::gen_random_number(unsigned long r_seed)
// Internal function used to generate a random number using a random seed. 
{
  // Seed the random number generator using the call's
  // random seed.
#if defined (__WIN32__)
  srand((unsigned)r_seed);
  return (unsigned)rand();
#elif defined (__HPUX10__) && defined (__REENTRANT__)
  // Reentrant UNIX call added to replace srand() and rand()
  long seed = (long)r_seed; int result;
  return (unsigned)rand_r(&seed, &result);
#elif defined (__UNIX__) && defined (__REENTRANT__)
  // Reentrant UNIX call added to replace srand() and rand()
  unsigned int seed = (unsigned int)r_seed;
  return (unsigned)rand_r(&seed);
#else // Default to the using the srand() function 
  srand((unsigned)r_seed);
  return (unsigned)rand();
#endif
}

unsigned *gxRandom::gen_prng_table(unsigned table_size, unsigned long r_seed)
// Internal function used to generate a new pseudo random number table to the size of 
// table_size. The r_seed value is the number used to seed the random number 
// generator.
{
  unsigned *table = new unsigned[table_size];
  if(!table) return 0;
  return gen_prng_table(table, table_size, r_seed);
}

unsigned *gxRandom::gen_prng_table(unsigned *table, unsigned table_size, 
				   unsigned long r_seed)
// Function used to generate pseudo random numbers reusing a previously 
// allocated table the size of table_size. The r_seed value is the number 
// used to seed the random number generator.
{
  if(!table) return 0;

#if defined (__WIN32__)
  srand(r_seed); // Seed the random number generator
  for(unsigned i = 0; i < table_size; i++) {
    table[i] = (unsigned)(rand() + i);
  }
#elif defined (__HPUX10__) && defined (__REENTRANT__)
  // Reentrant safe UNIX call added to replace srand() and rand()
  long l_seed = r_seed; // Seed the random number generator
  int result;
  for(unsigned i = 0; i < table_size; i++) {
    table[i] = (unsigned)((rand_r((&l_seed + i), &result)));
  }
#elif defined (__UNIX__) && defined (__REENTRANT__)
  // Reentrant safe UNIX call added to replace srand() and rand()
  unsigned l_seed = r_seed; // Seed the random number generator
  for(unsigned i = 0; i < table_size; i++) {
    table[i] = (unsigned)(rand_r(&l_seed) + i);
  }
#else // Default to the using the srand() function 
  srand(r_seed); // Seed the random number generator
  for(unsigned i = 0; i < table_size; i++) {
    table[i] = (unsigned)(rand() + i);
  }
#endif

  return table;
}

unsigned *gxRandom::PRNGTable(unsigned *table1, unsigned table_size, 
			      unsigned long r_seed)
// Function used to generate pseudo random numbers reusing a previously 
// allocated table the size of table_size. The r_seed value is the number 
// used to seed the random number generator.
{
  if(!table1) return 0;
  if(table_size < 1) table_size = 1;
  if(!r_seed) r_seed = entropy_number();

  if(!gen_prng_table(table1, table_size, RandomNumber(r_seed))) return 0;
  unsigned *table2 = gen_prng_table(table_size, RandomNumber(r_seed));
  if(!table2) return 0;
  test_tables(table1, table2, table_size);
  delete[] table2; // 10/14/2026: Was a scalar delete of new[]

  return table1;
}

int gxRandom::test_tables(unsigned *table1, unsigned *table2, 
			  unsigned table_size)
// Internal function used to test previously allocated pseudo 
// random number tables for randomness.  Returns true after
// adjusting the table values.
{
  if(!table1) return 0;
  if(!table2) return 0;

  unsigned i, j, matches, total_matches;
  unsigned max_loop = table_size * (table_size/2);
  if(max_loop > 4096) max_loop %= max_loop/table_size;
  if(max_loop < 256) max_loop = 64; 
  while(max_loop--) {
    total_matches = 0;
    for(i = 0; i < table_size; i++) {
      matches = 0;
      for(j = 0; j < table_size; j++) {
	// Looking for duplicate entries
	if(table1[i] == table2[j]) matches++;
	if(matches > 1) { // Found duplicate entry
	  table1[i] = RandomNumber();
	  total_matches++;
	}
      }
    }
    if(total_matches == 0) break;
  }

  return 1;
}

unsigned *gxRandom::PRNGTable(unsigned table_size, unsigned long r_seed)
// Function used to generate a new pseudo random number table to the size of 
// table_size. The r_seed value is the number used to seed the random number 
// generator.
{
  if(table_size < 1) table_size = 1;

  if(!r_seed) r_seed = entropy_number();

  unsigned *table1 = gen_prng_table(table_size, RandomNumber(r_seed));
  if(!table1) return 0;
  unsigned *table2 = gen_prng_table(table_size, RandomNumber(r_seed));
  if(!table2) {
    delete[] table1; // 10/14/2026: Was a scalar delete of new[]
    return 0;
  }
  test_tables(table1, table2, table_size);  
  delete[] table2; // 10/14/2026: Was a scalar delete of new[]

  return table1;
}

#if defined (__USE_GX_SSL_EXTENSIONS__)

// Initialize all static variables and data members
int gxSSL::lib_init = 0;

// --------------------------------------------------------------
// 10/31/2026: Socket timeout helpers shared by the OpenSSL and the
// Schannel versions
// --------------------------------------------------------------
struct gxsslSockTimeouts {
#if defined (__WIN32__)
  DWORD rcv, snd;
#else
  struct timeval rcv, snd;
#endif
  int saved;
};

static void gxssl_set_handshake_timeout(gxsSocket_t s, int seconds,
					gxsslSockTimeouts &old)
// 10/31/2026: Save the socket's send and receive timeouts and set both
// to seconds for a TLS handshake. Does nothing if seconds <= 0.
// 11/16/2026: A shorter timeout already set on the socket is kept, so
// the handshake limit never lengthens a limit the caller chose (the
// ssl-bridge's handshake timeout was lengthened to 60 seconds).
{
  old.saved = 0;
  if(seconds <= 0 || s == (gxsSocket_t)-1) return;
#if defined (__WIN32__)
  int len = (int)sizeof(DWORD);
  if(getsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (char *)&old.rcv, &len) != 0) return;
  len = (int)sizeof(DWORD);
  if(getsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (char *)&old.snd, &len) != 0) return;
  DWORD ms = (DWORD)seconds * 1000;
  // 0 means no timeout
  DWORD rcv_ms = (old.rcv != 0 && old.rcv < ms) ? old.rcv : ms;
  DWORD snd_ms = (old.snd != 0 && old.snd < ms) ? old.snd : ms;
  setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&rcv_ms, sizeof(rcv_ms));
  setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (const char *)&snd_ms, sizeof(snd_ms));
#else
  socklen_t len = (socklen_t)sizeof(old.rcv);
  if(getsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &old.rcv, &len) != 0) return;
  len = (socklen_t)sizeof(old.snd);
  if(getsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &old.snd, &len) != 0) return;
  struct timeval tv;
  tv.tv_sec = seconds;
  tv.tv_usec = 0;
  // A zero timeval means no timeout
  struct timeval rcv = tv, snd = tv;
  if((old.rcv.tv_sec || old.rcv.tv_usec) && 
     ((old.rcv.tv_sec < tv.tv_sec) || 
      ((old.rcv.tv_sec == tv.tv_sec) && (old.rcv.tv_usec < tv.tv_usec)))) {
    rcv = old.rcv;
  }
  if((old.snd.tv_sec || old.snd.tv_usec) && 
     ((old.snd.tv_sec < tv.tv_sec) || 
      ((old.snd.tv_sec == tv.tv_sec) && (old.snd.tv_usec < tv.tv_usec)))) {
    snd = old.snd;
  }
  setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &rcv, sizeof(rcv));
  setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &snd, sizeof(snd));
#endif
  old.saved = 1;
}

static void gxssl_restore_timeout(gxsSocket_t s, const gxsslSockTimeouts &old)
// 10/31/2026: Put back the timeouts saved by gxssl_set_handshake_timeout()
{
  if(!old.saved) return;
#if defined (__WIN32__)
  setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&old.rcv, sizeof(old.rcv));
  setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (const char *)&old.snd, sizeof(old.snd));
#else
  setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &old.rcv, sizeof(old.rcv));
  setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &old.snd, sizeof(old.snd));
#endif
}

// NOTE: This array must contain the same number of exceptions as the
// gxSSLError enumeration. 
const int gxsMaxOpenSSLExceptionMessages = 71;
const char *gxsOpenSSLExceptionMessages[gxsMaxOpenSSLExceptionMessages] = {
  "SSL exception: No errors reported",                 // NO_ERROR
  "SSL exception: Invalid exception code",             // INVALID_ERROR_CODE 
  "SSL exception: Error accepting remote socket",      // ACCEPT_ERROR
  "SSL exception: AES crypto error",                   // AES_ERROR
  "SSL exception: Error generating AES key",           // AESGEN_ERROR
  "SSL exception: Error processing AES key",           // AESKEY_ERROR
  "SSL exception: ASN.1 error",                        // ASN1_ERROR
  "SSL exception: Error processing ASN.1 cert",        // ASN1_CERT_ERROR
  "SSL exception: Error processing ASN.1 cert req",    // ASN1_REQ_ERROR
  "SSL exception: BIO I/O error occurred",             // BIO_ERROR
  "SSL exception: Could not bind socket",              // BIND_ERROR
  "SSL exception: Blowfish crypto error",              // BLOWFISH_ERROR
  "SSL exception: Error generating blowfish key",      // BLOWFISHGEN_ERROR
  "SSL exception: Error processing blowfish key",      // BLOWFISHKEY_ERROR
  "SSL exception: Buffer overflow error",              // BUFOVER_ERROR
  "SSL exception: Error processing CA list",           // CALIST_ERROR,
  "SSL exception: Error processing certificate",       // CERT_ERROR,
  "SSL exception: Cannot verify certificate",          // CERT_VER_ERROR
  "SSL exception: TLS/SSL connection has been closed", // CLOSE_ERROR
  "SSL exception: Could not connect socket",           // CONNECT_ERROR
  "SSL exception: Context object not initialized",     // CTX_INIT_ERROR
  "SSL exception: DES crypto error",                   // DES_ERROR
  "SSL exception: Error processing DH parameters",     // DHPARMS_ERROR
  "SSL exception: Error generating DH parameters",     // DHPARMS_GEN_ERROR
  "SSL exception: Socket has been disconnected",       // DISCONNECTED_ERROR
  "SSL exception: DSA crypto error",                   // DSA_ERROR
  "SSL exception: Error generating DSA key",           // DSAGEN_ERROR
  "SSL exception: Error processing DSA key",           // DSAKEY_ERROR
  "SSL exception: File BIO not initialized",           // FBIO_INIT_ERROR
  "SSL exception: File length does not match expected value", // FILELENGTH
  "SSL exception: File modification time dates do not match", // FILEMODTIME
  "SSL exception: A file system error occurred",       // FILESYSTEM_ERROR
  "SSL exception: Could not resolve hostname",         // HOSTNAME_ERROR
  "SSL exception: Initialization error",               // INIT_ERROR
  "SSL exception: Kerberos crypto error",              // KRB_ERROR
  "SSL exception: Library error occurred",             // LIB_ERROR
  "SSL exception: Listen error",                       // LISTEN_ERROR
  "SSL exception: Error processing private key",       // KEY_ERROR
  "SSL exception: MAC crypto error",                   // MAC_ERROR
  "SSL exception: MD5 hash error",                     // MD5_ERROR
  "SSL exception: Memory BIO not initialized",         // MBIO_INIT_ERROR
  "SSL exception: Accessing a null pointer",           // NULL_PTR_ERROR
  "SSL exception: Error processing password",          // PASSWD_ERROR
  "SSL exception: Common name doesn't match hostname", // PEERCN_ERROR
  "SSL exception: Peer did not present certificate",   // PEERCERT_ERROR
  "SSL exception: Pseudo random number error",         // PRNG_ERROR   
  "SSL exception: Error setting requested protocol",   // PROTOCOL_ERROR
  "SSL exception: Error processing public key",        // PUBKEY_ERROR
  "SSL exception: Read operation did not complete",    // READ_ERROR
  "SSL exception: Receive error",                      // RECEIVE_ERROR
  "SSL exception: Request timed out",                  // REQUEST_TIMEOUT
  "SSL exception: RSA crypto error",                   // RSA_ERROR
  "SSL exception: Error generating RSA key",           // RSAGEN_ERROR
  "SSL exception: Error processing RSA key",           // RSAKEY_ERROR
  "SSL exception: Socket BIO not initialized",         // SBIO_INIT_ERROR
  "SSL exception: SHA crypto error",                   // SHA_ERROR
  "SSL exception: SSL shutdown failed",                // SHUTDOWN_ERROR
  "SSL exception: SSL object not initialized",         // SSL_INIT_ERROR
  "SSL exception: Transmit error",                     // TRANSMIT_ERROR
  "SSL exception: Write operation did not complete",   // WRITE_ERROR
  "SSL exception: X509 error",                         // X509_ERROR
  "SSL exception: Error processing X509 cert",         // X509_CERT_ERROR
  "SSL exception: Error generating X509 cert",         // X509_GEN_ERROR
  "SSL exception: X509 lookup did not complete",       // X509_LOOKUP_ERROR
  "SSL exception: Error processing X509 cert req",     // X509_REQ_ERROR
  "SSL exception: Error generating X509 cert req",     // X509_REQGEN_ERROR

  // Additional SSL and crypto error codes 

  // Exception codes for database block errors
  "SSL exception: Database block acknowledgment error",  // BLOCKACK
  "SSL exception: Bad database block header",            // BLOCKHEADER
  "SSL exception: Bad database block size",              // BLOCKSIZE
  "SSL exception: Database block synchronization error", // BLOCKSYNC

  // Exception code used to allow application to set error string
  "SSL exception: Application error" // APPDEF_ERROR
};

void gxCertIssuerInfo::ResetCert() 
{
  C.Clear();
  ST.Clear();
  L.Clear();
  O.Clear();
  OU.Clear();
  CN.Clear();
  sn = 0;
  days = 365;
  passwd.Clear();
  company_name.Clear();
  email_address.Clear();
  basic_constraints.Clear();
  key_usage.Clear();
  subject_key_identifier.Clear();
  netscape_cert_type.Clear();
  netscape_comment.Clear();
}

void gxCertIssuerInfo::CopyCert(gxCertIssuerInfo &ob) {
  C = ob.C;
  ST = ob.ST;
  L = ob.L;
  O = ob.O;
  OU = ob.OU;
  CN = ob.CN;
  sn = ob.sn;
  days = ob.days;
  passwd= ob.passwd;
  company_name = ob.company_name;
  email_address = ob.email_address;
  basic_constraints = ob.basic_constraints;
  key_usage = ob.key_usage;
  subject_key_identifier = ob.subject_key_identifier;
  netscape_cert_type = ob.netscape_cert_type;
  netscape_comment = ob.netscape_comment;
}

#if !defined (__USE_GX_SCHANNEL__)
// --------------------------------------------------------------
// OpenSSL version of the gxSSL class
// --------------------------------------------------------------
static void gxssl_ignore_sigpipe()
// 10/31/2026: OpenSSL writes to the socket with write(), so a peer that
// closes or resets the connection raised SIGPIPE and killed the
// program. Ignore SIGPIPE, but only if the program left it at the
// default action; the write then fails with EPIPE. Done once.
{
#if defined (__UNIX__)
  static int done = 0;
  if(done) return;
  done = 1;
  struct sigaction old_sa;
  if(sigaction(SIGPIPE, 0, &old_sa) == 0 && 
     !(old_sa.sa_flags & SA_SIGINFO) && old_sa.sa_handler == SIG_DFL) {
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = SIG_IGN;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGPIPE, &sa, 0);
  }
#endif
}

static gxsSocket_t gxssl_get_fd(SSL *ssl)
// 10/31/2026: The socket under an SSL object, or -1
{
  int fd = -1;
  if(!ssl) return (gxsSocket_t)-1;
#if OPENSSL_VERSION_NUMBER < 0x10100000L
  BIO_get_fd(ssl->rbio, &fd);
#else
  if(SSL_get_rbio(ssl)) BIO_get_fd(SSL_get_rbio(ssl), &fd);
#endif
  return (gxsSocket_t)fd;
}

int password_cb2(char *buf,int num, int /* rwflag */, void *userdata)
// Password callback function.
{
  gxSSL *openssl = (gxSSL *)userdata;

  if(openssl->passwd.is_null()) return 0;
  if(num < (int)(openssl->passwd.length()+1)) return 0;
  memset(buf, 0, num);
  memmove(buf, openssl->passwd.c_str(), openssl->passwd.length());
  return (int)openssl->passwd.length();
}


gxSSL::~gxSSL()
{
  if(ssl) {
    // 10/31/2026: Send close_notify only if CloseSSLSocket(0) has not
    // sent it. A second SSL_shutdown() waits for the peer's
    // close_notify and hung the destructor on a silent peer.
    if(!(SSL_get_shutdown(ssl) & SSL_SENT_SHUTDOWN)) SSL_shutdown(ssl);
    DestroySSL();    
  }
  DestroyCTX();
}

int gxSSL::SetAppError(const char *s) 
// Function used to set application error strings.
{
  app_err_str << clear << s;
  return ssl_error = gxSSL_APPDEF_ERROR;
}

void gxSSL::GlobalSSLError(gxString &err_str)
// Passes back the global SSL error string in the
// err_str variable.
{
  char sbuf[1024];
  memset(sbuf, 0, 1024);
  ERR_error_string(ERR_get_error(), sbuf);
  err_str << clear << "SSL global exception: " << sbuf;
}

int gxSSL::OpenSSLSocket(gxsSocket_t s)
// Function used to open an SSL socket.
// Returns 0 if successful. 
// Returns a non-zero value if the function fails.
{
  if(!ctx) {
    if(!InitCTX()) return ssl_error; 
  }

  gxssl_ignore_sigpipe(); // 10/31/2026

  ssl = SSL_new(ctx);
  if(is_ssl_null()) return ssl_error;

  socket_bio = BIO_new_socket(s, BIO_NOCLOSE);
  if(is_socket_bio_null()) {
    DestroySSL();
    return ssl_error = gxSSL_BIO_ERROR;
  }
  SSL_set_bio(ssl, socket_bio, socket_bio);

  return ssl_error = gxSSL_NO_ERROR;
}

int gxSSL::ConnectSSLSocket()
// Function used to connect an SSL socket.
// Returns 0 if successful. 
// Returns a non-zero value if the function fails.
{
  if(is_ssl_null()) return ssl_error;
  // 10/24/2026: Send the server name (SNI) if the caller set one
  if(!host_name.is_null()) {
    // 10/25/2026: SNI is only sent for DNS names, never for IP addresses
#if defined (__WIN32__)
    if(!gxssl_is_ip_literal(host_name.c_str())) {
      SSL_set_tlsext_host_name(ssl, host_name.c_str());
    }
#else
    unsigned char addr[16];
    if(inet_pton(AF_INET, host_name.c_str(), addr) != 1 && inet_pton(AF_INET6, host_name.c_str(), addr) != 1) {
      SSL_set_tlsext_host_name(ssl, host_name.c_str());
    }
#endif
  }
#if OPENSSL_VERSION_NUMBER >= 0x10100000L
  // 10/25/2026: With RequireVerifyCert() the handshake itself fails when
  // the certificate chain or the host name does not verify. Names are
  // checked against subjectAltName with RFC 6125 wildcard rules, and IP
  // addresses against IP subjectAltName entries.
  if(verify_cert) {
    if(!host_name.is_null()) {
      X509_VERIFY_PARAM *param = SSL_get0_param(ssl);
      X509_VERIFY_PARAM_set_hostflags(param, X509_CHECK_FLAG_NO_PARTIAL_WILDCARDS);
      if(X509_VERIFY_PARAM_set1_ip_asc(param, host_name.c_str()) != 1) {
	if(SSL_set1_host(ssl, host_name.c_str()) != 1) return ssl_error = gxSSL_HOSTNAME_ERROR;
      }
    }
    SSL_set_verify(ssl, SSL_VERIFY_PEER, 0);
  }
#endif
  // 10/31/2026: A server that accepts TCP and then says nothing must
  // not block the handshake for ever
  gxsSocket_t fd = gxssl_get_fd(ssl);
  gxsslSockTimeouts old;
  gxssl_set_handshake_timeout(fd, handshake_timeout, old);
  int rv = check_ssl_error(SSL_connect(ssl));
  gxssl_restore_timeout(fd, old);
  if(rv != SSL_ERROR_NONE) {
    return ssl_error;
  }
  return ssl_error = gxSSL_NO_ERROR;
}

int gxSSL::AcceptSSLSocket()
// Function used to accept SSL client connections.
// Returns 0 if successful. 
// Returns a non-zero value if the function fails.
{
  if(is_ssl_null()) return ssl_error;
  // 10/31/2026: A client that connects and then says nothing must not
  // block the server for ever
  gxsSocket_t fd = gxssl_get_fd(ssl);
  gxsslSockTimeouts old;
  gxssl_set_handshake_timeout(fd, handshake_timeout, old);
  int rv = SSL_accept(ssl);
  gxssl_restore_timeout(fd, old);
  if(rv <= 0) {
    return ssl_error = gxSSL_ACCEPT_ERROR;
  }
  return ssl_error = gxSSL_NO_ERROR;
}

// 07/31/2021: Include support for openssl 1.0.1
int gxSSL::CloseSSLSocket(int destroy_ssl)
// Function used to close an SSL socket connection.
// Returns 0 if successful. 
// Returns a non-zero value if the function fails.
{
  if(!ssl) return ssl_error;
  // 10/31/2026: Send our close_notify once and do not wait for the
  // peer's. The second SSL_shutdown() blocked reading from a peer that
  // never answers, which hung CloseSSLSocket() and the programs that
  // call it. 0 means our close_notify went out and the peer's has not
  // arrived yet, which is fine: the caller closes the socket next.
  int rv = SSL_shutdown(ssl);
  if(rv != 0 && rv != 1) {
    if(destroy_ssl) DestroySSL();
    return ssl_error = gxSSL_SHUTDOWN_ERROR;
  }
  if(destroy_ssl) DestroySSL();
  return ssl_error = gxSSL_NO_ERROR;
}

int gxSSL::RawWriteSSLSocket(const void *buf, int bytes)
// Send a block of data to the bound socket. NOTE: A raw write
// may return before all the bytes have been written.
// Returns the total number of bytes sent or -1 if an error occurs.
{
  bytes_moved = 0;
  if(is_ssl_null()) return -1;

  int rv = SSL_write(ssl, buf, bytes);
  int err = check_ssl_error(rv);
  if(err != SSL_ERROR_NONE) {
    // Signal to the caller that the connection has closed
    if(err == SSL_ERROR_ZERO_RETURN) {
      return 0;
    }
    return -1;
  }

  ssl_error = gxSSL_NO_ERROR;
  bytes_moved = rv;
  return rv;
}

int gxSSL::RawReadSSLSocket(void *buf, int bytes)
// Receive a block of data from a specified socket. NOTE: A
// raw read may return before all the bytes have been read.
// Returns the total number of bytes received or -1 if an 
// error occurs.
{
  bytes_read = 0; // Reset the byte counter
  if(is_ssl_null()) return -1;

  int rv = SSL_read(ssl, buf, bytes);
  int err = check_ssl_error(rv);
  if(err != SSL_ERROR_NONE) {
    // Signal to the caller that the connection has closed
    if(err == SSL_ERROR_ZERO_RETURN) {
      return 0;
    }
    return -1;
  }
  ssl_error = gxSSL_NO_ERROR;
  bytes_read = rv;
  return rv;
}

int gxSSL::SendSSLSocket(const void *buf, int bytes)
// Send a block of data to the bound socket and do not return
// until all the bytes have been written. Returns the total number 
// of bytes sent or -1 if an error occurs.
{
  bytes_moved = 0; // Reset the byte counter
  if(is_ssl_null()) return -1;

  int num_moved = 0;     // Actual number of bytes written
  int num_req = bytes;   // Number of bytes requested 
  char *p = (char *)buf; // Pointer to the buffer

  while(bytes_moved < bytes) { // Loop until the buffer is empty
    if((num_moved = SSL_write(ssl, p, num_req-bytes_moved)) > 0) {
      bytes_moved += num_moved;  // Increment the byte counter
      p += num_moved;            // Move the buffer pointer for the next read
    }
    else {
      int err = check_ssl_error(num_moved);
      // Signal to the caller that the connection has closed
      if(err == SSL_ERROR_ZERO_RETURN) {
	if(bytes_moved == bytes) {
	  return bytes_moved;
	}
	else {
	  return 0;
	}
      }
      return -1;
    }
  }

  ssl_error = gxSSL_NO_ERROR;
  return bytes_moved;
}

int gxSSL::RecvSSLSocket(void *buf, int bytes)
// Receive a block of data from a specified socket and do not return
// until all the bytes have been read. Returns the total number of
// bytes received or -1 if an error occurs.
{
  return RecvSSLSocket(buf, bytes, 0, 0, 0);
}

int gxSSL::RecvSSLSocket(void *buf, int bytes, int seconds, int useconds)
// Receive a block of data from a specified socket and do not return
// until all the bytes have been read or the timeout value has been 
// exceeded. Returns the total number of bytes received or -1 if an 
// error occurs.
{
  return RecvSSLSocket(buf, bytes, 1, seconds, useconds);
}

// 07/31/2021: Include support for openssl 1.0.1
int gxSSL::RecvSomeSSLSocket(void *buf, int bytes, int seconds, int useconds)
// 11/16/2026: Returns the decrypted bytes available, up to bytes,
// waiting up to the timeout for the first one. Used by line based
// protocols (gxsIMAPClient) that cannot ask for an exact byte count.
// Returns the number of bytes read, 0 if the connection has closed,
// or -1 if an error occurs or the timeout is exceeded.
{
  bytes_read = 0;
  if(is_ssl_null()) return -1;
  if(bytes <= 0) return 0;
  gxSocket gxsocket_object;
  int open_socket = (int)gxssl_get_fd(ssl);
  for(;;) {
    // OpenSSL may already hold decrypted bytes the socket does not show
    if((SSL_pending(ssl) <= 0) &&
       (!gxsocket_object.ReadSelect(open_socket, seconds, useconds))) {
      ssl_error = gxSSL_REQUEST_TIMEOUT;
      return -1;
    }
    int rv = SSL_read(ssl, buf, bytes);
    if(rv > 0) {
      bytes_read = rv;
      ssl_error = gxSSL_NO_ERROR;
      return rv;
    }
    int err = check_ssl_error(rv);
    if(err == SSL_ERROR_ZERO_RETURN) return 0;
    // A record that held no application data, such as a TLS 1.3
    // session ticket: wait for more
    if(err == SSL_ERROR_WANT_READ) continue;
    if(err == SSL_ERROR_SYSCALL && rv == 0) {
      ssl_error = gxSSL_DISCONNECTED_ERROR;
      return 0;
    }
    return -1;
  }
}

int gxSSL::RecvSSLSocket(void *buf, int bytes, int useTimeout, int seconds,
			 int useconds)
// Receive a block of data from a specified socket and do not return
// until all the bytes have been read. Returns the total number of
// bytes received or -1 if an error occurs and 0 bytes read.
// CWS - optional timeout specified; may have 0 timeout to return immediately
// so added 'useTimeout' flag rather than checking for 0 seconds to indicate 
// no timeout.
{
  bytes_read = 0; // Reset the byte counter
  if(is_ssl_null()) return -1;

  int num_read = 0;      // Actual number of bytes read
  int num_req = bytes;   // Number of bytes requested 
  char *p = (char *)buf; // Pointer to the buffer

  int open_socket = (int)gxssl_get_fd(ssl);
  
  gxSocket gxsocket_object;
  
  while(bytes_read < bytes) { // Loop until the buffer is full
    // 10/31/2026: Wait on the socket only if OpenSSL has no decrypted
    // bytes left. SSL_read() decrypts a whole record, so the rest of a
    // record was already read from the socket and select() timed out
    // although the data was there.
    if(useTimeout && (SSL_pending(ssl) <= 0) &&
       (!gxsocket_object.ReadSelect(open_socket, seconds, useconds))) {
      ssl_error = gxSSL_REQUEST_TIMEOUT;
      if(bytes_read > 0) {
	return bytes_read; 
      }
      return -1; // Exceeded the timeout value
    }
    if((num_read = SSL_read(ssl, p, num_req-bytes_read)) > 0) {
      bytes_read += num_read; // Increment the byte counter
      p += num_read;          // Move the buffer pointer for the next read
    }
    else {
      int err = check_ssl_error(num_read);

      // Signal to the caller that the connection has closed
      if(err == SSL_ERROR_ZERO_RETURN) {
	if(bytes_read > 0) {
	  return bytes_read;
	}
	else {
	  return 0;
	}
      }
      return -1; // An error occurred during the read
    }
  }

  ssl_error = gxSSL_NO_ERROR;
  return bytes_read;
}

SSL_CTX *gxSSL::InitCTX(const char *cert_fname, const char *key_fname)
// Function used to initialize an SSL context object using a certificate 
// and key file. Returns a pointer to the context object or a null value 
// if an error occurs.
{
  cert_file = cert_fname;
  key_file = key_fname;
  return InitCTX();
} 

SSL_CTX *gxSSL::InitCTX(const char *cert_fname, const char *key_fname, 
			const char *key_passphrase)
// Function used to initialize an SSL context object using a certificate 
// and key file containing a pass-phrase protected key. Returns a pointer 
// to the context object or a null value if an error occurs.
{
  cert_file = cert_fname;
  key_file = key_fname;
  passwd = key_passphrase;
  return InitCTX();
} 

// 07/31/2021: Include support for openssl 1.0.1
SSL_CTX *gxSSL::InitCTX() 
// Function used to initialize an SSL context object. 
// Returns a pointer to the context object or a null value 
// if an error occurs.
{
  InitSSLibrary();

#if OPENSSL_VERSION_NUMBER >= 0x10100000L
  // 10/25/2026: OpenSSL 1.1 and 3.x. The version specific methods are
  // deprecated, so the TLS and DTLS methods are used with minimum and
  // maximum protocol versions. SSLv2, SSLv3, TLS 1.0 and TLS 1.1 are no
  // longer allowed. gxSSL_SSLv23 and gxSSL_TLS negotiate TLS 1.2 or 1.3.
  const SSL_METHOD *meth = 0;
  int min_version = 0, max_version = 0;
  int is_dtls = 0;
  switch(ssl_proto) {
    case gxSSL_SSLv23:
    case gxSSL_TLS:
      min_version = TLS1_2_VERSION;
      break;
    case gxSSL_TLSv1_2:
      min_version = max_version = TLS1_2_VERSION;
      break;
#if defined (TLS1_3_VERSION)
    case gxSSL_TLSv1_3:
      min_version = max_version = TLS1_3_VERSION;
      break;
#endif
    case gxSSL_DTLS:
      is_dtls = 1;
      min_version = DTLS1_2_VERSION;
      break;
    case gxSSL_DTLSv1_2:
      is_dtls = 1;
      min_version = max_version = DTLS1_2_VERSION;
      break;
    default: // SSLv2, SSLv3, TLSv1, TLSv1.1 and DTLSv1
      ssl_error = gxSSL_PROTOCOL_ERROR;
      return 0;
  }
  if(is_dtls) {
    meth = is_client ? DTLS_client_method() : (is_server ? DTLS_server_method() : DTLS_method());
  }
  else {
    meth = is_client ? TLS_client_method() : (is_server ? TLS_server_method() : TLS_method());
  }
  if(!meth) {
    ssl_error = gxSSL_PROTOCOL_ERROR;
    return 0;
  }
  ctx = SSL_CTX_new(meth);
  if(!ctx) {
    ssl_error = gxSSL_CTX_INIT_ERROR;
    return 0;
  }
  if(SSL_CTX_set_min_proto_version(ctx, min_version) != 1 ||
     (max_version && SSL_CTX_set_max_proto_version(ctx, max_version) != 1)) {
    DestroyCTX();
    ssl_error = gxSSL_PROTOCOL_ERROR;
    return 0;
  }
  // Partial writes are not used; SSL_write() sends all bytes or fails
  SSL_CTX_set_mode(ctx, SSL_MODE_AUTO_RETRY);
#else
  const SSL_METHOD *meth = 0;
  
  // Set the SSL protocol
  switch(ssl_proto) {
    case gxSSL_SSLv23:
      if(is_client) {
	meth = SSLv23_client_method();
      }
      else if(is_server) {
	meth = SSLv23_server_method();
      }
      else {
	meth = SSLv23_method();
      }
      break;

#if OPENSSL_VERSION_NUMBER >= 0x1000200fL
    case gxSSL_TLS:
      if(is_client) {
	meth = TLS_client_method();
      }
      else if(is_server) {
	meth = TLS_server_method();
      }
      else {
	meth = TLS_method();
      }
      break;
    case gxSSL_DTLS:
      if(is_client) {
	meth = DTLS_client_method();
      }
      else if(is_server) {
	meth = DTLS_server_method();
      }
      else {
	meth = DTLS_method();
      }
      break;
#endif

#ifndef OPENSSL_NO_SSL2
    case gxSSL_SSLv2:
      if(is_client) {
#if OPENSSL_VERSION_NUMBER < 0x10100000L
	meth = SSLv2_client_method();
#else
	meth = SSLv23_client_method();
#endif
      }
      else if(is_server) {
#if OPENSSL_VERSION_NUMBER < 0x10100000L
	meth = SSLv2_server_method();
#else
	meth = SSLv23_server_method();
#endif
      }
      else {
#if OPENSSL_VERSION_NUMBER < 0x10100000L
	meth = SSLv2_method();
#else
	meth = SSLv23_method();
#endif
      }
      break;
#endif
#ifndef OPENSSL_NO_SSL3_METHOD
    case gxSSL_SSLv3:
      if(is_client) {
	meth = SSLv3_client_method();
      }
      if(is_server) {
	meth = SSLv3_server_method();
      }
      else {
	meth = SSLv3_method();
      }
      break;
#endif

#ifndef OPENSSL_NO_TLS1_METHOD
    case gxSSL_TLSv1:
      if(is_client) {
#if OPENSSL_VERSION_NUMBER < 0x10100000L
	meth = TLSv1_client_method();
#else
	meth = TLS_client_method();
#endif
      }
      else if(is_server) {
#if OPENSSL_VERSION_NUMBER < 0x10100000L
	meth = TLSv1_server_method();
#else
	meth = TLS_server_method();
#endif
      }
      else {
#if OPENSSL_VERSION_NUMBER < 0x10100000L
	meth = TLSv1_method();
#else
	meth = TLS_method();
#endif
      }
      break;
#endif

#ifndef OPENSSL_NO_TLS1_1_METHOD
    case gxSSL_TLSv1_1:
      if(is_client) {
#if OPENSSL_VERSION_NUMBER < 0x10100000L
	meth = TLSv1_1_client_method();
#else
	meth = TLS_client_method();
#endif
      }
      else if(is_server) {
#if OPENSSL_VERSION_NUMBER < 0x10100000L
	meth = TLSv1_1_server_method();
#else
	meth = TLS_server_method();
#endif
      }
      else {
#if OPENSSL_VERSION_NUMBER < 0x10100000L
	meth = TLSv1_1_method();
#else
	meth = TLS_method();
#endif
      }
      break;
#endif

#ifndef OPENSSL_NO_TLS1_2_METHOD
    case gxSSL_TLSv1_2:
      if(is_client) {
#if OPENSSL_VERSION_NUMBER < 0x10100000L
	meth = TLSv1_2_client_method();
#else
	meth = TLS_client_method();
#endif
      }
      else if(is_server) {
#if OPENSSL_VERSION_NUMBER < 0x10100000L
	meth = TLSv1_2_server_method();
#else
	meth = TLS_server_method();
#endif
      }
      else {
#if OPENSSL_VERSION_NUMBER < 0x10100000L
	meth = TLSv1_2_method();
#else
	meth = TLS_method();
#endif
      }
      break;

#endif

#ifndef OPENSSL_NO_DTLS1_METHOD
    case gxSSL_DTLSv1:
      if(is_client) {
#if OPENSSL_VERSION_NUMBER < 0x10100000L
	meth = DTLSv1_client_method();
#else
	meth = DTLS_client_method();
#endif
      }
      else if(is_server) {
#if OPENSSL_VERSION_NUMBER < 0x10100000L
	meth = DTLSv1_server_method();
#else
	meth = DTLS_server_method();
#endif
      }
      else {
#if OPENSSL_VERSION_NUMBER < 0x10100000L
	meth = DTLSv1_method();
#else
	meth = DTLS_method();
#endif
      }
      break;
#endif

#if OPENSSL_VERSION_NUMBER >= 0x1000200fL
#ifndef OPENSSL_NO_DTLS1_2_METHOD
    case gxSSL_DTLSv1_2:
      if(is_client) {
#if OPENSSL_VERSION_NUMBER < 0x10100000L
        meth = DTLSv1_2_client_method();
#else
	meth = DTLS_client_method();
#endif
      }
      else if(is_server) {
#if OPENSSL_VERSION_NUMBER < 0x10100000L
	meth = DTLSv1_2_server_method();
#else
	meth = DTLS_server_method();
#endif
      }
      else {
#if OPENSSL_VERSION_NUMBER < 0x10100000L
	meth = DTLSv1_2_method();
#else
	meth = DTLS_method();
#endif
      }
      break;
#endif
#endif
    default:
      if(is_client) {
	meth = SSLv23_client_method();
      }
      else if(is_server) {
	meth = SSLv23_server_method();
      }
      else {
	meth = SSLv23_method();
      }
      break;
  }
  if(!meth) {
    ssl_error = gxSSL_PROTOCOL_ERROR;
    return 0;
  }

  ctx = SSL_CTX_new(meth);
  if(!meth) {
    ssl_error = gxSSL_PROTOCOL_ERROR;
    return 0;
  }
  if(!ctx) {
    ssl_error = gxSSL_CTX_INIT_ERROR;
    return 0;
  }
#endif // OPENSSL_VERSION_NUMBER >= 0x10100000L

  int ssl_cert_type;
  switch(cert_type) {
    case gxSSL_PEM:
      ssl_cert_type = SSL_FILETYPE_PEM;
      break;
    case gxSSL_ASN1:
      ssl_cert_type = SSL_FILETYPE_ASN1;
      break;
    default:
      ssl_cert_type = SSL_FILETYPE_PEM;
      break;
  };

  if(!cert_file.is_null()) {
    if(SSL_CTX_use_certificate_file(ctx, 
				    cert_file.c_str(), ssl_cert_type) <= 0) {
      ssl_error = gxSSL_CERT_ERROR;
      DestroyCTX();
      return 0;
    }
  }
  if(!passwd.is_null()) {
    SSL_CTX_set_default_passwd_cb_userdata(ctx, (void *)this);
    SSL_CTX_set_default_passwd_cb(ctx, password_cb2);
  }
  if(!key_file.is_null()) {
    if(SSL_CTX_use_PrivateKey_file(ctx, key_file.c_str() , ssl_cert_type) <= 0) {
      ssl_error = gxSSL_KEY_ERROR;
      DestroyCTX();
      return 0;
    }
  }
  // 10/31/2026: A server with a client CA list requires a client
  // certificate whose chain leads to one of those CAs. They are the
  // only trusted CAs in this context, so a certificate from a public
  // CA in the system store cannot pass.
  if(!client_ca_list.is_null() && !is_client) {
    if(!SSL_CTX_load_verify_locations(ctx, client_ca_list.c_str(), 0)) {
      ssl_error = gxSSL_CALIST_ERROR;
      DestroyCTX();
      return 0;
    }
    // CA names sent in the certificate request, so clients that hold
    // several certificates pick the right one
    STACK_OF(X509_NAME) *names = SSL_load_client_CA_file(client_ca_list.c_str());
    if(!names) {
      ssl_error = gxSSL_CALIST_ERROR;
      DestroyCTX();
      return 0;
    }
    SSL_CTX_set_client_CA_list(ctx, names); // ctx owns names now
    SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER|SSL_VERIFY_FAIL_IF_NO_PEER_CERT, 0);
    // Session resumption with peer verification needs a session ID
    // context; without one OpenSSL refuses resumed sessions
    static const unsigned char sid_ctx[] = "datareel-mtls";
    SSL_CTX_set_session_id_context(ctx, sid_ctx, sizeof(sid_ctx) - 1);
  }
  else if(!ca_list.is_null()) {
    if(!(SSL_CTX_load_verify_locations(ctx, ca_list.c_str(), 0))) {
      ssl_error = gxSSL_CALIST_ERROR;
      DestroyCTX();
      return 0;
    }
  }
  else if(verify_cert) {
    // 10/25/2026: Use the system trust store when no CA list is set
    // 12/30/2026 (6.4.5): on Windows, the Windows store too
    gxssl_system_store(ctx);
  }

#if (OPENSSL_VERSION_NUMBER < 0x00905100L)
  SSL_CTX_set_verify_depth(ctx, 1);
#endif
  
  ssl_error = gxSSL_NO_ERROR;
  return ctx;
}

void gxSSL::DestroyCTX()
// Destroys the context object.
{
  if(ctx) SSL_CTX_free(ctx);
  ctx = 0;
}

void gxSSL::DestroySSL()
// Destroys the SSL object.
{
  if(ssl) SSL_free(ssl);
  ssl = 0;
}

// 07/31/2021: Include support for openssl 1.0.1
int gxSSL::InitSSLibrary()
// Function used to initialize the SSL library. 
// Returns true after initialization or if the 
// library was previously initialized.
{
  // Global SSL library init
  if(!gxSSL::lib_init) {
#if OPENSSL_VERSION_NUMBER >= 0x10100000L
    // 10/25/2026: OpenSSL 1.1 and 3.x initialize themselves. This call
    // loads the error strings and the system configuration (on RHEL the
    // crypto policy) up front, and is thread safe.
    OPENSSL_init_ssl(OPENSSL_INIT_LOAD_SSL_STRINGS | OPENSSL_INIT_LOAD_CRYPTO_STRINGS |
		     OPENSSL_INIT_LOAD_CONFIG, 0);
#else
    SSL_library_init();       // Initialize SSL library
    SSL_load_error_strings(); // Map SSL error numbers to strings
    SSLeay_add_all_algorithms ();
    SSLeay_add_ssl_algorithms ();
#endif
    gxSSL::lib_init = 1;
  }
  return 1;
}

int gxSSL::ReleaseSSLLibrary()
// Function used to release the SSL library. 
// Returns true after releasing the library. 
{
  // Global SSL library release
  gxSSL::lib_init = 0;
  return 1;
}

void gxSSL::init_data_members()
// Internal function used to initialized data members.
{
  ctx = 0;
  ssl = 0;
  socket_bio = file_bio = memory_bio = 0;
  bytes_moved = bytes_read = 0;
  handshake_timeout = gxSSL_DEF_HANDSHAKE_TIMEOUT; // 10/31/2026
  ssl_proto = gxSSL_TLS;
  cert_type = gxSSL_PEM;
  ssl_error = gxSSL_NO_ERROR;
  verify_cert = 0;
  is_client = is_server = 0;
  clear_strings();
  ResetAppError();
}

void gxSSL::clear_strings()
// Internal function used to clear all string members.
{
  random_file.Clear();
  key_file.Clear();
  ca_list.Clear();
  passwd.Clear();
  cert_file.Clear();
  client_ca_list.Clear(); // 10/31/2026
}

int gxSSL::is_ssl_null()
// Returns true if the SSL object is null.
{
  if(!ssl) {
    ssl_error = gxSSL_SSL_INIT_ERROR;
    return 1;
  }
  return 0;
}

int gxSSL::is_ctx_null()
// Returns true if the SSL context object is null.
{
  if(!ctx) {
    ssl_error = gxSSL_CTX_INIT_ERROR;
    return 1;
  }
  return 0;
}

int gxSSL::is_socket_bio_null()
// Returns true if the socket BIO is null.
{
  if(!socket_bio) {
    ssl_error = gxSSL_SBIO_INIT_ERROR;
    return 1;
  }
  return 0;
}

int gxSSL::is_file_bio_null()
// Returns true if the file BIO is null.
{
  if(!file_bio) {
    ssl_error = gxSSL_FBIO_INIT_ERROR;
    return 1;
  }
  return 0;
}

int gxSSL::is_memory_bio_null()
// Returns true if the memory BIO is null.
{
  if(!memory_bio) {
    ssl_error = gxSSL_MBIO_INIT_ERROR;
    return 1;
  }
  return 0;
}

int gxSSL::check_ssl_error(int rv)
// Internal function used to check for SSL library errors.
{
  if(is_ssl_null()) return SSL_ERROR_SSL;

  switch(SSL_get_error(ssl, rv)) {
    case SSL_ERROR_NONE:
      ssl_error = gxSSL_NO_ERROR;
      return SSL_ERROR_NONE;

    case SSL_ERROR_ZERO_RETURN:
      ssl_error = gxSSL_CLOSE_ERROR;
      return SSL_ERROR_ZERO_RETURN;

    case SSL_ERROR_WANT_READ: 
      ssl_error = gxSSL_READ_ERROR;
      return SSL_ERROR_WANT_READ;

    case SSL_ERROR_WANT_WRITE:
      ssl_error = gxSSL_WRITE_ERROR;
      return SSL_ERROR_WANT_WRITE;

    case SSL_ERROR_WANT_CONNECT:
      ssl_error = gxSSL_CONNECT_ERROR;
      return SSL_ERROR_WANT_CONNECT;

    case SSL_ERROR_WANT_ACCEPT:
      ssl_error = gxSSL_ACCEPT_ERROR;
      return SSL_ERROR_WANT_ACCEPT;

    case SSL_ERROR_WANT_X509_LOOKUP:
      ssl_error = gxSSL_X509_LOOKUP_ERROR;
      return SSL_ERROR_WANT_X509_LOOKUP;

    case SSL_ERROR_SYSCALL:
      ssl_error = gxSSL_BIO_ERROR;
      return SSL_ERROR_SYSCALL;
      
    case SSL_ERROR_SSL:
      ssl_error = gxSSL_LIB_ERROR;
      return SSL_ERROR_SSL;

    default:
      ssl_error = gxSSL_LIB_ERROR;
      break;
  }

  return SSL_ERROR_SSL;
}

const char *gxSSL::SSLExceptionMessage()
// Returns a null terminated string that can
// be use to log or print an SSL exception.
{
  // Check to application defined errors
  if(ssl_error == gxSSL_APPDEF_ERROR) {
    return app_err_str.c_str();
  }

  // 10/31/2026: Negative codes read before the start of the array
  if(((int)ssl_error > (gxsMaxOpenSSLExceptionMessages-1)) ||
     ((int)ssl_error < 0)) {
    ssl_error = gxSSL_INVALID_ERROR_CODE;
  }

  // Find the corresponding message in the exception array
  int error = (int)ssl_error;
  return gxsOpenSSLExceptionMessages[error];
}

int gxSSL::VerifyCert(const char *hostname, long *X509_return_code)
// Function used to verify a certificate from the specified hostname. 
// Returns 0 if successful. 
// Returns a non-zero value if the function fails.
{
  if(!hostname) return ssl_error = gxSSL_NULL_PTR_ERROR;
  if(is_ssl_null()) return ssl_error; // 10/31/2026: Crashed with no SSL

  int is_valid = 0;
  X509 *cert;
  long rv;
  
#if OPENSSL_VERSION_NUMBER >= 0x30000000L
  cert = SSL_get1_peer_certificate(ssl);
#else
  cert = SSL_get_peer_certificate(ssl);
#endif
  if(cert) {
    rv = SSL_get_verify_result(ssl);
    // The caller requested the X509 return code
    if(X509_return_code) *X509_return_code = rv;
    if(rv == X509_V_OK) is_valid = 1;
  }
  else {
    // No cert was presented by host
    return ssl_error = gxSSL_PEERCERT_ERROR;
  }
  if(!is_valid) {
    X509_free(cert);
    return ssl_error = gxSSL_CERT_VER_ERROR;
  }

#if OPENSSL_VERSION_NUMBER >= 0x10002000L
  // 10/31/2026: Check the subject alternative names, with wildcards, as
  // well as the common name (as DataReel 7). A numeric host is checked
  // as an IP address. Only the common name was compared, so a
  // certificate with the host name in its alternative names (all public
  // CA certificates) failed, and an IP address was compared as text.
  int host_ok;
  ASN1_OCTET_STRING *ip = a2i_IPADDRESS(hostname);
  if(ip) {
#if OPENSSL_VERSION_NUMBER < 0x10100000L
    host_ok = X509_check_ip(cert, ASN1_STRING_data(ip), 
			    ASN1_STRING_length(ip), 0) == 1;
#else
    host_ok = X509_check_ip(cert, ASN1_STRING_get0_data(ip), 
			    ASN1_STRING_length(ip), 0) == 1;
#endif
    ASN1_OCTET_STRING_free(ip);
  }
  else {
    host_ok = X509_check_host(cert, hostname, 0, 
			      X509_CHECK_FLAG_NO_PARTIAL_WILDCARDS, 0) == 1;
  }
  X509_free(cert);
  if(!host_ok) {
    return ssl_error = gxSSL_PEERCN_ERROR;
  }
#else
  char peer_common_name[256];
  memset(peer_common_name, 0, 256);
  X509_NAME_get_text_by_NID(X509_get_subject_name(cert), 
			    NID_commonName, peer_common_name, 256);

  X509_free(cert);
  if(CaseICmp(peer_common_name, hostname) != 0) {
    return ssl_error = gxSSL_PEERCN_ERROR;
  }
#endif

  return ssl_error = gxSSL_NO_ERROR;
}

int gxSSL::GetPeerCertInfo(gxString &subject, gxString &issuer)
// 10/24/2026: Passes back the subject and issuer names of the peer's
// certificate. Returns 0 if successful or a non-zero value if the peer
// did not present a certificate.
{
  subject.Clear(); issuer.Clear();
  if(is_ssl_null()) return ssl_error;
#if OPENSSL_VERSION_NUMBER >= 0x30000000L
  X509 *cert = SSL_get1_peer_certificate(ssl);
#else
  X509 *cert = SSL_get_peer_certificate(ssl);
#endif
  if(!cert) return ssl_error = gxSSL_PEERCERT_ERROR;
  char buf[4096];
  memset(buf, 0, sizeof(buf));
  X509_NAME_oneline(X509_get_subject_name(cert), buf, sizeof(buf));
  subject = buf;
  memset(buf, 0, sizeof(buf));
  X509_NAME_oneline(X509_get_issuer_name(cert), buf, sizeof(buf));
  issuer = buf;
  X509_free(cert);
  return ssl_error = gxSSL_NO_ERROR;
}

const char *gxSSL::CertVerifyErrorString(long X509_return_code)
// 10/24/2026: Returns a string for a VerifyCert() return code
{
  return X509_verify_cert_error_string(X509_return_code);
}

int gxSSL::SetDefaultCAPaths()
// 10/31/2026: Trust the system certificate store in this context, for
// clients that check a server with VerifyCert() and have no CA list.
// Call after InitCTX(). Returns 0 if successful.
{
  if(is_ctx_null()) return ssl_error;
  if(gxssl_system_store(ctx) != 1) { // 12/30/2026 (6.4.5): Windows store too
    return ssl_error = gxSSL_CALIST_ERROR;
  }
  return ssl_error = gxSSL_NO_ERROR;
}

int gxSSL::VerifyClientCert(long *X509_return_code)
// 10/31/2026: Server side check of the client certificate. The chain
// was checked during the handshake against the client CA list (see
// InitCTX()); this makes sure a certificate was sent and that the
// check passed. SSL_get_verify_result() alone returns X509_V_OK when
// no certificate was sent, so the certificate is checked first.
// Returns 0 if successful.
{
  if(X509_return_code) *X509_return_code = 0;
  if(is_ssl_null()) return ssl_error;
  // The context may belong to another gxSSL object (a listening
  // gxStream), so look at the verify mode instead of this object's
  // client CA list
  if(!(SSL_get_verify_mode(ssl) & SSL_VERIFY_PEER)) {
    return ssl_error = gxSSL_CALIST_ERROR;
  }
  X509 *cert = SSL_get_peer_certificate(ssl);
  if(!cert) return ssl_error = gxSSL_PEERCERT_ERROR;
  X509_free(cert);
  long rv = SSL_get_verify_result(ssl);
  if(X509_return_code) *X509_return_code = rv;
  if(rv != X509_V_OK) return ssl_error = gxSSL_CERT_VER_ERROR;
  return ssl_error = gxSSL_NO_ERROR;
}

int gxSSL::GetPeerCertIdentity(gxString &sha256_fingerprint, gxString &cn)
// 10/31/2026: Passes back the SHA-256 fingerprint and the subject CN
// of the peer's certificate. Returns 0 if successful.
{
  sha256_fingerprint.Clear(); cn.Clear();
  if(is_ssl_null()) return ssl_error;
  X509 *cert = SSL_get_peer_certificate(ssl);
  if(!cert) return ssl_error = gxSSL_PEERCERT_ERROR;

  unsigned char md[EVP_MAX_MD_SIZE];
  unsigned int md_len = 0;
  if(!X509_digest(cert, EVP_sha256(), md, &md_len) || md_len == 0) {
    X509_free(cert);
    return ssl_error = gxSSL_SHA_ERROR;
  }
  static const char hex[] = "0123456789ABCDEF";
  char hbuf[EVP_MAX_MD_SIZE * 3 + 1];
  unsigned int pos = 0;
  for(unsigned int i = 0; i < md_len; i++) {
    if(i > 0) hbuf[pos++] = ':';
    hbuf[pos++] = hex[(md[i] >> 4) & 0x0F];
    hbuf[pos++] = hex[md[i] & 0x0F];
  }
  hbuf[pos] = 0;
  sha256_fingerprint = hbuf;

  // Exactly one CN, with no NUL in it, or none at all
  X509_NAME *name = X509_get_subject_name(cert);
  int idx = name ? X509_NAME_get_index_by_NID(name, NID_commonName, -1) : -1;
  if(idx >= 0 && X509_NAME_get_index_by_NID(name, NID_commonName, idx) < 0) {
    ASN1_STRING *data = X509_NAME_ENTRY_get_data(X509_NAME_get_entry(name, idx));
    unsigned char *utf8 = 0;
    int len = data ? ASN1_STRING_to_UTF8(&utf8, data) : -1;
    if(len > 0 && utf8) {
      if(memchr(utf8, 0, (size_t)len) == 0) {
	cn.InsertAt(0, (const char *)utf8, (unsigned)len);
      }
    }
    if(utf8) OPENSSL_free(utf8);
  }
  X509_free(cert);
  return ssl_error = gxSSL_NO_ERROR;
}

// 07/31/2021: Include support for openssl 1.0.1
int gxSSL::MakeDHParms(const char *dh_fname, 
		       unsigned char *dh1024_p, int dh1024_p_len,  
		       unsigned char *dh1024_g, int dh1024_g_len)
// Write Diffie-Hellman parameters to the dh_fname file. 
// Returns 0 if successful. 
// Returns a non-zero value if the function fails.
{
  // 10/14/2026: The default group is now the RFC 7919 ffdhe2048 group
  // (2048-bit prime, generator 2). The previous 1024-bit default prime is
  // rejected by OpenSSL 3 at its default security level ("dh key too
  // small") and is too weak to use (Logjam).
  unsigned char dh1024_p_default[256] = {
    0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xAD,0xF8,0x54,0x58,
    0xA2,0xBB,0x4A,0x9A,0xAF,0xDC,0x56,0x20,0x27,0x3D,0x3C,0xF1,
    0xD8,0xB9,0xC5,0x83,0xCE,0x2D,0x36,0x95,0xA9,0xE1,0x36,0x41,
    0x14,0x64,0x33,0xFB,0xCC,0x93,0x9D,0xCE,0x24,0x9B,0x3E,0xF9,
    0x7D,0x2F,0xE3,0x63,0x63,0x0C,0x75,0xD8,0xF6,0x81,0xB2,0x02,
    0xAE,0xC4,0x61,0x7A,0xD3,0xDF,0x1E,0xD5,0xD5,0xFD,0x65,0x61,
    0x24,0x33,0xF5,0x1F,0x5F,0x06,0x6E,0xD0,0x85,0x63,0x65,0x55,
    0x3D,0xED,0x1A,0xF3,0xB5,0x57,0x13,0x5E,0x7F,0x57,0xC9,0x35,
    0x98,0x4F,0x0C,0x70,0xE0,0xE6,0x8B,0x77,0xE2,0xA6,0x89,0xDA,
    0xF3,0xEF,0xE8,0x72,0x1D,0xF1,0x58,0xA1,0x36,0xAD,0xE7,0x35,
    0x30,0xAC,0xCA,0x4F,0x48,0x3A,0x79,0x7A,0xBC,0x0A,0xB1,0x82,
    0xB3,0x24,0xFB,0x61,0xD1,0x08,0xA9,0x4B,0xB2,0xC8,0xE3,0xFB,
    0xB9,0x6A,0xDA,0xB7,0x60,0xD7,0xF4,0x68,0x1D,0x4F,0x42,0xA3,
    0xDE,0x39,0x4D,0xF4,0xAE,0x56,0xED,0xE7,0x63,0x72,0xBB,0x19,
    0x0B,0x07,0xA7,0xC8,0xEE,0x0A,0x6D,0x70,0x9E,0x02,0xFC,0xE1,
    0xCD,0xF7,0xE2,0xEC,0xC0,0x34,0x04,0xCD,0x28,0x34,0x2F,0x61,
    0x91,0x72,0xFE,0x9C,0xE9,0x85,0x83,0xFF,0x8E,0x4F,0x12,0x32,
    0xEE,0xF2,0x81,0x83,0xC3,0xFE,0x3B,0x1B,0x4C,0x6F,0xAD,0x73,
    0x3B,0xB5,0xFC,0xBC,0x2E,0xC2,0x20,0x05,0xC5,0x8E,0xF1,0x83,
    0x7D,0x16,0x83,0xB2,0xC6,0xF3,0x4A,0x26,0xC1,0xB2,0xEF,0xFA,
    0x88,0x6B,0x42,0x38,0x61,0x28,0x5C,0x97,0xFF,0xFF,0xFF,0xFF,
    0xFF,0xFF,0xFF,0xFF
  };
  unsigned char dh1024_g_default[1] = { 0x02 };
  
  // 10/14/2026: Uses the OpenSSL 3 EVP_PKEY interface when available (the
  // DH_* functions are deprecated), checks every allocation and frees
  // the prime and generator numbers on every error path.
  BIGNUM *p = 0, *g = 0;
  if(dh1024_p) {
    if(dh1024_p_len <= 0) return ssl_error = gxSSL_DHPARMS_GEN_ERROR;
    p = BN_bin2bn(dh1024_p, dh1024_p_len, 0);
  }
  else {
    p = BN_bin2bn(dh1024_p_default, sizeof(dh1024_p_default), 0);
  }
  if(dh1024_g) {
    if(dh1024_g_len <= 0) {
      BN_free(p);
      return ssl_error = gxSSL_DHPARMS_GEN_ERROR;
    }
    g = BN_bin2bn(dh1024_g, dh1024_g_len, 0);
  }
  else {
    g = BN_bin2bn(dh1024_g_default, sizeof(dh1024_g_default), 0);
  }
  if((p == 0) || (g == 0)) {
    BN_free(p); BN_free(g);
    return ssl_error = gxSSL_DHPARMS_GEN_ERROR;
  }

  FILE *fp = fopen(dh_fname, "w+b");
  if(!fp) {
    app_err_str << clear << "SSL exception: Can't write DH parms file " 
		<< dh_fname;
    BN_free(p); BN_free(g);
    return ssl_error = gxSSL_APPDEF_ERROR;
  }

  int written = 0;
#if OPENSSL_VERSION_NUMBER >= 0x30000000L
  OSSL_PARAM_BLD *bld = OSSL_PARAM_BLD_new();
  OSSL_PARAM *params = 0;
  EVP_PKEY_CTX *pctx = 0;
  EVP_PKEY *dh_key = 0;
  BIO *out = 0;
  if(bld &&
     OSSL_PARAM_BLD_push_BN(bld, OSSL_PKEY_PARAM_FFC_P, p) &&
     OSSL_PARAM_BLD_push_BN(bld, OSSL_PKEY_PARAM_FFC_G, g) &&
     (params = OSSL_PARAM_BLD_to_param(bld)) != 0 &&
     (pctx = EVP_PKEY_CTX_new_from_name(0, "DH", 0)) != 0 &&
     EVP_PKEY_fromdata_init(pctx) == 1 &&
     EVP_PKEY_fromdata(pctx, &dh_key, EVP_PKEY_KEY_PARAMETERS, params) == 1 &&
     (out = BIO_new_fp(fp, BIO_NOCLOSE)) != 0) {
    written = PEM_write_bio_Parameters(out, dh_key);
  }
  BIO_free(out);
  EVP_PKEY_free(dh_key);
  EVP_PKEY_CTX_free(pctx);
  OSSL_PARAM_free(params);
  OSSL_PARAM_BLD_free(bld);
  BN_free(p); BN_free(g);
#elif OPENSSL_VERSION_NUMBER >= 0x10100000L
  DH *dh = DH_new();
  if(dh && DH_set0_pqg(dh, p, 0, g) == 1) {
    p = g = 0; // Now owned by dh
    written = PEM_write_DHparams(fp, dh);
  }
  BN_free(p); BN_free(g);
  if(dh) DH_free(dh);
#else
  DH *dh = DH_new();
  if(dh) {
    dh->p = p; dh->g = g;
    p = g = 0; // Now owned by dh
    written = PEM_write_DHparams(fp, dh);
    DH_free(dh);
  }
  BN_free(p); BN_free(g);
#endif

  fclose(fp);
  if(!written) return ssl_error = gxSSL_DHPARMS_GEN_ERROR;
  return ssl_error = gxSSL_NO_ERROR;
}

int gxSSL::LoadDHParms(const char *fname)
// Load Diffie-Hellman parameters store in fname. 
// Returns 0 if successful. 
// Returns a non-zero value if the function fails.
{
  // 10/14/2026: Frees the file BIO on every path, treats any result other than
  // 1 as a failure (the old "< 0" test never failed) and uses the
  // OpenSSL 3 EVP_PKEY interface when available.
  if(!ctx) return ssl_error = gxSSL_DHPARMS_ERROR;
  BIO *tmp_bio = BIO_new_file(fname, "r");
  if(tmp_bio == 0) { 
    return ssl_error = gxSSL_DHPARMS_ERROR;
  }

#if OPENSSL_VERSION_NUMBER >= 0x30000000L
  EVP_PKEY *dh_key = PEM_read_bio_Parameters(tmp_bio, 0);
  BIO_free(tmp_bio);
  if(!dh_key) return ssl_error = gxSSL_DHPARMS_ERROR;
  if(SSL_CTX_set0_tmp_dh_pkey(ctx, dh_key) != 1) { // ctx owns dh_key on success
    EVP_PKEY_free(dh_key);
    return ssl_error = gxSSL_DHPARMS_ERROR;
  }
#else
  DH *ret = PEM_read_bio_DHparams(tmp_bio, 0, 0, 0);
  BIO_free(tmp_bio);
  if(!ret) return ssl_error = gxSSL_DHPARMS_ERROR;
  if(SSL_CTX_set_tmp_dh(ctx, ret) != 1) {
    DH_free(ret);
    return ssl_error = gxSSL_DHPARMS_ERROR;
  }
  DH_free(ret);
#endif

  return ssl_error = gxSSL_NO_ERROR;
}

int gxSSL::MakeRSAEphKey(int key_len)
// Generate ephemeral RSA (Rivest, Shamir, Adleman) key. 
// Returns 0 if successful. 
// Returns a non-zero value if the function fails.
{
  if(InitPRNG() != gxSSL_NO_ERROR) return ssl_error;

#if OPENSSL_VERSION_NUMBER < 0x10100000L
  if(key_len < 512) key_len = 512;
  RSA *rsa = RSA_generate_key(key_len, RSA_F4, 0, 0);
  if(!rsa) {
    return ssl_error = gxSSL_RSAGEN_ERROR;
  }
  if(!SSL_CTX_set_tmp_rsa(ctx, rsa)) {
    return ssl_error = gxSSL_RSAGEN_ERROR;
  }
  RSA_free(rsa);
#else
  // 10/14/2026: Since OpenSSL 1.1.0 SSL_CTX_set_tmp_rsa() does nothing (TLS no
  // longer uses ephemeral RSA keys), so no key is generated here.
  (void)key_len;
#endif
  
  return ssl_error = gxSSL_NO_ERROR;
}

int gxSSL::InitPRNG(const char *r_file, int check_prng_init)
// Function used to initialize the pseudo random number generator 
// using a random number file. If check_prng_init is true the 
// current status of the random number generator will be checked
// before initialization.
// Returns 0 if successful. 
// Returns a non-zero value if the function fails.
{
  random_file = r_file;
  return InitPRNG(check_prng_init);
}

int gxSSL::InitPRNG(int check_prng_init)
// Function used to initialize the pseudo random number generator. 
// If check_prng_init is true the current status of the random number 
// generator will be checked before initialization.
// Returns 0 if successful. 
// Returns a non-zero value if the function fails.
{
  if(check_prng_init) {
    if(RAND_status()) {
      return ssl_error = gxSSL_NO_ERROR;
    }
  }

  if(!random_file.is_null()) {
    RAND_load_file(random_file.c_str(), 16384);
    if(RAND_status()) { 
      return ssl_error = gxSSL_NO_ERROR;
    }
    else {
      return ssl_error = gxSSL_PRNG_ERROR;
    }
  }

  MemoryBuffer mbuf1;
  const unsigned max_rand = 256;
  unsigned i;

  gxRandom prng1(max_rand); 
  unsigned *rand_table = prng1.PRNGTable(max_rand);
  if(!rand_table) {
    return ssl_error = gxSSL_PRNG_ERROR;
  }

  for(i = 0; i < 16; i++) {
    mbuf1.Cat(rand_table, (max_rand*sizeof(unsigned)));
    if(!prng1.PRNGTable(rand_table, max_rand)) {
      delete[] rand_table; // 10/14/2026: Was a scalar delete of new[]
      return ssl_error = gxSSL_PRNG_ERROR;
    }
  }

  unsigned int random_number;
  unsigned num_bytes = mbuf1.length()/4;
  unsigned a, b, c ,d;

  i = 0;
  while(num_bytes--) {
    a = b = c = d = 0;
    if(i < (mbuf1.length()-1)) a = (unsigned)mbuf1[i++];
    if(i < (mbuf1.length()-1)) b += (unsigned)mbuf1[i++];
    if(i < (mbuf1.length()-1)) c += (unsigned)mbuf1[i++];
    if(i < (mbuf1.length()-1)) d += (unsigned)mbuf1[i++];
    a = a & 0xFF;
    b = (b<<8) & 0xFF00;
    c = (c<<16) & 0xFF0000;
    d = (d<<24) & 0xFF000000;
    random_number = a + b + c + d;
    RAND_seed(&random_number, sizeof(random_number));
  }

  gxRandom prng2(max_rand);  
  if(!prng2.PRNGTable(rand_table, max_rand)) {
    delete[] rand_table; // 10/14/2026: Was a scalar delete of new[]
    return ssl_error = gxSSL_PRNG_ERROR;
  }

  MemoryBuffer mbuf2;
  for(i = 0; i < 16; i++) {
    mbuf2.Cat(rand_table, (max_rand*sizeof(unsigned)));
    if(!prng2.PRNGTable(rand_table, max_rand)) {
      delete[] rand_table; // 10/14/2026: Was a scalar delete of new[]
      return ssl_error = gxSSL_PRNG_ERROR;
    }
  }

  delete[] rand_table; // 10/14/2026: Was a scalar delete of new[]
  a = b = c = d = 0;
  RAND_add(mbuf2.m_buf(), mbuf2.length(), 
	   (double)prng2.Seed(a, b, c, d));

  if(RAND_status() == 0) {
    return ssl_error = gxSSL_PRNG_ERROR;
  }

  return ssl_error = gxSSL_NO_ERROR;
}
#if OPENSSL_VERSION_NUMBER >= 0x30000000L
// Passes OpenSSL 3 key generation progress to a KeyGenCallbackFunc
struct gxsslKeyGenCallbackData {
  KeyGenCallbackFunc cb_func;
  void *cb_arg;
};

static int gxssl_keygen_cb(EVP_PKEY_CTX *kctx)
{
  gxsslKeyGenCallbackData *d = (gxsslKeyGenCallbackData *)EVP_PKEY_CTX_get_app_data(kctx);
  if(d && d->cb_func) {
    d->cb_func(EVP_PKEY_CTX_get_keygen_info(kctx, 0), EVP_PKEY_CTX_get_keygen_info(kctx, 1), d->cb_arg);
  }
  return 1; // Continue key generation
}
#endif

int gxSSL::MakeRSAPrivateKey(const char *key_fname, int key_len,
			     KeyGenCallbackFunc cb_func, void *cb_arg)
// Function used to write a private RSA (Rivest, Shamir, Adleman) key to 
// the key_fname file. The length of the key is set by the key_len variable, 
// which must be a minimum of 512. An optional callback function can be used 
// with an optional callback argument if any additional processing must be 
// preformed during key generation.
// Returns 0 if successful. 
// Returns a non-zero value if the function fails
{
  // 10/14/2026: Generates the key before opening the file, closes the file and
  // frees the key, exponent and callback objects on every path, and uses
  // the OpenSSL 3 EVP_PKEY interface when available (RSA_* is deprecated).
  if(key_len < 512) key_len = 512;
  if(InitPRNG(1) != gxSSL_NO_ERROR) return ssl_error;

  EVP_PKEY *private_key = 0;

#if OPENSSL_VERSION_NUMBER >= 0x30000000L
  gxsslKeyGenCallbackData cb_data;
  cb_data.cb_func = cb_func;
  cb_data.cb_arg = cb_arg;
  EVP_PKEY_CTX *kctx = EVP_PKEY_CTX_new_from_name(0, "RSA", 0);
  if(kctx && EVP_PKEY_keygen_init(kctx) == 1 &&
     EVP_PKEY_CTX_set_rsa_keygen_bits(kctx, key_len) == 1) {
    if(cb_func) {
      EVP_PKEY_CTX_set_app_data(kctx, &cb_data);
      EVP_PKEY_CTX_set_cb(kctx, gxssl_keygen_cb);
    }
    if(EVP_PKEY_keygen(kctx, &private_key) != 1) private_key = 0;
  }
  EVP_PKEY_CTX_free(kctx);
#elif OPENSSL_VERSION_NUMBER >= 0x10100000L
  BIGNUM *bne = BN_new();
  BN_GENCB *pcb = BN_GENCB_new();
  RSA *rsa = RSA_new();
  private_key = EVP_PKEY_new();
  if(bne && pcb && rsa && private_key && BN_set_word(bne, RSA_F4) == 1) {
    BN_GENCB_set_old(pcb, cb_func, cb_arg);
    if(RSA_generate_key_ex(rsa, key_len, bne, pcb) == 1 &&
       EVP_PKEY_assign_RSA(private_key, rsa)) {
      rsa = 0; // Now owned by private_key
    }
    else {
      EVP_PKEY_free(private_key);
      private_key = 0;
    }
  }
  else if(private_key) {
    EVP_PKEY_free(private_key);
    private_key = 0;
  }
  if(rsa) RSA_free(rsa);
  if(pcb) BN_GENCB_free(pcb);
  if(bne) BN_free(bne);
#else
  private_key = EVP_PKEY_new();
  if(private_key) {
    RSA *rsa = RSA_generate_key(key_len, RSA_F4, cb_func, cb_arg);
    if(!rsa || !EVP_PKEY_assign_RSA(private_key, rsa)) {
      if(rsa) RSA_free(rsa);
      EVP_PKEY_free(private_key);
      private_key = 0;
    }
  }
#endif

  if(!private_key) return ssl_error = gxSSL_RSAGEN_ERROR;

  // 10/31/2026: The private key file is owner-only (mode 0600 on UNIX,
  // a protected DACL for the current user on Windows) before the key is
  // written. It used to get the umask permissions, usually readable by
  // every user (found by the DataReel 7.3 security sweep).
#if defined (__UNIX__)
  FILE *fp = 0;
  int fd = open(key_fname, O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC, S_IRUSR|S_IWUSR);
  if(fd >= 0) {
    if(fchmod(fd, S_IRUSR|S_IWUSR) == 0) fp = fdopen(fd, "wb");
    if(!fp) close(fd);
  }
#else
  FILE *fp = fopen(key_fname, "w+b");
  if(fp && (gxdFPTRMakePrivate(key_fname) != 0)) {
    fclose(fp);
    remove(key_fname);
    fp = 0;
  }
#endif
  if(!fp) {
    app_err_str << clear << "SSL exception: Can't write RSA private key file " 
		<< key_fname;
    EVP_PKEY_free(private_key);
    return ssl_error = gxSSL_APPDEF_ERROR;
  }

  int written = PEM_write_PrivateKey(fp, private_key, 0, 0, 0, 0, 0);
  fclose(fp);
  EVP_PKEY_free(private_key);
  if(!written) return ssl_error = gxSSL_RSAGEN_ERROR;
  return ssl_error = gxSSL_NO_ERROR;
}

int gxSSL::add_cert_ext(X509 *cert, int nid, char *value)
// Internal function used to add extensions to an X509 certificate.
// Returns 0 if successful. 
// Returns a non-zero value if the function fails.
{
  X509_EXTENSION *ex;
  X509V3_CTX x509_ctx;

  // Sets context of extension with no configuration database
  X509V3_set_ctx_nodb(&x509_ctx);

  // Assuming target since is self signed
  X509V3_set_ctx(&x509_ctx, cert, cert, 0, 0, 0);
  ex = X509V3_EXT_conf_nid(0, &x509_ctx, nid, value);

  if(!ex) {
    return ssl_error = gxSSL_X509_GEN_ERROR;
  }

  X509_add_ext(cert, ex, -1);
  X509_EXTENSION_free(ex);

  return ssl_error = gxSSL_NO_ERROR;
}

int gxSSL::MakeCertReq(const char *key_fname, gxCertIssuerInfo &ci,
		       const char *req_fname)
// Function used to write a public key and self-signed X509 certificate 
// request to the req_file. The key_file must contain the private key. 
// The ci variable is used to set the issuer information for self-signing 
// the certificate. 
// Returns 0 if successful. 
// Returns a non-zero value if the function fails.
{
  FILE *fp = fopen(key_fname, "rb");
  if(!fp) {
    app_err_str << clear << "SSL exception: Can't read RSA private key file " 
		<< key_fname;
    return ssl_error = gxSSL_APPDEF_ERROR;
  }

  EVP_PKEY *private_key = PEM_read_PrivateKey(fp, 0, 0, 0);
  fclose(fp); // 10/31/2026: Was left open when the key could not be read
  if(!private_key) {
    return ssl_error = gxSSL_KEY_ERROR;
  }

  X509 *x = X509_new(); // 10/14/2026: Was "x = x=X509_new()" (undefined order)
  if(!x) {
    EVP_PKEY_free(private_key);
    return ssl_error = gxSSL_X509_GEN_ERROR;
  }
  
  if(ci.sn < 0) ci.sn = 0;
  if(ci.days <= 0) ci.days = 28;
  X509_set_version(x,2);
  ASN1_INTEGER_set(X509_get_serialNumber(x), ci.sn);
  X509_gmtime_adj(X509_get_notBefore(x), 0);
  // 10/31/2026: Multiply in long; the int product overflowed for more
  // than 24855 days. 100 years at most.
  if(ci.days > 36525) ci.days = 36525;
  X509_gmtime_adj(X509_get_notAfter(x), 60L*60L*24L*(long)ci.days);
  X509_set_pubkey(x, private_key);

  X509_NAME *name = X509_get_subject_name(x);
  if(!name) {
    X509_free(x);
    EVP_PKEY_free(private_key);
    CRYPTO_cleanup_all_ex_data();
    return ssl_error = gxSSL_X509_REQGEN_ERROR;
  }

  // Set the certificate issuer fields
  if(!ci.C.is_null()) {
    if(!X509_NAME_add_entry_by_txt(name, "C", // Country Name = C
				   MBSTRING_ASC, 
				   (unsigned char *)ci.C.c_str(), 
				   -1, -1, 0)) {
      X509_free(x);
      EVP_PKEY_free(private_key);
      CRYPTO_cleanup_all_ex_data();
      app_err_str << clear << "SSL exception: Bad country name in cert req";
      return ssl_error = gxSSL_APPDEF_ERROR;
    }
  }
  if(!ci.ST.is_null()) {
    if(!X509_NAME_add_entry_by_txt(name, "ST", // State or Province Name = ST
				   MBSTRING_ASC, 
				   (unsigned char *)ci.ST.c_str(), 
				   -1, -1, 0)) {
      X509_free(x);
      EVP_PKEY_free(private_key);
      CRYPTO_cleanup_all_ex_data();
      app_err_str << clear 
		  << "SSL exception: Bad state or province in cert req";
      return ssl_error = gxSSL_APPDEF_ERROR;
    }
  }
  if(!ci.L.is_null()) {
    if(!X509_NAME_add_entry_by_txt(name, "L", // Locality Name = L
				   MBSTRING_ASC, 
				   (unsigned char *)ci.L.c_str(), 
				   -1, -1, 0)) {
      X509_free(x);
      EVP_PKEY_free(private_key);
      CRYPTO_cleanup_all_ex_data();
      app_err_str << clear << "SSL exception: Bad locality in cert req";
      return ssl_error = gxSSL_APPDEF_ERROR;
    }
  }
  if(!ci.O.is_null()) {
    if(!X509_NAME_add_entry_by_txt(name, "O", // Organization Name = O
				   MBSTRING_ASC, 
				   (unsigned char *)ci.O.c_str(), 
				   -1, -1, 0)) {
      X509_free(x);
      EVP_PKEY_free(private_key);
      CRYPTO_cleanup_all_ex_data();
      app_err_str << clear 
		  << "SSL exception: Bad organization name in cert req";
      return ssl_error = gxSSL_APPDEF_ERROR;
    }
  }
  if(!ci.OU.is_null()) {
    if(!X509_NAME_add_entry_by_txt(name, "OU", // Organizational Unit Name = OU
				   MBSTRING_ASC, 
				   (unsigned char *)ci.OU.c_str(), 
				   -1, -1, 0)) {
      X509_free(x);
      EVP_PKEY_free(private_key);
      CRYPTO_cleanup_all_ex_data();
      app_err_str << clear 
		  << "SSL exception: Bad organization unit in cert req";
      return ssl_error = gxSSL_APPDEF_ERROR;
    }
  }
  if(!ci.CN.is_null()) {
    if(!X509_NAME_add_entry_by_txt(name, "CN", // Common Name = CN
				   MBSTRING_ASC, 
				   (unsigned char *)ci.CN.c_str(), 
				   -1, -1, 0)) {
      X509_free(x);
      EVP_PKEY_free(private_key);
      CRYPTO_cleanup_all_ex_data();
      app_err_str << clear << "SSL exception: Bad common name in cert req";
      return ssl_error = gxSSL_APPDEF_ERROR;
    }
  }

  // Self sign by setting issuer name to same subject
  X509_set_issuer_name(x, name);
  
  // Standard extensions
  if(!ci.basic_constraints.is_null()) {
    if(add_cert_ext(x, NID_basic_constraints, ci.basic_constraints.c_str()) != 
       gxSSL_NO_ERROR) {
      X509_free(x);
      EVP_PKEY_free(private_key);
      CRYPTO_cleanup_all_ex_data();
      return ssl_error;
    }
  }
  if(!ci.key_usage.is_null()) {
    if(add_cert_ext(x, NID_key_usage, ci.key_usage.c_str()) != gxSSL_NO_ERROR) {
      X509_free(x);
      EVP_PKEY_free(private_key);
      CRYPTO_cleanup_all_ex_data();
      return ssl_error;
    }
  }
  if(!ci.subject_key_identifier.is_null()) {
    if(add_cert_ext(x, NID_subject_key_identifier, ci.subject_key_identifier.c_str()) !=
       gxSSL_NO_ERROR) {
      X509_free(x);
      EVP_PKEY_free(private_key);
      CRYPTO_cleanup_all_ex_data();
      return ssl_error;
    }
  }

  // Netscape specific extensions
  if(!ci.netscape_cert_type.is_null()) {
   if(add_cert_ext(x, NID_netscape_cert_type, ci.netscape_cert_type.c_str()) !=
      gxSSL_NO_ERROR) {
     X509_free(x);
     EVP_PKEY_free(private_key);
     CRYPTO_cleanup_all_ex_data();
     return ssl_error;
   }
  }
  if(!ci.netscape_comment.is_null()) {
    if(add_cert_ext(x, NID_netscape_comment, ci.netscape_comment.c_str()) !=
       gxSSL_NO_ERROR) {
      X509_free(x);
      EVP_PKEY_free(private_key);
      CRYPTO_cleanup_all_ex_data();
      return ssl_error;
    }
  }
  
  // 10/24/2026: Sign with SHA-256. Windows Schannel and current browsers
  // reject MD5 signed certs.
  if(!X509_sign(x, private_key, EVP_sha256())) {
    X509_free(x);
    EVP_PKEY_free(private_key);
    CRYPTO_cleanup_all_ex_data();
    app_err_str << clear << "SSL exception: Error self signing cert req";
    return ssl_error = gxSSL_APPDEF_ERROR;
  }

  fp = fopen(req_fname, "w+b");
  if(!fp) {
    app_err_str << clear << "SSL exception: Can't write cert request file " 
		<< req_fname;
    X509_free(x);
    EVP_PKEY_free(private_key);
    CRYPTO_cleanup_all_ex_data();
    return ssl_error = gxSSL_APPDEF_ERROR;
  }
  if(!PEM_write_X509(fp, x)) {
    fclose(fp); // 10/31/2026: Was left open on a write error
    X509_free(x);
    EVP_PKEY_free(private_key);
    CRYPTO_cleanup_all_ex_data();
    app_err_str << clear 
		<< "SSL exception: Error writing X509 cert req " 
		<< req_fname;
    return ssl_error = gxSSL_APPDEF_ERROR;
  }

  fclose(fp);
  X509_free(x);
  EVP_PKEY_free(private_key);
  CRYPTO_cleanup_all_ex_data();

  return ssl_error = gxSSL_NO_ERROR;
}

#endif // !__USE_GX_SCHANNEL__

#endif // __USE_GX_SSL_EXTENSIONS__

#if defined (__USE_GX_SSL_EXTENSIONS__) && defined (__USE_GX_SCHANNEL__)
// 10/24/2026: The Windows Schannel version of the gxSSL class is in
// gxsschan.cpp, which is compiled as part of this file so the build
// files do not need another object file.
#define __GX_SSL_SCHANNEL_SOURCE__
#include "gxsschan.cpp"
#endif
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //

