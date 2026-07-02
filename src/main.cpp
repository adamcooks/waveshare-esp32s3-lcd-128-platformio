// ============================================================
// main.cpp
// Display bring-up test for Waveshare ESP32-S3-LCD-1.28 (non-touch)
// Using Waveshare's OWN driver stack (DEV_Config + LCD_1in28 +
// GUI_Paint), NOT LovyanGFX.
//
// Why the switch: LovyanGFX's built-in GC9A01 driver toggles CS
// per-transaction and sends a generic init sequence. This panel
// needs CS held low permanently (see LCD_1IN28_Reset) and a
// custom Waveshare init sequence. That mismatch is the most
// likely reason the LovyanGFX port showed backlight-only /
// black screen. Confirmed by reading Waveshare's driver source.
//
// Note on fills: full-screen color fills use LCD_1IN28_Clear()
// (the driver's own routine) rather than GUI_Paint's Paint_Clear(),
// because Paint_Clear() has an address-overrun bug at 16-bit
// color depth (Scale=65). Circle/text still use GUI_Paint, which
// draws per-pixel via the correct Scale=65 path.
//
// Test sequence, repeating in loop():
//   1. Full-screen fills cycling red -> green -> blue
//   2. White circle outline matching the round bezel + inner ring
//   3. Centered text
// ============================================================

#include "DEV_Config.h"
#include "LCD_1in28.h"
#include "GUI_Paint.h"

// ---- Framebuffer ----
// LCD_1IN28_Clear() and LCD_1IN28_Display() operate on a global
// named BlackImage (declared 'extern' inside the driver). We must
// define it here. GUI_Paint draws into this same buffer once we
// point it there with Paint_NewImage(). Size = 240*240*2 (RGB565).
UWORD *BlackImage = NULL;

// ---- setup(): runs once at boot ----
void setup() {
    // DEV_Module_Init() calls Serial.begin(115200) internally,
    // sets up SPI (VSPI/FSPI on GPIO10/11, CS9, DC8) and I2C,
    // and turns the backlight on to 100%.
    if (DEV_Module_Init() != 0) {
        Serial.println("DEV_Module_Init failed");
    }
    Serial.println("Booting Waveshare-driver display test...");

    // Allocate the framebuffer: 240x240 pixels, 2 bytes each.
    UDOUBLE imgBytes = LCD_1IN28_HEIGHT * LCD_1IN28_WIDTH * 2;
    BlackImage = (UWORD *)malloc(imgBytes);
    if (BlackImage == NULL) {
        Serial.println("Framebuffer malloc FAILED");
        while (1) { delay(1000); }   // stop here; nothing will draw
    }
    Serial.println("Framebuffer allocated.");

    // Initialize the panel. VERTICAL matches Waveshare's demo default.
    LCD_1IN28_Init(VERTICAL);
    LCD_1IN28_Clear(BLACK);
    DEV_SET_Backlight(100);   // 0-100 duty
    Serial.println("LCD_1IN28_Init complete.");

    // Bind GUI_Paint to our framebuffer. Rotate 0, white background
    // (overwritten each frame anyway). Scale 65 = 16-bit RGB565.
    Paint_NewImage((UBYTE *)BlackImage, LCD_1IN28_WIDTH, LCD_1IN28_HEIGHT, 0, WHITE);
    Paint_SetScale(65);
    Serial.println("Paint bound to framebuffer.");
}

// ---- helper: full-screen fill using the driver's own routine ----
// LCD_1IN28_Clear() fills BlackImage AND pushes it to the panel,
// so no separate Display call is needed here.
void fillAndShow(UWORD color, const char *name) {
    Serial.print("Color fill: ");
    Serial.println(name);
    LCD_1IN28_Clear(color);
    delay(800);
}

// ---- helper: circle outline matching bezel ----
void circleOutlineTest() {
    Serial.println("Circle outline test");
    LCD_1IN28_Clear(BLACK);   // wipe panel + buffer cleanly

    // 240x240 panel, center (120,120).
    // Outer ring radius 119 draws right to the edge, so you can see
    // where the round glass crops content. Inner ring at 100 marks
    // a ~20px "safe" margin for UI layout / enclosure planning.
    Paint_DrawCircle(120, 120, 119, WHITE, DOT_PIXEL_1X1, DRAW_FILL_EMPTY);
    Paint_DrawCircle(120, 120, 100, GRAY,  DOT_PIXEL_1X1, DRAW_FILL_EMPTY);

    LCD_1IN28_Display(BlackImage);   // push the drawn buffer
    delay(2000);
}

// ---- helper: centered text ----
void centeredTextTest() {
    Serial.println("Centered text test");
    LCD_1IN28_Clear(BLACK);

    // Font24 is ~17px wide per char. "DISPLAY OK" = 10 chars ~= 170px.
    // Start X to roughly center: (240-170)/2 = 35.
    // Vertically center a 24px-tall line: (240-24)/2 = 108.
    Paint_DrawString_EN(35, 108, "DISPLAY OK", &Font24, BLACK, WHITE);

    LCD_1IN28_Display(BlackImage);
    delay(2000);
}

// ---- loop(): runs repeatedly ----
void loop() {
    fillAndShow(RED,   "RED");
    fillAndShow(GREEN, "GREEN");
    fillAndShow(BLUE,  "BLUE");
    circleOutlineTest();
    centeredTextTest();
}