# ExchangePolygonicaBridge developer guide

This guide explains how the bridge works inside: its data structures, how a model is read from HOOPS Exchange into Polygonica, how Polygonica data are written back to Exchange, and how entities in one map to entities in the other. It is for developers changing the bridge or building on it. For building and running the sample, see the [README](../README.md).

All references are to `include/ExchangePolygonicaBridge.h` unless stated otherwise.

## 1. Design at a glance

* **Header only.** The whole bridge is one header. Include it after the Exchange headers (`A3DSDKIncludes.h`) and the Polygonica headers (`pg/pgapi.h`, and `pg/pgrender.h` if you use Polygonica rendering).
* **No classes.** The bridge is a set of free functions plus a few plain structs. All functions are declared `INTERNAL`, which is `inline` in C++, so the header can be included in several source files.
* **One state struct.** Everything the bridge creates or needs to remember is kept in an `A3DPolygonicaOptions` that you own and pass to each call.
* **The caller owns the libraries.** The bridge does not initialise or terminate Exchange or Polygonica, load files, or create the Polygonica environment and world. You do that, then hand the bridge a loaded `A3DAsmModelFile` and an `A3DPolygonicaOptions` with `m_Environment` and `m_World` set.
* **Naming.** Functions meant for applications start with `A3D` or `PG` (`A3DModelCreatePGWorld`, `A3DPGGetFaceInfo`, `PGWorldCreateA3DModel`). Lower-case names (`traverse_rep_item`, `create_tessellation`) are internal helpers, although C++ does not stop you calling them.

| Direction | Entry point | Result |
|---|---|---|
| Exchange to Polygonica | `A3DModelCreatePGWorld` | Solids and world entities in your `PTWorld`, plus maps in `A3DPolygonicaOptions` |
| Polygonica to Exchange (new model) | `PGWorldCreateA3DModel` | A new `A3DAsmModelFile` built from a `PTWorld` |
| Polygonica to Exchange (one solid) | `PGSolidCreateA3DModel` | A new `A3DAsmModelFile` containing one solid |
| Polygonica to Exchange (update) | `A3DModelUpdateFromPGWorld` | The original model file, with its parts' geometry replaced by the current Polygonica solids |
| Query | `A3DPGGetFaceInfoFromPTFace`, `A3DPGGetFaceInfo` | Which Exchange face a Polygonica face came from |
| Query | `PGAppSurfaceQuery` | Closest point and normal on the CAD surface of a B-rep face |
| Cleanup | `A3DDestroyBridgeData` and friends | Frees the bridge's own data |

## 2. Types

### 2.1 `A3DPolygonicaOptions`
The bridge's state. You set the first two members; the bridge fills in the rest.

| Member | Type | Meaning |
|---|---|---|
| `m_Environment` | `PTEnvironment` | Set by you. The Polygonica environment the solids are created in |
| `m_World` | `PTWorld` | Set by you. The world the world entities are added to |
| `m_parts` | `unordered_map<const A3DRiRepresentationItem*, PTSolid>` | One solid per representation item. A solid is shared by every instance of the item. The value is `PV_ENTITY_NULL` for items that produced no mesh |
| `m_entities` | `vector<PTWorldEntity>` | One world entity per instance of a representation item, in traversal order |
| `m_paths` | `unordered_map<PTWorldEntity, vector<void*>*>` | For each world entity, the assembly path that led to it: the product occurrences (not prototypes) and the part definition, as raw Exchange pointers |
| `m_entity_colours` | `unordered_map<PTWorldEntity, A3DDouble*>` | Each world entity's colour (RGB, 0 to 1), from the cascaded style of the instance |
| `m_faces` | `map<PTAppSurface, A3DPGFaceInfo>` | One record per Exchange tessellation face: which representation item and face it came from, and for B-rep faces the CAD face. See 2.2 |
| `m_surface_faces`, `m_surface_face_orientations` | `map<PTAppSurface, ...>` | **Deprecated**; use `m_faces`. The CAD face and its orientation, for linked B-rep faces only |
| `m_surface_groups` | `map<PTAppSurface, PTEntityGroup>` | For each face key, a group of the Polygonica faces (triangles) that came from it. Built when the solid is created; it does not follow later Polygonica operations |
| `m_surface_colours` | `map<PTAppSurface, A3DDouble*>` | Faces with their own colour style |
| `m_surface_textures` | `map<PTAppSurface, A3DUns32>` | Faces with a texture: the Exchange texture definition index |
| `m_texture_palette` | `map<A3DUns32, A3DGraphPictureData*>` | The picture for each texture definition index used |
| `m_iTopoFaceCount` | `long` | The face counter that face keys are taken from (see 4.4) |
| `m_breps` | `vector<A3DRiBrepModel*>` | Every B-rep representation item read |
| `m_scale` | `double` | Kept for compatibility: the native scale of the last B-rep read. The surface query uses each face's own `m_dScale` instead |

### 2.2 `A3DPGFaceInfo` and `A3DPGFaceKind`
The record stored in `m_faces` for each face key.

| Member | Meaning |
|---|---|
| `m_eKind` | `BrepFace` (from an `A3DRiBrepModel`), `PolyBrepFace` (from an `A3DRiPolyBrepModel`), or `Unknown` |
| `m_pRepItem` | The representation item the face belongs to |
| `m_uiTessFaceIndex` | The face's 0-based index in that item's tessellation (`A3DTess3DData::m_psFaceTessData`) |
| `m_pTopoFace` | B-rep only: the CAD face (`A3DTopoFace`). NULL for PolyBrep faces, and for B-rep faces that could not be linked (see 4.3) |
| `m_ucOrientation` | B-rep only: the face's orientation in its shell (0 means opposite to the shell) |
| `m_dScale` | B-rep only: the B-rep's native modelling scale, used by the surface query |

`m_pRepItem` and `m_pTopoFace` point into the Exchange model. They are only valid while the model file is loaded.

### 2.3 Logging and return codes
* **Logging.** Most functions take an optional `A3D_log_func`, `void (*)(std::string, A3D_log_level)`, with levels `A3D_LOG_INFO`, `A3D_LOG_WARN` and `A3D_LOG_ERROR`. Pass `nullptr` (the default) for no logging. Exchange and Polygonica errors are reported through it by `CHECK_A3DSTATUS` and `CHECK_PTSTATUS`.
* **Return codes.** Functions return Exchange status codes (`A3D_SUCCESS` and so on) or the bridge's own: `A3D_PG_NOT_INITIALIZED` (1), `A3D_PG_INVALID_RI` (2, the representation item is not a B-rep or PolyBrep), and `A3D_PG_ERROR` (3, no usable tessellation, or a Polygonica call failed).

### 2.4 Internal structs
* `MiscCascadedAttributesGuard` deletes an `A3DMiscCascadedAttributes` when it goes out of scope.
* `PolygonList` and `PGMeshCallbackData` collect a solid's triangles, sorted by face key, while writing to Exchange (see 6.2).

## 3. Entity mapping

### 3.1 Exchange to Polygonica

| Exchange | Polygonica | Notes |
|---|---|---|
| `A3DAsmModelFile` | The contents of your `PTWorld` | The bridge adds to the world you created |
| `A3DAsmProductOccurrence` | An entry in the world entity's path (`m_paths`); its location becomes part of the world entity's transform | Prototype and external-data occurrences are followed but not added to the path |
| `A3DAsmPartDefinition` | An entry in the path | |
| `A3DRiSet` | Nothing of its own | Traversed; its transform and attributes cascade to its children |
| `A3DRiBrepModel`, `A3DRiPolyBrepModel` | One `PTSolid` (`m_parts`) | Created once, from the item's tessellation |
| Each instance of a representation item | One `PTWorldEntity` (`m_entities`) | Transform: all locations and coordinate systems from the root down. Colour: the cascaded style (`m_entity_colours`) |
| `A3DTessFaceData` (one tessellation face) | The triangles (`PTFace`) that share one face key (`PTAppSurface`) | Plus a record in `m_faces` and a group in `m_surface_groups` |
| `A3DTopoFace` (B-rep) | No Polygonica entity | Linked through `A3DPGFaceInfo::m_pTopoFace`, and used by `PGAppSurfaceQuery` |
| Triangles, fans and strips | Triangle faces | Fans and strips are converted to triangles |
| Vertex coordinates and normals | The solid's vertices and vertex normals | In the representation item's own coordinates; placement is on the world entity |
| Face colour style | `PV_FACE_PROP_COLOUR` on the face's triangles | Applied automatically at the end of `A3DModelCreatePGWorld` |
| Texture material and texture coordinates | Texture coordinates on the solid; picture in `m_texture_palette` | `PTTexture`s are only created and applied by `set_pg_textures` (see 4.6) |
| Names | Not copied | Read them from the pointers in `m_paths` with `A3DGetName` |
| Other representation items (curves, point sets, markups, PMI) | Ignored | |

### 3.2 Polygonica to Exchange

| Polygonica | Exchange | Notes |
|---|---|---|
| `PTWorld` | `A3DAsmModelFile` with one root product occurrence | `PGWorldCreateA3DModel` |
| Each distinct `PTSolid` | A prototype `A3DAsmProductOccurrence`, holding an `A3DAsmPartDefinition`, holding an `A3DRiPolyBrepModel` with an `A3DTess3D` | Always a PolyBrep: exact CAD geometry is not written back |
| Each `PTWorldEntity` | An instance `A3DAsmProductOccurrence`: a reference to its solid's prototype, plus its transform as an `A3DMiscGeneralTransformation` | Plus a colour (see 6.3) |
| Triangles that share a face key (`PTAppSurface`) | One `A3DTessFaceData` (triangles) | Triangles with no face key all become one face |
| `PV_FACE_PROP_COLOUR` | A style on the `A3DTessFaceData` | Taken from the first coloured triangle of each face |
| Vertex normals | Tessellation normals | One normal per triangle corner |
| World entity colour | A style on the instance occurrence | Only when the part has no face colours |
| Textures, names, edges | Not written | |

## 4. Reading a model (Exchange to Polygonica)

### 4.1 What the application does
```cpp
A3DPolygonicaOptions pgOpts;
PFEnvironmentCreate(&envOptions, &pgOpts.m_Environment);
PFWorldCreate(pgOpts.m_Environment, NULL, &pgOpts.m_World);

// modelFile: an A3DAsmModelFile loaded with HOOPS Exchange
A3DModelCreatePGWorld(modelFile, pgOpts, myLogger);

// Use pgOpts.m_entities, m_parts, m_faces ...

A3DDestroyBridgeData(pgOpts);
PFWorldDestroy(pgOpts.m_World);
PFEnvironmentDestroy(pgOpts.m_Environment);
```
The sample (`TranslateToPgSolids.cpp`) does exactly this.

**Load with tessellation.** The bridge builds solids from Exchange's tessellation, so load the model with `kA3DReadGeomAndTess` or `kA3DReadTessOnly`. Use `kA3DReadGeomAndTess` if you want B-rep faces linked to their CAD surfaces.

### 4.2 Traversal
```mermaid
flowchart TD
    MF["A3DModelCreatePGWorld<br/>(A3DAsmModelFile)"] --> PO["traverse_product_occurrence"]
    PO -->|"prototype, external data<br/>or child occurrences"| PO
    PO -->|"part"| PD["traverse_part_def"]
    PD --> RI["traverse_rep_item"]
    RI -->|"A3DRiSet"| SET["traverse_set"] --> RI
    RI -->|"B-rep or PolyBrep"| CS["A3DRiRepresentationItemCreatePTSolid<br/>(first instance only)"]
    RI -->|"every instance"| WE["PFWorldAddEntity<br/>transform, colour, path"]
```
1. `A3DModelCreatePGWorld` clears `pgOpts` with `A3DDestroyBridgeData` (so it can be reused), then walks each top-level product occurrence.
2. `traverse_product_occurrence`:
   * Pushes cascaded attributes, so colours are inherited down the tree (`A3DMiscCascadedAttributes`).
   * Multiplies its location into the running transform (`get_transform` handles Cartesian and general transformations).
   * Adds itself to the path unless it is a prototype.
   * Then follows **one** of: its prototype, its external data, or its child occurrences. It also follows its part definition if it has one.
3. `traverse_part_def` adds the part to the path and visits its representation items.
4. `traverse_rep_item`:
   * Sets recurse into `traverse_set`.
   * For a B-rep or PolyBrep, the item's coordinate system is multiplied into the transform.
   * The first time an item is met, `A3DRiRepresentationItemCreatePTSolid` creates its solid, which is stored in `m_parts` even if it failed (NULL), so later instances do not retry.
   * For every instance with a solid, it adds a world entity with the transform, records its colour and path, and with Polygonica rendering sets a render style.
5. At the end, `set_pg_surface_colours` applies per-face colours.

### 4.3 Creating a solid: `A3DRiRepresentationItemCreatePTSolid`
For one B-rep or PolyBrep representation item:
1. **B-rep only:** collect the CAD faces with `get_brep_faces` (connex, then shell, then face order, which is the order of the tessellation faces) and read the B-rep's native scale (`get_brep_scale`).
2. Read the tessellation (`A3DTess3DData`, `A3DTessBaseData`). If there is none, log, and return `A3D_PG_ERROR` with a NULL solid.
3. **B-rep only:** link CAD faces to tessellation faces **only if the counts are equal**. If the B-rep has no topology (for example loaded with `kA3DReadTessOnly`) or the counts differ, its faces are still created and recorded as B-rep faces, but with no CAD face, so they are never linked to the wrong one.
4. For each tessellation face:
   * Take a face key from the counter (see 4.4) and record an `A3DPGFaceInfo` in `m_faces` (and in the deprecated maps when linked).
   * Convert its triangles, fans and strips to triangles with `indices_per_face_as_triangles`. A face that cannot be read is logged and left out; anything partly read is discarded.
   * Tag every triangle of the face with the face key.
   * Record a colour (`m_surface_colours`), or a texture (`m_surface_textures`, `m_texture_palette`) and texture coordinates (see 4.6).
5. If no triangles were read, log, and return `A3D_PG_ERROR` with a NULL solid.
6. Create the solid with `PFSolidCreateFromMesh`, passing vertex normals, the face key of each triangle (`app_surfaces`) and any texture coordinates.
7. Group the solid's triangles by face key into `m_surface_groups`.

### 4.4 Face keys (`PTAppSurface`)
Every Exchange tessellation face, B-rep or PolyBrep, gets a unique face key. Polygonica stores it on each of the face's triangles (`PV_FACE_PROP_APP_SURFACE`).
* Keys come from one counter, `m_iTopoFaceCount`. The faces of each representation item are numbered `m_iTopoFaceCount + 1` to `m_iTopoFaceCount + n`, and the counter then moves on by `n`, including faces that could not be read, so keys are never reused.
* **Keys start at 1**, because a NULL `PTAppSurface` means "no app surface" to Polygonica.
* **Treat keys as opaque.** Look faces up with `A3DPGGetFaceInfo` rather than doing arithmetic on keys. The face's real index is `A3DPGFaceInfo::m_uiTessFaceIndex`.
* Face keys are a property of each triangle, so lookups work on any triangle that still carries one, including triangles created by a Polygonica operation that keeps face keys (for remeshing, see `PV_BOUNDARY_FACE_APP_SURFACE` in Polygonica's `surface_remesh` example). Check that the operations you use keep them. `m_surface_groups` does not follow such operations: it holds the original triangles.
* Keys are plain numbers, so they keep their meaning if a solid is saved with Polygonica (`PV_SOLID_WRITE_APP_SURFACES`). The bridge's records (`m_faces`) are not saved with it.

### 4.5 Transforms and units
* A solid is in its representation item's own coordinates. Each world entity carries the full transform from the model root: occurrence locations, then the item's coordinate system.
* **The model unit is not applied.** The bridge does not read `A3DAsmModelFileData::m_dUnit`, so Polygonica sees the model's coordinates in the model's own units.
* `m_dScale` (and `m_scale`) is the B-rep's native modelling scale (from its topology context), not the model unit. It is only used to convert points when querying CAD surfaces.

### 4.6 Colours and textures
* **Instance colour:** the cascaded style of each instance goes into `m_entity_colours`, defaulting to grey (0.76, 0.77, 0.79). With `PGRENDER_HDR` defined (that is, `pg/pgrender.h` is included before the bridge), it is also set as the world entity's render style. Materials use their diffuse colour.
* **Face colour:** a face with its own non-texture style gets a colour in `m_surface_colours`, applied to its triangles at the end of `A3DModelCreatePGWorld`.
* **Textures:** for faces with one set of texture coordinates, the bridge transforms them by the texture's transformation, flips V for Polygonica, and passes them to `PFSolidCreateFromMesh`. The picture goes into `m_texture_palette`. **`PTTexture`s are not created automatically:** call `set_pg_textures` yourself. It is only compiled with `PGRENDER_HDR`, and only handles RGB and RGBA bitmaps unless `TEXTURE_FORMAT_SUPPORT` is defined, which needs a PNG/JPEG decoder header (`pg_texture_util.h`) that is not part of this repository.

## 5. Querying

### 5.1 Which Exchange face did a Polygonica face come from?
```cpp
A3DPGFaceInfo info;
if (A3DPGGetFaceInfoFromPTFace(pgOpts, pickedFace, &info) == A3D_SUCCESS)
{
   if (info.m_eKind == A3DPGFaceKind::BrepFace && info.m_pTopoFace)
      ;  // a B-rep face linked to its CAD face
   else if (info.m_eKind == A3DPGFaceKind::PolyBrepFace)
      ;  // a mesh face: info.m_pRepItem, info.m_uiTessFaceIndex
}
```
Both functions return `A3D_ERROR` for faces the bridge did not create (for example new faces Polygonica created with no face key). `OnSelection` in the sample is a complete example.

### 5.2 CAD surface query
`PGAppSurfaceQuery(app_surface, pgOpts, point, closest_point, normal)` returns the closest point and the normal on the CAD surface of a linked B-rep face. It calls `A3DTopoFaceQuery`, which:
* converts the point by the face's `m_dScale`, projects it onto the surface (`A3DSurfProjectPoint`), takes the nearest solution, and evaluates the point and normal;
* reverses the normal when the face is reversed in its shell.

It returns `PV_SURF_QUERY_STATUS_NO_POINT | PV_SURF_QUERY_STATUS_NO_NORMAL` for PolyBrep faces, unlinked B-rep faces and unknown keys.

Points are in the solid's own coordinates, which is what Polygonica passes to surface queries. The projection is onto the whole underlying surface, not limited to the face's boundary.

`PGAppSurfaceQuery` takes an extra `A3DPolygonicaOptions&`, so it does not match Polygonica's surface query callback (`PTFuncAppSurfaceQuery`), and the bridge does not register it. To let Polygonica project onto CAD surfaces (for example when remeshing), register a small wrapper with `PV_GLOBAL_PROP_SURFACE_QUERY` that calls it with your `pgOpts`.

## 6. Writing (Polygonica to Exchange)

### 6.1 Entry points
* **`PGWorldCreateA3DModel(env, world, bridge_data, &modelFile)`** builds a new model from a world. It creates one prototype occurrence per distinct solid and one instance occurrence per world entity, all under one root occurrence. Pass the `A3DPolygonicaOptions` from import as `bridge_data` to take instance colours from `m_entity_colours`, or NULL (or use the overload without it) to take them from render styles (with `PGRENDER_HDR`).
* **`PGSolidCreateA3DModel(solid, &modelFile)`** builds a model holding one solid.
* **`A3DModelUpdateFromPGWorld(modelFile, pgOpts)`** walks the original model and, for each B-rep or PolyBrep that has a solid in `m_parts`, replaces it with a new PolyBrep made from the solid's current mesh. The new item keeps the original's name, attributes and graphics. Everything else in the model is untouched.

### 6.2 From a solid to a tessellation: `create_tessellation`
1. `get_solid_mesh_data` gets the solid's triangles with `PFSolidGetMesh`, with vertex normals, face keys and face colours. The callbacks (`pg_mesh_begin_callback`, `pg_add_polygon_callback`, `pg_mesh_end_callback`) sort the triangles by face key.
2. The vertices go into `A3DTessBaseData`. Each triangle corner gets its own normal in `A3DTess3DData`.
3. Each face key becomes one `A3DTessFaceData` of plain triangles. If any triangle of the face has a colour, a style with that colour is added to the face.
4. `A3DTess3DCreate` and `A3DTessBaseSet` create the tessellation, which `create_poly_brep_model` puts in a closed `A3DRiPolyBrepModel`.

So a face that was one Exchange face on import comes back as one Exchange face, however Polygonica has retriangulated it, as long as its triangles kept their face key.

### 6.3 Instance colours
An instance occurrence gets the world entity's colour, unless the first face of its part already has a colour, in which case the face colours are kept and no instance colour is set.

## 7. Lifetimes and cleanup
* **Keep the Exchange model loaded** while you use `m_faces` pointers, `m_paths`, `m_breps`, the surface query, or `A3DModelUpdateFromPGWorld`.
* **`A3DDestroyBridgeData`** frees the bridge's own data: paths, colours, face records, surface groups, the texture palette's contents, and resets the counters. It does **not** destroy solids or world entities.
* **`A3DDestroyBridgeSolids`** and **`A3DDestroyBridgeWorldEntities`** destroy the solids in `m_parts` and remove the world entities in `m_entities`, if you need to before destroying the world.
* The finer functions (`A3DDestroyBridgePartsData`, `...EntitiesData`, `...SurfacesData`, `...TexturesData`, `...BrepsData`) each clear one area.
* `A3DModelCreatePGWorld` calls `A3DDestroyBridgeData` first, so destroy the previous model's solids and world entities yourself before reusing an `A3DPolygonicaOptions`.

## 8. Compile-time switches
| Define | Effect |
|---|---|
| `PGRENDER_HDR` (defined by `pg/pgrender.h`) | Sets render styles on world entities from their colours, reads them back when writing, and compiles `create_pg_texture` and `set_pg_textures` |
| `TEXTURE_FORMAT_SUPPORT` | Lets `create_pg_texture` decode PNG and JPEG pictures. Needs `pg_texture_util.h`, which is not in this repository |

## 9. Limitations and known issues
These come from reading the code. Some are planned work.

**Reading**
* The model unit is not applied (see 4.5).
* Hidden occurrences are not skipped: the bridge does not check `m_bShow`.
* An occurrence with a prototype or external data is followed through that alone; any child occurrences of its own are not visited.
* Only one set of texture coordinates per face is handled, and texture coordinate indices are not bounds-checked. On a representation item mixing textured and untextured faces, the texture coordinates may not line up with the triangles.
* The return code of a traversal reflects the last child visited, not the first failure.

**Writing**
* Output is always PolyBrep: exact CAD geometry is lost, including in `A3DModelUpdateFromPGWorld`, which replaces B-reps with PolyBreps.
* `A3DModelUpdateFromPGWorld` only replaces geometry. World entity transforms and colours changed in Polygonica are not written back, and the replaced representation items are not freed. Afterwards `m_parts` and `m_faces` still refer to the old items.
* Textures, names and edges are not written. The model unit is written as 1.0.

**Memory**
* `create_tessellation` does not free the face array (`m_psFaceTessData`) or the style index arrays it allocates.
* `A3DDestroyBridgeTexturesData` frees each picture's contents but not the `A3DGraphPictureData` structs allocated in `get_texture_data`.

## 10. Where to make changes
| To change | Look at |
|---|---|
| Which entities are visited | `traverse_product_occurrence`, `traverse_part_def`, `traverse_rep_item`, `traverse_set` |
| How a solid is built from a tessellation | `A3DRiRepresentationItemCreatePTSolid`, `indices_per_face_as_triangles` |
| Face records and face keys | `A3DRiRepresentationItemCreatePTSolid` (4.3, 4.4), `A3DPGGetFaceInfo` |
| Colours | `get_color_from_graphic_data`, `set_pg_surface_colours`, `set_render_style_from_colour` |
| Textures | `get_texture_by_index`, `get_texture_data`, `create_pg_texture`, `set_pg_textures` |
| Surface queries | `PGAppSurfaceQuery`, `A3DTopoFaceQuery` |
| Writing to Exchange | `create_tessellation`, `PGWorldCreateA3DModel`, `A3DModelUpdateFromPGWorld` |
| Cleanup | The `A3DDestroyBridge...` functions |
