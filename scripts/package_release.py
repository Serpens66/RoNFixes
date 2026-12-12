"""Package a staged RoNFixes install for manual or Steam Workshop distribution."""

import argparse
import configparser
import gzip
import hashlib
import io
from pathlib import Path
import re
import tarfile
import zipfile


def installed_files(root):
    starters = ("Start-RoNFixes.cmd", "Start-RoNFixes")
    files = {name: (root / name).read_bytes() for name in ("RoNFixes.ini", *starters)}
    dlls = sorted((root / "plugins").glob("*.dll"))
    if not dlls:
        raise ValueError("The staged add-on has no plugin DLLs")
    paths = [*dlls, *root.glob("Multiplayer*.ini")]
    paths.extend(path for path in (root / "docs").rglob("*") if path.is_file())
    for path in paths:
        files[path.relative_to(root).as_posix()] = path.read_bytes()
    licenses = root / "licenses"
    for path in licenses.rglob("*"):
        if path.is_file():
            files[f"licenses/RoNFixes/{path.relative_to(licenses).as_posix()}"] = path.read_bytes()
    return files


# The portable profile enables platform services as well as consumers. In a
# Workshop package the base profile stays in charge of all platform services.
BASE_OPTIONS = {
    "additive_mods", "game_restart", "local_mod_scripts", "local_mod_startup",
    "mod_observation", "mod_settings", "multiplayer_fingerprint", "multiplayer_mod_acquisition",
}


def workshop_files(root, version):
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

    lines = ["[package]", "format=1", "id=serp.ronfixes", f"version={version}",
             "game_build=14787288", "sdk_abi=1", "", "[plugins]"]
    lines.extend(f"{key}={value}" for key, value in plugins.items())
    if fixes:
        lines.extend(("", "[fixes]"))
        lines.extend(f"{key}={value}" for key, value in fixes.items())
    files = {"ronmodbase-workshop.ini": ("\r\n".join(lines) + "\r\n").encode("ascii")}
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


def archives(files):
    windows = io.BytesIO()
    with zipfile.ZipFile(windows, "w", compression=zipfile.ZIP_DEFLATED) as output:
        for name, data in sorted(files.items()):
            if name != "Start-RoNFixes":
                output.writestr(zipfile.ZipInfo(name, (1980, 1, 1, 0, 0, 0)), data, zipfile.ZIP_DEFLATED)
    linux = io.BytesIO()
    with gzip.GzipFile(fileobj=linux, mode="wb", mtime=0) as compressed:
        with tarfile.open(fileobj=compressed, mode="w") as output:
            for name, data in sorted(files.items()):
                if name == "Start-RoNFixes.cmd":
                    continue
                entry = tarfile.TarInfo(name)
                entry.mode = 0o755 if name == "Start-RoNFixes" else 0o644
                entry.size = len(data)
                output.addfile(entry, io.BytesIO(data))
    return windows.getvalue(), linux.getvalue()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--install-directory", type=Path, required=True)
    parser.add_argument("--version", required=True)
    output = parser.add_mutually_exclusive_group(required=True)
    output.add_argument("--output", type=Path, help="New directory for the two manual archives")
    output.add_argument("--workshop-dir", type=Path, help="New directory for the loose Workshop payload")
    args = parser.parse_args()
    if not re.fullmatch(r"[0-9]+(?:\.[0-9]+){2}", args.version):
        parser.error("--version must have three numeric components")
    destination = args.workshop_dir or args.output
    if destination.exists():
        parser.error("choose a new output directory")
    if args.workshop_dir:
        if len(args.version) > 80 or not re.fullmatch(r"(?:0|[1-9][0-9]*)(?:\.(?:0|[1-9][0-9]*)){2}", args.version):
            parser.error("--version for Workshop must be canonical SemVer")
        write_workshop(workshop_files(args.install_directory, args.version), args.workshop_dir)
        print(args.workshop_dir)
        return
    windows, linux = archives(installed_files(args.install_directory))
    release = f"RoNFixes-{args.version}"
    products = {f"{release}-Windows.zip": windows, f"{release}-Linux-Steam-Proton.tar.gz": linux}
    args.output.mkdir(parents=True, exist_ok=False)
    for name, data in products.items():
        (args.output / name).write_bytes(data)
    checksums = "".join(f"{hashlib.sha256(data).hexdigest()}  {name}\r\n" for name, data in products.items())
    (args.output / "SHA256SUMS.txt").write_bytes(checksums.encode("ascii"))
    print(args.output)


if __name__ == "__main__":
    main()
