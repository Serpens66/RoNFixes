[English](#english) · [Deutsch](#deutsch)

<a name="english"></a>

# Build and package RoNFixes

Use the Win32 MSVC build tools, Windows SDK, CMake 3.28 or newer, Git and Python. Provide the matching [RONModBase](https://github.com/Serpens66/RONModBase) source checkout to build its SDK. Run the following in the RoNFixes source folder.

~~~powershell
cmake --preset windows-x86 '-DRONMODBASE_SOURCE_DIR=D:/source/RONModBase'
cmake --build --preset windows-x86
ctest --preset windows-x86 --parallel 1
cmake --install build/windows-x86 --config RelWithDebInfo --prefix out/add-on
python scripts/package_release.py --install-directory out/add-on --version 0.3.0 --output out/release
~~~

The staging directory contains the profiles, plugin DLLs, documentation and licenses. The packager creates one ZIP for Windows and Proton. Extract it under `patch-mods` in a RONModBase installation and enable it in the Mod Manager. [Test profiles](Validation.md#test-profiles).

To stage the loose Workshop payload from the same build, use `--workshop-dir` in place of `--output`.

~~~powershell
python scripts/package_release.py --install-directory out/add-on --version 0.3.0 --workshop-dir out/workshop
~~~

Upload the resulting folder using the [RONModBase Workshop guide](https://github.com/Serpens66/RONModBase/blob/main/docs/Workshop.md#author-a-native-package). The packager derives the native manifest from the standard RoNFixes profile and includes DLLs and licenses. Workshop subscribers start with the RONModBase profile.

---

<a name="deutsch"></a>

# RoNFixes bauen und paketieren

Verwende die Win32-MSVC-Werkzeuge, das Windows SDK, CMake ab 3.28, Git und Python. Gib den passenden [RONModBase](https://github.com/Serpens66/RONModBase)-Quellcheckout an, damit CMake dessen SDK baut. Führe die folgenden Befehle im RoNFixes-Quellordner aus.

~~~powershell
cmake --preset windows-x86 '-DRONMODBASE_SOURCE_DIR=D:/source/RONModBase'
cmake --build --preset windows-x86
ctest --preset windows-x86 --parallel 1
cmake --install build/windows-x86 --config RelWithDebInfo --prefix out/add-on
python scripts/package_release.py --install-directory out/add-on --version 0.3.0 --output out/release
~~~

Das Staging-Verzeichnis enthält Profile, Plugin-DLLs, Dokumentation und Lizenzen. Das Werkzeug erzeugt ein ZIP für Windows und Proton. Entpacke es dort in `patch-mods` und aktiviere es im Mod-Manager. [Testprofile](Validation.md#testprofile).

Für den Workshop-Paketordner verwende `--workshop-dir out/workshop` anstelle von `--output out/release`. Das Werkzeug erzeugt das Manifest aus dem RoNFixes-Standardprofil und kopiert die DLLs und Lizenzen. Wie du den Ordner hochlädst und testest, steht im [Workshop-Leitfaden](https://github.com/Serpens66/RONModBase/blob/main/docs/Workshop.md#native-pakete-erstellen). Abonnenten starten mit dem RONModBase-Profil.
