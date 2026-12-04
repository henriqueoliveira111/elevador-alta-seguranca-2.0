# 🏢 Elevador de Alta Segurança 2.0 — 1º Lugar PROSAMI 2026

Sistema embarcado completo de controle, automação e supervisão web (SCADA) para elevador de 4 andares, desenvolvido como projeto técnico no **Colégio São Miguel** (Passa Quatro – MG) e vencedor do **1º lugar na mostra científica PROSAMI 2026**.

---

## ⚙️ Arquitetura do Sistema

O projeto divide o processamento em módulos dedicados para garantir determinismo em tempo real e segurança operacional (*Fail-Safe*):

1. **Controlador Principal (Arduino UNO — C++):**
   - **Máquina de Estados Finitos (FSM):** Gerencia estados de operação (`PARADO`, `SUBINDO`, `DESCENDO`, `FOGO`, `MANUTENCAO_ERRO`).
   - **Algoritmo SCAN:** Otimiza o atendimento de chamadas internas e externas por direção de deslocamento.
   - **Controle de Tração (Soft-PWM):** Acionamento suave do servomotor com rampa de velocidade e compensação direcional (`VEL_UP = 45`, `VEL_DOWN = 135`, `VEL_FOGO = 140`).
   - **Síntese de Áudio DDS (Timer2 — Pino 8):** Geração de alertas sonoros e melodias clássicas sem bloquear o loop principal.
   - **Persistência em EEPROM:** Armazenamento de preferências (volume 0–5, trilha sonora), odômetro de viagens e estado de bloqueio após falha mecânica.
   - **Segurança Crítica:** Interrupção por hardware no **Pino 2** para sensor de incêndio (evacuação imediata ao térreo), retorno automático ao térreo após 1m30s de inatividade e travamento de segurança após timeout de 7 segundos em falha de sensor.

2. **Supervisão e Telemetria Wi-Fi (ESP-01S / ESP8266):**
   - Servidor web embarcado com painel **SCADA em tempo real** acessível via navegador (celular ou notebook).
   - Monitoramento de andar atual, estado do sistema, alertas de incêndio/manutenção e envio de comandos remotos via comunicação serial.

3. **Interface Local (Display LCD 16x2 I2C):**
   - Exibição dinâmica de status, animações de direção com caracteres customizados (2x2), notificações temporárias não-bloqueantes (`millis()`) e modo standby inteligente após 30 segundos.

---

## 🛠️ Hardware Utilizado

- **Microcontroladores:** Arduino UNO R3 + Módulo Wi-Fi ESP-01S (ESP8266)
- **Sensores:** Chaves magnéticas (*Reed Switches*) para posicionamento de andar e sensor de incêndio via interrupção externa
- **Atuadores:** Servomotor (alimentado por fonte dedicada de 5V) e Buzzer Passivo
- **Display:** LCD 16x2 com módulo I2C (`0x27`)

---

## 🚀 Como Executar

1. **Arduino UNO:** Abra `firmware_arduino/elevador2.0.ino` na Arduino IDE (mantendo `complemento2.h` na mesma pasta), selecione a placa **Arduino Uno** e faça o upload.
2. **ESP-01S:** Configure as credenciais Wi-Fi no código `firmware_esp01s/supervisorio_scada.ino` e grave no módulo utilizando um gravador USB-TTL.
3. **Display LCD:** Instale a biblioteca `LiquidCrystal_I2C` e carregue `display_lcd/display_i2c.ino` no módulo auxiliar.

---

## 👨‍💻 Autor
**Henrique Roldão de Oliveira**  
Técnico em Eletrônica — Colégio São Miguel (2026)  
[LinkedIn](https://www.linkedin.com/in/henrique-roldao-de-oliveira)
**Henrique Roldão de Oliveira**  
Técnico em Eletrônica — Colégio São Miguel (2026)  
[LinkedIn](https://www.linkedin.com/in/henrique-roldao-de-oliveira)
