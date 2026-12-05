/*
 * variant.h — Darktec (железо класса ProMicro nRF52840)
 */

#pragma once

#include "WVariant.h"

////////////////////////////////////////////////////////////////////////////////
// Источник низкочастотных часов

#define VARIANT_MCK       (64000000ul)

//#define USE_LFXO      // кварц 32.768 кГц
#define USE_LFRC    // RC-генератор 32.768 кГц

////////////////////////////////////////////////////////////////////////////////
// Питание

#define PIN_EXT_VCC          (21)
#define EXT_VCC              (PIN_EXT_VCC)

#define BATTERY_PIN          (17)
#define ADC_RESOLUTION       12

// Делитель VBAT 100к/100к (номинал 2.0). Калиброванный дефолт 1.750.
// On-demand / лаборатория: override через generated -include (не -U/-D
// в PLATFORMIO_BUILD_FLAGS — тот же приём, что LORA_* в radio_defaults.h).
#ifndef ADC_MULTIPLIER
#define ADC_MULTIPLIER       (1.750f)
#endif

// Химия / число ячеек → % на UI и пороги защиты питания.
// См. battery_chemistry.h (BATTERY_CHEMISTRY, BATTERY_CELLS). Пакет ≤ 5 В.
#include "battery_chemistry.h"

// Радио по умолчанию: 869.075 / 62.5 / SF8 / CR8 / 22 дБм.
#include "radio_defaults.h"

// RF-тракт модуля. Макросы живут в variant.h, а не в DarktecBoard.h, по двум
// причинам:
//   1. variant.h подключается ядром nRF52 в КАЖДОЙ единице трансляции, поэтому
//      std_init() (inline) везде видит одно и то же и не возникает ODR-разнобоя:
//      раньше часть копий собиралась без макросов, и DIO2 мог остаться
//      невключённым (на HT-RA62 это уже ловили — TXEN молчал).
//   2. Так же сделано в официальной прошивке, с которой HT-RA62 работает.
//
// P0.17 (Arduino 2) — RXEN модуля. Для E22/30S/HT-RA62 им управляет RadioLib:
// в приёме высокий, на передаче низкий. Для E22P это EN тракта, и пины RF-ключа
// отключаются в darktec_radio_set_rf() — см. DarktecBoard.h.
#define SX126X_RXEN               (2)
#define SX126X_TXEN               (-1)
#define SX126X_DIO2_AS_RF_SWITCH  true
#define SX126X_DIO3_TCXO_VOLTAGE  (1.8f)

// D17 → P0.31 → AIN7 для измерений LPCOMP.
#define PWRMGT_LPCOMP_AIN        7

////////////////////////////////////////////////////////////////////////////////
// Число пинов

#define PINS_COUNT           (23)
#define NUM_DIGITAL_PINS     (23)
#define NUM_ANALOG_INPUTS    (3)
#define NUM_ANALOG_OUTPUTS   (0)

////////////////////////////////////////////////////////////////////////////////
// UART

#define PIN_SERIAL1_TX       (1)
#define PIN_SERIAL1_RX       (0)

////////////////////////////////////////////////////////////////////////////////
// I2C

#define WIRE_INTERFACES_COUNT 2

#define PIN_WIRE_SDA         (6)
#define PIN_WIRE_SCL         (7)
#define PIN_WIRE1_SDA        (13)
#define PIN_WIRE1_SCL        (14)

////////////////////////////////////////////////////////////////////////////////
// SPI

#define SPI_INTERFACES_COUNT 2

#define PIN_SPI_SCK          (2)
#define PIN_SPI_MISO         (3)
#define PIN_SPI_MOSI         (4)

#define PIN_SPI_NSS          (5)

#define PIN_SPI1_SCK         (18)
#define PIN_SPI1_MISO        (19)
#define PIN_SPI1_MOSI        (20)

////////////////////////////////////////////////////////////////////////////////
// Встроенные светодиоды

#define PIN_LED              (22)
#define LED_PIN              PIN_LED
#define LED_BLUE             PIN_LED
#define LED_BUILTIN          PIN_LED
#define LED_STATE_ON         1

////////////////////////////////////////////////////////////////////////////////
// Встроенные кнопки

#define PIN_BUTTON1          (6)
#define BUTTON_PIN           PIN_BUTTON1
