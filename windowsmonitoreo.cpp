//LIBRERIAS QUE USA EL PROGRAMA
//iostream: para escribir en la consola (cout)
//winsock2.h y ws2tcpip.h: son los sockets de windows, con ellos nos conectamos al esp32 por tcp
//windows.h: funciones propias de windows (mover el cursor, esperar, leer el tiempo, manejar archivos...)
//mmsystem.h: para reproducir los audios .wav de las alertas
//conio.h: nos deja leer el teclado sin esperar el enter (_getch y _kbhit)
//string, iomanip, sstream, vector: manejo de textos y numeros
//cstdlib: trae system("cls"), que limpia la pantalla
//deque, mutex, condition_variable, thread: para reproducir los audios en un hilo aparte
//IMPORTANTE: winsock2.h tiene que ir antes que windows.h
#include <iostream>
#include <fstream>
#include <filesystem>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <mmsystem.h>
#include <conio.h>
#include <string>
#include <iomanip>
#include <sstream>
#include <vector>
#include <cstdlib>
#include <deque>
#include <mutex>
#include <condition_variable>
#include <thread>
#include <cmath>
#include <cctype>

using namespace std;

//le dice al compilador (visual studio) que use las librerias de sockets y de sonido
#pragma comment(lib, "Ws2_32.lib")
#pragma comment(lib, "Winmm.lib")
//OJO SI SE COMPULA CON g++ mingw hay que agregar -lws2_32 -lwinmm al comando


//Declaramos las configuraciones y los datos como constantes y variables globales
//al igual que con arduino, si algo cambia, cambiamos aqui y no todo el codigo


const string ipEsp32 = "192.168.4.1"; //ip del wifi de la esp
const int puertoEsp32 = 5000; //puerto donde nos comunicaremos por la esp 

//para la conexion con el esp
SOCKET conexion = INVALID_SOCKET;
//INVALID_SOCKET significa que no hay conexion, asi sabemos si estamos conectados
bool conexionPendiente = false; //este booleano es para validar si windows tiene o no, pendiente un intento de conexion con la esp 
string bufferRecepcion;           //para ir juntando los datos de recepcion hasta que se complete una linea en el formato csv
                                  //eso fue una sugerencia de IA que resulto bastante bien

DWORD ultimoDatoRecibido = 0;     //DWORD se refiere a un tipo de dato, asi como decir int, pero lo usa windows y c++
DWORD ultimoIntentoConexion = 0;  //en este caso usamos DWORD para contar ms

const DWORD tiempoReconexion = 3000;    //para contar el tiempo de reconexion, esta en ms
const DWORD tiempoDatosVencidos = 5000; //esto es para ubicarnos en el tiempo con los datos, si los datos tienen 5 segundos, no son datos nuevos, son viejos


//AQUI SE GUARDAN LOS DATOS QUE NOS ENVIA LA ESP32
struct DatosSensores { //usamos un struct porque nos permite estructurar variables en un mismo nombre, como si fuese una especie de diccionario
  //a la cual accedemos como variables normales
  string hora = "--:--:--"; //este es el formato de hora que manejamos en el monitoreo
  double caudal1 = 0;
  double caudal2 = 0;
  double nivelRedistribucion = 0;
  double nivelPozo = 0;
  double caudal3 = 0;
  double caudal4 = 0;
  double diferencia1 = 0;
  double diferencia2 = 0;
  int alerta = 0;
};

DatosSensores datos;       //aqui quedan guardados los ultimos datos que llegaron
bool datosValidos = false; //false hasta que llegue la primera linea correcta
                           //tambien vuelve a false si se cae la conexion o dejan de llegar datos

//tenemos dos tipos de alertas y se reciben del esp como numeros 0 es no alerta, 1 alerta de difencia caudal y 2 alerta rebalse, 3 son ambas (se suman)
const int alertaDiferencia = 1;
const int alertaRebalse = 2;

//BOMBAS DEL MODO MANUAL
const int numBombas = 4; //por lo mismo de modularidad, si se añaden mas es solo cambiar aqui
bool bombas[numBombas] = {false, false, false, false}; //true = encendida , false = apagada (como un boton, misma tecnica que se uso en arduino)

const string nombresBombas[numBombas] = { //si aparecen mas bombas aqui las podemos nombrar
  "Bomba rele",
  "Bomba redistribucion",
  "Bomba a casas 1",
  "Bomba a casas 2"
};

//OPCIONES DEL MENU PRINCIPAL
const int numOpcionesMenu = 3;

const string opcionesMenu[numOpcionesMenu] = {
  "Inicializar caso rebalse",
  "Inicializar caso fuga",
  "Controlar bombas"
};

//CODIGOS DE LAS TECLAS EN WINDOWS
//_getch usa numeros pero los meteremos en variables para limpiar el codigo y saber a que tecla nos referimos
// el 256 es un espacio, el problema es que windows primero entrega ese espacio y luego si entrega la tecla, por eso tenemos que sumarle el 256 a la flecha
const int teclaEnter = 13;
const int teclaEsc = 27;
const int flechaArriba = 256 + 72;
const int flechaAbajo = 256 + 80;


//FRAGMENTO DE CODIGO HECHO CON IA (SOLUCIONO UN PROBLEMA DE DISEÑO DONDE LOS AUDIOS NO ALCANZABAN A SONAR POR DISTINTOS MOTIVOS)
deque<wstring> colaAudios;       
mutex mutexAudios;               
condition_variable condicionAudios; 
thread hiloAudios;
bool detenerAudios = false; 
wstring rutaAudioDiferencia;
wstring rutaAudioRebalse;
//FIN DEL FRAGMENTO

//REGISTRO EN ARCHIVO CSV
const string nombreArchivoCsv = "registro_monitoreo.csv"; //para la lectura - escritura de nuestro CSV bruto


//JUAN PABLO EN ESTE BOOL PUEDES CAMBIAR SI NECESITAS EL CSV BRUTO CON O SIN ENCABEZADO
const bool escribirEncabezadoCsv = true;
const string encabezadoCsv = "hora,nivelredistribucion,nivelinspeccion,caudal1,caudal2,caudal3,caudal4,diferenciacaudal1,diferenciacaudal2";

//FORMA QUE RECOMENDO LA IA PARA MANEJAR LA RUTA DEL CSV DE FORMA "OPTIMIZADA"
filesystem::path rutaCsv; 

bool registrando = false;  //este bool es para que escriba solo cuando entramos a caso fuga o caso rebalse (necesario porque los microntrolares)
                          //estan enviando informaion todo el tiempo y no se deberia guardar

bool errorRegistro = false; //para confirmar si se esta escribiendo o no en el csv, true significaria que no


//AQUI VIENEN LAS FUNCIONES PARA DIBUJAR EN LA CONSOLA 

//mueve el cursor de la consola a la posicion (x = columna, y = fila)
//asi podemos escribir en cualquier parte de la pantalla sin borrar todo

//UN PROBLEMA QUE HABIA ANTES ES QUE TODO SE MOVIA HACIA ARRIBA COMO UNA IMPRESORA, SE IMPLEMENTO ESTO PARA QUE EL FORMATO DE MONITOREO SE QUEDE QUIETO
void posicionarCursor(int x, int y) { //X SON COLUMNAS Y Y SON FILAS, ESTO ES NECESARIO PARA QUE EL CURSOR SE MUEVA ENTRE FILAS Y COLUMNAS Y PUEDA BORRAR 
                                        //Y ESCRIBIR SOLO DONDE SE NECESITA, esta funcion esta recibiendo xfila y ycolumna

  COORD posicion; //COORD es un tipo de dato de windows, al igual que como DWORD, coord almacena posicion basado en coordenadas
  posicion.X = (SHORT)x; //SHORT ES OTRO TIPO DE DATO ESPECIAL DE WINDOWS, EL TIPO DE DATO QUE ESPERA COORD PARA ENTENDER LAS COORDENADAS
  posicion.Y = (SHORT)y;

  //GetStdHandle(STD_OUTPUT_HANDLE) es "la ventana de consola" a la que le pedimos mover el cursor
  SetConsoleCursorPosition(GetStdHandle(STD_OUTPUT_HANDLE), posicion);
  //SetConsoleCursorPosition es una funcion de windows que recibe dos argumentos, la consola a operar y la posicion (coordenada) en esa consola
}

//FUNCION PARA ESCRIBIR TEXTO EN UNA POSICION DE LA CONSOLA
void escribir(int x, int y, const string texto, int ancho) {

  posicionarCursor(x, y); //llama a la funcion posicionarCursor para luego escribir ahi lo que se requiera
  cout << left << setw(ancho) << texto; //setw(ancho) es para rellenar con espacio y que complete el ancho que necesita el formato
   //ojo los textos se estaban alineando a la derecha por eso se usa left, nos los alinea a la izquierda
}


void limpiarPantalla() {

  system("cls"); //esto borra todo lo que estaba en la consola
}

//FUNCION PARA CONVERTIR TEXTO A NUMERO
//convierte un numero a texto con 2 decimales, igual que Serial.print(dato, 2) en el arduino
string numero(double valor) {

  stringstream texto;
  texto << fixed << setprecision(2) << valor;
  //fixed indica que queremos usar solo un contenido del decimal, setprecision le dice que cantidad
  return texto.str();
}

//FUNCION PARA LEER TECLAS
int leerTecla() {

  int tecla = _getch(); //_getch() nos da el numero de tecla que presionamos

  if (tecla == 0 || tecla == 224) { 
    tecla = 256 + _getch(); //esta suma es por lo que dijimos del espacio en blanco que primero entregan las flechas, por eso getch dos veces
    //nos toca leer el espacio en blanco y luego si la flecha
  }

  return tecla;
}

//recomendacion de diseño de la IA porque el cursor se quedaba y daba un aspecto visual extraño
void ocultarCursor() {

  CONSOLE_CURSOR_INFO cursor;
  cursor.dwSize = 1;
  cursor.bVisible = FALSE;

  SetConsoleCursorInfo(GetStdHandle(STD_OUTPUT_HANDLE), &cursor);
}


//FRAGMENTO ESCRITO POR IA, LA RUTA FALLABA SEGUN EL COMPUTADOR DE TRABAJO ENTONCES SE APLICO ESTO PARA QUE FUNCIONE DONDE SEA
wstring carpetaDelPrograma() {

  wchar_t rutaPrograma[MAX_PATH];

  GetModuleFileNameW(nullptr, rutaPrograma, MAX_PATH);

  wstring carpeta(rutaPrograma);
  carpeta.resize(carpeta.find_last_of(L"\\/") + 1);

  return carpeta;
}
//FIN DEL FRAGMENTO



//FRAGMENTO ESCRITO POR IA, RESOLVIO EL PROBLEMA DE QUE AUDIOS SE CORTABAN O NO ALCANZABAN A SONAR
void procesarColaAudios() {

  while (true) {

    wstring archivo; 

    {
      unique_lock<mutex> bloqueo(mutexAudios);

      condicionAudios.wait(bloqueo, [] {
        return detenerAudios || !colaAudios.empty();
      });

      if (colaAudios.empty() && detenerAudios) {
        break;
      }

      archivo = colaAudios.front();
      colaAudios.pop_front();
    }

    if (!PlaySoundW(archivo.c_str(), nullptr, SND_FILENAME | SND_SYNC)) {
      wcerr << L"No se pudo reproducir el archivo: " << archivo << L"\n";
    }
  }
}

//FRAGMENTO ESCRITO POR IA, RESOLVIO EL PROBLEMA DE QUE AUDIOS SE CORTABAN O NO ALCANZABAN A SONAR
void iniciarAudio(const wstring& carpeta) {

  rutaAudioDiferencia = carpeta + L"Alerta_diferencia.wav";
  rutaAudioRebalse = carpeta + L"Alerta_rebalse.wav";

  if (GetFileAttributesW(rutaAudioDiferencia.c_str()) == INVALID_FILE_ATTRIBUTES) {
    cout << "No se encontro Alerta_diferencia.wav junto al programa.\n";
  }

  if (GetFileAttributesW(rutaAudioRebalse.c_str()) == INVALID_FILE_ATTRIBUTES) {
    cout << "No se encontro Alerta_rebalse.wav junto al programa.\n";
  }

  hiloAudios = thread(procesarColaAudios); 
}

//FRAGMENTO ESCRITO POR IA, RESOLVIO EL PROBLEMA DE QUE AUDIOS SE CORTABAN O NO ALCANZABAN A SONAR
void anunciarAlerta(int alerta) {

  static int alertasAnteriores = 0;

  int nuevasAlertas = alerta & (~alertasAnteriores);
  alertasAnteriores = alerta;

  if (nuevasAlertas == 0 || !hiloAudios.joinable()) {
    return;
  }

  {
    lock_guard<mutex> bloqueo(mutexAudios); 

    if ((nuevasAlertas & alertaDiferencia) && !rutaAudioDiferencia.empty()) {
      colaAudios.push_back(rutaAudioDiferencia);
    }

    if ((nuevasAlertas & alertaRebalse) && !rutaAudioRebalse.empty()) {
      colaAudios.push_back(rutaAudioRebalse);
    }
  }

  condicionAudios.notify_one();
}

//FRAGMENTO ESCRITO CON IA, SE USA PARA EL CODIGO QUE ESCRIBIO RESPECTO A LA REPRODUCCION DEL SONIDO DE ALERTAS
void cerrarAudio() {

  if (!hiloAudios.joinable()) {
    return;
  }

  {
    lock_guard<mutex> bloqueo(mutexAudios);
    detenerAudios = true;
  }

  condicionAudios.notify_one();
  hiloAudios.join();
}
//FIN DEL FRAGMENTO


//REGISTRO EN ARCHIVO CSV

//para guardar la ruta del csv otra vez se hace uso de ::path  (wstring es el tipo de dato que espero OJO NO CAMBIAR)
void iniciarRegistroCsv(const wstring carpeta) {

  rutaCsv = filesystem::path(carpeta) / nombreArchivoCsv;
}

//FUNCION CSV BRUTO
//el formato es: hora,nivelredistribucion,nivelinspeccion,caudal1,caudal2,caudal3,caudal4,diferenciacaudal1,diferenciacaudal2
void guardarRegistroCsv() {

  //si no estamos en un caso, no guardamos nada
  if (!registrando) {
    return;
  }

  //comprobamos si el archivo no existe             o        esta vacio
  bool archivoVacio = !filesystem::exists(rutaCsv) || filesystem::file_size(rutaCsv) == 0;

  //abrimos el archivo para agregar los datos al final
  ofstream archivo(rutaCsv, ios::app); //ios::app era lo que buscabamos, que no escribiera sobre lo antiguo si no que siguiera bajando como si nada

  //si no se pudo abrir, avisamos del error
  if (!archivo.is_open()) {
    errorRegistro = true;
    return;
  }

  //escribimos el encabezado solamente si el archivo esta vacio
  if (escribirEncabezadoCsv && archivoVacio) {
    archivo << encabezadoCsv << "\n";
  }

  //armamos la linea csv en el formato que definimos
  //no podemos usar el struct tal cual porque enviamos en un formato distinto al que recibimos de la esp32 NO CAMBIAR
  string texto = datos.hora + ","
               + numero(datos.nivelRedistribucion) + ","
               + numero(datos.nivelPozo) + ","
               + numero(datos.caudal1) + ","
               + numero(datos.caudal2) + ","
               + numero(datos.caudal3) + ","
               + numero(datos.caudal4) + ","
               + numero(datos.diferencia1) + ","
               + numero(datos.diferencia2);

  archivo << texto << "\n";

  errorRegistro = !archivo.good();
}


// COMUNICACION TCP CON EL ESP32 FRAMENTO ESCRITO 100% IA
// Fragmento desarrollado con asistencia de IA debido al desconocimiento
// de algunos conceptos relacionados con TCP, sockets y el protocolo Winsock

// Inicia Winsock, necesario para utilizar la comunicacion por sockets en Windows.
bool iniciarWinsock() {

  WSADATA wsa;
  int resultado = WSAStartup(MAKEWORD(2, 2), &wsa);

  if (resultado != 0) {
    cout << "Error al iniciar Winsock: " << resultado << endl;
    return false;
  }

  return true;
}

// Comprueba si existe una conexion TCP establecida.
bool estaConectado() {

  return conexion != INVALID_SOCKET && !conexionPendiente;
}

void cerrarConexion() {

  if (conexion != INVALID_SOCKET) {
    closesocket(conexion);
    conexion = INVALID_SOCKET;
  }

  conexionPendiente = false;
  bufferRecepcion.clear();
  datosValidos = false;
}

// Inicia una conexion TCP no bloqueante con el ESP32.
// La conexion se realiza sin detener el funcionamiento del menu.
bool conectarESP32() {

  SOCKET nuevoSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

  if (nuevoSocket == INVALID_SOCKET) {
    return false;
  }

  u_long modoNoBloqueante = 1;
  if (ioctlsocket(nuevoSocket, FIONBIO, &modoNoBloqueante) == SOCKET_ERROR) {
    closesocket(nuevoSocket);
    return false;
  }

  sockaddr_in servidor = {};
  servidor.sin_family = AF_INET;
  servidor.sin_port = htons(puertoEsp32);

  if (inet_pton(AF_INET, ipEsp32.c_str(), &servidor.sin_addr) != 1) {
    closesocket(nuevoSocket);
    return false;
  }

  int resultado = connect(nuevoSocket, (sockaddr*)&servidor, sizeof(servidor));

  if (resultado == 0) {
    conexion = nuevoSocket;
    conexionPendiente = false;
    ultimoDatoRecibido = GetTickCount();
    return true;
  }

  int error = WSAGetLastError();

  if (error == WSAEWOULDBLOCK || error == WSAEINPROGRESS || error == WSAEALREADY) {
    conexion = nuevoSocket;
    conexionPendiente = true;
    return true;
  }

  closesocket(nuevoSocket);
  return false;
}

// Comprueba si una conexion pendiente se ha establecido.
// Tambien controla los intentos periodicos de reconexion.
void gestionarConexion() {

  if (conexionPendiente && conexion != INVALID_SOCKET) {

    fd_set conjuntoEscritura;
    fd_set conjuntoError;
    FD_ZERO(&conjuntoEscritura);
    FD_ZERO(&conjuntoError);
    FD_SET(conexion, &conjuntoEscritura);
    FD_SET(conexion, &conjuntoError);

    timeval sinEspera = {};
    int listo = select(0, nullptr, &conjuntoEscritura, &conjuntoError, &sinEspera);

    if (listo == SOCKET_ERROR) {
      cerrarConexion();
      return;
    }

    if (listo > 0 && (FD_ISSET(conexion, &conjuntoEscritura) || FD_ISSET(conexion, &conjuntoError))) {
      int errorConexion = 0;
      int tamanoError = sizeof(errorConexion);

      if (getsockopt(conexion, SOL_SOCKET, SO_ERROR, (char*)&errorConexion, &tamanoError) == 0
          && errorConexion == 0) {
        conexionPendiente = false;
        ultimoDatoRecibido = GetTickCount();
      }
      else {
        cerrarConexion();
      }
    }

    return;
  }

  if (estaConectado()) {
    return;
  }

  DWORD ahora = GetTickCount();

  if (ahora - ultimoIntentoConexion < tiempoReconexion) {
    return;
  }

  ultimoIntentoConexion = ahora;
  conectarESP32();
}

//funcion para comprobar que los caracteres que recibimos sean validos
//se logro incluir recursividad aqui (ESTUDIAR esta confuso)
bool validarNumeroRECURSIVIDAD(const string texto, size_t posicion = 0, bool yahaypunto = false, bool yahaydigito = false) {

  if (texto.empty()) {
    return false;
  }

  if (posicion == texto.size()) {
    return yahaydigito;
  }

  char caracter = texto[posicion];

  if (caracter >= '0' && caracter <= '9') {
    return validarNumeroRECURSIVIDAD(texto, posicion + 1, yahaypunto, true);
  }

  if (caracter == '-' && posicion == 0) {
    return validarNumeroRECURSIVIDAD(texto, posicion + 1, yahaypunto, yahaydigito);
  }

  if (caracter == '.' && !yahaypunto) {
    return validarNumeroRECURSIVIDAD(texto, posicion + 1, true, yahaydigito);
  }

  return false;
}
//FUNCION VALIDAR SI HORA TIENE EL FORMATO (no aplicar recursividad porfavor)
bool validarHora(const string hora) {

  if (hora.size() != 8 || hora[2] != ':' || hora[5] != ':') {
    return false;
  }

  for (int i = 0; i < 8; i++) {
    if (i != 2 && i != 5 && (hora[i] < '0' || hora[i] > '9')) {
      return false;
    }
  }

  int horas = stoi(hora.substr(0, 2));
  int minutos = stoi(hora.substr(3, 2));
  int segundos = stoi(hora.substr(6, 2));

  return horas <= 23 && minutos <= 59 && segundos <= 59;
}

//recibe una linea completa del esp32, la separa y guarda los datos
void interpretarLineaEsp32(const string linea) {

  if (linea.size() > 200) {
    return;
  }

  //separamos los datos recibidos por comas
  vector<string> campos;
  string campo;
  stringstream flujo(linea);

  while (getline(flujo, campo, ',')) {
    campos.push_back(campo);
  }

  //comprobamos que lleguen los 10 campos y que la hora sea valida
  if (campos.size() != 10 || !validarHora(campos[0])) {
    return;
  }

  //validamos recursivamente los campos numericos
  for (int i = 1; i <= 8; i++) {
    if (campos[i].size() > 20 || !validarNumeroRECURSIVIDAD(campos[i])) {
      return;
    }
  }

  //comprobamos que la alerta contenga solamente numeros
  if (campos[9].empty()) {
    return;
  }

  for (char c : campos[9]) {
    if (c < '0' || c > '9') {
      return;
    }
  }

  try {
    DatosSensores nuevosDatos;
    double valores[8];

    //convertimos los campos numericos a double
    for (int i = 0; i < 8; i++) {
      valores[i] = stod(campos[i + 1]);
    }

    //guardamos los datos en sus respectivas variables
    nuevosDatos.hora = campos[0];
    nuevosDatos.caudal1 = valores[0];
    nuevosDatos.caudal2 = valores[1];
    nuevosDatos.nivelRedistribucion = valores[2];
    nuevosDatos.nivelPozo = valores[3];
    nuevosDatos.caudal3 = valores[4];
    nuevosDatos.caudal4 = valores[5];
    nuevosDatos.diferencia1 = valores[6];
    nuevosDatos.diferencia2 = valores[7];
    nuevosDatos.alerta = stoi(campos[9]);

    //comprobamos que los valores sean validos
    for (double valor : valores) {
      if (!isfinite(valor)) {
        return;
      }
    }

    if (nuevosDatos.alerta > 3) {
      return;
    }

    //actualizamos los datos solamente si toda la linea es correcta
    datos = nuevosDatos;
    datosValidos = true;
    ultimoDatoRecibido = GetTickCount();

    guardarRegistroCsv();
  }
  catch (...) {
    return;
  }
}

//saca del socket todo lo que haya llegado del esp32 y arma las lineas
void leerSocket() {

  char temporal[512]; //aqui llegan los bytes tal cual vienen del socket

  while (true) {

    //recv devuelve cuantos bytes llegaron
    //como el socket es no bloqueante, si no hay nada devuelve un error "WSAEWOULDBLOCK" (que no es un error real)
    int bytes = recv(conexion, temporal, sizeof(temporal), 0);

    if (bytes > 0) {

      bufferRecepcion.append(temporal, bytes);

      //una linea completa termina en \n
      //puede que lleguen varias lineas juntas o una linea partida, por eso las vamos sacando una por una
      size_t posicion;

      while ((posicion = bufferRecepcion.find('\n')) != string::npos) {

        string linea = bufferRecepcion.substr(0, posicion);
        bufferRecepcion.erase(0, posicion + 1);

        //el esp32 puede enviar \r\n, quitamos el \r que sobra
        if (!linea.empty() && linea.back() == '\r') {
          linea.pop_back();
        }

        interpretarLineaEsp32(linea);
      }
    }

    else if (bytes == 0) {
      cerrarConexion(); //0 bytes significa que el esp32 cerro la conexion
      break;
    }

    else {

      //WSAEWOULDBLOCK = no hay mas datos por ahora, es normal, salimos del while
      //cualquier otro error significa que la conexion se perdio
      if (WSAGetLastError() != WSAEWOULDBLOCK) {
        cerrarConexion();
      }

      break;
    }
  }
}

//se llama en cada vuelta de las pantallas: lee lo que haya llegado y mantiene la conexion viva
void recibirDatos() {

  if (estaConectado()) {

    leerSocket();

    //la conexion puede seguir abierta pero que ya no lleguen mediciones
    //si pasan mucho tiempo sin datos, los marcamos como viejos
    if (estaConectado() && datosValidos && GetTickCount() - ultimoDatoRecibido > tiempoDatosVencidos) {
      datosValidos = false;
    }
  }

  gestionarConexion(); //si no hay conexion intenta reconectar
}

//envia un comando de texto al esp32 (REBALSE, FUGA, MANUAL, BOMBA_1_ON, SALIR_CASO...)
//el \n del final le indica al esp32 que el comando termino
void enviarComando(const string& comando) {

  if (!estaConectado()) {
    return;
  }

  string mensaje = comando + "\n";
  size_t enviados = 0;

  //send puede enviar solo una parte del mensaje, por eso repetimos hasta que se envie completo
  while (enviados < mensaje.size()) {

    int resultado = send(conexion, mensaje.c_str() + enviados, (int)(mensaje.size() - enviados), 0);

    if (resultado > 0) {
      enviados += resultado;
      continue;
    }

    //si el socket esta lleno (WSAEWOULDBLOCK) esperamos hasta 200 ms a que se libere y reintentamos
    //select es la funcion que espera a que el socket quede listo para enviar
    if (WSAGetLastError() == WSAEWOULDBLOCK) {

      fd_set conjunto;
      FD_ZERO(&conjunto);
      FD_SET(conexion, &conjunto);

      timeval espera;
      espera.tv_sec = 0;
      espera.tv_usec = 200000; //200000 microsegundos = 200 ms

      if (select(0, nullptr, &conjunto, nullptr, &espera) > 0) {
        continue;
      }
    }

    //si llegamos aqui hubo un error real o se acabo el tiempo, damos la conexion por perdida
    cerrarConexion();
    return;
  }
}


//PANTALLA DE MONITOREO (CASO REBALSE Y CASO FUGA)

//el estado de la conexion se muestra igual en varias pantallas, por eso tiene su propia funcion
void mostrarEstadoConexion(int fila) {

  posicionarCursor(7, fila);
  cout << "Estado ESP32: " << (estaConectado() ? "CONECTADO" : "DESCONECTADO");
}

//dibuja las partes que no cambian: los titulos de cada dato
//los valores se escriben aparte en actualizarPantalla, asi no hay que redibujar todo cada vez
void dibujarMonitoreo() {

  limpiarPantalla();

  escribir(40, 1, "MONITOREO", 20);
  escribir(5, 3, "Hora:", 10);

  escribir(5, 5, "Caudal_1:", 15);
  escribir(52, 5, "Caudal_2:", 15);

  escribir(5, 7, "Nivel redistribucion:", 25);
  escribir(52, 7, "Nivel pozo inspeccion:", 28);

  escribir(5, 9, "Caudal_3:", 15);
  escribir(52, 9, "Caudal_4:", 15);

  escribir(5, 11, "Diferencia caudal tramo 1 (%):", 34);
  escribir(52, 11, "Diferencia caudal tramo 2 (%):", 34);

  escribir(0, 18, "ESC: Regresar al menu", 35);
}

//escribe un valor numerico en (x, y), o "--" si todavia no tenemos datos validos
void mostrarValor(int x, int y, double valor) {

  escribir(x, y, datosValidos ? numero(valor) : "--", 12);
}

//escribe en pantalla los datos actuales, las alertas y el estado de la conexion
void actualizarPantalla() {

  //ESTADO DE LA CONEXION
  if (!estaConectado()) {
    escribir(5, 20, "ESTADO: DESCONECTADO DEL ESP32", 55);
  }
  else if (!datosValidos) {
    escribir(5, 20, "ESTADO: CONECTADO, ESPERANDO DATOS...", 55);
  }
  else {
    escribir(5, 20, "ESTADO: CONECTADO - DATOS RECIBIDOS", 55);
  }

  //ESTADO DEL REGISTRO CSV
  //asi nos damos cuenta si el archivo no se esta escribiendo
  if (rutaCsv.empty()) {
    escribir(5, 21, "REGISTRO CSV: DESACTIVADO (no se encontro la carpeta del programa)", 75);
  }
  else if (errorRegistro) {
    escribir(5, 21, "REGISTRO CSV: ERROR al escribir (si el archivo esta abierto en Excel, cierrelo)", 85);
  }
  else {
    escribir(5, 21, "REGISTRO CSV: guardando datos", 85);
  }

  //DATOS DE LOS SENSORES (aparece "--" mientras no haya datos validos)
  escribir(11, 3, datosValidos ? datos.hora : "--:--:--", 15);

  mostrarValor(17, 5, datos.caudal1);
  mostrarValor(64, 5, datos.caudal2);

  mostrarValor(30, 7, datos.nivelRedistribucion);
  mostrarValor(80, 7, datos.nivelPozo);

  mostrarValor(17, 9, datos.caudal3);
  mostrarValor(64, 9, datos.caudal4);

  mostrarValor(35, 11, datos.diferencia1);
  mostrarValor(86, 11, datos.diferencia2);

  //ALERTAS
  //cada una es true solo si hay datos validos Y esa alerta esta activa
  //cuando una alerta no esta activa, escribimos un texto vacio para borrar el mensaje anterior
  bool hayDiferencia = datosValidos && (datos.alerta & alertaDiferencia);
  bool hayRebalse = datosValidos && (datos.alerta & alertaRebalse);
  bool sinAlertas = datosValidos && datos.alerta == 0;

  escribir(20, 14, hayDiferencia ? "ALERTA: Alta diferencia de caudal - posible fuga/obstrucción" : "", 65);
  escribir(20, 15, hayRebalse ? "ALERTA: Probabilidad de rebalse pozo inspección" : "", 65);
  escribir(20, 16, sinAlertas ? "Sin alertas activas" : "", 65);

  //si hay una alerta nueva, se pone en la cola su audio
  if (datosValidos) {
    anunciarAlerta(datos.alerta);
  }
}

//pantalla que se muestra mientras estamos en el caso rebalse o en el caso fuga
//el programa se queda en este while hasta que se presione ESC
void monitoreo() {

  dibujarMonitoreo();

  //desde aqui y hasta que se salga con ESC, cada dato que llegue se guarda en el csv
  registrando = true;

  DWORD ultimaActualizacion = 0;

  while (true) {

    recibirDatos(); //en cada vuelta leemos lo que haya llegado del esp32

    //la pantalla se actualiza cada 250 ms, no en cada vuelta, para que no parpadee ni gaste procesador
    //misma idea de millis() en el arduino: medimos el tiempo en vez de usar delay
    DWORD ahora = GetTickCount();

    if (ahora - ultimaActualizacion >= 250) {
      actualizarPantalla();
      ultimaActualizacion = ahora;
    }

    //_kbhit dice si hay una tecla esperando sin detener el programa (si no hay, sigue de largo)
    if (_kbhit() && leerTecla() == teclaEsc) {

      enviarComando("SALIR_CASO"); //le avisamos al esp32 que apague todo y salga del caso
      registrando = false;         //dejamos de guardar en el csv
      return;
    }

    Sleep(20); //descanso de 20 ms para no usar el procesador al 100%
  }
}


//PANTALLA DE CONTROL MANUAL DE BOMBAS

void dibujarBombas(int opcion) {

  limpiarPantalla();

  posicionarCursor(17, 2);
  cout << "CONTROL BOMBAS";

  mostrarEstadoConexion(5);

  //una linea por bomba, con ">" en la que esta seleccionada
  for (int i = 0; i < numBombas; i++) {

    posicionarCursor(7, 7 + i);

    cout << (opcion == i ? "> " : "  ");
    cout << nombresBombas[i] << ": ";
    cout << (bombas[i] ? "ON " : "OFF");
  }

  posicionarCursor(7, 13);
  cout << "ENTER: Cambiar estado";

  posicionarCursor(7, 14);
  cout << "ESC: Regresar";

}

void controlBombas() {

  int opcion = 0;
  bool redibujar = true; //solo redibujamos cuando algo cambio, para que la pantalla no parpadee
  bool conexionAnterior = estaConectado();

  //el modo manual siempre arranca con todas las bombas apagadas
  for (int i = 0; i < numBombas; i++) {
    bombas[i] = false;
  }

  while (true) {

    recibirDatos();

    //Actualiza la indicacion de conexion aunque no se presione ninguna tecla.
    if (estaConectado() != conexionAnterior) {
      conexionAnterior = estaConectado();
      redibujar = true;
    }

    if (redibujar) {
      dibujarBombas(opcion);
      redibujar = false;
    }

    if (_kbhit()) {

      int tecla = leerTecla();

      if (tecla == teclaEsc) {
        enviarComando("SALIR_CASO");
        return;
      }

      if (tecla == flechaArriba && opcion > 0) {
        opcion--;
      }

      if (tecla == flechaAbajo && opcion < numBombas - 1) {
        opcion++;
      }

      //ENTER funciona como un boton: si la bomba estaba en OFF pasa a ON y viceversa
      if (tecla == teclaEnter) {

        //El estado visual cambia incluso si la ESP32 esta desconectada.
        bombas[opcion] = !bombas[opcion];

        //Si hay conexion, enviarComando transmite el cambio; si no, no hace nada.
        enviarComando("BOMBA_" + to_string(opcion + 1) + (bombas[opcion] ? "_ON" : "_OFF"));
      }

      redibujar = true; //con cualquier tecla redibujamos (tambien actualiza el estado de la conexion)
    }

    Sleep(20);
  }
}


//MENU de inicio

void mostrarMenu(int opcion) {

  limpiarPantalla();

  posicionarCursor(17, 2);
  cout << "MENU PRINCIPAL";

  //para mover el cosito ">"
  for (int i = 0; i < numOpcionesMenu; i++) {

    posicionarCursor(7, 5 + i); //se mueve entre el eje Y y tiene tope en numOpcionesMenu

    if (opcion == i) {
      cout << "> ";
    }
    else {
      cout << "  ";
    }

    cout << opcionesMenu[i];
  }

  mostrarEstadoConexion(9);

  if (!estaConectado()) {
    posicionarCursor(7, 10);
    cout << "CONECTESE AL WIFI ESP32PROYECTO";
  }
}

//MENU INTERACTIVO
void menuPrincipal() {

  int opcion = 0;
  bool redibujar = true;
  bool conexionAnterior = estaConectado(); //aqui llamamos a la funcion que nos confirma la conexion en forma de bool

  while (true) {

    recibirDatos(); //seguimos leyendo los datos del esp32 en el menu, esto evito la acumulacion de datos viejos

    //si la conexion se cae nos toca redibujar la pantalla para que se lea "desconectado"
    if (estaConectado() != conexionAnterior) {
      conexionAnterior = estaConectado();
      redibujar = true;
    }

    if (redibujar) {
      mostrarMenu(opcion);
      redibujar = false;
    }

    if (_kbhit()) { //_kbhit() NOS PERMITE SABER SI SE PRESIONO UNA TECLA Y NO NOS CONGELA EL PROGRAMA DEVUELVE TRUE O FALSE

      int tecla = leerTecla();

      if (tecla == flechaArriba && opcion > 0) {
        opcion--;
      }

      if (tecla == flechaAbajo && opcion < numOpcionesMenu - 1) {
        opcion++; //esto es muy interesante usando teclas, los numeros de las opciones o casos, los genera como sumas y restas del movimiento
      }

      if (tecla == teclaEnter) {

        //opcion 0 = caso 1 (rebalse)
        if (opcion == 0) {
          enviarComando("REBALSE");
          monitoreo();
        }

        //opcion 1 = caso 2 (fuga)
        else if (opcion == 1) {
          enviarComando("FUGA");
          monitoreo();
        }

        //opcion 2 = modo manual
        else if (opcion == 2) {
          enviarComando("MANUAL");
          controlBombas();
        }
      }

      redibujar = true; //cualquier movimiento nos obliga a redibujar el menu
    }

    Sleep(20);
  }
}


//MAIN

int main() {

  wstring carpeta = carpetaDelPrograma();

  if (!carpeta.empty()) {
    iniciarAudio(carpeta);
    iniciarRegistroCsv(carpeta);
  }

  if (!iniciarWinsock()) {
    cerrarAudio();
    return 1;
  }

  ultimoIntentoConexion = GetTickCount() - tiempoReconexion;

  ocultarCursor();

  menuPrincipal();

  return 0;
}