"""Locates and imports the compiled C++ pybind11 module (warehousemind_py)."""

from __future__ import annotations

import importlib
import os
import sys
from pathlib import Path
from types import ModuleType


def project_root() -> Path:
    return Path(__file__).resolve().parents[2]


def default_map_path() -> Path:
    return project_root() / "config" / "warehouse_30x30.map"


def load_warehousemind_module() -> ModuleType:
    """Loads the compiled C++ warehousemind_py extension module."""
    candidate_dirs: list[Path] = []
    if env_dir := os.environ.get("WAREHOUSEMIND_PY_DIR"):
        candidate_dirs.append(Path(env_dir))

    root = project_root()
    candidate_dirs.extend(
        [
            root / "build" / "python",
            root / "build" / "python" / "Release",
            root / "build" / "python" / "Debug",
            root / "build",
        ]
    )

    for directory in candidate_dirs:
        if directory.is_dir():
            str_dir = str(directory)
            if str_dir not in sys.path:
                sys.path.insert(0, str_dir)

    try:
        return importlib.import_module("warehousemind_py")
    except ImportError as exc:
        searched = ", ".join(str(p) for p in candidate_dirs)
        raise RuntimeError(
            "Unable to import compiled C++ extension 'warehousemind_py'. "
            f"Build it with CMake first (searched: {searched})."
        ) from exc
