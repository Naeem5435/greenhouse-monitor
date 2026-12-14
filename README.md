# Greenhouse monitor

Two boards working together:

- A **NodeMCU ESP8266** reads a DHT11 (temperature and humidity), a soil moisture probe and a light sensor. It decides when the pump, fan and bulb should run, and it reports to the Blynk phone app.
- An **STM32F429I-DISC1** receives the readings over a serial wire. It shows them on its 2.4" screen and switches three relays.

The STM32 firmware builds with Arm GCC 15.2 (32 KB), and the message parser passes all 42 of its tests on a PC. It has not been run on the boards yet.

![Screen](docs/screen_preview.png)

The picture above is drawn by `tools/draw_screen.py` from the firmware's own layout file and ST's screen fonts. It shows what the firmware draws, not a photo of the board.

## Wiring

![Wiring](docs/wiring.png)

| From | To | |
|---|---|---|
| DHT11 DATA | ESP8266 D5 | |
| Soil sensor AO | ESP8266 A0 | |
| Light sensor DO | ESP8266 D6 | |
| Sensor VCC / GND | ESP8266 3V3 / GND | |
| ESP8266 D4 (TX1) | STM32 PD2 | serial link, 9600 baud |
| ESP8266 GND | STM32 GND | needed for the link to work |
| STM32 PE2 / PE3 / PE4 | relay IN1 / IN2 / IN3 | pump / fan / bulb |
| STM32 5V / GND | relay VCC / GND | |

The pump, fan and bulb run on their own supply through the relay contacts (COM and NO).

Every STM32 pin is set in one file, [stm32/Core/Inc/board.h](stm32/Core/Inc/board.h). If your relay module switches on when IN is high, set `RELAY_ACTIVE_LOW` to 0 there.

## What the ESP8266 sends

One line every 2 seconds:

```
$GH,T=27.5,H=55,S=62,D=0,P=1,F=0,B=1*5B#
```

| Field | Meaning |
|---|---|
| `T` | temperature in °C |
| `H` | humidity in % |
| `S` | soil moisture in % (100 = wet) |
| `D` | 1 = dark |
| `P`, `F`, `B` | pump, fan, bulb (1 = on) |
| `*5B` | checksum: XOR of every character between `$` and `*` |

A reading the ESP8266 couldn't take is sent as `-`. The STM32 throws away any line with a wrong checksum, and switches every relay off if no good line arrives for 6 seconds.

## Control rules (ESP8266)

- **Pump:** on below 30% soil moisture, off above 40%.
- **Fan:** on above 30 °C, off below 29 °C.
- **Bulb:** on when it is dark.

Each pair of thresholds has a gap so the relays don't click on and off around one value. The Blynk buttons V0, V1 and V2 force the pump, fan and bulb on. V4, V5 and V6 show soil moisture, humidity and temperature.

## ESP8266 setup (Arduino IDE)

1. Install the board package: add `http://arduino.esp8266.com/stable/package_esp8266com_index.json` under **Preferences > Additional boards manager URLs**, then install **esp8266** in the Boards Manager.
2. Install these libraries: **Blynk**, **DHT sensor library** and **Adafruit Unified Sensor**.
3. Copy `secrets.example.h` to `secrets.h` in the sketch folder and fill in your Wi-Fi and Blynk details.
4. Open `esp8266/greenhouse_esp8266/greenhouse_esp8266.ino`, select **NodeMCU 1.0 (ESP-12E Module)**, and upload.
5. Open Serial Monitor at 115200 baud. Every 2 seconds you should see a line like:
   ```
   T=27.5 C  H=55 %  soil=62 % (raw 389)  light  pump=0 fan=0 bulb=0  wifi=ok
   to STM32: $GH,T=27.5,H=55,S=62,D=0,P=0,F=0,B=0*5B#
   ```

**Soil calibration:** note the `raw` value with the probe in dry air, and again in a glass of water. Put those two numbers in `SOIL_RAW_DRY` and `SOIL_RAW_WET`.

## STM32 setup

You need Python, git and the [Arm GNU Toolchain](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads) (`arm-none-eabi-gcc`). Then run:

```
cd stm32
python fetch_st_sources.py
python build.py
```

`fetch_st_sources.py` downloads ST's HAL and the screen driver for this board. On Windows, if git says "Filename too long", point `ST_SOURCES` at a short folder first (for example `set ST_SOURCES=D:\st\STM32CubeF4`) and keep it set for `build.py`. If the compiler isn't on your PATH, set `ARM_GCC` to its `bin` folder.

To flash, plug the board in with its mini-USB cable. It shows up as a drive called `DIS_F429ZI`. Copy `stm32/build/greenhouse.bin` onto that drive. The board restarts with the new program.

**What you'll see:**
- On start-up, the screen says "WAITING FOR ESP8266 ON PD2".
- Once lines arrive, the values fill in, the dot in the header turns green and the green LED blinks.
- If the wire comes loose, the dot turns red, the values grey out and the relays switch off.

The board also logs each line it accepts to the ST-LINK virtual COM port at 115200 baud.

## Tests

The parser that checks the ESP8266 lines has its own tests. They run on a PC with any C compiler:

```
gcc -std=c99 -Wall -Wextra -I stm32/Core/Inc tests/test_link_parser.c stm32/Core/Src/link_parser.c -o test_link_parser
./test_link_parser
```

## Files

| Path | What it is |
|---|---|
| `esp8266/greenhouse_esp8266/` | ESP8266 sketch |
| `stm32/Core/Src/main.c` | serial receive, relays, start-up |
| `stm32/Core/Src/link_parser.c` | checks and reads the ESP8266 lines |
| `stm32/Core/Src/display.c` | draws the screen |
| `stm32/Core/Inc/board.h` | pins and timeouts |
| `stm32/Core/Inc/display_layout.h` | screen positions and colours |
| `tests/test_link_parser.c` | parser tests |
| `tools/draw_screen.py`, `tools/draw_wiring.py` | draw the two pictures |
