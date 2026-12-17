"""Run the installed-style launcher against local and altered projects."""
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
LAB = ROOT / "bin/cvmlab"


def run(*args, reject=False):
    process = subprocess.run([sys.executable, LAB, *args], stdin=subprocess.DEVNULL,
                             stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    if process.returncode != (2 if reject else 0):
        raise SystemExit(process.stderr or "unexpected launcher status")
    return process.stdout


def check(case, folder):
    project = ROOT / "examples/simulation"
    if case == "examples":
        for name in ("emc2101", "ssd1306", "weather", "thermometer", "tmp102"):
            run("check", name)
        assert "-5.0625 C" in run("run")
        assert "27 C" in run("run", "weather")
        assert "23.0000 C" in run("run", "tmp102")
        assert "Frame 5" in run("show")
        assert "#" in run("show", "ssd1306")
        return
    if case in ("address", "model", "schema", "catalog_path"):
        for name in ("examples", "include", "libraries"):
            shutil.copytree(ROOT / name, folder / name)
        path = folder / "libraries/emc2101/device.json"
        data = json.loads(path.read_text())
        key, value = {"address": ("address", 60), "model": ("model", "unknown"),
                      "schema": ("schema", 2), "catalog_path": ("example", "/tmp/file.c")}[case]
        data[key] = value
        path.write_text(json.dumps(data))
        run("list", "--catalog", folder, reject=True)
        return
    for name in ("weather.c", "weather.trace", "weather.json"):
        shutil.copy(project / name, folder)
    path = folder / "weather.json"
    data = json.loads(path.read_text())
    if case == "paths":
        assert "23 C" in run("run", path)
        (folder / "weather.c").write_text("int main( {")
        assert not run("run", path, reject=True)
        return
    if case == "version":
        data["devices"]["ssd1306"] = "2.0"
    elif case == "service":
        data["requires"].append("CVM_GPIO_GET")
    elif case == "pin":
        data["pins"] = [7]
    elif case == "escape":
        data["source"] = "../weather.c"
    elif case == "duplicate":
        path.write_text('{"board":"sim",' + path.read_text()[1:])
        run("check", path, reject=True)
        return
    else:
        raise ValueError(case)
    path.write_text(json.dumps(data))
    run("check", path, reject=True)


with tempfile.TemporaryDirectory(dir=ROOT / "build", prefix="lab with spaces ") as temp:
    check(sys.argv[1], Path(temp))
