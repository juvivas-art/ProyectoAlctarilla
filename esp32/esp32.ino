
#include <WiFi.h>
#include <Wire.h>
#include <RTClib.h>

// ==================================================
// CONFIGURACION WIFI
// ==================================================

const char* nombreRed = "ESP32PROYECTO";
const char* contrasena = "123456789";

WiFiServer servidor(5000);
WiFiClient cliente;

// ==================================================
// COMUNICACION CON ARDUINO
// ==================================================

#define RX2 16
#define TX2 17

// ==================================================
// RELOJ DS3231
// ==================================================

RTC_DS3231 rtc;

#define SDA_RTC 25
#define SCL_RTC 26

bool relojDisponible = false;

// ==================================================
// SENSORES DE CAUDAL
// ==================================================

#define CAUDAL1 18
#define CAUDAL2 19
#define CAUDAL3 21
#define CAUDAL4 22

const float PULSOS_POR_LITRO = 5880.0;

// Contadores de pulsos
volatile uint32_t pulsos1 = 0;
volatile uint32_t pulsos2 = 0;
volatile uint32_t pulsos3 = 0;
volatile uint32_t pulsos4 = 0;

portMUX_TYPE muxPulsos = portMUX_INITIALIZER_UNLOCKED;

// Caudales en litros por minuto
float caudal1 = 0;
float caudal2 = 0;
float caudal3 = 0;
float caudal4 = 0;

// Diferencias porcentuales
float diferencia1 = 0;
float diferencia2 = 0;

// ==================================================
// NIVELES RECIBIDOS DEL ARDUINO
// ==================================================

float nivelRedis = 0;
float nivelPozo = 0;

// ==================================================
// ESTADO DE LAS BOMBAS EN MODO MANUAL
// ==================================================

bool modoManual = false;

bool bombas[4] = {
  false, false, false, false
};

// ==================================================
// ALERTAS
// ==================================================

int alerta = 0;

// ==================================================
// TIEMPOS
// ==================================================

unsigned long tiempoCaudal = 0;
unsigned long tiempoEnvio = 0;

const unsigned long INTERVALO_CAUDAL = 1000;
const unsigned long INTERVALO_ENVIO = 1000;

// ==================================================
// RECEPCION DE DATOS DEL ARDUINO
// ==================================================

String lineaArduino = "";

// ==================================================
// INTERRUPCIONES DE CAUDAL
// ==================================================

void IRAM_ATTR contar1() {
  portENTER_CRITICAL_ISR(&muxPulsos);
  pulsos1++;
  portEXIT_CRITICAL_ISR(&muxPulsos);
}

void IRAM_ATTR contar2() {
  portENTER_CRITICAL_ISR(&muxPulsos);
  pulsos2++;
  portEXIT_CRITICAL_ISR(&muxPulsos);
}

void IRAM_ATTR contar3() {
  portENTER_CRITICAL_ISR(&muxPulsos);
  pulsos3++;
  portEXIT_CRITICAL_ISR(&muxPulsos);
}

void IRAM_ATTR contar4() {
  portENTER_CRITICAL_ISR(&muxPulsos);
  pulsos4++;
  portEXIT_CRITICAL_ISR(&muxPulsos);
}

// ==================================================
// CALCULAR CAUDALES
// ==================================================

void calcularCaudales() {

  unsigned long ahora = millis();

  if (ahora - tiempoCaudal >= INTERVALO_CAUDAL) {

    float segundos = (ahora - tiempoCaudal) / 1000.0;

    tiempoCaudal = ahora;

    uint32_t p1, p2, p3, p4;

    portENTER_CRITICAL(&muxPulsos);

    p1 = pulsos1;
    p2 = pulsos2;
    p3 = pulsos3;
    p4 = pulsos4;

    pulsos1 = 0;
    pulsos2 = 0;
    pulsos3 = 0;
    pulsos4 = 0;

    portEXIT_CRITICAL(&muxPulsos);

    caudal1 = (p1 * 60.0) /
              (PULSOS_POR_LITRO * segundos);

    caudal2 = (p2 * 60.0) /
              (PULSOS_POR_LITRO * segundos);

    caudal3 = (p3 * 60.0) /
              (PULSOS_POR_LITRO * segundos);

    caudal4 = (p4 * 60.0) /
              (PULSOS_POR_LITRO * segundos);
  }
}

// ==================================================
// CALCULAR DIFERENCIAS
// ==================================================

float calcularDiferencia(float a, float b) {

  float mayor = max(a, b);

  if (mayor <= 0.001) {
    return 0;
  }

  return (abs(a - b) / mayor) * 100.0;
}

void calcularDiferencias() {

  diferencia1 = calcularDiferencia(
    caudal1, caudal2
  );

  diferencia2 = calcularDiferencia(
    caudal3, caudal4
  );
}

// ==================================================
// CALCULAR ALERTAS
// ==================================================

void calcularAlertas() {

  bool alertaCaudal =
    (diferencia1 >= 80.0 || diferencia2 >= 90.0);

  bool alertaPozo = (nivelPozo <= 3.0);

  alerta = 0;

  if (alertaCaudal) {
    alerta += 1;
  }

  if (alertaPozo) {
    alerta += 2;
  }
}

// ==================================================
// LEER HORA DEL DS3231
// ==================================================

String obtenerHora() {

  if (!relojDisponible) {
    return "00:00:00";
  }

  DateTime ahora = rtc.now();

  char hora[9];

  sprintf(
    hora,
    "%02d:%02d:%02d",
    ahora.hour(),
    ahora.minute(),
    ahora.second()
  );

  return String(hora);
}

// ==================================================
// LEER DATOS DEL ARDUINO
// ==================================================

void leerArduino() {

  while (Serial2.available()) {

    char caracter = Serial2.read();

    if (caracter == '\n') {

      int coma = lineaArduino.indexOf(',');

      if (coma > 0) {

        float redis = lineaArduino.substring(
          0, coma
        ).toFloat();

        float pozo = lineaArduino.substring(
          coma + 1
        ).toFloat();

        // Ignorar lecturas inválidas
        if (redis > 0) {
          nivelRedis = redis;
        }

        if (pozo > 0) {
          nivelPozo = pozo;
        }
      }

      lineaArduino = "";
    }

    else if (caracter != '\r') {

      if (lineaArduino.length() < 40) {
        lineaArduino += caracter;
      }
      else {
        lineaArduino = "";
      }
    }
  }
}

// ==================================================
// ENVIAR CSV A WINDOWS
// ==================================================

void enviarDatosWindows() {

  if (!cliente || !cliente.connected()) {
    return;
  }

  unsigned long ahora = millis();

  if (ahora - tiempoEnvio >= INTERVALO_ENVIO) {

    tiempoEnvio = ahora;

    calcularDiferencias();
    calcularAlertas();

    String datos = "";

    datos += obtenerHora() + ",";

    datos += String(caudal1, 2) + ",";
    datos += String(caudal2, 2) + ",";

    datos += String(nivelRedis, 2) + ",";
    datos += String(nivelPozo, 2) + ",";

    datos += String(caudal3, 2) + ",";
    datos += String(caudal4, 2) + ",";

    datos += String(diferencia1, 2) + ",";
    datos += String(diferencia2, 2) + ",";

    datos += String(alerta);

    cliente.println(datos);
  }
}

// ==================================================
// TRADUCIR COMANDOS DE WINDOWS
// ==================================================

void procesarComando(String comando) {

  comando.trim();

  // ----------------------------------------------
  // REBALSE
  // ----------------------------------------------

  if (comando == "REBALSE") {

    Serial2.write('1');

    modoManual = false;

    for (int i = 0; i < 4; i++) {
      bombas[i] = false;
    }
  }

  // ----------------------------------------------
  // FUGA
  // ----------------------------------------------

  else if (comando == "FUGA") {

    Serial2.write('2');

    modoManual = false;

    for (int i = 0; i < 4; i++) {
      bombas[i] = false;
    }
  }

  // ----------------------------------------------
  // CONTROL MANUAL
  // ----------------------------------------------

  else if (comando == "MANUAL") {

    Serial2.write('3');

    modoManual = true;

    for (int i = 0; i < 4; i++) {
      bombas[i] = false;
    }
  }

  // ----------------------------------------------
  // BOMBA 1
  // ----------------------------------------------

  else if (comando == "BOMBA_1_ON" && modoManual) {

    if (!bombas[0]) {
      Serial2.write('4');
      bombas[0] = true;
    }
  }

  else if (comando == "BOMBA_1_OFF" && modoManual) {

    if (bombas[0]) {
      Serial2.write('4');
      bombas[0] = false;
    }
  }

  // ----------------------------------------------
  // BOMBA 2
  // ----------------------------------------------

  else if (comando == "BOMBA_2_ON" && modoManual) {

    if (!bombas[1]) {
      Serial2.write('5');
      bombas[1] = true;
    }
  }

  else if (comando == "BOMBA_2_OFF" && modoManual) {

    if (bombas[1]) {
      Serial2.write('5');
      bombas[1] = false;
    }
  }

  // ----------------------------------------------
  // BOMBA 3
  // ----------------------------------------------

  else if (comando == "BOMBA_3_ON" && modoManual) {

    if (!bombas[2]) {
      Serial2.write('6');
      bombas[2] = true;
    }
  }

  else if (comando == "BOMBA_3_OFF" && modoManual) {

    if (bombas[2]) {
      Serial2.write('6');
      bombas[2] = false;
    }
  }

  // ----------------------------------------------
  // BOMBA 4
  // ----------------------------------------------

  else if (comando == "BOMBA_4_ON" && modoManual) {

    if (!bombas[3]) {
      Serial2.write('7');
      bombas[3] = true;
    }
  }

  else if (comando == "BOMBA_4_OFF" && modoManual) {

    if (bombas[3]) {
      Serial2.write('7');
      bombas[3] = false;
    }
  }

  // ----------------------------------------------
  // SALIR DEL CASO
  // ----------------------------------------------

  else if (comando == "SALIR_CASO") {

    Serial2.write('0');

    modoManual = false;

    for (int i = 0; i < 4; i++) {
      bombas[i] = false;
    }
  }
}

// ==================================================
// RECIBIR COMANDOS DE WINDOWS
// ==================================================

void recibirComandosWindows() {

  if (!cliente || !cliente.connected()) {

    WiFiClient nuevoCliente = servidor.available();

    if (nuevoCliente) {
      cliente = nuevoCliente;
    }
  }

  if (cliente && cliente.connected()) {

    static String comando = "";

    while (cliente.available()) {

      char caracter = cliente.read();

      if (caracter == '\n') {

        procesarComando(comando);

        comando = "";
      }

      else if (caracter != '\r') {

        if (comando.length() < 80) {
          comando += caracter;
        }
        else {
          comando = "";
        }
      }
    }
  }
}

// ==================================================
// SETUP
// ==================================================

void setup() {

  Serial.begin(115200);

  // UART ESP32 - ARDUINO
  Serial2.begin(9600, SERIAL_8N1, RX2, TX2);

  // I2C DS3231
  Wire.begin(SDA_RTC, SCL_RTC);

  relojDisponible = rtc.begin();

  if (relojDisponible && rtc.lostPower()) {
    rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
  }

  // Sensores de caudal
  pinMode(CAUDAL1, INPUT);
  pinMode(CAUDAL2, INPUT);
  pinMode(CAUDAL3, INPUT);
  pinMode(CAUDAL4, INPUT);

  attachInterrupt(
    digitalPinToInterrupt(CAUDAL1),
    contar1,
    RISING
  );

  attachInterrupt(
    digitalPinToInterrupt(CAUDAL2),
    contar2,
    RISING
  );

  attachInterrupt(
    digitalPinToInterrupt(CAUDAL3),
    contar3,
    RISING
  );

  attachInterrupt(
    digitalPinToInterrupt(CAUDAL4),
    contar4,
    RISING
  );

  // Crear red Wi-Fi
  WiFi.mode(WIFI_AP);

  WiFi.softAP(
    nombreRed,
    contrasena
  );

  servidor.begin();

  Serial.println("Sistema ESP32 iniciado");

  Serial.print("IP: ");
  Serial.println(WiFi.softAPIP());

  Serial.println("Puerto TCP: 5000");
}

// ==================================================
// LOOP
// ==================================================

void loop() {

  recibirComandosWindows();

  leerArduino();

  calcularCaudales();

  enviarDatosWindows();
}
