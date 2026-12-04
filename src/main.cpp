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

 
#include <ctime>

//-- Pin Definitions -- 

//--- Common Pins --- 

#define MOSI_PIN 23 

#define MISO_PIN 19 

#define CLK_PIN 18 

 

//--- LED Pins--- 

#define Green_LED 25 

#define Red_LED 26 

#define Fan_LED 32 

 

//--- Pushbutton Pin (Based on [1], Lab 12 handout, Part III)--- 

#define Button_PIN 35 //pushbutton connected to GND 

 

//--- Potentiometer Pin (Based on [1], Lab 12 handout, Part III)--- 

#define Pot_PIN 34 //Potentiometer wiper  

 

//--- OLED Pins--- 

#define SCREEN_WIDTH 128 

#define SCREEN_HEIGHT 64 

 

#define OLED_CS 15 

#define OLED_DC 16 

#define OLED_RST 17 

 

//--- MFRC255 Pins --- Based on [1], Lab 9 handout, base code 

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

//--- LED --- Based on [2], Lab 9 handout, base code 

unsigned long indicatorStart = 0;  

unsigned long indicatorTime = 0;  

bool indicatorOn = false;  

 

String lastUID = "";  

unsigned long lastScanTime = 0; 

 

//--- Pushbutton --- 

//---- Interrupt ---- 

// All variables based on [5], Lab 10 handout, Part IV 

volatile bool buttonFlag = false; //When button pressed, the flag is raised 

volatile unsigned long lastInterrupt = 0; //last accepted press 

int pressCountButton = 0; //Counts the number of times the button has been pressed 

 

//--- Bytes --- 

byte statusByte = 0b00000000; //set the status byte to 0 

byte previousStatusByte = 0b00000000; //set the previous status byte to 0 

 

//--- Potentiometer --- 

//--- Fan PWM --- Based on [1], Lab 12 handout, Part VII 

#define FanChannel 0 

const int FanFreq = 5000; 

const int FanResolution = 8; 

 

 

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

//--- BME280 --- Based on [*ref*], Lab 7 handout, base code
Adafruit_BMP280 bmp;
float temperature;
const int numReadings = 10;

int readings[numReadings];      // the readings from the analog input
int readIndex = 0;              // the index of the current reading
int total = 0;                  // the running total
int average = 0;                // the average
//--- SD Card Reader --- Based on [*ref*], Lab 5 handout, base code
const int chipSelect = 2;
File dataFile;  

//--- Web Page --- 

//---- WiFi Information ---- 

const char* ssid = "Library_Wifi"; // WiFi SSID based on [*ref*], Lab 7 handout, Part 

const char* password = "Password123"; // WiFi password based on [*ref*], Lab 7 handout, Part 

 

//---- Web Server Variable ---- 

WebServer server(80); // Create a web server object that listens for HTTP request on port 80 

 

//---- Web Page HTML Code ---- 

const char webpage [] PROGMEM = R"rawliteral( 

    <!DOCTYPE html> 

    <!-- This document will be merged with the main.cpp file --> 

 

    <header> 

        <title> Library Web Interface </title> 

    </header> 

 

    <body style="background-color: rgb(207, 238, 240);"> 

        <center> 

            <h1 style="color: rgb(19, 4, 65); font-family:Verdana, Geneva, Tahoma, sans-serif;"> Staff Data Page </h1> 

        </center> 

        <p class="value" style="align: center; font-size: 20px"> 

          Room status:  
          ROOM_STATUS 

        </p> 

        <p class="value" style="align: center; font-size: 20px"> 

          Room temperature: 
          ROOM_TEMP 
        </p> 

        <p class="value" style="align: center; font-size: 20px"> 

          Fan level:
          FAN_LEVEL 

        </p> 

        <p class="value" style="align: center; font-size: 20px"> 

            Status Byte: 
            STATUS_BYTE 

        </p> 

    </body> 

)rawliteral"; 

 

//-- Functions -- 
// Save the UID to SD card
void saveToSD(String uid) {
  File file = SD.open("/attendence.csv", FILE_APPEND);

  // Get the timestamp for date and time
  time_t timestamp;
  time(&timestamp);

  if (file) {
      file.print(uid);
      file.print(", ");
      file.println(ctime(&timestamp));
      file.close();

      Serial.println("UID saved successfully!");
  }
  else {
    Serial.println("Error opening CSV file");
  }
}

 

//--- Help Button --- 

//---- ISR ---- (Based on [5], Lab 10 handout, Part IV) 

void IRAM_ATTR button_ISR(){ 

    if (millis() - lastInterrupt > 200){ 

        lastInterrupt = millis(); //Remembers the last time the button was pressed 

        buttonFlag = true; //raises the flag for loop() 

    } 

} 

 

 

//--- RFID Functions --- 

// getsUID() turns the card's UID into text | Based on [2], Lab 9 handout, base code 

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

 

// decides if the card is authorized or not | Based on [2], Lab 9 handout, base code 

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

 

// event handlers for access granted and denied | Based on [2], Lab 9 handout, base code 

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
const int TOUCH_THRESHOLD = 30;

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

 

//--- Web Page Functions --- 

void handleRoot(){ 

    String page = webpage; 

    //With the help of CLaude. Changes the string for the room status
    if(occupied == true) {
      page.replace("ROOM_STATUS", "Occupied");
    }
    else {
      page.replace("ROOM_STATUS", "Free");
    }

    page.replace("ROOM_TEMP", String(temperature)); 

    page.replace("FAN_LEVEL", String(ledcRead(Fan_LED))); 

    page.replace("STATUS_BYTE", String(statusByte)); 

    server.send(200, "text/html", page); 

} 

 

//--- Fan Control Functions --- 

void fanControl(){ 

  temperature = bmp.readTemperature(); //Based on [4], Lab 6 handout, Part  

  int potValue = analogRead(Pot_PIN); //Reads the value of the potentiometer (Based on [5], Lab 12 handout, Part VII) 

  int difference = temperature - potValue; //Based on Abdallah 

   

 

  Serial.print("Temperature: "); 

  Serial.println(temperature); 

  Serial.print("Thermostat: "); 

  Serial.println(potValue); 

 

  //Control the fan 

  //Verifies if the temperature is above the potValue 

  if (potValue < temperature) { 

    int duty = map((long)difference, 0, 10, 0, 255); //0 to 10 is the difference between the temperature values and the minimum for the PWM 

    ledcWrite(Fan_LED, duty); //Changes the LED light based on the duty cycle (Based on [1], Lab 12 handout, Part VII) 

  } 

 

  else{ 

    ledcWrite(Fan_LED, 0); 

  } 

 

  delay(100); //Waits 100 ms before the next reading 

   

} 

 

void setup(){ 

 

  Serial.begin(115200); 

 

    //RFID code | Based on [2], Lab 9 handout, base code 

    SPI.begin(); 

    rfid.PCD_Init(); 

    // delay(10); 

    rfid.PCD_DumpVersionToSerial(); 

    Serial.println("AVAILABLE"); 

 

    //LED code 

    pinMode(Green_LED, OUTPUT);  

    pinMode(Red_LED, OUTPUT); 

    // Fan Control code (initialization) | Based on [1], Lab 12 handout, Part VII 

    ledcAttach(Fan_LED, 5000, 8); //Sets the PWM 

     

    //Potentiometer code (initialization) | Based on [1], Lab 12 handout, Part III 

    analogSetAttenuation(ADC_11db); //Sets the attenuation to 11 dB (0-3.3V) 

    analogReadResolution(12); //ADC resolution of 12 bits (0-4095) 

     

    //BMP280 code (initialization) | Based on [3], Lab 7 handout, base code 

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

 

    // Based on [*ref*], Lab 7 handout, Part 6 

    // Wi-Fi code 

    WiFi.softAP(ssid,password); 

    Serial.print("IP Address: "); 

     

    Serial.println( WiFi.softAPIP()); 

 

    // Based on [], Lab 7 handout, Part 12 

    // Routes 

    server.on( "/", handleRoot ); 

 

    // Based on [*ref*], Lab 7 handout, Part 7 

    // Server start 

    server.begin(); 

    Serial.println("Web Server Started"); 

 

 

    // OLED code (initialization) | Based on [4], Lab 6 handout, base code 

    display.begin(SSD1306_SWITCHCAPVCC); 

 

    // Clear Display 

    display.clearDisplay(); 

 

    // Set Text Size 

    display.setTextSize(1); 

 

    // Set Text Color 

    display.setTextColor(SSD1306_WHITE); 

 

    // Update Display
    display.display();

    //Interrupt code
    // Based on [5], Lab 10 handout, Part IV
    attachInterrupt(digitalPinToInterrupt(Button_PIN), button_ISR, FALLING); //Attach the interrupt to the button pin
    // Under // Interrupts: attach touch_ISR() to the touch pin. It runs when the | (Based on [*ref*], Lab 10 handout)
    touchAttachInterrupt(TOUCH_PIN, touch_ISR, TOUCH_THRESHOLD);

    // Callbacks
    touchCallback = onTouchDetected; 

    //SD Card code
    Serial.println("Initializing SD Card...");

    if( SD.begin(chipSelect) ) { 
      Serial.println("SD Card Found"); 
      } 
      else { 
      Serial.println("SD Card Not Found"); 
      }

    // Create CSV file and write header
    File file = SD.open("/attendence.csv", FILE_WRITE);
    if (file) {
        file.println("UIDs, Timestamp");
        file.close();

        Serial.println("CSV Header Written");
    }
    else {
      Serial.println("Failed to Create File");
    }
}

void loop(){ 

 

    // Based on [*ref*], Lab 7 handout, Part 13 

    server.handleClient(); 

 

    //Card Dectection | Based on [2], Lab 9 handout, base code 

    if (rfid.PICC_IsNewCardPresent() == true && rfid.PICC_ReadCardSerial() == true)  

    {  

    String uid = getUID(); 
    Serial.println("Scanned UID: " + uid);
    saveToSD(uid);

    onCardScanned(uid);  

    rfid.PICC_HaltA();  

    rfid.PCD_StopCrypto1();  

    }  

 

    // Indicator Timer | Based on [2], Lab 9 handout, base code 

    if (indicatorOn == true && millis() - indicatorStart >= indicatorTime)  

    {  

    onTimerExpired();  

    } 

     

    //read temp lab 6 

    temperature = bmp.readTemperature(); 

     

    Serial.print("Temperature: "); 

    Serial.print(temperature); 

    Serial.println(" C"); 

     

    // delay(1000); 

 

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

 

    // Wait one second 

    // delay(1000); 

     

    fanControl(); 

 

    //Interupt (Based on [5], Lab 10 handout, Part IV)
    if (buttonFlag == true)  {
      buttonFlag = false; //Puts down the flag
      statusByte |= 0b00000100; // Set bit 2 to 1
    }
    
    // Byte manipulation
    //Checks if the room is occupied and updates the status byte accordingly
    if (occupied == true) {
        statusByte |= 0b00000001; // Set bit 1 to 1
    } else {
        statusByte &= ~0b00000001; // Set bit 1 to 0
    }
    // Reads the value of the potentiometer and compares it to the temperature and changes the byte accordingly
    int potValue = analogRead(Pot_PIN); //Reads the value of the potentiometer (Based on [5], Lab 12 handout, Part VII)
    if (temperature > potValue) {
        statusByte |= 0b00000010; // Set bit 0 to 1
    } else {
        statusByte &= ~0b00000010; // Set bit 0 to 0
    }
    
    // Checks if the button has been pressed and updates the status byte accordingly
    if ((statusByte & 0b00000010) && !(previousStatusByte & 0b00000100)) { 
        Serial.println("Fan ON");
      Serial.println("Help Requested");
    }

    if (statusByte != previousStatusByte) {
        Serial.print("Status Byte Changed: ");
        Serial.println(statusByte, BIN);
        previousStatusByte = statusByte; //Based on [7], Lab 2 handout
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
    if (millis() - lastUpdate >= 8000) {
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