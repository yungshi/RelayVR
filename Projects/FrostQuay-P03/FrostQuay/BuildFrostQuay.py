"""Frost Quay P03 blockout for the adjacent isolated UE 5.7 project only.
Outside Unreal, --check performs a read-only layout validation.
"""
from pathlib import Path
import hashlib
import json
import math
import re
import sys

HERE = Path(__file__).resolve().parent
INPUT = HERE / "Warehouse.json"
PROJECT = HERE
DEST = "/Game/Quay/P03"
MAP = DEST + "/L_FrostQuay_P03"
QA = PROJECT / "Saved/FrostQuay/P03.json"
def require(condition, message):
    if not condition:
        raise RuntimeError(str(message))


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def package_path(package, suffix):
    require(package.startswith("/Game/") and ".." not in package, package)
    return PROJECT / "Content" / (package[6:] + suffix)


def scalar(obj, key):
    v = obj[key]
    require(type(v) in (int, float) and math.isfinite(v) and abs(v) <= 100, key)
    return float(v)


def colour(raw):
    if type(raw) is int:
        require(0 <= raw <= 0xffffff, "invalid RGB")
        return f"{raw:06X}"
    require(isinstance(raw, str), "invalid RGB")
    value = raw.strip().lower().removeprefix("#").removeprefix("0x")
    require(re.fullmatch("[0-9a-f]{6}", value), "use 6-digit sRGB")
    return value.upper()


def channel(byte):
    v = byte / 255.
    return v / 12.92 if v <= .04045 else ((v + .055) / 1.055) ** 2.4


def label(value):
    s = str(value)
    require(bool(s.strip()) and len(s) <= 120 and not any(ord(v) < 32 for v in s), "invalid label")
    return s.replace("/", "-").replace("\\", "-")


def plan(path):
    raw = path.read_bytes()
    spec = json.loads(raw.decode("utf-8-sig"))
    parts, stops = spec["objects"], spec["stations"]
    require(type(parts) is list and 0 < len(parts) <= 4096, "empty/oversized plan")
    require(type(stops) is list and 0 < len(stops) <= 50, "stations")
    boxes, stations, names = [], [], set()
    for p in parts:
        x, y, z, w, h, d = [scalar(p, key) for key in "xyzwhd"]
        require(min(w, h, d) > 0, "non-positive size")
        require(type(p["solid"]) is bool, "solid must be boolean")
        name = label(p["id"])
        require(name not in names, "duplicate box id " + name)
        names.add(name)
        boxes.append(dict(id=name, kind=label(p["kind"]), rgb=colour(p["hex"]),
                          cm=[x*100, -z*100, y*100], scale=[w, d, h], solid=p["solid"]))
    for s in stops:
        x, y, z = [scalar(s, key) for key in "xyz"]
        require(abs(x) <= 22 and -25 <= z <= 28 and 0 <= y <= 3, "station outside pier")
        stations.append(dict(id=label(s["id"]), cm=[x*100, -z*100, y*100]))
    require(len(set(s["id"] for s in stations)) == len(stations), "duplicate station id")
    palette = sorted(set(b["rgb"] for b in boxes))
    require(len(palette) <= 128, "reduce blockout colour count")
    info = dict(input_sha256=hashlib.sha256(raw).hexdigest(), builder_sha256=digest(Path(__file__)),
                boxes=len(boxes), solid=sum(b["solid"] for b in boxes), stations=stations,
                material_colours=palette, target=MAP, units="UE cm (x,-z,y) * 100",
                visual_test=False, device_test=False)
    return boxes, info


def build():
    import unreal as u
    boxes, info = plan(INPUT)
    require(Path(u.Paths.project_dir()).resolve() == PROJECT.resolve(), "FrostQuay only")
    require(Path(u.Paths.get_project_file_path()).resolve() == (PROJECT/"FrostQuay.uproject").resolve(),
            "unexpected .uproject")
    require(u.SystemLibrary.get_engine_version().startswith("5.7."), "UE 5.7 only")
    ed = u.get_editor_subsystem(u.UnrealEditorSubsystem)
    levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
    actors = u.get_editor_subsystem(u.EditorActorSubsystem)
    lib, fs = u.EditorAssetLibrary, u.EditorLoadingAndSavingUtils
    def clean():
        require(not levels.is_in_play_in_editor(), "stop PIE first")
        require(not fs.get_dirty_content_packages() and not fs.get_dirty_map_packages(), "unsaved packages")
    clean()
    old = ed.get_editor_world().get_path_name().split(".")[0]
    # A new content-only project can open on an untitled level.
    source = package_path(old, ".umap") if old.startswith("/Game/") else None
    if source:
        require(source.is_file(), "save or close the current map first")
    info.update(previous_map=old, previous_sha256=digest(source) if source else None, editor=u.SystemLibrary.get_engine_version())
    require(not QA.exists(), "this version already has a receipt")
    target = package_path(MAP, ".umap")
    require(not target.parent.exists() and not lib.does_directory_exist(DEST), "fresh destination required")
    require(not lib.does_asset_exist(MAP), "map already exists")
    cube = lib.load_asset("/Engine/BasicShapes/Cube")
    parent = lib.load_asset("/Engine/BasicShapes/BasicShapeMaterial")
    require(cube and parent, "missing engine shapes")
    mat = u.MaterialEditingLibrary
    params = {str(n).lower(): n for n in mat.get_vector_parameter_names(parent)}
    require("color" in params, "BasicShapeMaterial Color parameter required")
    clean()
    world = fs.new_blank_map(False)
    require(world and world == ed.get_editor_world(), "blank level did not open")
    require(not source or world.get_path_name().split(".")[0] != old, "original world still active")
    require(lib.make_directory(DEST), "new destination unavailable")
    assets = u.AssetToolsHelpers.get_asset_tools()
    materials, hashes = {}, {}
    for code in info["material_colours"]:
        name = "MI_Frost03_" + code
        pkg = DEST + "/" + name
        out = package_path(pkg, ".uasset")
        require(not out.exists() and not lib.does_asset_exist(pkg), pkg)
        mi = assets.create_asset(name, DEST, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew())
        require(mi and mi.get_path_name().split(".")[0] == pkg, pkg)
        mat.set_material_instance_parent(mi, parent)
        rgb = [channel(v) for v in bytes.fromhex(code)]
        require(mat.set_material_instance_vector_parameter_value(mi, params["color"], u.LinearColor(*rgb, 1.)), code)
        mat.update_material_instance(mi)
        require(lib.save_loaded_asset(mi, False), pkg)
        hashes[pkg] = digest(out)
        materials[code] = mi
    def spawn(cls, cm, name, rotation=None):
        v = u.Vector(*cm)
        actor = actors.spawn_actor_from_class(cls, v, rotation or u.Rotator())
        require(actor, name)
        actor.set_actor_label(name)
        require((actor.get_actor_location()-v).length() < .05, "spawn moved " + name)
        return actor
    for b in boxes:
        actor = spawn(u.StaticMeshActor, b["cm"], b["kind"] + " · " + b["id"])
        comp = actor.get_editor_property("static_mesh_component")
        require(comp.set_static_mesh(cube) or comp.get_editor_property("static_mesh") == cube, "cube assignment failed")
        comp.set_material(0, materials[b["rgb"]])
        actor.set_actor_enable_collision(b["solid"])
        scale = u.Vector(*b["scale"])
        actor.set_actor_scale3d(scale)
        require((actor.get_actor_scale3d()-scale).length() < .001, b["id"])
        require(comp.get_material(0) == materials[b["rgb"]], b["id"])
    for point in info["stations"]:
        spawn(u.TargetPoint, point["cm"], "검토 위치 · " + point["id"])
    spawn(u.PlayerStart, [312., -2639., 101.], "남쪽 출발", u.Rotator(yaw=90.))
    spawn(u.TargetPoint, [0., 2305., 0.], "북쪽 출발", u.Rotator(yaw=-90.))
    key = spawn(u.DirectionalLight, [0, 0, 820], "창고 주광", u.Rotator(pitch=-52., yaw=-38.))
    light = key.get_component_by_class(u.DirectionalLightComponent)
    light.set_mobility(u.ComponentMobility.MOVABLE)
    light.set_intensity(3.)
    sky = spawn(u.SkyLight, [0, 0, 790], "창고 환경광")
    light = sky.get_component_by_class(u.SkyLightComponent)
    light.set_mobility(u.ComponentMobility.MOVABLE)
    light.set_intensity(1.)
    actors.set_selected_level_actors([])
    eye, aim = u.Vector(-1900, -5400, 3680), u.Vector(0, -150, 175)
    ed.set_level_viewport_camera_info(eye, u.MathLibrary.find_look_at_rotation(eye, aim))
    require(not target.exists() and not lib.does_asset_exist(MAP), "refusing to replace a map")
    require(world == ed.get_editor_world() and fs.save_map(world, MAP), "map save failed")
    hashes[MAP] = digest(target)
    require(not source or digest(source) == info["previous_sha256"], "previous level changed unexpectedly")
    require(digest(INPUT) == info["input_sha256"], "input changed")
    info.update(status="blockout_saved", previous_map_unchanged=True if source else None, package_sha256=hashes)
    QA.parent.mkdir(parents=True, exist_ok=True)
    with QA.open("x", encoding="utf-8") as stream:
        json.dump(info, stream, indent=2, ensure_ascii=False)
    u.log("Frost Quay P03 saved. " + str(QA))

if __name__ == "__main__" and "--check" in sys.argv:
    import argparse
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", type=Path, nargs="?", const=INPUT, required=True)
    layout = parser.parse_args().check
    print(json.dumps(dict(status="layout_checked_only", **plan(layout)[1]), indent=2))
