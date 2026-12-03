//-- Libraries included --
#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BMP280.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <WiFi.h>
#include <WebServer.h>
#include <MFRC522.h>

//-- Pin Definitions --
//--- Common Pins ---
#define MOSI_PIN 23
#define MISO_PIN 19
#define CLK_PIN 18

//--- LED Pins---
#define Green_LED 25
#define Red_LED 26

//--- Pushbutton Pin (Based on [*ref*], Lab 11 handout, Part III)---
#define Button_PIN 35 //pushbutton connected to GND

//--- Potentiometer Pin (Based on [*ref*], Lab 11 handout, Part III)---
#define Pot_PIN 34 //Potentiometer wiper 

//--- OLED Pins---
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

#define OLED_CS 15
#define OLED_DC 16
#define OLED_RST 17

//--- MFRC255 Pins --- Based on [*ref*], Lab 9 handout, base code
#define RFID_SDA 5
#define RFID_RST 14

MFRC522 rfid(RFID_SDA, RFID_RST); // instance of MFRC522

//--- BME280 Pins ---
#define BMP280_SDA 21
#define BMP280_CLK 22

//--- SD Card Reader Pins ---
#define SD_CS 2

//--- TouchPad Pin --- (Based on [*ref*], Lab 10 handout)
#define TOUCH_PIN 4

//-- Global Variables --
//--- Common ---
//--- LED --- Based on [*ref*], Lab 9 handout, base code
unsigned long indicatorStart = 0; 
unsigned long indicatorTime = 0; 
bool indicatorOn = false; 

String lastUID = ""; 
unsigned long lastScanTime = 0;

//--- Pushbutton ---
//--- Potentiometer ---
//--- OLED ---
bool occupied = false;

Adafruit_SSD1306 display(
    SCREEN_WIDTH,
    SCREEN_HEIGHT,
    &SPI,
    OLED_DC,
    OLED_RST,
    OLED_CS
);

//--- MFRC255 ---
String authorizedUIDs[] = {"53 56 29 56"}; // UID (white card) authorized 
int numAuthorized = 1; 

//--- BME280 --- Based on [*ref*], Lab 7 handout, base codeBased and StackOverflow
Adafruit_BMP280 bmp;
float temperature;
const int numReadings = 10;

int readings[numReadings];      // the readings from the analog input
int readIndex = 0;              // the index of the current reading
int total = 0;                  // the running total
int average = 0;                // the average


//--- SD Card Reader ---

//-- Functions --

// getsUID() turns the card's UID into text | Based on [*ref*], Lab 9 handout, base code
String getUID()
{
    String uid = "";
    for (byte i = 0; i < rfid.uid.size; i++)
    {
        if (rfid.uid.uidByte[i] < 0x10)
        {
            uid = uid + "0";
        }
        uid = uid + String(rfid.uid.uidByte[i], HEX);
        if (i < rfid.uid.size - 1)
        {
            uid = uid + " ";
        }
    }
    uid.toUpperCase();
    return uid;
}

// decides if the card is authorized or not | Based on [*ref*], Lab 9 handout, base code
bool isAuthorized(String uid) 
{ 
  for (int i = 0; i < numAuthorized; i++) 
  { 
    if (uid == authorizedUIDs[i]) 
    { 
      return true; 
    } 
  } 
  return false; 
} 

// event handlers for access granted and denied | Based on [*ref*], Lab 9 handout, base code
void startIndicatorTimer(unsigned long duration) 
{ 
  indicatorStart = millis(); 
  indicatorTime = duration; 
  indicatorOn = true; 
} 

void allIndicatorsOff() 
{ 
  digitalWrite(Green_LED, LOW); 
  digitalWrite(Red_LED, LOW); 
}  

void onAccessGranted() 
{ 
  Serial.println("OCCUPIED"); 
  allIndicatorsOff();
  occupied = true; 
  digitalWrite(Green_LED, HIGH); 
  startIndicatorTimer(2000); 
} 

void onAccessDenied() 
{ 
  Serial.println("ACCESS DENIED"); 
  allIndicatorsOff(); 
  digitalWrite(Red_LED, HIGH);  
  startIndicatorTimer(1000); 
} 

void onTimerExpired() 
{ 
  allIndicatorsOff(); 
  indicatorOn = false; 
  Serial.println("Ready"); 
} 

void onCardScanned(String uid) 
{ 
  if (uid == lastUID && millis() - lastScanTime < 2000) 
  { 
    Serial.println("Repeat ignored"); 
    return; 
  } 
  lastUID = uid; 
  lastScanTime = millis(); 

  Serial.print("Card UID: "); 
  Serial.println(uid); 

  if (isAuthorized(uid) == true) 
  { 
    onAccessGranted(); 
  } 
  else 
  { 
    onAccessDenied(); 
  } 
} 

//--- TouchPad --- (Based on [*ref*], Lab 10 handout)
// Your threshold from the calibration table: (not touched + touched) ÷ 2.
const int TOUCH_THRESHOLD = 790.5;

// A Callback is a variable that holds a function (no inputs, returns nothing).
typedef void (*Callback)();
Callback touchCallback;     // what a touch does

// Changed inside touch_ISR(), so they are volatile.
volatile bool touchFlag = false;        // raised by the ISR on a touch
volatile unsigned long lastTouch = 50;   // time of the last accepted touch

// onTouchDetected() – the callback for the touch sensor.
// loop() calls it every time touch_ISR() raises touchFlag.
void onTouchDetected(){
  Serial.println("Touch Detected");
  // touchAttachInterrupt(TOUCH_PIN, touch_ISR, TOUCH_THRESHOLD);

  esp_sleep_enable_touchpad_wakeup();

  esp_deep_sleep_start();
}

void IRAM_ATTR touch_ISR()
{
  if (millis() - lastTouch > 1000)
  {
    lastTouch = millis();   // remember when this touch happened
    touchFlag = true;       // raise the flag for loop()
  }
}

void setup(){

    Serial.begin(115200);

    //RFID code | Based on [*ref*], Lab 9 handout, base code
    SPI.begin(CLK_PIN, MISO_PIN, MOSI_PIN);
    rfid.PCD_Init();
    delay(10);
    rfid.PCD_DumpVersionToSerial();
    Serial.println("AVAILABLE");

    //LED code
    pinMode(Green_LED, OUTPUT); 
    pinMode(Red_LED, OUTPUT);

    //BMP280 code (initialization) | Based on [*ref*], Lab 7 handout, base code
    Wire.begin();
 
    if (bmp.begin(0x76))
    {
     Serial.println("BMP280 Found at 0x76");
    }
      else if (bmp.begin(0x77))
    {
      Serial.println("BMP280 Found at 0x77");
    }
    else
    {
      Serial.println("BMP280 Not Found");
    }

    // initialize all the readings to 0:
    for (int thisReading = 0; thisReading < numReadings; thisReading++) {
      readings[thisReading] = 0;
    }

    // OLED code (initialization) | Based on [*ref*], Lab 6 handout, base code
    display.begin(SSD1306_SWITCHCAPVCC);

    // Clear Display
    display.clearDisplay();

    // Set Text Size
    display.setTextSize(1);

    // Set Text Color
    display.setTextColor(SSD1306_WHITE);

    // Update Display
    display.display();

    // Under // Interrupts: attach touch_ISR() to the touch pin. It runs when the | (Based on [*ref*], Lab 10 handout)
    touchAttachInterrupt(TOUCH_PIN, touch_ISR, TOUCH_THRESHOLD);

    // Callbacks
    touchCallback = onTouchDetected; 
}

void loop(){

     // Clear the display
    display.clearDisplay();

    // Move the cursor to the top-left corner
    display.setCursor(0,0);

    // Display temperture and status
    if (occupied == false) {
      display.clearDisplay();
      display.print("Status:");
      display.println("Free");
      display.print("Avg Temp:");
      display.print(average);
    }
    else {
      display.clearDisplay();
      display.print("Status:");
      display.println("Occupied");
      display.print("Avg Temp:");
      display.print(average);
    }

    // Update the display
    display.display();


    //Card Dectection | Based on [*ref*], Lab 9 handout, base code
    if (rfid.PICC_IsNewCardPresent() == true && rfid.PICC_ReadCardSerial() == true) 
    { 
    String uid = getUID(); 
    onCardScanned(uid); 
    rfid.PICC_HaltA(); 
    rfid.PCD_StopCrypto1(); 
    } 

    // Indicator Timer | Based on [*ref*], Lab 9 handout, base code
    if (indicatorOn == true && millis() - indicatorStart >= indicatorTime) 
    { 
    onTimerExpired(); 
    }
    
    // calculate average | Based on [*ref*], StackOverflow
    // subtract the last reading:
    total = total - readings[readIndex];
    // read from the sensor:
    readings[readIndex] = bmp.readTemperature();
    // add the reading to the total:
    total = total + readings[readIndex];
    // advance to the next position in the array:
    readIndex = readIndex + 1;

    // if we're at the end of the array...
    if (readIndex >= numReadings) {
      // ...wrap around to the beginning:
      readIndex = 0;
    }

    // calculate the average:
    average = total / numReadings;

    static unsigned long lastUpdate = 0; //help of Claude
    if (millis() - lastUpdate >= 20000) {
      lastUpdate = millis();
      occupied = false; // Reset occupied status every second
      //read temp lab 6
      temperature = bmp.readTemperature();
    }


    
    Serial.print("Temperature: ");
    Serial.print(temperature);
    Serial.println(" C");
    
    // Touch sensor (interrupt)
    if (touchFlag == true)
    {
      touchFlag = false;     // lower the flag
      touchCallback();       // call the touch callback ("Call a Callback")
    }
}