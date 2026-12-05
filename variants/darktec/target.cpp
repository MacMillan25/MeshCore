#include <Arduino.h>
#include "target.h"
#include <helpers/ArduinoHelpers.h>
#include "DarktecPrefs.h"

DarktecBoard board;

RADIO_CLASS radio = new Module(P_LORA_NSS, P_LORA_DIO_1, P_LORA_RESET, P_LORA_BUSY, SPI);

WRAPPER_CLASS radio_driver(radio, board);

VolatileRTCClock fallback_clock;
AutoDiscoverRTCClock rtc_clock(fallback_clock);
#if ENV_INCLUDE_GPS
  #include <helpers/sensors/MicroNMEALocationProvider.h>
  MicroNMEALocationProvider nmea = MicroNMEALocationProvider(Serial1, &rtc_clock);
  DarktecSensorManager sensors(nmea);
#else
  DarktecSensorManager sensors;
#endif

#ifdef DISPLAY_CLASS
  DISPLAY_CLASS display;
  MomentaryButton user_btn(PIN_USER_BTN, 1000, true, true);
#endif

bool radio_init() {
  rtc_clock.begin(Wire);

  if (!radio.std_init(&SPI)) {
    return false;
  }

  // Впаянный модуль — из настроек DarkTec (/darktec.prefs). Board::begin()
  // уже прочитал их (DarktecPrefs ленив и идемпотентен), поэтому здесь просто
  // применяем к RF-тракту. Одна и та же прошивка работает со всеми модулями.
  board.setRadioModule(DarktecPrefs::get().module);
  return true;
}

// Нога RXEN модуля (P0.17) у разных модулей означает разное:
//   E22-900M33S / M30S / HT-RA62 — RXEN, им управляет RadioLib: на передаче 0,
//                                  в приёме 1;
//   E22P-868M30S               — EN, общий включатель тракта. RadioLib его не
//                                  должен трогать: на передаче он опустил бы
//                                  ногу в 0 и выключил усилитель.
// Поэтому для E22P RF-ключ отключается совсем, а нога держится высоким.
//
// Текущий тестовый режим тракта. 0 — штатный, 1 — RXEN не трогаем, 2 — RXEN
// прижат высоким. Меняется из CLI (`radio.rf`), живёт до перезагрузки.
static uint8_t g_rf_mode = 0;

static void darktec_apply_rf_mode(uint8_t mode) {
  // DIO2 — это TXEN модуля (у HT-RA62 пины 5 и 7 спаяны дорожкой). Режим
  // ставим явно, не полагаясь на то, что inline-копия std_init() собралась с
  // макросом: TXEN уже один раз молчал именно на HT-RA62.
  radio.setDio2AsRfSwitch(true);

  if (mode == 1) {
    // RXEN не трогаем: тракт HT-RA62 держит внутренняя цепь модуля
    // (DIO2/TXEN), а пин остаётся входом.
    radio.setRfSwitchPins(RADIOLIB_NC, RADIOLIB_NC);
    pinMode(DARKTEC_RF_SWITCH_PIN, INPUT);
  } else if (mode == 2) {
    // RXEN прижат высоким всегда — так же, как для E22P.
    radio.setRfSwitchPins(RADIOLIB_NC, RADIOLIB_NC);
    pinMode(DARKTEC_RF_SWITCH_PIN, OUTPUT);
    digitalWrite(DARKTEC_RF_SWITCH_PIN, HIGH);
  } else {
    mode = 0;
    radio.setRfSwitchPins(DARKTEC_RF_SWITCH_PIN, RADIOLIB_NC);
    pinMode(DARKTEC_RF_SWITCH_PIN, OUTPUT);
    digitalWrite(DARKTEC_RF_SWITCH_PIN, HIGH);
  }
  g_rf_mode = mode;
}

void darktec_radio_set_rf(uint8_t module_idx) {
  darktec_apply_rf_mode(module_idx == DARKTEC_MODULE_E22P ? 2 : 0);
}

void darktec_radio_rf_mode(uint8_t mode) {
  if (mode > 2) mode = 0;
  darktec_apply_rf_mode(mode);
  // Перезапустить приём, чтобы новый тракт заработал сразу, без перезагрузки.
  radio_driver.rearmRx();
}

uint8_t darktec_radio_rf_mode_get() { return g_rf_mode; }

void darktec_radio_diag(char* out, size_t n) {
  if (out == nullptr || n == 0) return;
  snprintf(out, n,
           "mod%u rf%u %.3f/%.1f/%u/%u\n"
           "irq p%lu h%lu he%lu c%lu rx%lu tx%lu\n"
           "rx %lu err %lu sent %lu srx %lu nf%d rssi%d dev%04X",
           (unsigned)board.getRadioModule(), (unsigned)g_rf_mode,
           (double)radio.freqMHz, (double)radio.bandwidthKhz,
           (unsigned)radio.spreadingFactor, (unsigned)radio.codingRate,
           (unsigned long)radio.irq_preamble, (unsigned long)radio.irq_header,
           (unsigned long)radio.irq_header_err, (unsigned long)radio.irq_crc_err,
           (unsigned long)radio.irq_rx_done, (unsigned long)radio.irq_tx_done,
           (unsigned long)radio_driver.getPacketsRecv(),
           (unsigned long)radio_driver.getPacketsRecvErrors(),
           (unsigned long)radio_driver.getPacketsSent(),
           (unsigned long)radio_driver.getStartRxErrors(),
           (int)radio_driver.getNoiseFloor(), (int)radio_driver.getLastRSSI(),
           (unsigned)radio.getDeviceErrors());
}

void darktec_apply_saved_radio_module(uint8_t module_idx) {
  board.setRadioModule(module_idx);
}

mesh::LocalIdentity radio_new_identity() {
  RadioNoiseListener rng(radio);
  return mesh::LocalIdentity(&rng);  // новая случайная идентичность
}
