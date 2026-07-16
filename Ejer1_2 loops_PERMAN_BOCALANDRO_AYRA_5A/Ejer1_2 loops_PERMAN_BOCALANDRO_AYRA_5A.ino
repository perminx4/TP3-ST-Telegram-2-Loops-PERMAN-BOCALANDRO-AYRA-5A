// Santiago Perman, Facundo Gabriel Bocalandro Malchansky y Lautaro Emanuel Ayra Lazarte Coria - G7

#include "Arduino.h" // librería base de Arduino, necesaria para usar pinMode, digitalWrite, etc.

#define pin_LED_1 2  // pin del LED 1 (el que parpadea lento, cada 10 segundos)
#define pin_LED_2 4  // pin del LED 2 (el que parpadea rápido, cada 500ms)

TaskHandle_t Task1Handle; // identificador de la Tarea 1 (Core 0)
TaskHandle_t Task2Handle; // identificador de la Tarea 2 (Core 1)

void Task1(void* parameter) {
  Serial.print("Tarea 1 corriendo en core: "); // imprime en qué procesador está corriendo esta tarea
  Serial.println(xPortGetCoreID());             // imprime el número de core (debe ser 0)

  for (;;) {                          
    digitalWrite(pin_LED_1, HIGH);    
    delay(10000);                     
    digitalWrite(pin_LED_1, LOW);     
    delay(10000);                     
  }
}

void Task2(void* parameter) {
  Serial.print("Tarea 2 corriendo en core: "); 
  Serial.println(xPortGetCoreID());             

  for (;;) {                          // loop infinito: la tarea nunca termina
    digitalWrite(pin_LED_2, HIGH);    // enciende el LED 2
    delay(500);                       // espera 500ms con el LED encendido
    digitalWrite(pin_LED_2, LOW);     // apaga el LED 2
    delay(500);                       // espera 500ms con el LED apagado
  }
}


void setup() {
  Serial.begin(115200); 

  pinMode(pin_LED_1, OUTPUT); 
  pinMode(pin_LED_2, OUTPUT); 

  // Crea la Tarea 1 y la fija al Core 0
  xTaskCreatePinnedToCore(
    Task1,        // función que ejecuta la tarea
    "Task1",      // nombre de la tarea (para debug)
    10000,        // tamaño del stack en bytes
    NULL,         // parámetros que se pasan a la tarea (ninguno)
    1,            // prioridad de la tarea (1 = normal)
    &Task1Handle, // guarda el identificador de la tarea acá
    0             // core donde corre: Core 0
  );

  // Crea la Tarea 2 y la fija al Core 1
  xTaskCreatePinnedToCore(
    Task2,        // función que ejecuta la tarea
    "Task2",      // nombre de la tarea
    10000,        // tamaño del stack en bytes
    NULL,         // parámetros (ninguno)
    1,            // prioridad (1 = normal)
    &Task2Handle, // guarda el identificador de la tarea acá
    1             // core donde corre: Core 1
  );

  Serial.println("Tareas creadas. Sistema iniciado."); // avisa que todo arrancó bien
}

void loop() {
  vTaskDelay(1000 / portTICK_PERIOD_MS); // cede el CPU cada 1 segundo, no hace nada más
}

