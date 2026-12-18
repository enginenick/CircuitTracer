# CircuitTracer

CircuitTracer helps one person find the breaker that feeds a distant outlet. Plug a small LoRa transmitter into the outlet, carry a battery-powered receiver to the breaker panel, and watch its screen as you switch breakers off and back on. No helper, phone app, Wi-Fi, or wired connection between the boxes is needed.

**Example:** An upstairs outlet has no useful label at the basement panel. Plug the transmitter into that outlet and carry the receiver downstairs. First verify that the receiver shows **REMOTE ON**. Switch a candidate breaker off and watch for **NO SIGNAL**, then turn it back on and check that **REMOTE ON** returns. Repeat to confirm. This replaces shouting up the stairs or trying to hear a radio from the basement.

> **CircuitTracer is a circuit-mapping aid, not a voltage tester.** NO SIGNAL means the receiver stopped hearing the transmitter. The outlet may still be live if the radio link fails. Use a properly rated voltage tester at the point of work before touching wiring.

## What you need

- Two [Heltec WiFi LoRa 32 V3](https://heltec.org/project/wifi-lora-32-v3) boards in the **US 902–928 MHz** variant, each with a matching LoRa antenna. This build is not for the WiFi Kit 32, Heltec V4, or another RF band.
- A USB wall adapter for the outlet board and a compatible single-cell LiPo or USB power bank for the panel board. The **outlet board must not have a backup battery**; it must stop transmitting when the outlet loses power.
- A data-capable USB cable to flash the boards. Attach the LoRa antennas before powering them.

## Use it

1. **Outlet:** Plug the battery-free board into the outlet through its USB wall adapter. Leave it in **OUTLET SIDE (TX)**, where it displays **SIGNAL ON** with expanding radio waves after successful sends.
2. **Panel:** Power the portable board. If it is in TX, tap and release **PRG** to select **PANEL SIDE (RX)**. Tap and release again to return to TX. Both boards run identical firmware. A fresh unit defaults to TX; later it remembers the last mode selected with the button. Don’t hold PRG during startup unless you intend to enter the bootloader.
3. **Check the path:** At the panel, verify that **REMOTE ON** stays steady before mapping a breaker. The footer shows received signal strength in dBm. **NO SIGNAL** pulses the entire status row and labels any retained reading **Last**. If the display toggles while the outlet still has power, improve placement or use a different tracing method.
4. **Use one transmitter at a time.** The receiver accepts any compatible CircuitTracer beacon; units aren’t individually paired. Keep other CircuitTracer transmitters off during a test.

The current source includes an estimated battery icon in the lower right in RX mode. It shows three fill levels and blinks when the measured voltage is low. It’s a rough indication for battery-only use, not a percentage or charging indicator. The battery display build still needs a check on physical hardware.

## Power down the battery-powered box

Tap **PRG** to switch modes. Hold **PRG** for five seconds to sleep. After one second the footer shows **POWER DOWN IN 4.0** and counts down in tenths; release early to cancel without changing modes. The radio, display, and processor sleep when the countdown finishes. Tap **RESET** to wake the board in its last saved mode. Sleep is not a physical battery disconnect; measure the finished unit before relying on long storage time.

## Build and flash

Open the project folder in PlatformIO and select the `heltec-v3-us915` environment, or run these commands from the project directory with PlatformIO Core installed:

```sh
pio run -e heltec-v3-us915
pio device list
pio run -e heltec-v3-us915 -t upload --upload-port PORT
```

Replace `PORT` with the detected port, such as `COM7` on Windows. Flash the same build to each board. Start with one connected at a time; some CP210x adapters ship with matching USB serial strings and may appear as one port when connected together. If automatic upload won’t enter the bootloader, hold **PRG**, tap **RST**, then release **PRG** and retry.

## How it works and what’s tested

The TX board sends a short raw LoRa beacon about every **150 ms**. The RX board listens continuously and reports **NO SIGNAL** after **525 ms** without a valid beacon. It does not need a reply or a gateway. The build uses 915 MHz, SF9, 500 kHz bandwidth, coding rate 4/5, and 10 dBm transmit power. Use hardware and settings appropriate to your region.

In ten close-range bench trials with the one-way radio firmware, holding the transmitter in reset produced **NO SIGNAL in 0.47–0.59 seconds**; releasing reset produced **REMOTE ON in 0.71–0.73 seconds**. Both role assignments were tested, with zero false drops over two minutes. These results measure reset and radio behavior, not USB charger startup or a guaranteed range. Test your own path through the building.

Serial diagnostics run at 115200 baud. `tests/presence_test.cpp` covers timeout and battery thresholds. Set both units to TX using the physical button before running the bench script so either can restart in TX. Serial test commands do not save the mode. With both USB serial ports available, `python tests/bench_oneway.py PORT1 PORT2` runs the timing test using [pySerial](https://github.com/pyserial/pyserial). It changes roles over USB using `T` and `R`, so it doesn’t exercise the physical PRG button.

## License

CircuitTracer's original source code and documentation are available under the [MIT License](LICENSE). Dependencies retain their own licenses, including [RadioLib](https://github.com/jgromes/RadioLib), [U8g2 and its fonts](https://github.com/olikraus/u8g2), and [Arduino-ESP32](https://github.com/espressif/arduino-esp32). This repository's MIT license does not cover those components. Check their terms and include the required notices and materials before distributing compiled firmware.
