#include<iostream>
#include<vector>
#include<fstream>
#include<string>
#include<ncurses.h>
#include<algorithm>

using namespace std;

const int memoria_total = 2000;
const int UNIDAD_MINIMA = 100;

struct TProcesos {
    int instante_llegada;
    string nombre;
    int memoria_requerida;
    int tiempo_ejec;
    int leftOver_tiempo;
    bool en_memoria;
    bool terminado;
};

struct TParticiones {
    int dir_inicio;
    string estado;
    int tamano;
};

struct TInstantanea { // Interfaz gráfica
    int instante;
    vector<string> eventos;
    vector<TParticiones> particiones;
};

bool comprobar_errores(int argc, char* argv[]) {
    if (argc < 2) {
        cerr << "Uso: " << argv[0] << " <fichero_procesos>" << endl;
        return false;
    }
    return true;
}

int redondearMemoria(int memoria) {
    int resto = memoria % UNIDAD_MINIMA;
    int resultado = memoria;
    if (resto != 0) {
        resultado = ((memoria / UNIDAD_MINIMA) + 1) * UNIDAD_MINIMA;
    }
    return resultado;
}

bool cargarProcesos(string nombre_fichero, vector<TProcesos> &lista_procesos) {
    ifstream fichero(nombre_fichero);

    if (!fichero.is_open()) {
        cerr << "Error: el archivo no se ha podido abrir correctamente" << endl;
        return false;
    }

    string nombre;
    int llegada, tiempo, mem;
    while (fichero >> nombre >> llegada >> mem >> tiempo) {
        TProcesos ficha_temporal;
        
        ficha_temporal.nombre = nombre;
        ficha_temporal.instante_llegada = llegada;
        ficha_temporal.memoria_requerida = redondearMemoria(mem);

        if (llegada < 0 || mem <= 0 || tiempo <= 0) {
            cerr << "Aviso: proceso con memoria o tiempo no valido, se omitira." << endl;
        } else if (ficha_temporal.memoria_requerida > memoria_total) {
            cerr << "Este proceso exige más memoria que la total, se omitirá" << endl;
        } else {
            ficha_temporal.leftOver_tiempo = tiempo;
            ficha_temporal.tiempo_ejec = tiempo;
            ficha_temporal.en_memoria = false;
            ficha_temporal.terminado = false;
        
            lista_procesos.push_back(ficha_temporal);
        }
    }

    fichero.close();

    stable_sort(lista_procesos.begin(), lista_procesos.end(), [](const TProcesos &a, const TProcesos &b) {
        return a.instante_llegada < b.instante_llegada;
    });

    return true;
}

bool todosTerminados(const vector<TProcesos> &lista_procesos) {
    for(const TProcesos &proceso : lista_procesos) {
        if (!proceso.terminado) {
            return false;
        }
    }
    return true;
}

void guardarEstadoMemoria(ofstream &fichero_salida, int instante, const vector <TParticiones> &lista_memoria) {
    fichero_salida << instante;

    for(const TParticiones &particion : lista_memoria) {
        fichero_salida << " [" << particion.dir_inicio << " " << particion.estado << " " << particion.tamano << "]";
    }
    fichero_salida << endl;
}

void mostrarLogConsola(int instante, const vector<string> &eventos, const vector<TParticiones> &lista_memoria) {
    cout << "=== Instante " << instante << " ===" << endl;
    for (const string &evento : eventos) {
        cout << "  -> " << evento << endl;
    }
    cout << " Memoria:";
    for (const TParticiones &particion : lista_memoria) {
        cout << " [" << particion.dir_inicio << " " << particion.estado << " " << particion.tamano << "]";
    }
    cout << "\n" << endl;
}

void fusionarHuecos(vector<TParticiones> &lista_memoria) {
    size_t i = 0;
    while (i + 1 < lista_memoria.size()) {
        if (lista_memoria[i].estado == "hueco" && lista_memoria[i + 1].estado == "hueco") {
            lista_memoria[i].tamano += lista_memoria[i + 1].tamano;
            lista_memoria.erase(lista_memoria.begin() + i + 1);
        } else {
            i++;
        }
    }
}

bool actualizarYSacarProcesos(vector<TProcesos> &lista_procesos, vector <TParticiones> &lista_memoria, vector<string> &eventos) {
    bool hubo_salida = false;
    for (TProcesos &proceso : lista_procesos) {
        if (proceso.en_memoria) {
            proceso.leftOver_tiempo--;
            
            if (proceso.leftOver_tiempo == 0) {
                proceso.en_memoria = false;
                proceso.terminado = true;
                hubo_salida = true;
                eventos.push_back("Sale " + proceso.nombre + " (libera " + to_string(proceso.memoria_requerida) + " uds)");

                for (TParticiones &particion : lista_memoria) {
                    if (particion.estado == proceso.nombre) {
                        particion.estado = "hueco";
                    }
                }
            }
        }
    }
    if (hubo_salida) {
        fusionarHuecos(lista_memoria);
    }
    return hubo_salida;
}

int buscarHueco(const vector<TParticiones> &lista_memoria, int memoria_necesaria, int decision) {
    int indice_elegido = -1;
    for (size_t i = 0; i < lista_memoria.size(); i++) {
        if (lista_memoria[i].estado == "hueco" && lista_memoria[i].tamano >= memoria_necesaria) {
            if (indice_elegido == -1) {
                indice_elegido = i;
            } else {
                switch(decision) {
                    case 1: // PEOR HUECO
                        if (lista_memoria[i].tamano > lista_memoria[indice_elegido].tamano) {
                            indice_elegido = i;
                        }
                        break;
                    case 2: // MEJOR HUECO
                        if (lista_memoria[i].tamano < lista_memoria[indice_elegido].tamano) {
                            indice_elegido = i;
                        }
                        break;
                }
                 
            }
        }
    }
    return indice_elegido;
}

void insertarEnMemoria(vector<TParticiones> &lista_memoria, int indice, const TProcesos &proceso) {
    int sobrante = lista_memoria[indice].tamano - proceso.memoria_requerida;
    lista_memoria[indice].estado = proceso.nombre;
    lista_memoria[indice].tamano = proceso.memoria_requerida;

    if (sobrante > 0) {
        TParticiones hueco_sobrante;
        hueco_sobrante.dir_inicio = lista_memoria[indice].dir_inicio + proceso.memoria_requerida;
        hueco_sobrante.estado = "hueco";
        hueco_sobrante.tamano = sobrante;

        lista_memoria.insert(lista_memoria.begin() + indice + 1, hueco_sobrante);
    }
}

bool meterProcesosEnMemoria(int instante, int decision, vector<TProcesos> &lista_procesos, vector<TParticiones> &lista_memoria, vector<string> &eventos) {
    bool hubo_entrada = false;
    for (TProcesos &proceso : lista_procesos) {
        if (proceso.instante_llegada <= instante && !proceso.en_memoria && !proceso.terminado) {
            int indice = buscarHueco(lista_memoria, proceso.memoria_requerida, decision);
            if (indice != -1) {
                insertarEnMemoria(lista_memoria, indice, proceso);
                proceso.en_memoria = true;
                hubo_entrada = true;
                eventos.push_back("Entra " + proceso.nombre + " (" + to_string(proceso.memoria_requerida) + " uds)");
            }
        }
    }
    return hubo_entrada;
}

void ejecutarSimulacion(int decision, vector<TProcesos> &lista_procesos, vector<TParticiones> &lista_memoria, ofstream &fichero_salida, vector<TInstantanea> &historial) {
    int instante = 0;

    while (!todosTerminados(lista_procesos)) {
        vector<string> eventos;
        bool hubo_salida = actualizarYSacarProcesos(lista_procesos,lista_memoria, eventos);
        bool hubo_entrada = meterProcesosEnMemoria(instante, decision, lista_procesos, lista_memoria, eventos);
        
        if (hubo_salida || hubo_entrada) {
            guardarEstadoMemoria(fichero_salida, instante, lista_memoria);
            mostrarLogConsola(instante, eventos, lista_memoria);

            // Para interfaz gráfica
            TInstantanea foto;
            foto.instante = instante;
            foto.eventos = eventos;
            foto.particiones = lista_memoria;
            historial.push_back(foto);
        }
        instante++;
    }
}

// INTERFAZ GRÁFICA -------------------------------------

int obtenerParColor(const string &estado) {
    if (estado == "hueco") return 1;
    int suma = 0;
    for (char c : estado) suma += c;
    return 2 + ((suma + static_cast<int>(estado.size())) % 6);
}

void dibujarBarraMemoria(int fila, const vector<TParticiones> &particiones) {
    int escala = (COLS >= 86) ? 4 : 2;
    int ancho = (memoria_total / UNIDAD_MINIMA) * escala;
    string borde = "+" + string(ancho, '-') + "+";

    mvprintw(fila, 2, "%s", borde.c_str());
    mvprintw(fila + 1, 2, "|");

    int col = 3;
    for (const TParticiones &p : particiones) {
        int w = (p.tamano / UNIDAD_MINIMA) * escala;
        string etq = p.estado.substr(0, w);
        int izq = (w - static_cast<int>(etq.size())) / 2;
        string bloque = string(izq, ' ') + etq + string(w - etq.size() - izq, ' ');

        attron(COLOR_PAIR(obtenerParColor(p.estado)) | A_BOLD);
        mvprintw(fila + 1, col, "%s", bloque.c_str());
        attroff(COLOR_PAIR(obtenerParColor(p.estado)) | A_BOLD);
        col += w;
    }

    mvprintw(fila + 1, col, "|");
    mvprintw(fila + 2, 2, "%s", borde.c_str());

    for (int d = 0; d <= memoria_total; d += 500) {
        int pos = 2 + (d * ancho) / memoria_total - (d > 0 ? 2 : 0);
        mvprintw(fila + 3, pos, "%d", d);
    }
}

void dibujarPantalla(const string &alg, int idx, size_t total, const TInstantanea &foto) {
    clear();

    attron(A_BOLD);
    mvprintw(0, 2, "SIMULACION DE PARTICIONES DINAMICAS - %s", alg.c_str());
    attroff(A_BOLD);
    mvprintw(1, 2, "Paso %d de %zu  |  Instante de reloj: %d", idx + 1, total, foto.instante);

    dibujarBarraMemoria(3, foto.particiones);

    int fila = 8;
    mvprintw(fila++, 2, "Eventos en este instante:");
    for (const string &ev : foto.eventos) {
        if (fila < LINES - 4) mvprintw(fila++, 4, "-> %s", ev.c_str());
    }

    fila++;
    if (fila < LINES - 3) mvprintw(fila++, 2, "Estado detallado de las particiones:");
    for (const TParticiones &p : foto.particiones) {
        if (fila < LINES - 2) {
            int par = obtenerParColor(p.estado);
            attron(COLOR_PAIR(par) | A_BOLD);
            mvprintw(fila, 4, " %-6s ", p.estado.c_str());
            attroff(COLOR_PAIR(par) | A_BOLD);
            printw("  Inicio: %4d  |  Fin: %4d  |  Tamano: %4d uds", p.dir_inicio, p.dir_inicio + p.tamano - 1, p.tamano);
            fila++;
        }
    }

    attron(A_BOLD);
    mvprintw(LINES - 2, 2, "[FLECHA DER / D] Siguiente   [FLECHA IZQ / A] Anterior   [Q] Salir");
    attroff(A_BOLD);
    refresh();
}

void mostrarInterfazNcurses(int decision, const vector<TInstantanea> &historial) {
    if (historial.empty()) return;

    initscr(); cbreak(); noecho(); keypad(stdscr, TRUE); curs_set(0);
    if (has_colors()) {
        start_color();
        short fondos[] = {COLOR_WHITE, COLOR_BLUE, COLOR_GREEN, COLOR_CYAN, COLOR_YELLOW, COLOR_MAGENTA, COLOR_RED};
        short textos[] = {COLOR_BLACK, COLOR_WHITE, COLOR_BLACK, COLOR_BLACK, COLOR_BLACK, COLOR_WHITE, COLOR_WHITE};
        for (int i = 0; i < 7; i++) init_pair(i + 1, textos[i], fondos[i]);
    }

    string alg = (decision == 1) ? "PEOR HUECO (Worst Fit)" : "MEJOR HUECO (Best Fit)";
    int idx = 0, max_idx = static_cast<int>(historial.size()) - 1;
    bool salir = false;

    while (!salir) {
        dibujarPantalla(alg, idx, historial.size(), historial[idx]);

        int tecla = getch();
        if (tecla == 'q' || tecla == 'Q') salir = true;
        else if ((tecla == KEY_RIGHT || tecla == 'd' || tecla == 'D') && idx < max_idx) idx++;
        else if ((tecla == KEY_LEFT || tecla == 'a' || tecla == 'A') && idx > 0) idx--;
    }

    endwin();
}

// FIN INTERFAZ ------------------------------------------

int mostrarMenu() {
    int opcion = 0;
    do {
        cout << "1. Peor hueco\n"
             << "2. Mejor hueco" << endl;
        if (!(cin >> opcion)) {
            if (cin.eof()) {
                return 0;
            }
            cin.clear();
            cin.ignore(10000, '\n');
            opcion = 0;
        }
        if (opcion < 1 || opcion > 2) {
            cout << "Opción inválida, por favor, inténtelo de nuevo" << endl;
        }
    } while (opcion < 1 || opcion > 2);
    return opcion;
}

int main(int argc, char* argv[]) { 
    if (!comprobar_errores(argc, argv)) {
        return 1;
    }

    vector<TProcesos> lista_procesos;
    vector<TParticiones> lista_memoria = {{0, "hueco", memoria_total}};
    vector<TInstantanea> historial;

    if (!cargarProcesos(argv[1], lista_procesos)) {
        return 1;
    }

    int decision = mostrarMenu();
    if (decision == 0) {
        return 1;
    }

    ofstream fichero_salida("particiones.txt");

    if (!fichero_salida.is_open()) {
        cerr << "Error: el archivo no se ha podido abrir correctamente" << endl;
        return 1;
    }

    ejecutarSimulacion(decision, lista_procesos, lista_memoria, fichero_salida, historial);
    fichero_salida.close();
    mostrarInterfazNcurses(decision, historial);

    cout << "El archivo 'particiones.txt' se ha generado con éxito." << endl;
    
    return 0;
}