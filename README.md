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

## Repository structure

The repo holds two firmwares, one per ESP32 role, built from shared code. It follows the usual ESP-IDF layout: each firmware is a project, and all reusable code is a *component* (a folder with its own `CMakeLists.txt`, a public `include/` and private sources).

```text
.
├── apps/                       One ESP-IDF project per role
│   ├── coll/                   COLL firmware (collector, next to the power meter)
│   │   ├── main/               main.c wires components together; screen.c is the COLL screen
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
│   ├── app_config/             Compile-time settings and secrets (Wi-Fi networks, ports)
│   ├── board/                  Waveshare ESP32-C6-LCD-1.3: pin map, LCD + LVGL bring-up
│   ├── wifi_station/           Joins one of the known Wi-Fi networks and keeps it up
│   ├── power_link/             COLL -> SEC link: reading type, wire format, sender, receiver
│   └── ui_common/              Shared theme, status bar and number formatting
├── examples/
│   └── hello_world/            Standalone toolchain + LCD check (see Local setup)
├── sdkconfig.defaults.common   Build settings shared by both firmwares
└── README.md
```

Everything under `apps/` and `components/` is currently a skeleton: the headers describe each module's job and API, and the functions are stubs. Both firmwares build but do nothing yet.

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
       Wallbox --> wallbox -----/
```

`power_reading_t` ([power_reading.h](components/power_link/include/power_reading.h)) is the one data type that crosses module and device boundaries. SEC announces itself on the network by name (mDNS) and COLL looks it up, so no IP address is hardcoded.

### Wi-Fi networks and secrets

The known Wi-Fi networks are compiled in. Copy [secrets.example.h](components/app_config/include/secrets.example.h) to `secrets.h` in the same folder and fill in the real values; `secrets.h` is git-ignored, so credentials never reach this public repo. Without it, the build falls back to the placeholder values.

### Building a firmware

```sh
source ~/.espressif/tools/activate_idf_v6.1.1.sh
cd apps/coll            # or apps/sec
idf.py set-target esp32c6
idf.py build
idf.py -p /dev/cu.usbmodem11201 flash monitor
```

### Open questions

These decide the implementation of two modules, but not the structure:

- **How COLL reads the EM112.** The Modbus variant of the EM112 talks RS485 Modbus RTU (not I2C), so COLL needs an RS485 transceiver on a UART. If the Wallbox already polls the meter on that bus as Modbus master, COLL cannot be a second master and would have to listen passively to that traffic instead. To confirm against the installed meter variant and wiring.
- **How SEC reaches the Pulsar Max.** Wallbox does not document a local network API for it; the candidates are the Wallbox cloud API or Bluetooth. To be investigated.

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
