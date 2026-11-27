#!/bin/bash
# Installer for the Encrypted Password Database RHEL binaries package.
# Run it from the top directory of the unpacked package. It installs
# to your user account (${HOME}/.encrypted_password_database), no root
# access needed. Supports RHEL 8, 9 and 10.

echo "Installing Encrypted Password Database for Linux"

cd $(dirname $0)

RHEL_VERSION=0

# Check for rhel8
/bin/cat /etc/redhat-release 2>/dev/null | grep -i Ootpa >/dev/null 2>&1
if [ $? -eq 0 ]; then RHEL_VERSION=8; fi

# Check for rhel9
/bin/cat /etc/redhat-release 2>/dev/null | grep -i Plow >/dev/null 2>&1
if [ $? -eq 0 ]; then RHEL_VERSION=9; fi

# Check for rhel10
/bin/cat /etc/redhat-release 2>/dev/null | grep -i Coughlan >/dev/null 2>&1
if [ $? -eq 0 ]; then RHEL_VERSION=10; fi

# RHEL rebuilds (Rocky, AlmaLinux) use other code names
if [ ${RHEL_VERSION} -eq 0 ] && [ -f /etc/os-release ]; then
    RHEL_VERSION=$(. /etc/os-release; echo "${ID_LIKE} ${ID}" | grep -qw rhel && echo ${VERSION_ID%%.*})
    if [ -z "${RHEL_VERSION}" ]; then RHEL_VERSION=0; fi
fi

if [ ${RHEL_VERSION} -eq 0 ]; then
   echo "ERROR: Could not detect Red Hat release version"
   exit 1
fi

if [ ${RHEL_VERSION} -lt 8 ] || [ ${RHEL_VERSION} -gt 10 ]; then
    echo "ERROR: Red Hat version ${RHEL_VERSION} is not supported for this release, RHEL 8, 9 and 10 only"
    exit 1
fi

echo "Red Hat version ${RHEL_VERSION}"

# 11/18/2026: RHEL 8 has two builds. A host in FIPS mode gets rhel8 (RHEL 8's
# system OpenSSL 1.1.1k, FIPS validated by Red Hat, no quantum-resistant
# users); other hosts get rhel8_openssl35 (OpenSSL 3.5 LTS built in, with
# ML-KEM-1024 quantum-resistant users). EPDB_BUILD=rhel8 or
# EPDB_BUILD=rhel8_openssl35 chooses one.
BUILD=rhel${RHEL_VERSION}
FIPS=$(cat /proc/sys/crypto/fips_enabled 2>/dev/null || echo 0)
if [ ${RHEL_VERSION} -eq 8 ]; then
    if [ -n "${EPDB_BUILD}" ]; then BUILD=${EPDB_BUILD}
    elif [ "${FIPS}" != "1" ] && [ -d rhel8_openssl35 ]; then BUILD=rhel8_openssl35; fi
    if [ "${FIPS}" = "1" ] && [ "${BUILD}" = "rhel8_openssl35" ]; then
        echo "ERROR: This host is in FIPS mode, use the rhel8 build (RHEL 8 system OpenSSL, FIPS validated)"
        exit 1
    fi
    echo "Using the ${BUILD} build (host FIPS mode: ${FIPS})"
fi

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
    else
        echo "    sudo dnf install gtk3 webkit2gtk3 pcre2-utf32 libXxf86vm libSM libXtst"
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

# 10/26/2026: Smart card (DoD CAC, PIV, YubiKey) support uses OpenSC
if [ ! -f /usr/lib64/opensc-pkcs11.so ]; then
    echo "NOTE: For smart cards install OpenSC and start pcscd:"
    echo "    sudo dnf install opensc pcsc-lite pcsc-lite-ccid"
    echo "    sudo systemctl enable --now pcscd"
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
