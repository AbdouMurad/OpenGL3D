"""Exports the NoirRig armature's actions to assets/anim/<action>.json for the game.

Run inside Blender (Scripting tab -> open this file -> Run Script) with art/noir_rig.blend open.
Every action on the "NoirRig" armature becomes one clip. Edit a pose, run this again, restart the game.

The game's rig rests with every part at identity rotation, parented like the bones here (legs hang from
Body, not Torso). So per frame and per bone we write the rotation relative to its parent, measured from
rest in armature space, converted from Blender's z-up axes to the game's y-up axes:
    game (x, y, z) = blender (x, z, -y)
Body also gets an offset (how far the whole figure moves from rest) and its own rotation.
"""
import bpy
import json
import os
from mathutils import Quaternion

RIG_NAME = "NoirRig"
# same order as noir::Part in src/noir/Models.h
PARTS = ["Torso", "Head", "Hat", "UpperArmL", "LowerArmL", "UpperArmR", "LowerArmR",
         "ThighL", "ShinL", "ThighR", "ShinR", "Gun"]


def game_quat(q):
    # rotation about blender axis (x, y, z) == rotation about game axis (x, z, -y)
    return [round(q.w, 5), round(q.x, 5), round(q.z, 5), round(-q.y, 5)]


def game_vec(v):
    return [round(v.x, 5), round(v.z, 5), round(-v.y, 5)]


def output_dir():
    blend_dir = os.path.dirname(bpy.data.filepath) if bpy.data.filepath else ""
    root = os.path.dirname(blend_dir) if blend_dir.endswith("art") else os.environ.get("NOIR_REPO", "")
    return os.path.join(root, "assets", "anim")


def export(directory=None):
    rig = bpy.data.objects[RIG_NAME]
    scene = bpy.context.scene
    directory = directory or output_dir()
    os.makedirs(directory, exist_ok=True)
    previous = rig.animation_data.action
    written = []
    for action in bpy.data.actions:
        rig.animation_data.action = action
        if hasattr(rig.animation_data, "action_slot") and getattr(action, "slots", None):
            rig.animation_data.action_slot = action.slots[0]
        start, end = int(action.frame_range[0]), int(action.frame_range[1])
        frames = []
        for f in range(start, end + 1):
            scene.frame_set(f)
            delta = {}  # armature space rotation from rest, per bone
            for pb in rig.pose.bones:
                rest = rig.data.bones[pb.name].matrix_local.to_quaternion()
                delta[pb.name] = pb.matrix.to_quaternion() @ rest.inverted()

            def local(name):
                bone = rig.data.bones[name]
                parent = delta[bone.parent.name] if bone.parent else Quaternion()
                return parent.inverted() @ delta[name]

            body = rig.pose.bones["Body"]
            offset = body.matrix.translation - rig.data.bones["Body"].matrix_local.translation
            frames.append({
                "body": game_quat(local("Body")),
                "offset": game_vec(offset),
                "rotations": [game_quat(local(p)) for p in PARTS],
            })
        clip = {
            "name": action.name,
            "fps": scene.render.fps,
            "loop": bool(action.get("loop", 0)),
            "parts": PARTS,
            "frames": frames,
        }
        path = os.path.join(directory, action.name + ".json")
        with open(path, "w") as file:
            json.dump(clip, file)
        written.append((action.name, len(frames)))
    rig.animation_data.action = previous
    print("exported", written, "to", directory)
    return written


if __name__ == "__main__":
    export()
