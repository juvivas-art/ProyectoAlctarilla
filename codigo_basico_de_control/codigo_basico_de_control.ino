//Declaramos los componentes que van al arduino como constantes
//si un componente cambia de pin, cambiamos aqui y no todo el codigo

//bombas
const int rele = 2;
const int bombaRedistribucion = 3;
const int bombaCasa1 = 4;
const int bombaCasa2 = 5;

// Sensor redistribucion
const int trigRedis = 6;
const int echoRedis = 7;

// Sensor pozo inspeccion
const int trigPozo = 8;
const int echoPozo = 9;

// declaramos las variables que almacenaran las lecturas de distancia
float distanciaRedis = 0;
float distanciaPozo = 0;

// variables para disparar los sensores de distancia en los tiempos que recomienda el fabricante
unsigned long tiempoSensor = 0; //usamos unsigned long para evitar que el rango se quede corto
bool turnoSensor = false; 

// Estados booleanos que automatizan la simulacion de casos
bool redisBajo = false;
bool pozoBajo = false;
bool fugaActivada = false;

// booleanos que funcionaran como un swich on/off en el modo manual
bool estadoRele = false;
bool estadoRedis = false;
bool estadoCasa1 = false;
bool estadoCasa2 = false;

// variables que nos ayudan a tener el agua controlada para el caso rebalse
bool pausaRebalse = false;
unsigned long tiempoPausa = 0;

// Esta es la variable donde almacena el comando que le envia la esp32
char comando = '0'; //importante que este en '0' para que no quede vaya a quedar en algun otro caso
                    //arancando el programa

// TIEMPO DE ENVIO
unsigned long tiempoEnvio = 0;


// Funcion que interpreta al sensor hc sr04 y mide la distancia
float medirDistancia(int trig, int echo) {
                    //asi no condicionamos a una funcion por cada sensor
  digitalWrite(trig, LOW);
  delayMicroseconds(2); //funcion propia de arduino, funciona como delay pero mide en microsegundos
                        //espera dos microsegundos antes de disparar el triger
                        //esto nos garantiza que estamos en un low estable antes de disparar
  digitalWrite(trig, HIGH);
  delayMicroseconds(10);
  digitalWrite(trig, LOW);

  //pulseIn es una funcion de arduino tipica para saber cuanto dura un estado HIGH o LOW
  //se usa en sensores digitales que nos dan la informacion como onda cuadrada, es decir digital
  unsigned long duracion = pulseIn(echo, HIGH, 25000UL); //pulseIN(pin, estado a medir, tiempo de espera)
  //esta funcion pulseIn devuelve un valor unsigned long, de ahi la necesidad de declararlo asi
  //respecto al 25000 en Unsigned long es por la distancia maxima teorica que podria tardar una onda en regresar
  //si esa onda no llega en ese tiempo, ya no va a llegar, se acaba la espera y sigue el programa para no congelarse

  if (duracion == 0) {
    return 0; //caso base, si el echo no llego envia 0
  }

  return duracion * 0.0343 / 2; //si el echo llego calcula la distancia en cm. *0.0343 es por la velocidad del sonido
}

//COMENZAMOS A DECLARAR LOS CASOS O ESTADOS EN QUE DEBE ESTAR CADA CONJUNTO DE BOMBAS


//funcion base para tener todas las bombas off
void apagarBombas() {

  digitalWrite(rele, LOW);
  digitalWrite(bombaRedistribucion, LOW);
  digitalWrite(bombaCasa1, LOW);
  digitalWrite(bombaCasa2, LOW);
}


// funcion para que al salir en el menu de manual, los estados booleanos vuelvan a su posicion inicial
void reiniciarManual() {

  estadoRele = false;
  estadoRedis = false;
  estadoCasa1 = false;
  estadoCasa2 = false;
}

//en el void setup se configura el uso de pines y otros estados en que se prepara el arduino
void setup() {

  Serial.begin(9600); //le decimos que prepare la comunicacion serial y a 9600badius

  pinMode(rele, OUTPUT);
  pinMode(bombaRedistribucion, OUTPUT);
  pinMode(bombaCasa1, OUTPUT);
  pinMode(bombaCasa2, OUTPUT);

  pinMode(trigRedis, OUTPUT);
  pinMode(echoRedis, INPUT);

  pinMode(trigPozo, OUTPUT);
  pinMode(echoPozo, INPUT);

  apagarBombas(); //primer uso de la funcion apagarBombas, nos evita que queden flotando los pines
}


void loop() {

  // Para leer la informacion que le envie la esp32

  if (Serial.available() > 0) {
    //Serial.available mide la cantidad de bits en un int que le llegaron por el puerto serial
    //la idea es que si le llega informacion, habran bits y si hay informacion debera guardarla
    char nuevoComando = Serial.read(); //lee el char que le llego por serial y lo guarda en nuevoComando

    //MENU INTERACTIVO
    //si recibe un 3 guarda el 3 como comando, mas adelante se ve como eso hace que inicialice caso 3
    //es decir  modo manual
    if (nuevoComando == '3') {

      comando = '3';
      //al recibir un comando, asi como esta obligado a guardarlo, tambien a reiniciar el estado de las cosas
      reiniciarManual();
      apagarBombas();
    }

    // guarda el comando 0 y reinicia las cosas
    else if (nuevoComando == '0') {

      comando = '0';

      reiniciarManual();

      redisBajo = false;
      pozoBajo = false;
      fugaActivada = false;
      pausaRebalse = false;

      apagarBombas();
    }

    // inicia modo manual del menu interactivo

    else if (comando == '3') {

      if (nuevoComando == '4') {
        //esto fue una idea para hacer con codigo como si fuesen botones fisicos
        //si tengo el rele en off(false) y lo presiono, pasa a On(true), pero como?
        estadoRele = !estadoRele; //si presiono el boton (4) el estado es la negacion del que tenia 
        digitalWrite(rele, estadoRele);
      }

      else if (nuevoComando == '5') {

        estadoRedis = !estadoRedis; //la misma idea se repite con las demas bombas
        digitalWrite(bombaRedistribucion, estadoRedis);
      }
      //COMO ACLARACION: 
      //bomba rele comando 4
      //bomba redistribucion comando 5
      //bomba a casas 1 comando 6
      //bomba a casas 2 comando 7
      else if (nuevoComando == '6') {

        estadoCasa1 = !estadoCasa1;
        digitalWrite(bombaCasa1, estadoCasa1);
      }

      else if (nuevoComando == '7') {

        estadoCasa2 = !estadoCasa2;
        digitalWrite(bombaCasa2, estadoCasa2);
      }
    }

    // si el comando corresponde a algun caso automatizado, lo guarda y reinicia todo

    //ACLARACION: CASO REBALSE COMANDO 1, CASO FUGA COMANDO 2
    else if (nuevoComando == '1' || nuevoComando == '2') {

      comando = nuevoComando;

      redisBajo = false;
      pozoBajo = false;
      fugaActivada = false;
      pausaRebalse = false;

      reiniciarManual();
      apagarBombas();
    }
  }


  // ESTA PARTE ES IMPORTANTE PARA LEER LOS SENSORES CON LOS TIEMPOS QUE RECOMIENDA EL FABRICANTE
  //HC SR04

  float lecturaRedis = 0;
  float lecturaPozo = 0;

  if (millis() - tiempoSensor >= 60) {
    //millis mide el tiempo que transcurrio desde que el programa esta funcionando
    //ayuda en las acciones que se ejecutan descordinadas al void loop y asi el loop no se queda esperando
    //el momento que requiere nuestra accion (es decir no se queda congelado)

    tiempoSensor = millis(); //tiempoSensor toma el tiempo transcurrido y asi se prepara para ver si pasaron los
    //60 milisegundos en la siguiente vuelta del void loop

    if (turnoSensor == false) {

      lecturaRedis = medirDistancia(trigRedis, echoRedis);

      if (lecturaRedis > 0) { 
        distanciaRedis = lecturaRedis; //importantisimo asi solo guardamos las mediciones correctas
        //si guardamos los 0 no son 0cm es que no llego el echo y eso volveria loco el programa activando
        //casos no reales, por eso guardamos todo menos los 0
      }

      turnoSensor = true;
    }

    else {

      lecturaPozo = medirDistancia(trigPozo, echoPozo);

      if (lecturaPozo > 0) {
        distanciaPozo = lecturaPozo;
      }

      turnoSensor = false;  //este booleano es para medir por turnos como recomienda el fabricante
      //no se miden las lecturas ni se disparan los trigger de varios hc a la vez
    }
  }


  // AQUI ENVIAMOS LAS MEDICIONES QUE GUARDAMOS DE LOS HC
  // ENVIAMOS POR UART CON FORMATO CSV

  if (millis() - tiempoEnvio >= 100) {
    //usamos 100ms porque vamos a enviar las lecturas cada 1 segundo
    //no es necesario actualizar esas lecturas tiempos menores, ni se percibe pero si alivia al programa
    tiempoEnvio = millis();

    //el formato que envia al esp32 es: CMSENSOR1 , CMSENSOR2
    Serial.print(distanciaRedis, 2); //el Serial.print(dato, cantidad de decimales)
    //solo queremos usar 2 decimales, de ahi el 2
    Serial.print(",");               // la coma , para manejar el formato csv 
    //de hecho toda la comunicacion se hace con lineas csv como aprendimos en clase para ignorar las ","
    //y posteriormente usar los datos en un orden ya preestablecido
    Serial.println(distanciaPozo, 2);
  }


  // caso 0 menu interactivo

  if (comando == '0') {

    apagarBombas();
  }


  // si comando 1 en el menu interactivo iniciai caso rebalse

  else if (comando == '1') {

    if (!pausaRebalse) {

      // SENSOR REDISTRIBUCION

      if (lecturaRedis > 0) {

        if (lecturaRedis <= 2.5) {
          redisBajo = true;  //si supera el umbral de 2.5 activa el bool que avisa "esta lleno"
        }

        else if (lecturaRedis >= 9.1) {
            //este umbral es importante, avias que redis se quedo sin agua y con eso se protegen las bombas
          if (pozoBajo && redisBajo) {

            pausaRebalse = true;
            tiempoPausa = millis();
          }

          redisBajo = false;
        }
      }


      // si lectura pozo supera el umbral de 2.5cm se activa la alerta de pozo
      //pozoBajo *(realmente deberia llamarse pozoAlto error de perspectiva xd)

      if (lecturaPozo > 0 && lecturaPozo <= 2.2) {

        pozoBajo = true;
      }
    }


    // despues de que ocurriese alerta de rebalse, trata de solucionar
    //y espera 10 segundos, los 10 segundos es para esperar que pozo baje de nivel

    if (pausaRebalse) {

      apagarBombas();
      digitalWrite(bombaRedistribucion, HIGH);

      if (millis() - tiempoPausa >= 10000) {

        pausaRebalse = false;

        redisBajo = false;
        pozoBajo = false;
      }
    }


    // mientras condicion rebalse este normal:

    else {

      // BOMBA CASAS 1

      if (redisBajo) {
        digitalWrite(bombaCasa1, LOW);
      }

      else {
        digitalWrite(bombaCasa1, HIGH);
      }   //aqui estamos usando los booleanos, si redistribucion tiene agua no lo llenamos
        // si esta bajo de agua lo llenamos, asi automatizamos que mueva agua de forma ciclica y podamos ver
        //datos funcionando todo el tiempo en la demostraccion


      if (pozoBajo) {

        digitalWrite(rele, LOW);
        digitalWrite(bombaRedistribucion, HIGH);
      }

      else {

        digitalWrite(rele, HIGH);
        digitalWrite(bombaRedistribucion, LOW);
      }

      digitalWrite(bombaCasa2, LOW);
    }
  }


  // Caso fuga menu interactivo

  else if (comando == '2') {

    // otra vez declaramos los umbrales 

    if (lecturaRedis > 0) {

      if (lecturaRedis <= 2.5) {

        redisBajo = true;
        fugaActivada = true; // fuga activada solo mira si ya llenamos redistribuccion para iniciar el caso
        //no significa que haya fuga
      }

      else if (lecturaRedis >= 9.3) {

        redisBajo = false;
      }
    }


    // BOMBA CASAS 1

    if (redisBajo) {
      digitalWrite(bombaCasa1, LOW);
    }

    else {
      digitalWrite(bombaCasa1, HIGH);
    }


    // RESTO DE BOMBAS

    if (fugaActivada) {

      digitalWrite(rele, HIGH);
      digitalWrite(bombaRedistribucion, HIGH);
      digitalWrite(bombaCasa2, HIGH);
    }

    else {

      digitalWrite(rele, LOW);
      digitalWrite(bombaRedistribucion, LOW);
      digitalWrite(bombaCasa2, LOW);
    }
  }



  //else if (comando == '3') {
  //}

}

