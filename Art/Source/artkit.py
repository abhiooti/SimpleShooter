"""Shared Blender tools: simple shapes with bevels, a humanoid skeleton, posing, export and preview renders.

Units are centimetres, the same as Unreal. Characters face -Y in Blender, which becomes +Y in Unreal.
"""

import json
import math
from pathlib import Path

import bmesh
import bpy
from mathutils import Matrix, Quaternion, Vector

FPS = 60


# ---------------------------------------------------------------- scene and materials

def new_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = 0.01
    scene.render.fps = FPS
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
    """Collects parts into one mesh. Every vertex remembers which bones move it."""

    def __init__(self, name, materials):
        self.name = name
        self.materials = materials
        self.verts, self.faces, self.face_materials, self.weights = [], [], [], []
        self.slots = []

    def add(self, mesh, material, weights, matrix=None):
        """weights is a bone name, or a function from a vertex position to {bone: weight}."""
        if material not in self.slots:
            self.slots.append(material)
        slot = self.slots.index(material)
        start = len(self.verts)
        for vert in mesh.verts:
            place = matrix @ vert.co if matrix else vert.co.copy()
            self.verts.append(place)
            self.weights.append(weights(place) if callable(weights) else {weights: 1.0} if weights else {})
        mesh.verts.index_update()
        for face in mesh.faces:
            self.faces.append([start + vert.index for vert in face.verts])
            self.face_materials.append(slot)
        mesh.free()

    def box(self, material, size, at=(0, 0, 0), turn=(0, 0, 0), bone=None, bevel=1.0, top=(1, 1), shift=(0, 0), segments=2):
        """top scales the upper face and shift slides it, for tapered armour plates."""
        mesh = bmesh.new()
        bmesh.ops.create_cube(mesh, size=1.0)
        for vert in mesh.verts:
            if vert.co.z > 0:
                vert.co.x = vert.co.x * top[0] + shift[0] / size[0]
                vert.co.y = vert.co.y * top[1] + shift[1] / size[1]
            vert.co = Vector((vert.co.x * size[0], vert.co.y * size[1], vert.co.z * size[2]))
        if bevel:
            bmesh.ops.bevel(mesh, geom=list(mesh.edges), offset=bevel, segments=segments, profile=0.6, affect="EDGES", clamp_overlap=True)
        self.add(mesh, material, bone, placed(at, turn))

    def ball(self, material, size, at=(0, 0, 0), turn=(0, 0, 0), bone=None, segments=20):
        mesh = bmesh.new()
        bmesh.ops.create_uvsphere(mesh, u_segments=segments, v_segments=segments // 2 + 2, radius=0.5)
        self.add(mesh, material, bone, placed(at, turn) @ Matrix.Diagonal((*size, 1.0)))

    def tube(self, material, rings, bone=None, segments=18, square=2.0, caps=True):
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
        self.add(mesh, material, bone)

    def rod(self, material, start, end, radius, bone=None, end_radius=None, segments=16, bevel=0.15):
        """A cylinder between two points, with slightly rounded ends."""
        start, end = Vector(start), Vector(end)
        last = radius if end_radius is None else end_radius
        inset = (end - start).normalized() * min(radius * bevel, (end - start).length / 4)
        self.tube(material, [
            (start, radius * (1 - bevel), radius * (1 - bevel)),
            (start + inset, radius, radius),
            (end - inset, last, last),
            (end, last * (1 - bevel), last * (1 - bevel)),
        ], bone, segments)

    def ring(self, material, radius, thickness, at=(0, 0, 0), turn=(0, 0, 0), bone=None, segments=28, sides=8):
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
        self.add(mesh, material, bone, placed(at, turn))

    def sheet(self, material, points, thickness, bone=None):
        """A bent plate from a grid of points, such as a shoulder guard or a roof."""
        mesh = bmesh.new()
        grid = [[mesh.verts.new(point) for point in row] for row in points]
        for row, below in zip(grid, grid[1:]):
            for column in range(len(row) - 1):
                mesh.faces.new((row[column], row[column + 1], below[column + 1], below[column]))
        bmesh.ops.recalc_face_normals(mesh, faces=mesh.faces)
        bmesh.ops.solidify(mesh, geom=list(mesh.faces), thickness=thickness)
        bmesh.ops.recalc_face_normals(mesh, faces=mesh.faces)
        self.add(mesh, material, bone)

    def mirrored(self, build):
        """Runs build(side, letter) for the character's left (+X) and right (-X)."""
        build(1, "l")
        build(-1, "r")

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
        for index, bones in enumerate(self.weights):
            for bone, weight in bones.items():
                group = thing.vertex_groups.get(bone) or thing.vertex_groups.new(name=bone)
                group.add([index], weight, "REPLACE")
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


# ---------------------------------------------------------------- skeleton

# bone: (parent, head, tail). Rest pose has the arms straight out to the sides.
BONES = {
    "root": (None, (0, 0, 0), (0, 0, 10)),
    "pelvis": ("root", (0, 0, 98), (0, 0, 108)),
    "spine": ("pelvis", (0, 0, 108), (0, 0, 125)),
    "chest": ("spine", (0, 0, 125), (0, 0, 150)),
    "neck": ("chest", (0, 0, 150), (0, 0, 157)),
    "head": ("neck", (0, 0, 157), (0, 0, 178)),
}
for _side, _x in (("l", 1), ("r", -1)):
    BONES |= {
        f"clavicle_{_side}": ("chest", (_x * 3, 0, 145), (_x * 18, 0, 145)),
        f"upperarm_{_side}": (f"clavicle_{_side}", (_x * 18, 0, 145), (_x * 46, 0, 145)),
        f"forearm_{_side}": (f"upperarm_{_side}", (_x * 46, 0, 145), (_x * 72, 0, 145)),
        f"hand_{_side}": (f"forearm_{_side}", (_x * 72, 0, 145), (_x * 84, 0, 145)),
        f"thigh_{_side}": ("pelvis", (_x * 9.5, 0, 95), (_x * 9.5, 0, 52)),
        f"shin_{_side}": (f"thigh_{_side}", (_x * 9.5, 0, 52), (_x * 9.5, 0, 9)),
        f"foot_{_side}": (f"shin_{_side}", (_x * 9.5, 0, 9), (_x * 9.5, -16, 3)),
    }
# The weapon is modelled upright in the right palm: the barrel or blade points along -Y.
BONES["weapon"] = ("hand_r", (-79, 0, 145), (-79, -20, 145))
HEAD_OF = {name: Vector(bone[1]) for name, bone in BONES.items()}
PALM = 7.0  # wrist to the middle of the fist


def make_skeleton(name="Armature"):
    data = bpy.data.armatures.new(name)
    rig = bpy.data.objects.new(name, data)
    bpy.context.collection.objects.link(rig)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    for bone, (parent, head, tail) in BONES.items():
        edit = data.edit_bones.new(bone)
        edit.head, edit.tail = head, tail
        if parent:
            edit.parent = data.edit_bones[parent]
    bpy.ops.object.mode_set(mode="OBJECT")
    for bone in rig.pose.bones:
        bone.rotation_mode = "QUATERNION"
    return rig


def attach(thing, rig):
    thing.parent = rig
    thing.modifiers.new("Armature", "ARMATURE").object = rig


# ---------------------------------------------------------------- posing

def turned(x=0, y=0, z=0):
    """A rotation in degrees. +x leans forward, +z turns towards the character's left."""
    return (Matrix.Rotation(math.radians(z), 3, "Z") @ Matrix.Rotation(math.radians(y), 3, "Y") @ Matrix.Rotation(math.radians(x), 3, "X"))


def frame_of(along, hint):
    along = Vector(along).normalized()
    side = along.cross(Vector(hint)).normalized()
    return Matrix((along, side.cross(along).normalized(), side)).transposed()


class Pose:
    """Where every bone is, worked out from a few targets. Rotations are measured from the rest pose."""

    def __init__(self):
        self.turn = {bone: Matrix.Identity(3) for bone in BONES}
        self.place = {}

    def solve(self, pelvis, hips, spine, chest, head, feet, weapon=None, grips=None, hands=None, elbows=None, knees=None):
        """
        pelvis: position. hips, spine, chest, head: rotations.
        feet: {side: (ankle position, rotation)}
        weapon: (position, rotation), held at grips {side: offset along the weapon}, or
        hands: {side: position} for a hand that is not on the weapon.
        """
        self.turn["pelvis"] = hips
        self.place["root"] = Vector((0, 0, 0))
        self.place["pelvis"] = Vector(pelvis)
        self.turn["spine"], self.turn["chest"] = spine, chest
        self.turn["neck"] = chest.lerp(head, 0.5).to_quaternion().to_matrix()
        self.turn["head"] = head
        for bone in ("spine", "chest", "neck", "head"):
            self._follow(bone)

        for side, sign in (("l", 1), ("r", -1)):
            self._follow(f"thigh_{side}")
            ankle, foot_turn = feet[side]
            knee = Vector((knees or {}).get(side, (sign * 0.25, -1, 0)))
            self._limb(f"thigh_{side}", f"shin_{side}", f"foot_{side}", Vector(ankle), hips @ knee, (0, 0, -1), (0, -1, 0))
            self.turn[f"foot_{side}"] = foot_turn

            self.turn[f"clavicle_{side}"] = chest
            self._follow(f"clavicle_{side}")
            self._follow(f"upperarm_{side}")
            grip = None
            if hands and side in hands:
                grip = Vector(hands[side])
            elif weapon and side in (grips or {}):
                grip = Vector(weapon[0]) + weapon[1] @ Vector(grips[side])
            if grip is None:
                grip = self.place["chest"] + chest @ Vector((sign * 24, -4, -35))
            elbow = chest @ Vector((elbows or {}).get(side, (sign * 0.6, 0.5, -1)))
            wrist = grip.copy()
            for _ in range(4):  # the fist, not the wrist, has to land on the grip
                self._limb(f"upperarm_{side}", f"forearm_{side}", f"hand_{side}", wrist, elbow, (sign, 0, 0), (0, 1, 0))
                forward = self.turn[f"forearm_{side}"] @ Vector((sign, 0, 0))
                wrist = grip - forward * PALM
            self.turn[f"hand_{side}"] = self.turn[f"forearm_{side}"]

        if weapon:
            self.place["weapon"], self.turn["weapon"] = Vector(weapon[0]), weapon[1]
        else:
            self.turn["weapon"] = self.turn["hand_r"]
            self._follow("weapon")
        return self

    def spun(self, degrees, up=0.0):
        """Turns the whole body around and lifts it off the ground."""
        spin = turned(z=degrees)
        for bone in BONES:
            if bone != "root":
                self.turn[bone] = spin @ self.turn[bone]
                self.place[bone] = spin @ self.place[bone] + Vector((0, 0, up))
        return self

    def _follow(self, bone):
        parent = BONES[bone][0]
        self.place[bone] = self.place[parent] + self.turn[parent] @ (HEAD_OF[bone] - HEAD_OF[parent])

    def _limb(self, upper, lower, end, target, pole, rest_along, rest_pole):
        start = self.place[upper]
        first = (HEAD_OF[lower] - HEAD_OF[upper]).length
        second = (HEAD_OF[end] - HEAD_OF[lower]).length
        reach = target - start
        distance = max(min(reach.length, (first + second) * 0.999), abs(first - second) + 1.0)
        along = reach.normalized()
        bend = pole - along * pole.dot(along)
        bend = bend.normalized() if bend.length > 1e-4 else Vector((0, -1, 0))
        near = (first * first - second * second + distance * distance) / (2 * distance)
        out = math.sqrt(max(first * first - near * near, 0.0))
        joint = start + along * near + bend * out
        finish = start + along * distance

        rest = frame_of(rest_along, rest_pole)
        side = along.cross(bend)
        for bone, direction in ((upper, joint - start), (lower, finish - joint)):
            direction = direction.normalized()
            self.turn[bone] = frame_of(direction, side.cross(direction)) @ rest.transposed()
        self.place[lower], self.place[end] = joint, finish

    def apply(self, rig, frame=None):
        rest = {bone.name: bone.matrix_local for bone in rig.data.bones}
        posed = {}
        for bone in BONES:
            matrix = (self.turn[bone] @ rest[bone].to_3x3()).to_4x4()
            matrix.translation = self.place[bone]
            posed[bone] = matrix
        for bone, (parent, _, _) in BONES.items():
            local_rest = rest[parent].inverted() @ rest[bone] if parent else rest[bone]
            local_pose = posed[parent].inverted() @ posed[bone] if parent else posed[bone]
            target = rig.pose.bones[bone]
            place, rotation, _ = (local_rest.inverted() @ local_pose).decompose()
            if rotation.dot(target.rotation_quaternion) < 0:
                rotation.negate()  # the short way round, so nothing spins between frames
            target.location, target.rotation_quaternion = place, rotation
            if frame is not None:
                target.keyframe_insert("location", frame=frame)
                target.keyframe_insert("rotation_quaternion", frame=frame)


def record(rig, name, seconds, pose_at):
    """Samples pose_at(time) on every frame and keeps the result as an action."""
    frames = round(seconds * FPS)
    rig.animation_data_create()
    action = bpy.data.actions.new(name)
    action.use_fake_user = True
    rig.animation_data.action = action
    for bone in rig.pose.bones:
        bone.rotation_quaternion = Quaternion()
    for frame in range(frames + 1):
        pose_at(frame / FPS).apply(rig, frame)
    return action


def smooth(value):
    value = max(0.0, min(1.0, value))
    return value * value * (3 - 2 * value)


def between(keys, time):
    """
    A smooth curve through [(time, value), ...]. Values are numbers or tuples.
    It flows through the keys without stopping at each one, never overshoots, and starts and ends at rest.
    """
    if time <= keys[0][0]:
        return keys[0][1]
    if time >= keys[-1][0]:
        return keys[-1][1]
    if isinstance(keys[0][1], (tuple, list)):
        return tuple(between([(at, value[part]) for at, value in keys], time) for part in range(len(keys[0][1])))

    index = next(index for index in range(len(keys) - 1) if time <= keys[index + 1][0])

    def slope(key):
        if key in (0, len(keys) - 1):
            return 0.0
        before = (keys[key][1] - keys[key - 1][1]) / (keys[key][0] - keys[key - 1][0])
        after = (keys[key + 1][1] - keys[key][1]) / (keys[key + 1][0] - keys[key][0])
        return 0.0 if before * after <= 0 else 2 * before * after / (before + after)

    (t0, a), (t1, b) = keys[index], keys[index + 1]
    span = t1 - t0
    part = (time - t0) / span
    square, cube = part * part, part * part * part
    return ((2 * cube - 3 * square + 1) * a + (cube - 2 * square + part) * span * slope(index)
            + (3 * square - 2 * cube) * b + (cube - square) * span * slope(index + 1))


def stepping_feet(phase, direction, stride, lift=16, width=10, stance=0.38, height=9):
    """Foot targets for a run cycle in place, moving towards direction (x, y)."""
    direction = Vector((*direction, 0)).normalized()
    feet = {}
    for side, sign, offset in (("l", 1, 0.0), ("r", -1, 0.5)):
        part = (phase + offset) % 1.0
        if part < stance:
            along = 0.5 - part / stance
            up = pitch = 0.0
            pitch = 25 * smooth((part / stance - 0.6) / 0.4)
        else:
            swing = (part - stance) / (1 - stance)
            along = -0.5 + smooth(swing)
            up = math.sin(swing * math.pi) * lift
            pitch = between([(0, 25), (0.35, 40), (0.8, -12), (1, 0)], swing)
        forward = -direction.y  # only a forward or backward step rolls over the toes
        place = Vector((sign * width, 0, height + up + max(pitch, 0) * 0.12)) + direction * along * stride
        feet[side] = (place, turned(x=pitch * forward))
    return feet


# ---------------------------------------------------------------- export and preview

def export_fbx(path, things, animated=False):
    Path(path).parent.mkdir(parents=True, exist_ok=True)
    bpy.ops.object.select_all(action="DESELECT")
    for thing in things:
        thing.select_set(True)
    bpy.context.view_layer.objects.active = things[0]
    bpy.ops.export_scene.fbx(
        filepath=str(path),
        use_selection=True,
        object_types={"ARMATURE", "MESH"},
        mesh_smooth_type="FACE",
        add_leaf_bones=False,
        bake_anim=animated,
        bake_anim_use_all_actions=False,
        bake_anim_use_nla_strips=False,
        bake_anim_simplify_factor=0.0,
        use_armature_deform_only=False,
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
