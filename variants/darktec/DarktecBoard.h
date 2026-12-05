#pragma once

#include <MeshCore.h>
#include <Arduino.h>
#include <helpers/NRF52Board.h>

// Общий тип настроек ядра. Только объявление: в simple_secure_chat свой
// NodePrefs, и подключать сюда helpers/NodePrefs.h нельзя — будет редукция.
struct NodePrefs;

#define P_LORA_NSS 13 //P1.13 45
#define P_LORA_DIO_1 11 //P0.10 10
#define P_LORA_RESET 10 //P0.09 9
#define P_LORA_BUSY  16 //P0.29 29
#define P_LORA_MISO  15 //P0.02 2
#define P_LORA_SCLK  12 //P1.11 43
#define P_LORA_MOSI  14 //P1.15 47
#define SX126X_POWER_EN 21 //P0.13 13

/*
 * Управление RF-трактом модуля. Разводка платы (обе ревизии) — по ФУНКЦИЯМ,
 * потому что нумерация ног у модулей разная:
 *   RXEN модуля -> P0.17 (Arduino 2)        (у E22 это пин 6, у HT-RA62 — пин 11)
 *   TXEN модуля -> DIO2 чипа, без ноги MCU  (у HT-RA62 пины 5 и 7 спаяны дорожкой)
 *   DIO1 модуля -> P0.10 (Arduino 11, P_LORA_DIO_1)
 *
 * Направление передачи задаёт DIO2, и его трогать не нужно: чип SX1262 держит
 * его высоким при передаче и низким в остальное время (SX126X_DIO2_AS_RF_SWITCH).
 * На железе проверено — TX = 3.3 В, RX = 0 В, работает на обоих модулях.
 *
 * SX126X_RXEN / SX126X_TXEN / SX126X_DIO2_AS_RF_SWITCH / SX126X_DIO3_TCXO_VOLTAGE
 * заданы в variant.h (а не здесь) — так их видит каждая единица трансляции, и
 * std_init() настраивает тракт одинаково. Ниже — только пины, которыми
 * управляет уже сама прошивка при смене модуля на лету.
 *
 * Пин 6 у E22 и E22P означает РАЗНОЕ. Раньше это разводилось флагом сборки,
 * теперь модуль — настройка и переключается на лету:
 *
 *   E22-900M33S / E22-900M30S / HT-RA62 — пин 6 это RXEN. RadioLib ведёт ногу
 *                  по таблице RF-ключа: при приёме высокий, на передаче в 0.
 *                  Работает.
 *
 *   E22P-868M30S — пин 6 это EN, общий включатель тракта. Если отдать его
 *                  RadioLib, на передаче нога уходит в 0 и тракт выключается:
 *                  приём пропадает, слышно только в упор. Поэтому у E22P пины
 *                  RF-ключа отключены (setRfSwitchPins(NC, NC)), и пин 6
 *                  держится высоким вручную — в приёме, передаче и покое.
 */
#define DARKTEC_RF_SWITCH_PIN 2 // P0.17 — RXEN модуля (E22 пин 6, HT-RA62 пин 11)

// Модуль по умолчанию до загрузки настроек: 0=33S, 1=30S, 2=RA62, 3=E22P.
// Настройка prefs перекрывает это сразу после the_mesh.begin().
#ifndef DARKTEC_RADIO_DEFAULT_MODULE
#define DARKTEC_RADIO_DEFAULT_MODULE 0
#endif

// Индексы модулей — общие для prefs, модели питания и строки настроек.
#define DARKTEC_MODULE_E22_33S 0
#define DARKTEC_MODULE_E22_30S 1
#define DARKTEC_MODULE_HT_RA62 2
#define DARKTEC_MODULE_E22P    3
#define DARKTEC_MODULE_COUNT   4

// RF-часть переключения модуля живёт в target.cpp: только там есть объект
// радио. Board её только зовёт, поэтому объявление здесь, а не включение
// target.h (иначе циклическая зависимость).
void darktec_radio_set_rf(uint8_t module_idx);

// Диагностика приёма: счётчики IRQ и состояние тракта одной строкой (для CLI
// `radio.diag`). Формат рассчитан на буфер ответа 160 байт.
void darktec_radio_diag(char* out, size_t n);

// Тестовое переключение RF-тракта на лету (CLI `radio.rf 0..2`):
//   0 — как в бою: RXEN ведёт RadioLib (в приёме 1, на передаче 0);
//   1 — RXEN не трогаем (pin INPUT): у HT-RA62 тракт держит внутренняя
//       подтяжка модуля, и это проверка гипотезы «мешает высокий RXEN»;
//   2 — RXEN прижат высоким всегда (режим E22P).
void darktec_radio_rf_mode(uint8_t mode);
uint8_t darktec_radio_rf_mode_get();

#define  PIN_VBAT_READ 17
// Делитель батареи: 100к / 100к. Дефолт ADC_MULTIPLIER — в variant.h (1.750f).
#ifndef ADC_MULTIPLIER
#define  ADC_MULTIPLIER   (1.750f)
#endif

#include "DarktecAdcPower.h"
#include "DarktecPowerModel.h"
#include <Adafruit_INA3221.h>

// INA3221: зарядка пакета на 2-м канале (Adafruit 0-based: CH1=0, CH2=1, CH3=2).
#ifndef TELEM_INA3221_ADDRESS
#define TELEM_INA3221_ADDRESS 0x42
#endif
#ifndef TELEM_INA3221_SHUNT_VALUE
#define TELEM_INA3221_SHUNT_VALUE 0.050f
#endif
#ifndef DARKTEC_INA_CHARGE_CH
#define DARKTEC_INA_CHARGE_CH 1
#endif
// 3-й канал INA — ток самого пакета. Именно его интегрирует счётчик мАч:
// зарядник отдаёт больше, чем доходит до банки (часть уходит на питание ноды).
#ifndef DARKTEC_INA_BATT_CH
#define DARKTEC_INA_BATT_CH   2
#endif
// Порог «зарядник подключён» по напряжению шины CHRG. Пока зарядник есть,
// счётчик копит; когда пропал — замирает до следующего подключения.
#ifndef DARKTEC_CHARGE_DETECT_V
#define DARKTEC_CHARGE_DETECT_V 4.5f
#endif
// Порог тока пакета (канал BATT) для индикатора на экране: выше — идёт заряд
// (молния), ниже — заливка закончилась и зарядник держит подпитку (вилка).
// Напряжение CHRG при этом всё равно должно быть выше DARKTEC_CHARGE_DETECT_V,
// иначе иконки нет.
#ifndef DARKTEC_CHARGE_ICON_MA
#define DARKTEC_CHARGE_ICON_MA 165.0f       // выше — загорается молния (идёт заряд)
#endif
#ifndef DARKTEC_CHARGE_ICON_OFF_MA
#define DARKTEC_CHARGE_ICON_OFF_MA 150.0f   // ниже — возвращается вилка (заливка кончилась)
#endif

// Тик интегрирования тока. Не привязан к обновлению экрана: счётчик живёт в
// loop() и считает с этой частотой независимо от того, что показывает дисплей.
// 250 мс — один I2C-замер на тик, ошибка прямоугольного суммирования на
// порядок ниже, чем нестабильность самого шунта.
#ifndef DARKTEC_CHARGE_TICK_MS
#define DARKTEC_CHARGE_TICK_MS     250
#endif
// Пропуск длиннее этого — залипший суперцикл (запись во флеш, рывок BLE).
// Промежуток не выбрасывается, а обрезается до этой величины: выбросить тик
// значит молча потерять заряд, а обрезать — учесть его по последнему замеру.
#ifndef DARKTEC_CHARGE_MAX_GAP_MS
#define DARKTEC_CHARGE_MAX_GAP_MS  5000
#endif

// ---- Discharge model -------------------------------------------------------
// Ток разряда на этой плате измерить нечем, поэтому он моделируется: тик
// умножается на ток текущего состояния. Значения измерены мультиметром на
// этой ревизии; после правок железа их надо перемерить.
#ifndef DARKTEC_I_DISPLAY_ON_MA
#define DARKTEC_I_DISPLAY_ON_MA    33.0f    // экран горит, радио в приёме
#endif
#ifndef DARKTEC_I_DISPLAY_OFF_MA
#define DARKTEC_I_DISPLAY_OFF_MA   28.0f    // экран погашен, радио в приёме
#endif
// Передача E22 при TX 22 дБм. Импульс, поэтому считается не тиком, а по
// фактической длительности передачи — пакет бывает короче одного тика.
#ifndef DARKTEC_I_TX_MA
#define DARKTEC_I_TX_MA            1560.0f
#endif
// Паспортная ёмкость пакета. Служит только начальной точкой отсчёта: после
// первой зарядки счётчик берёт фактически залитые мАч как новое «полное».
#ifndef DARKTEC_BATT_CAPACITY_MAH
#define DARKTEC_BATT_CAPACITY_MAH  3000.0f
#endif
// Ток, ниже которого зарядник считается завершившим заряд (примерно C/20 для
// пакета 3000 мАч), и сколько он должен держаться, чтобы это не был провал.
// Полный заряд — единственная точка, где счётчик достоверно знает остаток,
// поэтому именно здесь он прищёлкивается к 100% и сбрасывает накопленный дрейф.
#ifndef DARKTEC_CHARGE_FULL_MA
#define DARKTEC_CHARGE_FULL_MA       150.0f
#endif
#ifndef DARKTEC_CHARGE_FULL_HOLD_MS
#define DARKTEC_CHARGE_FULL_HOLD_MS  60000
#endif
// Постоянная времени сглаживания среднего потребления для ETA. Самодостаточна:
// не зависит от того, когда начался разряд, и переживает перезагрузку.
#ifndef DARKTEC_LOAD_TAU_MS
#define DARKTEC_LOAD_TAU_MS          600000UL   // 10 минут
#endif

class DarktecBoard : public NRF52BoardDCDC {
protected:
  uint8_t btn_prev_state;
  float adc_mult = ADC_MULTIPLIER;
  Adafruit_INA3221 _ina;
  bool _ina_ok = false;
  bool _txing = false;
  bool _rxing = false;
  uint32_t _tx_hold_until = 0;
  uint32_t _rx_hold_until = 0;

  // Charge accounting, advanced by loop() once a second. Считает только
  // «сколько залито за сессию» для страницы INA — в SOC и ETA НЕ участвует.
  float    _charge_mah = 0.0f;        // mAh poured into the pack this session
  bool     _charger_present = false;
  uint8_t  _charge_icon = 0;   // 0 нет / 1 молния / 2 вилка
  bool     _factory_radio_changed = false;  // заводские настройки поменяли радио
  uint32_t _charge_last_ms = 0;
  uint32_t _charge_session_ms = 0;
  uint32_t _full_hold_ms = 0;         // сколько ток заряда держится ниже порога

  // Состояние экрана и скважность передачи — входы модели питания.
  bool     _display_on = false;       // pushed in by the UI, picks the idle current
  uint32_t _tx_window_start = 0;

  // Модель питания: SOC из напряжения по реальной кривой и ETA интегрированием.
  darktec::PowerModel _pm;
  uint8_t  _radio_module = DARKTEC_RADIO_DEFAULT_MODULE;
  int8_t   _tx_dbm = 22;              // выставленная мощность: нужна CLI и модели

  bool readInaShuntReady();
#ifdef NRF52_POWER_MANAGEMENT
  void initiateShutdown(uint8_t reason) override;
#endif

public:
  DarktecBoard() : NRF52Board("Darktec_OTA") {}
  void begin();
  // «Зарядник подключён» — по шине CHRG, не по току: ток заряда к концу
  // заливки падает ниже порога, а знак шунта на платах разный.
  bool isCharging();
  bool isExternalPowered() override;

  // Periodic housekeeping, called from the example superloop. Keeps the charge
  // counter running whatever screen is on — and whatever the screen is doing,
  // including being off.
  void loop() override;

  // Charge counter for the INA page. mAh accumulated into the pack since the
  // current charger was attached; frozen while no charger is present, and
  // zeroed when the next one appears.
  uint32_t getChargeMah() const { return (uint32_t)(_charge_mah + 0.5f); }
  bool isChargerPresent() const { return _charger_present; }
  // Индикатор заряда у значка батареи: 0 — нет, 1 — молния (идёт заряд),
  // 2 — вилка (заряд закончен, идёт подпитка). Считается по шине CHRG.
  uint8_t getChargeIndicator() const { return _charge_icon; }
  // Кабель в USB разъёме самой ноды (VBUS) — прошивка/консоль. Это не зарядка
  // пакета: у платы отдельный вход зарядника.
  bool isUsbConnected() { return NRF52Board::isExternalPowered(); }
  uint32_t getChargeSessionSecs() const { return _charge_session_ms / 1000; }

  // --- Модель питания: SOC, остаток, ETA -------------------------------------

  // Остаток ёмкости выводится из ПРОЦЕНТА, который взят из напряжения.
  // Залитые мАч сюда не входят: нода может заряжаться от 55% или 70%.
  uint32_t getRemainMah() const override { return _pm.getRemainMah(); }
  uint32_t getCapacityMah() const { return _pm.getCapacityMah(); }

  // Сколько процентов показывает модель (по кривой разряда, не линейно).
  uint8_t getSocPercent() const { return (uint8_t)(_pm.getSocPercent() + 0.5f); }

  // Измеренная ёмкость пакета (цикл 3.0 В -> 4.15 В при хвосте <150 мА)
  uint16_t getRealCapacityMah() const { return _pm.getRealCapMah(); }
  void     setRealCapacityMah(uint16_t v) { _pm.setRealCapMah(v); }
  bool     takeRealCapacityDirty() { return _pm.takeRealCapDirty(); }
  // false, пока модель не получила ни одного пригодного замера напряжения:
  // UI в этом случае показывает грубую линейную оценку, а не пустой значок.
  bool powerModelReady() const { return _pm.hasSoc(); }
  // Идёт ли заряд прямо сейчас — по току пакета, а не по напряжению.
  bool isPowerModelCharging() const { return _pm.isCharging(); }
  // Напряжение покоя, по которому посчитан процент.
  uint16_t getOcvMilliVolts() const { return _pm.getOcvMilliVolts(); }

  // Средний ток за оставшийся разряд. Это честное среднее по остатку,
  // а не сглаженное мгновенное значение.
  float getAverageLoadMa() const { return _pm.averageLoadMa(); }
  // Ток, который модель приписывает текущему состоянию, для глаз на экране.
  float getStateLoadMa() const { return _pm.currentNowMa(_txing); }
  // Доля времени в эфире за последнее окно наблюдения (0..1).
  float getTxDutyFraction() const { return _pm.txDutyFraction(); }

  uint32_t getEtaMinutes() const { return _pm.etaMinutes(); }

  // Остаток до полного заряда (0, если заряда нет) — для страницы батареи.
  uint32_t getChargeEtaMinutes() const { return _pm.etaChargeMinutes(); }

  // Ток пакета как есть: под зарядом он показывает, сколько реально льётся
  // в банку (в отличие от модельного getStateLoadMa).
  float getBattCurrentMa() const { return _pm.getBattCurrentMa(); }

  // Ток для строки Inow. INA3221 на этой плате потребление системы НЕ видит:
  // шунт стоит в цепи пакета, на разряде там единицы миллиампер шума. Поэтому
  // ток берём из модели — таблицы замеров по режимам (экран выкл/заставка/вкл,
  // приём/передача), интерполяция по напряжению. Под зарядом показываем
  // измеренный ток пакета: зарядный ток шунт видит нормально.
  float getInowMa() const {
    if (_pm.isCharging() && _pm.isCurrentKnown()) {
      return _pm.getBattCurrentMa();
    }
    return _pm.currentNowMa(_txing);
  }

  // Нижняя точка цикла RealCap: 3.0 / 3.2 / 3.4 В (выбирается в меню).
  void setRealCapLowMv(uint16_t mv) { _pm.setRealCapLowMv(mv); }
  uint16_t getRealCapLowMv() const { return _pm.realCapLowMv(); }
  // Отметка «разрядились до порога»: модель поднимает флаг, UI пишет в prefs.
  bool takeRealCapSawEmptyDirty() { return _pm.takeSawEmptyDirty(); }
  bool getRealCapSawEmpty() const { return _pm.sawEmpty(); }

  // Модуль и мощность передатчика: то, чем модель различает железо.
  // Вызывается и из UI компаньона, и из CLI — чтобы у всех ролей было одно.
  void setPowerModel(uint8_t module, int8_t tx_dbm, float capacity_mah) {
    _pm.setModule(module);
    _pm.setTxPowerDbm(tx_dbm);
    _pm.setCapacityMah(capacity_mah);
  }
  void setTxPowerDbm(int8_t tx_dbm) {
    _pm.setTxPowerDbm(tx_dbm);
    _tx_dbm = tx_dbm;
  }
  int8_t getTxPowerDbm() const { return _tx_dbm; }

  // Отдельно модуль — UI меняет его из настроек, не трогая мощность и ёмкость.
  void setModule(uint8_t module) { _pm.setModule(module); }

  // Переключение впаянного модуля на лету: обновляет модель питания (ETA) и
  // переводит пин 6 в нужный режим — RXEN под RadioLib для E22/30S/RA62 или
  // постоянно высокий EN для E22P. Вызывается из UI и CLI.
  bool setRadioModule(uint8_t idx) override;
  int8_t getRadioModule() const override { return (int8_t)_radio_module; }

  // Оставлено ради совместимости со старым интерфейсом MeshCore: значение,
  // сохранённое предыдущей прошивкой, теперь не используется — процент
  // берётся из напряжения.
  void setRemainMah(uint32_t mah) override { (void)mah; }

  void setDisplayOn(bool on) override {
    _display_on = on;
    _pm.setDisplayOn(on);
  }

  // Заставка: панель горит, но на контрасте 1 и с кадром раз в секунду —
  // это отдельный ток в модели, между «выключен» и «экран горит».
  void setDisplaySaver(bool on) { _pm.setDisplayState(on ? 1 : 0); }

  // Старый интерфейс: UI присылал ток модуля числом. Теперь модель берёт ток
  // из таблиц по модулю и мощности, поэтому число игнорируем.
  void setTxCurrentMa(float ma) override { (void)ma; }

  void setBatteryCapacityMah(float mah) override { _pm.setCapacityMah(mah); }

  bool isLoRaActivity() const {
    return _txing || _rxing
        || (int32_t)(millis() - _tx_hold_until) < 0
        || (int32_t)(millis() - _rx_hold_until) < 0;
  }
  void setLoRaReceiving(bool v) { _rxing = v; }
  void onLoRaPacketReceived() { _rx_hold_until = millis() + 80; }
  void onBeforeTransmit() override {
    _txing = true;
    _tx_window_start = millis();
  }
  void onAfterTransmit() override {
    _txing = false;
    _tx_hold_until = millis() + 80;  // короткий хвост, чтобы вспышка была видна на OLED
    // Фактическое время в эфире, измеренное здесь, а не тиком: пакет бывает
    // короче тика, и целый тик многократно завысил бы короткий импульс 1.5 А.
    // Уходит в модель как скважность передачи — она нужна для ETA.
    uint32_t dur = millis() - _tx_window_start;
    if (dur < 20000) _pm.noteTxTime(dur);
  }

  #define BATTERY_SAMPLES 8

  uint16_t getBattMilliVolts() override {
    analogReadResolution(12);

    uint32_t raw = 0;
    for (int i = 0; i < BATTERY_SAMPLES; i++) {
      raw += analogRead(PIN_VBAT_READ);
    }
    raw = raw / BATTERY_SAMPLES;
    return (uint16_t)(adc_mult * raw);
  }

  bool setAdcMultiplier(float multiplier) override {
    if (multiplier == 0.0f) {
      adc_mult = ADC_MULTIPLIER;}
    else {
      adc_mult = multiplier;
    }
    return true;
  }
  float getAdcMultiplier() const override {
    if (adc_mult == 0.0f) {
      return ADC_MULTIPLIER;
    } else {
      return adc_mult;
    }
  }

  const char* getManufacturerName() const override {
    return "Darktec";
  }

  int buttonStateChanged() {
    #ifdef BUTTON_PIN
      uint8_t v = digitalRead(BUTTON_PIN);
      if (v != btn_prev_state) {
        btn_prev_state = v;
        return (v == LOW) ? 1 : -1;
      }
    #endif
      return 0;
  }

  // Hibernate / CLI: SYSTEMOFF. Защита батареи — ADC-wait в initiateShutdown.
  void powerOff() override;
  // Переносит заводские настройки из блока в образе в prefs (один раз на
  // сборку). true — что-то применили, вызывающий должен сохранить NodePrefs.
  // Радио-параметры применяет вызывающий: у платы нет доступа к radio_driver.
  // Звать только там, где используется общий helpers/NodePrefs.h (compаньон,
  // репитер, комната, сенсор); в simple_secure_chat и KISS свой набор полей.
  bool applyFactoryConfig(NodePrefs& prefs);
  bool factoryRadioChanged() const { return _factory_radio_changed; }

  // CLI-команды DarkTec. Компаньон разбирает команды сам и до CommonCLI
  // не доходит, поэтому держим их здесь — работает у всех ролей.
  bool handleCommand(const char* command, uint32_t sender_timestamp,
                     char* reply) override;
};
