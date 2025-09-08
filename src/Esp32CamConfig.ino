// ====== Config: selecione "AI Thinker ESP32-CAM" na Arduino IDE ======
#include "esp_camera.h"
#include <WiFi.h>
#include <Preferences.h>
#include <HTTPClient.h>
#include <Wire.h>
#include <ArduinoJson.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <WiFiUdp.h>
#include "FS.h"
#include "SPIFFS.h"
#include <AsyncTCP.h>
#include <WebServer.h>   


// -------- OLED I2C --------
// Ajuste se seus pinos forem outros (no ESP32-CAM costuma-se usar 14=SCL, 15=SDA)
#define I2C_SCL 14
#define I2C_SDA 15
#define OLED_WIDTH 128
#define OLED_HEIGHT 64
Adafruit_SSD1306 display(OLED_WIDTH, OLED_HEIGHT, &Wire, -1);

// -------- Pinos da AI Thinker ESP32-CAM --------
#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27
#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5
#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

// // Configurações de qualidade da imagem
// #define FRAMESIZE_QQVGA    // 160x120
// #define FRAMESIZE_QVGA     // 320x240
// #define FRAMESIZE_VGA      // 640x480
// #define FRAMESIZE_SVGA     // 800x600
// #define FRAMESIZE_XGA      // 1024x768
// #define FRAMESIZE_SXGA     // 1280x1024
// #define FRAMESIZE_UXGA     // 1600x1200

// Configurações de qualidade JPEG
#define JPEG_QUALITY 80    // Qualidade JPEG (0-100)

// Configurações do LED Flash
#define FLASH_LED_PIN 4

// Configurações do SD Card (se disponível)
#define SD_CS_PIN 13

// -------- Wi-Fi defaults --------
const char *HOME_SSID = "YOUR_SSID"; // Coloque sua rede aqui para testes em casa
const char *HOME_PASS = "YOUR_PASSWORD"; // Coloque sua senha aqui para testes em casa

const char *AP_SSID = "ESPCAM-Setup"; // Nome da rede AP (padrão)
const char *AP_PASS = "12345678"; // Senha da rede AP (mínimo 8 caracteres)

// -------- NVS keys --------
Preferences prefs;
const char *NS = "wifi";
const char *KEY_SSID = "ssid";
const char *KEY_PASS = "pass";

// -------- Web server --------
WebServer server(80);

// Estado de rede
String currentIP = "0.0.0.0";

// ---------- Helpers OLED ----------
void oledInit()
{
  Wire.begin(I2C_SDA, I2C_SCL); // Configuração de pinos I2c onde o display deve estar conectado
  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) { 
    Serial.println(F("SSD1306 não encontrado..."));
  } 
  else {
  display.clearDisplay(); // Limpa
  display.setTextSize(1); // Tamanho do texto
  display.setTextColor(SSD1306_WHITE); // Color do texto 
  display.setCursor(0,0); // Posição do cursor 
  display.println("Iniciando ESP32-CAM..."); // Mensagem de confirmação
  display.display(); 
  }
}

void oledPrintCentered(const String &line1, const String &line2 = "")
{
  display.clearDisplay();
  display.setCursor(0, 0);
  display.setTextSize(1);
  display.println(line1);
  if (line2.length())
    display.println(line2);
  display.display();
}

// ---------- Câmera ----------
bool cameraInit()
{
  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  config.pin_sscb_sda = SIOD_GPIO_NUM;
  config.pin_sscb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;

  // resoluções menores = resposta mais rápida
  config.frame_size = FRAMESIZE_VGA; // QVGA/VGA/SVGA…
  config.jpeg_quality = 12;
  config.fb_count = 1;

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK)
  {
    Serial.printf("Camera init failed 0x%x\n", err);
    oledPrintCentered("Erro na câmera", String("0x") + String(err, HEX));
    delay(3000);
    return false;
  }
  pinMode(FLASH_LED_PIN, OUTPUT);
  digitalWrite(FLASH_LED_PIN, LOW);
  return true;
}

// ---------- WiFi ----------
bool tryConnect(const char *ssid, const char *pass, uint32_t timeoutMs = 12000)
{
  if (!ssid || !strlen(ssid))
    return false;
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, pass);
  Serial.printf("Conectando a %s ...\n", ssid);
  oledPrintCentered("WiFi: conectando", ssid);
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < timeoutMs)
  {
    delay(300);
    Serial.print(".");
  }
  Serial.println();
  if (WiFi.status() == WL_CONNECTED)
  {
    currentIP = WiFi.localIP().toString();
    Serial.printf("Conectado! IP: %s\n", currentIP.c_str());
    oledPrintCentered("WiFi conectado", currentIP);
    return true;
  }
  Serial.println("Falha ao conectar.");
  return false;
}

void startAP()
{
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);
  currentIP = WiFi.softAPIP().toString();
  Serial.printf("AP %s IP: %s\n", AP_SSID, currentIP.c_str());
  oledPrintCentered("AP de Setup", currentIP);
}

// ---------- Persistência ----------
String loadStr(const char *key)
{
    prefs.begin(NS, true);  // "true" = modo leitura
    String value = prefs.getString(key, "");
    prefs.end();
    return value;
}
void saveStr(const char *key, const String &v)
{
    prefs.begin(NS, false);   // abre namespace "wifi" para gravação
    prefs.putString(key, v);      // grava a string
    prefs.end();                  // fecha e salva
}

// ---------- HTML ----------
const char *HTML_PAGE = R"HTML(
<!doctype html><html><head>
<meta name="viewport" content="width=device-width, initial-scale=1"/>
<title>ESP32-CAM Config</title>
<style>
 body{font-family:system-ui,Arial;margin:20px}
 fieldset{margin-bottom:16px;border:1px solid #ccc;border-radius:8px;padding:12px}
 label{display:block;margin:6px 0 2px}
 input[type=text],input[type=password]{width:100%;padding:8px}
 button{padding:10px 14px;cursor:pointer}
 #preview{max-width:100%;border:1px solid #ddd;margin-top:8px}
 .row{display:flex;gap:12px;flex-wrap:wrap}
 .row>div{flex:1 1 260px}
 .ok{color:green}.err{color:#b00}
</style>
</head><body>
<h2>ESP32-CAM - Configura&ccedil;&atilde;o</h2>
<p><b>Status IP:</b> <span id="ip"></span></p>

<div class="row">
  <div>
    <fieldset>
      <legend>Wi-Fi</legend>
      <form id="wifiForm">
        <label>SSID</label>
        <input type="text" name="ssid" value="%SSID%">
        <label>Senha</label>
        <input type="password" name="pass" value="%PASS%">
        <button type="submit">Salvar Wi-Fi</button>
        <div id="wifiMsg"></div>
      </form>
    </fieldset>
    <fieldset>
      <legend>C&aacute;mera</legend>
      <div style="display:flex;gap:12px;align-items:flex-start;">
        <div>
          <b>&Uacute;ltima foto:</b><br>
          <img id="preview" style="max-width:240px;border:1px solid #ddd;">
          <br>
          <button id="btnSnap">Tirar Foto</button>
        </div>
      </div>
    </fieldset>
  </div>
</div>

<script>
document.getElementById('ip').textContent = location.host;

// WiFi form
document.getElementById('wifiForm').addEventListener('submit', async (e)=>{
  e.preventDefault();
  const fd = new FormData(e.target);
  const r = await fetch('/save_wifi', {
    method:'POST',
    body: new URLSearchParams(fd),
    headers: { 'Content-Type': 'application/x-www-form-urlencoded' }
  });
  document.getElementById('wifiMsg').innerHTML = r.ok ? '<span class="ok">Salvo! Reinicie o dispositivo.</span>' : '<span class="err">Falha ao salvar</span>';
});

// Snapshot
document.getElementById('btnSnap').addEventListener('click', ()=>{
  const img = document.getElementById('preview');
  img.src = '/capture?ts=' + Date.now();
});

</script>
</body></html>
)HTML";


// Pisca o LED de flash da câmera (não usar por muito tempo para não esquentar) Não implementado no html
void doFlash(int times, int interval_ms)
{
  pinMode(FLASH_LED_PIN, OUTPUT);
  for (int i = 0; i < times; i++)
  {
    digitalWrite(FLASH_LED_PIN, HIGH);
    delay(interval_ms);
    digitalWrite(FLASH_LED_PIN, LOW);
    delay(interval_ms);
  }
}

// ---------- Handlers HTTP ----------
String pageWithValues()
{
  String ssid = loadStr(KEY_SSID);
  String pass = loadStr(KEY_PASS);

  String html(HTML_PAGE);
  html.replace("%SSID%", ssid);
  html.replace("%PASS%", pass);
  return html;
}

void handleRoot()
{
  server.send(200, "text/html", pageWithValues());
}

void handleSaveWifi()
{
  if (!server.hasArg("ssid"))
  {
    oledPrintCentered("Erro:",  "ssid requerido");
    delay(3000);
    server.send(400, "text/plain", "ssid requerido");
    return;
  }
  String ssid = server.arg("ssid");
  String pass = server.arg("pass");
  saveStr(KEY_SSID, ssid);
  saveStr(KEY_PASS, pass);
  server.send(200, "text/plain", "OK");
  oledPrintCentered("WiFi salvo:", ssid);
  delay(3000);
}

void handleCapture() {
  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) {
    server.send(500, "text/plain", "Falha na captura");
    oledPrintCentered("Falha na captura", "");
    delay(3000);
    return;
  }

  // Define cabeçalhos HTTP
  server.setContentLength(fb->len);
  server.send(200, "image/jpeg");

  // Envia os bytes da imagem
  WiFiClient client = server.client();
  client.write(fb->buf, fb->len);

  oledPrintCentered("Imagem enviada", String(fb->len) + " bytes");
  delay(2000);

  esp_camera_fb_return(fb);
}

// --- Configuração de rotas ---
void setupRoutes() {
    server.on("/", HTTP_GET, handleRoot);             // handleRoot(AsyncWebServerRequest *request)
    server.on("/save_wifi", HTTP_POST, handleSaveWifi); // handleSaveWifi(AsyncWebServerRequest *request)
    server.on("/capture", HTTP_GET, handleCapture);     // handleCapture(AsyncWebServerRequest *request)
}


// ---------- Setup & Loop ----------
void setup()
{
  Serial.begin(115200);
  delay(400);
  Serial.println("Serial funcionando!");
  // Piscar LED com baixa intensidade
  ledcAttachPin(FLASH_LED_PIN, 7); // Canal 7
  ledcSetup(7, 5000, 8);           // Canal 7, 5kHz, resolução 8 bits

  if (!SPIFFS.begin(true))
  {
    Serial.println("Erro ao montar SPIFFS");
    oledPrintCentered("Erro:", " Ao montar SPIFFS");
    return;
  }

  for (int i = 0; i < 3; i++) 
  {
    ledcWrite(7, 15); // Baixa intensidade (0-255)
    delay(200);
    ledcWrite(7, 0); // Desliga
    delay(200);
  }
  ledcDetachPin(FLASH_LED_PIN);

  oledInit();
  oledPrintCentered("Boot...", "ESP32-CAM");

  if (!cameraInit())
  {
    oledPrintCentered("Falha camera", "verifique conexoes");
    delay(3000);
  }

  prefs.begin(NS, false);

  // 1) Tenta credenciais salvas
  String ssidSaved = loadStr(KEY_SSID);
  String passSaved = loadStr(KEY_PASS);

  bool connected = false;
  if (ssidSaved.length())
  {
    connected = tryConnect(ssidSaved.c_str(), passSaved.c_str(), 10000);
  }

  // 2) Tenta Wi-Fi da casa
  if (!connected && strlen(HOME_SSID))
  {
    connected = tryConnect(HOME_SSID, HOME_PASS, 10000);
  }

  // 3) Se não conectou, vira AP
  if (!connected)
    startAP();

  setupRoutes();   // Configura os endpoints. Mantém setup limpo
  server.begin();  // inicia o async server

  oledPrintCentered("HTTP pronto", currentIP);
}

void loop()
{
  server.handleClient(); // necessário para stream síncrono
}
