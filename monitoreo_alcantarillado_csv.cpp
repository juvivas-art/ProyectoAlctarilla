#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <ctime>
#include <cstdlib>
#include <iomanip>
#include <cmath>

using namespace std;

struct Medicion {
    string hora;
    float nivel1; // Redistribucion
    float nivel2; // Pozo de inspeccion
    float caudal1;
    float caudal2;
    float caudal3;
    float caudal4;
};

string limpiarCampo(string texto) {
    // Quita espacios al inicio y al final.
    size_t inicio = texto.find_first_not_of(" \t\r\n\"");
    if (inicio == string::npos) return "";
    size_t fin = texto.find_last_not_of(" \t\r\n\"");
    return texto.substr(inicio, fin - inicio + 1);
}

bool convertirNumero(const string& texto, float& valor) {
    try {
        size_t posicion;
        valor = stof(texto, &posicion);
        return posicion == texto.size() && isfinite(valor);
    }
    catch (...) {
        return false;
    }
}

bool separarCSV(const string& linea, vector<string>& campos) {
    campos.clear();
    string campo;
    stringstream flujo(linea);
    while (getline(flujo, campo, ',')) {
        campos.push_back(limpiarCampo(campo));
    }
    // Conserva un último campo vacío si la línea termina en coma.
    if (!linea.empty() && linea[linea.size() - 1] == ',') campos.push_back("");
    return campos.size() == 7;
}

bool leerMedicion(const string& linea, Medicion& m) {
    vector<string> campos;
    if (!separarCSV(linea, campos)) return false;

    m.hora = campos[0];
    if (m.hora.empty()) return false;

    return convertirNumero(campos[1], m.nivel1) &&
           convertirNumero(campos[2], m.nivel2) &&
           convertirNumero(campos[3], m.caudal1) &&
           convertirNumero(campos[4], m.caudal2) &&
           convertirNumero(campos[5], m.caudal3) &&
           convertirNumero(campos[6], m.caudal4);
}

string crearNombreRegistro(int numero) {
    time_t ahora = time(0);
    tm* fechaHora = localtime(&ahora);
    stringstream nombre;
    nombre << "registro_"
           << fechaHora->tm_mday << "-"
           << fechaHora->tm_mon + 1 << "-"
           << fechaHora->tm_year + 1900 << "_"
           << fechaHora->tm_hour << "-"
           << fechaHora->tm_min << "-"
           << fechaHora->tm_sec << "_"
           << numero << ".txt";
    return nombre.str();
}

string mostrarVentana(int gravedad, const string& alerta) {
    string titulo = gravedad == 2 ? "*** EMERGENCIA ***" : "Aviso";
    string encabezado = gravedad == 2 ? "ALERTA CRITICA" : "Alerta de monitoreo";
    string color = gravedad == 2 ? "red" : "orange";
    string opcion1 = gravedad == 2 ? "ENVIAR EQUIPO URGENTE" : "Enviar equipo a revisar";
    string opcion2 = gravedad == 2 ? "Continuar monitoreando" : "Seguir monitoreando";

    string comando =
        "zenity --question --width=600 --height=350 "
        "--title='" + titulo + "' "
        "--text='<span size=\"xx-large\" weight=\"bold\" foreground=\"" + color + "\">" +
        encabezado + "</span>\\n\\n<span size=\"x-large\" weight=\"bold\">" +
        alerta + "</span>\\n\\nSeleccione una accion' "
        "--ok-label='" + opcion1 + "' --cancel-label='" + opcion2 + "'";

    int resultado = system(comando.c_str());
    if (resultado == 0) return opcion1 + " (simulado)";
    if (resultado == 256) return opcion2 + " (simulado) o ventana cerrada";
    return "No se pudo mostrar la ventana de alerta";
}

void guardarRegistro(const string& nombre, const Medicion& m,
                     float diferencia1, float diferencia2,
                     float aumentoNivel1, float aumentoNivel2,
                     const string& alerta, const string& decision) {
    ofstream registro(nombre.c_str());
    if (!registro.is_open()) {
        cout << "Error al crear " << nombre << endl;
        return;
    }

    registro << "==============================================\n";
    registro << " SISTEMA DE MONITOREO DE ALCANTARILLADO\n";
    registro << "==============================================\n";
    registro << "Hora recibida: " << m.hora << "\n\n";
    registro << "Mediciones:\n";
    registro << "Nivel 1 (redistribucion): " << m.nivel1 << " cm\n";
    registro << "Nivel 2 (pozo de inspeccion): " << m.nivel2 << " cm\n";
    registro << "Caudal 1: " << m.caudal1 << " L/s\n";
    registro << "Caudal 2: " << m.caudal2 << " L/s\n";
    registro << "Caudal 3: " << m.caudal3 << " L/s\n";
    registro << "Caudal 4: " << m.caudal4 << " L/s\n\n";
    registro << "Diferencias calculadas:\n";
    registro << "Diferencia 1 (Q1-Q2)/Q1: " << diferencia1 << "%\n";
    registro << "Diferencia 2 (Q3-Q4)/Q3: " << diferencia2 << "%\n";
    registro << "Variacion de nivel 1 respecto al registro anterior: " << aumentoNivel1 << "%\n";
    registro << "Variacion de nivel 2 respecto al registro anterior: " << aumentoNivel2 << "%\n\n";
    registro << "Resultado: " << alerta << "\n";
    registro << "Decision: " << decision << "\n";
    registro << "==============================================\n";
    registro.close();

    cout << "Registro creado: " << nombre << endl;
}

void analizarMedicion(const Medicion& m, const Medicion* anterior, int numeroRegistro) {
    const float TOLERANCIA = 10.0;       // Porcentaje para posible anomalia de caudal
    const float LIMITE_CRITICO = 30.0;   // Porcentaje para clasificar una diferencia critica
    const float DIFERENCIA_ALTA = 85.0;  // Porcentaje para alerta de diferencia alta
    const float LIMITE_REBALSE = 2.5;    // cm; condicion indicada para nivel del pozo
    const float AUMENTO_NIVEL = 20.0;    // Porcentaje respecto al registro anterior

    if (m.caudal1 <= 0 || m.caudal3 <= 0) {
        cout << "Registro " << numeroRegistro
             << ": no se puede calcular el porcentaje porque caudal1 o caudal3 es cero o negativo.\n";
        return;
    }

    float diferencia1 = ((m.caudal1 - m.caudal2) / m.caudal1) * 100.0f;
    float diferencia2 = ((m.caudal3 - m.caudal4) / m.caudal3) * 100.0f;

    float aumentoNivel1 = 0.0f;
    float aumentoNivel2 = 0.0f;
    if (anterior != NULL) {
        if (anterior->nivel1 > 0)
            aumentoNivel1 = ((m.nivel1 - anterior->nivel1) / anterior->nivel1) * 100.0f;
        if (anterior->nivel2 > 0)
            aumentoNivel2 = ((m.nivel2 - anterior->nivel2) / anterior->nivel2) * 100.0f;
    }

    cout << "\n===== REGISTRO " << numeroRegistro << " | Hora: " << m.hora << " =====\n";
    cout << "Nivel 1 (redistribucion): " << m.nivel1 << " cm\n";
    cout << "Nivel 2 (pozo de inspeccion): " << m.nivel2 << " cm\n";
    cout << "Caudales: Q1=" << m.caudal1 << ", Q2=" << m.caudal2
         << ", Q3=" << m.caudal3 << ", Q4=" << m.caudal4 << " L/s\n";
    cout << "Diferencia 1: " << diferencia1 << "%\n";
    cout << "Diferencia 2: " << diferencia2 << "%\n";

    int gravedad = 0; // 0 normal, 1 aviso, 2 critica
    vector<string> alertas;

    // Alerta de rebalse solicitada: nivel2 es el nivel del pozo de inspeccion.
    if (m.nivel2 <= LIMITE_REBALSE) {
        gravedad = 2;
        alertas.push_back("ALERTA CRITICA DE REBALSE: nivel2 del pozo de inspeccion <= 2.5 cm");
    }

    // Diferencia alta de caudal: se activa al alcanzar o superar el 85%.
    if (diferencia1 >= DIFERENCIA_ALTA || diferencia2 >= DIFERENCIA_ALTA) {
        if (gravedad < 1) gravedad = 1;
        if (diferencia1 >= DIFERENCIA_ALTA)
            alertas.push_back("DIFERENCIA ALTA DE CAUDAL entre Q1 y Q2 (>= 85%)");
        if (diferencia2 >= DIFERENCIA_ALTA)
            alertas.push_back("DIFERENCIA ALTA DE CAUDAL entre Q3 y Q4 (>= 85%)");
    }

    // Se conserva la deteccion orientativa del programa anterior.
    // Un aumento de nivel mayor al 20% junto con una caida de caudal puede sugerir obstruccion.
    if (diferencia1 > TOLERANCIA) {
        if (anterior != NULL && aumentoNivel1 > AUMENTO_NIVEL)
            alertas.push_back("POSIBLE OBSTRUCCION asociada al par Q1-Q2");
        else
            alertas.push_back(diferencia1 > LIMITE_CRITICO ?
                "POSIBLE FUGA CRITICA asociada al par Q1-Q2" :
                "POSIBLE FUGA LEVE asociada al par Q1-Q2");
        if (diferencia1 > LIMITE_CRITICO && gravedad < 2) gravedad = 2;
        else if (gravedad < 1) gravedad = 1;
    }

    if (diferencia2 > TOLERANCIA) {
        if (anterior != NULL && aumentoNivel2 > AUMENTO_NIVEL)
            alertas.push_back("POSIBLE OBSTRUCCION asociada al par Q3-Q4");
        else
            alertas.push_back(diferencia2 > LIMITE_CRITICO ?
                "POSIBLE FUGA CRITICA asociada al par Q3-Q4" :
                "POSIBLE FUGA LEVE asociada al par Q3-Q4");
        if (diferencia2 > LIMITE_CRITICO && gravedad < 2) gravedad = 2;
        else if (gravedad < 1) gravedad = 1;
    }

    string alerta;
    if (alertas.empty()) {
        alerta = "FUNCIONAMIENTO NORMAL: no se detectaron anomalias.";
    } else {
        for (size_t i = 0; i < alertas.size(); i++) {
            if (i > 0) alerta += " | ";
            alerta += alertas[i];
        }
    }

    cout << "Resultado: " << alerta << endl;
    string decision = "No aplica";
    if (gravedad > 0) {
        decision = mostrarVentana(gravedad, alerta);
        cout << "Decision: " << decision << endl;
    }

    guardarRegistro(crearNombreRegistro(numeroRegistro), m,
                    diferencia1, diferencia2, aumentoNivel1, aumentoNivel2,
                    alerta, decision);
}

void procesarArchivo() {
    ifstream archivo("datos.csv");
    if (!archivo.is_open()) {
        cout << "Error: no se pudo abrir datos.csv.\n";
        return;
    }

    string linea;
    if (!getline(archivo, linea)) {
        cout << "Error: datos.csv esta vacio.\n";
        return;
    }

    // La primera fila se considera encabezado.
    int numeroRegistro = 0;
    int registrosValidos = 0;
    Medicion anterior;
    bool hayAnterior = false;

    while (getline(archivo, linea)) {
        if (limpiarCampo(linea).empty()) continue;

        Medicion actual;
        if (!leerMedicion(linea, actual)) {
            cout << "Fila ignorada: formato incorrecto o valores no numericos.\n";
            cout << "Contenido: " << linea << endl;
            continue;
        }

        if (actual.nivel1 < 0 || actual.nivel2 < 0 ||
            actual.caudal1 < 0 || actual.caudal2 < 0 ||
            actual.caudal3 < 0 || actual.caudal4 < 0) {
            cout << "Fila ignorada: no se permiten valores negativos.\n";
            continue;
        }

        numeroRegistro++;
        analizarMedicion(actual, hayAnterior ? &anterior : NULL, numeroRegistro);
        anterior = actual;
        hayAnterior = true;
        registrosValidos++;
    }

    archivo.close();
    cout << "\nProceso terminado. Registros analizados: " << registrosValidos << endl;
}

int main() {
    int opcion;
    do {
        cout << "\n===== SISTEMA DE MONITOREO DE ALCANTARILLADO =====\n";
        cout << "1. Analizar todos los registros de datos.csv\n";
        cout << "2. Salir\n";
        cout << "Elija una opcion: ";
        cin >> opcion;

        switch (opcion) {
            case 1:
                procesarArchivo();
                break;
            case 2:
                cout << "Adios.\n";
                break;
            default:
                cout << "Opcion no valida.\n";
        }
    } while (opcion != 2);

    return 0;
}
