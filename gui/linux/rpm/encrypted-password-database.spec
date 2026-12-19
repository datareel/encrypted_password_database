# 11/27/2026: RPM of the Encrypted Password Database for RHEL 8, 9 and 10
# (and their rebuilds), made from the programs of the Linux binaries
# package by make_rpms.sh; nothing is compiled here. It installs for all
# users: the programs in /usr/bin, the help pages, the desktop file and
# the icons. Each user's databases, keys and settings stay in
# ~/.encrypted_password_database, as with linux_install.sh.
#
# Defined by make_rpms.sh:
#   pkgdir       the unpacked Linux binaries package
#   epdb_build   its build folder: rhel10, rhel9, rhel8_openssl35 or rhel8
#   epdb_version the release (2026.111)
#   epdb_fips    1 for the RHEL 8 FIPS package (the rhel8 build)

%global debug_package %{nil}
%global __strip /bin/true
%global _build_id_links none
%global _binary_payload w9.xzdio

%if 0%{?epdb_fips}
Name:           encrypted-password-database-fips
%else
Name:           encrypted-password-database
%endif
Version:        %{epdb_version}
Release:        1%{?dist}
Summary:        Encrypted storage of passwords and keys, with a GUI and a command line tool
License:        GPL-3.0-or-later AND LGPL-2.1-or-later
URL:            https://datareel.com/encrypted_password_database/
ExclusiveArch:  x86_64
%if 0%{?epdb_fips}
Provides:       encrypted-password-database = %{version}-%{release}
Conflicts:      encrypted-password-database
%else
Conflicts:      encrypted-password-database-fips
%endif
%if "%{epdb_build}" == "rhel9" || "%{epdb_build}" == "rhel10"
# The system OpenSSL must be 3.5 or later (ML-KEM-1024)
Requires:       openssl-libs >= 1:3.5.0
%endif
Recommends:     opensc
Recommends:     pcsc-lite

%description
The Encrypted Password Database stores authentication information in
AES-256 encrypted database files and gives it to people (the GUI) and to
scripts and services (epdb_auth_tool). A database opens with a password,
a key file, an RSA private key (PEM or OpenSSH) or a smart card (DoD
CAC, PIV), and RSA and smart card users can also be quantum-resistant
(ML-KEM-1024). fcrypt, fdecrypt and fmigrate encrypt files with the
same keys and cards. FIPS 140-3 mode is opt-in: --fips (in any position
on the command line), EPDB_FIPS=1 or FCRYPT_FIPS=1.
%if 0%{?epdb_fips}

This package holds the RHEL 8 build for hosts in FIPS mode: it uses Red
Hat's FIPS-validated system OpenSSL 1.1.1k (no quantum-resistant users),
which follows the host's FIPS mode.
%endif

%prep

%build

%install
B=%{pkgdir}/%{epdb_build}
install -d %{buildroot}%{_bindir}
install -m 755 $B/encrypted_password_database $B/epdb_auth_tool %{buildroot}%{_bindir}/
for p in fcrypt fdecrypt fmigrate; do
  if [ -f $B/$p ]; then install -m 755 $B/$p %{buildroot}%{_bindir}/; fi
done
install -m 755 %{pkgdir}/smartcard_list.sh %{buildroot}%{_bindir}/epdb_smartcard_list
install -d %{buildroot}%{_datadir}/applications
sed -e 's,^Exec=.*,Exec=%{_bindir}/encrypted_password_database,' -e '/^#!/d' \
  %{pkgdir}/common/encrypted_password_database.desktop > %{buildroot}%{_datadir}/applications/encrypted_password_database.desktop
chmod 644 %{buildroot}%{_datadir}/applications/encrypted_password_database.desktop
for f in %{pkgdir}/common/icons/*x*.png; do
  n=$(basename $f .png)
  install -d %{buildroot}%{_datadir}/icons/hicolor/$n/apps
  install -m 644 $f %{buildroot}%{_datadir}/icons/hicolor/$n/apps/encrypted_password_database.png
done
install -d %{buildroot}%{_datadir}/icons/hicolor/scalable/apps
install -m 644 %{pkgdir}/common/icons/scalable.svg %{buildroot}%{_datadir}/icons/hicolor/scalable/apps/encrypted_password_database.svg
# The GUI's Help Contents looks in /usr/bin/../share/encrypted_password_database/help
install -d %{buildroot}%{_datadir}/encrypted_password_database
cp -r %{pkgdir}/docs/help %{buildroot}%{_datadir}/encrypted_password_database/help
find %{buildroot}%{_datadir}/encrypted_password_database -type d -exec chmod 755 {} \;
find %{buildroot}%{_datadir}/encrypted_password_database -type f -exec chmod 644 {} \;
install -d %{buildroot}%{_docdir}/%{name} %{buildroot}%{_licensedir}/%{name}
for f in README.txt AGENTS.md CLAUDE.md GEMINI.md security_design.html fcrypt_README.txt; do
  if [ -f %{pkgdir}/docs/$f ]; then install -m 644 %{pkgdir}/docs/$f %{buildroot}%{_docdir}/%{name}/; fi
done
install -m 644 %{pkgdir}/docs/LICENSE %{buildroot}%{_licensedir}/%{name}/LICENSE
if [ -f %{pkgdir}/docs/fcrypt_LICENSE.txt ]; then
  install -m 644 %{pkgdir}/docs/fcrypt_LICENSE.txt %{buildroot}%{_licensedir}/%{name}/fcrypt_LICENSE.txt
fi

%post
touch --no-create %{_datadir}/icons/hicolor >/dev/null 2>&1 || :
update-desktop-database -q %{_datadir}/applications >/dev/null 2>&1 || :

%postun
touch --no-create %{_datadir}/icons/hicolor >/dev/null 2>&1 || :
update-desktop-database -q %{_datadir}/applications >/dev/null 2>&1 || :
if [ $1 -eq 0 ]; then
  gtk-update-icon-cache -q %{_datadir}/icons/hicolor >/dev/null 2>&1 || :
fi

%posttrans
gtk-update-icon-cache -q %{_datadir}/icons/hicolor >/dev/null 2>&1 || :

%files
%{_bindir}/encrypted_password_database
%{_bindir}/epdb_auth_tool
%{_bindir}/epdb_smartcard_list
%{?epdb_has_fcrypt:%{_bindir}/fcrypt}
%{?epdb_has_fcrypt:%{_bindir}/fdecrypt}
%{?epdb_has_fcrypt:%{_bindir}/fmigrate}
%{_datadir}/applications/encrypted_password_database.desktop
%{_datadir}/icons/hicolor/*/apps/encrypted_password_database.*
%{_datadir}/encrypted_password_database
%doc %{_docdir}/%{name}
%license %{_licensedir}/%{name}

%changelog
* Fri Nov 27 2026 DataReel Software Development <https://datareel.com/contact.php> - %{epdb_version}-1
- Release %{epdb_version}, see /usr/share/doc/%{name}/README.txt
