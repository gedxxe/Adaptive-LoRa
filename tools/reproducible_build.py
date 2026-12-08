# SPDX-License-Identifier: GPL-3.0-only
"""Pin compiler date and time macros to the commit time for reproducible images.

GCC reads SOURCE_DATE_EPOCH for __DATE__ and __TIME__. The Arduino core and
RadioLib embed those macros, so without a fixed value every clean build has a
different image digest. An existing SOURCE_DATE_EPOCH is kept.
"""
import os
import subprocess
from pathlib import Path


def commit_epoch(root):
    """Return the HEAD commit time in seconds as text, or None outside a Git checkout."""
    try:
        result = subprocess.run(["git", "-C", str(root), "log", "-1", "--format=%ct"],
                                capture_output=True, text=True, check=True, timeout=20)
    except (OSError, subprocess.SubprocessError):
        return None
    value = result.stdout.strip()
    return value if value.isdigit() else None


def apply(build_env, root):
    """Set SOURCE_DATE_EPOCH for the compiler processes. Return the value or None."""
    value = os.environ.get("SOURCE_DATE_EPOCH") or commit_epoch(root)
    if not value:
        print("Reproducible build: no commit time found, the image embeds its build time")
        return None
    build_env["ENV"]["SOURCE_DATE_EPOCH"] = value
    print(f"Reproducible build: SOURCE_DATE_EPOCH={value}")
    return value


try:
    Import("env")  # type: ignore[name-defined]  # noqa: F821  PlatformIO SCons hook.
except NameError:  # Imported by the host tests.
    env = None
if env is not None:  # noqa: F821
    apply(env, Path(env.subst("$PROJECT_DIR")))  # noqa: F821
