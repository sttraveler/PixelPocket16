# PixelPocket 16

**9 tools and 7 games for the M5Stack StickS3** · sttraveler & ChatGPT

[中文使用说明](GUIDE.md) · [三星找手机设置](GUIDE.md#find) · [游戏操作](GUIDE.md#games) · [Arduino sketch](PixelPocket16.ino)

Turn a guitar string into a firefly, tilt a tiny aquarium to check your desk, or flick your wrist to land a fish. Two pages, two buttons, no extra modules.

![Seven games shown in the desktop preview](arcade.png)

## Quick start

Tap side button **B** to cycle items. Hold it for half a second and release to switch pages. The blue **A** button acts on the current screen. At first boot the weather setup page appears. Tap B to skip it or hold B to play offline. Holding B for three seconds opens a reset prompt. Press A to cancel.

- **Tools** · Weather, aquarium level, hourglass, random dice, height meter, chromatic tuner, IR remote with two learning slots, Bluetooth camera shutter, phone finder.
- **Games** · Alpine, Sky Fawn, Moon Lake, Apollo, Prism, Easy Egg, Oak Bow. The image is a gameplay preview. On-screen hints can differ slightly.
- **Phone finder** · Press A on FIND to pair PocketFind. Set up a phone routine to play a sound when that Bluetooth device connects. Test with the phone locked. Automatic reconnection depends on the phone. PocketCam is a separate pairing.

## Install

For **StickS3 only**. Save any data you need before flashing. The [merged firmware](firmware/PixelPocket16-v1.0.0.bin) is a complete image for address **0x0**. It includes the bootloader and partition table and will overwrite existing settings. Check [SHA-256](firmware/SHA256.txt) before flashing.

To build from source, download the repository, rename the extracted folder to **PixelPocket16**, then open **PixelPocket16.ino**. Keep the src folder beside it. Install the M5Stack ESP32 board package and M5Unified / M5GFX. Select M5Stack StickS3, 8 MB flash, default 8 MB partitions, OPI PSRAM and USB CDC on boot. Tested compilation with board package 3.3.10-a and M5Unified and M5GFX 0.3.1.

## Credits and privacy

Weather and geocoding by [Open-Meteo](https://open-meteo.com/) with location data from [GeoNames](https://www.geonames.org/). Weather requests send the city or coordinates to Open-Meteo. Set up Wi-Fi only on a trusted network. Microphone samples for tuning stay on the device.

The project grew out of nongxl’s flame project. IR timings in src/pocket/ACData.h were generated from [IRremoteESP8266 test output](https://github.com/crankyoldgit/IRremoteESP8266/tree/1e2f0f3). Compatibility varies by appliance. This repository uses the [MIT license](LICENSE) for its own code. Third-party libraries and their linked components retain their respective licenses.
