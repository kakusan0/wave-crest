"""Phase 22: previews of the exported F-35B parts (or the assault ship) -> SourceArt/Previews/.

  blender -b --factory-startup --python preview_jet.py -- jet        workbench, six views (jet_*.png)
  blender -b --factory-startup --python preview_jet.py -- ship       workbench, the assault ship (ship_*.png)
  blender -b --factory-startup --python preview_jet.py -- cycles [--samples 96] [--res 1280x720] [--cpu]
        Cycles, the "Have Glass V" sample material (Prompts/Phase22/textures.md):
        jet_hover_cycles.png    STOVL hover: lift fan door / aux inlet / roll posts open, the 3BSM down, gear down,
                                gold canopy, overcast light, a faint heat haze under the jet
        jet_closeup_cycles.png  close-up of the spine (RAM tape seams, panel differences)
        jet_cockpit_cycles.png  the seat-eye view of the cockpit through the gold canopy
Parts are placed from Content/CruiseShip/Jet/Data/F35B_parts_*.json (pivots in Unreal cm, Unreal frame) and opened with
their "Motion" rotations (Unreal Pitch / Yaw / Roll; a part with "parent" rides on its parent).
"""
import bpy, os, sys, json, math, glob
from mathutils import Vector, Matrix, Euler

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
PROJ = os.path.dirname(ROOT)
ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
what = ARGS[0] if ARGS else "jet"


def opt(name, default):
    return ARGS[ARGS.index(name) + 1] if name in ARGS else default


bpy.ops.wm.read_factory_settings(use_empty=True)
os.makedirs(os.path.join(ROOT, "Previews"), exist_ok=True)
TEX = os.path.join(ROOT, "Textures", "Jet")


def imp(path):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=path, axis_forward="-Z", axis_up="Y")
    new = list(set(bpy.data.objects) - before)
    for o in new:
        o.location = (0, 0, 0)
        o.rotation_euler = (0, 0, 0)
        o.scale = (1, 1, 1)
    return new


def load_parts():
    piv, motion = {}, {}
    for f in sorted(glob.glob(os.path.join(PROJ, "Content", "CruiseShip", "Jet", "Data", "F35B_parts_*.json"))):
        with open(f) as fh:
            d = json.load(fh)
        for k, v in d.items():
            if k == "Motion":
                motion.update(v)
            elif isinstance(v, list) and len(v) == 3 and all(isinstance(a, (int, float)) for a in v):
                piv[k] = v
    return piv, motion


def ue_loc(v):
    """Unreal cm (x fwd, y right, z up) -> Blender m (x fwd, y left, z up)"""
    return Vector((v[0] / 100.0, -v[1] / 100.0, v[2] / 100.0))


def ue_rot(r):
    """Unreal FRotator (Pitch, Yaw, Roll) in degrees -> Blender rotation (UE applies roll, then pitch, then yaw).
    UE +pitch lifts +x toward +z (Blender: -angle about y), +yaw turns +x to the right (-angle about z),
    +roll drops the right wing (+angle about x)."""
    p, y, ro = (math.radians(a) for a in r)
    return Matrix.Rotation(-y, 4, "Z") @ Matrix.Rotation(-p, 4, "Y") @ Matrix.Rotation(ro, 4, "X")


def build_jet(open_groups=()):
    """imports every F-35B part and places it; the Motion groups in open_groups take their full rotation"""
    piv, motion = load_parts()
    objs = {}
    for f in sorted(os.listdir(os.path.join(ROOT, "Jet"))):
        if not f.startswith("SM_F35B_") or not f.endswith(".fbx") or "AIM120" in f or "GBU32" in f:
            continue
        key = f[len("SM_F35B_"):-4]
        o = imp(os.path.join(ROOT, "Jet", f))
        if o:
            objs[key] = o[0]
    world = {}

    def place(key, depth=0):
        if key in world:
            return world[key]
        m = motion.get(key)
        rot = ue_rot(m["rot"]) if m and m.get("group") in open_groups else Matrix.Identity(4)
        par = m.get("parent") if m else None
        if par and par in objs and depth < 8:
            on = piv.get("%s_on%s" % (key, par))
            rel = ue_loc(on) if on else ue_loc(piv.get(key, [0, 0, 0])) - ue_loc(piv.get(par, [0, 0, 0]))
            mw = place(par, depth + 1) @ Matrix.Translation(rel) @ rot
        else:
            mw = Matrix.Translation(ue_loc(piv.get(key, [0, 0, 0]))) @ rot
        world[key] = mw
        return mw

    for k, o in objs.items():
        o.matrix_world = place(k)
    return objs


# ------------------------------------------------------------------ Cycles materials
def img(name, color):
    p = os.path.join(TEX, name + ".png")
    if not os.path.exists(p):
        return None
    im = bpy.data.images.load(p, check_existing=True)
    im.colorspace_settings.name = "sRGB" if color else "Non-Color"
    return im


def new_mat(name):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    for n in list(nt.nodes):
        nt.nodes.remove(n)
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    out.location = (900, 0)
    b = nt.nodes.new("ShaderNodeBsdfPrincipled")
    b.location = (500, 0)
    nt.links.new(b.outputs[0], out.inputs["Surface"])
    return m, nt, b


def have_glass_v():
    """the airframe skin: Have Glass V (gunmetal, matte RAM, a faint metallic sheen at grazing angles).
    The node graph and the reasons for each value are in Prompts/Phase22/textures.md (section 3)."""
    m, nt, b = new_mat("Jet_Skin_HGV")
    L = nt.links
    uv = nt.nodes.new("ShaderNodeTexCoord")
    uv.location = (-1300, 0)

    def tex(name, color, y):
        t = nt.nodes.new("ShaderNodeTexImage")
        t.image = img(name, color)
        t.location = (-1000, y)
        L.new(uv.outputs["UV"], t.inputs["Vector"])
        return t

    bc, orm = tex("T_F35B_Skin_BC", True, 400), tex("T_F35B_Skin_ORM", False, 100)
    nrm, msk = tex("T_F35B_Skin_N", False, -200), tex("T_F35B_Skin_Mask", False, -500)
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    sep.location = (-700, 100)
    L.new(orm.outputs["Color"], sep.inputs["Color"])
    sepm = nt.nodes.new("ShaderNodeSeparateColor")
    sepm.location = (-700, -500)
    L.new(msk.outputs["Color"], sepm.inputs["Color"])
    # base colour x AO
    ao = nt.nodes.new("ShaderNodeMix")
    ao.data_type = "RGBA"
    ao.blend_type = "MULTIPLY"
    ao.location = (-300, 400)
    ao.inputs["Factor"].default_value = 1.0
    L.new(bc.outputs["Color"], ao.inputs["A"])
    L.new(sep.outputs["Red"], ao.inputs["B"])
    L.new(ao.outputs["Result"], b.inputs["Base Color"])
    # roughness: the ORM G channel (painted 0.27..0.69) mapped to 0.30..0.62
    mr = nt.nodes.new("ShaderNodeMapRange")
    mr.location = (-400, 150)
    mr.inputs["To Min"].default_value = 0.30
    mr.inputs["To Max"].default_value = 0.62
    L.new(sep.outputs["Green"], mr.inputs["Value"])
    L.new(mr.outputs["Result"], b.inputs["Roughness"])
    L.new(sep.outputs["Blue"], b.inputs["Metallic"])
    # normal: the texture is DirectX (green down), Blender wants OpenGL -> invert green
    sepn = nt.nodes.new("ShaderNodeSeparateColor")
    sepn.location = (-700, -200)
    L.new(nrm.outputs["Color"], sepn.inputs["Color"])
    inv = nt.nodes.new("ShaderNodeMath")
    inv.operation = "SUBTRACT"
    inv.inputs[0].default_value = 1.0
    inv.location = (-500, -250)
    L.new(sepn.outputs["Green"], inv.inputs[1])
    comb = nt.nodes.new("ShaderNodeCombineColor")
    comb.location = (-300, -200)
    L.new(sepn.outputs["Red"], comb.inputs["Red"])
    L.new(inv.outputs["Value"], comb.inputs["Green"])
    L.new(sepn.outputs["Blue"], comb.inputs["Blue"])
    nm = nt.nodes.new("ShaderNodeNormalMap")
    nm.location = (-100, -200)
    nm.inputs["Strength"].default_value = 1.0
    L.new(comb.outputs["Color"], nm.inputs["Color"])
    L.new(nm.outputs["Normal"], b.inputs["Normal"])
    # coat: the clear binder over the metallic pigment, thinner on the matte RAM tape (mask R)
    cw = nt.nodes.new("ShaderNodeMapRange")
    cw.location = (-300, -500)
    cw.inputs["To Min"].default_value = 0.35
    cw.inputs["To Max"].default_value = 0.12
    L.new(sepm.outputs["Red"], cw.inputs["Value"])
    L.new(cw.outputs["Result"], b.inputs["Coat Weight"])
    b.inputs["Coat Roughness"].default_value = 0.28
    b.inputs["Coat IOR"].default_value = 1.45
    b.inputs["Coat Tint"].default_value = (0.93, 0.95, 1.0, 1)
    L.new(nm.outputs["Normal"], b.inputs["Coat Normal"])
    b.inputs["Specular IOR Level"].default_value = 0.45
    b.inputs["Specular Tint"].default_value = (0.74, 0.78, 0.86, 1)
    b.inputs["Sheen Weight"].default_value = 0.12
    b.inputs["Sheen Roughness"].default_value = 0.35
    b.inputs["Sheen Tint"].default_value = (0.55, 0.6, 0.7, 1)
    return m


def flat(name, rgb, rough, metal, **extra):
    m, nt, b = new_mat(name)
    b.inputs["Base Color"].default_value = (*rgb, 1)
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    for k, v in extra.items():
        b.inputs[k].default_value = v
    return m


def canopy_gold():
    """a thin gold-tinted canopy: a thin-wall transmissive Principled with a thin film (the ITO / gold layer)"""
    m, nt, b = new_mat("Jet_Glass_Gold")
    b.inputs["Base Color"].default_value = (0.95, 0.80, 0.45, 1)
    b.inputs["Roughness"].default_value = 0.03
    b.inputs["Transmission Weight"].default_value = 1.0
    b.inputs["Thin Wall"].default_value = True
    b.inputs["IOR"].default_value = 1.5
    b.inputs["Thin Film Thickness"].default_value = 160.0
    b.inputs["Thin Film IOR"].default_value = 1.6
    return m


def pcd():
    """the panoramic display: a dim green-grey picture under glass"""
    m, nt, b = new_mat("Cockpit_PcdGlass_C")
    b.inputs["Base Color"].default_value = (0.004, 0.005, 0.007, 1)
    b.inputs["Roughness"].default_value = 0.06
    w = nt.nodes.new("ShaderNodeTexWave")
    w.inputs["Scale"].default_value = 3.0
    w.location = (-400, -200)
    cr = nt.nodes.new("ShaderNodeValToRGB")
    cr.location = (-200, -200)
    cr.color_ramp.elements[0].color = (0.02, 0.06, 0.05, 1)
    cr.color_ramp.elements[1].color = (0.1, 0.45, 0.3, 1)
    nt.links.new(w.outputs["Fac"], cr.inputs["Fac"])
    nt.links.new(cr.outputs["Color"], b.inputs["Emission Color"])
    b.inputs["Emission Strength"].default_value = 1.2
    return m


def assign_materials(objs):
    skin = have_glass_v()
    screen = pcd()
    table = {
        "Jet_Skin": skin,
        "Jet_Tape": skin,
        "Jet_Dark": flat("Jet_Dark_C", (0.03, 0.03, 0.033), 0.5, 0.25),
        "Jet_Glass": canopy_gold(),
        "Jet_Nozzle": flat("Jet_Nozzle_C", (0.22, 0.19, 0.17), 0.42, 0.85),
        "Jet_NozzleLiner": flat("Jet_NozzleLiner_C", (0.32, 0.27, 0.22), 0.55, 0.2,
                                **{"Emission Color": (1.0, 0.35, 0.08, 1), "Emission Strength": 2.5}),
        "Jet_Tire": flat("Jet_Tire_C", (0.025, 0.025, 0.025), 0.85, 0.0),
        "Jet_Intake": flat("Jet_Intake_C", (0.55, 0.55, 0.53), 0.5, 0.0),
        "Cockpit_Plastic": flat("Cockpit_Plastic_C", (0.022, 0.022, 0.025), 0.68, 0.0),
        "Cockpit_Seat": flat("Cockpit_Seat_C", (0.08, 0.08, 0.07), 0.85, 0.0, **{"Sheen Weight": 0.4}),
        "Cockpit_Metal": flat("Cockpit_Metal_C", (0.12, 0.12, 0.13), 0.42, 0.7),
        "Cockpit_Screen": screen,
        "Cockpit_PcdGlass": screen,
        "Cockpit_PcdBezel": flat("Cockpit_PcdBezel_C", (0.02, 0.02, 0.022), 0.55, 0.3),
        "Cockpit_Handle": flat("Cockpit_Handle_C", (0.75, 0.6, 0.05), 0.5, 0.0),
        "Cockpit_Harness": flat("Cockpit_Harness_C", (0.12, 0.13, 0.1), 0.85, 0.0, **{"Sheen Weight": 0.3}),
        "Cockpit_Warning": flat("Cockpit_Warning_C", (0.8, 0.65, 0.05), 0.55, 0.0),
        "Cockpit_Rubber": flat("Cockpit_Rubber_C", (0.02, 0.02, 0.02), 0.9, 0.0),
    }
    for o in objs.values():
        for s in o.material_slots:
            if s.material is None:
                continue
            base = s.material.name.split(".")[0]
            if base in table:
                s.material = table[base]


def overcast_world(sc):
    """dramatic overcast: a bright grey cloud deck overhead, a darker horizon haze, a dark sea; a weak, soft sun"""
    w = bpy.data.worlds.new("Overcast")
    sc.world = w
    w.use_nodes = True
    nt = w.node_tree
    bg = nt.nodes["Background"]
    tc = nt.nodes.new("ShaderNodeTexCoord")
    sp = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(tc.outputs["Generated"], sp.inputs["Vector"])
    mr = nt.nodes.new("ShaderNodeMapRange")                 # direction z -1..1 -> 0..1
    mr.inputs["From Min"].default_value = -1.0
    nt.links.new(sp.outputs["Z"], mr.inputs["Value"])
    cr = nt.nodes.new("ShaderNodeValToRGB")
    e = cr.color_ramp.elements
    e[0].position, e[0].color = 0.40, (0.03, 0.04, 0.05, 1)
    e[1].position, e[1].color = 1.0, (0.62, 0.66, 0.72, 1)
    x = e.new(0.5)
    x.color = (0.20, 0.22, 0.25, 1)
    y = e.new(0.72)
    y.color = (0.42, 0.45, 0.5, 1)
    nt.links.new(mr.outputs["Result"], cr.inputs["Fac"])
    nt.links.new(cr.outputs["Color"], bg.inputs["Color"])
    bg.inputs["Strength"].default_value = 1.6
    sun = bpy.data.objects.new("Sun", bpy.data.lights.new("Sun", "SUN"))
    sun.data.energy = 1.2
    sun.data.angle = math.radians(25)
    sun.data.color = (1.0, 0.97, 0.92)
    sun.rotation_euler = Euler((math.radians(40), math.radians(15), math.radians(140)))
    sc.collection.objects.link(sun)


def cycles_setup(sc, samples, res):
    sc.render.engine = "CYCLES"
    gpu = False
    if "--cpu" not in ARGS:
        prefs = bpy.context.preferences.addons["cycles"].preferences
        for t in ("OPTIX", "CUDA"):
            try:
                prefs.compute_device_type = t
                prefs.get_devices()
                if any(d.type == t for d in prefs.devices):
                    for d in prefs.devices:
                        d.use = d.type == t
                    gpu = True
                    break
            except Exception:
                pass
    sc.cycles.device = "GPU" if gpu else "CPU"
    sc.cycles.samples = samples
    sc.cycles.use_denoising = True
    sc.cycles.max_bounces = 8
    sc.cycles.transmission_bounces = 8
    sc.render.resolution_x, sc.render.resolution_y = res
    sc.view_settings.view_transform = "AgX"
    try:
        sc.view_settings.look = "AgX - Medium High Contrast"
    except TypeError:
        pass
    sc.view_settings.exposure = 0.3
    print("cycles device:", sc.cycles.device)


def heat_haze(origin):
    """a faint scattering volume under the nozzle / lift fan (stands in for the heat haze of the UE effect)"""
    bpy.ops.mesh.primitive_cone_add(radius1=1.4, radius2=0.45, depth=4.0, location=origin + Vector((0, 0, -2.2)))
    c = bpy.context.active_object
    c.name = "HeatHaze"
    m = bpy.data.materials.new("HeatHaze")
    m.use_nodes = True
    nt = m.node_tree
    for n in list(nt.nodes):
        nt.nodes.remove(n)
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    vol = nt.nodes.new("ShaderNodeVolumePrincipled")
    vol.inputs["Density"].default_value = 0.025
    vol.inputs["Color"].default_value = (0.9, 0.85, 0.8, 1)
    nt.links.new(vol.outputs[0], out.inputs["Volume"])
    c.data.materials.append(m)
    return c


def render_cycles():
    sc = bpy.context.scene
    samples = int(opt("--samples", "96"))
    rx, ry = (int(a) for a in opt("--res", "1280x720").split("x"))
    cycles_setup(sc, samples, (rx, ry))
    objs = build_jet(open_groups=("FanDoor", "AuxInlet", "FanLow", "RollPost", "Nozzle"))
    assign_materials(objs)
    overcast_world(sc)
    bpy.ops.mesh.primitive_plane_add(size=600, location=(0, 0, -8.0))      # a dark, glossy sea 6 m under the wheels
    bpy.context.active_object.data.materials.append(flat("Sea_C", (0.02, 0.03, 0.035), 0.25, 0.0))
    piv, _ = load_parts()
    heat_haze(ue_loc(piv.get("NozzleA", [-700, 0, 0])) + Vector((-0.6, 0, -0.5)))
    heat_haze(ue_loc(piv.get("FanDoor", [-105, 0, 90])) + Vector((0, 0, -1.0)))
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    sc.collection.objects.link(cam)
    sc.camera = cam
    eye = ue_loc(piv.get("Eye", [162, 0, 47]))
    # (name, camera, target, lens, exposure): the hover from the front-left low (fan door, 3BSM down under the tail)
    shots = [("jet_hover_cycles", Vector((7.0, 13.5, -1.2)), Vector((-1.4, 0, -0.4)), 40, 0.3),
             ("jet_closeup_cycles", Vector((2.0, -3.2, 2.4)), Vector((-1.6, 0, 0.6)), 40, 0.3),
             ("jet_cockpit_cycles", eye, eye + Vector((1, 0, -0.18)), 16, 1.6)]
    for name, pos, tgt, lens, ev in shots:
        cam.data.lens = lens
        sc.view_settings.exposure = ev
        cam.location = pos
        cam.rotation_euler = (tgt - pos).to_track_quat("-Z", "Y").to_euler()
        sc.render.filepath = os.path.join(ROOT, "Previews", name + ".png")
        bpy.ops.render.render(write_still=True)
        print("rendered", name)


if what == "cycles":
    render_cycles()
    print("previews done")
    sys.exit(0)

if what == "jet":
    build_jet()
    views = [("front34", (14, 11, 6)), ("rear34", (-14, -10, 5)), ("top", (0.01, 0, 30)), ("side", (0, 22, 0.5)), ("below", (3, 8, -14)), ("cockpit", (1.62, 0.0, 0.47))]
    tgt = Vector((0, 0, 0))
else:
    imp(os.path.join(ROOT, "Jet", "SM_AssaultShip.fbx"))
    views = [("ship34", (220, 200, 120)), ("shipside", (0, -330, 30)), ("shiptop", (0.1, 0, 420)), ("shipdeck", (-140, 10, 40))]
    tgt = Vector((0, 0, 15))

sc = bpy.context.scene
sc.render.engine = "BLENDER_WORKBENCH"
sc.display.shading.light = "STUDIO"
sc.display.shading.color_type = "MATERIAL"
sc.display.shading.show_cavity = True
sc.render.resolution_x, sc.render.resolution_y = 960, 540
cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
sc.collection.objects.link(cam)
sc.camera = cam
for name, pos in views:
    cam.location = pos
    if name == "cockpit":
        cam.data.lens = 18
        d = Vector((1, 0, -0.35))
    else:
        cam.data.lens = 50
        d = tgt - Vector(pos)
    cam.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()
    sc.render.filepath = os.path.join(ROOT, "Previews", "%s_%s.png" % (what, name))
    bpy.ops.render.render(write_still=True)
print("previews done")
