#ifndef MTFT_DISPLAY_H
#define MTFT_DISPLAY_H

#include <Arduino.h>
#include <SPI.h>

// Display modes
#define MTFT_MODE_TEXT      0x31
#define MTFT_MODE_GRAPHIC   0x32
#define MTFT_MODE_PIXEL     0x33
#define MTFT_MODE_LINE      0x34
#define MTFT_MODE_RECT      0x35
#define MTFT_MODE_ERASE     0x36
#define MTFT_MODE_ERASE_ICON 0x41
#define MTFT_MODE_PWM       0x37
#define MTFT_MODE_POWER     0x38
#define MTFT_MODE_BACKLIGHT 0x39
#define MTFT_MODE_TP_CALIB  0x7E

// Layer definitions
#define MTFT_LAYER_ICON     0x00
#define MTFT_LAYER_BG       0x01
#define MTFT_LAYER_ERASE    0x02
#define MTFT_LAYER_DISPLAY  0x03

// Rotation
#define MTFT_ROTATION_0     0x00
#define MTFT_ROTATION_180   0x01

// Font types
#define MTFT_FONT_INTERNAL  0x00
#define MTFT_FONT_EXT_1     0x10
#define MTFT_FONT_EXT_2     0x20
#define MTFT_FONT_EXT_3     0x30

// Background transparency
#define MTFT_BG_TRANSPARENT 0x00
#define MTFT_BG_OPAQUE      0x10

// ACK/NAK
#define MTFT_ACK            0x06
#define MTFT_NAK            0x15
#define MTFT_TOUCH_STX      0x41

#define MTFT_MAX_TEXT_LEN   100
#define MTFT_INIT_RETRIES   3
#define MTFT_ACK_TIMEOUT    100

struct MTFTColor {
    uint8_t r, g, b;
    
    MTFTColor(uint8_t red = 0, uint8_t green = 0, uint8_t blue = 0) 
        : r(red), g(green), b(blue) {}
    
    MTFTColor(uint16_t rgb565) {
        r = (rgb565 >> 8) & 0xF8;
        g = (rgb565 >> 3) & 0xFC;
        b = (rgb565 << 3) & 0xF8;
    }
};

struct TouchPoint {
    uint16_t x;
    uint16_t y;
    bool valid;
    TouchPoint() : x(0), y(0), valid(false) {}
};

class MTFTDisplay {
public:
    MTFTDisplay(int8_t cs_pin, int8_t sck_pin, int8_t mosi_pin, 
                int8_t miso_pin, int8_t int_pin = -1, int8_t rst_pin = -1);
    
    ~MTFTDisplay();
    
    bool begin(uint32_t spiFreq = 1000000, uint16_t width = 480, uint16_t height = 272);
    
    // Hardware verification
    bool verifyConnection();
    bool testSPI();
    void hardwareReset();
    
    // Display control
    void clearScreen();
    void clearRect(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2);
    void setRotation(uint8_t rotation);
    void setBacklight(uint16_t brightness);
    void sleep(bool enable);
    
    // Drawing primitives
    void drawPixel(uint16_t x, uint16_t y, MTFTColor color);
    void drawLine(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, 
                  MTFTColor color, uint8_t thickness = 1);
    void drawRect(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, 
                  MTFTColor color, uint8_t thickness = 1);
    void fillRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, MTFTColor color);
    
    // Text functions
    void setTextColor(MTFTColor color);
    void setTextColor(MTFTColor color, MTFTColor bg);
    void setFont(uint8_t font);
    void setTextTransparent(bool transparent);
    void setCursor(uint16_t x, uint16_t y);
    size_t print(const char* text);
    size_t println(const char* text);
    
    // Image functions
    void drawImage(uint16_t x, uint16_t y, uint16_t imageNum);
    
    // Layer control
    void setLayer(uint8_t layer);
    
    // Touch functions
    bool touchAvailable();
    TouchPoint getTouch();
    void calibrateTouch();
    
    // PWM control
    void setPWM(uint16_t frequency, uint16_t dutyCycle);
    
    // Utility
    bool isBusy();
    void waitNotBusy(uint32_t timeout = 5000);
    bool waitForACK(uint32_t timeout = 100);
    
    uint16_t width() const { return _width; }
    uint16_t height() const { return _height; }
    
    void printMemInfo();
    void setDebug(bool enable) { _debug = enable; }

private:
    SPIClass *_spi;
    int8_t _cs, _sck, _mosi, _miso, _int, _rst;
    uint32_t _spiFreq;
    bool _spiInitialized;
    bool _debug;
    bool _hwConnected;
    
    uint16_t _width, _height;
    uint16_t _cursorX, _cursorY;
    MTFTColor _textColor, _bgColor;
    uint8_t _font;
    uint8_t _rotation;
    uint8_t _layer;
    uint8_t _transparent;
    
    void beginTransaction();
    void endTransaction();
    void spiWrite(uint8_t data);
    uint8_t spiRead();
    bool sendCommand(const uint8_t* cmd, size_t len, bool waitACK = false);
    void debugPrintCommand(const char* name, const uint8_t* cmd, size_t len);
};

namespace MTFTColors {
    const MTFTColor BLACK(0, 0, 0);
    const MTFTColor WHITE(255, 255, 255);
    const MTFTColor RED(255, 0, 0);
    const MTFTColor GREEN(0, 255, 0);
    const MTFTColor BLUE(0, 0, 255);
    const MTFTColor CYAN(0, 255, 255);
    const MTFTColor MAGENTA(255, 0, 255);
    const MTFTColor YELLOW(255, 255, 0);
    const MTFTColor ORANGE(255, 165, 0);
    const MTFTColor GRAY(128, 128, 128);
    const MTFTColor DARKGRAY(64, 64, 64);
}

#endif
