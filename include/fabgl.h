#pragma once
#include <stdint.h>
#include <lilka.h>
#define ASCII_SPC 0x20
#define ASCII_TAB 0x09

typedef void (*LilkaBlitCallback)();

inline LilkaBlitCallback& getLilkaBlitCallback() {
    static LilkaBlitCallback cb = nullptr;
    return cb;
}

inline uint32_t& getLastLilkaBlitMs() {
    static uint32_t ms = 0;
    return ms;
}

enum class PS2Preset {
    zxKeyb,
    KeyboardPort0,
    MousePort0,
    KeyboardPort0_KeybJoystickPort1,
    KeyboardPort0_MousePort1
};

enum class KbdMode {
    CreateVirtualKeysQueue
};

namespace fabgl {
enum VirtualKey {
    VK_NONE = 0,
    VK_0, VK_1, VK_2, VK_3, VK_4, VK_5, VK_6, VK_7, VK_8, VK_9,
    VK_A, VK_a, VK_B, VK_b, VK_C, VK_c, VK_D, VK_d, VK_E, VK_e,
    VK_F, VK_f, VK_G, VK_g, VK_H, VK_h, VK_I, VK_i, VK_J, VK_j,
    VK_K, VK_k, VK_L, VK_l, VK_M, VK_m, VK_N, VK_n, VK_O, VK_o,
    VK_P, VK_p, VK_Q, VK_q, VK_R, VK_r, VK_S, VK_s, VK_T, VK_t,
    VK_U, VK_u, VK_V, VK_v, VK_W, VK_w, VK_X, VK_x, VK_Y, VK_y,
    VK_Z, VK_z,
    VK_EXCLAIM, VK_AT, VK_HASH, VK_DOLLAR, VK_PERCENT, VK_CARET,
    VK_AMPERSAND, VK_ASTERISK, VK_LEFTPAREN, VK_RIGHTPAREN,
    VK_BACKSPACE, VK_TAB, VK_RETURN, VK_ESCAPE, VK_SPACE,
    VK_LSHIFT, VK_RSHIFT, VK_LCTRL, VK_RCTRL, VK_LALT, VK_RALT,
    VK_CAPSLOCK, VK_SCROLLLOCK, VK_PRINTSCREEN, VK_PAUSE,
    VK_DELETE, VK_GRAVEACCENT, VK_QUOTE, VK_SEMICOLON, VK_COMMA, VK_PERIOD, VK_SLASH,
    VK_RGUI, VK_APPLICATION,
    VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT,
    VK_PAGEUP, VK_PAGEDOWN, VK_HOME, VK_END,
    VK_KP_UP, VK_KP_DOWN, VK_KP_LEFT, VK_KP_RIGHT, VK_KP_CENTER,
    VK_F1, VK_F2, VK_F3, VK_F4, VK_F5, VK_F6, VK_F7, VK_F8, VK_F9, VK_F10, VK_F11, VK_F12,
    VK_VOLUMEUP, VK_VOLUMEDOWN, VK_VOLUMEMUTE,
    VK_KEMPSTON_RIGHT, VK_KEMPSTON_LEFT, VK_KEMPSTON_DOWN, VK_KEMPSTON_UP, VK_KEMPSTON_FIRE, VK_KEMPSTON_ALTFIRE,
    VK_FULLER_RIGHT, VK_FULLER_LEFT, VK_FULLER_DOWN, VK_FULLER_UP, VK_FULLER_FIRE,
    VK_JOY1LEFT, VK_JOY1RIGHT, VK_JOY1UP, VK_JOY1DOWN, VK_JOY1A, VK_JOY1B, VK_JOY1C, VK_JOY1X, VK_JOY1Y, VK_JOY1Z,
    VK_JOY2LEFT, VK_JOY2RIGHT, VK_JOY2UP, VK_JOY2DOWN, VK_JOY2A, VK_JOY2B, VK_JOY2C, VK_JOY2X, VK_JOY2Y, VK_JOY2Z
};
struct LilkaOSKState {
    bool visible = false;
    bool dirty = false;
    int row = 0;
    int col = 1;
    bool csLock = false;
    bool ssLock = false;
    bool oskComboActive = false;
    bool startComboActive = false;
    bool key1Down = false;
    bool altFireDown = false;
    VirtualKey heldKey = VK_NONE;
};

inline LilkaOSKState& getLilkaOSK() {
    static LilkaOSKState st;
    return st;
}
struct VirtualKeyItem {
    VirtualKey vk;
    bool down;
    bool SHIFT;
    bool LALT;
    bool CTRL;
    uint8_t ASCII;
};

class Mouse {
public:
    bool isMouseAvailable() const { return false; }
    void setResolution(int) {}
    void setSampleRate(int) {}
    void setScaling(int) {}
};

class Keyboard {
public:
    static constexpr int QSIZE = 64;
    VirtualKeyItem queue[QSIZE];
    int head = 0, tail = 0;
    bool keyState[300] = {false};
    void injectVirtualKey(VirtualKey vk, bool down, bool lalt = false, bool ralt = false,
                          bool ctrl = false, bool shift = false, bool gui = false) {
        (void)ralt; (void)gui;
        if (vk < 300) keyState[vk] = down;
        int next = (head + 1) % QSIZE;
        if (next != tail) {
            queue[head].vk = vk;
            queue[head].down = down;
            queue[head].SHIFT = shift;
            queue[head].LALT = lalt;
            queue[head].CTRL = ctrl;
            queue[head].ASCII = 0;
            head = next;
        }
    }
    void syncBtn(const lilka::ButtonState& btn, VirtualKey vk1, VirtualKey vk2 = VK_NONE) {
        if (btn.justPressed) {
            injectVirtualKey(vk1, true);
            if (vk2 != VK_NONE) injectVirtualKey(vk2, true);
        } else if (btn.justReleased) {
            injectVirtualKey(vk1, false);
            if (vk2 != VK_NONE) injectVirtualKey(vk2, false);
        }
    }
    void releaseUpDown() {
        if (isVKDown(VK_UP)) injectVirtualKey(VK_UP, false);
        if (isVKDown(VK_KEMPSTON_UP)) injectVirtualKey(VK_KEMPSTON_UP, false);
        if (isVKDown(VK_DOWN)) injectVirtualKey(VK_DOWN, false);
        if (isVKDown(VK_KEMPSTON_DOWN)) injectVirtualKey(VK_KEMPSTON_DOWN, false);
    }
    void releaseGameCD(LilkaOSKState& osk) {
        if (osk.key1Down) {
            injectVirtualKey(VK_1, false);
            osk.key1Down = false;
        }
        if (osk.altFireDown) {
            injectVirtualKey(VK_KEMPSTON_ALTFIRE, false);
            osk.altFireDown = false;
        }
    }
    void closeOSK(LilkaOSKState& osk) {
        if (osk.heldKey != VK_NONE) {
            injectVirtualKey(osk.heldKey, false);
            osk.heldKey = VK_NONE;
        }
        if (osk.csLock) {
            osk.csLock = false;
            injectVirtualKey(VK_LSHIFT, false);
        }
        if (osk.ssLock) {
            osk.ssLock = false;
            injectVirtualKey(VK_LCTRL, false);
        }
        osk.visible = false;
        osk.dirty = false;
    }
    // Poll Lilka Keys
    void pollLilka() {
        static const VirtualKey oskKeys[4][10] = {
            {VK_1, VK_2, VK_3, VK_4, VK_5, VK_6, VK_7, VK_8, VK_9, VK_0},
            {VK_Q, VK_W, VK_E, VK_R, VK_T, VK_Y, VK_U, VK_I, VK_O, VK_P},
            {VK_A, VK_S, VK_D, VK_F, VK_G, VK_H, VK_J, VK_K, VK_L, VK_RETURN},
            {VK_LSHIFT, VK_Z, VK_X, VK_C, VK_V, VK_B, VK_N, VK_M, VK_LCTRL, VK_SPACE}
        };

        static uint32_t volHoldStart = 0;
        static uint32_t volLastRepeat = 0;
        uint32_t now = millis();
        lilka::State s = lilka::controller.getState();
        LilkaOSKState& osk = getLilkaOSK();

        // Binding Lilka keys
        if (s.start.justPressed) {
            osk.startComboActive = false;
        }
        if (s.start.pressed) {
            if (s.up.justPressed) {
                osk.startComboActive = true;
                releaseUpDown();
                injectVirtualKey(VK_VOLUMEUP, true);
                injectVirtualKey(VK_VOLUMEUP, false);
                volHoldStart = now;
                volLastRepeat = now;
            } else if (s.up.pressed && osk.startComboActive && (now - volHoldStart > 350) && (now - volLastRepeat > 120)) {
                injectVirtualKey(VK_VOLUMEUP, true);
                injectVirtualKey(VK_VOLUMEUP, false);
                volLastRepeat = now;
            }
            if (s.down.justPressed) {
                osk.startComboActive = true;
                releaseUpDown();
                injectVirtualKey(VK_VOLUMEDOWN, true);
                injectVirtualKey(VK_VOLUMEDOWN, false);
                volHoldStart = now;
                volLastRepeat = now;
            } else if (s.down.pressed && osk.startComboActive && (now - volHoldStart > 350) && (now - volLastRepeat > 120)) {
                injectVirtualKey(VK_VOLUMEDOWN, true);
                injectVirtualKey(VK_VOLUMEDOWN, false);
                volLastRepeat = now;
            }
        }
        if (s.start.justReleased) {
            if (!osk.startComboActive) {
                if (osk.visible) closeOSK(osk);
                injectVirtualKey(VK_F1, true);
                injectVirtualKey(VK_F1, false);
            }
            osk.startComboActive = false;
            volHoldStart = 0;
        }

        // SELECT toggles the on-screen keyboard once per physical press.
        // Initialize from the current state to avoid a false press at startup.
        static bool selectStateInitialized = false;
        static bool selectWasPressed = false;

        if (!selectStateInitialized) {
            selectWasPressed = s.select.pressed;
            selectStateInitialized = true;
        } else if (s.select.pressed && !selectWasPressed) {
            if (osk.visible) {
                closeOSK(osk);
            } else {
                releaseGameCD(osk);
                osk.visible = true;
                osk.dirty = true;
            }
        }
        selectWasPressed = s.select.pressed;

        // The OSK is controlled by SELECT alone; D remains AltFire.
        const bool bothDSelect = false;
        osk.oskComboActive = false;

        if (osk.visible) {
            if (!s.start.pressed) {
                if (s.up.justPressed) { osk.row = (osk.row + 3) % 4; osk.dirty = true; }
                if (s.down.justPressed) { osk.row = (osk.row + 1) % 4; osk.dirty = true; }
            }
            if (s.left.justPressed) { osk.col = (osk.col + 9) % 10; osk.dirty = true; }
            if (s.right.justPressed) { osk.col = (osk.col + 1) % 10; osk.dirty = true; }
            if (s.a.justPressed) {
                VirtualKey vk = oskKeys[osk.row][osk.col];
                if (vk == VK_LSHIFT) {
                    osk.csLock = !osk.csLock;
                    osk.dirty = true;
                    injectVirtualKey(VK_LSHIFT, osk.csLock);
                } else if (vk == VK_LCTRL) {
                    osk.ssLock = !osk.ssLock;
                    osk.dirty = true;
                    injectVirtualKey(VK_LCTRL, osk.ssLock);
                } else {
                    osk.heldKey = vk;
                    injectVirtualKey(vk, true);
                }
            } else if ((s.a.justReleased || !s.a.pressed) && osk.heldKey != VK_NONE) {
                injectVirtualKey(osk.heldKey, false);
                osk.heldKey = VK_NONE;
            }
            if (s.b.justPressed) {
                closeOSK(osk);
            }
        } else {
            if (!s.start.pressed) {
                syncBtn(s.up, VK_UP, VK_KEMPSTON_UP);
                syncBtn(s.down, VK_DOWN, VK_KEMPSTON_DOWN);
            }
            syncBtn(s.left, VK_LEFT, VK_KEMPSTON_LEFT);
            syncBtn(s.right, VK_RIGHT, VK_KEMPSTON_RIGHT);
            syncBtn(s.a, VK_KEMPSTON_FIRE, VK_RETURN);
            syncBtn(s.b, VK_SPACE);
            if (!bothDSelect && !osk.oskComboActive) {
                if (s.c.justPressed && !osk.key1Down) {
                    osk.key1Down = true;
                    injectVirtualKey(VK_1, true);
                }
                if (s.d.justPressed && !osk.altFireDown) {
                    osk.altFireDown = true;
                    injectVirtualKey(VK_KEMPSTON_ALTFIRE, true);
                }
            }
            if ((s.c.justReleased || !s.c.pressed) && osk.key1Down) {
                osk.key1Down = false;
                injectVirtualKey(VK_1, false);
            }
            if ((s.d.justReleased || !s.d.pressed) && osk.altFireDown) {
                osk.altFireDown = false;
                injectVirtualKey(VK_KEMPSTON_ALTFIRE, false);
            }
        }

        if (now - getLastLilkaBlitMs() >= 35 && getLilkaBlitCallback()) {
            getLilkaBlitCallback()();
        }
    }
    bool virtualKeyAvailable() {
        pollLilka();
        return head != tail;
    }

    bool getNextVirtualKey(VirtualKeyItem* item) {
        if (head == tail) return false;
        *item = queue[tail];
        tail = (tail + 1) % QSIZE;
        return true;
    }
    void emptyVirtualKeyQueue() { head = tail = 0; }
    bool isVKDown(VirtualKey vk) const { return (vk < 300) ? keyState[vk] : false; }
    bool isKeyboardAvailable() const { return true; }
    void setLEDs(bool, bool, bool) {}
    void setScancodeSet(int) {}
};

class PS2Controller {
public:
    Keyboard kbd;
    Mouse mse;
    void begin(PS2Preset, KbdMode) {}
    Keyboard* keyboard() { return &kbd; }
    Keyboard* keybjoystick() { return &kbd; }
    Mouse* mouse() { return &mse; }
};
} // namespace fabgl
