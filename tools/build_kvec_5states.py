#!/usr/bin/env python3
"""PC-side offline map compiler for Renault Kwid MediaNav (KWID Map v9 — KVEC v1).

Builds 3 compact, fully offline binary files directly from a Geofabrik OpenStreetMap
.osm.pbf extract (e.g. northern-zone-latest.osm.pbf covering HR, DL, HP, RJ, PB):

  1. map_5states.kvec  — Spatial binary vector tiles (macro 0.5 deg + detail 0.05 deg)
                         with roads, streets, water, parks, POIs, and decluttered labels.
  2. places.idx        — Alphabetically sorted binary prefix-search index (O(log N) search).
  3. routes.krg        — Degree-2-collapsed OSM road graph (CSR format) for fast A* routing,
                         turn-by-turn street names, and off-route auto-rerouting.

Requirements on PC:
    pip install osmium

Usage:
    python3 tools/build_kvec_5states.py path/to/northern-zone-latest.osm.pbf dist/KWID/MAP
"""
import collections
import math
import os
import struct
import sys
import time
import unicodedata
import osmium

# 5-state bounding box: Haryana, Delhi, Himachal Pradesh, Rajasthan, Punjab
LAT_MIN_E5 = 2300000   # 23.00 N (south Rajasthan)
LAT_MAX_E5 = 3330000   # 33.30 N (north Himachal Pradesh)
LON_MIN_E5 = 6940000   # 69.40 E (west Rajasthan)
LON_MAX_E5 = 7910000   # 79.10 E (east Himachal Pradesh)

MACRO_STEP = 50000     # 0.50 deg (~55 km) for Z5..Z11
MACRO_W = (LON_MAX_E5 - LON_MIN_E5 + MACRO_STEP - 1) // MACRO_STEP  # 20
MACRO_H = (LAT_MAX_E5 - LAT_MIN_E5 + MACRO_STEP - 1) // MACRO_STEP  # 21

DETAIL_STEP = 5000     # 0.05 deg (~5.5 km) for Z12..Z16
DETAIL_W = (LON_MAX_E5 - LON_MIN_E5 + DETAIL_STEP - 1) // DETAIL_STEP  # 194
DETAIL_H = (LAT_MAX_E5 - LAT_MIN_E5 + DETAIL_STEP - 1) // DETAIL_STEP  # 206

# Road class mapping (lower = more important)
HW_CLASS = {
    "motorway": 0, "motorway_link": 0,
    "trunk": 1, "trunk_link": 1,
    "primary": 2, "primary_link": 2,
    "secondary": 3, "secondary_link": 3,
    "tertiary": 4, "tertiary_link": 4,
    "residential": 5, "living_street": 5, "road": 5,
    "unclassified": 6, "service": 6,
}

# Routing speeds (km/h) per road class
HW_SPEED_CLASS = {0: 80, 1: 65, 2: 55, 3: 45, 4: 35, 5: 25, 6: 22}

# POI categories: (cat_id, priority) — lower prio = shown earlier
PLACE_CAT = {
    "city": (1, 0),
    "town": (2, 1),
    "village": (3, 2),
    "suburb": (4, 2),
    "neighbourhood": (4, 3),
    "quarter": (4, 3),
    "hamlet": (3, 3),
    "locality": (4, 3),
}
AMENITY_CAT = {
    "fuel": (5, 2),
    "hospital": (6, 1),
    "clinic": (6, 3),
    "pharmacy": (7, 3),
    "restaurant": (9, 3),
    "cafe": (9, 4),
    "fast_food": (9, 4),
    "bank": (10, 3),
    "atm": (10, 3),
    "school": (11, 3),
    "college": (11, 2),
    "university": (11, 1),
    "place_of_worship": (12, 3),
    "parking": (13, 4),
    "police": (14, 2),
    "bus_station": (16, 1),
}
SHOP_PRIORITY_KEEP = {
    "supermarket", "mall", "convenience", "department_store", "car",
    "car_repair", "car_parts", "tyres", "hardware", "electronics",
    "mobile_phone", "chemist", "bakery", "general", "clothes", "market",
}


def clean_ascii(s: str, max_len: int = 31) -> str:
    if not s:
        return ""
    norm = unicodedata.normalize("NFKD", s).encode("ascii", "ignore").decode("ascii")
    out = "".join(c if 32 <= ord(c) < 127 else " " for c in norm)
    out = " ".join(out.split())
    if len(out) > max_len:
        out = out[:max_len].rstrip()
    return out


def pick_name(tags) -> str:
    for k in ("name:en", "name", "int_name"):
        v = tags.get(k)
        if v:
            a = clean_ascii(v, 31)
            if len(a) >= 2:
                return a
    ref = tags.get("ref")
    if ref:
        a = clean_ascii(ref.split(";")[0], 16)
        if a:
            return a
    return ""


def rdp_e5(pts, eps_e5):
    """Iterative Douglas-Peucker simplification on (lat_e5, lon_e5) list."""
    n = len(pts)
    if n <= 2 or eps_e5 <= 0:
        return pts
    keep = bytearray(n)
    keep[0] = 1
    keep[n - 1] = 1
    eps2 = eps_e5 * eps_e5
    stack = [(0, n - 1)]
    while stack:
        a, b = stack.pop()
        if b - a <= 1:
            continue
        ay, ax = pts[a]
        by, bx = pts[b]
        dx, dy = bx - ax, by - ay
        l2 = dx * dx + dy * dy
        best_d2 = -1
        best_i = a
        for i in range(a + 1, b):
            py, px = pts[i]
            if l2 == 0:
                d2 = (px - ax) * (px - ax) + (py - ay) * (py - ay)
            else:
                t = ((px - ax) * dx + (py - ay) * dy) / l2
                if t < 0.0:
                    t = 0.0
                elif t > 1.0:
                    t = 1.0
                qx = ax + t * dx
                qy = ay + t * dy
                d2 = (px - qx) * (px - qx) + (py - qy) * (py - qy)
            if d2 > best_d2:
                best_d2 = d2
                best_i = i
        if best_d2 > eps2:
            keep[best_i] = 1
            stack.append((a, best_i))
            stack.append((best_i, b))
    return [pts[i] for i in range(n) if keep[i]]


def clip_polyline_to_tile(pts, lat0, lon0, step):
    """Clip polyline into exact sub-runs inside [lat0..lat0+step, lon0..lon0+step] (Liang-Barsky)."""
    lat1, lon1 = lat0 + step, lon0 + step
    runs = []
    cur = []

    def clip_seg(a, b):
        # x = lon, y = lat
        y0, x0 = a
        y1, x1 = b
        dx, dy = x1 - x0, y1 - y0
        t0, t1 = 0.0, 1.0
        for p, q in ((-dx, x0 - lon0), (dx, lon1 - x0), (-dy, y0 - lat0), (dy, lat1 - y0)):
            if p == 0:
                if q < 0:
                    return None
            else:
                r = q / p
                if p < 0:
                    if r > t1:
                        return None
                    if r > t0:
                        t0 = r
                else:
                    if r < t0:
                        return None
                    if r < t1:
                        t1 = r
        p0 = (int(round(y0 + t0 * dy)), int(round(x0 + t0 * dx)))
        p1 = (int(round(y0 + t1 * dy)), int(round(x0 + t1 * dx)))
        return p0, p1

    for i in range(len(pts) - 1):
        res = clip_seg(pts[i], pts[i + 1])
        if res is None:
            if len(cur) >= 2:
                runs.append(cur)
            cur = []
            continue
        c0, c1 = res
        if not cur:
            cur.append(c0)
        elif cur[-1] != c0:
            if len(cur) >= 2:
                runs.append(cur)
            cur = [c0]
        if cur[-1] != c1:
            cur.append(c1)
    if len(cur) >= 2:
        runs.append(cur)
    return runs


def quantize_u16(pts, lat0, lon0, step):
    scale = 65535.0 / step
    out = []
    prev = None
    for lat, lon in pts:
        lx = int(round((lon - lon0) * scale))
        ly = int(round((lat - lat0) * scale))
        if lx < 0:
            lx = 0
        elif lx > 65535:
            lx = 65535
        if ly < 0:
            ly = 0
        elif ly > 65535:
            ly = 65535
        if (lx, ly) != prev:
            out.append((lx, ly))
            prev = (lx, ly)
    return out


def pack_tile(ways, polys, pois):
    """Pack a single macro or detail tile into compact binary bytes."""
    strs = bytearray()
    str_map = {}

    def intern(s: str) -> int:
        if not s:
            return 0xFFFF
        off = str_map.get(s)
        if off is not None:
            return off
        if len(strs) + len(s) + 1 >= 65535:
            return 0xFFFF
        off = len(strs)
        strs.extend(s.encode("ascii"))
        strs.append(0)
        str_map[s] = off
        return off

    # Cap extreme urban tiles smoothly so WinCE RAM/cache stays bounded
    def way_rank(w):
        c = w[0]
        if c == 7:
            return (1, c)   # rivers/canals before minor streets
        if c <= 4:
            return (0, c)   # highways..tertiary first
        if c == 5:
            return (2, c)   # residential streets
        if c == 8:
            return (3, c)   # rail
        return (4, c)       # unclassified/service
    ways.sort(key=way_rank)
    if len(ways) > 1200:
        ways = ways[:1200]
    if len(polys) > 250:
        polys = polys[:250]
    pois.sort(key=lambda p: (p[1], p[0]))  # priority first
    if len(pois) > 200:
        pois = pois[:200]

    body = bytearray()
    n_w = 0
    for cls, flags, nm, qpts in ways:
        if len(qpts) < 2:
            continue
        if len(qpts) > 255:
            qpts = qpts[:255]
        body.extend(struct.pack("<BBHH", cls, flags, intern(nm), len(qpts)))
        for lx, ly in qpts:
            body.extend(struct.pack("<HH", lx, ly))
        n_w += 1

    n_p = 0
    for pcls, nm, qpts in polys:
        if len(qpts) < 3:
            continue
        if len(qpts) > 128:
            qpts = qpts[:128]
        body.extend(struct.pack("<BBHH", pcls, 0, intern(nm), len(qpts)))
        for lx, ly in qpts:
            body.extend(struct.pack("<HH", lx, ly))
        n_p += 1

    n_o = 0
    for cat, prio, lx, ly, nm in pois:
        noff = intern(nm)
        if noff == 0xFFFF and cat <= 4:
            continue
        body.extend(struct.pack("<BBHHH", cat, prio, lx, ly, noff))
        n_o += 1

    total = 16 + len(body) + len(strs)
    hdr = struct.pack("<HHHHII", n_w, n_p, n_o, 0, len(strs), total)
    return hdr + body + strs


class KvecExtractor(osmium.SimpleHandler):
    def __init__(self):
        super().__init__()
        self.macro_ways = collections.defaultdict(list)
        self.macro_polys = collections.defaultdict(list)
        self.macro_pois = collections.defaultdict(list)

        self.detail_ways = collections.defaultdict(list)
        self.detail_polys = collections.defaultdict(list)
        self.detail_pois = collections.defaultdict(list)

        # Search index entries (deduplicated by lowercase name + coarse cell)
        self.places = []
        self.seen_places = set()

        # Routing graph (motorway/trunk/primary/secondary/tertiary)
        self.rways = []          # (cls, name, [node_ids])
        self.node_deg = collections.Counter()
        self.rnode_pos = {}      # node_id -> (lat_e5, lon_e5)

        self.cnt_ways = 0
        self.cnt_pois = 0
        self.cnt_polys = 0
        self.seen_streets = set()

    def _in_bbox(self, lat_e5, lon_e5):
        return LAT_MIN_E5 <= lat_e5 <= LAT_MAX_E5 and LON_MIN_E5 <= lon_e5 <= LON_MAX_E5

    def _add_search(self, nm, lat_e5, lon_e5, cat, prio):
        if not nm or len(nm) < 2:
            return
        key = (nm.lower(), lat_e5 // 10000, lon_e5 // 10000)
        if key in self.seen_places:
            return
        self.seen_places.add(key)
        self.places.append((nm.lower(), nm, lat_e5, lon_e5, cat, prio))

    def _add_poi(self, lat_e5, lon_e5, nm, cat, prio):
        if not self._in_bbox(lat_e5, lon_e5):
            return
        tx = (lon_e5 - LON_MIN_E5) // DETAIL_STEP
        ty = (lat_e5 - LAT_MIN_E5) // DETAIL_STEP
        if 0 <= tx < DETAIL_W and 0 <= ty < DETAIL_H:
            lat0 = LAT_MIN_E5 + ty * DETAIL_STEP
            lon0 = LON_MIN_E5 + tx * DETAIL_STEP
            lx = max(0, min(65535, int(round((lon_e5 - lon0) * 65535.0 / DETAIL_STEP))))
            ly = max(0, min(65535, int(round((lat_e5 - lat0) * 65535.0 / DETAIL_STEP))))
            self.detail_pois[ty * DETAIL_W + tx].append((cat, prio, lx, ly, nm))
            self.cnt_pois += 1

        if cat in (1, 2):  # cities & towns also go on macro Z5..Z11 layer
            mx = (lon_e5 - LON_MIN_E5) // MACRO_STEP
            my = (lat_e5 - LAT_MIN_E5) // MACRO_STEP
            if 0 <= mx < MACRO_W and 0 <= my < MACRO_H:
                lat0 = LAT_MIN_E5 + my * MACRO_STEP
                lon0 = LON_MIN_E5 + mx * MACRO_STEP
                lx = max(0, min(65535, int(round((lon_e5 - lon0) * 65535.0 / MACRO_STEP))))
                ly = max(0, min(65535, int(round((lat_e5 - lat0) * 65535.0 / MACRO_STEP))))
                self.macro_pois[my * MACRO_W + mx].append((cat, prio, lx, ly, nm))

        # Keep named places, towns, villages, suburbs, fuel, hospitals, major shops in search index
        if nm and (cat <= 4 or cat in (5, 6, 11, 16) or prio <= 2):
            self._add_search(nm, lat_e5, lon_e5, cat, prio)

    def node(self, n):
        if not n.tags:
            return
        loc = n.location
        if not loc.valid():
            return
        lat_e5 = int(round(loc.lat * 100000))
        lon_e5 = int(round(loc.lon * 100000))
        if not self._in_bbox(lat_e5, lon_e5):
            return

        tags = n.tags
        pl = tags.get("place")
        if pl and pl in PLACE_CAT:
            cat, prio = PLACE_CAT[pl]
            nm = pick_name(tags)
            if nm:
                self._add_poi(lat_e5, lon_e5, nm, cat, prio)
            return

        am = tags.get("amenity")
        if am and am in AMENITY_CAT:
            cat, prio = AMENITY_CAT[am]
            nm = pick_name(tags)
            if not nm:
                nm = am.replace("_", " ").title()[:24]
            self._add_poi(lat_e5, lon_e5, nm, cat, prio)
            return

        sh = tags.get("shop")
        if sh and sh in SHOP_PRIORITY_KEEP:
            nm = pick_name(tags)
            self._add_poi(lat_e5, lon_e5, nm if nm else sh.replace("_", " ").title()[:20], 8, 3)
            return

        rl = tags.get("railway")
        if rl in ("station", "halt"):
            nm = pick_name(tags)
            if nm:
                self._add_poi(lat_e5, lon_e5, nm, 16, 2)

    def way(self, w):
        if len(w.nodes) < 2 or not w.tags:
            return
        tags = w.tags
        hw = tags.get("highway")
        ww = tags.get("waterway")
        nat = tags.get("natural")
        lu = tags.get("landuse")
        lei = tags.get("leisure")
        rl = tags.get("railway")

        is_road = hw in HW_CLASS
        is_water_line = (ww in ("river", "canal"))
        is_rail = (rl == "rail")
        is_poly = (nat == "water" or lu in ("reservoir", "basin") or lei in ("park", "garden") or lu in ("forest", "wood") or tags.get("aeroway") == "aerodrome")

        if not (is_road or is_water_line or is_rail or is_poly):
            return

        pts = []
        nids = []
        any_in = False
        for nd in w.nodes:
            if not nd.location.valid():
                continue
            lat_e5 = int(round(nd.location.lat * 100000))
            lon_e5 = int(round(nd.location.lon * 100000))
            pts.append((lat_e5, lon_e5))
            nids.append(nd.ref)
            if not any_in and self._in_bbox(lat_e5, lon_e5):
                any_in = True
        if len(pts) < 2 or not any_in:
            return

        nm = pick_name(tags)

        # ---- Polygon (water, park, forest, airport) ----
        if is_poly and len(pts) >= 4:
            if nat == "water" or lu in ("reservoir", "basin"):
                pcls = 0
            elif tags.get("aeroway") == "aerodrome":
                pcls = 2
            else:
                pcls = 1
            simp = rdp_e5(pts, 40)  # ~40 m
            if len(simp) >= 3:
                lat_min = min(p[0] for p in simp)
                lat_max = max(p[0] for p in simp)
                lon_min = min(p[1] for p in simp)
                lon_max = max(p[1] for p in simp)
                tx0 = max(0, (lon_min - LON_MIN_E5) // DETAIL_STEP)
                tx1 = min(DETAIL_W - 1, (lon_max - LON_MIN_E5) // DETAIL_STEP)
                ty0 = max(0, (lat_min - LAT_MIN_E5) // DETAIL_STEP)
                ty1 = min(DETAIL_H - 1, (lat_max - LAT_MIN_E5) // DETAIL_STEP)
                if (tx1 - tx0 + 1) * (ty1 - ty0 + 1) <= 16:
                    for ty in range(ty0, ty1 + 1):
                        lat0 = LAT_MIN_E5 + ty * DETAIL_STEP
                        for tx in range(tx0, tx1 + 1):
                            lon0 = LON_MIN_E5 + tx * DETAIL_STEP
                            cp = [(max(lat0, min(lat0 + DETAIL_STEP, p[0])), max(lon0, min(lon0 + DETAIL_STEP, p[1]))) for p in simp]
                            qp = quantize_u16(cp, lat0, lon0, DETAIL_STEP)
                            if len(qp) >= 3:
                                self.detail_polys[ty * DETAIL_W + tx].append((pcls, nm, qp))
                                self.cnt_polys += 1
                if pcls == 0 and (lat_max - lat_min > 800 or lon_max - lon_min > 800):
                    mx0 = max(0, (lon_min - LON_MIN_E5) // MACRO_STEP)
                    mx1 = min(MACRO_W - 1, (lon_max - LON_MIN_E5) // MACRO_STEP)
                    my0 = max(0, (lat_min - LAT_MIN_E5) // MACRO_STEP)
                    my1 = min(MACRO_H - 1, (lat_max - LAT_MIN_E5) // MACRO_STEP)
                    if (mx1 - mx0 + 1) * (my1 - my0 + 1) <= 9:
                        ms = rdp_e5(simp, 180)
                        for my in range(my0, my1 + 1):
                            lat0 = LAT_MIN_E5 + my * MACRO_STEP
                            for mx in range(mx0, mx1 + 1):
                                lon0 = LON_MIN_E5 + mx * MACRO_STEP
                                cp = [(max(lat0, min(lat0 + MACRO_STEP, p[0])), max(lon0, min(lon0 + MACRO_STEP, p[1]))) for p in ms]
                                qp = quantize_u16(cp, lat0, lon0, MACRO_STEP)
                                if len(qp) >= 3:
                                    self.macro_polys[my * MACRO_W + mx].append((pcls, nm, qp))
                if pcls == 0 and nm:
                    mid = simp[len(simp) // 2]
                    self._add_search(nm, mid[0], mid[1], 15, 3)
            return

        # ---- Line feature (roads, rivers, rail) ----
        if is_road:
            cls = HW_CLASS[hw]
            # Prefer ref (NH9, MDR108) for highways on map labels
            ref = tags.get("ref")
            if cls <= 3 and ref:
                rnm = clean_ascii(ref.split(";")[0], 14)
                if rnm:
                    nm = rnm
            flags = 1 if tags.get("oneway") == "yes" else 0
            if tags.get("bridge") == "yes":
                flags |= 2
            # Add named roads (cls <= 5) to search index at midpoint (dedup per 0.1 deg)
            if nm and cls <= 5:
                mid = pts[len(pts) // 2]
                if not (nm.startswith("NH") or nm.startswith("SH")):
                    skey = (nm.lower(), mid[0] // 20000, mid[1] // 20000)
                    if skey not in self.seen_streets and len(self.seen_streets) < 80000:
                        self.seen_streets.add(skey)
                        self._add_search(nm, mid[0], mid[1], 17, 3 if cls <= 3 else 4)
            # Add cls <= 4 (motorway..tertiary) with true one-way direction to offline routing graph!
            if cls <= 4 and len(nids) == len(pts) and len(nids) >= 2:
                ow_tag = (tags.get("oneway") or "").lower()
                junc = (tags.get("junction") or "").lower()
                if ow_tag in ("yes", "1", "true") or junc == "roundabout":
                    ow = 1
                elif ow_tag in ("-1", "reverse"):
                    ow = -1
                else:
                    ow = 0
                self.rways.append((cls, ow, nm, nids))
                self.node_deg[nids[0]] += 2  # force endpoints kept
                self.node_deg[nids[-1]] += 2
                for i in range(1, len(nids) - 1):
                    self.node_deg[nids[i]] += 1
                for i, nid in enumerate(nids):
                    self.rnode_pos[nid] = pts[i]
        elif is_water_line:
            cls = 7
            flags = 0
        else:
            cls = 8
            flags = 0

        # Simplify for detail tiles (tight ~18m for streets, ~35m for minor lanes)
        eps_d = 12 if cls <= 4 else (22 if cls == 5 else 35)
        dpts = rdp_e5(pts, eps_d)
        # Skip tiny unmarked service/driveway stubs (< 40m) to keep 5-state file crisp & compact
        if cls == 6 and not nm and len(dpts) == 2:
            if abs(dpts[0][0] - dpts[1][0]) + abs(dpts[0][1] - dpts[1][1]) < 40:
                return

        lat_min = min(p[0] for p in dpts)
        lat_max = max(p[0] for p in dpts)
        lon_min = min(p[1] for p in dpts)
        lon_max = max(p[1] for p in dpts)
        tx0 = max(0, (lon_min - LON_MIN_E5) // DETAIL_STEP)
        tx1 = min(DETAIL_W - 1, (lon_max - LON_MIN_E5) // DETAIL_STEP)
        ty0 = max(0, (lat_min - LAT_MIN_E5) // DETAIL_STEP)
        ty1 = min(DETAIL_H - 1, (lat_max - LAT_MIN_E5) // DETAIL_STEP)
        for ty in range(ty0, ty1 + 1):
            lat0 = LAT_MIN_E5 + ty * DETAIL_STEP
            for tx in range(tx0, tx1 + 1):
                lon0 = LON_MIN_E5 + tx * DETAIL_STEP
                for seg in clip_polyline_to_tile(dpts, lat0, lon0, DETAIL_STEP):
                    qp = quantize_u16(seg, lat0, lon0, DETAIL_STEP)
                    if len(qp) >= 2:
                        self.detail_ways[ty * DETAIL_W + tx].append((cls, flags, nm, qp))
                        self.cnt_ways += 1

        # Macro layer (Z5..Z11): NH/trunk/primary/secondary highways + rivers only
        if cls <= 3 or cls == 7:
            mpts = rdp_e5(dpts, 80 if cls <= 2 else 140)
            mx0 = max(0, (lon_min - LON_MIN_E5) // MACRO_STEP)
            mx1 = min(MACRO_W - 1, (lon_max - LON_MIN_E5) // MACRO_STEP)
            my0 = max(0, (lat_min - LAT_MIN_E5) // MACRO_STEP)
            my1 = min(MACRO_H - 1, (lat_max - LAT_MIN_E5) // MACRO_STEP)
            for my in range(my0, my1 + 1):
                lat0 = LAT_MIN_E5 + my * MACRO_STEP
                for mx in range(mx0, mx1 + 1):
                    lon0 = LON_MIN_E5 + mx * MACRO_STEP
                    for seg in clip_polyline_to_tile(mpts, lat0, lon0, MACRO_STEP):
                        qp = quantize_u16(seg, lat0, lon0, MACRO_STEP)
                        if len(qp) >= 2:
                            self.macro_ways[my * MACRO_W + mx].append((cls, flags, nm, qp))


def dist_km(a, b):
    dy = (b[0] - a[0]) * 1.1132e-3
    dx = (b[1] - a[1]) * 0.995e-3
    return math.hypot(dx, dy)


def write_kvec(out_path, ext: KvecExtractor):
    """Write map_5states.kvec with macro + detail tile directories."""
    macro_n = MACRO_W * MACRO_H
    detail_n = DETAIL_W * DETAIL_H
    # Header = 48 B; Macro dir = macro_n * 8 B (off, sz); Detail dir = detail_n * 8 B (off, sz)
    hdr_sz = 48
    macro_dir_off = hdr_sz
    detail_dir_off = macro_dir_off + macro_n * 8
    data_start = detail_dir_off + detail_n * 8

    macro_dir = bytearray(macro_n * 8)
    detail_dir = bytearray(detail_n * 8)

    with open(out_path, "wb") as f:
        f.write(b"\0" * data_start)
        off = data_start
        m_used = 0
        for tid in sorted(set(ext.macro_ways) | set(ext.macro_polys) | set(ext.macro_pois)):
            blob = pack_tile(ext.macro_ways[tid], ext.macro_polys[tid], ext.macro_pois[tid])
            if len(blob) <= 16:
                continue
            f.write(blob)
            struct.pack_into("<II", macro_dir, tid * 8, off, len(blob))
            off += len(blob)
            m_used += 1

        d_used = 0
        for tid in sorted(set(ext.detail_ways) | set(ext.detail_polys) | set(ext.detail_pois)):
            blob = pack_tile(ext.detail_ways[tid], ext.detail_polys[tid], ext.detail_pois[tid])
            if len(blob) <= 16:
                continue
            f.write(blob)
            struct.pack_into("<II", detail_dir, tid * 8, off, len(blob))
            off += len(blob)
            d_used += 1

        f.seek(0)
        hdr = struct.pack(
            "<4sIIIIIIIIIHH",
            b"KVEC", 1,
            LAT_MIN_E5, LAT_MAX_E5,
            LON_MIN_E5, LON_MAX_E5,
            MACRO_STEP, DETAIL_STEP,
            macro_dir_off, detail_dir_off,
            MACRO_W, MACRO_H,
        )
        hdr += struct.pack("<HH", DETAIL_W, DETAIL_H)
        assert len(hdr) == hdr_sz
        f.write(hdr)
        f.write(macro_dir)
        f.write(detail_dir)
    print(f"Wrote {out_path}: {off/(1024*1024):.1f} MB ({m_used} macro tiles, {d_used} detail tiles)")


def write_places(out_path, ext: KvecExtractor):
    """Write alphabetically sorted offline search index (places.idx)."""
    ext.places.sort(key=lambda p: (p[0], p[5]))
    strs = bytearray()
    str_map = {}
    entries = bytearray()
    for _, nm, lat, lon, cat, prio in ext.places:
        soff = str_map.get(nm)
        if soff is None:
            soff = len(strs)
            strs.extend(nm.encode("ascii"))
            strs.append(0)
            str_map[nm] = soff
        entries.extend(struct.pack("<iiIBBH", lat, lon, soff, cat, prio, len(nm)))
    str_off = 16 + len(entries)
    with open(out_path, "wb") as f:
        f.write(struct.pack("<4sIII", b"KPLC", 1, len(ext.places), str_off))
        f.write(entries)
        f.write(strs)
    print(f"Wrote {out_path}: {os.path.getsize(out_path)/(1024*1024):.2f} MB ({len(ext.places)} searchable places)")


def _pt_line_dist_m(p, a, b):
    ay, ax = a
    by, bx = b
    py, px = p
    dx = (bx - ax) * 0.98
    dy = (by - ay) * 1.1132
    l2 = dx * dx + dy * dy
    if l2 <= 1e-6:
        return math.hypot((px - ax) * 0.98, (py - ay) * 1.1132)
    t = ((px - ax) * 0.98 * dx + (py - ay) * 1.1132 * dy) / l2
    t = 0.0 if t < 0.0 else (1.0 if t > 1.0 else t)
    qx = ax * 0.98 + t * dx
    qy = ay * 1.1132 + t * dy
    return math.hypot(px * 0.98 - qx, py * 1.1132 - qy)


def write_routing_graph(out_path, ext: KvecExtractor):
    """Collapse straight degree-2 chains & write CSR offline routing graph (routes.krg, KRG2).

    Improvements over KRG1:
      - 1-meter edge length (u16 dist_m, 1..65535 m) instead of 0.1 km rounding (fixes highway penalty!)
      - Respects oneway=yes/1/true, junction=roundabout, and oneway=-1
      - Keeps residential streets (cls <= 5) for real street-to-street routing
      - Preserves curve bends deviating > 50 m from the straight chord
    """
    kept_id = {}
    nodes = []  # (lat_e5, lon_e5)

    def get_knode(nid):
        idx = kept_id.get(nid)
        if idx is None:
            idx = len(nodes)
            kept_id[nid] = idx
            nodes.append(ext.rnode_pos[nid])
        return idx

    adj = collections.defaultdict(list)
    str_map = {}
    strs = bytearray()

    def intern(s: str) -> int:
        if not s:
            return 0xFFFFFFFF
        off = str_map.get(s)
        if off is not None:
            return off
        off = len(strs)
        strs.extend(s.encode("ascii"))
        strs.append(0)
        str_map[s] = off
        return off

    edge_count = 0
    for cls, ow, nm, nids in ext.rways:
        spd = HW_SPEED_CLASS.get(cls, 25)
        noff = intern(nm)
        start_i = 0
        for i in range(1, len(nids)):
            split_here = (i == len(nids) - 1 or ext.node_deg[nids[i]] >= 2)
            # Also split on sharp curves so routes hug highways & mountain roads cleanly
            if not split_here and i - start_i >= 2 and cls <= 4:
                a_pos = ext.rnode_pos[nids[start_i]]
                b_pos = ext.rnode_pos[nids[i]]
                mid_pos = ext.rnode_pos[nids[(start_i + i) // 2]]
                if _pt_line_dist_m(mid_pos, a_pos, b_pos) > 55.0:
                    split_here = True
            if split_here:
                seg_nids = nids[start_i:i + 1]
                start_i = i
                if seg_nids[0] == seg_nids[-1]:
                    continue
                d_km = 0.0
                for k in range(len(seg_nids) - 1):
                    d_km += dist_km(ext.rnode_pos[seg_nids[k]], ext.rnode_pos[seg_nids[k + 1]])
                dist_m = max(1, min(65535, int(round(d_km * 1000.0))))
                u = get_knode(seg_nids[0])
                v = get_knode(seg_nids[-1])
                if ow >= 0:
                    adj[u].append((v, dist_m, spd, noff))
                    edge_count += 1
                if ow <= 0:
                    adj[v].append((u, dist_m, spd, noff))
                    edge_count += 1

    # CSR packing (KRG2):
    #   Header (24 B): "KRG2", ver=2, n_nodes, n_edges, edge_off, str_off
    #   Nodes (16 B each): i32 lat_e5, i32 lon_e5, u32 first_edge, u16 edge_cnt, u16 pad
    #   Edges (12 B each): u32 to_node, u16 dist_m (meters!), u8 speed_kmh, u8 pad, u32 name_off
    node_buf = bytearray()
    edge_buf = bytearray()
    ecur = 0
    for u in range(len(nodes)):
        lat, lon = nodes[u]
        el = adj.get(u, ())
        node_buf.extend(struct.pack("<iiIHH", lat, lon, ecur, len(el), 0))
        for v, dist_m, spd, noff in el:
            edge_buf.extend(struct.pack("<IHBBI", v, dist_m, spd, 0, noff))
        ecur += len(el)

    edge_off = 24 + len(node_buf)
    str_off = edge_off + len(edge_buf)
    with open(out_path, "wb") as f:
        f.write(struct.pack("<4sIIIII", b"KRG2", 2, len(nodes), ecur, edge_off, str_off))
        f.write(node_buf)
        f.write(edge_buf)
        f.write(strs)
    print(f"Wrote {out_path} (KRG2): {os.path.getsize(out_path)/(1024*1024):.2f} MB ({len(nodes):,} nodes, {ecur:,} directed edges)")


def main():
    args = sys.argv[1:]
    routes_only = False
    if "--routes-only" in args:
        routes_only = True
        args.remove("--routes-only")
    if len(args) < 2:
        sys.exit("Usage: python3 tools/build_kvec_5states.py [--routes-only] <input.osm.pbf> <out_dir>")
    pbf, out_dir = args[0], args[1]
    os.makedirs(out_dir, exist_ok=True)
    t0 = time.time()
    ext = KvecExtractor()
    if routes_only:
        print(f"Parsing {pbf} (ROUTES ONLY -> KRG2, cls<=4, oneway, 1m precision, curves)...")
        fp = (
            osmium.FileProcessor(pbf)
            .with_locations(storage="flex_mem")
            .with_filter(osmium.filter.EntityFilter(osmium.osm.WAY))
            .with_filter(osmium.filter.EmptyTagFilter())
            .with_filter(osmium.filter.KeyFilter("highway"))
        )
        seen = 0
        for obj in fp:
            tags = obj.tags
            hw = tags.get("highway")
            if hw not in HW_CLASS or HW_CLASS[hw] > 4:
                continue
            pts = []
            nids = []
            any_in = False
            for nd in obj.nodes:
                if not nd.location.valid():
                    continue
                lat_e5 = int(round(nd.location.lat * 100000))
                lon_e5 = int(round(nd.location.lon * 100000))
                pts.append((lat_e5, lon_e5))
                nids.append(nd.ref)
                if not any_in and ext._in_bbox(lat_e5, lon_e5):
                    any_in = True
            if len(pts) < 2 or not any_in:
                continue
            cls = HW_CLASS[hw]
            nm = pick_name(tags)
            ref = tags.get("ref")
            if cls <= 3 and ref:
                rnm = clean_ascii(ref.split(";")[0], 14)
                if rnm:
                    nm = rnm
            ow_tag = (tags.get("oneway") or "").lower()
            junc = (tags.get("junction") or "").lower()
            if ow_tag in ("yes", "1", "true") or junc == "roundabout":
                ow = 1
            elif ow_tag in ("-1", "reverse"):
                ow = -1
            else:
                ow = 0
            ext.rways.append((cls, ow, nm, nids))
            ext.node_deg[nids[0]] += 2
            ext.node_deg[nids[-1]] += 2
            for i in range(1, len(nids) - 1):
                ext.node_deg[nids[i]] += 1
            for i, nid in enumerate(nids):
                ext.rnode_pos[nid] = pts[i]
            seen += 1
            if seen % 200000 == 0:
                print(f"  ...{seen:,} routing ways ({time.time()-t0:.1f}s)")
        print(f"Parsed {seen:,} routing ways in {time.time()-t0:.1f}s")
        write_routing_graph(os.path.join(out_dir, "routes.krg"), ext)
        print(f"Done in {time.time()-t0:.1f}s!")
        return

    print(f"Parsing {pbf} (5 states: HR + DL + HP + RJ + PB) with C++ KeyFilter...")
    fp = (
        osmium.FileProcessor(pbf)
        .with_locations(storage="flex_mem")
        .with_filter(osmium.filter.EntityFilter(osmium.osm.NODE | osmium.osm.WAY))
        .with_filter(osmium.filter.EmptyTagFilter())
        .with_filter(osmium.filter.KeyFilter(
            "place", "amenity", "shop", "railway",
            "highway", "waterway", "natural", "landuse", "leisure", "aeroway"
        ))
    )
    seen = 0
    for obj in fp:
        if obj.is_node():
            ext.node(obj)
        elif obj.is_way():
            ext.way(obj)
        seen += 1
        if seen % 250000 == 0:
            print(f"  ...{seen:,} filtered objects ({time.time()-t0:.1f}s) | ways={ext.cnt_ways:,} pois={ext.cnt_pois:,} rways={len(ext.rways):,}")
    print(f"Parsed {seen:,} filtered objects in {time.time()-t0:.1f}s: {ext.cnt_ways:,} ways, {ext.cnt_polys:,} polys, {ext.cnt_pois:,} pois, {len(ext.places):,} places")

    write_kvec(os.path.join(out_dir, "map_5states.kvec"), ext)
    write_places(os.path.join(out_dir, "places.idx"), ext)
    write_routing_graph(os.path.join(out_dir, "routes.krg"), ext)
    print(f"All done in {time.time()-t0:.1f}s!")


if __name__ == "__main__":
    main()
