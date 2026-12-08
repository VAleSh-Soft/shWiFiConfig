#include <Arduino.h>
#include "shWiFiConfig.h"
#include "extras/c_page.h"
#include "extras/other_page.h"

#include "_eeprom.h"
#include "_crypt.h"

// ===================================================

#ifdef SH_LOG_OFF
#define WFC_PRINT(x)
#define WFC_PRINTLN(x)
#else
#define WFC_PRINT(x) wfc_serial.wfcPrint(x)
#define WFC_PRINTLN(x) wfc_serial.wfcPrintln(x)
#endif

// ===================================================

static LedState led;

static WFC_Serial wfc_serial;

static shWebServer *http_server = NULL;

static FS *file_system = NULL;

static const int CONFIG_SIZE = 1024;

static bool use_eeprom = false;

static const char TEXT_PLAIN[] PROGMEM = "text/plain";
static const char TEXT_HTML[] PROGMEM = "text/html";
static const char TEXT_JSON[] PROGMEM = "text/json";

// ==== настройки WiFi ===============================

// ==== AP ======================================
static String apSsid = WC_DEFAULT_AP_SSID;
static String apPass = WC_DEFAULT_AP_PASSWORD;
static IPAddress apIP(192, 168, 4, 1);
static IPAddress apGateway(192, 168, 4, 1);
static IPAddress apMask(255, 255, 255, 0);
// ==== STA =====================================
static String staSsid = "";
static String staPass = "";
static bool staticIP = false;
static IPAddress staIP(192, 168, 0, 50);
static IPAddress staGateway(192, 168, 0, 1);
static IPAddress staMask(255, 255, 255, 0);
static IPAddress staDns1 = staGateway;
static IPAddress staDns2((uint32_t)0);
// ==== AP + STA ================================
static bool ap_sta_mode = false;
static bool useComboMode = false;
// ==== Other ===================================
static bool useAdmPass = false;
static String admName = WC_DEFAULT_ADMIN_NAME;
static String admPass = WC_DEFAULT_ADMIN_PASSWORD;
static bool useLed = true;
static bool ledOn = true;
static int8_t ledPin = -1;
static uint32_t checkInterval = WC_DEFAULT_CHECK_INTERVAL;
static bool switchToSoftApFlag = true;

static bool badPassword = false;
static WiFiMode_t curMode = WIFI_OFF;
static String fileName = "/wifi.json";
static uint8_t eepromStartIndex = WC_DEFAULT_EEPROM_START_INDEX;
static bool noSleep = false;

// ==== Имена JSON-параметров ========================
static const String ap_ssid_str = "ap_ssid";
static const String ap_pass_str = "ap_pass";
static const String ap_ip_str = "ap_ip";
static const String ap_gateway_str = "ap_gateway";
static const String ap_mask_str = "ap_mask";
static const String ssid_str = "ssid";
static const String pass_str = "pass";
static const String static_ip_str = "static_ip";
static const String ip_str = "ip";
static const String gateway_str = "gateway";
static const String mask_str = "mask";
static const String dns1_str = "dns1";
static const String dns2_str = "dns2";
static const String use_combo_mode_str = "use_combo";
static const String ap_sta_mode_str = "ap_sta";
static const String use_adm_pass_str = "use_adm_pass";
static const String a_name_str = "a_name";
static const String a_pass_str = "a_pass";
static const String use_led_str = "use_led";
static const String led_on_off_str = "led_on";
static const String crypt_on_off_str = "crypt";
static const String check_interval_str = "c_intvl";
static const String switch_to_softap_str = "sw_to_sap";

// ===================================================

static bool check_credentials();
static void deny_access();
static String make_auth_realm();

static void handleGetConfigPage();
static void handleReadSetting();
static void handleWriteSetting();
static void handleGetApList();

static void set_config();
static void _begin(shWebServer *_server,
                   const String &_config_page = "/wifi_config");

static bool save_config_to_eeprom(DynamicJsonDocument &doc);
static bool save_config_to_file(DynamicJsonDocument &doc);
static bool save_config();

static bool load_from_eeprom(DynamicJsonDocument &doc,
                             DeserializationError &error);
static bool load_from_file(DynamicJsonDocument &doc,
                           DeserializationError &error);
static bool load_config();

static void readJsonSetting(DynamicJsonDocument &doc,
                            bool toReWrite = false);
static void writeSettingInJson(DynamicJsonDocument &doc,
                               bool to_crypt = false);

static bool find_ap(const String &ssid);
static void set_cur_mode(const WiFiMode_t &_mode);
static void set_sta_config(const IPAddress &ip,
                           const IPAddress &gateway,
                           const IPAddress &mask,
                           const IPAddress &dns1,
                           const IPAddress &dns2);
static void set_ap_config(const IPAddress &ip,
                          const IPAddress &gateway,
                          const IPAddress &mask);
static bool start_wifi();
static void stop_wifi();
static bool start_sta(const String &ssid,
                      const String &pass,
                      bool search_ssid = true);
static bool start_ap(const String &ssid,
                     const String &pass,
                     bool combo_mode = false);

static bool check_ssid_length(const String &_ssid);
static bool check_pass_length(const String &_pass);

// ==== защита soft WDT при операциях с flash =========
//
// на esp8266 операции с flash не кормят soft WDT: ни мусорщик SPIFFS,
// ни ядро файловой системы не вызывают yield() или system_soft_wdt_feed().
// ESP.wdtEnable(N) в ядре ESP8266 3.1.2 игнорирует аргумент, так что
// расширить таймаут невозможно. остаётся только снимать watchdog на время
// операции. это безопасно: чтение/запись файла конфигурации заведомо
// короче 6 секунд, после которых срабатывает неотключаемый hard WDT.

static void feed_watchdog()
{
#if defined(ARDUINO_ARCH_ESP8266)
  ESP.wdtFeed();
#else
  yield();
#endif
}

class WFC_WdtFeedingFile : public Print
{
public:
  WFC_WdtFeedingFile(File &_file, size_t _chunk = 128)
      : configFile(_file), chunk(_chunk), pending(0)
  {
  }

  size_t write(uint8_t b) override
  {
    return write(&b, 1);
  }

  size_t write(const uint8_t *buffer, size_t size) override
  {
    size_t written = configFile.write(buffer, size);
    pending += written;
    if (pending >= chunk)
    {
      pending = 0;
      feed_watchdog();
    }
    return written;
  }

private:
  File &configFile;
  size_t chunk;
  size_t pending;
};

#if defined(ARDUINO_ARCH_ESP8266)
// счетчик вложенности: load_from_file вызывает save_config_to_file, когда файл
// не найден. без счетчика первый деструктор вернул бы watchdog в строй раньше времени
static int8_t wdt_depth = 0;
#endif

class WFC_FlashWdtGuard
{
public:
  WFC_FlashWdtGuard()
  {
#if defined(ARDUINO_ARCH_ESP8266)
    if (wdt_depth++ == 0)
    {
      ESP.wdtDisable();
    }
#endif
  }

  ~WFC_FlashWdtGuard()
  {
#if defined(ARDUINO_ARCH_ESP8266)
    if (--wdt_depth == 0)
    {
      ESP.wdtFeed();
      ESP.wdtEnable((uint32_t)0);
    }
#endif
  }

  WFC_FlashWdtGuard(const WFC_FlashWdtGuard &) = delete;
  WFC_FlashWdtGuard &operator=(const WFC_FlashWdtGuard &) = delete;
};

// ===================================================

static String cached_realm = "";

// проверка права доступа к Web-интерфейсу модуля;
// доступ открыт, если парольный доступ отключен или имя/пароль администратора не заданы
static bool check_credentials()
{
  if (!useAdmPass || admName == "" || admPass == "")
  {
    return true;
  }

  return http_server->authenticate(admName.c_str(), admPass.c_str());
}

// отказ в доступе для запросов Web-интерфейса; в отличие от страницы настроек,
// эти запросы не должны вызывать окно ввода пароля - сервер отвечает 403 без
// заголовка WWW-Authenticate. Окно ввода запрашивает только страница настроек,
// после чего браузер сам подставляет полученные данные в остальные запросы того
// же realm (используется базовая аутентификация - см. requestAuthentication())
// При смене пароля realm меняется, и браузер может подставлять старый пароль.
// Чтобы браузер смог запросить новый пароль, при ошибке аутентификации мы
// отвечаем 401 с WWW-Authenticate, и браузер показывает окно ввода.
static void deny_access()
{
  WFC_PRINTLN(F("Access denied"));
  http_server->requestAuthentication(BASIC_AUTH,
                                     make_auth_realm().c_str(),
                                     String(FPSTR(AUTH_FAIL_MSG)));
}

// Уникальное имя защищённой области (realm) базовой HTTP-аутентификации.
// Браузер запоминает введённые имя и пароль для пары "адрес сервера + realm",
// поэтому realm не должен меняться без причины (иначе окно ввода пароля будет
// появляться при каждом обращении). Значение собирается из MAC-адреса модуля и
// от имени, и от пароля администратора, поэтому:
// - при перезагрузке модуля с прежними настройками realm остаётся тем же и
//   браузер подставляет сохранённые данные без повторного запроса;
// - при смене имени или пароля realm меняется, и браузер отбрасывает старые
//   сохранённые данные, поэтому не подставляет неверный пароль (иначе он
//   получал бы 401 и показывал пустую страницу вместо окна ввода пароля).
static String make_auth_realm()
{
  if (cached_realm != "")
  {
    return cached_realm;
  }

  uint32_t hash = 2166136261UL;

  String credentials = admName + ":" + admPass;
  for (uint16_t i = 0; i < credentials.length(); i++)
  {
    hash = (hash ^ (uint8_t)credentials[i]) * 16777619UL;
  }

  String mac = WiFi.macAddress();
  mac.replace(":", "");
  if (mac.length() > 6)
  {
    mac = mac.substring(mac.length() - 6);
  }

  cached_realm = String("shWiFiConfig ") + mac + "-" + String(hash, HEX);
  return cached_realm;
}

static void set_config()
{
  WiFi.mode(curMode);
}

static void _begin(shWebServer *_server, const String &_config_page)
{
  WiFi.mode(curMode);

  http_server = _server;

  if (http_server != NULL)
  {
    // вызов страницы настройки WiFi
    http_server->on(_config_page, HTTP_GET, &handleGetConfigPage);
    // заполнение полей страницы настройки WiFi
    http_server->on("/wifi_getconfig", HTTP_GET, handleReadSetting);
    // сохранение настроек
    http_server->on("/wifi_setconfig", HTTP_POST, handleWriteSetting);
    // получение списка доступных точек доступа
    http_server->on("/wifi_getaplist", HTTP_GET, handleGetApList);
  }

  load_config();
}

// ==== реакции сервера ==============================

static void handleGetConfigPage()
{
  if (!check_credentials())
  {
    // BASIC_AUTH_MODE (0): сервер отвечает 401 с заголовком WWW-Authenticate,
    // браузер показывает окно ввода и далее сам подставляет данные в запросы
    return http_server->requestAuthentication(BASIC_AUTH,
                                              make_auth_realm().c_str(),
                                              String(FPSTR(AUTH_FAIL_MSG)));
  }
  http_server->send_P(200, TEXT_HTML, CONFIG_PAGE);
}

static void handleReadSetting()
{
  if (!check_credentials())
  {
    return deny_access();
  }

  DynamicJsonDocument doc(CONFIG_SIZE);

  writeSettingInJson(doc);
  doc[use_combo_mode_str] = (uint8_t)useComboMode;
  doc[use_led_str] = (uint8_t)useLed;

  String json = "";
  serializeJson(doc, json);

  http_server->send(200, FPSTR(TEXT_JSON), json);
}

static void handleWriteSetting()
{
  if (!check_credentials())
  {
    return deny_access();
  }

  if (http_server->hasArg("plain") == false)
  {
    http_server->send(400, TEXT_PLAIN, F("<p align='center'>Save error, try again...</p>"));
    WFC_PRINTLN(F("Failed to save configuration data, data not found"));
    return;
  }

  String json = http_server->arg("plain");

  DynamicJsonDocument doc(CONFIG_SIZE);

  // Deserialize the JSON document
  DeserializationError error = deserializeJson(doc, json);
  if (error)
  {
    http_server->send(400, TEXT_PLAIN, F("<p align='center'>Save error, try again...</p>"));
    WFC_PRINTLN(F("Failed to save configuration data, invalid json data"));
    WFC_PRINTLN(error.f_str());
  }
  else
  {
    badPassword = false;

    // определить необходимость перезагрузки модуля
    bool reconnect = (!doc[ssid_str].isNull() && staSsid != doc[ssid_str].as<String>()) ||
                     (!doc[pass_str].isNull() && staPass != doc[pass_str].as<String>());
    if (!reconnect)
    {
      reconnect = !doc[static_ip_str].isNull() &&
                  staticIP != (bool)doc[static_ip_str].as<uint8_t>();
      if (!reconnect && staticIP)
      {
        IPAddress ip;
        reconnect = (ip.fromString(doc[ip_str].as<String>()) &&
                     ((uint32_t)ip != (uint32_t)staIP)) ||
                    (ip.fromString(doc[gateway_str].as<String>()) &&
                     ((uint32_t)ip != (uint32_t)staGateway)) ||
                    (ip.fromString(doc[mask_str].as<String>()) &&
                     ((uint32_t)ip != (uint32_t)staMask)) ||
                    (ip.fromString(doc[dns1_str].as<String>()) &&
                     ((uint32_t)ip != (uint32_t)staDns1)) ||
                    (ip.fromString(doc[dns2_str].as<String>()) &&
                     ((uint32_t)ip != (uint32_t)staDns2));
      }
    }
    if (!reconnect && (curMode == WIFI_AP || curMode == WIFI_AP_STA))
    {
      reconnect = (!doc[ap_ssid_str].isNull() && apSsid != doc[ap_ssid_str].as<String>()) ||
                  (!doc[ap_pass_str].isNull() && apPass != doc[ap_pass_str].as<String>());
      if (!reconnect)
      {
        IPAddress ip;
        reconnect = (ip.fromString(doc[ap_ip_str].as<String>()) &&
                     ((uint32_t)ip != (uint32_t)apIP)) ||
                    (ip.fromString(doc[ap_mask_str].as<String>()) &&
                     ((uint32_t)ip != (uint32_t)apMask));
      }
    }
    if (!reconnect)
    {
      reconnect = !doc[ap_sta_mode_str].isNull() &&
                  ap_sta_mode != (bool)doc[ap_sta_mode_str].as<uint8_t>();
    }
    readJsonSetting(doc);
    save_config();

    http_server->client().setNoDelay(true);
    // Если изменили опции, требующие переподключения, переподключить модуль
    if (reconnect)
    {
      WFC_PRINTLN("");
      WFC_PRINTLN(F("The module will be reconnected, wait..."));
      WFC_PRINTLN("");
      String msg;
      if (staticIP)
      {
        // при статическом IP строка о переподключении будет иметь ссылку на нужный IP
        msg = F("<p align='center'>The module will be reconnected to <a href='");
        String ip = "http://" + staIP.toString();
        msg += ip;
        ip = "'>" + ip;
        msg += ip;
        msg += F("</a>, wait...</p>");
      }
      else
      {
        msg = F("<p align='center'>The module will be reconnected, wait...");
      }
      http_server->send(200, TEXT_HTML, msg);
      stop_wifi();
      start_wifi();
    }
    else
    {
      http_server->send(200, TEXT_HTML, F("<p align='center'>Save settings...</p>"));
    }
    led.setUseLed(ledOn);
  }
}

static void handleGetApList()
{
  if (!check_credentials())
  {
    return deny_access();
  }

  int n = WiFi.scanNetworks();

  // проверка от дурака - чтобы при плотной сети не превысить
  // размер выделенной под список памяти
  uint16_t count = 10; // 10 символов - это количество служебных символов в json-строке списка - {"aps":[]}

#if defined(ARDUINO_ARCH_ESP8266)
  DynamicJsonDocument doc(1024);
#else
  DynamicJsonDocument doc(2048);
#endif
  if (n > 0)
  {
    for (uint8_t i = 0; i < n; ++i)
    {
      // увеличиваем счетчик на длину SSID очередной точки
      // плюс три символа на кавычки и запятую
      count += WiFi.SSID(i).length() + 3;
      // если счетчик не превысил два килобайта, добавляем новую запись
      if (count <= 2048)
      {
        doc["aps"][i] = WiFi.SSID(i);
      }
      else
      {
        // если счетчик превысил два килобайта, завершаем заполнение списка
        WFC_PRINTLN(F("The SSID list is too long; not all entries fit"));
        break;
      }
    }
  }
  else
    doc["list"] = "empty";

  String json = "";
  serializeJson(doc, json);

  http_server->send(200, FPSTR(TEXT_JSON), json);
}

// ===================================================

static bool save_config_to_eeprom(DynamicJsonDocument &doc)
{
  WFC_PRINTLN(F("Save WiFi settings to EEPROM"));

  // EEPROM.commit() на esp8266/esp32 работает с flash и не кормит soft WDT
  WFC_FlashWdtGuard wdt_guard;

  bool result = false;
  uint16_t size = measureJson(doc) + 1; // вычисляем размер JSON-строки плюс нулевой символ

  char *str = (char *)calloc(size, sizeof(char));
  if (str)
  {
    result = serializeJson(doc, str, size);
    write_string_to_eeprom(str, eepromStartIndex);
    free(str);
  }

  return (result);
}

static bool save_config_to_file(DynamicJsonDocument &doc)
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

static bool save_config()
{
  bool result = false;

  // Allocate a temporary JsonDocument
  // Don't forget to change the capacity to match your requirements.
  // Use https://arduinojson.org/assistant to compute the capacity.
  DynamicJsonDocument doc(CONFIG_SIZE);

  // задать данные для сохранения
  writeSettingInJson(doc, crypt_data.getCryptState());

  result = (use_eeprom) ? save_config_to_eeprom(doc)
                        : save_config_to_file(doc);

  if (result)
  {
    WFC_PRINTLN(F("OK"));
  }
  else
  {
    WFC_PRINTLN(F("Failed to write WiFi configuration"));
  }

  return (result);
}

static bool load_from_eeprom(DynamicJsonDocument &doc,
                             DeserializationError &error)
{
  WFC_PRINTLN(F("Load WiFi settings from EEPROM"));

  // EEPROM-чтение на esp8266 работает через flash и не кормит soft WDT
  WFC_FlashWdtGuard wdt_guard;

  uint16_t len = get_json_size(eepromStartIndex);
  if (len > CONFIG_SIZE || len == 0)
  {
    WFC_PRINTLN(F("WiFi config not found, default config used"));
    return (false);
  }

  char *str = read_string_from_eeprom(eepromStartIndex);
  if (str == NULL)
  {
    WFC_PRINTLN(F("Failed to allocate memory for WiFi config, default config used"));
    return (false);
  }
  error = deserializeJson(doc, str);
  free(str);
  return (!error);
}

static bool load_from_file(DynamicJsonDocument &doc,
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
  if (size > CONFIG_SIZE)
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

static bool load_config()
{
  bool result = false;

  DynamicJsonDocument doc(CONFIG_SIZE);
  DeserializationError error;

  result = (use_eeprom) ? load_from_eeprom(doc, error)
                        : load_from_file(doc, error);

  if (!result)
  {
    save_config();
  }
  else
  {
    if (error)
    {
      WFC_PRINT("Data serialization error: ");
      WFC_PRINTLN(error.f_str());
      WFC_PRINTLN(F("Failed to read WiFi config, default config is used"));
      save_config();
    }
    else
    // Теперь можно получить значения из doc
    {
      readJsonSetting(doc, true);
    }
    result = !error;

    if (result)
    {
      WFC_PRINTLN(F("OK"));
    }
  }

  return (result);
}

static void readJsonSetting(DynamicJsonDocument &doc,
                            bool toReWrite)
{
  bool crpt = false;

  // указатели на имена параметров, чтобы не копировать 20 строк при каждом вызове
  const String *_str[] = {&ap_ssid_str, &ap_pass_str, &pass_str, &a_name_str,
                          &a_pass_str, &ssid_str, &ap_ip_str, &ap_gateway_str,
                          &ap_mask_str, &ip_str, &gateway_str, &mask_str, &dns1_str, &dns2_str,
                          &static_ip_str, &ap_sta_mode_str, &use_adm_pass_str,
                          &led_on_off_str, &crypt_on_off_str, &switch_to_softap_str};

  String *str_val[] = {&apSsid, &apPass, &staPass, &admName, &admPass, &staSsid};

  IPAddress *ip_val[] = {&apIP, &apGateway, &apMask, &staIP, &staGateway, &staMask, &staDns1, &staDns2};

  bool *bool_val[] = {&staticIP, &ap_sta_mode, &useAdmPass, &ledOn, &crpt, &switchToSoftApFlag};

  if (!doc[check_interval_str].isNull())
  {
    checkInterval = doc[check_interval_str].as<uint32_t>() * 1000;
    if (checkInterval > 600000)
    {
      checkInterval = 600000;
    }
  }

  for (uint8_t i = 14; i < 20; i++)
  {
    if (!doc[*_str[i]].isNull())
    {
      *bool_val[i - 14] = doc[*_str[i]].as<bool>();
    }
  }

  led.setUseLed(ledOn);

  for (uint8_t i = 0; i < 6; i++)
  {
    // если такой параметр нашелся, загружаем его, иначе у переменной остается значение по умолчанию
    if (!doc[*_str[i]].isNull())
    {
      String s = doc[*_str[i]].as<String>();
      if (crpt && i != 5)
      {
        s = crypt_data.encode(s, i);
      }

      // контроль длин: запрос может прийти мимо Web-интерфейса, где валидация
      // не выполняется; невалидное значение отбрасывается, переменная сохраняет
      // прежнее значение. Иначе, например, пустое или слишком длинное имя точки
      // доступа приводит к тому, что softAP() не создаёт сеть и доступ к
      // настройкам теряется. Для staSsid (i == 5) ограничение не ставится -
      // так же, как в setStaSsid()
      bool valid = true;
      switch (i)
      {
      case 0:
        valid = s.length() > 0 && s.length() <= 32;
        break;
      case 1:
        valid = s.length() == 0 || s.length() <= 63;
        break;
      case 2:
        valid = s.length() == 0 || s.length() <= 63;
        break;
      case 3:
        valid = s.length() >= 5 && s.length() <= 16;
        break;
      case 4:
        valid = s.length() >= 8 && s.length() <= 63;
        break;
      default:
        break;
      }

      if (valid)
      {
        *str_val[i] = s;
      }
      else
      {
        WFC_PRINT(F("Invalid value length: "));
        WFC_PRINTLN(*_str[i]);
      }
    }
  }

  // имя и пароль администратора могли измениться - область авторизации нужно пересчитать
  cached_realm = "";

  for (uint8_t i = 6; i < 14; i++)
  {
    // если такой параметр нашелся, загружаем его, иначе у переменной остается значение по умолчанию
    if (!doc[*_str[i]].isNull())
    {
      IPAddress ip;
      if (ip.fromString(doc[*_str[i]].as<String>()))
      {
        *ip_val[i - 6] = ip;
      }
    }
  }

  // если флаг шифрования в прочитанных настройках не совпадает с установленным, то перезаписать настройки
  if (crpt != crypt_data.getCryptState() && toReWrite)
  {
    save_config();
  }
}

static void writeSettingInJson(DynamicJsonDocument &doc, bool to_crypt)
{
  doc[ap_ssid_str] = (to_crypt) ? crypt_data.encode(apSsid, 0) : apSsid;
  doc[ap_pass_str] = (to_crypt) ? crypt_data.encode(apPass, 1) : apPass;
  doc[ap_ip_str] = apIP.toString();
  doc[ap_gateway_str] = apGateway.toString();
  doc[ap_mask_str] = apMask.toString();
  doc[ssid_str] = staSsid;
  doc[pass_str] = (to_crypt) ? crypt_data.encode(staPass, 2) : staPass;
  doc[static_ip_str] = (uint8_t)staticIP;
  doc[ip_str] = staIP.toString();
  doc[gateway_str] = staGateway.toString();
  doc[mask_str] = staMask.toString();
  doc[dns1_str] = staDns1.toString();
  doc[dns2_str] = staDns2.toString();
  doc[ap_sta_mode_str] = (uint8_t)ap_sta_mode;
  doc[use_adm_pass_str] = (uint8_t)useAdmPass;
  doc[a_name_str] = (to_crypt) ? crypt_data.encode(admName, 3) : admName;
  doc[a_pass_str] = (to_crypt) ? crypt_data.encode(admPass, 4) : admPass;
  doc[led_on_off_str] = (uint8_t)ledOn;
  doc[crypt_on_off_str] = (uint8_t)crypt_data.getCryptState();
  doc[check_interval_str] = checkInterval / 1000;
  doc[switch_to_softap_str] = (uint8_t)switchToSoftApFlag;
}

// ===================================================

static bool find_ap(const String &ssid)
{
  bool result = false;

  if (ssid != "")
  {
    led.init(100, true);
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

static void set_cur_mode(const WiFiMode_t &_mode)
{
  curMode = _mode;
  WiFi.mode(_mode);
}

static void set_sta_config(const IPAddress &ip,
                           const IPAddress &gateway,
                           const IPAddress &mask,
                           const IPAddress &dns1,
                           const IPAddress &dns2)
{
  IPAddress _dns1 = ((uint32_t)dns1 == (uint32_t)0) ? gateway : dns1;
  WiFi.config(ip, gateway, mask, _dns1, dns2);
}

static void set_ap_config(const IPAddress &ip,
                          const IPAddress &gateway,
                          const IPAddress &mask)
{
  WiFi.softAPConfig(ip, gateway, mask);
}

static bool start_wifi()
{
  bool result = start_sta(staSsid, staPass);
  if (!result)
  {
    stop_wifi();
    result = start_ap(apSsid, apPass);
  }

  return (result);
}

static void stop_wifi()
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

static bool start_sta(const String &ssid,
                      const String &pass,
                      bool search_ssid)
{
  bool result = false;

  (useComboMode && ap_sta_mode) ? set_cur_mode(WIFI_AP_STA)
                                : set_cur_mode(WIFI_STA);
  if (curMode > WIFI_STA)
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
    led.init(100, true);
    WFC_PRINT(F("Connecting to WiFi network "));
    WFC_PRINTLN(ssid);
    (noSleep) ? WiFi.setSleep(WIFI_PS_NONE) : WiFi.setSleep(WIFI_PS_MIN_MODEM);
    WiFi.begin(ssid.c_str(), pass.c_str());
    result = WiFi.waitForConnectResult() == WL_CONNECTED;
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
      led.init();
    }
    else
    {
      WFC_PRINT(F("Failed to connect to "));
      WFC_PRINTLN(ssid);
#if defined(ARDUINO_ARCH_ESP8266)
      if (wifi_station_get_connect_status() == STATION_WRONG_PASSWORD)
      {
        badPassword = true;
      }
#else
      if (WiFi.status() == WL_CONNECT_FAILED)
      {
        badPassword = true;
      }
#endif
    }
    if (badPassword)
    {
      WFC_PRINTLN(F("Incorrect password!"));
    }
  }
  WFC_PRINTLN("");

  return (result);
}

static bool start_ap(const String &ssid,
                     const String &pass,
                     bool combo_mode)
{
  bool result = false;
  WFC_PRINT(F("Create WiFi access point "));
  WFC_PRINTLN(ssid);

  led.init(100, true);
  (combo_mode) ? set_cur_mode(WIFI_AP_STA) : set_cur_mode(WIFI_AP);
  set_ap_config(apIP, apGateway, apMask);
  result = WiFi.softAP(ssid.c_str(), pass.c_str());
  if (result)
  {
    WFC_PRINT(F("Access point SSID: "));
    WFC_PRINTLN(WiFi.softAPSSID());
    WFC_PRINT(F("Access point IP: "));
    WFC_PRINTLN(WiFi.softAPIP());
    led.init(500);
  }
  else
  {
    WFC_PRINTLN(F("Access point failed"));
  }
  WFC_PRINTLN("");

  return (result);
}

static bool check_ssid_length(const String &_ssid)
{
  bool result = _ssid != "" && _ssid.length() <= 32;
  if (!result)
  {
    WFC_PRINTLN(F("Incorrect SSID length (no more than 32 characters)"));
  }
  return (result);
}

static bool check_pass_length(const String &_pass)
{
  bool result = _pass.length() >= 8 && _pass.length() <= 63;
  if (!result)
  {
    WFC_PRINTLN(F("Incorrect password length (8-63 characters)"));
  }
  return (result);
}

// ==== shWiFiConfig class ===========================

shWiFiConfig::shWiFiConfig()
{
  set_config();
}

shWiFiConfig::shWiFiConfig(const String &adm_name, const String &adm_pass)
{
  set_config();
  setAdminData(adm_name, adm_pass);
}

void shWiFiConfig::setCheckTimer(uint32_t _timer)
{
  checkInterval = (_timer > (uint32_t)600000) ? (uint32_t)600000
                  : (_timer < 1000)           ? (uint32_t)0
                                              : _timer;
}

void shWiFiConfig::setSerialObject(Print *_serial)
{
  wfc_serial.setSerial(_serial);
}

void shWiFiConfig::setLogOnState(bool log_on)
{
  wfc_serial.setLogOnOff(log_on);
}

void shWiFiConfig::setCryptState(bool _state, const String &_crypt_key)
{
  crypt_data.setCryptState(_state);
  if (_state)
  {
    WFC_PRINTLN(F("Encryption data enabled"));

    if (_crypt_key == "")
    {
      WFC_PRINTLN(F("The encryption key has not been specified. The default 64-bit key will be used"));
    }
    else if (_crypt_key.length() >= 10)
    {
      crypt_data.setCryptKey(_crypt_key);
    }
    else
    {
      WFC_PRINTLN(F("The encryption key is too short. The default 64-bit key will be used"));
    }
  }
}

void shWiFiConfig::setNoWiFiSleepMode(bool _flag)
{
  noSleep = _flag;
  if (curMode == WIFI_STA || curMode == WIFI_AP_STA)
  {
    (_flag) ? WiFi.setSleep(WIFI_PS_NONE) : WiFi.setSleep(WIFI_PS_MIN_MODEM);
  }
}

void shWiFiConfig::setApSsid(const String &ap_ssid)
{
  if (check_ssid_length(ap_ssid))
  {
    apSsid = ap_ssid;
  }
  else
  {
    apSsid = WC_DEFAULT_AP_SSID;
  }
}

void shWiFiConfig::setApPass(const String &ap_pass)
{
  if (check_pass_length(ap_pass) || ap_pass.length() == 0)
  {
    apPass = ap_pass;
  }
}

void shWiFiConfig::setApIP(const IPAddress &ap_ip) { apIP = ap_ip; }

void shWiFiConfig::setApGateway(const IPAddress &ap_gateway) { apGateway = ap_gateway; };

void shWiFiConfig::setApMask(const IPAddress &ap_mask) { apMask = ap_mask; }

void shWiFiConfig::setStaSsid(const String &sta_ssid) { staSsid = sta_ssid; }

void shWiFiConfig::setStaPass(const String &sta_pass) { staPass = sta_pass; }

void shWiFiConfig::setStaIP(const IPAddress &sta_ip) { staIP = sta_ip; }

void shWiFiConfig::setStaGateway(const IPAddress &sta_gateway) { staGateway = sta_gateway; }

void shWiFiConfig::setStaMask(const IPAddress &sta_mask) { staMask = sta_mask; }

void shWiFiConfig::setStaDns1(const IPAddress &sta_dns1) { staDns1 = sta_dns1; }

void shWiFiConfig::setStaDns2(const IPAddress &sta_dns2) { staDns2 = sta_dns2; }

void shWiFiConfig::setStaticIpMode(bool static_ip) { staticIP = static_ip; }

void shWiFiConfig::setConfigFileName(const String &file_name) { fileName = file_name; }

void shWiFiConfig::setApStaMode(bool mode_on) { ap_sta_mode = mode_on; }

void shWiFiConfig::setUseComboMode(bool mode_on) { useComboMode = mode_on; }

void shWiFiConfig::setUseAdminPass(bool pass_on) { useAdmPass = pass_on; }

void shWiFiConfig::setUseLed(bool _use, int8_t _pin)
{
  ledPin = _pin;
  useLed = (ledPin >= 0) ? _use : false;
  led.setPin(_pin);
  if (!useLed)
  {
    led.setUseLed(useLed);
    setLedOnMode(false);
  }
}

void shWiFiConfig::setLedOnMode(bool mode_on)
{
  ledOn = mode_on;
  led.setUseLed(mode_on);
}

void shWiFiConfig::setLedPwmLevels(int16_t _max, int16_t _min)
{
  led.setLevelsForPWM(_max, _min);
}

void shWiFiConfig::setStaSsidData(const String &ssid, const String &pass)
{
  staSsid = ssid;
  staPass = pass;
}

void shWiFiConfig::setApSsidData(const String &ssid, const String &pass)
{
  setApSsid(ssid);
  setApPass(pass);
}

void shWiFiConfig::setAdminData(const String &name, const String &pass)
{
  if ((name.length() >= 5 && name.length() <= 16) && check_pass_length(pass))
  {
    admName = name;
    admPass = pass;
    useAdmPass = true;
    cached_realm = ""; // учётные данные изменились - пересчитать realm
  }
  else
  {
    WFC_PRINTLN(F("Incorrect administrator username or password length."));
  }
}

uint32_t shWiFiConfig::getCheckTimer() { return (checkInterval); }

bool shWiFiConfig::getLogOnState() { return (wfc_serial.getLogOnOff()); }

WiFiMode_t shWiFiConfig::getCurMode() { return (curMode); }

String shWiFiConfig::getApSsid() { return (apSsid); }

String shWiFiConfig::getApPass() { return (apPass); }

IPAddress shWiFiConfig::getApIP() { return (apIP); }

IPAddress shWiFiConfig::getApGateway() { return (apGateway); };

IPAddress shWiFiConfig::getApMask() { return (apMask); }

String shWiFiConfig::getStaSsid() { return (staSsid); }

String shWiFiConfig::getStaPass() { return (staPass); }

IPAddress shWiFiConfig::getStaIP() { return (staIP); }

IPAddress shWiFiConfig::getStaGateway() { return (staGateway); }

IPAddress shWiFiConfig::getStaMask() { return (staMask); }

IPAddress shWiFiConfig::getStaDns1() { return staDns1; }

IPAddress shWiFiConfig::getStaDns2() { return staDns2; }

bool shWiFiConfig::getStaticIpMode() { return (staticIP); }

String shWiFiConfig::getConfigFileName() { return (fileName); }

bool shWiFiConfig::getApStaMode() { return (ap_sta_mode); }

bool shWiFiConfig::getUseComboMode() { return (useComboMode); }

bool shWiFiConfig::getUseAdminPass() { return (useAdmPass); }

String shWiFiConfig::getAdminPass() { return (admPass); }

String shWiFiConfig::getAdminName() { return (admName); }

bool shWiFiConfig::getUseLed() { return (useLed); }

bool shWiFiConfig::getLedOnMode() { return (ledOn); }

int8_t shWiFiConfig::getLedPin() { return (ledPin); }

void shWiFiConfig::setApConfig()
{
  set_ap_config(apIP, apGateway, apMask);
}

void shWiFiConfig::setApConfig(const IPAddress &ip)
{
  set_ap_config(ip, ip, (IPAddress(255, 255, 255, 0)));
}

void shWiFiConfig::setApConfig(const IPAddress &ip,
                               const IPAddress &gateway,
                               const IPAddress &mask)
{
  set_ap_config(ip, gateway, mask);
}

void shWiFiConfig::setStaConfig()
{
  set_sta_config(staIP, staGateway, staMask, staDns1, staDns2);
}

void shWiFiConfig::setStaConfig(const IPAddress &ip,
                                const IPAddress &gateway,
                                const IPAddress &mask,
                                const IPAddress &dns1,
                                const IPAddress &dns2)
{
  set_sta_config(ip, gateway, mask, dns1, dns2);
}

void shWiFiConfig::begin(shWebServer *_server, FS *_file_system, const String &_config_page)
{
  file_system = _file_system;
  use_eeprom = false;

  _begin(_server, _config_page);
}

void shWiFiConfig::begin(shWebServer *_server, const String &_config_page)
{
  file_system = NULL;
  use_eeprom = true;
  _begin(_server, _config_page);
}

void shWiFiConfig::eepromInit(uint16_t _add_eeprom_size)
{
  start_eeprom(CONFIG_SIZE + _add_eeprom_size);
}

void shWiFiConfig::setEepromStartIndex(uint16_t _eeprom_start_index)
{
  eepromStartIndex = _eeprom_start_index;
}

void shWiFiConfig::tick()
{
  static uint32_t checkTimer = 0;
  if ((checkInterval > 0) && (millis() - checkTimer > checkInterval))
  {
    checkTimer = millis();
    checkStaConnection();
  }

  if (http_server)
  {
    http_server->handleClient();
  }

  delay(1);
}

bool shWiFiConfig::loadConfig()
{
  return (load_config());
}

bool shWiFiConfig::saveConfig()
{
  return (save_config());
}

bool shWiFiConfig::startWiFi()
{
  return (start_wifi());
}

void shWiFiConfig::stopWiFi()
{
  stop_wifi();
}

bool shWiFiConfig::startSoftAP()
{
  return (start_ap(apSsid, apPass));
}

bool shWiFiConfig::startSoftAP(const String &ssid, const String &pass)
{
  return (start_ap(ssid, pass));
}

bool shWiFiConfig::startSTA()
{
  return (start_sta(staSsid, staPass));
}

bool shWiFiConfig::startSTA(const String &ssid, const String &pass)
{
  return (start_sta(ssid, pass));
}

bool shWiFiConfig::findSavedAp()
{
  return (find_ap(staSsid));
}

bool shWiFiConfig::findAp(const String &ssid)
{
  return (find_ap(ssid));
}

// проверка авторизации для страниц, которые регистрирует пользователь.
// библиотечные страницы защищены вызовом check_credentials() внутри каждого
// обработчика; этот метод даёт доступ к той же проверке извне. При неудаче
// он сам отправляет браузеру ответ 401 с запросом авторизации, поэтому
// обработчику достаточно сделать return
bool shWiFiConfig::isAuthenticated()
{
  if (check_credentials())
  {
    return true;
  }

  if (http_server != NULL)
  {
    // отправляем 401 с заголовком WWW-Authenticate — браузер покажет окно
    // ввода логина/пароля (базовая HTTP-аутентификация)
    http_server->requestAuthentication(BASIC_AUTH,
                                       make_auth_realm().c_str(),
                                       String(FPSTR(AUTH_FAIL_MSG)));
  }
  return false;
}

void shWiFiConfig::checkStaConnection()
{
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
      // вернуть светодиод к морганию по умолчанию для точки доступа ))
      led.init(500);
    }
  }
}

void shWiFiConfig::setSwitchToSoftApMode(bool _flag)
{
  switchToSoftApFlag = _flag;
}

bool shWiFiConfig::getSwitchToSoftApMode()
{
  return switchToSoftApFlag;
}

// ==== LedState class ===============================

void changeLedState()
{
  led.analogCheck();
}

void changeLedState1()
{
  led.digitalCheck();
}

void LedState::writeLed(int16_t _value)
{
#if defined(ARDUINO_ARCH_ESP32) && ESP_ARDUINO_VERSION_MAJOR < 3
  ledcWrite(0, _value);
#else
  analogWrite(pin, _value);
#endif
}

#if defined(ARDUINO_ARCH_ESP32)
void LedState::setPwmData()
{
#if ESP_ARDUINO_VERSION_MAJOR < 3
  ledcSetup(0, 1000, 10);
  ledcAttachPin(pin, 0);
#else
  ledcAttach(pin, 1000, 10);
#endif
}
#endif

LedState::LedState() {}

void LedState::setPin(int8_t _pin)
{
  pin = _pin;
  if (pin >= 0)
  {
    pinMode(pin, OUTPUT);
  }
}

void LedState::init(uint32_t interval, bool force)
{
  blink.detach();
  if (!use_led)
  {
    stopLed();
  }
  if (pin >= 0)
  {
#if defined(ARDUINO_ARCH_ESP32)
    setPwmData();
#endif
    toUp = false;
    writeLed(max_pwm);
    if (use_led || force)
    {
      blink.attach_ms(interval, changeLedState1);
    }
  }
}

void LedState::init()
{
  blink.detach();
  if (!use_led)
  {
    stopLed();
  }
  if (pin >= 0)
  {
    if (use_led)
    {
      pwr_value = max_pwm;
      toUp = false;
#if defined(ARDUINO_ARCH_ESP32)
      setPwmData();
#endif
      blink.attach_ms(10, changeLedState);
      writeLed(max_pwm);
    }
  }
}

void LedState::stopLed()
{
  blink.detach();
  if (pin >= 0)
  {
#if defined(ARDUINO_ARCH_ESP32) && ESP_ARDUINO_VERSION_MAJOR < 3
    ledcWrite(0, 1023);
#else
    analogWrite(pin, 1023);
#endif
  }
}

void LedState::startLed()
{
  switch (curMode)
  {
  case WIFI_AP:
    init(500);
    break;
  case WIFI_STA:
  case WIFI_AP_STA:
    init();
    break;
  default:
    stopLed();
    break;
  }
}

void LedState::digitalCheck()
{
  if (pin >= 0)
  {
    pwr_value = (toUp) ? min_pwm : max_pwm;
    toUp = !toUp;
    writeLed(pwr_value);
  }
}

void LedState::analogCheck()
{
  if (pin >= 0)
  {
    writeLed(pwr_value);

    (toUp) ? pwr_value++ : pwr_value--;
    if (pwr_value >= max_pwm || pwr_value <= min_pwm)
    {
      toUp = !toUp;
    }
  }
}

void LedState::setUseLed(bool _use)
{
  use_led = _use;
  (use_led) ? startLed() : stopLed();
}

void LedState::setLevelsForPWM(int16_t _max, int16_t _min)
{
  max_pwm = (_max < 1024) ? ((_max >= 0) ? _max : 0) : 1023;
  min_pwm = (_min < 1024) ? ((_min >= 0) ? _min : 0) : 1023;
}

// ==== WFC_Serial class =============================

bool WFC_Serial::isEnabled() const { return (serial && logOn); }
