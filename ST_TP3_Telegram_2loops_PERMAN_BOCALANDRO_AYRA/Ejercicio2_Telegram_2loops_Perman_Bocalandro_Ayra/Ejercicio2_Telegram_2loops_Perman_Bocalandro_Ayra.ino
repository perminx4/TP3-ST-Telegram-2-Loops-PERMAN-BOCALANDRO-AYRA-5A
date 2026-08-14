// Apellidos: SANTIAGO PERMAN FACUNDO BOCALANDRO LAUTARO AYRA- Grupo: G7

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DHT.h>

#define WIFI_SSID "MECA-IoT-V2"
#define WIFI_PASSWORD "IoT$2026"
#define BOT_TOKEN "8733534175:AAE0U8AuwRrccBsw2VmXTgD9ejU1rh3IaOA"
#define CHAT_ID "8686853597"

#define SDA_PIN 21
#define SCL_PIN 22

#define pin_LED_ALERTA 25
#define pin_SW1 35
#define pin_SW2 34

#define SENSOR_TEMP_PIN 23
#define SENSOR_TYPE DHT11
DHT sensor(SENSOR_TEMP_PIN, SENSOR_TYPE);

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
#define OLED_ADDRESS 0x3C
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

float temperatura = 0.0;
float umbral = 30.0;
bool alertaEnviada = false;

WiFiClientSecure client;
UniversalTelegramBot bot(BOT_TOKEN, client);

TaskHandle_t TaskTelegramHandle;
TaskHandle_t TaskMEFHandle;

typedef enum {
  P1_TEMPERATURA,
  P2_SET_UMBRAL,
  CODIGO_ENTRADA,
  P1_ESPERA
} Estado_t;

Estado_t estadoActual = P1_TEMPERATURA;

int pasoCodigo = 0;
unsigned long tUltimoPaso = 0;
const unsigned long TIMEOUT_CODIGO = 5000;

bool sw1_prev = HIGH;
bool sw2_prev = HIGH;

unsigned long tUltimaLecturaTemp = 0;
const unsigned long INTERVALO_TEMP = 5000;
unsigned long tUltimaActualizacionDisplay = 0;
const unsigned long INTERVALO_DISPLAY = 500;

float leerTemperatura() {
  float t = sensor.readTemperature();

  if (isnan(t)) {
    return 0.0;
  }

  return t;
}

void TaskTelegram(void* parameter) {
  Serial.print("TaskTelegram corriendo en core: ");
  Serial.println(xPortGetCoreID());

  unsigned long tiempoUltimaMensaje = 0;
  const unsigned long intervaloTelegram = 2000;

  for (;;) {
    unsigned long ahora = millis();

    if (ahora - tiempoUltimaMensaje >= intervaloTelegram) {
      tiempoUltimaMensaje = ahora;

      int numMsj = bot.getUpdates(bot.last_message_received + 1);

      while (numMsj) {
        for (int i = 0; i < numMsj; i++) {
          String texto = bot.messages[i].text;
          String chat = bot.messages[i].chat_id;

          Serial.print("Mensaje recibido: ");
          Serial.println(texto);

          float tempActual = temperatura;

          if (texto == "/temperatura" || texto == "/temp") {
            String respuesta = "🌡 Temperatura actual: " + String(tempActual, 1) + " °C\n";
            respuesta += "⚠ Umbral: " + String(umbral, 1) + " °C";
            bot.sendMessage(chat, respuesta, "");
          } else if (texto == "/start" || texto == "/ayuda") {
            String help = " Comandos disponibles:\n";
            help += "/temperatura - Ver temperatura actual y umbral\n";
            bot.sendMessage(chat, help, "");
          } else {
            bot.sendMessage(chat, "Comando no reconocido. Usa /temperatura", "");
          }
        }
        numMsj = bot.getUpdates(bot.last_message_received + 1);
      }
    }

    float tempActual = temperatura;
    bool debeEnviar = (tempActual > umbral) && !alertaEnviada;
    if (debeEnviar) alertaEnviada = true;
    else if (tempActual <= umbral) alertaEnviada = false;

    if (debeEnviar) {
      String alerta = " ALERTA: Temperatura " + String(tempActual, 1) + " °C superó el umbral de " + String(umbral, 1) + " °C!";
      bot.sendMessage(CHAT_ID, alerta, "");
      Serial.println("Alerta enviada por Telegram.");
    }

    vTaskDelay(100 / portTICK_PERIOD_MS);
  }
}

bool procesarCodigo(bool sw1, bool sw2) {
  unsigned long ahora = millis();

  if (pasoCodigo > 0 && (ahora - tUltimoPaso) >= TIMEOUT_CODIGO) {
    Serial.println("Timeout codigo. Reiniciando...");
    pasoCodigo = 0;
    return false;
  }

  bool sw1_presionado = (sw1 == LOW && sw1_prev == HIGH);
  bool sw1_soltado = (sw1 == HIGH && sw1_prev == LOW);
  bool sw2_presionado = (sw2 == LOW && sw2_prev == HIGH);
  bool sw2_soltado = (sw2 == HIGH && sw2_prev == LOW);

  switch (pasoCodigo) {
    case 0:
      if (sw1_presionado) {
        pasoCodigo = 1;
        tUltimoPaso = ahora;
        Serial.println("Paso 1 OK");
      }
      break;
    case 1:
      if (sw1_soltado) {
        pasoCodigo = 2;
        tUltimoPaso = ahora;
        Serial.println("Paso 2 OK");
      }
      break;
    case 2:
      if (sw2_presionado) {
        pasoCodigo = 3;
        tUltimoPaso = ahora;
        Serial.println("Paso 3 OK");
      }
      break;
    case 3:
      if (sw2_soltado) {
        pasoCodigo = 4;
        tUltimoPaso = ahora;
        Serial.println("Paso 4 OK");
      }
      break;
    case 4:
      if (sw1_presionado) {
        pasoCodigo = 5;
        tUltimoPaso = ahora;
        Serial.println("Paso 5 OK");
      }
      break;
    case 5:
      if (sw1_soltado) {
        pasoCodigo = 0;
        Serial.println("Codigo correcto! Acceso a P2.");
        return true;
      }
      break;
  }

  return false;
}

void actualizarDisplay(float temp, float umbrVal, Estado_t estado) {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  if (estado == P1_TEMPERATURA) {
    display.setTextSize(1);
    display.setCursor(0, 0);
    display.println("=== PANTALLA 1 ===");

    display.setTextSize(2);
    display.setCursor(0, 16);
    display.print("T:");
    display.print(temp, 1);
    display.println("C");

    display.setTextSize(1);
    display.setCursor(0, 48);
    display.print("VU: ");
    display.print(umbrVal, 1);
    display.print(" C");

    if (temp > umbrVal) {
      display.setCursor(70, 48);
      display.print("** ALERTA **");
    }

  } else if (estado == P2_SET_UMBRAL) {
    display.setTextSize(1);
    display.setCursor(0, 0);
    display.println("=== PANTALLA 2 ===");
    display.println("Setear umbral:");

    display.setTextSize(2);
    display.setCursor(0, 24);
    display.print("VU:");
    display.print(umbrVal, 1);
    display.println("C");

    display.setTextSize(1);
    display.setCursor(0, 50);
    display.println("SW1:+1  SW2:-1");

  } else if (estado == P1_ESPERA) {
    // Estado de espera: muestra la pantalla 1 normal mientras espera que suelten los botones
    display.setTextSize(1);
    display.setCursor(0, 0);
    display.println("=== PANTALLA 1 ===");

    display.setTextSize(2);
    display.setCursor(0, 16);
    display.print("T:");
    display.print(temp, 1);
    display.println("C");

    display.setTextSize(1);
    display.setCursor(0, 48);
    display.print("VU: ");
    display.print(umbrVal, 1);
    display.print(" C");

    if (temp > umbrVal) {
      display.setCursor(70, 48);
      display.print("** ALERTA **");
    }

  } else if (estado == CODIGO_ENTRADA) {
    display.setTextSize(1);
    display.setCursor(0, 0);
    display.println("=== CODIGO ===");

    String accion = "";
    String boton = "";

    switch (pasoCodigo) {
      case 0:
        accion = "PRESIONAR";
        boton = "SW1";
        break;
      case 1:
        accion = "SOLTAR";
        boton = "SW1";
        break;
      case 2:
        accion = "PRESIONAR";
        boton = "SW2";
        break;
      case 3:
        accion = "SOLTAR";
        boton = "SW2";
        break;
      case 4:
        accion = "PRESIONAR";
        boton = "SW1";
        break;
      case 5:
        accion = "SOLTAR";
        boton = "SW1";
        break;
    }

    display.setTextSize(2);
    display.setCursor(0, 18);
    display.println(accion);
    display.setCursor(0, 38);
    display.println(boton);

    display.setTextSize(1);
    display.setCursor(0, 56);
    display.print("Paso: ");
    display.print(pasoCodigo);
    display.print("/5");
  }

  display.display();
}

void TaskMEF(void* parameter) {
  Serial.print("TaskMEF corriendo en core: ");
  Serial.println(xPortGetCoreID());

  pinMode(pin_LED_ALERTA, OUTPUT);
  digitalWrite(pin_LED_ALERTA, LOW);

  pinMode(pin_SW1, INPUT);
  pinMode(pin_SW2, INPUT);

  for (;;) {
    unsigned long ahora = millis();

    bool sw1 = digitalRead(pin_SW1);
    bool sw2 = digitalRead(pin_SW2);

    bool sw1_presionado = (sw1 == LOW && sw1_prev == HIGH);
    bool sw2_presionado = (sw2 == LOW && sw2_prev == HIGH);

    if (ahora - tUltimaLecturaTemp >= INTERVALO_TEMP) {
      tUltimaLecturaTemp = ahora;
      float nuevaTemp = leerTemperatura();

      temperatura = nuevaTemp;
      Serial.print("Temperatura leida: ");
      Serial.println(nuevaTemp);
    }

    float tempActual = temperatura;
    float umbrActual = umbral;

    digitalWrite(pin_LED_ALERTA, tempActual > umbrActual ? HIGH : LOW);

    switch (estadoActual) {

      case P1_TEMPERATURA:
        if (sw1_presionado || sw2_presionado) {
          estadoActual = CODIGO_ENTRADA;
          pasoCodigo = 0;
          tUltimoPaso = ahora;
          Serial.println("Iniciando ingreso de codigo...");
        }
        break;

      case CODIGO_ENTRADA:
        if (procesarCodigo(sw1, sw2)) {
          estadoActual = P2_SET_UMBRAL;
        }

        if (pasoCodigo == 0 && (ahora - tUltimoPaso) >= TIMEOUT_CODIGO) {
          estadoActual = P1_TEMPERATURA;
        }
        break;

      case P2_SET_UMBRAL:
        {
          bool sw1_soltado = (sw1 == HIGH && sw1_prev == LOW);
          bool sw2_soltado = (sw2 == HIGH && sw2_prev == LOW);

          if (sw1_soltado && sw2 == HIGH) {
            umbral += 1.0;
            Serial.print("Umbral aumentado a: ");
            Serial.println(umbral);
          }

          if (sw2_soltado && sw1 == HIGH) {
            umbral -= 1.0;
            Serial.print("Umbral disminuido a: ");
            Serial.println(umbral);
          }

          if (sw1 == LOW && sw2 == LOW) {
            estadoActual = P1_ESPERA;
            Serial.println("Esperando que suelten los botones...");
          }
        }
        break;

      case P1_ESPERA:
        // Espera a que los dos botones estén sueltos antes de volver a P1
        // Esto evita que al soltar los botones se detecte un flanco y se entre al código de nuevo
        if (sw1 == HIGH && sw2 == HIGH) {
          estadoActual = P1_TEMPERATURA;
          Serial.println("Volviendo a Pantalla 1.");
        }
        break;
    }

    if (ahora - tUltimaActualizacionDisplay >= INTERVALO_DISPLAY) {
      tUltimaActualizacionDisplay = ahora;
      float t = temperatura;
      float u = umbral;
      actualizarDisplay(t, u, estadoActual);
    }

    sw1_prev = sw1;
    sw2_prev = sw2;

    vTaskDelay(10 / portTICK_PERIOD_MS);
  }
}

void setup() {
  Serial.begin(115200);
  Serial.println("\n=== TP3 - Ejercicio 2 ===");
  sensor.begin();
  Wire.begin(SDA_PIN, SCL_PIN);
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS)) {
    Serial.println("ERROR: No se encontró el display OLED.");
    while (true)
      ;
  }
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println("Iniciando...");
  display.display();

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Conectando a WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi conectado!");
  Serial.print("IP: ");
  Serial.println(WiFi.localIP());

  client.setCACert(TELEGRAM_CERTIFICATE_ROOT);

  xTaskCreatePinnedToCore(
    TaskTelegram,
    "TaskTelegram",
    16384,
    NULL,
    1,
    &TaskTelegramHandle,
    0);

  xTaskCreatePinnedToCore(
    TaskMEF,
    "TaskMEF",
    8192,
    NULL,
    2,
    &TaskMEFHandle,
    1);

  Serial.println("Sistema iniciado correctamente.");
}

void loop() {
  vTaskDelay(1000 / portTICK_PERIOD_MS);
}
