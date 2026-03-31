#include "MTFTDisplay.h"

MTFTDisplay::MTFTDisplay(int8_t cs_pin, int8_t sck_pin, int8_t mosi_pin, 
                         int8_t miso_pin, int8_t int_pin, int8_t rst_pin)
    : _cs(cs_pin), _sck(sck_pin), _mosi(mosi_pin), _miso(miso_pin), 
      _int(int_pin), _rst(rst_pin)
{
    _spi = nullptr;
    _spiInitialized = false;
    _hwConnected = false;
    _debug = true;
    _spiFreq = 1000000;
    _width = 480;
    _height = 272;
    _cursorX = 0;
    _cursorY = 0;
    _font = MTFT_FONT_INTERNAL;
    _rotation = MTFT_ROTATION_0;
    _layer = MTFT_LAYER_DISPLAY;
    _transparent = MTFT_BG_TRANSPARENT;
    _textColor = MTFTColors::WHITE;
    _bgColor = MTFTColors::BLACK;
}

MTFTDisplay::~MTFTDisplay() {
    if (_spi && _spiInitialized) {
        _spi->end();
    }
}

void MTFTDisplay::hardwareReset() {
    if (_rst >= 0) {
        Serial.println("Performing hardware reset...");
        pinMode(_rst, OUTPUT);
        digitalWrite(_rst, LOW);
        delay(100);
        digitalWrite(_rst, HIGH);
        delay(200);
        Serial.println("✓ Hardware reset complete");
    } else {
        Serial.println("⚠ No reset pin defined, skipping hardware reset");
    }
}

bool MTFTDisplay::testSPI() {
    Serial.println("\n--- SPI Communication Test ---");
    
    beginTransaction();
    digitalWrite(_cs, LOW);
    delayMicroseconds(10);
    
    // Try to read busy status
    spiWrite(0x01);
    delayMicroseconds(50);
    uint8_t response = spiRead();
    
    digitalWrite(_cs, HIGH);
    endTransaction();
    
    Serial.printf("Sent: 0x01, Received: 0x%02X\n", response);
    
    // Check if we got a valid response (not 0xFF or 0x00)
    if (response != 0xFF && response != 0x00) {
        Serial.println("✓ SPI communication appears functional");
        return true;
    } else {
        Serial.println("✗ SPI communication may not be working");
        Serial.println("  Possible issues:");
        Serial.println("  - Display not connected");
        Serial.println("  - Wrong SPI pins");
        Serial.println("  - Display not powered");
        Serial.println("  - SPI mode mismatch");
        return false;
    }
}

bool MTFTDisplay::verifyConnection() {
    Serial.println("\n=== Hardware Verification ===");
    
    // Step 1: Check SPI pins are configured
    Serial.printf("CS Pin %d: %s\n", _cs, 
        digitalRead(_cs) == HIGH ? "HIGH (OK)" : "LOW (Check wiring)");
    
    // Step 2: Test SPI communication
    bool spiOk = testSPI();
    
    // Step 3: Try sending a simple command and wait for ACK
    Serial.println("\nTesting display response...");
    
    // Send backlight command as test
    uint8_t testCmd[] = {0x31, 0x04, 0x39, 0x00, 0x64, 0x0A, 0x00, 0x0D};
    
    beginTransaction();
    digitalWrite(_cs, LOW);
    delayMicroseconds(10);
    
    for(int i = 0; i < 8; i++) {
        spiWrite(testCmd[i]);
        delayMicroseconds(5);
    }
    
    digitalWrite(_cs, HIGH);
    endTransaction();
    
    // Wait and check for response
    delay(50);
    
    // Try to read ACK (display should send 0x06 if command received)
    bool ackReceived = waitForACK(200);
    
    if (ackReceived) {
        Serial.println("✓ Display responded with ACK");
        _hwConnected = true;
        return true;
    } else {
        Serial.println("✗ No ACK received from display");
        Serial.println("\n⚠ DISPLAY NOT DETECTED ⚠");
        Serial.println("Please check:");
        Serial.println("  1. Display is powered (5V connected)");
        Serial.println("  2. SPI wiring is correct");
        Serial.println("  3. CS, SCK, MOSI, MISO pins match your setup");
        Serial.println("  4. Display is M-series TFT compatible");
        _hwConnected = false;
        return false;
    }
}

bool MTFTDisplay::waitForACK(uint32_t timeout) {
    uint32_t start = millis();
    
    while (millis() - start < timeout) {
        beginTransaction();
        digitalWrite(_cs, LOW);
        delayMicroseconds(10);
        
        uint8_t response = spiRead();
        
        digitalWrite(_cs, HIGH);
        endTransaction();
        
        if (response == MTFT_ACK) {
            Serial.printf("  ACK received: 0x%02X\n", response);
            return true;
        } else if (response == MTFT_NAK) {
            Serial.printf("  NAK received: 0x%02X (command error)\n", response);
            return false;
        }
        
        delay(5);
    }
    
    Serial.println("  Timeout waiting for ACK");
    return false;
}

bool MTFTDisplay::begin(uint32_t spiFreq, uint16_t width, uint16_t height) {
    Serial.println("\n╔═══════════════════════════════════╗");
    Serial.println("║   M-Series TFT Initialization    ║");
    Serial.println("╚═══════════════════════════════════╝");
    
    printMemInfo();
    
    _spiFreq = spiFreq;
    _width = width;
    _height = height;
    
    Serial.printf("\n📐 Display Size: %dx%d\n", _width, _height);
    Serial.printf("⚡ SPI Frequency: %d Hz\n", _spiFreq);
    
    // Configure pins
    if (_cs < 0) {
        Serial.println("❌ ERROR: Invalid CS pin");
        return false;
    }
    
    pinMode(_cs, OUTPUT);
    digitalWrite(_cs, HIGH);
    Serial.printf("✓ CS Pin %d configured\n", _cs);
    
    if (_int >= 0) {
        pinMode(_int, INPUT);
        Serial.printf("✓ INT Pin %d configured\n", _int);
    }
    
    delay(10);
    
    // Initialize SPI
    Serial.println("\n🔌 Initializing SPI...");
    
    if (_sck >= 0 && _mosi >= 0 && _miso >= 0) {
        _spi = new SPIClass(HSPI);
        
        if (!_spi) {
            Serial.println("❌ Failed to allocate SPI object");
            return false;
        }
        
        _spi->begin(_sck, _miso, _mosi, -1);
        Serial.printf("✓ Custom SPI - SCK:%d MISO:%d MOSI:%d\n", _sck, _miso, _mosi);
    } else {
        _spi = &SPI;
        _spi->begin();
        Serial.println("✓ Default SPI pins");
    }
    
    _spiInitialized = true;
    
    // Hardware reset if pin available
    if (_rst >= 0) {
        hardwareReset();
    }
    
    delay(200);  // Wait for display to boot
    
    // Verify hardware connection
    if (!verifyConnection()) {
        Serial.println("\n╔═══════════════════════════════════╗");
        Serial.println("║  ⚠  INITIALIZATION FAILED  ⚠     ║");
        Serial.println("║  Display not detected!            ║");
        Serial.println("╚═══════════════════════════════════╝\n");
        return false;
    }
    
    printMemInfo();
    
    Serial.println("\n╔═══════════════════════════════════╗");
    Serial.println("║  ✓ INITIALIZATION SUCCESSFUL ✓   ║");
    Serial.println("╚═══════════════════════════════════╝\n");
    
    return true;
}

void MTFTDisplay::printMemInfo() {
    Serial.printf("💾 Free Heap: %d bytes\n", ESP.getFreeHeap());
}

// ============== SPI Communication ==============

void MTFTDisplay::beginTransaction() {
    if (_spi && _spiInitialized) {
        _spi->beginTransaction(SPISettings(_spiFreq, MSBFIRST, SPI_MODE0));
    }
}

void MTFTDisplay::endTransaction() {
    if (_spi && _spiInitialized) {
        _spi->endTransaction();
    }
}

void MTFTDisplay::spiWrite(uint8_t data) {
    if (_spi && _spiInitialized) {
        _spi->transfer(data);
    }
}

uint8_t MTFTDisplay::spiRead() {
    if (_spi && _spiInitialized) {
        return _spi->transfer(0x00);
    }
    return 0xFF;
}

void MTFTDisplay::debugPrintCommand(const char* name, const uint8_t* cmd, size_t len) {
    if (!_debug) return;
    
    Serial.printf("📤 %s [%d bytes]: ", name, len);
    for(size_t i = 0; i < len; i++) {
        Serial.printf("%02X ", cmd[i]);
    }
    Serial.println();
}

bool MTFTDisplay::sendCommand(const uint8_t* cmd, size_t len, bool waitACK) {
    if (!cmd || len == 0) {
        Serial.println("❌ Invalid command");
        return false;
    }
    
    if (!_spiInitialized) {
        Serial.println("❌ SPI not initialized");
        return false;
    }
    
    if (!_hwConnected) {
        Serial.println("⚠ Warning: Hardware not verified, sending anyway...");
    }
    
    beginTransaction();
    digitalWrite(_cs, LOW);
    delayMicroseconds(20);  // Longer CS setup time
    
    for (size_t i = 0; i < len; i++) {
        spiWrite(cmd[i]);
        delayMicroseconds(10);  // Inter-byte delay
    }
    
    delayMicroseconds(20);  // CS hold time
    digitalWrite(_cs, HIGH);
    endTransaction();
    
    if (waitACK) {
        return waitForACK(MTFT_ACK_TIMEOUT);
    }
    
    return true;
}

// ============== Display Control ==============

void MTFTDisplay::clearScreen() {
    Serial.println("🧹 Clearing screen...");
    clearRect(0, 0, _width - 1, _height - 1);
}

void MTFTDisplay::clearRect(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2) {
    // SPI Erase Mode: 0x31 | 0x04 | 0x36 | XSH | XSL | YSH | YSL | XEH | XEL | YEH | YEL | 0x0A | 0x00 | 0x0D
    uint8_t cmd[14];
    
    cmd[0] = 0x31;
    cmd[1] = 0x04;
    cmd[2] = MTFT_MODE_ERASE;   // 0x36
    cmd[3] = (x1 >> 8) & 0xFF;
    cmd[4] = x1 & 0xFF;
    cmd[5] = (y1 >> 8) & 0xFF;
    cmd[6] = y1 & 0xFF;
    cmd[7] = (x2 >> 8) & 0xFF;
    cmd[8] = x2 & 0xFF;
    cmd[9] = (y2 >> 8) & 0xFF;
    cmd[10] = y2 & 0xFF;
    cmd[11] = 0x0A;
    cmd[12] = 0x00;
    cmd[13] = 0x0D;
    
    debugPrintCommand("ERASE", cmd, 14);
    sendCommand(cmd, 14, true);
    delay(100);  // Erase takes time
}

void MTFTDisplay::setBacklight(uint16_t brightness) {
    // SPI Backlight: 0x31 | 0x04 | 0x39 | BH | BL | 0x0A | 0x00 | 0x0D
    uint8_t cmd[8];
    
    cmd[0] = 0x31;
    cmd[1] = 0x04;
    cmd[2] = MTFT_MODE_BACKLIGHT;  // 0x39
    cmd[3] = (brightness >> 8) & 0xFF;
    cmd[4] = brightness & 0xFF;
    cmd[5] = 0x0A;
    cmd[6] = 0x00;
    cmd[7] = 0x0D;
    
    debugPrintCommand("BACKLIGHT", cmd, 8);
    sendCommand(cmd, 8, true);
    delay(20);
}

void MTFTDisplay::setRotation(uint8_t rotation) {
    _rotation = (rotation == 0) ? MTFT_ROTATION_0 : MTFT_ROTATION_180;
    Serial.printf("🔄 Rotation: %d\n", _rotation);
}

void MTFTDisplay::sleep(bool enable) {
    uint8_t cmd[8];
    
    cmd[0] = 0x31;
    cmd[1] = 0x04;
    cmd[2] = MTFT_MODE_POWER;  // 0x38
    cmd[3] = 0x21;
    cmd[4] = enable ? 0x01 : 0x00;
    cmd[5] = 0x0A;
    cmd[6] = 0x00;
    cmd[7] = 0x0D;
    
    debugPrintCommand(enable ? "SLEEP ON" : "SLEEP OFF", cmd, 8);
    sendCommand(cmd, 8, true);
    delay(100);
}

// ============== Drawing Primitives ==============

void MTFTDisplay::drawPixel(uint16_t x, uint16_t y, MTFTColor color) {
    if (x >= _width || y >= _height) return;
    
    // SPI Pixel: 0x31 | 0x04 | 0x33 | RR | XH | XL | YH | YL | PR | PG | PB | 0x0A | 0x00 | 0x0D
    uint8_t cmd[14];
    
    cmd[0] = 0x31;
    cmd[1] = 0x04;
    cmd[2] = MTFT_MODE_PIXEL;  // 0x33
    cmd[3] = (_rotation << 4) | _layer;  // RR byte
    cmd[4] = (x >> 8) & 0xFF;
    cmd[5] = x & 0xFF;
    cmd[6] = (y >> 8) & 0xFF;
    cmd[7] = y & 0xFF;
    cmd[8] = color.r;
    cmd[9] = color.g;
    cmd[10] = color.b;
    cmd[11] = 0x0A;
    cmd[12] = 0x00;
    cmd[13] = 0x0D;
    
    sendCommand(cmd, 14, false);
    delayMicroseconds(500);
}

void MTFTDisplay::drawLine(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1,
                           MTFTColor color, uint8_t thickness) {
    // SPI Line: 0x31 | 0x04 | 0x34 | RR | XSH | XSL | YSH | YSL | XEH | XEL | YEH | YEL | LS | LR | LG | LB | 0x0A | 0x00 | 0x0D
    uint8_t cmd[19];
    
    cmd[0] = 0x31;
    cmd[1] = 0x04;
    cmd[2] = MTFT_MODE_LINE;  // 0x34
    cmd[3] = (_rotation << 4) | _layer;
    cmd[4] = (x0 >> 8) & 0xFF;
    cmd[5] = x0 & 0xFF;
    cmd[6] = (y0 >> 8) & 0xFF;
    cmd[7] = y0 & 0xFF;
    cmd[8] = (x1 >> 8) & 0xFF;
    cmd[9] = x1 & 0xFF;
    cmd[10] = (y1 >> 8) & 0xFF;
    cmd[11] = y1 & 0xFF;
    cmd[12] = thickness;
    cmd[13] = color.r;
    cmd[14] = color.g;
    cmd[15] = color.b;
    cmd[16] = 0x0A;
    cmd[17] = 0x00;
    cmd[18] = 0x0D;
    
    debugPrintCommand("LINE", cmd, 19);
    sendCommand(cmd, 19, true);
    delay(10);
}

void MTFTDisplay::drawRect(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1,
                           MTFTColor color, uint8_t thickness) {
    uint8_t cmd[19];
    
    cmd[0] = 0x31;
    cmd[1] = 0x04;
    cmd[2] = MTFT_MODE_RECT;  // 0x35
    cmd[3] = (_rotation << 4) | _layer;
    cmd[4] = (x0 >> 8) & 0xFF;
    cmd[5] = x0 & 0xFF;
    cmd[6] = (y0 >> 8) & 0xFF;
    cmd[7] = y0 & 0xFF;
    cmd[8] = (x1 >> 8) & 0xFF;
    cmd[9] = x1 & 0xFF;
    cmd[10] = (y1 >> 8) & 0xFF;
    cmd[11] = y1 & 0xFF;
    cmd[12] = thickness;
    cmd[13] = color.r;
    cmd[14] = color.g;
    cmd[15] = color.b;
    cmd[16] = 0x0A;
    cmd[17] = 0x00;
    cmd[18] = 0x0D;
    
    debugPrintCommand("RECT", cmd, 19);
    sendCommand(cmd, 19, true);
    delay(10);
}

void MTFTDisplay::fillRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, 
                           MTFTColor color) {
    if (x >= _width || y >= _height) return;
    if (x + w > _width) w = _width - x;
    if (y + h > _height) h = _height - y;
    
    Serial.printf("🎨 FillRect: (%d,%d) %dx%d\n", x, y, w, h);
    
    for (uint16_t i = 0; i < h; i++) {
        drawLine(x, y + i, x + w - 1, y + i, color, 1);
        
        if (i % 20 == 0) {
            delayMicroseconds(100);
        }
    }
}

// ============== Text Functions ==============

void MTFTDisplay::setTextColor(MTFTColor color) {
    _textColor = color;
    _transparent = MTFT_BG_TRANSPARENT;
}

void MTFTDisplay::setTextColor(MTFTColor color, MTFTColor bg) {
    _textColor = color;
    _bgColor = bg;
    _transparent = MTFT_BG_OPAQUE;
}

void MTFTDisplay::setFont(uint8_t font) {
    _font = font & 0x70;
}

void MTFTDisplay::setTextTransparent(bool transparent) {
    _transparent = transparent ? MTFT_BG_TRANSPARENT : MTFT_BG_OPAQUE;
}

void MTFTDisplay::setCursor(uint16_t x, uint16_t y) {
    _cursorX = x;
    _cursorY = y;
}

size_t MTFTDisplay::print(const char* text) {
    if (!text || text[0] == '\0') return 0;
    
    size_t textLen = strlen(text);
    if (textLen > MTFT_MAX_TEXT_LEN) {
        textLen = MTFT_MAX_TEXT_LEN;
    }
    
    // SPI Text: 0x31 | 0x04 | 0x31 | WR | TR | XH | XL | YH | YL | SR | SG | SB | BR | BG | BB | [TEXT] | 0x0A | 0x00 | 0x0D
    size_t cmdLen = 18 + textLen;
    uint8_t cmd[cmdLen];
    
    cmd[0] = 0x31;              // SPI start
    cmd[1] = 0x04;              // SB3
    cmd[2] = MTFT_MODE_TEXT;    // 0x31
    cmd[3] = _font | _layer;    // WR: font type | layer
    cmd[4] = _transparent | _rotation;  // TR: transparent | rotation
    cmd[5] = (_cursorX >> 8) & 0xFF;
    cmd[6] = _cursorX & 0xFF;
    cmd[7] = (_cursorY >> 8) & 0xFF;
    cmd[8] = _cursorY & 0xFF;
    cmd[9] = _textColor.r;      // SR
    cmd[10] = _textColor.g;     // SG
    cmd[11] = _textColor.b;     // SB
    cmd[12] = _bgColor.r;       // BR
    cmd[13] = _bgColor.g;       // BG
    cmd[14] = _bgColor.b;       // BB
    
    // Copy text
    memcpy(&cmd[15], text, textLen);
    
    cmd[15 + textLen] = 0x0A;
    cmd[16 + textLen] = 0x00;
    cmd[17 + textLen] = 0x0D;
    
    debugPrintCommand("TEXT", cmd, cmdLen);
    sendCommand(cmd, cmdLen, true);
    delay(30);
    
    return textLen;
}

size_t MTFTDisplay::println(const char* text) {
    return print(text);
}

// ============== Image Functions ==============

void MTFTDisplay::drawImage(uint16_t x, uint16_t y, uint16_t imageNum) {
    // SPI Graphic: 0x31 | 0x04 | 0x32 | RR | XH | XL | YH | YL | PH | PL | 0x0A | 0x00 | 0x0D
    uint8_t cmd[13];
    
    cmd[0] = 0x31;
    cmd[1] = 0x04;
    cmd[2] = MTFT_MODE_GRAPHIC;  // 0x32
    cmd[3] = (_rotation << 4) | _layer;
    cmd[4] = (x >> 8) & 0xFF;
    cmd[5] = x & 0xFF;
    cmd[6] = (y >> 8) & 0xFF;
    cmd[7] = y & 0xFF;
    cmd[8] = (imageNum >> 8) & 0xFF;
    cmd[9] = imageNum & 0xFF;
    cmd[10] = 0x0A;
    cmd[11] = 0x00;
    cmd[12] = 0x0D;
    
    debugPrintCommand("IMAGE", cmd, 13);
    sendCommand(cmd, 13, true);
    delay(50);
}

// ============== Layer Control ==============

void MTFTDisplay::setLayer(uint8_t layer) {
    _layer = layer & 0x03;
    Serial.printf("📑 Layer: %d\n", _layer);
}

// ============== Touch Functions ==============

bool MTFTDisplay::touchAvailable() {
    return (_int >= 0) ? (digitalRead(_int) == LOW) : false;
}

TouchPoint MTFTDisplay::getTouch() {
    TouchPoint tp;
    
    if (!touchAvailable()) return tp;
    
    beginTransaction();
    digitalWrite(_cs, LOW);
    delayMicroseconds(10);
    
    uint8_t stx = spiRead();
    if (stx == MTFT_TOUCH_STX) {
        uint8_t xh = spiRead();
        uint8_t xl = spiRead();
        uint8_t yh = spiRead();
        uint8_t yl = spiRead();
        
        tp.x = (xh << 8) | xl;
        tp.y = (yh << 8) | yl;
        tp.valid = true;
    }
    
    digitalWrite(_cs, HIGH);
    endTransaction();
    
    return tp;
}

void MTFTDisplay::calibrateTouch() {
    uint8_t cmd[8];
    
    cmd[0] = 0x31;
    cmd[1] = 0x04;
    cmd[2] = MTFT_MODE_TP_CALIB;  // 0x7E
    cmd[3] = 0x00;
    cmd[4] = 0x00;
    cmd[5] = 0x0A;
    cmd[6] = 0x00;
    cmd[7] = 0x0D;
    
    debugPrintCommand("TP_CALIB", cmd, 8);
    sendCommand(cmd, 8, true);
    delay(100);
}

// ============== PWM Control ==============

void MTFTDisplay::setPWM(uint16_t frequency, uint16_t dutyCycle) {
    uint8_t cmd[11];
    
    cmd[0] = 0x31;
    cmd[1] = 0x04;
    cmd[2] = MTFT_MODE_PWM;  // 0x37
    cmd[3] = 0x11;
    cmd[4] = (frequency >> 8) & 0xFF;
    cmd[5] = frequency & 0xFF;
    cmd[6] = (dutyCycle >> 8) & 0xFF;
    cmd[7] = dutyCycle & 0xFF;
    cmd[8] = 0x0A;
    cmd[9] = 0x00;
    cmd[10] = 0x0D;
    
    debugPrintCommand("PWM", cmd, 11);
    sendCommand(cmd, 11, true);
    delay(20);
}

// ============== Utility ==============

bool MTFTDisplay::isBusy() {
    beginTransaction();
    digitalWrite(_cs, LOW);
    delayMicroseconds(10);
    
    spiWrite(0x01);
    delayMicroseconds(50);
    uint8_t status = spiRead();
    
    digitalWrite(_cs, HIGH);
    endTransaction();
    
    return (status & 0x01) != 0;
}

void MTFTDisplay::waitNotBusy(uint32_t timeout) {
    uint32_t start = millis();
    int checks = 0;
    
    while (isBusy() && (millis() - start < timeout)) {
        delay(10);
        checks++;
    }
    
    if (checks > 0 && _debug) {
        Serial.printf("⏱ Waited %d checks for not busy\n", checks);
    }
}
