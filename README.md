# Powermeter Slave ESP32

This project implements a Powermeter Slave using the ESP32 microcontroller. It allows the ESP32 to communicate with a specific Powermeter (Carlo Gavazzi EM series) and collect energy consumption data for further processing or monitoring.

## Scenario

1. Carlo Gavazzi EM series Powermeter is installed and operational. (PM)
2. Wallbox is installed and operational and connected to the electrical system and having the metering connection established with the Carlo Gavazzi EM series Powermeter. (WB)
3. ESP32 as information collector and communicator between the Powermeter and other systems. (COLL)
4. A secoundary ESP32, receiving the collected data from the primary ESP32 for further processing or monitoring. (SEC)

## Hardware & Docs

- Carlo Gavazzi EM112 (the one used in this project): https://www.gavazziautomation.com/fileadmin/docs/pim/DATASHEET/ESP/EM112_DS_ESP.pdf
- Wallbox Pulsar Max
- Waveshare ESP32-C6-LCD-1.3-M (Waveshare SKU 33644): https://docs.waveshare.com/ESP32-C6-LCD-1.3

### Additional hardware for the meter bus

The EM112 talks Modbus RTU over RS485, which the ESP32 cannot read directly. COLL needs:

| Part | Purpose | Suggested model |
|---|---|---|
| Isolated TTL-to-RS485 converter | Connects the RS485 bus (A, B, GND) to a UART on COLL. Isolation keeps the ESP32 and USB port separated from the mains panel. | [Waveshare TTL TO RS485 (B)](https://www.waveshare.com/ttl-to-rs485-b.htm), DIN-rail mount, for the panel; or [Waveshare TTL TO RS485 (C)](https://www.waveshare.com/ttl-to-rs485-c.htm), bare board, for the bench. Both run from 3.3 V. |
| 3-wire bus cable | A, B and GND from the meter to the converter. | One twisted pair plus one more wire from a shielded Cat 5e cable, as Wallbox specifies for this bus. |
| Jumper wires | Converter to the COLL pin header. | Female-to-male Dupont wires: the female end pushes onto a pin of the board's pre-soldered header, the male pin is clamped in the converter's screw terminal. |
| 5 V supply for COLL | Powers the board where it is installed. | A USB charger on a nearby socket, or a DIN-rail supply such as the Mean Well HDR-15-5 feeding the header's 5 V and GND pins. Mains wiring inside the panel is a job for an electrician. |

Optional, for inspecting the bus from a laptop before any firmware exists:

| Part | Purpose | Suggested model |
|---|---|---|
| USB-to-RS485 adapter | Lets a laptop read the meter as Modbus master, or record the traffic between the Wallbox and the meter. | [Waveshare USB TO RS485](https://www.waveshare.com/usb-to-rs485.htm) (FTDI chip, driver built into macOS), or an isolated model such as the [Waveshare USB TO RS232/485 (B)](https://www.waveshare.com/usb-to-rs232-485-b.htm). |

COLL pin header (from the [board schematic](https://files.waveshare.com/wiki/ESP32-C6-LCD-1.3/ESP32C6-1.3.pdf)): 5 V, GND, 3V3, GPIO1, GPIO2, GPIO3, GPIO12, GPIO13, GPIO16, GPIO17, GPIO20, GPIO23. GPIO12/13 are the USB port and GPIO16/17 the serial console, which leaves GPIO1, 2, 3, 20 and 23 free. Planned use: GPIO2 as UART RX and GPIO3 as UART TX to the converter, powered from the 3V3 pin.

For passive listening, connect only the converter's receive line to COLL and leave the transmit line unconnected: COLL then cannot drive the bus. Do not enable a termination resistor on a device that taps an existing bus mid-line.

## Repository structure

The repo holds two firmwares, one per ESP32 role, built from shared code. It follows the usual ESP-IDF layout: each firmware is a project, and all reusable code is a *component* (a folder with its own `CMakeLists.txt`, a public `include/` and private sources).

```text
.
├── apps/                       One ESP-IDF project per role
│   ├── coll/                   COLL firmware (collector, next to the power meter)
│   │   ├── main/               main.c wires components together; screen.c is the COLL screen;
│   │   │                       demo_source.c makes the random readings of the demo build
│   │   ├── components/
│   │   │   └── em112/          Reads the Carlo Gavazzi EM112 (COLL only)
│   │   ├── CMakeLists.txt
│   │   └── sdkconfig.defaults  COLL-only build settings
│   └── sec/                    SEC firmware (secondary display)
│       ├── main/               main.c wires components together; screen.c is the SEC screen
│       ├── components/
│       │   └── wallbox/        Gets the Wallbox Pulsar Max consumption (SEC only)
│       ├── CMakeLists.txt
│       └── sdkconfig.defaults  SEC-only build settings
├── components/                 Code shared by both roles
│   ├── app_config/             Compile-time settings; secrets are read from .env at build time
│   ├── board/                  Waveshare ESP32-C6-LCD-1.3: pin map, LCD + LVGL bring-up
│   ├── net_wifi/               Joins the first known Wi-Fi network that works and keeps it up
│   ├── thermal_guard/          Overheating protection from the chip temperature (dim, then sleep)
│   ├── power_link/             COLL -> SEC link: reading type, JSON format, discovery, sender, receiver
│   └── ui_common/              Shared power gauge, colours, status icons and number formatting
├── examples/
│   └── hello_world/            Standalone toolchain + LCD check (see Local setup)
├── Makefile                    Build and flash commands (run `make help`)
├── tools/
│   └── simulator/              Go tool that plays SEC or COLL on a computer (`make sim-sec`, `make sim-coll`)
├── .env.example                Template for .env (Wi-Fi networks and other secrets)
├── partitions.csv              Flash layout shared by both firmwares
├── sdkconfig.defaults.common   Build settings shared by both firmwares
└── README.md
```

Implemented so far: the display (`board`), Wi-Fi (`net_wifi`), the power gauge, colour bands and status icons (`ui_common`), the COLL to SEC link (`power_link`) and both screens. COLL has no meter yet, so it only has readings to send in the demo build. Still a skeleton: `em112` and `wallbox` (headers describe each module's job and API, and the functions are stubs), and with it the Wallbox share on the SEC screen.

### Where code goes

- **Used by both roles:** a component in `components/`.
- **Used by one role only:** a component in that app's `components/` folder.
- **`main/`** stays thin: it starts the components and connects them, and holds that role's screen.
- **Dependencies between components** are declared with `REQUIRES` in the component's `CMakeLists.txt`. Shared components must not depend on role-only ones.

### Data flow

```text
COLL:  EM112 --> em112 --> screen
                       \--> power_link (sender) ==Wi-Fi==> SEC

SEC:   power_link (receiver) --\
                                +--> screen (total power, % used by the Wallbox)
       Wallbox --> wallbox -----/        (the Wallbox part is not implemented yet)
```

`power_reading_t` ([power_reading.h](components/power_link/include/power_reading.h)) is the one data type that crosses module and device boundaries.

### The link between COLL and SEC

SEC is the server and COLL the client, both on the same Wi-Fi network ([power_link.h](components/power_link/include/power_link.h)):

1. **SEC announces itself.** It takes the network name `powermeter-sec.local` and announces a service named `_powermeter-sec._tcp` (mDNS, the mechanism printers and AirPlay use).
2. **COLL finds SEC** by asking the network who offers that service, so no IP address is configured and the link survives address changes.
3. **COLL posts every reading** to `http://<SEC>/reading` as JSON, and SEC answers `{"ok":true}`:

   ```json
   {"seq":12,"uptime_ms":24031,"power_w":4253.0,"voltage_v":228.4,"current_a":18.70,"energy_kwh":1234.5,"demo":false}
   ```

   `demo` is `true` for simulated readings, so SEC can mark them as such.

Sending never holds up reading the meter: only the latest reading is kept for sending. When a post fails, COLL forgets SEC's address and looks for it again every few seconds until it is back.

If the network blocks this kind of discovery (some guest and corporate networks do), set `SEC_URL=http://<SEC-ip>` in `.env` and rebuild COLL.

### Wi-Fi networks and secrets

Secrets live in a `.env` file at the repo root, which is git-ignored so credentials never reach this public repo:

```sh
cp .env.example .env    # then edit .env
```

```sh
WIFI_1_SSID=my-home-wifi
WIFI_1_PASSWORD=...
WIFI_2_SSID=my-phone-hotspot
WIFI_2_PASSWORD=...
```

Up to 8 networks can be listed. They are tried in order and the first one that connects wins; if the connection is later lost for good, the list is tried again from the top. The ESP32-C6 only supports 2.4 GHz Wi-Fi.

The values are compiled into the firmware when it is built, so after editing `.env`, build and flash again. Without a `.env` the firmware still builds, with no networks.

### Building and flashing

The [Makefile](Makefile) at the repo root wraps `idf.py`, so there is no need to activate the ESP-IDF environment or change folder first. With the board plugged in:

```sh
make help          # list every command and the detected board port
make demo-flash    # COLL demo: build and flash
make demo-run      # COLL demo: build, flash and show the serial log
make coll-flash    # COLL firmware: build and flash
make sec-flash     # SEC firmware: build and flash
make sim-sec       # this computer acts as SEC (to test a COLL board)
make sim-coll      # this computer acts as COLL (to test a SEC board)
make clean         # delete all build output and generated configuration
```

Each firmware has `-build`, `-flash`, `-monitor` and `-run` commands (`coll-`, `sec-`, `demo-`), and `hello-build`, `hello-flash` and `hello-monitor` drive the example. The board's port is detected automatically when one board is connected. With both boards plugged in, `make ports` lists them and each command needs its port: `make sec-flash PORT=/dev/cu.usbmodem11201`. Exit a serial log with `Ctrl+]`.

### Demo mode and power colours

`make demo-flash` builds COLL with `CONFIG_COLL_DEMO_MODE`: instead of reading the meter, it shows a new random reading every 2 seconds, between 0 and 125% of the contracted power, so the screens and the link can be checked without any wiring. A yellow "DEMO" badge at the bottom marks the values as simulated, on COLL and on the SEC that receives them, and each reading is also printed to the serial log with its colour. The demo has its own build folder (`apps/coll/build_demo`), so it does not disturb the normal COLL build.

Both screens show the power as a number inside a gauge, coloured by how close it is to the contracted power:

| Reading, with 4.6 kW contracted | Colour |
|---|---|
| Below 80% (under 3.68 kW) | Green |
| 80% to 100% (3.68 to 4.6 kW) | Orange |
| Up to 10% over (4.6 to 5.06 kW) | Red |
| More than 10% over (above 5.06 kW) | Red, with the background flashing |

The contracted power and both bands are set in [app_config.h](components/app_config/include/app_config.h) (`APP_CONTRACT_POWER_W`, `APP_OVER_BAND_PCT`, `APP_NEAR_BAND_PCT`).

### Status icons and what each screen shows

Two icons in the top corners of both screens show connectivity. Each is grey until its first result, then green or red:

| Icon | Meaning |
|---|---|
| Top right (Wi-Fi symbol) | Green when connected to a Wi-Fi network with an IP address. |
| Top left (arrow) | The link to the other board. On COLL: green when SEC accepted the last reading. On SEC: green while readings are arriving from COLL. |

The bottom line of both screens shows the temperature of that board's own chip in Celsius, from the ESP32's built-in sensor, refreshed every 5 seconds. It is the temperature of the silicon, which runs warmer than the room, so it tells whether a board is overheating in its enclosure rather than the room temperature. In demo readings the "DEMO" badge sits to its left.

Both boards protect themselves from overheating in three steps, based on that temperature:

| Chip temperature | What happens |
|---|---|
| From 70 °C | The temperature on the screen turns orange. |
| From 80 °C | It turns red, the backlight is dimmed to 20% and Wi-Fi power saving is turned on. This cools the chip by about 5 °C; the link may become slower. |
| From 90 °C | The screen shows "Too hot", and the board goes to deep sleep for 5 minutes. It then starts again if it reads below 70 °C, otherwise it sleeps 5 minutes more. |

A step is left once the chip is 8 °C below its threshold. While COLL sleeps there are no readings, and SEC shows "Waiting for COLL". This guards against slow overheating (a closed enclosure in summer), not against a hardware fault. The thresholds are the `APP_TEMP_*` settings in [app_config.h](components/app_config/include/app_config.h), and the logic is in [thermal_guard](components/thermal_guard/thermal_guard.c).

**COLL** always shows its own reading, whether or not SEC is reachable ("Waiting for the meter" until the first one).

**SEC** shows a reading only when it can be trusted to be current:

| Situation | SEC screen |
|---|---|
| Not connected to Wi-Fi | "No Wi-Fi", empty gauge |
| On Wi-Fi, but no reading from COLL in the last 10 seconds | "Waiting for COLL", empty gauge |
| Readings arriving | The gauge, same as on COLL |

The 10 seconds are `APP_LINK_STALE_MS` in [app_config.h](components/app_config/include/app_config.h).

### Testing with one board: the simulator

[tools/simulator](tools/simulator/main.go) (Go, standard library only) plays either role on a computer in the same network, so each firmware can be tested with a single board:

```sh
# Test SEC: the computer sends a random demo reading every 2 seconds
make sec-flash
make sim-coll

# Test COLL: the computer announces itself as SEC and prints what it receives
make sim-sec       # in one terminal, leave it running
make demo-flash    # in another
```

`make sim-coll` sends to `http://powermeter-sec.local/reading`; to use an address instead: `make sim-coll SEC_URL=http://192.168.1.30/reading`. `make sim-sec` listens on port 8080 (`SIM_PORT=...` to change it) and reports when COLL goes silent for 10 seconds. Its announcement uses the built-in `dns-sd` tool on macOS; on Linux it needs `avahi-publish-service` (package `avahi-utils`). macOS may ask once to allow incoming connections. Do not run `make sim-sec` while a real SEC board is on the network: COLL would send to whichever it finds first.

With two boards, flash one with `make sec-flash` and the other with `make demo-flash`: the SEC screen then follows the COLL screen.

### Open questions

These decide the implementation of the `em112` and `wallbox` modules, but not the structure. Findings so far are listed first, then what is still unknown.

#### How COLL reads the EM112

Known:

- **Meter role.** The EM112 is the Wallbox *Power Boost* meter (called "Dynamic Load Management" in the myWallbox app), installed on the main supply, so it measures the whole house. It is not a Wallbox "MID meter", which would sit on the charger's own line and only see the car.
- **Protocol.** The meter talks Modbus RTU over RS485 (not I2C). COLL reads it through an isolated TTL-to-RS485 converter on a UART; see [Additional hardware for the meter bus](#additional-hardware-for-the-meter-bus).
- **Meter defaults and registers**, from the [Carlo Gavazzi protocol document](https://www.gavazziautomation.com/fileadmin/images/PIM/OTHERSTUFF/COMPRO/EM111_EM112_ET112_CP.pdf). The Wallbox may use a different address or baud rate; check the meter's `AddrESS` and `bAUd` menu entries.

  | Item | Value |
  |---|---|
  | Serial defaults | 9600 baud, no parity, 1 stop bit, address 1 |
  | Read functions | 03h and 04h, up to 50 registers per request |
  | Voltage | register 0000h, INT32, V x 10 |
  | Current | register 0002h, INT32, A x 1000 |
  | Active power | register 0004h, INT32, W x 10 |
  | Total imported energy | register 0010h, INT32, kWh x 10 |
  | 32-bit word order | low word first; high byte first within a word |
  | Answer time | 40 ms typical, 500 ms maximum |

- **One master only.** Modbus RTU has no collision handling. Once Dynamic Load Management is on, the Wallbox is the master, and a second device polling the same meter risks corrupted frames or the Wallbox taking a reply meant for COLL as its own.
- **Passive listening works** with the transceiver wired receive-only, but COLL then only sees the registers the Wallbox asks for, when it asks.

Unknown:

- **How often the Wallbox polls**, which registers it reads, and whether it keeps polling with no car connected. Wallbox does not publish this and no public capture was found. To be measured by recording the bus with Dynamic Load Management enabled, both while charging and with nothing plugged in.
- Dynamic Load Management is currently off, so the Wallbox is presumably not polling yet and the bus is free for COLL (or a laptop with a USB-RS485 adapter) to read the meter directly as master. This is the first step, to confirm wiring, serial settings and register values.

Options, to choose from once the capture exists:

1. **Listen only.** Enough if the Wallbox polls power every second or so regardless of charging state.
2. **Listen, and poll after long silence.** COLL polls the meter only when the bus has been quiet for about a minute, and stops as soon as it hears another master. Needs the transceiver's transmit-enable on a GPIO.
3. **COLL in the middle.** COLL polls the meter on one RS485 port and answers the Wallbox as the meter on a second port. Fully independent, but the Wallbox's overload protection then depends on this firmware.
4. **Separate measurement for COLL.** A second meter or current clamp on the main supply, read only by COLL. Never touches the Wallbox bus; costs extra hardware in the panel.

#### How SEC gets the Wallbox consumption

Wallbox does not document a local network API for the Pulsar Max. Candidates:

- **OCPP 1.6J, with SEC as a minimal server.** The charger connects to SEC over the local network and pushes its status and meter values. No cloud needed, but charging then depends on SEC answering, and some myWallbox app features are restricted while OCPP is active. To verify first: that the charger accepts a plain `ws://` address on the local network. Not yet checked against Wallbox documentation.
- **Wallbox cloud API.** Keeps the charger independent of SEC, but needs internet and an account.
- **Bluetooth.** Not investigated.

OCPP does not help with the meter bus: it says nothing about when the Wallbox polls the EM112.

## Local setup

Development uses [ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/v6.1.1/esp32c6/get-started/index.html) v6.1.1, Espressif's official framework, installed with the ESP-IDF Installation Manager (`eim`). The steps below are for macOS on Apple Silicon and were verified on macOS 26.6 by building and flashing the `hello_world` example to the board.

### 1. Install the prerequisites

You need [Homebrew](https://brew.sh) and Python 3.10 or newer.

```sh
brew install libgcrypt glib pixman sdl2 libslirp dfu-util cmake ninja ccache python
```

### 2. Install the ESP-IDF Installation Manager (`eim`)

```sh
brew tap espressif/eim
brew trust --formula espressif/eim/eim   # Homebrew asks you to trust third-party taps
brew install eim
eim --version
```

If `brew install eim` fails with "Your Command Line Tools (CLT) does not support macOS", either update the Command Line Tools (System Settings > Software Update, or `sudo rm -rf /Library/Developer/CommandLineTools && sudo xcode-select --install`), or install the same binary by hand:

```sh
curl -fsSL -o /tmp/eim.zip https://github.com/espressif/idf-im-ui/releases/download/v0.23.4/eim-cli-macos-aarch64.zip
unzip -o /tmp/eim.zip -d /tmp/eim
install -m 755 /tmp/eim/eim ~/.local/bin/eim   # ~/.local/bin must be on your PATH
```

### 3. Install ESP-IDF and the ESP32-C6 toolchain

```sh
eim install -i v6.1.1 -t esp32c6
```

This downloads ESP-IDF, the RISC-V compiler, OpenOCD and a Python virtual environment into `~/.espressif` (about 5 minutes).

### 4. Activate the environment

Run this in every new terminal before using `idf.py` or `esptool`:

```sh
source ~/.espressif/tools/activate_idf_v6.1.1.sh
idf.py --version   # ESP-IDF v6.1.1
```

Optionally add an alias to `~/.zshrc`: `alias get_idf='source ~/.espressif/tools/activate_idf_v6.1.1.sh'`.

### 5. Connect the board

Connect the primary ESP32 (COLL) to a USB port of your computer with a USB-C data cable. The board uses the ESP32-C6's built-in USB Serial/JTAG, so no driver is needed. Find its port:

```sh
ls /dev/cu.usbmodem*          # e.g. /dev/cu.usbmodem11201
esptool --port /dev/cu.usbmodem11201 flash-id   # should report ESP32-C6 and 4MB flash
```

If the board is not detected or flashing hangs, hold the BOOT button while plugging in the USB cable to force download mode.

### 6. Check the setup with `hello_world`

The [examples/hello_world/](examples/hello_world/) project in this repo prints to the serial console and shows the same greeting on the board's LCD (ST7789, 240x240, drawn with LVGL).

```sh
cd examples/hello_world
idf.py set-target esp32c6
idf.py build
idf.py -p /dev/cu.usbmodem11201 flash monitor
```

The first build downloads LVGL through the ESP-IDF component manager. The monitor should print `Hello world!` followed by `Hello world! up N s` every second, and the LCD should show "Hello world!" in white on black with a green uptime counter below it. Exit the monitor with `Ctrl+]`.

### Notes

- The board has 4 MB of flash, but ESP-IDF projects default to 2 MB. Set `CONFIG_ESPTOOLPY_FLASHSIZE_4MB=y` (in `sdkconfig.defaults` or `idf.py menuconfig` > Serial flasher config) to use all of it.
- For VS Code, install the "ESP-IDF" extension by Espressif; it detects an `eim` installation automatically.
- Before flashing a new board for the first time, you can dump its factory firmware: `esptool --port /dev/cu.usbmodem11201 read-flash 0 0x400000 backups/factory-firmware-4MB.bin`. Restore it with `esptool --port /dev/cu.usbmodem11201 write-flash 0 backups/factory-firmware-4MB.bin`. The `backups/` folder is not committed.
