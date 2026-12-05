# PlatformIO pre-build script: records the git commit in version.h. A header,
# rather than a compiler flag, means a new commit only rebuilds the sketch and
# not every library.
import os
import subprocess
Import("env")

try:
    version = subprocess.check_output(
        ["git", "describe", "--always", "--dirty", "--abbrev=7", "--exclude=*"],
        cwd=env["PROJECT_DIR"], text=True).strip()
except (OSError, subprocess.CalledProcessError):
    version = "unknown"

header = os.path.join(env["PROJECT_DIR"], "version.h")
content = '#pragma once\n#ifndef GIT_VERSION\n#define GIT_VERSION "%s"\n#endif\n' % version
try:
    with open(header) as f:
        unchanged = f.read() == content
except OSError:
    unchanged = False
if not unchanged:
    with open(header, "w") as f:
        f.write(content)
