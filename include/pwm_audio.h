#pragma once
#include <stdint.h>
#include <stddef.h>
#include <esp_err.h>

inline esp_err_t pwm_audio_set_volume(int8_t volume) { return ESP_OK; }
inline esp_err_t pwm_audio_set_param(int rate, int bits, int ch) { return ESP_OK; }
inline esp_err_t pwm_audio_start() { return ESP_OK; }
inline esp_err_t pwm_audio_stop() { return ESP_OK; }
inline esp_err_t pwm_audio_deinit() { return ESP_OK; }
inline esp_err_t pwm_audio_set_sample_rate(int rate) { return ESP_OK; }
inline esp_err_t pwm_audio_write(uint8_t* inbuf, size_t len, size_t* bytes_written, uint32_t wait) {
    if (bytes_written) *bytes_written = len;
    return ESP_OK;
}
inline int pwm_audio_rbstats() { return 128; }