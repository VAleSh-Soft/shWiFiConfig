#pragma once

#include "shWFCommon.h"
#include "extras/c_page_mini.h"

// ==== shWiFiConfigMini class =======================

class shWiFiConfigMini : public shWiFiCommon
{
public:
  /**
   * @brief конструктор
   */
  shWiFiConfigMini() : shWiFiCommon() {};

  /**
   * @brief инициализация модуля с сохранением настроек в файловой системе
   *
   * @param _server ссылка на экземпляр Web-сервера
   * @param _file_system ссылка на экземпляр файловой системы модуля
   * @param _config_page адрес страницы Web-интерфейса модуля
   */
  void begin(shWebServer *_server,
             FS *_file_system,
             const String &_config_page = "/wifi_config");

  /**
   * @brief обработка событий модуля
   */
  void tick();

  /**
   * @brief загрузка настроек, сохраненных в файловой системе
   */
  bool loadConfig();

  /**
   * @brief сохранение настроек модуля в файловой системе
   */
  bool saveConfig();

protected:
  void beginImpl(const String &_config_page);

  void handleGetConfigPage();
  void handleReadSetting();
  void handleWriteSetting();
  void handleGetApList();

  bool save_config();
  bool load_config();

  void readJsonSetting(DynamicJsonDocument &doc);
  void writeSettingInJson(DynamicJsonDocument &doc);

  bool readStringSetting(const DynamicJsonDocument &doc,
                         const char *key,
                         String &target,
                         uint16_t min_len,
                         uint16_t max_len,
                         bool allow_empty);
  bool readIpSetting(const DynamicJsonDocument &doc,
                     const char *key,
                     IPAddress &target);

};

// ==== protected ====================================

void shWiFiConfigMini::beginImpl(const String &_config_page)
{
  WiFi.mode(curMode);

  if (http_server != NULL)
  {
    // вызов страницы настройки WiFi
    http_server->on(_config_page, HTTP_GET, [this]()
                    { handleGetConfigPage(); });
    // заполнение полей страницы настройки WiFi
    http_server->on("/wifi_getconfig", HTTP_GET, [this]()
                    { handleReadSetting(); });
    // сохранение настроек
    http_server->on("/wifi_setconfig", HTTP_POST, [this]()
                    { handleWriteSetting(); });
    // получение списка доступных точек доступа
    http_server->on("/wifi_getaplist", HTTP_GET, [this]()
                    { handleGetApList(); });
  }

  load_config();
}

void shWiFiConfigMini::handleGetConfigPage()
{
  http_server->send_P(200, TEXT_HTML, MINI_CONFIG_PAGE);
}

void shWiFiConfigMini::handleReadSetting()
{
  DynamicJsonDocument doc(WFC_CONFIG_SIZE);

  // настройки для страницы передаются в открытом виде
  writeSettingInJson(doc);

  String json = "";
  serializeJson(doc, json);

  http_server->send(200, FPSTR(TEXT_JSON), json);
}

void shWiFiConfigMini::handleWriteSetting()
{
  String json;
  if (!check_http_data(json))
  {
    return;
  }

  DynamicJsonDocument doc(WFC_CONFIG_SIZE);

  if (!check_serialisation_data(doc, json))
  {
    http_server->send(400, TEXT_PLAIN, F("<p align='center'>Save error, try again...</p>"));
    return;
  }

  badPassword = false;

  // определить необходимость перезагрузки модуля
  bool reconnect = (!doc[ssid_str].isNull() && staSsid != doc[ssid_str].as<String>()) ||
                   (!doc[pass_str].isNull() && staPass != doc[pass_str].as<String>());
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

  readJsonSetting(doc);
  save_config();

  http_server->client().setNoDelay(true);
  // если изменили опции, требующие переподключения, переподключить модуль
  if (reconnect)
  {
    String msg = F("The module will be reconnected, wait...");
    WFC_PRINTLN("");
    WFC_PRINTLN(msg);
    WFC_PRINTLN("");
    http_server->send(200, TEXT_HTML, ("<p align='center'>" + msg + "</p>"));
    delay(100); // задержка, чтобы браузер успел отобразить сообщение о переподключении
    stop_wifi();
    start_wifi();
  }
  else
  {
    http_server->send(200, TEXT_HTML, F("<p align='center'>Save settings...</p>"));
  }
}

void shWiFiConfigMini::handleGetApList()
{
  http_server->send(200, FPSTR(TEXT_JSON), get_ap_list());
}

bool shWiFiConfigMini::save_config()
{
  DynamicJsonDocument doc(WFC_CONFIG_SIZE);

  // задать данные для сохранения
  writeSettingInJson(doc);

  bool result = save_config_to_file(doc);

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

bool shWiFiConfigMini::load_config()
{
  bool result = false;

  DynamicJsonDocument doc(WFC_CONFIG_SIZE);
  DeserializationError error;

  result = load_from_file(doc, error);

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
    {
      readJsonSetting(doc);
    }
    result = !error;

    if (result)
    {
      WFC_PRINTLN(F("OK"));
    }
  }

  return (result);
}

void shWiFiConfigMini::readJsonSetting(DynamicJsonDocument &doc)
{
  readStringSetting(doc, ap_ssid_str, apSsid, 1, 32, false);
  readStringSetting(doc, ap_pass_str, apPass, 0, 63, true);
  readStringSetting(doc, pass_str, staPass, 0, 63, true);
  // для staSsid ограничение не ставится - так же, как в setStaSsid()
  readStringSetting(doc, ssid_str, staSsid, 0, 255, true);

  readIpSetting(doc, ap_ip_str, apIP);
  readIpSetting(doc, ap_gateway_str, apGateway);
  readIpSetting(doc, ap_mask_str, apMask);
}

void shWiFiConfigMini::writeSettingInJson(DynamicJsonDocument &doc)
{
  doc[ap_ssid_str] = apSsid;
  doc[ap_pass_str] = apPass;
  doc[ap_ip_str] = apIP.toString();
  doc[ap_gateway_str] = apGateway.toString();
  doc[ap_mask_str] = apMask.toString();
  doc[ssid_str] = staSsid;
  doc[pass_str] = staPass;
}

bool shWiFiConfigMini::readStringSetting(const DynamicJsonDocument &doc,
                                         const char *key,
                                         String &target,
                                         uint16_t min_len,
                                         uint16_t max_len,
                                         bool allow_empty)
{
  if (doc[key].isNull())
  {
    return (false);
  }

  String s = doc[key].as<String>();

  // контроль длин: запрос может прийти мимо Web-интерфейса, где валидация
  // не выполняется; невалидное значение отбрасывается, переменная сохраняет
  // прежнее значение
  bool valid = (s.length() == 0 && allow_empty) ||
               (s.length() >= min_len && s.length() <= max_len);
  if (!valid)
  {
    WFC_PRINT(F("Invalid value length: "));
    WFC_PRINTLN(key);
    return (false);
  }

  target = s;
  return (true);
}

bool shWiFiConfigMini::readIpSetting(const DynamicJsonDocument &doc,
                                     const char *key,
                                     IPAddress &target)
{
  if (doc[key].isNull())
  {
    return (false);
  }

  IPAddress ip;
  if (!ip.fromString(doc[key].as<String>()))
  {
    return (false);
  }

  target = ip;
  return (true);
}

// === public ========================================

void shWiFiConfigMini::tick()
{
  check_sta_connection();
  check_http_handle();
}

bool shWiFiConfigMini::loadConfig()
{
  return (load_config());
}

bool shWiFiConfigMini::saveConfig()
{
  return (save_config());
}

void shWiFiConfigMini::begin(shWebServer *_server,
                             FS *_file_system,
                             const String &_config_page)
{
  file_system = _file_system;
  http_server = _server;
  beginImpl(_config_page);
}
