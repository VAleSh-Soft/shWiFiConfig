/**
 * @file mini_config_test.ino
 * @author Vladimir Shatalov (valesh-soft@yandex.ru)
 *
 * @brief Пример использования Web-интерфейса для настройки WiFi параметров в
 *        минимальном варианте на ESP8266.
 *
 *        Для доступа к настройкам введите в адресной строке браузера
 *        http://your_ip/wifi_config , где your_ip - IP-адрес модуля.
 *        Или воспользуйтесь ссылкой "WiFi configuration page" на
 *        главной странице примера.
 *
 * @version 1.4
 * @date 08.12.2026
 *
 * @copyright Copyright (c) 2024-2026
 *
 */

#include <ESP8266WebServer.h>
#include <shWiFiConfigMini.h>

String ssid = "**********"; // имя (SSID) вашей Wi-Fi сети
String pass = "**********"; // пароль для подключения к вашей Wi-Fi сети

String config_page = "/wifi_config"; // адрес страницы WiFi-конфигурации

// Web интерфейс для устройства
ESP8266WebServer HTTP(80);
// конфигурация WiFi
shWiFiConfigMini wifi_config;

// файловая система; возможные варианты - LittleFS и SPIFFS
#define FILESYSTEM LittleFS

#if FILESYSTEM == LittleFS
#include <LittleFS.h>
#elif FILESYSTEM == SPIFFS
#include <FS.h>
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
  if (FILESYSTEM.begin())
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
  // стандартная реакция на запрос несуществующей страницы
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
