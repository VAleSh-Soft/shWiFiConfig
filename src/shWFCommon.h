#pragma once

#include <Arduino.h>
#if defined(ARDUINO_ARCH_ESP8266)
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#elif defined(ARDUINO_ARCH_ESP32)
#include <WiFi.h>
#include <WebServer.h>
// #include <user_interface.h>
#else
#error "The library is designed for use in the ESP8266 or ESP32 environment"
#endif
#include <FS.h>
#include <ArduinoJson.h>
#include "_wdt.h"

// ===================================================

#define WC_DEFAULT_AP_SSID "SH_WIFI_AP"
#define WC_DEFAULT_AP_PASSWORD "12345678"
#define WC_DEFAULT_CHECK_INTERVAL 30000ul
#define WC_DEFAULT_WAIT_FOR_CONNECTION 10000l

// ===================================================

#ifdef SH_LOG_OFF
#define WFC_PRINT(x)
#define WFC_PRINTLN(x)
#else
#define WFC_PRINT(x)     \
  {                      \
    if (serial && logOn) \
    {                    \
      serial->print(x);  \
    }                    \
  }
#define WFC_PRINTLN(x)    \
  {                       \
    if (serial && logOn)  \
    {                     \
      serial->println(x); \
    }                     \
  }
#endif

// ===================================================

#if defined(ARDUINO_ARCH_ESP32)
typedef WebServer shWebServer;
#else
typedef ESP8266WebServer shWebServer;
#endif

// ===================================================

static const int WFC_CONFIG_SIZE = 1024;

static const char WFC_TEXT_PLAIN[] PROGMEM = "text/plain";
static const char WFC_TEXT_HTML[] PROGMEM = "text/html";
static const char WFC_TEXT_JSON[] PROGMEM = "text/json";
static const char WFC_GET_CONFIG[] PROGMEM = "/wifi_getconfig";
static const char WFC_SET_CONFIG[] PROGMEM = "/wifi_setconfig";
static const char WFC_GET_AP_LIST[] PROGMEM = "/wifi_getaplist";

// ==== имена JSON-параметров ========================
static const char wfc_ap_ssid_str[] = "ap_ssid";
static const char wfc_ap_pass_str[] = "ap_pass";
static const char wfc_ap_ip_str[] = "ap_ip";
static const char wfc_ap_gateway_str[] = "ap_gateway";
static const char wfc_ap_mask_str[] = "ap_mask";
static const char wfc_ssid_str[] = "ssid";
static const char wfc_pass_str[] = "pass";
static const char wfc_static_ip_str[] = "static_ip";
static const char wfc_ip_str[] = "ip";
static const char wfc_gateway_str[] = "gateway";
static const char wfc_mask_str[] = "mask";
static const char wfc_dns1_str[] = "dns1";
static const char wfc_dns2_str[] = "dns2";
static const char wfc_use_combo_mode_str[] = "use_combo";
static const char wfc_ap_sta_mode_str[] = "ap_sta";
static const char wfc_use_adm_pass_str[] = "use_adm_pass";
static const char wfc_a_name_str[] = "a_name";
static const char wfc_a_pass_str[] = "a_pass";
static const char wfc_use_led_str[] = "use_led";
static const char wfc_led_on_off_str[] = "led_on";
static const char wfc_led_max_str[] = "l_max";
static const char wfc_led_min_str[] = "l_min";
static const char wfc_led_step_str[] = "l_step";
static const char wfc_crypt_on_off_str[] = "crypt";
static const char wfc_check_interval_str[] = "c_intvl";
static const char wfc_switch_to_softap_str[] = "sw_to_sap";

// ==== shWiFiCommon =================================

class shWiFiCommon

{
protected:
#ifdef SH_LOG_OFF
  Print *serial = nullptr;
  bool logOn = false;
#else
  Print *serial = &Serial;
  bool logOn = true;
#endif
  shWebServer *http_server = NULL;
  FS *file_system = NULL;
  // ==== AP ======================================
  String apSsid = WC_DEFAULT_AP_SSID;
  String apPass = WC_DEFAULT_AP_PASSWORD;
  IPAddress apIP{192, 168, 4, 1};
  IPAddress apGateway{192, 168, 4, 1};
  IPAddress apMask{255, 255, 255, 0};
  // ==== STA =====================================
  String staSsid = "";
  String staPass = "";
  bool staticIP = false;
  IPAddress staIP{192, 168, 0, 50};
  IPAddress staGateway{192, 168, 0, 1};
  IPAddress staMask{255, 255, 255, 0};
  IPAddress staDns1{192, 168, 0, 1};
  IPAddress staDns2{(uint32_t)0};
  // ==== Other ===================================
  bool badPassword = false;
  WiFiMode_t curMode = WIFI_OFF;
  WiFiMode_t staMode = WIFI_STA; // режим для start_sta, если включен комбинированный режим, то присваивать WIFI_AP_STA
  String fileName = "/wifi.json";
  uint32_t checkInterval = WC_DEFAULT_CHECK_INTERVAL;
  unsigned long checkTimer = 0;
  bool switchToSoftApFlag = true;
  bool noSleep = false;

  bool check_ssid_length(const String &_ssid);
  bool check_pass_length(const String &_pass, bool _empty = false);

  bool find_ap(const String &ssid);

  bool start_wifi();
  void stop_wifi();

  bool start_sta(const String &ssid,
                 const String &pass,
                 bool search_ssid = true);
  bool start_ap(const String &ssid,
                const String &pass,
                bool combo_mode = false);

  void set_cur_mode(const WiFiMode_t &_mode);

  void check_sta_connection();
  void check_http_handle();
  bool check_http_data(String &_data);
  bool check_serialisation_data(DynamicJsonDocument &doc,
                                const String &_data);

  String get_ap_list();

  bool load_config_from_file(DynamicJsonDocument &doc,
                             DeserializationError &error);
  bool save_config_to_file(DynamicJsonDocument &doc);

  void set_ap_ssid(const String &ap_ssid);
  void set_ap_pass(const String &ap_pass);

  void set_sta_config(const IPAddress &ip,
                      const IPAddress &gateway,
                      const IPAddress &mask,
                      const IPAddress &dns1,
                      const IPAddress &dns2);

  virtual void led_init();
  virtual void led_init(uint32_t interval, bool force);

public:
  shWiFiCommon() { WiFi.mode(curMode); }

  /**
   * @brief установка интерфейса для вывода отладочных сообщений
   *
   * @param _serial указатель на интерфейс
   */
  void setSerialObject(Print *_serial);

  /**
   * @brief включение/отключение выдачи сообщений о работе модуля через Serial
   *
   * @param log_on true - включено; false - выключено
   */
  void setLogOnState(bool log_on);

  /**
   * @brief включена или нет выдача сообщений о работе модуля через Serial
   *
   * @return true
   * @return false
   */
  bool getLogOnState();

  /**
   * @brief отключение режима сна WiFi
   *
   * @param _flag true - WiFi никогда не отключается, false - WiFi работает в режиме Modem-sleep
   */
  void setNoWiFiSleepMode(bool _flag = true);

  /**
   * @brief получение текущего состояния режима сна WiFi
   *
   * @return bool
   */
  bool getNoWiFiSleepMode();

  /**
   * @brief установить данные точки доступа, которую будет создавать модуль
   *
   * @param ssid имя точки доступа (SSID)
   * @param pass пароль для подключения к точке доступа
   */
  void setApSsidData(const String &ssid, const String &pass);

  /**
   * @brief получение текущего имени точки доступа, создаваемой модулем
   *
   * @return String
   */
  String getApSsid();

  /**
   * @brief получение текущего пароль для подключения к точке доступа, создаваемой модулем
   *
   * @return String
   */
  String getApPass();

  /**
   * @brief установить данные WiFi-сети, к которой будет подключаться модуль
   *
   * @param ssid имя сети (SSID)
   * @param pass пароль для подключения к сети
   */
  void setStaSsidData(const String &ssid, const String &pass);

  /**
   * @brief получение имени сохраненной WiFi-сети (SSID)
   *
   * @return String
   */
  String getStaSsid();

  /**
   * @brief получение пароля для подлкючения к сохраенной WiFi-сети
   *
   * @return String
   */
  String getStaPass();

  /**
   * @brief установить имя файла для сохранения настроек
   *
   * @param file_name
   */
  void setConfigFileName(const String &file_name);

  /**
   * @brief получение текущего имени файла для сохранения настроек модуля
   *
   * @return String
   */
  String getConfigFileName();

  /**
   * @brief получение текущего режима работы WiFi-модуля
   *
   * @return WiFiMode_t
   */
  WiFiMode_t getWiFiMode();

  /**
   * @brief подключение к WiFi-сети, сохраненной в настройках
   *
   * @return true
   * @return false
   */
  bool startSTA();

  /**
   * @brief запуск подключения в режиме точки доступа с именем точки доступа и паролем, сохраненными в настройках
   *
   * @return true
   * @return false
   */
  bool startSoftAP();

  /**
   * @brief подключение модуля к WiFi-сети
   *
   * @return true
   * @return false
   */
  bool startWiFi();

  /**
   * @brief отключение модуля от WiFI-сети
   *
   */
  void stopWiFi();

  /**
   * @brief поиск WiF-сети сохраненной в настройках
   *
   * @return true
   * @return false
   */
  bool findSavedAp();

  /**
   * @brief поиск WiFi-сети
   *
   * @param ssid имя сети (SSID)
   * @return true
   * @return false
   */
  bool findAp(const String &ssid);
};

// ==== public =======================================

void shWiFiCommon::setSerialObject(Print *_serial)
{
#ifdef SH_LOG_OFF
  (void)(_serial);
#else
  if (_serial)
  {
    serial = _serial;
  }
#endif
}

void shWiFiCommon::setLogOnState(bool log_on)
{
  logOn = log_on;
}

bool shWiFiCommon::getLogOnState() { return (serial && logOn); }

void shWiFiCommon::setNoWiFiSleepMode(bool _flag)
{
  noSleep = _flag;
  if (curMode == WIFI_STA || curMode == WIFI_AP_STA)
  {
    (_flag) ? WiFi.setSleep(WIFI_PS_NONE) : WiFi.setSleep(WIFI_PS_MIN_MODEM);
  }
}

bool shWiFiCommon::getNoWiFiSleepMode() { return noSleep; }

String shWiFiCommon::getApSsid() { return (apSsid); }

String shWiFiCommon::getApPass() { return (apPass); }

void shWiFiCommon::setApSsidData(const String &ssid, const String &pass)
{
  set_ap_ssid(ssid);
  set_ap_pass(pass);
}

void shWiFiCommon::setStaSsidData(const String &ssid, const String &pass)
{
  staSsid = ssid;
  staPass = pass;
}

String shWiFiCommon::getStaSsid() { return (staSsid); }

String shWiFiCommon::getStaPass() { return (staPass); }

void shWiFiCommon::setConfigFileName(const String &file_name) { fileName = file_name; }

String shWiFiCommon::getConfigFileName() { return (fileName); }

WiFiMode_t shWiFiCommon::getWiFiMode() { return (curMode); }

bool shWiFiCommon::startSTA()
{
  return (start_sta(staSsid, staPass));
}

bool shWiFiCommon::startSoftAP()
{
  return (start_ap(apSsid, apPass));
}

bool shWiFiCommon::startWiFi()
{
  return (start_wifi());
}

void shWiFiCommon::stopWiFi()
{
  stop_wifi();
}

bool shWiFiCommon::findSavedAp()
{
  return (find_ap(staSsid));
}

bool shWiFiCommon::findAp(const String &ssid)
{
  return (find_ap(ssid));
}

// ==== protected ====================================

bool shWiFiCommon::check_ssid_length(const String &_ssid)
{
  bool result = _ssid != "" && _ssid.length() <= 32;
  if (!result)
  {
    WFC_PRINTLN(F("Incorrect SSID length (no more than 32 characters)"));
  }
  return (result);
}

bool shWiFiCommon::check_pass_length(const String &_pass, bool _empty)
{
  bool result = (_empty || _pass.length() >= 8) && _pass.length() <= 63;
  if (!result)
  {
    WFC_PRINTLN(F("Incorrect password length (8-63 characters)"));
  }
  return (result);
}

bool shWiFiCommon::find_ap(const String &ssid)
{
  bool result = false;

  if (ssid != "")
  {
    led_init(100ul, true);
    WFC_PRINT(F("Searche for access point "));
    WFC_PRINTLN(ssid);
    int8_t n = WiFi.scanNetworks();
    if (n > 0)
    {
      for (uint8_t i = 0; i < n; ++i)
      {
        if (WiFi.SSID(i) == ssid)
        {
          result = true;
          break;
        }
      }
    }

    if (result)
    {
      WFC_PRINTLN(F("OK"));
    }
    else
    {
      WFC_PRINTLN(F("not found"));
    }
  }
  return (result);
}

bool shWiFiCommon::start_wifi()
{
  badPassword = false;

  bool result = start_sta(staSsid, staPass);
  if (!result)
  {
    stop_wifi();
    result = start_ap(apSsid, apPass);
  }

  return (result);
}

void shWiFiCommon::stop_wifi()
{
  if (curMode == WIFI_STA || curMode == WIFI_AP_STA)
  {
    WiFi.disconnect();
  }
  if (curMode == WIFI_AP || curMode == WIFI_AP_STA)
  {
    WiFi.softAPdisconnect();
  }
  set_cur_mode(WIFI_OFF);
}

bool shWiFiCommon::start_sta(const String &ssid,
                             const String &pass,
                             bool search_ssid)
{
  bool result = false;

  set_cur_mode(staMode);
  if ((uint8_t)curMode > (uint8_t)WIFI_STA)
  {
    start_ap(apSsid, apPass, true);
  }

  if (!search_ssid || find_ap(ssid))
  {
    if (staticIP)
    {
      set_sta_config(staIP, staGateway, staMask, staDns1, staDns2);
    }
    else
    {
      WiFi.config((uint32_t)0, (uint32_t)0, (uint32_t)0);
    }
    led_init(100ul, true);
    WFC_PRINT(F("Connecting to WiFi network "));
    WFC_PRINTLN(ssid);
    (noSleep) ? WiFi.setSleep(WIFI_PS_NONE) : WiFi.setSleep(WIFI_PS_MIN_MODEM);
    WiFi.begin(ssid.c_str(), pass.c_str());
    result = WiFi.waitForConnectResult(WC_DEFAULT_WAIT_FOR_CONNECTION) == WL_CONNECTED;
    if (result)
    {
      WFC_PRINT(F("Connected: "));
      WFC_PRINTLN(WiFi.SSID());
      WFC_PRINT(F("IP: "));
      WFC_PRINTLN(WiFi.localIP());
#if defined(ARDUINO_ARCH_ESP8266)
      WFC_PRINT(F("HostName: "));
      WFC_PRINTLN(WiFi.hostname());
#endif

      badPassword = false;
      led_init();
    }
    else
    {
      WFC_PRINT(F("Failed to connect to "));
      WFC_PRINTLN(ssid);
#if defined(ARDUINO_ARCH_ESP8266)
      if (wifi_station_get_connect_status() == STATION_WRONG_PASSWORD)
      {
        badPassword = true;
        WFC_PRINTLN(F("Incorrect password!"));
      }
#else
      if (WiFi.status() != WL_CONNECTED)
      {
        badPassword = true;
      }
#endif
    }
  }
  WFC_PRINTLN("");

  return (result);
}

bool shWiFiCommon::start_ap(const String &ssid,
                            const String &pass,
                            bool combo_mode)
{
  bool result = false;
  WFC_PRINT(F("Create WiFi access point "));
  WFC_PRINTLN(ssid);

  led_init(100ul, true);
  (combo_mode) ? set_cur_mode(WIFI_AP_STA) : set_cur_mode(WIFI_AP);
  WiFi.softAPConfig(apIP, apGateway, apMask);
  result = WiFi.softAP(ssid.c_str(), pass.c_str());
  if (result)
  {
    WFC_PRINT(F("Access point SSID: "));
    WFC_PRINTLN(WiFi.softAPSSID());
    WFC_PRINT(F("Access point IP: "));
    WFC_PRINTLN(WiFi.softAPIP());
    led_init(500ul, false);
  }
  else
  {
    WFC_PRINTLN(F("Access point failed"));
  }
  WFC_PRINTLN("");

  return (result);
}

void shWiFiCommon::set_cur_mode(const WiFiMode_t &_mode)
{
  curMode = _mode;
  WiFi.mode(_mode);
}

void shWiFiCommon::check_sta_connection()
{
  // проверка выполняется не чаще, чем задано переменной checkInterval
  // при условии, что checkInterval >= 1000 милисекунд
  if (checkInterval < 1000 || ((millis() - checkTimer) < checkInterval))
  {
    return;
  }
  checkTimer = millis();

  if (curMode == WIFI_STA || curMode == WIFI_AP_STA)
  // если мы не в режиме точки доступа
  {
    // если связь потеряна
    if (!WiFi.isConnected())
    {
      WFC_PRINTLN(F("WiFi connection lost"));
      // если переключение на точку доступа включено
      if (switchToSoftApFlag)
      {
        // перейти в режим точки доступа
        WiFi.disconnect();
        if (curMode == WIFI_AP_STA)
        {
          WiFi.softAPdisconnect();
        }
        start_ap(apSsid, apPass);
      }
    }
  }
  else
  // если мы в режиме точки доступа, пароль не дискредитирован, сеть найдена
  {
    // пытаться искать и подключаться к сети только если пароль не помечен как неправильный
    if (!badPassword && find_ap(staSsid))
    {
      // если наша сеть найдена, подключиться к ней
      if (curMode == WIFI_AP)
      {
        WiFi.softAPdisconnect();
      }
      // если не удалось, перейти в режим точки доступа
      if (!start_sta(staSsid, staPass, false))
      {
        start_ap(apSsid, apPass);
      }
    }
    else
    {
      led_init(500ul, false);
    }
  }
}

void shWiFiCommon::check_http_handle()
{
  if (http_server)
  {
    http_server->handleClient();
  }
  delay(1);
}

bool shWiFiCommon::check_http_data(String &_data)
{
  if (http_server->hasArg("plain") == false)
  {
    http_server->send(400, FPSTR(WFC_TEXT_PLAIN), F("<p align='center'>Save error, try again...</p>"));
    WFC_PRINTLN(F("Failed to save configuration data, data not found"));
    return false;
  }

  _data = http_server->arg("plain");
  return true;
}

bool shWiFiCommon::check_serialisation_data(DynamicJsonDocument &doc,
                                            const String &_data)
{
  DeserializationError error = deserializeJson(doc, _data);
  if (error)
  {
    WFC_PRINTLN(F("Failed to save configuration data, invalid json data"));
    WFC_PRINTLN(error.f_str());
  }
  return (!error);
}

String shWiFiCommon::get_ap_list()
{
  int n = WiFi.scanNetworks();

  const uint16_t CONFIG_SIZE = 1024;
  DynamicJsonDocument doc(CONFIG_SIZE);

  // проверка от дурака - чтобы при плотной сети не превысить
  // размер выделенной под список памяти
  if (n > 0)
  {
    for (int i = 0; i < n; ++i)
    {
      doc["aps"][i] = WiFi.SSID(i);
      if (doc.overflowed())
      {
        doc["aps"].remove(i); // откатить неудавшуюся вставку
        WFC_PRINTLN(F("The SSID list is too long; not all entries fit"));
        break;
      }
    }
  }
  else
    doc["list"] = "empty";

  String json = "";
  serializeJson(doc, json);
  return (json);
}

bool shWiFiCommon::load_config_from_file(DynamicJsonDocument &doc,
                                         DeserializationError &error)
{
  File configFile;
  // exists/open/deserializeJson/close тоже блокируют CPU в flash - см.
  // WFC_FlashWdtGuard. save_config_to_file при отсутствии файла попадет под
  // вложенный guard, для чего в нем и нужен счетчик вложенности
  WFC_FlashWdtGuard wdt_guard;

  WFC_PRINT(F("Load WiFi settings from file "));
  WFC_PRINTLN(fileName);

  // находим и открываем для чтения файл конфигурации
  bool result = file_system->exists(fileName) &&
                (configFile = file_system->open(fileName, "r"));

  // если файл конфигурации не найден, сохранить настройки по умолчанию
  if (!result)
  {
    WFC_PRINTLN(F("WiFi config file not found, default config used"));
    return (result);
  }

  // Проверяем размер файла, будем использовать файл размером меньше 1024 байта
  size_t size = configFile.size();
  if (size > WFC_CONFIG_SIZE)
  {
    WFC_PRINTLN(F("WiFi configuration file size is too large"));
    configFile.close();
    return (false);
  }
  // Deserialize the JSON document
  error = deserializeJson(doc, configFile);
  configFile.close();

  return (true);
}

bool shWiFiCommon::save_config_to_file(DynamicJsonDocument &doc)
{
  File configFile;

  WFC_PRINT(F("Save WiFi settings to file "));
  WFC_PRINTLN(fileName);

  bool result = false;

  // open/write/close целиком вне действия soft WDT - см. WFC_FlashWdtGuard
  WFC_FlashWdtGuard wdt_guard;

  // режим "w" уже дает OM_CREATE | OM_TRUNCATE, так что файл обрезается,
  // а не дополняется; предварительный remove() был лишней тяжелой операцией
  configFile = file_system->open(fileName, "w");
  if (!configFile)
  {
    WFC_PRINTLN(F("Failed to create WiFi configuration file"));
    return (result);
  }
  // сериализовать JSON-файл с периодической подкормкой watchdog
  WFC_WdtFeedingFile out(configFile);
  result = serializeJson(doc, out);
  configFile.close();

  return result;
}

void shWiFiCommon::set_ap_ssid(const String &ap_ssid)
{
  apSsid = (check_ssid_length(ap_ssid)) ? ap_ssid : WC_DEFAULT_AP_SSID;
}

void shWiFiCommon::set_ap_pass(const String &ap_pass)
{
  apPass = (check_pass_length(ap_pass)) ? ap_pass : "";
}

void shWiFiCommon::set_sta_config(const IPAddress &ip,
                                  const IPAddress &gateway,
                                  const IPAddress &mask,
                                  const IPAddress &dns1,
                                  const IPAddress &dns2)
{
  IPAddress _dns1 = ((uint32_t)dns1 == (uint32_t)0) ? gateway : dns1;
  WiFi.config(ip, gateway, mask, _dns1, dns2);
}

void shWiFiCommon::led_init() {}

void shWiFiCommon::led_init(uint32_t interval, bool force)
{
  (void)interval;
  (void)force;
}
