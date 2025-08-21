// ESP32 Car Game Controller with WiFi
// Connect 2 push buttons for left/right movement
// Connect 2 LEDs to indicate movement direction
// WiFi web server for wireless control

#include <WiFi.h>
#include <WebServer.h>
#include <WebSocketsServer.h>

// WiFi credentials - CHANGE THESE TO YOUR NETWORK
const char* ssid = "Your SSID";
const char* password = "Your password";

// Pin definitions for ESP32
const int leftButtonPin = 18;    // Left movement button (GPIO18)
const int rightButtonPin = 19;   // Right movement button (GPIO19)
const int leftLEDPin = 2;        // Left movement indicator LED (GPIO2 - built-in LED)
const int rightLEDPin = 4;       // Right movement indicator LED (GPIO4)

// Button state variables
bool leftButtonState = false;
bool rightButtonState = false;
bool lastLeftButtonState = false;
bool lastRightButtonState = false;

// Debouncing variables
unsigned long lastLeftDebounceTime = 0;
unsigned long lastRightDebounceTime = 0;
unsigned long debounceDelay = 50;  // 50ms debounce delay

// LED control variables
unsigned long leftLEDOnTime = 0;
unsigned long rightLEDOnTime = 0;
const unsigned long ledDuration = 200;  // LED stays on for 200ms

// Web server and WebSocket
WebServer server(80);
WebSocketsServer webSocket = WebSocketsServer(81);

// Function declarations
void handleLeftPress();
void handleRightPress();
void webSocketEvent(uint8_t num, WStype_t type, uint8_t * payload, size_t length);
void testLEDs();

// HTML page content
String getHTMLPage() {
  String html = "<!DOCTYPE html><html><head><title>ESP32 Car Controller</title>";
  html += "<meta name='viewport' content='width=device-width, initial-scale=1'>";
  html += "<style>";
  html += "body { font-family: Arial; text-align: center; margin: 50px; background: #f0f0f0; }";
  html += ".button { background: #4CAF50; color: white; border: none; padding: 20px 40px; ";
  html += "font-size: 18px; margin: 10px; border-radius: 10px; cursor: pointer; }";
  html += ".button:active { background: #45a049; }";
  html += ".status { margin: 20px; padding: 20px; background: white; border-radius: 10px; box-shadow: 0 2px 5px #ccc; }";
  html += ".ip { color: #666; font-size: 14px; }";
  html += ".instructions { background: #e8f4fd; padding: 15px; margin: 20px 0; border-radius: 10px; }";
  html += "</style></head><body>";
  html += "<h1>ESP32 Car Controller</h1>";
  html += "<div class='status'>";
  html += "<p><strong>ESP32 IP:</strong> <span class='ip'>" + WiFi.localIP().toString() + "</span></p>";
  html += "<p><strong>Status:</strong> <span id='status'>Connecting...</span></p>";
  html += "<p>Use the buttons below or connect your browser game!</p>";
  html += "</div>";
  html += "<div>";
  html += "<button class='button' onmousedown='sendLeft()' onmouseup='sendStop()'>LEFT</button>";
  html += "<button class='button' onmousedown='sendRight()' onmouseup='sendStop()'>RIGHT</button>";
  html += "</div>";
  html += "<div class='instructions'>";
  html += "<p><strong>Instructions:</strong></p>";
  html += "<p>1. Keep this page open</p>";
  html += "<p>2. Open your car game in another tab</p>";
  html += "<p>3. In the game WiFi panel, enter IP: <strong>" + WiFi.localIP().toString() + "</strong></p>";
  html += "<p>4. Click Connect WiFi in the game</p>";
  html += "<p>5. Use buttons here OR hardware buttons OR keyboard in game!</p>";
  html += "</div>";
  html += "<script>";
  html += "let ws; const statusEl = document.getElementById('status');";
  html += "function connect() {";
  html += "ws = new WebSocket('ws://' + location.hostname + ':81');";
  html += "ws.onopen = function() { statusEl.textContent = 'Connected'; statusEl.style.color = 'green'; };";
  html += "ws.onclose = function() { statusEl.textContent = 'Disconnected'; statusEl.style.color = 'red'; setTimeout(connect, 3000); };";
  html += "ws.onerror = function() { statusEl.textContent = 'Error'; statusEl.style.color = 'red'; };";
  html += "}";
  html += "function sendCommand(cmd) { if (ws && ws.readyState === WebSocket.OPEN) { ws.send(cmd); } }";
  html += "function sendLeft() { sendCommand('LEFT'); }";
  html += "function sendRight() { sendCommand('RIGHT'); }";
  html += "function sendStop() { sendCommand('STOP'); }";
  html += "connect();";
  html += "</script></body></html>";
  return html;
}

void setup() {
  // Initialize serial communication
  Serial.begin(9600);
  
  // Initialize button pins as inputs with internal pull-up resistors
  pinMode(leftButtonPin, INPUT_PULLUP);
  pinMode(rightButtonPin, INPUT_PULLUP);
  
  // Initialize LED pins as outputs
  pinMode(leftLEDPin, OUTPUT);
  pinMode(rightLEDPin, OUTPUT);
  
  // Turn off LEDs initially
  digitalWrite(leftLEDPin, LOW);
  digitalWrite(rightLEDPin, LOW);
  
  // Optional: Test LEDs on startup
  testLEDs();
  
  // Initialize WiFi
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  
  Serial.println();
  Serial.println("WiFi connected!");
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());
  
  // Setup web server routes
  server.on("/", []() {
    server.send(200, "text/html", getHTMLPage());
  });
  
  // Start web server
  server.begin();
  
  // Start WebSocket server
  webSocket.begin();
  webSocket.onEvent(webSocketEvent);
  
  Serial.println("ESP32 Car Controller Ready");
  Serial.println("Physical buttons active");
  Serial.println("WiFi web interface: http://" + WiFi.localIP().toString());
  Serial.println("WebSocket server: ws://" + WiFi.localIP().toString() + ":81");
  delay(1000);
}

void loop() {
  // Handle web server
  server.handleClient();
  
  // Handle WebSocket
  webSocket.loop();
  
  // Read button states (LOW when pressed due to pull-up resistors)
  bool leftReading = !digitalRead(leftButtonPin);
  bool rightReading = !digitalRead(rightButtonPin);
  
  // Handle left button with debouncing
  if (leftReading != lastLeftButtonState) {
    lastLeftDebounceTime = millis();
  }
  
  if ((millis() - lastLeftDebounceTime) > debounceDelay) {
    if (leftReading != leftButtonState) {
      leftButtonState = leftReading;
      
      if (leftButtonState) {
        // Left button pressed
        handleLeftPress();
      }
    }
  }
  
  // Handle right button with debouncing
  if (rightReading != lastRightButtonState) {
    lastRightDebounceTime = millis();
  }
  
  if ((millis() - lastRightDebounceTime) > debounceDelay) {
    if (rightReading != rightButtonState) {
      rightButtonState = rightReading;
      
      if (rightButtonState) {
        // Right button pressed
        handleRightPress();
      }
    }
  }
  
  // Turn off left LED after duration
  if (digitalRead(leftLEDPin) == HIGH && 
      (millis() - leftLEDOnTime) > ledDuration) {
    digitalWrite(leftLEDPin, LOW);
    Serial.println("LED_LEFT_OFF");
    webSocket.broadcastTXT("LED_LEFT_OFF");
  }
  
  // Turn off right LED after duration
  if (digitalRead(rightLEDPin) == HIGH && 
      (millis() - rightLEDOnTime) > ledDuration) {
    digitalWrite(rightLEDPin, LOW);
    Serial.println("LED_RIGHT_OFF");
    webSocket.broadcastTXT("LED_RIGHT_OFF");
  }
  
  // Update last button states
  lastLeftButtonState = leftReading;
  lastRightButtonState = rightReading;
  
  // Small delay to prevent overwhelming serial output
  delay(5);
}

void handleLeftPress() {
  Serial.println("LEFT");
  digitalWrite(leftLEDPin, HIGH);
  leftLEDOnTime = millis();
  Serial.println("LED_LEFT_ON");
  
  // Send to web clients
  webSocket.broadcastTXT("LEFT");
  webSocket.broadcastTXT("LED_LEFT_ON");
}

void handleRightPress() {
  Serial.println("RIGHT");
  digitalWrite(rightLEDPin, HIGH);
  rightLEDOnTime = millis();
  Serial.println("LED_RIGHT_ON");
  
  // Send to web clients
  webSocket.broadcastTXT("RIGHT");
  webSocket.broadcastTXT("LED_RIGHT_ON");
}

void webSocketEvent(uint8_t num, WStype_t type, uint8_t * payload, size_t length) {
  switch(type) {
    case WStype_DISCONNECTED:
      Serial.printf("[%u] Disconnected!\n", num);
      break;
      
    case WStype_CONNECTED: {
      IPAddress ip = webSocket.remoteIP(num);
      Serial.printf("[%u] Connected from %d.%d.%d.%d\n", num, ip[0], ip[1], ip[2], ip[3]);
      break;
    }
    
    case WStype_TEXT: {
      Serial.printf("[%u] Received: %s\n", num, payload);
      
      // Handle commands from web interface
      String command = String((char*)payload);
      if (command == "LEFT") {
        handleLeftPress();
      } else if (command == "RIGHT") {
        handleRightPress();
      }
      break;
    }
    
    default:
      break;
  }
}

// Function to test LEDs on startup
void testLEDs() {
  // Flash both LEDs 3 times on startup
  for (int i = 0; i < 3; i++) {
    digitalWrite(leftLEDPin, HIGH);
    digitalWrite(rightLEDPin, HIGH);
    delay(200);
    digitalWrite(leftLEDPin, LOW);
    digitalWrite(rightLEDPin, LOW);
    delay(200);
  }
}