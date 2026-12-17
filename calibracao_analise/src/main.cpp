#include <Arduino.h>

const int pin_Hall = 34;
const int pin_PWM = 25;

// Parametros do On/Off
float obj_baixo = 300.0;  // verificar quais valores botar na bancada
float obj_alto = 100.0; 
float Do = 0.65;     

float G = 0.0;
float u_atual = 0.0;


// Parametros do Sensor Hall
float Vref = 3.3 / 2.0; // Tensão de repouso 
const float sensi = 1.8e-3;   // Sensibilidade (1.8 mV/Gauss)
const int n = 64;             // n de amostras para media

// Parametros do PWM
const float f_PWM = 5000.0;                  // freq pwm
const int bits_PWM = 12;                     // resolução pwm
const int int_PWM = (1 << bits_PWM) - 1;     // numero de bits em decimal


// funções que vao ser usadas
void setupPWM();
float controlador(float y, float u_anterior);
float estimarCampoBob(float duty_cycle);
float ler_Hall(float duty_cycle);
void writePWM(float u);

void setup() {
  Serial.begin(115200);
  analogReadResolution(12);
  pinMode(pin_Hall, INPUT);
  pinMode(pin_PWM, OUTPUT);

  calibrarVref();
  Serial.print("Calibração do Vref concluída. Se calibração foi feita com imâ ou bobina ligada, desligue-os e reinicie o ESP32 (botao EN) antes de iniciar o controle.");
  Serial.print("Vref calibrado: ");
  Serial.println(Vref, 4);
  setupPWM();
}

void setupPWM() {
  // isso aqui verifica se a versão do core do arduino-esp32 é 3.0.0 ou superior, e usa a função correta para configurar o PWM
  // meu note usa o 3.0.0 e o pc de casa o 2.0.0 e nao quero mudar 
#if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0)
  ledcAttach(pin_PWM, f_PWM, bits_PWM);
#else
  ledcSetup(0, f_PWM, bits_PWM);
  ledcAttachPin(pin_PWM, 0);
#endif
}

void calibrarVref() {
  float soma = 0.0;
  for (int i = 0; i < 200; i++) {
    soma += analogReadMilliVolts(pin_Hall);
    delay(1);
  }
  Vref = (soma / 200.0) / 1000.0;
}

void loop() {
  G = ler_Hall(u_atual);
  u_atual = controlador(G, u_atual);
  writePWM(u_atual);
}

float controlador(float y, float u_anterior) {
  if (y >= obj_baixo) {
    return Do;
  } 
  else if (y <= obj_alto) {
    return 0.0;
  } 
  else {
    return u_anterior;
  }
}

float estimarCampoBob(float duty_cycle) {
  // polinomio ajustado com regressao atraves do Rstudio
  // medicoes foram feitas somente c bobina ativa variando duty cycle de 1 a 100%
  // e medindo a tensao de saida do sensor hall
  // depois foram ajustados modelos de regressao linear e polinomial de 2 e 3 grau, o melhor ajuste foi o polinomio de 3 grau

  return duty_cycle * (0.0535771f + duty_cycle * (0.1089659f - 0.0973264f * duty_cycle));
}

float ler_Hall(float duty_cycle) {
  float soma = 0.0;
  for (int i = 0; i < n; i++) {
    soma += analogReadMilliVolts(pin_Hall); //  faz uma media das leituras para reduzir ruido
                                            // tanto de conversao quanto de leitura 
  }
  float hall_V = (soma / n) / 1000.0; // conversao p V
  //float G_lido = (hall_V - Vref) / sensi;
  float leitura_V = hall_V - estimarCampoBob(duty_cycle);
  return (leitura_V - Vref) / sensi; // retorna o valor em Gauss
}

void writePWM(float u) {
  // limita de 0 a 1 
  u = constrain(u, 0.0, 1.0);
  uint32_t duty = (uint32_t)(u * int_PWM);

#if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0)
  ledcWrite(pin_PWM, duty);
#else
  ledcWrite(0, duty);
#endif
}