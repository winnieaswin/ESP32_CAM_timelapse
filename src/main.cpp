#include "esp_camera.h"
#include <WiFi.h>
#include "Arduino.h"
// Time
#include "time.h"
#include "lwip/err.h"
#include "lwip/apps/sntp.h"
// my NTP time
#include <NTPClient.h>

// MicroSD
#include "driver/sdmmc_host.h"
#include "driver/sdmmc_defs.h"
#include "sdmmc_cmd.h"
#include "esp_vfs_fat.h"

#include "soc/soc.h"          // Disable brownour problems
#include "soc/rtc_cntl_reg.h" // Disable brownour problems

#include <WiFiClient.h>      //ftp client
#include <ESP32_FTPClient.h> //ftp client

//html
#include <ESPAsyncWebServer.h>
#include <SPIFFS.h>
#include <FS.h>

//deepsleep
#define uS_TO_S_FACTOR 1000000 //Conversion factor for micro seconds to seconds
#define TIME_TO_SLEEP 20       //Time ESP32 will go to sleep (in seconds)

//BLE
// #include "BluetoothSerial.h"
// BluetoothSerial SerialBT;

RTC_DATA_ATTR int timeLapseStatus = 0; //no used

// Edit ssid, password, capture_interval:
const char *ssid = "CLV";
const char *password = "Pi@Riya*1";
const char *hostname = "volume";
int capture_interval = 5000; // microseconds between captures
//

long current_millis;
long last_capture_millis = 0;
static esp_err_t cam_err;
static esp_err_t card_err;
char strftime_buf[64];
int file_number = 0;
bool internet_connected = false;
struct tm timeinfo;
time_t now;

//variable for timelapse webserver
const char *PARAM_numberOfShot = "numberOfShot";
const char *PARAM_intervalShot = "intervalShot";
const char *PARAM_timeBetween = "timeBetween";
const char *PARAM_nbShotDuringEvent = "nbShotDuringEvent";
const char *PARAM_timeStartDeepSleep = "timeStartDeepSleep";
const char *PARAM_timeStopDeepSleep = "timeStopDeepSleep";
const char *PARAM_activedDeepSleep = "activedDeepSleep";

//variable for camera setting webserver
const char *PARAM_setQuality = "setQuality";             // 10 to 63 low is better
const char *PARAM_setBrightness = "setBrightness";       //-2 to 2
const char *PARAM_setContrast = "setContrast";           //-2 to 2
const char *PARAM_setSaturation = "setSaturation";       //-2 to 2
const char *PARAM_setSpecialEffect = "setSpecialEffect"; //0 – No Effect, 1 – Negative, 2 – Grayscale
//, 3 – Red Tint, 4 – Green Tint, 5 – Blue Tint, 6 – Sepia
const char *PARAM_setWhiteball = "setWhiteball";      //0 – disable 1 – enable
const char *PARAM_setWbMode = "setWbMode";             // 0 – Auto,1 – Sunny,2 – Cloudy,3 – Office,4 – Home
const char *PARAM_setExposureCtrl = "setExposureCtrl"; //0 – disable 1 – enable
const char *PARAM_setLenc = "setLenc";                 // Set lens correction 	0 – disable 1 – enable

//var numberOfShot
String S_numberOfShot;
int Int_numberOfShot;
RTC_DATA_ATTR int remain_numberOfShot = 0;
//var intervalShot
String S_intervalShot;
RTC_DATA_ATTR int Int_intervalShot;
int Int_timeWindows = 2;
//var timeBetweenShot
String S_timeBetweenShot;
RTC_DATA_ATTR int Int_timeBetweenShot;
//var nbShotDuringEvent
String S_nbShotDuringEvent;
int Int_nbShotDuringEvent;
int remain_nbShotDuringEvent;
// time DeepSleep
String S_timeStartDeepSleep;
char C_timeStartDeepSleep[10];
String S_timeStartDeepSleepHour[10];
char C_timeStartDeepSleepHour[10];
String S_timeStartDeepSleepMin[10];
char C_timeStartDeepSleepMin[10];

String S_timeStopDeepSleep;
char C_timeStopDeepSleep[10];
String S_timeStopDeepSleepHour[10];
char C_timeStopDeepSleepHour[10];
String S_timeStopDeepSleepMin[10];
char C_timeStopDeepSleepMin[10];

String S_remainTimeInMin, S_remainTimeInHour;

String S_timeNowHour, S_timeNowMin;
unsigned int Int_timeStartDeepSleepHour, Int_timeStartDeepSleepMin, Int_timeStartDeepSleepTotalMin;
unsigned int Int_timeStopDeepSleepHour, Int_timeStopDeepSleepMin, Int_timeStopDeepSleepTotalMin;
unsigned int Int_timeDeepSleepTotalMin;
unsigned int Int_timeNowHour, Int_timeNowMin;
RTC_DATA_ATTR int calcule_timeDeepSleep;
//value for CAM setting 
int Int_setQuality, Int_setBrightness, Int_setContrast, Int_setSaturation, Int_setSpecialEffect, Int_setExposureCtrl;
int Int_setWhiteball,Int_setWbMode,Int_setLenc;

//status
String captureStatus;
String timelapseStatus;
int Int_activedDeepSleep;

RTC_DATA_ATTR int deepSleep_en = 0; //no used
RTC_DATA_ATTR boolean timeLapsePhoto = false;

//my time
// int day, hours, minutes, seconds, year, month, date, minuteSave;
// WiFiUDP ntpUDP;
// NTPClient timeClient(ntpUDP, "0.pool.ntp.org", 25200, 0);
const char *ntpServer = "pool.ntp.org";
const long gmtOffset_sec = 25200;
const int daylightOffset_sec = 0;

// Create AsyncWebServer object on port 80
AsyncWebServer server(80);

//restart status photo
boolean takeNewPhoto = false;
//boolean timeLapsePhoto = false;

// Photo File Name to save in SPIFFS
#define FILE_PHOTO "/photo.jpg"

// CAMERA_MODEL_AI_THINKER
#define PWDN_GPIO_NUM 32
#define RESET_GPIO_NUM -1
#define XCLK_GPIO_NUM 0
#define SIOD_GPIO_NUM 26
#define SIOC_GPIO_NUM 27
#define Y9_GPIO_NUM 35
#define Y8_GPIO_NUM 34
#define Y7_GPIO_NUM 39
#define Y6_GPIO_NUM 36
#define Y5_GPIO_NUM 21
#define Y4_GPIO_NUM 19
#define Y3_GPIO_NUM 18
#define Y2_GPIO_NUM 5
#define VSYNC_GPIO_NUM 25
#define HREF_GPIO_NUM 23
#define PCLK_GPIO_NUM 22

char ftp_server[] = "192.168.0.50";  //ftp setting
char ftp_user[] = "winnieaswin";    //ftp setting
char ftp_pass[] = "Pi@Riya*1";      //ftp setting
char ftp_folder[] = "surveillance/esp32"; //ftp folder setting
String pic_name = "";

ESP32_FTPClient ftp(ftp_server, ftp_user, ftp_pass);

bool init_wifi();
void init_time();
void init_server();
String readFile(fs::FS &fs, const char *path);
void writeFile(fs::FS &fs, const char *path, const char *message);
void scheduleDeepSleep();
void settingCam();

static esp_err_t init_sdcard();

void IRAM_ATTR resetModule()
{
  ets_printf("reboot\n");
  esp_restart();
}
void setup()
{
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0); //disable brownout detector
  Serial.begin(115200);
  // SerialBT.begin("ESP32test"); //Bluetooth device name
  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  config.pin_sscb_sda = SIOD_GPIO_NUM;
  config.pin_sscb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;
  //init with high specs to pre-allocate larger buffers
  if (psramFound())
  {
    config.frame_size = FRAMESIZE_UXGA;
    config.jpeg_quality = 10;
    config.fb_count = 2;
  }
  else
  {
    config.frame_size = FRAMESIZE_SVGA;
    config.jpeg_quality = 12;
    config.fb_count = 1;
  }

  // camera init
  cam_err = esp_camera_init(&config);
  if (cam_err != ESP_OK)
  {
    Serial.printf("Camera init failed with error 0x%x", cam_err);
    return;
  }
  sensor_t *s = esp_camera_sensor_get();
  s->set_quality(s, 10);                   // 10 to 63 low is better
  s->set_brightness(s, 0);                 // -2 to 2
  s->set_contrast(s, 0);                   // -2 to 2
  s->set_saturation(s, 0);                 // -2 to 2
  s->set_special_effect(s, 0);             // 0 to 6 (0 - No Effect, 1 - Negative, 2 - Grayscale, 3 - Red Tint, 4 - Green Tint, 5 - Blue Tint, 6 - Sepia)
  s->set_whitebal(s, 1);                   // 0 = disable , 1 = enable
  s->set_awb_gain(s, 1);                   // 0 = disable , 1 = enable
  s->set_wb_mode(s, 0);                    // 0 to 4 - if awb_gain enabled (0 - Auto, 1 - Sunny, 2 - Cloudy, 3 - Office, 4 - Home)
  s->set_exposure_ctrl(s, 1);              // 0 = disable , 1 = enable
  s->set_aec2(s, 0);                       // 0 = disable , 1 = enable
  s->set_ae_level(s, 0);                   // -2 to 2
  s->set_aec_value(s, 300);                // 0 to 1200
  s->set_gain_ctrl(s, 1);                  // 0 = disable , 1 = enable
  s->set_agc_gain(s, 0);                   // 0 to 30
  s->set_gainceiling(s, (gainceiling_t)0); // 0 to 6
  s->set_bpc(s, 0);                        // 0 = disable , 1 = enable
  s->set_wpc(s, 1);                        // 0 = disable , 1 = enable
  s->set_raw_gma(s, 1);                    // 0 = disable , 1 = enable
  s->set_lenc(s, 1);                       // 0 = disable , 1 = enable
  s->set_hmirror(s, 0);                    // 0 = disable , 1 = enable
  s->set_vflip(s, 0);                      // 0 = disable , 1 = enable
  s->set_dcw(s, 1);                        // 0 = disable , 1 = enable
  s->set_colorbar(s, 0);                   // 0 = disable , 1 = enable

  if (init_wifi())
  { // Connected to WiFi
    internet_connected = true;
    Serial.println("Internet connected");
    // Print ESP32 Local IP Address
    Serial.println(WiFi.localIP());
    init_time();
    time(&now);
    // setenv("TZ", "GMT0BST,M3.5.0/01,M10.5.0/02", 1);
    // tzset();
  }
  // timeClient.begin();
  //check SPIFFS
  if (!SPIFFS.begin(true))
  {
    Serial.println("An Error has occurred while mounting SPIFFS");
    ESP.restart();
  }
  else
  {
    delay(500);
    Serial.println("SPIFFS mounted successfully");
  }

  // SD camera init
  card_err = init_sdcard();
  if (card_err != ESP_OK)
  {
    Serial.printf("SD Card init failed with error 0x%x", card_err);
    esp_restart();
    return;
  }

  init_server();
  //Reload setting after boot
  S_nbShotDuringEvent = readFile(SPIFFS, "/nbShotDuringEvent.txt");
  Int_nbShotDuringEvent = S_nbShotDuringEvent.toInt();
  remain_nbShotDuringEvent = Int_nbShotDuringEvent;
}

//SPIFFS read & write
String readFile(fs::FS &fs, const char *path)
{
  Serial.printf("Reading file: %s\r\n", path);
  File file = fs.open(path, "r");
  if (!file || file.isDirectory())
  {
    Serial.println("- empty file or failed to open file");
    return String();
  }
  Serial.println("- read from file:");
  String fileContent;
  while (file.available())
  {
    fileContent += String((char)file.read());
  }
  Serial.println(fileContent);
  return fileContent;
}

void writeFile(fs::FS &fs, const char *path, const char *message)
{
  Serial.printf("Writing file: %s\r\n", path);
  File file = fs.open(path, "w");
  if (!file)
  {
    Serial.println("- failed to open file for writing");
    return;
  }
  if (file.print(message))
  {
    Serial.println("- file written");
  }
  else
  {
    Serial.println("- write failed");
  }
}
//SPIFFS read & write

//Processor read back to value on website
String processor(const String &var)
{

  if (var == "numberOfShot")
  {
    return readFile(SPIFFS, "/numberOfShot.txt");
  }
  else if (var == "intervalShot")
  {
    return readFile(SPIFFS, "/intervalShot.txt");
  }
  else if (var == "timeBetween")
  {
    return readFile(SPIFFS, "/timeBetween.txt");
  }
  else if (var == "nbShotDuringEvent")
  {
    return readFile(SPIFFS, "/nbShotDuringEvent.txt");
  }
  else if (var == "remain_shot")
  {
    char i[5];
    return itoa(remain_numberOfShot, i, 10);
  }
  else if (var == "remain_nbShotDuringEvent")
  {
    return readFile(SPIFFS, "/remain_nbShotDuringEvent.txt");
  }
  else if (var == "STATE")
  {
    if (remain_numberOfShot)
    {
      timelapseStatus = "Actived";
    }
    else
    {
      timelapseStatus = "Desactived";
    }
    return timelapseStatus;
  }
  else if (var == "timeStartDeepSleep")
  {
    return readFile(SPIFFS, "/timeStartDeepSleep.txt");
  }
  else if (var == "timeStopDeepSleep")
  {
    return readFile(SPIFFS, "/timeStopDeepSleep.txt");
  }
  else if (var == "timeNow")
  {
    time(&now);
    localtime_r(&now, &timeinfo);
    strftime(strftime_buf, sizeof(strftime_buf), "%F_%H_%M_%S", &timeinfo);
    return String(strftime_buf);
  }
  else if (var == "activedDeepSleep")
  {
    return readFile(SPIFFS, "/activedDeepSleep.txt");
  }
  // configuration for CAM
  else if (var == "setQuality")
  {
    return readFile(SPIFFS, "/setQuality.txt");
  }
  else if (var == "setBrightness")
  {
    return readFile(SPIFFS, "/setBrightness.txt");
  }
  else if (var == "setContrast")
  {
    return readFile(SPIFFS, "/setContrast.txt");
  }
  else if (var == "setSaturation")
  {
    return readFile(SPIFFS, "/setSaturation.txt");
  }
  else if (var == "setSpecialEffect")
  {
    return readFile(SPIFFS, "/setSpecialEffect.txt");
  }
  else if (var == "setWhiteball")
  {
    return readFile(SPIFFS, "/setWhiteball.txt");
  }
  else if (var == "setWbMode")
  {
    return readFile(SPIFFS, "/setWbMode.txt");
  }
  else if (var == "setExposureCtrl")
  {
    return readFile(SPIFFS, "/setExposureCtrl.txt");
  }
  else if (var == "setLenc")
  {
    return readFile(SPIFFS, "/setLenc.txt");
  }

  return String();
}

String capture_on()
{
  takeNewPhoto = true;
  captureStatus = "ON";
  Serial.println("captureStatus : On");
  return captureStatus;
}
String remain_shot() //display remain shot
{
  File rd_numberOfShot = SPIFFS.open("/numberOfShot.txt", "r");
  S_numberOfShot = rd_numberOfShot.readString();
  return S_numberOfShot;
}

void init_server()
{
  File file = SPIFFS.open("/index.html", "r");
  if (!file)
  {
    Serial.println("file open failed");
  }
  // Route for root / web page
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send(SPIFFS, "/index.html", String(), false, processor);
    //scheduleDeepSleep();
  });
  server.on("/capture", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send(SPIFFS, "/index.html", capture_on().c_str(), false, processor);
  });

  server.on("/saved-photo", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send(SPIFFS, FILE_PHOTO, "image/jpg", false);
  });
  server.on("/startTimeLapse", HTTP_GET, [](AsyncWebServerRequest *request) {
    //Read Number of shot in total and save in remain_number of shot
    timeLapsePhoto = true;
    S_numberOfShot = readFile(SPIFFS, "/numberOfShot.txt");
    Int_numberOfShot = S_numberOfShot.toInt();
    remain_numberOfShot = Int_numberOfShot;
    // Serial.print("Number of shot Integer : ");
    // Serial.println(remain_numberOfShot);

    //Read Interval time in min :
    S_intervalShot = readFile(SPIFFS, "/intervalShot.txt");
    Int_intervalShot = S_intervalShot.toInt();

    //Read Time between shot in second
    S_timeBetweenShot = readFile(SPIFFS, "/timeBetween.txt");
    Int_timeBetweenShot = S_timeBetweenShot.toInt();
    // Serial.print("Time between shot : ");
    // Serial.println(Int_timeBetweenShot);
    //Read Number shot during event
    S_nbShotDuringEvent = readFile(SPIFFS, "/nbShotDuringEvent.txt");
    Int_nbShotDuringEvent = S_nbShotDuringEvent.toInt();
    remain_nbShotDuringEvent = Int_nbShotDuringEvent;
    //read time start deep Sleep

    //refesh remain shot data
    request->send(SPIFFS, "/index.html", remain_shot().c_str(), false, processor);
  });
  server.on("/stopTimeLapse", HTTP_GET, [](AsyncWebServerRequest *request) {
    timeLapsePhoto = false;
    remain_numberOfShot = 0;
    remain_nbShotDuringEvent = 0;
    request->send(SPIFFS, "/index.html", String(), false, processor);
  });
  server.on("/reset", HTTP_GET, [](AsyncWebServerRequest *request) {
    ESP.restart();
  });

  // Send a GET request to <ESP_IP>/get?input1=<inputMessage>
  server.on("/get", HTTP_GET, [](AsyncWebServerRequest *request) {
    String inputMessage;
    // String inputParam; //no used
    // GET timeBetween value on <ESP_IP>/get?timeBetween=<inputMessage>
    if (request->hasParam(PARAM_numberOfShot))
    {
      inputMessage = request->getParam(PARAM_numberOfShot)->value();
      writeFile(SPIFFS, "/numberOfShot.txt", inputMessage.c_str());
    }
    else if (request->hasParam(PARAM_intervalShot))
    {
      inputMessage = request->getParam(PARAM_intervalShot)->value();
      writeFile(SPIFFS, "/intervalShot.txt", inputMessage.c_str());
    }
    else if (request->hasParam(PARAM_timeBetween))
    {
      inputMessage = request->getParam(PARAM_timeBetween)->value();
      writeFile(SPIFFS, "/timeBetween.txt", inputMessage.c_str());
    }
    else if (request->hasParam(PARAM_nbShotDuringEvent))
    {
      inputMessage = request->getParam(PARAM_nbShotDuringEvent)->value();
      writeFile(SPIFFS, "/nbShotDuringEvent.txt", inputMessage.c_str());
    }
    else if (request->hasParam(PARAM_timeStartDeepSleep))
    {
      inputMessage = request->getParam(PARAM_timeStartDeepSleep)->value();
      writeFile(SPIFFS, "/timeStartDeepSleep.txt", inputMessage.c_str());
    }
    else if (request->hasParam(PARAM_timeStopDeepSleep))
    {
      inputMessage = request->getParam(PARAM_timeStopDeepSleep)->value();
      writeFile(SPIFFS, "/timeStopDeepSleep.txt", inputMessage.c_str());
    }
    else if (request->hasParam(PARAM_activedDeepSleep))
    {
      inputMessage = request->getParam(PARAM_activedDeepSleep)->value();
      writeFile(SPIFFS, "/activedDeepSleep.txt", inputMessage.c_str());
    }
    else if (request->hasParam(PARAM_setQuality))
    {
      inputMessage = request->getParam(PARAM_setQuality)->value();
      writeFile(SPIFFS, "/setQuality.txt", inputMessage.c_str());
    }
    else if (request->hasParam(PARAM_setBrightness))
    {
      inputMessage = request->getParam(PARAM_setBrightness)->value();
      writeFile(SPIFFS, "/setBrightness.txt", inputMessage.c_str());
    }
    else if (request->hasParam(PARAM_setContrast))
    {
      inputMessage = request->getParam(PARAM_setContrast)->value();
      writeFile(SPIFFS, "/setContrast.txt", inputMessage.c_str());
    }
    else if (request->hasParam(PARAM_setSaturation))
    {
      inputMessage = request->getParam(PARAM_setSaturation)->value();
      writeFile(SPIFFS, "/setSaturation.txt", inputMessage.c_str());
    }
    else if (request->hasParam(PARAM_setSpecialEffect))
    {
      inputMessage = request->getParam(PARAM_setSpecialEffect)->value();
      writeFile(SPIFFS, "/setSpecialEffect.txt", inputMessage.c_str());
    }
    else if (request->hasParam(PARAM_setWhiteball))
    {
      inputMessage = request->getParam(PARAM_setWhiteball)->value();
      writeFile(SPIFFS, "/setWhiteball.txt", inputMessage.c_str());
    }
    else if (request->hasParam(PARAM_setWbMode))
    {
      inputMessage = request->getParam(PARAM_setWbMode)->value();
      writeFile(SPIFFS, "/setWbMode.txt", inputMessage.c_str());
    }
    else if (request->hasParam(PARAM_setExposureCtrl))
    {
      inputMessage = request->getParam(PARAM_setExposureCtrl)->value();
      writeFile(SPIFFS, "/setExposureCtrl.txt", inputMessage.c_str());
    }
    else if (request->hasParam(PARAM_setLenc))
    {
      inputMessage = request->getParam(PARAM_setLenc)->value();
      writeFile(SPIFFS, "/setLenc.txt", inputMessage.c_str());
    }

    else
    {
      inputMessage = "No message sent";
    }
    request->send(200, "text/text", inputMessage);
  });
  server.begin();
}

bool init_wifi()
{
  int connAttempts = 0;
  Serial.println("\r\nConnecting to: " + String(ssid));
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED)
  {
    delay(2000);
    Serial.print(".");
    if (connAttempts > 10)
      return false;
    connAttempts++;
  }
  return true;
}

void init_time()
{
  struct tm timeinfo;
  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
  if (!getLocalTime(&timeinfo))
  {
    Serial.println("Failed to obtain time");
    return;
  }
  Serial.println(&timeinfo, "%A, %B %d %Y %H:%M:%S");
  // wait for time to be set
  time_t now = 0;
  timeinfo = {0};
  int retry = 0;
  const int retry_count = 10;
  while (timeinfo.tm_year < (2016 - 1900) && ++retry < retry_count)
  {
    Serial.printf("Waiting for system time to be set... (%d/%d)\n", retry, retry_count);
    delay(2000);
    time(&now);
    localtime_r(&now, &timeinfo);
  }
}

static esp_err_t init_sdcard()
{
  esp_err_t ret = ESP_FAIL;

  sdmmc_host_t host = SDMMC_HOST_DEFAULT();
  sdmmc_slot_config_t slot_config = SDMMC_SLOT_CONFIG_DEFAULT();
  // 1-bit mode is most compatible on ESP32-CAM
  slot_config.width = 1;
  slot_config.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;


  esp_vfs_fat_sdmmc_mount_config_t mount_config = {
    .format_if_mount_failed = false,
    .max_files = 1,
  };

  sdmmc_card_t *card = nullptr;

  Serial.println("Mounting SD card...");
  ret = esp_vfs_fat_sdmmc_mount("/sdcard", &host, &slot_config, &mount_config, &card);

  if (ret == ESP_OK) {
    Serial.println("SD card mount successfully!");
  } else {
    Serial.printf("Failed to mount SD card VFAT filesystem. Error: %s\n", esp_err_to_name(ret));
  }

  return ret;
}

// ---------- Helper: upload buffer to FTP ----------
static bool ftp_upload_buf(const uint8_t *data, size_t len, const char *remoteName)
{
  if (!data || len == 0 || !remoteName || remoteName[0] == '\0') return false;

  // Defensive: remoteName must NOT start with "/" (we already ChangeWorkDir)
  if (remoteName[0] == '/') {
    Serial.println("FTP remoteName must not start with '/'.");
    return false;
  }

  Serial.println("FTP: opening connection...");
  ftp.OpenConnection();

  Serial.print("FTP: CWD to: ");
  Serial.println(ftp_folder);
  ftp.ChangeWorkDir(ftp_folder);

  ftp.InitFile("Type I"); // binary

  Serial.print("FTP: creating remote file: ");
  Serial.println(remoteName);

  // Some ESP32_FTPClient forks don't return status here; we rely on serial log.
  ftp.NewFile(remoteName);

  Serial.println("FTP: sending data...");
  ftp.WriteData((unsigned char*)data, len);

  ftp.CloseFile();
  ftp.CloseConnection();

  Serial.println("FTP: upload done");
  return true;
}

// ---------- Save to SD + upload (numbered) ----------
static esp_err_t save_photo_numbered()
{
  file_number++;

  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("Camera capture failed");
    return ESP_FAIL;
  }

  // Local SD filename
  char localPath[64];
  snprintf(localPath, sizeof(localPath), "/sdcard/capture_%d.jpg", file_number);

  Serial.print("Saving to SD: ");
  Serial.println(localPath);

  FILE *file = fopen(localPath, "wb");
  if (!file) {
    Serial.println("Could not open SD file for writing");
    esp_camera_fb_return(fb);
    return ESP_FAIL;
  }

  size_t written = fwrite(fb->buf, 1, fb->len, file);
  fclose(file);

  if (written != fb->len) {
    Serial.println("SD write incomplete");
    esp_camera_fb_return(fb);
    return ESP_FAIL;
  }

  // Remote FTP filename (NO /sdcard, NO leading '/')
  char remoteName[64];
  snprintf(remoteName, sizeof(remoteName), "capture_%d.jpg", file_number);

  // Upload to FTP (only if you want)
  bool ok = ftp_upload_buf(fb->buf, fb->len, remoteName);
  if (!ok) Serial.println("FTP upload failed");

  esp_camera_fb_return(fb);
  return ok ? ESP_OK : ESP_FAIL;
}

// ---------- Save to SD + upload (dated) ----------
static esp_err_t save_photo_dated()
{
  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("Camera capture failed");
    return ESP_FAIL;
  }

  time(&now);
  localtime_r(&now, &timeinfo);

  char ts[32];
  strftime(ts, sizeof(ts), "%F_%H_%M_%S", &timeinfo);

  // Local SD filename
  char localPath[96];
  snprintf(localPath, sizeof(localPath), "/sdcard/capture_%s.jpg", ts);

  Serial.print("Saving to SD: ");
  Serial.println(localPath);

  FILE *file = fopen(localPath, "wb");
  if (!file) {
    Serial.println("Could not open SD file for writing");
    esp_camera_fb_return(fb);
    return ESP_FAIL;
  }

  size_t written = fwrite(fb->buf, 1, fb->len, file);
  fclose(file);

  if (written != fb->len) {
    Serial.println("SD write incomplete");
    esp_camera_fb_return(fb);
    return ESP_FAIL;
  }

  // Remote FTP filename (relative)
  char remoteName[96];
  snprintf(remoteName, sizeof(remoteName), "picture%s.jpg", ts);

  bool ok = ftp_upload_buf(fb->buf, fb->len, remoteName);
  if (!ok) Serial.println("FTP upload failed");

  esp_camera_fb_return(fb);
  return ok ? ESP_OK : ESP_FAIL;
}

void save_photo()
{
  time(&now);
  localtime_r(&now, &timeinfo);
  if (timeinfo.tm_year < (2016 - 1900) || internet_connected == false)
  {                        // if no internet or time not set
    save_photo_numbered(); // filenames in numbered order
  }
  else
  {
    save_photo_dated(); // filenames with date and time
  }
}

// Check if photo capture was successful
bool checkPhoto(fs::FS &fs)
{
  File f_pic = fs.open(FILE_PHOTO);
  unsigned int pic_sz = f_pic.size();
  return (pic_sz > 100);
}

// Capture Photo and Save it to SPIFFS
void capturePhotoSaveSpiffs(void)
{
  camera_fb_t *fb = NULL; // pointer
  bool ok = 0;            // Boolean indicating if the picture has been taken correctly
  do
  {
    // Take a photo with the camera
    Serial.println("Taking a photo...");
    fb = esp_camera_fb_get();
    if (!fb)
    {
      Serial.println("Camera capture failed");
      return;
    }
    // Photo file name
    Serial.printf("Picture file name: %s\n", FILE_PHOTO);
    File file = SPIFFS.open(FILE_PHOTO, FILE_WRITE);
    // Insert the data in the photo file
    if (!file)
    {
      Serial.println("Failed to open file in writing mode");
    }
    else
    {
      file.write(fb->buf, fb->len); // payload (image), payload length
      Serial.print("The picture has been saved in ");
      Serial.print(FILE_PHOTO);
      Serial.print(" - Size: ");
      Serial.print(file.size());
      Serial.println(" bytes");
    }
    // Close the file
    file.close();
    esp_camera_fb_return(fb);

    // check if file has been correctly saved in SPIFFS
    ok = checkPhoto(SPIFFS);
  } while (!ok);
}
void scheduleDeepSleep()
{
  //read time from SPIFFS
  S_timeStartDeepSleep = readFile(SPIFFS, "/timeStartDeepSleep.txt");
  S_timeStartDeepSleep.toCharArray(C_timeStartDeepSleep, 10);
  sprintf(C_timeStartDeepSleepHour, "%c%c", C_timeStartDeepSleep[0], C_timeStartDeepSleep[1]);
  Int_timeStartDeepSleepHour = atoi(C_timeStartDeepSleepHour);
  sprintf(C_timeStartDeepSleepMin, "%c%c", C_timeStartDeepSleep[3], C_timeStartDeepSleep[4]);
  Int_timeStartDeepSleepMin = atoi(C_timeStartDeepSleepMin);

  S_timeStopDeepSleep = readFile(SPIFFS, "/timeStopDeepSleep.txt");
  Int_timeStopDeepSleepHour = S_timeStopDeepSleep.toInt();
  Serial.print("Int_timeStopDeepSleepHour: ");
  Serial.println(Int_timeStopDeepSleepHour);
  //read Status Deepsleep
  Int_activedDeepSleep = readFile(SPIFFS, "/activedDeepSleep.txt").toInt();
  //

  //calculation remain in minute
  // S_remainTimeInMin = String(Int_timeDeepSleepTotalMin%60);
  // S_remainTimeInHour = String((Int_timeDeepSleepTotalMin - (Int_timeDeepSleepTotalMin%60))/60);
  time(&now);
  localtime_r(&now, &timeinfo);
  //read time from sntp
  S_timeNowHour = String(timeinfo.tm_hour);
  Int_timeNowHour = S_timeNowHour.toInt();
  S_timeNowMin = String(timeinfo.tm_min);
  Int_timeNowMin = S_timeNowMin.toInt();

  //
  //check
  if (Int_activedDeepSleep == 1 )
  {
    Serial.println("DeepSleep Actived :" + Int_activedDeepSleep);
    if (Int_timeStartDeepSleepHour == Int_timeNowHour)
    {
      Serial.println("Read end scheduleDeepSleep");
      if ((Int_timeNowMin >= Int_timeStartDeepSleepMin) && (Int_timeNowMin <= (Int_timeStartDeepSleepMin + Int_timeWindows + Int_intervalShot)))
      {
        Serial.println("Minute compare ok");
        esp_sleep_enable_timer_wakeup(Int_timeStopDeepSleepHour * 3600 * uS_TO_S_FACTOR);
        Serial.print("Deesleep after timelapse in hour for : ");
        Serial.println(Int_timeStopDeepSleepHour);
        delay(10);
        esp_deep_sleep_start();
      }
    }
  }
}

void settingCam()
{
  sensor_t *s = esp_camera_sensor_get();
  s->set_quality(s, readFile(SPIFFS, "/setQuality.txt").toInt());
  s->set_brightness(s, readFile(SPIFFS, "/setBrightness.txt").toInt());
  s->set_contrast(s, readFile(SPIFFS, "/setContrast.txt").toInt());                   
  s->set_saturation(s, readFile(SPIFFS, "/setSaturation.txt").toInt());                 
  s->set_special_effect(s, readFile(SPIFFS, "/setSpecialEffect.txt").toInt());             
  s->set_whitebal(s, readFile(SPIFFS, "/setWhiteball.txt").toInt()); 
  s->set_wb_mode(s,readFile(SPIFFS, "/setWbMode.txt").toInt());
  s->set_exposure_ctrl(s, readFile(SPIFFS, "/setExposureCtrl.txt").toInt()); 
  s->set_lenc(s, readFile(SPIFFS, "/setLenc.txt").toInt());  
}

void loop()
{
  delay(200);
  scheduleDeepSleep();
  settingCam();
  delay(200);
  if (takeNewPhoto)
  {
    capturePhotoSaveSpiffs();
    takeNewPhoto = false;
    File root = SPIFFS.open("/");
    File file = root.openNextFile();
    while (file)
    {
      Serial.print("FILE: ");
      Serial.println(file.name());
      file = root.openNextFile();
    }
  }

  else if (timeLapsePhoto)
  {
    delay(10);

    if (remain_numberOfShot > 0)
    {
      Serial.print("remain_numberOfShot : ");
      Serial.println(remain_numberOfShot);
      // SerialBT.print("remain_numberOfShot : ");
      // SerialBT.println(remain_numberOfShot);
      remain_numberOfShot--;

      while (remain_nbShotDuringEvent > 0)
      {
        Serial.print("remain_nbShotDuringEvent : ");
        Serial.println(remain_nbShotDuringEvent);
        // SerialBT.print("remain_nbShotDuringEvent : ");
        // SerialBT.println(remain_nbShotDuringEvent);
        char t[5];
        remain_nbShotDuringEvent--; //reload setting remain_nbShotDuringEvent in setup
        save_photo_dated();
        delay(Int_timeBetweenShot * 1000);
      }
      //set interval Shot in DeepSleep
      esp_sleep_enable_timer_wakeup(Int_intervalShot * 60 * uS_TO_S_FACTOR);
      Serial.println("Deepsleep for " + String(Int_intervalShot) + " Min");
      delay(100);
      esp_deep_sleep_start();
    }
    else
    {
      timeLapsePhoto = false;
      Serial.println("End shooting");
      // SerialBT.println("End shooting");
    }
  }
  else
  {
  }
  delay(1);
}