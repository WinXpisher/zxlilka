#pragma once
#include <lilka.h>
#include <esp_heap_caps.h>
#include <fabgl.h>
#include "../Graphics/GraphicsR2G2B2S2Swapped.h"

enum vmodeproperties {
    hRes = 0,
    vRes = 1,
    vDiv = 2
};

static const int vidmodes[32][3] = {
    {320, 240, 1}, {320, 240, 1}, {360, 200, 1}, {360, 200, 1},
    {320, 240, 1}, {320, 240, 1}, {360, 200, 1}, {360, 200, 1},
    {320, 240, 1}, {320, 240, 1}, {360, 200, 1}, {360, 200, 1},
    {320, 240, 1}, {320, 240, 1}, {360, 200, 1}, {360, 200, 1},
    {320, 240, 1}, {320, 240, 1}, {360, 200, 1}, {360, 200, 1},
    {320, 240, 1}, {320, 240, 1}, {360, 200, 1}, {360, 200, 1},
    {352, 272, 1}, {352, 272, 1}, {352, 224, 1}, {352, 272, 1},
    {352, 272, 1}, {320, 240, 1}, {320, 240, 1}, {320, 240, 1}
};

class VGA6Bit : public GraphicsR2G2B2S2Swapped {
public:
    static constexpr int STRIP_H = 30;
    bool VGA6Bit_useinterrupt = false;
    int CenterH = 0;
    int CenterV = 0;

    uint16_t* dmaFrameBuffer = nullptr;
    uint16_t palette565[256];

    static VGA6Bit*& instance() {
        static VGA6Bit* inst = nullptr;
        return inst;
    }

    static void staticBlit() {
        if (instance()) instance()->blitToLilka();
    }

    VGA6Bit() {}

    bool init(int mode, const int* redPins, const int* greenPins, const int* bluePins,
              int hsyncPin, int vsyncPin, int clockPin = -1) {
        frameBuffer = (Color**)heap_caps_malloc(240 * sizeof(Color*), MALLOC_CAP_INTERNAL | MALLOC_CAP_32BIT);
        uint8_t* rawPool = (uint8_t*)heap_caps_calloc(320 * 240, 1, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        for (int y = 0; y < 240; y++) {
            frameBuffer[y] = (Color*)(rawPool + y * 320);
        }

        setResolution(320, 240);

        dmaFrameBuffer = (uint16_t*)heap_caps_malloc(280 * STRIP_H * sizeof(uint16_t), MALLOC_CAP_DMA);

        for (int i = 0; i < 256; i++) {
            uint8_t r2 = (i >> 0) & 0x03;
            uint8_t g2 = (i >> 2) & 0x03;
            uint8_t b2 = (i >> 4) & 0x03;
            uint16_t r5 = (r2 * 31) / 3;
            uint16_t g6 = (g2 * 63) / 3;
            uint16_t b5 = (b2 * 31) / 3;
            palette565[i] = (r5 << 11) | (g6 << 5) | b5;
        }

        instance() = this;
        getLilkaBlitCallback() = &VGA6Bit::staticBlit;
        return true;
    }

    void blitOSKStrip(int y0) {
        static const char* labels[4][10] = {
            {"1","2","3","4","5","6","7","8","9","0"},
            {"Q","W","E","R","T","Y","U","I","O","P"},
            {"A","S","D","F","G","H","J","K","L","EN"},
            {"CS","Z","X","C","V","B","N","M","SS","SP"}
        };
        const auto& osk = fabgl::getLilkaOSK();
        for (int dy = 0; dy < STRIP_H; dy++) {
            int y = y0 + dy;
            int r = (y >= 150) ? (y - 150) / 22 : 4;
            uint16_t* rowPtr = dmaFrameBuffer + dy * 280;
            for (int x = 0; x < 280; x++) {
                int c = x / 28;
                bool border = (y < 150) || (r >= 4) || ((y - 150) % 22 == 0) || (x % 28 == 0);
                if (border) { rowPtr[x] = 0x18E3; continue; }
                bool sel = (r == osk.row && c == osk.col);
                bool lock = (r == 3 && c == 0 && osk.csLock) || (r == 3 && c == 8 && osk.ssLock);
                rowPtr[x] = sel ? 0xFFE0 : (lock ? 0x07E0 : 0x3186);
            }
        }
        lilka::display.draw16bitRGBBitmap(0, y0, dmaFrameBuffer, 280, STRIP_H);
        lilka::display.setTextSize(1);
        for (int r = 0; r < 4; r++) {
            int ky = 151 + r * 22;
            if (ky < y0 || ky >= y0 + STRIP_H) continue;
            for (int c = 0; c < 10; c++) {
                bool sel = (r == osk.row && c == osk.col);
                bool lock = (r == 3 && c == 0 && osk.csLock) || (r == 3 && c == 8 && osk.ssLock);
                uint16_t bg = sel ? 0xFFE0 : (lock ? 0x07E0 : 0x3186);
                lilka::display.setTextColor((sel || lock) ? 0x0000 : 0xFFFF, bg);
                lilka::display.setCursor(c * 28 + 7, ky + 7);
                lilka::display.print(labels[r][c]);
            }
        }
    }

    // Correct place ZX display on Lilka
    void blitToLilka() {
        if (!frameBuffer || !dmaFrameBuffer) return;

        fabgl::LilkaOSKState& osk = fabgl::getLilkaOSK();

        // Limit display refresh when virtual keyboard is hidden
        static uint32_t lastBlitMs = 0;
        const uint32_t now = millis();

        const uint32_t minIntervalMs = osk.visible ? 20 : 33;

        if (lastBlitMs != 0 &&
            now - lastBlitMs < minIntervalMs) {
            return;
        }

        lastBlitMs = now;
        getLastLilkaBlitMs() = now;

        int maxY = osk.visible ? 150 : 240;

        for (int y0 = 0; y0 < maxY; y0 += STRIP_H) {
            uint16_t* dst = dmaFrameBuffer;
            for (int dy = 0; dy < STRIP_H; dy++) {
                const uint8_t* src = (const uint8_t*)frameBuffer[y0 + dy];
                for (int x = 0; x < 280; x++) {
                    *dst++ = palette565[src[(x + 12) ^ 2]];
                }
            }
            lilka::display.draw16bitRGBBitmap(0, y0, dmaFrameBuffer, 280, STRIP_H);
        }

        if (osk.visible && osk.dirty) {
            blitOSKStrip(150);
            blitOSKStrip(180);
            blitOSKStrip(210);
            osk.dirty = false;
        }
    }

    virtual Color** allocateFrameBuffer() override { return frameBuffer; }
    static void interrupt(void* arg);
};