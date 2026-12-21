
#include <Arduino.h>
#include <WiFi.h>
#include <WebSocketMCP.h>

/********** é…ç½®é¡¹ ***********/
// WiFiè®¾ç½®
const char* WIFI_SSID = "Xiaomi_10EE";
const char* WIFI_PASS = "moto19tes84";

// WebSocket MCPæœåŠ¡å™¨åœ°å€
const char* MCP_ENDPOINT = "wss://api.xiaozhi.me/mcp/?token=SEU_TOKEN_AQUI";

// è°ƒè¯•ä¿¡æ¯
#define DEBUG_SERIAL Serial
#define DEBUG_BAUD_RATE 115200

// LEDæŽ§åˆ¶å¼•è„šå®šä¹‰ï¼ˆç”¨äºŽçŠ¶æ€æŒ‡ç¤ºå’Œå·¥å…·æŽ§åˆ¶ï¼‰
#define LED_PIN 2  // ESP32æ¿è½½LED

/********** å…¨å±€å˜é‡ ***********/
WebSocketMCP mcpClient;

// ç¼“å†²åŒºç®¡ç†
#define MAX_INPUT_LENGTH 1024
char inputBuffer[MAX_INPUT_LENGTH];
int inputBufferIndex = 0;
bool newCommandAvailable = false;

// è¿žæŽ¥çŠ¶æ€
bool wifiConnected = false;
bool mcpConnected = false;

/********** å‡½æ•°å£°æ˜Ž ***********/
void setupWifi();
void onMcpOutput(const String &message);
void onMcpError(const String &error);
void onMcpConnectionChange(bool connected);
void processSerialCommands();
void blinkLed(int times, int delayMs);
void registerMcpTools();

void setup() {
  // åˆå§‹åŒ–ä¸²å£
  DEBUG_SERIAL.begin(DEBUG_BAUD_RATE);
  DEBUG_SERIAL.println("\n\n[ESP32 MCPå®¢æˆ·ç«¯] åˆå§‹åŒ–...");
  
  // åˆå§‹åŒ–LED
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
  
  // è¿žæŽ¥WiFi
  setupWifi();
  
  // åˆå§‹åŒ–MCPå®¢æˆ·ç«¯
  if (mcpClient.begin(MCP_ENDPOINT, onMcpConnectionChange)) {
    DEBUG_SERIAL.println("[ESP32 MCPå®¢æˆ·ç«¯] åˆå§‹åŒ–æˆåŠŸï¼Œå°è¯•è¿žæŽ¥åˆ°MCPæœåŠ¡å™¨...");
  } else {
    DEBUG_SERIAL.println("[ESP32 MCPå®¢æˆ·ç«¯] åˆå§‹åŒ–å¤±è´¥!");
  }
  
  // æ˜¾ç¤ºå¸®åŠ©ä¿¡æ¯
  DEBUG_SERIAL.println("\nä½¿ç”¨è¯´æ˜Ž:");
  DEBUG_SERIAL.println("- é€šè¿‡ä¸²å£æŽ§åˆ¶å°è¾“å…¥å‘½ä»¤å¹¶å›žè½¦å‘é€");
  DEBUG_SERIAL.println("- ä»ŽMCPæœåŠ¡å™¨æŽ¥æ”¶çš„æ¶ˆæ¯å°†æ˜¾ç¤ºåœ¨ä¸²å£æŽ§åˆ¶å°ä¸Š");
  DEBUG_SERIAL.println("- è¾“å…¥\"help\"æŸ¥çœ‹å¯ç”¨å‘½ä»¤");
  DEBUG_SERIAL.println();
}

void loop() {
  // å¤„ç†MCPå®¢æˆ·ç«¯
  mcpClient.loop();
  
  // å¤„ç†æ¥è‡ªä¸²å£çš„å‘½ä»¤
  processSerialCommands();
  
  // çŠ¶æ€LEDæ˜¾ç¤º
  if (!wifiConnected) {
    // WiFiæœªè¿žæŽ¥: å¿«é€Ÿé—ªçƒ
    blinkLed(1, 100);
  } else if (!mcpConnected) {
    // WiFiå·²è¿žæŽ¥ä½†MCPæœªè¿žæŽ¥: æ…¢é—ª
    blinkLed(1, 500);
  } else {
    // å…¨éƒ¨è¿žæŽ¥æˆåŠŸ: LEDäº®èµ·
    digitalWrite(LED_PIN, HIGH);
  }
}

/**
 * è®¾ç½®WiFiè¿žæŽ¥
 */
void setupWifi() {
  DEBUG_SERIAL.print("[WiFi] è¿žæŽ¥åˆ° ");
  DEBUG_SERIAL.println(WIFI_SSID);
  
  // å¼€å§‹è¿žæŽ¥
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  
  // ç­‰å¾…è¿žæŽ¥
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 20) {
    delay(500);
    DEBUG_SERIAL.print(".");
    attempts++;
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    wifiConnected = true;
    DEBUG_SERIAL.println();
    DEBUG_SERIAL.println("[WiFi] è¿žæŽ¥æˆåŠŸ!");
    DEBUG_SERIAL.print("[WiFi] IPåœ°å€: ");
    DEBUG_SERIAL.println(WiFi.localIP());
  } else {
    wifiConnected = false;
    DEBUG_SERIAL.println();
    DEBUG_SERIAL.println("[WiFi] è¿žæŽ¥å¤±è´¥! å°†ç»§ç»­å°è¯•...");
  }
}

/**
 * MCPè¾“å‡ºå›žè°ƒå‡½æ•°(stdoutæ›¿ä»£)
 */
void onMcpOutput(const String &message) {
  DEBUG_SERIAL.print("[MCPè¾“å‡º] ");
  DEBUG_SERIAL.println(message);
}

/**
 * MCPé”™è¯¯å›žè°ƒå‡½æ•°(stderræ›¿ä»£)
 */
void onMcpError(const String &error) {
  DEBUG_SERIAL.print("[MCPé”™è¯¯] ");
  DEBUG_SERIAL.println(error);
}

/**
 * æ³¨å†ŒMCPå·¥å…·
 * åœ¨è¿žæŽ¥æˆåŠŸåŽæ³¨å†Œå·¥å…·
 */
void registerMcpTools() {
  DEBUG_SERIAL.println("[MCP] æ³¨å†Œå·¥å…·...");
  
  // æ³¨å†ŒLEDæŽ§åˆ¶å·¥å…·
  mcpClient.registerTool(
    "led_blink",  // å·¥å…·åç§°
    "æŽ§åˆ¶ESP32 LEDçŠ¶æ€", // å·¥å…·æè¿°
    "{\"properties\":{\"state\":{\"title\":\"LEDçŠ¶æ€\",\"type\":\"string\",\"enum\":[\"on\",\"off\",\"blink\"]}},\"required\":[\"state\"],\"title\":\"ledControlArguments\",\"type\":\"object\"}",  // è¾“å…¥schema
    [](const String& args) {
      // è§£æžå‚æ•°
      DEBUG_SERIAL.println("[å·¥å…·] LEDæŽ§åˆ¶: " + args);
      DynamicJsonDocument doc(256);
      DeserializationError error = deserializeJson(doc, args);
      
      if (error) {
        // è¿”å›žé”™è¯¯å“åº”
        WebSocketMCP::ToolResponse response("{\"success\":false,\"error\":\"æ— æ•ˆçš„å‚æ•°æ ¼å¼\"}", true);
        return response;
      }
      
      String state = doc["state"].as<String>();
      DEBUG_SERIAL.println("[å·¥å…·] LEDæŽ§åˆ¶: " + state);
      
      // æŽ§åˆ¶LED
      if (state == "on") {
        digitalWrite(LED_PIN, HIGH);
      } else if (state == "off") {
        digitalWrite(LED_PIN, LOW);
      } else if (state == "blink") {
        // è¿™é‡Œå¯ä»¥è§¦å‘é—ªçƒæ¨¡å¼
        // ä¸ºç®€å•èµ·è§ï¼Œæˆ‘ä»¬åªæ˜¯åˆ‡æ¢å‡ æ¬¡LEDçŠ¶æ€
        for (int i = 0; i < 5; i++) {
          digitalWrite(LED_PIN, HIGH);
          delay(200);
          digitalWrite(LED_PIN, LOW);
          delay(200);
        }
      }
      
      // è¿”å›žæˆåŠŸå“åº”
      String resultJson = "{\"success\":true,\"state\":\"" + state + "\"}";
      return WebSocketMCP::ToolResponse(resultJson);
    }
  );
  DEBUG_SERIAL.println("[MCP] LEDæŽ§åˆ¶å·¥å…·å·²æ³¨å†Œ");
  
  // æ³¨å†Œç³»ç»Ÿä¿¡æ¯å·¥å…·
  mcpClient.registerTool(
    "system-info",
    "èŽ·å–ESP32ç³»ç»Ÿä¿¡æ¯",
    "{\"properties\":{},\"title\":\"systemInfoArguments\",\"type\":\"object\"}",
    [](const String& args) {
      DEBUG_SERIAL.println("[èŽ·å–ESP32ç³»ç»Ÿä¿¡æ¯: " + args);
      // æ”¶é›†ç³»ç»Ÿä¿¡æ¯
      String chipModel = ESP.getChipModel();
      uint32_t chipId = ESP.getEfuseMac() & 0xFFFFFFFF;
      uint32_t flashSize = ESP.getFlashChipSize() / 1024;
      uint32_t freeHeap = ESP.getFreeHeap() / 1024;
      
      // æž„é€ JSONå“åº”
      String resultJson = "{\"success\":true,\"model\":\"" + chipModel + "\",\"chipId\":\"" + String(chipId, HEX) + 
                         "\",\"flashSize\":" + String(flashSize) + ",\"freeHeap\":" + String(freeHeap) + 
                         ",\"wifiStatus\":\"" + (WiFi.status() == WL_CONNECTED ? "connected" : "disconnected") + 
                         "\",\"ipAddress\":\"" + WiFi.localIP().toString() + "\"}";
      
      return WebSocketMCP::ToolResponse(resultJson);
    }
  );
  DEBUG_SERIAL.println("[MCP] ç³»ç»Ÿä¿¡æ¯å·¥å…·å·²æ³¨å†Œ");
  
  // æ³¨å†Œè®¡ç®—å™¨å·¥å…· (ç®€å•ç¤ºä¾‹)
  mcpClient.registerTool(
    "calculator",
    "ç®€å•è®¡ç®—å™¨",
    "{\"properties\":{\"expression\":{\"title\":\"è¡¨è¾¾å¼\",\"type\":\"string\"}},\"required\":[\"expression\"],\"title\":\"calculatorArguments\",\"type\":\"object\"}",
    [](const String& args) {
       DEBUG_SERIAL.println("[ç®€å•è®¡ç®—å™¨: " + args);
      DynamicJsonDocument doc(256);
      deserializeJson(doc, args);
      
      String expr = doc["expression"].as<String>();
      DEBUG_SERIAL.println("[å·¥å…·] è®¡ç®—å™¨: " + expr);
      
      // è¿™é‡Œåªæ˜¯æ¼”ç¤ºï¼Œå®žé™…åº”ç”¨ä¸­éœ€è¦å®žçŽ°è¡¨è¾¾å¼è®¡ç®—
      // æˆ‘ä»¬åªå¤„ç†ç®€å•çš„åŠ å‡æ³•
      int result = 0;
      if (expr.indexOf("+") > 0) {
        int plusPos = expr.indexOf("+");
        int a = expr.substring(0, plusPos).toInt();
        int b = expr.substring(plusPos + 1).toInt();
        result = a + b;
      } else if (expr.indexOf("-") > 0) {
        int minusPos = expr.indexOf("-");
        int a = expr.substring(0, minusPos).toInt();
        int b = expr.substring(minusPos + 1).toInt();
        result = a - b;
      }
      
      String resultJson = "{\"success\":true,\"expression\":\"" + expr + "\",\"result\":" + String(result) + "}";
      return WebSocketMCP::ToolResponse(resultJson);
    }
  );
  DEBUG_SERIAL.println("[MCP] è®¡ç®—å™¨å·¥å…·å·²æ³¨å†Œ");
  
  DEBUG_SERIAL.println("[MCP] å·¥å…·æ³¨å†Œå®Œæˆï¼Œå…±" + String(mcpClient.getToolCount()) + "ä¸ªå·¥å…·");
}

/**
 * MCPè¿žæŽ¥çŠ¶æ€å˜åŒ–å›žè°ƒå‡½æ•°
 */
void onMcpConnectionChange(bool connected) {
  mcpConnected = connected;
  if (connected) {
    DEBUG_SERIAL.println("[MCP] å·²è¿žæŽ¥åˆ°MCPæœåŠ¡å™¨");
    // è¿žæŽ¥æˆåŠŸåŽæ³¨å†Œå·¥å…·
    registerMcpTools();
  } else {
    DEBUG_SERIAL.println("[MCP] ä¸ŽMCPæœåŠ¡å™¨æ–­å¼€è¿žæŽ¥");
  }
}

/**
 * å¤„ç†æ¥è‡ªä¸²å£çš„å‘½ä»¤
 */
void processSerialCommands() {
  // æ£€æŸ¥æ˜¯å¦æœ‰ä¸²å£æ•°æ®
  while (DEBUG_SERIAL.available() > 0) {
    char inChar = (char)DEBUG_SERIAL.read();
    
    // å¤„ç†å›žè½¦æˆ–æ¢è¡Œ
    if (inChar == '\n' || inChar == '\r') {
      if (inputBufferIndex > 0) {
        // æ·»åŠ å­—ç¬¦ä¸²ç»“æŸç¬¦
        inputBuffer[inputBufferIndex] = '\0';
        
        // å¤„ç†å‘½ä»¤
        String command = String(inputBuffer);
        command.trim();
        
        if (command.length() > 0) {
          if (command == "help") {
            printHelp();
          } else if (command == "status") {
            printStatus();
          } else if (command == "reconnect") {
            DEBUG_SERIAL.println("æ­£åœ¨é‡æ–°è¿žæŽ¥...");
            mcpClient.disconnect();
          } else if (command == "tools") {
            // æ˜¾ç¤ºå·²æ³¨å†Œå·¥å…·
            DEBUG_SERIAL.println("å·²æ³¨å†Œå·¥å…·æ•°é‡: " + String(mcpClient.getToolCount()));
          } else {
            // å°†å‘½ä»¤å‘é€åˆ°MCPæœåŠ¡å™¨(stdinæ›¿ä»£)
            if (mcpClient.isConnected()) {
              mcpClient.sendMessage(command);
              DEBUG_SERIAL.println("[å‘é€] " + command);
            } else {
              DEBUG_SERIAL.println("æœªè¿žæŽ¥åˆ°MCPæœåŠ¡å™¨ï¼Œæ— æ³•å‘é€å‘½ä»¤");
            }
          }
        }
        
        // é‡ç½®ç¼“å†²åŒº
        inputBufferIndex = 0;
      }
    } 
    // å¤„ç†é€€æ ¼é”®
    else if (inChar == '\b' || inChar == 127) {
      if (inputBufferIndex > 0) {
        inputBufferIndex--;
        DEBUG_SERIAL.print("\b \b"); // é€€æ ¼ã€ç©ºæ ¼ã€å†é€€æ ¼
      }
    }
    // å¤„ç†æ™®é€šå­—ç¬¦
    else if (inputBufferIndex < MAX_INPUT_LENGTH - 1) {
      inputBuffer[inputBufferIndex++] = inChar;
      DEBUG_SERIAL.print(inChar); // Echo
    }
  }
}

/**
 * æ‰“å°å¸®åŠ©ä¿¡æ¯
 */
void printHelp() {
  DEBUG_SERIAL.println("å¯ç”¨å‘½ä»¤:");
  DEBUG_SERIAL.println("  help     - æ˜¾ç¤ºæ­¤å¸®åŠ©ä¿¡æ¯");
  DEBUG_SERIAL.println("  status   - æ˜¾ç¤ºå½“å‰è¿žæŽ¥çŠ¶æ€");
  DEBUG_SERIAL.println("  reconnect - é‡æ–°è¿žæŽ¥åˆ°MCPæœåŠ¡å™¨");
  DEBUG_SERIAL.println("  tools    - æŸ¥çœ‹å·²æ³¨å†Œå·¥å…·");
  DEBUG_SERIAL.println("  å…¶ä»–ä»»ä½•æ–‡æœ¬å°†ç›´æŽ¥å‘é€åˆ°MCPæœåŠ¡å™¨");
}

/**
 * æ‰“å°å½“å‰çŠ¶æ€
 */
void printStatus() {
  DEBUG_SERIAL.println("å½“å‰çŠ¶æ€:");
  DEBUG_SERIAL.print("  WiFi: ");
  DEBUG_SERIAL.println(wifiConnected ? "å·²è¿žæŽ¥" : "æœªè¿žæŽ¥");
  if (wifiConnected) {
    DEBUG_SERIAL.print("  IPåœ°å€: ");
    DEBUG_SERIAL.println(WiFi.localIP());
    DEBUG_SERIAL.print("  ä¿¡å·å¼ºåº¦: ");
    DEBUG_SERIAL.println(WiFi.RSSI());
  }
  DEBUG_SERIAL.print("  MCPæœåŠ¡å™¨: ");
  DEBUG_SERIAL.println(mcpConnected ? "å·²è¿žæŽ¥" : "æœªè¿žæŽ¥");
}

/**
 * LEDé—ªçƒå‡½æ•°
 */
void blinkLed(int times, int delayMs) {
  static int blinkCount = 0;
  static unsigned long lastBlinkTime = 0;
  static bool ledState = false;
  static int lastTimes = 0;

  if (times == 0) {
    digitalWrite(LED_PIN, LOW);
    blinkCount = 0;
    lastTimes = 0;
    return;
  }
  if (lastTimes != times) {
    blinkCount = 0;
    lastTimes = times;
    ledState = false;
    lastBlinkTime = millis();
  }
  unsigned long now = millis();
  if (blinkCount < times * 2) {
    if (now - lastBlinkTime > delayMs) {
      lastBlinkTime = now;
      ledState = !ledState;
      digitalWrite(LED_PIN, ledState ? HIGH : LOW);
      blinkCount++;
    }
  } else {
    digitalWrite(LED_PIN, LOW);
    blinkCount = 0;
    lastTimes = 0;
  }
}