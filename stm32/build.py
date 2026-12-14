"""Build the STM32F429I-DISC1 firmware with the Arm GNU toolchain.

usage:  python build.py            build build/greenhouse.bin
        python build.py clean

needs:  arm-none-eabi-gcc on PATH (or set ARM_GCC to its bin folder)
        ST's sources in third_party/ (run fetch_st_sources.py once),
        or wherever ST_SOURCES points

To flash: plug the board in with the mini-USB cable, it shows up as a drive
called DIS_F429ZI; copy build/greenhouse.bin onto it.
"""
import glob
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ST = os.environ.get("ST_SOURCES") or os.path.join(HERE, "third_party", "STM32CubeF4")
BUILD = os.path.join(HERE, "build")
NAME = "greenhouse"

HAL_MODULES = [
    "hal", "hal_cortex", "hal_rcc", "hal_rcc_ex", "hal_gpio", "hal_dma",
    "hal_dma_ex", "hal_pwr", "hal_pwr_ex", "hal_flash", "hal_flash_ex",
    "hal_uart", "hal_ltdc", "hal_dma2d", "hal_sdram", "ll_fmc", "hal_spi",
    "hal_i2c", "hal_i2c_ex",
]

INCLUDES = [
    "Core/Inc",
    ST + "/Drivers/STM32F4xx_HAL_Driver/Inc",
    ST + "/Drivers/CMSIS/Device/ST/STM32F4xx/Include",
    ST + "/Drivers/CMSIS/Include",
    ST + "/Drivers/BSP/STM32F429I-Discovery",
]

CPU = ["-mcpu=cortex-m4", "-mthumb", "-mfpu=fpv4-sp-d16", "-mfloat-abi=hard"]
CFLAGS = CPU + ["-std=gnu11", "-Os", "-g3", "-Wall", "-Wextra",
                "-ffunction-sections", "-fdata-sections",
                "-DSTM32F429xx", "-DUSE_HAL_DRIVER"]
LDFLAGS = CPU + ["-T", "STM32F429ZITX_FLASH.ld", "-Wl,--gc-sections",
                 "-Wl,-Map=" + os.path.join(BUILD, NAME + ".map"),
                 "--specs=nano.specs", "--specs=nosys.specs"]


def tool(name):
    base = os.environ.get("ARM_GCC")
    exe = os.path.join(base, name) if base else name
    if base is None and shutil.which(name) is None:
        sys.exit(f"{name} not found: install the Arm GNU toolchain or set ARM_GCC")
    return exe


def run(cmd):
    r = subprocess.run(cmd, cwd=HERE)
    if r.returncode:
        sys.exit(r.returncode)


def sources():
    own = sorted(glob.glob(os.path.join(HERE, "Core", "Src", "*.c")))
    hal = [os.path.join(ST, "Drivers/STM32F4xx_HAL_Driver/Src", f"stm32f4xx_{m}.c")
           for m in HAL_MODULES]
    bsp_dir = os.path.join(ST, "Drivers/BSP/STM32F429I-Discovery")
    bsp = [os.path.join(bsp_dir, f) for f in (
        "stm32f429i_discovery.c", "stm32f429i_discovery_lcd.c",
        "stm32f429i_discovery_sdram.c")]
    lcd = [os.path.join(ST, "Drivers/BSP/Components/ili9341/ili9341.c")]
    dev = os.path.join(ST, "Drivers/CMSIS/Device/ST/STM32F4xx/Source/Templates")
    system = [os.path.join(dev, "system_stm32f4xx.c")]
    startup = [os.path.join(dev, "gcc", "startup_stm32f429xx.s")]
    return own + hal + bsp + lcd + system + startup


def main():
    if len(sys.argv) > 1 and sys.argv[1] == "clean":
        shutil.rmtree(BUILD, ignore_errors=True)
        return
    if not os.path.isdir(ST):
        sys.exit("ST sources missing: run  python fetch_st_sources.py  first")
    os.makedirs(BUILD, exist_ok=True)

    gcc = tool("arm-none-eabi-gcc")
    objs = []
    for src in sources():
        obj = os.path.join(BUILD, os.path.splitext(os.path.basename(src))[0] + ".o")
        flags = CFLAGS if src.endswith(".c") else CPU + ["-x", "assembler-with-cpp"]
        run([gcc, *flags, *["-I" + i for i in INCLUDES], "-c", src, "-o", obj])
        objs.append(obj)

    elf = os.path.join(BUILD, NAME + ".elf")
    run([gcc, *objs, *LDFLAGS, "-o", elf])
    run([tool("arm-none-eabi-objcopy"), "-O", "binary", elf, os.path.join(BUILD, NAME + ".bin")])
    run([tool("arm-none-eabi-objcopy"), "-O", "ihex", elf, os.path.join(BUILD, NAME + ".hex")])
    run([tool("arm-none-eabi-size"), elf])
    print("built", os.path.join(BUILD, NAME + ".bin"))


if __name__ == "__main__":
    main()
