# 4Ray Diagnostic & ABI Tools

Standalone native Windows x64 utilities for verifying binary compatibility (ABI layout, exports, and vtables) and debugging runtime hangs or crashes in Metro Redux SDK targets.

## Prerequisites

- Visual Studio 2022 or Visual Studio 2026 (`x64 Native Tools Command Prompt`, `cl.exe`)
- Windows SDK (`dbghelp.lib`, `user32.lib`)
- A local copy of Metro Redux SDK binaries and matching .PDBs

## Building

Open an **x64 Native Tools Command Prompt** (or call `vcvars64.bat`) and run from the repository root (outputting build artifacts to a temporary directory outside the source tree is recommended):

```bat
mkdir build\tools
cl /nologo /EHsc /O2 /Fo:build\tools\ /Fe:build\tools\audit_abi.exe trunk\tools\audit_abi.cpp /link dbghelp.lib
cl /nologo /EHsc /O2 /Fo:build\tools\ /Fe:build\tools\dbg_hang.exe trunk\tools\dbg_hang.cpp /link dbghelp.lib user32.lib
cl /nologo /EHsc /O2 /Fo:build\tools\ /Fe:build\tools\resolve.exe trunk\tools\resolve.cpp /link dbghelp.lib
```

## Tools

### 1. `audit_abi` (`audit_abi.cpp`)

Compares an original reference DLL + PDB against a rebuilt DLL + PDB using PE export parsing and DbgHelp PDB symbol/type inspection:
- **Export table audit**: missing exports, code/data section mismatches, and data symbol size mismatches.
- **Vtable audit**: compares `.rdata` virtual function table slot symbols and counts between matching classes.
- **UDT layout audit**: compares struct/class total sizes and member field offsets/sizes.

**Usage:**
```bat
audit_abi.exe <orig.dll> <orig.pdb> <new.dll> <new.pdb>
```

**Example:**
```bat
build\tools\audit_abi.exe C:\path\to\SDKRedux\bin_x64\uCore_m_orig.dll C:\path\to\pdbs\uCore_m.pdb build\bin\x64\Release\uCore.dll build\bin\x64\Release\uCore.pdb
```

---

### 2. `dbg_hang` (`dbg_hang.cpp`)

Launches `uengine_m.exe` under configurable runtime or debug-loop modes, polls window responsiveness, optionally injects test clicks/keys or logs first-chance/unhandled exceptions, and dumps symbolized callstacks for all threads on timeout.

**Options:**
- `--sdk-dir <path>`: SDK root directory (falls back to `%METRO_SDK_DIR%`, or `.`)
- `--exe <path>`: Path to `uengine_m.exe` (default: `<sdk-dir>\bin_x64\uengine_m.exe`)
- `--cwd <path>`: Working directory for the launched process (default: `<sdk-dir>`)
- `--sym-path <path>`: DbgHelp symbol search path (default: `<sdk-dir>\bin_x64`)
- `--args "<args>"`: Custom launch arguments overriding the selected mode's default arguments
- `--mode <mode>`: `editor` (default), `editor_click`, `editor_dbg`, `game`, `game_key`
- `--wait <sec>`: Wait timeout in seconds before sampling threads (default: `20`)
- `-h`, `--help`: Print usage help

Positional `[mode] [wait_sec]` arguments are also accepted when no leading `-` flags are used.

**Examples:**
```bat
build\tools\dbg_hang.exe --sdk-dir C:\path\to\SDKRedux --mode editor --wait 25
build\tools\dbg_hang.exe --sdk-dir C:\path\to\SDKRedux --mode editor_dbg --wait 30
build\tools\dbg_hang.exe --exe C:\path\to\SDKRedux\bin_x64\uengine_m.exe --cwd C:\path\to\SDKRedux --args "-map 2034\000 -build_key 2034" --wait 15
```

---

### 3. `resolve` (`resolve.cpp`)

Resolves one or more hexadecimal RVAs against a PE binary or PDB file using DbgHelp and prints matching symbol names and source line numbers.

**Usage:**
```bat
resolve.exe <bin_or_pdb> <hex_rva>...
```

**Example:**
```bat
build\tools\resolve.exe build\bin\x64\Release\uCore.pdb 19DB6 1A116 26322
```
