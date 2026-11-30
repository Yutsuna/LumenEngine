from __future__ import annotations

import os
from dataclasses import dataclass
from pathlib import Path
from typing import ClassVar

__all__ = ["Workspace"]


@dataclass(frozen=True)
class Workspace:
    """The repository checkout every script operates on, and the path conventions around it."""

    root: Path

    ENVIRONMENT: ClassVar[tuple[str, ...]] = ("LUMEN_REPO_ROOT", "GITHUB_REPOSITORY_SOURCE", "GITHUB_WORKSPACE")

    @classmethod
    def locate( cls, explicit: Path | None = None ) -> Workspace:
        if explicit is not None:
            return cls(explicit.resolve())
        for variable in cls.ENVIRONMENT:
            value = os.environ.get(variable)
            if value:
                return cls(Path(value).resolve())
        path = Path(__file__).resolve()
        for parent in path.parents:
            if (parent / "meson.build").is_file() and (parent / "Source").is_dir():
                return cls(parent)
        return cls(path.parents[3])

    def absolute( self, path: str | Path, base: Path | None = None ) -> Path:
        return Path(os.path.abspath((base or self.root) / path))

    def relative( self, path: str | Path ) -> str:
        try:
            return os.path.relpath(path, self.root).replace(os.sep, "/")
        except ValueError:
            return os.fspath(path)

    @staticmethod
    def normalize( path: str | Path ) -> str:
        return os.path.normcase(os.path.normpath(os.fspath(path)))
