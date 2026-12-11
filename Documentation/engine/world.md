# World geometry

How the server loads a world `.DAT` and keeps its BSPs; what a navigation builder needs. All `candidate` (read from `server.dll` loader disassembly and a full parse of the 10 DM worlds). Addresses: table at the end.

## Two routes

| Route | How | Verdict |
|---|---|---|
| File | Read `WORLDS/DEATHMATCH/PMxx.DAT` (v127) with OpenBlood2's v56 reader plus two changes (below) | Recommended: a scratch parser consumed all 10 DM worlds byte-exact to the 24-byte footer; offline, cacheable, no ABI risk |
| Runtime | `[g_pServerMgr]+0x19c` world -> `+0x08` main BSP, arrays of nodes/polygons/surfaces/points (layout below) | Viable as cross-check or fallback; same data as the file, already built |

## File: v127 vs OpenBlood2's v56 reader

The loader `LoadWorldFile` accepts version `0x7f` (127) or `0x39` (57); the BSP reader `ReadWorldBsp` reads the same records as OpenBlood2's v56 `bsp()` except:

| Difference | Evidence |
|---|---|
| Surface record has a trailing `u16 clip mask` after `texture_flags` (record 91 bytes without effect, v56 89) | `0x7ae6 cmp [0x4d9c0],0x7f; jne` / `push 2; push surf+0x5c; read` |
| Object property type `9`, 4 bytes, float-encoded integer (`MiscFlags` on pickups, 7.0) | Parse of all PM worlds; types seen 0,1,2,3,5,6,7,9 |

Everything else matches the v56 reader: header, object list, BSP header (32 skipped bytes, flags, name, u32, 10 counts, u32 leaf-poly refs, min/max/translation), texture names, polygon size bytes, leaves, planes, polygons, nodes (34 bytes), portals, points, PBlock grid, root node; then a tail (lightmaps) skipped by the `next` offset.

### Layout

| Section | Content |
|---|---|
| Header | `u32 version=127, u32 objects_ofs, u32 geometry_ofs, u32 info_len, info text, u32, 8 x u32` (PM01: objects `0x80`, geometry `0x8a22`) |
| Objects (`objects_ofs`) | `u32 count`; per object `u16 size, str class, u32 nprops`; per prop `str name, u8 type, u32 flags, u16 size, data` (`str` = `u16 len` + bytes) |
| Main BSP (`geometry_ofs`) | `u32 next_ofs`, BSP record |
| World models | `u32 count`; per model `u32 next_ofs`, BSP record (the server reads each one twice into two copies) |
| Footer | world min, max (2 x 3 floats) |

BSP record (in order): 32 bytes; `u32 flags`; `str name`; `u32`; counts `points, planes, surfaces, portals, polygons, leaves, vertices, vis_bytes, leaf_lists, nodes`; `u32 leaf_poly_refs`; min, max, translation; `u32 text_bytes, u32 ntex`, names; per polygon `u8 base, u8 extra`; leaves; planes `{vec normal, f32 dist}`; surfaces; polygons; nodes; portals; points `vec`; grid `3 x u32 dims, vec min, vec size`, per cell `u16 count, u16 node, count x 6 bytes`; `u32 root`.

| Record | Fields |
|---|---|
| Surface | 5 vecs (origin, u, v, lightmap p, q); 12 bytes; `u16 texture`; `u32 plane`; `u32 flags`; `u8`; 3 bytes; `u8 has_effect` (+ 2 `str` if 1); `u16 texture_flags`; v127: `u16 clip_mask` |
| Polygon | `u16, u16, u32, u32` (lightmap extents, runtime); `u32 surface`; per vertex (`base+extra`) `u16 point, u8 r,g,b` |
| Node | `u32 plane, u32 polygon, u16 leaf, i32 side[2]` (-1 in, -2 out), `vec centre, f32 radius` |

`vertices` count = sum of `base` (PM01 15549). Only the first `base` indices form the polygon ring used by collision (`poly+0x44` count in `PolyCollide`); `extra` are additional points.

## Solid, sky, clip mask

A polygon blocks a mover only if both hold (`PolyCollide` `0x247b`, its callers `0x3cec`, `0x3faa`, `0x4706`):

| Test | Source |
|---|---|
| surface `flags & 1` (solid) | `0x24af test byte [surf+0x4c],1` |
| `(surface clip_mask & mover ClipToFlags) & 0x7fff != 0` | `[surf+0x5c] & [ctx+0x28]`; ctx+0x28 = `obj+0xaa & 0x7fff` (`0x18881`) |

- `obj+0xa8` = ClipFlags, `obj+0xaa` = ClipToFlags (`SPhysicsLT::SetClipFlags/SetClipToFlags` `0x242da`, `0x2434c`); default ClipToFlags `0x4003` for ordinary objects (`0x1d60d`). Player's value (set by object.lto) is open.
- Masks seen: 1 (most), 511, 4, 28, 29, 64, 68, 4096; PM01 main BSP all 1. Masks without bits 0-1 do not block a default mover.
- Flag `0x10` = sky (OpenBlood2's meaning); main-BSP sky polys are `0x111` (solid). Non-solid surfaces (`0x1080`) are present (PM01: 124 polys).
- Sky box geometry is separate world models (`sky`, `clouds`, `ground`, `Skybuildings`, `moon`) far outside the play area; `DemoSkyWorldModel`/`SkyPointer` objects reference them. Exclude by name or by their bounds.
- No separate hull: physics walks the same BSP nodes, accelerated by the PBlock grid (`bsp+0x138`; "World %s doesn't have PBlocks!" in `0x341e`).

## World models and objects

- World models are referenced by objects whose `Name` equals the BSP name (`WorldModel`, `MidTexture`, `CDoor`, `CWater`, `Zone` containers, `DemoSkyWorldModel`). `Zone*`/`CWater*` are volumes, not floors.
- DM object classes: `PlayerStart`, `GameStartPoint`, `*Item_t` pickups (weapons, ammo, armour, health), `ringGrapple_t`/`hookGrapple_t`, `CPickupTrigger`, lights, `CModel*`, `CScriptObject`, cinematics. No teleporter class in PM01-10.
- `Pos` is type 1 (vec), `Rotation` type 7 (4 floats; `0,0,0,1` for unrotated).

## Runtime layout

| Structure | Offset | Field |
|---|---|---|
| server mgr | `+0x19c` | world (0xd0 bytes) |
| world | `+0x08` main BSP; `+0x78`/`+0x84` min/max (padded); `+0xa4` world-model array (0x14 each, `[0]`,`[1]` BSP copies); `+0xa8` model count; `+0xbc` info string |
| BSP (0x168) | `+0x08` planes (0x10) `+0x0c` count; `+0x10` nodes (0x34) `+0x14` count; `+0x20` surfaces (0x60) `+0x24` count; `+0x30` leaves (0x30) `+0x34` count; `+0x4c` polygon ptr array `+0x50` count; `+0x54` points (0x10) `+0x58` count; `+0x5c` portals (0x24) `+0x60` count; `+0x68` texture names `+0x6c` count; `+0x70` name[100]; `+0xe0` min; `+0xec` max; `+0x110` flags; `+0x11c` translation; `+0x138` PBlock grid |
| polygon | `+0x04` centre, `+0x10` radius (computed); `+0x14` surface; `+0x44` u16 base count; `+0x46` u16 extra count; `+0x48` vertices, 0x18 each, `+0` point ptr |
| surface | `+0x00..0x3c` 5 vecs; `+0x48` plane ptr; `+0x4c` flags; `+0x50` u16 texture flags; `+0x52` u16 texture; `+0x5c` u16 clip mask |
| node | `+0x00` radius; `+0x04` polygon; `+0x08` plane; `+0x0c` u16 axis type; `+0x10` leaf; `+0x18` centre; `+0x2c`,`+0x30` sides |

`HPOLY` = `model << 16 | node index`, `0xffff` model = main BSP (`ServerDE::GetNextPoly` `0x270f3`, bound by `bsp+0x14`). `GetPolyTextureFlags` returns `surf+0x50`.

## Open

- Player ClipToFlags (object.lto `SetClipToFlags` call).
- Which `.DAT` copy the server loads when both `PSYCHO.REZ` and the patch rez have one (the extracted file is what was parsed).
- Meaning of other surface flag bits (`0x1000`, `0x100`, `0x80` lightmap, `0x4`).

Addresses and their status: [symbols.md](symbols.md).
