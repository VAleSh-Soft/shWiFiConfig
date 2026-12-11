/**
 * @file mini_config_test.ino
 * @author Vladimir Shatalov (valesh-soft@yandex.ru)
 *
 * @brief Пример использования Web-интерфейса для настройки WiFi параметров в
 *        минимальном варианте на ESP32.
 *
 *        Для доступа к настройкам введите в адресной строке браузера
 *        http://your_ip/wifi_config , где your_ip - IP-адрес модуля.
 *        Или воспользуйтесь ссылкой "WiFi configuration page" на
 *        главной странице примера.
 *
 *        Для сохранения параметров в файловой системе необходимо выбрать тип
 *        файловой системы. Для этого в строке #define FILESYSTEM укажите FFat
 *        или SPIFFS/LittleFS. При этом в настройках платы в Partition Scheme:
 *        нужно выбрать соответственно либо 'Default 4MB with ffat', либо
 *        'Default 4MB with SPIFFS' (если у вас плата с 4MB флеш-памяти), либо
 *        другой соответствующий вариант в зависимости от количества
 *        флеш-памяти вашей платы.
 *
 * @version 1.4
 * @date 08.12.2026
 *
 * @copyright Copyright (c) 2024-2026
 *
 */

#include <WebServer.h>
#include <shWiFiConfigMini.h>

#define LED_PIN 2

String ssid = "**********"; // имя (SSID) вашей Wi-Fi сети
String pass = "**********"; // пароль для подключения к вашей Wi-Fi сети

String config_page = "/wifi_config"; // адрес страницы WiFi-конфигурации

// Web интерфейс для устройства
WebServer HTTP(80);
// конфигурация WiFi
shWiFiConfigMini wifi_config;

// файловая система; возможные варианты - FFat, LittleFS или SPIFFS
#define FILESYSTEM FFat

#if FILESYSTEM == FFat
#include <FFat.h>
#elif FILESYSTEM == LittleFS
#include <LittleFS.h>
#elif FILESYSTEM == SPIFFS
#include <SPIFFS.h>
#endif

void setup()
{
  Serial.begin(115200);
  Serial.println();

  // ==== установим данные подключения по умолчанию ==
  wifi_config.setStaSsidData(ssid, pass);

  // ==== отключаем спящий режим WiFi ================
  wifi_config.setNoWiFiSleepMode();

  // ==== инициализируем файловую систему ============
  if (FILESYSTEM.begin(true))
  {
    // инициируем конфигурацию с сохранением в файловой системе
    wifi_config.begin(&HTTP, &FILESYSTEM, config_page);
  }

  // ==== устанавливаем соединение с WiFi ============
  if (!wifi_config.startWiFi())
  {
    ESP.restart();
  }

  // ==== настраиваем и запускаем HTTP-сервер ========

  // регистрируем стартовую страницу модуля со ссылками на страницу конфигурации
  // и тестовую страницу, защищенную паролем
  HTTP.on("/", HTTP_GET, []()
          { HTTP.send(200, "text/html", "<p align='center'  style='font-size: large;'><a href='" + config_page + "'>WiFi configuration page</a></p>"); });
  HTTP.onNotFound([]()
                  { HTTP.send(404, "text/plan", F("404. File not found")); });

  Serial.println(F("Starting the web server"));
  Serial.println();

  HTTP.begin();
}

void loop()
{
  wifi_config.tick();
}
