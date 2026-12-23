"""Check the scene and both applications without a GPU or third-party modules."""
import json
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ENGINE = ROOT / "opengltest"
EDITOR = ROOT / "jelt_test"


def model_nodes(app):
    model = app / "free_abandoned_apartment.glb"
    with model.open("rb") as f:
        magic, version, length, size, kind = struct.unpack("<4sIII4s", f.read(20))
        if (magic, version, length, kind) != (b"glTF", 2, model.stat().st_size, b"JSON"):
            raise ValueError(f"Invalid GLB header in {model}")
        data = json.loads(f.read(size))
    return {node.get("name") for node in data["nodes"]}


def load(name, section):
    return json.loads((ENGINE / name).read_text(encoding="utf-8-sig"))[section]


def check():
    for app in (ENGINE, EDITOR):
        names = model_nodes(app)
        shaders = "cross.vs cross.gs cross.fs load_cube.vs load_cube.fs outline.vs outlne.fs skybox.vs skybox.fs"
        if app == ENGINE:
            shaders += " text.vs text.fs"
        for name in shaders.split():
            if not (app / "glsl" / name).read_text(encoding="utf-8-sig").strip():
                raise ValueError(f"Empty shader {name}")
        for face in "right left up bottom front behind".split():
            with (app / "skybox" / (face + ".png")).open("rb") as f:
                if f.read(8) != b"\x89PNG\r\n\x1a\n":
                    raise ValueError(f"Invalid skybox face {face}")
        if app == EDITOR:
            doors = {line.split()[0] for line in (EDITOR / "door.txt").read_text().splitlines()[1:] if line.strip()}
            missing = doors - names
        else:
            if not (ENGINE / "resources/fonts/Lato-Italic.ttf").stat().st_size:
                raise ValueError("Empty font file")
            interactions = load("scene.json", "interacts")
            doors = load("doors.json", "doors")
            lights = load("lights.json", "lights")
            missing = (set(interactions) | set(doors) | set(lights)) - names
            for name, config in interactions.items():
                if config["tag"] == "door" and name not in doors:
                    raise ValueError(f"Missing door settings for {name}")
        if missing:
            raise ValueError(f"{app.name}: unknown model nodes {sorted(missing)}")
        print(f"{app.name}: assets OK")


if __name__ == "__main__":
    check()
