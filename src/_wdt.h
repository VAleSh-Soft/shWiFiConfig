#pragma once

#include <Arduino.h>

// ==== защита soft WDT при операциях с flash =========
//
// на esp8266 операции с flash не кормят soft WDT: ни мусорщик SPIFFS,
// ни ядро файловой системы не вызывают yield() или system_soft_wdt_feed().
// ESP.wdtEnable(N) в ядре ESP8266 3.1.2 игнорирует аргумент, так что
// расширить таймаут невозможно. остаётся только снимать watchdog на время
// операции. это безопасно: чтение/запись файла конфигурации заведомо
// короче 6 секунд, после которых срабатывает неотключаемый hard WDT.

static void wfc_feed_watchdog()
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
      wfc_feed_watchdog();
    }
    return written;
  }

private:
  File &configFile;
  size_t chunk;
  size_t pending;
};

// счетчик вложенности: load_config_from_file вызывает save_config_to_file,
// когда файл не найден. без счетчика первый деструктор вернул бы watchdog в
// строй раньше времени. функция со static-переменной даёт один экземпляр на
// всю программу, даже если заголовок включён в несколько единиц трансляции
inline int8_t &wfc_wdt_depth()
{
  static int8_t depth = 0;
  return depth;
}

class WFC_FlashWdtGuard
{
public:
  WFC_FlashWdtGuard()
  {
#if defined(ARDUINO_ARCH_ESP8266)
    if (wfc_wdt_depth()++ == 0)
    {
      ESP.wdtDisable();
    }
#endif
  }

  ~WFC_FlashWdtGuard()
  {
#if defined(ARDUINO_ARCH_ESP8266)
    if (--wfc_wdt_depth() == 0)
    {
      ESP.wdtFeed();
      ESP.wdtEnable((uint32_t)0);
    }
#endif
  }

  WFC_FlashWdtGuard(const WFC_FlashWdtGuard &) = delete;
  WFC_FlashWdtGuard &operator=(const WFC_FlashWdtGuard &) = delete;
};
