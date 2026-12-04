#include <lilka.h>
#include <esp_system.h>
#include "ESPectrum.h"
#include <soc/rtc_wdt.h>

extern "C" {
void rtc_wdt_protect_off(void) {}
void rtc_wdt_protect_on(void) {}
esp_err_t rtc_wdt_set_stage(rtc_wdt_stage_t stage, rtc_wdt_stage_action_t stage_sel) { return ESP_OK; }
esp_err_t rtc_wdt_set_time(rtc_wdt_stage_t stage, unsigned int timeout_ms) { return ESP_OK; }
void rtc_wdt_enable(void) { esp_restart(); }
}

void setup() {
    lilka::begin();
    lilka::display.setRotation(3);
    ESPectrum::setup();
}

void loop() {
    ESPectrum::loop();
}