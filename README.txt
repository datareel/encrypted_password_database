Encrypted Password Database

Release 2026.112 alpha 1 (2026.111 is the stable production release)

Supports Windows 11, Windows Server 2022 and Windows Server 2025 (64-bit)
Supports Windows 10 version 1903 or later and Windows 11 (32-bit, legacy)
Supports Red Hat Enterprise Linux 8, 9, and 10 (also as RPMs), and any
x86_64 Linux with glibc 2.28 or later (Debian, Ubuntu, SUSE, Fedora)

The Encrypted Password Database is an enterprise level application for
storing authentication information and automating application password
management.

RELEASE 2026.112: KMS BLOCKS (DRKMS KEY SERVER)
-----------------------------------------------
2026.112 alpha 1 (12/28/2026) is the alpha release of the next EPDB
version, which adds the drkms key server features (KMS blocks), for
testing with the drkms 2026.112 alpha 1 key server. 2026.111 is the
stable production release: do not use 2026.112 alpha 1 on databases
that hold real passwords.

* KMS blocks (KMS BLOCKS below): a database can hold blocks named
  kms:<kek>, one per key-encryption key of the DataReel drkms key
  server, and a server or desktop opens it through the key server with
  its own client certificate, with no password on its disk:
  epdb_auth_tool --kms, or Key server in the GUI's Unlock dialog.
  epdb_auth_tool --add-kms-user=<kek> or Users, Add User, KMS block adds
  one; --remove-user=kms:<kek>, Users, Remove User and a rekey input
  (kms:<kek>=yes keeps it, drop-kms:<kek>=yes drops it) manage it, and
  --list-users and Users, List Users show the KEK, KEK version and
  cluster. The Command Builder writes the --kms commands.
* Break glass: a KMS block is added only to a database opened with its
  password or key file, and is never the only way in; a rekey that keeps
  one refuses drop-password=yes.
* New exit code 8: no key server node could answer (the password or key
  file still opens the database). A key server that refuses exits 2.
  Neither is counted as a failed open by self-destruct.
* The GUI asks the key server on a worker thread: a slow server shows a
  progress window with Cancel, and each node gets the timeout of
  client.conf.
* Upgrade every computer that rekeys a database with a KMS block first:
  2026.108 and 2026.111 --rekey drop it without asking. They list it as
  "Unknown" and keep it when they add or remove an RSA or smart card
  user.
* Bundled fcrypt 2026.112 (KMS key slots), with the DataReel C++
  library 6.4.4 (from 6.4.1): 6.4.4 fixes gxssl.cpp, which did not
  compile on Windows with OpenSSL, and so the KMS client on Windows.
  The DataReel file formats are unchanged.
* Fix (development builds): the RHEL 8 build with the system OpenSSL
  1.1.1k (rhel8) did not compile with the KMS code.
* The GUI's key server errors are in plain words ("No key server could
  be reached. Check the client config (client.conf) and the network."),
  with the error code (the epdb_auth_tool exit code) only at the end.
* Fix: a --rekey that kept RSA key or smart card users did not list them
  in its report (only the kept KMS blocks were listed).
* The drkms key server's default ports are 52073 (unlock) and 52074
  (replication between its nodes); the client.conf examples use 52073.
* The database format is unchanged: 2026.101 and later open 2026.112
  databases, and 2026.104 to 2026.112 open each other's databases with a
  password, key file, RSA key or smart card.

RELEASE 2026.111: FIPS MODE IS OPT-IN
-------------------------------------
* EPDB skips 2026.109 and 2026.110 so its version matches the bundled
  fcrypt 2026.111.
* FIPS mode is opt-in on every platform: it is on only with
  epdb_auth_tool --fips, EPDB_FIPS=1 (also for the GUI) or
  FCRYPT_FIPS=1. A host in FIPS mode no longer turns it on by itself
  (the Windows "System cryptography: Use FIPS compliant algorithms"
  policy, /proc/sys/crypto/fips_enabled on Linux, an OpenSSL
  configuration with fips=yes). The RHEL 8 FIPS build
  (encrypted-password-database-fips, Red Hat's system OpenSSL 1.1.1k)
  is the exception: that library follows the host. See FIPS MODE IS
  OPT-IN below.
* Fix: on a Windows host with the FIPS policy on (common on Windows
  Server 2022 and 2025) the GUI did not start and the command line
  programs stopped with "FIPS mode: the OpenSSL FIPS provider could not
  be loaded". They now start outside FIPS mode, and --version says the
  Windows FIPS policy is on.
* The Windows setup installs the OpenSSL 3.5.9 FIPS provider (fips.dll)
  and openssl.exe, runs the FIPS provider self-test (openssl
  fipsinstall) and writes openssl.cnf next to the programs, so
  epdb_auth_tool --fips --version and EPDB_FIPS=1 work after install
  with no environment variables. The setup never fails because of FIPS:
  a failed self-test is logged, and only --fips or EPDB_FIPS=1 then
  report it with the command to run again. The Windows zips include
  fips.dll and openssl.exe too.
* Bundled fcrypt 2026.111 (the same FIPS opt-in change).
* epdb_auth_tool --version no longer prints "FIPS mode: FIPS mode:".
* --fips and --no-fips work in any position on the command line, in
  epdb_auth_tool and the bundled fcrypt programs. Before, --version was
  handled as soon as it was read, so "epdb_auth_tool --version --fips"
  said FIPS mode off.
* The GUI takes --fips and --no-fips, and the Windows setup adds an
  "Encrypted Password Database (FIPS mode)" Start menu shortcut. Help,
  About shows the FIPS mode and the provider, and the status bar says
  "FIPS mode" when it is on. A folder given on the GUI command line is
  still used as the document folder; options are no longer taken for it.
* The GUI opens a database at start: --open=file.ehd (or a file.ehd
  argument). The Unlock Database dialog asks for the credential; no
  password or PIN is taken from the command line. --help lists the GUI
  options.
* The database format is unchanged: 2026.101 and later open 2026.111
  databases, and 2026.104 to 2026.111 open each other's databases.

RELEASE 2026.108: SSH KEYS, KEY GENERATION, FCRYPT, ANY LINUX
--------------------------------------------------------------
* GUI: a database opened while another database is open shows its own
  column names. The second database's names were read with the first
  database's key, so its grid showed the default names. The details
  pane and the search box field list also show the database's own
  column names, after an open and after a column rename.
* GUI: each open database keeps its own key until an open, import,
  merge, backup, export, print, find or grid load is done. Clicking
  another database window during one of them switched the key, so
  records could be read with, or written encrypted with, the other
  database's key. Grid edits, column renames, sorts and double clicks
  use their own database's key. After a failed open the key goes back
  to the database that was active before it, and closing a database
  wipes the copies of its key.
* GUI: file and folder names can start with ~/, $HOME/ or ${HOME}/, as
  on the command line, in every GUI file operation: open, new database
  folder, key files, RSA and ML-KEM keys, smart card certificates and
  module, import, export, merge, backup, template, the Command Builder
  script file and the document folder (also in the settings file).
  Other environment variables ($NAME, ${NAME}, %NAME% on Windows) are
  expanded too.
* Custom column names. The GUI's New Database dialog has a Custom
  column names section for the names shown for the eight fields (a
  column of an open database is still renamed with a right click on
  its label). The command line tool can now create a database and name
  its columns:
    epdb_auth_tool --password-file=pw.txt --create-db="Team logins" \
      --column-name="notes:Comments" --column-name=7:URL team.ehd
    epdb_auth_tool --password-file=pw.txt --column-name="Comments:Notes" team.ehd
    epdb_auth_tool --password-file=pw.txt --list-columns team.ehd
    epdb_auth_tool --password-file=pw.txt --list-columns --json team.ehd
  --create-db makes a v2 database unlocked with --password or --key
  (add RSA and smart card users with --add-rsa-key or
  --add-smartcard-cert, in the same command or later). --column-name
  takes the field number 1 to 8, the field name (title, username,
  password, previous-password, security-questions, account-information,
  website-link, notes) or the current column name. --default-column-names
  restores the default names. The fields keep their meaning (the
  password columns stay masked), and --get-field, record input and
  import still accept the standard field names as well as the custom
  ones.
* GUI: when the databases are locked after the auto-lock time
  (Preferences, Security) or with File, Lock, a small window over the
  empty main window says so ("Locked after 15 minutes with no
  activity, open the database again.") with an Open Database button.
* GUI: File, Merge Database works with format v2 databases (it said
  "Merge does not support database format v2 yet"). The Unlock dialog
  asks for the other database and its own password, key file, RSA key
  or smart card, the records are read with that database's key (a v2
  database is integrity checked first) and written with the open
  database's key. Any mix of v1 and v2 databases and passwords works.
  The other database is only read, and the merge is one undo step.
* SSH keys and new keys without other tools (most useful on Windows).
  Public RSA keys are also read in the OpenSSH format (id_rsa.pub,
  "ssh-rsa AAAA...") and the SSH2 format that PuTTYgen saves, wherever a
  public key is used: the New Database and Add User dialogs,
  epdb_auth_tool --add-rsa-key and the --rekey input. Ed25519 and ECDSA
  SSH keys get a clear message (RSA keys only). An RSA private key in
  the OpenSSH format (BEGIN OPENSSH PRIVATE KEY, what ssh-keygen writes
  by default) opens the database as it is, with or without a
  passphrase (bcrypt key derivation and AES, as OpenSSH; the file is not
  changed). A PuTTY .ppk gets the PuTTYgen menu that exports it
  (Conversions, Export OpenSSH key).
  GUI: Tools, Generate RSA Key Pair writes a private key (PKCS#8 PEM,
  AES-256 with the passphrase, only you can read it) and its public key
  (name.pub.pem), 2048, 3072 (default) or 4096 bits and at least the
  crypto policy's minimum; the passphrase is required. Tools, Generate
  Key File writes 128 random bytes for a database that opens with a key
  file. A key file has no password or passphrase, by design: its bytes
  are used where a typed master password would go (PBKDF2), 1,024
  random bits cannot be guessed, and key files are for scripts and
  services where nobody types a passphrase. Anyone with a copy opens
  the database, so keep it owner-only on an encrypted volume or a
  separate device, with a backup. For a file plus something only you
  know, use an RSA key (passphrase) or a smart card (PIN). These are the preferred ways to make
  RSA keys and key files; SSH RSA keys also work when their private key
  has a passphrase. Help pages: Generating Keys (keys.php) and
  Protecting Keys (protect_keys.php: Windows, Linux, systemd
  credentials, and cloud secret stores and KMS: AWS, Azure, Google
  Cloud, HashiCorp Vault). Both start in the
  keys folder of the user folder and never overwrite a file.
    epdb_auth_tool --rsa-key-passphrase-file=kp.txt --generate-rsa-key=alice.pem
    epdb_auth_tool --generate-rsa-key=alice.pem --rsa-key-bits=4096
    epdb_auth_tool --generate-key-file=master.key
* Any Linux, and RPMs. The Linux package
  (encrypted_password_database_<v>_linux_x86_64_binaries.tar.gz, was
  rhel_8_9_10_binaries) installs on any x86_64 Linux with glibc 2.28 or
  later: linux_install.sh (rh_install.sh runs it) picks the RHEL 10, 9
  or 8 build on RHEL and its rebuilds, and the generic build (the RHEL 8
  build with OpenSSL 3.5 built in) on Debian, Ubuntu, SUSE, Fedora and
  others, with the right dnf, apt, zypper or pacman hints for missing
  libraries and OpenSC. New RPMs for RHEL 8, 9 and 10 install for all
  users in /usr/bin (encrypted-password-database, and
  encrypted-password-database-fips for RHEL 8 hosts in FIPS mode), made
  with gui/linux/rpm/make_rpms.sh. The default smart card module is
  found in the OpenSC folders of each distribution.
* fcrypt in the EPDB packages: fcrypt, fdecrypt and fmigrate (file
  encryption, the fcrypt 2026.110 release that EPDB bundles) are
  installed next to epdb_auth_tool by the Windows setup and zips and by
  rh_install.sh, so one install gives password storage, key generation
  and file encryption with no OpenSSL command line tools. The keys made
  with Tools, Generate RSA Key Pair or --generate-rsa-key and the key
  files made with Generate Key File or --generate-key-file work with
  fcrypt as they are:
    fcrypt --key=master.key notes.txt
    fcrypt --key=master.key --add-rsa-key=alice.pem.pub.pem --rsa-key-username=alice notes.enc
    fdecrypt --rsa-key=alice.pem --rsa-key-username=alice notes.enc
  The fcrypt README is docs/fcrypt_README.txt.
* Help installed with the program. Help > Help Contents (F1) opens the
  help pages of this release from the program's own folder in the web
  browser, with no network: air-gapped and classified networks, CAC
  sites and hosts behind a proxy get the help, and it always matches
  the installed release. Help > Online Help still opens the latest
  pages on the web site, and About moved to the end of the Help menu
  (F1 opened About before). Installed to
  ${HOME}/.encrypted_password_database/help on Linux (rh_install.sh) and
  to the program folder's docs\help on Windows (the setup also adds a
  Help shortcut to the Start Menu). Without the help files the program
  offers the online help.
* Upgrading from 2026.101 to 2026.107: no database format change.
  Databases made or renamed by 2026.108 open in 2026.101 and later, and
  older releases show the custom column names (they are the same names
  a right click on a column label sets). Until every GUI copy is
  2026.108, keep one database open at a time during an import, merge,
  backup, export, print or find in older releases.
* Bundled fcrypt 2026.110 (unchanged since 2026.107).
* Documentation: the help pages (New Database, column names, Open and
  the auto-lock, Users, the command line tool, Import/Export and merge,
  key generation and SSH keys, fcrypt, install on any Linux and the
  RPMs), the security design white paper (keys made by EPDB, SSH keys),
  the AI-assisted guide (AGENTS.md) and the install links (they named
  the 2026.104 files).
* GUI (Windows): New Database works more than once (the dialog kept
  from the first time did not show again), and the Changing column name
  dialog closes after OK. The database tabs sent each grid event back to
  the database window, so the handlers ran twice (also cell edits and
  the double clicks that open the Add and Change dialogs).

RELEASE 2026.107: QUANTUM-RESISTANT USERS, FIPS MODE, OPENSSL 3.5
-----------------------------------------------------------------
* AI-assisted guide files: AGENTS.md (install, build, upgrade to the
  current release, scripts and services, forks, troubleshooting and the
  support summary), with CLAUDE.md and GEMINI.md that import it. Human in
  the loop, never autonomous, and the agent never sees a password, key,
  PIN or record value. Before any AI assistance: written management
  approval under your AI usage policy and approved enterprise AI models
  only. Also at
  https://datareel.com/encrypted_password_database/ai_assisted_guide.php
* GUI: the backup error message says "existing file".
* Documentation in the source and the release packages: the security
  design white paper (docs/security_design.html, with block diagrams)
  and the AI-assisted guide files, the same text as the web site.
* Quantum-resistant users (required for this release). An RSA key or
  smart card user can also be given an ML-KEM-1024 key (NIST FIPS 203,
  from OpenSSL 3.5): the user's key block then wraps the master key so
  that BOTH the RSA key or card AND the ML-KEM key are needed to open the
  database, and a future quantum computer that breaks RSA cannot recover
  the master key from a copy of the file ("harvest now, decrypt later").
  The master key is wrapped with AES-256 Key Wrap under
  KEK = KBKDF-HMAC-SHA384(ss || r, "EPDB hybrid key block", database ID
  || type || user || SHA-384(ct_rsa || ct_kem)), where ss comes from
  ML-KEM-1024 encapsulation and r (32 random bytes) is RSA-OAEP SHA-256
  encrypted to the user's RSA key or card cert; the block also carries an
  HMAC-SHA256. AES-256 fields, the MACs and the password and key file
  paths were already quantum-resistant.
  - epdb_auth_tool --generate-pq-key=file makes a user's ML-KEM-1024 key:
    file (PKCS#8 PEM encrypted with a passphrase, mode 600) and
    file.pub.pem. They are the same key files as fcrypt 2026.110 and
    later, so one key serves both programs.
  - --add-rsa-key=pub.pem or --add-smartcard-cert(-file) with
    --add-pq-public-key=user_pq.pub.pem adds a quantum-resistant user
    ("RSA key + ML-KEM-1024" or "Smart Card + ML-KEM-1024").
  - Open as that user with --rsa-key or --smartcard plus
    --pq-key=file and --pq-key-passphrase-file, --pq-key-passphrase-fd
    or the prompt. The ML-KEM key is loaded before the smart card is
    used, so a missing or wrong ML-KEM key never costs a PIN try, and it
    is not counted as a failed open.
  - --rekey input "rsa:user=pub.pem,pq=user_pq.pub.pem" and
    "smartcard:user=cert.pem,pq=user_pq.pub.pem" keep or make
    quantum-resistant users. A quantum-resistant user must be given its
    pq= in a rekey: it is never silently made RSA-only or card-only.
  - --require-pq refuses to add, or keep in a rekey, a user without an
    ML-KEM key.
  - --list-users, --db-info (--json: quantum_resistant_users) and the
    GUI's user list show the users' kind.
  - GUI: Users > Add User takes the user's ML-KEM public key; the Unlock
    dialog's private key and smart card pages take the ML-KEM key file
    and passphrase (the file name is remembered per database).
  - Older releases: 2026.106 and older still open these databases with
    the password, the key file or a plain RSA or smart card user, show
    the quantum-resistant users as Unknown and cannot open as them. A
    user they add keeps the quantum-resistant users. Their --rekey,
    however, does not know these users and leaves them out: rekey only
    with 2026.107 or later (the rekey backup copy keeps the old users).
  - New tests: console/linux/run_pq_tests.sh [old_build_dir]
    (SC_MODULE, SC_PIN, SC_CERT for a SoftHSM2 smart card user).
* Bundled fcrypt 2026.110: the ML-KEM-1024 key files, FIPS mode and the
  OpenSSL builds below.
* FIPS 140-3 mode, as fcrypt: epdb_auth_tool --fips, --no-fips,
  EPDB_FIPS=1 (also for the GUI; EPDB_FIPS=0 turns it off). Since
  12/18/2026 FIPS mode is opt-in, see FIPS MODE IS OPT-IN below. In FIPS mode every crypto operation uses only the OpenSSL
  FIPS provider (RHEL 9 and 10: the Red Hat FIPS provider) or, in the
  RHEL 8 system OpenSSL build, Red Hat's FIPS-validated OpenSSL 1.1.1k.
  Passwords, key files and RSA and smart card users work in FIPS mode. A
  quantum-resistant user needs a FIPS provider with ML-KEM: the Red Hat
  FIPS providers have none, so in FIPS mode such a user gets a clear
  error and the database still opens with the password, key file or a
  plain RSA or smart card user. In FIPS mode a v1 database (made before
  2026.101) is refused, as fcrypt refuses its old formats: its key
  derivation is not FIPS approved; upgrade it once outside FIPS mode with
  epdb_auth_tool --no-fips --upgrade-db db.ehd. An RSA or smart card
  user added before 2026.101 (PKCS#1 v1.5 padding) is refused in FIPS
  mode with a clear message (the RHEL 9 and 10 FIPS providers do not
  allow it): rekey the database once to rewrap such users with OAEP.
  --version shows the
  OpenSSL library, the build and FIPS mode.
* The RHEL crypto policy (/etc/crypto-policies/state/current) is read by
  EPDB itself, as fcrypt, also in the RHEL 8 build with OpenSSL 3.5 built
  in, which does not read it: with FUTURE, new RSA and smart card access
  (adding users, quantum-resistant users and rekey rewraps) needs an RSA
  key of at least 3072 bits; users that already have access keep
  opening the database. DEFAULT, FIPS and LEGACY keep the 2048-bit
  minimum. --version shows the policy.
* OpenSSL 3.5 LTS on every platform, with one exception for FIPS mode:
  - RHEL 9 and 10: the system OpenSSL 3.5.
  - Windows: OpenSSL 3.5.x LTS built in.
  - RHEL 8 has two builds, and rh_install.sh picks one by the host's FIPS
    mode (EPDB_BUILD=rhel8 or EPDB_BUILD=rhel8_openssl35 chooses):
    rhel8 uses RHEL 8's system OpenSSL 1.1.1k, FIPS validated by Red Hat,
    for hosts in FIPS mode (no quantum-resistant users);
    rhel8_openssl35 has OpenSSL 3.5.9 LTS built in statically (no shared
    libssl or libcrypto), with quantum-resistant users, for hosts not in
    FIPS mode. The RHEL 8 openssl3 packages come from EPEL, not Red Hat,
    and are not used. Build them with make -f makefile_rhel8 and
    make -f makefile_rhel8_openssl35 OPENSSL35_PREFIX=<prefix> (OpenSSL
    from fcrypt/console/linux/build_openssl35.sh, pinned sha256).
  - The RHEL 8 GUI is built with a wxWidgets 3.3.4 without libcurl
    (--disable-webrequest), so it never loads a second OpenSSL.

RELEASE 2026.106: DATAREEL 6.4.1
--------------------------------
* Built with fcrypt 2026.109 (fcrypt main e6db852) and the bundled
  DataReel 6.4.1 (tag 6.4.1, 4017a018: the 6.4 release plus
  FD_CLOEXEC on gxSocket sockets and the thread fixes: running state
  set before a thread starts, monotonic timed waits, sleeps without a
  locked mutex). The crash-safe saves of release 2026.105 (write-ahead
  journal, writer lock, journal trust check) now run on the DataReel
  6.4.1 library. The DataReel 6.x file formats are the same as 6.3:
  databases made by 2026.105 and by this release open with either.
* epdb_auth_tool takes the writer lock before it opens a database it
  will change. 2026.105 took it after the integrity check, so a record
  change while the GUI was saving could fail with "the database MAC
  does not match" or "the index file does not match the data file"
  instead of "open in another program" (exit 4). Nothing was written
  in that case. In 300 tries during nonstop saves, 2026.105 gave the
  wrong error 184 times and this release 0 times.
* Windows installers for 64-bit and, new, 32-bit Windows
  (encrypted_password_database_2026_106_windows_setup.exe and
  ..._windows_32bit_setup.exe). The 32-bit setup installs in Program
  Files (x86) and uses the same user data folder.
* Windows: epdb_auth_tool reads record and field names from the wide
  command line in UTF-8 and writes UTF-8 console output.
* Tests (11/17/2026, RHEL 10.2, gcc 14.4.1), the 2026.105 build (main
  2624452) and this build side by side, each with the other as the
  "old" build: run_cli_tests 162 passed with the same 4 by-design
  old-build checks failing on both (they expect an old build without
  format v2); run_journal_tests with 60 kill -9 rounds, the writer
  lock and the cross-build opens: 25 of 25 on both (the writer lock
  check now runs 50 times during nonstop saves);
  run_smartcard_tests on a SoftHSM2 token: 52 passed on both (the
  "cert ID on two cards" check needs a second token with the same
  cert ID and fails on both with a one-token setup). The console tool
  and the GUI build with no new warnings.

RELEASE 2026.105: CRASH-SAFE SAVES
----------------------------------
* Every save is all or nothing, also after a crash, kill or power
  loss: a record add, change or delete (GUI, epdb_auth_tool, undo and
  redo), a whole import or merge, settings, the access log, users and
  the self-destruct settings. Each save is written through a
  write-ahead journal file, <name>.ehd.jnl, that exists while the
  database is open for writing: the changes go to the journal and are
  synced, then to the .ehd and .ehx files, which are synced, then the
  journal is emptied. Closing the database removes it. If a crash
  stops a save, the next open of the database finishes it. See
  include/epdb_journal.h.
* The v2 database MAC is now updated in each save. It used to be
  updated when the database was closed, so a crash while the database
  was open gave an integrity warning on the next open.
* The rekey, remove user, upgrade and epdb_auth_tool record changes,
  which write temporary files and rename them over the database, sync
  both temporary files first and write a marker file
  (<name>.<change>.ehd.swap) while the files are renamed. A crash
  between the two renames is finished on the next open (it used to
  leave a new index with the old data file).
* The journal file holds the same encrypted records and keys as the
  database files. It is created owner-only (mode 600 on Linux, only
  the current user on Windows). An interrupted save is only finished
  from a journal no other user could have written: on Linux the journal
  and its directory must not be writable by the group or others, and on
  every system the journal may only name this database's .ehd and .ehx
  files. Otherwise the database opens read-only with a warning. Keep
  databases in a directory only you can write (the default
  ~/.encrypted_password_database/docs is). A read-only open never creates it. A
  database with an unfinished save that cannot be written opens
  read-only with a warning.
* A save takes about 4 ms on an SSD (the journal and file syncs and
  the MAC, measured with run_journal_tests.sh; it was 0.2 ms with no
  sync at all), more on a busy disk. One change in the GUI is one save.
* The database format is unchanged: older releases open databases
  saved by this version, and this version opens older databases
  without changing them.
* Only one program can have a database open for writing. The GUI or
  epdb_auth_tool takes a lock when it opens it for writing: on the .ehd
  file on Linux, on the <name>.ehd.lock file on Windows (released when
  it closes it, or by the system if it stops);
  another program that tries gets "The database ... is open in another
  program": the GUI then opens it read-only, epdb_auth_tool changes
  (records, users, rekey, upgrade, index rebuild) stop. Reading the
  database is not blocked. Releases before this one do not check the
  lock.
* Built with fcrypt 2026.108 and the bundled DataReel 6.3, which adds
  the journal (datareel branch 6.3-oodb-backport).
* Tests: console/linux/run_journal_tests.sh (kill -9 at random moments
  during saves and during epdb_auth_tool record changes, journal file
  mode, read-only databases, old builds, save time).

RELEASE 2026.104: NEW GUI, UTF-8 TEXT, PRINTING
-----------------------------------------------
* A new GUI built with wxWidgets 3.3.4 (static) on RHEL 8, 9 and 10
  and Windows: new main window with tabs (also on Windows) and a
  details pane, an Unlock Database dialog with a smart card picker that
  lists the cards with no PIN, a two-column record form with
  multi-line Security questions, Account information and Notes, a
  Command Builder for automation, SVG icons and high DPI support, and
  windows and dialogs that stay on smaller screens. See THE GUI below.
* Text is UTF-8 everywhere. GUI text is now UTF-8 on Windows too
  (Windows 10 version 1903 or later is needed), the same as Linux and
  epdb_auth_tool. Windows 2026.103 and older show non-ASCII values that
  are new or edited with this version as the wrong characters. Text
  written in the ANSI code page by an older Windows version is still
  shown and is saved as UTF-8 when the record is changed.
* String order: the compares the database index uses now give the same
  order on Linux and Windows (fcrypt 2026.107). Databases with
  non-ASCII titles that were last written on Windows by 2026.103 or
  older should have their index rebuilt once: the GUI offers it when
  the database is opened, or run epdb_auth_tool --rebuild-index. See
  REBUILD THE INDEX OF DATABASES LAST WRITTEN ON WINDOWS below.
* Printing: a new Print dialog with a card layout (the default) or a
  table, all records, the search results or the selected rows, the
  passwords left out unless ticked, the paper, orientation, margins,
  header and page numbers, kept for each database.
* CSV export and import keep line breaks in quoted fields (RFC 4180).
* Several databases can be open at once, each in its own tab, on
  Windows and Linux.
* epdb_auth_tool --rebuild-index, and "Index order" in --db-info.
* Bundled fcrypt 2026.107: fcrypt --smartcard-list and --smartcard-match
  list the cards, cert IDs and PIN status with no login and no PIN.
* The database format does not change. Planned for the next release
  (DBv3): the smart card certificate fingerprint and longer multi-line
  fields.

RELEASE 2026.103: KEY MANAGEMENT, RECORDS, LOGS AND AUTOMATION
-------------------------------------------------------------
* --remove-user=name removes an RSA key or smart card user (GUI: Users
  > Remove Users). The command line rewrites the database atomically:
  a copy is changed, re-sealed and checked, then renamed over the
  original, and a backup copy is kept (none with self-destruct on).
  The last RSA or smart card user is only removed after opening with
  the password or key file, since a database made with RSA keys or
  smart cards only has a random password nobody knows. Removing a user
  does not revoke a key the user already recovered: run --rekey after.
* --rekey gives the database a new master key: a new salt and database
  ID, every field encrypted again, every kept RSA and smart card user
  rewrapped with their public key (no card login). Nothing is dropped
  silently: a user or password without a choice in the rekey input
  stops the rekey with a list of what is missing. The new database
  must open and hold the same records before it replaces the original.
  See REKEY below.
* --add-record, --update-record and --delete-record. The record name
  may be given on the command line, the field values are read from
  stdin, --record-fd or --record-file as name=value lines or JSON, never
  from argv. See RECORDS FROM THE COMMAND LINE below.
* Access logs: a per-user log (--access-log, GUI Security > Access Log,
  off by default) and an encrypted in-file log of the last 160 entries
  (--access-log-in-file=on, GUI Security > In-File Access Log), both
  tamper evident, --show-access-log and --verify-access-log. See ACCESS
  LOG below.
* --check-version reports v1 or v2 for each database without a
  credential or smart card and exits 5 if any is v1. Opening a v1
  database warns on stderr (GUI: a dialog once per file per session)
  and names the upgrade command.
* Optional self-destruct after too many failed opens (off by default),
  see SELF-DESTRUCT below.
* GUI undo and redo of record changes: Edit > Undo (Ctrl+Z) and Redo
  (Ctrl+Y or Ctrl+Shift+Z) for adds, changes, deletes, cut and paste,
  grid edits, import and merge (each one step), up to 100 steps, in
  memory only, wiped when the database closes (lock, auto-lock, close,
  exit). Each undo is saved at once and logged as an undo. Key
  management (add or remove users, upgrade, self-destruct settings)
  cannot be undone and asks before it clears the history. Clear
  Clipboard moved from Ctrl+Z to Ctrl+L.
* Command line versions of GUI features: --show-record, --get-field,
  --db-info, --export (GUI CSV format or JSON), --import (JSON or CSV,
  all or nothing), --merge-from, --change-password and
  --generate-password, plus the automation options, see AUTOMATION AND
  PRODUCTION USE below.
* The record, undo, log, rekey and self-destruct logic is in
  src/epdb_core.cpp, src/db_auth.cpp and fcrypt's fckeymgmt.cpp, which
  the GUI and epdb_auth_tool share; the GUI only wires menus and
  dialogs to it.
* GUI fixes: Remove Users re-seals a v2 database (the database
  integrity check failed after it), and new config files get their
  numeric settings (they were written as spaces).
* epdb_auth_tool writes requested output (--get-field, --export,
  --show-record) in binary mode on Windows, so the bytes are the same
  as on Linux.
* Built with fcrypt 2026.106 and DataReel 6.1. The database format is
  unchanged: the new settings use bytes 2026.102 and older never read
  (see db_auth.h) and 2026.102 opens databases written by this release.

REBUILD THE INDEX OF DATABASES LAST WRITTEN ON WINDOWS
------------------------------------------------------
Databases with titles that have characters beyond ASCII (accents,
umlauts, other alphabets) and that were last written by the Windows
version 2026.103 or older should have their index rebuilt once. The
older Windows programs ordered those titles differently, so the index
file (.ehx) can miss records when they are searched for by title: edit,
delete, find and epdb_auth_tool --get-field or --show-record do not find
them, although they are listed. The records themselves are not damaged.
* The GUI checks the index when a database is opened and offers to
  rebuild it (Rebuild the index / Not now). File > Rebuild Database
  does the same at any time.
* From the command line: epdb_auth_tool --rebuild-index db.ehd. The
  --db-info output has a line "Index order: OK" or "needs rebuild".
The rebuild makes the index again from the records, which are not
changed, and keeps the old index as db.ehx.backup-YYYYmmdd-HHMMSS. A
database with self-destruct on, or files that cannot be written, gets a
message only. Databases written only on Linux, or with ASCII titles
only, do not need it.

THE GUI (RELEASE 2026.104)
--------------------------
The GUI was redesigned. Every earlier menu item and accelerator is kept.
* Main window: menus File, Edit, Records (was Database), View, Users,
  Security, Tools and Help. The toolbar has New, Open, Lock, Add, Edit,
  Delete, Copy user, Copy password, Open link and Print. Each open
  database is a tab with a search box above the records (all fields but
  the passwords, or one field) and a record details pane right of the
  grid with copy buttons, password show and hide, and an open button for
  the website link. Copied values are cleared from the clipboard after
  the time set in Preferences (30 seconds by default). The status bar
  shows how the database was unlocked (for example "Unlocked with smart
  card CAC (slot 1)"), the number of records, the format and the
  auto-lock countdown. The tabs are the same on Windows and Linux; on
  Windows the Window menu also lists them, and Ctrl+Tab or Ctrl+F6 go
  to the next tab (Shift for the one before). The title bar names the
  database in front ("Encrypted Password Database - name.ehd").
* Unlock Database (File > Open, Ctrl+O): the database file (with the
  recent files) and one unlock method, Password, Key file, Private key
  or Smart card. Only that method's fields are shown, so methods cannot
  be mixed. The method and names used the last time are remembered for
  each file in recent_files.txt next to the config file (no password,
  key, PIN or passphrase is kept).
* Smart cards: the Unlock, Create Database and Add User dialogs list the
  cards in the readers (reader slot, cert ID, key type and size and the
  PIN status: Ready, Few tries left, One PIN try left, PIN locked, No
  user in this database) without a PIN or a card login, and find a card
  that is inserted while the dialog is open. A card is chosen for you
  only when one card can open the database: the card and cert ID used
  the last time, or the only RSA key whose size matches a smart card
  user of the database. With two cards that could match, nothing is
  chosen and you pick the card. Locked cards and EC keys are shown but
  cannot be chosen. The PIN safeguards are unchanged: the PIN is sent at
  most once, never empty or cut short, not at all after a failed card
  login until the program is restarted, and when the card is low on
  tries or has one try left a warning comes first with Cancel as the
  default (the PIN is not sent unless you choose Send the PIN).
  Planned for the next release (DBv3), two database format changes:
  - each smart card user gets the SHA-256 of its certificate's public
    key (SPKI), so the exact card is picked with no PIN (today the card
    is matched as above);
  - longer multi-line record fields (today 255 bytes each, at least a
    longer Notes field), carried through CSV import and export,
    printing and epdb_auth_tool.
  This release does not change the database format.
* Create Database: name and folder (the full path is shown), and the
  ways it can be unlocked: master password (with a strength meter and
  Generate), or a key file, RSA public keys and smart cards (no PIN is
  needed to add a card).
* Records: Add, Edit and Display share one two-column form. Security
  questions, Account information and Notes are multi-line. Every field
  holds up to 255 bytes (newlines count), shown by a counter. Editing a
  password moves the old one to Previous password. CSV export keeps a
  line break in a field inside a quoted field (RFC 4180, as Excel and
  LibreOffice read it) and the CSV import reads it back; older CSV files
  import as before.
* Text: the GUI text is now UTF-8 on Windows too, the same as Linux and
  epdb_auth_tool (the Windows program uses the UTF-8 code page, which
  needs Windows 10 version 1903 or later). Text written in the ANSI code
  page by an older Windows version is still shown and is saved as UTF-8
  when the record is changed. Windows 2026.103 and older show non-ASCII
  values that are new or edited with this version as the wrong
  characters.
* File > Print: one dialog for the layout, the records and the page:
  - Cards (the default): one block per record, the title in bold and
    every chosen field in full, wrapped, with its line breaks. A record
    that does not fit goes to the next page, one taller than a page goes
    on with "(continued)".
  - Table: one row per record, the columns fitted to the page width by
    their content, cells wrapped (long links are broken anywhere), the
    header row on every page and every other row shaded.
  - Records: all, the search results or the selected rows.
  - Fields: Password and Previous password are off until ticked, with a
    warning that they are then printed in clear text.
  - Paper (Letter, Legal, A4, A3, Tabloid), orientation, all four
    margins (Normal, Narrow, Wide or custom), the database name, print
    date, record count, search and a "passwords not printed" note at the
    top and "Page n of N" at the bottom.
  The settings are kept for each database (print_settings.txt next to
  the configuration file); a database printed with 2026.103 starts with
  its old page settings, the passwords off. Preview shows the same pages
  that Print from the preview prints. File > Page Setup opens the same
  dialog, File > Printer Setup the system printer dialog.
* Users > Add User (RSA public key, the smart card in the reader or an
  exported cert file) and Remove User (pick the user from a list).
* Edit > Preferences: File Locations, Security (encryption strength,
  clipboard clear time, auto-lock minutes, access log) and Appearance.
* Tools > Command Builder: shows the epdb_auth_tool command for an
  operation (records, export and import, merge, users, rekey, password
  change and generation, version check, access logs) for bash,
  PowerShell and cmd.exe as you fill in the options, with Copy, Save as
  Script and Test with --dry-run. It never puts a password, PIN or
  passphrase on the command line: they are read with the -file= or
  -fd= options from a file only you can read or a pipe (for example
  from AWS Secrets Manager), and record values from --record-file or
  stdin. Also on the details pane: Copy as command.
* Keyboard: Ctrl+N new, Ctrl+O open, Ctrl+Shift+L lock, Ctrl+F search,
  Ctrl+Z undo, Ctrl+Y or Ctrl+Shift+Z redo, Ctrl+C/X/V copy, cut and
  paste a cell, Ctrl+L clear the clipboard, Ctrl+Shift+U and
  Ctrl+Shift+C copy the username and password, Ctrl+Shift+O open the
  link, Alt+F find, Alt+A add, Alt+C edit, Alt+D delete, Ctrl+P print,
  F1 about. The window X and Esc cancel a dialog, they never save.
* High DPI: the icons are SVGs drawn at the screen scale, every dialog
  uses sizers and the system font, window and column sizes are kept in
  DIPs, and the Windows program is per-monitor DPI aware.
* Small screens: the main window is kept on the screen, at startup and
  when the display changes (for example an RDP session moved to the VM
  console), and is maximized when its saved size is larger than the
  screen. A dialog larger than the screen scrolls, with its buttons
  visible, and the Command Builder puts the command below the options
  on a narrow screen.
* Built with wxWidgets 3.3.4 (static) on RHEL 8, 9 and 10 and Windows.

BEHAVIOR CHANGES IN RELEASE 2026.103
------------------------------------
* epdb_auth_tool exit codes: 2 when the credential does not open the
  database and 3 when the database, record or user is not found, where
  2026.102 exited 1 for every error. Scripts that test for exit code 1
  should test for non-zero. All codes are listed under AUTOMATION AND
  PRODUCTION USE.

RECORDS FROM THE COMMAND LINE
-----------------------------
Field values are read from stdin, --record-fd=n or --record-file=file
(a file only you can read), never from the command line:

$ printf 'username=alice\npassword=S3cret\nnotes=line 1\\nline 2\n' | ./epdb_auth_tool --password-file=pw --add-record="My Bank" db.ehd
$ printf 'password=N3w\n' | ./epdb_auth_tool --password-file=pw --update-record="My Bank" db.ehd
$ ./epdb_auth_tool --password-file=pw --delete-record="My Bank" --yes db.ehd

name=value format: one field per line. Field names are title, username,
password, previous-password, security-questions, account-information,
website-link and notes (also field1 to field8, or the database's own
column name; case, spaces and _ do not matter). In values \n is a
newline, \t a tab and \\ a backslash. Blank lines and lines starting
with # are skipped. An update changes only the fields given, an empty
value clears a field and title= renames the record. A delete asks at a
terminal unless --yes is given. Each works with every way of opening
the database (password, key file, RSA key, smart card).

JSON format (also the --json output, so an export imports back exactly):

  {"title": "My Bank", "username": "alice", "password": "S3cret",
   "previous-password": "", "security-questions": "",
   "account-information": "", "website-link": "", "notes": ""}

Every key is optional except title; values are strings. --add-record
and --update-record take one object, --import takes an object or an
array and applies it as one atomic change (all or nothing, --dry-run
to check it). JSON is detected by a leading { or [, or with
--input-format=json; --import also reads the GUI's CSV format. Unknown
keys, duplicate keys, values that are not strings and input over 1 MB
are refused with the position of the problem, and nothing is changed.
JSON is parsed with cJSON 1.7.18 (fcrypt/3plibs/cjson, MIT license).

REKEY
-----
--rekey reads name=value lines from stdin, --rekey-fd or --rekey-file:

  password=<current password>     Keep the database password (implied when
                                  opening with --password-file/-fd or --key)
  new-password=<password>         Give the database a new password
  drop-password=yes               Random secret nobody knows: only the RSA
                                  key and smart card users can open it
  rsa:<user>=<public key file>    Keep and rewrap an RSA user
  smartcard:<user>=<cert file>    Keep and rewrap a smart card user (PEM or DER)
  smartcard:<user>=card           Read the cert from the card in the reader, no PIN
  drop-rsa:<user>=yes             Remove an RSA user
  drop-smartcard:<user>=yes       Remove a smart card user

--rekey-new-password-file=file or --rekey-new-password-fd=n makes a
random new database password (64 hex digits) and writes it there first;
it is never printed. --change-password is a rekey with a new password
from --new-password-fd or --new-password-file (it needs rsa: and
smartcard: lines for the database's RSA and smart card users, since
their key blocks are rewrapped).

The database password derives the master key (PBKDF2 with the
database's salt), there is no separate password slot. Keeping the
password still gives a new master key because the salt is new, which
revokes users who only recovered the old master key. Someone who knows
the password can still open the database: use new-password to revoke
them too. A rekey that would leave nothing to open the database is
refused, and the original files are kept as a backup
(name.rekey-backup-YYYYMMDD-HHMMSS.ehd/.ehx) that opens with the old
credentials.

ACCESS LOG
----------
Per-user log, off by default: epdb_auth_tool --access-log[=file] or the
GUI's Security > Access Log (AccessLog = 1 and AccessLogFile in the
config file, .cfg on Linux, .ini on Windows). The default file is
~/.encrypted_password_database/logs/access.log
(%USERPROFILE%\.encrypted_password_database\logs\access.log on
Windows), directory mode 700, file mode 600. One file is shared by
every database: each entry has the database path and ID. Format, one
line per entry, tab separated:

  FCLOG1 time= user= host= pid= tool= file= id= auth= slot= action=
  record= result= detail= mac=

time is UTC; auth is password, key-file, rsa-key or smartcard; action
is open, add-record, update-record, delete-record, add-user,
remove-user, rekey, upgrade, undo, redo, import, merge, export,
show-record, get-field, settings, access-log-on, access-log-off or
self-destruct; record is the record name; result is ok or fail. No
password, PIN or record value is ever logged. mac is an HMAC-SHA256
chain per database keyed from the master key (fcrypt include/
fckeymgmt.h), so --verify-access-log finds changed, removed, reordered
or inserted entries; entries of failed opens are covered by the next
tagged entry; removing whole entries from the end cannot be detected.
After a rekey the entries are checked with the old key and tagged again
with the new one. If the log cannot be written the program warns once
and goes on.

In-file log: --access-log-in-file=on|off (GUI Security > In-File Access
Log) keeps the last 160 entries in the database file, encrypted and
authenticated with keys derived from the master key: time, action,
auth method, result and a keyed hash of the user name, no host or name
in the clear. When it is on and the database cannot be written
(read-only), the entry goes to the per-user log instead, marked "in-file
log unavailable (read-only)". An open never fails because of logging.
After a rekey the entries are re-encrypted under the new key.
--show-access-log lists both logs, --verify-access-log checks both.

SELF-DESTRUCT
-------------
--self-destruct=on --self-destruct-attempts=n (1 to 99, default 5), or
the GUI's Security > Self-Destruct Settings. Off by default, per
database, v2 only. Each failed open (wrong password, key file, RSA key
or passphrase, a wrong smart card PIN, a card key that does not match)
is counted in the database file before the error is shown: "N of M
attempts used, the records will be destroyed after M", with a stronger
warning when one attempt is left. A good open resets the count. A PIN
that is not sent (the PIN safeguards) is not counted, and the PIN is
never retried. At the limit the key blocks, the salt and keys of the v2
header, the config and every record in both files are overwritten with
random data, the file is kept and marked destroyed, and --check-version
and every open report it (exit code 6).

With self-destruct on, a database that cannot be written (read-only
file or media) is refused before any credential is tried, so a
read-only copy cannot be used to skip the counter (copy it to writable
storage), and --remove-user and --rekey keep no backup copy.

Self-destruct only stops guesses made through epdb_auth_tool and the
GUI. Anyone with a copy of the file can attack it offline, or reset the
counter by editing the file (the counter cannot be protected without
the key). A destroyed database cannot be recovered except from your own
backups.

KMS BLOCKS (DRKMS KEY SERVER)
-----------------------------
Since 2026.112 (12/27/2026). A KMS block lets a
server open a v2 database with no password on its disk: the drkms key
server (the DataReel key server) unwraps the database master key for a
client certificate its policy allows. The block is static auth block
type 5, named kms:<kek>, and holds a drkms wrapped blob ("DRKW", at most
1024 bytes) of the master key under the key server's KEK <kek>. The key
server never sees the database or its records.

  epdb_auth_tool --password-file=pw --add-kms-user=prod/app db.ehd
  epdb_auth_tool --kms --non-interactive --get-field="My Bank:password" db.ehd
  epdb_auth_tool --kms=prod/app ...      only the block kms:prod/app
  epdb_auth_tool --list-users db.ehd     KEK, KEK version and cluster ID,
                                         read from the block, no server call
  epdb_auth_tool --password-file=pw --remove-user=kms:prod/app db.ehd
  rekey input: kms:prod/app=yes or drop-kms:prod/app=yes

--add-kms-user --dry-run asks the key server to wrap the key and writes
nothing; --remove-user and --rekey take --dry-run as before. --db-info
counts the KMS blocks, and --list-users --json and --db-info --json
list them ("kms_slots" and "kms").

Every blob is bound to its database and block by the context

  epdb/2026103 db=<database ID, 32 hex digits> slot=kms:<kek>

which epdb_auth_tool checks against the database before it asks a
server, so a block copied into another database is refused without a
server call, and a key server policy can allow EPDB contexts only
(context epdb/2026103 db=). A rekey gives the database a new ID and
master key, and the key server wraps the new key with the new context.

Break glass: a KMS block is never the only way into a database.
--add-kms-user opens the database with its password or --key, a rekey
that keeps a KMS block refuses drop-password=yes, and a KMS block never
counts as a user for the last-user checks of --remove-user and --rekey.
When no key server node answers (exit 8), the password or key file
still opens the database.

Self-destruct: a key server that refuses (policy, KEK not found,
disabled) or cannot be reached is not a guess at the database, so --kms
failures are not counted as failed opens. RSA keys and smart cards are
counted because they are the user's own credentials; the key server
decides for itself, and limits its clients with its own rate limits.

The client reads the drkms client config, the same file as drkms-get and
fcrypt: /etc/drkms/client.conf (%ProgramData%\drkms\client.conf on
Windows), or --kms-config=file:

  nodes    host:port,host:port   failover order (required)
  ca       the drkms CA file      (default /etc/drkms/ca.crt)
  cert     this computer's client certificate (required)
  key      its key (required; refused if group or others can read it)
  timeout  seconds per node, 1 to 300 (default 10)
  pin      host:port SHA256-FINGERPRINT   (optional, repeatable)
  fips     on or off (default off; on needs --fips or EPDB_FIPS=1)

The connection is mutual TLS 1.3 with the node's host name or IP address
checked against its certificate. epdb_auth_tool moves to the next node
after a refused or timed-out connection, a TLS or pin failure, or status
4 (sealed), 10 (internal error) or 11 (busy); any other refusal (policy,
not enrolled, KEK not found or disabled, rate limit) stops at once and
exits 2. Exit 8 means no node could answer. In FIPS mode the TLS
connection uses only the OpenSSL FIPS provider.

The GUI: the Unlock dialog has "Key server" (the client config, and the
KMS block when the database has several; it remembers both for the
file). Users > Add User adds a KMS block (KEK name and client config)
only when the database was opened with its password or key file;
Users > Remove User and Users > List Users show the KMS blocks with their
KEK, KEK version and cluster. Tools > Command Builder writes --kms,
--kms-config and --add-kms-user commands. The key server is asked on a
worker thread: a quick answer shows nothing, a slow one a progress
window with Cancel (each node gets the timeout of client.conf), and the
errors give the epdb_auth_tool exit code. A refusal or no answer is not
a failed open for self-destruct in the GUI either.

Upgrade every computer that rekeys first: 2026.108 and 2026.111 --rekey
drop a KMS block without asking (it is not in their rekey list). They
list it as "Unknown", keep it when they add or remove an RSA or smart
card user, and still open the database with the password, key file or
an RSA or smart card user. console/linux/run_kms_tests.sh tests all of
this against a local drkms pair it starts itself.

The drkms client is the bundled fcrypt's (fcrypt/src/fckms.cpp, the wire
format in fcrypt/3plibs/drkms); epdb_auth_tool and the GUI link it
(env/kms_objs.mak).

AUTOMATION AND PRODUCTION USE
-----------------------------
* --non-interactive (or --batch): never prompt. A missing password,
  passphrase, PIN or input is an error. --yes confirms a delete.
* --quiet: only errors and the requested output.
* --json: --db-list, --db-find-key, --show-record, --db-info,
  --list-users, --check-version, --export=json, --import and
  --merge-from.
* --get-field=record:field writes only that value to stdout (or
  --output-file), with no trailing newline; the value is never logged.
* --dry-run: --remove-user, --rekey, --add-record, --update-record,
  --delete-record, --import and --merge-from are done and checked on a
  copy that is then removed.
* --lock-timeout=seconds: every write takes an advisory lock on
  db.ehd.lock (flock on Linux, LockFileEx on Windows) and waits this
  long (default 10) for another writer, then exits 4. Record changes,
  imports and merges are atomic (a checked copy renamed over the
  database).
* --output-file=file writes the requested output to a new file only
  you can read; clear text records written to a terminal get a warning.
* Errors go to stderr and requested output to stdout.
* Exit codes: 0 ok, 1 usage or other error, 2 the credential did not
  open the database, 3 database, record or user not found, 4 locked by
  another writer, 5 --check-version found a v1 database, 6 destroyed by
  self-destruct, 7 read or write error (also a read-only database with
  self-destruct on), 8 no KMS key server node could answer (KMS BLOCKS
  above).

Using AWS KMS and Secrets Manager

There is no AWS code in this release. Pipe the secret into a -fd option.
Linux (bash):

$ aws kms decrypt --ciphertext-blob fileb://pw.enc --query Plaintext --output text | base64 -d | ./epdb_auth_tool --password-fd=0 --non-interactive --db-list db.ehd
$ aws secretsmanager get-secret-value --secret-id epdb/pw --query SecretString --output text | ./epdb_auth_tool --password-fd=0 --non-interactive --get-field="My Bank:password" db.ehd
$ aws secretsmanager get-secret-value --secret-id epdb/rsa-pass --query SecretString --output text | ./epdb_auth_tool --rsa-key=$HOME/.keys/id_rsa.pem --rsa-key-username=$USER --rsa-key-passphrase-fd=0 --non-interactive --db-list db.ehd

Windows (PowerShell):

PS> aws secretsmanager get-secret-value --secret-id epdb/pw --query SecretString --output text | .\epdb_auth_tool.exe --password-fd=0 --non-interactive --db-list db.ehd
PS> [Text.Encoding]::UTF8.GetString([Convert]::FromBase64String((aws kms decrypt --ciphertext-blob fileb://pw.enc --query Plaintext --output text))) | .\epdb_auth_tool.exe --password-fd=0 --non-interactive --db-list db.ehd

The secret never lands in argv, shell history or a temp file this way.
When stdin carries the password, give record input with --record-fd or
--record-file. AWS CloudHSM's PKCS#11 library may work with
--smartcard-provider, but it is untested.

RELEASE 2026.102: SMART CARDS ON RHEL 10 AND WINDOWS
----------------------------------------------------
Release 2026.102 turns on smart card support in the RHEL 10 and
64-bit Windows builds. It was tested with a DoD CAC through
ActivClient (Windows) and OpenSC (RHEL 10 and Windows), and with a
YubiKey PIV key through OpenSC. A database given smart card access on
Linux opens on Windows with the same card.

* Smart cards use the card's PKCS#11 module directly (fcrypt
  2026.105), no OpenSSL pkcs11 engine is needed. Windows uses the
  ActivClient module when it is installed, otherwise OpenSC. RHEL uses
  OpenSC. See SMART CARDS AND DOD CAC CARDS below.
* PIN safeguards so testing or a typing mistake does not lock a card:
  the PIN is sent once per open and never retried, no card login is
  made after a failed one until the program is restarted, an empty,
  too long or control character PIN is never sent, and a locked PIN,
  one try left or low tries reported by the card stop the login (the
  GUI asks, default No; epdb_auth_tool has
  --smartcard-allow-pin-count-low and --smartcard-allow-final-try).
* --smartcard-slot=N (GUI: Smart Card Slot, SC_slot) selects the card
  when more than one is inserted. A cert ID found on more than one
  card, or on no card, is refused and no PIN is sent.
* epdb_auth_tool --add-smartcard-cert reads the cert from the card in
  the reader, --add-smartcard-cert-file takes an exported PEM or DER
  (.cer) cert. GUI Add Users can read the cert from the card.
* smartcard_list.bat (Windows) and smartcard_list.sh (Linux) list the
  cards, PIN flags, slots and cert IDs without a PIN.
* EC card keys are refused with a clear message, the database key is
  wrapped with RSA (DoD CACs use RSA 2048).
* RHEL 10 is the default Linux build (make), use makefile_rhel8 or
  makefile_rhel9 on older releases.
* The New Database, Open and Add Users dialogs use two columns so they
  fit smaller screens, such as a 958 pixel tall remote desktop.
* Built with fcrypt 2026.105 and DataReel 6.1. The database format is
  unchanged from 2026.101.

RELEASE 2026.101: SECURITY FIXES AND DATABASE FORMAT V2
-------------------------------------------------------
Release 2026.101 fixes the issues found by a security review on
10/25/2026 and adds a new database format.

Database format v2:
* Passwords and key files are turned into the database key once per
  open with PBKDF2-HMAC-SHA256 (600000 iterations, 32-byte random salt)
  instead of 1000 iterations for every field. Separate keys for field
  encryption, field MACs and a database MAC are derived from it.
* A MAC over the whole database, bound to each record and column,
  detects entries that were changed, swapped, added or removed outside
  the program. A failed check is reported when the database is opened.
  The GUI warns that the file may have been tampered with and lets you
  accept and re-seal it, with No as the default; epdb_auth_tool fails
  and --reseal-db accepts the current contents.
* Users added to a v2 database use RSA-OAEP with SHA-256.
* New databases are created as v2. Existing databases keep working and
  are only upgraded on request: File/Upgrade Database Format in the GUI
  or epdb_auth_tool --upgrade-db. The upgrade first saves the database
  to name.v1-backup-<date>-<time>.ehd and .ehx (mode 600), checks every
  entry of the upgraded database against the original, and leaves the
  original unchanged if anything fails. RSA and smart card users of the
  v1 database can open the upgraded database.
* Releases before 2026.101 cannot open a v2 database.

Security fixes:
* Damaged or crafted database files no longer crash the program or
  overflow memory (user list, encrypted strings, index file, records).
* epdb_auth_tool checks the password or key before listing or
  searching, stops on decrypt errors, exits 1 on any error, and writes
  prompts and messages to stderr.
* RSA and smart card opens check the recovered key, and a database
  name that was never set no longer accepts any password.
* Builds use stack protection, FORTIFY_SOURCE, full RELRO and a
  non-executable stack, and epdb_auth_tool is a position independent
  executable.

Changes in behaviour:
* Private RSA key and AES key files must be owned by you with no group
  or other access (chmod 600 file), like ssh private keys.
* epdb_auth_tool needs database file names that end in .ehd.
* The Password and Previous Password columns are masked; View/Show
  passwords shows them. Copied values are cleared from the clipboard
  after 30 seconds (ClipboardClearSeconds) and the open databases are
  closed after 15 idle minutes (AutoLockMinutes).
* Only http and https links open, after asking. Other text in a cell
  is never started as a program.
* CSV export writes a mode 600 file and prefixes values that start
  with = + - @ with a quote; the import removes it.
* Merge does not support v2 databases yet. Export to CSV and import.
* epdb_auth_tool has --password-file, --password-fd and the same for
  the RSA passphrase and smart card PIN. --password=value still works
  but prints a warning. New output options: --csv, --field=n, --null.

Platforms and builds:
* Binaries are released for RHEL 8, 9 and 10 and for 64-bit Windows 11
  and Windows Server 2022 or later. RHEL 6 and 7 and 32-bit Windows
  binaries are no longer released.
* Smart card support was not in the 2026.101 RHEL 10 and Windows
  binaries, it is in 2026.102.
* 2026.101 was built with fcrypt 2026.104 and DataReel 6.1. Windows builds use
  OpenSSL 3.5.x LTS, Linux builds use the OpenSSL from the OS.

FEATURES
--------
    AES CBC 256 bit symmetric encryption
    Encrypt/Decrypt using a password, symmetric key, RSA key, or smart card
    Multi user access using RSA keys
    Multi user access using smart cards
    Supports DOD CAC smart cards
    Graphical User Interface to manage database entries
    Command line tool for automation
    Command line tool for scripts and embedded processes to get passwords
    
DOCUMENTATION
-------------
For the latest updates and documents please visit the online help page:

https://datareel.com/encrypted_password_database/help/

Also in the source and in every release package (2026.107 and later):

  docs/security_design.html  Security design white paper: the key
                             hierarchy, field encryption and MACs,
                             crash-safe saves, quantum-resistant users,
                             the other security measures, their limits
                             and FIPS 140-3. Web copy:
  https://datareel.com/encrypted_password_database/security_design.php
  AGENTS.md, CLAUDE.md, GEMINI.md  AI-assisted install, build, upgrade
                             and support. Web copy:
  https://datareel.com/encrypted_password_database/ai_assisted_guide.php
  docs/help/index.html       The help pages (2026.108 and later), opened
                             by Help > Help Contents in the GUI.

docs/security_design.php is the web site page; after changing it run
python3 docs/make_security_design_html.py to update the HTML copy.
docs/help is made from the web site's help pages: at release time,
after the web site help pages are updated, run
python3 docs/make_help_html.py ../websites (or with --ref=<branch> to
read them from a branch of the websites repository). The release
packages carry docs/help: the RHEL tar.gz in docs/help next to
linux_install.sh, the Windows zips in docs\help next to the EXE files.


FIPS MODE IS OPT-IN
-------------------
12/18/2026: FIPS 140-3 mode is opt-in on every platform. It is on only
with epdb_auth_tool --fips (fcrypt --fips), EPDB_FIPS=1 (also for the
GUI) or FCRYPT_FIPS=1. A host in FIPS mode does not turn it on by
itself: not the Windows "System cryptography: Use FIPS compliant
algorithms" policy, not /proc/sys/crypto/fips_enabled on Linux, and not
an OpenSSL configuration with fips=yes. The programs work out of the
box on such a host; before, the GUI did not start on a Windows host
with the FIPS policy on ("the OpenSSL FIPS provider could not be
loaded"). --version says when the host is in FIPS mode and FIPS mode
is off. To run in FIPS mode every time, set EPDB_FIPS=1 for the
account or the system. --no-fips turns FIPS mode off for one run.
--fips and --no-fips work in any position on the command line, before
or after --version; when both are given the last one wins.

The GUI takes --fips and --no-fips too (encrypted_password_database
--fips), and EPDB_FIPS=1 or FCRYPT_FIPS=1 (EPDB_FIPS=0 turns it off).
The Windows setup adds a Start menu shortcut "Encrypted Password
Database (FIPS mode)" that starts the GUI with --fips; the normal
shortcut runs outside FIPS mode. Help, About shows the FIPS mode and the
provider in use (and when the host is in FIPS mode and the program is
not), and the status bar says "FIPS mode" at start. If FIPS mode cannot
be started, the GUI shows the error and does not open.

The GUI opens a database at start with --open=file.ehd (also --open
file.ehd, or a file.ehd argument, for shortcuts and file associations).
The Unlock Database dialog then asks for the password, key file,
private key or smart card as File, Open does; no password or PIN is
taken from the command line. ~/ and $HOME/ work as in the Unlock
dialog. A missing file or a name that is not an .ehd file gives an
error box and the GUI stays open with no database. The options work in
any order; encrypted_password_database --help lists them:

  encrypted_password_database --open="$HOME/team logins.ehd" --fips

Check FIPS mode on Windows in PowerShell (the default install folder):

$d = "C:\Program Files\DataReel\Encrypted Password Database"
& "$d\epdb_auth_tool.exe" --fips --version
$env:EPDB_FIPS=1; & "$d\epdb_auth_tool.exe" --version; Remove-Item Env:EPDB_FIPS

FIPS mode is on when --version shows "FIPS mode on, provider: OpenSSL
FIPS Provider".

One exception: the RHEL 8 FIPS build (encrypted-password-database-fips,
Red Hat's system OpenSSL 1.1.1k) follows the host, because that library
runs in FIPS mode by itself on a host in FIPS mode.

On Windows the setup installs the OpenSSL 3.5 FIPS provider (fips.dll)
and openssl.exe, runs the FIPS provider self-test (openssl fipsinstall,
which writes fipsmodule.cnf) and writes openssl.cnf in the program
folder. In FIPS mode the programs read them from their own folder; no
environment variable is set. If the self-test fails at install, the
setup still completes and logs it; only --fips or EPDB_FIPS=1 then
reports the error, with the fipsinstall command to run again. Check
FIPS mode with:

epdb_auth_tool --fips --version
fcrypt --fips --version

The output shows "FIPS mode on, provider: OpenSSL FIPS Provider" and
its version. With the zips, set up the FIPS provider as in FIPS MODE ON
WINDOWS in fcrypt\README_windows_openssl.txt (docs\fcrypt_README.txt
for fcrypt).

INSTALLING ON WINDOWS
---------------------
Windows installer (64-bit, administrator install):

https://datareel.com/downloads/encrypted_password_database/encrypted_password_database_2026_112_windows_setup.exe

The setup installs the GUI, epdb_auth_tool.exe, fcrypt.exe, fdecrypt.exe,
fmigrate.exe (2026.108 and later), smartcard_list.bat, the OpenSSL
FIPS provider fips.dll and openssl.exe (see FIPS MODE IS OPT-IN) and
the README files to C:\Program Files\DataReel\Encrypted Password
Database, adds Start Menu shortcuts, installs the Microsoft Visual C++
x64 runtime if it is missing, and can add the program folder to the
system PATH (optional task) and a desktop shortcut. Silent install:

encrypted_password_database_2026_112_windows_setup.exe /VERYSILENT /SUPPRESSMSGBOXES /TASKS="addpath"

Upgrading: releases before 2026.102 were zip files with no installer.
Install the setup, then delete the old unzipped EXE files (or keep
them, they are not used by the installed program). Your databases,
keys and settings are in %USERPROFILE%\.encrypted_password_database
and are used by the installed program as they are. The setup and the
uninstaller never change or delete that folder. Later setups upgrade
the installed program in place. The installer is not code signed, so
Windows SmartScreen may warn about an unknown publisher: choose More
info, then Run anyway.

On 32-bit Windows (Windows 10 version 1903 or later and Windows 11),
use the 32-bit setup, which installs to C:\Program Files (x86)\DataReel\
Encrypted Password Database and the Microsoft Visual C++ x86 runtime:

https://datareel.com/downloads/encrypted_password_database/encrypted_password_database_2026_112_windows_32bit_setup.exe

Or download and unzip the 64-bit Windows binaries:

https://datareel.com/downloads/encrypted_password_database/encrypted_password_database_2026_112_windows_binaries.zip

The "encrypted_password_database.exe" and "epdb_auth_tool.exe" are
standalone EXE files that can be run with no installer needed. They
need the Microsoft Visual C++ Redistributable (x64), which most
Windows systems already have:

https://aka.ms/vs/17/release/vc_redist.x64.exe

smartcard_list.bat lists the smart cards and their cert IDs without a
PIN, see SMART CARDS AND DOD CAC CARDS.

INSTALLING ON LINUX
------------------
2026.108 and later run on any 64-bit x86 Linux (x86_64) with glibc 2.28
or later and the GTK 3 desktop libraries: RHEL 8, 9 and 10 and their
rebuilds (Rocky, AlmaLinux, Oracle Linux, CentOS Stream), Fedora, Debian
10 and later, Ubuntu 20.04 and later, SUSE 15 and others. There are two
ways to install.

1. The Linux binaries package, any distribution, installs to your user
account without root access:

cd ${HOME}/Downloads
wget https://datareel.com/downloads/encrypted_password_database/encrypted_password_database_2026_112_linux_x86_64_binaries.tar.gz
tar xvfz encrypted_password_database_2026_112_linux_x86_64_binaries.tar.gz
cd encrypted_password_database_2026_112_linux_x86_64_binaries
./linux_install.sh

linux_install.sh (rh_install.sh runs it too) picks the build from the
kernel, the machine, /etc/os-release and the C library:

  RHEL 10 and 9, and rebuilds     rhel10, rhel9 (the system OpenSSL 3.5)
  RHEL 8, FIPS mode               rhel8 (Red Hat's FIPS-validated OpenSSL 1.1.1k)
  RHEL 8                          rhel8_openssl35 (OpenSSL 3.5 built in)
  any other Linux                 rhel8_openssl35, the generic build:
                                  OpenSSL 3.5 built in, needs only glibc
                                  2.28 and the GTK 3 libraries

EPDB_BUILD=<folder> ./linux_install.sh chooses a build.

2. RPMs for RHEL 8, 9 and 10 (and rebuilds) install for all users, in
/usr/bin, with the help pages in /usr/share/encrypted_password_database,
the desktop file and the icons:

sudo dnf install ./encrypted-password-database-2026.112-1.el10.x86_64.rpm
sudo dnf install ./encrypted-password-database-2026.112-1.el9.x86_64.rpm
sudo dnf install ./encrypted-password-database-2026.112-1.el8.x86_64.rpm

On a RHEL 8 host in FIPS mode use
encrypted-password-database-fips-2026.112-1.el8.x86_64.rpm instead (the
system OpenSSL 1.1.1k, FIPS validated; no quantum-resistant users). dnf
installs the libraries the programs need. Each user's databases, keys
and settings stay in ~/.encrypted_password_database, as with the
binaries package. The RPMs are made from the binaries package with
gui/linux/rpm/make_rpms.sh.

The installer lists any system libraries that are missing. Most
desktop systems have them. To add them on RHEL 10:

sudo dnf install gtk3 pcre2-utf32 libXxf86vm libSM libICE

On RHEL 8 and 9:

sudo dnf install gtk3 webkit2gtk3 pcre2-utf32 libXxf86vm libSM libXtst

On Debian and Ubuntu:

sudo apt-get install libgtk-3-0 libxxf86vm1 libsm6 libxtst6 libwayland-client0 libxkbcommon0

For smart cards (DoD CAC, PIV, YubiKey) install OpenSC and start pcscd:

sudo dnf install opensc pcsc-lite pcsc-lite-ccid    (RHEL, Fedora)
sudo apt-get install opensc pcscd                   (Debian, Ubuntu)
sudo systemctl enable --now pcscd

The programs find the OpenSC module in the RHEL, Debian and Ubuntu,
SUSE and Arch folders.

To run the Encrypted Password Database GUI from the command line:

${HOME}/.encrypted_password_database/bin/encrypted_password_database

The install script also installs the program icon at every size in
${HOME}/.local/share/icons/hicolor (16 to 256 pixels and a scalable SVG).
For GNOME desktops the Encrypted Password Database will be added to your applications list
For GNOME classic desktops you will have a desktop icon and entry
under Applications->Other

To run the command line tool:

${HOME}/.encrypted_password_database/bin/epdb_auth_tool --help

SOURCE CODE BUILD ON WINDOWS
----------------------------
For Windows the current release supports Microsoft Visual Studio 2022 or 2026. 

For instructions on how to install Microsoft Visual Studio 2022 please
see the following readme file: README_VisualStudio_2022.txt 

For instructions on how to install Microsoft Visual Studio 2026 please
see the following readme file: README_VisualStudio.txt 

The Windows build requires the OpenSSL library. 

For instructions on how to build OpenSSL for Windows please see the
following readme file: README_windows_openssl.txt 

The Windows build requires wxWidgets 3.3.4, built as static libraries
with the dynamic runtime (SHARED=0 RUNTIME_LIBS=dynamic), x64 in
3plibs\wxWidgets64-3.3.4 and x86 in 3plibs\wxWidgets32-3.3.4. The older
wxWidgets 3.2.4 builds still work with nmake WXVER=324.

For instructions on how to build wxWidgets for Windows please see the
following readme file: README_windows_wxwidgets.txt

For instructions on how to build Windows 11 or Windows Server
development VM please see the following readme file: README_windows_setup.txt 

To build the Windows executables download the latest release or clone
the GIT repo. In the Windows build example below this document will
assume we placed the code on a data drive in a git directory.  

On the data drive change your directory to the
encrypted_password_database build subdirectory:

> E:
> cd E:\git\encrypted_password_database

Setup your Visual Studio environment for a 64-bit x64 build:

> cd  E:\git\encrypted_password_database\env
> msvc64_vs2026.bat

Edit the msvc64.env file to setup the path to your 64-bit OpenSSL,
ZLIB, and wxWidgets builds (console\msvc\msvc64.env has the same
OpenSSL and ZLIB settings for the console program):

> notepad msvc64.env

# Setup path to ZLIB
ZCODE_DIR = ../../../../3plibs/zlib64-1.3.1

# Setup path to OPENSSL library
OPENSSL_DIR = ../../../../3plibs/openssl64

# wxWidgets 3.3.4 by default, nmake WXVER=324 for 3.2.4
WXDIR = ../../../../3plibs/wxWidgets64-3.3.4

The makefiles use msvc64.env when the Visual Studio environment
targets x64. For a 32-bit x86 build for legacy systems run
msvc32_vs2026.bat instead, and the makefiles use msvc.env with the
32-bit OpenSSL, ZLIB and wxWidgets builds.

To build the Windows GUI:

> cd  E:\git\encrypted_password_database\gui\msvc

Run nmake to build the executable:
 
> nmake

To run the Windows program: 

> encrypted_password_database.exe

This is a standalone EXE file that can be run with no installer
needed (it needs the Visual C++ Redistributable). The program icon,
version information and the manifest (version 6 common controls and
per-monitor DPI awareness) are built into the exe from
gui\encrypted_password_database.rc.

To build the Windows console program:

> cd  E:\git\encrypted_password_database\console\msvc

Run nmake to build the executable:
 
> nmake


SOURCE CODE BUILD ON LINUX
--------------------------
The RHEL 8, 9 and 10 GUI is built with a static wxWidgets 3.3.4 (gtk3,
-fPIC so the program is a PIE). Build it once on each release from the
wxWidgets source, with N = 8, 9 or 10
(https://www.wxwidgets.org/, wxWidgets-3.3.4.tar.bz2):

> mkdir -p ${HOME}/3plibs/build && cd ${HOME}/3plibs/build
> tar xjf wxWidgets-3.3.4.tar.bz2
> mkdir wx334_epdb_gtk3_static && cd wx334_epdb_gtk3_static
> ../wxWidgets-3.3.4/configure --prefix=${HOME}/3plibs/wxWidgets-3.3.4_epdb_rhelN \
    --disable-shared --with-gtk=3 --disable-webview --disable-mediactrl \
    --without-opengl --without-libnotify --without-sdl \
    --with-libpng=builtin --with-libjpeg=builtin --with-libtiff=builtin \
    --with-regex=builtin --with-expat=builtin --with-zlib=builtin \
    CFLAGS="-fPIC -O2" CXXFLAGS="-fPIC -O2"
> make -j$(nproc) && make install

It needs gtk3-devel (and the X11 and webp devel packages wx-config
lists; on RHEL 9 enable crb, on RHEL 8 powertools). The builds used for EPDB are archived, see WXWIDGETS AND OPENSSL
BUILD ARCHIVES below.

To build the latest release of the Encrypted Password Database:

> mkdir -pv ${HOME}/git
> cd ${HOME}/git
> wget https://datareel.com/downloads/encrypted_password_database/encrypted_password_database-<version>.tar.gz
> tar xzf encrypted_password_database-<version>.tar.gz
> mv encrypted_password_database-<version> encrypted_password_database
> cd encrypted_password_database

The build takes the wxWidgets compile and link flags from
${HOME}/3plibs/wxWidgets-3.3.4_epdb_rhelN/bin/wx-config
(env/wx3.3.4_rhel10.env, N is the RHEL= of the makefile). Another
wxWidgets 3.3 build can be used with make WXSRCDIR=/path/to/wx or
make WX_CONFIG=/path/to/bin/wx-config, and make WXVER=324 builds with
wxWidgets 3.2.4 as release 2026.103 did (env/linux.env). RHEL 7 still
builds with wxWidgets 3.2.4.

> cd ${HOME}/git/encrypted_password_database/gui/linux
RHEL 10 is the default build, the makefile is the same as
makefile_rhel10. Use makefile_rhel8 or makefile_rhel9 to build on RHEL 8
or RHEL 9. For RHEL 10:

> cat makefile_rhel10

all:
        make PROJECT=encrypted_password_database FINAL=1 64BITCFG=1 RHEL=10 LIBRARIES="-lXxf86vm -lSM -lICE" -f ../../env/linux.mak

install:
        ./install.sh

clean:
        make PROJECT=encrypted_password_database FINAL=1 64BITCFG=1 RHEL=10 -f ../../env/linux.mak clean

The extra LIBRARIES are needed when the wxWidgets build was made on
RHEL 8. You can also set the wxWidgets path on the command line, for
example: make WXSRCDIR=$HOME/3plibs/wxWidgets-3.3.4_epdb_rhel9 -f makefile_rhel9

Run the make to build the GUI

> make

The GUI icons are SVGs built into the program. After changing
gui/icons/svg/icons.txt run python3 gui/tools/make_icons.py, which also
makes the Windows .ico and the Linux icons (needs rsvg-convert and
python3-pillow). The command builder tests are in gui/tests:

> cd ${HOME}/git/encrypted_password_database/gui/tests
> g++ -o cmdbuild_test cmdbuild_test.cpp ../epdb_cmdbuild.cpp && ./cmdbuild_test

Set up the build environment for the command line utility build:

> cd ${HOME}/git/encrypted_password_database/console/linux
The default makefile is for RHEL 10, use makefile_rhel8 or
makefile_rhel9 on RHEL 8 or RHEL 9. Smart card support is turned on in
every makefile, for example in makefile_rhel10:

SMARTCARD_DEMACS = -D__ENABLE_SMART_CARD__ -D__RHEL10__

Run the make to build the command line utility programs:

> make

To run the command line tests:

> ./run_cli_tests.sh

To run the smart card tests with a test card or a SoftHSM2 token, see
the usage at the top of run_smartcard_tests.sh. List the card without
a PIN first, then run the tests (they stop at the first PIN error):

> SC_LIST_ONLY=1 ./run_smartcard_tests.sh
> SC_PIN=pin SC_CERT=cert.pem SC_ID=03 ./run_smartcard_tests.sh

The wrong PIN and PIN flag tests (SC_TEST_WRONG_PIN=1) only run with a
SoftHSM2 token.

WXWIDGETS AND OPENSSL BUILD ARCHIVES
------------------------------------
The third party builds EPDB is built with are kept in 3plibs, with
archive copies (README, sha256 file, build commands and logs, no
intermediate .obj files) on the AWS server:
* wxWidgets 3.3.4: RHEL 8, 9 and 10 static gtk3, Windows x64 and x86 static /MD
  (VS 2026): ~/3plibs/wxwindows/builds on the AWS server (also
  ~/3plibs/archives on the build workstation).
  wxWidgets-3.3.4_epdb_rhel10_static_gtk3_x86_64_2026-10-27.tar.gz
  wxWidgets-3.3.4_epdb_rhel9_static_gtk3_x86_64_2026-10-28.tar.gz
  wxWidgets-3.3.4_epdb_rhel8_static_gtk3_x86_64_2026-10-28.tar.gz
  wxWidgets-3.3.4_epdb_win64_vc_x64_lib_MD_vs2026_2026-10-27.tar.gz
  wxWidgets-3.3.4_epdb_win32_vc_lib_MD_vs2026_2026-10-27.tar.gz
* OpenSSL 3.5.9 for Windows, x64 and x86, static, FIPS enabled:
  ~/3plibs/openssl/builds on the AWS server.
  openssl-3.5.9_win64_VC-WIN64A_static_MT-Zl_fips_vs2026_2026-10-27.tar.gz
  openssl-3.5.9_win32_VC-WIN32_static_MT-Zl_fips_vs2026_2026-10-27.tar.gz
Each folder has a README with the build commands and how the env files
point to the builds (env/wx3.3.4_rhel10.env, env/msvc64.env and
env/msvc.env).

SMART CARDS AND DOD CAC CARDS
-----------------------------
Smart card access uses the fcrypt smart card code. Builds that use
OpenSSL 3 (RHEL 9, RHEL 10 and Windows) load the card's PKCS#11 module
directly, no OpenSSL pkcs11 engine (libp11) is used or needed. RHEL 8
builds still use the pkcs11 engine. The PKCS#11 module is:

  RHEL:    /usr/lib64/opensc-pkcs11.so (dnf install opensc pcsc-lite,
           systemctl enable --now pcscd)
  Windows: C:\Program Files\HID Global\ActivClient\acpkcs211.dll if
           ActivClient is installed, otherwise
           C:\Program Files\OpenSC Project\OpenSC\pkcs11\opensc-pkcs11.dll

Set a different module with --smartcard-provider=path in
epdb_auth_tool, or with SC_modulePath in the GUI configuration file
(.encrypted_password_database/encrypted_password_database.cfg in your
home directory on Linux, %USERPROFILE%\.encrypted_password_database\
encrypted_password_database.ini on Windows). An existing configuration
file is kept as it is: an SC_modulePath that no longer exists falls
back to the default module, SC_enginePath is ignored by OpenSSL 3
builds, and SC_cert_id is only the default shown in the dialogs. A YubiKey is often not seen
by ActivClient, use the OpenSC module for it.

Finding the slot and the cert ID without a PIN:

  GUI:     the Unlock, Create Database and Add User dialogs list the
           cards, slots, cert IDs, key sizes and PIN status themselves
           (no PIN, no card login). The PKCS#11 module is set under
           Unlock > Smart card > Advanced.
  fcrypt:  fcrypt --smartcard-list [--smartcard-provider=module] lists
           the same without a login, --smartcard-match=cert.pem shows
           which card and cert ID hold a cert.

  Windows: smartcard_list.bat (in the Windows package) lists every
           reader slot, the card's PIN flags and every cert and key
           with its ID, label and type, through ActivClient and
           OpenSC. It writes %TEMP%\smartcard_list.log.
  Linux:   smartcard_list.sh [module] (installed in
           ~/.encrypted_password_database/bin by rh_install.sh)

Each card is shown as "Slot n (0xID)", use the 0xID with
--smartcard-slot when more than one card is inserted. Use the
encryption cert:

  Module       Card                 Cert ID
  OpenSC       CAC, PIV, YubiKey    03 ("Certificate for Key Management",
                                    YubiKey PIV slot 9D)
  ActivClient  CAC                  the long hex ID of "Encryption - NAME",
                                    or label_Encryption - NAME

Do not use 01 (PIV Authentication), 02 (Digital Signature) or 04
(Card Authentication). The cert ID can also be id_03, label_name,
slot_N-id_03, slot_N-label_name or a "pkcs11:id=%03" URI. Quote a
label with spaces on the command line:

> epdb_auth_tool --smartcard --smartcard-username=myname "--smartcard-cert-id=label_Encryption - LAST.FIRST.M.1234567890" --db-list mydb.ehd

Remote desktop: with smart card redirection on in the RDP client
(Local Resources, More, Smart cards), programs in the RDP session see
only the client computer's cards, not the readers of the remote
computer or VM. Turn it off, or use the computer's console.

A DOD CAC card holds PIV Authentication, Digital Signature and Key
Management (encryption) keys. Use the Key Management key, since DOD
can recover escrowed encryption keys when a card is replaced. With
OpenSC its ID is 03. ActivClient shows a long hex ID and a label such
as "Encryption - name", use that ID or label_Encryption - name. Keep a
password or another user on every database and add access for a new
card before the old card expires.

The card key must be RSA (CAC cards use RSA 2048). EC keys, such as
P-256 or P-384 keys on some PIV cards and YubiKeys, are refused.

PIN safeguards. CAC cards lock after 3 wrong PINs, so:
* The PIN is sent to the card at most once per database open, and
  after any failed login no more logins are made until the program is
  run again (the GUI must be restarted). Nothing retries a PIN: not a
  loop over database files, not a fallback, not a second key.
* The PIN is not sent when it is empty, too long (it is never cut
  short), has control characters or is outside the card's PIN length.
* The PIN is not sent when the card reports its PIN is locked. When
  the card reports one PIN try left or low PIN tries, the PIN is only
  sent after you confirm: the GUI asks (default No), epdb_auth_tool
  asks for low tries at a terminal and otherwise needs
  --smartcard-allow-pin-count-low or --smartcard-allow-final-try.
  Some PKCS#11 modules, possibly ActivClient, do not report the PIN
  tries, so no warning does not mean tries are left. Check the PIN
  tries left with the card software first.
* With more than one card inserted (for example a CAC and a YubiKey,
  which both have ID 03 with OpenSC), a cert ID found on more than one
  card, or on no card, is refused and no PIN is sent. Select the card
  with --smartcard-slot=N in epdb_auth_tool, or the Smart Card Slot
  field of the GUI open dialog (saved as SC_slot in the configuration
  file). N is the slot ID shown in parentheses by
  pkcs11-tool --list-token-slots, decimal or 0x hex. Only that slot is
  used.
* After a wrong PIN the error says one PIN try was used and what the
  card reports about the tries left.

Add your card to a database you can open with a password:

> epdb_auth_tool --password --add-smartcard-cert --smartcard-cert-id=03 --add-username=myname mydb.ehd

Add another user's card from a cert they exported (PEM or DER .cer):

> epdb_auth_tool --password --add-smartcard-cert-file=user.cer --add-username=user mydb.ehd

Open the database with the card:

> epdb_auth_tool --smartcard --smartcard-username=myname --smartcard-cert-id=03 --db-list mydb.ehd

In the GUI, File/New with "Use Smart Card" (and a password) creates a
database with smart card access. Users/Add Users adds a card from an
exported cert file or with "Or read the cert from the smart card in
the reader" and the cert ID. Open the database with the Use Smart Card
fields of the open dialog: username, PIN, cert ID and, with more than
one card inserted, the Smart Card Slot. Creating a database and adding
a card do not use the PIN.

BUILDING THE WINDOWS INSTALLER
------------------------------
gui\msvc\installer\epdb.iss (Inno Setup 6) packs the files of the
Windows release zip into encrypted_password_database_<v_v>_windows_setup.exe.
Build the release zip first, unzip it, then:

> cd gui\msvc\installer
> build_installer.bat <unzipped zip folder> "C:\Program Files\Microsoft Visual Studio\18\Insiders\VC\Redist\MSVC\14.52.37025\vc_redist.x64.exe"

The setup is written to gui\msvc\installer\output. Keep the AppId in
epdb.iss for every release so new setups upgrade in place.

The setup also ships fips.dll and openssl.exe from the OpenSSL 3.5
build of the same architecture (12/18/2026, FIPS MODE IS OPT-IN). Put
them in the release zip folder and its sha256sum.txt, or give the
OpenSSL install folder as the fourth argument (default
e:\3plibs\openssl64, e:\3plibs\openssl32 for x86); ISCC stops if
fips.dll or openssl.exe is missing:

> build_installer.bat <unzipped zip folder> <vc_redist.x64.exe> x64 e:\3plibs\openssl64

The release zips carry fcrypt.exe, fdecrypt.exe and fmigrate.exe from the
fcrypt Windows release zip of the bundled fcrypt version (fcrypt/version.txt)
and the same architecture (x64 or the 32-bit zip), and the setup needs
them. The RHEL package carries fcrypt, fdecrypt and fmigrate in each
rhelN folder from the fcrypt RHEL package (rhel8 with rhel8, and so on,
listed in that folder's sha256sum.txt), and docs/fcrypt_README.txt.
