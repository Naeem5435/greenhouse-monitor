"""Download the parts of ST's STM32CubeF4 package this firmware needs.

ST publishes the package on GitHub with each driver as a git submodule. This
clones only the folders used here (HAL, CMSIS, the F429 Discovery screen
driver and its fonts) into stm32/third_party/STM32CubeF4, keeping ST's own
folder layout because the BSP code includes its fonts by relative path.

usage: python fetch_st_sources.py
       (set ST_SOURCES to download somewhere else, e.g. a short path)
needs: git
"""
import os
import subprocess
import sys

TAG = "v1.28.1"   # STM32CubeF4 release
REPO = "https://github.com/STMicroelectronics/STM32CubeF4.git"
HERE = os.path.dirname(os.path.abspath(__file__))
# set ST_SOURCES to keep them somewhere else (e.g. a short path on Windows)
DEST = os.environ.get("ST_SOURCES") or os.path.join(HERE, "third_party", "STM32CubeF4")

SUBMODULES = [
    "Drivers/CMSIS/Device/ST/STM32F4xx",
    "Drivers/STM32F4xx_HAL_Driver",
    "Drivers/BSP/STM32F429I-Discovery",
    "Drivers/BSP/Components/ili9341",
    "Drivers/BSP/Components/Common",
]
FOLDERS = ["Drivers/CMSIS/Include", "Utilities/Fonts"] + SUBMODULES


def git(*args, cwd=None):
    print("git", " ".join(args), flush=True)
    subprocess.run(["git", "-c", "core.longpaths=true", *args], cwd=cwd, check=True)


def main():
    if os.path.isdir(os.path.join(DEST, ".git")):
        print("already downloaded:", DEST)
        return 0
    os.makedirs(os.path.dirname(DEST), exist_ok=True)
    git("clone", "--depth", "1", "--branch", TAG, "--filter=blob:none",
        "--no-checkout", REPO, DEST)
    git("sparse-checkout", "set", *FOLDERS, cwd=DEST)
    git("checkout", TAG, cwd=DEST)
    git("submodule", "update", "--init", "--depth", "1", *SUBMODULES, cwd=DEST)
    print("done:", DEST)
    return 0


if __name__ == "__main__":
    sys.exit(main())
