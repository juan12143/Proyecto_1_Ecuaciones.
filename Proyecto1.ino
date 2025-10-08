//Proyecto 1 
//Integrantes: Nathaly Tapia, Leonardo Bermeo, Juan Duran, John Serpa

#include <Wire.h> 
#include "SSD1306Wire.h" 
#include "pins_arduino.h" 

// Pines de control y salida
const int PIN_CONTROL_SALIDA = 17;  
const int PIN_CAPACITOR_ADC = 27; 

// Pantalla
#define DIRECCION_OLED 0x3C 
SSD1306Wire display(DIRECCION_OLED, SDA_OLED, SCL_OLED); 

void VextON(void) {
  pinMode(Vext, OUTPUT);
  digitalWrite(Vext, LOW);
}
void VextOFF(void) {
  pinMode(Vext, OUTPUT);
  digitalWrite(Vext, HIGH);
}
void displayReset(void) {
  pinMode(RST_OLED, OUTPUT);
  digitalWrite(RST_OLED, HIGH);
  delay(1);
  digitalWrite(RST_OLED, LOW);
  delay(1);
  digitalWrite(RST_OLED, HIGH);
  delay(1);
}

// Parámetros de la gráfica
const int ANCHO_MAXIMO = 128; 
const int ALTO_MAXIMO = 64; 
const int ALTURA_GRAFICA = 40; 
const int BASE_GRAFICA_Y = 55; 
int historial[ANCHO_MAXIMO]; 

// Voltaje del capacitor
const int ADC_VALOR_MAXIMO = 4095;
const float VOLTAJE_REFERENCIA = 2.7; 

// Umbrales de estado
const float UMBRAL_CARGADO_V = 2.1; // H a L
const float UMBRAL_DESCARGADO_V = 0.5; // L a H

int umbralCargadoY = 0;
int umbralDescargadoY = 0;

// Relé
enum EstadoRele {
    RELE_INACTIVO, // Pin 16 HIGH (1) - Relé APAGADO (Permite la DESCARGA del capacitor)
    RELE_ACTIVO    // Pin 16 LOW (0) - Relé ENCENDIDO (Permite la CARGA del capacitor)
};

EstadoRele estadoActualRele; 

// Función para mapear el valor ADC a una coordenada Y de la pantalla
int mapearAdcAY(int valorADC) {
  float normalizado = (float)valorADC / ADC_VALOR_MAXIMO;
  int desplazamientoY = (int)(normalizado * ALTURA_GRAFICA); 
  return constrain(BASE_GRAFICA_Y - desplazamientoY, 0, ALTO_MAXIMO - 1);
}

// Función para convertir la lectura ADC a voltaje real
float convertirAdcAVoltaje(int valorADC) {
  return ((float)valorADC / ADC_VALOR_MAXIMO) * VOLTAJE_REFERENCIA;
}

void setup() {
  Serial.begin(115200);
  VextON();       
  displayReset(); 
  display.init(); 
  display.flipScreenVertically();
  
  // Inicializar pines de control de la aplicación
  pinMode(PIN_CONTROL_SALIDA, OUTPUT);
  digitalWrite(PIN_CONTROL_SALIDA, HIGH); // Estado inicial: Relé activo (HIGH/1)
  estadoActualRele = RELE_INACTIVO;
  
  // Configurar el ADC
  analogSetAttenuation(ADC_11db);
  analogReadResolution(12);

  // Pantalla de inicio
  display.clear();
  display.setFont(ArialMT_Plain_10);
  display.setTextAlignment(TEXT_ALIGN_LEFT);
  display.drawString(1,1, "Proyecto 1");
  display.drawString(1,11, "Integrantes: Nathaly Tapia,"); 
  display.drawString(1,23, "Leonardo Bermeo, Juan Duran");
  display.drawString(1,35, "John Serpa"); 
  display.drawString(ANCHO_MAXIMO / 2, (ALTO_MAXIMO / 2) + 10, "INICIANDO...");
  display.display();
  delay(9000); 
  
  // Volver a la configuración de texto para la interfaz principal
  display.setFont(ArialMT_Plain_10);
  display.setTextAlignment(TEXT_ALIGN_LEFT);

  // Calcular las coordenadas Y de los umbrales para dibujar las líneas
  umbralCargadoY = mapearAdcAY((int)(UMBRAL_CARGADO_V / VOLTAJE_REFERENCIA * ADC_VALOR_MAXIMO));
  umbralDescargadoY = mapearAdcAY((int)(UMBRAL_DESCARGADO_V / VOLTAJE_REFERENCIA * ADC_VALOR_MAXIMO));
  
  // Inicializar el historial de gráfica con la primera lectura
  int lecturaInicial = analogRead(PIN_CAPACITOR_ADC);
  int yInicial = mapearAdcAY(lecturaInicial);
  for(int i = 0; i < ANCHO_MAXIMO; i++) {
    historial[i] = yInicial; 
  }

  Serial.println("=================================================");
  Serial.println("Osciloscopio LoRa y Control de Relé Iniciado.");
  Serial.printf("Umbral Carga (HIGH->LOW): %.2fV\n", UMBRAL_CARGADO_V);
  Serial.printf("Umbral Descarga (LOW->HIGH): %.2fV\n", UMBRAL_DESCARGADO_V);
  Serial.println("=================================================");
}

void loop() {
  
  // 1. Leer el Pin 27 (ADC)
  int lecturaADC = analogRead(PIN_CAPACITOR_ADC);
  float voltajeActual = convertirAdcAVoltaje(lecturaADC);
  int coordenadaY = mapearAdcAY(lecturaADC);

  // 2. Lógica de control del relé con histéresis
  switch (estadoActualRele) {
    case RELE_INACTIVO: 
      if (voltajeActual >= UMBRAL_CARGADO_V || voltajeActual == 0) {
        digitalWrite(PIN_CONTROL_SALIDA, HIGH); 
        estadoActualRele = RELE_ACTIVO;
        Serial.printf(">>> [V=%.2fV] TRANSICIÓN: Relé ACTIVADO (Pin 16 LOW). Capacitor CARGADO. \n", voltajeActual);
      }
      break;

    case RELE_ACTIVO: 
      if (voltajeActual <= UMBRAL_DESCARGADO_V) {
        digitalWrite(PIN_CONTROL_SALIDA, LOW); 
        estadoActualRele = RELE_INACTIVO;
        Serial.printf(">>> [V=%.2fV] TRANSICIÓN: Relé DESACTIVADO (Pin 16 HIGH). Capacitor DESCARGADO. \n", voltajeActual);
      }
      break;
  }
  
  // 3. Depuración periódica
  static unsigned long ultimoTiempoSerial = 0;
  if (millis() - ultimoTiempoSerial > 500) {
      Serial.printf("MONITOREO: V=%.2fV | Estado Relé: %s\n", 
                    voltajeActual, 
                    (estadoActualRele == RELE_ACTIVO ? "ACTIVO (LOW)" : "INACTIVO (HIGH)"));
      ultimoTiempoSerial = millis();
  }
  
  // 4. Actualizar historial y dibujar en pantalla
  for(int i = 0; i < ANCHO_MAXIMO - 1; i++) {
    historial[i] = historial[i+1]; 
  }
  historial[ANCHO_MAXIMO - 1] = coordenadaY; 

  display.clear();
  
  // Determinar estado visual
  String estadoCapacitor;
  String estadoPin;
  
  if (estadoActualRele == RELE_ACTIVO) {
    estadoCapacitor = "DESCARGANDO";
    estadoPin = "RELÉ ACTIVO (LOW)";
    display.setFont(ArialMT_Plain_10); 
  } else { 
    if (voltajeActual <= UMBRAL_DESCARGADO_V + 0.1) {
       estadoCapacitor = "DESCARGADO";
    } else {
       estadoCapacitor = "CARGANDO";
    }
    estadoPin = "RELÉ INACTIVO (HIGH)";
    display.setFont(ArialMT_Plain_16); 
  }
  
  // Mostrar información
  display.drawString(0, 0, "V: " + String(voltajeActual, 2) + "V");
  display.drawString(80, 0, estadoCapacitor);
  
  display.setFont(ArialMT_Plain_10);
  display.drawString(0, 12, estadoPin);

  // Líneas de referencia
  display.drawLine(0, BASE_GRAFICA_Y, ANCHO_MAXIMO - 1, BASE_GRAFICA_Y);
  
  for (int x = 0; x < ANCHO_MAXIMO; x += 3) {
      display.drawLine(x, umbralCargadoY, x + 1, umbralCargadoY);
  }
  
  for (int x = 0; x < ANCHO_MAXIMO; x += 3) {
      display.drawLine(x, umbralDescargadoY, x + 1, umbralDescargadoY);
  }

  // Forma de onda del capacitor
  for(int x = 0; x < ANCHO_MAXIMO - 1; x++) {
    display.drawLine(x, historial[x], x + 1, historial[x + 1]);
  }

  // Actualizar pantalla
  display.display();

  delay(10); 
}
