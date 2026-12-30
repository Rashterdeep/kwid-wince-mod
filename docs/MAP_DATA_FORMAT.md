# KWID Map (`MAP.EXE` v8.0) — Offline Data File Formats

`MAP.EXE` reads **3 files** from `\MD\KWID\MAP\` (and falls back to `\Storage Card4\KWID\MAP\`):

| File | Purpose | Editable by hand? | Builder Script |
| --- | --- | --- | --- |
| `tiles.pak` | Raster map imagery (`256×256` RGB565-paletted PNG/map tiles across zoom levels `Z5`, `Z7`, `Z10`, `Z12`, `Z13`, `Z14` — roads, streets, lanes, ponds, labels, parks, petrol pump icons rendered onto the tile images) | Via script | [`tools/build_osm_pack.py`](../tools/build_osm_pack.py) |
| `roads.pak` | Vector road-routing graph used by Dijkstra shortest-path routing (`NH-9`, `MDR-108`, `NH-52`, village roads, real curves, distance, ETA, road name) | Via script | [`tools/build_road_graph.py`](../tools/build_road_graph.py) |
| `places.txt` | Plain-text CSV list of searchable POIs (petrol pumps, shops, colonies, ponds, schools, home, relatives) merged into Search automatically | **Yes — Notepad!** | None needed |

> **Why not original Renault maps (`\Storage Card4\NNG\`)?**
> Stock MediaNav stores maps in NNG/iGO's proprietary encrypted `.fbl` format licensed exclusively to `NNGNAVI.EXE`. `MAP.EXE` cannot decrypt or parse `.fbl` files. Tap **Stock Nav** on the bottom-right dock button whenever you want to launch the original Renault navigation.

---

## 1. `places.txt` — Custom Searchable POIs (Easiest!)

Plain ASCII/UTF-8 text file, one place per line (`#` starts a comment):

```text
Name,latitude,longitude
```

Example:
```text
IndianOil Pump Satrod,29.1232,75.7924
Ladwa Johad (Pond),29.0608,75.8065
```

- **Max total places:** `128` (`75` built-in India/Hisar places + up to **`53` custom lines** from `places.txt`).
- **Max name length:** `31` ASCII characters.
- **Coordinate bounds:** India bounding box (`6.0 < lat < 38.0`, `67.0 < lon < 98.0`).
- **No rebuild needed:** copy your edited `places.txt` to `\MD\KWID\MAP\places.txt` and restart `MAP.EXE`.

---

## 2. `tiles.pak` — Offline Map Tile Archive (`KMAP` v1)

All multi-byte integers are **little-endian**. `MAP.EXE` supports up to **`MAX_TILES = 1024`** tiles across zoom levels `g_zooms = { 5, 7, 10, 12, 13, 14 }`.

### Binary Layout
1. **Header (16 bytes)**
   - `char magic[4]` = `"KMAP"`
   - `uint32 version` = `1`
   - `uint32 tile_count`
   - `uint32 reserved` = `0`
2. **Tile Index (`tile_count × 16` bytes)**
   - `uint8 z` — Web Mercator zoom (`5`, `7`, `10`, `12`, `13`, or `14`)
   - `uint8 pad` — `0`
   - `uint16 pad2` — `0`
   - `uint32 x` — Web Mercator tile X
   - `uint32 y` — Web Mercator tile Y
   - `uint32 offset` — absolute byte offset from start of `tiles.pak` to this tile's data block
3. **Tile Data Blocks (at each `offset`, `65,536 + 512 = 66,048` bytes per tile)**
   - `uint16 palette[256]` (`512` bytes) — RGB565 colors: `((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)`
   - `uint8 pixels[256 × 256]` (`65,536` bytes) — row-major palette indices for the `256×256` tile image

### Notes
- If a tile is missing at `Z14`, `MAP.EXE` v8.0 automatically **upscales the nearest parent tile** (`Z13` → `Z12` → `Z10` → `Z7` → `Z5`) instead of drawing a black void.
- Because `MAP.EXE` holds `MAX_TILES = 1024`, you can add **up to 1,024 tiles** (~67 MB total) of ultra-detailed `Z14` streets/shops/pumps/ponds around your exact district or highways!
- To build your own custom area from OpenStreetMap / ArcGIS tiles, edit the tile `(x, y)` bounds in [`tools/build_osm_pack.py`](../tools/build_osm_pack.py) and run `python3 tools/build_osm_pack.py`.

---

## 3. `roads.pak` — Offline Road-Routing Graph (`KRTS` v1)

All multi-byte integers are **little-endian**. Coordinates are stored as **signed `int32` degrees × 10,000** (e.g. `29.1236°N` → `291236`).

### Limits inside `MAP.EXE` v8.0
- `MAX_RNODES = 128` nodes
- `MAX_REDGES = 256` undirected road edges
- `MAX_RPTS   = 4096` total polyline vertices across all edges
- File size buffer: `32,768` bytes (`32 KB`)

### Binary Layout
1. **Header (16 bytes)**
   - `char magic[4]` = `"KRTS"`
   - `uint32 version` = `1`
   - `uint32 num_nodes`
   - `uint32 num_edges`
2. **Nodes (`num_nodes × 40` bytes)**
   - `int32 lat_e4`
   - `int32 lon_e4`
   - `char name[32]` (NUL-terminated ASCII)
3. **Edges (variable length, repeated `num_edges` times)**
   - `uint16 u` — start node index
   - `uint16 v` — end node index
   - `uint16 dist_x10` — road distance in tenths of a km (e.g. `53` = `5.3 km`)
   - `uint16 dur_min` — estimated driving minutes
   - `uint16 npts` — number of polyline vertices from `u` → `v`
   - `char road[24]` — NUL-terminated ASCII road label (e.g. `"NH-9"`, `"MDR-108"`)
   - `npts × 8` bytes: pairs of `(int32 lat_e4, int32 lon_e4)`

### Tips for Adding Your Own Streets
- Place every node **directly on the road/junction centerline** (never off in a field) so routes don't create U-turn spurs.
- Edit `NODES` and `EDGES` in [`tools/build_road_graph.py`](../tools/build_road_graph.py) and run `python3 tools/build_road_graph.py`.
- For trips outside the road graph (or where detour ratio exceeds `1.6× + 1.5 km` locally), `MAP.EXE` honestly displays a dashed orange direct bearing line instead of a misleading detour.

---

## Touchscreen Controls on Renault Kwid MediaNav (`LAN5200WR2`)
The `LAN5200WR2` uses a **4-wire single-touch resistive screen**, which physically cannot detect two fingers simultaneously (no hardware pinch-to-zoom or two-finger rotate). `MAP.EXE` v8.0 provides:
- **1-finger drag:** Pan the map freely in any direction.
- **Double-tap on map:** Zoom IN centered directly on the tapped spot.
- **`Zoom -` / `Zoom +`:** Step smoothly across `Z5` → `Z7` → `Z10` → `Z12` → `Z13` → `Z14`.
- **`Pin` → tap map → green `GO`:** Drops an amber preview pin first, then computes the road route when you tap **`GO`**.
