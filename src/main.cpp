
// Botão BOOT liga/desliga; ao ligar, o ímã sobe SUBIDA mm por uma rampa suave de T_RAMPA s.
#include <Arduino.h>
#include <driver/adc.h>
#include <esp_adc_cal.h>

#include <Wire.h>
#include <LiquidCrystal_I2C.h>


LiquidCrystal_I2C lcd(0x27, 16, 2);  // endereço I2C (0x27 ou 0x3F), 16 colunas, 2 linhas

// Constantes do Pt100, GPIO 35 = ADC1_CHANNEL_7
const float RG = 1030.0f, RB = 2160.0f, R3 = 97.8f;
const float GANHO_INA = 4.0f + 60000.0f / RG;
const float VREF_PT = 2.5f;
const float A_PT = 3.9083e-3f, B_PT = -5.775e-7f;

volatile float temp_bobina = 0.0f;  // compartilhada entre Core 1 e Core 0





const int PIN_LED = 2;  // led para indicar operação automática do sistema

// calibração da bancada
float Vref = 1690.5;                       // Hall sem campo
const float sensi = 1.6;                  // mV
const float alpha_reglin = 99.4988;      // coeficiente de regressao linear obtido no Rstudio
const float TAU = 0.0106;                     // L/R constante de tempo da bobina (s)
const float XA = 0, GA = 16.22;
const float XB = 8, GB = 42.82;  // dois pontos do ímã (mm, G)
const float XS = (cbrtf(GA / GB) * XA - XB) / (cbrtf(GA / GB) - 1);  // posição do sensor
// feito a partir de G(x) = K/(XS - x)^3, 
//com K = GA * (XS - XA)^3 = GB * (XS - XB)^3

// controle
const float TS = 0.002;                       // 500 Hz
const float KP = 0.20, KI = 0.12, KD = 0.010;
const float N_DER = 300, TF = 0.003;          // filtro da derivada
const float U0 = 0.40;                        // duty de equilíbrio
const float SUBIDA = 6; //  o quanto deve levitar a partir do repouso
const float T_RAMPA = 10;         // s. medido a partir de experimentos com a bobina
// o T_RAMPA serve para suavizar a subida do imã, dando um slow start.

// coeficientes dos filtros de 1ª ordem 
// ---------------tudo escrito em 1 - e^(-t/tau)


const float coef_DER= 1 - expf(-N_DER * TS); // Implementa o polo de filtragem de um PID 
//ele suaviza a derivada numérica bruta do erro para impedir que o ruído residual do sensor Hall 
//seja amplificado pelo ganho KD e sature o PWM.
const float coef_AVANCO = 1 - expf(-TS / TF); // Ele acelera a malha cancelando o atraso induzido pela bobina
// de 10.6ms e substituindo-o por um polo mais rápido com cte tempo = 3ms
const float coef_BOBINA = 1 - expf(-TS / TAU); // estima a corrente da bobina atraves da funcao de transferencia da bobina (1ª ordem) e do duty cycle aplicado
// K/(Ls/R + 1)



esp_adc_cal_characteristics_t adc; // faz a correção da leitura do ADC 
// usa calibracao do proprio chip do esp32
bool ligado = false;
float duty, i_f, x0, integ, d_f, e_ant, lp;
uint32_t t0;




volatile uint8_t cmd_UART = 0; 

// interrupção UART
void onSerialRx() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '1' || c == 'l' || c == 'L') { //liga
      cmd_UART = 1;
    } else if (c == '0' || c == 'd' || c == 'D') { //desliga
      cmd_UART = 2;
    } else if (c == ' ') { //alterna
      cmd_UART = 3;
    }
  }
}

// Tarefa que roda exclusivamente no Core 0 
void taskLCD(void *pvParameters) {
  Wire.begin(21, 22);
  Wire.setClock(400000);  // I2C Fast Mode (400 kHz)
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("Temperatura da");
  lcd.setCursor(0, 1);
  lcd.print("Bobina ");
  lcd.print((char)223);
  lcd.print("C:");

  for (;;) {
    float temp_atual = temp_bobina;  // copia valor mais recente
    lcd.setCursor(11, 1);
    lcd.print(temp_atual, 2);
    lcd.print("  ");
    vTaskDelay(pdMS_TO_TICKS(500));  // libera o Core 0 por 500 ms
  }
}


void atualizarTemperaturaPasso() {
  static uint32_t soma_pt = 0;
  static uint8_t cont_pt = 0;

  soma_pt += adc1_get_raw(ADC1_CHANNEL_7);  // lê 1 amostra no GPIO 35
  if (++cont_pt >= 64) {
    float mV = esp_adc_cal_raw_to_voltage(soma_pt / 64, &adc);
    float vo = mV * 1e-3f;
    float vb = (VREF_PT * RB) / (RB + R3);
    float va = vb - vo / GANHO_INA;
    float Rpt = RB * (VREF_PT / va - 1.0f);

    temp_bobina = (-A_PT + sqrtf(A_PT * A_PT - 4.0f * B_PT * (1.0f - Rpt / 100.0f))) / (2.0f * B_PT);
    soma_pt = 0;
    cont_pt = 0;
  }
}



void calibrarVref() {
  uint32_t soma = 0;
  for (int i = 0; i < 200; i++) {
    soma += adc1_get_raw(ADC1_CHANNEL_6);  // GPIO 34 via driver nativo
    delay(1);
  }
  Vref = esp_adc_cal_raw_to_voltage(soma / 200, &adc);
}

float compensarBobina();

// posição do ímã (mm) quanto maior mais lnge da bobina esta
float lerPosicao() {
  // 28 leituras ordenadas; média das 14 do meio (descarta picos do PWM)
  // esta funcao faz 28 leituras, ordena e tira a media das 14 do "meio", que seriam as menos ruidosas 
  uint16_t v[28];
  for (int i = 0; i < 28; i++) {
    uint16_t r = adc1_get_raw(ADC1_CHANNEL_6), j = i;
    for (; j > 0 && v[j - 1] > r; j--) v[j] = v[j - 1];
    v[j] = r;
  }
  uint32_t s = 0;
  for (int i = 7; i < 21; i++) s += v[i];
  float leitura_bruta = esp_adc_cal_raw_to_voltage(s / 14, &adc);

  float campo_parasita = compensarBobina();  // estima o campo da bobina a partir do duty cycle/corrente aplicado(a)
  float G = (leitura_bruta - campo_parasita) / sensi;  
  return XS - (XS - XA) * cbrtf(GA / max(G, 0.5f));      // G = K/(XS - x)^3
}

float compensarBobina(){
  // compensa a bobina e o intercepto (tensao quiescente/Vref)
 return Vref + alpha_reglin * i_f;
}

void enviaControle(float u) { // define o duty cycle do PWM com saturaçção
  duty = constrain(u, 0.0f, 1.0f);
  ledcWrite(25, duty * 4095);
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, LOW);


  ledcAttach(25, 10000, 12);
  enviaControle(0);
  pinMode(0, INPUT_PULLUP);  // botao de BOOT

  Serial.begin(921600);
  Serial.onReceive(onSerialRx);  


  adc1_config_width(ADC_WIDTH_BIT_12);
  adc1_config_channel_atten(ADC1_CHANNEL_6, ADC_ATTEN_DB_11);  // configura GPIO34
  esp_adc_cal_characterize(ADC_UNIT_1, ADC_ATTEN_DB_11, ADC_WIDTH_BIT_12, 1100, &adc);

  adc1_config_channel_atten(ADC1_CHANNEL_7, ADC_ATTEN_DB_11); // temperatura pt100
  xTaskCreatePinnedToCore(taskLCD, "TaskLCD", 4096, NULL, 1, NULL, 0);
  
  
  calibrarVref();
  Serial.print("Calibração do Vref concluída. Se calibração foi feita com imâ ou bobina ligada, desligue-os e reinicie o ESP32 (botao EN) antes de iniciar o controle.");
  Serial.print("Vref calibrado: ");
  Serial.println(Vref, 4);
}

void loop() {
  static uint32_t t_prox, t_botao, k;
  static bool solto = true;

  // logica para ligar atrves do botao de boot 
  bool apertado = digitalRead(0) == LOW;
  if (apertado && solto && millis() - t_botao > 300) {
    t_botao = millis();
    ligado = !ligado;
    digitalWrite(PIN_LED, ligado ? HIGH : LOW);  // sincroniza o LED com o botão BOOT
    enviaControle(0);
    i_f = integ = d_f = e_ant = 0;
    lp = 1;
    x0 = lerPosicao(); //  define a posicao inicial
    t0 = millis();
    t_prox = micros();
  }
  solto = !apertado;
  
  // logica para ligar atraves do monitor serial e enviar pelo UART
  // trata comando recebido pela UART
  if (cmd_UART != 0) {
    uint8_t cmd = cmd_UART;
    cmd_UART = 0;

    bool novo_estado = ligado;
    if (cmd == 1) {
      novo_estado = true;
    } else if (cmd == 2) {
      novo_estado = false;
    } else if (cmd == 3) {
      novo_estado = !ligado;
    }

    if (novo_estado && !ligado) {
      ligado = true;
      digitalWrite(PIN_LED, HIGH);  // acende LED no modo automático
      enviaControle(0);
      i_f = integ = d_f = e_ant = 0;
      lp = 1;
      x0 = lerPosicao();
      t0 = millis();
      t_prox = micros();
    } else if (!novo_estado && ligado) {
      ligado = false;
      digitalWrite(PIN_LED, LOW);   // apaga LED ao desligar
      enviaControle(0);
    }
  }
  
  
  if (!ligado) return;

  while ((int32_t)(micros() - t_prox) < 0) {} // verifica a foga e espera ate garantir que passou ts
  // isso garante que o controlador tenha um tempo de amostragem constante
  // mesmo que o loop demore mais que o ts o controlador vai rodar no tempo certo.
  // amostragem = 500Hz
  // ja que os ganhos sao calculados pensando nesse ts, se torna imprescindivel que
  // o controlador rode nesse tempo de maneira deterministica
  t_prox += 2000;  // TS em µs

  float t = (millis() - t0) * 1e-3f; // conta o tempo que passou para printar num display LCD depois


  float r; // referencia é gerada a partir da posicao inicial do ima
  // se rodar o codigo com o ima fora do sensor, vai considerar o proprio sensor como zero
  // a ref é sempre a posicao inicial + SUBIDA    
  if (t < T_RAMPA) { //  enquanto ainda nao tiver dado o tempo da rampa, segue com uma rampa bem suave
    r = x0 - SUBIDA * 0.5f * (1 - cosf(PI * t / T_RAMPA));
  } else {
    r = x0 - SUBIDA; // depois deixa constante 
  }
  // gera ref em rampa/senoide para subir de levinho
  // comportamento similar/inspirado em um filtro de referencia 



  float x = lerPosicao();
  float e = x - r;  // erro positivo: ima ta longe 

  d_f += coef_DER* ((e - e_ant) / TS - d_f);  // derivada filtrada p reduzir amplificacao de ruido
  // é basicamente um filtro passa baixas 
  e_ant = e;
  float v = 1 + KP * e + KI * integ + KD * d_f;   // PID normalizado
  lp += coef_AVANCO * (v - lp);
  float u = U0 * ((TAU / TF) * v - (TAU / TF - 1) * lp); // compensa o L/R da bobina
  // e adiciona um polo mais rapido 

  // lógica de anti wind up
  if (u >= 1.0f && e >= 0.0f) {
    // controle saturou em 100% 
  } else if (u <= 0.0f && e <= 0.0f) {
    // controle saturou em 0% 
  } else {
    integ += e * TS;
  }
  
  
  // verificar a necessidade disso: aparentemente nao precisa, só é util quando 
  // a bobina nao consegue puxar o ima de primeira
  integ = constrain(integ, -0.8f / KI, 0.8f / KI);



  
  enviaControle(u);
  i_f += coef_BOBINA * (duty - i_f);  // corrente estimada da bobina pela funcao de transferencia dela
  // i/D = 1/tau s + 1, discretizado 



  atualizarTemperaturaPasso(); // atualiza temperatura no display

  if (++k % 5 == 0) Serial.printf("d,%u,%.2f,%.3f,0,%.2f\n", millis() - t0, x, duty, r);  
// envia a cada 5 ciclos da malha uma linha de um CSV formatado para facilitar a analise dos dados em python
// para plotar e botar no relatorio
}
