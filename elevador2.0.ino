
/**
 * SISTEMA DE CONTROLE DE ELEVADOR - ARQUITETURA FSM (MISSÃO CRÍTICA)
 * Prosami 2026 - Colégio São Miguel
 * Recursos: Lógica SCAN, Soft-PWM com Inversão de Rotação (Motor invertido), 
 * EEPROM Fail-Safe + Preferências + Odômetro, Retorno Automático ao Térreo 
 * (Homing 1m30s), Controle de Volume (0-5) e 3 Músicas.
 */

#include <Servo.h>
#include <PushButton.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <EEPROM.h>
#include <SoftwareSerial.h>
#include <avr/pgmspace.h>

// ==============================================================================
// 0. TIPOS E PROTÓTIPOS
// ==============================================================================
enum EstadoElevador {
  ST_INICIALIZACAO,
  ST_PARADO,
  ST_MOVIMENTO,
  ST_ALINHAMENTO,
  ST_PORTA_ABERTA,
  ST_EMERGENCIA_FOGO,
  ST_MANUTENCAO
};

enum EfeitoSonoro {
  SOM_NENHUM,
  SOM_BOOT,
  SOM_BOTAO,
  SOM_PARADA_SCAN,
  SOM_CHEGADA,
  SOM_SENHA_OK,
  SOM_TRAVA_MANUT,
  SOM_ERRO_CMD
};

void tocarEfeito(EfeitoSonoro efeito);
void pararMusicaElevador();

// ==============================================================================
// 1. DEFINIÇÕES DE HARDWARE E CONSTANTES
// ==============================================================================
#define PIN_SENSOR_T 9
#define PIN_SENSOR_1 10
#define PIN_SENSOR_2 11
#define PIN_SENSOR_3 12

#define PIN_BOTAO_T 3
#define PIN_BOTAO_1 4
#define PIN_BOTAO_2 5
#define PIN_BOTAO_3 6

#define PIN_FOGO     2
#define PIN_SERVO    7
#define PIN_BUZZER   8

#define PIN_ESP_RX   A0
#define PIN_ESP_TX   A1

// Mapa de Memória EEPROM (1024 bytes no ATmega328P)
const int EEPROM_ADDR_BLOQUEIO = 0; // 1 byte: estado de bloqueio crítico
const int EEPROM_ADDR_MOTIVO   = 1; // 1 byte: causa do bloqueio
const int EEPROM_ADDR_VOLUME   = 2; // 1 byte: nível de volume (0..5)
const int EEPROM_ADDR_MUSICA   = 3; // 1 byte: música selecionada (1..3)
const int EEPROM_ADDR_VIAGENS  = 4; // 4 bytes: unsigned long (endereços 4, 5, 6, 7)

const byte BLOQUEIO_NENHUM     = 0;
const byte BLOQUEIO_FOGO       = 1;
const byte BLOQUEIO_MANUTENCAO = 2;

const byte MOTIVO_NENHUM       = 0;
const byte MOTIVO_FOGO         = 1;
const byte MOTIVO_TIMEOUT      = 2;
const byte MOTIVO_MANUAL_WEB   = 3;

// --- INVERSÃO DE ROTAÇÃO (Valores de PWM trocados para o motor invertido) ---
const int VEL_UP          = 45;   // Antes era 135 (Agora 45 sobe no sentido invertido)
const int VEL_DOWN        = 135;  // Antes era 45  (Agora 135 desce no sentido invertido)
const int VEL_FOGO        = 140;  // Antes era 40  (Agora 140 desce lento em emergência)
const int PARADO          = 90;   // Ponto Neutro (permanece 90)

// Rampas adaptadas para o sentido invertido
const int INICIO_RAMPA_UP   = 84; // Antes era 98
const int INICIO_RAMPA_DOWN = 98; // Antes era 84

const unsigned long TEMPO_PORTA_ABERTA      = 3000;
const unsigned long TIMEOUT_FALHA           = 7000;
const unsigned long INTERVALO_RAMPA         = 20;
const unsigned long TEMPO_OCIOSIDADE_TERREO = 90000; // 1 min e 30s (90.000 ms) parado -> volta ao Térreo

// ==============================================================================
// 2. REPERTÓRIO DE 3 MÚSICAS SUAVES (PROGMEM)
// ==============================================================================

// --- MÚSICA 1: MINUETO EM SOL MAIOR (J.S. BACH) ---
const uint16_t MUSICA1_NOTAS[] PROGMEM = {
  1175, 784, 880, 988, 1047,   1175, 784, 784,
  1319, 1047, 1175, 1319, 1480, 1568, 784, 784,
  1047, 1175, 1047, 988, 880,  988, 1047, 988, 880, 784,
  740,  784, 880, 988, 784,    880, 0
};
const uint16_t MUSICA1_TEMPOS[] PROGMEM = {
  420, 210, 210, 210, 210,     420, 420, 420,
  420, 210, 210, 210, 210,     420, 420, 420,
  420, 210, 210, 210, 210,     420, 210, 210, 210, 210,
  420, 210, 210, 210, 210,     750, 250
};
const uint8_t TOTAL_NOTAS_M1 = sizeof(MUSICA1_NOTAS) / sizeof(MUSICA1_NOTAS[0]);

// --- MÚSICA 2: FÜR ELISE (BEETHOVEN) ---
const uint16_t MUSICA2_NOTAS[] PROGMEM = {
  1319, 1245, 1319, 1245, 1319, 988, 1175, 1047, 880, 0,
  523,  659,  880,  988,  0,    659, 831,  988,  1047, 0,
  659,  1319, 1245, 1319, 1245, 1319, 988, 1175, 1047, 880, 0,
  523,  659,  880,  988,  0,    659, 1047, 988,  880, 0
};
const uint16_t MUSICA2_TEMPOS[] PROGMEM = {
  220, 220, 220, 220, 220, 220, 220, 220, 460, 140,
  220, 220, 220, 460, 140, 220, 220, 220, 460, 140,
  220, 220, 220, 220, 220, 220, 220, 220, 220, 460, 140,
  220, 220, 220, 460, 140, 220, 220, 220, 560, 220
};
const uint8_t TOTAL_NOTAS_M2 = sizeof(MUSICA2_NOTAS) / sizeof(MUSICA2_NOTAS[0]);

// --- MÚSICA 3: ODE À ALEGRIA - 9ª SINFONIA (BEETHOVEN) ---
const uint16_t MUSICA3_NOTAS[] PROGMEM = {
  988, 988, 1047, 1175,   1175, 1047, 988, 880,
  784, 784, 880,  988,    988,  880,  880, 0,
  988, 988, 1047, 1175,   1175, 1047, 988, 880,
  784, 784, 880,  988,    880,  784,  784, 0
};
const uint16_t MUSICA3_TEMPOS[] PROGMEM = {
  300, 300, 300, 300,     300, 300, 300, 300,
  300, 300, 300, 300,     450, 160, 560, 160,
  300, 300, 300, 300,     300, 300, 300, 300,
  300, 300, 300, 300,     450, 160, 620, 220
};
const uint8_t TOTAL_NOTAS_M3 = sizeof(MUSICA3_NOTAS) / sizeof(MUSICA3_NOTAS[0]);

// ==============================================================================
// 3. MOTOR DE ÁUDIO COM CONTROLE DE VOLUME (TIMER2 DDS NO PINO 8 / PB0)
// ==============================================================================
volatile uint16_t ddsFase      = 0;
volatile uint16_t ddsPassoFase = 0;
volatile uint16_t ddsLimiar    = 0;

const uint16_t TABELA_VOLUME[6] = {
  0,      // Nível 0: Mudo (0%)
  1310,   // Nível 1: Muito baixo (2% duty)
  3277,   // Nível 2: Baixo (5% duty)
  8192,   // Nível 3: Médio (12.5% duty)
  16384,  // Nível 4: Alto (25% duty - padrão)
  32768   // Nível 5: Máximo (50% duty)
};

uint8_t volumeBuzzer       = 4;
uint8_t volumeAnteriorMudo = 4;
uint8_t musicaSelecionada  = 1;

void configuraAudioTimer2() {
  DDRB |= _BV(PB0);
  PORTB &= ~_BV(PB0);
  cli();
  TCCR2A = _BV(WGM21);
  TCCR2B = _BV(CS21);
  OCR2A  = 99;
  TIMSK2 = 0;
  sei();
}

ISR(TIMER2_COMPA_vect) {
  ddsFase += ddsPassoFase;
  if (ddsFase < ddsLimiar) PORTB |= _BV(PB0);
  else                     PORTB &= ~_BV(PB0);
}

void tocarTom(uint16_t freq, bool forcarVolumeMax = false) {
  uint8_t nivel = forcarVolumeMax ? 5 : volumeBuzzer;
  if (freq == 0 || nivel == 0) {
    TIMSK2 &= ~_BV(OCIE2A);
    PORTB &= ~_BV(PB0);
    return;
  }
  uint16_t novoPasso = (uint32_t)freq * 65536UL / 20000UL;
  uint16_t novoLimiar = TABELA_VOLUME[nivel];
  cli();
  ddsPassoFase = novoPasso;
  ddsLimiar    = novoLimiar;
  TIMSK2 |= _BV(OCIE2A);
  sei();
}

void pararTom() {
  TIMSK2 &= ~_BV(OCIE2A);
  PORTB &= ~_BV(PB0);
}

// ==============================================================================
// 4. VARIÁVEIS GLOBAIS DA MÁQUINA DE ESTADOS
// ==============================================================================
EstadoElevador estadoAtual = ST_INICIALIZACAO;

EfeitoSonoro somAtivo       = SOM_NENHUM;
uint8_t passoSom            = 0;
unsigned long timerSom      = 0;
unsigned long duracaoNota   = 0;

uint8_t indiceNotaMusica    = 0;
unsigned long timerMusica   = 0;
unsigned long duracaoMusica = 0;
bool tocandoMusica          = false;

byte motivoBloqueio         = MOTIVO_NENHUM;
unsigned long totalViagens  = 0;

bool chamadas[4] = {false, false, false, false};

int8_t andarAtual   = -1;
int8_t destinoAtual = -1;
int8_t direcao      = 0;
byte sensorAndar[]  = {PIN_SENSOR_T, PIN_SENSOR_1, PIN_SENSOR_2, PIN_SENSOR_3};
int delayAlinhamento[] = {250, 300, 350, 400};

int pwmAtual = PARADO;
int pwmAlvo  = PARADO;
unsigned long lastRampaTime = 0;

unsigned long timerEstado          = 0;
unsigned long timerTimeoutMecanico = 0;
unsigned long timerTelemetriaEsp   = 0;
unsigned long timerOciosidade      = 0;

bool homingAutomaticoAtivo = true;
bool viagemRetornoAuto     = false;

volatile bool flagFogo = false;

Servo servoMotor;
PushButton btnT(PIN_BOTAO_T);
PushButton btn1(PIN_BOTAO_1);
PushButton btn2(PIN_BOTAO_2);
PushButton btn3(PIN_BOTAO_3);
SoftwareSerial espSerial(PIN_ESP_RX, PIN_ESP_TX);

#include "complemento2.h"

// ==============================================================================
// 5. PERSISTÊNCIA NA EEPROM (PREFERÊNCIAS + ODÔMETRO)
// ==============================================================================
void carregarDadosEEPROM() {
  // 1. Volume salvo (0 a 5)
  byte volSalvo = EEPROM.read(EEPROM_ADDR_VOLUME);
  if (volSalvo <= 5) {
    volumeBuzzer = volSalvo;
    volumeAnteriorMudo = (volSalvo > 0) ? volSalvo : 4;
  } else {
    volumeBuzzer = 4;
    EEPROM.update(EEPROM_ADDR_VOLUME, 4);
  }

  // 2. Música salva (1 a 3)
  byte musSalva = EEPROM.read(EEPROM_ADDR_MUSICA);
  if (musSalva >= 1 && musSalva <= 3) {
    musicaSelecionada = musSalva;
  } else {
    musicaSelecionada = 1;
    EEPROM.update(EEPROM_ADDR_MUSICA, 1);
  }

  // 3. Contador histórico de viagens (4 bytes)
  unsigned long viagensSalvas = 0;
  EEPROM.get(EEPROM_ADDR_VIAGENS, viagensSalvas);
  if (viagensSalvas == 0xFFFFFFFFUL) {
    totalViagens = 0;
    EEPROM.put(EEPROM_ADDR_VIAGENS, totalViagens);
  } else {
    totalViagens = viagensSalvas;
  }
}

// ==============================================================================
// 6. SETUP & INTERRUPÇÕES
// ==============================================================================
void setup() {
  Serial.begin(9600);
  espSerial.begin(9600);
  
  pinMode(PIN_SENSOR_T, INPUT);
  pinMode(PIN_SENSOR_1, INPUT);
  pinMode(PIN_SENSOR_2, INPUT);
  pinMode(PIN_SENSOR_3, INPUT);
  
  carregarDadosEEPROM();
  configuraAudioTimer2();
  attachInterrupt(digitalPinToInterrupt(PIN_FOGO), ISR_Incendio, FALLING);
  
  configuraDisplay();

  byte statusMemoria = EEPROM.read(EEPROM_ADDR_BLOQUEIO);
  byte motivoSalvo   = EEPROM.read(EEPROM_ADDR_MOTIVO);

  if (statusMemoria == BLOQUEIO_FOGO) {
    flagFogo = true;
    motivoBloqueio = MOTIVO_FOGO;
    estadoAtual = ST_EMERGENCIA_FOGO;
    exibeDisplayOtimizado(FOGO, 0);
    Serial.println(F("[EEPROM] BLOQUEIO DE INCENDIO RESTAURADO! Digite 'colegio' para liberar."));
  } 
  else if (statusMemoria == BLOQUEIO_MANUTENCAO) {
    pararMotor();
    motivoBloqueio = (motivoSalvo == MOTIVO_MANUAL_WEB) ? MOTIVO_MANUAL_WEB : MOTIVO_TIMEOUT;
    estadoAtual = ST_MANUTENCAO;
    exibeDisplayOtimizado(MANUTENCAO_ERRO, 0);
    Serial.println(F("[EEPROM] BLOQUEIO DE MANUTENCAO RESTAURADO! Digite 'colegio' para liberar."));
  } 
  else {
    EEPROM.update(EEPROM_ADDR_MOTIVO, MOTIVO_NENHUM);
    tocarEfeito(SOM_BOOT);
    if (digitalRead(sensorAndar[0]) == HIGH) {
      andarAtual = 0;
      pararMotor();
      estadoAtual = ST_PARADO;
      timerOciosidade = millis();
      exibeDisplayOtimizado(PARADO, 0);
    } else {
      pwmAlvo = VEL_DOWN;
      pwmAtual = PARADO;
      estadoAtual = ST_INICIALIZACAO;
      exibeDisplayOtimizado(DESCENDO, 0);
    }
    Serial.print(F("Sistema pronto | Viagens acumuladas: "));
    Serial.print(totalViagens);
    Serial.print(F(" | Vol: "));
    Serial.print(volumeBuzzer);
    Serial.print(F("/5 | Musica: "));
    Serial.println(musicaSelecionada);
    Serial.println(F("Comandos: [0-3] | [vol+ / vol- / vol 0-5] | [musica 1-3] | [homing] | [zerar] | [colegio]"));
  }
}

void ISR_Incendio() {
  flagFogo = true;
}

// ==============================================================================
// 7. SUPER LOOP
// ==============================================================================
void loop() {
  leituraBotoes(); // Corrigido de lecturaBotoes para leituraBotoes
  verificaSeguranca();
  maquinaDeEstados();
  atualizaMotorRampa();
  atualizaBuzzer();
  processaConsoleSerial();
  processaSerialESP();
  enviaTelemetriaESP();
  atualizaDisplayGerenciamento();
}

// ==============================================================================
// 8. CONTROLE DE VOLUME, TROCA DE MÚSICAS E SEQUENCIADOR DE ÁUDIO
// ==============================================================================
void definirVolume(int novoVol, bool veioDoWifi) {
  if (novoVol < 0) novoVol = 0;
  if (novoVol > 5) novoVol = 5;
  volumeBuzzer = (uint8_t)novoVol;
  if (volumeBuzzer > 0) volumeAnteriorMudo = volumeBuzzer;

  EEPROM.update(EEPROM_ADDR_VOLUME, volumeBuzzer);

  char linha2[17];
  if (volumeBuzzer == 0) {
    pararMusicaElevador();
    pararTom();
    snprintf(linha2, sizeof(linha2), "Nivel: 0 (MUDO)");
  } else {
    tocarEfeito(SOM_BOTAO);
    snprintf(linha2, sizeof(linha2), "Nivel: %d / 5", volumeBuzzer);
  }
  exibeNotificacao("Volume Salvo", linha2, 2200);

  if (!veioDoWifi) {
    Serial.print(F("Volume salvo na EEPROM: "));
    Serial.print(volumeBuzzer);
    Serial.println(F("/5"));
  }
}

void selecionarMusica(uint8_t num, bool veioDoWifi) {
  if (num < 1 || num > 3) num = 1;
  musicaSelecionada = num;
  indiceNotaMusica = 0;

  EEPROM.update(EEPROM_ADDR_MUSICA, musicaSelecionada);

  if (musicaSelecionada == 1) {
    exibeNotificacao("Musica 1 / 3", "Minueto (Bach)", 2500);
    if (!veioDoWifi) Serial.println(F("Musica salva na EEPROM: 1 - Minueto em Sol (Bach)"));
  } else if (musicaSelecionada == 2) {
    exibeNotificacao("Musica 2 / 3", "Fur Elise", 2500);
    if (!veioDoWifi) Serial.println(F("Musica salva na EEPROM: 2 - Fur Elise (Beethoven)"));
  } else {
    exibeNotificacao("Musica 3 / 3", "Ode a Alegria", 2500);
    if (!veioDoWifi) Serial.println(F("Musica salva na EEPROM: 3 - Ode a Alegria (Beethoven)"));
  }

  if (!tocandoMusica) {
    tocarEfeito(SOM_PARADA_SCAN);
  }
}

void tocarEfeito(EfeitoSonoro efeito) {
  if (volumeBuzzer == 0 && efeito != SOM_SENHA_OK && efeito != SOM_TRAVA_MANUT) {
    return;
  }
  tocandoMusica = false;
  somAtivo = efeito;
  passoSom = 0;
  timerSom = millis();
  duracaoNota = 0;
}

void pararMusicaElevador() {
  if (tocandoMusica) {
    tocandoMusica = false;
    pararTom();
  }
}

void atualizaBuzzer() {
  unsigned long agora = millis();

  if (estadoAtual == ST_EMERGENCIA_FOGO) {
    tocandoMusica = false;
    if ((agora / 250) % 2 == 0) tocarTom(1850, true);
    else tocarTom(1250, true);
    return;
  }

  if (estadoAtual == ST_MANUTENCAO) {
    tocandoMusica = false;
    if ((agora % 2500) < 180) tocarTom(880, true);
    else pararTom();
    return;
  }

  if (somAtivo != SOM_NENHUM) {
    if (agora - timerSom < duracaoNota) return;
    timerSom = agora;

    switch (somAtivo) {
      case SOM_BOOT:
        if (passoSom == 0)      { tocarTom(784);  duracaoNota = 90;  passoSom++; }
        else if (passoSom == 1) { tocarTom(988);  duracaoNota = 90;  passoSom++; }
        else if (passoSom == 2) { tocarTom(1175); duracaoNota = 90;  passoSom++; }
        else if (passoSom == 3) { tocarTom(1568); duracaoNota = 200; passoSom++; }
        else                    { pararTom(); somAtivo = SOM_NENHUM; }
        break;

      case SOM_BOTAO:
        if (passoSom == 0)      { tocarTom(1319); duracaoNota = 45; passoSom++; }
        else                    { pararTom(); somAtivo = SOM_NENHUM; }
        break;

      case SOM_PARADA_SCAN:
        if (passoSom == 0)      { tocarTom(1047); duracaoNota = 65; passoSom++; }
        else if (passoSom == 1) { tocarTom(1397); duracaoNota = 95; passoSom++; }
        else                    { pararTom(); somAtivo = SOM_NENHUM; }
        break;

      case SOM_CHEGADA:
        if (passoSom == 0)      { tocarTom(988); duracaoNota = 260; passoSom++; }
        else if (passoSom == 1) { pararTom();    duracaoNota = 40;  passoSom++; }
        else if (passoSom == 2) { tocarTom(784); duracaoNota = 520; passoSom++; }
        else                    { pararTom(); somAtivo = SOM_NENHUM; }
        break;

      case SOM_SENHA_OK:
        if (passoSom == 0)      { tocarTom(784, true);  duracaoNota = 80;  passoSom++; }
        else if (passoSom == 1) { tocarTom(1047, true); duracaoNota = 80;  passoSom++; }
        else if (passoSom == 2) { tocarTom(1568, true); duracaoNota = 220; passoSom++; }
        else                    { pararTom(); somAtivo = SOM_NENHUM; }
        break;

      case SOM_TRAVA_MANUT:
        if (passoSom == 0)      { tocarTom(784, true); duracaoNota = 120; passoSom++; }
        else if (passoSom == 1) { tocarTom(587, true); duracaoNota = 200; passoSom++; }
        else                    { pararTom(); somAtivo = SOM_NENHUM; }
        break;

      case SOM_ERRO_CMD:
        if (passoSom == 0)      { tocarTom(440); duracaoNota = 160; passoSom++; }
        else                    { pararTom(); somAtivo = SOM_NENHUM; }
        break;

      default:
        pararTom();
        somAtivo = SOM_NENHUM;
        break;
    }
    return;
  }

  if (estadoAtual == ST_MOVIMENTO && volumeBuzzer > 0) {
    if (!tocandoMusica) {
      tocandoMusica = true;
      timerMusica = agora;
      duracaoMusica = 0;
    }

    uint16_t freqAtual = 0, tempoAtual = 200;
    uint8_t totalNotas = TOTAL_NOTAS_M1;

    if (musicaSelecionada == 1) {
      totalNotas = TOTAL_NOTAS_M1;
      if (indiceNotaMusica >= totalNotas) indiceNotaMusica = 0;
      freqAtual  = pgm_read_word(&MUSICA1_NOTAS[indiceNotaMusica]);
      tempoAtual = pgm_read_word(&MUSICA1_TEMPOS[indiceNotaMusica]);
    } else if (musicaSelecionada == 2) {
      totalNotas = TOTAL_NOTAS_M2;
      if (indiceNotaMusica >= totalNotas) indiceNotaMusica = 0;
      freqAtual  = pgm_read_word(&MUSICA2_NOTAS[indiceNotaMusica]);
      tempoAtual = pgm_read_word(&MUSICA2_TEMPOS[indiceNotaMusica]);
    } else {
      totalNotas = TOTAL_NOTAS_M3;
      if (indiceNotaMusica >= totalNotas) indiceNotaMusica = 0;
      freqAtual  = pgm_read_word(&MUSICA3_NOTAS[indiceNotaMusica]);
      tempoAtual = pgm_read_word(&MUSICA3_TEMPOS[indiceNotaMusica]);
    }

    if (duracaoMusica > 45 && (agora - timerMusica >= duracaoMusica - 22)) {
      pararTom();
    }

    if (agora - timerMusica >= duracaoMusica) {
      timerMusica = agora;

      if (freqAtual > 0) tocarTom(freqAtual);
      else pararTom();

      duracaoMusica = tempoAtual;
      indiceNotaMusica++;
      if (indiceNotaMusica >= totalNotas) {
        indiceNotaMusica = 0;
      }
    }
  } else {
    pararMusicaElevador();
  }
}

// ==============================================================================
// 9. FUNÇÕES DE SISTEMA E COMANDOS
// ==============================================================================
void registrarChamada(int8_t andarChamado) {
  acordarDisplay();
  timerOciosidade = millis();
  viagemRetornoAuto = false;

  if (andarChamado < 0 || andarChamado > 3) return;
  if (chamadas[andarChamado]) return;

  chamadas[andarChamado] = true;
  bool paradaNoCaminho = false;

  if (estadoAtual == ST_MOVIMENTO) {
    if (direcao == 1 && andarChamado > andarAtual && andarChamado < destinoAtual) {
      paradaNoCaminho = true;
    } else if (direcao == -1 && andarChamado < andarAtual && andarChamado > destinoAtual) {
      paradaNoCaminho = true;
    }

    if (paradaNoCaminho) {
      tocarEfeito(SOM_PARADA_SCAN);
      if (andarChamado == 0)      exibeNotificacao("Parada solicit.", "No Terreo", 3500);
      else if (andarChamado == 1) exibeNotificacao("Parada solicit.", "No 1o andar", 3500);
      else if (andarChamado == 2) exibeNotificacao("Parada solicit.", "No 2o andar", 3500);
      return;
    }
  }

  tocarEfeito(SOM_BOTAO);
}

void leituraBotoes() { // Corrigido de lecturaBotoes para leituraBotoes
  btnT.button_loop(); btn1.button_loop(); 
  btn2.button_loop(); btn3.button_loop();

  if (btnT.pressed() || btn1.pressed() || btn2.pressed() || btn3.pressed()) {
    acordarDisplay();
    timerOciosidade = millis();
  }

  if (estadoAtual != ST_EMERGENCIA_FOGO && estadoAtual != ST_MANUTENCAO && estadoAtual != ST_INICIALIZACAO) {
    if (btnT.pressed()) registrarChamada(0);
    if (btn1.pressed()) registrarChamada(1);
    if (btn2.pressed()) registrarChamada(2);
    if (btn3.pressed()) registrarChamada(3);
  }
}

void verificaSeguranca() {
  if (flagFogo && estadoAtual != ST_EMERGENCIA_FOGO) {
    acordarDisplay();
    pararMusicaElevador();
    for (int i = 0; i < 4; i++) chamadas[i] = false;
    direcao = 0;
    destinoAtual = 0;
    viagemRetornoAuto = false;
    motivoBloqueio = MOTIVO_FOGO;
    estadoAtual = ST_EMERGENCIA_FOGO;
    
    EEPROM.update(EEPROM_ADDR_BLOQUEIO, BLOQUEIO_FOGO);
    EEPROM.update(EEPROM_ADDR_MOTIVO, MOTIVO_FOGO);
    
    exibeDisplayOtimizado(FOGO, andarAtual < 0 ? 0 : andarAtual);
    Serial.println(F("ALERTA: FOGO DETECTADO! Estado salvo na EEPROM."));
  }
}

void pararMotor() {
  pwmAlvo = PARADO;
  pwmAtual = PARADO;
  if (servoMotor.attached()) {
    servoMotor.detach();
  }
}

void atualizaMotorRampa() {
  if (millis() - lastRampaTime >= INTERVALO_RAMPA) {
    lastRampaTime = millis();
    
    if (pwmAlvo != PARADO && !servoMotor.attached()) {
      pwmAtual = (pwmAlvo == VEL_UP) ? INICIO_RAMPA_UP : INICIO_RAMPA_DOWN;
      servoMotor.write(pwmAtual);
      servoMotor.attach(PIN_SERVO);
    }
    
    // Rampas de transição que respeitam o sentido de rotação invertido
    if (pwmAtual < pwmAlvo) pwmAtual++;
    else if (pwmAtual > pwmAlvo) pwmAtual--;
    
    if (servoMotor.attached()) {
      servoMotor.write(pwmAtual);
    }
    
    if (pwmAtual == PARADO && pwmAlvo == PARADO) {
      pararMotor();
    }
  }
}

// ==============================================================================
// 10. CONSOLE SERIAL (USB) E PONTE WI-FI (ESP-01)
// ==============================================================================
void executarComandoTexto(String cmd, bool veioDoWifi) {
  cmd.trim();
  if (cmd.length() == 0) return;
  acordarDisplay();
  timerOciosidade = millis();

  if (cmd == "colegio") {
    if (estadoAtual == ST_EMERGENCIA_FOGO || estadoAtual == ST_MANUTENCAO) {
      EstadoElevador estadoAnterior = estadoAtual;

      EEPROM.update(EEPROM_ADDR_BLOQUEIO, BLOQUEIO_NENHUM);
      EEPROM.update(EEPROM_ADDR_MOTIVO, MOTIVO_NENHUM);
      motivoBloqueio = MOTIVO_NENHUM;
      
      pararTom();
      tocarEfeito(SOM_SENHA_OK);

      flagFogo = false;
      direcao = 0;
      andarAtual = -1;
      destinoAtual = -1;
      viagemRetornoAuto = false;
      for (int i = 0; i < 4; i++) chamadas[i] = false;

      if (estadoAnterior == ST_EMERGENCIA_FOGO) {
        exibeNotificacao("Senha Aceita!", "Incendio Resolv.", 3500);
      } else {
        exibeNotificacao("Senha Aceita!", "Manutencao OK!", 3500);
      }

      if (digitalRead(sensorAndar[0]) == HIGH) {
        andarAtual = 0;
        pararMotor();
        estadoAtual = ST_PARADO;
        timerOciosidade = millis();
        exibeDisplayOtimizado(PARADO, 0);
        if (!veioDoWifi) Serial.println(F("SENHA ACEITA. Sistema pronto no Terreo."));
      } else {
        pararMotor();
        pwmAlvo = VEL_DOWN;
        estadoAtual = ST_INICIALIZACAO;
        exibeDisplayOtimizado(DESCENDO, 0);
        if (!veioDoWifi) Serial.println(F("SENHA ACEITA. Retornando ao Terreo..."));
      }
    } else {
      tocarEfeito(SOM_ERRO_CMD);
      if (!veioDoWifi) Serial.println(F("O sistema ja esta desbloqueado."));
    }
  }
  // --- CONTROLES DE VOLUME ---
  else if (cmd == "vol+" || cmd == "VOL+" || cmd == "+") {
    definirVolume(volumeBuzzer + 1, veioDoWifi);
  }
  else if (cmd == "vol-" || cmd == "VOL-" || cmd == "-") {
    definirVolume(volumeBuzzer - 1, veioDoWifi);
  }
  else if (cmd.startsWith("vol ") || cmd.startsWith("VOL ")) {
    int v = cmd.substring(4).toInt();
    definirVolume(v, veioDoWifi);
  }
  else if (cmd == "mudo" || cmd == "MUDO") {
    if (volumeBuzzer > 0) {
      volumeAnteriorMudo = volumeBuzzer;
      definirVolume(0, veioDoWifi);
    } else {
      definirVolume(volumeAnteriorMudo > 0 ? volumeAnteriorMudo : 4, veioDoWifi);
    }
  }
  // --- TROCA DE MÚSICAS (1, 2, 3) ---
  else if (cmd == "musica" || cmd == "MUSICA" || cmd == "trocar" || cmd == "next") {
    uint8_t prox = (musicaSelecionada >= 3) ? 1 : musicaSelecionada + 1;
    selecionarMusica(prox, veioDoWifi);
  }
  else if (cmd == "musica 1" || cmd == "m1") {
    selecionarMusica(1, veioDoWifi);
  }
  else if (cmd == "musica 2" || cmd == "m2") {
    selecionarMusica(2, veioDoWifi);
  }
  else if (cmd == "musica 3" || cmd == "m3") {
    selecionarMusica(3, veioDoWifi);
  }
  // --- HOMING AUTOMÁTICO & ODÔMETRO ---
  else if (cmd == "homing" || cmd == "HOMING") {
    homingAutomaticoAtivo = !homingAutomaticoAtivo;
    timerOciosidade = millis();
    tocarEfeito(SOM_BOTAO);
    exibeNotificacao("Retorno Terreo", homingAutomaticoAtivo ? "ATIVADO (1m30s)" : "DESATIVADO", 2500);
    if (!veioDoWifi) {
      Serial.print(F("Homing automatico por ociosidade: "));
      Serial.println(homingAutomaticoAtivo ? F("ATIVADO") : F("DESATIVADO"));
    }
  }
  else if (cmd == "zerar" || cmd == "ZERAR") {
    totalViagens = 0;
    EEPROM.put(EEPROM_ADDR_VIAGENS, totalViagens);
    tocarEfeito(SOM_PARADA_SCAN);
    exibeNotificacao("Odometro EEPROM", "Viagens: 0", 2500);
    if (!veioDoWifi) Serial.println(F("Contador historico de viagens zerado na EEPROM."));
  }
  // --- MANUTENÇÃO E STATUS ---
  else if (cmd == "manut" || cmd == "MANUT") {
    if (estadoAtual != ST_EMERGENCIA_FOGO && estadoAtual != ST_MANUTENCAO) {
      pararMotor();
      pararMusicaElevador();
      for (int i = 0; i < 4; i++) chamadas[i] = false;
      viagemRetornoAuto = false;
      motivoBloqueio = MOTIVO_MANUAL_WEB;
      estadoAtual = ST_MANUTENCAO;
      EEPROM.update(EEPROM_ADDR_BLOQUEIO, BLOQUEIO_MANUTENCAO);
      EEPROM.update(EEPROM_ADDR_MOTIVO, MOTIVO_MANUAL_WEB);
      tocarEfeito(SOM_TRAVA_MANUT);
      exibeDisplayOtimizado(MANUTENCAO_ERRO, andarAtual < 0 ? 0 : andarAtual);
      if (!veioDoWifi) Serial.println(F("Sistema travado manualmente para MANUTENCAO."));
    }
  }
  else if (cmd == "status" || cmd == "STATUS") {
    if (!veioDoWifi) imprimirTelemetria();
  }
  else if (cmd == "0" || cmd == "1" || cmd == "2" || cmd == "3") {
    if (estadoAtual == ST_EMERGENCIA_FOGO || estadoAtual == ST_MANUTENCAO || estadoAtual == ST_INICIALIZACAO) {
      tocarEfeito(SOM_ERRO_CMD);
      if (!veioDoWifi) Serial.println(F("Comando recusado: Elevador bloqueado ou inicializando."));
    } else {
      registrarChamada(cmd.toInt());
    }
  }
}

void processaConsoleSerial() {
  if (Serial.available() > 0) {
    executarComandoTexto(Serial.readStringUntil('\n'), false);
  }
}

void processaSerialESP() {
  if (espSerial.available() > 0) {
    executarComandoTexto(espSerial.readStringUntil('\n'), true);
  }
}

void enviaTelemetriaESP() {
  if (tocandoMusica) return;

  if (millis() - timerTelemetriaEsp >= 500) {
    timerTelemetriaEsp = millis();
    espSerial.print(F("STAT:"));
    espSerial.print((int)estadoAtual);
    espSerial.print(',');
    espSerial.print(andarAtual);
    espSerial.print(',');
    espSerial.print(direcao);
    espSerial.print(',');
    espSerial.print(chamadas[0] ? 1 : 0);
    espSerial.print(chamadas[1] ? 1 : 0);
    espSerial.print(chamadas[2] ? 1 : 0);
    espSerial.print(chamadas[3] ? 1 : 0);
    espSerial.print(',');
    espSerial.print(volumeBuzzer);
    espSerial.print(',');
    espSerial.print((int)motivoBloqueio);
    espSerial.print(',');
    espSerial.print(totalViagens);
    espSerial.print(',');
    espSerial.println(musicaSelecionada);
  }
}

void imprimirTelemetria() {
  Serial.println(F("\n--- TELEMETRIA PROSAMI ---"));
  Serial.print(F("Estado FSM: ")); Serial.println(estadoAtual);
  Serial.print(F("Andar Atual: ")); Serial.println(andarAtual);
  Serial.print(F("Viagens (EEPROM): ")); Serial.println(totalViagens);
  Serial.print(F("Volume (EEPROM): ")); Serial.print(volumeBuzzer); Serial.println(F("/5"));
  Serial.print(F("Musica (EEPROM): ")); Serial.println(musicaSelecionada);
  Serial.print(F("Homing 1m30s: ")); Serial.println(homingAutomaticoAtivo ? F("ATIVO") : F("OFF"));
  Serial.print(F("Motivo Bloqueio: ")); Serial.println(motivoBloqueio);
  Serial.println(F("-------------------------------\n"));
}

// ==============================================================================
// 11. LÓGICA PRINCIPAL (FSM)
// ==============================================================================
void maquinaDeEstados() {
  switch (estadoAtual) {
    
    case ST_INICIALIZACAO:
      if (digitalRead(sensorAndar[0]) == HIGH) {
        andarAtual = 0;
        direcao = 0;
        pararMotor();
        tocarEfeito(SOM_CHEGADA);
        timerOciosidade = millis();
        estadoAtual = ST_PARADO;
        exibeDisplayOtimizado(PARADO, andarAtual);
      }
      break;

    case ST_PARADO: {
      int proxDestino = -1;

      if (direcao >= 0) { 
        for (int i = andarAtual + 1; i <= 3; i++) {
          if (chamadas[i]) { proxDestino = i; direcao = 1; break; }
        }
      }
      if (proxDestino == -1) { 
        for (int i = andarAtual - 1; i >= 0; i--) {
          if (chamadas[i]) { proxDestino = i; direcao = -1; break; }
        }
      }
      if (proxDestino == -1 && direcao != 0) { 
        direcao = (direcao == 1) ? -1 : 1;
      }

      if (proxDestino != -1) {
        destinoAtual = proxDestino;
        if (direcao == 1) {
          for (int i = 3; i > proxDestino; i--) {
            if (chamadas[i]) { destinoAtual = i; break; }
          }
          pwmAlvo = VEL_UP;
          exibeDisplayOtimizado(SUBINDO, destinoAtual);
        } else {
          for (int i = 0; i < proxDestino; i++) {
            if (chamadas[i]) { destinoAtual = i; break; }
          }
          pwmAlvo = VEL_DOWN;
          exibeDisplayOtimizado(DESCENDO, destinoAtual);
        }
        timerTimeoutMecanico = millis(); 
        estadoAtual = ST_MOVIMENTO;
      } 
      else if (homingAutomaticoAtivo && andarAtual > 0 && (millis() - timerOciosidade >= TEMPO_OCIOSIDADE_TERREO)) {
        // Retorno automático ao Térreo após 1 min e 30s de ociosidade
        acordarDisplay();
        chamadas[0] = true;
        viagemRetornoAuto = true;
        exibeNotificacao("Modo Espera", "Voltando Terreo", 2500);
        Serial.println(F("[HOMING] 1m30s de ociosidade -> Retornando ao Terreo."));
      }
      break;
    }

    case ST_MOVIMENTO:
      if (millis() - timerTimeoutMecanico > TIMEOUT_FALHA) {
        pararMotor();
        pararMusicaElevador();
        for (int i = 0; i < 4; i++) chamadas[i] = false;
        viagemRetornoAuto = false;
        motivoBloqueio = MOTIVO_TIMEOUT;
        estadoAtual = ST_MANUTENCAO;
        
        EEPROM.update(EEPROM_ADDR_BLOQUEIO, BLOQUEIO_MANUTENCAO);
        EEPROM.update(EEPROM_ADDR_MOTIVO, MOTIVO_TIMEOUT);
        
        exibeDisplayOtimizado(MANUTENCAO_ERRO, andarAtual < 0 ? 0 : andarAtual);
        Serial.println(F("ERRO: TIMEOUT MECANICO (>10s)! Estado salvo na EEPROM."));
        break;
      }

      for (int i = 0; i <= 3; i++) {
        if (digitalRead(sensorAndar[i]) == HIGH) {
          if (i != andarAtual) { 
            andarAtual = i;
            timerTimeoutMecanico = millis(); 
            
            if (chamadas[i]) {
              pararMusicaElevador();
              timerEstado = millis();
              estadoAtual = ST_ALINHAMENTO;
              pararMotor();
            }
          }
        }
      }
      break;

    case ST_ALINHAMENTO:
      if (millis() - timerEstado >= delayAlinhamento[andarAtual]) {
        chamadas[andarAtual] = false; 

        if (!viagemRetornoAuto) {
          totalViagens++;
          EEPROM.put(EEPROM_ADDR_VIAGENS, totalViagens);
        }
        viagemRetornoAuto = false;

        timerEstado = millis();
        tocarEfeito(SOM_CHEGADA);
        exibeDisplayOtimizado(PARADO, andarAtual);
        estadoAtual = ST_PORTA_ABERTA;
      }
      break;

    case ST_PORTA_ABERTA:
      if (millis() - timerEstado >= TEMPO_PORTA_ABERTA) {
        timerOciosidade = millis();
        estadoAtual = ST_PARADO; 
      }
      break;

    case ST_EMERGENCIA_FOGO:
      if (digitalRead(sensorAndar[0]) == HIGH) {
        andarAtual = 0;
        pararMotor();
      } else {
        pwmAlvo = VEL_FOGO; 
      }
      break;

    case ST_MANUTENCAO:
      pararMotor();
      break;
  }
}