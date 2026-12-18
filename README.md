# CircuitTracer

CircuitTracer helps one person find the breaker that feeds a distant outlet. Plug a small LoRa transmitter into the outlet, carry a battery-powered receiver to the breaker panel, and watch its screen as you switch breakers off and back on. No helper, phone app, Wi-Fi, or wired connection between the boxes is needed.

**Example:** An upstairs outlet has no useful label at the basement panel. Plug the transmitter into that outlet and carry the receiver downstairs. First verify that the receiver shows **ON**. Switch a candidate breaker off and watch for **OFF**, then turn it back on and check that **ON** returns. Repeat to confirm. This replaces shouting up the stairs or trying to hear a radio from the basement.

> **CircuitTracer is a circuit-mapping aid, not a voltage tester.** **OFF** means the receiver is not hearing the transmitter. The outlet may still be live if the radio link fails. Use a properly rated voltage tester at the point of work before touching wiring.

[Watch the 22-second demo on YouTube](https://youtube.com/shorts/1JTXg0pHDUA?feature=share)

[Illustrated Quick Start (PDF)](CircuitTracer-Quick-Start.pdf)

## What you need

- Two [Heltec WiFi LoRa 32 V3](https://heltec.org/project/wifi-lora-32-v3) boards in the **US 902–928 MHz** variant, each with a matching LoRa antenna. This build is not for the WiFi Kit 32, Heltec V4, or another RF band.
- A USB wall adapter for the outlet board and a compatible single-cell LiPo or USB power bank for the panel board. The **outlet board must not have a backup battery**; it must stop transmitting when the outlet loses power.
- A data-capable USB cable to flash the boards. Attach the LoRa antennas before powering them.

## Getting started: install without building

Download one of the files below, then follow the browser flashing steps. The same files are in the `firmware/` folder if you clone the repo or download its ZIP.

**Display versions:** The v0.2.0 downloads below match the illustrated Quick Start. The older v0.1.0 files are kept in the firmware folder for reference. In that older version, **REMOTE ON** means **ON** and **NO SIGNAL** means **OFF**.

| Image | Address | Use it for |
| --- | --- | --- |
| [First install (.bin)](firmware/CircuitTracer-v0.2.0-Heltec-V3-US915-first-install.bin?raw=true) | `0x0` | A new board or deliberate recovery. Includes the bootloader and partition table and resets saved mode. |
| [Update (.bin)](firmware/CircuitTracer-v0.2.0-Heltec-V3-US915-update.bin?raw=true) | `0x10000` | A board already running CircuitTracer on the same layout. Preserves saved mode if **Erase all** is off. |

**Firmware licensing:** These downloads include Arduino-ESP32 under LGPL-2.1-or-later. See the [third-party notices](firmware/THIRD-PARTY-NOTICES.md) and [source and rebuild materials](firmware/REBUILD.md).

Use only images marked **Heltec V3 US915**. Both units use the same firmware.

### Flash in your browser (recommended)

1. On a computer, open [Espressif's web flasher](https://espressif.github.io/esptool-js/) in desktop Chrome or Edge. No Python, VS Code, or compiler is required.
2. Attach the LoRa antenna and connect **one** board with a USB data cable. Close any serial monitor that might be using its port. Click **Connect** and select the board's Silicon Labs CP210x port (`COM…` on Windows).
3. In the flash table, use **one row**. Select the binary and enter its address from the table above. Leave **Erase all** unchecked and flash mode, frequency, and size at **Keep** if offered. Click **Program** and wait for it to finish and verify.
4. Disconnect from the flasher, then tap **RST** if the board does not reboot. The `CircuitTracer` splash shows the firmware version. Disconnect the first board and repeat with the second.

**No port on Windows?** Try another USB data cable or port. If the board still does not show up, install the [Silicon Labs CP210x driver](https://www.silabs.com/software-and-tools/usb-to-uart-bridge-vcp-drivers?tab=downloads). **Port appears but it won't connect?** Hold **PRG**, tap **RST**, release **PRG**, and retry.

### Command-line fallback

If your browser does not support USB serial, install [Espressif esptool](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/installation.html). With Python installed, run the following from the download folder. Replace `COM7` with your port and use only the command for your chosen image:

```powershell
py -m pip install "esptool>=5,<6"
```

**First install (resets the saved role):**

```powershell
py -m esptool --chip esp32s3 --port COM7 write-flash 0x0 CircuitTracer-v0.2.0-Heltec-V3-US915-first-install.bin
```

**Update an existing CircuitTracer (keeps the saved role):**

```powershell
py -m esptool --chip esp32s3 --port COM7 write-flash 0x10000 CircuitTracer-v0.2.0-Heltec-V3-US915-update.bin
```


## Use it

1. **Outlet:** Plug the battery-free board into the outlet through its USB wall adapter. The wall-socket icon identifies Outlet mode. The animated waves show that the board is sending, not that the signal reached the panel.
2. **Panel:** Power the portable board. If it shows the wall-socket icon, tap and release **PRG**. The panel screen shows big **ON** or **OFF**. Another tap switches back to Outlet. Both boards use identical firmware. A fresh board starts in Outlet mode and then remembers the last mode selected with the button. Don't hold PRG during startup unless you intend to enter the bootloader.
3. **Check the path:** Confirm that **ON** stays steady before mapping a breaker. The signal bar fills as the signal gets stronger, with a small dBm reading beside it. With no signal, the bar is empty and the reading shows dashes. If the display toggles while the outlet still has power, improve placement or use another tracing method.
4. **Use one transmitter at a time.** The receiver accepts any compatible CircuitTracer beacon. Keep other CircuitTracer transmitters off during a test.

The panel's lower-right battery icon shows estimated charge and blinks when it gets low. It doesn't indicate charging. The startup logo stays on screen for about 1.5 seconds while the radio sends or listens.

## Power down the battery-powered box

Tap **PRG** to switch modes. Hold **PRG** for four seconds total to sleep. After one second the footer shows **POWER DOWN IN 3.0** and counts down in tenths; release early to cancel without changing modes. The radio, display, and processor sleep when the countdown finishes. Tap **RESET** to wake the board in its last saved mode. Sleep is not a physical battery disconnect; measure the finished unit before relying on long storage time.

## Build and modify from source

Skip this section if you only want to use a prebuilt image.

1. Clone the repository or download and unzip it using **Code → Download ZIP**. Install [VS Code and its PlatformIO IDE extension](https://docs.platformio.org/en/latest/integration/ide/vscode.html). There is no separate PlatformIO Core installation for the extension.
2. Open the folder containing `platformio.ini`, not the inner `CircuitTracer` source folder. In the PlatformIO sidebar choose **Project Tasks → heltec-v3-us915 → General → Build**. The first build can take several minutes while it downloads the toolchain and libraries. Wait for **SUCCESS**.
3. Connect one board at a time and choose **Upload** under the same environment. If auto-upload fails, use the port and bootloader troubleshooting in the [browser flashing section](#flash-in-your-browser-recommended).

Or run these commands from the project directory if you already have PlatformIO Core:

```sh
pio run -e heltec-v3-us915
pio device list
pio run -e heltec-v3-us915 -t upload --upload-port PORT
```

Replace `PORT` with the detected port, such as `COM7` on Windows. The compiled `firmware.bin` is the application only, not a complete first-install image. Use the same build on both boards.

**Where to make changes:** `CircuitTracer/CircuitTracer.ino` contains the display, transmit/receive logic, splash and firmware version. `CircuitTracer/Mode.h` defines mode selection, meter scaling and ripple timing. `CircuitTracer/PowerButton.h` handles the button and sleep timing; `CircuitTracer/Presence.h` controls beacon timeout. `platformio.ini` pins the board environment and library versions. After a change, re-run the host tests and do the unplug/replug test on both units.

```sh
g++ -std=c++17 -Wall -Wextra tests/presence_test.cpp -o presence_test
./presence_test
```

**Certificate error during dependency download?** Keep certificate verification on. On a trusted Windows network, using the Windows trust store instead of Python's bundled roots can fix this. See the [Windows troubleshooting guide](https://docs.platformio.org/en/latest/faq/troubleshooting.html) or consult your network administrator if the certificate is unexpected.


## How it works and what’s tested

The TX board sends a short raw LoRa beacon about every **150 ms**. The RX board listens continuously and reports **OFF** after **525 ms** without a valid beacon. It does not need a reply or a gateway. The build uses 915 MHz, SF9, 500 kHz bandwidth, coding rate 4/5, and 10 dBm transmit power. Use hardware and settings appropriate to your region.

In ten close-range bench trials with the one-way radio firmware, holding the transmitter in reset produced **signal loss in 0.47–0.59 seconds**; releasing reset produced **signal recovery in 0.71–0.73 seconds**. Both role assignments were tested, with zero false drops over two minutes. These results measure reset and radio behavior, not USB charger startup or a guaranteed range. Test your own path through the building.

Serial diagnostics run at 115200 baud. `tests/presence_test.cpp` covers timeout and battery thresholds. Set both units to TX using the physical button before running the bench script so either can restart in TX. Serial test commands do not save the mode. With both USB serial ports available, `python tests/bench_oneway.py PORT1 PORT2` runs the timing test using [pySerial](https://github.com/pyserial/pyserial). It changes roles over USB using `T` and `R`, so it doesn’t exercise the physical PRG button.

## License

CircuitTracer's original source code and documentation are available under the [MIT License](LICENSE). Dependencies retain their own licenses, including [RadioLib](https://github.com/jgromes/RadioLib), [U8g2 and its fonts](https://github.com/olikraus/u8g2), and [Arduino-ESP32](https://github.com/espressif/arduino-esp32). This repository's MIT license does not cover those components. See the [firmware third-party notices](firmware/THIRD-PARTY-NOTICES.md) and [rebuild materials](firmware/REBUILD.md).
