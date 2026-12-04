#ifndef ESPectrum_hardpins_h

#define ESPectrum_hardpins_h



#include <lilka/config.h>

#include <driver/spi_common.h>



#ifndef SPI_DMA_CH1

#define SPI_DMA_CH1 SPI_DMA_CH_AUTO

#endif



// Заглушки констант Watchdog та eFuse класичного ESP32 для сумісності з ESP32-S3

#ifndef RTC_WDT_STG_SEL_OFF

#define RTC_WDT_STG_SEL_OFF 0

#define RTC_WDT_STG_SEL_INT 1

#define RTC_WDT_STG_SEL_RESET_CPU 2

#define RTC_WDT_STG_SEL_RESET_SYSTEM 3

#define RTC_WDT_STG_SEL_RESET_RTC 4

#endif



#ifndef EFUSE_RD_CHIP_VER_PKG_ESP32D0WDQ6

#define EFUSE_RD_CHIP_VER_PKG_ESP32D0WDQ6 0

#define EFUSE_RD_CHIP_VER_PKG_ESP32D0WDQ5 1

#define EFUSE_RD_CHIP_VER_PKG_ESP32D2WDQ5 2

#define EFUSE_RD_CHIP_VER_PKG_ESP32PICOD2 4

#define EFUSE_RD_CHIP_VER_PKG_ESP32PICOD4 5

#define EFUSE_RD_CHIP_VER_PKG_ESP32PICOV302 6

#define EFUSE_RD_CHIP_VER_PKG_ESP32D0WDR2V3 7

#endif



// Заглушки пінів SD для FileUtils.cpp

#define PIN_NUM_MISO_LILYGO_ESPECTRUM -1

#define PIN_NUM_MOSI_LILYGO_ESPECTRUM -1

#define PIN_NUM_CLK_LILYGO_ESPECTRUM -1

#define PIN_NUM_CS_LILYGO_ESPECTRUM -1



#define PIN_NUM_MISO_SBCFABGL -1

#define PIN_NUM_MOSI_SBCFABGL -1

#define PIN_NUM_CLK_SBCFABGL -1

#define PIN_NUM_CS_SBCFABGL -1



// Заглушки пінів VGA

#define RED_PINS_6B -1, -1

#define GRE_PINS_6B -1, -1

#define BLU_PINS_6B -1, -1

#define HSYNC_PIN -1

#define VSYNC_PIN -1



// Заглушки пінів клавіатурної мембрани та зсувного регістра

#define KM_COL_0 -1

#define KM_COL_1 -1

#define KM_COL_2 -1

#define KM_COL_3 -1

#define KM_COL_4 -1

#define SR_CLK -1

#define SR_LOAD -1

#define SR_DATA -1



#ifdef LILKA_GPIO_I2S_BCLK

#define LILKA_HAS_I2S 1

#endif



#endif // ESPectrum_hardpins_h