# Packaging

Three recipes, one source tarball. Every format builds from the same
`git archive` of the repository, so what ships in the Arch package, the `.deb`
and the `.rpm` is the same plugin source.

```sh
packaging/build-all.sh
```

| format | recipe | artifact |
|---|---|---|
| Arch | `arch/PKGBUILD`, built natively | `kate-opencode-plugin-0.1.0-1-x86_64.pkg.tar.zst` |
| Debian | `deb/control`, built on Debian in a container | `kate-opencode-plugin_0.1.0-1_amd64.deb` |
| RPM | `rpm/kate-opencode-plugin.spec`, built on Fedora in a container | `kate-opencode-plugin-0.1.0-1.fc45.x86_64.rpm` (+ `.fc45.src.rpm`, `-debuginfo`, `-debugsource`) |

Everything lands in `packaging/dist/`, which is gitignored.

Individually: `mkdist.sh`, `build-arch.sh`, `build-deb-in-container.sh`,
`build-rpm-in-container.sh` (each container script builds its image from a
`Dockerfile` on first run).

## Why the tarball excludes `packaging/`

`arch/PKGBUILD` pins a `sha256sums` entry for the source tarball. If the
tarball contained `packaging/`, editing that checksum would change the tarball,
which would invalidate the checksum — they could never agree. So the release
source is the plugin (CMakeLists, `src/`, LICENSE, README) and the packaging
stays in the repository, outside the archive. Packaging-only commits therefore
do not move the pinned hash.

`mkdist.sh` reads the version out of `CMakeLists.txt`, so the tarball name,
`pkgver`, the control file's `Version:` and the spec's `Version:` cannot drift
apart either.

## Why the deb and rpm are not built on this host

The obvious shortcut — build everything on Arch — does not work, and the
failure is not visible from the package metadata.

This host has Qt 6.12. A binary linked against it records the symbol version
nodes it used:

```
$ readelf --version-info build/kateopencodeplugin.so | grep -o 'Name: Qt_[0-9.]*'
Name: Qt_6
Name: Qt_6.12
```

Debian trixie ships Qt 6.8.2 (`dpkg -l libqt6core6t64`), and Fedora 45 tops out
at `Qt_6.11` — the highest symbol version node the Fedora-built binary asks
for, which `dnf` then accepts. Neither provides `Qt_6.12`. `dpkg` does not look
at symbol versions, so the Arch-built `.deb` **installs perfectly** on trixie —
and then Kate cannot load it:

```
$ ldd .../kf6/ktexteditor/kateopencodeplugin.so
.../libQt6Core.so.6: version `Qt_6.12' not found
 (required by .../kateopencodeplugin.so)
```

Fedora's `dnf` does check, and refuses at install time:

```
Problem: conflicting requests
  - nothing provides libQt6Core.so.6(Qt_6.12)(64bit) needed by
    kate-opencode-plugin-0.1.0-1.x86_64 from @commandline
```

So each package is built where it will be installed. The Arch package builds
natively; the deb builds in `debian:trixie` and the rpm in `fedora:latest`,
each with its own Qt6/KF6 development packages. The `Dockerfile`s are the
record of that build environment.

## Per-format notes

**Arch** — `depends()` is the built plugin's own `DT_NEEDED` list mapped to the
Arch package that owns each soname, found with `pacman -Qo`. Not guessed, not
just `ktexteditor`: the package installs on a system where Kate is not present
yet. `makepkg` strips the `.so`; the packaged copy was re-checked with the
loader harness afterwards.

**deb** — the install prefix is `/usr/lib/x86_64-linux-gnu/qt6/plugins`,
Debian's Qt plugin directory, confirmed against the trixie contents index
(where Debian's own `kate` package ships `katebuildplugin.so`). CMake's
`GNUInstallDirs` has no Debian triple to guess from when the build runs
elsewhere, so the path is passed in explicitly.

`Depends` is not typed in: `build-deb.sh` reads `DT_NEEDED` back off the staged
`.so` and maps every soname through `deb/shlibs.map` to a Debian package, and
stops if any soname is unmapped. Each mapping was looked up in the Debian
trixie (stable) amd64 contents index rather than assumed — the query is written
at the top of the map file. `dpkg-shlibdeps` could not be used for this: it
needs `shlibs` data from a dpkg-managed system, and Qt/KF6 here are
pacman-managed.

**rpm** — `BuildRequires` names follow Fedora's Qt6/KF6 `-devel` packaging and
are all present in Fedora rawhide (checked against the mdapi). They are
*verified* by rpmbuild during the container build; only a host with no rpm
database sets `RPM_NODEPS=1`. Runtime dependencies are not guessed at all:
rpm's ELF dependency generator turns `DT_NEEDED` into soname `Requires` at
package time, which is what `rpm -qp --requires` prints.

## Verification

- All three built; artifacts and their sha256 in `packaging/dist/`.
- Each packaged `.so` was extracted and run through a `QPluginLoader` +
  `KPluginFactory` harness: metadata intact (`Id kateopencodeplugin`, license,
  version) and `create<KTextEditor::Plugin>()` constructs `KateOpenCodePlugin`.
  This covers the stripped Arch binary as well.
- Install paths checked per format against where Kate scans on that distro:
  `/usr/lib/qt6/plugins/kf6/ktexteditor/` on Arch — the directory holding all
  36 of Kate's own plugins on this machine; Debian's contents index for
  `/usr/lib/x86_64-linux-gnu/qt6/plugins/kf6/ktexteditor/` — where Debian's
  `kate` package ships its own plugins; `%{_libdir}` on Fedora, where the
  `kate-plugins` package ships 35 plugins in the same directory.
- **The Debian-built `.deb` was installed on `debian:trixie-slim`** with kate:
  `apt-get check` clean, `ldd` on the installed `.so` shows no symbol-version
  errors, the install path is byte-identical to kate's own plugin directory,
  and Kate then ran offscreen and (with the plugin enabled) constructed the
  tool view — `Kate-MDI-ToolView-kateopencodeplugin-*` keys in the session
  file, empty error log.
- **The Fedora-built rpm was installed on `fedora:latest`** with kate: `dnf`
  resolves it (the auto-generated `Qt_6.11` requires exist there, unlike the
  cross-built version's `Qt_6.12`), and Kate ran the same discovery → enable →
  tool-view-construction pass with an empty error log.

Not done: `pacman -U` of the Arch package and `rpm -i`/`dnf install` of the rpm
on this host (both need root, which is not passwordless here). `pacman -U
--print` does accept the Arch package and resolves all of its `depends` without
needing to install anything; the install itself was exercised on Fedora
instead, and the Arch packaged `.so` passes the loader harness.
