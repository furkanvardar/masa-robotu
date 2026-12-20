"""
Masa Robotu - parametric 3D-printable enclosure
===============================================
Large rounded HEAD (OLED eyes, black face panel, pink cheeks, ear capsules,
antenna) + rounded BODY (16x2 LCD "chest screen", IR receiver, Arduino UNO
inside) + small arms and chubby feet. About 18 x 12 x 21 cm.

The main shells are split into front/back halves that slide together with a
lip; the small decorations are printed separately and glued on.

Requirements: numpy, manifold3d, matplotlib (only for the images)

Usage:
  python desk_robot_enclosure.py           -> render only (render.png)
  python desk_robot_enclosure.py --stl     -> render + print STLs (stl/) + print_layout.png
  --no-render                              -> skip the finished-robot render
"""
import os
import sys
import struct
import numpy as np
from manifold3d import Manifold, set_circular_segments

# =============================================================================
# PARAMETERS (mm)  - z = 0 is the table surface
# =============================================================================
SEGMENTS = 96
WALL = 2.5
HUGE = 1000.0

# Body (rounded box)
B_W, B_D, B_H, B_R = 124.0, 116.0, 84.0, 22.0     # width, depth, height, corner radius
B_R_BOTTOM = 16.0            # less rounded bottom edges: wider base, room for the Arduino
B_BASE = 12.0                                      # height of the body bottom above the table (feet)
B_TOP = B_BASE + B_H
B_FRONT = -B_D / 2

# Head (wider than the body -> cute proportions)
H_W, H_D, H_H, H_R = 140.0, 112.0, 88.0, 26.0
H_BASE = B_TOP
H_TOP = H_BASE + H_H
H_FRONT = -H_D / 2
H_CENTER_Z = (H_BASE + H_TOP) / 2

# Neck: a short tube printed separately; fits into holes on top of the body and under the head
NECK_OUTER, NECK_INNER, NECK_LEN, NECK_GAP = 36.0, 28.0, 5.0, 0.3

# 16x2 LCD (body front) and IR receiver
B_MID_Z = (B_BASE + B_TOP) / 2
LCD_WIN_W, LCD_WIN_H, LCD_CENTER_Z = 72.0, 25.0, B_MID_Z + 5.0
IR_DIA, IR_CENTER_Z = 7.0, B_MID_Z - 13.0

# 1.3" OLED (head front)
OLED_WIN_W, OLED_WIN_H, OLED_CENTER_Z = 32.0, 17.0, H_CENTER_Z + 4.0

# Black face panel (separate part glued to the head front) + smile
PANEL_W, PANEL_H, PANEL_R, PANEL_T = 68.0, 40.0, 14.0, 2.0
PANEL_CENTER_Z = OLED_CENTER_Z - 3.0
SMILE_Z, SMILE_W, SMILE_T = PANEL_CENTER_Z - 13.5, 14.0, 2.2

# Pink cheeks (separate thin discs)
CHEEK_DIA, CHEEK_T, CHEEK_X, CHEEK_Z = 13.0, 1.2, 41.0, PANEL_CENTER_Z - 12.0

# Ear capsules (on the sides of the head)
EAR_BASE_DIA, EAR_TIP_DIA, EAR_LEN = 32.0, 24.0, 8.0
EAR_KNOB_DIA, EAR_KNOB_LEN = 10.0, 4.0
EAR_Z = H_CENTER_Z + 2.0

# Antenna (top of the head)
ANT_DIA, ANT_LEN, ANT_SUNK, ANT_BALL_DIA = 6.0, 16.0, 6.0, 15.0

# Arms (on the sides of the body, half ellipsoids)
ARM_RX, ARM_RY, ARM_RZ, ARM_Z, ARM_TILT = 11.0, 13.0, 20.0, B_MID_Z + 2.0, 12.0

# Feet (under the body, sticking out a little at the front)
FOOT_RX, FOOT_RY, FOOT_RZ, FOOT_X, FOOT_Y = 22.0, 30.0, 16.0, 32.0, -30.0

# USB cable opening (back of the body, close to the bottom)
USB_W, USB_H = 22.0, 16.0
USB_CENTER_Z = B_BASE + WALL + 9.5
# DHT11 vents (right side) and buzzer holes (left side)
DHT_SLOT_W, DHT_SLOT_H, DHT_SLOT_COUNT, DHT_Z, DHT_Y = 22.0, 3.0, 4, B_MID_Z + 2.0, 10.0
BUZZER_DIA, BUZZER_Z, BUZZER_Y = 3.0, B_MID_Z - 2.0, 10.0

set_circular_segments(SEGMENTS)


def box(x0, x1, y0, y1, z0, z1):
    return Manifold.cube([x1 - x0, y1 - y0, z1 - z0]).translate([x0, y0, z0])


def rounded_box(w, d, h, r, z0, cx=0.0, cy=0.0, r_bottom=None):
    """Box with rounded edges (hull of 8 spheres); r_bottom sets the radius of the bottom edges."""
    r_bottom = r if r_bottom is None else r_bottom
    spheres = []
    for sx in (-1, 1):
        for sy in (-1, 1):
            for z, rr in ((z0 + r_bottom, r_bottom), (z0 + h - r, r)):
                spheres.append(Manifold.sphere(rr, SEGMENTS).translate([cx + sx * (w / 2 - rr), cy + sy * (d / 2 - rr), z]))
    return Manifold.batch_hull(spheres)


def rounded_rect_y(w, h, r, t, cz, y0, cx=0.0):
    """Rounded plate parallel to the front face (XZ plane), from y0 towards -y, t thick."""
    discs = []
    for sx in (-1, 1):
        for sz in (-1, 1):
            discs.append(Manifold.cylinder(t, r, r, SEGMENTS).rotate([90, 0, 0])
                         .translate([cx + sx * (w / 2 - r), y0, cz + sz * (h / 2 - r)]))
    return Manifold.batch_hull(discs)


def cylinder_y(dia, length, x, z, y0):
    return Manifold.cylinder(length, dia / 2, dia / 2, SEGMENTS).rotate([-90, 0, 0]).translate([x, y0, z])


def cylinder_x(dia, length, y, z, x0):
    return Manifold.cylinder(length, dia / 2, dia / 2, SEGMENTS).rotate([0, 90, 0]).translate([x0, y, z])


def cylinder_z(dia, z0, z1, x=0.0, y=0.0):
    return Manifold.cylinder(z1 - z0, dia / 2, dia / 2, SEGMENTS).translate([x, y, z0])


# --- BODY ----------------------------------------------------------------------
b_outer = rounded_box(B_W, B_D, B_H, B_R, B_BASE, r_bottom=B_R_BOTTOM)
b_inner = rounded_box(B_W - 2 * WALL, B_D - 2 * WALL, B_H - 2 * WALL, B_R - WALL, B_BASE + WALL,
                      r_bottom=B_R_BOTTOM - WALL)
body = b_outer - b_inner

by0 = B_FRONT - 5.0
b_holes = box(-LCD_WIN_W / 2, LCD_WIN_W / 2, by0, B_FRONT + WALL + 5.0,
              LCD_CENTER_Z - LCD_WIN_H / 2, LCD_CENTER_Z + LCD_WIN_H / 2)
b_holes += cylinder_y(IR_DIA, 12.0, 0.0, IR_CENTER_Z, by0)
b_holes += box(-USB_W / 2, USB_W / 2, 20.0, HUGE, USB_CENTER_Z - USB_H / 2, USB_CENTER_Z + USB_H / 2)
for i in range(DHT_SLOT_COUNT):
    z = DHT_Z + (i - (DHT_SLOT_COUNT - 1) / 2) * DHT_SLOT_H * 2.2
    b_holes += box(B_W / 2 - 10.0, HUGE, DHT_Y - DHT_SLOT_W / 2, DHT_Y + DHT_SLOT_W / 2,
                   z - DHT_SLOT_H / 2, z + DHT_SLOT_H / 2)
for iy in (-1, 0, 1):
    for iz in (-1, 0, 1):
        b_holes += cylinder_x(BUZZER_DIA, 20.0, BUZZER_Y + iy * 6.0, BUZZER_Z + iz * 6.0, -B_W / 2 - 10.0)
b_holes += cylinder_z(NECK_OUTER + 2 * NECK_GAP, B_TOP - WALL - 1.0, B_TOP + 5.0)     # neck hole
body = body - b_holes

# Neck tube (separate part): reaches 3 mm into the body and head walls
NECK_OVERLAP = 3.0
neck = cylinder_z(NECK_OUTER, B_TOP - WALL - NECK_OVERLAP, B_TOP + WALL + NECK_OVERLAP) - \
    cylinder_z(NECK_INNER, B_TOP - 20.0, B_TOP + 20.0)

# --- HEAD ----------------------------------------------------------------------
h_outer = rounded_box(H_W, H_D, H_H, H_R, H_BASE)
h_inner = rounded_box(H_W - 2 * WALL, H_D - 2 * WALL, H_H - 2 * WALL, H_R - WALL, H_BASE + WALL)
head = h_outer - h_inner
hy0 = H_FRONT - 5.0
head -= box(-OLED_WIN_W / 2, OLED_WIN_W / 2, hy0, H_FRONT + WALL + 5.0,
            OLED_CENTER_Z - OLED_WIN_H / 2, OLED_CENTER_Z + OLED_WIN_H / 2)
head -= cylinder_z(NECK_OUTER + 2 * NECK_GAP, H_BASE - 5.0, H_BASE + WALL + 1.0)       # neck hole
head -= cylinder_z(ANT_DIA + 0.5, H_TOP - WALL - 1.0, H_TOP + 5.0)                     # antenna hole

# --- SMALL PARTS (printed separately) -------------------------------------------
# Black face panel: OLED window + smile cut
panel = rounded_rect_y(PANEL_W, PANEL_H, PANEL_R, PANEL_T, PANEL_CENTER_Z, H_FRONT)
panel -= box(-OLED_WIN_W / 2, OLED_WIN_W / 2, H_FRONT - 10, H_FRONT + 1,
             OLED_CENTER_Z - OLED_WIN_H / 2, OLED_CENTER_Z + OLED_WIN_H / 2)
# smile: difference of two circles, lower half
sr = SMILE_W / 2
smile = (cylinder_y(2 * sr + SMILE_T, 10, 0, SMILE_Z + sr * 0.55, H_FRONT - 8)
         - cylinder_y(2 * sr - SMILE_T, 10, 0, SMILE_Z + sr * 0.55, H_FRONT - 8)) \
    ^ box(-HUGE, HUGE, -HUGE, HUGE, -HUGE, SMILE_Z + sr * 0.2)
panel -= smile

cheeks = [cylinder_y(CHEEK_DIA, CHEEK_T, sx * CHEEK_X, CHEEK_Z, H_FRONT - CHEEK_T) for sx in (-1, 1)]

ears = []
for sx in (-1, 1):
    e = Manifold.cylinder(EAR_LEN, EAR_BASE_DIA / 2, EAR_TIP_DIA / 2, SEGMENTS)
    e += Manifold.cylinder(EAR_LEN + EAR_KNOB_LEN, EAR_KNOB_DIA / 2, EAR_KNOB_DIA / 2, SEGMENTS)
    e += Manifold.sphere(EAR_KNOB_DIA / 2 + 0.8, SEGMENTS).translate([0, 0, EAR_LEN + EAR_KNOB_LEN])
    # built along the z axis -> turn it sideways
    ears.append(e.rotate([0, sx * 90, 0]).translate([sx * H_W / 2, 0, EAR_Z]))

antenna = cylinder_z(ANT_DIA, H_TOP - ANT_SUNK, H_TOP + ANT_LEN)
antenna += Manifold.sphere(ANT_BALL_DIA / 2, SEGMENTS).translate([0, 0, H_TOP + ANT_LEN + ANT_BALL_DIA * 0.35])

arms = []
for sx in (-1, 1):
    arm = Manifold.sphere(1.0, SEGMENTS).scale([ARM_RX, ARM_RY, ARM_RZ]) ^ box(0, HUGE, -HUGE, HUGE, -HUGE, HUGE)
    arm = arm.rotate([ARM_TILT, 0, 0])
    if sx < 0:
        arm = arm.mirror([1, 0, 0])
    arms.append(arm.translate([sx * B_W / 2, 0, ARM_Z]))

feet = []
for sx in (-1, 1):
    f = Manifold.sphere(1.0, SEGMENTS).scale([FOOT_RX, FOOT_RY, FOOT_RZ]).translate([sx * FOOT_X, FOOT_Y, B_BASE])
    f = (f ^ box(-HUGE, HUGE, -HUGE, HUGE, 0.0, HUGE)) - b_outer
    feet.append(f)


# --- Helpers ---------------------------------------------------------------------
def triangles(m):
    mesh = m.to_mesh()
    v = np.asarray(mesh.vert_properties)[:, :3]
    t = np.asarray(mesh.tri_verts)
    u = v[t]
    n = np.cross(u[:, 1] - u[:, 0], u[:, 2] - u[:, 0])
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
    return u, n


def all_parts():
    return [body, head, panel, antenna, neck] + cheeks + ears + arms + feet


# --- Render ----------------------------------------------------------------------
WHITE = np.array([0.97, 0.97, 0.95])
PINK = np.array([1.00, 0.72, 0.80])
CHEEK_PINK = np.array([1.00, 0.55, 0.66])
BLUE = np.array([0.70, 0.86, 1.00])
BLACK = np.array([0.08, 0.09, 0.12])


def render(path):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from mpl_toolkits.mplot3d.art3d import Poly3DCollection

    light = np.array([-0.35, -0.8, 0.55]); light /= np.linalg.norm(light)
    part_cache = {}

    def part(name, m):
        if name not in part_cache:
            # split long thin triangles so matplotlib's depth sorting works
            part_cache[name] = triangles(m.refine_to_length(6.0))
        return part_cache[name]

    def ellipse(cx, cz, rx, rz, y, k=60):
        a = np.linspace(0, 2 * np.pi, k)
        return [[(cx + rx * np.cos(t), y, cz + rz * np.sin(t)) for t in a]]

    def rect(x0, x1, z0, z1, y):
        return [[(x0, y, z0), (x1, y, z0), (x1, y, z1), (x0, y, z1)]]

    def scene(ax, shell, accent, elev, azim, screens=True):
        items = [("body", body, shell), ("head", head, shell), ("panel", panel, BLACK),
                 ("antenna", antenna, accent)]
        items += [(f"cheek{i}", m, CHEEK_PINK) for i, m in enumerate(cheeks)]
        items += [(f"ear{i}", m, accent) for i, m in enumerate(ears)]
        items += [(f"arm{i}", m, accent) for i, m in enumerate(arms)]
        items += [(f"foot{i}", m, accent) for i, m in enumerate(feet)]
        all_u, all_c = [], []
        for name, m, color in items:
            u, n = part(name, m)
            shade = 0.36 + 0.64 * np.clip(n @ light, 0, 1)
            all_u.append(u)
            all_c.append(np.clip(np.outer(shade, color), 0, 1))
        u = np.concatenate(all_u); c = np.concatenate(all_c)
        ax.add_collection3d(Poly3DCollection(u, facecolors=c, edgecolors=c, linewidths=0.2))
        if screens:
            # OLED: glinting anime eyes (eye style 2)
            oy = H_FRONT - PANEL_T - 0.3
            ax.add_collection3d(Poly3DCollection(rect(-OLED_WIN_W / 2, OLED_WIN_W / 2,
                                                      OLED_CENTER_Z - OLED_WIN_H / 2,
                                                      OLED_CENTER_Z + OLED_WIN_H / 2, oy),
                                                 facecolors="#05070c", linewidths=0))
            for gx in (-OLED_WIN_W / 4.2, OLED_WIN_W / 4.2):
                ax.add_collection3d(Poly3DCollection(ellipse(gx, OLED_CENTER_Z, 5.6, 5.6, oy - 0.2), facecolors="#cfe9ff", linewidths=0))
                ax.add_collection3d(Poly3DCollection(ellipse(gx + 1.5, OLED_CENTER_Z, 2.1, 2.1, oy - 0.4), facecolors="#05070c", linewidths=0))
                ax.add_collection3d(Poly3DCollection(ellipse(gx + 2.3, OLED_CENTER_Z + 0.8, 0.8, 0.8, oy - 0.6, 20), facecolors="#ffffff", linewidths=0))
            # LCD
            ly = B_FRONT - 0.3
            ax.add_collection3d(Poly3DCollection(rect(-LCD_WIN_W / 2, LCD_WIN_W / 2,
                                                      LCD_CENTER_Z - LCD_WIN_H / 2, LCD_CENTER_Z + LCD_WIN_H / 2, ly),
                                                 facecolors="#1f6fe0", linewidths=0))
            ax.text(-LCD_WIN_W / 2 + 14, ly - 1, LCD_CENTER_Z + 3, "14:35:08", zdir="x", color="#eef6ff",
                    fontsize=9, family="monospace", fontweight="bold")
            ax.text(-LCD_WIN_W / 2 + 6, ly - 1, LCD_CENTER_Z - 7.5, "28.11.2026 Cum", zdir="x", color="#eef6ff",
                    fontsize=7.5, family="monospace", fontweight="bold")
            ax.add_collection3d(Poly3DCollection(ellipse(0, IR_CENTER_Z, IR_DIA / 2, IR_DIA / 2, ly, 30),
                                                 facecolors="#1a1a1a", linewidths=0))
        v = u.reshape(-1, 3)
        mn, mx = v.min(axis=0), v.max(axis=0)
        m = (mn + mx) / 2
        rr = (mx - mn).max() / 2 * 0.88
        ax.set_xlim(m[0] - rr, m[0] + rr); ax.set_ylim(m[1] - rr, m[1] + rr); ax.set_zlim(m[2] - rr, m[2] + rr)
        ax.view_init(elev=elev, azim=azim)
        ax.set_box_aspect((1, 1, 1))
        ax.set_axis_off()
        ax.computed_zorder = False

    (x0, y0, z0, x1, y1, z1) = Manifold.batch_boolean(all_parts(), op_add()).bounding_box()
    fig = plt.figure(figsize=(16, 8), dpi=120, facecolor="#f3f1ee")
    for i, (title, shell, accent, el, az, screens) in enumerate([
            ("White + pink - front", WHITE, PINK, 6, -88, True),
            ("White + pink - angled", WHITE, PINK, 14, -58, True),
            ("Light blue + white - angled", BLUE, WHITE, 14, -58, True)]):
        ax = fig.add_subplot(1, 3, i + 1, projection="3d", facecolor="#f3f1ee")
        scene(ax, shell, accent, el, az, screens)
        ax.set_title(title, fontsize=13, pad=-4)
    fig.suptitle(f"Masa Robotu (about {round((x1 - x0) / 10)} × {round((y1 - y0) / 10)} × "
                 f"{round((z1 - z0) / 10)} cm)", fontsize=15, y=0.98)
    plt.subplots_adjust(left=0, right=1, top=0.92, bottom=0, wspace=0)
    plt.savefig(path, facecolor=fig.get_facecolor())


def op_add():
    from manifold3d import OpType
    return OpType.Add


# =============================================================================
# PRINT PARTS
# =============================================================================
LIP_T, LIP_LEN, LIP_GAP = 1.6, 5.0, 0.25
B_SPLIT_Y = B_FRONT + B_R + 2.0          # split where the front corner rounding ends (flat wall)
H_SPLIT_Y = H_FRONT + H_R + 2.0


def y_slice(y0, y1):
    return box(-HUGE, HUGE, y0, y1, -HUGE, HUGE)


def body_inset(s):
    """Solid volume of the body, shrunk inwards by s from the outer surface."""
    return rounded_box(B_W - 2 * s, B_D - 2 * s, B_H - 2 * s, B_R - s, B_BASE + s, r_bottom=B_R_BOTTOM - s)


def head_inset(s):
    return rounded_box(H_W - 2 * s, H_D - 2 * s, H_H - 2 * s, H_R - s, H_BASE + s)


def split_in_two(shell, inset_fn, split_y, holes):
    """Front half + slide-in lip (reaches back from the front half's cut face) / back half."""
    a, b, c = WALL, WALL + LIP_GAP, WALL + LIP_GAP + LIP_T
    root = (inset_fn(a) - inset_fn(c)) ^ y_slice(split_y - 3.0, split_y)            # ties the lip to the wall
    lip = (inset_fn(b) - inset_fn(c)) ^ y_slice(split_y - 3.0, split_y + LIP_LEN)
    front = (shell ^ y_slice(-HUGE, split_y)) + ((root + lip) - holes)
    back = shell ^ y_slice(split_y, HUGE)
    return front, back


def place_on_bed(m, rotation=(0.0, 0.0, 0.0)):
    m = m.rotate(list(rotation))
    x0, y0, z0, x1, y1, z1 = m.bounding_box()
    return m.translate([-(x0 + x1) / 2, -(y0 + y1) / 2, -z0])


def side_by_side(parts, spacing=10.0):
    result, x = Manifold(), 0.0
    for p in parts:
        x0, y0, z0, x1, y1, z1 = p.bounding_box()
        result += p.translate([x - x0, -(y0 + y1) / 2, -z0])
        x += (x1 - x0) + spacing
    return place_on_bed(result)


def write_stl(m, path, header):
    mesh = m.to_mesh()
    v = np.asarray(mesh.vert_properties)[:, :3].astype(np.float32)
    t = np.asarray(mesh.tri_verts).astype(np.int64)
    p0, p1, p2 = v[t[:, 0]], v[t[:, 1]], v[t[:, 2]]
    n = np.cross(p1 - p0, p2 - p0)
    length = np.linalg.norm(n, axis=1, keepdims=True); length[length == 0] = 1
    rec = np.zeros(len(t), dtype=[("n", "<f4", 3), ("v0", "<f4", 3), ("v1", "<f4", 3), ("v2", "<f4", 3), ("a", "<u2")])
    rec["n"], rec["v0"], rec["v1"], rec["v2"] = (n / length).astype(np.float32), p0, p1, p2
    with open(path, "wb") as f:
        f.write(header.encode("ascii").ljust(80, b" ")[:80])
        f.write(struct.pack("<I", len(t)))
        f.write(rec.tobytes())


def bed_contact_area(m):
    """Surface area lying flat on the print bed (z = 0), mm2."""
    u, n = triangles(m)
    bottom = (np.abs(u[:, :, 2]).max(axis=1) < 0.01) & (n[:, 2] < -0.99)
    a = np.cross(u[bottom, 1] - u[bottom, 0], u[bottom, 2] - u[bottom, 0])
    return 0.5 * np.linalg.norm(a, axis=1).sum()


def print_parts():
    body_front, body_back = split_in_two(body, body_inset, B_SPLIT_Y, b_holes)
    head_front, head_back = split_in_two(head, head_inset, H_SPLIT_Y, Manifold())
    # arms: flat side on the bed, dome up
    arm_right = arms[1].translate([-B_W / 2, 0, 0]).rotate([0, -90, 0])
    arm_left = arms[0].translate([B_W / 2, 0, 0]).rotate([0, 90, 0])
    one_ear = ears[1].translate([-H_W / 2, 0, -EAR_Z]).rotate([0, -90, 0])
    return [
        # file, part, expected number of bodies, suggested color, orientation
        ("body_front.stl", place_on_bed(body_front, (90, 0, 0)), 1, "main color", "front face down"),
        ("body_back.stl", place_on_bed(body_back, (-90, 0, 0)), 1, "main color", "back face down"),
        ("head_front.stl", place_on_bed(head_front, (90, 0, 0)), 1, "main color", "front face down"),
        ("head_back.stl", place_on_bed(head_back, (-90, 0, 0)), 1, "main color", "back face down"),
        ("face_panel.stl", place_on_bed(panel, (90, 0, 0)), 1, "black", "lies flat"),
        ("cheeks.stl", side_by_side([place_on_bed(c, (90, 0, 0)) for c in cheeks]), 2, "pink", "lie flat"),
        ("ears.stl", side_by_side([place_on_bed(one_ear), place_on_bed(one_ear)]), 2, "accent color", "wide base down"),
        ("arms.stl", side_by_side([place_on_bed(arm_left), place_on_bed(arm_right)]), 2, "accent color", "flat side down"),
        ("feet.stl", side_by_side([place_on_bed(f) for f in feet]), 2, "accent color", "flat base down"),
        ("antenna.stl", place_on_bed(antenna), 1, "accent color", "standing"),
        ("neck_ring.stl", place_on_bed(neck), 1, "any", "standing"),
    ]


def print_layout(parts, path):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from mpl_toolkits.mplot3d.art3d import Poly3DCollection
    light = np.array([-0.4, -0.7, 0.6]); light /= np.linalg.norm(light)
    colors = {"main color": WHITE, "black": BLACK * 2.5, "pink": CHEEK_PINK, "accent color": PINK,
              "any": np.array([0.8, 0.8, 0.8])}
    fig = plt.figure(figsize=(16, 12), dpi=110, facecolor="#f3f1ee")
    for i, (name, m, _, color, note) in enumerate(parts):
        ax = fig.add_subplot(3, 4, i + 1, projection="3d", facecolor="#f3f1ee")
        u, n = triangles(m.refine_to_length(8.0))
        shade = 0.35 + 0.65 * np.clip(n @ light, 0, 1)
        c = np.clip(np.outer(shade, colors[color]), 0, 1)
        ax.add_collection3d(Poly3DCollection(u, facecolors=c, edgecolors=c, linewidths=0.2))
        x0, y0, z0, x1, y1, z1 = m.bounding_box()
        # print bed
        ax.add_collection3d(Poly3DCollection([[(x0 - 8, y0 - 8, 0), (x1 + 8, y0 - 8, 0), (x1 + 8, y1 + 8, 0),
                                               (x0 - 8, y1 + 8, 0)]], facecolors="#9aa3ad", alpha=0.35, linewidths=0))
        mid = np.array([(x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2])
        rr = max(x1 - x0, y1 - y0, z1 - z0) / 2 * 0.95 + 4
        ax.set_xlim(mid[0] - rr, mid[0] + rr); ax.set_ylim(mid[1] - rr, mid[1] + rr); ax.set_zlim(mid[2] - rr, mid[2] + rr)
        ax.view_init(elev=28, azim=-60)
        ax.set_box_aspect((1, 1, 1)); ax.set_axis_off()
        ax.set_title(f"{name}\n{x1 - x0:.0f} × {y1 - y0:.0f} × {z1 - z0:.0f} mm · {color}", fontsize=10.5, pad=-2)
    fig.suptitle("Masa Robotu - print orientation (grey plane = print bed)", fontsize=15, y=0.995)
    plt.subplots_adjust(left=0, right=1, top=0.93, bottom=0, wspace=0, hspace=0.12)
    plt.savefig(path, facecolor=fig.get_facecolor())


folder = os.path.dirname(os.path.abspath(__file__))
for name, m in [("body", body), ("head", head), ("panel", panel), ("antenna", antenna), ("neck", neck),
                ("ear", ears[0]), ("arm", arms[0]), ("foot", feet[0]), ("cheek", cheeks[0])]:
    print(f"{name:7s} {str(m.status()):18s} parts={len(m.decompose())}  volume={m.volume() / 1000:.1f} cm3")
(x0, y0, z0, x1, y1, z1) = Manifold.batch_boolean(all_parts(), op_add()).bounding_box()
print(f"Total: {x1 - x0:.0f} x {y1 - y0:.0f} x {z1 - z0:.0f} mm")
if "--no-render" not in sys.argv:
    render(os.path.join(folder, "render.png"))
    print("Render: render.png")

if "--stl" in sys.argv:
    out = os.path.join(folder, "stl")
    os.makedirs(out, exist_ok=True)
    parts = print_parts()
    total = 0.0
    problems = []
    print(f"\n{'file':20s} {'size (mm)':>18s} {'bodies':>6s} {'bed mm2':>8s} {'cm3':>6s}  status")
    for name, m, expected, color, note in parts:
        x0, y0, z0, x1, y1, z1 = m.bounding_box()
        count = len(m.decompose())
        contact = bed_contact_area(m)
        volume = m.volume() / 1000
        total += volume
        ok = (str(m.status()) == "Error.NoError" and count == expected and abs(z0) < 1e-6
              and max(x1 - x0, y1 - y0) <= 215 and z1 - z0 <= 250)
        if not ok:
            problems.append(name)
        write_stl(m, os.path.join(out, name), f"Masa Robotu - {name}")
        print(f"{name:20s} {x1 - x0:5.0f} x{y1 - y0:5.0f} x{z1 - z0:5.0f} {count:6d} {contact:8.0f} {volume:6.1f}  "
              f"{'OK' if ok else 'PROBLEM'}  ({color}, {note})")
    # fit check: the front half's lip must not touch the back half
    for name, shell, inset_fn, split, holes in (("body", body, body_inset, B_SPLIT_Y, b_holes),
                                               ("head", head, head_inset, H_SPLIT_Y, Manifold())):
        front, back = split_in_two(shell, inset_fn, split, holes)
        overlap = (front ^ back).volume()
        print(f"{name}: front/back overlap {overlap:.3f} mm3, lip gap {LIP_GAP} mm")
        if overlap > 0.01:
            problems.append(name + " fit")
    print(f"Total material ~{total:.0f} cm3 (~{total * 1.24 * 1.1:.0f} g PLA, without supports)")
    print("PROBLEMS:", problems if problems else "none")
    print_layout(parts, os.path.join(folder, "print_layout.png"))
    print("Print layout: print_layout.png")
