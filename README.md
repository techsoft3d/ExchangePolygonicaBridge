# ExchangePolygonicaBridge

A header-only bridge (`include/ExchangePolygonicaBridge.h`) that converts a HOOPS Exchange model into Polygonica solids and back.
The `TranslateToPgSolids` sample loads a CAD file, converts it, prints the assembly path of each part, and displays the result.
Double-click a face to highlight its CAD face, drag to rotate, right-drag to zoom, and press any key or close the window to exit.

## Requirements

* HOOPS Exchange, with your license key in `include/hoops_license.h`
* Polygonica 3.5, with your license key installed as described in the Polygonica documentation

Set these environment variables:

| Variable | Value |
|---|---|
| `HEXCHANGE_INSTALL_DIR` | HOOPS Exchange installation folder |
| `POLYGONICA_DIR` | Polygonica installation folder |
| `EXCHANGE_POLYGONICA_DIR` | Root of this repository |
| `BUILD_DIR` | Windows only: build output folder |

## Build and run

The sample is in `samples/exchange/exchangesource/TranslateToPgSolids`. Pass the path of a CAD file as the only argument.

### Windows

Open `TranslateToPgSolids.sln` in Visual Studio 2022, select **x64**, and build.
The executable is written to `%BUILD_DIR%\x64\<configuration>`.

### Linux

Install GCC, make, and the X11, Xft, fontconfig and OpenGL development packages, then:

```
make all
./TranslateToPgSolids <CAD file>
```

### macOS (Apple Silicon)

Install the Xcode command line tools, then:

```
make -f makefile.mac
./TranslateToPgSolids <CAD file>
```

The makefiles read the paths from the environment variables. To override them, pass `PG_INSTALL_PATH`, `EXCHANGE_INCLUDE_PATH` and `EXCHANGE_POLYGONICA_BRIDGE_INCLUDE_PATH` on the `make` command line.

## Todo
* Support edges - do not need at this time
* Add app data to PG entities that point to PRC data
* Support textures
* Benchmark performance for arboleda
* Check status returns
* Document functions
* Add gaurd on name object
* Add C# sample project running the unmanaged bridge.
* Suppport transparency (water bottle)
* Support materials with specular and ambient colors
* Wrap bridge as class? - TBD
* Properly set triangle handedness of elbows in arboleda-plumb
## Doing
* Clean up IndicesPerFaceAsTriangles (Jonathan)
* Supported textured faces - ignore textures but keep triangles (Jonathan)
## Done
* Linux and macOS (Apple Silicon) builds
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
## Roadmap
* May 2022 - Development
* June 2022 - Document, Code Review, Cleanup, & Testing
* July 2022 - Release