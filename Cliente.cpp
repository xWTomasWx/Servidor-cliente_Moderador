#include <iostream>
#include <cstring>
#include <thread>
#include <unistd.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>

#define PORT 8000
#define BUFFERSIZE 1024

using namespace std;
// Clase Cliente que maneja la comunicación con el servidor
class Cliente {
private:
    int sockCliente;
    struct sockaddr_in confServidor;
    char nombreCliente[100];
    bool conectado;
    bool esperandoInput;
    bool bienvenidaRecibida;
    // Crear el socket del cliente
    void crearSocket() {
        if ((sockCliente = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
            cout << "Error Creación de Socket" << endl;
            exit(0);
        }
    }
    // Configurar el socket del cliente
    void configurarCliente() {
        confServidor.sin_family = AF_INET;
        confServidor.sin_port = htons(PORT);
        confServidor.sin_addr.s_addr = inet_addr("127.0.0.1");

        if (connect(sockCliente, (struct sockaddr*)&confServidor, sizeof(confServidor)) < 0) {
            cout << "\nConnection Failed \n" << endl;
            exit(0);
        }
    }
    // Hilo para recibir mensajes constantemente
    void recibirMensajes() {
        char buffer[BUFFERSIZE] = {0};
        
        while (conectado) {
            memset(buffer, 0, BUFFERSIZE);
            int valread = read(sockCliente, buffer, BUFFERSIZE);
            
            if (valread <= 0) {
                cout << "\n[SISTEMA] Conexión cerrada por el servidor" << endl;
                conectado = false;
                break;
            }
            
            if (esperandoInput) {
                cout << "\r\033[K";
            }
            
            cout << buffer;
            
            if (!bienvenidaRecibida) {
                bienvenidaRecibida = true;
            }
            
            if (esperandoInput) {
                cout << "Mensaje: " << flush;
            }
        }
    }

    // Hilo para enviar mensajes
    void enviarMensajes() {
        char buffer[BUFFERSIZE] = {0};
        
        send(sockCliente, nombreCliente, strlen(nombreCliente), 0);
        esperandoInput = false;
        
        while (!bienvenidaRecibida && conectado) {
            this_thread::sleep_for(chrono::milliseconds(50));
        }
        
        while (conectado) {
            esperandoInput = true;
            cout << "Mensaje: " << flush;
            fgets(buffer, BUFFERSIZE, stdin);
            esperandoInput = false;
            
            if (strcmp(buffer, "BYE\n") == 0) {
                send(sockCliente, buffer, strlen(buffer), 0);
                conectado = false;
                cout << "\r\033[K[SISTEMA] Desconectando...\n" << flush;
                break;
            }
            
            send(sockCliente, buffer, strlen(buffer), 0);
            memset(buffer, 0, BUFFERSIZE);
        }
    }

public:
    // Constructor del cliente
    Cliente(const char* nombre) : conectado(true), esperandoInput(false), bienvenidaRecibida(false) {
        strcpy(nombreCliente, nombre);
        crearSocket();
        configurarCliente();
    }
    // Destructor del cliente
    ~Cliente() {
        conectado = false;
        close(sockCliente);
    }
    // Iniciar la comunicación con el servidor
    void comunicar() {
        thread hiloReceptor(&Cliente::recibirMensajes, this);
        
        thread hiloEmisor(&Cliente::enviarMensajes, this);
        
        if (hiloReceptor.joinable()) {
            hiloReceptor.join();
        }
        
        if (hiloEmisor.joinable()) {
            hiloEmisor.join();
        }
    }
};

int main(int argc, char const* argv[]) {
    if (argc < 2) {
        cout << "Uso: " << argv[0] << " <nombre_cliente>" << endl;
        return 0;
    }

    Cliente cliente(argv[1]);
    cliente.comunicar();

    return 0;
}