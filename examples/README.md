# LVGL Porting Example

The example demonstrates how to port LVGL (v8.3.x). And for RGB LCD
## How to Use

To use this example, please firstly install the following dependent libraries:

- lvgl (v8.3.x)

Then follow the steps below to configure:

1. For **ESP32_Display_Panel**:

    - [Configure drivers](../../../README.md#configuring-drivers) if needed.
    - If using a supported development board, follow the [steps](../../../../README.md#using-supported-development-boards) to configure it.
    - If using a custom board, follow the [steps](../../../../README.md#using-custom-development-boards) to configure it.

2. Follow the [steps](../../../../README.md#configuring-lvgl) to configure the **lvgl**.
3. Modify the macros in the [lvgl_port_v8.h](./lvgl_port_v8.h) file to configure the LVGL porting parameters.
4. Navigate to the `Tools` menu in the Arduino IDE to choose a ESP board and configure its parameters, please refter to [Configuring Supported Development Boards](../../../../README.md#configuring-supported-development-boards)
5. Verify and upload the example to your ESP board.

## Serial Output

```bash
...
LVGL porting example start
Initialize panel device
Initialize LVGL
Create UI
LVGL porting example end
IDLE loop
IDLE loop
...
```

## Troubleshooting

Please check the [FAQ](../../../../README.md#faq) first to see if the same question exists. If not, please create a [Github issue](https://github.com/esp-arduino-libs/ESP32_Display_Panel/issues). We will get back to you as soon as possible.

///////////////////// Comments on this Sensor demo with Wavaeshare ESP32-S#_LCD_43 Development Board version 1 [N8R8 memory ESP32 S3 Wroom 1]//////////////////
/*
This code tracks temperature, pressure, humidity, and a sensor of volatile gases using a BME690 sensor module.  The readings are displayed, plotted, and logged using a 
Waveshare ESP32-s3-lcd_4.3in display development board with N8R8 memory.  The board includes a GT911 touch panel and a SD card slot.  A DS3231 Real Time clock module was added in series with 
the BME680.  A single port of i2c used GPIO pins 8[sda] and 9[SCL]. I2C is used for the BME680, the RTC module, the GT911 touchpad and the Waveshare IO_Expander, which 
is requred for the SD card to work.  The graphics are using version 8.4 LVGL with version 2.0 of the ESP_DISPLAY_PANEL and 2.0 of ESP_IO_EXPANDER libraries.  The Adafruit library is used for the
BME 680 sensor.  I2C port[0] is used by both Wire and ESP configurations and must be shared to work.  I2C frequency was set at the 100k standard value.

Notes: [ takem from Arduino, LVGL, Waveshare amd ESP forums and documents]
1. ### How to avoid I2C re-initialization when using ESP32_Display_Panel in Arduino IDE (e.g., when using Wire library)?
Panel 2.x and ESP32_IO_Expander 2.x use the new ESP-IDF I²C driver. To share a bus with Arduino `Wire`, initialize `Wire` on the target pins first, set the Panel host IDs to the same controller, and call `Wire.end()` after `board->del()` has released the Panel devices.
For a custom board that borrows I²C controller 0, set the macros for the enabled drivers in `esp_panel_board_custom_conf.h`.

```c
#define ESP_PANEL_BOARD_TOUCH_I2C_HOST_ID          (0)
#define ESP_PANEL_BOARD_TOUCH_BUS_SKIP_INIT_HOST   (1)
#define ESP_PANEL_BOARD_EXPANDER_I2C_HOST_ID        (0)
#define ESP_PANEL_BOARD_EXPANDER_SKIP_INIT_HOST    (1)
```

To configure an existing board in code, set the relevant options after `board->init()` succeeds and before `board->begin()`. 
For an enabled I²C touch controller, call `BusI2C::configI2C_HostSkipInit()` on its bus. For an enabled I/O expander, call `IO_Expander::skipInitHost()`.

2. set lv-cong.h to allow floating so can format labels having float numbers
3. IO_Exander is linked to the expander configured in the esp_display_panel after the initialized board*.  SD card uses the Waveshare SPI pins which link to a hardware SPI port. 
4. Waveshare assigned most of the ESP32-s3 pins  and did not provide for I2S pins or other audio in this first version demo board so I do not have alarms or sound options 
   in this application. I do know newer genration boards have more ports available and some development boards include sound modules on the board.
5. Some code examples came from the CYD-gold-internet_radio code posted on the arduino forum.  Others from te Waveshare code for the board.
6. The waveshare i2c port was jumbered to the BM6680 which then chained over to the RTC DS3231 module. Some jumper positions crossed to link power pins and ground positions.
    SDA and SCL were parallel lines on the modules that I used. I2C used 4 wires, +3.3V, Grd, SdA, SCL.
7.  Still learning LVGL graphics so  plavement of objects not perfect and realtime axis updates are ignored.  Data file is comma deliminated and readily handled in Excel for better
    data plotting.
8.  A  option is to update the RTC using a link to ntp servers and correction for timezone but this version  does not need WIFI and logged time is the UTC value.
9.  A Wifi option would allow to post results to home assistant using MQTT task transfer but I use very simple ESP32-C3 modules without any graphic display.  This module can be battery 
    run and allows monitoring of HCAC, House pressure changes, and factors effecting insturmentation to be measured at their spot locations.

10.  Code is offered as is without waranty or support.  I believe GNU  or MIT license would apply for private use.   

waszee,  Dec 5, 2026
*/


