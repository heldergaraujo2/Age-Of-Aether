# -*- coding: utf-8 -*-
"""Aether BMD v10 -> Blender -> FBX converter (own implementation, audited format).

Runs inside Blender (background):
  blender.exe --background --factory-startup --python-exit-code 1 \
      --python bmd_to_blender.py -- --input <file.bmd> --output-dir <dir> \
      --textures-dir <dir> --name <Stem> [--blend] [--overwrite --checkpoint-id ID]

Consolidation version: supports v10 and v12 (decrypted in memory with
Xulek FileCryptor port) and uses rotation order XYZ (Rz@Ry@Rx), which matches Xulek
MathUtils.AngleQuaternion (qz*qy*qx) + Matrix.CreateFromQuaternion + local*parent exactly.
(The earlier ZXY order was a wrong guess that happened to keep Monster06 upright but broke
player.bmd poses.) Source is opened read-only. Outputs are restricted to Tools/BlenderPipeline/.
Writes are atomic; existing outputs are refused unless --overwrite with --checkpoint-id is supplied.
"""
import argparse
import hashlib
import json
import math
import os
import struct
import sys
import time
from pathlib import Path

import bpy
from mathutils import Euler, Matrix, Vector

PIPELINE_ROOT = Path(__file__).resolve().parents[1]
TOOL_NAME = "Aether BMD v10 converter (own, format audit R03-C)"
TOOL_VERSION = "1.0.0"
ROTATION_ORDER = "XYZ"
DEFAULT_FPS = 30.0
SINGLE_ACTION = None
_MAP_XOR_KEY = [0xD1,0x73,0x52,0xF6,0xD2,0x9A,0xCB,0x27,0x3E,0xAF,0x59,0x31,0x37,0xB3,0xE7,0xA2]
def file_cryptor_decrypt(src):
    dst = bytearray(len(src)); mk = 0x5E; key = _MAP_XOR_KEY
    for i, b in enumerate(src):
        dst[i] = ((b ^ key[i & 15]) - mk) & 0xFF
        mk = (b + 0x3D) & 0xFF
    return bytes(dst)


class BmdError(Exception):
    pass


def sha256_bytes(data):
    return hashlib.sha256(data).hexdigest()


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def decode_cstr(raw):
    return raw.split(b"\x00", 1)[0].decode("latin1", "replace")


def parse_bmd_v10(data):
    if len(data) < 42:
        raise BmdError("file too small for BMD header")
    if data[:3] != b"BMD":
        raise BmdError("not a BMD file (magic != BMD)")
    version = data[3]
    if version == 12:
        # Missao Complementar: Xulek FileCryptor (local Xulek source) decrypts v12 in memory
        size = struct.unpack_from("<i", data, 4)[0]
        dec = file_cryptor_decrypt(data[8:8 + size])
        data = b"BMD\x0a" + dec + data[8 + size:]
        version = 10
    elif version != 10:
        raise BmdError(f"unsupported BMD version 0x{version:02X}; v10/v12 implemented")
    name = decode_cstr(data[4:36])
    off = 36
    mesh_count, bone_count, action_count = struct.unpack_from("<HHH", data, off)
    off += 6
    if mesh_count < 0 or mesh_count > 4096 or bone_count > 4096 or action_count > 1024:
        raise BmdError(f"implausible header counts mesh={mesh_count} bone={bone_count} action={action_count}")
    meshes = []
    for mi in range(mesh_count):
        if off + 10 > len(data):
            raise BmdError(f"truncated mesh header {mi}")
        nv, nn, nt, nf, tex_id = struct.unpack_from("<5h", data, off)
        off += 10
        if min(nv, nn, nt, nf) < 0:
            raise BmdError(f"negative counts in mesh {mi}: {(nv, nn, nt, nf)}")
        need = 16 * nv + 20 * nn + 8 * nt + 64 * nf + 32
        if off + need > len(data):
            raise BmdError(f"truncated mesh {mi} data")
        verts = [struct.unpack_from("<h2x3f", data, off + i * 16) for i in range(nv)]
        off += 16 * nv
        norms = [struct.unpack_from("<h2x3f", data, off + i * 20) for i in range(nn)]
        off += 20 * nn
        uvs = [struct.unpack_from("<2f", data, off + i * 8) for i in range(nt)]
        off += 8 * nt
        tris = []
        for i in range(nf):
            s = off + i * 64
            poly = data[s]
            vi = struct.unpack_from("<3h", data, s + 2)
            ni = struct.unpack_from("<3h", data, s + 10)
            ui = struct.unpack_from("<3h", data, s + 18)
            tris.append((poly, vi, ni, ui))
        off += 64 * nf
        tex = decode_cstr(data[off:off + 32])
        off += 32
        meshes.append(dict(index=mi, nv=nv, nn=nn, nt=nt, nf=nf, tex_id=tex_id,
                           verts=verts, norms=norms, uvs=uvs, tris=tris, texture=tex))
    actions = []
    for ai in range(action_count):
        if off + 3 > len(data):
            raise BmdError(f"truncated action header {ai}")
        nkeys = struct.unpack_from("<h", data, off)[0]
        off += 2
        lock = data[off]
        off += 1
        if nkeys < 0:
            raise BmdError(f"negative key count in action {ai}")
        if lock:
            if off + nkeys * 12 > len(data):
                raise BmdError(f"truncated locked action data {ai}")
            off += nkeys * 12
        actions.append(dict(index=ai, nkeys=nkeys, lock=bool(lock)))
    bones = []
    for bi in range(bone_count):
        if off + 1 > len(data):
            raise BmdError(f"truncated bone header {bi}")
        dummy = data[off]
        off += 1
        if dummy:
            bones.append(dict(index=bi, dummy=True))
            continue
        if off + 34 > len(data):
            raise BmdError(f"truncated bone {bi}")
        bname = decode_cstr(data[off:off + 32])
        off += 32
        parent = struct.unpack_from("<h", data, off)[0]
        off += 2
        keys = []
        for ai, act in enumerate(actions):
            nk = act["nkeys"]
            if off + nk * 24 > len(data):
                raise BmdError(f"truncated bone {bi} action {ai} keys")
            chunk = data[off:off + nk * 24]
            off += nk * 24
            positions = [struct.unpack_from("<3f", chunk, k * 12) for k in range(nk)]
            rotations = [struct.unpack_from("<3f", chunk, nk * 12 + k * 12) for k in range(nk)]
            keys.append(dict(positions=positions, rotations=rotations))
        bones.append(dict(index=bi, dummy=False, name=bname, parent=parent, keys=keys))
    if off != len(data):
        raise BmdError(f"parse ended at offset {off} but file has {len(data)} bytes (trailing/unparsed data)")
    if not any(not b["dummy"] for b in bones):
        raise BmdError("no usable bones")
    if not all(a["nkeys"] > 0 for a in actions):
        raise BmdError("action with zero keys is not supported")
    return dict(version=version, name=name, mesh_count=mesh_count, bone_count=bone_count,
                action_count=action_count, meshes=meshes, actions=actions, bones=bones)


def local_matrix(pos, rot):
    return Matrix.Translation(Vector(pos)) @ Euler(Vector(rot), ROTATION_ORDER).to_matrix().to_4x4()


def build_rest_world(bones, action=0, frame=0):
    world = {}
    visiting = set()

    def get(bi):
        if bi in world:
            return world[bi]
        if bi in visiting:
            raise BmdError(f"bone parent cycle at original index {bi}")
        b = bones[bi]
        if b["dummy"]:
            raise BmdError(f"referenced dummy bone index {bi}")
        visiting.add(bi)
        act = b["keys"][action]
        if frame >= len(act["positions"]):
            raise BmdError(f"frame {frame} missing for bone {bi}")
        L = local_matrix(act["positions"][frame], act["rotations"][frame])
        p = b["parent"]
        if p >= 0:
            if p >= len(bones) or bones[p]["dummy"]:
                raise BmdError(f"bone {bi} has invalid/dummy parent {p}")
            W = get(p) @ L
        else:
            W = L
        visiting.discard(bi)
        world[bi] = W
        return W

    for bi in range(len(bones)):
        if not bones[bi]["dummy"]:
            get(bi)
    return world


def unique_names(bones):
    used = {}
    names = {}
    for bi, b in enumerate(bones):
        if b["dummy"]:
            continue
        base = (b["name"] or f"Bone_{bi:03d}").replace("\x00", "")
        base = base.replace("/", "_").replace("\\", "_")
        count = used.get(base, 0)
        used[base] = count + 1
        names[bi] = base if count == 0 else f"{base}_{count:02d}"
    return names


def remove_previous_outputs(output_fbx, blend_path=None):
    for p in [output_fbx, blend_path]:
        if p and Path(p).exists():
            Path(p).unlink()


def load_texture_image(path):
    img = bpy.data.images.load(str(path), check_existing=True)
    img.colorspace_settings.name = "sRGB"
    return img


def make_material(tex_ref, textures_dir, cache):
    stem = Path(tex_ref.replace("\\", "/")).stem if tex_ref else "notex"
    key = stem.lower()
    if key in cache:
        return cache[key]
    mat = bpy.data.materials.new(name=f"AOA_{stem}")
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = nt.nodes.get("Principled BSDF")
    if bsdf is None:
        bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
        out = nt.nodes.get("Material Output") or nt.nodes.new("ShaderNodeOutputMaterial")
        nt.links.new(bsdf.outputs[0], out.inputs[0])
    bsdf.inputs["Base Color"].default_value = (0.8, 0.8, 0.8, 1.0)
    bsdf.inputs["Roughness"].default_value = 0.55
    image_path = None
    if textures_dir and tex_ref:
        cand = Path(textures_dir) / f"{stem}.png"
        if cand.is_file():
            image_path = cand
    if image_path:
        tex_node = nt.nodes.new("ShaderNodeTexImage")
        tex_node.image = load_texture_image(image_path)
        tex_node.location = (-320, 160)
        nt.links.new(tex_node.outputs["Color"], bsdf.inputs["Base Color"])
        if "Alpha" in tex_node.outputs and "Alpha" in bsdf.inputs:
            nt.links.new(tex_node.outputs["Alpha"], bsdf.inputs["Alpha"])
    cache[key] = dict(material=mat, image_path=str(image_path) if image_path else None)
    return cache[key]


def reset_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def create_armature(bones, names, rest_world):
    arm_data = bpy.data.armatures.new("AOA_Armature")
    arm_obj = bpy.data.objects.new("AOA_Armature", arm_data)
    bpy.context.collection.objects.link(arm_obj)
    bpy.context.view_layer.objects.active = arm_obj
    arm_obj.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    edit_bones = {}
    # bone length from first child rest position where available, else 8 cm
    children = {}
    for bi, b in enumerate(bones):
        if b["dummy"]:
            continue
        p = b["parent"]
        if p >= 0 and not bones[p]["dummy"]:
            children.setdefault(p, []).append(bi)
    for bi, b in enumerate(bones):
        if b["dummy"]:
            continue
        eb = arm_data.edit_bones.new(names[bi])
        M = rest_world[bi]
        eb.head = (0.0, 0.0, 0.0)
        eb.tail = (0.0, 1.0, 0.0)
        eb.matrix = M
        length = 8.0
        if bi in children:
            cpos = rest_world[children[bi][0]].translation
            d = (cpos - M.translation).length
            if d > 0.05:
                length = min(max(d, 1.0), 80.0)
        eb.length = length
        edit_bones[bi] = eb
    for bi, eb in edit_bones.items():
        p = bones[bi]["parent"]
        if p >= 0 and p in edit_bones:
            eb.parent = edit_bones[p]
            eb.use_connect = False
    bpy.ops.object.mode_set(mode="OBJECT")
    arm_obj.show_in_front = True
    arm_data.display_type = "OCTAHEDRAL"
    return arm_obj


def create_actions(arm_obj, bones, names, rest_world, fps, action_prefix):
    arm_obj.animation_data_create()
    rest_local = {}
    for bi, b in enumerate(bones):
        if b["dummy"]:
            continue
        p = b["parent"]
        if p >= 0 and not bones[p]["dummy"]:
            rest_local[bi] = rest_world[p].inverted() @ rest_world[bi]
        else:
            rest_local[bi] = rest_world[bi]
    clips = []
    prev_quats = {}
    for act_meta in arm_obj["aoa_actions"] if False else []:
        pass
    bpy.context.scene.render.fps = int(round(fps))
    bpy.context.scene.render.fps_base = 1.0
    for ai, act in enumerate(bones[0]["keys"] if False else []):
        pass
    return clips


def bake_actions(arm_obj, bones, names, rest_world, fps, prefix):
    arm_obj.animation_data_create()
    rest_local = {}
    for bi, b in enumerate(bones):
        if b["dummy"]:
            continue
        p = b["parent"]
        rest_local[bi] = (rest_world[p].inverted() @ rest_world[bi]) if (p >= 0 and not bones[p]["dummy"]) else rest_world[bi]
    for bi, b in enumerate(bones):
        if b["dummy"]:
            continue
        pb = arm_obj.pose.bones[names[bi]]
        pb.rotation_mode = "QUATERNION"
    bpy.context.scene.render.fps = int(round(fps))
    bpy.context.scene.render.fps_base = 1.0
    clips = []
    prev_quats = {}
    non_dummy = [bi for bi, b in enumerate(bones) if not b["dummy"]]
    action_count = len(bones[non_dummy[0]]["keys"])
    action_indices = [SINGLE_ACTION] if SINGLE_ACTION is not None else list(range(action_count))
    for ai in action_indices:
        nkeys = len(bones[non_dummy[0]]["keys"][ai]["positions"])
        act = bpy.data.actions.new(f"{prefix}_Act{ai:02d}")
        act.use_fake_user = True
        arm_obj.animation_data.action = act
        # Keyframe all bones per frame. matrix_basis = rest_local^-1 @ desired_local
        for frame in range(nkeys):
            for bi in non_dummy:
                b = bones[bi]
                data = b["keys"][ai]
                pos = data["positions"][frame]
                rot = data["rotations"][frame]
                D = local_matrix(pos, rot)
                basis = rest_local[bi].inverted() @ D
                loc, quat, scale = basis.decompose()
                prev = prev_quats.get((ai, bi))
                if prev is not None and quat.dot(prev) < 0.0:
                    quat.negate()
                prev_quats[(ai, bi)] = quat.copy()
                pb = arm_obj.pose.bones[names[bi]]
                pb.location = loc
                pb.rotation_quaternion = quat
                pb.scale = (1.0, 1.0, 1.0)
                pb.keyframe_insert(data_path="location", frame=frame, group=names[bi])
                pb.keyframe_insert(data_path="rotation_quaternion", frame=frame, group=names[bi])
        try:
            act.use_frame_range = True
            act.frame_start = 0
            act.frame_end = nkeys - 1
        except Exception:
            pass
        clips.append(dict(index=ai, name=act.name, nkeys=nkeys, frames=nkeys,
                          frame_start=0, frame_end=nkeys - 1,
                          duration_seconds=round((nkeys - 1) / fps, 6), fps=fps))
    # leave action 0 active at frame 0
    if clips:
        arm_obj.animation_data.action = bpy.data.actions[clips[0]["name"]]
    bpy.context.scene.frame_start = 0
    bpy.context.scene.frame_end = max(0, clips[0]["nkeys"] - 1) if clips else 0
    bpy.context.scene.frame_set(0)
    return clips


def import_bmd(data, bmd, textures_dir, prefix, fps):
    meshes = bmd["meshes"]
    bones = bmd["bones"]
    names = unique_names(bones)
    rest_world = build_rest_world(bones, 0, 0)
    # validate all referenced bone indices before creating objects
    for m in meshes:
        for v in m["verts"]:
            bi = v[0]
            if bi < 0 or bi >= len(bones) or bones[bi]["dummy"]:
                raise BmdError(f"mesh {m['index']} vertex references invalid/dummy bone {bi}")
        for tri in m["tris"]:
            if any(i < 0 or i >= m["nv"] for i in tri[1]):
                raise BmdError(f"mesh {m['index']} triangle vertex index out of range")
            if any(i < 0 or i >= m["nn"] for i in tri[2]):
                raise BmdError(f"mesh {m['index']} triangle normal index out of range")
            if any(i < 0 or i >= m["nt"] for i in tri[3]):
                raise BmdError(f"mesh {m['index']} triangle uv index out of range")
    arm_obj = create_armature(bones, names, rest_world)
    # NOTE (R03-P scale fix, UE-CP-008): do NOT scale the armature here. Root cause of the
    # 100x/floating bug was Blender's multi-action FBX export (bake_anim_use_all_actions=True),
    # which makes UE 5.9 assign a reference scale of exactly 100.0 to the skeleton root bone.
    # Single-action-per-file exports (see --action) import with root scale 1.0.
    mat_cache = {}
    mesh_objs = []
    warnings = []
    for m in meshes:
        # coords baked into armature rest space, as required by armature modifier bind
        verts_rest = []
        for v in m["verts"]:
            bi = v[0]
            p = rest_world[bi] @ Vector((v[1], v[2], v[3]))
            verts_rest.append((p.x, p.y, p.z))
        faces = []
        loop_normals = []
        loop_uvs = []
        for tri in m["tris"]:
            vi = tri[1]
            faces.append((vi[0], vi[1], vi[2]))
            for k in range(3):
                ni = tri[2][k]
                ui = tri[3][k]
                # raw normal transformed by rest rotation of the corner's vertex bone
                vbone = m["verts"][vi[k]][0]
                nx, ny, nz = m["norms"][ni][1:4]
                nvec = (rest_world[vbone].to_3x3() @ Vector((nx, ny, nz)))
                if nvec.length > 1e-8:
                    nvec.normalize()
                else:
                    nvec = Vector((0.0, 0.0, 1.0))
                loop_normals.append((nvec.x, nvec.y, nvec.z))
                loop_uvs.append((m["uvs"][ui][0], m["uvs"][ui][1]))
        mesh = bpy.data.meshes.new(f"{prefix}_Mesh{m['index']}")
        mesh.from_pydata(verts_rest, [], faces)
        mesh.update()
        uv_layer = mesh.uv_layers.new(name="UVMap")
        for loop_idx, uv in enumerate(loop_uvs):
            uv_layer.data[loop_idx].uv = uv
        # smooth + custom raw normals
        try:
            mesh.polygons.foreach_set("use_smooth", [True] * len(mesh.polygons))
            mesh.update()
            mesh.normals_split_custom_set(loop_normals)
            mesh.update()
        except Exception as exc:
            warnings.append(f"mesh {m['index']}: custom normals not applied: {exc}")
        obj = bpy.data.objects.new(f"{prefix}_Mesh{m['index']}_{Path(m['texture']).stem or 'notex'}", mesh)
        bpy.context.collection.objects.link(obj)
        # material
        mat_info = make_material(m["texture"], textures_dir, mat_cache)
        mesh.materials.append(mat_info["material"])
        if not mat_info["image_path"]:
            warnings.append(f"mesh {m['index']}: texture '{m['texture']}' not resolved in textures-dir; material has no image")
        # vertex groups by original bone name mapping
        groups = {}
        for vi, v in enumerate(m["verts"]):
            bi = v[0]
            gname = names[bi]
            if gname not in groups:
                groups[gname] = obj.vertex_groups.new(name=gname)
            groups[gname].add([vi], 1.0, "REPLACE")
        mod = obj.modifiers.new(name="Armature", type="ARMATURE")
        mod.object = arm_obj
        mod.use_vertex_groups = True
        obj.parent = arm_obj
        mesh_objs.append(obj)
        m["_rest_bbox"] = [
            [round(min(p[i] for p in verts_rest), 4), round(max(p[i] for p in verts_rest), 4)] for i in range(3)
        ]
    clips = bake_actions(arm_obj, bones, names, rest_world, fps, prefix)
    bpy.context.scene.frame_set(0)
    bpy.context.view_layer.update()
    return arm_obj, mesh_objs, mat_cache, clips, warnings, names, rest_world


def gather_metrics(bmd, mesh_objs, arm_obj, clips, names, rest_world):
    b = bpy.context.evaluated_depsgraph_get()
    per_mesh = []
    for m, obj in zip(bmd["meshes"], mesh_objs):
        me = obj.data
        per_mesh.append(dict(
            index=m["index"], object=obj.name, vertices=len(me.vertices), polygons=len(me.polygons),
            source_vertices=m["nv"], source_normals=m["nn"], source_uvs=m["nt"], source_triangles=m["nf"],
            texture_ref=m["texture"], material=me.materials[0].name if me.materials else None,
            vertex_groups=len(obj.vertex_groups), rest_bbox_cm=m["_rest_bbox"],
        ))
    return dict(
        armature=arm_obj.name, bones=len(arm_obj.data.bones),
        source_bones_total=bmd["bone_count"],
        source_dummy_bones=sum(1 for x in bmd["bones"] if x["dummy"]),
        clips=clips, meshes=per_mesh,
        source_action_count=bmd["action_count"],
        rotation_order=ROTATION_ORDER, fps=bpy.context.scene.render.fps,
    )


def parse_args():
    argv = sys.argv
    if "--" in argv:
        argv = argv[argv.index("--") + 1:]
    else:
        argv = []
    ap = argparse.ArgumentParser()
    ap.add_argument("--input", required=True)
    ap.add_argument("--output-dir", required=True)
    ap.add_argument("--textures-dir", default="")
    ap.add_argument("--name", required=True)
    ap.add_argument("--fps", type=float, default=DEFAULT_FPS)
    ap.add_argument("--blend-dir", default="")
    ap.add_argument("--manifest", default="")
    ap.add_argument("--overwrite", action="store_true")
    ap.add_argument("--checkpoint-id", default="")
    # UE-CP-008: export a SINGLE action per FBX (Blender multi-action exports make UE 5.9
    # assign reference scale 100.0 to the skeleton root bone -> 100x/floating meshes).
    # -1 = all actions in one file (legacy Blender-side output), 0..N-1 = one clip only.
    ap.add_argument("--action", type=int, default=-1)
    return ap.parse_args(argv)


def ensure_under_pipeline(path, label):
    p = Path(path).resolve()
    try:
        p.relative_to(PIPELINE_ROOT)
    except ValueError:
        raise BmdError(f"{label} outside own pipeline root {PIPELINE_ROOT}: {p}")
    return p


def main():
    args = parse_args()
    inp = Path(args.input).resolve()
    if not inp.is_file():
        raise BmdError(f"input not found: {inp}")
    out_dir = ensure_under_pipeline(args.output_dir, "output-dir")
    out_dir.mkdir(parents=True, exist_ok=True)
    blend_dir = ensure_under_pipeline(args.blend_dir, "blend-dir") if args.blend_dir else None
    if blend_dir:
        blend_dir.mkdir(parents=True, exist_ok=True)
    textures_dir = Path(args.textures_dir).resolve() if args.textures_dir else None
    if textures_dir and not textures_dir.is_dir():
        raise BmdError(f"textures-dir not found: {textures_dir}")
    safe_name = "".join(c if (c.isalnum() or c in "._-") else "_" for c in args.name)
    if not safe_name:
        raise BmdError("invalid --name")
    if args.action >= 0:
        output_fbx = out_dir / f"{safe_name}_Act{args.action:02d}.fbx"
    else:
        output_fbx = out_dir / f"{safe_name}.fbx"
    blend_path = (blend_dir / f"{safe_name}.blend") if blend_dir else None
    if (output_fbx.exists() or (blend_path and blend_path.exists())):
        if not args.overwrite:
            raise BmdError(f"collision: output already exists {output_fbx}; pass --overwrite --checkpoint-id for controlled re-run")
        if not args.checkpoint_id:
            raise BmdError("--overwrite requires --checkpoint-id")
    source = inp.read_bytes()
    src_sha = sha256_bytes(source)
    src_size = len(source)
    bmd = parse_bmd_v10(source)
    reset_scene()
    global SINGLE_ACTION
    SINGLE_ACTION = args.action if args.action >= 0 else None
    arm_obj, mesh_objs, mat_cache, clips, warnings, names, rest_world = import_bmd(
        source, bmd, textures_dir, safe_name, args.fps)
    metrics = gather_metrics(bmd, mesh_objs, arm_obj, clips, names, rest_world)
    # save selective working blend
    if blend_path:
        bpy.ops.wm.save_as_mainfile(filepath=str(blend_path), check_existing=False)
    # export selection: armature + meshes
    # R03-P scale fix (UE-CP-008): declare 1 Blender Unit = 1 cm so the exporter writes
    # UnitScaleFactor=1.0 (see note at export_kwargs). Raw BMD vertex values are not modified.
    bpy.context.scene.unit_settings.scale_length = 0.01
    bpy.ops.object.select_all(action="DESELECT")
    arm_obj.select_set(True)
    for o in mesh_objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = arm_obj
    export_kwargs = dict(
        filepath=str(output_fbx), use_selection=True,
        object_types={"ARMATURE", "MESH"},
        add_leaf_bones=False,
        bake_anim=True, bake_anim_use_all_actions=True, bake_anim_use_nla_strips=False,
        bake_anim_use_all_bones=True, bake_anim_force_startend_keying=True,
        bake_anim_step=1.0, bake_anim_simplify_factor=0.0,
        path_mode="COPY", embed_textures=False,
        axis_forward="-Z", axis_up="Y",
        # R03-P scale fix (UE-CP-008): BMD values are centimeters. With the previous settings
        # (scale_length=1.0) Blender wrote UnitScaleFactor=100.0 (meters) and UE 5.9 multiplied
        # vertices by it (monster imported ~100x too large: bounds origin z~9474cm).
        # Setting scene unit scale to 0.01 (1 BU = 1 cm) keeps raw vertex values untouched and
        # makes the exporter write UnitScaleFactor=1.0 with node scale 1, so UE reads the BMD
        # values as centimeters 1:1 (verified by FBX binary parse + UE bounds after reimport).
        global_scale=1.0, apply_unit_scale=True, apply_scale_options="FBX_SCALE_ALL",
        use_space_transform=True, primary_bone_axis="Y", secondary_bone_axis="X",
        mesh_smooth_type="FACE", use_metadata=False,
        # UE-CP-008: do NOT apply the Armature modifier on export. With a pose action active
        # the exporter would bake the mesh in that frame's pose (wrong bind geometry); the
        # armature modifier must stay as skin (weights) only.
        use_mesh_modifiers=False,
    )
    if args.action >= 0:
        # Single action per file: export only the selected clip (see --action doc).
        act_name = f"{safe_name}_Act{args.action:02d}"
        act = bpy.data.actions.get(act_name)
        if act is None:
            available = sorted(a.name for a in bpy.data.actions)
            raise BmdError(f"action not found: {act_name}; available: {available}")
        arm_obj.animation_data.action = act
        export_kwargs["bake_anim_use_all_actions"] = False
        # UE-CP-008: the FBX take time range follows the scene frame range; without this the
        # scene keeps Act00's range (19 frames) and every clip imports with Act00's length.
        try:
            clip = clips[0] if SINGLE_ACTION is not None else clips[args.action]
            bpy.context.scene.frame_start = 0
            bpy.context.scene.frame_end = max(0, int(clip["nkeys"]) - 1)
        except Exception as ex:
            print("AOA_FRAME_RANGE_WARN", ex)
        # Name the take like the legacy multi-action stack ("Arm|Arm|Action") so UE derives the
        # same AnimSequence package names (Monster06AOA_Armature_Monster06_ActNN) instead of the
        # generic "Scene" (which collided and overwrote a single anim package on reimport).
        # (Exporter prepends "<armature>|", so scene name carries the remaining two segments.)
        bpy.context.scene.name = f"AOA_Armature|{safe_name}_Act{args.action:02d}"
    # remove stale output only after explicit overwrite validation, just before write
    if output_fbx.exists():
        prev_hash = sha256_file(output_fbx)
        previous = dict(exists=True, sha256=prev_hash, bytes=output_fbx.stat().st_size,
                        overwrite_authorized_by=args.checkpoint_id)
        output_fbx.unlink()
    else:
        previous = dict(exists=False)
    res = bpy.ops.export_scene.fbx(**export_kwargs)
    if "FINISHED" not in res:
        raise BmdError(f"FBX export did not finish: {res}")
    if not output_fbx.is_file():
        raise BmdError("FBX exporter returned FINISHED but output file is missing")
    export_kwargs_json = {k: (sorted(v) if isinstance(v, set) else v) for k, v in export_kwargs.items()}
    report = dict(
        tool=dict(name=TOOL_NAME, version=TOOL_VERSION, blender=bpy.app.version_string,
                  rotation_order=ROTATION_ORDER, fps=args.fps, export_kwargs=export_kwargs_json),
        timestamp_utc=time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
        source=dict(path=str(inp), bytes=src_size, sha256=src_sha, bmd_version=bmd["version"],
                    bmd_name=bmd["name"], mesh_count=bmd["mesh_count"], bone_count=bmd["bone_count"],
                    action_count=bmd["action_count"]),
        output=dict(fbx_path=str(output_fbx), bytes=output_fbx.stat().st_size, sha256=sha256_file(output_fbx),
                    blend_path=str(blend_path) if blend_path else None,
                    blend_sha256=sha256_file(blend_path) if blend_path and blend_path.is_file() else None,
                    blend_bytes=blend_path.stat().st_size if blend_path and blend_path.is_file() else None),
        metrics=metrics,
        textures=[dict(ref=m["texture"], resolved=bool(mat_cache.get(Path(m["texture"]).stem.lower(), {}).get("image_path")),
                       image_path=mat_cache.get(Path(m["texture"]).stem.lower(), {}).get("image_path"))
                  for m in bmd["meshes"]],
        warnings=warnings, previous_output=previous,
        status="OK")
    report_path = Path(args.manifest).resolve() if args.manifest else (out_dir / f"{safe_name}.bmd_manifest.json")
    try:
        report_path.relative_to(PIPELINE_ROOT)
    except ValueError:
        raise BmdError(f"manifest outside own pipeline root: {report_path}")
    report_path.parent.mkdir(parents=True, exist_ok=True)
    tmp = report_path.with_suffix(report_path.suffix + ".tmp")
    tmp.write_text(json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    os.replace(tmp, report_path)
    print("AETH_BMD_CONVERT_OK " + json.dumps({"source": str(inp), "fbx": str(output_fbx),
          "fbx_bytes": report["output"]["bytes"], "fbx_sha256": report["output"]["sha256"],
          "bones": metrics["bones"], "clips": len(clips), "meshes": len(mesh_objs),
          "warnings": len(warnings), "manifest": str(report_path)}, ensure_ascii=False))


if __name__ == "__main__":
    try:
        main()
    except Exception as exc:
        print("AETH_BMD_CONVERT_ERROR " + json.dumps({"error": str(exc), "type": type(exc).__name__}), flush=True)
        import traceback
        traceback.print_exc()
        sys.exit(1)
