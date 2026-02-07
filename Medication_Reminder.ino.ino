#include <Wire.h>
#include <RTClib.h>
#include <LiquidCrystal.h>
#include <SoftwareSerial.h>

// RTC, LCD, and ESP8266 setup
RTC_DS1307 rtc;
LiquidCrystal lcd(11, 12, 5, 4, 6, 7);
SoftwareSerial ESP8266(2, 3); // RX, TX

// Pin setup
int ledPin = 8;
int buzzerPin = 13;
int buttonPin1 = 9;  // Set 8 AM only
int buttonPin2 = 10; // Set 8 AM & 8 PM
int buttonPin3 = A0; // Set 8 AM, 2 PM, & 8 PM
int buttonPin4 = A1; // Stop LED and buzzer

// Reminder states
bool reminderActive = false;

// Reminder times
int reminderHours[3];
int reminderMinutes[3] = {0, 0, 0};
int reminderCount = 0;

// ESP8266 Wi-Fi variables
unsigned char check_connection = 0;
unsigned char times_check = 0;

// Declare your functions
void triggerReminder();
void setReminder(int type);
void stopReminder();
void connectToWiFi();
void startHTTPServer();
void handleHTTPRequest();
void sendHTTPResponse(String message);

void setup() {
  Serial.begin(115200);
  ESP8266.begin(115200);

  lcd.begin(16, 2);
  lcd.clear();
  lcd.print("Medicine Reminder");
  delay(2000);
  lcd.clear();

  // RTC initialization
  if (!rtc.begin()) {
    lcd.print("RTC not found");
    while (1);
  }
  if (!rtc.isrunning()) {
    rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
  }

  // Pin initialization
  pinMode(ledPin, OUTPUT);
  pinMode(buzzerPin, OUTPUT);
  pinMode(buttonPin1, INPUT_PULLUP);
  pinMode(buttonPin2, INPUT_PULLUP);
  pinMode(buttonPin3, INPUT_PULLUP);
  pinMode(buttonPin4, INPUT_PULLUP);

  digitalWrite(ledPin, LOW);
  noTone(buzzerPin);

  lcd.print("Setup complete!");
  delay(2000);
  lcd.clear();
  Serial.println("Setup complete!");

  // Connect to Wi-Fi
  connectToWiFi();

  // Start HTTP server
  startHTTPServer();
}

void loop() {
  DateTime now = rtc.now();

  // Adjust time for Singapore (UTC+8)
  int adjustedHour = (now.hour() + 8) % 24;

  // If reminder is not active, display date and time
  if (!reminderActive) {
    lcd.setCursor(0, 0);
    lcd.print("Date: ");
    lcd.print(now.day());
    lcd.print("/");
    lcd.print(now.month());
    lcd.print("/");
    lcd.print(now.year());

    lcd.setCursor(0, 1);
    lcd.print("                "); // Clear the line
    lcd.setCursor(0, 1);
    lcd.print("Time: ");
    lcd.print(adjustedHour);
    lcd.print(":");
    lcd.print(now.minute());
    lcd.print(":");
    lcd.print(now.second());

    // Print date and time to Serial Monitor
    Serial.print("Date: ");
    Serial.print(now.day());
    Serial.print("/");
    Serial.print(now.month());
    Serial.print("/");
    Serial.print(now.year());
    Serial.print(" Time: ");
    Serial.print(adjustedHour);
    Serial.print(":");
    Serial.print(now.minute());
    Serial.print(":");
    Serial.println(now.second());
  }

  // Check for reminder triggers
  if (!reminderActive) {
    for (int i = 0; i < reminderCount; i++) {
      if (reminderHours[i] >= 0 && adjustedHour == reminderHours[i] && now.minute() == reminderMinutes[i]) {
        triggerReminder();
        break;
      }
    }
  }

  // Handle button actions
  if (digitalRead(buttonPin1) == LOW) setReminder(1);
  if (digitalRead(buttonPin2) == LOW) setReminder(2);
  if (digitalRead(buttonPin3) == LOW) setReminder(3);
  if (digitalRead(buttonPin4) == LOW && reminderActive) stopReminder();

  // Handle HTTP requests
  handleHTTPRequest();

  delay(800); // Debounce delay
}

void connectToWiFi() {
  Serial.println("Connecting to WiFi...");
  ESP8266.println("AT+RST");
  delay(2000);

  ESP8266.println("AT+CWMODE=3");
  delay(1000);

  ESP8266.println("AT+CWLAP");
  delay(1000);

  while (check_connection == 0) {
    ESP8266.print("AT+CWJAP=\"TP-Link_50E4\",\"61586772\"\r\n");
    ESP8266.setTimeout(5000);

    if (ESP8266.find("WIFI CONNECTED\r\n") == 1) {
      Serial.println("WiFi connected!");
      check_connection = 1;
      break;
    }

    times_check++;
    if (times_check > 3) {
      times_check = 0;
      Serial.println("Trying to reconnect...");
    }
  }
  // Print the IP address once connected
  ESP8266.println("AT+CIFSR"); // AT command to get IP address
  delay(1000);  // Allow time for the response
  Serial.println("WiFi connected. IP Address:");
}

void startHTTPServer() {
  ESP8266.println("AT+CIPMUX=1");  // Enable multiple connections
  delay(1000);

  ESP8266.println("AT+CIPSERVER=1,80");  // Start server on port 80
  delay(1000);

  Serial.println("HTTP Server started!");
}

void handleHTTPRequest() {
  if (ESP8266.available()) {
    String request = ESP8266.readStringUntil('\r');
    Serial.println("Received request: " + request);

    if (request.indexOf("GET /LED=ON") != -1) {
      digitalWrite(ledPin, HIGH);
      tone(buzzerPin, 1000);
      sendHTTPResponse("LED and Buzzer ON");
    } else if (request.indexOf("GET /LED=OFF") != -1) {
      digitalWrite(ledPin, LOW);
      noTone(buzzerPin);
      sendHTTPResponse("LED and Buzzer OFF");
    }
  }
}

void sendHTTPResponse(String message) {
  String response = "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n\r\n";
  response += "<html><body><h1>" + message + "</h1></body></html>";
  ESP8266.println("AT+CIPSEND=0," + String(response.length()));
  delay(1000);
  ESP8266.print(response);
  delay(1000);
  ESP8266.println("AT+CIPCLOSE=0");
}

void triggerReminder() {
  if (!reminderActive) {
    reminderActive = true;

    lcd.clear();
    lcd.print("Take your meds!");
    lcd.setCursor(0, 1);
    lcd.print("Stay Healthy :)");

    digitalWrite(ledPin, HIGH);
    tone(buzzerPin, 1000);

    Serial.println("Reminder triggered! Take your meds!");
  }
}

void setReminder(int type) {
  reminderCount = 0;

  lcd.clear();
  if (type == 1) {
    reminderHours[0] = 0;
    reminderMinutes[0] = 35;
    reminderCount = 1;
    lcd.print("Set: 0:35 AM");
  } else if (type == 2) {
    reminderHours[0] = 0;
    reminderMinutes[0] = 35;
    reminderHours[1] = 20;
    reminderMinutes[1] = 0;
    reminderCount = 2;
    lcd.print("Set: 0:35 AM & 8 PM");
  } else if (type == 3) {
    reminderHours[0] = 0;
    reminderMinutes[0] = 35;
    reminderHours[1] = 14;
    reminderMinutes[1] = 0;
    reminderHours[2] = 20;
    reminderMinutes[2] = 0;
    reminderCount = 3;
    lcd.print("Set: 0:35 AM, 2 PM");
    lcd.setCursor(0, 1);
    lcd.print("& 8 PM");
  }
  Serial.println("Reminders set.");
  delay(2000);
  lcd.clear();
}

void stopReminder() {
  reminderActive = false;
  digitalWrite(ledPin, LOW);
  noTone(buzzerPin);

  lcd.clear();
  lcd.print("Reminder stopped");
  Serial.println("Reminder stopped.");
  delay(2000);
  lcd.clear();

  for (int i = 0; i < reminderCount; i++) {
    reminderHours[i] = -1;
  }
}
