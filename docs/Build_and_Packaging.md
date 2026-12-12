[English](#english) · [Deutsch](#deutsch)

<a name="english"></a>

# Build and package RoNFixes

## Build and test on Windows

Install Visual Studio 2022 Build Tools with the x86 C++ tools and Windows SDK, CMake 3.28 or newer, and Git. CMake fetches the pinned [dependencies](../third_party/Versions.md#english). Run these commands from the repository root in PowerShell.

~~~powershell
cmake --preset windows-x86
cmake --build --preset windows-x86
ctest --preset windows-x86 --parallel 1
cmake --install build/windows-x86 --config RelWithDebInfo --prefix out/experimental
~~~

The binaries are written to `build/windows-x86/bin/RelWithDebInfo`. The install step stages the host DLL, launcher, shipped plugin DLLs, configuration, documentation and licenses under the chosen prefix. The Steam game directory is unaffected.

The build and standard tests work without game files. To run the optional Python tests, pass `-DRONFIXES_PYTHON="C:/path/to/python.exe"` to the configure step. To test against your own matching Steam installation or separately obtained native fixtures, see the [test profiles](Validation.md#test-profiles).

## Launcher options

The Win32 launcher requires `--game` followed by the path to the supported `riseofnations.exe`. It checks the game identity and waits for successful initialization before resuming the process. [Windows start example](../README.md#start-on-windows).

| Option | Default path relative to the launcher |
| --- | --- |
| `--dll` | `RoNFixes.dll` |
| `--config` | `RoNFixes.ini` |
| `--log` | `logs/RoNFixes.log` |

Edit the switches under `[fixes]` in the selected INI and restart through the launcher. See the [fix catalog](Fix_Catalog.md#english) for dependencies and the [diagnostics guide](Multiplayer_Diagnostics.md#english) for lobby logging.

## Build portable packages

After installing to `out/experimental`, use Python and Go 1.24 or newer. In a separate PowerShell session from the repository root, build the static Linux starter.

~~~powershell
Push-Location scripts/proton
try {
    $env:GOOS = 'linux'
    $env:GOARCH = 'amd64'
    $env:CGO_ENABLED = '0'
    go build -trimpath -buildvcs=false -o ../../out/Start-RoNFixes .
} finally {
    Pop-Location
}
~~~

Create a Windows self-extracting starter and a Linux Steam/Proton archive from the same install stage.

~~~powershell
python scripts/package_multiplayer_release.py --install-directory out/experimental --version 0.2.0 --linux-starter out/Start-RoNFixes --go-root (go env GOROOT)
~~~

Set `--version` to the release version. The packager writes both packages and a `SHA256SUMS.txt` to a new directory under `out/`. It ships the DLLs listed in the install's `built-in-plugins.txt` and verifies that each is present. It uses the installed standard profile by default. Supply `--config` with an explicit INI path to package a different profile.

---

<a name="deutsch"></a>

# RoNFixes bauen und paketieren

## Unter Windows bauen und testen

Installiere die Visual Studio 2022 Build Tools mit x86-C++-Werkzeugen und Windows-SDK, CMake ab 3.28 und Git. CMake ruft die festgeschriebenen [Abhängigkeiten](../third_party/Versions.md#deutsch) ab. Führe diese Befehle in PowerShell aus dem Repo-Stamm aus.

~~~powershell
cmake --preset windows-x86
cmake --build --preset windows-x86
ctest --preset windows-x86 --parallel 1
cmake --install build/windows-x86 --config RelWithDebInfo --prefix out/experimental
~~~

Die Binärdateien landen in `build/windows-x86/bin/RelWithDebInfo`. Der Installationsschritt legt Host-DLL, Launcher, mitgelieferte Plugin-DLLs, Konfiguration, Dokumentation und Lizenzen im gewählten Ausgabeverzeichnis ab. Die Steam-Spielinstallation bleibt unberührt.

Der Build und die Standardtests funktionieren ohne Spieldateien. Für die optionalen Python-Tests gib bei der Konfiguration `-DRONFIXES_PYTHON="C:/Pfad/zu/python.exe"` an. Die [Prüfprofile](Validation.md#prüfprofile) erklären, wie du mit deiner passenden Steam-Installation oder separat vorliegenden nativen Testdaten prüfst.

## Launcher-Optionen

Der Win32-Launcher benötigt `--game` mit dem Pfad zur unterstützten `riseofnations.exe`. Er prüft die Spielidentität und setzt den Prozess nach erfolgreicher Initialisierung fort. [Startbeispiel für Windows](../README.md#windows-starten).

| Option | Standardpfad relativ zum Launcher |
| --- | --- |
| `--dll` | `RoNFixes.dll` |
| `--config` | `RoNFixes.ini` |
| `--log` | `logs/RoNFixes.log` |

Ändere die Schalter unter `[fixes]` in der gewählten INI und starte das Spiel über den Launcher neu. Der [Fix-Katalog](Fix_Catalog.md#deutsch) beschreibt die Abhängigkeiten, die [Diagnoseanleitung](Multiplayer_Diagnostics.md#deutsch) das Lobby-Protokoll.

## Portable Pakete bauen

Nach der Installation in `out/experimental` brauchst du Python und Go ab 1.24. Baue den statisch gelinkten Linux-Starter in einer separaten PowerShell-Sitzung aus dem Repo-Stamm.

~~~powershell
Push-Location scripts/proton
try {
    $env:GOOS = 'linux'
    $env:GOARCH = 'amd64'
    $env:CGO_ENABLED = '0'
    go build -trimpath -buildvcs=false -o ../../out/Start-RoNFixes .
} finally {
    Pop-Location
}
~~~

Erstelle den selbstentpackenden Windows-Starter und das Archiv für Linux mit Steam und Proton aus derselben Installation.

~~~powershell
python scripts/package_multiplayer_release.py --install-directory out/experimental --version 0.2.0 --linux-starter out/Start-RoNFixes --go-root (go env GOROOT)
~~~

Gib mit `--version` die Release-Version an. Das Skript schreibt beide Pakete und die Datei `SHA256SUMS.txt` in einen neuen Ordner unter `out/`. Es prüft und verpackt alle DLLs aus der installierten Liste `built-in-plugins.txt`. Es verwendet standardmäßig das installierte Profil. Für ein anderes Profil gib mit `--config` den Pfad zur INI an.
