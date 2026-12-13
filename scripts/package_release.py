"""Package a staged RoNFixes install for manual or Steam Workshop distribution."""

import argparse
import configparser
import hashlib
import io
from pathlib import Path
import re
import zipfile


PACKAGE_ID = "serp.ronfixes"


# The original standalone profile sets host options as well as plug-in defaults.
# Both managed package types leave host options to the user's RONModBase profile.
BASE_OPTIONS = {
    "additive_mods", "game_restart", "local_mod_scripts", "local_mod_startup",
    "mod_observation", "mod_settings", "multiplayer_fingerprint", "multiplayer_mod_acquisition",
}


def native_files(root, version, *, local):
    profile = configparser.ConfigParser(interpolation=None, delimiters=("=",),
                                        empty_lines_in_values=False)
    profile.optionxform = str
    with (root / "RoNFixes.ini").open(encoding="utf-8-sig") as source:
        profile.read_file(source)
    if set(profile.sections()) != {"plugins", "fixes"} or profile.defaults():
        raise ValueError("Expected the installed RoNFixes profile with [plugins] and [fixes]")

    def options(section):
        entries = dict(profile[section])
        if any(not re.fullmatch(r"[a-z0-9_]{1,64}", key) or value not in {"true", "false"}
               for key, value in entries.items()):
            raise ValueError(f"Invalid option in [{section}]")
        return entries

    plugins = options("plugins")
    fixes = {key: value for key, value in options("fixes").items() if key not in BASE_OPTIONS}
    expected = {f"{key}.dll" for key in plugins}
    installed = {path.name: path for path in (root / "plugins").iterdir()}
    if not expected or expected != set(installed) or any(not path.is_file() for path in installed.values()):
        raise ValueError("Plugin inventory must match the installed RoNFixes profile exactly")

    lines = ["[package]", "format=1", f"id={PACKAGE_ID}", f"version={version}",
             "game_build=14787288", "sdk_abi=1"]
    if local:
        lines.extend(("name=RoNFixes", "github=Serpens66/RoNFixes"))
    lines.extend(("", "[plugins]"))
    lines.extend(f"{key}={value}" for key, value in plugins.items())
    if fixes:
        lines.extend(("", "[fixes]"))
        lines.extend(f"{key}={value}" for key, value in fixes.items())
    manifest = "ronmodbase-mod.ini" if local else "ronmodbase-workshop.ini"
    files = {manifest: ("\r\n".join(lines) + "\r\n").encode("ascii")}
    files.update({f"plugins/{name}": path.read_bytes() for name, path in installed.items()})
    licenses = root / "licenses"
    files.update({f"licenses/{path.relative_to(licenses).as_posix()}": path.read_bytes()
                  for path in licenses.rglob("*") if path.is_file()})
    if "licenses/RoNFixes-LICENSE.txt" not in files:
        raise ValueError("The staged add-on is missing the RoNFixes license")
    return files


def write_workshop(files, output):
    output.mkdir(parents=True, exist_ok=False)
    for name, data in files.items():
        path = output / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)


def archive(files):
    buffer = io.BytesIO()
    with zipfile.ZipFile(buffer, "w", compression=zipfile.ZIP_DEFLATED) as output:
        for name, data in sorted(files.items()):
            entry = zipfile.ZipInfo(f"{PACKAGE_ID}/{name}", (1980, 1, 1, 0, 0, 0))
            output.writestr(entry, data, zipfile.ZIP_DEFLATED)
    return buffer.getvalue()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--install-directory", type=Path, required=True)
    parser.add_argument("--version", required=True)
    output = parser.add_mutually_exclusive_group(required=True)
    output.add_argument("--output", type=Path, help="New directory for the portable add-on ZIP")
    output.add_argument("--workshop-dir", type=Path, help="New directory for the loose Workshop payload")
    args = parser.parse_args()
    if len(args.version) > 80 or not re.fullmatch(r"(?:0|[1-9][0-9]*)(?:\.(?:0|[1-9][0-9]*)){2}", args.version):
        parser.error("--version must be stable, canonical SemVer")
    destination = args.workshop_dir or args.output
    if destination.exists():
        parser.error("choose a new output directory")

    files = native_files(args.install_directory, args.version, local=args.output is not None)
    if args.workshop_dir:
        write_workshop(files, destination)
    else:
        root = args.install_directory
        files.update({path.relative_to(root).as_posix(): path.read_bytes()
                      for path in (root / "docs").rglob("*") if path.is_file()})
        contents = archive(files)
        name = f"RoNFixes-{args.version}.zip"
        destination.mkdir(parents=True, exist_ok=False)
        (destination / name).write_bytes(contents)
        checksum = f"{hashlib.sha256(contents).hexdigest()}  {name}\r\n"
        (destination / "SHA256SUMS.txt").write_bytes(checksum.encode("ascii"))
    print(destination)


if __name__ == "__main__":
    main()
