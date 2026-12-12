"""Package Windows and Linux starters from a CMake-installed RoNFixes build."""

import argparse
import gzip
import hashlib
import io
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import tarfile
import tempfile


ROOT = Path(__file__).resolve().parents[1]
BUILD = "14787288"
GAME_HASH = "30478a44b577cb11ebcbbbf53d3e93ba02fd2aacf3bdefa6552c9b6449625079"
APPROVED_0_1_1 = {
    "RoNFixes.dll": "7b49e0c084f5759a2bf25e7c540499f61df8b606b2f5d42ce20ce626b0fd81fa",
    "RoNFixesLauncher.exe": "70a8e628a2c474b86a68de61caee0c7363b753436abecfa9ec1b580c733a7d10",
    "Validation.ini": "330176d8f2a7e87f350b3827924737c58c32bcaa16911806af83a57cc2fbe6f7",
}
BUILT_IN_PLUGINS = "built-in-plugins.txt"


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def approved_payload(source):
    manifest = json.loads((source / "manifest.json").read_text(encoding="utf-8-sig"))
    if manifest["game_sha256"] != GAME_HASH or manifest["version"] != "0.1.1":
        raise ValueError("The historical package targets a different game or release version")
    records = {record["name"]: record for record in manifest["files"]}
    payload = {}
    for name, expected_hash in APPROVED_0_1_1.items():
        data = (source / name).read_bytes()
        record = records[name]
        if sha256(data) != expected_hash or record["sha256"] != expected_hash or len(data) != record["bytes"]:
            raise ValueError(f"Approved historical payload mismatch: {name}")
        payload[name] = data
    return payload


def check_debug_paths(name, data):
    """Reject CodeView records that disclose a path from the build machine."""
    if len(data) < 64 or data[:2] != b"MZ":
        raise ValueError(f"Not a PE image: {name}")
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    optional = pe + 24
    if optional + 2 > len(data) or data[pe:pe + 4] != b"PE\0\0":
        raise ValueError(f"Invalid PE headers: {name}")
    machine, section_count = struct.unpack_from("<HH", data, pe + 4)
    optional_size = struct.unpack_from("<H", data, pe + 20)[0]
    if machine != 0x014C or struct.unpack_from("<H", data, optional)[0] != 0x010B:
        raise ValueError(f"Expected a Win32 PE image: {name}")
    if optional_size < 96 or optional + optional_size + section_count * 40 > len(data):
        raise ValueError(f"Truncated PE headers: {name}")
    count = struct.unpack_from("<I", data, optional + 92)[0]
    if count <= 6:
        return
    if optional_size < 96 + 7 * 8:
        raise ValueError(f"Truncated PE data directories: {name}")
    rva, size = struct.unpack_from("<II", data, optional + 96 + 6 * 8)
    if not rva and not size:
        return
    if not rva or not size or size % 28:
        raise ValueError(f"Invalid PE debug directory: {name}")
    debug = None
    sections = optional + optional_size
    for index in range(section_count):
        address, raw_size, file_offset = struct.unpack_from("<III", data, sections + index * 40 + 12)
        delta = rva - address
        if 0 <= delta and delta + size <= raw_size and file_offset + delta + size <= len(data):
            debug = file_offset + delta
            break
    if debug is None:
        raise ValueError(f"PE debug directory is outside its section: {name}")
    for entry in range(debug, debug + size, 28):
        kind, length, _, offset = struct.unpack_from("<IIII", data, entry + 12)
        if kind != 2:
            continue
        record = data[offset:offset + length]
        prefix = {b"RSDS": 24, b"NB10": 16}.get(record[:4])
        if offset + length > len(data) or prefix is None or b"\0" not in record[prefix:]:
            raise ValueError(f"Invalid CodeView record: {name}")
        path = record[prefix:].split(b"\0", 1)[0]
        if any(separator in path for separator in (b"/", b"\\", b":")):
            raise ValueError(f"{name} contains a PDB path. Rebuild with a filename-only /PDBALTPATH before packaging.")


def build_windows(files, version):
    windows = Path(os.environ["SystemRoot"])
    csc = windows / "Microsoft.NET" / "Framework64" / "v4.0.30319" / "csc.exe"
    source = ROOT / "scripts" / "windows" / "PortableStarter.cs"
    with tempfile.TemporaryDirectory(prefix="ronfixes-windows-") as staging:
        directory = Path(staging)
        executable = directory / "Start-RoNFixes.exe"
        version_source = directory / "ReleaseVersion.cs"
        version_source.write_text(f'[assembly: System.Reflection.AssemblyVersion("{version}.0")]\r\n', encoding="ascii", newline="")
        resources = []
        for name, data in sorted(files.items()):
            path = directory / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
            resources.append(f"/resource:{path},RoNFixes/{name}")
        subprocess.run([
            str(csc), "/nologo", "/target:winexe", "/platform:anycpu", "/codepage:65001",
            "/optimize+", "/reference:System.Windows.Forms.dll", f"/out:{executable}",
            *resources, str(source), str(version_source),
        ], check=True)
        return executable.read_bytes()


def build_tar(files, release):
    result = io.BytesIO()
    with gzip.GzipFile(fileobj=result, mode="wb", mtime=0) as compressed:
        with tarfile.open(fileobj=compressed, mode="w") as archive:
            for name, data in sorted(files.items()):
                entry = tarfile.TarInfo(f"{release}/{name}")
                entry.mode = 0o755 if name == "Start-RoNFixes" else 0o644
                entry.size = len(data)
                archive.addfile(entry, io.BytesIO(data))
    return result.getvalue()


def linux_executable(path):
    data = path.read_bytes()
    if len(data) < 64 or data[:6] != b"\x7fELF\x02\x01" or struct.unpack_from("<HH", data, 16) != (2, 62):
        raise ValueError("The Linux starter must be an x86-64 ELF executable")
    program_headers = struct.unpack_from("<Q", data, 32)[0]
    header_size, count = struct.unpack_from("<HH", data, 54)
    end = program_headers + count * header_size
    if header_size != 56 or end > len(data):
        raise ValueError("Invalid ELF program header table")
    segments = {
        struct.unpack_from("<I", data, offset)[0]
        for offset in range(program_headers, end, header_size)
    }
    if 1 not in segments or segments.intersection({2, 3}):
        raise ValueError("The Linux starter must be statically linked")
    return data


def release_files(install, config, version, historical=None):
    if historical is None:
        config = config or install / "RoNFixes.ini"
        payload = {
            "RoNFixes.dll": (install / "RoNFixes.dll").read_bytes(),
            "RoNFixesLauncher.exe": (install / "RoNFixesLauncher.exe").read_bytes(),
            "Validation.ini": config.read_bytes(),
            "AllesAus.ini": (install / "AllesAus.ini").read_bytes(),
            "Modding.ini": (install / "Modding.ini").read_bytes(),
            "RoNFixesMods.exe": (install / "RoNFixesMods.exe").read_bytes(),
            "docs/Mod_Packages.md": (install / "docs" / "Mod_Packages.md").read_bytes(),
            "docs/Mod_Observation.md": (install / "docs" / "Mod_Observation.md").read_bytes(),
            "docs/Additive_Mods.md": (install / "docs" / "Additive_Mods.md").read_bytes(),
            "include/RoNFixes/mod_events.h": (install / "include" / "RoNFixes" / "mod_events.h").read_bytes(),
            "include/RoNFixes/feature_status.h": (install / "include" / "RoNFixes" / "feature_status.h").read_bytes(),
            "include/RoNFixes/camera_zoom.h": (install / "include" / "RoNFixes" / "camera_zoom.h").read_bytes(),
            "include/RoNFixes/plugins.h": (install / "include" / "RoNFixes" / "plugins.h").read_bytes(),
            "examples/query_feature.c": (install / "examples" / "query_feature.c").read_bytes(),
        }
        inventory = (install / BUILT_IN_PLUGINS).read_bytes()
        names = inventory.decode("ascii").splitlines()
        if not names or len(set(names)) != len(names) or any(
                not re.fullmatch(r"[a-z0-9_]+\.dll", name) for name in names):
            raise ValueError(f"Invalid plugin inventory: {BUILT_IN_PLUGINS}")
        payload[BUILT_IN_PLUGINS] = inventory
        for plugin in names:
            name = f"plugins/{plugin}"
            data = (install / name).read_bytes()
            check_debug_paths(name, data)
            payload[name] = data
        examples = install / "examples" / "mod-packages"
        payload.update({path.relative_to(install).as_posix(): path.read_bytes()
                        for path in examples.rglob("*") if path.is_file()})
        check_debug_paths("RoNFixesMods.exe", payload["RoNFixesMods.exe"])
        instructions = (ROOT / "docs" / "Portable_Release.md").read_bytes()
    else:
        payload = approved_payload(historical)
        instructions = (ROOT / "docs" / "Multiplayer_Release_0.1.1.md").read_bytes()
    for name in ("RoNFixes.dll", "RoNFixesLauncher.exe"):
        check_debug_paths(name, payload[name])
    manifest = {
        "version": version,
        "steam_app_id": "287450",
        "steam_build_id": BUILD,
        "game_sha256": GAME_HASH,
        "files": [
            {"name": name, "sha256": sha256(data), "bytes": len(data)}
            for name, data in payload.items()
        ],
    }
    common = {
        **payload,
        "manifest.json": json.dumps(manifest, indent=2).replace("\n", "\r\n").encode("utf-8") + b"\r\n",
        "README.md": instructions,
        "LICENSE": (install / "LICENSE").read_bytes(),
        "licenses/Versions.md": (ROOT / "third_party" / "Versions.md").read_bytes(),
    }
    for name in ("SafetyHook", "Zydis", "Zycore"):
        common[f"licenses/{name}.txt"] = (install / "licenses" / f"{name}-LICENSE").read_bytes()
    return common


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--install-directory", type=Path, required=True, help="A CMake install containing runtime and license files.")
    parser.add_argument("--config", type=Path, help="Override RoNFixes.ini with an explicit release profile.")
    parser.add_argument("--version", required=True, help="Three numeric version components, for example 0.2.0.")
    parser.add_argument("--linux-starter", type=Path, required=True)
    parser.add_argument("--go-root", type=Path, required=True)
    parser.add_argument("--output", type=Path, help="A new output directory.")
    parser.add_argument("--historical-payload", type=Path, help="Verify explicit historical 0.1.1 artifacts before repackaging.")
    args = parser.parse_args()
    if not re.fullmatch(r"[0-9]{1,5}(?:\.[0-9]{1,5}){2}", args.version) or any(int(part) >= 65535 for part in args.version.split(".")):
        parser.error("--version must have three numeric components below 65535")
    if args.historical_payload and (args.version != "0.1.1" or args.config):
        parser.error("--historical-payload is only available for the original 0.1.1 configuration")
    release = f"RoNFixes-Multiplayer-{args.version}"
    output = args.output or ROOT / "out" / f"release-multiplayer-{args.version}-portable"
    if output.exists():
        parser.error("choose a new output directory")
    common = release_files(args.install_directory, args.config, args.version, args.historical_payload)
    proton_instructions = (ROOT / "docs" / "Linux_Steam_Proton.md").read_bytes()
    linux = {
        **common,
        "Start-RoNFixes": linux_executable(args.linux_starter),
        "Linux-Steam-Proton.md": proton_instructions,
        "licenses/Go.txt": (args.go_root / "LICENSE").read_bytes(),
        "licenses/Go-PATENTS.txt": (args.go_root / "PATENTS").read_bytes(),
    }
    windows = build_windows({
        **common,
        "Start-RoNFixesRelease.ps1": (ROOT / "scripts" / "windows" / "Start-RoNFixesRelease.ps1").read_bytes(),
    }, args.version)
    products = {
        f"{release}-Windows11.exe": windows,
        f"{release}-Linux-Steam-Proton.tar.gz": build_tar(linux, release),
    }
    output.mkdir(parents=True, exist_ok=False)
    for name, data in products.items():
        (output / name).write_bytes(data)
    checksums = "".join(f"{sha256(data)}  {name}\r\n" for name, data in products.items())
    (output / "SHA256SUMS.txt").write_bytes(checksums.encode("ascii"))
    print(output)


if __name__ == "__main__":
    main()
