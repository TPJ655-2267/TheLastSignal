
#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <DFRobotDFPlayerMini.h>
#include <HardwareSerial.h>

// ======================================
// LCD PINS
// ======================================

#define TFT_SCK   18
#define TFT_MOSI  21
#define TFT_MISO  19
#define TFT_CS     5
#define TFT_DC     4
#define TFT_RST   -1

// ======================================
// DFPLAYER MINI PINS
// ======================================

#define DF_RX 35
#define DF_TX 23

Adafruit_ILI9341 tft(&SPI, TFT_DC, TFT_CS, TFT_RST);

HardwareSerial dfSerial(2);
DFRobotDFPlayerMini player;

bool speakerReady = false;

// ======================================
// LCD FUNCTION
// ======================================

void showStatus(String message, uint16_t color) {

  tft.fillScreen(ILI9341_BLACK);

  tft.drawRect(5, 5, 310, 230, ILI9341_CYAN);

  tft.setTextSize(3);
  tft.setTextColor(ILI9341_CYAN);

  tft.setCursor(85, 35);
  tft.println("THE LAST");

  tft.setCursor(105, 70);
  tft.println("SIGNAL");

  tft.drawFastHLine(20, 110, 280, ILI9341_CYAN);

  tft.setTextSize(2);
  tft.setTextColor(ILI9341_GREEN);

  tft.setCursor(20, 135);
  tft.println("LCD: WORKING");

  tft.setTextColor(color);
  tft.setCursor(20, 175);
  tft.println(message);
}

// ======================================
// SETUP
// ======================================

void setup() {

  Serial.begin(115200);

  // Initialize LCD
  SPI.begin(TFT_SCK, TFT_MISO, TFT_MOSI, TFT_CS);

  tft.begin();
  tft.setRotation(1);

  // LCD color test
  tft.fillScreen(ILI9341_RED);
  delay(500);

  tft.fillScreen(ILI9341_GREEN);
  delay(500);

  tft.fillScreen(ILI9341_BLUE);
  delay(500);

  showStatus("Testing Speaker...", ILI9341_YELLOW);

  Serial.println("LCD initialization complete");

  // Initialize DFPlayer Mini
  dfSerial.begin(9600, SERIAL_8N1, DF_RX, DF_TX);

  delay(1500);

  if (!player.begin(dfSerial, true, true)) {

    Serial.println("DFPlayer connection FAILED");

    showStatus("SPEAKER: FAILED", ILI9341_RED);

  } else {

    speakerReady = true;

    Serial.println("DFPlayer connected!");

    player.volume(15);
    player.EQ(DFPLAYER_EQ_NORMAL);

    showStatus("DFPLAYER: READY", ILI9341_GREEN);

    delay(1000);

    // Play /mp3/0001.mp3
    player.playMp3Folder(1);

    Serial.println("Playing audio file 0001.mp3");

    showStatus("SPEAKER: PLAYING", ILI9341_GREEN);
  }

  Serial.println("1 = Play audio");
  Serial.println("S = Stop audio");
  Serial.println("+ = Volume up");
  Serial.println("- = Volume down");
}

// ======================================
// LOOP
// ======================================

void loop() {

  if (Serial.available() && speakerReady) {

    char command = Serial.read();

    switch (command) {

      case '1':
        player.playMp3Folder(1);
        showStatus("SPEAKER: PLAYING", ILI9341_GREEN);
        Serial.println("Playing audio");
        break;

      case 's':
      case 'S':
        player.stop();
        showStatus("SPEAKER: STOPPED", ILI9341_YELLOW);
        Serial.println("Audio stopped");
        break;

      case '+':
        player.volumeUp();
        Serial.println("Volume increased");
        break;

      case '-':
        player.volumeDown();
        Serial.println("Volume decreased");
        break;
    }
  }

  if (speakerReady && player.available()) {

    uint8_t type = player.readType();
    int value = player.read();

    if (type == DFPlayerPlayFinished) {

      showStatus("AUDIO COMPLETED", ILI9341_GREEN);

      Serial.print("Track completed: ");
      Serial.println(value);
    }

    if (type == DFPlayerError) {

      Serial.print("DFPlayer error: ");
      Serial.println(value);

      showStatus("AUDIO ERROR", ILI9341_RED);
    }
  }

  delay(10);
}
