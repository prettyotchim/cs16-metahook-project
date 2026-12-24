#!/usr/bin/env python3
"""
Converts Mixamo Collada (.dae) animations into a compact runtime binary (emotes.bin)
for MetaHook CS 1.6 valorant_hud End-of-Match (M-Screen) retargeting.

Format: "EMOT" v2
  Header (16 bytes): magic(4s) + version(u32=2) + numClips(u32) + numBones(u32=21)
  Clip table (64 bytes * numClips):
    name[32], numFrames u32, fps f32, duration f32, refLegLength f32,
    minLowestCm f32, dataOffset u32, flags u32, nextClip u32
  Flags:
    bit 0 (1): LOOP        — continuous seamless loop (centered on mean X/Y)
    bit 1 (2): ANCHOR_END  — end frame is anchored at (0,0) so moving clips finish on slot.origin
    bit 2 (4): HOLD_END    — hold final frame after playback (instead of chaining to nextClip)
  NextClip:
    0xFFFFFFFF = none, otherwise clip index to crossfade into after a one-shot ends.

Coordinate mapping (right-handed, det=+1):
  Mixamo Y_UP (+X=left, +Y=up, +Z=fwd)  -->  GoldSrc char space (+X=fwd, +Y=left, +Z=up)
    g_x = +m_z,  g_y = +m_x,  g_z = +m_y
"""

import math
import os
import struct
import xml.etree.ElementTree as ET

SRC_DIR = r"c:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\emotes_src"
OUT_PATH = r"c:\Program Files (x86)\Steam\steamapps\common\Half-Life\cstrike\metahook\emotes.bin"

EMOTE_FLAG_LOOP = 1 << 0
EMOTE_FLAG_ANCHOR_END = 1 << 1
EMOTE_FLAG_HOLD_END = 1 << 2
NO_NEXT_CLIP = 0xFFFFFFFF

# Threshold for auto-classifying any future .dae dropped into emotes_src/
AUTO_TRAVEL_THRESHOLD_CM = 15.0

# Explicit config per clip:
# (filename, label, mode, max_horiz_cm_or_None, next_clip_label_or_None)
# mode: "loop" | "anchor_end_chain" | "anchor_end_hold"
# Indices 0..5 are standout MVP dances/tricks!
CLIP_CONFIG = [
    ("Hip Hop Dancing.dae",         "Hip Hop",           "loop",             24.0, None),
    ("Shuffling.dae",               "Shuffling",         "loop",             24.0, None),
    ("Brooklyn Uprock.dae",         "Brooklyn Uprock",   "loop",             44.0, None),
    ("Flair.dae",                   "Flair",             "loop",             24.0, None),
    ("Breakdance Freeze Var 2.dae", "Breakdance Freeze", "anchor_end_chain", None, "Brooklyn Uprock"),
    ("Backflip.dae",                "Backflip",          "anchor_end_chain", None, "Taunt"),
    ("Silly Dancing.dae",           "Silly Dance",       "loop",             24.0, None),
    ("Taunt.dae",                   "Taunt",             "loop",             20.0, None),
    ("Situps.dae",                  "Situps",            "loop",             16.0, None),
    ("Fist Fight A.dae",            "Fist Fight",        "anchor_end_chain", None, "Taunt"),
    ("Hit To The Legs.dae",         "Hit To The Legs",   "anchor_end_hold",  None, None),
    ("Crouch To Stand.dae",         "Crouch Stand",      "anchor_end_chain", None, "Shuffling"),
    ("Praying.dae",                 "Praying",           "anchor_end_hold",  None, None),
]

# CoreBoneIdx order (must match valorant_endscreen.cpp!)
BONE_MAP = [
    ("mixamorig_Hips",          "spine"),  #  0 B_PELVIS
    ("mixamorig_Spine",         "spine"),  #  1 B_SPINE
    ("mixamorig_Spine1",        "spine"),  #  2 B_SPINE1
    ("mixamorig_Spine2",        "spine"),  #  3 B_SPINE2
    ("mixamorig_Spine2",        "spine"),  #  4 B_SPINE3
    ("mixamorig_Neck",          "spine"),  #  5 B_NECK
    ("mixamorig_Head",          "spine"),  #  6 B_HEAD
    ("mixamorig_LeftShoulder",  "larm"),   #  7 B_L_CLAV
    ("mixamorig_LeftArm",       "larm"),   #  8 B_L_UPPER
    ("mixamorig_LeftForeArm",   "larm"),   #  9 B_L_FORE
    ("mixamorig_LeftHand",      "hand"),   # 10 B_L_HAND
    ("mixamorig_RightShoulder", "rarm"),   # 11 B_R_CLAV
    ("mixamorig_RightArm",      "rarm"),   # 12 B_R_UPPER
    ("mixamorig_RightForeArm",  "rarm"),   # 13 B_R_FORE
    ("mixamorig_RightHand",     "hand"),   # 14 B_R_HAND
    ("mixamorig_LeftUpLeg",     "leg"),    # 15 B_L_THIGH
    ("mixamorig_LeftLeg",       "leg"),    # 16 B_L_CALF
    ("mixamorig_LeftFoot",      "foot"),   # 17 B_L_FOOT
    ("mixamorig_RightUpLeg",    "leg"),    # 18 B_R_THIGH
    ("mixamorig_RightLeg",      "leg"),    # 19 B_R_CALF
    ("mixamorig_RightFoot",     "foot"),   # 20 B_R_FOOT
]

FOOT_COS = math.cos(math.radians(49.1))
FOOT_SIN = math.sin(math.radians(49.1))


def strip_ns(tag):
    return tag.split("}", 1)[1] if "}" in tag else tag


def mat4_mul(A, B):
    return [[sum(A[i][k] * B[k][j] for k in range(4)) for j in range(4)] for i in range(4)]


def parse_mat4(vals):
    return [vals[r * 4 : (r + 1) * 4] for r in range(4)]


def col3(m, c):
    return (m[0][c], m[1][c], m[2][c])


def vec_norm(v):
    L = math.sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2])
    if L < 1e-8:
        return (1.0, 0.0, 0.0)
    return (v[0] / L, v[1] / L, v[2] / L)


def vec_cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def vec_dist(a, b):
    return math.sqrt((a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2 + (a[2] - b[2]) ** 2)


def mix_to_gs(v):
    """Mixamo Y_UP (+X=left, +Y=up, +Z=fwd) -> GoldSrc char (+X=fwd, +Y=left, +Z=up)."""
    return (v[2], v[0], v[1])


def basis_from_mixamo(m4, basis_type):
    mx = vec_norm(col3(m4, 0))
    my = vec_norm(col3(m4, 1))
    mz = vec_norm(col3(m4, 2))

    if basis_type == "spine":
        bx, by, bz = my, mz, mx
    elif basis_type == "larm":
        bx, by, bz = my, mx, (-mz[0], -mz[1], -mz[2])
    elif basis_type == "rarm":
        bx, by, bz = my, (-mx[0], -mx[1], -mx[2]), mz
    elif basis_type == "hand":
        bx, by, bz = my, mz, mx
    elif basis_type == "leg":
        bx, by, bz = my, mz, mx
    elif basis_type == "foot":
        bx = (
            FOOT_COS * my[0] - FOOT_SIN * mz[0],
            FOOT_COS * my[1] - FOOT_SIN * mz[1],
            FOOT_COS * my[2] - FOOT_SIN * mz[2],
        )
        by = (
            FOOT_SIN * my[0] + FOOT_COS * mz[0],
            FOOT_SIN * my[1] + FOOT_COS * mz[1],
            FOOT_SIN * my[2] + FOOT_COS * mz[2],
        )
        bz = mx
    else:
        raise ValueError(basis_type)

    gx = vec_norm(mix_to_gs(bx))
    gz = vec_norm(mix_to_gs(bz))
    gy = vec_norm(vec_cross(gz, gx))
    gz = vec_norm(vec_cross(gx, gy))
    return (
        (gx[0], gy[0], gz[0]),
        (gx[1], gy[1], gz[1]),
        (gx[2], gy[2], gz[2]),
    )


def mat3_to_quat(R):
    m00, m01, m02 = R[0]
    m10, m11, m12 = R[1]
    m20, m21, m22 = R[2]
    tr = m00 + m11 + m22
    if tr > 0.0:
        S = math.sqrt(tr + 1.0) * 2.0
        w = 0.25 * S
        x = (m21 - m12) / S
        y = (m02 - m20) / S
        z = (m10 - m01) / S
    elif (m00 > m11) and (m00 > m22):
        S = math.sqrt(1.0 + m00 - m11 - m22) * 2.0
        w = (m21 - m12) / S
        x = 0.25 * S
        y = (m01 + m10) / S
        z = (m02 + m20) / S
    elif m11 > m22:
        S = math.sqrt(1.0 + m11 - m00 - m22) * 2.0
        w = (m02 - m20) / S
        x = (m01 + m10) / S
        y = 0.25 * S
        z = (m12 + m21) / S
    else:
        S = math.sqrt(1.0 + m22 - m00 - m11) * 2.0
        w = (m10 - m01) / S
        x = (m02 + m20) / S
        y = (m12 + m21) / S
        z = 0.25 * S
    L = math.sqrt(x * x + y * y + z * z + w * w)
    return (x / L, y / L, z / L, w / L)


def parse_dae(path):
    tree = ET.parse(path)
    root = tree.getroot()
    ns = {"c": root.tag.split("}")[0].strip("{")} if "}" in root.tag else {}
    vs = root.find(".//c:library_visual_scenes/c:visual_scene", ns)
    joints, order = {}, []

    def walk(node, parent=None):
        nid = node.attrib.get("id", "")
        mat_el = next((c for c in node if strip_ns(c.tag) == "matrix"), None)
        if mat_el is not None:
            joints[nid] = (parent, parse_mat4([float(x) for x in mat_el.text.split()]))
            order.append(nid)
        for ch in node:
            if strip_ns(ch.tag) == "node":
                walk(ch, nid if mat_el is not None else parent)

    for ch in vs:
        if strip_ns(ch.tag) == "node":
            walk(ch)

    anims = {}
    times_ref = None
    for a in root.findall(".//c:library_animations/c:animation", ns):
        ch = a.find(".//c:channel", ns)
        if ch is None:
            continue
        target = ch.attrib["target"].split("/")[0]
        times, mats = None, None
        for s in a.findall(".//c:source", ns):
            sid = s.attrib.get("id", "")
            fa = s.find("c:float_array", ns)
            if fa is None:
                continue
            if "input" in sid:
                times = [float(x) for x in fa.text.split()]
            elif "output" in sid:
                raw = [float(x) for x in fa.text.split()]
                mats = [parse_mat4(raw[k * 16 : (k + 1) * 16]) for k in range(len(raw) // 16)]
        if times and mats:
            anims[target] = mats
            if times_ref is None or len(times) > len(times_ref):
                times_ref = times

    return order, joints, anims, times_ref


def convert_clip(path, label, mode, max_horiz_cm, next_label):
    order, joints, anims, times = parse_dae(path)
    nframes = len(times)
    fps = (nframes - 1) / (times[-1] - times[0]) if nframes > 1 and times[-1] > times[0] else 30.0
    dur = times[-1] - times[0] if nframes > 1 else 0.0

    ground_joints = (
        "mixamorig_Hips",
        "mixamorig_Spine",
        "mixamorig_Spine2",
        "mixamorig_Head",
        "mixamorig_LeftFoot",
        "mixamorig_RightFoot",
        "mixamorig_LeftToeBase",
        "mixamorig_RightToeBase",
        "mixamorig_LeftHand",
        "mixamorig_RightHand",
        "mixamorig_LeftLeg",
        "mixamorig_RightLeg",
    )

    all_world = []
    hip_gs_raw = []
    lowest_per_frame = []
    ref_leg_cm = 88.9

    for fi in range(nframes):
        w = {}
        for j in order:
            p, m = joints[j]
            if j in anims and fi < len(anims[j]):
                lm = anims[j][fi]
            elif j in anims:
                lm = anims[j][-1]
            else:
                lm = m
            w[j] = lm if p is None else mat4_mul(w[p], lm)
        all_world.append(w)

        hp = w["mixamorig_Hips"]
        hip_gs_raw.append(mix_to_gs((hp[0][3], hp[1][3], hp[2][3])))
        lowest_per_frame.append(min(w[gj][1][3] for gj in ground_joints if gj in w))

        if fi == 0:
            def jpos(n):
                mm = w[n]
                return (mm[0][3], mm[1][3], mm[2][3])
            lt = vec_dist(jpos("mixamorig_LeftUpLeg"), jpos("mixamorig_LeftLeg"))
            lc = vec_dist(jpos("mixamorig_LeftLeg"), jpos("mixamorig_LeftFoot"))
            rt = vec_dist(jpos("mixamorig_RightUpLeg"), jpos("mixamorig_RightLeg"))
            rc = vec_dist(jpos("mixamorig_RightLeg"), jpos("mixamorig_RightFoot"))
            ref_leg_cm = 0.5 * (lt + lc + rt + rc)

    p0 = hip_gs_raw[0]
    p_end = hip_gs_raw[-1]
    net_disp_cm = math.hypot(p_end[0] - p0[0], p_end[1] - p0[1])

    # Auto-detect mode for any newly added clips not listed in CLIP_CONFIG
    if mode == "auto":
        if net_disp_cm > AUTO_TRAVEL_THRESHOLD_CM:
            mode = "anchor_end_chain"
            next_label = next_label or "Hip Hop"
        else:
            mode = "loop"
            max_horiz_cm = 24.0 if max_horiz_cm is None else max_horiz_cm

    if mode == "loop":
        flags = EMOTE_FLAG_LOOP
        anchor_fx = sum(p[0] for p in hip_gs_raw) / nframes
        anchor_ly = sum(p[1] for p in hip_gs_raw) / nframes
        max_raw_h = max(math.hypot(p[0] - anchor_fx, p[1] - anchor_ly) for p in hip_gs_raw)
        if max_horiz_cm is not None and max_raw_h > 1e-4:
            h_scale = min(1.0, max_horiz_cm / max_raw_h)
        else:
            h_scale = 1.0
    elif mode == "anchor_end_chain":
        # End frame lands EXACTLY at (0, 0) on slot.origin!
        flags = EMOTE_FLAG_ANCHOR_END
        anchor_fx = p_end[0]
        anchor_ly = p_end[1]
        h_scale = 1.0
    elif mode == "anchor_end_hold":
        # End frame lands EXACTLY at (0, 0) on slot.origin and holds final pose!
        flags = EMOTE_FLAG_ANCHOR_END | EMOTE_FLAG_HOLD_END
        anchor_fx = p_end[0]
        anchor_ly = p_end[1]
        h_scale = 1.0
    else:
        raise ValueError(f"Unknown mode: {mode}")

    min_lowest_cm = min(lowest_per_frame)
    floor_shift = min_lowest_cm if min_lowest_cm < 0.0 else 0.0

    frames = []
    prev_quats = None
    for fi in range(nframes):
        w = all_world[fi]
        rx = (hip_gs_raw[fi][0] - anchor_fx) * h_scale
        ry = (hip_gs_raw[fi][1] - anchor_ly) * h_scale
        rz = hip_gs_raw[fi][2] - floor_shift
        low_z = lowest_per_frame[fi] - floor_shift

        quats = []
        for bi, (mname, btype) in enumerate(BONE_MAP):
            R = basis_from_mixamo(w[mname], btype)
            q = mat3_to_quat(R)
            if prev_quats is not None:
                pq = prev_quats[bi]
                if q[0] * pq[0] + q[1] * pq[1] + q[2] * pq[2] + q[3] * pq[3] < 0.0:
                    q = (-q[0], -q[1], -q[2], -q[3])
            quats.append(q)
        prev_quats = quats
        frames.append(((rx, ry, rz), quats, low_z))

    s0 = frames[0][0]
    s1 = frames[-1][0]
    print(
        f"  [{label:17s}] {mode:16s} f={nframes:3d} dur={dur:4.2f}s net={net_disp_cm:5.1f}cm "
        f"start=({s0[0]:+6.1f},{s0[1]:+5.1f}) end=({s1[0]:+5.1f},{s1[1]:+5.1f}) "
        f"hScale={h_scale:.2f} -> {next_label or '-'}"
    )
    return {
        "name": label,
        "num_frames": nframes,
        "fps": fps,
        "duration": dur,
        "ref_leg_cm": ref_leg_cm,
        "min_lowest_cm": min(f[2] for f in frames),
        "flags": flags,
        "next_label": next_label,
        "frames": frames,
    }


def main():
    clips = []
    seen = set()
    print("Converting Mixamo Collada (.dae) emotes (v2 with ANCHOR_END root motion)...")
    for fname, label, mode, max_h, next_lbl in CLIP_CONFIG:
        p = os.path.join(SRC_DIR, fname)
        if os.path.exists(p):
            clips.append(convert_clip(p, label, mode, max_h, next_lbl))
            seen.add(fname)

    # Auto-convert any extra .dae files dropped into emotes_src/
    for fname in sorted(os.listdir(SRC_DIR)):
        if fname.endswith(".dae") and fname not in seen:
            label = os.path.splitext(fname)[0][:31]
            clips.append(convert_clip(os.path.join(SRC_DIR, fname), label, "auto", None, None))

    if not clips:
        raise RuntimeError("No .dae files found in " + SRC_DIR)

    # Resolve nextClip labels -> indices
    label_to_idx = {c["name"]: i for i, c in enumerate(clips)}
    for c in clips:
        nl = c["next_label"]
        if nl and nl in label_to_idx and not (c["flags"] & EMOTE_FLAG_LOOP) and not (c["flags"] & EMOTE_FLAG_HOLD_END):
            c["next_clip"] = label_to_idx[nl]
        else:
            c["next_clip"] = NO_NEXT_CLIP

    header_size = 16
    entry_size = 64  # <32sIffffIII
    data_cursor = header_size + len(clips) * entry_size

    buf = bytearray()
    buf += struct.pack("<4sIII", b"EMOT", 2, len(clips), len(BONE_MAP))

    entries = bytearray()
    frame_blobs = bytearray()
    for c in clips:
        name_bytes = c["name"].encode("utf-8")[:31].ljust(32, b"\x00")
        entries += struct.pack(
            "<32sIffffIII",
            name_bytes,
            c["num_frames"],
            c["fps"],
            c["duration"],
            c["ref_leg_cm"],
            c["min_lowest_cm"],
            data_cursor + len(frame_blobs),
            c["flags"],
            c["next_clip"],
        )
        for root_pos, quats, low_z in c["frames"]:
            frame_blobs += struct.pack("<3f", *root_pos)
            for q in quats:
                frame_blobs += struct.pack("<4f", *q)
            frame_blobs += struct.pack("<f", low_z)

    buf += entries
    buf += frame_blobs

    os.makedirs(os.path.dirname(OUT_PATH), exist_ok=True)
    with open(OUT_PATH, "wb") as f:
        f.write(buf)

    print(f"Wrote {len(clips)} clips ({len(buf):,} bytes) -> {OUT_PATH}")


if __name__ == "__main__":
    main()
