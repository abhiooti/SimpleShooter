"""Shared Blender tools: simple shapes with bevels, export and preview renders.

Units are centimetres, the same as Unreal. Characters face -Y in Blender, which becomes +Y in Unreal.
"""

import json
import math
from pathlib import Path

import bmesh
import bpy
from mathutils import Matrix, Vector

# ---------------------------------------------------------------- scene and materials

def new_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = 0.01
    return scene


class Materials:
    """Materials come from materials.json, which the Unreal import script reads as well."""

    def __init__(self, path):
        self.table = json.loads(Path(path).read_text())
        self.made = {}

    def get(self, name):
        if name in self.made:
            return self.made[name]
        spec = self.table[name]
        material = bpy.data.materials.new(name)
        material.use_nodes = True
        nodes, links = material.node_tree.nodes, material.node_tree.links
        shader = next(node for node in nodes if node.type == "BSDF_PRINCIPLED")
        colour = (*spec["color"], 1.0)
        shader.inputs["Base Color"].default_value = colour
        shader.inputs["Metallic"].default_value = spec.get("metallic", 0.0)
        shader.inputs["Roughness"].default_value = spec.get("roughness", 0.6)
        glow = spec.get("glow", 0.0)
        if glow:
            shader.inputs["Emission Color"].default_value = colour
            shader.inputs["Emission Strength"].default_value = glow
        else:
            # A little uneven colour, like M_Surface does in Unreal.
            noise = nodes.new("ShaderNodeTexNoise")
            noise.inputs["Scale"].default_value = 0.035
            noise.inputs["Detail"].default_value = 5.0
            place = nodes.new("ShaderNodeNewGeometry")
            ramp = nodes.new("ShaderNodeMapRange")
            ramp.inputs["From Min"].default_value, ramp.inputs["From Max"].default_value = 0.3, 0.7
            wear = spec.get("wear", 0.25)
            ramp.inputs["To Min"].default_value, ramp.inputs["To Max"].default_value = 1.0 - wear, 1.0 + wear
            scale = nodes.new("ShaderNodeVectorMath")
            scale.operation = "SCALE"
            scale.inputs[0].default_value = colour[:3]
            links.new(place.outputs["Position"], noise.inputs["Vector"])
            links.new(noise.outputs[0], ramp.inputs["Value"])
            links.new(ramp.outputs["Result"], scale.inputs["Scale"])
            links.new(scale.outputs["Vector"], shader.inputs["Base Color"])
        self.made[name] = material
        return material


# ---------------------------------------------------------------- shapes

class Shape:
    """Collects parts into one mesh."""

    def __init__(self, name, materials):
        self.name = name
        self.materials = materials
        self.verts, self.faces, self.face_materials = [], [], []
        self.slots = []

    def add(self, mesh, material, matrix=None):
        if material not in self.slots:
            self.slots.append(material)
        slot = self.slots.index(material)
        start = len(self.verts)
        for vert in mesh.verts:
            self.verts.append(matrix @ vert.co if matrix else vert.co.copy())
        mesh.verts.index_update()
        for face in mesh.faces:
            self.faces.append([start + vert.index for vert in face.verts])
            self.face_materials.append(slot)
        mesh.free()

    def box(self, material, size, at=(0, 0, 0), turn=(0, 0, 0), bevel=1.0, top=(1, 1), shift=(0, 0), segments=2):
        """top scales the upper face and shift slides it, for tapered plates."""
        mesh = bmesh.new()
        bmesh.ops.create_cube(mesh, size=1.0)
        for vert in mesh.verts:
            if vert.co.z > 0:
                vert.co.x = vert.co.x * top[0] + shift[0] / size[0]
                vert.co.y = vert.co.y * top[1] + shift[1] / size[1]
            vert.co = Vector((vert.co.x * size[0], vert.co.y * size[1], vert.co.z * size[2]))
        if bevel:
            bmesh.ops.bevel(mesh, geom=list(mesh.edges), offset=bevel, segments=segments, profile=0.6, affect="EDGES", clamp_overlap=True)
        self.add(mesh, material, placed(at, turn))

    def ball(self, material, size, at=(0, 0, 0), turn=(0, 0, 0), segments=20):
        mesh = bmesh.new()
        bmesh.ops.create_uvsphere(mesh, u_segments=segments, v_segments=segments // 2 + 2, radius=0.5)
        self.add(mesh, material, placed(at, turn) @ Matrix.Diagonal((*size, 1.0)))

    def tube(self, material, rings, segments=18, square=2.0, caps=True):
        """Skins a tube over rings of (centre, half width, half depth). square > 2 makes it boxier."""
        mesh = bmesh.new()
        centres = [Vector(ring[0]) for ring in rings]
        loops = []
        for index, (centre, wide, deep) in enumerate(rings):
            along = centres[min(index + 1, len(rings) - 1)] - centres[max(index - 1, 0)]
            along.normalize()
            side = Vector((1, 0, 0)) if abs(along.x) < 0.8 else Vector((0, 0, 1))
            front = along.cross(side).normalized()
            side = front.cross(along).normalized()
            loop = []
            for step in range(segments):
                angle = 2 * math.pi * step / segments
                cos, sin = math.cos(angle), math.sin(angle)
                x = math.copysign(abs(cos) ** (2 / square), cos) * wide
                y = math.copysign(abs(sin) ** (2 / square), sin) * deep
                loop.append(mesh.verts.new(centres[index] + side * x + front * y))
            loops.append(loop)
        for lower, upper in zip(loops, loops[1:]):
            for step in range(segments):
                after = (step + 1) % segments
                mesh.faces.new((lower[step], lower[after], upper[after], upper[step]))
        if caps:
            mesh.faces.new(list(reversed(loops[0])))
            mesh.faces.new(loops[-1])
        bmesh.ops.recalc_face_normals(mesh, faces=mesh.faces)
        self.add(mesh, material)

    def rod(self, material, start, end, radius, end_radius=None, segments=16, bevel=0.15):
        """A cylinder between two points, with slightly rounded ends."""
        start, end = Vector(start), Vector(end)
        last = radius if end_radius is None else end_radius
        inset = (end - start).normalized() * min(radius * bevel, (end - start).length / 4)
        self.tube(material, [
            (start, radius * (1 - bevel), radius * (1 - bevel)),
            (start + inset, radius, radius),
            (end - inset, last, last),
            (end, last * (1 - bevel), last * (1 - bevel)),
        ], segments)

    def ring(self, material, radius, thickness, at=(0, 0, 0), turn=(0, 0, 0), segments=28, sides=8):
        mesh = bmesh.new()
        loops = []
        for step in range(segments):
            angle = 2 * math.pi * step / segments
            loop = []
            for side in range(sides):
                around = 2 * math.pi * side / sides
                out = radius + math.cos(around) * thickness
                loop.append(mesh.verts.new((math.cos(angle) * out, math.sin(angle) * out, math.sin(around) * thickness)))
            loops.append(loop)
        for step in range(segments):
            here, after = loops[step], loops[(step + 1) % segments]
            for side in range(sides):
                mesh.faces.new((here[side], after[side], after[(side + 1) % sides], here[(side + 1) % sides]))
        self.add(mesh, material, placed(at, turn))

    def sheet(self, material, points, thickness):
        """A bent plate from a grid of points."""
        mesh = bmesh.new()
        grid = [[mesh.verts.new(point) for point in row] for row in points]
        for row, below in zip(grid, grid[1:]):
            for column in range(len(row) - 1):
                mesh.faces.new((row[column], row[column + 1], below[column + 1], below[column]))
        bmesh.ops.recalc_face_normals(mesh, faces=mesh.faces)
        bmesh.ops.solidify(mesh, geom=list(mesh.faces), thickness=thickness)
        bmesh.ops.recalc_face_normals(mesh, faces=mesh.faces)
        self.add(mesh, material)

    def finish(self, smooth_angle=38):
        mesh = bpy.data.meshes.new(self.name)
        mesh.from_pydata([tuple(vert) for vert in self.verts], [], self.faces)
        for slot in self.slots:
            mesh.materials.append(self.materials.get(slot))
        mesh.polygons.foreach_set("material_index", self.face_materials)
        mesh.update()
        mesh.validate()

        fix = bmesh.new()
        fix.from_mesh(mesh)
        bmesh.ops.triangulate(fix, faces=[face for face in fix.faces if len(face.verts) > 4])
        bmesh.ops.recalc_face_normals(fix, faces=fix.faces)
        fix.to_mesh(mesh)
        fix.free()

        mesh.shade_smooth()
        mesh.set_sharp_from_angle(angle=math.radians(smooth_angle))
        self._box_uvs(mesh)

        thing = bpy.data.objects.new(self.name, mesh)
        bpy.context.collection.objects.link(thing)
        return thing

    @staticmethod
    def _box_uvs(mesh):
        """One metre of surface is one UV tile, projected along the axis each face points at."""
        layer = mesh.uv_layers.new(name="UVMap")
        for face in mesh.polygons:
            normal = [abs(value) for value in face.normal]
            skip = normal.index(max(normal))
            axes = [axis for axis in range(3) if axis != skip]
            for loop in face.loop_indices:
                place = mesh.vertices[mesh.loops[loop].vertex_index].co
                layer.data[loop].uv = (place[axes[0]] / 100, place[axes[1]] / 100)


def placed(at, turn=(0, 0, 0)):
    x, y, z = (math.radians(value) for value in turn)
    return Matrix.Translation(at) @ Matrix.Rotation(z, 4, "Z") @ Matrix.Rotation(y, 4, "Y") @ Matrix.Rotation(x, 4, "X")


# ---------------------------------------------------------------- export and preview

def export_fbx(path, things):
    Path(path).parent.mkdir(parents=True, exist_ok=True)
    bpy.ops.object.select_all(action="DESELECT")
    for thing in things:
        thing.select_set(True)
    bpy.context.view_layer.objects.active = things[0]
    bpy.ops.export_scene.fbx(
        filepath=str(path),
        use_selection=True,
        object_types={"MESH"},
        mesh_smooth_type="FACE",
        bake_anim=False,
        path_mode="STRIP",
    )


def aim(thing, target):
    thing.rotation_euler = (Vector(target) - thing.location).to_track_quat("-Z", "Y").to_euler()


def add_light(kind, at, power, colour=(1, 1, 1), size=200, target=(0, 0, 100)):
    data = bpy.data.lights.new("light", kind)
    data.energy, data.color = power, colour
    if kind == "AREA":
        data.size = size
    elif kind == "SUN":
        data.angle = 0.05
    else:
        data.shadow_soft_size = size
    light = bpy.data.objects.new("light", data)
    light.location = at
    bpy.context.collection.objects.link(light)
    aim(light, target)
    return light


def set_sky(colour, strength=1.0):
    world = bpy.data.worlds.new("sky")
    world.use_nodes = True
    background = next(node for node in world.node_tree.nodes if node.type == "BACKGROUND")
    background.inputs[0].default_value = (*colour, 1)
    background.inputs[1].default_value = strength
    bpy.context.scene.world = world


def render(path, camera_at, look_at, size=(960, 960), lens=50, samples=32):
    scene = bpy.context.scene
    camera = bpy.data.objects.new("camera", bpy.data.cameras.new("camera"))
    camera.data.lens, camera.data.clip_end = lens, 100000
    camera.location = camera_at
    bpy.context.collection.objects.link(camera)
    aim(camera, look_at)
    scene.camera = camera
    scene.render.engine = "CYCLES"
    scene.cycles.samples = samples
    scene.cycles.use_denoising = True
    scene.cycles.max_bounces = 4
    scene.view_settings.view_transform = "AgX"
    scene.render.resolution_x, scene.render.resolution_y = size
    scene.render.filepath = str(path)
    bpy.ops.render.render(write_still=True)
    bpy.data.objects.remove(camera)
