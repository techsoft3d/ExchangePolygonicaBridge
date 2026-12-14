# ExchangePolygonicaBridge
A header-only bridge that converts a HOOPS Exchange model into Polygonica solids and world entities. One solid is created per representation item (B-rep or PolyBrep), and one world entity per instance.

* **Bridge:** `include/ExchangePolygonicaBridge.h`. Include it after the Exchange and Polygonica headers.
* **Sample:** `samples/exchange/exchangesource/TranslateToPgSolids`. It loads a CAD file, converts it, displays it in a Polygonica window and reports the source face when you pick one.
* **Developer guide:** [docs/DEVELOPER_GUIDE.md](docs/DEVELOPER_GUIDE.md) explains how the bridge works, how models are read and written, and how Exchange and Polygonica entities map onto each other. [docs/DEVELOPER_GUIDE.html](docs/DEVELOPER_GUIDE.html) is the same guide as a standalone page that opens offline in a browser. The markdown is the source: if you change it, regenerate the HTML.

## Requirements
* HOOPS Exchange with a licence (`hoops_license.h`, from your Exchange installation's `include` folder)
* Polygonica 3.5 or 3.6 with a licence key (`PV_LICENSE`, from `pg/pgkey.h` in your Polygonica installation)
* CMake 3.16 or later, and a C++ compiler:
  * Windows: Visual Studio 2022 with the **Desktop development with C++** workload, which includes CMake
  * Linux: g++ with C++14, and the X11, Xft, fontconfig and OpenGL development libraries
  * macOS (Apple Silicon): the Xcode command line tools

Set these environment variables:

| Variable | Value |
|---|---|
| `HEXCHANGE_INSTALL_DIR` | HOOPS Exchange installation folder |
| `POLYGONICA_DIR` | Polygonica installation folder |
| `BUILD_DIR` | Windows only: a short build output folder, such as `C:\build` |

## Building with CMake
The sample is in `samples/exchange/exchangesource/TranslateToPgSolids`. CMake finds the bridge header in this repository. To use other SDK folders, pass `-DHEXCHANGE_INSTALL_DIR=<path>` and `-DPOLYGONICA_DIR=<path>` to the first `cmake` command.

### Windows
In the Developer Command Prompt for VS 2022, from the sample folder:
```
cmake -S . -B "%BUILD_DIR%\cmake" -G "Visual Studio 17 2022" -A x64
cmake --build "%BUILD_DIR%\cmake" --config Debug
"%BUILD_DIR%\cmake\Debug\TranslateToPgSolids.exe" <CAD file>
```
* Use a short build folder: Windows limits paths to 260 characters, and a build folder deep inside the repository can exceed it.
* For a Release build, use `--config Release`.
* To run from Visual Studio, open `TranslateToPgSolids.sln` in the build folder and press F5. Its command arguments are set to the micro engine sample file.
* The build links the Polygonica `msoft14` libraries. For Polygonica 3.6, add `-DPG_MSVC_FOLDER=msoft143` to the first command.

### Linux and macOS
From the sample folder:
```
cmake -B build
cmake --build build
./build/TranslateToPgSolids <CAD file>
```
For a Release build, add `-DCMAKE_BUILD_TYPE=Release` to the first command.

## Running the sample
```
TranslateToPgSolids <input CAD file> [--geom-and-tess | --tess-only]
```
* `--geom-and-tess` (default) reads exact geometry and tessellation. B-rep faces are linked to their CAD surfaces, so they can be queried.
* `--tess-only` reads tessellation only. Faster, but B-rep faces have no CAD surface.
* Double-click a face to select it. The console reports the face it was imported from: for a B-rep face, the type of its CAD surface; for a PolyBrep face, its number of triangles, and whether the whole representation item is a single mesh.

## Other build methods
The Visual Studio solution and the makefiles are still in the sample folder. They also need `EXCHANGE_POLYGONICA_DIR`, set to the root of this repository.

### Windows (Visual Studio solution)
* Set these environment variables:
  * `HEXCHANGE_INSTALL_DIR`: the HOOPS Exchange installation folder
  * `POLYGONICA_DIR`: the Polygonica installation folder
  * `EXCHANGE_POLYGONICA_DIR`: the root of this repository (for the bridge header)
  * `BUILD_DIR` (optional): where the build output goes, for example `<repository>\build`, which git ignores. If it is not set, the output goes under the root of the drive (for example `C:\x64`)
* Open `TranslateToPgSolids.sln` in Visual Studio 2022 (platform toolset v143), then build and run.

#### Polygonica version and library folder
The project links against `$(POLYGONICA_DIR)\lib\amd\winxp64\<compiler>\<variant>`, with the compiler folder written out in the project (Linker > General > Additional Library Directories). It is set for Polygonica 3.5 (`msoft14`). The folder name depends on the Polygonica version:

| Polygonica | Compiler folder | Debug | Release |
|---|---|---|---|
| 3.5 | `msoft14` | `msoft14\ddd_` | `msoft14\dod_` |
| 3.6 | `msoft143` | `msoft143\ddd_` | `msoft143\dod_` |

To build against Polygonica 3.6, point `POLYGONICA_DIR` at the 3.6 installation and change the compiler folder from `msoft14` to `msoft143` in **both** the Debug and Release configurations. Polygonica 3.6 (`msoft143`) needs Visual Studio 2022; Polygonica 3.5 (`msoft14`) works with Visual Studio 2015 to 2022.

At run time the sample loads the Exchange libraries from `%HEXCHANGE_INSTALL_DIR%\bin\win64_v142`.

### Linux (makefile)
Build with the `makefile` in the sample folder. It reads the paths from the `HEXCHANGE_INSTALL_DIR`, `POLYGONICA_DIR` and `EXCHANGE_POLYGONICA_DIR` environment variables:
```
make all
```
To use other paths, set them on the command line:
```
make PG_INSTALL_PATH=/path/to/polygonica \
     EXCHANGE_INCLUDE_PATH=/path/to/HOOPS_Exchange/include \
     EXCHANGE_POLYGONICA_BRIDGE_INCLUDE_PATH=/path/to/ExchangePolygonicaBridge/include
```
* The Polygonica library folder is `$(PG_INSTALL_PATH)/lib/x64/linux/gcc/<FLAV>`, the same for Polygonica 3.5 and 3.6.
* `FLAV` selects the library variant (default `ddd_`). Use `FLAV=dod_` for the dynamic release libraries, which support the position-independent executables that recent compilers build by default.
* `KEY=...` or `KEY_FILE=...` supplies the Polygonica licence key if it is not in `pg/pgkey.h`.
* `make help` lists the targets and options.

At run time, set `HEXCHANGE_INSTALL_DIR`; the sample loads the Exchange libraries from `$HEXCHANGE_INSTALL_DIR/bin/linux64`.

### macOS (makefile.mac)
Install the Xcode command line tools (`xcode-select --install`), then build with `makefile.mac` in the sample folder. Like the Linux makefile, it reads the paths from the environment variables, and accepts the same overrides:
```
make -f makefile.mac
```
At run time, the sample loads the Exchange libraries from `$HEXCHANGE_INSTALL_DIR/bin/macos`.

## Upgrading from an earlier version of the bridge
These changes can break code written against earlier versions of the bridge:
* **PTAppSurface values now start at 1, not 0.** No face has a NULL app surface, which Polygonica treats as "no app surface". If your code added 1 to app surface values before passing them to Polygonica, remove that. If it used app surface values as indices into arrays or vectors, use `value - 1`. Better still, treat app surfaces as opaque keys: look the face up with `A3DPGGetFaceInfoFromPTFace` or `A3DPGGetFaceInfo`, and use `A3DPGFaceInfo::m_uiTessFaceIndex` for the face's index in its representation item's tessellation.
* **App surfaces are now correct on models mixing B-rep and PolyBrep items.** Earlier versions numbered B-rep faces and tessellation faces with separate counters, which drifted apart on such models, so B-rep faces could be mapped to the wrong CAD face. Results from earlier versions on mixed models may have been wrong.
* **`m_surface_faces` and `m_surface_face_orientations` are deprecated.** Use `m_faces` instead. They only contain B-rep faces linked to their topology: PolyBrep faces, and B-rep faces imported with `kA3DReadTessOnly`, are not in them.
* **The surface query uses each B-rep's own scale** (`A3DPGFaceInfo::m_dScale`). `m_scale` is still set, but only holds the scale of the last B-rep read, so it was wrong for models mixing mm and m parts.
* **`m_parts` can contain NULL solids** for representation items that produced no mesh. No world entity is created for them. Check for `PV_ENTITY_NULL` before using a solid.
* **The internal helpers `get_brep_faces`, `traverse_connex` and `traverse_shell` have new signatures.** They return the CAD faces in vectors instead of filling `A3DPolygonicaOptions`.
* **`A3DPolygonicaOptions` has new members.** Recompile all code that uses the bridge.
* **The sample reads full geometry by default.** Earlier versions read tessellation only; use `--tess-only` for the old behaviour.

## Todo
* Support textures
* Support edges - do not need at this time
* Add app data to PG entities that point to PRC data
* Benchmark performance for arboleda
* Check status returns (partly done)
* Document functions
* Add guard on name object
* Add C# sample project running the unmanaged bridge.
* Support transparency (water bottle)
* Support materials with specular and ambient colors
* Wrap bridge as class? - TBD
* Properly set triangle handedness of elbows in arboleda-plumb
## Doing
* Clean up IndicesPerFaceAsTriangles (Jonathan)
* Supported textured faces - ignore textures but keep triangles (Jonathan)
## Done
* Report whether a Polygonica face came from a B-rep face or a PolyBrep face (A3DPGGetFaceInfo)
* Fix face numbering on models mixing B-rep and PolyBrep items
* Linux build (makefile, X11 window); the sample's windowing goes through the IWindow interface
* macOS (Apple Silicon) build (makefile.mac, Cocoa window)
* CMake build for Windows, Linux and macOS
* Polygonica 3.5
* Some leaf nodes in arobleda-plumb names are not accessible (jonathan)
* When selecting a region based on the app_data, other parts get highlighted (jonathan)
* Port to a standalone project (Peter)
* Handle Normals
* Get Arboleda Plumb dataset working (Jonathan)
* Handle colors defined as materials (currently only using the defuse channel)
* Handle cascading colors
* Use indexed styles instead of creating a new style for every part
* Support faces - do so with regions (PTEntityGroups), important for CAE
* Fixed bug in getName()
* Remove use of global m_sTessData
* Add names & paths to parts in app data "Model/SubAssem/bearing"
* Instancing
* Create destructor for path to free memory in the paths
