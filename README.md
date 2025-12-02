# Sistema de Chat con Roles de Usuario

## 1. Integrantes del Grupo

- **José Peña**


---

## 2. Instrucciones de Ejecución

### Compilación

```bash
# Compilar el servidor
g++ -std=c++11 Servidor.cpp -o servidor -pthread

# Compilar el cliente
g++ -std=c++11 Cliente.cpp -o cliente -pthread
```

### Ejecución del Servidor

```bash
./servidor <número_de_clientes>
```

**Ejemplo:**
```bash
./servidor 3
```
Esto iniciará el servidor esperando 3 clientes.

### Ejecución de los Clientes

Abrir una terminal por cada cliente:

```bash
./cliente <nombre_cliente>
```

**Ejemplo:**
```bash
# Terminal 1
./cliente Blitzcrank

# Terminal 2
./cliente Thresh

# Terminal 3
./cliente Pyke
```

### Comandos Disponibles

- **Enviar mensaje:** Escribir el mensaje y presionar Enter
- **Salir del chat:** Escribir `BYE` y presionar Enter
- **Cerrar:** También se puede cerrar la terminal directamente

---

## 3. Características Implementadas

-  Sistema de roles (Moderador y Usuario Estándar)
-  El primer cliente conectado es el Moderador
-  Reasignación automática de moderador al desconectarse

---

## 4. Notas Importantes

- El servidor debe estar ejecutándose antes de conectar clientes
- Se recomienda usar terminales separadas para cada cliente
- El moderador se asigna automáticamente al primer cliente que se conecta
- Si el moderador se desconecta, el siguiente usuario activo se convierte en moderador