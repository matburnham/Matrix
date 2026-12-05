# PlatformIO pre-build script: records the git commit in the firmware
import subprocess
Import("env")

try:
    version = subprocess.check_output(
        ["git", "describe", "--always", "--dirty", "--abbrev=7", "--exclude=*"],
        cwd=env["PROJECT_DIR"], text=True).strip()
except (OSError, subprocess.CalledProcessError):
    version = "unknown"

env.Append(CPPDEFINES=[("GIT_VERSION", env.StringifyMacro(version))])
