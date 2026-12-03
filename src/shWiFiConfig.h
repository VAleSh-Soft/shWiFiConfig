#pragma once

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
#include <Ticker.h>

// ===================================================

#define WC_DEFAULT_AP_SSID "WIFI_AP_"
#define WC_DEFAULT_AP_PASSWORD "12345678"
#define WC_DEFAULT_ADMIN_NAME "admin"
#define WC_DEFAULT_ADMIN_PASSWORD "12345678"
#define WC_DEFAULT_EEPROM_START_INDEX 0
#define WC_DEFAULT_CHECK_INTERVAL 30000ul

// ===================================================

#if defined(ARDUINO_ARCH_ESP32)
typedef WebServer shWebServer;
#else
typedef ESP8266WebServer shWebServer;
#endif

// ==== shWiFiConfig class ===========================
class shWiFiConfig
{
private:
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
   * @brief установка интервала проверки состояния соединения; значение по умолчанию - 30 сек (30000 мсек); максимальное значение - 600 сек (600000 мсек)
   *
   * @param _timer новое значение интервала в милисекундах
   */
  void setCheckTimer(uint32_t _timer);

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
   * @brief включение/отключение шифрования паролей
   *
   * @param _state true - включено; false - выключено
   * @param _crypt_key ключ для шифрования паролей; если оставить пустым, будет использоваться пароль по умолчанию
   */
  void setCryptState(bool _state, const String &_crypt_key = "");

  /**
   * @brief отключение режима сна WiFi
   *
   * @param _flag true - WiFi никогда не отключается, false - WiFi работает в режиме Modem-sleep
   */
  void setNoWiFiSleepMode(bool _flag = true);

  /**
   * @brief установить имя точки доступа, создаваемой модулем
   *
   * @param ap_ssid новое имя (SSID)
   */
  void setApSsid(const String &ap_ssid);

  /**
   * @brief установить пароль для подключения к точке доступа, создаваемой модулем
   *
   * @param ap_pass новый пароль
   */
  void setApPass(const String &ap_pass);

  /**
   * @brief установка IP-адреса точки доступа, создаваемой модулем
   *
   * @param ap_ip новый IP-адрес
   */
  void setApIP(const IPAddress &ap_ip);

  /**
   * @brief установка адреса шлюза точки доступа, создаваемой модулем
   *
   * @param ap_gateway IP-адрес шлюза
   */
  void setApGateway(const IPAddress &ap_gateway);

  /**
   * @brief установка маски сети точки доступа, создаваемой модулем
   *
   * @param ap_mask маска сети
   */
  void setApMask(const IPAddress &ap_mask);

  /**
   * @brief установки имени WiFi-сети (SSID) для подключения
   *
   * @param sta_ssid SSID
   */
  void setStaSsid(const String &sta_ssid);

  /**
   * @brief установка пароля для подключения к заданной WiFi-сети
   *
   * @param sta_pass пароль
   */
  void setStaPass(const String &sta_pass);

  /**
   * @brief установить статический IP, с которым модуль будет подключаться к заданной WiFi-сети
   *
   * @param sta_ip IP
   */
  void setStaIP(const IPAddress &sta_ip);

  /**
   * @brief установить адрес шлюза, с которым модуль будет подключаться к заданной WiFi-сети
   *
   * @param sta_gateway адрес шлюза
   */
  void setStaGateway(const IPAddress &sta_gateway);

  /**
   * @brief установить маску сети, с которой модуль будет подключаться к заданной WiFi-сети
   *
   * @param sta_mask маска сети
   */
  void setStaMask(const IPAddress &sta_mask);

  /**
   * @brief установить адрес DNS1 WiFi-сети, к которой подключается модуль
   *
   * @param sta_dns1 адрес DNS1
   */
  void setStaDns1(const IPAddress &sta_dns1);

  /**
   * @brief установить адрес DNS2 WiFi-сети, к которой подключается модуль
   *
   * @param sta_dns2 адрес DNS2
   */
  void setStaDns2(const IPAddress &sta_dns2);

  /**
   * @brief включить/отключить ручную установку IP-адреса, с которой модуль будет подключаться к заданной WiFi-сети
   *
   * @param static_ip true - включить, false- отключить
   */
  void setStaticIpMode(bool static_ip);

  /**
   * @brief установить имя файла для сохранения настроек
   *
   * @param file_name
   */
  void setConfigFileName(const String &file_name);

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
   * @brief установить данные WiFi-сети, к которой будет подключаться модуль
   *
   * @param ssid имя сети (SSID)
   * @param pass пароль для подключения к сети
   */
  void setStaSsidData(const String &ssid, const String &pass);

  /**
   * @brief установить данные точки доступа, которую будет создавать модуль
   *
   * @param ssid имя точки доступа (SSID)
   * @param pass пароль для подключения к точке доступа
   */
  void setApSsidData(const String &ssid, const String &pass);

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
   * @brief включена или нет выдача сообщений о работе модуля через Serial
   *
   * @return true
   * @return false
   */
  bool getLogOnState();

  /**
   * @brief получение текущего режима работы WiFi-модуля
   *
   * @return WiFiMode_t
   */
  WiFiMode_t getCurMode();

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
   * @brief получение текущего имени файла для сохранения настроек модуля
   *
   * @return String
   */
  String getConfigFileName();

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
};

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
  void startLed();
  void digitalCheck();
  void analogCheck();
  void setUseLed(bool _use);
  void setLevelsForPWM(int16_t _max, int16_t _min);
};

// ==== WFC_Serial class =============================

class WFC_Serial
{
private:
#ifdef SH_LOG_OFF
  Print *serial = nullptr;
  bool logOn = false;
#else
  Print *serial = &Serial;
  bool logOn = true;
#endif
public:
  WFC_Serial() = default;
  void setSerial(Print *_serial);
  void setLogOnOff(bool _logOn);
  bool getLogOnOff() const;
  bool isEnabled() const;
  template <typename T>
  void wfcPrint(const T &x);
  template <typename T>
  void wfcPrintln(const T &x);
};

inline void WFC_Serial::setSerial(Print *_serial)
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

inline void WFC_Serial::setLogOnOff(bool _logOn)
{
#ifdef SH_LOG_OFF
  (void)(_logOn);
#else
  logOn = _logOn;
#endif
}

inline bool WFC_Serial::getLogOnOff() const
{
#ifdef SH_LOG_OFF
  return false;
#else
  return logOn;
#endif
}

template <typename T>
inline void WFC_Serial::wfcPrint(const T &x)
{
#ifdef SH_LOG_OFF
  (void)(x);
#else
  if (isEnabled())
  {
    serial->print(x);
  }
#endif
}

template <typename T>
inline void WFC_Serial::wfcPrintln(const T &x)
{
#ifdef SH_LOG_OFF
  (void)(x);
#else
  if (isEnabled())
  {
    serial->println(x);
  }
#endif
}

// ===================================================
