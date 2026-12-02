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
#define Fan_LED 32

//--- Pushbutton Pin (Based on [*ref*], Lab 11 handout, Part III)---
#define Button_PIN 35 //pushbutton connected to GND

//--- Potentiometer Pin (Based on [*ref*], Lab 11 handout, Part III)---
#define Pot_PIN 34 //Potentiometer wiper 

//--- OLED Pins---
#define OLED_CS 15
#define OLED_DC 16
#define OLED_RST 17

//--- MFRC255 Pins --- Based on [*ref*], Lab 9 handout, base code
#define RFID_SDA 5
#define RFID_RST 22

MFRC522 rfid(RFID_SDA, RFID_RST); // instance of MFRC522

//--- BME280 Pins ---
#define BMP280_SDA 21
#define BMP280_CLK 14

//--- SD Card Reader Pins ---
#define SD_CS 2

//-- Global Variables --
//--- Common ---
//--- LED ---
unsigned long indicatorStart = 0; 
unsigned long indicatorTime = 0; 
bool indicatorOn = false; 

String lastUID = ""; 
unsigned long lastScanTime = 0;

//--- Pushbutton ---
//--- Potentiometer ---
//--- OLED ---
//--- MFRC255 ---
String authorizedUIDs[] = {"53 56 29 56"}; // UID (white card) authorized 
int numAuthorized = 1; 

//--- SD Card Reader ---

//--- BMP280 --- Based on [], Lab 6 handout, Part 
Adafruit_BMP280 bmp;
float temperature;

//--- Fan Control --- 
#define FAN_PIN 0 //PWM channel
const int PWM_FREQ = 5000; //initializing the PWM frequency
const int PWM_RES = 8; //Sets the duty cycle from 0-255 (8 bits)

// Based on [], Lab 12 handout, Part VII

//-- Functions --
//--- RFID Fuctions ---
// getsUID() turns the card's UID into text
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

// decides if the card is authorized or not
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

// event handlers for access granted and denied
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

//--- Fan Control Functions ---
void fanControl(){
  temperature = bmp.readTemperature(); //Based on [], Lab 6 handout, Part 
  int potValue = analogRead(Pot_PIN); //Reads the value of the potentiometer (Based on [], Lab 12 handout, Part VII)
  int difference = temperature - potValue;
  

  Serial.print("Temperature: ");
  Serial.println(temperature);
  Serial.print("Thermostat: ");
  Serial.println(potValue);

  //Control the fan
  //Verifies if the temperature is above the potValue
  if (temperature > potValue){
    int duty = map(difference, 0, 10, 50, 255); //0 to 10 is the difference between the temperature values and the minimum for the PWM
    ledcWrite(Fan_LED, duty); //Changes the LED light based on the duty cycle (Based on [], Lab 12 handout, Part VII)
  }

  else{
    ledcWrite(Fan_LED, 0);
  }

  delay(100); //Waits 100 ms before the next reading
  
}

void setup(){

  Serial.begin(115200);

  //RFID code
  SPI.begin();
  rfid.PCD_Init();
  delay(10);
  rfid.PCD_DumpVersionToSerial();
  Serial.println("AVAILABLE");

  //LED code
  pinMode(Green_LED, OUTPUT); 
  pinMode(Red_LED, OUTPUT);

  ledcAttach(Fan_LED, PWM_FREQ, PWM_RES); //(Based on [], Lab 12 handout, Part VII)

}

void loop(){

  //Card Dectection
  if (rfid.PICC_IsNewCardPresent() == true && rfid.PICC_ReadCardSerial() == true) 
  { 
  String uid = getUID(); 
  onCardScanned(uid); 
  rfid.PICC_HaltA(); 
  rfid.PCD_StopCrypto1(); 
  } 

  // Indicator Timer
  if (indicatorOn == true && millis() - indicatorStart >= indicatorTime) 
  { 
    onTimerExpired(); 
  } 

  digitalWrite(Fan_LED, HIGH);

  //PWM Fan control
  fanControl(); //calls the fan control function
}