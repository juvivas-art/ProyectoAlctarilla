#include <iostream>
#include <fstream>
#include <string>
#include <ctime>
#include <sstream>
#include <cstdlib>

using namespace std;

int main() {

    time_t tiempoActual = time(0);
    tm* fechaHora = localtime(&tiempoActual);

    stringstream nombreArchivo;

    nombreArchivo << "registro_"
                  << fechaHora->tm_mday << "-"
                  << fechaHora->tm_mon + 1 << "-"
                  << fechaHora->tm_year + 1900 << "_"
                  << fechaHora->tm_hour << "-"
                  << fechaHora->tm_min << "-"
                  << fechaHora->tm_sec
                  << ".txt";

    ifstream datos("datos.txt");

    if (!datos.is_open()) {
        cout << "Error: no se pudo abrir datos.txt" << endl;
        return 1;
    }

    string punto;
    float caudal[3];
    float nivel[3];

    bool leido[3] = {false, false, false};

    while (datos >> punto) {

        float q, n;
        datos >> q >> n;

        if (!datos) {
            cout << "Error: linea incompleta o con datos no validos." << endl;
            return 1;
        }

        if (q < 0 || n < 0) {
            cout << "Error: hay valores negativos." << endl;
            return 1;
        }

        int posicion = -1;

        if (punto == "P1") {
            posicion = 0;
        }
        else if (punto == "P2") {
            posicion = 1;
        }
        else if (punto == "P3") {
            posicion = 2;
        }

        if (posicion != -1) {
            caudal[posicion] = q;
            nivel[posicion] = n;
            leido[posicion] = true;
        }
    }

    datos.close();

    if (!leido[0] || !leido[1] || !leido[2]) {
        cout << "Error: faltan mediciones." << endl;
        return 1;
    }

    cout << "===== SISTEMA DE ALCANTARILLADO =====" << endl;

    for (int i = 0; i < 3; i++) {

        cout << "P" << i + 1
             << " | Caudal: " << caudal[i]
             << " L/s | Nivel: " << nivel[i]
             << " cm" << endl;
    }

    if (caudal[0] == 0 || caudal[1] == 0 || nivel[0] == 0 || nivel[1] == 0) {
        cout << "Error: caudal o nivel en cero en P1 o P2. "
             << "Revise los sensores y el sistema." << endl;
        return 1;
    }

    const float TOLERANCIA = 10.0;      // % 
    const float LIMITE_CRITICO = 30.0;  // % 
    const float AUMENTO_NIVEL = 20.0;   // % 
    const float NIVEL_MAXIMO = 8.0;     // cm

    // gravedad: 0 = normal, 1 = leve, 2 = critica
    int gravedad = 0;
    string falla = "";
    string lugar = "";

    int inicio[3] = {0, 1, 0};
    int fin[3] = {1, 2, 2};

    for (int i = 0; i < 3; i++) {

        if (i == 2 && gravedad > 0) {
            break;
        }

        int a = inicio[i];
        int b = fin[i];

        float bajaCaudal = ((caudal[a] - caudal[b]) / caudal[a]) * 100;
        float subeNivel = ((nivel[b] - nivel[a]) / nivel[a]) * 100;

        cout << "\nP" << a + 1 << "-P" << b + 1
             << " | Disminucion del caudal: " << bajaCaudal
             << "% | Variacion del nivel: " << subeNivel << "%" << endl;

        if (bajaCaudal > TOLERANCIA) {

            int gravedadTramo = 1;

            if (bajaCaudal > LIMITE_CRITICO) {
                gravedadTramo = 2;
            }

            string fallaTramo = "FUGA";

            if (subeNivel > AUMENTO_NIVEL) {
                fallaTramo = "OBSTRUCCION";
            }

            cout << "Posible " << fallaTramo << endl;

            if (gravedadTramo > gravedad ||
                (gravedadTramo == gravedad &&
                 fallaTramo == "OBSTRUCCION" && falla == "FUGA")) {

                gravedad = gravedadTramo;
                falla = fallaTramo;

                if (i == 0) {
                    lugar = "tramo P1-P2";
                }
                else if (i == 1) {
                    lugar = "tramo P2-P3";
                }
                else {
                    lugar = "entre P1 y P3";
                }
            }
        }
    }

    for (int i = 0; i < 3; i++) {

        if (nivel[i] >= NIVEL_MAXIMO) {

            if (falla != "SOBRECARGA") {
                falla = "SOBRECARGA";
                gravedad = 2;
                lugar = "P" + to_string(i + 1);
            }
            else {
                lugar = lugar + ", P" + to_string(i + 1);
            }
        }
    }

    string alerta;
    string decision = "No aplica";

    if (gravedad == 0) {
        alerta = "FUNCIONAMIENTO NORMAL: no se detectaron anomalias.";
    }
    else if (falla == "SOBRECARGA") {
        alerta = "SOBRECARGA CRITICA en " + lugar;
    }
    else if (gravedad == 2) {
        alerta = "POSIBLE " + falla + " CRITICA en " + lugar;
    }
    else {
        alerta = "POSIBLE " + falla + " LEVE en " + lugar;
    }

    cout << "\n===== RESULTADO =====" << endl;
    cout << alerta << endl;

    if (gravedad > 0) {

        string titulo;
        string encabezado;
        string color;
        string opcion1;
        string opcion2;

        if (gravedad == 2) {
            titulo = "*** EMERGENCIA ***";
            encabezado = "⚠️ ALERTA CRÍTICA ⚠️";
            color = "red";
            opcion1 = "DETENER FLUJO";
            opcion2 = "ENVIAR EQUIPO URGENTE";
        }
        else {
            titulo = "Aviso";
            encabezado = "Alerta leve";
            color = "orange";
            opcion1 = "Enviar equipo a revisar";
            opcion2 = "Seguir monitoreando";
        }

        if (falla == "SOBRECARGA") {
            opcion1 = "REDUCIR FLUJO DE ENTRADA";
        }

        string comando =
            "zenity --question --width=600 --height=350 "
            "--title='" + titulo + "' "
            "--text='<span size=\"xx-large\" weight=\"bold\" foreground=\"" + color + "\">"
            + encabezado + "</span>\\n\\n"
            "<span size=\"x-large\" weight=\"bold\">" + alerta + "</span>\\n\\n"
            "<span size=\"large\">Seleccione una acción</span>' "
            "--ok-label='" + opcion1 + "' "
            "--cancel-label='" + opcion2 + "'";

        int resultado = system(comando.c_str());

        if (resultado == 0) {
            decision = opcion1 + " (simulado)";
        }
        else if (resultado == 256) {   // en Linux: Zenity devolvio 1
            decision = opcion2 + " (simulado) o ventana cerrada";
        }
        else {
            decision = "Sin decision: error en la ventana";
        }

        cout << "Decision: " << decision << endl;
    }

    ofstream registro(nombreArchivo.str());

    if (registro.is_open()) {

        registro << "====================================" << endl;
        registro << " SISTEMA DE MONITOREO DE ALCANTARILLADO"
                 << endl;

        registro << "Fecha: "
                 << fechaHora->tm_mday << "/"
                 << fechaHora->tm_mon + 1 << "/"
                 << fechaHora->tm_year + 1900 << endl;

        registro << "Hora: "
                 << fechaHora->tm_hour << ":"
                 << fechaHora->tm_min << ":"
                 << fechaHora->tm_sec << endl;

        registro << "====================================" << endl;

        registro << "\nMediciones:" << endl;

        for (int i = 0; i < 3; i++) {

            registro << "P" << i + 1
                     << " | Caudal: " << caudal[i]
                     << " L/s | Nivel: " << nivel[i]
                     << " cm" << endl;
        }

        registro << "\nResultado: " << alerta << endl;
        registro << "Decision: " << decision << endl;

        registro << "====================================" << endl;

        registro.close();

        cout << "\nRegistro creado: "
             << nombreArchivo.str() << endl;

    }
    else {
        cout << "\nError al crear el archivo de registro." << endl;
    }

    return 0;
}