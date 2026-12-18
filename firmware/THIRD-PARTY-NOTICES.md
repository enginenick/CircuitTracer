# Third-party notices for CircuitTracer firmware

These notices apply to the v0.1.0 and v0.2.0 flash images in this directory. CircuitTracer's original work remains under its [MIT license](../LICENSE). Bundled components remain under their respective licenses. Recipients may modify the firmware for their own use and reverse engineer it for debugging those modifications.

## Arduino and the display/radio libraries

- **Arduino-ESP32 2.0.17**, PlatformIO package `3.20017.241212+sha.dcc1105b`: statically linked, LGPL-2.1-or-later. See the [full LGPL license](licenses/Arduino.txt), the build-source archive for [v0.2.0](CircuitTracer-v0.2.0-build-sources.zip?raw=true) or [v0.1.0](CircuitTracer-v0.1.0-build-sources.zip?raw=true), and the [rebuild and relink instructions](REBUILD.md). The core identifies upstream revision `5e19e086`; the archive preserves the actual sources as packaged for this build.
- **RadioLib 7.1.2**, Jan Gromeš: [MIT license and copyright](licenses/RadioLib.txt).
- **U8g2 2.36.5**: [BSD-2-Clause and font notices](licenses/U8g2.txt). The bold 12-, 14-, and 24-pt glyphs use the Adobe and Digital Equipment Corporation X11 notices included there. The upstream [6×12 bitmap source](https://raw.githubusercontent.com/olikraus/u8g2/master/tools/font/bdf/6x12.bdf) identifies itself as public domain.

## ESP32-S3 SDK and compiler runtime

The firmware and boot files include components of Espressif's ESP-IDF 4.4.7-based SDK. CircuitTracer uses LoRa and does not use Wi-Fi or Bluetooth for its link; the SDK still links supporting components.

- [ESP-IDF Apache-2.0 license](licenses/ESP_IDF.txt) and [upstream component copyright inventory](licenses/ESP_IDF_Copyrights.txt).
- Espressif binary SDK components: [Wi-Fi](licenses/Espressif_WiFi.txt), [PHY](licenses/Espressif_PHY.txt), [Bluetooth](licenses/Espressif_BT.txt).
- Runtime component notices: [Newlib](licenses/Newlib.txt), [lwIP](licenses/lwIP.txt), [FreeRTOS](licenses/FreeRTOS.txt), [Mbed TLS](licenses/Mbed_TLS.txt), and [Xtensa HAL header](licenses/Xtensa-HAL.txt); see the upstream inventory for the other ESP-IDF attributions.
- [FreeBSD net80211 BSD notice](licenses/FreeBSD-net80211.txt) and [WPA supplicant BSD notice](licenses/WPA-supplicant.txt).
- GCC Xtensa runtime: [GPLv3](licenses/GCC_GPL3.txt) and [GCC Runtime Library Exception](licenses/GCC_Runtime_Exception.txt). The toolchain itself is not supplied in the flash downloads.

Upstream sources and exact build package versions are in [REBUILD.md](REBUILD.md).
