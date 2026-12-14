# ESP32 Light Painting Wheel Controller

Standalone ESP32 controller for a rotating WS2812B light-painting wheel.

## Current hardware configuration

- Board: ESP32-WROOM-32 development board
- LEDs: WS2812B
- LED data: GPIO18
- Colour order: RGB
- Default active LED count: 60
- FastLED: 3.9.15

## Using the controller

The ESP32 creates its own Wi-Fi access point:

- Network: `LightPainting`
- Password: `LightPaint60`
- Web page: `http://192.168.4.1`

The controller does not require a home network or internet connection.

## Presets

The three presets are stored inside the ESP32 using non-volatile storage. They are therefore available from any phone, tablet, or computer connected to the controller's access point.

## Building

Open this folder in VS Code with PlatformIO and run the normal build command. FastLED is intentionally pinned to version 3.9.15 in `platformio.ini`.
