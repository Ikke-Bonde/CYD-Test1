#include <Arduino.h>
#define LGFX_SUNTON_ESP32_2432S028
#include <LovyanGFX.hpp>
#include <LGFX_AUTODETECT.hpp>
#include <lvgl.h>
#include <algorithm>

namespace {
constexpr int screenWidth = 320;
constexpr int screenHeight = 240;
constexpr int fieldX = 12;
constexpr int fieldY = 55;
constexpr int fieldWidth = 296;
constexpr int fieldHeight = 124;
constexpr int particleCount = 96;

LGFX lcd;
alignas(4) uint16_t displayBuffer[screenWidth * 12];
alignas(4) uint16_t field[fieldWidth * fieldHeight];
lv_obj_t *canvas;
lv_obj_t *paletteLabel;
bool paused = false;
uint8_t palette = 0;

struct Particle {
    float x, y;
    float vx, vy;
    uint8_t hue;
    uint8_t life;
};
Particle particles[particleCount];
size_t nextParticle = 0;

constexpr uint16_t paletteHues[] = {165, 285, 15};
const char *const paletteNames[] = {"Aurora", "Nova", "Solar"};

void flush(lv_display_t *display, const lv_area_t *area, uint8_t *pixels) {
    lcd.pushImage(area->x1, area->y1, lv_area_get_width(area), lv_area_get_height(area),
                  reinterpret_cast<const lgfx::rgb565_t *>(pixels));
    lv_display_flush_ready(display);
}

void readTouch(lv_indev_t *, lv_indev_data_t *data) {
    int32_t x = 0, y = 0;
    if (lcd.getTouch(&x, &y)) {
        data->point = {x, y};
        data->state = LV_INDEV_STATE_PRESSED;
    } else {
        data->state = LV_INDEV_STATE_RELEASED;
    }
}

void burst(float x, float y, int count) {
    for (int i = 0; i < count; ++i) {
        const float angle = random(360) * DEG_TO_RAD;
        const float speed = random(10, 51) * 0.1f;
        particles[nextParticle] = {x, y, cosf(angle) * speed, sinf(angle) * speed,
                                   static_cast<uint8_t>(random(80)), 56};
        nextParticle = (nextParticle + 1) % particleCount;
    }
}

void drawPixel(int x, int y, uint16_t color) {
    if (x >= 0 && x < fieldWidth && y >= 0 && y < fieldHeight) {
        field[y * fieldWidth + x] = color;
    }
}

uint16_t hsv(uint16_t hue, uint8_t saturation, uint8_t value) {
    return lv_color_to_u16(lv_color_hsv_to_rgb(hue % 360, saturation, value));
}

void animate(lv_timer_t *) {
    if (paused) return;
    static uint32_t frame = 0;
    if (frame++ % 64 == 0) {
        burst(random(50, fieldWidth - 50), random(30, fieldHeight - 30), 22);
    }

    const uint16_t base = paletteHues[palette];
    std::fill_n(field, fieldWidth * fieldHeight, uint16_t{0x0843});
    for (int y = 8; y < fieldHeight; y += 12) {
        for (int x = 8; x < fieldWidth; x += 12) {
            drawPixel(x, y, 0x2167);
        }
    }

    for (auto &p : particles) {
        if (p.life == 0) continue;
        p.x += p.vx;
        p.y += p.vy;
        p.vx *= 0.97f;
        p.vy = p.vy * 0.97f + 0.04f;
        --p.life;

        const int x = lroundf(p.x);
        const int y = lroundf(p.y);
        drawPixel(lroundf(p.x - 2 * p.vx), lroundf(p.y - 2 * p.vy),
                  hsv(base + p.hue, 90, p.life));
        const uint16_t core = hsv(base + p.hue, 75, p.life * 100 / 56);
        drawPixel(x, y, core);
        drawPixel(x + 1, y, core);
        drawPixel(x, y + 1, core);
    }
    lv_obj_invalidate(canvas);
}

void touchField(lv_event_t *event) {
    if (paused) return;
    lv_point_t point;
    lv_indev_get_point(lv_indev_active(), &point);
    const bool tap = lv_event_get_code(event) == LV_EVENT_PRESSED;
    static uint32_t lastBurst = 0;
    const uint32_t now = millis();
    if (!tap && now - lastBurst < 65) return;
    lastBurst = now;
    burst(point.x - fieldX, point.y - fieldY, tap ? 24 : 7);
}

lv_obj_t *label(lv_obj_t *parent, const char *text, uint32_t color) {
    lv_obj_t *object = lv_label_create(parent);
    lv_label_set_text(object, text);
    lv_obj_set_style_text_color(object, lv_color_hex(color), 0);
    return object;
}

lv_obj_t *button(lv_obj_t *parent, int x, int width, const char *text,
                 lv_event_cb_t callback) {
    lv_obj_t *object = lv_button_create(parent);
    lv_obj_set_pos(object, x, 193);
    lv_obj_set_size(object, width, 35);
    lv_obj_set_style_bg_color(object, lv_color_hex(0x202B47), 0);
    lv_obj_set_style_border_color(object, lv_color_hex(0x455777), 0);
    lv_obj_set_style_border_width(object, 1, 0);
    lv_obj_add_event_cb(object, callback, LV_EVENT_CLICKED, nullptr);
    lv_obj_t *caption = label(object, text, 0xF0F5FF);
    lv_obj_center(caption);
    return caption;
}

void makeInterface() {
    lv_obj_t *screen = lv_screen_active();
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x101626), 0);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *title = label(screen, "GNISTLAB", 0xDDF9FF);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_set_pos(title, 12, 8);
    lv_obj_set_pos(label(screen, "Trykk eller dra i feltet", 0xA9B8D2), 12, 34);

    canvas = lv_canvas_create(screen);
    lv_canvas_set_buffer(canvas, field, fieldWidth, fieldHeight, LV_COLOR_FORMAT_RGB565);
    lv_obj_set_pos(canvas, fieldX, fieldY);
    lv_obj_add_flag(canvas, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(canvas, touchField, LV_EVENT_PRESSED, nullptr);
    lv_obj_add_event_cb(canvas, touchField, LV_EVENT_PRESSING, nullptr);

    paletteLabel = button(screen, 12, 102, paletteNames[palette], [](lv_event_t *) {
        palette = (palette + 1) % 3;
        lv_label_set_text(paletteLabel, paletteNames[palette]);
    });
    button(screen, 122, 94, "Popp!", [](lv_event_t *) {
        burst(fieldWidth / 2, fieldHeight / 2, 42);
    });
    button(screen, 224, 84, "Pause", [](lv_event_t *event) {
        paused = !paused;
        auto *object = lv_event_get_current_target_obj(event);
        lv_label_set_text(lv_obj_get_child(object, 0), paused ? "Fortsett" : "Pause");
    });

    animate(nullptr);
    lv_timer_create(animate, 40, nullptr);
}
}

void setup() {
    Serial.begin(115200);
    lcd.init();
    lcd.setRotation(1);
    lcd.setBrightness(190);
    lv_init();
    lv_tick_set_cb([]() -> uint32_t { return millis(); });
    lv_display_t *display = lv_display_create(screenWidth, screenHeight);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, displayBuffer, nullptr, sizeof(displayBuffer),
                           LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, flush);
    lv_indev_t *touch = lv_indev_create();
    lv_indev_set_type(touch, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(touch, readTouch);
    makeInterface();
    Serial.printf("Gnistlab klar. LovyanGFX-kort %d, skjerm %dx%d\n",
                  static_cast<int>(lcd.getBoard()), static_cast<int>(lcd.width()),
                  static_cast<int>(lcd.height()));
}

void loop() {
    lv_timer_handler();
    delay(5);
}
