#!/usr/bin/env python3
"""Build a real offline road-routing graph (dist/KWID/MAP/roads.pak) using OSRM
so MAP.EXE computes REAL road-following routes (NH-9, MDR-108, NH-52, Hisar-Bhiwani Rd, etc.),
real road distance, ETA, and road/highway names offline on WinCE 6 MIPS32!

Binary format (little-endian):
  Header (16 bytes):
    magic[4] = b"KRTS"
    uint32 version = 1
    uint32 num_nodes
    uint32 num_edges
  Nodes (num_nodes * 40 bytes):
    int32 lat_e4
    int32 lon_e4
    char  name[32]  (NUL-terminated ASCII)
  Edges (variable length):
    uint16 u, v
    uint16 dist_x10  (road distance in tenths of km)
    uint16 dur_min   (estimated driving minutes)
    uint16 npts      (polyline vertices from u -> v)
    char   road[24]  (highway / road label, e.g. "NH-9 / Delhi Rd")
    npts * (int32 lat_e4, int32 lon_e4)
"""
import json
import math
import os
import struct
import time
import urllib.request

OUT_PAK = "/home/antigravity/kwid-wince-mod/dist/KWID/MAP/roads.pak"

# Key nodes matching MAP.EXE search places + Hisar-Hansi local road junctions (from car GPS photo!)
NODES = [
    ("Hisar Center",        291492, 757217),  # 0
    ("Hisar Bus Stand",     291605, 757367),  # 1
    ("Hisar Railway Stn",   291696, 757229),  # 2
    ("Hisar Airport",       291794, 757553),  # 3
    ("HAU Hisar Univ",      291463, 757054),  # 4
    ("GJUS&T Hisar",        291716, 757343),  # 5
    ("Jindal Park Hisar",   291274, 757503),  # 6
    ("Town Park Hisar",     291418, 757322),  # 7
    ("Sector 14 Hisar",     291529, 757098),  # 8
    ("Model Town Hisar",    291326, 757310),  # 9
    ("Urban Estate Hisar",  291367, 757435),  # 10
    ("Satrod Kalan",        291236, 757919),  # 11 (on NH-9)
    ("Mayyar NH-9",         291088, 758341),  # 12 (on NH-9)
    ("Dabra Chowk",         291045, 757420),  # 13
    ("Gangwa",              290780, 757090),  # 14
    ("Umra / MDR-108",      291010, 758820),  # 15 (on NH-9)
    ("Hansi, Haryana",      290990, 759615),  # 16 (on NH-9)
    ("Barwala, Haryana",    293622, 759058),  # 17
    ("Agroha, Haryana",     293326, 756256),  # 18
    ("Sirsa, Haryana",      295349, 750290),  # 19
    ("Fatehabad, Haryana",  295153, 754555),  # 20
    ("Bhiwani, Haryana",    287975, 761322),  # 21
    ("Rohtak, Haryana",     288955, 766066),  # 22
    ("Jind, Haryana",       293160, 763161),  # 23
    ("Gurugram",            284595, 770266),  # 24
    ("New Delhi",           286139, 772090),  # 25
    ("Noida",               285355, 773910),  # 26
    ("Faridabad",           284089, 773178),  # 27
    ("Chandigarh",          307333, 767794),  # 28
    ("Ambala",              303782, 767767),  # 29
    ("Panipat",             293909, 769635),  # 30
    ("Karnal",              296857, 769905),  # 31
    ("Ludhiana",            309010, 758573),  # 32
    ("Amritsar",            316340, 748723),  # 33
    ("Jaipur",              269124, 757873),  # 34
    ("Agra",                271767, 780081),  # 35
    ("Dehradun",            303165, 780322),  # 36
    ("Shimla",              311048, 771734),  # 37
    ("Mundhal",             289310, 761860),  # 38
    ("Meham",               289670, 762980),  # 39
    ("Tosham",              288680, 759020),  # 40
    ("Siwani",              289180, 756180),  # 41
    ("Narnaund",            292240, 761400),  # 42
    ("Bahadurgarh",         286920, 769350),  # 43
    ("Satrod Khurd",        291288, 757780),  # 44 (on NH-9)
    ("Hisar Cantt",         291170, 758120),  # 45 (on NH-9)
    ("Kaimri",              290916, 757553),  # 46
    ("Mirzapur",            291720, 758070),  # 47
    ("Raipur",              291960, 757860),  # 48
    ("Ladwa",               290606, 758070),  # 49 (on MDR-108)
    ("Sultanpur",           290730, 758520),  # 50
    ("Kharar Alipur",       290680, 758910),  # 51
    ("Dhansu",              292210, 757510),  # 52
    ("Talwandi Rana",       292160, 757970),  # 53
    ("Azad Nagar",          291260, 757120),  # 54
    ("Dabra Village",       290950, 757410),  # 55
]

# Real road-network edges: (u, v, fallback_road_name)
EDGES = [
    # Inside Hisar city & immediate surroundings
    (0, 1, "NH-9 / Delhi Rd"),
    (0, 2, "Railway Station Rd"),
    (0, 4, "NH-9 / HAU Rd"),
    (0, 7, "Town Park Rd"),
    (0, 8, "Sector 14 Rd"),
    (1, 5, "GJUS&T / NH-52"),
    (1, 3, "Airport / NH-9"),
    (2, 5, "Station-NH52 Rd"),
    (2, 8, "Sector 14-Stn Rd"),
    (4, 8, "HAU-Sec14 Rd"),
    (4, 54, "Azad Nagar Rd"),
    (7, 9, "Model Town Rd"),
    (7, 10, "Urban Estate Rd"),
    (7, 6, "Jindal Chowk Rd"),
    (9, 10, "Model-UE Rd"),
    (9, 13, "Dabra Chowk Rd"),
    (9, 54, "Model-Azad Rd"),
    (10, 6, "UE-Jindal Rd"),
    (6, 13, "Tosham Rd"),
    (6, 11, "NH-9 / Delhi Rd"),
    (6, 44, "NH-9 / Satrod"),
    (3, 11, "NH-9 / Bypass"),
    (3, 48, "Raipur Rd"),
    (3, 52, "NH-52 / Dhansu"),
    (13, 55, "Dabra Rd"),
    (55, 14, "Rajgarh Rd / NH-52"),
    (55, 46, "Kaimri Rd"),
    (54, 14, "Azad-Gangwa Rd"),
    (46, 14, "Kaimri-Gangwa Rd"),
    (46, 49, "Kaimri-Ladwa Rd"),
    (13, 40, "Hisar-Tosham Rd"),
    (14, 41, "Siwani / NH-52"),
    # User's exact driving corridor (Satrod / Mayyar / Cantt / Ladwa / Umra / MDR-108 / Hansi!)
    (44, 11, "NH-9 / Satrod"),
    (44, 45, "Cantt Rd"),
    (11, 45, "NH-9 / Cantt"),
    (11, 12, "NH-9 / Hisar-Hansi"),
    (11, 46, "Satrod-Kaimri Rd"),
    (11, 49, "MDR-108 / Ladwa"),
    (45, 47, "Mirzapur Rd"),
    (45, 12, "NH-9 / Mayyar"),
    (47, 48, "Mirzapur-Raipur"),
    (48, 53, "Talwandi Rd"),
    (52, 53, "Dhansu-Talwandi"),
    (49, 50, "MDR-108 / Sultanpur"),
    (49, 12, "Ladwa-Mayyar Rd"),
    (50, 12, "Sultanpur-Mayyar"),
    (50, 51, "MDR-108 / Kharar"),
    (51, 15, "Kharar-Umra Rd"),
    (12, 15, "NH-9 / Mayyar-Umra"),
    (15, 16, "NH-9 / Hansi Rd"),
    (12, 40, "MDR-108 / Tosham Rd"),
    (49, 40, "Ladwa-Tosham Rd"),
    (50, 40, "MDR-108 / Tosham"),
    (15, 40, "Umra-Tosham Rd"),
    (16, 40, "Hansi-Tosham Rd"),
    (16, 42, "Hansi-Narnaund Rd"),
    (16, 21, "Hansi-Bhiwani Rd"),
    (16, 38, "NH-9 / Mundhal"),
    (16, 17, "Hansi-Barwala Rd"),
    (53, 17, "Barwala Rd"),
    (52, 17, "NH-52 / Barwala"),
    # Regional Haryana highways
    (3, 17, "NH-52 / Barwala Rd"),
    (1, 17, "NH-52 / Barwala Rd"),
    (4, 18, "NH-9 / Sirsa Rd"),
    (8, 18, "NH-9 / Agroha Rd"),
    (18, 20, "NH-9 / Fatehabad"),
    (20, 19, "NH-9 / Sirsa Rd"),
    (17, 23, "Barwala-Jind Rd"),
    (42, 23, "Narnaund-Jind Rd"),
    (38, 21, "Mundhal-Bhiwani Rd"),
    (38, 39, "NH-9 / Meham"),
    (39, 22, "NH-9 / Rohtak Rd"),
    (21, 22, "Bhiwani-Rohtak Rd"),
    (23, 22, "Jind-Rohtak Rd"),
    (22, 43, "NH-9 / Bahadurgarh"),
    (43, 25, "NH-9 / Delhi Rd"),
    (43, 24, "KMP / Gurugram"),
    (25, 24, "NH-48 / Gurugram"),
    (25, 26, "DND / Noida Rd"),
    (25, 27, "NH-19 / Faridabad"),
    (24, 27, "Ggn-Fbd Rd"),
    # North India major national highways
    (23, 30, "Jind-Panipat Rd"),
    (25, 30, "NH-44 / Panipat"),
    (30, 31, "NH-44 / Karnal"),
    (31, 29, "NH-44 / Ambala"),
    (17, 29, "NH-152 / Ambala"),
    (29, 28, "NH-152 / Chandigarh"),
    (29, 32, "NH-44 / Ludhiana"),
    (32, 33, "NH-3 / Amritsar"),
    (28, 37, "NH-5 / Shimla"),
    (29, 36, "NH-7 / Dehradun"),
    (41, 34, "NH-52 / Jaipur"),
    (24, 34, "NH-48 / Jaipur"),
    (27, 35, "NH-19 / Agra"),
]


def pt_seg_dist(px, py, ax, ay, bx, by):
    dx, dy = bx - ax, by - ay
    if dx == 0 and dy == 0:
        return math.hypot(px - ax, py - ay)
    t = max(0.0, min(1.0, ((px - ax) * dx + (py - ay) * dy) / (dx * dx + dy * dy)))
    return math.hypot(px - (ax + t * dx), py - (ay + t * dy))


def rdp_simplify(pts, eps_e4, max_pts=48):
    if len(pts) <= 2:
        return pts
    def _rdp(arr, eps):
        if len(arr) <= 2:
            return arr
        ax, ay = arr[0]
        bx, by = arr[-1]
        best_d, best_i = -1.0, 0
        for i in range(1, len(arr) - 1):
            d = pt_seg_dist(arr[i][0], arr[i][1], ax, ay, bx, by)
            if d > best_d:
                best_d, best_i = d, i
        if best_d > eps:
            left = _rdp(arr[:best_i + 1], eps)
            right = _rdp(arr[best_i:], eps)
            return left[:-1] + right
        return [arr[0], arr[-1]]

    out = _rdp(pts, eps_e4)
    eps = eps_e4
    while len(out) > max_pts:
        eps *= 1.3
        out = _rdp(pts, eps)
    return out


def fetch_osrm_edge(lat1, lon1, lat2, lon2, fallback_name):
    url = (
        f"https://router.project-osrm.org/route/v1/driving/"
        f"{lon1/1e4:.5f},{lat1/1e4:.5f};{lon2/1e4:.5f},{lat2/1e4:.5f}"
        f"?overview=full&geometries=geojson&steps=true"
    )
    req = urllib.request.Request(url, headers={"User-Agent": "KwidWinCEMod/8.0"})
    for attempt in range(3):
        try:
            with urllib.request.urlopen(req, timeout=12) as resp:
                d = json.loads(resp.read())
            if d.get("code") == "Ok" and d.get("routes"):
                rt = d["routes"][0]
                coords = rt["geometry"]["coordinates"]
                pts = [(int(round(lat * 1e4)), int(round(lon * 1e4))) for lon, lat in coords]
                # Ensure exact endpoints match snapped nodes
                pts[0] = (lat1, lon1)
                pts[-1] = (lat2, lon2)
                dist_x10 = max(1, int(round(rt["distance"] / 100.0)))
                dur_min = max(1, int(round(rt["duration"] / 60.0)))
                # Pick longest named road segment from OSRM steps if present
                best_name, best_len = "", 0
                for s in rt["legs"][0].get("steps", []):
                    nm = (s.get("name") or s.get("ref") or "").strip()
                    ref = (s.get("ref") or "").strip()
                    label = ref if (ref and len(ref) <= 10) else nm
                    if label and s.get("distance", 0) > best_len:
                        best_len = s["distance"]
                        best_name = label
                road = best_name if (best_name and len(best_name) >= 2 and all(ord(c) < 128 for c in best_name)) else fallback_name
                # Keep crisp road curves (eps=2 ~20m locally, eps=12 regional, eps=50 national)
                eps = 2 if dist_x10 < 200 else (12 if dist_x10 < 600 else 50)
                simp = rdp_simplify(pts, eps, max_pts=48)
                return dist_x10, dur_min, road[:23], simp
        except Exception as e:
            print(f"  retry {attempt+1}: {e}")
            time.sleep(0.5)
    # Fallback straight line only if OSRM unreachable
    d_km = math.hypot((lat2 - lat1) * 111.3 / 1e4, (lon2 - lon1) * 99.5 / 1e4)
    return max(1, int(round(d_km * 10))), max(1, int(round(d_km * 60 / 45))), fallback_name[:23], [(lat1, lon1), (lat2, lon2)]


def main():
    os.makedirs(os.path.dirname(OUT_PAK), exist_ok=True)
    print(f"Building real OSRM offline road graph: {len(NODES)} nodes, {len(EDGES)} edges...")
    edge_blobs = []
    for idx, (u, v, fb) in enumerate(EDGES):
        lat1, lon1 = NODES[u][1], NODES[u][2]
        lat2, lon2 = NODES[v][1], NODES[v][2]
        dist_x10, dur_min, road, pts = fetch_osrm_edge(lat1, lon1, lat2, lon2, fb)
        rb = road.encode("ascii", "ignore")[:23].ljust(24, b"\0")
        blob = bytearray(struct.pack("<HHHH", u, v, dist_x10, dur_min) + struct.pack("<H", len(pts)) + rb)
        # Note: align cleanly to 34 bytes before pts (4H + H + 24 = 34)
        for plat, plon in pts:
            blob += struct.pack("<ii", plat, plon)
        edge_blobs.append(bytes(blob))
        if (idx + 1) % 10 == 0 or (idx + 1) == len(EDGES):
            print(f"  [{idx+1}/{len(EDGES)}] {NODES[u][0]} <-> {NODES[v][0]}: {dist_x10/10:.1f} km, {dur_min}m, '{road}' ({len(pts)} pts)")
        time.sleep(0.08)

    with open(OUT_PAK, "wb") as f:
        f.write(struct.pack("<4sIII", b"KRTS", 1, len(NODES), len(EDGES)))
        for name, lat, lon in NODES:
            nb = name.encode("ascii", "ignore")[:31].ljust(32, b"\0")
            f.write(struct.pack("<ii", lat, lon) + nb)
        for b in edge_blobs:
            f.write(b)

    sz = os.path.getsize(OUT_PAK)
    print(f"Saved {OUT_PAK}: {sz:,} bytes ({sz/1024:.1f} KB)")


if __name__ == "__main__":
    main()
