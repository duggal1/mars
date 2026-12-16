"""Use the same archive layout on GitHub runners and on a local builder."""
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile
import argparse
import shutil
import subprocess
import tarfile
import tempfile

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument("platform", choices=["macOS", "Linux", "Windows"])
parser.add_argument("binary", type=Path)
args = parser.parse_args()
out = root / "build" / "downloads"
out.mkdir(parents=True, exist_ok=True)
name = "Mars-" + args.platform + ("-arm64" if args.platform == "macOS" else "-x64")
with tempfile.TemporaryDirectory() as tmp:
    stage = Path(tmp)
    for doc in ["LICENSE", "NOTICE.md", "README.md", "docs/licenses/rust.txt"]:
        shutil.copy(root / doc, stage)
    if args.platform == "macOS":
        shutil.copy(root / "docs/licenses/webp.txt", stage)
        subprocess.run(["ditto", args.binary, stage / "Mars.app"], check=True)
        subprocess.run(["ditto", "-c", "-k", "--norsrc", stage, out / (name + ".zip")], check=True)
    else:
        shutil.copy(args.binary, stage / ("mars.exe" if args.platform == "Windows" else "mars"))
        if args.platform == "Windows":
            with ZipFile(out / (name + ".zip"), "w", ZIP_DEFLATED) as archive:
                for file in sorted(stage.iterdir()):
                    archive.write(file, file.name)
        else:
            with tarfile.open(out / (name + ".tar.gz"), "w:gz") as archive:
                for file in sorted(stage.iterdir()):
                    archive.add(file, arcname=file.name)
