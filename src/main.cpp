#include <Arduino.h>

const int PIN_PWM  = 25;
const int FREQ_PWM = 5000;   // 5 kHz
const int RES_PWM  = 12;     // 12 bits (0 a 4095)
const int MAX_DUTY = (1 << RES_PWM) - 1;

const int pinHall = 34;
const float sensi = 1.6e-3;  // 1.6 mV/Gauss
const int n = 64;            // Média de 64 medições por passo

// Tempo de espera em cada degrau de 1% 
const int TEMPO_ESTABILIZACAO_MS = 2000; 

float Vref = 1.65;

float lerMediaHall(int amostras) {
  float soma = 0;
  for (int i = 0; i < amostras; i++) {
    soma += analogReadMilliVolts(pinHall);
    delay(1); // Espaça as 64 leituras para filtrar ruído de 60 Hz
  }
  return soma / (amostras * 1000.0); // Retorna em Volts
}

void executarVarreduraCSV() {
  // calibra o Vref
  ledcWrite(PIN_PWM, 0);
  delay(200);
  Vref = lerMediaHall(64);

  // cria cabeçalho do CSV
  Serial.println("Duty_Porcentagem,Duty_Raw,Tensao_ADC_V,Campo_Gauss");

  // faz a varredura com os incrementos de 1% do duty cycle
  for (int pct = 0; pct <= 100; pct++) {
    int duty = round((pct / 100.0) * MAX_DUTY);
    ledcWrite(PIN_PWM, duty);

    // Aguarda estabilizar depois de subir 1%
    delay(TEMPO_ESTABILIZACAO_MS);

    // faz a media das medições
    float Vo = lerMediaHall(n);
    float Gauss = (Vo - Vref) / sensi;

    // printa a linha no formato CSV
    Serial.printf("%d,%d,%.4f,%.2f\n", pct, duty, Vo, Gauss);
  }

  // desliga o pwm no final da rotina
  ledcWrite(PIN_PWM, 0);
  Serial.println("# FIM");
}

void setup() {
  Serial.begin(115200);
  ledcAttach(PIN_PWM, FREQ_PWM, RES_PWM);
  ledcWrite(PIN_PWM, 0);

  delay(500);
  Serial.println("# Pronto. Envie 'i' para iniciar a varredura (0% a 100%):");
}

void loop() {
  if (Serial.available()) {
    char c = Serial.read();
    if (c == 'i' || c == 'I' || c == '\n' || c == '\r') {
      // limpa caracteres residuais no buffer do UART antes de iniciar a varredura
      while (Serial.available()) Serial.read();
      executarVarreduraCSV();
    }
  }
}