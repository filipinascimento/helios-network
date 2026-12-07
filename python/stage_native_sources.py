"""Include the native core in the Python sdist produced from the python/ subproject."""
import os
import shutil
import subprocess
from pathlib import Path


def main():
    repository = Path(os.environ["MESON_PROJECT_SOURCE_ROOT"]).parent
    archive = Path(os.environ["MESON_PROJECT_DIST_ROOT"])
    files = subprocess.check_output(
        ["git", "ls-files", "-z", "--", "src/native", "LICENSE"], cwd=repository
    )
    for name in files.split(b"\0"):
        if name:
            relative = Path(os.fsdecode(name))
            destination = archive / relative
            destination.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(repository / relative, destination)

    build_file = archive / "meson.build"
    contents = build_file.read_text(encoding="utf-8")
    checkout_path = "native_root = '../src/native'"
    if contents.count(checkout_path) != 1:
        raise ValueError("Expected one native_root declaration in the Python Meson project")
    build_file.write_text(contents.replace(checkout_path, "native_root = 'src/native'"), encoding="utf-8")


if __name__ == "__main__":
    main()
