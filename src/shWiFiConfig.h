#pragma once

#include "shWFCommon.h"
#include <Ticker.h>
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
  int16_t max_pwm = 1023; // ШИМ 10-битный (0..1023)
  int16_t min_pwm = 0;
  int8_t pwm_step = 2;
  int16_t pwr_value = max_pwm;
  void writeLed(int16_t _value);
  void setPwmData();
#if defined(ARDUINO_ARCH_ESP32)
  bool led_attached = false;
#else
  bool led_attached = true; // на ESP8266 analogWrite не требует предварительной привязки пина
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
  void setLevelsForPWM(int16_t _max, int16_t _min, int8_t _step = 2);
};

void LedState::writeLed(int16_t _value)
{
  if (!led_attached || pin < 0)
  {
    return;
  }

#if defined(ARDUINO_ARCH_ESP32) && ESP_ARDUINO_VERSION_MAJOR < 3
  ledcWrite(0, _value);
#else
  analogWrite(pin, _value);
#endif
}

void LedState::setPwmData()
{
  if (pin < 0)
  {
    led_attached = false;
    return;
  }

#if defined(ARDUINO_ARCH_ESP32)
  if (!led_attached)
  {
#if ESP_ARDUINO_VERSION_MAJOR < 3
    ledcSetup(0, 1000, 10);
    ledcAttachPin(pin, 0);
    led_attached = true;
#else
    led_attached = ledcAttach(pin, 1000, 10);
#endif
  }
#elif defined(ARDUINO_ARCH_ESP8266)
  // на ESP8266 analogWriteResolution() задает глобальную шкалу ШИМ для всех пинов
  analogWriteResolution(10);
  led_attached = true;
#endif
}

LedState::LedState() {}

void LedState::setPin(int8_t _pin)
{
#if defined(ARDUINO_ARCH_ESP32)
  if (_pin != pin)
  {
    led_attached = false; // новый пин нужно привязать к LEDC заново
  }
#endif
  pin = _pin;
  if (pin >= 0)
  {
    pinMode(pin, OUTPUT);
    setPwmData();
  }
}

void LedState::init(uint32_t interval, bool force)
{
  blink.detach();
  if (pin < 0)
  {
    return;
  }

  setPwmData();

  if (use_led || force)
  {
    toUp = false;
    writeLed(1023);
    blink.attach_ms(interval, [this]()
                    { digitalCheck(); });
  }
  else
  {
    stopLed();
  }
}

void LedState::init()
{
  blink.detach();
  if (pin < 0)
  {
    return;
  }

  setPwmData();

  if (use_led)
  {
    pwr_value = max_pwm;
    toUp = false;
    writeLed(max_pwm);
    blink.attach_ms(10, [this]()
                    { analogCheck(); });
  }
  else
  {
    stopLed();
  }
}

void LedState::stopLed()
{
  blink.detach();
  if (pin >= 0 && led_attached)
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
    pwr_value = (toUp) ? min_pwm : 1023;
    toUp = !toUp;
    writeLed(pwr_value);
  }
}

void LedState::analogCheck()
{
  if (pin >= 0)
  {
    writeLed(pwr_value);

    if (pwm_step < 1)
    {
      pwm_step = 1;
    }

    pwr_value += (toUp) ? pwm_step : -pwm_step;
    if (pwr_value >= max_pwm || pwr_value <= min_pwm)
    {
      toUp = !toUp;
      pwr_value = (pwr_value >= max_pwm) ? max_pwm : min_pwm;
    }
  }
}

void LedState::setUseLed(bool _use, WiFiMode_t _cur_mode)
{
  use_led = _use;
  setPwmData();
  (use_led) ? startLed(_cur_mode) : stopLed();
}

void LedState::setLevelsForPWM(int16_t _max, int16_t _min, int8_t _step)
{
  int16_t mx = (_max < 1024) ? ((_max >= 0) ? _max : 0) : 1023;
  int16_t mn = (_min < 1024) ? ((_min >= 0) ? _min : 0) : 1023;
  if (mx < mn)
  {
    int16_t tmp = mx;
    mx = mn;
    mn = tmp;
  }
  max_pwm = mx;
  min_pwm = mn;
  pwm_step = (_step < 1) ? 1 : ((_step > 10) ? 10 : _step);
  pwr_value = (pwr_value > max_pwm) ? max_pwm
                                    : ((pwr_value < min_pwm) ? min_pwm : pwr_value);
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
   * @param _max максимальный уровень ШИМ (для минимальной яркости светодиода); 0..1023
   * @param _min минимальный уровень ШИМ (для максимальной яркости светодиода); 0..1023
   * @param _step шаг изменения уровня ШИМ (чем больше, тем быстрее мигает светодиод); 1..10
   */
  void setLedPwmLevels(int16_t _max, int16_t _min, int8_t _step = 2);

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
   * @brief запуск подключения в режиме точки доступа
   *
   * @param ssid имя точки доступа
   * @param pass пароль для подключения к точке доступа
   * @return true
   * @return false
   */
  bool startSoftAP(const String &ssid, const String &pass);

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

  using shWiFiCommon::startSoftAP;
  using shWiFiCommon::startSTA;

protected:
  bool use_eeprom = false;

  shCrypt crypt_data;
  LedState led;

  // ==== AP + STA ================================
  bool ap_sta_mode = false;
  bool useComboMode = false;
  // ==== Other ===================================
  bool useAdmPass = false;
  String admName = WC_DEFAULT_ADMIN_NAME;
  String admPass = WC_DEFAULT_ADMIN_PASSWORD;
  bool useLed = true;
  bool ledOn = true;
  uint16_t ledMax = 1023;
  uint16_t ledMin = 0;
  uint8_t ledStep = 2;
  int8_t ledPin = -1;

  uint8_t eepromStartIndex = WC_DEFAULT_EEPROM_START_INDEX;

  String cached_realm;

  void beginImpl(const String &_config_page);

  void handleGetConfigPage();
  void handleReadSetting();
  void handleWriteSetting();
  void handleGetApList();

  bool save_config();
  bool load_config();
  bool load_config_from_eeprom(DynamicJsonDocument &doc,
                               DeserializationError &error);
  bool save_config_to_eeprom(DynamicJsonDocument &doc);

  bool readStringSetting(const DynamicJsonDocument &doc,
                         const char *key,
                         String &target,
                         uint8_t secret_idx,
                         bool encrypted,
                         uint16_t min_len,
                         uint16_t max_len,
                         bool allow_empty);
  bool readIpSetting(const DynamicJsonDocument &doc,
                     const char *key,
                     IPAddress &target);
  bool readBoolSetting(const DynamicJsonDocument &doc,
                       const char *key,
                       bool &target);
  bool readInt32Setting(const DynamicJsonDocument &doc,
                        const char *key,
                        uint32_t &target,
                        const uint32_t &_def_data);

  void readJsonSetting(DynamicJsonDocument &doc,
                       bool toReWrite = false);
  void writeSettingInJson(DynamicJsonDocument &doc,
                          bool to_crypt = false);

  bool check_access();
  void deny_access();
  String make_auth_realm();

  void led_init() override { led.init(); }
  void led_init(uint32_t interval, bool force) override { led.init(interval, force); }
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
    http_server->on(FPSTR(WFC_GET_CONFIG), HTTP_GET, [this]()
                    { handleReadSetting(); });
    // сохранение настроек
    http_server->on(FPSTR(WFC_SET_CONFIG), HTTP_POST, [this]()
                    { handleWriteSetting(); });
    // получение списка доступных точек доступа
    http_server->on(FPSTR(WFC_GET_AP_LIST), HTTP_GET, [this]()
                    { handleGetApList(); });
  }

  load_config();
}

void shWiFiConfig::handleGetConfigPage()
{
  if (!check_access())
  {
    // BASIC_AUTH_MODE (0): сервер отвечает 401 с заголовком WWW-Authenticate,
    // браузер показывает окно ввода и далее сам подставляет данные в запросы
    return http_server->requestAuthentication(BASIC_AUTH,
                                              make_auth_realm().c_str(),
                                              String(FPSTR(AUTH_FAIL_MSG)));
  }
  http_server->send_P(200, WFC_TEXT_HTML, WFC_CONFIG_PAGE);
}

void shWiFiConfig::handleReadSetting()
{
  if (!check_access())
  {
    return deny_access();
  }

  DynamicJsonDocument doc(WFC_CONFIG_SIZE);

  writeSettingInJson(doc);
  doc[wfc_use_combo_mode_str] = (uint8_t)useComboMode;
  doc[wfc_use_led_str] = (uint8_t)useLed;

  String json = "";
  serializeJson(doc, json);

  http_server->send(200, FPSTR(WFC_TEXT_JSON), json);
}

void shWiFiConfig::handleWriteSetting()
{
  if (!check_access())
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
    http_server->send(400, FPSTR(WFC_TEXT_PLAIN), F("<p align='center'>Save error, try again...</p>"));
    return;
  }

  badPassword = false;

  // определить необходимость перезагрузки модуля
  bool reconnect = (!doc[wfc_ssid_str].isNull() && staSsid != doc[wfc_ssid_str].as<String>()) ||
                   (!doc[wfc_pass_str].isNull() && staPass != doc[wfc_pass_str].as<String>());
  if (!reconnect)
  {
    reconnect = !doc[wfc_static_ip_str].isNull() &&
                staticIP != (bool)doc[wfc_static_ip_str].as<uint8_t>();
    if (!reconnect && staticIP)
    {
      IPAddress ip;
      reconnect = (ip.fromString(doc[wfc_ip_str].as<String>()) &&
                   ((uint32_t)ip != (uint32_t)staIP)) ||
                  (ip.fromString(doc[wfc_gateway_str].as<String>()) &&
                   ((uint32_t)ip != (uint32_t)staGateway)) ||
                  (ip.fromString(doc[wfc_mask_str].as<String>()) &&
                   ((uint32_t)ip != (uint32_t)staMask)) ||
                  (ip.fromString(doc[wfc_dns1_str].as<String>()) &&
                   ((uint32_t)ip != (uint32_t)staDns1)) ||
                  (ip.fromString(doc[wfc_dns2_str].as<String>()) &&
                   ((uint32_t)ip != (uint32_t)staDns2));
    }
  }
  if (!reconnect && (curMode == WIFI_AP || curMode == WIFI_AP_STA))
  {
    reconnect = (!doc[wfc_ap_ssid_str].isNull() && apSsid != doc[wfc_ap_ssid_str].as<String>()) ||
                (!doc[wfc_ap_pass_str].isNull() && apPass != doc[wfc_ap_pass_str].as<String>());
    if (!reconnect)
    {
      IPAddress ip;
      reconnect = (ip.fromString(doc[wfc_ap_ip_str].as<String>()) &&
                   ((uint32_t)ip != (uint32_t)apIP)) ||
                  (ip.fromString(doc[wfc_ap_mask_str].as<String>()) &&
                   ((uint32_t)ip != (uint32_t)apMask));
    }
  }
  if (!reconnect)
  {
    reconnect = !doc[wfc_ap_sta_mode_str].isNull() &&
                ap_sta_mode != (bool)doc[wfc_ap_sta_mode_str].as<uint8_t>();
  }

  // при получении данных из формы флаг шифрования не использовать
  doc[wfc_crypt_on_off_str] = (uint8_t)false;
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
    http_server->send(200, FPSTR(WFC_TEXT_HTML), msg);
    delay(100); // задержка, чтобы браузер успел отобразить сообщение о переподключении
    stop_wifi();
    start_wifi();
  }
  else
  {
    http_server->send(200, FPSTR(WFC_TEXT_HTML), F("<p align='center'>Save settings...</p>"));
  }
  led.setUseLed(ledOn, curMode);
}

void shWiFiConfig::handleGetApList()
{
  if (!check_access())
  {
    return deny_access();
  }

  http_server->send(200, FPSTR(WFC_TEXT_JSON), get_ap_list());
}

bool shWiFiConfig::save_config()
{
  DynamicJsonDocument doc(WFC_CONFIG_SIZE);

  // задать данные для сохранения
  writeSettingInJson(doc, crypt_data.getCryptState());

  bool result = (use_eeprom) ? save_config_to_eeprom(doc)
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

bool shWiFiConfig::load_config()
{
  bool result = false;

  DynamicJsonDocument doc(WFC_CONFIG_SIZE);
  DeserializationError error;

  result = (use_eeprom) ? load_config_from_eeprom(doc, error)
                        : load_config_from_file(doc, error);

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

bool shWiFiConfig::load_config_from_eeprom(DynamicJsonDocument &doc,
                                           DeserializationError &error)
{
  WFC_PRINTLN(F("Load WiFi settings from EEPROM"));

  // EEPROM-чтение на esp8266 работает через flash и не кормит soft WDT
  WFC_FlashWdtGuard wdt_guard;

  uint16_t len = get_json_size(eepromStartIndex);
  if (len > WFC_CONFIG_SIZE || len == 0)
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

bool shWiFiConfig::save_config_to_eeprom(DynamicJsonDocument &doc)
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

bool shWiFiConfig::readStringSetting(const DynamicJsonDocument &doc,
                                     const char *key,
                                     String &target,
                                     uint8_t secret_idx,
                                     bool encrypted,
                                     uint16_t min_len,
                                     uint16_t max_len,
                                     bool allow_empty)
{
  if (doc[key].isNull())
  {
    return (false);
  }

  String s = doc[key].as<String>();
  if (encrypted)
  {
    s = crypt_data.encode(s, secret_idx);
  }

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

bool shWiFiConfig::readIpSetting(const DynamicJsonDocument &doc,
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

bool shWiFiConfig::readBoolSetting(const DynamicJsonDocument &doc,
                                   const char *key,
                                   bool &target)
{
  if (doc[key].isNull())
  {
    return (false);
  }

  target = doc[key].as<bool>();
  return (true);
}

bool shWiFiConfig::readInt32Setting(const DynamicJsonDocument &doc,
                                    const char *key,
                                    uint32_t &target,
                                    const uint32_t &_def_data)
{
  if (doc[key].isNull() ||
      (doc[key].is<const char *>() && doc[key].as<const char *>()[0] == '\0'))
  {
    target = _def_data;
    return (false);
  }

  target = doc[key].as<uint32_t>();
  return (true);
}

void shWiFiConfig::readJsonSetting(DynamicJsonDocument &doc,
                                   bool toReWrite)
{
  bool crpt = false;

  uint32_t ci = checkInterval / 1000ul;
  if (readInt32Setting(doc, wfc_check_interval_str, ci, ci))
  {
    checkInterval = (ci > 600ul) ? 600000ul : ci * 1000ul;
  }
  uint32_t x = ledMax;
  uint32_t y = ledMin;
  uint32_t z = ledStep;
  readInt32Setting(doc, wfc_led_max_str, x, (uint32_t)ledMax);
  readInt32Setting(doc, wfc_led_min_str, y, (uint32_t)ledMin);
  readInt32Setting(doc, wfc_led_step_str, z, (uint32_t)ledStep);
  x = (x > 1023) ? 1023 : x;
  y = (y > 1023) ? 1023 : y;
  z = (z < 1) ? 1 : ((z > 10) ? 10 : z);
  setLedPwmLevels((int16_t)x, (int16_t)y, (int8_t)z);

  readBoolSetting(doc, wfc_use_combo_mode_str, useComboMode);

  readBoolSetting(doc, wfc_static_ip_str, staticIP);
  readBoolSetting(doc, wfc_ap_sta_mode_str, ap_sta_mode);
  readBoolSetting(doc, wfc_use_adm_pass_str, useAdmPass);
  readBoolSetting(doc, wfc_led_on_off_str, ledOn);
  readBoolSetting(doc, wfc_crypt_on_off_str, crpt);
  readBoolSetting(doc, wfc_switch_to_softap_str, switchToSoftApFlag);

  staMode = (useComboMode && ap_sta_mode) ? WIFI_AP_STA : WIFI_STA;

  led.setUseLed(ledOn, curMode);

  readStringSetting(doc, wfc_ap_ssid_str, apSsid, 0, crpt, 1, 32, false);
  readStringSetting(doc, wfc_ap_pass_str, apPass, 1, crpt, 0, 63, true);
  readStringSetting(doc, wfc_ssid_str, staSsid, 0, false, 0, 32, true);
  readStringSetting(doc, wfc_pass_str, staPass, 2, crpt, 0, 63, true);
  readStringSetting(doc, wfc_a_name_str, admName, 3, crpt, 5, 16, false);
  readStringSetting(doc, wfc_a_pass_str, admPass, 4, crpt, 8, 63, false);

  // имя и пароль администратора могли измениться - область авторизации нужно пересчитать
  cached_realm = "";

  readIpSetting(doc, wfc_ap_ip_str, apIP);
  readIpSetting(doc, wfc_ap_gateway_str, apGateway);
  readIpSetting(doc, wfc_ap_mask_str, apMask);
  readIpSetting(doc, wfc_ip_str, staIP);
  readIpSetting(doc, wfc_gateway_str, staGateway);
  readIpSetting(doc, wfc_mask_str, staMask);
  readIpSetting(doc, wfc_dns1_str, staDns1);
  readIpSetting(doc, wfc_dns2_str, staDns2);

  // если флаг шифрования в прочитанных настройках не совпадает с установленным, то перезаписать настройки
  if (crpt != crypt_data.getCryptState() && toReWrite)
  {
    setCryptState(crpt);
    save_config();
  }
}

void shWiFiConfig::writeSettingInJson(DynamicJsonDocument &doc, bool to_crypt)
{
  doc[wfc_ap_ssid_str] = (to_crypt) ? crypt_data.encode(apSsid, 0) : apSsid;
  doc[wfc_ap_pass_str] = (to_crypt) ? crypt_data.encode(apPass, 1) : apPass;
  doc[wfc_ssid_str] = staSsid;
  doc[wfc_pass_str] = (to_crypt) ? crypt_data.encode(staPass, 2) : staPass;
  doc[wfc_a_name_str] = (to_crypt) ? crypt_data.encode(admName, 3) : admName;
  doc[wfc_a_pass_str] = (to_crypt) ? crypt_data.encode(admPass, 4) : admPass;
  doc[wfc_ap_ip_str] = apIP.toString();
  doc[wfc_ap_gateway_str] = apGateway.toString();
  doc[wfc_ap_mask_str] = apMask.toString();
  doc[wfc_static_ip_str] = (uint8_t)staticIP;
  doc[wfc_ip_str] = staIP.toString();
  doc[wfc_gateway_str] = staGateway.toString();
  doc[wfc_mask_str] = staMask.toString();
  doc[wfc_dns1_str] = staDns1.toString();
  doc[wfc_dns2_str] = staDns2.toString();
  doc[wfc_ap_sta_mode_str] = (uint8_t)ap_sta_mode;
  doc[wfc_use_adm_pass_str] = (uint8_t)useAdmPass;
  doc[wfc_led_on_off_str] = (uint8_t)ledOn;
  doc[wfc_led_max_str] = ledMax;
  doc[wfc_led_min_str] = ledMin;
  doc[wfc_led_step_str] = ledStep;
  doc[wfc_crypt_on_off_str] = (uint8_t)crypt_data.getCryptState();
  doc[wfc_check_interval_str] = checkInterval / 1000;
  doc[wfc_switch_to_softap_str] = (uint8_t)switchToSoftApFlag;
}

// проверка права доступа к Web-интерфейсу модуля;
// доступ открыт, если парольный доступ отключен или имя/пароль администратора не заданы
bool shWiFiConfig::check_access()
{
  if (!useAdmPass || admName == "" || admPass == "")
  {
    return true;
  }

  return http_server->authenticate(admName.c_str(), admPass.c_str());
}

// отвечаем 401 с WWW-Authenticate, и браузер показывает окно ввода.
void shWiFiConfig::deny_access()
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
String shWiFiConfig::make_auth_realm()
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

bool shWiFiConfig::startSoftAP(const String &ssid, const String &pass)
{
  return (start_ap(ssid, pass));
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

void shWiFiConfig::setApStaMode(bool mode_on)
{
  ap_sta_mode = mode_on;
  staMode = (useComboMode && ap_sta_mode) ? WIFI_AP_STA : WIFI_STA;
}

void shWiFiConfig::setUseComboMode(bool mode_on)
{
  useComboMode = mode_on;
  staMode = (useComboMode && ap_sta_mode) ? WIFI_AP_STA : WIFI_STA;
}

void shWiFiConfig::setUseAdminPass(bool pass_on) { useAdmPass = pass_on; }

void shWiFiConfig::setUseLed(bool _use, int8_t _pin)
{
  ledPin = _pin;
  useLed = (ledPin >= 0) ? _use : false;
  led.setPin(_pin);
  if (!useLed)
  {
    led.setUseLed(useLed, curMode);
    setLedOnMode(false);
  }
}

void shWiFiConfig::setLedOnMode(bool mode_on)
{
  ledOn = mode_on;
  led.setUseLed(mode_on, curMode);
}

void shWiFiConfig::setLedPwmLevels(int16_t _max, int16_t _min, int8_t _step)
{
  int16_t mx = (_max < 1024) ? ((_max >= 0) ? _max : 0) : 1023;
  int16_t mn = (_min < 1024) ? ((_min >= 0) ? _min : 0) : 1023;
  if (mx < mn)
  {
    int16_t tmp = mx;
    mx = mn;
    mn = tmp;
  }
  ledMax = mx;
  ledMin = mn;
  ledStep = (_step < 1) ? 1 : ((_step > 10) ? 10 : _step);
  led.setLevelsForPWM(ledMax, ledMin, ledStep);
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
  if (check_access())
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
