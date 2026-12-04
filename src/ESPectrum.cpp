/*

ESPectrum, a Sinclair ZX Spectrum emulator for Espressif ESP32 SoC

Copyright (c) 2023-2025 Víctor Iborra [Eremus] and 2023 David Crespo [dcrespo3d]
https://github.com/EremusOne/ESPectrum

Based on ZX-ESPectrum-Wiimote
Copyright (c) 2020-2022 David Crespo [dcrespo3d]
https://github.com/dcrespo3d/ZX-ESPectrum-Wiimote

Based on previous work by Ramón Martinez and Jorge Fuertes
https://github.com/rampa069/ZX-ESPectrum

Original project by Pete Todd
https://github.com/retrogubbins/paseVGA

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <https://www.gnu.org/licenses/>.

To Contact the dev team you can write to zxespectrum@gmail.com

*/

#include <driver/i2s.h>

#define i2s_mode_t arduino_i2s_mode_t
#include "ESPectrum.h"
#undef i2s_mode_t

#include <stdio.h>
#include <string>

#include "ESPectrum.h"
#include "Snapshot.h"
#include "ESPConfig.h"
#include "FileUtils.h"
#include "OSDMain.h"
#include "Ports.h"
#include "MemESP.h"
#include "cpuESP.h"
#include "Video.h"
#include "messages.h"
#include "AySound.h"
#include "Tape.h"
#include "Z80_JLS/z80.h"
#include <lilka.h>
#include "fabgl.h"
#include "roms.h"
#include "AudioIn.h"

#include "ZXKeyb.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/timer.h"
#include "soc/timer_group_struct.h"
#include "esp_timer.h"
#include "esp_system.h"
#include "esp_spi_flash.h"
#include "esp_efuse.h"
#include "soc/efuse_reg.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "nvs_handle.hpp"

using namespace std;

//=======================================================================================
// KEYBOARD
//=======================================================================================
fabgl::PS2Controller ESPectrum::PS2Controller;
bool ESPectrum::ps2kbd = false;
bool ESPectrum::ps2kbd2 = false;
bool ESPectrum::ps2mouse = false;

//=======================================================================================
// AUDIO
//=======================================================================================
uint8_t ESPectrum::audioBuffer[ESP_AUDIO_SAMPLES_PENTAGON] = { 0 };
uint8_t ESPectrum::SamplebufCOVOX[ESP_AUDIO_SAMPLES_PENTAGON] = { 0 };
uint32_t ESPectrum::audbufcntCOVOX = 0;
uint32_t ESPectrum::faudbufcntCOVOX = 0;
uint8_t ESPectrum::covoxData[4];
uint16_t ESPectrum::covoxMix;
uint16_t ESPectrum::fcovoxMix;
uint32_t* ESPectrum::overSamplebuf;
signed char ESPectrum::aud_volume;
uint32_t ESPectrum::audbufcnt = 0;
uint32_t ESPectrum::audbufcntover = 0;
// uint32_t ESPectrum::faudbufcnt = 0;
uint32_t ESPectrum::faudbufcntover = 0;
uint32_t ESPectrum::audbufcntAY = 0;
uint32_t ESPectrum::faudbufcntAY = 0;
int ESPectrum::lastaudioBit = 0;
int ESPectrum::flastaudioBit = 0;
static int faudioBitBuf = 0;
static unsigned char faudioBitbufCount = 0;
int ESPectrum::samplesPerFrame;
bool ESPectrum::AY_emu = false;
int ESPectrum::Audio_freq[4];
unsigned char ESPectrum::audioSampleDivider;
unsigned char ESPectrum::audioAYDivider;
unsigned char ESPectrum::audioCOVOXDivider;
unsigned char ESPectrum::audioOverSampleDivider;
int ESPectrum::audioBitBuf = 0;
unsigned char ESPectrum::audioBitbufCount = 0;
QueueHandle_t audioTaskQueue;
TaskHandle_t ESPectrum::audioTaskHandle;
uint8_t *param;
uint8_t ESPectrum::aud_active_sources = 0;

//=======================================================================================
// TAPE OSD
//=======================================================================================

int ESPectrum::TapeNameScroller = 0;

//=======================================================================================
// BETADISK
//=======================================================================================

bool ESPectrum::trdos = false;

rvmWD1793 ESPectrum::fdd;

//=======================================================================================
// RESET BUTTON
//=======================================================================================

bool ESPectrum::rst_button = false;

//=======================================================================================
// ARDUINO FUNCTIONS
//=======================================================================================

#define NOP() asm volatile ("nop")

//=======================================================================================
// TIMING / SYNC
//=======================================================================================

double ESPectrum::totalseconds = 0;
double ESPectrum::totalsecondsnodelay = 0;
int64_t ESPectrum::target[4];
int ESPectrum::sync_cnt = 0;
volatile bool ESPectrum::vsync = false;
int64_t ESPectrum::ts_start;
int64_t ESPectrum::elapsed;
int64_t ESPectrum::idle;
uint8_t ESPectrum::ESP_delay = 1; // EMULATION SPEED: 0-> MAX. SPEED (NO SOUND), 1-> 100% SPEED, 2-> 125% SPEED, 3-> 150% SPEED
int ESPectrum::ESPoffset = 0;

//=======================================================================================
// LOGGING / TESTING
//=======================================================================================

int ESPectrum::ESPtestvar = 0;
int ESPectrum::ESPtestvar1 = 0;
int ESPectrum::ESPtestvar2 = 0;

#define START_MSG_DURATION 20

void ShowStartMsg() {

    fabgl::VirtualKeyItem Nextkey;

    VIDEO::vga.clear(zxColor(7,0));

    OSD::drawOSD(false);

    int pos_x, pos_y;

    if (Config::videomode == 2) {
        pos_x = 82;
        if (Config::arch[0] == 'T' && Config::ALUTK == 2) {
            VIDEO::vga.fillRect( 56, 24, 240,50,zxColor(0, 0));
            pos_y = 35;
        } else {
            VIDEO::vga.fillRect( 56, 48,240,50,zxColor(0, 0));
            pos_y = 59;
        }
    } else {
        VIDEO::vga.fillRect(Config::aspect_16_9 ? 60 : 40,Config::aspect_16_9 ? 12 : 32,240,50,zxColor(0, 0));
        pos_x = Config::aspect_16_9 ? 86 : 66;
        pos_y = Config::aspect_16_9 ? 23 : 43;
    }

    // Decode Logo in EBF8 format
    uint8_t *logo = (uint8_t *)ESPectrum_logo;
    int logo_w = (logo[5] << 8) + logo[4]; // Get Width
    int logo_h = (logo[7] << 8) + logo[6]; // Get Height
    logo+=8; // Skip header
    for (int i=0; i < logo_h; i++)
        for(int n=0; n<logo_w; n++)
            VIDEO::vga.dotFast(pos_x + n,pos_y + i,logo[n+(i*logo_w)]);

    OSD::osdAt(7, 1);
    VIDEO::vga.setTextColor(zxColor(7, 1), zxColor(1, 0));
    VIDEO::vga.print(StartMsg[Config::lang]);

    VIDEO::vga.setTextColor(zxColor(16,0), zxColor(1, 0));
    OSD::osdAt(9, 1);
    VIDEO::vga.print("ESP");

    switch (Config::lang) {
        case 0: OSD::osdAt(7, 25);
                VIDEO::vga.print("ESP");
                OSD::osdAt(13, 13);
                VIDEO::vga.print("ESP");
                OSD::osdAt(17, 4);
                break;
        case 1: OSD::osdAt(7, 28);
                VIDEO::vga.print("ESP");
                OSD::osdAt(13, 13);
                VIDEO::vga.print("ESP");
                OSD::osdAt(17, 4);
                break;
        case 2: OSD::osdAt(7, 27);
                VIDEO::vga.print("ESP");
                OSD::osdAt(13, 18);
                VIDEO::vga.print("ESP");
                OSD::osdAt(17, 15);
    }

    VIDEO::vga.setTextColor(zxColor(3, 1), zxColor(1, 0));
    VIDEO::vga.print("patreon.com/ESPectrum");

    char msg[38];
    for (int i=START_MSG_DURATION; i >= 0; i--) {
        OSD::osdAt(19, 1);
        sprintf(msg,STARTMSG_CLOSE[Config::lang],i);
        VIDEO::vga.setTextColor(zxColor(7, 0), zxColor(1, 0));
        VIDEO::vga.print(msg);
        vTaskDelay(1000 / portTICK_PERIOD_MS);
    }

    VIDEO::vga.clear(zxColor(0,0));

    // Disable StartMsg
    Config::StartMsg = false;
    Config::save("StartMsg");

}

void ESPectrum::showMemInfo(const char* caption) {

    string textout;

    printf(" ------------------------------------------------------------\n");
    printf(" Memory info - %s \n", caption);
    printf(" ------------------------------------------------------------\n");

    multi_heap_info_t info;

    heap_caps_get_info(&info, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    textout = " Total free bytes         : " + to_string(info.total_free_bytes) + "\n";
    printf(textout.c_str());

    textout = " Minimum free ever        : " + to_string(info.minimum_free_bytes) + "\n";
    printf(textout.c_str());

    printf("\n ------------------------------------------------------------\n\n");

}

//=======================================================================================
// BOOT KEYBOARD
//=======================================================================================
void ESPectrum::bootKeyboard(int timeout) {

    int i = 0;
    string s = "99";

    for (; i < timeout; i++) {

        if (ZXKeyb::Exists) {

            ZXKeyb::process();

            if (ZXKBD_0) s[0]='0';
            else if (ZXKBD_1) s[0]='1';
            else if (ZXKBD_2) s[0]='2';
            else if (ZXKBD_3) s[0]='3';

            if (ZXKBD_Q) s[1]='Q';
            else if (ZXKBD_W) s[1]='W';
            else if (ZXKBD_Z) s[1]='Z';

        }

        if (ps2kbd) {

            auto Kbd = PS2Controller.keyboard();
            fabgl::VirtualKeyItem NextKey;

            while (Kbd->virtualKeyAvailable()) {

                bool r = Kbd->getNextVirtualKey(&NextKey);

                if (r && NextKey.down) {

                    switch (NextKey.vk) {
                        case fabgl::VK_0:
                            s[0] = '0';
                            break;
                        case fabgl::VK_1:
                            s[0] = '1';
                            break;
                        case fabgl::VK_2:
                            s[0] = '2';
                            break;
                        case fabgl::VK_3:
                            s[0] = '3';
                            break;
                        case fabgl::VK_Q:
                        case fabgl::VK_q:
                            s[1] = 'Q';
                            break;
                        case fabgl::VK_W:
                        case fabgl::VK_w:
                            s[1] = 'W';
                            break;
                        case fabgl::VK_Z:
                        case fabgl::VK_z:
                            s[1] = 'Z';
                            break;
                    }

                }

            }
            if (ESPectrum::joystick1 == JOY_KEMPSTON || ESPectrum::joystick2 == JOY_KEMPSTON) {
                auto Kbd = PS2Controller.keyboard();
                Ports::port[0x1f] = 0;
                for (int i = fabgl::VK_KEMPSTON_RIGHT; i <= fabgl::VK_KEMPSTON_ALTFIRE; i++) {
                    if (Kbd->isVKDown((fabgl::VirtualKey)i)) {
                        bitWrite(Ports::port[0x1f], i - fabgl::VK_KEMPSTON_RIGHT, 1);
                    }
                }
            }
        }

        if (s.find('9') == std::string::npos) break;

        delayMicroseconds(1000);

    }

    if (i < timeout) {

        if (s[0] == '0') {

            if (s[1] == 'Z') {
                nvs_flash_erase();
                nvs_flash_init();
                OSD::esp_hard_reset();
            }

        } else {

            bool asp169 = false;
            uint8_t vidmode = (s[0] == '1') ? 0 : (s[0] == '2') ? 1 : 2;
            if (vidmode != 2) asp169 = (s[1] == 'Q') ? false : true;

            if (Config::videomode != vidmode || Config::aspect_16_9 != asp169) {
                Config::videomode = vidmode;
                Config::aspect_16_9 = asp169;
                Config::ram_file="none";
                Config::save("videomode");
                Config::save("asp169");
                Config::save("ram");
                OSD::esp_hard_reset();
            }

        }

    }

}

//=======================================================================================
// SETUP
//=======================================================================================

void ESPectrum::setup() {

    ts_start = esp_timer_get_time();

    //=======================================================================================
    // LOAD CONFIG
    //=======================================================================================

    Config::load();

    Config::psram_size = ESP.getPsramSize();
    Config::StartMsg = false;
    Config::videomode = 0;
    //Config::Board = BOARD_LILYGO;
    Config::joystick1 = JOY_KEMPSTON;
    ESPectrum::joystick1 = JOY_KEMPSTON;

    if (Config::StartMsg) {
        multi_heap_info_t info; heap_caps_get_info(&info, MALLOC_CAP_SPIRAM);
        Config::psram_size = (info.total_free_bytes + info.total_allocated_bytes) >> 10;
        ZXKeyb::check();
        if (ZXKeyb::Exists) {
            Config::Board = Config::psram_size ? BOARD_ESPECTRUM_PSRAM : BOARD_ESPECTRUM_NOPSRAM;
            Config::ps2_dev2 = 1;
        } else {
            esp_chip_info_t chip_info;
            esp_chip_info(&chip_info);
            Config::Board = chip_info.revision < 3 ? BOARD_LILYGO : BOARD_OLIMEX;
        }
        Config::save();
    }

    // Set arch if there's no snapshot to load
    if (Config::ram_file == NO_RAM_FILE) {

        if (Config::pref_arch.substr(Config::pref_arch.length()-1) == "R") {

            Config::pref_arch.pop_back();
            Config::save("pref_arch");

        } else {

            if (Config::pref_arch != "Last") Config::arch = Config::pref_arch;

            if (Config::arch == "48K") {
                if (Config::pref_romSet_48 != "Last")
                    Config::romSet = Config::pref_romSet_48;
                else
                    Config::romSet = Config::romSet48;
            } else if (Config::arch == "128K") {
                if (Config::pref_romSet_128 != "Last")
                    Config::romSet = Config::pref_romSet_128;
                else
                    Config::romSet = Config::romSet128;
            } else if (Config::arch == "+2A") {
                if (Config::pref_romSet_2A != "Last")
                    Config::romSet = Config::pref_romSet_2A;
                else
                    Config::romSet = Config::romSet2A;
            } else if (Config::arch == "TK90X") {
                if (Config::pref_romSet_90X != "Last")
                    Config::romSet = Config::pref_romSet_90X;
                else
                    Config::romSet = Config::romSetTK90X;
            } else if (Config::arch == "TK95") {
                if (Config::pref_romSet_95 != "Last")
                    Config::romSet = Config::pref_romSet_95;
                else
                    Config::romSet = Config::romSetTK95;
            } else Config::romSet = "Pentagon";

        }

    }

    //=======================================================================================
    // INIT PS/2 KEYBOARD
    //=======================================================================================
    if (Config::Board >= BOARD_ESPECTRUM_NOPSRAM) {

        ZXKeyb::setup();
        ZXKeyb::Exists = 1;

        switch (Config::ps2_dev2) {
        case 0:
            PS2Controller.begin(PS2Preset::zxKeyb, KbdMode::CreateVirtualKeysQueue);
            break;
        case 1:
            PS2Controller.begin(PS2Preset::KeyboardPort0, KbdMode::CreateVirtualKeysQueue);
            ps2kbd = true;
            break;
        case 2:
            PS2Controller.begin(PS2Preset::MousePort0, KbdMode::CreateVirtualKeysQueue);
            ps2mouse = PS2Controller.mouse()->isMouseAvailable();
            if (!ps2mouse) {
                printf("2nd PS/2 device (Kbd/ESPjoy) not detected\n");
                Config::ps2_dev2 = 4;
                Config::save("PS2Dev2");
                OSD::esp_hard_reset();
            }
            break;
        case 3:
        case 4:
            PS2Controller.begin(PS2Preset::zxKeyb, KbdMode::CreateVirtualKeysQueue);
            Config::ps2_dev2 -= 2;
            Config::save("PS2Dev2");
            break;
        }

    } else {

        switch (Config::ps2_dev2) {
        case 0:
            PS2Controller.begin(PS2Preset::KeyboardPort0, KbdMode::CreateVirtualKeysQueue);
            ps2kbd = true;
            break;
        case 1:
            PS2Controller.begin(PS2Preset::KeyboardPort0_KeybJoystickPort1, KbdMode::CreateVirtualKeysQueue);
            ps2kbd  = true;
            ps2kbd2 = true;
            break;
        case 2:
            PS2Controller.begin(PS2Preset::KeyboardPort0_MousePort1, KbdMode::CreateVirtualKeysQueue);
            ps2kbd = true;
            ps2mouse = PS2Controller.mouse()->isMouseAvailable();
            if (!ps2mouse) {
                printf("2nd PS/2 device (mouse) not detected\n");
                Config::ps2_dev2 = 4;
                Config::save("PS2Dev2");
                OSD::esp_hard_reset();
            }
            break;
        case 3:
        case 4:
            PS2Controller.begin(PS2Preset::KeyboardPort0, KbdMode::CreateVirtualKeysQueue);
            ps2kbd = true;
            Config::ps2_dev2 -= 2;
            Config::save("PS2Dev2");
            break;
        }

    }

    if (ps2mouse) {
        printf("Mouse detected\n");
        PS2Controller.mouse()->setResolution(Config::mousedpi);
        PS2Controller.mouse()->setSampleRate(100);
        PS2Controller.mouse()->setScaling(1);
    }

    if (ps2kbd)
        PS2Controller.keyboard()->setLEDs(false, false, Config::CursorAsJoy);
    if (ps2kbd2)
        PS2Controller.keybjoystick()->setLEDs(false, false, Config::CursorAsJoy);

    if (Config::TABasfire1) {
        ESPectrum::VK_ESPECTRUM_FIRE1 = fabgl::VK_TAB;
        ESPectrum::VK_ESPECTRUM_FIRE2 = fabgl::VK_GRAVEACCENT;
        ESPectrum::VK_ESPECTRUM_TAB = fabgl::VK_NONE;
        ESPectrum::VK_ESPECTRUM_GRAVEACCENT = fabgl::VK_NONE;
    } else {
        ESPectrum::VK_ESPECTRUM_FIRE1 = fabgl::VK_NONE;
        ESPectrum::VK_ESPECTRUM_FIRE2 = fabgl::VK_NONE;
        ESPectrum::VK_ESPECTRUM_TAB = fabgl::VK_TAB;
        ESPectrum::VK_ESPECTRUM_GRAVEACCENT = fabgl::VK_GRAVEACCENT;
    }

    if (Config::slog_on) {
        showMemInfo("Keyboard started");
    }

    if (Config::rst_button) gpio_set_direction((gpio_num_t)Config::rst_button, (gpio_mode_t)GPIO_MODE_INPUT);

    esp_chip_info_t chip_info;
    esp_chip_info(&chip_info);
    Config::esp32rev = chip_info.revision;

    if (Config::slog_on) {

        printf("\n");
        printf("This is %s chip with %d CPU core(s), WiFi%s%s, ",
                CONFIG_IDF_TARGET,
                chip_info.cores,
                (chip_info.features & CHIP_FEATURE_BT) ? "/BT" : "",
                (chip_info.features & CHIP_FEATURE_BLE) ? "/BLE" : "");
        printf("silicon revision %d, ", chip_info.revision);
        printf("%dMB %s flash\n", spi_flash_get_chip_size() / (1024 * 1024),
                (chip_info.features & CHIP_FEATURE_EMB_FLASH) ? "embedded" : "external");
        printf("IDF Version: %s\n",esp_get_idf_version());
        printf("\n");

        if (Config::slog_on) printf("Executing on core: %u\n", xPortGetCoreID());

        showMemInfo();

    }

    //=======================================================================================
    // MEMORY SETUP
    //=======================================================================================

    MemESP::Init();
    Config::requestMachine(Config::arch, Config::romSet);
    MemESP::Reset();

    if (Config::slog_on) showMemInfo("RAM Initialized");

    //=======================================================================================
    // VIDEO
    //=======================================================================================

    VIDEO::Init();
    VIDEO::Reset();

    if (Config::slog_on) showMemInfo("VGA started");

    if (Config::StartMsg) ShowStartMsg();

    //=======================================================================================
    // AUDIO
    //=======================================================================================

    overSamplebuf = (uint32_t *) heap_caps_calloc(ESP_AUDIO_SAMPLES_PENTAGON, sizeof(uint32_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_32BIT);

    if (overSamplebuf == NULL) printf("Can't allocate oversamplebuffer\n");

    if (Config::arch == "48K") {
        samplesPerFrame=ESP_AUDIO_SAMPLES_48;
        audioOverSampleDivider = ESP_AUDIO_OVERSAMPLES_DIV_48;
        audioAYDivider = ESP_AUDIO_AY_DIV_48;
        audioSampleDivider = ESP_AUDIO_SAMPLES_DIV_48;
        AY_emu = Config::AY48;
        Audio_freq[0] = ESP_AUDIO_FREQ_48;
        Audio_freq[1] = ESP_AUDIO_FREQ_48;
        Audio_freq[2] = ESP_AUDIO_FREQ_48_125SPEED;
        Audio_freq[3] = ESP_AUDIO_FREQ_48_150SPEED;
    } else if (Config::arch == "TK90X" || Config::arch == "TK95") {

        switch (Config::ALUTK) {
        case 0:
            samplesPerFrame=ESP_AUDIO_SAMPLES_48;
            audioOverSampleDivider = ESP_AUDIO_OVERSAMPLES_DIV_48;
            audioAYDivider = ESP_AUDIO_AY_DIV_48;
            audioSampleDivider = ESP_AUDIO_SAMPLES_DIV_48;
            Audio_freq[0] = ESP_AUDIO_FREQ_48;
            Audio_freq[1] = ESP_AUDIO_FREQ_48;
            Audio_freq[2] = ESP_AUDIO_FREQ_48_125SPEED;
            Audio_freq[3] = ESP_AUDIO_FREQ_48_150SPEED;
            break;
        case 1:
            samplesPerFrame=ESP_AUDIO_SAMPLES_TK_50;
            audioOverSampleDivider = ESP_AUDIO_OVERSAMPLES_DIV_TK_50;
            audioAYDivider = ESP_AUDIO_AY_DIV_TK_50;
            audioSampleDivider = ESP_AUDIO_SAMPLES_DIV_TK_50;
            Audio_freq[0] = ESP_AUDIO_FREQ_TK_50;
            Audio_freq[1] = ESP_AUDIO_FREQ_TK_50;
            Audio_freq[2] = ESP_AUDIO_FREQ_TK_50_125SPEED;
            Audio_freq[3] = ESP_AUDIO_FREQ_TK_50_150SPEED;
            break;
        case 2:
            samplesPerFrame=ESP_AUDIO_SAMPLES_TK_60;
            audioOverSampleDivider = ESP_AUDIO_OVERSAMPLES_DIV_TK_60;
            audioAYDivider = ESP_AUDIO_AY_DIV_TK_60;
            audioSampleDivider = ESP_AUDIO_SAMPLES_DIV_TK_60;
            Audio_freq[0] = ESP_AUDIO_FREQ_TK_60;
            Audio_freq[1] = ESP_AUDIO_FREQ_TK_60;
            Audio_freq[2] = ESP_AUDIO_FREQ_TK_60_125SPEED;
            Audio_freq[3] = ESP_AUDIO_FREQ_TK_60_150SPEED;
        }

        AY_emu = Config::AY48;

    } else if (Config::arch == "128K") {
        samplesPerFrame=ESP_AUDIO_SAMPLES_128;
        audioOverSampleDivider = ESP_AUDIO_OVERSAMPLES_DIV_128;
        audioAYDivider = ESP_AUDIO_AY_DIV_128;
        audioSampleDivider = ESP_AUDIO_SAMPLES_DIV_128;
        AY_emu = true;
        Audio_freq[0] = ESP_AUDIO_FREQ_128;
        Audio_freq[1] = ESP_AUDIO_FREQ_128;
        Audio_freq[2] = ESP_AUDIO_FREQ_128_125SPEED;
        Audio_freq[3] = ESP_AUDIO_FREQ_128_150SPEED;
    } else if (Config::arch == "+2A") {
        samplesPerFrame=ESP_AUDIO_SAMPLES_128;
        audioOverSampleDivider = ESP_AUDIO_OVERSAMPLES_DIV_128;
        audioAYDivider = ESP_AUDIO_AY_DIV_128;
        audioSampleDivider = ESP_AUDIO_SAMPLES_DIV_128;
        AY_emu = true;
        Audio_freq[0] = ESP_AUDIO_FREQ_128;
        Audio_freq[1] = ESP_AUDIO_FREQ_128;
        Audio_freq[2] = ESP_AUDIO_FREQ_128_125SPEED;
        Audio_freq[3] = ESP_AUDIO_FREQ_128_150SPEED;
    } else if (Config::arch == "Pentagon") {
        samplesPerFrame=ESP_AUDIO_SAMPLES_PENTAGON;
        audioOverSampleDivider = ESP_AUDIO_OVERSAMPLES_DIV_PENTAGON;
        audioAYDivider = ESP_AUDIO_AY_DIV_PENTAGON;
        audioSampleDivider = ESP_AUDIO_SAMPLES_DIV_PENTAGON;
        AY_emu = true;
        Audio_freq[0] = ESP_AUDIO_FREQ_PENTAGON;
        Audio_freq[1] = ESP_AUDIO_FREQ_PENTAGON;
        Audio_freq[2] = ESP_AUDIO_FREQ_PENTAGON_125SPEED;
        Audio_freq[3] = ESP_AUDIO_FREQ_PENTAGON_150SPEED;
    }

    audioTaskQueue = xQueueCreate(1, sizeof(uint8_t *));
    xTaskCreatePinnedToCore(&ESPectrum::audioTask, "audioTask", 4096, NULL, configMAX_PRIORITIES - 1, &audioTaskHandle, 1);

    audioCOVOXDivider = audioAYDivider;
    covoxData[0] = covoxData[1] = covoxData[2] = covoxData[3] = 0;

    if (Config::EarBoost) {
        AY_emu = false;
        ESPectrum::aud_volume = ESP_VOLUME_MAX;
    } else
        ESPectrum::aud_volume = Config::volume;

    ESPoffset = 0;

    AySound::init();
    AySound::set_sound_format(Audio_freq[ESP_delay],1,8);
    AySound::set_stereo(AYEMU_MONO,NULL);
    AySound::reset();

    aud_active_sources = (Config::Covox & 0x01) | (AY_emu << 1);

    Tape::Init();
    Tape::tapeFileName = "none";
    Tape::tapeStatus = TAPE_STOPPED;
    Tape::SaveStatus = SAVE_STOPPED;
    Tape::romLoading = false;

    if (Z80Ops::is128 || Z80Ops::is2a3) {
        Tape::tapeCompensation = FACTOR128K;
    } else if ((Config::arch=="TK90X" || Config::arch == "TK95") && Config::ALUTK > 0) {
        Tape::tapeCompensation = FACTORALUTK;
    } else
        Tape::tapeCompensation = 1;

    Z80::create();

    for (int i = 0; i < 128; i++) Ports::port[i] = 0xFF;
    Ports::port254 = 0;
    Ports::LastOutTo1FFD = 0;
    if (Config::joystick1 == JOY_KEMPSTON || Config::joystick2 == JOY_KEMPSTON || Config::joyPS2 == JOYPS2_KEMPSTON) Ports::port[0x1f] = 0;
    if (Config::joystick1 == JOY_FULLER || Config::joystick2 == JOY_FULLER || Config::joyPS2 == JOYPS2_FULLER) Ports::port[0x7f] = 0xff;

    ESPectrum::joystick1 = Config::joystick1;
    ESPectrum::joystick2 = Config::joystick2;

    for (int n = 0; n < 24; n++)
        ESPectrum::JoyVKTranslation[n] = (fabgl::VirtualKey) Config::joydef[n];

    rvmWD1793Reset(&fdd);

    CPU::reset();

    AudioIn::Init();

    FileUtils::initFileSystem();

    int dirlev;

    FileUtils::SNA_Path = Config::SNA_Path;
    dirlev = FileUtils::SNA_Path != "/" ? count(FileUtils::SNA_Path.begin(), FileUtils::SNA_Path.end(), '/') - 1 : 0;
    FileUtils::fileTypes[DISK_SNAFILE].dirLevel = dirlev;
    for (int i = 0; i < dirlev; i++) {
        FileUtils::fileTypes[DISK_SNAFILE].begin_row[i] = 2;
        FileUtils::fileTypes[DISK_SNAFILE].focus[i] = 2;
    }
    FileUtils::fileTypes[DISK_SNAFILE].begin_row[dirlev] = Config::SNA_begin_row;
    FileUtils::fileTypes[DISK_SNAFILE].focus[dirlev] = Config::SNA_focus;
    FileUtils::fileTypes[DISK_SNAFILE].fdMode = Config::SNA_fdMode;
    FileUtils::fileTypes[DISK_SNAFILE].fileSearch = Config::SNA_fileSearch;

    FileUtils::TAP_Path = Config::TAP_Path;
    dirlev = FileUtils::TAP_Path != "/" ? count(FileUtils::TAP_Path.begin(), FileUtils::TAP_Path.end(), '/') - 1 : 0;
    FileUtils::fileTypes[DISK_TAPFILE].dirLevel = dirlev;
    for (int i = 0; i < dirlev; i++) {
        FileUtils::fileTypes[DISK_TAPFILE].begin_row[i] = 2;
        FileUtils::fileTypes[DISK_TAPFILE].focus[i] = 2;
    }
    FileUtils::fileTypes[DISK_TAPFILE].begin_row[dirlev] = Config::TAP_begin_row;
    FileUtils::fileTypes[DISK_TAPFILE].focus[dirlev] = Config::TAP_focus;
    FileUtils::fileTypes[DISK_TAPFILE].fdMode = Config::TAP_fdMode;
    FileUtils::fileTypes[DISK_TAPFILE].fileSearch = Config::TAP_fileSearch;

    FileUtils::DSK_Path = Config::DSK_Path;
    dirlev = FileUtils::DSK_Path != "/" ? count(FileUtils::DSK_Path.begin(), FileUtils::DSK_Path.end(), '/') - 1 : 0;
    FileUtils::fileTypes[DISK_DSKFILE].dirLevel = dirlev;
    for (int i = 0; i < dirlev; i++) {
        FileUtils::fileTypes[DISK_DSKFILE].begin_row[i] = 2;
        FileUtils::fileTypes[DISK_DSKFILE].focus[i] = 2;
    }
    FileUtils::fileTypes[DISK_DSKFILE].begin_row[dirlev] = Config::DSK_begin_row;
    FileUtils::fileTypes[DISK_DSKFILE].focus[dirlev] = Config::DSK_focus;
    FileUtils::fileTypes[DISK_DSKFILE].fdMode = Config::DSK_fdMode;
    FileUtils::fileTypes[DISK_DSKFILE].fileSearch = Config::DSK_fileSearch;

    FileUtils::ESP_Path = Config::ESP_Path;
    dirlev = FileUtils::ESP_Path != "/" ? count(FileUtils::ESP_Path.begin(), FileUtils::ESP_Path.end(), '/') - 1 : 0;
    for (int i = 0; i < dirlev; i++) {
        FileUtils::fileTypes[DISK_ESPFILE].begin_row[i] = 2;
        FileUtils::fileTypes[DISK_ESPFILE].focus[i] = 2;
    }
    FileUtils::fileTypes[DISK_ESPFILE].dirLevel = dirlev;
    FileUtils::fileTypes[DISK_ESPFILE].begin_row[dirlev] = Config::ESP_begin_row;
    FileUtils::fileTypes[DISK_ESPFILE].focus[dirlev] = Config::ESP_focus;
    FileUtils::fileTypes[DISK_ESPFILE].fdMode = Config::ESP_fdMode;
    FileUtils::fileTypes[DISK_ESPFILE].fileSearch = Config::ESP_fileSearch;

    if (Config::ram_file != NO_RAM_FILE) {

        LoadSnapshot(Config::ram_file,"","",0xff);

        Config::last_ram_file = Config::ram_file;
        Config::ram_file = NO_RAM_FILE;
        Config::save("ram");

    }

    if (Config::slog_on) showMemInfo("Setup finished.");

    bootKeyboard(5);

    if (ps2kbd && PS2Controller.keyboard()->isKeyboardAvailable()) PS2Controller.keyboard()->setScancodeSet(2);
    if (ps2kbd2 && PS2Controller.keybjoystick()->isKeyboardAvailable()) PS2Controller.keybjoystick()->setScancodeSet(2);

    AudioIn::Start();
    if (Config::AudioInMode) AudioIn::Play();

    double boottime = esp_timer_get_time() - ts_start;
    printf("Boot time: %6.2f\n", boottime / 1000000);

}


//=======================================================================================
// RESET
//=======================================================================================
void ESPectrum::reset() {

    AudioIn::Pause();

    switch (Config::DiskCtrl) {
        case 0:
        case 1:
        case 2:
            MemESP::rom[4] = (uint8_t *) rom_trdos_503;
            break;
        case 3:
        case 4:
            MemESP::rom[4] = (uint8_t *) rom_trdos_505D;
    }

    for (int i = 0; i < 128; i++) Ports::port[i] = 0xFF;
    Ports::port254 = 0;
    Ports::LastOutTo1FFD = 0;
    if (Config::joystick1 == JOY_KEMPSTON || Config::joystick2 == JOY_KEMPSTON || Config::joyPS2 == JOYPS2_KEMPSTON) Ports::port[0x1f] = 0;
    if (Config::joystick1 == JOY_FULLER || Config::joystick2 == JOY_FULLER || Config::joyPS2 == JOYPS2_FULLER) Ports::port[0x7f] = 0xff;

    ESPectrum::joystick1 = Config::joystick1;
    ESPectrum::joystick2 = Config::joystick2;

    for (int n = 0; n < 24; n++)
        ESPectrum::JoyVKTranslation[n] = (fabgl::VirtualKey) Config::joydef[n];

    MemESP::Reset();
    VIDEO::Reset();

    if (Config::DiskCtrl != 0 || Z80Ops::isPentagon) {
        rvmWD1793Reset(&fdd);
    }

    Tape::tapeStatus = TAPE_STOPPED;
    Tape::tapePhase = TAPE_PHASE_STOPPED;
    Tape::SaveStatus = SAVE_STOPPED;
    Tape::romLoading = false;

    if (Z80Ops::is128 || Z80Ops::is2a3) {
        Tape::tapeCompensation = FACTOR128K;
    } else if ((Config::arch=="TK90X" || Config::arch == "TK95") && Config::ALUTK > 0) {
        Tape::tapeCompensation = FACTORALUTK;
    } else
        Tape::tapeCompensation = 1;

    if (Tape::tape != NULL && Tape::tapeFileType == TAPE_FTYPE_TAP) {
        Tape::TAP_setBlockTimings();
    }

    for (int i=0;i<ESP_AUDIO_SAMPLES_PENTAGON;i++) {
        overSamplebuf[i]=0;
        audioBuffer[i]=0;
        AySound::SamplebufAY[i]=0;
    }
    lastaudioBit=0;

    int prevAudio_freq = Audio_freq[ESP_delay];
    if (Config::arch == "48K") {
        samplesPerFrame=ESP_AUDIO_SAMPLES_48;
        audioOverSampleDivider = ESP_AUDIO_OVERSAMPLES_DIV_48;
        audioAYDivider = ESP_AUDIO_AY_DIV_48;
        audioSampleDivider = ESP_AUDIO_SAMPLES_DIV_48;
        AY_emu = Config::AY48;
        Audio_freq[0] = ESP_AUDIO_FREQ_48;
        Audio_freq[1] = ESP_AUDIO_FREQ_48;
        Audio_freq[2] = ESP_AUDIO_FREQ_48_125SPEED;
        Audio_freq[3] = ESP_AUDIO_FREQ_48_150SPEED;
    } else if (Config::arch == "TK90X" || Config::arch == "TK95") {

        switch (Config::ALUTK) {
        case 0:
            samplesPerFrame=ESP_AUDIO_SAMPLES_48;
            audioOverSampleDivider = ESP_AUDIO_OVERSAMPLES_DIV_48;
            audioAYDivider = ESP_AUDIO_AY_DIV_48;
            audioSampleDivider = ESP_AUDIO_SAMPLES_DIV_48;
            Audio_freq[0] = ESP_AUDIO_FREQ_48;
            Audio_freq[1] = ESP_AUDIO_FREQ_48;
            Audio_freq[2] = ESP_AUDIO_FREQ_48_125SPEED;
            Audio_freq[3] = ESP_AUDIO_FREQ_48_150SPEED;
            break;
        case 1:
            samplesPerFrame=ESP_AUDIO_SAMPLES_TK_50;
            audioOverSampleDivider = ESP_AUDIO_OVERSAMPLES_DIV_TK_50;
            audioAYDivider = ESP_AUDIO_AY_DIV_TK_50;
            audioSampleDivider = ESP_AUDIO_SAMPLES_DIV_TK_50;
            Audio_freq[0] = ESP_AUDIO_FREQ_TK_50;
            Audio_freq[1] = ESP_AUDIO_FREQ_TK_50;
            Audio_freq[2] = ESP_AUDIO_FREQ_TK_50_125SPEED;
            Audio_freq[3] = ESP_AUDIO_FREQ_TK_50_150SPEED;
            break;
        case 2:
            samplesPerFrame=ESP_AUDIO_SAMPLES_TK_60;
            audioOverSampleDivider = ESP_AUDIO_OVERSAMPLES_DIV_TK_60;
            audioAYDivider = ESP_AUDIO_AY_DIV_TK_60;
            audioSampleDivider = ESP_AUDIO_SAMPLES_DIV_TK_60;
            Audio_freq[0] = ESP_AUDIO_FREQ_TK_60;
            Audio_freq[1] = ESP_AUDIO_FREQ_TK_60;
            Audio_freq[2] = ESP_AUDIO_FREQ_TK_60_125SPEED;
            Audio_freq[3] = ESP_AUDIO_FREQ_TK_60_150SPEED;
        }

        AY_emu = Config::AY48;

    } else if (Config::arch == "128K") {
        samplesPerFrame=ESP_AUDIO_SAMPLES_128;
        audioOverSampleDivider = ESP_AUDIO_OVERSAMPLES_DIV_128;
        audioAYDivider = ESP_AUDIO_AY_DIV_128;
        audioSampleDivider = ESP_AUDIO_SAMPLES_DIV_128;
        AY_emu = true;
        Audio_freq[0] = ESP_AUDIO_FREQ_128;
        Audio_freq[1] = ESP_AUDIO_FREQ_128;
        Audio_freq[2] = ESP_AUDIO_FREQ_128_125SPEED;
        Audio_freq[3] = ESP_AUDIO_FREQ_128_150SPEED;
    } else if (Config::arch == "+2A") {
        samplesPerFrame=ESP_AUDIO_SAMPLES_128;
        audioOverSampleDivider = ESP_AUDIO_OVERSAMPLES_DIV_128;
        audioAYDivider = ESP_AUDIO_AY_DIV_128;
        audioSampleDivider = ESP_AUDIO_SAMPLES_DIV_128;
        AY_emu = true;
        Audio_freq[0] = ESP_AUDIO_FREQ_128;
        Audio_freq[1] = ESP_AUDIO_FREQ_128;
        Audio_freq[2] = ESP_AUDIO_FREQ_128_125SPEED;
        Audio_freq[3] = ESP_AUDIO_FREQ_128_150SPEED;
    } else if (Config::arch == "Pentagon") {
        samplesPerFrame=ESP_AUDIO_SAMPLES_PENTAGON;
        audioOverSampleDivider = ESP_AUDIO_OVERSAMPLES_DIV_PENTAGON;
        audioAYDivider = ESP_AUDIO_AY_DIV_PENTAGON;
        audioSampleDivider = ESP_AUDIO_SAMPLES_DIV_PENTAGON;
        AY_emu = true;
        Audio_freq[0] = ESP_AUDIO_FREQ_PENTAGON;
        Audio_freq[1] = ESP_AUDIO_FREQ_PENTAGON;
        Audio_freq[2] = ESP_AUDIO_FREQ_PENTAGON_125SPEED;
        Audio_freq[3] = ESP_AUDIO_FREQ_PENTAGON_150SPEED;
    }

    audioCOVOXDivider = audioAYDivider;
    covoxData[0] = covoxData[1] = covoxData[2] = covoxData[3] = 0;

    if (Config::EarBoost) AY_emu = false;

    ESPoffset = 0;

#ifdef LILKA_HAS_I2S
    if (prevAudio_freq != Audio_freq[ESP_delay]) {
        i2s_set_sample_rates(I2S_NUM_0, Audio_freq[ESP_delay]);
    }
#endif

    AySound::init();
    AySound::set_sound_format(Audio_freq[ESP_delay],1,8);
    AySound::set_stereo(AYEMU_MONO,NULL);
    AySound::reset();

    aud_active_sources = (Config::Covox & 0x01) | (AY_emu << 1);

    CPU::reset();

    AudioIn::Start();
    AudioIn::Resume();

}

//=======================================================================================
// KEYBOARD / KEMPSTON
//=======================================================================================
IRAM_ATTR bool ESPectrum::readKbd(fabgl::VirtualKeyItem *Nextkey) {

    bool r = PS2Controller.keyboard()->getNextVirtualKey(Nextkey);
    if (Nextkey->down) {
        if (Nextkey->vk == fabgl::VK_PRINTSCREEN) {
            CaptureToBmp();
            r = false;
        } else
        if (Nextkey->vk == fabgl::VK_SCROLLLOCK) {
            Config::CursorAsJoy = !Config::CursorAsJoy;
            if(ps2kbd)
                PS2Controller.keyboard()->setLEDs(false,false,Config::CursorAsJoy);
            if(ps2kbd2)
                PS2Controller.keybjoystick()->setLEDs(false, false, Config::CursorAsJoy);
            Config::save("CursorAsJoy");
            r = false;
        }
    }

    return r;
}

IRAM_ATTR void ESPectrum::readKbdJoy() {

    if (ps2kbd2) {

        fabgl::VirtualKeyItem NextKey;
        auto KbdJoy = PS2Controller.keybjoystick();

        while (KbdJoy->virtualKeyAvailable()) {
            PS2Controller.keybjoystick()->getNextVirtualKey(&NextKey);
            ESPectrum::PS2Controller.keyboard()->injectVirtualKey(NextKey.vk, NextKey.down, false);
        }

    }

}

uint8_t ESPectrum::joystick1;
uint8_t ESPectrum::joystick2;
fabgl::VirtualKey ESPectrum::JoyVKTranslation[24];

fabgl::VirtualKey ESPectrum::VK_ESPECTRUM_FIRE1 = fabgl::VK_NONE;
fabgl::VirtualKey ESPectrum::VK_ESPECTRUM_FIRE2 = fabgl::VK_NONE;
fabgl::VirtualKey ESPectrum::VK_ESPECTRUM_TAB = fabgl::VK_TAB;
fabgl::VirtualKey ESPectrum::VK_ESPECTRUM_GRAVEACCENT = fabgl::VK_GRAVEACCENT;

int ESPectrum::zxDelay = 0;

int32_t ESPectrum::mouseX = 0;
int32_t ESPectrum::mouseY = 0;
bool ESPectrum::mouseButtonL = 0;
bool ESPectrum::mouseButtonR = 0;

static uint8_t PS2cols[8] = { 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff };

IRAM_ATTR void ESPectrum::processKeyboard() {

    bool r = false;

    readKbdJoy();

    if (ps2kbd) {

        auto Kbd = PS2Controller.keyboard();
        fabgl::VirtualKeyItem NextKey;
        fabgl::VirtualKey KeytoESP;
        bool Kdown;
        bool j[10] = { true, true, true, true, true, true, true, true, true, true };
        bool jShift = true;

        while (Kbd->virtualKeyAvailable()) {

            r = readKbd(&NextKey);

            if (r) {

                KeytoESP = NextKey.vk;
                Kdown = NextKey.down;

                if (KeytoESP >= fabgl::VK_JOY1LEFT && KeytoESP <= fabgl::VK_JOY2Z) {
                    fabgl::VirtualKey jk = JoyVKTranslation[KeytoESP - fabgl::VK_JOY1LEFT];
                    if (jk != fabgl::VK_NONE)
                        ESPectrum::PS2Controller.keyboard()->injectVirtualKey(jk, Kdown, false);
                    continue;
                }

                if ((Kdown) && ((KeytoESP >= fabgl::VK_F1 && KeytoESP <= fabgl::VK_F12) || KeytoESP == fabgl::VK_PAUSE || KeytoESP == fabgl::VK_VOLUMEUP || KeytoESP == fabgl::VK_VOLUMEDOWN || KeytoESP == fabgl::VK_VOLUMEMUTE)) {

                    int64_t osd_start = esp_timer_get_time();

                    OSD::do_OSD(KeytoESP, Kbd->isVKDown(fabgl::VK_LCTRL) || Kbd->isVKDown(fabgl::VK_RCTRL), Kbd->isVKDown(fabgl::VK_LSHIFT) || Kbd->isVKDown(fabgl::VK_RSHIFT));

                    Kbd->emptyVirtualKeyQueue();

                    Kbd->injectVirtualKey(fabgl::VK_F1, false, false);
                    Kbd->injectVirtualKey(fabgl::VK_RETURN, false, false);
                    Kbd->injectVirtualKey(fabgl::VK_ESCAPE, false, false);

                    if (ps2kbd2) {

                        PS2Controller.keybjoystick()->emptyVirtualKeyQueue();

                        for (int n = 248; n <= 271; n++)
                            PS2Controller.keybjoystick()->injectVirtualKey((fabgl::VirtualKey) n, false, false);

                    }

                    for (uint8_t i = 0; i < 8; i++) ZXKeyb::ZXcols[i] = 0xff;
                    zxDelay = 15;

                    VIDEO::brdnextframe = true;

                    AudioIn::Resume();

                    ESPectrum::ts_start += esp_timer_get_time() - osd_start;

                    return;

                }

                // Reset keys
                if (Kdown && NextKey.LALT) {
                    if (NextKey.CTRL) {
                        if (KeytoESP == fabgl::VK_DELETE) {
                            Config::ram_file = NO_RAM_FILE;
                            Config::save("ram");
                            OSD::esp_hard_reset();
                        } else if (KeytoESP == fabgl::VK_BACKSPACE) {
                            if (Config::ram_file != NO_RAM_FILE) {
                                Config::ram_file = NO_RAM_FILE;
                            }
                            Config::last_ram_file = NO_RAM_FILE;
                            ESPectrum::reset();
                            return;
                        }
                    } else if (KeytoESP == fabgl::VK_BACKSPACE) {
                        if (Config::last_ram_file != NO_RAM_FILE) {
                            LoadSnapshot(Config::last_ram_file,"","",0xff);
                            Config::ram_file = Config::last_ram_file;
                        } else ESPectrum::reset();
                        return;
                    }
                }

                if (ESPectrum::joystick1 == JOY_KEMPSTON || ESPectrum::joystick2 == JOY_KEMPSTON || Config::joyPS2 == JOYPS2_KEMPSTON) Ports::port[0x1f] = 0;
                if (ESPectrum::joystick1 == JOY_FULLER || ESPectrum::joystick2 == JOY_FULLER || Config::joyPS2 == JOYPS2_FULLER) Ports::port[0x7f] = 0xff;

                if (ESPectrum::joystick1 == JOY_KEMPSTON || ESPectrum::joystick2 == JOY_KEMPSTON) {

                    for (int i = fabgl::VK_KEMPSTON_RIGHT; i <= fabgl::VK_KEMPSTON_ALTFIRE; i++)
                        if (Kbd->isVKDown((fabgl::VirtualKey) i)) {
                            bitWrite(Ports::port[0x1f], i - fabgl::VK_KEMPSTON_RIGHT, 1);
                        }

                }

                if (ESPectrum::joystick1 == JOY_FULLER || ESPectrum::joystick2 == JOY_FULLER) {

                    if (Kbd->isVKDown(fabgl::VK_FULLER_RIGHT)) {
                        bitWrite(Ports::port[0x7f], 3, 0);
                    }

                    if (Kbd->isVKDown(fabgl::VK_FULLER_LEFT)) {
                        bitWrite(Ports::port[0x7f], 2, 0);
                    }

                    if (Kbd->isVKDown(fabgl::VK_FULLER_DOWN)) {
                        bitWrite(Ports::port[0x7f], 1, 0);
                    }

                    if (Kbd->isVKDown(fabgl::VK_FULLER_UP)) {
                        bitWrite(Ports::port[0x7f], 0, 0);
                    }

                    if (Kbd->isVKDown(fabgl::VK_FULLER_FIRE)) {
                        bitWrite(Ports::port[0x7f], 7, 0);
                    }

                }

                jShift = !(Kbd->isVKDown(fabgl::VK_LSHIFT) || Kbd->isVKDown(fabgl::VK_RSHIFT));

                if (Config::CursorAsJoy) {

                    if (Config::joyPS2 == JOYPS2_KEMPSTON) {

                        if (Kbd->isVKDown(fabgl::VK_RIGHT)) {
                            j[8] = jShift;
                            bitWrite(Ports::port[0x1f], 0, j[8]);
                        }

                        if (Kbd->isVKDown(fabgl::VK_LEFT)) {
                            j[5] = jShift;
                            bitWrite(Ports::port[0x1f], 1, j[5]);
                        }

                        if (Kbd->isVKDown(fabgl::VK_DOWN)) {
                            j[6] = jShift;
                            bitWrite(Ports::port[0x1f], 2, j[6]);
                        }

                        if (Kbd->isVKDown(fabgl::VK_UP)) {
                            j[7] = jShift;
                            bitWrite(Ports::port[0x1f], 3, j[7]);
                        }

                    } else if (Config::joyPS2 == JOYPS2_FULLER) {

                        if (Kbd->isVKDown(fabgl::VK_RIGHT)) {
                            j[8] = jShift;
                            bitWrite(Ports::port[0x7f], 3, !j[8]);
                        }

                        if (Kbd->isVKDown(fabgl::VK_LEFT)) {
                            j[5] = jShift;
                            bitWrite(Ports::port[0x7f], 2, !j[5]);
                        }

                        if (Kbd->isVKDown(fabgl::VK_DOWN)) {
                            j[6] = jShift;
                            bitWrite(Ports::port[0x7f], 1, !j[6]);
                        }

                        if (Kbd->isVKDown(fabgl::VK_UP)) {
                            j[7] = jShift;
                            bitWrite(Ports::port[0x7f], 0, !j[7]);
                        }

                    } else if (Config::joyPS2 == JOYPS2_CURSOR) {

                        j[5] =  !Kbd->isVKDown(fabgl::VK_LEFT);
                        j[8] =  !Kbd->isVKDown(fabgl::VK_RIGHT);
                        j[7] =  !Kbd->isVKDown(fabgl::VK_UP);
                        j[6] =  !Kbd->isVKDown(fabgl::VK_DOWN);

                    } else if (Config::joyPS2 == JOYPS2_SINCLAIR1) {

                        if (jShift) {
                            j[9] =  !Kbd->isVKDown(fabgl::VK_UP);
                            j[8] =  !Kbd->isVKDown(fabgl::VK_DOWN);
                            j[7] =  !Kbd->isVKDown(fabgl::VK_RIGHT);
                            j[6] =  !Kbd->isVKDown(fabgl::VK_LEFT);
                        } else {
                            j[5] =  !Kbd->isVKDown(fabgl::VK_LEFT);
                            j[8] =  !Kbd->isVKDown(fabgl::VK_RIGHT);
                            j[7] =  !Kbd->isVKDown(fabgl::VK_UP);
                            j[6] =  !Kbd->isVKDown(fabgl::VK_DOWN);
                        }

                    } else if (Config::joyPS2 == JOYPS2_SINCLAIR2) {

                        if (jShift) {
                            j[4] =  !Kbd->isVKDown(fabgl::VK_UP);
                            j[3] =  !Kbd->isVKDown(fabgl::VK_DOWN);
                            j[2] =  !Kbd->isVKDown(fabgl::VK_RIGHT);
                            j[1] =  !Kbd->isVKDown(fabgl::VK_LEFT);
                        } else {
                            j[5] =  !Kbd->isVKDown(fabgl::VK_LEFT);
                            j[8] =  !Kbd->isVKDown(fabgl::VK_RIGHT);
                            j[7] =  !Kbd->isVKDown(fabgl::VK_UP);
                            j[6] =  !Kbd->isVKDown(fabgl::VK_DOWN);
                        }

                    }

                } else {

                    if (Kbd->isVKDown(fabgl::VK_RIGHT)) {
                        jShift = false;
                        j[8] = jShift;
                    }

                    if (Kbd->isVKDown(fabgl::VK_LEFT)) {
                        jShift = false;
                        j[5] = jShift;
                    }

                    if (Kbd->isVKDown(fabgl::VK_DOWN)) {
                        jShift = false;
                        j[6] = jShift;
                    }

                    if (Kbd->isVKDown(fabgl::VK_UP)) {
                        jShift = false;
                        j[7] = jShift;
                    }

                }

                if (Config::joyPS2 == JOYPS2_KEMPSTON) {

                    if (Kbd->isVKDown(fabgl::VK_KP_RIGHT)) {
                        bitWrite(Ports::port[0x1f], 0, 1);
                    }

                    if (Kbd->isVKDown(fabgl::VK_KP_LEFT)) {
                        bitWrite(Ports::port[0x1f], 1, 1);
                    }

                    if (Kbd->isVKDown(fabgl::VK_KP_DOWN) || Kbd->isVKDown(fabgl::VK_KP_CENTER)) {
                        bitWrite(Ports::port[0x1f], 2, 1);
                    }

                    if (Kbd->isVKDown(fabgl::VK_KP_UP)) {
                        bitWrite(Ports::port[0x1f], 3, 1);
                    }

                    if (Kbd->isVKDown(fabgl::VK_RALT) || Kbd->isVKDown(VK_ESPECTRUM_FIRE1)) {
                        bitWrite(Ports::port[0x1f], 4, 1);
                    }

                    if (Kbd->isVKDown(fabgl::VK_SLASH) || Kbd->isVKDown(fabgl::VK_RGUI) || Kbd->isVKDown(fabgl::VK_APPLICATION) || Kbd->isVKDown(VK_ESPECTRUM_FIRE2)) {
                        bitWrite(Ports::port[0x1f], 5, 1);
                    }

                } else if (Config::joyPS2 == JOYPS2_FULLER) {

                    if (Kbd->isVKDown(fabgl::VK_KP_RIGHT)) {
                        bitWrite(Ports::port[0x7f], 3, 0);
                    }

                    if (Kbd->isVKDown(fabgl::VK_KP_LEFT)) {
                        bitWrite(Ports::port[0x7f], 2, 0);
                    }

                    if (Kbd->isVKDown(fabgl::VK_KP_DOWN) || Kbd->isVKDown(fabgl::VK_KP_CENTER)) {
                        bitWrite(Ports::port[0x7f], 1, 0);
                    }

                    if (Kbd->isVKDown(fabgl::VK_KP_UP)) {
                        bitWrite(Ports::port[0x7f], 0, 0);
                    }

                    if (Kbd->isVKDown(fabgl::VK_RALT) || Kbd->isVKDown(VK_ESPECTRUM_FIRE1)) {
                        bitWrite(Ports::port[0x7f], 7, 0);
                    }

                } else if (Config::joyPS2 == JOYPS2_CURSOR) {

                    if (Kbd->isVKDown(fabgl::VK_KP_LEFT)) {
                        jShift = true;
                        j[5] = false;
                    };

                    if (Kbd->isVKDown(fabgl::VK_KP_RIGHT)) {
                        jShift = true;
                        j[8] = false;
                    };

                    if (Kbd->isVKDown(fabgl::VK_KP_UP)) {
                        jShift = true;
                        j[7] = false;
                    };

                    if (Kbd->isVKDown(fabgl::VK_KP_DOWN) || Kbd->isVKDown(fabgl::VK_KP_CENTER)) {
                        jShift = true;
                        j[6] = false;
                    };

                    if (Kbd->isVKDown(fabgl::VK_RALT) || Kbd->isVKDown(VK_ESPECTRUM_FIRE1)) {
                        jShift = true;
                        j[0] = false;
                    };

                } else if (Config::joyPS2 == JOYPS2_SINCLAIR1) {

                    if (Kbd->isVKDown(fabgl::VK_KP_LEFT)) {
                        jShift = true;
                        j[6] = false;
                    };

                    if (Kbd->isVKDown(fabgl::VK_KP_RIGHT)) {
                        jShift = true;
                        j[7] = false;
                    };

                    if (Kbd->isVKDown(fabgl::VK_KP_UP)) {
                        jShift = true;
                        j[9] = false;
                    };

                    if (Kbd->isVKDown(fabgl::VK_KP_DOWN) || Kbd->isVKDown(fabgl::VK_KP_CENTER)) {
                        jShift = true;
                        j[8] = false;
                    };

                    if (Kbd->isVKDown(fabgl::VK_RALT) || Kbd->isVKDown(VK_ESPECTRUM_FIRE1)) {
                        jShift = true;
                        j[0] = false;
                    };

                } else if (Config::joyPS2 == JOYPS2_SINCLAIR2) {

                    if (Kbd->isVKDown(fabgl::VK_KP_LEFT)) {
                        jShift = true;
                        j[1] = false;
                    };

                    if (Kbd->isVKDown(fabgl::VK_KP_RIGHT)) {
                        jShift = true;
                        j[2] = false;
                    };

                    if (Kbd->isVKDown(fabgl::VK_KP_UP)) {
                        jShift = true;
                        j[4] = false;
                    };

                    if (Kbd->isVKDown(fabgl::VK_KP_DOWN) || Kbd->isVKDown(fabgl::VK_KP_CENTER)) {
                        jShift = true;
                        j[3] = false;
                    };

                    if (Kbd->isVKDown(fabgl::VK_RALT) || Kbd->isVKDown(VK_ESPECTRUM_FIRE1)) {
                        jShift = true;
                        j[5] = false;
                    };

                }

                bitWrite(PS2cols[0], 0, (jShift)
                    & (!Kbd->isVKDown(fabgl::VK_BACKSPACE))
                    & (!Kbd->isVKDown(fabgl::VK_CAPSLOCK))
                    &   (!Kbd->isVKDown(VK_ESPECTRUM_GRAVEACCENT))
                    &   (!Kbd->isVKDown(VK_ESPECTRUM_TAB))
                    &   (!Kbd->isVKDown(fabgl::VK_ESCAPE))
                    );
                bitWrite(PS2cols[0], 1, (!Kbd->isVKDown(fabgl::VK_Z)) & (!Kbd->isVKDown(fabgl::VK_z)));
                bitWrite(PS2cols[0], 2, (!Kbd->isVKDown(fabgl::VK_X)) & (!Kbd->isVKDown(fabgl::VK_x)));
                bitWrite(PS2cols[0], 3, (!Kbd->isVKDown(fabgl::VK_C)) & (!Kbd->isVKDown(fabgl::VK_c)));
                bitWrite(PS2cols[0], 4, (!Kbd->isVKDown(fabgl::VK_V)) & (!Kbd->isVKDown(fabgl::VK_v)));

                bitWrite(PS2cols[1], 0, (!Kbd->isVKDown(fabgl::VK_A)) & (!Kbd->isVKDown(fabgl::VK_a)));
                bitWrite(PS2cols[1], 1, (!Kbd->isVKDown(fabgl::VK_S)) & (!Kbd->isVKDown(fabgl::VK_s)));
                bitWrite(PS2cols[1], 2, (!Kbd->isVKDown(fabgl::VK_D)) & (!Kbd->isVKDown(fabgl::VK_d)));
                bitWrite(PS2cols[1], 3, (!Kbd->isVKDown(fabgl::VK_F)) & (!Kbd->isVKDown(fabgl::VK_f)));
                bitWrite(PS2cols[1], 4, (!Kbd->isVKDown(fabgl::VK_G)) & (!Kbd->isVKDown(fabgl::VK_g)));

                bitWrite(PS2cols[2], 0, (!Kbd->isVKDown(fabgl::VK_Q)) & (!Kbd->isVKDown(fabgl::VK_q)));
                bitWrite(PS2cols[2], 1, (!Kbd->isVKDown(fabgl::VK_W)) & (!Kbd->isVKDown(fabgl::VK_w)));
                bitWrite(PS2cols[2], 2, (!Kbd->isVKDown(fabgl::VK_E)) & (!Kbd->isVKDown(fabgl::VK_e)));
                bitWrite(PS2cols[2], 3, (!Kbd->isVKDown(fabgl::VK_R)) & (!Kbd->isVKDown(fabgl::VK_r)));
                bitWrite(PS2cols[2], 4, (!Kbd->isVKDown(fabgl::VK_T)) & (!Kbd->isVKDown(fabgl::VK_t)));

                bitWrite(PS2cols[3], 0, (!Kbd->isVKDown(fabgl::VK_1)) & (!Kbd->isVKDown(fabgl::VK_EXCLAIM))
                                    &   (!Kbd->isVKDown(VK_ESPECTRUM_GRAVEACCENT))
                                    & (j[1]));
                bitWrite(PS2cols[3], 1, (!Kbd->isVKDown(fabgl::VK_2)) & (!Kbd->isVKDown(fabgl::VK_AT))
                                    &   (!Kbd->isVKDown(fabgl::VK_CAPSLOCK))
                                    & (j[2])
                                    );
                bitWrite(PS2cols[3], 2, (!Kbd->isVKDown(fabgl::VK_3)) & (!Kbd->isVKDown(fabgl::VK_HASH)) & (j[3]));
                bitWrite(PS2cols[3], 3, (!Kbd->isVKDown(fabgl::VK_4)) & (!Kbd->isVKDown(fabgl::VK_DOLLAR)) & (j[4]));
                bitWrite(PS2cols[3], 4, (!Kbd->isVKDown(fabgl::VK_5)) & (!Kbd->isVKDown(fabgl::VK_PERCENT)) & (j[5]));

                bitWrite(PS2cols[4], 0, (!Kbd->isVKDown(fabgl::VK_0)) & (!Kbd->isVKDown(fabgl::VK_RIGHTPAREN)) & (!Kbd->isVKDown(fabgl::VK_BACKSPACE)) & (j[0]));
                bitWrite(PS2cols[4], 1, !Kbd->isVKDown(fabgl::VK_9) & (!Kbd->isVKDown(fabgl::VK_LEFTPAREN)) & (j[9]));
                bitWrite(PS2cols[4], 2, (!Kbd->isVKDown(fabgl::VK_8)) & (!Kbd->isVKDown(fabgl::VK_ASTERISK)) & (j[8]));
                bitWrite(PS2cols[4], 3, (!Kbd->isVKDown(fabgl::VK_7)) & (!Kbd->isVKDown(fabgl::VK_AMPERSAND)) & (j[7]));
                bitWrite(PS2cols[4], 4, (!Kbd->isVKDown(fabgl::VK_6)) & (!Kbd->isVKDown(fabgl::VK_CARET)) & (j[6]));

                bitWrite(PS2cols[5], 0, (!Kbd->isVKDown(fabgl::VK_P)) & (!Kbd->isVKDown(fabgl::VK_p))
                                    &   (!Kbd->isVKDown(fabgl::VK_QUOTE))
                                    );
                bitWrite(PS2cols[5], 1, (!Kbd->isVKDown(fabgl::VK_O)) & (!Kbd->isVKDown(fabgl::VK_o))
                                    &   (!Kbd->isVKDown(fabgl::VK_SEMICOLON))
                                    );
                bitWrite(PS2cols[5], 2, (!Kbd->isVKDown(fabgl::VK_I)) & (!Kbd->isVKDown(fabgl::VK_i)));
                bitWrite(PS2cols[5], 3, (!Kbd->isVKDown(fabgl::VK_U)) & (!Kbd->isVKDown(fabgl::VK_u)));
                bitWrite(PS2cols[5], 4, (!Kbd->isVKDown(fabgl::VK_Y)) & (!Kbd->isVKDown(fabgl::VK_y)));

                bitWrite(PS2cols[6], 0, !Kbd->isVKDown(fabgl::VK_RETURN));
                bitWrite(PS2cols[6], 1, (!Kbd->isVKDown(fabgl::VK_L)) & (!Kbd->isVKDown(fabgl::VK_l)));
                bitWrite(PS2cols[6], 2, (!Kbd->isVKDown(fabgl::VK_K)) & (!Kbd->isVKDown(fabgl::VK_k)));
                bitWrite(PS2cols[6], 3, (!Kbd->isVKDown(fabgl::VK_J)) & (!Kbd->isVKDown(fabgl::VK_j)));
                bitWrite(PS2cols[6], 4, (!Kbd->isVKDown(fabgl::VK_H)) & (!Kbd->isVKDown(fabgl::VK_h)));

                bitWrite(PS2cols[7], 0, (!Kbd->isVKDown(fabgl::VK_SPACE))
                                &   (!Kbd->isVKDown(fabgl::VK_ESCAPE))
                );
                bitWrite(PS2cols[7], 1, (!Kbd->isVKDown(fabgl::VK_LCTRL))
                                    &   (!Kbd->isVKDown(fabgl::VK_RCTRL))
                                    &   (!Kbd->isVKDown(fabgl::VK_COMMA))
                                    &   (!Kbd->isVKDown(fabgl::VK_PERIOD))
                                    &   (!Kbd->isVKDown(fabgl::VK_SEMICOLON))
                                    &   (!Kbd->isVKDown(fabgl::VK_QUOTE))
                                    &   (!Kbd->isVKDown(VK_ESPECTRUM_TAB))
                                    );
                bitWrite(PS2cols[7], 2, (!Kbd->isVKDown(fabgl::VK_M)) & (!Kbd->isVKDown(fabgl::VK_m))
                                    &   (!Kbd->isVKDown(fabgl::VK_PERIOD))
                                    );
                bitWrite(PS2cols[7], 3, (!Kbd->isVKDown(fabgl::VK_N)) & (!Kbd->isVKDown(fabgl::VK_n))
                                    &   (!Kbd->isVKDown(fabgl::VK_COMMA))
                                    );
                bitWrite(PS2cols[7], 4, (!Kbd->isVKDown(fabgl::VK_B)) & (!Kbd->isVKDown(fabgl::VK_b)));

            }

        }

    }

    if (ZXKeyb::Exists) {

        if (ZXKBD_SS) {

            zxDelay = 15;

            int64_t osd_start = esp_timer_get_time();

            if (ZXKBD_CS) {

                if (ZXKBD_1) OSD::do_OSD(fabgl::VK_F1,0,0);
                else if (ZXKBD_2) OSD::do_OSD(fabgl::VK_F2,0,0);
                else if (ZXKBD_3) OSD::do_OSD(fabgl::VK_F3,0,0);
                else if (ZXKBD_4) OSD::do_OSD(fabgl::VK_F4,0,0);
                else if (ZXKBD_5) OSD::do_OSD(fabgl::VK_F5,0,0);
                else if (ZXKBD_6) OSD::do_OSD(fabgl::VK_F6,0,0);
                else if (ZXKBD_7) OSD::do_OSD(fabgl::VK_F7,0,0);
                else if (ZXKBD_8) OSD::do_OSD(fabgl::VK_F8,0,0);
                else if (ZXKBD_9) OSD::do_OSD(fabgl::VK_F9,0,0);
                else if (ZXKBD_0) OSD::do_OSD(fabgl::VK_F10,0,0);
                else if (ZXKBD_Q) OSD::do_OSD(fabgl::VK_F11,0,0);
                else if (ZXKBD_W) OSD::do_OSD(fabgl::VK_F12,0,0);
                else if (ZXKBD_P) OSD::do_OSD(fabgl::VK_PAUSE,0,0);
                else if (ZXKBD_I) OSD::do_OSD(fabgl::VK_F1,0,true);
                else if (ZXKBD_E) OSD::do_OSD(fabgl::VK_F5,0,true);
                else if (ZXKBD_U) OSD::do_OSD(fabgl::VK_F9,0,true);
                else if (ZXKBD_R) OSD::do_OSD(fabgl::VK_F11,true,0);
                else if (ZXKBD_T) OSD::do_OSD(fabgl::VK_F4,0,true);
                else if (ZXKBD_B) CaptureToBmp();
                else if (ZXKBD_O) OSD::do_OSD(fabgl::VK_F9,true,0);
                else if (ZXKBD_N) OSD::do_OSD(fabgl::VK_F10,true,0);
                else if (ZXKBD_K) OSD::do_OSD(fabgl::VK_F1,true,0);
                else if (ZXKBD_L) OSD::do_OSD(fabgl::VK_F2, 0, true);
                else if (ZXKBD_S) OSD::do_OSD(fabgl::VK_F3,true,0);
                else if (ZXKBD_D) OSD::do_OSD(fabgl::VK_F4,true,0);
                else if (ZXKBD_F) OSD::do_OSD(fabgl::VK_F2,true,0);
                else if (ZXKBD_Z) OSD::do_OSD(fabgl::VK_F5,true,0);
                else if (ZXKBD_X) OSD::do_OSD(fabgl::VK_F6,true,0);
                else if (ZXKBD_C) OSD::do_OSD(fabgl::VK_F7,true,0);
                else if (ZXKBD_V) OSD::do_OSD(fabgl::VK_F8,true,0);
                else zxDelay = 0;

            } else {

                if (Config::AudioInMode && Config::AudioInGPIO == KM_COL_0 && ZXKBD_L)
                    OSD::do_OSD(fabgl::VK_F2, 0, true);
                else
                    zxDelay = 0;

            }

            if (zxDelay) {

                for (uint8_t i = 0; i < 8; i++) ZXKeyb::ZXcols[i] = 0xff;

                VIDEO::brdnextframe = true;

                AudioIn::Resume();

                ESPectrum::ts_start += esp_timer_get_time() - osd_start;

                return;
            }

        }

        for (uint8_t rowidx = 0; rowidx < 8; rowidx++) {
            Ports::port[rowidx] = PS2cols[rowidx] & ZXKeyb::ZXcols[rowidx];
        }

    } else {

        if (r) {
            for (uint8_t rowidx = 0; rowidx < 8; rowidx++) {
                Ports::port[rowidx] = PS2cols[rowidx];
            }
        }

    }

    if (Config::rst_button) {

        static bool rst_state = true;
        static int rst_framecount = 0;
        if (gpio_get_level((gpio_num_t)Config::rst_button) == 0) {

            rst_framecount = rst_state ? 0 : rst_framecount + 1;

            if (rst_framecount == 100) {
                OSD::do_OSD(fabgl::VK_F12,0,0);
            }

            rst_state = false;

        } else {
            if ((rst_state == false) && (rst_framecount >= 5)) {

                int64_t osd_start = esp_timer_get_time();

                switch(Config::rst_btn_action) {
                    case RST_ACTION_RESET:
                        OSD::do_OSD(fabgl::VK_F11,0,0);
                        break;
                    case RST_ACTION_NMI:
                        Z80::triggerNMI();
                        break;
                    case RST_ACTION_STATS:
                        OSD::do_OSD(fabgl::VK_F8,0,0);
                        break;
                    case RST_ACTION_MENU:
                        ESPectrum::PS2Controller.keyboard()->injectVirtualKey(fabgl::VK_F1, true, false);
                        break;
                }

                VIDEO::brdnextframe = true;

                ESPectrum::ts_start += esp_timer_get_time() - osd_start;

            }
            rst_state = true;
        }

    }
}

//=======================================================================================
// AUDIO
//=======================================================================================

IRAM_ATTR void ESPectrum::audioTask(void *unused) {
    size_t written;
    static int16_t i2sBuf[ESP_AUDIO_SAMPLES_PENTAGON * 2];
    static int32_t dcLevel = 0;

#ifdef LILKA_HAS_I2S
    i2s_driver_uninstall(I2S_NUM_0);
    i2s_config_t i2s_cfg = {
        .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX),
        .sample_rate = (uint32_t)Audio_freq[ESP_delay],
        .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
        .channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT,
        .communication_format = I2S_COMM_FORMAT_STAND_I2S,
        .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
        .dma_buf_count = 4,
        .dma_buf_len = 512,
        .use_apll = false,
        .tx_desc_auto_clear = true
    };
    i2s_pin_config_t pin_cfg = {
        .bck_io_num = LILKA_I2S_BCLK,
        .ws_io_num = LILKA_I2S_LRCK,
        .data_out_num = LILKA_I2S_DOUT,
        .data_in_num = I2S_PIN_NO_CHANGE
    };
    i2s_driver_install(I2S_NUM_0, &i2s_cfg, 0, NULL);
    i2s_set_pin(I2S_NUM_0, &pin_cfg);
    i2s_zero_dma_buffer(I2S_NUM_0);
#endif

    for (;;) {
        xQueueReceive(audioTaskQueue, &param, portMAX_DELAY);

        if (ESP_delay) {
            overSamplebuf[faudbufcntover++] = faudioBitBuf + (flastaudioBit * (audioSampleDivider - faudioBitbufCount));
            faudioBitBuf = flastaudioBit * audioSampleDivider;
            for (; faudbufcntover < samplesPerFrame;)
                overSamplebuf[faudbufcntover++] = faudioBitBuf;

            switch (aud_active_sources) {
            case 0:
                for (int i = 0; i < samplesPerFrame; i++)
                    audioBuffer[i] = (overSamplebuf[i] / audioSampleDivider);
                break;
            case 1:
                for (; faudbufcntCOVOX < samplesPerFrame;)
                    SamplebufCOVOX[faudbufcntCOVOX++] = fcovoxMix;
                for (int i = 0; i < samplesPerFrame; i++) {
                    int beeper = (overSamplebuf[i] / audioSampleDivider) + SamplebufCOVOX[i];
                    audioBuffer[i] = beeper > 255 ? 255 : beeper;
                }
                break;
            case 2:
                if (faudbufcntAY < samplesPerFrame)
                    AySound::gen_sound(samplesPerFrame - faudbufcntAY, faudbufcntAY);
                for (int i = 0; i < samplesPerFrame; i++) {
                    int beeper = (overSamplebuf[i] / audioSampleDivider) + AySound::SamplebufAY[i];
                    audioBuffer[i] = beeper > 255 ? 255 : beeper;
                }
                break;
            case 3:
                for (; faudbufcntCOVOX < samplesPerFrame;)
                    SamplebufCOVOX[faudbufcntCOVOX++] = fcovoxMix;
                if (faudbufcntAY < samplesPerFrame)
                    AySound::gen_sound(samplesPerFrame - faudbufcntAY, faudbufcntAY);
                for (int i = 0; i < samplesPerFrame; i++) {
                    int beeper = (overSamplebuf[i] / audioSampleDivider) + AySound::SamplebufAY[i] + SamplebufCOVOX[i];
                    audioBuffer[i] = beeper > 255 ? 255 : beeper;
                }
                break;
            }

#ifdef LILKA_HAS_I2S
            int n = samplesPerFrame;
            if (n > ESP_AUDIO_SAMPLES_PENTAGON) n = ESP_AUDIO_SAMPLES_PENTAGON;

            int vol = (aud_volume <= 0) ? (16 + aud_volume) : aud_volume;
            if (vol < 0) vol = 0;
            if (vol > 16) vol = 16;

            for (int i = 0; i < n; i++) {
                int32_t raw = (int32_t)audioBuffer[i] << 8;
                dcLevel += (raw - dcLevel) >> 7;
                int32_t sample = ((raw - dcLevel) * vol) >> 3;

                if (sample > 32767) sample = 32767;
                else if (sample < -32767) sample = -32767;

                i2sBuf[i * 2]     = (int16_t)sample;
                i2sBuf[i * 2 + 1] = (int16_t)sample;
            }
            i2s_write(I2S_NUM_0, i2sBuf, n * 2 * sizeof(int16_t), &written, portMAX_DELAY);
#endif
        }

        xQueueReceive(audioTaskQueue, &param, portMAX_DELAY);
    }
}

//=======================================================================================
// Beeper audiobuffer generation (oversample)
//=======================================================================================
IRAM_ATTR void ESPectrum::BeeperGetSample() {
    uint32_t audbufpos = CPU::tstates / audioOverSampleDivider;
    for (;audbufcnt < audbufpos; audbufcnt++) {
        audioBitBuf += lastaudioBit;
        if(++audioBitbufCount == audioSampleDivider) {
            overSamplebuf[audbufcntover++] = audioBitBuf;
            audioBitBuf = 0;
            audioBitbufCount = 0;
        }
    }
}

//=======================================================================================
// AY audiobuffer generation (oversample)
//=======================================================================================
IRAM_ATTR void ESPectrum::AYGetSample() {
    uint32_t audbufpos = CPU::tstates / audioAYDivider;
    if (audbufpos > audbufcntAY) {
        AySound::gen_sound(audbufpos - audbufcntAY, audbufcntAY);
        audbufcntAY = audbufpos;
    }
}

//=======================================================================================
// COVOX audiobuffer generation
//=======================================================================================
IRAM_ATTR void ESPectrum::COVOXGetSample() {
    uint32_t audbufpos = CPU::tstates / audioCOVOXDivider;
    if (audbufpos > audbufcntCOVOX) {
        covoxMix = (covoxData[0] + covoxData[1] + covoxData[2] + covoxData[3]) >> 2;
        for (int i=audbufcntCOVOX;i<audbufpos;i++)
            SamplebufCOVOX[i] = covoxMix;
        audbufcntCOVOX = audbufpos;
    }
}

//=======================================================================================
// MAIN LOOP
//=======================================================================================

IRAM_ATTR void ESPectrum::loop() {

static uint8_t OSDbgcolor = 1;

for(;;) {

    ts_start = esp_timer_get_time();

    xQueueSend(audioTaskQueue, &param, portMAX_DELAY);

    CPU::loop();

    faudbufcntover = audbufcntover;
    faudioBitBuf = audioBitBuf;
    faudioBitbufCount = audioBitbufCount;
    faudbufcntAY = audbufcntAY;
    faudbufcntCOVOX = audbufcntCOVOX;
    flastaudioBit = lastaudioBit;
    fcovoxMix = covoxMix;

    xQueueSend(audioTaskQueue, &param, portMAX_DELAY);

    AudioIn::PrepareFrame();

    processKeyboard();

    if (VIDEO::OSD && VIDEO::framecnt >= 50) {

        if (VIDEO::OSD & 0x04) {

            if (VIDEO::framecnt >= 100) {

                if (!Config::EarBoost) {
                    Config::volume = aud_volume;
                    Config::save("volume");
                }

                VIDEO::OSD &= 0xfb;

                if (VIDEO::OSD == 0) {

                    if (Config::aspect_16_9)
                        VIDEO::Draw_OSD169 = Z80Ops::is2a3 ? VIDEO::MainScreen_2A3 : VIDEO::MainScreen;
                    else
                        VIDEO::Draw_OSD43 = Z80Ops::isPentagon ? VIDEO::BottomBorder_Pentagon :  VIDEO::BottomBorder;

                    VIDEO::brdnextframe = true;

                }

            }

        }

        if ((VIDEO::OSD & 0x04) == 0) {

            if (VIDEO::OSD == 1 && Tape::tapeStatus==TAPE_LOADING) {

                snprintf(OSD::stats_lin1, sizeof(OSD::stats_lin1), " %-12s %04d/%04d ", Tape::tapeFileName.substr(0 + ESPectrum::TapeNameScroller, 12).c_str(), Tape::tapeCurBlock + 1, Tape::tapeNumBlocks);

                float percent = (float)((Tape::tapebufByteCount + Tape::tapePlayOffset) * 100) / (float)Tape::tapeFileSize;
                snprintf(OSD::stats_lin2, sizeof(OSD::stats_lin2), " %05.2f%% %07d%s%07d ", percent, Tape::tapebufByteCount + Tape::tapePlayOffset, "/" , Tape::tapeFileSize);

                if ((++ESPectrum::TapeNameScroller + 12) > Tape::tapeFileName.length()) ESPectrum::TapeNameScroller = 0;

                OSD::drawStats();

            } else if (VIDEO::OSD == 2) {

                snprintf(OSD::stats_lin1, sizeof(OSD::stats_lin1), "CPU: %05d  IDL: %05d  ", (int)(ESPectrum::elapsed), (int)(ESPectrum::idle));
                snprintf(OSD::stats_lin2, sizeof(OSD::stats_lin2), "FPS:%6.2f  FND:%6.2f  ", VIDEO::framecnt / (ESPectrum::totalseconds / 1000000), VIDEO::framecnt / (ESPectrum::totalsecondsnodelay / 1000000));

                OSD::drawStats();

            }

            totalseconds = 0;
            totalsecondsnodelay = 0;
            VIDEO::framecnt = 0;

        }

        OSDbgcolor = ESP_delay;

    }

    if (!(VIDEO::flash_ctr++ & 0x0f)) VIDEO::flashing ^= 0x80;

    if (VIDEO::OSD == 2 && (VIDEO::framecnt & 1)) {
        if (ESPectrum::fdd.led)
            VIDEO::vga.fillRect(VIDEO::osdstartX + 137 , VIDEO::brdlin_osdstart + 2, 5, 4, zxColor( ESPectrum::fdd.led == 1 ? 4 : 2, 1));
        else
            VIDEO::vga.fillRect(VIDEO::osdstartX + 137 , VIDEO::brdlin_osdstart + 2, 5, 4, zxColor( OSDbgcolor, 0));
    }

    #ifdef ESPECTRUM_PSRAM
    #ifdef TIME_MACHINE
    if (Config::psram_size && Config::TimeMachine) MemESP::Tm_DoTimeMachine();
    #endif
    #endif

    VIDEO::vga.blitToLilka();
    elapsed = esp_timer_get_time() - ts_start;
    idle = target[ESP_delay] - elapsed - ESPoffset;

    totalsecondsnodelay += elapsed;

    if (!ESP_delay) {
        totalseconds += elapsed;
        continue;
    }

    if(Config::videomode && !Config::EarBoost && !Config::MicBoost && AudioIn::Status != AUDIOIN_PLAY && ESP_delay == 1) {

        for (;;)
            if (vsync) {
                vsync = false;
                break;
            }

    } else {

        if (idle > 0)
            delayMicroseconds(idle);

        if (++sync_cnt & 0x10) {
            ESPoffset = 0;
            sync_cnt = 0;
        }

    }

    totalseconds += esp_timer_get_time() - ts_start;

}

}