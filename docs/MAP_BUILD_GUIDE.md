# Building the 5-State Offline Map Pack (`KVEC` v1)

`MAP.EXE` v9.0 uses **fully offline vector maps** built from OpenStreetMap data for **Haryana (HR), Delhi (DL), Himachal Pradesh (HP), Rajasthan (RJ), and Punjab (PB)**.

Because the Renault Kwid MediaNav (`LAN5200WR2`, MIPS32 ~500 MHz, ~233 MB RAM, no internet) cannot run bloated desktop GIS engines or decrypt Renault's proprietary `.fbl` maps, all map data is precompiled on a PC into **3 lightweight binary files** placed in `\MD\KWID\MAP\`:

| File | Format | Purpose |
| --- | --- | --- |
| `map_5states.kvec` | `KVEC` v1 | Sparse spatial vector tiles — macro (`0.50°×0.50°`) for `Z5–Z11` and detail (`0.05°×0.05°`) for `Z12–Z16` with roads, streets, water, parks, airports, rail, POIs, and labels |
| `places.idx` | `KPLC` v1 | Alphabetically sorted binary prefix-search index for instant offline search (`O(log N)`) |
| `routes.krg` | `KRG1` v1 | Degree-2-collapsed road routing graph (CSR format) for offline A* turn-by-turn routing |

---

## Requirements on Your PC (Windows, Linux, or macOS)

- Python 3.9+
- **`osmium`** (`pyosmium`):
  ```bash
  pip install osmium
  ```
- ~250 MB free disk for the download (plus output files), ~4 GB RAM recommended.

---

## Step 1 — Download the OpenStreetMap Extract

Download the latest **Northern Zone India** `.osm.pbf` extract from Geofabrik (covers HR, DL, HP, RJ, and PB in one file):

- URL: `https://download.geofabrik.de/asia/india/northern-zone-latest.osm.pbf`
- Or via command line:
  ```bash
  curl -L -o northern-zone-latest.osm.pbf \
    https://download.geofabrik.de/asia/india/northern-zone-latest.osm.pbf
  ```

---

## Step 2 — Run the Compiler Script

From the root of this repository:

```bash
python3 tools/build_kvec_5states.py northern-zone-latest.osm.pbf dist/KWID/MAP
```

This generates:
- `dist/KWID/MAP/map_5states.kvec`
- `dist/KWID/MAP/places.idx`
- `dist/KWID/MAP/routes.krg`

---

## Step 3 — Copy to Your USB Stick

Copy the 3 generated files into:

```text
\MD\KWID\MAP\map_5states.kvec
\MD\KWID\MAP\places.idx
\MD\KWID\MAP\routes.krg
```

You can also place them in `\Storage Card4\KWID\MAP\` if you prefer internal user storage (your unit has ~1,849 MB free there), though running directly from USB `\MD\` keeps everything 100% removable.

---

## Customizing Region or Detail Level

Open [`tools/build_kvec_5states.py`](../tools/build_kvec_5states.py) and adjust:

- **Bounding box** (`LAT_MIN_E5`, `LAT_MAX_E5`, `LON_MIN_E5`, `LON_MAX_E5`) — e.g. shrink to just Haryana/Delhi for a much smaller file, or expand to cover neighboring states.
- **Road simplification** (`eps_d` on line ~520) — smaller values keep finer road curves (bigger file); larger values make the file smaller.
- **Per-tile caps** in `pack_tile()` — caps extreme dense urban tiles (central Delhi/Jaipur) so RAM and render time stay fast on WinCE.
- **Routing road classes** — `cls <= 4` (`motorway` through `tertiary`) is included in `routes.krg` to keep RAM small on 233 MB head units while routing cleanly between every town, sector, and highway.
