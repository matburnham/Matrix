# PlatformIO pre-build script: FastLED 3.5.0 uses the old 'register' keyword,
# which produces about a thousand warnings that would hide real ones.
Import("env")
env.Append(CXXFLAGS=["-Wno-register"])
