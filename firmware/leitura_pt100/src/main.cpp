#include <Arduino.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// Configura o endereço I2C e o tamanho do display
LiquidCrystal_I2C lcd(0x27, 16, 2);

const int   PIN_ADC = 34;                 // ADC Vo
const float RG = 1030.0, RB = 2160.0, R3 = 97.8; // resistores 
const float G = 4.0 + 60000.0 / RG;  // ampflicacao de 58.545
const float VREF = 2.5;                   // verificar aqui c multimetro
const float A = 3.9083e-3, B = -5.775e-7; // coeficientes da conversao 

float lerTemperatura() {
  uint32_t soma = 0;
  for (int i = 0; i < 64; i++) 
  soma += analogReadMilliVolts(PIN_ADC);
  float vo  = soma / (64.0 * 1000.0);
  float vb  = (VREF * RB) / (RB + R3);
  float va  = vb - vo / G;
  float Rpt = RB * (VREF /   va - 1.0);
  Serial.print("vo: "); Serial.print(vo);  Serial.print(" va: "); Serial.print(va); Serial.print(" Rpt: "); Serial.println(Rpt);
  return (-A + sqrtf(A*A - 4*B*(1.0 - Rpt/100.0))) / (2*B);
}

void setup() {
  Serial.begin(115200);
  analogSetPinAttenuation(PIN_ADC, ADC_11db);
 
  // Inicia a comunicação I2C nos pinos padrão do ESP32 (SDA = 21, SCL = 22)
  Wire.begin(21, 22);
  
  lcd.init();      // Inicializa o display
  lcd.backlight(); // Liga a luz de fundo


  lcd.setCursor(0, 0);
  lcd.print("Temperatura da");

  lcd.setCursor(0, 1);
  lcd.print("Bobina ");
  lcd.print((char)223); // Imprime '°' corretamente (colunas 0 a 9 ocupadas)
  lcd.print("C:");
}


void loop() {
  Serial.println(lerTemperatura());


  lcd.setCursor(11, 1);
  lcd.print(lerTemperatura(), 2); 
  lcd.print("  ");   
  
  delay(500);
}