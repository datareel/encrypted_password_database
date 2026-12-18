#!/bin/bash
# Installer for the Encrypted Password Database Linux binaries package.
# Run it from the top directory of the unpacked package. It installs
# to your user account (${HOME}/.encrypted_password_database), no root
# access needed. 11/27/2026: Any x86_64 Linux with glibc 2.28 or later,
# with the RHEL 8, 9 and 10 builds on RHEL and its rebuilds. For a
# system-wide install on RHEL use the RPM instead.

echo "Installing Encrypted Password Database for Linux"

cd $(dirname $0)

# 11/27/2026: Any Linux distribution on x86_64. The build is picked from
# the kernel, the machine, /etc/os-release and the C library:
#   RHEL 10, 9 (and rebuilds: Rocky, AlmaLinux, Oracle, CentOS Stream)
#                          rhel10, rhel9: the system OpenSSL 3.5
#   RHEL 8 in FIPS mode    rhel8: Red Hat's FIPS-validated OpenSSL 1.1.1k
#   RHEL 8 otherwise       rhel8_openssl35: OpenSSL 3.5 LTS built in
#   any other Linux        rhel8_openssl35, the generic build: OpenSSL 3.5
#                          LTS built in, needs only glibc 2.28 or later
#                          (Debian 10, Ubuntu 20.04, SUSE 15, Fedora and
#                          newer) and the GTK 3 desktop libraries
# EPDB_BUILD=<folder> chooses a build. For RHEL there are also RPMs.
KERNEL=$(uname -s)
MACHINE=$(uname -m)
if [ "${KERNEL}" != "Linux" ]; then
    echo "ERROR: This package is for Linux, this system is ${KERNEL}"
    exit 1
fi
if [ "${MACHINE}" != "x86_64" ]; then
    echo "ERROR: The programs are built for x86_64 (64-bit Intel and AMD), this machine is ${MACHINE}"
    exit 1
fi

OS_ID=unknown; OS_LIKE=""; OS_VER=""; OS_NAME=Linux
if [ -f /etc/os-release ]; then
    OS_ID=$(. /etc/os-release; echo "${ID}")
    OS_LIKE=$(. /etc/os-release; echo "${ID_LIKE}")
    OS_VER=$(. /etc/os-release; echo "${VERSION_ID%%.*}")
    OS_NAME=$(. /etc/os-release; echo "${PRETTY_NAME:-${NAME}}")
fi
RHEL_VERSION=0
case " ${OS_ID} ${OS_LIKE} " in
    *" rhel "*|*" centos "*|*" ol "*|*" almalinux "*|*" rocky "*) if [ "${OS_ID}" != "fedora" ]; then RHEL_VERSION=${OS_VER:-0}; fi ;;
esac
# RHEL itself before os-release had ID=rhel
if [ ${RHEL_VERSION} -eq 0 ] && [ -f /etc/redhat-release ] && [ "${OS_ID}" != "fedora" ]; then
    RHEL_VERSION=$(sed -n 's/.*release \([0-9]*\).*/\1/p' /etc/redhat-release | head -1)
fi
case "${RHEL_VERSION}" in 8|9|10) ;; *) RHEL_VERSION=0 ;; esac

FIPS=$(cat /proc/sys/crypto/fips_enabled 2>/dev/null || echo 0)
GLIBC=$(getconf GNU_LIBC_VERSION 2>/dev/null | awk '{print $2}')
echo "System: ${OS_NAME}, kernel $(uname -r), ${MACHINE}, glibc ${GLIBC:-unknown}, FIPS mode ${FIPS}"

if [ -n "${EPDB_BUILD}" ]; then
    BUILD=${EPDB_BUILD}
elif [ ${RHEL_VERSION} -eq 10 ] || [ ${RHEL_VERSION} -eq 9 ]; then
    BUILD=rhel${RHEL_VERSION}
elif [ ${RHEL_VERSION} -eq 8 ]; then
    # 11/18/2026: A RHEL 8 host in FIPS mode gets Red Hat's FIPS
    # validated system OpenSSL 1.1.1k (no quantum-resistant users)
    if [ "${FIPS}" = "1" ] || [ ! -d rhel8_openssl35 ]; then BUILD=rhel8; else BUILD=rhel8_openssl35; fi
else
    BUILD=rhel8_openssl35
    # The generic build needs glibc 2.28 or later
    if [ -n "${GLIBC}" ]; then
        if [ "$(printf '%s\n%s\n' 2.28 "${GLIBC}" | sort -V | head -1)" != "2.28" ]; then
            echo "ERROR: glibc ${GLIBC} is too old, the programs need glibc 2.28 or later"
            exit 1
        fi
    fi
    if [ "${FIPS}" = "1" ]; then
        # 12/18/2026: FIPS mode is opt-in, so the generic build runs here
        # outside FIPS mode; it has no FIPS provider for --fips/EPDB_FIPS=1
        echo "WARNING: The host is in FIPS mode, but only the RHEL builds use a FIPS validated OpenSSL. The generic build"
        echo "         runs outside FIPS mode (FIPS mode is opt-in) and has no FIPS provider for --fips or EPDB_FIPS=1."
    fi
fi
if [ ${RHEL_VERSION} -eq 8 ] && [ "${FIPS}" = "1" ] && [ "${BUILD}" = "rhel8_openssl35" ]; then
    echo "ERROR: This host is in FIPS mode, use the rhel8 build (RHEL 8 system OpenSSL, FIPS validated)"
    exit 1
fi
case "${BUILD}" in
    rhel8_openssl35) if [ ${RHEL_VERSION} -eq 0 ]; then echo "Using the generic Linux build (${BUILD}: OpenSSL 3.5 LTS built in)";
                     else echo "Using the ${BUILD} build (OpenSSL 3.5 LTS built in)"; fi ;;
    rhel8) echo "Using the rhel8 build (RHEL 8 system OpenSSL 1.1.1k, FIPS validated)" ;;
    *) echo "Using the ${BUILD} build (the system OpenSSL)" ;;
esac

if [ ! -f ${BUILD}/encrypted_password_database ] || [ ! -f ${BUILD}/epdb_auth_tool ]; then
    echo "ERROR: Missing ${BUILD} binaries, run this script from the unpacked package directory"
    exit 1
fi

# Report system libraries the binaries need that are not installed
missing=$(ldd ${BUILD}/encrypted_password_database ${BUILD}/epdb_auth_tool 2>/dev/null | grep 'not found' | awk '{ print $1 }' | sort -u)
if [ "${missing}" != "" ]; then
    echo "WARNING: Missing system libraries:"
    for lib in ${missing}; do echo "    ${lib}"; done
    echo "Install the packages that provide them, for example:"
    if [ ${RHEL_VERSION} -eq 10 ]; then
        echo "    sudo dnf install gtk3 pcre2-utf32 libXxf86vm libSM libICE"
    elif [ ${RHEL_VERSION} -ne 0 ]; then
        echo "    sudo dnf install gtk3 webkit2gtk3 pcre2-utf32 libXxf86vm libSM libXtst"
    elif command -v apt-get >/dev/null 2>&1; then
        echo "    sudo apt-get install libgtk-3-0 libxxf86vm1 libsm6 libxtst6 libwayland-client0 libxkbcommon0"
    elif command -v zypper >/dev/null 2>&1; then
        echo "    sudo zypper install libgtk-3-0 libXxf86vm1 libSM6 libXtst6"
    elif command -v pacman >/dev/null 2>&1; then
        echo "    sudo pacman -S gtk3 libxxf86vm libsm libxtst"
    else
        echo "    sudo dnf install gtk3 libXxf86vm libSM libXtst"
    fi
fi

if [ ! -d ${HOME}/.encrypted_password_database ]; then
    mkdir -pv ${HOME}/.encrypted_password_database/{bin,backups,certs,data,docs,keys,logs}
    chmod -R 700  ${HOME}/.encrypted_password_database
fi

if [ ! -d ${HOME}/.encrypted_password_database ]; then
    echo "ERROR: Could not make directory ${HOME}/.encrypted_password_database"
    exit 1
fi

echo "Installing program files"
if [ ! -d ${HOME}/.encrypted_password_database/bin ]; then mkdir -pv  ${HOME}/.encrypted_password_database/bin; fi
/bin/cp -fv ${BUILD}/encrypted_password_database ${HOME}/.encrypted_password_database/bin/.
chmod 755 ${HOME}/.encrypted_password_database/bin/encrypted_password_database

if [ ! -f ${HOME}/.encrypted_password_database/bin/encrypted_password_database ]; then
    echo "ERROR: Missing binary for application ${HOME}/.encrypted_password_database/bin/encrypted_password_database"
    exit 1
fi

/bin/cp -fv ${BUILD}/epdb_auth_tool ${HOME}/.encrypted_password_database/bin/.
chmod 755 ${HOME}/.encrypted_password_database/bin/epdb_auth_tool

if [ ! -f ${HOME}/.encrypted_password_database/bin/epdb_auth_tool ]; then
    echo "ERROR: Missing binary for application ${HOME}/.encrypted_password_database/bin/epdb_auth_tool"
    exit 1
fi

# 11/27/2026: fcrypt, fdecrypt and fmigrate (file encryption), the fcrypt
# release that EPDB bundles, built for the same RHEL release and OpenSSL
for p in fcrypt fdecrypt fmigrate; do
    if [ -f ${BUILD}/${p} ]; then
	/bin/cp -fv ${BUILD}/${p} ${HOME}/.encrypted_password_database/bin/.
	chmod 755 ${HOME}/.encrypted_password_database/bin/${p}
    fi
done

echo "Installing Desktop files"
/bin/mkdir -pv ${HOME}/.local/share/applications
/bin/mkdir -pv ${HOME}/.local/share/icons
/bin/cp -fpv common/encrypted_password_database.desktop ${HOME}/.local/share/applications
chmod 755 ${HOME}/.local/share/applications/encrypted_password_database.desktop
/bin/cp -fv common/encrypted_password_database.png ${HOME}/.local/share/icons/.
chmod 644 ${HOME}/.local/share/icons/encrypted_password_database.png
# 10/27/2026: Icons at every size for the desktop icon theme
if [ -d common/icons ]; then
    for f in common/icons/*x*.png; do
	n=$(basename ${f} .png)
	/bin/mkdir -p ${HOME}/.local/share/icons/hicolor/${n}/apps
	/bin/cp -f ${f} ${HOME}/.local/share/icons/hicolor/${n}/apps/encrypted_password_database.png
    done
    /bin/mkdir -p ${HOME}/.local/share/icons/hicolor/scalable/apps
    /bin/cp -f common/icons/scalable.svg ${HOME}/.local/share/icons/hicolor/scalable/apps/encrypted_password_database.svg
    # 10/27/2026: The desktop rereads the icon theme when its folder changes
    touch ${HOME}/.local/share/icons/hicolor 2>/dev/null
    # Refresh the icon cache only if there is one: a new cache in the
    # user's folder would hide icons other programs add later
    if [ -f ${HOME}/.local/share/icons/hicolor/icon-theme.cache ]; then
        command -v gtk-update-icon-cache >/dev/null 2>&1 && gtk-update-icon-cache -q -t ${HOME}/.local/share/icons/hicolor 2>/dev/null
    fi
fi
sed -i s,'${HOME}',"${HOME}",g ${HOME}/.local/share/applications/encrypted_password_database.desktop
# 10/27/2026: Older installs named the icon by its file path, which kept
# the old icon in the task bar. The new .desktop file uses the themed
# icon name and StartupWMClass, and the old icon file is replaced above.
command -v update-desktop-database >/dev/null 2>&1 && update-desktop-database -q ${HOME}/.local/share/applications 2>/dev/null

if [ -d ${HOME}/Desktop ]; then
    /bin/cp -fpv ${HOME}/.local/share/applications/encrypted_password_database.desktop ${HOME}/Desktop/.
fi

# 10/26/2026: Smart card (DoD CAC, PIV, YubiKey) support uses OpenSC.
# 11/27/2026: The programs look for its module in the usual places of
# each distribution.
SC_FOUND=""
for m in /usr/lib64/opensc-pkcs11.so /usr/lib64/pkcs11/opensc-pkcs11.so \
         /usr/lib/x86_64-linux-gnu/opensc-pkcs11.so /usr/lib/x86_64-linux-gnu/pkcs11/opensc-pkcs11.so \
         /usr/lib/opensc-pkcs11.so /usr/lib/pkcs11/opensc-pkcs11.so; do
    if [ -f ${m} ]; then SC_FOUND=${m}; break; fi
done
if [ -z "${SC_FOUND}" ]; then
    echo "NOTE: For smart cards install OpenSC and start pcscd:"
    if command -v apt-get >/dev/null 2>&1; then
        echo "    sudo apt-get install opensc pcscd"
    elif command -v zypper >/dev/null 2>&1; then
        echo "    sudo zypper install opensc pcsc-lite pcsc-ccid"
    elif command -v pacman >/dev/null 2>&1; then
        echo "    sudo pacman -S opensc pcsclite ccid"
    else
        echo "    sudo dnf install opensc pcsc-lite pcsc-lite-ccid"
    fi
    echo "    sudo systemctl enable --now pcscd"
else
    echo "Smart card module: ${SC_FOUND}"
fi
if [ -f smartcard_list.sh ]; then
    /bin/cp -fv smartcard_list.sh ${HOME}/.encrypted_password_database/bin/.
    chmod 755 ${HOME}/.encrypted_password_database/bin/smartcard_list.sh
fi

# 11/26/2026: The help pages for Help > Help Contents (docs/help in the
# package). Not in docs/: that is the user's default document folder.
if [ -f docs/help/index.html ]; then
    echo "Installing the help pages"
    /bin/rm -rf ${HOME}/.encrypted_password_database/help
    /bin/mkdir -p ${HOME}/.encrypted_password_database/help
    /bin/cp -fr docs/help/. ${HOME}/.encrypted_password_database/help/
    chmod -R u=rwX,go= ${HOME}/.encrypted_password_database/help
fi

echo "Install complete"
exit 0;
