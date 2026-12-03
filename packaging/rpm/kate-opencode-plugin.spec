Name:           kate-opencode-plugin
Version:        0.1.0
Release:        1%{?dist}
Summary:        KTextEditor plugin that brings OpenCode into Kate
License:        GPL-2.0-or-later
URL:            https://github.com/spivanatalie64/kate-opencode-plugin
Source0:        %{name}-%{version}.tar.gz

# Fedora names for the Qt6/KF6 development packages. They cannot be confirmed
# on this build host — Arch keeps no rpm database — so build-rpm.sh passes
# --nodeps and says so. Runtime dependencies do not need guessing: rpm's own
# ELF dependency generator turns the .so's DT_NEEDED into soname Requires at
# package time, which `rpm -qp --requires` then shows.
BuildRequires:  cmake
BuildRequires:  gcc-c++
BuildRequires:  qt6-qtbase-devel
BuildRequires:  kf6-ktexteditor-devel
BuildRequires:  kf6-kcoreaddons-devel
BuildRequires:  kf6-ki18n-devel

%description
A KTextEditor plugin for Kate that lists the OpenCode sessions for the
directory of the active document, creates a session, sends a prompt and prints
the reply, using the service registration the opencode CLI already writes.

Replies are polled rather than streamed, and agent edits are not written back
into the buffer. See the README for the full scope of this version.

%prep
%setup -q

%build
cmake -S . -B build \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=%{_prefix} \
    -DCMAKE_INSTALL_LIBDIR=%{_libdir}
cmake --build build -j"$(nproc)"

%install
DESTDIR=%{buildroot} cmake --install build

%files
%license LICENSE
%doc README.md
%{_libdir}/qt6/plugins/kf6/ktexteditor/kateopencodeplugin.so
%{_libdir}/qt6/plugins/kf6/ktexteditor/kateopencodeplugin.json
