# RoNFixes

- Start with [README](README.md) and the [fix catalog](docs/Fix_Catalog.md). The normal Win32 build and default tests must work from this repository alone.
- Document executable and DLL identities, hook-site bytes, register and stack assumptions, lifetime, and rollback in the public source or documentation. Verify the relevant original game path before changing a native contract.
- Use an explicit user-provided directory for optional tests against installed game binaries or extracted fixtures. Do not commit game binaries, extracted function bodies, test-session logs, or machine-specific paths.
- Use C++23 with the existing Win32 preset. Keep existing encodings and use CRLF for edited text files.
