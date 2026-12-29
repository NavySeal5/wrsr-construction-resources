"""Render the exported game asset and its icon with Blender in background mode."""
from math import radians
from pathlib import Path
from struct import iter_unpack, unpack_from
import sys

import bpy
from mathutils import Vector

HERE = Path(__file__).resolve().parent
ITEM = HERE / "3865869776" / "BananaMonument"
OUT = HERE.parents[1] / "build" / "banana"
OUT.mkdir(parents=True, exist_ok=True)
DETAIL = "--detail" in sys.argv
DISTANT = "--distant" in sys.argv
ICON = "--icon" in sys.argv
SHADOW = "--shadow" in sys.argv


def material(label, path, factor):
    mat = bpy.data.materials.new(label)
    tree = mat.node_tree
    bsdf = tree.nodes.get("Principled BSDF")
    bsdf.inputs["Metallic"].default_value = {"bronze": .7, "banana": .29}.get(label, 0)
    bsdf.inputs["Roughness"].default_value = {"plaza": .85, "banana": .38}.get(label, .42)
    texture = tree.nodes.new("ShaderNodeTexImage")
    texture.image = bpy.data.images.load(str(path), check_existing=True)
    tint = tree.nodes.new("ShaderNodeMixRGB")
    tint.blend_type = "MULTIPLY"
    tint.inputs[0].default_value = 1
    tint.inputs[2].default_value = [v**2.2 for v in factor] + [1]
    tree.links.new(texture.outputs[0], tint.inputs[1])
    tree.links.new(tint.outputs[0], bsdf.inputs["Base Color"])
    texture.location = (-640, 200)
    tint.location = (-300, 200)
    return mat


def import_model():
    materials = {}
    for line in (ITEM / "banana.mtl").read_text().splitlines():
        if line.startswith("$SUBMATERIAL "):
            key = line.split()[1]
        if line.startswith("$TEXTURE_MTL 0 "):
            tex = ITEM / line.split()[2]
        if line.startswith("$DIFFUSECOLOR "):
            materials[key] = material(key, tex, map(float, line.split()[1:4]))

    data = (ITEM / ("banana_lod.nmf" if DISTANT else "banana.nmf")).read_bytes()
    magic, nm, nn, size = unpack_from("<8sIII", data)
    assert magic == b"fromObj\0" and size == len(data)
    names = [data[i:i+64].split(b"\0")[0].decode() for i in range(20, 20+64*nm, 64)]
    offset = 20+64*nm
    for _ in range(nn):
        length, name = unpack_from("<I64s", data, offset+4)
        name = name.rstrip(b"\0").decode()
        nv, ni = unpack_from("<2I", data, offset+236)
        assert nv == ni and ni % 3 == 0 and length == 272+58*nv+40*(ni//3)
        pos = offset+260+2*ni
        vertices = [(x, -z, y) for x, y, z in iter_unpack("<3f", data[pos:pos+12*nv])]
        normals = [(x, -z, y) for x, y, z in iter_unpack("<3f", data[pos+12*nv:pos+24*nv])]
        uvs = [(u, 1-v) for u, v in iter_unpack("<2f", data[pos+48*nv:pos+56*nv])]
        faces = list(iter_unpack("<3H", data[offset+260:pos]))
        slot, = unpack_from("<I", data, offset+length-4)
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(vertices, [], faces)
        mesh.update()
        mesh.shade_smooth()
        mesh.normals_split_custom_set_from_vertices(normals)
        uv = mesh.uv_layers.new()
        for loop in mesh.loops:
            uv.data[loop.index].uv = uvs[loop.vertex_index]
        mesh.materials.append(materials[names[slot]])
        obj = bpy.data.objects.new(name, mesh)
        bpy.context.collection.objects.link(obj)
        offset += length
    assert offset == size


def aim(obj, point):
    obj.rotation_euler = (Vector(point) - obj.location).to_track_quat("-Z", "Y").to_euler()


bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = "CYCLES"
scene.cycles.samples = 32 if ICON else 12
scene.cycles.max_bounces = 3
scene.cycles.use_denoising = True
scene.view_settings.view_transform = "Khronos PBR Neutral"
scene.world = bpy.data.worlds.new("Sky")
sky = scene.world.node_tree.nodes["Background"]
sky.inputs[0].default_value = (.58, .71, .90, 1)
sky.inputs[1].default_value = 1.15 if SHADOW else .9
import_model()

if not ICON:
    bpy.ops.mesh.primitive_plane_add(size=500)
    surface = bpy.data.materials.new("Grass")
    tree = surface.node_tree
    noise = tree.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 75
    noise.inputs["Detail"].default_value = 8
    noise.inputs["Roughness"].default_value = .78
    ramp = tree.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].color = (.028, .044, .014, 1)
    ramp.color_ramp.elements[1].color = (.246, .27, .13, 1)
    tree.links.new(noise.outputs["Fac"], ramp.inputs["Fac"])
    tree.links.new(ramp.outputs[0], tree.nodes["Principled BSDF"].inputs["Base Color"])
    bpy.context.object.data.materials.append(surface)

bpy.ops.object.light_add(type="SUN", location=(-9, -11, 16))
sun = bpy.context.object
sun.data.energy = 0 if SHADOW else 4.2
sun.data.angle = radians(5)
sun.data.color = (1, .906, .755)
aim(sun, (0, 0, 0))
bpy.ops.object.light_add(type="AREA", location=(9, 5, 17))
rim = bpy.context.object
rim.data.energy = 0 if SHADOW else 3200
rim.data.size = 9
aim(rim, (0, 0, 9))

bpy.ops.object.camera_add()
cam = scene.camera = bpy.context.object
cam.data.type = "ORTHO"
centre = Vector((0, 0, 9.15))
cam.location = centre + Vector((14, -52, 23))
cam.data.ortho_scale = 25.8
w, h = 860, 1040
stem = "banana-monument"
if ICON:
    centre = Vector((0, 0, 9.65))
    cam.location = centre + Vector((7, -50, 11))
    cam.data.ortho_scale = 22.8
    scene.render.film_transparent = True
    scene.view_settings.exposure = .55
    w = h = 96
elif DETAIL:
    centre = Vector((0, 0, 2.80))
    cam.location = centre + Vector((18, -42, 12))
    cam.data.ortho_scale = 13.5
    w, h = 960, 640
    stem = "pedestal"
elif DISTANT:
    cam.location = centre + Vector((-24, -45, 50))
    cam.data.ortho_scale = 52
    w, h = 640, 480
    stem = "distance"
if SHADOW:
    stem += "-shade"
aim(cam, centre)
scene.render.resolution_x = w
scene.render.resolution_y = h
scene.render.resolution_percentage = 100
scene.render.image_settings.file_format = "PNG"
scene.render.image_settings.color_mode = "RGBA"
scene.render.filepath = str(ITEM / "imagegui.png" if ICON else OUT / (stem + ".png"))
bpy.ops.render.render(write_still=True)
