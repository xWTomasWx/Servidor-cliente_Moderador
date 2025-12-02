#include <iostream>
#include <cstring>
#include <thread>
#include <vector>
#include <mutex>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sstream>

#define PORT 8000
#define BUFFERSIZE 1024

using namespace std;

// Tipos de rol de cliente
enum TipoRol {
    MODERADOR,
    USUARIO_ESTANDAR
};

// La informacion del cliente
struct ClienteInfo {
    int socket;
    string nombre;
    TipoRol rol;
    bool activo;
    bool expulsado;
    
    ClienteInfo(int sock, string nom, TipoRol r) 
        : socket(sock), nombre(nom), rol(r), activo(true), expulsado(false) {}
};

// Clase Servidor que maneja la cantidad de clientes, la lógica de roles y la comunicación
class Servidor {
private:
    int sockServidor;
    int nClientes;
    int clientesConectados;
    struct sockaddr_in confServidor;
    
    vector<ClienteInfo*> clientes;
    mutex mutexClientes;
    mutex mutexContador;
    
    // Crear el socket del servidor
    void crearSocket() {
        if ((sockServidor = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
            cout << "Error Creación de Socket" << endl;
            exit(0);
        }
    }
    
    // Configurar el socket del servidor
    void configurarServidor() {
        confServidor.sin_family = AF_INET;
        confServidor.sin_addr.s_addr = htonl(INADDR_ANY);
        confServidor.sin_port = htons(PORT);

        if ((bind(sockServidor, (struct sockaddr*)&confServidor, sizeof(confServidor))) < 0) {
            cout << "Error de enlace" << endl;
            exit(0);
        }
    }
    
    // Escuchar conexiones entrantes
    void escucharClientes() {
        if (listen(sockServidor, nClientes) < 0) {
            cout << "Error listening" << endl;
            exit(0);
        }
    }
    
    // Asignar rol inicial al cliente que se conecta
    TipoRol asignarRolInicial() {
        lock_guard<mutex> lock(mutexClientes);
        bool hayCActivos = false;
        for (ClienteInfo* cliente : clientes) {
            if (cliente->activo) {
                hayCActivos = true;
                break;
            }
        }
        if (!hayCActivos) {
            cout << "[SISTEMA] Asignando rol de MODERADOR al primer cliente" << endl;
            return MODERADOR;
        }
        cout << "[SISTEMA] Asignando rol de USUARIO ESTÁNDAR" << endl;
        return USUARIO_ESTANDAR;
    }

    // Enviar mensaje a todos los clientes
    void broadcast(const string& mensaje, int socketExcluir = -1) {
        lock_guard<mutex> lock(mutexClientes);
        
        for (ClienteInfo* cliente : clientes) {
            if (cliente->activo && cliente->socket != socketExcluir) {
                send(cliente->socket, mensaje.c_str(), mensaje.length(), 0);
            }
        }
    }

    // Buscar cliente por nombre
    ClienteInfo* buscarClientePorNombre(const string& nombre) {
        for (ClienteInfo* cliente : clientes) {
            if (cliente->activo && cliente->nombre == nombre) {
                return cliente;
            }
        }
        return nullptr;
    }

    // Expulsar usuario (solo moderador puede hacerlo)
    bool expulsarUsuario(ClienteInfo* moderador, const string& nombreUsuario) {
        lock_guard<mutex> lock(mutexClientes);
        
        // Verificar que quien expulsa sea moderador
        if (moderador->rol != MODERADOR) {
            string mensaje = "[SISTEMA] Solo el MODERADOR puede expulsar usuarios\n";
            send(moderador->socket, mensaje.c_str(), mensaje.length(), 0);
            return false;
        }
        
        // Buscar al usuario a expulsar
        ClienteInfo* usuarioExpulsar = nullptr;
        for (ClienteInfo* cliente : clientes) {
            if (cliente->activo && cliente->nombre == nombreUsuario) {
                usuarioExpulsar = cliente;
                break;
            }
        }
        
        if (usuarioExpulsar == nullptr) {
            string mensaje = "[SISTEMA] Usuario '" + nombreUsuario + "' no encontrado\n";
            send(moderador->socket, mensaje.c_str(), mensaje.length(), 0);
            return false;
        }
        
        // No puede expulsarse a sí mismo
        if (usuarioExpulsar->socket == moderador->socket) {
            string mensaje = "[SISTEMA] No puedes expulsarte a ti mismo\n";
            send(moderador->socket, mensaje.c_str(), mensaje.length(), 0);
            return false;
        }
        
        // Marcar como expulsado
        usuarioExpulsar->expulsado = true;
        usuarioExpulsar->activo = false;
        
        cout << "[EXPULSIÓN] " << moderador->nombre << " (MODERADOR) expulsó a " 
             << usuarioExpulsar->nombre << endl;
        
        // Notificar al usuario expulsado
        string mensajeExpulsado = "[SISTEMA] Has sido expulsado de la sala por el MODERADOR\n";
        send(usuarioExpulsar->socket, mensajeExpulsado.c_str(), mensajeExpulsado.length(), 0);
        
        // Cerrar conexión del expulsado
        shutdown(usuarioExpulsar->socket, SHUT_RDWR);
        
        // Notificar a todos los demás
        string mensajeBroadcast = "[SISTEMA] " + usuarioExpulsar->nombre + 
                                  " ha sido expulsado de la sala por el MODERADOR\n";
        
        mutexClientes.unlock();
        broadcast(mensajeBroadcast);
        mutexClientes.lock();
        
        return true;
    }

    // Procesar comandos especiales
    bool procesarComando(ClienteInfo* cliente, const string& mensaje) {
        // Eliminar salto de línea
        string msg = mensaje;
        if (!msg.empty() && msg.back() == '\n') {
            msg.pop_back();
        }
        
        // Verificar si es un comando de expulsión
        if (msg.find("/expulsar ") == 0) {
            string nombreUsuario = msg.substr(10); // Después de "/expulsar "
            
            // Eliminar espacios en blanco adicionales
            size_t inicio = nombreUsuario.find_first_not_of(" \t");
            size_t fin = nombreUsuario.find_last_not_of(" \t\n\r");
            
            if (inicio != string::npos && fin != string::npos) {
                nombreUsuario = nombreUsuario.substr(inicio, fin - inicio + 1);
            }
            
            if (nombreUsuario.empty()) {
                string respuesta = "[SISTEMA] Uso: /expulsar <nombre_usuario>\n";
                send(cliente->socket, respuesta.c_str(), respuesta.length(), 0);
                return true;
            }
            
            expulsarUsuario(cliente, nombreUsuario);
            return true;
        }
        
        // Comando de ayuda
        if (msg == "/ayuda" || msg == "/help") {
            string ayuda = "\n=== COMANDOS DISPONIBLES ===\n";
            if (cliente->rol == MODERADOR) {
                ayuda += "/expulsar <nombre> - Expulsar un usuario de la sala\n";
            }
            ayuda += "/ayuda - Mostrar esta ayuda\n";
            ayuda += "BYE - Salir de la sala\n";
            ayuda += "============================\n";
            
            send(cliente->socket, ayuda.c_str(), ayuda.length(), 0);
            return true;
        }
        
        return false;
    }

    // Reasignar moderador si el actual se desconecta
    void reasignarModerador(ClienteInfo* clienteDesconectado) {
        lock_guard<mutex> lock(mutexClientes);
        
        if (clienteDesconectado->rol != MODERADOR) {
            return;
        }
        
        cout << "[SISTEMA] El moderador se ha desconectado. Reasignando rol..." << endl;
        
        for (ClienteInfo* cliente : clientes) {
            if (cliente->activo && cliente != clienteDesconectado) {
                cliente->rol = MODERADOR;
                cout << "[SISTEMA] " << cliente->nombre << " es ahora el nuevo MODERADOR" << endl;
                
                string mensaje = "[SISTEMA] " + cliente->nombre + " es ahora el MODERADOR de la sala\n";
                
                mutexClientes.unlock();
                broadcast(mensaje);
                mutexClientes.lock();
                
                return;
            }
        }
        
        cout << "[SISTEMA] No hay más clientes para asignar como moderador" << endl;
    }

    // Verificar si un nombre ya está en uso
    bool nombreEnUso(const string& nombre) {
        for (ClienteInfo* cliente : clientes) {
            if (cliente->activo && cliente->nombre == nombre) {
                return true;
            }
        }
        return false;
    }

    // Registrar cliente en la lista
    ClienteInfo* registrarCliente(int sockCliente, const string& nombre, TipoRol rol) {
        lock_guard<mutex> lock(mutexClientes);
        
        ClienteInfo* nuevoCliente = new ClienteInfo(sockCliente, nombre, rol);
        clientes.push_back(nuevoCliente);
        
        return nuevoCliente;
    }

    // Marcar cliente como inactivo
    void desconectarCliente(ClienteInfo* cliente) {
        lock_guard<mutex> lock(mutexClientes);
        cliente->activo = false;
        
        // Decrementar contador de clientes conectados
        lock_guard<mutex> lockContador(mutexContador);
        clientesConectados--;
    }

    // Obtener nombre del rol
    string obtenerNombreRol(TipoRol rol) {
        return (rol == MODERADOR) ? "MODERADOR" : "USUARIO";
    }

    // Manejar la comunicación con un cliente
    void atenderCliente(int sockCliente) {
        char nombre[BUFFERSIZE] = {0};
        int primerMensaje = 1;
        ClienteInfo* infoCliente = nullptr;

        while (true) {
            char buffer[BUFFERSIZE] = {0};
            char buffer2[BUFFERSIZE] = {0};
            int valread;

            valread = read(sockCliente, buffer, BUFFERSIZE);

            if (valread <= 0) {
                if (infoCliente != nullptr && !infoCliente->expulsado) {
                    cout << "[DESCONEXIÓN ABRUPTA] " << nombre << " (" 
                         << obtenerNombreRol(infoCliente->rol) << ")" << endl;
                    string mensajeDesconexion = "[SISTEMA] " + string(nombre) + " se ha desconectado\n";
                    broadcast(mensajeDesconexion, sockCliente);
                }
                break;
            }

            if (primerMensaje) {
                // Verificar si el nombre ya está en uso
                {
                    lock_guard<mutex> lock(mutexClientes);
                    if (nombreEnUso(string(buffer))) {
                        string mensajeError = "[SISTEMA] El nombre '" + string(buffer) + 
                                             "' ya está en uso. Conexión rechazada.\n";
                        send(sockCliente, mensajeError.c_str(), mensajeError.length(), 0);
                        cout << "[CONEXIÓN RECHAZADA] Nombre duplicado: " << buffer << endl;
                        close(sockCliente);
                        return;
                    }
                }
                
                TipoRol rolAsignado = asignarRolInicial();
                infoCliente = registrarCliente(sockCliente, string(buffer), rolAsignado);
                
                strcpy(buffer2, "Hola ");
                strcat(buffer2, buffer);
                strcat(buffer2, " - Rol: ");
                strcat(buffer2, obtenerNombreRol(rolAsignado).c_str());
                strcat(buffer2, "\n");
                strcpy(nombre, buffer);

                cout << "[CONEXIÓN] " << buffer2;
                send(sockCliente, buffer2, strlen(buffer2), 0);
                
                string mensajeConexion = "[SISTEMA] " + string(nombre) + " se ha unido a la sala\n";
                broadcast(mensajeConexion, sockCliente);
                
                primerMensaje = 0;
            } else {
                // Verificar si el cliente fue expulsado
                if (infoCliente->expulsado) {
                    break;
                }
                
                if (strcmp(buffer, "BYE\n") == 0) {
                    cout << "[DESCONEXIÓN] " << nombre << " (" 
                         << obtenerNombreRol(infoCliente->rol) << ")" << endl;
                    
                    string mensajeDesconexion = "[SISTEMA] " + string(nombre) + " ha salido de la sala\n";
                    broadcast(mensajeDesconexion, sockCliente);
                    
                    break;
                }

                // Procesar comandos especiales
                if (procesarComando(infoCliente, string(buffer))) {
                    continue;
                }

                cout << "[" << obtenerNombreRol(infoCliente->rol) << "] " 
                     << nombre << ": " << buffer;

                string mensajeCompleto = "[" + obtenerNombreRol(infoCliente->rol) + "] " 
                                        + string(nombre) + ": " + string(buffer);
                
                broadcast(mensajeCompleto, sockCliente);
            }
        }

        if (infoCliente != nullptr) {
            desconectarCliente(infoCliente);
            if (!infoCliente->expulsado) {
                reasignarModerador(infoCliente);
            }
        }

        close(sockCliente);
    }

public:
    // Constructor del servidor
    Servidor(int numClientes) : nClientes(numClientes), clientesConectados(0) {
        crearSocket();
        configurarServidor();
        escucharClientes();
    }
    
    // Destructor del servidor
    ~Servidor() {
        for (ClienteInfo* cliente : clientes) {
            delete cliente;
        }
    }
    
    // Iniciar el servidor
    void iniciar() {
        vector<thread> hilos;

        cout << "========================================" << endl;
        cout << "  SERVIDOR DE CHAT CON SISTEMA DE ROLES" << endl;
        cout << "========================================" << endl;
        cout << "Esperando " << nClientes << " clientes..." << endl;
        cout << "Comandos: /expulsar <nombre>, /ayuda" << endl;
        cout << endl;

        while (true) {
            struct sockaddr_in confCliente;
            socklen_t tamannoConf = sizeof(confCliente);
            int sockCliente;

            if ((sockCliente = accept(sockServidor, (struct sockaddr*)&confCliente, &tamannoConf)) < 0) {
                cout << "Error accepting" << endl;
                continue;
            }

            // Verificar si el servidor está lleno
            {
                lock_guard<mutex> lock(mutexContador);
                if (clientesConectados >= nClientes) {
                    string mensajeLleno = "[SISTEMA] El servidor está lleno. Intenta conectarte más tarde.\n";
                    send(sockCliente, mensajeLleno.c_str(), mensajeLleno.length(), 0);
                    cout << "[CONEXIÓN RECHAZADA] Servidor lleno (" << clientesConectados 
                         << "/" << nClientes << " clientes)" << endl;
                    close(sockCliente);
                    continue;
                }
                clientesConectados++;
            }

            hilos.push_back(thread(&Servidor::atenderCliente, this, sockCliente));
        }

        for (auto& hilo : hilos) {
            if (hilo.joinable()) {
                hilo.join();
            }
        }

        close(sockServidor);
    }
};

int main(int argc, char* argv[]) {
    if (argc < 2) {
        cout << "Uso: " << argv[0] << " <número_de_clientes>" << endl;
        return 0;
    }

    int nClientes = strtol(argv[1], NULL, 10);

    if (nClientes < 1) {
        cout << "El número de clientes debe ser mayor a 0" << endl;
        return 0;
    }

    Servidor servidor(nClientes);
    servidor.iniciar();

    return 0;
}



// Aviso de moderador x
// Todos reciben mensaje x
// Cambiar la forma de recibir mensaje x
// El inicio se queda atras de la notificacion x
// El inicio se queda cuando se desconecta x
// Reasignar moderador cuando la sala queda vacia de nuevo x
// Error de doble mensaje x
// Desconexión abrupta x
// Mismo nombre de cliente x
// Error de enlace
// Limite de caracteres
// Limite de usuarios x



// Moderador x
// Baneo x (Expulsión implementada)
// Reasignar moderador x