"""Integration checks on owned fixture processes; never starts the game."""
import argparse
from pathlib import Path
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--bin", type=Path, required=True)
    parser.add_argument("--fixture-dir", type=Path)
    args = parser.parse_args()
    binary = args.bin.resolve()
    fixtures = args.fixture_dir.resolve() if args.fixture_dir else binary
    fixture = fixtures / "RoNFixesFixture.exe"
    probe = fixtures / "RoNFixesProbe.dll"
    production = binary / "RoNFixes.dll"
    launcher = binary / "RoNFixesLauncher.exe"
    with tempfile.TemporaryDirectory(prefix="RoNFixes-tests-") as temporary:
        root = Path(temporary)
        good = root / "fixture.ini"
        bad = root / "invalid.ini"
        good.write_bytes(b"[fixes]\r\nsetupwin_save_load=false\r\n")
        bad.write_bytes(b"[fixes]\r\nsetupwin_save_load=perhaps\r\n")
        missing = root / "missing-cache-companion.ini"
        missing.write_bytes(b"[fixes]\r\nsetupwin_save_load=false\r\nmultiplayer_cache_session_reset=true\r\n")
        cases = [("success-1", probe, good, 0), ("success-2", probe, good, 0),
                 ("unknown-build", production, good, 11),
                 ("invalid-config", probe, bad, 12), ("missing-cache-companion", probe, missing, 12)]
        for name, dll, config, expected in cases:
            log = root / (name + ".log")
            result = subprocess.run([str(launcher), "--game", str(fixture),
                                     "--dll", str(dll), "--config", str(config),
                                     "--log", str(log), "--", "space argument",
                                     'quote"argument', "trailing\\"],
                                    capture_output=True, text=True, timeout=40)
            evidence = log.read_text(encoding="utf-8")
            assert result.returncode == expected, (name, result.returncode, result.stdout, result.stderr, evidence)
            assert f"INITIALIZATION_STATUS={expected}" in evidence
            assert ("APPLICATION_RELEASED" in evidence) == (expected == 0)
            if expected == 0:
                assert "hooked result=77" in result.stdout
                assert "APPLICATION_EXIT=0" in evidence
            print(f"PASS {name}: status={expected}; entry released={expected == 0}")


if __name__ == "__main__":
    main()
