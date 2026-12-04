// DEFINIÇÕES
#define DESCENDO        0
#define PARADO          1
#define SUBINDO         2
#define FOGO            4
#define MANUTENCAO_ERRO 5

void exibeDisplayOtimizado(byte mensagem, byte andar);
void exibeNotificacao(const char* linha1, const char* linha2, unsigned long duracao);
void atualizaDisplayGerenciamento();
void acordarDisplay();
void desenhaSetas(byte mensagem);
void setaPraCima(byte coluna);
void setaPraBaixo(byte coluna);

LiquidCrystal_I2C lcd(0x27, 16, 2);

byte PontaCE[8] = { B00001, B00011, B00111, B01111, B11111, B00011, B00011, B00011 };
byte PontaCD[8] = { B10000, B11000, B11100, B11110, B11111, B11000, B11000, B11000 };
byte PontaBE[8] = { B00011, B00011, B00011, B11111, B01111, B00111, B00011, B00001 };
byte PontaBD[8] = { B11000, B11000, B11000, B11111, B11110, B11100, B11000, B10000 };
byte CorpoE[8]  = { B00011, B00011, B00011, B00011, B00011, B00011, B00011, B00011 };
byte CorpoD[8]  = { B11000, B11000, B11000, B11000, B11000, B11000, B11000, B11000 };

byte ultimoEstadoDisplay = 255; 
byte ultimoAndarDisplay  = 255;

// Controle de notificações temporárias e economia de energia (30s)
bool exibindoNotificacao          = false;
unsigned long timerNotificacao    = 0;
unsigned long duracaoNotif        = 0;

bool backlightLigado              = true;
unsigned long timerAtividadeLCD   = 0;
const unsigned long TEMPO_STANDBY_LCD = 30000; // 30 segundos

void configuraDisplay() {
  lcd.init();
  lcd.backlight();
  backlightLigado = true;
  timerAtividadeLCD = millis();

  lcd.createChar(1, PontaCE);
  lcd.createChar(2, PontaCD);
  lcd.createChar(3, PontaBE);
  lcd.createChar(4, PontaBD);
  lcd.createChar(5, CorpoE);
  lcd.createChar(6, CorpoD);  
  
  lcd.setCursor(2, 0);
  lcd.print("Prosami 2026");
  lcd.setCursor(2, 1);
  lcd.print("C.Sao Miguel");
  
  delay(3000); 
  lcd.clear();
}

void acordarDisplay() {
  timerAtividadeLCD = millis();
  if (!backlightLigado) {
    lcd.backlight();
    backlightLigado = true;
  }
}

void exibeNotificacao(const char* linha1, const char* linha2, unsigned long duracao) {
  acordarDisplay();
  exibindoNotificacao = true;
  timerNotificacao = millis();
  duracaoNotif = duracao;

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(linha1);
  lcd.setCursor(0, 1);
  lcd.print(linha2);
}

void atualizaDisplayGerenciamento() {
  unsigned long agora = millis();

  // 1. Restaura a tela normal após o tempo de notificação temporária
  if (exibindoNotificacao && (agora - timerNotificacao >= duracaoNotif)) {
    exibindoNotificacao = false;
    byte estadoRestaurar = ultimoEstadoDisplay;
    byte andarRestaurar  = ultimoAndarDisplay;
    
    ultimoEstadoDisplay = 255;
    if (estadoRestaurar != 255) {
      exibeDisplayOtimizado(estadoRestaurar, andarRestaurar);
    }
  }

  // 2. Economia de energia: apaga luz de fundo após 30s parado (exceto em emergências)
  if (backlightLigado && ultimoEstadoDisplay == PARADO && !exibindoNotificacao) {
    if (agora - timerAtividadeLCD >= TEMPO_STANDBY_LCD) {
      lcd.noBacklight();
      backlightLigado = false;
    }
  }
}

void exibeDisplayOtimizado(byte mensagem, byte andar) {
  acordarDisplay();

  if (mensagem == FOGO || mensagem == MANUTENCAO_ERRO) {
    exibindoNotificacao = false;
  }

  if (exibindoNotificacao) {
    ultimoEstadoDisplay = mensagem;
    ultimoAndarDisplay = andar;
    return;
  }

  if (mensagem == ultimoEstadoDisplay && andar == ultimoAndarDisplay) return;
  
  ultimoEstadoDisplay = mensagem;
  ultimoAndarDisplay = andar;
  
  lcd.clear();
  
  switch (mensagem) {
    case DESCENDO:
      lcd.setCursor(0, 0); lcd.print("Descendo");
      desenhaSetas(DESCENDO);
      lcd.setCursor(0, 1); lcd.print("Destino: ");
      if (andar == 0) lcd.print("T"); else lcd.print(andar);
      break;
      
    case PARADO:
      lcd.setCursor(0, 0); lcd.print("Elevador parado");
      lcd.setCursor(0, 1); lcd.print("Andar atual: ");
      if (andar == 0) lcd.print("T"); else lcd.print(andar);
      break;
      
    case SUBINDO:
      lcd.setCursor(0, 0); lcd.print("Subindo");
      desenhaSetas(SUBINDO);
      lcd.setCursor(0, 1); lcd.print("Destino: ");
      if (andar == 0) lcd.print("T"); else lcd.print(andar);
      break;
      
    case FOGO:
      lcd.setCursor(0, 0); lcd.print("! INCENDIO !");
      desenhaSetas(DESCENDO);
      lcd.setCursor(0, 1); lcd.print("Evacuando..");
      break;

    case MANUTENCAO_ERRO:
      lcd.setCursor(0, 0); lcd.print("FALHA MECANICA");
      lcd.setCursor(0, 1); lcd.print("SISTEMA TRAVADO");
      break;
  }
}

void desenhaSetas(byte mensagem) {
  if (mensagem == SUBINDO) setaPraCima(14);
  else setaPraBaixo(14);
}

void setaPraCima(byte coluna) {
  lcd.setCursor(coluna, 0); lcd.write(1);
  lcd.setCursor(coluna+1, 0); lcd.write(2);
  lcd.setCursor(coluna, 1); lcd.write(5);
  lcd.setCursor(coluna+1, 1); lcd.write(6);
}

void setaPraBaixo(byte coluna) {
  lcd.setCursor(coluna, 1); lcd.write(3);
  lcd.setCursor(coluna+1, 1); lcd.write(4);
  lcd.setCursor(coluna, 0); lcd.write(5);
  lcd.setCursor(coluna+1, 0); lcd.write(6);
}