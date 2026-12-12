"""Build Windows and Linux RoNFixes add-on archives from a clean CMake installation."""

import argparse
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
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    if not re.fullmatch(r"[0-9]+(?:\.[0-9]+){2}", args.version):
        parser.error("--version must have three numeric components")
    if args.output.exists():
        parser.error("choose a new output directory")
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
