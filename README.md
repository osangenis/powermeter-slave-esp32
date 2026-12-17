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

The [hello_world/](hello_world/) project in this repo prints to the serial console and shows the same greeting on the board's LCD (ST7789, 240x240, drawn with LVGL).

```sh
cd hello_world
idf.py set-target esp32c6
idf.py build
idf.py -p /dev/cu.usbmodem11201 flash monitor
```

The first build downloads LVGL through the ESP-IDF component manager. The monitor should print `Hello world!` followed by `Hello world! up N s` every second, and the LCD should show "Hello world!" in white on black with a green uptime counter below it. Exit the monitor with `Ctrl+]`.

### Notes

- The board has 4 MB of flash, but ESP-IDF projects default to 2 MB. Set `CONFIG_ESPTOOLPY_FLASHSIZE_4MB=y` (in `sdkconfig.defaults` or `idf.py menuconfig` > Serial flasher config) to use all of it.
- For VS Code, install the "ESP-IDF" extension by Espressif; it detects an `eim` installation automatically.
- Before flashing a new board for the first time, you can dump its factory firmware: `esptool --port /dev/cu.usbmodem11201 read-flash 0 0x400000 backups/factory-firmware-4MB.bin`. Restore it with `esptool --port /dev/cu.usbmodem11201 write-flash 0 backups/factory-firmware-4MB.bin`. The `backups/` folder is not committed.
