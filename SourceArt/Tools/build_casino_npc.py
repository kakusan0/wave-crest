"""Phase 19c: the casino's people (fictional, simplified, made from scratch; no engine mannequin).

Run with Blender in the background:
  blender -b --factory-startup --python build_casino_npc.py -- [export] [preview]

- One skeleton for everyone (19 bones, the joints at the same places for every body), six bodies / outfits:
  DealerM, DealerF, SuitM, ResortM (heavier), DressF, ResortF.
- The bodies are built from rounded pieces, each bound rigidly to one bone (joint balls hide the seams); the skirt
  blends from the pelvis to the thighs. Material slots: Npc_Skin, Npc_Hair, Npc_Top, Npc_Bottom, Npc_Shoes, Npc_Accent,
  Npc_Trim, Npc_Eyes (the game colours them per person).
- Hand-keyed motions (30 fps): StandIdle, Walk, SitStool, SitStoolPlay, SitChair, SitChairCheer, SitChairSad,
  StandDrink, DealerIdle, DealerDeal, DealerSpin, Bow.
- The characters face Blender +x (= Unreal +X); the origin is on the floor under the pelvis (seated: the seat centre).
Outputs: SourceArt/CasinoNpc/SK_Npc_*.fbx, A_Npc_*.fbx, CasinoNpc.blend, SourceArt/Previews/npc_*.png
"""
import math
import os
import sys

import bmesh
import bpy
from mathutils import Euler, Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", "CasinoNpc"))
PREV = os.path.normpath(os.path.join(HERE, "..", "Previews"))
FPS = 30

# ------------------------------------------------------------------ skeleton (metres, facing +x, left = +y)
BONES = [  # name, head, tail, parent
    ("root", (0, 0, 0), (0, 0, 0.12), None),
    ("pelvis", (0, 0, 0.95), (0, 0, 1.05), "root"),
    ("spine", (0, 0, 1.05), (0, 0, 1.25), "pelvis"),
    ("chest", (0, 0, 1.25), (0, 0, 1.45), "spine"),
    ("neck", (0, 0, 1.45), (0, 0, 1.55), "chest"),
    ("head", (0, 0, 1.55), (0, 0, 1.76), "neck"),
]
for s, k in (("l", 1), ("r", -1)):
    BONES += [
        ("upperarm_" + s, (0, 0.19 * k, 1.42), (0, 0.21 * k, 1.14), "chest"),
        ("lowerarm_" + s, (0, 0.21 * k, 1.14), (0, 0.22 * k, 0.90), "upperarm_" + s),
        ("hand_" + s, (0, 0.22 * k, 0.90), (0, 0.22 * k, 0.79), "lowerarm_" + s),
        ("thigh_" + s, (0, 0.09 * k, 0.93), (0, 0.10 * k, 0.50), "pelvis"),
        ("calf_" + s, (0, 0.10 * k, 0.50), (0, 0.10 * k, 0.08), "thigh_" + s),
        ("foot_" + s, (0, 0.10 * k, 0.08), (0.14, 0.10 * k, 0.02), "calf_" + s),
    ]
BONE = {b[0]: b for b in BONES}

SLOTS = ["Npc_Skin", "Npc_Hair", "Npc_Top", "Npc_Bottom", "Npc_Shoes", "Npc_Accent", "Npc_Trim", "Npc_Eyes"]
PREVIEW_COL = {"Npc_Skin": (0.78, 0.6, 0.48), "Npc_Hair": (0.12, 0.08, 0.05), "Npc_Top": (0.2, 0.3, 0.55),
               "Npc_Bottom": (0.08, 0.08, 0.1), "Npc_Shoes": (0.05, 0.05, 0.05), "Npc_Accent": (0.9, 0.9, 0.88),
               "Npc_Trim": (0.5, 0.08, 0.1), "Npc_Eyes": (0.02, 0.02, 0.02)}


def clean():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    sc.render.fps = FPS
    sc.unit_settings.system = "METRIC"
    sc.unit_settings.scale_length = 1.0


def make_armature():
    arm = bpy.data.armatures.new("NpcRig")
    ob = bpy.data.objects.new("NpcRig", arm)
    bpy.context.scene.collection.objects.link(ob)
    bpy.context.view_layer.objects.active = ob
    ob.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    for name, h, t, parent in BONES:
        eb = arm.edit_bones.new(name)
        eb.head = h
        eb.tail = t
        eb.roll = 0.0
        if parent:
            eb.parent = arm.edit_bones[parent]
            eb.use_connect = False
    bpy.ops.object.mode_set(mode="OBJECT")
    return ob


# ------------------------------------------------------------------ mesh builder
class Body:
    def __init__(self):
        self.verts, self.faces, self.mats, self.weights = [], [], [], []

    def _add(self, bm, mat, bone):
        off = len(self.verts)
        for v in bm.verts:
            self.verts.append(v.co.copy())
            self.weights.append(bone(v.co) if callable(bone) else {bone: 1.0})
        for f in bm.faces:
            self.faces.append([off + v.index for v in f.verts])
            self.mats.append(SLOTS.index(mat))
        bm.free()

    def ball(self, c, r, mat, bone, seg=12, rings=8):
        bm = bmesh.new()
        bmesh.ops.create_uvsphere(bm, u_segments=seg, v_segments=rings, radius=1.0)
        rx, ry, rz = (r, r, r) if isinstance(r, (int, float)) else r
        for v in bm.verts:
            v.co = Vector((c[0] + v.co.x * rx, c[1] + v.co.y * ry, c[2] + v.co.z * rz))
        bm.verts.index_update()
        self._add(bm, mat, bone)

    def limb(self, p0, p1, r0, r1, mat, bone, seg=10, squash=1.0):
        p0, p1 = Vector(p0), Vector(p1)
        d = p1 - p0
        bm = bmesh.new()
        bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=seg, radius1=r0, radius2=r1, depth=d.length)
        q = Vector((0, 0, 1)).rotation_difference(d.normalized())
        for v in bm.verts:
            co = Vector((v.co.x, v.co.y * squash, v.co.z + d.length / 2))
            v.co = p0 + q @ co
        bm.verts.index_update()
        self._add(bm, mat, bone)

    def box(self, c, s, mat, bone):
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1.0)
        for v in bm.verts:
            v.co = Vector((c[0] + v.co.x * s[0], c[1] + v.co.y * s[1], c[2] + v.co.z * s[2]))
        bm.verts.index_update()
        self._add(bm, mat, bone)

    def build(self, name, rig):
        me = bpy.data.meshes.new(name)
        me.from_pydata([tuple(v) for v in self.verts], [], self.faces)
        for s in SLOTS:
            m = bpy.data.materials.get(s) or bpy.data.materials.new(s)
            m.diffuse_color = (*PREVIEW_COL[s], 1.0)
            me.materials.append(m)
        for i, p in enumerate(me.polygons):
            p.material_index = self.mats[i]
            p.use_smooth = True
        ob = bpy.data.objects.new(name, me)
        bpy.context.scene.collection.objects.link(ob)
        for b in BONES:
            ob.vertex_groups.new(name=b[0])
        for i, w in enumerate(self.weights):
            for bn, x in w.items():
                if x > 0:
                    ob.vertex_groups[bn].add([i], x, "REPLACE")
        ob.parent = rig
        mod = ob.modifiers.new("Armature", "ARMATURE")
        mod.object = rig
        # drop the material slots the outfit does not use (the game sets materials by slot name)
        used = sorted(set(self.mats))
        for idx in reversed(range(len(SLOTS))):
            if idx not in used:
                ob.active_material_index = idx
                bpy.context.view_layer.objects.active = ob
                bpy.ops.object.material_slot_remove()
        return ob


BODY = {  # chest (x, y, z radii), waist r, hip (x, y), limb scale, belly
    "A": dict(chest=(0.13, 0.2, 0.16), waist=0.14, hip=(0.125, 0.175), limb=1.15, belly=0.0, bust=0.0, yoke=0.075),
    "B": dict(chest=(0.12, 0.17, 0.15), waist=0.115, hip=(0.135, 0.185), limb=1.0, belly=0.0, bust=0.02, yoke=0.062),
    "C": dict(chest=(0.16, 0.22, 0.17), waist=0.18, hip=(0.155, 0.195), limb=1.3, belly=0.07, bust=0.0, yoke=0.08),
}


def person(name, body, outfit, hair, rig):
    """outfit: dealer, suit, resort, dress, blouse"""
    P = BODY[body]
    L = P["limb"]
    B = Body()
    sleeves = outfit in ("dealer", "suit")
    short_sleeves = outfit in ("resort", "blouse")
    top = "Npc_Top"
    legs = "Npc_Bottom"
    # torso
    hip_mat = top if outfit == "dress" else legs
    torso = "Npc_Accent" if outfit == "dealer" else top       # the dealer's waistcoat; the shirt shows on the arms
    B.limb((0, 0, 0.86), (0, 0, 1.04), P["hip"][1], P["waist"] * 1.05, hip_mat, "pelvis", 14, squash=P["hip"][0] / P["hip"][1])
    B.ball((0.0, 0, 0.87), (P["hip"][0] * 0.95, P["hip"][1] * 0.95, 0.07), hip_mat, "pelvis", 14, 6)
    B.limb((0, 0, 1.0), (0, 0, 1.26), P["waist"], P["chest"][1] * 0.92, torso, "spine", 14, squash=0.78)
    if P["belly"]:
        B.ball((0.06, 0, 1.08), (P["waist"] * 0.8, P["waist"] * 0.95, 0.15), torso, "spine", 14, 8)
    B.ball((0.0, 0, 1.33), P["chest"], torso, "chest", 14, 9)
    if P["bust"]:
        B.ball((0.05, 0, 1.31), (P["chest"][0] * 0.75 + P["bust"], P["chest"][1] * 0.8, 0.08), torso, "chest", 12, 7)
    # shoulder yoke: joins the arms to the chest
    B.limb((0, 0.18, 1.41), (0, -0.18, 1.41), P["yoke"], P["yoke"], top, "chest", 12, squash=0.8)
    # outfit layers
    if outfit == "dealer":
        B.box((P["chest"][0] + P["bust"] + 0.002, 0, 1.38), (0.03, 0.06, 0.12), "Npc_Top", "chest")   # shirt front
        B.box((0.012 + P["chest"][0], 0, 1.44), (0.03, 0.1, 0.04), "Npc_Trim", "neck")           # bow tie
    elif outfit == "suit":
        B.box((P["chest"][0] + 0.004, 0, 1.36), (0.03, 0.07, 0.16), "Npc_Accent", "chest")       # shirt front
        B.box((P["chest"][0] + 0.02, 0, 1.33), (0.02, 0.03, 0.17), "Npc_Trim", "chest")          # tie
    elif outfit == "dress":
        def skirt_w(co):
            t = max(0.0, min(1.0, (0.98 - co.z) / 0.5))
            side = "thigh_l" if co.y >= 0 else "thigh_r"
            return {"pelvis": 1.0 - t * 0.6, side: t * 0.6}
        B.limb((0, 0, 0.98), (0, 0, 0.42), P["hip"][1] * 1.02, 0.27, top, skirt_w, 18, squash=0.9)
    # neck and head
    B.limb((0, 0, 1.43), (0, 0, 1.58), 0.05, 0.048, "Npc_Skin", "neck", 10)
    B.ball((0.012, 0, 1.66), (0.1, 0.085, 0.115), "Npc_Skin", "head", 16, 10)
    B.ball((0.1, 0, 1.645), (0.02, 0.016, 0.03), "Npc_Skin", "head", 8, 5)                         # nose
    for k in (1, -1):
        B.ball((0.095, 0.034 * k, 1.68), 0.012, "Npc_Eyes", "head", 8, 5)
        B.ball((0.012, 0.085 * k, 1.665), (0.015, 0.01, 0.025), "Npc_Skin", "head", 8, 5)          # ears
    if hair == "short":
        B.ball((-0.012, 0, 1.70), (0.1, 0.09, 0.09), "Npc_Hair", "head", 14, 8)
    elif hair == "bun":
        B.ball((-0.015, 0, 1.70), (0.1, 0.092, 0.095), "Npc_Hair", "head", 14, 8)
        B.ball((-0.1, 0, 1.73), 0.045, "Npc_Hair", "head", 10, 6)
    elif hair == "long":
        B.ball((-0.015, 0, 1.70), (0.105, 0.095, 0.1), "Npc_Hair", "head", 14, 8)
        B.ball((-0.06, 0, 1.56), (0.06, 0.1, 0.14), "Npc_Hair", "head", 12, 8)
    # arms
    for s, k in (("l", 1), ("r", -1)):
        sh = Vector(BONE["upperarm_" + s][1])
        el = Vector(BONE["lowerarm_" + s][1])
        wr = Vector(BONE["hand_" + s][1])
        ht = Vector(BONE["hand_" + s][2])
        arm_mat = top if (sleeves or short_sleeves) else "Npc_Skin"
        fore_mat = top if sleeves else "Npc_Skin"
        B.ball(sh - Vector((0, 0.01 * k, 0.01)), 0.055 * L, arm_mat, "upperarm_" + s, 10, 7)
        if short_sleeves:
            mid = sh.lerp(el, 0.55)
            B.limb(sh, mid, 0.056 * L, 0.05 * L, top, "upperarm_" + s)
            B.limb(mid - Vector((0, 0, 0.01)), el, 0.042 * L, 0.04 * L, "Npc_Skin", "upperarm_" + s)
        else:
            B.limb(sh, el, 0.052 * L, 0.043 * L, arm_mat, "upperarm_" + s)
        B.ball(el, 0.041 * L, fore_mat, "lowerarm_" + s, 10, 6)
        B.limb(el, wr, 0.041 * L, 0.032 * L, fore_mat, "lowerarm_" + s)
        if sleeves:
            B.limb(wr + Vector((0, 0, 0.03)), wr, 0.036 * L, 0.036 * L, "Npc_Accent", "lowerarm_" + s, 8)   # cuff
        B.ball(wr.lerp(ht, 0.45), (0.03 * L, 0.022 * L, 0.06), "Npc_Skin", "hand_" + s, 8, 6)
    # legs
    for s, k in (("l", 1), ("r", -1)):
        hp = Vector(BONE["thigh_" + s][1])
        kn = Vector(BONE["calf_" + s][1])
        an = Vector(BONE["foot_" + s][1])
        thigh_mat = "Npc_Skin" if outfit == "dress" else legs
        calf_mat = "Npc_Skin" if outfit in ("dress", "resort") else legs
        B.limb(hp + Vector((0, 0, 0.04)), kn, 0.08 * L, 0.055 * L, thigh_mat, "thigh_" + s, 12)
        B.ball(kn, 0.058 * L, calf_mat, "calf_" + s, 10, 6)
        B.limb(kn, an, 0.058 * L, 0.04 * L, calf_mat, "calf_" + s, 10)
        B.ball(an, 0.042 * L, "Npc_Shoes", "foot_" + s, 8, 6)
        B.box((0.06, 0.10 * k, 0.04), (0.24, 0.09 * L, 0.08), "Npc_Shoes", "foot_" + s)
    return B.build(name, rig)


PEOPLE = [
    ("SK_Npc_DealerM", "A", "dealer", "short"),
    ("SK_Npc_DealerF", "B", "dealer", "bun"),
    ("SK_Npc_SuitM", "A", "suit", "short"),
    ("SK_Npc_ResortM", "C", "resort", "short"),
    ("SK_Npc_DressF", "B", "dress", "long"),
    ("SK_Npc_ResortF", "B", "blouse", "bun"),
]


# ------------------------------------------------------------------ motions
def pose_bone_quat(rig, bn, rot):
    """rot = (x, y, z) degrees about the armature axes, relative to the rest pose of the bone"""
    M = rig.data.bones[bn].matrix_local.to_3x3()
    R = Euler([math.radians(a) for a in rot], "XYZ").to_matrix()
    return (M.inverted() @ R @ M).to_quaternion()


def side(d, s, **kw):
    """mirror helper: values for the left side; x (abduction) and z (twist) change sign on the right"""
    k = 1 if s == "l" else -1
    return {n + "_" + s: (v[0] * k, v[1], v[2] * k) for n, v in kw.items()}


def both(**kw):
    out = {}
    for s in ("l", "r"):
        out.update(side(None, s, **kw))
    return out


def P(*dicts):
    out = {}
    for d in dicts:
        out.update(d)
    return out


STAND = P(both(upperarm=(5, 0, 0), lowerarm=(0, -10, 0)))
SIT_CHAIR = P({"pelvis": (0, 0, 0), "pelvis@": (0, 0, -0.33), "spine": (0, 4, 0)},
              both(thigh=(0, -72, 0), calf=(0, 72, 0), foot=(0, 0, 0), upperarm=(-8, -40, 0), lowerarm=(0, -55, 0)))
SIT_STOOL = P({"pelvis@": (0, 0, -0.10), "spine": (0, 15, 0)},
              both(thigh=(0, -78, 0), calf=(0, 85, 0), upperarm=(-6, -55, 0), lowerarm=(0, -20, 0)))
DEALER = P({"spine": (0, 18, 0)}, both(upperarm=(-6, -20, 0), lowerarm=(0, -40, 0)))


def walk_key(lead, passing):
    """lead: 'l' or 'r' foot forward (contact); passing: the other leg swinging through"""
    o = "r" if lead == "l" else "l"
    if not passing:
        return P({"pelvis@": (0, 0, -0.015)}, side(None, lead, thigh=(0, -22, 0), calf=(0, 5, 0), upperarm=(4, 15, 0)),
                 side(None, o, thigh=(0, 22, 0), calf=(0, 20, 0), upperarm=(4, -15, 0)), both(lowerarm=(0, -15, 0)))
    return P({"pelvis@": (0, 0, 0.012)}, side(None, lead, thigh=(0, 2, 0), calf=(0, 2, 0), upperarm=(4, 0, 0)),
             side(None, o, thigh=(0, -8, 0), calf=(0, 45, 0), upperarm=(4, 0, 0)), both(lowerarm=(0, -12, 0)))


MOTIONS = {
    "StandIdle": (120, [(0, STAND), (60, P(STAND, {"chest": (0, 1.5, 0), "spine": (0, 1, 0), "pelvis@": (0, 0.012, 0),
                                                  "head": (0, -2, 5)})), (120, STAND)]),
    "Walk": (30, [(0, walk_key("l", False)), (8, walk_key("l", True)), (15, walk_key("r", False)),
                  (23, walk_key("r", True)), (30, walk_key("l", False))]),
    "SitStool": (90, [(0, SIT_STOOL), (45, P(SIT_STOOL, {"chest": (0, 2, 0), "head": (0, 3, -4)})), (90, SIT_STOOL)]),
    "SitStoolPlay": (60, [(0, SIT_STOOL), (18, P(SIT_STOOL, side(None, "r", upperarm=(-6, -62, 0), lowerarm=(0, -40, 0)))),
                          (26, P(SIT_STOOL, side(None, "r", upperarm=(-6, -57, 0), lowerarm=(0, -22, 0)))),
                          (40, SIT_STOOL), (60, SIT_STOOL)]),
    "SitChair": (90, [(0, SIT_CHAIR), (45, P(SIT_CHAIR, {"chest": (0, 2, 0), "head": (0, 4, 6)})), (90, SIT_CHAIR)]),
    "SitChairCheer": (60, [(0, SIT_CHAIR),
                           (12, P(SIT_CHAIR, {"spine": (0, -6, 0), "head": (0, -12, 0)}, both(upperarm=(15, -165, 0), lowerarm=(0, -15, 0)))),
                           (20, P(SIT_CHAIR, {"spine": (0, -6, 0), "head": (0, -12, 0)}, both(upperarm=(22, -150, 0), lowerarm=(0, -30, 0)))),
                           (28, P(SIT_CHAIR, {"spine": (0, -6, 0), "head": (0, -12, 0)}, both(upperarm=(15, -168, 0), lowerarm=(0, -12, 0)))),
                           (46, SIT_CHAIR), (60, SIT_CHAIR)]),
    "SitChairSad": (60, [(0, SIT_CHAIR),
                         (15, P(SIT_CHAIR, {"spine": (0, 18, 0), "chest": (0, 6, 0), "head": (0, 22, 0)}, both(upperarm=(-4, -15, 0), lowerarm=(0, -25, 0)))),
                         (45, P(SIT_CHAIR, {"spine": (0, 18, 0), "chest": (0, 6, 0), "head": (0, 25, 8)}, both(upperarm=(-4, -15, 0), lowerarm=(0, -25, 0)))),
                         (60, SIT_CHAIR)]),
    "StandDrink": (120, [(0, STAND), (30, P(STAND, side(None, "r", upperarm=(-22, -32, 0), lowerarm=(0, -135, 0)), {"head": (0, -10, 0)})),
                         (60, P(STAND, side(None, "r", upperarm=(-22, -32, 0), lowerarm=(0, -130, 0)), {"head": (0, -6, 0)})),
                         (85, STAND), (120, STAND)]),
    "DealerIdle": (120, [(0, DEALER), (60, P(DEALER, {"head": (0, 0, 15), "chest": (0, 1, 0)})), (120, DEALER)]),
    "DealerDeal": (45, [(0, DEALER), (15, P(DEALER, side(None, "r", upperarm=(-6, -50, 25), lowerarm=(0, -20, 0)))),
                        (24, P(DEALER, side(None, "r", upperarm=(-6, -50, -20), lowerarm=(0, -20, 0)))), (45, DEALER)]),
    "DealerSpin": (60, [(0, DEALER), (20, P(DEALER, side(None, "r", upperarm=(-35, -40, 0), lowerarm=(0, -60, 0)))),
                        (30, P(DEALER, side(None, "r", upperarm=(-30, -45, 0), lowerarm=(0, -20, 0)))), (60, DEALER)]),
    "Bow": (60, [(0, STAND), (20, P(STAND, {"spine": (0, 32, 0), "chest": (0, 5, 0), "head": (0, 10, 0)})),
                 (40, P(STAND, {"spine": (0, 32, 0), "chest": (0, 5, 0), "head": (0, 10, 0)})), (60, STAND)]),
}


def use_action(rig, act):
    rig.animation_data_create()
    rig.animation_data.action = act
    # Blender 4.4+: an action holds slots; another rig (or a renamed one) must be pointed at the slot explicitly
    if hasattr(rig.animation_data, "action_slot") and len(getattr(act, "slots", [])) > 0:
        rig.animation_data.action_slot = act.slots[0]


def make_action(rig, name, length, keys):
    act = bpy.data.actions.new("A_Npc_" + name)
    use_action(rig, act)
    pb = rig.pose.bones
    for b in pb:
        b.rotation_mode = "QUATERNION"
    for f, pose in keys:
        for b in pb:
            rot = pose.get(b.name, (0, 0, 0))
            b.rotation_quaternion = pose_bone_quat(rig, b.name, rot)
            b.location = (0, 0, 0)
            if b.name == "pelvis" and "pelvis@" in pose:
                M = rig.data.bones["pelvis"].matrix_local.to_3x3()
                b.location = M.inverted() @ Vector(pose["pelvis@"])
            b.keyframe_insert("rotation_quaternion", frame=f)
            b.keyframe_insert("location", frame=f)
    act.use_fake_user = True
    act["length"] = length
    return act


# ------------------------------------------------------------------ export / preview
def export_fbx(path, objs, anim):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, apply_unit_scale=True, apply_scale_options="FBX_SCALE_NONE",
                             global_scale=1.0, axis_forward="-Z", axis_up="Y",
                             object_types={"ARMATURE"} if anim else {"ARMATURE", "MESH"},
                             use_mesh_modifiers=False, mesh_smooth_type="FACE", add_leaf_bones=False,
                             primary_bone_axis="Y", secondary_bone_axis="X", armature_nodetype="NULL",
                             bake_anim=anim, bake_anim_use_all_actions=False, bake_anim_use_nla_strips=False,
                             bake_anim_force_startend_keying=True, bake_anim_simplify_factor=0.0, path_mode="AUTO")


def setup_preview():
    sc = bpy.context.scene
    sc.render.engine = "BLENDER_WORKBENCH"
    sc.display.shading.light = "STUDIO"
    sc.display.shading.color_type = "MATERIAL"
    sc.display.shading.show_shadows = True
    sc.render.resolution_x, sc.render.resolution_y = 1200, 520
    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
    sc.collection.objects.link(cam)
    sc.camera = cam
    cam.data.lens = 50
    return cam


def main():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    clean()
    os.makedirs(ROOT, exist_ok=True)
    os.makedirs(PREV, exist_ok=True)
    rigs, meshes = [], []
    for i, (name, body, outfit, hair) in enumerate(PEOPLE):
        rig = make_armature()
        rig.name = "NpcRig"
        me = person(name, body, outfit, hair, rig)
        rigs.append(rig)
        meshes.append(me)
        if "export" in argv or not argv:
            export_fbx(os.path.join(ROOT, name + ".fbx"), [rig, me], False)
        # keep the rest of the people next to each other for the preview (rename so the next rig gets "NpcRig")
        rig.name = "Rig_" + name
        rig.location.y = -1.0 * i + 2.5
    acts = {}
    for n, (length, keys) in MOTIONS.items():
        acts[n] = make_action(rigs[0], n, length, keys)
    if "export" in argv or not argv:
        rig = rigs[0]
        rig.name = "NpcRig"
        loc = rig.location.copy()
        rig.location = (0, 0, 0)
        for n, act in acts.items():
            use_action(rig, act)
            bpy.context.scene.frame_start = 0
            bpy.context.scene.frame_end = MOTIONS[n][0]
            export_fbx(os.path.join(ROOT, "A_Npc_" + n + ".fbx"), [rig], True)
        rig.location = loc
    if "preview" in argv or not argv:
        cam = setup_preview()
        sc = bpy.context.scene
        # all six standing, three-quarter front
        for r in rigs:
            use_action(r, acts["StandIdle"])
        sc.frame_set(0)
        cam.location = (7.5, -3.2, 1.6)
        cam.rotation_euler = Euler((math.radians(88), 0, math.radians(68)), "XYZ")
        cam.data.lens = 38
        sc.render.filepath = os.path.join(PREV, "npc_lineup.png")
        bpy.ops.render.render(write_still=True)
        # every motion on the suit man, side view, at its middle frame
        for r in rigs:
            r.hide_render = True
        for m in meshes:
            m.hide_render = True
        rig, me = rigs[2], meshes[2]
        rig.hide_render = me.hide_render = False
        rig.location = (0, 0, 0)
        cam.location = (1.7, -2.6, 1.0)
        cam.rotation_euler = Euler((math.radians(86), 0, math.radians(33)), "XYZ")
        cam.data.lens = 32
        sc.render.resolution_x, sc.render.resolution_y = 480, 520
        for n, (length, keys) in MOTIONS.items():
            use_action(rig, acts[n])
            mid = keys[len(keys) // 2][0] if n != "Walk" else 0
            sc.frame_set(mid)
            sc.render.filepath = os.path.join(PREV, "npc_pose_%s.png" % n)
            bpy.ops.render.render(write_still=True)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ROOT, "CasinoNpc.blend"))
    print("NPC done", len(PEOPLE), "people", len(MOTIONS), "motions")


main()
