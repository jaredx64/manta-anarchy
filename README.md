# Global Anarchy

Source for **Anarchy**, a multiplayer first-person shooter demo project, bundled together with the version of the
[Manta engine](https://github.com/jaredx64/manta-engine) it is built against.

This repository exists so the game can be read and built as a complete, self-contained example. It is a personal
learning/hobby project -- not a product, not officially supported, and not officially accepting/supporting contributions.

> ### ⚠️ Educational use only
>
> This repository is published for **educational and reference purposes only**. It is **not** in the public domain and
> is **not** licensed for commercial use.

### Contents

| Path | Description |
| --- | --- |
| `projects/anarchy/` | The game: runtime source, assets, shaders, build config |
| `source/` | The Manta engine, build system, and bootstrapper |
| `.manta/` | Bundled tooling (Ninja binaries, VS Code plugin, project template) |

The engine here is a **snapshot fork**, trimmed for this repository.

# Setup:

### 1. Prerequisites

| Requirement | Notes |
| --- | --- |
| A C++20 compiler | MSVC, LLVM/Clang, or GCC (see per-platform notes below) |
| Ninja | **Bundled** in `.manta/ninja-build`. Only needed manually if the bundled binary fails: https://github.com/ninja-build/ninja/releases |
| Git | To clone the repository |

Everything else the build needs (asset pipeline, shader compiler, code generation) is built from source in this
repository.

<details>
<summary><span>Windows</span></summary>

Install **either**:
- [Visual Studio 2022](https://visualstudio.microsoft.com/) with the *Desktop development with C++* workload (MSVC — the default toolchain), or
- [LLVM/Clang](https://github.com/llvm/llvm-project/releases) or MinGW-w64 (GCC), on your `PATH`

Graphics backends available: `opengl` (default), `d3d11`.

</details>

<details>
<summary><span>Linux</span></summary>

Install Clang or GCC with C++20 support, plus X11 development headers:
```
sudo apt install clang libx11-dev libxi-dev libasound2-dev
```

Graphics backend available: `opengl`.

</details>

<details>
<summary><span>MacOS</span></summary>

Install the Xcode Command Line Tools:
```
xcode-select --install
```

Graphics backend available: `opengl`. (Metal exists upstream but is not included in this snapshot.)

</details>

### 2. Cloning Repository
```
git clone https://github.com/jaredx64/anarchy
cd anarchy
```

### 3. Building + Running

Building, compiling, and running is driven by invoking the `boot` script at the repository root.

<details>
<summary><span>Windows</span></summary>

```
boot.bat -project=anarchy
```
Note: by default, boot.bat builds with MSVC (C++20). You can also pass `-toolchain=llvm` or `-toolchain=gnu` if you have LLVM or GNU installed.

If using MSVC, you may need to edit the generated `environment.json` -> `vcvars64` field to point to the appropriate location on your machine. Loading vcvars64.bat is (annoyingly) required for running MSVC in a terminal.

</details>

<details>
<summary><span>Linux / MacOS</span></summary>

```
chmod +x boot.sh
./boot.sh -project=anarchy
```
Note: by default, boot.sh builds with LLVM. You can also pass `-toolchain=gnu`. You need either LLVM or GNU installed on the machine (C++20).

</details>

**Useful build configurations** (`-config=`, defined in `projects/anarchy/configs.json`):

| Config | Description |
| --- | --- |
| `debug` | Asserts + memory checks, unoptimized, terminal attached |
| `debug-asan` | As above, with AddressSanitizer |
| `release` | Optimized (`-O3`/`-Ox`) with LTO |
| `distribute` | Optimized, no terminal window |
| `release-server-headless` | Dedicated server: optimized, no graphics/window/audio |

**All `boot` arguments:**

| Argument | Values | Default |
| --- | --- | --- |
| `-project=` | `anarchy` | *(required)* |
| `-config=` | see table above | `debug` |
| `-toolchain=` | `msvc`, `llvm`, `gnu` | `msvc` (Windows), `llvm` (Linux/MacOS) |
| `-gfx=` | `opengl`, `d3d11` | `opengl` |
| `-os=` | `windows`, `linux`, `macos` | host OS |
| `-architecture=` | `x64`, `arm64` | host architecture |
| `-clean=` | `0` cached build, `1` clears build cache | `0` |
| `-run=` | `0` build only, `1` build + run, `2` build + run under RenderDoc | `1` |

Example:
```
boot.bat -project=anarchy -toolchain=llvm -gfx=d3d11 -config=release -run=1
```

Build output goes to `projects/anarchy/output/`; packaged builds go to `projects/anarchy/packages/`.

### 4. Playing

The game hosts and joins over its own TCP + UDP protocol. From the in-game console (`~`):

```
host 25565                    Host a listen server on a port
connect 127.0.0.1:25565       Join a server
disconnect                    Leave the current session
```

Server operators also have `kick`, `ban`, `ban-ip`, `unban-ip`, `level`, and `info`.

For a dedicated server, build with `-config=release-server-headless`; it hosts automatically on startup.

### 5. (Optional) Manta Engine VS Code Plugin + Clangd
```
VS Code -> Extensions -> Install from VSIX -> anarchy\.manta\vscmanta\vscmanta.vsix
```
<details>
<summary><span>Helpful plugin commands (that can be bound to hotkeys in keybindings.json):</span></summary>

```
"vscmanta.buildAndRun" - Builds & runs the current project
"vscmanta.debugRuntime" - Builds & runs the current project with VS Code C++ debugger attached
"vscmanta.renderdoc" - Builds & runs with RenderDoc (Windows/Linux only -- RenderDoc must be in the system PATH)
"vscmanta.build" - Build only
"vscmanta.cleanFull" - Clears project build cache (deletes output folders)
```

</details><br>

Note: Source for plugin can be found at `anarchy\.manta\vscmanta\extension.js` and built by executing `anarchy\.manta\vscmanta\install.bat`

VSCManta is essentially a wrapper around explicit calls to the `anarchy\boot` script. It scans the engine & project repository and generates build commands. It can also be bound to hotkeys in VS Code.

**Windows**: If using the RenderDoc button (`boot -run=2`), RenderDoc must be added to system PATH environment variables (e.g. `C:\Program Files\RenderDoc`)

**Clangd**: VSCManta plugin also generates `compile_commands.json` for Clangd C++ language server/intellisense. Clangd is significantly more responsive than Microsoft's C/C++ extension so I highly recommend using it! (https://marketplace.visualstudio.com/items?itemName=llvm-vs-code-extensions.vscode-clangd)

# License

This repository is licensed under
[Creative Commons Attribution-NonCommercial-ShareAlike 4.0 International (CC BY-NC-SA 4.0)](https://creativecommons.org/licenses/by-nc-sa/4.0/).
The full text is in [LICENSE](LICENSE).

**In plain terms — this is published for educational and reference purposes only:**

- ✅ You may read, study, build, run, and modify it
- ✅ You may share it, with attribution, under these same terms
- ❌ You may **not** use it commercially, in whole or in part
- ❌ It is **not** public domain and **not** free for general reuse

This is a hobby project shared to show how the game and engine are put together. It is not a product, is not
officially supported, and carries no warranty of any kind.

### Third-party material

`source/vendor/` contains third-party libraries under their own licenses, which take precedence over this
repository's license for those files. Game assets under `projects/anarchy/assets/` may originate from third
parties and are **not** covered by the license above — do not redistribute or reuse them without verifying
their provenance and terms.
