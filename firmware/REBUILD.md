# Rebuild or relink CircuitTracer

For a normal install, use one of the flash files in the [Getting Started guide](../README.md#getting-started-install-without-building). No compiler is required. This page is for people who want to change the code or rebuild with their own copy of the Arduino core.

## Exact release inputs

- **v0.2.0:** Use the `v0.2.0` tag or the [v0.2.0 build-source archive](CircuitTracer-v0.2.0-build-sources.zip?raw=true), which includes the exact CircuitTracer source and the packaged Arduino core, SPI/Wire and board sources, SDK layout inputs, and RadioLib/U8g2 sources used here. The [third-party notices](THIRD-PARTY-NOTICES.md) cover both flash images.
- **v0.1.0 archive:** Source commit `fd9676e`, flash-image commit `ff86069`; [v0.1.0 build-source archive](CircuitTracer-v0.1.0-build-sources.zip?raw=true). Its original build used PlatformIO Core **6.2.0**.
- **v0.2.0 build tools:** PlatformIO Core **6.1.18**, platform **espressif32 6.10.0**, environment **heltec-v3-us915**; Xtensa ESP32-S3 compiler **8.4.0+2021r2-patch5**; esptool **4.5.1** (PlatformIO **1.40501.0**).
- The target SDK, boot/partition tooling, and the complete Arduino package are available from the [PlatformIO framework registry](https://registry.platformio.org/tools/platformio/framework-arduinoespressif32/versions): install **3.20017.241212+sha.dcc1105b**. Upstream: [Arduino-ESP32 2.0.17 release](https://github.com/espressif/arduino-esp32/releases/tag/2.0.17), [ESP-IDF v4.4.7 source and submodules](https://github.com/espressif/esp-idf/tree/v4.4.7), and [Espressif's Arduino SDK build scripts](https://github.com/espressif/esp32-arduino-lib-builder).
- PlatformIO resolves RadioLib **7.1.2** and U8g2 **2.36.5** from the pinned `platformio.ini`. The source archive also holds their relevant packaged files for local builds.

## Rebuild with a changed Arduino core

1. In a new working directory, open the CircuitTracer project at the tag or extract the `CircuitTracer` project from the build-source archive. Install the PlatformIO Core version listed for the selected release. Run `pio run -e heltec-v3-us915` to install the tools, or use `pio pkg install -e heltec-v3-us915`. Use `pio pkg list -e heltec-v3-us915` to confirm the versions above. If needed, set `platform_packages = platformio/framework-arduinoespressif32 @ 3.20017.241212+sha.dcc1105b` in the board environment before installing packages.
2. Copy the **entire** installed framework package directory to a separate writable location. It is usually under `~/.platformio/packages/framework-arduinoespressif32` (or under `PLATFORMIO_CORE_DIR/packages` if that setting is customized). Keep its `package.json` and `tools/sdk/esp32s3`. The source archive contains the actual library sources to compare against or replace in your copy; it is not a replacement for the SDK tools directory.
3. Edit the copy of the Arduino library. In the `[env:heltec-v3-us915]` section of the working project's `platformio.ini`, set or replace the framework override. Use the absolute path to your copy with forward slashes:

   ```ini
   platform_packages = framework-arduinoespressif32 @ symlink://C:/work/my-arduino-core
   ```

4. Run `pio run -e heltec-v3-us915 -t clean`, then `pio run -e heltec-v3-us915`. The result is `.pio/build/heltec-v3-us915/firmware.bin`. This is the application-only image for **0x10000**, or upload it with the normal PlatformIO upload task. It may differ byte-for-byte from the distributed image even with no code changes because the ESP application image embeds a fingerprint of the linked ELF.

**Previously verified with v0.1.0:** A separate Windows build used this override with an Arduino core change. The new marker was present in the resulting flashable application image and not in the original release. Neither board was flashed for this check.

## Make a first-install image

With esptool 4.5.1, combine the outputs from the same build. Run this from the build-output folder and substitute the path to the copied framework package:

```text
python -m esptool --chip esp32s3 merge_bin -o first-install.bin 0x0 bootloader.bin 0x8000 partitions.bin 0xe000 PATH_TO_FRAMEWORK/tools/partitions/boot_app0.bin 0x10000 firmware.bin
```

Flash the merged file at **0x0** for first install or deliberate recovery; this can reset saved settings. Use the application-only image for a normal update.
