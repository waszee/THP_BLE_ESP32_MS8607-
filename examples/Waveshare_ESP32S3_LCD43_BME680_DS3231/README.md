# LVGL v9.6.0 Adapter Example

This example demonstrates how to run `LVGL 9.6.0` on the
`Waveshare ESP32-S3-Touch-LCD-43` board with `ESP32_Display_Panel`
through a local Arduino-side adapter layer.  The project incldues
a timer task to retrieve sensor data and update graphic plots.
A BME680 sensor and RTC provide measurement of temeerature, pressure, humidity, and gas
resistance.  Data is logged to a 
data.txt file as comma separated variables with a RTC timestamp.  The 
IO Expander and the GT911 touch panel are enabled.  Both the
ESP32 panel and the Wire library share I2C port 0.

## Required Libraries

- `ESP32_Display_Panel`
- `LVGL v9.6.0`
- 'Adafruit BME680'
- 'RTCLIB'
- SD, SPI, and FS libraries
- 

The repository provides `examples/Arduino/libraries/LVGL_v9.6.0`.

## Notes

-
- The example uses `esp_lv_adapter_*` style APIs on Arduino
- RGB path uses full-screen double frame buffers when available
