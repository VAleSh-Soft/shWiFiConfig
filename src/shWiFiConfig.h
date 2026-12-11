#pragma once

#include <Arduino.h>
#include <Ticker.h>
#include "shWFCommon.h"
#include "_eeprom.h"
#include "_crypt.h"
#include "extras/c_page.h"
#include "extras/other_page.h"

// ===================================================

#define WC_DEFAULT_ADMIN_NAME "admin"
#define WC_DEFAULT_ADMIN_PASSWORD "12345678"
#define WC_DEFAULT_EEPROM_START_INDEX 0

// ==== LedState class ===============================

class LedState
{
private:
  Ticker blink;
  bool toUp = false;
  int8_t pin = -1;
  bool use_led = true;
  int16_t max_pwm = 250;
  int16_t min_pwm = 0;
  int16_t pwr_value = max_pwm;

  void writeLed(int16_t _value);
#if defined(ARDUINO_ARCH_ESP32)
  void setPwmData();
#endif
public:
  LedState();
  void setPin(int8_t _pin);
  void init(uint32_t interval, bool force = false);
  void init();
  void stopLed();
  void startLed(WiFiMode_t _cur_mode);
  void digitalCheck();
  void analogCheck();
  void setUseLed(bool _use, WiFiMode_t _cur_mode);
  void setLevelsForPWM(int16_t _max, int16_t _min);
};

static LedState led;

static void changeLedState() { led.analogCheck(); }
static void changeLedState1() { led.digitalCheck(); }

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

void LedState::startLed(WiFiMode_t _cur_mode)
{
  switch (_cur_mode)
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

void LedState::setUseLed(bool _use, WiFiMode_t _cur_mode)
{
  use_led = _use;
  (use_led) ? startLed(_cur_mode) : stopLed();
}

void LedState::setLevelsForPWM(int16_t _max, int16_t _min)
{
  max_pwm = (_max < 1024) ? ((_max >= 0) ? _max : 0) : 1023;
  min_pwm = (_min < 1024) ? ((_min >= 0) ? _min : 0) : 1023;
}

// ==== shWiFiConfig class ===========================
class shWiFiConfig : public shWiFiCommon
{
public:
  /**
   * @brief конструктор
   *
   */
  shWiFiConfig();

  /**
   * @brief конструктор
   *
   * @param adm_name логин для входа в Web-интерфейс
   * @param adm_pass пароль для входа в Web-интерфейс
   */
  shWiFiConfig(const String &adm_name, const String &adm_pass);

  /**
   * @brief установка интервала проверки состояния соединения; значение по
   *        умолчанию - 30 сек (30000 мсек); максимальное значение - 600 сек
   *        (600000 мсек); при попытке установить значение меньше одной секунды
   *        (_timer < 1000) будет установлен нулевой интервал, и проверка
   *        состояния соединения выполняться не будет
   *
   * @param _timer новое значение интервала в милисекундах
   */
  void setCheckTimer(uint32_t _timer);

  /**
   * @brief включение/отключение шифрования паролей
   *
   * @param _state true - включено; false - выключено
   * @param _crypt_key ключ для шифрования паролей; если оставить пустым, будет использоваться пароль по умолчанию
   */
  void setCryptState(bool _state, const String &_crypt_key = "");

  /**
   * @brief установить имя точки доступа, создаваемой модулем
   *
   * @param ssid новое имя (SSID)
   */
  void setApSsid(const String &ssid);

  /**
   * @brief установить пароль для подключения к точке доступа, создаваемой модулем
   *
   * @param pass новый пароль
   */
  void setApPass(const String &pass);

  /**
   * @brief установки имени WiFi-сети (SSID) для подключения
   *
   * @param ssid SSID
   */
  void setStaSsid(const String &ssid);

  /**
   * @brief установка пароля для подключения к заданной WiFi-сети
   *
   * @param pass пароль
   */
  void setStaPass(const String &pass);

  /**
   * @brief установка IP-адреса точки доступа, создаваемой модулем
   *
   * @param ip новый IP-адрес
   */
  void setApIP(const IPAddress &ip);

  /**
   * @brief установка адреса шлюза точки доступа, создаваемой модулем
   *
   * @param gateway IP-адрес шлюза
   */
  void setApGateway(const IPAddress &gateway);

  /**
   * @brief установка маски сети точки доступа, создаваемой модулем
   *
   * @param mask маска сети
   */
  void setApMask(const IPAddress &mask);

  /**
   * @brief установить статический IP, с которым модуль будет подключаться к заданной WiFi-сети
   *
   * @param  ip IP
   */
  void setStaIP(const IPAddress &ip);

  /**
   * @brief установить адрес шлюза, с которым модуль будет подключаться к заданной WiFi-сети
   *
   * @param  gateway адрес шлюза
   */
  void setStaGateway(const IPAddress &gateway);

  /**
   * @brief установить маску сети, с которой модуль будет подключаться к заданной WiFi-сети
   *
   * @param  mask маска сети
   */
  void setStaMask(const IPAddress &mask);

  /**
   * @brief установить адрес DNS1 WiFi-сети, к которой подключается модуль
   *
   * @param  dns1 адрес DNS1
   */
  void setStaDns1(const IPAddress &dns1);

  /**
   * @brief установить адрес DNS2 WiFi-сети, к которой подключается модуль
   *
   * @param  dns2 адрес DNS2
   */
  void setStaDns2(const IPAddress &dns2);

  /**
   * @brief включить/отключить ручную установку IP-адреса, с которой модуль будет подключаться к заданной WiFi-сети
   *
   * @param static_ip true - включить, false- отключить
   */
  void setStaticIpMode(bool static_ip);

  /**
   * @brief включить/отключить комбинированный режим (AP + STA)
   *
   * @param mode_on true - включить, false- отключить
   */
  void setApStaMode(bool mode_on);

  /**
   * @brief включить возможность использования комбинированного режима (AP + STA); при ключении этой опции в Web-интерфейсе появляется дополнительная вкладка, в которой можно управлять режимом
   *
   * @param mode_on true - включить, false- отключить
   */
  void setUseComboMode(bool mode_on);

  /**
   * @brief использовать или нет парольный доступ к Web-интерфейсу
   *
   * @param pass_on true - включить, false- отключить
   */
  void setUseAdminPass(bool pass_on);

  /**
   * @brief включить возможность использования светодиода для индикации режима работы модуля; при включении опции во вкладке "Разное" Web-интерфейса появляется соответствующий чек-бокс
   *
   * @param _use true - включить, false- отключить
   * @param _pin номер пина, к которому подключается светодиод; светодиод управляется низким уровнем, т.е. подключается к пину катодом
   */
  void setUseLed(bool _use, int8_t _pin = -1);

  /**
   * @brief включить/отключить индикаторный светодиод
   *
   * @param mode_on true - включить, false- отключить
   */
  void setLedOnMode(bool mode_on);

  /**
   * @brief установить значения ШИМ для максимальной и минимальной яркости индикаторного светодиода в режиме подключения к точке доступа (STA); т.к. светодиод подключается в обратной полярности (катодом к пину, анодом к VCC), максимальной яркости светодиода будет соответствовать минимальное значение ШИМ; максимальные значения - 1023
   *
   * @param _max максимальный уровень ШИМ (для минимальной яркости светодиода)
   * @param _min минимальный уровень ШИМ (для максимальной яркости светодиода)
   */
  void setLedPwmLevels(int16_t _max, int16_t _min);

  /**
   * @brief установить логин и пароль для доступа к Web-тнтерфейсу модуля
   *
   * @param name логин
   * @param pass пароль
   */
  void setAdminData(const String &name, const String &pass);

  /**
   * @brief получение текущего интервала проверки состояния соединения
   *
   * @return uint32_t в милисекундах
   */
  uint32_t getCheckTimer();

  /**
   * @brief подключение заданного IP-адреса точки доступа, создаваемой модулем
   *
   * @return IPAddress
   */
  IPAddress getApIP();

  /**
   * @brief получение адреса шлюза точки доступа, создаваемой модулем
   *
   * @return IPAddress
   */
  IPAddress getApGateway();

  /**
   * @brief получение маски сети точки доступа, создаваемой модулем
   *
   * @return IPAddress
   */
  IPAddress getApMask();

  /**
   * @brief получение статического IP-адреса, заданного для модуля
   *
   * @return IPAddress
   */
  IPAddress getStaIP();

  /**
   * @brief получение адреса шлюза, заданного для модуля
   *
   * @return IPAddress
   */
  IPAddress getStaGateway();

  /**
   * @brief получение маски сети, заданной для модуля
   *
   * @return IPAddress
   */
  IPAddress getStaMask();

  /**
   * @brief получение DNS1 сети, заданной для модуля
   *
   * @return IPAddress
   */
  IPAddress getStaDns1();

  /**
   * @brief получение DNS2 сети, заданной для модуля
   *
   * @return IPAddress
   */
  IPAddress getStaDns2();

  /**
   * @brief используется или нет статический адрес при подключении модуля к WiF-сети
   *
   * @return true
   * @return false
   */
  bool getStaticIpMode();

  /**
   * @brief включен или нет комбинированный режим работы модуля (AP + STA)
   *
   * @return true
   * @return false
   */
  bool getApStaMode();

  /**
   * @brief включена или нет возможность использования комбинированного режима работы модуля (AP + STA)
   *
   * @return true
   * @return false
   */
  bool getUseComboMode();

  /**
   * @brief включен или нет парольный доступ к Web-интерфейсу модуля
   *
   * @return true
   * @return false
   */
  bool getUseAdminPass();

  /**
   * @brief получить текущий пароль администратора для доступа к Web-интерфейсу модуля
   *
   * @return String
   */
  String getAdminPass();

  /**
   * @brief получить текущий логин для доступа к Web-интерфейсу модуля
   *
   * @return String
   */
  String getAdminName();

  /**
   * @brief разрешено или нет использование индикаторного светодиода
   *
   * @return true
   * @return false
   */
  bool getUseLed();

  /**
   * @brief включена или нет светодиодная индикация режимов работы модуля
   *
   * @return true
   * @return false
   */
  bool getLedOnMode();

  /**
   * @brief получение номера пина для подключения светодиода
   *
   * @return int8_t
   */
  int8_t getLedPin();

  /**
   * @brief установить параметры точки доступа, создаваемой модулем; будут установлены IP и адрес шлюза 192.168.4.1, маска сети 255.255.255.0
   *
   */
  void setApConfig();

  /**
   * @brief установить параметры точки доступа, создаваемой модулем
   *
   * @param ip IP-адрес точки доступа; адрес шлюза будет установлен такой же, маска сети 255.255.255.0
   */
  void setApConfig(const IPAddress &ip);

  /**
   * @brief установить параметры точки доступа, создаваемой модулем
   *
   * @param ip IP-адрес точки доступа
   * @param gateway адрес шлюза
   * @param mask маска сети
   */
  void setApConfig(const IPAddress &ip,
                   const IPAddress &gateway,
                   const IPAddress &mask);

  /**
   * @brief установить параметры сети, будут установлены параметры, сохраненные в настройках
   *
   */
  void setStaConfig();

  /**
   * @brief установить параметры сети
   *
   * @param ip IP-адрес модуля
   * @param gateway адрес шлюза
   * @param mask маска сети
   * @param dns1 адрес DNS1
   * @param dns2 адрес DNS2
   */
  void setStaConfig(const IPAddress &ip,
                    const IPAddress &gateway,
                    const IPAddress &mask,
                    const IPAddress &dns1 = IPAddress(0, 0, 0, 0),
                    const IPAddress &dns2 = IPAddress(0, 0, 0, 0));

  /**
   * @brief инициализация модуля с сохранением настроек в файловой системе
   *
   * @param _server ссылка на экземпляр Web-сервера, с которым будет работать конфиг
   * @param _file_system ссылка на экземпляр файловой системы модуля для сохранения файла с настройками
   * @param _config_page адрес страницы Web-интерфейса модуля
   */
  void begin(shWebServer *_server, FS *_file_system, const String &_config_page = "/wifi_config");

  /**
   * @brief инициализация модуля с сохранением настроек в EEPROM
   *
   * @param _server ссылка на экземпляр Web-сервера, с которым будет работать конфиг
   * @param _config_page адрес страницы Web-интерфейса модуля
   */
  void begin(shWebServer *_server, const String &_config_page = "/wifi_config");

  /**
   * @brief инициализация EEPROM
   *
   * @param _add_eeprom_size дополнительный размер под EEPROM (0..3070 байт)
   */
  void eepromInit(uint16_t _add_eeprom_size = 0);

  /**
   * @brief установить индекс в EEPROM, с которого будет сохраняться конфигурация модуля
   *
   * @param _eeprom_start_index индекс в EEPROM, с которого будет сохраняться конфигурация модуля
   */
  void setEepromStartIndex(uint16_t _eeprom_start_index);

  /**
   * @brief обработка событий модуля
   *
   */
  void tick();

  /**
   * @brief загрузка настроек, сохраненных в файле или EEPROM
   *
   * @return true
   * @return false
   */
  bool loadConfig();

  /**
   * @brief сохранение настроек модуля в файл или EEPROM
   *
   * @return true
   * @return false
   */
  bool saveConfig();

  /**
   * @brief запуск подключения в режиме точки доступа с именем точки доступа и паролем, сохраненными в настройках
   *
   * @return true
   * @return false
   */
  bool startSoftAP();

  /**
   * @brief запуск подключения в режиме точки доступа
   *
   * @param ssid имя точки доступа
   * @param pass пароль для подключения к точке доступа
   * @return true
   * @return false
   */
  bool startSoftAP(const String &ssid, const String &pass);

  /**
   * @brief подключение к WiFi-сети, сохраненной в настройках
   *
   * @return true
   * @return false
   */
  bool startSTA();

  /**
   * @brief подключение к WiFi-сети
   *
   * @param ssid имя сети (SSID)
   * @param pass пароль для подключения к сети
   * @return true
   * @return false
   */
  bool startSTA(const String &ssid, const String &pass);

  /**
   * @brief проверка состояния соединения
   *
   */
  void checkStaConnection();

  /**
   * @brief включить/выключить переключение в режим точки доступа после потери WiFi-соединения
   *
   * @param _flag true - переключать в режим точки доступа, false - не переключать
   */
  void setSwitchToSoftApMode(bool _flag = true);

  /**
   * @brief получение состояния опции переключения в режим точки доступа после потери соединения
   *
   * @return true
   * @return false
   */
  bool getSwitchToSoftApMode();

  /**
   * @brief проверка авторизации пользователя для защиты пользовательских страниц
   * Web-сервера.
   *
   * Все страницы, которые регистрирует сама библиотека, защищены автоматически.
   * Страницы, которые вы регистрируете сами через server.on(...), этой проверкой
   * не оборачиваются, поэтому их нужно защищать явно, вызвав этот метод в самом
   * начале обработчика.
   *
   * Метод выполняет проверку и в случае неудачи САМ отправляет браузеру ответ
   * 401 с запросом базовой авторизации, поэтому при отрицательном результате
   * в обработчике остаётся только прервать выполнение (return).
   *
   * @return true - пользователь авторизован (или парольный доступ отключен),
   *         false - ответ браузеру уже отправлен, следующий код пропускается
   *
   * @code
   * server.on("/other", HTTP_GET, []() {
   *   if (!myWiFi.isAuthenticated()) return;   // 401 отправит библиотека
   *   server.send(200, "text/html", "<html>...");
   * });
   * @endcode
   */
  bool isAuthenticated();

protected:
  bool use_eeprom = false;

  // ==== STA =====================================
  IPAddress staIP{192, 168, 0, 50};
  IPAddress staGateway{192, 168, 0, 1};
  IPAddress staMask{255, 255, 255, 0};
  IPAddress staDns1{192, 168, 0, 1};
  IPAddress staDns2{(uint32_t)0};
  // ==== AP + STA ================================
  bool ap_sta_mode = false;
  bool useComboMode = false;
  // ==== Other ===================================
  bool useAdmPass = false;
  String admName = WC_DEFAULT_ADMIN_NAME;
  String admPass = WC_DEFAULT_ADMIN_PASSWORD;
  bool useLed = true;
  bool ledOn = true;
  int8_t ledPin = -1;

  uint8_t eepromStartIndex = WC_DEFAULT_EEPROM_START_INDEX;

  void beginImpl(const String &_config_page);

  void handleGetConfigPage();
  void handleReadSetting();
  void handleWriteSetting();
  void handleGetApList();

  bool save_config();
  bool load_config();

  void readJsonSetting(DynamicJsonDocument &doc,
                       bool toReWrite = false);
  void writeSettingInJson(DynamicJsonDocument &doc,
                          bool to_crypt = false);
};

// ==== protected ====================================

void shWiFiConfig::beginImpl(const String &_config_page)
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

void shWiFiConfig::handleGetConfigPage()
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

void shWiFiConfig::handleReadSetting()
{
  if (!check_credentials())
  {
    return deny_access();
  }

  DynamicJsonDocument doc(WFC_CONFIG_SIZE);

  writeSettingInJson(doc);
  doc[use_combo_mode_str] = (uint8_t)useComboMode;
  doc[use_led_str] = (uint8_t)useLed;

  String json = "";
  serializeJson(doc, json);

  http_server->send(200, FPSTR(TEXT_JSON), json);
}

void shWiFiConfig::handleWriteSetting()
{
  if (!check_credentials())
  {
    return deny_access();
  }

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
    delay(100); // задержка, чтобы браузер успел отобразить сообщение о переподключении
    stop_wifi();
    start_wifi();
  }
  else
  {
    http_server->send(200, TEXT_HTML, F("<p align='center'>Save settings...</p>"));
  }
  led.setUseLed(ledOn);
}

void shWiFiConfig::handleGetApList()
{
  if (!check_credentials())
  {
    return deny_access();
  }

  http_server->send(200, FPSTR(TEXT_JSON), get_ap_list());
}

bool shWiFiConfig::save_config()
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

bool shWiFiConfig::load_config()
{
  bool result = false;

  DynamicJsonDocument doc(WFC_CONFIG_SIZE);
  DeserializationError error;

  result = load_from_file(doc, error);

  if (!result)
  {
    result = save_config();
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

// === public ========================================

shWiFiConfig::shWiFiConfig()
{
  WiFi.mode(curMode);
}

shWiFiConfig::shWiFiConfig(const String &adm_name, const String &adm_pass)
{
  WiFi.mode(curMode);
  setAdminData(adm_name, adm_pass);
}

void shWiFiConfig::checkStaConnection()
{
  check_sta_connection();
  if (curMode == WIFI_AP)
  {
    // вернуть блинк светодиода по умолчанию для точки доступа ))
    led.init(500);
  }
}

void shWiFiConfig::eepromInit(uint16_t _add_eeprom_size)
{
  start_eeprom(WFC_CONFIG_SIZE + _add_eeprom_size);
}

void shWiFiConfig::setEepromStartIndex(uint16_t _eeprom_start_index)
{
  eepromStartIndex = _eeprom_start_index;
}

void shWiFiConfig::tick()
{
  checkStaConnection();
  check_http_handle();
}

bool shWiFiConfig::loadConfig()
{
  return (load_config());
}

bool shWiFiConfig::saveConfig()
{
  return (save_config());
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

void shWiFiConfig::setCheckTimer(uint32_t _timer)
{
  checkInterval = (_timer > (uint32_t)600000) ? (uint32_t)600000
                  : (_timer < 1000)           ? (uint32_t)0
                                              : _timer;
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

void shWiFiConfig::setApSsid(const String &ssid)
{
  if (check_ssid_length(ssid))
  {
    apSsid = ssid;
  }
  else
  {
    apSsid = WC_DEFAULT_AP_SSID;
  }
}

void shWiFiConfig::setApPass(const String &pass)
{
  if (check_pass_length(pass) || pass.length() == 0)
  {
    apPass = pass;
  }
}

void shWiFiConfig::setStaSsid(const String &ssid) { staSsid = ssid; }

void shWiFiConfig::setStaPass(const String &pass) { staPass = pass; }

void shWiFiConfig::setApIP(const IPAddress &ip) { apIP = ip; }

void shWiFiConfig::setApGateway(const IPAddress &gateway) { apGateway = gateway; };

void shWiFiConfig::setApMask(const IPAddress &mask) { apMask = mask; }

void shWiFiConfig::setStaIP(const IPAddress &ip) { staIP = ip; }

void shWiFiConfig::setStaGateway(const IPAddress &gateway) { staGateway = gateway; }

void shWiFiConfig::setStaMask(const IPAddress &mask) { staMask = mask; }

void shWiFiConfig::setStaDns1(const IPAddress &dns1) { staDns1 = dns1; }

void shWiFiConfig::setStaDns2(const IPAddress &dns2) { staDns2 = dns2; }

void shWiFiConfig::setStaticIpMode(bool static_ip) { staticIP = static_ip; }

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

IPAddress shWiFiConfig::getApIP() { return (apIP); }

IPAddress shWiFiConfig::getApGateway() { return (apGateway); };

IPAddress shWiFiConfig::getApMask() { return (apMask); }

IPAddress shWiFiConfig::getStaIP() { return (staIP); }

IPAddress shWiFiConfig::getStaGateway() { return (staGateway); }

IPAddress shWiFiConfig::getStaMask() { return (staMask); }

IPAddress shWiFiConfig::getStaDns1() { return staDns1; }

IPAddress shWiFiConfig::getStaDns2() { return staDns2; }

bool shWiFiConfig::getStaticIpMode() { return (staticIP); }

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
  WiFi.softAPConfig(apIP, apGateway, apMask);
}

void shWiFiConfig::setApConfig(const IPAddress &ip)
{
  WiFi.softAPConfig(ip, ip, (IPAddress(255, 255, 255, 0)));
}

void shWiFiConfig::setApConfig(const IPAddress &ip,
                               const IPAddress &gateway,
                               const IPAddress &mask)
{
  WiFi.softAPConfig(ip, gateway, mask);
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
  http_server = _server;
  use_eeprom = false;

  beginImpl(_config_page);
}

void shWiFiConfig::begin(shWebServer *_server, const String &_config_page)
{
  file_system = NULL;
  http_server = _server;
  use_eeprom = true;
  beginImpl(_config_page);
}

void shWiFiConfig::setSwitchToSoftApMode(bool _flag)
{
  switchToSoftApFlag = _flag;
}

bool shWiFiConfig::getSwitchToSoftApMode()
{
  return switchToSoftApFlag;
}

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

// ===================================================
