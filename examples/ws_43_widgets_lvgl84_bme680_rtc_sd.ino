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

#include <Arduino.h>
#include <esp_display_panel.hpp>
#include <Wire.h>
#include <lvgl.h>
#include "lvgl_v8_port.h"
#include <examples/lv_examples.h>
#include <demos/lv_demos.h>
#include <Adafruit_Sensor.h>
#include "Adafruit_BME680.h"
#include <WiFi.h>
//#include "LittleFS.h"
#include "RTClib.h"
//#include "myhome.h"
#include "FS.h"
#include "SD.h"
#include "SPI.h"
#include "SD_card.h"
#include <esp_io_expander.hpp>

esp_expander::CH422G *expander = NULL;
using namespace esp_panel::drivers;
using namespace esp_panel::board;
//esp_expander::CH422G *expander;
static bool use_wifi = false;
static bool logging = true;
String dataMessage;
char timestamp[20] ="";
const char *ssid = "xxxxxx";
const char *pass = "yyyyyyyy";

// --- Battery ADC ---
#define BAT_ADC_PIN  6
#define BAT_ADC_MIN  1900   // Raw ADC value at 0%  — calibrate for your divider
#define BAT_ADC_MAX  2400   // Raw ADC value at 100%
// REAL TIME CLOCK MODULE
const char *timezone ="EST5EDT,M3.2.0,M11.1.0";//America/New_York
RTC_DS3231 rtc;
// LVGL tick  hardware timer at 1ms, independent of loop load
static esp_timer_handle_t lvgl_tick_timer = nullptr;
static void IRAM_ATTR lvgl_tick_cb(void*) { lv_tick_inc(1); }

lv_obj_t * obj;
lv_obj_t * time_label;
lv_obj_t * date_label;
lv_obj_t * wifi_icon_label;
lv_obj_t * batt_icon_label;
lv_obj_t * reading_label;

lv_obj_t *tF_label;
lv_obj_t *h_label;
lv_obj_t *p_label;
lv_obj_t *g_label;

lv_obj_t *chart;
lv_obj_t *chart1;
lv_chart_series_t *temp_series;
lv_chart_series_t *hum_series;
lv_chart_series_t *press_series;
lv_chart_series_t *gas_series;


// Temperature Sensor variables
float temp_data[200];
float hum_data[200];
float press_data[200];
float gas_data[200];
uint32_t time_data[200]; // optional: store timestamps

float temperature;
float pressure;
float humidity;
int readingID = 0;
int i =0;
int retry =0;

int minute=0;
int hour=9;
int day=1;
int month=12;
int year=2026;

#define SEALEVELPRESSURE_HPA (1013.25)
Adafruit_BME680 bme; // 

void sync_rtc_from_ntp(); // forward declaration
void start_wifi_connect() {
  WiFi.begin(ssid, pass);
  WiFi.setHostname("waveshare43test");

  lv_timer_handler(); 

  Serial.printf("[WIFI] Trying: %s\n", ssid);


    while (WiFi.status() != WL_CONNECTED && retry < 20) {
        lv_timer_handler();
        delay(500);
        Serial.print(".");
        retry++;
    }

    // Handle result
    
    if (WiFi.status() == WL_CONNECTED) {
        Serial.println("\n[WIFI] Connected");
        //lv_list_add_text(ui_wifi_list, "Connected!");
        sync_rtc_from_ntp(); // sync NTP  DS3231 (meme fonction que le boot)
    
        //lv_obj_set_style_text_color(btn, lv_palette_main(LV_PALETTE_GREEN), 0);
    } 

    else {
        Serial.println("\n[WIFI] Failed");
        //lv_list_add_text(ui_wifi_list, "Connection failed");
        //lv_list_add_text(ui_wifi_list, "Check your password");
    }
}

// Indique si le RTC DS3231 a ete trouve au boot (evite d'interroger un RTC absent)
static bool rtc_ok = false;

// Applique le fuseau horaire POSIX  appele une seule fois au boot et si l'user
// change le fuseau dans les reglages. Jamais dans le loop.
void apply_timezone() {
  setenv("TZ", timezone, 1);// set to:"America/New_York","EST5EDT,M3.2.0,M11.1.0"
  tzset();
  Serial.printf("[TZ] Applied: %s\n", timezone);
}

// Resynchronise le DS3231 via NTP si le WiFi est disponible.
// Appele au boot apres connexion WiFi, et periodiquement (1x/jour).
void sync_rtc_from_ntp() {
    if (WiFi.status() != WL_CONNECTED) return;

    configTzTime(timezone, "pool.ntp.org", "time.nist.gov");
    struct tm timeinfo;
    int retry = 0;
    while (!getLocalTime(&timeinfo) && retry < 10) {
        delay(500);
        retry++;
    }
    if (retry < 10) {
        time_t now_utc;
        time(&now_utc);
        struct tm utc_tm;
        gmtime_r(&now_utc, &utc_tm);
        rtc.adjust(DateTime(utc_tm.tm_year + 1900, utc_tm.tm_mon + 1, utc_tm.tm_mday,
                            utc_tm.tm_hour, utc_tm.tm_min, utc_tm.tm_sec));
        Serial.println("[NTP] DS3231 synced via NTP (UTC)");
    } else {
        Serial.println("[NTP] Timeout  RTC keeps its time");
    }
}

// --- fonction mise a jour donnees ---
void update_timestamp() {
  DateTime now = rtc.now();
  sprintf(timestamp, "%04d-%02d-%02d %02d:%02d:%02d",now.year(),
    now.month(), now.day(),now.hour(),now.minute(),now.second());
  Serial.print("Timestamp:  ");
  Serial.println(timestamp);
  
}


struct sensor_data{
  float tF=70;
  float h=50;
  float p=1013;
  float g=200;
};

sensor_data sdata;




void setup() {
  Serial.begin(115200);
  Wire.begin(8,9,100000uL);;
  

  String title = "LVGL BME680 Sensor with Clock";
  pinMode(BAT_ADC_PIN, INPUT);
  delay(1000);
     
    // --- RTC DS3231 ---
    rtc_ok = rtc.begin();
    if (!rtc_ok) {
        Serial.println("[RTC] DS3231 not found  clock disabled");
    } else {
        Serial.println("[RTC] DS3231 found");
    }
    if(rtc.lostPower()){
      Serial.println("RTClost ppower,setingthetime!");
      rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));

    }
// set up the bme680 sensor
  bool status2 = bme.begin(0x77,&Wire);  
  if (!status2) {
    Serial.println("Could not find a valid BME680 sensor, check wiring!");
    while (1);
  }

// Set up oversampling and filter initialization
  bme.setTemperatureOversampling(BME680_OS_8X);
  bme.setHumidityOversampling(BME680_OS_2X);
  bme.setPressureOversampling(BME680_OS_4X);
  bme.setIIRFilterSize(BME680_FILTER_SIZE_3);
  bme.setGasHeater(320, 150); // 320*C for 150 ms
  getReadings();
// Increment readingID on every new reading
  readingID++;
  apply_timezone();// set for newYork
  update_timestamp();

// set up the display and graphics
  
  Serial.println("Initializing board");
  Board *board = new Board();
  board->init();
  //BusI2C::configI2C_HostSkipInit() and io_expander between init and begin for board
  auto expander = static_cast<esp_expander::CH422G*>(board->getIO_Expander()->getBase());  
  expander->init();
  expander->begin();
  Serial.println("Set the IO0-7 pin to output mode.");
  expander->enableAllIO_Output();
  expander->digitalWrite(TP_RST , HIGH);
  expander->digitalWrite(LCD_RST , HIGH);
  expander->digitalWrite(LCD_BL , HIGH);
  // Use extended GPIO for SD card
  expander->digitalWrite(SD_CS, LOW);
  // Turn off backlight
  expander->digitalWrite(LCD_BL, LOW);
  // When USB_SEL is HIGH, it enables FSUSB42UMX chip and gpio19, gpio20 wired CAN_TX CAN_RX, and then don't use USB Function 
  expander->digitalWrite(USB_SEL, LOW);
  Serial.print( " expander handled now to spi snd SD ");
  //setup SD
  setup_SD();
#if LVGL_PORT_AVOID_TEARING_MODE
  auto lcd = board->getLCD();
  // When avoid tearing function is enabled, the frame buffer number should be set in the board driver
  lcd->configFrameBufferNumber(LVGL_PORT_DISP_BUFFER_NUM);
#if ESP_PANEL_DRIVERS_BUS_ENABLE_RGB && CONFIG_IDF_TARGET_ESP32S3
  auto lcd_bus = lcd->getBus();
  /**
     * As the anti-tearing feature typically consumes more PSRAM bandwidth, for the ESP32-S3, we need to utilize the
     * "bounce buffer" functionality to enhance the RGB data bandwidth.
     * This feature will consume `bounce_buffer_size * bytes_per_pixel * 2` of SRAM memory.
     */
  if (lcd_bus->getBasicAttributes().type == ESP_PANEL_BUS_TYPE_RGB) {
    static_cast<BusRGB *>(lcd_bus)->configRGB_BounceBufferSize(lcd->getFrameWidth() * 10);
  }
#endif
#endif
  assert(board->begin());

  Serial.println("Initializing LVGL");
  lvgl_port_init(board->getLCD(), board->getTouch());
  Serial.println("Creating UI");
  /* Lock the mutex due to the LVGL APIs are not thread-safe */
  lvgl_port_lock(-1);
  /**
     * Create the simple labels for reading,time,temperature,humidity, pressure, gas
      include status labels for panel,lvgl, wiki,
     */
     setup_nite_style();
     setup_labels();
     setup_charts();
   lvgl_port_unlock();
  //setup_home_screen();
  
  // create a task to periodically update the bme values
  lv_timer_t *timer =lv_timer_create(my_timer_cb,30000,NULL);

  /* Release the mutex */
  

}

void loop() {
  //delay(100);  //reading about every minute
  //Serial.println();
}

// a lv task to update the bme sensor values

void getReadings(){

  if (! bme.performReading()) {
    Serial.println("Failed to perform reading :(");
    return;
  }
 // 
  Serial.print(readingID);
  Serial.print("     Temperature = ");
  Serial.print(bme.temperature*1.8+32);
  Serial.println(" ℉ ");
  Serial.print("Pressure = ");
  Serial.print(bme.pressure / 100.0 + 18); // adjust to sea level and other minor fudge factors 
  Serial.print("  Humidity = ");
  Serial.print(bme.humidity);
  Serial.println(" %");
  Serial.print("Gas = ");
  Serial.print(bme.gas_resistance / 1000.0);
  Serial.println(" KOhms");
  // Serial.print("Approx. Altitude = ");
  //Serial.print(bme.readAltitude(SEALEVELPRESSURE_HPA));
  //Serial.println(" m");
  Serial.println();
  //delay(6000);

}
void setup_nite_style(){
    static lv_style_t style;
    lv_style_init(&style);
    lv_style_set_bg_color(&style, lv_palette_main(LV_PALETTE_AMBER));
    lv_style_set_border_color(&style, lv_palette_lighten(LV_PALETTE_GREEN, 3));
    lv_style_set_border_width(&style, 3);

    obj = lv_obj_create(lv_scr_act());
    lv_obj_add_style(obj, &style, 0);

    /*Overwrite the background color locally*/
    lv_obj_set_style_bg_color(obj, lv_palette_main(LV_PALETTE_AMBER), LV_PART_MAIN);
    lv_obj_set_size(obj, 800, 480);
    lv_obj_center(obj);

}
void setup_labels(){

  reading_label = lv_label_create(obj);
  lv_label_set_text(reading_label, "reading");
  lv_obj_set_style_text_font(reading_label, &lv_font_montserrat_16, 0);
  lv_obj_align(reading_label, LV_ALIGN_TOP_LEFT, 650, 10);

  tF_label = lv_label_create(obj);
  lv_label_set_text(tF_label, "Temperature degree F");
  lv_obj_set_style_text_color(tF_label, lv_color_hex(0x800000),
                            LV_PART_MAIN | LV_STATE_DEFAULT);
  lv_obj_set_style_text_font(tF_label, &lv_font_montserrat_20, 0);
  lv_obj_align(tF_label, LV_ALIGN_TOP_LEFT, 10, 100);

  h_label = lv_label_create(obj);
  lv_label_set_text(h_label, "Relative Humidity");
  lv_obj_set_style_text_color(h_label, lv_color_hex(0x000080),
                            LV_PART_MAIN | LV_STATE_DEFAULT);
  lv_obj_set_style_text_font(h_label, &lv_font_montserrat_20, 0);
  lv_obj_align(h_label, LV_ALIGN_TOP_LEFT, 10, 160);

  p_label = lv_label_create(obj);
  lv_label_set_text(p_label, "pressure hPa");
  lv_obj_set_style_text_color(p_label, lv_color_hex(0x008000),
                            LV_PART_MAIN | LV_STATE_DEFAULT);
  lv_obj_set_style_text_font(p_label, &lv_font_montserrat_20, 0);
  lv_obj_align(p_label, LV_ALIGN_TOP_LEFT, 10, 300);

  g_label = lv_label_create(obj);
  lv_label_set_text(g_label, "gas resistance");
  lv_obj_set_style_text_color(g_label, lv_color_hex(0x800080),
                            LV_PART_MAIN | LV_STATE_DEFAULT);
  lv_obj_set_style_text_font(g_label, &lv_font_montserrat_20, 0);
  lv_obj_align(g_label, LV_ALIGN_TOP_LEFT, 10, 400);

  lv_obj_t *label_2 = lv_label_create(obj);
  lv_label_set_text_fmt(
    label_2, "ESP32_Display_Panel (%d.%d.%d)",
    ESP_PANEL_VERSION_MAJOR, ESP_PANEL_VERSION_MINOR, ESP_PANEL_VERSION_PATCH);
  lv_obj_set_style_text_font(label_2, &lv_font_montserrat_16, 0);
  lv_obj_align(label_2, LV_ALIGN_OUT_BOTTOM_MID, 10, 10);
  
  lv_obj_t *label_3 = lv_label_create(obj);
  lv_label_set_text_fmt(label_3, "LVGL (%d.%d.%d)", LVGL_VERSION_MAJOR, LVGL_VERSION_MINOR, LVGL_VERSION_PATCH);
  lv_obj_set_style_text_font(label_3, &lv_font_montserrat_16, 0);
  lv_obj_align(label_3, LV_ALIGN_OUT_BOTTOM_MID, 10, 30);

  // time_label = lv_label_create(lv_scr_act());
  // lv_label_set_text_fmt(time_label, "time %d:%d ", hour,minute);
  // lv_obj_set_style_text_font(time_label, &lv_font_montserrat_16, 0);
  // lv_obj_align(time_label, LV_ALIGN_OUT_BOTTOM_MID, 600, 10);
 
  date_label = lv_label_create(obj);
  lv_label_set_text_fmt(date_label, timestamp);
  lv_obj_set_style_text_font(label_3, &lv_font_montserrat_16, 0);
  lv_obj_align(date_label,  LV_ALIGN_TOP_LEFT, 350, 10);

}

void setup_charts() {
  chart = lv_chart_create(obj);
  lv_obj_set_size(chart, 600, 200);
  lv_obj_align(chart, LV_ALIGN_TOP_LEFT, 120, 40);
  lv_chart_set_type(chart, LV_CHART_TYPE_LINE);
  lv_chart_set_point_count(chart, 200); // number of data points
  lv_chart_set_range(chart, LV_CHART_AXIS_PRIMARY_X, 0, 200);
  lv_chart_set_range(chart, LV_CHART_AXIS_PRIMARY_Y, 60, 90);
  lv_chart_set_range(chart, LV_CHART_AXIS_SECONDARY_Y, 40, 60);
  lv_obj_set_style_bg_color(chart, lv_color_make(0x20, 0x20, 0x20), LV_PART_MAIN | LV_STATE_DEFAULT);
  //lv_obj_add_event_cb(chart, draw_event_cb, LV_EVENT_DRAW_PART_BEGIN, NULL);

  /*Add ticks and label to every axis*/
  //lv_chart_set_axis_tick(chart, LV_CHART_AXIS_PRIMARY_X, 10, 5, 10, 1, true, 30);
  //lv_chart_set_axis_tick(chart, LV_CHART_AXIS_PRIMARY_X, 10, 5, 12, 3, true, 40);
  lv_chart_set_axis_tick(chart, LV_CHART_AXIS_PRIMARY_Y, 10, 5, 6, 2, true, 50);
  lv_chart_set_axis_tick(chart, LV_CHART_AXIS_SECONDARY_Y, 10, 5, 3, 4, true, 50);

lv_obj_t *y_title = lv_label_create(chart);
lv_label_set_text(y_title, "T and rH");
lv_obj_set_pos(y_title, LV_ALIGN_TOP_MID, 0); // above chart
lv_obj_set_style_text_color(y_title, lv_color_hex(0xaaaa00), LV_PART_MAIN);


  // Create two series: one for temperature, one for humidity
  temp_series = lv_chart_add_series(chart,lv_palette_main(LV_PALETTE_RED), LV_CHART_AXIS_PRIMARY_Y);
  hum_series = lv_chart_add_series(chart, lv_palette_main(LV_PALETTE_BLUE), LV_CHART_AXIS_SECONDARY_Y);

  chart1 = lv_chart_create(obj);
  lv_obj_set_size(chart1, 600, 200);
  lv_obj_align(chart1, LV_ALIGN_TOP_LEFT, 120, 240);
  lv_chart_set_type(chart1, LV_CHART_TYPE_LINE);
  lv_chart_set_point_count(chart1, 200); // number of data points
  lv_obj_set_style_bg_color(chart1, lv_color_make(0x20, 0x20, 0x20), LV_PART_MAIN | LV_STATE_DEFAULT);
  lv_chart_set_range(chart1, LV_CHART_AXIS_PRIMARY_Y,990, 1040);
  lv_chart_set_range(chart1, LV_CHART_AXIS_SECONDARY_Y, 0, 800);
  lv_chart_set_range(chart1, LV_CHART_AXIS_PRIMARY_X, 0, 200);
  lv_chart_set_axis_tick(chart1, LV_CHART_AXIS_PRIMARY_X, 8, 2, 10, 2, true, 40);
  lv_chart_set_axis_tick(chart1, LV_CHART_AXIS_PRIMARY_Y, 8, 5, 6, 2, true, 50);
  lv_chart_set_axis_tick(chart1, LV_CHART_AXIS_SECONDARY_Y, 8, 5, 3, 4, true, 50);

lv_obj_t *y_title1 = lv_label_create(chart1);
lv_label_set_text(y_title1, "P and Gas");
lv_obj_set_pos(y_title1, LV_ALIGN_TOP_MID, 0); // above chart
lv_obj_set_style_text_color(y_title1, lv_color_hex(0xaaaa00), LV_PART_MAIN);

// Example: X-axis title
lv_obj_t * x_title1= lv_label_create(chart1);
lv_label_set_text(x_title1, "Reading(ID#)");
lv_obj_align_to(x_title1, chart1, LV_ALIGN_BOTTOM_MID, 0, 0);
lv_obj_set_style_text_color(x_title1, lv_color_hex(0xaaaa00), LV_PART_MAIN);

  // Create two series: one for temperature, one for humidity
  press_series = lv_chart_add_series(chart1, lv_palette_main(LV_PALETTE_GREEN), LV_CHART_AXIS_PRIMARY_Y);
  gas_series = lv_chart_add_series(chart1, lv_palette_main(LV_PALETTE_PURPLE), LV_CHART_AXIS_SECONDARY_Y);
}


void my_timer_cb(lv_timer_t * timer) {
   update_timestamp();
  //update_time(true);
    // DateTime now = rtc.now();

    //  // Conversion UTC  heure locale (fuseau deja applique une fois au boot)
    // time_t utc_epoch = now.unixtime();
    // struct tm local_tm;
    // localtime_r(&utc_epoch, &local_tm);

    // int hour        = local_tm.tm_hour;
    // int minute      = local_tm.tm_min;
    // //int dayofweek    = local_tm.tm_wday;
    // int month_day    = local_tm.tm_mday;
    // int month        = local_tm.tm_mon + 1;
    // int year  = local_tm.tm_year;


  getReadings();
  sdata.tF = bme.temperature*1.8+32;
  sdata.h = bme.humidity;
  sdata.p= bme.pressure/100.0 + 17;
  sdata.g = bme.gas_resistance/1000.0;
  
  //append readings to SD file
  if(logging==true) logSDCard();
  
  //display values in labels or graphs

  lvgl_port_lock(-1);
  lv_label_set_text_fmt(tF_label, " %.2f ℉ ", sdata.tF);
  lv_label_set_text_fmt(h_label, " %.1f RelH", sdata.h);
  lv_label_set_text_fmt(p_label, " %.2f  hPa ", sdata.p);
  lv_label_set_text_fmt(g_label, " %.0f kohms", sdata.g);
  lv_label_set_text_fmt(reading_label, " %d ", readingID);
  //lv_label_set_text_fmt(time_label, "%02d:%02d", hour, minute);
  lv_label_set_text_fmt(date_label, "Timestamp:  %s ", timestamp);
  lvgl_port_unlock();

//convert scale data for integer plots and append data to graph


temp_data[i] = sdata.tF;
hum_data[i] = sdata.h;
press_data[i]= sdata.p;
gas_data[i]= sdata.g;
time_data[i] = i; // seconds since start


// Update chart
lv_chart_set_next_value(chart, temp_series, temp_data[i]);
lv_chart_set_next_value(chart, hum_series, hum_data[i]);
lv_chart_set_next_value(chart1, press_series, press_data[i]);
lv_chart_set_next_value(chart1, gas_series, gas_data[i]);
i++;
if(i>199) i=0;  // causes plotsto wrap
  readingID++;
}

void logSDCard() {
  dataMessage = String(readingID) + "," + timestamp + "," + 
                String(sdata.tF) + "," + String(sdata.p) + "," + String(sdata.h) +
                 "," + String(sdata.g)  +  "\r\n";
  Serial.print("Save data: ");
  Serial.println(dataMessage);
  appendFile(SD, "/data.txt", dataMessage.c_str());
}
void setup_SD(){


    // Initialize SPI
    SPI.setHwCs(false);
    SPI.begin(SD_CLK, SD_MISO, SD_MOSI, SD_SS);
    if (!SD.begin(SD_SS)) {
        Serial.println("Card Mount Failed"); // SD card mounting failed
        return;
    }
    uint8_t cardType = SD.cardType();

    if (cardType == CARD_NONE) {
        Serial.println("No SD card attached"); // No SD card connected
        return;
    }

    Serial.print("SD Card Type: "); // SD card type
    if (cardType == CARD_MMC) {
        Serial.println("MMC");
    } else if (cardType == CARD_SD) {
        Serial.println("SDSC");
    } else if (cardType == CARD_SDHC) {
        Serial.println("SDHC");
    } else {
        Serial.println("UNKNOWN"); // Unknown Type
    }
    uint64_t cardSize = SD.cardSize() / (1024 * 1024);
    Serial.printf("SD Card Size: %lluMB\n", cardSize); // SD card size
    


  // If the data.txt file doesn't exist
  // Create a file on the SD card and write the data labels
  File file = SD.open("/data.txt");
  if(!file) {
    Serial.println("File doens't exist");
    Serial.println("Creating file...");
    writeFile(SD, "/data.txt", "Reading ID, Date, Temperature, Pressure, Humidity,GasOhms \r\n");
  }
  else {
    Serial.println("File already exists");  
  }
  file.close();

}
