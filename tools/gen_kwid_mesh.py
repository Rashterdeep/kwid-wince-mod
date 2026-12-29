#!/usr/bin/env python3
"""Generate a sculpted, recognizable 3D Renault Kwid SUV-hatchback mesh as a C header.

Coordinate system (in mm-scaled units, ~1 unit = 10mm):
  X: left (-) to right (+), half-width ~ 78 (1.56m wide)
  Y: up (+), ground plane at Y = 0
  Z: rear (-) to front (+), length ~ 372 (3.72m long, from -186 to +186)

All outward-facing triangles use counter-clockwise winding when viewed from outside
in right-handed coordinates (+X right, +Y up, +Z toward viewer).
"""
import math
import os

# Material IDs
MAT_BODY     = 0
MAT_CLADDING = 1
MAT_GLASS    = 2
MAT_SILVER   = 3
MAT_TIRE     = 4
MAT_DRL      = 5
MAT_TAIL     = 6
MAT_GRILLE   = 7
MAT_FLOOR    = 8
MAT_RING     = 9

verts: list[tuple[float, float, float]] = []
tris: list[tuple[int, int, int, int]] = []  # (i0, i1, i2, mat)


def add_v(x: float, y: float, z: float) -> int:
    verts.append((x, y, z))
    return len(verts) - 1


def add_tri(a: int, b: int, c: int, mat: int) -> None:
    if a != b and b != c and a != c:
        tris.append((a, b, c, mat))


def add_quad(a: int, b: int, c: int, d: int, mat: int) -> None:
    add_tri(a, b, c, mat)
    add_tri(a, c, d, mat)


def add_oriented_quad(p0, p1, p2, p3, out_dir, mat: int) -> None:
    """Add quad ensuring face normal points along out_dir."""
    u = (p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2])
    v = (p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2])
    n = (
        u[1] * v[2] - u[2] * v[1],
        u[2] * v[0] - u[0] * v[2],
        u[0] * v[1] - u[1] * v[0],
    )
    dot = n[0] * out_dir[0] + n[1] * out_dir[1] + n[2] * out_dir[2]
    i0, i1, i2, i3 = add_v(*p0), add_v(*p1), add_v(*p2), add_v(*p3)
    if dot >= 0:
        add_quad(i0, i1, i2, i3, mat)
    else:
        add_quad(i0, i3, i2, i1, mat)


def add_box(x0, y0, z0, x1, y1, z1, mat: int) -> None:
    add_oriented_quad((x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1), (0, 0, 1), mat)
    add_oriented_quad((x1, y0, z0), (x0, y0, z0), (x0, y1, z0), (x1, y1, z0), (0, 0, -1), mat)
    add_oriented_quad((x1, y0, z1), (x1, y0, z0), (x1, y1, z0), (x1, y1, z1), (1, 0, 0), mat)
    add_oriented_quad((x0, y0, z0), (x0, y0, z1), (x0, y1, z1), (x0, y1, z0), (-1, 0, 0), mat)
    add_oriented_quad((x0, y1, z1), (x1, y1, z1), (x1, y1, z0), (x0, y1, z0), (0, 1, 0), mat)
    add_oriented_quad((x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1), (0, -1, 0), mat)


def build_lofted_body() -> None:
    """Build a sculpted Kwid body shell using longitudinal cross-section rings.
    Each profile ring specifies (z, w_bot, w_mid, w_belt, w_roof, y_bot, y_mid, y_belt, y_roof, crown).
    """
    # Renault Kwid iconic upright SUV-hatch silhouette (front at +Z, rear at -Z)
    # Tightly placed rings around nose, windshield, roofline, and hatch
    profiles = [
        # (z,     wb,  wm,  wbt, wr,  yb,  ym,  ybt, yr,  crown)
        (-182.0, 56,  64,  58,  48,  30,  52,  82,  88,  2.0),  # rear bumper tip
        (-174.0, 68,  74,  68,  56,  24,  50,  86,  98,  3.0),  # rear bumper face
        (-162.0, 74,  78,  72,  54,  23,  52,  92, 128,  4.0),  # rear hatch slope
        (-142.0, 76,  80,  73,  55,  22,  54,  96, 144,  4.5),  # rear roof edge / spoiler base
        (-102.0, 76,  81,  74,  56,  22,  54,  97, 149,  5.0),  # C-pillar / rear axle zone
        ( -42.0, 75,  80,  74,  56,  21,  54,  96, 150,  5.0),  # B-pillar
        (  18.0, 75,  80,  74,  56,  21,  54,  95, 148,  4.5),  # A-pillar roof top
        (  74.0, 76,  81,  75,  70,  21,  54,  94,  98,  3.5),  # windshield base / cowl
        ( 118.0, 76,  81,  75,  71,  22,  54,  91,  94,  3.0),  # mid hood (front axle)
        ( 162.0, 72,  77,  72,  66,  23,  52,  83,  86,  2.5),  # front nose taper
        ( 178.0, 62,  68,  63,  56,  25,  48,  74,  78,  2.0),  # front bumper corner
        ( 186.0, 48,  56,  52,  44,  28,  46,  66,  70,  1.5),  # front bumper center
    ]

    # Sample closed ring around cross-section (14 points, symmetric around X=0)
    rings = []
    for p in profiles:
        z, wb, wm, wbt, wr, yb, ym, ybt, yr, crown = p
        # Build from bottom center -> right side -> top center -> left side
        pts = [
            (  0.0, yb - 1.5, z),   # 0 bottom center
            ( wb*0.72, yb,    z),   # 1 bottom-right inner
            ( wb,   yb + 4.0, z),   # 2 bottom-right skirt
            ( wm,   ym,       z),   # 3 mid-right flare
            ( wbt,  ybt,      z),   # 4 beltline-right
            ( wr,   yr,       z),   # 5 roof-right
            ( wr*0.42, yr+crown*0.7, z), # 6 roof crown right
            (  0.0, yr+crown, z),   # 7 roof center
            (-wr*0.42, yr+crown*0.7, z), # 8 roof crown left
            (-wr,   yr,       z),   # 9 roof-left
            (-wbt,  ybt,      z),   # 10 beltline-left
            (-wm,   ym,       z),   # 11 mid-left flare
            (-wb,   yb + 4.0, z),   # 12 bottom-left skirt
            (-wb*0.72, yb,    z),   # 13 bottom-left inner
        ]
        rings.append([add_v(*q) for q in pts])

    n_pts = len(rings[0])
    for r in range(len(rings) - 1):
        z_mid = 0.5 * (profiles[r][0] + profiles[r + 1][0])
        for i in range(n_pts):
            ni = (i + 1) % n_pts
            # Pick material by ring band + longitudinal zone
            mat = MAT_BODY
            if i in (0, 1, 12, 13):
                mat = MAT_CLADDING
            elif i in (2, 11) and (-165 < z_mid < 170):
                # Bold black SUV lower door cladding
                mat = MAT_CLADDING
            elif i in (4, 9):
                # Side window glass band with distinct matte black B-pillar & body C-pillar
                if -112 < z_mid < 56:
                    if -52 < z_mid < -32:
                        mat = MAT_CLADDING
                    else:
                        mat = MAT_GLASS
            elif i in (5, 6, 7, 8):
                # Front windshield slope
                if 20 < z_mid < 72:
                    mat = MAT_GLASS
                # Rear hatch window slope
                elif -170 < z_mid < -140:
                    mat = MAT_GLASS

            # Winding: +i goes right->up->left, r increases toward +Z
            # Verify normal outward: (p[r][i], p[r][ni], p[r+1][ni], p[r+1][i])
            p0 = verts[rings[r][i]]
            p1 = verts[rings[r][ni]]
            p2 = verts[rings[r + 1][ni]]
            u = (p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2])
            v = (p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2])
            n = (
                u[1] * v[2] - u[2] * v[1],
                u[2] * v[0] - u[0] * v[2],
                u[0] * v[1] - u[1] * v[0],
            )
            # Outward vector from ring centerline
            cy = 72.0
            cx = 0.0
            mx = 0.5 * (p0[0] + p2[0]) - cx
            my = 0.5 * (p0[1] + p2[1]) - cy
            if n[0] * mx + n[1] * my >= 0:
                add_quad(rings[r][i], rings[r][ni], rings[r + 1][ni], rings[r + 1][i], mat)
            else:
                add_quad(rings[r][i], rings[r + 1][i], rings[r + 1][ni], rings[r][ni], mat)

    # Cap front (+Z) and rear (-Z)
    f_center = add_v(0.0, 52.0, 187.5)
    b_center = add_v(0.0, 56.0, -183.5)
    for i in range(n_pts):
        ni = (i + 1) % n_pts
        # Front cap faces +Z
        p0, p1, p2 = verts[rings[-1][i]], verts[rings[-1][ni]], verts[f_center]
        u = (p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2])
        v = (p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2])
        nz = u[0] * v[1] - u[1] * v[0]
        if nz >= 0:
            add_tri(rings[-1][i], rings[-1][ni], f_center, MAT_GRILLE if i in (2, 3, 10, 11) else MAT_BODY)
        else:
            add_tri(rings[-1][i], f_center, rings[-1][ni], MAT_GRILLE if i in (2, 3, 10, 11) else MAT_BODY)

        # Rear cap faces -Z
        q0, q1, q2 = verts[rings[0][i]], verts[rings[0][ni]], verts[b_center]
        u = (q1[0] - q0[0], q1[1] - q0[1], q1[2] - q0[2])
        v = (q2[0] - q0[0], q2[1] - q0[1], q2[2] - q0[2])
        nz = u[0] * v[1] - u[1] * v[0]
        if nz <= 0:
            add_tri(rings[0][i], rings[0][ni], b_center, MAT_BODY)
        else:
            add_tri(rings[0][i], b_center, rings[0][ni], MAT_BODY)


def add_cylinder_x(cx, cy, cz, radius, width, segs, mat_side, mat_cap_out=None, out_sign=1):
    """Add a wheel/rim cylinder aligned along X axis."""
    x0 = cx - width * 0.5
    x1 = cx + width * 0.5
    r0, r1 = [], []
    for i in range(segs):
        ang = (2.0 * math.pi * i) / segs
        py = cy + radius * math.cos(ang)
        pz = cz + radius * math.sin(ang)
        r0.append(add_v(x0, py, pz))
        r1.append(add_v(x1, py, pz))

    for i in range(segs):
        ni = (i + 1) % segs
        p0, p1 = verts[r0[i]], verts[r0[ni]]
        p2 = verts[r1[ni]]
        u = (p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2])
        v = (p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2])
        n = (u[1]*v[2] - u[2]*v[1], u[2]*v[0] - u[0]*v[2], u[0]*v[1] - u[1]*v[0])
        rad_y = 0.5 * (p0[1] + p2[1]) - cy
        rad_z = 0.5 * (p0[2] + p2[2]) - cz
        if n[1] * rad_y + n[2] * rad_z >= 0:
            add_quad(r0[i], r0[ni], r1[ni], r1[i], mat_side)
        else:
            add_quad(r0[i], r1[i], r1[ni], r0[ni], mat_side)

    if mat_cap_out is not None:
        c_out = add_v(x1 if out_sign > 0 else x0, cy, cz)
        c_in  = add_v(x0 if out_sign > 0 else x1, cy, cz)
        ring_out = r1 if out_sign > 0 else r0
        ring_in  = r0 if out_sign > 0 else r1
        for i in range(segs):
            ni = (i + 1) % segs
            p0, p1, p2 = verts[ring_out[i]], verts[ring_out[ni]], verts[c_out]
            u = (p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2])
            v = (p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2])
            nx = u[1] * v[2] - u[2] * v[1]
            if nx * out_sign >= 0:
                add_tri(ring_out[i], ring_out[ni], c_out, mat_cap_out)
            else:
                add_tri(ring_out[i], c_out, ring_out[ni], mat_cap_out)
            # Inner cap
            q0, q1, q2 = verts[ring_in[i]], verts[ring_in[ni]], verts[c_in]
            u = (q1[0] - q0[0], q1[1] - q0[1], q1[2] - q0[2])
            v = (q2[0] - q0[0], q2[1] - q0[1], q2[2] - q0[2])
            nx = u[1] * v[2] - u[2] * v[1]
            if nx * (-out_sign) >= 0:
                add_tri(ring_in[i], ring_in[ni], c_in, mat_side)
            else:
                add_tri(ring_in[i], c_in, ring_in[ni], mat_side)


def build_wheel(side_sign: int, wz: float) -> None:
    """Build a crisp 3D wheel + alloy spokes + flared SUV wheel arch."""
    wx = side_sign * 71.0
    wy = 31.0
    rad = 31.0
    w = 21.0
    # Outer rubber tire
    add_cylinder_x(wx, wy, wz, rad, w, 16, MAT_TIRE, MAT_TIRE, side_sign)
    # Recessed dark alloy disc (slightly inset from tire face to avoid Z-fighting)
    add_cylinder_x(wx - side_sign * 0.5, wy, wz, rad * 0.67, w - 2.0, 14, MAT_CLADDING, MAT_CLADDING, side_sign)
    # Silver outer rim flange (clearly proud of outer tire face)
    ox = wx + side_sign * (w * 0.5 + 1.8)
    ring_i, ring_o = [], []
    segs = 14
    for i in range(segs):
        a = 2.0 * math.pi * i / segs
        ring_i.append((ox, wy + rad * 0.55 * math.cos(a), wz + rad * 0.55 * math.sin(a)))
        ring_o.append((ox, wy + rad * 0.69 * math.cos(a), wz + rad * 0.69 * math.sin(a)))
    for i in range(segs):
        ni = (i + 1) % segs
        add_oriented_quad(ring_i[i], ring_o[i], ring_o[ni], ring_i[ni], (side_sign, 0, 0), MAT_SILVER)

    # 5 chunky silver alloy spokes + center hub cap
    add_cylinder_x(wx + side_sign * 2.2, wy, wz, 7.5, w - 0.5, 10, MAT_SILVER, MAT_SILVER, side_sign)
    for k in range(5):
        a = 2.0 * math.pi * k / 5.0 + 0.25
        ca, sa = math.cos(a), math.sin(a)
        pa, psa = -sa, ca
        hw = 3.2
        p0 = (ox + side_sign * 0.9, wy + ca * 6 - pa * hw, wz + sa * 6 - psa * hw)
        p1 = (ox + side_sign * 0.9, wy + ca * 6 + pa * hw, wz + sa * 6 + psa * hw)
        p2 = (ox + side_sign * 0.9, wy + ca * 19.5 + pa * hw * 0.85, wz + sa * 19.5 + psa * hw * 0.85)
        p3 = (ox + side_sign * 0.9, wy + ca * 19.5 - pa * hw * 0.85, wz + sa * 19.5 - psa * hw * 0.85)
        add_oriented_quad(p0, p1, p2, p3, (side_sign, 0, 0), MAT_SILVER)

    # Squared SUV wheel arch cladding flare above tire
    arch_x_in = side_sign * 74.0
    arch_x_out = side_sign * 83.0
    for i in range(8):
        a0 = -0.15 + (math.pi + 0.30) * (i / 8.0)
        a1 = -0.15 + (math.pi + 0.30) * ((i + 1) / 8.0)
        r_in = 33.5
        r_out = 40.5
        y0i, z0i = max(21.0, wy + r_in * math.sin(a0)), wz + r_in * math.cos(a0)
        y1i, z1i = max(21.0, wy + r_in * math.sin(a1)), wz + r_in * math.cos(a1)
        y0o, z0o = max(21.0, wy + r_out * math.sin(a0)), wz + r_out * math.cos(a0)
        y1o, z1o = max(21.0, wy + r_out * math.sin(a1)), wz + r_out * math.cos(a1)
        # Outer flare face
        add_oriented_quad((arch_x_out, y0i, z0i), (arch_x_out, y0o, z0o), (arch_x_out, y1o, z1o), (arch_x_out, y1i, z1i), (side_sign, 0, 0), MAT_CLADDING)
        # Top lip connecting body to flare
        ny = math.sin(0.5 * (a0 + a1))
        nz = math.cos(0.5 * (a0 + a1))
        add_oriented_quad((arch_x_in, y0o, z0o), (arch_x_out, y0o, z0o), (arch_x_out, y1o, z1o), (arch_x_in, y1o, z1o), (0, ny, nz), MAT_CLADDING)


def build_details() -> None:
    # Front upper grille (dark honeycomb) + twin chrome bars + Renault diamond badge
    add_box(-42, 62, 183, 42, 74, 188.5, MAT_GRILLE)
    add_box(-36, 70, 188.0, 36, 72.5, 190.0, MAT_SILVER)
    add_box(-30, 64, 188.0, 30, 66.0, 189.6, MAT_SILVER)
    # Renault Diamond Badge (rotated square in front center)
    d_pts = [(0, 74.5, 191.5), (6.5, 68.5, 191.5), (0, 62.5, 191.5), (-6.5, 68.5, 191.5)]
    add_oriented_quad(*d_pts, (0, 0, 1), MAT_SILVER)

    # Front lower bumper intake & silver SUV skid plate
    add_box(-40, 33, 182, 40, 48, 189.5, MAT_CLADDING)
    add_box(-28, 25, 183, 28, 34, 190.5, MAT_SILVER)

    # Signature Kwid split LED DRLs (upper sleek strips) + main headlight pods (lower)
    for s in (-1, 1):
        # Upper LED DRL eyebrow
        add_box(s * 42 if s > 0 else -64, 68, 178, s * 64 if s > 0 else -42, 74, 188.0, MAT_DRL)
        # Lower main headlamp cluster housed in dark bezel
        add_box(s * 44 if s > 0 else -66, 44, 176, s * 66 if s > 0 else -44, 60, 186.5, MAT_CLADDING)
        add_box(s * 47 if s > 0 else -63, 47, 182, s * 63 if s > 0 else -47, 57, 188.0, MAT_DRL)

    # Rear silver SUV skid plate + dark diffuser
    add_box(-46, 25, -186.5, 46, 36, -179.0, MAT_CLADDING)
    add_box(-30, 26, -188.0, 30, 34, -183.0, MAT_SILVER)

    # Rear C-shaped taillights (bright red)
    for s in (-1, 1):
        add_box(s * 44 if s > 0 else -68, 66, -184.5, s * 68 if s > 0 else -44, 88, -174.0, MAT_TAIL)

    # Rear roof spoiler + shark-fin antenna
    add_box(-52, 141, -154, 52, 148, -138, MAT_BODY)
    add_box(-3, 151, -118, 3, 162, -104, MAT_CLADDING)

    # Iconic Kwid silver/dark roof rails
    for s in (-1, 1):
        x0 = s * 44 if s > 0 else -48
        x1 = s * 48 if s > 0 else -44
        add_box(x0, 153, -128, x1, 157, 4, MAT_SILVER)
        add_box(x0, 148, -126, x1, 154, -116, MAT_CLADDING)
        add_box(x0, 148, -10, x1, 154, 0, MAT_CLADDING)

    # Wing mirrors (body color cap + dark stalk)
    for s in (-1, 1):
        mx0 = s * 74 if s > 0 else -92
        mx1 = s * 92 if s > 0 else -74
        add_box(mx0, 94, 46, mx1, 105, 62, MAT_BODY)
        add_box(s * 71 if s > 0 else -80, 93, 50, s * 80 if s > 0 else -71, 98, 56, MAT_CLADDING)

    # Door handles (subtle silver accents on side panels)
    for s in (-1, 1):
        hx0 = s * 78 if s > 0 else -81.5
        hx1 = s * 81.5 if s > 0 else -78
        add_box(hx0, 82, -12, hx1, 86, 4, MAT_SILVER)
        add_box(hx0, 82, -88, hx1, 86, -72, MAT_SILVER)

    # Subtle hood sculpting creases (two longitudinal ribs)
    for s in (-1, 1):
        x0 = s * 32 if s > 0 else -39
        x1 = s * 39 if s > 0 else -32
        p0 = (x0, 97.5, 82)
        p1 = (x1, 97.5, 82)
        p2 = (x1, 88.5, 160)
        p3 = (x0, 88.5, 160)
        add_oriented_quad(p0, p1, p2, p3, (0, 1, 0.1), MAT_BODY)

    # 4 Wheels (front axle z=+120, rear axle z=-120)
    build_wheel( 1,  120.0)
    build_wheel(-1,  120.0)
    build_wheel( 1, -120.0)
    build_wheel(-1, -120.0)


def build_turntable() -> None:
    """Circular dark showroom turntable disc + glowing cyan accent ring at Y = 0."""
    segs = 32
    r_inner = 232.0
    r_ring = 248.0
    r_outer = 256.0
    c = add_v(0.0, 0.0, 0.0)
    ri, rr, ro = [], [], []
    for i in range(segs):
        a = 2.0 * math.pi * i / segs
        ca, sa = math.cos(a), math.sin(a)
        ri.append(add_v(r_inner * ca, 0.0, r_inner * sa))
        rr.append(add_v(r_ring * ca, 0.3, r_ring * sa))
        ro.append(add_v(r_outer * ca, 0.0, r_outer * sa))
    for i in range(segs):
        ni = (i + 1) % segs
        add_tri(c, ri[ni], ri[i], MAT_FLOOR)
        add_quad(ri[i], ri[ni], rr[ni], rr[i], MAT_RING)
        add_quad(rr[i], rr[ni], ro[ni], ro[i], MAT_FLOOR)


def write_header(out_path: str) -> None:
    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    with open(out_path, "w") as f:
        f.write("/* Auto-generated by tools/gen_kwid_mesh.py — Renault Kwid 3D Mesh */\n")
        f.write("#ifndef KWID_MESH_H\n#define KWID_MESH_H\n\n")
        f.write(f"#define KWID_NUM_VERTS {len(verts)}\n")
        f.write(f"#define KWID_NUM_TRIS  {len(tris)}\n\n")
        f.write("enum {\n")
        f.write("    MAT_BODY = 0, MAT_CLADDING = 1, MAT_GLASS = 2, MAT_SILVER = 3,\n")
        f.write("    MAT_TIRE = 4, MAT_DRL = 5, MAT_TAIL = 6, MAT_GRILLE = 7,\n")
        f.write("    MAT_FLOOR = 8, MAT_RING = 9\n")
        f.write("};\n\n")
        # Store vertices as signed shorts centered vertically at Y=62 for clean orbit pivot
        f.write("static const short kwid_verts[KWID_NUM_VERTS][3] = {\n")
        for x, y, z in verts:
            f.write(f"    {{{int(round(x))},{int(round(y - 62.0))},{int(round(z))}}},\n")
        f.write("};\n\n")
        f.write("static const unsigned short kwid_tris[KWID_NUM_TRIS][4] = {\n")
        for a, b, c, m in tris:
            f.write(f"    {{{a},{b},{c},{m}}},\n")
        f.write("};\n\n")
        f.write("#endif /* KWID_MESH_H */\n")
    print(f"Generated {out_path}: {len(verts)} verts, {len(tris)} tris")


if __name__ == "__main__":
    build_lofted_body()
    build_details()
    build_turntable()
    write_header("/home/antigravity/kwid-wince-mod/apps/car3d/kwid_mesh.h")
